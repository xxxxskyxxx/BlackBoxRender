// SkyGI 렌더 창: 렌더 서버(파이프) + 톤매핑·LightMix·채널·마스크·저장 화면
#include "engine.h"
#include "ipc.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"
#include <d3d11.h>
#include <dwmapi.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#include <condition_variable>
#include <fstream>
#include <set>
#include <deque>
#include <shobjidl.h>
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

// ---------------------------------------------------------------- 공용 상태
struct Tex { ID3D11Texture2D* t = nullptr; ID3D11ShaderResourceView* v = nullptr; int w = 0, h = 0; void rel() { if (v) v->Release(); if (t) t->Release(); v = nullptr; t = nullptr; w = h = 0; } };
static ID3D11Device* g_dev; static ID3D11DeviceContext* g_ctx; static IDXGISwapChain* g_sc; static ID3D11RenderTargetView* g_rtv; static HWND g_wnd; static UINT g_rw, g_rh;
static std::wstring g_pipe; static HANDLE g_parent = nullptr; static HWND g_owner = nullptr, g_ctl = nullptr; static uint64_t g_markSent = ~0ull; /* 3ds Max 뷰에 표시해 달라고 보낸 조명 레이어 */ static std::atomic<int> g_mw{0}, g_mh{0}; /* 3ds Max의 렌더 크기 */ static std::atomic<bool> g_quit{false};
static Engine g_eng, g_prevEng;

struct Shared { // 잠금 안에서만 만진다
  std::mutex m; std::shared_ptr<RenderResult> res; std::shared_ptr<HScene> scene; std::shared_ptr<Image3> live; float liveExp = 1; bool rendering = false, liveOn = false; RenderStatus st{}; std::string stage = "Idle", err; std::deque<std::string> log;
  LightMix mix; std::vector<GroupInfo> groups; /* 지금 장면의 조명 목록 */ SgPost post; bool postDirty = true; int view = 0; std::string maskKey; std::vector<uint8_t> disp; int dw = 0, dh = 0; uint64_t dispId = 0; float hist[3][256]{}; std::string notice; double noticeT = 0; std::string host; float hostP = 0; double hostT = 0; /* 3ds Max가 하고 있는 일(장면 읽기)과 진행, 받은 때 */
  std::set<uint32_t> pick; bool pickMtl = false, pickOn = false; std::shared_ptr<std::vector<HMask>> mk; int mkUser = 0; uint64_t mkUid = 0; // 마스크: 앞의 mkUser개는 창의 레이어, 나머지는 장면의 SkyMask
} S;
static std::atomic<int> g_mixVer{0}; static std::vector<v3> mixGains(const std::vector<GroupInfo>& g) { std::lock_guard<std::mutex> l(S.m); return S.mix.gains(g); }
static std::condition_variable g_cv; static std::atomic<bool> g_cancel{false}, g_finish{false}; static std::atomic<int> g_jobs{0};
static float g_region[4] = {0, 0, 0, 0}; static bool g_regionOn = false;
struct Cfg { bool png = true, psd = true, exr = false, b16 = false, mm = true, om = false; int maxMasks = 48; bool autoShow = true, onTop = false; float ui = 1; char lastDir[520] = ""; int liveSide = 1280; } C;

#include "lang_ui.h"
static void langTell(bool ko) { if (g_ctl) PostMessageW(g_ctl, SGI_WM_CTL, CC_LANG, ko ? 1 : 0); }
static void wake() { if (g_wnd) PostMessageW(g_wnd, WM_APP + 1, 0, 0); }
static void notice(const std::string& s) { { std::lock_guard<std::mutex> l(S.m); S.notice = s; S.noticeT = GetTickCount64() / 1000.; } sgLog("%s", s.c_str()); wake(); }
static void dirty() { { std::lock_guard<std::mutex> l(S.m); S.postDirty = true; } g_cv.notify_all(); }
static std::wstring dataDir() { static std::wstring d; if (d.empty()) { d = lang::dir(); CreateDirectoryW((d + L"\\presets").c_str(), nullptr); } return d; }
// 감마나 색온도가 0이면 쓸 수 없는 값이다(보정을 비워 보낸 다른 프로그램의 장면이나 그때 저장된 설정). 그대로 쓰면 화면이 검게 나오므로 기본값으로 바꾸고 조명과 디노이즈만 남긴다
static void postFix(SgPost& p) { postClean(p); if (p.gamma > 0 && p.whiteK > 0) return; SgPost q; sgDefault(q); memcpy(q.lightMul, p.lightMul, sizeof q.lightMul); memcpy(q.lightTint, p.lightTint, sizeof q.lightTint); if (p.dnMode >= 0 && p.dnMode <= 2) { q.dnMode = p.dnMode; q.dnAmount = p.dnAmount; q.dnChannels = p.dnChannels; q.dnPreview = p.dnPreview; } p = q; }
// 보정 값(SgPost)은 곡선 점이 생기기 전의 작은 파일도 읽는다. 없는 뒷부분은 v의 값 그대로
template <class T> static bool loadBin(const std::wstring& f, T& v) { std::ifstream i(f.c_str(), std::ios::binary); uint32_t n = 0; T t = v; if (!i.read((char*)&n, 4)) return false; bool old = std::is_same<T, SgPost>::value && n == SG_POST_V1; if ((n != sizeof(T) && !old) || !i.read((char*)&t, n)) return false; if constexpr (std::is_same<T, SgPost>::value) postFix(t); v = t; return true; }
template <class T> static bool saveBin(const std::wstring& f, const T& v) { std::ofstream o(f.c_str(), std::ios::binary); uint32_t n = sizeof(T); o.write((const char*)&n, 4); o.write((const char*)&v, sizeof v); return o.good(); }
static void saveCfg() { SgPost p; { std::lock_guard<std::mutex> l(S.m); p = S.post; } saveBin(dataDir() + L"\\post2.bin", p); saveBin(dataDir() + L"\\config.bin", C); }

// ---------------------------------------------------------------- 보기 목록
struct ViewItem { std::string name; int kind, idx; }; // 0 최종 1 원본 2 요소 3 조명 4 물체ID 5 재질ID 6 마스크 7 알파
static std::vector<ViewItem> views(const RenderResult* r, const std::vector<HMask>* mk) {
  std::vector<ViewItem> v{{"Final Image", 0, 0}}; if (!r) return v; if (!r->noisy.empty()) v.push_back({"Before Denoise", 1, 0});
  for (size_t i = 0; i < r->elems.size(); i++) v.push_back({r->elems[i].label, 2, (int)i}); if (r->lights.size() > 1) for (size_t i = 0; i < r->lights.size(); i++) v.push_back({"Light: " + r->groups[i].name, 3, (int)i});
  if (!r->obj.empty()) v.push_back({"Object ID", 4, 0}); if (!r->mtl.empty()) v.push_back({"Material ID", 5, 0}); v.push_back({"Alpha", 7, 0}); if (mk) for (size_t i = 0; i < mk->size(); i++) v.push_back({"Mask: " + (*mk)[i].name, 6, (int)i}); return v;
}
static void maskImg(const RenderResult& r, const HMask& m, Image3& o) { std::vector<float> a; maskImage(r, m, a); o.init(r.w, r.h); for (size_t i = 0; i < a.size(); i++) o.d[i * 3] = o.d[i * 3 + 1] = o.d[i * 3 + 2] = a[i]; }

// 보정 화면에서 고른 디노이즈 방식에 맞는 결과를 준다. 렌더할 때와 방식이 다르면 한 번만 다시 계산해 두고 쓴다
static std::shared_ptr<RenderResult> pickRes(const std::shared_ptr<RenderResult>& r, const SgPost& p) {
  if (!r || !p.dnMode || r->noisy.empty() || (p.dnMode == r->dnMode && (r->dnCh || !p.dnChannels))) return r;
  static std::mutex m; static std::shared_ptr<RenderResult> src, alt; std::lock_guard<std::mutex> l(m); if (src == r && alt && alt->dnMode == p.dnMode && (alt->dnCh || !p.dnChannels)) return alt;
  notice("Applying denoise"); auto t = GetTickCount64(); alt = refilter(*r, p.dnMode, p.dnChannels != 0); src = r; char b[96]; snprintf(b, sizeof b, "Denoise applied (%.1f s)", (GetTickCount64() - t) / 1000.); notice(b); return alt;
}
static void postThread() { // 보정값이나 보기가 바뀌면 화면용 이미지를 다시 만든다
  Lut3 lut;
  for (;;) {
    std::shared_ptr<RenderResult> r; std::shared_ptr<Image3> live; SgPost p; int view; float le; std::set<uint32_t> pick; bool pm, pon; std::shared_ptr<std::vector<HMask>> mk;
    { std::unique_lock<std::mutex> l(S.m); g_cv.wait(l, [] { return S.postDirty || g_quit; }); if (g_quit) return; S.postDirty = false; r = S.res; live = S.live; p = S.post; view = S.view; le = S.liveExp; mk = S.mk; pick = S.pick; pm = S.pickMtl; pon = S.pickOn; }
    Image3 o; bool fin = false; if (p.lut[0]) { if (!lut.load(p.lut)) lut.n = 0; } else lut.n = 0;
    if (live) { postProcess(*live, p, le, lut.n ? &lut : nullptr, false, o); fin = true; }
    else if (r) {
      r = pickRes(r, p); auto v = views(r.get(), mk.get()); if (view < 0 || view >= (int)v.size()) view = 0; auto& it = v[view];
      if (it.kind == 0) { Image3 l; relight(*r, p, mixGains(r->groups), l); postProcess(l, p, r->exposureMul, lut.n ? &lut : nullptr, false, o); fin = true; }
      else if (it.kind == 1) postProcess(r->noisy, p, r->exposureMul, lut.n ? &lut : nullptr, false, o);
      else if (it.kind == 2) elemView(*r, r->elems[it.idx], p, o);
      else if (it.kind == 3) { Image3 q; lightImage(*r, it.idx, p, q); postProcess(q, p, r->exposureMul, nullptr, true, o); }
      else if (it.kind == 4) idColorImage(r->obj, r->w, r->h, o); else if (it.kind == 5) idColorImage(r->mtl, r->w, r->h, o); else if (it.kind == 6) maskImg(*r, (*mk)[it.idx], o);
      else { o.init(r->w, r->h); for (size_t i = 0; i < r->alpha.size(); i++) o.d[i * 3] = o.d[i * 3 + 1] = o.d[i * 3 + 2] = r->alpha[i]; }
      if (pon && !pick.empty()) { HMask m; m.kind = pm; for (auto i : pick) m.ids.push_back((int)i - 1); Image3 k; maskImg(*r, m, k); for (size_t i = 0; i < o.d.size(); i += 3) { float a = k.d[i] * .55f; o.d[i] = mix(o.d[i], .1f, a); o.d[i + 1] = mix(o.d[i + 1], .75f, a); o.d[i + 2] = mix(o.d[i + 2], 1.f, a); } }
    } else continue;
    std::vector<uint8_t> b((size_t)o.w * o.h * 4); parallelFor(o.h, 32, [&](int y) { for (int x = 0; x < o.w; x++) { size_t i = (size_t)y * o.w + x; for (int c = 0; c < 3; c++) b[i * 4 + c] = (uint8_t)(sat(o.d[i * 3 + c]) * 255 + .5f); b[i * 4 + 3] = 255; } });
    float h[3][256]{}; (void)fin; float mx = 1; for (size_t i = 0; i < b.size(); i += 4 * 7) for (int c = 0; c < 3; c++) h[c][b[i + c]]++; for (int c = 0; c < 3; c++) for (int i = 2; i < 254; i++) mx = std::max(mx, h[c][i]); for (auto& a : h) for (auto& x : a) x = std::min(1.f, sqrtf(x / mx));
    { std::lock_guard<std::mutex> l(S.m); S.disp.swap(b); S.dw = o.w; S.dh = o.h; S.dispId++; memcpy(S.hist, h, sizeof h); } wake();
  }
}

// ---------------------------------------------------------------- 렌더 실행
// 앞선 결과를 새 렌더와 같은 조명 믹스로 맞춘다. 그래야 영역 안팎의 밝기가 이어진다
static std::shared_ptr<RenderResult> sameMix(const RenderResult& o, const RenderResult& n) {
  auto c = std::make_shared<RenderResult>(o); std::vector<v3> g = o.gain0; for (size_t i = 0; i < g.size() && i < o.groups.size(); i++) for (size_t j = 0; j < n.gain0.size() && j < n.groups.size(); j++) if (n.groups[j].key == o.groups[i].key) g[i] = n.gain0[j];
  SgPost q; sgDefault(q); q.dnMode = 1; relight(o, q, g, c->beauty); if (!o.noisy.empty()) { q.dnMode = 0; relight(o, q, g, c->noisy); } c->gain0 = g; c->uid = RenderResult::nextId(); return c; }
static void liveEnd(bool keep = false); static std::mutex g_one; // 렌더는 한 번에 하나
#include "mask_ui_core.h"
static bool doSave(std::shared_ptr<RenderResult> r, const SgPost& p, SaveOptions o, std::string& msg, bool calc = false) {
  std::string me; { bool cur, pd = false; { std::lock_guard<std::mutex> l(S.m); cur = S.res == r; } if (calc && o.elements && cur && maskPending()) { if (!maskRun(r, me) && me.empty()) me = "Canceled"; } (void)pd; std::lock_guard<std::mutex> l(S.m); if (S.res == r) o.user = S.mk; if (!o.elements) o.user = std::make_shared<std::vector<HMask>>(); }
  r = pickRes(r, p); Lut3 lut; if (p.lut[0]) lut.load(p.lut); std::vector<std::wstring> f; std::string e; bool ok = saveAll(*r, p, mixGains(r->groups), lut.n ? &lut : nullptr, o, f, e); msg = ok ? "Saved: " + w2u(o.dir + (o.dir.empty() || o.dir.back() == L'\\' ? L"" : L"\\") + o.base) + " (" + std::to_string(f.size()) + " files)" : "Save failed: " + e; if (ok && !me.empty()) msg += ". Mask shadows and reflections were left out: " + me; return ok;
}
static void expHint(const std::vector<float>& d, float ex) { // 카메라 노출이 장면 밝기와 크게 다르면 얼마나 바꿀지 알려 준다
    std::vector<float> l; size_t st = std::max<size_t>(1, d.size() / 3 / 40000) * 3; for (size_t i = 0; i + 2 < d.size(); i += st) { float y = .2126f * d[i] + .7152f * d[i + 1] + .0722f * d[i + 2]; if (y > 1e-12f && std::isfinite(y)) l.push_back(y); }
    if (l.size() > 64) { std::sort(l.begin(), l.end()); size_t a = l.size() / 10, z = l.size() * 95 / 100; double t = 0; for (size_t i = a; i < z; i++) t += log(l[i]); float e = log2f((float)(.2 / exp(t / std::max<size_t>(1, z - a))) / ex); char b[256];
      if (fabsf(e) > 2.5f) { snprintf(b, sizeof b, e < 0 ? "Very bright for this camera exposure. Raise the camera EV by about %.0f (lower ISO, faster shutter or higher f-stop), or use Auto exposure" : "Very dark for this camera exposure. Lower the camera EV by about %.0f (higher ISO, slower shutter or lower f-stop), or use Auto exposure", fabsf(e)); notice(b); } } }
// ---- 실시간 렌더: 3ds Max가 보낸 장면과 카메라를 받아 두면 이 스레드가 가져가서 계속 그린다
static std::atomic<bool> g_liveStop{false}, g_liveRun{false}, g_liveKeep{false}; /* g_liveKeep: 사용자가 실시간 렌더를 멈췄다. 그때까지 계산한 것으로 최종 그림을 만든다 */ static struct { std::mutex m; std::shared_ptr<HScene> sc; SgCamera cam; bool hasCam = false; } g_feed;
static void liveMain() {
  { std::lock_guard<std::mutex> lk(g_one); std::shared_ptr<HScene> cur; int seen = -1; float rl[4] = {}; bool rOn = false, grab = false; std::shared_ptr<const Image3> last = shownNow(), base; std::vector<uint8_t> also; int aw = 0, ah = 0; /* last: 마지막으로 보인 그림, base: 영역이나 선택된 물체만 그릴 때 둘레에 남는 그림, also: base에서 선택된 물체가 있던 자리 */ float ex = 1; int hint = 0, shown = 0; /* 노출 안내는 실시간을 켤 때 한 번만 */ std::string err; RenderCallbacks cb; cb.cancel = &g_liveStop; cb.finishNow = &g_liveKeep; { std::lock_guard<std::mutex> l(S.m); S.liveOn = true; S.err.clear(); }
    cb.liveResult = [&](std::shared_ptr<RenderResult> r) { { std::lock_guard<std::mutex> l(S.m); S.live.reset(); S.res = r; S.scene = cur; S.pick.clear(); maskSyncL(); if (S.view >= (int)views(r.get(), S.mk.get()).size()) S.view = 0; } dirty(); };
    cb.status = [&](const RenderStatus& s) { { std::lock_guard<std::mutex> l(S.m); S.st = s; S.stage = s.stage; cb.denoisePreview = S.post.dnPreview != 0; } wake(); }; cb.exposure = [&](float e) { ex = e; }; int mv = g_mixVer; cb.gains = [&](const std::vector<GroupInfo>& g) { mv = g_mixVer; return mixGains(g); };
    cb.preview = [&](int w, int h, const std::vector<float4>& v) { auto i = std::make_shared<Image3>(); i->init(w, h);
      parallelFor(h, 32, [&](int y) { for (int x = 0; x < w; x++) { size_t p = (size_t)y * w + x; i->d[p * 3] = v[p].x; i->d[p * 3 + 1] = v[p].y; i->d[p * 3 + 2] = v[p].z; } });
      if (cur && limited(*cur)) { if (grab) { grab = false; if (cur->onlyOn && base) { bool m = also.size() == cur->cover.size() && aw == w && ah == h; if (!m) { std::vector<uint8_t> t((size_t)w * h, 0); if (!also.empty()) for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) t[(size_t)y * w + x] = also[(size_t)(y * (long long)ah / h) * aw + (size_t)(x * (long long)aw / w)]; also.swap(t); aw = w; ah = h; } for (size_t p = 0; p < also.size() && p < cur->cover.size(); p++) if (cur->cover[p] > 0) also[p] = 1; cur->also = also; cur->alsoW = aw; cur->alsoH = ah; } } base = fitTo(base, w, h); overBase(*i, *cur, base.get()); }
      last = i; if (hint == 1 && ++shown > 3) { hint = 2; if (!cur || !limited(*cur)) expHint(i->d, ex); } { std::lock_guard<std::mutex> l(S.m); S.live = i; S.liveExp = ex; } dirty(); };
    auto poll = [&](std::shared_ptr<HScene>& o, SgCamera& c) { int k = 0; { std::lock_guard<std::mutex> l(g_feed.m); if (g_feed.sc) { cur = o = g_feed.sc; g_feed.sc.reset(); if (g_feed.hasCam) cur->cam = g_feed.cam; g_feed.hasCam = false; k = 2; if (!hint && cur->cam.exposureMul > 0) hint = 1; } else if (g_feed.hasCam && cur) { c = g_feed.cam; g_feed.hasCam = false; k = 1; } }
      if (!cur) return 0; int ver; { std::lock_guard<std::mutex> l(g_only.m); ver = g_only.ver; } bool ch = g_regionOn != rOn || ver != seen || memcmp(rl, g_region, 16);
      if (k == 2 || ch) { bool was = limited(*cur) || k == 2; rOn = g_regionOn; seen = ver; memcpy(rl, g_region, 16); limitSet(*cur, g_mw, g_mh); bool now = limited(*cur);
        if (now && (ch || !base)) { base = last; grab = true; std::shared_ptr<RenderResult> o; { std::lock_guard<std::mutex> l(S.m); o = S.res; } alsoOf(*cur, o.get()); also = cur->also; aw = cur->alsoW; ah = cur->alsoH; } else if (now) { cur->also = also; cur->alsoW = aw; cur->alsoH = ah; } else { base.reset(); cur->also.clear(); } if (k != 2 && (was || now)) { o = cur; k = 2; } }
      { std::lock_guard<std::mutex> l(S.m); cur->set.denoise = S.post.dnMode; cur->set.denoiseAmount = S.post.dnMode == 2 ? S.post.dnAmount : 1; } return !k && mv != g_mixVer ? 3 : k; };
    bool ok = g_eng.live(poll, cb, [] { return C.liveSide > 0 ? C.liveSide : 1 << 20; }, err);
    { std::lock_guard<std::mutex> l(S.m); S.liveOn = false; S.stage = "Real-time stopped"; if (!ok) S.err = err; } if (!ok) notice("Real-time render failed: " + err); wake(); }
  g_liveRun = false; bool again; { std::lock_guard<std::mutex> l(g_feed.m); again = g_feed.sc && !g_liveStop; } if (again && !g_liveRun.exchange(true)) std::thread(liveMain).detach(); }
static void liveFeed(std::shared_ptr<HScene> sc) { { std::lock_guard<std::mutex> l(S.m); S.host.clear(); } { std::lock_guard<std::mutex> l(g_feed.m); g_feed.sc = sc; g_feed.hasCam = false; } if (!g_liveRun.exchange(true)) { g_liveStop = false; g_liveKeep = false; std::thread(liveMain).detach(); } }
static void liveEnd(bool keep) { { std::lock_guard<std::mutex> l(g_feed.m); g_feed.sc.reset(); g_feed.hasCam = false; } if (keep) g_liveKeep = true; g_liveStop = true; }

// 렌더 하나를 끝까지 돌린다. tell: 플러그인에 진행 상태를 보낸다(false 를 돌려주면 취소)
static std::shared_ptr<RenderResult> runRender(std::shared_ptr<HScene> sc, bool ir, std::string& err, std::function<bool(const RenderStatus&)> tell, bool seq = false) {
  { std::lock_guard<std::mutex> l(S.m); S.host.clear(); }
  if (!ir) liveEnd(); std::lock_guard<std::mutex> lk(g_one); g_cancel = false; g_finish = false;
  if (!ir && sc->live0[0] > 0) { sc->set.width = sc->live0[0]; sc->set.height = sc->live0[1]; sc->set.superSample = sc->live0[2]; sc->set.elements = sc->live0[3]; sc->live0[0] = 0; sc->k_dirty(); }   /* 실시간 렌더가 끝난 뒤에(g_one) 고친다. 실시간으로 보던 장면을 "다시 렌더"하면 실시간용으로 낮춘 크기·채널이 아니라 원래 설정으로 한다 */
  bool rg = false; std::shared_ptr<RenderResult> old; std::shared_ptr<const Image3> live, base; MaskObjs objs; { bool none = limitSet(*sc, sc->set.width, sc->set.height); rg = limited(*sc); if (none && !ir) { err = "Select the objects to render in 3ds Max first"; std::lock_guard<std::mutex> l(S.m); S.err = err; return nullptr; } if (sc->onlyOn) { std::lock_guard<std::mutex> l(g_only.m); objs = g_only.v; } }
  if (rg && !(seq && sc->onlyOn)) { bool lv = false; base = shownNow(&lv); if (lv) live = base; } /* 애니메이션에서 선택된 물체만 렌더하면 앞 프레임을 깔지 않는다(지나간 자리가 겹친다) */
  SgPost dp; { std::lock_guard<std::mutex> l(S.m); old = S.res; dp = S.post; S.rendering = true; S.err.clear(); } float ex = sc->cam.exposureMul; // 첫 그림이 나올 때까지 실시간 화면을 그대로 둔다
  sc->set.denoise = dp.dnMode; sc->set.denoiseAmount = dp.dnMode == 2 ? dp.dnAmount : 1; sc->set.denoiseChannels = dp.dnChannels;
  sc->k_dirty(); if (!rg || (seq && sc->onlyOn)) old.reset(); if (old) old = pickRes(old, dp); alsoOf(*sc, old.get()); base = fitTo(base, sc->set.width, sc->set.height); live = live ? base : nullptr;
  auto r = std::make_shared<RenderResult>(); RenderCallbacks cb; cb.denoisePreview = dp.dnPreview != 0; cb.cancel = &g_cancel; cb.finishNow = &g_finish; cb.abort = &g_quit; cb.previewInterval = ir ? .12 : .35;
  bool halted = false; /* 사용자가 멈춘 뒤: 마무리(디노이즈, 채널, 마스크)는 끝까지 한다 */ cb.status = [&](const RenderStatus& s) { { std::lock_guard<std::mutex> l(S.m); S.st = s; S.stage = s.stage; } wake(); if (tell && !tell(s) && !halted) g_cancel = true; };
  cb.exposure = [&](float e) { ex = e; }; cb.preview = [&](int w, int h, const std::vector<float4>& v) { auto i = std::make_shared<Image3>(); i->init(w, h); parallelFor(h, 32, [&](int y) { for (int x = 0; x < w; x++) { size_t p = (size_t)y * w + x; i->d[p * 3] = v[p].x; i->d[p * 3 + 1] = v[p].y; i->d[p * 3 + 2] = v[p].z; } }); if (rg) overBase(*i, *sc, base.get()); { std::lock_guard<std::mutex> l(S.m); S.live = i; S.liveExp = ex; } dirty(); };
  cb.gains = mixGains; bool fixedExp = sc->cam.exposureMul > 0; sc->set.interactive = ir; bool ok = g_eng.render(*sc, cb, *r, err); if (ok && r->w > 0 && rg) { auto o = old ? sameMix(*old, *r) : nullptr; mergeLimited(*r, o.get(), live.get(), *sc); }
  if (ok && r->w > 0) { { std::lock_guard<std::mutex> l(S.m); S.live.reset(); S.res = r; S.scene = sc; S.groups = r->groups; S.pick.clear(); if (sc->onlyOn && !ir) onlyMaskL(objs, sc->glass); maskSyncL(); if (S.view >= (int)views(r.get(), S.mk.get()).size()) S.view = 0; } dirty();
    if (!ir && r->cancelled && !g_quit) { halted = true; g_cancel = false; }
    if (!ir && maskPending()) { std::string me; if (!maskCompute(r, cb, true, me)) notice("Masks: " + me); } }
  { std::lock_guard<std::mutex> l(S.m); S.rendering = false; if (ok) S.live.reset(); else { S.live.reset(); S.err = err; } S.stage = ok ? (r->cancelled ? "Stopped" : "Done") : "Error"; } dirty(); wake();
  if (ok && fixedExp && !ir && !rg && !r->cancelled && !r->beauty.d.empty()) { // 카메라 노출이 장면 밝기와 크게 다르면 얼마나 바꿀지 알려 준다(자동 노출과 같은 기준)
    expHint(r->beauty.d, r->exposureMul); }
  return ok ? r : nullptr;
}
static void showWnd() { if (g_wnd) PostMessageW(g_wnd, WM_APP + 2, 0, 0); }

// ---------------------------------------------------------------- 파이프 서버
struct Map { HANDLE h = nullptr; void* p = nullptr; ~Map() { if (p) UnmapViewOfFile(p); if (h) CloseHandle(h); } };
static std::atomic<uint32_t> g_mapNo{0}; static std::atomic<int> g_irGen{0};
static void serve(HANDLE ph) {
  IpcReq q; IpcMsg m; auto send = [&](uint32_t t) { m.type = t; return ipcWrite(ph, &m, sizeof m); }; memset(&m, 0, sizeof m);
  auto fail = [&](const std::string& s, uint32_t t = IM_ERROR) { strncpy_s(m.text, s.c_str(), _TRUNCATE); send(t); };
  auto curPost = [&] { std::lock_guard<std::mutex> l(S.m); m.post = S.post; };
  if (ipcRead(ph, &q, sizeof q) && q.magic == SGI_MAGIC) {
    if (q.version != SGS_VERSION && q.cmd != IC_QUIT) fail("The plugin and the render engine are different versions. Please reinstall BLACK BOX RENDER");
    else switch (q.cmd) {
      case IC_PING: case IC_GETPOST: case IC_STATUS: { curPost(); { std::lock_guard<std::mutex> l(S.m); m.progress = S.st.progress; m.w = S.rendering; strncpy_s(m.text, S.stage.c_str(), _TRUNCATE); } send(IM_DONE); break; }
      case IC_CANCEL: g_irGen++; g_cancel = true; send(IM_DONE); break;
      case IC_SHOW: showWnd(); send(IM_DONE); break;
      case IC_QUIT: send(IM_DONE); g_quit = true; g_cancel = true; g_cv.notify_all(); wake(); break;
      case IC_LANG: g_ko = q.size != 0; wake(); send(IM_DONE); break;
      case IC_NOTE: { char t[200] = ""; q.map[63] = 0; if (q.size <= 1000) WideCharToMultiByte(CP_UTF8, 0, q.map, -1, t, sizeof t, nullptr, nullptr); { std::lock_guard<std::mutex> l(S.m); S.host = t; S.hostP = q.size <= 1000 ? q.size / 1000.f : 0; S.hostT = GetTickCount64() / 1000.; } m.w = g_wnd && IsWindowVisible(g_wnd) && !IsIconic(g_wnd); wake(); send(IM_DONE); break; }
      case IC_SIZE: g_mw = (int)(q.size >> 32); g_mh = (int)(q.size & 0xffffffff); wake(); send(IM_DONE); break;
      case IC_GETMIX: { std::string t; { std::lock_guard<std::mutex> l(S.m); if (!S.mix.lights.empty() || !S.mix.layers.empty() || !S.mix.masks.empty()) t = S.mix.save(); } Map mp; mp.h = OpenFileMappingW(FILE_MAP_WRITE, FALSE, q.map); if (mp.h) mp.p = MapViewOfFile(mp.h, FILE_MAP_WRITE, 0, 0, 0); if (!mp.p || t.size() + 1 > q.size) { fail("Cannot open the light mix memory"); break; } memcpy(mp.p, t.c_str(), t.size() + 1); send(IM_DONE); break; }
      case IC_SETMIX: { std::string t; if (q.size) { Map mp; mp.h = OpenFileMappingW(FILE_MAP_READ, FALSE, q.map); if (mp.h) mp.p = MapViewOfFile(mp.h, FILE_MAP_READ, 0, 0, 0); if (!mp.p) { fail("Cannot open the light mix memory"); break; } t.assign((const char*)mp.p, strnlen((const char*)mp.p, (size_t)q.size)); } { std::lock_guard<std::mutex> l(S.m); if (S.mix.load(t) && !q.size) S.groups.clear(); maskSyncL(); } g_mixVer++; dirty(); wake(); send(IM_DONE); break; }
      case IC_MASKSEL: { Map mp; mp.h = OpenFileMappingW(FILE_MAP_READ, FALSE, q.map); if (mp.h) mp.p = MapViewOfFile(mp.h, FILE_MAP_READ, 0, 0, 0); if (!mp.p) { fail("Cannot open the selection memory"); break; } maskGot(std::string((const char*)mp.p, strnlen((const char*)mp.p, (size_t)q.size))); send(IM_DONE); break; }
      case IC_SETPOST: { SgPost p; Map mp; mp.h = OpenFileMappingW(FILE_MAP_READ, FALSE, q.map); if (mp.h) mp.p = MapViewOfFile(mp.h, FILE_MAP_READ, 0, 0, 0); if (!mp.p || q.size != sizeof p) { fail("Cannot open the image settings memory"); break; } memcpy(&p, mp.p, sizeof p); postFix(p); { std::lock_guard<std::mutex> l(S.m); S.post = p; } g_mixVer++; dirty(); wake(); send(IM_DONE); break; }
      case IC_SELECTION: { Map mp; mp.h = OpenFileMappingW(FILE_MAP_READ, FALSE, q.map); if (mp.h) mp.p = MapViewOfFile(mp.h, FILE_MAP_READ, 0, 0, 0); if (!mp.p) { fail("Cannot open the selection memory"); break; } onlyGot(std::string((const char*)mp.p, strnlen((const char*)mp.p, (size_t)q.size))); send(IM_DONE); break; }
      case IC_LIVESTOP: liveEnd(); send(IM_DONE); break;
      case IC_LIVECAM: { Map mp; mp.h = OpenFileMappingW(FILE_MAP_READ, FALSE, q.map); if (mp.h) mp.p = MapViewOfFile(mp.h, FILE_MAP_READ, 0, 0, sizeof(SgCamera)); if (!mp.p || q.size != sizeof(SgCamera)) { fail("Cannot open the camera memory"); break; } { std::lock_guard<std::mutex> l(g_feed.m); memcpy(&g_feed.cam, mp.p, sizeof(SgCamera)); g_feed.hasCam = true; } send(IM_DONE); break; }
      case IC_RENDER: case IC_PREVIEW: case IC_INTERACTIVE: case IC_LIVE: {
        auto sc = std::make_shared<HScene>(); bool pv = q.cmd == IC_PREVIEW, ir = q.cmd == IC_INTERACTIVE, lv = q.cmd == IC_LIVE; if (!pv && !lv) liveEnd(); int gen = 0; if (!pv && !lv) gen = ++g_irGen; if (ir) g_cancel = true; static std::mutex lm;
        { Map mp; mp.h = OpenFileMappingW(FILE_MAP_READ, FALSE, q.map); if (mp.h) mp.p = MapViewOfFile(mp.h, FILE_MAP_READ, 0, 0, 0); if (!mp.p) { fail("Cannot open the scene memory"); break; }
          std::lock_guard<std::mutex> l(lm); if (!sc->load((const uint8_t*)mp.p, (size_t)q.size, pv ? nullptr : &g_eng.cache)) { if (!pv) { g_eng.cache.meshes.clear(); g_eng.cache.images.clear(); } fail(sc->error, sc->error.find("Cache") != std::string::npos ? IM_NEEDDATA : IM_ERROR); break; } }
        if (!pv && (q.flags & IF_SCENEPOST) && sc->hasPost) { std::lock_guard<std::mutex> l(S.m); S.post = sc->post; postFix(S.post); if (sc->hasMix) S.mix.load(sc->mixText); auto& q2 = S.post; // 예전 장면의 그룹 번호별 밝기·색은 그 번호를 쓰던 조명으로 옮긴다
          for (int i = 0; i < 8; i++) { bool ch = q2.lightMul[i] != 1 || q2.lightTint[i][0] != 1 || q2.lightTint[i][1] != 1 || q2.lightTint[i][2] != 1; if (ch) for (auto& g : sc->groups) if (g.num == i && g.kind != SGK_OTHER) { auto& k = S.mix.get(g); if (!k.plain()) continue; k.on = q2.lightMul[i] > 0; if (k.on) k.mul = q2.lightMul[i]; for (int c = 0; c < 3; c++) k.tint[c] = q2.lightTint[i][c]; } q2.lightMul[i] = q2.lightTint[i][0] = q2.lightTint[i][1] = q2.lightTint[i][2] = 1; } g_mixVer++; }
        if (!pv) { std::lock_guard<std::mutex> l(S.m); S.mix.adopt(sc->groups); S.groups = sc->groups; }
        if (!pv) { // 3ds Max 쪽 디노이즈 설정을 바꿨을 때만 따른다. 그 밖에는 렌더 창에서 고른 값을 지킨다
          static int lm0 = -1, lc = -1; static float la = -1; std::lock_guard<std::mutex> l(S.m); auto& t = sc->set; if (t.denoise != lm0 || t.denoiseAmount != la || t.denoiseChannels != lc) { lm0 = t.denoise; la = t.denoiseAmount; lc = t.denoiseChannels; S.post.dnMode = lm0; S.post.dnAmount = la; S.post.dnChannels = lc; } }
        if (!pv && !lv) { g_mw = sc->set.width; g_mh = sc->set.height; }
        if (lv) { bool busy; { std::lock_guard<std::mutex> l(S.m); busy = S.rendering; } if (busy) { m.cancelled = 1; send(IM_DONE); break; } g_mw = sc->set.width; g_mh = sc->set.height; liveFeed(sc); if (!(q.flags & IF_NOWINDOW)) showWnd(); send(IM_DONE); break; }
        auto tell = [&](const RenderStatus& s) { m.progress = s.progress; m.spp = s.spp; m.noise = s.noise; m.seconds = s.seconds; strncpy_s(m.text, s.stage, _TRUNCATE); return send(IM_STATUS); };
        std::shared_ptr<RenderResult> r; std::string e; g_jobs++;
        if (pv) { r = std::make_shared<RenderResult>(); RenderCallbacks cb; if (!g_prevEng.render(*sc, cb, *r, e)) r.reset(); }
        else { if (!ir && C.autoShow && !(q.flags & IF_NOWINDOW)) showWnd(); m.progress = 0; strncpy_s(m.text, "Uploading scene", _TRUNCATE); send(IM_STATUS); if (ir && gen != g_irGen) { m.cancelled = 1; send(IM_DONE); g_jobs--; break; } r = runRender(sc, ir, e, tell, (q.flags & IF_SEQ) != 0); }
        if (!r) { fail(e.empty() ? "Render failed" : e); g_jobs--; break; }
        SgPost p; { std::lock_guard<std::mutex> l(S.m); p = S.post; } if (pv) { p = sc->post; postFix(p); if (postRemoteLut(p)) p.lut[0] = 0; /* 재질 미리보기는 저절로 그려지므로 네트워크의 LUT를 읽지 않는다 */ }
        if (!pv && !ir && !r->cancelled && r->w > 0 && sc->set.autoSave && sc->set.outDir[0]) { SaveOptions o; o.dir = u2w(sc->set.outDir); o.base = u2w(sc->set.baseName); o.png = sc->set.savePng; o.psd = sc->set.savePsd; o.exr = sc->set.saveExr; o.bit16 = sc->set.save16; o.mtlMasks = C.mm; o.objMasks = C.om; o.maxMasks = C.maxMasks; std::string s; tell({.99f, r->spp, r->noise, r->seconds, "Saving"}); if (!doSave(r, p, o, s)) e = s; notice(s); }
        Map out; m.post = p; m.w = r->w; m.h = r->h; m.cancelled = r->cancelled; m.seconds = r->seconds; m.spp = r->spp; m.noise = r->noise; m.exposure = r->exposureMul; m.progress = 1; m.size = 0; m.map[0] = 0; strncpy_s(m.text, e.c_str(), _TRUNCATE);
        if (!(q.flags & IF_NORESULT) && r->w > 0) {
          Image3 l, o; relight(*(pv ? r : pickRes(r, p)), p, pv ? std::vector<v3>() : mixGains(r->groups), l); Lut3 lut; if (p.lut[0]) lut.load(p.lut); postProcess(l, p, r->exposureMul, lut.n ? &lut : nullptr, false, o);
          m.size = (uint64_t)r->w * r->h * 16; swprintf_s(m.map, L"SkyGI_out_%lu_%u", GetCurrentProcessId(), g_mapNo++); out.h = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, (DWORD)(m.size >> 32), (DWORD)m.size, m.map); if (out.h) out.p = MapViewOfFile(out.h, FILE_MAP_WRITE, 0, 0, 0);
          if (out.p) { float* f = (float*)out.p; parallelFor(r->h, 32, [&](int y) { for (int x = 0; x < r->w; x++) { size_t i = (size_t)y * r->w + x; for (int c = 0; c < 3; c++) { float v = o.d[i * 3 + c]; f[i * 4 + c] = v <= .04045f ? v / 12.92f : powf((v + .055f) / 1.055f, 2.4f); } f[i * 4 + 3] = r->alpha.empty() ? 1 : r->alpha[i]; } }); } else { fail("Cannot create the result memory"); g_jobs--; break; }
        }
        if (send(IM_DONE) && m.size) { char a; DWORD g; ReadFile(ph, &a, 1, &g, nullptr); } g_jobs--; break; }
      default: fail("Unknown command");
    }
  }
  FlushFileBuffers(ph); DisconnectNamedPipe(ph); CloseHandle(ph);
}
static void pipeThread() {
  while (!g_quit) {
    HANDLE h = CreateNamedPipeW(g_pipe.c_str(), PIPE_ACCESS_DUPLEX, PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS, PIPE_UNLIMITED_INSTANCES, 65536, 65536, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) { sgLog("Cannot create the pipe (%lu)", GetLastError()); Sleep(500); continue; }
    if (ConnectNamedPipe(h, nullptr) || GetLastError() == ERROR_PIPE_CONNECTED) std::thread(serve, h).detach(); else CloseHandle(h);
  }
}

// ---------------------------------------------------------------- 화면
static bool mkRtv() { ID3D11Texture2D* b = nullptr; if (FAILED(g_sc->GetBuffer(0, IID_PPV_ARGS(&b)))) return false; g_dev->CreateRenderTargetView(b, nullptr, &g_rtv); b->Release(); return true; }
static bool mkDev(HWND w) {
  DXGI_SWAP_CHAIN_DESC d{}; d.BufferCount = 2; d.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; d.OutputWindow = w; d.SampleDesc.Count = 1; d.Windowed = TRUE; d.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD; D3D_FEATURE_LEVEL fl; const D3D_FEATURE_LEVEL lv[] = {D3D_FEATURE_LEVEL_11_0};
  for (auto t : {D3D_DRIVER_TYPE_HARDWARE, D3D_DRIVER_TYPE_WARP}) if (SUCCEEDED(D3D11CreateDeviceAndSwapChain(nullptr, t, nullptr, 0, lv, 1, D3D11_SDK_VERSION, &d, &g_sc, &g_dev, &fl, &g_ctx))) return mkRtv(); return false;
}
static void upload(Tex& t, const uint8_t* p, int w, int h) {
  if (t.w != w || t.h != h) { t.rel(); D3D11_TEXTURE2D_DESC d{}; d.Width = w; d.Height = h; d.MipLevels = 0; d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET; d.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS; if (FAILED(g_dev->CreateTexture2D(&d, nullptr, &t.t))) return; g_dev->CreateShaderResourceView(t.t, nullptr, &t.v); t.w = w; t.h = h; }
  g_ctx->UpdateSubresource(t.t, 0, nullptr, p, w * 4, 0); g_ctx->GenerateMips(t.v);
}
static ImVec2 g_tp, g_dropPt; static int g_tn = 0; static std::vector<std::wstring> g_dropFiles;
static LRESULT WINAPI wndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
  static ULONGLONG probe = 0; // 시험 도구가 실제 마우스를 움직이지 않고 창을 눌러 보게 하는 길
  if (m == WM_APP + 9) { auto& io = ImGui::GetIO(); probe = GetTickCount64(); io.AddMousePosEvent((float)(short)LOWORD(l), (float)(short)HIWORD(l)); if (w == 1 || w == 2) io.AddMouseButtonEvent(0, w == 1); if (w == 3 || w == 4) io.AddMouseButtonEvent(1, w == 3); return 0; }
  if ((m == WM_MOUSELEAVE || m == WM_NCMOUSELEAVE) && GetTickCount64() - probe < 1500) return 0;
  if (ImGui_ImplWin32_WndProcHandler(h, m, w, l)) return 1;
  switch (m) {
    case WM_SIZE: if (w != SIZE_MINIMIZED) { g_rw = LOWORD(l); g_rh = HIWORD(l); } return 0;
    case WM_GETMINMAXINFO: ((MINMAXINFO*)l)->ptMinTrackSize = {900, 560}; return 0;
    case WM_SYSCOMMAND: if ((w & 0xfff0) == SC_KEYMENU) return 0; break;
    case WM_CLOSE: if (g_parent && WaitForSingleObject(g_parent, 0) == WAIT_TIMEOUT) { saveCfg(); ShowWindow(h, SW_HIDE); if (g_ctl) { PostMessageW(g_ctl, SGI_WM_CTL, CC_MARK, 0); PostMessageW(g_ctl, SGI_WM_CTL, CC_MARK, -1); } g_markSent = ~0ull; /* 창을 닫으면 뷰의 레이어 표시도 지운다 */ } else g_quit = true; return 0; // 3ds Max가 켜져 있으면 숨기기만 한다
    case WM_DROPFILES: { HDROP q = (HDROP)w; POINT p; DragQueryPoint(q, &p); int n = DragQueryFileW(q, ~0u, nullptr, 0); g_dropFiles.clear(); for (int i = 0; i < n && i < 10; i++) { wchar_t b[1024]; if (DragQueryFileW(q, i, b, 1024)) g_dropFiles.push_back(b); } g_dropPt = {(float)p.x, (float)p.y}; DragFinish(q); return 0; }
    case WM_QUERYENDSESSION: saveCfg(); return TRUE;
    case WM_DESTROY: g_quit = true; return 0;
    case WM_APP + 1: return 0;
    case WM_APP + 10: { auto& io = ImGui::GetIO(); g_tp = {(float)LOWORD(l), (float)HIWORD(l)}; g_tn = 60; io.AddMousePosEvent(g_tp.x, g_tp.y); if (w) io.AddMouseButtonEvent(0, w == 1); return 0; } // 자동 시험용 입력
    case WM_APP + 2: if (!IsWindowVisible(h) || IsIconic(h)) ShowWindow(h, IsIconic(h) ? SW_RESTORE : SW_SHOWNOACTIVATE); SetWindowPos(h, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); if (!g_jobs) SetForegroundWindow(h); return 0;
    case WM_DPICHANGED: { auto r = (RECT*)l; SetWindowPos(h, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE); return 0; }
  }
  return DefWindowProcW(h, m, w, l);
}
static void style(float k) {
  ImGuiStyle& s = ImGui::GetStyle(); s = ImGuiStyle(); ImGui::StyleColorsDark(); s.WindowRounding = 0; s.ChildRounding = 6; s.FrameRounding = 5; s.GrabRounding = 5; s.PopupRounding = 6; s.ScrollbarRounding = 6; s.TabRounding = 5; s.FramePadding = {9, 5}; s.ItemSpacing = {8, 7}; s.WindowPadding = {12, 10}; s.ScrollbarSize = 12; s.GrabMinSize = 11; s.WindowBorderSize = 0; s.ChildBorderSize = 0; s.TabBarBorderSize = 0;
  auto c = [&](int i, float r, float g, float b, float a = 1) { s.Colors[i] = {r, g, b, a}; };
  c(ImGuiCol_WindowBg, .098f, .106f, .122f); c(ImGuiCol_ChildBg, .098f, .106f, .122f); c(ImGuiCol_PopupBg, .13f, .14f, .162f, .99f); c(ImGuiCol_Text, .9f, .915f, .935f); c(ImGuiCol_TextDisabled, .58f, .61f, .655f); c(ImGuiCol_Border, .2f, .215f, .245f);
  c(ImGuiCol_FrameBg, .162f, .174f, .2f); c(ImGuiCol_FrameBgHovered, .2f, .216f, .25f); c(ImGuiCol_FrameBgActive, .23f, .25f, .29f); c(ImGuiCol_Button, .2f, .216f, .25f); c(ImGuiCol_ButtonHovered, .26f, .282f, .325f); c(ImGuiCol_ButtonActive, .3f, .33f, .38f);
  c(ImGuiCol_SliderGrab, .9f, .92f, .94f); c(ImGuiCol_SliderGrabActive, 1, 1, 1); c(ImGuiCol_CheckMark, .48f, .82f, .28f); c(ImGuiCol_Header, .22f, .34f, .17f); c(ImGuiCol_HeaderHovered, .24f, .3f, .24f); c(ImGuiCol_HeaderActive, .26f, .42f, .19f); c(ImGuiCol_Separator, .19f, .205f, .235f);
  c(ImGuiCol_Tab, .13f, .14f, .162f); c(ImGuiCol_TabHovered, .24f, .3f, .24f); c(ImGuiCol_TabSelected, .23f, .37f, .17f); c(ImGuiCol_TabSelectedOverline, 0, 0, 0, 0); c(ImGuiCol_PlotHistogram, .3f, .6f, .92f); c(ImGuiCol_TitleBg, .15f, .162f, .188f); c(ImGuiCol_TitleBgActive, .17f, .185f, .215f); c(ImGuiCol_ModalWindowDimBg, 0, 0, 0, .55f); s.ScaleAllSizes(k); s.FontScaleDpi = k;
}
static bool primary(const char* t, ImVec2 sz = {0, 0}) { ImGui::PushStyleColor(ImGuiCol_Button, {.24f, .5f, .12f, 1}); ImGui::PushStyleColor(ImGuiCol_ButtonHovered, {.29f, .59f, .15f, 1}); ImGui::PushStyleColor(ImGuiCol_ButtonActive, {.2f, .43f, .1f, 1}); bool b = ImGui::Button(t, sz); ImGui::PopStyleColor(3); return b; }
// ---- 슬라이더: 가는 홈, 초록 채움, 흰 손잡이, 상태등
static const ImU32 kGreen = IM_COL32(98, 190, 48, 255), kGreenHi = IM_COL32(124, 214, 70, 255), kRed = IM_COL32(236, 92, 96, 255), kTrack = IM_COL32(74, 79, 88, 255), kOff = IM_COL32(70, 75, 84, 255);
static bool led(const char* id, ImU32 c, bool glow) { float em = ImGui::GetFontSize(), h = ImGui::GetFrameHeight(); ImVec2 p = ImGui::GetCursorScreenPos(); bool b = ImGui::InvisibleButton(id, {em * .85f, h}); ImVec2 m = {p.x + em * .34f, p.y + h * .5f}; auto* d = ImGui::GetWindowDrawList(); if (glow) d->AddCircleFilled(m, em * .34f, (c & 0x00ffffff) | 0x38000000); d->AddCircleFilled(m, em * .19f, c); if (ImGui::IsItemHovered()) d->AddCircle(m, em * .36f, IM_COL32(255, 255, 255, 90)); return b; }
// 바로 앞 항목을 오른쪽 단추로 눌렀는가 (값을 입력하는 중이면 무시)
static bool rReset() { return !ImGui::IsItemActive() && ImGui::IsItemHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Right); }
static void knobAt(ImDrawList* d, ImVec2 c, float r, bool hot) { d->AddCircleFilled({c.x, c.y + r * .22f}, r * 1.12f, IM_COL32(0, 0, 0, 90)); d->AddCircleFilled(c, r, hot ? IM_COL32(255, 255, 255, 255) : IM_COL32(238, 240, 243, 255)); d->AddCircleFilled({c.x, c.y + r * .12f}, r * .72f, hot ? IM_COL32(246, 247, 249, 255) : IM_COL32(224, 227, 231, 255)); }
// 홈을 끌어 값을 바꾼다. 두 번 누르거나 오른쪽 단추로 누르면 기본값. org: 채움이 시작하는 값(-와 +가 있는 항목은 0에서 시작)
static bool trackH(const char* id, float& v, float a, float b, float def, float org, float w) {
  float em = ImGui::GetFontSize(), h = ImGui::GetFrameHeight(), r = em * .46f, t = em * .17f; ImVec2 p = ImGui::GetCursorScreenPos(); ImGui::InvisibleButton(id, {w, h}); bool hv = ImGui::IsItemHovered(), ac = ImGui::IsItemActive(), c = false; float x0 = p.x + r, x1 = p.x + w - r, y = p.y + h * .5f; auto& io = ImGui::GetIO();
  if (hv && ImGui::IsMouseDoubleClicked(0)) { v = def; ImGui::ClearActiveID(); c = true; } else if (hv && !ac && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) { if (v != def) { v = def; c = true; } } else if (ac && (io.MouseDelta.x != 0 || ImGui::IsItemActivated())) { static float off = 0; float kx = x0 + (x1 - x0) * ImSaturate((v - a) / (b - a)); if (ImGui::IsItemActivated()) off = fabsf(io.MousePos.x - kx) < r * 1.3f ? io.MousePos.x - kx : 0; float n = a + (b - a) * ImSaturate((io.MousePos.x - off - x0) / (x1 - x0)); if (fabsf(n - org) < (b - a) * .012f) n = org; if (n != v) { v = n; c = true; } }
  auto X = [&](float q) { return x0 + (x1 - x0) * ImSaturate((q - a) / (b - a)); }; auto* d = ImGui::GetWindowDrawList(); float k = X(v), o = X(org); d->AddRectFilled({x0 - t, y - t}, {x1 + t, y + t}, kTrack, t); if (fabsf(k - o) > 1) d->AddRectFilled({std::min(k, o) - (o < k ? t : 0), y - t}, {std::max(k, o) + (o > k ? t : 0), y + t}, hv || ac ? kGreenHi : kGreen, t); if (org > a && org < b) d->AddRectFilled({o - 1, y - t * 2.2f}, {o + 1, y + t * 2.2f}, IM_COL32(120, 126, 138, 255)); knobAt(d, {k, y}, ac ? r * 1.1f : r, hv || ac); return c;
}
// 한 줄: 상태등(바꾼 항목은 초록, 누르면 기본값) · 이름 · 홈 · 값(끌거나 두 번 눌러 입력). 이름, 홈, 값을 오른쪽 단추로 누르면 기본값
static bool slid(const char* n, float& v, float a, float b, float def, const char* f = "%.2f", const char* tip = nullptr) {
  ImGui::PushID(n); float w = ImGui::GetContentRegionAvail().x, em = ImGui::GetFontSize(), x = ImGui::GetCursorPosX(); bool ch = fabsf(v - def) > 1e-5f, c = false; if (led("##l", ch ? kGreen : kOff, ch) && ch) { v = def; c = true; } if (ch) ImGui::SetItemTooltip("Reset to default"); ImGui::SameLine(0, 0); ImGui::AlignTextToFramePadding(); ImGui::TextUnformatted(n); if (tip) ImGui::SetItemTooltip("%s", tip); if (rReset() && ch) { v = def; c = true; }
  ImGui::SameLine(); ImGui::SetCursorPosX(x + w * .38f); float vw = em * 3.3f; c |= trackH("##t", v, a, b, def, a < 0 && b > 0 ? 0.f : a, w * .62f - vw); ImGui::SameLine(0, 0); ImGui::SetNextItemWidth(vw); ImGui::PushStyleColor(ImGuiCol_FrameBg, 0); ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {2, ImGui::GetStyle().FramePadding.y}); float q = v; if (ImGui::DragFloat("##v", &q, (b - a) / 400, a, b, f, ImGuiSliderFlags_AlwaysClamp)) { v = q; c = true; } if (rReset() && fabsf(v - def) > 1e-5f) { v = def; c = true; } ImGui::PopStyleVar(); ImGui::PopStyleColor(); ImGui::PopID(); return c;
}
// 조명 믹서의 세로 슬라이더. 0배 ~ 10배, 1배가 가운데쯤 오도록 세제곱근 눈금을 쓴다
static bool trackV(const char* id, float& v, float mx, float w, float h) {
  float em = ImGui::GetFontSize(), r = em * .52f, t = em * .19f; ImVec2 p = ImGui::GetCursorScreenPos(); ImGui::InvisibleButton(id, {w, h}); bool hv = ImGui::IsItemHovered(), ac = ImGui::IsItemActive(), c = false; float y0 = p.y + h - r, y1 = p.y + r, x = p.x + w * .5f; auto& io = ImGui::GetIO(); auto T = [&](float q) { return cbrtf(std::max(q, 0.f) / mx); };
  if (hv && ImGui::IsMouseDoubleClicked(0)) { v = 1; ImGui::ClearActiveID(); c = true; } else if (hv && !ac && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) { if (v != 1) { v = 1; c = true; } } else if (ac && (io.MouseDelta.y != 0 || ImGui::IsItemActivated())) { float n = ImSaturate((io.MousePos.y - y0) / (y1 - y0)); n = n * n * n * mx; if (fabsf(n - 1) < .05f) n = 1; if (n != v) { v = n; c = true; } } if (hv && io.MouseWheel != 0) { v = ImClamp(v * powf(1.1f, io.MouseWheel), 0.f, mx); c = true; ImGui::SetItemKeyOwner(ImGuiKey_MouseWheelY); }
  auto* d = ImGui::GetWindowDrawList(); float k = y0 + (y1 - y0) * T(v), o = y0 + (y1 - y0) * T(1); d->AddRectFilled({x - t, y1 - t}, {x + t, y0 + t}, kTrack, t); d->AddRectFilled({x - t, k}, {x + t, y0 + t}, hv || ac ? kGreenHi : kGreen, t); d->AddLine({x + t * 2, o}, {x + t * 4, o}, IM_COL32(130, 136, 148, 255)); knobAt(d, {x, k}, ac ? r * 1.08f : r, hv || ac); return c;
}
static void sect(const char* n) { ImGui::Spacing(); ImGui::SeparatorText(n); }
static std::wstring fileDlg(bool save, const wchar_t* filt, const wchar_t* ext, const wchar_t* init) { wchar_t f[1024] = L""; if (init) wcscpy_s(f, init); OPENFILENAMEW o{}; o.lStructSize = sizeof o; o.hwndOwner = g_wnd; std::wstring ff = lang::filter(filt); o.lpstrFilter = ff.c_str(); o.lpstrFile = f; o.nMaxFile = 1024; o.lpstrDefExt = ext; std::wstring d = u2w(C.lastDir); if (!d.empty()) o.lpstrInitialDir = d.c_str(); o.Flags = OFN_NOCHANGEDIR | OFN_EXPLORER | (save ? OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST : OFN_FILEMUSTEXIST); return (save ? GetSaveFileNameW(&o) : GetOpenFileNameW(&o)) ? f : L""; }

// 톤매핑 LUT: 불러온 파일은 LUT 폴더에 복사해 두고 다음부터 목록에서 고른다
static std::wstring lutDir() { std::wstring d = dataDir() + L"\\luts"; CreateDirectoryW(d.c_str(), nullptr); return d; }
// 함께 설치된 기본 LUT: 엔진 폴더 옆의 luts 폴더
static const std::wstring& stockLuts() { static std::wstring d; if (d.empty()) { wchar_t x[MAX_PATH]; GetModuleFileNameW(nullptr, x, MAX_PATH); std::wstring e(x); e = e.substr(0, e.find_last_of(L"\\/")); d = e.substr(0, e.find_last_of(L"\\/")) + L"\\luts"; } return d; }
static bool lutUi(SgPost& p) {
  bool c = false; std::string cur = p.lut, nm = cur; size_t q = nm.find_last_of("\\/"); if (q != std::string::npos) nm = nm.substr(q + 1); bool miss = !cur.empty() && GetFileAttributesW(u2w(cur).c_str()) == INVALID_FILE_ATTRIBUTES;
  if (miss) { std::wstring s = stockLuts() + L"\\" + u2w(nm); if (GetFileAttributesW(s.c_str()) != INVALID_FILE_ATTRIBUTES) { strncpy_s(p.lut, w2u(s).c_str(), _TRUNCATE); cur = p.lut; miss = false; c = true; } } /* 기본 LUT는 설치 폴더가 달라도 이름으로 다시 찾는다 */
  auto use = [&](const std::wstring& f) { Lut3 t; if (t.load(w2u(f))) { strncpy_s(p.lut, w2u(f).c_str(), _TRUNCATE); if (p.lutAmount <= 0) p.lutAmount = 1; c = true; return true; } notice("This LUT file cannot be read (.cube and .3dl are supported)"); return false; };
  ImGui::AlignTextToFramePadding(); ImGui::TextUnformatted("LUT"); ImGui::SameLine(ImGui::GetContentRegionAvail().x * .36f); ImGui::SetNextItemWidth(-FLT_MIN);
  if (ImGui::BeginCombo("##lut", cur.empty() ? "None" : miss ? (nm + " (file missing)").c_str() : nm.c_str(), ImGuiComboFlags_HeightLarge)) {
    static std::vector<std::wstring> ls; static size_t ns = 0; /* ls: 기본 LUT ns개, 그 뒤로 사용자가 넣은 LUT */
    if (ImGui::IsWindowAppearing()) { ls.clear(); WIN32_FIND_DATAW fd; int di = 0; for (const std::wstring& dir : {stockLuts(), lutDir()}) { for (auto e : {L"\\*.cube", L"\\*.3dl"}) { HANDLE h = FindFirstFileW((dir + e).c_str(), &fd); if (h != INVALID_HANDLE_VALUE) { do ls.push_back(dir + L"\\" + fd.cFileName); while (FindNextFileW(h, &fd)); FindClose(h); } } if (!di++) ns = ls.size(); } }
    if (ImGui::Selectable("None", cur.empty())) { p.lut[0] = 0; c = true; } for (size_t i = 0; i < ls.size(); i++) { if (i == ns && ns) ImGui::Separator(); const std::wstring& full = ls[i]; ImGui::PushID((int)i); if (ImGui::Selectable(w2u(full.substr(full.find_last_of(L"\\/") + 1)).c_str(), w2u(full) == cur) && use(full) && i < ns) p.lutMode = 0; /* 기본 LUT는 완성된 화면 색에 입히는 것이라 로그 입력을 끈다 */ ImGui::PopID(); } ImGui::Separator();
    if (ImGui::Selectable("Load LUT File...")) { std::wstring f = fileDlg(false, L"LUT files (*.cube, *.3dl)\0*.cube;*.3dl\0", L"cube", nullptr); if (!f.empty() && use(f)) { std::wstring d = lutDir() + L"\\" + f.substr(f.find_last_of(L"\\/") + 1); if (CopyFileW(f.c_str(), d.c_str(), TRUE)) strncpy_s(p.lut, w2u(d).c_str(), _TRUNCATE); } }
    if (ImGui::Selectable("Open LUT Folder")) ShellExecuteW(g_wnd, L"open", lutDir().c_str(), nullptr, nullptr, SW_SHOWNORMAL); ImGui::EndCombo(); }
  if (p.lut[0]) { c |= slid("LUT Amount", p.lutAmount, 0, 1, 1); bool lg = p.lutMode == 1; if (ImGui::Checkbox("Log-input LUT (film)", &lg)) { p.lutMode = lg; c = true; } ImGui::SetItemTooltip("Turn this on for film LUTs made for log (Log, Cineon) input.\nThe LUT then replaces tone mapping. If colors look washed out or too strong, try switching this."); }
  return c;
}
static bool denoiseUi(SgPost& p) {
  bool c = false; const char* n[] = {"Off", "Remove Fireflies Only", "AI Denoise (Intel)"}; ImGui::AlignTextToFramePadding(); ImGui::TextUnformatted("Mode"); ImGui::SameLine(ImGui::GetContentRegionAvail().x * .36f); ImGui::SetNextItemWidth(-FLT_MIN); c |= ImGui::Combo("##dn", &p.dnMode, n, 3); ImGui::SetItemTooltip("You can change this after rendering without rendering again");
  if (p.dnMode == 2) c |= slid("Amount", p.dnAmount, 0, 1, .85f, "%.2f", "Lower keeps more of the original texture, higher is smoother"); if (p.dnMode) { bool b = p.dnChannels; if (ImGui::Checkbox("Apply to channels too", &b)) { p.dnChannels = b; c = true; } if (p.dnMode == 2) { b = p.dnPreview; if (ImGui::Checkbox("Apply while rendering", &b)) { p.dnPreview = b; c = true; } ImGui::SetItemTooltip("Shows a smooth preview during rendering (GPU)"); } }
  return c;
}
// 곡선: 처음에는 양끝 점만 있다. 누른 자리에 점이 생기고(가운데 최대 4개) 끌어 옮긴다.
// 점을 오른쪽 단추로 누르면 지우고(양끝은 처음 자리로), 빈 곳을 오른쪽 단추로 누르면 직선으로 되돌린다
static bool curveUi(SgPost& p) {
  auto& io = ImGui::GetIO(); float em = ImGui::GetFontSize(), x[6], y[6]; int n = sgCurvePts(p, x, y); bool edit = false; if (!n) { n = 2; x[0] = y[0] = 0; x[1] = y[1] = 1; }
  ImVec2 q = ImGui::GetCursorScreenPos(); float w = ImGui::GetContentRegionAvail().x, h = w * .62f; ImGui::InvisibleButton("cv", {w, h}); bool hv = ImGui::IsItemHovered(), ac = ImGui::IsItemActive(); static int drag = -1;
  auto SX = [&](float v) { return q.x + w * v; }; auto SY = [&](float v) { return q.y + h * (1 - v); }; float mx = ImSaturate((io.MousePos.x - q.x) / w), my = ImSaturate(1 - (io.MousePos.y - q.y) / h);
  auto pick = [&] { int b = -1; float bd = em * .75f; for (int i = 0; i < n; i++) { float d = hypotf(SX(x[i]) - io.MousePos.x, SY(y[i]) - io.MousePos.y); if (d < bd) { bd = d; b = i; } } return b; };
  if (ImGui::IsItemActivated()) { drag = pick(); if (drag < 0) { int k = 1; while (k < n - 1 && x[k] < mx) k++;
      if (n < 6 && mx > x[k - 1] + .02f && mx < x[k] - .02f) { for (int i = n; i > k; i--) { x[i] = x[i - 1]; y[i] = y[i - 1]; } x[k] = mx; y[k] = my; n++; drag = k; edit = true; } // 누른 자리에 새 점
      else { float bd = 2; for (int i = 1; i < n - 1; i++) if (fabsf(x[i] - mx) < bd) { bd = fabsf(x[i] - mx); drag = i; } } } } // 점이 다 찼으면 가장 가까운 점을 옮긴다
  if (ac && drag >= 0 && drag < n && (io.MouseDelta.x != 0 || io.MouseDelta.y != 0)) { y[drag] = my; if (drag > 0 && drag < n - 1) x[drag] = ImClamp(mx, x[drag - 1] + .01f, x[drag + 1] - .01f); edit = true; }
  if (!ac) drag = -1;
  if (hv && !ac && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) { int k = pick(); if (k > 0 && k < n - 1) { for (int i = k; i < n - 1; i++) { x[i] = x[i + 1]; y[i] = y[i + 1]; } n--; } else if (k >= 0) y[k] = x[k]; else { n = 2; x[0] = y[0] = 0; x[1] = y[1] = 1; } edit = true; }
  if (edit) { p.curveN = n; for (int i = 0; i < 6; i++) { p.curveX[i] = i < n ? x[i] : 0; p.curveY[i] = i < n ? y[i] : 0; } for (int i = 0; i < 5; i++) p.curve[i] = i * .25f; }
  auto* dl = ImGui::GetWindowDrawList(); const ImU32 gl = IM_COL32(50, 55, 65, 255); dl->AddRectFilled(q, {q.x + w, q.y + h}, IM_COL32(18, 20, 24, 255), 5);
  for (int i = 1; i < 4; i++) { dl->AddLine({SX(i * .25f), q.y}, {SX(i * .25f), q.y + h}, gl); dl->AddLine({q.x, SY(i * .25f)}, {q.x + w, SY(i * .25f)}, gl); } dl->AddLine({SX(0), SY(0)}, {SX(1), SY(1)}, IM_COL32(70, 76, 88, 255));
  ImVec2 pt[129]; for (int i = 0; i <= 128; i++) { float t = i / 128.f; pt[i] = {SX(t), SY(ImSaturate(sgCurveAt(x, y, n, t)))}; } dl->AddPolyline(pt, 129, hv || ac ? kGreenHi : kGreen, 0, 2.f);
  int hot = ac ? drag : hv ? pick() : -1; for (int i = 0; i < n; i++) { ImVec2 c = {SX(x[i]), SY(y[i])}; bool ht = i == hot; dl->AddCircleFilled(c, em * (ht ? .34f : .27f), ht ? IM_COL32(255, 255, 255, 255) : IM_COL32(225, 230, 238, 255)); if (ht) dl->AddCircle(c, em * .5f, kGreenHi, 0, 1.5f); }
  if (hot >= 0) { char b[48]; snprintf(b, sizeof b, "%.0f > %.0f", x[hot] * 255, y[hot] * 255); dl->AddText({q.x + em * .4f, q.y + em * .3f}, IM_COL32(170, 176, 188, 255), b); }
  else { char b[48]; snprintf(b, sizeof b, "%d / 4", n - 2); dl->AddText({q.x + w - ImGui::CalcTextSize(b).x - em * .4f, q.y + h - em * 1.3f}, IM_COL32(110, 116, 128, 255), b); }
  ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyle().Colors[ImGuiCol_TextDisabled]); ImGui::TextWrapped("%s", "Click to add a point (up to 4) and drag it. Right-click a point to remove it, or an empty spot to straighten the curve."); ImGui::PopStyleColor();
  return edit;
}
#include "ai_ui.h"
#include "update_ui.h"
static std::vector<std::pair<std::string, SgPost>> builtins() {
  std::vector<std::pair<std::string, SgPost>> v; SgPost p; auto add = [&](const char* n, auto f) { sgDefault(p); f(p); v.push_back({n, p}); }; add("Default", [](SgPost&) {});
  add("Bright Interior", [](SgPost& p) { p.exposure = .35f; p.highlight = 4; p.shadows = .2f; p.filmicLo = .15f; p.contrast = 1.04f; }); add("Crisp Architecture", [](SgPost& p) { p.highlight = 3; p.contrast = 1.1f; p.vibrance = .18f; p.sharpen = .35f; p.filmicLo = .25f; });
  add("Soft Film", [](SgPost& p) { p.toneMap = 3; p.exposure = .5f; p.contrast = 1.08f; p.saturation = .1f; p.bloom = .15f; p.grain = .08f; }); add("Warm Evening", [](SgPost& p) { p.highlight = 4; p.whiteK = 5600; p.bloom = .35f; p.glare = .12f; p.vignette = .22f; p.contrast = 1.06f; }); add("Cinematic (ACES)", [](SgPost& p) { p.toneMap = 2; p.exposure = .45f; p.vignette = .18f; p.bloom = .2f; }); return v;
}
// 조명 목록과 조명 레이어
static bool mulTrack(float& v, float w) { // 0 ~ 10배, 1배가 가운데쯤 오는 세제곱근 눈금
  const float d = cbrtf(.1f); float t = cbrtf(ImClamp(v, 0.f, 10.f) / 10); if (!trackH("##t", t, 0, 1, d, d, w)) return false; float n = 10 * t * t * t; if (fabsf(t - d) < 1e-4f) n = 1; v = n; return true; }
static bool mulDrag(float& v, float w) { ImGui::SetNextItemWidth(w); ImGui::PushStyleColor(ImGuiCol_FrameBg, 0); ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {2, ImGui::GetStyle().FramePadding.y}); bool c = ImGui::DragFloat("##v", &v, .01f, 0, 100, "%.2fx", ImGuiSliderFlags_AlwaysClamp); if (rReset() && v != 1) { v = 1; c = true; } ImGui::PopStyleVar(); ImGui::PopStyleColor(); ImGui::SetItemTooltip("Brightness. Drag, or double-click to type a number. Right-click for 1x"); return c; }
static bool tintBtn(float* t) { bool c = false; ImVec4 v(t[0], t[1], t[2], 1); if (ImGui::ColorButton("##c", v, ImGuiColorEditFlags_NoTooltip | ImGuiColorEditFlags_Float)) ImGui::OpenPopup("pk"); if (rReset() && (t[0] != 1 || t[1] != 1 || t[2] != 1)) { t[0] = t[1] = t[2] = 1; c = true; } ImGui::SetItemTooltip("Light color (multiplied). Right-click for white");
  if (ImGui::BeginPopup("pk")) { ImGui::SetNextItemWidth(ImGui::GetFontSize() * 15); c = ImGui::ColorPicker3("##p", t, ImGuiColorEditFlags_Float | ImGuiColorEditFlags_NoSidePreview | ImGuiColorEditFlags_NoLabel | ImGuiColorEditFlags_DisplayRGB | ImGuiColorEditFlags_DisplayHex); ImGui::EndPopup(); } return c; }
static bool soloBtn(bool on, const char* tip) { if (on) ImGui::PushStyleColor(ImGuiCol_Button, {.24f, .42f, .15f, 1}); bool c = ImGui::SmallButton("S"); if (on) ImGui::PopStyleColor(); ImGui::SetItemTooltip("%s", on ? "Back to all lights" : tip); return c; }
static bool lightsUi(LightMix& m, const std::vector<GroupInfo>& g, bool live) {
  bool c = false; float em = ImGui::GetFontSize(); static std::set<uint64_t> sel; static int cur = -1, ren = -1; static char nm[128]; if (cur >= (int)m.layers.size()) cur = -1;
  if (g.empty()) { ImGui::TextWrapped("Start Real-time or a final render. Every light in the scene is then listed here, and you can change its brightness and color without rendering again."); return false; }
  for (auto i = sel.begin(); i != sel.end();) { bool h = false; for (auto& q : g) h |= q.key == *i; if (h) ++i; else i = sel.erase(i); }
  auto fresh = [&] { for (int i = 1;; i++) { std::string n = "Layer " + std::to_string(i); bool u = false; for (auto& y : m.layers) u |= y.name == n; if (!u) return n; } };
  auto nLit = [&](const LightMix::Layer& y) { int n = 0; for (auto& q : g) n += y.in(q.key); return n; };
  // ---- 레이어
  sect("Light Layers"); if (m.layers.empty()) ImGui::TextWrapped("Check lights below and click New Layer. Turning a layer on or off then switches all of its lights, so you can try different lighting moods.");
  const ImGuiTableFlags tf = ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_RowBg | ImGuiTableFlags_NoPadOuterX; float fh = ImGui::GetFrameHeight();
  if (!m.layers.empty() && ImGui::BeginTable("layers", 7, tf)) {
    ImGui::TableSetupColumn("on", 0, em * .95f); ImGui::TableSetupColumn("n", ImGuiTableColumnFlags_WidthStretch, 1.1f); ImGui::TableSetupColumn("t", ImGuiTableColumnFlags_WidthStretch, 1.f); ImGui::TableSetupColumn("v", 0, em * 3); ImGui::TableSetupColumn("c", 0, fh); ImGui::TableSetupColumn("s", 0, em * 1.6f); ImGui::TableSetupColumn("x", 0, em * 1.3f); int del = -1;
    for (int i = 0; i < (int)m.layers.size(); i++) { auto& y = m.layers[i]; ImGui::PushID(i); ImGui::TableNextRow(); ImGui::TableNextColumn(); ImGui::AlignTextToFramePadding(); if (led("##on", y.on ? kGreen : kRed, true)) { y.on = !y.on; c = true; } ImGui::SetItemTooltip(y.on ? "Turn this layer off" : "Turn this layer on"); ImGui::TableNextColumn();
      if (ren == i) { ImGui::SetNextItemWidth(-FLT_MIN); if (ImGui::IsWindowAppearing() || !ImGui::IsAnyItemActive()) ImGui::SetKeyboardFocusHere(); bool ok = ImGui::InputText("##r", nm, sizeof nm, ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll); if (ok || ImGui::IsItemDeactivated()) { if (nm[0]) { y.name = LightMix::clean(nm); c = true; } ren = -1; } }
      else { ImGui::AlignTextToFramePadding(); std::string t = y.name + "  (" + std::to_string(nLit(y)) + ")"; if (ImGui::SelectableRaw(t.c_str(), cur == i, ImGuiSelectableFlags_AllowDoubleClick)) { if (ImGui::IsMouseDoubleClicked(0)) { ren = i; cur = i; strncpy_s(nm, y.name.c_str(), _TRUNCATE); } else cur = cur == i ? -1 : i; } ImGui::SetItemTooltip("%s: %d lights\nClick to edit which lights it holds, double-click to rename", y.name.c_str(), nLit(y)); }
      ImGui::TableNextColumn(); c |= mulTrack(y.mul, ImGui::GetContentRegionAvail().x); ImGui::TableNextColumn(); c |= mulDrag(y.mul, em * 3); ImGui::TableNextColumn(); c |= tintBtn(y.tint); ImGui::TableNextColumn(); ImGui::AlignTextToFramePadding(); if (soloBtn(m.soloLayer == i, "Show only this layer")) { m.soloLayer = m.soloLayer == i ? -1 : i; m.soloLight = 0; c = true; } ImGui::TableNextColumn(); ImGui::AlignTextToFramePadding(); if (ImGui::SmallButton("x")) del = i; ImGui::SetItemTooltip("Delete this layer. The lights stay in the scene"); ImGui::PopID(); }
    ImGui::EndTable(); if (del >= 0) { m.layers.erase(m.layers.begin() + del); if (cur == del) cur = -1; else if (cur > del) cur--; if (m.soloLayer == del) m.soloLayer = -1; else if (m.soloLayer > del) m.soloLayer--; ren = -1; c = true; } }
  if (primary(sel.empty() ? "New Empty Layer" : "New Layer from Checked")) { LightMix::Layer y; y.name = fresh(); for (auto& q : g) if (sel.count(q.key)) { y.has.push_back(q.key); m.get(q); } m.layers.push_back(y); cur = (int)m.layers.size() - 1; sel.clear(); c = true; }
  if (cur >= 0) { auto& y = m.layers[cur]; ImGui::BeginDisabled(sel.empty()); if (ImGui::Button("Add Checked")) { for (auto& q : g) if (sel.count(q.key) && !y.in(q.key)) { y.has.push_back(q.key); m.get(q); } sel.clear(); c = true; } ImGui::SetItemTooltip("Adds the checked lights to \"%s\"", y.name.c_str()); ImGui::SameLine(); if (ImGui::Button("Remove Checked")) { for (auto k : sel) y.has.erase(std::remove(y.has.begin(), y.has.end(), k), y.has.end()); sel.clear(); c = true; } ImGui::SetItemTooltip("Takes the checked lights out of \"%s\"", y.name.c_str()); ImGui::EndDisabled(); }
  // ---- 조명
  int nl = 0; for (auto& q : g) nl += q.count; char hd[96]; snprintf(hd, sizeof hd, "Lights: %d in %d groups", nl, (int)g.size()); sect(hd); static char flt[64] = ""; bool all = sel.size() == g.size(); if (ImGui::Checkbox("##all", &all)) { sel.clear(); if (all) for (auto& q : g) sel.insert(q.key); } ImGui::SetItemTooltip("Check or uncheck every light"); ImGui::SameLine(); ImGui::SetNextItemWidth(-FLT_MIN); ImGui::InputTextWithHint("##f", "Find a light", flt, sizeof flt);
  auto low = [](std::string s) { for (auto& x : s) x = (char)tolower((unsigned char)x); return s; }; std::string fl = low(flt);
  if (ImGui::BeginTable("lights", 7, tf)) {
    ImGui::TableSetupColumn("k", 0, fh); ImGui::TableSetupColumn("on", 0, em * .95f); ImGui::TableSetupColumn("n", ImGuiTableColumnFlags_WidthStretch, 1.1f); ImGui::TableSetupColumn("t", ImGuiTableColumnFlags_WidthStretch, 1.f); ImGui::TableSetupColumn("v", 0, em * 3); ImGui::TableSetupColumn("c", 0, fh); ImGui::TableSetupColumn("s", 0, em * 1.6f);
    for (size_t i = 0; i < g.size(); i++) { auto& q = g[i]; if (!fl.empty() && low(q.name).find(fl) == std::string::npos) continue; ImGui::PushID((int)i); LightMix::Light l; if (auto* f = m.find(q.key)) l = *f; bool e = false, mem = cur >= 0 && m.layers[cur].in(q.key); ImGui::TableNextRow(); if (mem) ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, IM_COL32(124, 214, 70, 52)); /* 고른 레이어의 조명은 줄 바탕도 초록으로 */ ImGui::TableNextColumn(); bool ck = sel.count(q.key) != 0; if (ImGui::Checkbox("##k", &ck)) { if (ck) sel.insert(q.key); else sel.erase(q.key); }
      ImGui::TableNextColumn(); ImGui::AlignTextToFramePadding(); bool lit = maxc(m.gain(q.key)) > 0; if (led("##on", !l.on ? kRed : lit ? kGreen : kOff, true)) { l.on = !l.on; e = true; } ImGui::SetItemTooltip(!l.on ? "Off. Click to turn on" : lit ? "On. Click to turn off" : "On, but its layer is off");
      ImGui::TableNextColumn(); ImGui::AlignTextToFramePadding(); if (mem) ImGui::PushStyleColor(ImGuiCol_Text, kGreenHi); else if (!lit) ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(130, 136, 146, 255)); std::string t = q.name; if (q.count > 1) t += " x" + std::to_string(q.count); if (ImGui::SelectableRaw(t.c_str(), ck, ImGuiSelectableFlags_AllowDoubleClick)) { if (ImGui::IsMouseDoubleClicked(0) && g_ctl && q.kind <= SGK_SKY) PostMessageW(g_ctl, SGI_WM_CTL, CC_SELECT, (LPARAM)(q.key & 0xffffffffull)); else if (ck) sel.erase(q.key); else sel.insert(q.key); } if (mem || !lit) ImGui::PopStyleColor();
      if (ImGui::BeginItemTooltip()) { ImGui::TextRaw(q.name.c_str()); if (q.count > 1) ImGui::Text("%d instances share one setting", q.count); const char* kd[] = {"Light", "Sun", "Sky and environment", "Glowing material", "Light group number", "Lights beyond the limit, adjusted together"}; ImGui::TextDisabled("%s", kd[ImClamp(q.kind, 0, 5)]); std::string in; for (auto& y : m.layers) if (y.in(q.key)) in += (in.empty() ? "" : ", ") + y.name; if (!in.empty()) ImGui::Text("Layers: %s", in.c_str()); if (g_ctl && q.kind <= SGK_SKY) ImGui::TextDisabled("Double-click to select it in 3ds Max"); ImGui::EndTooltip(); }
      if (ImGui::BeginPopupContextItem("ctx")) { for (size_t z = 0; z < m.layers.size(); z++) { auto& y = m.layers[z]; ImGui::PushID((int)z); bool in = y.in(q.key); if (ImGui::MenuItemRaw(y.name.c_str(), in)) { if (in) y.has.erase(std::remove(y.has.begin(), y.has.end(), q.key), y.has.end()); else { y.has.push_back(q.key); e = true; } c = true; } ImGui::PopID(); } if (!m.layers.empty()) ImGui::Separator(); if (ImGui::MenuItem("Reset This Light")) { (LightMix::Knob&)l = LightMix::Knob(); e = true; } ImGui::EndPopup(); }
      ImGui::TableNextColumn(); e |= mulTrack(l.mul, ImGui::GetContentRegionAvail().x); ImGui::TableNextColumn(); e |= mulDrag(l.mul, em * 3); ImGui::TableNextColumn(); e |= tintBtn(l.tint); ImGui::TableNextColumn(); ImGui::AlignTextToFramePadding(); if (soloBtn(m.soloLight == q.key, "Show only this light")) { m.soloLight = m.soloLight == q.key ? 0 : q.key; m.soloLayer = -1; c = true; }
      if (e) { auto& k = m.get(q); (LightMix::Knob&)k = l; c = true; } ImGui::PopID(); }
    ImGui::EndTable(); }
  { // 고른 레이어의 조명을 3ds Max 뷰에서도 다른 색으로 보이게 알린다. 레이어를 바꾸거나 조명을 넣고 뺄 때만 보낸다
    uint64_t hs = 1469598103934665603ull; auto mx = [&](uint64_t v) { hs = (hs ^ v) * 1099511628211ull; }; mx((uint64_t)(cur + 1)); if (cur >= 0) for (auto& q : g) if (q.kind <= SGK_SKY && m.layers[cur].in(q.key)) mx(q.key);
    if (g_ctl && hs != g_markSent) { g_markSent = hs; PostMessageW(g_ctl, SGI_WM_CTL, CC_MARK, 0); if (cur >= 0) for (auto& q : g) if (q.kind <= SGK_SKY && m.layers[cur].in(q.key)) PostMessageW(g_ctl, SGI_WM_CTL, CC_MARK, (LPARAM)(q.key & 0xffffffffull)); PostMessageW(g_ctl, SGI_WM_CTL, CC_MARK, -1); } }
  ImGui::Spacing(); if (ImGui::Button("Reset All Lights")) { for (auto& l : m.lights) (LightMix::Knob&)l = LightMix::Knob(); m.soloLight = 0; m.soloLayer = -1; c = true; } ImGui::SetItemTooltip("Sets every light back to its 3ds Max values. Layers are kept");
  ImGui::Spacing(); ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled)); ImGui::TextWrapped(live ? "Real-time renders again with each change. After a final render the change is instant." : "Changes are instant and are saved with the 3ds Max scene."); ImGui::PopStyleColor(); return c; }
#include "mask_ui.h"
static int g_tab = 0; static bool g_selTab = false;
static int uiMain(Tex& img, Tex& snap, uint64_t& snapId, std::vector<uint8_t>& cur, int cw, int ch) { // 반환: 다시 그릴 필요가 있는 프레임 수
  ImGuiViewport* vp = ImGui::GetMainViewport(); ImGui::SetNextWindowPos(vp->WorkPos); ImGui::SetNextWindowSize(vp->WorkSize); ImGui::Begin("##main", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoSavedSettings);
  float em = ImGui::GetFontSize(); std::shared_ptr<RenderResult> r; std::shared_ptr<HScene> sc; bool busy; RenderStatus st; std::string stage, err, note; double nt; SgPost p; int view; bool live, lon; std::set<uint32_t> pick; bool pm, pon; std::string host; float hp = 0; LightMix mx; std::vector<GroupInfo> gr; bool chM = false, chK = false; std::shared_ptr<std::vector<HMask>> mk; int mku;
  { std::lock_guard<std::mutex> l(S.m); r = S.res; sc = S.scene; busy = S.rendering; st = S.st; stage = S.stage; err = S.err; note = S.notice; nt = S.noticeT; p = S.post; view = S.view; live = !!S.live; lon = S.liveOn; if (!S.host.empty() && GetTickCount64() / 1000. - S.hostT < 60) { host = S.host; hp = S.hostP; } pick = S.pick; pm = S.pickMtl; pon = S.pickOn; mx = S.mix; gr = S.groups; mk = S.mk ? S.mk : std::make_shared<std::vector<HMask>>(); mku = S.mkUser; }
  static float zoom = 0, tz = 1; static ImVec2 pan{0, 0}; static bool cmp = false; static float wipe = .5f; static bool rgDraw = false; bool ch1 = false, vch = false; auto vs = views(r.get(), mk.get());
  if (aiui::g_on) { if (!g_dropFiles.empty()) { aiui::g_drop.swap(g_dropFiles); g_dropFiles.clear(); aiui::g_dropAt = g_dropPt; } int k = aiui::ui(busy || lon); if (!note.empty() && GetTickCount64() / 1000. - nt < 6) { ImVec2 z = ImGui::CalcTextSize(T(note.c_str())), v = vp->Size; ImVec2 q = {(v.x - z.x) / 2, v.y - em * 3.2f}; auto* fd = ImGui::GetForegroundDrawList(); fd->AddRectFilled({q.x - em, q.y - em * .5f}, {q.x + z.x + em, q.y + z.y + em * .5f}, IM_COL32(44, 48, 56, 240), 6); fd->AddText(q, IM_COL32(235, 238, 243, 255), T(note.c_str())); } ImGui::End(); return k; }
  // ---- 도구 막대
  upd::bar(em);
  if (busy) { if (primary("Finish Now")) g_finish = true; ImGui::SetItemTooltip("Denoises what has been rendered so far and finishes"); ImGui::SameLine(); if (ImGui::Button("Stop")) g_cancel = true; ImGui::SetItemTooltip("Stops the render. What has been rendered so far is denoised and shown as the final image.\nNothing is saved automatically and an animation stops here"); }
  else if (g_ctl) { static ULONGLONG sent = 0; bool wait = GetTickCount64() - sent < 1500; ImGui::BeginDisabled(wait); if (primary("Final Render")) { sent = GetTickCount64(); notice("Starting the final render"); AllowSetForegroundWindow(ASFW_ANY); PostMessageW(g_ctl, SGI_WM_CTL, CC_FINAL, 0); } ImGui::SetItemTooltip("Renders the 3ds Max scene in full quality with the settings in Render Setup");
    ImGui::SameLine(); if (lon) { ImGui::PushStyleColor(ImGuiCol_Button, {.24f, .42f, .15f, 1}); if (ImGui::Button("Real-time On")) { sent = GetTickCount64(); liveEnd(true); PostMessageW(g_ctl, SGI_WM_CTL, CC_STOP, 0); } ImGui::PopStyleColor(); ImGui::SetItemTooltip("Click to stop the real-time render"); } else { if (ImGui::Button("Real-time Off")) { sent = GetTickCount64(); PostMessageW(g_ctl, SGI_WM_CTL, CC_LIVE, 0); } ImGui::SetItemTooltip("Click to start the real-time render. It follows every change in the scene"); }
    ImGui::EndDisabled(); ImGui::SameLine(); ImGui::BeginDisabled(!r); if (ImGui::Button("Save...")) { g_tab = 3; g_selTab = true; } ImGui::SetItemTooltip(r ? "Saves the last final render" : "Run a final render first"); ImGui::EndDisabled(); }
  else { ImGui::BeginDisabled(!sc); if (primary("Render Again")) { auto s2 = sc; std::thread([s2] { std::string e; if (!runRender(s2, false, e, nullptr)) notice("Render failed: " + e); }).detach(); } ImGui::EndDisabled(); ImGui::SetItemTooltip("Renders the last received scene again with the current settings.\nIf you changed the scene, render from 3ds Max."); ImGui::SameLine(); ImGui::BeginDisabled(!r); if (ImGui::Button("Save...")) { g_tab = 3; g_selTab = true; } ImGui::EndDisabled(); }
  // 이전 렌더를 창에서 지운다(장면과 설정은 그대로 두고 그림·채널·오류만 비운다)
  ImGui::SameLine(); ImGui::BeginDisabled(busy || lon || (!r && cur.empty())); if (ImGui::Button("Clear Render")) { std::lock_guard<std::mutex> l(S.m); S.res.reset(); S.live.reset(); S.err.clear(); S.stage.clear(); S.pick.clear(); S.view = 0; S.disp.clear(); S.dw = S.dh = 0; S.dispId++; cmp = false; view = 0; } ImGui::EndDisabled(); ImGui::SetItemTooltip("Removes the previous render from this window. The scene and settings stay");
  ImGui::SameLine(); ImGui::PushStyleColor(ImGuiCol_Button, {.16f, .33f, .5f, 1}); ImGui::PushStyleColor(ImGuiCol_ButtonHovered, {.2f, .4f, .6f, 1}); if (ImGui::Button("AI Render")) { aiui::g_on = true; if (S.view) vch = true, view = 0; } ImGui::PopStyleColor(2); ImGui::SetItemTooltip("%s", ("Opens the node screen and continues from the final image with AI"));
  ImGui::SameLine(0, em); ImGui::SetNextItemWidth(em * 15); ImGui::BeginDisabled(!r || lon || busy); if (ImGui::BeginCombo("##view", live ? (busy ? "Rendering" : "Real-time") : vs[std::min(view, (int)vs.size() - 1)].name.c_str(), ImGuiComboFlags_HeightLarge)) { for (int i = 0; i < (int)vs.size(); i++) { ImGui::PushID(i); if (ImGui::Selectable(vs[i].name.c_str(), i == view)) { view = i; vch = true; } ImGui::PopID(); } ImGui::EndCombo(); } if (ImGui::IsItemHovered() && ImGui::GetIO().MouseWheel != 0) { view = ImClamp(view - (int)ImGui::GetIO().MouseWheel, 0, (int)vs.size() - 1); vch = true; } ImGui::EndDisabled();
  ImGui::SameLine(0, em); if (ImGui::Button("Fit")) zoom = 0; ImGui::SameLine(); if (ImGui::Button("100%")) { zoom = 1; pan = {0, 0}; } ImGui::SameLine();
  bool oOn; MaskObjs oObj; { std::lock_guard<std::mutex> l(g_only.m); oOn = g_only.on; oObj = g_only.v; } static bool byObj = false; auto setRg = [&](bool on, bool ob) { byObj = ob; g_regionOn = on; rgDraw = on && !ob; if (!rgDraw) memset(g_region, 0, 16); onlyMode(on && ob); if (on && !ob && cmp) cmp = false; };
  ImGui::BeginDisabled(busy); ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {1, ImGui::GetStyle().ItemSpacing.y}); const bool lit = g_regionOn; if (lit) ImGui::PushStyleColor(ImGuiCol_Button, {.24f, .42f, .15f, 1}); if (ImGui::Button(byObj ? "Selected Objects" : "Region")) setRg(!g_regionOn, byObj); ImGui::SetItemTooltip(byObj ? "Renders only the objects selected in 3ds Max. The rest keeps the current image, and a mask of the objects is added after the final render" : "Turn on, then drag over the image to render only that part");
  ImGui::SameLine(); if (ImGui::ArrowButton("##rgm", ImGuiDir_Down)) ImGui::OpenPopup("rgm"); if (lit) ImGui::PopStyleColor(); ImGui::PopStyleVar(); ImGui::SetItemTooltip("Choose what to render: a region or the selected objects");
  if (ImGui::BeginPopup("rgm")) { if (ImGui::MenuItem("Drag a Region", nullptr, g_regionOn && !byObj)) setRg(true, false); if (ImGui::MenuItem("Selected Objects", nullptr, g_regionOn && byObj, g_ctl != nullptr)) setRg(true, true); ImGui::Separator(); if (ImGui::MenuItem("Whole Image", nullptr, !g_regionOn)) setRg(false, byObj); ImGui::EndPopup(); } ImGui::EndDisabled(); ImGui::SameLine();
  ImGui::BeginDisabled(cur.empty()); if (!cmp) { if (ImGui::Button("Compare")) { upload(snap, cur.data(), cw, ch); cmp = true; } ImGui::SetItemTooltip("Keeps the current image on the left to compare with the changing image"); } else if (ImGui::Button("End Compare")) cmp = false; ImGui::EndDisabled(); ImGui::SameLine(); langBtn();
  char info[256] = ""; if (!host.empty() && !busy) strncpy_s(info, host.c_str(), _TRUNCATE); /* 3ds Max가 장면을 읽는 중 */ else if (busy || (lon && live)) { char nz[32] = ""; if (st.noise < 99.95f) snprintf(nz, sizeof nz, "  Noise %.1f%%", st.noise); snprintf(info, sizeof info, "%s  %d samples%s  %.1f s", stage.c_str(), st.spp, nz, st.seconds); } else if (!err.empty()) snprintf(info, sizeof info, "Error: %s", err.c_str()); else if (r && !live) snprintf(info, sizeof info, "%d x %d  %d samples  Noise %.1f%%  %.1f s", r->w, r->h, r->spp, r->noise, r->seconds); else snprintf(info, sizeof info, "Render from 3ds Max and the image appears here");
  strncpy_s(info, T(info), _TRUNCATE); float iw = ImGui::CalcTextSize(info).x; ImGui::SameLine(); float ax = ImGui::GetContentRegionAvail().x; if (ax > iw) ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ax - iw); ImGui::AlignTextToFramePadding(); if (!err.empty() && !busy) ImGui::TextColored({1, .5f, .42f, 1}, "%s", info); else ImGui::TextDisabled("%s", info);
  { ImVec2 a = ImGui::GetCursorScreenPos(); float w = ImGui::GetContentRegionAvail().x; ImGui::GetWindowDrawList()->AddRectFilled(a, {a.x + w, a.y + em * .2f}, IM_COL32(40, 44, 52, 255), 2); if (busy || !host.empty()) ImGui::GetWindowDrawList()->AddRectFilled(a, {a.x + w * (busy ? st.progress : hp), a.y + em * .2f}, kGreen, 2); ImGui::Dummy({w, em * .2f}); }
  // ---- 렌더 크기: AI 그림·영상 도구가 받는 비율 가운데 하나를 고르고 긴 변을 정하면 Render Setup의 크기도 바뀐다
  if (g_ctl && g_mw > 0 && g_mh > 0) { static const struct { const char* n; int a, b; } R[] = {{"1:1  Square", 1, 1}, {"16:9  Wide", 16, 9}, {"9:16  Vertical", 9, 16}, {"4:3", 4, 3}, {"3:4", 3, 4}, {"3:2", 3, 2}, {"2:3", 2, 3}, {"5:4", 5, 4}, {"4:5", 4, 5}, {"21:9  Cinema", 21, 9}, {"9:21", 9, 21}}; static const int LS[] = {1024, 1280, 1536, 1920, 2048, 2560, 3072, 3840, 4096, 5120, 7680, 8192}; static ULONGLONG at = 0; static int pw = 0, ph = 0;
    int W = g_mw, H = g_mh; if (pw && (GetTickCount64() - at < 3000) && (pw != W || ph != H)) { W = pw; H = ph; } else pw = 0; auto dim = [&](int i, int l, int& w, int& h) { int a = R[i].a, b = R[i].b, s = std::max(8, (int)(l * (double)std::min(a, b) / std::max(a, b) / 8 + .5) * 8); w = a >= b ? l : s; h = a >= b ? s : l; }; int cur2 = -1, L = std::max(W, H); for (int i = 0; i < 11; i++) { int w, h; dim(i, L, w, h); if (w == W && h == H) cur2 = i; } if (cur2 < 0) for (int i = 0; i < 11; i++) if (fabs(W / (double)H / (R[i].a / (double)R[i].b) - 1) < .004) cur2 = i;
    auto put = [&](int w, int h) { w = ImClamp(w, 16, 32767); h = ImClamp(h, 16, 32767); pw = w; ph = h; at = GetTickCount64(); PostMessageW(g_ctl, SGI_WM_CTL, CC_SIZE, ((LPARAM)w << 16) | h); };
    ImGui::BeginDisabled(busy); ImGui::AlignTextToFramePadding(); ImGui::TextDisabled("Aspect"); ImGui::SameLine(); ImGui::SetNextItemWidth(em * 8.5f); if (ImGui::BeginCombo("##asp", cur2 >= 0 ? R[cur2].n : "Custom", ImGuiComboFlags_HeightLarge)) { for (int i = 0; i < 11; i++) if (ImGui::Selectable(R[i].n, i == cur2)) { int w, h; dim(i, L, w, h); put(w, h); } ImGui::EndCombo(); } ImGui::SetItemTooltip("Aspect ratios that AI image and video tools accept");
    ImGui::SameLine(0, em); ImGui::TextDisabled("Longest Side"); ImGui::SameLine(); ImGui::SetNextItemWidth(em * 6.5f); char lb[32]; snprintf(lb, sizeof lb, "%d px", L); auto setL = [&](int l) { l = ImClamp(l, 64, 16384); int w, h; if (cur2 >= 0) dim(cur2, l, w, h); else { w = W >= H ? l : (int)(l * (double)W / H + .5); h = W >= H ? (int)(l * (double)H / W + .5) : l; } put(w, h); };
    if (ImGui::BeginCombo("##lon", lb, ImGuiComboFlags_HeightLarge)) { static int ty = 0; if (ImGui::IsWindowAppearing()) ty = L; ImGui::SetNextItemWidth(em * 6); if (ImGui::InputInt("##ty", &ty, 0, 0, ImGuiInputTextFlags_EnterReturnsTrue)) { setL(ty); ImGui::CloseCurrentPopup(); } ImGui::SetItemTooltip("Type a size and press Enter"); ImGui::Separator(); for (int l : LS) { char t[32]; snprintf(t, sizeof t, "%d px", l); if (ImGui::Selectable(t, l == L)) setL(l); } ImGui::EndCombo(); } ImGui::SetItemTooltip("The longest side of the render. The other side follows the aspect ratio");
    ImGui::EndDisabled(); ImGui::SameLine(0, em); ImGui::Text("%d x %d", W, H); ImGui::SetItemTooltip("Also set in the 3ds Max Render Setup window"); ImGui::SameLine(0, em * 1.5f); ImGui::TextDisabled("Real-time Size"); ImGui::SameLine(); ImGui::SetNextItemWidth(em * 8); static const int LQ[] = {640, 960, 1280, 1920, 0}; static const char* LN[] = {"640 px (fastest)", "960 px", "1280 px", "1920 px", "Full size"}; int li = 2; for (int i = 0; i < 5; i++) if (LQ[i] == C.liveSide) li = i; if (ImGui::Combo("##ls", &li, LN, 5)) C.liveSide = LQ[li]; ImGui::SetItemTooltip("Largest size while rendering in real time. The final render always uses the full size"); }
  // ---- 그림
  float side = ImClamp(ImGui::GetContentRegionAvail().x * .27f, em * 19, em * 26); ImGui::PushStyleColor(ImGuiCol_ChildBg, {.067f, .071f, .082f, 1}); ImGui::BeginChild("img", {ImGui::GetContentRegionAvail().x - side - em * .6f, 0}, 0, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
  ImVec2 o = ImGui::GetCursorScreenPos(), a = ImGui::GetContentRegionAvail(); ImGui::InvisibleButton("cv", {std::max(a.x, 1.f), std::max(a.y, 1.f)}, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonMiddle | ImGuiButtonFlags_MouseButtonRight); bool hov = ImGui::IsItemHovered(); ImDrawList* d = ImGui::GetWindowDrawList(); ImGuiIO& io = ImGui::GetIO();
  if (img.v) {
    float fit = std::min(a.x / img.w, a.y / img.h); if (zoom <= 0) { tz = std::min(fit, 1.f * std::max(1.f, fit)); pan = {0, 0}; } else tz = zoom; ImVec2 c = {o.x + a.x / 2 + pan.x, o.y + a.y / 2 + pan.y};
    if (hov && io.MouseWheel != 0) { float nz = ImClamp(tz * powf(1.2f, io.MouseWheel), .05f, 32.f); ImVec2 q = {(io.MousePos.x - c.x) / tz, (io.MousePos.y - c.y) / tz}; pan = {pan.x + q.x * (tz - nz), pan.y + q.y * (tz - nz)}; zoom = tz = nz; c = {o.x + a.x / 2 + pan.x, o.y + a.y / 2 + pan.y}; }
    ImVec2 A = {floorf(c.x - img.w * tz / 2), floorf(c.y - img.h * tz / 2)}, B = {A.x + img.w * tz, A.y + img.h * tz}; d->PushClipRect(o, {o.x + a.x, o.y + a.y}, true); ImGuiPlatformIO& pio = ImGui::GetPlatformIO(); if (tz >= 2 && pio.DrawCallback_SetSamplerNearest) d->AddCallback(pio.DrawCallback_SetSamplerNearest, nullptr); d->AddImage((ImTextureID)(intptr_t)img.v, A, B);
    if (cmp && snap.v) { float x = A.x + (B.x - A.x) * wipe; d->AddImage((ImTextureID)(intptr_t)snap.v, A, {x, B.y}, {0, 0}, {wipe, 1}); d->AddLine({x, A.y}, {x, B.y}, IM_COL32(255, 255, 255, 220), 2); d->AddText({A.x + em * .6f, A.y + em * .4f}, IM_COL32(255, 255, 255, 220), T("Before")); d->AddText({x + em * .6f, A.y + em * .4f}, IM_COL32(255, 255, 255, 220), T("Current")); }
    if (tz >= 2 && pio.DrawCallback_SetSamplerLinear) d->AddCallback(pio.DrawCallback_SetSamplerLinear, nullptr); float mx = (io.MousePos.x - A.x) / (B.x - A.x), my = (io.MousePos.y - A.y) / (B.y - A.y); bool in = hov && mx >= 0 && my >= 0 && mx < 1 && my < 1; static bool wd = false, rd = false; static ImVec2 r0;
    if (g_regionOn && !byObj) { if (rgDraw && hov && !busy && ImGui::IsMouseClicked(0)) { rd = true; r0 = {ImSaturate(mx), ImSaturate(my)}; } if (rd) { float x = ImSaturate(mx), y = ImSaturate(my); g_region[0] = std::min(r0.x, x); g_region[1] = std::min(r0.y, y); g_region[2] = std::max(r0.x, x); g_region[3] = std::max(r0.y, y); if (!ImGui::IsMouseDown(0)) rd = false; }
      if (g_region[2] > g_region[0] && g_region[3] > g_region[1]) { int fw = g_mw > 0 ? (int)g_mw : img.w, fh = g_mh > 0 ? (int)g_mh : img.h, R[4] = {(int)(g_region[0] * fw), (int)(g_region[1] * fh), (int)ceilf(g_region[2] * fw), (int)ceilf(g_region[3] * fh)}, q[4]; regionPx(R, fw, fh, img.w, img.h, q); d->AddRect({A.x + q[0] * tz - 1, A.y + q[1] * tz - 1}, {A.x + q[2] * tz + 1, A.y + q[3] * tz + 1}, IM_COL32(255, 180, 60, 255), 0.0f, 2.0f); } } // 테두리는 계산한 화소의 바로 바깥에 그린다
    else if (cmp && hov && ImGui::IsMouseClicked(0)) wd = true; if (wd) { wipe = ImSaturate(mx); if (!ImGui::IsMouseDown(0)) wd = false; }
    if ((ImGui::IsItemActive() && (ImGui::IsMouseDragging(2, 0) || ImGui::IsMouseDragging(1, 0) || (ImGui::IsMouseDragging(0, 4) && !wd && !rd)))) { pan.x += io.MouseDelta.x; pan.y += io.MouseDelta.y; if (zoom <= 0) zoom = tz; }
    if (in && !live && r && r->w == img.w) { int X = (int)(mx * r->w), Y = (int)(my * r->h); size_t q = (size_t)Y * r->w + X; auto nm = [&](int i) { return i >= 0 && i < (int)r->names.size() ? r->names[i] : std::string("-"); }; std::string on = "-", mn = "-"; uint32_t oi = r->obj.empty() ? 0 : r->obj[q].id[0], mi = r->mtl.empty() ? 0 : r->mtl[q].id[0]; if (oi) for (auto& z : r->objIds) if ((uint32_t)z.first == oi) { on = nm(z.second); break; } if (mi && mi - 1 < r->mtlName.size()) mn = nm(r->mtlName[mi - 1]);
      char t[512]; const float* f = &r->beauty.d[q * 3]; snprintf(t, sizeof t, "(%d, %d)  R %.3f  G %.3f  B %.3f   Object: %s   Material: %s   %d%%", X, Y, f[0], f[1], f[2], on.c_str(), mn.c_str(), (int)(tz * 100 + .5f)); strncpy_s(t, T(t), _TRUNCATE); ImVec2 ts = ImGui::CalcTextSize(t); ImVec2 tp = {o.x + em * .6f, o.y + a.y - ts.y - em * .6f}; d->AddRectFilled({tp.x - em * .4f, tp.y - em * .25f}, {tp.x + ts.x + em * .4f, tp.y + ts.y + em * .25f}, IM_COL32(16, 18, 22, 215), 5); d->AddText(tp, IM_COL32(225, 230, 238, 255), t);
      if (pon && ImGui::IsMouseReleased(0) && !ImGui::IsMouseDragPastThreshold(0, 4) && ImGui::IsItemDeactivated()) { uint32_t i = pm ? mi : oi; if (i) { std::lock_guard<std::mutex> l(S.m); if (!S.pick.erase(i)) S.pick.insert(i); ch1 = true; } } }
    d->PopClipRect();
  } else { const char* t = T(g_ctl ? "Click Real-time, or press Render in 3ds Max, to start" : "Set the 3ds Max renderer to BLACK BOX RENDER and press Render"); ImVec2 ts = ImGui::CalcTextSize(t); d->AddText({o.x + (a.x - ts.x) / 2, o.y + (a.y - ts.y) / 2}, IM_COL32(140, 150, 165, 255), t); }
  if (oOn && g_regionOn) { std::string t = T(oObj.empty() ? "Select objects in 3ds Max" : "Selected objects only:"); if (!oObj.empty()) t += " " + onlyName(oObj); ImVec2 ts = ImGui::CalcTextSize(t.c_str()), tp = {o.x + em * .8f, o.y + em * .6f}; d->AddRectFilled({tp.x - em * .4f, tp.y - em * .25f}, {tp.x + ts.x + em * .4f, tp.y + ts.y + em * .25f}, IM_COL32(16, 18, 22, 215), 5); d->AddText(tp, oObj.empty() ? IM_COL32(255, 180, 60, 255) : kGreenHi, t.c_str()); }
  if (!note.empty() && GetTickCount64() / 1000. - nt < 6) { ImVec2 ts = ImGui::CalcTextSize(note.c_str(), nullptr, false, a.x * .8f); ImVec2 tp = {o.x + (a.x - ts.x) / 2, o.y + em}; d->AddRectFilled({tp.x - em, tp.y - em * .5f}, {tp.x + ts.x + em, tp.y + ts.y + em * .5f}, IM_COL32(40, 70, 28, 240), 7); d->AddText(nullptr, 0, tp, IM_COL32_WHITE, note.c_str(), nullptr, a.x * .8f); }
  ImGui::EndChild(); ImGui::PopStyleColor(); ImGui::SameLine(0, em * .6f);
  // ---- 오른쪽 판
  ImGui::BeginChild("side", {0, 0}); if (ImGui::BeginTabBar("tabs")) {
    auto tab = [&](const char* n, int i) { bool b = ImGui::BeginTabItem(n, nullptr, g_selTab && g_tab == i ? ImGuiTabItemFlags_SetSelected : 0); if (b && g_selTab && g_tab == i) g_selTab = false; return b; };
    if (tab("Post", 0)) { ImGui::BeginChild("t0");
      { float h[3][256]; { std::lock_guard<std::mutex> l(S.m); memcpy(h, S.hist, sizeof h); } ImVec2 q = ImGui::GetCursorScreenPos(); float w = ImGui::GetContentRegionAvail().x, hh = em * 4.6f; auto* dl = ImGui::GetWindowDrawList(); dl->AddRectFilled(q, {q.x + w, q.y + hh}, IM_COL32(18, 20, 24, 255), 5); const ImU32 cc[3] = {IM_COL32(230, 80, 70, 120), IM_COL32(80, 200, 100, 120), IM_COL32(80, 130, 250, 130)}; for (int c = 0; c < 3; c++) for (int i = 0; i < 255; i++) dl->AddLine({q.x + w * (i + .5f) / 256, q.y + hh}, {q.x + w * (i + .5f) / 256, q.y + hh - (hh - 3) * h[c][i]}, cc[c], w / 256 + .6f); ImGui::Dummy({w, hh}); }
      static auto bi = builtins(); if (ImGui::Button("Presets", {ImGui::GetContentRegionAvail().x * .5f - em * .25f, 0})) ImGui::OpenPopup("pre"); if (ImGui::BeginPopup("pre")) {
        auto set = [&](SgPost q) { memcpy(q.lightMul, p.lightMul, sizeof q.lightMul); memcpy(q.lightTint, p.lightTint, sizeof q.lightTint); q.dnMode = p.dnMode; q.dnAmount = p.dnAmount; q.dnChannels = p.dnChannels; q.dnPreview = p.dnPreview; p = q; ch1 = true; }; for (auto& b : bi) if (ImGui::MenuItem(b.first.c_str())) set(b.second); ImGui::Separator(); WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW((dataDir() + L"\\presets\\*.bbpost").c_str(), &fd); if (h != INVALID_HANDLE_VALUE) { do { std::wstring f = fd.cFileName; if (ImGui::MenuItem(w2u(f.substr(0, f.size() - 7)).c_str())) { SgPost q; if (loadBin(dataDir() + L"\\presets\\" + f, q)) set(q); } } while (FindNextFileW(h, &fd)); FindClose(h); }
        if (ImGui::MenuItem("Save Current as Preset...")) { std::wstring f = fileDlg(true, L"BLACK BOX RENDER post preset\0*.bbpost;*.skypost\0", L"bbpost", (dataDir() + L"\\presets\\New Preset.bbpost").c_str()); if (!f.empty()) { if (saveBin(f, p)) notice("Preset saved"); else notice("Could not save the preset"); } } if (ImGui::MenuItem("Load Preset...")) { std::wstring f = fileDlg(false, L"BLACK BOX RENDER post preset\0*.bbpost;*.skypost\0", L"bbpost", nullptr); SgPost q; sgDefault(q); if (!f.empty()) { if (loadBin(f, q)) set(q); else notice("Cannot read the preset file"); } } ImGui::EndPopup(); }
      ImGui::SameLine(0, em * .5f); if (ImGui::Button("Reset All", {-FLT_MIN, 0})) { SgPost q; sgDefault(q); memcpy(q.lightMul, p.lightMul, sizeof q.lightMul); memcpy(q.lightTint, p.lightTint, sizeof q.lightTint); p = q; ch1 = true; }
      sect("Exposure and Tone"); ch1 |= slid("Exposure (EV)", p.exposure, -6, 6, 0); const char* tm[] = {"None", "Highlight Compress", "ACES", "AgX", "Filmic"}; ImGui::AlignTextToFramePadding(); ImGui::TextUnformatted("Tone Mapping"); ImGui::SameLine(ImGui::GetContentRegionAvail().x * .36f); ImGui::SetNextItemWidth(-FLT_MIN); ch1 |= ImGui::Combo("##tm", &p.toneMap, tm, 5); ch1 |= lutUi(p);
      ImGui::BeginDisabled(p.toneMap != 1); ch1 |= slid("Highlight Compress", p.highlight, 1, 20, 1.25f, "%.2f", "Keeps bright areas such as windows from burning out"); ImGui::EndDisabled(); ch1 |= slid("Contrast", p.contrast, .5f, 2, 1); ch1 |= slid("Brightness", p.brightness, -.5f, .5f, 0); ch1 |= slid("Gamma", p.gamma, .5f, 2, 1); ch1 |= slid("Lift Shadows", p.shadows, -1, 1, 0); ch1 |= slid("Whites", p.whites, -1, 1, 0); ch1 |= slid("Blacks", p.blacks, -1, 1, 0); ch1 |= slid("Film Highlights", p.filmicHi, 0, 1, 0); ch1 |= slid("Film Shadows", p.filmicLo, 0, 1, 0); bool ce = p.useCamExposure; if (ImGui::Checkbox("Use Camera Exposure", &ce)) { p.useCamExposure = ce; ch1 = true; }
      sect("Denoise"); ch1 |= denoiseUi(p);
      sect("Color"); ch1 |= slid("White Balance (K)", p.whiteK, 2000, 12000, 6500, "%.0f"); ch1 |= slid("Green-Magenta", p.tintGM, -1, 1, 0); ch1 |= slid("Saturation", p.saturation, -1, 1, 0); ch1 |= slid("Vibrance", p.vibrance, -1, 1, 0);
      if (ImGui::TreeNode("Color Balance")) { auto col = [&](const char* n, float* v, float d) { ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * .6f); ch1 |= ImGui::DragFloat3(n, v, .004f, -1, 3, "%.2f"); if (rReset()) { v[0] = v[1] = v[2] = d; ch1 = true; } }; col("Shadows", p.lift, 0); col("Midtones", p.gammaC, 1); col("Highlights", p.gain, 1); if (ImGui::SmallButton("Reset")) { for (int i = 0; i < 3; i++) { p.lift[i] = 0; p.gammaC[i] = p.gain[i] = 1; } ch1 = true; } ImGui::TreePop(); }
      if (ImGui::TreeNode("Curves")) { ch1 |= curveUi(p); ImGui::TreePop(); }
      sect("Lens Effects"); ch1 |= slid("Bloom", p.bloom, 0, 2, 0); ch1 |= slid("Bloom Size", p.bloomSize, 0, 1, .35f); if (p.glare > 1) { p.glare = 1; ch1 = true; } /* 예전 장면과 프리셋에는 2까지 있다 */ ch1 |= slid("Glare", p.glare, 0, 1, 0); ch1 |= slid("Threshold", p.bloomThresh, .2f, 10, 1, "%.1f", "Only areas brighter than this will glow"); if (p.glare > 0) { float n = (float)p.glareRays; if (slid("Rays", n, 2, 16, 6, "%.0f")) { p.glareRays = (int)(n + .5f); ch1 = true; } ch1 |= slid("Ray Angle", p.glareAngle, 0, 90, 0, "%.0f"); } ch1 |= slid("Vignette", p.vignette, 0, 1, 0); ch1 |= slid("Chromatic Aberr.", p.chroma, 0, 1, 0);
      sect("Finishing"); ch1 |= slid("Sharpen", p.sharpen, 0, 2, 0); if (p.sharpen > 0) ch1 |= slid("Sharpen Radius", p.sharpRadius, .3f, 3, .5f); ch1 |= slid("Film Grain", p.grain, 0, 1, 0);
      ImGui::Dummy({1, em}); ImGui::EndChild(); ImGui::EndTabItem(); }
    if (tab("Lights", 1)) { ImGui::BeginChild("t1"); chM |= lightsUi(mx, gr, live || lon); ImGui::EndChild(); ImGui::EndTabItem(); }
    if (tab("Channels", 2)) { ImGui::BeginChild("t2"); sect("View"); if (r) for (int i = 0; i < (int)vs.size(); i++) { ImGui::PushID(i); if (ImGui::Selectable(vs[i].name.c_str(), i == view)) { view = i; vch = true; } ImGui::PopID(); } else ImGui::TextDisabled("No render result yet");
      ImGui::EndChild(); ImGui::EndTabItem(); }
    if (tab("Masks", 5)) { ImGui::BeginChild("t5");
      int vm = view >= 0 && view < (int)vs.size() && vs[view].kind == 6 ? vs[view].idx : -1, want = -1; bool c1 = false; chK |= masksUi(mx, r, sc, *mk, mku, busy, vm, want, pon, pm, pick, c1); if (c1) { std::lock_guard<std::mutex> l(S.m); S.pickOn = pon; S.pickMtl = pm; S.pick = pick; ch1 = true; }
      if (want != -1) { view = 0; for (int i = 0; i < (int)vs.size(); i++) if (vs[i].kind == 6 && vs[i].idx == want) view = i; vch = true; }
      ImGui::EndChild(); ImGui::EndTabItem(); }
    if (tab("Save", 3)) { ImGui::BeginChild("t3"); sect("File Formats"); ImGui::Checkbox("PNG images", &C.png); ImGui::SetItemTooltip("Saves the final image, channels and masks as separate PNG files"); ImGui::Checkbox("One PSD file (all layers)", &C.psd); ImGui::Checkbox("EXR (raw values before post)", &C.exr); ImGui::Checkbox("Save as 16-bit", &C.b16); sect("Automatic Masks"); ImGui::Checkbox("One mask per material", &C.mm); ImGui::Checkbox("One mask per object", &C.om); { float v = (float)C.maxMasks; if (slid("Max count", v, 4, 200, 48, "%.0f")) C.maxMasks = (int)(v + .5f); } ImGui::Spacing(); static std::atomic<bool> sv{false}; ImGui::BeginDisabled(!r || sv || !(C.png || C.psd || C.exr));
      auto go = [&](bool el) { std::wstring f = fileDlg(true, L"File name (formats follow the options)\0*.*\0", nullptr, L"render"); if (f.empty()) return; size_t s = f.find_last_of(L"\\/"); SaveOptions so; so.dir = f.substr(0, s); so.base = f.substr(s + 1); size_t e = so.base.find_last_of(L'.'); if (e != std::wstring::npos && e > 0) { std::wstring x = so.base.substr(e); if (x == L".png" || x == L".psd" || x == L".exr") so.base.resize(e); } strncpy_s(C.lastDir, w2u(so.dir).c_str(), _TRUNCATE); so.png = el ? C.png : true; so.psd = el && C.psd; so.exr = el && C.exr; so.bit16 = C.b16; so.mtlMasks = C.mm; so.objMasks = C.om; so.maxMasks = C.maxMasks; so.elements = el; sv = true; auto rr = r; SgPost pp = p; std::thread([=] { std::string m; notice("Saving..."); doSave(rr, pp, so, m, true); notice(m); sv = false; }).detach(); };
      if (primary(sv ? "Saving..." : "Save All...", {-FLT_MIN, em * 2.2f})) go(true); if (ImGui::Button("Final Image Only (PNG)...", {-FLT_MIN, 0})) go(false); ImGui::EndDisabled(); if (C.lastDir[0] && ImGui::Button("Open Save Folder", {-FLT_MIN, 0})) ShellExecuteW(g_wnd, L"open", u2w(C.lastDir).c_str(), nullptr, nullptr, SW_SHOWNORMAL); ImGui::EndChild(); ImGui::EndTabItem(); }
    if (tab("Settings", 4)) { ImGui::BeginChild("t4"); if (g_ctl) { sect("Final Render"); ImGui::TextWrapped("Noise limit, supersampling, bounces and exposure are in the 3ds Max Render Setup window, Renderer tab."); } else if (sc && !busy) { auto& s = sc->set; sect("For Render Again"); slid("Target Noise (%)", s.noiseLimit, 1, 30, 15, "%.0f", "Lower is cleaner but slower"); int ss = s.superSample - 1; const char* sn[] = {"1x (quick check)", "2x, then reduce to 50%", "3x (very fine patterns)"}; if (ImGui::Combo("Supersampling", &ss, sn, 3)) s.superSample = ss + 1; { float v = log2f((float)std::max(16, s.maxSpp)); float v0 = v; char f[32]; snprintf(f, sizeof f, "%d", s.maxSpp); if (slid("Max Samples", v, 4, 13, 9, f) && v != v0) s.maxSpp = (int)(powf(2, v) + .5f); } }
      sect("Window"); ImGui::Checkbox("Show window when rendering starts", &C.autoShow); if (ImGui::Checkbox("Always on top", &C.onTop)) SetWindowPos(g_wnd, C.onTop ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE); upd::settings(); sect("Help"); { auto help = [](const wchar_t* f) { wchar_t x[MAX_PATH]; GetModuleFileNameW(nullptr, x, MAX_PATH); std::wstring d(x); d = d.substr(0, d.find_last_of(L"\\/")); d = d.substr(0, d.find_last_of(L"\\/") + 1) + f; ShellExecuteW(g_wnd, L"open", d.c_str(), nullptr, nullptr, SW_SHOWNORMAL); };
        if (ImGui::Button("User Guide (English)", ImVec2(-FLT_MIN, 0))) help(L"guide.html"); if (ImGui::Button("User Guide (Korean)", ImVec2(-FLT_MIN, 0))) help(L"guide_ko.html"); } upd::about(em); sect("Log"); std::deque<std::string> lg; { std::lock_guard<std::mutex> l(S.m); lg = S.log; } for (auto& s : lg) ImGui::TextWrapped("%s", s.c_str()); ImGui::EndChild(); ImGui::EndTabItem(); }
    ImGui::EndTabBar(); } ImGui::EndChild(); ImGui::End();
  if (chK) { { std::lock_guard<std::mutex> l(S.m); S.mix.masks = mx.masks; maskSyncL(); } dirty(); }
  if (chM) { { std::lock_guard<std::mutex> l(S.m); mx.masks = S.mix.masks; S.mix = mx; } g_mixVer++; dirty(); }
  if (ch1 || vch) { { std::lock_guard<std::mutex> l(S.m); if (memcmp(&S.post, &p, sizeof p)) S.post = p; if (vch) { S.view = view; S.live.reset(); } } dirty(); } (void)snapId; return busy || lon ? 2 : 0;
}

int WINAPI wWinMain(HINSTANCE hi, HINSTANCE, LPWSTR, int) {
  { PROCESS_POWER_THROTTLING_STATE q{PROCESS_POWER_THROTTLING_CURRENT_VERSION, PROCESS_POWER_THROTTLING_EXECUTION_SPEED, 0}; SetProcessInformation(GetCurrentProcess(), ProcessPowerThrottling, &q, sizeof q); }   // 렌더 중에 다른 창으로 옮겨 가도 Windows가 이 프로그램을 절전 코어로만 돌리지 않게 한다
  int ac = 0; LPWSTR* av = CommandLineToArgvW(GetCommandLineW(), &ac); std::wstring file; bool hidden = false; g_pipe = L"\\\\.\\pipe\\SkyGI_solo";
  for (int i = 1; i < ac; i++) { std::wstring a = av[i]; if (a == L"--parent" && i + 1 < ac) { DWORD pid = wcstoul(av[++i], nullptr, 10); wchar_t b[64]; swprintf_s(b, SGI_PIPE_FMT, pid); g_pipe = b; g_parent = OpenProcess(SYNCHRONIZE, FALSE, pid); hidden = true; } else if (a == L"--owner" && i + 1 < ac) { g_owner = (HWND)(uintptr_t)wcstoull(av[++i], nullptr, 10); if (!IsWindow(g_owner)) g_owner = nullptr; } else if (a == L"--ctl" && i + 1 < ac) { g_ctl = (HWND)(uintptr_t)wcstoull(av[++i], nullptr, 10); if (!IsWindow(g_ctl)) g_ctl = nullptr; } else if (a == L"--warm") { std::string n; CoInitializeEx(nullptr, COINIT_MULTITHREADED); g_eng.pick(0, n); try { sgWarmGpu(); } catch (...) {} TerminateProcess(GetCurrentProcess(), 0); } /* 설치할 때 GPU 커널을 미리 준비한다 */ else file = a; }
  HANDLE mx = CreateMutexW(nullptr, TRUE, (L"Local\\" + g_pipe.substr(9)).c_str()); if (GetLastError() == ERROR_ALREADY_EXISTS && g_parent) return 0; (void)mx;
  g_logSink = [](const char* s) { std::lock_guard<std::mutex> l(S.m); S.log.push_front(s); if (S.log.size() > 200) S.log.pop_back(); static std::ofstream f((dataDir() + L"\\blackbox.log").c_str(), std::ios::trunc); f << s << std::endl; };
  lang::load(); sgDefault(S.post); loadBin(dataDir() + L"\\post2.bin", S.post); loadBin(dataDir() + L"\\config.bin", C); loadBin(dataDir() + L"\\update.bin", upd::K); CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  for (int i = 0; i < 8; i++) { S.post.lightMul[i] = 1; for (float& f : S.post.lightTint[i]) f = 1; }
  ImGui_ImplWin32_EnableDpiAwareness(); float k = ImGui_ImplWin32_GetDpiScaleForMonitor(MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY)); WNDCLASSEXW wc{sizeof wc, CS_CLASSDC, wndProc, 0, 0, hi, LoadIconW(hi, MAKEINTRESOURCEW(1)), LoadCursorW(nullptr, IDC_ARROW), nullptr, nullptr, L"SkyGI_Window", LoadIconW(hi, MAKEINTRESOURCEW(1))}; RegisterClassExW(&wc);
  g_wnd = CreateWindowExW(WS_EX_APPWINDOW, wc.lpszClassName, L"BLACK BOX RENDER Render Window", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, (int)(1440 * k), (int)(860 * k), g_owner, nullptr, hi, nullptr); if (!g_wnd) g_wnd = CreateWindowExW(WS_EX_APPWINDOW, wc.lpszClassName, L"BLACK BOX RENDER Render Window", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, (int)(1440 * k), (int)(860 * k), nullptr, nullptr, hi, nullptr);
  if (g_owner) { DWORD t = GetWindowThreadProcessId(g_owner, nullptr); AttachThreadInput(GetCurrentThreadId(), t, FALSE); } // 소유자를 정하면 입력 줄이 하나로 묶여서 3ds Max가 바쁠 때 이 창도 멈춘다. 순서만 남기고 입력은 떼어 놓는다
  if (g_parent) std::thread([] { WaitForSingleObject(g_parent, INFINITE); g_quit = true; g_cancel = true; g_cv.notify_all(); wake(); Sleep(1500); TerminateProcess(GetCurrentProcess(), 0); }).detach(); // 3ds Max가 꺼지면(멈춰서 꺼져도) 창도 닫는다
  BOOL dk = TRUE; DwmSetWindowAttribute(g_wnd, 20, &dk, sizeof dk);
  std::thread(pipeThread).detach(); std::thread(postThread).detach(); std::thread([] { std::string n; g_eng.pick(0, n); g_prevEng.pick(0, n); if (!n.empty()) notice(n); }).detach();
  if (!mkDev(g_wnd)) { lang::box(g_wnd, L"Cannot start Direct3D 11.", L"BLACK BOX RENDER", MB_ICONERROR); return 1; } if (!hidden) { ShowWindow(g_wnd, SW_SHOWDEFAULT); UpdateWindow(g_wnd); } if (C.onTop) SetWindowPos(g_wnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
  IMGUI_CHECKVERSION(); ImGui::CreateContext(); ImGuiIO& io = ImGui::GetIO(); io.IniFilename = nullptr; io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard; style(k); wchar_t wd[MAX_PATH]; GetWindowsDirectoryW(wd, MAX_PATH); std::string ft = w2u(std::wstring(wd) + L"\\Fonts\\malgun.ttf"); if (GetFileAttributesW(u2w(ft).c_str()) != INVALID_FILE_ATTRIBUTES) io.Fonts->AddFontFromFileTTF(ft.c_str(), 16.f); else io.Fonts->AddFontDefault();
  ImGui_ImplWin32_Init(g_wnd); ImGui_ImplDX11_Init(g_dev, g_ctx);
  if (upd::K.on) upd::check(); // 새 버전이 있는지 뒤에서 한 번 물어본다(update_ui.h)
  if (!file.empty()) std::thread([file] { std::ifstream f(file.c_str(), std::ios::binary); std::vector<uint8_t> d((std::istreambuf_iterator<char>(f)), {}); auto s = std::make_shared<HScene>(); std::string e; if (!s->load(d.data(), d.size(), nullptr)) notice("Cannot open the file: " + s->error); else if (!runRender(s, false, e, nullptr)) notice("Render failed: " + e); }).detach();
  Tex img, snap; uint64_t shown = 0, sid = 0; std::vector<uint8_t> cur; int cw = 0, ch = 0, frames = 3; UINT bw = 0, bh = 0; float dpi = k; ULONGLONG tc = GetTickCount64();
  while (!g_quit) {
    if (frames <= 0) MsgWaitForMultipleObjects(0, nullptr, FALSE, 250, QS_ALLINPUT); bool any = false; MSG m; while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); any = true; if (m.message == WM_QUIT) g_quit = true; }
    if (any) frames = 3; if (GetTickCount64() - tc > 1000) { tc = GetTickCount64(); frames = std::max(frames, 1); if (g_parent && WaitForSingleObject(g_parent, 0) != WAIT_TIMEOUT) break; }
    if (!IsWindowVisible(g_wnd) || IsIconic(g_wnd)) { frames = 0; continue; } if (frames-- <= 0) continue;
    { std::lock_guard<std::mutex> l(S.m); if (S.dispId != shown && S.dw) { shown = S.dispId; cur = S.disp; cw = S.dw; ch = S.dh; frames = 2; } else if (S.dispId != shown) { shown = S.dispId; cur.clear(); cw = ch = 0; img.rel(); snap.rel(); frames = 2; goto same; } else goto same; } upload(img, cur.data(), cw, ch); same:
    if (g_rw && g_rh && (g_rw != bw || g_rh != bh)) { if (g_rtv) { g_rtv->Release(); g_rtv = nullptr; } g_sc->ResizeBuffers(0, g_rw, g_rh, DXGI_FORMAT_UNKNOWN, 0); bw = g_rw; bh = g_rh; mkRtv(); }
    float nk = ImGui_ImplWin32_GetDpiScaleForHwnd(g_wnd); if (nk != dpi) style(dpi = nk);
    ImGui_ImplDX11_NewFrame(); ImGui_ImplWin32_NewFrame(); if (g_tn > 0) { g_tn--; io.AddMousePosEvent(g_tp.x, g_tp.y); } ImGui::NewFrame(); langFrame(); if (uiMain(img, snap, sid, cur, cw, ch)) frames = std::max(frames, 1); if (ImGui::IsAnyItemActive()) frames = 2; ImGui::Render(); const float bg[4] = {.098f, .106f, .122f, 1}; g_ctx->OMSetRenderTargets(1, &g_rtv, nullptr); g_ctx->ClearRenderTargetView(g_rtv, bg); ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData()); g_sc->Present(1, 0);
  }
  g_quit = true; g_cancel = true; g_cv.notify_all(); saveCfg(); Sleep(50); TerminateProcess(GetCurrentProcess(), 0); return 0; // 계산 스레드를 기다리지 않고 끝낸다
}
