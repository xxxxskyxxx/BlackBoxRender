// SkyGI 프록시: 큰 메시를 장면 밖의 파일(.skyproxy)에 두고 화면에는 간략한 모양만 보여 준다. 다른 렌더러의 플러그인이 없어도 읽힌다
#include "proxy.h"
#include <simpobj.h>
#include <MeshNormalSpec.h>
#include <shlwapi.h>
#include <fstream>
#include <algorithm>
// 파일 순서: 머리말, P(3 실수), idx(3), 법선(3, 8면체 부호), 재질 번호(2바이트, 4의 배수로 채움), 채널마다 [번호, UV 6 실수], 미리보기 P, idx, 재질 번호
struct Hdr { char magic[8]; uint32_t ver, nV, nT, nCh, pV, pT; float mm; float box[6]; uint32_t pad; uint64_t hash; };
static const char kMagic[9] = "SKYPROXY";
static size_t pad4(size_t n) { return (n + 3) & ~(size_t)3; }
static uint64_t need(const Hdr& h) { return sizeof(Hdr) + (uint64_t)h.nV * 12 + (uint64_t)h.nT * 24 + pad4((size_t)h.nT * 2) + (uint64_t)h.nCh * (4 + (uint64_t)h.nT * 24) + (uint64_t)h.pV * 12 + (uint64_t)h.pT * 12 + pad4((size_t)h.pT * 2); }
static uint64_t mix(uint64_t h, const void* p, size_t n) { const uint8_t* b = (const uint8_t*)p; h ^= n; for (; n >= 8; n -= 8, b += 8) { uint64_t v; memcpy(&v, b, 8); h = (h ^ v) * 0x9E3779B97F4A7C15ull; h ^= h >> 29; } uint64_t v = 0; memcpy(&v, b, n); h = (h ^ v) * 0xBF58476D1CE4E5B9ull; return h ^ (h >> 32); }

static bool head(std::ifstream& f, Hdr& h, wstr& err) {
  f.seekg(0, std::ios::end); uint64_t sz = (uint64_t)f.tellg(); f.seekg(0); if (sz < sizeof h || !f.read((char*)&h, sizeof h) || memcmp(h.magic, kMagic, 8)) { err = L"not a BLACK BOX RENDER proxy file"; return false; }
  if (h.ver != 1) { err = L"made by a newer BLACK BOX RENDER"; return false; } if (h.nV > 1000000000u || h.nT > 700000000u || h.nCh > 100 || h.nT < 1 || !(h.mm > 0) || need(h) != sz) { err = L"damaged file"; return false; } return true; }

// 격자 칸마다 점을 하나로 모아 간략한 모양을 만든다
static void preview(const ProxyData& d, std::vector<float>& P, std::vector<uint32_t>& I, std::vector<uint16_t>& M) {
  size_t nt = d.idx.size() / 3; const size_t lim = 15000; if (nt <= lim) { P = d.P; I = d.idx; M = d.mat; return; }
  float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f}; for (size_t i = 0; i < d.P.size(); i++) { lo[i % 3] = std::min(lo[i % 3], d.P[i]); hi[i % 3] = std::max(hi[i % 3], d.P[i]); }
  float ext = std::max(hi[0] - lo[0], std::max(hi[1] - lo[1], hi[2] - lo[2])); if (!(ext > 0)) ext = 1;
  for (float res = 160; res > 4; res *= .8f) {
    P.clear(); I.clear(); M.clear(); std::unordered_map<uint64_t, uint32_t> cell; std::vector<uint32_t> cnt, to(d.P.size() / 3); float k = res / ext;
    for (size_t i = 0; i < to.size(); i++) {
      const float* q = &d.P[i * 3]; uint64_t c = 0; for (int a = 0; a < 3; a++) c = c << 20 | (uint64_t)((q[a] - lo[a]) * k);
      auto r = cell.insert({c, (uint32_t)cnt.size()}); if (r.second) { cnt.push_back(0); P.insert(P.end(), {0, 0, 0}); }
      uint32_t v = to[i] = r.first->second; for (int a = 0; a < 3; a++) P[v * 3 + a] += q[a]; cnt[v]++; }
    for (size_t i = 0; i < P.size(); i++) P[i] /= cnt[i / 3];
    std::set<std::array<uint32_t, 3>> seen;
    for (size_t t = 0; t < nt; t++) {
      uint32_t a = to[d.idx[t * 3]], b = to[d.idx[t * 3 + 1]], c = to[d.idx[t * 3 + 2]]; if (a == b || b == c || a == c) continue;
      std::array<uint32_t, 3> s{a, b, c}; std::sort(s.begin(), s.end()); if (!seen.insert(s).second) continue;
      I.insert(I.end(), {a, b, c}); M.push_back(d.mat[t]); if (M.size() > lim) break; }
    if (M.size() <= lim && !M.empty()) return; }
  P = {lo[0], lo[1], lo[2], hi[0], lo[1], lo[2], hi[0], hi[1], hi[2]}; I = {0, 1, 2}; M = {0}; }

bool proxyHash(const wstr& path, uint64_t& h) { std::ifstream f(path, std::ios::binary); Hdr q; wstr e; if (!f || !head(f, q, e)) return false; h = q.hash; return true; }
uint64_t proxyHashOf(const ProxyData& d) { uint64_t h = mix(1, &d.mm, 4); h = mix(h, d.P.data(), d.P.size() * 4); h = mix(h, d.idx.data(), d.idx.size() * 4); h = mix(h, d.N.data(), d.N.size() * 4); h = mix(h, d.mat.data(), d.mat.size() * 2); for (auto& c : d.ch) { h = mix(h, &c.first, 4); h = mix(h, c.second.data(), c.second.size() * 4); } return h; }
bool saveProxy(const wstr& path, const ProxyData& d, wstr& err) {
  Hdr h{}; memcpy(h.magic, kMagic, 8); h.ver = 1; h.nV = (uint32_t)(d.P.size() / 3); h.nT = (uint32_t)(d.idx.size() / 3); h.nCh = (uint32_t)d.ch.size(); h.mm = d.mm; h.hash = proxyHashOf(d);
  std::vector<float> P; std::vector<uint32_t> I; std::vector<uint16_t> M; preview(d, P, I, M); h.pV = (uint32_t)(P.size() / 3); h.pT = (uint32_t)M.size();
  for (int a = 0; a < 3; a++) { h.box[a] = 1e30f; h.box[3 + a] = -1e30f; } for (size_t i = 0; i < d.P.size(); i++) { h.box[i % 3] = std::min(h.box[i % 3], d.P[i]); h.box[3 + i % 3] = std::max(h.box[3 + i % 3], d.P[i]); }
  wstr tmp = path + L".tmp"; { // 다 쓴 뒤에 이름을 바꿔서, 중간에 멈춰도 반쪽 파일이 남지 않는다
    std::ofstream f(tmp, std::ios::binary | std::ios::trunc); if (!f) { err = L"cannot write to " + path; return false; }
    auto w = [&](const void* p, size_t n) { f.write((const char*)p, (std::streamsize)n); }; uint32_t z = 0; auto wm = [&](const std::vector<uint16_t>& m) { w(m.data(), m.size() * 2); w(&z, pad4(m.size() * 2) - m.size() * 2); };
    w(&h, sizeof h); w(d.P.data(), d.P.size() * 4); w(d.idx.data(), d.idx.size() * 4); w(d.N.data(), d.N.size() * 4); wm(d.mat); for (auto& c : d.ch) { w(&c.first, 4); w(c.second.data(), c.second.size() * 4); }
    w(P.data(), P.size() * 4); w(I.data(), I.size() * 4); wm(M); f.flush(); if (!f) { f.close(); DeleteFileW(tmp.c_str()); err = L"the disk is full or cannot be written: " + path; return false; } }
  if (!MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) { DeleteFileW(tmp.c_str()); err = L"cannot write to " + path; return false; } return true; }
static bool okIdx(const std::vector<uint32_t>& v, uint32_t n) { for (uint32_t i : v) if (i >= n) return false; return true; }
bool loadProxy(const wstr& path, ProxyData& d, wstr& err) {
  std::ifstream f(path, std::ios::binary); Hdr h; if (!f) { err = L"cannot open the file"; return false; } if (!head(f, h, err)) return false;
  auto r = [&](void* p, size_t n) { f.read((char*)p, (std::streamsize)n); }; size_t nt = h.nT;
  d.mm = h.mm; d.P.resize((size_t)h.nV * 3); r(d.P.data(), d.P.size() * 4); d.idx.resize(nt * 3); r(d.idx.data(), nt * 12); d.N.resize(nt * 3); r(d.N.data(), nt * 12); d.mat.resize(pad4(nt * 2) / 2); r(d.mat.data(), d.mat.size() * 2); d.mat.resize(nt);
  d.ch.resize(h.nCh); for (auto& c : d.ch) { r(&c.first, 4); c.second.resize(nt * 6); r(c.second.data(), nt * 24); if (c.first < 0 || c.first > 99) { err = L"damaged file"; return false; } }
  if (!f || !okIdx(d.idx, h.nV)) { err = L"damaged file"; return false; } return true; }
// 화면에 보일 모양. 파일마다 한 번만 읽는다
struct Pv { std::vector<float> P; std::vector<uint32_t> I; std::vector<uint16_t> M; Box3 box; float mm = 1; uint32_t nT = 0, nV = 0; uint64_t size = 0; wstr err; };
static std::shared_ptr<Pv> pvOf(const wstr& f0) {
  static std::map<wstr, std::shared_ptr<Pv>> memo; wstr f = findFile(f0); auto p = std::make_shared<Pv>(); if (f.empty()) { p->err = f0.empty() ? L"No file" : L"File not found"; return p; }
  WIN32_FILE_ATTRIBUTE_DATA a{}; GetFileAttributesExW(f.c_str(), GetFileExInfoStandard, &a); wstr key = f + L"|" + std::to_wstring(a.ftLastWriteTime.dwLowDateTime) + L"|" + std::to_wstring(a.nFileSizeLow); auto it = memo.find(key); if (it != memo.end()) return it->second;
  std::ifstream s(f, std::ios::binary); Hdr h; if (!s || !head(s, h, p->err)) { if (p->err.empty()) p->err = L"cannot open the file"; return p; }
  p->size = need(h); p->mm = h.mm; p->nT = h.nT; p->nV = h.nV; p->box = Box3(Point3(h.box[0], h.box[1], h.box[2]), Point3(h.box[3], h.box[4], h.box[5]));
  size_t tail = (size_t)h.pV * 12 + (size_t)h.pT * 12 + pad4((size_t)h.pT * 2); s.seekg((std::streamoff)(p->size - tail)); p->P.resize((size_t)h.pV * 3); p->I.resize((size_t)h.pT * 3); p->M.resize(pad4((size_t)h.pT * 2) / 2);
  s.read((char*)p->P.data(), p->P.size() * 4); s.read((char*)p->I.data(), p->I.size() * 4); s.read((char*)p->M.data(), p->M.size() * 2); p->M.resize(h.pT); if (!s || !okIdx(p->I, h.pV)) { p->err = L"damaged file"; return p; }
  return memo[key] = p; }
static Point3 unoct(uint32_t v) { float x = ((int)(v & 65535) - 32768) / 32767.f, y = ((int)(v >> 16) - 32768) / 32767.f, z = 1 - fabsf(x) - fabsf(y); if (z < 0) { float ox = x; x = (1 - fabsf(y)) * (ox >= 0 ? 1.f : -1.f); y = (1 - fabsf(ox)) * (y >= 0 ? 1.f : -1.f); } return Normalize(Point3(x, y, z)); }
static bool fullMesh(const wstr& f0, Mesh& m) { // 전체 모양을 3ds Max 메시로 만든다(다른 렌더러로 렌더하거나 수정자를 쓸 때)
  ProxyData d; wstr e, f = findFile(f0); if (f.empty() || !loadProxy(f, d, e)) return false; int nv = (int)d.P.size() / 3, nt = (int)d.idx.size() / 3; float s = d.mm / mmPerUnit();
  m.setNumVerts(nv); m.setNumFaces(nt); for (int i = 0; i < nv; i++) m.setVert(i, d.P[i * 3] * s, d.P[i * 3 + 1] * s, d.P[i * 3 + 2] * s);
  for (int t = 0; t < nt; t++) { m.faces[t].setVerts(d.idx[t * 3], d.idx[t * 3 + 1], d.idx[t * 3 + 2]); m.faces[t].setEdgeVisFlags(1, 1, 1); m.faces[t].setSmGroup(1); m.faces[t].setMatID(d.mat[t]); }
  for (auto& c : d.ch) {
    if (c.first >= m.getNumMaps()) m.setNumMaps(c.first + 1, TRUE); m.setMapSupport(c.first, TRUE); m.setNumMapVerts(c.first, nt * 3); m.setNumMapFaces(c.first, nt);
    for (int t = 0; t < nt; t++) { for (int k = 0; k < 3; k++) m.setMapVert(c.first, t * 3 + k, UVVert(c.second[t * 6 + k * 2], c.second[t * 6 + k * 2 + 1], 0.f)); m.mapFaces(c.first)[t].setTVerts(t * 3, t * 3 + 1, t * 3 + 2); } }
  m.SpecifyNormals(); if (MeshNormalSpec* n = m.GetSpecifiedNormals()) {
    n->SetNumNormals(nt * 3); n->SetNumFaces(nt); for (int t = 0; t < nt; t++) for (int k = 0; k < 3; k++) { n->Normal(t * 3 + k) = unoct(d.N[t * 3 + k]); n->SetNormalExplicit(t * 3 + k, true); n->Face(t).SetNormalID(k, t * 3 + k); n->Face(t).SetSpecified(k, true); }
    n->SetFlag(MESH_NORMAL_NORMALS_BUILT); n->SetFlag(MESH_NORMAL_NORMALS_COMPUTED); }
  m.InvalidateGeomCache(); m.InvalidateTopologyCache(); return true; }

// ---------------------------------------------------------------- 3ds Max 물체
class ProxyCD : public ClassDesc2 { public: int IsPublic() override { return TRUE; } void* Create(BOOL) override; const TCHAR* ClassName() override { return _T("BlackBoxProxy"); } const TCHAR* NonLocalizedClassName() MX_OV { return _T("BlackBoxProxy"); } SClass_ID SuperClassID() override { return GEOMOBJECT_CLASS_ID; } Class_ID ClassID() override { return SKYPROXY_CID; } const TCHAR* Category() override { return _T("BLACK BOX RENDER"); } const TCHAR* InternalName() override { return _T("BlackBoxProxy"); } HINSTANCE HInstance() override { return hInstance; } };
static ProxyCD cdProxy; ClassDesc2* descSkyProxy() { return &cdProxy; }
class ProxyProc : public LangProc { public: void DeleteThis() override {}
  void info(HWND h, IParamBlock2* p) { auto q = pvOf(proxyPath(p)); wstr s = !q->err.empty() ? q->err : std::to_wstring(q->nT) + L" faces, " + std::to_wstring((q->size + 524288) >> 20) + L" MB"; SetDlgItemTextW(h, IDC_SY_INFO, s.c_str()); }
  static void name(IParamMap2* m) { wstr f = proxyPath(m->GetParamBlock()); if (!f.empty()) m->SetText(SY_fileName, PathFindFileNameW(f.c_str())); }   // File 단추에 파일 이름을 적는다(3ds Max는 스스로 적지 않아 None으로 남는다)
  void Update(TimeValue, Interval&, IParamMap2* m) override { info(m->GetHWnd(), m->GetParamBlock()); name(m); }
  INT_PTR Dlg(TimeValue, IParamMap2* m, HWND h, UINT msg, WPARAM, LPARAM) override { if (msg == WM_INITDIALOG) { info(h, m->GetParamBlock()); name(m); return TRUE; } return FALSE; } };
static ProxyProc proxyProc;
SY_BLOCK(&cdProxy, 0);
wstr proxyPath(IParamBlock2* p) { const MCHAR* s = p->GetAssetUser(SY_fileName, 0).GetFileName().data(); return s ? s : L""; }
class PlaceCB : public CreateMouseCallBack { public: int proc(ViewExp* v, int msg, int, int, IPoint2 m, Matrix3& mat) override { if (!v || !v->IsAlive() || msg == MOUSE_ABORT) return CREATE_ABORT; if (msg == MOUSE_POINT || msg == MOUSE_MOVE) mat.SetTrans(v->SnapPoint(m, m, nullptr, SNAP_IN_PLANE)); return msg == MOUSE_POINT ? CREATE_STOP : TRUE; } };
class SkyProxyObj : public SimpleObject2 { public:
  SkyProxyObj() { cdProxy.MakeAutoParamBlocks(this); } void DeleteThis() override { delete this; } Class_ID ClassID() override { return SKYPROXY_CID; } void GetClassName(MSTR& s MX_LOC) MX_CONST override { s = _M("BlackBoxProxy"); } const MCHAR* GetObjectName(MX_LOC1) MX_CONST override { return _M("BlackBoxProxy"); } void InitNodeName(MSTR& s) override { s = _M("BlackBoxProxy"); }
  RefTargetHandle Clone(RemapDir& r) override { SkyProxyObj* n = new SkyProxyObj(); n->ReplaceReference(0, r.CloneRef(pblock2)); n->ivalid.SetEmpty(); BaseClone(this, n, r); return n; } CreateMouseCallBack* GetCreateMouseCallBack() override { static PlaceCB c; return &c; }
  void BeginEditParams(IObjParam* i, ULONG f, Animatable* p) override { SimpleObject2::BeginEditParams(i, f, p); cdProxy.BeginEditParams(i, this, f, p); } void EndEditParams(IObjParam* i, ULONG f, Animatable* n) override { SimpleObject2::EndEditParams(i, f, n); cdProxy.EndEditParams(i, this, f, n); } void InvalidateUI() override { if (pblock2 && pblock2->GetDesc()) pblock2->GetDesc()->InvalidateUI(); }
  BOOL HasUVW() override { return TRUE; } int display() { return pblock2->GetInt(SY_display, 0); }
  void BuildMesh(TimeValue) override {
    ivalid = FOREVER; wstr f = proxyPath(pblock2); int d = display(); mesh.FreeAll(); if (d == 2 && fullMesh(f, mesh)) return; auto p = pvOf(f); float s = p->mm / mmPerUnit();
    if (!p->err.empty() || d == 1) { // 상자. 파일이 없으면 50cm 상자로 자리를 보여 준다
      Box3 b = p->box; if (!p->err.empty()) { float r = 250 / mmPerUnit(); b = Box3(Point3(-r, -r, 0.f), Point3(r, r, 2 * r)); s = 1; }
      static const int F[12][3] = {{0, 2, 3}, {3, 1, 0}, {4, 5, 7}, {7, 6, 4}, {0, 1, 5}, {5, 4, 0}, {1, 3, 7}, {7, 5, 1}, {3, 2, 6}, {6, 7, 3}, {2, 0, 4}, {4, 6, 2}};
      mesh.setNumVerts(8); mesh.setNumFaces(12); for (int i = 0; i < 8; i++) mesh.setVert(i, b[i] * s); for (int i = 0; i < 12; i++) { mesh.faces[i].setVerts(F[i][0], F[i][1], F[i][2]); mesh.faces[i].setEdgeVisFlags(1, 1, 0); mesh.faces[i].setSmGroup(0); } }
    else {
      mesh.setNumVerts((int)p->P.size() / 3); mesh.setNumFaces((int)p->M.size()); for (int i = 0; i < mesh.numVerts; i++) mesh.setVert(i, p->P[i * 3] * s, p->P[i * 3 + 1] * s, p->P[i * 3 + 2] * s);
      for (int i = 0; i < mesh.numFaces; i++) { mesh.faces[i].setVerts(p->I[i * 3], p->I[i * 3 + 1], p->I[i * 3 + 2]); mesh.faces[i].setEdgeVisFlags(1, 1, 1); mesh.faces[i].setSmGroup(0); mesh.faces[i].setMatID(p->M[i]); } }
    mesh.InvalidateGeomCache(); mesh.InvalidateTopologyCache(); }
  Mesh* GetRenderMesh(TimeValue t, INode* n, View& v, BOOL& del) override { if (display() != 2) { Mesh* m = new Mesh(); if (fullMesh(proxyPath(pblock2), *m)) { del = TRUE; return m; } delete m; } return SimpleObject2::GetRenderMesh(t, n, v, del); }
};
void* ProxyCD::Create(BOOL) { return new SkyProxyObj(); }
