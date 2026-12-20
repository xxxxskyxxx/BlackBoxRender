// 화면 글의 한국어·영어 전환. 글은 lang_a.tsv, lang_b.tsv에 있고 tools/lang.py가 lang_ko.h로 만든다.
// 코드는 늘 영어로 쓰고 보여 줄 때 바꾼다. %s, %d가 있는 줄은 이미 값이 들어간 글에도 맞춰 바꾼다
#pragma once
#include <windows.h>
#include <shlobj.h>
#include <string>
#include <vector>
#include <unordered_map>
#include <mutex>
#include <fstream>
#include <filesystem>
namespace lang {
struct E { const char* en; const char* ko; };
#include "lang_ko.h"
inline bool ko = true;
// 설정 폴더. 예전 이름(SkyGI)의 설정이 있으면 처음 한 번 그대로 베껴 온다
inline const std::wstring& dir() { static const std::wstring d = [] {
  PWSTR p = nullptr; std::wstring b; if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &p)) && p) b = p; CoTaskMemFree(p); std::wstring n = b + L"\\BlackBoxRender"; namespace fs = std::filesystem; std::error_code e;
  if (!fs::exists(n, e) && fs::exists(b + L"\\SkyGI", e)) { fs::copy(b + L"\\SkyGI", n, fs::copy_options::recursive | fs::copy_options::skip_existing, e); std::vector<fs::path> v; for (fs::directory_iterator i(n + L"\\presets", e), z; !e && i != z; i.increment(e)) if (i->path().extension() == L".skypost") v.push_back(i->path()); for (auto& q : v) { auto t = q; t.replace_extension(L".bbpost"); fs::rename(q, t, e); } }
  CreateDirectoryW(n.c_str(), nullptr); return n; }(); return d; }
inline std::wstring file() { return dir() + L"\\language.txt"; }
inline void load() { std::ifstream f(file().c_str()); std::string s; if (f >> s) ko = s != "en"; }
inline void save() { std::ofstream f(file().c_str(), std::ios::trunc); f << (ko ? "ko" : "en"); }
struct Seg { std::string lit; char k; }; // 글자 뒤에 자리 하나(k: s 글, n 숫자, 0 끝)
struct Pat { std::vector<Seg> a, b; size_t w = 0; bool name = false; }; // name: 자리에 사용자가 붙인 이름이 들어와 번역하지 않는 글
inline std::vector<Seg> split(const char* s) { std::vector<Seg> v; std::string l; while (*s) { if (*s == '%' && s[1] == '%') { l += '%'; s += 2; } else if (*s == '%') { s++; while (*s && !isalpha((unsigned char)*s)) s++; while (*s == 'l' || *s == 'z') s++; v.push_back({l, *s == 's' ? 's' : 'n'}); l.clear(); if (*s) s++; } else l += *s++; } v.push_back({l, 0}); return v; }
inline const char* eat(const char* p, const std::string& l) { for (char c : l) { if (c == ' ') { if (*p != ' ') return nullptr; while (*p == ' ') p++; } else if (*p++ != c) return nullptr; } return p; }
inline bool fit(const std::vector<Seg>& v, size_t i, const char* p, std::vector<std::string>& g) {
  p = eat(p, v[i].lit); if (!p) return false; if (!v[i].k) return !*p; const char* q = p;
  if (v[i].k == 'n') { while (*q == '-' || *q == '+' || *q == '.' || *q == ',' || isdigit((unsigned char)*q)) q++; while (q > p && (q[-1] == ',' || q[-1] == '.')) q--; if (q == p) return false; g.push_back(std::string(p, q)); if (fit(v, i + 1, q, g)) return true; g.pop_back(); return false; }
  if (i + 2 == v.size() && v[i + 1].lit.empty()) { if (!*p) return false; g.push_back(p); return true; }
  for (q = p + 1; *q && q[-1]; q++) { g.push_back(std::string(p, q)); if (fit(v, i + 1, q, g)) return true; g.pop_back(); } if (q[-1] && !*q) { g.push_back(std::string(p, q)); if (fit(v, i + 1, q, g)) return true; g.pop_back(); } return false; }
struct Tab { std::unordered_map<std::string, const char*> m; std::vector<Pat> p; Tab() { for (auto& e : kKo) { m[e.en] = e.ko; if (strchr(e.en, '%')) { Pat q; q.a = split(e.en); q.b = split(e.ko); for (auto& s : q.a) q.w += s.lit.size(); for (auto k : {"Light: ", "Mask: ", "Layers: ", "Object: ", "Aimed at: ", " (sky)", " (Materials: ", " (Objects: ", "Lights not read", "Materials read", "Proxy not", "proxy ", "Uses: ", "BlackBoxClip shape", "not found: ", "its placement: ", "Composite map: ", "are used: ", "an image: ", "per object: ", "map or color: ", "removed: ", "check it: ", "inside was kept: ", " not read: ", "left out: ", "first material: ", "not converted: ", "turned off: ", "tilt correction: ", "differ slightly: "}) q.name |= strstr(e.en, k) != nullptr; if (q.a.size() > 1 && q.w > 2) p.push_back(std::move(q)); } } std::stable_sort(p.begin(), p.end(), [](const Pat& a, const Pat& b) { return a.w > b.w; }); } };
inline const Tab& tab() { static Tab t; return t; }
inline std::string conv(const std::string& s, int dep = 0) {
  auto& t = tab(); auto f = t.m.find(s); if (f != t.m.end()) return f->second; if (s.empty()) return s;
  if (s.find('\n') != std::string::npos) { for (auto& p : t.p) { std::vector<std::string> g; bool nl = false; for (auto& x : p.a) nl |= x.lit.find('\n') != std::string::npos; if (nl && fit(p.a, 0, s.c_str(), g)) { std::string o; for (size_t i = 0; i < p.b.size(); i++) { o += p.b[i].lit; if (i < g.size()) o += g[i]; } return o; } }
    std::string o; size_t a = 0; for (;;) { size_t b = s.find('\n', a); o += conv(s.substr(a, b == std::string::npos ? b : b - a), dep); if (b == std::string::npos) break; o += '\n'; a = b + 1; } return o; }
  size_t a = s.find_first_not_of(" \r"), b = s.find_last_not_of(" \r"); if (a == std::string::npos) return s; /* 스크립트에서 온 글은 줄 끝에 \r이 붙어 있기도 하다 */ if (a || b + 1 < s.size()) return s.substr(0, a) + conv(s.substr(a, b - a + 1), dep) + s.substr(b + 1);
  if (s.find("  ") != std::string::npos) { std::string q; for (char c : s) if (c != ' ' || q.empty() || q.back() != ' ') q += c; auto g = t.m.find(q); if (g != t.m.end()) return g->second; }
  if (dep < 3 && strpbrk(s.c_str(), " 0123456789:%")) for (auto& p : t.p) { std::vector<std::string> g; if (!fit(p.a, 0, s.c_str(), g)) continue; std::string o; for (size_t i = 0; i < p.b.size(); i++) { o += p.b[i].lit; if (i < g.size()) o += p.a[i].k == 's' && !p.name ? conv(g[i], dep + 1) : g[i]; } return o; }
  return s; }
inline std::string tr(const std::string& s) { return ko ? conv(s) : s; }
inline std::wstring wide(const std::string& s) { std::wstring o((size_t)MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0), 0); MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), o.data(), (int)o.size()); return o; }
inline std::string utf8(const std::wstring& s) { std::string o((size_t)WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0, nullptr, nullptr), 0); WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), o.data(), (int)o.size(), nullptr, nullptr); return o; }
inline std::wstring tr(const std::wstring& s) { return ko ? wide(conv(utf8(s))) : s; }
// 경고창: 글과 단추를 화면 언어로 보여 준다. Windows는 단추의 글을 Windows 언어로 적으므로 창이 뜨는 순간 바꿔 적는다
#pragma comment(lib, "user32.lib")
inline thread_local HHOOK boxHook = nullptr;
inline LRESULT CALLBACK boxProc(int c, WPARAM w, LPARAM l) {
  if (c == HCBT_ACTIVATE && boxHook) { HWND d = (HWND)w; wchar_t cn[16] = L""; GetClassNameW(d, cn, 16);
    if (!wcscmp(cn, L"#32770")) { struct B { int id; const wchar_t* en; const wchar_t* k; }; static const B b[] = {{IDOK, L"OK", L"확인"}, {IDCANCEL, L"Cancel", L"취소"}, {IDYES, L"&Yes", L"예(&Y)"}, {IDNO, L"&No", L"아니요(&N)"}, {IDRETRY, L"&Retry", L"다시 시도(&R)"}, {IDABORT, L"&Abort", L"중단(&A)"}, {IDIGNORE, L"&Ignore", L"무시(&I)"}};
      for (auto& q : b) if (GetDlgItem(d, q.id)) SetDlgItemTextW(d, q.id, ko ? q.k : q.en); HHOOK h = boxHook; boxHook = nullptr; UnhookWindowsHookEx(h); return 0; } }
  return CallNextHookEx(nullptr, c, w, l); }
inline int box(HWND h, const std::wstring& s, const wchar_t* title, UINT f) {
  boxHook = SetWindowsHookExW(WH_CBT, boxProc, nullptr, GetCurrentThreadId()); int r = (MessageBoxW)(h, tr(s).c_str(), title, f); if (boxHook) { UnhookWindowsHookEx(boxHook); boxHook = nullptr; } return r; }
// 파일 고르기의 형식 목록("이름\0*.x\0..."): 이름만 바꾼다
inline std::wstring filter(const wchar_t* f) { std::wstring o; bool nm = true; while (*f) { std::wstring s = f; f += s.size() + 1; o += nm ? tr(s) : s; o += L'\0'; nm = !nm; } o += L'\0'; return o; }
}
