// SkyMtl: Corona처럼 값이 단순하고 V-Ray처럼 층(코팅, 천 광택, 반투과)을 고루 갖춘 재질
#include "sky.h"
#include <functional>
#define REF_PB 0
class SkyMtl;
class SkyMtlCD : public ClassDesc2 { public: SkyEntry en; SkyCompat co; SkyMtlCD() { en.d = this; en.cat = _M("Materials\\BLACK BOX RENDER"); co.Init(*this); } FPInterface* GetInterface(Interface_ID i) override { return i == IMATERIAL_BROWSER_ENTRY_INFO_INTERFACE ? &en : ClassDesc2::GetInterface(i); }
  int IsPublic() override { return TRUE; } void* Create(BOOL loading) override; const TCHAR* ClassName() override { return _T("BlackBoxMtl"); } const TCHAR* NonLocalizedClassName() MX_OV { return _T("BlackBoxMtl"); }
  SClass_ID SuperClassID() override { return MATERIAL_CLASS_ID; } Class_ID ClassID() override { return SKYMTL_CID; } const TCHAR* Category() override { return _T("BLACK BOX RENDER"); } const TCHAR* InternalName() override { return _T("BlackBoxMtl"); } HINSTANCE HInstance() override { return hInstance; } };
static SkyMtlCD cdMtl; ClassDesc2* descSkyMtl() { return &cdMtl; }

// ---------------------------------------------------------------- 빠른 재질
struct Preset { const wchar_t* n; std::function<void(XMtl&)> f; };
static Color lin(int r, int g, int b) { auto q = [](int c) { float x = c / 255.f; return x <= .04045f ? x / 12.92f : powf((x + .055f) / 1.055f, 2.4f); }; return Color(q(r), q(g), q(b)); }
static void metal(XMtl& m, Color c, float r) { m.base = XP(c); m.metal = XP(1.f); m.rough = XP(r); }
static const std::vector<Preset>& presets() {
  static std::vector<Preset> p = {
    {L"Wall Paint (matte)", [](XMtl& m) { m.base = XP(lin(232, 229, 222)); m.rough = XP(.85f); m.spec = XP(.6f); }},
    {L"Paint (satin)", [](XMtl& m) { m.base = XP(lin(232, 229, 222)); m.rough = XP(.4f); }},
    {L"High Gloss Lacquer", [](XMtl& m) { m.base = XP(lin(240, 240, 240)); m.rough = XP(.04f); }},
    {L"Wood (matte finish)", [](XMtl& m) { m.base = XP(lin(150, 108, 72)); m.rough = XP(.5f); m.spec = XP(.7f); }},
    {L"Wood (gloss varnish)", [](XMtl& m) { m.base = XP(lin(130, 84, 52)); m.rough = XP(.45f); m.coat = XP(1.f); m.coatRough = XP(.06f); }},
    {L"Wood Floor", [](XMtl& m) { m.base = XP(lin(168, 130, 94)); m.rough = XP(.32f); }},
    {L"Ceramic Tile (gloss)", [](XMtl& m) { m.base = XP(lin(235, 235, 232)); m.rough = XP(.06f); m.ior = 1.55f; }},
    {L"Marble (polished)", [](XMtl& m) { m.base = XP(lin(226, 223, 218)); m.rough = XP(.08f); m.ior = 1.55f; }},
    {L"Concrete", [](XMtl& m) { m.base = XP(lin(142, 139, 133)); m.rough = XP(.8f); m.spec = XP(.7f); }},
    {L"Brick", [](XMtl& m) { m.base = XP(lin(142, 78, 58)); m.rough = XP(.85f); m.spec = XP(.6f); }},
    {L"Glass (clear)", [](XMtl& m) { m.base = XP(0.f); m.trans = XP(1.f); m.rough = XP(0.f); m.ior = 1.52f; }},
    {L"Window Glass (thin)", [](XMtl& m) { m.base = XP(0.f); m.trans = XP(1.f); m.rough = XP(0.f); m.ior = 1.52f; m.thin = true; m.transColor = XP(Color(.96f, .985f, .97f)); }},
    {L"Frosted Glass", [](XMtl& m) { m.base = XP(0.f); m.trans = XP(1.f); m.rough = XP(.4f); m.ior = 1.52f; }},
    {L"Colored Glass", [](XMtl& m) { m.base = XP(0.f); m.trans = XP(1.f); m.rough = XP(0.f); m.ior = 1.52f; m.absorb = Color(.25f, .6f, .4f); m.absorbDist = 2; }},
    {L"Water", [](XMtl& m) { m.base = XP(0.f); m.trans = XP(1.f); m.rough = XP(0.f); m.ior = 1.333f; m.absorb = Color(.55f, .85f, .9f); m.absorbDist = 300; }},
    {L"Mirror", [](XMtl& m) { metal(m, Color(.95f, .95f, .95f), 0); }},
    {L"Chrome", [](XMtl& m) { metal(m, Color(.55f, .556f, .554f), .03f); }},
    {L"Stainless Steel (brushed)", [](XMtl& m) { metal(m, Color(.56f, .54f, .51f), .28f); m.aniso = XP(.7f); }},
    {L"Aluminum (matte)", [](XMtl& m) { metal(m, Color(.91f, .92f, .92f), .35f); }},
    {L"Gold", [](XMtl& m) { metal(m, Color(1.f, .766f, .336f), .12f); }},
    {L"Brass", [](XMtl& m) { metal(m, Color(.887f, .789f, .434f), .2f); }},
    {L"Copper", [](XMtl& m) { metal(m, Color(.955f, .638f, .538f), .15f); }},
    {L"Black Metal (powder coat)", [](XMtl& m) { m.base = XP(lin(28, 28, 29)); m.rough = XP(.45f); }},
    {L"Plastic (gloss)", [](XMtl& m) { m.base = XP(lin(200, 60, 48)); m.rough = XP(.12f); }},
    {L"Plastic (matte)", [](XMtl& m) { m.base = XP(lin(210, 210, 208)); m.rough = XP(.45f); }},
    {L"Rubber", [](XMtl& m) { m.base = XP(lin(34, 34, 34)); m.rough = XP(.7f); m.spec = XP(.5f); }},
    {L"Fabric (cotton, linen)", [](XMtl& m) { m.base = XP(lin(188, 178, 162)); m.rough = XP(.9f); m.spec = XP(.35f); m.sheen = XP(.3f); m.sheenRough = .6f; }},
    {L"Velvet", [](XMtl& m) { m.base = XP(lin(70, 26, 40)); m.rough = XP(.85f); m.spec = XP(.2f); m.sheen = XP(Color(.9f, .55f, .65f)); m.sheenRough = .3f; }},
    {L"Leather", [](XMtl& m) { m.base = XP(lin(92, 56, 38)); m.rough = XP(.42f); m.sheen = XP(.1f); }},
    {L"Sheer Curtain", [](XMtl& m) { m.base = XP(lin(240, 238, 232)); m.rough = XP(.9f); m.spec = XP(.2f); m.thin = true; m.transl = XP(.55f); m.translColor = XP(lin(240, 238, 232)); m.opacity = XP(.75f); }},
    {L"Leaf", [](XMtl& m) { m.base = XP(lin(74, 106, 42)); m.rough = XP(.45f); m.thin = true; m.transl = XP(.4f); m.translColor = XP(lin(128, 160, 50)); }},
    {L"Paper, Lampshade", [](XMtl& m) { m.base = XP(lin(238, 234, 224)); m.rough = XP(.9f); m.spec = XP(.3f); m.thin = true; m.transl = XP(.45f); m.translColor = XP(lin(245, 234, 210)); }},
    {L"Car Paint", [](XMtl& m) { m.base = XP(lin(150, 18, 22)); m.metal = XP(.35f); m.rough = XP(.35f); m.coat = XP(1.f); m.coatRough = XP(.01f); }},
    {L"Emissive (light panel)", [](XMtl& m) { m.base = XP(0.f); m.spec = XP(0.f); m.emission = XP(1.f); m.emissionMul = 10; }},
    {L"Skin (SSS)", [](XMtl& m) { m.base = XP(lin(206, 160, 138)); m.rough = XP(.42f); m.ior = 1.4f; m.sss = XP(.85f); m.sssR = 8; m.sssC = Color(1.f, .35f, .2f); }},
    {L"Wax, Candle (SSS)", [](XMtl& m) { m.base = XP(lin(238, 222, 190)); m.rough = XP(.3f); m.ior = 1.45f; m.sss = XP(1.f); m.sssR = 12; m.sssC = Color(1.f, .75f, .45f); }},
    {L"Milk (SSS)", [](XMtl& m) { m.base = XP(lin(246, 242, 232)); m.rough = XP(.05f); m.ior = 1.35f; m.sss = XP(1.f); m.sssR = 6; m.sssC = Color(1.f, .85f, .65f); }},
    {L"Marble, soft (SSS)", [](XMtl& m) { m.base = XP(lin(234, 231, 226)); m.rough = XP(.1f); m.ior = 1.55f; m.sss = XP(.6f); m.sssR = 5; m.sssC = Color(1.f, .9f, .8f); }},
    {L"Jade (SSS)", [](XMtl& m) { m.base = XP(lin(96, 158, 112)); m.rough = XP(.12f); m.ior = 1.6f; m.sss = XP(1.f); m.sssR = 8; m.sssC = Color(.45f, 1.f, .6f); }},
  }; return p; }
int presetCount() { return (int)presets().size(); } const wchar_t* presetName(int i) { return presets()[i].n; } void presetApply(int i, XMtl& x) { x = XMtl(); presets()[i].f(x); }

void readSky(IParamBlock2* pb, TimeValue t, XMtl& x) {
  auto f = [&](int i) { return pb->GetFloat(i, t); }; auto c = [&](int i) { return engCol(pb->GetColor(i, t)); }; auto m = [&](int i) { return pb->GetTexmap(i, t); }; auto b = [&](int i) { return pb->GetInt(i, t) != 0; };
  auto xp = [&](int v, int tx) { XP p(f(v)); p.t = m(tx); if (p.t) for (float& q : p.v) q = 0; return p; };
  x.base = XP(c(SM_baseColor)); x.base.t = m(SM_baseMap); x.base.amt = f(SM_baseMapAmount);
  bool gl = pb->GetInt(SM_roughMode, t) == 1; float r = f(SM_roughness); x.rough = XP(gl ? 1 - r : r); x.rough.t = m(SM_roughMap); x.rough.inv = gl;
  x.giGen = f(SM_giGenerate); x.giRecv = f(SM_giReceive); x.giBleed = f(SM_giBleed); x.metal = xp(SM_metalness, SM_metalMap); x.spec = XP(f(SM_specular)); x.spec.t = m(SM_specMap); x.ior = f(SM_ior); x.edge = c(SM_edgeColor);
  x.trans = XP(f(SM_transparency)); x.trans.t = m(SM_transMap); x.transColor = XP(c(SM_transColor)); x.transColor.t = m(SM_transColorMap); x.absorb = c(SM_absorbColor); x.absorbDist = f(SM_absorbDist); x.thin = b(SM_thin); x.caustics = b(SM_caustics); x.roundR = f(SM_roundRadius); x.roundMode = pb->GetInt(SM_roundMode, t); x.opacity = XP(f(SM_opacity)); x.opacity.t = m(SM_opacityMap);
  x.transl = XP(f(SM_translucency)); x.transl.t = m(SM_translMap); x.translColor = XP(c(SM_translColor)); x.translColor.t = m(SM_translColorMap);
  x.coat = XP(f(SM_coat)); x.coat.t = m(SM_coatMap); x.coatRough = XP(f(SM_coatRoughness)); x.coatRough.t = m(SM_coatRoughMap); x.coatIor = f(SM_coatIor);
  x.sheen = XP(c(SM_sheenColor) * f(SM_sheen)); x.sheen.t = f(SM_sheen) > 0 ? m(SM_sheenMap) : nullptr; x.sheenRough = f(SM_sheenRoughness); x.aniso = XP(f(SM_anisotropy)); x.aniso.t = m(SM_anisoMap); x.anisoRot = XP(f(SM_anisoRotation) / 360.f); x.anisoRot.t = m(SM_anisoRotMap);
  x.bump = m(SM_bumpMap); x.bumpRel = b(SM_bumpRelative) != 0; x.bumpAmt = f(SM_bumpAmount) * (x.bumpRel ? .01f : 1); x.normal = m(SM_normalMap); x.normalAmt = f(SM_normalAmount); x.flipG = b(SM_normalFlipG); x.flipR = b(SM_normalFlipR);
  x.disp = m(SM_dispMap); x.dispAmt = f(SM_dispAmount); x.dispMid = f(SM_dispLevel); x.dispSize = f(SM_dispDetail); x.dispShape = f(SM_dispShape); x.dispFine = f(SM_dispFine); x.dispLine = f(SM_dispLineWidth); x.dispSharp = f(SM_dispSharpness); x.dispLow = f(SM_dispLow); x.dispHigh = f(SM_dispHigh); x.dispOn = b(SM_dispOn) != 0;
  x.emission = XP(c(SM_emissionColor)); x.emission.t = m(SM_emissionMap); x.emissionMul = f(SM_emission); if (x.emissionMul <= 0) x.emission = XP(0.f); x.group = pb->GetInt(SM_lightGroup, t) - 1;
  x.sss = XP(f(SM_sss)); x.sss.t = m(SM_sssMap); x.sssR = f(SM_sssRadius); x.sssC = c(SM_sssColor); auto& y = x.vary; y.by = pb->GetInt(SM_varyBy, t) - 1; y.u = f(SM_varyU); y.v = f(SM_varyV); y.rot = f(SM_varyRotation) / 360; y.r90 = b(SM_varyRot90); y.size = f(SM_varySize) / 100; y.blend = f(SM_varyBlend);
  y.hue = f(SM_varyHue) / 360; y.sat = f(SM_varySat); y.bri = f(SM_varyBright); y.gam = f(SM_varyGamma); y.seed = pb->GetInt(SM_varySeed, t); y.tri = pb->GetInt(SM_projection, t) == 1; y.triSize = f(SM_triSize);
  for (int i = 0; i < 3; i++) { Mtl* q = pb->GetMtl(SM_layer1 + i * 3, t); if (q) { XP w(f(SM_layerAmount1 + i * 3)); w.t = m(SM_layerMask1 + i * 3); x.lay.push_back({q, w}); } }
}
void writeSky(const XMtl& x, IParamBlock2* pb) {
  auto f = [&](int i, float v) { pb->SetValue(i, 0, v); }; auto c = [&](int i, const XP& p) { pb->SetValue(i, 0, Color(p.v[0], p.v[1], p.v[2])); }; auto m = [&](int i, Texmap* t) { pb->SetValue(i, 0, t); }; auto b = [&](int i, int v) { pb->SetValue(i, 0, v); };
  c(SM_baseColor, x.base); m(SM_baseMap, x.base.t); f(SM_baseMapAmount, x.base.t ? x.base.amt : 1); b(SM_roughMode, x.rough.inv ? 1 : 0); f(SM_roughness, x.rough.inv ? 1 - x.rough.v[0] : x.rough.v[0]); m(SM_roughMap, x.rough.t);
  f(SM_giGenerate, x.giGen); f(SM_giReceive, x.giRecv); f(SM_giBleed, x.giBleed); f(SM_metalness, x.metal.mx()); m(SM_metalMap, x.metal.t); f(SM_specular, std::min(1.f, x.spec.mx())); m(SM_specMap, x.spec.t); f(SM_ior, x.ior); pb->SetValue(SM_edgeColor, 0, x.edge);
  f(SM_transparency, x.trans.mx()); m(SM_transMap, x.trans.t); c(SM_transColor, x.transColor); m(SM_transColorMap, x.transColor.t); pb->SetValue(SM_absorbColor, 0, x.absorb); f(SM_absorbDist, x.absorbDist); b(SM_thin, x.thin); b(SM_caustics, x.caustics); f(SM_roundRadius, x.roundR); pb->SetValue(SM_roundMode, 0, x.roundMode); f(SM_opacity, x.opacity.mx()); m(SM_opacityMap, x.opacity.t);
  f(SM_translucency, x.transl.mx()); m(SM_translMap, x.transl.t); c(SM_translColor, x.translColor); m(SM_translColorMap, x.translColor.t); f(SM_coat, x.coat.mx()); m(SM_coatMap, x.coat.t); f(SM_coatRoughness, x.coatRough.mx()); m(SM_coatRoughMap, x.coatRough.t); f(SM_coatIor, x.coatIor);
  float s = std::min(1.f, x.sheen.mx()); f(SM_sheen, s); XP sc = x.sheen; for (float& v : sc.v) v = s > 0 ? v / x.sheen.mx() : 1; c(SM_sheenColor, sc); m(SM_sheenMap, x.sheen.t); f(SM_sheenRoughness, x.sheenRough); f(SM_anisotropy, x.aniso.v[0]); m(SM_anisoMap, x.aniso.t); f(SM_anisoRotation, x.anisoRot.v[0] * 360); m(SM_anisoRotMap, x.anisoRot.t);
  m(SM_bumpMap, x.bump); b(SM_bumpRelative, x.bumpRel); f(SM_bumpAmount, x.bumpAmt * (x.bumpRel ? 100 : 1)); m(SM_normalMap, x.normal); f(SM_normalAmount, x.normalAmt); b(SM_normalFlipG, x.flipG); b(SM_normalFlipR, x.flipR); m(SM_dispMap, x.disp); f(SM_dispAmount, x.dispAmt); f(SM_dispLevel, x.dispMid); f(SM_dispDetail, x.dispSize); f(SM_dispShape, x.dispShape); f(SM_dispFine, x.dispFine); f(SM_dispLineWidth, x.dispLine); f(SM_dispSharpness, x.dispSharp); f(SM_dispLow, x.dispLow); f(SM_dispHigh, x.dispHigh); b(SM_dispOn, x.dispOn);
  float e = x.emission.mx(); bool on = e > 0 || x.emission.t; XP ec = x.emission; for (float& v : ec.v) v = e > 0 ? v / e : 1; c(SM_emissionColor, ec); f(SM_emission, on ? (x.emission.t ? 1 : e) * x.emissionMul : 0); m(SM_emissionMap, x.emission.t); b(SM_lightGroup, x.group + 1);
  f(SM_sss, x.sss.mx()); m(SM_sssMap, x.sss.t); if (x.sssR > 0) { f(SM_sssRadius, x.sssR); pb->SetValue(SM_sssColor, 0, x.sssC); }
  for (int i = 0; i < 3; i++) { bool h = i < (int)x.lay.size(); pb->SetValue(SM_layer1 + i * 3, 0, h ? x.lay[i].m : (Mtl*)nullptr); f(SM_layerAmount1 + i * 3, h ? x.lay[i].w.mx() : 1); m(SM_layerMask1 + i * 3, h ? x.lay[i].w.t : nullptr); }
}

// ---------------------------------------------------------------- 대화상자
class MtlProc : public LangProc { public:
  INT_PTR Dlg(TimeValue t, IParamMap2* map, HWND h, UINT msg, WPARAM w, LPARAM) override {
    if (msg == WM_COMMAND) { IParamBlock2* pb = map->GetParamBlock(); Mtl* m = pb ? (Mtl*)pb->GetOwner() : nullptr; int id = LOWORD(w);
      if (id == IDC_SM_PBRLOAD && m) { std::vector<std::wstring> f; if (pickImages(h, L"Load PBR Maps: pick any one file of the set", f, false) && !loadPbr(m, f[0])) MessageBoxW(h, L"No usable image was found.", L"BLACK BOX RENDER", MB_OK | MB_ICONINFORMATION); map->Invalidate(); return TRUE; }
      if (id == IDC_SM_DISPVIEW && m) { if (!pb->GetTexmap(SM_dispMap)) { MessageBoxW(h, L"Connect a Height Map first.", L"BLACK BOX RENDER", MB_OK | MB_ICONINFORMATION); return TRUE; } if (!dispView(m)) MessageBoxW(h, L"Assign this material to an object first.", L"BLACK BOX RENDER", MB_OK | MB_ICONINFORMATION); return TRUE; }
      static const int q[4] = {IDC_SM_QAO, IDC_SM_QDIRT, IDC_SM_QEDGE, IDC_SM_QCC}; for (int i = 0; i < 4; i++) if (id == q[i] && m) { theHold.Begin(); quickMap(m, i); theHold.Accept(L"Quick Map"); map->Invalidate(); return TRUE; } }
    HWND c = GetDlgItem(h, IDC_SM_PRESET); if (!c) return FALSE;
    if (msg == WM_INITDIALOG) { SendMessage(c, CB_ADDSTRING, 0, (LPARAM)L"Pick one to fill in the values"); SendMessage(c, CB_ADDSTRING, 0, (LPARAM)L"Default"); for (int i = 0; i < presetCount(); i++) SendMessage(c, CB_ADDSTRING, 0, (LPARAM)presetName(i)); SendMessage(c, CB_SETCURSEL, 0, 0); SendMessage(c, CB_SETMINVISIBLE, 24, 0); return TRUE; }
    if (msg == WM_COMMAND && LOWORD(w) == IDC_SM_PRESET && HIWORD(w) == CBN_SELCHANGE) { int i = (int)SendMessage(c, CB_GETCURSEL, 0, 0) - 2; if (i >= -1) { IParamBlock2* pb = map->GetParamBlock(); XMtl old, x; readSky(pb, t, old); theHold.Begin(); // 이미 붙인 맵과 겹친 재질은 그대로 둔다
        if (i < 0) { for (int k = 0; k < pb->NumParams(); k++) { ParamID id = pb->IndextoID(k); int ty = (int)pb->GetParameterType(id); if (ty != TYPE_TEXMAP && ty != TYPE_MTL) pb->Reset(id); } // Default: 처음 만든 재질의 값으로 되돌린다
          readSky(pb, t, x); for (XP* q : {&x.base, &x.metal, &x.rough, &x.spec, &x.trans, &x.transColor, &x.transl, &x.translColor, &x.coat, &x.coatRough, &x.sheen, &x.aniso, &x.anisoRot, &x.emission, &x.opacity, &x.sss}) q->t = nullptr; } else { presetApply(i, x); x.giGen = old.giGen; x.giRecv = old.giRecv; x.giBleed = old.giBleed; }
        x.base.t = old.base.t; x.base.amt = old.base.amt; x.bump = old.bump; x.bumpAmt = old.bumpAmt; x.bumpRel = old.bumpRel; x.normal = old.normal; x.normalAmt = old.normalAmt; x.flipG = old.flipG; x.flipR = old.flipR; x.disp = old.disp; x.dispAmt = old.dispAmt; x.dispMid = old.dispMid; x.dispSize = old.dispSize; x.dispShape = old.dispShape; x.dispFine = old.dispFine; x.dispLine = old.dispLine; x.dispSharp = old.dispSharp; x.dispLow = old.dispLow; x.dispHigh = old.dispHigh; x.dispOn = old.dispOn; x.opacity.t = old.opacity.t; x.lay = old.lay;
        writeSky(x, pb); theHold.Accept(L"BlackBoxMtl Quick Material"); map->Invalidate(); map->UpdateUI(t); } return TRUE; }
    return FALSE; }
  void DeleteThis() override {} };
static MtlProc mtlProc;
class TileAcc : public PBAccessor { public: // 반복 수를 바꾸면 재질 안의 모든 그림에 바로 넣는다
  void Set(PB2Value& v, ReferenceMaker* o, ParamID id, int, TimeValue) override;
  void DeleteThis() override {} };
static TileAcc tileAcc;
SM_BLOCK(&cdMtl, 0);

// ---------------------------------------------------------------- 재질 클래스
struct TlLoad : PostLoadCallback { SkyMtl* m; TlLoad(SkyMtl* q) : m(q) {} void proc(ILoad*) override; }; // 파일에서 불러온 재질도 마지막 반복 수와 각도를 기억하게 한다
class SkyMtl : public Mtl { public:
  IParamBlock2* pb = nullptr; TexHandle* th = nullptr; Texmap* thFor = nullptr; Interval thv = NEVER; Interval iv = FOREVER;
  float tl[3] = {1, 1, 0}; bool tlOk = false; void tlRead() { if (pb) { tl[0] = pb->GetFloat(SM_tileU); tl[1] = pb->GetFloat(SM_tileV); tl[2] = pb->GetFloat(SM_tileAngle); tlOk = true; } } // 맵에 마지막으로 넣은 반복 수와 각도
  SkyMtl(BOOL loading) { if (!loading) { cdMtl.MakeAutoParamBlocks(this); tlRead(); } } ~SkyMtl() { if (th) th->DeleteThis(); }
  void DeleteThis() override { delete this; } Class_ID ClassID() override { return SKYMTL_CID; } SClass_ID SuperClassID() override { return MATERIAL_CLASS_ID; } void GetClassName(MSTR& s MX_LOC) MX_CONST override { s = _T("BlackBoxMtl"); }
  ParamDlg* CreateParamDlg(HWND hw, IMtlParams* imp) override { return cdMtl.CreateParamDlgs(hw, imp, this); }
  void Update(TimeValue t, Interval& valid) override { Interval v = FOREVER; if (pb) { for (int i = 0; i < pb->NumParams(); i++) { ParamID id = pb->IndextoID(i); if (pb->GetParameterType(id) == TYPE_TEXMAP) { Texmap* m = pb->GetTexmap(id, t); if (m) m->Update(t, v); } } pb->GetValidity(t, v); if (!tlOk) tlRead(); } iv = v; valid &= v; }
  void Reset() override { cdMtl.Reset(this, TRUE); cdMtl.MakeAutoParamBlocks(this); } Interval Validity(TimeValue t) override { Interval v = FOREVER; if (pb) pb->GetValidity(t, v); return v; }
  int NumParamBlocks() override { return 1; } IParamBlock2* GetParamBlock(int i) override { return i == 0 ? pb : nullptr; } IParamBlock2* GetParamBlockByID(BlockID id) override { return pb && pb->ID() == id ? pb : nullptr; }
  int NumRefs() override { return 1; } RefTargetHandle GetReference(int i) override { return i == 0 ? pb : nullptr; } void SetReference(int i, RefTargetHandle r) override { if (i == 0) pb = (IParamBlock2*)r; }
  int NumSubs() override { return 1; } Animatable* SubAnim(int i) override { return i == 0 ? pb : nullptr; } MSTR SubAnimName(int MX_LOC) override { return _T("params"); }
  int texId(int n) const { for (int i = 0; i < pb->NumParams(); i++) { ParamID id = pb->IndextoID(i); if (pb->GetParameterType(id) == TYPE_TEXMAP && !n--) return id; } return -1; }
  int NumSubTexmaps() override { return SM_NTEX; } Texmap* GetSubTexmap(int i) override { return pb && i >= 0 && i < SM_NTEX ? pb->GetTexmap(texId(i)) : nullptr; } void SetSubTexmap(int i, Texmap* m) override { if (pb && i >= 0 && i < SM_NTEX) pb->SetValue(texId(i), 0, m); } MSTR GetSubTexmapSlotName(int i MX_LOC) override { MSTR s; if (pb) s = pb->GetLocalName(texId(i)); return s; }
  int NumSubMtls() override { return SM_NMTL; } Mtl* GetSubMtl(int i) override { return pb && i >= 0 && i < SM_NMTL ? pb->GetMtl(SM_layer1 + i * 3) : nullptr; } void SetSubMtl(int i, Mtl* m) override { if (pb && i >= 0 && i < SM_NMTL) pb->SetValue(SM_layer1 + i * 3, 0, m); } MSTR GetSubMtlSlotName(int i MX_LOC) override { MSTR s; s.printf(_T("Layer Material %d"), i + 1); return s; }
  RefResult NotifyRefChanged(const Interval&, RefTargetHandle h, PartID&, RefMessage m, BOOL) override { if (m == REFMSG_CHANGE) { iv = NEVER; thv = NEVER; if (h == pb && theHold.RestoreOrRedoing()) tlRead(); if (h == pb && pb && pb->LastNotifyParamID() == SM_baseMap) showMap(); if (h == pb && pb) blkSM.InvalidateUI(pb->LastNotifyParamID()); } return REF_SUCCEED; }
  RefTargetHandle Clone(RemapDir& r) override { SkyMtl* m = new SkyMtl(TRUE); *((MtlBase*)m) = *((MtlBase*)this); m->ReplaceReference(0, r.CloneRef(pb)); m->tlRead(); BaseClone(this, m, r); return m; }
  IOResult Save(ISave* s) override { s->BeginChunk(0x100); IOResult r = MtlBase::Save(s); s->EndChunk(); return r; } IOResult Load(ILoad* l) override { l->RegisterPostLoadCallback(new TlLoad(this)); IOResult r; while (IO_OK == (r = l->OpenChunk())) { if (l->CurChunkID() == 0x100) r = MtlBase::Load(l); l->CloseChunk(); if (r != IO_OK) return r; } return IO_OK; }
  // 색 맵을 넣거나 바꾸면 뷰포트에 바로 보인다. 끄는 것은 재질 편집기의 보기 단추로 한다
  void showMap() { Texmap* m = pb->GetTexmap(SM_baseMap); if (GetActiveTexmap() == m) return; if (m) GetCOREInterface()->ActivateTexture(m, this); else SetActiveTexmap(nullptr); }
  Color bc() { return pb ? pb->GetColor(SM_baseColor) : Color(.5f, .5f, .5f); }
  Color GetAmbient(int, BOOL) override { return bc() * .3f; } Color GetDiffuse(int, BOOL) override { Color c = bc(); if (pb && pb->GetFloat(SM_transparency) > .5f) c = pb->GetColor(SM_transColor); if (pb && pb->GetFloat(SM_emission) > 0) c = pb->GetColor(SM_emissionColor); return c; } Color GetSpecular(int, BOOL) override { float s = pb ? pb->GetFloat(SM_specular) : 1; return pb && pb->GetFloat(SM_metalness) > .5f ? bc() : Color(s, s, s); }
  float rg() { if (!pb) return .5f; float r = pb->GetFloat(SM_roughness); return pb->GetInt(SM_roughMode) ? 1 - r : r; }
  float GetShininess(int, BOOL) override { return 1 - rg(); } float GetShinStr(int, BOOL) override { return .2f + .8f * (1 - rg()); } float GetXParency(int, BOOL) override { return pb ? std::min(.85f, std::max(pb->GetFloat(SM_transparency) * .75f, 1 - pb->GetFloat(SM_opacity))) : 0; }
  float GetSelfIllum(int, BOOL) override { return pb && pb->GetFloat(SM_emission) > 0 ? 1.f : 0.f; }
  void SetAmbient(Color, TimeValue) override {} void SetDiffuse(Color c, TimeValue t) override { if (pb) pb->SetValue(SM_baseColor, t, c); } void SetSpecular(Color, TimeValue) override {} void SetShininess(float v, TimeValue t) override { if (pb) pb->SetValue(SM_roughness, t, pb->GetInt(SM_roughMode) ? v : 1 - v); }
  ULONG LocalRequirements(int) override { return pb && pb->GetFloat(SM_transparency) > 0 ? MTLREQ_TRANSP : 0; }
  void Shade(ShadeContext& sc) override { // 다른 렌더러로 그릴 때를 위한 간단한 음영
    if (!pb) return; Texmap* m = pb->GetTexmap(SM_baseMap); AColor b = m ? m->EvalColor(sc) : AColor(bc()); Color d(0, 0, 0); for (int i = 0; i < sc.nLights; i++) { LightDesc* l = sc.Light(i); Color c; Point3 L, nn = sc.Normal(); float nl, df; if (l->Illuminate(sc, nn, c, L, nl, df) && nl > 0) d += c * nl; } d += sc.ambientLight; sc.out.c = d * Color(b.r, b.g, b.b) + (pb->GetFloat(SM_emission) > 0 ? pb->GetColor(SM_emissionColor) : Color(0, 0, 0)); float x = pb->GetFloat(SM_transparency); sc.out.t = Color(x, x, x); sc.out.c *= 1 - x; }
  // 뷰포트에 색 맵 보이기
  bool inNd = false;
  RefResult NotifyDependents(const Interval& iv0, PartID part, RefMessage msg, SClass_ID sc = NOTIFY_ALL, BOOL prop = TRUE, RefTargetHandle ht = nullptr, NotifyDependentsOption op = REFNOTIFY_ALLOW_OPTIMIZATIONS) override { // 재질 단위로 "표시"를 켜면 활성 맵이 재질 자신이 되어 회색으로 보인다
    if (msg == REFMSG_CHANGE && pb && !inNd && TestMtlFlag(MTL_TEX_DISPLAY_ENABLED)) if (Texmap* b = pb->GetTexmap(SM_baseMap)) { inNd = true; SetMtlFlag(MTL_TEX_DISPLAY_ENABLED, FALSE); SetActiveTexmap(b); b->SetMtlFlag(MTL_TEX_DISPLAY_ENABLED, TRUE); SetMtlFlag(MTL_SUB_DISPLAY_ENABLED, TRUE); inNd = false; }
    return Mtl::NotifyDependents(iv0, part, msg, sc, prop, ht, op); }
  BOOL SupportTexDisplay() override { return TRUE; } BOOL SupportsMultiMapsInViewport() override { return TRUE; } void ActivateTexDisplay(BOOL on) override { if (on && pb && (!GetActiveTexmap() || GetActiveTexmap() == this)) if (Texmap* b = pb->GetTexmap(SM_baseMap)) SetActiveTexmap(b); /* 재질 단위로 켜면 활성 맵이 재질 자신이 된다 */ NotifyDependents(FOREVER, PART_ALL, REFMSG_CHANGE); }
  void SetupGfxMultiMaps(TimeValue t, Material* mtl, MtlMakerCallback& cb) override {
    // 뷰포트에 보일 맵: 하위 맵(거칠기, 범프 등)에서 '뷰포트에 보이기'를 켰으면 그 맵, 아니면 기본 색 맵
    std::function<bool(MtlBase*, Texmap*, int)> owns = [&](MtlBase* m, Texmap* x, int d) { if (!m || d > 8) return false; for (int i = 0; i < m->NumSubTexmaps(); i++) if (Texmap* q = m->GetSubTexmap(i)) { if (q == x || owns(q, x, d + 1)) return true; } return false; };
    Texmap* tx = pb ? pb->GetTexmap(SM_baseMap) : nullptr; if (MtlBase* a = GetActiveTexmap()) if (a->SuperClassID() == TEXMAP_CLASS_ID && owns(this, (Texmap*)a, 0)) tx = (Texmap*)a; if (!tx) { mtl->texture.setLengthUsed(0); return; } if (tx != thFor) { thFor = tx; thv = NEVER; } mtl->texture.setLengthUsed(1); cb.GetGfxTexInfoFromTexmap(t, mtl->texture[0], tx);
    mtl->texture[0].colorOp = GW_TEX_MODULATE; mtl->texture[0].colorAlphaSource = GW_TEX_TEXTURE; mtl->texture[0].colorScale = GW_TEX_SCALE_1X; mtl->texture[0].alphaOp = GW_TEX_LEAVE; mtl->texture[0].alphaAlphaSource = GW_TEX_TEXTURE; mtl->texture[0].alphaScale = GW_TEX_SCALE_1X;
    if (!th || !thv.InInterval(t)) { if (th) { th->DeleteThis(); th = nullptr; } thv.SetInfinite(); BITMAPINFO* bi = tx->GetVPDisplayDIB(t, cb, thv, FALSE); if (!bi) { mtl->texture.setLengthUsed(0); return; } th = cb.MakeHandle(bi); }
    mtl->texture[0].textHandle = th->GetHandle(); mtl->Kd = mtl->Ka = Point3(1, 1, 1); }
};
void TileAcc::Set(PB2Value& v, ReferenceMaker* o, ParamID id, int, TimeValue) { // 값은 이미 블록에 들어 있으므로 따로 기억해 둔 값과 비교한다. 같은 값이 다시 들어올 때(재질 복사, 변환)는 맵마다 정해 둔 좌표를 덮지 않는다
  static bool busy = false; SkyMtl* m = (SkyMtl*)o; int i = id == SM_tileU ? 0 : id == SM_tileV ? 1 : 2; if (busy || !m || !m->pb || (m->tlOk && fabsf(m->tl[i] - v.f) < 1e-6f)) return; busy = true; m->tl[i] = v.f; setTilingWith(m, id, v.f); busy = false; }
void* SkyMtlCD::Create(BOOL l) { return new SkyMtl(l); }
void TlLoad::proc(ILoad*) { m->tlRead(); delete this; }
void takeTiling(Mtl* q) { // 변환한 재질: 안의 그림들이 모두 같은 반복 수나 각도를 쓰면 재질의 값도 그렇게 보여 준다. 맵의 값은 건드리지 않는다
  if (!q || q->ClassID() != SKYMTL_CID) return; SkyMtl* m = (SkyMtl*)q; if (!m->pb) return; float v[3]; bool ok[3]; mapsTiling(q, v, ok); static const int id[3] = {SM_tileU, SM_tileV, SM_tileAngle}; if (!m->tlOk) m->tlRead();
  for (int i = 0; i < 3; i++) if (ok[i] && fabsf(v[i] - m->tl[i]) > 1e-5f) { m->tl[i] = v[i]; m->pb->SetValue(id[i], 0, v[i]); } }
