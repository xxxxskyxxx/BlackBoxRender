#include "backend.h"
#include "launch_params.h"
#include <cuda.h>
#include <optix.h>
#include <optix_stubs.h>
#include <optix_function_table_definition.h>
#include <optix_stack_size.h>
#include <windows.h>
#include <chrono>
#include <fstream>
#include <map>
#include <mutex>
#include <stdexcept>
static void cuChk(CUresult r, const char* w) { if (r != CUDA_SUCCESS) { const char* s = nullptr; cuGetErrorString(r, &s); throw std::runtime_error(std::string(w) + ": " + (s ? s : "CUDA error")); } }
static void oxChk(OptixResult r, const char* w) { if (r != OPTIX_SUCCESS) throw std::runtime_error(std::string(w) + ": " + optixGetErrorName(r)); }
#define CU(x) cuChk(x, #x)
#define OX(x) oxChk(x, #x)
struct Dev {
  CUcontext ctx = nullptr; CUdevice dev = 0; CUstream st = nullptr; OptixDeviceContext ox = nullptr; char nm[128]{}; CUdeviceptr par = 0; std::string ir;
  // 기능 조합마다 따로 컴파일한 코드. 처음 쓸 때 한 번 만들고, OptiX가 디스크에 보관한다
  struct Pipe { OptixPipeline pipe = nullptr; OptixShaderBindingTable sbt[4]{}; }; std::map<int, Pipe> pipes;
  Pipe& pipeFor(int feat);
  std::recursive_mutex mtx;   // 렌더와 재질 미리보기가 장치를 번갈아 쓴다
};
#include <mutex>
Dev::Pipe& Dev::pipeFor(int feat) {
  auto it = pipes.find(feat); if (it != pipes.end()) return it->second; auto t0 = std::chrono::steady_clock::now(); OptixModule mod = nullptr; OptixPipeline pipe = nullptr; OptixShaderBindingTable sbt[4]{}; CUdeviceptr sbtMem = 0;
    OptixModuleCompileOptions mo{}; mo.optLevel = OPTIX_COMPILE_OPTIMIZATION_DEFAULT; mo.debugLevel = OPTIX_COMPILE_DEBUG_LEVEL_NONE; OptixModuleCompileBoundValueEntry bv{}; bv.pipelineParamOffsetInBytes = offsetof(LaunchParams, S) + offsetof(KScene, feat); bv.sizeInBytes = sizeof(int); bv.boundValuePtr = &feat; bv.annotation = "features"; mo.boundValues = &bv; mo.numBoundValues = 1; OptixPipelineCompileOptions po{}; po.traversableGraphFlags = OPTIX_TRAVERSABLE_GRAPH_FLAG_ALLOW_SINGLE_LEVEL_INSTANCING; po.numPayloadValues = 0; po.numAttributeValues = 2; po.pipelineLaunchParamsVariableName = "P"; po.usesPrimitiveTypeFlags = OPTIX_PRIMITIVE_TYPE_FLAGS_TRIANGLE;
    char log[4096]; size_t ls = sizeof log; OptixResult mr = optixModuleCreate(ox, &mo, &po, ir.data(), ir.size(), log, &ls, &mod); if (mr != OPTIX_SUCCESS) throw std::runtime_error(std::string("Kernel compilation failed: ") + log);
    OptixProgramGroupOptions go{}; OptixProgramGroup pg[6]; const char* rn[4] = {"__raygen__render", "__raygen__error", "__raygen__preview", "__raygen__mask"}; for (int i = 0; i < 4; i++) { OptixProgramGroupDesc g{}; g.kind = OPTIX_PROGRAM_GROUP_KIND_RAYGEN; g.raygen.module = mod; g.raygen.entryFunctionName = rn[i]; OX(optixProgramGroupCreate(ox, &g, 1, &go, nullptr, nullptr, &pg[i])); }
    OptixProgramGroupDesc g{}; g.kind = OPTIX_PROGRAM_GROUP_KIND_MISS; g.miss.module = mod; g.miss.entryFunctionName = "__miss__none"; OX(optixProgramGroupCreate(ox, &g, 1, &go, nullptr, nullptr, &pg[4])); g = {}; g.kind = OPTIX_PROGRAM_GROUP_KIND_HITGROUP; OX(optixProgramGroupCreate(ox, &g, 1, &go, nullptr, nullptr, &pg[5]));
    OptixPipelineLinkOptions lo{}; lo.maxTraceDepth = 1; OX(optixPipelineCreate(ox, &po, &lo, pg, 6, nullptr, nullptr, &pipe)); OptixStackSizes ss{}; for (auto& x : pg) optixUtilAccumulateStackSizes(x, &ss, pipe); unsigned a, b, c; optixUtilComputeStackSizes(&ss, 1, 0, 0, &a, &b, &c); OX(optixPipelineSetStackSize(pipe, a, b, c, 2));
    const size_t R = OPTIX_SBT_RECORD_HEADER_SIZE; alignas(16) char rec[6 * OPTIX_SBT_RECORD_HEADER_SIZE]; for (int i = 0; i < 6; i++) optixSbtRecordPackHeader(pg[i], rec + i * R); CU(cuMemAlloc(&sbtMem, sizeof rec)); CU(cuMemcpyHtoD(sbtMem, rec, sizeof rec));
    for (int i = 0; i < 4; i++) { auto& s = sbt[i]; s.raygenRecord = sbtMem + i * R; s.missRecordBase = sbtMem + 4 * R; s.missRecordStrideInBytes = (unsigned)R; s.missRecordCount = 1; s.hitgroupRecordBase = sbtMem + 5 * R; s.hitgroupRecordStrideInBytes = (unsigned)R; s.hitgroupRecordCount = 1; }
    double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); if (sec > 1) sgLog("GPU code for feature set %d prepared in %.1f s", feat, sec);
    Pipe& r = pipes[feat]; r.pipe = pipe; for (int i = 0; i < 4; i++) r.sbt[i] = sbt[i]; return r; }
struct Cur { std::lock_guard<std::recursive_mutex> lk; Cur(Dev& d) : lk(d.mtx) { cuCtxPushCurrent(d.ctx); } ~Cur() { CUcontext c; cuCtxPopCurrent(&c); } };
struct Buf { Dev* d = nullptr; CUdeviceptr p = 0; size_t n = 0; ~Buf() { release(); } Buf() {} Buf(const Buf&) = delete; void operator=(const Buf&) = delete;
  void release() { if (p) { Cur c(*d); cuMemFree(p); p = 0; n = 0; } } void alloc(Dev& dd, size_t s) { if (s < 16) s = 16; if (p && n >= s && n < s * 2) return; release(); d = &dd; CU(cuMemAlloc(&p, s)); n = s; }
  void up(Dev& dd, const void* q, size_t s) { alloc(dd, s); if (s) CU(cuMemcpyHtoD(p, q, s)); } template <class T> T* as() { return (T*)p; } };
struct GpuMesh { Buf data, gas, elem, poly; OptixTraversableHandle h = 0; size_t oP, oI, oN, oU0, oU1, oM; };
struct GpuImage { Dev* d; CUarray arr = nullptr; CUtexObject tex = 0; ~GpuImage() { Cur c(*d); if (tex) cuTexObjectDestroy(tex); if (arr) cuArrayDestroy(arr); } };
static Dev* openDev(std::string& why) {
  static std::mutex om; std::lock_guard<std::mutex> ol(om);   // 먼저 온 쪽이 여는 동안 나머지는 기다린다
  static std::unique_ptr<Dev> D; static std::string fail; static bool tried = false; if (tried) { why = fail; return D.get(); } tried = true;
  HMODULE m = LoadLibraryA("nvcuda.dll"); if (!m) { why = fail = "NVIDIA driver not found"; return nullptr; }
  try {
    auto d = std::make_unique<Dev>(); CU(cuInit(0)); int n = 0; CU(cuDeviceGetCount(&n)); if (!n) throw std::runtime_error("No CUDA device"); size_t best = 0; for (int i = 0; i < n; i++) { CUdevice x; size_t t = 0; cuDeviceGet(&x, i); cuDeviceTotalMem(&t, x); if (t > best) { best = t; d->dev = x; } }
    cuDeviceGetName(d->nm, 128, d->dev); CU(cuCtxCreate(&d->ctx, CU_CTX_SCHED_BLOCKING_SYNC, d->dev)); CU(cuStreamCreate(&d->st, 0)); OptixResult r = optixInit(); if (r != OPTIX_SUCCESS) throw std::runtime_error("The graphics driver is too old (555 or newer required)");
    OptixDeviceContextOptions o{}; o.logCallbackLevel = 2; o.logCallbackFunction = [](unsigned l, const char* t, const char* s, void*) { if (l <= 2) sgLog("[OptiX] %s: %s", t, s); }; OX(optixDeviceContextCreate(d->ctx, &o, &d->ox));
    wchar_t path[MAX_PATH]; HMODULE self = nullptr; GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)&openDev, &self); GetModuleFileNameW(self, path, MAX_PATH); std::wstring f(path); f = f.substr(0, f.find_last_of(L"\\/") + 1) + L"blackbox_kernels.optixir"; std::ifstream in(f.c_str(), std::ios::binary); if (!in) throw std::runtime_error("blackbox_kernels.optixir is missing"); std::string ir((std::istreambuf_iterator<char>(in)), {});
    d->ir = std::move(ir); d->pipeFor(0);
    CU(cuMemAlloc(&d->par, sizeof(LaunchParams))); CUcontext pc; cuCtxPopCurrent(&pc); D = std::move(d);
  } catch (std::exception& e) { why = fail = e.what(); return nullptr; }
  return D.get();
}
struct GpuBackend : Backend {
  Dev& D; HScene* hs = nullptr; LaunchParams L{}; Buf bMesh, bInst, bTab, bMat, bTex, bImg, bLight, bLA, bLN, bLB, bLO, bLC, bLP, bClip, bEA, bEnv, bTiles, bErr, bPv[3], bIas, bOx, bTmp; Buf film[18], flg, fpl, fio, fim, fst, fcnt; std::vector<std::shared_ptr<HMesh>> keep; std::vector<std::shared_ptr<HImage>> keepI; std::shared_ptr<GpuImage> envTex;
  GpuBackend(Dev& d) : D(d) {}
  std::string name() override { return std::string("GPU (") + D.nm + ")"; } bool isGpu() override { return true; }
  bool memInfo(size_t& f, size_t& t) override { Cur c(D); return cuMemGetInfo(&f, &t) == CUDA_SUCCESS; }
  std::shared_ptr<GpuImage> mkTex(const void* px, int w, int h, int fmt, int ds, bool envm) { // ds: 축소 배수
    auto g = std::make_shared<GpuImage>(); g->d = &D; std::vector<uint8_t> tmp; size_t bpp = fmt == SGI_RGBA16F ? 8 : fmt == 99 ? 16 : 4;
    if (ds > 1) { int nw = std::max(1, w / ds), nh = std::max(1, h / ds); tmp.resize(nw * (size_t)nh * bpp); for (int y = 0; y < nh; y++) for (int x = 0; x < nw; x++) { if (bpp == 4) { for (int c = 0; c < 4; c++) { int s = 0; for (int j = 0; j < ds; j++) for (int i = 0; i < ds; i++) s += ((const uint8_t*)px)[((size_t)(y * ds + j) * w + x * ds + i) * 4 + c]; tmp[((size_t)y * nw + x) * 4 + c] = (uint8_t)(s / (ds * ds)); } } else memcpy(&tmp[((size_t)y * nw + x) * bpp], (const uint8_t*)px + ((size_t)y * ds * w + x * ds) * bpp, bpp); } px = tmp.data(); w = nw; h = nh; }
    CUDA_ARRAY_DESCRIPTOR a{}; a.Width = w; a.Height = h; a.NumChannels = 4; a.Format = fmt == SGI_RGBA16F ? CU_AD_FORMAT_HALF : fmt == 99 ? CU_AD_FORMAT_FLOAT : CU_AD_FORMAT_UNSIGNED_INT8; CU(cuArrayCreate(&g->arr, &a)); CUDA_MEMCPY2D c{}; c.srcMemoryType = CU_MEMORYTYPE_HOST; c.srcHost = px; c.srcPitch = w * bpp; c.dstMemoryType = CU_MEMORYTYPE_ARRAY; c.dstArray = g->arr; c.WidthInBytes = w * bpp; c.Height = h; CU(cuMemcpy2D(&c));
    CUDA_RESOURCE_DESC r{}; r.resType = CU_RESOURCE_TYPE_ARRAY; r.res.array.hArray = g->arr; CUDA_TEXTURE_DESC t{}; t.addressMode[0] = CU_TR_ADDRESS_MODE_WRAP; t.addressMode[1] = envm ? CU_TR_ADDRESS_MODE_CLAMP : CU_TR_ADDRESS_MODE_WRAP; t.filterMode = CU_TR_FILTER_MODE_LINEAR; t.flags = CU_TRSF_NORMALIZED_COORDINATES | (fmt == SGI_RGBA8_SRGB ? CU_TRSF_SRGB : 0); CU(cuTexObjectCreate(&g->tex, &r, &t, nullptr)); return g;
  }
  bool load(HScene& s, std::string& err) override {
    Cur cur(D);
    try {
      hs = &s; keep = s.meshes; // 메시: 새로 온 것만 올리고 BLAS를 만든다
      std::vector<HMesh*> todo; for (auto& m : s.meshes) if (!m->gpu && std::find(todo.begin(), todo.end(), m.get()) == todo.end()) todo.push_back(m.get());
      for (size_t b = 0; b < todo.size(); b += 256) {
        size_t e = std::min(todo.size(), b + 256); std::vector<std::shared_ptr<GpuMesh>> gm(e - b); std::vector<size_t> os(e - b); Buf sz; sz.alloc(D, 8 * (e - b));
        for (size_t i = b; i < e; i++) { HMesh& m = *todo[i]; auto g = std::make_shared<GpuMesh>(); gm[i - b] = g; g->data.up(D, m.data.data(), m.data.size()); const uint8_t* q = m.data.data(); g->oP = 0; g->oI = (uint8_t*)m.idx - q; g->oN = (uint8_t*)m.octN - q; g->oU0 = m.uv0 ? (uint8_t*)m.uv0 - q : ~size_t(0); g->oU1 = m.uv1 ? (uint8_t*)m.uv1 - q : ~size_t(0); g->oM = (uint8_t*)m.mat - q; if (!m.h.nTris) continue;
          OptixBuildInput bi{}; bi.type = OPTIX_BUILD_INPUT_TYPE_TRIANGLES; auto& t = bi.triangleArray; CUdeviceptr vb = g->data.p; unsigned fl = OPTIX_GEOMETRY_FLAG_DISABLE_ANYHIT; t.vertexBuffers = &vb; t.numVertices = m.h.nVerts; t.vertexFormat = OPTIX_VERTEX_FORMAT_FLOAT3; t.vertexStrideInBytes = 12; t.indexBuffer = g->data.p + g->oI; t.numIndexTriplets = m.h.nTris; t.indexFormat = OPTIX_INDICES_FORMAT_UNSIGNED_INT3; t.indexStrideInBytes = 12; t.flags = &fl; t.numSbtRecords = 1;
          OptixAccelBuildOptions ao{}; ao.buildFlags = OPTIX_BUILD_FLAG_PREFER_FAST_TRACE | OPTIX_BUILD_FLAG_ALLOW_COMPACTION; ao.operation = OPTIX_BUILD_OPERATION_BUILD; OptixAccelBufferSizes bs; OX(optixAccelComputeMemoryUsage(D.ox, &ao, &bi, 1, &bs)); if (bTmp.n < bs.tempSizeInBytes) { cuStreamSynchronize(D.st); bTmp.release(); bTmp.alloc(D, bs.tempSizeInBytes); } g->gas.alloc(D, bs.outputSizeInBytes); os[i - b] = bs.outputSizeInBytes;
          OptixAccelEmitDesc em{}; em.type = OPTIX_PROPERTY_TYPE_COMPACTED_SIZE; em.result = sz.p + 8 * (i - b); OX(optixAccelBuild(D.ox, D.st, &ao, &bi, 1, bTmp.p, bTmp.n, g->gas.p, bs.outputSizeInBytes, &g->h, &em, 1)); }
        CU(cuStreamSynchronize(D.st)); std::vector<size_t> cs(e - b); CU(cuMemcpyDtoH(cs.data(), sz.p, 8 * (e - b))); std::vector<std::unique_ptr<Buf>> old;
        for (size_t i = b; i < e; i++) { auto& g = gm[i - b]; if (g->h && cs[i - b] < os[i - b] * 9 / 10) { auto n = std::make_unique<Buf>(); n->alloc(D, cs[i - b]); OX(optixAccelCompact(D.ox, D.st, g->h, n->p, cs[i - b], &g->h)); std::swap(n->p, g->gas.p); std::swap(n->n, g->gas.n); n->d = &D; old.push_back(std::move(n)); } todo[i]->gpu = g; }
        CU(cuStreamSynchronize(D.st)); }
      // 텍스처: VRAM이 모자라면 줄여서 올린다
      size_t fr = 0, tot = 0, need = 0; cuMemGetInfo(&fr, &tot); size_t px = (size_t)s.k.W * s.k.H, filmNeed = 0; for (int i = 0; i < 18; i++) if (layerOn(s.set, i)) filmNeed += px * 16; { size_t q = std::max(1, s.set.superSample); int at[PL_COUNT]; filmNeed += (size_t)(lgCount(s.set) + planes(s.set, at)) * px / (q * q) * 12; } filmNeed += px * 12 + px * 48 / 4 + px / (std::max(1, s.set.superSample) * std::max(1, s.set.superSample)) * idSlots(s.set.superSample) * 8 * (size_t)(!!(s.set.elements & SGE_OBJID) + !!(s.set.elements & SGE_MTLID)); { size_t have = 0; for (auto& f : film) have += f.n; fr += have + flg.n + fpl.n + fio.n + fim.n + fst.n + fcnt.n; }
      for (auto& i : s.images) if (!i->gpu) need += i->px.size(); size_t room = fr > filmNeed + (512u << 20) ? fr - filmNeed - (512u << 20) : 0; int ds = 1; while (need / ((size_t)ds * ds) > room && ds < 8) ds *= 2; if (ds > 1) sgLog("Low GPU memory, uploading textures at 1/%d size", ds); keepI = s.images;
      if (filmNeed + (256u << 20) > fr) { err = "Not enough GPU memory"; return false; }
      for (auto& i : s.images) if (!i->gpu) i->gpu = mkTex(i->px.data(), i->h.w, i->h.h, i->h.fmt, i->h.w > 64 ? ds : 1, false); envTex = mkTex(s.envPx.data(), s.envW, s.envH, 99, 1, true);
      std::vector<KMesh> km; for (auto& m : s.meshes) { auto g = std::static_pointer_cast<GpuMesh>(m->gpu); CUdeviceptr p = g->data.p; if (!m->elem.empty() && !g->elem.p) g->elem.up(D, m->elem.data(), m->elem.size() * 4); if (s.byPoly && !m->poly.empty() && !g->poly.p) g->poly.up(D, m->poly.data(), m->poly.size() * 4); km.push_back({(float*)p, (uint32_t*)(p + g->oI), (uint32_t*)(p + g->oN), m->uv0 ? (float*)(p + g->oU0) : nullptr, m->uv1 ? (float*)(p + g->oU1) : nullptr, (uint16_t*)(p + g->oM), (uint32_t*)g->elem.p, s.byPoly ? (uint32_t*)g->poly.p : nullptr, m->h.nTris, 0}); }
      std::vector<KImage> ki; for (auto& i : s.images) ki.push_back({std::static_pointer_cast<GpuImage>(i->gpu)->tex, nullptr, (int)i->h.w, (int)i->h.h, (int)i->h.fmt, 0});
      auto up = [&](Buf& b, auto& v) { b.up(D, v.data(), v.size() * sizeof(v[0])); }; up(bMesh, km); up(bImg, ki); up(bInst, s.insts); up(bCt, s.ctri); up(bTab, s.matTable); up(bMat, s.mats); up(bTex, s.texs); up(bLight, s.lights); up(bLA, s.lightAlias); up(bLN, s.lnodes); up(bLB, s.lbits); up(bLO, s.lord); up(bLC, s.lcdf); up(bLP, s.lpin); up(bClip, s.clips); up(bEA, s.envAlias);
      std::vector<OptixInstance> oi; for (size_t i = 0; i < s.insts.size(); i++) { auto g = std::static_pointer_cast<GpuMesh>(s.meshes[s.insts[i].mesh]->gpu); if (!s.visMask[i] || !g->h) continue; OptixInstance x{}; memcpy(x.transform, s.insts[i].xform, 48); x.instanceId = (unsigned)i; x.visibilityMask = s.visMask[i]; x.traversableHandle = g->h; oi.push_back(x); }
      up(bOx, oi); OptixBuildInput bi{}; bi.type = OPTIX_BUILD_INPUT_TYPE_INSTANCES; bi.instanceArray.instances = oi.empty() ? 0 : bOx.p; bi.instanceArray.numInstances = (unsigned)oi.size(); OptixAccelBuildOptions ao{}; ao.buildFlags = OPTIX_BUILD_FLAG_PREFER_FAST_TRACE; ao.operation = OPTIX_BUILD_OPERATION_BUILD; OptixAccelBufferSizes bs; OX(optixAccelComputeMemoryUsage(D.ox, &ao, &bi, 1, &bs)); if (bTmp.n < bs.tempSizeInBytes) { bTmp.release(); bTmp.alloc(D, bs.tempSizeInBytes); } bIas.alloc(D, bs.outputSizeInBytes);
      OptixTraversableHandle h; OX(optixAccelBuild(D.ox, D.st, &ao, &bi, 1, bTmp.p, bTmp.n, bIas.p, bIas.n, &h, nullptr, 0)); CU(cuStreamSynchronize(D.st)); L.handle = h; bind(); return true;
    } catch (std::exception& e) { err = e.what(); return false; }
  }
  Buf bGc[2], bCt; size_t nGc[2] = {0, 0};
  void gcSet(int k, std::vector<KGc>* t) override { Cur c(D); if (t && !t->empty()) { bGc[k].up(D, t->data(), t->size() * sizeof(KGc)); nGc[k] = t->size(); } else { bGc[k].release(); nGc[k] = 0; } }
  bool gcNew(int k, size_t n) override { Cur c(D); bGc[k].alloc(D, n * sizeof(KGc)); CU(cuMemsetD32(bGc[k].p, 0, n * sizeof(KGc) / 4)); nGc[k] = n; return true; }
  size_t gcUsed(int k) override { Cur c(D); if (!nGc[k]) return 0; std::vector<KGc> t(std::max<size_t>(1, nGc[k] / 64)); CU(cuMemcpyDtoH(t.data(), bGc[k].p, t.size() * sizeof(KGc))); size_t u = 0; for (auto& e : t) u += e.key != 0; return u * (nGc[k] / t.size()); }   /* 칸의 자리는 해시라 고르게 흩어져 있다. 앞 64분의 1만 세도 충분하다 */
  void gcGet(int k, std::vector<KGc>& t) override { Cur c(D); if (nGc[k] && t.size() == nGc[k]) CU(cuMemcpyDtoH(t.data(), bGc[k].p, nGc[k] * sizeof(KGc))); }
  void bind() {
    HScene& s = *hs; KScene& S = L.S; S = s.k; if (nGc[0]) { S.gc = bGc[0].as<KGc>(); S.gcMask = (uint32_t)nGc[0] - 1; } else { S.gc = nullptr; S.gcMode = 0; }
    S.cpTri = bCt.as<KCt>(); if (nGc[1] && !s.ctri.empty()) { S.cp = bGc[1].as<KGc>(); S.cpMask = (uint32_t)nGc[1] - 1; } else { S.cp = nullptr; S.cpMode = 0; if (S.caustics == 2) S.caustics = 0; } S.meshes = bMesh.as<KMesh>(); S.insts = bInst.as<SgInstance>(); S.matTable = bTab.as<int>(); S.mats = bMat.as<SgMaterial>(); S.texs = bTex.as<SgTexNode>(); S.imgs = bImg.as<KImage>(); S.lights = bLight.as<SgLight>(); S.lightAlias = bLA.as<KAlias>(); S.lnodes = hs->lnodes.empty() ? nullptr : bLN.as<KLNode>(); S.lbits = bLB.as<uint32_t>(); S.lord = bLO.as<uint32_t>(); S.lcdf = bLC.as<float>(); S.lpin = bLP.as<float>(); S.clips = bClip.as<SgClip>(); S.envAlias = bEA.as<KAlias>(); S.envPx = nullptr; S.envTex = envTex->tex;
    size_t n = (size_t)S.W * S.H; for (int i = 0; i < 18; i++) { if (layerOn(s.set, i)) film[i].alloc(D, n * 16); else film[i].release(); } KFilm& F = L.F; F = KFilm{}; F.beauty = film[0].as<float4>(); { int ss = std::max(1, s.set.superSample); F.nLg = lgCount(s.set); F.lgSS = ss; F.lgW = (S.W + ss - 1) / ss; F.lgN = F.lgW * ((S.H + ss - 1) / ss); if (int np = F.plN = planes(s.set, F.plAt)) { fpl.alloc(D, (size_t)np * F.lgN * 12); F.pl = fpl.as<float>(); } else fpl.release(); if (F.nLg) { flg.alloc(D, (size_t)F.nLg * F.lgN * 12); F.lg = flg.as<float>(); } else flg.release(); } F.albedo = film[15].as<float4>(); F.normal = film[16].as<float4>(); F.extra = film[17].as<float4>();
    F.idN = idSlots(F.lgSS); if (s.set.elements & SGE_OBJID) { fio.alloc(D, (size_t)F.lgN * F.idN * 8); F.idObj = fio.as<uint2>(); } else fio.release(); if (s.set.elements & SGE_MTLID) { fim.alloc(D, (size_t)F.lgN * F.idN * 8); F.idMtl = fim.as<uint2>(); } else fim.release(); fst.alloc(D, n * 8); fcnt.alloc(D, n * 4); F.stat = fst.as<float2>(); F.count = fcnt.as<uint32_t>();
    L.tw = (S.W + 7) / 8; L.ss = std::max(1, s.set.superSample); bErr.alloc(D, 4 * (size_t)L.tw * ((S.H + 7) / 8)); L.tileErr = bErr.as<float>(); size_t pv = n / (L.ss * L.ss) * 16; for (auto& b : bPv) b.alloc(D, pv); L.pv0 = bPv[0].as<float4>(); L.pv1 = bPv[1].as<float4>(); L.pv2 = bPv[2].as<float4>(); clear();
  }
  void clear() { for (Buf* b : {&flg, &fpl, &fio, &fim, &fst, &fcnt}) if (b->p) CU(cuMemsetD32(b->p, 0, b->n / 4)); for (auto& b : film) if (b.p) CU(cuMemsetD32(b.p, 0, b.n / 4)); }
  void updateCamera(HScene& s) override { Cur c(D); hs = &s; bind(); }
  void resetFilm() override { Cur c(D); clear(); }
  bool regain(HScene& s) override { if (!L.F.lg || L.ss != 1 || L.F.lgSS != 1) return false; Cur c(D); L.S.useGain = s.k.useGain; memcpy(L.S.gain, s.k.gain, sizeof L.S.gain); L.regain = 1; struct Z { int& r; ~Z() { r = 0; } } z{L.regain}; launch(2, L.S.W, L.S.H, 1); return true; }
  void launch(int rg, unsigned w, unsigned h, unsigned d) { CU(cuMemcpyHtoD(D.par, &L, sizeof L)); auto& pp = D.pipeFor(L.S.feat); OX(optixLaunch(pp.pipe, D.st, D.par, sizeof L, &pp.sbt[rg], w, h, d)); CU(cuStreamSynchronize(D.st)); }
  void pass(const std::vector<uint32_t>* t, int spp) override { Cur c(D); L.spp = spp; if (!t) { L.tiles = nullptr; launch(0, L.S.W, L.S.H, 1); return; } if (t->empty()) return; std::vector<uint32_t> v = *t; while (v.size() % 64) v.push_back(0xffffffffu); bTiles.up(D, v.data(), v.size() * 4); L.tiles = bTiles.as<uint32_t>(); launch(0, 512, (unsigned)(v.size() / 64), 8); }
  void tileError(std::vector<float>& e) override { Cur c(D); int th = (L.S.H + 7) / 8; launch(1, L.tw, th, 1); e.resize((size_t)L.tw * th); CU(cuMemcpyDtoH(e.data(), bErr.p, e.size() * 4)); }
  Buf mAcc, mI, mM;
  bool maskBegin(const MaskJob& j, std::string& err) override { Cur c(D); try { mI.up(D, j.inst.data(), j.inst.size() * 4); mM.up(D, j.mtl.data(), j.mtl.size() * 4); size_t n = (size_t)j.w * j.h * j.n * 8; mAcc.alloc(D, n); CU(cuMemsetD32(mAcc.p, 0, n / 4)); D.pipeFor(31); }
    catch (std::exception& e) { err = e.what(); mAcc.release(); mI.release(); mM.release(); return false; }
    KMask& K = L.M; K = KMask{}; K.inst = mI.as<uint32_t>(); K.mtl = mM.as<uint32_t>(); K.n = j.n; K.ss = j.ss; K.w = j.w; K.h = j.h; memcpy(K.layer, j.layer, sizeof K.layer); memcpy(K.kind, j.kind, sizeof K.kind); K.acc = mAcc.as<float>(); return true; }
  void maskPass(int s0, int spp) override { Cur c(D); struct F { int& f; int o; ~F() { f = o; } } k{L.S.feat, L.S.feat}; L.S.feat = 31; L.s0 = s0; L.spp = spp; launch(3, L.M.w, L.M.h, 1); }
  void maskEnd(std::vector<float>* a) override { Cur c(D); if (a && mAcc.p) { a->resize((size_t)L.M.w * L.M.h * L.M.n * 2); CU(cuMemcpyDtoH(a->data(), mAcc.p, a->size() * 4)); } mAcc.release(); mI.release(); mM.release(); }
  bool fetch(int l, std::vector<float4>& o) override { Cur c(D); if (!film[l].p) return false; o.resize((size_t)L.S.W * L.S.H); CU(cuMemcpyDtoH(o.data(), film[l].p, o.size() * 16)); return true; }
  bool fetchPlanes(std::vector<float>& o) override { Cur c(D); if (!fpl.p) return false; o.resize((size_t)L.F.lgN * L.F.plN * 3); CU(cuMemcpyDtoH(o.data(), fpl.p, o.size() * 4)); return true; }
  bool fetchLight(int g, std::vector<float>& o) override { Cur c(D); if (!flg.p || g >= L.F.nLg) return false; size_t n = (size_t)L.F.lgN * 3; o.resize(n); CU(cuMemcpyDtoH(o.data(), flg.p + n * 4 * g, n * 4)); return true; }
  void fetchCount(std::vector<uint32_t>& o) override { Cur c(D); o.resize((size_t)L.S.W * L.S.H); CU(cuMemcpyDtoH(o.data(), fcnt.p, o.size() * 4)); }
  void fetchIds(bool m, std::vector<uint2>& o) override { Cur c(D); Buf& b = m ? fim : fio; o.clear(); if (!b.p) return; o.resize((size_t)L.F.lgN * L.F.idN); CU(cuMemcpyDtoH(o.data(), b.p, o.size() * 8)); }
  void preview(std::vector<float4>& a, std::vector<float4>* b, std::vector<float4>* n) override { Cur c(D); int w = L.S.W / L.ss, h = L.S.H / L.ss; launch(2, w, h, 1); auto g = [&](std::vector<float4>& o, int i) { o.resize((size_t)w * h); CU(cuMemcpyDtoH(o.data(), bPv[i].p, o.size() * 16)); }; g(a, 0); if (b) g(*b, 1); if (n) g(*n, 2); }
};
std::unique_ptr<Backend> makeGpuBackend(std::string& why) { Dev* d = openDev(why); if (!d) return nullptr; return std::make_unique<GpuBackend>(*d); }
bool sgWarmGpu() { std::string e; Dev* d = openDev(e); if (!d) return false; Cur c(*d); for (int f : {0, 2, 10, 15, 31, 239}) d->pipeFor(f); return true; }
