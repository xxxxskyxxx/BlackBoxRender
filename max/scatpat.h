// 스캐터의 배치 계산: 패턴의 점, 무리 나누기, 경계까지의 거리. 3ds Max 없이도 쓸 수 있게 따로 두었다(패널의 그림과 시험 프로그램이 같은 식을 쓴다)
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
namespace scp {
struct Rn { uint64_t s; Rn(uint32_t a, uint32_t b) { s = ((uint64_t)a << 32 | b) * 0x9E3779B97F4A7C15ull + 0x632BE59BD9B4E019ull; }
  float operator()() { uint64_t z = (s += 0x9E3779B97F4A7C15ull); z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull; z = (z ^ (z >> 27)) * 0x94D049BB133111EBull; return (float)((z ^ (z >> 31)) >> 40) / 16777216.f; } };
// 패턴 번호. 장면 파일에 그대로 저장되므로 순서를 바꾸지 않는다
enum Kind { RANDOM, ROWS, PLACED, GRID, STAGGER, ZIGZAG, HEX, HONEY, UNEVEN, CLUMPS, RINGS, SPIRAL, WAVES, PATH, KINDS };
struct Par { int kind = GRID; float X = 1, Y = 1, shift = 0, jit = 0, shape = 1; uint32_t seed = 1; float cx = 0, cy = 0; /* cx, cy: 동심원과 나선의 가운데 */ };
inline uint32_t hash2(int i, int j) { return (uint32_t)i * 73856093u ^ (uint32_t)j * 19349663u; }
// 네모 (x0, y0)-(x1, y1) 안에 드는 점을 emit(x, y, 번호)로 넘긴다. emit이 false를 돌려주면 그만둔다. 표면의 면마다 불러도 같은 점이 나온다
template <class F> void points(const Par& p, float x0, float y0, float x1, float y1, F emit) {
  const double P2 = 6.283185307179586; float X = std::max(p.X, 1e-6f), Y = std::max(p.Y, 1e-6f), jt = p.jit, sh = std::max(p.shape, 0.f); int k = p.kind;
  if (k == RANDOM) { int n = (int)std::min(1e6f, (x1 - x0) * (y1 - y0) / (X * Y)); for (int i = 0; i < n; i++) { Rn q((uint32_t)i, p.seed + 99u); float x = x0 + (x1 - x0) * q(), y = y0 + (y1 - y0) * q(); if (!emit(x, y, (uint32_t)i)) return; } return; }
  if (k == PLACED || k == PATH) return;
  if (k == RINGS || k == SPIRAL) {
    float pd = jt * std::max(X, Y) + 1e-4f * (X + Y), ax = x0 - pd, ay = y0 - pd, bx = x1 + pd, by = y1 + pd; /* 흔들린 점도 놓치지 않게 조금 넓혀서 찾는다 */ float cn[4][2] = {{ax, ay}, {bx, ay}, {ax, by}, {bx, by}}; double rmax = 0, rmin = std::hypot(std::max(std::max(ax - p.cx, p.cx - bx), 0.f), std::max(std::max(ay - p.cy, p.cy - by), 0.f)), A0 = 0, A1 = P2;
    for (auto& c : cn) rmax = std::max(rmax, (double)std::hypot(c[0] - p.cx, c[1] - p.cy));
    if (rmin > 0) { double ac = std::atan2((ay + by) * .5 - p.cy, (ax + bx) * .5 - p.cx), lo = 0, hi = 0; for (auto& c : cn) { double d = std::remainder(std::atan2((double)c[1] - p.cy, (double)c[0] - p.cx) - ac, P2); lo = std::min(lo, d); hi = std::max(hi, d); } A0 = ac + lo - 1e-6; A1 = ac + hi + 1e-6; } // 가운데에서 본 네모의 방향 범위
    if (k == RINGS) { // 고리 사이는 Y, 고리 위의 간격은 X. 고리마다 반 칸씩 어긋난다
      for (int r = std::max(0, (int)std::floor(rmin / Y)); r <= (int)std::ceil(rmax / Y); r++) { double rad = (double)r * Y; long long n = r ? std::max(1ll, std::llround(P2 * rad / X)) : 1; double off = (r & 1 ? .5 : 0.) + p.shift, m0 = std::ceil(A0 * n / P2 - off), m1 = A1 * n / P2 - off;
        for (double mm = m0; mm < m1 && mm < m0 + n; mm++) { long long m = (((long long)mm % n) + n) % n; uint32_t h = hash2(r, (int)m) ^ 0x5bd1e995u; Rn q(h, p.seed + 99u); double rr = rad + (q() - .5f) * jt * Y, a = P2 * (mm + off + (q() - .5f) * jt) / n; float x = (float)(p.cx + rr * std::cos(a)), y = (float)(p.cy + rr * std::sin(a)); if (x < x0 || x > x1 || y < y0 || y > y1) continue; if (!emit(x, y, h)) return; } }
      return; }
    // 나선: 한 바퀴마다 Y만큼 벌어지는 선 위에 X 간격으로 놓는다
    double b = Y / P2, T0 = rmin / b, T1 = rmax / b;
    for (double w = std::floor((T0 - A1) / P2); w <= std::ceil((T1 - A0) / P2); w++) { double lo = std::max(std::max(T0, 0.), A0 + P2 * w), hi = std::min(T1, A1 + P2 * w); if (!(hi > lo)) continue;
      for (double kk = std::max(0., std::ceil(b * lo * lo / (2 * X)) - 1); ; kk++) { double th = std::sqrt(2 * kk * X / b); if (th >= hi) break; if (th < lo) continue; uint32_t h = (uint32_t)(uint64_t)kk * 2654435761u + 77u; Rn q(h, p.seed + 99u); double r = b * th; float x = (float)(p.cx + r * std::cos(th)) + (q() - .5f) * jt * X, y = (float)(p.cy + r * std::sin(th)) + (q() - .5f) * jt * X; if (x < x0 || x > x1 || y < y0 || y > y1) continue; if (!emit(x, y, h)) return; } }
    return; }
  bool tri = k == HEX || k == HONEY || k == UNEVEN || k == CLUMPS; float dy = tri ? X * .8660254f : Y, pad = jt * .5f + 1 + (k == ZIGZAG || k == WAVES ? std::ceil(sh) : k == UNEVEN ? 1.f : 0.f), cs = std::max(Y, 2 * X); /* cs: 무더기 사이 */
  for (int j = (int)std::floor(y0 / dy - pad); j <= (int)std::ceil(y1 / dy + pad); j++) for (int i = (int)std::floor(x0 / X - pad); i <= (int)std::ceil(x1 / X + pad); i++) {
    if (k == HONEY) { int a = i - (j - (j & 1)) / 2 - j; if (((a % 3) + 3) % 3 == 0) continue; } // 세 점 가운데 하나를 비우면 벌집이 된다
    uint32_t h = hash2(i, j); Rn q(h, p.seed + 99u); float jx = (q() - .5f) * jt, jy = (q() - .5f) * jt, x, y;
    switch (k) {
      case ROWS: x = (i + (j & 1 ? p.shift : 0.f) + jx) * X; y = (j + jy) * Y; break; // 예전 장면의 줄 맞춤과 같은 식. 바꾸지 않는다
      case GRID: x = (i + jx) * X; y = (j + jy) * Y; break;
      case STAGGER: x = (i + (j & 1 ? .5f : 0.f) + jx) * X; y = (j + jy) * Y; break;
      case ZIGZAG: { int m = ((i % 6) + 6) % 6; float t = m < 3 ? m / 3.f : (6 - m) / 3.f; x = (i + jx) * X; y = (j + jy + (t - .5f) * .7f * sh) * Y; } break; // 세 칸 올라가고 세 칸 내려온다
      case WAVES: x = (i + jx) * X; y = (j + jy + .3f * sh * std::sin(6.2831853f * (i / 8.f + (j & 1 ? p.shift : 0.f)))) * Y; break;
      default: x = (i + (j & 1 ? .5f : 0.f) + jx) * X; y = (j + jy) * dy; break; }
    if (k == UNEVEN) { float a = q() * 6.2831853f, r = std::sqrt(q()) * .48f * std::min(sh, 2.f); x += std::cos(a) * r * X; y += std::sin(a) * r * X; }
    if (x < x0 || x > x1 || y < y0 || y > y1) continue;
    if (k == CLUMPS) { float gx = x / cs, gy = y / cs; int a = (int)std::floor(gx), b = (int)std::floor(gy); bool keep = false; float e = q();
      for (int v = -1; v < 2 && !keep; v++) for (int u = -1; u < 2 && !keep; u++) { Rn c(hash2(a + u, b + v) ^ 0x9e3779b9u, p.seed + 7u); float mx = a + u + .2f + .6f * c(), my = b + v + .2f + .6f * c(), rad = (.2f + .22f * c()) * sh; keep = std::hypot(gx - mx, gy - my) < rad * (.7f + .3f * e); }
      if (!keep) continue; }
    if (!emit(x, y, h)) return; }
}

// ---- 무리 나누기: 자리마다 어느 물체를 놓을지 정한다
struct Grp { int shape = 0; /* 0 조각, 1 구름, 2 줄무늬 */ float size = 1, edge = .6f, noise = 0 /* 경계를 흔드는 노이즈의 크기. 0이면 size와 같다 */, soft = 0 /* 이 거리 안에서 이웃 무리와 섞는다 */, empty = 0, angle = 0; uint32_t seed = 1; const float* wt = nullptr; int n = 0; double ws = 0; };
struct GNoise { uint32_t gsd; Rn ih(int a, int b, int c, uint32_t k) const { return Rn((uint32_t)a * 73856093u ^ (uint32_t)b * 19349663u ^ (uint32_t)c * 83492791u, gsd + k); }
  float at(float x, float y, float z, uint32_t k) const { int a = (int)std::floor(x), b = (int)std::floor(y), c = (int)std::floor(z); float u = x - a, v = y - b, w = z - c, s = 0; u = u * u * (3 - 2 * u); v = v * v * (3 - 2 * v); w = w * w * (3 - 2 * w); for (int i = 0; i < 8; i++) s += (i & 1 ? u : 1 - u) * (i & 2 ? v : 1 - v) * (i & 4 ? w : 1 - w) * ih(a + (i & 1), b + (i >> 1 & 1), c + (i >> 2), k)(); return s * 2 - 1; }
  float fbm(float x, float y, float z, uint32_t k) const { float s = 0, f = 1, am = 1; for (int o = 0; o < 3; o++) { s += am * at(x * f + 13.7f * o, y * f + 7.3f * o, z * f + 3.1f * o, k + o); f *= 2.03f; am *= .5f; } return s / 1.75f; } };
// 놓을 물체의 번호(빈 곳이면 -1). u: 경계에서 이웃과 섞을 때 쓰는 0~1 난수
inline int groupAt(const Grp& g, float px, float py, float pz, float u) {
  GNoise N{g.seed * 48271u + 5u}; float gs = std::max(g.size, 1e-4f), inv = 1.f / gs, x = px * inv, y = py * inv, z = pz * inv /* 예전 식과 같은 순서로 계산해야 예전 장면의 무리가 그대로다 */, rt = g.noise > 0 ? std::min(4.f, std::max(.02f, g.noise / gs)) : 1.f;
  if (g.edge > 0) { float w[3] = {0, 0, 0}, f = .9f / rt, am = 1; for (int o = 0; o < 4; o++) { for (int k = 0; k < 3; k++) w[k] += am * N.at(x * f + 17.3f * k, y * f + 5.1f * o, z * f + 9.7f * k, 100 + o * 3 + k); f *= 2.1f; am *= .55f; } float a = g.edge * .9f * std::min(rt, 2.f); x += w[0] * a; y += w[1] * a; z += w[2] * a; }
  double pk[2] = {0, 0}; float hole[2] = {1, 1}, ed = 1e30f; /* [0] 이 자리의 무리, [1] 가장 가까운 이웃 무리. ed: 둘의 경계까지의 거리 */ int s1 = -1, s2 = -1;
  if (g.shape == 1) { // 구름: 물체마다 노이즈 값을 내고 가장 큰 쪽이 차지한다. 양(Mix)이 많은 물체는 값을 조금 올려 준다
    float wm = 0, v1 = -1e30f, v2 = -1e30f; for (int i = 0; i < g.n; i++) wm = std::max(wm, g.wt[i]);
    for (int i = 0; i < g.n; i++) { if (!(g.wt[i] > 0)) continue; float v = N.fbm(x * .8f + 31.7f * i, y * .8f + 17.1f * i, z * .8f + 5.3f * i, 200 + i * 5) + .16f * std::max(-4.f, std::log(g.wt[i] / wm)); if (v > v1) { v2 = v1; s2 = s1; v1 = v; s1 = i; } else if (v > v2) { v2 = v; s2 = i; } }
    if (s1 < 0) return -1; if (s2 >= 0) ed = (v1 - v2) * gs * 1.05f; /* 값의 차이를 거리로: 실제 거리와 견줘 잰 계수 */ if (g.empty > 0) { float f = std::min(.999f, std::max(.001f, g.empty)), th = .27f * 4.91f * (std::pow(f, .14f) - std::pow(1 - f, .14f)); if (N.fbm(x * .6f + 91, y * .6f + 47, z * .6f + 13, 300) < th) return -1; }
    return ed < g.soft && s2 >= 0 && u < .5f * (1 - ed / g.soft) * (1 - ed / g.soft) * (1 + 2 * ed / g.soft) ? s2 : s1; }
  if (g.shape == 2) { // 줄무늬: angle 방향으로 늘어선 띠
    float sv = x * std::cos(g.angle) + y * std::sin(g.angle), b = std::floor(sv), fr = sv - b; int nb = fr < .5f ? (int)b - 1 : (int)b + 1; ed = std::min(fr, 1 - fr) * gs;
    for (int k = 0; k < 2; k++) { Rn q = N.ih(k ? nb : (int)b, 0, 0, 7); pk[k] = q() * g.ws; hole[k] = q(); } }
  else { // 조각: 흩어 놓은 씨앗 가운데 가장 가까운 것의 물체를 쓴다
    int a = (int)std::floor(x), b = (int)std::floor(y), c = (int)std::floor(z); float d[2] = {1e30f, 1e30f};
    for (int i = -1; i < 2; i++) for (int j = -1; j < 2; j++) for (int l = -1; l < 2; l++) { Rn q = N.ih(a + i, b + j, c + l, 1); float zx = a + i + q(), zy = b + j + q(), zz = c + l + q(), dd = ((zx - x) * (zx - x) + (zy - y) * (zy - y) + (zz - z) * (zz - z)) * (.55f + .9f * q()), p0 = q(), h0 = q(); int k = dd < d[0] ? 0 : dd < d[1] ? 1 : -1; if (k < 0) continue;
      if (!k) { d[1] = d[0]; pk[1] = pk[0]; hole[1] = hole[0]; } d[k] = dd; pk[k] = p0 * g.ws; hole[k] = h0; }
    ed = (std::sqrt(d[1]) - std::sqrt(d[0])) * .5f * gs; }
  int k = 0; if (g.soft > 0 && ed < g.soft) { float t = 1 - ed / g.soft; if (u < .5f * t * t * (3 - 2 * t)) k = 1; } // 경계 위에서는 반반, 멀어질수록 제 무리만
  if (hole[k] < g.empty) return -1; int s = -1; double pick = pk[k]; for (int i = 0; i < g.n; i++) { if (!(g.wt[i] > 0)) continue; s = i; if (pick < g.wt[i]) break; pick -= g.wt[i]; } return s;
}

// ---- 경계선까지의 거리(위에서 본 평면)
struct Border { struct S { float ax, ay, bx, by; }; std::vector<S> s; float cell = 1, x0 = 0, y0 = 0; int nx = 0, ny = 0; std::vector<uint32_t> at, ix;
  void add(float ax, float ay, float bx, float by) { s.push_back({ax, ay, bx, by}); }
  void build(float reach) { // 칸마다 reach 안에 드는 선분을 적어 둔다
    at.clear(); ix.clear(); nx = ny = 0; if (s.empty() || !(reach > 0)) return; float x1 = -1e30f, y1 = -1e30f; x0 = y0 = 1e30f; for (auto& q : s) { x0 = std::min(x0, std::min(q.ax, q.bx)); y0 = std::min(y0, std::min(q.ay, q.by)); x1 = std::max(x1, std::max(q.ax, q.bx)); y1 = std::max(y1, std::max(q.ay, q.by)); }
    x0 -= reach; y0 -= reach; x1 += reach; y1 += reach; cell = std::max(reach, std::max(x1 - x0, y1 - y0) / 1024); nx = (int)((x1 - x0) / cell) + 1; ny = (int)((y1 - y0) / cell) + 1; at.assign((size_t)nx * ny + 1, 0);
    auto each = [&](const S& q, auto f) { int i0 = std::max(0, (int)((std::min(q.ax, q.bx) - reach - x0) / cell)), i1 = std::min(nx - 1, (int)((std::max(q.ax, q.bx) + reach - x0) / cell)), j0 = std::max(0, (int)((std::min(q.ay, q.by) - reach - y0) / cell)), j1 = std::min(ny - 1, (int)((std::max(q.ay, q.by) + reach - y0) / cell)); for (int j = j0; j <= j1; j++) for (int i = i0; i <= i1; i++) f((size_t)j * nx + i); };
    for (auto& q : s) each(q, [&](size_t c) { at[c + 1]++; }); for (size_t c = 1; c < at.size(); c++) at[c] += at[c - 1]; ix.resize(at.back()); std::vector<uint32_t> w(at.begin(), at.end() - 1); for (uint32_t k = 0; k < (uint32_t)s.size(); k++) each(s[k], [&](size_t c) { ix[w[c]++] = k; }); }
  // 가장 가까운 경계까지의 거리. reach보다 멀면 reach
  float dist(float x, float y, float reach) const {
    if (!nx) return reach; int i = (int)std::floor((x - x0) / cell), j = (int)std::floor((y - y0) / cell); if (i < 0 || j < 0 || i >= nx || j >= ny) return reach; float d2 = reach * reach; size_t c = (size_t)j * nx + i;
    for (uint32_t k = at[c]; k < at[c + 1]; k++) { const S& q = s[ix[k]]; float dx = q.bx - q.ax, dy = q.by - q.ay, l = dx * dx + dy * dy, t = l > 0 ? std::max(0.f, std::min(1.f, ((x - q.ax) * dx + (y - q.ay) * dy) / l)) : 0; dx = q.ax + dx * t - x; dy = q.ay + dy * t - y; d2 = std::min(d2, dx * dx + dy * dy); }
    return std::sqrt(d2); } };
}
