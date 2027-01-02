// SkyScatter의 '전체' 미리보기: 원본의 진짜 모양을 그래픽 카드의 인스턴스로 뷰포트에 그린다(렌더와는 관계없다)
#include "nodes.h"
#include "scatview.h"
#include <triobj.h>
#include <algorithm>
#if SKY_GPUVIEW
#include <Graphics/InstanceDisplayGeometry.h>
#include <Graphics/StandardMaterialHandle.h>
#include <Graphics/UpdateDisplayContext.h>
#include <Graphics/UpdateNodeContext.h>
#include <Graphics/IRenderItemContainer.h>
#include <Graphics/MaterialConversionHelper.h>
using namespace MaxSDK::Graphics;
typedef ViewportInstancing::InstanceDisplayGeometry IGeo;
static const double kTris = 4e7;  // 한 번에 그리는 삼각형 수의 상한. 넘으면 면을 솎고 남은 면을 조금 키운다
static const int kOne = 1500000;  // 원본 하나의 상한
struct SvGeo { IRenderGeometryPtr solid, wire; IGeo *s = nullptr, *w = nullptr; };
struct ScatView::Impl { std::vector<SvGeo> g; };
ScatView::ScatView() : d(new Impl) {} ScatView::~ScatView() { delete d; }
void ScatView::clear() { d->g.clear(); ready = false; }

static Point3 cornerN(Mesh& m, int f, int k) { // 스무딩 그룹을 따른 꼭짓점 노멀
  Face& F = m.faces[f]; RVertex& r = m.getRVert(F.v[k]); int n = r.rFlags & NORCT_MASK; DWORD sg = F.smGroup; if (r.rFlags & SPECIFIED_NORMAL) return r.rn.getNormal();
  if (n && sg) { if (n == 1) return r.rn.getNormal(); for (int i = 0; i < n; i++) if (r.ern[i].getSmGroup() & sg) return r.ern[i].getNormal(); } return m.getFaceNormal(f); }
static VertexBufferHandle vbuf(size_t stride, size_t n, void* p) { VertexBufferHandle b; b.Initialize(stride, n, p, BufferUsageStatic, ReadWriteAcess, n > 20000 ? BufferPoolTypeHardwareBuffer : BufferPoolTypeSystemBuffer); return b; }

struct Pc { int f; cutg::Bary b; bool w; }; // 원래 면, 또는 그 면의 조각
static void addGeo(std::vector<SvGeo>& out, Mesh& m, const std::vector<Pc>& fs, float grow, Mtl* mt, DWORD wire, TimeValue t, std::vector<Matrix3>& tm, const std::vector<Matrix3>* own = nullptr, const std::vector<int>* who = nullptr) { // own: 조각마다 다른 자리(잘린 물체). 이때는 월드 좌표로 만든다
  if (fs.empty()) return; int n = (int)fs.size() * 3; std::vector<Point3> P(n), N(n), T(n), B(n); std::vector<unsigned> ix(n), lx; std::vector<DWORD> C(n, 0xffffffff);
  for (int i = 0; i < n; i++) ix[i] = i; bool h1 = m.mapSupport(1) && m.mapFaces(1); std::vector<Matrix3> nt; if (own) for (auto& q : *own) { Matrix3 z = Inverse(q); Matrix3 w; w.IdentityMatrix(); for (int r = 0; r < 3; r++) w.SetRow(r, Point3(z.GetRow(0)[r], z.GetRow(1)[r], z.GetRow(2)[r])); nt.push_back(w); }
  auto mixp = [&](size_t i, Point3* a) { if (fs[i].w) return; Point3 q[3] = {a[0], a[1], a[2]}; for (int k = 0; k < 3; k++) a[k] = q[0] * (float)fs[i].b.v[k][0] + q[1] * (float)fs[i].b.v[k][1] + q[2] * (float)fs[i].b.v[k][2]; };
  for (size_t i = 0; i < fs.size(); i++) { int f = fs[i].f; Point3 a[3], u[3], c3[3]; for (int k = 0; k < 3; k++) { a[k] = m.verts[m.faces[f].v[k]]; u[k] = h1 ? m.mapVerts(1)[m.mapFaces(1)[f].t[k]] : Point3(0, 0, 0); c3[k] = cornerN(m, f, k); } if (grow > 1) { Point3 c = (a[0] + a[1] + a[2]) / 3.f; for (auto& q : a) q = c + (q - c) * grow; }
    if (own) { auto& M = (*own)[(*who)[i]]; auto& W = nt[(*who)[i]]; for (int k = 0; k < 3; k++) { a[k] = a[k] * M; c3[k] = Normalize(VectorTransform(W, c3[k])); } } mixp(i, a); mixp(i, u); mixp(i, c3);
    Point3 e1 = a[1] - a[0], e2 = a[2] - a[0], g = CrossProd(e1, e2); float l = Length(g); g = l > 0 ? g / l : Point3(0, 0, 1); float du1 = u[1].x - u[0].x, dv1 = u[1].y - u[0].y, du2 = u[2].x - u[0].x, dv2 = u[2].y - u[0].y, D = du1 * dv2 - du2 * dv1; Point3 tg = fabsf(D) > 1e-12f ? (e1 * dv2 - e2 * dv1) / D : e1; l = Length(tg); tg = l > 0 ? tg / l : Point3(1, 0, 0); Point3 bt = CrossProd(g, tg); if (D < 0) bt = -bt;
    for (int k = 0; k < 3; k++) { size_t j = i * 3 + k; P[j] = a[k]; N[j] = c3[k]; T[j] = tg; B[j] = bt; if (fs[i].w && (m.faces[f].flags & (EDGE_A << k))) { lx.push_back((unsigned)j); lx.push_back((unsigned)(i * 3 + (k + 1) % 3)); } } }
  BaseMaterialHandle mh; if (mt) mh = MaterialConversionHelper::ConvertMaxToNitrousMaterial(*mt, t, false); if (!mh.IsValid()) { StandardMaterialHandle s; s.Initialize(); AColor c(GetRValue(wire) / 255.f, GetGValue(wire) / 255.f, GetBValue(wire) / 255.f, 1.f); s.SetAmbient(c); s.SetDiffuse(c); s.SetTwoSided(true); mh = s; }
  StandardMaterialHandle wm; wm.Initialize(); { AColor c(GetRValue(wire) / 255.f, GetGValue(wire) / 255.f, GetBValue(wire) / 255.f, 1.f); wm.SetAmbient(AColor(0, 0, 0, 1)); wm.SetDiffuse(AColor(0, 0, 0, 1)); wm.SetEmission(c); }
  VertexBufferHandle vp = vbuf(sizeof(Point3), n, P.data()), vn = vbuf(sizeof(Point3), n, N.data()), vt, vb, vc; std::map<int, VertexBufferHandle> uv;
  auto make = [&](BaseMaterialHandle& h, bool lines) -> IGeo* { // 재질이 바라는 정점 자료를 그 순서대로 채운다
    IGeo* g = new IGeo; MaterialRequiredStreams rs; const MaterialRequiredStreams* rq = h.GetRequiredStreams(); MaterialRequiredStreams def; if (!rq || !rq->GetNumberOfStreams()) { MaterialRequiredStreamElement e; e.SetType(VertexFieldFloat3); e.SetChannelCategory(MeshChannelPosition); def.AddStream(e); e.SetChannelCategory(MeshChannelVertexNormal); def.AddStream(e); rq = &def; }
    for (int i = 0; i < (int)rq->GetNumberOfStreams(); i++) { const MaterialRequiredStreamElement& q = rq->GetStreamElement(i); MaterialRequiredStreamElement e = q; e.SetStreamIndex((unsigned char)rs.GetNumberOfStreams()); e.SetOffset(0); e.SetType(VertexFieldFloat3); VertexBufferHandle b;
      switch (q.GetChannelCategory()) { case MeshChannelPosition: b = vp; break; case MeshChannelVertexNormal: b = vn; break;
        case MeshChannelTangent: if (!vt.IsValid()) vt = vbuf(sizeof(Point3), n, T.data()); b = vt; break; case MeshChannelBitangent: if (!vb.IsValid()) vb = vbuf(sizeof(Point3), n, B.data()); b = vb; break;
        case MeshChannelVertexColor: e.SetType(VertexFieldColor); if (!vc.IsValid()) vc = vbuf(sizeof(DWORD), n, C.data()); b = vc; break;
        default: { int ch = std::max(1, q.GetChannelID()); auto it = uv.find(ch); if (it == uv.end()) { std::vector<Point3> U(n, Point3(0, 0, 0)); int c = m.mapSupport(ch) && m.mapFaces(ch) ? ch : h1 ? 1 : 0; if (c) for (size_t k = 0; k < fs.size(); k++) { for (int j = 0; j < 3; j++) U[k * 3 + j] = m.mapVerts(c)[m.mapFaces(c)[fs[k].f].t[j]]; mixp(k, &U[k * 3]); } it = uv.insert({ch, vbuf(sizeof(Point3), n, U.data())}).first; } b = it->second; } }
      rs.AddStream(e); g->AddVertexBuffer(b); }
    IndexBufferHandle ib; auto& x = lines ? lx : ix; ib.Initialize(IndexTypeInt, x.size(), x.data()); g->SetStreamRequirement(rs); g->SetPrimitiveType(lines ? PrimitiveLineList : PrimitiveTriangleList); g->SetPrimitiveCount(x.size() / (lines ? 2 : 3)); g->SetIndexBuffer(ib);
    ViewportInstancing::InstanceData dt; dt.numInstances = tm.size(); dt.bTransformationsAreInWorldSpace = true; dt.pMatrices = tm.data(); dt.pViewportMaterials = &h; dt.numViewportMaterials = 1; if (!g->CreateInstanceData(dt)) { delete g; return nullptr; } return g; };
  SvGeo r; r.s = make(mh, false); r.solid = IRenderGeometryPtr(r.s); BaseMaterialHandle wh = wm; if (!lx.empty() && (double)lx.size() * tm.size() < kTris) { r.w = make(wh, true); r.wire = IRenderGeometryPtr(r.w); } out.push_back(r); }

void ScatView::build(const ScatSet& set, TimeValue t, size_t showMax) {
  clear(); ready = true; if (set.items.empty() || !showMax) return; std::vector<std::vector<Matrix3>> by(set.src.size()); double st = std::max(1., (double)set.items.size() / showMax); for (double k = 0; k < set.items.size(); k += st) { auto& q = set.items[(size_t)k]; by[q.src].push_back(set.inv[q.src] * q.tm); }
  struct Part { INode* n; Mesh* m; bool del; std::vector<Matrix3>* v; }; std::vector<Part> ps; double tot = 0; struct NV : View { Point2 ViewToScreen(Point3 p) override { return Point2(p.x, p.y); } } view; view.projType = 1; view.fov = 1; view.pixelSize = 1; view.screenW = 640; view.screenH = 480; view.worldToView.IdentityMatrix(); view.affineTM.IdentityMatrix();
  for (size_t i = 0; i < by.size(); i++) { if (by[i].empty()) continue; if (!set.src[i]) { if (i < set.mesh.size() && set.mesh[i] && set.mesh[i]->getNumFaces()) { ps.push_back({nullptr, set.mesh[i].get(), false, &by[i]}); tot += (double)set.mesh[i]->getNumFaces() * by[i].size(); } continue; } /* 털과 풀: 스캐터가 만든 모양 */ std::vector<INode*> ns; scatParts(set.src[i], t, ns); for (INode* q : ns) { Object* o = q->EvalWorldState(t).obj; if (!o || o->SuperClassID() != GEOMOBJECT_CLASS_ID) continue; BOOL del = FALSE; Mesh* m = ((GeomObject*)o)->GetRenderMesh(t, q, view, del); if (!m) continue; if (!m->getNumFaces()) { if (del) m->DeleteThis(); continue; } ps.push_back({q, m, del != 0, &by[i]}); tot += (double)m->getNumFaces() * by[i].size(); } }
  for (auto& p : ps) { Mesh& m = *p.m; m.checkNormals(TRUE); int nf = m.getNumFaces(); double keep = std::min(1., std::min(kTris / std::max(tot, 1.), (double)kOne / nf)); if (nf * keep < 200) keep = std::min(1., 200. / nf); float grow = (float)std::min(3., 1 / sqrt(keep)); Mtl* mt = p.n ? p.n->GetMtl() : set.mtl; DWORD wc = p.n ? p.n->GetWireColor() : set.wire; int ns = mt && mt->IsMultiMtl() ? mt->NumSubMtls() : 0;
    std::map<Mtl*, std::vector<Pc>> part; double acc = 0; for (int f = 0; f < nf; f++) { acc += keep; if (acc < 1) continue; acc -= 1; if (m.faces[f].flags & FACE_HIDDEN) continue; Mtl* q = ns ? mt->GetSubMtl(m.faces[f].getMatID() % ns) : mt; part[q].push_back({f, {}, true}); }
    Matrix3 T; if (p.n) T = p.n->GetObjTMAfterWSM(t); else T.IdentityMatrix(); std::vector<Matrix3> tm(p.v->size()); for (size_t k = 0; k < tm.size(); k++) tm[k] = T * (*p.v)[k]; std::vector<Matrix3> edge; // 경계에 걸친 것은 잘라서 따로 만든다
    if (set.cut) { Box3 b; for (int i = 0; i < m.getNumVerts(); i++) b += m.verts[i]; std::vector<Matrix3> in; for (auto& q : tm) { Box3 z = b * q; if (set.cut->crosses(z.pmin.x, z.pmin.y, z.pmax.x, z.pmax.y)) edge.push_back(q); else if (set.cut->in(z.Center().x, z.Center().y)) in.push_back(q); } tm.swap(in); }
    for (auto& q : part) { if (!tm.empty()) addGeo(d->g, m, q.second, grow, q.first, wc, t, tm); if (edge.empty()) continue; std::vector<Pc> cf; std::vector<int> who; std::vector<int> tmp; std::vector<cutg::S3> sg; size_t step = 1 + (size_t)((double)q.second.size() * edge.size() / 6e6); // 너무 많으면 걸친 물체를 솎는다
      for (size_t e = 0; e < edge.size(); e += step) for (auto& f : q.second) { Point3 a[3]; for (int k = 0; k < 3; k++) a[k] = m.verts[m.faces[f.f].v[k]]; if (grow > 1) { Point3 c = (a[0] + a[1] + a[2]) / 3.f; for (auto& z : a) z = c + (z - c) * grow; } cutg::D3 w[3]; for (int k = 0; k < 3; k++) { Point3 z = a[k] * edge[e]; w[k] = {z.x, z.y, z.z}; } set.cut->tri(w[0], w[1], w[2], tmp, sg, [&](const cutg::Bary& y) { cf.push_back({f.f, y, false}); who.push_back((int)e); }, [&] { cf.push_back(f); who.push_back((int)e); }); }
      std::vector<Matrix3> one(1); one[0].IdentityMatrix(); addGeo(d->g, m, cf, grow, q.first, wc, t, one, &edge, &who); } if (p.del) p.m->DeleteThis(); } }
bool ScatView::items(const UpdateDisplayContext& c, UpdateNodeContext& n, IRenderItemContainer& out) { for (auto& g : d->g) { if (g.s) g.s->GenerateInstances(false, c, n, out); if (g.w) g.w->GenerateInstances(true, c, n, out); } return true; }
#else // 3ds Max 2022까지: 그래픽 카드의 인스턴스가 없어서 메시를 자리마다 직접 그린다. 느리므로 면을 더 많이 솎고, 경계에 걸친 것은 자르지 않고 통째로 그린다
static const double kTris = 6e5; // 한 번에 그리는 삼각형 수의 상한
struct SvOld { Mesh m; std::vector<Material> mt; std::vector<Matrix3> tm; };
struct ScatView::Impl { std::vector<std::unique_ptr<SvOld>> g; };
ScatView::ScatView() : d(new Impl) {} ScatView::~ScatView() { delete d; }
void ScatView::clear() { d->g.clear(); ready = false; }
static Material plain(Color c) { Material m; m.Ka = Point3(c.r, c.g, c.b); m.Kd = m.Ka; m.Ks = Point3(0, 0, 0); m.shininess = 0; m.shinStrength = 0; m.opacity = 1; m.shadeLimit = GW_ILLUM | GW_FLAT | GW_Z_BUFFER | GW_TWO_SIDED; m.dblSided = 1; return m; }
void ScatView::build(const ScatSet& set, TimeValue t, size_t showMax) {
  clear(); ready = true; if (set.items.empty() || !showMax) return; std::vector<std::vector<Matrix3>> by(set.src.size()); double st = std::max(1., (double)set.items.size() / showMax); for (double k = 0; k < set.items.size(); k += st) { auto& q = set.items[(size_t)k]; by[q.src].push_back(set.inv[q.src] * q.tm); }
  struct NV : View { Point2 ViewToScreen(Point3 p) override { return Point2(p.x, p.y); } } view; view.projType = 1; view.fov = 1; view.pixelSize = 1; view.screenW = 640; view.screenH = 480; view.worldToView.IdentityMatrix(); view.affineTM.IdentityMatrix(); double tot = 0;
  auto add = [&](Mesh& m, INode* n, const std::vector<Matrix3>& v) { auto o = std::make_unique<SvOld>(); o->m = m; Matrix3 T; if (n) T = n->GetObjTMAfterWSM(t); else T.IdentityMatrix(); Box3 b; for (int i = 0; i < m.getNumVerts(); i++) b += m.verts[i];
    for (auto& q : v) { Matrix3 w = T * q; if (set.cut) { Point3 c = (b * w).Center(); if (!set.cut->in(c.x, c.y)) continue; } o->tm.push_back(w); } if (o->tm.empty()) return;
    Mtl* mt = n ? n->GetMtl() : set.mtl; DWORD wc = n ? n->GetWireColor() : set.wire; if (!mt) o->mt.push_back(plain(Color(wc))); else if (mt->IsMultiMtl() && mt->NumSubMtls() > 0) for (int i = 0; i < mt->NumSubMtls(); i++) { Mtl* s = mt->GetSubMtl(i); o->mt.push_back(plain(s ? s->GetDiffuse() : Color(wc))); } else o->mt.push_back(plain(mt->GetDiffuse()));
    tot += (double)m.getNumFaces() * o->tm.size(); d->g.push_back(std::move(o)); };
  for (size_t i = 0; i < by.size(); i++) { if (by[i].empty()) continue; if (!set.src[i]) { if (i < set.mesh.size() && set.mesh[i] && set.mesh[i]->getNumFaces()) add(*set.mesh[i], nullptr, by[i]); continue; } std::vector<INode*> ns; scatParts(set.src[i], t, ns);
    for (INode* q : ns) { Object* o = q->EvalWorldState(t).obj; if (!o || o->SuperClassID() != GEOMOBJECT_CLASS_ID) continue; BOOL del = FALSE; Mesh* m = ((GeomObject*)o)->GetRenderMesh(t, q, view, del); if (!m) continue; if (m->getNumFaces()) add(*m, q, by[i]); if (del) m->DeleteThis(); } }
  for (auto& o : d->g) { Mesh& m = o->m; int nf = m.getNumFaces(); double keep = std::min(1., kTris / std::max(tot, 1.)); if (nf * keep < 60) keep = std::min(1., 60. / nf); // 면을 솎고 남은 면을 조금 키운다
    if (keep < 1) { float grow = (float)std::min(3., 1 / sqrt(keep)); std::vector<Point3> P; std::vector<Face> Q; double acc = 0; for (int f = 0; f < nf; f++) { acc += keep; if (acc < 1) continue; acc -= 1; Face a = m.faces[f]; Point3 p[3]; for (int k = 0; k < 3; k++) p[k] = m.verts[a.v[k]]; Point3 c = (p[0] + p[1] + p[2]) / 3.f; int z = (int)P.size(); for (auto& q : p) P.push_back(c + (q - c) * grow); a.setVerts(z, z + 1, z + 2); Q.push_back(a); }
      Mesh w; w.setNumVerts((int)P.size()); w.setNumFaces((int)Q.size()); for (size_t k = 0; k < P.size(); k++) w.setVert((int)k, P[k]); for (size_t k = 0; k < Q.size(); k++) w.faces[k] = Q[k]; m = w; }
    m.InvalidateGeomCache(); m.InvalidateTopologyCache(); m.buildNormals(); } }
void ScatView::draw(GraphicsWindow* g) { DWORD r = g->getRndLimits(); g->setRndLimits((r & ~(GW_WIREFRAME | GW_PICK)) | GW_ILLUM | GW_FLAT | GW_Z_BUFFER | GW_TWO_SIDED); for (auto& o : d->g) for (auto& q : o->tm) { g->setMaterial(o->mt[0]); g->setTransform(q); o->m.render(g, o->mt.data(), nullptr, COMP_ALL, (int)o->mt.size()); } g->setRndLimits(r); }
#endif
