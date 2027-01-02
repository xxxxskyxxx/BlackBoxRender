// V-Ray, Corona, 3ds Max 재질과 조명을 공통 그릇(XMtl, XLight)으로 읽는다. Corona가 설치되지 않은 PC에서는 파라미터 번호로 읽는다
#include "sky.h"
#include <polyshp.h>
#include <mutex>
#include <functional>
#include <memory>
#if MAX_PRODUCT_YEAR_NUMBER >= 2024
#include <ColorManagement/IColorPipelineMgr.h>
#endif
#include <maxscript/maxscript.h>
#include <modstack.h>
#include <shlwapi.h>
#include <fstream>
#include <algorithm>
#include <lslights.h>
#include <IPathConfigMgr.h>
#include <IFileResolutionManager.h>
static wstr low(wstr s) { for (auto& c : s) c = towlower(c); return s; }
float mmPerUnit() { static const double k[] = {25.4, 304.8, 1609344, 1, 10, 1000, 1e6}; int ty; float sc; GetSystemUnitInfo(&ty, &sc); return ty >= 0 && ty < 7 ? (float)(k[ty] * sc) : 10.f; }
wstr findFile(const wstr& p0) {
  if (p0.empty()) return p0; static std::map<wstr, wstr> memo; auto it = memo.find(p0); if (it != memo.end() && PathFileExistsW(it->second.c_str())) return it->second;
  wstr p = p0;
  if (!PathFileExistsW(p.c_str())) { MaxSDK::Util::Path r(p0.c_str()); IFileResolutionManager* f = IFileResolutionManager::GetInstance(); if (f && f->GetFullFilePath(r, MaxSDK::AssetManagement::kBitmapAsset)) p = r.GetCStr(); }
  if (!PathFileExistsW(p.c_str())) { // 장면 폴더와 그 아래 흔한 폴더에서 이름으로 찾는다
    const wchar_t* nm = PathFindFileNameW(p0.c_str()); wstr sc = GetCOREInterface()->GetCurFilePath().data(); size_t s = sc.find_last_of(L"\\/"); if (s != wstr::npos) { sc.resize(s + 1); for (auto d : {L"", L"maps\\", L"Textures\\", L"texture\\", L"tex\\", L"..\\maps\\", L"..\\Textures\\", L"BlackBox_Proxies\\", L"..\\BlackBox_Proxies\\", L"SkyGI_Proxies\\", L"..\\SkyGI_Proxies\\"}) { wstr q = sc + d + nm; if (PathFileExistsW(q.c_str())) { p = q; break; } } } }
  if (!PathFileExistsW(p.c_str())) { wstr q = stockDir(L"ies"); if (!q.empty()) { q += L"\\"; q += PathFindFileNameW(p0.c_str()); if (PathFileExistsW(q.c_str())) p = q; } } /* 함께 설치된 기본 IES는 설치 폴더가 달라도 이름으로 찾는다 */
  if (!PathFileExistsW(p.c_str())) return L""; memo[p0] = p; return p; }

// ---------------------------------------------------------------- Props
Props::Props(ReferenceTarget* r, TimeValue tm, bool names) : t(tm) {
  if (!r) return; MSTR cn; r->GetClassName(cn MX_EN); cls = cn.data(); Class_ID c = r->ClassID(); missing = c.PartA() == 0xffffffff || cls.rfind(L"Missing", 0) == 0;
  // 플러그인이 없는 객체(Missing)는 NumParamBlocks()가 0이라서 참조 목록에서도 찾는다
  std::vector<IParamBlock2*> pbs; auto add = [&](IParamBlock2* q) { if (q && std::find(pbs.begin(), pbs.end(), q) == pbs.end()) pbs.push_back(q); };
  for (int b = 0; b < r->NumParamBlocks(); b++) add(r->GetParamBlock(b));
  for (int b = 0; b < r->NumRefs(); b++) { RefTargetHandle q = r->GetReference(b); if (q && q->ClassID() == Class_ID(PARAMETER_BLOCK2_CLASS_ID, 0)) add((IParamBlock2*)q); }
  for (IParamBlock2* pb : pbs) {
    for (int i = 0; i < pb->NumParams(); i++) { ParamID id = pb->IndextoID(i); E e{pb, id, (int)pb->GetParameterType(id)}; byId.insert({(int)id, e}); if (names && pb->GetDesc()) { ParamDef& d = pb->GetParamDef(id); if (d.int_name) byName.insert({low(d.int_name), e}); } } } }
const Props::E* Props::find(const wchar_t* n) const { auto i = byName.find(low(n)); return i == byName.end() ? nullptr : &i->second; }
const Props::E* Props::find(int id) const { auto i = byId.find(id); return i == byId.end() ? nullptr : &i->second; }
static int bt(int ty) { return (int)base_type((ParamType2)ty); }
static bool tab(int ty) { return is_tab((ParamType2)ty) != 0; }
int Props::count(const E* e) const { return !e ? 0 : tab(e->type) ? e->pb->Count(e->id) : 1; }
// ---------------------------------------------------------------- 렌더 색공간 ↔ 엔진의 선형 sRGB
static thread_local int t_eng = 0; struct CsMat { wstr key; bool id = true; Point3 to[3], from[3]; }; static CsMat g_cs; static std::mutex g_csM;
static CsMat csNow() {
  CsMat z;
#if MAX_PRODUCT_YEAR_NUMBER >= 2024
  try { namespace CM = MaxSDK::ColorManagement; auto* cm = CM::IColorPipelineMgr::GetInstance(); auto* st = cm ? cm->Settings() : nullptr; if (!st || !st->IsOCIOBased()) return z; MSTR a = st->GetParameterColorSpaceName(), b; if (!a.Length()) a = st->GetCurrentRenderingColorSpace();
#if MAX_PRODUCT_YEAR_NUMBER >= 2025
    b = st->GetLinearSRGBColorSpaceName();
#endif
    if (!b.Length()) for (auto q : {L"scene-linear Rec.709-sRGB", L"Linear Rec.709 (sRGB)", L"Utility - Linear - sRGB", L"lin_srgb", L"Linear sRGB"}) if (cm->GetPipeline(a, MSTR(q))) { b = q; break; }
    z.key = wstr(a.data() ? a.data() : L"") + L"|" + (b.data() ? b.data() : L"");
    std::lock_guard<std::mutex> g(g_csM); if (g_cs.key == z.key) return g_cs;
    if (a.Length() && b.Length()) { auto mk = [&](const MSTR& x, const MSTR& y, Point3* o) { auto pl = cm->GetPipeline(x, y); auto cv = pl ? pl->GetColorConverter<BMM_Color_fl, BMM_Color_fl>() : nullptr; if (!cv) return false; BMM_Color_fl i[3] = {{1, 0, 0, 1}, {0, 1, 0, 1}, {0, 0, 1, 1}}, q[3]; cv->ConvertImage(i, q, 3, 1); for (int k = 0; k < 3; k++) { o[k] = Point3(q[k].r, q[k].g, q[k].b); if (!std::isfinite(o[k].x + o[k].y + o[k].z)) return false; } return true; }; z.id = !(mk(a, b, z.to) && mk(b, a, z.from)); }
    g_cs = z; } catch (...) { z.id = true; }
#endif
  return z; }
static thread_local CsMat t_cs; EngCol::EngCol() { if (!t_eng++) t_cs = csNow(); } EngCol::~EngCol() { t_eng--; }
static Color csMul(const Point3* m, Color c) { float top = std::max(1.f, std::max(c.r, std::max(c.g, c.b))); Point3 p = m[0] * c.r + m[1] * c.g + m[2] * c.b; auto f = [&](float v) { return std::max(0.f, std::min(top, v)); }; return Color(f(p.x), f(p.y), f(p.z)); } // sRGB로 나타낼 수 없는 색은 3ds Max의 색 칸처럼 잘라 낸다
std::function<void(BMM_Color_fl*, int)> engFile(Bitmap* b, bool hdr) { // 색상 관리를 쓰면 3ds Max가 그림을 파일의 색공간 그대로 준다. 엔진의 선형 sRGB로 바꾸는 함수를 만든다
#if MAX_PRODUCT_YEAR_NUMBER >= 2024
  if (hdr || !b || csNow().key.empty()) return nullptr; // HDR은 3ds Max가 규칙만으로 ACEScg라고 보지만 실제 파일은 대개 sRGB 계열이라 값을 그대로 쓴다
  return [](BMM_Color_fl* p, int n) { auto d = [](float v) { return v <= .04045f ? v / 12.92f : powf((v + .055f) / 1.055f, 2.4f); }; for (int i = 0; i < n; i++) { p[i].r = d(p[i].r); p[i].g = d(p[i].g); p[i].b = d(p[i].b); } };
#else
  (void)b; (void)hdr; return nullptr;
#endif
}
Color engCol(Color c) { return t_eng && !t_cs.id ? csMul(t_cs.to, c) : c; }
Color kelCol(float k) { Color c = kelvinColor(k); if (t_eng) return c; CsMat z = csNow(); return z.id ? c : csMul(z.from, c); }
float Props::fAt(const E* e, int i, float d) const {
  if (!e || (tab(e->type) && i >= e->pb->Count(e->id))) return d;
  switch (bt(e->type)) {
    case TYPE_FLOAT: case TYPE_ANGLE: case TYPE_WORLD: case TYPE_PCNT_FRAC: case TYPE_COLOR_CHANNEL: return e->pb->GetFloat(e->id, t, i);
    case TYPE_INT: case TYPE_BOOL: case TYPE_RADIOBTN_INDEX: case TYPE_INDEX: case TYPE_TIMEVALUE: return (float)e->pb->GetInt(e->id, t, i);
    case TYPE_RGBA: case TYPE_POINT3: case TYPE_FRGBA: { Color q = c(e, Color(d, d, d)); return (q.r + q.g + q.b) / 3; }
    default: return d; } }
float Props::f(const E* e, float d) const { return fAt(e, 0, d); }
Color Props::c(const E* e, Color d) const {
  if (!e) return d;
  switch (bt(e->type)) {
    case TYPE_RGBA: return engCol(e->pb->GetColor(e->id, t));
    case TYPE_FRGBA: { AColor a = e->pb->GetAColor(e->id, t); return engCol(Color(a.r, a.g, a.b)); }
    case TYPE_POINT3: case TYPE_HSV: { Point3 p = e->pb->GetPoint3(e->id, t); return Color(p.x, p.y, p.z); }
    case TYPE_POINT4: { Point4 p = e->pb->GetPoint4(e->id, t); return Color(p.x, p.y, p.z); }
    case TYPE_FLOAT: case TYPE_PCNT_FRAC: case TYPE_WORLD: { float v = e->pb->GetFloat(e->id, t); return Color(v, v, v); }
    default: return d; } }
ReferenceTarget* Props::ref(const E* e, int i) const {
  if (!e || (tab(e->type) && i >= e->pb->Count(e->id))) return nullptr;
  switch (bt(e->type)) { case TYPE_MTL: return e->pb->GetMtl(e->id, t, i); case TYPE_TEXMAP: return e->pb->GetTexmap(e->id, t, i); case TYPE_REFTARG: return e->pb->GetReferenceTarget(e->id, t, i); case TYPE_INODE: return e->pb->GetINode(e->id, t, i); default: return nullptr; } }
Texmap* Props::tex(const E* e) const { auto r = ref(e); return r && r->SuperClassID() == TEXMAP_CLASS_ID ? (Texmap*)r : nullptr; }
wstr Props::s(const E* e) const {
  if (!e) return L""; int ty = bt(e->type);
  if (ty == TYPE_FILENAME) { auto a = e->pb->GetAssetUser(e->id, t); MSTR p; if (a.GetFullFilePath(p) && p.length()) return p.data(); return a.GetFileName().data(); }
  if (ty == TYPE_STRING) { const MCHAR* q = e->pb->GetStr(e->id, t); return q ? q : L""; }
  return L""; }

bool isCorona(const Props& p) { return p.missing || p.cls.rfind(L"Corona", 0) == 0; }
static void sig(const Props& p, int& first, int& ty, int& n) {
  first = ty = -1; n = 0; if (p.byId.empty()) return; IParamBlock2* pb = nullptr; for (auto& e : p.byId) if (!pb || e.second.pb->ID() < pb->ID()) pb = e.second.pb;
  n = pb->NumParams(); if (n) { first = pb->IndextoID(0); ty = pb->GetParameterType((ParamID)first); } }
CorTex coronaTex(const Props& p) {
  if (!isCorona(p)) return CT_NONE; int f, ty, n; sig(p, f, ty, n);
  if (!p.missing) {
    wstr c = low(p.cls); static const struct { const wchar_t* k; CorTex v; } m[] = {{L"coronabitmap", CT_BITMAP}, {L"coronacolorcorrect", CT_CC}, {L"coronanormal", CT_NORMAL}, {L"coronacolor", CT_COLOR}, {L"coronamix", CT_MIX}, {L"coronaao", CT_AO}, {L"coronatriplanar", CT_TRI}, {L"coronauvwrandom", CT_RAND}, {L"coronamultimap", CT_MULTI}, {L"coronatile", CT_TILE}, {L"coronawire", CT_WIRE}, {L"coronasky", CT_SKY}};
    for (auto& q : m) if (c.rfind(q.k, 0) == 0) return q.v; }
  // 저장한 Corona 버전마다 값의 순서가 달라서 번호와 형식의 구성으로 구별한다
  auto is = [&](int id, int k) { auto e = p.find(id); return e && e->type == k; };
  if (is(101, TYPE_FILENAME)) return CT_BITMAP; if (is(100, TYPE_TEXMAP) && is(101, TYPE_BOOL) && is(103, TYPE_FLOAT)) return CT_CC; if (is(500, TYPE_TEXMAP)) return CT_NORMAL; if (is(50, TYPE_INT) && is(52, TYPE_RGBA)) return CT_COLOR; if (is(200, TYPE_INT) && is(206, TYPE_TEXMAP)) return CT_MIX;
  if (is(0, TYPE_RGBA) && is(10, TYPE_TEXMAP)) return CT_AO; if (is(101, TYPE_BOOL) && is(102, TYPE_TEXMAP)) return CT_TRI; if (is(101, TYPE_INT) && p.has(117)) return CT_RAND; if (p.has(699) && p.has(702)) return CT_MULTI; if (p.has(727) && p.has(705)) return CT_TILE; if (is(1, TYPE_RGBA) && is(2, TYPE_RGBA)) return CT_WIRE; (void)f; (void)ty; (void)n; return CT_NONE; }
// ---- Corona 렌더 설정의 Scene Environment. 1057: 출처(0 3ds Max 환경 칸, 1 맵 하나, 2 여러 맵), 1001: 맵, 1002·1003·1008·1012: 따로 정한 맵(반사, 굴절 등). 실제 장면 38개에서 확인한 번호다
static bool rendEnv(Renderer* r, TimeValue t, CorEnv& e) {
  if (!r) return false; Props p(r, t); if (!isCorona(p)) return false; auto a = p.find(1001), b = p.find(1057), c = p.find(1003); if (!a || !b || !c || (int)base_type((ParamType2)a->type) != TYPE_TEXMAP || (int)base_type((ParamType2)c->type) != TYPE_TEXMAP || (int)base_type((ParamType2)b->type) != TYPE_INT) return false;
  e.scene = true; int s = p.I(1057); for (int i : {1002, 1003, 1008, 1012}) e.extra |= p.T(i) != nullptr; if (s == 1) e.map = p.T(1001);
  if (s == 2) { auto m = p.find(1112), k = p.find(1113); for (int i = 0; i < p.count(m); i++) if (auto* q = p.ref(m, i)) { if (e.map) { e.many = true; break; } if (q->SuperClassID() != TEXMAP_CLASS_ID) continue; e.map = (Texmap*)q; Point3 v(1, 1, 1); Interval iv = FOREVER; int y = k ? (int)base_type((ParamType2)k->type) : 0; if (k && i < p.count(k) && (y == TYPE_RGBA || y == TYPE_POINT3)) k->pb->GetValue(k->id, t, v, iv, i); e.color = Color(v.x, v.y, v.z); } }
  e.own = s != 0; return true; }
struct CorHeld { SingleRefMaker map, was; CorEnv e; bool on = false, used = false; }; static CorHeld* g_held = nullptr; // was: 그때 3ds Max 환경 칸에 있던 맵
static Texmap* maxEnv() { Interface* ip = GetCOREInterface(); return ip->GetUseEnvironmentMap() ? ip->GetEnvironmentMap() : nullptr; }
void coronaKeep(bool on) {
  theHold.Suspend(); if (!on) { if (g_held) { g_held->map.SetRef(nullptr); g_held->was.SetRef(nullptr); g_held->on = false; } }
  else { Interface* ip = GetCOREInterface(); CorEnv e; if (rendEnv(ip->GetProductionRenderer(false) /* 없으면 만들지 않는다. 만들면 바뀜 알림이 다시 온다 */, ip->GetTime(), e)) { if (!g_held) g_held = new CorHeld; g_held->map.SetRef(e.map); g_held->was.SetRef(maxEnv()); g_held->e = e; g_held->on = true; g_held->used = false; } }
  theHold.Resume(); }
void coronaUsed() { if (g_held) g_held->used = true; }
bool coronaEnv(TimeValue t, CorEnv& e) {
  e = CorEnv(); if (rendEnv(GetCOREInterface()->GetProductionRenderer(false) /* 없으면 만들지 않는다. 만들면 바뀜 알림이 다시 온다 */, t, e)) return e.own; if (!g_held || !g_held->on) return false;
  e = g_held->e; e.map = (Texmap*)g_held->map.GetRef(); if (g_held->was.GetRef() != maxEnv()) e.own = false; /* 그 뒤로 사용자가 환경을 새로 정했다 */ if (!e.own) e.map = nullptr; return e.own; }
Texmap* coronaOr(Texmap* m, TimeValue t) { if (!g_held || !g_held->on || g_held->used) return m; CorEnv e; return coronaEnv(t, e) && e.map ? e.map : m; }
CorObj coronaObj(const Props& p, SClass_ID sc) {
  if (!isCorona(p)) return CO_NONE; int f, ty, n; sig(p, f, ty, n);
  if (sc == LIGHT_CLASS_ID) { if (p.cls == L"CoronaLight" || (p.missing && p.has(130) && p.has(131) && p.has(133))) return CO_LIGHT; if (f == 100 || p.cls == L"CoronaSun") return CO_SUN; return CO_NONE; }
  if (sc == CAMERA_CLASS_ID) return p.has(11) && p.has(13) ? CO_CAMERA : CO_NONE;
  if ((f == 0 && ty == TYPE_FILENAME) || p.cls == L"CoronaProxy") return CO_PROXY; if (p.cls == L"CoronaDecal" || (p.missing && f == 100 && n == 27)) return CO_DECAL; return CO_NONE; }

// ---------------------------------------------------------------- 법선 맵 벗기기
static bool isCid(Animatable* a, unsigned long x, unsigned long y) { return a && a->ClassID() == Class_ID(x, y); }
Texmap* stripNormal(Texmap* t, TimeValue tm, float& amt, bool& fr, bool& fg, Texmap*& bump, float& bAmt) {
  if (!t) return nullptr; Props p(t, tm);
  if (coronaTex(p) == CT_NORMAL) { amt = p.F(501, 1); fr = p.I(503) != 0; fg = p.I(504) != 0; if (p.I(509, 0)) { bump = p.T(507); bAmt = p.F(508, 1); } return p.T(500); }
  if (isCid(t, 1912237649, 1912962095)) { amt = p.F(L"normal_map_multiplier", 1); fr = p.I(L"flip_red") != 0; fg = p.I(L"flip_green") != 0; bump = p.T(L"bump_map"); bAmt = p.F(L"bump_map_multiplier", 1); return p.T(L"normal_map"); }
  if (p.has(L"normal_map") && p.has(L"bump_map")) { // 3ds Max의 Normal Bump
    amt = p.F(L"mult_spin", 1); fr = p.I(L"flipred") != 0; fg = p.I(L"flipgreen") != 0; bump = p.I(L"map2on", 1) ? p.T(L"bump_map") : nullptr; bAmt = p.F(L"bump_spin", 1); return p.I(L"map1on", 1) ? p.T(L"normal_map") : nullptr; }
  return nullptr; }
static void setBump(XMtl& x, Texmap* t, TimeValue tm, float mm) { // 요철 칸에 법선 맵이 들어 있으면 나눠 담는다
  if (!t) return; float a = 1, b = 1; bool fr = false, fg = false; Texmap* bm = nullptr; Texmap* n = stripNormal(t, tm, a, fr, fg, bm, b);
  if (n || bm) { if (n) { x.normal = n; x.normalAmt = a; x.flipR = fr; x.flipG = fg; } if (bm) { x.bump = bm; x.bumpAmt = b * mm; } } else { x.bump = t; x.bumpAmt = mm; } }
static const float kRel = .01f; // V-Ray 범프 100 = 텍스처 한 장 크기의 1%(V-Ray 7로 기울기를 잰 값. 물체 크기, 반복 수, 그림 해상도와 상관없다)
// 요철 칸의 맵에 따라 V-Ray와 3ds Max의 세기 단위가 다르다(V-Ray 7로 기울기를 잰 값). 그림은 위의 값, 그라디언트는 한 장 크기 그대로, 물체 공간의 노이즈와 연기 무늬는 무늬 한 칸의 크기이고 흰 곳이 들어간다
static float bumpUnit(Texmap* t, int d = 0) {
  if (!t || d > 8) return 0; const Class_ID c = t->ClassID(); if (c == Class_ID(NOISE_CLASS_ID, 0) || c == Class_ID(SMOKE_CLASS_ID, 0) || c == SKYNOISE_CID || c == SKYSMOKE_CID) return -1; if (c == Class_ID(GRADIENT_CLASS_ID, 0) || c == SKYGRAD_CID) return 1; MSTR cn; t->GetClassName(cn MX_EN); if (!_tcsncmp(cn.data(), _T("Gradient"), 8)) return 1;
  for (int i = 0; i < t->NumSubTexmaps(); i++) if (t->SubTexmapOn(i)) if (float u = bumpUnit(t->GetSubTexmap(i), d + 1)) return u; return kRel; }
static void relBump(XMtl& x, Texmap* t, TimeValue tm, float k) { setBump(x, t, tm, k); if (x.bump) { x.bumpAmt *= bumpUnit(x.bump); x.bumpRel = true; } }
static void setBumpV(XMtl& x, Texmap* t, TimeValue tm, float k) { relBump(x, t, tm, k); if (x.normal && t->ClassID() == Class_ID(1912237649, 1912962095)) x.normalAmt *= k; }
static void vrayDisp(const Props& p, float& amt, bool& rel) { amt = 1; rel = false; Renderer* r = GetCOREInterface()->GetRenderer(RS_Production); if (!r) return; Props q(r, p.t); if (q.has(L"displacement_amount")) { amt = q.F(L"displacement_amount", 1); rel = q.I(L"displacement_relative") != 0; } }
static float useSize(Mtl* m, TimeValue t) { // 이 재질을 쓰는 첫 물체의 상자 대각선
  struct E : DependentEnumProc { INode* n = nullptr; int proc(ReferenceMaker* r) override { if (r->SuperClassID() == BASENODE_CLASS_ID && ((INode*)r)->GetObjectRef()) { n = (INode*)r; return DEP_ENUM_HALT; } return DEP_ENUM_CONTINUE; } } e; m->DoEnumDependents(&e); if (!e.n) return 0;
  ObjectState os = e.n->EvalWorldState(t); Box3 b; if (!os.obj) return 0; os.obj->GetDeformBBox(t, b); return b.IsEmpty() ? 0 : Length(b.Width()); }
static void setDisp(XMtl& x, Texmap* t, float lo, float hi) { if (!t || fabsf(hi - lo) < 1e-9f) return; x.disp = t; x.dispAmt = (hi - lo) * mmPerUnit(); x.dispMid = -lo / (hi - lo); } // 검은색이 lo, 흰색이 hi(장면 단위)만큼 움직인다
static float pct(float a) { return a > 1.0001f ? std::min(a / 100.f, 1.f) : a; }
static XP xcol(Color c, float mul, Texmap* t, float amt) { XP p(c * mul); p.t = t; p.amt = amt; return p; }
static Color clampC(Color c) { return Color(std::min(c.r, 1.f), std::min(c.g, 1.f), std::min(c.b, 1.f)); }
static float mxc(Color c) { return std::max(c.r, std::max(c.g, c.b)); }
Color kelvinColor(float k) { // 검은 물체 색(밝기 1로 맞춤)
  k = std::max(1000.f, std::min(20000.f, k)) / 100;
  float r = k <= 66 ? 255 : 329.698727f * powf(k - 60, -.1332047592f), g = k <= 66 ? 99.4708025861f * logf(k) - 161.1195681661f : 288.1221695283f * powf(k - 60, -.0755148492f), b = k >= 66 ? 255 : k <= 19 ? 0 : 138.5177312231f * logf(k - 10) - 305.0447927307f;
  auto q = [](float v) { v = std::max(0.f, std::min(255.f, v)) / 255; return v <= .04045f ? v / 12.92f : powf((v + .055f) / 1.055f, 2.4f); };
  Color c(q(r), q(g), q(b)); float y = .2126f * c.r + .7152f * c.g + .0722f * c.b; return c / std::max(y, 1e-3f); }

// ---------------------------------------------------------------- Corona 재질
static void corPhysical(const Props& p, XMtl& x) {
  auto mp = [&](int m, int on) -> Texmap* { return p.I(on, 1) ? p.T(m) : nullptr; }; bool metal = p.I(111) == 1, gl = p.I(421) == 1;
  auto rg = [&](int v, Texmap* t, float a) { XP q(gl ? 1 - p.F(v, .5f) : p.F(v, .5f)); q.t = t; q.amt = a; q.inv = gl; return q; };
  x.base = xcol(p.C(101, Color(.5f, .5f, .5f)), p.F(102, 1), mp(103, 104), pct(p.F(105, 1))); x.metal = XP(metal ? 1.f : 0.f); x.rough = rg(131, mp(132, 133), pct(p.F(134, 1)));
  x.opacity = xcol(p.C(121, Color(1, 1, 1)), p.F(122, 1), mp(123, 124), 1); x.aniso = XP(p.F(141)); x.aniso.t = p.T(142); x.anisoRot = XP(fmodf(p.F(151), 360) / 360); if (p.has(161)) x.edge = p.C(161, Color(1, 1, 1)); x.ior = p.F(171, 1.5f);
  if (!metal) {
    x.trans = XP(p.F(191)); x.trans.t = mp(192, 193); x.trans.amt = pct(p.F(194, 1)); x.thin = p.I(203) != 0; if ((x.trans.mx() > 0 || x.trans.t) && x.thin) x.transColor = x.base; // 속이 찬 유리의 색은 부피 흡수로만 낸다(base 색으로 물들이면 회색 유리가 된다)
    if (p.F(281) > 0) { x.absorb = p.C(261, Color(1, 1, 1)); x.absorbDist = p.F(281); }
    x.transl = XP(p.F(371)); x.transl.t = p.T(372); x.translColor = xcol(p.C(375, Color(.5f, .5f, .5f)), 1, p.T(376), 1);
    float s = p.F(291); if (s > 0 && !x.base.t) { Color c = p.C(311, Color(1, 1, 1)); for (int i = 0; i < 3; i++) x.base.v[i] += (c[i] - x.base.v[i]) * std::min(1.f, s); } }
  x.coat = XP(p.F(211)); x.coat.t = p.T(212); x.coatIor = p.F(221, 1.5f); x.coatRough = p.has(231) ? rg(231, p.T(232), 1) : XP(.05f);
  x.sheen = xcol(p.C(245, Color(1, 1, 1)), p.F(241), p.F(241) > 0 ? p.T(246) : nullptr, 1); x.sheenRough = gl ? 1 - p.F(251, .5f) : p.F(251, .5f);
  x.emissionMul = p.F(332, 0); x.emission = x.emissionMul > 0 ? xcol(p.C(331, Color(0, 0, 0)), 1, p.T(333), 1) : XP(0.f);
  if (p.I(352, 1)) setBump(x, p.T(351), p.t, p.F(353, 1));
  if (p.I(326, 1)) setDisp(x, p.T(325), p.F(321), p.F(322)); }
static void legacyMix(XMtl& x, Color diff, Texmap* dt, Color refl, Texmap* rt, float ior, bool fres) { // 확산+반사 방식 → 금속/비금속 방식
  float r = std::min(1.f, mxc(refl));
  if (!fres || ior > 10) {
    float d = mxc(diff), m = r * (dt || d > .02f ? r : 1.f); if (r > .02f && !dt && d <= .02f) m = 1; x.metal = XP(m); Color b; for (int i = 0; i < 3; i++) b[i] = refl[i] * m + diff[i] * (1 - m);
    x.base = XP(clampC(b)); x.base.t = m > .5f ? rt : dt; x.spec = XP(m > .5f ? 1.f : r); x.ior = 1.5f; }
  else {
    x.base = XP(clampC(diff)); x.base.t = dt; x.spec = XP(clampC(refl)); x.spec.t = rt; x.ior = std::max(1.f, ior);
    if (ior > 3) { x.metal = XP(std::min(1.f, (ior - 3) / 5)); if (!dt && mxc(diff) < mxc(refl)) x.base = XP(clampC(refl)); x.ior = 1.5f; } } }
static void corLegacy(const Props& p, XMtl& x) {
  Color rc = p.C(102) * p.F(122, 1); legacyMix(x, p.C(101, Color(.5f, .5f, .5f)) * p.F(121, 1), p.T(141), rc, p.F(122, 1) > 0 ? p.T(142) : nullptr, p.F(182, 1.52f), true); x.base.amt = x.base.t ? pct(p.F(291, 1)) : 1;
  x.rough = XP(1 - p.F(180, .5f)); x.rough.t = p.T(143); x.rough.inv = true; x.rough.amt = pct(p.F(292, 1)); Color rf = p.C(103) * p.F(123, 0); x.trans = XP(std::min(1.f, mxc(rf)));
  if (x.trans.v[0] > 0) { x.trans.t = p.T(145); x.transColor = XP(rf / std::max(mxc(rf), 1e-4f)); if (mxc(rc) <= .01f) x.rough = XP(1 - p.F(181, 1)); x.ior = p.F(183, 1.52f); if (p.F(188) > 0) { x.absorb = p.C(190, Color(1, 1, 1)); x.absorbDist = p.F(188); } }
  x.thin = p.I(210) != 0; float tl = p.F(126); if (tl > 0) { x.transl = XP(tl); x.translColor = xcol(p.C(105, Color(.5f, .5f, .5f)), 1, p.T(146), 1); }
  x.opacity = XP(p.F(127, 1)); x.opacity.t = p.T(148); x.aniso = XP(p.F(194)); setBump(x, p.T(147), p.t, p.F(296, 1)); setDisp(x, p.T(154), p.F(207), p.F(208)); }
static MtlKind corona(const Props& p, XMtl& x) {
  int f, ty, n; sig(p, f, ty, n); auto is = [&](const wchar_t* k) { return p.cls == k; }; bool ms = p.missing;
  if (is(L"CoronaPhysicalMtl") || (ms && f == 101 && p.has(321) && p.has(421) && n > 130)) { corPhysical(p, x); return MK_CORONA; }
  if (is(L"CoronaHairMtl") || (ms && f == 101 && ty == TYPE_RGBA && n >= 55 && n < 80)) { x.base = XP(p.C(101, Color(.2f, .1f, .05f))); x.rough = XP(.35f); x.ior = p.F(107, 1.55f); if (mxc(p.C(101)) < .01f) x.base = XP(p.C(102)); return MK_CORONA; }
  if (is(L"CoronaSkinMtl") || (ms && f == 101 && ty == TYPE_RGBA && n >= 80 && n < 100)) { x.base = xcol(p.C(101, Color(.7f, .5f, .4f)), 1, p.T(124), 1); x.rough = XP(p.F(119, .45f)); x.ior = 1.4f; return MK_CORONA; }
  if (is(L"CoronaVolumeMtl") || (ms && p.has(202) && p.find(101) && p.find(101)->type == TYPE_WORLD)) { x.opacity = XP(0.f); x.base = XP(0.f); return MK_CORONA; }
  if (is(L"CoronaLegacyMtl") || is(L"CoronaMtl") || (ms && f == 101 && ty == TYPE_RGBA && p.has(183) && p.has(121))) { corLegacy(p, x); return MK_CORONA; }
  if (is(L"CoronaLightMtl") || (ms && p.has(110) && p.has(111) && p.has(161))) { x.base = XP(0.f); x.spec = XP(0.f); x.emission = xcol(p.C(113, Color(1, 1, 1)), 1, p.I(112, 1) ? p.T(111) : nullptr, 1); x.emissionMul = p.F(110, 1); x.opacity.t = p.T(150); x.thin = p.I(162) != 0; return MK_CORONA; }
  if (is(L"CoronaShadowCatcherMtl") || (ms && p.has(500))) { x.kind = 2; x.base = XP(.5f); x.spec = XP(0.f); x.rough = XP(1.f); return MK_CORONA; } // 그림자 받는 면 → BlackBoxMatte
  if (is(L"CoronaRaySwitchMtl") || (ms && p.has(1600))) { // 광선별 재질: 1603 카메라(직접), 1600 GI, 1601 반사, 1602 굴절
    x.kind = 1; x.sw[0] = p.M(1603); x.sw[1] = p.M(1600); x.sw[2] = p.M(1601); x.sw[3] = p.M(1602); if (!x.sw[0]) for (Mtl* q : x.sw) if (q) { x.sw[0] = q; break; } if (!x.sw[0]) { x.kind = 0; return MK_WRAP; } return MK_CORONA; }
  if (is(L"CoronaLayeredMtl") || (ms && p.has(1000))) {
    x.under = p.M(1000); auto m = p.find(1001), a = p.find(1002), k = p.find(1003), on = p.find(1004), ma = p.find(1006); int c = p.count(m);
    for (int i = 0; i < c; i++) { Mtl* q = (Mtl*)p.ref(m, i); if (!q || !p.fAt(on, i, 1)) continue; XP w(p.fAt(a, i, 1)); w.t = (Texmap*)p.ref(k, i); w.amt = pct(p.fAt(ma, i, 1)); if (w.v[0] <= 0 && !w.t) continue; x.lay.push_back({q, w}); }
    return MK_WRAP; }
  if (ms && f == 301) { x.base = xcol(p.C(301, Color(.5f, .5f, .5f)), 1, p.T(302), 1); x.rough = XP(.6f); return MK_CORONA; }
  return MK_UNKNOWN; }

// ---------------------------------------------------------------- V-Ray 재질
static void vrayMtl(Mtl* m, const Props& p, XMtl& x) {
  auto mp = [&](const wchar_t* n) { XP r; wstr k = wstr(L"texmap_") + n; if (p.I((k + L"_on").c_str(), 1)) { r.t = p.T(k.c_str()); r.amt = pct(p.F((k + L"_multiplier").c_str(), 100) / 100.f); } return r; };
  auto with = [&](XP v, const wchar_t* n) { XP q = mp(n); v.t = q.t; v.amt = q.t ? q.amt : 1; return v; };
  XP d = mp(L"diffuse"), r = mp(L"reflection"), mm = mp(L"metalness"); Color rc = p.C(L"reflection"); float ior = p.I(L"reflection_lockIOR", 1) ? p.F(L"refraction_ior", 1.6f) : p.F(L"reflection_ior", 1.6f); bool fr = p.I(L"reflection_fresnel", 1) != 0; float mt = p.F(L"reflection_metalness", 0);
  bool see = mxc(p.C(L"refraction")) > .001f || mp(L"refraction").t; // 굴절이 있으면 Fresnel을 꺼도 유리로 읽는다(금속으로 읽으면 불투명해진다)
  if (mt > 0 || mm.t) { x.base = XP(p.C(L"diffuse")); x.base.t = d.t; x.metal = XP(mt); x.metal.t = mm.t; x.spec = XP(1.f); x.ior = ior; } else legacyMix(x, p.C(L"diffuse"), d.t, rc, r.t, ior, fr || see);
  if (x.base.t) x.base.amt = x.base.t == d.t ? d.amt : r.amt; if (x.spec.t) x.spec.amt = r.amt;
  bool ur = p.I(L"brdf_useroughness") != 0; float g = p.F(L"reflection_glossiness", 1); x.rough = XP(ur ? g : 1 - g); XP gt = mp(L"reflectionGlossiness"); if (!gt.t) gt = mp(L"reflection_glossiness"); x.rough.t = gt.t; x.rough.amt = gt.t ? gt.amt : 1; x.rough.inv = !ur;
  if (mxc(rc) <= 0 && !r.t && mt <= 0 && !mm.t) x.spec = XP(0.f);
  Color rf = p.C(L"refraction"); XP rt = mp(L"refraction"); x.trans = XP(std::min(1.f, mxc(rf))); x.trans.t = rt.t; x.trans.amt = rt.t ? rt.amt : 1;
  if (x.trans.v[0] > 0 || rt.t) {
    if (mxc(rf) > 0) x.transColor = XP(rf / mxc(rf)); x.ior = p.F(L"refraction_ior", 1.6f); float rg = p.F(L"refraction_glossiness", 1); if (rg < .999f && x.rough.v[0] < 1 - rg) x.rough = XP(ur ? rg : 1 - rg);
    Color fog = p.C(L"refraction_fogColor", Color(1, 1, 1)); if (mxc(Color(1, 1, 1) - fog) > .001f) { x.absorb = fog; float dp = p.F(L"refraction_fogDepth", 0), mu = p.F(L"refraction_fogMult", 1); x.absorbDist = dp > 0 ? dp : mu > 0 ? 1 / mu : 0; if (p.I(L"refraction_fogUnitsScale_on", 0)) x.absorbDist *= 10 / mmPerUnit(); } } // 단위 맞춤을 켜면 깊이가 cm다
  x.thin = p.I(L"refraction_thinWalled") != 0; if (p.I(L"translucency_on") && x.trans.v[0] < .01f) { x.transl = XP(p.F(L"translucency_amount", 0)); x.translColor = with(XP(p.C(L"translucency_color", Color(1, 1, 1))), L"translucent"); if (x.transl.v[0] > 0) x.thin = true; }
  x.coat = with(XP(p.F(L"coat_amount", 0)), L"coat_amount"); x.coatRough = XP(ur ? p.F(L"coat_glossiness", 1) : 1 - p.F(L"coat_glossiness", 1)); x.coatIor = p.F(L"coat_ior", 1.6f); x.sheen = with(XP(p.C(L"sheen_color")), L"sheen_color"); x.sheenRough = 1 - p.F(L"sheen_glossiness", .8f);
  x.aniso = XP(p.F(L"anisotropy")); x.anisoRot = XP(p.F(L"anisotropy_rotation") / 360); XP si = mp(L"self_illumination"); Color sc = p.C(L"selfIllumination"); if (mxc(sc) > 0 || si.t) { x.emission = XP(sc); x.emission.t = si.t; x.emission.amt = si.t ? si.amt : 1; x.emissionMul = p.F(L"selfIllumination_multiplier", 1); }
  XP op = mp(L"opacity"); x.opacity = XP(1.f); x.opacity.t = op.t; x.opacity.amt = op.t ? op.amt : 1; if (p.I(L"texmap_bump_on", 1)) setBumpV(x, p.T(L"texmap_bump"), p.t, p.F(L"texmap_bump_multiplier", 30) / 100);
  if (p.I(L"texmap_displacement_on", 1)) if (Texmap* d = p.T(L"texmap_displacement")) { float a; bool rel; vrayDisp(p, a, rel); a *= p.F(L"texmap_displacement_multiplier", 100); if (rel) { float z = useSize(m, p.t); a *= z > 0 ? z * .1f : 0; } setDisp(x, d, 0, a); } }
static MtlKind vray(Mtl* m, const Props& p, XMtl& x) {
  auto is = [&](unsigned long a, unsigned long b) { return isCid(m, a, b); };
  if (is(935280431, 1882483036)) { vrayMtl(m, p, x); return MK_VRAY; }
  if (is(2093950526, 1062943161)) { x.base = XP(0.f); x.spec = XP(0.f); x.emission = xcol(p.C(L"color", Color(1, 1, 1)), 1, p.I(L"texmap_on", 1) ? p.T(L"texmap") : nullptr, 1); x.emissionMul = p.F(L"multiplier", 1); if (p.I(L"opacity_texmap_on", 1)) x.opacity.t = p.T(L"opacity_texmap"); x.thin = p.I(L"twoSided") != 0; return MK_VRAY; }
  if (is(1033896987, 256077361)) {
    x.under = p.M(L"baseMtl"); auto c = p.find(L"coatMtl"), b = p.find(L"Blend"), k = p.find(L"texmap_blend"), e = p.find(L"coatMtl_enable"), ka = p.find(L"texmap_blend_multiplier");
    for (int i = 0; i < p.count(c); i++) { Mtl* q = (Mtl*)p.ref(c, i); if (!q || !p.fAt(e, i, 1)) continue; XP w(.5f); if (b && bt(b->type) == TYPE_RGBA) w = XP(engCol(b->pb->GetColor(b->id, p.t, i))); w.t = (Texmap*)p.ref(k, i); w.amt = pct(p.fAt(ka, i, 100) / 100); x.lay.push_back({q, w}); }
    return MK_WRAP; }
  if (is(1617324138, 292756299)) {
    Mtl* f = p.M(L"frontMtl"); if (f && !isCid(f, 1617324138, 292756299)) { XMtl y; if (readMtl(f, p.t, y) > MK_WRAP) { x = y; x.thin = true; x.transl = XP(std::min(1.f, mxc(p.C(L"translucency", Color(.5f, .5f, .5f))))); x.transl.t = p.T(L"texmap_translucency"); x.translColor = y.base; return MK_VRAY; } }
    x.under = f; return MK_WRAP; }
  if (is(366087787, 1424103403)) { // VRayOverrideMtl → 광선별 재질
    auto on = [&](const wchar_t* k) { return p.I((wstr(k) + L"_on").c_str(), 1) ? p.M(k) : nullptr; }; x.under = p.M(L"baseMtl"); Mtl* g = on(L"giMtl"); if (!g) g = on(L"shadowMtl"); Mtl* rl = on(L"reflectMtl"); Mtl* rr = on(L"refractMtl");
    if (!g && !rl && !rr) return MK_WRAP; x.kind = 1; x.sw[0] = x.under; x.sw[1] = g; x.sw[2] = rl; x.sw[3] = rr; if (!x.sw[0]) for (Mtl* q : x.sw) if (q) { x.sw[0] = q; break; } x.under = nullptr; return MK_VRAY; }
  if (is(1083512799, 979322038)) { x.under = p.M(L"baseMtl"); if (!p.I(L"matteSurface")) return MK_WRAP; // VRayMtlWrapper의 Matte 면 → BlackBoxMatte
    XMtl y; Color c(.5f, .5f, .5f); if (x.under && readMtl(x.under, p.t, y) > MK_WRAP && !y.kind) c = Color(y.base.v[0], y.base.v[1], y.base.v[2]); x = XMtl(); x.kind = 2; x.base = XP(c); x.spec = XP(0.f); x.rough = XP(1.f); x.shadow = p.I(L"matte_shadows") ? std::min(1.f, std::max(0.f, 1 - mxc(p.C(L"matte_shadowColor")))) * std::min(1.f, p.F(L"matte_shadowBrightness", 1)) : 0.f; return MK_VRAY; }
  if (is(1125077754, 276184887)) { Mtl* b = p.M(L"base_mtl"); XMtl y; if (b && readMtl(b, p.t, y) > MK_WRAP) { x = y; setBumpV(x, p.T(L"bump_map"), p.t, p.F(L"Bump_Amount", 1)); return MK_VRAY; } x.under = b; return MK_WRAP; }
  if (p.cls.rfind(L"VRay", 0) == 0) {
    for (auto k : {L"basemtl", L"base_mtl", L"base_material", L"mtl"}) if ((x.under = p.M(k)) != nullptr) return MK_WRAP;
    if (isCid(m, 1059872682, 1962936508)) { // VRayFastSSS2: 반경 단위는 cm
      auto mp = [&](const wchar_t* k) -> Texmap* { return p.I((wstr(k) + L"_on").c_str(), 1) ? p.T(k) : nullptr; }; Color o = p.C(L"overall_color", Color(1, 1, 1)); x.base = XP(p.C(L"sub_surface_color", Color(.5f, .5f, .5f)) * o); x.base.t = mp(L"texmap_sss_color"); if (!x.base.t) x.base.t = mp(L"texmap_overall_color"); x.sss = XP(1 - std::min(1.f, p.F(L"diffuse_amount"))); x.sssR = std::max(.01f, p.F(L"scatter_radius", 1) * p.F(L"scale", 1) * 10); x.sssC = clampC(p.C(L"scatter_color", Color(1.f, .5f, .3f)));
      x.ior = p.F(L"ior", 1.3f); x.spec = XP(clampC(p.C(L"specular_color", Color(1, 1, 1)) * p.F(L"specular_amount", 1))); x.rough = XP(sqrtf(std::max(0.f, 1 - p.F(L"specular_glossiness", .6f)))); setBumpV(x, mp(L"texmap_bump"), p.t, p.F(L"texmap_bump_multiplier", 30) / 100); x.opacity.t = mp(L"texmap_opacity"); return MK_VRAY; }
    Color c(.5f, .5f, .5f); for (auto k : {L"diffuse", L"base_color", L"basecolor", L"color", L"overall_color", L"hair_color"}) if (p.has(k)) { c = p.C(k); break; }
    x.base = XP(c); for (auto k : {L"texmap_diffuse", L"diffuse_tex", L"base_map", L"texmap_base"}) if (Texmap* q = p.T(k)) { x.base.t = q; break; } x.rough = XP(.4f); return MK_VRAY; }
  return MK_UNKNOWN; }

// ---------------------------------------------------------------- 3ds Max 재질
static void physical(const Props& p, XMtl& x) {
  auto mp = [&](const wchar_t* n) -> Texmap* { return p.I((wstr(n) + L"_on").c_str(), 1) ? p.T(n) : nullptr; }; auto xp = [&](float v, const wchar_t* n) { XP q(v); q.t = mp(n); return q; };
  x.base = xcol(p.C(L"base_color", Color(.5f, .5f, .5f)), p.F(L"base_weight", 1), mp(L"base_color_map"), 1); bool inv = p.I(L"roughness_inv") != 0; float r = p.F(L"roughness", 0); x.rough = XP(inv ? 1 - r : r); x.rough.t = mp(L"roughness_map"); x.rough.inv = inv; x.metal = xp(p.F(L"metalness"), L"metalness_map");
  x.spec = XP(clampC(p.C(L"refl_color", Color(1, 1, 1)) * p.F(L"reflectivity", 1))); x.spec.t = mp(L"reflectivity_map"); x.ior = p.F(L"trans_ior", 1.52f);
  x.trans = xp(p.F(L"transparency"), L"transparency_map"); Color tc = p.C(L"trans_color", Color(1, 1, 1)); x.transColor = XP(tc); x.transColor.t = mp(L"trans_color_map"); float td = p.F(L"trans_depth"); if (td > 0) { x.transColor = XP(1.f); x.absorb = tc; x.absorbDist = td; }
  x.thin = p.I(L"thin_walled") != 0; if (x.thin) { x.transl = xp(p.F(L"scattering"), L"scattering_map"); x.translColor = XP(p.C(L"sss_color", Color(1, 1, 1))); x.translColor.t = mp(L"sss_color_map"); }
  else if (p.F(L"scattering") > 0 && p.F(L"sss_depth") > 0) { x.sss = xp(p.F(L"scattering"), L"scattering_map"); x.sssR = p.F(L"sss_depth") * p.F(L"sss_scale", 1) * mmPerUnit(); x.sssC = p.C(L"sss_scatter_color", Color(1.f, .35f, .2f)); if (p.F(L"scattering") > .5f) { x.base = XP(p.C(L"sss_color", Color(1, 1, 1))); x.base.t = mp(L"sss_color_map"); } }
  x.coat = xp(p.F(L"coating"), L"coat_map"); x.coatRough = XP(p.I(L"coat_roughness_inv") ? 1 - p.F(L"coat_roughness") : p.F(L"coat_roughness")); x.coatRough.t = mp(L"coat_rough_map"); x.coatIor = p.F(L"coat_ior", 1.52f);
  x.aniso = XP(fabsf(1 - p.F(L"anisotropy", 1))); x.anisoRot = XP(p.F(L"anisoangle"));
  Color ec = p.C(L"emit_color", Color(1, 1, 1)); float e = p.F(L"emission"); if (e > 0 && mxc(ec) > 0) { x.emission = XP(ec * (p.F(L"emit_kelvin") > 0 ? kelCol(p.F(L"emit_kelvin", 6500)) : Color(1, 1, 1))); x.emission.t = mp(L"emit_color_map"); x.emissionMul = e * p.F(L"emit_luminance", 1500) / 683; }
  x.opacity = XP(1.f); x.opacity.t = mp(L"cutout_map"); if (p.I(L"bump_map_on", 1)) { float k = p.F(L"bump_map_amt", .3f); relBump(x, p.T(L"bump_map"), p.t, k); } if (!x.bump && !x.normal) { x.bumpRel = false; x.bump = mp(L"displacement_map"); x.bumpAmt = p.F(L"displacement_map_amt", 1) * mmPerUnit(); } }
static void standard(Mtl* m, TimeValue t, XMtl& x) {
  StdMat2* s = (StdMat2*)m; auto mp = [&](int id, float& a) -> Texmap* { if (!s->MapEnabled(id)) return nullptr; a = s->GetTexmapAmt(id, t); return s->GetSubTexmap(id); };
  x.base = XP(engCol(s->GetDiffuse(t))); x.base.t = mp(ID_DI, x.base.amt); float ss = s->GetShinStr(t), gl = s->GetShininess(t); x.spec = XP(std::min(1.f, ss * 1.2f)); x.rough = XP(1 - std::min(.98f, powf(std::max(gl, 0.f), .7f))); if (ss <= .001f) { x.spec = XP(.3f); x.rough = XP(.7f); }
  float a = 1; Texmap* q = mp(ID_OP, a); x.opacity = XP(s->GetOpacity(t)); x.opacity.t = q; x.opacity.amt = q ? a : 1; if (Texmap* b = mp(ID_BU, a)) relBump(x, b, t, a);
  if (s->GetSelfIllumColorOn()) { Color si = engCol(s->GetSelfIllumColor(t)); if (mxc(si) > 0) x.emission = XP(si); } else { float si = s->GetSelfIllum(t); if (si > 0) x.emission = XP(engCol(s->GetDiffuse(t)) * si); }
  if (mp(ID_RL, a)) { x.metal = XP(std::min(1.f, a)); x.rough = XP(.05f); } }
MtlKind readMtl(Mtl* m, TimeValue t, XMtl& x) {
  x = XMtl(); if (!m) return MK_UNKNOWN; Class_ID c = m->ClassID(); if (c == SKYMTL_CID) { readSky(m->GetParamBlock(0), t, x); return MK_SKY; }
  if (c == SKYSWITCH_CID) { x.kind = 1; if (IParamBlock2* b = m->GetParamBlock(0)) for (int i = 0; i < 4; i++) x.sw[i] = b->GetMtl(SW_cameraMtl + i, t); return MK_SKY; }
  if (c == SKYMATTE_CID) { x.kind = 2; x.spec = XP(0.f); x.rough = XP(1.f); if (IParamBlock2* b = m->GetParamBlock(0)) { x.base = XP(engCol(b->GetColor(MT_color, t))); x.shadow = b->GetFloat(MT_shadowAmount, t); } return MK_SKY; }
  if (c == Class_ID(608, 0)) { Props q(m, t); x.kind = 2; x.base = XP(.5f); x.spec = XP(0.f); x.rough = XP(1.f); x.shadow = q.I(L"receiveshadows", 1) ? std::max(0.f, 1 - q.F(L"shadowBrightness", 0)) : 0.f; return MK_STD; } // 3ds Max Matte/Shadow
  if (c == MULTI_MATERIAL_CLASS_ID) return MK_MULTI;
  Props p(m, t); if (isCorona(p)) { MtlKind k = corona(p, x); if (k != MK_UNKNOWN) return k; } MtlKind k = vray(m, p, x); if (k != MK_UNKNOWN) return k;
  if (c == PHYSICALMATERIAL_CLASS_ID) { physical(p, x); return MK_STD; }
  if (c == Class_ID(MIXMAT_CLASS_ID, 0)) { x.under = m->GetSubMtl(0); if (m->GetSubMtl(1)) { XP w(p.F(L"mixamount", 0)); if (w.v[0] > 1) w = XP(w.v[0] / 100); w.t = p.I(L"maskenabled", 1) ? m->GetSubTexmap(0) : nullptr; x.lay.push_back({m->GetSubMtl(1), w}); } return MK_WRAP; }
  if (c == Class_ID(BAKE_SHELL_CLASS_ID, 0)) { x.under = m->GetSubMtl(p.I(L"rendermtlindex", 0) ? 1 : 0); if (!x.under) x.under = m->GetSubMtl(0); return MK_WRAP; }
  if (c == Class_ID(DMTL_CLASS_ID, 0)) { standard(m, t, x); return MK_STD; }
  if (c == Class_ID(DOUBLESIDED_CLASS_ID, 0)) { x.under = m->GetSubMtl(0); return MK_WRAP; }
  if (p.has(L"basecolor") || p.has(L"base_color_map")) { // PBR(금속 거칠기), glTF
    x.base = xcol(p.C(L"basecolor", Color(1, 1, 1)), 1, p.T(L"base_color_map"), 1); x.metal = XP(p.F(L"metalness")); x.metal.t = p.T(L"metalness_map"); x.rough = XP(p.F(L"roughness", .5f)); x.rough.t = p.T(L"roughness_map"); if (p.I(L"useglossiness") == 1) { x.rough.inv = true; x.rough.v[0] = 1 - x.rough.v[0]; }
    x.normal = p.T(L"norm_map"); x.normalAmt = p.F(L"bump_map_amt", 1); if (x.normal) { float a = 1, b = 1; bool r = false, g = false; Texmap* bm = nullptr; if (Texmap* n = stripNormal(x.normal, t, a, r, g, bm, b)) x.normal = n; } x.opacity.t = p.T(L"opacity_map"); x.emission.t = p.T(L"emit_color_map"); if (x.emission.t) x.emission.v[0] = 1; return MK_STD; }
  for (int i = 0; i < m->NumSubMtls(); i++) if (m->GetSubMtl(i)) { x.under = m->GetSubMtl(i); return MK_WRAP; }
  x.base = XP(engCol(m->GetDiffuse())); x.rough = XP(1 - std::min(.95f, m->GetShininess())); x.opacity = XP(1 - m->GetXParency());
  for (int i = 0; i < m->NumSubTexmaps(); i++) if (Texmap* q = m->GetSubTexmap(i)) { wstr s = low(m->GetSubTexmapSlotName(i MX_EN).data()); if (s.find(L"diff") != wstr::npos || s.find(L"base") != wstr::npos || s.find(L"color") != wstr::npos) { x.base.t = q; break; } }
  return MK_UNKNOWN; }
Mtl* unwrapMtl(Mtl* m, TimeValue t) { for (int i = 0; i < 8 && m; i++) { XMtl x; if (readMtl(m, t, x) != MK_WRAP || !x.lay.empty() || !x.under) return m; m = x.under; } return m; }

// ---------------------------------------------------------------- 조명
static Point3 axisZ(INode* n, TimeValue t) { return Normalize(n->GetObjTMAfterWSM(t).GetRow(2)); }
struct FlatView : public View { FlatView() { screenW = screenH = 640; worldToView.IdentityMatrix(); } Point2 ViewToScreen(Point3 p) override { return Point2(p.x, p.y); } };
void splineLines(INode* n, TimeValue t, std::vector<SplLine>& out) {
  ObjectState os = n->EvalWorldState(t); if (!os.obj || os.obj->SuperClassID() != SHAPE_CLASS_ID) return; ShapeObject* so = (ShapeObject*)os.obj; Matrix3 T = n->GetObjTMAfterWSM(t); PolyShape ps; so->MakePolyShape(t, ps, PSHAPE_BUILTIN_STEPS, FALSE);
  for (int i = 0; i < ps.numLines; i++) { PolyLine& L = ps.lines[i]; SplLine s; s.closed = L.IsClosed() != FALSE; for (int k = 0; k < L.numPts; k++) { Point3 q = L.pts[k].p * T; if (s.p.empty() || Length(q - s.p.back()) > 1e-6f) s.p.push_back(q); } if (s.closed && s.p.size() > 2 && Length(s.p.front() - s.p.back()) < 1e-6f) s.p.pop_back(); if (s.p.size() >= 2) out.push_back(std::move(s)); } }
static float meshArea(INode* n, TimeValue t) { // 물체 겉넓이(장면 단위²)
  ObjectState os = n->EvalWorldState(t); if (!os.obj || os.obj->SuperClassID() != GEOMOBJECT_CLASS_ID) return 0; FlatView fv; BOOL d = FALSE; Mesh* m = ((GeomObject*)os.obj)->GetRenderMesh(t, n, fv, d); if (!m) return 0; Matrix3 T = n->GetObjTMAfterWSM(t); double A = 0;
  for (int i = 0; i < m->numFaces; i++) { Point3 a = m->verts[m->faces[i].v[0]] * T, b = m->verts[m->faces[i].v[1]] * T, c = m->verts[m->faces[i].v[2]] * T; A += Length(CrossProd(b - a, c - a)) * .5; } if (d) m->DeleteThis(); return (float)A; }
static void areaM(const XLight& x, INode* n, TimeValue t, float& A, float& r) { // 실제 넓이(m²)와 같은 넓이 원의 반지름
  Matrix3 m = n->GetObjTMAfterWSM(t); float sx = Length(m.GetRow(0)), sy = Length(m.GetRow(1)), k = mmPerUnit() / 1000;
  if (x.mesh) { A = meshArea(x.mesh, t) * k * k; r = sqrtf(A / PI); } else if (!x.nodes.empty()) { A = 0; for (INode* q : x.nodes) A += meshArea(q, t) * k * k; r = sqrtf(A / PI); }
  else if (x.shape == XS_SPHERE) { r = x.w * .5f * sx * k; A = 4 * PI * r * r; } else if (x.shape == XS_DISK) { r = x.w * .5f * sx * k; A = PI * r * r; } else if (x.shape == XS_CYL) { r = x.w * .5f * sx * k; A = 2 * PI * r * x.h * sy * k; }
  else if (x.shape == XS_SPLINE) { r = x.w * .5f * k; A = 0; for (INode* q : x.splines) { std::vector<SplLine> ls; splineLines(q, t, ls); for (auto& L : ls) { double len = 0; for (size_t i = 1; i < L.p.size(); i++) len += Length(L.p[i] - L.p[i - 1]); if (L.closed && L.p.size() > 2) len += Length(L.p[0] - L.p.back()); A += (float)(2 * PI * r * len * k) + (!L.closed && x.caps ? 2 * PI * r * r : 0.f); } } } else { A = x.w * sx * x.h * sy * k * k; r = sqrtf(A / PI); }
  A = std::max(A, 1e-9f); r = std::max(r, 1e-5f); }
static Color byUnit(const XLight& x, INode* n, TimeValue t, Color c, int unit) { // 0 W/(sr·m²) 1 lm 2 cd 3 lx(1m) 4 cd/m² 5 W
  float A, r; areaM(x, n, t, A, r); const float q = 1 / 683.f;
  if (unit == 1) return c * (q / (PI * A * (x.twoSided && x.shape != XS_SPHERE ? 2 : 1))); if (unit == 2 || unit == 3) return c * (q / (PI * r * r)); if (unit == 4) return c * q; if (unit == 5) return c / (PI * A); return c; }
static Point3 sunPos(float lat, float lon, float tz, int mo, int d, float h, float north) { // 해의 방향(NOAA 간이식)
  static const int dm[] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334}; float n = (float)(dm[std::max(0, std::min(11, mo - 1))] + d);
  float g = 2 * PI / 365 * (n - 1 + (h - 12) / 24), eq = 229.18f * (.000075f + .001868f * cosf(g) - .032077f * sinf(g) - .014615f * cosf(2 * g) - .040849f * sinf(2 * g)), de = .006918f - .399912f * cosf(g) + .070257f * sinf(g) - .006758f * cosf(2 * g) + .000907f * sinf(2 * g);
  float ha = ((h * 60 + eq + 4 * lon - 60 * tz) / 4 - 180) * PI / 180, la = lat * PI / 180, e = -cosf(de) * sinf(ha), nn = sinf(de) * cosf(la) - cosf(de) * sinf(la) * cosf(ha), u = sinf(la) * sinf(de) + cosf(la) * cosf(de) * cosf(ha), a = -north * PI / 180;
  return Point3(e * cosf(a) - nn * sinf(a), e * sinf(a) + nn * cosf(a), u); }
static Point3 targetDir(INode* n, TimeValue t) { INode* g = n->GetTarget(); if (!g) return axisZ(n, t); Point3 d = n->GetObjTMAfterWSM(t).GetTrans() - g->GetObjTMAfterWSM(t).GetTrans(); return Length(d) > 1e-6f ? Normalize(d) : axisZ(n, t); }
static LightKind photometric(LightscapeLight* l, INode* n, TimeValue t, XLight& x) {
  Interval v; x.on = l->GetUseLight() != 0; int ty = l->Type(); Color col = Color(l->GetRGBFilter(t, v)) * (l->GetUseKelvin() ? kelCol(l->GetKelvin(t, v)) : Color(l->GetRGBColor(t, v)));
  float I = l->GetResultingIntensity(t, v), r = l->GetRadius(t, v), L = l->GetLength(t, v), W = l->GetWidth(t, v), mn = 20 / mmPerUnit(); x.visible = x.visRefl = x.visRefr = false;
  switch (ty) {
    case LightscapeLight::TARGET_AREA_TYPE: case LightscapeLight::AREA_TYPE: x.shape = XS_RECT; x.w = W; x.h = L; break;
    case LightscapeLight::TARGET_DISC_TYPE: case LightscapeLight::DISC_TYPE: x.shape = XS_DISK; x.w = 2 * r; break;
    case LightscapeLight::TARGET_LINEAR_TYPE: case LightscapeLight::LINEAR_TYPE: x.shape = XS_RECT; x.w = mn; x.h = L; break;
    case LightscapeLight::TARGET_CYLINDER_TYPE: case LightscapeLight::CYLINDER_TYPE: x.shape = XS_CYL; x.w = 2 * r; x.h = L; break;
    case LightscapeLight::TARGET_SPHERE_TYPE: case LightscapeLight::SPHERE_TYPE: x.shape = XS_SPHERE; x.w = 2 * r; break;
    default: x.shape = XS_SPHERE; x.w = mn * 2; }
  int d = l->GetDistribution(); x.L = byUnit(x, n, t, col * I, 2); if (d == LightscapeLight::SPOTLIGHT_DIST) { x.cone = l->GetFallsize(t, v); x.penumbra = std::max(0.f, (l->GetFallsize(t, v) - l->GetHotspot(t, v)) * .5f); }
  if (d == LightscapeLight::WEB_DIST) { x.ies = l->GetFullWebFileName(); x.iesMul = 0; } return LK_STD; }
// V-Ray의 해와 하늘은 우리 대기 계산과 색과 밝기가 다르다. V-Ray 7로 흰 바닥을 찍어 잰 값의 비(해의 높이 5, 15, 30, 50, 80도)
static const float kSunFix[6][5][3] = {{{0.98264f, 0.87346f, 0.98326f}, {1.61186f, 1.28023f, 1.25847f}, {1.85416f, 1.40675f, 1.36171f}, {1.89823f, 1.41556f, 1.37768f}, {1.92169f, 1.41641f, 1.37413f}}, {{0.65427f, 0.53595f, 0.56056f}, {1.40925f, 1.07944f, 1.00864f}, {1.73367f, 1.29125f, 1.21751f}, {1.81835f, 1.33886f, 1.27950f}, {1.85953f, 1.35732f, 1.29795f}}, {{0.42047f, 0.31526f, 0.30518f}, {1.22954f, 0.90617f, 0.80022f}, {1.61856f, 1.18188f, 1.08230f}, {1.75302f, 1.27569f, 1.19966f}, {1.80266f, 1.30296f, 1.22900f}}, {{0.17294f, 0.09799f, 0.04910f}, {0.97631f, 0.67101f, 0.53455f}, {1.43673f, 1.01157f, 0.87887f}, {1.64776f, 1.17713f, 1.07981f}, {1.70865f, 1.21530f, 1.12047f}}, {{0.00000f, 0.00000f, 0.00000f}, {0.76808f, 0.48768f, 0.34398f}, {1.26023f, 0.84991f, 0.69624f}, {1.57240f, 1.10693f, 0.99738f}, {1.62602f, 1.13848f, 1.02701f}}, {{0.71160f, 0.74574f, 1.00425f}, {1.24846f, 0.91315f, 0.77212f}, {1.59196f, 1.14231f, 0.99503f}, {1.71565f, 1.23257f, 1.10692f}, {1.76795f, 1.26183f, 1.12843f}}}; // 탁도 2, 2.5, 3, 4, 6(새 모델), 마지막은 예전 모델의 탁도 2.5. 해 주변의 밝은 하늘도 해에 넣었다
static const float kHaze[3][5][3] = {{{0.00603f, 0.00477f, 0.00418f}, {0.01346f, 0.01210f, 0.01235f}, {0.01972f, 0.01907f, 0.02211f}, {0.02371f, 0.02283f, 0.02636f}, {0.02642f, 0.02575f, 0.03021f}}, {{0.00647f, 0.00372f, 0.00159f}, {0.02245f, 0.01797f, 0.01296f}, {0.03738f, 0.03358f, 0.03050f}, {0.04689f, 0.04341f, 0.04160f}, {0.05810f, 0.05552f, 0.05591f}}, {{0.02249f, 0.02533f, 0.02562f}, {0.02603f, 0.03223f, 0.04048f}, {0.03089f, 0.04242f, 0.06470f}, {0.03114f, 0.04545f, 0.07448f}, {0.03697f, 0.05295f, 0.08466f}}}; // 우리 하늘에 고르게 더할 빛. 탁도 2.5, 6(새 모델), 예전 모델의 탁도 2.5
static const float kHazeK = 2.008f; // 위 표의 단위를 엔진의 빛 세기로 바꾸는 값
static Color fixAt(const float T[5][3], float el) { static const float A[5] = {5, 15, 30, 50, 80}; int i = 0; while (i < 3 && el > A[i + 1]) i++; float k = std::max(0.f, std::min(1.f, (el - A[i]) / (A[i + 1] - A[i]))); Color c; for (int j = 0; j < 3; j++) c[j] = T[i][j] + (T[i + 1][j] - T[i][j]) * k; return c; }
static float elev(Point3 d) { return asinf(std::max(-1.f, std::min(1.f, Normalize(d).z))) * 180 / PI; }
static Color sunFix(float el, float tb, int model) { static const float A[5] = {2, 2.5f, 3, 4, 6}; int i = 0; while (i < 3 && tb > A[i + 1]) i++; float k = std::max(0.f, std::min(1.f, (tb - A[i]) / (A[i + 1] - A[i]))); Color a = fixAt(kSunFix[i], el), b = fixAt(kSunFix[i + 1], el), c = a + (b - a) * k; if (model < 4) { Color o = fixAt(kSunFix[5], el), n = fixAt(kSunFix[1], el); for (int j = 0; j < 3; j++) c[j] *= o[j] / std::max(n[j], 1e-4f); } return c; }
float vraySky(Texmap* m, const XLight* sun, TimeValue t, Color& haze) { // VRaySky 맵의 밝기(우리 하늘의 몇 배)와, 하늘에 고르게 더할 빛
  haze = Color(0, 0, 0); if (!isCid(m, 1212681038, 1660902032)) return 1; Props p(m, t); float mul = p.F(L"sun_intensity_multiplier", 1), tb = p.F(L"sun_turbidity", 2.5f), el = 44.7f; int model = p.I(L"sky_model", 5); if (!p.I(L"manual_sun_node") && sun) { mul = sun->srcMul >= 0 ? sun->srcMul : sun->sunMul; tb = sun->turbidity; if (sun->skyModel >= 0) model = sun->skyModel; } if (sun) el = elev(sun->sunDir);
  float k = std::max(0.f, std::min(1.f, (tb - 2.5f) / 3.5f)); Color a = fixAt(kHaze[0], el), b = fixAt(kHaze[1], el); haze = a + (b - a) * k; if (model < 4) { Color o = fixAt(kHaze[2], el); for (int j = 0; j < 3; j++) haze[j] *= o[j] / std::max(a[j], 1e-5f); } haze *= kHazeK; return mul; }
static LightKind vrayLight(INode* n, Object* b, const Props& p, TimeValue t, XLight& x) {
  auto is = [&](unsigned long A, unsigned long B) { return isCid(b, A, B); }; auto col = [&] { return p.I(L"color_mode") ? kelCol(p.F(L"color_temperature", 6500)) : p.C(L"color", Color(1, 1, 1)); };
  if (is(1012233633, 1607860959)) {
    int s = p.I(L"type"); x.shape = s == 1 ? XS_DOME : s == 2 ? XS_SPHERE : s == 4 ? XS_DISK : XS_RECT; x.on = p.I(L"on", 1) != 0; if (s == 3) { auto q = p.ref(p.find(L"mesh_source")); x.mesh = q && q->SuperClassID() == BASENODE_CLASS_ID ? (INode*)q : nullptr; for (int i = 0; i < b->NumRefs() && !x.mesh && !x.meshObj; i++) { RefTargetHandle g = b->GetReference(i); if (g && g->SuperClassID() == GEOMOBJECT_CLASS_ID) x.meshObj = (Object*)g; } if (!x.mesh && !x.meshObj) return LK_NONE; } x.portal = p.I(L"skylightPortal") != 0; x.w = p.F(L"size0", 10) * 2; x.h = p.F(L"size1", 10) * 2;
    x.twoSided = p.I(L"DoubleSided") != 0; x.visible = !p.I(L"invisible"); x.visRefl = x.visRefr = p.I(L"affect_reflections", 1) != 0; x.hideSpec = true; static const int um[] = {0, 1, 4, 5, 0}; int u = std::max(0, std::min(4, p.I(L"normalizeColor"))); Color c = col() * p.F(L"multiplier", 30);
    x.L = x.shape == XS_DOME ? c : byUnit(x, n, t, c, um[u]) * (u == 0 ? 1.f : u == 1 ? (s == 2 || s == 3 ? 2.15f : 1.56f) : u == 2 && s == 4 ? 1.8f : 1.414f) /* V-Ray 7로 잰 단위별 밝기 */; if (p.I(L"texmap_on", 1)) x.tex = p.T(L"texmap"); if (x.shape == XS_DOME && p.I(L"texmap_locktodome", 0) == 1) x.texTurn = -1; /* V-Ray 7로 잰 값: 돔을 Z로 +92.6° 돌린 장면에서 맵은 -92.6°에 맞았다 */ x.directional = p.F(L"lightDistribution", 0); x.skyVisible = x.visible; return LK_VRAY; }
  if (is(1932264323, 2107193206)) { x.shape = XS_SUN; x.on = p.I(L"enabled", 1) != 0; x.sunMul = p.F(L"intensity_multiplier", 1); x.sunSize = p.F(L"size_multiplier", 1); x.sunTint = p.C(L"filter_Color", Color(1, 1, 1)); x.turbidity = p.F(L"turbidity", 2.5f); x.sunDir = targetDir(n, t); x.sunVisible = !p.I(L"invisible"); x.ground = p.C(L"ground_albedo", Color(.2f, .2f, .2f)); x.srcMul = x.sunMul; x.skyModel = p.I(L"sky_model", 5); { Color c = sunFix(elev(x.sunDir), x.turbidity, x.skyModel) * x.sunTint; x.ground = clampC(x.ground * c); float l = std::max(mxc(c), 1e-6f); x.sunTint = c / l; x.sunMul *= l; } return LK_VRAY; }
  if (is(783232775, 2126794545)) { x.shape = XS_SPHERE; x.w = 40 / mmPerUnit(); x.on = p.I(L"enabled", 1) != 0; x.ies = p.S(L"ies_file"); x.L = col(); float q = p.F(L"intensity_value", p.F(L"power", 0)); IesData d; x.iesMul = 1.4525f; /* 같은 cd에서 V-Ray가 우리보다 밝은 정도(실측) */ if (q > 0 && loadIes(findFile(x.ies), d)) { bool cd = p.I(L"intensity_type") != 0, ov = p.I(L"override_intensity") != 0; x.iesMul *= cd ? q * (ov ? d.lamp / d.lumens : 1) / d.peak : q / (ov ? d.lumens : d.lamp); } x.visible = x.visRefl = x.visRefr = false; return LK_VRAY; }
  return LK_NONE; }
LightKind readLight(INode* n, TimeValue t, XLight& x) {
  x = XLight(); Object* b = n->EvalWorldState(t).obj; if (!b) return LK_NONE; Class_ID c = b->ClassID(); Props p(b, t);
  if (c == SKYLIGHT_CID) {
    auto pb = b->GetParamBlock(0); auto f = [&](int i) { return pb->GetFloat(i, t); }; auto B = [&](int i) { return pb->GetInt(i, t) != 0; }; int s = pb->GetInt(SL_shape, t), u = pb->GetInt(SL_units, t); x.shape = s == 0 ? XS_RECT : s == 1 ? XS_DISK : s == 2 ? XS_SPHERE : s == 5 ? XS_CYL : s == 6 ? XS_SPLINE : XS_DOME; x.on = B(SL_enabled); x.w = f(SL_width); x.h = f(SL_height); if (s == 6) { x.w = f(SL_splineThick); x.caps = B(SL_splineCaps); for (int i = 0; i < pb->Count(SL_splines); i++) if (INode* q = pb->GetINode(SL_splines, t, i)) x.splines.push_back(q); if (x.splines.empty()) x.on = false; } x.twoSided = B(SL_twoSided); if (s == 4) { x.shape = XS_RECT; x.keepMtl = B(SL_keepMaterial); for (int i = 0; i < pb->Count(SL_nodes); i++) if (INode* q = pb->GetINode(SL_nodes, t, i)) x.nodes.push_back(q); if (x.nodes.empty()) x.on = false; }
    Color col = (pb->GetInt(SL_colorMode, t) ? kelCol(f(SL_kelvin)) : engCol(pb->GetColor(SL_color, t))) * f(SL_intensity); x.L = x.shape == XS_DOME ? (u ? col / 683.f : col) : byUnit(x, n, t, col, u); x.directional = f(SL_directional); x.cone = f(SL_cone); x.penumbra = f(SL_penumbra); x.visible = B(SL_visible); x.visRefl = B(SL_visibleReflect); x.visRefr = B(SL_visibleRefract); x.hideSpec = true; x.skyVisible = x.visible;
    x.group = pb->GetInt(SL_lightGroup, t) - 1; x.tex = pb->GetTexmap(SL_colorMap, t); const MCHAR* q = pb->GetStr(SL_iesFile, t); x.ies = q ? q : L""; x.iesMul = std::max(1e-6f, f(SL_iesBrightness)); if (s == 3) { x.bgMode = pb->GetInt(SL_bgMode, t); x.bgCol = engCol(pb->GetColor(SL_bgColor, t)); q = pb->GetStr(SL_bgHdri, t); x.bgHdri = q ? q : L""; x.bgRot = f(SL_bgRotation); x.bgEv = f(SL_bgExposure); x.bgMap = pb->GetTexmap(SL_bgMap, t); } return LK_SKY; }
  if (c == SKYSUN_CID) {
    auto pb = b->GetParamBlock(0); auto f = [&](int i) { return pb->GetFloat(i, t); }; auto I = [&](int i) { return pb->GetInt(i, t); }; x.shape = XS_SUN; x.on = I(SU_enabled) != 0; int m = I(SU_mode);
    if (m == 0) x.sunDir = axisZ(n, t); else if (m == 1) { float a = f(SU_azimuth) * PI / 180, e = f(SU_altitude) * PI / 180; x.sunDir = Point3(sinf(a) * cosf(e), cosf(a) * cosf(e), sinf(e)); } else x.sunDir = sunPos(f(SU_latitude), f(SU_longitude), f(SU_timezone), I(SU_month), I(SU_day), f(SU_hour), f(SU_north));
    x.sunMul = f(SU_sunMul); x.sunSize = f(SU_sunSize); x.sunTint = engCol(pb->GetColor(SU_sunColor, t)); x.skyMul = f(SU_skyMul); x.haze = engCol(pb->GetColor(SU_hazeColor, t)) * f(SU_haze); x.skyOn = x.skyMul > 0; x.turbidity = f(SU_turbidity); x.ground = engCol(pb->GetColor(SU_ground, t)); x.sunVisible = I(SU_sunVisible) != 0; x.skyVisible = I(SU_skyVisible) != 0; x.sunGroup = I(SU_sunGroup) - 1; x.skyGroup = I(SU_skyGroup) - 1; const MCHAR* q = pb->GetStr(SU_hdri, t); x.hdri = q ? q : L""; x.hdriRot = f(SU_hdriRotation); x.hdriSun = I(SU_hdriSun); x.hdEv = f(SU_hdriExposure); x.hdGamma = f(SU_hdriGamma); x.hdHue = f(SU_hdriHue); x.hdSat = f(SU_hdriSaturation); x.hdBlur = f(SU_hdriBlur); x.hdTint = engCol(pb->GetColor(SU_hdriTint, t)); x.bgMode = I(SU_bgMode); x.bgCol = engCol(pb->GetColor(SU_bgColor, t)); q = pb->GetStr(SU_bgHdri, t); x.bgHdri = q ? q : L""; x.bgRot = f(SU_bgRotation); x.bgEv = f(SU_bgExposure); x.bgMap = pb->GetTexmap(SU_bgMap, t); if (Texmap* hm = pb->GetTexmap(SU_hdriMap, t)) { float r = 0; wstr g = hdriFile(hm, t, &r); if (!g.empty()) { x.hdriMap = hm; x.hdri = g; x.hdriRot += r; } } /* 맵 칸이 파일 칸보다 먼저다 */ return LK_SKYSUN; }
  CorObj co = coronaObj(p, LIGHT_CLASS_ID);
  if (co == CO_LIGHT) {
    x.on = p.I(119, 1) != 0; int s = p.I(121, 1); x.shape = s == 0 ? XS_SPHERE : s == 2 ? XS_DISK : s == 3 ? XS_CYL : XS_RECT; float a = p.F(160, 10); x.w = s == 1 ? a : a * 2; x.h = p.F(161, 10); x.L = byUnit(x, n, t, p.C(130, Color(1, 1, 1)) * p.F(131, 1), p.I(132)); x.directional = p.F(162); x.tex = p.T(139); x.visible = p.I(129, 1) != 0; if (p.I(137, 0)) { x.ies = p.S(125); x.iesMul = 0; } return LK_CORONA; }
  if (co == CO_SUN) { x.shape = XS_SUN; x.on = p.I(100, 1) != 0; x.sunMul = p.F(101, 1); x.sunSize = p.F(104, 1); x.sunDir = targetDir(n, t); return LK_CORONA; }
  if (c == Class_ID(0x7bf61478, 0x522e4705)) { x.shape = XS_DOME; x.on = ((LightObject*)b)->GetUseLight() != 0; x.L = p.C(L"color", Color(1, 1, 1)) * p.F(L"multiplier", 1); if (p.I(L"sky_color_map_on", 0)) x.tex = p.T(L"sky_color_map"); return LK_STD; } // 3ds Max 기본 Skylight
  if (p.missing || b->SuperClassID() != LIGHT_CLASS_ID) return LK_NONE; /* 그룹 머리(Dummy) 같은 조명이 아닌 물체는 조명으로 읽지 않는다 */ LightKind vk = vrayLight(n, b, p, t, x); if (vk != LK_NONE) return vk; if (p.cls.rfind(L"VRay", 0) == 0) return LK_NONE;
  if (LightscapeLight* l = dynamic_cast<LightscapeLight*>(b)) return photometric(l, n, t, x);
  LightObject* lo = (LightObject*)b; LightState ls; Interval v = FOREVER; if (lo->EvalLightState(t, v, &ls) != REF_SUCCEED) return LK_NONE; x.on = ls.on != 0 && lo->GetUseLight(); x.visible = x.visRefl = x.visRefr = false; ls.color = engCol(ls.color); Color col = ls.color * ls.intens; if (ls.type == AMBIENT_LGT) return LK_NONE;
  if (ls.type == DIRECT_LGT) { x.shape = XS_SUN; x.sunDir = axisZ(n, t); x.sunTint = ls.color; x.sunMul = ls.intens * .02f; x.raySun = true; x.sunVisible = false; return LK_STD; } // 방향광은 해와 같은 평행광으로 바꾼다
  x.shape = XS_SPHERE; x.w = 60 / mmPerUnit(); float d = lo->GetTDist(t, v) > 1 ? lo->GetTDist(t, v) : 2000 / mmPerUnit(), dm = d * mmPerUnit() / 1000, A, r, k = 1; if (GenLight* gl = dynamic_cast<GenLight*>(lo)) { int dt = gl->GetDecayType(); float q = gl->GetDecayRadius(t, v) / d; if (dt && q > 0 && q < 1) k = dt == 2 ? q * q : q; } /* 감쇠(Decay)를 켠 조명은 시작 거리부터 어두워지므로 기준 거리에서 남는 밝기로 맞춘다 */ areaM(x, n, t, A, r); x.L = col * k * (PI * dm * dm) / (PI * r * r); if (ls.type == SPOT_LGT) { x.cone = ls.fallsize; x.penumbra = std::max(0.f, (ls.fallsize - ls.hotsize) * .5f); } return LK_STD; }

bool loadIes(const wstr& path, IesData& d) { // IESNA LM-63 유형 C
  std::ifstream f(path); if (!f) return false; std::string ln; std::vector<double> v; bool tilt = false;
  while (std::getline(f, ln)) { if (!tilt) { if (ln.rfind("TILT", 0) == 0) tilt = true; continue; } for (auto& c : ln) if (c == ',') c = ' '; const char* q = ln.c_str(); char* e; for (;;) { double x = strtod(q, &e); if (e == q) break; v.push_back(x); q = e; } }
  if (v.size() < 13) return false; int nv = (int)v[3], nh = (int)v[4]; double mul = v[2] * v[10]; if (nv < 2 || nh < 1 || nv > 2000 || nh > 2000 || v.size() < 13 + (size_t)nv + nh + (size_t)nv * nh) return false;
  const double *V = &v[13], *H = V + nv, *C = H + nh; double hm = H[nh - 1]; d.w = 181; d.h = nh == 1 ? 1 : 72; d.px.assign((size_t)d.w * d.h, 0); d.peak = 0;
  auto at = [&](double th, double ph) {
    if (nh == 1) ph = 0; else { ph = fmod(ph + 360, 360); if (hm <= 90.5) { if (ph > 180) ph = 360 - ph; if (ph > 90) ph = 180 - ph; } else if (hm <= 180.5 && ph > 180) ph = 360 - ph; }
    if (th < V[0] - 1e-6 || th > V[nv - 1] + 1e-6) return 0.0; int a = 0; while (a < nv - 2 && V[a + 1] < th) a++; double fa = (th - V[a]) / std::max(1e-9, V[a + 1] - V[a]); int b = 0; double fb = 0;
    if (nh > 1) { while (b < nh - 2 && H[b + 1] < ph) b++; fb = std::max(0.0, std::min(1.0, (ph - H[b]) / std::max(1e-9, H[b + 1] - H[b]))); }
    auto g = [&](int h, int k) { return C[(size_t)std::min(h, nh - 1) * nv + k]; }; return (g(b, a) * (1 - fa) + g(b, a + 1) * fa) * (1 - fb) + (g(b + 1, a) * (1 - fa) + g(b + 1, a + 1) * fa) * fb; };
  for (int y = 0; y < d.h; y++) for (int x = 0; x < d.w; x++) { float c = (float)(at(x, y * 360.0 / d.h) * mul); d.px[(size_t)y * d.w + x] = c; d.peak = std::max(d.peak, c); }
  if (d.peak <= 0) return false; double sum = 0; for (int y = 0; y < d.h; y++) for (int x = 0; x < d.w; x++) sum += d.px[(size_t)y * d.w + x] * (cos(std::max(0., x - .5) * PI / 180) - cos(std::min(180., x + .5) * PI / 180)); d.lumens = std::max(1e-3f, (float)(sum * 2 * PI / d.h)); d.lamp = v[1] > 0 ? (float)(v[0] * v[1]) : d.lumens;
  for (float& q : d.px) q /= d.peak; return true; }

// ---------------------------------------------------------------- Corona 프록시(.cgeo): 글 머리말 뒤에 zlib로 묶은 메시가 들어 있다
namespace {
struct Inf {
  const uint8_t* p; size_t n, i = 0; uint32_t b = 0; int c = 0; bool bad = false; std::vector<uint8_t>& o; size_t lim;
  struct H { uint16_t cnt[16], sym[288]; };
  Inf(const uint8_t* q, size_t m, std::vector<uint8_t>& out, size_t l) : p(q), n(m), o(out), lim(l) {}
  uint32_t bits(int k) { while (c < k) { if (i >= n) { bad = true; return 0; } b |= (uint32_t)p[i++] << c; c += 8; } uint32_t r = b & ((1u << k) - 1); b >>= k; c -= k; return r; }
  static void mk(H& h, const uint8_t* l, int m) { memset(h.cnt, 0, sizeof h.cnt); for (int k = 0; k < m; k++) h.cnt[l[k]]++; h.cnt[0] = 0; uint16_t of[16]; of[1] = 0; for (int k = 1; k < 15; k++) of[k + 1] = of[k] + h.cnt[k]; for (int k = 0; k < m; k++) if (l[k]) h.sym[of[l[k]]++] = (uint16_t)k; }
  int dec(const H& h) { int code = 0, first = 0, idx = 0; for (int l = 1; l <= 15; l++) { code |= (int)bits(1); if (bad) return -1; int ct = h.cnt[l]; if (code - ct < first) return h.sym[idx + code - first]; idx += ct; first = (first + ct) << 1; code <<= 1; } bad = true; return -1; }
  bool codes(const H& L, const H& D) {
    static const uint16_t lb[] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258}, le[] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
    static const uint16_t db[] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577}, de[] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
    for (;;) {
      int s = dec(L); if (bad) return false; if (s < 256) { if (o.size() >= lim) return false; o.push_back((uint8_t)s); continue; } if (s == 256) return true;
      s -= 257; if (s > 28) return false; int l = lb[s] + bits(le[s]), d = dec(D); if (bad || d > 29) return false; size_t ds = db[d] + bits(de[d]); if (bad || ds > o.size() || o.size() + l > lim) return false; size_t a = o.size() - ds; for (int k = 0; k < l; k++) o.push_back(o[a + k]); } }
  bool run() {
    if (n < 6 || (p[0] & 15) != 8) return false; i = 2; int last;
    do {
      last = bits(1); int ty = bits(2); if (bad || ty == 3) return false;
      if (ty == 0) { b = 0; c = 0; if (i + 4 > n) return false; size_t l = p[i] | p[i + 1] << 8; i += 4; if (i + l > n || o.size() + l > lim) return false; o.insert(o.end(), p + i, p + i + l); i += l; continue; }
      H L, D; uint8_t ln[320] = {};
      if (ty == 1) { int k = 0; for (; k < 144; k++) ln[k] = 8; for (; k < 256; k++) ln[k] = 9; for (; k < 280; k++) ln[k] = 7; for (; k < 288; k++) ln[k] = 8; mk(L, ln, 288); for (k = 0; k < 30; k++) ln[k] = 5; mk(D, ln, 30); }
      else {
        int nl = bits(5) + 257, nd = bits(5) + 1, nc = bits(4) + 4; static const uint8_t od[] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15}; if (nl > 286 || nd > 30) return false; for (int k = 0; k < nc; k++) ln[od[k]] = (uint8_t)bits(3); H Q; mk(Q, ln, 19); int k = 0; uint8_t t[320] = {};
        while (k < nl + nd) { int s = dec(Q); if (bad) return false; if (s < 16) { t[k++] = (uint8_t)s; continue; } int pv = 0, r; if (s == 16) { if (!k) return false; pv = t[k - 1]; r = 3 + bits(2); } else r = s == 17 ? 3 + bits(3) : 11 + bits(7); if (k + r > nl + nd) return false; while (r--) t[k++] = (uint8_t)pv; }
        mk(L, t, nl); mk(D, t + nl, nd); }
      if (!codes(L, D)) return false;
    } while (!last);
    return !bad; } };
}
static bool cgeoBody(const std::vector<uint8_t>& r, long long F, long long V, long long C, long long N, MeshData& m) {
  size_t p = 21, n = r.size(); auto need = [&](size_t k) { return p + k <= n; }; auto tag = [&](uint32_t w) { uint32_t q; if (!need(4)) return false; memcpy(&q, &r[p], 4); p += 4; return q == w; };
  if (!need(V * 12)) return false; m.P.resize(V * 3); memcpy(m.P.data(), &r[p], V * 12); p += V * 12; if (!tag(0x42c342cc) || !need(N * 12)) return false;
  m.N.resize(N * 3); if (N) memcpy(m.N.data(), &r[p], N * 12); p += N * 12; if (!tag(0xb00b06b0)) return false;
  struct Ch { size_t at; uint32_t n; int id; }; std::vector<Ch> ch; for (int c = 0; c < C; c++) { uint32_t q; if (!need(4)) return false; memcpy(&q, &r[p], 4); p += 4; if (!need((size_t)q * 12)) return false; if (q) ch.push_back({p, q, c}); p += (size_t)q * 12; } if (!tag(0xcaac04ca) || p + 4 > n) return false;
  size_t rec = (n - 4 - p) / F; int ni = ((int)rec - 3) / 4; if (rec * F + 4 + p != n || ni < 6 || ni % 3) return false; int col[2], nu = 0, nc = std::min((int)ch.size(), ni / 3 - 2), one = nc == 1; for (int c = 0; c < nc && nu < 2; c++) if (ch[c].id || one) col[nu++] = c; /* 차례가 곧 맵 채널 번호이고 0번은 정점 색이라 건너뛴다 */ m.idx.resize(F * 3); m.nidx.resize(F * 3); m.mat.resize(F); for (int u = 0; u < nu; u++) m.uv[u].resize(F * 6);
  for (long long t = 0; t < F; t++) {
    const uint8_t* q = &r[p + t * rec]; uint32_t I[15] = {}; memcpy(I, q, std::min(ni, 15) * 4);
    for (int k = 0; k < 3; k++) { if (I[k] >= V || (N && I[3 + k] >= N)) return false; m.idx[t * 3 + k] = I[k]; m.nidx[t * 3 + k] = I[3 + k]; for (int u = 0; u < nu; u++) { uint32_t w = I[6 + col[u] * 3 + k]; const Ch& h = ch[col[u]]; if (w < h.n) memcpy(&m.uv[u][t * 6 + k * 2], &r[h.at + (size_t)w * 12], 8); } }
    memcpy(&m.mat[t], q + ni * 4, 2); }
  return true; }
bool loadCgeo(const wstr& path, MeshData& m, wstr& err) {
  std::ifstream f(path, std::ios::binary); if (!f) { err = L"cannot open the file"; return false; } std::vector<uint8_t> b((std::istreambuf_iterator<char>(f)), {}); std::string hd((const char*)b.data(), std::min<size_t>(b.size(), 8192)); if (hd.find("Corona Proxy") == std::string::npos && hd.find("Corona Renderer Proxy") == std::string::npos) { /* 예전 Corona는 머리말을 Corona Renderer Proxy로 적는다 */ err = L"not a Corona proxy file"; return false; }
  auto num = [&](const char* k) -> long long { size_t p = hd.find(k); return p == std::string::npos ? -1 : atoll(hd.c_str() + p + strlen(k)); }; long long F = num("Number of faces: "), V = num("Number of vertices: "), C = num("mapping channels: "), N = num("Number of normals: ");
  if (F <= 0 || V <= 0 || C < 0 || N < 0 || F > 200000000 || V > 200000000 || N > 600000000 || C > 100) { err = L"cannot read the header"; return false; }
  size_t lim = (size_t)(V * 12 + N * 12 + F * 64 + C * (F * 36 + 4) + 65536); // 파일은 [길이 8바이트][zlib 묶음]이 이어진 구조다
  for (size_t i = 16; i + 8 < b.size(); i++) {
    if (b[i] != 0x78 || (b[i + 1] != 0x9c && b[i + 1] != 1 && b[i + 1] != 0xda)) continue; uint64_t len; memcpy(&len, &b[i - 8], 8); if (len < 12 || len > b.size() || i + len > b.size() + 16) continue;
    std::vector<uint8_t> r; r.reserve((size_t)std::min<uint64_t>(lim, len * 3)); Inf z(&b[i], b.size() - i, r, lim); if (!z.run()) continue; if (r.size() >= 64) { uint32_t h[4]; memcpy(h, &r[1], 16); if (h[0] == V && h[1] == N && h[2] == C && h[3] == F) { if (cgeoBody(r, F, V, C, N, m)) return true; break; } } i += z.i - 1; }
  err = L"unsupported version or damaged file"; return false; }
