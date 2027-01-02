// V-Ray, Corona 장면을 BLACK BOX RENDER 장면으로 바꾸기: 맵, 재질, 조명, 환경, 카메라, 프록시와 오른쪽 클릭 메뉴
// 렌더할 때 다른 렌더러의 값을 읽는 규칙(convert.cpp, texexport.h, export.cpp)과 같은 결과가 나오게 옮긴다
#include <unordered_set>
#include "bmpmap.h"
#include "procmap.h"
#include "forestpb.h"
#include <functional>
#include <algorithm>
#include <cmath>
#include <maxscript/maxscript.h>
#include <modstack.h>
#include <stdmat.h>
#include <shlwapi.h>
#include <shlobj.h>
#include <control.h>
#include <icustattribcontainer.h>
#include <tvnode.h>
#if MAX_PRODUCT_YEAR_NUMBER >= 2025
#include <CUI/ICuiQuadMenuManager.h>
#include <CUI/ICuiQuadMenu.h>
#include <CUI/ICuiMenu.h>
#endif
static bool isCid(Animatable* a, unsigned long x, unsigned long y) { return a && a->ClassID() == Class_ID(x, y); }
static const Class_ID kForest(2046706114, 494620593), kForestColor(1613723927, 104154128), kForestEdge(1568227357, 1783892597); // Forest Pack의 물체와 맵
static float mxc(Color c) { return std::max(c.r, std::max(c.g, c.b)); }
static Point3 axisZ(INode* n, TimeValue t) { return Normalize(n->GetObjTMAfterWSM(t).GetRow(2)); }
static void walk(INode* n, const std::function<void(INode*)>& f) { for (int i = 0; i < n->NumberOfChildren(); i++) { f(n->GetChildNode(i)); walk(n->GetChildNode(i), f); } }
static Object* baseObj(INode* n) { Object* o = n ? n->GetObjectRef() : nullptr; return o ? o->FindBaseObject() : nullptr; }
static wstr clsOf(ReferenceTarget* r) { MSTR s; if (r) r->GetClassName(s MX_EN); return s.data() ? s.data() : L""; }
static wstr nameOf(MtlBase* m) { MSTR s = m->GetName(); return s.data() ? s.data() : L""; }
static bool foreign(const Props& p) { return p.missing || !_wcsnicmp(p.cls.c_str(), L"VRay", 4) || !_wcsnicmp(p.cls.c_str(), L"Corona", 6); }
// 똑같이 옮길 수 없던 것들. 변환이 끝난 뒤 한 번에 보여 준다
static std::vector<wstr> g_why; static void why(const wstr& s) { if (std::find(g_why.begin(), g_why.end(), s) == g_why.end()) { g_why.push_back(s); logMsg(L"%s", s.c_str()); } }
// 만드는 동안 아직 아무 데도 안 꽂힌 맵을 MAXScript의 쓰레기 청소에서 지킨다
static std::vector<std::unique_ptr<SingleRefMaker>> g_keep; static int g_keepN = 0;
struct Keep { Keep() { g_keepN++; } ~Keep() { if (--g_keepN) return; theHold.Suspend(); g_keep.clear(); theHold.Resume(); } };
static Texmap* keep(Texmap* m) { if (m && g_keepN) { theHold.Suspend(); g_keep.emplace_back(new SingleRefMaker); g_keep.back()->SetRef(m); theHold.Resume(); } return m; }
wstr runMxs(const wstr& s) {
  FPValue r; bool ok = false; try {
    ok = ExecuteMAXScriptScript(s.c_str(), MX_SRC TRUE, &r) != FALSE; } catch (...) {}
  const MCHAR* h = !ok ? nullptr : r.type == TYPE_STRING ? r.s : r.type == TYPE_TSTR_BV && r.tstr ? r.tstr->data() : nullptr; return h ? h : L""; }
static unsigned long long hnd(Animatable* a) { return a ? (unsigned long long)Animatable::GetHandleByAnim(a) : 0; }
static Texmap* texOf(const wstr& h) { Animatable* a = h.empty() ? nullptr : Animatable::GetAnimByHandle((AnimHandle)_wcstoui64(h.c_str(), nullptr, 10)); return a && a->SuperClassID() == TEXMAP_CLASS_ID ? keep((Texmap*)a) : nullptr; }
static wstr fmt(const wchar_t* f, ...) { wchar_t b[4096]; va_list a; va_start(a, f); _vsnwprintf_s(b, _TRUNCATE, f, a); va_end(a); return b; }

// ---------------------------------------------------------------- 변환 진행 표시
// 변환은 3ds Max의 주 스레드에서 돌아 그동안 화면이 멈춘다. 마우스 옆에 작은 창을 띄워 지금 무엇을 바꾸는지와 전체에서 얼마나 왔는지를 막대로 보인다
namespace prog {
// 창은 따로 띄운 스레드가 가진다. 주 스레드가 한 재질에 오래 머물러도 창이 마우스를 따라오고 다시 그려진다. 주 스레드는 숫자와 글만 바꾼다
static std::thread g_th; static std::atomic<HWND> g_w{nullptr}; static std::mutex g_m; static wstr g_name; static std::atomic<int> g_base{0}, g_cnt{0}, g_cur{0}, g_total{1}, g_ver{0}; static HFONT g_font = nullptr; static int g_scale = 1;
static float frac() { int c = g_cnt; return std::min(1.f, (g_base + std::min((int)g_cur, c)) / (float)std::max(1, (int)g_total)); }
static void place(HWND h) { // 마우스 오른쪽 아래에 놓는다. 화면 밖으로 나가면 안쪽으로 당긴다
  POINT p; GetCursorPos(&p); HMONITOR mo = MonitorFromPoint(p, MONITOR_DEFAULTTONEAREST); MONITORINFO mi{sizeof mi}; GetMonitorInfoW(mo, &mi); RECT r; GetWindowRect(h, &r); int w = r.right - r.left, ht = r.bottom - r.top, x = p.x + 18, y = p.y + 22;
  if (x + w > mi.rcWork.right) x = p.x - w - 12; if (y + ht > mi.rcWork.bottom) y = p.y - ht - 12; x = std::max((int)mi.rcWork.left, x); y = std::max((int)mi.rcWork.top, y); if (x != r.left || y != r.top || !IsWindowVisible(h)) SetWindowPos(h, HWND_TOPMOST, x, y, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW); }
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (m == WM_PAINT) { PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps); RECT r; GetClientRect(h, &r); const int s = g_scale, pad = 10 * s; HBRUSH bg = CreateSolidBrush(RGB(38, 38, 38)), edge = CreateSolidBrush(RGB(96, 96, 96)), track = CreateSolidBrush(RGB(70, 70, 70)), fill = CreateSolidBrush(RGB(232, 232, 232));
    FillRect(dc, &r, bg); FrameRect(dc, &r, edge); HGDIOBJ of = SelectObject(dc, g_font ? g_font : (HFONT)GetStockObject(DEFAULT_GUI_FONT)); SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(235, 235, 235)); const float fr = frac(); const int cnt = g_cnt, cur = std::min((int)g_cur, cnt);
    wchar_t pc[16]; swprintf_s(pc, L"%d%%", (int)(fr * 100 + .5f)); RECT t{pad, 6 * s, r.right - pad, r.bottom / 2 + 2 * s}; DrawTextW(dc, pc, -1, &t, DT_RIGHT | DT_SINGLELINE | DT_VCENTER); t.right -= 40 * s; wstr a; { std::lock_guard<std::mutex> k(g_m); a = g_name; } if (cnt > 1) a += L"  " + std::to_wstring(cur) + L" / " + std::to_wstring(cnt); DrawTextW(dc, a.c_str(), -1, &t, DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
    RECT b{pad, r.bottom - 14 * s, r.right - pad, r.bottom - 8 * s}; FillRect(dc, &b, track); b.right = b.left + (int)((b.right - b.left) * fr); FillRect(dc, &b, fill); SelectObject(dc, of); DeleteObject(bg); DeleteObject(edge); DeleteObject(track); DeleteObject(fill); EndPaint(h, &ps); return 0; }
  if (m == WM_TIMER) { static int seen = -1; place(h); int v = g_ver; if (v != seen) { seen = v; InvalidateRect(h, nullptr, FALSE); } return 0; }
  if (m == WM_ERASEBKGND) return 1; if (m == WM_NCHITTEST) return HTTRANSPARENT; if (m == WM_DESTROY) { PostQuitMessage(0); return 0; } return DefWindowProcW(h, m, w, l); }
void begin(int total) { end(); g_total = std::max(1, total); g_base = 0; g_cnt = 0; g_cur = 0; { std::lock_guard<std::mutex> k(g_m); g_name.clear(); } static bool reg = false; if (!reg) { WNDCLASSW c{}; c.lpfnWndProc = proc; c.hInstance = hInstance; c.lpszClassName = L"BlackBoxConvProg"; c.hCursor = LoadCursor(nullptr, IDC_WAIT); RegisterClassW(&c); reg = true; }
  HWND mx = GetCOREInterface()->GetMAXHWnd(); int dpi = 96; if (HDC dc = GetDC(mx)) { dpi = GetDeviceCaps(dc, LOGPIXELSY); ReleaseDC(mx, dc); } g_scale = std::max(1, (dpi + 48) / 96); g_font = (HFONT)SendMessageW(mx, WM_GETFONT, 0, 0);   /* 글꼴은 여기서(주 스레드에서) 받아 둔다. 창의 스레드가 물으면 바쁜 주 스레드를 기다리게 된다 */
  std::atomic<bool> up{false}; g_th = std::thread([&up] { HWND h = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"BlackBoxConvProg", L"", WS_POPUP, 0, 0, 280 * g_scale, 46 * g_scale, nullptr, nullptr, hInstance, nullptr); g_w = h; up = true; if (!h) return; SetTimer(h, 1, 30, nullptr); MSG m; while (GetMessageW(&m, nullptr, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageW(&m); } g_w = nullptr; });
  while (!up) Sleep(1); }
void stage(const wchar_t* name, int count) { wstr n = TW(name); { std::lock_guard<std::mutex> k(g_m); g_name = n; } g_base += g_cnt; g_cnt = std::max(0, count); g_cur = 0; g_ver++; }   /* 앞 단계는 끝난 것으로 치고 다음 단계를 시작한다 */
void tick(int k) { g_cur += k; g_ver++; }
void end() { if (HWND h = g_w) PostMessageW(h, WM_CLOSE, 0, 0); if (g_th.joinable()) g_th.join(); }
}
// ---------------------------------------------------------------- 맵
static const Class_ID kVrBmp(1734939723, 46203261), kVrRand(677264549, 1590766009);
static Texmap* newTex(Class_ID c, Texmap* from) { Texmap* m = (Texmap*)GetCOREInterface()->CreateInstance(TEXMAP_CLASS_ID, c); if (m && from) m->SetName(from->GetName()); return keep(m); }
struct Put { IParamBlock2* b; void F(int i, float v) { b->SetValue(i, 0, v); } void I(int i, int v) { b->SetValue(i, 0, v); } void C(int i, Color c) { b->SetValue(i, 0, c); } void T(int i, Texmap* t) { b->SetValue(i, 0, t); } void S(int i, const wstr& s) { b->SetValue(i, 0, s.c_str()); } };
static Texmap* colTex(Color c, Texmap* from) { Texmap* m = newTex(SKYCC_CID, from); if (m) Put{m->GetParamBlock(0)}.C(SK_color, c); return m; } // 한 가지 색만 있는 맵
static Texmap* freeRand(Texmap* r, Texmap* in) { // VRayUVWRandomizer → BlackBoxUVRandom
  Texmap* s = newTex(SKYUVR_CID, r); if (!s) return in; Props p(r, GetCOREInterface()->GetTime()); Put b{s->GetParamBlock(0)};
  b.T(SV_map, in); b.I(SV_varyBy, p.I(L"mode_by_uv_tile") ? 3 : p.I(L"mode_by_element") ? 1 : p.I(L"mode_by_face_id") ? 2 : 0); b.F(SV_shiftU, p.F(L"variance_u_max", 1) - p.F(L"variance_u_min")); b.F(SV_shiftV, p.F(L"variance_v_max", 1) - p.F(L"variance_v_min")); b.F(SV_rotation, (p.Deg(L"variance_rot_max") - p.Deg(L"variance_rot_min")) / 2);
  b.F(SV_sizeMin, p.F(L"variance_uscale_min", 100) / 100); b.F(SV_sizeMax, p.F(L"variance_uscale_max", 100) / 100); b.I(SV_flipU, p.I(L"variance_u_flip") != 0); b.I(SV_flipV, p.I(L"variance_v_flip") != 0); b.F(SV_blend, p.F(L"tile_blend", .05f) * 2); b.I(SV_seed, p.I(L"seed")); return s; }
static Texmap* tri(Texmap* from, Texmap* in, float size) {
  Texmap* s = newTex(SKYUVR_CID, from); if (!s) return in; Put b{s->GetParamBlock(0)}; b.T(SV_map, in); b.I(SV_varyBy, 0); b.F(SV_shiftU, 0); b.F(SV_shiftV, 0); b.F(SV_rotation, 0); b.F(SV_blend, 0); b.I(SV_projection, 1); b.F(SV_triSize, size); return s; }
static bool fitUV(StdUVGen* s, const float* m, TimeValue t);
static void bmpTake(Texmap* m, TimeValue t) { // BlackBoxBitmap: 안쪽 비트맵에 맞춘 좌표를 값으로 가져온다
  if (!m || m->ClassID() != SKYBMP_CID) return; StdUVGen* g = (StdUVGen*)m->GetTheUVGen(); if (!g) return; float v[5] = {g->GetUScl(t), g->GetVScl(t), g->GetUOffs(t), g->GetVOffs(t), g->GetWAng(t) * 180 / PI}; static const int id[5] = {SB_tileU, SB_tileV, SB_offsetU, SB_offsetV, SB_rotW}; Put b{m->GetParamBlock(0)};
  struct Off { Off() { DisableRefMsgs(); } ~Off() { EnableRefMsgs(); } }; { Off q; for (int i = 0; i < 5; i++) b.F(id[i], v[i]); } /* 하나씩 넣는 동안 아직 안 바뀐 값이 안쪽 비트맵을 되돌리지 않게 한다 */ m->NotifyDependents(FOREVER, PART_ALL, REFMSG_CHANGE); bmpSync(m, t); }
// VRayBitmap → BlackBoxBitmap: 파일, 감마, 자르기, 좌표, 밝기(노출), Output 곡선, 돔 회전, 무작위 배치
static Texmap* vrBitmap(Texmap* m, const Props& p, bool env, TimeValue t) {
  Texmap* z = newTex(SKYBMP_CID, m); if (!z) return nullptr; IParamBlock2* pb = z->GetParamBlock(0); Put b{pb}; wstr f = p.S(L"HDRIMapName"), full = findFile(f), nm = nameOf(m); if (full.empty()) { if (!f.empty()) why(L"Image file not found: " + f); full = f; }
  const wchar_t* ex = PathFindExtensionW(full.c_str()); bool hdr = !_wcsicmp(ex, L".hdr") || !_wcsicmp(ex, L".exr"); int cs = p.I(L"color_space", 3); float g = p.F(L"gamma", 1);
  if (cs == 0 || (cs == 1 && fabsf(g - 1) < .05f) || (cs == 4 && !hdr && grayFile(full))) b.I(SB_gamma, 2); else if (!hdr) { b.I(SB_gamma, 1); if (cs == 1 && fabsf(g - 2.2f) > .05f && g > .05f) b.F(SB_ccGamma, 2.2f / g); } // V-Ray의 자동은 어느 칸에서나 컬러 그림은 sRGB, 흑백(한 채널) 그림은 선형으로 읽는다(실측)
  if (p.I(L"cropplace_on")) { b.F(SB_cropU, p.F(L"cropplace_u")); b.F(SB_cropV, p.F(L"cropplace_v")); b.F(SB_cropW, p.F(L"cropplace_width", 1)); b.F(SB_cropH, p.F(L"cropplace_height", 1)); }
  float mu = p.F(L"multiplier", 1) * p.F(L"rendermultiplier", 1); if (fabsf(mu - 1) > 1e-4f) b.F(SB_exposure, log2f(std::max(1e-6f, mu))); int mt = p.I(L"maptype", 4); bool sky = env || mt != 4;
  if (sky) { float r = p.Deg(L"horizontalrotation") / 360; b.I(SB_mapping, 1); b.F(SB_offsetU, -(r - floorf(r + .5f))); if (p.I(L"horizontalflip") || p.I(L"verticalflip") || fabsf(p.Deg(L"verticalrotation")) > .01f) why(L"Flip and vertical rotation of the HDRI were left out: " + nm); if (mt != 4 && mt != 2) why(L"The HDRI is not a spherical map, check it: " + nm); }
  if (p.I(L"monoOutput") == 1 || p.I(L"rgbOutput") == 1) b.I(SB_channel, 4);   /* Mono output이나 RGB output을 Alpha로 둔 그림(잘라 낸 PNG) */
  b.S(SB_file, full); bmpSync(z, t); z->SetName(m->GetName());
  if (!sky) { ReferenceTarget* q = p.ref(p.find(L"coords")); if (!q) q = m->GetTheUVGen(); { Texmap* rs = p.I(L"mapSource_on", 1) ? p.T(L"mapSource") : nullptr; if (rs && rs->ClassID() == kVrRand) { Props r(rs, t); ReferenceTarget* c = r.ref(r.find(L"coordinates")); if (!c) c = r.ref(r.find(L"coords")); if (c && c->ClassID() == Class_ID(STDUV_CLASS_ID, 0)) q = c; } } /* VRayUVWRandomizer를 거친 그림은 무작위 맵에 적힌 회전·반복·이동으로 놓인다. 그림 자신의 좌표만 읽으면 나뭇결이 90° 돌아간 채 나온다 */ StdUVGen *s = q && q->ClassID() == Class_ID(STDUV_CLASS_ID, 0) ? (StdUVGen*)q : nullptr, *d = (StdUVGen*)z->GetTheUVGen(); if (s && d) {
    Interval iv = FOREVER; s->Update(t, iv); int tl = s->GetTextureTiling(); b.I(SB_mapChannel, std::max(1, s->GetMapChannel())); b.I(SB_mirrorU, (tl & U_MIRROR) != 0); b.I(SB_mirrorV, (tl & V_MIRROR) != 0); b.I(SB_repeatU, (tl & U_WRAP) != 0); b.I(SB_repeatV, (tl & V_WRAP) != 0);
    if (s->GetUVWSource() == UVWSRC_OBJXYZ || s->GetUVWSource() == UVWSRC_WORLDXYZ) d->SetUVWSource(s->GetUVWSource()); // 물체·월드 좌표로 입힌 맵
    if (s->GetUseRealWorldScale() || fabsf(s->GetUAng(t)) > 1e-5f || fabsf(s->GetVAng(t)) > 1e-5f) { Matrix3 M; s->GetUVTransform(M); float k[6] = {M.GetRow(0).x, M.GetRow(1).x, M.GetRow(3).x, M.GetRow(0).y, M.GetRow(1).y, M.GetRow(3).y}; if (!fitUV(d, k, t)) why(L"Turned texture with different U and V repeats, check its placement: " + nm); bmpTake(z, t); }
    else { b.F(SB_tileU, s->GetUScl(t)); b.F(SB_tileV, s->GetVScl(t)); b.F(SB_offsetU, s->GetUOffs(t)); b.F(SB_offsetV, s->GetVOffs(t)); b.F(SB_rotW, s->GetWAng(t) * 180 / PI); } } }
  for (int i = 0; i < m->NumRefs(); i++) if (RefTargetHandle r = m->GetReference(i)) if (r->SuperClassID() == TEXOUTPUT_CLASS_ID) { if (RefTargetHandle c = CloneRefHierarchy(r)) z->ReplaceReference(BR_OUT, c); break; } // 세기, 반전, 곡선
  Texmap* rn = p.I(L"mapSource_on", 1) ? p.T(L"mapSource") : nullptr; if (rn && rn->ClassID() == kVrRand && !sky) { Props r(rn, t); // 무작위 이동·회전·크기
    b.I(SB_varyBy, r.I(L"mode_by_uv_tile") ? 5 : r.I(L"mode_by_element") ? 2 : r.I(L"mode_by_face_id") ? 4 : 1); b.F(SB_shiftU, r.F(L"variance_u_max", 1) - r.F(L"variance_u_min")); b.F(SB_shiftV, r.F(L"variance_v_max", 1) - r.F(L"variance_v_min")); b.F(SB_rotation, (r.Deg(L"variance_rot_max") - r.Deg(L"variance_rot_min")) / 2);
    b.F(SB_sizeMin, r.F(L"variance_uscale_min", 100) / 100); b.F(SB_sizeMax, r.F(L"variance_uscale_max", 100) / 100); b.I(SB_flipU, r.I(L"variance_u_flip") != 0); b.I(SB_flipV, r.I(L"variance_v_flip") != 0); b.F(SB_blend, r.F(L"tile_blend", .05f) * 2); b.I(SB_seed, r.I(L"seed")); }
  bmpSync(z, t); return z; }
static Texmap* triV(Texmap* from, Texmap* in, float size, float deg) { // V-Ray는 물체 가운데에 그림의 한가운데를 놓는다. 다른 곳에서도 쓰는 맵일 수 있어 사본의 좌표를 옮긴다
  Texmap* c = keep((Texmap*)CloneRefHierarchy(in)); if (!c) return tri(from, in, size); TimeValue t = GetCOREInterface()->GetTime(); float w = deg * PI / 180, cs = cosf(w), q = sinf(w); std::set<Texmap*> seen;
  std::function<void(Texmap*)> go = [&](Texmap* m) { if (!m || !seen.insert(m).second) return; if (m->ClassID() == SKYBMP_CID) bmpSync(m, t); UVGen* g = m->GetTheUVGen(); if (g && g->IsStdUVGen()) { Matrix3 M; Interval iv = FOREVER; g->Update(t, iv); g->GetUVTransform(M); float a = M.GetRow(0).x, b = M.GetRow(1).x, d = M.GetRow(0).y, e = M.GetRow(1).y, r[6] = {a * cs + b * q, b * cs - a * q, M.GetRow(3).x + (a + b) * .5f, d * cs + e * q, e * cs - d * q, M.GetRow(3).y + (d + e) * .5f}; fitUV((StdUVGen*)g, r, t); bmpTake(m, t); } for (int i = 0; i < m->NumSubTexmaps(); i++) go(m->GetSubTexmap(i)); }; go(c);
  return tri(from, c, size); }
// UV 좌표가 u' = m0 u + m1 v + m2, v' = m3 u + m4 v + m5 가 되도록 3ds Max의 좌표 값을 정한다
static bool fitUV(StdUVGen* s, const float* m, TimeValue t) {
  float su = sqrtf(m[0] * m[0] + m[3] * m[3]), sv = sqrtf(m[1] * m[1] + m[4] * m[4]), ru = sqrtf(m[0] * m[0] + m[1] * m[1]), rv = sqrtf(m[3] * m[3] + m[4] * m[4]), a = atan2f(m[3], m[0]), best = 1e30f, B[5] = {1, 1, 0, 0, 0}, r[6];
  auto get = [&](float u, float v, float w, float ou, float ov) { s->SetUScl(u, 0); s->SetVScl(v, 0); s->SetWAng(w, 0); s->SetUOffs(ou, 0); s->SetVOffs(ov, 0); Interval iv = FOREVER; s->Update(t, iv); Matrix3 M; s->GetUVTransform(M); r[0] = M.GetRow(0).x; r[1] = M.GetRow(1).x; r[2] = M.GetRow(3).x; r[3] = M.GetRow(0).y; r[4] = M.GetRow(1).y; r[5] = M.GetRow(3).y; };
  float d = m[0] * m[4] - m[1] * m[3]; if (fabsf(d) < 1e-12f) return false;
  for (int k = 0; k < 4; k++) {
    float u = k & 1 ? ru : su, v = k & 1 ? rv : sv, w = k & 2 ? -a : a; if (d < 0) v = -v; get(u, v, w, 0, 0); float q[2] = {r[2], r[5]}; get(u, v, w, .25f, 0); float a0 = (r[2] - q[0]) * 4, a1 = (r[5] - q[1]) * 4; get(u, v, w, 0, .25f); float b0 = (r[2] - q[0]) * 4, b1 = (r[5] - q[1]) * 4; // 오프셋이 결과를 얼마나 움직이는지 재서 거꾸로 푼다
    float D = a0 * b1 - b0 * a1, x = m[2] - q[0], y = m[5] - q[1], ou = fabsf(D) > 1e-12f ? (x * b1 - y * b0) / D : 0, ov = fabsf(D) > 1e-12f ? (y * a0 - x * a1) / D : 0; get(u, v, w, ou, ov); float e = 0; for (int i = 0; i < 6; i++) e += fabsf(r[i] - m[i]); if (e < best) { best = e; float z[5] = {u, v, w, ou, ov}; memcpy(B, z, sizeof B); } }
  get(B[0], B[1], B[2], B[3], B[4]); if (best < 1e-3f * std::max(1e-3f, std::min(1.f, su + sv))) return true; if (!s->GetUseRealWorldScale() && std::min(su, sv) < .0011f) { s->SetUseRealWorldScale(TRUE); if (fitUV(s, m, t)) return true; s->SetUseRealWorldScale(FALSE); get(B[0], B[1], B[2], B[3], B[4]); } // 보통 방식은 반복 수가 .001 아래로 내려가지 않는다
  return false; }
static void setProp(ReferenceTarget* r, const wchar_t* n, float v) { Props p(r, 0); if (auto e = p.find(n)) { int ty = (int)base_type((ParamType2)e->type); if (ty == TYPE_INT || ty == TYPE_BOOL) e->pb->SetValue(e->id, 0, (int)v); else e->pb->SetValue(e->id, 0, v); } }
static Texmap* corBitmap(Texmap* m, const Props& p, bool env) {
  wstr f = p.S(101), cs = p.S(134), full = findFile(f); if (full.empty()) { why(L"Image file not found: " + f); full = f; } float g = p.F(125, -1); const wchar_t* ex = PathFindExtensionW(full.c_str()); bool hdr = !_wcsicmp(ex, L".hdr") || !_wcsicmp(ex, L".exr"), lin = !hdr && (cs == L"raw" || (g > .99f && g < 1.01f));
  if (env) { // 360° 그림은 BlackBoxBitmap으로
    Texmap* z = newTex(SKYBMP_CID, m); if (!z) return m; Put b{z->GetParamBlock(0)}; if (!hdr) b.I(SB_gamma, lin ? 2 : 1); if (p.I(119)) { b.F(SB_cropU, p.F(121)); b.F(SB_cropV, p.F(122)); b.F(SB_cropW, p.F(123, 1)); b.F(SB_cropH, p.F(124, 1)); } float o = -p.Deg(130) / 360; b.I(SB_mapping, 1); b.F(SB_offsetU, o - floorf(o + .5f)); b.S(SB_file, full); bmpSync(z, p.t); z->SetName(m->GetName().length() ? m->GetName() : MSTR(PathFindFileNameW(full.c_str())));
    for (int i = 0; i < m->NumRefs(); i++) if (RefTargetHandle r = m->GetReference(i)) if (r->SuperClassID() == TEXOUTPUT_CLASS_ID) { if (RefTargetHandle c = CloneRefHierarchy(r)) z->ReplaceReference(BR_OUT, c); break; } bmpSync(z, p.t); return z; }
  Texmap* b = keep(bmpTex(full, lin)); if (!b) return m; b->SetName(m->GetName()); if (p.I(119)) { setProp(b, L"clipu", p.F(121)); setProp(b, L"clipv", p.F(122)); setProp(b, L"clipw", p.F(123, 1)); setProp(b, L"cliph", p.F(124, 1)); setProp(b, L"apply", 1); }
  StdUVGen* s = (StdUVGen*)((BitmapTex*)b)->GetUVGen(); if (!s) return b; Color til = p.C(105, Color(1, 1, 1)), off = p.C(106, Color(0, 0, 0)); float W = p.F(129), cw = cosf(W), sw = sinf(W), q[6] = {};
  s->SetMapChannel(std::max(1, p.I(103, 1))); if (p.I(114)) { float iu = 1 / std::max(1e-6f, til.r), iv = 1 / std::max(1e-6f, til.g); q[0] = iu * cw; q[1] = -iu * sw; q[3] = iv * sw; q[4] = iv * cw; q[2] = q[0] * off.r + q[1] * off.g; q[5] = q[3] * off.r + q[4] * off.g; } /* 실제 크기로 입힌 맵도 돌린 각도를 지킨다(모서리 기준) */ else { q[0] = til.r * cw; q[1] = -til.r * sw; q[3] = til.g * sw; q[4] = til.g * cw; q[2] = .5f - q[0] * (.5f + off.r) - q[1] * (.5f + off.g); q[5] = .5f - q[3] * (.5f + off.r) - q[4] * (.5f + off.g); }
  if (!fitUV(s, q, p.t)) why(L"Turned texture with different U and V repeats, check its placement: " + nameOf(m)); return b; }
static bool linOut(Texmap* m, TimeValue t, float& mu, float& ad);
// 3ds Max Composite의 혼합 번호를 BlackBoxMix의 번호로. 없는 방식이면 -1
static int mixNo(int m) { switch (m) { case 0: return SGM_MIX; case 1: return SGM_AVERAGE; case 2: case 11: return SGM_ADD; case 3: return SGM_SUBTRACT; case 4: return SGM_DARKEN; case 5: return SGM_MULTIPLY; case 6: return SGM_COLORBURN; case 7: return SGM_LINEARBURN; case 8: return SGM_LIGHTEN; case 9: return SGM_SCREEN; case 10: return SGM_COLORDODGE; case 14: return SGM_OVERLAY; case 15: return SGM_SOFTLIGHT; case 16: return SGM_HARDLIGHT; case 19: return SGM_DIFFERENCE; case 20: return SGM_EXCLUSION; } return -1; }
struct MixLay { Texmap* map; Color c; Texmap* mask; float amt; int mode; };
// 색이나 맵 하나 위에 층을 쌓은 BlackBoxMix
static Texmap* mixTex(Texmap* from, Texmap* base, Color cb, const std::vector<MixLay>& v, bool alpha) {
  if (v.size() > MIX_LAYERS) return nullptr; Texmap* z = newTex(SKYMIX_CID, from); if (!z) return nullptr; Put b{z->GetParamBlock(0)}; b.T(LX_baseMap, base); b.C(LX_baseColor, cb); b.I(LX_useAlpha, alpha);
  for (int i = 0; i < MIX_LAYERS; i++) { const int j = lxOf(i); const bool on = i < (int)v.size(); b.I(j, on); if (!on) continue; b.C(j + LXO_COLOR, v[i].c); b.T(j + LXO_MAP, v[i].map); b.T(j + LXO_MASK, v[i].mask); b.F(j + LXO_AMOUNT, v[i].amt * 100); b.I(j + LXO_MODE, v[i].mode); } return z; }
static Texmap* blendTex(Texmap* from, Texmap* a, Color ca, Texmap* b, Color cb, Texmap* k, float amt, int mode) { Texmap* x = mixTex(from, a, ca, {{b, cb, k, amt, std::max(0, mixNo(mode))}}, false); return x ? x : a ? a : b; } // mode: 3ds Max Composite의 혼합 번호(0은 섞기)
// 3ds Max의 Mix, RGB Multiply, Composite를 BlackBoxMix로. 똑같이 옮길 수 없으면 nullptr
static Texmap* mixProc(Texmap* m, TimeValue t) {
  const Class_ID c = m->ClassID(); const bool mi = c == Class_ID(MIX_CLASS_ID, 0), rm = c == Class_ID(RGBMULT_CLASS_ID, 0), co = c == Class_ID(COMPOSITE_CLASS_ID, 0); if (!mi && !rm && !co) return nullptr; Props p(m, t); float mu, ad; if (!linOut(m, t, mu, ad)) return nullptr; Texmap* z = nullptr;
  if (co) { auto e = p.find(L"maplist"), k = p.find(L"mask"), o = p.find(L"opacity"), b = p.find(L"blendmode"), en = p.find(L"mapenabled"), ko = p.find(L"maskenabled"); std::vector<MixLay> v;
    for (int i = 0; i < p.count(e); i++) { Texmap* q = (Texmap*)p.ref(e, i); const float w = p.fAt(o, i, 100) / 100; if (!q || !p.fAt(en, i, 1) || w <= 0) continue; const int md = v.empty() ? 0 : mixNo((int)p.fAt(b, i, 0)); if (md < 0) return nullptr; v.push_back({q, Color(0, 0, 0), p.fAt(ko, i, 1) ? (Texmap*)p.ref(k, i) : nullptr, w, md}); }
    if (v.empty()) return nullptr; z = mixTex(m, nullptr, Color(0, 0, 0), v, true); }
  else { Texmap *a = p.I(L"map1enabled", 1) ? p.T(L"map1") : nullptr, *b = p.I(L"map2enabled", 1) ? p.T(L"map2") : nullptr; Color c1 = p.C(L"color1", rm ? Color(1, 1, 1) : Color(0, 0, 0)), c2 = p.C(L"color2", Color(1, 1, 1));
    if (rm) z = mixTex(m, a, c1, {{b, c2, nullptr, 1, SGM_MULTIPLY}}, false);
    else { if (p.I(L"usecurve")) return nullptr; Texmap* k = p.I(L"maskenabled", 1) ? p.T(L"mask") : nullptr; float w = p.F(L"mixamount"); z = mixTex(m, a, c1, {{b, c2, k, k ? 1.f : std::min(1.f, std::max(0.f, w > 1 ? w / 100 : w)), SGM_MIX}}, false); } }
  if (z) { Put b{z->GetParamBlock(0)}; b.F(LX_outMul, mu); b.F(LX_outAdd, ad); } return z; }
// 열 개가 넘으면 묶음을 겹쳐 같은 확률로 고른다
static Texmap* manyTex(Texmap* from, const std::vector<std::pair<Texmap*, Color>>& v, int by, bool seq, float hue, float sat, float gam, int seed, int lo = 0, int n = -1, int dep = 0) {
  if (n < 0) n = (int)v.size(); if (n == 1 && dep) return v[lo].first ? v[lo].first : colTex(v[lo].second, from); Texmap* m = newTex(SKYMULTI_CID, from); if (!m) return nullptr; Put b{m->GetParamBlock(0)}; if (n > SKY_SLOTS && seq) { why(L"Only the first 10 maps in order are used: " + nameOf(from)); n = SKY_SLOTS; } int g = std::min(n, (int)SKY_SLOTS);
  for (int i = 0; i < SKY_SLOTS; i++) { bool on = i < g; b.I(SX_on1 + i * 3, on); if (!on) continue; if (n <= SKY_SLOTS) { b.C(SX_color1 + i * 3, v[lo + i].second); b.T(SX_map1 + i * 3, v[lo + i].first); } else { int a = lo + n * i / g, z = lo + n * (i + 1) / g; b.T(SX_map1 + i * 3, manyTex(from, v, by, false, 0, 0, 0, seed * 31 + i * 7 + 1, a, z - a, dep + 1)); } }
  b.I(SX_varyBy, by); b.I(SX_order, seq); b.F(SX_hue, hue); b.F(SX_saturation, sat); b.F(SX_brightness, 0); b.F(SX_gamma, gam); b.I(SX_seed, seed); b.F(SX_tilesU, 1); b.F(SX_tilesV, 1); b.F(SX_rowShift, 0); return m; }
static wstr mapFolder() { wstr s = GetCOREInterface()->GetCurFilePath().data(); size_t k = s.find_last_of(L"\\/"); return k == wstr::npos ? lang::dir() + L"\\maps" : s.substr(0, k + 1) + L"BlackBox_Maps"; }
static Texmap* bakeTex(Texmap* m) { // 대신할 맵이 없는 V-Ray 맵은 그림으로 구워 둔다
  wstr d = mapFolder(), nm = nameOf(m); for (auto& c : nm) if (wcschr(L"\\/:*?\"<>|#% ", c)) c = L'_'; SHCreateDirectoryExW(nullptr, d.c_str(), nullptr); wstr f, q; for (int i = 1; i < 10000; i++) { f = d + L"\\" + nm + (i > 1 ? L"_" + std::to_wstring(i) : L"") + L".png"; if (!PathFileExistsW(f.c_str())) break; } for (wchar_t c : f) { q += c; if (c == L'\\') q += c; }
  wstr r = runMxs(fmt(L"(local b = renderMap (getAnimByHandle %llu) size:[1024,1024] filter:true; b.filename = \"%s\"; save b; close b; \"ok\")", hnd(m), q.c_str())); if (r != L"ok" || !PathFileExistsW(f.c_str())) { why(L"Could not turn this map into an image: " + clsOf(m) + L", " + nameOf(m)); return m; } why(L"Turned into an image: " + clsOf(m) + L", " + f); Texmap* b = keep(bmpTex(f, false)); if (b) b->SetName(m->GetName()); return b ? b : m; }
// Output 롤아웃이 곱하기와 더하기로 나타나면 그 값을 준다. 곡선이면 false
static bool linOut(Texmap* m, TimeValue t, float& mu, float& ad) {
  mu = 1; ad = 0; for (int i = 0; i < m->NumRefs(); i++) { RefTargetHandle r = m->GetReference(i); if (!r || r->SuperClassID() != TEXOUTPUT_CLASS_ID) continue; TextureOutput* o = (TextureOutput*)r; Interval iv = FOREVER; o->Update(t, iv); auto f = [&](float q) { return o->Filter(AColor(q, q, q, 1.f)); }; AColor a = f(0), b = f(1); ad = a.r; mu = b.r - a.r;
    for (int k = 0; k <= 8; k++) { AColor c = f(k / 8.f); float w = mu * k / 8 + ad; if (fabsf(c.r - w) > 1e-3f || fabsf(c.g - w) > 1e-3f || fabsf(c.b - w) > 1e-3f) return false; } if (fabsf(mu - 1) < 1e-5f) mu = 1; if (fabsf(ad) < 1e-5f) ad = 0; break; } return true; }
static bool gradUV(Texmap* m, Put& b, TimeValue t) { // 평면 UV로 입힌 것만
  UVGen* g = m->GetTheUVGen(); if (!g || !g->IsStdUVGen()) return false; StdUVGen* s = (StdUVGen*)g; Interval iv = FOREVER; s->Update(t, iv); if (s->GetSlotType() == MAPSLOT_ENVIRON || s->GetUVWSource() != UVWSRC_EXPLICIT || s->GetAxis() != AXIS_UV) return false; int tl = s->GetTextureTiling();
  b.I(GD_mapChannel, std::max(1, s->GetMapChannel())); b.I(GD_mirrorU, (tl & U_MIRROR) != 0); b.I(GD_mirrorV, (tl & V_MIRROR) != 0); b.I(GD_repeatU, (tl & U_WRAP) != 0); b.I(GD_repeatV, (tl & V_WRAP) != 0); float v[5] = {s->GetUScl(t), s->GetVScl(t), s->GetUOffs(t), s->GetVOffs(t), s->GetWAng(t)}; bool ok = true;
  if (s->GetUseRealWorldScale() || fabsf(s->GetUAng(t)) > 1e-5f || fabsf(s->GetVAng(t)) > 1e-5f) { Matrix3 M; s->GetUVTransform(M); float k[6] = {M.GetRow(0).x, M.GetRow(1).x, M.GetRow(3).x, M.GetRow(0).y, M.GetRow(1).y, M.GetRow(3).y}; UVGen* z = GetNewDefaultUVGen(); StdUVGen* d = (StdUVGen*)z; ok = fitUV(d, k, t) && !d->GetUseRealWorldScale(); v[0] = d->GetUScl(t); v[1] = d->GetVScl(t); v[2] = d->GetUOffs(t); v[3] = d->GetVOffs(t); v[4] = d->GetWAng(t); z->MaybeAutoDelete(); }
  b.F(GD_tileU, v[0]); b.F(GD_tileV, v[1]); b.F(GD_offsetU, v[2]); b.F(GD_offsetV, v[3]); b.F(GD_rotW, v[4] * 180 / PI); return ok; }
static bool rampKeys(Texmap* m, TimeValue t, float mu, float ad, Put& b) { // Gradient Ramp의 색 위치는 스크립트로 다 읽을 수 없다. 복제본을 곧은 띠로 펴서 0.1% 간격으로 읽고, 꺾이는 곳만 남긴다
  if (fabsf(mu) < 1e-5f) return false; Texmap* c = keep((Texmap*)CloneRefHierarchy(m)); if (!c || runMxs(fmt(L"(try (local g = getAnimByHandle %llu; g.Gradient_Type = 4; g.amount = 0; g.Source_Map_On = false; \"ok\") catch (\"\"))", hnd(c))) != L"ok") return false;
  if (UVGen* g = c->GetTheUVGen()) if (g->IsStdUVGen()) { StdUVGen* s = (StdUVGen*)g; s->SetUseRealWorldScale(FALSE); s->SetUVWSource(UVWSRC_EXPLICIT); s->SetMapChannel(1); s->SetTextureTiling(U_WRAP | V_WRAP); s->SetUScl(1, 0); s->SetVScl(1, 0); s->SetUOffs(0, 0); s->SetVOffs(0, 0); s->SetUAng(0, 0); s->SetVAng(0, 0); s->SetWAng(0, 0); s->SetBlur(.01f, 0); s->SetBlurOffs(0, 0); }
  Interval iv = FOREVER; c->Update(t, iv); BakeSC sc; sc.t = t; sc.d = 1e-6f; const int N = 1000; std::vector<Color> v(N + 1); for (int i = 0; i <= N; i++) { sc.uvw = Point3(std::min(.999999f, std::max(1e-6f, i / (float)N)), .5f, 0.f); AColor q = c->EvalColor(sc); v[i] = Color((q.r - ad) / mu, (q.g - ad) / mu, (q.b - ad) / mu); }
  auto off = [&](int x, int y, int k) { Color w = v[x] + (v[y] - v[x]) * ((k - x) / (float)(y - x)); return std::max(fabsf(v[k].r - w.r), std::max(fabsf(v[k].g - w.g), fabsf(v[k].b - w.b))); };
  std::vector<int> cut; for (float tol = .0015f; tol < .012f; tol *= 2) { // 두 점을 이은 선에서 가장 먼 곳을 차례로 넣고, 필요 없어진 점은 뺀다
    cut = {0, N}; for (bool more = true; more && cut.size() < 60;) { more = false; for (size_t i = 0; i + 1 < cut.size() && cut.size() < 60; i++) { int x = cut[i], y = cut[i + 1], at = -1; float far1 = tol; for (int k = x + 1; k < y; k++) { float e = off(x, y, k); if (e > far1) { far1 = e; at = k; } } if (at >= 0) { cut.insert(cut.begin() + i + 1, at); more = true; } } }
    for (size_t i = 1; i + 1 < cut.size();) { int x = cut[i - 1], y = cut[i + 1]; bool need = false; for (int k = x + 1; k < y && !need; k++) need = off(x, y, k) > tol; if (need) i++; else cut.erase(cut.begin() + i); } if (cut.size() <= 16) break; }
  if (cut.size() > 16) return false; for (int i = 0; i < 16; i++) { int j = GradMap::gdKey(i); bool on = i < (int)cut.size(); b.I(j, on); if (on) { b.C(j + 1, v[cut[i]]); b.F(j + 2, cut[i] * 100.f / N); } } return true; }
static Texmap* bbProc1(Texmap* m, TimeValue t) {
  if (!m) return nullptr; const Class_ID c = m->ClassID(); const bool nz = c == Class_ID(NOISE_CLASS_ID, 0), sk = c == Class_ID(SMOKE_CLASS_ID, 0), gr = c == Class_ID(GRADIENT_CLASS_ID, 0); wstr cl = clsOf(m); const bool ra = cl == L"Gradient Ramp" || cl == L"Gradient_Ramp"; if (!nz && !sk && !gr && !ra) return nullptr; Props p(m, t); float mu, ad; if (!linOut(m, t, mu, ad)) return nullptr;
  if (sk) { // 원본에는 Output 롤아웃이 없다
    XYZGen* g = m->GetTheXYZGen(); int co = g && g->IsStdXYZGen() ? ((StdXYZGen*)g)->GetCoordSystem() : UVW2_COORDS; if (co == UVW2_COORDS) return nullptr; StdXYZGen* s = (StdXYZGen*)g; Texmap* z = newTex(SKYSMOKE_CID, m); if (!z) return nullptr; Put b{z->GetParamBlock(0)};
    b.F(SF_size, p.F(L"size", 40)); b.I(SF_iterations, std::min(20, std::max(1, p.I(L"iterations", 5)))); b.F(SF_exponent, p.F(L"exponent", 1.5f)); b.F(SF_phase, p.F(L"phase")); b.C(SF_color1, p.C(L"color1")); b.C(SF_color2, p.C(L"color2", Color(1, 1, 1))); b.I(SF_map1On, p.I(L"map1on", 1)); b.I(SF_map2On, p.I(L"map2on", 1)); b.T(SF_map1, p.T(L"map1")); b.T(SF_map2, p.T(L"map2"));
    b.I(SF_coord, co == UVW_COORDS ? 2 : co == XYZ_WORLD_COORDS ? 1 : 0); b.I(SF_mapChannel, std::max(1, s->GetMapChannel())); for (int i = 0; i < 3; i++) { b.F(SF_offsetX + i, s->GetOffs(i, t)); b.F(SF_tileX + i, s->GetScl(i, t)); b.F(SF_angleX + i, s->GetAng(i, t) * 180 / PI); } return z; }
  if (nz) {
    XYZGen* g = m->GetTheXYZGen(); int co = g && g->IsStdXYZGen() ? ((StdXYZGen*)g)->GetCoordSystem() : UVW2_COORDS; if (co == UVW2_COORDS) return nullptr; StdXYZGen* s = (StdXYZGen*)g; Texmap* z = newTex(SKYNOISE_CID, m); if (!z) return nullptr; Put b{z->GetParamBlock(0)};
    b.I(NZ_type, p.I(L"type")); b.F(NZ_size, p.F(L"size", 25)); b.F(NZ_levels, p.F(L"levels", 3)); b.F(NZ_phase, p.F(L"phase")); b.F(NZ_low, p.F(L"thresholdlow")); b.F(NZ_high, p.F(L"thresholdhigh", 1)); b.C(NZ_color1, p.C(L"color1")); b.C(NZ_color2, p.C(L"color2", Color(1, 1, 1))); b.I(NZ_map1On, p.I(L"map1enabled", 1)); b.I(NZ_map2On, p.I(L"map2enabled", 1)); b.T(NZ_map1, p.T(L"map1")); b.T(NZ_map2, p.T(L"map2"));
    b.I(NZ_coord, co == UVW_COORDS ? 2 : co == XYZ_WORLD_COORDS ? 1 : 0); b.I(NZ_mapChannel, std::max(1, s->GetMapChannel())); for (int i = 0; i < 3; i++) { b.F(NZ_offsetX + i, s->GetOffs(i, t)); b.F(NZ_tileX + i, s->GetScl(i, t)); b.F(NZ_angleX + i, s->GetAng(i, t) * 180 / PI); } b.F(NZ_outMul, mu); b.F(NZ_outAdd, ad); return z; }
  Texmap* z = newTex(SKYGRAD_CID, m); if (!z) return nullptr; Put b{z->GetParamBlock(0)}; if (!gradUV(m, b, t)) return nullptr; b.F(GD_outMul, mu); b.F(GD_outAdd, ad);
  if (gr) { // 색 세 개. 색 자리에 맵이 꽂힌 것은 옮기지 않는다
    for (int i = 0; i < 3; i++) if (m->GetSubTexmap(i) && m->SubTexmapOn(i)) return nullptr; float ce = p.F(L"color2pos", .5f); for (int i = 0; i < 16; i++) b.I(GradMap::gdKey(i), i < 3); static const wchar_t* cn[3] = {L"color3", L"color2", L"color1"}; for (int i = 0; i < 3; i++) { b.C(GD_color1 + i * 3, p.C(cn[i])); b.F(GD_pos1 + i * 3, i == 0 ? 0.f : i == 1 ? ce * 100 : 100.f); }
    b.I(GD_shape, p.I(L"gradienttype") == 1 ? GS_RADIAL : GS_V); b.I(GD_noiseMid, p.I(L"gradienttype") == 1); b.F(GD_amount, p.F(L"noiseamount")); b.I(GD_noiseType, p.I(L"noisetype")); b.F(GD_noiseSize, p.F(L"noisesize", 1)); b.F(GD_phase, p.F(L"noisephase")); b.F(GD_levels, p.F(L"noiselevels", 4)); b.F(GD_low, p.F(L"noisethresholdlow")); b.F(GD_high, p.F(L"noisethresholdhigh", 1)); b.F(GD_smooth, p.F(L"noisethresholdsmooth")); return z; }
  Texmap* src = nullptr; int ns = m->NumSubTexmaps(); for (int i = 0; i < ns; i++) if (Texmap* q = m->GetSubTexmap(i)) { if (i + 1 < ns) return nullptr; src = q; } int ty = 0, nt = 0, on = 0; float am = 0, sz = 1, ph = 0, lv = 4, lo = 0, hi = 1, sm = 0;
  if (swscanf_s(runMxs(fmt(L"(try (local g = getAnimByHandle %llu; fn f x = formattedPrint (x as float) format:\".6f\"; (g.Gradient_Type as string) + \"|\" + (g.Noise_Type as string) + \"|\" + (if g.Source_Map_On then \"1\" else \"0\") + \"|\" + f g.amount + \"|\" + f g.size + \"|\" + f g.phase + \"|\" + f g.Levels + \"|\" + f g.Low_Threshold + \"|\" + f g.High_Threshold + \"|\" + f g.Threshold_Smoothing) catch (\"\"))", hnd(m))).c_str(), L"%d|%d|%d|%f|%f|%f|%f|%f|%f|%f", &ty, &nt, &on, &am, &sz, &ph, &lv, &lo, &hi, &sm) != 10) return nullptr;
  static const int sh[12] = {GS_CORNER, GS_BOX, GS_DIAG, -1, GS_U, GS_MAP, -1, GS_PONG, GS_RADIAL, GS_SPIRAL, GS_SWEEP, GS_TARTAN}; if (ty < 0 || ty > 11 || sh[ty] < 0) return nullptr; if (sh[ty] == GS_MAP && (!src || !on || am != 0)) return nullptr; if (sh[ty] == GS_MAP) b.T(GD_source, src); if (!rampKeys(m, t, mu, ad, b)) return nullptr;
  b.I(GD_shape, sh[ty]); b.F(GD_amount, am); b.I(GD_noiseType, nt); b.F(GD_noiseSize, sz); b.F(GD_phase, ph); b.F(GD_levels, lv); b.F(GD_low, lo); b.F(GD_high, hi); b.F(GD_smooth, sm); return z; }
Texmap* bbProc(Texmap* m, TimeValue t) { Texmap* z; { Keep k; z = bbProc1(m, t); if (z) z->SetAFlag(A_LOCK_TARGET); } if (z) z->ClearAFlag(A_LOCK_TARGET); return z; }   // 임시 맵은 여기서 지워지고 돌려줄 맵만 남는다
using Memo = std::map<Texmap*, Texmap*>;
static Texmap* freeMap(Texmap* m, Memo& memo, int depth = 0, bool env = false) {
  if (!m || depth > 24) return m; auto it = memo.find(m); if (it != memo.end()) return it->second; memo[m] = m; TimeValue t = GetCOREInterface()->GetTime(); Props p(m, t); wstr nm = nameOf(m);
  auto sub = [&](Texmap* q) { return freeMap(q, memo, depth + 1, env); }; auto is = [&](unsigned long a, unsigned long b) { return isCid(m, a, b); }; auto first = [&]() -> Texmap* { for (int i = 0; i < m->NumSubTexmaps(); i++) if (Texmap* q = m->GetSubTexmap(i)) return sub(q); if (p.missing) { std::vector<int> ids; for (auto& e : p.byId) ids.push_back(e.first); std::sort(ids.begin(), ids.end()); for (int id : ids) { const Props::E* e = p.find(id); if ((int)base_type((ParamType2)e->type) != TYPE_TEXMAP) continue; int n = is_tab((ParamType2)e->type) ? e->pb->Count(e->id) : 1; for (int i = 0; i < n; i++) if (Texmap* q = e->pb->GetTexmap(e->id, t, i)) if (Texmap* z = sub(q)) return z; } } /* 플러그인이 없는 맵은 안의 맵을 내주지 않는다. 값 묶음에 남은 맵을 찾는다 */ return nullptr; }; auto done = [&](Texmap* z) { if (z) memo[z] = z; return memo[m] = z; };
  if (m->ClassID() == kVrBmp) { Texmap* z = vrBitmap(m, p, env, t); if (!z) { why(L"Could not convert the V-Ray bitmap: " + nm); return m; } return done(z); }
  switch (coronaTex(p)) {
    case CT_BITMAP: return done(corBitmap(m, p, env));
    case CT_CC: {
      Texmap* in = sub(p.T(100)); Color tint = p.C(112, Color(1, 1, 1)); float con = p.F(104, 1), br = p.F(109, 0), ev = exp2f(p.F(111)), gm = std::max(.01f, p.F(113, 1)), sat = p.F(103), hue = p.F(124); bool iv = p.I(110) != 0, two = con != 1 || br != 0;
      if (in && !two && !iv && sat == 0 && hue == 0 && gm == 1 && ev == 1 && tint.r == 1 && tint.g == 1 && tint.b == 1) return done(in); Texmap* a = newTex(SKYCC_CID, m); if (!a) return m; while (hue > 180) hue -= 360; while (hue < -180) hue += 360;
      Put b{a->GetParamBlock(0)}; b.T(SK_map, in); b.C(SK_color, p.C(102, Color(.5f, .5f, .5f))); b.F(SK_hue, hue); b.F(SK_saturation, sat); b.F(SK_gamma, gm); for (int i = 0; i < 3; i++) tint[i] = powf(std::max(0.f, tint[i] * ev), 1 / gm); b.C(SK_tint, tint); // 감마 뒤에 곱하는 색이라 같은 결과가 되게 미리 감마를 건다
      if (two) { Texmap* c = newTex(SKYCC_CID, m); Put d{c->GetParamBlock(0)}; float k = std::max(.02f, con - 2 * br); d.T(SK_map, a); d.F(SK_contrast, k - 1); d.F(SK_brightness, con / k - 1); d.I(SK_invert, iv); a = c; } else b.I(SK_invert, iv); return done(a); } // s*con + (.5 - .5con + br) 를 '밝기를 곱한 뒤 대비'로 고쳐 쓴다
    case CT_NORMAL: return done(sub(p.T(500)));
    case CT_COLOR: return done(colTex((p.I(50) == 1 ? p.C(58, p.C(52)) : p.I(50) == 2 ? kelvinColor(p.F(51, 6500)) : p.C(52)) * p.F(56, 1), m));
    case CT_MIX: {
      int o = p.I(200), md = o == 0 || o == 1 ? 2 : o == 2 ? 5 : o == 10 ? 9 : o == 15 ? 14 : 0; Texmap *a = p.I(212, 1) ? sub(p.T(207)) : nullptr, *b = p.I(211, 1) ? sub(p.T(206)) : nullptr, *k = p.I(213, 1) ? sub(p.T(210)) : nullptr;
      return done(blendTex(m, a, p.C(209), b, p.C(208), k, p.F(201, 1), md)); }
    case CT_AO: {
      Texmap* s = newTex(SKYAO_CID, m); if (!s) return m; Put b{s->GetParamBlock(0)}; b.C(SA_occColor, p.C(0, Color(0, 0, 0))); b.C(SA_unoccColor, p.C(1, Color(1, 1, 1))); b.T(SA_occMap, sub(p.T(10))); b.T(SA_unoccMap, sub(p.T(11))); for (int i : {3, 2, 4}) if (auto e = p.find(i)) { int ty = (int)base_type((ParamType2)e->type); if ((ty == TYPE_WORLD || ty == TYPE_FLOAT) && p.F(i) > 0) { b.F(SA_distance, p.F(i)); break; } } return done(s); }
    case CT_TRI: { float s = p.F(109, 10); Texmap* q = sub(p.T(104) ? p.T(104) : p.T(102)); return done(q ? tri(m, q, s > 0 ? s : 1) : nullptr); }
    case CT_RAND: { Texmap* in = sub(p.T(117)); if (!in) in = first(); if (!in) return done(nullptr); Texmap* s = newTex(SKYUVR_CID, m); Put b{s->GetParamBlock(0)}; b.T(SV_map, in); b.I(SV_varyBy, 0); b.F(SV_shiftU, 1); b.F(SV_shiftV, 1); b.F(SV_rotation, 0); b.F(SV_blend, .1f); b.I(SV_seed, 1); why(L"CoronaUVWRandomizer became a random shift per object: " + nm); return done(s); }
    case CT_MULTI: { auto mp = p.find(702), on = p.find(699); std::vector<std::pair<Texmap*, Color>> v; for (int i = 0; i < p.count(mp); i++) { Texmap* q = (Texmap*)p.ref(mp, i); if (q && (!on || p.fAt(on, i, 1) != 0)) if (Texmap* z = sub(q)) v.push_back({z, Color(.5f, .5f, .5f)}); } if (v.empty()) return done(colTex(p.C(703, Color(.5f, .5f, .5f)), m)); why(L"CoronaMultiMap became a random choice per object: " + nm); return done(manyTex(m, v, 0, false, 0, 0, 0, 1)); }
    case CT_TILE: { why(L"CoronaTile keeps only the tile map or color: " + nm); Texmap* q = sub(p.T(705)); return done(q ? q : colTex(p.C(704, Color(.5f, .5f, .5f)), m)); }
    case CT_WIRE: why(L"Wire maps were removed: " + nm); return done(nullptr);
    case CT_SKY: if (env) return m; why(L"A sky map inside a material was removed: " + nm); return done(nullptr);
    default: break; }
  if (is(0x896ef2fc, 0x44bd743f)) { Texmap* q = p.T(L"sourceMap"); if (!q) q = m->GetSubTexmap(0); if (q) { Props s(q, t); if (coronaTex(s) == CT_RAND) { int i = p.I(L"outputChannelIndex"); Texmap* r = i <= 0 ? s.T(117) : (Texmap*)s.ref(s.find(223), i - 1); return done(sub(r ? r : s.T(117))); } if (foreign(s)) return done(sub(q)); } }
  if (is(1912237649, 1912962095)) return done(sub(p.T(L"normal_map")));
  if (is(1492659060, 1941396863)) return done(colTex(p.C(L"color", Color(.5f, .5f, .5f)) * p.F(L"rgb_multiplier", 1), m));
  if (is(551117118, 720907068)) { static const int md[] = {2, 3, 19, 5, 0, 4, 8}; Texmap *a = sub(p.T(L"sourceA")), *b = sub(p.T(L"sourceB")); int o = p.I(L"operator"); if (!a || !b) return done(a ? a : b); if (o < 0 || o > 6 || o == 4) { why(L"Mix mode without an exact match, check it: " + nm); o = 4; } return done(blendTex(m, a, Color(0, 0, 0), b, Color(0, 0, 0), nullptr, std::min(1.f, p.F(L"multiplier", 1)), md[o])); }
  if (is(794196121, 151871140)) { // VRayDirt
    auto mp = [&](const wchar_t* k) -> Texmap* { return p.I((wstr(k) + L"_on").c_str(), 1) ? sub(p.T(k)) : nullptr; }; Texmap* s = newTex(SKYAO_CID, m); if (!s) return m; Put b{s->GetParamBlock(0)}; b.C(SA_occColor, p.C(L"occluded_color", Color(0, 0, 0))); b.C(SA_unoccColor, p.C(L"unoccluded_color", Color(1, 1, 1))); b.T(SA_occMap, mp(L"texmap_occluded_color")); b.T(SA_unoccMap, mp(L"texmap_unoccluded_color")); b.T(SA_distanceMap, mp(L"texmap_radius"));
    b.F(SA_distance, p.F(L"radius", 10)); b.F(SA_falloff, p.F(L"falloff", 0)); b.F(SA_spread, 1 / sqrtf(std::max(1.f, p.F(L"distribution", 1)))); b.I(SA_samples, std::max(1, std::min(16, p.I(L"subdivs", 4)))); b.I(SA_where, p.I(L"mode", 0) == 4 ? 1 : 0); b.I(SA_sameObject, p.I(L"consider_same_object_only") != 0); return done(s); }
  if (is(1974559144, 1743734918)) { Texmap* q = sub(p.T(L"texture") ? p.T(L"texture") : p.T(L"texture_x")); return done(q ? triV(m, q, std::max(1e-3f, p.F(L"size", 1)), p.P3(L"texture_rotation").z) : first()); }
  if (is(1823093773, 1845630197)) { // VRayMultiSubTex
    auto mp = p.find(L"texmap"), cl = p.find(L"texmap_color"), on = p.find(L"texmap_on"), tn = p.find(L"texmap_mapon"); std::vector<std::pair<Texmap*, Color>> v; int nc = p.count(cl), nn = std::min(256, std::max(p.count(mp), nc)); Interval iv; for (int i = 0; i < nn; i++) { if (on && p.fAt(on, i, 1) == 0) continue; Texmap* q = !tn || p.fAt(tn, i, 1) != 0 ? (Texmap*)p.ref(mp, i) : nullptr; Color c(.5f, .5f, .5f); if (i < nc) cl->pb->GetValue(cl->id, t, c, iv, i); v.push_back({sub(q), c}); }
    bool el = p.I(L"random_by_element") != 0, ti = p.I(L"random_by_tile") != 0, fm = p.I(L"random_by_face_mtl_id") != 0, ob = false; for (auto k : {L"random_by_node_handle", L"random_by_render_id", L"random_by_name", L"random_by_particle_id", L"random_by_instance_id", L"random_by_object_id", L"random_by_user_id"}) ob |= p.I(k) != 0;
    if (v.empty() && p.I(L"default_texmap_on", 1) && p.T(L"default_texmap")) v.push_back({sub(p.T(L"default_texmap")), p.C(L"default_color", Color(.5f, .5f, .5f))}); // 목록이 비면 V-Ray는 기본 맵을 쓴다
    return done(v.empty() ? colTex(p.C(L"default_color", Color(.5f, .5f, .5f)), m) : manyTex(m, v, el ? 1 : ti ? 3 : ob ? 0 : 2, !el && !ti && !ob && !fm, p.F(L"random_hue") * 1.8f, p.F(L"random_saturation") * .01f, p.F(L"random_gamma") * .1f, p.I(L"seed"))); } /* V-Ray의 색조·채도·감마 변화는 퍼센트다. 그대로 넣으면 채도 5%가 500%가 되어 바닥 널이 무지개색으로 나왔다. 색조는 한 바퀴의 퍼센트를 위아래 각도로 바꾼다. 감마는 V-Ray 7로 잰 널별 밝기 폭에 맞춘 값이다(1.3일 때 밝기가 위아래 13%쯤 달라진다) */
  if (m->ClassID() == kVrRand) { Texmap* a = first(); return done(a ? freeRand(m, a) : nullptr); }
  if (p.cls == L"VRayColor2Bump") { if (Texmap* a = first()) return done(a); } // 그림으로 굽지 않고 안의 맵을 그대로 쓴다(좌표와 해상도가 남는다)
  if (m->ClassID() == kForestColor) { // Forest Color: 물체마다 맵을 고르거나 색을 조금씩 바꾼다
    auto ml = p.find(L"maplist"), on = p.find(L"maponlist"); std::vector<std::pair<Texmap*, Color>> v; for (int i = 0; i < p.count(ml); i++) { ReferenceTarget* q = p.ref(ml, i); if (q && q->SuperClassID() == TEXMAP_CLASS_ID && p.fAt(on, i, 0) != 0) if (Texmap* z = sub((Texmap*)q)) v.push_back({z, Color(.5f, .5f, .5f)}); }
    bool many = !v.empty(); if (!many) v.push_back({sub(p.T(L"mapbase")), p.C(L"colorbase", Color(1, 1, 1))}); Texmap* r = manyTex(m, v, 0, false, 0, 0, 0, 1); if (!r) return m; Put{r->GetParamBlock(0)}.F(SX_brightness, .1f);
    why((many ? L"Forest Color became a random map for each object: " : L"Forest Color tint became a small brightness change for each object: ") + nm); return done(r); }
  if (m->ClassID() == Class_ID(1957961950, 701392810) || m->ClassID() == Class_ID(3134137225u, 2048005551)) { Texmap* a = first(); why(L"This Chaos Scatter map is not supported, only the map inside was kept: " + nm); return done(a); }
  if (m->ClassID() == kForestEdge) { Texmap* a = first(); why(L"Forest Edge is not supported, only the map inside was kept: " + nm); return done(a); }
  if (p.missing) { Texmap* a = first(); why((a ? L"Plugin not installed, only the map inside was kept: " : L"Plugin not installed, map removed: ") + nm); return done(a); }
  for (int i = 0; i < m->NumSubTexmaps(); i++) if (Texmap* q = m->GetSubTexmap(i)) { Texmap* z = sub(q); if (z != q) m->SetSubTexmap(i, z); }
  if (Texmap* z = bbProc(m, t)) return done(z);   /* 3ds Max의 Noise, Smoke, Gradient: 같은 무늬의 우리 맵으로 */
  if (Texmap* z = mixProc(m, t)) return done(z);   /* Mix, RGB Multiply, Composite: 장면 파일로 저장할 때는 바꾸지 않는다(JOYCG 3D가 이 맵들을 직접 읽는다) */
  if (foreign(p) && !(env && p.cls.find(L"Sky") != wstr::npos)) return done(bakeTex(m)); return m; }
static void freeMaps(Mtl* m, Memo& memo, std::set<Mtl*>& seen) {
  if (!m || !seen.insert(m).second) return; if (m->ClassID() == SKYMTL_CID) { for (int i = 0; i < m->NumSubTexmaps(); i++) if (Texmap* q = m->GetSubTexmap(i)) { Texmap* z = freeMap(q, memo); if (z != q) m->SetSubTexmap(i, z); } takeTiling(m); }
  for (int i = 0; i < m->NumSubMtls(); i++) freeMaps(m->GetSubMtl(i), memo, seen); }

// 장면에 남은 V-Ray·Corona 물체, 재질, 맵의 종류
wstr vrayLeft() {
  std::map<wstr, int> c; std::set<Animatable*> seen; auto hit = [&](ReferenceTarget* r) { wstr w = clsOf(r); if (!_wcsnicmp(w.c_str(), L"VRay", 4) || !_wcsnicmp(w.c_str(), L"Corona", 6) || r->ClassID().PartA() == 0xffffffff) c[w]++; };
  std::function<void(MtlBase*)> mb = [&](MtlBase* m) { if (!m || !seen.insert(m).second) return; hit(m); for (int i = 0; i < m->NumSubTexmaps(); i++) mb(m->GetSubTexmap(i)); if (m->SuperClassID() == MATERIAL_CLASS_ID) for (int i = 0; i < ((Mtl*)m)->NumSubMtls(); i++) mb(((Mtl*)m)->GetSubMtl(i)); };
  walk(GetCOREInterface()->GetRootNode(), [&](INode* n) {
    mb(n->GetMtl()); Object* o = n->GetObjectRef(); while (o && o->SuperClassID() == GEN_DERIVOB_CLASS_ID) { auto* d = (IDerivedObject*)o; for (int i = 0; i < d->NumModifiers(); i++) if (seen.insert(d->GetModifier(i)).second) hit(d->GetModifier(i)); o = d->GetObjRef(); }
    if (!o || !seen.insert(o).second) return; hit(o); for (int i = 0; i < o->NumRefs(); i++) if (auto* r = o->GetReference(i)) { if (r->SuperClassID() == TEXMAP_CLASS_ID) mb((Texmap*)r); else if (r->SuperClassID() == PARAMETER_BLOCK2_CLASS_ID) for (int k = 0; k < r->NumRefs(); k++) if (auto* q = r->GetReference(k)) if (q->SuperClassID() == TEXMAP_CLASS_ID) mb((Texmap*)q); } });
  mb(GetCOREInterface()->GetEnvironmentMap()); wstr s; for (auto& q : c) s += (s.empty() ? L"" : L", ") + q.first + (q.second > 1 ? L" (" + std::to_wstring(q.second) + L")" : L""); return s; }

// ---------------------------------------------------------------- 재질
static Mtl* newSky(Mtl* from) { Mtl* s = (Mtl*)GetCOREInterface()->CreateInstance(MATERIAL_CLASS_ID, SKYMTL_CID); if (s && from) s->SetName(from->GetName()); return s; }
static Mtl* withLayers(Mtl* base, const std::vector<XMtl::Lay>& ly, Mtl* from) { // 바탕 재질의 사본에 층을 더한다(바탕은 다른 곳에서도 쓸 수 있으므로 그대로 둔다)
  Mtl* s = newSky(from); if (!s) return base; IParamBlock2* b = s->GetParamBlock(0); int k = 0;
  if (base && base->ClassID() == SKYMTL_CID) {
    IParamBlock2* a = base->GetParamBlock(0); for (int i = 0; i < a->NumParams(); i++) { ParamID id = a->IndextoID(i); switch ((int)a->GetParameterType(id)) { case TYPE_FLOAT: case TYPE_WORLD: case TYPE_ANGLE: case TYPE_PCNT_FRAC: b->SetValue(id, 0, a->GetFloat(id)); break; case TYPE_INT: case TYPE_BOOL: b->SetValue(id, 0, a->GetInt(id)); break; case TYPE_RGBA: b->SetValue(id, 0, a->GetColor(id)); break; case TYPE_MTL: b->SetValue(id, 0, a->GetMtl(id)); break; case TYPE_TEXMAP: b->SetValue(id, 0, a->GetTexmap(id)); break; } }
    while (k < 3 && b->GetMtl(SM_layer1 + k * 3)) k++; }
  for (auto& l : ly) { if (k >= 3) { why(L"A material has more than 3 layers, the rest were left out: " + nameOf(from)); break; } b->SetValue(SM_layer1 + k * 3, 0, l.m); b->SetValue(SM_layerAmount1 + k * 3, 0, l.w.mx()); b->SetValue(SM_layerMask1 + k * 3, 0, l.w.t); k++; } return s; }
static Mtl* conv(Mtl* m, TimeValue t, std::map<Mtl*, Mtl*>& done, int& n, int depth = 0) {
  if (!m || depth > 12) return m; auto it = done.find(m); if (it != done.end()) return it->second; XMtl x; MtlKind k = readMtl(m, t, x);
  if (k == MK_SKY || k == MK_MULTI) { done[m] = m; for (int i = 0; i < m->NumSubMtls(); i++) if (Mtl* s = m->GetSubMtl(i)) { Mtl* q = conv(s, t, done, n, depth + 1); if (q != s) m->SetSubMtl(i, q); } return m; }
  if (k == MK_WRAP) {
    done[m] = m; Mtl* u = x.under ? conv(x.under, t, done, n, depth + 1) : nullptr; if (x.lay.empty()) return done[m] = u ? u : m; std::vector<XMtl::Lay> ly;
    for (auto l : x.lay) { l.m = conv(l.m, t, done, n, depth + 1); XMtl q; if (l.m && readMtl(l.m, t, q) == MK_MULTI) { why(L"A Multi/Sub-Object material inside a layer uses only its first material: " + nameOf(m)); Mtl* f = nullptr; for (int i = 0; i < l.m->NumSubMtls() && !f; i++) f = l.m->GetSubMtl(i); l.m = f; } if (l.m) ly.push_back(l); }
    n++; XMtl q; if (u && readMtl(u, t, q) == MK_MULTI) { Mtl* c = (Mtl*)GetCOREInterface()->CreateInstance(MATERIAL_CLASS_ID, u->ClassID()); if (!c) return done[m] = u; c->SetName(m->GetName()); ((MultiMtl*)c)->SetNumSubMtls(u->NumSubMtls()); Props pu(u, t), pc(c, t); auto a = pu.find(L"materialIDList"), b = pc.find(L"materialIDList"); // 층 아래가 Multi면 조각마다 층을 얹는다
      for (int i = 0; i < u->NumSubMtls(); i++) { if (a && b) b->pb->SetValue(b->id, 0, a->pb->GetInt(a->id, t, i), i); Mtl* s = u->GetSubMtl(i); c->SetSubMtl(i, s ? withLayers(s, ly, s) : nullptr); } return done[m] = c; }
    return done[m] = withLayers(u, ly, m); }
  if (k == MK_UNKNOWN && Props(m, t).missing) { why(L"Plugin not installed, material not read: " + nameOf(m)); return done[m] = m; }
  if (x.kind == 1) { Mtl* s = (Mtl*)GetCOREInterface()->CreateInstance(MATERIAL_CLASS_ID, SKYSWITCH_CID); if (!s) return m; s->SetName(m->GetName()); done[m] = s; n++; // 광선별 재질(Corona Ray Switch, V-Ray Override)
    for (int i = 0; i < 4; i++) if (x.sw[i]) s->SetSubMtl(i, conv(x.sw[i], t, done, n, depth + 1)); return s; }
  if (x.kind == 2) { Mtl* s = (Mtl*)GetCOREInterface()->CreateInstance(MATERIAL_CLASS_ID, SKYMATTE_CID); if (!s) return m; s->SetName(m->GetName()); IParamBlock2* b = s->GetParamBlock(0); // 그림자만 받는 재질
    b->SetValue(MT_color, 0, Color(x.base.v[0], x.base.v[1], x.base.v[2])); b->SetValue(MT_shadowAmount, 0, x.shadow); n++; return done[m] = s; }
  Mtl* s = newSky(m); if (!s) return m; writeSky(x, s->GetParamBlock(0)); n++; return done[m] = s; }
static bool reaches(ReferenceMaker* from, ReferenceTarget* what, std::set<ReferenceMaker*>& seen, int depth = 0) { if (!from || depth > 24 || !seen.insert(from).second) return false; for (int i = 0; i < from->NumRefs(); i++) { ReferenceTarget* r = from->GetReference(i); if (r == what) return true; if (r && r->SuperClassID() != BASENODE_CLASS_ID && reaches(r, what, seen, depth + 1)) return true; } return false; }
// 장면 물체가 아닌 곳(재질 편집기 Slate의 보관함 등)이 쥐고 있는 재질을 모은다
static void heldMtls(ReferenceMaker* from, std::set<ReferenceMaker*>& seen, std::vector<Mtl*>& out, std::vector<Texmap*>& tex, int depth = 0) {
  if (!from || depth > 16 || !seen.insert(from).second) return; auto go = [&](ReferenceTarget* r) { if (!r) return; SClass_ID sc = r->SuperClassID(); if (sc == BASENODE_CLASS_ID) return; if (sc == TEXMAP_CLASS_ID) { tex.push_back((Texmap*)r); return; } if (sc == MATERIAL_CLASS_ID) { out.push_back((Mtl*)r); return; } heldMtls(r, seen, out, tex, depth + 1); };
  for (int i = 0; i < from->NumRefs(); i++) go(from->GetReference(i)); if (ICustAttribContainer* c = from->GetCustAttribContainer()) go(c); }
static bool hasForeign(Mtl* m, TimeValue t, int depth = 0) { if (!m || depth > 8) return false; if (foreign(Props(m, t, false))) return true; for (int i = 0; i < m->NumSubMtls(); i++) if (hasForeign(m->GetSubMtl(i), t, depth + 1)) return true; return false; }
static const Class_ID kChaos(1672609897, 845042209), kChaosOld(1672609897, 845042208), kChaosColor(3134137225u, 2048005551), kChaosEdge(1957961950, 701392810);
static bool isChaos(Object* o) { return o && (o->ClassID() == kChaos || o->ClassID() == kChaosOld); }
static bool clipNew(INode* q);
static int convMtls(bool sel) {
  Keep kp; Interface* ip = GetCOREInterface(); TimeValue t = ip->GetTime(); std::map<Mtl*, Mtl*> done; Memo maps; std::set<Mtl*> sm; int n = 0; theHold.Begin();
  std::set<INode*> more; // 선택된 Forest Pack·Chaos Scatter 물체가 뿌리는 원본 물체도 함께 바꾼다(선택하지 않았어도 그 물체의 일부다)
  if (sel) walk(ip->GetRootNode(), [&](INode* q) { Object* o = baseObj(q); bool fo = o && o->ClassID() == kForest; if (!q->Selected() || !o || (!fo && !isChaos(o))) return; Props p(o, t); auto e = p.find(fo ? L"cobjlist" : L"modelNodes"); for (int i = 0; i < p.count(e); i++) { ReferenceTarget* r = p.ref(e, i); if (r && r->SuperClassID() == BASENODE_CLASS_ID && r != q) { std::vector<INode*> ps; scatParts((INode*)r, t, ps); more.insert(ps.begin(), ps.end()); } } });
  walk(ip->GetRootNode(), [&](INode* q) { if (sel && !q->Selected() && !more.count(q) && !clipNew(q)) return; Mtl* m = q->GetMtl(); if (!m) return; int n0 = n; Mtl* r = conv(m, t, done, n); if (r != m) q->SetMtl(r); freeMaps(r, maps, sm); if (n > n0) prog::tick(n - n0); });
  for (int i = 0; i < 24; i++) { // 재질 편집기의 칸도 같은 재질로 맞춘다. 장면에 쓰지 않은 V-Ray·Corona 재질도 바꾼다
    MtlBase* b = ip->GetMtlSlot(i); if (!b || b->SuperClassID() != MATERIAL_CLASS_ID) continue; Mtl* m = (Mtl*)b; auto it = done.find(m); Mtl* r = it != done.end() ? it->second : nullptr; if (!r && !sel && foreign(Props(m, t, false))) { int z = 0; r = conv(m, t, done, z); freeMaps(r, maps, sm); } if (r && r != m) ip->PutMtlToMtlEditor(r, i); }
  if (!sel) { // 장면 전체를 바꿀 때는 재질 편집기(Slate)의 보관함처럼 장면 밖에서 옛 재질과 맵을 쥔 곳도 새것을 가리키게 한다. 그러지 않으면 옛 플러그인이 파일에 남아, 그 플러그인이 없는 3ds Max에서 열 때 빠진 플러그인으로 뜬다
    std::vector<Mtl*> held; std::vector<Texmap*> heldT; std::set<ReferenceMaker*> hs; heldMtls(ip->GetTrackViewRootNode(), hs, held, heldT); for (Mtl* m : held) if (!done.count(m) && hasForeign(m, t)) { int z = 0; Mtl* r = conv(m, t, done, z); freeMaps(r, maps, sm); }
    for (Texmap* m : heldT) { bool fo = m->ClassID() == kForestColor || m->ClassID() == kForestEdge || m->ClassID() == Class_ID(1957961950, 701392810) || m->ClassID() == Class_ID(3134137225u, 2048005551); if (maps.count(m) && (maps[m] || !fo)) continue; if (!fo && !foreign(Props(m, t, false))) continue; Texmap* z = maps.count(m) ? nullptr : freeMap(m, maps); if (!z && fo) maps[m] = colTex(Color(1, 1, 1), m); } /* 편집기에 맵만 따로 놓아 둔 것. 안에 맵이 없는 Forest 맵은 흰색으로 둔다 */
    auto swap = [&](ReferenceTarget* a, ReferenceTarget* b) { if (!a || !b || a == b) return; std::set<ReferenceMaker*> seen; if (!reaches(b, a, seen)) b->TransferReferences(a); };
    for (auto& q : done) swap(q.first, q.second); for (auto& q : maps) swap(q.first, q.second); }
  theHold.Accept(L"Convert to BlackBoxMtl"); ip->RedrawViews(t); return n; }
// 재질 편집기의 견본은 편집기용 렌더러가 그린다. 그 칸이 V-Ray나 Corona로 남아 있으면 BlackBoxMtl이 검거나 회색으로 나온다.
// 지금 렌더러가 BLACK BOX RENDER면 편집기를 거기에 묶고, 아니면(선택된 물체만 바꿨을 때) 편집기용 렌더러만 BLACK BOX RENDER로 둔다
static void meditOurs() { runMxs(L"(if (classof renderers.current) == BLACK_BOX_RENDER then (if not renderers.medit_locked do renderers.medit_locked = true) else if (classof renderers.medit) != BLACK_BOX_RENDER do (renderers.medit_locked = false; renderers.medit = BLACK_BOX_RENDER()); \"\")"); }
int convertMaterials(bool sel) { g_why.clear(); int n = convMtls(sel); if (n > 0) meditOurs(); return n; }

// ---------------------------------------------------------------- 조명과 환경
static bool isSkyMap(Texmap* m, TimeValue t) { if (!m) return false; Props p(m, t); return isCid(m, 1212681038, 1660902032) || coronaTex(p) == CT_SKY || p.cls.find(L"Sky") != wstr::npos; }
static XLight g_sun; static bool g_hasSun = false; // 마지막으로 바꾼 해의 원래 값. 하늘의 밝기를 여기에 맞춘다
static void sunFromSky(IParamBlock2* b, Texmap* sky, float mul, TimeValue t, bool hasSun) { Props p(sky, t); Color tint; mul *= vraySky(sky, g_hasSun ? &g_sun : nullptr, t, tint); b->SetValue(SU_skyMul, 0, mul); float l = mxc(tint); b->SetValue(SU_haze, 0, l); b->SetValue(SU_hazeColor, 0, l > 0 ? tint / l : Color(1, 1, 1)); if (!hasSun && p.has(L"turbidity")) b->SetValue(SU_turbidity, 0, p.F(L"turbidity", 2.5f)); }
static int convLights(bool sel) {
  Keep kp; Interface* ip = GetCOREInterface(); TimeValue t = ip->GetTime(); int n = 0; std::vector<INode*> v; INode* sunNode = nullptr; bool dome = false; Memo maps; g_hasSun = false;
  walk(ip->GetRootNode(), [&](INode* q) { Object* o = baseObj(q); if (!o || o->SuperClassID() != LIGHT_CLASS_ID) return; if (o->ClassID() == SKYSUN_CID || o->ClassID() == SKYLIGHT_CID) { XLight x; if (readLight(q, t, x) != LK_NONE && x.on) { if (x.shape == XS_DOME) dome = true; if (x.shape == XS_SUN && !sunNode) { sunNode = q; dome |= x.skyOn; g_sun = x; g_hasSun = true; } } return; } if (!sel || q->Selected()) v.push_back(q); });
  std::stable_sort(v.begin(), v.end(), [&](INode* a, INode* b) { XLight x, y; readLight(a, t, x); readLight(b, t, y); return (x.shape == XS_SUN) > (y.shape == XS_SUN); }); // 해를 먼저 바꿔야 하늘을 그 해에 맞춘다
  struct Ins { Object* o; Color L; bool byArea; }; std::map<Object*, Ins> ins; CorEnv ce; bool corDome = coronaEnv(t, ce) && ce.map && !sel; // 인스턴스 조명은 바꾼 뒤에도 값 하나를 함께 쓴다
  theHold.Begin();
  for (INode* q : v) {
    Object* was = baseObj(q); XLight x; LightKind k = readLight(q, t, x); wstr nm = q->GetName(); if (k != LK_CORONA && k != LK_VRAY && k != LK_STD) { why(L"Light not converted: " + clsOf(baseObj(q)) + L", " + nm); continue; } bool sun = x.shape == XS_SUN, skyDome = x.shape == XS_DOME && isSkyMap(x.tex, t);
    if (auto it = ins.find(was); it != ins.end()) { // 앞에서 바꾼 조명의 인스턴스
      Ins& z = it->second; IParamBlock2* b = z.o->GetParamBlock(0); q->SetObjectRef(z.o); if (x.meshObj) { INode* g = ip->CreateObjectNode(x.meshObj); g->SetName((nm + L"_shape").c_str()); g->SetNodeTM(t, q->GetObjTMAfterWSM(t)); b->Append(SL_nodes, 1, &g); }
      float a = mxc(z.L), c = mxc(x.L); if (!z.byArea && x.shape != XS_DOME && !x.mesh && !x.meshObj && a > 0 && fabsf(c - a) > .01f * a) { INode* f = nullptr; for (INode* g : v) if (baseObj(g) == z.o) { f = g; break; } b->SetValue(SL_units, 0, 1); XLight y; if (f && readLight(f, t, y) != LK_NONE && mxc(y.L) > 0) b->SetValue(SL_intensity, 0, b->GetFloat(SL_intensity) * a / mxc(y.L)); z.byArea = true; } /* 크기만 다른 인스턴스: 전체 빛의 양으로 정해야 저마다 원래 밝기가 된다 */
      n++; continue; }
    if (corDome && k == LK_VRAY && x.shape == XS_DOME && x.on) { x.on = false; why(L"V-Ray dome light turned off, because Corona lights this scene with its own environment: " + nm); }
    Object* o = (Object*)ip->CreateInstance(LIGHT_CLASS_ID, sun || skyDome ? SKYSUN_CID : SKYLIGHT_CID); if (!o) continue; IParamBlock2* pb = o->GetParamBlock(0); auto F = [&](int i, float f) { pb->SetValue(i, 0, f); }; auto I = [&](int i, int f) { pb->SetValue(i, 0, f); };
    if (skyDome) { // 하늘 맵을 단 돔은 하늘만 있는 BlackBoxSun과 같다. 해가 이미 있으면 그 해의 하늘을 켠다
      bool use = x.on && !dome; I(SU_enabled, use && !sunNode); I(SU_mode, 1); F(SU_azimuth, 135); F(SU_altitude, 44.7f); F(SU_sunMul, 0); I(SU_sunVisible, 0); I(SU_skyVisible, x.skyVisible); sunFromSky(pb, x.tex, mxc(x.L), t, false); if (use && sunNode) { IParamBlock2* s = baseObj(sunNode)->GetParamBlock(0); sunFromSky(s, x.tex, mxc(x.L), t, true); s->SetValue(SU_skyVisible, 0, (int)x.skyVisible); } q->SetObjectRef(o); if (use && !sunNode) sunNode = q; dome |= x.on; n++; continue; }
    if (sun) {
      Point3 d = x.sunDir; float az = atan2f(d.x, d.y) * 180 / PI; I(SU_enabled, x.on); F(SU_azimuth, az < 0 ? az + 360 : az); F(SU_altitude, asinf(std::max(-1.f, std::min(1.f, d.z))) * 180 / PI); F(SU_sunMul, x.sunMul); F(SU_sunSize, x.sunSize); pb->SetValue(SU_sunColor, 0, x.sunTint); F(SU_turbidity, x.turbidity); pb->SetValue(SU_ground, 0, x.ground); I(SU_sunVisible, x.sunVisible); if (!x.skyOn) F(SU_skyMul, 0); // V-Ray와 Corona의 해에는 하늘빛이 없다. 하늘은 아래에서 환경 맵을 보고 켠다
      q->SetObjectRef(o); I(SU_mode, Length(axisZ(q, t) - d) < 1e-3f ? 0 : 1); if (x.on && !sunNode) { sunNode = q; g_sun = x; g_hasSun = true; } n++; continue; } // 아이콘이나 타깃이 해 쪽을 가리키면 그대로 움직일 수 있게 둔다
    float mx = std::max(mxc(x.L), 1e-9f); I(SL_enabled, x.on && !x.portal); if (x.portal) why(L"Portal lights are not needed and were turned off: " + nm);
    if (x.mesh && (!x.mesh->Renderable() || x.mesh->IsNodeHidden(TRUE))) { INode* z = ip->CreateObjectNode(x.mesh->GetObjectRef()); z->SetName((nm + L"_shape").c_str()); z->SetNodeTM(t, x.mesh->GetNodeTM(t)); z->SetObjOffsetPos(x.mesh->GetObjOffsetPos()); z->SetObjOffsetRot(x.mesh->GetObjOffsetRot()); z->SetObjOffsetScale(x.mesh->GetObjOffsetScale()); x.mesh = z; } // 숨긴 물체로 만든 조명은 빛날 물체를 따로 둔다
    if (x.meshObj) { INode* z = ip->CreateObjectNode(x.meshObj); z->SetName((nm + L"_shape").c_str()); z->SetNodeTM(t, q->GetObjTMAfterWSM(t)); x.mesh = z; } // 조명 안에만 있던 메시를 물체로 꺼낸다
    if (x.mesh) { INode* z = x.mesh; pb->Append(SL_nodes, 1, &z); } I(SL_shape, x.mesh ? 4 : x.shape == XS_DISK ? 1 : x.shape == XS_DOME ? 3 : x.shape == XS_SPHERE ? 2 : x.shape == XS_CYL ? 5 : 0); F(SL_width, x.w); F(SL_height, x.h); I(SL_units, 0); F(SL_intensity, mx); I(SL_colorMode, 0); pb->SetValue(SL_color, 0, x.L / mx); pb->SetValue(SL_colorMap, 0, freeMap(x.tex, maps, 0, x.shape == XS_DOME));
    F(SL_directional, std::max(0.f, std::min(1.f, x.directional))); F(SL_cone, x.cone); F(SL_penumbra, x.penumbra); I(SL_twoSided, x.twoSided); I(SL_visible, x.shape == XS_DOME ? x.skyVisible : x.visible); I(SL_visibleReflect, x.visRefl || !x.hideSpec); I(SL_visibleRefract, x.visRefr || !x.hideSpec); /* 하이라이트를 잃지 않게 */ if (!x.ies.empty()) { wstr f = findFile(x.ies); pb->SetValue(SL_iesFile, 0, (f.empty() ? x.ies : f).c_str()); if (x.iesMul > 0) F(SL_iesBrightness, x.iesMul); }
    if (x.shape == XS_DOME && x.on) { if (dome) { why(L"Only one environment light is used: " + nm); I(SL_enabled, 0); } dome = true; } if (x.shape == XS_DOME && x.texTurn < 0) { Matrix3 w = q->GetNodeTM(t), m; Point3 ax = w.GetRow(0); m.SetRotateZ(-atan2f(ax.y, ax.x)); m.SetTrans(w.GetTrans()); q->SetNodeTM(t, m); } /* V-Ray 돔은 맵이 반대로 돈다. 바꾼 뒤에도 같은 하늘이 보이게 조명을 반대쪽으로 돌려 둔다 */ q->SetObjectRef(o); ins[was] = {o, x.L, false}; n++; }
  if (!sel) { // 환경. Corona 장면의 HDRI는 돔 조명으로 옮긴다
    Texmap *mx = ip->GetUseEnvironmentMap() ? ip->GetEnvironmentMap() : nullptr, *e = ce.own ? ce.map : mx; if (ce.many) why(L"Only the first map of the Corona environment list is used"); if (ce.extra) why(L"Separate Corona environment maps for the camera, reflections or refractions were left out");
    if (e && isSkyMap(e, t)) {
      if (!dome && !sunNode) { Object* o = (Object*)ip->CreateInstance(LIGHT_CLASS_ID, SKYSUN_CID); IParamBlock2* b = o->GetParamBlock(0); b->SetValue(SU_mode, 0, 1); b->SetValue(SU_azimuth, 0, 135.f); b->SetValue(SU_altitude, 0, 44.7f); b->SetValue(SU_sunMul, 0, 0.f); b->SetValue(SU_sunVisible, 0, 0); sunNode = ip->CreateObjectNode(o); sunNode->SetName(_M("BlackBoxSky")); sunFromSky(b, e, 1, t, false); n++; }
      else if (!dome) sunFromSky(baseObj(sunNode)->GetParamBlock(0), e, 1, t, true); if (!ce.own) ip->SetEnvironmentMap(nullptr); }
    else if (e && (ce.scene || isCorona(Props(e, t, false)))) {
      if (dome) why(L"The scene already has a dome light, so the Corona environment was not added: " + (nameOf(e).empty() ? wstr(PathFindFileNameW(hdriFile(e, t).c_str())) : nameOf(e)));
      else if (Texmap* z = freeMap(e, maps, 0, true)) {
        Object* o = (Object*)ip->CreateInstance(LIGHT_CLASS_ID, SKYLIGHT_CID); Put b{o->GetParamBlock(0)}; float k = std::max(mxc(ce.color), 1e-9f); b.I(SL_shape, 3); b.I(SL_units, 0); b.F(SL_intensity, k); b.I(SL_colorMode, 0); b.C(SL_color, ce.color / k); b.T(SL_colorMap, z);
        INode* q = ip->CreateObjectNode(o); MSTR nm = _M("BlackBoxDome"); ip->MakeNameUnique(nm); q->SetName(nm); dome = true; n++; if (!ce.own) ip->SetEnvironmentMap(nullptr); } }
    else if (e) { Texmap* z = freeMap(e, maps, 0, true); if (z != e) ip->SetEnvironmentMap(z); }
    if (ce.own) { if (mx) { Texmap* z = isSkyMap(mx, t) ? nullptr : freeMap(mx, maps, 0, true); if (z != mx) ip->SetEnvironmentMap(z); ip->SetUseEnvironmentMap(FALSE); } /* Corona는 이때 3ds Max 환경 칸을 쓰지 않는다 */ coronaUsed(); } }
  theHold.Accept(L"Convert to BlackBoxLight"); ip->RedrawViews(t); return n; }
int convertLights() { g_why.clear(); return convLights(false); }

// ---------------------------------------------------------------- 카메라
static void putCam(IParamBlock2* b, const CamRead& c, TimeValue t, float film, float focal) {
  auto F = [&](int i, float v) { b->SetValue(i, t, v); }; const SgCamera& s = c.c; if (s.type == 1) F(CA_orthoWidth, 2 * s.tanHalfX); else { F(CA_film, film); F(CA_focal, focal); } F(CA_shiftX, s.shiftX * 50); F(CA_shiftY, s.shiftY * 50); if (s.focusDist > 0) F(CA_focusDist, s.focusDist);
  F(CA_iso, c.iso); F(CA_fstop, c.N); F(CA_shutter, c.shutter); if (c.ev > -50) F(CA_ev, log2f(c.N * c.N * c.shutter * 100 / c.iso) - c.ev); if (s.lensRadius > 0 && s.type != 1) F(CA_blurMul, s.lensRadius / std::max(1e-9f, focal / mmPerUnit() / c.N * .5f)); }
static int convCams(bool sel) {
  Interface* ip = GetCOREInterface(); TimeValue t = ip->GetTime(); std::vector<INode*> v; walk(ip->GetRootNode(), [&](INode* q) { Object* o = baseObj(q); if (o && o->SuperClassID() == CAMERA_CLASS_ID && o->ClassID() != SKYCAM_CID && (!sel || q->Selected())) v.push_back(q); }); int n = 0; theHold.Begin();
  for (INode* q : v) {
    wstr nm = q->GetName(); CamRead c; if (!readAnyCam(q, t, c)) { why(L"Camera not read: " + nm); continue; } if (c.missing && !c.corona) { why(L"Plugin not installed, camera not read: " + nm); continue; } Object* o = (Object*)ip->CreateInstance(CAMERA_CLASS_ID, SKYCAM_CID); if (!o) continue; IParamBlock2* b = o->GetParamBlock(0); const SgCamera& s = c.c;
    auto lens = [](const CamRead& k, float& fi, float& fo) { float x = std::max(1e-6f, k.c.tanHalfX); if (k.focal > 0) { fo = k.focal; fi = 2 * x * fo; } else { fi = 36; fo = fi * .5f / x; } }; float film, focal; lens(c, film, focal);
    std::vector<std::pair<TimeValue, CamRead>> keys; if (c.animated) { Interval r = ip->GetAnimRange(); int st = GetTicksPerFrame(); while ((r.End() - r.Start()) / st > 3000) st *= 2; for (TimeValue k = r.Start(); k <= r.End(); k += st) { CamRead z; if (readAnyCam(q, k, z)) keys.push_back({k, z}); } }
    b->SetValue(CA_type, 0, s.type == 1 ? 1 : 0); putCam(b, c, 0, film, focal); b->SetValue(CA_useExposure, 0, c.ev > -50); b->SetValue(CA_dof, 0, s.lensRadius > 0); b->SetValue(CA_blurMode, 0, 0); b->SetValue(CA_blades, 0, s.blades); b->SetValue(CA_bladeRot, 0, s.bladeRot * 180 / PI); b->SetValue(CA_autoVertical, 0, 0); bool clip = s.farClip > 0 && (s.nearClip > 0 || s.farClip < 1e29f); b->SetValue(CA_clip, 0, clip); if (clip) { b->SetValue(CA_nearClip, 0, s.nearClip); b->SetValue(CA_farClip, 0, std::min(1e9f, s.farClip)); }
    Matrix3 Q = q->GetNodeTM(t); float td = 0; if (INode* g = q->GetTarget()) td = DotProd(Q.GetTrans() - g->GetNodeTM(t).GetTrans(), Normalize(Q.GetRow(2))); bool onT = td > 1e-3f && (s.lensRadius <= 0 || fabsf(td - s.focusDist) < 1e-3f * td); b->SetValue(CA_focusMode, 0, onT ? 0 : 1); if (onT) b->SetValue(CA_focusDist, 0, td); // 초점이 타깃에 있으면 타깃을 따라가게 둔다
    Point3 R[4]; for (int k = 0; k < 4; k++) R[k] = Point3(s.xform[k], s.xform[4 + k], s.xform[8 + k]); q->SetObjectRef(o); CamView w;
    auto off = [&] { readSkyCam(q, t, w); float e = 0; for (int k = 0; k < 3; k++) e += Length(Normalize(w.M.GetRow(k)) - R[k]); return e; };
    auto tune = [&] { for (int i = 0; i < 8 && s.type != 1; i++) { off(); if (w.tanX > 0) b->SetValue(CA_focal, 0, b->GetFloat(CA_focal) * w.tanX / s.tanHalfX); b->SetValue(CA_shiftX, 0, b->GetFloat(CA_shiftX) + (s.shiftX - w.sx) * 50); b->SetValue(CA_shiftY, 0, b->GetFloat(CA_shiftY) + (s.shiftY - w.sy) * 50); if (s.lensRadius > 0 && w.focus > 0) b->SetValue(CA_focusDist, 0, b->GetFloat(CA_focusDist) * s.focusDist / w.focus); } };
    if (off() > 2e-4f && s.type != 1) { // 기울기 보정(2점 투시)이 있던 카메라
      b->SetValue(CA_autoVertical, 0, 1); b->SetValue(CA_verticalAmount, 0, 1.f);
      if (off() > 2e-3f) { b->SetValue(CA_autoVertical, 0, 0); if (INode* g = q->GetTarget()) { q->SetTMController(NewDefaultMatrix3Controller()); ip->DeleteNode(g, FALSE); b->SetValue(CA_focusMode, 0, 1); } Matrix3 k; for (int i = 0; i < 4; i++) k.SetRow(i, R[i]); q->SetNodeTM(t, k); why(L"The camera was turned to keep its tilt correction: " + nm); }
      tune(); }
    if (off() > 5e-3f || fabsf(w.tanX - s.tanHalfX) > 2e-3f * s.tanHalfX || fabsf(w.sx - s.shiftX) + fabsf(w.sy - s.shiftY) > 5e-3f) why(L"Camera framing may differ slightly: " + nm);
    if (keys.size() > 1) { SuspendAnimate(); AnimateOn(); for (auto& k : keys) { float fi, fo; lens(k.second, fi, fo); putCam(b, k.second, k.first, fi, fo); } AnimateOff(); ResumeAnimate(); } n++; }
  theHold.Accept(L"Convert to BlackBoxCamera"); ip->RedrawViews(t); return n; }
int convertCameras(bool sel) { g_why.clear(); return convCams(sel); }

// ---------------------------------------------------------------- 데칼
// V-Ray·Corona 데칼을 BlackBoxDecal로 바꾼다. 재질은 노드에 붙은 것을 그대로 쓰고(재질 변환이 바꾼다), 상자가 같은 자리에 오도록 물체의 중심을 Z로 옮긴다
static int convDecals(bool sel) {
  Keep kp; Interface* ip = GetCOREInterface(); TimeValue t = ip->GetTime(); std::vector<INode*> v; walk(ip->GetRootNode(), [&](INode* q) { if ((!sel || q->Selected()) && decalKind(baseObj(q), t) != DK_NONE) v.push_back(q); }); std::map<Object*, Object*> ins; Memo maps; int n = 0; theHold.Begin();
  for (INode* q : v) {
    Object* was = baseObj(q); wstr nm = q->GetName(); XDecal x; DecalKind k = readDecal(q, t, x); if (k == DK_NONE) continue; if (!x.ok) { why((x.missing ? L"Plugin not installed, decal not read: " : L"Decal not read: ") + nm); continue; } Object* o = nullptr;
    if (auto it = ins.find(was); it != ins.end()) o = it->second; /* 인스턴스는 바꾼 뒤에도 값 하나를 함께 쓴다 */ else {
      o = (Object*)ip->CreateInstance(GEOMOBJECT_CLASS_ID, SKYDECAL_CID); if (!o) continue; IParamBlock2* b = o->GetParamBlock(0); b->SetValue(DC_enabled, 0, (int)x.on); b->SetValue(DC_width, 0, x.w); b->SetValue(DC_length, 0, x.h); b->SetValue(DC_depth, 0, x.depth); b->SetValue(DC_order, 0, x.order); b->SetValue(DC_bend, 0, x.bend); b->SetValue(DC_bendAxis, 0, x.axis);
      b->SetValue(DC_angleMax, 0, std::max(1.f, std::min(90.f, x.angle))); b->SetValue(DC_bothSides, 0, (int)x.both); b->SetValue(DC_excludeNodes, 0, (int)x.exclude); for (INode* g : x.nodes) b->Append(DC_nodes, 1, &g); if (x.mask) b->SetValue(DC_maskMap, 0, freeMap(x.mask, maps)); ins[was] = o; for (auto& s : x.notes) why(s + nm); }
    Point3 dz = VectorTransform(q->GetObjectTM(t) * Inverse(q->GetNodeTM(t)), Point3(0.f, 0.f, x.zc)); q->SetObjectRef(o); if (Length(dz) > 0) q->SetObjOffsetPos(q->GetObjOffsetPos() + dz); n++; }
  theHold.Accept(L"Convert to BlackBoxDecal"); ip->RedrawViews(t); return n; }

// V-Ray Fur를 BlackBoxScatter의 털로 바꾼다. 가닥을 하나하나 만드는 대신 모양 몇 개를 만들어 뿌리므로 똑같지는 않고 비슷한 모습이 된다. 재질 변환 뒤에 부른다(노드의 재질을 털 재질로 쓴다)
static const Class_ID kVrFur(1383556038, 649286035);
static int convFurs(bool sel) {
  Keep kp; Interface* ip = GetCOREInterface(); TimeValue t = ip->GetTime(); std::vector<INode*> v; walk(ip->GetRootNode(), [&](INode* q) { Object* o = baseObj(q); if ((!sel || q->Selected()) && o && o->ClassID() == kVrFur) v.push_back(q); }); std::map<Object*, Object*> ins; Memo maps; int n = 0; if (v.empty()) return 0; theHold.Begin();
  for (INode* q : v) {
    Object* was = baseObj(q); wstr nm = q->GetName(); Props p(was, t); ReferenceTarget* sr = p.ref(p.find(L"sourceNode")); INode* src = sr && sr->SuperClassID() == BASENODE_CLASS_ID ? (INode*)sr : nullptr; if (!src) { why(L"V-Ray Fur without a source object, not converted: " + nm); continue; } Object* o = nullptr;
    if (auto it = ins.find(was); it != ins.end()) o = it->second; else {
      o = (Object*)ip->CreateInstance(HELPER_CLASS_ID, SKYSCATTER_CID); if (!o) continue; IParamBlock2* b = o->GetParamBlock(0); float len = std::max(1e-5f, p.F(L"length", 15)), bend = p.F(L"bend", 1), grav = p.F(L"gravity", -3); int kn = std::max(1, std::min(32, p.I(L"numKnots", 8)));
      b->Append(CT_surfaces, 1, &src); b->SetValue(CT_furOn, 0, 1); b->SetValue(CT_furLength, 0, len); b->SetValue(CT_furThick, 0, std::max(1e-6f, p.F(L"thickness", .2f))); b->SetValue(CT_furTaper, 0, std::max(0.f, std::min(1.f, p.F(L"taper", 0)))); b->SetValue(CT_furKnots, 0, kn); b->SetValue(CT_furSides, 0, p.I(L"flatNormals", 1) ? 0 : 1);
      b->SetValue(CT_furGravity, 0, std::max(-10.f, std::min(10.f, -grav * bend / 3))); /* V-Ray 기본값(중력 -3, 굽힘 1)이 여기의 1과 비슷하게 처진다 */ b->SetValue(CT_furLean, 0, std::max(0.f, std::min(2.f, p.F(L"directionVar", .2f)))); b->SetValue(CT_furLenVar, 0, std::min(100.f, p.F(L"lengthVar", .2f) * 100)); b->SetValue(CT_furThickVar, 0, std::min(100.f, p.F(L"thicknessVar", .2f) * 100)); b->SetValue(CT_furGravVar, 0, std::min(100.f, p.F(L"gravityVar", .2f) * 100));
      if (p.I(L"curl_enabled")) { b->SetValue(CT_furCurl, 0, std::max(-1440.f, std::min(1440.f, p.F(L"curl_angle") * kn))); why(L"V-Ray Fur curl is only similar, check it: " + nm); }
      b->SetValue(CT_align, 0, 1.f); b->SetValue(CT_slopeMax, 0, 180.f); b->SetValue(CT_slopeMin, 0, 0.f); b->SetValue(CT_sizeMin, 0, 1.f); b->SetValue(CT_sizeMax, 0, 1.f); int lim = b->GetInt(CT_maxCount); double want = 0;
      if (p.I(L"distribution", 1) == 1) { float u = 1000 / mmPerUnit(); double d = (double)p.F(L"perArea", .2f) * u * u; b->SetValue(CT_countMode, 0, 1); b->SetValue(CT_density, 0, (float)std::min(1e6, d)); if (d > 1e6) want = 1e9; } // 넓이마다: 장면 단위²당 개수 → ㎡당 개수
      else { int nf = 0; ObjectState os = src->EvalWorldState(t); if (os.obj && os.obj->CanConvertToType(triObjectClassID)) { TriObject* tr = (TriObject*)os.obj->ConvertToType(t, triObjectClassID); if (tr) { nf = tr->GetMesh().getNumFaces(); if (tr != os.obj) tr->DeleteThis(); } } want = (double)std::max(1, p.I(L"perFace", 1)) * std::max(1, nf); b->SetValue(CT_countMode, 0, 0); b->SetValue(CT_count, 0, (int)std::min(5e6, want)); }
      if (want > lim) why(L"V-Ray Fur has more strands than the Limit of the scatter, raise Limit if needed: " + nm); if (p.I(L"map_density_on", 1)) if (Texmap* m = p.T(L"map_density")) b->SetValue(CT_densityMap, 0, freeMap(m, maps));
      if (p.I(L"placement")) why(L"V-Ray Fur on selected faces or one material ID now covers the whole object: " + nm); bool mp = false; for (auto k : {L"map_length", L"map_thickness", L"map_gravity", L"map_bend", L"map_curl", L"map_direction", L"map_initialDirection"}) mp |= p.T(k) != nullptr; if (mp) why(L"V-Ray Fur maps for length, thickness, bending and direction were left out: " + nm);
      ins[was] = o; }
    o->GetParamBlock(0)->SetValue(CT_furMtl, 0, q->GetMtl()); q->SetObjectRef(o); n++; }
  theHold.Accept(L"Convert to BlackBoxScatter"); ip->RedrawViews(t); return n; }

// ---------------------------------------------------------------- Forest Pack
// Forest Pack이 놓은 자리를 그대로 읽어 BlackBoxScatter에 담는다. 저장해 두면 Forest Pack이 없는 3ds Max에서도 같은 자리에 나온다
struct ForestApi { // Forest Pack이 스크립트에 내놓은 trees 함수들을 이름으로 찾아 부른다
  FPInterface* fi = nullptr; FunctionID fN = FP_NO_FUNCTION, fT = FP_NO_FUNCTION, fG = FP_NO_FUNCTION, fU = FP_NO_FUNCTION; int aT = TYPE_INT, aG = TYPE_INT;
  bool open(Object* o) {
    ClassDesc* cd = GetCOREInterface()->GetDllDir().ClassDir().FindClass(o->SuperClassID(), o->ClassID()); if (!cd) return false;
    for (int i = 0; i < cd->NumInterfaces() && !fi; i++) {
      FPInterface* q = cd->GetInterfaceAt(i); FPInterfaceDesc* d = q ? q->GetDesc() : nullptr; if (!d || !d->internal_name.data() || _wcsicmp(d->internal_name.data(), L"trees")) continue; BaseInterface* b = o->GetInterface(d->GetID()); if (!b) continue;
      fi = (FPInterface*)b; fN = d->FindFn(_M("count")); fT = d->FindFn(_M("getFullTransform")); fG = d->FindFn(_M("getGeomID")); fU = d->FindFn(_M("update"));
      auto ty = [&](FunctionID f) { FPFunctionDef* k = f == FP_NO_FUNCTION ? nullptr : d->GetFnDef(f); return k && k->params.Count() ? (int)k->params[0]->type : (int)TYPE_INT; }; aT = ty(fT); aG = ty(fG); }
    return fi && fN != FP_NO_FUNCTION && fT != FP_NO_FUNCTION && fG != FP_NO_FUNCTION; }
  int count(TimeValue t) { FPValue r; return fi->Invoke(fN, t, r, nullptr) == FPS_OK ? r.i : 0; } void update(TimeValue t) { if (fU != FP_NO_FUNCTION) fi->Invoke(fU, t, nullptr); }
  bool item(TimeValue t, int i, Matrix3& m, int& g) { FPParams a(1, aT, i), b(1, aG, i); FPValue x, y; if (fi->Invoke(fT, t, x, &a) != FPS_OK || (int)root_type(x.type) != (int)TYPE_MATRIX3 || !x.m || fi->Invoke(fG, t, y, &b) != FPS_OK) return false; m = *x.m; g = y.i; return true; } };
// ---------------------------------------------------------------- Forest Pack이 설치되지 않은 3ds Max에서 연 Forest Pack 물체
// 플러그인이 없으면 '없는 플러그인' 물체로 열리고 놓인 자리는 읽을 수 없다. 그래도 값 묶음은 묶음 번호, 값 번호, 형식 그대로 남는다(이름은 사라진다).
// 그래서 번호로 읽어 같은 설정의 스캐터를 새로 뿌린다. 번호는 Forest Pack 9.1.5에서 확인했다
// Forest Pack에 든 분포 맵. 점 하나가 물체 하나이고, 밝기가 임계값을 넘는 점만 물체가 된다. c: 밝기 10, 30, 50, 70, 90%를 넘는 점의 수. pat, gx, gy: 줄이 맞는 맵의 배치 종류와 점 간격
struct FMap { const wchar_t* n; int w, h, c[5], pat, gx, gy; };
static const FMap kFMaps[] = {
  {L"bands", 240, 240, {2563, 2563, 2563, 2563, 2563}, 0, 0, 0}, {L"bands1", 100, 100, {4479, 1983, 605, 95, 2}, 0, 0, 0}, {L"curves1", 128, 128, {7417, 7417, 7417, 7417, 7417}, 0, 0, 0}, {L"curves2", 128, 128, {6765, 6765, 6765, 6765, 6765}, 0, 0, 0},
  {L"dense", 100, 100, {6098, 3748, 1437, 675, 139}, 0, 0, 0}, {L"full", 100, 100, {10000, 10000, 10000, 10000, 10000}, 3, 1, 1}, {L"grid1", 100, 100, {400, 400, 400, 400, 400}, 3, 5, 5}, {L"grid2", 100, 100, {1250, 1250, 1250, 1250, 1250}, 4, 4, 2},
  {L"grid3", 100, 100, {5000, 5000, 5000, 5000, 5000}, 4, 2, 1}, {L"groups1", 100, 100, {1052, 866, 721, 397, 106}, 0, 0, 0}, {L"groups2", 100, 100, {1034, 968, 883, 209, 73}, 0, 0, 0}, {L"hband", 100, 100, {2548, 1035, 357, 68, 3}, 0, 0, 0},
  {L"hline", 100, 100, {50, 50, 50, 50, 50}, 0, 0, 0}, {L"isle1", 100, 100, {668, 359, 229, 122, 31}, 0, 0, 0}, {L"isle2", 100, 100, {1748, 668, 278, 92, 31}, 0, 0, 0}, {L"isle3", 100, 100, {2679, 741, 237, 50, 0}, 0, 0, 0},
  {L"patches1", 128, 128, {5699, 5699, 5699, 5699, 5699}, 0, 0, 0}, {L"patches2", 128, 128, {6595, 6595, 6595, 6595, 6595}, 0, 0, 0}, {L"patches3", 128, 128, {6219, 6219, 6219, 6219, 6219}, 0, 0, 0}, {L"patches4", 128, 128, {5311, 5311, 5311, 5311, 5311}, 0, 0, 0},
  {L"patches5", 128, 128, {6306, 6306, 6306, 6306, 6306}, 0, 0, 0}, {L"patches6", 128, 128, {10294, 10294, 10294, 10294, 10294}, 0, 0, 0}, {L"patches7", 128, 128, {3537, 3537, 3537, 3537, 3537}, 0, 0, 0}, {L"scattered", 100, 100, {85, 85, 85, 85, 85}, 0, 0, 0},
  {L"sine", 100, 100, {1300, 827, 429, 175, 34}, 0, 0, 0}, {L"spread1", 100, 100, {3309, 1178, 943, 906, 673}, 0, 0, 0}, {L"spread2", 100, 100, {3301, 1187, 961, 937, 672}, 0, 0, 0}, {L"spread3", 100, 100, {1915, 595, 477, 460, 336}, 0, 0, 0},
  {L"spread4", 100, 100, {1939, 605, 494, 475, 340}, 0, 0, 0}, {L"streaks1", 128, 128, {7718, 7718, 7718, 7718, 7718}, 0, 0, 0}, {L"streaks2", 128, 128, {6843, 6843, 6843, 6843, 6843}, 0, 0, 0}, {L"streaks3", 128, 128, {6983, 6983, 6983, 6983, 6983}, 0, 0, 0},
  {L"streaks4", 128, 128, {8463, 8463, 8463, 8463, 8463}, 0, 0, 0}, {L"vband", 100, 100, {2548, 1035, 357, 68, 3}, 0, 0, 0}, {L"vline", 100, 100, {50, 50, 50, 50, 50}, 0, 0, 0}, {L"vscattered", 100, 100, {629, 98, 32, 24, 22}, 0, 0, 0}};
static const FMap* forestMap(wstr f) { size_t a = f.find_last_of(L"\\/"); if (a != wstr::npos) f = f.substr(a + 1); a = f.rfind(L'.'); if (a != wstr::npos) f = f.substr(0, a); for (auto& c : f) c = (wchar_t)towlower(c); for (auto& m : kFMaps) if (f == m.n) return &m; return nullptr; }
static float forestDots(const FMap& m, float thr) { // 임계값에서 물체가 되는 점의 비율
  static const float k[5] = {10, 30, 50, 70, 90}; float n; if (thr <= k[0]) n = (float)m.c[0]; else if (thr >= k[4]) n = (float)m.c[4]; else { int i = 0; while (i < 3 && thr > k[i + 1]) i++; n = m.c[i] + (m.c[i + 1] - m.c[i]) * (thr - k[i]) / (k[i + 1] - k[i]); } return n / ((float)m.w * m.h); }
static Object* forestBySettings(INode* q, Object* o, TimeValue t) {
  Interface* ip = GetCOREInterface(); ForestPB p(o, t); wstr nm = q->GetName(); auto cl = [](float v) { return std::max(0.f, std::min(1.f, v)); };
  // 뿌릴 물체: 장면에 있는 물체만 옮길 수 있다
  int no = p.n(FB_GEOM, 5), lost = 0, pid = p.pb(FB_GEOM, 21) ? 21 : 16; std::vector<INode*> srcs, surf, inc, exc, path; wstr mix, own; bool anyOwn = false;
  for (int i = 0; i < no; i++) {
    INode* z = p.node(FB_GEOM, 5, i); std::vector<INode*> ps; if (z && z != q) scatParts(z, t, ps); if (ps.empty()) { lost++; continue; } srcs.push_back(z);
    float sc = p.F(FB_GEOM, 26, 100, i) / 100; mix += (mix.empty() ? L"" : L", ") + fmt(L"%g", p.F(FB_GEOM, pid, 100, i)); own += (own.empty() ? L"" : L", ") + fmt(L"%g", sc); anyOwn |= fabsf(sc - 1) > 1e-4f; if (!z->Renderable()) why(L"This object is set to not render, so its copies will not render either: " + wstr(z->GetName())); }
  if (srcs.empty()) { why(L"This Forest Pack object uses only billboards or library items, not scene objects, so it was left as it is: " + nm); return nullptr; }
  int mode = p.I(FB_DIST, 28); if (mode >= 2) { why(L"This Forest Pack object puts its items on reference objects or particles. They cannot be read without Forest Pack, so it was not converted: " + nm); return nullptr; } // 0 맵, 1 선, 2 기준 물체, 3 입자
  for (int i = 0; i < p.n(FB_SURF, 12); i++) if (INode* z = p.node(FB_SURF, 12, i)) if (z != q) surf.push_back(z);
  int blind = 0, na = std::max(p.n(FB_AREA, 17), p.n(FB_AREA, 18)); for (int i = 0; i < na; i++) { INode* z = p.node(FB_AREA, 17, i); if (z && z != q) (p.I(FB_AREA, 19, 0, i) ? exc : inc).push_back(z); else if (!z && p.I(FB_AREA, 18, 3, i) != 3) blind++; } // 영역 형식 3은 표면 전체라서 물체가 없다
  if (mode == 1) for (int i = 0; i < p.n(FB_DIST, 29); i++) if (INode* z = p.node(FB_DIST, 29, i)) path.push_back(z);
  if (surf.empty() && inc.empty() && path.empty()) { why(L"This Forest Pack object has no surface, area or path left to scatter on, so it was not converted: " + nm); return nullptr; }
  Object* s = (Object*)ip->CreateInstance(HELPER_CLASS_ID, SKYSCATTER_CID); IParamBlock2* b = s ? s->GetParamBlock(0) : nullptr; if (!b) return nullptr; Put w{b};
  for (INode* z : srcs) b->Append(CT_sources, 1, &z); w.S(CT_ratios, mix); if (anyOwn) w.S(CT_sizes, own); for (INode* z : surf) b->Append(CT_surfaces, 1, &z); for (INode* z : inc) b->Append(CT_areas, 1, &z); for (INode* z : exc) b->Append(CT_avoid, 1, &z);
  float u = mmPerUnit() * .001f; // 한 단위가 몇 m인가
  if (!path.empty()) { // 선을 따라 놓은 숲
    for (INode* z : path) b->Append(CT_paths, 1, &z); w.I(CT_pattern, 13); w.F(CT_pathStep, std::max(.001f, p.F(FB_DIST, 31, 1 / u))); w.F(CT_pathOffset, p.F(FB_DIST, 41)); w.I(CT_pathDir, p.I(FB_DIST, 32, 1) ? 0 : 1); w.I(CT_pathSnap, surf.empty() ? 0 : 1);
  } else { // 분포 맵으로 뿌린 숲: 맵 한 장이 units 크기를 덮고 되풀이된다
    if (surf.empty()) for (INode* z : inc) b->Append(CT_surfaces, 1, &z); // 표면 없이 선 안에만 뿌린 숲은 그 선을 바닥으로 쓴다
    int px = std::max(1, p.I(FB_DIST, 13, 100)), py = std::max(1, p.I(FB_DIST, 14, 100)); float ux = std::max(1e-4f, p.F(FB_DIST, 0, 10 / u)), uy = p.I(FB_DIST, 2, 1) ? ux * py / px : std::max(1e-4f, p.F(FB_DIST, 1, ux)); // 비율 잠금이면 세로 크기는 가로를 따른다
    const FMap* m = p.T(FB_DIST, 12) ? nullptr : forestMap(p.S(FB_DIST, 25)); if (!m) why(L"The distribution map of this Forest Pack object is not one of the built-in ones, so the amount was estimated. Please check it: " + nm);
    if (m && m->pat) { w.I(CT_pattern, m->pat); w.F(CT_rowX, ux / px * m->gx); w.F(CT_rowY, uy / py * m->gy); w.F(CT_rowAngle, p.Deg(FB_DIST, 8)); w.F(CT_rowJitter, 0); }
    else { float dots = m ? forestDots(*m, (float)p.I(FB_DIST, 6, 50)) : .15f; w.I(CT_pattern, 0); w.I(CT_countMode, 1); w.F(CT_density, std::max(0.f, std::min(1e6f, dots * px * py / (ux * uy) / (u * u)))); } }
  w.I(CT_seed, abs(p.I(FB_GEN, 1, 1)) % 1000000); w.I(CT_base, 1); w.F(CT_raise, 0);
  bool rot = p.I(FB_XF, 10, 1) != 0, scl = p.I(FB_XF, 11, 1) != 0; auto mx = [&](int x, int y) { return std::min(180.f, std::max(fabsf(p.Deg(FB_XF, x)), fabsf(p.Deg(FB_XF, y)))); };
  float a0 = scl ? p.F(FB_XF, 5, 100) / 100 : 1, a1 = scl ? p.F(FB_XF, 4, 100) / 100 : 1; w.F(CT_sizeMin, std::max(.001f, a0)); w.F(CT_sizeMax, std::max(.001f, std::max(a0, a1))); if (scl && p.I(FB_XF, 8, 1) == 0) { float md = std::max(1e-3f, (a0 + a1) * .5f); w.F(CT_tallMin, std::max(.001f, p.F(FB_XF, 7, 100) / 100 / md)); w.F(CT_tallMax, std::max(.001f, p.F(FB_XF, 6, 100) / 100 / md)); }
  w.F(CT_turn, rot ? mx(2, 3) : 0); w.F(CT_tilt, rot ? std::max(mx(15, 14), mx(17, 16)) : 0); w.F(CT_align, surf.empty() ? 0 : cl(1 - p.F(FB_SURF, 16, 100) / 100)); // direction: 100 곧게 위로, 0 면을 따라
  w.I(CT_noOverlap, p.I(FB_DIST, 9) != 0); w.F(CT_spacing, std::max(.01f, std::min(100.f, p.F(FB_DIST, 5, 100) / 100))); bool lim = p.I(FB_SURF, 4) != 0; w.F(CT_slopeMin, lim ? p.Deg(FB_SURF, 6) : 0); w.F(CT_slopeMax, lim ? p.Deg(FB_SURF, 5) : 180);
  if (p.I(FB_SURF, 1)) { w.I(CT_levelOn, 1); w.F(CT_levelMin, p.F(FB_SURF, 3)); w.F(CT_levelMax, p.F(FB_SURF, 2)); }
  if (p.I(FB_DIST, 17) == 2 && srcs.size() > 1) { float cs = std::max(.001f, p.F(FB_DIST, 19, 20 / u)); w.I(CT_groupOn, 1); w.F(CT_groupSize, cs); w.F(CT_groupEdge, cl(std::max(p.F(FB_DIST, 20), p.F(FB_DIST, 21)) / 100)); w.F(CT_groupMix, 0); w.F(CT_groupSoft, cs * cl(p.F(FB_DIST, 24) / 100)); } // 종류별로 무리 짓기(clusters)
  if (lost) why(fmt(L"%d kinds of objects in this Forest Pack object are billboards or library items, not scene objects, and were left out: ", lost) + nm);
  if (blind) why(fmt(L"%d areas of this Forest Pack object are painted or built in and were not read: ", blind) + nm);
  if (p.I(FB_EDIT, 0)) why(L"Its items were placed by hand in Forest Pack. Those places cannot be read here, so it was scattered again from its settings. Please check it: " + nm);
  if (p.I(FB_CAM, 1)) why(L"This Forest Pack object was limited to the camera view. BlackBox Scatter covers the whole area. Please check it: " + nm);
  return s; }
static int convForests(bool sel, bool goneOnly = false, bool settings = false) {
  Interface* ip = GetCOREInterface(); TimeValue t = ip->GetTime(); std::vector<INode*> v; walk(ip->GetRootNode(), [&](INode* q) { Object* o = baseObj(q); if (o && (forestGone(o, t) || (!goneOnly && o->ClassID() == kForest)) && (!sel || q->Selected())) v.push_back(q); }); if (v.empty()) return 0;
  int n = 0; std::map<Object*, Object*> ins; std::vector<INode*> again; const int kMax = 10000000; theHold.Begin();
  for (INode* q : v) {
    Object* o = baseObj(q); wstr nm = q->GetName(); if (auto it = ins.find(o); it != ins.end()) { q->SetObjectRef(it->second); n++; continue; }
    if (settings || o->ClassID() != kForest) { if (Object* s = forestBySettings(q, o, t)) { q->SetObjectRef(s); ins[o] = s; again.push_back(q); n++; } continue; } // 놓인 자리를 읽을 수 없어 설정으로 다시 뿌린다
    ForestApi a; if (!a.open(o)) { why(L"Forest Pack is not installed in this 3ds Max, so its places cannot be read. Convert the scene in a 3ds Max that has Forest Pack: " + nm); continue; }
    int cnt = a.count(t); if (cnt <= 0) { a.update(t); cnt = a.count(t); } if (cnt > kMax) { why(fmt(L"Only the first %d of %d Forest Pack items were kept: ", kMax, cnt) + nm); cnt = kMax; } Props p(o, t);
    auto node = [&](const Props::E* e, int i) -> INode* { ReferenceTarget* r = p.ref(e, i); return r && r->SuperClassID() == BASENODE_CLASS_ID ? (INode*)r : nullptr; };
    // 뿌릴 물체: 장면에 있는 물체만 옮길 수 있다(Forest Pack 안에만 있는 판이나 라이브러리 물체는 꺼낼 수 없다)
    auto ol = p.find(L"cobjlist"), pl = p.find(L"problist"), sl = p.find(L"scalelist"); int no = p.count(ol), lost = 0; std::vector<int> slot(no, -1); std::vector<INode*> srcs; std::vector<Matrix3> fix; wstr mix, own; bool anyOwn = false;
    for (int i = 0; i < no; i++) {
      INode* z = node(ol, i); std::vector<INode*> ps; if (z && z != q) scatParts(z, t, ps); if (ps.empty()) { lost++; continue; } slot[i] = (int)srcs.size(); srcs.push_back(z);
      Matrix3 O = z->GetObjectTM(t); O.SetTrans(O.GetTrans() - z->GetNodeTM(t).GetTrans()); fix.push_back(Inverse(O)); /* Forest Pack의 행렬은 원본의 피벗 어긋남과 회전, 크기까지 품고 있어서 그만큼 덜어 낸다 */
      float sc = p.fAt(sl, i, 100) / 100; mix += (mix.empty() ? L"" : L", ") + fmt(L"%g", p.fAt(pl, i, 100)); own += (own.empty() ? L"" : L", ") + fmt(L"%g", sc); anyOwn |= fabsf(sc - 1) > 1e-4f; if (!z->Renderable()) why(L"This object is set to not render, so its copies will not render either: " + wstr(z->GetName())); }
    struct Raw { int g; Matrix3 m; }; std::vector<Raw> raw; raw.reserve(cnt); int base = 1; for (int i = 0; i < cnt; i++) { Raw r; if (!a.item(t, i, r.m, r.g)) continue; if (r.g <= 0) base = 0; raw.push_back(r); } // 물체 번호는 1부터 센다. 0이 보이면 0부터 세는 판이다
    std::vector<ScatItem> it; it.reserve(raw.size()); int bad = 0; for (auto& r : raw) { int g = r.g - base, d = g >= 0 && g < no ? slot[g] : -1; if (d < 0) { bad++; continue; } it.push_back({d, fix[d] * r.m}); }
    if (it.empty()) { logMsg(L"Forest Pack %s: items %d, read %d, kinds %d", nm.c_str(), cnt, (int)raw.size(), no); why((bad ? L"This Forest Pack object uses only billboards or library items, not scene objects, so it was left as it is: " : L"No items could be read from the Forest Pack object: ") + nm); continue; }
    Object* s = (Object*)ip->CreateInstance(HELPER_CLASS_ID, SKYSCATTER_CID); IParamBlock2* b = s ? s->GetParamBlock(0) : nullptr; if (!b) continue; Put w{b}; for (INode* z : srcs) b->Append(CT_sources, 1, &z); w.S(CT_ratios, mix); if (anyOwn) w.S(CT_sizes, own);
    // 다시 뿌릴 때 쓸 값. 고정 배치를 쓰는 동안에는 자리에 영향을 주지 않는다
    auto su = p.find(L"surflist"), an = p.find(L"arnodelist"), ie = p.find(L"arincexclist"); int ns = 0; std::vector<INode*> inc; for (int i = 0; i < p.count(su); i++) if (INode* z = node(su, i)) { b->Append(CT_surfaces, 1, &z); ns++; }
    for (int i = 0; i < p.count(an); i++) if (INode* z = node(an, i)) { bool ex = p.fAt(ie, i, 0) != 0; b->Append(ex ? CT_avoid : CT_areas, 1, &z); if (!ex) inc.push_back(z); } if (!ns) for (INode* z : inc) b->Append(CT_surfaces, 1, &z); // 표면 없이 선 안에만 뿌린 숲은 그 선을 바닥으로 쓴다
    bool rot = p.I(L"applyrotation", 1) != 0, scl = p.I(L"applyscale", 1) != 0; auto mx = [&](const wchar_t* x, const wchar_t* y) { return std::min(180.f, std::max(fabsf(p.Deg(x)), fabsf(p.Deg(y)))); }; int kept = (int)it.size();
    w.I(CT_pattern, 2); w.I(CT_countMode, 0); w.I(CT_count, std::min(kept, 5000000)); w.I(CT_maxCount, std::min(kMax, std::max(1000000, kept))); w.I(CT_seed, abs(p.I(L"seed", 1)) % 1000000); w.I(CT_base, 1); w.F(CT_raise, 0);
    float a0 = scl ? p.F(L"scalexmin", 100) / 100 : 1, a1 = scl ? p.F(L"scalexmax", 100) / 100 : 1; w.F(CT_sizeMin, std::max(.001f, a0)); w.F(CT_sizeMax, std::max(.001f, std::max(a0, a1))); if (scl && p.I(L"scalelock", 1) == 0) { float md = std::max(1e-3f, (a0 + a1) * .5f); w.F(CT_tallMin, std::max(.001f, p.F(L"scalezmin", 100) / 100 / md)); w.F(CT_tallMax, std::max(.001f, p.F(L"scalezmax", 100) / 100 / md)); }
    w.F(CT_turn, rot ? mx(L"zrotmin", L"zrotmax") : 0); w.F(CT_tilt, rot ? std::max(mx(L"xrotmin", L"xrotmax"), mx(L"yrotmin", L"yrotmax")) : 0); w.F(CT_align, ns ? std::max(0.f, std::min(1.f, 1 - p.F(L"direction", 100) / 100)) : 0); // direction: 100 곧게 위로, 0 면을 따라
    w.I(CT_noOverlap, p.I(L"collision") != 0); w.F(CT_spacing, std::max(.01f, std::min(100.f, p.F(L"radius", 100) / 100))); bool lim = p.I(L"slopelimited") != 0; w.F(CT_slopeMin, lim ? p.Deg(L"slopemin") : 0); w.F(CT_slopeMax, lim ? p.Deg(L"slopemax") : 180);
    if (p.I(L"altlimited")) { w.I(CT_levelOn, 1); w.F(CT_levelMin, p.F(L"altmin")); w.F(CT_levelMax, p.F(L"altmax")); }
    scatPlaced(s, it); q->SetObjectRef(s); ins[o] = s; n++; if (bad) why(fmt(L"%d Forest Pack items are billboards or library items, not scene objects, and were left out: ", bad) + nm); logMsg(L"Forest Pack %s: %d places kept", nm.c_str(), kept); }
  theHold.Accept(L"Convert Forest Pack");
  if (!again.empty()) why(L"These Forest Pack objects were scattered again from their settings, not from their saved places. Each place is new.");
  for (INode* q : again) { const ScatSet& ss = scatterOf(q, t); int k = (int)ss.items.size(); Object* so = baseObj(q); IParamBlock2* b = so ? so->GetParamBlock(0) : nullptr; logMsg(L"Forest Pack %s: scattered again from its settings, %d objects%s%s", q->GetName(), k, ss.note.empty() ? L"" : L" | ", ss.note.c_str());
    if (!k) why(L"No objects came out of this Forest Pack object. Please check it: " + wstr(q->GetName())); else if (b && ss.note.find(L"limit") != wstr::npos) why(fmt(L"It asks for more than the Limit of %d objects, so it can be thinner than in Forest Pack. Raise Limit in Amount and Pattern if needed, and check it: ", b->GetInt(CT_maxCount, t)) + q->GetName()); }
  ip->RedrawViews(t); return n; }
// ---------------------------------------------------------------- Chaos Scatter
// Chaos Scatter가 놓은 자리를 그대로 읽어 BlackBoxScatter의 고정 배치로 담는다. 자리는 Chaos Scatter가 렌더러에 내주는 인터페이스로 읽는다(함수 순서와 기록의 모양이 Chaos Scatter와 같아야 한다)
namespace chs { struct Rec { size_t structSize = sizeof(Rec); int modelIndex = -1; Matrix3 transform; int narrowedId = -1; };
  struct Fp : public FPMixinInterface { virtual int update(Interval iv, TimeValue ref) = 0; virtual void clear() = 0; virtual int getModelCount() const = 0; virtual INode* getModelNode(int i) const = 0; virtual int getInstanceCount() const = 0; virtual bool getInstanceRecord(int i, TimeValue t, Rec& r) const = 0; virtual void* getInstancePrivateData(int i, TimeValue t) const = 0; virtual int convertInstancesToGeometry(TimeValue t) const = 0; virtual int getInstanceCount(int model, TimeValue t) const = 0; }; }
static int convChaos(bool sel) {
  Interface* ip = GetCOREInterface(); TimeValue t = ip->GetTime(); std::vector<INode*> v; walk(ip->GetRootNode(), [&](INode* q) { Object* o = baseObj(q); if (isChaos(o) && (!sel || q->Selected())) v.push_back(q); }); if (v.empty()) return 0;
  int n = 0; std::map<Object*, Object*> ins; const int kMax = 10000000; float u = mmPerUnit() * .001f; theHold.Begin();
  for (INode* q : v) {
    Object* o = baseObj(q); wstr nm = q->GetName(); if (auto it = ins.find(o); it != ins.end()) { q->SetObjectRef(it->second); n++; continue; } Props p(o, t);
    auto node = [&](const Props::E* e, int i) -> INode* { ReferenceTarget* r = p.ref(e, i); return r && r->SuperClassID() == BASENODE_CLASS_ID ? (INode*)r : nullptr; };
    chs::Fp* fp = (chs::Fp*)o->GetInterface(Interface_ID(0x5784ADE, 0x6ACE5785)); if (!fp) { why(L"This version of Chaos Scatter cannot be read, so the object was left as it is: " + nm); continue; }
    // 놓인 자리를 Chaos Scatter가 렌더러에 내주는 통로로 읽는다. 기록 하나가 인스턴스 하나이고, 행렬은 그 모델 물체의 '물체 좌표 → 월드'다(그룹은 구성원마다 따로 기록된다)
    bool clip = p.I(L"cameraclippingenabled") != 0; if (clip) runMxs(fmt(L"(maxOps.getNodeByHandle %u).cameraClippingEnabled = false", q->GetHandle())); /* 카메라 밖에 있어 빠진 자리까지 모두 읽는다 */
    fp->update(Interval(t, t), t); int cnt = fp->getInstanceCount(), no = std::max(0, fp->getModelCount()), take = std::min(cnt, kMax), mode = p.I(L"scatteringselection", 66), lost = 0, bad = 0; bool surfMode = mode == 66;
    std::vector<chs::Rec> recs; recs.reserve(std::max(0, take)); std::vector<int> slot(no, -1), hc(no, 0); std::vector<Matrix3> fix(no, Matrix3(1)); for (int i = 0; i < take; i++) { chs::Rec r; if (!fp->getInstanceRecord(i, t, r)) continue; if (r.modelIndex < 0 || r.modelIndex >= no) { bad++; continue; } hc[r.modelIndex]++; recs.push_back(r); }
    // 그룹 모델은 구성원마다 따로 기록된다. 구성원들의 자리가 한 덩어리로 맞아떨어지면 그룹 하나를 소스로 삼고, 아니면 구성원을 저마다 소스로 둔다
    std::vector<INode*> srcs, mn(no, nullptr), hd(no, nullptr); std::vector<char> skip(no, 0); wstr mix; int merged = 0; for (int k = 0; k < no; k++) { if (!hc[k]) continue; INode* h = mn[k] = fp->getModelNode(k); while (h && h->IsGroupMember() && h->GetParentNode() && !h->GetParentNode()->IsRootNode()) h = h->GetParentNode(); hd[k] = h; }
    auto offTM = [&](INode* a, INode* org) { Matrix3 O = a->GetObjectTM(t); O.SetTrans(O.GetTrans() - org->GetNodeTM(t).GetTrans()); return O; }; auto nearTM = [](const Matrix3& a, const Matrix3& c) { for (int i = 0; i < 4; i++) { Point3 d = a.GetRow(i) - c.GetRow(i); float tol = i < 3 ? 2e-3f : .02f + 1e-4f * Length(c.GetRow(3)); if (fabsf(d.x) > tol || fabsf(d.y) > tol || fabsf(d.z) > tol) return false; } return true; };
    for (int k = 0; k < no; k++) { if (!hc[k] || skip[k]) continue; INode* z = mn[k]; std::vector<INode*> ps, ls; if (z && z != q) { scatParts(z, t, ps); scatLights(z, ls); } if (ps.empty() && ls.empty()) { lost++; bad += hc[k]; continue; } INode* src = z;
      if (hd[k] && hd[k] != z) { std::vector<int> mem; for (int j = 0; j < no; j++) if (hc[j] && hd[j] == hd[k]) mem.push_back(j); std::vector<INode*> gp, gl; scatParts(hd[k], t, gp); scatLights(hd[k], gl); bool ok = gl.empty() && gp.size() == mem.size() && mem[0] == k; for (int j : mem) ok = ok && hc[j] == hc[k] && std::find(gp.begin(), gp.end(), mn[j]) != gp.end();
        if (ok) { const chs::Rec* r0 = nullptr; for (auto& r : recs) if (r.modelIndex == k) { r0 = &r; break; } Matrix3 X = Inverse(offTM(z, hd[k])) * r0->transform; for (int j : mem) { if (j == k || !ok) continue; Matrix3 want = offTM(mn[j], hd[k]) * X; bool hit = false; for (auto& r : recs) if (r.modelIndex == j && nearTM(r.transform, want)) { hit = true; break; } ok = hit; } }
        if (ok) { src = hd[k]; for (int j : mem) if (j != k) { skip[j] = 1; merged += hc[j]; } } }
      slot[k] = (int)srcs.size(); srcs.push_back(src); fix[k] = Inverse(offTM(z, src)); /* 스캐터는 원본의 피벗 어긋남과 회전, 크기를 다시 입히므로 그만큼 덜어 낸다 */ mix += (mix.empty() ? L"" : L", ") + fmt(L"%d", hc[k]); if (!z->Renderable()) why(L"This object is set to not render, so its copies will not render either: " + wstr(z->GetName())); }
    std::vector<ScatItem> it; it.reserve(recs.size()); Matrix3 hi = Inverse(q->GetObjectTM(t)); for (auto& r : recs) { int d = slot[r.modelIndex]; if (d >= 0) it.push_back({d, fix[r.modelIndex] * r.transform * hi}); } if (cnt > kMax) why(fmt(L"Only the first %d of %d Chaos Scatter instances were kept: ", kMax, cnt) + nm);
    if (it.empty()) { logMsg(L"Chaos Scatter %s: instances %d, kinds %d", nm.c_str(), cnt, no); why((lost ? L"This Chaos Scatter object has no scene objects to scatter, so it was left as it is: " : L"No instances could be read from the Chaos Scatter object, so it was left as it is: ") + nm); continue; }
    Object* s = (Object*)ip->CreateInstance(HELPER_CLASS_ID, SKYSCATTER_CID); IParamBlock2* b = s ? s->GetParamBlock(0) : nullptr; if (!b) continue; Put w{b}; for (INode* z : srcs) b->Append(CT_sources, 1, &z); w.S(CT_ratios, mix);
    // 다시 뿌릴 때 쓸 값. 고정 배치를 쓰는 동안에는 자리에 영향을 주지 않는다
    auto on = [&](const Props::E* e, int i) { return !e || i >= p.count(e) || p.fAt(e, i, 1) != 0; }; auto tg = p.find(L"targetnodes"), inl = p.find(L"includenodes"), exl = p.find(L"excludenodes"), ine = p.find(L"includeenablers"), exe = p.find(L"excludeenablers"); int ns = 0;
    for (int i = 0; i < p.count(tg); i++) if (INode* z = node(tg, i)) { Object* zb = baseObj(z); if (zb && zb->SuperClassID() == SHAPE_CLASS_ID && !surfMode) b->Append(CT_paths, 1, &z); else { b->Append(CT_surfaces, 1, &z); ns++; } }
    for (int i = 0; i < p.count(inl); i++) if (INode* z = node(inl, i)) if (on(ine, i)) b->Append(CT_areas, 1, &z); for (int i = 0; i < p.count(exl); i++) if (INode* z = node(exl, i)) if (on(exe, i)) b->Append(CT_avoid, 1, &z);
    int kept = (int)it.size(), want = surfMode ? p.I(L"surfacerandominstancecount", 1000) : std::max(1, cnt); bool dens = surfMode && p.I(L"surfacerandomusedensity") != 0; float edge = std::max(1e-4f, p.F(L"surfacerandomedgesize", 100));
    w.I(CT_pattern, 2); if (dens) { w.I(CT_countMode, 1); w.F(CT_density, std::max(0.f, std::min(1e6f, want / (edge * u * edge * u)))); } else w.I(CT_countMode, 0); w.I(CT_count, std::min(std::max(kept, want), 5000000)); w.I(CT_maxCount, std::min(10000000, std::max(std::max(1000000, kept), p.I(L"instancecountlimit", 1000000)))); w.I(CT_seed, abs(p.I(L"seed", 1)) % 1000000); w.I(CT_base, 1); w.F(CT_raise, 0);
    Point3 s0 = p.P3(L"scalefrom"), s1 = p.P3(L"scaleto"); if (std::max(s0.x, s1.x) > 20) { s0 /= 100; s1 /= 100; } /* 퍼센트 값은 비율로 저장돼 있다 */ Point3 r0 = p.P3(L"rotationfrom"), r1 = p.P3(L"rotationto"); if (std::max(std::max(fabsf(r0.z), fabsf(r1.z)), std::max(std::max(fabsf(r0.x), fabsf(r1.x)), std::max(fabsf(r0.y), fabsf(r1.y)))) <= 6.2832f) { r0 *= 57.29578f; r1 *= 57.29578f; } /* 각도는 라디안으로 저장돼 있다 */ float a0 = std::max(.001f, std::min(s0.x, s1.x)), a1 = std::max(a0, std::max(s0.x, s1.x)); w.F(CT_sizeMin, a0); w.F(CT_sizeMax, a1);
    if (!p.I(L"scaleuniform", 1)) { float md = std::max(1e-3f, (a0 + a1) * .5f); w.F(CT_tallMin, std::max(.001f, std::min(s0.z, s1.z) / md)); w.F(CT_tallMax, std::max(.001f, std::max(s0.z, s1.z) / md)); }
    auto half = [](float a, float c) { return std::min(180.f, std::max(std::max(fabsf(a), fabsf(c)), fabsf(c - a) * .5f)); }; w.F(CT_turn, half(r0.z, r1.z)); w.F(CT_tilt, std::max(half(r0.x, r1.x), half(r0.y, r1.y))); w.F(CT_align, ns ? std::max(0.f, std::min(1.f, p.F(L"rotationnormalalignment", 0))) : 0);
    w.I(CT_noOverlap, p.I(L"collisionavoid") != 0); w.F(CT_spacing, std::max(.01f, std::min(100.f, p.F(L"collisionstrictness", 100) / 100))); bool lim = p.I(L"surfaceslopelimitenabled") != 0; w.F(CT_slopeMin, lim ? p.Deg(L"surfaceslopeuptonormalanglefrom") : 0); w.F(CT_slopeMax, lim ? p.Deg(L"surfaceslopeuptonormalangleto") : 180);
    if (p.I(L"altitudelimitationenabled")) { w.I(CT_levelOn, 1); w.F(CT_levelMin, p.F(L"altitudelimitationfrom")); w.F(CT_levelMax, p.F(L"altitudelimitationto")); } if (Texmap* dm = p.T(L"densitymap")) w.T(CT_densityMap, dm);
    if (p.I(L"edgetrimmingenabled")) { w.I(CT_cutEdge, 1); why(L"Edge trimming became Cut at the surface edge. Please check it: " + nm); } if (clip) why(L"This Chaos Scatter object was limited to the camera view. BlackBox Scatter keeps every place, also outside the view: " + nm);
    if (p.I(L"temporalconsistency")) why(L"This Chaos Scatter object follows an animated surface. BlackBox Scatter keeps the places of the current frame: " + nm);
    if (lost) why(fmt(L"%d kinds of objects in this Chaos Scatter object are not scene objects and were left out: ", lost) + nm); if (bad) why(fmt(L"%d Chaos Scatter instances could not be matched to an object and were left out: ", bad) + nm);
    { scatPlaced(s, it); logMsg(L"Chaos Scatter %s: %d places kept of %d", nm.c_str(), kept, (int)recs.size() - merged); }
    q->SetObjectRef(s); ins[o] = s; n++; }
  theHold.Accept(L"Convert Chaos Scatter");
  ip->RedrawViews(t); return n; }
int convertChaos(bool sel) { g_why.clear(); return convChaos(sel); }
// 파일을 연 뒤: Forest Pack이 없는 3ds Max인데 Forest Pack 물체가 있으면 스캐터로 바꿀지 묻는다. 물음은 여는 일이 다 끝난 뒤에 띄운다
int convertForest(bool sel, bool settings) { g_why.clear(); return convForests(sel, false, settings); }
// 설정으로 바꿀 수 있는 Forest Pack 물체인가. forestBySettings가 바꾸지 않는 세 경우와 같은 판정이다
static bool forestCan(INode* q, Object* o, TimeValue t) {
  ForestPB p(o, t); bool src = false; for (int i = 0; i < p.n(FB_GEOM, 5) && !src; i++) { INode* z = p.node(FB_GEOM, 5, i); std::vector<INode*> ps; if (z && z != q) scatParts(z, t, ps); src = !ps.empty(); }
  int mode = p.I(FB_DIST, 28); if (!src || mode >= 2) return false;
  for (int i = 0; i < p.n(FB_SURF, 12); i++) { INode* z = p.node(FB_SURF, 12, i); if (z && z != q) return true; }
  for (int i = 0; i < p.n(FB_AREA, 17); i++) { INode* z = p.node(FB_AREA, 17, i); if (z && z != q && !p.I(FB_AREA, 19, 0, i)) return true; }
  if (mode == 1) for (int i = 0; i < p.n(FB_DIST, 29); i++) if (p.node(FB_DIST, 29, i)) return true;
  return false; }
static int forestGoneCount(bool canOnly = false) { int n = 0; TimeValue t = GetCOREInterface()->GetTime(); walk(GetCOREInterface()->GetRootNode(), [&](INode* q) { Object* o = baseObj(q); n += forestGone(o, t) && (!canOnly || forestCan(q, o, t)) ? 1 : 0; }); return n; }
static void forestAsk() {
  Interface* ip = GetCOREInterface(); int n = forestGoneCount(); if (!n) return; HWND h = ip->GetMAXHWnd();
  wstr q = L"This scene has Forest Pack objects, but Forest Pack is not installed in this 3ds Max.\nForest Pack objects: " + std::to_wstring(n) + L"\n\nConvert them to BlackBox Scatter now?\nThey are scattered again from the Forest Pack settings, so each place is new.\nItems placed by hand, billboards and library items cannot be brought over.\nSave the scene under a new name to keep the original. You can undo this with Ctrl+Z.";
  if (MessageBoxW(h, q.c_str(), L"BLACK BOX RENDER", MB_YESNO | MB_ICONQUESTION) != IDYES) return; if (liveOn()) liveStop(true); HCURSOR cur = SetCursor(LoadCursor(nullptr, IDC_WAIT)); g_why.clear(); int k = convForests(false, true); SetCursor(cur);
  wstr s = L"Forest Pack objects: " + std::to_wstring(k) + L" converted"; if (!g_why.empty()) { s += L"\n\nPlease check:"; for (size_t i = 0; i < g_why.size() && i < 12; i++) s += L"\n" + g_why[i]; if (g_why.size() > 12) s += L"\n... and " + std::to_wstring(g_why.size() - 12) + L" more"; } MessageBoxW(h, s.c_str(), L"BLACK BOX RENDER", MB_OK | MB_ICONINFORMATION); }
static UINT_PTR g_fTm = 0;
void forestOnOpen() {
  Interface* ip = GetCOREInterface(); if (g_fTm) return; int n = forestGoneCount(); if (!n) return;
  if (!forestGoneCount(true)) { logMsg(L"Forest Pack is not installed and the scene has %d Forest Pack objects. None of them can be converted without Forest Pack", n); return; } /* 바꿀 수 있는 것이 없으면 열 때마다 묻지 않는다 */
  if (ip->GetQuietMode() || ip->IsNetworkRenderServer()) { logMsg(L"Forest Pack is not installed and the scene has %d Forest Pack objects. BlackBoxRender.convertForest false false converts them to BlackBox Scatter", n); return; } /* 묻지 못하는 실행에서는 장면을 바꾸지 않는다 */
  g_fTm = SetTimer(nullptr, 0, 300, [](HWND, UINT, UINT_PTR id, DWORD) { KillTimer(nullptr, id); g_fTm = 0; forestAsk(); }); }

// ---------------------------------------------------------------- 클리퍼
// V-Ray Clipper와 Corona Slicer 재질을 붙인 물체를 BlackBoxClip으로 바꾼다. V-Ray의 평면은 물체의 +Z 쪽을 모두 자르므로, 장면을 덮고도 남는 큰 상자로 바꾼다(상자는 물체의 자리에서 +Z로 선다)
static const Class_ID kVrClipper(1627361877, 1860371824); static std::set<INode*> g_clipNew; // 새로 만든 BlackBoxClip. 선택된 것만 바꿀 때 재질 변환이 이 물체의 단면 재질도 바꾼다
static bool clipNew(INode* q) { return g_clipNew.count(q) != 0; }
static bool isSlicer(Mtl* m) { return m && clsOf(m) == L"CoronaSlicerMtl"; }
static bool clipLike(INode* q) { Object* o = baseObj(q); return o && (o->ClassID() == kVrClipper || (geoObj(o) && isSlicer(q->GetMtl()))); }
static int convClips(bool sel) {
  Keep kp; Interface* ip = GetCOREInterface(); TimeValue t = ip->GetTime(); std::vector<INode*> v, all; Box3 wb; g_clipNew.clear();
  walk(ip->GetRootNode(), [&](INode* q) { Object* o = baseObj(q); if (!o) return; if (clipLike(q)) { if (!sel || q->Selected()) v.push_back(q); if (o->ClassID() == kVrClipper) return; } if (!geoObj(o)) return; all.push_back(q); Object* e = q->EvalWorldState(t).obj; if (e) { Box3 b; Matrix3 m = q->GetObjTMAfterWSM(t); e->GetDeformBBox(t, b, &m); if (!b.IsEmpty()) wb += b; } });
  if (v.empty()) return 0; int n = 0; theHold.Begin();
  for (INode* q : v) {
    Object* was = baseObj(q); wstr nm = q->GetName(); Object* o = (Object*)ip->CreateInstance(GEOMOBJECT_CLASS_ID, SKYCLIP_CID); if (!o) continue; IParamBlock2* b = o->GetParamBlock(0);
    if (was->ClassID() != kVrClipper) { // Corona Slicer: 재질을 붙인 물체가 자르는 모양이다. 그 물체를 모양으로 쓰는 BlackBoxClip을 같은 자리에 새로 만든다
      Mtl* sl = q->GetMtl(); Mtl* cap = nullptr; for (int i = 0; sl && i < sl->NumSubMtls() && !cap; i++) cap = sl->GetSubMtl(i); INode* c = ip->CreateObjectNode(o); if (!c) continue; c->SetName((nm + L"_Clip").c_str()); c->SetNodeTM(t, q->GetNodeTM(t)); b->Append(SC_shapeNodes, 1, &q); if (cap) c->SetMtl(cap); q->SetMtl(nullptr); g_clipNew.insert(c); why(L"Corona Slicer became a BlackBoxClip shape, please check the cut: " + nm); n++; continue; }
    Props p(was, t); auto node = [&](const Props::E* e, int i) -> INode* { ReferenceTarget* r = p.ref(e, i); return r && r->SuperClassID() == BASENODE_CLASS_ID ? (INode*)r : nullptr; }; b->SetValue(SC_enabled, 0, p.I(L"enabled", 1) != 0 ? 1 : 0);
    bool mm = p.I(L"enable_mesh_mode") != 0; INode* ms = mm ? node(p.find(L"mesh_source"), 0) : nullptr;
    if (mm && !ms) { /* 화면에서 메시를 골라 클리퍼로 바꾼 것은 메시를 클리퍼 안에 품고 있다(mesh_source는 비어 있다). 그 메시를 같은 자리의 새 물체로 꺼내 모양으로 쓴다 */
      Object* in = nullptr; for (int i = 0; i < was->NumRefs() && !in; i++) { RefTargetHandle r = was->GetReference(i); if (r && r->SuperClassID() == GEOMOBJECT_CLASS_ID && geoObj((Object*)r)) in = (Object*)r; }
      if (in) { ms = ip->CreateObjectNode(in); if (ms) { ms->SetName((nm + L"_Shape").c_str()); ms->SetNodeTM(t, q->GetNodeTM(t)); ms->SetObjOffsetPos(q->GetObjOffsetPos()); ms->SetObjOffsetRot(q->GetObjOffsetRot()); ms->SetObjOffsetScale(q->GetObjOffsetScale()); if (q->GetParentNode() && !q->GetParentNode()->IsRootNode()) q->GetParentNode()->AttachChild(ms, 1); } }
      if (!ms) { b->SetValue(SC_enabled, 0, 0); why(L"Clipper has no mesh to cut with, so it was turned off: " + nm); } } /* 메시가 없는 메시 클리퍼는 V-Ray에서도 아무것도 자르지 않는다 */
    if (ms) { b->Append(SC_shapeNodes, 1, &ms); b->SetValue(SC_invert, 0, p.I(L"invert_inside", 1) == 0 ? 1 : 0); } /* V-Ray의 값은 1일 때 모양 안쪽을 자른다 */
    else { Matrix3 m = q->GetObjTMAfterWSM(t); float sc = std::max(1e-6f, (Length(m.GetRow(0)) + Length(m.GetRow(1)) + Length(m.GetRow(2))) / 3); float d = wb.IsEmpty() ? 1000.f : Length(wb.Width()) + Length(wb.Center() - m.GetTrans()); float S = std::max(100.f, d * 2.2f / sc); b->SetValue(SC_length, 0, S); b->SetValue(SC_width, 0, S); b->SetValue(SC_height, 0, S); }
    std::vector<INode*> in, ex; int et = p.I(L"exclude_type"); if (!et) { /* 목록은 값 묶음에 없어 MAXScript로 읽는다. 물체 번호 앞에 i(이 물체만)나 e(이 물체는 빼고)를 붙여 받는다 */ wstr r = runMxs(fmt(L"(local o = maxOps.getNodeByHandle %u; local s = \"\"; local a = o.includeList; if a != undefined do for n in a do s += \"i\" + (n.inode.handle as string) + \" \"; a = o.excludeList; if a != undefined do for n in a do s += \"e\" + (n.inode.handle as string) + \" \"; s)", (unsigned)q->GetHandle()));
      for (size_t i = 0; i + 1 < r.size(); i++) if ((r[i] == L'i' || r[i] == L'e') && iswdigit(r[i + 1])) { INode* z = ip->GetINodeByHandle((ULONG)wcstoul(r.c_str() + i + 1, nullptr, 10)); if (z) (r[i] == L'i' ? in : ex).push_back(z); } }
    if (!in.empty()) { for (INode* z : in) b->Append(SC_nodes, 1, &z); } else if (!ex.empty()) { for (INode* z : all) if (z != ms && std::find(ex.begin(), ex.end(), z) == ex.end()) b->Append(SC_nodes, 1, &z); why(L"Clipper exclude list became a list of the objects to cut; objects added later are not cut: " + nm); }
    if (et != 0) why(L"Clipper exclusion by layer or object ID is not converted: " + nm); if (p.I(L"onlyCameraRays")) why(L"Clipper cut camera rays only; here it cuts for reflections and shadows too: " + nm); if (!p.I(L"affectLight", 1)) why(L"Clipper did not affect light; here the cut parts cast no shadow: " + nm);
    if (p.I(L"useObjMtl") && q->GetMtl()) q->SetMtl(nullptr); /* 단면 재질이 없으면 잘린 물체의 재질을 쓴다 */ q->SetObjectRef(o); n++; }
  theHold.Accept(L"Convert to BlackBoxClip"); ip->RedrawViews(t); return n; }
int convertClips(bool sel) { g_why.clear(); return convClips(sel); }

// ---------------------------------------------------------------- 장면 전체
struct Found { int mtl = 0, light = 0, cam = 0, proxy = 0, forest = 0, decal = 0, fur = 0, chaos = 0, clip = 0; };
static Found look(bool sel) {
  Found f; TimeValue t = GetCOREInterface()->GetTime(); std::set<Mtl*> seen; std::function<void(Mtl*, int)> mt = [&](Mtl* m, int d) { if (!m || d > 12 || !seen.insert(m).second) return; if (m->ClassID() != SKYMTL_CID && !m->IsMultiMtl()) f.mtl++; for (int i = 0; i < m->NumSubMtls(); i++) mt(m->GetSubMtl(i), d + 1); };
  walk(GetCOREInterface()->GetRootNode(), [&](INode* n) {
    if (sel && !n->Selected()) return; mt(n->GetMtl(), 0); Object* o = baseObj(n); if (!o) return; if (clipLike(n)) f.clip++; SClass_ID sc = o->SuperClassID(); Class_ID c = o->ClassID();
    if (sc == LIGHT_CLASS_ID) f.light += c != SKYLIGHT_CID && c != SKYSUN_CID; else if (sc == CAMERA_CLASS_ID) f.cam += c != SKYCAM_CID;
    else if (c == kForest || forestGone(o, t)) f.forest++; else if (isChaos(o)) f.chaos++; else if (c == kVrFur) f.fur++; else if (sc == GEOMOBJECT_CLASS_ID) { if (c == Class_ID(1828010099, 536368280)) f.proxy++; else if (decalKind(o, t) != DK_NONE) f.decal++; else if (c.PartA() == 0xffffffff || clsOf(o) == L"CoronaProxy") { if (coronaObj(Props(o, t), sc) == CO_PROXY) f.proxy++; } } }); if (!sel) { CorEnv e; coronaEnv(t, e); Texmap* m = e.own ? e.map : GetCOREInterface()->GetUseEnvironmentMap() ? GetCOREInterface()->GetEnvironmentMap() : nullptr; f.light += m && (e.scene || isCorona(Props(m, t, false))); } /* Corona 환경은 돔이 된다 */ return f; }
static wstr pickFolder() { BROWSEINFOW b{}; wstr d; b.hwndOwner = GetCOREInterface()->GetMAXHWnd(); b.lpszTitle = TW(L"The scene is not saved yet. Choose a folder for the proxy files"); b.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE; if (PIDLIST_ABSOLUTE q = SHBrowseForFolderW(&b)) { wchar_t f[MAX_PATH]; if (SHGetPathFromIDListW(q, f)) d = f; CoTaskMemFree(q); } return d; }
wstr convertScene(bool sel, bool ask) { // 무엇이 몇 개 있는지 먼저 보여 주고, 끝나면 바꾼 수와 살펴볼 것을 알려 준다
  Interface* ip = GetCOREInterface(); HWND h = ip->GetMAXHWnd(); auto num = [](const wchar_t* a, int n, const wchar_t* b = L"") { return wstr(a) + std::to_wstring(n) + b; }; if (liveOn()) liveStop(true);
  if (sel && !ip->GetSelNodeCount()) { if (ask) MessageBoxW(h, L"Select one or more objects first.", L"BLACK BOX RENDER", MB_OK | MB_ICONINFORMATION); return L"Select one or more objects first."; } Found f = look(sel);
  if (ask) { wstr q = wstr(sel ? L"Converts the selected objects to BLACK BOX RENDER." : L"Converts this whole scene to BLACK BOX RENDER.") + L"\n\n" + num(L"Materials: ", f.mtl) + num(L"\nLights: ", f.light) + num(L"\nCameras: ", f.cam) + num(L"\nProxies: ", f.proxy) + (f.decal ? num(L"\nDecals: ", f.decal) : L"") + (f.clip ? num(L"\nClippers: ", f.clip) : L"") + (f.fur ? num(L"\nV-Ray Fur: ", f.fur) : L"") + (f.forest ? num(L"\nForest Pack objects: ", f.forest) : L"") + (f.chaos ? num(L"\nChaos Scatter objects: ", f.chaos) : L"") + L"\n\n" + (sel ? L"You can undo this with Ctrl+Z." : L"The current renderer also changes to BLACK BOX RENDER.\nSave the scene under a new name to keep the original. You can undo this with Ctrl+Z."); if (MessageBoxW(h, q.c_str(), L"BLACK BOX RENDER", MB_OKCANCEL | MB_ICONQUESTION) != IDOK) return L"Canceled"; }
  wstr dir = proxyFolder(); if (f.proxy && dir.empty() && ask) dir = pickFolder(); HCURSOR cur = SetCursor(LoadCursor(nullptr, IDC_WAIT)); g_why.clear(); wstr px;
  prog::begin(f.light + f.decal + f.clip + f.mtl + f.cam + f.forest + f.chaos + f.fur + f.proxy + 1); int dc = 0, cl = 0, e = 0, ch = 0, fu = 0;
  theHold.SuperBegin(); prog::stage(L"Converting lights", f.light); int b = convLights(sel); if (f.decal) { prog::stage(L"Converting decals", f.decal); dc = convDecals(sel); } /* 재질보다 먼저: 마스크 맵을 원래 것에서 읽는다 */ if (f.clip) { prog::stage(L"Converting clippers", f.clip); cl = convClips(sel); } /* 재질보다 먼저: 단면 재질을 새 물체에 붙여 두면 재질 변환이 바꾼다 */
  prog::stage(L"Converting materials", f.mtl); int a = convMtls(sel); prog::stage(L"Converting cameras", f.cam); int c = convCams(sel); if (f.forest) { prog::stage(L"Converting Forest Pack", f.forest); e = convForests(sel); } if (f.chaos) { prog::stage(L"Converting Chaos Scatter", f.chaos); ch = convChaos(sel); } if (f.fur) { prog::stage(L"Converting V-Ray Fur", f.fur); fu = convFurs(sel); }
  if (f.proxy) { prog::stage(L"Converting proxies", f.proxy); px = convertProxies(sel, dir); } prog::stage(L"Finishing", 1); theHold.SuperAccept(L"Convert Scene");
  if (!sel) { Renderer* r = ip->GetProductionRenderer(); if (!r || r->ClassID() != SKYREND_CID) runMxs(L"(local o = renderers.current; local cn = (classOf o) as string; local vr = matchPattern cn pattern:\"V_Ray*\"; local co = matchPattern cn pattern:\"Corona*\"; local s = 1.0; if vr do s = try (o.gi_saturation as float) catch 1.0; local n = BLACK_BOX_RENDER(); if vr or co do n.giSat = 100.0 * (1.0 - (amax 0.0 (amin 1.0 s))); renderers.current = n; \"\")"); /* V-Ray와 Corona는 색 번짐을 줄이지 않으므로(V-Ray는 GI saturation 값만큼) 바꾼 장면도 같은 색이 나오게 GI Desaturate를 거기에 맞춘다. 우리 기본값 70을 두면 벽에 번지는 나무·바닥 색이 V-Ray보다 옅었다 */ coronaUsed(); } if (!sel || a > 0) meditOurs(); ip->RedrawViews(ip->GetTime()); prog::end(); SetCursor(cur);
  wstr s = num(L"Materials: ", a, L" converted") + num(L"\nLights: ", b, L" converted") + num(L"\nCameras: ", c, L" converted"); if (f.decal) s += num(L"\nDecals: ", dc, L" converted"); if (f.clip) s += num(L"\nClippers: ", cl, L" converted"); if (f.fur) s += num(L"\nV-Ray Fur: ", fu, L" converted"); if (f.forest) s += num(L"\nForest Pack objects: ", e, L" converted"); if (f.chaos) s += num(L"\nChaos Scatter objects: ", ch, L" converted"); if (!px.empty()) s += L"\n" + px; if (!g_why.empty()) { s += L"\n\nPlease check:"; for (size_t i = 0; i < g_why.size() && i < 12; i++) s += L"\n" + g_why[i]; if (g_why.size() > 12) s += num(L"\n... and ", (int)g_why.size() - 12, L" more"); }
  if (!sel) { wstr l = vrayLeft(); s += l.empty() ? L"\n\nThe scene no longer needs V-Ray or Corona." : L"\n\nStill needs V-Ray or Corona: " + l; } if (ask) MessageBoxW(h, s.c_str(), L"BLACK BOX RENDER", MB_OK | MB_ICONINFORMATION); return s; }

// ---------------------------------------------------------------- 뷰포트의 오른쪽 클릭 메뉴
struct Item { const wchar_t *macro, *text; }; static const Item kItems[] = {{L"BlackBox_ConvertScene", L"Convert V-Ray / Corona Scene..."}, {L"BlackBox_ConvertSelected", L"Convert Selected Objects..."}, {nullptr, nullptr}, {L"BlackBox_SaveScene", L"Save BLACK BOX Scene..."}, {L"BlackBox_OpenScene", L"Open BLACK BOX Scene..."}, {nullptr, nullptr}, {L"BlackBox_Window", L"Render Window"}};
#if MAX_PRODUCT_YEAR_NUMBER >= 2025
static void onQuad(void*, NotifyInfo* i) {
  using namespace MaxSDK::CUI; ICuiQuadMenuManager* m = GetNotifyParam<NOTIFY_CUI_REGISTER_QUAD_MENUS>(i); ICuiQuadMenuContext* c = m ? m->GetContextById(kViewportQuadContextId) : nullptr; ICuiQuadMenu* q = c ? c->GetRightClickMenuByModifiers(kNoModifier) : nullptr; if (!q) return; ICuiMenu* p = nullptr; for (auto k : {QuadPosition::kTopRight, QuadPosition::kBottomRight, QuadPosition::kTopLeft, QuadPosition::kBottomLeft}) if (!p) p = q->GetMenuByPos(k); if (!p) return;
  static const MaxSDK::MaxGuid sub{"5d0c6a51-7a3e-4b0e-9d1c-51ab10100001"}; static const MaxSDK::MaxGuid id[] = {MaxSDK::MaxGuid{"5d0c6a51-7a3e-4b0e-9d1c-51ab10100002"}, MaxSDK::MaxGuid{"5d0c6a51-7a3e-4b0e-9d1c-51ab10100003"}, MaxSDK::MaxGuid{"5d0c6a51-7a3e-4b0e-9d1c-51ab10100004"}, MaxSDK::MaxGuid{"5d0c6a51-7a3e-4b0e-9d1c-51ab10100006"}, MaxSDK::MaxGuid{"5d0c6a51-7a3e-4b0e-9d1c-51ab10100007"}, MaxSDK::MaxGuid{"5d0c6a51-7a3e-4b0e-9d1c-51ab10100008"}, MaxSDK::MaxGuid{"5d0c6a51-7a3e-4b0e-9d1c-51ab10100005"}};   /* 항목마다 번호가 정해져 있다. 새 항목은 새 번호를 쓴다 */
  ICuiMenu* s = p->CreateSubMenu(sub, _M("BLACK BOX RENDER")); if (!s) return; for (int k = 0; k < 7; k++) { if (!kItems[k].macro) s->CreateSeparator(id[k]); else s->CreateAction(id[k], 647394, MSTR((wstr(kItems[k].macro) + L"`BLACK BOX RENDER").c_str()), MSTR(TW(kItems[k].text))); } }
void menuInit(bool on) { if (on) RegisterNotification(onQuad, nullptr, NOTIFY_CUI_REGISTER_QUAD_MENUS); else UnRegisterNotification(onQuad, nullptr, NOTIFY_CUI_REGISTER_QUAD_MENUS); }
void menuStart() {}
#else
void menuInit(bool) {}
void menuStart() { // 2024까지는 켤 때마다 예전 것을 지우고 다시 만든다(설치를 바꾸거나 언어를 바꿔도 하나만 남는다)
  wstr s = L"(local o = menuMan.findMenu \"BLACK BOX RENDER\"; while o != undefined do (menuMan.unRegisterMenu o; o = menuMan.findMenu \"BLACK BOX RENDER\"); local s = menuMan.createMenu \"BLACK BOX RENDER\"; local i\n";
  for (auto& k : kItems) s += !k.macro ? wstr(L"s.addItem (menuMan.createSeparatorItem()) -1\n") : L"i = menuMan.createActionItem \"" + wstr(k.macro) + L"\" \"BLACK BOX RENDER\"; if i != undefined do (i.setTitle \"" + TW(k.text) + L"\"; i.setUseCustomTitle true; s.addItem i -1)\n";
  runMxs(s + L"local q = menuMan.getViewportRightClickMenu #nonePressed; if q != undefined do (local m = q.getMenu 1; if m == undefined do m = q.getMenu 2; if m != undefined do m.addItem (menuMan.createSubMenuItem \"BLACK BOX RENDER\" s) -1); menuMan.updateMenuBar(); \"\")"); }
#endif
