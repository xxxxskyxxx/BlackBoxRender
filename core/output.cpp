// PNG(WIC), PSD(층·폴더), EXR(여러 채널) 저장과 마스크 만들기
#include "engine.h"
#include <windows.h>
#include <wincodec.h>
#include <set>
#include <map>
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")
template <class T> struct Com { T* p = nullptr; ~Com() { if (p) p->Release(); } T** operator&() { return &p; } T* operator->() { return p; } };

// 저장하는 값은 화면과 같은 sRGB다. 다른 프로그램도 같은 색으로 열도록 파일에 표시를 남긴다
static const std::vector<uint8_t>& srgbIcc() {
  static const std::vector<uint8_t> d = [] {
    std::vector<uint8_t> b(128, 0); auto u16 = [&](uint32_t v) { b.push_back((uint8_t)(v >> 8)); b.push_back((uint8_t)v); }; auto u32 = [&](uint32_t v) { u16(v >> 16); u16(v & 0xffff); }; auto tg = [&](const char* s) { b.insert(b.end(), s, s + 4); }; auto at = [&](size_t o, uint32_t v) { for (int i = 0; i < 4; i++) b[o + i] = (uint8_t)(v >> (24 - 8 * i)); }; auto st = [&](size_t o, const char* s) { memcpy(&b[o], s, 4); };
    at(8, 0x02100000); st(12, "mntr"); st(16, "RGB "); st(20, "XYZ "); const int dt[6] = {2026, 1, 1, 0, 0, 0}; for (int i = 0; i < 6; i++) { b[24 + i * 2] = (uint8_t)(dt[i] >> 8); b[25 + i * 2] = (uint8_t)dt[i]; } st(36, "acsp"); st(40, "MSFT"); at(68, 0xF6D6); at(72, 0x10000); at(76, 0xD32D);
    const char* nm[9] = {"desc", "cprt", "wtpt", "rXYZ", "gXYZ", "bXYZ", "rTRC", "gTRC", "bTRC"}; u32(9); size_t tab = b.size(); for (auto n : nm) { tg(n); u32(0); u32(0); }
    auto put = [&](int i, size_t o) { at(tab + i * 12 + 4, (uint32_t)o); at(tab + i * 12 + 8, (uint32_t)(b.size() - o)); while (b.size() % 4) b.push_back(0); };
    size_t o = b.size(); const char* ds = "sRGB IEC61966-2.1"; uint32_t n = (uint32_t)strlen(ds) + 1; tg("desc"); u32(0); u32(n); b.insert(b.end(), ds, ds + n); u32(0); u32(0); u16(0); for (int i = 0; i < 68; i++) b.push_back(0); put(0, o);
    o = b.size(); const char* cr = "Public domain"; tg("text"); u32(0); b.insert(b.end(), cr, cr + strlen(cr) + 1); put(1, o);
    const double X[4][3] = {{.9642, 1, .8249}, {.43607, .22249, .01392}, {.38515, .71687, .09708}, {.14307, .06061, .71410}}; for (int i = 0; i < 4; i++) { o = b.size(); tg("XYZ "); u32(0); for (double v : X[i]) u32((uint32_t)(v * 65536 + .5)); put(2 + i, o); }
    o = b.size(); tg("curv"); u32(0); u32(1024); for (int i = 0; i < 1024; i++) { double v = i / 1023.; v = v <= .04045 ? v / 12.92 : pow((v + .055) / 1.055, 2.4); u16((uint32_t)(v * 65535 + .5)); } size_t e = b.size(); for (int i = 6; i < 9; i++) { at(tab + i * 12 + 4, (uint32_t)o); at(tab + i * 12 + 8, (uint32_t)(e - o)); } at(0, (uint32_t)b.size()); return b; }();
  return d; }
static void tagPng(IWICBitmapFrameEncode* fr) { Com<IWICMetadataQueryWriter> q; if (FAILED(fr->GetMetadataQueryWriter(&q))) return; PROPVARIANT v; PropVariantInit(&v); v.vt = VT_UI4; v.ulVal = 45455; q->SetMetadataByName(L"/gAMA/ImageGamma", &v); v.vt = VT_UI1; v.bVal = 0; q->SetMetadataByName(L"/sRGB/RenderingIntent", &v); }

static bool savePng(const std::wstring& f, const Image3& im, const std::vector<float>* al, bool b16) {
  HRESULT hi = CoInitializeEx(nullptr, COINIT_MULTITHREADED); bool ok = false;
  {
    Com<IWICImagingFactory> fac; Com<IWICStream> st; Com<IWICBitmapEncoder> en; Com<IWICBitmapFrameEncode> fr; int ch = al ? 4 : 3, w = im.w, h = im.h;
    if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&fac))) && SUCCEEDED(fac->CreateStream(&st)) && SUCCEEDED(st->InitializeFromFilename(f.c_str(), GENERIC_WRITE)) &&
        SUCCEEDED(fac->CreateEncoder(GUID_ContainerFormatPng, nullptr, &en)) && SUCCEEDED(en->Initialize(st.p, WICBitmapEncoderNoCache)) && SUCCEEDED(en->CreateNewFrame(&fr, nullptr)) && SUCCEEDED(fr->Initialize(nullptr)) && SUCCEEDED(fr->SetSize(w, h))) {
      // PNG 부호기가 받는 형식: 8비트는 BGR(A), 16비트는 RGB(A)
      WICPixelFormatGUID pf = b16 ? (al ? GUID_WICPixelFormat64bppRGBA : GUID_WICPixelFormat48bppRGB) : (al ? GUID_WICPixelFormat32bppBGRA : GUID_WICPixelFormat24bppBGR), want = pf; fr->SetPixelFormat(&pf); tagPng(fr.p);
      size_t stride = (size_t)w * ch * (b16 ? 2 : 1); std::vector<uint8_t> buf(stride * h);
      parallelFor(h, 16, [&](int y) { uint8_t* o = &buf[stride * y]; for (int x = 0; x < w; x++) for (int c = 0; c < ch; c++) { float v = sat(c == 3 ? (*al)[(size_t)y * w + x] : im.d[((size_t)y * w + x) * 3 + (b16 ? c : 2 - c)]); if (b16) ((uint16_t*)o)[x * ch + c] = (uint16_t)(v * 65535 + .5f); else o[x * ch + c] = (uint8_t)(v * 255 + .5f); } });
      ok = IsEqualGUID(pf, want) != 0;
      for (int y = 0; y < h && ok; y += 256) { int n = std::min(256, h - y); ok = SUCCEEDED(fr->WritePixels(n, (UINT)stride, (UINT)(stride * n), &buf[stride * y])); }
      ok = ok && SUCCEEDED(fr->Commit()) && SUCCEEDED(en->Commit());
    }
  }
  if (SUCCEEDED(hi)) CoUninitialize();
  return ok;
}

// ---------------------------------------------------------------- PSD
struct PLayer { std::string name; const Image3* img = nullptr; const std::vector<float>* mask = nullptr; int group = 0; bool visible = true; const std::vector<float>* alpha = nullptr; }; // group: 0 그림, 1 폴더 머리(위), 3 폴더 끝(아래)
struct BW {
  std::vector<uint8_t> b;
  void u8(int v) { b.push_back((uint8_t)v); } void u16(int v) { u8(v >> 8); u8(v); } void u32(uint32_t v) { u16(v >> 16); u16(v & 0xffff); }
  void raw(const void* p, size_t n) { b.insert(b.end(), (const uint8_t*)p, (const uint8_t*)p + n); } void tag(const char* s) { raw(s, 4); }
  void at32(size_t o, uint32_t v) { b[o] = v >> 24; b[o + 1] = v >> 16; b[o + 2] = v >> 8; b[o + 3] = v; }
};
static void packBits(const uint8_t* s, int n, std::vector<uint8_t>& o) {
  int i = 0;
  while (i < n) {
    int r = 1; while (i + r < n && r < 128 && s[i + r] == s[i]) r++;
    if (r >= 3) { o.push_back((uint8_t)(257 - r)); o.push_back(s[i]); i += r; }
    else { int j = i; while (j < n && j - i < 128) { if (j + 2 < n && s[j] == s[j + 1] && s[j] == s[j + 2]) break; j++; } o.push_back((uint8_t)(j - i - 1)); o.insert(o.end(), s + i, s + j); i = j; }
  }
}
// tbl 이 있으면 줄 길이표와 데이터를 따로 준다(합친 이미지용)
static void chanData(const Image3* im, const std::vector<float>* m, int c, int w, int h, bool b16, std::vector<uint8_t>& out, std::vector<uint8_t>* tbl) {
  auto val = [&](int x, int y) { size_t p = (size_t)y * w + x; return sat(m ? (*m)[p] : im->d[p * 3 + c]); };
  if (b16) { if (!tbl) { out.push_back(0); out.push_back(0); } size_t o = out.size(); out.resize(o + (size_t)w * h * 2); for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { uint16_t v = (uint16_t)(val(x, y) * 65535 + .5f); out[o++] = v >> 8; out[o++] = (uint8_t)v; } return; }
  std::vector<uint8_t> row(w), t, d; d.reserve((size_t)w * h / 2);
  for (int y = 0; y < h; y++) { for (int x = 0; x < w; x++) row[x] = (uint8_t)(val(x, y) * 255 + .5f); size_t a = d.size(); packBits(row.data(), w, d); int n = (int)(d.size() - a); t.push_back((uint8_t)(n >> 8)); t.push_back((uint8_t)n); }
  if (tbl) { *tbl = t; out = std::move(d); } else { out.push_back(0); out.push_back(1); out.insert(out.end(), t.begin(), t.end()); out.insert(out.end(), d.begin(), d.end()); }
}
static bool savePsd(const std::wstring& f, const std::vector<PLayer>& L, const Image3& merged, int w, int h, bool b16, std::string& err) {
  if (w > 30000 || h > 30000) { err = "PSD supports up to 30,000 pixels per side"; return false; }
  std::vector<std::vector<uint8_t>> cd(L.size() * 4);
  parallelFor((int)cd.size(), 1, [&](int i) { const PLayer& l = L[i / 4]; if (l.group) return; if (i % 4 < 3) chanData(l.img, l.mask, i % 4, w, h, b16, cd[i], nullptr); else if (l.alpha) chanData(nullptr, l.alpha, 0, w, h, b16, cd[i], nullptr); });
  BW r; r.u16((int)L.size());
  for (size_t i = 0; i < L.size(); i++) {
    const PLayer& l = L[i]; bool g = l.group != 0; r.u32(0); r.u32(0); r.u32(g ? 0 : h); r.u32(g ? 0 : w); r.u16(g || l.alpha ? 4 : 3);
    if (g) { for (int c : {-1, 0, 1, 2}) { r.u16(c & 0xffff); r.u32(2); } } else { if (l.alpha) { r.u16(0xffff); r.u32((uint32_t)cd[i * 4 + 3].size()); } for (int c = 0; c < 3; c++) { r.u16(c); r.u32((uint32_t)cd[i * 4 + c].size()); } }
    r.tag("8BIM"); r.tag(l.group == 1 ? "pass" : "norm"); r.u8(255); r.u8(0); r.u8(l.visible ? 8 : 10); r.u8(0);
    size_t ex = r.b.size(); r.u32(0); r.u32(0); r.u32(0);
    std::string asc; for (char c : l.name) if ((unsigned char)c < 128) asc += c; if (asc.empty()) asc = "Layer"; if (asc.size() > 200) asc.resize(200);
    size_t ns = r.b.size(); r.u8((int)asc.size()); r.raw(asc.data(), asc.size()); while ((r.b.size() - ns) % 4) r.u8(0);
    std::wstring n = u2w(l.group == 3 ? "</Layer group>" : l.name); r.tag("8BIM"); r.tag("luni"); size_t ln = 4 + n.size() * 2, pad = (4 - ln % 4) % 4; r.u32((uint32_t)(ln + pad)); r.u32((uint32_t)n.size()); for (wchar_t c : n) r.u16(c); for (size_t k = 0; k < pad; k++) r.u8(0);
    if (g) { r.tag("8BIM"); r.tag("lsct"); r.u32(l.group == 1 ? 12 : 4); r.u32(l.group == 1 ? 2 : 3); if (l.group == 1) { r.tag("8BIM"); r.tag("pass"); } }
    r.at32(ex, (uint32_t)(r.b.size() - ex - 4));
  }
  uint64_t tot = r.b.size(); for (size_t i = 0; i < L.size(); i++) if (L[i].group) tot += 8; else for (int c = 0; c < 4; c++) tot += cd[i * 4 + c].size();
  if (tot > 1900000000ull) { err = "The PSD exceeds 2 GB. Switch to 8-bit or reduce the channels"; return false; }
  FILE* o = _wfopen(f.c_str(), L"wb"); if (!o) { err = "Cannot create the PSD file"; return false; }
  BW H; H.tag("8BPS"); H.u16(1); for (int i = 0; i < 6; i++) H.u8(0); H.u16(3); H.u32(h); H.u32(w); H.u16(b16 ? 16 : 8); H.u16(3); H.u32(0);
  const auto& icc = srgbIcc(); H.u32(28 + 12 + (uint32_t)(icc.size() + (icc.size() & 1))); H.tag("8BIM"); H.u16(1039); H.u16(0); H.u32((uint32_t)icc.size()); H.raw(icc.data(), icc.size()); if (icc.size() & 1) H.u8(0);
  H.tag("8BIM"); H.u16(1005); H.u16(0); H.u32(16); H.u32(72 << 16); H.u16(1); H.u16(1); H.u32(72 << 16); H.u16(1); H.u16(1);
  uint32_t li = (uint32_t)tot, pad = (4 - li % 4) % 4;
  if (!b16) { H.u32(li + pad + 4 + 4); H.u32(li + pad); } else { H.u32(4 + 4 + 12 + li + pad); H.u32(0); H.u32(0); H.tag("8BIM"); H.tag("Lr16"); H.u32(li + pad); }
  bool ok = true; auto wr = [&](const void* p, size_t n) { if (n && fwrite(p, 1, n, o) != n) ok = false; }; uint8_t z[8] = {};
  wr(H.b.data(), H.b.size()); wr(r.b.data(), r.b.size()); for (size_t i = 0; i < L.size(); i++) if (L[i].group) wr(z, 8); else for (int c : {3, 0, 1, 2}) wr(cd[i * 4 + c].data(), cd[i * 4 + c].size());
  wr(z, pad); if (!b16) wr(z, 4);
  std::vector<uint8_t> t[3], d[3]; parallelFor(3, 1, [&](int c) { chanData(&merged, nullptr, c, w, h, b16, d[c], &t[c]); });
  uint8_t cm[2] = {0, (uint8_t)(b16 ? 0 : 1)}; wr(cm, 2); if (!b16) for (auto& x : t) wr(x.data(), x.size()); for (auto& x : d) wr(x.data(), x.size());
  if (fclose(o)) ok = false; if (!ok) err = "Error while writing the PSD (check disk space)";
  return ok;
}

bool savePsdRgba(const std::wstring& f, const std::vector<std::pair<std::string, const uint8_t*>>& in, int w, int h, std::string& err) {
  size_t n = (size_t)w * h; std::vector<Image3> im(in.size()); std::vector<std::vector<float>> al(in.size()); Image3 mg; mg.init(w, h); std::vector<PLayer> L;
  for (size_t i = 0; i < in.size(); i++) { const uint8_t* s = in[i].second; im[i].init(w, h); al[i].resize(n); bool op = true; for (size_t p = 0; p < n; p++) { float a = s[p * 4 + 3] / 255.f; al[i][p] = a; op = op && s[p * 4 + 3] == 255; for (int c = 0; c < 3; c++) { float v = s[p * 4 + c] / 255.f; im[i].d[p * 3 + c] = v; mg.d[p * 3 + c] = mg.d[p * 3 + c] * (1 - a) + v * a; } } PLayer l; l.name = in[i].first; l.img = &im[i]; if (!op) l.alpha = &al[i]; L.push_back(l); }
  return savePsd(f, L, mg, w, h, false, err);
}
// ---------------------------------------------------------------- EXR(16비트 half, 무압축)
static uint16_t toHalf(float f) {
  uint32_t x = f2u(f), s = (x >> 16) & 0x8000; int e = (int)((x >> 23) & 255) - 112; uint32_t m = x & 0x7fffff;
  if (e <= 0) { if (e < -10) return (uint16_t)s; m |= 0x800000; return (uint16_t)(s | (m >> (14 - e))); }
  if (e >= 31) return (uint16_t)(s | 0x7bff);
  return (uint16_t)(s | (e << 10) | (m >> 13));
}
static bool saveExr(const std::wstring& f, int w, int h, const std::vector<std::pair<std::string, const Image3*>>& L, const std::vector<float>& al) {
  struct C { std::string n; const float* p; int st; }; std::vector<C> c;
  for (auto& l : L) { std::string pre = l.first.empty() ? "" : l.first + "."; c.push_back({pre + "R", l.second->d.data(), 3}); c.push_back({pre + "G", l.second->d.data() + 1, 3}); c.push_back({pre + "B", l.second->d.data() + 2, 3}); }
  c.push_back({"A", al.data(), 1}); std::sort(c.begin(), c.end(), [](const C& a, const C& b) { return a.n < b.n; });
  std::vector<uint8_t> H; auto raw = [&](const void* p, size_t n) { H.insert(H.end(), (const uint8_t*)p, (const uint8_t*)p + n); }; auto i32 = [&](int v) { raw(&v, 4); }; auto f32 = [&](float v) { raw(&v, 4); }; auto st = [&](const std::string& s) { raw(s.c_str(), s.size() + 1); }; auto at = [&](const char* n, const char* t, int sz) { st(n); st(t); i32(sz); };
  i32(20000630); i32(2 | 0x400); int cs = 1; for (auto& x : c) cs += (int)x.n.size() + 17; at("channels", "chlist", cs); for (auto& x : c) { st(x.n); i32(1); i32(0); i32(1); i32(1); } H.push_back(0);
  at("compression", "compression", 1); H.push_back(0); at("dataWindow", "box2i", 16); i32(0); i32(0); i32(w - 1); i32(h - 1); at("displayWindow", "box2i", 16); i32(0); i32(0); i32(w - 1); i32(h - 1);
  at("lineOrder", "lineOrder", 1); H.push_back(0); at("pixelAspectRatio", "float", 4); f32(1); at("screenWindowCenter", "v2f", 8); f32(0); f32(0); at("screenWindowWidth", "float", 4); f32(1); H.push_back(0);
  FILE* o = _wfopen(f.c_str(), L"wb"); if (!o) return false;
  size_t ls = (size_t)w * 2 * c.size(); uint64_t off = H.size() + (uint64_t)h * 8; bool ok = fwrite(H.data(), 1, H.size(), o) == H.size(); std::vector<uint64_t> t(h); for (int y = 0; y < h; y++) t[y] = off + (uint64_t)y * (ls + 8); ok = ok && fwrite(t.data(), 8, h, o) == (size_t)h;
  const int B = 64; std::vector<uint8_t> buf((ls + 8) * B);
  for (int y0 = 0; y0 < h && ok; y0 += B) { int n = std::min(B, h - y0); parallelFor(n, 4, [&](int j) { uint8_t* q = &buf[(ls + 8) * j]; int hd[2] = {y0 + j, (int)ls}; memcpy(q, hd, 8); uint16_t* u = (uint16_t*)(q + 8); for (auto& x : c) for (int i = 0; i < w; i++) *u++ = toHalf(x.p[((size_t)(y0 + j) * w + i) * x.st]); }); ok = fwrite(buf.data(), ls + 8, n, o) == (size_t)n; }
  return fclose(o) == 0 && ok;
}

// ---------------------------------------------------------------- 마스크
static v3 idColor(uint32_t id) {
  if (!id) return V(0); float h = id * .6180339887f; h -= floorf(h); uint32_t k = hash32(id); float s = .55f + (k & 255) / 255.f * .45f, v = .6f + ((k >> 8) & 255) / 255.f * .4f;
  auto f = [&](float n) { float q = n + h * 6; q -= 6 * floorf(q / 6); return v - v * s * fmax2(0, fmin2(fmin2(q, 4 - q), 1)); }; return V(f(5), f(3), f(1));
}
void idColorImage(const std::vector<IdPix>& ids, int w, int h, Image3& o) {
  o.init(w, h); if (ids.size() < (size_t)w * h) return;
  parallelFor(h, 16, [&](int y) { for (int x = 0; x < w; x++) { size_t p = (size_t)y * w + x; v3 c = V(0); for (int k = 0; k < 4; k++) if (ids[p].w[k] > 0) c += idColor(ids[p].id[k]) * ids[p].w[k]; o.d[p * 3] = c.x; o.d[p * 3 + 1] = c.y; o.d[p * 3 + 2] = c.z; } });
}
static void maskOf(const RenderResult& r, const std::vector<IdPix>& ids, const std::set<uint32_t>& s, std::vector<float>& o) {
  o.assign((size_t)r.w * r.h, 0);
  parallelFor(r.h, 16, [&](int y) { for (int x = 0; x < r.w; x++) { size_t p = (size_t)y * r.w + x; float a = 0; for (int k = 0; k < 4; k++) if (ids[p].w[k] > 0 && s.count(ids[p].id[k])) a += ids[p].w[k]; o[p] = sat(a); } });
}
void maskImage(const RenderResult& r, const HMask& m, std::vector<float>& o) {
  auto& ids = m.kind ? r.mtl : r.obj; std::set<uint32_t> s; for (int i : m.ids) s.insert(i + 1); size_t n = (size_t)r.w * r.h; if ((m.fx & MFX_OBJECT) && !ids.empty()) maskOf(r, ids, s, o); else o.assign(n, 0);
  const uint8_t* e[3]; for (int k = 0; k < 3; k++) e[k] = (m.fx & (MFX_SHADOW << k)) && m.img[k] && m.img[k]->size() == n ? m.img[k]->data() : nullptr; if (!e[0] && !e[1] && !e[2]) return;
  for (size_t p = 0; p < n; p++) { float q = 1; for (auto* x : e) if (x) q *= 1 - x[p] / 255.f; o[p] = sat(o[p] + 1 - q); } // 물체 자리를 뺀 값이라 더하면 된다
}
void makeMasks(const RenderResult& r, const SaveOptions& o, std::vector<MaskOut>& out) {
  for (auto& m : o.user ? *o.user : r.masks) { if (!m.on || (m.kind ? r.mtl : r.obj).empty()) continue; MaskOut q; q.user = true; q.name = m.name.empty() ? "Mask" : m.name; maskImage(r, m, q.a); out.push_back(std::move(q)); }
  auto nm = [&](int i) { return i >= 0 && i < (int)r.names.size() ? r.names[i] : std::string(); };
  auto autoM = [&](const std::vector<IdPix>& ids, bool mtl) { // 화면에 보이는 넓이가 큰 순서로
    if (ids.empty()) return; std::map<uint32_t, double> cov; for (auto& p : ids) for (int k = 0; k < 4; k++) if (p.w[k] > 0 && p.id[k]) cov[p.id[k]] += p.w[k];
    std::map<std::string, std::pair<double, std::set<uint32_t>>> by; std::map<int, int> on; if (!mtl) for (auto& x : r.objIds) on[x.first] = x.second;
    for (auto& c : cov) { std::string n = mtl ? (c.first - 1 < r.mtlName.size() ? nm(r.mtlName[c.first - 1]) : "") : (on.count(c.first) ? nm(on[c.first]) : ""); if (n.empty()) n = (mtl ? "Material " : "Object ") + std::to_string(c.first); auto& q = by[n]; q.first += c.second; q.second.insert(c.first); }
    std::vector<std::pair<double, std::string>> v; for (auto& b : by) v.push_back({b.second.first, b.first}); std::sort(v.rbegin(), v.rend()); int n = 0;
    for (auto& b : v) { if (n++ >= o.maxMasks || b.first < 4) break; MaskOut q; q.name = (mtl ? "M_" : "O_") + b.second; maskOf(r, ids, by[b.second].second, q.a); out.push_back(std::move(q)); } };
  if (o.mtlMasks) autoM(r.mtl, true); if (o.objMasks) autoM(r.obj, false);
}

static std::wstring safe(std::wstring s) { for (auto& c : s) if (wcschr(L"\\/:*?\"<>|", c) || c < 32) c = L'_'; while (!s.empty() && (s.back() == L' ' || s.back() == L'.')) s.pop_back(); if (s.size() > 80) s.resize(80); return s.empty() ? L"_" : s; }
static void gray(const std::vector<float>& a, int w, int h, Image3& o) { o.init(w, h); for (size_t k = 0; k < a.size(); k++) o.d[k * 3] = o.d[k * 3 + 1] = o.d[k * 3 + 2] = a[k]; }
bool saveAll(const RenderResult& r, const SgPost& p, const std::vector<v3>& gain, const Lut3* lut, const SaveOptions& o, std::vector<std::wstring>& files, std::string& err) {
  std::wstring dir = o.dir, base = safe(o.base.empty() ? L"render" : o.base); if (!dir.empty() && dir.back() != L'\\' && dir.back() != L'/') dir += L'\\';
  for (size_t i = 3; i < dir.size(); i++) if (dir[i] == L'\\' || dir[i] == L'/') CreateDirectoryW(dir.substr(0, i).c_str(), nullptr);
  Image3 lin, fin, ai; relight(r, p, gain, lin); postProcess(lin, p, r.exposureMul, lut, false, fin); std::wstring pre = dir + base; if (!r.alpha.empty()) gray(r.alpha, r.w, r.h, ai);
  struct Ch { std::wstring key; std::string label; Image3 im; }; std::vector<Ch> ev; std::vector<MaskOut> masks;
  std::vector<Image3> el; if (o.elements || o.exr) elemAll(r, p, lin, el);
  if (o.elements) {
    for (size_t i = 0; i < r.elems.size(); i++) { auto& e = r.elems[i]; Image3 im; elemView(r, e, p, im, &el[i]); ev.push_back({u2w(e.key), e.label + " (" + e.key + ")", std::move(im)}); }
    if (r.lights.size() > 1) for (size_t i = 0; i < r.lights.size(); i++) if (!r.lights[i].empty()) { Image3 im, q; lightImage(r, i, p, q); postProcess(q, p, r.exposureMul, nullptr, true, im); ev.push_back({L"light_" + std::to_wstring(i + 1), "Light: " + r.groups[i].name, std::move(im)}); }
    Image3 im; if (!r.obj.empty()) { idColorImage(r.obj, r.w, r.h, im); ev.push_back({L"object_id", "Object ID (object_id)", im}); } if (!r.mtl.empty()) { idColorImage(r.mtl, r.w, r.h, im); ev.push_back({L"material_id", "Material ID (material_id)", im}); }
    makeMasks(r, o, masks);
  }
  bool ok = true;
  if (o.png) {
    std::wstring sub = pre + L"_channels\\", ms = pre + L"_masks\\"; if (o.elements) CreateDirectoryW(sub.c_str(), nullptr); if (!masks.empty()) CreateDirectoryW(ms.c_str(), nullptr);
    std::vector<std::wstring> mf; std::set<std::wstring> used; for (auto& m : masks) { std::wstring n = safe(u2w(m.name)), q = n; for (int k = 2; used.count(q); k++) q = n + L"_" + std::to_wstring(k); used.insert(q); mf.push_back(ms + q + L".png"); }
    int ne = (int)ev.size(), n = 1 + ne + (int)masks.size(); std::vector<std::wstring> fl(n); std::atomic<int> bad{0};
    parallelFor(n, 1, [&](int i) {
      bool k; if (i == 0) { fl[0] = pre + L".png"; k = savePng(fl[0], fin, nullptr, o.bit16); } else if (i <= ne) { fl[i] = sub + ev[i - 1].key + L".png"; k = savePng(fl[i], ev[i - 1].im, nullptr, o.bit16); } else { Image3 im; gray(masks[i - 1 - ne].a, r.w, r.h, im); fl[i] = mf[i - 1 - ne]; k = savePng(fl[i], im, nullptr, false); }
      if (!k) bad++; });
    if (bad) { ok = false; err = "PNG " + std::to_string(bad) + " files could not be saved"; } files.insert(files.end(), fl.begin(), fl.end());
    bool op = false; for (float a : r.alpha) if (a < .999f) { op = true; break; }
    if (op && o.elements) { if (savePng(sub + L"alpha.png", ai, nullptr, false)) files.push_back(sub + L"alpha.png"); if (savePng(sub + L"final_alpha.png", fin, &r.alpha, o.bit16)) files.push_back(sub + L"final_alpha.png"); }
  }
  if (o.psd) { // 층은 아래에서 위 순서로 쌓는다
    std::vector<PLayer> L; auto folder = [&](const char* n, auto f) { PLayer e; e.group = 3; L.push_back(e); f(); PLayer b; b.group = 1; b.name = n; b.visible = false; L.push_back(b); };
    auto mk = [&](const char* n, bool u) { bool a = false; for (auto& m : masks) a |= m.user == u; if (a) folder(n, [&] { for (size_t i = masks.size(); i-- > 0;) if (masks[i].user == u) { PLayer l; l.name = masks[i].name; l.mask = &masks[i].a; L.push_back(l); } }); };
    mk("Auto Masks", false);
    if (o.elements) folder("Channels", [&] { if (!ai.empty()) { PLayer l; l.name = "Alpha (alpha)"; l.img = &ai; L.push_back(l); } for (size_t i = ev.size(); i-- > 0;) { PLayer l; l.name = ev[i].label; l.img = &ev[i].im; L.push_back(l); } });
    PLayer l; l.name = "Final Image"; l.img = &fin; L.push_back(l); mk("Masks", true); std::string e; /* 사용자 마스크는 맨 위 */ std::wstring f = pre + L".psd"; if (savePsd(f, L, fin, r.w, r.h, o.bit16, e)) files.push_back(f); else { ok = false; err = e; }
  }
  if (o.exr) {
    std::vector<std::pair<std::string, const Image3*>> L{{"", &lin}}; for (size_t i = 0; i < el.size(); i++) L.push_back({r.elems[i].key, &el[i]}); for (size_t i = 0; i < r.lights.size(); i++) if (!r.lights[i].empty()) L.push_back({"light_" + std::to_string(i + 1), &r.lights[i]});
    std::wstring f = pre + L".exr"; if (saveExr(f, r.w, r.h, L, r.alpha)) files.push_back(f); else { ok = false; err = "Could not save the EXR"; }
  }
  return ok;
}
