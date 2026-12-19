// 화면 글의 한국어·영어 전환. 아래 Gui는 글을 받는 ImGui 함수만 감싸서 번역하고 나머지는 그대로 쓴다
#pragma once
#include "../core/lang.h"
static bool& g_ko = lang::ko;
static std::unordered_map<std::string, std::string> g_tr, g_trId; // 준 글자의 주소가 한 화면을 그리는 동안 그대로여야 해서 화면 시작에서만 비운다
static const std::string& Ts(const std::string& s) { auto f = g_tr.find(s); return f != g_tr.end() ? f->second : g_tr[s] = lang::tr(s); }
static const char* T(const char* s) { return g_ko && s ? Ts(s).c_str() : s; }
// 이름이 바뀌어도 ImGui 안의 번호는 영어 이름으로 유지해서 열린 칸과 고른 탭이 그대로 남는다
static const char* Ti(const char* s) { if (!g_ko || !s || strstr(s, "##")) return s; const std::string& t = Ts(s); if (t == s) return s; auto& o = g_trId[s]; if (o.empty()) o = t + "###" + s; return o.c_str(); }
static void langTell(bool ko);
static void setLang(bool ko) { if (g_ko == ko) return; g_ko = ko; lang::save(); langTell(ko); }
static void langFrame() { static bool k = true; if (k != g_ko || g_tr.size() > 6000) { k = g_ko; g_tr.clear(); g_trId.clear(); } }
namespace Gui {
using namespace ImGui;
static std::string fv(const char* f, va_list a) { char b[4096]; vsnprintf(b, sizeof b, T(f), a); return strcmp(f, "%s") ? std::string(b) : std::string(T(b)); }
#define GF(Name) static void Name(const char* f, ...) { va_list a; va_start(a, f); std::string s = fv(f, a); va_end(a); ::ImGui::Name("%s", s.c_str()); }
GF(Text) GF(TextDisabled) GF(TextWrapped) GF(SetItemTooltip) GF(SetTooltip)
#undef GF
static void TextUnformatted(const char* s) { ::ImGui::TextUnformatted(T(s)); } static void SeparatorText(const char* s) { ::ImGui::SeparatorText(T(s)); }
static bool Button(const char* l, ImVec2 z = {}) { return ::ImGui::Button(Ti(l), z); } static bool SmallButton(const char* l) { return ::ImGui::SmallButton(Ti(l)); } static bool Checkbox(const char* l, bool* v) { return ::ImGui::Checkbox(Ti(l), v); } static bool RadioButton(const char* l, bool v) { return ::ImGui::RadioButton(Ti(l), v); }
static bool Selectable(const char* l, bool s = false, ImGuiSelectableFlags f = 0, ImVec2 z = {}) { return ::ImGui::Selectable(Ti(l), s, f, z); } static bool MenuItem(const char* l, const char* k = nullptr, bool s = false, bool e = true) { return ::ImGui::MenuItem(Ti(l), k, s, e); }
static bool TreeNode(const char* l) { return ::ImGui::TreeNode(Ti(l)); } static bool BeginTabItem(const char* l, bool* o = nullptr, ImGuiTabItemFlags f = 0) { return ::ImGui::BeginTabItem(Ti(l), o, f); }
static bool BeginCombo(const char* l, const char* v, ImGuiComboFlags f = 0) { return ::ImGui::BeginCombo(Ti(l), T(v), f); } static bool Combo(const char* l, int* v, const char* const n[], int c) { std::vector<const char*> q; for (int i = 0; i < c; i++) q.push_back(T(n[i])); return ::ImGui::Combo(Ti(l), v, q.data(), c); }
static bool InputTextWithHint(const char* l, const char* h, char* b, size_t n, ImGuiInputTextFlags f = 0) { return ::ImGui::InputTextWithHint(l, T(h), b, n, f); } static bool DragFloat3(const char* l, float* v, float s, float a, float b, const char* f) { return ::ImGui::DragFloat3(Ti(l), v, s, a, b, f); }
// 사용자가 붙인 이름은 번역하지 않는다
static bool SelectableRaw(const char* l, bool s, ImGuiSelectableFlags f = 0) { return ::ImGui::Selectable(l, s, f); } static bool MenuItemRaw(const char* l, bool s) { return ::ImGui::MenuItem(l, nullptr, s); } static void TextRaw(const char* s) { ::ImGui::TextUnformatted(s); }
}
#define ImGui Gui
static void langBtn() { if (::ImGui::Button(g_ko ? "EN" : "한글")) setLang(!g_ko); ::ImGui::SetItemTooltip("%s", g_ko ? "Switch to English" : "한국어로 바꾸기"); }
