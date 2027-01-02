#pragma once
#include "scene.h"
#include "mask_kernel.h"
enum Layer { LY_BEAUTY = 0, LY_ALBEDO = 15, LY_NORMAL = 16, LY_EXTRA = 17 };
struct Backend {
  virtual ~Backend() {}
  virtual bool load(HScene& s, std::string& err) = 0;           // 장면 올리기 + 필름 초기화
  virtual void resetFilm() = 0;
  virtual void pass(const std::vector<uint32_t>* tiles, int spp) = 0; // tiles: 8x8 타일 번호. null 이면 전체
  virtual void tileError(std::vector<float>& err) = 0;          // 타일별 상대 오차(표준오차/밝기)
  virtual bool fetch(int layer, std::vector<float4>& out) = 0;  // 합계값. 표본 수로 나누지 않음
  virtual bool fetchPlanes(std::vector<float>& out) = 0;  // 채널 합계 전부. 출력 해상도 x 채널 수(planes) x 3
  virtual bool fetchLight(int g, std::vector<float>& out) = 0;  // 조명 그룹 하나의 합계. 출력 해상도 x 3
  virtual void fetchCount(std::vector<uint32_t>& out) = 0;
  virtual void fetchIds(bool mtl, std::vector<uint2>& out) = 0; // 출력 화소당 idSlots(슈퍼샘플)칸: (id + 1, 표본 수)
  virtual void preview(std::vector<float4>& rgb, std::vector<float4>* alb, std::vector<float4>* nrm) = 0; // 출력 해상도로 평균
  // 마스크 레이어: 채널 최대 8개씩. 비트는 인스턴스와 재질이 든 레이어. 장면이 올라가 있어야 한다
  struct MaskJob { std::vector<uint32_t> inst, mtl; int n = 0, layer[MASK_CH] = {}, kind[MASK_CH] = {}, ss = 1, w = 0, h = 0; };
  virtual bool maskBegin(const MaskJob& j, std::string& err) = 0;
  virtual void maskPass(int s0, int spp) = 0;
  virtual void maskEnd(std::vector<float>* acc) = 0;             // [화소][채널][2]의 합계를 주고 메모리를 비운다
  virtual void updateCamera(HScene& s) = 0;
  virtual bool regain(HScene& s) = 0;                           // 조명별로 모은 합계에 새 믹스를 곱해 필름을 다시 만든다. 표본은 그대로 이어 쓴다. 조명별 합계가 없거나 슈퍼샘플이면 false
  virtual void gcSet(int which, std::vector<KGc>* tab) = 0;     // 표를 올린다(null이면 내린다). which 0 = GI 저장소, 1 = caustics 광자. 그 뒤 load나 updateCamera를 불러야 쓰인다
  virtual void gcGet(int which, std::vector<KGc>& tab) = 0;     // 모은 표를 내려받는다
  virtual bool gcNew(int which, size_t n) { return false; }       // 표를 장치 안에서 0으로 만든다. 정지 그림은 모은 장치에서 바로 쓰므로 128~256MB를 올리고 내려받지 않아도 된다. 못 하면 false
  virtual size_t gcUsed(int which) { return 0; }                  // gcNew로 만든 표에서 찬 칸 수(어림)
  virtual std::string name() = 0;
  virtual bool isGpu() = 0;
  virtual bool memInfo(size_t& free, size_t& total) { return false; }   // 그래픽카드 메모리(바이트). CPU는 false
  virtual std::string stat() { return {}; }                       // 점검용: 표본 하나에 광선을 몇 번 쐈는지(SKYGI_STAT)
  static const int TILE = 8;
};
std::unique_ptr<Backend> makeCpuBackend();
std::unique_ptr<Backend> makeGpuBackend(std::string& why);      // 실패하면 null 과 이유
HD bool layerOn(const SgSettings& s, int ly) {
  return ly == LY_BEAUTY || ly >= LY_ALBEDO;
}
// 채널마다 합계를 둘 자리. 몇 장이 필요한지 돌려준다
inline int planes(const SgSettings& s, int* at) {
  static const int b[PL_COUNT] = {SGE_DIFFDIR, SGE_DIFFGI, SGE_SPECULAR, SGE_REFLECT, SGE_REFRACT, SGE_TRANSL, SGE_SSS, SGE_EMIT, SGE_BACKGROUND, SGE_DIFCOLOR, SGE_SHADOW}; int n = 0;
  for (int i = 0; i < PL_COUNT; i++) at[i] = s.elements & b[i] || (i == PL_DIFCOLOR && s.elements & SGE_RAW) ? n++ : -1; return n;
}
inline int lgCount(const SgSettings& s) { return (s.elements & SGE_LIGHTMIX) && s.numGroups > 1 ? s.numGroups : 0; } // 그룹이 하나뿐이면 최종 그림이 곧 그 조명이다
#include "backend.h.inl"
