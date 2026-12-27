// 호스트 장면: .sgs 바이트를 읽어 커널이 쓸 배열로 정리한다
#pragma once
#include "sg_kernel.h"
#include <vector>
#include <string>
#include <memory>
#include <unordered_map>
#include <functional>
// GPU 코드는 다섯 묶음만 만든다: 기본, 겹친 맵, 겹친 맵+SSS, 전부, 전부+GI 저장소+둥근 모서리+caustics. 설치할 때 모두 준비한다
inline int sgFeatTier(int f) { return f & (FT_GC | FT_ROUND | FT_CAUST) ? FT_UVR | FT_TREE | FT_AO | FT_SSS | FT_GC | FT_ROUND | FT_CAUST /* GI 저장소, 둥근 모서리, caustics를 쓰면 전부 든 묶음 */ : !f ? 0 : f & (FT_UVR | FT_AO) ? FT_UVR | FT_TREE | FT_AO | FT_SSS : f & FT_SSS ? FT_TREE | FT_SSS : FT_TREE; }
bool sgWarmGpu();
extern int sgForceFeat;   // 시험용: 장면이 쓰지 않아도 켤 기능
#include <atomic>
#include <thread>

void sgLog(const char* fmt, ...);
extern std::function<void(const char*)> g_logSink;

template <class F> void parallelFor(int n, int grain, F f) {
  int nt = (int)std::thread::hardware_concurrency(); if (nt < 1) nt = 4; if (n <= grain) { for (int i = 0; i < n; i++) f(i); return; }
  std::atomic<int> next{0}; std::vector<std::thread> th; auto w = [&] { for (;;) { int a = next.fetch_add(grain); if (a >= n) break; int b = a + grain < n ? a + grain : n; for (int i = a; i < b; i++) f(i); } };
  nt = std::min(nt, (n + grain - 1) / grain); for (int i = 1; i < nt; i++) th.emplace_back(w); w(); for (auto& t : th) t.join();
}

struct HMesh { SgMeshHeader h; std::vector<uint8_t> data; const float* P; const uint32_t *idx, *octN; const float *uv0, *uv1; const uint16_t* mat; std::vector<uint32_t> elem, poly; std::shared_ptr<void> gpu, cpu; };  // elem: 면이 속한 덩어리(필요할 때만 채움), poly: 면이 속한 폴리곤(3ds Max가 보낸 것)
struct HImage { SgImageHeader h; std::vector<uint8_t> px; std::shared_ptr<void> gpu; };
enum MaskFx { MFX_OBJECT = 1, MFX_SHADOW = 2, MFX_REFLECT = 4, MFX_REFRACT = 8 }; // 마스크에서 흰색으로 할 것
struct HMask { std::string name; int kind = 0; std::vector<int> ids; int fx = MFX_OBJECT; bool on = true; std::shared_ptr<std::vector<uint8_t>> img[3]; /* 계산해 둔 그림자·반사·굴절 */
  bool pending() const { if (on && !ids.empty()) for (int k = 0; k < 3; k++) if ((fx & (MFX_SHADOW << k)) && !img[k]) return true; return false; }
  bool sameWho(const HMask& o) const { return kind == o.kind && ids == o.ids; } };

struct SceneCache { std::unordered_map<uint64_t, std::shared_ptr<HMesh>> meshes; std::unordered_map<uint64_t, std::shared_ptr<HImage>> images; std::unordered_map<uint64_t, std::shared_ptr<HMesh>> disp, made; /* 변위를 준 메시, 잘라 만든 메시 */ };

// 렌더 크기(fw x fh)로 적힌 영역을 다른 크기(w x h)의 화소로. 계산, 그림 겹치기, 테두리가 모두 이 값을 쓴다
inline void regionPx(const int* R, int fw, int fh, int w, int h, int* o) { auto lo = [](int v, int f, int n) { return (int)((long long)std::max(0, std::min(v, f)) * n / std::max(1, f)); }; auto hi = [](int v, int f, int n) { return (int)(((long long)std::max(0, std::min(v, f)) * n + std::max(1, f) - 1) / std::max(1, f)); }; o[0] = lo(R[0], fw, w); o[1] = lo(R[1], fh, h); o[2] = hi(R[2], fw, w); o[3] = hi(R[3], fh, h); }
struct GroupInfo { uint64_t key = 0; std::string name; int count = 1, kind = 0, num = 0; float color[3] = {1, 1, 1}; bool hdr = false; };

struct HScene {
  SgSettings set; SgCamera cam; SgEnv env; SgPost post; bool hasPost = false, byPoly = false; // byPoly: 폴리곤 번호를 쓰는 맵이 있다
  std::vector<std::shared_ptr<HMesh>> meshes; std::vector<std::shared_ptr<HImage>> images;
  std::vector<SgInstance> insts; std::vector<int> matTable; std::vector<SgMaterial> mats; std::vector<SgTexNode> texs; std::vector<SgLight> lights; std::vector<SgClip> clips; std::vector<SgCutSeg> cutSegs; std::vector<SgDecal> decals; std::vector<uint32_t> nodeLists;
  std::vector<std::string> names; std::vector<HMask> masks; std::vector<GroupInfo> groups; std::string mixText; bool hasMix = false; std::vector<int> visMask;
  std::vector<KAlias> lightAlias, envAlias; std::vector<KLNode> lnodes; std::vector<uint32_t> lbits, lord; std::vector<float> lcdf, lpin; int ltDepth = 0; /* 조명 트리 */ std::vector<float4> envPx; int envW = 0, envH = 0; v3 bmin, bmax;
  std::vector<KCt> ctri; double cpArea = 0; bool wantCp = false;   // 빠른 caustics: 광자를 쏠 면(caustics를 켠 재질)과 그 넓이의 합. 렌더 설정에서 켜져 있고 그런 면이 있을 때만 wantCp
  KScene k{};                       // 포인터를 뺀 값들이 채워져 있다
  std::string error;
  bool load(const uint8_t* p, size_t n, SceneCache* cache);
  int region0[4] = {0, 0, 0, 0};     // 3ds Max가 보낸 영역(렌더 창의 영역과 구분)
  // 선택된 물체만 렌더: onlyOn이면 only(노드 번호)가 보이는 화소만 계산한다. also: 함께 다시 그릴 화소(그 물체가 앞 그림에서 있던 자리), 크기는 alsoW x alsoH
  bool onlyOn = false; std::vector<int> only; std::vector<uint8_t> also; int alsoW = 0, alsoH = 0;
  // 엔진이 채운다. area: 이번에 새로 그린 화소 1(비어 있으면 전체), cover: 선택된 물체가 화소를 덮은 비율, glass: 유리 너머로도 보인다. 크기는 출력 크기
  std::vector<uint8_t> area; std::vector<float> cover; bool glass = false;
  int live0[4] = {0, 0, 0, 0};       // 실시간 렌더가 낮춰 둔 설정의 원래 값: 가로, 세로, 슈퍼샘플링, 채널. 가로가 0이면 손대지 않았다. 이 장면으로 최종 렌더를 다시 할 때 되돌린다
  std::vector<int> matsOf(const std::vector<uint8_t>& hit) const; // 고른 인스턴스(1)의 면이 실제로 쓰는 재질 번호. 겹친 재질의 안쪽도 넣는다
  SceneCache* cache_ = nullptr; void carve(); /* carve.cpp */ void displace(int from = 0, float lift = 0, std::unordered_map<uint64_t, std::shared_ptr<HMesh>>* dk = nullptr); // from부터의 물체만. dk가 있으면 데칼: 밖으로만 솟고, 테두리는 붙어 있고, lift만큼 띄운다. 변위 맵이 있는 물체의 메시를 잘게 나눠 실제로 움직인다
  void finalize(); void capGroups(int n); // 그룹이 n개를 넘으면 나머지를 하나로 묶는다
  void k_dirty() { int q = set.superSample < 1 ? 1 : set.superSample; k.W = set.width * q; k.H = set.height * q; }
  std::string nameOf(int i) const { return i >= 0 && i < (int)names.size() ? names[i] : std::string(); }
};
void buildAlias(const std::vector<float>& w, std::vector<KAlias>& out);
// 물리 하늘: 대기 산란을 적분해 위도-경도 이미지와 태양 색을 만든다
void bakeSky(const SgEnv& e, int w, int h, std::vector<float4>& px, v3& sunE);
