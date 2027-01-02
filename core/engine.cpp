#include "engine.h"
#include <OpenImageDenoise/oidn.h>
#include <chrono>
using Clock = std::chrono::steady_clock;
static double secs(Clock::time_point a) { return std::chrono::duration<double>(Clock::now() - a).count(); }

// ---------------------------------------------------------------- Intel AI 디노이저
static OIDNDevice oidnDev(bool gpu) {
  static OIDNDevice g = nullptr, c = nullptr; static bool tg = false, tc = false; static std::mutex m;
  std::lock_guard<std::mutex> l(m);
  if (gpu) {
    if (!tg) {
      tg = true; g = oidnNewDevice(OIDN_DEVICE_TYPE_CUDA);
      if (g) { oidnCommitDevice(g); const char* e = nullptr;
        if (oidnGetDeviceError(g, &e) != OIDN_ERROR_NONE) { sgLog("GPU denoiser unavailable, switching to CPU: %s", e ? e : ""); oidnReleaseDevice(g); g = nullptr; } }
    }
    if (g) return g;
  }
  if (!tc) { tc = true; c = oidnNewDevice(OIDN_DEVICE_TYPE_CPU); if (c) oidnCommitDevice(c); }
  return c;
}
// 렌더를 시작할 때 남아 있던 그래픽카드 메모리(바이트). 디노이저가 이 안에서 돌게 한다. -1 = 모름
static std::atomic<long long> g_gpuFree{-1};
static bool gpuFits(size_t bytes) { long long fr = g_gpuFree.load(); return fr < 0 || fr >= (long long)bytes + (1152ll << 20); }   // 그림 버퍼(bytes)와 디노이저가 쓸 최소한의 자리가 있는가
// aux: 0 색, 1 알베도 정리, 2 법선 정리
static bool runOidn(OIDNDevice d, const float* col, float* out, const float* alb, const float* nrm, int w, int h, bool hdr, int aux, bool clean, std::string& err) {
  size_t n = (size_t)w * h * 12; OIDNBuffer bc = oidnNewBuffer(d, n), ba = nullptr, bn = nullptr;
  if (!bc) { err = "Denoiser out of memory"; return false; }
  oidnWriteBuffer(bc, 0, n, col); OIDNFilter f = oidnNewFilter(d, "RT"); const char* nm = aux == 1 ? "albedo" : aux == 2 ? "normal" : "color";
  oidnSetFilterImage(f, nm, bc, OIDN_FORMAT_FLOAT3, w, h, 0, 0, 0);
  if (alb && aux == 0) {
    ba = oidnNewBuffer(d, n); oidnWriteBuffer(ba, 0, n, alb); oidnSetFilterImage(f, "albedo", ba, OIDN_FORMAT_FLOAT3, w, h, 0, 0, 0);
    if (nrm) { bn = oidnNewBuffer(d, n); oidnWriteBuffer(bn, 0, n, nrm); oidnSetFilterImage(f, "normal", bn, OIDN_FORMAT_FLOAT3, w, h, 0, 0, 0); }
  }
  oidnSetFilterImage(f, "output", bc, OIDN_FORMAT_FLOAT3, w, h, 0, 0, 0);
  if (aux == 0) { oidnSetFilterBool(f, "hdr", hdr); if (clean) oidnSetFilterBool(f, "cleanAux", true); }
  if (long long fr = g_gpuFree.load(); fr >= 0 && oidnGetDeviceInt(d, "type") == OIDN_DEVICE_TYPE_CUDA) { long long a = (fr - (long long)n * (ba ? bn ? 3 : 2 : 1) - (768ll << 20)) / (1 << 20); if (a < 4096) oidnSetFilterInt(f, "maxMemoryMB", (int)std::max(384ll, a)); }   /* 그림 버퍼와 여유분을 뺀 만큼만 쓰게 한다(잰 결과 1 GB로 묶어도 시간은 같았다). 넉넉하면 디노이저에 맡긴다 */
  oidnCommitFilter(f); oidnExecuteFilter(f);
  const char* e = nullptr; bool ok = oidnGetDeviceError(d, &e) == OIDN_ERROR_NONE;
  if (ok) oidnReadBuffer(bc, 0, n, out); else err = e ? e : "Denoiser error";
  oidnReleaseFilter(f); oidnReleaseBuffer(bc); if (ba) oidnReleaseBuffer(ba); if (bn) oidnReleaseBuffer(bn);
  return ok;
}
bool denoise(Image3& c, const Image3* a, const Image3* n, bool hdr, bool gpu, std::string& err) {
  for (int t = gpu && gpuFits(c.d.size() * 4 * (a ? n ? 3 : 2 : 1)) ? 0 : 1; t < 2; t++) {
    OIDNDevice d = oidnDev(t == 0); if (!d) { err = "Cannot start the denoiser"; return false; }
    if (runOidn(d, c.d.data(), c.d.data(), a ? a->d.data() : nullptr, n ? n->d.data() : nullptr, c.w, c.h, hdr, 0, true, err)) return true;
    if (t == 0) sgLog("GPU denoiser failed (%s). Denoising on the CPU, which is slower", err.c_str());
  }
  return false;
}
static void prefilter(Image3& a, int aux, bool gpu) {
  std::string e;
  for (int t = gpu && gpuFits(a.d.size() * 4) ? 0 : 1; t < 2; t++) { OIDNDevice d = oidnDev(t == 0); if (d && runOidn(d, a.d.data(), a.d.data(), nullptr, nullptr, a.w, a.h, false, aux, false, e)) return; }
}

// 반짝이 점만 제거: 둘레 24칸에서 세 번째로 밝은 값보다 훨씬 밝은 점을 그 값으로 낮춘다. 나머지 화소는 그대로 둔다
static void firefly(Image3& a) {
  Image3 s = a; int w = a.w, h = a.h;
  parallelFor(h, 8, [&](int y) { for (int x = 0; x < w; x++) {
    float* o = &a.d[((size_t)y * w + x) * 3]; float m = std::max({o[0], o[1], o[2]}); if (m <= .02f) continue; float t[3] = {0, 0, 0};
    for (int j = -2; j <= 2; j++) for (int i = -2; i <= 2; i++) if (i || j) { int X = std::min(std::max(x + i, 0), w - 1), Y = std::min(std::max(y + j, 0), h - 1); const float* q = &s.d[((size_t)Y * w + X) * 3]; float v = std::max({q[0], q[1], q[2]}); if (v > t[0]) { t[2] = t[1]; t[1] = t[0]; t[0] = v; } else if (v > t[1]) { t[2] = t[1]; t[1] = v; } else if (v > t[2]) t[2] = v; }
    float lim = t[2] * 1.5f + .02f; if (m > lim) for (int c = 0; c < 3; c++) o[c] *= lim / m; } });
}
// 채널들의 합이 최종 이미지와 같도록 맞춘다
void fitSum(const std::vector<Image3*>& v, const Image3& sum) {
  int n = (int)v.size(); for (auto i : v) if (i->d.size() != sum.d.size()) return; if (!n) return;
  parallelFor(sum.h, 16, [&](int y) { for (size_t p = (size_t)y * sum.w * 3; p < (size_t)(y + 1) * sum.w * 3; p++) { float t = 0; for (auto i : v) t += i->d[p]; float q = sum.d[p]; if (t > 1e-6f) { float k = q / t; for (auto i : v) i->d[p] *= k; } else if (q > 0) for (auto i : v) i->d[p] = q / n; } });
}
void fitLights(RenderResult& r) { // 켜진 조명만 맞춘다. 렌더할 때 꺼져 있던 조명은 최종 그림에 없으므로 그대로 둔다
  size_t n = r.lights.size(); if (!n || r.gain0.size() != n) return; for (auto& l : r.lights) if (l.d.size() != r.beauty.d.size()) return;
  parallelFor(r.h, 16, [&](int y) { for (size_t p = (size_t)y * r.w * 3; p < (size_t)(y + 1) * r.w * 3; p++) { int c = p % 3; float t = 0, q = r.beauty.d[p]; int on = 0; for (size_t i = 0; i < n; i++) { float g = (&r.gain0[i].x)[c]; if (g > 0) { on++; t += r.lights[i].d[p] * g; } }
    if (t > 1e-6f) { float k = q / t; for (size_t i = 0; i < n; i++) if ((&r.gain0[i].x)[c] > 0) r.lights[i].d[p] *= k; } else if (q > 0 && on) for (size_t i = 0; i < n; i++) { float g = (&r.gain0[i].x)[c]; if (g > 0) r.lights[i].d[p] = q / on / g; } } });
}
static void filterImg(Image3& i, int mode, const Image3& a, const Image3& n, bool gpu) {
  if (mode == 1) { firefly(i); return; } if (mode != 2) return;
  Image3 c = i; std::string e; if (!denoise(c, &a, &n, true, gpu, e)) { sgLog("Denoise failed: %s", e.c_str()); return; } for (auto& x : c.d) x = std::max(0.f, x); i = std::move(c);
}
std::shared_ptr<RenderResult> refilter(const RenderResult& r, int mode, bool channels) {
  auto o = std::make_shared<RenderResult>(r); if (r.noisy.empty() || r.auxA.empty()) return o; bool keep = mode == r.dnMode, g = r.device.compare(0, 3, "GPU") == 0; Image3 a = r.auxA, n = r.auxN; if (mode == 2) { prefilter(a, 1, g); prefilter(n, 2, g); }
  if (!keep) { o->beauty = r.noisy; filterImg(o->beauty, mode, a, n, g); if (r.dnMode < 2) for (auto& l : o->lights) filterImg(l, mode, a, n, g); o->uid = RenderResult::nextId(); fitLights(*o); }
  if (!keep || !r.dnCh) { std::vector<Image3*> v; for (auto& e : o->elems) if (e.kind == EK_LIGHT) { if (e.raw.empty()) e.raw = e.img; else e.img = e.raw; if (channels) { filterImg(e.img, mode, a, n, g); v.push_back(&e.img); } } if (channels) fitSum(v, o->beauty); }
  o->dnMode = mode; o->dnCh = channels; return o;
}

// ---------------------------------------------------------------- 50% 축소
// 밝은 점 둘레의 링을 막으려고 밝기를 눌러 거른 뒤 되돌린다
static void downscale(const Image3& in, int ss, bool sharp, bool hdr, Image3& out, float expo = 0) {
  int w = in.w / ss, h = in.h / ss; out.init(w, h); std::vector<float> src; const float* s = in.d.data();
  float g = 1; // 햇빛 장면처럼 밝기 값이 크면 누른 값이 모두 1에 붙어 윤곽이 하얗게 튄다. 장면의 평균 밝기를 기준으로 누른다
  if (hdr) {
    double lg = 0; size_t cn = 0; for (size_t i = 0; i + 2 < in.d.size(); i += 3 * 17) { float q = std::max({in.d[i], in.d[i + 1], in.d[i + 2]}); if (q > 1e-6f && q < 1e12f) { lg += log((double)q); cn++; } } if (cn) g = (float)(1 / exp(lg / cn)); if (expo > 0) g = std::min(g, 8 * expo); /* 검은 배경이 대부분이면 평균이 너무 낮아 화면에서 어두운 곳까지 눌려 윤곽이 계단진다. 화면의 흰색을 기준으로 막는다 */
    src.resize((size_t)in.w * in.h * 4); // 빛 x 무게 3칸과 무게 1칸. 무게 = 1 / (1 + g x 밝기)
    parallelFor(in.h, 16, [&](int y) { for (int x = 0; x < in.w; x++) { size_t p = (size_t)y * in.w + x; const float* q = &in.d[p * 3]; float m = 1 / (1 + g * std::max({q[0], q[1], q[2], 0.f})); for (int c = 0; c < 3; c++) src[p * 4 + c] = q[c] * m; src[p * 4 + 3] = m; } });
    s = src.data();
  }
  std::vector<float> k; int r;
  if (sharp) { // 포토샵의 "바이큐빅 선명하게"에 가까운 커널
    r = 2 * ss; auto cr = [](float x) { x = fabsf(x); const float a = -.6f; return x < 1 ? (a + 2) * x * x * x - (a + 3) * x * x + 1 : x < 2 ? a * x * x * x - 5 * a * x * x + 8 * a * x - 4 * a : 0.f; };
    float t = 0; for (int i = 0; i < 2 * r; i++) { float v = cr((i + .5f - r) / ss); k.push_back(v); t += v; }
    for (auto& v : k) v /= t;
  } else { r = ss / 2; k.assign(ss, 1.f / ss); }
  int n = (int)k.size(), o0 = sharp ? ss / 2 - r : 0, C = hdr ? 4 : 3; std::vector<float> t((size_t)w * in.h * C);
  parallelFor(in.h, 16, [&](int y) { for (int x = 0; x < w; x++) for (int c = 0; c < C; c++) {
    float a = 0; for (int i = 0; i < n; i++) { int q = x * ss + o0 + i; q = q < 0 ? 0 : q >= in.w ? in.w - 1 : q; a += k[i] * s[((size_t)y * in.w + q) * C + c]; }
    t[((size_t)y * w + x) * C + c] = a; } });
  parallelFor(h, 16, [&](int y) { for (int x = 0; x < w; x++) {
    float v[4]; for (int c = 0; c < C; c++) { float a = 0; for (int i = 0; i < n; i++) { int q = y * ss + o0 + i; q = q < 0 ? 0 : q >= in.h ? in.h - 1 : q; a += k[i] * t[((size_t)q * w + x) * C + c]; } v[c] = a; }
    if (hdr) { // 무게의 합으로 나눈다. 눌린 밝기에서 거꾸로 구하면 아주 밝은 곳에서 화소마다 조금씩 다른 색이 큰 밝기 차이로 부풀어 검은 점이 생긴다
      float a = std::max({v[0], v[1], v[2]}), m = v[3]; for (int c = 0; c < 3; c++) v[c] = std::max(0.f, v[c]);
      if (sharp && a > 0 && !(m > 0 && a * g <= 4 * m)) { // 선명하게 거르면 아주 밝은 곳의 값이 넘친다. 둘레의 가장 밝은 값까지만 쓴다
        float b = 4 / g; for (int j = std::max(0, y * ss - 1); j <= std::min(in.h - 1, y * ss + ss); j++) for (int i = std::max(0, x * ss - 1); i <= std::min(in.w - 1, x * ss + ss); i++) { const float* q = &in.d[((size_t)j * in.w + i) * 3]; b = std::max({b, q[0], q[1], q[2]}); }
        if (!(m > 0 && a <= b * m)) m = a / b; }
      for (int c = 0; c < 3; c++) v[c] = m > 0 ? v[c] / m : 0; }
    for (int c = 0; c < 3; c++) out.d[((size_t)y * w + x) * 3 + c] = v[c]; } });
}

Backend* Engine::pick(int device, std::string& note) {
  std::lock_guard<std::mutex> l(pmtx);
  if (device != 2) {
    if (!gpu && gpuWhy.empty()) gpu = makeGpuBackend(gpuWhy);
    if (gpu) return gpu.get();
    note = "GPU unavailable, rendering on CPU: " + gpuWhy;
  }
  if (!cpu) cpu = makeCpuBackend();
  return cpu.get();
}

static void setGains(HScene& s, const RenderCallbacks& cb, std::vector<v3>* out) {
  std::vector<v3> g; if (cb.gains) g = cb.gains(s.groups); g.resize(s.groups.size(), V(1)); if (out && g.size() == 1) g[0] = V(1); // 하나뿐인 조명을 끈 채 렌더하면 나중에 켤 수 없으므로 보정에서만 곱한다
  s.k.useGain = 0; for (size_t i = 0; i < g.size() && i < SG_MAXG; i++) { s.k.gain[i * 3] = g[i].x; s.k.gain[i * 3 + 1] = g[i].y; s.k.gain[i * 3 + 2] = g[i].z; if (g[i].x != 1 || g[i].y != 1 || g[i].z != 1) s.k.useGain = 1; } if (out) *out = g; }
static float logAvgGain(std::vector<float>& l) { if (l.size() <= 16) return 0; std::sort(l.begin(), l.end()); size_t a = l.size() / 10, z = l.size() * 95 / 100; double t = 0; for (size_t i = a; i < z; i++) t += log(l[i]); return (float)(.2 / exp(t / std::max<size_t>(1, z - a))); }
float Engine::autoExpose(Backend* b, HScene& s) {
  float want = s.cam.exposureMul <= 0 ? std::max(-s.cam.exposureMul, 1e-6f) : 0; int ug = s.k.useGain, bo = s.k.bgOverride; s.k.bgOverride = 0; /* 배경을 바꿔도 장면 밝기가 달라지지 않게 원래 배경으로 잰다 */ s.k.useGain = 0; // 조명을 끄거나 줄여도 노출은 그대로 둔다
    int W0 = s.k.W, H0 = s.k.H; float q = 160.f / std::max(W0, H0); s.k.W = std::max(8, (int)(W0 * q)); s.k.H = std::max(8, (int)(H0 * q)); s.cam.exposureMul = s.k.cam.exposureMul = 1; s.k.clampMax = 0; float e = 1; std::string er;
    if (b->load(s, er)) {
      // 빛이 드물게만 닿는 곳(창에서 먼 안쪽 방)은 표본 32개로는 대부분의 화소가 0이고, 운 좋게 닿은 화소만 실제보다 훨씬 밝다. 그런 화소만 세면 노출이 수십 배 어둡게 잡혀 화면이 검게 나온다
      // 그래서 0인 화소가 많으면 표본을 더 쓰고, 화소 대신 8x8 칸의 평균으로 잰다(0인 화소가 5%보다 적으면 전과 똑같이 화소로 재고, 40%까지 차츰 칸 쪽으로 옮긴다)
      const int w = s.k.W, h = s.k.H, tw = (w + 7) / 8, th = (h + 7) / 8; std::vector<float4> v; std::vector<uint32_t> c; std::vector<float> y; float zero = 0;
      for (int round = 0; round < 2; round++) { b->pass(nullptr, round ? 96 : 32); b->fetchCount(c); if (!b->fetch(LY_BEAUTY, v) || v.size() != (size_t)w * h) { y.clear(); break; } y.assign(v.size(), 0.f); size_t nz = 0, n = 0;
        for (size_t i = 0; i < v.size(); i++) if (c[i]) { float q = (.2126f * v[i].x + .7152f * v[i].y + .0722f * v[i].z) / c[i]; n++; if (q > 1e-9f && std::isfinite(q)) { y[i] = q; nz++; } } zero = n ? 1 - nz / (float)n : 0; if (zero < .2f) break; }
      auto fit = [](std::vector<float>& l, float& o) { if (l.size() <= 16) return false; std::sort(l.begin(), l.end()); size_t a = l.size() / 10, z = l.size() * 95 / 100; double t = 0; for (size_t i = a; i < z; i++) t += log(l[i]); o = (float)(.2 / exp(t / std::max<size_t>(1, z - a))); return true; };
      if (!y.empty()) { std::vector<float> l, tm((size_t)tw * th, 0.f), tn((size_t)tw * th, 0.f); float ep = 1, et = 1; for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) { size_t t = (size_t)(j / 8) * tw + i / 8; float q = y[(size_t)j * w + i]; tm[t] += q; tn[t]++; if (q > 0) l.push_back(q); }
        bool okP = fit(l, ep); l.clear(); for (size_t t = 0; t < tm.size(); t++) if (tn[t] > 0 && tm[t] > 0) l.push_back(tm[t] / tn[t]); bool okT = l.size() > 4 && (l.resize(std::max<size_t>(l.size(), 17), l.empty() ? 1.f : l.back()), fit(l, et));
        float k = std::max(0.f, std::min(1.f, (zero - .05f) / .35f)); k = k * k * (3 - 2 * k); if (!okT) k = 0; if (!okP) k = okT ? 1.f : 0.f; if (okP || okT) e = expf(logf(ep) * (1 - k) + logf(et) * k); }
      if (zero >= .2f) sgLog("Auto exposure: light reaches only %.0f%% of the test pixels, measured with more samples", (1 - zero) * 100); }
    s.k.bgOverride = bo; s.k.useGain = ug; s.k.W = W0; s.k.H = H0; s.cam.exposureMul = s.k.cam.exposureMul = std::max(1e-9f, std::min(1e9f, e * want)); s.k.clampMax = s.set.clampIndirect > 0 ? s.set.clampIndirect / s.cam.exposureMul : 0; sgLog("Auto exposure: %.4g", s.cam.exposureMul);
    return s.cam.exposureMul; }
// ---- 렌더한 것을 최종 그림으로 만든다: 층 모으기, 디노이즈, 축소, 채널. 렌더가 다 끝났을 때와 사용자가 중간에 멈췄을 때, 실시간 렌더를 멈췄을 때 모두 쓴다. tm[5] 층 모으기, tm[6] 디노이즈, tm[7] 채널에 든 시간
void Engine::finish(Backend* b, HScene& s, RenderResult& r, int spp, float noise, bool channels, double* tm) {
  const int W = s.k.W, H = s.k.H, ss = std::max(1, s.set.superSample), w = s.set.width, h = s.set.height; int dm = s.set.denoise; bool dnOn = dm != 0, ai = dm == 2; auto f0 = Clock::now();
  // ---- 층 모으기
  bool g = b->isGpu(); std::vector<uint32_t> cnt; b->fetchCount(cnt); std::vector<float4> raw;
  auto get = [&](int ly, Image3& o, std::vector<float>* aw) {
    if (!b->fetch(ly, raw)) return false; o.init(W, H); if (aw) aw->resize(raw.size());
    parallelFor(H, 16, [&](int y) { for (int x = 0; x < W; x++) { size_t p = (size_t)y * W + x; float k = cnt[p] ? 1.f / cnt[p] : 0; o.d[p * 3] = raw[p].x * k; o.d[p * 3 + 1] = raw[p].y * k; o.d[p * 3 + 2] = raw[p].z * k; if (aw) (*aw)[p] = raw[p].w * k; } });
    return true; };
  r.w = w; r.h = h; r.spp = spp; r.noise = noise; r.device = b->name(); r.exposureMul = s.cam.exposureMul; r.names = s.names; r.masks = s.masks; for (auto& m : s.mats) r.mtlName.push_back(m.name);
  Image3 bt, al, nr; std::vector<float> aw; get(LY_BEAUTY, bt, &aw); get(LY_ALBEDO, al, nullptr); get(LY_NORMAL, nr, nullptr); tm[5] = secs(f0); bool sharp = s.set.sharpDownscale != 0;
  auto ds = [&](const Image3& i, bool hdr, bool shp, Image3& o) { if (ss > 1) downscale(i, ss, shp, hdr, o, s.cam.exposureMul); else o = i; };
  Image3 fa, fn; if (ai) { fa = al; fn = nr; prefilter(fa, 1, g); prefilter(fn, 2, g); }
  auto dn = [&](Image3& i) { filterImg(i, dm, fa, fn, g); }; r.dnMode = dm; r.dnCh = dnOn && s.set.denoiseChannels;
  if (!s.set.mtlPreview) { ds(bt, !dnOn, false, r.noisy); ds(al, false, false, r.auxA); ds(nr, false, false, r.auxN); }
  if (dnOn) { dn(bt); ds(bt, true, sharp, r.beauty);
    // 노이즈가 남은 그림을 밝기를 눌러 줄이면 튀는 화소가 눌려 평균이 어두워진다(어두운 실내에서, 표본이 적을수록 크게: 40표본에서 30%). 그래서 위에서 그대로 평균했고, 밝은 윤곽을 다듬는 만큼만 디노이즈한 그림에서 얻어 곱한다
    if (ss > 1 && !s.set.mtlPreview) { Image3 a, c; ds(bt, true, false, a); ds(bt, false, false, c); parallelFor(h, 32, [&](int y) { for (size_t i = (size_t)y * w * 3; i < (size_t)(y + 1) * w * 3; i++) { float q = c.d[i]; if (q > 1e-12f) r.noisy.d[i] *= std::min(2.f, std::max(0.f, a.d[i] / q)); } }); } }
  else if (s.set.mtlPreview) ds(bt, true, sharp, r.beauty); else r.beauty = r.noisy;
  { Image3 a, o; a.init(W, H); for (size_t p = 0; p < aw.size(); p++) a.d[p * 3] = a.d[p * 3 + 1] = a.d[p * 3 + 2] = aw[p]; ds(a, false, false, o); r.alpha.resize((size_t)w * h); for (size_t p = 0; p < r.alpha.size(); p++) r.alpha[p] = o.d[p * 3]; }

  tm[6] = secs(f0) - tm[5];
  if (channels && !s.set.mtlPreview && !s.set.interactive) {
    static const char* ck[CH_COUNT][2] = {{"diffuse_direct", "Diffuse Direct"}, {"diffuse_gi", "Diffuse Indirect (GI)"}, {"specular", "Specular (Highlights)"}, {"reflection", "Reflection"}, {"refraction", "Refraction"}, {"translucency", "Translucency"}, {"sss", "Subsurface Scattering"}, {"emission", "Emission"}, {"background", "Background"}};
    // 채널과 조명별 합계는 출력 해상도로 모여 있다. 표본 수로 나눈다
    std::vector<float> c((size_t)w * h), q; Image3 la, ln; if (ai) { ds(fa, false, false, la); ds(fn, false, false, ln); }
    parallelFor(h, 16, [&](int y) { for (int x = 0; x < w; x++) { float a = 0; for (int j = 0; j < ss; j++) for (int i = 0; i < ss; i++) a += cnt[(size_t)(y * ss + j) * W + x * ss + i]; c[(size_t)y * w + x] = a > 0 ? 1 / a : 0; } });
    auto sum = [&](Image3& o, bool& lit) { lit = false; o.init(w, h); if (q.size() != o.d.size()) return; std::atomic<bool> any{false}; parallelFor(h, 32, [&](int y) { bool z = false; for (size_t p = (size_t)y * w; p < (size_t)(y + 1) * w; p++) for (int k = 0; k < 3; k++) { float v = q[p * 3 + k] * c[p]; o.d[p * 3 + k] = v; z |= v > 0; } if (z) any = true; }); lit = any; };
    std::vector<float> all; int at[PL_COUNT], np = planes(s.set, at); if (!b->fetchPlanes(all)) np = 0;
    auto plane = [&](int k) { if (!np || at[k] < 0) return false; q.resize((size_t)w * h * 3); parallelFor(h, 32, [&](int y) { for (size_t p = (size_t)y * w; p < (size_t)(y + 1) * w; p++) memcpy(&q[p * 3], &all[(p * np + at[k]) * 3], 12); }); return true; };
    // 채널마다 디노이즈한 값과 원래 값을 함께 둔다. 렌더가 끝난 뒤에도 세기를 바꿀 수 있다. 빠진 채널이 없으면 합을 최종 그림에 맞춘다
    { bool full = true; std::vector<Element> v; for (int i = 0; i < CH_COUNT; i++) { Element x{ck[i][0], ck[i][1], EK_LIGHT, {}, {}}; bool lit; if (!plane(i)) { full = false; continue; } sum(x.img, lit); if (r.dnCh) { x.raw = x.img; if (lit) filterImg(x.img, dm, la, ln, g); } v.push_back(std::move(x)); }
      if (full) { std::vector<Image3*> a, o; for (auto& x : v) { a.push_back(&x.img); if (r.dnCh) o.push_back(&x.raw); } fitSum(a, r.dnCh ? r.beauty : r.noisy); if (r.dnCh) fitSum(o, r.noisy); }
      for (auto& x : v) r.elems.push_back(std::move(x)); }
    if (plane(PL_SHADOW)) { // 그림자: 닿은 빛 ÷ 가리는 것이 없을 때의 빛. 1 = 그림자 없음
      Image3 s2; bool lit; sum(s2, lit); Image3 t[2]; for (int k = 0; k < 2; k++) { t[k].init(w, h); for (size_t p = 0; p < t[k].d.size(); p++) t[k].d[p] = s2.d[p / 3 * 3 + k]; }
      Element x{"shadow", "Shadow (white is lit)", EK_DATA, {}, {}}; x.img.init(w, h); auto ratio = [&] { parallelFor(h, 32, [&](int y) { for (size_t p = (size_t)y * w * 3; p < (size_t)(y + 1) * w * 3; p++) { float f = t[1].d[p]; x.img.d[p] = f * r.exposureMul > 1e-5f ? sat(t[0].d[p] / f) : 1; } }); };
      if (lit && ai) { std::string er; for (int k = 0; k < 2; k++) { Image3 z = t[k]; if (denoise(z, &la, &ln, true, g, er)) { for (auto& f : z.d) f = std::max(0.f, f); t[k] = std::move(z); } } } ratio(); r.elems.push_back(std::move(x)); }
    if (plane(PL_DIFCOLOR)) {
      Element x{"diffuse_color", "Diffuse Color", EK_DATA, {}, {}}; bool lit; sum(x.img, lit); if (lit && ai) { std::string er; Image3 z = x.img; if (denoise(z, &la, &ln, false, g, er)) { for (auto& f : z.d) f = sat(f); x.img = std::move(z); } } r.elems.push_back(std::move(x));
      if (s.set.elements & SGE_RAW) { if (s.set.elements & SGE_DIFFDIR) r.elems.push_back({"raw_light", "Raw Direct Light", EK_RAW, {}, {}}); if (s.set.elements & SGE_DIFFGI) r.elems.push_back({"raw_gi", "Raw Indirect Light (GI)", EK_RAW, {}, {}}); } }
    if (s.set.elements & SGE_LIGHTMIX) { int n = lgCount(s.set); r.groups = s.groups; r.lights.resize(n);
      for (int i = 0; i < n; i++) { bool lit; if (!b->fetchLight(i, q)) q.clear(); sum(r.lights[i], lit); if (lit && dnOn) filterImg(r.lights[i], dm, la, ln, g); }
      fitLights(r); }
    if (s.set.elements & SGE_ALBEDO) { Element e{"albedo", "Albedo", EK_DATA, {}}; ds(ai ? fa : al, false, false, e.img); r.elems.push_back(std::move(e)); }
    if (s.set.elements & SGE_NORMAL) { Element e{"normal", "Normal", EK_DATA, {}}; ds(nr, false, false, e.img); for (auto& x : e.img.d) x = x * .5f + .5f; r.elems.push_back(std::move(e)); }
    if (s.set.elements & (SGE_DEPTH | SGE_AO)) {
      b->fetch(LY_EXTRA, raw); Image3 d, a; d.init(W, H); a.init(W, H); float mn = 1e30f, mx = 0;
      for (size_t p = 0; p < raw.size(); p++) if (raw[p].z > 0) { float q = raw[p].y / raw[p].z; mn = std::min(mn, q); mx = std::max(mx, q); }
      { std::vector<float> v; for (size_t p = 0; p < raw.size(); p += 97) if (raw[p].z > 0) v.push_back(raw[p].y / raw[p].z); if (!v.empty()) { std::sort(v.begin(), v.end()); mx = std::min(mx, v[v.size() * 98 / 100] * 1.1f); } }
      parallelFor(H, 16, [&](int y) { for (int x = 0; x < W; x++) { size_t p = (size_t)y * W + x; float q = raw[p].z > 0 ? 1 - sat((raw[p].y / raw[p].z - mn) / fmax2(mx - mn, 1e-9f)) : 0, o = cnt[p] ? raw[p].x / cnt[p] : 1; for (int c = 0; c < 3; c++) { d.d[p * 3 + c] = q; a.d[p * 3 + c] = o; } } });
      if (s.set.elements & SGE_DEPTH) { Element e{"depth", "Depth (near is bright)", EK_DATA, {}}; ds(d, false, false, e.img); r.elems.push_back(std::move(e)); }
      if (s.set.elements & SGE_AO) { if (ai) { std::string er; Image3 c = a; if (denoise(c, &fa, &fn, false, g, er)) a = std::move(c); } Element e{"ao", "Ambient Occlusion", EK_DATA, {}}; ds(a, false, false, e.img); r.elems.push_back(std::move(e)); }
    }
    for (int m = 0; m < 2; m++) { // 물체·재질 ID를 덮은 비율과 함께 모은다(가장자리가 매끈한 마스크용)
      std::vector<uint2> ids; if (!(s.set.elements & (m ? SGE_MTLID : SGE_OBJID))) continue; b->fetchIds(m == 1, ids); auto& o = m ? r.mtl : r.obj; o.resize((size_t)w * h); const int nI = idSlots(ss); if (ids.size() != (size_t)w * h * nI) continue;
      parallelFor(h, 8, [&](int y) { for (int x = 0; x < w; x++) {
        uint2 q[8]; memcpy(q, &ids[((size_t)y * w + x) * nI], nI * sizeof(uint2)); double tot = 0; for (int k = 0; k < nI; k++) tot += q[k].y;   // 칸마다 (id + 1, 표본 수). 많이 덮은 것부터 넷을 남긴다
        IdPix P{}; for (int k = 0; k < 4 && tot > 0; k++) { int bst = k; for (int z = k + 1; z < nI; z++) if (q[z].y > q[bst].y) bst = z; std::swap(q[k], q[bst]); if (!q[k].y) break; P.id[k] = q[k].x - 1; P.w[k] = (float)(q[k].y / tot); }
        o[(size_t)y * w + x] = P; } });
    }
    for (auto& I : s.insts) r.objIds.push_back({I.nodeId + 1, I.objName});
  }
  tm[7] = secs(f0) - tm[5] - tm[6];
}
static void maskWho(const HScene& s, const HMask& m, int bit, Backend::MaskJob& j);
// 영역이나 선택된 물체만 렌더할 때: 새로 그릴 화소(s.area)와 계산할 타일을 정한다. 타일은 디노이즈가 경계 안쪽을 잘 다듬도록 8화소쯤 넓게 잡는다. 장면이 올라간 뒤에 부른다
static bool limitArea(Backend* b, HScene& s, int fw, int fh, int spp, std::vector<uint32_t>& tiles, std::string& err) {
  const int w = s.set.width, h = s.set.height, ss = std::max(1, s.set.superSample), tw = (s.k.W + 7) / 8, th = (s.k.H + 7) / 8; const int* R = s.set.region; const bool rect = R[2] > R[0] && R[3] > R[1]; const size_t n = (size_t)w * h;
  tiles.clear(); s.area.clear(); s.cover.clear(); s.glass = false; if (!rect && !s.onlyOn) return false; s.area.assign(n, 0); int q[4] = {0, 0, w, h}; if (rect) regionPx(R, fw, fh, w, h, q);
  if (!s.onlyOn) { for (int y = q[1]; y < q[3]; y++) memset(&s.area[(size_t)y * w + q[0]], 1, q[2] - q[0]); }
  else {
    Backend::MaskJob j; j.inst.assign(std::max<size_t>(1, s.insts.size()), 0); j.mtl.assign(std::max<size_t>(1, s.mats.size()), 0); j.w = w; j.h = h; j.ss = std::max(1, s.k.W / std::max(1, w)); j.n = 2; j.kind[0] = MK_OBJECT; j.kind[1] = MK_REFRACT; HMask m; m.ids = s.only; maskWho(s, m, 0, j); std::vector<float> acc;
    if (!b->maskBegin(j, err)) return true; for (int k = 0; k < spp; k += 8) b->maskPass(k, std::min(8, spp - k)); b->maskEnd(&acc); s.cover.assign(n, 0.f); size_t gl = 0;
    for (int y = q[1]; y < q[3]; y++) for (int x = q[0]; x < q[2]; x++) { size_t p = (size_t)y * w + x; float g = acc[p * 4 + 2]; gl += g > 0; s.cover[p] = std::min(1.f, (acc[p * 4] + g) / spp); } s.glass = gl > 0;
    const bool al = s.alsoW > 0 && s.alsoH > 0 && s.also.size() == (size_t)s.alsoW * s.alsoH;
    parallelFor(h, 16, [&](int y) { if (y < q[1] || y >= q[3]) return; for (int x = q[0]; x < q[2]; x++) { uint8_t v = al && s.also[(size_t)std::min(s.alsoH - 1, (int)((y + .5f) * s.alsoH / h)) * s.alsoW + std::min(s.alsoW - 1, (int)((x + .5f) * s.alsoW / w))];
      for (int J = std::max(0, y - 1); !v && J <= std::min(h - 1, y + 1); J++) for (int I = std::max(0, x - 1); I <= std::min(w - 1, x + 1); I++) if (s.cover[(size_t)J * w + I] > 0) { v = 1; break; } s.area[(size_t)y * w + x] = v; } }); }
  std::vector<uint8_t> t((size_t)tw * th, 0); for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) if (s.area[(size_t)y * w + x]) { int a = x * ss / 8, c = y * ss / 8, a1 = std::min(tw - 1, (x * ss + ss - 1) / 8), c1 = std::min(th - 1, (y * ss + ss - 1) / 8); t[(size_t)c * tw + a] = t[(size_t)c * tw + a1] = t[(size_t)c1 * tw + a] = t[(size_t)c1 * tw + a1] = 1; }
  for (int y = 0; y < th; y++) for (int x = 0; x < tw; x++) { bool v = false; for (int J = std::max(0, y - ss); !v && J <= std::min(th - 1, y + ss); J++) for (int I = std::max(0, x - ss); I <= std::min(tw - 1, x + ss); I++) if (t[(size_t)J * tw + I]) { v = true; break; } if (v) tiles.push_back(y * tw + x); }
  return true; }
bool Engine::render(HScene& s, const RenderCallbacks& cb, RenderResult& r, std::string& err) {
  std::lock_guard<std::mutex> lock(mtx); auto t0 = Clock::now(); std::string note; Backend* b = pick(s.set.device, note); if (!note.empty()) sgLog("%s", note.c_str());
  auto st = [&](float p, int spp, float nz, const char* m) { if (cb.status) cb.status({p, spp, nz, secs(t0), m}); };
  auto stop = [&] { return cb.cancel && cb.cancel->load(); }; auto fin = [&] { return cb.finishNow && cb.finishNow->load(); };
  st(0, 0, 100, "Uploading scene");
  // 자동 노출: 작은 크기로 먼저 계산해 밝기의 로그 평균을 중간 회색에 맞춘다
  if (s.cam.exposureMul <= 0) {
    autoExpose(b, s);
    if (cb.exposure) cb.exposure(s.cam.exposureMul);
  }
  setGains(s, cb, &r.gain0);
  // 애니메이션용 GI 저장소(GiStore). 모으는 렌더(giMode 1)는 그림을 만들지 않고 표만 채운다. 쓰는 렌더(2)는 표가 없으면 평소처럼 계산한다
  int gm = s.set.giMode; if (gm == 2 && (gi.id != s.set.giId || gi.tab.empty() || gi.cell <= 0)) { sgLog("The GI for this animation has not been calculated. This frame is rendered without it"); gm = 0; }
  if (gm == 3 && (s.set.interactive || s.set.mtlPreview)) gm = 0;   /* 실시간과 재질 미리보기에서는 쓰지 않는다 */
  const bool still = gm == 3; if (still) { gm = 1; gi = GiStore(); }   /* 정지 그림(giMode 3): 이 렌더 안에서 먼저 모으고 바로 쓴다. 저장소는 렌더마다 새로 만든다 */
  const bool onDev = still && b->isGpu(); const size_t gcN = size_t(1) << ((s.k.useGain || lgCount(s.set)) ? 24 : 23);
  const bool tlog = getenv("SKYGI_TLOG") != nullptr; auto tp = [&](const char* m) { if (tlog) sgLog("TLOG %.3f %s", secs(t0), m); }; tp("start");   /* 점검용: 준비가 어디서 오래 걸리는지 적는다 */
  if (gm == 1 && (gi.id != s.set.giId || gi.tab.empty())) { gi = GiStore(); gi.id = s.set.giId; if (!onDev) gi.tab.assign(gcN, KGc{0, 0, 0, 0});   /* 128MB, 조명 그룹을 따로 모으면 256MB. 칸의 자리는 번호의 다른 절반으로 정해서 나중에 늘릴 수 없다 */ }
  s.k.gcMode = 0; if (gm) s.k.feat = sgFeatTier(s.k.feat | FT_GC); b->gcSet(0, nullptr); s.k.cpMode = 0; if (s.k.caustics == 2) s.k.caustics = 0; b->gcSet(1, nullptr);
  if (!b->load(s, err)) {
    bool ok = false;
    if (b->isGpu()) {
      while (!ok && s.set.numGroups > 8) { s.capGroups(std::max(8, s.set.numGroups / 2)); sgLog("%s. Keeping %d separate lights", err.c_str(), s.set.numGroups - 1); setGains(s, cb, &r.gain0); ok = b->load(s, err); }
      if (!ok && s.set.superSample > 1) {
        sgLog("%s. Retrying without supersampling", err.c_str());
        s.set.superSample = 1; s.k.W = s.set.width; s.k.H = s.set.height; s.set.noiseLimit *= .5f; std::string e2; ok = b->load(s, e2); if (!ok) err = e2;
      }
      if (!ok && s.set.device != 1) {
        sgLog("GPU failed (%s). Rendering on CPU", err.c_str()); gpuLost(s); b = cpu.get(); ok = b->load(s, err);
      }
    }
    if (!ok) return false;
  }
  tp("scene uploaded");
  // 보이는 면까지 거리의 가운데 값(장면 단위). 칸 크기를 정할 때 쓴다. 한 번 그려 보고 필름은 다시 비운다
  float um = std::max(s.set.unitMeters, 1e-9f), md = -1;
  auto medDepth = [&]() -> float { if (md >= 0) return md; b->pass(nullptr, 1); std::vector<float4> ex; std::vector<float> dv; if (b->fetch(LY_EXTRA, ex)) for (size_t i = 0; i < ex.size(); i += 7) if (ex[i].z > 0) dv.push_back(ex[i].y / ex[i].z); b->resetFilm(); md = 0; if (!dv.empty()) { std::nth_element(dv.begin(), dv.begin() + dv.size() / 2, dv.end()); md = dv[dv.size() / 2]; } return md; };
  const int nG = (s.k.useGain || lgCount(s.set)) ? std::max(1, std::min(s.set.numGroups, (int)SG_MAXG)) : 1;
  // 빠른 caustics: 광자를 쏘아 모은 뒤(그림 없음) 렌더에서 쓴다. 애니메이션(GI 저장소)에서는 한 번 모은 것을 모든 프레임이 쓴다
  GiStore& cs = gm ? gi : cst; if (!gm) { cst.cp.clear(); cst.cpScale = 0; }
  if (s.wantCp) {
    if (cs.cp.empty() || cs.cpScale <= 0) {
      auto tc = Clock::now(); const int per = b->isGpu() ? 4 : 1; double N = std::max(1., (double)(s.set.causticsM > 0 ? s.set.causticsM : 16.f)) * 1e6, pp = (double)s.k.W * s.k.H; int passes = (int)std::max(1., std::ceil(N / (pp * per))); N = passes * pp * per;
      // 칸 크기: 화면의 두 화소쯤. 광자가 칸마다 넉넉히 모이도록 caustics 면이 넓으면 키운다
      float c = std::max(medDepth() * .0012f, (float)std::sqrt(100. * s.cpArea / N)); c = std::max(.0005f / um, std::min(.2f / um, c)); if (!(c > 0)) c = .005f / um;
      cs.cp.assign(size_t(1) << 22, KGc{0, 0, 0, 0}); cs.cpCell = c; s.k.caustics = 2; s.k.cpMode = 1; s.k.cpInv = 1 / c; s.k.cpG = nG; s.k.cpN = (int)s.ctri.size(); b->gcSet(1, &cs.cp);
      for (int i = 0; i < passes; i++) { if (stop()) { b->gcSet(1, nullptr); cs.cp.clear(); s.k.cpMode = 0; s.k.caustics = 0; err = "Canceled"; return false; } s.k.cpPass = i; b->updateCamera(s); b->pass(nullptr, per); st((float)(i + 1) / passes, 0, 0, "Calculating caustics"); }
      b->gcGet(1, cs.cp); cs.cpScale = (float)(s.cpArea / (N * (double)c * c)); size_t used = 0; for (auto& e : cs.cp) used += e.key != 0;
      if (used > cs.cp.size() * 7 / 10) sgLog("The caustics storage is almost full. Some caustics are missing");
      sgLog("Caustics: %.0f million photons, cell %.1f mm, %.0f thousand cells, %.1f s", N / 1e6, c * um * 1000, used / 1000., secs(tc)); }
    s.k.caustics = 2; s.k.cpMode = 2; s.k.cpInv = 1 / cs.cpCell; s.k.cpScale = cs.cpScale; s.k.cpMinN = 6; s.k.cpG = nG; s.k.cpN = (int)s.ctri.size(); b->gcSet(1, &cs.cp); b->updateCamera(s);
  }
  if (gm) {
    if (gi.cell <= 0) {   // 칸 크기: 카메라에서 보이는 면까지 거리의 가운데 값에 맞춘다(방 안에서는 몇 cm, 넓은 바깥에서는 수십 cm)
      float c = s.set.giCell; if (c <= 0) { c = medDepth() * .012f; if (!(c > 0)) c = .05f / um; c = std::max(.02f / um, std::min(1.f / um, c)); }
      gi.cell = c; sgLog("GI cell size %.1f cm", c * um * 100); }
    s.k.gcMode = gm; s.k.gcMask = (uint32_t)(onDev ? gcN : gi.tab.size()) - 1; tp("cell size"); s.k.gcInv = 1 / gi.cell; s.k.gcMinD = gi.cell * 1.5f; s.k.gcMinN = 12; s.k.gcG = nG;
    int f0 = s.k.frame; if (gm == 1) s.k.frame = f0 + 7919 * (gi.frames + 1); if (onDev) b->gcNew(0, gcN); else b->gcSet(0, &gi.tab); b->updateCamera(s); s.k.frame = f0; tp("table ready");
    if (gm == 1) {
      int n = s.set.giSpp > 0 ? s.set.giSpp : 16, done = 0;
      /* 조명 표본 나누기: 발광 물체·조명과 하늘·해가 함께 있으면 조명 고르는 난수를 둘 사이에 6:4로 나눠 쓴다. 창으로 드는 하늘빛이 거의 전부인 방에서는 60%를 버리고, 조명만 밝은 방에서는 40%를 버린다. 모으는 그림은 어차피 버리니 여기서 세 가지 몫을 4표본씩 그려 보고 노이즈가 가장 적은 것을 쓴다 */
      { const float pl0 = s.k.pLocal, ps0 = s.k.pSun, pe0 = s.k.pEnv, tryA[3] = {.15f, pl0, .85f}; double tryE[3] = {}, tryT[3] = {}; int pick = 1; const bool on = still && n >= 16 && pl0 > 0 && ps0 + pe0 > 0 && !getenv("SKYGI_PLOCAL");
        auto share = [&](float a, int k) { float q = (1 - a) / (ps0 + pe0); s.k.pLocal = a; s.k.pSun = ps0 * q; s.k.pEnv = pe0 * q; s.k.frame = f0 + 7919 * (gi.frames + 1) + 104729 * k; b->updateCamera(s); s.k.frame = f0; };
        /* 노이즈는 2표본 그림 둘을 8x8 칸의 평균으로 견줘서 잰다. 화소마다 재는 tileError는 4표본에서는 어느 쪽이든 95%쯤으로 차 버려 차이가 보이지 않는다 */
        const int ss = std::max(1, s.set.superSample), pw = s.k.W / ss, ph = s.k.H / ss; std::vector<float4> pv; std::vector<float> h1;
        for (int k = 0; on && k < 3; k++) { share(tryA[k], k + 1); b->resetFilm(); auto tk = Clock::now();
          for (int half = 0; half < 2; half++) { for (int i = 0; i < 2; i += b->isGpu() ? 2 : 1) { if (stop()) { if (!onDev) b->gcGet(0, gi.tab); b->gcSet(0, nullptr); err = "Canceled"; return false; } b->pass(nullptr, b->isGpu() ? 2 : 1); }
            b->preview(pv, nullptr, nullptr); if (pv.size() != (size_t)pw * ph) break; if (!half) { h1.resize(pv.size()); for (size_t i = 0; i < pv.size(); i++) h1[i] = lum(V(pv[i].x, pv[i].y, pv[i].z)); continue; }
            double all = 0; for (auto& q : pv) { float l = lum(V(q.x, q.y, q.z)); if (std::isfinite(l)) all += l; } const double eps = .02 * all / std::max<size_t>(1, pv.size()) + 1e-12; double e = 0; int nb = 0;
            for (int by = 0; by + 8 <= ph; by += 8) for (int bx = 0; bx + 8 <= pw; bx += 8) { double a = 0, t = 0; for (int y = by; y < by + 8; y++) for (int x = bx; x < bx + 8; x++) { size_t p = (size_t)y * pw + x; a += h1[p]; t += lum(V(pv[p].x, pv[p].y, pv[p].z)); } a /= 64; t /= 64; if (!std::isfinite(a) || !std::isfinite(t)) continue; double d = 2 * (a - t), r = d * d / ((t + eps) * (t + eps)); e += std::min(4., r); nb++; }
            tryE[k] = nb ? sqrt(e / nb) : 0; tryT[k] = secs(tk); }
          done += 4; st((float)done / n, done, 0, "Calculating GI"); }
        if (on && tryE[0] > 0 && tryE[1] > 0 && tryE[2] > 0) { auto cost = [&](int k) { return tryE[k] * tryE[k] * std::max(tryT[k], 1e-4); };   /* 같은 노이즈에 닿는 시간에 비례한다. 하늘 쪽 표본은 유리를 지나느라 더 느려서 노이즈만 견주면 손해인 쪽을 고를 수 있다 */ if (cost(0) < cost(1) * .92) pick = 0; if (cost(2) < cost(pick) * (pick == 1 ? .96 : 1.)) pick = 2;   /* 조명 쪽은 조금만 나아도 옮긴다: 넷으로 자른 노이즈라 차이가 실제보다 작게 나온다. 조명 551개인 예식장에서 85%가 42% 이득인데도 .92에 걸려 60%에 머물렀다 */ share(tryA[pick], 4); sgLog("Light samples: %.0f%% to lights and glowing objects (noise and time for 4 samples: %.1f%% %.2f s at 15%%, %.1f%% %.2f s at %.0f%%, %.1f%% %.2f s at 85%%)", tryA[pick] * 100, tryE[0] * 100, tryT[0], tryE[1] * 100, tryT[1], pl0 * 100, tryE[2] * 100, tryT[2]); } else if (on) share(pl0, 4); } tp("light shares");
      while (done < n) { if (stop()) { if (!onDev) b->gcGet(0, gi.tab); b->gcSet(0, nullptr); err = "Canceled"; return false; } int c = std::min(n - done, b->isGpu() ? 4 : 1); b->pass(nullptr, c); done += c; st((float)done / n, done, 0, "Calculating GI"); }
      tp("gathered"); size_t used = 0; if (onDev) used = b->gcUsed(0); else { b->gcGet(0, gi.tab); b->gcSet(0, nullptr); for (auto& e : gi.tab) used += e.key != 0; } b->gcSet(1, nullptr); gi.frames++; tp("table counted");
      if (used > gcN * 7 / 10) sgLog("The GI storage is almost full. Parts of the scene are calculated without it");
      if (still) { sgLog("GI cache: %.0f thousand cells, %.1f s", used / 1000., secs(t0)); gi.id = -1; gm = 2; b->resetFilm(); s.k.gcMode = 2; if (!onDev) b->gcSet(0, &gi.tab); if (s.wantCp) b->gcSet(1, &cs.cp); b->updateCamera(s); tp("table in use"); }   /* 모은 것을 바로 쓴다 */
      else {
      sgLog("GI: view %d added, %.0f thousand cells, %.1f s", gi.frames, used / 1000., secs(t0)); r.w = r.h = 0; r.spp = n; r.seconds = secs(t0); st(1, n, 0, "Done"); return true; } }
  }
  sgLog("Device: %s, meshes %zu, instances %zu, lights %zu, setup %.2f s", b->name().c_str(), s.meshes.size(), s.insts.size(), s.lights.size(), secs(t0));
  g_gpuFree = -1; { size_t mf = 0, mt = 0; if (b->memInfo(mf, mt)) { g_gpuFree = (long long)mf; sgLog("GPU memory: %.1f GB free of %.1f GB", mf / 1073741824., mt / 1073741824.); if (mf < (size_t(1) << 30)) sgLog("GPU memory is almost full. If the render is slow, lower the resolution, turn off Supersampling or close other programs that use the graphics card"); } }

  const int W = s.k.W, H = s.k.H, ss = std::max(1, s.set.superSample), w = s.set.width, h = s.set.height, tw = (W + 7) / 8, th = (H + 7) / 8;
  std::vector<uint32_t> region, act; bool useList = false;
  { std::string e2; useList = limitArea(b, s, w, h, 64, region, e2); if (!e2.empty()) { err = e2; return false; } act = region; }
  if (useList && region.empty()) { err = s.onlyOn ? "The selected objects are not visible in this view" : "The render region is empty"; return false; }
  int spp = 0, nextChk = 12, maxSpp = s.set.maxSpp > 0 ? s.set.maxSpp : 1 << 20; float noise = 100; double perSpp = 0, tPrev = -1e9;
  std::vector<float> te; std::vector<float4> pv, pa, pn; auto tr = Clock::now(); int dm = s.set.denoise; bool dnOn = dm != 0, ai = dm == 2;
  double tm[8] = {}, pvCost = 0; int nPv = 0; bool pvDn = gpuFits((size_t)w * h * 36); if (!pvDn && ai && b->isGpu() && cb.preview && cb.denoisePreview) sgLog("GPU memory is low. The preview is shown without denoising");   // 어디에 시간이 들었는지: 0 계산, 1 노이즈 측정, 2 미리보기 내려받기, 3 미리보기 디노이즈, 4 미리보기 보여 주기, 5 층 모으기, 6 디노이즈, 7 채널
  while (spp < maxSpp) {
    if (stop()) { r.cancelled = true; break; }
    if (fin()) break;
    if (s.set.timeLimit > 0 && secs(tr) > s.set.timeLimit && spp >= 1) break;
    float frac = useList ? (float)act.size() / (tw * th) : 1; double tgt = b->isGpu() ? .12 : .4;
    int n = perSpp > 0 ? (int)std::max(1., std::min(64., tgt / std::max(perSpp * frac, 1e-6))) : 1; n = std::min({n, maxSpp - spp, std::max(1, nextChk - spp)});
    auto a = Clock::now(); b->pass(useList ? &act : nullptr, n); tm[0] += secs(a); double dt = secs(a) / n / std::max(frac, .01f); perSpp = perSpp > 0 ? perSpp * .5 + dt * .5 : dt; spp += n;
    if (spp >= nextChk) { // 노이즈 측정과 적응 표본
      nextChk = spp + std::max(8, spp / 4); { auto c0 = Clock::now(); b->tileError(te); tm[1] += secs(c0); } double e = 0; size_t c = 0; float lim = s.set.noiseLimit * .01f;
      auto all = [&](auto f) { if (!region.empty()) for (auto t : region) f(t); else for (uint32_t t = 0; t < te.size(); t++) f(t); };
      all([&](uint32_t t) { e += te[t]; c++; }); noise = c ? (float)(e / c * 100) : 0;
      if (s.set.noiseLimit > 0 && noise <= s.set.noiseLimit * (spp >= 32 ? 1.f : .4f)) break; // 표본이 적을 때는 드문 밝은 점을 놓치므로 더 엄격하게 본다
      if (s.set.adaptive && spp >= 24) {
        float lo = s.set.noiseLimit > 0 ? lim * .5f : (float)(e / std::max<size_t>(c, 1)) * .35f; std::vector<uint32_t> nw;
        all([&](uint32_t t) {
          int x = t % tw, y = t / tw; float m = te[t];
          for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) { int X = x + i, Y = y + j; if (X >= 0 && Y >= 0 && X < tw && Y < th) m = std::max(m, te[(size_t)Y * tw + X] * .7f); }
          if (m > lo) nw.push_back(t); });
        if (nw.empty()) break;
        act.swap(nw); useList = !region.empty() || act.size() < (size_t)tw * th * 19 / 20;   // 거의 모든 타일이 남아 있으면 목록 없이 통째로 계산한다. 목록으로 돌리면 같은 표본 수에 10%쯤 더 걸린다(room0 9.1초 → 8.1초)
      }
    }
    if (cb.preview && secs(tr) - tPrev > std::max(cb.previewInterval, pvCost * 8)) {   // 미리보기에 드는 시간이 전체의 1/9을 넘지 않게 한다. 큰 그림은 내려받기와 디노이즈가 오래 걸린다
      bool dp = ai && cb.denoisePreview && b->isGpu() && pvDn; auto p0 = Clock::now();
      b->preview(pv, dp ? &pa : nullptr, dp ? &pn : nullptr); tm[2] += secs(p0); nPv++; auto p1 = Clock::now();
      if (dp) {
        Image3 c, A, N; auto cp = [&](Image3& o, const std::vector<float4>& v) { o.init(w, h); parallelFor(h, 16, [&](int y) { for (int x = 0; x < w; x++) { size_t p = (size_t)y * w + x; o.d[p * 3] = v[p].x; o.d[p * 3 + 1] = v[p].y; o.d[p * 3 + 2] = v[p].z; } }); };
        cp(c, pv); cp(A, pa); cp(N, pn); std::string e;
        if (runOidn(oidnDev(true), c.d.data(), c.d.data(), A.d.data(), N.d.data(), w, h, true, 0, false, e)) { float k = s.set.denoiseAmount; parallelFor(h, 32, [&](int y) { for (size_t p = (size_t)y * w; p < (size_t)(y + 1) * w; p++) { pv[p].x = mix(pv[p].x, c.d[p * 3], k); pv[p].y = mix(pv[p].y, c.d[p * 3 + 1], k); pv[p].z = mix(pv[p].z, c.d[p * 3 + 2], k); } }); }
        else { pvDn = false; sgLog("Preview denoise failed (%s). The preview is shown without denoising", e.c_str()); }
      }
      tm[3] += secs(p1); auto p2 = Clock::now(); cb.preview(w, h, pv); tm[4] += secs(p2); pvCost = secs(p0); tPrev = secs(tr);
    }
    float pg = (float)spp / maxSpp; if (s.set.timeLimit > 0) pg = std::max(pg, (float)(secs(tr) / s.set.timeLimit)); if (s.set.noiseLimit > 0 && noise < 99) pg = std::max(pg, (s.set.noiseLimit * s.set.noiseLimit) / (noise * noise));
    st(std::min(pg, .97f), spp, noise, "Rendering");
  }
  if (spp < 1) { err = "Canceled"; return false; }
  double tRender = secs(tr); if (noise > 99) { b->tileError(te); double e = 0; size_t c = 0; if (!region.empty()) for (auto t : region) { e += te[t]; c++; } else for (float x : te) { e += x; c++; } noise = c ? (float)(e / c * 100) : 0; }
  st(.97f, spp, noise, dnOn ? "Denoising and preparing channels" : "Preparing channels");
  if (ai && b->isGpu() && !gpuFits((size_t)W * H * 36)) sgLog("GPU memory is low. Denoising on the CPU, which is slower");

  finish(b, s, r, spp, noise, !(cb.abort && cb.abort->load()), tm);
  r.seconds = secs(t0); st(1, spp, noise, "Done"); sgLog("Done: %d spp, noise %.1f%%, render %.2f s, total %.2f s", spp, noise, tRender, r.seconds);
  sgLog("Time: sampling %.2f s, noise checks %.2f s, previews %d (fetch %.2f s, denoise %.2f s, show %.2f s), other %.2f s, finish %.2f s (layers %.2f s, denoise %.2f s, channels %.2f s)", tm[0], tm[1], nPv, tm[2], tm[3], tm[4], tRender - tm[0] - tm[1] - tm[2] - tm[3] - tm[4], tm[5] + tm[6] + tm[7], tm[5], tm[6], tm[7]); { std::string q = b->stat(); if (!q.empty()) sgLog("Stat %s", q.c_str()); }
  return true;
}

// ---------------------------------------------------------------- 마스크 레이어
static void maskWho(const HScene& s, const HMask& m, int bit, Backend::MaskJob& j) {
  std::vector<uint8_t> in; if (m.kind) { for (int i : m.ids) if (i >= 0 && i < (int)s.mats.size()) j.mtl[i] |= 1u << bit; return; }
  for (int i : m.ids) if (i >= 0) { if (i >= (int)in.size()) in.resize(i + 1); in[i] = 1; } for (size_t i = 0; i < s.insts.size(); i++) { int n = s.insts[i].nodeId; if (s.insts[i].light < 0 && n >= 0 && n < (int)in.size() && in[n]) j.inst[i] |= 1u << bit; } }
bool Engine::masks(HScene& s, const RenderResult& r, std::vector<HMask>& ms, const RenderCallbacks& cb, bool loaded, std::string& err) {
  std::vector<std::pair<int, int>> todo; for (int i = 0; i < (int)ms.size(); i++) if (ms[i].pending()) for (int k = 0; k < 3; k++) if ((ms[i].fx & (MFX_SHADOW << k)) && !ms[i].img[k]) todo.push_back({i, k}); if (todo.empty()) return true; if (!r.w || r.alpha.size() != (size_t)r.w * r.h) { err = "No render result yet"; return false; }
  std::lock_guard<std::mutex> lock(mtx); auto t0 = Clock::now(); std::string note; Backend* b = pick(s.set.device, note); if (!loaded && !b->load(s, err)) return false; const int w = r.w, h = r.h, N = b->isGpu() ? 128 : 48; size_t n = (size_t)w * h; int cap = MASK_CH, ss = std::max(1, s.k.W / std::max(1, w));
  for (size_t at = 0; at < todo.size();) {
    if (cb.cancel && cb.cancel->load()) { err = "Canceled"; return false; } Backend::MaskJob j; j.inst.assign(std::max<size_t>(1, s.insts.size()), 0); j.mtl.assign(std::max<size_t>(1, s.mats.size()), 0); j.w = w; j.h = h; j.ss = ss; std::vector<int> ly; size_t e = std::min(todo.size(), at + cap);
    for (size_t q = at; q < e; q++) { int m = todo[q].first, l = (int)(std::find(ly.begin(), ly.end(), m) - ly.begin()); if (l == (int)ly.size()) { ly.push_back(m); maskWho(s, ms[m], l, j); } j.layer[j.n] = l; j.kind[j.n++] = todo[q].second; }
    if (!b->maskBegin(j, err)) { if (cap > 1) { cap /= 2; err.clear(); continue; } return false; }
    for (int k = 0; k < N; k += 8) { if (cb.cancel && cb.cancel->load()) break; b->maskPass(k, std::min(8, N - k)); if (cb.status) cb.status({std::min(.999f, (at + (e - at) * (k + 8.f) / N) / todo.size()), r.spp, r.noise, secs(t0), "Rendering masks"}); }
    std::vector<float> acc; b->maskEnd(&acc); if (cb.cancel && cb.cancel->load()) { err = "Canceled"; return false; }
    for (int c = 0; c < j.n; c++) { HMask& M = ms[todo[at + c].first]; const int kd = todo[at + c].second; auto out = std::make_shared<std::vector<uint8_t>>(n); std::vector<float> v(n); const float* A = acc.data();
      if (kd == MK_SHADOW) {
        double t = 0; size_t z = 0; for (size_t p = 0; p < n; p++) { float u = A[(p * j.n + c) * 2 + 1]; if (u > 0) { t += u; z++; } } float eps = z ? (float)(t / z) * .01f : 1; for (size_t p = 0; p < n; p++) { const float* q = A + (p * j.n + c) * 2; v[p] = sat(q[0] / (q[1] + eps)); }
        if (r.auxA.w == w && r.auxN.w == w && !r.auxA.empty()) { Image3 q; q.init(w, h); for (size_t p = 0; p < n; p++) q.d[p * 3] = q.d[p * 3 + 1] = q.d[p * 3 + 2] = v[p]; std::string er; if (denoise(q, &r.auxA, &r.auxN, false, b->isGpu(), er)) for (size_t p = 0; p < n; p++) v[p] = sat(q.d[p * 3]); }
        std::vector<float> own; HMask o = M; o.fx = MFX_OBJECT; maskImage(r, o, own); for (size_t p = 0; p < n; p++) v[p] = sat((v[p] - .03f) / .97f) * sat(r.alpha[p] - own[p]); } // 아주 옅은 그림자는 검정으로 두고, 물체와 배경 자리는 뺀다
      else for (size_t p = 0; p < n; p++) v[p] = sat(A[(p * j.n + c) * 2] / N);
      for (size_t p = 0; p < n; p++) (*out)[p] = (uint8_t)(v[p] * 255 + .5f); M.img[kd] = out; }
    at = e; }
  sgLog("Masks: %d images, %.2f s", (int)todo.size(), secs(t0)); return true;
}

void Engine::gpuLost(HScene& s) { gpu.reset(); for (auto& m : s.meshes) m->gpu.reset(); for (auto& m : s.images) m->gpu.reset(); if (!cpu) cpu = makeCpuBackend(); }
// ---------------------------------------------------------------- 실시간 렌더
bool Engine::live(const std::function<int(std::shared_ptr<HScene>&, SgCamera&)>& poll, const RenderCallbacks& cb, const std::function<int()>& maxSide, std::string& err) {
  std::lock_guard<std::mutex> lock(mtx); std::shared_ptr<HScene> s, ns; SgCamera nc{}; Backend* b = nullptr; int spp = 0, w = 0, h = 0, fw = 0, fh = 0, lastSide = -1; double perSpp = 0, tShow = 0; float noise = 100, gain = 0, want = 0; bool idle = false, rg = false; std::vector<v3> g0; v3 one = V(1); std::vector<uint32_t> tiles; std::vector<float> te; std::vector<float4> pv, pa, pn; auto tr = Clock::now();
  // 조명 믹스: 조명마다 따로 모아 두고 최종 합계에만 곱한다. 켜고 끄거나 밝기를 바꾸면 다시 렌더하지 않고 합계를 다시 만든다. 조명이 하나뿐이면 믹스 없이 모으고 보일 때 곱한다(one)
  auto mixNow = [&] { setGains(*s, cb, &g0); one = V(1); if (s->groups.size() == 1 && cb.gains) { auto q = cb.gains(s->groups); if (!q.empty()) one = q[0]; } };
  auto stop = [&] { return cb.cancel && cb.cancel->load(); }; auto show = [&](const char* m) { if (cb.status) cb.status({std::min(1.f, spp / 1024.f), spp, noise, secs(tr), m}); };
  while (!stop()) {
    int k = poll(ns, nc), side = maxSide(); if (s && side != lastSide && k < 2) { ns = s; k = 2; }
    if (k == 2) {
      auto t0 = Clock::now(); bool same = ns == s; s = ns; ns.reset(); lastSide = side; if (!same) { if (s->live0[0] > 0) { s->set.width = s->live0[0]; s->set.height = s->live0[1]; s->set.superSample = s->live0[2]; s->set.elements = s->live0[3]; } fw = s->set.width; fh = s->set.height; s->live0[0] = fw; s->live0[1] = fh; s->live0[2] = s->set.superSample; s->live0[3] = s->set.elements; } auto& t = s->set; float q = std::min(1.f, side / (float)std::max(fw, fh)); t.width = std::max(16, (int)(fw * q + .5f)); t.height = std::max(16, (int)(fh * q + .5f)); t.superSample = 1; t.elements = 0; t.mtlPreview = 0; int mixEl = t.numGroups > 1 ? SGE_LIGHTMIX : 0;
      if (same && want > 0) s->cam.exposureMul = -want; s->k_dirty(); s->k.cam = s->cam; want = s->cam.exposureMul <= 0 ? std::max(-s->cam.exposureMul, 1e-6f) : 0; std::string note; b = pick(t.device, note); { size_t fr = 0, tot = 0; if (mixEl && b->memInfo(fr, tot) && (size_t)t.numGroups * t.width * t.height * 12 > fr / 4) { mixEl = 0; sgLog("GPU memory is low. Real-time renders again when a light is changed"); } } if (!note.empty()) { static bool said = false; if (!said) sgLog("%s", note.c_str()); said = true; }
      if (want > 0) { if (gain <= 0) { autoExpose(b, *s); gain = s->cam.exposureMul / want; } else { s->cam.exposureMul = s->k.cam.exposureMul = gain * want; s->k.clampMax = t.clampIndirect > 0 ? t.clampIndirect / s->cam.exposureMul : 0; } } else gain = 0;
      t.elements = mixEl; mixNow(); bool up = b->load(*s, err); if (!up && b->isGpu() && t.elements) { t.elements = 0; sgLog("%s. Real-time renders again when a light is changed", err.c_str()); up = b->load(*s, err); if (up) err.clear(); } if (!up) { if (!b->isGpu() || t.device == 1) return false; sgLog("GPU failed (%s). Rendering on CPU", err.c_str()); gpuLost(*s); b = cpu.get(); if (!b->load(*s, err)) return false; err.clear(); }
      w = t.width; h = t.height; { std::string e2; rg = limitArea(b, *s, fw, fh, 16, tiles, e2); }
      if (secs(t0) > .5) sgLog("Real-time scene update: %.2f s", secs(t0)); }
    else if (k == 1 && s) { float e = s->cam.exposureMul; s->cam = nc; want = nc.exposureMul <= 0 ? std::max(-nc.exposureMul, 1e-6f) : 0; if (want > 0) s->cam.exposureMul = gain > 0 ? gain * want : e; s->k.cam = s->cam; s->k.clampMax = s->set.clampIndirect > 0 ? s->set.clampIndirect / s->cam.exposureMul : 0; b->updateCamera(*s); if (s->onlyOn) { std::string e2; limitArea(b, *s, fw, fh, 16, tiles, e2); } }
    else if (k == 3 && s) { mixNow(); if (s->groups.size() == 1 || b->regain(*s)) { k = 0; if (spp >= 2) { b->tileError(te); double e = 0; size_t c = 0; if (rg) for (auto t : tiles) { e += te[t]; c++; } else for (float x : te) { e += x; c++; } noise = c ? (float)(e / c * 100) : 0; } idle = false; tShow = -1; } else b->updateCamera(*s); }
    if (k) { spp = 0; noise = 100; idle = false; tr = Clock::now(); tShow = -1; }
    if (!s || idle) { std::this_thread::sleep_for(std::chrono::milliseconds(8)); continue; }
    double tgt = spp < 8 ? .02 : spp < 64 ? .04 : .08; int n = perSpp > 0 ? (int)std::max(1., std::min(32., tgt / perSpp)) : 1; auto a = Clock::now(); b->pass(rg ? &tiles : nullptr, n); double dt = secs(a) / n; perSpp = perSpp > 0 ? perSpp * .6 + dt * .4 : dt; bool first = spp == 0; spp += n;
    if (spp >= 16 && (spp - n) / 64 != spp / 64) { b->tileError(te); double e = 0; size_t c = 0; if (rg) for (auto t : tiles) { e += te[t]; c++; } else for (float x : te) { e += x; c++; } noise = c ? (float)(e / c * 100) : 0; }
    if (spp >= 4096 || (spp >= 128 && noise < 1)) idle = true;
    double now = secs(tr), gap = now < 1 ? .06 : now < 5 ? .15 : .35; if (!first && !idle && now - tShow < gap) continue;
    bool dp = s->set.denoise == 2 && cb.denoisePreview && b->isGpu(); b->preview(pv, dp ? &pa : nullptr, dp ? &pn : nullptr);
    if (want > 0 && spp >= 4 && !rg /* 영역만 렌더할 때 밝기가 달라지면 둘레의 그림과 어긋난다 */ && !s->k.useGain && !s->k.bgOverride /* 따로 정한 배경은 노출을 바꾸지 않는다 */) { std::vector<float> l; for (size_t i = 0; i < pv.size(); i += 7) { float y = .2126f * pv[i].x + .7152f * pv[i].y + .0722f * pv[i].z; if (y > 1e-9f && std::isfinite(y)) l.push_back(y); } float g = logAvgGain(l); if (g > 0) { g = std::max(1e-9f, std::min(1e9f, g)); gain = gain > 0 ? exp(log(gain) * .6f + log(g) * .4f) : g; s->cam.exposureMul = gain * want; } } // 화면을 옮기면 밝기도 부드럽게 따라간다
    if (dp) { Image3 c, A, N; auto cp = [&](Image3& o, const std::vector<float4>& v) { o.init(w, h); parallelFor(h, 32, [&](int y) { for (int x = 0; x < w; x++) { size_t p = (size_t)y * w + x; o.d[p * 3] = v[p].x; o.d[p * 3 + 1] = v[p].y; o.d[p * 3 + 2] = v[p].z; } }); }; cp(c, pv); cp(A, pa); cp(N, pn); std::string e; if (runOidn(oidnDev(true), c.d.data(), c.d.data(), A.d.data(), N.d.data(), w, h, true, 0, false, e)) { float m = s->set.denoiseAmount; for (size_t p = 0; p < pv.size(); p++) { pv[p].x = mix(pv[p].x, c.d[p * 3], m); pv[p].y = mix(pv[p].y, c.d[p * 3 + 1], m); pv[p].z = mix(pv[p].z, c.d[p * 3 + 2], m); } } }
    if (one.x != 1 || one.y != 1 || one.z != 1) for (auto& q : pv) { q.x *= one.x; q.y *= one.y; q.z *= one.z; }
    if (cb.exposure) cb.exposure(s->cam.exposureMul); if (cb.preview) cb.preview(w, h, pv); tShow = secs(tr); show(idle ? "Real-time (converged)" : "Real-time"); }
  if (s && b && spp > 0 && cb.finishNow && cb.finishNow->load()) {   // 사용자가 실시간 렌더를 멈췄다: 그때까지 계산한 것을 디노이즈해 최종 그림으로 넘긴다
    auto f0 = Clock::now(); show("Denoising");
    if (!rg && cb.liveResult) { b->tileError(te); double e = 0; for (float x : te) e += x; noise = te.empty() ? 0 : (float)(e / te.size() * 100); auto r = std::make_shared<RenderResult>(); double tm[8] = {}; const int ir = s->set.interactive; s->set.interactive = 0; r->gain0 = g0; finish(b, *s, *r, spp, noise, true, tm); if (r->groups.empty()) r->groups = s->groups; s->set.interactive = ir; r->seconds = secs(tr); if (cb.exposure) cb.exposure(s->cam.exposureMul); cb.liveResult(r); }
    else if (s->set.denoise == 2 && b->isGpu() && cb.preview) {   // 영역만 렌더하던 중이면 화면에 보이는 그림만 디노이즈한다(영역 밖은 창이 앞 그림으로 채운다)
      b->preview(pv, &pa, &pn); std::vector<float> c(pv.size() * 3), A(c.size()), N(c.size()); for (size_t p = 0; p < pv.size(); p++) { c[p * 3] = pv[p].x; c[p * 3 + 1] = pv[p].y; c[p * 3 + 2] = pv[p].z; A[p * 3] = pa[p].x; A[p * 3 + 1] = pa[p].y; A[p * 3 + 2] = pa[p].z; N[p * 3] = pn[p].x; N[p * 3 + 1] = pn[p].y; N[p * 3 + 2] = pn[p].z; }
      std::string e; if (runOidn(oidnDev(true), c.data(), c.data(), A.data(), N.data(), w, h, true, 0, false, e)) { float m = s->set.denoiseAmount; for (size_t p = 0; p < pv.size(); p++) { pv[p].x = mix(pv[p].x, c[p * 3], m); pv[p].y = mix(pv[p].y, c[p * 3 + 1], m); pv[p].z = mix(pv[p].z, c[p * 3 + 2], m); pv[p].x *= one.x; pv[p].y *= one.y; pv[p].z *= one.z; } cb.preview(w, h, pv); } }
    sgLog("Real-time stopped at %d spp, noise %.1f%%. Final image made in %.2f s", spp, noise, secs(f0)); }
  return true; }
