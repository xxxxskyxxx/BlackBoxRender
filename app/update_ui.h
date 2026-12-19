// 새 버전 확인과 바로 업데이트. 출처는 core/version.h의 BBR_REPO(깃허브 저장소)의 최신 릴리스다
// 흐름: 창이 열릴 때 한 번 확인 → 새 버전이면 창 위에 안내 줄 → "지금 업데이트"를 누르면 설치 파일을 받아 크기와 해시를 확인하고 실행한다
// 보내는 것은 릴리스 정보를 달라는 요청 하나뿐이고 사용자 정보는 넣지 않는다. 설정 탭에서 끌 수 있다
#pragma once
#include "../core/version.h"
namespace upd {
struct Keep { bool on = true; } K; // update.bin. config.bin에 넣으면 크기가 바뀌어 기존 설정이 지워지므로 따로 둔다
enum { NONE, CHECKING, NEWER, LOADING, STARTED, LATEST, FAILED };
static std::mutex m; static std::string g_ver, g_page, g_url, g_sha, g_msg; static long long g_size = 0; static std::atomic<int> st{NONE}; static std::atomic<long long> got{0}; static std::atomic<bool> hide{false};
static std::string testBase() { char b[128]; DWORD n = GetEnvironmentVariableA("SKYGI_UPDATE_TEST", b, 128); return n && n < 128 && !strncmp(b, "http://127.0.0.1:", 17) ? std::string(b) : ""; } // 시험할 때만 이 PC 안의 가짜 서버를 쓴다
static bool can() { return BBR_REPO[0] || !testBase().empty(); }
static std::string api() { std::string t = testBase(); return t.empty() ? std::string("https://api.github.com/repos/") + BBR_REPO + "/releases/latest" : t + "/releases/latest"; }
static std::string site() { std::string t = testBase(); return t.empty() ? std::string("https://github.com/") + BBR_REPO + "/releases/" : t + "/"; } // 설치 파일 주소와 소개 쪽 주소가 여기로 시작하지 않으면 쓰지 않는다
static std::vector<int> nums(const std::string& s) { std::vector<int> v; size_t i = 0; while (i < s.size() && !isdigit((unsigned char)s[i])) i++; while (i < s.size() && isdigit((unsigned char)s[i]) && v.size() < 4) { int n = 0; while (i < s.size() && isdigit((unsigned char)s[i]) && n < 100000) n = n * 10 + (s[i++] - '0'); v.push_back(n); if (i < s.size() && s[i] == '.') i++; else break; } return v; }
static bool newer(const std::string& a, const std::string& b) { auto x = nums(a), y = nums(b); if (x.empty()) return false; x.resize(4); y.resize(4); return x > y; } // "v0.10.0"은 "0.9.0"보다 새 버전이다
static void save() { saveBin(dataDir() + L"\\update.bin", K); }
static void check() {
  int s = st; if (!can() || s == CHECKING || s == LOADING || s == STARTED) return; st = CHECKING;
  std::thread([] {
    auto fail = [](const std::string& e) { { std::lock_guard<std::mutex> l(m); g_msg = e; } st = FAILED; sgLog("Update check failed: %s", e.c_str()); wake(); };
    std::string body, err; if (!netGet(api(), {"Accept: application/vnd.github+json"}, body, err, 20)) return fail(err);
    bool ok = false; Js v = Js::parse(body, &ok); std::string tag = v["tag_name"].str(), page = v["html_url"].str(), url, sha; long long size = 0; if (!ok || tag.empty()) return fail("Unexpected answer");
    for (const Js& a : v["assets"].a) if (a["name"].str() == BBR_SETUP) { url = a["browser_download_url"].str(); size = (long long)a["size"].num(); sha = a["digest"].str(); }
    if (sha.rfind("sha256:", 0) == 0) sha = sha.substr(7); else sha.clear(); if (url.rfind(site(), 0) != 0) url.clear(); if (page.rfind(site(), 0) != 0) page.clear();
    if (!newer(tag, BBR_VERSION) || url.empty()) { st = LATEST; wake(); return; } /* 설치 파일이 없는 릴리스는 알리지 않는다 */
    while (!tag.empty() && !isdigit((unsigned char)tag[0])) tag.erase(0, 1);
    { std::lock_guard<std::mutex> l(m); g_ver = tag; g_page = page; g_url = url; g_sha = sha; g_size = size; g_msg.clear(); } hide = false; st = NEWER; sgLog("New version %s is available", tag.c_str()); wake(); }).detach(); }
static void load() {
  if (st != NEWER) return; st = LOADING; got = 0;
  std::thread([] {
    std::string url, sha; long long size; { std::lock_guard<std::mutex> l(m); url = g_url; sha = g_sha; size = g_size; g_msg.clear(); }
    auto fail = [](const std::string& e) { { std::lock_guard<std::mutex> l(m); g_msg = e; } hide = false; st = NEWER; sgLog("Update failed: %s", e.c_str()); wake(); }; /* 안내 줄에 이유를 적고 다시 누를 수 있게 둔다 */
    std::string body, err; if (!netGet(url, {}, body, err, 3600, &got)) return fail(err);
    if (size > 0 && (long long)body.size() != size) return fail("The download is incomplete"); if (!sha.empty() && sha256Hex(body) != sha) return fail("The downloaded file does not match the release");
    if (body.size() < 4096 || body[0] != 'M' || body[1] != 'Z') return fail("The downloaded file is not a setup program");
    wchar_t t[MAX_PATH]; GetTempPathW(MAX_PATH, t); std::wstring d = std::wstring(t) + L"BlackBoxRender_Update"; CreateDirectoryW(d.c_str(), nullptr); std::wstring f = d + L"\\" + u2w(BBR_SETUP);
    { std::ofstream o(f.c_str(), std::ios::binary | std::ios::trunc); o.write(body.data(), (std::streamsize)body.size()); o.close(); if (!o.good()) return fail("Cannot save the setup file"); }
    if ((INT_PTR)ShellExecuteW(nullptr, L"open", f.c_str(), nullptr, d.c_str(), SW_SHOWNORMAL) <= 32) return fail("Cannot start the setup file");
    st = STARTED; sgLog("Update: setup started"); wake(); }).detach(); }
// 창 맨 위의 안내 줄. 새 버전이 있을 때만 나온다
static void bar(float em) {
  int s = st; if (hide || (s != NEWER && s != LOADING && s != STARTED)) return; std::string ver, page, msg; long long size; { std::lock_guard<std::mutex> l(m); ver = g_ver; page = g_page; msg = g_msg; size = g_size; }
  ImGui::PushStyleColor(ImGuiCol_ChildBg, {.13f, .24f, .36f, 1}); ImGui::BeginChild("upd", {0, em * 2.3f}, 0, ImGuiWindowFlags_NoScrollbar); ImGui::SetCursorPos({em * .7f, em * .4f}); ImGui::AlignTextToFramePadding();
  if (s == NEWER) {
    ImGui::Text("New version %s is available (installed: %s)", ver.c_str(), BBR_VERSION); ImGui::SameLine(); if (primary("Update Now")) load(); ImGui::SetItemTooltip("Downloads the new setup file and starts it. Save your work first: 3ds Max must be closed to install");
    if (!page.empty()) { ImGui::SameLine(); if (ImGui::Button("What's New")) ShellExecuteW(g_wnd, L"open", u2w(page).c_str(), nullptr, nullptr, SW_SHOWNORMAL); } ImGui::SameLine(); if (ImGui::Button("Later")) hide = true; ImGui::SetItemTooltip("Hides this line until the window is opened next time");
    if (!msg.empty()) { ImGui::SameLine(); ImGui::PushStyleColor(ImGuiCol_Text, {1, .62f, .5f, 1}); ImGui::Text("Update failed: %s", T(msg.c_str())); ImGui::PopStyleColor(); } }
  else if (s == LOADING) { long long g = got; if (size > 0) ImGui::Text("Downloading the update... %d%%", (int)std::min(100ll, g * 100 / size)); else ImGui::Text("Downloading the update... %d MB", (int)(g >> 20)); wake(); }
  else ImGui::TextUnformatted("The setup window has opened. Save your work, close 3ds Max and this window, then press Install.");
  ImGui::EndChild(); ImGui::PopStyleColor(); }
// 설정 탭의 칸
static void settings() {
  sect("Updates"); ImGui::Text("Installed version: %s", BBR_VERSION); if (!can()) return;
  if (ImGui::Checkbox("Check for a new version when this window opens", &K.on)) save(); ImGui::SetItemTooltip("Asks the download page for the latest version number. Nothing about you or your scenes is sent");
  int s = st; ImGui::BeginDisabled(s == CHECKING || s == LOADING || s == STARTED); if (ImGui::Button("Check for Updates Now", ImVec2(-FLT_MIN, 0))) { hide = false; if (s != NEWER) check(); } ImGui::EndDisabled();
  std::string ver, msg; { std::lock_guard<std::mutex> l(m); ver = g_ver; msg = g_msg; }
  if (s == CHECKING) ImGui::TextDisabled("Checking..."); else if (s == LATEST) ImGui::TextDisabled("You have the latest version."); else if (s == NEWER || s == LOADING || s == STARTED) ImGui::Text("New version %s is available (installed: %s)", ver.c_str(), BBR_VERSION); else if (s == FAILED) ImGui::TextWrapped("Could not check for a new version: %s", T(msg.c_str())); }
// 설정 탭의 정보 칸: 만든 사람, 찾아올 곳, 저작권, 함께 쓰는 소프트웨어
static void about(float em) {
  sect("About"); ::ImGui::TextUnformatted("BLACK BOX RENDER"); ImGui::TextDisabled("Version %s - GI renderer for 3ds Max", BBR_VERSION); ImGui::Spacing();
  auto row = [&](const char* k, const char* v, bool url) { ImGui::TextUnformatted(k); ImGui::SameLine(em * 7); if (!url) ::ImGui::TextUnformatted(v); else if (::ImGui::TextLink(v)) ShellExecuteW(g_wnd, L"open", u2w(std::string("https://") + v).c_str(), nullptr, nullptr, SW_SHOWNORMAL); };
  row("Creator", BBR_CREATOR, false); row("YouTube", BBR_YOUTUBE, true); row("Community", BBR_COMMUNITY, true); ImGui::Spacing(); ::ImGui::TextUnformatted(BBR_COPYRIGHT); ImGui::Spacing();
  ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled)); ImGui::TextWrapped("Open-source components: Intel Embree, Intel Open Image Denoise, oneTBB (Apache-2.0), Dear ImGui (MIT). GPU rendering uses NVIDIA OptiX.");
  ImGui::TextWrapped("3ds Max is a trademark of Autodesk, Inc. BLACK BOX RENDER is an independent product and is not affiliated with, sponsored or endorsed by Autodesk. V-Ray and Corona are trademarks of their owners."); ImGui::PopStyleColor(); }
}
