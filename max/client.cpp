// SkyGI.exe 찾기, 실행, 파이프 통신
#include "sky.h"
#include <shlwapi.h>
bool g_engineFresh = true; static HANDLE g_proc = nullptr; static CRITICAL_SECTION* startCs() { static CRITICAL_SECTION c; static bool i = (InitializeCriticalSection(&c), true); (void)i; return &c; }
static wstr fromU8(const char* s) { int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0); wstr w(std::max(n, 1), 0); MultiByteToWideChar(CP_UTF8, 0, s, -1, &w[0], n); w.resize(wcslen(w.c_str())); return w; }
bool findEngine(wstr& path) {
  wchar_t m[MAX_PATH] = {}; GetModuleFileNameW(hInstance, m, MAX_PATH); PathRemoveFileSpecW(m); wstr d = m; wchar_t e[MAX_PATH];
  if (GetEnvironmentVariableW(L"SKYGI_ENGINE", e, MAX_PATH) && PathFileExistsW(e)) { path = e; return true; } // 개발용
  for (auto r : {L"\\engine\\BlackBoxRender.exe", L"\\BlackBoxRender.exe", L"\\..\\engine\\BlackBoxRender.exe", L"\\..\\BlackBoxRender.exe"}) { wstr q = d + r; if (PathFileExistsW(q.c_str())) { path = q; return true; } } return false; }
// 함께 설치된 기본 자료 폴더(ies 등): 엔진 폴더 옆에 있다. 없으면 빈 글
wstr stockDir(const wchar_t* name) {
  wstr e; if (!findEngine(e)) return L""; wchar_t m[MAX_PATH] = {}, f[MAX_PATH] = {}; wcscpy_s(m, e.c_str()); PathRemoveFileSpecW(m); PathRemoveFileSpecW(m);
  wstr d = wstr(m) + L"\\" + name; if (!GetFullPathNameW(d.c_str(), MAX_PATH, f, nullptr)) return L""; return PathIsDirectoryW(f) ? wstr(f) : L""; }
static HANDLE openPipe(int waitMs) {
  wchar_t n[64]; swprintf_s(n, SGI_PIPE_FMT, GetCurrentProcessId()); ULONGLONG t0 = GetTickCount64();
  for (;;) { HANDLE h = CreateFileW(n, GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION, nullptr); if (h != INVALID_HANDLE_VALUE) { ULONG sp = 0; if (g_proc && GetNamedPipeServerProcessId(h, &sp) && sp == GetProcessId(g_proc)) return h; CloseHandle(h); return INVALID_HANDLE_VALUE; } /* 우리가 띄운 렌더 창이 연 파이프만 믿는다. 같은 이름을 다른 프로그램이 먼저 열었으면 쓰지 않는다 */ DWORD e = GetLastError(); if ((int)(GetTickCount64() - t0) >= waitMs) return INVALID_HANDLE_VALUE; if (e == ERROR_PIPE_BUSY) WaitNamedPipeW(n, 50); else Sleep(20); } }
static bool alive() { return g_proc && WaitForSingleObject(g_proc, 0) == WAIT_TIMEOUT; }
bool engineAlive() { return alive(); }
bool engineSimple(uint32_t cmd, IpcMsg* out, int waitMs, uint64_t size, const wchar_t* map) {
  if (!alive()) return false; HANDLE h = openPipe(waitMs); if (h == INVALID_HANDLE_VALUE) return false; IpcReq q{}; q.magic = SGI_MAGIC; q.version = SGS_VERSION; q.cmd = cmd; q.size = size; if (map) wcscpy_s(q.map, map); IpcMsg m{}; bool ok = ipcWrite(h, &q, sizeof q) && ipcRead(h, &m, sizeof m) && m.type == IM_DONE; CloseHandle(h); if (ok && out) *out = m; return ok; }
bool engineMix(std::string& out) { // 렌더 창에서 만든 조명 목록의 값과 레이어를 글로 받는다
  const DWORD cap = 4 << 20; SharedScene m; m.size = cap; m.name = L"SkyGI_mix_" + std::to_wstring(GetCurrentProcessId()); if (!alive()) return false; m.h = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, cap, m.name.c_str()); if (m.h) m.p = MapViewOfFile(m.h, FILE_MAP_WRITE, 0, 0, 0); if (!m.p || !engineSimple(IC_GETMIX, nullptr, 500, cap, m.name.c_str())) return false; out.assign((const char*)m.p, strnlen((const char*)m.p, cap)); return true; }
bool engineSetMix(const std::string& t) { // 장면에 저장된 조명 목록과 마스크 레이어를 렌더 창에 바로 보여 준다
  if (t.empty() || !alive()) return false; SharedScene m; m.size = t.size() + 1; m.name = L"SkyGI_mix_" + std::to_wstring(GetCurrentProcessId()); m.h = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, (DWORD)m.size, m.name.c_str()); if (m.h) m.p = MapViewOfFile(m.h, FILE_MAP_WRITE, 0, 0, 0); if (!m.p) return false; memcpy(m.p, t.c_str(), m.size); return engineSimple(IC_SETMIX, nullptr, 500, m.size, m.name.c_str()); }
bool engineSetPost(const SgPost& p) { // 장면에 저장된 보정값을 렌더 창에 바로 보여 준다
  if (!alive()) return false; SharedScene m; m.size = sizeof p; m.name = L"SkyGI_post_" + std::to_wstring(GetCurrentProcessId()); m.h = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, (DWORD)m.size, m.name.c_str()); if (m.h) m.p = MapViewOfFile(m.h, FILE_MAP_WRITE, 0, 0, 0); if (!m.p) return false; memcpy(m.p, &p, sizeof p); return engineSimple(IC_SETPOST, nullptr, 1000, m.size, m.name.c_str()); }
bool engineStart(wstr& err) {
  EnterCriticalSection(startCs()); struct L { ~L() { LeaveCriticalSection(startCs()); } } l; if (alive()) return true; if (g_proc) { CloseHandle(g_proc); g_proc = nullptr; }
  wstr p; if (!findEngine(p)) { err = L"BlackBoxRender.exe was not found. Please reinstall BLACK BOX RENDER"; return false; } wstr c = L"\"" + p + L"\" --parent " + std::to_wstring(GetCurrentProcessId()) + L" --owner " + std::to_wstring((unsigned long long)GetCOREInterface()->GetMAXHWnd()) + L" --ctl " + std::to_wstring((unsigned long long)ctlWindow()); wchar_t d[MAX_PATH]; wcscpy_s(d, p.c_str()); PathRemoveFileSpecW(d);
  STARTUPINFOW si{sizeof si}; PROCESS_INFORMATION pi{}; if (!CreateProcessW(p.c_str(), &c[0], nullptr, nullptr, FALSE, CREATE_UNICODE_ENVIRONMENT, nullptr, d, &si, &pi)) { err = L"Cannot start the render engine (error " + std::to_wstring(GetLastError()) + L")"; return false; } CloseHandle(pi.hThread); g_proc = pi.hProcess; exportReset(); g_engineFresh = true;
  for (int i = 0; i < 100; i++) { if (engineSimple(IC_PING, nullptr, 200)) { ctlFresh(); return true; } if (!alive()) break; } err = L"The render engine is not responding"; return false; }
// 3ds Max 쪽에서 오래 걸리는 일(장면 읽기)을 렌더 창의 상태 줄에 알린다. s가 없으면 지운다. 렌더 창이 보이면 true(그러면 3ds Max의 진행 창을 띄워 둘 까닭이 없다)
bool engineNote(const wchar_t* s, float f) { static ULONGLONG at = 0; static wstr was; static bool seen = false; ULONGLONG now = GetTickCount64(); if (s && was == s && now - at < 150) return seen; at = now; was = s ? s : L""; wchar_t b[64] = L""; if (s) wcsncpy_s(b, s, _TRUNCATE);
  IpcMsg m; seen = engineSimple(IC_NOTE, &m, 300, s ? (uint64_t)(std::max(0.f, std::min(1.f, f)) * 1000) : 2000, b) && m.w != 0; return seen; }
void engineQuit() { if (alive()) { engineSimple(IC_QUIT, nullptr, 500); WaitForSingleObject(g_proc, 3000); } if (g_proc) { CloseHandle(g_proc); g_proc = nullptr; } }
void showRenderWindow() { wstr e; if (!engineStart(e)) { MessageBoxW(GetCOREInterface()->GetMAXHWnd(), e.c_str(), L"BLACK BOX RENDER", MB_ICONWARNING); return; } AllowSetForegroundWindow(GetProcessId(g_proc)); engineSimple(IC_SHOW); }

static DWORD WINAPI jobMain(void* v) {
  Job& j = *(Job*)v; HANDLE h = openPipe(3000); auto bad = [&](const wchar_t* e) { EnterCriticalSection(&j.cs); j.err = e; LeaveCriticalSection(&j.cs); };
  if (h == INVALID_HANDLE_VALUE) { bad(L"Cannot connect to the render engine"); j.done = true; return 0; }
  if (!ipcWrite(h, &j.req, sizeof j.req)) bad(L"Could not send the scene to the render engine");
  else for (;;) {
    IpcMsg m; if (!ipcRead(h, &m, sizeof m)) { bad(L"The render engine stopped unexpectedly"); break; } m.map[63] = 0; m.text[sizeof m.text - 1] = 0; /* 받은 글은 끝을 막아 둔다 */ EnterCriticalSection(&j.cs); j.last = m; LeaveCriticalSection(&j.cs); if (m.type == IM_STATUS) continue;
    if (m.type == IM_NEEDDATA) { j.needData = true; break; } if (m.type == IM_ERROR) { bad(fromU8(m.text).c_str()); break; }
    j.cancelled = m.cancelled != 0; j.w = m.w; j.h = m.h; j.ok = true;
    if (m.size) { HANDLE f = OpenFileMappingW(FILE_MAP_READ, FALSE, m.map); void* p = f ? MapViewOfFile(f, FILE_MAP_READ, 0, 0, 0) : nullptr; MEMORY_BASIC_INFORMATION bi{}; bool fit = p && m.w > 0 && m.h > 0 && m.w <= 65536 && m.h <= 65536 && m.size == (uint64_t)m.w * m.h * 16 && VirtualQuery(p, &bi, sizeof bi) && bi.RegionSize >= m.size; /* 적힌 크기만 믿지 않고 실제로 열린 메모리가 그만큼인지 본다 */ if (fit) { j.px.resize((size_t)m.w * m.h * 4); memcpy(j.px.data(), p, (size_t)m.size); } else { j.ok = false; bad(L"Could not receive the result"); } if (p) UnmapViewOfFile(p); if (f) CloseHandle(f); char a = 1; ipcWrite(h, &a, 1); }
    break; }
  CloseHandle(h); j.done = true; return 0; }
void Job::start(uint32_t cmd, const SharedScene* sc, uint32_t flags) { req = IpcReq{}; req.magic = SGI_MAGIC; req.version = SGS_VERSION; req.cmd = cmd; req.flags = flags; if (sc) { req.size = sc->size; wcscpy_s(req.map, sc->name.c_str()); } done = false; ok = needData = cancelled = false; th = CreateThread(nullptr, 0, jobMain, this, 0, nullptr); if (!th) { err = L"Cannot create the worker thread"; done = true; } }
IpcMsg Job::status() { EnterCriticalSection(&cs); IpcMsg m = last; LeaveCriticalSection(&cs); return m; }
void Job::wait() { if (th) { WaitForSingleObject(th, INFINITE); CloseHandle(th); th = nullptr; } }
Job::~Job() { wait(); DeleteCriticalSection(&cs); }
bool runJobUI(Job& j, const std::function<bool(const IpcMsg&)>& tick) { bool cut = false; while (j.th && WaitForSingleObject(j.th, 40) == WAIT_TIMEOUT) if (!tick(j.status()) && !cut) { cut = true; engineSimple(IC_CANCEL); } j.wait(); return j.ok; }
