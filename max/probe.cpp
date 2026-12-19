// 값 묶음(ParamBlock2)을 글자로 뽑는 개발용 도구. 제품에는 넣지 않는다
#include <max.h>
#include <iparamb2.h>
#include <ifnpub.h>
#include <stdmat.h>
#include <imtl.h>
#include <AssetManagement/AssetUser.h>
#include <string>
#include <set>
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
      auto pb = (IParamBlock2*)q; auto ds = pb->GetDesc(); o += in + fmt(L" PB ref%d id=%d n=%d desc=%s cd=%s\n", i, pb->ID(), pb->NumParams(), ds && ds->int_name ? ds->int_name.data() : L"-", ds && ds->cd ? ds->cd->ClassName() : L"-");
      for (int k = 0; k < pb->NumParams(); k++) { ParamID id = pb->IndextoID(k); int t = pb->GetParameterType(id); o += in + fmt(L"  [%d] t%x ", id, t); if (ds) { auto pd = pb->GetParamDef(id); (void)pd; if (pd.int_name && pd.int_name[0]) { o += pd.int_name; o += L" "; } } o += L"= "; if (t & TYPE_TAB) { int n = pb->Count(id); o += fmt(L"#%d:", n); for (int j = 0; j < n && j < 12; j++) { one(pb, id, t, j, o); o += L","; } } else one(pb, id, t, 0, o); o += L"\n"; }
    } else o += in + fmt(L" ref%d sc=%x\n", i, (unsigned)q->SuperClassID());
  }
  for (int i = 0; i < r->NumRefs(); i++) { RefTargetHandle q = r->GetReference(i); if (!q) continue; if (q->ClassID() == Class_ID(PARAMETER_BLOCK2_CLASS_ID, 0)) { auto pb = (IParamBlock2*)q; for (int k = 0; k < pb->NumRefs(); k++) { RefTargetHandle z = pb->GetReference(k); if (z && (z->SuperClassID() == TEXMAP_CLASS_ID || z->SuperClassID() == MATERIAL_CLASS_ID)) dumpR((ReferenceTarget*)z, o, d + 1, seen); } } else if (q->SuperClassID() == TEXMAP_CLASS_ID || q->SuperClassID() == MATERIAL_CLASS_ID) dumpR((ReferenceTarget*)q, o, d + 1, seen); }
}
class ProbeIF : public FPStaticInterface { public: DECLARE_DESCRIPTOR(ProbeIF) enum { fnDump }; BEGIN_FUNCTION_MAP FN_1(fnDump, TYPE_STRING, dump, TYPE_REFTARG) END_FUNCTION_MAP
  std::wstring s; const MCHAR* dump(ReferenceTarget* r) { s.clear(); std::set<void*> q; dumpR(r, s, 0, q); return s.c_str(); } };
static ProbeIF probeIF(Interface_ID(0x5a1b33c1, 0x1234aa01), _T("SkyProbe"), 0, nullptr, FP_CORE, ProbeIF::fnDump, _T("dump"), 0, TYPE_STRING, 0, 1, _T("target"), 0, TYPE_REFTARG, p_end);
class ProbeCD : public ClassDesc2 { public: int IsPublic() override { return 0; } void* Create(BOOL) override { return nullptr; } const TCHAR* ClassName() override { return _T("SkyProbeU"); } const TCHAR* NonLocalizedClassName() override { return _T("SkyProbeU"); } SClass_ID SuperClassID() override { return UTILITY_CLASS_ID; } Class_ID ClassID() override { return Class_ID(0x5a1b33c1, 0x77); } const TCHAR* Category() override { return _T(""); } };
static ProbeCD pcd;
BOOL WINAPI DllMain(HINSTANCE h, ULONG r, LPVOID) { if (r == DLL_PROCESS_ATTACH) { hInstance = h; MaxSDK::Util::UseLanguagePackLocale(); } return TRUE; }
extern "C" { __declspec(dllexport) const TCHAR* LibDescription() { return _T("SkyProbe"); } __declspec(dllexport) int LibNumberClasses() { return 1; } __declspec(dllexport) ClassDesc* LibClassDesc(int) { return &pcd; } __declspec(dllexport) ULONG LibVersion() { return VERSION_3DSMAX; } __declspec(dllexport) int LibInitialize() { return 1; } }
