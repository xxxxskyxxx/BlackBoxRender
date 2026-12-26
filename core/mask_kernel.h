// 마스크 레이어: 고른 물체의 그림자, 다른 면에 비친 모습, 유리 너머로 보이는 모습을 흰색으로 그린다
#pragma once
#include "sg_kernel.h"
enum { MASK_CH = 8, MK_SHADOW = 0, MK_REFLECT = 1, MK_REFRACT = 2, MK_OBJECT = 3 }; // OBJECT: 바로 보이는 자리. 선택된 물체만 렌더할 범위를 구할 때 쓴다
struct KMask {
  const uint32_t *inst, *mtl;        // 인스턴스와 재질이 든 레이어(비트)
  int n, ss, w, h;                   // 채널 수, 슈퍼샘플 배수, 출력 크기
  int layer[MASK_CH], kind[MASK_CH];
  float* acc;                        // [화소][채널][2]. 그림자: 가린 빛과 가리기 전 빛, 나머지: 보인 횟수
};
// 다음에 만나는 보이는 면. 조명 도형, 잘린 곳, 투명한 곳은 지나친다
template <class Tr> HD bool maskHit(const KScene& S, Tr& tr, v3 o, v3 d, float tfar, int vmask, Rng& rng, Hit& h, Geo& g, int& mat) {
  float tmin = 0; for (int i = 0; i < 32; i++) {
    if (!tr.closest(o, d, tmin, tfar, vmask, h)) return false; float sk; if (clipped(S, o, d, h.t, h.inst, sk)) { tmin = sk; continue; }
    float nx = h.t * 1.000001f + 1e-5f; if (S.insts[h.inst].light >= 0) { tmin = nx; continue; }
    geoAt(S, h, -d, true, g); mat = resolveMat(S, g.mat, g.tc, rng.next()); const SgMaterial& M = S.mats[mat];
    if ((M.flags & SGMF_TRANSPARENT) && rng.next() >= sat(par1(S, M.opacity, g.tc))) { tmin = nx; continue; }
    return true; }
  return false;
}
HD uint32_t maskBits(const KMask& K, const Hit& h, const Geo& g, int mat) { return K.inst[h.inst] | K.mtl[g.mat] | K.mtl[mat]; }
HD bool maskRefract(v3 wo, v3 n, float eta, v3& wi) { float c = dot(wo, n), k = 1 - (1 - c * c) / (eta * eta); if (k < 0) return false; wi = norm(n * (c / eta - sqrtf(k)) - wo / eta); return true; }
// 거울이나 유리를 이어 따라가며 만난 레이어를 모은다
template <class Tr> HD uint32_t maskChase(const KScene& S, const KMask& K, Tr& tr, v3 o, v3 d, int vmask, uint32_t want, Rng& rng) {
  uint32_t got = 0; for (int i = 0; i < 12; i++) {
    Hit h; Geo g; int mat; if (!maskHit(S, tr, o, d, 1e30f, vmask, rng, h, g, mat)) break; got |= maskBits(K, h, g, mat); if ((got & want) == want) break;
    Surf s; surfAt(S, h, g, mat, -d, 0, s); float ro = sqrtf(sqrtf(s.ax * s.ay)); if (ro > .35f) break;
    if (s.trans > .3f) { if (s.thin) { o = offsetRay(s.P, -s.ng, s.eps); vmask = VM_REFRACT; continue; } v3 wi; if (maskRefract(-d, s.N, s.eta, wi) && dot(wi, s.ng) < 0) { o = offsetRay(s.P, -s.ng, s.eps); d = wi; vmask = VM_REFRACT; continue; } }
    else if (s.metal < .5f) break;
    v3 wi = norm(s.N * (2 * dot(-d, s.N)) + d); if (dot(wi, s.ng) <= 0) break; o = offsetRay(s.P, s.ng, s.eps); d = wi; vmask = VM_REFLECT; }
  return got;
}
// 조명까지 가는 길의 가림. Tk[j] = 채널 j의 레이어가 없을 때 남는 빛, 돌려주는 값 = 모두 있을 때
template <class Tr> HD float maskShadow(const KScene& S, const KMask& K, Tr& tr, v3 o, v3 d, float dist, float* Tk) {
  for (int j = 0; j < K.n; j++) Tk[j] = 1; float T = 1, tmin = 0, enterT = 0; bool inside = false;
  if (!S.nClips && !tr.occluded(o, d, dist, VM_OPAQUE | VM_TRANSP)) return 1;
  for (int i = 0; i < 64; i++) {
    Hit h; if (!tr.closest(o, d, tmin, dist, VM_TRANSP | VM_OPAQUE, h)) return T; float sk; if (clipped(S, o, d, h.t, h.inst, sk)) { tmin = sk; continue; }
    Geo g; geoAt(S, h, -d, false, g); int m = resolveMat(S, g.mat, g.tc, u2f((hash32(h.prim * 31 + f2u(h.u)) >> 9) | 0x3f800000u) - 1.f, 1); const SgMaterial& M = S.mats[m]; uint32_t b = maskBits(K, h, g, m); float t = 0;
    if (M.flags & SGMF_TRANSPARENT) t = lum(shadowPass(S, M, g, d, h.t, enterT, inside));
    T *= t; float mx = 0; for (int j = 0; j < K.n; j++) if (K.kind[j] == MK_SHADOW) { if (!((b >> K.layer[j]) & 1)) Tk[j] *= t; mx = fmax2(mx, Tk[j]); }
    if (mx < 1e-4f) { for (int j = 0; j < K.n; j++) Tk[j] = 0; return 0; } tmin = h.t * 1.000001f + 1e-5f; }
  return T;
}
HD float maskFade(float ro) { float t = sat((ro - .3f) / .25f); return 1 - t * t * (3 - 2 * t); }   // 거친 면일수록 비친 모습이 사라진다
template <class Tr> HD void maskSample(const KScene& S, const KMask& K, Tr& tr, uint32_t x, uint32_t y, uint32_t si, float* A) {
  Rng rng; rng.init(x, y, si, S.frame + 977); Wrng wr; wr.s = hashCombine(rng.seed, si * 7919u + 29u); float2 uf = rng.next2(), ul = rng.next2(), ub = rng.next2();
  float fx = uf.x < .5f ? sqrtf(2 * uf.x) - 1 : 1 - sqrtf(2 - 2 * uf.x), fy = uf.y < .5f ? sqrtf(2 * uf.y) - 1 : 1 - sqrtf(2 - 2 * uf.y); v3 o, d;
  camRay(S, (float)(x * K.ss + imin2((int)(ub.x * K.ss), K.ss - 1)) + .5f + fx, (float)(y * K.ss + imin2((int)(ub.y * K.ss), K.ss - 1)) + .5f + fy, ul, o, d);
  Hit h; Geo g; int mat; if (!maskHit(S, tr, o, d, S.cam.farClip > 0 ? S.cam.farClip : 1e30f, VM_CAMERA, rng, h, g, mat)) return;
  uint32_t b0 = maskBits(K, h, g, mat), want[3] = {0, 0, 0}; for (int j = 0; j < K.n; j++) { bool hit = (b0 >> K.layer[j]) & 1; if (K.kind[j] == MK_OBJECT) { if (hit) A[j * 2] += 1; } else if (!hit) want[K.kind[j]] |= 1u << K.layer[j]; } if (!(want[0] | want[1] | want[2])) return;
  v3 wo = -d; Surf s; surfAt(S, h, g, mat, wo, 0, s); const Surf s1 = s; const v3 wo1 = wo;
  if (want[0]) for (int i = 0; i < 8 && s.trans > .3f && s.ax * s.ay < .015f; i++) { // 맑은 유리 너머로 보이는 면의 그림자도 그린다
    v3 wi = d; bool up = false; if (!s.thin) { if (!maskRefract(wo, s.N, s.eta, wi) || dot(wi, s.ng) >= 0) { wi = norm(s.N * (2 * dot(wo, s.N)) - wo); up = true; if (dot(wi, s.ng) <= 0) { want[0] = 0; break; } } }
    d = wi; wo = -d; if (!maskHit(S, tr, offsetRay(s.P, up ? s.ng : -s.ng, s.eps), d, 1e30f, up ? VM_REFLECT : VM_REFRACT, rng, h, g, mat)) { want[0] = 0; break; }
    uint32_t b = maskBits(K, h, g, mat); want[0] &= ~b; if (!want[0]) break; surfAt(S, h, g, mat, wo, 0, s); }
  float kd = (1 - s.metal) * (1 - s.trans);
  if (want[0] && kd > .01f && S.pLocal + S.pSun + S.pEnv > 0) { // ---- 그림자: 빛 하나를 골라 레이어가 있을 때와 없을 때를 함께 잰다
    const int n = 4; float wsum = 0; LSample best; best.dist = 0; float2 u0 = rng.next2(); float s0 = rng.next();
    for (int i = 0; i < n; i++) { LSample ls; float2 u; u.x = u0.x + i * .754877666f; u.x -= floorf(u.x); u.y = u0.y + i * .569840291f; u.y -= floorf(u.y); if (!sampleLight(S, s.P, s.N, false, (i + s0) / n * .9999999f, u, ls)) continue;
      float c = dot(ls.wi, s.N); if (c <= 0 || dot(ls.wi, s.ng) <= 0) continue; float w = lum(ls.L) * c / ls.pdf; if (!(w > 0) || !(w < 1e30f)) continue; wsum += w; if (wr.next() * wsum < w) best = ls; }
    if (wsum > 0 && best.dist > 0) { v3 so = leavePt(s.P, s.ng, wo, s.eps), li = s.Ps - s.P; float ll = length(li); if (ll > 4 * s.eps && !tr.occluded(so, li / ll, ll + 4 * s.eps, VM_OPAQUE)) so = leavePt(s.Ps, s.ng, wo, s.eps);
      v3 sd; float sl = aimLight(s.P, best, so, s.eps, sd); float Tk[MASK_CH], T = maskShadow(S, K, tr, so, sd, sl, Tk); wsum /= n;
      for (int j = 0; j < K.n; j++) if (K.kind[j] == MK_SHADOW && ((want[0] >> K.layer[j]) & 1)) { A[j * 2] += kd * wsum * fmax2(Tk[j] - T, 0); A[j * 2 + 1] += wsum * Tk[j]; } } }
  s = s1; wo = wo1; v3 wl = toL(s, wo); float2 u = rng.next2();
  if (want[1] && wl.z > 0) { // ---- 반사: 세기와 상관없이 비친 모양을 꽉 찬 흰색으로
    float fb = s.metal > .05f || maxc(s.spec) * specF0(s) > .002f ? maskFade(sqrtf(sqrtf(s.ax * s.ay))) : 0.f, fc = s.coat > .02f ? maskFade(sqrtf(s.aCoat)) : 0.f; bool co = fc > fb; float f = co ? fc : fb;
    if (f > 0) { float ax = co ? s.aCoat : s.ax, ay = co ? s.aCoat : s.ay; v3 wi = toW(s, reflectv(wl, vndf(wl, ax, ay, u)));
      if (dot(wi, s.ng) > 0) { uint32_t got = maskChase(S, K, tr, offsetRay(s.P, s.ng, s.eps), wi, VM_REFLECT, want[1], rng); for (int j = 0; j < K.n; j++) if (K.kind[j] == MK_REFLECT && ((got & want[1]) >> K.layer[j]) & 1) A[j * 2] += f; } } }
  if (want[2] && s.trans > .05f && wl.z > 0) { // ---- 굴절: 유리 너머
    float f = maskFade(sqrtf(sqrtf(s.ax * s.ay))); if (f > 0) { v3 hh = vndf(wl, s.ax, s.ay, u), wi; bool ok = true; if (s.thin) { v3 q = reflectv(wl, hh); wi = toW(s, V(q.x, q.y, -q.z)); } else ok = maskRefract(wo, toW(s, hh), s.eta, wi);
      if (ok && dot(wi, s.ng) < 0) { uint32_t got = maskChase(S, K, tr, offsetRay(s.P, -s.ng, s.eps), wi, VM_REFRACT, want[2], rng); for (int j = 0; j < K.n; j++) if (K.kind[j] == MK_REFRACT && ((got & want[2]) >> K.layer[j]) & 1) A[j * 2] += f; } } }
}
