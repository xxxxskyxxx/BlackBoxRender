#pragma once
#include "backend.h"
#include "lightmix.h"
#include <mutex>
struct Image3 { int w = 0, h = 0; std::vector<float> d; bool empty() const { return d.empty(); } void init(int W, int H) { w = W; h = H; d.assign((size_t)W * H * 3, 0.f); } };
enum ElemKind { EK_LIGHT = 0, EK_DATA = 1, EK_RAW = 2 }; // LIGHT: 노출·톤 적용, DATA: 그대로 저장, RAW: 확산 빛을 확산 색으로 나눈 값(img는 비워 두고 볼 때 계산)
struct Element { std::string key, label; int kind; Image3 img, raw; }; // img 디노이즈한 값, raw 디노이즈 전(비어 있으면 img가 원본)
struct IdPix { uint32_t id[4]; float w[4]; };
struct MaskOut { std::string name; std::vector<float> a; bool user = false; };
struct RenderResult {
  static uint64_t nextId() { static std::atomic<uint64_t> n{0}; return ++n; }
  int w = 0, h = 0; Image3 beauty, noisy; std::vector<float> alpha; std::vector<Element> elems; std::vector<Image3> lights; /* 조명 그룹마다 한 장. 믹스를 곱하지 않은 값 */ std::vector<GroupInfo> groups; std::vector<v3> gain0; /* beauty와 채널에 이미 들어간 믹스 */ uint64_t uid = nextId(); Image3 auxA, auxN; int dnMode = 0; bool dnCh = false;
  std::vector<IdPix> obj, mtl; std::vector<std::pair<int, int>> objIds; // (노드ID+1, 이름 번호)
  std::vector<HMask> masks; std::vector<std::string> names; std::vector<int> mtlName;
  float exposureMul = 1; double seconds = 0; int spp = 0; float noise = 0; std::string device; bool cancelled = false;
};
struct RenderStatus { float progress; int spp; float noise; double seconds; const char* stage; };
struct RenderCallbacks {
  std::function<void(const RenderStatus&)> status;
  std::function<void(int w, int h, const std::vector<float4>&)> preview;
  std::function<void(float)> exposure; // 자동 노출이 정해지면 부른다
  std::function<std::vector<v3>(const std::vector<GroupInfo>&)> gains; // 조명 그룹별 밝기·색
  std::atomic<bool>* cancel = nullptr; std::atomic<bool>* finishNow = nullptr; std::atomic<bool>* abort = nullptr; // cancel: 사용자가 멈췄다(그때까지 계산한 것으로 최종 그림과 채널을 만든다). abort: 프로그램을 닫는 중이라 채널은 건너뛴다
  std::function<void(std::shared_ptr<RenderResult>)> liveResult; // 실시간 렌더: finishNow가 켜진 채 멈추면 그때까지 계산한 것을 디노이즈한 최종 그림을 넘긴다
  double previewInterval = .4; bool denoisePreview = true;
};
// 애니메이션용 GI 저장소: 여러 프레임에 걸쳐 모으고, 그 뒤의 렌더가 함께 쓴다. id가 바뀌면 새로 만든다
struct GiStore { std::vector<KGc> tab; float cell = 0; int id = 0, frames = 0; std::vector<KGc> cp; float cpCell = 0, cpScale = 0; /* caustics 광자: 애니메이션에서는 한 번 모아 모든 프레임이 함께 쓴다 */ };
struct Engine {
  GiStore gi, cst; /* cst: 한 장짜리 렌더의 caustics */ std::unique_ptr<Backend> gpu, cpu; SceneCache cache; std::mutex mtx, pmtx; std::string gpuWhy;
  Backend* pick(int device, std::string& note);
  bool render(HScene& s, const RenderCallbacks& cb, RenderResult& r, std::string& err);
  // 실시간 렌더: poll이 새 장면(2)이나 새 카메라(1), 새 조명 믹스(3)를 주면 바로 다시 시작하고, 아니면 계속 다듬는다. cancel이 켜질 때까지 돈다
  bool live(const std::function<int(std::shared_ptr<HScene>&, SgCamera&)>& poll, const RenderCallbacks& cb, const std::function<int()>& maxSide, std::string& err);
  // 마스크 레이어의 그림자·반사·굴절을 계산한다. 아직 없는 것만 하고, 다시 렌더하지 않는다. loaded: 방금 이 장면을 렌더했다
  bool masks(HScene& s, const RenderResult& r, std::vector<HMask>& m, const RenderCallbacks& cb, bool loaded, std::string& err);
  float autoExpose(Backend* b, HScene& s); void gpuLost(HScene& s);
  void finish(Backend* b, HScene& s, RenderResult& r, int spp, float noise, bool channels, double* tm); // 지금까지 렌더한 것으로 최종 그림(디노이즈, 채널)을 만든다
};
std::shared_ptr<RenderResult> refilter(const RenderResult& r, int mode, bool channels); // 다시 렌더하지 않고 디노이즈만 다시 적용
bool denoise(Image3& color, const Image3* alb, const Image3* nrm, bool hdr, bool gpu, std::string& err);

// 후처리: 선형 HDR → 화면용 0..1(sRGB 인코딩). plain 이면 노출·톤 곡선만 적용
struct Lut3 { int n = 0; std::vector<float> d, d1; float lo[3] = {0, 0, 0}, hi[3] = {1, 1, 1}; std::string path; bool load(const std::string& p); };
void fitSum(const std::vector<Image3*>& v, const Image3& sum);
void divColor(Image3& light, const Image3& color);       // 확산 빛 ÷ 확산 색
void elemView(const RenderResult& r, const Element& e, const SgPost& p, Image3& out, const Image3* lin = nullptr); // 화면과 PNG·PSD에 보이는 그대로. lin: 이미 계산한 값
void elemAll(const RenderResult& r, const SgPost& p, const Image3& final, std::vector<Image3>& out); // 저장할 채널 값. 빛 채널을 더하면 final이 된다
void elemImage(const RenderResult& r, const Element& e, const SgPost& p, Image3& out); // 디노이즈 세기를 반영한 채널
void lightImage(const RenderResult& r, size_t i, const SgPost& p, Image3& out);
void relight(const RenderResult& r, const SgPost& p, const std::vector<v3>& gain, Image3& out);  // 조명 믹스 적용. gain이 비면 렌더할 때의 값
void fitLights(RenderResult& r); // 조명 그림의 합이 최종 그림과 같도록 맞춘다
void postProcess(const Image3& in, const SgPost& p, float camExposure, const Lut3* lut, bool plain, Image3& out);

struct SaveOptions { bool png = true, psd = true, exr = false, bit16 = false, elements = true, mtlMasks = true, objMasks = false; int maxMasks = 48; std::wstring dir, base; std::shared_ptr<const std::vector<HMask>> user; /* 없으면 결과에 든 마스크 */ };
void maskImage(const RenderResult& r, const HMask& m, std::vector<float>& o); // 고른 것(물체·그림자·반사·굴절)을 합친 흑백 마스크
void makeMasks(const RenderResult& r, const SaveOptions& o, std::vector<MaskOut>& out);
void idColorImage(const std::vector<IdPix>& ids, int w, int h, Image3& out);
bool saveAll(const RenderResult& r, const SgPost& p, const std::vector<v3>& gain, const Lut3* lut, const SaveOptions& o, std::vector<std::wstring>& files, std::string& err);
bool savePsdRgba(const std::wstring& f, const std::vector<std::pair<std::string, const uint8_t*>>& layers, int w, int h, std::string& err); // 8비트 RGBA 레이어, 아래부터
std::wstring u2w(const std::string& s);
std::string w2u(const std::wstring& s);
