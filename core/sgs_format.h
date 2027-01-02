// SkyGI 장면 형식(.sgs). 플러그인과 엔진이 함께 쓰는 POD 구조체 모음.
// 파일/공유메모리 = SgFileHeader + 청크 반복 [SgChunk][payload(8바이트 정렬)]
#pragma once
#include <cstdint>

#define SGS_MAGIC 0x31534753u  // "SGS1"
#define SGS_VERSION 15u
#define SG_MAXG 64           // 조명 그룹 최대 수

struct SgFileHeader { uint32_t magic, version; uint64_t totalSize; };
struct SgChunk { uint32_t type, count; uint64_t size; };

enum SgChunkType : uint32_t {
  SGC_SETTINGS = 1, SGC_CAMERA, SGC_ENV, SGC_MESH, SGC_INSTANCES, SGC_MATTABLE,
  SGC_MATERIALS, SGC_TEXNODES, SGC_IMAGE, SGC_LIGHTS, SGC_NAMES, SGC_MASKS, SGC_CLIPS, SGC_POST, SGC_GROUPS, SGC_LIGHTMIX, SGC_CUTS, SGC_DECALS, SGC_NODELISTS, SGC_GROUPINFO
};

// ---------- 텍스처 ----------
enum SgTexType : int32_t { SGT_IMAGE = 0, SGT_FALLOFF = 1, SGT_MIX = 2, SGT_NOISE = 3, SGT_CONST = 4, SGT_AO = 5, SGT_CC = 6, SGT_MULTI = 7, SGT_UVRAND = 8, SGT_LAYERS = 9 };
// AO:     texA/colA 가려진 곳, texB/colB 나머지, texM 반경 배율, scale 반경, power 감쇠, amount 세기, ior 퍼짐, image 광선 수, mode 0 구석 1 모서리 2 둘 다, m0..2 쏠림 방향, m3 얼룩 양, m4 얼룩 크기
// CC:     texA/colA 입력, mul 물들임, colB 색상(바퀴)·채도·대비, scale 밝기, power 감마, amount 섞는 양
// MULTI:  texA 첫 항목 노드, image 항목 수, mode 기준, m 칸 나누기, ior 줄마다 밀기, colB 색상·채도·밝기 폭, power 감마 폭, scale 씨앗
// LAYERS: texA 첫 층 노드, image 층 수(0번이 맨 아래), mul·add 마지막 곱하기·더하기, texB 범프 간격을 정하는 잎(엔진이 채운다). 층 노드(CONST): texA/colA 맵·색, texM 마스크, amount 세기, mode 섞는 방식
// UVRAND: 그림·노이즈 노드의 texM이 가리킨다. mode 기준, colA U폭·V폭·회전(바퀴), colB 최소 크기·최대 크기·이음매, m0 U뒤집기 m1 V뒤집기 m2 90도 단위, scale 씨앗
enum SgRandBy : int32_t { SGR_OBJECT = 0, SGR_ELEMENT = 1, SGR_MTLID = 2, SGR_TILE = 3, SGR_POLY = 4, SGR_STOCH = 5 /* 자동 타일: 세모 격자의 조각을 섞는다 */ }; // SGR_POLY: 3ds Max의 폴리곤(숨은 모서리로 이어진 삼각형들)
enum SgTexFlags : int32_t {
  SGTF_CLAMP_U = 1, SGTF_CLAMP_V = 2, SGTF_MIRROR_U = 4, SGTF_MIRROR_V = 8, SGTF_TRIPLANAR = 16,
  SGTF_INVERT = 32, SGTF_UV1 = 64, SGTF_SWAP = 128,
  SGTF_NORMAL = 256, SGTF_NFLIP = 512, SGTF_DATA = 1024, SGTF_SEQ = 2048, SGTF_SAMEOBJ = 4096  // 법선 맵, 초록 뒤집힘, 색이 아닌 값, 차례대로, 같은 물체만
};
enum SgMixMode : int32_t { SGM_MIX = 0, SGM_MULTIPLY = 1, SGM_ADD = 2, SGM_SCREEN = 3, SGM_OVERLAY = 4, SGM_SUBTRACT, SGM_DIFFERENCE, SGM_DARKEN, SGM_LIGHTEN, SGM_AVERAGE, SGM_COLORBURN, SGM_LINEARBURN, SGM_COLORDODGE, SGM_SOFTLIGHT, SGM_HARDLIGHT, SGM_EXCLUSION };
struct SgTexNode {
  int32_t type, image, flags, channel;   // channel: -1 RGB, 0..3 = R,G,B,A, 4 = 휘도
  float   m[6];                          // uv' = (m0*u+m1*v+m2, m3*u+m4*v+m5)
  float   mul[3], add[3];
  int32_t texA, texB, texM, mode;        // FALLOFF: mode 0 = 정면/측면, 1 = 프레넬
  float   colA[3], colB[3];
  float   amount, ior, scale, power;      // scale = 노이즈/트라이플래너 크기(장면 단위). NOISE: mode 0 예전 무늬, 1~3 3ds Max의 Noise, 4 Smoke와 같은 무늬(값은 m, 좌표 행렬은 texA의 CONST 노드)
};
struct SgParam { float v[3]; int32_t tex; float amt; };

// ---------- 재질 ----------
enum SgMatFlags : int32_t { SGMF_THIN = 1, SGMF_CAUSTICS = 2, SGMF_NORMAL_FLIP_G = 4, SGMF_TRANSPARENT = 8, SGMF_EMISSIVE = 16, SGMF_NORMAL_FLIP_R = 32, SGMF_BUMP_REL = 64,
  SGMF_MATTE = 128,    // 카메라에는 뒤의 배경에 그림자만 얹어 보인다(뒤의 물체는 가린다). 다른 광선에는 base 색의 확산 면. sheenRough = 그림자 세기
  SGMF_SWITCH = 256 }; // 광선마다 다른 재질: blendMat[0] 카메라, [1] GI·그림자, [2] 반사, [3] 굴절(-1이면 카메라 재질). blendN은 0
struct SgMaterial {
  int32_t flags, group, name;
  float   ior, coatIor;
  SgParam base, metal, rough, spec;
  SgParam trans, transColor;
  float   absorbColor[3], absorbDist;    // absorbDist <= 0 이면 흡수 없음
  SgParam transl, translColor;
  SgParam coat, coatRough;
  SgParam sheen; float sheenRough; float edge[3];
  SgParam aniso, anisoRot;
  SgParam emission; float emissionMul;
  SgParam opacity;
  int32_t bumpTex; float bumpAmt; int32_t normalTex; float normalAmt;
  int32_t blendN; int32_t blendMat[4]; SgParam blendMask[4];
  SgParam sss; float sssRadius; float sssColor[3]; int32_t aoTex[4]; int32_t dispTex; float dispAmt, dispMid;  // 표면 아래 산란(반경은 장면 단위). aoTex는 엔진이 채운다
  float giGen, giRecv;                   // 주변에 주는 GI, 주변에서 받는 GI의 배수(1 = 실제와 같다)
  float giBleed;                         // 색 번짐: 이 재질에서 튄 빛에 남길 색의 양(1 = 장면 설정 그대로, 0 = 회색 빛만 튄다)
  float roundR; int32_t roundMode;       // 둥근 모서리: 반지름(장면 단위, 0 = 끔). roundMode 0 = 같은 물체의 모서리만, 1 = 같은 재질을 쓰는 다른 물체와 만나는 자리도
  float dispSize, dispShape;             // 변위: 가장 작은 삼각형 변의 길이(mm, 0 = 자동), 잔무늬와 선 선명도가 둘레를 보는 거리(mm)
  float dispFine, dispLine, dispSharp;   // 잔무늬의 배수(1 = 그대로), 어두운 선을 넓히는 폭(mm, 음수 = 좁힘), 선 경계를 세우는 정도(0~1)
  float dispLow, dispHigh;               // 맵의 이 밝기 구간만 0~1로 펴서 쓴다(0, 1 = 그대로)
};

// ---------- 지오메트리 ----------
// 뒤따르는 배열: float P[3*nVerts]; uint32 idx[3*nTris]; uint32 octN[3*nTris];
//              float uv0[6*nTris](flags&1); float uv1[6*nTris](flags&2); uint16 matId[nTris]
struct SgMeshHeader { uint64_t hash; uint32_t nVerts, nTris, flags, dataFollows; }; // flags: 1 uv0, 2 uv1, 4 재질 번호 뒤에 삼각형마다 폴리곤 번호(uint32, 줄 맞춤 없음)
enum SgVis : int32_t { SGV_CAMERA = 1, SGV_REFLECT = 2, SGV_GI = 4, SGV_SHADOW = 8, SGV_CLIPPABLE = 16,
  SGV_REFRDIFF = 32,             // 굴절에서 보이는지가 반사와 반대(없으면 반사와 같다)
  SGV_NOREFL = 64, SGV_NOREFR = 128,
  SGV_DECAL = 256 };            // 데칼 조각: 뒤에서 오는 광선은 지나간다. // 빛 내는 물체: 반사 재질의 하이라이트, 굴절 재질에 비친 빛까지 없앤다
struct SgInstance {
  int32_t mesh, matOffset, matCount, vis;
  int32_t objName, nodeId; int32_t light; int32_t layerName;   // light >= 0 이면 조명 도형
  float   color[3]; float _pad;
  float   xform[12];                                            // 행 우선 3x4, 물체 → 월드
  uint32_t rnd, _pad2[3];                                        // 물체마다 다른 무작위 씨앗. _pad2[0] = 3ds Max 노드 핸들, _pad2[1] = 스캐터 경계 번호 + 1
};

// ---------- 이미지 ----------
enum SgImgFmt : uint32_t { SGI_RGBA8_SRGB = 0, SGI_RGBA8_LINEAR = 1, SGI_RGBA16F = 2, SGI_R32F = 3 };  // R32F는 변위를 계산할 때 엔진 안에서만 쓴다
struct SgImageHeader { uint64_t hash; uint32_t w, h, fmt, dataFollows; };

// ---------- 조명 ----------
enum SgLightType : int32_t { SGL_RECT = 0, SGL_DISK = 1, SGL_SPHERE = 2, SGL_TRI = 3, SGL_SUN = 4, SGL_ENV = 5 };
enum SgLightFlags : int32_t { SGLF_TWOSIDED = 1, SGLF_CAMERA = 2, SGLF_REFLECT = 4,
  SGLF_NOREFL = 8, SGLF_NOREFR = 16 }; // 반사(하이라이트 포함)와 굴절에서 조명을 없앤다. 환경의 visible에도 쓴다
struct SgLight {
  int32_t type, flags, group, name;
  float   p[3], radius;
  float   u[3], area;       // RECT/DISK: 반축 벡터
  float   v[3], spotCos0;   // spotCos0 > -1 이면 원뿔 제한(안쪽/바깥쪽)
  float   n[3], spotCos1;
  float   L[3], directional; // 방사휘도 W/(sr m^2), directional 0..1
  int32_t tex, ies;          // ies = 이미지(u: 수직각 0..180, v: 수평각 0..360)
  int32_t inst, prim;
};

struct SgEnv {
  int32_t mode;       // 0 단색, 1 이미지, 2 하늘 모델
  int32_t image, group, visible;
  float   color[3], mul, rotation;
  int32_t sunOn; float sunDir[3]; float sunMul, sunSize, sunTint[3]; int32_t sunGroup, sunVisible;
  float   turbidity, ground[3], skyMul, ozone;
  int32_t bgOverride; float bgColor[3]; // 카메라에 바로 보이는 배경. 0 조명과 같게, 1 색(노출과 상관없이 화면에 보이는 선형 색), 2 다른 이미지(bgColor를 곱한다). 조명과 반사는 바뀌지 않는다
  float   cutDir[3], cutAngle; // 이미지 안의 해를 지울 곳(회전 전 방향)과 반지름(라디안). 0이면 지우지 않는다
  float   gTint[3], gGamma, gHue, gSat, gBlur; // HDRI 조절(색·감마·색상 각도·채도·블러, 각도는 라디안). grade가 1일 때만 쓴다
  float   haze[3]; // 하늘 모델에 고르게 더하는 빛(skyMul을 곱한다)
  int32_t grade;
  float   matchSky;            // 0보다 크면 이미지의 밝기를 같은 해 높이의 맑은 하늘에 맞추고 이 값을 곱한다
  int32_t bgImage, bgGroup; float bgRotation; // 배경 이미지. 밝기는 조명의 하늘에 맞춘 뒤 bgColor를 곱한다
};

struct SgCamera {
  int32_t type;             // 0 원근, 1 직교, 2 360 파노라마
  float   xform[12];        // 카메라 → 월드(-Z 방향을 봄)
  float   tanHalfX;         // 가로 화각 절반의 tan (직교면 가로 절반 크기)
  float   shiftX, shiftY;
  float   focusDist, lensRadius; int32_t blades; float bladeRot;
  float   nearClip, farClip;
  float   exposureMul;      // 카메라 노출(1 = 노출 없음). 0 이하 = 자동 노출(값의 크기를 곱한다)
  float   pixelAspect;
};

// 조명 그룹: 따로 켜고 끄고 밝기와 색을 바꿀 수 있는 단위. key는 장면을 다시 보내도 같은 조명이면 같은 값이다
enum SgGroupKind : int32_t { SGK_LIGHT = 0, SGK_SUN, SGK_SKY, SGK_MATERIAL, SGK_NUMBER, SGK_OTHER };
struct SgGroupInfo { float color[3]; int32_t hdr; }; /* 그룹마다 하나: 3ds Max에서 정한 빛 색(가장 큰 값이 1), HDRI를 쓰는지. 화면에 보이기만 한다 */ struct SgGroup { uint64_t key; int32_t name, count, kind, num; }; // num: 예전 방식의 그룹 번호(0부터)

struct SgSettings {
  int32_t width, height, superSample;      // superSample 2 = 두 배로 계산 후 50% 축소
  int32_t maxSpp; float noiseLimit, timeLimit;
  int32_t maxDepth; float clampIndirect;
  int32_t denoise; float denoiseAmount;    // denoise 0 끔, 1 반짝이 점만 제거, 2 Intel AI
  int32_t denoiseChannels, device;         // device 0 자동, 1 GPU, 2 CPU
  int32_t caustics, sharpDownscale, adaptive, seed;
  int32_t elements;                        // SgElemBits
  float   aoDist, unitMeters;
  int32_t region[4];                       // x0,y0,x1,y1 (x1<=x0 이면 전체)
  int32_t mtlPreview, interactive;
  int32_t numGroups;
  int32_t autoSave; char outDir[520]; char baseName[260];
  int32_t save16, savePsd, savePng, saveExr;
  float   bucketScale;
  float   giSat;                           // GI 색 번짐 줄이기 0..1: 확산 반사로 튄 빛이 닿은 면의 색에서 채도를 이만큼 뺀다
  int32_t giMode, giId, giSpp;             // 애니메이션용 GI 저장소. giMode 0 안 씀, 1 이 카메라에서 GI만 계산해 저장소에 모은다(그림 없음), 2 저장소를 써서 렌더, 3 정지 그림: 한 렌더 안에서 모으고 바로 쓴다(giSpp 0이면 16). giId가 바뀌면 저장소를 새로 만든다. giSpp = 계산할 때 화소당 표본 수
  float   giCell;                          // 저장소 한 칸의 크기(장면 단위). 0이면 보이는 거리에 맞춰 정한다
  float   causticsM;                       // caustics에 쏠 광자 수(백만 개). 0이면 16
};
enum SgElemBits : int32_t {
  SGE_DIFFDIR = 1, SGE_DIFFGI = 2, SGE_REFLECT = 4, SGE_REFRACT = 8, SGE_TRANSL = 16, SGE_EMIT = 32,
  SGE_ALBEDO = 64, SGE_NORMAL = 128, SGE_DEPTH = 256, SGE_AO = 512, SGE_OBJID = 1024, SGE_MTLID = 2048,
  SGE_LIGHTMIX = 4096, SGE_ALPHA = 8192, SGE_SPECULAR = 1 << 14, SGE_BACKGROUND = 1 << 15, SGE_SSS = 1 << 16,
  SGE_DIFCOLOR = 1 << 17, SGE_SHADOW = 1 << 18, SGE_RAW = 1 << 19, SGE_ALL = 0xfffff
};

// 마스크: 이름 + 종류 + 대상 목록(int32 count개가 뒤따름)
struct SgMaskHeader { int32_t name, kind, count, _pad; };   // kind 0 노드ID, 1 재질 인덱스, 2 노드ID의 재질. _pad: 흰색으로 할 것(1 물체 2 그림자 4 반사 8 굴절, 0이면 물체)
struct SgClip { float inv[12]; int32_t invert, inst, mat, listOff, listCount; float mapSize; }; // 월드 → 단위상자(-1..1). invert: 1 = 바깥쪽을 자른다, 2 = 바로 앞 것과 한 모양으로 묶는다(inst일 때만). inst >= 0이면 그 물체의 모양으로 자른다. mat = 단면 재질(-1 = 물체의 재질)
struct SgCutSeg { float a[2], b[2]; int32_t zone, wind, cut; };  // 스캐터 경계(위에서 본 선분). split.h의 Shape2
struct SgDecal { float inv[12]; float w, h, depth, bend; int32_t axis, both, mat, order, listOff, listCount; float cosMax; }; // 월드 → 데칼. bend는 라디안, axis 0 = 너비 1 = 높이 쪽으로 구부림

// ---------- 후처리 ----------
struct SgPost {
  float exposure, highlight, contrast, saturation, vibrance, whiteK, tintGM;
  float filmicHi, filmicLo, gamma, brightness, blacks, whites, shadows;
  float bloom, bloomThresh, bloomSize, glare, glareAngle; int32_t glareRays;
  float vignette, chroma, sharpen, sharpRadius, grain;
  float lutAmount; int32_t toneMap;       // 0 없음 1 하이라이트 압축 2 ACES 3 AgX 4 필름
  int32_t useCamExposure;
  float lift[3], gammaC[3], gain[3];
  float curve[5];                          // 0,.25,.5,.75,1 지점의 출력값 (curveN이 0일 때만 쓴다. 예전 파일)
  float lightMul[8]; float lightTint[8][3];
  char  lut[520]; int32_t lutMode;         // 0 일반(보정이 끝난 화면 색에 적용) 1 로그 입력(필름 LUT, 톤매핑을 대신함)
  int32_t dnMode; float dnAmount; int32_t dnChannels, dnPreview; // 디노이즈: 방식은 SgSettings.denoise 와 같음
  int32_t curveN; float curveX[6], curveY[6]; // 곡선의 점: 양끝을 포함해 2~6개, x 순서. 0이면 위의 curve[5]
};

#ifdef __cplusplus
#include <cstddef>
#include <cmath>
#define SG_POST_V1 offsetof(SgPost, curveN) // 곡선 점이 생기기 전 SgPost 크기. 이 크기의 예전 파일도 읽는다
// 보정 곡선의 점을 꺼낸다. 직선이면 0을 돌려준다
inline int sgCurvePts(const SgPost& p, float* x, float* y) {
  int n; if (p.curveN >= 2 && p.curveN <= 6) { n = p.curveN; for (int i = 0; i < n; i++) { x[i] = p.curveX[i]; y[i] = p.curveY[i]; } } else { n = 5; for (int i = 0; i < 5; i++) { x[i] = i * .25f; y[i] = p.curve[i]; } }
  for (int i = 0; i < n; i++) if (fabsf(y[i] - x[i]) > 1e-4f) return n; return 0;
}
// 점을 모두 지나고 점 사이에서 넘치지 않는 3차 곡선 (Fritsch-Carlson)
inline float sgCurveAt(const float* x, const float* y, int n, float t) {
  if (t <= x[0]) return y[0]; if (t >= x[n - 1]) return y[n - 1]; int k = 0; while (k < n - 2 && t > x[k + 1]) k++;
  auto h = [&](int i) { return fmaxf(x[i + 1] - x[i], 1e-6f); }; auto d = [&](int i) { return (y[i + 1] - y[i]) / h(i); };
  auto m = [&](int i) { if (i == 0) return d(0); if (i == n - 1) return d(n - 2); float a = d(i - 1), b = d(i); if (a * b <= 0) return 0.f; float w1 = 2 * h(i) + h(i - 1), w2 = h(i) + 2 * h(i - 1); return (w1 + w2) / (w1 / a + w2 / b); };
  float hh = h(k), s = (t - x[k]) / hh, s2 = s * s, s3 = s2 * s; return (2 * s3 - 3 * s2 + 1) * y[k] + (s3 - 2 * s2 + s) * hh * m(k) + (3 * s2 - 2 * s3) * y[k + 1] + (s3 - s2) * hh * m(k + 1);
}
// 이 재질이 고르는 하위 재질의 수(층 재질 또는 광선별 재질)
inline int sgSubN(const SgMaterial& m) { return (m.flags & SGMF_SWITCH) ? 4 : m.blendN; }
inline SgParam sgp(float a, float b, float c, int tex = -1, float amt = 1.f) { SgParam p; p.v[0] = a; p.v[1] = b; p.v[2] = c; p.tex = tex; p.amt = amt; return p; }
inline SgParam sgp1(float a, int tex = -1, float amt = 1.f) { return sgp(a, a, a, tex, amt); }
inline void sgDefault(SgMaterial& m) {
  m = SgMaterial{}; m.name = -1; m.ior = 1.5f; m.coatIor = 1.5f; m.group = 0;
  m.base = sgp1(.5f); m.metal = sgp1(0); m.rough = sgp1(.5f); m.spec = sgp1(1);
  m.trans = sgp1(0); m.transColor = sgp1(1); m.absorbColor[0] = m.absorbColor[1] = m.absorbColor[2] = 1; m.absorbDist = 0;
  m.transl = sgp1(0); m.translColor = sgp1(.5f); m.coat = sgp1(0); m.coatRough = sgp1(0.05f);
  m.giGen = m.giRecv = m.giBleed = 1; m.sheen = sgp1(0); m.sheenRough = .5f; m.edge[0] = m.edge[1] = m.edge[2] = 1;
  m.aniso = sgp1(0); m.anisoRot = sgp1(0); m.emission = sgp1(0); m.emissionMul = 1; m.opacity = sgp1(1);
  m.dispTex = -1; m.dispAmt = 0; m.dispMid = .5f; m.dispSize = 0; m.dispShape = 5; m.dispFine = 1; m.dispLine = m.dispSharp = m.dispLow = 0; m.dispHigh = 1; m.bumpTex = -1; m.bumpAmt = 1; m.normalTex = -1; m.normalAmt = 1;
  for (int i = 0; i < 4; i++) { m.blendMat[i] = -1; m.blendMask[i] = sgp1(0); m.aoTex[i] = -1; }
  m.sss = sgp1(0); m.sssRadius = 0; m.sssColor[0] = 1; m.sssColor[1] = .35f; m.sssColor[2] = .2f;
}
inline void sgDefault(SgTexNode& t) {
  t = SgTexNode{}; t.image = -1; t.channel = -1; t.m[0] = 1; t.m[4] = 1; t.mul[0] = t.mul[1] = t.mul[2] = 1;
  t.texA = t.texB = t.texM = -1; t.colB[0] = t.colB[1] = t.colB[2] = 1; t.amount = 1; t.ior = 1.5f; t.scale = 1; t.power = 1;
}
inline void sgDefault(SgPost& p) {
  p = SgPost{}; p.highlight = 1; p.contrast = 1; p.whiteK = 6500; p.gamma = 1; p.bloomThresh = 1; p.bloomSize = .35f; p.glareRays = 6;
  p.sharpRadius = .5f; p.lutAmount = 1; p.toneMap = 1; p.highlight = 1.25f; /* 반사율 0.8까지는 재질 색을 그대로 둔다 */ p.useCamExposure = 1; p.dnMode = 2; p.dnAmount = .85f; p.dnChannels = p.dnPreview = 1;
  for (int i = 0; i < 3; i++) p.gammaC[i] = p.gain[i] = 1;
  for (int i = 0; i < 5; i++) p.curve[i] = i * .25f;
  for (int i = 0; i < 8; i++) { p.lightMul[i] = 1; p.lightTint[i][0] = p.lightTint[i][1] = p.lightTint[i][2] = 1; }
}
inline void sgDefault(SgSettings& s) {
  s = SgSettings{}; s.width = 1280; s.height = 720; s.superSample = 2; s.maxSpp = 512; s.noiseLimit = 15; s.maxDepth = 12;
  s.clampIndirect = 20; s.denoise = 2; s.denoiseAmount = .85f; s.denoiseChannels = 1; s.sharpDownscale = 1; s.adaptive = 1;
  s.elements = SGE_ALL; s.aoDist = 0; s.unitMeters = .01f; s.savePsd = s.savePng = 1; s.bucketScale = 1; s.numGroups = 1; s.giSat = .7f;
}
inline void sgDefault(SgCamera& c) { c = SgCamera{}; c.xform[0] = c.xform[5] = c.xform[10] = 1; c.tanHalfX = .5f; c.farClip = 1e30f; c.exposureMul = 1; c.pixelAspect = 1; c.focusDist = 100; }
inline void sgDefault(SgEnv& e) {
  e = SgEnv{}; e.image = -1; e.visible = 1; e.mul = 1; e.sunDir[2] = 1; e.sunMul = 1; e.sunSize = 1; e.sunVisible = 1; e.turbidity = 2.5f; e.skyMul = 1; e.ozone = 1;
  for (int i = 0; i < 3; i++) { e.sunTint[i] = 1; e.ground[i] = .25f; }
}
#endif
