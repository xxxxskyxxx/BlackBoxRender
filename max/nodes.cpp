// SkyLight, SkySun(조명)과 SkyMask, SkyClip(도움 물체)
#include "nodes.h"
#include "bmpmap.h"
#include <simpobj.h>
#include <commdlg.h>
#include <control.h>
#include <custcont.h>
#include <map>
#include <functional>
#include <modstack.h>
SKY_CD(cdLight, descSkyLight, SkyLightObj, "BlackBoxLight", LIGHT_CLASS_ID, SKYLIGHT_CID)
SKY_CD(cdSun, descSkySun, SkySunObj, "BlackBoxSun", LIGHT_CLASS_ID, SKYSUN_CID)
SKY_CD(cdMask, descSkyMask, SkyMaskObj, "BlackBoxMask", HELPER_CLASS_ID, SKYMASK_CID)
SKY_CDX(cdClip, descSkyClip, "BlackBoxClip", GEOMOBJECT_CLASS_ID, SKYCLIP_CID, TRUE)
SKY_CDX(cdClipOld, descSkyClipOld, "SkyClipHelper", HELPER_CLASS_ID, SKYCLIP_CID, FALSE) // 예전 장면의 SkyClip은 도움 물체였다. 읽은 뒤 upgradeHelpers가 바꾼다

// 물체를 넣으면 모양을 '물체'로 바꿔 바로 빛나게 한다
class LightAcc : public PBAccessor { public: void TabChanged(tab_changes c, Tab<PB2Value>*, ReferenceMaker* o, ParamID id, int, int) override { if (c == tab_append || c == tab_insert || c == tab_setcount) if (IParamBlock2* p = o->GetParamBlock(0)) { int s = id == SL_splines ? 6 : 4; if (p->Count(id) > 0 && p->GetInt(SL_shape, 0) != s) p->SetValue(SL_shape, 0, s); } } }; // 물체나 스플라인을 넣으면 그 모양으로 바꾼다
static LightAcc lightAcc;

// HDRI를 고르거나 돌리면 해를 HDRI 속 해의 자리로 옮긴다
class SunAcc : public PBAccessor { public: void Set(PB2Value& v, ReferenceMaker* o, ParamID id, int, TimeValue t) override { if (theHold.RestoreOrRedoing()) return; IParamBlock2* p = o->GetParamBlock(0); if (!p) return; Texmap* hm = id == SU_hdriMap ? (Texmap*)v.r : p->GetTexmap(SU_hdriMap, t); float mr = 0; wstr mf = hm ? hdriFile(hm, t, &mr) : wstr(); const MCHAR* s = !mf.empty() ? mf.c_str() : id == SU_hdri ? v.s : p->GetStr(SU_hdri, t); float r = mr + (id == SU_hdriRotation ? v.f : p->GetFloat(SU_hdriRotation, t)); int m = id == SU_hdriSun ? v.i : p->GetInt(SU_hdriSun, t); if (!s || !*s || m != 0) return; const HdriInfo& i = hdriInfo(s); if (!i.sun) return; float az, el; hdriSunAngles(i, r, az, el); p->SetValue(SU_mode, 0, 1); p->SetValue(SU_azimuth, t, az); p->SetValue(SU_altitude, t, el); } };
static SunAcc sunAcc;
// 모양에 맞는 줄과 묶음만 보인다. 패널이 다 만들어진 뒤에 맞춰야 해서 타이머로 한 박자 늦춘다
static void lightLayout(); static UINT_PTR g_layTm = 0;
static void layoutSoon() { if (!g_layTm) g_layTm = SetTimer(nullptr, 0, 10, [](HWND, UINT, UINT_PTR id, DWORD) { KillTimer(nullptr, id); g_layTm = 0; lightLayout(); }); }
struct TgtIds { int info, tgt, sel, pt, obj; }; static const TgtIds lightIds{IDC_SL_TGTINFO, IDC_SL_TARGET, IDC_SL_TGTSEL, IDC_SL_TGTPT, IDC_SL_TGTOBJ}, sunIds{IDC_SU_TGTINFO, IDC_SU_TARGET, IDC_SU_TGTSEL, IDC_SU_TGTPT, IDC_SU_TGTOBJ};
static void tgtInfo(HWND h, IParamBlock2* p, TimeValue t, const TgtIds& k); static bool tgtCmd(HWND h, IParamBlock2* p, TimeValue t, int id, const TgtIds& k); static bool bgCmd(HWND h, IParamMap2* m, TimeValue t, int id, int btn, int file, int mode, int map);
static void fwdDrops(HWND h); static void texClick(HWND h, IParamMap2* m, int ctl);
class SunProc : public LangProc { public: void DeleteThis() override {}
  void info(HWND h, IParamBlock2* p, TimeValue t) { layoutSoon(); tgtInfo(h, p, t, sunIds); if (!GetDlgItem(h, IDC_SU_HDRIINFO)) return; float mr = 0; Texmap* hm = p->GetTexmap(SU_hdriMap, t); wstr mf = hm ? hdriFile(hm, t, &mr) : wstr(); const MCHAR* s = !mf.empty() ? mf.c_str() : p->GetStr(SU_hdri, t); wchar_t b[96]; if (!s || !*s) wcscpy_s(b, L"Sky: made by BLACK BOX RENDER"); else { const HdriInfo& i = hdriInfo(s); if (!i.ok) wcscpy_s(b, L"HDRI file not found"); else if (!i.sun) wcscpy_s(b, L"No sun found in this HDRI"); else { float az, el; hdriSunAngles(i, p->GetFloat(SU_hdriRotation, t) + mr, az, el); swprintf_s(b, L"Sun found: %.0f°, %.0f° high", az, el); } } SetDlgItemTextW(h, IDC_SU_HDRIINFO, b); }
  void Update(TimeValue t, Interval&, IParamMap2* m) override { if (m && m->GetHWnd()) info(m->GetHWnd(), m->GetParamBlock(), t); }
  INT_PTR Dlg(TimeValue t, IParamMap2* m, HWND h, UINT msg, WPARAM w, LPARAM) override { IParamBlock2* p = m->GetParamBlock(); if (msg == WM_INITDIALOG) { info(h, p, t); fwdDrops(h); return TRUE; } if (msg != WM_COMMAND) return FALSE; texClick(h, m, LOWORD(w)); if (tgtCmd(h, p, t, LOWORD(w), sunIds) || bgCmd(h, m, t, LOWORD(w), IDC_SU_BGPICK, SU_bgHdri, SU_bgMode, SU_bgMap)) return TRUE;
    if (LOWORD(w) == IDC_SU_HDRICLEAR) { theHold.Begin(); p->SetValue(SU_hdriMap, 0, (Texmap*)nullptr); p->SetValue(SU_hdri, t, _M("")); theHold.Accept(L"Clear HDRI"); m->Invalidate(); GetCOREInterface()->RedrawViews(t); return TRUE; }
    if (LOWORD(w) != IDC_SU_HDRIPICK) return FALSE; std::vector<wstr> f; if (pickFiles(h, nullptr, L"HDRI (*.hdr;*.exr)\0*.hdr;*.exr\0All files\0*.*\0", f)) { SetCursor(LoadCursor(nullptr, IDC_WAIT)); theHold.Begin(); p->SetValue(SU_hdriMap, 0, (Texmap*)nullptr); p->SetValue(SU_hdri, t, f[0].c_str()); theHold.Accept(L"Choose HDRI"); m->Invalidate(); GetCOREInterface()->RedrawViews(t); } return TRUE; } };
static SunProc sunProc;
// ---------------------------------------------------------------- 조명 타깃
static Object* skyLightOf(INode* n) { Object* o = n ? n->GetObjectRef() : nullptr; o = o ? o->FindBaseObject() : nullptr; return o && (o->ClassID() == SKYLIGHT_CID || o->ClassID() == SKYSUN_CID) ? o : nullptr; }
static void sunByIcon(INode* n) { Object* o = skyLightOf(n); if (!o || o->ClassID() != SKYSUN_CID) return; IParamBlock2* p = o->GetParamBlock(0); if (!p) return; const MCHAR* s = p->GetStr(SU_hdri, 0); if (((s && *s) || p->GetTexmap(SU_hdriMap, 0)) && p->GetInt(SU_hdriSun, 0) == 0) p->SetValue(SU_hdriSun, 0, 1); if (p->GetInt(SU_mode, 0) != 0) p->SetValue(SU_mode, 0, 0); } // 타깃은 아이콘의 방향으로 해를 정한다
static std::vector<INode*> lightsOf(Object* o) { // 이 조명을 쓰는 물체. 고른 것이 있으면 그것만(인스턴스 조명이 여럿일 때)
  struct E : DependentEnumProc { Object* o; std::vector<INode*> v; int proc(ReferenceMaker* r) override { if (r->SuperClassID() == BASENODE_CLASS_ID) { INode* q = (INode*)r; if (q->GetParentNode() && q->GetTMController() && skyLightOf(q) == o && std::find(v.begin(), v.end(), q) == v.end()) v.push_back(q); } return DEP_ENUM_CONTINUE; } } e; e.o = o; if (!o) return {}; o->DoEnumDependents(&e);
  std::vector<INode*> s; for (INode* q : e.v) if (q->Selected()) s.push_back(q); if (s.empty() && !e.v.empty()) s.push_back(e.v[0]); return s; }
static void objBox(INode* n, TimeValue t, Box3& b) { Object* o = n->EvalWorldState(t).obj; if (geoObj(o) || (o && o->SuperClassID() == SHAPE_CLASS_ID)) { Box3 z; o->GetDeformBBox(t, z); if (!z.IsEmpty()) b += z * n->GetObjectTM(t); } if (n->IsGroupHead()) for (int i = 0; i < n->NumberOfChildren(); i++) objBox(n->GetChildNode(i), t, b); }
static bool lightAim(INode* n, TimeValue t, Point3 p, INode* follow) { // 타깃을 p에 두고, follow가 있으면 그 물체를 따라가게 잇는다
  if (!skyLightOf(n) || Length(n->GetNodeTM(t).GetTrans() - p) < 1e-4f) return false; for (INode* k = follow; k; k = k->GetParentNode()) if (k == n || k == n->GetTarget()) return false; // 조명에 매달린 물체는 비출 수 없다(서로를 물고 돈다)
  INode* q = n->GetTarget(); if (!q) { q = addTarget(n, t, p); if (!q) return false; } sunByIcon(n); INode* par = q->GetParentNode(); if (par && !par->IsRootNode()) q->Detach(t, 1); Matrix3 m; m.IdentityMatrix(); m.SetTrans(p); q->SetNodeTM(t, m); if (follow) follow->AttachChild(q, 1); return true; }
static bool lightAimAt(INode* n, TimeValue t, INode* o) { while (o->IsGroupMember() && !o->IsOpenGroupMember() && o->GetParentNode() && !o->GetParentNode()->IsRootNode()) o = o->GetParentNode(); Box3 b; objBox(o, t, b); return lightAim(n, t, b.IsEmpty() ? o->GetNodeTM(t).GetTrans() : b.Center(), o); }
static bool lightTarget(INode* n, TimeValue t) { // 타깃을 달거나 뗀다. 처음 자리는 조명이 비추는 앞쪽 면, 없으면 2 m 앞
  if (!skyLightOf(n)) return false; Matrix3 m = n->GetNodeTM(t); if (n->GetTarget()) { dropTarget(n, t, m); return true; }
  Ray r; r.p = m.GetTrans(); r.dir = -Normalize(m.GetRow(2)); { XLight x; if (readLight(n, t, x) == LK_SKYSUN) r.dir = -Normalize(x.sunDir); } /* 각도나 날짜로 정한 해도 지금 방향을 지킨다 */ float best = 1e30f; std::function<void(INode*)> f = [&](INode* a) { for (int i = 0; i < a->NumberOfChildren(); i++) { INode* q = a->GetChildNode(i); f(q); if (q->IsNodeHidden(TRUE)) continue; Object* o = q->EvalWorldState(t).obj; if (!geoObj(o)) continue;
    Matrix3 k = q->GetObjectTM(t), iv = Inverse(k); Box3 b; o->GetDeformBBox(t, b); Ray s; s.p = r.p * iv; s.dir = VectorTransform(iv, r.dir); if (b.IsEmpty()) continue; float lo = 0, hi = 1e30f; for (int j = 0; j < 3; j++) { if (fabsf(s.dir[j]) < 1e-12f) { if (s.p[j] < b.pmin[j] || s.p[j] > b.pmax[j]) hi = -1; continue; } float u = (b.pmin[j] - s.p[j]) / s.dir[j], v = (b.pmax[j] - s.p[j]) / s.dir[j]; lo = std::max(lo, std::min(u, v)); hi = std::min(hi, std::max(u, v)); } if (lo > hi) continue;
    float d; Point3 nn; if (((GeomObject*)o)->IntersectRay(t, s, d, nn) && d > 0) best = std::min(best, Length((s.p + s.dir * d) * k - r.p)); } }; f(GetCOREInterface()->GetRootNode());
  float mn = 10 / mmPerUnit(); if (!addTarget(n, t, r.p + r.dir * (best < 1e29f && best > mn ? best : 2000 / mmPerUnit()))) return false; sunByIcon(n); return true; }
bool lightCommand(INode* n, const wchar_t* c, INode* o, const Point3* p) { // MAXScript용
  TimeValue t = GetCOREInterface()->GetTime(); bool ok = false; Undo un; if (o) ok = lightAimAt(n, t, o); else if (p) ok = lightAim(n, t, *p, nullptr); else if (c && skyLightOf(n)) { bool on = !_wcsicmp(c, L"target"); if (on || !_wcsicmp(c, L"free")) ok = on == (n->GetTarget() != nullptr) || lightTarget(n, t); }
  un.end(ok, L"Light Target"); GetCOREInterface()->RedrawViews(t); return ok; }
struct AimFilter : PickNodeCallback { BOOL Filter(INode* n) override; }; static AimFilter aimFilter;
struct AimPick : PickModeCallback { Object* ob = nullptr; bool whole = false; IPoint2 at; std::vector<INode*> v;
  BOOL HitTest(IObjParam* ip, HWND h, ViewExp*, IPoint2 m, int) override { at = m; return ip->PickNode(h, m, &aimFilter) != nullptr; }
  BOOL Pick(IObjParam* ip, ViewExp* w) override { TimeValue t = ip->GetTime(); INode* n = w && w->IsAlive() ? w->GetClosestHit() : nullptr; Point3 p; if (!n || v.empty() || (!whole && !hitPoint(w, n, at, t, p))) return FALSE; bool ok = false; theHold.Begin(); for (INode* q : v) ok |= whole ? lightAimAt(q, t, n) : lightAim(q, t, p, nullptr); if (ok) theHold.Accept(L"Aim Light"); else theHold.Cancel(); blkInv(); ip->RedrawViews(t); return TRUE; }
  static void blkInv(); BOOL RightClick(IObjParam*, ViewExp*) override { return TRUE; } PickNodeCallback* GetFilter() override { return &aimFilter; } void EnterMode(IObjParam* ip) override { ip->PushPrompt(TW(whole ? _M("Click the object to aim at") : _M("Click the place to light"))); } void ExitMode(IObjParam* ip) override { v.clear(); ip->PopPrompt(); } };
static AimPick aimPick;
BOOL AimFilter::Filter(INode* n) { auto& v = aimPick.v; bool whole = aimPick.whole; if (!n || std::find(v.begin(), v.end(), n) != v.end()) return FALSE; Object* o = n->EvalWorldState(GetCOREInterface()->GetTime()).obj; return o && o->ClassID() != Class_ID(TARGET_CLASS_ID, 0) && (geoObj(o) || (whole && (o->SuperClassID() == SHAPE_CLASS_ID || o->SuperClassID() == HELPER_CLASS_ID))); }
static bool bgCmd(HWND h, IParamMap2* m, TimeValue t, int id, int btn, int file, int mode, int map) { // 배경 HDRI 고르기
  if (id != btn) return false; std::vector<wstr> f;
  if (pickFiles(h, nullptr, L"360° images (*.hdr;*.exr;*.jpg;*.png;*.tif)\0*.hdr;*.exr;*.jpg;*.jpeg;*.png;*.tif;*.tiff\0All files\0*.*\0", f)) { IParamBlock2* p = m->GetParamBlock(); theHold.Begin(); p->SetValue((ParamID)map, 0, (Texmap*)nullptr); p->SetValue((ParamID)file, t, f[0].c_str()); p->SetValue((ParamID)mode, 0, 1); theHold.Accept(L"Choose Background HDRI"); m->Invalidate(); GetCOREInterface()->RedrawViews(t); } return true; }
static void tgtInfo(HWND h, IParamBlock2* p, TimeValue t, const TgtIds& k) { // 타깃 이름과 거리
  if (!GetDlgItem(h, k.info)) return; auto v = lightsOf((Object*)p->GetOwner()); INode* n = v.empty() ? nullptr : v[0]; INode* q = n ? n->GetTarget() : nullptr; wchar_t b[256]; if (!q) wcscpy_s(b, L"No target"); else if (&k == &sunIds && p->GetInt(SU_mode, t) != 0) wcscpy_s(b, L"Not used with this Position setting"); else { INode* c = q->GetParentNode(); bool f = c && !c->IsRootNode(); wstr d = lenText(Length(n->GetNodeTM(t).GetTrans() - q->GetNodeTM(t).GetTrans())); if (f) _snwprintf_s(b, _TRUNCATE, L"Aimed at: %s", c->GetName()); else swprintf_s(b, L"Target distance %s", d.c_str()); }
  SetDlgItemTextW(h, k.info, b); uiItem(h, k.tgt, q ? L"Remove Target" : L"Add Target"); if (ICustButton* c = GetICustButton(GetDlgItem(h, k.sel))) { c->Enable(q != nullptr); ReleaseICustButton(c); } }
static bool tgtCmd(HWND h, IParamBlock2* p, TimeValue t, int id, const TgtIds& k) {
  if (id != k.tgt && id != k.sel && id != k.pt && id != k.obj) return false; Interface* ip = GetCOREInterface(); auto v = lightsOf((Object*)p->GetOwner()); if (v.empty()) return true;
  if (id == k.tgt) { bool has = v[0]->GetTarget() != nullptr; theHold.Begin(); for (INode* q : v) if ((q->GetTarget() != nullptr) == has) lightTarget(q, t); theHold.Accept(has ? L"Remove Light Target" : L"Add Light Target"); tgtInfo(h, p, t, k); ip->RedrawViews(t); }
  else if (id == k.sel) { if (INode* q = v[0]->GetTarget()) { theHold.Begin(); ip->SelectNode(q); theHold.Accept(L"Select Light Target"); ip->RedrawViews(t); } }
  else { aimPick.v = v; aimPick.whole = id == k.obj; ip->SetPickMode(&aimPick); } return true; }
class LightProc : public LangProc { public: void DeleteThis() override {} void info(HWND h, IParamBlock2* p, TimeValue t); void Update(TimeValue t, Interval&, IParamMap2* m) override { if (m && m->GetHWnd()) info(m->GetHWnd(), m->GetParamBlock(), t); } INT_PTR Dlg(TimeValue t, IParamMap2* m, HWND h, UINT msg, WPARAM w, LPARAM) override {
  if (msg == WM_INITDIALOG) { info(h, m->GetParamBlock(), t); fwdDrops(h); return FALSE; }
  if (msg == WM_COMMAND) texClick(h, m, LOWORD(w));
  if (msg == WM_COMMAND && (tgtCmd(h, m->GetParamBlock(), t, LOWORD(w), lightIds) || bgCmd(h, m, t, LOWORD(w), IDC_SL_BGPICK, SL_bgHdri, SL_bgMode, SL_bgMap))) return TRUE;
  if (msg == WM_COMMAND && LOWORD(w) == IDC_SL_OBJLIST) { pickNodes(m->GetParamBlock(), SL_nodes, _M("Objects to Use as Light")); m->Invalidate(); GetCOREInterface()->RedrawViews(t); return TRUE; }
  if (msg == WM_COMMAND && LOWORD(w) == IDC_SL_SPLLIST) { pickNodes(m->GetParamBlock(), SL_splines, _M("Splines to Use as Light"), false, false, true); m->Invalidate(); GetCOREInterface()->RedrawViews(t); return TRUE; }
  if (msg == WM_COMMAND && LOWORD(w) == IDC_SL_SPLCLEAR) { theHold.Begin(); m->GetParamBlock()->ZeroCount(SL_splines); theHold.Accept(L"Clear Light Splines"); m->Invalidate(); return TRUE; }
  if (msg == WM_COMMAND && LOWORD(w) == IDC_SL_OBJCLEAR) { theHold.Begin(); m->GetParamBlock()->ZeroCount(SL_nodes); theHold.Accept(L"Clear Light Objects"); m->Invalidate(); return TRUE; }
  if (msg != WM_COMMAND || LOWORD(w) != IDC_SL_IES) return FALSE; std::vector<wstr> f;
    const MCHAR* cs = m->GetParamBlock()->GetStr(SL_iesFile, t); wstr cur = findFile(cs ? cs : L""), dir = cur.empty() ? stockDir(L"ies") : cur.substr(0, cur.find_last_of(L"\\/")); /* 처음에는 함께 설치된 기본 IES 폴더를 연다 */
    if (pickFiles(h, nullptr, L"IES photometric files (*.ies)\0*.ies\0All files\0*.*\0", f, false, dir.empty() ? nullptr : dir.c_str())) { m->GetParamBlock()->SetValue(SL_iesFile, t, f[0].c_str()); m->Invalidate(); GetCOREInterface()->RedrawViews(t); } return TRUE; } };
static LightProc lightProc;
void LightProc::info(HWND h, IParamBlock2* p, TimeValue t) { layoutSoon(); tgtInfo(h, p, t, lightIds); }
// 화면에서 눌러 물체를 목록에 넣는다. 오른쪽 클릭이나 단추를 다시 누를 때까지 이어진다
struct ViewFilter : PickNodeCallback { bool solid = false;
  BOOL Filter(INode* n) override { Object* o = n ? n->EvalWorldState(GetCOREInterface()->GetTime()).obj : nullptr; return geoObj(o) || (!solid && o && o->SuperClassID() == SHAPE_CLASS_ID); }
};
static ViewFilter viewFilter; // 한 객체가 두 콜백을 겸하면 정적 초기화에서 한쪽이 비는 일이 있어 나눈다
struct ViewPick : PickModeCallback { IParamBlock2* p = nullptr; ParamID id = 0; const MCHAR* msg = nullptr;
  BOOL HitTest(IObjParam* ip, HWND h, ViewExp*, IPoint2 m, int) override { return ip->PickNode(h, m, &viewFilter) != nullptr; }
  int find(INode* n) { for (int i = 0; i < p->Count(id); i++) if (p->GetINode(id, 0, i) == n) return i; return -1; }
  BOOL Pick(IObjParam* ip, ViewExp* w) override {
    INode* n = w && w->IsAlive() ? w->GetClosestHit() : nullptr; if (!n || !p) return FALSE; INode* g = n; while (g->IsGroupMember() && !g->IsOpenGroupMember() && g->GetParentNode() && !g->GetParentNode()->IsRootNode()) g = g->GetParentNode(); std::vector<INode*> v; if (g != n) scatParts(g, ip->GetTime(), v); if (v.empty()) v.push_back(n);
    bool has = find(n) >= 0; theHold.Begin(); for (INode* q : v) { int i = find(q); if (has && i >= 0) p->Delete(id, i, 1); else if (!has && i < 0) p->Append(id, 1, &q); } theHold.Accept(has ? L"Remove Object" : L"Add Object"); p->GetDesc()->InvalidateUI(); ip->RedrawViews(ip->GetTime()); return FALSE; }
  BOOL RightClick(IObjParam*, ViewExp*) override { return TRUE; } PickNodeCallback* GetFilter() override { return &viewFilter; } void EnterMode(IObjParam* ip) override { ip->PushPrompt(TW(msg)); } void ExitMode(IObjParam* ip) override { IParamBlock2* q = p; p = nullptr; ip->PopPrompt(); if (q && q->GetDesc()) q->GetDesc()->InvalidateUI(); } };
static ViewPick vPick;
bool viewPicking(IParamBlock2* p, int id) { return p && vPick.p == p && (id < 0 || vPick.id == id); }
void viewPickStop(IParamBlock2* p) { if (viewPicking(p)) GetCOREInterface()->ClearPickMode(); }
void viewPick(IParamBlock2* p, ParamID id, const MCHAR* prompt, bool solid) { if (viewPicking(p, id)) { viewPickStop(p); return; } Interface* ip = GetCOREInterface(); ip->ClearPickMode(); viewFilter.solid = solid; vPick.p = p; vPick.id = id; vPick.msg = prompt; ip->SetPickMode(&vPick); p->GetDesc()->InvalidateUI(); }
// 선택된 물체를 화면에서 알아보게 상자로 두른다. m: 아이콘 좌표
static void boxOf(INode* q, TimeValue t, const Matrix3& iv, Lines& l) { Object* o = q->EvalWorldState(t).obj; if (!o) return; Box3 b; o->GetDeformBBox(t, b); if (b.IsEmpty()) return; Matrix3 T = q->GetObjectTM(t) * iv; Point3 c[8]; for (int i = 0; i < 8; i++) c[i] = b[i] * T; static const int E[12][2] = {{0, 1}, {1, 3}, {3, 2}, {2, 0}, {4, 5}, {5, 7}, {7, 6}, {6, 4}, {0, 4}, {1, 5}, {2, 6}, {3, 7}}; for (auto& e : E) l.seg(c[e[0]], c[e[1]]); }
bool viewClick(IPoint2 at) { // 지금 켜져 있는 선택 모드에 클릭을 넣는다(스크립트용)
  Interface* ip = GetCOREInterface(); PickModeCallback* c = vPick.p ? &vPick : decalPick(); if (!c) c = focusCb(); if (!c && !aimPick.v.empty()) c = &aimPick; if (!c) return false; ViewExp& v = ip->GetActiveViewExp(); if (!v.IsAlive() || !c->HitTest((IObjParam*)ip, v.GetHWnd(), &v, at, 0)) return false; if (c->Pick((IObjParam*)ip, &v)) ip->ClearPickMode(); return true; }
class MaskProc : public LangProc { public: void DeleteThis() override {}
  void info(HWND h, IParamBlock2* p) { int n = 0; for (int i = 0; i < p->Count(SH_nodes); i++) if (p->GetINode(SH_nodes, 0, i)) n++; SetDlgItemTextW(h, IDC_SH_INFO, (L"Objects: " + std::to_wstring(n)).c_str()); uiItem(h, IDC_SH_PICK, viewPicking(p) ? L"Stop Picking" : L"Pick in View"); } void Update(TimeValue, Interval&, IParamMap2* m) override { if (m && m->GetHWnd()) info(m->GetHWnd(), m->GetParamBlock()); }
  INT_PTR Dlg(TimeValue t, IParamMap2* m, HWND h, UINT msg, WPARAM w, LPARAM) override {
    IParamBlock2* p = m->GetParamBlock(); if (msg == WM_INITDIALOG) { info(h, p); return TRUE; } if (msg != WM_COMMAND) return FALSE; Interface* ip = GetCOREInterface();
    if (LOWORD(w) == IDC_SH_CLEAR) { theHold.Begin(); p->ZeroCount(SH_nodes); theHold.Accept(L"Clear Mask"); info(h, p); return TRUE; }
    if (LOWORD(w) == IDC_SH_PICK) { viewPick(p, SH_nodes, _M("Click objects to add them, click again to remove them, right-click to finish")); info(h, p); return TRUE; }
    if (LOWORD(w) == IDC_SH_ADD) { pickNodes(p, SH_nodes, _M("Objects for the Mask")); info(h, p); return TRUE; }
    return FALSE; } };
static MaskProc maskProc;
class ClipAcc : public PBAccessor {}; static ClipAcc clipAcc; static MtlAcc mtlAcc;
std::vector<INode*> clipShapes(IParamBlock2* p, TimeValue t) { std::vector<INode*> v; auto add = [&](INode* n) { if (!n || std::find(v.begin(), v.end(), n) != v.end()) return; Object* o = n->GetObjectRef(); if (o) o = o->FindBaseObject(); if (o && (o->ClassID() == SKYCLIP_CID || o->ClassID() == SKYDECAL_CID)) return; v.push_back(n); }; add(p->GetINode(SC_shapeObject, t)); for (int i = 0; i < p->Count(SC_shapeNodes); i++) add(p->GetINode(SC_shapeNodes, t, i)); return v; } // 상자 대신 쓸 모양들
class ClipProc : public LangProc { public: void DeleteThis() override {}
  void info(HWND h, IParamBlock2* p) { if (GetDlgItem(h, IDC_SC_PICK)) uiItem(h, IDC_SC_PICK, viewPicking(p, SC_nodes) ? L"Stop Picking" : L"Pick in View"); if (GetDlgItem(h, IDC_SC_SPICK)) uiItem(h, IDC_SC_SPICK, viewPicking(p, SC_shapeNodes) ? L"Stop Picking" : L"Pick in View"); if (!GetDlgItem(h, IDC_SC_INFO)) return; Mtl* m = p->GetMtl(SC_sectionMtl); SetDlgItemTextW(h, IDC_SC_INFO, m ? (L"Uses: " + wstr(m->GetName().data())).c_str() : L"Uses: each object's material"); }
  void Update(TimeValue, Interval&, IParamMap2* m) override { if (m && m->GetHWnd()) info(m->GetHWnd(), m->GetParamBlock()); }
  INT_PTR Dlg(TimeValue t, IParamMap2* m, HWND h, UINT msg, WPARAM w, LPARAM) override {
    IParamBlock2* p = m->GetParamBlock(); if (msg == WM_INITDIALOG) { info(h, p); mtlDrag(h, p, SC_sectionMtl); return TRUE; } if (msg != WM_COMMAND || !p) return FALSE; Interface* ip = GetCOREInterface(); int id = LOWORD(w);
    if (id == IDC_SC_BOX) { theHold.Begin(); p->SetValue(SC_shapeObject, t, (INode*)nullptr); p->ZeroCount(SC_shapeNodes); theHold.Accept(L"Use the Box"); }
    else if (id == IDC_SC_SPICK) viewPick(p, SC_shapeNodes, _M("Click the objects to cut with, click again to remove them, right-click to finish"), true); else if (id == IDC_SC_SLIST) pickNodes(p, SC_shapeNodes, _M("Objects to Cut With"), false, true);
    else if (id == IDC_SC_EDIT) mtlToEditor(p->GetMtl(SC_sectionMtl));
    else if (id == IDC_SC_NOMTL) { theHold.Begin(); p->SetValue(SC_sectionMtl, t, (Mtl*)nullptr); theHold.Accept(L"Remove Material"); }
    else if (id == IDC_SC_PICK) viewPick(p, SC_nodes, _M("Click objects to add them, click again to remove them, right-click to finish")); else if (id == IDC_SC_LIST) pickNodes(p, SC_nodes, _M("Objects to Cut"));
    else if (id == IDC_SC_CLEAR) { theHold.Begin(); p->ZeroCount(SC_nodes); theHold.Accept(L"Clear Objects"); } else return FALSE;
    m->Invalidate(); info(h, p); ip->RedrawViews(t); return TRUE; } };
static ClipProc clipProc;
SL_BLOCK(&cdLight, 0);
SU_BLOCK(&cdSun, 0);
// 'Choose HDRI...' 단추 위에 놓은 맵도 바로 아래 HDRI Map 칸이 받는다
static int mapBtn(ParamBlockDesc2& d, int id) { const ParamDef& k = d.GetParamDef((ParamID)id); return k.ctrl_count ? k.ctrl_IDs[0] : 0; }
// 조명의 Texture·HDRI Map 단추로 새 BlackBoxBitmap을 고르면 곧바로 그림 파일을 고르게 하고 자리에 맞게 맞춘다
static struct Ask { AnimHandle p = 0; int id = 0, wait = 0; bool seen = false; Texmap* old = nullptr; UINT_PTR tm = 0; } g_ask;
static bool emptyBmp(Texmap* m) { IParamBlock2* b = m && m->ClassID() == SKYBMP_CID ? m->GetParamBlock(0) : nullptr; const MCHAR* f = b ? b->GetStr(SB_file, 0) : nullptr; return b && (!f || !*f); }
static void askImage(HWND h, IParamBlock2* p, int id) {
  Texmap* m = p->GetTexmap((ParamID)id, 0); if (!emptyBmp(m)) return; bool sl = p->GetDesc() == &blkSL, dome = sl && id == SL_colorMap && p->GetInt(SL_shape, 0) == 3, env = dome || !sl || id == SL_bgMap; std::vector<wstr> f;
  if (env) pickFiles(h, L"Choose an image for this light", L"360° images (*.hdr;*.exr;*.jpg;*.png;*.tif)\0*.hdr;*.exr;*.jpg;*.jpeg;*.png;*.tif;*.tiff\0All files\0*.*\0", f); else pickImages(h, L"Choose an image for this light", f, false);
  if (f.empty() || p->GetTexmap((ParamID)id, 0) != m) return; SetCursor(LoadCursor(nullptr, IDC_WAIT)); TimeValue t = GetCOREInterface()->GetTime(); theHold.Begin(); IParamBlock2* b = m->GetParamBlock(0); b->SetValue(SB_mapping, 0, env ? 1 : 0); b->SetValue(SB_file, t, f[0].c_str()); bmpSync(m, t);
  if (dome && p->GetFloat(SL_intensity, 0) == 1500 && p->GetInt(SL_units, 0) == 1 && p->GetInt(SL_colorMode, 0) == 1 && p->GetFloat(SL_kelvin, 0) == 5000) { p->SetValue(SL_units, 0, 0); p->SetValue(SL_intensity, 0, 1.f); p->SetValue(SL_colorMode, 0, 0); p->SetValue(SL_color, 0, Color(1, 1, 1)); } // 값을 아직 안 만진 돔은 그림의 밝기와 색 그대로 비춘다
  theHold.Accept(L"Choose Image"); p->GetDesc()->InvalidateUI(); GetCOREInterface()->RedrawViews(t); }
static void askTick(HWND, UINT, UINT_PTR, DWORD) { // 맵 고르는 창이 닫힐 때까지 지켜본다. 처음에는 창이 늦게 열리므로 열렸다 닫힌 것을 보고 판단한다
  auto& a = g_ask; HWND mx = GetCOREInterface()->GetMAXHWnd(); if (!IsWindowEnabled(mx)) { a.seen = true; a.wait = 0; return; } Animatable* r = Animatable::GetAnimByHandle(a.p); IParamBlock2* p = r && r->SuperClassID() == PARAMETER_BLOCK2_CLASS_ID ? (IParamBlock2*)r : nullptr;
  bool got = p && p->GetTexmap((ParamID)a.id, 0) != a.old; if (!got && p && ++a.wait < (a.seen ? 10 : 300)) return; KillTimer(nullptr, a.tm); a.tm = 0; if (got) askImage(mx, p, a.id); }
static void texClick(HWND h, IParamMap2* m, int ctl) {
  IParamBlock2* p = m->GetParamBlock(); if (!p || !ctl) return;
  struct S { ParamBlockDesc2* d; int id; }; const S a[] = {{&blkSL, SL_colorMap}, {&blkSL, SL_bgMap}, {&blkSU, SU_hdriMap}, {&blkSU, SU_bgMap}}; for (auto& s : a) if (p->GetDesc() == s.d && mapBtn(*s.d, s.id) == ctl) { if (g_ask.tm && g_ask.id == s.id && g_ask.p == Animatable::GetHandleByAnim(p)) return; /* 단추를 뗄 때도 알림이 온다. 처음 상태를 그대로 둔다 */ if (g_ask.tm) KillTimer(nullptr, g_ask.tm); g_ask.p = Animatable::GetHandleByAnim(p); g_ask.id = s.id; g_ask.wait = 0; g_ask.seen = false; g_ask.old = p->GetTexmap((ParamID)s.id, 0); g_ask.tm = SetTimer(nullptr, 0, 100, askTick); } }
class FwdDAD : public DADMgr { HWND to(HWND h) { int i = GetDlgCtrlID(h); return GetDlgItem(GetParent(h), i == IDC_SU_HDRIPICK ? mapBtn(blkSU, SU_hdriMap) : i == IDC_SU_BGPICK ? mapBtn(blkSU, SU_bgMap) : mapBtn(blkSL, SL_bgMap)); }
  DADMgr* mgr(HWND s) { ICustButton* b = s ? GetICustButton(s) : nullptr; DADMgr* m = b ? b->GetDADMgr() : nullptr; if (b) ReleaseICustButton(b); return m; } public:
  SClass_ID GetDragType(HWND, POINT) override { return 0; } ReferenceTarget* GetInstance(HWND, POINT, SClass_ID) override { return nullptr; }
  BOOL OkToDrop(ReferenceTarget* r, HWND f, HWND h, POINT p, SClass_ID ty, BOOL n) override { HWND s = to(h); DADMgr* m = mgr(s); return m ? m->OkToDrop(r, f, s, p, ty, n) : FALSE; }
  void Drop(ReferenceTarget* r, HWND h, POINT p, SClass_ID ty, DADMgr* src, BOOL cl) override { HWND s = to(h); if (DADMgr* m = mgr(s)) m->Drop(r, s, p, ty, src, cl); } };
static FwdDAD fwdDAD; static void fwdDrops(HWND h) { for (int i : {IDC_SU_HDRIPICK, IDC_SU_BGPICK, IDC_SL_BGPICK}) if (HWND q = GetDlgItem(h, i)) if (ICustButton* b = GetICustButton(q)) { b->SetDADMgr(&fwdDAD); ReleaseICustButton(b); } }
// 물체 패널의 재질 단추: 재질 편집기로 끌면 같은 재질(인스턴스)이 놓이고, 편집기의 재질을 끌어다 놓으면 그 재질이 들어간다
class MtlDAD : public DADMgr { public: struct S { AnimHandle pb; int id; }; std::map<HWND, S> at;
  IParamBlock2* blk(HWND h, int& id) { auto it = at.find(h); if (it == at.end()) return nullptr; id = it->second.id; return (IParamBlock2*)Animatable::GetAnimByHandle(it->second.pb); }
  void add(HWND h, IParamBlock2* p, int id) { for (auto it = at.begin(); it != at.end();) it = IsWindow(it->first) ? std::next(it) : at.erase(it); at[h] = {Animatable::GetHandleByAnim(p), id}; }
  SClass_ID GetDragType(HWND, POINT) override { return MATERIAL_CLASS_ID; }
  ReferenceTarget* GetInstance(HWND h, POINT, SClass_ID) override { int id = 0; IParamBlock2* p = blk(h, id); return p ? p->GetMtl((ParamID)id) : nullptr; }
  BOOL OkToDrop(ReferenceTarget* r, HWND f, HWND h, POINT, SClass_ID ty, BOOL) override { return f != h && ty == MATERIAL_CLASS_ID && (!r || r->SuperClassID() == MATERIAL_CLASS_ID); }
  void Drop(ReferenceTarget* r, HWND h, POINT, SClass_ID ty, DADMgr*, BOOL) override { int id = 0; IParamBlock2* p = blk(h, id); if (!p || ty != MATERIAL_CLASS_ID || (r && r->SuperClassID() != MATERIAL_CLASS_ID)) return; theHold.Begin(); p->SetValue((ParamID)id, GetCOREInterface()->GetTime(), (Mtl*)r); theHold.Accept(L"Assign Material"); if (p->GetDesc()) p->GetDesc()->InvalidateUI(); }
  BOOL AutoTooltip() override { return TRUE; } };
static MtlDAD mtlDAD;
void mtlDrag(HWND h, IParamBlock2* p, int id) { if (!h || !p || !p->GetDesc()) return; const ParamDef& k = p->GetDesc()->GetParamDef((ParamID)id); HWND q = k.ctrl_count ? GetDlgItem(h, k.ctrl_IDs[0]) : nullptr; if (!q) return; if (ICustButton* b = GetICustButton(q)) { b->SetDADMgr(&mtlDAD); ReleaseICustButton(b); mtlDAD.add(q, p, id); } }
void mtlToEditor(Mtl* m) { // 재질 편집기에 같은 재질(인스턴스)을 올린다. Slate는 지금 보는 뷰에, Compact는 이미 있는 칸이나 지금 칸에
  if (!m) return; runMxs(L"(local m = getAnimByHandle " + std::to_wstring((unsigned long long)Animatable::GetHandleByAnim(m)) + L"; if m != undefined do (if MatEditor.mode == #advanced then (sme.Open(); local v = sme.GetView sme.activeView; if v == undefined do (sme.CreateView \"View1\"; v = sme.GetView sme.activeView); if v != undefined do (local n = v.GetNodeByRef m; if n == undefined do (local p = [0, 0]; n = v.CreateNode m &p); v.SelectNone(); n.selected = true)) else (MatEditor.Open(); local k = 0; for i = 1 to 24 do (if meditMaterials[i] == m do k = i); if k == 0 do (k = activeMeditSlot; meditMaterials[k] = m); activeMeditSlot = k)); \"ok\")"); }
wstr mtlDragTest(ReferenceTarget* r, bool go) { // 지금 열려 있는 패널의 재질 단추들이 끌기를 받는지 본다(시험용). go면 r을 끌어다 놓은 것처럼 넣는다
  wstr o; for (auto& e : mtlDAD.at) { HWND q = e.first; if (!IsWindow(q)) continue; ICustButton* b = GetICustButton(q); DADMgr* d = b ? b->GetDADMgr() : nullptr; if (b) ReleaseICustButton(b); POINT p{5, 5}; ReferenceTarget* in = mtlDAD.GetInstance(q, p, MATERIAL_CLASS_ID); MSTR nm = in ? ((Mtl*)in)->GetName() : MSTR(L"-");
    o += wstr(d == &mtlDAD ? L"ours" : d ? L"other" : L"none") + (IsWindowVisible(q) ? L" visible" : L" hidden") + L" type " + std::to_wstring((int)mtlDAD.GetDragType(q, p)) + L" holds " + nm.data(); if (r && r->SuperClassID() == MATERIAL_CLASS_ID) { BOOL ok = mtlDAD.OkToDrop(r, nullptr, q, p, MATERIAL_CLASS_ID, FALSE); o += ok ? L" drop ok" : L" drop refused"; if (ok && go) mtlDAD.Drop(r, q, p, MATERIAL_CLASS_ID, nullptr, FALSE); } o += L"; "; } return o.empty() ? L"no button" : o; }
wstr dropTest(Texmap* m, const wstr& slot, bool go) { // 지금 열려 있는 조명 창의 칸에 맵을 끌어다 놓은 것처럼 해 본다(시험용)
  struct S { const wchar_t* n; ParamBlockDesc2* d; int roll, id; }; const S a[] = {{L"texture", &blkSL, 0, mapBtn(blkSL, SL_colorMap)}, {L"lightBg", &blkSL, 4, mapBtn(blkSL, SL_bgMap)}, {L"lightBgPick", &blkSL, 4, IDC_SL_BGPICK}, {L"sky", &blkSU, 3, mapBtn(blkSU, SU_hdriMap)}, {L"skyPick", &blkSU, 3, IDC_SU_HDRIPICK}, {L"sunBg", &blkSU, 4, mapBtn(blkSU, SU_bgMap)}, {L"sunBgPick", &blkSU, 4, IDC_SU_BGPICK}};
  for (auto& s : a) if (slot == s.n) { IParamMap2* pm = ((ClassDesc2*)s.d->cd)->GetParamMap(s.d, (MapID)s.roll); HWND h = pm ? pm->GetHWnd() : nullptr, q = h ? GetDlgItem(h, s.id) : nullptr; ICustButton* b = q ? GetICustButton(q) : nullptr; DADMgr* d = b ? b->GetDADMgr() : nullptr; if (b) ReleaseICustButton(b); if (!d) return L"no slot"; POINT p{5, 5}; BOOL ok = d->OkToDrop(m, nullptr, q, p, TEXMAP_CLASS_ID, FALSE); if (ok && go) d->Drop(m, q, p, TEXMAP_CLASS_ID, nullptr, FALSE); return ok ? (IsWindowVisible(q) ? L"ok" : L"ok hidden") : L"refused"; } return L"unknown slot"; }
void AimPick::blkInv() { blkSL.InvalidateUI(); blkSU.InvalidateUI(); }
static void lightLayout() {
  auto pmap = [](ParamBlockDesc2& d, int map) { return ((ClassDesc2*)d.cd)->GetParamMap(&d, (MapID)map); };
  auto rows = [&](ParamBlockDesc2& d, int map, std::initializer_list<std::pair<int, bool>> v, int btn = 0) { IParamMap2* m = pmap(d, map); if (!m || !m->GetHWnd()) return; std::vector<int> hide; if (btn) hide.push_back(btn); for (auto& q : v) if (!q.second) { const ParamDef& k = d.GetParamDef((ParamID)q.first); for (int i = 0; i < k.ctrl_count; i++) hide.push_back(k.ctrl_IDs[i]); } uiRows(m->GetHWnd(), m, hide); };
  auto roll = [&](ParamBlockDesc2& d, int map, bool on) { IParamMap2* m = pmap(d, map); if (m && m->GetHWnd()) uiRoll(m->GetHWnd(), m, on); };
  if (IParamMap2* m = pmap(blkSL, 0)) if (IParamBlock2* p = m->GetParamBlock()) { int s = p->GetInt(SL_shape, 0); bool flat = s <= 1, one = s <= 2; // 0 네모, 1 원판, 2 공, 3 돔, 4 물체, 5 원기둥, 6 스플라인
    rows(blkSL, 0, {{SL_width, one || s == 5}, {SL_height, s == 0 || s == 5}, {SL_colorMap, s == 0 || (s >= 3 && s != 6)}}); roll(blkSL, 1, one || s == 5); roll(blkSL, 2, s == 4); roll(blkSL, 5, s == 6); rows(blkSL, 3, {{SL_directional, flat}, {SL_cone, one}, {SL_penumbra, one}, {SL_twoSided, flat || s == 4}, {SL_iesFile, one}, {SL_iesBrightness, one}, {SL_iesViewSize, one}}, one ? 0 : IDC_SL_IES); roll(blkSL, 4, s == 3); int b = p->GetInt(SL_bgMode, 0); rows(blkSL, 4, {{SL_bgColor, b == 2}, {SL_bgHdri, b == 1}, {SL_bgMap, b == 1}, {SL_bgRotation, b == 1}, {SL_bgExposure, b == 1}}, b == 1 ? 0 : IDC_SL_BGPICK); }
  if (IParamMap2* m = pmap(blkSU, 0)) if (IParamBlock2* p = m->GetParamBlock()) { int s = p->GetInt(SU_mode, 0); rows(blkSU, 0, {{SU_azimuth, s == 1}, {SU_altitude, s == 1}, {SU_month, s == 2}, {SU_day, s == 2}, {SU_hour, s == 2}, {SU_latitude, s == 2}, {SU_longitude, s == 2}, {SU_timezone, s == 2}, {SU_north, s == 2}}); int b = p->GetInt(SU_bgMode, 0); rows(blkSU, 4, {{SU_bgColor, b == 2}, {SU_bgHdri, b == 1}, {SU_bgMap, b == 1}, {SU_bgRotation, b == 1}, {SU_bgExposure, b == 1}}, b == 1 ? 0 : IDC_SU_BGPICK); } }
SH_BLOCK(&cdMask, 0);
SC_BLOCK(&cdClip, 0);
namespace oldpb { SC_BLOCK(&cdClipOld, 0); }

struct NullDesc : ObjLightDesc { NullDesc(INode* n) : ObjLightDesc(n) {} BOOL Illuminate(ShadeContext&, Point3& n, Color& c, Point3& d, float& a, float& b) override { c = Color(0, 0, 0); d = n; a = b = 0; return FALSE; } }; // 기본 렌더러에서는 빛을 내지 않는다
template <int On> class SkyLightBase : public SkyNode<LightObject> { public:
  void SetUseLight(int v) override { pb->SetValue(On, 0, v); NotifyDependents(FOREVER, PART_OBJ, REFMSG_CHANGE); } BOOL GetUseLight() override { return pb->GetInt(On, 0); } void SetHotspot(TimeValue, float) override {} float GetHotspot(TimeValue, Interval&) override { return 80; } void SetFallsize(TimeValue, float) override {} float GetFallsize(TimeValue, Interval&) override { return 160; }
  void SetAtten(TimeValue, int, float) override {} float GetAtten(TimeValue, int, Interval&) override { return 0; } void SetTDist(TimeValue, float) override {} float GetTDist(TimeValue, Interval&) override { return 100; } void SetConeDisplay(int, int) override {} BOOL GetConeDisplay() override { return FALSE; } ObjLightDesc* CreateLightDesc(INode* n, BOOL) override { return new NullDesc(n); } ObjLightDesc* CreateLightDesc(RenderGlobalContext*, INode* n, BOOL) override { return new NullDesc(n); }
  RefResult state(TimeValue t, Interval& v, LightState* s, LightType ty, Color c, float in) { s->type = ty; s->color = c; s->on = GetUseLight(); s->intens = in; s->hotsize = 80; s->fallsize = 160; s->useNearAtten = s->useAtten = FALSE; s->nearAttenStart = s->nearAttenEnd = s->attenStart = s->attenEnd = 0; s->shape = CIRCLE_LIGHT; s->aspect = 1; s->overshoot = FALSE; s->shadow = TRUE; s->extra = 0; s->affectDiffuse = s->affectSpecular = TRUE; s->ambientOnly = FALSE; s->tm.IdentityMatrix(); pb->GetValidity(t, v); return REF_SUCCEED; } };

static Color uiCol(Color c) { float m = std::max(c.r, std::max(c.g, c.b)); if (m <= 0) return Color(.35f, .35f, .35f); for (int i = 0; i < 3; i++) c[i] = powf(std::max(0.f, c[i] / m), 1 / 2.2f); return c; }
static const IesData* iesOf(const MCHAR* f) { // 화면을 그릴 때마다 파일을 읽지 않게 기억해 두고 2초마다 바뀌었는지만 본다
  struct E { IesData d; bool ok = false; ULONGLONG t = 0; FILETIME ft{}; }; static std::map<wstr, E> c; if (!f || !*f) return nullptr; E& e = c[f]; ULONGLONG now = GetTickCount64(); if (e.t && now - e.t < 2000) return e.ok ? &e.d : nullptr; e.t = now;
  wstr p = findFile(f); WIN32_FILE_ATTRIBUTE_DATA a{}; if (p.empty() || !GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &a)) { e.ok = false; e.ft = FILETIME{}; return nullptr; } if (!CompareFileTime(&a.ftLastWriteTime, &e.ft)) return e.ok ? &e.d : nullptr; e.ft = a.ftLastWriteTime; e.d = IesData(); e.ok = loadIes(p, e.d); return e.ok ? &e.d : nullptr; }
// 빛의 세기(cd)를 길이로: 밝기가 100 lux가 되는 거리. 세기가 4배면 길이가 2배다
static float reach(float cd) { return std::max(.05f, std::min(100.f, sqrtf(std::max(0.f, cd) / 100))) * 1000 / mmPerUnit(); }
class SkyLightObj : public SkyLightBase<SL_enabled> { public:
  const IesData* ies(TimeValue t) { return sh() < 3 ? iesOf(pb->GetStr(SL_iesFile, t)) : nullptr; }
  Color glowCol(TimeValue t) override { return pb->GetInt(SL_enabled, t) ? uiCol(pb->GetInt(SL_colorMode, t) ? kelCol(pb->GetFloat(SL_kelvin, t)) : pb->GetColor(SL_color, t)) : Color(.35f, .35f, .35f); }
  void glow(TimeValue t, INode* n, const Matrix3& m, Lines& l) override {
    int s = sh(); XLight x; if (readLight(n, t, x) != LK_SKY) return; Point3 sc(1 / std::max(1e-6f, Length(m.GetRow(0))), 1 / std::max(1e-6f, Length(m.GetRow(1))), 1 / std::max(1e-6f, Length(m.GetRow(2)))); auto W = [&](Point3 w) { return Point3(w.x * sc.x, w.y * sc.y, w.z * sc.z); }; const Point3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1), O(0, 0, 0);
    float lum = (.2126f * x.L.r + .7152f * x.L.g + .0722f * x.L.b) * 683, u2m = mmPerUnit() / 1000; bool ext = pb->GetInt(SL_showExtent, t) != 0; // 끄면 방향 화살표만 그린다. 세기에 따른 길이와 빛이 퍼지는 각도는 켰을 때만 그린다
    if (const IesData* d = ies(t)) { // IES: 배광 곡선을 그대로 입체로 그린다
      if (!ext) { float a = 300 / mmPerUnit(); l.cur = LH; l.arrow(O, W(Z * -a), X * sc.x, a * .2f); return; }
      float R = std::max(1.f, pb->GetFloat(SL_iesViewSize, t)) * 10 / mmPerUnit(); l.cur = LH; /* 세기나 타깃 거리와 상관없이 조명 자리에 정한 크기로 그린다 */ auto P = [&](int a, float th) { float ph = a * PI / 8; int r = std::min(d->h - 1, (int)(a / 16.f * d->h)), c = std::max(0, std::min(d->w - 1, (int)(th * 180 / PI + .5f))); float q = d->px[(size_t)r * d->w + c] * R; return W(Point3(sinf(th) * cosf(ph), sinf(th) * sinf(ph), -cosf(th)) * q); };
      for (int a = 0; a < 16; a++) { Point3 o = P(a, 0); for (int i = 1; i <= 45; i++) { Point3 q = P(a, i * PI / 45); if (Length(q) > R * 1e-3f || Length(o) > R * 1e-3f) l.seg(o, q); o = q; } } // 4도마다
      for (int i = 1; i < 9; i++) { float th = i * PI / 9; for (int a = 0; a < 16; a++) { Point3 p = P(a, th), q = P((a + 1) % 16, th); if (Length(p) > R * .02f || Length(q) > R * .02f) l.seg(p, q); } } // 20도마다
      l.arrow(O, W(Z * -R), X * sc.x, R * .08f); return; }
    if (s == 3) { float r = 120, k = r * std::min(.85f, .15f + .16f * log10f(1 + lum)); for (int i = 0; i < 8; i++) { float a = i * PI / 4; Point3 d = Normalize(Point3(cosf(a), sinf(a), .7f)); l.arrow(d * r, d * (r - k), Z, 14); } l.arrow(Z * r, Z * (r - k), X, 14); return; } // 돔: 안쪽으로 들어오는 화살표
    if (s == 4) { Matrix3 iv = Inverse(m); for (size_t i = 0; i < x.nodes.size() && i < 64; i++) { Box3 b; x.nodes[i]->EvalWorldState(t).obj->GetDeformBBox(t, b); l.seg(O, (b.Center() * x.nodes[i]->GetObjectTM(t)) * iv); } return; } // 물체 조명: 빛나는 물체와 잇는 선
    if (s == 6) { Matrix3 iv = Inverse(m); for (int i = 0; i < pb->Count(SL_splines) && i < 64; i++) if (INode* q = pb->GetINode(SL_splines, t, i)) { std::vector<SplLine> ls; splineLines(q, t, ls); if (!ls.empty() && !ls[0].p.empty()) l.seg(O, ls[0].p[ls[0].p.size() / 2] * iv); } return; } // 스플라인 조명: 빛나는 선과 잇는 선
    if (s == 5) { if (!ext) return; float r = pb->GetFloat(SL_width, t) * .5f, h = pb->GetFloat(SL_height, t) * .5f, L = reach(lum * 2 * PI * r * 2 * h * u2m * u2m); for (int j = -1; j <= 1; j++) for (int i = 0; i < 8; i++) { float a = i * PI / 4; Point3 d(cosf(a), 0.f, sinf(a)); l.seg(W(d * r + Y * (h * j)), W(d * (r + L) + Y * (h * j))); } return; } // 원기둥: 옆으로 뻗는 선
    Matrix3 T = n->GetObjectTM(t); float sx = Length(T.GetRow(0)), sy = Length(T.GetRow(1)), w = pb->GetFloat(SL_width, t) * .5f, h = pb->GetFloat(SL_height, t) * .5f;
    if (s == 2) { if (!ext) return; float r = w * sx, L = reach(lum * PI * r * r * u2m * u2m); for (int i = -1; i <= 1; i++) for (int j = -1; j <= 1; j++) for (int k = -1; k <= 1; k++) if (i || j || k) { Point3 d = Normalize(Point3(i, j, k)); l.seg(W(d * r), W(d * (r + L))); } return; } // 공: 사방으로 뻗는 선
    if (!ext) { float a = s == 0 ? std::max(w, h) * .6f : w; for (int side = 0; side < (x.twoSided ? 2 : 1); side++) l.arrow(O, (side ? Z : -Z) * a, X, a * .2f); return; } // 네모와 원판: 몸체 크기에 맞춘 방향 화살표
    float A = (s == 0 ? 4 * w * h * sx * sy : PI * w * w * sx * sy) * u2m * u2m, dr = std::max(0.f, std::min(1.f, x.directional)), e = dr > 0 ? 1 / std::max(1.02f - dr, .02f) - 1 : 0, L = reach(lum * A * (dr > 0 ? (e + 2) * .5f : 1)); // sg_kernel.h의 방향성 식과 같다
    float th = std::min(PI / 2, 1.5f * acosf(powf(.5f, 1 / (std::max(0.f, e) + 1)))); if (x.cone < 179.5f) th = std::min(th, x.cone * .5f * PI / 180); // 빛이 닿는 가장자리: 방향성이 0이면 앞쪽 전체(180도)로 펼쳐지고, 올릴수록 좁아진다
    for (int side = 0; side < (x.twoSided ? 2 : 1); side++) { Point3 D = side ? Z : -Z; l.cur = LG; l.arrow(O, W(D * L), X * sc.x, L * .1f); int N = s == 0 ? 4 : 12; std::vector<Point3> a, b;
      for (int i = 0; i < N; i++) { Point3 c = s == 0 ? Point3((i == 0 || i == 3 ? -1 : 1) * w * sx, (i < 2 ? -1 : 1) * h * sy, 0.f) : Point3(cosf(i * 2 * PI / N) * w * sx, sinf(i * 2 * PI / N) * w * sy, 0.f); Point3 o = Length(c) > 1e-6f ? Normalize(c) : X; a.push_back(c); b.push_back(c + D * (L * cosf(th)) + o * (L * sinf(th))); }
      for (int i = 0; i < N; i++) { if (s == 0 || i % 3 == 0) l.seg(W(a[i]), W(b[i])); l.seg(W(b[i]), W(b[(i + 1) % N])); }
      for (int k = 0; k < 2; k++) { Point3 u = k ? Y : X, o(0, 0, 0); float r = k ? (s ? w : h) * sy : w * sx; const int M = 24; for (int i = 0; i <= M; i++) { float f = i * 2.f / M - 1, q = f * th; Point3 c = u * (r * f + L * sinf(q)) + D * (L * cosf(q)); if (i) l.seg(W(o), W(c)); o = c; } } } } // 화살표 끝을 지나는 두 활: 펼쳐진 각도를 보여 준다
  SkyLightObj(BOOL l) { cdLight.MakeAutoParamBlocks(this); (void)l; } ClassDesc2* cd() const override { return &cdLight; } RefTargetHandle Clone(RemapDir& r) override { return mk(new SkyLightObj(TRUE), r); } CreateMouseCallBack* GetCreateMouseCallBack() override;
  int sh() { return pb->GetInt(SL_shape, 0); } bool fixedSize() override { int s = sh(); return s == 3 || s == 4 || s == 6; }
  void shape(TimeValue t, Lines& l) override { float w = pb->GetFloat(SL_width, t) * .5f, h = pb->GetFloat(SL_height, t) * .5f; Point3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1), O(0, 0, 0); int s = sh();
    if (ies(t)) { float r = 30 / mmPerUnit(); l.ring(O, X * r, Y * r, 16); l.ring(O, X * r, Z * r, 16); return; } // IES 조명은 점처럼 빛나므로 크기 대신 작은 표시만 둔다
    if (s == 0) { l.rect(O, X * w, Y * h); float a = std::max(w, h) * .6f; l.seg(O, Z * -a); l.seg(Z * -a, Point3(a * .12f, 0.f, -a * .8f)); l.seg(Z * -a, Point3(-a * .12f, 0.f, -a * .8f)); } else if (s == 1) { l.ring(O, X * w, Y * w); l.seg(O, Z * -w); l.seg(X * -w, X * w); } else if (s == 2) { l.ring(O, X * w, Y * w); l.ring(O, X * w, Z * w); l.ring(O, Y * w, Z * w); }
    else if (s == 5) { for (int i = -1; i <= 1; i++) l.ring(Y * (h * i), X * w, Z * w); for (int i = 0; i < 4; i++) { Point3 d = (i & 1 ? Z : X) * (i & 2 ? -w : w); l.seg(d - Y * h, d + Y * h); } }
    else if (s == 6) { float r = 50; Point3 o = X * -r; for (int i = 1; i <= 24; i++) { float f = i / 24.f; Point3 q = X * (r * (2 * f - 1)) + Y * (r * .35f * sinf(f * 2 * PI)); l.seg(o, q); o = q; } l.ring(X * -r, Y * (r * .12f), Z * (r * .12f), 12); l.ring(X * r, Y * (r * .12f), Z * (r * .12f), 12); } // 스플라인 조명: 물결선과 양끝 고리
    else if (s == 4) { float r = 50; l.ring(O, X * r, Z * r, 24); for (int i = 0; i < 8; i++) { float a = i * PI / 4; Point3 d = X * cosf(a) + Z * sinf(a); l.seg(d * r * 1.3f, d * r * 1.8f); } l.ring(O, X * r, Y * r, 24); }
    else { float r = 120; l.ring(O, X * r, Y * r); for (int i = 0; i < 8; i++) { float a = i * PI / 8, b = (i + 1) * PI / 8; for (auto U : {X, Y}) l.seg(U * cosf(a) * r + Z * sinf(a) * r, U * cosf(b) * r + Z * sinf(b) * r); } l.seg(O, X * r * 1.4f); } }
  RefResult EvalLightState(TimeValue t, Interval& v, LightState* s) override { Color c = pb->GetInt(SL_colorMode, t) ? kelCol(pb->GetFloat(SL_kelvin, t)) : pb->GetColor(SL_color, t); float m = std::max(c.r, std::max(c.g, c.b)); if (m > 1) c /= m; int k = sh(); return state(t, v, s, k == 3 ? AMBIENT_LGT : k == 2 || k >= 4 ? OMNI_LGT : SPOT_LGT, c, k == 3 ? .3f : .7f); } };
class SkySunObj : public SkyLightBase<SU_enabled> { public:
  SkySunObj(BOOL) { cdSun.MakeAutoParamBlocks(this); } ClassDesc2* cd() const override { return &cdSun; } RefTargetHandle Clone(RemapDir& r) override { return mk(new SkySunObj(TRUE), r); } CreateMouseCallBack* GetCreateMouseCallBack() override; bool fixedSize() override { return true; }
  void shape(TimeValue, Lines& l) override { Point3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1), O(0, 0, 0); float r = 60; l.ring(O, X * r, Y * r); l.ring(O, X * r, Z * r); for (int i = 0; i < 8; i++) { float a = i * PI / 4; Point3 d = X * cosf(a) + Y * sinf(a); l.seg(d * r * 1.25f, d * r * 1.7f); } }
  Color glowCol(TimeValue t) override { return pb->GetInt(SU_enabled, t) ? uiCol(pb->GetColor(SU_sunColor, t) * Color(1.f, .82f, .5f)) : Color(.35f, .35f, .35f); }
  void glow(TimeValue t, INode* n, const Matrix3& m, Lines& l) override { XLight x; if (readLight(n, t, x) != LK_SKYSUN) return; Point3 d = Normalize(VectorTransform(Inverse(m), -x.sunDir)), a = fabsf(d.z) < .9f ? Point3(0, 0, 1) : Point3(1, 0, 0), u = Normalize(CrossProd(a, d)), v = CrossProd(d, u); float L = 220 * powf(std::max(.02f, std::min(200.f, x.sunMul)), .25f); // 실제로 빛이 가는 쪽(각도·날짜로 정한 해도)
    l.cur = LH; l.arrow(Point3(0, 0, 0), d * L, u, 40); l.cur = LG; for (int i = 0; i < 4; i++) { Point3 o = (i & 1 ? u : v) * (i & 2 ? 45.f : -45.f); l.arrow(o + d * 40.f, o + d * (L * .8f), u, 24); } }
  RefResult EvalLightState(TimeValue t, Interval& v, LightState* s) override { return state(t, v, s, DIRECT_LGT, pb->GetColor(SU_sunColor, t), 1); } };
class SkyMaskObj : public SkyNode<HelperObject> { public:
  SkyMaskObj(BOOL) { cdMask.MakeAutoParamBlocks(this); } ClassDesc2* cd() const override { return &cdMask; } RefTargetHandle Clone(RemapDir& r) override { return mk(new SkyMaskObj(TRUE), r); } CreateMouseCallBack* GetCreateMouseCallBack() override; bool fixedSize() override { return true; } Color col() override { return Color(.35f, .9f, .5f); } Color glowCol(TimeValue) override { return col(); }
  void glow(TimeValue t, INode* n, const Matrix3& m, Lines& l) override { if (!n->Selected()) return; Matrix3 iv = Inverse(m); for (int i = 0; i < pb->Count(SH_nodes) && i < 300; i++) if (INode* q = pb->GetINode(SH_nodes, t, i)) boxOf(q, t, iv, l); }
  void shape(TimeValue, Lines& l) override { Point3 X(1, 0, 0), Z(0, 0, 1); l.rect(Z * 60, X * 70, Z * 60); l.ring(Z * 60, X * 34, Z * 34, 24); } };
template <class Base, bool Old> class ClipObjT : public SkyNode<Base> { public: using SkyNode<Base>::pb; // 지오메트리 종류라야 재질 편집기에서 재질을 받는다. Old는 예전 장면을 읽을 때만 쓴다
  ClipObjT(BOOL l) { cd()->MakeAutoParamBlocks(this); if (!l && pb) pb->SetValue(SC_mapSize, 0, 1000 / mmPerUnit()); } ClassDesc2* cd() const override { if (Old) return &cdClipOld; return &cdClip; } RefTargetHandle Clone(RemapDir& r) override { auto* k = new ClipObjT(TRUE); this->mk(k, r); k->pb->SetValue(SC_sectionMtl, 0, pb->GetMtl(SC_sectionMtl)); return k; } /* 복사해도 재질은 같은 것을 쓴다 */ CreateMouseCallBack* GetCreateMouseCallBack() override; Color col() override { return Color(1.f, .35f, .3f); }
  Color glowCol(TimeValue) override { return col(); } void glow(TimeValue t, INode*, const Matrix3& m, Lines& l) override { Matrix3 iv = Inverse(m); int k = 0; for (INode* q : clipShapes(pb, t)) { if (++k > 300) break; boxOf(q, t, iv, l); l.seg(Point3(0, 0, 0), q->GetObjectTM(t).GetTrans() * iv); } }
  void shape(TimeValue t, Lines& l) override { float a = pb->GetFloat(SC_length, t) * .5f, b = pb->GetFloat(SC_width, t) * .5f, h = pb->GetFloat(SC_height, t); if (!clipShapes(pb, t).empty()) { Point3 X(a, 0.f, 0.f), Y(0.f, b, 0.f); l.rect(Point3(0, 0, 0), X, Y); l.seg(-X - Y, X + Y); l.seg(X - Y, Y - X); return; } /* 모양 물체를 쓰면 바닥 표시만 남긴다 */ Point3 X(a, 0.f, 0.f), Y(0.f, b, 0.f), Z(0.f, 0.f, h); l.rect(Point3(0, 0, 0), X, Y); l.rect(Z, X, Y); for (int i = 0; i < 4; i++) { Point3 c = X * (i & 1 ? 1.f : -1.f) + Y * (i & 2 ? 1.f : -1.f); l.seg(c, c + Z); } l.seg(-X - Y, X + Y); l.seg(X - Y, Y - X); } };
using SkyClipObj = ClipObjT<GeomObject, false>; void* cdClipOld_T::Create(BOOL l) { return new ClipObjT<HelperObject, true>(l); }
void* cdLight_T::Create(BOOL l) { return new SkyLightObj(l); } void* cdSun_T::Create(BOOL l) { return new SkySunObj(l); } void* cdMask_T::Create(BOOL l) { return new SkyMaskObj(l); } void* cdClip_T::Create(BOOL l) { return new SkyClipObj(l); }

// ---------------------------------------------------------------- 화면에서 끌어 만들기
CreateMouseCallBack* SkyLightObj::GetCreateMouseCallBack() { return maker(this, [](auto& k, ViewExp* v, int msg, int pt, IPoint2 m, Matrix3& mat) -> int {
  Point3 p = v->SnapPoint(m, m, nullptr, SNAP_IN_PLANE); auto pb = k.ob->pb; int s = k.ob->sh(); if (msg == MOUSE_POINT && pt == 0) { k.p0 = p; k.s0 = m; mat.SetTrans(p); if (s == 3 || s == 4) return CREATE_STOP; pb->SetValue(SL_width, 0, .01f); pb->SetValue(SL_height, 0, .01f); return TRUE; }
  Point3 d = p - k.p0; if (s == 5) { mat.SetTrans((p + k.p0) * .5f); float r = Length(d); if (r > 1e-6f) { Matrix3 q; q.IdentityMatrix(); Point3 y = d / r; q.SetRow(0, Point3(y.y, -y.x, 0.f)); q.SetRow(1, y); q.SetRow(2, Point3(0, 0, 1)); q.SetTrans((p + k.p0) * .5f); mat = q; } pb->SetValue(SL_height, 0, r); pb->SetValue(SL_width, 0, std::max(.01f, r * .05f)); } else if (s == 0) { mat.SetTrans((p + k.p0) * .5f); pb->SetValue(SL_width, 0, fabsf(d.x)); pb->SetValue(SL_height, 0, fabsf(d.y)); } else { float r = Length(d) * 2; pb->SetValue(SL_width, 0, r); pb->SetValue(SL_height, 0, r); } if (msg == MOUSE_POINT) return Length(m - k.s0) < 3 ? CREATE_ABORT : CREATE_STOP; return TRUE; }); }
CreateMouseCallBack* SkySunObj::GetCreateMouseCallBack() { return maker(this, [](auto&, ViewExp* v, int msg, int, IPoint2 m, Matrix3& mat) -> int { Point3 z = Normalize(Point3(.45f, -.55f, .7f)), x = Normalize(CrossProd(Point3(0, 1, 0), z)), y = CrossProd(z, x); mat.SetRow(0, x); mat.SetRow(1, y); mat.SetRow(2, z); mat.SetTrans(v->SnapPoint(m, m, nullptr, SNAP_IN_PLANE)); return msg == MOUSE_POINT ? CREATE_STOP : TRUE; }); } // 오후의 비스듬한 해로 시작
CreateMouseCallBack* SkyMaskObj::GetCreateMouseCallBack() { return maker(this, [](auto&, ViewExp* v, int msg, int, IPoint2 m, Matrix3& mat) -> int { mat.SetTrans(v->SnapPoint(m, m, nullptr, SNAP_IN_PLANE)); return msg == MOUSE_POINT ? CREATE_STOP : TRUE; }); }
template <class Base, bool Old> CreateMouseCallBack* ClipObjT<Base, Old>::GetCreateMouseCallBack() { return maker(this, [](auto& k, ViewExp* v, int msg, int pt, IPoint2 m, Matrix3& mat) -> int {
  auto pb = k.ob->pb; if (pt == 0) { if (msg == MOUSE_POINT) { k.p0 = v->SnapPoint(m, m, nullptr, SNAP_IN_PLANE); mat.SetTrans(k.p0); for (int i : {SC_length, SC_width, SC_height}) pb->SetValue(i, 0, .01f); } return TRUE; }
  if (pt == 1) { Point3 p = v->SnapPoint(m, m, nullptr, SNAP_IN_PLANE), d = p - k.p0; mat.SetTrans((p + k.p0) * .5f); pb->SetValue(SC_length, 0, fabsf(d.x)); pb->SetValue(SC_width, 0, fabsf(d.y)); if (msg == MOUSE_POINT) k.s0 = m; return TRUE; }
  pb->SetValue(SC_height, 0, fabsf(v->SnapLength(v->GetCPDisp(Point3(0, 0, 0), Point3(0, 0, 1), k.s0, m, TRUE)))); return msg == MOUSE_POINT ? CREATE_STOP : TRUE; }); }

// ---------------------------------------------------------------- SkyClip·SkyDecal의 재질: 물체의 재질과 패널의 재질 칸을 늘 같은 재질(인스턴스)로 둔다
static bool g_mtlBusy = false;
static Object* baseOf(INode* n) { Object* o = n ? n->GetObjectRef() : nullptr; return o ? o->FindBaseObject() : nullptr; }
static int mtlSlot(Object* o) { if (!o || o->SuperClassID() != GEOMOBJECT_CLASS_ID) return -1; return o->ClassID() == SKYCLIP_CID ? (int)SC_sectionMtl : o->ClassID() == SKYDECAL_CID ? (int)DC_decalMtl : -1; }
void helperMtlSync(Object* o, Mtl* m) { if (g_mtlBusy || !o || theHold.RestoreOrRedoing()) return; g_mtlBusy = true; for (INode* n : helperAll(o)) if (n->GetMtl() != m) n->SetMtl(m); g_mtlBusy = false; } // 재질 칸 → 물체
void helperMtlFromNode(INode* n) { // 물체 → 재질 칸. 재질 편집기에서 적용하거나 끌어다 놓으면 여기로 온다
  if (g_mtlBusy || theHold.RestoreOrRedoing()) return; Object* o = baseOf(n); int id = mtlSlot(o); IParamBlock2* p = id < 0 ? nullptr : o->GetParamBlock(0); if (!p || p->GetMtl(id) == n->GetMtl()) return; p->SetValue(id, 0, n->GetMtl()); if (p->GetDesc()) p->GetDesc()->InvalidateUI(); }
static void copyBlock(IParamBlock2* a, IParamBlock2* b) {
  for (int i = 0; i < a->NumParams(); i++) { ParamID id = a->IndextoID(i); if (b->IDtoIndex(id) < 0) continue; int ty = a->GetParameterType(id); if (ty & TYPE_TAB) { if ((ty & ~TYPE_TAB) == TYPE_INODE) { b->ZeroCount(id); for (int k = 0; k < a->Count(id); k++) if (INode* q = a->GetINode(id, 0, k)) b->Append(id, 1, &q); } continue; }
    if (Control* c = a->GetControllerByID(id)) { b->SetControllerByID(id, 0, c, FALSE); continue; }
    switch ((int)ty) { case TYPE_FLOAT: case TYPE_WORLD: b->SetValue(id, 0, a->GetFloat(id)); break; case TYPE_INT: case TYPE_BOOL: b->SetValue(id, 0, a->GetInt(id)); break; case TYPE_RGBA: b->SetValue(id, 0, a->GetColor(id)); break; case TYPE_MTL: b->SetValue(id, 0, a->GetMtl(id)); break; case TYPE_TEXMAP: b->SetValue(id, 0, a->GetTexmap(id)); break; case TYPE_INODE: b->SetValue(id, 0, a->GetINode(id)); break; } } }
void upgradeHelpers() { // 도움 물체로 저장한 예전 SkyClip, SkyDecal을 지금 종류로 바꾼다
  Interface* ip = GetCOREInterface(); std::vector<INode*> v; std::function<void(INode*)> f = [&](INode* r) { for (int i = 0; i < r->NumberOfChildren(); i++) { INode* n = r->GetChildNode(i); Object* o = baseOf(n); if (o && o->SuperClassID() == HELPER_CLASS_ID && (o->ClassID() == SKYCLIP_CID || o->ClassID() == SKYDECAL_CID)) v.push_back(n); f(n); } }; f(ip->GetRootNode()); if (v.empty()) return;
  BOOL need = GetSaveRequiredFlag(); theHold.Suspend(); std::map<Object*, Object*> made; std::vector<INode*> sel; for (INode* n : v) if (n->Selected()) { sel.push_back(n); ip->DeSelectNode(n); }
  for (INode* n : v) { Object* o = baseOf(n); Object*& q = made[o]; if (!q) { q = (Object*)ip->CreateInstance(GEOMOBJECT_CLASS_ID, o->ClassID()); if (!q) continue; IParamBlock2* b = q->GetParamBlock(0); copyBlock(o->GetParamBlock(0), b); if (o->ClassID() == SKYCLIP_CID) if (INode* z = b->GetINode(SC_shapeObject)) { b->Append(SC_shapeNodes, 1, &z); b->SetValue(SC_shapeObject, 0, (INode*)nullptr); } }
    Object* r = n->GetObjectRef(); if (r == o) n->SetObjectRef(q); else while (r && r->SuperClassID() == GEN_DERIVOB_CLASS_ID) { IDerivedObject* d = (IDerivedObject*)r; Object* z = d->GetObjRef(); if (z == o) { d->ReferenceObject(q); break; } r = z; } }
  for (auto& m : made) if (m.second) helperMtlSync(m.second, m.second->GetParamBlock(0)->GetMtl(mtlSlot(m.second))); for (INode* n : sel) ip->SelectNode(n, FALSE); theHold.Resume(); SetSaveRequiredFlag(need); logMsg(L"%d BlackBoxClip and BlackBoxDecal objects of an older scene were updated", (int)v.size()); ip->RedrawViews(ip->GetTime()); }
