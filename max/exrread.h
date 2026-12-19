// EXR을 3ds Max의 읽기 모듈을 거치지 않고 읽는다. 3ds Max에 함께 든 OpenEXR 라이브러리의 C 함수(ImfCRgbaFile)를 쓴다
// 까닭 1: 3ds Max의 읽기 모듈은 R·G·B 채널만 찾아서, 밝기 채널(Y)만 있는 파일(Poly Haven의 거칠기 맵 등)을 값이 고른 그림으로 돌려준다
// 까닭 2: 3ds Max 2024에서 한 세션의 두 번째 EXR부터는 값이 e^-2.2(0.11)배로 줄어서 온다(첫 파일만 맞다). 노멀 맵과 HDRI가 렌더마다 달라진다
// 이 C 함수는 Y를 회색으로 바꿔 주고 모든 압축 방식(DWAA 등)을 읽는다. 라이브러리를 못 찾거나 못 읽으면 false를 돌려주고, 부르는 쪽이 3ds Max로 다시 읽는다
#pragma once
#include "sky.h"
#include <shlwapi.h>
#include <vector>
#include <string>
#include <algorithm>
static int exrKind(const wstr& path) { // 머리말의 채널 목록을 본다. 0: 직접 읽지 않는다, 1: R·G·B가 있다, 2: Y만 있다
  if (_wcsicmp(PathFindExtensionW(path.c_str()), L".exr")) return 0; FILE* fp = _wfopen(path.c_str(), L"rb"); if (!fp) return 0; std::vector<uint8_t> b(1 << 16); b.resize(fread(b.data(), 1, b.size(), fp)); fclose(fp);
  if (b.size() < 16 || b[0] != 0x76 || b[1] != 0x2f || b[2] != 0x31 || b[3] != 0x01 || (b[5] & 0x18)) return 0; /* 깊이 그림과 여러 부분으로 된 파일은 3ds Max에 맡긴다 */ size_t o = 8, n = b.size(); auto str = [&](std::string& v) { size_t e = o; while (e < n && b[e]) e++; if (e >= n) return false; v.assign((const char*)&b[o], e - o); o = e + 1; return true; };
  while (o < n && b[o]) { std::string nm, ty; if (!str(nm) || !str(ty) || o + 4 > n) return 0; uint32_t sz; memcpy(&sz, &b[o], 4); o += 4; if (sz > n || o + sz > n) return 0;
    if (nm == "channels") { bool y = false; int rgb = 0; size_t q = o, e = o + sz; while (q < e && b[q]) { size_t z = q; while (z < e && b[z]) z++; std::string c((const char*)&b[q], z - q); if (c == "Y") y = true; if (c == "R") rgb |= 1; if (c == "G") rgb |= 2; if (c == "B") rgb |= 4; q = z + 17; /* 이름 끝의 0과 채널 정보 16바이트 */ } return rgb == 7 ? 1 : y && !rgb ? 2 : 0; } o += sz; } return 0; }
struct ExrC { void* (*open)(const char*) = nullptr; const void* (*header)(const void*) = nullptr; void (*dataWin)(const void*, int*, int*, int*, int*) = nullptr; void (*dispWin)(const void*, int*, int*, int*, int*) = nullptr; int (*setFb)(void*, void*, size_t, size_t) = nullptr; int (*read)(void*, int, int) = nullptr; int (*close)(void*) = nullptr; bool ok = false;
  ExrC() { wchar_t p[MAX_PATH]; if (!GetModuleFileNameW(nullptr, p, MAX_PATH)) return; PathRemoveFileSpecW(p); HMODULE m = nullptr; for (const wchar_t* pat : {L"\\OpenEXR-*.dll", L"\\IlmImf*.dll"}) { if (m) break; WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW((wstr(p) + pat).c_str(), &fd); if (h == INVALID_HANDLE_VALUE) continue; do { m = LoadLibraryW((wstr(p) + L"\\" + fd.cFileName).c_str()); } while (!m && FindNextFileW(h, &fd)); FindClose(h); } if (!m) return;
    open = (void* (*)(const char*))GetProcAddress(m, "ImfOpenInputFile"); header = (const void* (*)(const void*))GetProcAddress(m, "ImfInputHeader"); dataWin = (void (*)(const void*, int*, int*, int*, int*))GetProcAddress(m, "ImfHeaderDataWindow"); dispWin = (void (*)(const void*, int*, int*, int*, int*))GetProcAddress(m, "ImfHeaderDisplayWindow");
    setFb = (int (*)(void*, void*, size_t, size_t))GetProcAddress(m, "ImfInputSetFrameBuffer"); read = (int (*)(void*, int, int))GetProcAddress(m, "ImfInputReadPixels"); close = (int (*)(void*))GetProcAddress(m, "ImfCloseInputFile"); ok = open && header && dataWin && setFb && read && close; } };
static float exrHalf(uint16_t h) { uint32_t e = (h >> 10) & 31, m = h & 1023, s = (uint32_t)(h >> 15) << 31, u; if (e == 0) { if (!m) u = s; else { int k = 0; while (!(m & 1024)) { m <<= 1; k++; } u = s | (uint32_t)(113 - k) << 23 | (m & 1023) << 13; } } else if (e == 31) return 0; /* 무한대와 NaN은 0으로 */ else u = s | (e + 112) << 23 | m << 13; float f; memcpy(&f, &u, 4); return f; }
// 읽으면 w, h와 f(RGBA 실수, 선형 값)를 채운다. 긴 변이 cap보다 크면 2배씩 건너뛰어 줄인다. 그림 크기는 3ds Max처럼 표시 영역(display window)이다
static bool exrRead(const wstr& path, int cap, int& w, int& h, std::vector<float>& f) {
  static const ExrC X; if (!X.ok || !exrKind(path)) return false; void* in = nullptr; for (UINT cp : {(UINT)CP_UTF8, (UINT)CP_ACP}) { /* OpenEXR 3은 파일 이름을 UTF-8로 받는다. 옛 판은 시스템 코드 페이지 */ char nm[MAX_PATH * 4]; if (!WideCharToMultiByte(cp, 0, path.c_str(), -1, nm, sizeof nm, nullptr, nullptr)) continue; in = X.open(nm); if (in) break; } if (!in) return false;
  int x0 = 0, y0 = 0, x1 = -1, y1 = -1; const void* hd = X.header(in); X.dataWin(hd, &x0, &y0, &x1, &y1); int u0 = x0, v0 = y0, u1 = x1, v1 = y1; if (X.dispWin) X.dispWin(hd, &u0, &v0, &u1, &v1); int64_t DW = (int64_t)x1 - x0 + 1, DH = (int64_t)y1 - y0 + 1, W = (int64_t)u1 - u0 + 1, H = (int64_t)v1 - v0 + 1;
  if (DW < 1 || DH < 1 || W < 1 || H < 1 || DW > 65536 || DH > 65536 || W > 65536 || H > 65536) { X.close(in); return false; } int s = 1; while (W / s > cap || H / s > cap) s *= 2; w = (int)(W / s); h = (int)(H / s); f.assign((size_t)w * h * 4, 0); const int band = 64; std::vector<uint16_t> b((size_t)DW * band * 4); bool ok = true;
  for (int64_t y = y0; y <= y1 && ok; y += band) { int n = (int)std::min<int64_t>(band, (int64_t)y1 - y + 1); ok = X.setFb(in, (uint8_t*)b.data() - (x0 + y * DW) * 8 /* 화소 (x, y)가 base + x + y * DW 자리에 오도록 */, 1, (size_t)DW) && X.read(in, (int)y, (int)(y + n - 1)); if (!ok) break;
    for (int j = 0; j < n; j++) { int64_t Y = y + j - v0; if (Y < 0 || Y % s || Y / s >= h) continue; const uint16_t* r = &b[(size_t)j * DW * 4]; float* o = &f[(size_t)(Y / s) * w * 4]; for (int x = 0; x < w; x++) { int64_t sx = u0 + (int64_t)x * s - x0; if (sx < 0 || sx >= DW) continue; for (int c = 0; c < 4; c++) o[x * 4 + c] = exrHalf(r[(size_t)sx * 4 + c]); } } }
  X.close(in); return ok; }
