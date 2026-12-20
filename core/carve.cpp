// 메시 깎기: 스캐터 경계 자르기, SkyClip(닫힌 단면), SkyDecal(표면에 붙는 조각). 렌더 전에 한 번 CPU에서 만든다
#include "scene.h"
#include "split.h"
#include <map>
#include <set>
#include <array>
#include <mutex>
using namespace cutg;
namespace {
thread_local bool t_in = false; // 여러 물체를 나눠 처리하는 중이면 안쪽은 한 줄로 돈다
template <class F> void pf(int n, int grain, F f) { if (t_in) { for (int i = 0; i < n; i++) f(i); return; } parallelFor(n, grain, [&](int i) { bool o = t_in; t_in = true; f(i); t_in = o; }); }
uint64_t mixH(uint64_t h, uint64_t v) { h ^= v + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2); h *= 0xff51afd7ed558ccdull; return h ^ (h >> 32); }
uint64_t hashB(const void* p, size_t n, uint64_t h) { auto q = (const uint8_t*)p; while (n >= 8) { uint64_t v; memcpy(&v, q, 8); h = mixH(h, v); q += 8; n -= 8; } uint64_t v = 0; if (n) memcpy(&v, q, n); return mixH(h, v + n); }
D3 d3(const float* p) { return {p[0], p[1], p[2]}; }
struct X34 {
  double m[12]; X34() {} X34(const float* x) { for (int i = 0; i < 12; i++) m[i] = x[i]; }
  D3 pt(D3 p) const { return {m[0] * p.x + m[1] * p.y + m[2] * p.z + m[3], m[4] * p.x + m[5] * p.y + m[6] * p.z + m[7], m[8] * p.x + m[9] * p.y + m[10] * p.z + m[11]}; }
  D3 tr(D3 p) const { return {m[0] * p.x + m[4] * p.y + m[8] * p.z, m[1] * p.x + m[5] * p.y + m[9] * p.z, m[2] * p.x + m[6] * p.y + m[10] * p.z}; } // 전치(법선용)
  double det() const { return m[0] * (m[5] * m[10] - m[6] * m[9]) - m[1] * (m[4] * m[10] - m[6] * m[8]) + m[2] * (m[4] * m[9] - m[5] * m[8]); }
  X34 inv() const { double d = det(), q = d != 0 ? 1 / d : 0; X34 r; r.m[0] = (m[5] * m[10] - m[6] * m[9]) * q; r.m[1] = (m[2] * m[9] - m[1] * m[10]) * q; r.m[2] = (m[1] * m[6] - m[2] * m[5]) * q; r.m[4] = (m[6] * m[8] - m[4] * m[10]) * q; r.m[5] = (m[0] * m[10] - m[2] * m[8]) * q; r.m[6] = (m[2] * m[4] - m[0] * m[6]) * q; r.m[8] = (m[4] * m[9] - m[5] * m[8]) * q; r.m[9] = (m[1] * m[8] - m[0] * m[9]) * q; r.m[10] = (m[0] * m[5] - m[1] * m[4]) * q;
    for (int i = 0; i < 3; i++) r.m[i * 4 + 3] = -(r.m[i * 4] * m[3] + r.m[i * 4 + 1] * m[7] + r.m[i * 4 + 2] * m[11]); return r; } };
struct Bx {
  double lo[3] = {1e300, 1e300, 1e300}, hi[3] = {-1e300, -1e300, -1e300};
  void add(D3 p) { double q[3] = {p.x, p.y, p.z}; for (int i = 0; i < 3; i++) { lo[i] = std::min(lo[i], q[i]); hi[i] = std::max(hi[i], q[i]); } } void add(const Bx& b) { for (int i = 0; i < 3; i++) { lo[i] = std::min(lo[i], b.lo[i]); hi[i] = std::max(hi[i], b.hi[i]); } }
  bool meets(const Bx& b, double e) const { for (int i = 0; i < 3; i++) if (lo[i] > b.hi[i] + e || hi[i] < b.lo[i] - e) return false; return true; }
  double size() const { return std::max(hi[0] - lo[0], std::max(hi[1] - lo[1], hi[2] - lo[2])); } double far_() const { double m = 0; for (int i = 0; i < 3; i++) m = std::max(m, std::max(std::fabs(lo[i]), std::fabs(hi[i]))); return m; } };
struct T3 { D3 v[3]; };

// ---------------------------------------------------------------- 새 메시 만들기
struct Maker { // 원래 메시의 면을 그대로 두거나(whole) 조각내어(part) 옮기고, 새 면(face)을 더한다
  const HMesh& M; bool u0, u1; std::vector<float> P, a0, a1; std::vector<uint32_t> I, N, El, Po, map; std::vector<uint16_t> mt; int nMat;
  Maker(const HMesh& m, bool uv, int nm) : M(m), u0(uv || m.uv0), u1(m.uv1 != nullptr), map(m.h.nVerts, ~0u), nMat(std::max(1, nm)) {}
  uint32_t vert(uint32_t v) { if (map[v] == ~0u) { map[v] = (uint32_t)(P.size() / 3); P.insert(P.end(), M.P + 3 * v, M.P + 3 * v + 3); } return map[v]; }
  void whole(uint32_t f) { for (int k = 0; k < 3; k++) { I.push_back(vert(M.idx[3 * f + k])); N.push_back(M.octN[3 * f + k]); } if (u0) for (int k = 0; k < 6; k++) a0.push_back(M.uv0 ? M.uv0[6 * f + k] : 0); if (u1) for (int k = 0; k < 6; k++) a1.push_back(M.uv1[6 * f + k]); mt.push_back((uint16_t)(M.mat[f] % nMat)); El.push_back(M.elem.empty() ? 0 : M.elem[f]); Po.push_back(M.poly.empty() ? f : M.poly[f]); }
  void part(uint32_t f, const Bary& b) { v3 n[3]; for (int k = 0; k < 3; k++) n[k] = octDec(M.octN[3 * f + k]);
    for (int k = 0; k < 3; k++) { const double* w = b.v[k]; int one = w[0] == 1 ? 0 : w[1] == 1 ? 1 : w[2] == 1 ? 2 : -1; if (one >= 0) { I.push_back(vert(M.idx[3 * f + one])); N.push_back(M.octN[3 * f + one]); }
      else { I.push_back((uint32_t)(P.size() / 3)); for (int c = 0; c < 3; c++) { double q = 0; for (int j = 0; j < 3; j++) q += w[j] * M.P[3 * M.idx[3 * f + j] + c]; P.push_back((float)q); } v3 z = n[0] * (float)w[0] + n[1] * (float)w[1] + n[2] * (float)w[2]; N.push_back(octEnc(dot(z, z) > 1e-12f ? norm(z) : n[0])); }
      for (int c = 0; c < 2; c++) { if (u0) { double q = 0; if (M.uv0) for (int j = 0; j < 3; j++) q += w[j] * M.uv0[6 * f + 2 * j + c]; a0.push_back((float)q); } if (u1) { double q = 0; for (int j = 0; j < 3; j++) q += w[j] * M.uv1[6 * f + 2 * j + c]; a1.push_back((float)q); } } }
    mt.push_back((uint16_t)(M.mat[f] % nMat)); El.push_back(M.elem.empty() ? 0 : M.elem[f]); Po.push_back(M.poly.empty() ? f : M.poly[f]); }
  void face(const D3* p, D3 n, const D2* uv, uint16_t m, uint32_t e) { double nl = len(n); n = n * (nl > 0 ? 1 / nl : 1); uint32_t o = octEnc(V((float)n.x, (float)n.y, (float)n.z)); bool sw = cutg::dot(cutg::cross(p[1] - p[0], p[2] - p[0]), n) < 0;
    for (int j = 0; j < 3; j++) { int k = sw && j ? 3 - j : j; I.push_back((uint32_t)(P.size() / 3)); P.push_back((float)p[k].x); P.push_back((float)p[k].y); P.push_back((float)p[k].z); N.push_back(o); if (u0) { a0.push_back((float)uv[k].x); a0.push_back((float)uv[k].y); } if (u1) { a1.push_back((float)uv[k].x); a1.push_back((float)uv[k].y); } } mt.push_back(m); El.push_back(e); Po.push_back(0x7fffffffu - (uint32_t)Po.size()); }
  std::shared_ptr<HMesh> done(uint64_t hash) {
    auto R = std::make_shared<HMesh>(); size_t nt = mt.size(), nv = P.size() / 3; R->h = M.h; R->h.hash = hash; R->h.nVerts = (uint32_t)nv; R->h.nTris = (uint32_t)nt; R->h.dataFollows = 1; R->h.flags = (M.h.flags & ~3u) | (u0 ? 1 : 0) | (u1 ? 2 : 0); R->data.resize(nv * 12 + nt * (26 + (u0 ? 24 : 0) + (u1 ? 24 : 0))); uint8_t* q = R->data.data();
    auto put = [&](const void* d, size_t b) { if (b) memcpy(q, d, b); auto r = q; q += b; return r; }; R->P = (const float*)put(P.data(), nv * 12); R->idx = (const uint32_t*)put(I.data(), nt * 12); R->octN = (const uint32_t*)put(N.data(), nt * 12); R->uv0 = u0 ? (const float*)put(a0.data(), nt * 24) : nullptr; R->uv1 = u1 ? (const float*)put(a1.data(), nt * 24) : nullptr; R->mat = (const uint16_t*)put(mt.data(), nt * 2); if (!M.elem.empty()) R->elem = El; if (!M.poly.empty()) R->poly = Po; return R; } };

// ---------------------------------------------------------------- 공간 나무: 겹친 면 찾기, 안팎 판정
struct Bvh {
  struct Nd { Bx b; int l = -1, r = -1, a = 0, n = 0; }; std::vector<Nd> nd; std::vector<int> od; const std::vector<T3>* T = nullptr; std::vector<Bx> bx; Bx all;
  void build(const std::vector<T3>& t) {
    T = &t; int n = (int)t.size(); od.resize(n); bx.resize(n); for (int i = 0; i < n; i++) { od[i] = i; for (auto& q : t[i].v) bx[i].add(q); all.add(bx[i]); } nd.clear(); if (!n) return; nd.reserve(n); struct J { int nd, a, n; }; std::vector<J> st; nd.push_back({}); st.push_back({0, 0, n});
    while (!st.empty()) { J j = st.back(); st.pop_back(); Bx b, c; for (int i = j.a; i < j.a + j.n; i++) { auto& z = bx[od[i]]; b.add(z); c.add(D3{z.lo[0] + z.hi[0], z.lo[1] + z.hi[1], z.lo[2] + z.hi[2]}); } nd[j.nd].b = b; nd[j.nd].a = j.a; nd[j.nd].n = j.n; if (j.n <= 4) continue; int ax = 0; for (int k = 1; k < 3; k++) if (c.hi[k] - c.lo[k] > c.hi[ax] - c.lo[ax]) ax = k;
      int m = j.n / 2; std::nth_element(od.begin() + j.a, od.begin() + j.a + m, od.begin() + j.a + j.n, [&](int p, int q) { return bx[p].lo[ax] + bx[p].hi[ax] < bx[q].lo[ax] + bx[q].hi[ax]; }); int l = (int)nd.size(); nd.push_back({}); nd.push_back({}); nd[j.nd].l = l; nd[j.nd].r = l + 1; st.push_back({l, j.a, m}); st.push_back({l + 1, j.a + m, j.n - m}); } }
  template <class F> void meet(const Bx& b, double e, F f) const { if (nd.empty()) return; int st[128], n = 0; st[n++] = 0; while (n) { auto& q = nd[st[--n]]; if (!q.b.meets(b, e)) continue; if (q.l < 0) { for (int i = q.a; i < q.a + q.n; i++) if (bx[od[i]].meets(b, e)) f(od[i]); } else { st[n++] = q.l; st[n++] = q.r; } } }
  int wind(D3 o, D3 d) const { // 광선이 지나는 면을 방향까지 세어 감긴 수를 구한다
    if (nd.empty()) return 0; double oo[3] = {o.x, o.y, o.z}, iv[3] = {1 / d.x, 1 / d.y, 1 / d.z}; int st[128], n = 0, w = 0; st[n++] = 0;
    while (n) { auto& q = nd[st[--n]]; double t0 = 0, t1 = 1e300; for (int k = 0; k < 3; k++) { double a = (q.b.lo[k] - oo[k]) * iv[k], b = (q.b.hi[k] - oo[k]) * iv[k]; if (a > b) std::swap(a, b); t0 = std::max(t0, a); t1 = std::min(t1, b); } if (t0 > t1 * (1 + 1e-9) + 1e-12) continue; if (q.l >= 0) { st[n++] = q.l; st[n++] = q.r; continue; }
      for (int i = q.a; i < q.a + q.n; i++) { auto& t = (*T)[od[i]]; D3 e1 = t.v[1] - t.v[0], e2 = t.v[2] - t.v[0], p = cutg::cross(d, e2); double dt = cutg::dot(e1, p); if (dt == 0) continue; double iq = 1 / dt; D3 s = o - t.v[0]; double u = cutg::dot(s, p) * iq; if (u < 0 || u >= 1) continue; D3 z = cutg::cross(s, e1); double v = cutg::dot(d, z) * iq; if (v < 0 || u + v >= 1) continue; if (cutg::dot(e2, z) * iq > 0) w += dt < 0 ? 1 : -1; } } return w; }
  bool inside(D3 p) const { // 세 방향으로 세어 둘 이상이 안이라고 하면 안. 열린 판은 안이 없다
    double q[3] = {p.x, p.y, p.z}; for (int i = 0; i < 3; i++) if (q[i] < all.lo[i] || q[i] > all.hi[i]) return false; static const D3 d[3] = {{.5413, .6127, .5759}, {-.7071, .3243, .6283}, {.2871, -.7713, -.5679}}; int c = 0; for (int k = 0; k < 3; k++) { c += wind(p, d[k]) != 0; if (c == 2 || (k == 1 && c == 0)) break; } return c >= 2; }
  int flat(D3 p, D3 n, double e) const { // 같은 평면에 겹친 면이 있으면 방향(1 같음, -1 반대)
    int r = 0; Bx b; b.add(p); meet(b, e, [&](int i) { if (r) return; auto& t = (*T)[i]; D3 m = cutg::cross(t.v[1] - t.v[0], t.v[2] - t.v[0]); double l = len(m); if (!(l > 0)) return; m = m * (1 / l); double c = cutg::dot(m, n); if (std::fabs(c) < .999999 || std::fabs(cutg::dot(p - t.v[0], m)) > e) return; for (int k = 0; k < 3; k++) { D3 s = t.v[(k + 1) % 3] - t.v[k]; if (cutg::dot(cutg::cross(s, p - t.v[k]), m) < -e * len(s)) return; } r = c > 0 ? 1 : -1; }); return r; }
};
// 삼각형 t의 평면과 u가 만나는 선분
bool planeSeg(const T3& t, D3 n, const T3& u, double e, S3& o) {
  double d[3]; int c[3] = {0, 0, 0}; for (int k = 0; k < 3; k++) { d[k] = cutg::dot(n, u.v[k] - t.v[0]); if (std::fabs(d[k]) <= e) d[k] = 0; c[d[k] > 0 ? 2 : d[k] < 0 ? 0 : 1]++; } if (c[0] == 3 || c[2] == 3 || c[1] == 3) return false;
  D3 p[3]; int m = 0; for (int k = 0; k < 3; k++) if (d[k] == 0) p[m++] = u.v[k]; for (int k = 0; k < 3 && m < 2; k++) { int j = (k + 1) % 3; if (d[k] * d[j] < 0) p[m++] = u.v[k] + (u.v[j] - u.v[k]) * (d[k] / (d[k] - d[j])); } if (m < 2) return false; o = {p[0], p[1]}; return true; }
void worldTris(const HMesh& M, const X34& x, std::vector<T3>& o) { bool fl = x.det() < 0; o.resize(M.h.nTris); pf((int)M.h.nTris, 8192, [&](int f) { for (int k = 0; k < 3; k++) o[f].v[fl && k ? 3 - k : k] = x.pt(d3(M.P + 3 * M.idx[3 * f + k])); }); } // 뒤집힌 배치면 감긴 방향을 바로잡는다

// ---------------------------------------------------------------- 데칼이 붙는 자리
struct Proj { // 월드 → 데칼 자리(-1..1). 구부린 데칼은 원통을 펴서 잰다
  SgDecal d; X34 m; double R = 0, hw, hh, hd; bool flip;
  Proj(const SgDecal& q) : d(q), m(q.inv) { hw = q.w * .5; hh = q.h * .5; hd = q.depth * .5; flip = m.det() < 0; if (std::fabs(q.bend) > 1e-4f) R = 2 * (q.axis ? hh : hw) / q.bend; }
  D3 map(D3 w) const { D3 p = m.pt(w); if (R != 0) { double& a = d.axis ? p.y : p.x; double z = R > 0 ? p.z + R : -R - p.z, r = std::hypot(a, z); a = std::atan2(a, z) * std::fabs(R); p.z = R > 0 ? r - R : -R - r; } return {p.x / hw, p.y / hh, p.z / hd}; }
  D3 back(D3 q) const { D3 p{q.x * hw, q.y * hh, q.z * hd}; if (R != 0) { double& a = d.axis ? p.y : p.x; double t = a / std::fabs(R), r = R > 0 ? p.z + R : -R - p.z; a = std::sin(t) * r; p.z = R > 0 ? std::cos(t) * r - R : -R - std::cos(t) * r; } return p; }
  double turn(D3 a, D3 b) const { return R == 0 ? 0 : std::fabs((d.axis ? (a.y - b.y) * hh : (a.x - b.x) * hw) / R); }
  bool face(D3 a, D3 b, D3 c) const { D3 p = m.pt(a), q = m.pt(b), r = m.pt(c), n = cutg::cross(q - p, r - p); double l = len(n); if (!(l > 0)) return false; n = n * ((flip ? -1 : 1) / l); D3 ax{0, 0, 1}; if (R != 0) { D3 o = (p + q + r) * (1. / 3); double s = d.axis ? o.y : o.x, z = R > 0 ? o.z + R : -R - o.z, t = std::atan2(s, z), sn = std::sin(t) * (R > 0 ? 1 : -1), cs = std::cos(t); ax = d.axis ? D3{0, sn, cs} : D3{sn, 0, cs}; } double k = cutg::dot(n, ax); return ((d.both & 1) ? std::fabs(k) : k) >= d.cosMax; }
  Bx box() const { X34 iv = m.inv(); Bx b; int n = R != 0 ? 33 : 2; for (int i = 0; i < n; i++) for (int j = 0; j < n; j++) for (int k = 0; k < 2; k++) b.add(iv.pt(back({i * 2. / (n - 1) - 1, j * 2. / (n - 1) - 1, k * 2. - 1}))); double g = b.size() * .01; for (int i = 0; i < 3; i++) { b.lo[i] -= g; b.hi[i] += g; } return b; } };
struct DV { D3 w, n, q[5]; };
bool less3(D3 a, D3 b) { return a.x != b.x ? a.x < b.x : a.y != b.y ? a.y < b.y : a.z < b.z; }
DV lerpV(const DV& a, const DV& b, double t, int nq) { DV r; r.w = a.w + (b.w - a.w) * t; r.n = a.n + (b.n - a.n) * t; for (int i = 0; i < nq; i++) r.q[i] = a.q[i] + (b.q[i] - a.q[i]) * t; return r; }
double planeD(const DV& v, int q, int k) { const D3& p = v.q[q]; double c = k < 2 ? p.x : k < 4 ? p.y : p.z; return k & 1 ? 1 + c : 1 - c; } // 0보다 크면 안
void halve(const std::vector<DV>& p, int q, int k, int nq, std::vector<DV>& in, std::vector<DV>* outp) { // 이웃한 면에서도 같은 점이 나오게 변의 방향을 늘 같게 잡는다
  in.clear(); if (outp) outp->clear(); size_t m = p.size(); for (size_t i = 0; i < m; i++) { const DV &a = p[i], &b = p[(i + 1) % m]; double da = planeD(a, q, k), db = planeD(b, q, k); if (da >= 0) in.push_back(a); if (outp && da <= 0) outp->push_back(a); if ((da > 0 && db < 0) || (da < 0 && db > 0)) { DV c = less3(b.w, a.w) ? lerpV(b, a, db / (db - da), nq) : lerpV(a, b, da / (da - db), nq); in.push_back(c); if (outp) outp->push_back(c); } } }

struct Carver {
  HScene& S; std::unordered_map<uint64_t, std::shared_ptr<HMesh>>*old = nullptr, keep; std::unordered_map<int, Bx> lb; std::mutex mu; double tris = 0; int n = 0; bool elems = false;
  Carver(HScene& s) : S(s) { if (s.cache_) old = &s.cache_->made; for (auto& m : s.meshes) elems |= !m->elem.empty(); }
  const Bx& local(int m) { auto it = lb.find(m); if (it != lb.end()) return it->second; Bx b; auto& M = *S.meshes[m]; for (uint32_t i = 0; i < M.h.nVerts; i++) b.add(d3(M.P + 3 * i)); return lb.emplace(m, b).first->second; }
  Bx world(const SgInstance& I) { const Bx& b = local(I.mesh); Bx o; X34 x(I.xform); if (b.lo[0] > b.hi[0]) return o; for (int c = 0; c < 8; c++) o.add(x.pt({c & 1 ? b.lo[0] : b.hi[0], c & 2 ? b.lo[1] : b.hi[1], c & 4 ? b.lo[2] : b.hi[2]})); return o; }
  uint64_t idOf(const SgInstance& I) { auto& M = *S.meshes[I.mesh]; uint64_t h = M.h.hash ? M.h.hash : (uint64_t)(uintptr_t)&M; return hashB(I.xform, sizeof I.xform, mixH(h, elems ? 7 : 3)); }
  std::shared_ptr<HMesh> find(uint64_t k) { std::lock_guard<std::mutex> g(mu); auto it = keep.find(k); if (it != keep.end()) return it->second; if (old) { auto j = old->find(k); if (j != old->end()) { keep[k] = j->second; return j->second; } } return nullptr; }
  void save(uint64_t k, const std::shared_ptr<HMesh>& m) { std::lock_guard<std::mutex> g(mu); keep[k] = m; tris += m->h.nTris; n++; }
  int add(const std::shared_ptr<HMesh>& m) { S.meshes.push_back(m); return (int)S.meshes.size() - 1; }
  bool solid(const SgInstance& I) const { return I.light < 0 && I.vis != 0 && I.mesh >= 0 && I.mesh < (int)S.meshes.size() && I.matCount > 0 && I.matOffset >= 0 && I.matOffset + I.matCount <= (int)S.matTable.size() && S.meshes[I.mesh]->h.nTris > 0; }
  std::set<uint32_t> list(int off, int cnt) const { std::set<uint32_t> s; for (int i = 0; i < cnt; i++) if (off + i >= 0 && off + i < (int)S.nodeLists.size()) s.insert(S.nodeLists[off + i]); return s; }
  template <class F> void jobs(size_t nj, F f) { if (nj >= 8) parallelFor((int)nj, 1, [&](int i) { bool o = t_in; t_in = true; f(i); t_in = o; }); else for (int i = 0; i < (int)nj; i++) f(i); }

  // ---- 스캐터: 경계 밖으로 나간 부분을 잘라 낸다
  void scatter() {
    if (S.cutSegs.empty()) return; int nc = 0; for (auto& q : S.cutSegs) nc = std::max(nc, q.cut + 1); nc = std::min(nc, 100000); std::vector<Shape2> sh(nc); std::vector<uint64_t> hs(nc, 11); for (auto q : S.cutSegs) if (q.cut >= 0 && q.cut < nc && q.zone >= 0 && q.zone < 3) { sh[q.cut].s.push_back({q.a[0], q.a[1], q.b[0], q.b[1], q.zone, q.wind}); int c = q.cut; q.cut = 0; hs[c] = hashB(&q, sizeof q, hs[c]); } for (auto& s : sh) s.build();
    std::vector<int> v; for (size_t i = 0; i < S.insts.size(); i++) { auto& I = S.insts[i]; int c = (int)I._pad2[1] - 1; if (c < 0 || c >= nc || sh[c].s.empty() || !solid(I)) continue; Bx b = world(I); if (!sh[c].crosses(b.lo[0], b.lo[1], b.hi[0], b.hi[1])) { if (!sh[c].in((b.lo[0] + b.hi[0]) * .5, (b.lo[1] + b.hi[1]) * .5)) I.vis = 0; continue; } v.push_back((int)i); }
    std::vector<std::shared_ptr<HMesh>> out(v.size()); std::atomic<size_t> sum{0}; std::atomic<bool> full{false};
    jobs(v.size(), [&](int j) {
      const SgInstance& I = S.insts[v[j]]; int c = (int)I._pad2[1] - 1; uint64_t key = mixH(idOf(I), hs[c] ^ 0x51); if ((out[j] = find(key))) return; if (sum > 120000000) { full = true; return; } const HMesh& M = *S.meshes[I.mesh]; X34 x(I.xform); Maker k(M, false, 65536); std::vector<int> tmp; std::vector<S3> sg;
      for (uint32_t f = 0; f < M.h.nTris; f++) sh[c].tri(x.pt(d3(M.P + 3 * M.idx[3 * f])), x.pt(d3(M.P + 3 * M.idx[3 * f + 1])), x.pt(d3(M.P + 3 * M.idx[3 * f + 2])), tmp, sg, [&](const Bary& b) { k.part(f, b); }, [&] { k.whole(f); }); out[j] = k.done(key); sum += out[j]->h.nTris; save(key, out[j]); });
    for (size_t j = 0; j < v.size(); j++) if (out[j]) { auto& I = S.insts[v[j]]; if (!out[j]->h.nTris) I.vis = 0; else I.mesh = add(out[j]); } if (full) sgLog("Scatter: too many objects at the edge, some are not cut"); }

  // ---- SkyClip: 상자나 물체로 자르고, 속이 찬 물체의 단면을 막는다
  std::shared_ptr<HMesh> cutBy(const SgInstance& I, const Bvh& B, const std::vector<T3>& bt, const SgClip& C, uint64_t key, double lift, bool join, bool& same) { // lift: 겹친 물체의 단면이 번갈아 보이지 않게 작은 쪽을 살짝 띄운다
    const HMesh& M = *S.meshes[I.mesh]; X34 x(I.xform), xi = x.inv(); bool inv = C.invert != 0, fl = x.det() < 0; std::vector<T3> at; worldTris(M, x, at); Bvh A; A.build(at); double e = 4e-7 * std::max(A.all.far_(), B.all.far_()) + 1e-12; int nt = (int)at.size(); size_t nb = bt.size();
    std::vector<std::vector<S3>> sg(nt), sb(nb); std::vector<char> res(nt, 0); std::vector<std::vector<Bary>> pc(nt); std::vector<std::map<int, int>> mc(nb); std::mutex lk; auto unit = [](const T3& t, D3& o) { o = cutg::cross(t.v[1] - t.v[0], t.v[2] - t.v[0]); double l = len(o); if (!(l > 0)) return false; o = o * (1 / l); return true; };
    pf(nt, 1024, [&](int f) {
      D3 n; if (!unit(at[f], n)) return; Bx b; for (auto& q : at[f].v) b.add(q); std::vector<std::pair<int, S3>> mine; B.meet(b, e, [&](int u) { S3 s; D3 m; if (planeSeg(at[f], n, bt[u], e, s)) sg[f].push_back(s); if (unit(bt[u], m) && planeSeg(bt[u], m, at[f], e, s)) mine.push_back({u, s}); });
      if (!mine.empty()) { std::lock_guard<std::mutex> g(lk); for (auto& q : mine) { sb[q.first].push_back(q.second); mc[q.first][M.mat[f] % I.matCount]++; } }
      auto stay = [&](D3 p) { int c = B.flat(p, n, e * 2); return c ? (inv ? c > 0 : c < 0) : B.inside(p) == inv; };
      // 뒤집힌 배치는 worldTris에서 꼭짓점 순서를 바꿨으므로 무게 좌표도 되돌린다
      splitTri(at[f].v[0], at[f].v[1], at[f].v[2], sg[f], e, stay, [&](const Bary& r) { Bary q = r; if (fl) { for (auto& w : q.v) std::swap(w[1], w[2]); for (int k = 0; k < 3; k++) std::swap(q.v[1][k], q.v[2][k]); } pc[f].push_back(q); }, [&] { res[f] = 1; }); });
    Maker k(M, true, I.matCount); same = true; for (int f = 0; f < nt; f++) { if (res[f]) { k.whole(f); continue; } same = false; for (auto& q : pc[f]) k.part(f, q); } std::vector<std::vector<T3>> caps(nb);
    pf((int)nb, 64, [&](int u) { auto& t = bt[u]; Bx b; for (auto& q : t.v) b.add(q); D3 n; if (!b.meets(A.all, e) || !unit(t, n)) return;
      splitTri(t.v[0], t.v[1], t.v[2], sb[u], e, [&](D3 p) { return !A.flat(p, n, e * 2) && A.inside(p) && !(join && B.inside(p + n * (e * 16))); }, [&](const Bary& r) { T3 q; for (int c = 0; c < 3; c++) q.v[c] = t.v[0] * r.v[c][0] + t.v[1] * r.v[c][1] + t.v[2] * r.v[c][2]; caps[u].push_back(q); }, [&] { caps[u].push_back(t); }); });
    std::map<int, int> tot; for (auto& q : mc) for (auto& w : q) tot[w.first] += w.second; double ms = C.mapSize > 0 ? C.mapSize : 1;
    for (size_t u = 0; u < nb; u++) { if (caps[u].empty()) continue; same = false; D3 n; unit(bt[u], n); if (!inv) n = n * -1.; D3 ln = x.tr(n); int ax = std::fabs(n.x) > std::fabs(n.y) && std::fabs(n.x) > std::fabs(n.z) ? 0 : std::fabs(n.y) > std::fabs(n.z) ? 1 : 2; auto& cnt = mc[u].empty() ? tot : mc[u]; int m = 0, best = -1; for (auto& q : cnt) if (q.second > best) { best = q.second; m = q.first; } if (C.mat >= 0) m = I.matCount;
      for (auto& q : caps[u]) { D3 p[3]; D2 uv[3]; for (int c = 0; c < 3; c++) { p[c] = xi.pt(q.v[c] + n * lift); uv[c] = {(ax == 0 ? q.v[c].y : q.v[c].x) / ms, (ax == 2 ? q.v[c].y : q.v[c].z) / ms}; } k.face(p, ln, uv, (uint16_t)m, 0xffffff); } }
    return same ? nullptr : k.done(key); }
  void clip() {
    for (size_t ci = 0; ci < S.clips.size(); ci++) {
      const SgClip C = S.clips[ci]; std::vector<T3> bt; bool join = false; uint64_t ch = hashB(C.inv, sizeof C.inv, C.invert ? 23 : 29); ch = hashB(&C.mapSize, 4, ch); std::map<int64_t, std::pair<int, int>> tab; // 단면 재질을 더한 재질표
      if (C.inst >= 0) { if (C.inst >= (int)S.insts.size()) continue; auto& I = S.insts[C.inst]; if (I.mesh < 0 || I.mesh >= (int)S.meshes.size()) continue; worldTris(*S.meshes[I.mesh], X34(I.xform), bt); ch = mixH(ch, idOf(I));
        while (C.invert && ci + 1 < S.clips.size() && S.clips[ci + 1].invert == 2 && S.clips[ci + 1].inst >= 0) { int z = S.clips[++ci].inst; if (z >= (int)S.insts.size()) continue; auto& J = S.insts[z]; if (J.mesh < 0 || J.mesh >= (int)S.meshes.size()) continue; std::vector<T3> q; worldTris(*S.meshes[J.mesh], X34(J.xform), q); bt.insert(bt.end(), q.begin(), q.end()); ch = mixH(ch, idOf(J)); join = true; } }
      else { X34 m = X34(C.inv).inv(); bool fl = m.det() < 0; static const int Q[12][3] = {{0, 2, 1}, {1, 2, 3}, {4, 5, 6}, {5, 7, 6}, {0, 1, 4}, {1, 5, 4}, {2, 6, 3}, {3, 6, 7}, {0, 4, 2}, {2, 4, 6}, {1, 3, 5}, {3, 7, 5}}; for (auto& q : Q) { T3 t; for (int k = 0; k < 3; k++) { int z = q[fl && k ? 3 - k : k]; t.v[k] = m.pt({z & 1 ? 1. : -1., z & 2 ? 1. : -1., z & 4 ? 1. : -1.}); } bt.push_back(t); } }
      if (bt.empty()) continue; Bvh B; B.build(bt); double bs = B.all.size(); auto only = list(C.listOff, C.listCount); bool inv = C.invert != 0, mt = C.mat >= 0 && C.mat < (int)S.mats.size();
      std::vector<int> v; for (size_t i = 0; i < S.insts.size(); i++) { auto& I = S.insts[i]; if (!solid(I) || !(I.vis & SGV_CLIPPABLE) || (int)i == C.inst || (!only.empty() && !only.count(I._pad2[0])) || X34(I.xform).det() == 0) continue; if (!world(I).meets(B.all, 1e-6 * bs)) { if (inv) I.vis = 0; continue; } v.push_back((int)i); }
      std::vector<int> lv(v.size(), 0); if (v.size() < 3000) { std::vector<Bx> wb; for (int i : v) wb.push_back(world(S.insts[i])); auto vol = [](const Bx& b) { return (b.hi[0] - b.lo[0]) * (b.hi[1] - b.lo[1]) * (b.hi[2] - b.lo[2]); }; std::vector<int> o(v.size()); for (size_t i = 0; i < o.size(); i++) o[i] = (int)i; std::stable_sort(o.begin(), o.end(), [&](int a, int b) { return vol(wb[a]) > vol(wb[b]); }); for (size_t i = 0; i < o.size(); i++) for (size_t k = 0; k < i; k++) if (wb[o[i]].meets(wb[o[k]], 0)) lv[o[i]] = std::min(20, std::max(lv[o[i]], lv[o[k]] + 1)); } double step = std::max(2e-5 / std::max((double)S.set.unitMeters, 1e-6), 5e-6 * B.all.far_());
      std::vector<std::shared_ptr<HMesh>> out(v.size()); jobs(v.size(), [&](int j) { const SgInstance& I = S.insts[v[j]]; uint64_t key = mixH(mixH(idOf(I), ch), (uint64_t)I.matCount * 64 + lv[j] * 2 + (mt ? 1 : 0)); if ((out[j] = find(key))) return; bool same; SgClip q = C; if (!mt) q.mat = -1; if ((out[j] = cutBy(I, B, bt, q, key, lv[j] * step, join, same))) save(key, out[j]); });
      for (size_t j = 0; j < v.size(); j++) { auto& I = S.insts[v[j]]; if (!out[j]) continue; if (!out[j]->h.nTris) { I.vis = 0; continue; } I.mesh = add(out[j]); if (!mt) continue;
        auto k = ((int64_t)I.matOffset << 32) | (uint32_t)I.matCount; auto it = tab.find(k); if (it == tab.end()) { int o = (int)S.matTable.size(); for (int c = 0; c < I.matCount; c++) { int z = S.matTable[I.matOffset + c]; S.matTable.push_back(z); } S.matTable.push_back(C.mat); it = tab.emplace(k, std::make_pair(o, I.matCount + 1)).first; } I.matOffset = it->second.first; I.matCount = it->second.second; } }
    for (auto& C : S.clips) if (C.inst >= 0 && C.inst < (int)S.insts.size()) S.insts[C.inst].vis = 0; S.clips.clear(); }

  // ---- SkyDecal: 표면을 데칼 상자로 오려 투영 UV를 준다
  std::shared_ptr<HMesh> paste(const SgInstance& I, const std::vector<const Proj*>& all, const Bx& bb, uint64_t key) { // all[0] = 붙일 데칼, 나머지 = 먼저 붙어 솟은 데칼(그 자리는 뺀다)
    const HMesh& M = *S.meshes[I.mesh]; X34 x(I.xform), xi = x.inv(); bool fl = x.det() < 0; int nt = (int)M.h.nTris, nq = (int)all.size(); const Proj& P = *all[0]; std::vector<std::vector<std::array<DV, 3>>> got(nt); double us[5]; for (int q = 0; q < nq; q++) us[q] = std::fabs(all[q]->R) * .25 / std::max(1e-12, std::cbrt(std::fabs(all[q]->m.det())));
    auto cut = [&](const DV& u, const DV& v) { for (int q = 0; q < nq; q++) if (all[q]->R != 0 && (all[q]->turn(u.q[q], v.q[q]) > .07 || len(u.w - v.w) > us[q])) return true; return false; };
    pf(nt, 2048, [&](int f) {
      std::array<DV, 3> t; Bx b; for (int k = 0; k < 3; k++) { DV& v = t[fl && k ? 3 - k : k]; v.w = x.pt(d3(M.P + 3 * M.idx[3 * f + k])); b.add(v.w); v3 n = octDec(M.octN[3 * f + k]); v.n = xi.tr({n.x, n.y, n.z}); double l = len(v.n); if (l > 0) v.n = v.n * (1 / l); } if (!b.meets(bb, 0)) return; for (auto& v : t) for (int q = 0; q < nq; q++) v.q[q] = all[q]->map(v.w);
      struct W { std::array<DV, 3> t; int d; }; std::vector<W> st{{t, 0}}; std::vector<DV> a, c, o;
      while (!st.empty()) {
        W w = st.back(); st.pop_back(); Bx qb; for (auto& v : w.t) qb.add(v.w); if (!qb.meets(bb, 0)) continue;
        if (w.d < 14) { bool m[3]; int cn = 0; for (int k = 0; k < 3; k++) cn += m[k] = cut(w.t[k], w.t[(k + 1) % 3]);
          if (cn) { // 구부린 데칼은 곧은 조각으로 나눈다. 변만 보고 정하므로 틈이 생기지 않는다
            auto mid = [&](int k) { const DV &u = w.t[k % 3], &v = w.t[(k + 1) % 3]; DV r = lerpV(u, v, .5, 0); r.w = (u.w + v.w) * .5; for (int z = 0; z < nq; z++) r.q[z] = all[z]->map(r.w); return r; }; auto psh = [&](const DV& p, const DV& q, const DV& r) { st.push_back({{p, q, r}, w.d + 1}); };
            int r = cn == 1 ? (m[0] ? 0 : m[1] ? 1 : 2) : cn == 2 ? (!m[2] ? 0 : !m[0] ? 1 : 2) : 0; const DV &A = w.t[r], &B = w.t[(r + 1) % 3], &C = w.t[(r + 2) % 3]; DV ab = mid(r); if (cn == 1) { psh(A, ab, C); psh(ab, B, C); continue; }
            DV bc = mid(r + 1); if (cn == 2) { psh(ab, B, bc); psh(A, ab, bc); psh(A, bc, C); continue; } DV ca = mid(r + 2); psh(A, ab, ca); psh(ab, B, bc); psh(ca, bc, C); psh(ab, bc, ca); continue; } }
        if (!P.face(w.t[0].w, w.t[1].w, w.t[2].w)) continue; bool bad = false; for (int k = 0; k < 3; k++) bad |= P.turn(w.t[k].q[0], w.t[(k + 1) % 3].q[0]) > 3; if (bad) continue;
        a.assign(w.t.begin(), w.t.end()); for (int k = 0; k < 6 && a.size() >= 3; k++) { halve(a, 0, k, nq, c, nullptr); a.swap(c); } if (a.size() < 3) continue; std::vector<std::vector<DV>> cur{a}, ps;
        for (int q = 1; q < nq; q++) { if (!all[q]->face(w.t[0].w, w.t[1].w, w.t[2].w)) continue; ps.clear(); for (auto& z : cur) { std::vector<DV> in = z; for (int k = 0; k < 6 && in.size() >= 3; k++) { halve(in, q, k, nq, c, &o); if (o.size() >= 3) ps.push_back(o); in.swap(c); } } cur.swap(ps); }
        for (auto& z : cur) for (size_t k = 1; k + 1 < z.size(); k++) got[f].push_back({z[0], z[k], z[k + 1]}); } });
    HMesh Z{}; Z.h = M.h; Z.h.nVerts = 0; bool ele = !M.elem.empty(); if (ele) Z.elem.push_back(0); if (!M.poly.empty()) Z.poly.push_back(0); Maker k(Z, true, 1); std::unordered_map<uint64_t, uint32_t> at;
    for (int f = 0; f < nt; f++) for (auto& t : got[f]) {
      uint32_t id[3]; for (int c = 0; c < 3; c++) { float p[3] = {(float)t[c].w.x + 0.f, (float)t[c].w.y + 0.f, (float)t[c].w.z + 0.f}; auto r = at.emplace(hashB(p, 12, 5), (uint32_t)(k.P.size() / 3)); if (r.second) k.P.insert(k.P.end(), p, p + 3); id[c] = r.first->second; } if (id[0] == id[1] || id[1] == id[2] || id[2] == id[0]) continue; auto cl = [](double q) { return (float)std::max(5e-4, std::min(1 - 5e-4, q * .5 + .5)); };
      for (int c = 0; c < 3; c++) { k.I.push_back(id[c]); D3 n = t[c].n; double l = len(n); k.N.push_back(octEnc(l > 1e-9 ? V((float)(n.x / l), (float)(n.y / l), (float)(n.z / l)) : V(0, 0, 1))); k.a0.push_back(cl(t[c].q[0].x)); k.a0.push_back(cl(t[c].q[0].y)); } k.mt.push_back(0); k.El.push_back(ele ? M.elem[f] : 0); k.Po.push_back(M.poly.empty() ? (uint32_t)f : M.poly[f]); }
    return k.done(key); }
  static uint64_t sig(const SgDecal& d, uint64_t h) { SgDecal q = d; q.mat = q.order = q.listOff = q.listCount = 0; return hashB(&q, sizeof q, h); }
  void decals() {
    if (S.decals.empty()) return; size_t nd = S.decals.size(); std::vector<int> od(nd), rank(nd, 1); for (size_t i = 0; i < nd; i++) od[i] = (int)i; std::stable_sort(od.begin(), od.end(), [&](int a, int b) { return S.decals[a].order < S.decals[b].order; }); std::vector<Proj> pr; std::vector<Bx> bb; for (auto& d : S.decals) { pr.emplace_back(d); bb.push_back(pr.back().box()); }
    for (size_t i = 0; i < nd; i++) for (size_t j = 0; j < i; j++) if (bb[od[i]].meets(bb[od[j]], 0)) rank[od[i]] = std::max(rank[od[i]], rank[od[j]] + 1); size_t nBase = S.insts.size(); std::vector<int> owner; std::vector<char> up(nd, 0); for (size_t i = 0; i < nd; i++) { int m = S.decals[i].mat; up[i] = m >= 0 && m < (int)S.mats.size() && S.mats[m].dispTex >= 0 && S.mats[m].dispAmt != 0; } double off = 2e-5 / std::max(S.set.unitMeters, 1e-6f);
    for (int di : od) {
      const SgDecal& D = S.decals[di]; if (D.mat < 0 || D.mat >= (int)S.mats.size() || !(D.w > 0 && D.h > 0 && D.depth > 0) || pr[di].m.det() == 0) continue; auto only = list(D.listOff, D.listCount); bool ex = (D.both & 2) != 0; /* 목록의 물체에만, 또는 목록의 물체만 빼고 */ size_t from = S.insts.size();
      for (size_t i = 0; i < from; i++) {
        SgInstance I = S.insts[i]; if (!solid(I) || (!only.empty() && (only.count(I._pad2[0]) != 0) == ex)) continue; int own = i >= nBase ? owner[i - nBase] : -1; if ((own >= 0 && !up[own]) || X34(I.xform).det() == 0 || !world(I).meets(bb[di], 0)) continue;
        Proj me = pr[di]; if (own >= 0) me.d.cosMax = std::min(me.d.cosMax, -.05f); std::vector<const Proj*> all{&me}; uint64_t key = mixH(idOf(I), sig(me.d, 91)); bool past = own < 0; for (int k : od) { if (k == di || all.size() > 4) break; if (k == own) { past = true; continue; } if (!past || !up[k] || !bb[k].meets(bb[di], 0)) continue; auto l = list(S.decals[k].listOff, S.decals[k].listCount); if (!l.empty() && (l.count(I._pad2[0]) != 0) == ((S.decals[k].both & 2) != 0)) continue; all.push_back(&pr[k]); key = mixH(key, sig(S.decals[k], 92)); }
        auto R = find(key); if (!R) { R = paste(I, all, bb[di], key); save(key, R); } if (!R->h.nTris) continue;
        I.mesh = add(R); I.matOffset = (int)S.matTable.size(); I.matCount = 1; S.matTable.push_back(D.mat); I.vis = (I.vis & ~SGV_SHADOW) | SGV_DECAL; I._pad2[1] = 0; for (int q = 0; q < 12; q++) I.xform[q] = q == 0 || q == 5 || q == 10 ? 1.f : 0.f; S.insts.push_back(I); owner.push_back(di); }
      if (S.insts.size() > from) S.displace((int)from, (float)(std::max(off, 5e-6 * bb[di].far_()) * rank[di]), &keep); } }
};
}
void HScene::carve() {
  if (clips.empty() && cutSegs.empty() && decals.empty()) { if (cache_) cache_->made.clear(); return; }
  Carver c(*this); c.scatter(); if (!clips.empty()) c.clip(); c.decals(); if (cache_) cache_->made.swap(c.keep); if (c.n) sgLog("Cut and decal shapes: %d, %.2f million triangles", c.n, c.tris / 1e6); }
