// 값 묶음(ParamBlock2)을 글자로 뽑는 개발용 도구. 제품에는 넣지 않는다
#include <max.h>
#include <iparamb2.h>
#include <ifnpub.h>
#include <stdmat.h>
#include <imtl.h>
#include <AssetManagement/AssetUser.h>
#include <string>
#include <set>
#include "forestpb.h"
HINSTANCE hInstance;
static std::wstring fmt(const wchar_t* f, ...) { wchar_t b[2048]; va_list a; va_start(a, f); _vsnwprintf_s(b, _TRUNCATE, f, a); va_end(a); return b; }
static void one(IParamBlock2* pb, ParamID id, int t, int i, std::wstring& o) {
  int b = t & ~TYPE_TAB; Interval v;
  switch (b) {
    case TYPE_FLOAT: case TYPE_ANGLE: case TYPE_PCNT_FRAC: case TYPE_WORLD: case TYPE_COLOR_CHANNEL: o += fmt(L"%g", pb->GetFloat(id, 0, i)); break;
    case TYPE_INT: case TYPE_BOOL: case TYPE_TIMEVALUE: case TYPE_RADIOBTN_INDEX: case TYPE_INDEX: o += fmt(L"%d", pb->GetInt(id, 0, i)); break;
    case TYPE_RGBA: case TYPE_POINT3: { Point3 p = pb->GetPoint3(id, 0, i); o += fmt(L"(%g %g %g)", p.x, p.y, p.z); break; }
    case TYPE_FRGBA: case TYPE_POINT4: { Point4 p = pb->GetPoint4(id, 0, i); o += fmt(L"(%g %g %g %g)", p.x, p.y, p.z, p.w); break; }
    case TYPE_STRING: case TYPE_FILENAME: { const MCHAR* s = pb->GetStr(id, 0, i); o += L"\""; if (s) o += s; o += L"\""; break; }
    case TYPE_TEXMAP: case TYPE_MTL: case TYPE_INODE: case TYPE_REFTARG: {
      ReferenceTarget* r = b == TYPE_TEXMAP ? (ReferenceTarget*)pb->GetTexmap(id, 0, i) : b == TYPE_MTL ? (ReferenceTarget*)pb->GetMtl(id, 0, i) : b == TYPE_INODE ? (ReferenceTarget*)pb->GetINode(id, 0, i) : pb->GetReferenceTarget(id, 0, i);
      if (!r) { o += L"-"; break; } MSTR c; r->GetClassName(c, false); o += fmt(L"<%s %08x:%08x #%p", c.data(), r->ClassID().PartA(), r->ClassID().PartB(), r);
      if (r->SuperClassID() == TEXMAP_CLASS_ID || r->SuperClassID() == MATERIAL_CLASS_ID) { o += L" "; o += ((MtlBase*)r)->GetName().data(); } if (r->ClassID() == Class_ID(BMTEX_CLASS_ID, 0)) { o += L" file="; o += ((BitmapTex*)r)->GetMapName(); } o += L">"; break; }
    default: o += fmt(L"?%d", t);
  }
}
static void dumpR(ReferenceTarget* r, std::wstring& o, int d, std::set<void*>& seen) {
  if (!r || d > 4 || !seen.insert(r).second) return; MSTR c; r->GetClassName(c, false); std::wstring in(d * 2, L' ');
  o += in + fmt(L"@%s %08x:%08x sc=%x #%p", c.data(), r->ClassID().PartA(), r->ClassID().PartB(), (unsigned)r->SuperClassID(), r);
  if (r->SuperClassID() == MATERIAL_CLASS_ID || r->SuperClassID() == TEXMAP_CLASS_ID) { o += L" name="; o += ((MtlBase*)r)->GetName().data(); } o += L"\n";
  for (int i = 0; i < r->NumRefs(); i++) {
    RefTargetHandle q = r->GetReference(i); if (!q) continue;
    if (q->ClassID() == Class_ID(PARAMETER_BLOCK2_CLASS_ID, 0)) {
      auto pb = (IParamBlock2*)q; auto ds = pb->GetDesc(); o += in + fmt(L" PB ref%d id=%d n=%d desc=%s cd=%s\n", i, pb->ID(), pb->NumParams(), ds && ds->int_name.Length() ? ds->int_name.data() : L"-", ds && ds->cd ? ds->cd->ClassName() : L"-");
      for (int k = 0; k < pb->NumParams(); k++) { ParamID id = pb->IndextoID(k); int t = pb->GetParameterType(id); o += in + fmt(L"  [%d] t%x ", id, t); if (ds) { auto pd = pb->GetParamDef(id); (void)pd; if (pd.int_name && pd.int_name[0]) { o += pd.int_name; o += L" "; } } o += L"= "; if (t & TYPE_TAB) { int n = pb->Count(id); o += fmt(L"#%d:", n); for (int j = 0; j < n && j < 12; j++) { one(pb, id, t, j, o); o += L","; } } else one(pb, id, t, 0, o); o += L"\n"; }
    } else o += in + fmt(L" ref%d sc=%x\n", i, (unsigned)q->SuperClassID());
  }
  for (int i = 0; i < r->NumRefs(); i++) { RefTargetHandle q = r->GetReference(i); if (!q) continue; if (q->ClassID() == Class_ID(PARAMETER_BLOCK2_CLASS_ID, 0)) { auto pb = (IParamBlock2*)q; for (int k = 0; k < pb->NumRefs(); k++) { RefTargetHandle z = pb->GetReference(k); if (z && (z->SuperClassID() == TEXMAP_CLASS_ID || z->SuperClassID() == MATERIAL_CLASS_ID)) dumpR((ReferenceTarget*)z, o, d + 1, seen); } } else if (q->SuperClassID() == TEXMAP_CLASS_ID || q->SuperClassID() == MATERIAL_CLASS_ID) dumpR((ReferenceTarget*)q, o, d + 1, seen); }
}
// Forest Pack 물체인지, 그리고 변환이 쓰는 값이 번호로 읽히는지 적는다
static std::wstring forestText(ReferenceTarget* r) {
  if (!r) return L"none"; Object* o = (Object*)r; ForestPB p(r, 0); std::wstring s = fmt(L"class %08x:%08x super %x like %d gone %d blocks %d\n", r->ClassID().PartA(), r->ClassID().PartB(), (unsigned)r->SuperClassID(), (int)forestLike(o, 0), (int)forestGone(o, 0), (int)p.b.size());
  auto nodes = [&](const wchar_t* t, int k, int id) { s += t; s += fmt(L" %d:", p.n(k, id)); for (int i = 0; i < p.n(k, id); i++) { INode* z = p.node(k, id, i); s += L" "; s += z ? z->GetName() : L"-"; } s += L"\n"; };
  auto nums = [&](const wchar_t* t, int k, int id) { s += t; s += fmt(L" %d:", p.n(k, id)); for (int i = 0; i < p.n(k, id); i++) s += fmt(L" %g", p.F(k, id, -1, i)); s += L"\n"; };
  nodes(L"sources", FB_GEOM, 5); nums(L"prob", FB_GEOM, 21); nums(L"scale", FB_GEOM, 26); nodes(L"surfaces", FB_SURF, 12); nodes(L"areas", FB_AREA, 17); nums(L"incexc", FB_AREA, 19); nums(L"artype", FB_AREA, 18); nodes(L"paths", FB_DIST, 29);
  s += fmt(L"seed %d mode %d edit %d camlimit %d divers %d map %s px %dx%d units %g x %g lock %d thr %d coll %d radius %g\n", p.I(FB_GEN, 1), p.I(FB_DIST, 28), p.I(FB_EDIT, 0), p.I(FB_CAM, 1), p.I(FB_DIST, 17), p.S(FB_DIST, 25).c_str(), p.I(FB_DIST, 13), p.I(FB_DIST, 14), p.F(FB_DIST, 0), p.F(FB_DIST, 1), p.I(FB_DIST, 2), p.I(FB_DIST, 6), p.I(FB_DIST, 9), p.F(FB_DIST, 5));
  s += fmt(L"rot %d z %g %g x %g %g y %g %g | scale %d x %g %g z %g %g lock %d | dir %g slope %d %g %g alt %d %g %g\n", p.I(FB_XF, 10), p.Deg(FB_XF, 2), p.Deg(FB_XF, 3), p.Deg(FB_XF, 15), p.Deg(FB_XF, 14), p.Deg(FB_XF, 17), p.Deg(FB_XF, 16), p.I(FB_XF, 11), p.F(FB_XF, 5), p.F(FB_XF, 4), p.F(FB_XF, 7), p.F(FB_XF, 6), p.I(FB_XF, 8), p.F(FB_SURF, 16), p.I(FB_SURF, 4), p.Deg(FB_SURF, 6), p.Deg(FB_SURF, 5), p.I(FB_SURF, 1), p.F(FB_SURF, 3), p.F(FB_SURF, 2)); return s; }
class ProbeIF : public FPStaticInterface { public: DECLARE_DESCRIPTOR(ProbeIF) enum { fnDump, fnForest }; BEGIN_FUNCTION_MAP FN_1(fnDump, TYPE_STRING, dump, TYPE_REFTARG) FN_1(fnForest, TYPE_STRING, forest, TYPE_REFTARG) END_FUNCTION_MAP
  const MCHAR* forest(ReferenceTarget* r) { s = forestText(r); return s.c_str(); }
  std::wstring s; const MCHAR* dump(ReferenceTarget* r) { s.clear(); std::set<void*> q; dumpR(r, s, 0, q); return s.c_str(); } };
static ProbeIF probeIF(Interface_ID(0x5a1b33c1, 0x1234aa01), _T("SkyProbe"), 0, nullptr, FP_CORE, ProbeIF::fnDump, _T("dump"), 0, TYPE_STRING, 0, 1, _T("target"), 0, TYPE_REFTARG, ProbeIF::fnForest, _T("forest"), 0, TYPE_STRING, 0, 1, _T("target"), 0, TYPE_REFTARG, p_end);
class ProbeCD : public ClassDesc2 { public: int IsPublic() override { return 0; } void* Create(BOOL) override { return nullptr; } const TCHAR* ClassName() override { return _T("SkyProbeU"); } const TCHAR* NonLocalizedClassName() override { return _T("SkyProbeU"); } SClass_ID SuperClassID() override { return UTILITY_CLASS_ID; } Class_ID ClassID() override { return Class_ID(0x5a1b33c1, 0x77); } const TCHAR* Category() override { return _T(""); } };
static ProbeCD pcd;
BOOL WINAPI DllMain(HINSTANCE h, ULONG r, LPVOID) { if (r == DLL_PROCESS_ATTACH) { hInstance = h; MaxSDK::Util::UseLanguagePackLocale(); } return TRUE; }
extern "C" { __declspec(dllexport) const TCHAR* LibDescription() { return _T("SkyProbe"); } __declspec(dllexport) int LibNumberClasses() { return 1; } __declspec(dllexport) ClassDesc* LibClassDesc(int) { return &pcd; } __declspec(dllexport) ULONG LibVersion() { return VERSION_3DSMAX; } __declspec(dllexport) int LibInitialize() { return 1; } }
