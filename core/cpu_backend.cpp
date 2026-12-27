#include "backend.h"
#include <embree4/rtcore.h>
#include <mutex>
static RTCDevice dev() { static RTCDevice d = rtcNewDevice(nullptr); return d; }
struct CpuMesh { RTCScene s; ~CpuMesh() { if (s) rtcReleaseScene(s); } };
// 점검용 세기(SKYGI_STAT): 0 closest, 1 occluded, 2 표본, 3 계산한 면, 4 불투명도 통과, 5 그 밖의 통과, 6 그림자 광선, 7 그림자 걸음, 8 겹친 면 찾기, 9 뒤에 붙은 면 찾기, 10 들어 올리기 검사, 11 불투명한 것에 막힌 그림자
static std::atomic<uint64_t> g_cst[16];   /* 12 closest에 든 시간, 13 occluded에 든 시간, 14 전체 시간(모두 CPU 틱) */
struct CpuTracer {
  RTCScene s; uint64_t* c = nullptr; void reorder(uint32_t, int) {} void stat(int k) { if (c) c[k]++; }
  bool closest(v3 o, v3 d, float t0, float t1, int mask, Hit& h) {
    RTCRayHit r; r.ray.org_x = o.x; r.ray.org_y = o.y; r.ray.org_z = o.z; r.ray.dir_x = d.x; r.ray.dir_y = d.y; r.ray.dir_z = d.z; r.ray.tnear = t0; r.ray.tfar = t1; r.ray.time = 0; r.ray.mask = mask; r.ray.id = 0; r.ray.flags = 0; r.hit.geomID = RTC_INVALID_GEOMETRY_ID; r.hit.instID[0] = RTC_INVALID_GEOMETRY_ID;
    uint64_t q0 = c ? __rdtsc() : 0; RTCIntersectArguments a; rtcInitIntersectArguments(&a); rtcIntersect1(s, &r, &a); if (c) { c[0]++; c[12] += __rdtsc() - q0; } if (r.hit.geomID == RTC_INVALID_GEOMETRY_ID) return false; h.t = r.ray.tfar; h.u = r.hit.u; h.v = r.hit.v; h.prim = r.hit.primID; h.inst = r.hit.instID[0]; return true; }
  bool occluded(v3 o, v3 d, float t1, int mask) {
    RTCRay r; r.org_x = o.x; r.org_y = o.y; r.org_z = o.z; r.dir_x = d.x; r.dir_y = d.y; r.dir_z = d.z; r.tnear = 0; r.tfar = t1; r.time = 0; r.mask = mask; r.id = 0; r.flags = 0; uint64_t q0 = c ? __rdtsc() : 0; RTCOccludedArguments a; rtcInitOccludedArguments(&a); rtcOccluded1(s, &r, &a); if (c) { c[1]++; c[13] += __rdtsc() - q0; } return r.tfar < 0; }
};
struct CpuBackend : Backend {
  HScene* hs = nullptr; KScene S{}; KFilm F{}; RTCScene top = nullptr; std::vector<KMesh> km; std::vector<KImage> ki;
  std::vector<float4> buf[18]; std::vector<float> lg, pl; std::vector<uint2> io, im; std::vector<float2> st; std::vector<uint32_t> cnt; std::vector<std::shared_ptr<HMesh>> keep;
  ~CpuBackend() { if (top) rtcReleaseScene(top); }
  std::string name() override { return "CPU (Embree)"; } bool isGpu() override { return false; }
  std::string stat() override { double v[16]; for (int k = 0; k < 16; k++) v[k] = (double)g_cst[k].exchange(0); if (v[2] <= 0) return {}; double n = v[2]; char b[600];
    snprintf(b, sizeof b, "per sample: closest %.1f, occluded %.1f, surfaces %.2f, opacity passes %.2f, other passes %.2f, shadow rays %.2f (blocked by opaque %.2f, steps %.2f), tie %.2f, behind %.2f, lift %.2f | samples %.0f | time: closest %.0f%%, occluded %.0f%%, the rest %.0f%%", v[0] / n, v[1] / n, v[3] / n, v[4] / n, v[5] / n, v[6] / n, v[11] / n, v[7] / n, v[8] / n, v[9] / n, v[10] / n, n, 100 * v[12] / v[14], 100 * v[13] / v[14], 100 * (v[14] - v[12] - v[13]) / v[14]); return b; }
  bool load(HScene& s, std::string& err) override {
    if (!dev()) { err = "Embree initialization failed"; return false; } hs = &s; std::vector<RTCScene> ms(s.meshes.size()); keep = s.meshes;
    parallelFor((int)s.meshes.size(), 1, [&](int i) { HMesh& m = *s.meshes[i]; auto c = std::static_pointer_cast<CpuMesh>(m.cpu);
      if (!c) { c = std::make_shared<CpuMesh>(); RTCGeometry g = rtcNewGeometry(dev(), RTC_GEOMETRY_TYPE_TRIANGLE); float* v = (float*)rtcSetNewGeometryBuffer(g, RTC_BUFFER_TYPE_VERTEX, 0, RTC_FORMAT_FLOAT3, 12, std::max(1u, m.h.nVerts)); memcpy(v, m.P, (size_t)m.h.nVerts * 12); uint32_t* x = (uint32_t*)rtcSetNewGeometryBuffer(g, RTC_BUFFER_TYPE_INDEX, 0, RTC_FORMAT_UINT3, 12, std::max(1u, m.h.nTris)); if (m.h.nTris) memcpy(x, m.idx, (size_t)m.h.nTris * 12);
        rtcSetGeometryMask(g, 0xffffffff); rtcCommitGeometry(g); c->s = rtcNewScene(dev()); rtcSetSceneBuildQuality(c->s, RTC_BUILD_QUALITY_MEDIUM); rtcSetSceneFlags(c->s, RTC_SCENE_FLAG_ROBUST); /* 이웃한 삼각형 사이로 광선이 빠지지 않게 한다 */ rtcAttachGeometry(c->s, g); rtcReleaseGeometry(g); rtcCommitScene(c->s); m.cpu = c; }
      ms[i] = c->s; });
    if (top) rtcReleaseScene(top); top = rtcNewScene(dev()); rtcSetSceneBuildQuality(top, RTC_BUILD_QUALITY_HIGH); rtcSetSceneFlags(top, RTC_SCENE_FLAG_ROBUST);
    for (size_t i = 0; i < s.insts.size(); i++) { if (!s.visMask[i]) continue; RTCGeometry g = rtcNewGeometry(dev(), RTC_GEOMETRY_TYPE_INSTANCE); rtcSetGeometryInstancedScene(g, ms[s.insts[i].mesh]); rtcSetGeometryTransform(g, 0, RTC_FORMAT_FLOAT3X4_ROW_MAJOR, s.insts[i].xform); rtcSetGeometryMask(g, s.visMask[i]); rtcCommitGeometry(g); rtcAttachGeometryByID(top, g, (unsigned)i); rtcReleaseGeometry(g); }
    rtcCommitScene(top); km.clear(); ki.clear(); for (auto& m : s.meshes) km.push_back({m->P, m->idx, m->octN, m->uv0, m->uv1, m->mat, m->elem.empty() ? nullptr : m->elem.data(), s.byPoly && !m->poly.empty() ? m->poly.data() : nullptr, m->h.nTris, 0}); for (auto& i : s.images) ki.push_back({0, i->px.data(), (int)i->h.w, (int)i->h.h, (int)i->h.fmt, 0});
    bind(); return true;
  }
  std::vector<KGc>* gct[2] = {nullptr, nullptr}; void gcSet(int k, std::vector<KGc>* t) override { gct[k] = t; } void gcGet(int, std::vector<KGc>&) override {}   /* CPU는 엔진의 표에 바로 쓴다 */
  void bind() { HScene& s = *hs; S = s.k; if (gct[0] && !gct[0]->empty()) { S.gc = gct[0]->data(); S.gcMask = (uint32_t)gct[0]->size() - 1; } else { S.gc = nullptr; S.gcMode = 0; }
    S.cpTri = s.ctri.data(); if (gct[1] && !gct[1]->empty() && !s.ctri.empty()) { S.cp = gct[1]->data(); S.cpMask = (uint32_t)gct[1]->size() - 1; } else { S.cp = nullptr; S.cpMode = 0; if (S.caustics == 2) S.caustics = 0; } S.meshes = km.data(); S.insts = s.insts.data(); S.matTable = s.matTable.data(); S.mats = s.mats.data(); S.texs = s.texs.data(); S.imgs = ki.data(); S.lights = s.lights.data(); S.lightAlias = s.lightAlias.data(); S.lnodes = s.lnodes.empty() ? nullptr : s.lnodes.data(); S.lbits = s.lbits.data(); S.lord = s.lord.data(); S.lcdf = s.lcdf.data(); S.lpin = s.lpin.data(); S.clips = s.clips.data(); S.envAlias = s.envAlias.data(); S.envPx = s.envPx.data();
    size_t n = (size_t)S.W * S.H; float4 z{0, 0, 0, 0}; for (int i = 0; i < 18; i++) { if (layerOn(s.set, i)) buf[i].assign(n, z); else std::vector<float4>().swap(buf[i]); }
    auto p = [&](int i) { return buf[i].empty() ? nullptr : buf[i].data(); }; F = KFilm{}; F.beauty = p(0); { int ss = std::max(1, s.set.superSample); F.nLg = lgCount(s.set); F.lgSS = ss; F.lgW = (S.W + ss - 1) / ss; F.lgN = F.lgW * ((S.H + ss - 1) / ss); if (int np = F.plN = planes(s.set, F.plAt)) { pl.assign((size_t)np * F.lgN * 3, 0.f); F.pl = pl.data(); } else std::vector<float>().swap(pl); if (F.nLg) { lg.assign((size_t)F.nLg * F.lgN * 3, 0.f); F.lg = lg.data(); } else std::vector<float>().swap(lg); } F.albedo = p(15); F.normal = p(16); F.extra = p(17);
    uint2 z2{0, 0}; io.clear(); im.clear(); F.idN = idSlots(F.lgSS); if (s.set.elements & SGE_OBJID) { io.assign((size_t)F.lgN * F.idN, z2); F.idObj = io.data(); } if (s.set.elements & SGE_MTLID) { im.assign((size_t)F.lgN * F.idN, z2); F.idMtl = im.data(); } st.assign(n, float2{0, 0}); cnt.assign(n, 0); F.stat = st.data(); F.count = cnt.data(); }
  void updateCamera(HScene& s) override { hs = &s; bind(); }
  void resetFilm() override { bind(); }
  bool regain(HScene& s) override { if (!F.lg || F.lgSS != 1) return false; S.useGain = s.k.useGain; memcpy(S.gain, s.k.gain, sizeof S.gain); parallelFor(S.H, 16, [&](int y) { for (int x = 0; x < S.W; x++) regainAt(S, F, (uint32_t)y * S.W + x); }); return true; }
  void pass(const std::vector<uint32_t>* tiles, int spp) override {
    int tw = (S.W + 7) / 8, th = (S.H + 7) / 8, n = tiles ? (int)tiles->size() : tw * th; _MM_SET_FLUSH_ZERO_MODE(_MM_FLUSH_ZERO_ON); static const bool st = getenv("SKYGI_STAT") != nullptr;
    parallelFor(n, 16, [&](int i) { _MM_SET_FLUSH_ZERO_MODE(_MM_FLUSH_ZERO_ON); int t = tiles ? (int)(*tiles)[i] : i, tx = t % tw, ty = t / tw; uint64_t c[16] = {}; uint64_t q0 = st ? __rdtsc() : 0; CpuTracer tr{top}; if (st) tr.c = c; for (int y = ty * 8; y < std::min(S.H, ty * 8 + 8); y++) for (int x = tx * 8; x < std::min(S.W, tx * 8 + 8); x++) renderPixel(S, F, tr, y * S.W + x, spp); if (st) { c[14] = __rdtsc() - q0; for (int k = 0; k < 16; k++) g_cst[k] += c[k]; } });
  }
  void tileError(std::vector<float>& e) override { int tw = (S.W + 7) / 8, th = (S.H + 7) / 8; e.resize((size_t)tw * th); parallelFor(tw * th, 256, [&](int i) { e[i] = tileErrAt(S, F, i % tw, i / tw); }); }
  KMask K{}; std::vector<float> mAcc; std::vector<uint32_t> mI, mM;
  bool maskBegin(const MaskJob& j, std::string&) override { mI = j.inst; mM = j.mtl; mAcc.assign((size_t)j.w * j.h * j.n * 2, 0.f); K = KMask{}; K.inst = mI.data(); K.mtl = mM.data(); K.n = j.n; K.ss = j.ss; K.w = j.w; K.h = j.h; memcpy(K.layer, j.layer, sizeof K.layer); memcpy(K.kind, j.kind, sizeof K.kind); K.acc = mAcc.data(); return true; }
  void maskPass(int s0, int spp) override { parallelFor(K.h, 2, [&](int y) { CpuTracer tr{top}; for (int x = 0; x < K.w; x++) for (int k = 0; k < spp; k++) maskSample(S, K, tr, x, y, s0 + k, K.acc + ((size_t)y * K.w + x) * K.n * 2); }); }
  void maskEnd(std::vector<float>* a) override { if (a) a->swap(mAcc); std::vector<float>().swap(mAcc); }
  bool fetch(int l, std::vector<float4>& o) override { if (buf[l].empty()) return false; o = buf[l]; return true; }
  bool fetchPlanes(std::vector<float>& o) override { o = pl; return F.pl != nullptr; }
  bool fetchLight(int g, std::vector<float>& o) override { if (!F.lg || g >= F.nLg) return false; size_t n = (size_t)F.lgN * 3; o.assign(lg.begin() + n * g, lg.begin() + n * (g + 1)); return true; }
  void fetchCount(std::vector<uint32_t>& o) override { o = cnt; }
  void fetchIds(bool m, std::vector<uint2>& o) override { o = m ? im : io; }
  void preview(std::vector<float4>& rgb, std::vector<float4>* al, std::vector<float4>* nr) override {
    int ss = std::max(1, hs->set.superSample), w = S.W / ss, h = S.H / ss; auto go = [&](std::vector<float4>& o, const float4* src) { o.resize((size_t)w * h); parallelFor(h, 16, [&](int y) { for (int x = 0; x < w; x++) { float4 a{0, 0, 0, 0}; float c = 0; for (int j = 0; j < ss; j++) for (int i = 0; i < ss; i++) { size_t p = (size_t)(y * ss + j) * S.W + x * ss + i; a.x += src[p].x; a.y += src[p].y; a.z += src[p].z; a.w += src[p].w; c += cnt[p]; } c = c > 0 ? 1 / c : 0; o[(size_t)y * w + x] = float4{a.x * c, a.y * c, a.z * c, a.w * c}; } }); };
    go(rgb, F.beauty); if (al) go(*al, F.albedo); if (nr) go(*nr, F.normal);
  }
};
std::unique_ptr<Backend> makeCpuBackend() { return std::make_unique<CpuBackend>(); }
