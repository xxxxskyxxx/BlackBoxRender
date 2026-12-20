// SkyScatter: 표면 위에 물체를 흩뿌린다. 렌더에서는 같은 메시를 함께 쓰는 조각이라 메모리를 거의 더 쓰지 않는다
#include "nodes.h"
#include "scatview.h"
#include <triobj.h>
#include <shape.h>
#include <bitmap.h>
#include <algorithm>
SKY_CD(cdScat, descSkyScatter, SkyScatterObj, "BlackBoxScatter", HELPER_CLASS_ID, SKYSCATTER_CID)
class ScatAcc : public PBAccessor {}; static ScatAcc scatAcc;
class ScatProc : public LangProc { public:
  void DeleteThis() override {} void info(HWND h, IParamBlock2* p, TimeValue t); void Update(TimeValue t, Interval&, IParamMap2* m) override { info(m->GetHWnd(), m->GetParamBlock(), t); }
  INT_PTR Dlg(TimeValue t, IParamMap2* m, HWND h, UINT msg, WPARAM w, LPARAM) override; };
static ScatProc scatProc;
CT_BLOCK(&cdScat, 0);

struct Rnd { uint64_t s; Rnd(uint32_t a, uint32_t b) { s = ((uint64_t)a << 32 | b) * 0x9E3779B97F4A7C15ull + 0x632BE59BD9B4E019ull; }
  float operator()() { uint64_t z = (s += 0x9E3779B97F4A7C15ull); z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull; z = (z ^ (z >> 27)) * 0x94D049BB133111EBull; return (float)((z ^ (z >> 31)) >> 40) / 16777216.f; } };
struct STri { Point3 a, b, c; float u[6]; };
struct SvView : View { SvView() { projType = 1; fov = 1; pixelSize = 1; screenW = 640; screenH = 480; worldToView.IdentityMatrix(); affineTM.IdentityMatrix(); } Point2 ViewToScreen(Point3 p) override { return Point2(p.x, p.y); } };
static void surfaceTris(INode* n, TimeValue t, std::vector<STri>& out, bool uv) {
  Object* o = n->EvalWorldState(t).obj; if (!o || !o->CanConvertToType(Class_ID(TRIOBJ_CLASS_ID, 0))) return; TriObject* q = (TriObject*)o->ConvertToType(t, Class_ID(TRIOBJ_CLASS_ID, 0)); if (!q) return;
  Mesh& m = q->GetMesh(); Matrix3 T = n->GetObjTMAfterWSM(t); bool flip = T.Parity() != 0, sh = o->SuperClassID() == SHAPE_CLASS_ID, hv = uv && m.mapSupport(1) && m.mapFaces(1);
  for (int i = 0; i < m.getNumFaces(); i++) { STri s; s.a = m.getVert(m.faces[i].v[0]) * T; s.b = m.getVert(m.faces[i].v[flip ? 2 : 1]) * T; s.c = m.getVert(m.faces[i].v[flip ? 1 : 2]) * T;
    for (int k = 0; k < 3; k++) { int z = k && flip ? 3 - k : k; Point3 w = hv ? m.mapVerts(1)[m.mapFaces(1)[i].t[z]] : Point3(.5f, .5f, 0.f); s.u[k * 2] = w.x; s.u[k * 2 + 1] = w.y; } if (sh && CrossProd(s.b - s.a, s.c - s.a).z < 0) { std::swap(s.b, s.c); std::swap(s.u[2], s.u[4]); std::swap(s.u[3], s.u[5]); } out.push_back(s); } // 닫힌 선은 그린 방향과 관계없이 위를 본다
  if (q != o) q->DeleteThis(); }
// 위에서 내려다본 영역. 닫힌 선은 안쪽, 열린 선은 선에서 잰 거리, 물체는 바닥 그림자로 판단한다
struct Region {
  struct Seg { float ax, ay, bx, by; int loop; }; typedef std::vector<std::vector<int>> Grid; std::vector<Seg> segs; std::vector<STri> tris; float margin = 0, x0 = 1e30f, y0 = 1e30f, x1 = -1e30f, y1 = -1e30f, cell = 1; int nx = 0, ny = 0; Grid gt, gs, row; bool any = false;
  void add(INode* n, TimeValue t) {
    if (!n) return; Object* o = n->EvalWorldState(t).obj; if (!o) return; any = true; if (o->SuperClassID() != SHAPE_CLASS_ID) { surfaceTris(n, t, tris, false); return; }
    Matrix3 T = n->GetObjTMAfterWSM(t); PolyShape ps; ((ShapeObject*)o)->MakePolyShape(t, ps); for (int i = 0; i < ps.numLines; i++) { PolyLine& l = ps.lines[i]; int c = l.numPts; for (int k = 0; k + 1 < c + (l.IsClosed() ? 1 : 0); k++) { Point3 a = l.pts[k].p * T, b = l.pts[(k + 1) % c].p * T; segs.push_back({a.x, a.y, b.x, b.y, l.IsClosed() ? 1 : 0}); } } }
  void build(float mg) {
    margin = mg; auto g = [&](float x, float y) { x0 = std::min(x0, x); y0 = std::min(y0, y); x1 = std::max(x1, x); y1 = std::max(y1, y); }; for (auto& s : segs) { g(s.ax, s.ay); g(s.bx, s.by); } for (auto& s : tris) { g(s.a.x, s.a.y); g(s.b.x, s.b.y); g(s.c.x, s.c.y); } if (x0 > x1) return;
    float e = margin + 1e-4f * (x1 - x0 + y1 - y0 + 1e-3f); x0 -= e; y0 -= e; x1 += e; y1 += e; int q = (int)std::min(512.f, 4 + sqrtf((float)(segs.size() + tris.size()))); cell = std::max(x1 - x0, y1 - y0) / q; nx = (int)((x1 - x0) / cell) + 1; ny = (int)((y1 - y0) / cell) + 1; gt.resize((size_t)nx * ny); gs.resize((size_t)nx * ny); row.resize(ny);
    auto put = [&](Grid& G, float ax, float ay, float bx, float by, int id) { int i0 = std::max(0, (int)((ax - margin - x0) / cell)), i1 = std::min(nx - 1, (int)((bx + margin - x0) / cell)), j0 = std::max(0, (int)((ay - margin - y0) / cell)), j1 = std::min(ny - 1, (int)((by + margin - y0) / cell)); for (int j = j0; j <= j1; j++) for (int i = i0; i <= i1; i++) G[(size_t)j * nx + i].push_back(id); };
    for (size_t i = 0; i < segs.size(); i++) { auto& s = segs[i]; float a = std::min(s.ay, s.by), b = std::max(s.ay, s.by); put(gs, std::min(s.ax, s.bx), a, std::max(s.ax, s.bx), b, (int)i); if (s.loop) for (int j = std::max(0, (int)((a - y0) / cell)); j <= std::min(ny - 1, (int)((b - y0) / cell)); j++) row[j].push_back((int)i); }
    for (size_t i = 0; i < tris.size(); i++) { auto& s = tris[i]; put(gt, std::min(s.a.x, std::min(s.b.x, s.c.x)), std::min(s.a.y, std::min(s.b.y, s.c.y)), std::max(s.a.x, std::max(s.b.x, s.c.x)), std::max(s.a.y, std::max(s.b.y, s.c.y)), (int)i); } }
  static float sd(float px, float py, float ax, float ay, float bx, float by) { float dx = bx - ax, dy = by - ay, l = dx * dx + dy * dy, t = l > 0 ? std::max(0.f, std::min(1.f, ((px - ax) * dx + (py - ay) * dy) / l)) : 0; dx = ax + dx * t - px; dy = ay + dy * t - py; return dx * dx + dy * dy; }
  bool hit(float x, float y, bool grow) const { // grow: 영역을 margin만큼 넓힌다. 아니면 선으로 정한 영역을 margin만큼 줄인다
    if (!nx || x < x0 || y < y0 || x > x1 || y > y1) return false; int i = std::min(nx - 1, (int)((x - x0) / cell)), j = std::min(ny - 1, (int)((y - y0) / cell)); size_t k = (size_t)j * nx + i; bool in = false, edge = false; float m2 = std::max(margin * margin, 1e-12f);
    for (int s : row[j]) { auto& q = segs[s]; if ((q.ay > y) != (q.by > y) && x < (q.bx - q.ax) * (y - q.ay) / (q.by - q.ay) + q.ax) in = !in; } for (int s : gs[k]) { auto& q = segs[s]; if (sd(x, y, q.ax, q.ay, q.bx, q.by) < m2) { edge = true; break; } } if (grow ? in || edge : in && !(edge && margin > 0)) return true;
    for (int s : gt[k]) { auto& q = tris[s]; auto cr = [&](const Point3& a, const Point3& b) { return (b.x - a.x) * (y - a.y) - (b.y - a.y) * (x - a.x); }; float a = cr(q.a, q.b), b = cr(q.b, q.c), c = cr(q.c, q.a); if ((a >= 0 && b >= 0 && c >= 0) || (a <= 0 && b <= 0 && c <= 0)) return true;
      if (grow && margin > 0 && (sd(x, y, q.a.x, q.a.y, q.b.x, q.b.y) < m2 || sd(x, y, q.b.x, q.b.y, q.c.x, q.c.y) < m2 || sd(x, y, q.c.x, q.c.y, q.a.x, q.a.y) < m2)) return true; } return false; } };
void scatParts(INode* h, TimeValue t, std::vector<INode*>& out) { if (!h) return; Object* o = h->EvalWorldState(t).obj; if (geoObj(o)) out.push_back(h); for (int i = 0; i < h->NumberOfChildren(); i++) scatParts(h->GetChildNode(i), t, out); }

class SkyScatterObj : public SkyNode<HelperObject>, public MaxSDK::Graphics::IObjectDisplay2 { public:
  SkyScatterObj(BOOL l) { cdScat.MakeAutoParamBlocks(this); if (!l && pb) { float u = 1000 / mmPerUnit(); pb->SetValue(CT_rowX, 0, u); pb->SetValue(CT_rowY, 0, u); pb->SetValue(CT_groupSize, 0, u * 3); } }
  ClassDesc2* cd() const override { return &cdScat; } RefTargetHandle Clone(RemapDir& r) override { auto* n = new SkyScatterObj(TRUE); n->placed = placed; return mk(n, r); } CreateMouseCallBack* GetCreateMouseCallBack() override; bool fixedSize() override { return true; } Color col() override { return Color(.55f, .85f, .35f); }
  void shape(TimeValue, Lines& l) override { // 작은 나무 다섯 그루가 선 땅
    Point3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1); l.rect(Point3(0, 0, 0), X * 70, Y * 70); static const float P[5][3] = {{-40, -35, 55}, {35, -40, 40}, {0, 5, 70}, {-35, 42, 38}, {42, 35, 60}};
    for (auto& q : P) { Point3 a(q[0], q[1], 0.f), b = a + Z * q[2], c = a + Z * (q[2] * .35f), w = X * (q[2] * .28f); l.seg(a, b); l.seg(b, c + w); l.seg(b, c - w); l.seg(c + w, c - w); } }
  ScatSet set; std::vector<Box3> box; TimeValue at = 0; bool ok = false, busy = false; void changed() override { ok = false; view.ready = false; }
  // ---- 고정 배치: 다른 플러그인(Forest Pack)이 놓은 자리를 그대로 간직한다. src는 '뿌릴 물체' 목록의 줄 번호, tm은 이 물체 기준의 자리
  std::vector<ScatItem> placed; Matrix3 hostTM; bool hostSet = false;
  INode* host() { struct E : DependentEnumProc { INode* n = nullptr; int proc(ReferenceMaker* r) override { if (r->SuperClassID() == BASENODE_CLASS_ID) { n = (INode*)r; return DEP_ENUM_HALT; } return DEP_ENUM_CONTINUE; } } e; DoEnumDependents(&e); return e.n; }
  IOResult Save(ISave* s) override { // 물체 하나에 번호 1개와 행렬 값 12개
    if (placed.empty()) return IO_OK; ULONG w; int c = (int)placed.size(); std::vector<float> b((size_t)c * 13); for (int i = 0; i < c; i++) { float* f = &b[(size_t)i * 13]; f[0] = (float)placed[i].src; for (int r = 0; r < 4; r++) { Point3 p = placed[i].tm.GetRow(r); f[1 + r * 3] = p.x; f[2 + r * 3] = p.y; f[3 + r * 3] = p.z; } }
    s->BeginChunk(0x210); s->Write(&c, 4, &w); IOResult q = s->Write(b.data(), (ULONG)(b.size() * 4), &w); s->EndChunk(); return q; }
  IOResult Load(ILoad* l) override {
    while (l->OpenChunk() == IO_OK) { if (l->CurChunkID() == 0x210) { ULONG w; int c = 0; l->Read(&c, 4, &w); if (c > 0 && c <= 20000000) { std::vector<float> b((size_t)c * 13); if (l->Read(b.data(), (ULONG)(b.size() * 4), &w) == IO_OK) { placed.resize(c); for (int i = 0; i < c; i++) { float* f = &b[(size_t)i * 13]; placed[i].src = (int)f[0]; for (int r = 0; r < 4; r++) placed[i].tm.SetRow(r, Point3(f[1 + r * 3], f[2 + r * 3], f[3 + r * 3])); } } } } l->CloseChunk(); } return IO_OK; }
  // ---- '전체' 미리보기
  ScatView view; BaseInterface* GetInterface(Interface_ID id) override { if (id == IOBJECT_DISPLAY2_INTERFACE_ID) return static_cast<MaxSDK::Graphics::IObjectDisplay2*>(this); return SkyNode<HelperObject>::GetInterface(id); }
  unsigned long GetObjectDisplayRequirement() const override { return MaxSDK::Graphics::ObjectDisplayRequireLegacyDisplayMode; } // 아이콘과 상자는 예전 방식으로 그린다
  bool PrepareDisplay(const MaxSDK::Graphics::UpdateDisplayContext&) override { return true; }
  bool UpdatePerNodeItems(const MaxSDK::Graphics::UpdateDisplayContext& c, MaxSDK::Graphics::UpdateNodeContext& n, MaxSDK::Graphics::IRenderItemContainer& out) override {
    if (!pb || pb->GetInt(CT_display, 0) != 3 || busy) { if (view.d) view.clear(); return true; } TimeValue t = GetCOREInterface()->GetTime(); bool fresh = ok && at == t; auto& s = get(t); if (!view.ready || !fresh) { busy = true; view.build(s, t, (size_t)std::max(0, pb->GetInt(CT_showMax, 0))); busy = false; } return view.items(c, n, out); }
  float F(int i, TimeValue t) { return pb->GetFloat(i, t); } int I(int i) { return pb->GetInt(i, 0); }
  const ScatSet& get(TimeValue t) { if (busy) return set; if (pb && I(CT_pattern) == 2 && !placed.empty()) { INode* n = host(); Matrix3 m; if (n) m = n->GetObjectTM(t); else m.IdentityMatrix(); if (!hostSet || !(m == hostTM)) { hostTM = m; hostSet = true; ok = false; view.ready = false; } } /* 고정 배치는 이 물체를 따라 움직인다 */ if (!ok || at != t) { busy = true; build(t); busy = false; ok = true; at = t; } return set; }
  bool density(TimeValue t, std::vector<float>& px, int N) {
    Texmap* m = pb->GetTexmap(CT_densityMap, t); if (!m) return false; BitmapInfo bi; bi.SetType(BMM_FLOAT_RGBA_32); bi.SetWidth(N); bi.SetHeight(N); bi.SetFlags(MAP_HAS_ALPHA); Bitmap* b = TheManager->Create(&bi); if (!b) return false; px.assign((size_t)N * N, 1.f);
    Interval v = FOREVER; m->Update(t, v); m->LoadMapFiles(t); m->RenderBitmap(t, b, 1.f, TRUE); std::vector<BMM_Color_fl> r(N); for (int y = 0; y < N; y++) { b->GetPixels(0, y, N, r.data()); for (int x = 0; x < N; x++) px[(size_t)(N - 1 - y) * N + x] = std::max(0.f, std::min(1.f, (r[x].r + r[x].g + r[x].b) / 3)); } b->DeleteThis(); return true; }
  void build(TimeValue t) {
    set = ScatSet(); box.clear(); if (!I(CT_enabled)) { set.note = L"Off"; return; } std::vector<float> wt, rad, given; { const MCHAR* s = pb->GetStr(CT_ratios, t); wchar_t* e; while (s && *s) { float v = wcstof(s, &e); if (e == s) { s++; continue; } given.push_back(std::max(0.f, v)); s = e; } }
    bool fix = I(CT_pattern) == 2; std::vector<int> slot(pb->Count(CT_sources), -1); std::vector<float> own, sz; { const MCHAR* s = pb->GetStr(CT_sizes, t); wchar_t* e; while (s && *s) { float v = wcstof(s, &e); if (e == s) { s++; continue; } own.push_back(std::max(1e-4f, v)); s = e; } } // own: 물체마다 따로 준 크기
    for (int i = 0; i < pb->Count(CT_sources); i++) { // 회전과 크기는 원본 그대로 두고 위치만 원점으로 옮긴다
      INode* n = pb->GetINode(CT_sources, t, i); if (!n) continue; std::vector<INode*> ps; scatParts(n, t, ps); if (ps.empty()) continue; Matrix3 T = n->GetNodeTM(t), R = T; R.NoTrans(); Matrix3 iv = Inverse(T) * R; Box3 b; for (INode* q : ps) { Box3 z; q->EvalWorldState(t).obj->GetDeformBBox(t, z); if (!z.IsEmpty()) b += z * (q->GetObjectTM(t) * iv); } if (b.IsEmpty()) continue;
      if (I(CT_base) == 0 && !fix) { Point3 c = b.Center(), mv(-c.x, -c.y, -b.pmin.z); iv.Translate(mv); b.Translate(mv); } slot[i] = (int)set.src.size(); sz.push_back(i < (int)own.size() ? own[i] : 1.f); set.src.push_back(n); set.inv.push_back(iv); box.push_back(b); Point3 w = b.Width(); rad.push_back(std::max(w.x, w.y) * .5f); wt.push_back(i < (int)given.size() ? given[i] : given.empty() ? 1.f : 0.f); }
    if (set.src.empty()) { set.note = L"Add objects to scatter"; return; }
    if (fix) { if (placed.empty()) { set.note = L"No saved places. Choose another Pattern"; return; } set.items.reserve(placed.size()); for (auto& q : placed) { int s = q.src >= 0 && q.src < (int)slot.size() ? slot[q.src] : -1; if (s >= 0) set.items.push_back({s, q.tm * hostTM}); } set.note = L" (placed)"; return; }
    double ws = 0; for (float q : wt) ws += q; if (ws <= 0) { set.note = L"All amounts in Mix are 0"; return; }
    std::vector<STri> tr; bool useMap = pb->GetTexmap(CT_densityMap, t) != nullptr; for (int i = 0; i < pb->Count(CT_surfaces); i++) if (INode* n = pb->GetINode(CT_surfaces, t, i)) if (std::find(set.src.begin(), set.src.end(), n) == set.src.end()) surfaceTris(n, t, tr, useMap); if (tr.empty()) { set.note = L"Add a surface to cover"; return; }
    float gs = std::max(F(CT_groupSize, t), 1e-4f), gr = F(CT_groupEdge, t), gm = F(CT_groupMix, t), ge = F(CT_groupEmpty, t) * .01f; bool grp = I(CT_groupOn) != 0; Region in, ex; for (int i = 0; i < pb->Count(CT_areas); i++) in.add(pb->GetINode(CT_areas, t, i), t); for (int i = 0; i < pb->Count(CT_avoid); i++) ex.add(pb->GetINode(CT_avoid, t, i), t); float mg = std::max(0.f, F(CT_margin, t)); in.build(mg); ex.build(mg);
    if (I(CT_cutEdge) || I(CT_cutAreas)) { // 자를 경계: 표면의 테두리, 영역과 피할 곳의 닫힌 선과 물체
      auto c = std::make_shared<cutg::Shape2>(); auto rim = [&](const std::vector<STri>& v, int zone) { cutg::Edge2 e; for (int pass = 0; pass < 2 && e.m.empty(); pass++) for (auto& q : v) { Point3 n = CrossProd(q.b - q.a, q.c - q.a); float l = Length(n); if (l > 0 && (pass ? n.z < -1e-4f * l : n.z > 1e-4f * l)) e.tri(&q.a.x, &q.b.x, &q.c.x); } size_t k = c->s.size(); e.out(c->s); if (zone) for (; k < c->s.size(); k++) c->s[k].zone = zone; };
      if (I(CT_cutEdge)) rim(tr, 0); if (I(CT_cutAreas)) for (int z = 1; z < 3; z++) { const Region& r = z == 1 ? in : ex; for (auto& s : r.segs) if (s.loop) c->s.push_back({s.ax, s.ay, s.bx, s.by, z, 1}); if (!r.tris.empty()) rim(r.tris, z); } if (!c->s.empty()) { c->build(); set.cut = c; } }
    const int N = 512; std::vector<float> dm; if (useMap && !density(t, dm, N)) useMap = false; float c0 = cosf(std::min(F(CT_slopeMax, t), 180.f) * PI / 180) - 1e-5f, c1 = cosf(F(CT_slopeMin, t) * PI / 180) + 1e-5f; std::vector<double> cum; std::vector<Point3> nrm; double A = 0; cum.reserve(tr.size()); nrm.reserve(tr.size());
    for (auto& q : tr) { Point3 n = CrossProd(q.b - q.a, q.c - q.a); float l = Length(n); n = l > 0 ? n / l : Point3(0, 0, 1); nrm.push_back(n); if (l > 0 && n.z >= c0 && n.z <= c1) A += l * .5; cum.push_back(A); } if (A <= 0) { set.note = L"No surface fits the slope limits"; return; }
    int seed = I(CT_seed), lim = std::max(1, I(CT_maxCount)); float s0 = F(CT_sizeMin, t), s1 = std::max(s0, F(CT_sizeMax, t)), turn = F(CT_turn, t) * PI / 180, tilt = F(CT_tilt, t) * PI / 180, al = F(CT_align, t), raise = F(CT_raise, t), sp = F(CT_spacing, t), mr = 0, h0 = F(CT_tallMin, t), h1 = std::max(h0, F(CT_tallMax, t)), lv0 = F(CT_levelMin, t), lv1 = F(CT_levelMax, t); bool noov = I(CT_noOverlap) != 0, lv = I(CT_levelOn) != 0; for (size_t i = 0; i < rad.size(); i++) mr = std::max(mr, rad[i] * sz[i] * s1 * sp); float cell = std::max(2 * mr, 1e-6f);
    struct P { float x, y, z, r; }; std::vector<P> done; std::unordered_map<uint64_t, std::vector<int>> grid; auto key = [](int a, int b, int c) { return ((uint64_t)(uint32_t)a * 0x9E3779B97F4A7C15ull) ^ ((uint64_t)(uint32_t)b * 0xC2B2AE3D27D4EB4Full) ^ ((uint64_t)(uint32_t)c * 0x165667B19E3779F9ull); };
    // 무리 짓기: 흩어 놓은 씨앗 가운데 가장 가까운 것의 물체를 쓴다. 자리를 노이즈로 휘어 경계를 불규칙하게 만든다
    uint32_t gsd = I(CT_seed) * 48271u + 5u; auto ih = [gsd](int a, int b, int c, uint32_t k) { return Rnd((uint32_t)a * 73856093u ^ (uint32_t)b * 19349663u ^ (uint32_t)c * 83492791u, gsd + k); };
    auto noise = [&](Point3 p, uint32_t k) { int a = (int)floorf(p.x), b = (int)floorf(p.y), c = (int)floorf(p.z); float u = p.x - a, v = p.y - b, w = p.z - c, s = 0; u = u * u * (3 - 2 * u); v = v * v * (3 - 2 * v); w = w * w * (3 - 2 * w); for (int i = 0; i < 8; i++) s += (i & 1 ? u : 1 - u) * (i & 2 ? v : 1 - v) * (i & 4 ? w : 1 - w) * ih(a + (i & 1), b + (i >> 1 & 1), c + (i >> 2), k)(); return s * 2 - 1; };
    auto groupAt = [&](Point3 p) -> int { // 물체 번호, 빈 곳이면 -1
      p /= gs; if (gr > 0) { Point3 w(0, 0, 0); float f = .9f, am = 1; for (int o = 0; o < 4; o++) { for (int k = 0; k < 3; k++) w[k] += am * noise(p * f + Point3(17.3f * k, 5.1f * o, 9.7f * k), 100 + o * 3 + k); f *= 2.1f; am *= .55f; } p += w * (gr * .9f); }
      int a = (int)floorf(p.x), b = (int)floorf(p.y), c = (int)floorf(p.z), s = -1; float best = 1e30f; double pick = 0; float hole = 1; for (int i = -1; i < 2; i++) for (int j = -1; j < 2; j++) for (int l = -1; l < 2; l++) { Rnd q = ih(a + i, b + j, c + l, 1); Point3 z; z.x = a + i + q(); z.y = b + j + q(); z.z = c + l + q(); float dd = LengthSquared(z - p) * (.55f + .9f * q()); if (dd < best) { best = dd; pick = q() * ws; hole = q(); } }
      if (hole < ge) return -1; for (int i = 0; i < (int)wt.size(); i++) { if (wt[i] <= 0) continue; s = i; if (pick < wt[i]) break; pick -= wt[i]; } return s; };
    // 한 자리를 시험한다. 조건에 맞으면 놓고 true
    auto tryPut = [&](size_t f, float u, float v, uint32_t id) -> bool {
      const STri& q = tr[f]; Point3 p = q.a * (1 - u - v) + q.b * u + q.c * v, n = nrm[f]; Rnd r(id, seed * 7919u + 17u);
      if (useMap) { float x = q.u[0] * (1 - u - v) + q.u[2] * u + q.u[4] * v, y = q.u[1] * (1 - u - v) + q.u[3] * u + q.u[5] * v; x -= floorf(x); y -= floorf(y); if (r() >= dm[(size_t)std::min(N - 1, (int)(y * N)) * N + std::min(N - 1, (int)(x * N))]) return false; }
      if (lv && (p.z < lv0 || p.z > lv1)) return false; if (in.any && !in.hit(p.x, p.y, false)) return false; if (ex.any && ex.hit(p.x, p.y, true)) return false;
      double k = r() * ws; int s = -1; for (int i = 0; i < (int)wt.size(); i++) { if (wt[i] <= 0) continue; s = i; if (k < wt[i]) break; k -= wt[i]; } if (grp) { int g = groupAt(p); if (g < 0) return false; if (gm <= 0 || Rnd(id, seed * 31337u + 3u)() >= gm) s = g; } float z = (s0 + (s1 - s0) * r()) * sz[s];
      if (noov) { float rr = rad[s] * z * sp; int a = (int)floorf(p.x / cell), b = (int)floorf(p.y / cell), c = (int)floorf(p.z / cell);
        for (int i = -1; i < 2; i++) for (int j = -1; j < 2; j++) for (int l = -1; l < 2; l++) { auto g = grid.find(key(a + i, b + j, c + l)); if (g != grid.end()) for (int o : g->second) { auto& w = done[o]; float dx = w.x - p.x, dy = w.y - p.y, dz = w.z - p.z, d = w.r + rr; if (dx * dx + dy * dy + dz * dz < d * d) return false; } }
        grid[key(a, b, c)].push_back((int)done.size()); done.push_back({p.x, p.y, p.z, rr}); }
      float th = (r() * 2 - 1) * turn; Point3 X(cosf(th), sinf(th), 0.f), Y(-sinf(th), cosf(th), 0.f), Z(0, 0, 1); auto lean = [&](Point3 to) { // Z를 to 쪽으로 눕히는 가장 짧은 회전
        Point3 ax = CrossProd(Point3(0, 0, 1), to); float sl = Length(ax), cl = to.z; if (sl < 1e-6f) return; ax /= sl; auto rot = [&](Point3 q2) { return q2 * cl + CrossProd(ax, q2) * sl + ax * (DotProd(ax, q2) * (1 - cl)); }; X = rot(X); Y = rot(Y); Z = rot(Z); };
      if (tilt > 0) { float a = r() * 2 * PI, b = r() * tilt; lean(Point3(sinf(b) * cosf(a), sinf(b) * sinf(a), cosf(b))); } Point3 up(0, 0, 1); if (al > 0) { up = Normalize(up * (1 - al) + (n.z < -.999f ? Normalize(Point3(1e-3f, 0.f, -1.f)) : n) * al); lean(up); }
      float tall = h1 > h0 ? h0 + (h1 - h0) * r() : h0; /* 맨 끝에서 뽑아야 예전 장면의 자리가 그대로다 */ Matrix3 m; m.IdentityMatrix(); m.SetRow(0, X * z); m.SetRow(1, Y * z); m.SetRow(2, Z * (z * tall)); m.SetTrans(p + up * raise); set.items.push_back({s, m}); return true; };
    if (I(CT_pattern) == 0) { // 개수를 정했으면 자리가 거절돼도 다시 찾고, 밀도로 정했으면 한 번씩만 본다
      bool strict = I(CT_countMode) == 0; float m2 = mmPerUnit() * mmPerUnit() * 1e-6f; double want = strict ? I(CT_count) : A * m2 * F(CT_density, t); bool cut = want > lim; want = std::min(want, (double)lim); double tries = strict ? want * 30 + 1000 : want; uint32_t id = 0;
      for (double i = 0; i < tries && set.items.size() < (size_t)want; i++, id++) { Rnd r(id, seed * 2654435761u); double x = ((double)r() + (double)r() / 16777216.) * A; size_t f = std::upper_bound(cum.begin(), cum.end(), x) - cum.begin(); if (f >= tr.size()) f = tr.size() - 1; float a = sqrtf(r()), b = r(); tryPut(f, 1 - a, b * a, id); if (strict && i > 20000 && set.items.size() < i * .0005) break; }
      if (cut) set.note = L" (limit)"; else if (strict && set.items.size() < (size_t)want) set.note = L" (full)"; }
    else { // 줄 맞춤: 위에서 본 격자점이 닿는 면에 놓는다
      float X = std::max(F(CT_rowX, t), 1e-4f), Y = std::max(F(CT_rowY, t), 1e-4f), a = F(CT_rowAngle, t) * PI / 180, ca = cosf(a), sa = sinf(a), sh = F(CT_rowShift, t), jt = F(CT_rowJitter, t) * .01f, pj = jt * .5f; bool cut = false; auto L2 = [&](Point3 p) { return Point2(p.x * ca + p.y * sa, -p.x * sa + p.y * ca); };
      for (size_t f = 0; f < tr.size() && !cut; f++) {
        if (nrm[f].z < c0 || nrm[f].z > c1 || fabsf(nrm[f].z) < 1e-4f) continue; auto& q = tr[f]; Point2 A2 = L2(q.a), B2 = L2(q.b), C2 = L2(q.c); auto cr = [](Point2 p, Point2 e, float x, float y) { return (double)(e.x - p.x) * (y - p.y) - (double)(e.y - p.y) * (x - p.x); }; double D = cr(A2, B2, C2.x, C2.y); if (fabs(D) < 1e-12) continue; float sg = D > 0 ? 1.f : -1.f;
        float lo = std::min(A2.y, std::min(B2.y, C2.y)), hi = std::max(A2.y, std::max(B2.y, C2.y)), xl = std::min(A2.x, std::min(B2.x, C2.x)), xh = std::max(A2.x, std::max(B2.x, C2.x));
        auto inside = [&](Point2 p, Point2 e, float x, float y, double& w) { bool sw = e.x < p.x || (e.x == p.x && e.y < p.y); w = sw ? -cr(e, p, x, y) : cr(p, e, x, y); w *= sg; return w > 0 || (w == 0 && (sw ? sg < 0 : sg > 0)); }; // 이웃한 두 면의 공유 모서리에 걸린 점은 한쪽에만 놓는다
        for (int j = (int)floorf(lo / Y - pj); j <= (int)ceilf(hi / Y + pj) && !cut; j++) for (int i = (int)floorf(xl / X - pj - 1); i <= (int)ceilf(xh / X + pj + 1); i++) {
            uint32_t h = (uint32_t)i * 73856093u ^ (uint32_t)j * 19349663u; Rnd r(h, seed + 99u); float x = (i + (j & 1 ? sh : 0.f) + (r() - .5f) * jt) * X, y = (j + (r() - .5f) * jt) * Y; double wa, wb, wc; if (!inside(B2, C2, x, y, wa) || !inside(C2, A2, x, y, wb) || !inside(A2, B2, x, y, wc)) continue;
            if (set.items.size() >= (size_t)lim) { cut = true; break; } double S = wa + wb + wc; if (S > 0) tryPut(f, (float)(wb / S), (float)(wc / S), h); } }
      if (cut) set.note = L" (limit)"; } }
  // ---- 화면: 놓인 자리를 상자나 십자로 보여 준다(아이콘과 따로 그린다)
  int Display(TimeValue t, INode* n, ViewExp* v, int f) override {
    SkyNode::Display(t, n, v, f); int d = I(CT_display); if (!d || d == 3 || !v || !v->IsAlive()) return 0; auto& s = get(t); size_t mx = std::max(0, I(CT_showMax)); if (s.items.empty() || !mx) return 0; GraphicsWindow* g = v->getGW(); DWORD r = g->getRndLimits(); g->setRndLimits(GW_WIREFRAME | GW_Z_BUFFER); g->setColor(LINE_COLOR, n->Selected() ? Color(GetUIColor(COLOR_SELECTION)) : col());
    double st = std::max(1., (double)s.items.size() / mx); static const int E[16] = {0, 1, 3, 2, 0, 4, 5, 7, 6, 4, 5, 1, 3, 7, 6, 2};
    for (double k = 0; k < s.items.size(); k += st) { auto& q = s.items[(size_t)k]; g->setTransform(q.tm); Box3& b = box[q.src]; if (d == 1) { Point3 p[17]; for (int i = 0; i < 16; i++) p[i] = b[E[i]]; g->polyline(16, p, nullptr, nullptr, FALSE, nullptr); } else { Point3 c = b.Center(), p[3]; for (int i = 0; i < 3; i++) { Point3 o(0, 0, 0); o[i] = b.Width()[i] * .5f; p[0] = c - o; p[1] = c + o; g->polyline(2, p, nullptr, nullptr, FALSE, nullptr); } } }
    g->setRndLimits(r); return 0; }
  void GetWorldBoundBox(TimeValue t, INode* n, ViewExp* v, Box3& b) override { SkyNode::GetWorldBoundBox(t, n, v, b); if (!I(CT_display)) return; auto& s = get(t); for (auto& q : s.items) { b += box[q.src].pmin * q.tm; b += box[q.src].pmax * q.tm; } }
};
void* cdScat_T::Create(BOOL l) { return new SkyScatterObj(l); }
CreateMouseCallBack* SkyScatterObj::GetCreateMouseCallBack() { return maker(this, [](auto&, ViewExp* v, int msg, int, IPoint2 m, Matrix3& mat) -> int { mat.SetTrans(v->SnapPoint(m, m, nullptr, SNAP_IN_PLANE)); return msg == MOUSE_POINT ? CREATE_STOP : TRUE; }); }
static SkyScatterObj* scatOf(INode* n) { Object* o = n ? n->GetObjectRef() : nullptr; o = o ? o->FindBaseObject() : nullptr; return o && o->ClassID() == SKYSCATTER_CID ? (SkyScatterObj*)o : nullptr; }
void scatPlaced(Object* o, std::vector<ScatItem>& v) { if (!o || o->ClassID() != SKYSCATTER_CID) return; auto* c = (SkyScatterObj*)o; c->placed.swap(v); c->changed(); }
const ScatSet& scatterOf(INode* n, TimeValue t) { static ScatSet none; auto* o = scatOf(n); return o ? o->get(t) : none; }
static wstr num(size_t n) { wstr s = std::to_wstring(n); for (int i = (int)s.size() - 3; i > 0; i -= 3) s.insert(i, L","); return s; }
void ScatProc::info(HWND h, IParamBlock2* p, TimeValue t) { if (!GetDlgItem(h, IDC_CT_INFO)) return; auto* c = (SkyScatterObj*)p->GetOwner(); if (!c) return; auto& s = c->get(t); SetDlgItemTextW(h, IDC_CT_INFO, (s.items.empty() && !s.note.empty() && s.note[0] != L' ' ? s.note : num(s.items.size()) + L" objects" + s.note).c_str()); }
// 메시에서 경계 밖을 잘라 낸다. 0 그대로, 1 잘림, 2 모두 사라짐
static int cutMesh(Mesh& m, const Matrix3& T, const cutg::Shape2& c, Mesh& o) {
  std::vector<int> tmp; std::vector<cutg::S3> sg; struct F { int f; cutg::Bary b; bool w; }; std::vector<F> v; bool ch = false; auto d = [](Point3 p) { return cutg::D3{p.x, p.y, p.z}; }; int nf = m.getNumFaces(); for (int f = 0; f < nf; f++) { bool w = false; auto q = [&](int k) { return d(m.verts[m.faces[f].v[k]] * T); }; c.tri(q(0), q(1), q(2), tmp, sg, [&](const cutg::Bary& b) { v.push_back({f, b, false}); }, [&] { v.push_back({f, {}, true}); w = true; }); ch |= !w; }
  if (!ch) return 0; if (v.empty()) return 2; std::vector<Point3> P; std::vector<int> mp(m.getNumVerts(), -1); std::vector<std::vector<Point3>> U; std::vector<int> chs; for (int k = 1; k < m.getNumMaps(); k++) if (m.mapSupport(k) && m.mapFaces(k)) chs.push_back(k); U.resize(chs.size()); o.setNumFaces((int)v.size());
  for (size_t i = 0; i < v.size(); i++) { Face& a = m.faces[v[i].f]; Face& b = o.faces[i]; b = a; for (int k = 0; k < 3; k++) { if (v[i].w) { int& q = mp[a.v[k]]; if (q < 0) { q = (int)P.size(); P.push_back(m.verts[a.v[k]]); } b.v[k] = q; } else { Point3 p(0, 0, 0); for (int j = 0; j < 3; j++) p += m.verts[a.v[j]] * (float)v[i].b.v[k][j]; b.v[k] = (DWORD)P.size(); P.push_back(p); } }
    for (size_t z = 0; z < chs.size(); z++) { auto& t = m.mapFaces(chs[z])[v[i].f]; for (int k = 0; k < 3; k++) { Point3 p(0, 0, 0); if (v[i].w) p = m.mapVerts(chs[z])[t.t[k]]; else for (int j = 0; j < 3; j++) p += m.mapVerts(chs[z])[t.t[j]] * (float)v[i].b.v[k][j]; U[z].push_back(p); } } }
  o.setNumVerts((int)P.size()); for (size_t i = 0; i < P.size(); i++) o.verts[i] = P[i]; for (size_t z = 0; z < chs.size(); z++) { int k = chs[z]; o.setMapSupport(k, TRUE); o.setNumMapVerts(k, (int)U[z].size()); o.setNumMapFaces(k, (int)v.size()); for (size_t i = 0; i < U[z].size(); i++) o.mapVerts(k)[i] = U[z][i]; for (size_t i = 0; i < v.size(); i++) for (int j = 0; j < 3; j++) o.mapFaces(k)[i].t[j] = (DWORD)(i * 3 + j); }
  o.InvalidateGeomCache(); o.InvalidateTopologyCache(); return 1; }
int scatBake(INode* n) { // 조각을 진짜 물체(인스턴스)로 만든다. 너무 많으면 음수로 개수를 돌려준다
  auto* c = scatOf(n); if (!c) return 0; Interface* ip = GetCOREInterface(); TimeValue t = ip->GetTime(); ScatSet s = c->get(t); if (s.items.size() > 5000) return -(int)s.items.size(); if (s.items.empty()) return 0; int k = 0; theHold.Begin();
  for (auto& q : s.items) { std::vector<INode*> ps; scatParts(s.src[q.src], t, ps); for (INode* a : ps) { TriObject* cut = nullptr; if (s.cut) if (GeomObject* g = (GeomObject*)a->EvalWorldState(t).obj) { Matrix3 T = a->GetObjTMAfterWSM(t) * s.inv[q.src] * q.tm; Box3 b; g->GetDeformBBox(t, b); b = b * T; if (s.cut->crosses(b.pmin.x, b.pmin.y, b.pmax.x, b.pmax.y)) { SvView v; BOOL del = FALSE; if (Mesh* m = g->GetRenderMesh(t, a, v, del)) { cut = CreateNewTriObject(); int r = cutMesh(*m, T, *s.cut, cut->GetMesh()); if (del) m->DeleteThis(); if (r != 1) { cut->DeleteThis(); cut = nullptr; } if (r == 2) continue; } } else if (!s.cut->in(b.Center().x, b.Center().y)) continue; }
    INode* z = ip->CreateObjectNode(cut ? (Object*)cut : a->GetObjectRef()); MSTR nm = a->GetName(); ip->MakeNameUnique(nm); z->SetName(nm); z->SetMtl(a->GetMtl()); z->SetWireColor(a->GetWireColor()); z->SetObjOffsetPos(a->GetObjOffsetPos()); z->SetObjOffsetRot(a->GetObjOffsetRot()); z->SetObjOffsetScale(a->GetObjOffsetScale()); z->SetNodeTM(t, a->GetNodeTM(t) * s.inv[q.src] * q.tm); k++; } }
  c->pb->SetValue(CT_enabled, t, 0); theHold.Accept(L"Make Real Objects"); ip->RedrawViews(t); return k; }
INT_PTR ScatProc::Dlg(TimeValue t, IParamMap2* m, HWND h, UINT msg, WPARAM w, LPARAM) {
  IParamBlock2* p = m->GetParamBlock(); auto* c = (SkyScatterObj*)p->GetOwner(); if (msg == WM_INITDIALOG) { info(h, p, t); return TRUE; } if (msg != WM_COMMAND || !c) return FALSE; Interface* ip = GetCOREInterface(); int id = LOWORD(w);
  if (id == IDC_CT_SURFLIST) pickNodes(p, CT_surfaces, _M("Surfaces to Cover")); else if (id == IDC_CT_SRCLIST) pickNodes(p, CT_sources, _M("Objects to Scatter"), true);
  else if (id == IDC_CT_SEED) { theHold.Begin(); p->SetValue(CT_seed, t, (p->GetInt(CT_seed, t) + 1) % 1000000); theHold.Accept(L"New Arrangement"); }
  else if (id == IDC_CT_BAKE) { struct E : DependentEnumProc { INode* n = nullptr; int proc(ReferenceMaker* r) override { if (r->SuperClassID() == BASENODE_CLASS_ID && scatOf((INode*)r)) { n = (INode*)r; return DEP_ENUM_HALT; } return DEP_ENUM_CONTINUE; } } e; c->DoEnumDependents(&e); int k = scatBake(e.n); if (k < 0) MessageBoxW(ip->GetMAXHWnd(), (L"This would make " + num(-k) + L" real objects. Lower the number to 5,000 or less first.").c_str(), L"BLACK BOX RENDER", MB_OK | MB_ICONINFORMATION); }
  else return FALSE; m->Invalidate(); info(h, p, t); ip->RedrawViews(t); return TRUE; }
