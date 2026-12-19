// PBR 묶음 불러오기: 파일 이름으로 색, 거칠기, 금속, 법선 등을 알아보고 SkyMtl의 칸에 넣는다
#include "sky.h"
#include <commdlg.h>
#include <shlwapi.h>
#include <bitmap.h>
#if MAX_PRODUCT_YEAR_NUMBER >= 2024
#include <ColorManagement/IColorPipelineMgr.h>
#endif
#include <algorithm>
#include <maxscript/maxscript.h>
#include <modstack.h>
#include <set>

bool pickImages(HWND h, const wchar_t* title, std::vector<wstr>& out, bool multi) {
  std::vector<wchar_t> b(1 << 16); OPENFILENAMEW o{sizeof o}; o.hwndOwner = h; o.lpstrFile = b.data(); o.nMaxFile = (DWORD)b.size(); o.lpstrTitle = TW(title); wstr ff = lang::filter(L"Images\0*.jpg;*.jpeg;*.png;*.tif;*.tiff;*.tga;*.bmp;*.exr;*.hdr;*.webp;*.psd;*.dds\0All Files\0*.*\0"); o.lpstrFilter = ff.c_str(); o.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | (multi ? OFN_ALLOWMULTISELECT : 0);
  if (!GetOpenFileNameW(&o)) return false; const wchar_t* p = b.data(); wstr d = p; p += d.size() + 1; if (!*p) out.push_back(d); else for (; *p; p += wcslen(p) + 1) out.push_back(d + L"\\" + p); return true; }
// OCIO에서는 감마 대신 색공간 이름으로 정한다
static void dataSpace(BitmapInfo& bi) {
#if MAX_PRODUCT_YEAR_NUMBER >= 2024
  namespace CM = MaxSDK::ColorManagement; auto* cm = CM::IColorPipelineMgr::GetInstance(); auto* st = cm ? cm->Settings() : nullptr; if (!st || !st->IsOCIOBased()) return; MSTR n = st->GetDataColorSpaceName(); if (n.length()) bi.SetRequestedColorSpace(n, CM::ColSpaceSource::User);
#else
  (void)bi;
#endif
}
Texmap* bmpTex(const wstr& f, bool data) { // data = 색이 아닌 값(거칠기, 법선): 감마 1로 읽는다
  BitmapTex* t = NewDefaultBitmapTex(); if (!t) return nullptr; BitmapInfo bi(f.c_str()); if (data) { bi.SetCustomFlag(BMM_CUSTOM_GAMMA); bi.SetCustomGamma(1.f); dataSpace(bi); }
  t->SetMapName(f.c_str()); if (data) { t->SetBitmapInfo(bi); t->ReloadBitmapAndUpdate(); } // SetBitmap으로 넣으면 Displace 같은 기본 기능이 처음에 검게 읽는다
  wstr n = PathFindFileNameW(f.c_str()); t->SetName(n.substr(0, n.rfind(L'.')).c_str()); return t; }

enum Role { P_NONE = -1, P_BASE, P_ROUGH, P_GLOSS, P_METAL, P_NORMAL, P_BUMP, P_DISP, P_AO, P_OPAC, P_EMIT, P_SPEC, P_SSS, P_PACK, P_COUNT = P_PACK + 12 };
// 한 장에 여러 값을 담은 그림: 값마다 쓰는 채널(1 빨강, 2 초록, 3 파랑, 4 알파, 0 없음)
struct Pack { const wchar_t* n; int ao, ro, me, di; bool gloss; };
static const Pack packs[] = {{L"orm", 1, 2, 3, 0, false}, {L"arm", 1, 2, 3, 0, false}, {L"rma", 3, 1, 2, 0, false}, {L"rmo", 3, 1, 2, 0, false}, {L"mra", 3, 2, 1, 0, false}, {L"mrao", 3, 2, 1, 0, false}, {L"ord", 1, 2, 0, 3, false}, {L"ordp", 1, 2, 0, 3, false}, {L"ormh", 1, 2, 3, 4, false},
  {L"metallicroughness", 0, 2, 3, 0, false}, {L"metallicsmoothness", 0, 4, 1, 0, true}, {L"maskmap", 2, 4, 1, 0, true}};
static const std::map<wstr, int>& words() {
  static const std::map<wstr, int> m = [] { std::map<wstr, int> m; auto a = [&](int r, std::initializer_list<const wchar_t*> l) { for (auto* w : l) m[w] = r; };
    a(P_BASE, {L"basecolor", L"basecolour", L"basecol", L"basetexture", L"albedo", L"albedotransparency", L"alb", L"albd", L"diffuse", L"diffusecolor", L"diffusealbedo", L"diff", L"dif", L"dff", L"color", L"colour", L"maincolor", L"col", L"clr", L"bc", L"bcol", L"알베도", L"디퓨즈", L"색상", L"컬러"});
    a(P_ROUGH, {L"roughness", L"rough", L"rgh", L"rou", L"roughn", L"ruf", L"러프니스", L"거칠기"});
    a(P_GLOSS, {L"glossiness", L"gloss", L"glossy", L"gls", L"smoothness", L"smooth", L"reflectionglossiness", L"reflectglossiness", L"reflglossiness", L"reflgloss", L"광택"});
    a(P_METAL, {L"metallic", L"metalness", L"metal", L"metallness", L"metallicity", L"met", L"mtl", L"metl", L"mtlc", L"메탈릭", L"메탈", L"금속"});
    a(P_NORMAL, {L"normal", L"normals", L"nor", L"nrm", L"nrml", L"norm", L"nml", L"nmap", L"normalbump", L"tangentnormal", L"노멀", L"노말", L"법선"});
    a(P_BUMP, {L"bump", L"bmp", L"bumpiness", L"범프"});
    a(P_DISP, {L"displacement", L"displace", L"disp", L"dis", L"dsp", L"dpl", L"height", L"heightfield", L"hgt", L"hght", L"depth", L"parallax", L"relief", L"디스플레이스먼트", L"변위", L"높이"});
    a(P_AO, {L"ao", L"ambientocclusion", L"ambient", L"occlusion", L"occ", L"cavity"}); a(P_OPAC, {L"opacity", L"alpha", L"cutout", L"mask", L"opac", L"transparency"}); a(P_EMIT, {L"emissive", L"emission", L"emit", L"emissivecolor", L"emissioncolor", L"glow", L"selfillum"});
    a(P_SPEC, {L"specular", L"spec", L"specularlevel", L"specularcolor", L"reflection", L"refl"}); a(P_SSS, {L"translucency", L"transmission", L"sss", L"subsurface", L"scattering", L"thickness"});
    for (int i = 0; i < 12; i++) m[packs[i].n] = P_PACK + i; for (auto* w : {L"roughnessmetallic", L"metalroughness", L"metalnessroughness", L"metalrough", L"metallicrough", L"roughmetal"}) m[w] = P_PACK + 9; for (auto* w : {L"metalsmoothness", L"metallicsmooth", L"metallicgloss", L"metallicglossiness"}) m[w] = P_PACK + 10; for (auto* w : {L"occlusionroughnessmetallic", L"aoroughnessmetallic", L"aoroughmetal", L"occlusionroughnessmetalness"}) m[w] = P_PACK; return m; }(); return m; }
static bool ends(const wstr& s, const wstr& e) { return s.size() > e.size() && !s.compare(s.size() - e.size(), e.size(), e); }
static bool allDigit(const wstr& s) { if (s.empty()) return false; for (wchar_t c : s) if (c < L'0' || c > L'9') return false; return true; }
static int typo(const wstr& a, const wstr& b) { // 글자 빠짐, 더함, 바뀜, 앞뒤 바뀜의 수
  int n = (int)a.size(), m = (int)b.size(); if (abs(n - m) > 2) return 9; std::vector<std::vector<int>> d(n + 1, std::vector<int>(m + 1)); for (int i = 0; i <= n; i++) d[i][0] = i; for (int j = 0; j <= m; j++) d[0][j] = j;
  for (int i = 1; i <= n; i++) for (int j = 1; j <= m; j++) { d[i][j] = std::min({d[i - 1][j] + 1, d[i][j - 1] + 1, d[i - 1][j - 1] + (a[i - 1] != b[j - 1])}); if (i > 1 && j > 1 && a[i - 1] == b[j - 2] && a[i - 2] == b[j - 1]) d[i][j] = std::min(d[i][j], d[i - 2][j - 2] + 1); } return d[n][m]; }
// 낱말의 뜻. rest = 낱말에 붙어 있던 나머지(묶음 이름의 일부), weak = 짐작, dx = 1 DirectX, -1 OpenGL
static int roleOf(wstr s, wstr& rest, bool& weak, int& dx) {
  auto& m = words(); rest.clear(); weak = false; dx = 0; auto f = [&] { auto i = m.find(s); return i == m.end() ? (int)P_NONE : i->second; }; int r = f(); if (r >= 0) return r;
  size_t k = s.size(); while (k > 0 && iswdigit(s[k - 1])) k--; if (k < s.size() && k > 1) { rest = s.substr(k); s.resize(k); if ((r = f()) >= 0) return r; } // normal01
  for (auto* e : {L"maps", L"map", L"texture", L"tex"}) if (ends(s, e)) { s.resize(s.size() - wcslen(e)); if ((r = f()) >= 0) return r; break; }
  for (auto* e : {L"directx", L"opengl", L"ogl", L"gl", L"dx"}) if (ends(s, e)) { wstr t = s; s.resize(s.size() - wcslen(e)); r = f(); if (r == P_NORMAL) { dx = e[0] == L'd' ? 1 : -1; return r; } s = t; } // normalgl
  if (s.size() < 5) { rest.clear(); return P_NONE; } const wstr* b = nullptr; for (auto& q : m) if ((q.first.size() >= 5 || q.first == L"bump") && ends(s, q.first) && (!b || q.first.size() > b->size())) { b = &q.first; r = q.second; } if (b) { rest = s.substr(0, s.size() - b->size()) + rest; return r; } // woodalbedo
  int bd = 9; for (auto& q : m) if (q.first.size() >= 6 && q.first[0] == s[0]) { int d = typo(s, q.first); if (d <= (q.first.size() >= 9 ? 2 : 1) && d < bd) { bd = d; r = q.second; } } weak = r >= 0; if (r < 0) rest.clear(); return r; } // rougness 같은 오타
struct Cand { int role; wstr words; bool strong, tail, plain; wstr key; }; // words = 나머지 낱말(_로 구분), key = 띄어쓰기를 무시한 묶음 이름
static wstr tight(wstr s) { s.erase(std::remove(s.begin(), s.end(), L'_'), s.end()); return s; } // plain = 역할을 나타내는 말이 없어 색으로 본 것
struct PbrFile { wstr path; std::vector<Cand> c; bool dx = false; int fmt = -1; wstr res; };
static PbrFile parsePbr(const wstr& path) { // 파일 이름을 조각내 역할을 나타내는 말을 찾고, 나머지를 묶음 이름으로 쓴다
  PbrFile r; r.path = path; wstr n = PathFindFileNameW(path.c_str()), ex = PathFindExtensionW(n.c_str()); n = n.substr(0, n.size() - ex.size()); std::vector<wstr> w, v; wstr c; wchar_t pr = 0;
  for (wchar_t& q : ex) q = (wchar_t)towlower(q); static const wchar_t* good[] = {L".png", L".tif", L".tiff", L".exr", L".tga", L".jpg", L".jpeg", L".jpe", L".bmp", L".webp", L".psd", L".hdr", L".dds"}; for (int i = 0; i < 13; i++) if (ex == good[i]) r.fmt = 13 - i; if (r.fmt < 0) return r;
  for (size_t i = 0; i < n.size(); i++) { wchar_t ch = n[i]; bool sep = !iswalnum(ch), up = iswupper(ch) && (iswlower(pr) || iswdigit(pr) || (iswupper(pr) && i + 1 < n.size() && iswlower(n[i + 1]))); if ((sep || up) && !c.empty()) { w.push_back(c); c.clear(); } if (!sep) c += (wchar_t)towlower(ch); pr = ch; } if (!c.empty()) w.push_back(c);
  auto join = [&](const wchar_t* a, const wchar_t* b) { for (size_t i = 0; i + 1 < w.size(); i++) if (w[i] == a && w[i + 1] == b) { w[i] += w[i + 1]; w.erase(w.begin() + i + 1); } }; join(L"direct", L"x"); join(L"open", L"gl"); join(L"mask", L"map"); for (size_t i = 0; i + 1 < w.size(); i++) if (allDigit(w[i]) && (w[i + 1] == L"k" || w[i + 1] == L"bit")) { w[i] += w[i + 1]; w.erase(w.begin() + i + 1); }
  for (auto& s : w) { // 해상도, 비트 수처럼 파일마다 다를 수 있는 말은 묶음 이름에서 뺀다
    if (s == L"dx" || s == L"directx") { r.dx = true; continue; } if (s == L"gl" || s == L"opengl" || s == L"ogl") continue; size_t x = s.find(L'x'); bool rs = (s.size() > 1 && s.back() == L'k' && allDigit(s.substr(0, s.size() - 1))) || s == L"512" || s == L"1024" || s == L"2048" || s == L"4096" || s == L"8192" || (x != wstr::npos && x >= 3 && allDigit(s.substr(0, x)) && allDigit(s.substr(x + 1)));
    if (rs) { r.res = s; continue; } bool skip = false; for (auto* q : {L"8bit", L"16bit", L"32bit", L"raw", L"linear", L"srgb", L"lin", L"map", L"maps", L"tex", L"texture", L"textures", L"jpg", L"png", L"tif", L"tiff", L"exr", L"tga"}) skip |= s == q; if (!skip) v.push_back(s); }
  int nw = (int)v.size(); auto key = [&](int a, int b, const wstr& rest) { wstr k; for (int i = 0; i < nw; i++) { wstr s = i >= a && i <= b ? (i == b ? rest : wstr()) : v[i]; if (!s.empty()) { k += s; k += L'_'; } } return k; }; bool sure = false;
  for (int i = nw - 1; i >= 0; i--) for (int len = std::min(4, i + 1); len >= 1; len--) { wstr s, rest; for (int j = i - len + 1; j <= i; j++) s += v[j]; bool weak; int dx, q = roleOf(s, rest, weak, dx); if (q < 0 || (len > 1 && (weak || !rest.empty()))) continue; bool tail = true; for (int j = i + 1; j < nw; j++) tail &= allDigit(v[j]); if (dx > 0) r.dx = true; r.c.push_back({q, key(i - len + 1, i, rest), !weak, tail, false}); sure |= !weak && tail; break; }
  if (!sure && nw) { const wstr& s = v.back(); static const struct { wchar_t c; int r; } one[] = {{L'd', P_BASE}, {L'c', P_BASE}, {L'a', P_BASE}, {L'b', P_BASE}, {L'n', P_NORMAL}, {L'r', P_ROUGH}, {L'm', P_METAL}, {L'h', P_DISP}, {L'g', P_GLOSS}, {L'e', P_EMIT}, {L's', P_SPEC}}; if (s.size() == 1) for (auto& o : one) if (o.c == s[0]) r.c.push_back({o.r, key(nw - 1, nw - 1, L""), false, true, false}); // T_Wood_N
    r.c.push_back({P_BASE, key(-1, -1, L""), false, true, true}); }
  for (auto& q : r.c) q.key = tight(q.words); return r; }
// 묶음 이름이 조금 달라도 같은 재질인지: 같은 낱말의 비율. 번호가 다르면 다른 재질로 본다
static float alike(const wstr& a, const wstr& b) {
  auto sp = [](const wstr& s, std::set<wstr>& w, std::set<wstr>& n) { size_t i = 0, j; while ((j = s.find(L'_', i)) != wstr::npos) { wstr t = s.substr(i, j - i); (allDigit(t) ? n : w).insert(t); i = j + 1; } }; std::set<wstr> wa, na, wb, nb; sp(a, wa, na); sp(b, wb, nb); if (!na.empty() && !nb.empty() && na != nb) return 0; if (wa.empty() || wb.empty()) return 0; int c = 0; for (auto& s : wa) c += (int)wb.count(s); return (float)c / std::max(wa.size(), wb.size()); }

static bool within(const wstr& a, const wstr& b) { size_t i = 0, j; while ((j = a.find(L'_', i)) != wstr::npos) { if ((L"_" + b).find(L"_" + a.substr(i, j - i + 1)) == wstr::npos) return false; i = j + 1; } return !a.empty(); } // a의 낱말이 모두 b에 있다: 색만 다른 변형은 맵을 함께 쓴다
int loadPbr(Mtl* m, const wstr& path, bool hold) {
  if (!m || m->ClassID() != SKYMTL_CID) return 0; DWORD at = GetFileAttributesW(path.c_str()); if (at == INVALID_FILE_ATTRIBUTES) return 0; bool dir = (at & FILE_ATTRIBUTE_DIRECTORY) != 0; wstr full = path; std::replace(full.begin(), full.end(), L'/', L'\\'); wstr d = dir ? full : full.substr(0, full.find_last_of(L'\\')); while (d.size() > 3 && d.back() == L'\\') d.pop_back();
  std::vector<PbrFile> fs; int me0 = -1; WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW((d + L"\\*").c_str(), &fd);
  if (h != INVALID_HANDLE_VALUE) { do { if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue; PbrFile p = parsePbr(d + L"\\" + fd.cFileName); if (p.fmt < 0) continue; if (!dir && !_wcsicmp(p.path.c_str(), full.c_str())) me0 = (int)fs.size(); fs.push_back(p); } while (FindNextFileW(h, &fd)); FindClose(h); }
  if (!dir && me0 < 0) { PbrFile p = parsePbr(full); if (p.c.empty()) p.c.push_back({P_BASE, L"", false, true, true}); me0 = (int)fs.size(); fs.push_back(p); } else if (me0 >= 0 && fs[me0].c.empty()) fs[me0].c.push_back({P_BASE, L"", false, true, true});
  std::map<wstr, std::set<int>> roles; std::map<wstr, std::set<int>> real; for (auto& f : fs) for (auto& c : f.c) { roles[c.key].insert(c.role); if (!c.plain) real[c.key].insert(c.role); }
  wstr key, words; const Cand* mine = nullptr; int best = -1; // 고른 파일의 해석 가운데 짝이 가장 많은 것
  if (dir) { for (auto& s : roles) { int q = (int)s.second.size() * 2 + (real[s.first].count(P_BASE) ? 1 : 0); if (!real[s.first].empty() && q > best) { best = q; key = s.first; } } if (best < 0) return 0; for (auto& f : fs) for (auto& c : f.c) if (c.key == key) words = c.words; }
  else { for (auto& c : fs[me0].c) { int q = (int)roles[c.key].size() * 4 + (c.plain ? 2 : c.strong && c.tail ? 3 : 1); if (q > best) { best = q; mine = &c; } } key = mine->key; words = mine->words; }
  const PbrFile* g[P_COUNT] = {}; int gs[P_COUNT] = {}; wstr res = me0 >= 0 ? fs[me0].res : L"";
  auto offer = [&](int r, const PbrFile& f, int bonus) { int s = 1 + bonus + (r == P_NORMAL && f.dx ? 0 : 400) + (f.res == res ? 100 : 0) + (r == P_DISP && (f.fmt == 10 || f.fmt == 13 || f.fmt == 12 || f.fmt == 11) ? 50 : 0) + f.fmt; if (s > gs[r]) { gs[r] = s; g[r] = &f; } };
  for (auto& f : fs) for (auto& c : f.c) if (c.key == key && !(c.plain && real[key].count(P_BASE))) offer(c.role, f, c.strong ? 1000 : 0);
  bool anyPack = false; for (int i = P_PACK; i < P_COUNT; i++) anyPack |= g[i] != nullptr;
  { std::map<int, std::pair<float, const PbrFile*>> more; std::set<int> tie; // 이름이 조금 다른 나머지(wood_albedo와 wood_rough_v2)
    for (auto& f : fs) { bool used = false; for (auto* q : g) used |= q == &f; if (used) continue; for (auto& c : f.c) { if (c.plain || g[c.role] || (real[c.key].count(P_BASE) && !within(c.words, words) && !(c.role == P_BASE && real[c.key].size() == 1)) || (anyPack && (c.role >= P_PACK))) continue; float s = alike(words, c.words); if (s < .5f) continue; auto it = more.find(c.role); if (it == more.end() || s > it->second.first) { more[c.role] = {s, &f}; tie.erase(c.role); } else if (s == it->second.first) tie.insert(c.role); } }
    for (auto& q : more) if (!tie.count(q.first)) offer(q.first, *q.second.second, 0); }
  if (mine) g[mine->role] = &fs[me0]; // 직접 고른 파일이 우선
  int n = 0; for (auto* q : g) n += q != nullptr; if (!n) return 0; IParamBlock2* pb = m->GetParamBlock(0); Interface* ip = GetCOREInterface(); if (hold) theHold.Begin();
  auto tex = [&](int r, bool data) -> Texmap* { return g[r] ? bmpTex(g[r]->path, data) : nullptr; }; auto put = [&](int id, Texmap* t) { pb->SetValue(id, 0, t); };
  int pk = -1; for (int i = 0; i < 12 && pk < 0; i++) if (g[P_PACK + i]) pk = i; Pack K{}; Texmap* orm = nullptr; if (pk >= 0) { K = packs[pk]; orm = tex(P_PACK + pk, true); }
  auto chan = [&](int c) -> Texmap* { if (!orm || !c) return nullptr; Texmap* q = (Texmap*)ip->CreateInstance(TEXMAP_CLASS_ID, SKYCC_CID); q->GetParamBlock(0)->SetValue(SK_map, 0, orm); q->GetParamBlock(0)->SetValue(SK_channel, 0, c); return q; };
  bool useAO = pb->GetInt(SM_pbrAO) != 0; Texmap* base = tex(P_BASE, false); Texmap* ao = useAO ? (g[P_AO] ? tex(P_AO, true) : chan(K.ao)) : nullptr; if (base && ao) { Texmap* mu = (Texmap*)ip->CreateInstance(TEXMAP_CLASS_ID, Class_ID(RGBMULT_CLASS_ID, 0)); if (mu) { mu->SetSubTexmap(0, base); mu->SetSubTexmap(1, ao); base = mu; } }
  if (base) pb->SetValue(SM_baseMapAmount, 0, 1.f); put(SM_baseMap, base); bool gl = !g[P_ROUGH] && (g[P_GLOSS] || (K.ro && K.gloss)); pb->SetValue(SM_roughMode, 0, gl ? 1 : 0); put(SM_roughMap, g[P_ROUGH] ? tex(P_ROUGH, true) : g[P_GLOSS] ? tex(P_GLOSS, true) : chan(K.ro));
  Texmap* me = g[P_METAL] ? tex(P_METAL, true) : chan(K.me); put(SM_metalMap, me); if (!me) pb->SetValue(SM_metalness, 0, 0.f); put(SM_specMap, tex(P_SPEC, true));
  put(SM_normalMap, tex(P_NORMAL, true)); pb->SetValue(SM_normalFlipG, 0, g[P_NORMAL] && g[P_NORMAL]->dx ? 1 : 0); put(SM_bumpMap, tex(P_BUMP, true)); put(SM_dispMap, g[P_DISP] ? tex(P_DISP, true) : chan(K.di));
  put(SM_opacityMap, tex(P_OPAC, true)); Texmap* em = tex(P_EMIT, false); put(SM_emissionMap, em); pb->SetValue(SM_emission, 0, em ? 1.f : 0.f); put(SM_sssMap, tex(P_SSS, true));
  wstr nm = words; while (!nm.empty() && nm.back() == L'_') nm.pop_back(); if (!nm.empty()) m->SetName(nm.c_str()); setTiling(m); if (hold) theHold.Accept(L"Load PBR Maps"); m->NotifyDependents(FOREVER, PART_ALL, REFMSG_CHANGE);
  static const wchar_t* rn[] = {L"Color", L"Roughness", L"Glossiness", L"Metalness", L"Normal", L"Bump", L"Displacement", L"AO", L"Opacity", L"Emission", L"Specular", L"SSS"}; wstr l;
  for (int i = 0; i < P_COUNT; i++) if (g[i]) { if (!l.empty()) l += L", "; l += i < P_PACK ? rn[i] : L"Packed"; l += L" = "; l += PathFindFileNameW(g[i]->path.c_str()); if (i == P_AO && !useAO) l += L" (found, not used: the render computes it)"; } logMsg(L"PBR maps for %s: %s", nm.c_str(), l.c_str()); return n; }

// ---------------------------------------------------------------- 변위를 뷰포트에서 보기
// 잘게 나누는 수정자와 Displace 수정자를 얹는다. 화면에만 쓰고, 렌더할 때는 viewFree로 빼고 읽는다(두 번 움직이지 않게)
static const wchar_t* const kViewMod = L"BLACK BOX RENDER Viewport";
static const wchar_t* kViewScript = LR"MS((
 local m = getAnimByHandle %llu, pre = "BLACK BOX RENDER Viewport", r = 0, mm = units.decodeValue "1mm"
 local ns = for o in refs.dependentNodes m where superClassOf o == GeometryClass and findItem #("BlackBoxProxy", "BlackBoxScatter", "CProxy", "CoronaProxy", "VRayProxy", "Targetobject") ((classOf o.baseObject) as string) == 0 collect o
 fn mine o pre = (for d in o.modifiers where matchPattern d.name pattern:(pre + "*") collect d)
 local has = false; for o in ns do if (mine o pre).count > 0 do has = true
 undo "BLACK BOX RENDER Viewport Displacement" on (
  if has then ( for o in ns do ( for d in (mine o pre) do try (deleteModifier o d) catch () ); r = -1 )
  else for o in ns where (mine o pre).count == 0 do try (
   local b = nodeGetBoundingBox o o.transform, e = b[2] - b[1], a = 2 * (e.x * e.y + e.y * e.z + e.z * e.x), sc = (abs (o.scale.x * o.scale.y * o.scale.z)) ^ (1.0 / 3)
   local s = subdivide name:(pre + " Mesh"); addModifier o s; delete (snapshotAsMesh o); s.size = amax #(sqrt (3.3 * a / 120000.0), 0.0001); s.enabledInRenders = false
   local d = Displace name:(pre + " Displacement"); d.map = m.dispMap; d.useMap = true; d.lumCenterEnable = true; d.lumCenter = m.dispLevel; d.strength = m.dispAmount * mm / sc; addModifier o d; d.enabledInRenders = false
   local want = d.strength; try ( paramWire.connect m[#dispAmount] d[#strength] ("Height_Map * " + (mm / sc) as string) ) catch (); if abs (d.strength - want) > 0.01 * abs want do ( d.strength.controller = bezier_float(); d.strength = want )
   r += 1 ) catch () )
 completeRedraw(); r ))MS";
int dispView(Mtl* m) { // 켠 물체 수, 껐으면 -1, 쓰는 물체가 없으면 0
  wchar_t s[8192]; swprintf_s(s, kViewScript, (unsigned long long)Animatable::GetHandleByAnim(m)); FPValue r; try { if (!ExecuteMAXScriptScript(s, MAXScript::ScriptSource::NonEmbedded, TRUE, &r)) return 0; } catch (...) { return 0; } return r.type == TYPE_INT ? r.i : 0; }
Object* viewFree(INode* n, TimeValue t, Object* ob) { // 화면용 수정자를 뺀 물체
  Object* o = n->GetObjectRef(); if (!o || o->SuperClassID() != GEN_DERIVOB_CLASS_ID) return ob; IDerivedObject* d = (IDerivedObject*)o; int k = 0; while (k < d->NumModifiers() && !wcsncmp(d->GetModifier(k)->GetName(false).data(), kViewMod, wcslen(kViewMod))) k++;
  if (!k) return ob; Object* q = d->GetObjRef(); ObjectState os = k < d->NumModifiers() || !q ? d->Eval(t, k) : q->Eval(t); /* 남는 수정자가 없을 때 Eval(t, k)는 맨 위 결과를 돌려준다 */ return os.obj ? os.obj : ob; }
