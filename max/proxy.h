// SkyGI 프록시 파일과 물체
#pragma once
#include "sky.h"
#include <array>
struct ProxyData { float mm = 1; /* 저장할 때 1단위의 길이(mm) */ std::vector<float> P; std::vector<uint32_t> idx, N; std::vector<uint16_t> mat; std::vector<std::pair<int, std::vector<float>>> ch; };
bool saveProxy(const wstr& path, const ProxyData& d, wstr& err); bool loadProxy(const wstr& path, ProxyData& d, wstr& err); bool proxyHash(const wstr& path, uint64_t& h); uint64_t proxyHashOf(const ProxyData& d);
wstr proxyPath(IParamBlock2* p);
