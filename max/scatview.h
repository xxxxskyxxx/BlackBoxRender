// SkyScatter의 '전체' 미리보기(scatview.cpp)
#pragma once
#include "sky.h"
#if SKY_GPUVIEW
#include <Graphics/IObjectDisplay2.h>
#endif
struct ScatView { struct Impl; Impl* d; bool ready = false; ScatView(); ~ScatView(); void clear(); void build(const ScatSet& s, TimeValue t, size_t showMax);
#if SKY_GPUVIEW
  bool items(const MaxSDK::Graphics::UpdateDisplayContext& c, MaxSDK::Graphics::UpdateNodeContext& n, MaxSDK::Graphics::IRenderItemContainer& out); };
#else
  void draw(GraphicsWindow* g); };
#endif
