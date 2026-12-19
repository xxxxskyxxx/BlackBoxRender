// GPU(OptiX)와 CPU가 함께 쓰는 수학 함수
#pragma once
#include <vector_types.h>
#include <vector_functions.h>
#include <stdint.h>
#ifdef __CUDACC__
#define HD static __forceinline__ __device__
#define HDM __forceinline__ __device__
#else
#include <cmath>
#include <algorithm>
#include <cstring>
#define HD static inline
#define HDM inline
#endif
#define SG_PI 3.14159265358979f
#define SG_INVPI 0.318309886183791f
typedef float3 v3;

HD v3 V(float a, float b, float c) { v3 r; r.x = a; r.y = b; r.z = c; return r; }
HD v3 V(float a) { return V(a, a, a); }
HD v3 V(int a) { return V((float)a, (float)a, (float)a); }
HD v3 V(const float* p) { return V(p[0], p[1], p[2]); }
HD v3 operator+(v3 a, v3 b) { return V(a.x + b.x, a.y + b.y, a.z + b.z); }
HD v3 operator-(v3 a, v3 b) { return V(a.x - b.x, a.y - b.y, a.z - b.z); }
HD v3 operator*(v3 a, v3 b) { return V(a.x * b.x, a.y * b.y, a.z * b.z); }
HD v3 operator/(v3 a, v3 b) { return V(a.x / b.x, a.y / b.y, a.z / b.z); }
HD v3 operator*(v3 a, float s) { return V(a.x * s, a.y * s, a.z * s); }
HD v3 operator*(float s, v3 a) { return a * s; }
HD v3 operator/(v3 a, float s) { return a * (1.f / s); }
HD v3 operator-(v3 a) { return V(-a.x, -a.y, -a.z); }
HD v3& operator+=(v3& a, v3 b) { a = a + b; return a; }
HD v3& operator*=(v3& a, v3 b) { a = a * b; return a; }
HD v3& operator*=(v3& a, float b) { a = a * b; return a; }
HD float fmin2(float a, float b) { return a < b ? a : b; }
HD float fmax2(float a, float b) { return a > b ? a : b; }
HD int imin2(int a, int b) { return a < b ? a : b; }
HD int imax2(int a, int b) { return a > b ? a : b; }
HD float clampf(float x, float a, float b) { return x < a ? a : (x > b ? b : x); }
HD float sat(float x) { return clampf(x, 0.f, 1.f); }
HD float dot(v3 a, v3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
HD v3 cross(v3 a, v3 b) { return V(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
HD float length(v3 a) { return sqrtf(dot(a, a)); }
HD v3 norm(v3 a) { float l = dot(a, a); return l > 1e-30f ? a * (1.f / sqrtf(l)) : V(0, 0, 1); }
HD float lum(v3 c) { return .2126f * c.x + .7152f * c.y + .0722f * c.z; }
HD float maxc(v3 c) { return fmax2(c.x, fmax2(c.y, c.z)); }
HD v3 mix(v3 a, v3 b, float t) { return a * (1.f - t) + b * t; }
HD float mix(float a, float b, float t) { return a * (1.f - t) + b * t; }
HD v3 vsat(v3 c) { return V(sat(c.x), sat(c.y), sat(c.z)); }
HD v3 reflectv(v3 wo, v3 h) { return h * (2.f * dot(wo, h)) - wo; }
HD v3 vexp(v3 a) { return V(expf(a.x), expf(a.y), expf(a.z)); }
HD v3 vlog(v3 a) { return V(logf(a.x), logf(a.y), logf(a.z)); }
HD bool finite3(v3 a) { return a.x - a.x == 0.f && a.y - a.y == 0.f && a.z - a.z == 0.f; }
HD v3 xfP(const float* m, v3 p) { return V(m[0] * p.x + m[1] * p.y + m[2] * p.z + m[3], m[4] * p.x + m[5] * p.y + m[6] * p.z + m[7], m[8] * p.x + m[9] * p.y + m[10] * p.z + m[11]); }
HD v3 xfV(const float* m, v3 p) { return V(m[0] * p.x + m[1] * p.y + m[2] * p.z, m[4] * p.x + m[5] * p.y + m[6] * p.z, m[8] * p.x + m[9] * p.y + m[10] * p.z); }
// 법선: 역전치(수반 행렬) 곱
HD v3 xfN(const float* m, v3 n) {
  v3 a = V(m[0], m[4], m[8]), b = V(m[1], m[5], m[9]), c = V(m[2], m[6], m[10]);
  v3 r = cross(b, c) * n.x + cross(c, a) * n.y + cross(a, b) * n.z;
  return dot(a, cross(b, c)) < 0 ? -r : r;
}
HD void basis(v3 n, v3& t, v3& b) {
  float s = n.z >= 0 ? 1.f : -1.f, a = -1.f / (s + n.z), c = n.x * n.y * a;
  t = V(1.f + s * n.x * n.x * a, s * c, -s * n.x); b = V(c, s + n.y * n.y * a, -n.y);
}
HD uint32_t f2u(float f) { union { float f; uint32_t u; } x; x.f = f; return x.u; }
HD float u2f(uint32_t u) { union { float f; uint32_t u; } x; x.u = u; return x.f; }
// 자기 교차를 막는 광선 시작점 이동(Waechter & Binder)
HD float offs1(float p, float n) {
  int oi = (int)(256.f * n); float pi = u2f(f2u(p) + (uint32_t)(p < 0 ? -oi : oi));
  return fabsf(p) < (1.f / 32.f) ? p + n * (1.f / 65536.f) : pi;
}
// e = 물체 위치와 삼각형 크기에 따른 최소 거리. 수평면처럼 한 좌표가 0에 가까우면 첫 식만으로는 너무 작다
HD v3 offsetRay(v3 p, v3 n, float e) { return V(offs1(p.x, n.x), offs1(p.y, n.y), offs1(p.z, n.z)) + n * e; }

HD uint32_t octEnc(v3 n) {
  float s = 1.f / (fabsf(n.x) + fabsf(n.y) + fabsf(n.z) + 1e-20f); float x = n.x * s, y = n.y * s;
  if (n.z < 0) { float ox = x; x = (1 - fabsf(y)) * (ox >= 0 ? 1.f : -1.f); y = (1 - fabsf(ox)) * (y >= 0 ? 1.f : -1.f); }
  int a = (int)(clampf(x, -1, 1) * 32767.f + 32768.5f), b = (int)(clampf(y, -1, 1) * 32767.f + 32768.5f);
  return (uint32_t)a | ((uint32_t)b << 16);
}
HD v3 octDec(uint32_t e) {
  float x = ((int)(e & 0xffff) - 32768) / 32767.f, y = ((int)(e >> 16) - 32768) / 32767.f;
  float z = 1 - fabsf(x) - fabsf(y), t = z < 0 ? -z : 0.f;
  x += x >= 0 ? -t : t; y += y >= 0 ? -t : t; return norm(V(x, y, z));
}

// ---------- 난수: Owen 스크램블 Sobol (0,2) 수열을 차원마다 섞어 사용 ----------
HD uint32_t hash32(uint32_t x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; return x; }
HD uint32_t hashCombine(uint32_t s, uint32_t v) { return hash32(s ^ (v + 0x9e3779b9u + (s << 6) + (s >> 2))); }
HD uint32_t rev32(uint32_t x) {
  x = (x << 16) | (x >> 16); x = ((x & 0x00ff00ffu) << 8) | ((x & 0xff00ff00u) >> 8); x = ((x & 0x0f0f0f0fu) << 4) | ((x & 0xf0f0f0f0u) >> 4);
  x = ((x & 0x33333333u) << 2) | ((x & 0xccccccccu) >> 2); return ((x & 0x55555555u) << 1) | ((x & 0xaaaaaaaau) >> 1);
}
HD uint32_t lkPerm(uint32_t x, uint32_t seed) { x += seed; x ^= x * 0x6c50b47cu; x ^= x * 0xb82f1e52u; x ^= x * 0xc7afe638u; x ^= x * 0x8d22f6e6u; return x; }
HD uint32_t owen(uint32_t x, uint32_t seed) { return rev32(lkPerm(rev32(x), seed)); }
struct Rng {
  uint32_t seed, idx, dim;
  HDM void init(uint32_t px, uint32_t py, uint32_t s, uint32_t frame) { seed = hashCombine(hashCombine(hash32(px + 1), py), frame); idx = s; dim = 0; }
  HDM float2 next2() {
    uint32_t h = hashCombine(seed, dim++); uint32_t i = owen(idx, h);   // 순서 섞기
    uint32_t a = rev32(i), b = 0; for (uint32_t n = i, v = 1u << 31; n; n >>= 1, v ^= v >> 1) if (n & 1) b ^= v;
    a = owen(a, hash32(h ^ 0xa511e9b3u)); b = owen(b, hash32(h ^ 0x63d83595u));
    float2 r; r.x = fmin2(a * 2.3283064365386963e-10f, 0.99999994f); r.y = fmin2(b * 2.3283064365386963e-10f, 0.99999994f); return r;
  }
  HDM float next() {
    uint32_t h = hashCombine(seed, dim++); uint32_t a = owen(rev32(owen(idx, h)), hash32(h ^ 0xa511e9b3u));
    return fmin2(a * 2.3283064365386963e-10f, 0.99999994f);
  }
};
// 가벼운 백색 난수(조명 후보 고르기용)
struct Wrng { uint32_t s; HDM float next() { s = s * 747796405u + 2891336453u; uint32_t w = ((s >> ((s >> 28) + 4)) ^ s) * 277803737u; return fmin2(((w >> 22) ^ w) * 2.3283064365386963e-10f, 0.99999994f); } };

HD float2 diskSample(float2 u) {
  float a = 2 * u.x - 1, b = 2 * u.y - 1, r, p; float2 o; if (a == 0 && b == 0) { o.x = o.y = 0; return o; }
  if (fabsf(a) > fabsf(b)) { r = a; p = (SG_PI / 4) * (b / a); } else { r = b; p = (SG_PI / 2) - (SG_PI / 4) * (a / b); }
  o.x = r * cosf(p); o.y = r * sinf(p); return o;
}
