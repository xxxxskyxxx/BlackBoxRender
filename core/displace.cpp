// 변위: 높이 맵이 있는 물체의 메시를 잘게 나누고 꼭짓점을 실제로 움직인다(렌더 전에 한 번, CPU)
#include "scene.h"
#include <algorithm>
#include <set>
#include <cstring>
namespace {
struct Cn { uint32_t v; float u[4]; v3 n; };
struct Tr { Cn c[3]; uint32_t elem, poly; uint16_t mat; uint8_t on; };
uint64_t mixH(uint64_t h, uint64_t v) { h ^= v + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2); h *= 0xff51afd7ed558ccdull; return h ^ (h >> 32); }
uint64_t hashBytes(const void* p, size_t n, uint64_t h) { auto q = (const uint8_t*)p; while (n >= 8) { uint64_t v; memcpy(&v, q, 8); h = mixH(h, v); q += 8; n -= 8; } uint64_t v = 0; if (n) memcpy(&v, q, n); return mixH(h, v + n); }
struct EdgeMap { // 변(꼭짓점 쌍) → 새 꼭짓점 번호
  std::vector<uint64_t> k; std::vector<uint32_t> v; size_t n = 0, mask = 0; void init(size_t c) { size_t s = 1024; while (s < c * 2) s *= 2; k.assign(s, ~0ull); v.assign(s, 0); mask = s - 1; n = 0; }
  static uint64_t key(uint32_t a, uint32_t b) { return a < b ? (uint64_t)a << 32 | b : (uint64_t)b << 32 | a; } size_t at(uint64_t q) const { size_t i = (size_t)(q * 0x9e3779b97f4a7c15ull >> 20) & mask; while (k[i] != ~0ull && k[i] != q) i = (i + 1) & mask; return i; }
  void grow() { EdgeMap o; o.init(k.size()); for (size_t i = 0; i < k.size(); i++) if (k[i] != ~0ull) { size_t j = o.at(k[i]); o.k[j] = k[i]; o.v[j] = v[i]; } o.n = n; *this = std::move(o); }
};
Cn mid(const Cn& a, const Cn& b, uint32_t v) { Cn r; r.v = v; for (int i = 0; i < 4; i++) r.u[i] = (a.u[i] + b.u[i]) * .5f; v3 n = a.n + b.n; r.n = dot(n, n) > 1e-12f ? norm(n) : a.n; return r; }
}
void HScene::displace(int from, float lift, std::unordered_map<uint64_t, std::shared_ptr<HMesh>>* dk) {
  bool any = false; for (auto& m : mats) any |= m.dispTex >= 0 && m.dispAmt != 0; if (!any && !dk) { if (cache_) cache_->disp.clear(); return; }
  std::vector<KImage> im; for (auto& i : images) im.push_back({0, i->px.data(), (int)i->h.w, (int)i->h.h, (int)i->h.fmt, 0}); KScene S{}; S.texs = texs.data(); S.imgs = im.data(); S.feat = FT_UVR | FT_TREE; S.unitMeters = set.unitMeters;
  // 재질마다 변위가 같은지 알아보는 값과 그림 한 점의 크기
  std::vector<uint64_t> sig(mats.size(), 0); std::vector<float> texel(mats.size(), 0); bool jit = false; float mm = .001f / std::max(set.unitMeters, 1e-6f);
  for (size_t i = 0; i < mats.size(); i++) { auto& m = mats[i]; if (m.dispTex < 0 || m.dispAmt == 0) { if (dk) sig[i] = 0; continue; } float a[2] = {m.dispAmt * mm, m.dispMid}; uint64_t h = hashBytes(a, 8, 77); float tw = 1e9f; bool img = false;
    std::function<void(int, int)> w = [&](int t, int d) { if (t < 0 || d > 12) { h = mixH(h, 3); return; } SgTexNode q = texs[t]; if (q.type == SGT_IMAGE && q.image >= 0) { auto& I = images[q.image]->h; h = mixH(h, I.hash ? I.hash : (uint64_t)q.image + 1); if (!(q.flags & SGTF_TRIPLANAR)) { float s = std::max(fabsf(q.m[0]) + fabsf(q.m[1]), fabsf(q.m[3]) + fabsf(q.m[4])); tw = std::min(tw, 1 / (std::max(s, 1e-6f) * std::max(I.w, I.h))); img = true; } else tw = 0; } else if (q.type != SGT_CONST) tw = q.type == SGT_NOISE ? 0 : tw; if (q.type == SGT_UVRAND) jit = true;
      int A = q.texA, B = q.texB, M = q.texM, n = q.image; q.texA = q.texB = q.texM = 0; if (q.type == SGT_IMAGE) q.image = 0; h = hashBytes(&q, sizeof q, h); if (q.type == SGT_MULTI) { jit = true; for (int k = 0; k < n; k++) w(A + k, d + 1); return; } w(A, d + 1); w(B, d + 1); w(M, d + 1); };
    w(m.dispTex, 0); if (dk && m.opacity.tex >= 0) { float t2 = tw; bool i2 = img; w(m.opacity.tex, 0); tw = t2; img = i2; } if (dk) h = hashBytes(m.opacity.v, 12, h); sig[i] = h | 1; texel[i] = img && tw < 1e8f ? tw : 0; }
  auto M0 = [&](int i) { return hashBytes(insts[i].xform, 48, 13); }; struct Job { int inst; uint64_t key; float s; }; std::vector<Job> jobs; std::unordered_map<uint64_t, int> by; std::vector<std::pair<int, int>> to; // 물체 → 일감
  std::unordered_map<uint64_t, uint64_t> tabSig;
  for (size_t i = from; i < insts.size(); i++) { auto& I = insts[i]; if (I.light >= 0 || I.mesh < 0 || I.mesh >= (int)meshes.size() || I.matCount <= 0 || I.matOffset < 0 || I.matOffset + I.matCount > (int)matTable.size()) continue;
    uint64_t tk = (uint64_t)I.matOffset << 32 | (uint32_t)I.matCount; auto it = tabSig.find(tk); if (it == tabSig.end()) { uint64_t h = 0; bool on = false; for (int k = 0; k < I.matCount; k++) { int q = matTable[I.matOffset + k]; uint64_t z = q >= 0 && q < (int)mats.size() ? sig[q] : 0; on |= z != 0; h = mixH(h, z); } it = tabSig.emplace(tk, on || dk ? h | 1 : 0).first; } if (!it->second) continue;
    const float* x = I.xform; float det = dot(cross(V(x[0], x[4], x[8]), V(x[1], x[5], x[9])), V(x[2], x[6], x[10])), s = cbrtf(fabsf(det)); if (!(s > 1e-12f)) continue; auto& h = meshes[I.mesh]->h; int sq = (int)lroundf(logf(s) * 2000); uint64_t key = mixH(mixH(mixH(h.hash ? h.hash : (uint64_t)I.mesh + 1, it->second), (uint64_t)(int64_t)sq), jit ? I.rnd + 1ull : 0); if (jit) key = mixH(key, 9);
    auto b = by.emplace(key, (int)jobs.size()); if (b.second) jobs.push_back({(int)i, key, s}); to.push_back({(int)i, b.first->second}); }
  const size_t most = std::max<size_t>(60000, std::min<size_t>(1500000, 8000000 / std::max<size_t>(1, jobs.size()))); std::vector<int> made(jobs.size(), -1); std::unordered_map<uint64_t, std::shared_ptr<HMesh>> keep; double tris = 0; int fresh = 0;
  for (size_t j = 0; j < jobs.size(); j++) {
    uint64_t key = mixH(jobs[j].key, most); if (dk) { key = hashBytes(&lift, 4, mixH(key, M0(jobs[j].inst))); } if (cache_) { auto& old = dk ? cache_->made : cache_->disp; auto it = old.find(key); if (it != old.end()) { keep[key] = it->second; made[j] = (int)meshes.size(); meshes.push_back(it->second); tris += it->second->h.nTris; continue; } }
    const SgInstance& I = insts[jobs[j].inst]; const HMesh& M = *meshes[I.mesh]; auto matOf = [&](uint16_t m) { return matTable[I.matOffset + m % I.matCount]; }; std::vector<v3> P(M.h.nVerts); memcpy(P.data(), M.P, P.size() * 12); std::vector<Tr> T(M.h.nTris), U; double area = 0;
    for (uint32_t f = 0; f < M.h.nTris; f++) { Tr& t = T[f]; t.mat = M.mat[f]; t.elem = M.elem.empty() ? 0 : M.elem[f]; t.poly = M.poly.empty() ? f : M.poly[f]; int q = matOf(t.mat); t.on = q >= 0 && q < (int)sig.size() && sig[q] != 0; for (int k = 0; k < 3; k++) { Cn& c = t.c[k]; c.v = M.idx[3 * f + k]; c.n = octDec(M.octN[3 * f + k]); for (int z = 0; z < 2; z++) { c.u[z] = M.uv0 ? M.uv0[6 * f + 2 * k + z] : 0; c.u[2 + z] = M.uv1 ? M.uv1[6 * f + 2 * k + z] : c.u[z]; } } if (t.on) area += .5 * length(cross(P[t.c[1].v] - P[t.c[0].v], P[t.c[2].v] - P[t.c[0].v])); }
    float L = (float)sqrt(4.2 * area / most), L2 = L * L; EdgeMap E; static const int nx[3] = {1, 2, 0};
    for (int pass = 0; pass < 24 && area > 0 && T.size() < most; pass++) { // 긴 변을 반으로. 변만 보고 정하므로 이웃한 면과 틈이 생기지 않는다
      E.init(T.size() / 2); for (auto& t : T) if (t.on) { float tx = texel[matOf(t.mat)]; for (int k = 0; k < 3; k++) { const Cn &a = t.c[k], &b = t.c[nx[k]]; v3 d = P[b.v] - P[a.v]; if (dot(d, d) <= L2) continue; if (tx > 0 && std::max({fabsf(a.u[0] - b.u[0]), fabsf(a.u[1] - b.u[1]), fabsf(a.u[2] - b.u[2]), fabsf(a.u[3] - b.u[3])}) < tx * 1.5f) continue;
        uint64_t q = EdgeMap::key(a.v, b.v); size_t i = E.at(q); if (E.k[i] == ~0ull) { E.k[i] = q; E.v[i] = (uint32_t)P.size(); P.push_back((P[a.v] + P[b.v]) * .5f); if (++E.n * 2 > E.k.size()) E.grow(); } } }
      if (!E.n) break; U.clear(); U.reserve(T.size() * 2);
      for (auto& t : T) { uint32_t mv[3]; int c = 0; for (int k = 0; k < 3; k++) { size_t i = E.at(EdgeMap::key(t.c[k].v, t.c[nx[k]].v)); mv[k] = E.k[i] == ~0ull ? ~0u : E.v[i]; c += mv[k] != ~0u; } if (!c) { U.push_back(t); continue; }
        auto add = [&](const Cn& a, const Cn& b, const Cn& d) { Tr q; q.c[0] = a; q.c[1] = b; q.c[2] = d; q.elem = t.elem; q.poly = t.poly; q.mat = t.mat; q.on = t.on; U.push_back(q); };
        int r = c == 1 ? (mv[0] != ~0u ? 0 : mv[1] != ~0u ? 1 : 2) : c == 2 ? (mv[2] == ~0u ? 0 : mv[0] == ~0u ? 1 : 2) : 0; const Cn &A = t.c[r], &B = t.c[nx[r]], &C = t.c[nx[nx[r]]]; Cn ab = mid(A, B, mv[r]); if (c == 1) { add(A, ab, C); add(ab, B, C); continue; }
        Cn bc = mid(B, C, mv[nx[r]]); if (c == 2) { add(ab, B, bc); v3 e = P[bc.v] - P[A.v], g = P[C.v] - P[ab.v]; if (dot(e, e) < dot(g, g)) { add(A, ab, bc); add(A, bc, C); } else { add(A, ab, C); add(ab, bc, C); } continue; }
        Cn ca = mid(C, A, mv[nx[nx[r]]]); add(A, ab, ca); add(ab, B, bc); add(ca, bc, C); add(ab, bc, ca); }
      T.swap(U); }
    // 높이 읽기
    size_t nt = T.size(), nv = P.size(); std::vector<float> H(nt * 3, 0.f); float k1 = mm / jobs[j].s; bool two = M.uv1 != nullptr;
    parallelFor((int)nt, 2048, [&](int f) { Tr& t = T[f]; if (!t.on) return; const SgMaterial& m = mats[matOf(t.mat)]; for (int k = 0; k < 3; k++) { const Cn& c = t.c[k]; TexCtx x{}; x.uv0.x = c.u[0]; x.uv0.y = c.u[1]; x.uv1.x = c.u[2]; x.uv1.y = c.u[3]; x.P = P[c.v]; x.N = c.n; x.Pw = xfP(I.xform, x.P); x.cosV = 1; x.rObj = I.rnd; x.elem = t.elem; x.poly = t.poly; x.mid = t.mat; float h = lum(texEval(S, m.dispTex, x)); if (dk) { float o = std::max(0.f, std::min(1.f, par1(S, m.opacity, x))); H[3 * (size_t)f + k] = std::isfinite(h) && std::isfinite(o) ? (m.dispAmt > 0 ? std::max(0.f, h) : std::min(0.f, h - 1)) * m.dispAmt * k1 * o : 0; } else H[3 * (size_t)f + k] = std::isfinite(h) ? (h - m.dispMid) * m.dispAmt * k1 : 0; } });
    // 같은 자리에 있는 꼭짓점은 함께 움직인다(모서리나 UV가 나뉜 곳이 벌어지지 않게)
    std::vector<uint32_t> rep(nv); { std::unordered_map<uint64_t, uint32_t> at; at.reserve(nv); for (uint32_t i = 0; i < nv; i++) { v3 p = P[i] + V(0.f); uint64_t h = hashBytes(&p, 12, 5); auto b = at.emplace(h, i); rep[i] = b.first->second; } }
    std::vector<v3> D(nv, V(0)), D1(nv, V(0)), A0(nv, V(0)), A1(nv, V(0)); std::vector<float> hs(nv, 0.f), hw(nv, 0.f); auto angle = [&](const Tr& t, int k) { v3 a = P[t.c[nx[k]].v] - P[t.c[k].v], b = P[t.c[nx[nx[k]]].v] - P[t.c[k].v]; float q = sqrtf(dot(a, a) * dot(b, b)); return q > 0 ? acosf(std::max(-1.f, std::min(1.f, dot(a, b) / q))) : 0.f; };
    for (size_t f = 0; f < nt; f++) { const Tr& t = T[f]; for (int k = 0; k < 3; k++) { uint32_t v = t.c[k].v; float w = angle(t, k); D[rep[v]] += t.c[k].n * w; D1[v] += t.c[k].n * w; hs[rep[v]] += H[3 * f + k] * w; hw[rep[v]] += w; } }
    if (dk && area > 0) { std::unordered_map<uint64_t, int> ed; ed.reserve(nt * 2); for (auto& t : T) for (int k = 0; k < 3; k++) ed[EdgeMap::key(rep[t.c[k].v], rep[t.c[nx[k]].v])]++; for (auto& q : ed) if (q.second == 1) hs[q.first >> 32] = hs[(uint32_t)q.first] = 0; } // 데칼의 테두리는 표면에 붙여 둔다
    std::vector<v3> Q(nv); for (size_t i = 0; i < nv; i++) { uint32_t r = rep[i]; v3 d = D[r]; if (dot(d, d) < .01f * hw[r] * hw[r]) d = D1[i]; float l = length(d); Q[i] = l > 0 && hw[r] > 0 ? P[i] + d * ((hs[r] / hw[r] + lift) / l) : P[i]; }
    // 새 법선: 원래 법선에 면이 기운 만큼을 더한다(각진 모서리는 각진 채로 남는다)
    for (auto& t : T) { v3 a = cross(P[t.c[1].v] - P[t.c[0].v], P[t.c[2].v] - P[t.c[0].v]), b = cross(Q[t.c[1].v] - Q[t.c[0].v], Q[t.c[2].v] - Q[t.c[0].v]); for (int k = 0; k < 3; k++) { uint32_t r = rep[t.c[k].v]; A0[r] += a; A1[r] += b; } }
    auto N = std::make_shared<HMesh>(); N->h = M.h; N->h.hash = key; N->h.nVerts = (uint32_t)nv; N->h.nTris = (uint32_t)nt; N->h.dataFollows = 1; bool u0 = M.uv0 != nullptr; N->h.flags = (M.h.flags & ~3u) | (u0 ? 1 : 0) | (two ? 2 : 0); N->data.resize(nv * 12 + nt * (26 + (u0 ? 24 : 0) + (two ? 24 : 0))); uint8_t* q = N->data.data(); memcpy(q, Q.data(), nv * 12); N->P = (float*)q; q += nv * 12;
    auto ix = (uint32_t*)q; q += nt * 12; auto on = (uint32_t*)q; q += nt * 12; float* w0 = u0 ? (float*)q : nullptr; if (u0) q += nt * 24; float* w1 = two ? (float*)q : nullptr; if (two) q += nt * 24; auto mt = (uint16_t*)q; N->idx = ix; N->octN = on; N->uv0 = w0; N->uv1 = w1; N->mat = mt; if (!M.elem.empty()) N->elem.resize(nt); if (!M.poly.empty()) N->poly.resize(nt);
    parallelFor((int)nt, 4096, [&](int f) { const Tr& t = T[f]; mt[f] = t.mat; if (!N->elem.empty()) N->elem[f] = t.elem; if (!N->poly.empty()) N->poly[f] = t.poly; for (int k = 0; k < 3; k++) { const Cn& c = t.c[k]; uint32_t r = rep[c.v]; ix[3 * f + k] = c.v; v3 a = A0[r], b = A1[r], n = c.n; if (dot(a, a) > 0 && dot(b, b) > 0) { n = n + norm(b) - norm(a); n = dot(n, n) > 1e-6f ? norm(n) : c.n; } on[3 * f + k] = octEnc(n); for (int z = 0; z < 2; z++) { if (w0) w0[6 * f + 2 * k + z] = c.u[z]; if (w1) w1[6 * f + 2 * k + z] = c.u[2 + z]; } } });
    keep[key] = N; made[j] = (int)meshes.size(); meshes.push_back(N); tris += nt; fresh++; }
  for (auto& q : to) insts[q.first].mesh = made[q.second]; if (dk) { dk->insert(keep.begin(), keep.end()); return; } if (cache_) cache_->disp.swap(keep); if (fresh) sgLog("Displacement: %d mesh(es), %.2f million triangles", (int)jobs.size(), tris / 1e6);
}
