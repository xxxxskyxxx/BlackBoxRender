// SkyScatter의 '전체' 미리보기(scatview.cpp)
#pragma once
#include "sky.h"
#include <Graphics/IObjectDisplay2.h>
struct ScatView { struct Impl; Impl* d; bool ready = false; ScatView(); ~ScatView(); void clear(); void build(const ScatSet& s, TimeValue t, size_t showMax); bool items(const MaxSDK::Graphics::UpdateDisplayContext& c, MaxSDK::Graphics::UpdateNodeContext& n, MaxSDK::Graphics::IRenderItemContainer& out); };
