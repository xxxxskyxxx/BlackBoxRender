#pragma once
// 압축하지 않은 AVI 쓰기(BGR 24비트). 1GB마다 조각을 나누는 OpenDML 형식이라 크기 제한이 없다. 프레임은 아래 줄부터, 한 줄은 4바이트 단위로 맞춘다
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>
struct AviWriter {
  FILE* f = nullptr; int w = 0, h = 0, fps = 30; uint32_t total = 0, firstN = 0; size_t row = 0, bytes = 0; bool bad = false;
  struct Seg { int64_t riff, movi, ix; uint32_t n; }; std::vector<Seg> segs; std::vector<std::pair<uint32_t, uint32_t>> at;   /* at: 지금 조각의 프레임마다 (movi 글자에서 자료까지의 거리, 크기) */
  int64_t avihN = 0, strhN = 0, dmlhN = 0, superAt = 0; enum : int64_t { SUPER = 1024, SEG = 0x3E000000 };
  void u32(uint32_t v) { if (fwrite(&v, 4, 1, f) != 1) bad = true; } void u16(uint16_t v) { if (fwrite(&v, 2, 1, f) != 1) bad = true; } void u64(uint64_t v) { if (fwrite(&v, 8, 1, f) != 1) bad = true; } void cc(const char* s) { if (fwrite(s, 4, 1, f) != 1) bad = true; }
  int64_t pos() { return _ftelli64(f); } void put32(int64_t p, uint32_t v) { int64_t c = pos(); _fseeki64(f, p, SEEK_SET); u32(v); _fseeki64(f, c, SEEK_SET); }
  bool open(const wchar_t* path, int W, int H, int FPS) {
    if (_wfopen_s(&f, path, L"wb") || !f) { f = nullptr; return false; } w = W; h = H; fps = FPS > 0 ? FPS : 30; row = ((size_t)w * 3 + 3) & ~(size_t)3; bytes = row * h; total = firstN = 0; bad = false; segs.clear(); at.clear();
    cc("RIFF"); u32(0); cc("AVI "); cc("LIST"); int64_t hl = pos(); u32(0); cc("hdrl");
    cc("avih"); u32(56); u32(1000000 / fps); u32((uint32_t)(bytes * fps)); u32(0); u32(0x10); avihN = pos(); u32(0); u32(0); u32(1); u32((uint32_t)bytes); u32(w); u32(h); u32(0); u32(0); u32(0); u32(0);
    cc("LIST"); int64_t sl = pos(); u32(0); cc("strl");
    cc("strh"); u32(56); cc("vids"); u32(0); u32(0); u16(0); u16(0); u32(0); u32(1); u32(fps); u32(0); strhN = pos(); u32(0); u32((uint32_t)bytes); u32(0xffffffffu); u32(0); u16(0); u16(0); u16((uint16_t)w); u16((uint16_t)h);
    cc("strf"); u32(40); u32(40); u32(w); u32(h); u16(1); u16(24); u32(0); u32((uint32_t)bytes); u32(0); u32(0); u32(0); u32(0);
    cc("indx"); u32((uint32_t)(24 + 16 * SUPER)); u16(4); u16(0); superAt = pos(); u32(0); cc("00db"); u32(0); u32(0); u32(0); for (int64_t i = 0; i < SUPER; i++) { u64(0); u32(0); u32(0); }
    put32(sl, (uint32_t)(pos() - sl - 4));
    cc("LIST"); u32(260); cc("odml"); cc("dmlh"); u32(248); dmlhN = pos(); for (int i = 0; i < 62; i++) u32(0);
    put32(hl, (uint32_t)(pos() - hl - 4));
    begin(true); return !bad; }
  void begin(bool first) { Seg s; s.riff = first ? 0 : pos(); if (!first) { cc("RIFF"); u32(0); cc("AVIX"); } cc("LIST"); u32(0); s.movi = pos(); cc("movi"); s.ix = 0; s.n = 0; segs.push_back(s); at.clear(); }
  void end() {   // 조각 닫기: 이 조각의 프레임 목록(ix00)을 movi 끝에 적고, 첫 조각에는 옛 방식의 목록(idx1)도 적는다
    Seg& s = segs.back(); s.n = (uint32_t)at.size(); s.ix = pos(); cc("ix00"); u32((uint32_t)(24 + 8 * at.size())); u16(2); u16(0x0100); u32(s.n); cc("00db"); u64((uint64_t)s.movi); u32(0); for (auto& a : at) { u32(a.first); u32(a.second); }
    put32(s.movi - 4, (uint32_t)(pos() - s.movi));
    if (segs.size() == 1) { firstN = s.n; cc("idx1"); u32((uint32_t)(16 * at.size())); for (auto& a : at) { cc("00db"); u32(0x10); u32(a.first - 8); u32(a.second); } }
    put32(s.riff + 4, (uint32_t)(pos() - s.riff - 8)); }
  bool add(const uint8_t* bgr) {   // 한 프레임. 아래 줄부터 row 바이트씩 h줄
    if (!f || bad) return false; if (pos() - segs.back().riff + (int64_t)bytes + 64 + 24 * (int64_t)at.size() > SEG && !at.empty()) { end(); begin(false); }
    cc("00db"); u32((uint32_t)bytes); at.push_back({(uint32_t)(pos() - segs.back().movi), (uint32_t)bytes}); if (fwrite(bgr, 1, bytes, f) != bytes) bad = true; total++; return !bad; }
  bool close() {
    if (!f) return false; end(); put32(avihN, firstN); put32(strhN, total); put32(dmlhN, total); size_t n = segs.size() < (size_t)SUPER ? segs.size() : (size_t)SUPER;
    _fseeki64(f, superAt, SEEK_SET); u32((uint32_t)n); _fseeki64(f, superAt + 20, SEEK_SET); for (size_t i = 0; i < n; i++) { u64((uint64_t)segs[i].ix); u32((uint32_t)(32 + 8 * segs[i].n)); u32(segs[i].n); }
    bool ok = !bad && fclose(f) == 0; f = nullptr; return ok; }
  ~AviWriter() { if (f) fclose(f); }
};
