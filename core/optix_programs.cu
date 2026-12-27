#include <optix.h>
#include "launch_params.h"
extern "C" { __constant__ LaunchParams P; }
struct GpuTracer {
  HDM bool closest(v3 o, v3 d, float t0, float t1, int mask, Hit& h) {
    optixTraverse(P.handle, o, d, t0, t1, 0.f, OptixVisibilityMask(mask), OPTIX_RAY_FLAG_DISABLE_ANYHIT | OPTIX_RAY_FLAG_DISABLE_CLOSESTHIT, 0, 1, 0);
    if (!optixHitObjectIsHit()) return false; h.t = optixHitObjectGetRayTmax(); h.prim = optixHitObjectGetPrimitiveIndex(); h.inst = optixHitObjectGetInstanceId(); h.u = u2f(optixHitObjectGetAttribute_0()); h.v = u2f(optixHitObjectGetAttribute_1()); return true; }
  HDM bool occluded(v3 o, v3 d, float t1, int mask) {
    optixTraverse(P.handle, o, d, 0.f, t1, 0.f, OptixVisibilityMask(mask), OPTIX_RAY_FLAG_DISABLE_ANYHIT | OPTIX_RAY_FLAG_DISABLE_CLOSESTHIT | OPTIX_RAY_FLAG_TERMINATE_ON_FIRST_HIT, 0, 1, 0); return optixHitObjectIsHit(); }
  HDM void reorder(uint32_t hint, int bits) { optixReorder(hint, bits); }
  HDM void stat(int) {}
};
#include "backend.h.inl"
extern "C" __global__ void __raygen__render() {
  if (ft(P.S, FT_MASK)) return; uint3 i = optixGetLaunchIndex(); uint32_t x, y;
  if (P.tiles) { uint32_t t = P.tiles[i.y * 64u + (i.x >> 3)]; if (t == 0xffffffffu) return; x = (t % P.tw) * 8 + (i.x & 7); y = (t / P.tw) * 8 + i.z; } else { x = i.x; y = i.y; }
  if (x >= (uint32_t)P.S.W || y >= (uint32_t)P.S.H) return; GpuTracer tr; renderPixel(P.S, P.F, tr, y * P.S.W + x, P.spp);
}
extern "C" __global__ void __raygen__error() { uint3 i = optixGetLaunchIndex(); P.tileErr[i.y * P.tw + i.x] = tileErrAt(P.S, P.F, i.x, i.y); }
extern "C" __global__ void __raygen__preview() {
  uint3 i = optixGetLaunchIndex(); int w = P.S.W / P.ss; if (P.regain) { regainAt(P.S, P.F, i.y * P.S.W + i.x); return; } float4 a, b, c; a.x = a.y = a.z = a.w = 0; b = c = a; float n = 0;
  for (int q = 0; q < P.ss; q++) for (int r = 0; r < P.ss; r++) { size_t p = (size_t)(i.y * P.ss + q) * P.S.W + i.x * P.ss + r; float4 s = P.F.beauty[p]; add4(&a, V(s.x, s.y, s.z), s.w); s = P.F.albedo[p]; add4(&b, V(s.x, s.y, s.z), s.w); s = P.F.normal[p]; add4(&c, V(s.x, s.y, s.z), s.w); n += P.F.count[p]; }
  n = n > 0 ? 1 / n : 0; size_t k = (size_t)i.y * w + i.x; a.x *= n; a.y *= n; a.z *= n; a.w *= n; b.x *= n; b.y *= n; b.z *= n; c.x *= n; c.y *= n; c.z *= n; P.pv0[k] = a; P.pv1[k] = b; P.pv2[k] = c;
}
// 마스크 전용 조합(FT_MASK)으로 컴파일할 때만 내용이 남는다
extern "C" __global__ void __raygen__mask() {
  if (!ft(P.S, FT_MASK)) return; uint3 i = optixGetLaunchIndex(); GpuTracer tr; float A[MASK_CH * 2]; for (float& a : A) a = 0; int n = P.M.n * 2; for (int k = 0; k < P.spp; k++) maskSample(P.S, P.M, tr, i.x, i.y, P.s0 + k, A);
  float* o = P.M.acc + ((size_t)i.y * P.M.w + i.x) * n; for (int k = 0; k < n; k++) o[k] += A[k];
}
extern "C" __global__ void __miss__none() {}
