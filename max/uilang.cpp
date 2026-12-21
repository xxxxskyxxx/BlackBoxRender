// 설정 패널과 안내 창의 한국어·영어 전환. 대화상자는 영어로 만들어 두고 열릴 때 글을 바꾼다
#include "sky.h"
#undef MessageBoxW
#undef SetDlgItemTextW
#include <set>
#include <algorithm>
#include <map>
#include <shlwapi.h>
static const wchar_t* keep(const wstr& s) { static std::set<wstr> p; return p.insert(s).first->c_str(); } // 창에 달아 둘 영어 글
static const wchar_t* kProp = L"SkyGI_en";
static wstr ko(const wstr& s) { return lang::wide(lang::conv(lang::utf8(s))); }
static wstr textOf(HWND h) { wchar_t b[1024] = L""; GetWindowTextW(h, b, 1024); return b; }
struct Dlg { IRollupWindow* roll; wstr title; }; static std::map<HWND, Dlg> g_dlgs; static std::map<HWND, std::vector<wstr>> g_combo;
static void combo(HWND c) {
  int n = (int)SendMessageW(c, CB_GETCOUNT, 0, 0); if (n <= 0 || n > 200) return; auto& en = g_combo[c]; int sel = (int)SendMessageW(c, CB_GETCURSEL, 0, 0); bool ch = false; if ((int)en.size() != n) en.assign(n, L"");
  for (int i = 0; i < n; i++) { std::vector<wchar_t> b((size_t)std::max<LRESULT>(0, SendMessageW(c, CB_GETLBTEXTLEN, i, 0)) + 1); SendMessageW(c, CB_GETLBTEXT, i, (LPARAM)b.data()); wstr cur = b.data(); if (en[i].empty() || (cur != en[i] && cur != ko(en[i]))) en[i] = cur; wstr w = lang::tr(en[i]); if (w == cur) continue;
    LRESULT d = SendMessageW(c, CB_GETITEMDATA, i, 0); SendMessageW(c, CB_DELETESTRING, i, 0); SendMessageW(c, CB_INSERTSTRING, i, (LPARAM)w.c_str()); SendMessageW(c, CB_SETITEMDATA, i, d); ch = true; }
  if (ch) SendMessageW(c, CB_SETCURSEL, sel, 0); }
static void one(HWND h) {
  wchar_t cls[64] = L""; GetClassNameW(h, cls, 64); if (!_wcsicmp(cls, L"ComboBox")) { combo(h); return; } bool cb = !_wcsicmp(cls, L"CustButton"); if (!cb && _wcsicmp(cls, L"Static") && _wcsicmp(cls, L"Button")) return;
  wstr cur = textOf(h); if (cur.empty() || (cb && cur == L"None")) return; auto p = (const wchar_t*)GetPropW(h, kProp); if (!p || (cur != p && cur != ko(p))) { wstr k = ko(cur); if (k == cur) return; SetPropW(h, kProp, (HANDLE)(p = keep(cur))); } wstr w = lang::tr(wstr(p)); if (w != cur) SetWindowTextW(h, w.c_str()); }
static void dlg(HWND h) { auto f = g_dlgs.find(h); if (f == g_dlgs.end()) return; EnumChildWindows(h, [](HWND c, LPARAM) -> BOOL { one(c); return TRUE; }, 0);
  auto& d = f->second; if (d.roll && !d.title.empty()) { int i = d.roll->GetPanelIndex(h); if (i >= 0) d.roll->SetPanelTitle(i, (MCHAR*)lang::tr(d.title).c_str()); } }
static void sweep() { for (auto i = g_dlgs.begin(); i != g_dlgs.end();) if (IsWindow(i->first)) ++i; else i = g_dlgs.erase(i); for (auto i = g_combo.begin(); i != g_combo.end();) if (IsWindow(i->first)) ++i; else i = g_combo.erase(i); }
static std::set<HWND> g_wait; static UINT_PTR g_tm = 0;
void langReady() { static bool first = true; if (first) { first = false; lang::load(); } }   // 패널을 한 번도 열지 않은 채 경고창이 먼저 뜰 수도 있다
void langDlg(HWND h, IParamMap2* m) { langReady(); sweep(); g_dlgs[h] = {m ? m->GetIRollup() : nullptr, GetDlgItem(h, 65000) ? textOf(GetDlgItem(h, 65000)) : L""}; dlg(h); g_wait.insert(h); // 목록과 단추의 글은 패널이 열린 뒤에 채워지기도 해서 잠시 뒤 한 번 더 바꾼다
  if (!g_tm) g_tm = SetTimer(nullptr, 0, 10, [](HWND, UINT, UINT_PTR id, DWORD) { KillTimer(nullptr, id); g_tm = 0; auto w = std::move(g_wait); g_wait.clear(); for (HWND h : w) if (IsWindow(h)) dlg(h); }); }
void langSet(bool k, bool tellEngine) { lang::ko = k; lang::save(); sweep(); for (auto& d : g_dlgs) dlg(d.first); if (tellEngine && engineAlive()) engineSimple(IC_LANG, nullptr, 300, k ? 1 : 0); }
void uiItem(HWND h, int id, const wchar_t* en) { HWND c = GetDlgItem(h, id); if (!c) return; SetPropW(c, kProp, (HANDLE)keep(en)); SetWindowTextW(c, lang::tr(wstr(en)).c_str()); }
int uiMsg(HWND h, const wchar_t* s, const wchar_t* t, UINT f) { langReady(); return lang::box(h, s, t, f); }
const wchar_t* TW(const wchar_t* s) { langReady(); static wstr b[8]; static int n = 0; auto& o = b[n++ & 7]; o = lang::tr(wstr(s)); return o.c_str(); }
LangProc koProc;
void fileBtn(HWND h, int id, const wstr& path) { ICustButton* b = GetICustButton(GetDlgItem(h, id)); if (!b) return; const wchar_t* n = path.empty() ? L"None" : PathFindFileNameW(path.c_str()); b->SetText(n); b->SetTooltip(!path.empty(), keep(path)); ReleaseICustButton(b); }   // 풍선말 글은 단추가 들고 있을 수 있어 지워지지 않는 곳에 둔다
// ---------------------------------------------------------------- 쓰지 않는 줄과 묶음 감추기
struct Row { int top; std::vector<std::pair<HWND, RECT>> c; }; struct Lay { std::vector<Row> rows; int h = 0; std::vector<int> cur{-1}; bool off = false; }; static std::map<HWND, Lay> g_lay;
static Lay& layOf(HWND h) { for (auto i = g_lay.begin(); i != g_lay.end();) if (IsWindow(i->first)) ++i; else i = g_lay.erase(i); auto f = g_lay.find(h); if (f != g_lay.end()) return f->second; Lay& L = g_lay[h]; RECT d; GetClientRect(h, &d); L.h = d.bottom; RECT u{0, 0, 4, 6}; MapDialogRect(h, &u); std::vector<std::pair<HWND, RECT>> v; // 처음 자리를 적어 둔다
  for (HWND c = GetWindow(h, GW_CHILD); c; c = GetWindow(c, GW_HWNDNEXT)) { if (GetDlgCtrlID(c) == 65000) continue; RECT q; GetWindowRect(c, &q); MapWindowPoints(nullptr, h, (POINT*)&q, 2); v.push_back({c, q}); } std::stable_sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.second.top < b.second.top; }); for (auto& q : v) { if (L.rows.empty() || q.second.top > L.rows.back().top + u.bottom) L.rows.push_back({q.second.top, {}}); L.rows.back().c.push_back(q); } return L; }
void uiRows(HWND h, IParamMap2* m, const std::vector<int>& hide) {
  IRollupWindow* ro = m ? m->GetIRollup() : nullptr; int pi = ro ? ro->GetPanelIndex(h) : -1; if (pi < 0) return; Lay& L = layOf(h); if (L.cur == hide) return; L.cur = hide; int up = 0;
  for (size_t i = 0; i < L.rows.size(); i++) { Row& R = L.rows[i]; bool off = false; for (auto& c : R.c) off |= std::find(hide.begin(), hide.end(), GetDlgCtrlID(c.first)) != hide.end(); for (auto& c : R.c) { if (!off) SetWindowPos(c.first, nullptr, c.second.left, c.second.top - up, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE); ShowWindow(c.first, off ? SW_HIDE : SW_SHOWNA); } if (off) up += (i + 1 < L.rows.size() ? L.rows[i + 1].top : L.h) - R.top; }
  ro->SetPageDlgHeight(pi, std::max(4, L.h - up)); InvalidateRect(h, nullptr, TRUE); }
void uiRoll(HWND h, IParamMap2* m, bool show) { IRollupWindow* ro = m ? m->GetIRollup() : nullptr; int pi = ro ? ro->GetPanelIndex(h) : -1; if (pi < 0) return; Lay& L = layOf(h); if (L.off == !show) return; L.off = !show; if (show) ro->Show(pi); else ro->Hide(pi); }
