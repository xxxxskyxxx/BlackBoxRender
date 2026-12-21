// 시험·일괄 렌더용 명령줄 도구: skygi_cli <장면.sgs | 내장 시험장면> [옵션]
#include "engine.h"
#include <windows.h>
#include <fstream>
#include <map>
struct Builder { // 시험 장면 만들기
  std::vector<uint8_t> b; std::vector<SgInstance> in; std::vector<int> tab; std::vector<SgMaterial> mt; std::vector<SgLight> li; std::vector<SgTexNode> tx; std::vector<SgClip> cl; std::vector<SgCutSeg> cs; std::vector<SgDecal> dc; int ni = 0; int nm = 0, nn = 0; std::string names;
  void raw(const void* p, size_t n) { b.insert(b.end(), (const uint8_t*)p, (const uint8_t*)p + n); }
  void chunk(uint32_t t, uint32_t c, const void* p, size_t n) { SgChunk h{t, c, n}; raw(&h, sizeof h); raw(p, n); while (b.size() % 8) b.push_back(0); }
  Builder() { SgFileHeader h{SGS_MAGIC, SGS_VERSION, 0}; raw(&h, sizeof h); }
  int name(const char* s) { names += s; names.push_back(0); return nn++; }
  int mesh(const std::vector<v3>& P, const std::vector<uint32_t>& I, const std::vector<v3>* N = nullptr) {
    SgMeshHeader h{0, (uint32_t)P.size(), (uint32_t)I.size() / 3, 1, 1}; std::vector<uint8_t> d; auto r = [&](const void* p, size_t n) { d.insert(d.end(), (const uint8_t*)p, (const uint8_t*)p + n); };
    r(&h, sizeof h); r(P.data(), P.size() * 12); r(I.data(), I.size() * 4);
    for (size_t i = 0; i < I.size(); i += 3) { v3 g = norm(cross(P[I[i + 1]] - P[I[i]], P[I[i + 2]] - P[I[i]])); for (int k = 0; k < 3; k++) { uint32_t e = octEnc(N ? (*N)[I[i + k]] : g); r(&e, 4); } }
    for (size_t i = 0; i < I.size(); i++) { float uv[2] = {P[I[i]].x * .01f, P[I[i]].y * .01f + P[I[i]].z * .01f}; r(uv, 8); }
    std::vector<uint16_t> m(h.nTris, 0); r(m.data(), m.size() * 2); chunk(SGC_MESH, 1, d.data(), d.size()); return nm++;
  }
  int mat(const SgMaterial& m, const char* n) { mt.push_back(m); mt.back().name = name(n); return (int)mt.size() - 1; }
  void inst(int mesh, int m, const char* n, int light = -1, int vis = 31) {
    SgInstance i{}; i.mesh = mesh; i.matOffset = (int)tab.size(); i.matCount = 1; tab.push_back(m); i.vis = vis; i.objName = name(n); i.nodeId = (int)in.size(); i.rnd = hash32(i.nodeId + 1); i.light = light; i.layerName = -1; i.xform[0] = i.xform[5] = i.xform[10] = 1; in.push_back(i);
  }
  int image() { // 방향을 알아볼 수 있는 시험 그림(화살표)
    const int n = 128; std::vector<uint8_t> d(sizeof(SgImageHeader) + n * n * 4); SgImageHeader h{1, n, n, SGI_RGBA8_SRGB, 1}; memcpy(d.data(), &h, sizeof h); uint8_t* p = d.data() + sizeof h;
    for (int y = 0; y < n; y++) for (int x = 0; x < n; x++, p += 4) { float u = (x + .5f) / n, v = 1 - (y + .5f) / n; bool ar = (v > .55f && v < .85f && fabsf(u - .5f) < (.85f - v)) || (v > .15f && v <= .55f && fabsf(u - .5f) < .07f); p[0] = ar ? 30 : 200; p[1] = ar ? 60 : 190; p[2] = ar ? 150 : 170; p[3] = 255; }
    chunk(SGC_IMAGE, 1, d.data(), d.size()); return ni++; }
  int tex(int type, std::function<void(SgTexNode&)> f) { SgTexNode t; sgDefault(t); t.type = type; f(t); tx.push_back(t); return (int)tx.size() - 1; }
  int quad(v3 a, v3 b, v3 c, v3 d) { return mesh({a, b, c, d}, {0, 1, 2, 0, 2, 3}); }
  int box(v3 c, v3 h, float rot) {
    std::vector<v3> P; float cr = cosf(rot), sr = sinf(rot); for (int i = 0; i < 8; i++) { v3 q = V(i & 1 ? h.x : -h.x, i & 2 ? h.y : -h.y, i & 4 ? h.z : -h.z); P.push_back(c + V(q.x * cr - q.y * sr, q.x * sr + q.y * cr, q.z)); }
    return mesh(P, {0, 2, 3, 0, 3, 1, 4, 5, 7, 4, 7, 6, 0, 1, 5, 0, 5, 4, 2, 6, 7, 2, 7, 3, 0, 4, 6, 0, 6, 2, 1, 3, 7, 1, 7, 5});
  }
  int sphere(v3 c, float r, int n = 64) {
    std::vector<v3> P, N; std::vector<uint32_t> I; for (int j = 0; j <= n; j++) for (int i = 0; i <= 2 * n; i++) { float t = j * SG_PI / n, p = i * SG_PI / n; v3 d = V(sinf(t) * cosf(p), sinf(t) * sinf(p), cosf(t)); P.push_back(c + d * r); N.push_back(d); }
    for (int j = 0; j < n; j++) for (int i = 0; i < 2 * n; i++) { uint32_t a = j * (2 * n + 1) + i, e = a + 2 * n + 1; if (j) I.insert(I.end(), {a, e, a + 1}); if (j < n - 1) I.insert(I.end(), {a + 1, e, e + 1}); }
    return mesh(P, I, &N);
  }
  void rect(v3 p, v3 u, v3 v, v3 L, int g) {
    SgLight l{}; l.type = SGL_RECT; l.flags = SGLF_REFLECT | SGLF_CAMERA; l.group = g; v3 n = norm(cross(u, v)); memcpy(l.p, &p, 12); memcpy(l.u, &u, 12); memcpy(l.v, &v, 12); memcpy(l.n, &n, 12); memcpy(l.L, &L, 12); l.area = 4 * length(cross(u, v)); l.spotCos0 = -2; l.tex = l.ies = -1;
    int q = quad(p - u - v, p + u - v, p + u + v, p - u + v); li.push_back(l); inst(q, 0, "light", (int)li.size() - 1, 7);
  }
  std::vector<uint8_t> done(const SgSettings& s, const SgCamera& c, const SgEnv& e, const SgPost& p) {
    auto a = [&](uint32_t t, auto& v) { chunk(t, (uint32_t)v.size(), v.data(), v.size() * sizeof(v[0])); }; a(SGC_INSTANCES, in); a(SGC_MATTABLE, tab); a(SGC_MATERIALS, mt); a(SGC_LIGHTS, li); a(SGC_TEXNODES, tx); a(SGC_CLIPS, cl); a(SGC_CUTS, cs); a(SGC_DECALS, dc);
    chunk(SGC_NAMES, nn, names.data(), names.size()); chunk(SGC_SETTINGS, 1, &s, sizeof s); chunk(SGC_CAMERA, 1, &c, sizeof c); chunk(SGC_ENV, 1, &e, sizeof e); chunk(SGC_POST, 1, &p, sizeof p); ((SgFileHeader*)b.data())->totalSize = b.size(); return b;
  }
};
static void lookAt(SgCamera& c, v3 eye, v3 tgt, float fov) { v3 z = norm(eye - tgt), x = norm(cross(V(0, 0, 1), z)), y = cross(z, x); float m[12] = {x.x, y.x, z.x, eye.x, x.y, y.y, z.y, eye.y, x.z, y.z, z.z, eye.z}; memcpy(c.xform, m, 48); c.tanHalfX = tanf(fov * .5f * SG_PI / 180); }
static std::vector<uint8_t> demo(const std::string& k, SgSettings s) {
  Builder B; SgCamera c; sgDefault(c); SgEnv e; sgDefault(e); SgPost p; sgDefault(p); SgMaterial m, q; sgDefault(m); m.base = sgp1(.8f); m.rough = sgp1(1); m.spec = sgp1(0); int white = B.mat(m, "white"); auto col = [&](float r, float g, float b, const char* n) { SgMaterial t = m; t.base = sgp(r, g, b); return B.mat(t, n); };
  if (k.rfind("furnace", 0) == 0) { // 흰 화로 시험: 에너지를 보존하면 공이 배경(0.5)과 같은 밝기가 된다
    sgDefault(q); q.base = sgp1(1); q.rough = sgp1(1); q.spec = sgp1(0); if (k == "furnace_metal") { q.metal = sgp1(1); q.rough = sgp1(.5f); } if (k == "furnace_glass") { q.trans = sgp1(1); q.spec = sgp1(1); q.rough = sgp1(0); } if (k.rfind("furnace_frost", 0) == 0) { q.trans = sgp1(1); q.spec = sgp1(1); q.rough = sgp1(k.size() > 14 ? atoi(k.c_str() + 14) * .01f : .4f); if (k.size() > 13 && k[13] == 'c') { q.flags |= SGMF_CAUSTICS; s.caustics = 1; } }   /* furnace_frostc: 화선으로 정확히 계산, 뒤의 숫자는 거칠기(%) */ if (k == "furnace_sss") { q.base = sgp1(.8f); q.sss = sgp1(1); q.sssRadius = 5; q.sssColor[1] = q.sssColor[2] = 1; } if (k == "furnace_d8") q.base = sgp1(.8f); if (k == "furnace_gloss") { q.spec = sgp1(1); q.rough = sgp1(.4f); }
    if (k == "furnace_sssb") { q.base = sgp1(.8f); q.sss = sgp1(1); q.sssRadius = 50; }
    B.inst(B.sphere(V(0), 50), B.mat(q, "test"), "ball"); e.color[0] = e.color[1] = e.color[2] = .5f; lookAt(c, V(0, -200, 0), V(0), 40); p.toneMap = 0; s.maxDepth = 64; return B.done(s, c, e, p);
  }
  if (k.rfind("hide", 0) == 0) { // 조명 숨기기 시험: hideN의 N = 카메라 1 + 반사 2 + 굴절 4를 숨긴다. 왼쪽부터 거울, 광택, 유리, 흰 공
    int h = atoi(k.c_str() + 4); B.inst(B.quad(V(-300, -300, 0), V(300, -300, 0), V(300, 300, 0), V(-300, 300, 0)), white, "floor"); e.color[0] = e.color[1] = e.color[2] = .05f;
    for (int i = 0; i < 4; i++) { sgDefault(q); q.base = sgp1(i == 2 ? 1.f : .6f); q.rough = sgp1(i == 1 ? .25f : 0); if (i < 2) q.metal = sgp1(1); if (i == 2) { q.trans = sgp1(1); q.ior = 1.5f; } if (i == 3) { q.rough = sgp1(1); q.spec = sgp1(0); } B.inst(B.sphere(V(-105.f + 70 * i, 0, 30), 30), B.mat(q, "ball"), "ball"); }
    B.rect(V(0, 60, 150), V(60, 0, 0), V(0, -30, 0), V(8, 8, 8), 0); auto& l = B.li.back(); if (h & 1) l.flags &= ~SGLF_CAMERA; l.flags |= (h & 2 ? SGLF_NOREFL : 0) | (h & 4 ? SGLF_NOREFR : 0); auto& I = B.in.back(); I.vis = SGV_GI | (h & 1 ? 0 : SGV_CAMERA) | (h & 2 ? 0 : SGV_REFLECT) | ((h & 2) / 2 != (h & 4) / 4 ? SGV_REFRDIFF : 0);
    lookAt(c, V(0, -420, 110), V(0, 0, 65), 40); return B.done(s, c, e, p);
  }
  if (k == "mask") { // 마스크 시험: 빨간 상자(대상), 비치는 바닥, 거울 공, 앞에 선 유리판, 거친 벽
    B.inst(B.quad(V(-300, -300, 0), V(300, -300, 0), V(300, 250, 0), V(-300, 250, 0)), [&] { sgDefault(q); q.base = sgp1(.5f); q.rough = sgp1(.08f); return B.mat(q, "gloss"); }(), "floor"); B.inst(B.quad(V(-300, 250, 0), V(300, 250, 0), V(300, 250, 300), V(-300, 250, 300)), white, "wall");
    B.inst(B.box(V(-20, 20, 40), V(25, 25, 40), .4f), col(.7f, .08f, .05f, "red"), "target"); B.inst(B.sphere(V(90, 40, 45), 45), [&] { sgDefault(q); q.metal = sgp1(1); q.base = sgp1(.9f); q.rough = sgp1(0); return B.mat(q, "chrome"); }(), "chrome");
    B.inst(B.sphere(V(-120, 30, 35), 35), white, "white"); B.inst(B.box(V(-45, -80, 35), V(28, 2, 35), 0), [&] { sgDefault(q); q.trans = sgp1(1); q.rough = sgp1(0); q.ior = 1.5f; return B.mat(q, "glass"); }(), "pane");
    e.color[0] = e.color[1] = e.color[2] = .25f; B.rect(V(-120, -120, 260), V(0, 25, 0), V(22, 0, -14), V(60, 56, 50), 0); lookAt(c, V(20, -420, 130), V(0, 0, 60), 42); return B.done(s, c, e, p); }
  if (k.rfind("disp", 0) == 0) { // 변위 시험: 바닥(끔), 상자, 공. disp0은 변위 없음
    int im = B.image(); auto M = [&](float u, float a, const char* n) { int t = B.tex(SGT_IMAGE, [&](SgTexNode& x) { x.image = im; x.m[0] = x.m[4] = u; }); SgMaterial z = white >= 0 ? B.mt[white] : m; z.dispTex = t; z.dispAmt = k == "disp0" ? 0 : a; return B.mat(z, n); };
    B.inst(B.quad(V(-300, -200, 0), V(300, -200, 0), V(300, 200, 0), V(-300, 200, 0)), M(2, -60, "floor"), "floor"); B.inst(B.box(V(-80, 30, 60), V(45, 45, 45), .4f), M(2, -80, "box"), "box"); B.inst(B.sphere(V(80, 30, 65), 50, 24), M(3, -80, "ball"), "ball");
    e.color[0] = e.color[1] = e.color[2] = .3f; B.rect(V(-160, -120, 260), V(0, 25, 0), V(22, 0, -14), V(60, 56, 50), 0); lookAt(c, V(20, -420, 200), V(0, 0, 40), 42); return B.done(s, c, e, p); }
  if (k.rfind("clip", 0) == 0 || k == "scut") { // 자르기 시험: clip0 없음, clip1 상자, clip2 바깥 자르기, clip3 물체 모양 + 단면 재질, scut 위에서 본 경계
    int red = col(.7f, .1f, .06f, "red"), blue = col(.08f, .2f, .6f, "blue"), sec = col(.75f, .5f, .05f, "section"); B.inst(B.quad(V(-300, -200, 0), V(300, -200, 0), V(300, 200, 0), V(-300, 200, 0)), white, "floor"); B.inst(B.box(V(-80, 0, 45), V(45, 45, 45), .4f), red, "box"); B.inst(B.sphere(V(60, 0, 50), 50), blue, "ball");
    B.inst(B.sphere(V(60, 0, 50), 30), white, "core"); for (int i = 0; i < 12; i++) { B.in[1].xform[i] *= 1; } auto bx = [&](v3 c0, v3 h) { SgClip q{}; q.inst = q.mat = -1; q.mapSize = 100; q.inv[0] = 1 / h.x; q.inv[5] = 1 / h.y; q.inv[10] = 1 / h.z; q.inv[3] = -c0.x / h.x; q.inv[7] = -c0.y / h.y; q.inv[11] = -c0.z / h.z; return q; };
    if (k == "clip1") B.cl.push_back(bx(V(0, -60, 60), V(250, 60, 60))); if (k == "clip2") { auto q = bx(V(0, 60, 50), V(250, 60, 60)); q.invert = 1; B.cl.push_back(q); } if (k == "clip3") { auto q = bx(V(0), V(1, 1, 1)); q.mat = sec; q.inst = (int)B.in.size(); B.inst(B.sphere(V(-10, -50, 80), 65, 48), white, "shape"); B.cl.push_back(q); }
    if (k == "scut") { for (int i = 1; i < 4; i++) B.in[i]._pad2[1] = 1; const int n = 40; for (int i = 0; i < n; i++) { float a = i * 2 * SG_PI / n, b = (i + 1) * 2 * SG_PI / n; B.cs.push_back({{-10 + 85 * cosf(a), 60 * sinf(a)}, {-10 + 85 * cosf(b), 60 * sinf(b)}, 0, 1, 0}); B.cs.push_back({{60 + 15 * cosf(a), -20 + 15 * sinf(a)}, {60 + 15 * cosf(b), -20 + 15 * sinf(b)}, 2, 1, 0}); } }
    e.color[0] = e.color[1] = e.color[2] = .5f; B.rect(V(-160, -220, 260), V(0, 25, 0), V(22, 0, -14), V(60, 56, 50), 0); lookAt(c, V(40, -420, 260), V(-5, 0, 40), 36); return B.done(s, c, e, p); }
  if (k.rfind("decal", 0) == 0) { // 데칼 시험: 바닥(그림), 공(구부림), 상자 모서리(색 + 마스크), 겹친 둘. decal1은 변위까지
    int im = B.image(); int red = col(.7f, .1f, .06f, "red"), blue = col(.08f, .2f, .6f, "blue"); B.inst(B.quad(V(-300, -200, 0), V(300, -200, 0), V(300, 200, 0), V(-300, 200, 0)), white, "floor"); B.inst(B.box(V(-90, 20, 45), V(45, 45, 45), .4f), white, "box"); B.inst(B.sphere(V(90, 20, 55), 55), white, "ball");
    int t = B.tex(SGT_IMAGE, [&](SgTexNode& x) { x.image = im; }), tm = B.tex(SGT_IMAGE, [&](SgTexNode& x) { x.image = im; x.mul[0] = x.mul[1] = x.mul[2] = -1.6f; x.add[0] = x.add[1] = x.add[2] = 1; }); SgMaterial z = m; z.base = sgp1(.5f, t); bool dp = k == "decal1"; if (dp) { z.dispTex = t; z.dispAmt = 60; } int pic = B.mat(z, "pic"); z = m; z.base = sgp(.7f, .1f, .05f); z.opacity = sgp1(1, tm); if (dp) { z.dispTex = tm; z.dispAmt = 60; } int msk = B.mat(z, "mask");
    auto add = [&](v3 c0, v3 X, v3 Z, float w, float h, float d, float bend, int mt, int order) { X = norm(X); Z = norm(Z); v3 Y = cross(Z, X); SgDecal q{}; v3 a[3] = {X, Y, Z}; for (int r = 0; r < 3; r++) { q.inv[r * 4] = a[r].x; q.inv[r * 4 + 1] = a[r].y; q.inv[r * 4 + 2] = a[r].z; q.inv[r * 4 + 3] = -dot(a[r], c0); } q.w = w; q.h = h; q.depth = d; q.bend = bend * SG_PI / 180; q.mat = mt; q.order = order; q.cosMax = .17f; B.dc.push_back(q); };
    add(V(0, -90, 0), V(1, .3f, 0), V(0, 0, 1), 90, 90, 20, 0, pic, 1); add(V(45, -75, 0), V(1, -.2f, 0), V(0, 0, 1), 70, 70, 20, 0, msk, 2); add(V(-30, -60, 0), V(1, 0, 0), V(0, 0, 1), 40, 40, 20, 0, blue, 1);
    add(V(90, -35, 55), V(1, 0, 0), V(0, -1, 0), 120, 60, 40, 125, pic, 1); add(V(-90, -40, 50), V(1, 0, 0), V(0, -1, .0f), 60, 60, 120, 0, msk, 1); add(V(-90, 20, 90), V(1, 0, 0), V(0, 0, 1), 60, 60, 20, 0, red, 1);
    e.color[0] = e.color[1] = e.color[2] = .3f; B.rect(V(-160, -220, 260), V(0, 25, 0), V(22, 0, -14), V(60, 56, 50), 0); lookAt(c, V(20, -420, 220), V(0, -15, 35), 36); return B.done(s, c, e, p); }
  if (k == "smart") { // 스마트 맵 시험: 앞줄 = 무작위 이동(칸), 여러 색(덩어리), 구석 때, 닳은 모서리, SSS
    e.color[0] = e.color[1] = e.color[2] = .8f; int im = B.image(); auto set3 = [](float* d, float a, float b, float c) { d[0] = a; d[1] = b; d[2] = c; };
    int uv = B.tex(SGT_UVRAND, [&](SgTexNode& t) { t.mode = SGR_TILE; set3(t.colA, 1, 1, 1); set3(t.colB, .8f, 1.2f, .1f); t.m[0] = t.m[1] = 0; }); int img = B.tex(SGT_IMAGE, [&](SgTexNode& t) { t.image = im; t.texM = uv; t.m[0] = t.m[4] = 2; }); int img0 = B.tex(SGT_IMAGE, [&](SgTexNode& t) { t.image = im; t.m[0] = t.m[4] = 2; });
    int it = (int)B.tx.size(); float cs[4][3] = {{.5f, .1f, .08f}, {.1f, .35f, .5f}, {.6f, .5f, .2f}, {.15f, .4f, .15f}}; for (auto& q2 : cs) B.tex(SGT_CONST, [&](SgTexNode& t) { set3(t.colA, q2[0], q2[1], q2[2]); });
    int mu = B.tex(SGT_MULTI, [&](SgTexNode& t) { t.texA = it; t.image = 4; t.mode = SGR_ELEMENT; set3(t.colB, .03f, .2f, .25f); }); int mt = B.tex(SGT_MULTI, [&](SgTexNode& t) { t.texA = it; t.image = 4; t.mode = SGR_TILE; t.m[0] = 1; t.m[4] = 4; t.ior = .5f; set3(t.colB, .03f, .2f, .25f); });
    int ao = B.tex(SGT_AO, [&](SgTexNode& t) { set3(t.colA, .08f, .05f, .03f); set3(t.colB, .7f, .68f, .62f); t.scale = 25; t.m[0] = t.m[4] = 0; t.m[3] = .8f; t.m[4] = 6; t.image = 4; }); int ed = B.tex(SGT_AO, [&](SgTexNode& t) { t.mode = 1; set3(t.colA, .8f, .78f, .7f); set3(t.colB, .1f, .2f, .35f); t.scale = 4; t.m[0] = t.m[4] = 0; t.amount = 2; t.image = 4; });
    int cc = B.tex(SGT_CC, [&](SgTexNode& t) { t.texA = img; set3(t.colB, .3f, 1.5f, 1.2f); });
    auto M = [&](int t, const char* n) { SgMaterial z = m; z.base = sgp1(.5f, t); return B.mat(z, n); };
    B.inst(B.quad(V(-300, -120, 0), V(300, -120, 0), V(300, 200, 0), V(-300, 200, 0)), M(mt, "floor"), "floor");
    auto wall = [&](float x, int mm, const char* n) { B.inst(B.quad(V(x - 45, 60, 0), V(x + 45, 60, 0), V(x + 45, 60, 90), V(x - 45, 60, 90)), mm, n); }; wall(-150, M(img0, "img"), "w0"); wall(-50, M(img, "img_rand"), "w1"); wall(50, M(cc, "cc"), "w2");
    { std::vector<v3> P; std::vector<uint32_t> I; for (int i = 0; i < 16; i++) { float x = 105 + (i % 4) * 23.f, z = (i / 4) * 23.f; uint32_t o = (uint32_t)P.size(); for (v3 q3 : {V(x, 60, z), V(x + 21, 60, z), V(x + 21, 60, z + 21), V(x, 60, z + 21)}) P.push_back(q3); I.insert(I.end(), {o, o + 1, o + 2, o, o + 2, o + 3}); } B.inst(B.mesh(P, I), M(mu, "elements"), "elems"); }
    B.inst(B.box(V(-130, -30, 25), V(25, 25, 25), .4f), M(ao, "dirt"), "dirt"); B.inst(B.box(V(-50, -30, 25), V(25, 25, 25), .4f), M(ed, "edges"), "edges");
    for (int i = 0; i < 2; i++) { SgMaterial z = m; z.base = sgp(.85f, .55f, .42f); z.spec = sgp1(1); z.rough = sgp1(.35f); if (i) { z.sss = sgp1(1); z.sssRadius = 10; } B.inst(B.sphere(V(40 + i * 80.f, -30, 28), 28), B.mat(z, i ? "sss" : "nosss"), i ? "sss" : "nosss"); }
    B.rect(V(150, -100, 200), V(20, 0, 10), V(0, 20, 0), V(40, 38, 34), 0); lookAt(c, V(0, -380, 110), V(0, 0, 40), 48); return B.done(s, c, e, p);
  }
  if (k == "sky") {
    e.mode = 2; e.sunOn = 1; v3 d = norm(V(-.5f, -.6f, .55f)); memcpy(e.sunDir, &d, 12); B.inst(B.quad(V(-5000, -5000, 0), V(5000, -5000, 0), V(5000, 5000, 0), V(-5000, 5000, 0)), col(.45f, .42f, .38f, "ground"), "ground");
    sgDefault(q); q.base = sgp(.8f, .1f, .05f); q.rough = sgp1(.3f); q.coat = sgp1(1); B.inst(B.sphere(V(-120, 0, 50), 50), B.mat(q, "red_coat"), "red"); sgDefault(q); q.trans = sgp1(1); q.rough = sgp1(0); q.ior = 1.52f; B.inst(B.sphere(V(0, 0, 50), 50), B.mat(q, "glass"), "glass"); sgDefault(q); q.metal = sgp1(1); q.base = sgp(1, .78f, .34f); q.rough = sgp1(.2f); B.inst(B.sphere(V(120, 0, 50), 50), B.mat(q, "gold"), "gold");
    lookAt(c, V(0, -420, 130), V(0, 0, 45), 50); s.numGroups = 2; e.sunGroup = 1; return B.done(s, c, e, p);
  }
  if (k.rfind("lamps", 0) == 0 || k.rfind("spots", 0) == 0) { // 조명이 많은 넓은 공간: 낮게 달린 조명 n x n개가 저마다 제 아래만 비춘다. 조명 선택이 서투르면 노이즈가 심하다. spotsN은 좁은 스폿
    int n = std::max(2, atoi(k.c_str() + 5)); float H = n * 100.f; e.color[0] = e.color[1] = e.color[2] = 0; e.sunOn = 0; B.inst(B.quad(V(-H, -H, 0), V(H, -H, 0), V(H, H, 0), V(-H, H, 0)), white, "floor");
    for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) { v3 p = V(-H + 100 + 200 * i, -H + 100 + 200 * j, 150); B.rect(p, V(0, 10, 0), V(10, 0, 0), V(40 + 80 * ((i + j) % 3 == 0), 40 + 80 * ((i + j) % 3 == 1), 40 + 80 * ((i + j) % 3 == 2)), 0); if (k[0] == 's') { B.li.back().spotCos0 = .906f; B.li.back().spotCos1 = .766f; } if ((i * 7 + j * 3) % 5 == 0) B.inst(B.box(V(p.x + 60, p.y + 40, 40), V(25, 25, 40), .4f), white, "box"); }
    lookAt(c, V(0, -H * 1.05f, 420), V(0, -H * .2f, 0), 50); return B.done(s, c, e, p); }
  if (k.rfind("gg", 0) == 0) { // 유리 너머의 조명이 광택 바닥에 비친다. gg0 유리 없음, gg1 얇은 유리, gg2 두꺼운 유리, gg3 두꺼운 유리를 화선(caustics)으로 정확히 계산(gg2의 정답), gg4·gg5 간유리와 그 정답. 10을 더하면 카메라가 유리 위에서 내려다보고, 20을 더하면 유리가 조명만 가리는 작은 판이다. 30대는 10대와 같되 바닥이 검고, 40대는 바닥이 무광이고, 50대는 조명이 유리 아래에서 위를 비춘다(역광)
    int q1 = atoi(k.c_str() + 2), q0 = q1 % 10, fl = q1 >= 30 ? q1 / 10 - 2 : 0; if (fl) q1 = 10 + q0; e.color[0] = e.color[1] = e.color[2] = 0; e.sunOn = 0; sgDefault(q); q.base = sgp1(.5f); q.rough = sgp1(.2f); if (fl == 1) { q.base = sgp1(0); q.spec = sgp1(0); } if (fl == 2) q.rough = sgp1(1); B.inst(B.quad(V(-400, -400, 0), V(400, -400, 0), V(400, 400, 0), V(-400, 400, 0)), B.mat(q, "gloss"), "floor");
    if (fl == 3) B.rect(V(0, 0, 40), V(15, 0, 0), V(0, 15, 0), V(300, 300, 300), 0); else B.rect(V(0, 0, 150), V(0, 15, 0), V(15, 0, 0), V(300, 300, 300), 0); if (q0 == 6) { B.li.back().flags &= ~SGLF_REFLECT; B.in.back().vis &= ~SGV_REFLECT; } /* gg6: 유리 없이, 조명이 반사에 보이지 않는다. 하이라이트는 gg0과 같아야 한다 */ sgDefault(q); q.trans = sgp1(1); q.rough = sgp1(0); q.ior = 1.5f; if (q0 == 1 || q0 >= 7) q.flags |= SGMF_THIN; if (q0 == 4 || q0 == 5) q.rough = sgp1(.3f); if (q0 >= 7) { q.trans = sgp1(.5f); q.base = sgp1(.8f); } /* gg7: 절반만 비치는 얇은 판, gg8: 그 정답 */ if (q0 == 3 || q0 == 5 || q0 == 8) { q.flags |= SGMF_CAUSTICS; s.caustics = 1; }
    if (q0 == 1 || q0 >= 7) B.inst(B.quad(V(-400, -400, 100), V(400, -400, 100), V(400, 400, 100), V(-400, 400, 100)), B.mat(q, "glass"), "pane"); if (q0 >= 2 && q0 <= 5) B.inst(q1 >= 20 ? B.box(V(0, 0, 140), V(45, 45, 2), 0) : B.box(V(0, 0, 100), V(400, 400, 2), 0), B.mat(q, "glass"), "pane");
    if (q1 >= 10 && q1 < 20) lookAt(c, V(120, -330, 260), V(0, -20, 60), 50); else lookAt(c, V(0, -260, 70), V(0, -40, 0), 50); return B.done(s, c, e, p); }
  if (k.rfind("leak", 0) == 0) { // 빛샘 시험: 밖은 아주 밝고 방은 닫혀 있다. 방 안이 0이 아니면 새는 것이다
    int q0 = atoi(k.c_str() + 4); e.color[0] = e.color[1] = e.color[2] = 1000; e.sunOn = 1; v3 sd = norm(V(-.5f, -.6f, .55f)); memcpy(e.sunDir, &sd, 12); e.sunMul = 10; s.clampIndirect = 0; s.denoise = 0;
    float ang = q0 == 1 ? 0.f : .4712389f, cr = cosf(ang), sr = sinf(ang); v3 off = q0 == 5 ? V(123456.7f, -98765.4f, 321.3f) : V(13.37f, -7.13f, 3.3f); float ov = q0 == 2 ? 3.f : 0.f; bool smooth = q0 == 4;
    auto put = [&](int mesh, v3 c, int mt2, const char* n) { B.inst(mesh, mt2, n); float m[12] = {cr, -sr, 0, off.x + c.x * cr - c.y * sr, sr, cr, 0, off.y + c.x * sr + c.y * cr, 0, 0, 1, off.z + c.z}; memcpy(B.in.back().xform, m, 48); };
    auto slab = [&](v3 c, v3 h, const char* n) { int me; if (q0 == 3 || q0 >= 6) { std::vector<v3> P; std::vector<uint32_t> I{0, 1, 2, 0, 2, 3}; v3 a = h.x < 6 ? V(0, h.y, 0) : V(h.x, 0, 0), b = h.z < 6 ? V(0, h.y, 0) : V(0, 0, h.z); v3 in = h.x < 6 ? V(c.x > 0 ? -5.f : 5.f, 0, 0) : h.y < 6 ? V(0, c.y > 0 ? -5.f : 5.f, 0) : V(0, 0, c.z > 100 ? -5.f : 5.f); P = {in - a - b, in + a - b, in + a + b, in - a + b}; me = B.mesh(P, I); }
      else if (smooth) { std::vector<v3> P, N; for (int i = 0; i < 8; i++) { v3 z = V(i & 1 ? h.x : -h.x, i & 2 ? h.y : -h.y, i & 4 ? h.z : -h.z); P.push_back(z); N.push_back(norm(V(i & 1 ? 1.f : -1.f, i & 2 ? 1.f : -1.f, i & 4 ? 1.f : -1.f))); } me = B.mesh(P, {0, 2, 3, 0, 3, 1, 4, 5, 7, 4, 7, 6, 0, 1, 5, 0, 5, 4, 2, 6, 7, 2, 7, 3, 0, 4, 6, 0, 6, 2, 1, 3, 7, 1, 7, 5}, &N); }
      else me = B.box(V(0), h, 0); put(me, c, white, n); };
    slab(V(0, 0, -5), V(200 + ov, 250 + ov, 5), "floor"); slab(V(0, 0, 285), V(200 + ov, 250 + ov, 5), "ceiling"); slab(V(-205, 0, 140), V(5, 250 + ov, 140 + ov), "left"); slab(V(205, 0, 140), V(5, 250 + ov, 140 + ov), "right"); slab(V(0, 255, 140), V(200 + ov, 5, 140 + ov), "back"); slab(V(0, -255, 140), V(200 + ov, 5, 140 + ov), "front");
    put(B.sphere(V(0), 40, 12), V(60, 80, 40), white, "ball");
    if (q0 == 6) { sgDefault(q); q.trans = sgp1(1); q.rough = sgp1(0); q.flags |= SGMF_THIN; int gl = B.mat(q, "glass"); put(B.quad(V(0, -150, -100), V(0, -150, 100), V(0, 150, 100), V(0, 150, -100)), V(200, 0, 140), gl, "glass"); put(B.quad(V(-150, 0, -100), V(150, 0, -100), V(150, 0, 100), V(-150, 0, 100)), V(0, 250, 140), gl, "glass2");
      ang = .4712389f; v3 u = V(cr, sr, 0) * 150.f, v = V(-sr, cr, 0) * 200.f; B.rect(off + V(0, 0, 280), v, u, V(1e-6f), 0); B.li.back().flags |= SGLF_TWOSIDED; }
    if (q0 >= 7) { e.color[0] = e.color[1] = e.color[2] = 0; e.sunOn = 0; ang = .4712389f; v3 u = V(cr, sr, 0) * 50.f, v = V(-sr, cr, 0) * 70.f; B.rect(off + V(0, 0, q0 == 7 ? 280.f : q0 == 8 ? 279.5f : q0 == 9 ? 279.9f : 279.99f), v, u, V(10), 0); }   // 천장에 딱 붙은 조명(7)과 5 mm 띄운 조명(8)은 밝기가 같아야 한다
    auto W2 = [&](v3 c2) { return V(off.x + c2.x * cr - c2.y * sr, off.y + c2.x * sr + c2.y * cr, off.z + c2.z); }; lookAt(c, W2(V(-150, -220, 150)), W2(V(60, 100, 110)), 75); p.toneMap = 0; return B.done(s, c, e, p);
  }
  if (k.rfind("room", 0) == 0) { // 어두운 실내 시험: 창 하나로만 빛이 드는 깊이 10 m 방. room0 해+하늘, 창에서 안쪽을 본다. room1 가운데 칸막이의 문 너머 안쪽 방(빛이 두 번 넘게 튀어야 닿는다). room2 유리창에 하늘빛만. room3 room1에 가구와 광택 바닥. room5 칸막이 둘을 지나는 셋째 방(문이 엇갈려 빛이 세 번 넘게 튀어야 닿는다). room6 room3에 작고 밝은 천장 조명 셋(광택 바닥에 비쳐 튀는 점이 잘 생긴다)
    int q0 = atoi(k.c_str() + 4); bool part = q0 == 1 || q0 == 3 || q0 == 6, gloss = q0 == 3 || q0 == 6; e.mode = 2; e.sunOn = q0 != 2; v3 sd = norm(V(.25f, -.8f, .55f)); memcpy(e.sunDir, &sd, 12); c.exposureMul = -1;
    sgDefault(q); q.base = sgp(.45f, .3f, .2f); q.rough = sgp1(gloss ? .25f : .6f); q.spec = sgp1(1); int fl = B.mat(q, "floor"), wall = col(.75f, .74f, .72f, "wall"), red = col(.6f, .12f, .08f, "red"), blue = col(.1f, .25f, .55f, "blue");
    auto bx = [&](v3 lo, v3 hi, int mt2, const char* n) { B.inst(B.box((lo + hi) * .5f, (hi - lo) * .5f, 0), mt2, n); };
    B.inst(B.quad(V(-6000, -6000, -1), V(6000, -6000, -1), V(6000, 6000, -1), V(-6000, 6000, -1)), col(.3f, .3f, .28f, "ground"), "ground");
    bx(V(-220, -20, -20), V(220, 1020, 0), fl, "floor"); bx(V(-220, -20, 280), V(220, 1020, 300), wall, "ceiling"); bx(V(-220, -20, 0), V(-200, 1020, 280), wall, "left"); bx(V(200, -20, 0), V(220, 1020, 280), wall, "right"); bx(V(-200, 1000, 0), V(200, 1020, 280), wall, "back");
    bx(V(-200, -20, 0), V(200, 0, 90), wall, "sill"); bx(V(-200, -20, 230), V(200, 0, 280), wall, "head"); bx(V(-200, -20, 90), V(-80, 0, 230), wall, "jambL"); bx(V(80, -20, 90), V(200, 0, 230), wall, "jambR");   // 창: 폭 1.6 m, 높이 1.4 m
    if (q0 == 2) { sgDefault(q); q.trans = sgp1(1); q.rough = sgp1(0); q.ior = 1.52f; q.flags |= SGMF_THIN; B.inst(B.quad(V(-80, -10, 90), V(80, -10, 90), V(80, -10, 230), V(-80, -10, 230)), B.mat(q, "glass"), "pane"); }
    if (part) { bx(V(-200, 500, 0), V(80, 510, 280), wall, "partL"); bx(V(180, 500, 0), V(200, 510, 280), wall, "partR"); bx(V(80, 500, 210), V(180, 510, 280), wall, "partTop"); }   // 문: 폭 1 m, 높이 2.1 m
    B.inst(B.box(V(-110, 330, 40), V(45, 45, 40), .3f), red, "box"); B.inst(B.sphere(V(90, 300, 35), 35), wall, "ball"); B.inst(B.box(V(-120, 800, 45), V(60, 40, 45), 0), blue, "cabinet"); B.inst(B.sphere(V(60, 820, 30), 30), red, "ball2");
    if (q0 == 5) { bx(V(-200, 340, 0), V(80, 350, 280), wall, "partA"); bx(V(180, 340, 0), V(200, 350, 280), wall, "partA2"); bx(V(80, 340, 210), V(180, 350, 280), wall, "partA3"); bx(V(-100, 670, 0), V(200, 680, 280), wall, "partB"); bx(V(-200, 670, 210), V(-100, 680, 280), wall, "partB2"); }
    if (q0 == 6) for (int i = 0; i < 3; i++) B.rect(V(-120 + 120.f * i, 760, 279), V(0, 2, 0), V(2, 0, 0), V(30, 27, 22), 0);
    if (gloss) { sgDefault(q); q.metal = sgp1(1); q.base = sgp1(.9f); q.rough = sgp1(.15f); B.inst(B.sphere(V(110, 700, 40), 40), B.mat(q, "chrome"), "chrome"); for (int i = 0; i < 6; i++) B.inst(B.box(V(-180 + i * 12.f, 990, 150), V(3, 8, 100), 0), wall, "slat"); }
    if (part) lookAt(c, V(-150, 985, 150), V(60, 520, 110), 75); else if (q0 == 5) lookAt(c, V(150, 985, 150), V(-100, 690, 100), 75); else lookAt(c, V(-150, 60, 150), V(40, 900, 110), 75); return B.done(s, c, e, p);
  }
  // 코넬 상자(cm)
  B.inst(B.quad(V(-100, -100, 0), V(100, -100, 0), V(100, 100, 0), V(-100, 100, 0)), white, "floor"); B.inst(B.quad(V(-100, 100, 200), V(100, 100, 200), V(100, -100, 200), V(-100, -100, 200)), white, "ceiling"); B.inst(B.quad(V(-100, 100, 0), V(100, 100, 0), V(100, 100, 200), V(-100, 100, 200)), white, "back");
  B.inst(B.quad(V(-100, -100, 0), V(-100, 100, 0), V(-100, 100, 200), V(-100, -100, 200)), col(.63f, .065f, .05f, "red"), "left_red"); B.inst(B.quad(V(100, 100, 0), V(100, -100, 0), V(100, -100, 200), V(100, 100, 200)), col(.14f, .45f, .091f, "green"), "right_green");
  if (k == "cornell") { B.inst(B.box(V(-35, 35, 60), V(30, 30, 60), .3f), white, "tall"); B.inst(B.box(V(35, -25, 30), V(30, 30, 30), -.3f), white, "short"); }
  else { sgDefault(q); q.trans = sgp1(1); q.rough = sgp1(0); B.inst(B.sphere(V(40, -30, 32), 32), B.mat(q, "glass"), "glass"); sgDefault(q); q.metal = sgp1(1); q.base = sgp1(.95f); q.rough = sgp1(.1f); B.inst(B.sphere(V(-40, 20, 40), 40), B.mat(q, "chrome"), "chrome"); }
  B.rect(V(0, 0, 199), V(0, 35, 0), V(35, 0, 0), V(12, 11, 9), 0); if (k.rfind("many", 0) == 0) { int n = atoi(k.c_str() + 4); for (int i = 0; i < n; i++) { float a = i * 6.2831853f / n; B.rect(V(80 * cosf(a), 80 * sinf(a), 198), V(0, 2, 0), V(2, 0, 0), V(30 + 60 * (i % 3 == 0), 30 + 60 * (i % 3 == 1), 30 + 60 * (i % 3 == 2)), i + 1); } s.numGroups = n + 1; } if (k == "mix") { B.rect(V(-95, 0, 100), V(0, 20, 0), V(0, 0, 20), V(2, 4, 12), 1); s.numGroups = 2; }
  lookAt(c, V(0, -380, 100), V(0, 0, 100), 42); return B.done(s, c, e, p);
}
int wmain(int ac, wchar_t** av) {
  SetConsoleOutputCP(CP_UTF8); SgSettings s; sgDefault(s); s.width = 800; s.height = 800; std::string scene, wr, out = "out"; std::string lutf; std::string mixs; int refl = -1, stopAt = 0, liveAt = 0; /* 시험용: 이 표본 수에서 렌더를 멈춘다(--stopat 최종 렌더, --live 실시간 렌더). 멈춘 뒤에도 디노이즈한 최종 그림이 나와야 한다 */ std::vector<std::string> mkv; bool mix0 = false, llog = false, save = true, raw = false, exr = false, b16 = false, objm = false, autom = true; std::vector<std::function<void(SgSettings&)>> ov;
  for (int i = 1; i < ac; i++) {
    std::string a = w2u(av[i]); auto nx = [&] { return i + 1 < ac ? w2u(av[++i]) : std::string(); }; auto I = [&](auto f) { float v = (float)atof(nx().c_str()); ov.push_back([v, f](SgSettings& q) { f(q, v); }); }; auto F = [&](auto f) { ov.push_back(f); };
    if (a == "--mask") mkv.push_back(nx()); else if (a == "--stopat") stopAt = atoi(nx().c_str()); else if (a == "--live") liveAt = atoi(nx().c_str()); else if (a == "-o") out = nx(); else if (a == "-w") I([](SgSettings& q, float v) { q.width = (int)v; }); else if (a == "-h") I([](SgSettings& q, float v) { q.height = (int)v; });
    else if (a == "--spp") I([](SgSettings& q, float v) { q.maxSpp = (int)v; q.noiseLimit = 0; }); else if (a == "--noise") I([](SgSettings& q, float v) { q.noiseLimit = v; }); else if (a == "--max") I([](SgSettings& q, float v) { q.maxSpp = (int)v; }); else if (a == "--ss") I([](SgSettings& q, float v) { q.superSample = (int)v; });
    else if (a == "--depth") I([](SgSettings& q, float v) { q.maxDepth = (int)v; }); else if (a == "--clamp") I([](SgSettings& q, float v) { q.clampIndirect = v; }); else if (a == "--gisat") I([](SgSettings& q, float v) { q.giSat = v; }); else if (a == "--seed") I([](SgSettings& q, float v) { q.seed = (int)v; });
    else if (a == "--cpu") F([](SgSettings& q) { q.device = 2; }); else if (a == "--gpu") F([](SgSettings& q) { q.device = 1; }); else if (a == "--feat") sgForceFeat = atoi(nx().c_str()); else if (a == "--dn") I([](SgSettings& q, float v) { q.denoise = (int)v; }); else if (a == "--refilter") refl = atoi(nx().c_str()); else if (a == "--lut") lutf = nx(); else if (a == "--lutlog") llog = true; else if (a == "--nodn") F([](SgSettings& q) { q.denoise = 0; }); else if (a == "--noadapt") F([](SgSettings& q) { q.adaptive = 0; }); else if (a == "--el") I([](SgSettings& q, float v) { q.elements = (int)v; }); else if (a == "--fast") F([](SgSettings& q) { q.elements = 0; });
    else if (a == "--raw") raw = true; else if (a == "--mix" || a == "--mix0") { mix0 = a == "--mix0"; mixs = nx(); } else if (a == "--nosave") save = false; else if (a == "--exr") exr = true; else if (a == "--16") b16 = true; else if (a == "--objmask") objm = true; else if (a == "--noauto") autom = false; else if (a == "--write") wr = nx(); else scene = a;
  }
  std::vector<uint8_t> d; HScene hs;
  if (scene.size() > 4 && scene.substr(scene.size() - 4) == ".sgs") { std::ifstream f(u2w(scene).c_str(), std::ios::binary); d.assign((std::istreambuf_iterator<char>(f)), {}); for (size_t o = sizeof(SgFileHeader); o + sizeof(SgChunk) <= d.size();) { auto c = (SgChunk*)&d[o]; o += sizeof *c; if (c->type == SGC_SETTINGS) for (auto& g : ov) g(*(SgSettings*)&d[o]); o += (c->size + 7) & ~7ull; } }
  else { for (auto& f : ov) f(s); d = demo(scene.empty() ? "cornell" : scene, s); }
  if (!wr.empty()) { std::ofstream(u2w(wr).c_str(), std::ios::binary).write((char*)d.data(), d.size()); return 0; }
  if (!hs.load(d.data(), d.size(), nullptr)) { printf("Scene error: %s\n", hs.error.c_str()); return 1; }
  if (getenv("SKYGI_CAUST")) { for (auto& m : hs.mats) m.flags |= SGMF_CAUSTICS; hs.k.caustics = 1; }   /* 시험용: 모든 유리를 화선으로 정확히 계산한다(느리지만 정답). 장면 파일의 결과가 맞는지 견줄 때 쓴다 */
  Engine E; RenderResult r; std::string err; RenderCallbacks cb; std::vector<v3> mg; if (getenv("SKYGI_PV")) { cb.preview = [](int, int, const std::vector<float4>&) {}; cb.previewInterval = .35; }   /* 시험용: 창이 있을 때처럼 미리보기를 만들게 해서 그 시간을 잰다 */ if (!mixs.empty()) { mg.assign(hs.groups.size(), V(1)); const char* q = mixs.c_str(); while (*q) { char* z; int i = strtol(q, &z, 10); if (*z != '=') break; float v = strtof(z + 1, &z); if (i >= 0 && i < (int)mg.size()) mg[i] = V(v); q = *z == ',' ? z + 1 : z; } if (mix0) cb.gains = [&](const std::vector<GroupInfo>&) { return mg; }; } printf("Groups %zu\n", hs.groups.size()); if (getenv("SKYGI_TWICE")) { RenderResult r0; E.render(hs, cb, r0, err); }   /* 시험용: 같은 엔진으로 한 번 더 렌더해 앞 렌더의 값이 남는지 본다 */
  static std::atomic<bool> halt{false}, keep{false}; if (stopAt > 0) { cb.cancel = &halt; cb.status = [&](const RenderStatus& t) { if (t.spp >= stopAt && !halt.exchange(true)) printf("Stop pressed at %d spp\n", t.spp); }; }
  if (liveAt > 0) {   // 실시간 렌더를 돌리다 멈춘다: 창의 "실시간 켜짐" 단추를 누른 것과 같다
    auto sc = std::make_shared<HScene>(); if (!sc->load(d.data(), d.size(), nullptr)) { printf("Scene error: %s\n", sc->error.c_str()); return 1; } bool fed = false, got = false; cb.cancel = &halt; cb.finishNow = &keep; cb.preview = [](int, int, const std::vector<float4>&) {}; cb.previewInterval = .2;
    cb.status = [&](const RenderStatus& t) { if (t.spp >= liveAt && !halt.load()) { printf("Real-time stopped by the user at %d spp\n", t.spp); keep = true; halt = true; } }; cb.liveResult = [&](std::shared_ptr<RenderResult> q) { r = *q; got = true; };
    if (!E.live([&](std::shared_ptr<HScene>& n, SgCamera&) { if (fed) return 0; fed = true; n = sc; return 2; }, cb, [&] { return std::max(sc->set.width, sc->set.height); }, err)) { printf("Render error: %s\n", err.c_str()); return 2; }
    if (!got) { printf("No final image after the real-time render stopped\n"); return 2; } printf("LIVE RESULT %d x %d, %d spp, noise %.1f%%, denoiser %d\n", r.w, r.h, r.spp, r.noise, r.dnMode); }
  else if (!E.render(hs, cb, r, err)) { printf("Render error: %s\n", err.c_str()); return 2; }
  if (stopAt > 0) printf("STOPPED %d (cancelled flag), %d spp, channels %zu, light layers %zu\n", (int)r.cancelled, r.spp, r.elems.size(), r.lights.size());
  hs.post.dnMode = hs.set.denoise; hs.post.dnAmount = hs.set.denoiseAmount; hs.post.dnChannels = hs.set.denoiseChannels; if (refl >= 0) { hs.post.dnMode = refl; if (refl && refl != r.dnMode) r = *refilter(r, refl, true); }
  Lut3 L; if (!lutf.empty()) { printf("LUT %s\n", L.load(lutf) ? "OK" : "failed"); hs.post.lutMode = llog; }
  auto avg = [&](const Image3& i, int x0, int y0, int x1, int y1) { v3 a = V(0); int n = 0; for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) { a += V(&i.d[((size_t)y * i.w + x) * 3]); n++; } return a / (float)std::max(n, 1); };
  auto pr = [](const char* n, v3 a) { printf("%s %.5f %.5f %.5f\n", n, a.x, a.y, a.z); }; if (!mg.empty()) { Image3 o; SgPost q = hs.post; q.dnAmount = 1; relight(r, q, mg, o); pr("MIX", avg(o, 0, 0, r.w, r.h)); if (!mix0) r.beauty = o; } for (size_t i = 0; i < r.lights.size() && i < 12; i++) pr(("LIGHT" + std::to_string(i)).c_str(), avg(r.lights[i], 0, 0, r.w, r.h)); pr("MEAN", avg(r.beauty, 0, 0, r.w, r.h)); pr("RAW", avg(r.noisy, 0, 0, r.w, r.h)); pr("CENTER", avg(r.noisy, r.w * 45 / 100, r.h * 45 / 100, r.w * 55 / 100, r.h * 55 / 100));
  { SgPost q = hs.post; q.dnAmount = 1; Image3 t; t.init(r.w, r.h); std::map<std::string, Image3> M; int n = 0; for (auto& e : r.elems) { Image3 o; elemImage(r, e, q, o); pr(("CH " + e.key).c_str(), avg(o, 0, 0, r.w, r.h)); if (e.kind == EK_LIGHT) { n++; for (size_t i = 0; i < t.d.size(); i++) t.d[i] += o.d[i]; } M[e.key] = std::move(o); }
    if (n == CH_COUNT) { double m = 0; for (size_t i = 0; i < t.d.size(); i++) m = std::max(m, (double)fabsf(t.d[i] - r.beauty.d[i]) / (r.beauty.d[i] + 1e-3)); printf("CHSUM worst difference %.6f\n", m); } }
  for (auto& q : mkv) { size_t z = q.rfind(':'); MaskLayer l; l.name = q; std::string n = q.substr(0, z); l.fx = z == std::string::npos ? 1 : atoi(q.c_str() + z + 1); l.name[z == std::string::npos ? 0 : z] = z == std::string::npos ? q[0] : '_'; if (n.rfind("m=", 0) == 0) { l.kind = 1; l.mtls.push_back(n.substr(2)); } else l.objs.push_back({0, n}); r.masks.push_back(resolveMask(hs, l)); }
  if (!mkv.empty() && !E.masks(hs, r, r.masks, cb, true, err)) printf("Mask error: %s\n", err.c_str());
  if (raw) { FILE* f = _wfopen((u2w(out) + L".raw").c_str(), L"wb"); if (f) { int wh[2] = {r.w, r.h}; fwrite(wh, 4, 2, f); fwrite(r.beauty.d.data(), 4, r.beauty.d.size(), f); fclose(f); } for (int m = 0; m < 2; m++) { auto& v = m ? r.mtl : r.obj; if (v.empty()) continue; if (FILE* g = _wfopen((u2w(out) + (m ? L".mtl.raw" : L".obj.raw")).c_str(), L"wb")) { fwrite(v.data(), sizeof(IdPix), v.size(), g); fclose(g); } } }   /* 시험용: 물체·재질 ID도 그대로 저장 */
  if (save) { SaveOptions so; std::wstring w = u2w(out); size_t p = w.find_last_of(L"\\/"); so.dir = p == std::wstring::npos ? L"." : w.substr(0, p); so.base = p == std::wstring::npos ? w : w.substr(p + 1); so.exr = exr; so.bit16 = b16; so.objMasks = objm; so.mtlMasks = autom; std::vector<std::wstring> fl; bool ok = saveAll(r, hs.post, {}, L.n ? &L : nullptr, so, fl, err); printf("Saved %zu files %s\n", fl.size(), ok ? "OK" : err.c_str()); }
  fflush(stdout); return 0;
}
