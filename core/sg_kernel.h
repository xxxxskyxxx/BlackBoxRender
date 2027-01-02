// SkyGI 경로 추적 커널. OptiX(GPU)와 Embree(CPU)가 같은 코드를 컴파일한다.
#pragma once
#include "sg_math.h"
#include "sgs_format.h"
#ifndef __CUDACC__
#include <atomic>
#endif

struct KMesh { const float* P; const uint32_t* idx; const uint32_t* octN; const float* uv0; const float* uv1; const uint16_t* mat; const uint32_t* elem; const uint32_t* poly; uint32_t nTris, pad; };
struct KImage { uint64_t tex; const void* px; int w, h, fmt, pad; };
struct KAlias { float q; uint32_t alias; float pdf; };
// 조명 트리의 마디. child >= 0 이면 왼쪽 자식(오른쪽은 child + 1), 아니면 잎(lord의 ~child 자리부터 cnt개). cosO: 묶인 조명들의 방향이 축에서 벌어진 각의 cos(-1 = 모든 방향). 양면이면 4를 더해 둔다. cosE: 조명이 제 방향에서 이 각 밖으로는 빛을 거의 내지 않는다(면 조명 0, 스폿과 IES는 빛줄기의 끝, 음수면 뒤쪽까지 낸다)
struct KLNode { float lo[3], pw; float hi[3]; int32_t child; uint32_t axis; float cosO, cosE; int32_t cnt; };
struct Hit { float t, u, v; uint32_t prim, inst; };

enum { VM_OPAQUE = 1, VM_TRANSP = 2, VM_CAMERA = 4, VM_REFLECT = 8, VM_GI = 16, VM_REFRACT = 32 };
enum { CH_DIFFDIR = 0, CH_DIFFGI, CH_SPECULAR, CH_REFLECT, CH_REFRACT, CH_TRANSL, CH_SSS, CH_EMIT, CH_BACKGROUND, CH_COUNT, // 여기까지 모두 더하면 최종 그림
  PL_DIFCOLOR = CH_COUNT, PL_SHADOW, PL_COUNT };                        // 그림자: x 실제로 닿은 직접광, y 가리는 것이 없을 때의 직접광

// GI 저장소의 한 칸(열린 주소 해시 표). key 0 = 빈 칸. 빛을 모으는 칸은 x,y,z가 합계, 표본 수를 세는 칸은 x가 개수
struct KGc { uint32_t key; float x, y, z; };
// caustics 광자를 쏠 면의 목록: 인스턴스, 면 번호, 넓이의 누적 비율(0..1)
struct KCt { uint32_t inst, prim; float cdf; };
struct KScene {
  const KMesh* meshes; const SgInstance* insts; const int* matTable; const SgMaterial* mats;
  const SgTexNode* texs; const KImage* imgs; const SgLight* lights; const KAlias* lightAlias; const SgClip* clips;
  const KAlias* envAlias; const float4* envPx; uint64_t envTex;
  const KLNode* lnodes; const uint32_t* lbits; const uint32_t* lord; const float* lcdf; const float* lpin;   // 조명 트리. lbits: 조명마다 뿌리에서 내려가는 길(깊이 d의 비트가 1이면 오른쪽), lord: 잎 순서로 늘어놓은 조명 번호, lcdf: 잎 안의 누적 밝기(0..1), lpin: 조명이 제 잎 안에서 골라질 확률. lnodes가 없으면 밝기만으로 고른다
  int nMats, nLights, nClips, hasTransp;         // nLights = 지역 조명 수(태양·환경 제외)
  int envW, envH, envVisible, envGroup;
  float envRotC, envRotS, envPow; int bgOverride;
  v3 bg; int bgImg, bgGroup; float bgRotC, bgRotS; float pLocal, pSun, pEnv;
  v3 sunDir; float sunCos; v3 sunL; int sunGroup, sunVisible;
  float clampMax, aoDist, unitMeters, sceneRadius; float lMix, _padL[3];   // lMix: 조명을 고를 때 밝기만 보는 표를 섞는 비율. 트리가 모르는 것(IES, 스폿, 가림) 때문에 확률이 지나치게 낮아지는 일을 막는다
  int maxDepth, caustics, rrDepth, risN;
  SgCamera cam; int W, H; int frame;
  int useGain; float gain[SG_MAXG * 3]; // 그룹별 밝기·색(조명 믹스). useGain이 0이면 쓰지 않는다
  int feat;   // 장면이 쓰는 기능(FT_*). GPU에서는 상수로 묶어 안 쓰는 기능의 코드를 통째로 뺀다
  float giKeep; // 확산 반사로 튄 빛이 닿은 면에 남길 채도(1 = 그대로). 색 번짐을 줄인다
  const KCt* cpTri; KGc* cp; uint32_t cpMask; int cpN, cpMode, cpPass, cpG, cpMinN; float cpInv, cpScale;   // 빠른 caustics. cpMode 1 광자를 쏜다 2 모은 값을 쓴다, cpPass 쏘는 차례(난수용), cpInv 1/칸 크기, cpScale 칸의 합계를 빛의 양으로 바꾸는 값. 쓰는 동안 caustics = 2
  KGc* gc; uint32_t gcMask; int gcMode, gcG, gcMinN; float gcInv, gcMinD;   // GI 저장소. gcMode 1 모으기 2 쓰기, gcG 따로 모을 조명 그룹 수, gcMinN 이 수보다 적게 모인 칸은 쓰지 않는다, gcInv 1/칸 크기, gcMinD 이보다 가까이 닿은 광선은 저장소를 쓰지 않는다(구석의 빛샘 방지)
};
enum { FT_UVR = 1, FT_TREE = 2, FT_AO = 4, FT_SSS = 8, FT_MASK = 16 /* 마스크 전용 프로그램 */, FT_GC = 32 /* GI 저장소 */, FT_ROUND = 64 /* 둥근 모서리 */, FT_CAUST = 128 /* 빠른 caustics */ };
HD bool ft(const KScene& S, int b) { return (S.feat & b) != 0; }
struct KFilm {
  float4* beauty; float* pl; int plN, plAt[PL_COUNT]; /* 채널 합계: 출력 해상도, [화소][자리][3]. 쓰지 않는 채널은 자리가 -1 */ float* lg; uint32_t lgW, lgN; int lgSS, nLg; /* 그룹별 합계: 출력 해상도, [그룹][화소][3] */ float4* albedo; float4* normal; float4* extra; // extra: x=AO, y=깊이, z=알파, w=소재색 여분
  uint2* idObj; uint2* idMtl; int idN;  // 출력 화소당 idN칸: (id + 1, 표본 수). 0 = 빈 칸
  float2* stat; uint32_t* count;
};

HD int idSlots(int ss) { return ss > 1 ? 8 : 4; }   // 슈퍼샘플링할 때는 작은 화소 넷이 한 묶음을 함께 쓴다
HD v3 powv(v3 c, float p) { return V(powf(fmax2(c.x, 0), p), powf(fmax2(c.y, 0), p), powf(fmax2(c.z, 0), p)); }

// ---------------------------------------------------------------- 이미지
#ifdef __CUDACC__
HD float4 imgFetch(const KScene& S, int i, float u, float v) { return tex2D<float4>((cudaTextureObject_t)S.imgs[i].tex, u, v); }
HD float4 envFetch(const KScene& S, float u, float v) { return tex2D<float4>((cudaTextureObject_t)S.envTex, u, v); }
#else
static inline float halfToF(uint16_t h) {
  uint32_t s = (h & 0x8000u) << 16, e = (h >> 10) & 31, m = h & 1023;
  if (!e) { float f = m * 5.9604644775390625e-8f; return s ? -f : f; }
  return u2f(s | ((e == 31 ? 255u : e + 112u) << 23) | (m << 13));
}
extern float g_srgbLut[256];
static inline float4 texelAt(const KImage& I, int x, int y) {
  float4 r; size_t k = (size_t)y * I.w + x;
  if (I.fmt == SGI_R32F) { r.x = r.y = r.z = ((const float*)I.px)[k]; r.w = 1; return r; }
  if (I.fmt == SGI_RGBA16F) { const uint16_t* p = (const uint16_t*)I.px + k * 4; r.x = halfToF(p[0]); r.y = halfToF(p[1]); r.z = halfToF(p[2]); r.w = halfToF(p[3]); return r; }
  const uint8_t* p = (const uint8_t*)I.px + k * 4;
  if (I.fmt == SGI_RGBA8_SRGB) { r.x = g_srgbLut[p[0]]; r.y = g_srgbLut[p[1]]; r.z = g_srgbLut[p[2]]; }
  else { r.x = p[0] / 255.f; r.y = p[1] / 255.f; r.z = p[2] / 255.f; }
  r.w = p[3] / 255.f; return r;
}
template <class F> static inline float4 bilin(int w, int h, float u, float v, F f) {
  u -= floorf(u); v -= floorf(v); if (!(u >= 0 && u <= 1)) u = 0; if (!(v >= 0 && v <= 1)) v = 0; float x = u * w - .5f, y = v * h - .5f; int x0 = (int)floorf(x), y0 = (int)floorf(y); float fx = x - x0, fy = y - y0;
  int x1 = (x0 + 1) % w, y1 = (y0 + 1) % h; x0 = (x0 + w) % w; y0 = (y0 + h) % h;
  float4 a = f(x0, y0), b = f(x1, y0), c = f(x0, y1), d = f(x1, y1), r; float wa = (1 - fx) * (1 - fy), wb = fx * (1 - fy), wc = (1 - fx) * fy, wd = fx * fy;
  r.x = a.x * wa + b.x * wb + c.x * wc + d.x * wd; r.y = a.y * wa + b.y * wb + c.y * wc + d.y * wd; r.z = a.z * wa + b.z * wb + c.z * wc + d.z * wd; r.w = a.w * wa + b.w * wb + c.w * wc + d.w * wd; return r;
}
HD float4 imgFetch(const KScene& S, int i, float u, float v) { const KImage& I = S.imgs[i]; return bilin(I.w, I.h, u, v, [&](int x, int y) { return texelAt(I, x, y); }); }
HD float4 envFetch(const KScene& S, float u, float v) { v = clampf(v, .5f / S.envH, 1 - .5f / S.envH); return bilin(S.envW, S.envH, u, v, [&](int x, int y) { return S.envPx[(size_t)y * S.envW + x]; }); }
#endif

// ---------------------------------------------------------------- 텍스처 노드
#ifdef __CUDACC__
#define SG_NOINLINE static __device__ __noinline__
#else
#define SG_NOINLINE static
#endif
struct TexCtx { float2 uv0, uv1; v3 P, N, Pw; float cosV; uint32_t rObj = 0, elem = 0, poly = 0; int mid = 0, aoN = 0; int aoId[4]; float aoV[4]; };  // P,N = 물체 공간

HD float n3hash(int x, int y, int z) { return hash32((uint32_t)x * 73856093u ^ (uint32_t)y * 19349663u ^ (uint32_t)z * 83492791u) * 2.3283064e-10f; }
HD float noise3(v3 p) {
  int x = (int)floorf(p.x), y = (int)floorf(p.y), z = (int)floorf(p.z); float fx = p.x - x, fy = p.y - y, fz = p.z - z;
  fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy); fz = fz * fz * (3 - 2 * fz);
  float a = mix(mix(n3hash(x, y, z), n3hash(x + 1, y, z), fx), mix(n3hash(x, y + 1, z), n3hash(x + 1, y + 1, z), fx), fy);
  float b = mix(mix(n3hash(x, y, z + 1), n3hash(x + 1, y, z + 1), fx), mix(n3hash(x, y + 1, z + 1), n3hash(x + 1, y + 1, z + 1), fx), fy);
  return mix(a, b, fz);
}
#include "noise_table.h"
// 3ds Max의 Noise 맵과 같은 무늬(4차원 기울기 노이즈, 넷째 축은 Phase). 표는 noise_table.h
HD float mxNoise4(v3 p, float w) {
  float q[4], g[4]; q[0] = p.x; q[1] = p.y; q[2] = p.z; q[3] = w; int c[4]; for (int i = 0; i < 4; i++) { float f = floorf(q[i]); c[i] = (int)f; q[i] -= f; g[i] = q[i] * q[i] * (3 - 2 * q[i]); }
  float s = 0; for (int x = 0; x < 2; x++) { int a = kMxPerm[(c[0] + x) & 511]; float wx = x ? g[0] : 1 - g[0], dx = q[0] - x;
    for (int y = 0; y < 2; y++) { int b = kMxPerm[(a + c[1] + y) & 511]; float wy = wx * (y ? g[1] : 1 - g[1]), dy = q[1] - y;
      for (int z = 0; z < 2; z++) { int d = kMxPerm[(b + c[2] + z) & 511] + c[3]; float wz = wy * (z ? g[2] : 1 - g[2]), dz = q[2] - z; const float *u = kMxGrad[d & 511], *v = kMxGrad[(d + 1) & 511];
        s += wz * ((1 - g[3]) * (dx * u[0] + dy * u[1] + dz * u[2] + q[3] * u[3]) + g[3] * (dx * v[0] + dy * v[1] + dz * v[2] + (q[3] - 1) * v[3])); } } }
  return s;
}
// mode 1 보통, 2 프랙털, 3 난류. m: levels, low, high, phase, 좌표(0 물체, 1 월드, 2 UV). 좌표를 바꾸는 행렬은 texA가 가리키는 노드에 있다
SG_NOINLINE float mxNoise(const SgTexNode& t, const SgTexNode& q, v3 a, v3 shift) {
  v3 p = V(q.m[0] * a.x + q.m[1] * a.y + q.m[2] * a.z + q.add[0], q.m[3] * a.x + q.m[4] * a.y + q.m[5] * a.z + q.add[1], q.mul[0] * a.x + q.mul[1] * a.y + q.mul[2] * a.z + q.add[2]) + shift; float r = 0;
  if (t.mode == 1) r = .5f * (1 + mxNoise4(p, t.m[3])); else { float f = 1, l = t.m[0]; for (int i = 0; i < 12 && l > 0; i++) { float k = mxNoise4(p * f, t.m[3]) / f; if (t.mode == 3) k = fabsf(k); r += l >= 1 ? k : l * k; l -= 1; f *= 2; } if (t.mode == 2) r = .5f * (r + 1); }
  if (t.m[1] < t.m[2]) r = (r - t.m[1]) / (t.m[2] - t.m[1]); return sat(r);
}
// 3ds Max의 noise3와 같은 무늬(3차원 기울기 노이즈)
HD float mxNoise3(float px, float py, float pz) {
  float q[3], g[3]; q[0] = px; q[1] = py; q[2] = pz; int c[3]; for (int i = 0; i < 3; i++) { float f = floorf(q[i]); c[i] = (int)f; q[i] -= f; g[i] = q[i] * q[i] * (3 - 2 * q[i]); }
  float s = 0; for (int x = 0; x < 2; x++) { int a = kMxPerm[(c[0] + x) & 511]; float wx = x ? g[0] : 1 - g[0], dx = q[0] - x;
    for (int y = 0; y < 2; y++) { int b = kMxPerm[(a + c[1] + y) & 511] + c[2]; float wy = wx * (y ? g[1] : 1 - g[1]), dy = q[1] - y; const float *u = kMxGrad3[b & 511], *v = kMxGrad3[(b + 1) & 511];
      s += wy * ((1 - g[2]) * (dx * u[0] + dy * u[1] + q[2] * u[2]) + g[2] * (dx * v[0] + dy * v[1] + (q[2] - 1) * v[2])); } }
  return s;
}
// 3ds Max의 Smoke 맵과 같은 무늬. m: 겹 수, 지수, -, phase, 좌표
SG_NOINLINE float mxSmoke(const SgTexNode& t, const SgTexNode& q, v3 a, v3 shift) {
  v3 p = V(q.m[0] * a.x + q.m[1] * a.y + q.m[2] * a.z + q.add[0], q.m[3] * a.x + q.m[4] * a.y + q.m[5] * a.z + q.add[1], q.mul[0] * a.x + q.mul[1] * a.y + q.mul[2] * a.z + q.add[2]) + shift; float r = 0, s = 1, k = t.m[3]; int n = imin2((int)t.m[0], 20);
  for (int i = 0; i < n; i++) { r += fabsf(mxNoise3(p.x + kMxSmokeVel[i][0] * k, p.y + kMxSmokeVel[i][1] * k, p.z + kMxSmokeVel[i][2] * k)) * s; p = p * 2.f; s *= .5f; k *= 2.4f; }
  return r >= 1 ? 1.f : powf(r, t.m[1]);
}
HD bool wrapUV(int f, float& u, float& v) {
  if (((f & SGTF_CLAMP_U) && (u < 0 || u > 1)) || ((f & SGTF_CLAMP_V) && (v < 0 || v > 1))) return false;
  if (f & SGTF_MIRROR_U) { float k = u - 2 * floorf(u * .5f); u = k > 1 ? 2 - k : k; }
  if (f & SGTF_MIRROR_V) { float k = v - 2 * floorf(v * .5f); v = k > 1 ? 2 - k : k; }
  return true;
}
HD float4 imgRaw(const KScene& S, const SgTexNode& t, float a, float b) {
  float4 z; z.x = z.y = z.z = z.w = 0; if (t.image < 0 || !wrapUV(t.flags, a, b)) return z;
  return imgFetch(S, t.image, a, 1.f - b);   // 이미지 원점은 왼쪽 위
}
// 무작위 기준(물체, 덩어리, 재질 번호, 칸) → 해시
HD uint32_t rndKey(int by, float seed, const TexCtx& c, int cx, int cy) {
  uint32_t h = hash32((uint32_t)(int)seed * 2654435761u + 77u);
  if (by == SGR_OBJECT) return hashCombine(h, c.rObj); if (by == SGR_ELEMENT) return hashCombine(hashCombine(h, c.rObj), c.elem + 1u); if (by == SGR_MTLID) return hashCombine(h, (uint32_t)c.mid + 5u); if (by == SGR_POLY) return hashCombine(hashCombine(h, c.rObj), c.poly * 2654435761u + 13u);
  return hashCombine(hashCombine(h, (uint32_t)cx + 9176u), (uint32_t)cy + 31337u);
}
HD float rnd01(uint32_t h, uint32_t i) { return (hashCombine(h, i) >> 8) * 5.9604644775390625e-8f; }
// 그림을 무작위로 밀고 돌리고 키워서 읽는다. 법선 맵은 돌린 만큼 방향도 되돌린다
HD float4 imgJit(const KScene& S, const SgTexNode& t, const SgTexNode& R, uint32_t h, float a, float b, float pa, float pb) {
  float rot = R.m[2] > 0 ? (R.colA[2] > 0 ? floorf(rnd01(h, 3) * 4) * .5f * SG_PI : 0.f) : (rnd01(h, 3) * 2 - 1) * R.colA[2] * 2 * SG_PI, cs = cosf(rot), sn = sinf(rot), sc = 1.f / fmax2(mix(R.colB[0], R.colB[1], rnd01(h, 4)), .01f);
  float fx = R.m[0] > 0 && rnd01(h, 5) < .5f ? -1.f : 1.f, fy = R.m[1] > 0 && rnd01(h, 6) < .5f ? -1.f : 1.f, x = (a - pa) * sc, y = (b - pb) * sc;
  float4 r = imgRaw(S, t, fx * (cs * x - sn * y) + pa + rnd01(h, 1) * R.colA[0], fy * (sn * x + cs * y) + pb + rnd01(h, 2) * R.colA[1]);
  if (t.flags & SGTF_NORMAL) { float g = t.flags & SGTF_NFLIP ? -1.f : 1.f, nx = (r.x * 2 - 1) * fx, ny = (r.y * 2 - 1) * g * fy; r.x = (cs * nx + sn * ny) * .5f + .5f; r.y = (-sn * nx + cs * ny) * g * .5f + .5f; }
  return r;
}
// 자동 타일: 세모 격자의 꼭짓점마다 그림을 무작위로 밀고 돌려 놓고, 가까운 세 장을 가장자리가 흐려지게 섞는다. 네모 칸이 없어 반복이 보이지 않는다
HD float4 imgStoch(const KScene& S, const SgTexNode& t, const SgTexNode& R, const TexCtx& c, float a, float b) {
  float k = 1.f / fmax2(R.m[3], .01f), sx = (a - .57735027f * b) * k, sy = 1.15470054f * b * k, bx = floorf(sx), by = floorf(sy), fx = sx - bx, fy = sy - by, fz = 1 - fx - fy; int s = fz < 0 ? 1 : 0; float s2 = 2.f * s - 1;
  float w[3]; w[0] = -fz * s2; w[1] = s - fy * s2; w[2] = s - fx * s2; int vx[3], vy[3]; vx[0] = (int)bx + s; vy[0] = (int)by + s; vx[1] = (int)bx + s; vy[1] = (int)by + 1 - s; vx[2] = (int)bx + 1 - s; vy[2] = (int)by + s;
  float g = mix(12.f, 1.f, clampf(R.colB[2], 0.f, 1.f)), sum = 0; for (int i = 0; i < 3; i++) { w[i] = powf(fmax2(w[i], 0.f), g); sum += w[i]; }
  float4 r; r.x = r.y = r.z = r.w = 0; float tot = 0;
  for (int i = 0; i < 3; i++) { float q = w[i] / fmax2(sum, 1e-30f); if (q < .002f) continue; float4 e = imgJit(S, t, R, rndKey(SGR_TILE, R.scale, c, vx[i], vy[i]), a, b, (vx[i] + .5f * vy[i]) / k, vy[i] * .8660254f / k); r.x += e.x * q; r.y += e.y * q; r.z += e.z * q; r.w += e.w * q; tot += q; }
  if (tot > 0) { tot = 1 / tot; r.x *= tot; r.y *= tot; r.z *= tot; r.w *= tot; } return r;
}
// 코드가 크므로 부르는 곳마다 복사되지 않게 따로 둔다(GPU 준비 시간이 크게 준다)
SG_NOINLINE float4 imgRand(const KScene& S, int id, const TexCtx& c, float a, float b) {
  const SgTexNode& t = S.texs[id]; const SgTexNode& R = S.texs[t.texM]; if (R.mode == SGR_STOCH) return imgStoch(S, t, R, c, a, b); if (R.mode != SGR_TILE) return imgJit(S, t, R, rndKey(R.mode, R.scale, c, 0, 0), a, b, .5f, .5f);
  // 칸마다 다르게: 이음매 근처에서는 이웃 칸과 섞는다
  int ca = (int)floorf(a), cb = (int)floorf(b); float fa = a - ca, fb = b - cb, hw = .5f * clampf(R.colB[2], 0.f, 1.f), wa = 0, wb = 0; int da = 0, db = 0;
  if (hw > 1e-4f) { if (fa < hw) { da = -1; wa = .5f * (1 - fa / hw); } else if (fa > 1 - hw) { da = 1; wa = .5f * (1 - (1 - fa) / hw); } if (fb < hw) { db = -1; wb = .5f * (1 - fb / hw); } else if (fb > 1 - hw) { db = 1; wb = .5f * (1 - (1 - fb) / hw); } wa = wa * wa * (3 - 2 * wa); wb = wb * wb * (3 - 2 * wb); }
  float4 r; r.x = r.y = r.z = r.w = 0;
  for (int i = 0; i < 4; i++) { float w = (i & 1 ? wa : 1 - wa) * (i & 2 ? wb : 1 - wb); if (w <= 0) continue; int x = ca + (i & 1 ? da : 0), y = cb + (i & 2 ? db : 0);
    float4 q = imgJit(S, t, R, rndKey(SGR_TILE, R.scale, c, x, y), a, b, x + .5f, y + .5f); r.x += q.x * w; r.y += q.y * w; r.z += q.z * w; r.w += q.w * w; }
  return r;
}
HD float4 imgNode(const KScene& S, const SgTexNode& t, float u, float v, const TexCtx& c) {
  float a = t.m[0] * u + t.m[1] * v + t.m[2], b = t.m[3] * u + t.m[4] * v + t.m[5]; return !ft(S, FT_UVR) || t.texM < 0 ? imgRaw(S, t, a, b) : imgRand(S, (int)(&t - S.texs), c, a, b);
}
HD float ior2F(float c, float eta) {       // 유전체 프레넬(eta = 투과/입사)
  c = sat(c); float s2 = (1 - c * c) / (eta * eta); if (s2 >= 1) return 1; float ct = sqrtf(1 - s2);
  float a = (c - eta * ct) / (c + eta * ct), b = (ct - eta * c) / (ct + eta * c); return .5f * (a * a + b * b);
}
// 이 노이즈를 쓰는 장면은 FT_TREE를 켠다. 안 쓰는 장면의 커널에 들어가면 렌더가 40%쯤 느려진다
SG_NOINLINE v3 mxLeaf(const KScene& S, const SgTexNode& t, const TexCtx& c) {
  v3 sh = V(0); if (ft(S, FT_UVR) && t.texM >= 0) { const SgTexNode& R = S.texs[t.texM]; if (R.mode != SGR_TILE) { uint32_t h = rndKey(R.mode, R.scale, c, 0, 0); sh = V(rnd01(h, 1), rnd01(h, 2), rnd01(h, 3)) * 200.f; } }
  int k = (int)t.m[4]; float2 uv = (t.flags & SGTF_UV1) ? c.uv1 : c.uv0; v3 p = k == 0 ? c.P : k == 1 ? c.Pw : V(uv.x, uv.y, 0); return mix(V(t.colA), V(t.colB), t.mode == 4 ? mxSmoke(t, S.texs[t.texA], p, sh) : mxNoise(t, S.texs[t.texA], p, sh));
}
HD float4 texLeaf(const KScene& S, int id, const TexCtx& c) {
  const SgTexNode& t = S.texs[id]; float4 r;
  if (t.type == SGT_IMAGE) {
    if (t.flags & SGTF_TRIPLANAR) {
      float k = 1.f / fmax2(t.scale, 1e-6f); v3 p = c.P * k, w = V(fabsf(c.N.x), fabsf(c.N.y), fabsf(c.N.z)); w = powv(w, 6); w = w / (w.x + w.y + w.z + 1e-9f);
      float4 a, b, d; a.x = a.y = a.z = a.w = 0; b = d = a; if (w.x > .001f) a = imgNode(S, t, c.N.x >= 0 ? p.y : -p.y, p.z, c); if (w.y > .001f) b = imgNode(S, t, c.N.y >= 0 ? -p.x : p.x, p.z, c); if (w.z > .001f) d = imgNode(S, t, p.x, p.y, c);
      r.x = a.x * w.x + b.x * w.y + d.x * w.z; r.y = a.y * w.x + b.y * w.y + d.y * w.z; r.z = a.z * w.x + b.z * w.y + d.z * w.z; r.w = a.w * w.x + b.w * w.y + d.w * w.z;
    } else { float2 uv = (t.flags & SGTF_UV1) ? c.uv1 : c.uv0; r = imgNode(S, t, uv.x, uv.y, c); }
  } else if (ft(S, FT_TREE) && t.type == SGT_NOISE && t.mode > 0) { v3 q = mxLeaf(S, t, c); r.x = q.x; r.y = q.y; r.z = q.z; r.w = 1;
  } else if (t.type == SGT_NOISE) {
    v3 p = c.P * (1.f / fmax2(t.scale, 1e-6f)); if (ft(S, FT_UVR) && t.texM >= 0) { const SgTexNode& R = S.texs[t.texM]; if (R.mode != SGR_TILE) { uint32_t h = rndKey(R.mode, R.scale, c, 0, 0); p += V(rnd01(h, 1), rnd01(h, 2), rnd01(h, 3)) * 200.f; } } float f = 0, a = .5f; for (int i = 0; i < 4; i++) { f += a * noise3(p); p = p * 2.03f; a *= .5f; }
    f = sat((f / .9375f - .5f) * t.power + .5f); v3 q = mix(V(t.colA), V(t.colB), f); r.x = q.x; r.y = q.y; r.z = q.z; r.w = 1;
  } else { r.x = t.colA[0]; r.y = t.colA[1]; r.z = t.colA[2]; r.w = 1; }
  if (t.channel >= 0) { float g = t.channel == 0 ? r.x : t.channel == 1 ? r.y : t.channel == 2 ? r.z : t.channel == 3 ? r.w : lum(V(r.x, r.y, r.z)); r.x = r.y = r.z = g; }
  if (t.flags & SGTF_INVERT) { r.x = 1 - r.x; r.y = 1 - r.y; r.z = 1 - r.z; }
  r.x = r.x * t.mul[0] + t.add[0]; r.y = r.y * t.mul[1] + t.add[1]; r.z = r.z * t.mul[2] + t.add[2]; return r;
}
HD float mixCh(float a, float b, int m) {
  if (m == SGM_COLORBURN) return a >= 1 ? 1.f : b <= 0 ? 0.f : fmax2(0.f, 1 - (1 - a) / b); if (m == SGM_LINEARBURN) return fmax2(0.f, a + b - 1); if (m == SGM_COLORDODGE) return a <= 0 ? 0.f : b >= 1 ? 1.f : fmin2(1.f, a / (1 - b));
  if (m == SGM_SOFTLIGHT) return b < .5f ? 2 * a * b + a * a * (1 - 2 * b) : 2 * a * (1 - b) + sqrtf(fmax2(a, 0.f)) * (2 * b - 1); if (m == SGM_HARDLIGHT) return b < .5f ? 2 * a * b : 1 - 2 * (1 - a) * (1 - b); return a + b - 2 * a * b; /* EXCLUSION */
}
HD v3 mixMode(v3 a, v3 b, int m, float k) {
  v3 r = b;
  if (m == SGM_MULTIPLY) r = a * b; else if (m == SGM_ADD) r = a + b; else if (m == SGM_SCREEN) r = V(1) - (V(1) - a) * (V(1) - b);
  else if (m == SGM_OVERLAY) { r.x = a.x < .5f ? 2 * a.x * b.x : 1 - 2 * (1 - a.x) * (1 - b.x); r.y = a.y < .5f ? 2 * a.y * b.y : 1 - 2 * (1 - a.y) * (1 - b.y); r.z = a.z < .5f ? 2 * a.z * b.z : 1 - 2 * (1 - a.z) * (1 - b.z); }
  else if (m >= SGM_SUBTRACT) { float* q = &r.x; const float *x = &a.x, *y = &b.x; for (int i = 0; i < 3; i++) q[i] = m == SGM_SUBTRACT ? x[i] - y[i] : m == SGM_DIFFERENCE ? fabsf(x[i] - y[i]) : m == SGM_DARKEN ? fmin2(x[i], y[i]) : m == SGM_LIGHTEN ? fmax2(x[i], y[i]) : m == SGM_AVERAGE ? (x[i] + y[i]) * .5f : mixCh(x[i], y[i], m); }
  r = mix(a, r, k); if (m == SGM_SUBTRACT) r = V(fmax2(r.x, 0.f), fmax2(r.y, 0.f), fmax2(r.z, 0.f)); return r;   // 빼기는 섞은 뒤에 0에서 자른다(3ds Max와 같은 차례)
}
// 색상(바퀴), 채도, 밝기, 대비, 감마. 색은 눈에 보이는 값(감마 2.2)에서, 거칠기 같은 값은 그대로 계산한다
HD v3 ccApply(v3 c, float hue, float sa, float bri, float con, float gam, bool data) {
  v3 s = data ? c : powv(c, 1 / 2.2f);
  if (hue != 0) { float a = hue * 2 * SG_PI, k = cosf(a), n = sinf(a) * .57735027f, o = (1 - k) / 3; s = V(s.x * (k + o) + s.y * (o - n) + s.z * (o + n), s.x * (o + n) + s.y * (k + o) + s.z * (o - n), s.x * (o - n) + s.y * (o + n) + s.z * (k + o)); }
  if (sa != 1) { float y = lum(s); s = V(y) + (s - V(y)) * sa; }
  s = s * bri; if (con != 1) s = (s - V(.5f)) * con + V(.5f); if (gam != 1) s = powv(s, 1 / fmax2(gam, .01f));
  s = V(fmax2(s.x, 0), fmax2(s.y, 0), fmax2(s.z, 0)); return data ? s : powv(s, 2.2f);
}
HD bool isLeafTex(int ty) { return ty == SGT_IMAGE || ty == SGT_NOISE || ty == SGT_CONST || ty == SGT_UVRAND; }
// 겹친 맵을 스택으로 계산한다(GPU에서는 재귀를 쓰지 않는다)
struct TexFr { int id, st; float k; uint32_t h; v3 a; };
SG_NOINLINE v3 texTree(const KScene& S, int id, const TexCtx& c) {
  TexFr st[8]; int n = 1; st[0].id = id; st[0].st = 0; v3 r = V(0);
#define SG_CHILD(i, def) { int _i = i; if (_i < 0) r = def; else if (n < 8) { st[n].id = _i; st[n].st = 0; n++; } else r = def; continue; }
  for (int guard = 0; n > 0 && guard < 512; guard++) {
    TexFr& f = st[n - 1]; const SgTexNode& t = S.texs[f.id];
    if (isLeafTex(t.type)) { float4 q = texLeaf(S, f.id, c); r = V(q.x, q.y, q.z); n--; continue; }
    if (t.type == SGT_CC) {
      if (f.st == 0) { f.st = 1; SG_CHILD(t.texA, V(t.colA)) }
      v3 q = ccApply(r, t.colB[0], t.colB[1], t.scale, t.colB[2], t.power, (t.flags & SGTF_DATA) != 0) * V(t.mul); if (t.flags & SGTF_INVERT) q = V(1) - q; r = mix(r, q, t.amount); n--; continue;
    }
    if (t.type == SGT_MULTI) {
      if (f.st == 0) {
        int cx = 0, cy = 0; if (t.mode == SGR_TILE) { float a = t.m[0] * c.uv0.x + t.m[1] * c.uv0.y + t.m[2], b = t.m[3] * c.uv0.x + t.m[4] * c.uv0.y + t.m[5]; cy = (int)floorf(b); a += cy * t.ior; cx = (int)floorf(a); }
        f.h = rndKey(t.mode, t.scale, c, cx, cy); f.st = 1; if (t.image <= 0) { r = V(t.colA); continue; }
        uint32_t i = (t.flags & SGTF_SEQ) ? (t.mode == SGR_MTLID ? (uint32_t)c.mid : t.mode == SGR_TILE ? (uint32_t)(cx + cy) + 0x40000000u : f.h) : hash32(f.h ^ 0x5bd1e995u); const SgTexNode& q = S.texs[t.texA + i % (uint32_t)t.image]; SG_CHILD(q.texA, V(q.colA))
      }
      if (t.colB[0] != 0 || t.colB[1] != 0 || t.colB[2] != 0 || t.power != 0) r = ccApply(r, (rnd01(f.h, 11) * 2 - 1) * t.colB[0], fmax2(0.f, 1 + (rnd01(f.h, 12) * 2 - 1) * t.colB[1]), fmax2(0.f, 1 + (rnd01(f.h, 13) * 2 - 1) * t.colB[2]), 1, exp2f((rnd01(f.h, 14) * 2 - 1) * t.power), (t.flags & SGTF_DATA) != 0);
      n--; continue;
    }
    if (t.type == SGT_LAYERS) {   // 아래층부터 하나씩 쌓는다. h 층 번호, a 쌓인 색, st 1 마스크 → 2 맵 → 3 섞기
      if (f.st == 0) { f.h = 0; f.a = V(0); f.st = 1; } const SgTexNode& q = S.texs[t.texA + ((int)f.h < t.image ? (int)f.h : 0)];
      if (f.st == 3) { f.a = mixMode(f.a, r, q.mode, f.k); f.h++; f.st = 1; continue; }
      if (f.st == 1) { if ((int)f.h >= t.image) { r = f.a * V(t.mul) + V(t.add); n--; continue; } f.st = 2; SG_CHILD(q.texM, V(1)) }
      f.k = sat(q.amount * lum(r)); if (!(f.k > 0)) { f.h++; f.st = 1; continue; } f.st = 3; SG_CHILD(q.texA, V(q.colA))
    }
    // 두 입력을 섞는 노드: FALLOFF, MIX, AO
    if (f.st == 0) { f.st = 1; if (t.type == SGT_MIX) SG_CHILD(t.texM, V(1)) r = V(1); }
    int md = t.type == SGT_MIX ? t.mode : SGM_MIX;
    if (f.st == 1) {
      if (t.type == SGT_MIX) f.k = t.amount * lum(r); else if (t.type == SGT_FALLOFF) f.k = t.mode == 1 ? ior2F(c.cosV, t.ior) : powf(1 - sat(c.cosV), fmax2(t.power, .01f));
      else { f.k = 1; for (int i = 0; i < c.aoN; i++) if (c.aoId[i] == f.id) f.k = 1 - c.aoV[i]; }
      f.st = 2; if (md == SGM_MIX && f.k >= 1) { r = V(0); continue; } SG_CHILD(t.texA, V(t.colA))
    }
    if (f.st == 2) { f.a = r; f.st = 3; if (f.k <= 0) { r = V(0); continue; } SG_CHILD(t.texB, V(t.colB)) }
    r = f.k <= 0 ? f.a : mixMode(f.a, r, md, f.k); if (t.type == SGT_MIX) r = r * V(t.mul) + V(t.add); n--;
  }
#undef SG_CHILD
  return r;
}
HD v3 texEval(const KScene& S, int id, const TexCtx& c) { if (!ft(S, FT_TREE) || isLeafTex(S.texs[id].type)) { float4 r = texLeaf(S, id, c); return V(r.x, r.y, r.z); } return texTree(S, id, c); }
HD v3 par3(const KScene& S, const SgParam& p, const TexCtx& c) { v3 v = V(p.v); return p.tex < 0 ? v : mix(v, texEval(S, p.tex, c), p.amt); }
HD float par1(const KScene& S, const SgParam& p, const TexCtx& c) { return p.tex < 0 ? p.v[0] : mix(p.v[0], lum(texEval(S, p.tex, c)), p.amt); }

// ---------------------------------------------------------------- 표면 정보
struct Surf {
  v3 P, Ps, ng, N, T, B; v3 base, spec, edge, transCol, translCol, sheen, emit, sigma;
  float sss; v3 sssD; float metal, ax, ay, ior, trans, transl, coat, aCoat, coatIor, sheenR; float opacity; float eta; // eta = 투과쪽/입사쪽
  bool thin, entering, deltaS, deltaC; int mat, inst, group; float eps;
};
struct Geo { v3 P, Ps, ng, ns; TexCtx tc; v3 dpdu; float hand; int mat; const SgInstance* I; bool front; float eps; };

HD void geoAt(const KScene& S, const Hit& h, v3 wo, bool full, Geo& g) {
  const SgInstance& I = S.insts[h.inst]; const KMesh& M = S.meshes[I.mesh]; const uint32_t* id = M.idx + 3 * h.prim; g.I = &I;
  v3 a = V(M.P + 3 * id[0]), b = V(M.P + 3 * id[1]), c = V(M.P + 3 * id[2]); float w = 1 - h.u - h.v;
  v3 po = a * w + b * h.u + c * h.v, no = cross(b - a, c - a); g.tc.P = po; g.P = xfP(I.xform, po); g.tc.Pw = g.P;
  { v3 ab = xfV(I.xform, b - a), ac = xfV(I.xform, c - a); auto mx = [](v3 q) { return fmax2(fabsf(q.x), fmax2(fabsf(q.y), fabsf(q.z))); }; g.eps = 1e-6f * fmax2(fmax2(mx(g.P), mx(V(I.xform[3], I.xform[7], I.xform[11]))), fmax2(mx(ab), mx(ac))); }
  g.ng = norm(xfN(I.xform, norm(no))); g.front = dot(g.ng, wo) > 0;
  const uint32_t* on = M.octN + 3 * h.prim; v3 na = octDec(on[0]), nb = octDec(on[1]), nc = octDec(on[2]); v3 nso = na * w + nb * h.u + nc * h.v;
  g.ns = norm(xfN(I.xform, nso)); g.tc.N = norm(nso); if (dot(g.ns, g.ng) < 0) g.ns = -g.ns;
  g.tc.cosV = fabsf(dot(g.ns, wo)); g.Ps = g.P; g.tc.rObj = I.rnd; g.tc.elem = M.elem ? M.elem[h.prim] : 0; g.tc.poly = M.poly ? M.poly[h.prim] : h.prim; g.tc.mid = M.mat[h.prim]; g.tc.aoN = 0;
  g.tc.uv0.x = g.tc.uv0.y = 0; g.tc.uv1 = g.tc.uv0;
  if (M.uv0) { const float* t = M.uv0 + 6 * h.prim; g.tc.uv0.x = t[0] * w + t[2] * h.u + t[4] * h.v; g.tc.uv0.y = t[1] * w + t[3] * h.u + t[5] * h.v; g.tc.uv1 = g.tc.uv0; }
  if (M.uv1) { const float* t = M.uv1 + 6 * h.prim; g.tc.uv1.x = t[0] * w + t[2] * h.u + t[4] * h.v; g.tc.uv1.y = t[1] * w + t[3] * h.u + t[5] * h.v; }
  g.mat = I.matCount > 0 ? S.matTable[I.matOffset + M.mat[h.prim] % I.matCount] : 0;
  if (!full) return;
  // 셰이딩 터미네이터 보정(Hanika 2021): 볼록한 곡면에서 시작점을 들어 올린다
  v3 d0 = po - a, d1 = po - b, d2 = po - c; float fl = dot(no, nso) < 0 ? -1.f : 1.f; float side = 1; v3 nf = norm(no) * fl; side = sat((fmin2(dot(na, nf), fmin2(dot(nb, nf), dot(nc, nf))) - .8f) * 8);   // 상자를 통째로 한 스무딩 그룹으로 묶으면 법선이 크게 기울어, 들어 올린 점이 벽을 뚫고 나간다
  float e0 = fmin2(0, dot(d0, na) * fl * side), e1 = fmin2(0, dot(d1, nb) * fl * side), e2 = fmin2(0, dot(d2, nc) * fl * side);
  g.Ps = xfP(I.xform, po - (na * (e0 * w) + nb * (e1 * h.u) + nc * (e2 * h.v)) * fl);
  g.dpdu = V(0, 0, 0); g.hand = 1;
  if (M.uv0) {
    const float* t = M.uv0 + 6 * h.prim; float du1 = t[2] - t[0], dv1 = t[3] - t[1], du2 = t[4] - t[0], dv2 = t[5] - t[1], det = du1 * dv2 - du2 * dv1;
    if (fabsf(det) > 1e-20f) { g.dpdu = xfV(I.xform, ((b - a) * dv2 - (c - a) * dv1) * (1 / det)); if (dot(cross(g.ns, g.dpdu), xfV(I.xform, ((c - a) * du1 - (b - a) * du2) * (1 / det))) < 0) g.hand = -1; } // 좌우로 뒤집힌 UV
  }
}
// 여러 재질을 겹친 Blend 재질: 마스크 확률로 한 층을 고른다. 광선별 재질은 광선 종류(ray: 0 카메라 1 GI·그림자 2 반사 3 굴절)로 고른다
HD int resolveMat(const KScene& S, int m, const TexCtx& c, float r, int ray = 0) {
  for (int d = 0; d < 4 && (S.mats[m].blendN > 0 || (S.mats[m].flags & SGMF_SWITCH)); d++) {
    const SgMaterial& M = S.mats[m]; int pick = -1;
    if (M.flags & SGMF_SWITCH) { pick = M.blendMat[ray]; if (pick < 0) pick = M.blendMat[0]; if (pick < 0 || pick == m) break; m = pick; continue; }
    for (int i = M.blendN - 1; i >= 0; i--) { float k = sat(par1(S, M.blendMask[i], c)); if (M.blendMat[i] >= 0 && r < k) { pick = M.blendMat[i]; r = k > 0 ? r / k : 0; break; } r = k < 1 ? (r - k) / (1 - k) : 0; }
    if (pick < 0) break; m = pick;
  }
  return m;
}
// 월드 방향을 물체 공간으로(행렬의 역). 돌리거나 키운 물체에서도 범프의 방향이 맞는다
HD v3 toObj(const float* m, v3 d) { v3 a = V(m[0], m[4], m[8]), b = V(m[1], m[5], m[9]), c = V(m[2], m[6], m[10]), bc = cross(b, c); float t = dot(a, bc); if (fabsf(t) < 1e-20f) return d; return V(dot(bc, d), dot(cross(c, a), d), dot(cross(a, b), d)) * (1 / t); }
HD void surfAt(const KScene& S, const Hit& h, const Geo& g, int mat, v3 wo, float minRough, Surf& s) {
  const SgMaterial& M = S.mats[mat]; const TexCtx& c = g.tc; s.mat = mat; s.inst = h.inst; s.group = M.group;
  s.P = g.P; s.Ps = g.Ps; s.eps = g.eps; s.entering = g.front; s.thin = (M.flags & SGMF_THIN) != 0; float f = g.front ? 1.f : -1.f; s.ng = g.ng * f; s.N = g.ns * f; if (!g.front) s.Ps = g.P;
  v3 t = g.dpdu - s.N * dot(g.dpdu, s.N); if (dot(t, t) < 1e-16f) basis(s.N, s.T, s.B); else { s.T = norm(t); s.B = cross(s.N, s.T); }
  if (M.normalTex >= 0) {
    v3 n = texEval(S, M.normalTex, c) * 2.f - V(1); if (M.flags & SGMF_NORMAL_FLIP_G) n.y = -n.y; if (M.flags & SGMF_NORMAL_FLIP_R) n.x = -n.x;
    s.N = norm(s.T * (n.x * M.normalAmt * f) + s.B * (n.y * M.normalAmt * g.hand) + s.N * fmax2(n.z, .05f)); // s.B는 뒷면에서 이미 뒤집혀 있다
  }
  if (M.bumpTex >= 0 && M.bumpAmt != 0) {          // 높이 차분. 텍스처 좌표 간격은 이미지 크기에 맞춘다
    const SgTexNode* tn = &S.texs[M.bumpTex]; for (int i = 0; i < 12 && !isLeafTex(tn->type); i++) { int q = tn->type == SGT_LAYERS ? tn->texB : tn->texA >= 0 || tn->type != SGT_MIX ? tn->texA : tn->texB >= 0 ? tn->texB : tn->texM; if (q < 0) break; tn = &S.texs[q]; } if (tn->type == SGT_MULTI || (tn->type == SGT_CONST && tn->texA >= 0)) tn = &S.texs[tn->texA];
    float du = 1.f / 1024, rs = 1; if (tn->type == SGT_IMAGE && tn->image >= 0) { rs = fmax2(fabsf(tn->m[0]) + fabsf(tn->m[1]), 1e-4f); du = 1.f / (S.imgs[tn->image].w * rs); }
    float lu = length(g.dpdu); float e = lu > 0 ? lu * du : 1e-3f / S.unitMeters * .1f; const float st = tn->type == SGT_NOISE && tn->mode > 0 ? .1f : .05f; /* 3ds Max는 무늬 한 칸의 1/10 간격으로 기울기를 잰다. 더 촘촘히 재면 잔물결이 원본보다 거칠어진다 */ if (tn->type == SGT_NOISE) { if (tn->mode > 0 && tn->m[4] > 1.5f) { du = tn->scale * st; if (lu > 0) e = lu * du; } else e = tn->scale * st; }
    TexCtx a = c, b = c; v3 bt = norm(cross(g.ns, s.T));
    a.uv0.x += du; a.uv1.x += du; b.uv0.y += du; b.uv1.y += du; a.P += toObj(g.I->xform, s.T) * e; b.P += toObj(g.I->xform, bt) * e; a.Pw += s.T * e; b.Pw += bt * e;
    float h0 = lum(texEval(S, M.bumpTex, c)), hx = lum(texEval(S, M.bumpTex, a)), hy = lum(texEval(S, M.bumpTex, b));
    float k = M.bumpAmt * (.001f / S.unitMeters) / e;   // bumpAmt 1 = 높이 1mm
    if (M.flags & SGMF_BUMP_REL) k = M.bumpAmt / (tn->type == SGT_IMAGE ? tn->flags & SGTF_TRIPLANAR ? e * rs / fmax2(tn->scale, 1e-6f) : du * rs : st);   // 높이가 텍스처 한 장의 크기에 비례한다(V-Ray, 3ds Max 방식)
    v3 gr = s.T * ((hx - h0) * k) + bt * ((hy - h0) * k); float gl = length(gr); if (gl > 3) gr = gr * (3 / gl); s.N = norm(s.N - gr * 1.f);
  }
  if (dot(s.N, wo) < .02f) s.N = norm(s.N + wo * (.02f - dot(s.N, wo)));
  if (M.bumpTex >= 0 || M.normalTex >= 0) { // 요철로 기운 면의 거울 반사가 면 아래로 들어가면 빛을 잃어 물결에 검은 줄이 생긴다. 반사가 면 위로 나갈 만큼만 법선을 되돌린다
    v3 r0 = s.N * (2 * dot(s.N, wo)) - wo; float up = dot(r0, s.ng), lo = fmin2(.01f, .9f * dot(wo, s.ng)); if (lo > 0 && up < lo) s.N = norm(wo + norm(r0 + s.ng * (lo - up))); }
  s.T = norm(s.T - s.N * dot(s.T, s.N)); s.B = cross(s.N, s.T);
  s.base = vsat(par3(S, M.base, c)); s.metal = sat(par1(S, M.metal, c)); s.spec = par3(S, M.spec, c); s.edge = V(M.edge);
  s.trans = sat(par1(S, M.trans, c)) * (1 - s.metal); s.transCol = vsat(par3(S, M.transColor, c)); s.transl = sat(par1(S, M.transl, c)); s.translCol = s.transl > 0 ? vsat(par3(S, M.translColor, c)) : V(0);
  float r = sat(par1(S, M.rough, c)); s.deltaS = r < .03f && minRough <= 0; r = fmax2(r, minRough); float al = fmax2(r * r, .0009f), an = clampf(par1(S, M.aniso, c), -.95f, .95f);
  if (fabsf(an) > .01f) { float as = sqrtf(1 - .9f * fabsf(an)); s.ax = al / as; s.ay = al * as; if (an < 0) { float q = s.ax; s.ax = s.ay; s.ay = q; }
    float ro = par1(S, M.anisoRot, c) * 2 * SG_PI, cr = cosf(ro), sr = sinf(ro); v3 T = s.T * cr + s.B * sr; s.B = s.B * cr - s.T * sr; s.T = T; } else s.ax = s.ay = al;
  s.ior = fmax2(M.ior, 1.0001f); s.eta = s.thin || s.entering ? s.ior : 1.f / s.ior;
  s.coat = sat(par1(S, M.coat, c)); float cr = s.coat > 0 ? sat(par1(S, M.coatRough, c)) : 0; s.deltaC = cr < .03f && minRough <= 0; cr = fmax2(cr, minRough); s.aCoat = fmax2(cr * cr, .0009f); s.coatIor = fmax2(M.coatIor, 1.0001f);
  s.sheen = par3(S, M.sheen, c); s.sheenR = fmax2(M.sheenRough, .1f);
  s.emit = (M.flags & SGMF_EMISSIVE) ? par3(S, M.emission, c) * M.emissionMul : V(0); s.opacity = 1;
  s.sss = !ft(S, FT_SSS) || s.thin ? 0.f : sat(par1(S, M.sss, c)); if (M.sssRadius <= 0) s.sss = 0; if (s.sss > 0) { auto dm = [](float a, float l) { float q = a - .8f; return fmax2(l, 0.f) / (1.9f - a + 3.5f * q * q); }; float lo = M.sssRadius * .002f; s.sssD = V(fmax2(dm(s.base.x, M.sssRadius * M.sssColor[0]), lo), fmax2(dm(s.base.y, M.sssRadius * M.sssColor[1]), lo), fmax2(dm(s.base.z, M.sssRadius * M.sssColor[2]), lo)); }
  s.sigma = V(0); if (M.absorbDist > 0 && !s.thin) { v3 a = V(clampf(M.absorbColor[0], .001f, 1), clampf(M.absorbColor[1], .001f, 1), clampf(M.absorbColor[2], .001f, 1)); s.sigma = -vlog(a) / M.absorbDist; }
}

// ---------------------------------------------------------------- BSDF
HD float ggxD(v3 h, float ax, float ay) { float x = h.x / ax, y = h.y / ay, d = x * x + y * y + h.z * h.z; return 1.f / (SG_PI * ax * ay * d * d); }
HD float ggxL(v3 w, float ax, float ay) { float x = ax * w.x, y = ay * w.y; return .5f * (sqrtf(1 + (x * x + y * y) / fmax2(w.z * w.z, 1e-12f)) - 1); }
HD v3 vndf(v3 wo, float ax, float ay, float2 u) {   // Dupuy & Benyoub 2023
  v3 w = norm(V(ax * wo.x, ay * wo.y, wo.z)); float ph = 2 * SG_PI * u.x, z = (1 - u.y) * (1 + w.z) - w.z, st = sqrtf(sat(1 - z * z));
  v3 h = V(st * cosf(ph), st * sinf(ph), z) + w; return norm(V(ax * h.x, ay * h.y, fmax2(h.z, 1e-6f)));
}
#ifdef __CUDACC__
#define SG_TABLE static __constant__ const
#else
#define SG_TABLE static const
#endif
#include "ggx_table.h"
HD float2 ggxE(float rough, float c) {              // x: F=1일 때 반사율, y: 프레넬 가중 반사율
  float x = sqrtf(sat(c)) * (GGX_TN - 1), y = sat(rough) * (GGX_TN - 1); int i = imin2((int)x, GGX_TN - 2), j = imin2((int)y, GGX_TN - 2); x -= i; y -= j; float2 r;
  const int k = j * GGX_TN + i;
  r.x = mix(mix(ggxTab[k][0], ggxTab[k + 1][0], x), mix(ggxTab[k + GGX_TN][0], ggxTab[k + GGX_TN + 1][0], x), y);
  r.y = mix(mix(ggxTab[k][1], ggxTab[k + 1][1], x), mix(ggxTab[k + GGX_TN][1], ggxTab[k + GGX_TN + 1][1], x), y); return r;
}
struct BsdfW { float pC, pS, pD, pT, pL, pX; float eDiel, eCoat; v3 comp; };
HD v3 fresMetal(const Surf& s, float c) { float m = 1 - sat(c), m2 = m * m; return mix(s.base, s.edge, m2 * m2 * m); }
HD float specF0(const Surf& s) { float q = (s.ior - 1) / (s.ior + 1); return q * q; }
HD void bsdfWeights(const Surf& s, v3 wo, BsdfW& w) {
  float c = fmax2(dot(wo, s.N), .001f), ro = sqrtf(sqrtf(s.ax * s.ay)), f0 = specF0(s);
  w.eCoat = s.coat * (s.coat > 0 ? ior2F(c, s.coatIor) : 0.f);
  float2 e = ggxE(ro, c); float ess = clampf(e.x, .3f, 1.f);
  w.eDiel = sat((f0 * (e.x - e.y) + e.y) * (1 + f0 * (1 / ess - 1))) * sat(maxc(s.spec)) * (1 - s.metal);
  v3 F0 = mix(V(f0), s.base, s.metal); w.comp = V(1) + F0 * (1 / ess - 1);
  float rest = 1 - w.eCoat; float sp = s.metal * fmax2(maxc(s.base), .1f) + (1 - s.metal) * (s.trans > 0 ? mix(w.eDiel, ior2F(c, s.eta), s.trans) : w.eDiel);
  float di = (1 - s.metal) * (1 - s.trans) * (1 - w.eDiel); float tr = s.trans * (1 - (s.trans > 0 ? ior2F(c, s.eta) : 0.f));
  w.pC = w.eCoat; w.pS = rest * sp; w.pX = rest * di * (1 - s.transl) * s.sss * fmax2(maxc(s.base), .05f); w.pD = rest * di * (1 - s.transl) * (1 - s.sss) * fmax2(maxc(s.base), .05f) + (maxc(s.sheen) > 0 ? .1f : 0.f); w.pL = rest * di * s.transl * fmax2(maxc(s.translCol), .05f); w.pT = rest * tr;
  float q = w.pC + w.pS + w.pD + w.pL + w.pT + w.pX; q = q > 0 ? 1 / q : 0; w.pX *= q; w.pC *= q; w.pS *= q; w.pD *= q; w.pL *= q; w.pT *= q;
}
struct BsdfE { v3 diff, spec, refr, transl; float pdf; };  // 각각 cos 포함
HD v3 toL(const Surf& s, v3 w) { return V(dot(w, s.T), dot(w, s.B), dot(w, s.N)); }
HD v3 toW(const Surf& s, v3 w) { return s.T * w.x + s.B * w.y + s.N * w.z; }

HD BsdfE bsdfEval(const Surf& s, const BsdfW& w, v3 woW, v3 wiW) {
  BsdfE r; r.diff = r.spec = r.refr = r.transl = V(0); r.pdf = 0; v3 wo = toL(s, woW), wi = toL(s, wiW); if (wo.z <= 0) return r;
  bool gUp = dot(wiW, s.ng) > 0; float rest = 1 - w.eCoat;
  if (wi.z > 0 && gUp) {
    v3 h = norm(wo + wi); float voh = fmax2(dot(wo, h), 1e-6f);
    if (w.pD > 0) { v3 d = s.base * (SG_INVPI * (1 - s.metal) * (1 - s.trans) * (1 - s.transl) * (1 - s.sss) * (1 - w.eDiel) * rest);
      if (maxc(s.sheen) > 0) { float a = s.sheenR, sn = sqrtf(sat(1 - h.z * h.z)), D = (2 + 1 / a) * powf(fmax2(sn, 1e-4f), 1 / a) / (2 * SG_PI); d += s.sheen * (D / (4 * (wi.z + wo.z - wi.z * wo.z)) * rest); }
      r.diff = d * wi.z; r.pdf += w.pD * wi.z * SG_INVPI; }
    if (!s.deltaS && w.pS > 0) {
      float D = ggxD(h, s.ax, s.ay), L1 = ggxL(wo, s.ax, s.ay), L2 = ggxL(wi, s.ax, s.ay); v3 F = s.spec * (ior2F(voh, s.trans > 0 ? s.eta : s.ior) * (1 - s.metal)) + fresMetal(s, voh) * s.metal;
      r.spec += F * w.comp * (D / ((1 + L1 + L2) * 4 * wo.z) * rest); r.pdf += w.pS * D / ((1 + L1) * 4 * wo.z); }
    if (!s.deltaC && w.pC > 0) { float D = ggxD(h, s.aCoat, s.aCoat), L1 = ggxL(wo, s.aCoat, s.aCoat), L2 = ggxL(wi, s.aCoat, s.aCoat);
      r.spec += V(s.coat * ior2F(voh, s.coatIor) * D / ((1 + L1 + L2) * 4 * wo.z)); r.pdf += w.pC * D / ((1 + L1) * 4 * wo.z); }
  } else if (wi.z < 0 && !gUp) {
    if (w.pL > 0) { r.transl = s.translCol * (SG_INVPI * (1 - s.metal) * (1 - s.trans) * s.transl * (1 - w.eDiel) * rest * -wi.z); r.pdf += w.pL * -wi.z * SG_INVPI; }
    if (w.pT > 0 && !s.deltaS) {
      if (s.thin) { v3 wr = V(wi.x, wi.y, -wi.z), h = norm(wo + wr); float voh = fmax2(dot(wo, h), 1e-6f), D = ggxD(h, s.ax, s.ay), L1 = ggxL(wo, s.ax, s.ay), L2 = ggxL(wr, s.ax, s.ay);
        r.refr = s.transCol * (s.trans * (1 - ior2F(voh, s.ior)) * D / ((1 + L1 + L2) * 4 * wo.z) * rest); r.pdf += w.pT * D / ((1 + L1) * 4 * wo.z); }
      else { v3 h = norm(wo + wi * s.eta); if (h.z < 0) h = -h; float oh = dot(wo, h), ih = dot(wi, h);
        if (oh > 0 && ih < 0) { float D = ggxD(h, s.ax, s.ay), L1 = ggxL(wo, s.ax, s.ay), L2 = ggxL(wi, s.ax, s.ay), q = oh + s.eta * ih, j = fabsf(ih) * s.eta * s.eta / fmax2(q * q, 1e-12f);
          v3 tc = s.entering ? s.transCol : V(1); r.refr = tc * (s.trans * (1 - ior2F(oh, s.eta)) * D * oh * j / ((1 + L1 + L2) * wo.z) * rest); r.pdf += w.pT * D * oh * j / ((1 + L1) * wo.z); } } }
  }
  return r;
}
enum { LB_DIFF = 0, LB_SPEC, LB_REFR, LB_TRANSL };
struct BsdfS { v3 wi, f, qs, qr; float pdf; int lobe; bool delta; };    // f = 값*cos/pdf, qs와 qr은 f에서 반사와 굴절이 차지하는 몫
HD bool bsdfSample(const Surf& s, const BsdfW& w, v3 woW, float ul, float2 u, BsdfS& o) {
  v3 wo = toL(s, woW), wi; o.delta = false; o.qs = o.qr = V(0); float rest = 1 - w.eCoat;
  if (ul < w.pC) {
    o.lobe = LB_SPEC; if (s.deltaC) { o.delta = true; o.wi = toW(s, V(-wo.x, -wo.y, wo.z)); o.pdf = 0; o.f = V(s.coat * ior2F(wo.z, s.coatIor) / w.pC); return dot(o.wi, s.ng) > 0; }
    wi = reflectv(wo, vndf(wo, s.aCoat, s.aCoat, u)); if (wi.z <= 0) return false;
  } else if ((ul -= w.pC) < w.pS) {
    o.lobe = LB_SPEC; if (s.deltaS) { o.delta = true; o.wi = toW(s, V(-wo.x, -wo.y, wo.z)); o.pdf = 0;
      o.f = (s.spec * (ior2F(wo.z, s.trans > 0 ? s.eta : s.ior) * (1 - s.metal)) + fresMetal(s, wo.z) * s.metal) * (rest / w.pS); return dot(o.wi, s.ng) > 0; }
    wi = reflectv(wo, vndf(wo, s.ax, s.ay, u)); if (wi.z <= 0) return false;
  } else if ((ul -= w.pS) < w.pD) { o.lobe = LB_DIFF; float2 d = diskSample(u); wi = V(d.x, d.y, sqrtf(fmax2(1 - d.x * d.x - d.y * d.y, 1e-8f)));
  } else if ((ul -= w.pD) < w.pL) { o.lobe = LB_TRANSL; float2 d = diskSample(u); wi = V(d.x, d.y, -sqrtf(fmax2(1 - d.x * d.x - d.y * d.y, 1e-8f)));
  } else {
    if (w.pT <= 0) return false; o.lobe = LB_REFR; v3 h = s.deltaS ? V(0, 0, 1) : vndf(wo, s.ax, s.ay, u); float c = dot(wo, h); if (c <= 0) return false;
    if (s.thin) { wi = s.deltaS ? -wo : reflectv(wo, h); if (!s.deltaS) { if (wi.z <= 0) return false; wi.z = -wi.z; } }
    else { float s2 = (1 - c * c) / (s.eta * s.eta); if (s2 >= 1) return false; wi = h * (c / s.eta - sqrtf(1 - s2)) - wo * (1 / s.eta); if (wi.z >= 0) return false; }
    if (s.deltaS) { o.delta = true; o.pdf = 0; o.wi = norm(toW(s, wi)); o.f = (s.thin || s.entering ? s.transCol : V(1)) * (s.trans * (1 - ior2F(c, s.thin ? s.ior : s.eta)) * rest / w.pT); return dot(o.wi, s.ng) < 0; }
  }
  o.wi = norm(toW(s, wi)); BsdfE e = bsdfEval(s, w, woW, o.wi); o.pdf = e.pdf; if (e.pdf <= 1e-12f) return false; v3 t = e.diff + e.spec + e.refr + e.transl, m = V(fmax2(t.x, 1e-20f), fmax2(t.y, 1e-20f), fmax2(t.z, 1e-20f)); o.f = t / e.pdf; o.qs = e.spec / m; o.qr = e.refr / m; return true;
}

// ---------------------------------------------------------------- 조명
HD float2 envUV(const KScene& S, v3 d) { // Z가 위쪽. v=0 이 천정
  float x = d.x * S.envRotC - d.y * S.envRotS, y = d.x * S.envRotS + d.y * S.envRotC; float2 r;
  r.x = .5f + atan2f(y, x) * (.5f * SG_INVPI); r.y = acosf(clampf(d.z, -1, 1)) * SG_INVPI; return r;
}
HD v3 envDir(const KScene& S, float u, float v) {
  float p = (u - .5f) * 2 * SG_PI, t = v * SG_PI, st = sinf(t), x = st * cosf(p), y = st * sinf(p); return V(x * S.envRotC + y * S.envRotS, -x * S.envRotS + y * S.envRotC, cosf(t));
}
HD v3 envL(const KScene& S, v3 d) { float2 uv = envUV(S, d); float4 f = envFetch(S, uv.x, uv.y); return V(f.x, f.y, f.z); }
HD v3 bgL(const KScene& S, v3 d) { // 따로 정한 배경.
  if (S.bgOverride == 1) return S.bg * (1 / fmax2(S.cam.exposureMul, 1e-12f)); if (S.bgOverride != 2 || S.bgImg < 0) return V(0);
  float x = d.x * S.bgRotC - d.y * S.bgRotS, y = d.x * S.bgRotS + d.y * S.bgRotC; float4 f = imgFetch(S, S.bgImg, .5f + atan2f(y, x) * (.5f * SG_INVPI), acosf(clampf(d.z, -1, 1)) * SG_INVPI); v3 c = V(f.x, f.y, f.z) * S.bg; return finite3(c) ? c : V(0);
}
HD float envPdf(const KScene& S, v3 d) {
  if (S.pEnv <= 0) return 0; float2 uv = envUV(S, d); int x = imin2((int)(uv.x * S.envW), S.envW - 1), y = imin2((int)(uv.y * S.envH), S.envH - 1);
  float st = sqrtf(fmax2(1 - d.z * d.z, 1e-8f)); return S.pEnv * S.envAlias[(size_t)y * S.envW + x].pdf * S.envW * S.envH / (2 * SG_PI * SG_PI * st);
}
HD v3 lightEmit(const KScene& S, const SgLight& l, v3 wToLight, float2 uv) { // wToLight: 음영점 → 조명
  v3 L = V(l.L); if (l.type == SGL_TRI) return L;
  if (l.type != SGL_SPHERE) { float c = -dot(wToLight, V(l.n)); if (c <= 0) { if (!(l.flags & SGLF_TWOSIDED)) return V(0); c = -c; }
    if (l.directional > 0) { float e = 1.f / fmax2(1.02f - l.directional, .02f) - 1.f; L = L * (powf(c, e) * (e + 2) * .5f); } }
  if (l.spotCos0 > -1) { float c = -dot(wToLight, V(l.n)); float t = sat((c - l.spotCos1) / fmax2(l.spotCos0 - l.spotCos1, 1e-5f)); L = L * (t * t * (3 - 2 * t)); }
  if (l.ies >= 0) { float c = -dot(wToLight, V(l.n)); v3 x = norm(V(l.u)), y = norm(V(l.v)); float th = acosf(clampf(c, -1, 1)) * SG_INVPI, ph = atan2f(-dot(wToLight, y), -dot(wToLight, x)) * (.5f * SG_INVPI); if (ph < 0) ph += 1;
    const KImage& I = S.imgs[l.ies]; L = L * imgFetch(S, l.ies, clampf(th, .5f / I.w, 1 - .5f / I.w), clampf(ph, .5f / I.h, 1 - .5f / I.h)).x; }
  if (l.tex >= 0) { TexCtx c; c.uv0 = c.uv1 = uv; c.P = c.Pw = V(0); c.N = V(0, 0, 1); c.cosV = 1; L = L * texEval(S, l.tex, c); }
  return L;
}
struct LSample { v3 wi, L; float dist, pdf; int group, flags; bool env; };
// ---- 조명 트리(Conty & Kulla 2018). 밝기만 보지 않고, 가깝고 이쪽을 향한 조명 묶음을 더 자주 고른다
// 묶음 하나가 P에 줄 수 있는 빛의 어림값. N: 면의 법선, two: 뒤에서 오는 빛도 받는 면(투과)
HD float lnImp(const KLNode& n, v3 P, v3 N, bool two) {
  if (!(n.pw > 0)) return 0; v3 lo = V(n.lo), hi = V(n.hi), dv = (lo + hi) * .5f - P; float r2 = .25f * dot(hi - lo, hi - lo), d2 = dot(dv, dv), f = 1;
  if (d2 > r2 && d2 > 1e-30f) {   // 묶음 밖에 있을 때만 방향을 따진다
    v3 wl = dv * (1 / sqrtf(d2)); float sb = sqrtf(r2 / d2), cb = sqrtf(fmax2(0.f, 1 - r2 / d2)); bool t2 = n.cosO >= 2; float co = t2 ? n.cosO - 4 : n.cosO;
    if (co > -1) { float cw = -dot(octDec(n.axis), wl); if (t2) cw = fabsf(cw); float sw = sqrtf(fmax2(0.f, 1 - cw * cw)), so = sqrtf(fmax2(0.f, 1 - co * co));
      float cx = cw > co ? 1.f : cw * co + sw * so, sx = cw > co ? 0.f : sw * co - cw * so, cp = cx > cb ? 1.f : cx * cb + sx * sb; if (!(cp > n.cosE)) return 0; if (n.cosE >= 0) f = cp; }   // 빛줄기 밖이거나 조명이 등을 돌리고 있다
    float ci = dot(N, wl); if (two) ci = fabsf(ci); float si = sqrtf(fmax2(0.f, 1 - ci * ci)), cq = ci > cb ? 1.f : ci * cb + si * sb; if (!(cq > 0)) return 0; f *= cq;   // 면의 뒤쪽에 있다
  }
  return n.pw * f / fmax2(fmax2(d2, r2), 1e-30f);
}
// u로 조명 하나를 고르고 그 확률을 준다. 줄 빛이 없으면 -1
HD int ltSample(const KScene& S, v3 P, v3 N, bool two, float u, float& pdf) {
  int i = 0; pdf = 1; uint32_t h = f2u(u) * 0x9e3779b1u; float used = 1;
  for (int d = 0; d < 33; d++) { const KLNode& n = S.lnodes[i];
    if (n.child < 0) { int f = ~n.child, lo = 0, hi = n.cnt - 1; if (hi <= 0) return (int)S.lord[f]; while (lo < hi) { int m = (lo + hi) >> 1; if (u < S.lcdf[f + m]) hi = m; else lo = m + 1; } pdf *= S.lcdf[f + lo] - (lo ? S.lcdf[f + lo - 1] : 0.f); return pdf > 0 ? (int)S.lord[f + lo] : -1; }   // 잎: 묶인 삼각형 가운데 밝기로 하나
    float a = lnImp(S.lnodes[n.child], P, N, two), b = lnImp(S.lnodes[n.child + 1], P, N, two), t = a + b; if (!(t > 0)) return -1; float p = a / t;
    if (u < p) { i = n.child; pdf *= p; used *= p; u = u / p; } else { i = n.child + 1; pdf *= 1 - p; used *= 1 - p; u = (u - p) / fmax2(1 - p, 1e-20f); }
    if (used < .02f) { h = hash32(h + (uint32_t)d); u = (h >> 8) * 5.9604644775390625e-8f; used = 1; } /* 좁은 갈래로 들어가면 u의 자릿수가 바닥나므로 새로 뽑는다 */ u = clampf(u, 0.f, .99999994f); }
  return -1; }
// 같은 자리에서 조명 i가 골라질 확률
HD float ltPdf(const KScene& S, v3 P, v3 N, bool two, int light) {
  uint32_t bits = S.lbits[light]; int i = 0; float pdf = 1;
  for (int d = 0; d < 33; d++) { const KLNode& n = S.lnodes[i]; if (n.child < 0) return pdf * S.lpin[light];
    float a = lnImp(S.lnodes[n.child], P, N, two), b = lnImp(S.lnodes[n.child + 1], P, N, two), t = a + b; if (!(t > 0)) return 0; bool r = ((bits >> d) & 1) != 0; pdf *= (r ? b : a) / t; i = n.child + (r ? 1 : 0); }
  return 0; }
HD float lightSel(const KScene& S, v3 P, v3 N, bool two, int i) { return S.pLocal * (S.lnodes ? S.lMix * S.lightAlias[i].pdf + (1 - S.lMix) * ltPdf(S, P, N, two, i) : S.lightAlias[i].pdf); }
// 반사나 굴절에 비치지 않게 한 조명: 앞의 재질에서 온 빛 가운데 남길 몫
HD v3 hideK(int fl, int lobe, bool delta, v3 qs, v3 qr) {
  if (!(fl & (SGLF_NOREFL | SGLF_NOREFR))) return V(1); bool a = (fl & SGLF_NOREFL) != 0, b = (fl & SGLF_NOREFR) != 0;
  if (delta) return V((a && lobe == LB_SPEC) || (b && lobe == LB_REFR) ? 0.f : 1.f); v3 k = V(1); if (a) k = k - qs; if (b) k = k - qr; return V(fmax2(k.x, 0), fmax2(k.y, 0), fmax2(k.z, 0)); }
HD void triVerts(const KScene& S, const SgLight& l, v3& a, v3& b, v3& c) {
  const SgInstance& I = S.insts[l.inst]; const KMesh& M = S.meshes[I.mesh]; const uint32_t* id = M.idx + 3 * l.prim; a = xfP(I.xform, V(M.P + 3 * id[0])); b = xfP(I.xform, V(M.P + 3 * id[1])); c = xfP(I.xform, V(M.P + 3 * id[2]));
}
HD v3 triEmit(const KScene& S, const SgLight& l, float u, float v) {
  const SgInstance& I = S.insts[l.inst]; const KMesh& M = S.meshes[I.mesh]; int m = S.matTable[I.matOffset + M.mat[l.prim] % I.matCount]; const SgMaterial& T = S.mats[m]; if (T.emission.tex < 0) return V(T.emission.v) * T.emissionMul;
  TexCtx c; c.uv0.x = c.uv0.y = 0; float w = 1 - u - v; if (M.uv0) { const float* t = M.uv0 + 6 * l.prim; c.uv0.x = t[0] * w + t[2] * u + t[4] * v; c.uv0.y = t[1] * w + t[3] * u + t[5] * v; } c.uv1 = c.uv0; c.P = c.Pw = V(0); c.N = V(0, 0, 1); c.cosV = 1;
  return par3(S, T.emission, c) * T.emissionMul;
}
HD float lightPdfDir(const SgLight& l, float selPdf, v3 from, v3 wi, float dist, v3 nl) {
  if (l.type == SGL_SPHERE) { float d2 = dot(V(l.p) - from, V(l.p) - from), r2 = l.radius * l.radius; if (d2 <= r2 * 1.0001f) return 0; float s2 = r2 / d2, omc = s2 < 1e-3f ? .5f * s2 : 1 - sqrtf(1 - s2); return selPdf / (2 * SG_PI * omc); }
  float c = fabsf(dot(nl, wi)); return c < 1e-6f ? 0 : selPdf * dist * dist / (c * l.area);
}
HD bool sampleLight(const KScene& S, v3 P, v3 N, bool two, float us, float2 u, LSample& o) { o.flags = 0; o.env = false;
  if (us < S.pLocal) {
    us /= S.pLocal; int i = -1; float sp = 0, tp = -1; if (S.lnodes && us >= S.lMix) { i = ltSample(S, P, N, two, (us - S.lMix) / (1 - S.lMix), tp); if (i < 0) return false; } else { if (S.lnodes) us /= S.lMix; float x = us * S.nLights; i = imin2((int)x, S.nLights - 1); float fr = S.nLights > 4096 ? u2f((hash32(f2u(us) ^ 0x9e3779b9u) >> 9) | 0x3f800000u) - 1.f : x - i; /* 조명이 아주 많으면(삼각형이 많은 발광 물체) 난수 하나의 자릿수로는 번호를 정하고 남는 소수가 몇 단계뿐이라 표의 확률과 다르게 뽑힌다. 그때는 소수를 따로 만든다 */ if (fr >= S.lightAlias[i].q) i = S.lightAlias[i].alias; }
    sp = S.lightAlias[i].pdf; if (S.lnodes) sp = S.lMix * sp + (1 - S.lMix) * (tp >= 0 ? tp : ltPdf(S, P, N, two, i));
    const SgLight& l = S.lights[i]; float sel = S.pLocal * sp; o.group = l.group; o.flags = l.flags;
    if (l.type == SGL_SPHERE) { v3 d = V(l.p) - P; float d2 = dot(d, d), r2 = l.radius * l.radius; if (d2 <= r2 * 1.0001f) return false; float di = sqrtf(d2), s2 = r2 / d2, omc = s2 < 1e-3f ? .5f * s2 : 1 - sqrtf(1 - s2), ct = 1 - u.x * omc, st = sqrtf(fmax2(0, 1 - ct * ct)), ph = 2 * SG_PI * u.y;
      v3 w = d / di, a, b; basis(w, a, b); o.wi = norm(a * (st * cosf(ph)) + b * (st * sinf(ph)) + w * ct); o.dist = di * ct - sqrtf(fmax2(0, r2 - d2 * st * st)); o.pdf = sel / (2 * SG_PI * omc); float2 q; q.x = q.y = .5f; o.L = lightEmit(S, l, o.wi, q); return o.dist > 0 && maxc(o.L) > 0; }
    v3 q, n; float2 uv = u; v3 Le;
    if (l.type == SGL_TRI) { v3 a, b, c; triVerts(S, l, a, b, c); float su = sqrtf(u.x), b1 = 1 - su, b2 = u.y * su; q = a * (1 - b1 - b2) + b * b1 + c * b2; n = norm(cross(b - a, c - a)) * l.radius; uv.x = b1; uv.y = b2; if (!(l.flags & SGLF_TWOSIDED) && dot(n, q - P) >= 0) return false; }
    else if (l.type == SGL_DISK) { float2 d = diskSample(u); q = V(l.p) + V(l.u) * d.x + V(l.v) * d.y; n = V(l.n); uv.x = d.x * .5f + .5f; uv.y = d.y * .5f + .5f; }
    else { q = V(l.p) + V(l.u) * (2 * u.x - 1) + V(l.v) * (2 * u.y - 1); n = V(l.n); }
    v3 d = q - P; float d2 = dot(d, d); if (d2 < 1e-12f) return false; o.dist = sqrtf(d2); o.wi = d / o.dist; o.pdf = lightPdfDir(l, sel, P, o.wi, o.dist, n); if (o.pdf <= 0) return false;
    Le = l.type == SGL_TRI ? triEmit(S, l, uv.x, uv.y) : lightEmit(S, l, o.wi, uv); o.L = Le; return maxc(Le) > 0;
  }
  us -= S.pLocal;
  if (us < S.pSun) { float ct = 1 - u.x * (1 - S.sunCos), st = sqrtf(fmax2(0, 1 - ct * ct)), ph = 2 * SG_PI * u.y; v3 a, b; basis(S.sunDir, a, b); o.wi = norm(a * (st * cosf(ph)) + b * (st * sinf(ph)) + S.sunDir * ct); o.L = S.sunL; o.dist = 1e30f; o.pdf = S.pSun / (2 * SG_PI * (1 - S.sunCos)); o.group = S.sunGroup; return true; }
  if (S.pEnv <= 0) return false; us = sat((us - S.pSun) / S.pEnv); float xr = us * S.envH, xc = u.x * S.envW; int r = imin2((int)xr, S.envH - 1), c = imin2((int)xc, S.envW - 1), i = r * S.envW + c; if (xc - c >= S.envAlias[i].q) i = S.envAlias[i].alias;   /* 줄은 us로, 칸은 u.x로 고른다. 난수 하나(24비트)로 840만 칸의 번호와 칸 안의 선택을 함께 정하면 자릿수가 모자라, 다섯 칸에 하나는 뽑히지 않고 표의 확률과 다르게 뽑혀 창으로 드는 빛이 어두워졌다 */
  float uu = ((i % S.envW) + fmin2(fmax2(xr - r, 0.f), .999999f)) / S.envW, vv = ((i / S.envW) + u.y) / S.envH; o.wi = envDir(S, uu, vv); o.pdf = envPdf(S, o.wi); o.L = envL(S, o.wi); o.dist = 1e30f; o.group = S.envGroup; o.flags = S.envVisible; o.env = true; return o.pdf > 0 && maxc(o.L) > 0;
}

// ---------------------------------------------------------------- 광선 보조
// 단면 상자 안의 물체를 잘라 낸다. 잘렸으면 다음 탐색을 시작할 거리를 준다
HD bool clipped(const KScene& S, v3 o, v3 d, float t, int inst, float& skip) {
  if (!S.nClips || !(S.insts[inst].vis & SGV_CLIPPABLE)) return false; v3 p = o + d * t;
  for (int i = 0; i < S.nClips; i++) { v3 q = xfP(S.clips[i].inv, p); bool in = fabsf(q.x) <= 1 && fabsf(q.y) <= 1 && fabsf(q.z) <= 1; if (in != (S.clips[i].invert != 0)) { skip = t * 1.000001f + 1e-5f * (fabsf(t) + 1); return true; } }
  return false;
}
// 투명하거나 구멍 난 면을 그림자 광선이 지날 때 남는 빛
// born: 유리 속에서 출발한 그림자 광선이다(유리 면에서 안쪽으로 낸 직접광). 유리 밖으로 나가는 면에서 막는다. 직선으로는 굴절과 전반사를 맞출 수 없어 간유리가 몇 배 밝아지기 때문이다. 그 빛은 나가는 면에서 굴절로 정확히 계산한다
#define GLASS_F .55f   /* 곧게 지나는 유리의 반사 손실 비율. V-Ray 7로 잰 값: 굴절률 1.2, 1.517, 2.0, 3.0인 유리판을 지난 하늘빛이 0.982, 0.954, 0.914, 0.840배이고 반사색이 검으면 1.0배. 프레넬 반사를 그대로 빼면 0.966, 0.916, 0.846, 0.722배로 어둡다 */
HD v3 shadowPass(const KScene& S, const SgMaterial& M, const Geo& g, v3 d, float t, float& enterT, bool& inside, bool born = false) {
  float op = sat(par1(S, M.opacity, g.tc)); v3 th = V(0); float tr0 = sat(par1(S, M.trans, g.tc)) * (1 - sat(par1(S, M.metal, g.tc)));
  if (tr0 > 0 && !(S.caustics && (M.flags & SGMF_CAUSTICS))) {
    bool thin = (M.flags & SGMF_THIN) != 0; bool fromIn = born && !thin && !g.front; float F = fromIn ? 1.f : (!thin && !g.front) ? 0.f : GLASS_F * sat(par1(S, M.spec, g.tc)) * ior2F(fabsf(dot(g.ns, d)), fmax2(M.ior, 1.0001f)); /* 두께 있는 유리는 들어가는 면에서만 반사 손실을 뺀다. V-Ray 7로 잰 값: 8mm 유리판을 지난 하늘빛이 굴절률 1.517에서 91%, 2.0에서 88% 남는다. 나오는 면에서 한 번 더 빼면 80%, 68%가 되어 창 안쪽이 어두워졌다 */ th = V(tr0 * (1 - F)); if (thin || g.front) th *= vsat(par3(S, M.transColor, g.tc));
    if (!thin && M.absorbDist > 0) { if (g.front) { enterT = t; inside = true; } else { v3 a = V(clampf(M.absorbColor[0], .001f, 1), clampf(M.absorbColor[1], .001f, 1), clampf(M.absorbColor[2], .001f, 1)); th *= vexp(vlog(a) * ((t - (inside ? enterT : 0)) / M.absorbDist)); /* 흡수는 꺾이지 않은 곧은 길이로 센다. V-Ray 7로 잰 값: 절반을 흡수하는 깊이 10mm인 8mm 유리판이 하늘빛을 0.415배로 줄인다(곧은 길이 0.42, 꺾인 길이 0.51) */ inside = false; } }
  }
  return V(1 - op) + th * op;
}
// 들어 올린 출발점 so에서 빛의 같은 점을 겨눈다. 방향을 그대로 두면 빛나는 물체 속까지 들어가 스스로 그림자가 진다
HD float aimLight(v3 P, const LSample& l, v3 so, float eps, v3& d) { d = l.wi; if (l.dist > 1e29f) return 1e30f; v3 q = P + l.wi * l.dist - so; float L = length(q); if (L > 1e-20f) d = q / L; return L - fmax2(L * 1e-5f, 8 * eps); }
template <class Tr> HD v3 shadowT(const KScene& S, Tr& tr, v3 o, v3 d, float dist, bool born = false) {
  tr.stat(6); int mask = VM_TRANSP; if (!S.nClips) { if (tr.occluded(o, d, dist, VM_OPAQUE)) { tr.stat(11); return V(0); } if (!S.hasTransp) return V(1); } else mask = VM_TRANSP | VM_OPAQUE;
  v3 T = V(1); float tmin = 0; float enterT = 0; bool inside = false;
  for (int i = 0; i < 32; i++) {
    Hit h; if (!tr.closest(o, d, tmin, dist, mask, h)) return T; tr.stat(7); float sk; if (clipped(S, o, d, h.t, h.inst, sk)) { tmin = sk; continue; }
    Geo g; geoAt(S, h, -d, false, g); int m = g.mat; const SgMaterial* M = &S.mats[m];
    if (M->blendN > 0 || (M->flags & SGMF_SWITCH)) { m = resolveMat(S, m, g.tc, u2f((hash32(h.prim * 31 + f2u(h.u)) >> 9) | 0x3f800000u) - 1.f, 1); M = &S.mats[m]; }
    T *= shadowPass(S, *M, g, d, h.t, enterT, inside, born); born = false; if (maxc(T) < 1e-4f) return V(0); tmin = h.t * 1.000001f + 1e-5f;
  }
  return V(0);
}

// Matte 면이 받는 빛 가운데 가려지지 않은 몫(0 = 완전한 그림자, 1 = 그림자 없음). 빛 몇 개를 골라 빛의 세기로 가중한 평균을 낸다(하나만 고르면 그림자가 자글자글하다)
template <class Tr> HD float matteVis(const KScene& S, Tr& tr, const Surf& s, Rng& rng, Wrng&) {
  if (!(S.pLocal + S.pSun + S.pEnv > 0)) return 1; const int n = 4; float ws = 0, wv = 0; float2 u0 = rng.next2(); float s0 = rng.next(); v3 so = offsetRay(s.P, s.ng, s.eps);
  for (int i = 0; i < n; i++) { LSample ls; float2 u; u.x = u0.x + i * .754877666f; u.x -= floorf(u.x); u.y = u0.y + i * .569840291f; u.y -= floorf(u.y);
    if (!sampleLight(S, s.P, s.N, false, (i + s0) / n * .9999999f, u, ls)) continue; float c = dot(ls.wi, s.N); if (!(c > 0) || !(ls.pdf > 0)) continue; float w = lum(ls.L) * c / ls.pdf; if (!(w > 0) || !(w < 1e30f)) continue;
    v3 sd; float sl = aimLight(s.P, ls, so, s.eps, sd); ws += w; wv += w * sat(lum(shadowT(S, tr, so, sd, sl))); }
  return ws > 0 ? wv / ws : 1;
}

// ---------------------------------------------------------------- 가려짐(AO, 때, 닳은 모서리)과 표면 아래 산란
// 재질이 쓰는 AO 맵의 값을 미리 구해 문맥에 담는다
template <class Tr> HD void aoPrep(const KScene& S, Tr& tr, const Hit& h, Geo& g, int mat, int depth, Rng& rng) {
  const SgMaterial& M = S.mats[mat]; TexCtx& c = g.tc;
  for (int i = 0; i < 4 && M.aoTex[i] >= 0 && c.aoN < 4; i++) {
    int id = M.aoTex[i]; bool have = false; for (int k = 0; k < c.aoN; k++) have |= c.aoId[k] == id; if (have) continue; const SgTexNode& t = S.texs[id];
    float rad = t.scale; if (t.texM >= 0) rad *= lum(texEval(S, t.texM, c));
    if (t.m[3] > 0) { v3 p = c.P * (1.f / fmax2(t.m[4], 1e-6f)); float f = 0, a = .5f; for (int k = 0; k < 4; k++) { f += a * noise3(p); p = p * 2.03f; a *= .5f; } f = sat((f / .9375f - .5f) * 2.5f + .5f); rad *= mix(1.f, 2 * f, t.m[3]); }
    float occ = 0; v3 ng = g.front ? g.ng : -g.ng, ns = g.front ? g.ns : -g.ns, T, B; basis(ns, T, B); int n = depth == 0 ? imax2(t.image, 1) : 1;
    if (rad > 0) for (int k = 0; k < n; k++) { float2 q = diskSample(rng.next2()); float sp = t.ior; q.x *= sp; q.y *= sp; v3 l = T * q.x + B * q.y + ns * sqrtf(fmax2(0, 1 - q.x * q.x - q.y * q.y));
      for (int e = 0; e < 2; e++) { if (t.mode != 2 && t.mode != e) continue; v3 d = norm((e ? -l : l) + V(t.m)), nn = e ? -ng : ng; if (dot(d, nn) <= 0) continue;
        Hit a; if (tr.closest(offsetRay(g.P, nn, g.eps), d, 0, rad, VM_OPAQUE | VM_TRANSP, a) && (!(t.flags & SGTF_SAMEOBJ) || a.inst == h.inst)) occ += t.power > 0 ? powf(sat(1 - a.t / rad), t.power) : 1.f; } }
    c.aoId[c.aoN] = id; c.aoV[c.aoN++] = sat(occ / n * t.amount);
  }
}
// 되튀는 광선의 시작점. 법선 쪽으로 띄우면서 왔던 쪽으로도 조금 물러난다. 벽과 바닥이 맞닿은 선 위에서 반올림 때문에 벽 바깥에 서는 일을 막는다
HD v3 leavePt(v3 p, v3 n, v3 wo, float e) { return offsetRay(p, n, e) + wo * (2 * e); }
// 유리나 조명을 지나칠 때 바로 그 자리에 붙어 있는 불투명한 면을 함께 건너뛰지 않게 찾는다
template <class Tr> HD bool tieOpaque(const KScene& S, Tr& tr, v3 o, v3 d, float t, float t0, int vmask, Hit& h) {
  tr.stat(8); if (!tr.closest(o, d, fmax2(t0, t * .999999f - 1e-5f), t * 1.000002f + 2e-5f, VM_OPAQUE, h)) return false;
  int v = S.insts[h.inst].vis; return (vmask & VM_CAMERA ? v & SGV_CAMERA : vmask & VM_REFLECT ? v & SGV_REFLECT : vmask & VM_REFRACT ? ((v >> 1) ^ (v >> 5)) & 1 : v & SGV_GI) != 0; }
// 유리를 뚫고 나가는 방향의 바로 뒤에 불투명한 면이 붙어 있는지(유리가 벽에 딱 붙은 경우)
template <class Tr> HD bool behindTie(const KScene& S, Tr& tr, const Surf& s, v3 wi, v3& o, Hit& h) {
  if (!(S.mats[s.mat].flags & SGMF_TRANSPARENT)) return false; tr.stat(9); o = offsetRay(s.P, s.ng, s.eps); float c = fmax2(fabsf(dot(wi, s.ng)), .02f); return tr.closest(o, wi, 0, fmax2(8 * s.eps, length(o - s.P) * 3) / c, VM_OPAQUE, h); }
HD float burley(float r, float d) { r = fmax2(r, 1e-3f * d); float e = expf(-r / (3 * d)); return (e * e * e + e) / (8 * SG_PI * d * r); }
// 들어간 빛이 나오는 점을 찾는다(Christensen-Burley 2015). 색은 base 그대로라 견본과 같은 색이 된다
template <class Tr> HD bool sssExit(const KScene& S, Tr& tr, const Surf& s, Rng& rng, Wrng& wr, Surf& e, v3& W) {
  float2 u = rng.next2(), u2 = rng.next2(); v3 X, Y, Z; bool axN = u.x < .5f; if (axN) { Z = s.N; X = s.T; Y = s.B; u.x *= 2; } else if (u.x < .75f) { Z = s.T; X = s.B; Y = s.N; u.x = (u.x - .5f) * 4; } else { Z = s.B; X = s.N; Y = s.T; u.x = (u.x - .75f) * 4; }
  float ds[3] = {s.sssD.x, s.sssD.y, s.sssD.z}; int ch = imin2((int)(u.x * 3), 2); float d = ds[ch], r = u.y < .25f ? -d * logf(fmax2(u.y * 4, 1e-7f)) : -3 * d * logf(fmax2((u.y - .25f) / .75f, 1e-7f)), dm = fmax2(ds[0], fmax2(ds[1], ds[2])), rm = 16 * dm; if (r >= rm) return false;
  float ph = 2 * SG_PI * u2.x, hh = sqrtf(rm * rm - r * r); v3 o = s.P + X * (r * cosf(ph)) + Y * (r * sinf(ph)) + Z * hh; int node = S.insts[s.inst].nodeId, cnt = 0; float t0 = 0; Hit best; best.t = 0;
  for (int i = 0; i < 12; i++) { Hit h; if (!tr.closest(o, -Z, t0, 2 * hh, 31, h)) break; t0 = h.t * 1.000001f + s.eps * 4 + 1e-6f * rm; const SgInstance& I = S.insts[h.inst]; if (I.light >= 0 || I.nodeId != node) continue; cnt++; if (wr.next() * cnt < 1) best = h; }
  if (!cnt) { // 얇거나 작은 물체라 나갈 곳이 없으면 들어간 자리에서 내보내 색이 어두워지거나 바래지 않게 한다
    if (!axN) return false; e = s; e.Ps = s.P; basis(e.N, e.T, e.B); e.base = V(1); e.metal = e.trans = e.transl = e.coat = e.sss = 0; e.sheen = V(0); e.deltaS = e.deltaC = true; e.emit = V(0);
    float b0 = burley(r, ds[0]), b1 = burley(r, ds[1]), b2 = burley(r, ds[2]); W = s.base * V(b0, b1, b2) * (6.f / (b0 + b1 + b2)); return true; }
  Geo g; geoAt(S, best, Z, true, g); float sd = s.entering ? 1.f : -1.f; e = s; e.P = e.Ps = g.P; e.ng = g.ng * sd; e.N = g.ns * sd; e.inst = best.inst; e.eps = g.eps;
  const SgMaterial& M = S.mats[s.mat]; if (M.normalTex >= 0 || (M.bumpTex >= 0 && M.bumpAmt != 0)) { Surf q; g.front = s.entering; surfAt(S, best, g, s.mat, e.N, 0, q); e.N = q.N; }
  basis(e.N, e.T, e.B); e.base = V(1); e.metal = e.trans = e.transl = e.coat = e.sss = 0; e.sheen = V(0); e.deltaS = true; e.deltaC = true; e.emit = V(0);
  v3 v = e.P - s.P; float dist = length(v), p = 0; const v3* ax[3] = {&s.N, &s.T, &s.B};
  for (int i = 0; i < 3; i++) { float z = dot(v, *ax[i]), rr = sqrtf(fmax2(0, dist * dist - z * z)), c = fabsf(dot(e.ng, *ax[i])); p += (i == 0 ? .5f : .25f) * c * (burley(rr, ds[0]) + burley(rr, ds[1]) + burley(rr, ds[2])) / 3; }
  if (!(p > 0)) return false; W = V(s.base.x * burley(dist, ds[0]), s.base.y * burley(dist, ds[1]), s.base.z * burley(dist, ds[2])) * (cnt / p); return true;
}

HD v3 clampL(v3 c, float m) { if (!finite3(c)) return V(0); float x = maxc(c); return x > m && m > 0 ? c * (m / x) : c; }

// 한 표본의 결과. 채널과 조명 그룹으로 나눠 더한다
// 한 경로의 결과. 채널 밖의 값과, 경로를 따라가며 가끔만 읽고 쓰는 값도 ch 배열 뒤쪽에 둔다
// (따로 변수로 두면 광선을 쏠 때마다 전부 저장했다가 되읽어서 느려진다. 배열은 메모리에 한 번만 쓴다)
enum { AX_ALBEDO = CH_COUNT, AX_NORMAL, AX_DIFCOL, AX_MISC /* x 그림자에 닿은 직접광, y 가리지 않았을 때, z AO */, AX_DEPTH /* x 깊이, y 알파 */, AX_ID /* x 물체, y 재질 번호(비트 그대로) */,
  AX_AUXT /* 디노이저용 색에 곱할 값 */, AX_HS, AX_HR /* 앞의 재질에서 반사, 굴절이 차지한 몫(숨긴 조명용) */, AX_SIGMA /* 지금 지나는 유리의 흡수 */, AX_GI /* x giPend, y giMax */, AX_GCP /* GI를 모을 칸의 자리 */, AX_GCK /* x 작은 칸, y 큰 칸의 면 방향과 귀퉁이 비트, z 1이면 정해졌다 */, AX_END };
struct PathOut { v3 ch[AX_END]; };

// ---------------------------------------------------------------- GI 저장소(애니메이션)
// 장면 공간을 같은 크기의 칸으로 나누고, 칸마다 그 자리의 면에서 나가는 빛을 모아 둔다. 확산 반사를 한 번 한 광선이 칸에 닿으면 거기서 경로를 끝내고 모아 둔 값을 쓴다
// 값이 카메라와 프레임에 매이지 않고 장면에 붙어 있어서, 프레임마다 간접광이 달라져 생기는 얼룩의 흔들림이 없다. 칸이 비어 있으면 평소처럼 끝까지 계산한다
HD int gcFace(v3 n) { float ax = fabsf(n.x), ay = fabsf(n.y), az = fabsf(n.z); return ax >= ay && ax >= az ? (n.x < 0 ? 1 : 0) : ay >= az ? (n.y < 0 ? 3 : 2) : (n.z < 0 ? 5 : 4); }
HD uint64_t gcKey(const KScene& S, v3 P, int face, int lv, int g) {   /* face: 아래 세 비트 = 면 방향, 8 = 대표가 보이지 않는 쪽(gcSide). lv 1 = 세 배 큰 칸. g -1 = 표본 수를 세는 칸, -2 = 칸 전체의 기록 */
  float k = lv ? S.gcInv * (1.f / 3) : S.gcInv; uint32_t ix = (uint32_t)(int)floorf(P.x * k), iy = (uint32_t)(int)floorf(P.y * k), iz = (uint32_t)(int)floorf(P.z * k), tg = (uint32_t)(face | lv << 7 | (g + 1) << 8);
  /* 위 32비트 = 표에서 찾기 시작할 자리, 아래 32비트 = 칸에 적어 두고 견주는 번호. 좌표마다 따로 섞어야 한다: 한 번에 묶어 섞으면(hashCombine) 옆 칸과 65칸 떨어진 칸이 같은 번호가 되어 방 건너편의 빛이 섞였다 */
  uint32_t h1 = hash32(hash32(hash32(hash32(ix + 0x9e3779b9u) + iy) + iz) + tg), h2 = hash32(hash32(hash32(hash32(iz ^ 0x85ebca6bu) + tg * 0x27d4eb2fu) + ix) + iy); return (uint64_t)h1 << 32 | (h2 ? h2 : 1u); }
HD KGc* gcFindT(KGc* tab, uint32_t mask, uint64_t k, bool make) {
  uint32_t key = (uint32_t)k, i = (uint32_t)(k >> 32) & mask;
  for (int p = 0; p < 12; p++, i = (i + 1) & mask) {
    KGc* e = tab + i; uint32_t c = e->key; if (c == key) return e; if (c) continue; if (!make) return nullptr;
#ifdef __CUDACC__
    c = atomicCAS(&e->key, 0u, key); if (!c || c == key) return e;
#else
    if (reinterpret_cast<std::atomic<uint32_t>*>(&e->key)->compare_exchange_strong(c, key) || c == key) return e;
#endif
  }
  return nullptr; }
HD KGc* gcFind(const KScene& S, uint64_t k, bool make) { return gcFindT(S.gc, S.gcMask, k, make); }
HD void gcAddF(float* p, float v) {
#ifdef __CUDACC__
  atomicAdd(p, v);
#else
  auto& a = *reinterpret_cast<std::atomic<float>*>(p); float o = a.load(std::memory_order_relaxed); while (!a.compare_exchange_weak(o, o + v, std::memory_order_relaxed)) {}
#endif
}
// 빛샘 막기: 칸마다 처음 모인 점을 대표로 적어 두고, 대표가 보이지 않는 점은 따로 모은다(면 번호의 8). 얇은 벽이 칸을 가로지르면 벽 양쪽이 서로 다른 칸이 된다
// (그냥 자리만으로 나누면 얇은 칸막이 아래의 바닥 칸이 밝은 방과 어두운 방의 빛을 섞어, 어두운 방이 두 배 가까이 밝아진다)
// 칸 전체의 기록(g -2): x = 모인 수, y = 대표(칸 안의 자리를 축마다 10비트로 줄인 것), z = 대표가 보이지 않았던 수. z가 0이면 벽이 없는 칸이라 꺼낼 때 광선을 쏘지 않는다
// 전에는 점마다 칸의 네 귀퉁이에 광선을 쏘았다. 표본 하나에 짧은 광선이 4~8개 더 들어 렌더 시간의 30%쯤을 썼다
// make: 모을 때. 꺼낼 때 모인 것이 모자란 칸이면 -1
template <class Tr> HD int gcSide(const KScene& S, Tr& tr, v3 P, v3 n, float eps, v3 q, int face, int lv, bool make) {
  float k = lv ? S.gcInv * (1.f / 3) : S.gcInv, c = 1 / k; KGc* e = gcFind(S, gcKey(S, q, face, lv, -2), make); if (!e) return make ? 0 : -1; if (!make) { if (e->x < (float)S.gcMinN) return -1; if (!(e->z > 0)) return 0; }
  v3 o = offsetRay(P, n, eps) + n * (.25f / S.gcInv), b = V(floorf(q.x * k), floorf(q.y * k), floorf(q.z * k)) * c; uint32_t v = 0;   /* 면에서 조금 띄운 높이끼리 본다 */
  if (make) { v3 u = (o - b) * (k * .5f) + V(.25f); uint32_t w = 1u << 30 | (uint32_t)(sat(u.x) * 1023.f) | (uint32_t)(sat(u.y) * 1023.f) << 10 | (uint32_t)(sat(u.z) * 1023.f) << 20;
#ifdef __CUDACC__
    v = atomicCAS((uint32_t*)&e->y, 0u, w);
#else
    reinterpret_cast<std::atomic<uint32_t>*>(&e->y)->compare_exchange_strong(v, w);
#endif
    if (!v) return 0; } else v = f2u(e->y);
  v3 r = b + (V((float)(v & 1023u), (float)(v >> 10 & 1023u), (float)(v >> 20 & 1023u)) * ((1.f / 1023) * 2) - V(.5f)) * c, dv = r - o; float l = length(dv); return l > c * .02f && tr.occluded(o, dv / l, l, VM_OPAQUE) ? 8 : 0; }
HD void gcDep(const KScene& S, const PathOut& R, int g, v3 v) {
  if (!(R.ch[AX_GCK].z > 0) || !finite3(v) || !(maxc(v) > 0)) return; int f = (int)R.ch[AX_GCK].x, f1 = (int)R.ch[AX_GCK].y; g = S.gcG > 1 ? g % S.gcG : 0;
  for (int lv = 0; lv < 2; lv++) if (KGc* e = gcFind(S, gcKey(S, R.ch[AX_GCP], lv ? f1 : f, lv, g), true)) { gcAddF(&e->x, v.x); gcAddF(&e->y, v.y); gcAddF(&e->z, v.z); } }
HD void gcCount(const KScene& S, const PathOut& R) { int f = (int)R.ch[AX_GCK].x, f1 = (int)R.ch[AX_GCK].y; for (int lv = 0; lv < 2; lv++) if (KGc* e = gcFind(S, gcKey(S, R.ch[AX_GCP], lv ? f1 : f, lv, -1), true)) gcAddF(&e->x, 1.f);
  for (int lv = 0; lv < 2; lv++) { int q = lv ? f1 : f; if (KGc* e = gcFind(S, gcKey(S, R.ch[AX_GCP], q & 7, lv, -2), true)) { gcAddF(&e->x, 1.f); if (q & 8) gcAddF(&e->z, 1.f); } } }

// ---------------------------------------------------------------- 둥근 모서리
// 닿은 점 둘레(반지름 R)의 면을 짧은 광선으로 더듬어, 가까운 면들의 법선을 거리에 따라 섞는다. 모양은 그대로 두고 음영만 둥글게 보인다
// 법선 쪽에서 절반, 접선 네 방향에서 나머지를 쏜다(모서리 너머의 옆면은 접선 쪽에서 쏴야 닿는다). 보는 쪽에서 들어가는 면만 센다(얇은 판의 뒷면을 섞지 않는다)
template <class Tr> HD void roundN(const KScene& S, Tr& tr, const Hit& h0, Geo& g, const SgMaterial& M, Wrng& wr) {
  float R = M.roundR, f0 = g.front ? 1.f : -1.f; v3 N = g.ng * f0, T, B; basis(N, T, B); v3 sum = V(0); int node = S.insts[h0.inst].nodeId;
  for (int k = 0; k < 2; k++) {   /* 표본마다 두 번만 더듬는다. 여러 표본이 쌓이면서 고르게 된다 */
    float u = wr.next(), r = R * sqrtf(wr.next()), ph = 2 * SG_PI * wr.next(), hh = sqrtf(fmax2(R * R - r * r, 0)) + g.eps * 8; v3 X, Y, Z;
    if (u < .5f) { Z = N; X = T; Y = B; } else if (u < .625f) { Z = T; X = B; Y = N; } else if (u < .75f) { Z = -T; X = B; Y = N; } else if (u < .875f) { Z = B; X = N; Y = T; } else { Z = -B; X = N; Y = T; }
    v3 o = g.P + X * (r * cosf(ph)) + Y * (r * sinf(ph)) + Z * hh; float t0 = 0;
    for (int i = 0; i < 3; i++) {
      Hit h; if (!tr.closest(o, -Z, t0, 2 * hh, 31, h)) break; t0 = h.t * 1.000001f + g.eps * 4 + 1e-6f * R; const SgInstance& I = S.insts[h.inst]; if (I.light >= 0) continue;
      if (M.roundMode ? (I.matCount > 0 ? S.matTable[I.matOffset + S.meshes[I.mesh].mat[h.prim] % I.matCount] : 0) != g.mat : I.nodeId != node) continue;
      Geo q; geoAt(S, h, Z, false, q); if (dot(q.ng, Z) * f0 <= 0) continue; v3 dv = q.P - g.P; float w = 1 - dot(dv, dv) / (R * R); if (w <= 0) continue; sum += q.ns * (f0 * w * w); break; }
  }
  if (dot(sum, sum) > 1e-12f) { v3 n = norm(sum); if (dot(n, N) > .05f) g.ns = n * f0; } }

HD void camRay(const KScene& S, float px, float py, float2 ul, v3& o, v3& d) {
  const SgCamera& C = S.cam; float nx = 2 * px / S.W - 1, ny = 1 - 2 * py / S.H; float asp = (float)S.H / S.W / C.pixelAspect; const float* m = C.xform;
  if (C.type == 2) { float p = nx * SG_PI, t = ny * SG_PI * .5f; d = norm(xfV(m, V(sinf(p) * cosf(t), sinf(t), -cosf(p) * cosf(t)))); o = V(m[3], m[7], m[11]); return; }
  v3 dc = V((nx + C.shiftX) * C.tanHalfX, (ny * asp + C.shiftY) * C.tanHalfX, -1), oc = V(0); if (C.type == 1) { oc = V(dc.x, dc.y, 0); dc = V(0, 0, -1); }
  if (C.lensRadius > 0) { v3 f = oc + dc * C.focusDist; float2 l = diskSample(ul);
    if (C.blades >= 3) { float n = (float)C.blades, a = ul.x * n; int k = imin2((int)a, C.blades - 1); a -= k; float r = sqrtf(ul.y), t0 = 2 * SG_PI * k / n + C.bladeRot, t1 = 2 * SG_PI * (k + 1) / n + C.bladeRot; l.x = r * mix(cosf(t0), cosf(t1), a); l.y = r * mix(sinf(t0), sinf(t1), a); }
    oc += V(l.x * C.lensRadius, l.y * C.lensRadius, 0); dc = f - oc; }
  o = xfP(m, oc); d = norm(xfV(m, dc)); if (C.nearClip > 0) o += d * (C.nearClip / fmax2(-norm(dc).z, 1e-3f));
}

// 그룹 필름은 출력 해상도라서 슈퍼샘플링할 때는 이웃한 화소가 같은 칸에 함께 더한다
HD void addF(float* p, float v, bool atom) {
  if (v == 0) return;
#ifdef __CUDACC__
  if (atom) atomicAdd(p, v); else *p += v;
#else
  if (!atom) { *p += v; return; } auto& a = *reinterpret_cast<std::atomic<float>*>(p); float o = a.load(std::memory_order_relaxed); while (!a.compare_exchange_weak(o, o + v, std::memory_order_relaxed)) {}
#endif
}
HD void addLg(const KFilm& F, uint32_t x, uint32_t y, int g, v3 v) { float* p = F.lg + ((size_t)(y / F.lgSS) * F.lgW + x / F.lgSS) * 3 + (size_t)F.lgN * 3 * g; bool a = F.lgSS > 1; addF(p, v.x, a); addF(p + 1, v.y, a); addF(p + 2, v.z, a); }
HD v3 lgGain(const KScene& S, int g, v3 v) { return S.useGain ? v * V(S.gain[g * 3], S.gain[g * 3 + 1], S.gain[g * 3 + 2]) : v; }
// 한 번 튄 광선이 조명에 바로 닿았으면 직접광이다(조명을 겨눈 표본과 같은 채널에 모아야 둘을 합친 값이 맞는다)
HD int litCh(int ch, int depth, bool delta, int own) { return ch < 0 ? own : depth != 1 ? ch : ch == CH_DIFFGI ? CH_DIFFDIR : ch == CH_REFLECT && !delta ? CH_SPECULAR : ch; }
HD void addPl(const KFilm& F, uint32_t x, uint32_t y, int k, v3 v) {
  if (!F.pl || F.plAt[k] < 0 || !(v.x > 0 || v.y > 0 || v.z > 0)) return; float* p = F.pl + (((size_t)(y / F.lgSS) * F.lgW + x / F.lgSS) * F.plN + F.plAt[k]) * 3; bool a = F.lgSS > 1; addF(p, v.x, a); addF(p + 1, v.y, a); addF(p + 2, v.z, a); }
// ---------------------------------------------------------------- 빠른 caustics(광자)
// 조명에서 나온 빛이 유리나 거울을 거쳐 바닥에 모이는 무늬는 카메라에서 출발하는 경로로는 거의 찾지 못한다(아주 오래 걸리고 점이 튄다)
// 그래서 거꾸로 간다: caustics를 켠 재질의 면에서 한 점을 고르고, 그 점에 닿는 조명 빛을 광자 하나로 삼아 반사·굴절시킨 뒤, 확산 면에 닿은 자리의 칸에 모은다. 렌더에서는 확산 면마다 그 칸의 값을 꺼내 더한다
// 칸은 면 방향으로 본 네모 기둥이다. 면에 수직인 쪽은 네 칸 두께로 굵게 나누고 꺼낼 때 가까운 이웃 층까지 더한다: 그래야 기울어진 면이 층의 경계를 지나는 자리에서도 기둥 하나의 빛을 다 모은다(잘게 나누면 경계마다 어두운 줄이 생긴다)
HD uint64_t cpKey(const KScene& S, v3 P, int face, int lv, int g, int da) {
  float k = lv ? S.cpInv * (1.f / 3) : S.cpInv; int a = face >> 1; float pa = a == 0 ? P.x : a == 1 ? P.y : P.z, pu = a == 0 ? P.y : P.x, pv = a == 2 ? P.y : P.z;
  uint32_t ix = (uint32_t)(int)floorf(pu * k), iy = (uint32_t)(int)floorf(pv * k), iz = (uint32_t)((int)floorf(pa * k * .25f + .37f) + da), tg = (uint32_t)(face | lv << 7 | (g + 1) << 8) ^ 0x5a5a0000u;
  uint32_t h1 = hash32(hash32(hash32(hash32(ix + 0x9e3779b9u) + iy) + iz) + tg), h2 = hash32(hash32(hash32(hash32(iz ^ 0x85ebca6bu) + tg * 0x27d4eb2fu) + ix) + iy); return (uint64_t)h1 << 32 | (h2 ? h2 : 1u); }
HD void cpDep(const KScene& S, v3 P, v3 ng, int g, v3 v) {
  int f = gcFace(ng); g = S.cpG > 1 ? g % S.cpG : 0;
  for (int lv = 0; lv < 2; lv++) { if (KGc* e = gcFindT(S.cp, S.cpMask, cpKey(S, P, f, lv, g, 0), true)) { gcAddF(&e->x, v.x); gcAddF(&e->y, v.y); gcAddF(&e->z, v.z); } if (KGc* e = gcFindT(S.cp, S.cpMask, cpKey(S, P, f, lv, -1, 0), true)) gcAddF(&e->x, 1.f); } }
HD bool cpGet(const KScene& S, v3 q, int f, int lv, int g, int da, v3& o) { bool r = false; o = V(0); for (int j = 0; j < 2; j++) if (KGc* e = gcFindT(S.cp, S.cpMask, cpKey(S, q, f, lv, g, j ? da : 0), false)) { o += V(e->x, e->y, e->z); r = true; } return r; }
// 광자 하나. 값은 (그 점에 오는 조명의 밝기 × cos / 고른 확률)이고, 꺼낼 때 (caustics 면의 넓이 / 쏜 수 / 칸의 넓이)를 곱하면 그 자리에 쏟아지는 빛의 양이 된다
template <class Tr> HD void tracePhoton(const KScene& S, Tr& tr, uint32_t pix, uint32_t idx) {
  Rng rng; rng.init(pix % S.W, pix / S.W, idx, S.frame ^ 0x2545f491);
  float ut = rng.next(); int lo = 0, hi = S.cpN - 1; while (lo < hi) { int m = (lo + hi) >> 1; if (S.cpTri[m].cdf < ut) lo = m + 1; else hi = m; }
  float2 ub = rng.next2(); float su = sqrtf(ub.x); Hit h; h.inst = S.cpTri[lo].inst; h.prim = S.cpTri[lo].prim; h.u = su * (1 - ub.y); h.v = su * ub.y; h.t = 0;
  Geo g; geoAt(S, h, V(0, 0, 1), false, g); float us = rng.next(); float2 ul = rng.next2();
  LSample ls; if (!sampleLight(S, g.P, g.ng, true, us, ul, ls) || !(ls.pdf > 0) || !(maxc(ls.L) > 0)) return;
  v3 wo = ls.wi; geoAt(S, h, wo, true, g); float cs = fabsf(dot(g.ng, wo)); if (cs < 1e-4f) return;
  v3 so = offsetRay(g.P, g.front ? g.ng : -g.ng, g.eps), sd; float sl = aimLight(g.P, ls, so, g.eps, sd);
  v3 thr = shadowT(S, tr, so, sd, sl) * ls.L * (cs / ls.pdf); if (!(maxc(thr) > 0) || !finite3(thr)) return;   /* 다른 caustics 물체에 가려진 점은 여기서 빠진다. 그 빛은 가린 물체의 광자가 굴절해서 이어 온다 */
  int grp = ls.group; v3 d = -wo, o = g.P, sig = V(0); float tmin = 0;
  for (int b = 0; b < 16; b++) {
    if (b > 0) { if (!tr.closest(o, d, tmin, 1e30f, VM_GI, h)) return; if (S.insts[h.inst].light >= 0) return; geoAt(S, h, -d, true, g); if (maxc(sig) > 0) thr *= vexp(-sig * (h.t - tmin)); }
    int mat = resolveMat(S, g.mat, g.tc, rng.next(), 1); const SgMaterial& M = S.mats[mat]; bool fl = (M.flags & SGMF_CAUSTICS) != 0; if (b == 0 && !fl) return;
    if (M.flags & SGMF_TRANSPARENT) { float op = sat(par1(S, M.opacity, g.tc)); if (rng.next() >= op) { if (b == 0) return; tmin = h.t * 1.000001f + 1e-5f; continue; } }
    if (!fl) { float t0 = sat(par1(S, M.trans, g.tc)) * (1 - sat(par1(S, M.metal, g.tc)));   /* caustics를 켜지 않은 유리는 렌더와 같이 곧게 지난다 */
      if (t0 > 0 && rng.next() < t0) { thr *= 1 - ior2F(g.tc.cosV, fmax2(M.ior, 1.0001f)); if ((M.flags & SGMF_THIN) || g.front) thr *= vsat(par3(S, M.transColor, g.tc)); tmin = h.t * 1.000001f + 1e-5f; continue; } }
    Surf s; surfAt(S, h, g, mat, -d, 0, s); BsdfW w; bsdfWeights(s, -d, w);
    if (b > 0 && w.pD > 0) cpDep(S, s.P, s.ng, grp, thr);
    if (!fl) return;
    float ulb = rng.next(); float2 u2 = rng.next2(); BsdfS bs; if (!bsdfSample(s, w, -d, ulb, u2, bs) || bs.lobe == LB_DIFF || bs.lobe == LB_TRANSL) return;
    thr *= bs.f; if (!(maxc(thr) > 0) || !finite3(thr)) return; if (bs.lobe == LB_REFR && !s.thin) sig = s.entering ? s.sigma : V(0);
    o = dot(bs.wi, s.ng) < 0 ? offsetRay(s.P, -s.ng, s.eps) : leavePt(s.P, s.ng, -d, s.eps); d = bs.wi; tmin = 0;
  }
}

template <class Tr> HD void tracePath(const KScene& S, const KFilm& F, Tr& tr, uint32_t px, uint32_t py, uint32_t sIdx, PathOut& R) {
  for (int i = 0; i < AX_END; i++) R.ch[i] = V(0);
  R.ch[AX_MISC].z = 1; R.ch[AX_AUXT] = V(1); R.ch[AX_GI] = V(1, 1, 0);   /* giPend: 처음 보인 면이 받는 GI의 배수. 빛이 아닌 다음 면에 닿았을 때 곱한다. giMax: 이 경로에서 이미 키운 배수 */
  tr.stat(2); Rng rng; rng.init(px, py, sIdx, S.frame); Wrng wr; wr.s = hashCombine(rng.seed, sIdx * 7919u + 13u);
  float2 uf = rng.next2(), ul = rng.next2(); // tent 필터(반경 1픽셀) 중요도 표본
  float fx = uf.x < .5f ? sqrtf(2 * uf.x) - 1 : 1 - sqrtf(2 - 2 * uf.x), fy = uf.y < .5f ? sqrtf(2 * uf.y) - 1 : 1 - sqrtf(2 - 2 * uf.y);
  v3 o, d; camRay(S, px + .5f + fx, py + .5f + fy, ul, o, d);
  v3 thr = V(1); float bsdfPdf = 0, misD = 0; uint32_t misNp = 1; /* 직접광과 나눠 가질 기준이 되는 앞 면: 지금 광선의 출발점에서 misD만큼 뒤에 있고(유리를 지나오지 않았으면 0), 법선은 misNp에 줄여 담는다(맨 아래 비트 = 양면). 값을 적게 들고 다녀야 광선 추적 사이에 저장할 것이 줄어 빠르다 */ bool delta = true, auxDone = false, seenDiff = false, first = true, cov = true, thru = true; /* thru: 맑은 유리만 지나왔다 */ int channel = -1, depth = 0, pass = 0; float tmin = 0, minR = 0;
  int vmask = VM_CAMERA, hLobe = -1; Hit hTie = Hit(); bool tie = false;
  // 밝은 점 제한(S.clampMax)은 튀는 점을 만드는 빛에만 그대로 건다: 유리·거울·광택 면을 거쳐 조명에 닿는 빛(화선)이다. 벽과 바닥에서 고르게 튄 보통의 간접광은 GI_CLAMP배까지 그대로 둔다
  // 전에는 둘을 같은 값으로 잘라서, 창가의 햇빛 자리처럼 작고 밝은 곳에서 튀어 오는 빛이 대부분 잘렸다(창에서 먼 방이 정답보다 45~96% 어두웠다)
  const float GI_CLAMP = 100; float cl = S.clampMax;   /* cl: 지금 광선이 조명·하늘에 바로 닿으면 걸 제한. 확산 면에서 튄 광선이면 느슨하게 */
#define ADD(c, g, val) ADDN(c, g, val, cl)
#define ADDN(c, g, val, lim) { v3 _v = val; if (depth > 0) _v = (lim) < 0 ? V(0) : clampL(_v, lim); /* lim < 0: 광자가 이미 센 빛이다 */ else if (!finite3(_v)) _v = V(0); if (ft(S, FT_GC) && S.gcMode == 1) gcDep(S, R, g, _v); if (F.lg) addLg(F, px, py, g, _v); R.ch[c] += lgGain(S, g, _v); }
  for (;;) {
    Hit h; bool hit = true; if (tie) { h = hTie; tie = false; } else { hTie = Hit(); /* 쓰지 않을 값을 광선 너머로 들고 가지 않는다 */ hit = tr.closest(o, d, tmin, (first && S.cam.farClip > 0) ? S.cam.farClip : 1e30f, vmask, h); }
    if (!hit) {
      tr.reorder(0, 1);
      // ---- 배경과 태양
      int c = channel < 0 ? CH_BACKGROUND : depth == 1 && channel == CH_DIFFGI ? CH_DIFFDIR : channel; bool cam = channel < 0, bgv = S.bgOverride && thru;
      if (!auxDone) { auxDone = true; v3 L = bgv ? bgL(S, d) * (S.bgOverride == 1 ? S.cam.exposureMul : 1.f) : envL(S, d) * hideK(S.envVisible, hLobe, delta, R.ch[AX_HS], R.ch[AX_HR]); float m = maxc(L); R.ch[AX_ALBEDO] = R.ch[AX_AUXT] * (m > 1 ? L / m : L); R.ch[AX_NORMAL] = V(0); }
      if (bgv) { ADD(c, S.bgGroup, thr * bgL(S, d)); }
      else if (!cam || (S.envVisible & 1)) { float w = 1; if (!delta) { float p = envPdf(S, d); w = p > 0 ? bsdfPdf / (bsdfPdf + p) : 1; } ADD(c, S.envGroup, thr * envL(S, d) * hideK(S.envVisible, hLobe, delta, R.ch[AX_HS], R.ch[AX_HR]) * w); }
      if (S.pSun > 0 && dot(d, S.sunDir) >= S.sunCos && (!(cam || bgv) || S.sunVisible)) { float p = S.pSun / (2 * SG_PI * (1 - S.sunCos)), w = delta ? 1 : bsdfPdf / (bsdfPdf + p); v3 sl = S.sunL; if (cam) sl = sl * (50.f / fmax2(maxc(sl), 50.f)); ADD(litCh(channel, depth, delta, CH_BACKGROUND), S.sunGroup, thr * sl * w); }
      break;
    }
    float sk; if (clipped(S, o, d, h.t, h.inst, sk)) { tr.stat(5); tmin = sk; if (++pass > 64) break; continue; }
    const SgInstance& I = S.insts[h.inst]; tr.reorder(I.matCount > 0 ? (uint32_t)S.matTable[I.matOffset + S.meshes[I.mesh].mat[h.prim] % I.matCount] + 1 : 0, 10);
    // ---- 조명 도형
    if (I.light >= 0) {
      const SgLight& l = S.lights[I.light]; v3 p = o + d * h.t; v3 nl = V(l.n); float2 uv; uv.x = uv.y = .5f;
      if (l.type != SGL_SPHERE) { v3 q = p - V(l.p); uv.x = .5f + .5f * dot(q, V(l.u)) / dot(V(l.u), V(l.u)); uv.y = .5f + .5f * dot(q, V(l.v)) / dot(V(l.v), V(l.v)); }
      v3 L = lightEmit(S, l, d, uv); bool lit = maxc(L) > 0; if (l.type == SGL_SPHERE && dot(p - V(l.p), d) > 0) lit = false; v3 hk = hideK(l.flags, hLobe, delta, R.ch[AX_HS], R.ch[AX_HR]); if (!(maxc(hk) > 0)) lit = false;
      if (lit) { float w = 1; if (!delta) { v3 mo = o - d * misD; float pd = lightPdfDir(l, lightSel(S, mo, octDec(misNp & ~1u), (misNp & 1) != 0, I.light), mo, d, misD + h.t, nl); w = pd > 0 ? bsdfPdf / (bsdfPdf + pd) : 1; } int c = litCh(channel, depth, delta, CH_EMIT);
        ADD(c, l.group, thr * L * hk * w); if (!auxDone) { auxDone = true; R.ch[AX_ALBEDO] = R.ch[AX_AUXT] * (L / fmax2(maxc(L), 1e-6f)); R.ch[AX_NORMAL] = -d; }
        if (first) { R.ch[AX_DEPTH].y = 1; R.ch[AX_DEPTH].x = h.t; R.ch[AX_ID].x = u2f((uint32_t)(I.nodeId + 1)); first = false; } if (delta) break; }
      tie = tieOpaque(S, tr, o, d, h.t, tmin, vmask, hTie); tmin = h.t * 1.000001f + 1e-5f; if (++pass > 64) break; continue;
    }
    v3 wo = -d; Geo g; geoAt(S, h, wo, true, g); if (ft(S, FT_AO) && S.mats[g.mat].aoTex[0] >= 0) aoPrep(S, tr, h, g, g.mat, depth, rng); int mat = resolveMat(S, g.mat, g.tc, rng.next(), vmask == VM_GI ? 1 : vmask == VM_REFLECT ? 2 : vmask == VM_REFRACT ? 3 : 0); if (ft(S, FT_AO) && mat != g.mat && S.mats[mat].aoTex[0] >= 0) aoPrep(S, tr, h, g, mat, depth, rng); const SgMaterial& M = S.mats[mat]; if (ft(S, FT_ROUND) && M.roundR > 0 && !seenDiff) roundN(S, tr, h, g, M, wr);
    if ((I.vis & SGV_DECAL) && !g.front) { tie = tieOpaque(S, tr, o, d, h.t, tmin, vmask, hTie); tmin = h.t * 1.000001f + 1e-5f; if (++pass > 64) break; continue; } // 데칼 조각 뒤에서 나가는 광선
    // ---- 투명도(오퍼시티)는 확률로 통과
    bool noT = false;
    if (M.flags & SGMF_TRANSPARENT) {
      float op = sat(par1(S, M.opacity, g.tc)); float uo = rng.next(); if (uo >= op) { tr.stat(4); tie = tieOpaque(S, tr, o, d, h.t, tmin, vmask, hTie); tmin = h.t * 1.000001f + 1e-5f; if (++pass > 64) break; continue; }
      // 확산 반사 뒤의 유리는 직선 통과로 처리해 노이즈가 큰 화선(caustics)을 없앤다
      if (seenDiff && !(S.caustics && (M.flags & SGMF_CAUSTICS))) { float t0 = sat(par1(S, M.trans, g.tc)) * (1 - sat(par1(S, M.metal, g.tc)));
        if (t0 > 0) noT = true; /* 아래에서 통과하지 않으면 투과 없는 면으로 계산한다 */ if (t0 > 0 && rng.next() < t0) { bool thin = (M.flags & SGMF_THIN) != 0; float io = fmax2(M.ior, 1.0001f); if (thin || g.front) thr *= vsat(par3(S, M.transColor, g.tc)) * (1 - GLASS_F * sat(par1(S, M.spec, g.tc)) * ior2F(g.tc.cosV, io)); /* 반사 손실은 그림자(shadowPass)와 같이 들어가는 면에서 한 번만 뺀다. 나오는 면에서 또 빼면 같은 빛을 두 방법이 다르게 세어, 겹유리 창이 있는 방이 V-Ray보다 30%쯤 어두웠다 */
          if (!thin && M.absorbDist > 0) { if (g.front) R.ch[AX_SIGMA] = -vlog(V(clampf(M.absorbColor[0], .001f, 1), clampf(M.absorbColor[1], .001f, 1), clampf(M.absorbColor[2], .001f, 1))) / M.absorbDist; else { thr *= vexp(-R.ch[AX_SIGMA] * (h.t - tmin)); R.ch[AX_SIGMA] = V(0); } }
          tie = tieOpaque(S, tr, o, d, h.t, tmin, vmask, hTie); tmin = h.t * 1.000001f + 1e-5f; if (++pass > 64) break; continue; } }
    }
    if (maxc(R.ch[AX_SIGMA]) > 0) thr *= vexp(-R.ch[AX_SIGMA] * (h.t - tmin));
    tr.stat(3); Surf s; surfAt(S, h, g, mat, wo, seenDiff && S.caustics != 1 ? .35f : minR, s); if (noT) s.trans = 0; /* 투과하는 몫(확률 t0)은 위에서 직선으로 지나갔다. 남은 몫은 투과 없이 계산해야 투과를 두 번 세지 않는다 */ if (seenDiff) s.sss = 0;   // 확산 반사 뒤에는 보통 확산으로 계산해도 차이가 보이지 않는다
    float gk = S.giKeep * sat(M.giBleed); /* 장면의 색 번짐 줄이기에 재질의 색 번짐 값을 곱한다 */ if (seenDiff && gk < 1) { s.base = mix(V(lum(s.base)), s.base, gk); s.translCol = mix(V(lum(s.translCol)), s.translCol, gk); s.sheen = mix(V(lum(s.sheen)), s.sheen, gk); } // 색 번짐 줄이기: 옆 면에 튀는 빛만 채도를 뺀다(밝기는 그대로)
    // ---- Matte: 카메라에는 뒤의 배경에 그림자만 얹어 보이고, 알파는 그림자만 남는다. 뒤의 물체는 가린다
    if ((M.flags & SGMF_MATTE) && channel < 0) {
      float k = 1 - sat(M.sheenRough) * (1 - matteVis(S, tr, s, rng, wr)); bool bgv = S.bgOverride && thru; v3 L = bgv ? bgL(S, d) : (S.envVisible & 1) ? envL(S, d) : V(0);
      if (!auxDone) { auxDone = true; v3 la = bgv ? L * (S.bgOverride == 1 ? S.cam.exposureMul : 1.f) : L; float m = maxc(la); R.ch[AX_ALBEDO] = R.ch[AX_AUXT] * (m > 1 ? la / m : la); R.ch[AX_NORMAL] = V(0); }
      if (bgv) { ADD(CH_BACKGROUND, S.bgGroup, thr * L * k); } else { ADD(CH_BACKGROUND, S.envGroup, thr * L * k); }
      if (first) { first = false; R.ch[AX_DEPTH].y = 1 - k; R.ch[AX_DEPTH].x = h.t; R.ch[AX_ID].x = u2f((uint32_t)(I.nodeId + 1)); R.ch[AX_ID].y = u2f((uint32_t)(mat + 1)); }
      break; }
    if (first) { first = false; R.ch[AX_DEPTH].y = 1; R.ch[AX_DEPTH].x = h.t; R.ch[AX_ID].x = u2f((uint32_t)(I.nodeId + 1)); R.ch[AX_ID].y = u2f((uint32_t)(mat + 1)); R.ch[AX_DIFCOL] = vsat(s.base * ((1 - s.metal) * (1 - s.trans) * (1 - s.transl) * (1 - s.sss)));
      if (S.aoDist > 0) { float2 u = rng.next2(), q = diskSample(u); v3 w = toW(s, V(q.x, q.y, sqrtf(fmax2(0, 1 - q.x * q.x - q.y * q.y)))); R.ch[AX_MISC].z = dot(w, s.ng) > 0 && tr.occluded(offsetRay(s.P, s.ng, s.eps), w, S.aoDist, VM_OPAQUE) ? 0.f : 1.f; } }
    // ---- 재질 발광(메시 조명은 MIS)
    if (maxc(s.emit) > 0 && (s.entering || s.thin)) { float w = 1; int lt = -1; if (!delta && I._pad > 0) { lt = (int)I._pad - 1 + h.prim; const SgLight& l = S.lights[lt]; v3 mo = o - d * misD; float sp = lightSel(S, mo, octDec(misNp & ~1u), (misNp & 1) != 0, lt), pd = sp > 0 ? lightPdfDir(l, sp, mo, d, misD + h.t, s.ng) : 0; w = pd > 0 ? bsdfPdf / (bsdfPdf + pd) : 1; }
      ADD(lt >= 0 ? litCh(channel, depth, delta, CH_EMIT) : channel < 0 ? CH_EMIT : channel, s.group, thr * s.emit * hideK((I.vis >> 3) & (SGLF_NOREFL | SGLF_NOREFR), hLobe, delta, R.ch[AX_HS], R.ch[AX_HR]) * w); }
    // ---- GI 조절: 확산 반사 뒤에 닿은 면이 주변에 주는 빛과, 처음 보인 면이 받는 빛. 조명과 재질 발광은 직접광이라 그대로 둔다
    if (seenDiff) { float k = R.ch[AX_GI].x; R.ch[AX_GI].x = 1; if (M.giGen <= 1) k *= fmax2(M.giGen, 0); else if (M.giGen > R.ch[AX_GI].y) { k *= M.giGen / R.ch[AX_GI].y; R.ch[AX_GI].y = M.giGen; } /* 여러 번 튀어도 가장 큰 배수까지만 키워 빛이 끝없이 불어나지 않는다 */ if (k != 1) { thr *= k; if (!(maxc(thr) > 0)) break; } }
    // ---- GI 저장소: 확산 반사 뒤에 닿은 면에서, 쓸 때는 모아 둔 값을 더하고, 모을 때는 여기부터의 빛을 이 칸에 모은다(thr을 1로 되돌려 이 면에서 나가는 빛 그대로를 모은다)
    // 모으는 것은 이 면의 확산 반사(반투과 포함)뿐이다. 광택 반사는 보는 방향에 따라 달라서, 섞어 모으면 카메라 쪽으로 치우친 값이 모든 방향에 쓰인다(천장이 두 배 밝아졌다)
    // 그래서 이 면(gcHere)에서는 모을 때 확산 쪽만 세고, 쓸 때는 확산 쪽을 저장소로 대신하고 광택 쪽만 평소처럼 이어 간다
    bool gcHere = false;
    if (ft(S, FT_GC) && seenDiff && h.t >= S.gcMinD) {
      if (S.gcMode == 2) { int f = gcFace(s.ng), a = f >> 1; bool got = false;
        for (int lv = 0; lv < 2 && !got; lv++) { float c = (lv ? 3.f : 1.f) / S.gcInv, j0 = (wr.next() - .5f) * c, j1 = (wr.next() - .5f) * c; v3 q = s.P; if (a == 0) { q.y += j0; q.z += j1; } else if (a == 1) { q.x += j0; q.z += j1; } else { q.x += j0; q.y += j1; }   /* 칸의 경계가 보이지 않게 자리를 반 칸까지 흔든다 */
          int fs = gcSide(S, tr, s.P, s.ng, s.eps, q, f, lv, false); if (fs < 0) continue; fs |= f; KGc* n = gcFind(S, gcKey(S, q, fs, lv, -1), false); if (!n || n->x < (float)S.gcMinN) continue; got = true; float inv = 1 / n->x;
          for (int gi = 0; gi < S.gcG; gi++) if (KGc* e = gcFind(S, gcKey(S, q, fs, lv, gi), false)) ADDN(channel, gi, thr * V(e->x, e->y, e->z) * inv, S.clampMax * GI_CLAMP); }
        gcHere = got; }
      else if (S.gcMode == 1 && !(R.ch[AX_GCK].z > 0)) { gcHere = true; int f = gcFace(s.ng); R.ch[AX_GCP] = s.P; R.ch[AX_GCK] = V((float)(f | gcSide(S, tr, s.P, s.ng, s.eps, s.P, f, 0, true)), (float)(f | gcSide(S, tr, s.P, s.ng, s.eps, s.P, f, 1, true)), 1); thr = V(1); } }
    BsdfW w; bsdfWeights(s, wo, w);
    // ---- 빠른 caustics: 확산 면이면 모아 둔 광자의 빛을 더한다. 칸의 경계가 보이지 않게 자리를 반 칸까지 흔들고, 광자가 적게 모인 칸은 세 배 큰 칸의 값을 쓴다
    if (ft(S, FT_CAUST) && S.cpMode == 2 && w.pD > 0 && !(gcHere && S.gcMode == 2)) { int f = gcFace(s.ng), a = f >> 1; float pa = a == 0 ? s.P.x : a == 1 ? s.P.y : s.P.z, na = fabsf(a == 0 ? s.ng.x : a == 1 ? s.ng.y : s.ng.z);
      for (int lv = 0; lv < 2; lv++) { float c = (lv ? 3.f : 1.f) / S.cpInv, j0 = (wr.next() - .5f) * c, j1 = (wr.next() - .5f) * c; v3 q = s.P; if (a == 0) { q.y += j0; q.z += j1; } else if (a == 1) { q.x += j0; q.z += j1; } else { q.x += j0; q.y += j1; }
        float fr = pa / c * .25f + .37f; fr -= floorf(fr); int da = fr > .5f ? 1 : -1; v3 n; if (!cpGet(S, q, f, lv, -1, da, n) || (lv == 0 && n.x < (float)S.cpMinN)) continue;
        v3 kd = bsdfEval(s, w, wo, s.N).diff * (S.cpScale * na * (lv ? 1.f / 9 : 1.f));
        for (int gi = 0; gi < S.cpG; gi++) { v3 e; if (cpGet(S, q, f, lv, gi, da, e)) ADDN(channel < 0 ? CH_DIFFGI : channel, gi, thr * kd * e, S.clampMax * GI_CLAMP); }
        break; } }
    if (!auxDone && !(s.deltaS && (w.pT > .5f || s.metal > .5f) && depth < 4)) { auxDone = true; v3 al = s.base * ((1 - s.metal) * (1 - s.trans) * (1 - s.transl)) + s.translCol * (s.transl * (1 - s.metal)) + mix(V(specF0(s)), s.base, s.metal) + s.transCol * s.trans * .9f; if (maxc(s.emit) > 0) al = s.emit / fmax2(maxc(s.emit), 1.f); R.ch[AX_ALBEDO] = vsat(R.ch[AX_AUXT] * al); R.ch[AX_NORMAL] = s.N; }
    else if (!auxDone) R.ch[AX_AUXT] *= w.pT > .5f ? s.transCol : s.base;
    if (depth >= S.maxDepth) break;
    v3 wq = wo; BsdfS b; bool go = false; float kp = -1; uint32_t np = 0;   /* kp >= 0: 이번에 유리를 지나간다. kp와 np는 그대로 둘 앞 면의 bsdfPdf와 misNp */
    // 그림자 광선은 유리를 그대로 지난다. 그래서 앞 면의 직접광이 이미 유리 너머의 조명을 셌다(cov). 유리에서 그 빛을 또 세지 않도록, 유리를 지나는 쪽은 직접광을 빼고 앞 면의 기준(misO, bsdfPdf)으로 조명에 닿은 빛을 나눠 갖는다
    // 지나갈지는 직접광보다 먼저 정하고, 지나가면 이 면의 직접광은 건너뛴다(반사 쪽 직접광은 지나가지 않을 때 그만큼 키운다). 이렇게 해야 앞 면의 기준을 그림자 광선 너머로 들고 다니지 않아 유리가 없는 장면이 느려지지 않는다
    bool gPass = !delta && cov && s.trans > 0 && !(S.caustics && (M.flags & SGMF_CAUSTICS));   /* 전반사 각에서는 w.pT가 0이라 재질의 투과(s.trans)로 유리인지 본다 */
    for (int sub = 0; sub < 2; sub++) {   // sub 1 = 표면 아래를 지나 나온 점
    // ---- 직접광: 후보 여러 개 중 하나를 골라(RIS) 그림자 광선 1개로 계산
    float nonDelta = (s.deltaS ? 0.f : w.pS + w.pT) + (s.deltaC ? 0.f : w.pC) + w.pD + w.pL; bool nee = nonDelta > 0 && S.pLocal + S.pSun + S.pEnv > 0, keep = false; float neeK = 1;
    if (gPass && sub == 0 && w.pT > 0) {   // 다음 방향을 정할 난수를 미리 본다. 아래 "다음 방향"과 bsdfSample의 갈래 나누기와 같은 셈이어야 한다
      Rng pk = rng; if (nee) { pk.next2(); pk.next(); pk.next(); } float t = pk.next(); bool sx = ft(S, FT_SSS) && w.pX > 0, refr = true; if (sx) { if (t < w.pX) refr = false; t -= w.pX; }
      if (refr) { if (t < w.pC) refr = false; else if ((t -= w.pC) < w.pS) refr = false; else if ((t -= w.pS) < w.pD) refr = false; else if ((t -= w.pD) < w.pL) refr = false; }
      keep = refr; if (!refr) neeK = 1 / clampf(w.pC + w.pS + w.pD + w.pL + (sx ? w.pX : 0.f), 1e-6f, 1.f); }
    if (keep) { kp = bsdfPdf; np = misNp; misD += h.t; if (nee) { rng.next2(); rng.next(); rng.next(); } }   // 난수 순서만 맞춘다. 앞 면의 값은 이 갈래에서만 읽어야 한다(아래 직접광 갈래에서 읽으면 그림자 광선 너머로 들고 다니게 된다)
    else { misD = 0;
    if (nee) {
      int n = depth == 0 ? S.risN : (S.risN + 1) / 2; float wsum = 0; LSample best; BsdfE be; float bt = 0; float2 u0 = rng.next2(); float s0 = rng.next(), uk = rng.next(); best.group = 0;   /* uk: 후보를 고르는 난수. 하나를 나눠 쓴다. 후보마다 백색 난수를 새로 뽑으면 표본이 고르게 퍼진 순서가 깨져, 조명이 많은 방에서는 후보를 늘릴수록 노이즈가 커졌다 */
      for (int i = 0; i < n; i++) { LSample ls; float2 u; u.x = u0.x + i * .754877666f; u.x -= floorf(u.x); u.y = u0.y + i * .569840291f; u.y -= floorf(u.y);
        if (!sampleLight(S, s.P, s.N, w.pL > 0 || (w.pT > 0 && !s.deltaS), (i + s0) / n * .9999999f, u, ls)) continue; BsdfE e = bsdfEval(s, w, wq, ls.wi); if (gPass) e.refr = V(0); if (gcHere && S.gcMode == 2) e.diff = e.transl = V(0); if (ft(S, FT_CAUST) && S.caustics == 2 && seenDiff && (M.flags & SGMF_CAUSTICS)) e.spec = e.refr = V(0); if (!seenDiff) { if (ls.flags & SGLF_NOREFL) e.spec = V(0); if (ls.flags & SGLF_NOREFR) e.refr = V(0); } float mw = ls.pdf / (ls.pdf + e.pdf); float tg = lum((e.diff + e.spec + e.refr + e.transl) * ls.L) * mw; if (!(tg > 0)) continue;
        float rw = tg / ls.pdf; wsum += rw; float pk = rw / wsum; if (uk < pk) { uk /= pk; best = ls; be = e; bt = tg; best.pdf = mw; } else uk = fmin2((uk - pk) / (1 - pk), .99999994f); }
      if (bt > 0) { best.pdf *= neeK; bool up = dot(best.wi, s.ng) > 0; v3 so = up ? leavePt(s.P, s.ng, wq, s.eps) : offsetRay(s.P, -s.ng, s.eps);
        if (up) { v3 li = s.Ps - s.P; float ll = length(li); if (ll > 4 * s.eps) tr.stat(10); if (ll > 4 * s.eps && !tr.occluded(so, li / ll, ll + 4 * s.eps, VM_OPAQUE)) so = leavePt(s.Ps, s.ng, wq, s.eps); }   // 들어 올리는 길에 다른 면이 있으면 올리지 않는다
        v3 to; Hit th; v3 sd; float sl = aimLight(s.P, best, so, s.eps, sd); v3 T = !up && behindTie(S, tr, s, best.wi, to, th) ? V(0) : shadowT(S, tr, so, sd, sl, s.trans > 0 && !s.thin && up != s.entering);
        if (channel < 0 && lum(be.diff) > 0) { float q = lum(best.L) * fmax2(dot(best.wi, s.N), 0) * (best.pdf * wsum / (n * bt)); if (S.clampMax > 0) q = fmin2(q, S.clampMax * 20); if (q < 1e30f) { R.ch[AX_MISC].y += q; R.ch[AX_MISC].x += q * lum(T); } } // 그림자 채널
        if (maxc(T) > 0) { v3 k = thr * T * best.L * (best.pdf * wsum / (n * bt));
          if (channel < 0) { v3 a = clampL(k * be.diff, S.clampMax * 20), b = clampL(k * be.spec, S.clampMax * 5), c = clampL(k * be.refr, S.clampMax * 5), e = clampL(k * be.transl, S.clampMax * 20); if (F.lg) addLg(F, px, py, best.group, a + b + c + e); R.ch[CH_DIFFDIR] += lgGain(S, best.group, a); R.ch[best.env ? CH_REFLECT : CH_SPECULAR] += lgGain(S, best.group, b); R.ch[CH_REFRACT] += lgGain(S, best.group, c); R.ch[CH_TRANSL] += lgGain(S, best.group, e); }
          else { v3 qa = clampL(k * (be.diff + be.transl), S.clampMax * (depth == 0 ? 20.f : GI_CLAMP)), q = qa + clampL(k * (be.spec + be.refr), S.clampMax * (depth == 0 ? 20.f : seenDiff && S.caustics != 1 ? GI_CLAMP : 1.f)); /* 간접광: 확산 면이 받은 직접광은 느슨하게. 광택 면의 하이라이트는 확산 반사 뒤라서 거칠기를 넓혀 둔 면(surfAt의 .35)일 때만 느슨하게 하고, 날카로운 반사 화선은 그대로 누른다 */ if (ft(S, FT_GC) && S.gcMode == 1) gcDep(S, R, best.group, gcHere ? qa : q); if (F.lg) addLg(F, px, py, best.group, q); R.ch[channel] += lgGain(S, best.group, q); } } }
    } }
    // ---- 다음 방향
    float ulb = rng.next(); float2 u2 = rng.next2();
    if (ft(S, FT_SSS) && sub == 0 && w.pX > 0) {
      if (ulb < w.pX) { Surf e; v3 W; float k = (1 - w.eCoat) * (1 - s.metal) * (1 - s.trans) * (1 - w.eDiel) * (1 - s.transl) * s.sss / w.pX; if (!sssExit(S, tr, s, rng, wr, e, W)) break; thr *= W * k; if (!(maxc(thr) > 0) || !finite3(thr)) break;
        if (channel < 0) channel = CH_SSS; if (!seenDiff) R.ch[AX_GI].x = fmax2(M.giRecv, 0); seenDiff = true; s = e; wq = e.N; w.pC = w.pS = w.pT = w.pL = w.pX = w.eDiel = w.eCoat = 0; w.pD = 1; w.comp = V(1); continue; }
      ulb -= w.pX; }
    go = bsdfSample(s, w, wq, ulb, u2, b); break; }
    if (!go) break; if (gcHere && (S.gcMode == 1) == (b.lobe != LB_DIFF && b.lobe != LB_TRANSL)) break;   /* 모을 때는 확산 쪽만, 쓸 때는 광택 쪽만 이어 간다 */
    thr *= b.f; if (!(maxc(thr) > 0) || !finite3(thr)) break;
    if (channel < 0) channel = b.lobe == LB_DIFF ? CH_DIFFGI : b.lobe == LB_SPEC ? CH_REFLECT : b.lobe == LB_REFR ? CH_REFRACT : CH_TRANSL;
    bool below = dot(b.wi, s.ng) < 0; o = below ? offsetRay(s.P, -s.ng, s.eps) : leavePt(s.P, s.ng, wq, s.eps); d = b.wi; tmin = 0;
    if (kp < 0) { cl = S.clampMax * (b.lobe == LB_DIFF || b.lobe == LB_TRANSL || (seenDiff && S.caustics != 1 && !b.delta) ? GI_CLAMP : 1.f); bsdfPdf = b.pdf; delta = b.delta; cov = !(s.trans > 0 && !s.thin && below == s.entering); misNp = (octEnc(s.N) & ~1u) | (w.pL > 0 || (w.pT > 0 && !s.deltaS) ? 1u : 0u); } else { bsdfPdf = kp; delta = false; cov = true; misNp = np; }
    if (ft(S, FT_CAUST) && S.caustics == 2 && seenDiff && (M.flags & SGMF_CAUSTICS) && b.lobe != LB_DIFF && b.lobe != LB_TRANSL) cl = -1;   /* 확산 면에서 튄 광선이 caustics 재질에서 반사·굴절했다. 이 길로 조명에 닿는 빛은 광자가 이미 모아 두었으니 다시 세지 않는다(다음에 튈 때 풀린다) */   // 유리를 지나갈 때는 앞 면의 기준을 그대로 둔다(gPass 설명 참고). 유리 속으로 들어가는 광선이면 이 면의 직접광은 유리 밖을 보지 못했다(cov = false)
    if (below) { v3 to; if (behindTie(S, tr, s, d, to, hTie)) { tie = true; o = to; } }
    if (b.lobe == LB_REFR && !s.thin) R.ch[AX_SIGMA] = s.entering ? s.sigma : V(0);
    if (seenDiff) { hLobe = -1; R.ch[AX_HS] = R.ch[AX_HR] = V(0); } else { hLobe = b.lobe; R.ch[AX_HS] = b.qs; R.ch[AX_HR] = b.qr; }   // 확산 반사를 거친 빛은 숨긴 조명이라도 그대로 쓴다
    if (b.lobe == LB_DIFF || b.lobe == LB_TRANSL) { if (!seenDiff) R.ch[AX_GI].x = fmax2(M.giRecv, 0); seenDiff = true; vmask = VM_GI; } else { vmask = seenDiff ? VM_GI : b.lobe == LB_REFR ? VM_REFRACT : VM_REFLECT; minR = fmax2(minR, b.delta ? 0.f : .5f * sqrtf(sqrtf(s.ax * s.ay))); }
    if (b.lobe != LB_REFR || !b.delta) thru = false;
    depth++; if (depth > S.rrDepth) { float q = clampf(maxc(thr), .05f, .95f); if (rng.next() >= q) break; thr *= 1 / q; }
  }
  if (ft(S, FT_GC) && S.gcMode == 1 && R.ch[AX_GCK].z > 0) gcCount(S, R);
#undef ADD
#undef ADDN
}

// 물체·재질 ID도 출력 해상도로 모은다(작은 화소마다 두면 메모리가 네 배 든다). 이웃한 화소가 같은 칸에 함께 쓰므로 슈퍼샘플링할 때는 원자 연산을 쓴다
HD void addId(const KFilm& F, uint2* b, uint32_t x, uint32_t y, uint32_t id) {
  uint2* sl = b + ((size_t)(y / F.lgSS) * F.lgW + x / F.lgSS) * F.idN; uint32_t key = id + 1; if (!key) return; bool at = F.lgSS > 1;
  for (int i = 0; i < F.idN; i++) {
#ifdef __CUDACC__
    uint32_t c = sl[i].x; if (!c) { if (at) { c = atomicCAS(&sl[i].x, 0u, key); if (!c) c = key; } else sl[i].x = c = key; }
    if (c == key) { if (at) atomicAdd(&sl[i].y, 1u); else sl[i].y++; return; }
#else
    if (!at) { if (!sl[i].x) sl[i].x = key; if (sl[i].x == key) { sl[i].y++; return; } continue; }
    auto& a = *reinterpret_cast<std::atomic<uint32_t>*>(&sl[i].x); uint32_t c = a.load(std::memory_order_relaxed); if (!c && a.compare_exchange_strong(c, key)) c = key;   /* 실패하면 c에 먼저 들어간 값이 온다 */
    if (c == key) { reinterpret_cast<std::atomic<uint32_t>*>(&sl[i].y)->fetch_add(1, std::memory_order_relaxed); return; }
#endif
  }
}
HD void add4(float4* p, v3 c, float w) { p->x += c.x; p->y += c.y; p->z += c.z; p->w += w; }
// 한 픽셀에 표본 n개를 누적한다
template <class Tr> HD void renderPixel(const KScene& S, const KFilm& F, Tr& tr, uint32_t pix, int n) {
  if (ft(S, FT_CAUST) && S.cpMode == 1) { for (int k = 0; k < n; k++) tracePhoton(S, tr, pix, (uint32_t)(S.cpPass * 16 + k)); return; }   /* 광자를 쏘는 차례: 그림에는 아무것도 적지 않는다 */
  uint32_t x = pix % S.W, y = pix / S.W, c0 = F.count[pix];
  for (int k = 0; k < n; k++) {
    PathOut R; tracePath(S, F, tr, x, y, c0 + k, R); v3 t = V(0); for (int i = 0; i < CH_COUNT; i++) { t += R.ch[i]; addPl(F, x, y, i, R.ch[i]); } addPl(F, x, y, PL_DIFCOLOR, R.ch[AX_DIFCOL]); addPl(F, x, y, PL_SHADOW, V(R.ch[AX_MISC].x, R.ch[AX_MISC].y, 0));
    add4(F.beauty + pix, t, R.ch[AX_DEPTH].y);
    add4(F.albedo + pix, R.ch[AX_ALBEDO], 1); add4(F.normal + pix, R.ch[AX_NORMAL], 1); F.extra[pix].x += R.ch[AX_MISC].z; if (R.ch[AX_DEPTH].y > 0) { F.extra[pix].y += R.ch[AX_DEPTH].x; F.extra[pix].z += 1; }
    if (F.idObj) addId(F, F.idObj, x, y, f2u(R.ch[AX_ID].x)); if (F.idMtl) addId(F, F.idMtl, x, y, f2u(R.ch[AX_ID].y));
    float l = lum(t) * S.cam.exposureMul; l = l / (1 + l); F.stat[pix].x += l; F.stat[pix].y += l * l;
  }
  F.count[pix] = c0 + n;
}
