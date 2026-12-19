// 삼각형을 선분들로 정확히 나누는 코드. 엔진(carve.cpp)과 플러그인(scatview.cpp)이 함께 쓴다
#pragma once
#include <vector>
#include <cmath>
#include <algorithm>
#include <unordered_map>
#include <cstdint>
#include <cstring>
#include <cstddef>
namespace cutg {
struct D3 { double x, y, z; }; struct D2 { double x, y; };
inline D3 operator+(D3 a, D3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; } inline D3 operator-(D3 a, D3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; } inline D3 operator*(D3 a, double s) { return {a.x * s, a.y * s, a.z * s}; }
inline double dot(D3 a, D3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; } inline D3 cross(D3 a, D3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; } inline double len(D3 a) { return std::sqrt(dot(a, a)); }
inline double cr(D2 a, D2 b) { return a.x * b.y - a.y * b.x; }
struct S3 { D3 a, b; };            // 삼각형 평면 위의 선분
struct Bary { double v[3][3]; };   // 조각 삼각형의 세 꼭짓점(원래 삼각형의 무게 좌표)

// 삼각형 abc를 선분들로 나누고, 조각마다 keep(가운데 점)을 물어 남길 조각을 emit한다. 모두 남으면 원래 삼각형 그대로 whole()
template <class K, class E, class W> void splitTri(D3 a, D3 b, D3 c, const std::vector<S3>& in, double eps, K keep, E emit, W whole) {
  D3 e1 = b - a, e2 = c - a, n = cross(e1, e2); double L1 = len(e1), nl = len(n); if (in.empty() || !(nl > 1e-14 * (dot(e1, e1) + dot(e2, e2))) || !(L1 > 0)) { if (keep((a + b + c) * (1. / 3))) whole(); return; }
  D3 X = e1 * (1 / L1), Y = cross(n * (1 / nl), X); auto to = [&](D3 p) { D3 q = p - a; return D2{dot(q, X), dot(q, Y)}; }; D2 B = to(b), C = to(c); double inv = 1 / cr(B, C); typedef std::vector<D2> Poly; struct Sg { D2 a, b; }; struct Job { Poly p; std::vector<Sg> s; };
  std::vector<Job> st; st.push_back({{{0, 0}, B, C}, {}}); for (auto& q : in) st[0].s.push_back({to(q.a), to(q.b)}); std::vector<Poly> good; bool lost = false; uint32_t rnd = 1;
  auto clipSeg = [&](const Poly& p, Sg& s) { // 볼록한 조각 안에 남는 부분만. 경계에 붙은 것도 버린다
    double t0 = 0, t1 = 1; D2 d{s.b.x - s.a.x, s.b.y - s.a.y}; double L = std::hypot(d.x, d.y); if (L <= eps) return false; double off = -1e300; for (size_t i = 0; i < p.size(); i++) { D2 u = p[i], v = p[(i + 1) % p.size()]; D2 e{v.x - u.x, v.y - u.y}; double l = std::hypot(e.x, e.y); if (l <= 0) continue; double da = cr(e, {s.a.x - u.x, s.a.y - u.y}) / l, dd = cr(e, d) / l; double m = std::max(da, da + dd); if (m <= eps) return false; off = std::max(off, -m);
      if (std::fabs(dd) < 1e-300) { if (da < 0) return false; continue; } double t = -da / dd; if (dd > 0) t0 = std::max(t0, t); else t1 = std::min(t1, t); } (void)off; if ((t1 - t0) * L <= eps) return false; Sg r{{s.a.x + d.x * t0, s.a.y + d.y * t0}, {s.a.x + d.x * t1, s.a.y + d.y * t1}}; s = r; return true; };
  { std::vector<Sg> z; for (auto& s : st[0].s) if (clipSeg(st[0].p, s)) z.push_back(s); st[0].s.swap(z); }
  size_t guard = 0;
  while (!st.empty()) {
    Job j = std::move(st.back()); st.pop_back(); if (j.s.empty() || ++guard > 4000000) { D2 m{0, 0}; double ar = 0; for (size_t i = 1; i + 1 < j.p.size(); i++) { D2 u{j.p[i].x - j.p[0].x, j.p[i].y - j.p[0].y}, v{j.p[i + 1].x - j.p[0].x, j.p[i + 1].y - j.p[0].y}; double k = cr(u, v); ar += k; m.x += k * (u.x + v.x) / 3; m.y += k * (u.y + v.y) / 3; } if (!(ar > eps * eps)) continue; D2 q{j.p[0].x + m.x / ar, j.p[0].y + m.y / ar}; if (keep(a + X * q.x + Y * q.y)) good.push_back(std::move(j.p)); else lost = true; continue; }
    D2 o, dir; bool free = false; if (j.s.size() > 24) { double x0 = 1e300, x1 = -1e300, y0 = 1e300, y1 = -1e300; std::vector<double> mx, my; for (auto& s : j.s) { double x = (s.a.x + s.b.x) * .5, y = (s.a.y + s.b.y) * .5; mx.push_back(x); my.push_back(y); x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y); } bool h = x1 - x0 >= y1 - y0; auto& v = h ? mx : my; std::nth_element(v.begin(), v.begin() + v.size() / 2, v.end()); double k = v[v.size() / 2]; if (h) { o = {k, 0}; dir = {0, 1}; } else { o = {0, k}; dir = {1, 0}; } free = true; }
    Poly P, Q; std::vector<Sg> sp, sq; for (int tries = 0; tries < 2; tries++) {
      size_t pick = 0; if (!free) { rnd = rnd * 1664525u + 1013904223u; pick = (rnd >> 8) % j.s.size(); Sg s = j.s[pick]; double l = std::hypot(s.b.x - s.a.x, s.b.y - s.a.y); o = s.a; dir = {(s.b.x - s.a.x) / l, (s.b.y - s.a.y) / l}; }
      auto ds = [&](D2 q) { return cr(dir, {q.x - o.x, q.y - o.y}); }; P.clear(); Q.clear(); sp.clear(); sq.clear(); size_t m = j.p.size(); double hi = 0, lo = 0; for (size_t i = 0; i < m; i++) { D2 u = j.p[i], v = j.p[(i + 1) % m]; double du = ds(u), dv = ds(v); hi = std::max(hi, du); lo = std::min(lo, du); if (du >= -eps) P.push_back(u); if (du <= eps) Q.push_back(u); if ((du > eps && dv < -eps) || (du < -eps && dv > eps)) { double t = du / (du - dv); D2 w{u.x + (v.x - u.x) * t, u.y + (v.y - u.y) * t}; P.push_back(w); Q.push_back(w); } }
      if (hi <= eps || lo >= -eps || P.size() < 3 || Q.size() < 3) { if (free) { free = false; continue; } P = j.p; Q.clear(); sp = j.s; sp.erase(sp.begin() + pick); break; } // 선이 조각의 경계에 붙어 있다
      for (size_t i = 0; i < j.s.size(); i++) { Sg s = j.s[i]; double da = ds(s.a), db = ds(s.b); if (std::fabs(da) <= eps && std::fabs(db) <= eps) continue; if (da >= -eps && db >= -eps) sp.push_back(s); else if (da <= eps && db <= eps) sq.push_back(s); else { double t = da / (da - db); D2 w{s.a.x + (s.b.x - s.a.x) * t, s.a.y + (s.b.y - s.a.y) * t}; (da > 0 ? sp : sq).push_back({s.a, w}); (da > 0 ? sq : sp).push_back({w, s.b}); } } break; }
    auto push = [&](Poly& p, std::vector<Sg>& s) { if (p.size() < 3) return; std::vector<Sg> z; for (auto& q : s) if (std::hypot(q.b.x - q.a.x, q.b.y - q.a.y) > eps) z.push_back(q); st.push_back({std::move(p), std::move(z)}); }; push(P, sp); push(Q, sq); }
  if (!lost) { whole(); return; } auto bar = [&](D2 q, double* o) { o[1] = cr(q, C) * inv; o[2] = cr(B, q) * inv; for (int k = 1; k < 3; k++) if (std::fabs(o[k]) < 1e-12) o[k] = 0; o[0] = 1 - o[1] - o[2]; if (std::fabs(o[0]) < 1e-12) o[0] = 0; };
  for (auto& p : good) for (size_t i = 1; i + 1 < p.size(); i++) { if (!(cr({p[i].x - p[0].x, p[i].y - p[0].y}, {p[i + 1].x - p[0].x, p[i + 1].y - p[0].y}) > 0)) continue; Bary r; bar(p[0], r.v[0]); bar(p[i], r.v[1]); bar(p[i + 1], r.v[2]); emit(r); } }

// 위에서 본 경계. 구역은 셋: 0 = 표면(감긴 수가 0이 아니면 안), 1 = 안에만 둘 곳, 2 = 피할 곳(홀수 번 둘러싸면 안)
struct Seg2 { float ax, ay, bx, by; int32_t zone, wind; };
struct Shape2 {
  std::vector<Seg2> s; bool any[3] = {false, false, false}; double x0 = 0, y0 = 0, x1 = 0, y1 = 0, cell = 1, span = 1; int nx = 0, ny = 0; std::vector<std::vector<int>> grid, row;
  void build() {
    if (s.empty()) return; x0 = y0 = 1e300; x1 = y1 = -1e300; for (auto& q : s) { any[q.zone] = true; x0 = std::min(x0, (double)std::min(q.ax, q.bx)); x1 = std::max(x1, (double)std::max(q.ax, q.bx)); y0 = std::min(y0, (double)std::min(q.ay, q.by)); y1 = std::max(y1, (double)std::max(q.ay, q.by)); }
    span = std::max(x1 - x0, y1 - y0) + 1e-9; double pad = span * 1e-5 + 1e-9; x0 -= pad; y0 -= pad; x1 += pad; y1 += pad; int q = (int)std::min(512., 4 + std::sqrt((double)s.size()) * 2); cell = std::max(x1 - x0, y1 - y0) / q; nx = (int)((x1 - x0) / cell) + 1; ny = (int)((y1 - y0) / cell) + 1; grid.assign((size_t)nx * ny, {}); row.assign((size_t)ny, {});
    for (int i = 0; i < (int)s.size(); i++) { auto& g = s[i]; double lx = std::min(g.ax, g.bx), hx = std::max(g.ax, g.bx), ly = std::min(g.ay, g.by), hy = std::max(g.ay, g.by); int i0 = cx(lx), i1 = cx(hx), j0 = cy(ly), j1 = cy(hy); for (int j = j0; j <= j1; j++) { row[j].push_back(i); for (int k = i0; k <= i1; k++) { double ax = x0 + k * cell, ay = y0 + j * cell; if (touch(g, ax - cell * 1e-3, ay - cell * 1e-3, ax + cell * 1.001, ay + cell * 1.001)) grid[(size_t)j * nx + k].push_back(i); } } } }
  int cx(double x) const { return std::max(0, std::min(nx - 1, (int)std::floor((x - x0) / cell))); } int cy(double y) const { return std::max(0, std::min(ny - 1, (int)std::floor((y - y0) / cell))); }
  static bool touch(const Seg2& g, double ax, double ay, double bx, double by) { double t0 = 0, t1 = 1, dx = (double)g.bx - g.ax, dy = (double)g.by - g.ay; auto ax1 = [&](double o, double d, double lo, double hi) { if (d == 0) return o >= lo && o <= hi; double a = (lo - o) / d, b = (hi - o) / d; if (a > b) std::swap(a, b); t0 = std::max(t0, a); t1 = std::min(t1, b); return t0 <= t1; }; return ax1(g.ax, dx, ax, bx) && ax1(g.ay, dy, ay, by); }
  bool in(double x, double y) const { int w = 0, c[2] = {0, 0}; if (ny && y >= y0 && y <= y1 && x <= x1) for (int i : row[cy(y)]) { auto& g = s[i]; if ((g.ay > y) == (g.by > y)) continue; double q = ((double)g.bx - g.ax) * (y - g.ay) / ((double)g.by - g.ay) + g.ax; if (x >= q) continue; if (g.zone == 0) w += g.by > g.ay ? g.wind : -g.wind; else c[g.zone - 1]++; } return (!any[0] || w != 0) && (!any[1] || (c[0] & 1)) && !(any[2] && (c[1] & 1)); }
  // 네모 안을 지나는 경계
  void nearby(double ax, double ay, double bx, double by, std::vector<int>& o) const { o.clear(); if (!nx || bx < x0 || by < y0 || ax > x1 || ay > y1) return; int i0 = cx(ax), i1 = cx(bx), j0 = cy(ay), j1 = cy(by); for (int j = j0; j <= j1; j++) for (int i = i0; i <= i1; i++) for (int k : grid[(size_t)j * nx + i]) if (touch(s[k], ax, ay, bx, by)) o.push_back(k); if (i0 != i1 || j0 != j1) { std::sort(o.begin(), o.end()); o.erase(std::unique(o.begin(), o.end()), o.end()); } }
  bool crosses(double ax, double ay, double bx, double by) const { if (!nx || bx < x0 || by < y0 || ax > x1 || ay > y1) return false; for (int j = cy(ay); j <= cy(by); j++) for (int i = cx(ax); i <= cx(bx); i++) for (int k : grid[(size_t)j * nx + i]) if (touch(s[k], ax, ay, bx, by)) return true; return false; }
  template <class E, class W> void tri(D3 a, D3 b, D3 c, std::vector<int>& tmp, std::vector<S3>& sg, E emit, W whole) const {
    double lx = std::min(a.x, std::min(b.x, c.x)), hx = std::max(a.x, std::max(b.x, c.x)), ly = std::min(a.y, std::min(b.y, c.y)), hy = std::max(a.y, std::max(b.y, c.y)), e = 1e-7 * (span + std::fabs(lx) + std::fabs(ly)); nearby(lx - e, ly - e, hx + e, hy + e, tmp); sg.clear(); D3 v[3] = {a, b, c};
    for (int i : tmp) { auto& g = s[i]; double dx = (double)g.bx - g.ax, dy = (double)g.by - g.ay, L = std::hypot(dx, dy); if (L <= e) continue; dx /= L; dy /= L; double d[3]; for (int k = 0; k < 3; k++) d[k] = dx * (v[k].y - g.ay) - dy * (v[k].x - g.ax); D3 p[3]; int n = 0; for (int k = 0; k < 3 && n < 2; k++) { int m = (k + 1) % 3; if ((d[k] > 0) != (d[m] > 0)) { double t = d[k] / (d[k] - d[m]); p[n++] = v[k] + (v[m] - v[k]) * t; } } if (n < 2) continue;
      auto at = [&](D3 q) { return dx * (q.x - g.ax) + dy * (q.y - g.ay); }; double t0 = at(p[0]), t1 = at(p[1]); if (t0 > t1) { std::swap(t0, t1); std::swap(p[0], p[1]); } if (t1 < -e || t0 > L + e) continue; D3 q0 = p[0], q1 = p[1]; if (t1 - t0 > e) { double r = t1 - t0; if (t0 < 0) q0 = p[0] + (p[1] - p[0]) * (-t0 / r); if (t1 > L) q1 = p[0] + (p[1] - p[0]) * ((L - t0) / r); } sg.push_back({q0, q1}); }
    splitTri(a, b, c, sg, e, [&](D3 q) { return in(q.x, q.y); }, emit, whole); }
};
// 위를 보는 면들이 덮는 영역의 테두리를 감긴 방향이 있는 선분으로 모은다(서로 맞닿은 변은 지워진다)
struct Edge2 { std::unordered_map<uint64_t, std::vector<std::pair<Seg2, int>>> m; static uint64_t key(const float* a, const float* b) { uint32_t q[4]; memcpy(q, a, 8); memcpy(q + 2, b, 8); uint64_t h = 1469598103934665603ull; for (uint32_t v : q) h = (h ^ v) * 1099511628211ull; return h; }
  void tri(const float* a, const float* b, const float* c) { if (((double)b[0] - a[0]) * ((double)c[1] - a[1]) - ((double)b[1] - a[1]) * ((double)c[0] - a[0]) < 0) std::swap(b, c); edge(a, b); edge(b, c); edge(c, a); }
  void edge(const float* p, const float* q) { float a[2] = {p[0] + 0.f, p[1] + 0.f}, b[2] = {q[0] + 0.f, q[1] + 0.f}; if (a[0] == b[0] && a[1] == b[1]) return; bool sw = a[0] > b[0] || (a[0] == b[0] && a[1] > b[1]); const float *u = sw ? b : a, *v = sw ? a : b; auto& l = m[key(u, v)]; for (auto& e : l) if (e.first.ax == u[0] && e.first.ay == u[1] && e.first.bx == v[0] && e.first.by == v[1]) { e.second += sw ? -1 : 1; return; } l.push_back({Seg2{u[0], u[1], v[0], v[1], 0, 0}, sw ? -1 : 1}); }
  void out(std::vector<Seg2>& o) const { for (auto& l : m) for (auto& e : l.second) if (e.second) { Seg2 s = e.first; s.zone = 0; s.wind = e.second; o.push_back(s); } } };
}
