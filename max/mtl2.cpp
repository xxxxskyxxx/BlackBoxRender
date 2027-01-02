// 광선마다 다른 재질(BlackBoxRaySwitch)과 그림자만 받는 재질(BlackBoxMatte)
#include "sky.h"
class SkySwitch; class SkyMatte;
template <class Self> class SmallCD : public ClassDesc2 { public: SkyEntry en; SkyCompat co; const TCHAR* nm; Class_ID cid;
  SmallCD(const TCHAR* n, Class_ID c) : nm(n), cid(c) { en.d = this; en.cat = _M("Materials\\BLACK BOX RENDER"); co.Init(*this); } FPInterface* GetInterface(Interface_ID i) override { return i == IMATERIAL_BROWSER_ENTRY_INFO_INTERFACE ? &en : ClassDesc2::GetInterface(i); }
  int IsPublic() override { return TRUE; } void* Create(BOOL loading) override; const TCHAR* ClassName() override { return nm; } const TCHAR* NonLocalizedClassName() MX_OV { return nm; }
  SClass_ID SuperClassID() override { return MATERIAL_CLASS_ID; } Class_ID ClassID() override { return cid; } const TCHAR* Category() override { return _T("BLACK BOX RENDER"); } const TCHAR* InternalName() override { return nm; } HINSTANCE HInstance() override { return hInstance; } };
static SmallCD<SkySwitch> cdSwitch(_T("BlackBoxRaySwitch"), SKYSWITCH_CID); ClassDesc2* descSkySwitch() { return &cdSwitch; }
static SmallCD<SkyMatte> cdMatte(_T("BlackBoxMatte"), SKYMATTE_CID); ClassDesc2* descSkyMatte() { return &cdMatte; }
SW_BLOCK(&cdSwitch, 0);
MT_BLOCK(&cdMatte, 0);

// 값 블록 하나만 가진 작은 재질의 공통 부분
class SmallMtl : public Mtl { public:
  IParamBlock2* pb = nullptr; ClassDesc2* cd; Class_ID cid; const TCHAR* nm; Interval iv = FOREVER;
  SmallMtl(ClassDesc2* c, Class_ID i, const TCHAR* n, BOOL loading) : cd(c), cid(i), nm(n) { if (!loading) cd->MakeAutoParamBlocks(this); }
  void DeleteThis() override { delete this; } Class_ID ClassID() override { return cid; } SClass_ID SuperClassID() override { return MATERIAL_CLASS_ID; } void GetClassName(MSTR& s MX_LOC) MX_CONST override { s = nm; }
  ParamDlg* CreateParamDlg(HWND hw, IMtlParams* imp) override { return cd->CreateParamDlgs(hw, imp, this); }
  void Update(TimeValue t, Interval& valid) override { Interval v = FOREVER; for (int i = 0; i < NumSubMtls(); i++) if (Mtl* m = GetSubMtl(i)) m->Update(t, v); if (pb) pb->GetValidity(t, v); iv = v; valid &= v; }
  void Reset() override { cd->Reset(this, TRUE); cd->MakeAutoParamBlocks(this); } Interval Validity(TimeValue t) override { Interval v = FOREVER; Update(t, v); return v; }
  int NumParamBlocks() override { return 1; } IParamBlock2* GetParamBlock(int i) override { return i == 0 ? pb : nullptr; } IParamBlock2* GetParamBlockByID(BlockID id) override { return pb && pb->ID() == id ? pb : nullptr; }
  int NumRefs() override { return 1; } RefTargetHandle GetReference(int i) override { return i == 0 ? pb : nullptr; } void SetReference(int i, RefTargetHandle r) override { if (i == 0) pb = (IParamBlock2*)r; }
  int NumSubs() override { return 1; } Animatable* SubAnim(int i) override { return i == 0 ? pb : nullptr; } MSTR SubAnimName(int MX_LOC) override { return _T("params"); }
  RefResult NotifyRefChanged(const Interval&, RefTargetHandle h, PartID&, RefMessage m, BOOL) override { if (m == REFMSG_CHANGE) { iv = NEVER; if (h == pb && pb) if (auto* d = pb->GetDesc()) d->InvalidateUI(pb->LastNotifyParamID()); } return REF_SUCCEED; }
  IOResult Save(ISave* s) override { s->BeginChunk(0x100); IOResult r = MtlBase::Save(s); s->EndChunk(); return r; } IOResult Load(ILoad* l) override { IOResult r; while (IO_OK == (r = l->OpenChunk())) { if (l->CurChunkID() == 0x100) r = MtlBase::Load(l); l->CloseChunk(); if (r != IO_OK) return r; } return IO_OK; }
  void SetAmbient(Color, TimeValue) override {} void SetDiffuse(Color, TimeValue) override {} void SetSpecular(Color, TimeValue) override {} void SetShininess(float, TimeValue) override {}
};

// ---------------------------------------------------------------- 광선별 재질: 카메라, GI·그림자, 반사, 굴절
class SkySwitch : public SmallMtl { public:
  SkySwitch(BOOL l) : SmallMtl(&cdSwitch, SKYSWITCH_CID, _T("BlackBoxRaySwitch"), l) {}
  RefTargetHandle Clone(RemapDir& r) override { SkySwitch* m = new SkySwitch(TRUE); *((MtlBase*)m) = *((MtlBase*)this); m->ReplaceReference(0, r.CloneRef(pb)); BaseClone(this, m, r); return m; }
  int NumSubMtls() override { return 4; } Mtl* GetSubMtl(int i) override { return pb && i >= 0 && i < 4 ? pb->GetMtl(SW_cameraMtl + i) : nullptr; } void SetSubMtl(int i, Mtl* m) override { if (pb && i >= 0 && i < 4) pb->SetValue(SW_cameraMtl + i, 0, m); }
  MSTR GetSubMtlSlotName(int i MX_LOC) override { static const TCHAR* n[4] = {_T("Camera"), _T("GI / Shadow"), _T("Reflection"), _T("Refraction")}; return i >= 0 && i < 4 ? n[i] : _T(""); }
  Mtl* cam() { return GetSubMtl(0); }
  Color GetAmbient(int i, BOOL b) override { Mtl* m = cam(); return m ? m->GetAmbient(i, b) : Color(.15f, .15f, .15f); } Color GetDiffuse(int i, BOOL b) override { Mtl* m = cam(); return m ? m->GetDiffuse(i, b) : Color(.5f, .5f, .5f); }
  Color GetSpecular(int i, BOOL b) override { Mtl* m = cam(); return m ? m->GetSpecular(i, b) : Color(.2f, .2f, .2f); } float GetShininess(int i, BOOL b) override { Mtl* m = cam(); return m ? m->GetShininess(i, b) : .3f; } float GetShinStr(int i, BOOL b) override { Mtl* m = cam(); return m ? m->GetShinStr(i, b) : .3f; }
  float GetXParency(int i, BOOL b) override { Mtl* m = cam(); return m ? m->GetXParency(i, b) : 0; } ULONG LocalRequirements(int s) override { Mtl* m = cam(); return m ? m->Requirements(s) : 0; }
  void Shade(ShadeContext& sc) override { if (Mtl* m = cam()) m->Shade(sc); } // 다른 렌더러에서는 카메라 재질로 그린다
  // 뷰포트는 카메라 재질의 모습을 쓴다
  BOOL SupportTexDisplay() override { return FALSE; } int VPDisplaySubMtl() override { return cam() ? 0 : -1; }
};

// ---------------------------------------------------------------- Matte: 그림자만 받는다
class SkyMatte : public SmallMtl { public:
  SkyMatte(BOOL l) : SmallMtl(&cdMatte, SKYMATTE_CID, _T("BlackBoxMatte"), l) {}
  RefTargetHandle Clone(RemapDir& r) override { SkyMatte* m = new SkyMatte(TRUE); *((MtlBase*)m) = *((MtlBase*)this); m->ReplaceReference(0, r.CloneRef(pb)); BaseClone(this, m, r); return m; }
  Color col() { return pb ? pb->GetColor(MT_color) : Color(.5f, .5f, .5f); }
  Color GetAmbient(int, BOOL) override { return col() * .3f; } Color GetDiffuse(int, BOOL) override { return col(); } Color GetSpecular(int, BOOL) override { return Color(0, 0, 0); }
  float GetShininess(int, BOOL) override { return 0; } float GetShinStr(int, BOOL) override { return 0; } float GetXParency(int, BOOL) override { return .5f; } // 뷰포트에서 반쯤 비쳐 보이게
  ULONG LocalRequirements(int) override { return MTLREQ_TRANSP; }
  void Shade(ShadeContext& sc) override { sc.out.c = Color(0, 0, 0); sc.out.t = Color(1, 1, 1); }
};
template <class Self> void* SmallCD<Self>::Create(BOOL l) { return new Self(l); }
