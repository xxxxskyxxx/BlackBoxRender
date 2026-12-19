#pragma once
// AI Render의 통신 부분: Google(Gemini·Veo)과 Higgsfield(MCP). 화면은 ai_ui.h에 있다
#include <atomic>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>
struct Js { // 작은 JSON
  enum K { NUL, BOOL, NUM, STR, ARR, OBJ } k = NUL; bool b = false; double n = 0; std::string s; std::vector<Js> a; std::vector<std::pair<std::string, Js>> o;
  static Js parse(const std::string& t, bool* ok = nullptr); std::string dump() const; const Js& operator[](const char* key) const; const Js& at(size_t i) const;
  std::string str(const char* d = "") const { return k == STR ? s : std::string(d); } double num(double d = 0) const { return k == NUM ? n : d; } bool is(bool d = false) const { return k == BOOL ? b : d; }
  void set(const char* key, Js v) { k = OBJ; o.push_back({key, std::move(v)}); } void add(Js v) { k = ARR; a.push_back(std::move(v)); } Js() {} Js(const std::string& v) : k(STR), s(v) {} Js(const char* v) : k(STR), s(v) {} Js(double v) : k(NUM), n(v) {} Js(int v) : k(NUM), n(v) {} Js(bool v) : k(BOOL), b(v) {}
};
std::string jsEsc(const std::string& s);
struct Rgba { int w = 0, h = 0; std::vector<uint8_t> d; bool empty() const { return d.empty(); } };
bool imgLoad(const std::string& f, Rgba& o, int maxSide = 0); // PNG·JPG·WebP·BMP·TIF. maxSide가 있으면 줄여서 읽는다
bool imgLoadMem(const void* p, size_t n, Rgba& o); bool imgSave(const std::string& f, const Rgba& im); void imgResize(Rgba& im, int w, int h, bool nearest = false);
bool videoThumb(const std::string& f, Rgba& o);
struct Stroke { int kind = 0; /* 0 펜 1 글자 */ uint32_t col = 0xff3c3cff; float size = .006f; /* 긴 변에 대한 비 */ std::vector<std::pair<float, float>> p; std::string text; };
bool drawStrokes(Rgba& im, const std::vector<Stroke>& s, bool mask); // mask면 검은 바탕에 흰색으로만 그린다

struct AiRef { std::string file; int role = 0; std::string target; int color = 0; };
struct AiIn {
  bool google = true, video = false, post = false, edit = false, lock = true, arch = true, analyze = false, web = false, imgS = false; std::string model, src, dir, size = "1K", ratio, mark, mask, res, vref, outDir; std::vector<AiRef> refs; int preset = 0, mT = 0, mW = 0, mM = 0, task = 0, bg = 0, think = 1, dur = 8;
};
struct AiJob {
  AiIn in; std::mutex m; std::string stage, extra, err, prompt; std::vector<std::string> files; std::string out; float pa = 0, pb = 0, est = 20; uint64_t pt = 0, t0 = 0; std::atomic<bool> done{false}, cancel{false}; void* req = nullptr; // 잠금 안에서만 만진다
  void at(const char* s, float a, float b, float e, const std::string& x = ""); float frac(); void stop();
};
struct AiAcct { // 계정 정보. 이 PC의 이 사용자만 풀 수 있게 암호화해서 저장한다
  std::mutex m; std::string key, tok, refresh, tokEp, cid, sid, bal, outDir; std::vector<std::string> gId, gName, hiId, hiName, hvId, hvName;
};
extern AiAcct g_acct; extern void (*g_aiWake)();
void acctLoad(const std::wstring& file); void acctSave();
bool isNb3(const std::string& model);
struct ModelList { std::vector<std::string> id, name; }; ModelList aiModels(bool google, bool video);
void aiRun(std::shared_ptr<AiJob> j);                 // 이미지·영상 만들기
void aiModelsFetch(std::shared_ptr<AiJob> j, int what); // 0 Google 1 Higgsfield
void hfLogin(std::shared_ptr<AiJob> j); void hfLogout();
double hfEstimate(const std::string& model, bool video, const std::string& size, const std::string& ratio, int dur); // 모르면 -1
std::string aiPrompt(const AiIn& in, const std::string& analysis, const std::string& place);
extern const std::vector<std::string> kRatios; std::string nearRatio(int w, int h);
std::string aiOutDir(); std::string aiStamp();
bool netGet(const std::string& url, const std::vector<std::string>& hd, std::string& body, std::string& err, int sec = 60, std::atomic<long long>* got = nullptr); std::string sha256Hex(const std::string& d); // 업데이트 확인용
