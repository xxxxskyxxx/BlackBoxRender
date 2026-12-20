// Forest Pack 물체의 값 묶음을 번호로 읽는다. Forest Pack이 없는 3ds Max에서는 값의 이름이 사라지고 번호와 형식만 남는다
// 번호는 Forest Pack 9.1.5에서 확인했다. 장면 변환(sceneconv.cpp)과 개발용 조사 도구(probe.cpp)가 같이 쓴다
#pragma once
#include <max.h>
#include <iparamb2.h>
#include <map>
#include <string>
#include <cmath>
enum { FB_GEN = 0, FB_DIST = 1, FB_AREA = 2, FB_CAM = 3, FB_SURF = 6, FB_XF = 7, FB_EDIT = 9, FB_GEOM = 10 }; // 값 묶음 번호
struct ForestPB {
  std::map<int, IParamBlock2*> b; TimeValue t;
  ForestPB(ReferenceTarget* r, TimeValue tm) : t(tm) { for (int i = 0; r && i < r->NumRefs(); i++) { RefTargetHandle q = r->GetReference(i); if (q && q->ClassID() == Class_ID(PARAMETER_BLOCK2_CLASS_ID, 0)) b.insert({(int)((IParamBlock2*)q)->ID(), (IParamBlock2*)q}); } }
  IParamBlock2* pb(int k, int id) const { auto i = b.find(k); return i != b.end() && i->second->IDtoIndex((ParamID)id) >= 0 ? i->second : nullptr; }
  int ty(int k, int id) const { IParamBlock2* p = pb(k, id); return p ? (int)p->GetParameterType((ParamID)id) : -1; }
  int n(int k, int id) const { IParamBlock2* p = pb(k, id); return p && is_tab(p->GetParameterType((ParamID)id)) ? p->Count((ParamID)id) : 0; }
  float F(int k, int id, float d = 0, int i = 0) const {
    IParamBlock2* p = pb(k, id); if (!p) return d; ParamType2 y = p->GetParameterType((ParamID)id); if (is_tab(y) && (i < 0 || i >= p->Count((ParamID)id))) return d;
    switch ((int)base_type(y)) { case TYPE_FLOAT: case TYPE_ANGLE: case TYPE_PCNT_FRAC: case TYPE_WORLD: case TYPE_COLOR_CHANNEL: return p->GetFloat((ParamID)id, t, i); case TYPE_INT: case TYPE_BOOL: case TYPE_RADIOBTN_INDEX: case TYPE_INDEX: case TYPE_TIMEVALUE: return (float)p->GetInt((ParamID)id, t, i); } return d; }
  float Deg(int k, int id) const { return F(k, id) * (ty(k, id) == TYPE_ANGLE ? 57.29578f : 1.f); }
  int I(int k, int id, int d = 0, int i = 0) const { return (int)floorf(F(k, id, (float)d, i) + .5f); }
  INode* node(int k, int id, int i) const { IParamBlock2* p = pb(k, id); return p && p->GetParameterType((ParamID)id) == TYPE_INODE_TAB && i >= 0 && i < p->Count((ParamID)id) ? p->GetINode((ParamID)id, t, i) : nullptr; }
  Texmap* T(int k, int id) const { return ty(k, id) == TYPE_TEXMAP ? pb(k, id)->GetTexmap((ParamID)id, t) : nullptr; }
  std::wstring S(int k, int id) const { int y = ty(k, id); if (y != TYPE_STRING && y != TYPE_FILENAME) return L""; const MCHAR* s = pb(k, id)->GetStr((ParamID)id, t); return s ? s : L""; } };
inline bool forestLike(Object* o, TimeValue t) { // 값 묶음과 값의 형식이 Forest Pack의 것과 같은가
  if (!o || o->SuperClassID() != GEOMOBJECT_CLASS_ID) return false; ForestPB p(o, t);
  return p.ty(FB_GEOM, 5) == TYPE_INODE_TAB && p.ty(FB_SURF, 12) == TYPE_INODE_TAB && p.ty(FB_AREA, 17) == TYPE_INODE_TAB && p.ty(FB_DIST, 0) == TYPE_WORLD && p.ty(FB_DIST, 13) == TYPE_INT && p.ty(FB_XF, 10) == TYPE_BOOL && p.ty(FB_XF, 11) == TYPE_BOOL; }
inline bool forestGone(Object* o, TimeValue t) { return o && o->ClassID().PartA() == 0xffffffff && forestLike(o, t); } // 플러그인이 없어 설정만 남은 Forest Pack 물체
