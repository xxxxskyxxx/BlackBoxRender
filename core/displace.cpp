// 변위: 높이 맵이 있는 물체의 메시를 잘게 나누고 꼭짓점을 실제로 움직인다(렌더 전에 한 번, CPU)
#include "scene.h"
#include <algorithm>
#include <set>
#include <cstring>
#include <memory>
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
// 높이 읽기: 맵의 값을 그대로 쓰거나, 표면을 따라 둘레를 함께 읽어 선의 너비와 경계, 잔무늬를 바꾼다. 맵의 종류를 가리지 않는다
struct Frame { v3 T, B; float ux[4], uy[4]; float g = 0; bool ok = false; };   // 표면 위의 두 방향과 그 방향으로 1만큼 갈 때의 UV 변화. g: UV0이 변하는 빠르기
Frame frameOf(const v3* p, const Cn* c) {
  Frame f{}; v3 a = p[1] - p[0], b = p[2] - p[0], n = cross(a, b); float l = length(a), s = length(n); if (!(l > 0) || !(s > 1e-20f)) return f; v3 t = a / l, q = norm(cross(n, t)); float x = dot(b, t), y = dot(b, q); if (!(fabsf(y) > 0)) return f;
  float ux[4], uy[4]; for (int i = 0; i < 4; i++) { ux[i] = (c[1].u[i] - c[0].u[i]) / l; uy[i] = (c[2].u[i] - c[0].u[i] - ux[i] * x) / y; } float g = sqrtf(ux[0] * ux[0] + uy[0] * uy[0]), h = sqrtf(ux[1] * ux[1] + uy[1] * uy[1]);
  float cs = g > 0 ? ux[0] / g : 1, sn = g > 0 ? uy[0] / g : 0; f.T = t * cs + q * sn; f.B = q * cs - t * sn; for (int i = 0; i < 4; i++) { f.ux[i] = ux[i] * cs + uy[i] * sn; f.uy[i] = uy[i] * cs - ux[i] * sn; } f.g = std::max(g, h); f.ok = std::isfinite(f.g); return f; }   // 한 방향을 U에 맞춰 면마다 같은 자리를 읽는다
// 편 높이에서 큰 모양(base)과 잔무늬를 나누고, 큰 모양의 경계를 세운 뒤 잔무늬를 배수만큼 더한다. lo, hi: 둘레에서 가장 낮은 곳과 높은 곳
const float kEdge = .004f;   // 이 분산(높이 0~1)보다 크게 변하는 곳은 잔무늬가 아니라 선이나 경계로 본다
inline float ramp(float x) { x = std::max(0.f, std::min(1.f, x)); return x * x * (3 - 2 * x); }
inline float strong(float g) { return ramp((g - .1f) / .2f); }   // 높이가 이만큼 달라야 선으로 본다(잔무늬는 0)
inline float lineTo(float h, float to) { return h + (to - h) * strong(fabsf(to - h)); }
inline float shaped(float h, float base, float lo, float hi, float sharp, float fine, float w) {
  float o = base, g = hi - lo; if (sharp > 0 && g > 1e-5f && w > 0) { float s = std::min(1.f, sharp), z = std::max(0.f, std::min(1.f, .5f + ((base - lo) / g - .5f) / (1 - s * .97f))); o = base + (lo + g * z - base) * w; }
  return o + fine * h; }   // h: 잔무늬
struct Shape {
  const KScene& S; const SgMaterial& m; int id; float k, tx; bool lev, line, around;   // k: 1mm의 길이, tx: 그림 한 점의 UV 크기
  Shape(const KScene& s, const SgMaterial& q, int root, bool pre, float k1, float t) : S(s), m(q), id(root), k(k1), tx(t) { lev = !pre && levels(m); line = !pre && m.dispLine != 0; around = !pre && soft(m); }
  static bool levels(const SgMaterial& m) { return (m.dispLow != 0 || m.dispHigh != 1) && fabsf(m.dispHigh - m.dispLow) > 1e-5f; }
  static bool soft(const SgMaterial& m) { return m.dispShape > 0 && (m.dispSharp > 0 || m.dispFine != 1); }
  static float level(const SgMaterial& m, float h) { return std::max(0.f, std::min(1.f, (h - m.dispLow) / (m.dispHigh - m.dispLow))); }
  bool any() const { return line || around; }
  float raw(const TexCtx& x) const { float h = lum(texEval(S, id, x)); return lev ? level(m, h) : h; }
  const float* xf = nullptr; v3 dir(v3 d) const { return xf ? V(xf[0] * d.x + xf[1] * d.y + xf[2] * d.z, xf[4] * d.x + xf[5] * d.y + xf[6] * d.z, xf[8] * d.x + xf[9] * d.y + xf[10] * d.z) : d; }
  TexCtx at(const TexCtx& x, const Frame& f, float a, float b) const { TexCtx q = x; q.uv0.x += f.ux[0] * a + f.uy[0] * b; q.uv0.y += f.ux[1] * a + f.uy[1] * b; q.uv1.x += f.ux[2] * a + f.uy[2] * b; q.uv1.y += f.ux[3] * a + f.uy[3] * b; v3 d = f.T * a + f.B * b; q.P = x.P + d; q.Pw = x.Pw + dir(d); return q; }
  int rings(float r, const Frame& f, int most) const { float w = tx > 0 && f.g > 0 ? tx / f.g : 0; return w > 0 ? std::max(1, std::min(most, (int)ceilf(r / w))) : most; }
  template <class T> void disc(float r, int n, T fn) const { for (int i = 1; i <= n; i++) { float q = r * i / n; int c = 8 * i; for (int j = 0; j < c; j++) { float a = 2 * SG_PI * j / c; fn(q * cosf(a), q * sinf(a), (float)i / n); } } }
  float lined(const TexCtx& x, const Frame& f, int most) const { float h = raw(x); const float h0 = h; if (!line || !f.ok) return h; bool lo = m.dispLine > 0; float r = fabsf(m.dispLine) * .5f * k; disc(r, rings(r, f, most), [&](float a, float b, float) { float q = raw(at(x, f, a, b)); h = lo ? std::min(h, q) : std::max(h, q); }); return lineTo(h0, h); }
  // 미리 펼 수 없는 맵(노이즈처럼 자리마다 값이 다른 것)은 둘레를 직접 읽는다
  float get(const TexCtx& x, const Frame& f, bool quick = false) const {
    float h = lined(x, f, quick ? 1 : around ? 2 : 8); if (!around || !f.ok) return h; float lo = h, hi = h, sum = h, sq = h * h, ws = 1, r = m.dispShape * k;
    disc(r, rings(r, f, quick ? 2 : line ? 3 : 6), [&](float a, float b, float d) { float q = lined(at(x, f, a, b), f, quick ? 1 : 2), w = expf(-2 * d * d); lo = std::min(lo, q); hi = std::max(hi, q); sum += q * w; sq += q * q * w; ws += w; });
    float mean = sum / ws, var = std::max(0.f, sq / ws - mean * mean); float b = mean + var / (var + kEdge) * (h - mean); return shaped(h - b, b, lo, hi, m.dispSharp, m.dispFine, strong(hi - lo)); }
};
// 그림으로 된 높이 맵: 한 장을 통째로 펴서 선과 무늬를 바꾼다. 둘레를 빠짐없이 보므로 가는 선도 깨지지 않는다
struct Sheet {
  int w = 0, h = 0, eu = 0, ev = 0; std::vector<float> p;   // eu, ev: 가장자리 너머(0 이어짐, 1 멈춤, 2 뒤집힘)
  static int wrap(int i, int n, int e) { if (e == 1) return i < 0 ? 0 : i >= n ? n - 1 : i; if (e == 2) { int m = i % (2 * n); if (m < 0) m += 2 * n; return m < n ? m : 2 * n - 1 - m; } int m = i % n; return m < 0 ? m + n : m; }
  template <class F> static void rows(int n, F f) { parallelFor(n, std::max(1, n / 256), f); }
  template <class F> void pair(std::vector<float>& a, std::vector<float>& b, int dx, int dy, F f) const { std::vector<int> ix(w); for (int x = 0; x < w; x++) ix[x] = wrap(x + dx, w, eu); b.resize(a.size()); rows(h, [&](int y) { const float *s = &a[(size_t)y * w], *t = &a[(size_t)wrap(y + dy, h, ev) * w]; float* d = &b[(size_t)y * w]; for (int x = 0; x < w; x++) d[x] = f(s[x], t[ix[x]]); }); a.swap(b); }
  // 반지름 r(점) 안의 최솟값(sg = 1) 또는 최댓값(sg = -1)
  std::vector<float> reach(const std::vector<float>& src, float r, float sg) const {
    r = std::min(r, .45f * std::min(w, h)); std::vector<float> a, b; if (r <= 6) { struct O { int x, y; float c; }; std::vector<O> o; int n = (int)ceilf(r + .5f); for (int y = -n; y <= n; y++) for (int x = -n; x <= n; x++) { float c = std::min(1.f, r - sqrtf((float)(x * x + y * y)) + .5f); if ((x || y) && c > 0) o.push_back({x, y, c}); }
      a.resize(src.size()); std::vector<int> ix(w + 2 * n); for (int x = 0; x < w + 2 * n; x++) ix[x] = wrap(x - n, w, eu);
      rows(h, [&](int y) { const float* s = &src[(size_t)y * w]; std::vector<const float*> ln(2 * n + 1); for (int k = 0; k <= 2 * n; k++) ln[k] = &src[(size_t)wrap(y + k - n, h, ev) * w]; for (int x = 0; x < w; x++) { float c = s[x] * sg, m = c; for (auto& q : o) m = std::min(m, c + (ln[q.y + n][ix[x + n + q.x]] * sg - c) * q.c); a[(size_t)y * w + x] = m * sg; } }); return a; }
    a = src; const float side = 2 * r * tanf(SG_PI / 16); int ox = 0, oy = 0;   // 정십육각형 = 여덟 방향 선분을 차례로 훑은 것
    for (int d = 0; d < 8; d++) { float t = SG_PI * d / 8, cx = cosf(t), cy = sinf(t), q = std::max(fabsf(cx), fabsf(cy)); int L = std::max(1, (int)lroundf(side * q)), c = 0; cx /= q; cy /= q; while (c < L) { int st = std::min(c + 1, L - c), dx = (int)lroundf(cx * st), dy = (int)lroundf(cy * st); if (sg > 0) pair(a, b, dx, dy, [](float x, float y) { return y < x ? y : x; }); else pair(a, b, dx, dy, [](float x, float y) { return y > x ? y : x; }); ox += dx; oy += dy; c += st; } }
    pair(a, b, -(ox / 2), -(oy / 2), [](float, float y) { return y; }); return a; }
  // 흐리게: 상자 평균을 세 번(가우스와 거의 같다)
  std::vector<float> blur(const std::vector<float>& src, float sigma) const {
    float bw = sqrtf(4 * sigma * sigma + 1); auto side = [&](const std::vector<float>& s, int n, int m, int e) { std::vector<float> d(s.size()); float W = std::min(bw, (float)n); int r = (int)((W - 1) * .5f); float al = (W - (2 * r + 1)) * .5f; const int pad = 3 * (r + 1);
      rows((m + 15) / 16, [&](int g) { std::vector<float> a(n + 2 * pad), b(a.size()); for (int y = g * 16; y < std::min(m, g * 16 + 16); y++) { const float* q = &s[(size_t)y * n]; for (int x = 0; x < n + 2 * pad; x++) a[x] = q[wrap(x - pad, n, e)];
        for (int k = 1; k <= 3; k++) { int x0 = k * (r + 1), x1 = n + 2 * pad - x0; double z = 0; for (int x = x0 - r; x <= x0 + r; x++) z += a[x]; for (int x = x0; x < x1; x++) { b[x] = (float)((z + al * (a[x - r - 1] + a[x + r + 1])) / W); z += a[x + r + 1] - a[x - r]; } a.swap(b); }
        for (int x = 0; x < n; x++) d[(size_t)x * m + y] = a[x + pad]; } }); return d; };
    return side(side(src, w, h, eu), h, w, ev); }
  void shape(const SgMaterial& m, float ra, float rl) {
    const int n = (int)p.size(); auto each = [&](auto f) { parallelFor(n, 65536, f); }; typedef std::vector<float> Fv; const float rs = std::max(ra, 2 * rl); Fv d(n), e(n), lo0, hi0, w0;   // p: 큰 모양, d: 잔무늬, e: 선의 비탈(잔무늬 배수를 주지 않는다)
    { // 선이 가까운 곳은 높은 쪽과 낮은 쪽을 따로 평균 내어 선은 큰 모양에, 잔무늬는 양쪽 모두 d에 남긴다
      Fv lo = reach(p, rs, 1), hi = reach(p, rs, -1), w(n), c(n), a(n), b(n); each([&](int i) { float g = hi[i] - lo[i]; w[i] = strong(g); c[i] = g > 1e-5f ? ramp(((p[i] - lo[i]) / g - .25f) * 2) : 1; a[i] = p[i] * c[i]; b[i] = p[i] * (1 - c[i]); });
      w = blur(reach(w, rs * .15f, 1), rs * .08f); const float sg = rs * .22f; if (rl > 0) { lo0 = lo; hi0 = hi; w0 = w; } Fv M = blur(p, sg), C = blur(c, sg); a = blur(a, sg); b = blur(b, sg);
      each([&](int i) { float H = C[i] > 1e-3f ? a[i] / C[i] : p[i], L = C[i] < .999f ? b[i] / (1 - C[i]) : p[i], z = M[i] + (L + (H - L) * c[i] - M[i]) * w[i]; d[i] = p[i] - z; e[i] = 4 * c[i] * (1 - c[i]) * w[i]; p[i] = z; }); }
    if (rl > 0) { Fv q = reach(p, rl, m.dispLine > 0 ? 1.f : -1.f); each([&](int i) { float k = strong(fabsf(q[i] - p[i])); p[i] += (q[i] - p[i]) * k; if (m.dispLine > 0 && hi0[i] - lo0[i] > 1e-5f) k = std::max(k, w0[i] * (1 - ramp(((q[i] - lo0[i]) / (hi0[i] - lo0[i]) - .25f) * 2))); /* 넓힌 선의 바닥에는 원래 선의 자취를 남기지 않는다 */ d[i] *= (1 - k) * (1 - e[i]); }); } const float fine = ra > 0 ? m.dispFine : 1;
    auto add = [&](int i) { return d[i] * (1 + (fine - 1) * (1 - e[i])); }; if (!(m.dispSharp > 0) || !(ra > 0)) { each([&](int i) { p[i] += add(i); }); return; }
    Fv lo = reach(p, ra, 1), hi = reach(p, ra, -1), w(n); each([&](int i) { w[i] = strong(hi[i] - lo[i]); }); w = blur(reach(w, ra * .5f, 1), ra * .2f); each([&](int i) { p[i] = shaped(0, p[i], lo[i], hi[i], m.dispSharp, 0, w[i]) + add(i) * (1 - e[i] * std::min(1.f, m.dispSharp)); }); }   // 세우는 힘은 선에서 멀어질수록 서서히 준다
};
struct UvStat { float lo[4], hi[4]; double s[2][3], area; };   // 면의 UV 범위와, 표면에서 1만큼 갈 때 UV가 변하는 양의 제곱 평균(uu, uv, vv)
// 높이 맵의 마디를 훑어 펼 수 있는 부분을 새 그림으로 바꾼다. 못 바꾸면 -1
struct Baker {
  std::vector<SgTexNode>& t; std::vector<KImage>& im; std::vector<std::unique_ptr<Sheet>>& keep; int feat; const SgMaterial& m; const UvStat& u; float k;
  struct Scan { bool ok = true, same = true; int first = -1, flags = 0; std::vector<int> img; };
  void scan(int i, Scan& s, int d) const { if (i < 0 || !s.ok) return; if (d > 7) { s.ok = false; return; } const SgTexNode& q = t[i];
    if (q.type == SGT_IMAGE) { if (q.image < 0 || (d > 0 && (q.texM >= 0 || (q.flags & SGTF_TRIPLANAR)))) { s.ok = false; return; } const int f = q.flags & (SGTF_CLAMP_U | SGTF_CLAMP_V | SGTF_MIRROR_U | SGTF_MIRROR_V | SGTF_UV1); if (s.first < 0) { s.first = i; s.flags = f; } else { if ((f ^ s.flags) & SGTF_UV1) s.ok = false; if (f != s.flags || memcmp(q.m, t[s.first].m, sizeof q.m)) s.same = false; } s.img.push_back(i); return; }
    if (q.type == SGT_LAYERS) { for (int k = 0; k < q.image; k++) { scan(t[q.texA + k].texM, s, d + 1); scan(t[q.texA + k].texA, s, d + 1); } return; } if (q.type == SGT_CONST) return; if (q.type == SGT_CC) { scan(q.texA, s, d + 1); return; } if (q.type == SGT_MIX || q.type == SGT_FALLOFF || q.type == SGT_AO) { if (q.type == SGT_MIX) scan(q.texM, s, d + 1); scan(q.texA, s, d + 1); scan(q.texB, s, d + 1); return; } s.ok = false; }
  float slope(int ch, float a, float b) const { const double* s = u.s[ch]; return u.area > 0 ? (float)sqrt(std::max(0., (a * a * s[0] + 2 * a * b * s[1] + b * b * s[2]) / u.area)) : 0; }
  int run(int id, int d = 0) {
    if (id < 0) return -1; const SgTexNode q = t[id]; if (q.type == SGT_MULTI && d < 3 && q.image > 0 && q.image < 64) { int n = (int)t.size(); for (int i = 0; i < q.image; i++) { SgTexNode c = t[q.texA + i]; t.push_back(c); } for (int i = 0; i < q.image; i++) { int c = t[n + i].texA; if (c < 0) return -1; int r = run(c, d + 1); if (r < 0) return -1; t[n + i].texA = r; } SgTexNode z = q; z.texA = n; t.push_back(z); return (int)t.size() - 1; }
    Scan s; scan(id, s, 0); if (!s.ok || s.first < 0) return -1; const SgTexNode f = t[s.first]; const int ch = s.flags & SGTF_UV1 ? 1 : 0; const bool tri = q.type == SGT_IMAGE && (q.flags & SGTF_TRIPLANAR); float ga, gb, nw = 1, nh = 1, r0[2] = {0, 0}, r1[2] = {1, 1};
    if (s.same) { float e = 1 / std::max(f.scale, 1e-6f); ga = tri ? e * sqrtf(f.m[0] * f.m[0] + f.m[1] * f.m[1]) : slope(ch, f.m[0], f.m[1]); gb = tri ? e * sqrtf(f.m[3] * f.m[3] + f.m[4] * f.m[4]) : slope(ch, f.m[3], f.m[4]); for (int i : s.img) { nw = std::max(nw, (float)im[t[i].image].w); nh = std::max(nh, (float)im[t[i].image].h); } }
    else { for (int c = 0; c < 2; c++) { r0[c] = u.lo[2 * ch + c]; r1[c] = u.hi[2 * ch + c]; if (!(r1[c] - r0[c] > 1e-6f)) return -1; } ga = slope(ch, r1[0] - r0[0] > 0 ? 1 / (r1[0] - r0[0]) : 0, 0); gb = slope(ch, 0, 1 / (r1[1] - r0[1])); for (int i : s.img) { auto& z = t[i]; auto& I = im[z.image]; nw = std::max(nw, (r1[0] - r0[0]) * std::max(fabsf(z.m[0]) * I.w, fabsf(z.m[3]) * I.h)); nh = std::max(nh, (r1[1] - r0[1]) * std::max(fabsf(z.m[1]) * I.w, fabsf(z.m[4]) * I.h)); } }
    if (!(ga > 0) || !(gb > 0) || !std::isfinite(ga) || !std::isfinite(gb)) return -1; const float la = 1 / ga, lb = 1 / gb, native = std::min(la / nw, lb / nh), rl = fabsf(m.dispLine) * .5f * k, ra = m.dispShape * k; float px = native; if (rl > 0) px = std::min(px, rl / 2); if (Shape::soft(m)) px = std::min(px, ra / 2);
    px = std::max({px, sqrtf(la * lb / 16.8e6f), la / 16384, lb / 16384}); if (!s.same && px > native * 2.5f) return -1; auto sh = std::make_unique<Sheet>(); sh->w = std::max(8, (int)lroundf(la / px)); sh->h = std::max(8, (int)lroundf(lb / px)); if (s.same) { sh->eu = s.flags & SGTF_MIRROR_U ? 2 : s.flags & SGTF_CLAMP_U ? 1 : 0; sh->ev = s.flags & SGTF_MIRROR_V ? 2 : s.flags & SGTF_CLAMP_V ? 1 : 0; } else sh->eu = sh->ev = 1;
    std::vector<SgTexNode> c = t; if (s.same) for (int i : s.img) { auto& z = c[i]; z.flags &= ~(SGTF_CLAMP_U | SGTF_CLAMP_V | SGTF_MIRROR_U | SGTF_MIRROR_V | SGTF_TRIPLANAR); z.texM = -1; const float e[6] = {1, 0, 0, 0, 1, 0}; memcpy(z.m, e, sizeof e); }
    KScene S{}; S.texs = c.data(); S.imgs = im.data(); S.feat = feat; S.unitMeters = 1; const bool lv = Shape::levels(m); const int W = sh->w, H = sh->h; sh->p.resize((size_t)W * H);
    Sheet::rows(H, [&](int y) { TexCtx x{}; x.cosV = 1; x.N = V(0, 0, 1); for (int i = 0; i < W; i++) { x.uv0.x = x.uv1.x = s.same ? (i + .5f) / W : r0[0] + (r1[0] - r0[0]) * i / (W - 1); x.uv0.y = x.uv1.y = s.same ? 1 - (y + .5f) / H : r0[1] + (r1[1] - r0[1]) * (1 - (float)y / (H - 1)); float h = lum(texEval(S, id, x)); if (!std::isfinite(h)) h = m.dispMid; sh->p[(size_t)y * W + i] = lv ? Shape::level(m, h) : h; } });
    const float mm2 = .5f * (la / W + lb / H); sh->shape(m, ra / mm2, rl / mm2);
    SgTexNode z = f; z.type = SGT_IMAGE; z.image = (int)im.size(); z.channel = -1; z.flags = f.flags & ~(SGTF_INVERT | SGTF_NORMAL | SGTF_NFLIP); for (int i = 0; i < 3; i++) { z.mul[i] = 1; z.add[i] = 0; } if (!s.same) { z.flags = s.flags & SGTF_UV1; z.texM = -1; const float ku = (W - 1.f) / W / (r1[0] - r0[0]), kv = (H - 1.f) / H / (r1[1] - r0[1]), e[6] = {ku, 0, .5f / W - r0[0] * ku, 0, kv, .5f / H - r0[1] * kv}; memcpy(z.m, e, sizeof e); }
    im.push_back({0, sh->p.data(), W, H, (int)SGI_R32F, 0}); keep.push_back(std::move(sh)); t.push_back(z); return (int)t.size() - 1; }
};
Cn mid(const Cn& a, const Cn& b, uint32_t v) { Cn r; r.v = v; for (int i = 0; i < 4; i++) r.u[i] = (a.u[i] + b.u[i]) * .5f; v3 n = a.n + b.n; r.n = dot(n, n) > 1e-12f ? norm(n) : a.n; return r; }
}
void HScene::displace(int from, float lift, std::unordered_map<uint64_t, std::shared_ptr<HMesh>>* dk) {
  bool any = false; for (auto& m : mats) any |= m.dispTex >= 0 && m.dispAmt != 0; if (!any && !dk) { if (cache_) cache_->disp.clear(); return; }
  std::vector<KImage> im; for (auto& i : images) im.push_back({0, i->px.data(), (int)i->h.w, (int)i->h.h, (int)i->h.fmt, 0}); KScene S{}; S.texs = texs.data(); S.imgs = im.data(); S.feat = FT_UVR | FT_TREE; S.unitMeters = set.unitMeters;
  // 재질마다 변위가 같은지 알아보는 값과 그림 한 점의 크기
  std::vector<uint64_t> sig(mats.size(), 0); std::vector<float> texel(mats.size(), 0); bool jit = false; float mm = .001f / std::max(set.unitMeters, 1e-6f);
  for (size_t i = 0; i < mats.size(); i++) { auto& m = mats[i]; if (m.dispTex < 0 || m.dispAmt == 0) { if (dk) sig[i] = 0; continue; } float a[10] = {m.dispAmt * mm, m.dispMid, m.dispSize * mm, m.dispShape * mm, m.dispFine, m.dispLine * mm, m.dispSharp, m.dispLow, m.dispHigh, 0}; uint64_t h = hashBytes(a, 40, 77); float tw = 1e9f; bool img = false;
    std::function<void(int, int)> w = [&](int t, int d) { if (t < 0 || d > 12) { h = mixH(h, 3); return; } SgTexNode q = texs[t]; if (q.type == SGT_IMAGE && q.image >= 0) { auto& I = images[q.image]->h; h = mixH(h, I.hash ? I.hash : (uint64_t)q.image + 1); if (!(q.flags & SGTF_TRIPLANAR)) { float s = std::max(fabsf(q.m[0]) + fabsf(q.m[1]), fabsf(q.m[3]) + fabsf(q.m[4])); tw = std::min(tw, 1 / (std::max(s, 1e-6f) * std::max(I.w, I.h))); img = true; } else tw = 0; } else if (q.type != SGT_CONST) tw = q.type == SGT_NOISE ? 0 : tw; if (q.type == SGT_UVRAND) jit = true;
      int A = q.texA, B = q.texB, M = q.texM, n = q.image; q.texA = q.texB = q.texM = 0; if (q.type == SGT_IMAGE) q.image = 0; h = hashBytes(&q, sizeof q, h); if (q.type == SGT_MULTI || q.type == SGT_LAYERS) { if (q.type == SGT_MULTI) jit = true; for (int k = 0; k < n; k++) w(A + k, d + 1); return; } w(A, d + 1); w(B, d + 1); w(M, d + 1); };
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
    const float k1 = mm / jobs[j].s; float L = (float)sqrt(4.2 * area / most), L2 = L * L; EdgeMap E; static const int nx[3] = {1, 2, 0};
    // 디테일 크기를 정한 재질: 그 크기의 네 배까지는 고르게, 그 아래는 높이가 꺾이는 변만 나눈다. 같은 수의 삼각형으로 선과 모서리가 훨씬 또렷하다
    bool fineOn = false; for (int q = 0; q < I.matCount; q++) { int z = matTable[I.matOffset + q]; if (z >= 0 && z < (int)mats.size() && sig[z] && mats[z].dispTex >= 0 && mats[z].dispSize > 0) fineOn = true; }
    const size_t lim = fineOn ? std::max<size_t>(most, std::min<size_t>(6000000, 16000000 / std::max<size_t>(1, jobs.size()))) : most; const float lowS = (float)sqrt(4.2 * area / (lim / 3.)) * .25f; bool cut = false; std::vector<float> dev;
    auto ctx = [&](const Tr& t, const Cn& c, v3 p) { TexCtx x{}; x.uv0.x = c.u[0]; x.uv0.y = c.u[1]; x.uv1.x = c.u[2]; x.uv1.y = c.u[3]; x.P = p; x.N = c.n; x.Pw = xfP(I.xform, p); x.cosV = 1; x.rObj = I.rnd; x.elem = t.elem; x.poly = t.poly; x.mid = t.mat; return x; };
    // 선과 무늬를 바꾸는 재질은 높이 맵을 먼저 편다
    std::vector<SgTexNode> bt; std::vector<KImage> bi; std::vector<std::unique_ptr<Sheet>> sheets; std::vector<int> root(mats.size()); std::vector<uint8_t> pre(mats.size(), 0); for (size_t q = 0; q < mats.size(); q++) root[q] = mats[q].dispTex; KScene SB = S; std::vector<int> want; for (int q = 0; q < I.matCount; q++) { int z = matTable[I.matOffset + q]; if (z >= 0 && z < (int)mats.size() && sig[z] && mats[z].dispTex >= 0 && (mats[z].dispLine != 0 || Shape::soft(mats[z])) && std::find(want.begin(), want.end(), z) == want.end()) want.push_back(z); }
    if (!want.empty()) { bt = texs; bi = im; for (int z : want) { UvStat u{}; for (int c = 0; c < 4; c++) { u.lo[c] = 1e30f; u.hi[c] = -1e30f; } for (auto& t : T) { if (matOf(t.mat) != z) continue; for (auto& c : t.c) for (int q = 0; q < 4; q++) { u.lo[q] = std::min(u.lo[q], c.u[q]); u.hi[q] = std::max(u.hi[q], c.u[q]); } v3 p[3] = {P[t.c[0].v], P[t.c[1].v], P[t.c[2].v]}; Frame f = frameOf(p, t.c); if (!f.ok) continue; double A = .5 * length(cross(p[1] - p[0], p[2] - p[0])); u.area += A; for (int c = 0; c < 2; c++) { const float *x = f.ux + 2 * c, *y = f.uy + 2 * c; u.s[c][0] += A * (x[0] * x[0] + y[0] * y[0]); u.s[c][1] += A * (x[0] * x[1] + y[0] * y[1]); u.s[c][2] += A * (x[1] * x[1] + y[1] * y[1]); } }
        const size_t n0 = bt.size(), n1 = bi.size(); int r = Baker{bt, bi, sheets, S.feat, mats[z], u, k1}.run(mats[z].dispTex); if (r >= 0) { root[z] = r; pre[z] = 1; } else { bt.resize(n0); bi.resize(n1); } } SB.texs = bt.data(); SB.imgs = bi.data(); }
    auto shapeOf = [&](int mi, float tx) { Shape s(SB, mats[mi], root[mi], pre[mi] != 0, k1, tx); s.xf = I.xform; return s; }; auto frame = [&](const Tr& t) { v3 p[3] = {P[t.c[0].v], P[t.c[1].v], P[t.c[2].v]}; return frameOf(p, t.c); };
    for (int pass = 0; pass < 24 && area > 0 && T.size() < lim; pass++) { // 긴 변을 반으로. 변만 보고 정하므로 이웃한 면과 틈이 생기지 않는다
      float tol = 1; if (fineOn) { /* 변마다 높이가 곧은 선에서 벗어난 정도를 잰다(허용 값의 몇 배인지). 음수 = 나누지 않음, 1e9 = 반드시 나눔 */
        dev.assign(T.size() * 3, -1.f); parallelFor((int)T.size(), 512, [&](int f) { const Tr& t = T[f]; if (!t.on) return; const int mi = matOf(t.mat); const SgMaterial& m = mats[mi]; if (!(m.dispSize > 0) || m.dispTex < 0) return;
          const float s0 = std::max(m.dispSize * k1, lowS), tx = texel[mi]; Shape sh = shapeOf(mi, tx); Frame fr; bool have = false; float hv[3]; for (int k = 0; k < 3; k++) { const Cn &a = t.c[k], &b = t.c[nx[k]]; float l = length(P[b.v] - P[a.v]); if (l <= s0 * 1.01f) continue; if (l > s0 * 4) { dev[3 * (size_t)f + k] = 1e9f; continue; }
            if (tx > 0 && std::max({fabsf(a.u[0] - b.u[0]), fabsf(a.u[1] - b.u[1]), fabsf(a.u[2] - b.u[2]), fabsf(a.u[3] - b.u[3])}) < tx * .75f) continue; if (!have) { have = true; if (sh.any()) fr = frame(t); for (int q = 0; q < 3; q++) hv[q] = sh.get(ctx(t, t.c[q], P[t.c[q].v]), fr, true); }
            int n = sh.any() ? std::max(2, std::min(5, (int)ceilf(l / s0) + 1)) : 8; float d = 0; for (int q = 1; q < n; q++) { float w = (float)q / n; Cn c; for (int z = 0; z < 4; z++) c.u[z] = a.u[z] + (b.u[z] - a.u[z]) * w; c.n = norm(a.n * (1 - w) + b.n * w); c.v = 0; d = std::max(d, fabsf(sh.get(ctx(t, c, P[a.v] + (P[b.v] - P[a.v]) * w), fr, true) - (hv[k] + (hv[nx[k]] - hv[k]) * w))); }
            dev[3 * (size_t)f + k] = std::isfinite(d) ? d * fabsf(m.dispAmt) * k1 / (s0 * .04f) : -1.f; } });
        for (int q = 0;; q++) { size_t n = 0; for (float v : dev) n += v > tol; if (T.size() + n <= lim) break; cut = true; if (q > 11) break; tol *= 1.8f; }   // 다 나눌 수 없으면 크게 꺾이는 자리부터
        for (size_t f = 0; f < T.size(); f++) { float* d = &dev[3 * f]; if (d[0] <= tol && d[1] <= tol && d[2] <= tol) continue; const Tr& t = T[f]; float l[3], ml = 0; for (int k = 0; k < 3; k++) { v3 e = P[t.c[nx[k]].v] - P[t.c[k].v]; l[k] = dot(e, e); if (d[k] > tol) ml = std::max(ml, l[k]); } for (int k = 0; k < 3; k++) if (d[k] >= 0 && l[k] > ml * .45f) d[k] = 1e9f; } }   // 꺾이는 자리는 선을 따라가는 변도 함께 나눈다. 안 그러면 선의 벽이 톱니처럼 된다
      E.init(T.size() / 2); for (size_t f = 0; f < T.size(); f++) { auto& t = T[f]; if (!t.on) continue; const int mi = matOf(t.mat); float tx = texel[mi]; const bool fine = fineOn && mats[mi].dispTex >= 0 && mats[mi].dispSize > 0; for (int k = 0; k < 3; k++) { const Cn &a = t.c[k], &b = t.c[nx[k]]; v3 d = P[b.v] - P[a.v]; if (fine) { if (!(dev[3 * f + k] > tol)) continue; } else if (dot(d, d) <= L2) continue; if (!fine && tx > 0 && std::max({fabsf(a.u[0] - b.u[0]), fabsf(a.u[1] - b.u[1]), fabsf(a.u[2] - b.u[2]), fabsf(a.u[3] - b.u[3])}) < tx * 1.5f) continue;
        uint64_t q = EdgeMap::key(a.v, b.v); size_t i = E.at(q); if (E.k[i] == ~0ull) { E.k[i] = q; E.v[i] = (uint32_t)P.size(); P.push_back((P[a.v] + P[b.v]) * .5f); if (++E.n * 2 > E.k.size()) E.grow(); } } }
      if (!E.n) break; U.clear(); U.reserve(T.size() * 2);
      for (auto& t : T) { uint32_t mv[3]; int c = 0; for (int k = 0; k < 3; k++) { size_t i = E.at(EdgeMap::key(t.c[k].v, t.c[nx[k]].v)); mv[k] = E.k[i] == ~0ull ? ~0u : E.v[i]; c += mv[k] != ~0u; } if (!c) { U.push_back(t); continue; }
        auto add = [&](const Cn& a, const Cn& b, const Cn& d) { Tr q; q.c[0] = a; q.c[1] = b; q.c[2] = d; q.elem = t.elem; q.poly = t.poly; q.mat = t.mat; q.on = t.on; U.push_back(q); };
        int r = c == 1 ? (mv[0] != ~0u ? 0 : mv[1] != ~0u ? 1 : 2) : c == 2 ? (mv[2] == ~0u ? 0 : mv[0] == ~0u ? 1 : 2) : 0; const Cn &A = t.c[r], &B = t.c[nx[r]], &C = t.c[nx[nx[r]]]; Cn ab = mid(A, B, mv[r]); if (c == 1) { add(A, ab, C); add(ab, B, C); continue; }
        Cn bc = mid(B, C, mv[nx[r]]); if (c == 2) { add(ab, B, bc); v3 e = P[bc.v] - P[A.v], g = P[C.v] - P[ab.v]; if (dot(e, e) < dot(g, g)) { add(A, ab, bc); add(A, bc, C); } else { add(A, ab, C); add(ab, bc, C); } continue; }
        Cn ca = mid(C, A, mv[nx[nx[r]]]); add(A, ab, ca); add(ab, B, bc); add(ca, bc, C); add(ab, bc, ca); }
      T.swap(U); }
    // 높이 읽기
    size_t nt = T.size(), nv = P.size(); std::vector<float> H(nt * 3, 0.f); bool two = M.uv1 != nullptr;
    std::vector<uint32_t> own(nv, ~0u), src(nt * 3); for (size_t f = 0; f < nt; f++) for (int k = 0; k < 3; k++) { const size_t i = 3 * f + k; uint32_t& o = own[T[f].c[k].v]; src[i] = (uint32_t)i; if (o == ~0u) { o = (uint32_t)i; continue; } const Tr &a = T[f], &b = T[o / 3]; if (a.on && b.on && a.mat == b.mat && a.elem == b.elem && (!byPoly || a.poly == b.poly) && !memcmp(&a.c[k].u, &b.c[o % 3].u, 16) && !memcmp(&a.c[k].n, &b.c[o % 3].n, sizeof(v3))) src[i] = o; }   // 같은 점은 한 번만 읽는다
    parallelFor((int)nt, 2048, [&](int f) { Tr& t = T[f]; if (!t.on) return; const int mi = matOf(t.mat); const SgMaterial& m = mats[mi]; if (m.dispTex < 0) return; Shape sh = shapeOf(mi, texel[mi]); Frame fr; bool have = !sh.any(); for (int k = 0; k < 3; k++) { if (src[3 * (size_t)f + k] != 3 * (uint32_t)f + k) continue; if (!have) { have = true; fr = frame(t); } const Cn& c = t.c[k]; TexCtx x = ctx(t, c, P[c.v]); float h = sh.get(x, fr); if (dk) { float o = std::max(0.f, std::min(1.f, par1(S, m.opacity, x))); H[3 * (size_t)f + k] = std::isfinite(h) && std::isfinite(o) ? (m.dispAmt > 0 ? std::max(0.f, h) : std::min(0.f, h - 1)) * m.dispAmt * k1 * o : 0; } else H[3 * (size_t)f + k] = std::isfinite(h) ? (h - m.dispMid) * m.dispAmt * k1 : 0; } });
    for (size_t i = 0; i < H.size(); i++) if (src[i] != i) H[i] = H[src[i]];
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
    keep[key] = N; made[j] = (int)meshes.size(); meshes.push_back(N); tris += nt; fresh++; if (cut) sgLog("Displacement: Detail Size is too small for the size of the object. Only the strongest shapes use it"); }
  for (auto& q : to) insts[q.first].mesh = made[q.second]; if (dk) { dk->insert(keep.begin(), keep.end()); return; } if (cache_) cache_->disp.swap(keep); if (fresh) sgLog("Displacement: %d mesh(es), %.2f million triangles", (int)jobs.size(), tris / 1e6);
}
