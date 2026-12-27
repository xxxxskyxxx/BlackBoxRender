// 실시간 렌더: 장면이 바뀌면 바뀐 것만 다시 읽어 SkyGI.exe로 보낸다. SkyGI 창의 단추(실시간, 최종 렌더, 크기)도 여기서 받는다
#include "sky.h"
#include <ISceneEventManager.h>
#include <maxscript/maxscript.h>
#include <toneop.h>
#include <algorithm>
int g_renderWant = 0; // 0 설정대로, 1 실시간, 2 최종. SkyGI 창의 단추로 시작한 렌더만 이 값을 쓴다
static HWND g_wnd = nullptr; static int g_sw = 0, g_sh = 0; static bool g_busy = false;
static bool g_selSync = false; static uint64_t g_selSig = 0, g_litSig = 0; static bool g_litOn = false; // 렌더 창이 선택된 물체만 렌더하는 동안 선택을 계속 알려 준다

struct LiveEvents : INodeEventCallback { // 묻는 때에만 그동안의 변경을 모아서 알려 준다
  bool any = false, cam = false; std::set<INode*> own; LiveCache* mc = nullptr;
  bool camOnly(NodeKeyTab& k) { for (int i = 0; i < k.Count(); i++) { INode* n = NodeEventNamespace::GetNodeByKey(k[i]); if (!n || !own.count(n)) return false; } return k.Count() > 0; }
  void hit(NodeKeyTab& k) { if (camOnly(k)) cam = true; else any = true; }
  void geo(NodeKeyTab& k) { if (camOnly(k)) { cam = true; return; } any = true; for (int i = 0; i < k.Count(); i++) if (INode* n = NodeEventNamespace::GetNodeByKey(k[i])) mc->drop(n); }
  void Added(NodeKeyTab& k) override { geo(k); any = true; } void Deleted(NodeKeyTab&) override { any = true; mc->m.clear(); } void LinkChanged(NodeKeyTab& k) override { hit(k); } void LayerChanged(NodeKeyTab& k) override { hit(k); } void GroupChanged(NodeKeyTab& k) override { hit(k); } void HierarchyOtherEvent(NodeKeyTab& k) override { hit(k); }
  void ModelStructured(NodeKeyTab& k) override { geo(k); } void GeometryChanged(NodeKeyTab& k) override { geo(k); } void TopologyChanged(NodeKeyTab& k) override { geo(k); } void MappingChanged(NodeKeyTab& k) override { geo(k); } void ExtentionChannelChanged(NodeKeyTab& k) override { geo(k); } void ModelOtherEvent(NodeKeyTab& k) override { geo(k); }
  void MaterialStructured(NodeKeyTab& k) override { hit(k); } void MaterialOtherEvent(NodeKeyTab& k) override { hit(k); } void ControllerStructured(NodeKeyTab& k) override { hit(k); } void ControllerOtherEvent(NodeKeyTab& k) override { hit(k); } void NameChanged(NodeKeyTab&) override {}
  void RenderPropertiesChanged(NodeKeyTab& k) override { hit(k); } void PropertiesOtherEvent(NodeKeyTab& k) override { hit(k); } void HideChanged(NodeKeyTab& k) override { hit(k); } };
struct LiveWatch : ReferenceMaker { // 노드에 속하지 않는 것: 렌더러 설정과 환경 맵
  RefTargetHandle r[2] = {}; bool hit = false; int NumRefs() override { return 2; } RefTargetHandle GetReference(int i) override { return r[i]; } BOOL CanTransferReference(int) override { return FALSE; } void DeleteThis() override {}
  BOOL IsRealDependency(ReferenceTarget*) override { return FALSE; } Class_ID ClassID() override { return Class_ID(0x53674d31, 0x51ab1031); } SClass_ID SuperClassID() override { return REF_MAKER_CLASS_ID; }
  RefResult NotifyRefChanged(const Interval&, RefTargetHandle h, PartID&, RefMessage m, BOOL) override { if (m == REFMSG_CHANGE) hit = true; else if (m == REFMSG_TARGET_DELETED) { hit = true; for (auto& q : r) if (q == h) q = nullptr; } return REF_SUCCEED; }
protected: void SetReference(int i, RefTargetHandle h) override { r[i] = h; } };
static LiveWatch g_watch;

static struct Live {
  bool on = false, dirty = false, full = false, cam = false, sendCam = false, defLight = false; ExportOpts o; std::vector<DefaultLight> dl; LiveEvents ev; LiveCache mc; ISceneEventManager::CallbackKey key = 0; std::unique_ptr<Job> job; std::unique_ptr<SharedScene> sc; int viewId = -1; float fovK = 1, zoomK = 1; Matrix3 aff; float fov = 0, zoom = 0; ULONGLONG last = 0; DWORD cost = 0; int fails = 0; Color bg{0, 0, 0}; Texmap* env = nullptr; void* tone = nullptr; std::set<wstr> said;
} L;

static bool sendMem(uint32_t cmd, const void* p, size_t n) { SharedScene m; m.size = n; m.name = L"SkyGI_cam_" + std::to_wstring(GetCurrentProcessId()); m.h = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, (DWORD)n, m.name.c_str()); if (m.h) m.p = MapViewOfFile(m.h, FILE_MAP_WRITE, 0, 0, 0); if (!m.p) return false; memcpy(m.p, p, n); return engineSimple(cmd, nullptr, 500, n, m.name.c_str()); }
static float zoomOf(ViewExp& v) { auto* q = reinterpret_cast<ViewExp13*>(v.Execute(ViewExp::kEXECUTE_GET_VIEWEXP_13)); return q ? q->GetZoom() : 0; }
static void ownCam() { L.ev.own.clear(); if (L.o.view) { L.ev.own.insert(L.o.view); if (INode* t = L.o.view->GetTarget()) L.ev.own.insert(t); } }
static void envOf(Interface* ip, TimeValue t, Texmap*& e, Color& bg) { e = coronaOr(ip->GetUseEnvironmentMap() ? ip->GetEnvironmentMap() : nullptr, t); Interval v = FOREVER; Point3 c = ip->GetBackGround(t, v); bg = Color(c.x, c.y, c.z); }
static void watch(Renderer* r, Texmap* e) { RefTargetHandle w[2] = {r, e}; for (int i = 0; i < 2; i++) if (g_watch.r[i] != w[i]) { if (w[i]) g_watch.ReplaceReference(i, w[i]); else g_watch.DeleteReference(i); } }

void liveStop(bool tell) {
  if (!L.on) return; L.on = false; if (L.job) { L.job->wait(); L.job.reset(); } L.sc.reset(); if (auto* m = GetISceneEventManager()) if (L.key) m->UnRegisterCallback(L.key); L.key = 0; g_watch.DeleteAllRefs(); L.mc.m.clear(); L.ev.own.clear(); if (tell) engineSimple(IC_LIVESTOP, nullptr, 500); }
bool liveOn() { return L.on; }

static bool push(bool full, const std::function<bool(const wchar_t*, float)>& tell, wstr& err) { // 장면을 읽어 뒤에서 보낸다
  uint32_t pf = L.o.post ? IF_SCENEPOST : 0; /* 파일을 연 뒤 첫 렌더가 실시간이어도 저장된 보정과 조명 믹스를 적용한다 */
  ULONGLONG t0 = GetTickCount64(); ExportStats st; L.o.full = full; if (full) L.mc.m.clear(); L.o.live = &L.mc; L.o.tell = tell; L.o.dl = L.dl.data(); L.o.ndl = (int)L.dl.size(); auto sc = std::make_unique<SharedScene>(); bool ok = exportScene(L.o, *sc, st, err); L.o.tell = nullptr; L.o.post = nullptr; L.o.mix = nullptr; L.defLight = st.defLight;
  if (auto* m = GetISceneEventManager()) if (L.key) m->ResetMessages(L.key); L.ev.any = L.ev.cam = false; g_watch.hit = false; /* 읽는 동안 스스로 일으킨 알림은 버린다 */ L.cost = (DWORD)(GetTickCount64() - t0); L.last = GetTickCount64(); if (!ok) return false;
  for (auto& n : st.notes) if (L.said.insert(n).second) logMsg(L"%s", n.c_str()); L.sc = std::move(sc); L.job.reset(new Job); L.job->start(IC_LIVE, L.sc.get(), pf | (tell ? 0 : IF_NOWINDOW)); L.dirty = L.full = L.cam = false; return true; }

bool liveStart(const ExportOpts& o, Renderer* r, const std::function<bool(const wchar_t*, float)>& tell, wstr& err) {
  liveStop(false); Interface* ip = GetCOREInterface(); L.o = o; L.dl.assign(o.dl, o.dl + (o.dl ? o.ndl : 0)); L.o.interactive = true; L.o.root = ip->GetRootNode(); L.said.clear(); L.fails = 0; L.ev.mc = &L.mc; L.mc.m.clear();
  ViewExp& v = GetCOREInterface14()->GetRendUseActiveView() ? ip->GetActiveViewExp() : GetCOREInterface14()->GetViewExpByID(GetCOREInterface14()->GetRendViewID()); L.viewId = -1; L.fovK = L.zoomK = 1;
  if (v.IsAlive()) { L.viewId = v.GetViewID(); v.GetAffineTM(L.aff); L.fov = v.GetFOV(); L.zoom = zoomOf(v); if (!o.view && o.hasVp) { if (L.fov > .001f) L.fovK = tanf(std::min(3.1f, o.vp.fov) * .5f) / tanf(std::min(3.1f, L.fov) * .5f); if (L.zoom > 0) L.zoomK = o.vp.zoom / L.zoom; } }
  envOf(ip, L.o.t, L.env, L.bg); auto* ti = static_cast<ToneOperatorInterface*>(GetCOREInterface(TONE_OPERATOR_INTERFACE)); L.tone = ti ? ti->GetToneOperator() : nullptr; ownCam(); if (!push(false, tell, err)) return false;
  watch(r, L.env); g_watch.hit = false; if (auto* m = GetISceneEventManager()) L.key = m->RegisterCallback(&L.ev, TRUE); L.on = true; return true; }

static void tickLive(Interface* ip) {
  Renderer* r = ip->GetProductionRenderer(); if (!r || r->ClassID() != SKYREND_CID || r->GetParamBlock(0) != L.o.pb) { liveStop(true); return; }
  if (L.job) { if (!L.job->done) return; L.job->wait(); bool need = L.job->needData, ok = L.job->ok; wstr e = L.job->err; L.job.reset(); L.sc.reset(); if (need) { exportReset(); L.dirty = L.full = true; } else if (!ok) { logMsg(L"Real-time update failed: %s", e.c_str()); exportReset(); if (++L.fails > 3 || !engineAlive()) { liveStop(false); return; } L.dirty = L.full = true; } else L.fails = 0; }
  if (auto* m = GetISceneEventManager()) if (L.key) m->TriggerMessages(L.key); L.dirty |= L.ev.any || g_watch.hit; L.cam |= L.ev.cam; L.ev.any = L.ev.cam = false; g_watch.hit = false;
  TimeValue t = ip->GetTime(); if (t != L.o.t) { L.o.t = t; L.mc.m.clear(); L.dirty = true; } int w = ip->GetRendWidth(), h = ip->GetRendHeight(); if (w != L.o.w || h != L.o.h) { L.o.w = w; L.o.h = h; L.dirty = true; } 
#if MAX_RELEASE < 26000
  float as = ip->GetRendApect();
#else
  float as = ip->GetRendPixelAspect();
#endif
   if (as > 0 && fabsf(as - L.o.aspect) > 1e-4f) { L.o.aspect = as; L.dirty = true; }
  Texmap* e; Color bg; envOf(ip, t, e, bg); if (e != L.env || bg != L.bg) { L.env = e; L.bg = bg; L.dirty = true; } L.o.envMap = e; L.o.bg = bg; watch(r, e); auto* ti = static_cast<ToneOperatorInterface*>(GetCOREInterface(TONE_OPERATOR_INTERFACE)); void* to = ti ? ti->GetToneOperator() : nullptr; if (to != L.tone) { L.tone = to; L.cam = true; }
  if (L.viewId >= 0) { ViewExp& v = GetCOREInterface14()->GetViewExpByID(L.viewId); if (v.IsAlive()) { INode* c = v.GetViewCamera(); if (!c) c = v.GetViewSpot(); if (c != L.o.view && (c || v.GetViewType() == VIEW_PERSP_USER || v.GetViewType() == VIEW_ISO_USER)) { if (!c) L.fovK = L.zoomK = 1; L.o.view = c; L.o.hasVp = true; ownCam(); L.cam = true; }
      if (!L.o.view) { Matrix3 a; v.GetAffineTM(a); float f = v.GetFOV(), z = zoomOf(v); if (!a.Equals(L.aff, 1e-5f) || fabsf(f - L.fov) > 1e-6f || fabsf(z - L.zoom) > 1e-6f * std::max(1.f, fabsf(z)) || L.cam) { L.aff = a; L.fov = f; L.zoom = z; L.cam = true; auto& q = L.o.vp; q.affineTM = a; q.projType = v.IsPerspView() ? PROJ_PERSPECTIVE : PROJ_PARALLEL; q.fov = 2 * atanf(L.fovK * tanf(std::min(3.1f, f) * .5f)); if (z > 0) q.zoom = z * L.zoomK; } } } }
  ULONGLONG now = GetTickCount64(); if (L.dirty && now - L.last > std::min<DWORD>(3000, L.cost * 2)) { wstr err; if (!push(L.full, nullptr, err)) { if (L.said.insert(err).second) logMsg(L"Real-time: %s", err.c_str()); L.dirty = false; } return; }
  if (L.cam) { SgCamera c; if (exportCamera(L.o, L.defLight, c)) sendMem(IC_LIVECAM, &c, sizeof c); L.cam = false; } }

static void sendSize(Interface* ip, bool force) { int w = ip->GetRendWidth(), h = ip->GetRendHeight(); if (!force && w == g_sw && h == g_sh) return; if (engineSimple(IC_SIZE, nullptr, 300, ((uint64_t)(uint32_t)w << 32) | (uint32_t)h)) { g_sw = w; g_sh = h; } }
void ctlFresh() { g_sw = g_sh = 0; g_selSync = false; g_litSig = 0; g_litOn = false; sendSize(GetCOREInterface(), true); rendMix(false); if (g_wnd) SetTimer(g_wnd, 1, 40, nullptr); }
static void run(const wchar_t* s) { ExecuteMAXScriptScript(s, MAXScript::ScriptSource::NonEmbedded, TRUE); }
void runScript(const wchar_t* s) { try { run(s); } catch (...) {} }
// 실시간 렌더는 3ds Max의 렌더 명령(max quick render)을 거치지 않고 렌더러를 바로 연다. 렌더 명령을 거치면 장면을 읽는 동안 3ds Max의 렌더 창과 "Rendering" 진행 창이 떴다가 사라진다
// 영역·확대처럼 3ds Max가 범위를 정해 주는 렌더와 바로 열 수 없는 때에는 false를 돌려주어 렌더 명령에 맡긴다. 그림은 크기만 알리는 데 쓰고 버린다
static bool liveDirect(Interface* ip) {
  auto* i14 = GetCOREInterface14(); int ty = GetCOREInterface7()->GetRenderType(); if ((ty != RENDTYPE_NORMAL && ty != RENDTYPE_SELECT) || ip->GetCurrentRenderSetting() != RS_Production) return false;
  ViewExp& v = i14->GetRendUseActiveView() ? ip->GetActiveViewExp() : i14->GetViewExpByID(i14->GetRendViewID()); int w = ip->GetRendWidth(), h = ip->GetRendHeight(); if (!v.IsAlive() || w < 1 || h < 1 || w > 32767 || h > 32767) return false;
#if MAX_RELEASE < 26000
  float pa = ip->GetRendApect();   // 3ds Max 2023까지는 이 이름(SDK의 오타)뿐이다
#else
  float pa = ip->GetRendPixelAspect();
#endif
  BitmapInfo bi; bi.SetWidth((WORD)w); bi.SetHeight((WORD)h); bi.SetType(BMM_TRUE_32); bi.SetAspect(pa); Bitmap* bm = TheManager->Create(&bi); if (!bm) return false;
  INode* cam = v.GetViewCamera(); bool ok = (cam ? ip->OpenCurRenderer(cam, nullptr, (RendType)ty, w, h) : ip->OpenCurRenderer(nullptr, &v, (RendType)ty, w, h)) != 0;
  if (ok) { ip->CurRendererRenderFrame(ip->GetTime(), bm); ip->CloseCurRenderer(); } bm->DeleteThis(); return ok; }
void renderFromWindow(bool live) { // SkyGI 창의 단추: 실시간은 렌더러를 바로 열고, 최종 렌더는 3ds Max의 Render와 같은 길로 시작한다
  Interface* ip = GetCOREInterface(); if (g_busy) return; Renderer* r = ip->GetProductionRenderer(); if (!r || r->ClassID() != SKYREND_CID) { MessageBoxW(ip->GetMAXHWnd(), L"BLACK BOX RENDER is not the current renderer. Choose BLACK BOX RENDER in Render Setup first.", L"BLACK BOX RENDER", MB_OK | MB_ICONINFORMATION); return; }
  g_busy = true; g_renderWant = live ? 1 : 2; if (!live) liveStop(true); if (!live || !liveDirect(ip)) run(L"max quick render"); g_renderWant = 0; g_busy = false; }
static void setSize(int w, int h) { Interface* ip = GetCOREInterface(); if (w < 1 || h < 1) return; ip->SetRendWidth(w); ip->SetRendHeight(h); run(L"try (if renderSceneDialog.isOpen() do renderSceneDialog.update()) catch ()"); ip->ForceCompleteRedraw(FALSE); sendSize(ip, false); }
static void selectLight(ULONG id) { // 렌더 창의 조명 목록에서 두 번 누른 조명과 그 인스턴스를 모두 고른다
  Interface* ip = GetCOREInterface(); INode* n = ip->GetINodeByHandle(id); if (!n || !n->GetObjectRef()) return; Object* b = n->GetObjectRef()->FindBaseObject(); std::function<void(INode*)> f = [&](INode* q) { for (int i = 0; i < q->NumberOfChildren(); i++) { INode* c = q->GetChildNode(i); if (c->GetObjectRef() && c->GetObjectRef()->FindBaseObject() == b && !c->IsFrozen() && !c->IsNodeHidden(TRUE)) ip->SelectNode(c, FALSE); f(c); } };
  theHold.Begin(); ip->ClearNodeSelection(FALSE); f(ip->GetRootNode()); theHold.Accept(_M("Select Light")); ip->ForceCompleteRedraw(FALSE); }
static void sendSel(uint32_t cmd = IC_MASKSEL) { // 렌더 창의 마스크 레이어에 넣을 물체: 지금 고른 것(그룹은 안의 물체)
  Interface* ip = GetCOREInterface(); std::string s; std::set<INode*> seen; std::function<void(INode*)> f = [&](INode* n) { if (!n || !seen.insert(n).second) return; if (n->IsGroupHead()) { for (int i = 0; i < n->NumberOfChildren(); i++) if (n->GetChildNode(i)->IsGroupMember()) f(n->GetChildNode(i)); return; }
    Object* b = n->EvalWorldState(ip->GetTime()).obj; if (!b) return; SClass_ID c = b->SuperClassID(); if (!geoObj(b) && c != SHAPE_CLASS_ID && b->ClassID() != SKYSCATTER_CID) return; if (n->IsTarget()) return; auto u = [](const wchar_t* w) { char t[1024]; return std::string(WideCharToMultiByte(CP_UTF8, 0, w, -1, t, sizeof t, nullptr, nullptr) > 0 ? t : ""); }; s += std::to_string((uint32_t)n->GetHandle()) + " " + u(n->GetName()); if (Mtl* m = n->GetMtl()) s += "\t" + u(m->GetName().data()); s += "\n"; };
  for (int i = 0; i < ip->GetSelNodeCount(); i++) f(ip->GetSelNode(i)); s.push_back(0); sendMem(cmd, s.data(), s.size()); }
static void lightSync(Interface* ip) { // 선택된 조명을 렌더 창의 조명 목록에도 보인다. 인스턴스는 목록에서 한 줄이므로 모두 적는다
  int n = ip->GetSelNodeCount(); uint64_t h = 1469598103934665603ull ^ (uint64_t)n; for (int i = 0; i < n; i++) h = (h ^ ip->GetSelNode(i)->GetHandle()) * 1099511628211ull; if (h == g_litSig) return; g_litSig = h; auto base = [](INode* q) { Object* b = q->GetObjectRef(); b = b ? b->FindBaseObject() : nullptr; return b && b->SuperClassID() == LIGHT_CLASS_ID ? b : nullptr; };
  std::set<Object*> want; for (int i = 0; i < n; i++) if (Object* b = base(ip->GetSelNode(i))) want.insert(b); if (want.empty() && !g_litOn) return; std::string s; std::function<void(INode*)> f = [&](INode* q) { for (int i = 0; i < q->NumberOfChildren(); i++) { INode* c = q->GetChildNode(i); if (Object* b = base(c)) if (want.count(b)) s += std::to_string((uint32_t)c->GetHandle()) + "\n"; f(c); } }; if (!want.empty()) f(ip->GetRootNode());
  s.push_back(0); if (sendMem(IC_LIGHTSEL, s.data(), s.size())) g_litOn = !want.empty(); }
void selSync() { lightSync(GetCOREInterface()); if (!g_selSync) return; Interface* ip = GetCOREInterface(); int n = ip->GetSelNodeCount(); uint64_t h = 1469598103934665603ull ^ (uint64_t)n; for (int i = 0; i < n; i++) h = (h ^ ip->GetSelNode(i)->GetHandle()) * 1099511628211ull; if (h == g_selSig) return; g_selSig = h; if (n) sendSel(IC_SELECTION); }
// 렌더 창에서 고른 조명 레이어에 든 조명. 뷰에서 다른 색으로 그려 어느 조명인지 바로 보이게 한다. 인스턴스도 함께 넣는다
static std::set<ULONG> g_mark; bool nodeMarked(ULONG h) { return !g_mark.empty() && g_mark.count(h) != 0; } void markClear() { g_mark.clear(); }
static void markNode(LPARAM l) {
  Interface* ip = GetCOREInterface(); if (l == 0) { g_mark.clear(); return; } if (l == -1) { if (!g_busy && !inSkyRender()) ip->ForceCompleteRedraw(FALSE); return; } INode* n = ip->GetINodeByHandle((ULONG)l); if (!n || !n->GetObjectRef()) return; Object* b = n->GetObjectRef()->FindBaseObject();
  std::function<void(INode*)> f = [&](INode* q) { for (int i = 0; i < q->NumberOfChildren(); i++) { INode* c = q->GetChildNode(i); if (c->GetObjectRef() && c->GetObjectRef()->FindBaseObject() == b) g_mark.insert(c->GetHandle()); f(c); } }; f(ip->GetRootNode()); }
static void pickNode(LPARAM l) { Interface* ip = GetCOREInterface(); if (l == 0) ip->ClearNodeSelection(FALSE); else if (l == -1) ip->ForceCompleteRedraw(FALSE); else if (INode* n = ip->GetINodeByHandle((ULONG)l)) if (!n->IsFrozen() && !n->IsNodeHidden(TRUE)) ip->SelectNode(n, FALSE); }
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (m == WM_TIMER) { static bool in = false; if (in || g_busy || inSkyRender()) return 0; in = true; struct U { ~U() { in = false; } } u; try { if (!engineAlive()) { if (L.on) liveStop(false); KillTimer(h, 1); return 0; } Interface* ip = GetCOREInterface(); if (L.on) tickLive(ip); static int n = 0; if (++n % 5 == 0) { sendSize(ip, false); vfbSync(false); selSync(); } } catch (...) { logMsg(L"Real-time update stopped because of an unexpected error"); liveStop(true); } return 0; }
  if (m == SGI_WM_CTL) { if (w == CC_LANG) { langSet(l != 0, false); return 0; } if (w == CC_MARK) { markNode(l); return 0; } if (w == CC_SELSYNC) { g_selSync = l != 0; g_selSig = 0; if (!g_busy && !inSkyRender()) selSync(); return 0; } if (g_busy || inSkyRender()) return 0; switch (w) { case CC_LIVE: renderFromWindow(true); break; case CC_FINAL: renderFromWindow(false); break; case CC_STOP: liveStop(true); break; case CC_SELECT: selectLight((ULONG)l); break; case CC_MASKSEL: sendSel(); break; case CC_PICK: pickNode(l); break; case CC_SIZE: setSize((int)(l >> 16), (int)(l & 0xffff)); break; } return 0; }
  return DefWindowProcW(h, m, w, l); }
HWND ctlWindow() { if (!g_wnd) { WNDCLASSW c{}; c.lpfnWndProc = proc; c.hInstance = hInstance; c.lpszClassName = L"SkyGI_Control"; RegisterClassW(&c); g_wnd = CreateWindowW(c.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, hInstance, nullptr); } return g_wnd; }
void ctlClose() { liveStop(false); if (g_wnd) { KillTimer(g_wnd, 1); DestroyWindow(g_wnd); g_wnd = nullptr; UnregisterClassW(L"SkyGI_Control", hInstance); } }
