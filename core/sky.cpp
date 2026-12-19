// Hillaire(2020) 방식의 대기 모델을 CPU로 적분한다
#include "scene.h"
namespace {
const float Rg = 6360e3f, Rt = 6460e3f; const v3 rayB = {5.802e-6f, 13.558e-6f, 33.1e-6f};
struct Atm { float mieS, mieA, oz; void at(float h, v3& sR, float& sM, v3& ext) const { float r = expf(-h / 8000.f), m = expf(-h / 1200.f), o = fmax2(0, 1 - fabsf(h - 25000.f) / 15000.f) * oz; sR = rayB * r; sM = mieS * m; ext = sR + V((mieS + mieA) * m) + V(.650e-6f, 1.881e-6f, .085e-6f) * o; } };
float hitSphere(v3 o, v3 d, float R) { float b = dot(o, d), c = dot(o, o) - R * R, q = b * b - c; if (q < 0) return -1; q = sqrtf(q); if (-b - q > 0) return -b - q; return -b + q > 0 ? -b + q : -1; }
v3 transm(const Atm& A, v3 o, v3 d) { float g = hitSphere(o, d, Rg); if (g > 0) return V(0); float t = hitSphere(o, d, Rt); if (t <= 0) return V(1); v3 s = V(0); const int N = 40; for (int i = 0; i < N; i++) { float x0 = (float)i / N, x1 = (float)(i + 1) / N; x0 *= x0; x1 *= x1; v3 p = o + d * (t * .5f * (x0 + x1)); v3 r, e; float m; A.at(fmax2(0, length(p) - Rg), r, m, e); s += e * (t * (x1 - x0)); } return vexp(-s); }
}
void bakeSky(const SgEnv& e, int W, int H, std::vector<float4>& px, v3& sunE) {
  Atm A; float tb = fmax2(e.turbidity, 1.f) - 1.f; A.mieS = 3.996e-6f * (.35f + tb * .9f); A.mieA = 4.4e-6f * .1f * (.35f + tb * .9f); A.oz = e.ozone;
  v3 sd = norm(V(e.sunDir)), org = V(0, 0, Rg + 100.f); const v3 sunTop = V(1.474f, 1.8504f, 1.91198f) ; v3 alb = V(e.ground);
  // 투과율 표(태양 방향 × 고도)
  const int TU = 256, TV = 64; std::vector<v3> TL(TU * TV); parallelFor(TV, 1, [&](int j) { float h = (Rt - Rg) * powf((j + .5f) / TV, 2.f); for (int i = 0; i < TU; i++) { float c = (i + .5f) / TU * 2 - 1; c = c * fabsf(c); TL[j * TU + i] = transm(A, V(0, 0, Rg + h), V(sqrtf(fmax2(0, 1 - c * c)), 0, c)); } });
  auto Ts = [&](v3 p) { float r = length(p), c = dot(p, sd) / r, s = c >= 0 ? sqrtf(c) : -sqrtf(-c), u = (s * .5f + .5f) * TU - .5f, v = sqrtf(sat((r - Rg) / (Rt - Rg))) * TV - .5f; int x = (int)clampf(u, 0, TU - 2.001f), y = (int)clampf(v, 0, TV - 2.001f); float fx = sat(u - x), fy = sat(v - y); return mix(mix(TL[y * TU + x], TL[y * TU + x + 1], fx), mix(TL[(y + 1) * TU + x], TL[(y + 1) * TU + x + 1], fx), fy); };
  // 다중 산란 표(태양 천정각 × 고도)
  const int MU = 32, MV = 16; std::vector<v3> ML(MU * MV);
  parallelFor(MU * MV, 4, [&](int q) { int i = q % MU, j = q / MU; float c = (i + .5f) / MU * 2 - 1, h = (Rt - Rg) * (j + .5f) / MV; v3 s0 = V(sqrtf(fmax2(0, 1 - c * c)), 0, c), o = V(0, 0, Rg + h + 10); v3 L2 = V(0), F = V(0); const int ND = 64;
    for (int k = 0; k < ND; k++) { float z = 1 - 2 * (k + .5f) / ND, r = sqrtf(1 - z * z), ph = k * 2.39996323f; v3 d = V(r * cosf(ph), r * sinf(ph), z); float g = hitSphere(o, d, Rg), t = g > 0 ? g : hitSphere(o, d, Rt); v3 T = V(1); const int N = 20; float dt = t / N; for (int n = 0; n < N; n++) { v3 p = o + d * (dt * (n + .5f)), sR, ex; float sM; A.at(fmax2(0, length(p) - Rg), sR, sM, ex); v3 st = vexp(-ex * dt), ms = sR + V(sM), in = (V(1) - st) / V(fmax2(ex.x, 1e-12f), fmax2(ex.y, 1e-12f), fmax2(ex.z, 1e-12f)); v3 tt = transm(A, p, s0); L2 += T * ms * tt * in * (1 / (4 * SG_PI)); F += T * ms * in; T *= st; }
      if (g > 0) { v3 p = o + d * t; L2 += T * transm(A, p * 1.00001f, s0) * alb * (fmax2(0, dot(norm(p), s0)) * SG_INVPI); } }
    L2 = L2 / (float)ND; F = F / (float)ND; ML[q] = L2 / (V(1) - F); });
  auto Ms = [&](v3 p) { float r = length(p), c = dot(p, sd) / r, u = (c * .5f + .5f) * MU - .5f, v = sat((r - Rg) / (Rt - Rg)) * MV - .5f; int x = (int)clampf(u, 0, MU - 2.001f), y = (int)clampf(v, 0, MV - 2.001f); float fx = sat(u - x), fy = sat(v - y); return mix(mix(ML[y * MU + x], ML[y * MU + x + 1], fx), mix(ML[(y + 1) * MU + x], ML[(y + 1) * MU + x + 1], fx), fy); };
  px.resize((size_t)W * H);
  parallelFor(H, 4, [&](int y) { for (int x = 0; x < W; x++) { float ph = ((x + .5f) / W - .5f) * 2 * SG_PI, th = (y + .5f) / H * SG_PI; v3 d = V(sinf(th) * cosf(ph), sinf(th) * sinf(ph), cosf(th)); v3 L = V(0); float4 f; f.w = 1;
      if (d.z < 0) { // 지평선 아래: 지면 색
        v3 E = Ts(org) * sunTop * fmax2(sd.z, 0) + Ms(org) * sunTop * SG_PI; L = alb * (E * SG_INVPI + V(e.haze)) * e.skyMul * e.mul; f.x = L.x; f.y = L.y; f.z = L.z; px[(size_t)y * W + x] = f; continue; }
      float t = hitSphere(org, d, Rt), mu = dot(d, sd), pr = 3 / (16 * SG_PI) * (1 + mu * mu), g = .8f, pm = (1 - g * g) / (4 * SG_PI * powf(fmax2(1 + g * g - 2 * g * mu, 1e-4f), 1.5f)); v3 T = V(1); const int N = 40;
      for (int n = 0; n < N; n++) { float a = (float)n / N, b = (float)(n + 1) / N; a *= a; b *= b; float dt = t * (b - a); v3 p = org + d * (t * .5f * (a + b)), sR, ex; float sM; A.at(fmax2(0, length(p) - Rg), sR, sM, ex); v3 st = vexp(-ex * dt), in = (V(1) - st) / V(fmax2(ex.x, 1e-12f), fmax2(ex.y, 1e-12f), fmax2(ex.z, 1e-12f)); v3 ss = (sR * pr + V(sM * pm)) * Ts(p) + (sR + V(sM)) * Ms(p); L += T * ss * in; T *= st; }
      L = (L * sunTop + V(e.haze)) * e.skyMul * e.mul; f.x = L.x; f.y = L.y; f.z = L.z; px[(size_t)y * W + x] = f; } });
  // 해가 지평선에 걸리면 부드럽게 어두워진다
  v3 up = sd; if (up.z < .003f) up = norm(V(sd.x, sd.y, .003f)); sunE = Ts(org) * 0.f + transm(A, org, up) * sunTop * sat((sd.z + .012f) / .02f);
}
