// SkyGI 3ds Max 플러그인 공통 선언
#pragma once
#include <max.h>
#include <maxversion.h>
#include "oldmax.h"
#include <iparamb2.h>
#include <iparamm2.h>
#include <ifnpub.h>
#include <stdmat.h>
#include <imtl.h>
#include <render.h>
#include <Rendering/Renderer.h>
#include <AssetManagement/AssetUser.h>
#include <genlight.h>
#include <gencam.h>
#include <notify.h>
#include <hold.h>
#include <string>
#include <vector>
#include <map>
#include <set>
#include <unordered_map>
#include <functional>
#include <memory>
#include "sgs_format.h"
#include "ipc.h"
#include "ui_gen.h"
#include <IMaterialBrowserEntryInfo.h>
#include <IMtlRender_Compatibility.h>
extern HINSTANCE hInstance;
#define SKYMTL_CID Class_ID(0x53674d01, 0x51ab1001)
#define SKYLIGHT_CID Class_ID(0x53674d02, 0x51ab1002)
#define SKYSUN_CID Class_ID(0x53674d03, 0x51ab1003)
#define SKYMASK_CID Class_ID(0x53674d04, 0x51ab1004)
#define SKYCLIP_CID Class_ID(0x53674d05, 0x51ab1005)
#define SKYPROXY_CID Class_ID(0x53674d07, 0x51ab1007)
#define SKYCAM_CID Class_ID(0x53674d08, 0x51ab1008)
#define SKYSCATTER_CID Class_ID(0x53674d09, 0x51ab1009)
#define SKYDECAL_CID Class_ID(0x53674d0b, 0x51ab100b)
#define SKYSWITCH_CID Class_ID(0x53674d11, 0x51ab1011)
#define SKYMATTE_CID Class_ID(0x53674d12, 0x51ab1012)
// 실제 모양이 있는 물체인가. SkyClip과 SkyDecal은 재질을 받으려고 지오메트리 종류일 뿐이라 뺀다(3ds Max는 지오메트리와 스플라인에만 재질을 붙인다)
inline bool geoObj(Object* o) { if (!o || o->SuperClassID() != GEOMOBJECT_CLASS_ID) return false; Class_ID c = o->ClassID(); return c != Class_ID(TARGET_CLASS_ID, 0) && c != SKYCLIP_CID && c != SKYDECAL_CID; }
std::vector<INode*> clipShapes(IParamBlock2* p, TimeValue t); void helperMtlFromNode(INode* n); void upgradeHelpers(); // nodes.cpp
#define SKYREND_CID Class_ID(0x53674d06, 0x51ab1006)
#define SKYAO_CID Class_ID(0x53674d21, 0x51ab1021)
#define SKYDIRT_CID Class_ID(0x53674d22, 0x51ab1022)
#define SKYCC_CID Class_ID(0x53674d23, 0x51ab1023)
#define SKYUVR_CID Class_ID(0x53674d24, 0x51ab1024)
#define SKYMULTI_CID Class_ID(0x53674d25, 0x51ab1025)
#define SKYTILE_CID Class_ID(0x53674d2a, 0x51ab102a)
#define SKYNOISE_CID Class_ID(0x53674d2b, 0x51ab102b)
#define SKYGRAD_CID Class_ID(0x53674d2c, 0x51ab102c)
#define SKYSMOKE_CID Class_ID(0x53674d2d, 0x51ab102d)
#define SKYMIX_CID Class_ID(0x53674d2e, 0x51ab102e)
#define SKYBMP_CID Class_ID(0x53674d26, 0x51ab1026)
enum { SKY_SLOTS = 10 };
// 재질/맵 브라우저에서 SkyGI 묶음으로 보이고, SkyGI가 렌더러일 때만 나오게 한다
struct SkyEntry : IMaterialBrowserEntryInfo { ClassDesc* d = nullptr; const MCHAR* cat = nullptr; const MCHAR* GetEntryName() const override { return d->ClassName(); } const MCHAR* GetEntryCategory() const override { return cat; } Bitmap* GetEntryThumbnail() const override { return nullptr; } };
struct SkyCompat : IMtlRender_Compatibility_MtlBase { bool IsCompatibleWithRenderer(ClassDesc& r) override { return r.ClassID() == SKYREND_CID; } };
extern bool g_started; void vfbSync(bool fresh); void vfbHide(Bitmap* bm); // renderer.cpp: SkyGI를 쓰는 동안 3ds Max 렌더 창을 끈다
ClassDesc2* descSkyTex(int i);                          // maps.cpp: 스마트 맵 열 가지
ClassDesc2* descSkyBmp();                               // bmpmap.cpp: BlackBoxBitmap
ClassDesc2 *descSkySwitch(), *descSkyMatte();            // mtl2.cpp: 광선별 재질, Matte
int loadPbr(Mtl* m, const std::wstring& path, bool hold = true); // maps.cpp: 파일 하나로 PBR 묶음을 찾아 넣는다. 넣은 맵 수
void setTiling(Mtl* m); void setTilingWith(Mtl* m, int id, float v); void mapsTiling(Mtl* m, float v[3], bool ok[3]); void takeTiling(Mtl* m); Texmap* bbProc(Texmap* m, TimeValue t); /* sceneconv.cpp: 3ds Max의 Noise, Smoke, Gradient, Gradient Ramp, Mix, Composite, RGB Multiply와 같은 우리 맵. 똑같이 옮길 수 없으면 nullptr */ Texmap* bmpTex(const std::wstring& f, bool data); bool quickMap(Mtl* m, int kind); // kind 0 AO, 1 때, 2 닳은 모서리, 3 색 보정
bool pickImages(HWND h, const wchar_t* title, std::vector<std::wstring>& out, bool multi, const wchar_t* dir = nullptr);
bool pickFiles(HWND owner, const wchar_t* title, const wchar_t* filter, std::vector<std::wstring>& out, bool multi = false, const wchar_t* dir = nullptr);   // filedlg.cpp: 북마크가 달린 파일 선택 창. filter는 "이름\0*.a;*.b\0...\0"(영어), dir은 처음 열 폴더
void fileBtn(HWND h, int id, const std::wstring& path);   // uilang.cpp: 파일 단추에 파일 이름을 적는다(3ds Max는 스스로 적지 않는다). 풍선말은 전체 경로
ClassDesc2 *descSkyMtl(), *descSkyLight(), *descSkySun(), *descSkyMask(), *descSkyClip(), *descSkyRend(), *descSkyProxy(), *descSkyCam(), *descSkyScatter(), *descSkyDecal(), *descSkyClipOld(), *descSkyDecalOld();
using wstr = std::wstring;
std::string toU8(const wstr& s);
void logMsg(const wchar_t* f, ...); void camRefresh(INode* n); /* 뷰에 보이는 카메라 자세를 다시 계산하게 한다 */

// ---- 재질을 어느 렌더러에서 왔든 같은 모양으로 담는 그릇. 맵은 3ds Max 맵 그대로 둔다
struct XP { float v[3] = {0, 0, 0}; Texmap* t = nullptr; float amt = 1; bool inv = false; XP() {} XP(float a) { v[0] = v[1] = v[2] = a; } XP(const Color& c) { v[0] = c.r; v[1] = c.g; v[2] = c.b; } float mx() const { return std::max(v[0], std::max(v[1], v[2])); } };
struct XMtl {
  float ior = 1.5f, coatIor = 1.5f; XP base{.5f}, metal{0}, rough{.5f}, spec{1}, trans{0}, transColor{1}; Color absorb{1, 1, 1}; float absorbDist = 0;
  XP transl{0}, translColor{.5f}, coat{0}, coatRough{.05f}, sheen{0}; float sheenRough = .5f; Color edge{1, 1, 1}; XP aniso{0}, anisoRot{0}, emission{0}; float emissionMul = 1; XP opacity{1};
  Texmap *bump = nullptr, *normal = nullptr, *disp = nullptr; float bumpAmt = 1, normalAmt = 1, dispAmt = 5, dispMid = .5f; float dispSize = 0, dispShape = 5, dispFine = 1, dispLine = 0, dispSharp = 0, dispLow = 0, dispHigh = 1; bool dispOn = true; bool bumpRel = false; /* 높이가 mm가 아니라 텍스처 한 장 크기의 몇 배인지 */ bool flipG = false, flipR = false, thin = false, caustics = false; int group = 0; float roundR = 0; int roundMode = 0; /* 둥근 모서리: 반지름(장면 단위), 0 같은 물체만 1 같은 재질끼리도 */
  float giGen = 1, giRecv = 1, giBleed = 1; XP sss{0}; float sssR = 0; Color sssC{1.f, .35f, .2f}; // 표면 아래 산란, 반경 mm
  struct Vary { int by = -1; float u = 0, v = 0, rot = 0, size = 0, blend = .2f, hue = 0, sat = 0, bri = 0, gam = 0; bool r90 = false, tri = false; int seed = 1; float triSize = 100; } vary;
  struct Lay { Mtl* m; XP w; }; std::vector<Lay> lay; Mtl* under = nullptr;   // under 가 있으면 이 재질 대신 그 재질을 쓴다(감싸는 재질)
  int kind = 0; Mtl* sw[4] = {}; float shadow = 1; // kind 1 광선별 재질(sw: 카메라, GI·그림자, 반사, 굴절), 2 Matte(base 색, shadow 그림자 세기)
};
enum MtlKind { MK_UNKNOWN, MK_SKY, MK_MULTI, MK_WRAP, MK_CORONA, MK_VRAY, MK_STD };
MtlKind readMtl(Mtl* m, TimeValue t, XMtl& x);        // 재질 해석(convert.cpp)
Mtl* unwrapMtl(Mtl* m, TimeValue t);                  // 감싸는 재질을 벗긴다
void readSky(IParamBlock2* pb, TimeValue t, XMtl& x); // material.cpp
void writeSky(const XMtl& x, IParamBlock2* pb);
int presetCount(); const wchar_t* presetName(int i); void presetApply(int i, XMtl& x);
int dispView(Mtl* m); Object* viewFree(INode* n, TimeValue t, Object* ob); // pbr.cpp: 변위를 뷰포트에서 보기
Color kelvinColor(float k);
// 3ds Max 2025부터는 재질과 조명의 색이 렌더 색공간(보통 ACEScg)으로 저장된다. 엔진은 선형 sRGB로 계산하므로 장면을 내보내는 동안만 바꿔 읽는다.
// 재질·조명 변환처럼 3ds Max 안에서 색을 옮길 때는 바꾸지 않는다
struct EngCol { EngCol(); ~EngCol(); }; // 장면을 내보내는 동안 살아 있게 둔다
std::function<void(BMM_Color_fl*, int)> engFile(Bitmap* b, bool hdr); Color engCol(Color c); Color kelCol(float k); // kelCol: 색온도를 지금 읽는 쪽의 색공간으로

// 여러 ParamBlock2를 이름 또는 번호로 읽는 도우미. 원래 플러그인이 없는 '빠진 클래스'도 번호로 읽는다
struct Props {
  struct E { IParamBlock2* pb; ParamID id; int type; }; std::unordered_map<wstr, E> byName; std::unordered_map<int, E> byId; TimeValue t; bool missing = false; wstr cls;
  Props(ReferenceTarget* r, TimeValue t, bool names = true);
  const E* find(const wchar_t* n) const; const E* find(int id) const;
  template <class K> bool has(K k) const { return find(k) != nullptr; }
  float f(const E* e, float d) const; Color c(const E* e, Color d) const; Texmap* tex(const E* e) const; ReferenceTarget* ref(const E* e, int i = 0) const; int count(const E* e) const; float fAt(const E* e, int i, float d) const; wstr s(const E* e) const;
  template <class K> float F(K k, float d = 0) const { return f(find(k), d); }
  template <class K> float Deg(K k) const { auto e = find(k); return f(e, 0) * (e && base_type((ParamType2)e->type) == TYPE_ANGLE ? 57.29578f : 1.f); } // 각도 형식은 라디안으로 저장돼 있다
  template <class K> int I(K k, int d = 0) const { return (int)floorf(f(find(k), (float)d) + .5f); }
  template <class K> Color C(K k, Color d = Color(0, 0, 0)) const { return c(find(k), d); }
  template <class K> Point3 P3(K k) const { auto e = find(k); Point3 v(0, 0, 0); int y = e ? (int)base_type((ParamType2)e->type) : 0; if (y == TYPE_POINT3 || y == TYPE_RGBA) { Interval iv = FOREVER; e->pb->GetValue(e->id, t, v, iv); } return v; }
  template <class K> Texmap* T(K k) const { return tex(find(k)); }
  template <class K> Mtl* M(K k) const { auto r = ref(find(k)); return r && r->SuperClassID() == MATERIAL_CLASS_ID ? (Mtl*)r : nullptr; }
  template <class K> wstr S(K k) const { return s(find(k)); }
};
enum CorTex { CT_NONE, CT_BITMAP, CT_CC, CT_NORMAL, CT_COLOR, CT_MIX, CT_AO, CT_TRI, CT_RAND, CT_MULTI, CT_TILE, CT_WIRE, CT_SKY };
struct CorEnv { bool scene = false /* Corona 장면 */, own = false /* 렌더 설정의 맵을 쓴다 */, many = false, extra = false; Texmap* map = nullptr; Color color{1, 1, 1}; };
bool coronaEnv(TimeValue t, CorEnv& e); // Corona 렌더 설정의 Scene Environment. 렌더러를 이미 바꿨으면 바꾸기 직전에 기억해 둔 것
void coronaKeep(bool on); void coronaUsed(); Texmap* coronaOr(Texmap* maxEnv, TimeValue t); // 렌더러가 바뀌기 직전에 기억하기(false: 잊기), 돔으로 옮겼음을 표시, 아직 옮기지 않은 환경
CorTex coronaTex(const Props& p);
enum CorObj { CO_NONE, CO_LIGHT, CO_SUN, CO_PROXY, CO_DECAL, CO_CAMERA };
CorObj coronaObj(const Props& p, SClass_ID sc);
bool isCorona(const Props& p);
Texmap* stripNormal(Texmap* t, TimeValue tm, float& amt, bool& flipR, bool& flipG, Texmap*& bump, float& bumpAmt); // 법선 맵을 감싼 맵이면 안쪽 맵을 돌려준다
struct MeshData { std::vector<float> P, N, uv[2]; std::vector<uint32_t> idx, nidx; std::vector<uint16_t> mat; }; // N: 법선 목록(nidx가 가리킴), uv: 면마다 6개
bool loadCgeo(const wstr& path, MeshData& out, wstr& err);
// ---- 조명을 같은 모양으로 담는 그릇. L은 W/(sr·m²)이고 밝기(루멘 등)는 683으로 나눠 맞춘다
enum XShape { XS_RECT, XS_DISK, XS_SPHERE, XS_DOME, XS_SUN, XS_CYL, XS_SPLINE };
struct SplLine { std::vector<Point3> p; bool closed = false; }; void splineLines(INode* n, TimeValue t, std::vector<SplLine>& out); // 스플라인을 월드 좌표의 꺾은선으로(convert.cpp)
struct XLight { float texTurn = 1; /* 돔의 맵이 조명을 따라 도는 방향. V-Ray 돔(Lock texture to icon)은 반대로 돈다 */
  bool on = true, twoSided = false, visible = true, visRefl = true, visRefr = true, hideSpec = false /* 반사·굴절에서 숨기면 하이라이트도 없앤다 */, portal = false, raySun = false; int shape = XS_RECT, group = 0; float w = 100, h = 100; Color L{1, 1, 1}; float directional = 0, cone = 180, penumbra = 0; Texmap* tex = nullptr; wstr ies; float iesMul = 1; INode* mesh = nullptr; Object* meshObj = nullptr; std::vector<INode*> nodes, splines; bool keepMtl = false, caps = true; /* caps: 열린 스플라인 조명의 양끝도 빛난다 */ float meshA = 0;
  Point3 sunDir{0, 0, 1}; Color sunTint{1, 1, 1}, haze{0, 0, 0}, ground{.25f, .25f, .25f}; float sunMul = 1, sunSize = 1, skyMul = 1, turbidity = 2.5f; bool skyOn = false, sunVisible = true, skyVisible = true; int sunGroup = 0, skyGroup = 1; wstr hdri; Texmap *hdriMap = nullptr, *bgMap = nullptr; float hdriRot = 0; int hdriSun = 0; float hdEv = 0, hdGamma = 1, hdHue = 0, hdSat = 1, hdBlur = 0; Color hdTint{1, 1, 1}; int skyModel = -1; float srcMul = -1; /* V-Ray 해의 원래 값 */ int bgMode = 0; Color bgCol{0, 0, 0}; wstr bgHdri; float bgRot = 0, bgEv = 0; };
struct HdriInfo { bool ok = false, sun = false; wstr path; Point3 dir{0, 0, 1}; float cut = 1.5f; }; // dir: 회전하기 전 해의 방향, cut: 해와 눈부심의 반지름(도)
const HdriInfo& hdriInfo(const wstr& file); wstr hdriFile(Texmap* m, TimeValue t, float* rot = nullptr); /* 맵 안의 360° 그림 파일과 회전(도) */ void hdriSunAngles(const HdriInfo& i, float rot, float& az, float& el);
enum LightKind { LK_NONE, LK_SKY, LK_SKYSUN, LK_CORONA, LK_VRAY, LK_STD };
LightKind readLight(INode* n, TimeValue t, XLight& x); float vraySky(Texmap* m, const XLight* sun, TimeValue t, Color& haze);
struct IesData { int w = 0, h = 0; std::vector<float> px; float peak = 0, lumens = 1, lamp = 1; /* 파일의 총 광속과 등의 광속 */ }; bool loadIes(const wstr& path, IesData& d);  // px: 1로 맞춘 세기, peak: cd
wstr stockDir(const wchar_t* name); /* 함께 설치된 기본 자료 폴더 */ float mmPerUnit(); wstr findFile(const wstr& p); bool grayFile(const wstr& full); /* 한 채널(흑백) 그림인지 */ wstr saveBBScene(const wstr& file, bool ask); wstr openBBScene(const wstr& file, bool ask); /* scenefile.cpp: 그림 파일까지 담는 장면 파일(.bbscene) */ bool rendExtra(ReferenceTarget* r, std::vector<BYTE>& post, std::vector<BYTE>& mix, bool set); bool scatExtra(ReferenceTarget* r, std::vector<float>& b, bool set); namespace prog { void begin(int total); void stage(const wchar_t* name, int count); void tick(int k = 1); void end(); } /* 변환 진행 표시(마우스 옆의 작은 창) */ bool alphaFile(const wstr& full); /* 투명한 곳이 실제로 있는 그림인지 */

// ---- 장면 내보내기
#include "../core/split.h"
#include <memory>
struct LiveCache { struct M { std::vector<SgMeshHeader> h; std::vector<Matrix3> tm; std::vector<char> hasTm; }; std::map<std::pair<void*, int>, M> m; void drop(INode* n); }; // 실시간 렌더: 바뀌지 않은 물체의 메시는 다시 읽지 않는다
struct ExportOpts {
  INode* root = nullptr; INode* view = nullptr; ViewParams vp; bool hasVp = false; int w = 0, h = 0; float aspect = 1; TimeValue t = 0; bool mtlEdit = false, selectedOnly = false, hidden = false, interactive = false; IParamBlock2* pb = nullptr; Texmap* envMap = nullptr; Color bg{0, 0, 0}; DefaultLight* dl = nullptr; int ndl = 0; int region[4] = {0, 0, 0, 0}; float fixedExposure = 0; bool blow = false; Point2 blowC{0, 0}, blowF{1, 1}; const SgPost* post = nullptr; const std::string* mix = nullptr; bool full = false; std::function<bool(const wchar_t*, float)> tell; LiveCache* live = nullptr; int giMode = 0, giId = 0, giSpp = 0; /* 애니메이션용 GI: 1 계산만, 2 계산해 둔 것을 쓴다 */
};
struct ExportStats { int nodes = 0, meshes = 0, tris = 0, mtls = 0, images = 0, lights = 0; std::vector<wstr> notes; bool defLight = false; };
struct SharedScene { HANDLE h = nullptr; void* p = nullptr; uint64_t size = 0; wstr name; ~SharedScene(); };
bool exportScene(const ExportOpts& o, SharedScene& out, ExportStats& st, wstr& err);
bool exportCamera(const ExportOpts& o, bool defLight, SgCamera& c);
void exportReset();                                   // 엔진이 새로 떴거나 캐시가 어긋났을 때
wstr dropTest(Texmap* m, const wstr& slot, bool go); void mtlDrag(HWND h, IParamBlock2* p, int id); /* 패널의 재질 단추를 재질 편집기로 끌 수 있게 한다 */ void mtlToEditor(Mtl* m); wstr mtlDragTest(ReferenceTarget* r, bool go); int convertMaterials(bool selectedOnly); int convertLights(); wstr convertProxies(bool selectedOnly, const wstr& folder); wstr proxyFolder(); wstr vrayLeft(); int convertCameras(bool selectedOnly); int convertForest(bool selectedOnly, bool fromSettings); int convertChaos(bool selectedOnly); int convertClips(bool selectedOnly); void forestOnOpen(); /* Forest Pack이 없는 3ds Max에서 연 장면 */ wstr convertScene(bool selectedOnly, bool ask); void menuInit(bool on); void menuStart(); Texmap* bmpTex(const wstr& file, bool data);
struct CamRead { SgCamera c{}; float ev = -100, iso = 100, N = 8, shutter = 100, focal = 0; bool missing = false, corona = false, animated = false; }; bool readAnyCam(INode* n, TimeValue t, CamRead& r); // 어떤 카메라든 렌더할 때 읽는 그대로. focal: mm, 모르면 0
// V-Ray·Corona 데칼을 읽은 값. BlackBoxDecal의 상자는 가운데가 기준이라, 원래 상자의 가운데가 물체 Z축에서 얼마나 떨어져 있는지(zc)를 함께 준다
struct XDecal { bool ok = false, missing = false, on = true, both = false, exclude = false; float w = 0, h = 0, depth = 0, zc = 0, bend = 0 /* 도 */, angle = 90; int axis = 0, order = 1; Texmap* mask = nullptr; std::vector<INode*> nodes; std::vector<wstr> notes; };
enum DecalKind { DK_NONE, DK_VRAY, DK_CORONA }; DecalKind decalKind(Object* base, TimeValue t); DecalKind readDecal(INode* n, TimeValue t, XDecal& x); wstr runMxs(const wstr& script); // readDecal: ok가 false면 값을 읽지 못한 것이다(missing: 플러그인이 없어서)
// V-Ray 프록시를 .skyproxy 로 저장하고 바꿔 끼운다. 결과를 글로 돌려준다
bool findEngine(wstr& path);

// ---- 엔진과 통신
struct Job { // 뒤에서 도는 요청 하나
  IpcMsg last{}; std::vector<float> px; int w = 0, h = 0; bool ok = false, needData = false, cancelled = false; wstr err; volatile bool done = false; HANDLE th = nullptr; CRITICAL_SECTION cs; IpcReq req{}; Job() { InitializeCriticalSection(&cs); } ~Job();
  void start(uint32_t cmd, const SharedScene* sc, uint32_t flags); IpcMsg status(); void wait();
};
bool engineStart(wstr& err); bool engineSimple(uint32_t cmd, IpcMsg* out = nullptr, int waitMs = 2000, uint64_t size = 0, const wchar_t* map = nullptr); bool engineAlive(); bool engineNote(const wchar_t* s, float f); bool engineMix(std::string& out); bool engineSetMix(const std::string& t); bool engineSetPost(const SgPost& p); void rendMix(bool clear); /* 장면의 조명 믹스와 보정값을 렌더 창에 보낸다. clear면 비운다 */ void engineQuit();
bool runJobUI(Job& j, const std::function<bool(const IpcMsg&)>& tick);  // 메시지를 돌리며 기다린다. tick이 false면 취소
void showRenderWindow();
extern bool g_engineFresh;
// ---- 실시간 렌더(live.cpp)
void runScript(const wchar_t* s); wstr renderAnimation(); extern int g_renderWant; bool liveStart(const ExportOpts& o, Renderer* r, const std::function<bool(const wchar_t*, float)>& tell, wstr& err); void liveStop(bool tell); bool liveOn(); bool nodeMarked(ULONG nodeHandle); void markClear(); /* 렌더 창에서 고른 조명 레이어의 조명 */ bool inSkyRender(); void selSync(); /* 렌더 창이 부탁했으면 지금 선택을 알려 준다 */ void renderFromWindow(bool live); HWND ctlWindow(); void ctlFresh(); void ctlClose();
// ---- SkyCamera(camera.cpp), SkyScatter(scatter.cpp)
struct CamView { Matrix3 M; bool ortho = false; float tanX = .5f, sx = 0, sy = 0, focus = 100, lens = 0, rot = 0, ev = -100, nearC = 0, farC = 0; int blades = 0; }; // M: 위치와 방향(직교 단위 벡터), tanX: 직교면 가로 절반 크기, sx, sy: 가로 절반을 1로 본 이동
void camStraight(CamView& c, Point3 ex, Point3 ey); // 화면의 가로·세로 축을 ex, ey로 세우고 그만큼 화면을 밀어 보이는 범위를 지킨다
bool readSkyCam(INode* n, TimeValue t, CamView& c); INode* skyCamFromView(); bool camCommandByName(INode* n, const wchar_t* s); bool lightCommand(INode* n, const wchar_t* c, INode* o, const Point3* p); int scatBake(INode* n); void camInit(); void camQuit();
struct ScatItem { int src; Matrix3 tm; }; struct ScatSet { std::shared_ptr<cutg::Shape2> cut; /* 이 경계 밖은 잘라 낸다 */ std::vector<ScatItem> items; std::vector<INode*> src; std::vector<Matrix3> inv; wstr note; std::vector<std::shared_ptr<Mesh>> mesh; /* 털과 풀: src[i]가 비어 있으면 스캐터가 만든 mesh[i]를 놓는다 */ Mtl* mtl = nullptr; /* 그 재질. 없으면 wire 색 */ DWORD wire = 0; }; // 원본 i의 노드 변환에 inv[i] * tm을 곱하면 놓인 자리가 된다
const ScatSet& scatterOf(INode* n, TimeValue t); void scatPlaced(Object* o, std::vector<ScatItem>& v); /* 다른 플러그인이 놓은 자리를 넣는다(v는 비워진다) */ void scatParts(INode* head, TimeValue t, std::vector<INode*>& out); void scatLights(INode* head, std::vector<INode*>& out); // 그룹이나 딸린 물체까지 모은다
// ---- 화면 글(uilang.cpp): 코드에는 영어로 적고 보여 줄 때 바꾼다
#include "../core/lang.h"
void langDlg(HWND h, IParamMap2* m); void langReady(); void langSet(bool ko, bool tellEngine); bool viewClick(IPoint2 at); INode* decalAt(IPoint2 a, IPoint2 b); void uiItem(HWND h, int id, const wchar_t* en); int uiMsg(HWND h, const wchar_t* s, const wchar_t* t, UINT f); const wchar_t* TW(const wchar_t* s);
void uiRows(HWND h, IParamMap2* m, const std::vector<int>& hide); void uiRoll(HWND h, IParamMap2* m, bool show); // 지금 쓰지 않는 줄과 묶음을 감추고 빈자리를 메운다
class LangProc : public ParamMap2UserDlgProc { public: void DeleteThis() override {} virtual INT_PTR Dlg(TimeValue, IParamMap2*, HWND, UINT, WPARAM, LPARAM) { return FALSE; }
  INT_PTR DlgProc(TimeValue t, IParamMap2* m, HWND h, UINT msg, WPARAM w, LPARAM l) override { INT_PTR r = Dlg(t, m, h, msg, w, l); if (msg == WM_INITDIALOG) langDlg(h, m); return r; } };
extern LangProc koProc;
#define MessageBoxW uiMsg
#define SetDlgItemTextW uiItem
