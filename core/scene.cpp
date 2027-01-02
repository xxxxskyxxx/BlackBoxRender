#include "scene.h"
#include <cstdarg>
#include <cstdio>
#include <mutex>
#include <set>
int sgForceFeat = 0;
std::function<void(const char*)> g_logSink;
float g_srgbLut[256];
static struct LutInit { LutInit() { for (int i = 0; i < 256; i++) { float c = i / 255.f; g_srgbLut[i] = c <= .04045f ? c / 12.92f : powf((c + .055f) / 1.055f, 2.4f); } } } s_lut;
void sgLog(const char* fmt, ...) { char b[2048]; va_list a; va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a); static std::mutex m; std::lock_guard<std::mutex> l(m); if (g_logSink) g_logSink(b); else { printf("%s\n", b); fflush(stdout); } }

// ---------------------------------------------------------------- 조명 트리
// 조명을 가까운 것끼리 둘씩 묶어 올라간다. 커널은 뿌리에서 내려가며 그 자리에 빛을 많이 줄 쪽을 고른다
namespace {
struct LCone { v3 ax; float co; bool two, any; float ce; };   // 묶인 조명들이 향하는 방향: 축과 벌어진 각의 cos
LCone coneJoin(const LCone& a, const LCone& b) {
  if (!a.any) return b; if (!b.any) return a; LCone r = a.co <= b.co ? a : b; const LCone& s = a.co <= b.co ? b : a; r.two = a.two || b.two; r.ce = std::min(a.ce, b.ce); if (r.co <= -1) return r;
  float ta = acosf(clampf(r.co, -1, 1)), tb = acosf(clampf(s.co, -1, 1)), td = acosf(clampf(dot(r.ax, s.ax), -1, 1)); if (std::min(td + tb, SG_PI) <= ta) return r;   // 큰 쪽이 작은 쪽을 품는다
  float to = (ta + td + tb) * .5f; if (to >= SG_PI) { r.co = -1; return r; } v3 k = cross(r.ax, s.ax); float kl = length(k); if (kl < 1e-12f) { r.co = -1; return r; }
  k = k / kl; float tr = to - ta, c = cosf(tr), sn = sinf(tr); r.ax = norm(r.ax * c + cross(k, r.ax) * sn + k * (dot(k, r.ax) * (1 - c))); r.co = cosf(to); return r; }
struct LItem { v3 lo, hi, ce; float pw; LCone cn; bool tri; };
struct LBuild {
  std::vector<LItem>& it; std::vector<uint32_t>& ix; std::vector<KLNode>& nd; std::vector<uint32_t>& bits; std::vector<float>& cdf; std::vector<float>& pin; std::vector<LCone> cone; uint32_t leafMax; std::atomic<uint32_t> next{1}; std::atomic<int> deep{0};
  static float area(v3 lo, v3 hi) { v3 d = hi - lo; return d.x > -1e29f ? 2 * (d.x * d.y + d.y * d.z + d.z * d.x) + 1e-3f * (d.x + d.y + d.z) * (d.x + d.y + d.z) : 0; }
  void go(int node, uint32_t b, uint32_t e, int depth, uint32_t path) {
    KLNode& N = nd[node]; v3 lo = V(1e30f), hi = V(-1e30f), clo = V(1e30f), chi = V(-1e30f); double pw = 0;
    for (uint32_t i = b; i < e; i++) { const LItem& q = it[ix[i]]; clo = V(std::min(clo.x, q.ce.x), std::min(clo.y, q.ce.y), std::min(clo.z, q.ce.z)); chi = V(std::max(chi.x, q.ce.x), std::max(chi.y, q.ce.y), std::max(chi.z, q.ce.z)); if (!(q.pw > 0)) continue; pw += q.pw; lo = V(std::min(lo.x, q.lo.x), std::min(lo.y, q.lo.y), std::min(lo.z, q.lo.z)); hi = V(std::max(hi.x, q.hi.x), std::max(hi.y, q.hi.y), std::max(hi.z, q.hi.z)); }
    if (!(pw > 0)) lo = hi = V(0); memcpy(N.lo, &lo, 12); memcpy(N.hi, &hi, 12); N.pw = (float)pw; N.axis = 0; N.cosO = -1; N.cosE = -1; N.cnt = 0;
    bool leaf = e - b == 1; if (!leaf && e - b <= leafMax) { leaf = true; for (uint32_t i = b; i < e && leaf; i++) leaf = it[ix[i]].tri; }   // 빛나는 삼각형은 가까운 것끼리 한 잎에 묶는다. 트리가 얕고 작아진다
    if (leaf) { N.child = ~(int32_t)b; N.cnt = (int32_t)(e - b); LCone c{V(0, 0, 1), 1, false, false, 0}; double acc = 0; for (uint32_t i = b; i < e; i++) { uint32_t l = ix[i]; bits[l] = path; if (it[l].pw > 0) { c = coneJoin(c, it[l].cn); acc += it[l].pw; } cdf[i] = (float)acc; }
      for (uint32_t i = b; i < e; i++) { cdf[i] = pw > 0 ? (float)(cdf[i] / pw) : 0.f; pin[ix[i]] = pw > 0 && it[ix[i]].pw > 0 ? (float)(it[ix[i]].pw / pw) : 0.f; } if (pw > 0) cdf[e - 1] = 1; if (e - b == 1 && pw > 0) pin[ix[b]] = 1;
      cone[node] = c; N.axis = octEnc(c.ax); N.cosO = c.co + (c.two ? 4.f : 0.f); N.cosE = c.ce; int dp = deep.load(); while (depth > dp && !deep.compare_exchange_weak(dp, depth)) {} return; }
    // 가장 긴 축을 16칸으로 나눠 (밝기 x 겉넓이)의 합이 가장 작은 자리에서 가른다
    v3 ext = chi - clo; int ax = ext.x >= ext.y && ext.x >= ext.z ? 0 : ext.y >= ext.z ? 1 : 2; float c0 = (&clo.x)[ax], cw = (&ext.x)[ax]; uint32_t n = e - b, mid = b + n / 2; int lg = 0; while ((1u << lg) < n) lg++;
    bool median = depth + lg >= 31 || !(cw > 0);
    if (!median) {
      const int NB = 16; struct Bin { v3 lo, hi; double pw; uint32_t n; } bin[NB]; for (auto& x : bin) { x.lo = V(1e30f); x.hi = V(-1e30f); x.pw = 0; x.n = 0; }
      auto at = [&](const LItem& q) { int k = (int)(((&q.ce.x)[ax] - c0) / cw * NB); return k < 0 ? 0 : k >= NB ? NB - 1 : k; };
      for (uint32_t i = b; i < e; i++) { const LItem& q = it[ix[i]]; Bin& x = bin[at(q)]; x.n++; if (!(q.pw > 0)) continue; x.pw += q.pw; x.lo = V(std::min(x.lo.x, q.lo.x), std::min(x.lo.y, q.lo.y), std::min(x.lo.z, q.lo.z)); x.hi = V(std::max(x.hi.x, q.hi.x), std::max(x.hi.y, q.hi.y), std::max(x.hi.z, q.hi.z)); }
      double rc[NB]; { v3 l = V(1e30f), h = V(-1e30f); double p = 0; for (int k = NB - 1; k > 0; k--) { l = V(std::min(l.x, bin[k].lo.x), std::min(l.y, bin[k].lo.y), std::min(l.z, bin[k].lo.z)); h = V(std::max(h.x, bin[k].hi.x), std::max(h.y, bin[k].hi.y), std::max(h.z, bin[k].hi.z)); p += bin[k].pw; rc[k] = p * area(l, h); } }
      double best = 1e300; int bk = -1; uint32_t nl = 0, bn = 0; { v3 l = V(1e30f), h = V(-1e30f); double p = 0; for (int k = 0; k < NB - 1; k++) { l = V(std::min(l.x, bin[k].lo.x), std::min(l.y, bin[k].lo.y), std::min(l.z, bin[k].lo.z)); h = V(std::max(h.x, bin[k].hi.x), std::max(h.y, bin[k].hi.y), std::max(h.z, bin[k].hi.z)); p += bin[k].pw; nl += bin[k].n; if (nl * 4 < n || (n - nl) * 4 < n) continue;   /* 한쪽이 1/4보다 작게 갈리면 트리가 깊어져 고르는 일이 느려진다 */
        double c = p * area(l, h) + rc[k + 1], bal = fabs((double)nl - n * .5) / n; c *= 1 + 1e-3 * bal; if (c < best) { best = c; bk = k; bn = nl; } } }
      if (bk < 0) median = true; else { auto m = std::partition(ix.begin() + b, ix.begin() + e, [&](uint32_t i) { return at(it[i]) <= bk; }); mid = (uint32_t)(m - ix.begin()); if (mid == b || mid == e) median = true; }
    }
    if (median) { mid = b + n / 2; std::nth_element(ix.begin() + b, ix.begin() + mid, ix.begin() + e, [&](uint32_t x, uint32_t y) { return (&it[x].ce.x)[ax] < (&it[y].ce.x)[ax]; }); }
    int L = (int)next.fetch_add(2), R = L + 1; N.child = L;
    if (depth < 4 && n > 50000) { std::thread t([&] { go(L, b, mid, depth + 1, path); }); go(R, mid, e, depth + 1, path | (1u << depth)); t.join(); } else { go(L, b, mid, depth + 1, path); go(R, mid, e, depth + 1, path | (1u << depth)); }
    cone[node] = coneJoin(cone[L], cone[R]); nd[node].axis = octEnc(cone[node].ax); nd[node].cosO = cone[node].co + (cone[node].two ? 4.f : 0.f); nd[node].cosE = cone[node].ce;
  }
};
}
static void buildLightTree(HScene& s, const std::vector<float>& w, const std::vector<float>& cosE) {
  auto& nd = s.lnodes; auto& bits = s.lbits; auto& ix = s.lord; size_t n = s.lights.size(); nd.clear(); bits.clear(); ix.clear(); s.lcdf.clear(); s.lpin.clear(); s.ltDepth = 0; if (n < 2 || n > 0x3fffffffu) return; std::vector<LItem> it(n); size_t nTri = 0; for (auto& l : s.lights) nTri += l.type == SGL_TRI;
  parallelFor((int)n, 4096, [&](int i) { const SgLight& l = s.lights[i]; LItem& q = it[i]; q.pw = w[i]; q.tri = l.type == SGL_TRI; q.cn.any = true; q.cn.two = (l.flags & SGLF_TWOSIDED) != 0; q.cn.co = 1; q.cn.ax = V(0, 0, 1); q.cn.ce = cosE[i];
    auto box = [&](std::initializer_list<v3> p) { q.lo = V(1e30f); q.hi = V(-1e30f); for (v3 a : p) { q.lo = V(std::min(q.lo.x, a.x), std::min(q.lo.y, a.y), std::min(q.lo.z, a.z)); q.hi = V(std::max(q.hi.x, a.x), std::max(q.hi.y, a.y), std::max(q.hi.z, a.z)); } };
    if (l.type == SGL_SPHERE) { v3 r = V(fabsf(l.radius)); q.lo = V(l.p) - r; q.hi = V(l.p) + r; if (cosE[i] > -1) q.cn.ax = norm(V(l.n)); else q.cn.co = -1; }   // 공 조명은 모든 방향으로 낸다. 스폿이나 IES가 걸렸으면 그 빛줄기만
    else if (l.type == SGL_TRI) { const SgInstance& I = s.insts[l.inst]; const HMesh& M = *s.meshes[I.mesh]; const uint32_t* id = M.idx + 3 * l.prim; v3 a = xfP(I.xform, V(M.P + 3 * id[0])), b = xfP(I.xform, V(M.P + 3 * id[1])), c = xfP(I.xform, V(M.P + 3 * id[2])); box({a, b, c}); v3 nn = cross(b - a, c - a); float nl = length(nn); if (nl > 0) q.cn.ax = nn * (l.radius / nl); else q.cn.co = -1; }
    else if (l.type == SGL_DISK) { v3 u = V(l.u), v = V(l.v), r = V(sqrtf(u.x * u.x + v.x * v.x), sqrtf(u.y * u.y + v.y * v.y), sqrtf(u.z * u.z + v.z * v.z)); q.lo = V(l.p) - r; q.hi = V(l.p) + r; q.cn.ax = norm(V(l.n)); }
    else { v3 p = V(l.p), u = V(l.u), v = V(l.v); box({p - u - v, p + u - v, p + u + v, p - u + v}); q.cn.ax = norm(V(l.n)); }
    if (!finite3(q.lo) || !finite3(q.hi) || !finite3(q.cn.ax) || !std::isfinite(q.pw)) { q.pw = 0; q.lo = q.hi = V(0); q.cn.ax = V(0, 0, 1); } q.ce = (q.lo + q.hi) * .5f; });
  ix.resize(n); for (size_t i = 0; i < n; i++) ix[i] = (uint32_t)i; nd.assign(2 * n - 1, KLNode{}); bits.assign(n, 0); s.lcdf.assign(n, 1.f); s.lpin.assign(n, 0.f);
  LBuild B{it, ix, nd, bits, s.lcdf, s.lpin, std::vector<LCone>(2 * n - 1), (uint32_t)std::max<size_t>(4, std::min<size_t>(64, nTri / 4096))}; B.go(0, 0, (uint32_t)n, 0, 0); nd.resize(B.next.load()); nd.shrink_to_fit(); s.ltDepth = B.deep.load();
}
void buildAlias(const std::vector<float>& w, std::vector<KAlias>& out) {
  size_t n = w.size(); out.assign(n, KAlias{1, 0, 0}); double sum = 0; for (float x : w) sum += x; if (!n) return;
  if (sum <= 0) { for (size_t i = 0; i < n; i++) out[i] = {1, (uint32_t)i, 1.f / n}; return; }
  std::vector<uint32_t> sm, lg; std::vector<double> p(n); for (size_t i = 0; i < n; i++) { out[i].pdf = (float)(w[i] / sum); out[i].alias = (uint32_t)i; p[i] = w[i] / sum * n; (p[i] < 1 ? sm : lg).push_back((uint32_t)i); }
  while (!sm.empty() && !lg.empty()) { uint32_t s = sm.back(), l = lg.back(); sm.pop_back(); out[s].q = (float)p[s]; out[s].alias = l; p[l] -= 1 - p[s]; if (p[l] < 1) { lg.pop_back(); sm.push_back(l); } }
  for (uint32_t i : sm) out[i].q = 1; for (uint32_t i : lg) out[i].q = 1;
}

std::vector<int> HScene::matsOf(const std::vector<uint8_t>& hit) const {
  std::vector<uint8_t> um(mats.size(), 0); std::vector<int> o;
  for (size_t i = 0; i < insts.size(); i++) if (hit[i] && insts[i].matCount > 0) { auto& I = insts[i]; auto& M = *meshes[I.mesh]; uint16_t last = 0; for (uint32_t t = 0; t < M.h.nTris; t++) if (t == 0 || M.mat[t] != last) { last = M.mat[t]; um[matTable[I.matOffset + last % I.matCount]] = 1; } }
  for (int r = 0; r < 3; r++) for (size_t i = 0; i < mats.size(); i++) if (um[i]) for (int k = 0; k < sgSubN(mats[i]); k++) if (int b = mats[i].blendMat[k]; b >= 0) um[b] = 1;
  for (size_t i = 0; i < um.size(); i++) if (um[i]) o.push_back((int)i); return o; }
bool HScene::load(const uint8_t* p, size_t n, SceneCache* cache) {
  sgDefault(set); sgDefault(cam); sgDefault(env); sgDefault(post);
  auto fh = (const SgFileHeader*)p; if (n < sizeof *fh || fh->magic != SGS_MAGIC) { error = "Not a BLACK BOX RENDER scene file"; return false; }
  if (fh->version != SGS_VERSION) { error = "The plugin and engine versions differ. Please reinstall"; return false; }
  std::vector<SgGroupInfo> gi; std::vector<SgGroup> gr; size_t o = sizeof *fh; n = (size_t)std::min<uint64_t>(n, fh->totalSize);
  while (o + sizeof(SgChunk) <= n) {
    auto c = (const SgChunk*)(p + o); o += sizeof(SgChunk); const uint8_t* d = p + o; size_t sz = (size_t)c->size; if (sz > n - o) { error = "The scene data is truncated"; return false; } o += (sz + 7) & ~size_t(7);
    auto arr = [&](auto& v) { using T = typename std::decay<decltype(v)>::type::value_type; v.resize(sz / sizeof(T)); if (!v.empty()) memcpy(v.data(), d, v.size() * sizeof(T)); };
    auto one = [&](auto& v) { memcpy(&v, d, std::min(sz, sizeof v)); };
    switch (c->type) {
      case SGC_SETTINGS: one(set); break; case SGC_CAMERA: one(cam); break; case SGC_ENV: one(env); break; case SGC_POST: one(post); hasPost = true; break; case SGC_LIGHTMIX: mixText.assign((const char*)d, strnlen((const char*)d, sz)); hasMix = true; break; case SGC_GROUPS: arr(gr); break; case SGC_GROUPINFO: arr(gi); break;
      case SGC_INSTANCES: arr(insts); break; case SGC_MATTABLE: arr(matTable); break; case SGC_MATERIALS: arr(mats); break; case SGC_TEXNODES: arr(texs); break; case SGC_LIGHTS: arr(lights); break; case SGC_CLIPS: arr(clips); break; case SGC_CUTS: arr(cutSegs); break; case SGC_DECALS: arr(decals); break; case SGC_NODELISTS: arr(nodeLists); break;
      case SGC_MESH: {
        auto h = (const SgMeshHeader*)d; if (sz < sizeof *h) { error = "Mesh data error"; return false; }
        if (!h->dataFollows) { auto it = cache ? cache->meshes.find(h->hash) : decltype(cache->meshes.find(0)){}; if (!cache || it == cache->meshes.end()) { error = "Mesh cache mismatch"; return false; } meshes.push_back(it->second); break; }
        size_t need = (size_t)h->nVerts * 12 + (size_t)h->nTris * (12 + 12 + 2 + ((h->flags & 1) ? 24 : 0) + ((h->flags & 2) ? 24 : 0)); if (sz < sizeof *h + need) { error = "Mesh data size error"; return false; }
        auto m = std::make_shared<HMesh>(); m->h = *h; m->data.assign(d + sizeof *h, d + sizeof *h + need); const uint8_t* q = m->data.data();
        m->P = (const float*)q; q += (size_t)h->nVerts * 12; m->idx = (const uint32_t*)q; q += (size_t)h->nTris * 12; m->octN = (const uint32_t*)q; q += (size_t)h->nTris * 12;
        m->uv0 = (h->flags & 1) ? (const float*)q : nullptr; if (h->flags & 1) q += (size_t)h->nTris * 24; m->uv1 = (h->flags & 2) ? (const float*)q : nullptr; if (h->flags & 2) q += (size_t)h->nTris * 24; m->mat = (const uint16_t*)q;
        if ((h->flags & 4) && sz >= sizeof *h + need + (size_t)h->nTris * 4) { m->poly.resize(h->nTris); memcpy(m->poly.data(), d + sizeof *h + need, (size_t)h->nTris * 4); }
        for (size_t i = 0; i < (size_t)h->nTris * 3; i++) if (m->idx[i] >= h->nVerts) { error = "Mesh index error"; return false; }
        meshes.push_back(m); if (cache && h->hash) cache->meshes[h->hash] = m; break; }
      case SGC_IMAGE: {
        auto h = (const SgImageHeader*)d; if (sz < sizeof *h) { error = "Image data error"; return false; }
        if (!h->dataFollows) { if (!cache || !cache->images.count(h->hash)) { error = "Image cache mismatch"; return false; } images.push_back(cache->images[h->hash]); break; }
        size_t need = (size_t)h->w * h->h * (h->fmt == SGI_RGBA16F ? 8 : 4); if (!h->w || !h->h || sz < sizeof *h + need) { error = "Image size error"; return false; }
        auto m = std::make_shared<HImage>(); m->h = *h; m->px.assign(d + sizeof *h, d + sizeof *h + need); images.push_back(m); if (cache && h->hash) cache->images[h->hash] = m; break; }
      case SGC_NAMES: { const char* q = (const char*)d; const char* e = q + sz; while (q < e) { size_t l = strnlen(q, e - q); names.emplace_back(q, l); q += l + 1; if ((int)names.size() >= (int)c->count) break; } break; }
      case SGC_MASKS: { const uint8_t* q = d; for (uint32_t i = 0; i < c->count && q + sizeof(SgMaskHeader) <= d + sz; i++) { auto h = (const SgMaskHeader*)q; q += sizeof *h; HMask m; m.name = std::to_string(h->name); m.kind = h->kind; m.fx = h->_pad ? h->_pad & 15 : MFX_OBJECT; if (q + (size_t)h->count * 4 > d + sz) break; m.ids.assign((const int*)q, (const int*)q + h->count); q += (size_t)h->count * 4; masks.push_back(m); } break; }
    }
  }
  for (auto& m : masks) m.name = nameOf(atoi(m.name.c_str()));
  for (auto& m : masks) if (m.kind == 2) { std::vector<uint8_t> hit(insts.size(), 0); for (size_t i = 0; i < insts.size(); i++) if (insts[i].light < 0) for (int n : m.ids) if (n == insts[i].nodeId) hit[i] = 1; m.ids = matsOf(hit); m.kind = 1; }
  for (auto& g : gr) { GroupInfo q; q.key = g.key; q.name = nameOf(g.name); q.count = g.count; q.kind = g.kind; q.num = g.num; if (size_t i = groups.size(); i < gi.size()) { for (int c = 0; c < 3; c++) q.color[c] = gi[i].color[c] >= 0 && gi[i].color[c] <= 1 ? gi[i].color[c] : 1; q.hdr = gi[i].hdr != 0; } groups.push_back(q); }
  set.numGroups = std::max(1, groups.empty() ? set.numGroups : (int)groups.size()); for (int i = (int)groups.size(); i < set.numGroups; i++) { GroupInfo q; q.key = i + 1; q.kind = SGK_NUMBER; q.num = i; groups.push_back(q); } for (size_t i = 0; i < groups.size(); i++) if (groups[i].name.empty()) groups[i].name = "Light Group " + std::to_string(i + 1);
  if (cache) { // 이번 장면에서 쓰지 않은 항목은 버린다(플러그인도 같은 규칙을 쓴다)
    std::unordered_map<uint64_t, std::shared_ptr<HMesh>> a; for (auto& m : meshes) a[m->h.hash] = m; cache->meshes.swap(a); std::unordered_map<uint64_t, std::shared_ptr<HImage>> b; for (auto& m : images) b[m->h.hash] = m; cache->images.swap(b); }
  cache_ = cache; memcpy(region0, set.region, sizeof region0); finalize(); return error.empty();
}

// IES 분포: 모든 방향으로 고르게 낼 때에 견준 평균 세기(avg)와, 최대의 2% 넘게 내는 가장 바깥 각의 cos(cut)
static void iesInfo(const HScene& s, int img, float& avg, float& cut) {
  avg = 1; cut = -1; if (img < 0 || img >= (int)s.images.size()) return; const HImage& I = *s.images[img]; KImage k{0, I.px.data(), (int)I.h.w, (int)I.h.h, (int)I.h.fmt, 0}; if (k.w < 2 || k.h < 1) return;
  std::vector<float> row(k.w, 0.f), top(k.w, 0.f); float mx = 0; for (int x = 0; x < k.w; x++) { for (int y = 0; y < k.h; y++) { float v = texelAt(k, x, y).x; row[x] += v / k.h; top[x] = std::max(top[x], v); } mx = std::max(mx, top[x]); }
  double a = 0, ws = 0; int last = 0; for (int x = 0; x < k.w; x++) { double sn = sin((x + .5) / k.w * SG_PI); a += row[x] * sn; ws += sn; if (top[x] > .02f * mx) last = x; }
  avg = (float)std::max(a / ws, 1e-4); cut = last + 2 >= k.w ? -1.f : cosf((last + 2.f) / k.w * SG_PI);
}
static float texAvg(const HScene& s, int t, int dep = 0) { // 조명 세기 추정용 평균 밝기
  if (t < 0 || t >= (int)s.texs.size() || dep > 8) return 1; const SgTexNode& n = s.texs[t];
  if (n.type == SGT_LAYERS && n.image > 0) { float a = 0; for (int i = 0; i < n.image; i++) { auto& q = s.texs[n.texA + i]; float b = q.texA >= 0 ? texAvg(s, q.texA, dep + 1) : lum(V(q.colA)), k = q.amount * (q.texM >= 0 ? std::min(1.f, texAvg(s, q.texM, dep + 1)) : 1.f); a = mixMode(V(a), V(b), q.mode, std::min(1.f, std::max(0.f, k))).x; } return std::max(.02f, a * lum(V(n.mul)) + lum(V(n.add))); }
  if (n.type == SGT_MULTI && n.image > 0) { float a = 0; int k = std::min(n.image, 64); for (int i = 0; i < k; i++) { auto& q = s.texs[n.texA + i]; a += q.texA >= 0 ? texAvg(s, q.texA, dep + 1) : lum(V(q.colA)); } return std::max(.02f, a / k); }
  if (n.type == SGT_CC) return std::max(.02f, (n.texA >= 0 ? texAvg(s, n.texA, dep + 1) : lum(V(n.colA))) * n.scale * lum(V(n.mul))); if (n.type != SGT_IMAGE) return std::max(.05f, lum(mix(V(n.colA), V(n.colB), .5f))); if (n.image < 0) return 1; const HImage& I = *s.images[n.image]; KImage k{0, I.px.data(), (int)I.h.w, (int)I.h.h, (int)I.h.fmt, 0};
  double a = 0; for (int i = 0; i < 1024; i++) { auto p = texelAt(k, (int)((i * .6180339887) * k.w) % k.w, (i * k.h) / 1024); a += lum(V(p.x, p.y, p.z)); } return (float)std::max(a / 1024, 1e-4);
}
static void gradeEnv(const SgEnv& e, std::vector<float4>& px, int& W, int& H);
void HScene::finalize() {
  if (mats.empty()) { SgMaterial m; sgDefault(m); mats.push_back(m); }
  auto okTex = [&](int& t) { if (t >= (int)texs.size()) t = -1; };
  for (auto& t : texs) { okTex(t.texA); okTex(t.texB); okTex(t.texM); if (t.type == SGT_IMAGE && t.image >= (int)images.size()) t.image = -1; }
  for (auto& t : texs) if ((t.type == SGT_MULTI || t.type == SGT_LAYERS) && (t.texA < 0 || t.image <= 0 || t.image > (int)texs.size() - t.texA)) { t.type = SGT_CONST; t.image = 0; t.texA = t.texB = t.texM = -1; }   /* 층이 없거나 범위를 벗어난 묶음은 단색으로 바꾼다. 더해서 견주면 큰 수에서 넘친다 */
  for (auto& t : texs) if (t.type == SGT_LAYERS) { /* 범프의 간격은 아래층부터 처음 나오는 그림이나 노이즈에 맞춘다 */ std::function<int(int, int)> leaf = [&](int i, int d) -> int { if (i < 0 || d > 8) return -1; const SgTexNode& n = texs[i]; if (n.type == SGT_IMAGE || n.type == SGT_NOISE) return i; if (n.type == SGT_MULTI || n.type == SGT_LAYERS) { for (int k = 0; k < n.image; k++) { int r = leaf(texs[n.texA + k].texA, d + 1); if (r >= 0) return r; } for (int k = 0; k < n.image; k++) { int r = leaf(texs[n.texA + k].texM, d + 1); if (r >= 0) return r; } return -1; } int r = leaf(n.texA, d + 1); if (r < 0) r = leaf(n.texB, d + 1); if (r < 0 && n.type == SGT_MIX) r = leaf(n.texM, d + 1); return r; }; t.texB = -1; t.texB = leaf((int)(&t - texs.data()), 0); }
  for (auto& t : texs) if (t.type == SGT_NOISE && t.mode > 0 && (t.texA < 0 || t.mode > 4)) t.mode = 0;   /* 좌표 행렬을 잃은 노이즈는 예전 방식으로 */
  for (auto& t : texs) if ((t.type == SGT_IMAGE || t.type == SGT_NOISE) && t.texM >= 0 && texs[t.texM].type != SGT_UVRAND) t.texM = -1;
  bool byElem = false; byPoly = false; for (auto& t : texs) { byElem |= (t.type == SGT_MULTI || t.type == SGT_UVRAND) && t.mode == SGR_ELEMENT; byPoly |= (t.type == SGT_MULTI || t.type == SGT_UVRAND) && t.mode == SGR_POLY; }
  if (byElem) { std::vector<HMesh*> v; std::set<HMesh*> seen; for (auto& m : meshes) if (m->elem.empty() && m->h.nTris && seen.insert(m.get()).second) v.push_back(m.get());
    parallelFor((int)v.size(), 1, [&](int i) { HMesh& m = *v[i]; std::vector<uint32_t> p(m.h.nVerts); for (uint32_t k = 0; k < m.h.nVerts; k++) p[k] = k; auto root = [&](uint32_t a) { while (p[a] != a) a = p[a] = p[p[a]]; return a; };
      for (uint32_t f = 0; f < m.h.nTris; f++) for (int k = 1; k < 3; k++) { uint32_t a = root(m.idx[3 * f]), b = root(m.idx[3 * f + k]); if (a < b) p[b] = a; else p[a] = b; } m.elem.resize(m.h.nTris); for (uint32_t f = 0; f < m.h.nTris; f++) m.elem[f] = root(m.idx[3 * f]); }); }
  for (auto& m : mats) okTex(m.dispTex); for (auto& m : mats) okTex(m.opacity.tex); displace(); carve();
  auto vary = [&](const SgParam& p) { return p.tex >= 0 ? true : false; };
  int hasTr = 0;
  for (auto& m : mats) {
    for (SgParam* p : {&m.base, &m.metal, &m.rough, &m.spec, &m.trans, &m.transColor, &m.transl, &m.translColor, &m.coat, &m.coatRough, &m.sheen, &m.aniso, &m.anisoRot, &m.emission, &m.opacity, &m.sss}) okTex(p->tex); okTex(m.bumpTex); okTex(m.normalTex); for (auto& q : m.blendMask) okTex(q.tex);
    { // 이 재질이 쓰는 AO 맵을 모은다(최대 4개)
      int n = 0; for (int& q : m.aoTex) q = -1; std::set<int> seen; std::function<void(int)> walk = [&](int i) { if (i < 0 || i >= (int)texs.size() || !seen.insert(i).second) return; const SgTexNode& t = texs[i]; if (t.type == SGT_IMAGE || t.type == SGT_NOISE || t.type == SGT_UVRAND) return; if (t.type == SGT_AO && n < 4) m.aoTex[n++] = i;
        if (t.type == SGT_MULTI || t.type == SGT_LAYERS) for (int k = 0; k < t.image; k++) { walk(texs[t.texA + k].texA); if (t.type == SGT_LAYERS) walk(texs[t.texA + k].texM); } else walk(t.texA); walk(t.texB); if (t.type == SGT_MIX) walk(t.texM); };
      for (const SgParam* p : {&m.base, &m.metal, &m.rough, &m.spec, &m.trans, &m.transColor, &m.transl, &m.translColor, &m.coat, &m.coatRough, &m.sheen, &m.aniso, &m.anisoRot, &m.emission, &m.opacity, &m.sss}) walk(p->tex); walk(m.bumpTex); for (int k = 0; k < m.blendN; k++) walk(m.blendMask[k].tex); }
    m.flags &= ~(SGMF_TRANSPARENT | SGMF_EMISSIVE); if (vary(m.opacity) || m.opacity.v[0] < 1 || vary(m.trans) || m.trans.v[0] > 0) m.flags |= SGMF_TRANSPARENT;
    if (m.emissionMul > 0 && (vary(m.emission) || std::max({m.emission.v[0], m.emission.v[1], m.emission.v[2]}) > 0)) m.flags |= SGMF_EMISSIVE; for (int i = 0; i < 4; i++) if (m.blendMat[i] >= (int)mats.size()) m.blendMat[i] = -1; }
  std::function<int(int, int)> mf = [&](int i, int d) { int f = mats[i].flags; if (d < 3 && sgSubN(mats[i]) > 0) for (int k = 0; k < 4; k++) if (mats[i].blendMat[k] >= 0) f |= mf(mats[i].blendMat[k], d + 1) & SGMF_TRANSPARENT; return f; };
  std::vector<int> fl(mats.size()); for (size_t i = 0; i < mats.size(); i++) fl[i] = mf((int)i, 0);
  for (auto& t : matTable) if (t < 0 || t >= (int)mats.size()) t = 0;
  bmin = V(1e30f); bmax = V(-1e30f); visMask.resize(insts.size()); std::vector<float> w, wt, wce; /* w: 조명이 내는 빛의 양(밝기 표), wt: 가장 센 방향의 세기(트리), wce: 빛줄기 끝 각의 cos(트리) */ for (auto& l : lights) { okTex(l.tex); if (l.ies >= (int)images.size()) l.ies = -1; }
  // 조명 그룹과 재질 발광 → 조명 목록
  size_t base = lights.size(); for (size_t i = 0; i < base; i++) { auto& l = lights[i]; float a = l.type == SGL_SPHERE ? 4 * SG_PI * l.radius * l.radius : l.area; if (l.type == SGL_SPHERE) l.area = a; bool sph = l.type == SGL_SPHERE; float pk = sph ? .25f : 1.f, fx = 1, ce = sph ? -1.f : 0.f;   // pk: 가장 센 방향의 세기(공은 겉넓이의 1/4만 보인다), fx: 사방으로(면이면 앞쪽으로) 다 낼 때에 견준 빛의 양, ce: 빛줄기 끝 각의 cos(조명 트리용). 좁은 빛줄기를 사방으로 내는 것처럼 세면 표본이 그쪽으로 몰려, 정작 방을 밝히는 조명에 노이즈가 많아진다
    if (l.ies >= 0) { float av, cut; iesInfo(*this, l.ies, av, cut); fx *= sph ? av : std::min(1.f, 4 * av); ce = std::max(ce, cut); }
    if (l.spotCos0 > -1) { float c = std::min(1.f, .5f * (l.spotCos0 + l.spotCos1)); fx *= std::max(1e-4f, sph ? .5f * (1 - c) : 1 - c * c * (c > 0)); ce = std::max(ce, std::min(l.spotCos0, l.spotCos1) - .02f); }
    if (!sph && l.directional > 0) { float e = 1.f / std::max(1.02f - l.directional, .02f) - 1.f; if (e > 0) { ce = std::max(ce, powf(.01f, 1 / e) - .02f); pk *= (e + 2) * .5f; } }
    float b = lum(V(l.L)) * a * texAvg(*this, l.tex); w.push_back(b * fx); wt.push_back(b * pk); wce.push_back(ce); }
  std::vector<std::pair<v3, v3>> boxes(meshes.size(), {V(1e30f), V(-1e30f)}); // 같은 메시를 수십만 번 놓아도 꼭짓점은 한 번만 훑는다
  for (size_t i = 0; i < insts.size(); i++) {
    SgInstance& I = insts[i]; if (I.mesh < 0 || I.mesh >= (int)meshes.size()) { error = "Instance mesh index error"; return; } if (I.matOffset < 0 || I.matOffset + I.matCount > (int)matTable.size()) { error = "Material table range error"; return; }
    const HMesh& M = *meshes[I.mesh]; I._pad = 0; int v = 0; bool tr = false, em = false; for (int k = 0; k < I.matCount; k++) { int f = fl[matTable[I.matOffset + k]]; tr |= (f & SGMF_TRANSPARENT) != 0; em |= (f & SGMF_EMISSIVE) != 0; }
    if (I.light >= (int)base) I.light = -1; if (I.vis & SGV_CAMERA) v |= VM_CAMERA; if (I.vis & SGV_REFLECT) v |= VM_REFLECT; if (((I.vis >> 1) ^ (I.vis >> 5)) & 1) v |= VM_REFRACT; if (I.light >= 0 && (lights[I.light].flags & (SGLF_NOREFL | SGLF_NOREFR))) v |= VM_REFLECT | VM_REFRACT; /* 커널이 재질마다 가려서 뺀다 */ if (I.vis & SGV_GI) v |= VM_GI; if ((I.vis & SGV_SHADOW) && I.light < 0) v |= tr ? VM_TRANSP : VM_OPAQUE; if (tr) hasTr = 1; visMask[i] = v;
    if (I.light >= 0) { auto& l = lights[I.light]; l.inst = (int)i;
      if (l.type == SGL_RECT || l.type == SGL_DISK) { // 천장이나 벽에 딱 붙인 조명이 면과 겹쳐 깜빡이지 않게 빛 나는 쪽으로 0.02 mm 띄운다
        float c = std::max({fabsf(l.p[0]), fabsf(l.p[1]), fabsf(l.p[2])}), d = std::max(5e-6f * c, 2e-5f / std::max(set.unitMeters, 1e-6f)); for (int q = 0; q < 3; q++) { l.p[q] += l.n[q] * d; I.xform[q * 4 + 3] += l.n[q] * d; } }
      continue; }
    auto& bb = boxes[I.mesh]; v3 &a = bb.first, &b = bb.second; if (a.x > b.x) for (uint32_t k = 0; k < M.h.nVerts; k++) { v3 q = V(M.P + 3 * k); a = V(std::min(a.x, q.x), std::min(a.y, q.y), std::min(a.z, q.z)); b = V(std::max(b.x, q.x), std::max(b.y, q.y), std::max(b.z, q.z)); }
    if (M.h.nVerts) for (int c = 0; c < 8; c++) { v3 q = xfP(I.xform, V(c & 1 ? a.x : b.x, c & 2 ? a.y : b.y, c & 4 ? a.z : b.z)); bmin = V(std::min(bmin.x, q.x), std::min(bmin.y, q.y), std::min(bmin.z, q.z)); bmax = V(std::max(bmax.x, q.x), std::max(bmax.y, q.y), std::max(bmax.z, q.z)); }
    if (em && I.matCount > 0 && M.h.nTris < 2000000) {
      const float* x = I.xform; float det = dot(cross(V(x[0], x[4], x[8]), V(x[1], x[5], x[9])), V(x[2], x[6], x[10])); std::unordered_map<int, float> av; I._pad = (float)(lights.size() + 1);
      for (uint32_t t = 0; t < M.h.nTris; t++) { int m = matTable[I.matOffset + M.mat[t] % I.matCount]; const SgMaterial& T = mats[m]; SgLight l{}; l.type = SGL_TRI; l.inst = (int)i; l.prim = t; l.tex = l.ies = -1; l.spotCos0 = -2; l.radius = det < 0 ? -1.f : 1.f; l.group = T.group; l.name = I.objName; l.flags = (I.vis >> 3) & (SGLF_NOREFL | SGLF_NOREFR);
        v3 p0 = xfP(x, V(M.P + 3 * M.idx[3 * t])), p1 = xfP(x, V(M.P + 3 * M.idx[3 * t + 1])), p2 = xfP(x, V(M.P + 3 * M.idx[3 * t + 2])); l.area = .5f * length(cross(p1 - p0, p2 - p0)); float L = 0;
        if (T.flags & SGMF_EMISSIVE) { if (!av.count(m)) av[m] = T.emission.tex >= 0 ? texAvg(*this, T.emission.tex) * T.emissionMul : lum(V(T.emission.v)) * T.emissionMul; L = av[m]; if (T.flags & SGMF_THIN) l.flags |= SGLF_TWOSIDED; }
        w.push_back(l.area > 1e-20f ? L * l.area : 0.f); wt.push_back(w.back()); wce.push_back(0.f); lights.push_back(l); }
    }
  }
  if (getenv("SKYGI_LTLOG")) {   // 점검용: 어떤 물체가 조명을 얼마나 만드는지 적는다
    double tot = 0; for (float x : w) tot += x; struct E { std::string n; size_t cnt = 0; double pw = 0; int type = 0; }; std::vector<E> es; std::unordered_map<long long, size_t> at;
    for (size_t i = 0; i < lights.size(); i++) { const SgLight& l = lights[i]; long long key = l.type == SGL_TRI ? l.inst : -1 - (long long)i; if (!at.count(key)) { at[key] = es.size(); es.push_back({nameOf(l.name), 0, 0, l.type}); } E& e = es[at[key]]; e.cnt++; e.pw += w[i]; }
    std::sort(es.begin(), es.end(), [](const E& a, const E& b) { return a.pw > b.pw; }); sgLog("LTLOG %zu lights (%zu shapes), %zu sources, total power %g", lights.size(), base, es.size(), tot);
    for (size_t i = 0; i < base && i < 6; i++) { const SgLight& l = lights[i]; const SgImageHeader* im = l.ies >= 0 ? &images[l.ies]->h : nullptr; sgLog("LTLOG shape %zu type %d r %g area %g L %g %g %g ies %d (%dx%d) spot %g %g dir %g flags %d p %g %g %g n %g %g %g unit %g", i, l.type, l.radius, l.area, l.L[0], l.L[1], l.L[2], l.ies, im ? (int)im->w : 0, im ? (int)im->h : 0, l.spotCos0, l.spotCos1, l.directional, l.flags, l.p[0], l.p[1], l.p[2], l.n[0], l.n[1], l.n[2], set.unitMeters); }
    for (size_t i = 0; i < es.size() && i < 40; i++) sgLog("LTLOG %5.1f%% type %d  %8zu  %s", tot > 0 ? 100 * es[i].pw / tot : 0, es[i].type, es[i].cnt, es[i].n.c_str()); }
  double lw = 0; for (float x : w) lw += x; buildAlias(w, lightAlias); bool local = lw > 0; { auto t0 = std::chrono::steady_clock::now(); lnodes.clear(); lbits.clear(); lord.clear(); lcdf.clear(); lpin.clear(); ltDepth = 0; { // 조명 트리는 조명 고르는 계산을 5~20% 늘린다. 세기가 비슷한 조명이 많고(eff) 장면에 넓게 퍼져 있을 때(spread)만 이득이라 그때만 만든다
      double s2 = 0; for (float x : w) s2 += (double)x * x; double eff = s2 > 0 ? lw * lw / s2 : 0, sd = 0; v3 c = V(0); auto ctr = [&](const SgLight& l) { if (l.type != SGL_TRI) return V(l.p); const SgInstance& I = insts[l.inst]; const HMesh& M = *meshes[I.mesh]; return xfP(I.xform, V(M.P + 3 * M.idx[3 * l.prim])); };
      if (local && eff >= 32) { for (size_t i = 0; i < lights.size(); i++) if (w[i] > 0) c = c + ctr(lights[i]) * (float)(w[i] / lw); for (size_t i = 0; i < lights.size(); i++) if (w[i] > 0) { v3 d = ctr(lights[i]) - c; sd += dot(d, d) * (w[i] / lw); } }
      double spread = sqrt(sd) / std::max(.5f * length(bmax - bmin), 1e-9f); const char* ev = getenv("SKYGI_TREE"); if (local && (ev ? atoi(ev) != 0 : eff >= 32 && spread >= .05)) buildLightTree(*this, wt, wce);
      if (getenv("SKYGI_LTLOG")) sgLog("LTLOG effective lights %.1f, spread %.3f", eff, spread); } double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); if (sec > .3 || getenv("SKYGI_LTLOG")) sgLog("Light tree: %zu lights, %zu nodes, depth %d, %.2f s", lights.size(), lnodes.size(), ltDepth, sec); }
  // 환경
  v3 sunE = V(0); bool sun = env.sunOn != 0; float rot = env.rotation;
  if (env.mode == 2) { envW = 1024; envH = 512; bakeSky(env, envW, envH, envPx, sunE); rot = 0; }
  else if (env.mode == 1 && env.image >= 0 && env.image < (int)images.size()) {
    const HImage& I = *images[env.image]; KImage k{0, I.px.data(), (int)I.h.w, (int)I.h.h, (int)I.h.fmt, 0}; int ds = 1; while (k.w / ds > 4096) ds *= 2; envW = k.w / ds; envH = std::max(1, k.h / ds); envPx.resize((size_t)envW * envH); v3 c = V(env.color) * env.mul;
    parallelFor(envH, 8, [&](int y) { for (int x = 0; x < envW; x++) { v3 a = V(0); for (int j = 0; j < ds; j++) for (int i = 0; i < ds; i++) { auto t = texelAt(k, x * ds + i, y * ds + j); a += V(t.x, t.y, t.z); } a = a * c / (float)(ds * ds); if (!finite3(a)) a = V(0); float4 f; f.x = a.x; f.y = a.y; f.z = a.z; f.w = 1; envPx[(size_t)y * envW + x] = f; } });
    auto dirOf = [&](int x, int y) { float p = ((x + .5f) / envW - .5f) * 2 * SG_PI, t = (y + .5f) / envH * SG_PI; return V(sinf(t) * cosf(p), sinf(t) * sinf(p), cosf(t)); };
    if (env.cutAngle > 0) { v3 c = norm(V(env.cutDir)); float a0 = env.cutAngle, a1 = a0 * 1.5f, c2 = cosf(a1 * 1.12f); v3 av = V(0); double n = 0; for (int y = 0; y < envH; y++) { float st = sinf((y + .5f) / envH * SG_PI); for (int x = 0; x < envW; x++) { v3 d = dirOf(x, y); float q = dot(d, c); if (q > c2 && q < cosf(a1) && d.z > -.02f) { auto& f = envPx[(size_t)y * envW + x]; av += V(f.x, f.y, f.z) * st; n += st; } } }
      if (n > 0) { av = av / (float)n; for (int y = 0; y < envH; y++) for (int x = 0; x < envW; x++) { float q = dot(dirOf(x, y), c); if (q <= cosf(a1)) continue; float an = acosf(std::min(1.f, q)), w = clampf((an - a0) / (a1 - a0), 0, 1); w = w * w * (3 - 2 * w); auto& f = envPx[(size_t)y * envW + x]; v3 o = V(f.x, f.y, f.z), m = av * (1 + 2.5f * expf(-an * an / (a0 * a0 * .35f))); /* 눈부심처럼 가운데로 갈수록 밝게 */ if (lum(o) <= lum(m)) continue; m = o * (lum(m) / lum(o)); /* 구름 결과 색은 남기고 밝기만 낮춘다 */ o = m * (1 - w) + o * w; f.x = o.x; f.y = o.y; f.z = o.z; } } }
    if (env.matchSky > 0) { auto flux = [](const std::vector<float4>& p, int W, int H) { double s = 0; for (int y = 0; y < H / 2; y++) { float t = (y + .5f) / H * SG_PI; for (int x = 0; x < W; x++) { auto& f = p[(size_t)y * W + x]; s += lum(V(f.x, f.y, f.z)) * sinf(t) * cosf(t); } } return s / ((double)W * H); };
      SgEnv e = env; e.mode = 2; e.mul = e.skyMul = 1; std::vector<float4> t; v3 q; bakeSky(e, 128, 64, t, q); double a = flux(envPx, envW, envH), b = flux(t, 128, 64); if (a > 0) { float g = (float)(b / a) * env.matchSky; for (auto& f : envPx) { f.x *= g; f.y *= g; f.z *= g; } } }
    if (env.grade) gradeEnv(env, envPx, envW, envH);
  } else { envW = 4; envH = 2; v3 c = V(env.color) * env.mul; float4 f; f.x = c.x; f.y = c.y; f.z = c.z; f.w = 1; envPx.assign(8, f); }
  if (sun && env.mode != 2) { std::vector<float4> t; SgEnv e = env; bakeSky(e, 64, 32, t, sunE); }
  std::vector<float> ew((size_t)envW * envH); double es = 0; for (int y = 0; y < envH; y++) { float st = sinf((y + .5f) / envH * SG_PI); for (int x = 0; x < envW; x++) { auto& f = envPx[(size_t)y * envW + x]; float q = std::max(0.f, lum(V(f.x, f.y, f.z))) * st; ew[(size_t)y * envW + x] = q; es += q; } }
  bool envOn = es > 0; buildAlias(ew, envAlias);
  int feat = sgForceFeat;   // 이 장면이 쓰는 기능
  for (auto& t : texs) { if (t.type == SGT_UVRAND) feat |= FT_UVR; else if (t.type == SGT_NOISE && t.mode > 0) feat |= FT_TREE; else if (!isLeafTex(t.type)) feat |= FT_TREE | (t.type == SGT_AO ? FT_AO : 0); }
  for (auto& m : mats) { if (m.sssRadius > 0 && (m.sss.v[0] > 0 || m.sss.tex >= 0)) feat |= FT_SSS; if (m.roundR > 0) feat |= FT_ROUND; }
  // 빠른 caustics: caustics를 켠 재질을 쓰는 면을 넓이에 비례해 고를 수 있게 늘어놓는다(겹친 재질은 안쪽 층 하나라도 켜져 있으면 넣는다)
  ctri.clear(); cpArea = 0; wantCp = false;
  if (set.caustics) { std::vector<char> mf(mats.size(), 0); for (size_t i = 0; i < mats.size(); i++) { std::vector<int> st{(int)i}; for (int d = 0; d < 16 && !st.empty() && !mf[i]; d++) { int m = st.back(); st.pop_back(); if (m < 0 || m >= (int)mats.size()) continue; if (mats[m].flags & SGMF_CAUSTICS) mf[i] = 1; int nb = (mats[m].flags & SGMF_SWITCH) ? 4 : std::min(mats[m].blendN, 4); for (int j = 0; j < nb; j++) if (mats[m].blendMat[j] != m) st.push_back(mats[m].blendMat[j]); } }
    bool any = false; for (char c : mf) any = any || c;
    if (any) for (size_t ii = 0; ii < insts.size(); ii++) { const SgInstance& I = insts[ii]; if (I.light >= 0 || I.matCount <= 0 || I.mesh < 0 || I.mesh >= (int)meshes.size()) continue; const HMesh& M = *meshes[I.mesh];
      bool use = false; for (int j = 0; j < I.matCount && !use; j++) { int m = matTable[I.matOffset + j]; use = m >= 0 && m < (int)mats.size() && mf[m]; } if (!use) continue;
      for (uint32_t t = 0; t < M.h.nTris; t++) { int m = matTable[I.matOffset + M.mat[t] % I.matCount]; if (m < 0 || m >= (int)mats.size() || !mf[m]) continue; const uint32_t* id = M.idx + 3 * t; v3 a = xfP(I.xform, V(M.P + 3 * id[0])), b = xfP(I.xform, V(M.P + 3 * id[1])), c = xfP(I.xform, V(M.P + 3 * id[2])); double ar = .5 * length(cross(b - a, c - a)); if (!(ar > 0) || !std::isfinite(ar)) continue; cpArea += ar; ctri.push_back(KCt{(uint32_t)ii, t, (float)cpArea}); } }
    if (!ctri.empty() && cpArea > 0) { double acc = 0, prev = 0; for (auto& q : ctri) { double cur = q.cdf; acc += cur - prev; prev = cur; q.cdf = (float)(acc / cpArea); } ctri.back().cdf = 1; wantCp = true; feat |= FT_CAUST; } }
  feat = sgFeatTier(feat);
  // 커널 값
  if (bmin.x > bmax.x) { bmin = V(-1); bmax = V(1); } k = KScene{}; k.nMats = (int)mats.size(); k.nLights = (int)lights.size(); k.nClips = (int)clips.size(); k.hasTransp = hasTr; k.feat = feat; k.envW = envW; k.envH = envH; k.envVisible = env.visible; k.envGroup = env.group; k.envRotC = cosf(rot); k.envRotS = sinf(rot); k.bgOverride = env.bgOverride; k.bg = V(env.bgColor); k.bgImg = env.bgImage; k.bgGroup = env.bgGroup; k.bgRotC = cosf(env.bgRotation); k.bgRotS = sinf(env.bgRotation);
  if (k.bgOverride == 2) { if (env.bgImage < 0 || env.bgImage >= (int)images.size()) k.bgOverride = 0; else { // 배경 그림의 밝기를 조명의 하늘에 맞춘다. 해처럼 아주 밝은 곳에 끌리지 않게 기하평균을 쓴다
    const HImage& I = *images[env.bgImage]; KImage q{0, I.px.data(), (int)I.h.w, (int)I.h.h, (int)I.h.fmt, 0}; auto avg = [](int w, int h, auto at) { double s = 0, n = 0; int dx = std::max(1, w / 256), dy = std::max(1, h / 128); for (int y = 0; y < h / 2; y += dy) { float st = sinf((y + .5f) / h * SG_PI); for (int x = 0; x < w; x += dx) { float l = lum(at(x, y)); if (l > 1e-12f && std::isfinite(l)) { s += log(l) * st; n += st; } } } return n > 0 ? exp(s / n) : 0.; };
    double a = avg(q.w, q.h, [&](int x, int y) { auto t = texelAt(q, x, y); return V(t.x, t.y, t.z); }), e = avg(envW, envH, [&](int x, int y) { auto& t = envPx[(size_t)y * envW + x]; return V(t.x, t.y, t.z); }); if (a > 0 && e > 0) k.bg = k.bg * (float)(e / a); } }
  sun = sun && env.sunMul > 0 && maxc(sunE) > 0 && env.sunDir[2] > -0.05f; k.sunDir = norm(V(env.sunDir)); float ang = .00465f * std::max(env.sunSize, .05f); k.sunCos = cosf(ang); k.sunCos = std::min(k.sunCos, .9999999f);
  k.sunL = sunE * V(env.sunTint) * env.sunMul / (2 * SG_PI * (1 - k.sunCos)); k.sunGroup = env.sunGroup; k.sunVisible = env.sunVisible;
  float a = local ? (envOn || sun ? .6f : 1.f) : 0.f, s = sun ? (envOn ? .5f : 1.f) * (1 - a) : 0.f, e = envOn ? 1 - a - s : 0.f; k.pLocal = a; k.pSun = s; k.pEnv = e;
  k.clampMax = set.clampIndirect > 0 ? set.clampIndirect / std::max(cam.exposureMul, 1e-12f) : 0; k.aoDist = (set.elements & SGE_AO) ? (set.aoDist > 0 ? set.aoDist : .5f / std::max(set.unitMeters, 1e-6f)) : 0; k.unitMeters = std::max(set.unitMeters, 1e-6f); k.sceneRadius = .5f * length(bmax - bmin);
  k.giKeep = 1 - std::max(0.f, std::min(1.f, set.giSat)); k.maxDepth = std::max(1, set.maxDepth); k.caustics = 0; /* caustics는 엔진이 광자를 다 모은 뒤에 2로 켠다. 1 = 경로로 정확히 계산(시험용, 아주 느리다) */ k.rrDepth = 3; k.risN = 4; k.lMix = .25f; /* 조명 고르기: 1/4은 밝기 표, 나머지는 조명 트리 */ k.cam = cam; int ss = std::max(1, set.superSample); k.W = set.width * ss; k.H = set.height * ss; k.frame = set.seed;
  capGroups(std::max(8, std::min(SG_MAXG, (int)(3e9 / std::max(1., (double)set.width * set.height * 12))))); // 조명 그룹 그림에 쓰는 메모리를 3GB로 제한한다
}
// HDRI 조절: 블러 → 감마(전체 빛의 양은 그대로, 대비만) → 색상·채도·색
static void gradeEnv(const SgEnv& e, std::vector<float4>& px, int& W, int& H) {
  auto rowT = [](int y, int h) { return (y + .5f) / h * SG_PI; };
  if (e.gBlur > 1e-4f) { // 구면 위에서 흐린다. 번짐 폭에 맞게 줄인 그림에서 계산하고 다시 늘린다
    float sg = e.gBlur * .5f; int w = std::max(16, std::min({W, 2048, (int)(2 * SG_PI / sg * 4)})) & ~1, h = w / 2; std::vector<float4> a((size_t)w * h), b((size_t)w * h);
    parallelFor(h, 4, [&](int y) { int y0 = (int)((int64_t)y * H / h), y1 = std::max(y0 + 1, (int)((int64_t)(y + 1) * H / h)); for (int x = 0; x < w; x++) { int x0 = (int)((int64_t)x * W / w), x1 = std::max(x0 + 1, (int)((int64_t)(x + 1) * W / w)); v3 s = V(0); float n = 0; for (int j = y0; j < y1; j++) { float q = sinf(rowT(j, H)); for (int i = x0; i < x1; i++) { auto& f = px[(size_t)j * W + i]; s += V(f.x, f.y, f.z) * q; n += q; } } s = s / n; float4 f; f.x = s.x; f.y = s.y; f.z = s.z; f.w = 1; a[(size_t)y * w + x] = f; } });
    float R = std::min(sg * 2.6f, SG_PI), cR = cosf(R), k = 1 / (sg * sg); std::vector<float> cp(w); for (int i = 0; i < w; i++) cp[i] = cosf(2 * SG_PI * i / w);
    parallelFor(h, 1, [&](int y) { float t = rowT(y, h), st = sinf(t), ct = cosf(t); int dy = (int)ceilf(R / SG_PI * h) + 1, ya = std::max(0, y - dy), yb = std::min(h - 1, y + dy); std::vector<v3> s(w, V(0)); float n = 0; // 같은 줄은 무게가 모두 같다
      for (int j = ya; j <= yb; j++) { float u = rowT(j, h), su = sinf(u), cu = cosf(u); float m = (cR - ct * cu) / std::max(st * su, 1e-9f); if (m > 1) continue; int d = m <= -1 ? w / 2 : std::min(w / 2, (int)(acosf(m) / (2 * SG_PI) * w)); const float4* r = &a[(size_t)j * w];
        for (int i = -d; i <= d; i++) { if (i == -w / 2) continue; float q = su * expf((std::min(1.f, ct * cu + st * su * cp[i < 0 ? i + w : i]) - 1) * k); n += q; int o = i < 0 ? i + w : i; for (int x = 0; x < w; x++) { int z = x + o; if (z >= w) z -= w; s[x] += V(r[z].x, r[z].y, r[z].z) * q; } } }
      for (int x = 0; x < w; x++) { auto& f = b[(size_t)y * w + x]; f.x = s[x].x / n; f.y = s[x].y / n; f.z = s[x].z / n; f.w = 1; } });
    int nw = std::min(W, 2048), nh = nw / 2; px.resize((size_t)nw * nh); parallelFor(nh, 8, [&](int y) { float v = std::max(0.f, (y + .5f) / nh * h - .5f); int y0 = std::min(h - 1, (int)v), y1 = std::min(h - 1, y0 + 1); float fy = v - y0; for (int x = 0; x < nw; x++) { float u = (x + .5f) / nw * w - .5f; int x0 = (int)floorf(u); float fx = u - x0; int xa = (x0 + w) % w, xb = (x0 + 1) % w; auto g = [&](int X, int Y) { auto& f = b[(size_t)Y * w + X]; return V(f.x, f.y, f.z); }; v3 c = (g(xa, y0) * (1 - fx) + g(xb, y0) * fx) * (1 - fy) + (g(xa, y1) * (1 - fx) + g(xb, y1) * fx) * fy; auto& f = px[(size_t)y * nw + x]; f.x = c.x; f.y = c.y; f.z = c.z; f.w = 1; } }); W = nw; H = nh; }
  auto total = [&] { double s = 0; for (int y = 0; y < H; y++) { double r = 0; for (int x = 0; x < W; x++) { auto& f = px[(size_t)y * W + x]; r += lum(V(f.x, f.y, f.z)); } s += r * sinf(rowT(y, H)); } return s; };
  if (fabsf(e.gGamma - 1) > 1e-3f && e.gGamma > 0) { double a = total(); float pv = std::max(1e-12f, (float)(a / (W * (double)H) * SG_PI * .5)), g = 1 / e.gGamma - 1; for (auto& f : px) { float l = lum(V(f.x, f.y, f.z)); if (l <= 0) continue; float q = powf(l / pv, g); f.x *= q; f.y *= q; f.z *= q; } double b = total(); float q = b > 0 ? (float)(a / b) : 1; for (auto& f : px) { f.x *= q; f.y *= q; f.z *= q; } }
  float c = cosf(e.gHue), s = sinf(e.gHue); v3 tn = V(e.gTint); for (auto& f : px) { v3 o = V(f.x, f.y, f.z); if (e.gHue != 0) { float l0 = lum(o), m = (o.x + o.y + o.z) / 3 * (1 - c), r = .57735f * s; v3 q = V(o.x * c + m + r * (o.z - o.y), o.y * c + m + r * (o.x - o.z), o.z * c + m + r * (o.y - o.x)); q = V(std::max(0.f, q.x), std::max(0.f, q.y), std::max(0.f, q.z)); float l1 = lum(q); o = l1 > 0 ? q * (l0 / l1) : q; } float l = lum(o); o = V(l) + (o - V(l)) * e.gSat; f.x = std::max(0.f, o.x) * tn.x; f.y = std::max(0.f, o.y) * tn.y; f.z = std::max(0.f, o.z) * tn.z; } }
void HScene::capGroups(int n) {
  if (set.numGroups > n) { int add = 0; for (int i = n - 1; i < set.numGroups; i++) add += groups[i].count; groups.resize(n); auto& g = groups.back(); g.key = ~0ull; g.kind = SGK_OTHER; g.num = 0; g.count = add; g.name = "Other lights"; set.numGroups = n; }
  auto f = [&](int& g) { g = std::max(0, std::min(set.numGroups - 1, g)); }; for (auto& l : lights) f(l.group); for (auto& m : mats) f(m.group); f(env.group); f(env.sunGroup); f(k.envGroup); f(k.sunGroup); f(env.bgGroup); f(k.bgGroup);
}
