// SkyDecal: 표면에 붙이는 스티커. 여기서는 자리와 값만 정하고, 실제로 오려 붙이는 일은 엔진(carve.cpp)이 한다
#include "nodes.h"
#include <custcont.h>
SKY_CDX(cdDecal, descSkyDecal, "BlackBoxDecal", GEOMOBJECT_CLASS_ID, SKYDECAL_CID, TRUE)
SKY_CDX(cdDecalOld, descSkyDecalOld, "SkyDecalHelper", HELPER_CLASS_ID, SKYDECAL_CID, FALSE) // 예전 장면을 읽을 때만 쓴다(nodes.cpp의 upgradeHelpers)
class DecalProc : public LangProc { public: void DeleteThis() override {} void info(HWND h, IParamBlock2* p); void Update(TimeValue, Interval&, IParamMap2* m) override { if (m && m->GetHWnd()) info(m->GetHWnd(), m->GetParamBlock()); } INT_PTR Dlg(TimeValue t, IParamMap2* m, HWND h, UINT msg, WPARAM w, LPARAM) override; };
static DecalProc decalProc;
class DecalAcc : public PBAccessor {}; static DecalAcc decalAcc; static MtlAcc mtlAcc;
DC_BLOCK(&cdDecal, 0);
namespace oldpb { DC_BLOCK(&cdDecalOld, 0); }

// 화면에서 찍은 자리의 표면 위치와 방향
static bool surfHit(ViewExp* v, INode* n, IPoint2 at, TimeValue t, Point3& p, Point3& nn) {
  Object* o = n ? n->EvalWorldState(t).obj : nullptr; if (!geoObj(o)) return false; Ray r, q; v->MapScreenToWorldRay((float)at.x, (float)at.y, r); Matrix3 m = n->GetObjectTM(t), iv = Inverse(m); q.p = r.p * iv; q.dir = VectorTransform(iv, r.dir); float d; Point3 k; if (!((GeomObject*)o)->IntersectRay(t, q, d, k)) return false;
  p = (q.p + q.dir * d) * m; Point3 a = fabsf(k.z) < .9f ? Point3(0, 0, 1) : Point3(1, 0, 0), u = Normalize(CrossProd(a, k)), w = CrossProd(k, u); nn = Normalize(CrossProd(VectorTransform(m, u), VectorTransform(m, w))); if (DotProd(nn, r.dir) > 0) nn = -nn; return true; }
static Matrix3 faceTM(Point3 p, Point3 z) { // 벽에서는 위쪽이 하늘을 보고, 바닥에서는 월드 축을 따른다
  Point3 y = fabsf(z.z) > .98f ? Point3(0, 1, 0) : Point3(0, 0, 1); Point3 x = Normalize(CrossProd(y, z)); y = CrossProd(z, x); Matrix3 m; m.IdentityMatrix(); m.SetRow(0, x); m.SetRow(1, y); m.SetRow(2, z); m.SetTrans(p); return m; }
struct GeomOnly : PickNodeCallback { BOOL Filter(INode* n) override { return geoObj(n->EvalWorldState(GetCOREInterface()->GetTime()).obj); } }; static GeomOnly geomOnly;

template <class Base, bool Old> class DecalObjT : public SkyNode<Base> { public: using SkyNode<Base>::pb;
  DecalObjT(BOOL l) { cd()->MakeAutoParamBlocks(this); if (!l && pb) { float u = 1000 / mmPerUnit(); pb->SetValue(DC_width, 0, u * .5f); pb->SetValue(DC_length, 0, u * .5f); pb->SetValue(DC_depth, 0, u * .2f); } }
  ClassDesc2* cd() const override { if (Old) return &cdDecalOld; return &cdDecal; } RefTargetHandle Clone(RemapDir& r) override { auto* k = new DecalObjT(TRUE); this->mk(k, r); k->pb->SetValue(DC_decalMtl, 0, pb->GetMtl(DC_decalMtl)); return k; } /* 복사해도 재질은 같은 것을 쓴다 */ CreateMouseCallBack* GetCreateMouseCallBack() override; Color col() override { return Color(.35f, .75f, 1.f); } Color glowCol(TimeValue) override { return Color(.35f, .75f, 1.f); }
  void shape(TimeValue t, Lines& l) override {
    float hw = pb->GetFloat(DC_width, t) * .5f, hh = pb->GetFloat(DC_length, t) * .5f, hd = pb->GetFloat(DC_depth, t) * .5f, bd = pb->GetFloat(DC_bend, t) * PI / 180; int ax = pb->GetInt(DC_bendAxis, t); float R = fabsf(bd) > 1e-4f ? 2 * (ax ? hh : hw) / bd : 0;
    auto at = [&](float x, float y, float z) { Point3 p(x * hw, y * hh, z * hd); if (R != 0) { float& a = ax ? p.y : p.x; float th = a / fabsf(R), r = R > 0 ? p.z + R : -R - p.z; a = sinf(th) * r; p.z = R > 0 ? cosf(th) * r - R : -R - cosf(th) * r; } return p; }; // carve.cpp의 Proj::back과 같은 식
    auto edge = [&](Point3 a, Point3 b) { int n = R != 0 && fabsf(ax ? a.y - b.y : a.x - b.x) > 0 ? 16 : 1; Point3 o = at(a.x, a.y, a.z); for (int i = 1; i <= n; i++) { Point3 q = a + (b - a) * ((float)i / n); q = at(q.x, q.y, q.z); l.seg(o, q); o = q; } };
    for (float z : {0.f, 1.f, -1.f}) { edge(Point3(-1.f, -1.f, z), Point3(1.f, -1.f, z)); edge(Point3(1.f, -1.f, z), Point3(1.f, 1.f, z)); edge(Point3(1.f, 1.f, z), Point3(-1.f, 1.f, z)); edge(Point3(-1.f, 1.f, z), Point3(-1.f, -1.f, z)); } for (int i = 0; i < 4; i++) { float x = i & 1 ? 1.f : -1.f, y = i & 2 ? 1.f : -1.f; l.seg(at(x, y, -1), at(x, y, 1)); }
    edge(Point3(0.f, .2f, 0.f), Point3(0.f, .8f, 0.f)); edge(Point3(0.f, .8f, 0.f), Point3(-.12f, .62f, 0.f)); edge(Point3(0.f, .8f, 0.f), Point3(.12f, .62f, 0.f)); // 그림의 위쪽
    l.arrow(at(0, 0, 0), at(0, 0, 0) + Point3(0.f, 0.f, hd * 1.6f), Point3(1, 0, 0), hd * .4f); } };
using SkyDecalObj = DecalObjT<GeomObject, false>; void* cdDecal_T::Create(BOOL l) { return new SkyDecalObj(l); } void* cdDecalOld_T::Create(BOOL l) { return new DecalObjT<HelperObject, true>(l); }
// 물체 위를 누르면 그 면에 붙고, 끌면 크기가 정해진다
template <class Base, bool Old> CreateMouseCallBack* DecalObjT<Base, Old>::GetCreateMouseCallBack() { return maker(this, [](auto& k, ViewExp* v, int msg, int pt, IPoint2 m, Matrix3& mat) -> int {
  static Point3 X, Y, Z; auto pb = k.ob->pb; TimeValue t = GetCOREInterface()->GetTime(); if (pt == 0) { Point3 p, n; INode* q = GetCOREInterface()->PickNode(v->GetHWnd(), m, &geomOnly); if (!q || !surfHit(v, q, m, t, p, n)) { Matrix3 c; v->GetConstructionTM(c); p = v->SnapPoint(m, m, nullptr, SNAP_IN_PLANE); n = Normalize(c.GetRow(2)); p = p * c; } mat = faceTM(p, n); k.p0 = p; k.s0 = m; X = mat.GetRow(0); Y = mat.GetRow(1); Z = n; return TRUE; }
  Ray r; v->MapScreenToWorldRay((float)m.x, (float)m.y, r); float dn = DotProd(r.dir, Z); if (fabsf(dn) > 1e-5f && Length(m - k.s0) > 3) { Point3 d = r.p + r.dir * (DotProd(k.p0 - r.p, Z) / dn) - k.p0; pb->SetValue(DC_width, 0, std::max(1e-3f, 2 * fabsf(DotProd(d, X)))); pb->SetValue(DC_length, 0, std::max(1e-3f, 2 * fabsf(DotProd(d, Y)))); } return msg == MOUSE_POINT ? CREATE_STOP : TRUE; }); }

std::vector<INode*> helperAll(Object* o) { struct E : DependentEnumProc { std::vector<INode*> v; Object* o; int proc(ReferenceMaker* r) override { if (r->SuperClassID() == BASENODE_CLASS_ID) { INode* q = (INode*)r; if (q->GetObjectRef() && q->GetObjectRef()->FindBaseObject() == o && std::find(v.begin(), v.end(), q) == v.end()) v.push_back(q); } return DEP_ENUM_CONTINUE; } } e; e.o = o; o->DoEnumDependents(&e); return e.v; }
static std::vector<INode*> nodesOf(Object* o) { std::vector<INode*> v = helperAll(o), s; for (INode* q : v) if (q->Selected()) s.push_back(q); return s.empty() ? v : s; }
std::vector<INode*> helperNodes(Object* o) { return nodesOf(o); }
struct PutPick : PickModeCallback { std::vector<INode*> v; IPoint2 at;
  BOOL HitTest(IObjParam* ip, HWND h, ViewExp*, IPoint2 m, int) override { at = m; return ip->PickNode(h, m, &geomOnly) != nullptr; }
  BOOL Pick(IObjParam* ip, ViewExp* w) override { TimeValue t = ip->GetTime(); INode* n = w && w->IsAlive() ? w->GetClosestHit() : nullptr; Point3 p, z; if (!n || v.empty() || !surfHit(w, n, at, t, p, z)) return FALSE; theHold.Begin(); for (INode* q : v) { Matrix3 m = faceTM(p, z); q->SetNodeTM(t, m); } theHold.Accept(L"Place Decal"); ip->RedrawViews(t); return TRUE; }
  BOOL RightClick(IObjParam*, ViewExp*) override { return TRUE; } PickNodeCallback* GetFilter() override { return &geomOnly; } void EnterMode(IObjParam* ip) override { ip->PushPrompt(TW(_M("Click the place to put the decal"))); } void ExitMode(IObjParam* ip) override { v.clear(); ip->PopPrompt(); } };
static PutPick putPick; PickModeCallback* decalPick() { return putPick.v.empty() ? nullptr : &putPick; }
INode* decalAt(IPoint2 a, IPoint2 b) { // 지금 보는 뷰의 두 자리를 끌어서 만든 것과 같다
  Interface* ip = GetCOREInterface(); ViewExp& v = ip->GetActiveViewExp(); SkyDecalObj* o = (SkyDecalObj*)ip->CreateInstance(GEOMOBJECT_CLASS_ID, SKYDECAL_CID); if (!o || !v.IsAlive()) return nullptr; Matrix3 m; m.IdentityMatrix(); CreateMouseCallBack* c = o->GetCreateMouseCallBack(); c->proc(&v, MOUSE_POINT, 0, 0, a, m); c->proc(&v, MOUSE_POINT, 1, 0, b, m); INode* n = ip->CreateObjectNode(o); n->SetNodeTM(ip->GetTime(), m); ip->RedrawViews(ip->GetTime()); return n; }
void DecalProc::info(HWND h, IParamBlock2* p) { if (!GetDlgItem(h, IDC_DC_INFO)) return; Mtl* m = p->GetMtl(DC_decalMtl); SetDlgItemTextW(h, IDC_DC_INFO, m ? (L"Uses: " + wstr(m->GetName().data())).c_str() : L"Uses: Color and Color Map"); }
INT_PTR DecalProc::Dlg(TimeValue t, IParamMap2* m, HWND h, UINT msg, WPARAM w, LPARAM) {
  IParamBlock2* p = m->GetParamBlock(); if (msg == WM_INITDIALOG) { info(h, p); mtlDrag(h, p, DC_decalMtl); return TRUE; } if (msg != WM_COMMAND || !p) return FALSE; Interface* ip = GetCOREInterface(); int id = LOWORD(w); Object* o = (Object*)p->GetOwner();
  if (id == IDC_DC_PLACE) { putPick.v = nodesOf(o); if (!putPick.v.empty()) ip->SetPickMode(&putPick); return TRUE; }
  if (id == IDC_DC_PBR) { std::vector<std::wstring> f; if (!pickImages(h, L"Load PBR Maps: pick any one file of the set", f, false)) return TRUE; Mtl* k = (Mtl*)ip->CreateInstance(MATERIAL_CLASS_ID, SKYMTL_CID); if (!k) return TRUE; if (!loadPbr(k, f[0], false)) { k->MaybeAutoDelete(); MessageBoxW(h, L"No usable image was found.", L"BLACK BOX RENDER", MB_OK | MB_ICONINFORMATION); return TRUE; } theHold.Begin(); p->SetValue(DC_decalMtl, t, k); theHold.Accept(L"Load PBR Maps"); }
  else if (id == IDC_DC_EDIT) mtlToEditor(p->GetMtl(DC_decalMtl));
  else if (id == IDC_DC_NOMTL) { theHold.Begin(); p->SetValue(DC_decalMtl, t, (Mtl*)nullptr); theHold.Accept(L"Remove Material"); }
  else if (id == IDC_DC_LIST) pickNodes(p, DC_nodes, _M("Objects that Get the Decal")); else return FALSE;
  m->Invalidate(); info(h, p); ip->RedrawViews(t); return TRUE; }

// ---------------------------------------------------------------- V-Ray·Corona 데칼 읽기
static const Class_ID kVRayDecal(0x598f50c6, 0x2fad0247);
DecalKind decalKind(Object* o, TimeValue t) {
  if (!o || o->SuperClassID() != GEOMOBJECT_CLASS_ID) return DK_NONE; Class_ID c = o->ClassID(); if (c == kVRayDecal) return DK_VRAY; if (c == SKYDECAL_CID) return DK_NONE; MSTR s; o->GetClassName(s, false); std::wstring cls = s.data() ? s.data() : L"";
  if (c.PartA() != 0xffffffff && cls != L"CoronaDecal" && cls != L"CDecal" && cls.rfind(L"Missing", 0) != 0) return DK_NONE; Props p(o, t); return p.cls == L"CDecal" || coronaObj(p, GEOMOBJECT_CLASS_ID) == CO_DECAL ? DK_CORONA : DK_NONE; }
// V-Ray 데칼의 제외·포함 목록은 값 블록이 아니라 물체 안에 들어 있어서 스크립트로 읽는다
static void decalList(INode* n, const wchar_t* expr, std::vector<INode*>& out) {
  wchar_t b[600]; swprintf_s(b, L"(local o = maxOps.getNodeByHandle %u; local s = \"\"; local a = try (%s) catch (undefined); if classOf a == Array do for q in a where isValidNode q do s += (q.inode.handle as string) + \" \"; s)", (unsigned)n->GetHandle(), expr);
  std::wstring r = runMxs(b); const wchar_t* c = r.c_str(); for (;;) { wchar_t* e = nullptr; unsigned long h = wcstoul(c, &e, 10); if (e == c) break; c = e; if (INode* q = GetCOREInterface()->GetINodeByHandle(h)) out.push_back(q); } }
DecalKind readDecal(INode* n, TimeValue t, XDecal& x) {
  Object* o = n && n->GetObjectRef() ? n->GetObjectRef()->FindBaseObject() : nullptr; DecalKind k = decalKind(o, t); x = XDecal(); if (k == DK_NONE) return k; Props p(o, t);
  if (k == DK_VRAY) { // 상자는 물체 원점에서 +Z로 깊이만큼 올라가 있고, 투영 오프셋(깊이의 %)만큼 내려온다. 굽힘은 원점 높이의 너비를 호의 길이로 삼는다
    auto off = p.find(L"projection_offset_%"); if (!off) off = p.find(18); float w = p.F(L"width"), d = p.F(L"projection_depth"), bd = std::max(0.f, p.F(L"bend")); x.on = p.I(L"enabled", 1) != 0; x.h = p.F(L"length"); x.depth = d; x.zc = d * (.5f - p.f(off, 0) / 100); x.bend = bd;
    x.w = std::max(w * .05f, w + bd * PI / 180 * x.zc); /* BlackBoxDecal은 상자 가운데 높이의 너비를 호의 길이로 삼는다 */ x.angle = p.F(L"normal_angle", 90); x.both = p.I(L"back_side", 1) != 0; x.order = std::max(1, std::min(9999, p.I(L"order") + 1)); x.mask = p.T(L"mask");
    if (p.I(L"fade_out")) x.notes.push_back(L"Decal angle fade is not converted: "); int ty = p.I(L"exclude_type"); if (ty > 1) x.notes.push_back(L"Decal exclusion by layer or object ID is not converted: "); else { decalList(n, ty ? L"o.includeList" : L"o.excludeList", x.nodes); x.exclude = !ty && !x.nodes.empty(); }
    x.ok = w > 0 && x.h > 0 && d > 0; return k; }
  x.missing = p.missing; if (p.missing) return k; // Corona가 없으면 값의 이름을 알 수 없어 읽지 못한다
  // Corona 데칼: 값을 이름으로 찾는다. 상자는 투영이 원점에서 시작하면 Pivot Offset 0, 원점에서 끝나면 1이다(기본 0.3). 상자 모양을 물체에서 읽을 수 있으면 그것을 믿는다
  auto num = [](int ty) { int b = base_type((ParamType2)ty); return !is_tab((ParamType2)ty) && (b == TYPE_FLOAT || b == TYPE_WORLD || b == TYPE_ANGLE || b == TYPE_INT || b == TYPE_BOOL || b == TYPE_PCNT_FRAC); };
  auto pick = [&](int kind, std::initializer_list<const wchar_t*> has, std::initializer_list<const wchar_t*> no = {}) -> const Props::E* { // kind 0 숫자, 1 맵, 2 물체 목록. 맞는 이름이 여럿이면 가장 짧은 것
    const Props::E* best = nullptr; const std::wstring* bn = nullptr; for (auto& q : p.byName) { int ty = q.second.type, b = base_type((ParamType2)ty); bool tb = is_tab((ParamType2)ty) != 0; if (kind == 0 ? !num(ty) : kind == 1 ? (tb || b != TYPE_TEXMAP) : (!tb || b != TYPE_INODE)) continue;
      bool ok = true; for (auto h : has) ok &= q.first.find(h) != std::wstring::npos; for (auto h : no) ok &= q.first.find(h) == std::wstring::npos; if (ok && (!best || q.first.size() < bn->size() || (q.first.size() == bn->size() && q.first < *bn))) { best = &q.second; bn = &q.first; } } return best; };
  auto deg = [&](const Props::E* e, float d) { return p.f(e, d) * (e && base_type((ParamType2)e->type) == TYPE_ANGLE ? 57.29578f : 1.f); };
  float w = p.F(L"sizex"), h = p.F(L"sizey"), bw = 0, bh = 0; if (w <= 0) w = p.f(pick(0, {L"width"}, {L"bend"}), 0); if (h <= 0) h = p.f(pick(0, {L"height"}, {L"bend"}), 0); float d = p.f(pick(0, {L"depth"}, {L"blur"}), 0); auto pv = pick(0, {L"pivot"});
  for (auto& q : p.byName) { size_t at = q.first.find(L"bend"); if (at == std::wstring::npos || !num(q.second.type) || base_type((ParamType2)q.second.type) == TYPE_BOOL) continue; std::wstring r = q.first; r.erase(at, 4); bool len = r.find(L'y') != std::wstring::npos || r.find(L'v') != std::wstring::npos || r.find(L"hei") != std::wstring::npos; (len ? bh : bw) = deg(&q.second, 0); }
  if (fabsf(bh) > fabsf(bw)) { x.bend = bh; x.axis = 1; } else x.bend = bw; if (bw != 0 && bh != 0) x.notes.push_back(L"Decal bends two ways; only the larger bend was kept: ");
  float a = deg(pick(0, {L"angle"}, {L"blur", L"bend", L"fade"}), 90); x.angle = std::min(90.f, a); x.both = a > 90.5f; auto on = p.find(L"on"); if (!on) on = p.find(L"enabled"); x.on = p.f(on, 1) != 0;
  auto mk = pick(1, {L"mask"}), ms = pick(0, {L"mask"}, {L"id", L"affect"}); if (mk && (!ms || p.f(ms, 1) != 0)) x.mask = p.tex(mk); // Mask Source가 재질이면 재질의 불투명도를 그대로 쓴다
  auto li = pick(2, {L"exclude"}); if (!li) li = pick(2, {L"include"}); if (li) { for (int i = 0; i < p.count(li); i++) { ReferenceTarget* r = p.ref(li, i); if (r && r->SuperClassID() == BASENODE_CLASS_ID) x.nodes.push_back((INode*)r); } } else decalList(n, L"o.excludeList", x.nodes);
  x.exclude = !x.nodes.empty() && p.f(pick(0, {L"include"}, {L"exclude"}), 0) == 0;
  Box3 b; ObjectState os = n->EvalWorldState(t); if (os.obj) os.obj->GetDeformBBox(t, b); Point3 bs = b.IsEmpty() ? Point3(0, 0, 0) : b.Width(); bool box = bw == 0 && bh == 0 && bs.x > 0 && bs.y > 0 && bs.z > 0 && (w <= 0 || fabsf(bs.x - w) < .02f * w) && (h <= 0 || fabsf(bs.y - h) < .02f * h);
  if (box) { if (w <= 0) w = bs.x; if (h <= 0) h = bs.y; if (d <= 0) d = bs.z; } x.zc = box && fabsf(bs.z - d) < .02f * d ? b.Center().z : d * (p.f(pv, .3f) - .5f); x.w = w; x.h = h; x.depth = d; x.ok = w > 0 && h > 0 && d > 0; return k; }
