// SkyCamera: 투시·직교, 수직 보정, 초점과 흐림, 노출을 한곳에서 다루는 카메라
#include "nodes.h"
#include <ISceneEventManager.h>
#include <control.h>
#include <gencam.h>
#include <custcont.h>
SKY_CD(cdCam, descSkyCam, SkyCamObj, "BlackBoxCamera", CAMERA_CLASS_ID, SKYCAM_CID)
static Matrix3 nodeTM(INode* n, TimeValue t, Interval* iv = nullptr) { // 물체가 더하는 보정(수직 보정)을 뺀 카메라 자세. 축은 길이 1로 맞춘다
  Matrix3 o, q; o.IdentityMatrix(); o.PreTranslate(n->GetObjOffsetPos()); PreRotateMatrix(o, n->GetObjOffsetRot()); o = o * n->GetNodeTM(t, iv);
  Point3 z = Normalize(o.GetRow(2)), x = o.GetRow(0); x = Normalize(x - z * DotProd(x, z)); Point3 y = CrossProd(z, x);
  q.IdentityMatrix(); q.SetRow(0, x); q.SetRow(1, y); q.SetRow(2, z); q.SetTrans(o.GetTrans()); return q; }
static INode* nodeOf(ReferenceTarget* o) {
  struct E : DependentEnumProc { INode* n = nullptr; int proc(ReferenceMaker* r) override { if (r->SuperClassID() == BASENODE_CLASS_ID) { INode* q = (INode*)r; Object* b = q->GetObjectRef(); if (b && q->GetParentNode() && q->GetTMController() && b->FindBaseObject()->ClassID() == SKYCAM_CID) { n = q; return DEP_ENUM_HALT; } } return DEP_ENUM_CONTINUE; } } e;
  o->DoEnumDependents(&e); return e.n; }
void camStraight(CamView& c, Point3 ex, Point3 ey) {
  Point3 f = -c.M.GetRow(2); ex = Normalize(ex); ey = Normalize(ey - ex * DotProd(ex, ey)); Point3 nf = CrossProd(ey, ex); float k = DotProd(f, nf); if (k < .05f) return; // 세운 화면에서도 가운데 물체의 크기가 그대로이도록 화각을 1/k로 맞춘다
  c.tanX /= k; c.sx += DotProd(f, ex) / k / c.tanX; c.sy += DotProd(f, ey) / k / c.tanX; c.focus *= k; c.M.SetRow(0, ex); c.M.SetRow(1, ey); c.M.SetRow(2, -nf); }
static bool uprightAxes(const Matrix3& m, float amount, Point3& ex, Point3& ey) { // 세로선이 곧게 서는 화면의 축. 거의 수직으로 내려다보면 보정하지 않는다
  Point3 f = -m.GetRow(2); float h = sqrtf(f.x * f.x + f.y * f.y); if (h < .17f || amount <= 0) return false;
  Point3 l(f.x / h, f.y / h, 0.f); float a = atan2f(f.z, h) * (1 - std::min(1.f, amount)); Point3 nf = l * cosf(a) + Point3(0.f, 0.f, sinf(a)); ex = Normalize(CrossProd(l, Point3(0, 0, 1))); ey = CrossProd(ex, nf); return true; }

class CamAcc : public PBAccessor { public: void Set(PB2Value& v, ReferenceMaker* o, ParamID id, int, TimeValue t) override; }; static CamAcc camAcc;
class CamProc : public LangProc { public:
  void DeleteThis() override {} void info(HWND h, IParamBlock2* p, TimeValue t); void Update(TimeValue t, Interval&, IParamMap2* m) override { info(m->GetHWnd(), m->GetParamBlock(), t); }
  INT_PTR Dlg(TimeValue t, IParamMap2* m, HWND h, UINT msg, WPARAM w, LPARAM l) override; };
static CamProc camProc;
CA_BLOCK(&cdCam, 0);

class SkyCamObj : public SkyNode<GenCamera> { public: // MAXScript는 모든 카메라를 GenCamera로 보고 부르므로 CameraObject에서 바로 물려받으면 안 된다
  SkyCamObj(BOOL l) { cdCam.MakeAutoParamBlocks(this); if (!l && pb) { float u = 1 / mmPerUnit(); pb->SetValue(CA_focusDist, 0, 3000 * u); pb->SetValue(CA_orthoWidth, 0, 10000 * u); pb->SetValue(CA_nearClip, 0, 10 * u); pb->SetValue(CA_farClip, 0, 1e6f * u); } camInit(); }
  ClassDesc2* cd() const override { return &cdCam; } RefTargetHandle Clone(RemapDir& r) override { return mk(new SkyCamObj(TRUE), r); } CreateMouseCallBack* GetCreateMouseCallBack() override; Color col() override { return Color(.45f, .75f, 1.f); }
  Matrix3 baseTM(INode* n, TimeValue t) override { return nodeTM(n, t); }
  float F(int i, TimeValue t) { return pb->GetFloat(i, t); } int I(int i, TimeValue t = 0) { return pb->GetInt(i, t); }
  float tanX(TimeValue t) { return F(CA_film, t) * .5f / std::max(.01f, F(CA_focal, t)); }
  float focus(INode* n, TimeValue t, Interval* iv = nullptr) { // 카메라가 보는 방향으로 잰 초점 거리
    int m = I(CA_focusMode); INode* q = m == 2 ? pb->GetINode(CA_focusNode, t) : m == 0 && n ? n->GetTarget() : nullptr;
    if (q && n) { Matrix3 c = nodeTM(n, t, iv); Point3 p = q->GetNodeTM(t, iv).GetTrans();
      if (m == 2) if (Object* o = q->EvalWorldState(t).obj) { Box3 b; o->GetDeformBBox(t, b); if (!b.IsEmpty()) p = b.Center() * q->GetObjectTM(t, iv); }
      float d = DotProd(c.GetTrans() - p, c.GetRow(2)); if (d > 1e-4f) return d; }
    return std::max(1e-4f, F(CA_focusDist, t)); }
  float lens(TimeValue t, float fd) { // 렌즈 반경(장면 단위)
    if (!I(CA_dof)) return 0; bool ort = I(CA_type) != 0; float k = F(CA_blurMul, t), tx = ort ? F(CA_orthoWidth, t) * .5f : tanX(t); if (I(CA_blurMode)) return k * F(CA_blurSize, t) * .01f * tx * (ort ? 1.f : fd);
    float f = F(CA_focal, t) / mmPerUnit(); return k * f / std::max(.05f, F(CA_fstop, t)) * .5f; }
  void sharp(TimeValue t, float fd, float& a, float& b) { // 흐림이 화면 폭의 1/1500보다 작은 범위
    float R = lens(t, fd), c = 1.f / 1500; a = 0; b = 1e30f; if (R <= 0) return; if (I(CA_type)) { float q = c * F(CA_orthoWidth, t) * .5f * fd / R; a = std::max(0.f, fd - q); b = fd + q; return; }
    float H = R / (c * tanX(t)); a = H * fd / (H + fd); b = fd < H ? H * fd / (H - fd) : 1e30f; }
  bool straight(const Matrix3& m, TimeValue t, Point3& ex, Point3& ey) { return !I(CA_type) && I(CA_autoVertical) && uprightAxes(m, F(CA_verticalAmount, t), ex, ey); }
  bool view(INode* n, TimeValue t, CamView& c, Interval* iv = nullptr) {
    c = CamView(); c.M = nodeTM(n, t, iv); c.ortho = I(CA_type) != 0; c.tanX = c.ortho ? F(CA_orthoWidth, t) * .5f : tanX(t); c.focus = focus(n, t); c.lens = lens(t, c.focus); c.blades = I(CA_blades); c.rot = F(CA_bladeRot, t) * PI / 180;
    Point3 x, y; if (straight(c.M, t, x, y)) camStraight(c, x, y); c.sx += F(CA_shiftX, t) * .02f; c.sy += F(CA_shiftY, t) * .02f;
    if (I(CA_useExposure)) { float N = F(CA_fstop, t); c.ev = log2f(N * N * F(CA_shutter, t) * 100 / std::max(.01f, F(CA_iso, t))) - F(CA_ev, t); } if (I(CA_clip)) { c.nearC = F(CA_nearClip, t); c.farC = F(CA_farClip, t); } return true; }

  // ---- 뷰포트가 같은 그림을 보여 주도록, 물체 변환에 기울인 축을 더한다(Physical Camera와 같은 방법)
  bool vpTM(INode* n, TimeValue t, Matrix3& o, Interval& iv) {
    Matrix3 m = nodeTM(n, t, &iv); CamView c; view(n, t, c, &iv); if (c.sx == 0 && c.sy == 0 && c.M.Equals(m, 1e-7f)) return false; Matrix3 w = c.M;
    if (c.ortho) w.SetTrans(w.GetTrans() + w.GetRow(0) * (c.sx * c.tanX) + w.GetRow(1) * (c.sy * c.tanX)); else w.SetRow(2, (w.GetRow(2) - w.GetRow(0) * (c.sx * c.tanX) - w.GetRow(1) * (c.sy * c.tanX)) * (tanX(t) / c.tanX));
    o = w * Inverse(m); return true; }
  Matrix3 sent; bool told = false;
  ObjectState Eval(TimeValue t) override { ObjectState s(this); if (!pb) return s; INode* n = nodeOf(this); if (!n) return s; Interval iv = FOREVER; pb->GetValidity(t, iv); Matrix3 o; if (vpTM(n, t, o, iv)) s.SetTM(&o, iv); return s; }
  Interval ObjectValidity(TimeValue t) override { Interval v = FOREVER; if (!pb) return v; INode* n = nodeOf(this); if (!n) return NEVER; pb->GetValidity(t, v); if (I(CA_autoVertical)) n->GetNodeTM(t, &v); return v; }
  void moved(INode* n) { if (I(CA_type) || !I(CA_autoVertical)) return; Matrix3 m = nodeTM(n, GetCOREInterface()->GetTime()); if (told && m.Equals(sent, 1e-6f)) return; told = true; sent = m; NotifyDependents(FOREVER, PART_TM | PART_OBJ, REFMSG_CHANGE); } /* 계산한 자세가 아니라 알린 자세와 견준다. 노드가 다 만들어지기 전에 계산된 결과가 남아 뷰에 보정이 빠지던 문제 */

  // ---- CameraObject
  RefResult EvalCameraState(TimeValue t, Interval& v, CameraState* s) override { s->isOrtho = I(CA_type) != 0; s->fov = GetFOV(t, v); s->tdist = GetTDist(t, v); s->horzLine = 0; s->manualClip = I(CA_clip); s->hither = F(CA_nearClip, t); s->yon = F(CA_farClip, t); s->nearRange = 0; s->farRange = 1000; pb->GetValidity(t, v); return REF_SUCCEED; }
  void SetOrtho(BOOL b) override { pb->SetValue(CA_type, 0, b ? 1 : 0); } BOOL IsOrtho() override { return I(CA_type) != 0; }
  void SetFOV(TimeValue t, float f) override { float k = tanf(std::max(1e-5f, std::min(3.14f, f)) * .5f); Interval v; if (I(CA_type)) pb->SetValue(CA_orthoWidth, t, 2 * GetTDist(t, v) * k); else pb->SetValue(CA_focal, t, F(CA_film, t) * .5f / (k * stretch(t))); }
  float stretch(TimeValue t) { if (F(CA_shiftX, t) == 0 && F(CA_shiftY, t) == 0) return 1; INode* n = nodeOf(this); if (!n) return 1; CamView c; view(n, t, c); return Length(c.M.GetRow(2) - c.M.GetRow(0) * (c.sx * c.tanX) - c.M.GetRow(1) * (c.sy * c.tanX)) * tanX(t) / c.tanX; } // 3ds Max가 기울인 축의 길이를 1로 줄이므로 화각에서 그만큼 나눠 준다
  float GetFOV(TimeValue t, Interval& v) override { pb->GetValidity(t, v); return 2 * atanf(I(CA_type) ? F(CA_orthoWidth, t) * .5f / GetTDist(t, v) : tanX(t) / stretch(t)); } // 직교도 각도로 돌려준다: 폭 = 2 x 대상 거리 x tan(각도 / 2)
  void SetTDist(TimeValue t, float f) override { pb->SetValue(CA_focusDist, t, f); } float GetTDist(TimeValue t, Interval& v) override { pb->GetValidity(t, v); return std::max(1e-4f, F(CA_focusDist, t)); }
  int GetManualClip() override { return I(CA_clip); } void SetManualClip(int b) override { pb->SetValue(CA_clip, 0, b ? 1 : 0); }
  float GetClipDist(TimeValue t, int w, Interval& v) override { pb->GetValidity(t, v); return F(w == CAM_HITHER_CLIP ? CA_nearClip : CA_farClip, t); } void SetClipDist(TimeValue t, int w, float f) override { pb->SetValue(w == CAM_HITHER_CLIP ? CA_nearClip : CA_farClip, t, f); }
  void SetEnvRange(TimeValue, int, float) override {} float GetEnvRange(TimeValue, int w, Interval&) override { return w == ENV_NEAR_RANGE ? 0.f : 1000.f; } void SetEnvDisplay(BOOL, int) override {} BOOL GetEnvDisplay() override { return FALSE; } void RenderApertureChanged(TimeValue) override {}
  void UpdateTargDistance(TimeValue t, INode* n) override { if (!n->GetTarget()) return; float d = Length(nodeTM(n, t).GetTrans() - n->GetTarget()->GetNodeTM(t).GetTrans()); if (fabsf(d - F(CA_focusDist, t)) > 1e-4f * d) { theHold.Suspend(); pb->SetValue(CA_focusDist, t, d); theHold.Resume(); } }

  // ---- GenCamera
  GenCamera* NewCamera(int) override { return new SkyCamObj(FALSE); } void SetConeState(int) override {} int GetConeState() override { return 0; } void SetHorzLineState(int) override {} int GetHorzLineState() override { return 0; } void Enable(int) override {} BOOL SetFOVControl(Control*) override { return FALSE; } Control* GetFOVControl() override { return nullptr; } void SetFOVType(int) override {} int GetFOVType() override { return 0; /* 가로 기준 */ }
  int Type() override { INode* n = nodeOf(this); return n && n->GetTarget() ? TARGETED_CAMERA : FREE_CAMERA; } void SetType(int) override {} void SetDOFEnable(TimeValue t, BOOL b) override { pb->SetValue(CA_dof, t, b ? 1 : 0); } BOOL GetDOFEnable(TimeValue, Interval&) override { return I(CA_dof); } void SetDOFFStop(TimeValue t, float f) override { pb->SetValue(CA_fstop, t, f); } float GetDOFFStop(TimeValue t, Interval& v) override { pb->GetValidity(t, v); return F(CA_fstop, t); }

  // ---- 그리기
  void shape(TimeValue, Lines&) override {}
  void GetDeformBBox(TimeValue, Box3& b, Matrix3* m, BOOL) override { b.Init(); float r = 100 / mmPerUnit(); for (int i = 0; i < 8; i++) { Point3 p(i & 1 ? r : -r, i & 2 ? r : -r, i & 4 ? r : -r); b += m ? p * *m : p; } }
  void glow(TimeValue t, INode* n, const Matrix3& m, Lines& l) override {
    Point3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1), O(0, 0, 0); float fd = focus(n, t), u = std::min(fd * .12f, 250 / mmPerUnit()); l.cur = LB; // 몸체: 상자와 렌즈
    l.rect(Z * (u * 1.6f), X * (u * .45f), Y * (u * .55f)); l.rect(Z * (u * .4f), X * (u * .45f), Y * (u * .55f)); for (int i = 0; i < 4; i++) { Point3 c = X * (i & 1 ? u * .45f : -u * .45f) + Y * (i & 2 ? u * .55f : -u * .55f); l.seg(c + Z * (u * .4f), c + Z * (u * 1.6f)); }
    l.ring(O, X * (u * .4f), Y * (u * .4f), 16); l.ring(Z * (u * .4f), X * (u * .28f), Y * (u * .28f), 16); l.seg(X * (u * .4f), Z * (u * .4f) + X * (u * .28f)); l.seg(X * (-u * .4f), Z * (u * .4f) - X * (u * .28f)); l.seg(Y * (u * .55f) + Z * u, Y * (u * .95f) + Z * u);
    CamView c; view(n, t, c); Matrix3 iv = Inverse(m); Interface* ip = GetCOREInterface(); float as = (float)std::max(1, ip->GetRendHeight()) / std::max(1, ip->GetRendWidth());
    auto at = [&](float x, float y, float d) { Point3 p((x + c.sx) * c.tanX, (y * as + c.sy) * c.tanX, -1.f), q = c.ortho ? Point3(p.x, p.y, -d) : p * d; return (q * c.M) * iv; };
    auto plane = [&](float d, bool dash) { Point3 a[4] = {at(-1, -1, d), at(1, -1, d), at(1, 1, d), at(-1, 1, d)}; for (int i = 0; i < 4; i++) { if (!dash) { l.seg(a[i], a[(i + 1) & 3]); continue; } Point3 e = a[(i + 1) & 3] - a[i]; for (int k = 0; k < 12; k++) l.seg(a[i] + e * (k / 12.f), a[i] + e * ((k + .5f) / 12)); } };
    bool sel = n->Selected() != 0; float far_ = sel ? c.focus : std::min(c.focus, u * 4); l.cur = LG; if (c.ortho) plane(0, false); for (int i = 0; i < 4; i++) l.seg(at(i & 1 ? 1.f : -1.f, i & 2 ? 1.f : -1.f, 0), at(i & 1 ? 1.f : -1.f, i & 2 ? 1.f : -1.f, far_)); plane(far_, false);
    if (sel && I(CA_dof)) { l.seg(at(-.08f, 0, c.focus), at(.08f, 0, c.focus)); l.seg(at(0, -.08f, c.focus), at(0, .08f, c.focus)); float a, b, k = c.focus / fd; sharp(t, fd, a, b); if (a > 0) plane(a * k, true); if (b < fd * 20) plane(b * k, true); } }
  Color glowCol(TimeValue) override { return Color(.45f, .75f, 1.f); }
};
void* cdCam_T::Create(BOOL l) { return new SkyCamObj(l); }
static SkyCamObj* camOf(INode* n) { Object* o = n ? n->GetObjectRef() : nullptr; o = o ? o->FindBaseObject() : nullptr; return o && o->ClassID() == SKYCAM_CID ? (SkyCamObj*)o : nullptr; }
bool readSkyCam(INode* n, TimeValue t, CamView& c) { SkyCamObj* o = camOf(n); return o && o->view(n, t, c); }
CreateMouseCallBack* SkyCamObj::GetCreateMouseCallBack() { return maker(this, [](auto& k, ViewExp* v, int msg, int pt, IPoint2 m, Matrix3& mat) -> int { // 누른 자리에서 끌어 간 쪽을 바라본다
  Point3 p = v->SnapPoint(m, m, nullptr, SNAP_IN_PLANE); Matrix3 w; v->GetConstructionTM(w); float eye = fabsf(w.GetRow(2).z) > .9f ? 1500 / mmPerUnit() : 0; if (msg == MOUSE_POINT && pt == 0) { k.p0 = p; k.s0 = m; } // 바닥에 그리면 눈높이 1.5 m로 올린다
  Point3 d = VectorTransform(w, p - k.p0); d = Length(d) < 1e-4f ? Point3(0, 1, 0) : Normalize(d); Point3 z = -d, up = fabsf(z.z) > .99f ? Point3(0, 1, 0) : Point3(0, 0, 1), x = Normalize(CrossProd(up, z)), y = CrossProd(z, x);
  Matrix3 r; r.IdentityMatrix(); r.SetRow(0, x); r.SetRow(1, y); r.SetRow(2, z); Matrix3 wi = Inverse(w); wi.NoTrans(); mat = r * wi; mat.SetTrans(k.p0 + VectorTransform(wi, Point3(0.f, 0.f, eye))); if (Length(p - k.p0) > 1e-3f) k.ob->pb->SetValue(CA_focusDist, 0, Length(p - k.p0));
  if (msg == MOUSE_POINT && pt > 0) return Length(m - k.s0) < 3 ? CREATE_ABORT : CREATE_STOP; return TRUE; }); }

// ---- 카메라가 움직이면 수직 보정을 다시 계산하게 한다
struct CamEvents : INodeEventCallback {
  void Added(NodeKeyTab& k) override { go(k); }
  void go(NodeKeyTab& k) { for (int i = 0; i < k.Count(); i++) { INode* n = NodeEventNamespace::GetNodeByKey(k[i]); if (SkyCamObj* o = camOf(n)) o->moved(n); } }
  void ControllerOtherEvent(NodeKeyTab& k) override { go(k); } void ControllerStructured(NodeKeyTab& k) override { go(k); } void LinkChanged(NodeKeyTab& k) override { go(k); } };
static CamEvents g_ce; static ISceneEventManager::CallbackKey g_ck = 0;
void camRefresh(INode* n) { if (SkyCamObj* o = camOf(n)) { o->told = false; o->moved(n); } }
void camInit() { if (!g_ck) if (auto* m = GetISceneEventManager()) g_ck = m->RegisterCallback(&g_ce, FALSE, 0, FALSE); }
void camQuit() { if (g_ck) if (auto* m = GetISceneEventManager()) m->UnRegisterCallback(g_ck); g_ck = 0; }

void CamAcc::Set(PB2Value& v, ReferenceMaker* o, ParamID id, int, TimeValue t) { // 투시에서 직교로 바꿀 때 초점 위치에서 보이던 폭을 그대로 쓴다
  auto* c = (SkyCamObj*)o; INode* n = nodeOf(c); if (id == CA_type && c->pb && n && v.i == 1 && c->pb->GetInt(CA_type, t) == 0) c->pb->SetValue(CA_orthoWidth, t, 2 * c->tanX(t) * c->focus(n, t)); }

static void setTarget(INode* n, bool on) { // 대상 물체를 달거나 뗀다
  Interface* ip = GetCOREInterface(); TimeValue t = ip->GetTime(); SkyCamObj* c = camOf(n); if (!c || on == (n->GetTarget() != nullptr)) return; Matrix3 m = nodeTM(n, t); float d = c->focus(n, t);
  if (on) { if (!addTarget(n, t, m.GetTrans() - m.GetRow(2) * d)) return; } else dropTarget(n, t, m);
  c->pb->SetValue(CA_focusDist, t, d); }
static Box3 sceneBox(TimeValue t) { Box3 b; std::function<void(INode*)> f = [&](INode* r) { for (int i = 0; i < r->NumberOfChildren(); i++) { INode* q = r->GetChildNode(i); Object* o = q->EvalWorldState(t).obj; if (geoObj(o) && !q->IsNodeHidden(TRUE)) { Box3 z; o->GetDeformBBox(t, z); if (!z.IsEmpty()) b += z * q->GetObjectTM(t); } f(q); } }; f(GetCOREInterface()->GetRootNode()); return b; }
static void aim(INode* n, Point3 dir, Point3 up, bool ortho) { // 지금 보고 있는 자리를 다른 방향에서 본다. 직교는 잘리지 않게 장면 밖까지 물러난다
  TimeValue t = GetCOREInterface()->GetTime(); SkyCamObj* c = camOf(n); Matrix3 m = nodeTM(n, t); float d = c->focus(n, t), w = c->I(CA_type) ? c->F(CA_orthoWidth, t) : 2 * c->tanX(t) * d; Point3 p = m.GetTrans() - m.GetRow(2) * d; if (n->GetTarget()) { p = n->GetTarget()->GetNodeTM(t).GetTrans(); setTarget(n, false); }
  if (ortho) { Box3 b = sceneBox(t); if (!b.IsEmpty() && Length(b.Width()) * mmPerUnit() < 1e8f) { float mx = 0; for (int i = 0; i < 8; i++) mx = std::max(mx, DotProd(b[i] - p, dir)); d = std::max(d, mx * 1.05f + Length(b.Width()) * .05f); } }
  Matrix3 r; r.IdentityMatrix(); Point3 x = Normalize(CrossProd(up, dir)); r.SetRow(0, x); r.SetRow(1, CrossProd(dir, x)); r.SetRow(2, dir); r.SetTrans(p + dir * d); if (ortho) { c->pb->SetValue(CA_type, t, 1); c->pb->SetValue(CA_orthoWidth, t, w); } n->SetNodeTM(t, r); c->pb->SetValue(CA_focusDist, t, d); }
static bool fromView(INode* n, ViewExp& v) { // 지금 화면과 같은 구도로 맞춘다
  SkyCamObj* c = camOf(n); if (!c || !v.IsAlive() || v.GetViewCamera() == n) return false; TimeValue t = GetCOREInterface()->GetTime(); if (n->GetTarget()) setTarget(n, false); Matrix3 a; v.GetAffineTM(a); a = Inverse(a); Point3 z = Normalize(a.GetRow(2)), x = Normalize(a.GetRow(0)); Matrix3 r; r.IdentityMatrix(); r.SetRow(0, x); r.SetRow(1, CrossProd(z, x)); r.SetRow(2, z); r.SetTrans(a.GetTrans());
  if (v.IsPerspView()) { c->pb->SetValue(CA_type, t, 0); n->SetNodeTM(t, r); c->pb->SetValue(CA_focal, t, c->F(CA_film, t) * .5f / tanf(std::min(3.1f, v.GetFOV()) * .5f)); float q = v.GetFocalDist(); if (q > 1e-3f) c->pb->SetValue(CA_focusDist, t, q); }
  else { float w = v.GetVPWorldWidth(a.GetTrans()); c->pb->SetValue(CA_type, t, 1); c->pb->SetValue(CA_orthoWidth, t, w); n->SetNodeTM(t, r); aim(n, z, r.GetRow(1), true); }
  return true; }
INode* skyCamFromView() { Interface* ip = GetCOREInterface(); ViewExp& v = ip->GetActiveViewExp(); theHold.Begin(); INode* n = ip->CreateObjectNode(new SkyCamObj(FALSE)); MSTR nm = _M("BlackBoxCamera"); ip->MakeNameUnique(nm); n->SetName(nm); fromView(n, v); theHold.Accept(L"BlackBoxCamera from View"); ip->RedrawViews(ip->GetTime()); return n; }

struct FocusFilter : PickNodeCallback {
  BOOL Filter(INode* n) override { Object* o = n ? n->EvalWorldState(GetCOREInterface()->GetTime()).obj : nullptr; return geoObj(o); } }; static FocusFilter focusFilter; // 두 콜백을 한 정적 객체에 겸하지 않는다(nodes.cpp 참고)
struct FocusPick : PickModeCallback { SkyCamObj* c = nullptr; INode* cam = nullptr; IPoint2 at;
  BOOL HitTest(IObjParam* ip, HWND h, ViewExp*, IPoint2 m, int) override { at = m; return ip->PickNode(h, m, &focusFilter) != nullptr; }
  BOOL Pick(IObjParam* ip, ViewExp* v) override {
    TimeValue t = ip->GetTime(); INode* n = v && v->IsAlive() ? v->GetClosestHit() : nullptr; if (!n || !c || !cam) return FALSE; Point3 p; if (!hitPoint(v, n, at, t, p)) return FALSE;
    Matrix3 k = nodeTM(cam, t); float f = DotProd(k.GetTrans() - p, k.GetRow(2)); if (f > 1e-3f) { theHold.Begin(); c->pb->SetValue(CA_focusMode, t, 1); c->pb->SetValue(CA_focusDist, t, f); theHold.Accept(L"Focus"); ip->RedrawViews(t); } return TRUE; }
  BOOL RightClick(IObjParam*, ViewExp*) override { return TRUE; } PickNodeCallback* GetFilter() override { return &focusFilter; } void EnterMode(IObjParam* ip) override { ip->PushPrompt(TW(_M("Click the surface that should be sharp"))); } void ExitMode(IObjParam* ip) override { c = nullptr; cam = nullptr; ip->PopPrompt(); } };
static FocusPick focusPick; PickModeCallback* focusCb() { return focusPick.cam ? &focusPick : nullptr; }

void CamProc::info(HWND h, IParamBlock2* p, TimeValue t) {
  auto* c = (SkyCamObj*)p->GetOwner(); if (!c) return; wchar_t b[160]; if (GetDlgItem(h, IDC_CA_INFO)) { if (c->I(CA_type)) wcscpy_s(b, L"No perspective"); else swprintf_s(b, L"Angle of view %.1f°", 2 * atanf(c->tanX(t)) * 180 / PI); SetDlgItemTextW(h, IDC_CA_INFO, b); }
  if (GetDlgItem(h, IDC_CA_RANGE)) { if (!c->I(CA_dof)) wcscpy_s(b, L"Everything is sharp"); else { float a, z; c->sharp(t, c->focus(nodeOf(c), t), a, z); swprintf_s(b, L"Sharp %s - %s", lenText(a).c_str(), z > 1e20f ? L"far" : lenText(z).c_str()); } SetDlgItemTextW(h, IDC_CA_RANGE, b); } }
bool camCommand(INode* n, int id) { // 단추와 MAXScript가 함께 쓴다
  SkyCamObj* c = camOf(n); if (!c) return false; Interface* ip = GetCOREInterface(); TimeValue t = ip->GetTime(); const wchar_t* u = nullptr; Undo un;
  if (id == IDC_CA_ISO) { Point3 z = nodeTM(n, t).GetRow(2); float a = atan2f(z.y, z.x) / (PI / 2); bool iso = c->I(CA_type) && fabsf(z.z - .57735f) < .002f; a = (floorf(a) + (iso ? 1.5f : .5f)) * PI / 2; float s = sqrtf(2 / 3.f); aim(n, Point3(cosf(a) * s, sinf(a) * s, .57735027f), Point3(0, 0, 1), true); u = L"Isometric View"; }
  else if (id == IDC_CA_TOP) { aim(n, Point3(0, 0, 1), Point3(0, 1, 0), true); u = L"Top View"; }
  else if (id == IDC_CA_FRONT || id == IDC_CA_SIDE) { Point3 z = nodeTM(n, t).GetRow(2), a = id == IDC_CA_FRONT ? Point3(0, -1, 0) : Point3(1, 0, 0); if (c->I(CA_type) && DotProd(z, a) > .999f) a = -a; aim(n, a, Point3(0, 0, 1), true); u = L"Elevation View"; }
  else if (id == IDC_CA_LEVEL) { Matrix3 q = nodeTM(n, t); Point3 z = q.GetRow(2); z.z = 0; if (Length(z) > .05f) { float d = c->focus(n, t); if (n->GetTarget()) setTarget(n, false); z = Normalize(z); Point3 x = Normalize(CrossProd(Point3(0, 0, 1), z)); q.SetRow(0, x); q.SetRow(1, Point3(0, 0, 1)); q.SetRow(2, z); n->SetNodeTM(t, q); c->pb->SetValue(CA_focusDist, t, d); } u = L"Level Camera"; }
  else if (id == IDC_CA_TARGET) { setTarget(n, n->GetTarget() == nullptr); u = L"Camera Target"; }
  else if (id == IDC_CA_MATCH) { fromView(n, ip->GetActiveViewExp()); u = L"Match View"; }
  un.end(u != nullptr, u ? u : L""); if (u) { ip->RedrawViews(t); return true; }
  if (id == IDC_CA_LOOK) { ViewExp& v = ip->GetActiveViewExp(); if (v.IsAlive()) v.SetViewCamera(n); ip->RedrawViews(t); return true; } if (id == IDC_CA_PICK) { focusPick.c = c; focusPick.cam = n; ip->SetPickMode(&focusPick); return true; } return false; }
bool camCommandByName(INode* n, const wchar_t* s) { static const struct { const wchar_t* n; int id; } K[] = {{L"iso", IDC_CA_ISO}, {L"top", IDC_CA_TOP}, {L"front", IDC_CA_FRONT}, {L"side", IDC_CA_SIDE}, {L"level", IDC_CA_LEVEL}, {L"target", IDC_CA_TARGET}, {L"match", IDC_CA_MATCH}, {L"look", IDC_CA_LOOK}}; for (auto& k : K) if (s && !_wcsicmp(k.n, s)) return camCommand(n, k.id); return false; }
INT_PTR CamProc::Dlg(TimeValue t, IParamMap2* m, HWND h, UINT msg, WPARAM w, LPARAM) {
  IParamBlock2* p = m->GetParamBlock(); if (msg == WM_INITDIALOG) { info(h, p, t); return TRUE; } if (msg != WM_COMMAND) return FALSE; INode* n = nodeOf((SkyCamObj*)p->GetOwner()); if (!n || !camCommand(n, LOWORD(w))) return FALSE; m->Invalidate(); info(h, p, t); return TRUE; }
