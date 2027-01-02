// BlackBoxBitmap: 그림 한 장을 반복·회전하고, 물체·덩어리·폴리곤마다 무작위로 놓고 색을 바꾸고, 색 보정·레벨·곡선까지 하는 맵
// 꽂힌 자리(색, 값, 법선)를 스스로 알아내 감마와 흑백을 정한다
#include "bmpmap.h"
#include <wincodec.h>
#include <map>
#include <shlwapi.h>
static const MCHAR* kBmpName = _M("BlackBoxBitmap");
class BmpCD : public ClassDesc2 { public: SkyEntry en; SkyCompat co; BmpCD() { en.d = this; en.cat = _M("Maps\\BLACK BOX RENDER"); co.Init(*this); } FPInterface* GetInterface(Interface_ID i) override { return i == IMATERIAL_BROWSER_ENTRY_INFO_INTERFACE ? &en : ClassDesc2::GetInterface(i); }
  int IsPublic() override { return TRUE; } void* Create(BOOL loading) override; const TCHAR* ClassName() override { return kBmpName; } const TCHAR* NonLocalizedClassName() MX_OV { return kBmpName; } SClass_ID SuperClassID() override { return TEXMAP_CLASS_ID; } Class_ID ClassID() override { return SKYBMP_CID; }
  const TCHAR* Category() override { return TEXMAP_CAT_2D; } const TCHAR* InternalName() override { return kBmpName; } HINSTANCE HInstance() override { return hInstance; } };
static BmpCD bmpCD; ClassDesc2* descSkyBmp() { return &bmpCD; }
class BmpProc : public LangProc { public: INT_PTR Dlg(TimeValue t, IParamMap2* map, HWND h, UINT msg, WPARAM w, LPARAM l) override; void DeleteThis() override {} };
static BmpProc bmpProc;
SB_BLOCK(&bmpCD, 0);
static ParamDlg* g_outDlg = nullptr; // Output 롤아웃(같은 종류의 맵이 함께 쓴다)

// OCIO에서는 감마 대신 색공간 이름으로 정한다(pbr.cpp와 같다)
static void dataSpace(BitmapInfo& bi) {
#if MAX_PRODUCT_YEAR_NUMBER >= 2024
  namespace CM = MaxSDK::ColorManagement; auto* cm = CM::IColorPipelineMgr::GetInstance(); auto* st = cm ? cm->Settings() : nullptr; if (!st || !st->IsOCIOBased()) return; MSTR n = st->GetDataColorSpaceName(); if (n.length()) bi.SetRequestedColorSpace(n, CM::ColSpaceSource::User);
#else
  (void)bi;
#endif
}
// 한 채널(흑백) 그림인지. V-Ray의 자동 색 공간은 이런 그림을 선형으로 읽는다
bool grayFile(const wstr& f) {
  if (f.empty()) return false; static std::map<wstr, bool> seen; auto it = seen.find(f); if (it != seen.end()) return it->second; bool r = false; const wchar_t* e = PathFindExtensionW(f.c_str());
  if (!_wcsicmp(e, L".tga")) { FILE* q = _wfopen(f.c_str(), L"rb"); if (q) { BYTE h[3] = {}; if (fread(h, 1, 3, q) == 3) r = h[2] == 3 || h[2] == 11; fclose(q); } return seen[f] = r; }
  IWICImagingFactory* fa = nullptr; if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&fa)))) return false; IWICBitmapDecoder* d = nullptr; IWICBitmapFrameDecode* fr = nullptr; WICPixelFormatGUID g;
  if (SUCCEEDED(fa->CreateDecoderFromFilename(f.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &d)) && SUCCEEDED(d->GetFrame(0, &fr)) && SUCCEEDED(fr->GetPixelFormat(&g))) {
    r = g == GUID_WICPixelFormat8bppGray || g == GUID_WICPixelFormat16bppGray || g == GUID_WICPixelFormat4bppGray || g == GUID_WICPixelFormat2bppGray || g == GUID_WICPixelFormatBlackWhite;
    if (g == GUID_WICPixelFormat8bppIndexed) { IWICPalette* pa = nullptr; BOOL y = FALSE; if (SUCCEEDED(fa->CreatePalette(&pa))) { if (SUCCEEDED(fr->CopyPalette(pa))) pa->IsGrayscale(&y); pa->Release(); } r = y != FALSE; } }
  if (fr) fr->Release(); if (d) d->Release(); fa->Release(); return seen[f] = r; }
// 자리 이름으로 종류를 어림한다(다른 재질과 맵)
// 그림에 투명한 곳이 실제로 있는지(알파 채널만 있고 전부 불투명한 그림은 아니다). Opacity 칸에서 RGB 대신 알파를 쓸지 정할 때 본다
bool alphaFile(const wstr& f) {
  if (f.empty()) return false; static std::map<wstr, bool> seen; auto it = seen.find(f); if (it != seen.end()) return it->second; bool r = false; const wchar_t* e = PathFindExtensionW(f.c_str());
  if (!_wcsicmp(e, L".tga")) { FILE* q = _wfopen(f.c_str(), L"rb"); if (q) { BYTE h[18] = {}; if (fread(h, 1, 18, q) == 18) r = h[16] == 32 && (h[17] & 15) != 0; fclose(q); } return seen[f] = r; }
  IWICImagingFactory* fa = nullptr; if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&fa)))) return false; IWICBitmapDecoder* d = nullptr; IWICBitmapFrameDecode* fr = nullptr; IWICFormatConverter* cv = nullptr; WICPixelFormatGUID g; UINT w = 0, h = 0;
  if (SUCCEEDED(fa->CreateDecoderFromFilename(f.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &d)) && SUCCEEDED(d->GetFrame(0, &fr)) && SUCCEEDED(fr->GetPixelFormat(&g)) && SUCCEEDED(fr->GetSize(&w, &h)) && w && h) {
    bool none = g == GUID_WICPixelFormat24bppBGR || g == GUID_WICPixelFormat24bppRGB || g == GUID_WICPixelFormat48bppRGB || g == GUID_WICPixelFormat8bppGray || g == GUID_WICPixelFormat16bppGray || g == GUID_WICPixelFormat32bppBGR || g == GUID_WICPixelFormat32bppCMYK || g == GUID_WICPixelFormatBlackWhite;
    if (!none && SUCCEEDED(fa->CreateFormatConverter(&cv)) && SUCCEEDED(cv->Initialize(fr, GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom))) {
      const UINT rows = std::max<UINT>(1, std::min<UINT>(h, (4u << 20) / w)); std::vector<BYTE> b((size_t)w * rows * 4); size_t cut = 0; const size_t need = std::max<size_t>(16, (size_t)w * h / 10000);   /* 몇 점만 투명한 그림은 알파 그림으로 보지 않는다 */
      for (UINT y = 0; y < h && cut < need; y += rows) { WICRect rc{0, (INT)y, (INT)w, (INT)std::min(rows, h - y)}; if (FAILED(cv->CopyPixels(&rc, w * 4, (UINT)b.size(), b.data()))) break; const size_t n = (size_t)w * rc.Height; for (size_t i = 0; i < n; i++) cut += b[i * 4 + 3] < 250; }
      r = cut >= need; } }
  if (cv) cv->Release(); if (fr) fr->Release(); if (d) d->Release(); fa->Release(); return seen[f] = r; }
static int slotOfName(const MCHAR* n) { wstr s = n ? n : L""; for (auto& c : s) c = towlower(c); if (s.find(L"normal") != wstr::npos) return BS_NORMAL;
  for (auto k : {L"bump", L"rough", L"gloss", L"metal", L"displac", L"height", L"opac", L"cutout", L"mask", L"weight", L"aniso", L"ior", L"amount", L"level", L"cavity", L"occlu"}) if (s.find(k) != wstr::npos) return BS_DATA; return BS_COLOR; }
static int skySlot(ParamID id) { switch (id) { case SM_normalMap: return BS_NORMAL; case SM_baseMap: case SM_specMap: case SM_transColorMap: case SM_translColorMap: case SM_emissionMap: return BS_COLOR; default: return BS_DATA; } }
static int pick(int a, int b) { auto r = [](int s) { return s == BS_COLOR ? 3 : s == BS_NORMAL ? 2 : s == BS_DATA ? 1 : 0; }; return r(b) > r(a) ? b : a; } // 여러 곳에 쓰이면 색 > 법선 > 값
static int slotOf(ReferenceTarget* who, int d);
static int viaParent(MtlBase* own, ReferenceTarget* who, int d) {
  int i = -1; for (int k = 0; k < own->NumSubTexmaps(); k++) if (own->GetSubTexmap(k) == who) { i = k; break; } if (i < 0) return BS_NONE; MSTR nm = own->GetSubTexmapSlotName(i MX_EN);
  if (own->SuperClassID() == MATERIAL_CLASS_ID) return slotOfName(nm.data());
  if (own->ClassID() == Class_ID(0x243e22c6, 0x63f6a014)) return slotOfName(nm.data()) == BS_NORMAL ? BS_NORMAL : BS_DATA; // Normal Bump
  int k = slotOfName(nm.data()); if (k == BS_DATA) return BS_DATA; return slotOf(own, d + 1); }
static int slotOf(ReferenceTarget* who, int d) {
  if (!who || d > 6) return BS_NONE; int best = BS_NONE; DependentIterator di(who); ReferenceMaker* rm;
  while ((rm = di.Next()) != nullptr) { int s = BS_NONE; SClass_ID sc = rm->SuperClassID();
    if (sc == PARAMETER_BLOCK2_CLASS_ID) { IParamBlock2* p = (IParamBlock2*)rm; ReferenceMaker* own = p->GetOwner(); if (!own) continue;
      if (own->ClassID() == SKYMTL_CID) { for (int i = 0; i < p->NumParams(); i++) { ParamID id = p->IndextoID(i); if (p->GetParameterType(id) == TYPE_TEXMAP && p->GetTexmap(id) == who) s = pick(s, skySlot(id)); } }
      else if (own->SuperClassID() == MATERIAL_CLASS_ID || own->SuperClassID() == TEXMAP_CLASS_ID) s = viaParent((MtlBase*)own, who, d); else if (own->SuperClassID() == LIGHT_CLASS_ID) s = BS_COLOR; /* 조명의 Texture와 HDRI 칸 */ }
    else if (sc == MATERIAL_CLASS_ID || sc == TEXMAP_CLASS_ID) s = viaParent((MtlBase*)rm, who, d);
    best = pick(best, s); }
  return best; }

static int g_hold = 0;   /* 장면 파일을 불러오는 동안: 1이면 값만 받아 두고, 2면 그림은 읽지 않고 나머지만 맞춘다 */
void bmpHold(int k) { g_hold = k; }
class SkyBmp : public Texmap { public:
  IParamBlock2* pb = nullptr; BitmapTex* bm = nullptr; TextureOutput* out = nullptr; Interval iv = NEVER; TexHandle* th = nullptr; Interval thv = NEVER; int slot = BS_NONE; wstr hasFile; int hasLin = -1; float crop[5] = {-1, -1, -1, -1, -1}; bool busy = false; BmpFix fx;
  SkyBmp(BOOL loading) { if (!loading) { bmpCD.MakeAutoParamBlocks(this); ReplaceReference(BR_BMP, NewDefaultBitmapTex()); ReplaceReference(BR_OUT, GetNewDefaultTextureOutput()); } }
  ~SkyBmp() { if (th) th->DeleteThis(); }
  void DeleteThis() override { delete this; } Class_ID ClassID() override { return SKYBMP_CID; } SClass_ID SuperClassID() override { return TEXMAP_CLASS_ID; } void GetClassName(MSTR& s MX_LOC) MX_CONST override { s = kBmpName; }
  ParamDlg* CreateParamDlg(HWND hw, IMtlParams* imp) override { IAutoMParamDlg* d = bmpCD.CreateParamDlgs(hw, imp, this); if (d && out) { g_outDlg = out->CreateParamDlg(hw, imp); if (g_outDlg) d->AddDlg(g_outDlg); } return d; }
  BOOL SetDlgThing(ParamDlg* d) override { if (d && d == g_outDlg && out) { d->SetThing(out); return TRUE; } return FALSE; }
  void Reset() override { bmpCD.Reset(this, TRUE); bmpCD.MakeAutoParamBlocks(this); if (out) out->Reset(); }
  Interval Validity(TimeValue t) override { Interval v = FOREVER; Update(t, v); return v; }
  void Update(TimeValue t, Interval& v) override { if (!iv.InInterval(t)) { iv = FOREVER; sync(t); if (bm) bm->Update(t, iv); if (out) out->Update(t, iv); if (pb) pb->GetValidity(t, iv); } v &= iv; }
  int NumParamBlocks() override { return 1; } IParamBlock2* GetParamBlock(int i) override { return i == 0 ? pb : nullptr; } IParamBlock2* GetParamBlockByID(BlockID id) override { return pb && pb->ID() == id ? pb : nullptr; }
  int NumRefs() override { return BR_N; } RefTargetHandle GetReference(int i) override { return i == BR_PB ? (RefTargetHandle)pb : i == BR_BMP ? (RefTargetHandle)bm : i == BR_OUT ? (RefTargetHandle)out : nullptr; }
  void SetReference(int i, RefTargetHandle r) override { if (i == BR_PB) pb = (IParamBlock2*)r; else if (i == BR_BMP) bm = (BitmapTex*)r; else if (i == BR_OUT) out = (TextureOutput*)r; }
  int NumSubs() override { return 2; } Animatable* SubAnim(int i) override { return i == 0 ? (Animatable*)pb : i == 1 ? (Animatable*)out : nullptr; } MSTR SubAnimName(int i MX_LOC) override { return i == 0 ? _T("params") : _T("Output"); }
  int SubNumToRefNum(int i) override { return i == 0 ? BR_PB : i == 1 ? BR_OUT : -1; }
  RefResult NotifyRefChanged(const Interval&, RefTargetHandle h, PartID&, RefMessage m, BOOL) override {
    if (m == REFMSG_TARGET_DELETED) { if (h == pb) pb = nullptr; if (h == bm) bm = nullptr; if (h == out) out = nullptr; }
    if (m == REFMSG_CHANGE) { iv = thv = NEVER; if (h == pb && pb && !busy) { sync(GetCOREInterface()->GetTime()); blkSB.InvalidateUI(pb->LastNotifyParamID()); info(); } } return REF_SUCCEED; }
  RefTargetHandle Clone(RemapDir& r) override { SkyBmp* m = new SkyBmp(TRUE); *((MtlBase*)m) = *((MtlBase*)this); m->ReplaceReference(BR_PB, r.CloneRef(pb)); m->ReplaceReference(BR_BMP, r.CloneRef(bm)); m->ReplaceReference(BR_OUT, r.CloneRef(out)); BaseClone(this, m, r); return m; }
  IOResult Save(ISave* s) override { s->BeginChunk(0x100); IOResult r = MtlBase::Save(s); s->EndChunk(); return r; } IOResult Load(ILoad* l) override { IOResult r; while (IO_OK == (r = l->OpenChunk())) { if (l->CurChunkID() == 0x100) r = MtlBase::Load(l); l->CloseChunk(); if (r != IO_OK) return r; } return IO_OK; }

  bool lin() const { int g = pb ? pb->GetInt(SB_gamma) : 0; return g == 2 || slot == BS_NORMAL || (g == 0 && slot == BS_DATA); }
  bool gray() const { int g = pb ? pb->GetInt(SB_mono) : 0; return g == 2 || (g == 0 && slot == BS_DATA); }
  // 자리, 파일과 감마, 좌표를 값에 맞춘다. 바뀐 것만 고쳐서 알림이 되풀이되지 않게 한다
  void sync(TimeValue t) {
    if (!pb || busy || g_hold == 1) return; busy = true; if (!bm) ReplaceReference(BR_BMP, NewDefaultBitmapTex()); if (!out) ReplaceReference(BR_OUT, GetNewDefaultTextureOutput());
    int s = slotOf(this, 0); if (s != slot) { slot = s; thv = NEVER; }
    wstr f = bmpFile(pb, t); bool L = lin(); if (bm && (f != hasFile || (int)L != hasLin)) { hasFile = f; hasLin = L; wstr full = findFile(f); if (full.empty()) full = f;
      BitmapInfo bi(full.c_str()); if (L) { bi.SetCustomFlag(BMM_CUSTOM_GAMMA); bi.SetCustomGamma(1.f); dataSpace(bi); } { DisableRefMsgs(); if (full.empty()) bm->SetMapName(L""); else bm->SetBitmapInfo(bi); EnableRefMsgs(); }   /* 알림을 켜 두면 경로와 감마를 넣을 때마다 그림을 통째로 읽는다. 끄고 넣은 뒤 한 번만 읽는다 */
      if (!g_hold) { bm->ReloadBitmapAndUpdate(); bm->NotifyDependents(FOREVER, PART_ALL, REFMSG_CHANGE); }   /* 장면 파일을 불러올 때는 처음 쓰일 때 읽는다 */
      wstr n = PathFindFileNameW(full.c_str()); if (!n.empty() && (!GetName().length() || wcsncmp(GetName().data(), L"Map #", 5) == 0)) SetName(n.substr(0, n.rfind(L'.')).c_str()); }
    if (StdUVGen* g = bm ? bm->GetUVGen() : nullptr) { auto F = [&](int i) { return pb->GetFloat(i, t); }; auto nb = [](float a, float b) { return fabsf(a - b) > 1e-6f; };
      if (nb(g->GetUScl(t), F(SB_tileU))) g->SetUScl(F(SB_tileU), t); if (nb(g->GetVScl(t), F(SB_tileV))) g->SetVScl(F(SB_tileV), t); if (nb(g->GetUOffs(t), F(SB_offsetU))) g->SetUOffs(F(SB_offsetU), t); if (nb(g->GetVOffs(t), F(SB_offsetV))) g->SetVOffs(F(SB_offsetV), t);
      float w = F(SB_rotW) * PI / 180; if (nb(g->GetWAng(t), w)) g->SetWAng(w, t); int ch = pb->GetInt(SB_mapChannel, t); if (g->GetMapChannel() != ch) g->SetMapChannel(ch);
      int tl = (pb->GetInt(SB_mirrorU, t) ? U_MIRROR : pb->GetInt(SB_repeatU, t) ? U_WRAP : 0) | (pb->GetInt(SB_mirrorV, t) ? V_MIRROR : pb->GetInt(SB_repeatV, t) ? V_WRAP : 0); if (g->GetTextureTiling() != tl) g->SetTextureTiling(tl);
      int mp = pb->GetInt(SB_mapping, t) ? UVMAP_SPHERE_ENV : UVMAP_EXPLICIT; if (g->GetCoordMapping(0) != mp) g->SetCoordMapping(mp); }
    if (bm) { float c[5] = {pb->GetFloat(SB_cropU, t), pb->GetFloat(SB_cropV, t), pb->GetFloat(SB_cropW, t), pb->GetFloat(SB_cropH, t), 0}; c[4] = c[0] != 0 || c[1] != 0 || c[2] != 1 || c[3] != 1; if (memcmp(c, crop, sizeof c)) { memcpy(crop, c, sizeof c); Props p(bm, t); static const wchar_t* k[5] = {L"clipu", L"clipv", L"clipw", L"cliph", L"apply"}; for (int i = 0; i < 5; i++) if (auto e = p.find(k[i])) { int ty = (int)base_type((ParamType2)e->type); if (ty == TYPE_INT || ty == TYPE_BOOL) e->pb->SetValue(e->id, 0, (int)c[i]); else e->pb->SetValue(e->id, 0, c[i]); } } }
    fx.read(pb, t, L, gray(), out); busy = false; }
  // 패널의 안내 줄: 어느 자리로 알아보았고 어떻게 읽는지
  void info() { IParamMap2* m = pb ? pb->GetMap(0) : nullptr; HWND h = m ? m->GetHWnd() : nullptr; if (!h) return; fileBtn(h, IDC_SB_FILE, bmpFile(pb, GetCOREInterface()->GetTime()));   /* Image 단추에 파일 이름을 적는다. 전에는 파일을 골라도 None으로 남았다 */
    const wchar_t* s = slot == BS_COLOR ? L"Slot: Color - read as sRGB color" : slot == BS_NORMAL ? L"Slot: Normal - read linear" : slot == BS_DATA ? L"Slot: Value (bump, roughness...) - linear, gray" : L"Slot: not connected yet";
    if (pb->GetInt(SB_gamma) || pb->GetInt(SB_mono)) s = lin() ? (gray() ? L"Read linear, gray" : L"Read linear") : (gray() ? L"Read as sRGB, gray" : L"Read as sRGB color"); SetDlgItemTextW(h, IDC_SB_SLOT, s); }
  AColor EvalColor(ShadeContext& sc) override {
    if (!pb || !bm) return AColor(.5f, .5f, .5f, 1.f); if (gbufID) sc.SetGBufferID(gbufID); AColor c = bm->EvalColor(sc); if (slot == BS_NORMAL) return c; float v[3] = {c.r, c.g, c.b}; if (pb->GetInt(SB_channel) == 4) v[0] = v[1] = v[2] = c.a; if (!fx.plain()) fx.apply(v, true); return AColor(v[0], v[1], v[2], c.a); } // Max의 비트맵 EvalColor는 화면용 값을 준다
  float EvalMono(ShadeContext& sc) override { return Intens(EvalColor(sc)); } Point3 EvalNormalPerturb(ShadeContext& sc) override { return bm ? bm->EvalNormalPerturb(sc) : Point3(0, 0, 0); }
  int LoadMapFiles(TimeValue t) override { sync(t); return bm ? bm->LoadMapFiles(t) : 1; } // 다른 맵 안에 있을 때도 그림을 읽어 둔다
  ULONG LocalRequirements(int s) override { return bm ? bm->LocalRequirements(s) : MTLREQ_UV; } void LocalMappingsRequired(int s, BitArray& a, BitArray& b) override { if (bm) bm->LocalMappingsRequired(s, a, b); else a.Set(1); }
  // ---- 뷰포트: 안쪽 비트맵의 그림에 보정을 적용해 보인다(무작위 배치와 색은 렌더에서만)
  UVGen* GetTheUVGen() override { return bm ? bm->GetUVGen() : nullptr; } void InitSlotType(int s) override { if (s == MAPSLOT_ENVIRON && pb) pb->SetValue(SB_mapping, 0, 1); } // 환경 칸에 새로 만들면 360° 그림으로 쓴다
  BOOL SupportTexDisplay() override { return TRUE; } void ActivateTexDisplay(BOOL on) override { if (!on) { if (th) { th->DeleteThis(); th = nullptr; } thv = NEVER; } }
  BITMAPINFO* dib(TimeValue t, TexHandleMaker& mk, Interval& v) {
    sync(t); BITMAPINFO* b = bm ? bm->GetVPDisplayDIB(t, mk, v, FALSE) : nullptr; if (!b || b->bmiHeader.biBitCount != 32 || slot == BS_NORMAL || fx.plain()) return b;
    BYTE* p = (BYTE*)b + sizeof(BITMAPINFOHEADER); int n = b->bmiHeader.biWidth * abs(b->bmiHeader.biHeight); bool a4 = pb->GetInt(SB_channel) == 4; BYTE l[4] = {}, o[3] = {}; bool f = true; const bool g = true; // 안쪽 비트맵의 DIB는 선형으로 읽어도 늘 화면용(감마 2.2) 값이다
    auto dec = [g](BYTE x) { return g ? powf(x / 255.f, 2.2f) : x / 255.f; }; auto enc = [g](float x) { x = std::min(1.f, std::max(0.f, x)); return (BYTE)((g ? powf(x, 1 / 2.2f) : x) * 255 + .5f); };
    for (int i = 0; i < n; i++, p += 4) { if (f || memcmp(p, l, 4)) { f = false; memcpy(l, p, 4); float c[3] = {dec(p[2]), dec(p[1]), dec(p[0])}; if (a4) c[0] = c[1] = c[2] = p[3] / 255.f; fx.apply(c); o[0] = enc(c[2]); o[1] = enc(c[1]); o[2] = enc(c[0]); } memcpy(p, o, 3); }
    return b; }
  BITMAPINFO* GetVPDisplayDIB(TimeValue t, TexHandleMaker& mk, Interval& v, BOOL, int, int) override { v.SetInfinite(); return dib(t, mk, v); }
  DWORD_PTR GetActiveTexHandle(TimeValue t, TexHandleMaker& mk) override { if (th && thv.InInterval(t)) return th->GetHandle(); if (th) { th->DeleteThis(); th = nullptr; } thv.SetInfinite(); BITMAPINFO* b = dib(t, mk, thv); if (!b) return 0; th = mk.MakeHandle(b); return th ? th->GetHandle() : 0; }
  void GetUVTransform(Matrix3& m) override { if (bm) bm->GetUVTransform(m); else m.IdentityMatrix(); } int GetTextureTiling() override { return bm ? bm->GetTextureTiling() : U_WRAP | V_WRAP; } int GetUVWSource() override { return bm ? bm->GetUVWSource() : UVWSRC_EXPLICIT; } int GetMapChannel() override { return bm ? bm->GetMapChannel() : 1; }
};
void* BmpCD::Create(BOOL l) { return new SkyBmp(l); }
void bmpSync(Texmap* m, TimeValue t) { if (m && m->ClassID() == SKYBMP_CID) ((SkyBmp*)m)->sync(t); }

INT_PTR BmpProc::Dlg(TimeValue t, IParamMap2* map, HWND h, UINT msg, WPARAM w, LPARAM) {
  SkyBmp* s = map && map->GetParamBlock() ? (SkyBmp*)map->GetParamBlock()->GetOwner() : nullptr; if (!s) return FALSE;
  if (msg == WM_INITDIALOG || msg == WM_SHOWWINDOW) { s->sync(t); s->info(); return FALSE; }
  if (msg == WM_COMMAND && LOWORD(w) == IDC_SB_FILE) { IParamBlock2* p = map->GetParamBlock(); wstr cur = findFile(bmpFile(p, t)), dir = cur.empty() ? wstr() : cur.substr(0, cur.find_last_of(L"\\/")); std::vector<wstr> f;   // 북마크가 달린 창. 지금 그림이 있는 폴더에서 연다
    if (pickImages(h, L"Choose an image", f, false, dir.empty() ? nullptr : dir.c_str())) { SetCursor(LoadCursor(nullptr, IDC_WAIT)); theHold.Begin(); p->SetValue(SB_file, t, f[0].c_str()); theHold.Accept(L"Choose Image"); s->sync(t); s->info(); GetCOREInterface()->RedrawViews(t); } return TRUE; }
  if (msg == WM_COMMAND && LOWORD(w) == IDC_SB_VIEW) { s->sync(t); Bitmap* b = s->bm ? s->bm->GetBitmap(t) : nullptr; if (!b && s->bm) { s->bm->LoadMapFiles(t); b = s->bm->GetBitmap(t); } if (b) b->Display(PathFindFileNameW(s->hasFile.c_str())); else MessageBoxW(h, L"Choose an image first.", L"BlackBoxBitmap", MB_OK); return TRUE; }
  return FALSE; }
