// BLACK BOX 장면 파일(.bbscene): 물체(메시), 재질과 맵, 조명, 카메라, 렌더 설정, 그리고 연결된 그림 파일을 파일 하나에 담는다.
// .max와 달리 3ds Max의 내부 형식에 기대지 않는다. 설정값은 이름으로 적은 JSON이고 메시와 그림은 덩어리로 붙어 있어, 같은 엔진을 쓰는 다른 프로그램(JOYCG 3D)도 읽을 수 있다.
// 파일 구조: "BBSCENE\0", 버전(u32), 그 뒤로 덩어리 { 꼬리표 4글자, 번호(u32), 크기(u64), 내용 }. JSON(번호 0)은 맨 끝에 온다.
//   JSON: 장면 설명, MESH: 메시 하나, FILE: 그림·IES·프록시 파일 원본, BLOB: 설정값으로 적을 수 없는 값(렌더 창 보정, 스캐터의 손 배치)
// 수정자가 있는 물체는 결과 모양(Editable Poly)으로 저장한다. Displace 수정자는 굽지 않고 그 물체 재질의 Displacement 맵으로 옮긴다.
#include "sky.h"
#include "bmpmap.h"
#include "../core/version.h"
#include <polyobj.h>
#include <mnmesh.h>
#include <MNNormalSpec.h>
#include <modstack.h>
#include <dummy.h>
#include <ilayer.h>
#include <ilayermanager.h>
#include <commdlg.h>
#include <shlwapi.h>
#include <io.h>

namespace {
// ---------------------------------------------------------------- JSON
struct J {
  enum T { NUL, NUM, STR, ARR, OBJ, BOO } t = NUL; double n = 0; std::string s; std::vector<J> a; std::vector<std::pair<std::string, J>> o;
  J& operator[](const char* k) { t = OBJ; for (auto& q : o) if (q.first == k) return q.second; o.push_back({k, J()}); return o.back().second; }
  const J* get(const char* k) const { if (t != OBJ) return nullptr; for (auto& q : o) if (q.first == k) return &q.second; return nullptr; }
  double num(const char* k, double d = 0) const { const J* v = get(k); return v && (v->t == NUM || v->t == BOO) ? v->n : d; }
  int i(const char* k, int d = 0) const { return (int)num(k, d); }
  void push(J v) { t = ARR; a.push_back(std::move(v)); }
};
std::string u8(const wstr& w) { if (w.empty()) return ""; int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr); std::string s(n, 0); WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, nullptr, nullptr); return s; }
wstr w16(const std::string& s) { if (s.empty()) return L""; int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0); wstr w(n, 0); MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n); return w; }
J jn(double v) { J j; j.t = J::NUM; j.n = v; return j; }
J jb(bool v) { J j; j.t = J::BOO; j.n = v ? 1 : 0; return j; }
J js(const wstr& v) { J j; j.t = J::STR; j.s = u8(v); return j; }
J jarr(const float* f, int n) { J j; j.t = J::ARR; for (int k = 0; k < n; k++) j.a.push_back(jn(f[k])); return j; }
void jstr(const std::string& s, std::string& out) {
  out += '"'; for (unsigned char c : s) { if (c == '"') out += "\\\""; else if (c == '\\') out += "\\\\"; else if (c == '\n') out += "\\n"; else if (c == '\r') out += "\\r"; else if (c == '\t') out += "\\t"; else if (c < 32) { char b[8]; sprintf_s(b, "\\u%04x", c); out += b; } else out += (char)c; } out += '"'; }
void jwrite(const J& j, std::string& out) {
  switch (j.t) {
    case J::NUL: out += "null"; break; case J::BOO: out += j.n ? "true" : "false"; break;
    case J::NUM: { char b[40]; if (j.n == floor(j.n) && fabs(j.n) < 1e15) sprintf_s(b, "%.0f", j.n); else sprintf_s(b, "%.9g", j.n); out += b; break; }
    case J::STR: jstr(j.s, out); break;
    case J::ARR: out += '['; for (size_t k = 0; k < j.a.size(); k++) { if (k) out += ','; jwrite(j.a[k], out); } out += ']'; break;
    case J::OBJ: out += '{'; for (size_t k = 0; k < j.o.size(); k++) { if (k) out += ','; jstr(j.o[k].first, out); out += ':'; jwrite(j.o[k].second, out); } out += '}'; break; } }
struct JP {
  const char* p; const char* e; bool bad = false;
  void ws() { while (p < e && (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t')) p++; }
  void utf(unsigned c, std::string& s) { if (c < 0x80) s += (char)c; else if (c < 0x800) { s += (char)(0xC0 | (c >> 6)); s += (char)(0x80 | (c & 63)); } else if (c < 0x10000) { s += (char)(0xE0 | (c >> 12)); s += (char)(0x80 | ((c >> 6) & 63)); s += (char)(0x80 | (c & 63)); } else { s += (char)(0xF0 | (c >> 18)); s += (char)(0x80 | ((c >> 12) & 63)); s += (char)(0x80 | ((c >> 6) & 63)); s += (char)(0x80 | (c & 63)); } }
  unsigned hex4() { unsigned v = 0; for (int k = 0; k < 4 && p < e; k++, p++) { char c = *p; v = v * 16 + (c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : 0); } return v; }
  std::string str() { std::string s; p++; while (p < e && *p != '"') { if (*p == '\\' && p + 1 < e) { p++; char c = *p++; if (c == 'n') s += '\n'; else if (c == 'r') s += '\r'; else if (c == 't') s += '\t'; else if (c == 'b') s += '\b'; else if (c == 'f') s += '\f'; else if (c == 'u') { unsigned u = hex4(); if (u >= 0xD800 && u < 0xDC00 && p + 1 < e && p[0] == '\\' && p[1] == 'u') { p += 2; unsigned lo = hex4(); u = 0x10000 + ((u - 0xD800) << 10) + (lo - 0xDC00); } utf(u, s); } else s += c; } else s += *p++; } if (p < e) p++; else bad = true; return s; }
  J val(int depth = 0) {
    J j; ws(); if (p >= e || depth > 64) { bad = true; return j; }
    if (*p == '{') { p++; j.t = J::OBJ; ws(); if (p < e && *p == '}') { p++; return j; } while (p < e && !bad) { ws(); if (p >= e || *p != '"') { bad = true; break; } std::string k = str(); ws(); if (p >= e || *p != ':') { bad = true; break; } p++; j.o.push_back({k, val(depth + 1)}); ws(); if (p < e && *p == ',') { p++; continue; } if (p < e && *p == '}') { p++; break; } bad = true; } return j; }
    if (*p == '[') { p++; j.t = J::ARR; ws(); if (p < e && *p == ']') { p++; return j; } while (p < e && !bad) { j.a.push_back(val(depth + 1)); ws(); if (p < e && *p == ',') { p++; continue; } if (p < e && *p == ']') { p++; break; } bad = true; } return j; }
    if (*p == '"') { j.t = J::STR; j.s = str(); return j; }
    if (e - p >= 4 && !strncmp(p, "true", 4)) { p += 4; return jb(true); } if (e - p >= 5 && !strncmp(p, "false", 5)) { p += 5; return jb(false); } if (e - p >= 4 && !strncmp(p, "null", 4)) { p += 4; return j; }
    char* q = nullptr; double v = strtod(p, &q); if (q == p) { bad = true; return j; } p = q; return jn(std::isfinite(v) ? v : 0); } };

// ---------------------------------------------------------------- 파일 덩어리
const char kMagic[8] = {'B', 'B', 'S', 'C', 'E', 'N', 'E', 0}; const uint32_t kVersion = 1;
struct Pack {
  FILE* f = nullptr; bool bad = false; ~Pack() { if (f) fclose(f); }
  bool create(const wstr& p) { f = _wfopen(p.c_str(), L"wb"); if (!f) return false; fwrite(kMagic, 1, 8, f); fwrite(&kVersion, 4, 1, f); return true; }
  void head(const char* tag, uint32_t id, uint64_t n) { fwrite(tag, 1, 4, f); fwrite(&id, 4, 1, f); fwrite(&n, 8, 1, f); }
  void chunk(const char* tag, uint32_t id, const void* d, uint64_t n) { head(tag, id, n); if (n && fwrite(d, 1, (size_t)n, f) != (size_t)n) bad = true; }
  bool file(uint32_t id, const wstr& p, uint64_t& size) { FILE* s = _wfopen(p.c_str(), L"rb"); if (!s) return false; _fseeki64(s, 0, SEEK_END); size = (uint64_t)_ftelli64(s); _fseeki64(s, 0, SEEK_SET); head("FILE", id, size); std::vector<BYTE> b(1 << 20); uint64_t left = size; while (left) { size_t k = fread(b.data(), 1, (size_t)std::min<uint64_t>(left, b.size()), s); if (!k) break; if (fwrite(b.data(), 1, k, f) != k) { bad = true; break; } left -= k; } if (left) { bad = true; std::fill(b.begin(), b.end(), (BYTE)0); while (left) { size_t k = (size_t)std::min<uint64_t>(left, b.size()); fwrite(b.data(), 1, k, f); left -= k; } } fclose(s); return true; }
  bool close() { if (!f) return false; bool ok = !bad && !ferror(f); if (fclose(f)) ok = false; f = nullptr; return ok; } };
struct Unpack {
  FILE* f = nullptr; struct C { uint64_t off, size; }; std::map<std::pair<uint32_t, uint32_t>, C> idx; ~Unpack() { if (f) fclose(f); }
  static uint32_t tg(const char* t) { uint32_t v; memcpy(&v, t, 4); return v; }
  int open(const wstr& p) { /* 0: 됨, 1: 열 수 없음, 2: 이 형식이 아님, 3: 더 새 판의 파일 */
    f = _wfopen(p.c_str(), L"rb"); if (!f) return 1; char m[8]; uint32_t v = 0; if (fread(m, 1, 8, f) != 8 || memcmp(m, kMagic, 8) || fread(&v, 4, 1, f) != 1) return 2; if (v > kVersion) return 3;
    _fseeki64(f, 0, SEEK_END); uint64_t end = (uint64_t)_ftelli64(f), at = 12;
    while (at + 16 <= end) { _fseeki64(f, (long long)at, SEEK_SET); char t[4]; uint32_t id; uint64_t n; if (fread(t, 1, 4, f) != 4 || fread(&id, 4, 1, f) != 1 || fread(&n, 8, 1, f) != 1) break; at += 16; if (n > end - at) return 2; idx[{tg(t), id}] = {at, n}; at += n; }
    return idx.count({tg("JSON"), 0}) ? 0 : 2; }
  bool read(const char* tag, uint32_t id, std::vector<BYTE>& b) { auto it = idx.find({tg(tag), id}); if (it == idx.end()) return false; b.resize((size_t)it->second.size); _fseeki64(f, (long long)it->second.off, SEEK_SET); return b.empty() || fread(b.data(), 1, b.size(), f) == b.size(); }
  bool extract(uint32_t id, const wstr& dst) { auto it = idx.find({tg("FILE"), id}); if (it == idx.end()) return false; WIN32_FILE_ATTRIBUTE_DATA a; if (GetFileAttributesExW(dst.c_str(), GetFileExInfoStandard, &a) && (((uint64_t)a.nFileSizeHigh << 32) | a.nFileSizeLow) == it->second.size) return true; /* 이미 꺼내 둔 파일 */
    FILE* o = _wfopen(dst.c_str(), L"wb"); if (!o) return false; _fseeki64(f, (long long)it->second.off, SEEK_SET); std::vector<BYTE> b(1 << 20); uint64_t left = it->second.size; bool ok = true; while (left && ok) { size_t k = fread(b.data(), 1, (size_t)std::min<uint64_t>(left, b.size()), f); if (!k || fwrite(b.data(), 1, k, o) != k) ok = false; left -= k; } fclose(o); return ok; } };
struct Buf {
  std::vector<BYTE> b; size_t at = 0; bool bad = false;
  void put(const void* p, size_t n) { if (n) { size_t k = b.size(); b.resize(k + n); memcpy(&b[k], p, n); } } void u(uint32_t v) { put(&v, 4); } void fl(float v) { put(&v, 4); }
  bool get(void* p, size_t n) { if (bad || n > b.size() - at) { bad = true; memset(p, 0, n); return false; } memcpy(p, &b[at], n); at += n; return true; } uint32_t u() { uint32_t v = 0; get(&v, 4); return v; } };

// 담고 꺼내는 파일의 종류. 목록 파일(.ifl)이나 실행되는 파일은 넣지 않는다. 이름에 숨은 흐름(:)이나 장치 이름이 있으면 받지 않는다
bool packable(const wstr& n) {
  if (n.empty() || n.size() > 200 || n.back() == L'.' || n.back() == L' ') return false; for (wchar_t c : n) if (c < 32 || wcschr(L":*?\"<>|/\\", c)) return false;
  const wstr st = n.substr(0, n.find(L'.')); for (const wchar_t* q : {L"con", L"prn", L"aux", L"nul"}) if (!_wcsicmp(st.c_str(), q)) return false; if (st.size() == 4 && (!_wcsnicmp(st.c_str(), L"com", 3) || !_wcsnicmp(st.c_str(), L"lpt", 3)) && !iswalpha(st[3])) return false;
  static const wchar_t* k[] = {L".png", L".jpg", L".jpeg", L".jpe", L".jfif", L".bmp", L".dib", L".tga", L".vda", L".icb", L".vst", L".tif", L".tiff", L".exr", L".fxr", L".hdr", L".hdri", L".pic", L".psd", L".psb", L".webp", L".dds", L".gif", L".jp2", L".j2k", L".jxr", L".avif", L".heic", L".rgb", L".rgba", L".sgi", L".bw", L".cin", L".dpx", L".rla", L".rpf", L".iff", L".vrimg", L".cxr", L".tx", L".tex", L".ies", L".bbproxy", L".skyproxy", L".vrmesh", L".cgeo", L".avi", L".mov", L".mp4"};
  const wchar_t* ex = PathFindExtensionW(n.c_str()); for (const wchar_t* q : k) if (!_wcsicmp(ex, q)) return true; return false; }
bool ours(Class_ID c) { return (c.PartA() & 0xffffff00u) == 0x53674d00u; }
bool pathLike(const wstr& s) { return s.size() > 3 && ((s[1] == L':' && (s[2] == L'\\' || s[2] == L'/')) || (s[0] == L'\\' && s[1] == L'\\')) && PathFileExistsW(s.c_str()) && !PathIsDirectoryW(s.c_str()); }
wstr lower(wstr s) { for (auto& c : s) c = (wchar_t)towlower(c); return s; }
void rows(const Matrix3& m, float* f) { for (int r = 0; r < 4; r++) { Point3 p = m.GetRow(r); f[r * 3] = p.x; f[r * 3 + 1] = p.y; f[r * 3 + 2] = p.z; } }
Matrix3 mat(const J* j) { Matrix3 m(1); if (j && j->t == J::ARR && j->a.size() == 12) for (int r = 0; r < 4; r++) m.SetRow(r, Point3((float)j->a[r * 3].n, (float)j->a[r * 3 + 1].n, (float)j->a[r * 3 + 2].n)); return m; }
const Class_ID kPoly(POLYOBJ_CLASS_ID, 0), kMaxDisplace(DISPLACEOSM_CLASS_ID, 0), kBmTex(BMTEX_CLASS_ID, 0), kMulti(MULTI_CLASS_ID, 0);

// ---------------------------------------------------------------- 저장
ReferenceTarget* subOf(ReferenceTarget* r, SClass_ID sc) { for (int k = 0; k < r->NumRefs(); k++) { RefTargetHandle q = r->GetReference(k); if (q && q->SuperClassID() == sc) return q; } return nullptr; }   /* 맵 안에 든 Output·좌표 부품 */
wstr tempLib() { static int n = 0; wchar_t d[MAX_PATH] = L"", q[MAX_PATH + 60]; GetTempPathW(MAX_PATH, d); swprintf_s(q, L"%sbbscene_%u_%d.mat", d, GetCurrentProcessId(), ++n); return q; }
bool slurp(const wstr& p, std::vector<BYTE>& b) { FILE* s = _wfopen(p.c_str(), L"rb"); if (!s) return false; _fseeki64(s, 0, SEEK_END); const long long n = _ftelli64(s); _fseeki64(s, 0, SEEK_SET); b.resize(n > 0 ? (size_t)n : 0); const bool ok = b.empty() || fread(b.data(), 1, b.size(), s) == b.size(); fclose(s); return ok; }
struct Saver {
  Interface* ip = GetCOREInterface(); TimeValue t = ip->GetTime(); Pack pk; std::vector<wstr> warn; std::set<wstr> warned;
  std::vector<INode*> nodes; std::map<INode*, int> nodeId; std::map<std::pair<ReferenceTarget*, const void*>, int> thingId; J things; J files; std::map<wstr, int> fileId; std::set<wstr> fileNames; std::map<wstr, bool> missing; uint64_t fileBytes = 0; uint32_t blobN = 0, meshN = 0; int nMesh = 0, nMtl = 0;
  struct Disp { Texmap* map = nullptr; float amtMm = 0, level = 0; }; std::map<INode*, Disp> disp; const Disp* cur = nullptr; std::vector<Modifier*> off;
  std::map<std::pair<const void*, uint64_t>, int> meshId;
  void why(const wstr& s) { if (warned.insert(s).second) warn.push_back(s); }
  uint32_t blob(const void* d, size_t n) { pk.chunk("BLOB", ++blobN, d, n); return blobN; }

  J fileRef(const wstr& p) {
    if (p.empty()) return js(L""); wstr full = PathFileExistsW(p.c_str()) && !PathIsDirectoryW(p.c_str()) ? p : findFile(p); if (full.empty() || !PathFileExistsW(full.c_str()) || PathIsDirectoryW(full.c_str())) { why(L"Image file not found: " + p); J o; o["path"] = js(p); return o; }
    if (!packable(PathFindFileNameW(full.c_str()))) { why(L"This file type is not put into the scene file: " + p); J o; o["path"] = js(p); return o; }
    wstr key = lower(full); auto it = fileId.find(key); int id; if (it != fileId.end()) id = it->second; else {
      id = (int)fileId.size() + 1; wstr nm = PathFindFileNameW(full.c_str()), stem = nm, ext; size_t d = nm.rfind(L'.'); if (d != wstr::npos) { stem = nm.substr(0, d); ext = nm.substr(d); } for (int k = 2; !fileNames.insert(lower(nm)).second; k++) nm = stem + L"_" + std::to_wstring(k) + ext; /* 폴더가 달라 이름이 겹치는 파일 */
      uint64_t sz = 0; if (!pk.file((uint32_t)id, full, sz)) { why(L"Image file not found: " + p); J o; o["path"] = js(p); return o; } fileId[key] = id; fileBytes += sz; J f; f["id"] = jn(id); f["name"] = js(nm); f["size"] = jn((double)sz); files.push(f); }
    J o; o["file"] = jn(id); return o; }
  J ref(ReferenceTarget* r) { if (!r) return J(); J o; o["ref"] = jn(thing(r)); return o; }
  bool val(IParamBlock2* pb, ParamID id, int type, int i, J& out) {
    switch ((int)base_type((ParamType2)type)) {
      case TYPE_FLOAT: case TYPE_ANGLE: case TYPE_PCNT_FRAC: case TYPE_WORLD: case TYPE_COLOR_CHANNEL: out = jn(pb->GetFloat(id, t, i)); return true;
      case TYPE_INT: case TYPE_RADIOBTN_INDEX: case TYPE_INDEX: case TYPE_TIMEVALUE: out = jn(pb->GetInt(id, t, i)); return true;
      case TYPE_BOOL: out = jb(pb->GetInt(id, t, i) != 0); return true;
      case TYPE_RGBA: case TYPE_POINT3: case TYPE_HSV: { Point3 p = pb->GetPoint3(id, t, i); float f[3] = {p.x, p.y, p.z}; out = jarr(f, 3); return true; }
      case TYPE_FRGBA: case TYPE_POINT4: { Point4 p = pb->GetPoint4(id, t, i); float f[4] = {p.x, p.y, p.z, p.w}; out = jarr(f, 4); return true; }
      case TYPE_POINT2: { Point2 p = pb->GetPoint2(id, t, i); float f[2] = {p.x, p.y}; out = jarr(f, 2); return true; }
      case TYPE_MATRIX3: { float f[12]; rows(pb->GetMatrix3(id, t, i), f); out = jarr(f, 12); return true; }
      case TYPE_STRING: { const MCHAR* s = pb->GetStr(id, t, i); if (!s) { out = J(); return true; } /* 비어 있는 칸과 빈 글자는 다르다. IES 칸에 빈 글자를 넣으면 조명이 꺼진다 */ wstr w = s; out = pathLike(w) ? fileRef(w) : js(w); return true; }
      case TYPE_FILENAME: { const MCHAR* s = pb->GetAssetUser(id, t, i).GetFileName().data(); wstr w = s ? s : L""; out = w.empty() ? J() : fileRef(w); return true; }
      case TYPE_BITMAP: { PBBitmap* b = pb->GetBitmap(id, t, i); const MCHAR* s = b ? b->bi.Name() : nullptr; out = s && *s ? fileRef(s) : J(); return true; }
      case TYPE_TEXMAP: out = ref(pb->GetTexmap(id, t, i)); return true;
      case TYPE_MTL: out = ref(pb->GetMtl(id, t, i)); return true;
      case TYPE_REFTARG: { ReferenceTarget* r = pb->GetReferenceTarget(id, t, i); out = r && (r->SuperClassID() == MATERIAL_CLASS_ID || r->SuperClassID() == TEXMAP_CLASS_ID) ? ref(r) : J(); return true; }
      case TYPE_INODE: { INode* n = pb->GetINode(id, t, i); auto it = nodeId.find(n); out = J(); if (n && it != nodeId.end()) out["node"] = jn(it->second); return true; } }
    return false; }
  static J* param(J& o, const char* name) { J* bl = nullptr; for (auto& q : o.o) if (q.first == "blocks") bl = &q.second; if (!bl) return nullptr; for (auto& b : bl->a) for (auto& q : b.o) if (q.first == "p") for (auto& v : q.second.o) if (v.first == name) return &v.second; return nullptr; }
  std::vector<std::unique_ptr<SingleRefMaker>> stand; ~Saver() { theHold.Suspend(); stand.clear(); theHold.Resume(); }   /* 저장하는 동안만 쓰는 대신 맵 */
  int thing(ReferenceTarget* r) {
    if (!r) return 0;
    if (r->SuperClassID() == TEXMAP_CLASS_ID && !ours(r->ClassID())) { /* 3ds Max의 Noise, Smoke, Gradient는 같은 무늬의 우리 맵으로 바꿔 적는다. 그러면 여는 쪽이 3ds Max 맵 데이터를 읽지 않아도 된다 */
      auto k0 = std::make_pair(r, (const void*)nullptr); auto i0 = thingId.find(k0); if (i0 != thingId.end()) return i0->second; theHold.Suspend(); Texmap* z = bbProc((Texmap*)r, t); if (z) { stand.emplace_back(new SingleRefMaker); stand.back()->SetRef(z); } theHold.Resume(); if (z) { int id = thing(z); thingId[k0] = id; return id; } }
    const bool isMtl = r->SuperClassID() == MATERIAL_CLASS_ID; auto key = std::make_pair(r, (const void*)(isMtl ? cur : nullptr)); auto it = thingId.find(key); if (it != thingId.end()) return it->second;
    const int id = (int)things.a.size() + 1; thingId[key] = id; things.push(J()); J o; Class_ID c = r->ClassID(); MSTR cn; r->GetClassName(cn MX_EN);
    o["id"] = jn(id); o["super"] = jn((double)r->SuperClassID()); J ca; ca.push(jn((double)c.PartA())); ca.push(jn((double)c.PartB())); o["class"] = ca; o["className"] = js(cn.data());
    if (isMtl || r->SuperClassID() == TEXMAP_CLASS_ID) { o["name"] = js(((MtlBase*)r)->GetName().data()); if (isMtl) nMtl++; }
    J bl; bl.t = J::ARR;
    for (int b = 0; b < r->NumParamBlocks(); b++) { IParamBlock2* pb = r->GetParamBlock(b); if (!pb) continue; J jblk; jblk["id"] = jn(pb->ID()); J p; p.t = J::OBJ;
      for (int k = 0; k < pb->NumParams(); k++) { ParamID pid = pb->IndextoID(k); const ParamDef& d = pb->GetParamDef(pid); if (!d.int_name || (d.flags & P_TRANSIENT)) continue; J v;
        if (is_tab(d.type)) { v.t = J::ARR; bool ok = true; for (int q = 0; q < pb->Count(pid) && ok; q++) { J e; ok = val(pb, pid, d.type, q, e); v.a.push_back(e); } if (!ok) continue; } else if (!val(pb, pid, d.type, 0, v)) continue;
        p.o.push_back({u8(d.int_name), v}); }
      jblk["p"] = p; bl.a.push_back(jblk); }
    o["blocks"] = bl;
    if (bl.a.empty() && (r->SuperClassID() == CAMERA_CLASS_ID || r->SuperClassID() == LIGHT_CLASS_ID)) { /* 3ds Max의 표준 카메라와 표준 조명은 이름 붙은 설정이 없어서(화각, 밝기 등) 스크립트 속성으로 읽는다 */
      wstr s = runMxs(wstr(L"(local s = \"\"; try (local o = getAnimByHandle ") + std::to_wstring((unsigned long long)Animatable::GetHandleByAnim(r)) + L"; fn f x = formattedPrint (x as float) format:\".7g\"; for p in getPropNames o do try (local v = getProperty o p; local c = classOf v; local q = case of ((c == Float or c == Double): \"0 \" + f v; (c == Integer): \"1 \" + (v as string); (c == BooleanClass): \"2 \" + (if v then \"1\" else \"0\"); (c == Color): \"3 \" + f v.r + \" \" + f v.g + \" \" + f v.b; default: \"\"); if q != \"\" do s += (p as string) + \" \" + q + \"\\n\") catch ()) catch (); s)");
      J pr; pr.t = J::OBJ; for (size_t a = 0; a < s.size();) { size_t e = s.find(L'\n', a); if (e == wstr::npos) e = s.size(); wchar_t nm[128] = L""; int k = 0; float v[3] = {0, 0, 0}; int n = swscanf_s(s.substr(a, e - a).c_str(), L"%127s %d %f %f %f", nm, (unsigned)_countof(nm), &k, &v[0], &v[1], &v[2]); a = e + 1; if (n < 3) continue; J q; q.t = J::ARR; q.push(jn(k)); for (int i = 0; i < n - 2; i++) q.push(jn(v[i])); pr.o.push_back({u8(nm), q}); } if (!pr.o.empty()) o["props"] = pr; }
    if (r->SuperClassID() == TEXMAP_CLASS_ID && !ours(c)) { Texmap* x = (Texmap*)r;
      if (bl.a.empty() && c != kBmTex) { /* 이름 붙은 설정이 없는 예전 방식 맵(Gradient Ramp 등): 안에 꽂힌 맵만 옮기고 알린다 */ J sb; sb.t = J::ARR; for (int k = 0; k < x->NumSubTexmaps(); k++) sb.a.push_back(ref(x->GetSubTexmap(k))); o["subs"] = sb; /* 설정은 3ds Max의 맵 묶음 그대로 넣는다 */ const wstr tp = tempLib(); MtlBaseLib* lib = new MtlBaseLib; lib->Add(x); const bool ok = ip->SaveMaterialLib(tp.c_str(), lib) != 0; lib->Remove(x); lib->MaybeAutoDelete(); std::vector<BYTE> d; if (ok && slurp(tp, d) && !d.empty()) o["maxLib"] = jn(blob(d.data(), d.size())); else why(wstr(L"Not all settings of this map are saved: ") + x->GetName().data() + L" (" + cn.data() + L")"); DeleteFileW(tp.c_str()); }
      if (c == kBmTex) { BitmapTex* bt = (BitmapTex*)x; const MCHAR* s = bt->GetMapName(); o["bitmap"] = fileRef(s ? s : L""); o["alphaSource"] = jn(bt->GetAlphaSource()); o["alphaAsMono"] = jb(bt->GetAlphaAsMono(TRUE) != 0); o["alphaAsRGB"] = jb(bt->GetAlphaAsRGB(TRUE) != 0); o["premult"] = jb(bt->GetPremultAlpha(TRUE) != 0); o["filter"] = jn(bt->GetFilterType()); }
      UVGen* g = x->GetTheUVGen(); if (g && g->IsStdUVGen()) { StdUVGen* u = (StdUVGen*)g; float f[13] = {u->GetUOffs(t), u->GetVOffs(t), u->GetUScl(t), u->GetVScl(t), u->GetUAng(t), u->GetVAng(t), u->GetWAng(t), u->GetBlur(t), (float)u->GetMapChannel(), (float)u->GetTextureTiling(), (float)u->GetCoordMapping(0), (float)u->GetSlotType(), (float)u->GetUVWSource()}; o["uv"] = jarr(f, 13); } }
    if (r->SuperClassID() == TEXMAP_CLASS_ID) { /* 맵의 Output 칸과 3D 좌표는 이름 붙은 설정이 아니라 따로 적는다 */
      if (ReferenceTarget* q = subOf(r, TEXOUTPUT_CLASS_ID)) if (q->ClassID() == Class_ID(STDTEXOUT_CLASS_ID, 0)) { StdTexoutGen* g = (StdTexoutGen*)q; float v[8] = {g->GetInvert() ? 1.f : 0.f, g->GetClamp() ? 1.f : 0.f, g->GetAlphaFromRGB() ? 1.f : 0.f, g->GetOutputLevel(t), g->GetRGBAmt(t), g->GetRGBOff(t), g->GetOutAmt(t), g->GetBumpAmt(t)}; o["output"] = jarr(v, 8); if (g->GetFlag(TEXOUT_COLOR_MAP)) why(wstr(L"The output curve of this map is not saved: ") + ((MtlBase*)r)->GetName().data()); }
      if (ReferenceTarget* q = subOf(r, XYZGEN_CLASS_ID)) if (q->ClassID() == Class_ID(STDXYZ_CLASS_ID, 0)) { StdXYZGen* g = (StdXYZGen*)q; float v[12] = {(float)g->GetCoordSystem(), g->GetBlur(t), g->GetBlurOffs(t), g->GetOffs(0, t), g->GetOffs(1, t), g->GetOffs(2, t), g->GetScl(0, t), g->GetScl(1, t), g->GetScl(2, t), g->GetAng(0, t), g->GetAng(1, t), g->GetAng(2, t)}; o["xyz"] = jarr(v, 12); } }
    if (cur && isMtl && c == SKYMTL_CID) { /* Displace 수정자를 이 재질의 변위 맵으로 */ J* a = param(o, "dispOn"); J* m = param(o, "dispMap"); J* h = param(o, "dispAmount"); J* l = param(o, "dispLevel"); if (a && m && h && l) { const Disp* keep = cur; cur = nullptr; J mr = ref(keep->map); cur = keep; *a = jb(true); *m = mr; *h = jn(keep->amtMm); *l = jn(keep->level); } }
    std::vector<BYTE> x1, x2; if (rendExtra(r, x1, x2, false)) { J e; if (!x1.empty()) e["post"] = jn(blob(x1.data(), x1.size())); if (!x2.empty()) e["mix"] = jn(blob(x2.data(), x2.size())); if (e.t == J::OBJ) o["extra"] = e; }
    std::vector<float> pl; if (scatExtra(r, pl, false) && !pl.empty()) { J e; e["placed"] = jn(blob(pl.data(), pl.size() * 4)); o["extra"] = e; }
    things.a[id - 1] = o; return id; }

  // Displace 수정자: 맵을 쓰고 물체의 UV를 그대로 따르는 것만 재질로 옮긴다. 나머지는 모양에 구워진 채로 저장된다
  bool dispOf(Modifier* m, Disp& d) {
    Class_ID c = m->ClassID(); MSTR cn; m->GetClassName(cn MX_EN); const float mm = mmPerUnit();
    if (c == kMaxDisplace) { Texmap* x = nullptr; for (int k = 0; k < m->NumRefs() && !x; k++) if (RefTargetHandle r = m->GetReference(k)) if (r->SuperClassID() == TEXMAP_CLASS_ID) x = (Texmap*)r; if (!x) return false;
      wchar_t q[400]; swprintf_s(q, L"(local m = getAnimByHandle %llu; local r = \"\"; try (r = (formattedPrint (m.strength as float) format:\".6f\") + \"|\" + ((if m.lumCenterEnable then 1 else 0) as string) + \"|\" + (formattedPrint (m.center as float) format:\".6f\") + \"|\" + ((if m.useMap then 1 else 0) as string)) catch (); r)", (unsigned long long)Animatable::GetHandleByAnim(m));
      float st = 0, ce = 0; int lum = 0, use = 0; if (swscanf_s(runMxs(q).c_str(), L"%f|%d|%f|%d", &st, &lum, &ce, &use) != 4) return false; if (!use) { why(L"A Displace modifier that uses its own mapping stays baked into the shape."); return false; }
      d.map = x; d.amtMm = st * mm; d.level = lum ? ce : 0; return true; }
    if (wstr(cn.data()).find(L"VRayDisplacementMod") != wstr::npos) { Props p(m, t); Texmap* x = p.T(L"texmap"); if (!x || p.I(L"type") == 2) return false; float a = p.F(L"amount", 1), s = p.F(L"shift"); d.map = x; d.amtMm = a * mm; d.level = fabsf(a) > 1e-8f ? -s / a : 0; return true; }
    return false; }
  static bool hasSky(Mtl* m, int depth = 0) { if (!m || depth > 6) return false; if (m->ClassID() == SKYMTL_CID) return true; for (int k = 0; k < m->NumSubMtls(); k++) if (hasSky(m->GetSubMtl(k), depth + 1)) return true; return false; }
  void findDisp() { for (INode* n : nodes) { if (!hasSky(n->GetMtl())) continue; Object* o = n->GetObjectRef(); for (int g = 0; o && o->SuperClassID() == GEN_DERIVOB_CLASS_ID && g < 64; g++) { IDerivedObject* dv = (IDerivedObject*)o; for (int k = 0; k < dv->NumModifiers(); k++) { Modifier* m = dv->GetModifier(k); if (!m || !m->IsEnabled()) continue; Disp x; if (!dispOf(m, x)) continue; if (!disp.count(n)) disp[n] = x; if (std::find(off.begin(), off.end(), m) == off.end()) { off.push_back(m); m->DisableMod(); } } o = dv->GetObjRef(); } } }

  struct NullView : View { Point2 ViewToScreen(Point3 p) override { return Point2(p.x, p.y); } NullView() { worldToView.IdentityMatrix(); screenW = 640.f; screenH = 480.f; } };
  bool shape = false;   /* 방금 본 물체가 렌더되지 않는 스플라인이었다 */
  int mesh(INode* n) {
    shape = false;
    Matrix3 M = n->GetObjTMAfterWSM(t) * Inverse(n->GetNodeTM(t)); float mf[12]; rows(M, mf); static const float idn[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0}; bool ident = true; uint64_t h = 1469598103934665603ull; for (int k = 0; k < 12; k++) { if (fabsf(mf[k] - idn[k]) > 1e-6f) ident = false; int q = (int)floorf(mf[k] * 1e4f + .5f); h = (h ^ (uint32_t)q) * 1099511628211ull; }
    auto key = std::make_pair(n->GetWSMDerivedObject() ? (const void*)n : (const void*)n->GetObjectRef(), ident ? 0ull : h); auto it = meshId.find(key); if (it != meshId.end()) return it->second;
    ObjectState os = n->EvalWorldState(t); Object* o = os.obj; PolyObject* p = nullptr; MNMesh tmp; MNMesh* pm = nullptr; shape = o && o->SuperClassID() == SHAPE_CLASS_ID;
    if (o && o->SuperClassID() == GEOMOBJECT_CLASS_ID && o->CanConvertToType(kPoly)) { p = (PolyObject*)o->ConvertToType(t, kPoly); if (p) pm = &p->GetMesh(); }
    else if (shape && ((ShapeObject*)o)->GetRenderable()) { /* 굵기를 준 스플라인: 렌더에 나오는 모양을 받는다 */ NullView nv; BOOL del = FALSE; Mesh* m = ((GeomObject*)o)->GetRenderMesh(t, n, nv, del); if (m && m->getNumFaces() > 0) { tmp.SetFromTri(*m); tmp.FillInMesh(); tmp.MakePolyMesh(); pm = &tmp; shape = false; } if (del && m) delete m; }
    if (!pm) return 0; MNMesh& mm = *pm; Buf b;
    b.u((uint32_t)mm.numv); for (int k = 0; k < mm.numv; k++) { Point3 v = ident ? mm.v[k].p : mm.v[k].p * M; b.fl(v.x); b.fl(v.y); b.fl(v.z); }
    std::vector<int> live; for (int k = 0; k < mm.numf; k++) if (!mm.f[k].GetFlag(MN_DEAD) && mm.f[k].deg >= 3) live.push_back(k);
    b.u((uint32_t)live.size()); for (int k : live) { MNFace& f = mm.f[k]; b.u((uint32_t)f.deg); b.u((uint32_t)f.material); b.u((uint32_t)f.smGroup); for (int c = 0; c < f.deg; c++) b.u((uint32_t)f.vtx[c]); for (int c = 0; c < (f.deg - 3) * 2; c++) b.u(f.diag ? (uint32_t)f.diag[c] : 0xffffffffu); /* 면을 삼각형으로 나누는 대각선. 없으면 오목한 면이 구멍을 덮는다 */ }
    std::vector<int> chs; for (int ch = -NUM_HIDDENMAPS; ch < mm.MNum(); ch++) { MNMap* m = mm.M(ch); if (!m || m->GetFlag(MN_DEAD) || m->numf != mm.numf || !m->numv) continue; bool ok = true; for (int k : live) if (m->f[k].deg != mm.f[k].deg) { ok = false; break; } if (ok) chs.push_back(ch); }
    b.u((uint32_t)chs.size()); for (int ch : chs) { MNMap* m = mm.M(ch); b.u((uint32_t)ch); b.u((uint32_t)m->numv); for (int k = 0; k < m->numv; k++) { b.fl(m->v[k].x); b.fl(m->v[k].y); b.fl(m->v[k].z); } for (int k : live) for (int c = 0; c < m->f[k].deg; c++) b.u((uint32_t)m->f[k].tv[c]); }
    MNNormalSpec* ns = mm.GetSpecifiedNormals(); bool hasN = false; if (ns && ns->GetNumNormals() > 0 && ns->GetNumFaces() == mm.numf) { for (int k : live) { MNNormalFace& nf = ns->Face(k); if (nf.GetDegree() != mm.f[k].deg) { hasN = false; break; } for (int c = 0; c < nf.GetDegree(); c++) if (nf.GetSpecified(c)) hasN = true; } }
    if (hasN) { Matrix3 Mi = Inverse(M); b.u((uint32_t)ns->GetNumNormals()); for (int k = 0; k < ns->GetNumNormals(); k++) { Point3 v = ns->Normal(k); if (!ident) v = Normalize(Point3(DotProd(v, Mi.GetRow(0)), DotProd(v, Mi.GetRow(1)), DotProd(v, Mi.GetRow(2)))); b.fl(v.x); b.fl(v.y); b.fl(v.z); } for (int k : live) { MNNormalFace& nf = ns->Face(k); for (int c = 0; c < nf.GetDegree(); c++) b.u(nf.GetSpecified(c) && nf.GetNormalID(c) >= 0 ? (uint32_t)nf.GetNormalID(c) : 0xffffffffu); } } else b.u(0);
    if (p && p != o) p->DeleteMe(); const int id = (int)++meshN; pk.chunk("MESH", (uint32_t)id, b.b.data(), b.b.size()); meshId[key] = id; nMesh++; return id; }

  void collect(INode* r) { for (int k = 0; k < r->NumberOfChildren(); k++) { INode* c = r->GetChildNode(k); Object* o = c->GetObjectRef(); Object* b = o ? o->FindBaseObject() : nullptr; if (b && b->ClassID() == Class_ID(TARGET_CLASS_ID, 0)) continue; /* 카메라·조명의 목표점: 방향은 행렬에 들어 있다 */ nodes.push_back(c); nodeId[c] = (int)nodes.size(); collect(c); } }
  wstr run(const wstr& path) {
    wstr tmp = path + L".tmp"; if (!pk.create(tmp)) return L"Could not write the file: " + path; things.t = files.t = J::ARR; collect(ip->GetRootNode()); const BOOL dirty = IsSaveRequired(); findDisp();
    prog::begin((int)nodes.size() + 2); prog::stage(L"Saving objects", (int)nodes.size()); J jn_; jn_.t = J::ARR; int shapes = 0;
    for (INode* n : nodes) { J o; o["id"] = jn(nodeId[n]); o["handle"] = jn((double)n->GetHandle()); /* 조명 레이어와 마스크는 이 번호로 물체를 가리킨다 */ o["name"] = js(n->GetName()); INode* par = n->GetParentNode(); if (par && !par->IsRootNode() && nodeId.count(par)) o["parent"] = jn(nodeId[par]); float f[12]; rows(n->GetNodeTM(t), f); o["tm"] = jarr(f, 12);
      if (n->IsHidden()) o["hidden"] = jb(true); if (!n->Renderable()) o["renderable"] = jb(false); if (!n->GetPrimaryVisibility()) o["cameraVisible"] = jb(false); if (!n->GetSecondaryVisibility()) o["reflectVisible"] = jb(false); if (!n->CastShadows()) o["castShadows"] = jb(false); if (!n->RcvShadows()) o["receiveShadows"] = jb(false); if (n->GetGBufID()) o["objectId"] = jn(n->GetGBufID());
      COLORREF wc = n->GetWireColor(); float w3[3] = {GetRValue(wc) / 255.f, GetGValue(wc) / 255.f, GetBValue(wc) / 255.f}; o["wire"] = jarr(w3, 3); MSTR up; n->GetUserPropBuffer(up); if (up.Length()) o["userProps"] = js(up.data());
      if (ILayer* l = (ILayer*)n->GetReference(NODE_LAYER_REF)) { o["layer"] = js(l->GetName().data()); if (l->IsHidden()) o["layerHidden"] = jb(true); }
      auto di = disp.find(n); cur = di != disp.end() ? &di->second : nullptr; if (Mtl* m = n->GetMtl()) o["mtl"] = jn(thing(m)); cur = nullptr;
      Object* ob = n->GetObjectRef(); Object* base = ob ? ob->FindBaseObject() : nullptr; SClass_ID sc = base ? base->SuperClassID() : 0; const bool mine = base && ours(base->ClassID());
      if (base && (mine || sc == LIGHT_CLASS_ID || sc == CAMERA_CLASS_ID)) { o["kind"] = js(L"object"); o["object"] = jn(thing(base)); }
      else { int m = base ? mesh(n) : 0; /* 스플라인에 Extrude나 Sweep을 얹은 물체도 결과는 메시다. 바탕이 아니라 계산된 모양을 본다 */ if (m) { o["kind"] = js(L"mesh"); o["mesh"] = jn(m); } else { o["kind"] = js(L"dummy"); if (shape) shapes++; if (base && base->ClassID() == Class_ID(DUMMY_CLASS_ID, 0)) { Box3 bx = ((DummyObject*)base)->GetBox(); float f6[6] = {bx.pmin.x, bx.pmin.y, bx.pmin.z, bx.pmax.x, bx.pmax.y, bx.pmax.z}; o["box"] = jarr(f6, 6); } } }
      if (n->IsGroupHead()) o["groupHead"] = jb(true); if (n->IsGroupMember()) o["groupMember"] = jb(true);
      jn_.a.push_back(o); prog::tick(); }
    for (Modifier* m : off) m->EnableMod(); off.clear(); if (!dirty) SetSaveRequiredFlag(FALSE);
    if (shapes) { wchar_t q[120]; swprintf_s(q, L"Splines are not saved: %d", shapes); why(q); }
    prog::stage(L"Finishing", 2); J root; root["format"] = js(L"bbscene"); root["version"] = jn(kVersion); root["savedBy"] = js(wstr(L"BLACK BOX RENDER ") + w16(BBR_VERSION) + L" (3ds Max)"); root["unitMm"] = jn(mmPerUnit()); root["upAxis"] = js(L"z");
    J rd; rd["width"] = jn(ip->GetRendWidth()); rd["height"] = jn(ip->GetRendHeight()); rd["pixelAspect"] = jn(std::max(.01, _wtof(runMxs(L"(formattedPrint renderPixelAspect format:\".6f\")").c_str()))); if (Renderer* r = ip->GetProductionRenderer()) if (r->ClassID() == SKYREND_CID) rd["renderer"] = jn(thing(r)); root["render"] = rd;
    J env; env["useMap"] = jb(ip->GetUseEnvironmentMap() != 0); if (Texmap* e = ip->GetEnvironmentMap()) env["map"] = jn(thing(e)); Interval iv = FOREVER; Point3 bg = ip->GetBackGround(t, iv); float b3[3] = {bg.x, bg.y, bg.z}; env["color"] = jarr(b3, 3); root["environment"] = env;
    if (INode* c = ip->GetActiveViewExp().GetViewCamera()) if (nodeId.count(c)) root["camera"] = jn(nodeId[c]);
    { /* 카메라가 아닌 뷰는 종류와 방향, 화각을 그대로 적는다 */ J w; w["safeFrame"] = jb(runMxs(L"(if displaySafeFrames then \"1\" else \"0\")") == L"1"); ViewExp& vp = ip->GetActiveViewExp(); if (!root.get("camera") && vp.IsAlive()) { Matrix3 m; vp.GetAffineTM(m); float f[12]; rows(m, f); w["type"] = js(runMxs(L"(try (viewport.getType() as string) catch (\"\"))")); w["tm"] = jarr(f, 12); w["fov"] = jn(vp.GetFOV()); if (!vp.IsPerspView()) w["zoom"] = jn(vp.GetVPWorldWidth(Point3(0, 0, 0))); } root["view"] = w; }
    root["things"] = things; root["nodes"] = jn_; root["files"] = files; J nt; nt.t = J::ARR; for (auto& s : warn) nt.a.push_back(js(s)); root["notes"] = nt;
    std::string out; jwrite(root, out); pk.chunk("JSON", 0, out.data(), out.size()); prog::end(); if (!pk.close()) { DeleteFileW(tmp.c_str()); return L"Could not write the file: " + path; }
    if (!MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) { DeleteFileW(tmp.c_str()); return L"Could not write the file: " + path; }
    WIN32_FILE_ATTRIBUTE_DATA a{}; GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &a); double mb = ((((uint64_t)a.nFileSizeHigh) << 32) | a.nFileSizeLow) / 1048576.0; wchar_t q[300];
    swprintf_s(q, L"Objects: %d\nMeshes: %d\nMaterials: %d\nImage files: %d\nFile size: %.1f MB", (int)nodes.size(), nMesh, nMtl, (int)fileId.size(), mb); wstr s = q; if (!disp.empty()) { swprintf_s(q, L"\nDisplace modifiers moved to the material: %d", (int)disp.size()); s += q; }
    if (!warn.empty()) { s += L"\n\nPlease check:"; for (size_t k = 0; k < warn.size() && k < 12; k++) s += L"\n" + warn[k]; if (warn.size() > 12) { swprintf_s(q, L"\n... and %d more", (int)warn.size() - 12); s += q; } } return s; } };

// ---------------------------------------------------------------- 불러오기
struct Loader {
  struct Clock { LARGE_INTEGER f, a; double s = 0; Clock() { QueryPerformanceFrequency(&f); } void go() { QueryPerformanceCounter(&a); } void end() { LARGE_INTEGER b; QueryPerformanceCounter(&b); s += (double)(b.QuadPart - a.QuadPart) / f.QuadPart; } } ckF, ckM, ckT, ckN, ckP, ckE, ckV;   /* 단계별 시간(기록용) */
  struct Hold { Hold() { bmpHold(1); } ~Hold() { bmpHold(0); } }; std::vector<ReferenceTarget*> bmps;   /* 그림 맵은 모두 꽂힌 뒤에 한 번만 맞춘다. 꽂힌 자리를 알아야 감마가 정해진다 */
  std::vector<MtlBaseLib*> libs; bool ask = false; int libOk = -1, libSkipped = 0;
  Interface* ip = GetCOREInterface(); Unpack up; J root; const J* things = nullptr; std::map<int, wstr> filePath; std::map<int, ReferenceTarget*> made; std::map<int, INode*> nodeOf; std::map<int, Object*> meshObj; std::vector<wstr> warn; std::set<wstr> warned;
  struct Late { IParamBlock2* pb; ParamID id; int tab; int node; }; std::vector<Late> late; int nMtl = 0;
  void why(const wstr& s) { if (warned.insert(s).second) warn.push_back(s); }
  static bool remotePath(const wstr& s) { /* 네트워크·장치 경로와 웹 주소. 여러 경로를 이어 적은 글도 있어 나누는 글자 뒤마다 본다 */
    auto sl = [](wchar_t c) { return c == L'\\' || c == L'/'; }; bool head = true; size_t at = 0;
    for (size_t k = 0; k < s.size(); k++) { wchar_t c = s[k]; if (iswspace(c) || iswcntrl(c) || wcschr(L"\"'|;,<>*=", c)) { head = true; continue; } if (head) at = k;
      if (head && sl(c) && k + 1 < s.size() && (sl(s[k + 1]) || s[k + 1] == L'?')) return true; if (head && !_wcsnicmp(s.c_str() + k, L"file:", 5)) return true; if (c == L':' && k > at + 1 && k + 2 < s.size() && sl(s[k + 1]) && sl(s[k + 2])) return true; head = false; }
    return false; }
  wstr localOnly(const J& v) { wstr s = w16(v.s); if (!remotePath(s)) return s; why(L"Network path was skipped: " + s); return L""; }
  wstr pathOf(const J& v) { /* 파일에 적힌 경로는 남이 적은 것일 수 있다. 네트워크 경로를 그대로 열면 그 서버에 이 컴퓨터의 로그인 정보가 건너간다 */
    if (v.t == J::STR) return localOnly(v);
    if (const J* f = v.get("file")) { auto it = filePath.find((int)f->n); return it != filePath.end() ? it->second : L""; }
    if (const J* p = v.get("path")) return localOnly(*p); return L""; }
  void cleanPost(std::vector<BYTE>& b) { /* 렌더 창 보정값은 덩어리째 들어온다. LUT 경로도 다른 경로와 같이 검사하고, 숫자는 화면에서 고를 수 있는 범위로 맞춘다 */
    if (b.size() != sizeof(SgPost)) { b.clear(); return; } SgPost q; memcpy(&q, b.data(), sizeof q); const size_t c = sizeof q.lut; q.lut[c - 1] = 0; J l; l.t = J::STR; l.s = q.lut; const bool had = q.lut[0] != 0; if (had && localOnly(l).empty()) memset(q.lut, 0, c);
    postClean(q); memcpy(b.data(), &q, sizeof q); }
  static int refOf(const J& v, const char* k = "ref") { const J* r = v.get(k); return r ? (int)r->n : 0; }
  void setOne(IParamBlock2* pb, ParamID id, int type, const J& v, int i) {
    auto fa = [&](int k) { return v.t == J::ARR && (int)v.a.size() > k ? (float)v.a[k].n : 0.f; };
    switch ((int)base_type((ParamType2)type)) {
      case TYPE_FLOAT: case TYPE_ANGLE: case TYPE_PCNT_FRAC: case TYPE_WORLD: case TYPE_COLOR_CHANNEL: if (v.t == J::NUM) pb->SetValue(id, 0, (float)v.n, i); break;
      case TYPE_INT: case TYPE_RADIOBTN_INDEX: case TYPE_INDEX: case TYPE_TIMEVALUE: case TYPE_BOOL: if (v.t == J::NUM || v.t == J::BOO) pb->SetValue(id, 0, (int)v.n, i); break;
      case TYPE_RGBA: case TYPE_POINT3: case TYPE_HSV: if (v.t == J::ARR) { Point3 p(fa(0), fa(1), fa(2)); pb->SetValue(id, 0, p, i); } break;
      case TYPE_FRGBA: case TYPE_POINT4: if (v.t == J::ARR) { Point4 p(fa(0), fa(1), fa(2), fa(3)); pb->SetValue(id, 0, p, i); } break;
      case TYPE_POINT2: if (v.t == J::ARR) { Point2 p(fa(0), fa(1)); pb->SetValue(id, 0, p, i); } break;
      case TYPE_MATRIX3: if (v.t == J::ARR) { Matrix3 m = mat(&v); pb->SetValue(id, 0, m, i); } break;
      case TYPE_STRING: case TYPE_FILENAME: if (v.t != J::NUL) { wstr s = pathOf(v); if (!s.empty() || v.t == J::STR) pb->SetValue(id, 0, s.c_str(), i); } break;
      case TYPE_BITMAP: if (v.t == J::OBJ) { wstr s = pathOf(v); if (!s.empty()) { BitmapInfo bi; bi.SetName(s.c_str()); PBBitmap bb(bi); pb->SetValue(id, 0, &bb, i); } } break;
      case TYPE_TEXMAP: { ReferenceTarget* r = make(refOf(v)); pb->SetValue(id, 0, r && r->SuperClassID() == TEXMAP_CLASS_ID ? (Texmap*)r : (Texmap*)nullptr, i); break; }
      case TYPE_MTL: { ReferenceTarget* r = make(refOf(v)); pb->SetValue(id, 0, r && r->SuperClassID() == MATERIAL_CLASS_ID ? (Mtl*)r : (Mtl*)nullptr, i); break; }
      case TYPE_REFTARG: if (int k = refOf(v)) if (ReferenceTarget* r = make(k)) { const ParamDef& d = pb->GetParamDef(id); const SClass_ID rs = r->SuperClassID(); if ((rs == MATERIAL_CLASS_ID || rs == TEXMAP_CLASS_ID) && (!d.sclass_ID || d.sclass_ID == rs)) pb->SetValue(id, 0, r, i); } break;
      case TYPE_INODE: if (int k = refOf(v, "node")) late.push_back({pb, id, i, k}); break; } }
  const J* thingJ(int id) { return things && id > 0 && id <= (int)things->a.size() ? &things->a[id - 1] : nullptr; }
  int deep = 0; ReferenceTarget* make(int id) { if (deep > 200) return nullptr; deep++; ReferenceTarget* r = make1(id); deep--; return r; }   /* 끝없이 이어지는 맵 사슬을 막는다 */
  ReferenceTarget* make1(int id) {
    if (!id) return nullptr; auto it = made.find(id); if (it != made.end()) return it->second; const J* o = thingJ(id); const J* c = o ? o->get("class") : nullptr; if (!o || !c || c->a.size() != 2) return made[id] = nullptr;
    SClass_ID sc = (SClass_ID)o->num("super"); Class_ID cid((ULONG)c->a[0].n, (ULONG)c->a[1].n); ReferenceTarget* r = nullptr; const J* cn = o->get("className");
    if (int k = (sc == TEXMAP_CLASS_ID && !ours(cid)) ? o->i("maxLib") : 0) { /* 3ds Max의 맵 묶음으로 넣어 둔 맵. 3ds Max 파일을 여는 것과 같은 일이라 물어본 뒤에만 읽는다 */
      if (libOk < 0) libOk = ask && MessageBoxW(ip->GetMAXHWnd(), L"This file carries 3ds Max map data (for example a Gradient Ramp map).\nLoading it is like opening a 3ds Max file from the same place.\n\nLoad it? Choose No if you do not trust where the file came from.", L"BLACK BOX RENDER", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) == IDYES ? 1 : 0;
      if (!libOk) libSkipped++; }
    if (int k = libOk == 1 && sc == TEXMAP_CLASS_ID && !ours(cid) ? o->i("maxLib") : 0) { std::vector<BYTE> d; const wstr tp = tempLib(); if (up.read("BLOB", (uint32_t)k, d) && !d.empty()) { FILE* w = _wfopen(tp.c_str(), L"wb"); if (w) { fwrite(d.data(), 1, d.size(), w); fclose(w); MtlBaseLib* lib = new MtlBaseLib; libs.push_back(lib); if (ip->LoadMaterialLib(tp.c_str(), lib) && lib->Count() > 0) { MtlBase* m = (*lib)[0]; if (m && m->SuperClassID() == sc && m->ClassID() == cid) r = m; } DeleteFileW(tp.c_str()); } } }
    const bool any = sc == MATERIAL_CLASS_ID || sc == TEXMAP_CLASS_ID || sc == LIGHT_CLASS_ID || sc == CAMERA_CLASS_ID, own = sc == GEOMOBJECT_CLASS_ID || sc == HELPER_CLASS_ID || sc == SHAPE_CLASS_ID || sc == RENDERER_CLASS_ID; if (!any && !(own && ours(cid))) { why(L"This computer has no plugin for: " + (cn ? w16(cn->s) : wstr(L"?"))); return made[id] = nullptr; }   /* 저장할 때 적는 종류만 만든다. 파일에 적힌 종류가 서로 어긋나면 엉뚱한 물체로 다루게 된다 */
    if (!r) r = (ReferenceTarget*)ip->CreateInstance(sc, cid); if (r && (r->SuperClassID() != sc || r->ClassID() != cid)) { r->MaybeAutoDelete(); r = nullptr; }
    if (!r) { why(L"This computer has no plugin for: " + (cn ? w16(cn->s) : wstr(L"?"))); return made[id] = nullptr; } made[id] = r;
    if (sc == MATERIAL_CLASS_ID) nMtl++;
    const J* bl = o->get("blocks");
    if (bl && sc == MATERIAL_CLASS_ID && cid == kMulti) for (auto& b : bl->a) if (const J* p = b.get("p")) if (const J* ml = p->get("materialList")) if (ml->t == J::ARR) ((MultiMtl*)r)->SetNumSubMtls((int)ml->a.size());
    if (bl) for (auto& b : bl->a) { const J* p = b.get("p"); IParamBlock2* pb = nullptr; for (int k = 0; k < r->NumParamBlocks() && !pb; k++) if (IParamBlock2* q = r->GetParamBlock(k)) if (q->ID() == (BlockID)b.i("id", -1)) pb = q; if (!pb || !p) continue;
      std::map<std::string, ParamID> byName; for (int k = 0; k < pb->NumParams(); k++) { ParamID pid = pb->IndextoID(k); const ParamDef& d = pb->GetParamDef(pid); if (d.int_name) byName[u8(d.int_name)] = pid; }
      for (int pass = 0; pass < 2; pass++) for (auto& kv : p->o) { /* 값을 먼저, 맵과 재질은 나중에 꽂는다. 거꾸로 하면 재질의 반복 수가 맵마다 정해 둔 좌표를 덮는다 */ auto f = byName.find(kv.first); if (f == byName.end()) continue; const ParamDef& d = pb->GetParamDef(f->second); if (d.flags & P_READ_ONLY) continue; const int bt = (int)base_type((ParamType2)d.type); if ((bt == TYPE_TEXMAP || bt == TYPE_MTL) != (pass == 1)) continue; const J& v = kv.second;
        if (is_tab(d.type)) { if (v.t != J::ARR) continue; if (pb->Count(f->second) != (int)v.a.size()) pb->SetCount(f->second, (int)v.a.size()); for (int q = 0; q < (int)v.a.size() && q < pb->Count(f->second); q++) setOne(pb, f->second, d.type, v.a[q], q); } else setOne(pb, f->second, d.type, v, 0); } }
    if (const J* pr = o->get("props")) if (pr->t == J::OBJ && (sc == CAMERA_CLASS_ID || sc == LIGHT_CLASS_ID)) { /* 이름은 글자와 숫자만, 값은 숫자만 받아 스크립트로 만든다. 파일에 적힌 글이 그대로 실행되는 일은 없다 */
      wstr s = L"(try (local o = getAnimByHandle " + std::to_wstring((unsigned long long)Animatable::GetHandleByAnim(r)) + L"; "; for (auto& kv : pr->o) { bool ok = !kv.first.empty() && kv.first.size() < 100; for (char c : kv.first) if (!isalnum((unsigned char)c) && c != '_') ok = false; for (const char* q : {"color", "hue", "saturation", "value", "hsv"}) if (kv.first == q) ok = false; /* rgb와 같은 색을 다르게 적은 것. 정수로 반올림된 값이라 색이 틀어진다 */ const J& v = kv.second; if (!ok || v.t != J::ARR || v.a.size() < 2) continue; for (auto& q : v.a) if (q.t != J::NUM || !std::isfinite(q.n)) ok = false; if (!ok) continue; const int k = (int)v.a[0].n; wchar_t b[200]; if (k == 3) { if (v.a.size() < 4) continue; swprintf_s(b, L"(color %.7g %.7g %.7g)", v.a[1].n, v.a[2].n, v.a[3].n); } else if (k == 2) swprintf_s(b, L"%s", v.a[1].n != 0 ? L"true" : L"false"); else if (k == 1) swprintf_s(b, L"%d", (int)v.a[1].n); else swprintf_s(b, L"(%.7g as float)", v.a[1].n); s += L"try (setProperty o \"" + w16(kv.first) + L"\" " + b + L") catch (); "; }
      runMxs(s + L") catch (); \"\")"); }
    if (sc == TEXMAP_CLASS_ID && !ours(cid)) { Texmap* x = (Texmap*)r;
      if (const J* sb = o->get("subs")) for (int k = 0; k < (int)sb->a.size() && k < x->NumSubTexmaps(); k++) if (int q = sb->a[k].i("ref")) if (ReferenceTarget* m = make(q)) if (m->SuperClassID() == TEXMAP_CLASS_ID) x->SetSubTexmap(k, (Texmap*)m);
      if (cid == kBmTex) { BitmapTex* bt = (BitmapTex*)x; if (const J* f = o->get("bitmap")) { wstr s = pathOf(*f); if (!s.empty()) bt->SetMapName(s.c_str()); } bt->SetAlphaSource(o->i("alphaSource", ALPHA_FILE)); bt->SetAlphaAsMono(o->i("alphaAsMono") != 0); bt->SetAlphaAsRGB(o->i("alphaAsRGB") != 0); bt->SetPremultAlpha(o->i("premult", 1) != 0); bt->SetFilterType(o->i("filter", FILTER_PYR)); }
      const J* uv = o->get("uv"); UVGen* g = x->GetTheUVGen(); if (uv && uv->a.size() >= 13 && g && g->IsStdUVGen()) { StdUVGen* u = (StdUVGen*)g; auto F = [&](int k) { return (float)uv->a[k].n; }; if ((int)F(11) == MAPSLOT_ENVIRON) u->SetCoordMapping((int)F(10)); /* 환경 맵일 때만: 보통 맵에 넣으면 화면 좌표로 바뀐다 */ u->SetUVWSource((int)F(12)); u->SetUOffs(F(0), 0); u->SetVOffs(F(1), 0); u->SetUScl(F(2), 0); u->SetVScl(F(3), 0); u->SetUAng(F(4), 0); u->SetVAng(F(5), 0); u->SetWAng(F(6), 0); u->SetBlur(F(7), 0); u->SetMapChannel((int)F(8)); u->SetTextureTiling((int)F(9)); } }
    if (sc == TEXMAP_CLASS_ID) {
      const J* q = o->get("output"); ReferenceTarget* g0 = subOf(r, TEXOUTPUT_CLASS_ID); if (q && q->a.size() >= 8 && g0 && g0->ClassID() == Class_ID(STDTEXOUT_CLASS_ID, 0)) { StdTexoutGen* g = (StdTexoutGen*)g0; auto Q = [&](int k) { return (float)q->a[k].n; }; g->SetInvert(Q(0) != 0); g->SetClamp(Q(1) != 0); g->SetAlphaFromRGB(Q(2) != 0); g->SetOutputLevel(0, Q(3)); g->SetRGBAmt(Q(4), 0); g->SetRGBOff(Q(5), 0); g->SetOutAmt(Q(6), 0); g->SetBumpAmt(Q(7), 0); }
      q = o->get("xyz"); g0 = subOf(r, XYZGEN_CLASS_ID); if (q && q->a.size() >= 12 && g0 && g0->ClassID() == Class_ID(STDXYZ_CLASS_ID, 0)) { StdXYZGen* g = (StdXYZGen*)g0; auto Q = [&](int k) { return (float)q->a[k].n; }; g->SetCoordSystem((int)Q(0)); g->SetBlur(Q(1), 0); g->SetBlurOffs(Q(2), 0); for (int k = 0; k < 3; k++) { g->SetOffs(k, Q(3 + k), 0); g->SetScl(k, Q(6 + k), 0); g->SetAng(k, Q(9 + k), 0); } } }
    if (const J* e = o->get("extra")) { std::vector<BYTE> x1, x2; if (int k = e->i("post")) up.read("BLOB", (uint32_t)k, x1); if (int k = e->i("mix")) up.read("BLOB", (uint32_t)k, x2); cleanPost(x1); fixMix(x2); if (!x1.empty() || !x2.empty()) rendExtra(r, x1, x2, true); if (int k = e->i("placed")) { std::vector<BYTE> b; if (up.read("BLOB", (uint32_t)k, b) && b.size() >= 52) { std::vector<float> pl(b.size() / 4); memcpy(pl.data(), b.data(), pl.size() * 4); scatExtra(r, pl, true); } } }
    if (sc == TEXMAP_CLASS_ID && cid == SKYBMP_CID) bmps.push_back(r); if (sc == MATERIAL_CLASS_ID || sc == TEXMAP_CLASS_ID) if (const J* nm = o->get("name")) ((MtlBase*)r)->SetName(w16(nm->s).c_str()); /* 이름은 맨 뒤에: 그림을 넣으면 맵 이름이 파일 이름으로 바뀐다 */ return r; }

  // 조명 목록과 마스크 레이어는 저장할 때의 노드 번호로 적혀 있다. 열면 번호가 새로 매겨지므로 바꿔 적는다. 번호를 알 수 없으면(예전 파일) 없는 번호로 두어 렌더 창이 이름으로 잇게 한다
  void fixMix(std::vector<BYTE>& x) {
    std::string t(x.begin(), x.end()); if (t.compare(0, 8, "SGMIX 1\n")) return; std::map<uint64_t, INode*> by; std::map<Object*, uint64_t> lead; auto base = [](INode* n) { Object* b = n->GetObjectRef(); return b ? b->FindBaseObject() : nullptr; };
    for (auto& q : nodeOf) if (Object* b = base(q.second)) if (b->SuperClassID() == LIGHT_CLASS_ID) { uint64_t h = q.second->GetHandle(); auto r = lead.insert({b, h}); if (!r.second) r.first->second = std::min(r.first->second, h); } /* 인스턴스 묶음의 번호는 가장 작은 노드 번호 */
    if (const J* ns = root.get("nodes")) for (auto& o : ns->a) { const double h = o.num("handle"); auto it = nodeOf.find(o.i("id")); if (h >= 1 && h < 4294967296.0 && it != nodeOf.end()) by[(uint64_t)h] = it->second; }
    auto key = [&](uint64_t k) { const uint64_t top = k >> 60, h = k & 0xffffffffull; if (top > 1) return k; auto it = by.find(k & ((1ull << 60) - 1)); if (it == by.end()) return top << 60 | 1ull << 40 | h; auto l = lead.find(base(it->second)); return top << 60 | (l != lead.end() ? l->second : (uint64_t)it->second->GetHandle()); };
    std::string o; for (size_t p = 0; p < t.size();) { size_t e = t.find('\n', p); if (e == std::string::npos) e = t.size(); std::string l = t.substr(p, e - p); p = e + 1; const char* s = l.c_str(); char* z = nullptr;
      if (l[0] == 'L') { uint64_t k = strtoull(s + 1, &z, 10); l = "L " + std::to_string(key(k)) + z; } else if (l[0] == 'O') { auto it = by.find(strtoull(s + 1, &z, 10)); l = "O " + std::to_string(it != by.end() ? (uint64_t)it->second->GetHandle() : 0) + z; }
      else if (l[0] == 'M') { std::string m = "M"; s++; for (;;) { uint64_t k = strtoull(s, &z, 10); if (z == s) break; m += " " + std::to_string(key(k)); s = z; } l = m; } o += l + "\n"; }
    x.assign(o.begin(), o.end()); }

  static bool okDiag(const std::vector<int>& d, int n) { /* 대각선은 면 안에서 서로 엇갈리지 않아야 한다. 어긋나면 다시 나눈다 */
    std::vector<std::pair<int, int>> v; for (size_t k = 0; k + 1 < d.size(); k += 2) { int a = std::min(d[k], d[k + 1]), b = std::max(d[k], d[k + 1]); if (a < 0 || b >= n || b - a < 2 || (!a && b == n - 1)) return false; v.push_back({a, -b}); }
    std::sort(v.begin(), v.end()); std::vector<int> st; for (size_t k = 0; k < v.size(); k++) { if (k && v[k] == v[k - 1]) return false; const int a = v[k].first, b = -v[k].second; while (!st.empty() && st.back() <= a) st.pop_back(); if (!st.empty() && st.back() < b) return false; st.push_back(b); } return true; }
  Object* mesh(int id) {
    auto it = meshObj.find(id); if (it != meshObj.end()) return it->second; Buf b; if (!up.read("MESH", (uint32_t)id, b.b)) return meshObj[id] = nullptr;
    PolyObject* po = (PolyObject*)ip->CreateInstance(GEOMOBJECT_CLASS_ID, EPOLYOBJ_CLASS_ID); if (!po) return meshObj[id] = nullptr; MNMesh& mm = po->GetMesh(); mm.Clear();
    const uint32_t nv = b.u(); if (b.bad || (uint64_t)nv * 12 > b.b.size()) return meshObj[id] = nullptr; mm.setNumVerts((int)nv); for (uint32_t k = 0; k < nv; k++) { float p[3]; b.get(p, 12); for (float& q : p) if (!std::isfinite(q)) q = 0; mm.v[k].p = Point3(p[0], p[1], p[2]); }
    const uint32_t nf = b.u(); if (b.bad || (uint64_t)nf * 24 > b.b.size()) return meshObj[id] = nullptr; if (nf && !nv) return meshObj[id] = nullptr; mm.setNumFaces((int)nf); std::vector<int> degs(nf); std::vector<int> ix, dg2, redo;
    for (uint32_t k = 0; k < nf && !b.bad; k++) { uint32_t dg = b.u(), mt = b.u(), sg = b.u(); if (dg < 3 || dg > 100000 || (uint64_t)dg * 4 > b.b.size() - b.at) { b.bad = true; break; } ix.resize(dg); b.get(ix.data(), (size_t)dg * 4); for (int& q : ix) if (q < 0 || (uint32_t)q >= nv) q = 0; mm.f[k].MakePoly((int)dg, ix.data()); mm.f[k].material = (MtlID)mt; mm.f[k].smGroup = sg; degs[k] = (int)dg; const int nd = ((int)dg - 3) * 2; if (nd > 0) { if ((uint64_t)nd * 4 > b.b.size() - b.at) { b.bad = true; break; } dg2.resize(nd); b.get(dg2.data(), (size_t)nd * 4); bool ok = mm.f[k].diag != nullptr; if (!okDiag(dg2, (int)dg)) ok = false; if (ok) for (int c = 0; c < nd; c++) mm.f[k].diag[c] = dg2[c]; else redo.push_back((int)k); } }
    if (b.bad) return meshObj[id] = nullptr;
    const uint32_t nm = b.u(); for (uint32_t c = 0; c < nm && !b.bad; c++) { const int ch = (int)b.u(); const uint32_t mv = b.u(); if (b.bad || ch < -NUM_HIDDENMAPS || ch >= MAX_MESHMAPS || (uint64_t)mv * 12 > b.b.size() - b.at || (nf && !mv)) { b.bad = true; break; } if (ch >= mm.MNum()) mm.SetMapNum(ch + 1); MNMap* m = mm.M(ch); m->ClearFlag(MN_DEAD); m->setNumVerts((int)mv); for (uint32_t k = 0; k < mv; k++) { float p[3]; b.get(p, 12); for (float& q : p) if (!std::isfinite(q)) q = 0; m->v[k] = UVVert(p[0], p[1], p[2]); } m->setNumFaces((int)nf);
      for (uint32_t k = 0; k < nf && !b.bad; k++) { ix.resize(degs[k]); b.get(ix.data(), (size_t)degs[k] * 4); for (int& q : ix) if (q < 0 || (uint32_t)q >= mv) q = 0; m->f[k].MakePoly(degs[k], ix.data()); } }
    if (b.bad) return meshObj[id] = nullptr;   // 덜 읽은 맵 채널로 메시를 만들지 않는다
    const uint32_t nn = b.u(); std::vector<Point3> nr; std::vector<int> nid; if (nn && !b.bad && (uint64_t)nn * 12 <= b.b.size() - b.at) { nr.resize(nn); b.get(nr.data(), (size_t)nn * 12); for (auto& p : nr) if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) p = Point3(0, 0, 1); size_t tot = 0; for (int d : degs) tot += d; nid.resize(tot); b.get(nid.data(), tot * 4); if (b.bad) nr.clear(); }
    mm.InvalidateGeomCache(); mm.InvalidateTopoCache(); mm.FillInMesh(); for (int k : redo) mm.RetriangulateFace(k);
    if (!nr.empty()) { mm.SpecifyNormals(); if (MNNormalSpec* ns = mm.GetSpecifiedNormals()) { ns->SetParent(&mm); ns->SetNumNormals((int)nr.size()); for (size_t k = 0; k < nr.size(); k++) { ns->Normal((int)k) = nr[k]; ns->SetNormalExplicit((int)k, true); } ns->SetNumFaces((int)nf); size_t at = 0; for (uint32_t k = 0; k < nf; k++) { MNNormalFace& f = ns->Face((int)k); f.SetDegree(degs[k]); for (int c = 0; c < degs[k]; c++, at++) { const int q = nid[at]; if (q >= 0 && q < (int)nr.size()) { f.SetNormalID(c, q); f.SetSpecified(c, true); } else f.SetSpecified(c, false); } } ns->SetAllExplicit(true); ns->CheckNormals(); } }
    return meshObj[id] = po; }

  wstr run(const wstr& path) {
    int e = up.open(path); if (e == 1) return L"Could not open the file: " + path; if (e == 2) return L"This is not a BLACK BOX scene file."; if (e == 3) return L"This file was saved by a newer version. Please update BLACK BOX RENDER.";
    std::vector<BYTE> jb_; up.read("JSON", 0, jb_); JP jp{(const char*)jb_.data(), (const char*)jb_.data() + jb_.size()}; root = jp.val(); if (jp.bad || root.t != J::OBJ) return L"This is not a BLACK BOX scene file."; things = root.get("things"); const J* nodes = root.get("nodes"); const J* files = root.get("files");
    const int total = (nodes ? (int)nodes->a.size() : 0) + (files ? (int)files->a.size() : 0) + 1; prog::begin(total);
    wstr dir = path; size_t d = dir.rfind(L'.'); size_t sl = dir.find_last_of(L"\\/"); if (d != wstr::npos && (sl == wstr::npos || d > sl)) dir = dir.substr(0, d); dir += L"_files"; /* 그림은 장면 파일 옆 폴더에 꺼내 쓴다. 3ds Max의 맵과 뷰포트는 디스크의 파일만 읽는다 */
    if (files && !files->a.empty()) { ckF.go(); prog::stage(L"Taking out the image files", (int)files->a.size()); CreateDirectoryW(dir.c_str(), nullptr); for (auto& f : files->a) { const J* nm = f.get("name"); int id = f.i("id"); if (!nm || !id) continue; wstr n = PathFindFileNameW(w16(nm->s).c_str()); if (n.empty() || n == L"." || n == L"..") continue; if (!packable(n)) { why(L"This file was skipped because of its type or name: " + n); continue; } wstr dst = dir + L"\\" + n; if (up.extract((uint32_t)id, dst)) filePath[id] = dst; else why(L"Could not write the file: " + dst); prog::tick(); } ckF.end(); }
    const double um = root.num("unitMm", mmPerUnit()); if (fabs(um - mmPerUnit()) > 1e-4 * um) { wchar_t q[200]; swprintf_s(q, L"The file uses a different unit (1 unit = %g mm). Sizes were not changed.", um); why(q); }
    Hold hold; theHold.Begin(); ip->DisableSceneRedraw(); prog::stage(L"Loading objects", nodes ? (int)nodes->a.size() : 0);
    if (nodes) for (auto& o : nodes->a) { const int id = o.i("id"); const J* kind = o.get("kind"); Object* ob = nullptr; if (kind && kind->s == "mesh") { ckM.go(); ob = mesh(o.i("mesh")); ckM.end(); } else if (kind && kind->s == "object") { ReferenceTarget* r = make(o.i("object")); if (r && (r->SuperClassID() == GEOMOBJECT_CLASS_ID || r->SuperClassID() == LIGHT_CLASS_ID || r->SuperClassID() == CAMERA_CLASS_ID || r->SuperClassID() == HELPER_CLASS_ID || r->SuperClassID() == SHAPE_CLASS_ID)) ob = (Object*)r; }
      if (!ob) { ob = (Object*)ip->CreateInstance(HELPER_CLASS_ID, Class_ID(DUMMY_CLASS_ID, 0)); const J* bx = o.get("box"); if (ob && bx && bx->a.size() == 6) { Box3 q(Point3((float)bx->a[0].n, (float)bx->a[1].n, (float)bx->a[2].n), Point3((float)bx->a[3].n, (float)bx->a[4].n, (float)bx->a[5].n)); ((DummyObject*)ob)->SetBox(q); } } if (!ob) continue; ckN.go(); INode* n = ip->CreateObjectNode(ob); ckN.end(); if (!n) continue; nodeOf[id] = n;
      if (const J* nm = o.get("name")) n->SetName(w16(nm->s).c_str()); n->SetNodeTM(0, mat(o.get("tm")));
      if (o.i("hidden")) n->Hide(TRUE); n->SetRenderable(o.i("renderable", 1) != 0); n->SetPrimaryVisibility(o.i("cameraVisible", 1) != 0); n->SetSecondaryVisibility(o.i("reflectVisible", 1) != 0); n->SetCastShadows(o.i("castShadows", 1) != 0); n->SetRcvShadows(o.i("receiveShadows", 1) != 0); if (int g = o.i("objectId")) n->SetGBufID(g);
      if (const J* w = o.get("wire")) if (w->a.size() == 3) n->SetWireColor(RGB((int)(w->a[0].n * 255 + .5), (int)(w->a[1].n * 255 + .5), (int)(w->a[2].n * 255 + .5))); if (const J* u = o.get("userProps")) n->SetUserPropBuffer(w16(u->s).c_str());
      if (int m = o.i("mtl")) { ckT.go(); ReferenceTarget* r = make(m); ckT.end(); if (r && r->SuperClassID() == MATERIAL_CLASS_ID) n->SetMtl((Mtl*)r); }
      if (o.i("groupHead")) n->SetGroupHead(TRUE); if (o.i("groupMember")) n->SetGroupMember(TRUE);
      prog::tick(); }
    ckP.go(); if (nodes) for (auto& o : nodes->a) { if (int p = o.i("parent")) { auto a = nodeOf.find(p); auto c = nodeOf.find(o.i("id")); if (a != nodeOf.end() && c != nodeOf.end() && a->second != c->second) { bool loop = false; for (INode* q = a->second; q && !q->IsRootNode(); q = q->GetParentNode()) if (q == c->second) { loop = true; break; } if (!loop) a->second->AttachChild(c->second, 1); } }
      if (const J* ln = o.get("layer")) { auto c = nodeOf.find(o.i("id")); wstr name = w16(ln->s); if (c != nodeOf.end() && !name.empty() && name != L"0") if (ILayerManager* lm = GetCOREInterface13()->GetLayerManager()) { MSTR ms(name.c_str()); ILayer* l = lm->GetLayer(ms); if (!l) l = lm->CreateLayer(ms); if (l) { l->AddToLayer(c->second); if (o.i("layerHidden")) l->Hide(true); } } } }
    for (auto& l : late) { auto a = nodeOf.find(l.node); if (a != nodeOf.end() && l.tab < std::max(1, l.pb->Count(l.id))) l.pb->SetValue(l.id, 0, a->second, l.tab); }
    ckP.end(); prog::stage(L"Finishing", 1); ckE.go();
    if (const J* rd = root.get("render")) { if (int w = rd->i("width")) ip->SetRendWidth(w); if (int h = rd->i("height")) ip->SetRendHeight(h); if (float a = (float)rd->num("pixelAspect"); a > .01f && a < 100) { wchar_t q[80]; swprintf_s(q, L"(renderPixelAspect = %.6f; \"\")", a); runMxs(q); } if (int k = rd->i("renderer")) { ReferenceTarget* r = make(k); if (r && r->SuperClassID() == RENDERER_CLASS_ID) ip->AssignProductionRenderer((Renderer*)r); } }
    if (const J* en = root.get("environment")) { if (int k = en->i("map")) { ReferenceTarget* r = make(k); if (r && r->SuperClassID() == TEXMAP_CLASS_ID) ip->SetEnvironmentMap((Texmap*)r); } ip->SetUseEnvironmentMap(en->i("useMap") != 0); if (const J* c = en->get("color")) if (c->a.size() == 3) ip->SetBackGround(0, Point3((float)c->a[0].n, (float)c->a[1].n, (float)c->a[2].n)); }
    bmpHold(2); for (ReferenceTarget* b : bmps) { MSTR nm = ((MtlBase*)b)->GetName(); bmpSync((Texmap*)b, 0); if (nm.Length()) ((MtlBase*)b)->SetName(nm); } bmpHold(0);
    if (libSkipped) { wchar_t w[160]; swprintf_s(w, L"Maps left at their default settings because the 3ds Max map data was not loaded: %d", libSkipped); why(w); }
    for (MtlBaseLib* l : libs) { l->DeleteAll(); l->MaybeAutoDelete(); } libs.clear();   /* 맵은 이제 재질이 쥐고 있다 */
    for (auto& q : nodeOf) camRefresh(q.second);
    ckE.end(); ckV.go(); ip->EnableSceneRedraw(); theHold.Accept(L"Open BLACK BOX Scene");
    if (int k = root.i("camera")) { auto a = nodeOf.find(k); if (a != nodeOf.end()) { wchar_t q[200]; swprintf_s(q, L"(try (viewport.setCamera (maxOps.getNodeByHandle %u)) catch (); \"\")", (unsigned)a->second->GetHandle()); runMxs(q); } }
    if (const J* w = root.get("view")) { const J* tm = w->get("tm"); const J* ty = w->get("type"); if (tm && ty && !root.i("camera") && tm->a.size() == 12) { const bool pv = ty->s == "view_persp_user"; bool ok = pv; for (const char* q : {"view_top", "view_bottom", "view_left", "view_right", "view_front", "view_back", "view_iso_user"}) ok |= ty->s == q; ViewExp& vp = ip->GetActiveViewExp(); if (ok && vp.IsAlive()) { runMxs(L"(try (viewport.setType #" + w16(ty->s) + L") catch (); \"\")"); vp.SetAffineTM(mat(tm)); const double fv = w->num("fov"), z = w->num("zoom"); if (pv && fv > .01 && fv < 3.1) { wchar_t q[100]; swprintf_s(q, L"(try (viewport.setFOV %.7g) catch (); \"\")", fv * 180 / 3.14159265358979); runMxs(q); } if (!pv && z > 0) { float now = vp.GetVPWorldWidth(Point3(0, 0, 0)); if (now > 0) if (auto* v10 = reinterpret_cast<ViewExp10*>(vp.Execute(ViewExp::kEXECUTE_GET_VIEWEXP_10))) v10->Zoom((float)(z / now)); } } } runMxs(w->i("safeFrame") ? L"(displaySafeFrames = true; \"\")" : L"(displaySafeFrames = false; \"\")"); }
    runMxs(L"(try (if (classof renderers.current) == BLACK_BOX_RENDER do (if not renderers.medit_locked do renderers.medit_locked = true)) catch (); \"\")"); ip->RedrawViews(ip->GetTime()); prog::end(); ckV.end(); if (GetEnvironmentVariableW(L"SKYGI_ENGINE", nullptr, 0)) logMsg(L"Scene file: images %.1f, meshes %.1f, materials %.1f, nodes %.1f, links %.1f, render settings %.1f, views %.1f s", ckF.s, ckM.s, ckT.s, ckN.s, ckP.s, ckE.s, ckV.s);
    wchar_t q[300]; swprintf_s(q, L"Objects: %d\nMeshes: %d\nMaterials: %d\nImage files: %d", (int)nodeOf.size(), (int)meshObj.size(), nMtl, (int)filePath.size()); wstr s = q; if (!filePath.empty()) s += L"\nImage folder: " + dir;
    if (const J* nt = root.get("notes")) for (auto& x : nt->a) if (x.t == J::STR) why(w16(x.s));
    if (!warn.empty()) { s += L"\n\nPlease check:"; for (size_t k = 0; k < warn.size() && k < 12; k++) s += L"\n" + warn[k]; if (warn.size() > 12) { swprintf_s(q, L"\n... and %d more", (int)warn.size() - 12); s += q; } } return s; } };

wstr pick(bool save) {
  wchar_t f[1024] = L""; wstr cur = GetCOREInterface()->GetCurFilePath().data(); if (save && !cur.empty()) { wstr n = PathFindFileNameW(cur.c_str()); size_t d = n.rfind(L'.'); if (d != wstr::npos) n = n.substr(0, d); wcsncpy_s(f, n.c_str(), _TRUNCATE); }
  wstr dir; size_t sl = cur.find_last_of(L"\\/"); if (sl != wstr::npos) dir = cur.substr(0, sl); wstr title = TW(save ? L"Save BLACK BOX Scene" : L"Open BLACK BOX Scene");
  OPENFILENAMEW o{}; o.lStructSize = sizeof o; o.hwndOwner = GetCOREInterface()->GetMAXHWnd(); o.lpstrFilter = L"BLACK BOX Scene (*.bbscene)\0*.bbscene\0"; o.lpstrFile = f; o.nMaxFile = 1024; o.lpstrDefExt = L"bbscene"; o.lpstrTitle = title.c_str(); if (!dir.empty()) o.lpstrInitialDir = dir.c_str();
  o.Flags = OFN_NOCHANGEDIR | OFN_HIDEREADONLY | (save ? OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST : OFN_FILEMUSTEXIST); return (save ? GetSaveFileNameW(&o) : GetOpenFileNameW(&o)) ? wstr(f) : wstr(); }
}

// 파일 이름이 비어 있으면 고르는 창을 띄운다. ask가 꺼져 있으면 아무것도 묻지 않고, 결과 글만 돌려준다
wstr saveBBScene(const wstr& file, bool ask) {
  Interface* ip = GetCOREInterface(); HWND h = ip->GetMAXHWnd(); if (liveOn()) liveStop(true); wstr p = file; if (p.empty()) { if (!ask) return L"No file name"; p = pick(true); if (p.empty()) return L"Canceled"; }
  HCURSOR cur = SetCursor(LoadCursor(nullptr, IDC_WAIT)); wstr s; { Saver sv; s = sv.run(p); } prog::end(); SetCursor(cur); if (ask) MessageBoxW(h, s.c_str(), L"BLACK BOX RENDER", MB_OK | MB_ICONINFORMATION); return s; }
wstr openBBScene(const wstr& file, bool ask) {
  Interface* ip = GetCOREInterface(); HWND h = ip->GetMAXHWnd(); if (liveOn()) liveStop(true); wstr p = file; if (p.empty()) { if (!ask) return L"No file name"; p = pick(false); if (p.empty()) return L"Canceled"; }
  if (ask && ip->GetRootNode()->NumberOfChildren() > 0) { int r = MessageBoxW(h, L"Start a new scene before opening the file?\n\nYes: the current scene is closed first.\nNo: the file is added to the current scene.", L"BLACK BOX RENDER", MB_YESNOCANCEL | MB_ICONQUESTION); if (r == IDCANCEL) return L"Canceled"; if (r == IDYES) { ip->FileReset(FALSE); if (ip->GetRootNode()->NumberOfChildren() > 0) return L"Canceled"; } }
  HCURSOR cur = SetCursor(LoadCursor(nullptr, IDC_WAIT)); wstr s; { Loader ld; ld.ask = ask; s = ld.run(p); } rendMix(false); /* 저장된 보정값과 조명 믹스를 렌더 창에 바로 보인다 */ prog::end(); SetCursor(cur); if (ask) MessageBoxW(h, s.c_str(), L"BLACK BOX RENDER", MB_OK | MB_ICONINFORMATION); return s; }
