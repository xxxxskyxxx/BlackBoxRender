// 렌더 창의 마스크 레이어: 목록, 3ds Max 선택과 연결, 그림자·반사·굴절 계산. main.cpp 안에서 한 번만 넣는다
#pragma once
static const std::vector<HMask>& maskList() { static const std::vector<HMask> e; return S.mk ? *S.mk : e; } // S.m을 잡고 부른다
// 레이어를 지금 결과와 장면에 맞춘다. 물체가 그대로면 계산해 둔 그림을 이어 쓴다. S.m을 잡고 부른다
static void maskSyncL() {
  auto v = std::make_shared<std::vector<HMask>>(); if (S.res && S.scene) { for (auto& l : S.mix.masks) v->push_back(resolveMask(*S.scene, l)); S.mkUser = (int)v->size(); for (auto& m : S.res->masks) v->push_back(m);
    if (S.mk && S.mkUid == S.res->uid) for (auto& m : *v) for (auto& o : *S.mk) if (m.sameWho(o)) for (int k = 0; k < 3; k++) if (!m.img[k]) m.img[k] = o.img[k]; S.mkUid = S.res->uid; } else S.mkUser = 0;
  S.mk = v; }
static void maskSync() { { std::lock_guard<std::mutex> l(S.m); maskSyncL(); } dirty(); }
static bool maskPending() { std::lock_guard<std::mutex> l(S.m); for (auto& m : maskList()) if (m.pending()) return true; return false; }
// 아직 없는 그림자·반사·굴절을 계산한다. g_one을 잡고 부른다. 계산하는 동안 목록이 바뀌어도 물체가 같은 것은 살린다
static bool maskCompute(std::shared_ptr<RenderResult> r, const RenderCallbacks& cb, bool loaded, std::string& err) {
  std::vector<HMask> v; std::shared_ptr<HScene> sc; { std::lock_guard<std::mutex> l(S.m); if (S.res != r) { err = "The render has changed"; return false; } v = maskList(); sc = S.scene; } if (!sc) { err = "No render result yet"; return false; }
  bool ok = g_eng.masks(*sc, *r, v, cb, loaded, err);
  { std::lock_guard<std::mutex> l(S.m); if (S.res == r && S.mk) { auto n = std::make_shared<std::vector<HMask>>(*S.mk); for (auto& m : *n) for (auto& o : v) if (m.sameWho(o)) for (int k = 0; k < 3; k++) if (!m.img[k]) m.img[k] = o.img[k]; S.mk = n; } } dirty(); return ok; }
// 렌더가 끝난 뒤 따로 계산한다(단추나 저장)
static bool maskRun(std::shared_ptr<RenderResult> r, std::string& err) {
  { std::lock_guard<std::mutex> l(S.m); if (S.rendering) { err = "A render is running"; return false; } } liveEnd(); std::lock_guard<std::mutex> lk(g_one); g_cancel = false; { std::lock_guard<std::mutex> l(S.m); S.rendering = true; }
  RenderCallbacks cb; cb.cancel = &g_cancel; cb.status = [](const RenderStatus& s) { { std::lock_guard<std::mutex> l(S.m); S.st = s; S.stage = s.stage; } wake(); }; bool ok = maskCompute(r, cb, false, err);
  { std::lock_guard<std::mutex> l(S.m); S.rendering = false; S.st.progress = 1; S.stage = ok ? "Done" : "Canceled"; } wake(); return ok; }

// ---------------------------------------------------------------- 3ds Max에서 고른 물체 받기
enum { MA_NONE, MA_NEWOBJ, MA_NEWMTL, MA_ADD, MA_REMOVE };
static struct { std::mutex m; int act = 0, at = -1; ULONGLONG t = 0; } g_maskAsk;
static void maskAsk(int act, int at = -1) { { std::lock_guard<std::mutex> l(g_maskAsk.m); g_maskAsk.act = act; g_maskAsk.at = at; g_maskAsk.t = GetTickCount64(); } PostMessageW(g_ctl, SGI_WM_CTL, CC_MASKSEL, 0); }
using MaskObjs = std::vector<std::pair<uint32_t, std::string>>;
static std::string maskName(const LightMix& m, const std::string& b0) { std::string b = b0.empty() ? "Mask" : b0, n = b; for (int i = 2;; i++) { bool u = false; for (auto& k : m.masks) u |= k.name == n; if (!u) return n; n = b + " " + std::to_string(i); } }
static int g_maskCur = -1;
static void maskGot(const std::string& t) { // 창이 부탁한 목록이 왔다
  int act, at; { std::lock_guard<std::mutex> l(g_maskAsk.m); act = g_maskAsk.act; at = g_maskAsk.at; if (GetTickCount64() - g_maskAsk.t > 8000) act = 0; g_maskAsk.act = 0; } if (!act) return;
  MaskObjs v; std::string mtl; for (size_t p = 0; p < t.size();) { size_t e = t.find('\n', p); if (e == std::string::npos) break; std::string l = t.substr(p, e - p); p = e + 1; size_t s = l.find(' '); if (s != std::string::npos) { size_t tb = l.find('\t'); if (tb != std::string::npos && mtl.empty()) mtl = l.substr(tb + 1); v.push_back({(uint32_t)strtoul(l.c_str(), nullptr, 10), l.substr(s + 1, tb == std::string::npos ? tb : tb - s - 1)}); } }
  if (v.empty()) { notice("Select objects in 3ds Max first"); return; }
  { std::lock_guard<std::mutex> l(S.m); auto& ms = S.mix.masks; if (act <= MA_NEWMTL) { MaskLayer k; k.kind = act == MA_NEWMTL; k.name = maskName(S.mix, LightMix::clean(k.kind && !mtl.empty() ? mtl : v[0].second)); k.objs = v; ms.push_back(k); g_maskCur = (int)ms.size() - 1; }
    else if (at >= 0 && at < (int)ms.size()) { auto& k = ms[at]; for (auto& o : v) { auto i = std::find_if(k.objs.begin(), k.objs.end(), [&](auto& q) { return q.first == o.first; }); if (act == MA_ADD) { if (i == k.objs.end()) k.objs.push_back(o); } else if (i != k.objs.end()) k.objs.erase(i); } }
    maskSyncL(); } dirty(); wake(); }
static void maskSelect(const HScene* sc, const MaskLayer& k) { // 레이어의 물체를 3ds Max에서 고른다
  std::set<uint32_t> h; if (!k.kind) for (auto& o : k.objs) h.insert(o.first);
  else if (sc) { auto& s = *sc; HMask m = resolveMask(s, k); std::vector<uint8_t> um(s.mats.size() + 1, 0); for (int i : m.ids) um[i] = 1; for (auto& I : s.insts) if (I.light < 0) for (int t = 0; t < I.matCount; t++) if (int q = s.matTable[I.matOffset + t]; q >= 0 && q < (int)s.mats.size() && um[q]) { h.insert(I._pad2[0]); break; } }
  h.erase(0); PostMessageW(g_ctl, SGI_WM_CTL, CC_PICK, 0); for (uint32_t i : h) PostMessageW(g_ctl, SGI_WM_CTL, CC_PICK, (LPARAM)i); PostMessageW(g_ctl, SGI_WM_CTL, CC_PICK, -1); }

