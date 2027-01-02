// 스마트 맵: SkyAO, SkyDirt, SkyColorCorrect, SkyUVRandom, SkyMultiTex 와 빠른 맵
#include "sky.h"
#include "procmap.h"
#include <mutex>
#include <algorithm>
#include <cmath>
enum { K_AO, K_DIRT, K_CC, K_UVR, K_MULTI, K_TILE, K_NOISE, K_GRAD, K_SMOKE, K_MIX, K_N };
static const TCHAR* kName[K_N] = {_T("BlackBoxAO"), _T("BlackBoxDirt"), _T("BlackBoxColorCorrect"), _T("BlackBoxUVRandom"), _T("BlackBoxMultiTex"), _T("BlackBoxAutoTile"), _T("BlackBoxNoise"), _T("BlackBoxGradient"), _T("BlackBoxSmoke"), _T("BlackBoxMix")};
static const Class_ID kCid[K_N] = {SKYAO_CID, SKYDIRT_CID, SKYCC_CID, SKYUVR_CID, SKYMULTI_CID, SKYTILE_CID, SKYNOISE_CID, SKYGRAD_CID, SKYSMOKE_CID, SKYMIX_CID};
class SkyTexCD : public ClassDesc2 { public: int k; SkyEntry en; SkyCompat co; SkyTexCD(int i) : k(i) { en.d = this; en.cat = _M("Maps\\BLACK BOX RENDER"); co.Init(*this); } FPInterface* GetInterface(Interface_ID i) override { return i == IMATERIAL_BROWSER_ENTRY_INFO_INTERFACE ? &en : ClassDesc2::GetInterface(i); }
  int IsPublic() override { return TRUE; } void* Create(BOOL loading) override; const TCHAR* ClassName() override { return kName[k]; } const TCHAR* NonLocalizedClassName() MX_OV { return kName[k]; } SClass_ID SuperClassID() override { return TEXMAP_CLASS_ID; } Class_ID ClassID() override { return kCid[k]; }
  const TCHAR* Category() override { return TEXMAP_CAT_3D; } const TCHAR* InternalName() override { return kName[k]; } HINSTANCE HInstance() override { return hInstance; } };
static SkyTexCD cdT[K_N] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9}; // 주소를 등록하므로 복사하지 않는다
 ClassDesc2* descSkyTex(int i) { return &cdT[i]; }

class TexProc : public LangProc { public:
  INT_PTR Dlg(TimeValue, IParamMap2* map, HWND h, UINT msg, WPARAM w, LPARAM) override {
    if (msg != WM_COMMAND || LOWORD(w) != IDC_SX_LOAD) return FALSE; std::vector<wstr> f; if (!pickImages(h, L"BlackBoxMultiTex: choose one or more images", f, true)) return TRUE; IParamBlock2* pb = map->GetParamBlock(); if (f.size() > SKY_SLOTS) f.resize(SKY_SLOTS);
    theHold.Begin(); for (int i = 0; i < SKY_SLOTS; i++) { bool on = i < (int)f.size(); pb->SetValue(SX_on1 + i * 3, 0, on ? 1 : 0); pb->SetValue(SX_map1 + i * 3, 0, on ? bmpTex(f[i], false) : (Texmap*)nullptr); } theHold.Accept(L"BlackBoxMultiTex Images"); map->Invalidate(); return TRUE; }
  void DeleteThis() override {} };
static TexProc texProc;
class GradProc : public LangProc { public: // 색 띠를 그리고, 뒤집기와 고르게 놓기를 한다
  static void bar(HWND h) { if (HWND b = h ? GetDlgItem(h, IDC_GD_BAR) : nullptr) InvalidateRect(b, nullptr, FALSE); }
  void Update(TimeValue, Interval&, IParamMap2* m) override { bar(m->GetHWnd()); }
  INT_PTR Dlg(TimeValue t, IParamMap2* map, HWND h, UINT msg, WPARAM w, LPARAM l) override {
    IParamBlock2* pb = map->GetParamBlock(); if (!pb) return FALSE;
    if (msg == WM_DRAWITEM && w == IDC_GD_BAR) { auto* d = (DRAWITEMSTRUCT*)l; GradMap g; g.keys(pb, t); RECT r = d->rcItem; int W = std::max(1L, r.right - r.left); for (int x = 0; x < W; x++) { Color c = g.ramp((x + .5f) / W); auto b8 = [](float v) { return (int)(powf(std::min(1.f, std::max(0.f, v)), 1 / 2.2f) * 255 + .5f); }; RECT q = {r.left + x, r.top, r.left + x + 1, r.bottom}; HBRUSH b = CreateSolidBrush(RGB(b8(c.r), b8(c.g), b8(c.b))); FillRect(d->hDC, &q, b); DeleteObject(b); } return TRUE; }
    if (msg != WM_COMMAND) return FALSE; int id = LOWORD(w); if (id != IDC_GD_REV && id != IDC_GD_EVEN) return FALSE;
    theHold.Begin(); if (id == IDC_GD_REV) { for (int i = 0; i < 16; i++) { int j = GradMap::gdKey(i) + 2; pb->SetValue(j, t, 100 - pb->GetFloat(j, t)); } } else { std::vector<std::pair<float, int>> v; for (int i = 0; i < 16; i++) { int j = GradMap::gdKey(i); if (pb->GetInt(j, t)) v.push_back({pb->GetFloat(j + 2, t), j + 2}); } std::stable_sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.first < b.first; }); for (size_t i = 0; i < v.size() && v.size() > 1; i++) pb->SetValue(v[i].second, t, 100.f * i / (v.size() - 1)); }
    theHold.Accept(L"BlackBoxGradient Colors"); map->Invalidate(); bar(h); return TRUE; }
  void DeleteThis() override {} };
static GradProc gradProc;
SA_BLOCK(&cdT[K_AO], 0);
SD_BLOCK(&cdT[K_DIRT], 0);
SK_BLOCK(&cdT[K_CC], 0);
SV_BLOCK(&cdT[K_UVR], 0);
SX_BLOCK(&cdT[K_MULTI], 0);
ST_BLOCK(&cdT[K_TILE], 0);
NZ_BLOCK(&cdT[K_NOISE], 0);
GD_BLOCK(&cdT[K_GRAD], 0);
SF_BLOCK(&cdT[K_SMOKE], 0);
LX_BLOCK(&cdT[K_MIX], 0);
static ParamBlockDesc2* kBlk[K_N] = {&blkSA, &blkSD, &blkSK, &blkSV, &blkSX, &blkST, &blkNZ, &blkGD, &blkSF, &blkLX};

// ---- 다른 렌더러와 미리보기를 위한 계산. SkyGI 렌더에서는 엔진이 정확히 계산한다
static uint32_t hs(uint32_t x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; return x; }
static float rn(uint32_t h, int i) { return (hs(h + i * 0x9e3779b9u) >> 8) * 5.9604644775390625e-8f; }
static void cc(Color& c, float hue, float sat, float bri, float con, float gam) { // core/sg_kernel.h의 ccApply와 같은 식
  float s[3]; for (int i = 0; i < 3; i++) s[i] = powf(std::max(0.f, c[i]), 1 / 2.2f);
  float a = hue * 6.2831853f, k = cosf(a), n = sinf(a) * .57735027f, o = (1 - k) / 3, x = s[0], y = s[1], z = s[2]; s[0] = x * (k + o) + y * (o - n) + z * (o + n); s[1] = x * (o + n) + y * (k + o) + z * (o - n); s[2] = x * (o - n) + y * (o + n) + z * (k + o);
  float l = .2126f * s[0] + .7152f * s[1] + .0722f * s[2]; for (int i = 0; i < 3; i++) { float q = (l + (s[i] - l) * sat) * bri; q = std::max(0.f, (q - .5f) * con + .5f); c[i] = powf(powf(q, 1 / std::max(.01f, gam)), 2.2f); } }

class SkyTex : public Texmap { public:
  NoiseMap nz; GradMap gd; bool fresh = false; std::mutex mx; // BlackBoxNoise와 BlackBoxGradient의 계산 준비(좌표 행렬 등)
  void calc(TimeValue t) { if (k != K_NOISE && k != K_GRAD && k != K_SMOKE) return; std::lock_guard<std::mutex> g(mx); if (fresh || !pb) return; if (k == K_NOISE) nz.read(pb, t); else if (k == K_SMOKE) nz.readSmoke(pb, t); else gd.read(pb, t); fresh = true; }
  void stale() { std::lock_guard<std::mutex> g(mx); fresh = false; }
  bool isNz() const { return k == K_NOISE || k == K_SMOKE; } bool isProc() const { return isNz() || k == K_GRAD || k == K_MIX; }
  AColor layers(ShadeContext& sc) { // BlackBoxMix: 아래층부터 하나씩 쌓는다
    Texmap* m = pb->GetTexmap(LX_baseMap); Color c = pb->GetColor(LX_baseColor); if (m) { AColor a = m->EvalColor(sc); c = Color(a.r, a.g, a.b); } const bool al = pb->GetInt(LX_useAlpha) != 0;
    for (int i = 0; i < MIX_LAYERS; i++) { const int j = lxOf(i); if (!pb->GetInt(j)) continue; float w = pb->GetFloat(j + LXO_AMOUNT) * .01f; if (Texmap* q = pb->GetTexmap(j + LXO_MASK)) { AColor a = q->EvalColor(sc); w *= .2126f * a.r + .7152f * a.g + .0722f * a.b; } w = std::min(1.f, std::max(0.f, w)); if (w <= 0) continue;
      AColor a; if (Texmap* q = pb->GetTexmap(j + LXO_MAP)) a = q->EvalColor(sc); else { Color z = pb->GetColor(j + LXO_COLOR); a = AColor(z.r, z.g, z.b, 1.f); } if (al) w *= std::min(1.f, std::max(0.f, a.a)); int md = pb->GetInt(j + LXO_MODE); for (int q = 0; q < 3; q++) { c[q] += (mixOne(c[q], a[q], md) - c[q]) * w; if (md == 5) c[q] = std::max(0.f, c[q]); } }
    float mu = pb->GetFloat(LX_outMul), ad = pb->GetFloat(LX_outAdd); return AColor(c.r * mu + ad, c.g * mu + ad, c.b * mu + ad, 1.f); }
  AColor proc(ShadeContext& sc) {
    if (k == K_MIX) return layers(sc); calc(sc.CurTime()); Color c; float mu, ad; if (isNz()) { const bool sm = k == K_SMOKE; mu = pb->GetFloat(sm ? SF_outMul : NZ_outMul); ad = pb->GetFloat(sm ? SF_outAdd : NZ_outAdd); const int o1 = sm ? SF_map1On : NZ_map1On, m1 = sm ? SF_map1 : NZ_map1, c1 = sm ? SF_color1 : NZ_color1, o2 = sm ? SF_map2On : NZ_map2On, m2 = sm ? SF_map2 : NZ_map2, c2 = sm ? SF_color2 : NZ_color2; float f = nz.at(nz.coord == 0 ? sc.PObj() : nz.coord == 1 ? sc.PointTo(sc.P(), REF_WORLD) : sc.UVW(nz.ch)); auto one = [&](int on, int mp, int cl) { Texmap* m = pb->GetInt(on) ? pb->GetTexmap(mp) : nullptr; if (!m) return pb->GetColor(cl); AColor a = m->EvalColor(sc); return Color(a.r, a.g, a.b); }; c = f <= 0 ? one(o1, m1, c1) : f >= 1 ? one(o2, m2, c2) : one(o1, m1, c1) * (1 - f) + one(o2, m2, c2) * f; }
    else { mu = pb->GetFloat(GD_outMul); ad = pb->GetFloat(GD_outAdd); float u, v; if (!gd.uv(sc.UVW(gd.ch), u, v)) return AColor(0.f, 0.f, 0.f, 0.f); if (gd.shape == GS_MAP) { Texmap* m = pb->GetTexmap(GD_source); c = gd.ramp(gd.shift(m ? m->EvalMono(sc) : 0.f, u, v)); } else c = gd.at(u, v); }
    return AColor(c.r * mu + ad, c.g * mu + ad, c.b * mu + ad, 1.f); }
  int k; IParamBlock2* pb = nullptr; Interval iv = NEVER; TexHandle* th = nullptr; Interval thv = NEVER;
  SkyTex(int i, BOOL loading) : k(i) { if (!loading) cdT[k].MakeAutoParamBlocks(this); } ~SkyTex() { if (th) th->DeleteThis(); }
  void DeleteThis() override { delete this; } Class_ID ClassID() override { return kCid[k]; } SClass_ID SuperClassID() override { return TEXMAP_CLASS_ID; } void GetClassName(MSTR& s MX_LOC) MX_CONST override { s = kName[k]; }
  ParamDlg* CreateParamDlg(HWND hw, IMtlParams* imp) override { return cdT[k].CreateParamDlgs(hw, imp, this); }
  void Update(TimeValue t, Interval& v) override { if (!iv.InInterval(t)) { iv = FOREVER; for (int i = 0; i < NumSubTexmaps(); i++) if (Texmap* m = GetSubTexmap(i)) m->Update(t, iv); if (pb) pb->GetValidity(t, iv); stale(); calc(t); } v &= iv; }
  void Reset() override { cdT[k].Reset(this, TRUE); cdT[k].MakeAutoParamBlocks(this); } Interval Validity(TimeValue t) override { Interval v = FOREVER; if (pb) pb->GetValidity(t, v); return v; }
  int NumParamBlocks() override { return 1; } IParamBlock2* GetParamBlock(int i) override { return i == 0 ? pb : nullptr; } IParamBlock2* GetParamBlockByID(BlockID id) override { return pb && pb->ID() == id ? pb : nullptr; }
  int NumRefs() override { return 1; } RefTargetHandle GetReference(int i) override { return i == 0 ? pb : nullptr; } void SetReference(int i, RefTargetHandle r) override { if (i == 0) pb = (IParamBlock2*)r; }
  int NumSubs() override { return 1; } Animatable* SubAnim(int i) override { return i == 0 ? pb : nullptr; } MSTR SubAnimName(int MX_LOC) override { return _T("params"); }
  int texId(int n) const { for (int i = 0; pb && i < pb->NumParams(); i++) { ParamID id = pb->IndextoID(i); if (pb->GetParameterType(id) == TYPE_TEXMAP && !n--) return id; } return -1; }
  int NumSubTexmaps() override { static const int n[K_N] = {SA_NTEX, SD_NTEX, SK_NTEX, SV_NTEX, SX_NTEX, ST_NTEX, NZ_NTEX, GD_NTEX, SF_NTEX, LX_NTEX}; return n[k]; } Texmap* GetSubTexmap(int i) override { int id = texId(i); return id < 0 ? nullptr : pb->GetTexmap(id); } void SetSubTexmap(int i, Texmap* m) override { int id = texId(i); if (id >= 0) pb->SetValue(id, 0, m); } MSTR GetSubTexmapSlotName(int i MX_LOC) override { MSTR s; int id = texId(i); if (id >= 0) s = pb->GetLocalName(id); return s; }
  RefResult NotifyRefChanged(const Interval&, RefTargetHandle h, PartID&, RefMessage m, BOOL) override { if (m == REFMSG_CHANGE) { iv = thv = NEVER; stale(); if (h == pb && pb) kBlk[k]->InvalidateUI(pb->LastNotifyParamID()); } return REF_SUCCEED; }
  RefTargetHandle Clone(RemapDir& r) override { SkyTex* m = new SkyTex(k, TRUE); *((MtlBase*)m) = *((MtlBase*)this); m->ReplaceReference(0, r.CloneRef(pb)); BaseClone(this, m, r); return m; }
  IOResult Save(ISave* s) override { s->BeginChunk(0x100); IOResult r = MtlBase::Save(s); s->EndChunk(); return r; } IOResult Load(ILoad* l) override { IOResult r; while (IO_OK == (r = l->OpenChunk())) { if (l->CurChunkID() == 0x100) r = MtlBase::Load(l); l->CloseChunk(); if (r != IO_OK) return r; } return IO_OK; }
  // 화면에 대표로 보일 안쪽 맵과 색
  std::vector<int> slots() { std::vector<int> s; if (!pb) return s; int u = pb->GetInt(SX_useSlot); if (u > 0 && u <= SKY_SLOTS) { s.push_back(u - 1); return s; } for (int i = 0; i < SKY_SLOTS; i++) if (pb->GetInt(SX_on1 + i * 3)) s.push_back(i); return s; } // BlackBoxMultiTex가 쓸 슬롯: 하나를 골랐으면 체크와 상관없이 그것만, 아니면 체크한 것 모두
  Texmap* mainMap() { if (!pb || isProc()) return nullptr; if (k == K_AO) return pb->GetTexmap(SA_unoccMap); if (k == K_DIRT) return pb->GetTexmap(SD_unoccMap); if (k == K_CC) return pb->GetTexmap(SK_map); if (k == K_UVR) return pb->GetTexmap(SV_map); if (k == K_TILE) return pb->GetTexmap(ST_map); for (int i : slots()) if (Texmap* m = pb->GetTexmap(SX_map1 + i * 3)) return m; return nullptr; }
  Color mainCol() { if (!pb || isProc()) return Color(.5f, .5f, .5f); if (k == K_AO) return pb->GetColor(SA_unoccColor); if (k == K_DIRT) return pb->GetColor(SD_unoccColor); if (k == K_CC) return pb->GetColor(SK_color); if (k == K_UVR || k == K_TILE) return Color(.5f, .5f, .5f); for (int i : slots()) return pb->GetColor(SX_color1 + i * 3); return Color(.5f, .5f, .5f); }
  void fix(Color& c) { // SkyColorCorrect의 보정
    if (k != K_CC || !pb) return; Color o = c; int ch = pb->GetInt(SK_channel); if (ch > 0 && ch < 4) c = Color(o[ch - 1], o[ch - 1], o[ch - 1]); else if (ch == 5) { float l = .2126f * o.r + .7152f * o.g + .0722f * o.b; c = Color(l, l, l); }
    Color b = c; cc(c, pb->GetFloat(SK_hue) / 360, 1 + pb->GetFloat(SK_saturation), 1 + pb->GetFloat(SK_brightness), 1 + pb->GetFloat(SK_contrast), pb->GetFloat(SK_gamma)); c *= pb->GetColor(SK_tint); if (pb->GetInt(SK_invert)) c = Color(1, 1, 1) - c; c = b + (c - b) * pb->GetFloat(SK_amount); }
  AColor multi(ShadeContext& sc) {
    std::vector<int> s = slots(); if (s.empty()) return AColor(.5f, .5f, .5f, 1.f); int by = pb->GetInt(SX_varyBy); uint32_t h = hs(pb->GetInt(SX_seed) + 77); bool ed = sc.InMtlEditor() != FALSE; // 편집기 견본에서는 4x4 칸으로 나눠 여러 색을 한눈에 보인다
    if (by == 3 || ed) { Point3 uv = sc.UVW(1); float a = uv.x * (by == 3 ? pb->GetFloat(SX_tilesU) : 4), b = uv.y * (by == 3 ? pb->GetFloat(SX_tilesV) : 4); if (by == 3) a += floorf(b) * pb->GetFloat(SX_rowShift); h = hs(h ^ hs((uint32_t)(int)floorf(a) * 73856093u ^ (uint32_t)(int)floorf(b) * 19349663u)); }
    else if (by == 2) h = hs(h + sc.mtlNum); else if (INode* n = sc.Node()) h = hs(h + n->GetHandle());
    int i = s[pb->GetInt(SX_order) && by == 2 ? sc.mtlNum % s.size() : hs(h) % s.size()]; Texmap* q = pb->GetTexmap(SX_map1 + i * 3); Color c = pb->GetColor(SX_color1 + i * 3); if (q) { AColor e = q->EvalColor(sc); c = Color(e.r, e.g, e.b); }
    cc(c, (rn(h, 1) * 2 - 1) * pb->GetFloat(SX_hue) / 360, 1 + (rn(h, 2) * 2 - 1) * pb->GetFloat(SX_saturation), 1 + (rn(h, 3) * 2 - 1) * pb->GetFloat(SX_brightness), 1, exp2f((rn(h, 4) * 2 - 1) * pb->GetFloat(SX_gamma))); return AColor(c.r, c.g, c.b, 1.f); }
  AColor EvalColor(ShadeContext& sc) override {
    if (!pb) return AColor(.5f, .5f, .5f, 1.f); if (gbufID) sc.SetGBufferID(gbufID); if (k == K_MULTI) return multi(sc); if (isProc()) return proc(sc); Texmap* m = mainMap(); Color d = mainCol(); AColor r = m ? m->EvalColor(sc) : AColor(d.r, d.g, d.b, 1.f);
    if (k == K_CC) { Color c(r.r, r.g, r.b); if (pb->GetInt(SK_channel) == 4) c = Color(r.a, r.a, r.a); fix(c); r.r = c.r; r.g = c.g; r.b = c.b; } return r; }
  float EvalMono(ShadeContext& sc) override { return Intens(EvalColor(sc)); } Point3 EvalNormalPerturb(ShadeContext& sc) override { Texmap* m = mainMap(); if (k == K_MIX && pb) { m = pb->GetTexmap(LX_baseMap); for (int i = 0; !m && i < MIX_LAYERS; i++) if (pb->GetInt(lxOf(i))) m = pb->GetTexmap(lxOf(i) + LXO_MAP); } return m ? m->EvalNormalPerturb(sc) : Point3(0, 0, 0); }
  ULONG LocalRequirements(int) override { return k == K_MULTI || k == K_GRAD || (isNz() && pb && pb->GetInt(k == K_SMOKE ? SF_coord : NZ_coord) == 2) ? MTLREQ_UV : 0; } void LocalMappingsRequired(int, BitArray& a, BitArray&) override { if (k == K_MULTI) a.Set(1); int c = !pb ? 0 : k == K_GRAD ? pb->GetInt(GD_mapChannel) : k == K_NOISE && pb->GetInt(NZ_coord) == 2 ? pb->GetInt(NZ_mapChannel) : k == K_SMOKE && pb->GetInt(SF_coord) == 2 ? pb->GetInt(SF_mapChannel) : 0; if (c > 0 && c < a.GetSize()) a.Set(c); }
  // ---- 뷰포트: 안쪽 맵의 좌표를 그대로 쓰고, 색 보정은 그림에 적용해 보인다
  BOOL SupportTexDisplay() override { return TRUE; } void ActivateTexDisplay(BOOL on) override { if (!on) { if (th) { th->DeleteThis(); th = nullptr; } thv = NEVER; } }
  static BYTE b8(float v) { return (BYTE)(powf(std::min(1.f, std::max(0.f, v)), 1 / 2.2f) * 255 + .5f); }
  BITMAPINFO* dib(TimeValue t, TexHandleMaker& mk, Interval& v) {
    Texmap* m = mainMap(); BITMAPINFO* b = m ? m->GetVPDisplayDIB(t, mk, v, FALSE) : nullptr;
    if (b && k == K_CC && b->bmiHeader.biBitCount == 32) { BYTE* p = (BYTE*)b + sizeof(BITMAPINFOHEADER); int n = b->bmiHeader.biWidth * abs(b->bmiHeader.biHeight); BYTE l[3] = {}, o[3] = {}; bool f = true;
      for (int i = 0; i < n; i++, p += 4) { if (f || memcmp(p, l, 3)) { f = false; memcpy(l, p, 3); Color c(powf(p[2] / 255.f, 2.2f), powf(p[1] / 255.f, 2.2f), powf(p[0] / 255.f, 2.2f)); fix(c); for (int q = 0; q < 3; q++) o[q] = b8(c[2 - q]); } memcpy(p, o, 3); } }
    if (b) return b; const bool pr = pb && isProc(); int s = pr ? 128 : k == K_MULTI ? 64 : 4, n = s * s; b = (BITMAPINFO*)calloc(1, sizeof(BITMAPINFOHEADER) + n * 4); BITMAPINFOHEADER& H = b->bmiHeader; H.biSize = sizeof H; H.biWidth = H.biHeight = s; H.biPlanes = 1; H.biBitCount = 32; H.biCompression = BI_RGB; H.biSizeImage = n * 4; DWORD* p = (DWORD*)((BYTE*)b + sizeof H);
    if (pr) { // 뷰포트 그림: 그라디언트는 한 장, 노이즈는 무늬 여덟 칸
      calc(t); BakeSC sc; sc.t = t; float w = isNz() && nz.coord != 2 ? nz.span() * 8 : 1; int wr = gd.wrap; Matrix3 M = gd.M; gd.wrap = U_WRAP | V_WRAP; gd.M = Matrix3(1); for (int y = 0; y < s; y++) for (int x = 0; x < s; x++) { sc.uvw = Point3((x + .5f) / s, (y + .5f) / s, 0.f); sc.p = Point3(sc.uvw.x * w, sc.uvw.y * w, 0.f); AColor c = proc(sc); p[y * s + x] = 0xff000000u | b8(c.r) << 16 | b8(c.g) << 8 | b8(c.b); } gd.wrap = wr; gd.M = M; return b; }
    std::vector<int> on; if (k == K_MULTI && pb) on = slots();
    for (int y = 0; y < s; y++) for (int x = 0; x < s; x++) { Color c = on.empty() ? mainCol() : pb->GetColor(SX_color1 + 3 * on[hs((x / 16) * 31 + (y / 16) * 57 + 5) % on.size()]); fix(c); p[y * s + x] = 0xff000000u | b8(c.r) << 16 | b8(c.g) << 8 | b8(c.b); } return b; }
  BITMAPINFO* GetVPDisplayDIB(TimeValue t, TexHandleMaker& mk, Interval& v, BOOL, int, int) override { v.SetInfinite(); return dib(t, mk, v); }
  DWORD_PTR GetActiveTexHandle(TimeValue t, TexHandleMaker& mk) override { if (th && thv.InInterval(t)) return th->GetHandle(); if (th) { th->DeleteThis(); th = nullptr; } thv.SetInfinite(); BITMAPINFO* b = dib(t, mk, thv); if (!b) return 0; th = mk.MakeHandle(b); return th ? th->GetHandle() : 0; }
  void GetUVTransform(Matrix3& m) override { Texmap* q = mainMap(); if (q) q->GetUVTransform(m); else if (k == K_GRAD) { calc(GetCOREInterface()->GetTime()); m = gd.M; } else m.IdentityMatrix(); } int GetTextureTiling() override { Texmap* q = mainMap(); if (k == K_GRAD && pb) { calc(GetCOREInterface()->GetTime()); return gd.wrap; } return q ? q->GetTextureTiling() : U_WRAP | V_WRAP; } int GetUVWSource() override { Texmap* q = mainMap(); return q ? q->GetUVWSource() : UVWSRC_EXPLICIT; } int GetMapChannel() override { Texmap* q = mainMap(); if (pb && k == K_GRAD) return pb->GetInt(GD_mapChannel); if (pb && isNz()) return pb->GetInt(k == K_SMOKE ? SF_mapChannel : NZ_mapChannel); return q ? q->GetMapChannel() : 1; }
};
void* SkyTexCD::Create(BOOL l) { return new SkyTex(k, l); }

// ---------------------------------------------------------------- 빠른 맵과 반복 수
static void allMaps(Texmap* m, std::set<Texmap*>& s, int d = 0) { if (!m || d > 16 || !s.insert(m).second) return; for (int i = 0; i < m->NumSubTexmaps(); i++) allMaps(m->GetSubTexmap(i), s, d + 1); }
void setTiling(Mtl* m) { setTilingWith(m, -1, 0); }
static UVGen* uvOf(Texmap* t) { UVGen* g = t->GetTheUVGen(); for (int i = 0; !g && i < t->NumRefs(); i++) if (RefTargetHandle r = t->GetReference(i)) if (r->SuperClassID() == UVGEN_CLASS_ID) g = (UVGen*)r; return g; }
void mapsTiling(Mtl* m, float v[3], bool ok[3]) { // 재질 안의 그림들이 모두 같은 값을 쓰는 것만 ok. 실제 크기로 입힌 맵은 반복 수가 크기라서 각도만 본다
  int n[3] = {0, 0, 0}; for (int i = 0; i < 3; i++) { ok[i] = true; v[i] = i < 2 ? 1.f : 0.f; } if (!m) { ok[0] = ok[1] = ok[2] = false; return; } std::set<Texmap*> s; for (int i = 0; i < m->NumSubTexmaps(); i++) allMaps(m->GetSubTexmap(i), s); TimeValue t = GetCOREInterface()->GetTime();
  auto put = [&](int i, float x, float tol) { if (!n[i]++) v[i] = x; else if (fabsf(v[i] - x) > tol) ok[i] = false; };
  for (Texmap* q : s) { if (q->ClassID() == SKYBMP_CID) { IParamBlock2* b = q->GetParamBlock(0); if (!b || b->GetInt(SB_mapping)) continue; put(0, b->GetFloat(SB_tileU), 1e-4f); put(1, b->GetFloat(SB_tileV), 1e-4f); put(2, b->GetFloat(SB_rotW), .01f); continue; }
    if (q->ClassID() == SKYGRAD_CID) { IParamBlock2* b = q->GetParamBlock(0); if (!b) continue; put(0, b->GetFloat(GD_tileU), 1e-4f); put(1, b->GetFloat(GD_tileV), 1e-4f); put(2, b->GetFloat(GD_rotW), .01f); continue; }
    UVGen* g = uvOf(q); if (!g || !g->IsStdUVGen()) continue; StdUVGen* u = (StdUVGen*)g; Interval iv = FOREVER; u->Update(t, iv); if (fabsf(u->GetUAng(t)) > 1e-5f || fabsf(u->GetVAng(t)) > 1e-5f) { ok[0] = ok[1] = ok[2] = false; continue; } if (!u->GetUseRealWorldScale()) { put(0, u->GetUScl(t), 1e-4f); put(1, u->GetVScl(t), 1e-4f); } else ok[0] = ok[1] = false; put(2, u->GetWAng(t) * 180 / PI, .01f); }
  for (int i = 0; i < 3; i++) if (!n[i]) ok[i] = false; }
void setTilingWith(Mtl* m, int id, float val) { // 재질에 든 모든 그림에 같은 반복 수와 각도를 넣는다(뷰포트에도 바로 보인다). id가 있으면 바뀐 그 값만 넣어 맵마다 다른 나머지 값은 지킨다
  if (!m || m->ClassID() != SKYMTL_CID) return; IParamBlock2* pb = m->GetParamBlock(0); auto hit = [id](int i) { return id < 0 || id == i; }; auto g3 = [&](int i) { return i == id ? val : pb->GetFloat(i); }; float u = g3(SM_tileU), v = g3(SM_tileV), a = g3(SM_tileAngle) * PI / 180; std::set<Texmap*> s; for (int i = 0; i < m->NumSubTexmaps(); i++) allMaps(m->GetSubTexmap(i), s);
  for (Texmap* t : s) { if (t->ClassID() == SKYBMP_CID) { if (IParamBlock2* q = t->GetParamBlock(0)) { if (hit(SM_tileU)) q->SetValue(SB_tileU, 0, u); if (hit(SM_tileV)) q->SetValue(SB_tileV, 0, v); if (hit(SM_tileAngle)) q->SetValue(SB_rotW, 0, a * 180 / PI); } continue; } /* BlackBoxBitmap은 자기 값에 넣는다 */ if (t->ClassID() == SKYGRAD_CID) { if (IParamBlock2* q = t->GetParamBlock(0)) { if (hit(SM_tileU)) q->SetValue(GD_tileU, 0, u); if (hit(SM_tileV)) q->SetValue(GD_tileV, 0, v); if (hit(SM_tileAngle)) q->SetValue(GD_rotW, 0, a * 180 / PI); } continue; } UVGen* g = t->GetTheUVGen(); for (int i = 0; !g && i < t->NumRefs(); i++) if (RefTargetHandle r = t->GetReference(i)) if (r->SuperClassID() == UVGEN_CLASS_ID) g = (UVGen*)r; /* VRayBitmap은 좌표를 참조로만 갖는다 */ if (g && g->IsStdUVGen()) { StdUVGen* q = (StdUVGen*)g; if (hit(SM_tileU)) q->SetUScl(u, 0); if (hit(SM_tileV)) q->SetVScl(v, 0); if (hit(SM_tileAngle)) q->SetWAng(a, 0); t->NotifyDependents(FOREVER, PART_ALL, REFMSG_CHANGE); } } }
bool quickMap(Mtl* m, int kind) { // 색 맵 위에 씌운다. 이미 있으면 그것만 벗긴다
  if (!m || m->ClassID() != SKYMTL_CID) return false; IParamBlock2* pb = m->GetParamBlock(0); Texmap* old = pb->GetTexmap(SM_baseMap); Color c = pb->GetColor(SM_baseColor); static const int kk[4] = {K_AO, K_DIRT, K_DIRT, K_CC}; int k = kk[kind & 3];
  IParamBlock2* par = nullptr; ParamID pid = 0; Texmap* t = old;
  for (int i = 0; i < 8 && t; i++) { int tk = -1; for (int j = 0; j < 3; j++) if (t->ClassID() == kCid[j]) tk = j; if (tk < 0) break; IParamBlock2* tb = t->GetParamBlock(0); ParamID in = tk == K_AO ? SA_unoccMap : tk == K_DIRT ? SD_unoccMap : SK_map; Texmap* sub = tb->GetTexmap(in);
    if (tk == k && (k != K_DIRT || (tb->GetInt(SD_where) == 1) == (kind == 2))) { if (par) par->SetValue(pid, 0, sub); else pb->SetValue(SM_baseMap, 0, sub); return true; } par = tb; pid = in; t = sub; }
  Texmap* n = (Texmap*)GetCOREInterface()->CreateInstance(TEXMAP_CLASS_ID, kCid[k]); if (!n) return false; IParamBlock2* q = n->GetParamBlock(0); float mm = mmPerUnit();
  if (k == K_AO) { q->SetValue(SA_unoccMap, 0, old); q->SetValue(SA_unoccColor, 0, c); q->SetValue(SA_occColor, 0, c * .15f); q->SetValue(SA_distance, 0, 100 / mm); } else if (k == K_CC) { q->SetValue(SK_map, 0, old); q->SetValue(SK_color, 0, c); }
  else { q->SetValue(SD_unoccMap, 0, old); q->SetValue(SD_unoccColor, 0, c); if (kind == 2) { q->SetValue(SD_where, 0, 1); q->SetValue(SD_occColor, 0, Color(.6f, .58f, .54f)); q->SetValue(SD_distance, 0, 5 / mm); q->SetValue(SD_amount, 0, 2.f); q->SetValue(SD_breakupSize, 0, 15 / mm); } else { q->SetValue(SD_distance, 0, 150 / mm); q->SetValue(SD_breakupSize, 0, 60 / mm); } }
  pb->SetValue(SM_baseMap, 0, n); return true; }
