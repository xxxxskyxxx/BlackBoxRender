// 북마크가 달린 파일 선택 창. 자주 쓰는 폴더를 적어 두고 창 아래의 "북마크" 메뉴에서 바로 간다
// 북마크는 설정 폴더의 bookmarks.txt에 한 줄에 하나씩 적는다(UTF-8). 3ds Max를 여러 개 띄워도 창을 열 때마다 다시 읽는다
// 3ds Max SDK를 쓰지 않는다. 창만 따로 띄워 시험할 수 있다(build/test/fd/test.cpp)
#include <windows.h>
#include <objbase.h>
#include <shobjidl.h>
#include <shlwapi.h>
#include <commdlg.h>
#include <string>
#include <vector>
#include <fstream>
#include "../core/lang.h"
typedef std::wstring wstr;
static wstr g_marksFile;   // 비어 있으면 설정 폴더의 bookmarks.txt. 시험에서만 다른 파일로 바꾼다
static std::vector<wstr> g_marks;
static wstr marksPath() { return g_marksFile.empty() ? lang::dir() + L"\\bookmarks.txt" : g_marksFile; }
static wstr trimDir(wstr s) { while (s.size() > 3 && (s.back() == L'\\' || s.back() == L'/')) s.pop_back(); return s; }
static void marksLoad() { g_marks.clear(); std::ifstream f(marksPath().c_str(), std::ios::binary); std::string s;
  while (std::getline(f, s)) { while (!s.empty() && (s.back() == '\r' || s.back() == '\n')) s.pop_back(); if (s.size() >= 3 && !s.compare(0, 3, "\xEF\xBB\xBF")) s.erase(0, 3); if (!s.empty()) g_marks.push_back(trimDir(lang::wide(s))); } }
static void marksSave() { std::ofstream f(marksPath().c_str(), std::ios::trunc | std::ios::binary); for (auto& s : g_marks) f << lang::utf8(s) << "\n"; }
static int markOf(const wstr& d) { for (size_t i = 0; i < g_marks.size(); i++) if (!_wcsicmp(g_marks[i].c_str(), d.c_str())) return (int)i; return -1; }

enum { FD_MENU = 9001, FD_ADD = -1, FD_DEL = -2 };
struct FdEvents : IFileDialogEvents, IFileDialogControlEvents {
  std::vector<std::pair<DWORD, int>> shown; DWORD next = 9100; HRESULT hrRemove = S_OK;   // shown: 메뉴 줄의 번호와 뜻(북마크 번호, FD_ADD, FD_DEL). 줄을 다시 채울 때마다 새 번호를 쓴다
  IFACEMETHODIMP QueryInterface(REFIID r, void** p) override { if (r == IID_IUnknown || r == IID_IFileDialogEvents) *p = static_cast<IFileDialogEvents*>(this); else if (r == IID_IFileDialogControlEvents) *p = static_cast<IFileDialogControlEvents*>(this); else { *p = nullptr; return E_NOINTERFACE; } return S_OK; }
  IFACEMETHODIMP_(ULONG) AddRef() override { return 2; } IFACEMETHODIMP_(ULONG) Release() override { return 1; }   // 창보다 오래 사는 지역 변수다
  IFACEMETHODIMP OnFileOk(IFileDialog*) override { return S_OK; } IFACEMETHODIMP OnFolderChanging(IFileDialog*, IShellItem*) override { return S_OK; } IFACEMETHODIMP OnSelectionChange(IFileDialog*) override { return S_OK; } IFACEMETHODIMP OnTypeChange(IFileDialog*) override { return S_OK; }
  IFACEMETHODIMP OnShareViolation(IFileDialog*, IShellItem*, FDE_SHAREVIOLATION_RESPONSE*) override { return E_NOTIMPL; } IFACEMETHODIMP OnOverwrite(IFileDialog*, IShellItem*, FDE_OVERWRITE_RESPONSE*) override { return E_NOTIMPL; }
  IFACEMETHODIMP OnButtonClicked(IFileDialogCustomize*, DWORD) override { return S_OK; } IFACEMETHODIMP OnCheckButtonToggled(IFileDialogCustomize*, DWORD, BOOL) override { return S_OK; } IFACEMETHODIMP OnControlActivating(IFileDialogCustomize*, DWORD) override { return S_OK; }
  IFACEMETHODIMP OnFolderChange(IFileDialog* d) override {
#ifdef FILEDLG_TEST
    fdTest(d, this);
#else
    (void)d;
#endif
    return S_OK; }
  // 메뉴 줄: 추가, 지우기, 그 아래에 북마크한 폴더들
  void fill(IFileDialogCustomize* c) { for (auto& q : shown) { HRESULT h = c->RemoveControlItem(FD_MENU, q.first); if (FAILED(h)) hrRemove = h; } shown.clear();
    auto add = [&](const wstr& s, int k) { if (SUCCEEDED(c->AddControlItem(FD_MENU, next, s.c_str()))) shown.push_back({next, k}); next++; };
    add(lang::tr(wstr(L"Add This Folder to Bookmarks")), FD_ADD); add(lang::tr(wstr(L"Remove This Folder from Bookmarks")), FD_DEL); for (size_t i = 0; i < g_marks.size(); i++) add(g_marks[i], (int)i); }
  static HWND wnd(IUnknown* u) { HWND h = nullptr; IOleWindow* w = nullptr; if (u && SUCCEEDED(u->QueryInterface(IID_PPV_ARGS(&w))) && w) { w->GetWindow(&h); w->Release(); } return h; }
  static wstr folder(IFileDialog* d) { wstr r; IShellItem* si = nullptr; if (SUCCEEDED(d->GetFolder(&si)) && si) { PWSTR s = nullptr; if (SUCCEEDED(si->GetDisplayName(SIGDN_FILESYSPATH, &s)) && s) { r = trimDir(s); CoTaskMemFree(s); } si->Release(); } return r; }
  IFACEMETHODIMP OnItemSelected(IFileDialogCustomize* c, DWORD ctl, DWORD item) override {
    if (ctl != FD_MENU) return S_OK; int k = -99; for (auto& q : shown) if (q.first == item) k = q.second; if (k == -99) return S_OK; IFileDialog* d = nullptr; if (FAILED(c->QueryInterface(IID_PPV_ARGS(&d))) || !d) return S_OK; HWND h = wnd(c); const wchar_t* T = L"BLACK BOX RENDER";
    if (k == FD_ADD) { wstr f = folder(d); if (f.empty()) lang::box(h, L"This place cannot be bookmarked. Open a folder on a disk first.", T, MB_OK | MB_ICONINFORMATION); else if (markOf(f) < 0) { marksLoad(); if (markOf(f) < 0) g_marks.push_back(f); marksSave(); fill(c); } }
    else if (k == FD_DEL) { wstr f = folder(d); marksLoad(); int i = f.empty() ? -1 : markOf(f); if (i < 0) lang::box(h, L"This folder is not in the bookmarks. Open the bookmarked folder first, then remove it.", T, MB_OK | MB_ICONINFORMATION); else { g_marks.erase(g_marks.begin() + i); marksSave(); } fill(c); }
    else if (k >= 0 && k < (int)g_marks.size()) { wstr f = g_marks[k]; IShellItem* si = nullptr; DWORD a = GetFileAttributesW(f.c_str());
      if (a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) && SUCCEEDED(SHCreateItemFromParsingName(f.c_str(), nullptr, IID_PPV_ARGS(&si))) && si) { d->SetFolder(si); si->Release(); }
      else if (lang::box(h, lang::tr(wstr(L"This folder cannot be found. Remove it from the bookmarks?")) + L"\n\n" + f, T, MB_YESNO | MB_ICONQUESTION) == IDYES) { marksLoad(); int i = markOf(f); if (i >= 0) { g_marks.erase(g_marks.begin() + i); marksSave(); } fill(c); } }
    d->Release(); return S_OK; }
};

// filter: "이름\0*.a;*.b\0이름\0*.*\0" (영어로 적는다. 이름은 여기서 번역한다). dir: 처음 열 폴더(없으면 지난번에 쓴 폴더)
bool pickFiles(HWND owner, const wchar_t* title, const wchar_t* filter, std::vector<std::wstring>& out, bool multi, const wchar_t* dir) {
  if (owner) owner = GetAncestor(owner, GA_ROOT);   // 패널 안의 작은 창이 아니라 맨 위 창을 주인으로 한다
  wstr ff = lang::filter(filter ? filter : L"All files\0*.*\0"), tt = title ? lang::tr(wstr(title)) : wstr(); std::vector<const wchar_t*> part; for (const wchar_t* p = ff.c_str(); *p; p += wcslen(p) + 1) part.push_back(p);
  std::vector<COMDLG_FILTERSPEC> sp; for (size_t i = 0; i + 1 < part.size(); i += 2) sp.push_back({part[i], part[i + 1]}); size_t n0 = out.size();
  IFileOpenDialog* d = nullptr; IFileDialogCustomize* c = nullptr;
  if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&d))) || !d) {   // 새 창을 못 만들면 예전 창(북마크 없음)
    std::vector<wchar_t> b(1 << 16); OPENFILENAMEW o{sizeof o}; o.hwndOwner = owner; o.lpstrFile = b.data(); o.nMaxFile = (DWORD)b.size(); if (!tt.empty()) o.lpstrTitle = tt.c_str(); o.lpstrFilter = ff.c_str(); if (dir && *dir) o.lpstrInitialDir = dir; o.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | (multi ? OFN_ALLOWMULTISELECT : 0);
    if (!GetOpenFileNameW(&o)) return false; const wchar_t* p = b.data(); wstr f = p; p += f.size() + 1; if (!*p) out.push_back(f); else for (; *p; p += wcslen(p) + 1) out.push_back(f + L"\\" + p); return true; }
  static const GUID kClient = {0x7b1c3a52, 0x9e44, 0x4d0b, {0xa6, 0xf1, 0x2c, 0x8e, 0x5d, 0x90, 0xb3, 0xa7}}; d->SetClientGuid(kClient);   // 지난번 폴더를 3ds Max의 다른 창과 따로 기억한다
  DWORD fl = 0; d->GetOptions(&fl); d->SetOptions(fl | FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST | FOS_NOCHANGEDIR | (multi ? FOS_ALLOWMULTISELECT : 0)); if (!sp.empty()) { d->SetFileTypes((UINT)sp.size(), sp.data()); d->SetFileTypeIndex(1); } if (!tt.empty()) d->SetTitle(tt.c_str());
  if (dir && *dir) { IShellItem* si = nullptr; if (SUCCEEDED(SHCreateItemFromParsingName(dir, nullptr, IID_PPV_ARGS(&si))) && si) { d->SetFolder(si); si->Release(); } }
  FdEvents ev; DWORD ck = 0; bool adv = false; marksLoad();
  if (SUCCEEDED(d->QueryInterface(IID_PPV_ARGS(&c))) && c) { if (SUCCEEDED(c->AddMenu(FD_MENU, lang::tr(wstr(L"Bookmarks")).c_str()))) { ev.fill(c); adv = SUCCEEDED(d->Advise(static_cast<IFileDialogEvents*>(&ev), &ck)); } }
  if (SUCCEEDED(d->Show(owner))) { IShellItemArray* a = nullptr; if (SUCCEEDED(d->GetResults(&a)) && a) { DWORD n = 0; a->GetCount(&n);
      for (DWORD i = 0; i < n; i++) { IShellItem* it = nullptr; if (SUCCEEDED(a->GetItemAt(i, &it)) && it) { PWSTR s = nullptr; if (SUCCEEDED(it->GetDisplayName(SIGDN_FILESYSPATH, &s)) && s) { out.push_back(s); CoTaskMemFree(s); } it->Release(); } } a->Release(); } }
  if (adv) d->Unadvise(ck); if (c) c->Release(); d->Release(); return out.size() > n0; }
