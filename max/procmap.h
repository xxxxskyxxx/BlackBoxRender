// BlackBoxNoise, BlackBoxSmoke, BlackBoxGradient, BlackBoxMix의 계산. 맵(maps.cpp), 내보내기(texexport.h), 변환(sceneconv.cpp)이 함께 쓴다
#pragma once
#include "sky.h"
#include <texutil.h>
#include <algorithm>
#include <cmath>
// 절차 맵을 굽는 데 쓰는 최소한의 음영 문맥
class BakeSC : public ShadeContext { public:
  Point3 uvw, p, v{0, 0, -1}, n{0, 0, 1}; float d = 1 / 512.f; TimeValue t = 0; BakeSC() { doMaps = TRUE; filterMaps = FALSE; backFace = FALSE; mtlNum = 0; nLights = 0; shadow = FALSE; ambientLight = Color(0, 0, 0); }
  BOOL InMtlEditor() override { return FALSE; } LightDesc* Light(int) override { return nullptr; } TimeValue CurTime() override { return t; } int FaceNumber() override { return 0; } Point3 Normal() override { return n; } Point3 GNormal() override { return n; } Point3 V() override { return v; } void SetView(Point3 q) override { v = q; } Point3 ReflectVector() override { return v; } Point3 RefractVector(float) override { return v; }
  Point3 CamPos() override { return Point3(0, 0, 0); } Point3 P() override { return p; } Point3 DP() override { return Point3(d, d, 0.f); } Point3 PObj() override { return p; } Point3 DPObj() override { return Point3(d, d, 0.f); } Box3 ObjectBox() override { return Box3(Point3(-1, -1, -1), Point3(1, 1, 1)); } Point3 PObjRelBox() override { return p; } Point3 DPObjRelBox() override { return Point3(d, d, 0.f); }
  void ScreenUV(Point2& a, Point2& b) override { a = Point2(uvw.x, uvw.y); b = Point2(d, d); } IPoint2 ScreenCoord() override { return IPoint2((int)(uvw.x * 512), (int)(uvw.y * 512)); } Point3 UVW(int) override { return uvw; } Point3 DUVW(int) override { return Point3(d, d, 0.f); } void DPdUVW(Point3 q[3], int) override { q[0] = Point3(1, 0, 0); q[1] = Point3(0, 1, 0); q[2] = Point3(0, 0, 1); }
  void GetBGColor(Color& a, Color& b, BOOL) override { a = b = Color(0, 0, 0); } Point3 PointTo(const Point3& q, RefFrame) override { return q; } Point3 PointFrom(const Point3& q, RefFrame) override { return q; } Point3 VectorTo(const Point3& q, RefFrame) override { return q; } Point3 VectorFrom(const Point3& q, RefFrame) override { return q; }
#if MAX_PRODUCT_YEAR_NUMBER >= 2024 // 2023에는 없는 함수
 Matrix3 MatrixTo(RefFrame) override { return Matrix3(); } Matrix3 MatrixFrom(RefFrame) override { return Matrix3(); }
#endif
};

// 3D 좌표 설정이 점을 옮기는 식을 네 점에서 읽어 행렬로 만든다(3ds Max의 계산을 그대로 쓰므로 순서를 어림하지 않는다)
inline Matrix3 xyzMat(XYZGen* g, TimeValue t) {
  Interval iv = FOREVER; g->Update(t, iv); BakeSC sc; sc.t = t; Point3 r[4], d; for (int i = 0; i < 4; i++) { Point3 a(0, 0, 0); if (i) a[i - 1] = 1; sc.p = sc.uvw = a; g->GetXYZ(sc, r[i], d); }
  Matrix3 m(1); for (int i = 0; i < 3; i++) m.SetRow(i, r[i + 1] - r[0]); m.SetRow(3, r[0]); return m; }
struct HoldOff { HoldOff() { theHold.Suspend(); } ~HoldOff() { theHold.Resume(); } };

struct NoiseMap { // 3ds Max의 Noise 맵과 같은 식
  int kind = 0, coord = 0, ch = 1; float levels = 3, lo = 0, hi = 1, phase = 0, size = 25, power = 1.5f; /* kind 3 = Smoke 맵: levels 겹 수, power 지수 */ Matrix3 M{1};
  void place(const Matrix3& a, float s) { size = std::max(1e-6f, s); M = a; for (int i = 0; i < 4; i++) M.SetRow(i, a.GetRow(i) / size); }
  float at(Point3 q) const {
    Point3 p = q * M; float r = 0; if (kind == 3) { float s = 1, k = phase; for (int i = 0; i < (int)levels && i < 20; i++) { r += fabsf(noise3(p + vel(i) * k)) * s; p = p * 2.f; s *= .5f; k *= 2.4f; } return r >= 1 ? 1.f : powf(r, power); }
    if (kind == 0) r = .5f * (1 + noise4(p, phase)); else { float f = 1, l = levels; for (int i = 0; i < 12 && l > 0; i++) { float k = noise4(p * f, phase) / f; if (kind == 2) k = fabsf(k); r += l >= 1 ? k : l * k; l -= 1; f *= 2; } if (kind == 1) r = .5f * (r + 1); }
    if (lo < hi) r = (r - lo) / (hi - lo); return std::min(1.f, std::max(0.f, r)); }
  float span() const { float m = 0; for (int i = 0; i < 3; i++) m = std::max(m, Length(M.GetRow(i))); return m > 1e-9f ? 1 / m : size; }   // 무늬 한 칸의 크기(맵에 들어오는 좌표의 단위)
  static Point3 vel(int i) { static const std::vector<Point3> v = [] { std::vector<Point3> a; unsigned s = 0x8563; auto f = [&] { s = s * 214013u + 2531011u; return ((int)((s >> 16) & 0x7fff) - 16384) / 16384.f; }; for (int k = 0; k < 20; k++) { float x = f(), y = f(), z = f(); a.push_back(Point3(x, y, z)); } return a; }(); return v[i]; }   // Phase가 바뀔 때 겹마다 흘러가는 방향(3ds Max와 같은 난수)
  void pos(IParamBlock2* b, TimeValue t, int of, int ti, int an, int sz) { XYZGen* g = GetNewDefaultXYZGen(); if (g && g->IsStdXYZGen()) { StdXYZGen* s = (StdXYZGen*)g; s->SetCoordSystem(coord == 0 ? XYZ_COORDS : coord == 1 ? XYZ_WORLD_COORDS : UVW_COORDS); for (int i = 0; i < 3; i++) { s->SetOffs(i, b->GetFloat(of + i, t), t); s->SetScl(i, b->GetFloat(ti + i, t), t); s->SetAng(i, b->GetFloat(an + i, t) * PI / 180, t); } place(xyzMat(g, t), b->GetFloat(sz, t)); } if (g) g->MaybeAutoDelete(); }
  void readSmoke(IParamBlock2* b, TimeValue t) { HoldOff off; kind = 3; coord = b->GetInt(SF_coord, t); ch = b->GetInt(SF_mapChannel, t); levels = (float)b->GetInt(SF_iterations, t); power = b->GetFloat(SF_exponent, t); phase = b->GetFloat(SF_phase, t); pos(b, t, SF_offsetX, SF_tileX, SF_angleX, SF_size); }
  void read(IParamBlock2* b, TimeValue t) {
    HoldOff off; kind = b->GetInt(NZ_type, t); coord = b->GetInt(NZ_coord, t); ch = b->GetInt(NZ_mapChannel, t); levels = b->GetFloat(NZ_levels, t); lo = b->GetFloat(NZ_low, t); hi = b->GetFloat(NZ_high, t); phase = b->GetFloat(NZ_phase, t);
    pos(b, t, NZ_offsetX, NZ_tileX, NZ_angleX, NZ_size); }
};

// 두 색 섞기. core/sg_kernel.h의 mixMode와 같은 식, 차례는 SgMixMode와 같다
inline float mixOne(float a, float b, int m) {
  switch (m) { case 1: return a * b; case 2: return a + b; case 3: return 1 - (1 - a) * (1 - b); case 4: return a < .5f ? 2 * a * b : 1 - 2 * (1 - a) * (1 - b); case 5: return a - b; case 6: return fabsf(a - b); case 7: return std::min(a, b); case 8: return std::max(a, b); case 9: return (a + b) * .5f;
    case 10: return a >= 1 ? 1.f : b <= 0 ? 0.f : std::max(0.f, 1 - (1 - a) / b); case 11: return std::max(0.f, a + b - 1); case 12: return a <= 0 ? 0.f : b >= 1 ? 1.f : std::min(1.f, a / (1 - b)); case 13: return b < .5f ? 2 * a * b + a * a * (1 - 2 * b) : 2 * a * (1 - b) + sqrtf(std::max(0.f, a)) * (2 * b - 1);
    case 14: return b < .5f ? 2 * a * b : 1 - 2 * (1 - a) * (1 - b); case 15: return a + b - 2 * a * b; } return b; }
enum { MIX_LAYERS = 8 };
inline int lxOf(int i) { static const int id[MIX_LAYERS] = {LX_on1, LX_on2, LX_on3, LX_on4, LX_on5, LX_on6, LX_on7, LX_on8}; return id[i]; }   // 층 하나: 켬, 색, 맵, 마스크, 세기, 방식이 이 차례로 이어진다
enum { LXO_COLOR = 1, LXO_MAP, LXO_MASK, LXO_AMOUNT, LXO_MODE };

enum GradShape { GS_U, GS_V, GS_RADIAL, GS_BOX, GS_DIAG, GS_CORNER, GS_PONG, GS_SPIRAL, GS_SWEEP, GS_TARTAN, GS_MAP };
struct GradMap { // 3ds Max의 Gradient, Gradient Ramp와 같은 식. 노이즈는 한 장(0~1) 안에서 계산되고 장마다 되풀이된다
  struct Key { float p; Color c; }; std::vector<Key> k; int shape = 0, blend = 0, nkind = 0, ch = 1, wrap = U_WRAP | V_WRAP; float amount = 0, sz = 20, levels = 4, lo = 0, hi = 1, phase = 0, sd = 0, org = 1; Matrix3 M{1};   // org: 노이즈 좌표의 시작점(3ds Max Gradient의 방사형은 장 가운데가 기준)
  static float soft(float x, float a, float b, float d) { if (d < 1e-6f) return std::min(b, std::max(a, x)); if (x <= a - d) return a; if (x < a + d) return a + (x - a + d) * (x - a + d) / (4 * d); if (x >= b + d) return b; if (x > b - d) return b - (b + d - x) * (b + d - x) / (4 * d); return x; }
  float noise(Point3 p) const { float r = 0; if (nkind == 0) r = noise3(p); else { float f = 1, l = levels; for (int i = 0; i < 12 && l > 0; i++) { float q = noise3(p * f) / f; if (nkind == 2) q = fabsf(q); r += l >= 1 ? q : l * q; l -= 1; f *= 2; } } if (lo < hi) r = 2 * soft((r + 1) * .5f, lo, hi, sd) - 1; return r; }
  float where(float u, float v) const {
    float x = u - .5f, y = v - .5f, a = u; switch (shape) { case GS_V: a = v; break; case GS_RADIAL: a = 2 * sqrtf(x * x + y * y); break; case GS_BOX: a = 2 * std::max(fabsf(x), fabsf(y)); break; case GS_DIAG: a = fabsf(u - v) * 1.41421356f; break; case GS_CORNER: a = u * u; break;
      case GS_PONG: a = std::max(u, v) > 1e-9f ? std::min(u, v) / std::max(u, v) : 1; break; case GS_SPIRAL: a = atan2f(-x, y) / (2 * PI); if (a < 0) a += 1; break; case GS_SWEEP: a = atan2f(u, v) / (PI * .5f); break; case GS_TARTAN: a = std::max(1 - 2 * fabsf(x), 1 - 2 * fabsf(y)); break; }
    return shift(a, u, v); }
  float shift(float a, float u, float v) const { a = std::min(1.f, std::max(0.f, a)); if (amount != 0) a = std::min(1.f, std::max(0.f, a + amount * noise(Point3(u * sz + org, v * sz + org, phase)))); return a; }
  Color ramp(float a) const {
    if (k.empty()) return Color(.5f, .5f, .5f); if (a <= k.front().p) return k.front().c; if (a >= k.back().p) return k.back().c; size_t i = 1; while (i + 1 < k.size() && a >= k[i].p) i++; const Key &x = k[i - 1], &y = k[i]; if (blend == 2) return x.c; float w = y.p > x.p ? (a - x.p) / (y.p - x.p) : 1; if (blend == 1) w = w * w * (3 - 2 * w); return x.c + (y.c - x.c) * w; }
  Color at(float u, float v) const { return ramp(where(u, v)); }
  bool uv(Point3 q, float& u, float& v) const { // 반복과 거울까지 넣은 한 장 안의 좌표. 반복하지 않는 바깥이면 false
    Point3 p = Point3(q.x, q.y, 0.f) * M; u = p.x; v = p.y; auto one = [](float& a, bool rep, bool mir) { if (mir) { a -= 2 * floorf(a * .5f); if (a > 1) a = 2 - a; return true; } if (!rep) return a >= 0 && a <= 1; a -= floorf(a); return true; }; bool x = one(u, (wrap & U_WRAP) != 0, (wrap & U_MIRROR) != 0), y = one(v, (wrap & V_WRAP) != 0, (wrap & V_MIRROR) != 0); return x && y; }
  void keys(IParamBlock2* b, TimeValue t) { k.clear(); for (int i = 0; i < 16; i++) { int j = gdKey(i); if (b->GetInt(j, t)) k.push_back({b->GetFloat(j + 2, t) * .01f, b->GetColor(j + 1, t)}); } std::stable_sort(k.begin(), k.end(), [](const Key& x, const Key& y) { return x.p < y.p; }); shape = b->GetInt(GD_shape, t); blend = b->GetInt(GD_blend, t); }
  static int gdKey(int i) { return i < 8 ? GD_on1 + i * 3 : GD_on9 + (i - 8) * 3; }
  void read(IParamBlock2* b, TimeValue t) {
    keys(b, t); HoldOff off; ch = b->GetInt(GD_mapChannel, t); amount = b->GetFloat(GD_amount, t); nkind = b->GetInt(GD_noiseType, t); sz = 20 / std::max(1e-4f, b->GetFloat(GD_noiseSize, t)); org = b->GetInt(GD_noiseMid, t) ? 1 - .5f * sz : 1; levels = b->GetFloat(GD_levels, t); phase = b->GetFloat(GD_phase, t); lo = b->GetFloat(GD_low, t); hi = b->GetFloat(GD_high, t); if (lo > hi) std::swap(lo, hi); sd = (hi - lo) * .5f * b->GetFloat(GD_smooth, t);
    bool mu = b->GetInt(GD_mirrorU, t) != 0, mv = b->GetInt(GD_mirrorV, t) != 0; wrap = (mu ? U_MIRROR : b->GetInt(GD_repeatU, t) ? U_WRAP : 0) | (mv ? V_MIRROR : b->GetInt(GD_repeatV, t) ? V_WRAP : 0);
    UVGen* g = GetNewDefaultUVGen(); if (g && g->IsStdUVGen()) { StdUVGen* s = (StdUVGen*)g; s->SetUScl(b->GetFloat(GD_tileU, t), t); s->SetVScl(b->GetFloat(GD_tileV, t), t); s->SetUOffs(b->GetFloat(GD_offsetU, t), t); s->SetVOffs(b->GetFloat(GD_offsetV, t), t); s->SetWAng(b->GetFloat(GD_rotW, t) * PI / 180, t); Interval iv = FOREVER; s->Update(t, iv); s->GetUVTransform(M); } if (g) g->MaybeAutoDelete(); }
};
