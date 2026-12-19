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
  IParamBlock2* p = m->GetParamBlock(); if (msg == WM_INITDIALOG) { info(h, p); return TRUE; } if (msg != WM_COMMAND || !p) return FALSE; Interface* ip = GetCOREInterface(); int id = LOWORD(w); Object* o = (Object*)p->GetOwner();
  if (id == IDC_DC_PLACE) { putPick.v = nodesOf(o); if (!putPick.v.empty()) ip->SetPickMode(&putPick); return TRUE; }
  if (id == IDC_DC_PBR) { std::vector<std::wstring> f; if (!pickImages(h, L"Load PBR Maps: pick any one file of the set", f, false)) return TRUE; Mtl* k = (Mtl*)ip->CreateInstance(MATERIAL_CLASS_ID, SKYMTL_CID); if (!k) return TRUE; if (!loadPbr(k, f[0], false)) { k->MaybeAutoDelete(); MessageBoxW(h, L"No usable image was found.", L"BLACK BOX RENDER", MB_OK | MB_ICONINFORMATION); return TRUE; } theHold.Begin(); p->SetValue(DC_decalMtl, t, k); theHold.Accept(L"Load PBR Maps"); }
  else if (id == IDC_DC_NOMTL) { theHold.Begin(); p->SetValue(DC_decalMtl, t, (Mtl*)nullptr); theHold.Accept(L"Remove Material"); }
  else if (id == IDC_DC_LIST) pickNodes(p, DC_nodes, _M("Objects that Get the Decal")); else return FALSE;
  m->Invalidate(); info(h, p); ip->RedrawViews(t); return TRUE; }
