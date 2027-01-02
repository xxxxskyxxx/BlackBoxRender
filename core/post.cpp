// 톤매핑과 이미지 보정. 모두 CPU에서 병렬로 계산해 렌더가 끝난 뒤에도 바로 바꿀 수 있다
#include "engine.h"
#include <mutex>
#include <windows.h>
#include <fstream>
std::wstring u2w(const std::string& s) { if (s.empty()) return L""; int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0); std::wstring w(n, 0); MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n); return w; }
std::string w2u(const std::wstring& w) { if (w.empty()) return ""; int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr); std::string s(n, 0); WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, nullptr, nullptr); return s; }

// .cube(3D, 1D, 범위 지정)와 .3dl 을 읽는다
bool Lut3::load(const std::string& p) {
  if (p == path && n) return true;
  n = 0; d.clear(); d1.clear(); for (int i = 0; i < 3; i++) { lo[i] = 0; hi[i] = 1; } path = p; if (p.empty()) return false;
  std::ifstream f(u2w(p).c_str()); if (!f) return false; std::string l; std::string ext = p.size() > 4 ? p.substr(p.size() - 4) : ""; for (auto& c : ext) c = (char)tolower((unsigned char)c);
  if (ext == ".3dl") { // 파랑이 가장 빨리 바뀌는 순서의 정수 표
    std::vector<float> v; float mx = 0; while (std::getline(f, l)) { std::vector<float> q; const char* s = l.c_str(); for (;;) { char* e; float x = strtof(s, &e); if (e == s) break; q.push_back(x); s = e; } if (q.size() == 3) for (float x : q) { v.push_back(x); mx = std::max(mx, x); } }
    int m = (int)(cbrt(v.size() / 3.) + .5); if (m < 2 || m > 256 || (size_t)m * m * m * 3 != v.size()) return false; float sc = mx <= 1 ? 1 : mx <= 1023 ? 1023.f : mx <= 4095 ? 4095.f : 65535.f; d.resize(v.size());
    for (int r = 0; r < m; r++) for (int g = 0; g < m; g++) for (int b = 0; b < m; b++) for (int c = 0; c < 3; c++) d[(size_t)((b * m + g) * m + r) * 3 + c] = v[(size_t)((r * m + g) * m + b) * 3 + c] / sc;
    n = m; return true;
  }
  int n3 = 0, n1 = 0; std::vector<float> v;
  while (std::getline(f, l)) {
    size_t k = l.find_first_not_of(" \t\r\xEF\xBB\xBF"); if (k == std::string::npos || l[k] == '#') continue; const char* s = l.c_str() + k; float a, b, c;
    if (!strncmp(s, "LUT_3D_SIZE", 11)) { n3 = atoi(s + 11); if (n3 < 2 || n3 > 256) return false; } else if (!strncmp(s, "LUT_1D_SIZE", 11)) { n1 = atoi(s + 11); if (n1 < 2 || n1 > 65536) return false; }
    else if (!strncmp(s, "DOMAIN_MIN", 10)) sscanf(s + 10, "%f %f %f", lo, lo + 1, lo + 2); else if (!strncmp(s, "DOMAIN_MAX", 10)) sscanf(s + 10, "%f %f %f", hi, hi + 1, hi + 2);
    else if ((!strncmp(s, "LUT_3D_INPUT_RANGE", 18) || !strncmp(s, "LUT_1D_INPUT_RANGE", 18))) { if (sscanf(s + 18, "%f %f", &a, &b) == 2) for (int i = 0; i < 3; i++) { lo[i] = a; hi[i] = b; } }
    else if (sscanf(s, "%f %f %f", &a, &b, &c) == 3) { v.push_back(a); v.push_back(b); v.push_back(c); }
  }
  for (int i = 0; i < 3; i++) if (!(hi[i] > lo[i])) return false; size_t c1 = (size_t)n1 * 3, c3 = (size_t)n3 * n3 * n3 * 3; if ((!n1 && !n3) || v.size() < c1 + c3) return false;
  d1.assign(v.begin(), v.begin() + c1); d.assign(v.begin() + c1, v.begin() + c1 + c3); n = n3 ? n3 : n1; if (!n3) d.clear(); return true;
}
static v3 lutAt(const Lut3& L, v3 c) {
  float q[3] = {c.x, c.y, c.z}; for (int i = 0; i < 3; i++) q[i] = sat((q[i] - L.lo[i]) / (L.hi[i] - L.lo[i]));
  if (!L.d1.empty()) { int m = (int)(L.d1.size() / 3); for (int i = 0; i < 3; i++) { float x = q[i] * (m - 1); int k = std::max(0, std::min((int)x, m - 2)); q[i] = mix(L.d1[k * 3 + i], L.d1[(k + 1) * 3 + i], x - k); } } if (L.d.empty()) return V(q);
  int n = L.n; float x = sat(q[0]) * (n - 1), y = sat(q[1]) * (n - 1), z = sat(q[2]) * (n - 1); int X = std::max(0, std::min((int)x, n - 2)), Y = std::max(0, std::min((int)y, n - 2)), Z = std::max(0, std::min((int)z, n - 2)); float fx = x - X, fy = y - Y, fz = z - Z;
  auto g = [&](int i, int j, int k) { return V(&L.d[(size_t)((k * n + j) * n + i) * 3]); };
  return mix(mix(mix(g(X, Y, Z), g(X + 1, Y, Z), fx), mix(g(X, Y + 1, Z), g(X + 1, Y + 1, Z), fx), fy), mix(mix(g(X, Y, Z + 1), g(X + 1, Y, Z + 1), fx), mix(g(X, Y + 1, Z + 1), g(X + 1, Y + 1, Z + 1), fx), fy), fz);
}
// 디노이즈 세기: 0이면 원래 값, 1이면 디노이즈한 값
static float dnK(const SgPost& p) { return p.dnMode == 0 ? 0.f : p.dnMode == 1 ? 1.f : clampf(p.dnAmount, 0.f, 1.f); }
static void blendDn(const Image3& den, const Image3& raw, float k, Image3& o) {
  if (raw.d.size() != den.d.size() || k >= .9999f) { o = den; return; } if (k <= 0) { o = raw; return; } o.init(den.w, den.h);
  parallelFor(o.h, 16, [&](int y) { for (size_t i = (size_t)y * o.w * 3; i < (size_t)(y + 1) * o.w * 3; i += 3) { // 남겨 두는 원래 화소 중 홀로 튀는 밝은 점은 정리된 값의 3배까지만 쓴다
    const float *a = &raw.d[i], *b = &den.d[i]; float m = std::max({a[0], a[1], a[2]}), l = 3 * std::max({b[0], b[1], b[2]}), q = m > l && m > 0 ? l / m : 1; for (int c = 0; c < 3; c++) o.d[i + c] = mix(a[c] * q, b[c], k); } });
}
void divColor(Image3& o, const Image3& c) { if (o.d.size() != c.d.size()) return; parallelFor(o.h, 32, [&](int y) { for (size_t i = (size_t)y * o.w * 3; i < (size_t)(y + 1) * o.w * 3; i++) { float k = c.d[i]; o.d[i] = k > .004f ? o.d[i] / k : 0; } }); }
void elemImage(const RenderResult& r, const Element& e, const SgPost& p, Image3& o) {
  if (e.kind == EK_RAW) { // 확산 빛 ÷ 확산 색. 곱하면 다시 확산 빛이 된다
    const Element *a = nullptr, *c = nullptr; for (auto& x : r.elems) { if (x.key == (e.key == "raw_light" ? "diffuse_direct" : "diffuse_gi")) a = &x; if (x.key == "diffuse_color") c = &x; }
    if (!a || !c) { o.init(r.w, r.h); return; } elemImage(r, *a, p, o); divColor(o, c->img); return; }
  if (e.kind != EK_LIGHT) { o = e.img; return; } blendDn(e.img, e.raw, p.dnChannels ? dnK(p) : 0, o); }
void elemAll(const RenderResult& r, const SgPost& p, const Image3& fin, std::vector<Image3>& o) {
  size_t n = r.elems.size(); o.resize(n); std::vector<Image3*> v; int dd = -1, dg = -1, dc = -1;
  for (size_t i = 0; i < n; i++) { auto& e = r.elems[i]; if (e.kind != EK_RAW) elemImage(r, e, p, o[i]); if (e.kind == EK_LIGHT) v.push_back(&o[i]); if (e.key == "diffuse_direct") dd = (int)i; if (e.key == "diffuse_gi") dg = (int)i; if (e.key == "diffuse_color") dc = (int)i; }
  if (v.size() == CH_COUNT && (p.dnChannels || !p.dnMode)) fitSum(v, fin);
  for (size_t i = 0; i < n; i++) if (r.elems[i].kind == EK_RAW) { int a = r.elems[i].key == "raw_light" ? dd : dg; if (a >= 0 && dc >= 0) { o[i] = o[a]; divColor(o[i], o[dc]); } else o[i].init(r.w, r.h); } }
void elemView(const RenderResult& r, const Element& e, const SgPost& p, Image3& o, const Image3* lin) {
  if (e.kind != EK_DATA) { Image3 q; if (lin) q = *lin; else elemImage(r, e, p, q); postProcess(q, p, r.exposureMul, nullptr, true, o); return; }
  o = e.img; if (e.key == "albedo" || e.key == "diffuse_color" || e.key == "shadow") parallelFor(o.h, 32, [&](int y) { for (size_t i = (size_t)y * o.w * 3; i < (size_t)(y + 1) * o.w * 3; i++) { float& x = o.d[i]; x = x <= .0031308f ? 12.92f * fmax2(x, 0) : 1.055f * powf(x, 1 / 2.4f) - .055f; } }); }
// 조명 그림은 디노이즈한 값만 갖고 있다. 세기를 낮추면 최종 그림의 (섞은 값 / 디노이즈한 값) 비율을 곱해 같은 질감을 남긴다
static void texture(const RenderResult& r, const SgPost& p, Image3& o) {
  float k = dnK(p); if (k >= .9999f || r.noisy.d.size() != r.beauty.d.size() || o.d.size() != r.beauty.d.size()) return; Image3 b; blendDn(r.beauty, r.noisy, k, b);
  parallelFor(o.h, 16, [&](int y) { for (size_t q = (size_t)y * o.w * 3; q < (size_t)(y + 1) * o.w * 3; q++) { float d = r.beauty.d[q]; if (d > 1e-7f) o.d[q] *= clampf(b.d[q] / d, 0.f, 4.f); } });
}
void lightImage(const RenderResult& r, size_t i, const SgPost& p, Image3& o) { o = r.lights[i]; texture(r, p, o); }
void relight(const RenderResult& r, const SgPost& p, const std::vector<v3>& g, Image3& o) {
  size_t n = r.lights.size(); bool same = g.empty() || g.size() != r.gain0.size(); if (!same) { same = true; for (size_t i = 0; i < g.size(); i++) if (length(g[i] - r.gain0[i]) > 1e-5f) same = false; }
  if (same || (n != g.size() && g.size() != 1)) { blendDn(r.beauty, r.noisy, dnK(p), o); return; }
  if (g.size() == 1) { blendDn(r.beauty, r.noisy, dnK(p), o); v3 a = r.gain0[0], k = V(a.x > 0 ? g[0].x / a.x : 0, a.y > 0 ? g[0].y / a.y : 0, a.z > 0 ? g[0].z / a.z : 0); parallelFor(o.h, 16, [&](int y) { for (size_t q = (size_t)y * o.w * 3; q < (size_t)(y + 1) * o.w * 3; q += 3) { o.d[q] *= k.x; o.d[q + 1] *= k.y; o.d[q + 2] *= k.z; } }); return; }
  for (auto& l : r.lights) if (l.d.size() != r.beauty.d.size()) { blendDn(r.beauty, r.noisy, dnK(p), o); return; }
  // 손잡이를 움직일 때는 바뀐 조명의 차이만 더한다. 오차가 쌓이지 않게 가끔 처음부터 다시 더한다
  static std::mutex mx; static uint64_t id = 0; static Image3 sum; static std::vector<v3> cur; static int adds = 0; std::lock_guard<std::mutex> lk(mx); std::vector<std::pair<size_t, v3>> d;
  bool inc = id == r.uid && cur.size() == n && sum.d.size() == r.beauty.d.size() && adds < 64; if (inc) { for (size_t i = 0; i < n; i++) if (length(g[i] - cur[i]) > 0) d.push_back({i, g[i] - cur[i]}); if (d.size() * 2 > n + 2) inc = false; }
  if (inc) adds++; else { adds = 0; d.clear(); for (size_t i = 0; i < n; i++) if (maxc(g[i]) > 0) d.push_back({i, g[i]}); sum.init(r.w, r.h); } id = r.uid; cur = g;
  parallelFor(r.h, 8, [&](int y) { size_t a = (size_t)y * r.w * 3, b = a + (size_t)r.w * 3; for (auto& t : d) { const float* l = r.lights[t.first].d.data(); float* q = sum.d.data(); v3 k = t.second; for (size_t i = a; i < b; i += 3) { q[i] += l[i] * k.x; q[i + 1] += l[i + 1] * k.y; q[i + 2] += l[i + 2] * k.z; } } });
  o = sum; if (inc) for (auto& x : o.d) if (x < 0) x = 0; texture(r, p, o);
}
static v3 kelvin(float k) {
  float t = clampf(k, 1500, 40000) / 100, r, g, b;
  r = t <= 66 ? 255 : 329.698727446f * powf(t - 60, -.1332047592f); g = t <= 66 ? 99.4708025861f * logf(t) - 161.1195681661f : 288.1221695283f * powf(t - 60, -.0755148492f); b = t >= 66 ? 255 : t <= 19 ? 0 : 138.5177312231f * logf(t - 10) - 305.0447927307f;
  auto L = [](float x) { return powf(clampf(x, 1, 255) / 255, 2.2f); }; return V(L(r), L(g), L(b));
}
static float sqr1(float x) { return x * x; }
static float enc(float x) { return x <= .0031308f ? 12.92f * fmax2(x, 0) : 1.055f * powf(x, 1 / 2.4f) - .055f; }
static v3 aces(v3 c) {
  v3 a = V(.59719f * c.x + .35458f * c.y + .04823f * c.z, .076f * c.x + .90834f * c.y + .01566f * c.z, .0284f * c.x + .13383f * c.y + .83777f * c.z);
  auto f = [](float v) { return (v * (v + .0245786f) - .000090537f) / (v * (.983729f * v + .432951f) + .238081f); }; a = V(f(a.x), f(a.y), f(a.z));
  return vsat(V(1.60475f * a.x - .53108f * a.y - .07367f * a.z, -.10208f * a.x + 1.10813f * a.y - .00605f * a.z, -.00327f * a.x - .07276f * a.y + 1.07602f * a.z));
}
static v3 agxLin(v3 c) {
  v3 a = V(.842479062f * c.x + .0784336f * c.y + .0792237451f * c.z, .0423282423f * c.x + .878468636f * c.y + .0791661275f * c.z, .0423756549f * c.x + .0784336f * c.y + .879142974f * c.z);
  auto f = [](float v) { v = sat((log2f(fmax2(v, 1e-10f)) + 12.47393f) / 16.5f); float x2 = v * v, x4 = x2 * x2; return 15.5f * x4 * x2 - 40.14f * x4 * v + 31.96f * x4 - 6.868f * x2 * v + .4298f * x2 + .1191f * v - .00232f; };
  a = V(f(a.x), f(a.y), f(a.z));
  v3 o = V(1.196879f * a.x - .0980208811f * a.y - .0990297441f * a.z, -.0528968518f * a.x + 1.15190313f * a.y - .0989611768f * a.z, -.0529716355f * a.x - .0980434501f * a.y + 1.15107367f * a.z);
  return powv(vsat(o), 2.2f);
}
static float bil(const Image3& u, float fx, float fy, int c) {
  int X = (int)floorf(fx), Y = (int)floorf(fy); fx -= X; fy -= Y; int X1 = std::min(std::max(X + 1, 0), u.w - 1), Y1 = std::min(std::max(Y + 1, 0), u.h - 1); X = std::min(std::max(X, 0), u.w - 1); Y = std::min(std::max(Y, 0), u.h - 1);
  auto g = [&](int i, int j) { return u.d[((size_t)j * u.w + i) * 3 + c]; }; return (g(X, Y) * (1 - fx) + g(X1, Y) * fx) * (1 - fy) + (g(X, Y1) * (1 - fx) + g(X1, Y1) * fx) * fy;
}
// 절반씩 줄이며 합치는 흐림 피라미드(블룸)
static void blurPyr(const Image3& in, int levels, float spread, Image3& out) {
  std::vector<Image3> p(1, in);
  for (int i = 0; i < levels && p.back().w > 8 && p.back().h > 8; i++) {
    const Image3& a = p.back(); Image3 b; b.init(a.w / 2, a.h / 2);
    parallelFor(b.h, 16, [&](int y) { static const float k[4] = {1, 3, 3, 1}; for (int x = 0; x < b.w; x++) for (int c = 0; c < 3; c++) {
      float s = 0; for (int j = 0; j < 4; j++) for (int q = 0; q < 4; q++) { int X = std::min(std::max(x * 2 + q - 1, 0), a.w - 1), Y = std::min(std::max(y * 2 + j - 1, 0), a.h - 1); s += a.d[((size_t)Y * a.w + X) * 3 + c] * k[j] * k[q]; }
      b.d[((size_t)y * b.w + x) * 3 + c] = s / 64; } });
    p.push_back(std::move(b));
  }
  Image3 u = p.back(); float kk = .35f + spread * .6f;
  for (int i = (int)p.size() - 2; i >= 0; i--) {
    const Image3& a = p[i]; Image3 n; n.init(a.w, a.h);
    parallelFor(a.h, 16, [&](int y) { for (int x = 0; x < a.w; x++) for (int c = 0; c < 3; c++) { float v = bil(u, (x + .5f) * u.w / a.w - .5f, (y + .5f) * u.h / a.h - .5f, c); n.d[((size_t)y * a.w + x) * 3 + c] = (i ? a.d[((size_t)y * a.w + x) * 3 + c] * (1 - kk) : 0) + v * (i ? kk : 1.f); } });
    u = std::move(n);
  }
  out = std::move(u);
}

void postProcess(const Image3& in, const SgPost& P, float camE, const Lut3* lut, bool plain, Image3& out) {
  int w = in.w, h = in.h; out.init(w, h); if (!w || !h) return;
  float ev = powf(2, P.exposure) * (P.useCamExposure ? camE : 1); v3 wb = V(1);
  if (fabsf(P.whiteK - 6500) > 1 || P.tintGM != 0) { wb = kelvin(6500) / kelvin(P.whiteK); wb.y *= 1 - P.tintGM * .3f; wb = wb / fmax2(lum(wb), 1e-4f); }
  v3 mul = wb * ev; Image3 src = in;
  parallelFor(h, 16, [&](int y) { for (size_t q = (size_t)y * w * 3; q < (size_t)(y + 1) * w * 3; q += 3) { src.d[q] *= mul.x; src.d[q + 1] *= mul.y; src.d[q + 2] *= mul.z; } });

  if (!plain && (P.bloom > 0 || P.glare > 0)) {
    Image3 br; br.init(w, h);
    parallelFor(h, 16, [&](int y) { for (size_t q = (size_t)y * w * 3; q < (size_t)(y + 1) * w * 3; q += 3) { v3 c = V(&src.d[q]); float m = maxc(c), k = m > P.bloomThresh ? fmin2(m - P.bloomThresh, 60.f) / m : 0; br.d[q] = c.x * k; br.d[q + 1] = c.y * k; br.d[q + 2] = c.z * k; } });
    if (P.bloom > 0) { Image3 b; blurPyr(br, 3 + (int)(P.bloomSize * 6), P.bloomSize, b); float k = P.bloom * .35f; parallelFor(h, 16, [&](int y) { for (size_t q = (size_t)y * w * 3; q < (size_t)(y + 1) * w * 3; q++) src.d[q] += b.d[q] * k; }); }
    if (P.glare > 0) { // 조리개 빛줄기: 줄인 이미지에서 방향마다 누적
      int f = std::max(1, std::max(w, h) / 1000), gw = std::max(1, w / f), gh = std::max(1, h / f); Image3 s, g; s.init(gw, gh); g.init(gw, gh);
      parallelFor(gh, 8, [&](int y) { for (int x = 0; x < gw; x++) for (int c = 0; c < 3; c++) { float a = 0; for (int j = 0; j < f; j++) for (int i = 0; i < f; i++) a += br.d[((size_t)(y * f + j) * w + x * f + i) * 3 + c]; s.d[((size_t)y * gw + x) * 3 + c] = a / (f * f); }
        for (int x = 0; x < gw; x++) { float* q = &s.d[((size_t)y * gw + x) * 3]; float m = maxc(V(q)), e = 1 / (1 + m * .1f); q[0] *= e; q[1] *= e; q[2] *= e; } });   // 아주 밝은 전구도 10배까지만 친다. 그대로 쓰면 슬라이더 맨 앞에서 이미 하얗게 찬다
      int n = std::max(2, std::min(16, P.glareRays)), L = std::max(gw, gh) / 8; float ks = 0; for (int i = 1; i < L; i += 1 + i / 24) ks += expf(-5.f * i / L) * (1 + i / 24);   /* 줄기 하나의 무게 합. 이걸로 나눠야 이미지 크기가 달라도 세기가 같다 */
      parallelFor(gh, 4, [&](int y) { for (int r = 0; r < n; r++) { float a = (P.glareAngle / 180.f + 2.f * r / n) * SG_PI, dx = cosf(a), dy = sinf(a);
        for (int x = 0; x < gw; x++) for (int i = 1; i < L; i += 1 + i / 24) { int X = (int)floorf(x + dx * i + .5f), Y = (int)floorf(y + dy * i + .5f); if (X < 0 || Y < 0 || X >= gw || Y >= gh) break; float k = expf(-5.f * i / L) * (1 + i / 24); const float* q = &s.d[((size_t)Y * gw + X) * 3]; float* o = &g.d[((size_t)y * gw + x) * 3]; o[0] += q[0] * k; o[1] += q[1] * k; o[2] += q[2] * k; } } });
      float g1 = std::min(1.f, P.glare), k = g1 * sqrtf(g1) * 4.8f / (n * std::max(ks, 1e-3f)); /* 작은 값에서 은은하게 시작하도록 1.5제곱으로 키운다 */ parallelFor(h, 16, [&](int y) { for (int x = 0; x < w; x++) for (int c = 0; c < 3; c++) src.d[((size_t)y * w + x) * 3 + c] += k * bil(g, (x + .5f) / f - .5f, (y + .5f) / f - .5f, c); });
    }
  }
  if (!plain && P.chroma > 0) { Image3 t = src; float k = P.chroma * .01f; parallelFor(h, 16, [&](int y) { for (int x = 0; x < w; x++) for (int c = 0; c < 3; c += 2) { float s = 1 + (c ? k : -k); src.d[((size_t)y * w + x) * 3 + c] = bil(t, (x - w * .5f) * s + w * .5f, (y - h * .5f) * s + h * .5f, c); } }); }

  float a0 = 1 / fmax2(P.highlight, 1.f); auto shoulder = [&](float x) { return x < a0 || a0 >= .999f ? x : a0 + (1 - a0) * (1 - 1 / sqr1(1 + (x - a0) / (2 * (1 - a0)))); };
  float cx[6], cy[6]; const int cn = sgCurvePts(P, cx, cy); const bool cv = cn > 0; // 곡선: 점 사이를 3차로 잇고 257칸 표로 만든다
  float cl[257];
  if (cv) for (int i = 0; i <= 256; i++) cl[i] = sgCurveAt(cx, cy, cn, i / 256.f);
  auto pos = [](v3 c) { return V(fmax2(c.x, 0), fmax2(c.y, 0), fmax2(c.z, 0)); };
  parallelFor(h, 8, [&](int y) { for (int x = 0; x < w; x++) {
    size_t q = ((size_t)y * w + x) * 3; v3 c = V(&src.d[q]); if (!finite3(c)) c = V(0);
    if (!plain && P.vignette != 0) { float dx = (x + .5f) / w * 2 - 1, dy = ((y + .5f) / h * 2 - 1) * h / w; c *= fmax2(0, 1 - P.vignette * (dx * dx + dy * dy) * .6f); }
    v3 fl = V(0); bool lg = !plain && lut && lut->n && P.lutMode == 1 && P.lutAmount > 0; // 로그 입력 LUT은 선형 값을 Cineon 로그로 바꿔 넣고 톤매핑을 대신한다
    if (lg) { auto f = [](float v) { return sat((685 + 300 * log10f(fmax2(v, 0) * (1 - .0107977f) + .0107977f)) / 1023); }; auto g = [](float v) { v = sat(v); return v <= .04045f ? v / 12.92f : powf((v + .055f) / 1.055f, 2.4f); }; fl = lutAt(*lut, V(f(c.x), f(c.y), f(c.z))); fl = V(g(fl.x), g(fl.y), g(fl.z)); }
    if (P.toneMap == 1) { float m = maxc(c); if (m > a0) c = mix(c * (shoulder(m) / m), V(shoulder(c.x), shoulder(c.y), shoulder(c.z)), .5f); }
    else if (P.toneMap == 2) c = aces(c);
    else if (P.toneMap == 3) c = agxLin(c);
    else if (P.toneMap == 4) { auto f = [&](float v) { v = fmax2(0, v); return (v * (2.51f * v + .03f)) / (v * (2.43f * v + .59f) + .14f); }; c = V(f(c.x * .8f), f(c.y * .8f), f(c.z * .8f)); }
    if (lg) c = mix(c, fl, P.lutAmount);
    if (!plain) {
      if (P.saturation != 0) { float l = lum(c); c = pos(V(l) + (c - V(l)) * (1 + P.saturation)); }
      if (P.vibrance != 0) { float l = lum(c), m = maxc(c), n = fmin2(c.x, fmin2(c.y, c.z)), s = m > 1e-5f ? (m - n) / m : 0; c = pos(V(l) + (c - V(l)) * (1 + P.vibrance * (1 - s))); }
    }
    float E[3] = {enc(c.x), enc(c.y), enc(c.z)};
    if (!plain) {
      for (int i = 0; i < 3; i++) {
        float v = E[i]; v = v * P.gain[i] + P.lift[i] * (1 - v); v = powf(fmax2(v, 0), 1 / fmax2(P.gammaC[i] * P.gamma, .01f)); v += P.brightness; v = (v - .5f) * P.contrast + .5f;
        if (P.shadows != 0) { float t = sat(1 - v * 2); v += P.shadows * .25f * t * sat(v * 4); }
        if (P.filmicLo > 0) { float t = sat(v); v = mix(v, t * t * (3 - 2 * t), P.filmicLo * (1 - t)); }
        if (P.filmicHi > 0) { float t = sat(v); v = mix(v, 1 - powf(1 - t, 1.5f), P.filmicHi * t * .6f); }
        v = (v - P.blacks * .25f) / fmax2(1 - P.blacks * .25f - P.whites * .25f, .05f);
        if (cv) { float t = sat(v) * 256; int k = std::max(0, std::min((int)t, 255)); v = mix(cl[k], cl[k + 1], t - k); }
        E[i] = v;
      }
      if (lut && lut->n && P.lutMode != 1 && P.lutAmount > 0) { v3 e = V(E), l = mix(e, lutAt(*lut, e), P.lutAmount); E[0] = l.x; E[1] = l.y; E[2] = l.z; }
      if (P.grain > 0) { float g = (hash32((uint32_t)(y * w + x) * 2654435761u) * 2.3283064e-10f - .5f) * P.grain * .15f; for (float& v : E) v += g; }
    }
    for (int i = 0; i < 3; i++) out.d[q + i] = sat(E[i]);
  } });
  if (!plain && P.sharpen > 0) {
    Image3 t = out, b = out; float r = clampf(P.sharpRadius, .3f, 3.f); int R = (int)ceilf(r * 2); std::vector<float> k(R * 2 + 1); float s = 0; for (int i = -R; i <= R; i++) s += k[i + R] = expf(-.5f * i * i / (r * r)); for (auto& v : k) v /= s;
    parallelFor(h, 16, [&](int y) { for (int x = 0; x < w; x++) for (int c = 0; c < 3; c++) { float a = 0; for (int i = -R; i <= R; i++) a += k[i + R] * t.d[((size_t)y * w + std::min(std::max(x + i, 0), w - 1)) * 3 + c]; b.d[((size_t)y * w + x) * 3 + c] = a; } });
    parallelFor(h, 16, [&](int y) { for (int x = 0; x < w; x++) for (int c = 0; c < 3; c++) { float a = 0; for (int i = -R; i <= R; i++) a += k[i + R] * b.d[((size_t)std::min(std::max(y + i, 0), h - 1) * w + x) * 3 + c]; size_t q = ((size_t)y * w + x) * 3 + c; out.d[q] = sat(t.d[q] + (t.d[q] - a) * P.sharpen); } });
  }
}
