// 3ds Max 2018~2022의 SDK에서도 같은 소스를 빌드하기 위한 이름 맞춤. 2023부터는 아무것도 바꾸지 않는다
#pragma once
#include <maxversion.h>
#include <notify.h>
// 이름을 돌려주는 함수에 '번역한 이름인지'를 묻는 인자가 생긴 것은 2022부터다
#if MAX_PRODUCT_YEAR_NUMBER >= 2022
#define MX_LOC , bool
#define MX_LOC1 bool
#define MX_CONST const
#define MX_OV override
#define MX_EN , false
#define MX_EN1 false
#define MX_SRC MAXScript::ScriptSource::NonEmbedded,
#else
#define MX_LOC
#define MX_LOC1
#define MX_CONST
#define MX_OV
#define MX_EN
#define MX_EN1
#define MX_SRC
#define GetSystemUnitInfo GetMasterUnitInfo
#endif
// 2021부터 SDK에 있는 이름
#if MAX_PRODUCT_YEAR_NUMBER < 2021
#define PHYSICALMATERIAL_CLASS_ID Class_ID(0x3d6b1cec, 0xdeadc001)
#define NOTIFY_FILE_POST_MERGE3 NOTIFY_FILE_POST_MERGE
#endif
// 뷰포트에서 물체를 그래픽 카드의 인스턴스로 그리는 기능은 2023부터 있다. SKY_OLDVIEW는 새 버전에서 예전 방식을 시험할 때만 정의한다
#if MAX_PRODUCT_YEAR_NUMBER >= 2023 && !defined(SKY_OLDVIEW)
#define SKY_GPUVIEW 1
#else
#define SKY_GPUVIEW 0
#endif
