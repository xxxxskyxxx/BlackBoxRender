// 3ds Max 렌더러 등록: 장면을 읽어 SkyGI.exe에 보내고 결과를 받는다
#include <thread>
#include <cmath>
#include <maxversion.h>
#if MAX_PRODUCT_YEAR_NUMBER >= 2024
#include <ColorManagement/IColorPipelineMgr.h>
#else
#include <gamma.h>
#endif
#include "sky.h"
#include <algorithm>
#include <bitmap.h>
#include <shlobj.h>
#include <atomic>
// 같은 종류의 알림은 한 줄로 모은다: "읽지 못한 조명: 가, 나, 다 외 12개"
static void logNotes(const std::vector<std::wstring>& v) {
  std::vector<std::pair<std::wstring, std::vector<std::wstring>>> g;
  for (auto& n : v) { size_t c = n.find(L": "); std::wstring k = c == std::wstring::npos ? n : n.substr(0, c), r = c == std::wstring::npos ? L"" : n.substr(c + 2); auto it = std::find_if(g.begin(), g.end(), [&](auto& q) { return q.first == k; }); if (it == g.end()) { g.push_back({k, {}}); it = g.end() - 1; } if (!r.empty()) it->second.push_back(r); }
  for (auto& q : g) { std::wstring o = q.first; for (size_t i = 0; i < q.second.size() && i < 4; i++) o += (i ? L", " : L": ") + q.second[i]; if (q.second.size() > 4) o += L" and " + std::to_wstring(q.second.size() - 4) + L" more"; logMsg(L"%s", o.c_str()); }
}
struct RendCompat : IMtlRender_Compatibility_Renderer { bool IsCompatibleWithMtlBase(ClassDesc&) override { return true; } }; // V-Ray, Corona, 3ds Max 재질도 그대로 읽는다
class SkyRend; class RendCD : public ClassDesc2 { public: RendCompat co; RendCD() { co.Init(*this); } int IsPublic() override { return TRUE; } void* Create(BOOL l) override; const TCHAR* ClassName() override { return _T("BLACK BOX RENDER"); } const TCHAR* NonLocalizedClassName() override { return _T("BLACK BOX RENDER"); } SClass_ID SuperClassID() override { return RENDERER_CLASS_ID; } Class_ID ClassID() override { return SKYREND_CID; } const TCHAR* Category() override { return _T(""); } const TCHAR* InternalName() override { return _T("BLACK BOX RENDER"); } HINSTANCE HInstance() override { return hInstance; } };
static RendCD cdRend; ClassDesc2* descSkyRend() { return &cdRend; }

struct Qual { const wchar_t* n; int ss; float noise; int spp, depth, dn; }; // 노이즈에서 멈추고 디노이즈한 뒤 절반으로 줄이는 방식이 기본이다
static const Qual kQual[] = {{L"Preview (fastest)", 0, 40, 64, 6, 2}, {L"Draft", 0, 25, 160, 8, 2}, {L"Default (recommended)", 1, 15, 512, 12, 2}, {L"High Quality", 1, 8, 1500, 16, 2}, {L"Best Quality", 1, 4, 5000, 24, 2}, {L"Full Render without Denoise", 0, 2, 20000, 24, 0}};
class RendProc : public LangProc { public: void DeleteThis() override {}
  static wstr leftMsg() { wstr s = vrayLeft(); return s.empty() ? L"\n\nThe scene no longer needs V-Ray." : L"\n\nStill needs V-Ray: " + s; }
static bool ask(HWND h, const wchar_t* s) { return MessageBoxW(h, s, L"BLACK BOX RENDER", MB_OKCANCEL | MB_ICONQUESTION) == IDOK; }
  INT_PTR Dlg(TimeValue t, IParamMap2* m, HWND h, UINT msg, WPARAM w, LPARAM) override {
    IParamBlock2* p = m->GetParamBlock();
    if (msg == WM_INITDIALOG) { if (HWND c = GetDlgItem(h, IDC_SR_QPRESET)) { SendMessageW(c, CB_ADDSTRING, 0, (LPARAM)L"Choose quality..."); int s = 0, i = 1; for (auto& q : kQual) { SendMessageW(c, CB_ADDSTRING, 0, (LPARAM)q.n); if (p->GetInt(SR_superSample) == q.ss && fabsf(p->GetFloat(SR_noiseLimit) - q.noise) < .01f && p->GetInt(SR_maxSamples) == q.spp) s = i; i++; } SendMessageW(c, CB_SETCURSEL, s, 0); } return TRUE; }
    if (msg != WM_COMMAND) return FALSE;
    switch (LOWORD(w)) {
      case IDC_SR_QPRESET: if (HIWORD(w) == CBN_SELCHANGE) { int i = (int)SendMessageW((HWND)GetDlgItem(h, IDC_SR_QPRESET), CB_GETCURSEL, 0, 0) - 1; if (i >= 0) { auto& q = kQual[i]; p->SetValue(SR_superSample, 0, q.ss); p->SetValue(SR_noiseLimit, 0, q.noise); p->SetValue(SR_maxSamples, 0, q.spp); p->SetValue(SR_maxDepth, 0, q.depth); p->SetValue(SR_denoise, 0, q.dn); m->Invalidate(); } } return TRUE;
      case IDC_SR_DIR: { BROWSEINFOW b{}; b.hwndOwner = h; b.lpszTitle = TW(L"Folder for saved renders"); b.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE; if (PIDLIST_ABSOLUTE q = SHBrowseForFolderW(&b)) { wchar_t d[MAX_PATH]; if (SHGetPathFromIDListW(q, d)) { p->SetValue(SR_outDir, t, d); m->Invalidate(); } CoTaskMemFree(q); } return TRUE; }
      case IDC_SR_SHOW: showRenderWindow(); return TRUE;
      case IDC_SR_CHALL: case IDC_SR_CHNONE: for (int i : {SR_chDiffuse, SR_chSpecular, SR_chReflection, SR_chRefraction, SR_chTranslucency, SR_chSSS, SR_chEmission, SR_chBackground, SR_chShadow, SR_chColor, SR_chRaw, SR_chLights, SR_chAlbedo, SR_chNormal, SR_chDepth, SR_chAO, SR_chObjectID, SR_chMaterialID}) p->SetValue(i, t, LOWORD(w) == IDC_SR_CHALL ? TRUE : FALSE); m->Invalidate(); return TRUE;
      case IDC_SR_FRAME: showRenderWindow(); return TRUE; /* 렌더 창(프레임)을 앞으로 가져온다. 닫혀 있으면 연다 */
      case IDC_SR_LANG: langSet(!lang::ko, true); return TRUE;
      case IDC_SR_CONVSCENE: convertScene(false, true); return TRUE;
      case IDC_SR_CONVALL: if (ask(h, L"Converts all V-Ray, Corona and 3ds Max materials in the scene to BlackBoxMtl.\nThe scene also renders without converting. You can undo this with Ctrl+Z.")) MessageBoxW(h, (L"Materials: " + std::to_wstring(convertMaterials(false)) + L" converted" + leftMsg()).c_str(), L"BLACK BOX RENDER", MB_OK); return TRUE;
      case IDC_SR_CONVSEL: MessageBoxW(h, (L"Materials: " + std::to_wstring(convertMaterials(true)) + L" converted").c_str(), L"BLACK BOX RENDER", MB_OK); return TRUE;
      case IDC_SR_CONVLIGHT: if (ask(h, L"Converts all lights in the scene to BlackBoxLight and BlackBoxSun. You can undo this with Ctrl+Z.")) MessageBoxW(h, (L"Lights: " + std::to_wstring(convertLights()) + L" converted" + leftMsg()).c_str(), L"BLACK BOX RENDER", MB_OK); return TRUE;
      case IDC_SR_CONVPROXY: {
        if (!ask(h, L"Saves every V-Ray proxy in the scene as a .bbproxy file and puts a BlackBoxProxy in its place. V-Ray must be installed on this computer. The original .vrmesh files are not changed. You can undo this with Ctrl+Z.")) return TRUE; wstr d = proxyFolder();
        if (d.empty()) { BROWSEINFOW b{}; b.hwndOwner = h; b.lpszTitle = TW(L"The scene is not saved yet. Choose a folder for the proxy files"); b.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE; if (PIDLIST_ABSOLUTE q = SHBrowseForFolderW(&b)) { wchar_t f[MAX_PATH]; if (SHGetPathFromIDListW(q, f)) d = f; CoTaskMemFree(q); } if (d.empty()) return TRUE; }
        HCURSOR c = SetCursor(LoadCursor(nullptr, IDC_WAIT)); wstr s = convertProxies(false, d) + leftMsg(); SetCursor(c); MessageBoxW(h, s.c_str(), L"BLACK BOX RENDER", MB_OK); return TRUE; } }
    return FALSE; } };
static RendProc rendProc;
SR_BLOCK(&cdRend, 0);

// SkyGI가 렌더러이고 SkyGI 창을 쓰면 3ds Max의 렌더 창(Rendered Frame Window)을 끈다. 다른 렌더러로 바꾸면 원래 설정으로 되돌린다
bool g_started = false; static int g_vfb = -1; static bool ownWindow() { Interface* ip = GetCOREInterface(); Renderer* r = ip->GetProductionRenderer(); return r && r->ClassID() == SKYREND_CID && r->GetParamBlock(0) && r->GetParamBlock(0)->GetInt(SR_showWindow) != 0; }
void vfbSync(bool fresh) { static bool busy = false; Interface* ip = GetCOREInterface(); if (!ip || busy || !g_started) return; busy = true; struct U { bool& b; ~U() { b = false; } } u{busy}; /* 렌더러를 물으면 새로 만들면서 같은 알림을 다시 보낼 수 있다 */ if (fresh) g_vfb = -1; if (ownWindow()) { if (ip->GetRendShowVFB()) { g_vfb = 1; ip->SetRendShowVFB(FALSE); } } else if (g_vfb >= 0) { ip->SetRendShowVFB(g_vfb); g_vfb = -1; } }
// 3ds Max의 "Rendering" 진행 창도 숨긴다. 진행과 취소는 SkyGI 창에 있다. 진행 막대가 있는 대화상자만 고른다
static BOOL CALLBACK hideProg(HWND h, LPARAM) { wchar_t c[64] = L"", s[128] = L""; GetClassNameW(h, c, 64); GetWindowTextW(h, s, 128); if (!wcscmp(c, L"#32770") && IsWindowVisible(h) && !wcscmp(s, L"Rendering")) ShowWindow(h, SW_HIDE); return TRUE; }
void vfbHide(Bitmap* bm) { if (bm && bm->GetWindow()) bm->UnDisplay(); EnumThreadWindows(GetCurrentThreadId(), hideProg, 0); }
struct RefWalk : RefEnumProc { TimeValue t; bool on; RefWalk(TimeValue a, bool b) : t(a), on(b) {} int proc(ReferenceMaker* m) override { if (on) m->RenderBegin(t); else m->RenderEnd(t); return REF_ENUM_CONTINUE; } };
class SkyRend : public Renderer { public:
  IParamBlock2* pb = nullptr; INode *scene = nullptr, *vnode = nullptr; ViewParams vp; bool hasVp = false; RendParams* rp = nullptr; RendParams rpCopy; std::vector<DefaultLight> dl; bool open = false, begun = false; std::atomic<bool> stop{false}; SgPost post{}; std::string mix; bool mixSent = false; /* 믹스를 렌더 창에 이미 보냈다. 다시 실으면 창에서 바꾼 것을 덮어쓴다 */ bool hasPost = false, sendPost = false; float seqExp = 0; TimeValue tOpen = 0;
  SkyRend(BOOL l) { cdRend.MakeAutoParamBlocks(this); (void)l; }
  void DeleteThis() override { delete this; } Class_ID ClassID() override { return SKYREND_CID; } void GetClassName(MSTR& s, bool) const override { s = _M("BLACK BOX RENDER"); } int NumRefs() override { return 1; } RefTargetHandle GetReference(int) override { return pb; } int NumSubs() override { return 1; } Animatable* SubAnim(int) override { return pb; } MSTR SubAnimName(int, bool) override { return _M("Parameters"); } int NumParamBlocks() override { return 1; } IParamBlock2* GetParamBlock(int) override { return pb; } IParamBlock2* GetParamBlockByID(BlockID i) override { return pb && pb->ID() == i ? pb : nullptr; }
  RefResult NotifyRefChanged(const Interval&, RefTargetHandle, PartID&, RefMessage, BOOL) override { return REF_SUCCEED; } RefTargetHandle Clone(RemapDir& r) override { SkyRend* n = new SkyRend(TRUE); n->ReplaceReference(0, r.CloneRef(pb)); n->post = post; n->mix = mix; n->hasPost = hasPost; n->sendPost = hasPost; BaseClone(this, n, r); return n; }
  IOResult Save(ISave* s) override { IpcMsg m; if (!sendPost && engineSimple(IC_GETPOST, &m, 300)) { if (hasPost || memcmp(&m.post, &post, sizeof post)) { post = m.post; hasPost = true; } } if (hasPost) { ULONG n; int z = sizeof post; s->BeginChunk(0x100); s->WriteVoid(&z, 4, &n); s->WriteVoid(&post, sizeof post, &n); s->EndChunk(); if (!sendPost || mixSent) engineMix(mix); /* 아직 렌더 창에 보내지 않았으면 파일에서 읽은 값을 그대로 둔다 */ if (!mix.empty()) { z = (int)mix.size(); s->BeginChunk(0x110); s->WriteVoid(&z, 4, &n); s->WriteVoid(mix.data(), z, &n); s->EndChunk(); } } return IO_OK; } // 렌더 창에서 만진 보정값을 장면에 저장
  IOResult Load(ILoad* l) override { while (l->OpenChunk() == IO_OK) { if (l->CurChunkID() == 0x100) { ULONG n; int z = 0; l->ReadVoid(&z, 4, &n); if ((z == sizeof post || z == (int)SG_POST_V1) && (sgDefault(post), l->ReadVoid(&post, z, &n) == IO_OK)) hasPost = sendPost = true; /* 곡선 점이 생기기 전 장면도 읽는다 */ } else if (l->CurChunkID() == 0x110) { ULONG n; int z = 0; l->ReadVoid(&z, 4, &n); if (z > 0 && z < (4 << 20)) { mix.resize(z); if (l->ReadVoid(&mix[0], z, &n) != IO_OK) mix.clear(); mixSent = false; } } l->CloseChunk(); } return IO_OK; }
  void ResetParams() override { cdRend.ResetClassParams(TRUE); if (pb) pb->ResetAll(); hasPost = sendPost = false; mix.clear(); mixSent = false; } RendParamDlg* CreateParamDialog(IRendParams* ir, BOOL prog) override;
  bool IsStopSupported() const override { return true; } void StopRendering() override { stop = true; } PauseSupport IsPauseSupported() const override { return PauseSupport::None; } void PauseRendering() override {} void ResumeRendering() override {} bool HasRequirement(Requirement r) override { return r == kRequirement_Wants32bitFPOutput; } bool CompatibleWithAnyRenderElement() const override { return false; } bool CompatibleWithRenderElement(IRenderElement&) const override { return false; } IInteractiveRender* GetIInteractiveRender() override { return nullptr; } void GetVendorInformation(MSTR& s) const override { s = _M("BLACK BOX RENDER 0.1"); } void GetPlatformInformation(MSTR& s) const override { s = _M("GPU/CPU"); }
  void walk(bool on, TimeValue t) { if (!scene) return; RefWalk w(t, on); w.BeginEnumeration(); std::function<void(INode*)> f = [&](INode* n) { for (int i = 0; i < n->NumberOfChildren(); i++) { INode* c = n->GetChildNode(i); if (!c->IsNodeHidden(TRUE) || rpCopy.rendHidden || rpCopy.inMtlEdit) c->EnumRefHierarchy(w); f(c); } }; f(scene); if (rpCopy.envMap) rpCopy.envMap->EnumRefHierarchy(w); w.EndEnumeration(); }
  int Open(INode* s, INode* v, ViewParams* p, RendParams& r, HWND, DefaultLight* d, int nd, RendProgressCallback*) override { scene = s; vnode = v; hasVp = p != nullptr; if (p) vp = *p; rp = &r; rpCopy = r; dl.assign(d, d + (d ? nd : 0)); stop = false; seqExp = 0; tOpen = GetCOREInterface()->GetTime(); open = true; begun = false; return 1; }
  void Close(HWND, RendProgressCallback*) override { if (begun) { SuspendAll s(TRUE, TRUE, TRUE, TRUE, TRUE, TRUE); walk(false, tOpen); begun = false; } open = false; scene = vnode = nullptr; rp = nullptr; }
  int Render(TimeValue t, Bitmap* bm, FrameRendParams& fr, HWND hwnd, RendProgressCallback* prog, ViewParams* pv) override;
protected: void SetReference(int, RefTargetHandle h) override { pb = (IParamBlock2*)h; } };
void rendMix(bool clear) { Renderer* r = GetCOREInterface()->GetProductionRenderer(); if (!r || r->ClassID() != SKYREND_CID) return; auto* q = (SkyRend*)r; if (clear) { q->mix.clear(); q->mixSent = false; } else if (engineSetMix(q->mix)) q->mixSent = true; }
void* RendCD::Create(BOOL l) { return new SkyRend(l); }

static int g_inRender = 0; bool inSkyRender() { return g_inRender > 0; }
int SkyRend::Render(TimeValue t, Bitmap* bm, FrameRendParams& fr, HWND hwnd, RendProgressCallback* prog, ViewParams* pv) {
  if (!open || !bm) return 0; struct In { In() { g_inRender++; } ~In() { g_inRender--; } } in; bool me = rpCopy.inMtlEdit != 0, quiet = GetCOREInterface()->GetQuietMode() != 0 || GetCOREInterface()->IsNetworkRenderServer(); (void)hwnd; wstr err;
  auto fail = [&](const wstr& e) { logMsg(L"%s", e.c_str()); if (!me && !quiet) MessageBoxW(GetCOREInterface()->GetMAXHWnd(), e.c_str(), L"BLACK BOX RENDER", MB_OK | MB_ICONWARNING); return 0; };
  if (!engineStart(err)) return fail(err); Interface* ip0 = GetCOREInterface();
  bool script = false; { void* st[1]; HMODULE m = nullptr; if (CaptureStackBackTrace(1, 1, st, nullptr) && GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)st[0], &m)) script = m == GetModuleHandleW(L"MAXScrpt.dll"); } // 스크립트의 render()는 완성된 그림을 받아야 한다
  bool live = !me && !quiet && !script && g_renderWant != 2 && pb->GetInt(SR_showWindow) && (g_renderWant == 1 || (pb->GetInt(SR_renderMode) == 0 && ip0->GetProductionRenderer() == this && ip0->GetRendTimeType() == REND_TIMESINGLE && !ip0->GetRendSaveFile() && rpCopy.rendType != RENDTYPE_REGIONCROP && rpCopy.rendType != RENDTYPE_BLOWUP)); if (!me && !live) liveStop(true);
  int bw = bm->Width(), bh = bm->Height(), W = bw, H = bh, ox = 0, oy = 0; ExportOpts o; o.root = scene; o.view = vnode; o.t = t; o.hasVp = pv || hasVp; if (pv) o.vp = *pv; else if (hasVp) o.vp = vp; o.mtlEdit = me; o.hidden = rpCopy.rendHidden != 0; o.selectedOnly = rpCopy.rendType == RENDTYPE_SELECT; o.pb = pb; o.envMap = me ? rpCopy.envMap : coronaOr(rpCopy.envMap, t); o.bg = fr.background; o.dl = dl.data(); o.ndl = (int)dl.size(); o.fixedExposure = seqExp; o.aspect = bm->Aspect() > 0 ? bm->Aspect() : 1; o.post = hasPost && sendPost ? &post : nullptr; o.mix = mixSent ? nullptr : &mix;
  if (rpCopy.rendType == RENDTYPE_REGION) { o.region[0] = fr.regxmin; o.region[1] = fr.regymin; o.region[2] = fr.regxmax + 1; o.region[3] = fr.regymax + 1; } else if (rpCopy.rendType == RENDTYPE_REGIONCROP) { W = std::max(rpCopy.width, bw); H = std::max(rpCopy.height, bh); ox = fr.regxmin; oy = fr.regymin; o.region[0] = ox; o.region[1] = oy; o.region[2] = std::min(W, ox + bw); o.region[3] = std::min(H, oy + bh); }
  else if (rpCopy.rendType == RENDTYPE_BLOWUP) { o.blow = true; o.blowC = fr.blowupCenter; o.blowF = fr.blowupFactor; } o.w = W; o.h = H;
  int last = -1; wstr title; auto tick = [&](const wchar_t* s, float f) { if (stop) return false; if (live) engineNote(s, f / .05f); /* 실시간 렌더는 장면을 읽는 진행을 렌더 창에 보인다 */ if (!prog) return true; if (title != s) { title = s; prog->SetTitle(TW(s)); } int q = (int)(f * 1000); last = q; bool go = prog->Progress(q, 1000) == RENDPROG_CONTINUE; if (!me) { MSG m; for (int i = 0; i < 50 && PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE); i++) { if (m.message == WM_QUIT) { PostQuitMessage((int)m.wParam); return false; } TranslateMessage(&m); DispatchMessageW(&m); } } return go; };
  if (!me) o.tell = [&](const wchar_t* s, float f) { return tick(s, f * .05f); };
  if (live) { if (engineNote(L"Reading scene", 0)) vfbHide(bm); /* 렌더 창이 보이면 진행은 거기에 나오므로 3ds Max의 렌더 창과 진행 창은 장면을 읽기 전에 숨긴다 */ if (!liveStart(o, this, o.tell, err)) { engineNote(nullptr, 0); if (stop || err == L"Canceled") return 0; return fail(err); } sendPost = false; if (prog) prog->Progress(1000, 1000); vfbHide(bm); return 1; } // 실시간 렌더는 SkyGI 창에서 이어지고 3ds Max는 바로 놓아준다
  std::unique_ptr<Job> j; ExportStats st;
  for (int k = 0; k < 2; k++) { // 엔진의 캐시가 비어 있으면 전체 데이터로 한 번 더 보낸다
    SharedScene sc; st = ExportStats(); o.full = k > 0 || GetEnvironmentVariableW(L"SKYGI_DUMP", nullptr, 0) > 0; ULONGLONG t0 = GetTickCount64(); if (!exportScene(o, sc, st, err)) { if (stop || err == L"Canceled") return 0; return fail(err); }
    if (!me) logMsg(L"Scene read in %.2f s: objects %d, meshes %d, materials %d, images %d, lights %d, %.1f MB", (GetTickCount64() - t0) / 1000., st.nodes, st.meshes, st.mtls, st.images, st.lights, sc.size / 1048576.);
    j.reset(new Job); bool show = pb->GetInt(SR_showWindow) != 0 && !quiet; j->start(me ? IC_PREVIEW : IC_RENDER, &sc, (o.post ? IF_SCENEPOST : 0) | (show ? 0 : IF_NOWINDOW));
    runJobUI(*j, [&](const IpcMsg& m) { if (me) return !stop && (!prog || prog->Progress((int)(m.progress * 100), 100) == RENDPROG_CONTINUE); if (!m.type) return tick(L"Uploading scene", .05f); wchar_t b[160], s[128] = L""; MultiByteToWideChar(CP_UTF8, 0, m.text, -1, s, 128); if (m.spp > 0) swprintf_s(b, L"BLACK BOX RENDER  %s  Samples %d  Noise %.1f%%", s, m.spp, m.noise); else swprintf_s(b, L"BLACK BOX RENDER  %s", s); return tick(b, .05f + .95f * m.progress); });
    if (!j->needData) break; exportReset(); }
  if (!j->ok) { if (stop) return 0; return fail(j->err.empty() ? L"The render failed" : j->err); } IpcMsg m = j->status(); if (!me) { post = m.post; hasPost = true; sendPost = false; if (pb->GetInt(SR_exposureMode) == 0 && m.exposure > 0) seqExp = m.exposure; logNotes(st.notes); logMsg(L"Done: %d samples, noise %.1f%%, %.2f s%s", m.spp, m.noise, m.seconds, m.cancelled ? L" (stopped early)" : L""); }
  // 엔진은 sRGB 역변환한 선형 값을 준다. 3ds Max는 화면과 파일에 감마 2.2를 쓰므로 그 역으로 다시 바꿔 SkyGI 창과 같은 색이 보이게 한다
#if MAX_PRODUCT_YEAR_NUMBER >= 2024
  auto cm = MaxSDK::ColorManagement::IColorPipelineMgr::GetInstance(); auto mode = cm ? cm->GetColorPipelineMode() : MaxSDK::ColorManagement::ColorPipelineMode::kGAMMA; float dg = cm ? cm->GetDisplayGamma() : 2.2f; bool isGamma = mode == MaxSDK::ColorManagement::ColorPipelineMode::kGAMMA, isRaw = mode == MaxSDK::ColorManagement::ColorPipelineMode::kUNMANAGED;
#else // 2023에는 색상 관리가 없고 감마를 켜거나 끄는 것만 있다
  bool isGamma = gammaMgr.IsEnabled(), isRaw = !isGamma; float dg = gammaMgr.GetDisplayGamma();
#endif
  if (isGamma || isRaw) { float g = isGamma && dg > .1f ? dg : 1; for (size_t i = 0; i < j->px.size(); i++) if (i % 4 != 3) { float v = j->px[i]; v = v <= .0031308f ? 12.92f * v : 1.055f * powf(v, 1 / 2.4f) - .055f; j->px[i] = powf(std::max(v, 0.f), g); } }
#if MAX_PRODUCT_YEAR_NUMBER >= 2024
  // OCIO(2025부터 기본값)에서는 3ds Max가 프레임 창에 보기 변환(ACES 등)을, 파일에 저장용 색 변환을 입힌다. 그 역변환을 미리 해 두어 SkyGI 창과 같은 그림이 나오게 한다.
  // 두 변환이 다를 수 있으므로 파일로 저장하는 렌더(또는 창 없는 렌더)는 파일에, 그 밖에는 창에 맞춘다
  if (!isGamma && !isRaw) { namespace CM = MaxSDK::ColorManagement; bool ok = false, split = false;
    try { auto* st = cm->Settings(); MSTR d, w; CM::OutputConversion oc = CM::OutputConversion::kDISPLAY_VIEWTRANSFORM;
#if MAX_PRODUCT_YEAR_NUMBER >= 2026
      if (st) oc = st->GetDefaultOutputConversion(CM::OutputFormatType::kGAMMA_ENCODED, &d, &w);
#else
      if (st) oc = st->GetDefaultOutputConversion(&d, &w);
#endif
      bool file = st && !me && (!bm->GetWindow() || GetCOREInterface()->GetRendSaveFile()); split = st && oc != CM::OutputConversion::kDISPLAY_VIEWTRANSFORM; std::unique_ptr<CM::IColorPipeline> pl; bool raw = file && oc == CM::OutputConversion::kNO_CONVERSION;
      if (file && oc == CM::OutputConversion::kCOLOR_SPACE_CONVERSION) pl = cm->GetPipeline(d, st->GetCurrentRenderingColorSpace()); else if (file && !raw) pl = cm->GetViewingPipeline(st->GetCurrentRenderingColorSpace(), d, w, true); if (!pl && !raw) pl = cm->GetDefaultViewingPipeline(me ? CM::DisplayViewTarget::kMTL_EDITOR : CM::DisplayViewTarget::kFRAME_BUFFER, true);
      auto cv = pl ? pl->GetColorConverter<BMM_Color_fl, BMM_Color_fl>() : nullptr; if (cv || raw) {
        size_t n = j->px.size() / 4; std::vector<std::thread> th; int nt = std::max(1u, std::min(16u, std::thread::hardware_concurrency())); for (int k = 0; k < nt; k++) th.emplace_back([&, k] {
          std::vector<BMM_Color_fl> a(4096), b(4096); for (size_t p = n * k / nt, e = n * (k + 1) / nt; p < e;) { size_t m = std::min<size_t>(4096, e - p); float* q = &j->px[p * 4];
            for (size_t i = 0; i < m; i++) { float v[3]; for (int c = 0; c < 3; c++) { float x = q[i * 4 + c]; x = x <= .0031308f ? 12.92f * x : 1.055f * powf(x, 1 / 2.4f) - .055f; v[c] = std::min(1.f, std::max(0.f, x)); } a[i] = BMM_Color_fl(v[0], v[1], v[2], 1.f); }
            if (cv) cv->ConvertImage(a.data(), b.data(), m, 1); else b = a; for (size_t i = 0; i < m; i++) { float v[3] = {b[i].r, b[i].g, b[i].b}; for (int c = 0; c < 3; c++) q[i * 4 + c] = std::isfinite(v[c]) ? v[c] : 0.f; } p += m; } }); for (auto& q : th) q.join(); ok = true; } } catch (...) {}
    if (!me && !ok) logMsg(L"Note: the 3ds Max color management settings could not be matched. Save from the BLACK BOX RENDER window to keep the colors you see there");
    else if (!me && split && (bm->GetWindow() || GetCOREInterface()->GetRendSaveFile())) logMsg(L"Note: 3ds Max uses different color transforms for its frame window and for saved files. Files saved by this render, or from the BLACK BOX RENDER window, match the BLACK BOX RENDER window"); }
#endif
  std::vector<BMM_Color_fl> ln(bw); int x0 = 0, x1 = bw, y0 = 0, y1 = bh; if (rpCopy.rendType == RENDTYPE_REGION) { x0 = std::max(0, o.region[0]); y0 = std::max(0, o.region[1]); x1 = std::min(bw, o.region[2]); y1 = std::min(bh, o.region[3]); }
  if ((int)j->px.size() >= j->w * j->h * 4) for (int y = y0; y < y1 && y + oy < j->h; y++) { int n = std::min(x1, j->w - ox) - x0; if (n <= 0) break; for (int x = 0; x < n; x++) { const float* q = &j->px[((size_t)(y + oy) * j->w + x + x0 + ox) * 4]; ln[x] = BMM_Color_fl(q[0], q[1], q[2], q[3]); } bm->PutPixels(x0, y, n, ln.data()); }
  bm->RefreshWindow(nullptr); if (bm->GetWindow()) UpdateWindow(bm->GetWindow()); if (prog) prog->Progress(1000, 1000); return m.cancelled && stop ? 0 : 1; }

class RendDlg : public RendParamDlg { public: IParamMap2* m[5] = {}; IRendParams* ir; RendDlg(SkyRend* r, IRendParams* i, BOOL prog) : ir(i) {
    static const struct { int d, s; } k[] = {{IDD_SR_QUAL, IDS_SR_QUAL}, {IDD_SR_ENV, IDS_SR_ENV}, {IDD_SR_CHAN, IDS_SR_CHAN}, {IDD_SR_SAVE, IDS_SR_SAVE}, {IDD_SR_CONV, IDS_SR_CONV}}; if (prog) return; // 진행 창에는 더 보일 것이 없다
    for (int q = 0; q < 5; q++) { MCHAR b[128] = {}; LoadString(hInstance, k[q].s, b, 128); m[q] = CreateRParamMap2(q, r->pb, ir, hInstance, MAKEINTRESOURCE(k[q].d), b, q == 2 || q == 4 ? APPENDROLL_CLOSED : 0, q == 1 ? (LangProc*)&koProc : &rendProc); } }
  ~RendDlg() { for (auto& q : m) if (q) { DestroyRParamMap2(q); q = nullptr; } } void AcceptParams() override {} void RejectParams() override {} void DeleteThis() override { delete this; } };
RendParamDlg* SkyRend::CreateParamDialog(IRendParams* i, BOOL prog) { return new RendDlg(this, i, prog); }
