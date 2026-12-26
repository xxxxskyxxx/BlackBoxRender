// BlackBoxBitmap의 색 보정 계산. 3ds Max 미리보기(재질 편집기, 뷰포트)와 엔진에 보낼 그림이 같은 식을 쓴다
#pragma once
#include "sky.h"
#include <Materials/TextureOutput.h>
enum BmpSlot { BS_NONE, BS_COLOR, BS_DATA, BS_NORMAL };   // 이 맵이 꽂힌 자리의 종류
enum BmpRef { BR_PB, BR_BMP, BR_OUT, BR_N };              // 참조: 값 블록, 안쪽 비트맵(파일·감마·좌표), Output(곡선)
struct BmpFix {
  int ch = 0; bool gam = true /* 색 그림: 보정을 눈에 보이는 값(감마 2.2)에서 한다 */, mono = false, inv = false;
  float hue = 0, sat = 1, bri = 1, con = 1, g = 1, inB = 0, inW = 1, mid = 1, outB = 0, outW = 1, ev = 0 /* 노출(스톱). 맨 끝에 2^ev를 곱한다 */; Color tint{1, 1, 1}; TextureOutput* out = nullptr; wstr outKey;
  // lin: 그림을 선형으로 읽었다, gray: 흑백으로 바꾼다
  void read(IParamBlock2* pb, TimeValue t, bool lin, bool gray, TextureOutput* o) {
    auto F = [&](int i) { return pb->GetFloat(i, t); }; gam = !lin; mono = gray; ch = pb->GetInt(SB_channel, t); if (ch == 4) ch = 0; /* 알파는 읽는 쪽에서 고른다 */
    hue = F(SB_hue) / 360; sat = 1 + F(SB_saturation); bri = 1 + F(SB_brightness); con = 1 + F(SB_contrast); g = F(SB_ccGamma); tint = pb->GetColor(SB_tint, t); inv = pb->GetInt(SB_invert, t) != 0;
    ev = F(SB_exposure); inB = F(SB_inBlack); inW = F(SB_inWhite); mid = F(SB_midGamma); outB = F(SB_outBlack); outW = F(SB_outWhite); out = nullptr; outKey.clear();
    if (o) { Interval iv = FOREVER; o->Update(t, iv); bool same = true; wstr k = L"out"; for (int i = 0; i <= 8; i++) { float q = i / 8.f; AColor c = o->Filter(AColor(q, q * .5f, q * .25f, 1.f)); if (fabsf(c.r - q) > 1e-3f || fabsf(c.g - q * .5f) > 1e-3f || fabsf(c.b - q * .25f) > 1e-3f) same = false; wchar_t b[64]; swprintf_s(b, L",%.4g,%.4g,%.4g", c.r, c.g, c.b); k += b; } if (!same) { out = o; outKey = k; } } }
  bool levels() const { return inB != 0 || inW != 1 || mid != 1 || outB != 0 || outW != 1; }
  bool colorOps() const { return hue != 0 || sat != 1 || bri != 1 || con != 1 || g != 1 || tint != Color(1, 1, 1); }
  bool plain() const { return !ch && !mono && !inv && !out && !levels() && !colorOps() && ev == 0; }
  wstr key() const { wchar_t b[400]; swprintf_s(b, L"bb%d,%d,%d,%d,%g,%g,%g,%g,%g,%g,%g,%g,%g,%g,%g,%g,%g,%g", ch, (int)gam, (int)mono, (int)inv, hue, sat, bri, con, g, inB, inW, mid, outB, outW, tint.r, tint.g, tint.b, ev); return b + outKey; }
  // 순서: 채널 → 레벨 → 색상·채도·밝기·대비·감마 → 색조 → 반전 → Output 곡선 → 흑백
  void apply(float* v, bool shown = false) const { // shown: 3ds Max EvalColor처럼 이미 화면용(감마 2.2) 값이면 감마 변환을 건너뛴다
    bool gm = gam && !shown;
    float c[3] = {v[0], v[1], v[2]}; if (ch >= 1 && ch <= 3) c[0] = c[1] = c[2] = v[ch - 1]; else if (ch == 5) c[0] = c[1] = c[2] = .2126f * v[0] + .7152f * v[1] + .0722f * v[2];
    bool work = levels() || colorOps() || inv; if (work) {
      if (gm) for (float& q : c) q = powf(std::max(0.f, q), 1 / 2.2f);
      if (levels()) for (float& q : c) { float x = std::max(0.f, (q - inB) / std::max(1e-4f, inW - inB)); if (mid != 1) x = powf(x, 1 / std::max(.01f, mid)); q = outB + x * (outW - outB); }
      if (colorOps()) { float a = hue * 6.2831853f, k = cosf(a), n = sinf(a) * .57735027f, o = (1 - k) / 3, x = c[0], y = c[1], z = c[2]; if (hue != 0) { c[0] = x * (k + o) + y * (o - n) + z * (o + n); c[1] = x * (o + n) + y * (k + o) + z * (o - n); c[2] = x * (o - n) + y * (o + n) + z * (k + o); }
        float l = .2126f * c[0] + .7152f * c[1] + .0722f * c[2]; for (int i = 0; i < 3; i++) { float q = (l + (c[i] - l) * sat) * bri; q = std::max(0.f, (q - .5f) * con + .5f); if (g != 1) q = powf(q, 1 / std::max(.01f, g)); c[i] = q * tint[i]; } }
      if (inv) for (float& q : c) q = 1 - q;
      if (gm) for (float& q : c) q = powf(std::max(0.f, q), 2.2f); }
    if (out) { AColor a = out->Filter(AColor(c[0], c[1], c[2], 1.f)); c[0] = a.r; c[1] = a.g; c[2] = a.b; }
    if (mono) c[0] = c[1] = c[2] = .2126f * c[0] + .7152f * c[1] + .0722f * c[2];
    if (ev != 0) { float k = powf(2.f, ev); if (gam && shown) k = powf(k, 1 / 2.2f); for (float& q : c) q *= k; } // 화면용 값(감마 2.2)에는 같은 밝기가 되게 곱한다
    for (int i = 0; i < 3; i++) v[i] = std::isfinite(c[i]) ? c[i] : 0.f; }
};
// 맵이 쓰는 그림 경로(찾지 못하면 적힌 그대로)
inline wstr bmpFile(IParamBlock2* pb, TimeValue t) { if (!pb) return L""; const MCHAR* s = pb->GetAssetUser(SB_file, t).GetFileName().data(); return s ? s : L""; }
// 무작위 기준 목록(Off, 물체, 덩어리, 폴리곤, 재질 번호, 반복 칸) → 엔진 번호. 끄면 -1
inline int bmpVaryBy(int i) { static const int m[6] = {-1, SGR_OBJECT, SGR_ELEMENT, SGR_POLY, SGR_MTLID, SGR_TILE}; return i >= 0 && i < 6 ? m[i] : -1; }
void bmpSync(Texmap* m, TimeValue t); void bmpHold(int k); // bmpmap.cpp: 안쪽 비트맵의 좌표를 값에 맞춘다
