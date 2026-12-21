// 털·풀 가닥 한 올의 모양을 만든다. 3ds Max SDK를 쓰지 않아 콘솔에서 따로 시험할 수 있다(build/test/fur/fur_test.cpp)
// 가닥은 원점에서 +Z로 자란다. 스캐터가 이 모양 몇 개를 만들어 표면에 뿌린다
#pragma once
#include <cmath>
#include <cstdint>
#include <vector>
#include <algorithm>
namespace fur {
struct V3 { float x, y, z; };
inline V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; } inline V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; } inline V3 operator*(V3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; } inline V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; } inline float len(V3 a) { return sqrtf(dot(a, a)); }
inline V3 unit(V3 a, V3 or_ = {0, 0, 1}) { float l = len(a); return l > 1e-12f ? a * (1 / l) : or_; }
inline V3 turn(V3 v, V3 ax, float a) { float c = cosf(a), s = sinf(a); return v * c + cross(ax, v) * s + ax * (dot(ax, v) * (1 - c)); }   // ax(길이 1)를 축으로 a만큼 돌린다
struct Rnd { uint64_t s; Rnd(uint32_t a, uint32_t b) { s = ((uint64_t)a << 32 | b) * 0x9E3779B97F4A7C15ull + 0x632BE59BD9B4E019ull; }
  float operator()() { uint64_t z = (s += 0x9E3779B97F4A7C15ull); z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull; z = (z ^ (z >> 27)) * 0x94D049BB133111EBull; return (float)((z ^ (z >> 31)) >> 40) / 16777216.f; } };
// length 길이, thick 뿌리의 굵기, taper 끝으로 갈수록 가늘어지는 정도(1이면 끝이 뾰족), gravity 처지는 정도(0 곧게, 음수면 위로 선다), lean 처음 방향이 흐트러지는 정도
// curl 한 올이 말리는 각(라디안), knots 마디 수, sides 1은 납작한 잎, 3 이상은 둥근 대롱. 뒤의 Var는 올마다 달라지는 폭(0~1)
struct Par { float length = 1, thick = .03f, taper = .7f, gravity = 1, lean = .2f, curl = 0, lenVar = .2f, thickVar = .2f, gravVar = .2f, curlVar = .2f; int knots = 6, sides = 1; uint32_t seed = 1; };
struct Strand { std::vector<V3> P; std::vector<float> U; /* 꼭짓점마다 u(폭), v(뿌리 0 ~ 끝 1) */ std::vector<int> F; /* 삼각형마다 꼭짓점 셋 */ std::vector<unsigned char> E; /* 삼각형마다 보이는 모서리(비트 0~2). 사각형의 대각선은 숨긴다 */ std::vector<V3> line; /* 가운데 선(마디 수 + 1개) */ };
// id: 몇 번째 모양인지. tilt: 표면이 수평에서 기운 각(라디안). 이 좌표에서 중력은 (sin tilt, 0, -cos tilt) 쪽이다
inline void strand(const Par& p, uint32_t id, float tilt, Strand& o) {
  o = Strand(); Rnd r(p.seed * 2654435761u + 977u, id * 40503u + 131u); auto var = [&](float v) { return std::max(.05f, 1 + v * (r() * 2 - 1)); }; const float kPi = 3.14159265f;
  int K = std::max(1, std::min(64, p.knots)), S = p.sides < 3 ? 1 : std::min(16, p.sides); float L = p.length * var(p.lenVar), T = p.thick * var(p.thickVar), G = p.gravity * (1 + p.gravVar * (r() * 2 - 1)), C = p.curl * (1 + p.curlVar * (r() * 2 - 1));
  float az = r() * 2 * kPi, rho = sqrtf(r()) * p.lean; V3 d = unit({cosf(az) * rho, sinf(az) * rho, 1}), g = {sinf(tilt), 0, -cosf(tilt)};
  float a2 = r() * 2 * kPi, a3 = r() * 2 - 1, a4 = sqrtf(std::max(0.f, 1 - a3 * a3)); V3 cax = {cosf(a2) * a4, sinf(a2) * a4, a3}; // 말리는 축: 아무 방향
  V3 side = cross(d, g); if (len(side) < 1e-3f) side = cross(d, V3{cosf(a2), sinf(a2), 0}); side = unit(side, {1, 0, 0}); // 잎의 폭 방향. 넓은 면으로 휘도록 휘는 평면에 수직으로 둔다
  V3 at = {0, 0, 0}; float seg = L / K; bool point = p.taper > .999f; int per = S == 1 ? 2 : S;
  for (int k = 0; k <= K; k++) { float s = (float)k / K, w = T * std::max(0.f, 1 - p.taper * s) * .5f; o.line.push_back(at);
    if (k == K && point) { o.P.push_back(at); o.U.push_back(.5f); o.U.push_back(1); }
    else if (S == 1) { o.P.push_back(at - side * w); o.P.push_back(at + side * w); o.U.push_back(0); o.U.push_back(s); o.U.push_back(1); o.U.push_back(s); }
    else { V3 b = cross(d, side); for (int i = 0; i < S; i++) { float a = 2 * kPi * i / S; o.P.push_back(at + (side * cosf(a) + b * sinf(a)) * w); o.U.push_back((float)i / S); o.U.push_back(s); } }
    if (k == K) break; at = at + d * seg;
    // 중력: 기운 만큼 더 휜다(곧게 선 올은 그대로 선다). 뿌리는 뻣뻣하고 끝으로 갈수록 잘 휜다
    V3 ax = cross(d, g); float sn = len(ax); if (sn > 1e-5f && G != 0) { float ang = atan2f(sn, dot(d, g)), da = G * sn * 1.5f / K * (.5f + s); da = da > 0 ? std::min(da, ang) : std::max(da, ang - kPi); d = unit(turn(d, ax * (1 / sn), da)); }
    if (C != 0) d = unit(turn(d, cax, C / K));
    side = side - d * dot(side, d); if (len(side) < 1e-4f) side = cross(d, cax); side = unit(side, {1, 0, 0}); }
  auto tri = [&](int a, int b, int c, int vis) { o.F.push_back(a); o.F.push_back(b); o.F.push_back(c); o.E.push_back((unsigned char)vis); }; auto quad = [&](int a, int b, int c, int e) { tri(a, b, c, 3); tri(a, c, e, 6); };
  for (int k = 0; k < K; k++) { int a = k * per, b = a + per; bool tip = point && k == K - 1;
    if (S == 1) { if (tip) tri(a, a + 1, b, 7); else quad(a, a + 1, b + 1, b); }
    else for (int i = 0; i < S; i++) { int j = (i + 1) % S; if (tip) tri(a + i, a + j, b, 7); else quad(a + i, a + j, b + j, b + i); } }
  if (S > 1 && !point) { int c = (int)o.P.size(), a = K * per; o.P.push_back(at); o.U.push_back(.5f); o.U.push_back(1); for (int i = 0; i < S; i++) tri(a + i, a + (i + 1) % S, c, 1); } } // 대롱의 끝을 막는다
// 표면이 기운 각을 몇 단계로 나눠 모양을 따로 만든다(중력이 늘 아래를 향하게). 단계 b의 각
const int TILTS = 7; inline float tiltOf(int b) { return 3.14159265f * b / (TILTS - 1); } inline int tiltAt(float ang) { return std::max(0, std::min(TILTS - 1, (int)(ang / (3.14159265f / (TILTS - 1)) + .5f))); }
}
