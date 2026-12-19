// 조명 믹스: 장면의 조명(그룹)마다 켜기·밝기·색을 두고, 고른 조명을 레이어로 묶어 함께 조절한다
// 조명의 값 = 자기 값 x 자기가 든 켜진 레이어들의 값. 든 레이어가 모두 꺼져 있으면 꺼진다
#pragma once
#include "scene.h"
#include <algorithm>
#include <cmath>
// 렌더 창에서 만든 마스크 레이어. 조명 믹스와 함께 3ds Max 장면에 저장된다
struct MaskLayer { std::string name; int kind = 0, fx = MFX_OBJECT; bool on = true; std::vector<std::pair<uint32_t, std::string>> objs; std::vector<std::string> mtls; // kind 0 물체, 1 그 물체들의 재질을 쓰는 모든 물체
  bool has(uint32_t h) const { for (auto& o : objs) if (o.first == h) return true; return false; } };
inline HMask resolveMask(const HScene& s, const MaskLayer& l) { // 이 장면의 번호로 바꾼다. 핸들이 없으면 같은 이름을 찾는다
  HMask m; m.name = l.name; m.kind = l.kind; m.fx = l.fx; m.on = l.on; std::vector<uint8_t> hit(s.insts.size(), 0); std::vector<int> ids;
  for (auto& o : l.objs) { bool f = false; for (size_t i = 0; i < s.insts.size(); i++) if (s.insts[i].light < 0 && o.first && s.insts[i]._pad2[0] == o.first) hit[i] = f = true; if (!f && !o.second.empty()) for (size_t i = 0; i < s.insts.size(); i++) if (s.insts[i].light < 0 && s.nameOf(s.insts[i].objName) == o.second) hit[i] = 1; }
  if (!l.kind) { for (size_t i = 0; i < s.insts.size(); i++) if (hit[i]) ids.push_back(s.insts[i].nodeId); }
  else { std::vector<uint8_t> um(s.mats.size(), 0);
    for (int i : s.matsOf(hit)) um[i] = 1;
    for (auto& n : l.mtls) for (size_t i = 0; i < s.mats.size(); i++) if (s.nameOf(s.mats[i].name) == n) um[i] = 1;
    for (int r = 0; r < 3; r++) for (size_t i = 0; i < s.mats.size(); i++) if (um[i]) for (int k = 0; k < sgSubN(s.mats[i]); k++) if (int b = s.mats[i].blendMat[k]; b >= 0) um[b] = 1;
    for (size_t i = 0; i < um.size(); i++) if (um[i]) ids.push_back((int)i); }
  std::sort(ids.begin(), ids.end()); ids.erase(std::unique(ids.begin(), ids.end()), ids.end()); m.ids = std::move(ids); return m; }
struct LightMix {
  std::vector<MaskLayer> masks;
  struct Knob { bool on = true; float mul = 1; float tint[3] = {1, 1, 1}; bool plain() const { return on && mul == 1 && tint[0] == 1 && tint[1] == 1 && tint[2] == 1; } v3 v() const { return on ? V(tint[0], tint[1], tint[2]) * mul : V(0); } };
  struct Light : Knob { uint64_t key = 0; std::string name; };
  struct Layer : Knob { std::string name; std::vector<uint64_t> has; bool in(uint64_t k) const { return std::find(has.begin(), has.end(), k) != has.end(); } };
  std::vector<Light> lights; std::vector<Layer> layers; uint64_t soloLight = 0; int soloLayer = -1; // 단독 보기는 저장하지 않는다
  const Light* find(uint64_t k) const { for (auto& l : lights) if (l.key == k) return &l; return nullptr; }
  Light& get(const GroupInfo& g) { for (auto& l : lights) if (l.key == g.key) { l.name = g.name; return l; } Light l; l.key = g.key; l.name = g.name; lights.push_back(l); return lights.back(); }
  v3 gain(uint64_t k) const {
    const Light* l = find(k); if (soloLight) { if (k != soloLight) return V(0); } v3 a = V(1); if (l) { Knob q = *l; if (soloLight) q.on = true; a = q.v(); } bool any = false, lit = false;
    for (size_t i = 0; i < layers.size(); i++) if (layers[i].in(k)) { any = true; Knob q = layers[i]; if (soloLayer >= 0) q.on = (int)i == soloLayer; if (q.on) { lit = true; a = a * q.v(); } else if (soloLight) lit = true; }
    if (soloLayer >= 0 && !lit && !soloLight) return V(0); return any && !lit ? V(0) : a; }
  std::vector<v3> gains(const std::vector<GroupInfo>& g) const { std::vector<v3> o; for (auto& q : g) o.push_back(gain(q.key)); return o; }
  bool plain() const { if (soloLight || soloLayer >= 0 || !layers.empty()) return false; for (auto& l : lights) if (!l.plain()) return false; return true; }
  // 조명을 지웠다가 다시 만들거나 파일을 합쳐 key가 바뀌었으면 이름이 같은 조명으로 이어 준다
  void adopt(const std::vector<GroupInfo>& g) {
    auto has = [&](uint64_t k) { for (auto& q : g) if (q.key == k) return true; return false; }; auto used = [&](uint64_t k) { if (find(k)) return true; for (auto& y : layers) if (y.in(k)) return true; return false; };
    for (auto& l : lights) if (!has(l.key)) { const GroupInfo* f = nullptr; int n = 0; for (auto& q : g) if (q.name == l.name && !used(q.key)) { f = &q; n++; } if (n == 1) { for (auto& y : layers) for (auto& k : y.has) if (k == l.key) k = f->key; l.key = f->key; } } }
  static std::string clean(std::string s) { for (auto& c : s) if ((unsigned char)c < 32) c = ' '; if (s.size() > 200) s.resize(200); return s; }
  std::string save() const {
    std::string o = "SGMIX 1\n"; char b[160]; auto kn = [&](const Knob& k) { snprintf(b, sizeof b, " %d %.6g %.6g %.6g %.6g ", k.on ? 1 : 0, k.mul, k.tint[0], k.tint[1], k.tint[2]); return std::string(b); };
    for (auto& l : lights) { bool in = false; for (auto& y : layers) in |= y.in(l.key); if (l.plain() && !in) continue; o += "L " + std::to_string(l.key) + kn(l) + clean(l.name) + "\n"; }
    for (auto& y : layers) { o += "Y" + kn(y) + clean(y.name) + "\nM"; for (auto k : y.has) o += " " + std::to_string(k); o += "\n"; }
    for (auto& k : masks) { snprintf(b, sizeof b, "K %d %d %d ", k.on ? 1 : 0, k.kind, k.fx); o += b + clean(k.name) + "\n"; for (auto& q : k.objs) o += "O " + std::to_string(q.first) + " " + clean(q.second) + "\n"; for (auto& t : k.mtls) o += "T " + clean(t) + "\n"; } return o; }
  bool load(const std::string& t) {
    LightMix n; if (t.compare(0, 8, "SGMIX 1\n")) { if (t.empty()) { *this = n; return true; } return false; } size_t p = 8;
    auto kn = [](const char*& s, Knob& k) { char* e; k.on = strtol(s, &e, 10) != 0; s = e; float* f[4] = {&k.mul, &k.tint[0], &k.tint[1], &k.tint[2]}; for (float* q : f) { *q = (float)strtod(s, &e); if (!(*q >= 0) || !std::isfinite(*q)) *q = 1; s = e; } if (*s == ' ') s++; };
    while (p < t.size()) { size_t e = t.find('\n', p); if (e == std::string::npos) e = t.size(); std::string l = t.substr(p, e - p); p = e + 1; if (l.empty()) continue; const char* s = l.c_str() + 1;
      if (l[0] == 'L') { Light q; char* z; q.key = strtoull(s, &z, 10); s = z; kn(s, q); q.name = s; if (q.key) n.lights.push_back(q); } else if (l[0] == 'Y') { Layer q; kn(s, q); q.name = s; n.layers.push_back(q); } else if (l[0] == 'K') { MaskLayer q; char* z; q.on = strtol(s, &z, 10) != 0; q.kind = strtol(z, &z, 10) != 0; q.fx = (int)strtol(z, &z, 10) & 15; if (*z == ' ') z++; q.name = z; n.masks.push_back(q); }
      else if (l[0] == 'O' && !n.masks.empty()) { char* z; uint32_t h = (uint32_t)strtoul(s, &z, 10); if (*z == ' ') z++; n.masks.back().objs.push_back({h, z}); } else if (l[0] == 'T' && !n.masks.empty()) { if (*s == ' ') s++; n.masks.back().mtls.push_back(s); }
      else if (l[0] == 'M' && !n.layers.empty()) { char* z; for (;;) { uint64_t k = strtoull(s, &z, 10); if (z == s || !k) break; n.layers.back().has.push_back(k); s = z; } } }
    *this = n; return true; }
};
