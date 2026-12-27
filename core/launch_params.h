#pragma once
#include "mask_kernel.h"
struct LaunchParams { KScene S; KFilm F; unsigned long long handle; const uint32_t* tiles; int tw, spp, ss, regain; float* tileErr; float4 *pv0, *pv1, *pv2; KMask M; int s0; };
