# BLACK BOX RENDER 사용 설명서

버전 0.4 · 3ds Max 2018~2027용. [English](GUIDE.md)

BLACK BOX RENDER는 3ds Max 2018~2027용 GI 렌더러입니다. NVIDIA RTX 그래픽카드(드라이버 555 이상)로 렌더하고, 쓸 수 있는 카드가 없으면 CPU로 렌더합니다. 이 도움말은 화면의 한글 이름 옆 괄호에 영어 이름을 함께 적었습니다. MAXScript에서는 영어 이름을 씁니다.


## 처음 렌더하기

![](../installer/guide_img/w_main_ko.jpg)

*렌더 창. 위쪽에는 렌더 단추와 보기 고르기, 가운데에는 이미지, 오른쪽에는 보정·조명·채널·마스크·저장·설정 탭이 있습니다.*

1. Render Setup(F10)에서 Renderer를 <b>BLACK BOX RENDER</b>로 고릅니다.
2. Render를 누릅니다. BLACK BOX RENDER 렌더 창이 열리고 GPU로 <b>실시간 렌더</b>가 시작됩니다. 물체를 옮기거나 재질, 조명, 시점을 바꾸면 바로 따라옵니다.
3. BLACK BOX RENDER 창의 <b>최종 렌더 (Final Render)</b>를 누르면 최종 품질로 렌더합니다. 노이즈가 기준(기본 15%)에 이르면 저절로 멈추고 AI 디노이즈를 적용합니다.

BLACK BOX RENDER를 쓰는 동안 3ds Max 기본 렌더 창은 뜨지 않습니다. BLACK BOX RENDER 창은 3ds Max보다 늘 위에 있고, 3ds Max를 닫으면 함께 닫힙니다.

애니메이션 구간, Save File을 켠 렌더, 스크립트와 네트워크 렌더는 언제나 최종 렌더로 합니다. 3ds Max의 Render 단추로도 최종 렌더를 하려면 Render Setup &gt; Renderer의 <b>Render 단추 (Render Button)</b>을 바꾸세요.


## 한글과 영어 바꾸기

렌더 창 위쪽의 <b>EN</b>을 누르면 화면 전체가 영어로 바뀌고, <b>한글</b>을 누르면 돌아옵니다. Render Setup &gt; Renderer의 <b>English / 한국어</b> 단추도 같습니다. 그 위의 <b>렌더 창 보기 (Show the Render Window)</b>(렌더 창 보기) 단추는 렌더 창을 앞으로 가져옵니다. 렌더 창과 3ds Max의 BLACK BOX RENDER 패널이 함께 바뀌고, 다음에 켤 때도 그대로입니다. 3ds Max 자체의 메뉴, 물체 이름, 저장되는 파일·채널·레이어 이름은 바뀌지 않습니다.


## 렌더 크기

이미지 위쪽의 <b>비율 (Aspect)</b>에서 AI 그림·영상 도구가 받는 비율(1:1, 16:9, 9:16, 4:3, 3:4, 3:2, 2:3, 5:4, 4:5, 21:9, 9:21)을 고르고, <b>긴 변 (Longest Side)</b>에서 긴 변의 크기를 고르거나 직접 적습니다. 3ds Max Render Setup 창의 크기도 함께 바뀝니다. <b>실시간 크기 (Real-time Size)</b>는 실시간 화면의 크기만 제한합니다. 작을수록 빠르고, 최종 렌더의 크기는 그대로입니다.

실시간 화면에도 Post의 색 보정과 디노이즈가 바로 적용됩니다. 조명 목록(Lights), 채널(Channels), 마스크(Masks), 저장(Save)은 최종 렌더가 끝난 이미지에 씁니다.

<b>멈추기(Stop)</b>를 누르면 최종 렌더를 도중에 끝냅니다. 그때까지 계산한 것으로 노이즈를 제거해 최종 이미지와 채널을 만듭니다. 자동 저장은 하지 않습니다. <b>실시간 렌더</b>를 끌 때도 그때까지의 화면으로 최종 이미지를 만듭니다. BLACK BOX RENDER 창에서 실시간 렌더를 시작하면 3ds Max의 렌더 창은 뜨지 않습니다.


## 카메라 노출

기본값은 장면 카메라의 ISO, 셔터, 조리개로 밝기를 정하는 것입니다. 보기에 그런 값을 가진 카메라가 없으면 장면의 Physical Camera Exposure Control을 쓰고, 그것도 없으면 자동 노출을 씁니다. 자동, EV 직접 입력, ISO·조리개·셔터 직접 입력은 Render Setup에서 고릅니다. 너무 어둡거나 밝으면 EV를 얼마나 바꿔야 하는지 창에 알려 줍니다.


## PBR 재질 빠르게 넣기

1. BlackBoxMtl에서 <b>PBR 맵 불러오기... (Load PBR Maps...)</b>를 누릅니다.
2. 묶음에서 그림을 아무거나 하나 고릅니다. 같은 폴더에서 나머지 맵을 파일 이름으로 찾아 알맞은 칸에 넣습니다.
3. <b>반복 U / V (Repeat U / V)</b>와 <b>맵 각도 ° (Map Angle °)</b>은 한 번만 정하면 모든 맵에 함께 적용됩니다. 물체에 UV가 없으면 Projection을 <b>세 방향 (Triplanar)</b>로 바꿉니다.

알아보는 맵: 색, 거칠기(또는 광택), 금속, 법선(OpenGL·DirectX), 높이, AO, 투명, 발광, 반사, SSS, 그리고 한 장에 묶인 ORM/ARM. 다른 재질로 바꾸려면 같은 BlackBoxMtl에 다른 묶음을 불러오면 됩니다. 반복 설정은 그대로 남습니다.


### PBR 맵과 빠른 맵 (PBR Maps and Quick Maps)

| 옵션 | 설명 |
|---|---|
| **PBR 맵 불러오기... (Load PBR Maps...)** | PBR 그림 묶음을 한 번에 불러옵니다. |
| **AO 맵 사용 (Use AO map)** | AO 맵을 색에 곱합니다. 렌더가 이미 구석 어둠을 계산하므로 보통은 끕니다. 켠 뒤 묶음을 다시 불러오면 적용됩니다. |
| **Use height + normal** | 법선 맵이 있어도 높이 맵을 함께 씁니다. 켠 뒤 다시 불러옵니다. |
| **반복 U / V (Repeat U / V)** | 가로·세로 반복 횟수 |
| **맵 각도 ° (Map Angle °)** | 맵을 돌리는 각도 |
| **입히기 (Projection)** | UV coordinates는 물체의 UV를, Triplanar는 세 방향에서 비추는 방식을 씁니다. Triplanar는 UV가 필요 없습니다. |
| **세 방향 크기 (Tri. Size)** | Triplanar에서 그림 한 장이 차지하는 크기 |
| **AO / 때 / 모서리 닳음 / 색 보정 (AO / Dirt / Edge Wear / Color Correct)** | 지금 색 맵 위에 구석 음영, 때, 닳은 모서리, 색 보정을 얹습니다. 다시 누르면 뺍니다. |


## 재질: BlackBoxMtl

![](../installer/guide_img/r_mtl.jpg)

*모두 BlackBoxMtl 하나로 만든 재질입니다. 왼쪽부터 무광, 유광, 금속(금), 유리, 코팅(자동차 도장), 속 산란(왁스).*

![](../installer/guide_img/p_mtl_ko.png)

*재질 편집기의 BlackBoxMtl. 칸을 모두 펼친 모습이며, 아래 표가 칸마다 옵션을 설명합니다.*


### BlackBoxMtl 기본 (BlackBoxMtl Basic)

![](../installer/guide_img/r_rough.jpg)

*거칠기 0, 0.15, 0.3, 0.6, 1. 값이 클수록 반사가 흐려집니다.*

![](../installer/guide_img/r_metal.jpg)

*금속을 1로 올렸을 때의 거칠기 0, 0.15, 0.3, 0.6, 1.*

| 옵션 | 설명 |
|---|---|
| **빠른 재질 (Quick Mtl)** | 유리, 금속, 나무, 천, 피부 등 준비된 재질 값. 맨 위의 Default는 값을 처음 만든 재질로 되돌립니다(Base·Bump·Normal·Displacement·Opacity 맵과 층은 남김). |
| **색상 (Color)** | 표면 색. 옆의 칸은 맵을 섞는 양과 맵입니다. |
| **표면 기준 (Surface)** | 아래 값을 거칠기(0 매끈)로 볼지 광택(1 매끈)으로 볼지 정합니다. |
| **거칠기/광택 (Rough/Gloss)** | 거칠기 또는 광택 값 |
| **금속 (Metalness)** | 1이면 금속 |
| **반사 (Reflection)** | 반사 세기 |
| **IOR** | 굴절률. 보통 1.5, 물 1.33 |
| **금속 가장자리 (Metal Edge)** | 금속을 비스듬히 볼 때 가장자리 색 |


### 무작위 (재질 전체) (Randomize (whole material))

재질의 모든 맵을 함께 움직입니다. 색·거칠기·법선이 서로 어긋나지 않습니다.

| 옵션 | 설명 |
|---|---|
| **달라지는 단위 (Vary By)** | 무엇마다 다르게 할지: Each object(물체), Each element(덩어리), Each material ID(재질 번호), Each texture repeat(무늬 한 칸) |
| **이동 U / V (Shift U / V)** | 가로·세로로 무작위 이동하는 폭. 1이면 그림 한 장만큼 |
| **회전 ° (Rotation °)** | 무작위 회전 폭 |
| **90°씩만 (90° steps only)** | 90도 단위로만 돌립니다. 타일에 알맞습니다. |
| **크기 ± % (Size ± %)** | 크기를 무작위로 바꾸는 폭 |
| **경계 섞기 (Edge Blend)** | Each texture repeat에서 칸 사이 이음매를 섞는 폭 |
| **색조/채도 ± (Hue / Sat. ±)** | 색상·채도를 무작위로 바꾸는 폭 |
| **밝기/감마 ± (Bright/Gam ±)** | 밝기·감마를 무작위로 바꾸는 폭 |
| **씨앗값 (Seed)** | 숫자를 바꾸면 다른 무작위 배치가 나옵니다. |


### 속 산란 (SSS) (Subsurface Scattering (SSS))

빛이 표면 안으로 들어갔다 나오는 피부, 왁스, 우유, 대리석에 씁니다. 닫힌 물체에서 바르게 나옵니다.

| 옵션 | 설명 |
|---|---|
| **SSS (피부, 왁스) (SSS)** | 표면 아래 산란의 양 |
| **반경 mm (Radius mm)** | 빛이 안에서 퍼지는 거리(mm). 피부는 8 정도 |
| **산란 색 (Scatter Color)** | 색마다 퍼지는 거리. 피부는 붉은색이 가장 멀리 갑니다. |


### 투명과 유리 (Transparency and Glass)

| 옵션 | 설명 |
|---|---|
| **투명도 (Transparency)** | 유리처럼 비치는 정도 |
| **유리 색 (Glass Color)** | 유리 색 |
| **흡수 색 (Absorb Color)** | 두꺼울수록 짙어지는 색 |
| **흡수 거리 (Absorb Dist.)** | 그 색에 이르는 두께. 0이면 쓰지 않습니다. |
| **얇은 유리 (창) (Thin glass (window))** | 두께 없는 창유리로 계산합니다. 빠르고 노이즈가 적습니다. |
| **불투명도 (Opacity)** | 잘라낸 모양(나뭇잎, 철망)에 쓰는 불투명도 |


### 반투과 (커튼, 잎, 종이) (Translucency (curtain, leaf, paper))

| 옵션 | 설명 |
|---|---|
| **반투과 (Translucency)** | 뒤에서 온 빛이 비치는 정도. 커튼, 잎, 종이에 씁니다. |
| **반투과 색 (Transl. Color)** | 비쳐 나온 빛의 색 |


### 코팅, 천 광택, 결 반사 (Coat, Sheen, Anisotropy)

| 옵션 | 설명 |
|---|---|
| **코팅 (Coat)** | 위에 얹힌 투명한 막(바니시, 자동차 도장) |
| **코팅 거칠기 (Coat Rough.)** | 막의 거칠기 |
| **코팅 IOR (Coat IOR)** | 막의 굴절률 |
| **천 광택 (Sheen)** | 천의 가장자리에 도는 보송한 빛 |
| **천 광택 색 (Sheen Color)** | 그 빛의 색 |
| **천 거칠기 (Sheen Rough.)** | 그 빛이 퍼지는 정도 |
| **결 반사 (Anisotropy)** | 결이 있는 금속처럼 반사를 한쪽으로 늘입니다. |
| **결 각도 (Aniso Angle)** | 늘이는 방향 |


### 요철 (Bump)

| 옵션 | 설명 |
|---|---|
| **높이 맵 (Height Map)** | 높이 맵. 숫자는 검정과 흰색의 높이 차이(mm) |
| **노멀 맵 (Normal Map)** | 법선 맵과 세기 |
| **DirectX 방식 (DirectX style)** | 법선 맵이 DirectX 방식일 때 켭니다. 울퉁불퉁함이 거꾸로 보이면 바꿔 보세요. |
| **빨강 뒤집기 (Flip red)** | 좌우 방향을 뒤집습니다. |


### 발광 (Emission)

| 옵션 | 설명 |
|---|---|
| **발광 (Emission)** | 스스로 내는 빛의 세기. 1은 화면의 흰색(자동 노출을 껐을 때) |
| **발광 색 (Emit Color)** | 내는 빛의 색 |
| **조명 그룹 (Light Group)** | 렌더 뒤 따로 조절할 조명 그룹 번호 |


### 간접광 (GI) (Global Illumination (GI))

재질 하나의 간접광만 조절합니다. 두 값 모두 1이 실제와 같습니다. 조명에서 바로 오는 빛과 Emission에는 영향을 주지 않습니다.

| 옵션 | 설명 |
|---|---|
| **주는 GI (Give GI)** | 이 재질이 반사하거나 투과해서 다른 물체를 비추는 빛의 양. 안에 조명이 든 간판이나 전등갓이 주변 벽을 더 밝히게 할 때 올립니다. 이 재질 자체의 밝기는 거의 그대로입니다. |
| **받는 GI (Receive GI)** | 이 재질이 다른 물체에서 받는 간접광의 양. 어두운 벽을 밝히려면 올리고, 간접광을 덜 받게 하려면 내립니다. |
| **색 번짐 (Color Bleed)** | 색 번짐. 이 재질의 색이 다른 물체에 튀는 빛에 얼마나 묻어가는지입니다. 1은 렌더 설정의 GI 색 번짐 줄이기를 그대로 따르고, 0은 회색 빛만 튀어서 빨간 소파나 초록 벽이 방을 물들이지 않습니다. 이 재질 자체의 모습은 그대로입니다. |

어두운 면은 빛을 거의 반사하지 않아서 검은 벽에는 10~30 정도가 필요할 수 있습니다. 값이 크면 노이즈도 더 잘 보입니다.


### 코스틱과 둥근 모서리 (Caustics and Rounded Edges)

| 옵션 | 설명 |
|---|---|
| **반사·굴절 코스틱 만들기 (Caustics from reflection and refraction)** | 이 재질이 반사하거나 굴절시킨 빛이 주변 물체에 만드는 밝은 무늬(코스틱)를 그립니다. 유리, 물, 거울, 광택 금속에 씁니다. 이것만 켜면 됩니다. 렌더 전에 조명에서 빛을 한 번 쏘아 모으므로 빠르고 깨끗하며 실제와 비슷합니다. 켠 물체는 진짜 그림자가 생기고 그 안에 밝은 무늬가 나옵니다. 최종 렌더에 나오고 실시간 렌더에는 나오지 않습니다. |
| **모서리 반지름 (Edge Radius)** | 날카로운 모서리가 이 반지름만큼 둥글게 보이고 빛을 받습니다. 모델은 바뀌지 않습니다. 0이면 끕니다. |
| **둥글게 (Round)** | Edges of each object: 물체마다 자기 모서리만 둥글게. Also between objects of this material: 이 재질을 쓰는 물체끼리 닿거나 겹친 자리도 한 덩어리처럼 부드럽게 이어집니다. |


### 겹친 재질 (Layered Materials)

| 옵션 | 설명 |
|---|---|
| **레이어 1 / 2 / 3 (Layer 1 / 2 / 3)** | 위에 겹칠 재질 |
| **강도 (Amount)** | 겹치는 양과 마스크 맵 |


### BlackBoxRaySwitch (광선마다 다른 재질)

![](../installer/guide_img/p_raysw_ko.png)

*BlackBoxRaySwitch의 설정.*

재질 목록의 Materials &gt; BLACK BOX RENDER에 있습니다. 빈 칸은 Camera 재질을 씁니다.

| 옵션 | 설명 |
|---|---|
| **Camera** | 카메라에 바로 보이는 재질 |
| **GI / 그림자 (GI / Shadow)** | 다른 면에 튀기는 빛과 드리우는 그림자에 쓰는 재질. 빨간 소파에 회색 GI 재질을 넣으면 벽이 빨갛게 물들지 않습니다. |
| **반사 (Reflection)** | 거울이나 반짝이는 면에 비친 모습 |
| **굴절 (Refraction)** | 유리나 물 너머로 보이는 모습 |


### BlackBoxMatte (그림자만 받는 투명한 바닥)

![](../installer/guide_img/p_matte_ko.png)

*BlackBoxMatte의 설정.*

사진이나 배경 그림을 대신하는 바닥·벽에 씁니다. 카메라에는 뒤의 배경과 그 위에 드리운 그림자만 보이고, 나머지는 알파가 비어 있어 사진 위에 바로 합성할 수 있습니다.

| 옵션 | 설명 |
|---|---|
| **그림자 (Shadow)** | 그림자의 진하기. 0이면 그림자도 보이지 않습니다. |
| **색상 (Color)** | 다른 물체에 튀기는 빛과 반사에 비친 모습에 쓰는 색 |


## 스마트 맵

재질 편집기에서 다른 맵처럼 골라 넣습니다. 랜덤, AO, SSS는 렌더와 재질 견본에 나타나고, 뷰포트에는 원본 그림만 보입니다.


### BlackBoxAO / BlackBoxDirt

![](../installer/guide_img/p_ao_ko.png)

*BlackBoxAO의 설정.*

![](../installer/guide_img/p_dirt_ko.png)

*BlackBoxDirt의 설정.*

BlackBoxAO는 구석과 트인 곳을 두 색으로 나누고, BlackBoxDirt는 여기에 얼룩을 섞어 때나 닳은 자국을 만듭니다.

| 옵션 | 설명 |
|---|---|
| **가린 곳 / 때 (Occluded / Dirt)** | 가려진 곳(때)의 색이나 맵 |
| **트인 곳 / 깨끗한 곳 (Unoccluded / Clean)** | 트인 곳(깨끗한 곳)의 색이나 맵 |
| **위치 (Where)** | Corners and contacts는 구석, Edges (worn look)는 튀어나온 모서리, Both는 둘 다 |
| **거리 (Distance)** | 얼마나 떨어진 면까지 볼지. 크면 넓게 퍼집니다. |
| **세기 (Strength)** | 세기 |
| **줄어드는 정도 (Falloff)** | 멀어질수록 옅어지는 정도 |
| **퍼짐 (Spread)** | 1이면 사방을, 작으면 정면만 살핍니다. |
| **위/아래 쏠림 (Up/Down Bias)** | 위쪽이나 아래쪽으로 치우치게 합니다. |
| **얼룩 (Breakup)** | 얼룩으로 고르지 않게 만드는 양(BlackBoxDirt) |
| **얼룩 크기 (Breakup Size)** | 얼룩 크기(BlackBoxDirt) |
| **샘플 (Samples)** | 많을수록 깨끗하고 느립니다. |
| **같은 물체만 (Only the same object)** | 다른 물체와 닿은 곳은 빼고 같은 물체만 봅니다. |


### BlackBoxColorCorrect

![](../installer/guide_img/p_colorcorrect_ko.png)

*BlackBoxColorCorrect의 설정.*

| 옵션 | 설명 |
|---|---|
| **색상 / 맵 (Color / Map)** | 보정할 색이나 맵 |
| **쓸 채널 (Use Channel)** | 한 채널만 뽑아 흑백으로 씁니다. |
| **색조 ° (Hue °)** | 색상 돌리기 |
| **채도 (Saturation)** | 채도 |
| **밝기 (Brightness)** | 밝기 |
| **대비 (Contrast)** | 대비 |
| **감마 (Gamma)** | 중간 밝기 |
| **물들이기 (Tint)** | 곱해서 물들이는 색 |
| **강도 (Amount)** | 보정을 섞는 양 |
| **반전 (Invert)** | 반전 |


### BlackBoxUVRandom

![](../installer/guide_img/p_uvrandom_ko.png)

*BlackBoxUVRandom의 설정.*

맵 한 장을 물체나 칸마다 다르게 밀고 돌려서 반복이 눈에 띄지 않게 합니다.

| 옵션 | 설명 |
|---|---|
| **맵 (Map)** | 움직일 맵 |
| **달라지는 단위 (Vary By)** | 무엇마다 다르게 할지 |
| **이동 U (Shift U)** | 가로로 이동하는 폭 |
| **이동 V (Shift V)** | 세로로 이동하는 폭. 나뭇결은 한쪽만 키우면 자연스럽습니다. |
| **회전 ° (Rotation °)** | 회전 폭 |
| **90°씩만 (90° steps only)** | 90도 단위로만 회전 |
| **크기 최소/최대 (Size Min/Max)** | 가장 작은 배율과 가장 큰 배율 |
| **U 뒤집기 / V 뒤집기 (Flip U / Flip V)** | 절반을 좌우·상하로 뒤집습니다. |
| **경계 섞기 (Edge Blend)** | 칸 사이 이음매를 섞는 폭 |
| **씨앗값 (Seed)** | 무작위 배치 번호 |
| **입히기 / 세 방향 크기 (Projection / Tri. Size)** | UV 없이 세 방향에서 비추기와 그 크기 |


### BlackBoxAutoTile

![](../installer/guide_img/p_autotile_ko.png)

*BlackBoxAutoTile의 설정.*

![](../installer/guide_img/r_autotile.jpg)

*같은 맵을 그대로 반복한 것(왼쪽)과 BlackBoxAutoTile을 거친 것(오른쪽).*

타일처럼 반복되는 무늬를 없애는 맵입니다. 맵 조각을 불규칙한 자리와 각도로 놓고, 조각의 가장자리는 투명하게 흐려져 이웃 조각과 섞입니다. 그림 맵과 재질 슬롯 사이에 넣어 쓰고, 색·거칠기·범프·노멀 맵에 모두 쓸 수 있습니다. 한 점에서 맵을 세 번까지(XYZ 모든 방향에서는 아홉 번까지) 읽으므로 그냥 맵보다 조금 느립니다.

| 옵션 | 설명 |
|---|---|
| **맵 (Map)** | 반복을 없앨 맵 |
| **가장자리 부드러움 (Edge Softness)** | 조각 가장자리가 흐려지는 정도. 0에 가까우면 경계가 또렷하고 1이면 넓게 섞입니다. |
| **조각 크기 (Piece Size)** | 조각의 크기. 1이면 맵 한 장쯤입니다. |
| **불규칙한 위치 (Random position)** | 조각마다 맵의 다른 곳을 보여 줍니다. |
| **회전 ± ° (Rotation ± °)** | 조각마다 돌리는 폭. 180이면 모든 방향, 0이면 돌리지 않습니다. 나뭇결처럼 방향이 있는 맵은 작게 둡니다. |
| **크기 최소/최대 (Size Min/Max)** | 조각마다 다르게 할 배율의 범위 |
| **씨앗값 (Seed)** | 무작위 배치 번호 |
| **입히기 (Projection)** | All directions XYZ는 UV 없이 입힙니다. 평면 물체는 그 평면에, 입체 물체는 XYZ 모든 방향에서 입힙니다. UV coordinates는 물체의 UV를 따릅니다. |
| **맵 크기 (Map Size)** | All directions XYZ에서 맵 한 장이 차지하는 크기 |


### BlackBoxBitmap

![](../installer/guide_img/p_bitmap_ko.png)

*BlackBoxBitmap의 설정. 칸을 모두 펼친 모습입니다.*

꽂힌 자리를 알아보는 그림 맵입니다. 맵 목록의 Maps &gt; BLACK BOX RENDER에 있습니다. 색 슬롯에서는 sRGB 색으로, Normal에서는 선형으로, 거칠기·범프·디스플레이스먼트 같은 값 슬롯에서는 선형 흑백으로 읽으므로 감마를 따로 맞추지 않아도 됩니다. View Image 아래 줄에 어떻게 읽었는지 나옵니다. 롤아웃은 BlackBoxBitmap Image, Tiling and Rotation, Random Placement and Color, Color Correction, Levels 차례입니다.

| 옵션 | 설명 |
|---|---|
| **감마 (Gamma)** | Auto는 슬롯에 따라 정합니다. 직접 sRGB나 선형으로 고를 수도 있습니다. |
| **흑백 (Gray)** | Auto는 값 슬롯에서 흑백으로 바꿉니다. Always gray는 늘 흑백 |
| **쓸 채널 (Use Channel)** | 한 채널만 씁니다. RGB로 두면 Opacity 칸에서는 투명한 곳이 있는 그림(PNG, TGA)의 알파를 읽어 저절로 오려집니다. 그런 그림의 색을 마스크로 쓰려면 Luminance를 고릅니다. |
| **노출 EV (Exposure EV)** | 그림의 밝기를 스톱 단위로 바꿉니다. +1은 두 배, -1은 절반. BlackBoxSun, 돔 조명, 환경의 HDRI 밝기를 맞출 때 씁니다. |
| **사용 방식 (Use As)** | Surface (UV)는 물체 표면에 입힐 때, Environment (360°)는 돔 조명이나 하늘의 HDRI로 쓸 때 |
| **Crop Start U/V, Crop Size U/V** | 그림의 일부만 쓸 때 시작 위치와 크기 |
| **U 반복 / V 반복 (Repeat in U / Repeat in V)** | 끄면 그 방향으로 한 번만 보입니다. |
| **반복 U / V (Repeat U / V)** | 반복 수. BlackBoxMtl의 반복 값을 바꾸면 재질 안의 모든 BlackBoxBitmap이 따라갑니다. |
| **위치 U / V (Offset U / V)** | 위치 이동 |
| **W 회전 ° (W Rotation °)** | 그림 회전 |
| **맵 채널 (Map Channel)** | 쓸 UV 채널 |
| **U 거울 (Mirror U)** | 가로 거울 반복 |
| **V 거울 (Mirror V)** | 세로 거울 반복 |
| **달라지는 단위 (Vary By)** | 무작위를 물체, 요소(덩어리), 폴리곤, 재질 번호, 텍스처 반복마다 다르게 |
| **회전 ± ° (Rotation ± °)** | 조각마다 이 각도 안에서 무작위로 돌립니다. |
| **색조 변화 ± ° (Vary Hue ± °)** | 조각마다 색조를 바꾸는 폭 |
| **채도 변화 ± (Vary Sat ±)** | 조각마다 채도를 바꾸는 폭 |
| **밝기 변화 ± (Vary Bright ±)** | 조각마다 밝기를 바꾸는 폭 |
| **색조 ° (Hue °)** | 색조 돌리기 |
| **채도 (Saturation)** | 채도 |
| **밝기 (Brightness)** | 밝기 |
| **대비 (Contrast)** | 대비 |
| **물들이기 (Tint)** | 곱해서 물들이는 색 |
| **반전 (Invert)** | 반전 |
| **입력 검정/흰색 (In Black/White)** | 입력 검정점과 흰점 |
| **중간 밝기 (Midtones)** | 중간 밝기 |
| **출력 검정/흰색 (Out Black/White)** | 출력 검정점과 흰점 |

<b>Image</b> 단추를 누르면 열리는 파일 선택 창에는 열기 단추 옆에 <b>북마크</b> 메뉴가 있습니다. 지금 폴더를 북마크에 추가하고, 북마크한 폴더로 바로 가고, 북마크에서 지울 수 있습니다. HDRI, IES, PBR 맵 파일을 고르는 창에도 같은 메뉴가 있고 북마크를 함께 씁니다. 색 보정(Color Correction)과 레벨(Levels)은 반복·회전(Tiling and Rotation) 위에 있습니다.

곡선은 아래 Output 롤아웃에서 Enable Color Map을 켜고 조절합니다. 뷰포트에는 반복과 색 보정이 반영된 그림이 보이고, 거칠기나 범프 맵도 그 맵에서 뷰포트 보기 단추를 누르면 보입니다. 무작위 배치와 무작위 색은 렌더에서만 나타납니다.

<b>조명에 끌어다 놓기</b>: 재질 편집기의 BlackBoxBitmap을 BlackBoxLight의 Texture, 또는 BlackBoxSun과 Background 롤아웃의 HDRI Map 칸이나 Choose HDRI... 단추 위에 끌어다 놓고 Instance를 고릅니다. 조명과 재질 편집기가 같은 맵을 쓰므로 노출이나 회전을 바꾸면 조명에도 바로 반영됩니다. HDRI Map에 맵이 있으면 HDRI 파일 대신 그 맵을 씁니다.


### BlackBoxNoise

3ds Max의 Noise 맵과 같은 무늬를 만드는 맵입니다. 렌더할 때 표면의 점마다 계산하므로 UV가 없어도 되고, 가까이서 봐도 흐려지지 않습니다.

| 옵션 | 설명 |
|---|---|
| **종류 (Type)** | Regular(보통), Fractal(프랙털), Turbulence(난류) |
| **크기 (Size)** | 무늬의 크기(장면 단위) |
| **레벨 (Levels)** | 프랙털과 난류에서 겹치는 세밀함의 단계 |
| **위상 (Phase)** | 무늬를 다른 모양으로 바꾸는 값 |
| **낮음 / 높음 (Low / High)** | 두 색이 갈리는 범위. 좁힐수록 경계가 또렷해집니다. |
| **색 1 / 색 2 (Color 1 / Color 2)** | 두 색. 칸에 맵을 넣으면 색 대신 맵을 씁니다. |
| **좌표 기준 (Measured In)** | 무늬를 물체, 월드, UV 가운데 무엇에 맞출지 정합니다. World는 여러 물체에 무늬가 이어집니다. |


### BlackBoxSmoke

3ds Max의 Smoke 맵과 같은 무늬를 만드는 맵입니다. 물결, 연기, 얼룩에 씁니다. 물이나 유리 재질의 Bump 칸에 넣으면 물결이 됩니다. 렌더할 때 표면의 점마다 계산하므로 UV가 없어도 되고, 가까이서 봐도 흐려지지 않습니다.

| 옵션 | 설명 |
|---|---|
| **크기 (Size)** | 무늬의 크기(장면 단위). 물결의 크기입니다. |
| **겹 수 (Detail Levels)** | 겹치는 세밀함의 단계. 줄이면 잔물결이 없어집니다. |
| **지수 (Exponent)** | 크게 하면 Color 1이 넓어집니다. |
| **위상 (Phase)** | 무늬가 흘러가듯 바뀝니다. |
| **색 1 / 색 2 (Color 1 / Color 2)** | 두 색. 칸에 맵을 넣으면 색 대신 맵을 씁니다. |
| **좌표 기준 (Measured In)** | 무늬를 물체, 월드, UV 가운데 무엇에 맞출지 정합니다. |


### BlackBoxMix

맵이나 색을 8층까지 쌓아 섞는 맵입니다. 맨 아래(Bottom) 위에 층을 차례로 덮습니다. 벽돌 위에 얼룩과 이끼를 얹거나, 두 나무 그림을 마스크로 섞을 때 씁니다. Base, Roughness, Bump, Normal 등 어느 맵 칸에나 넣을 수 있습니다.

| 옵션 | 설명 |
|---|---|
| **Layer 1~8** | 체크한 층만 씁니다. 맵을 넣으면 색 대신 맵을 씁니다. 4번부터는 More Mix Layers에 있습니다. |
| **마스크 (Mask)** | 흰 곳은 그 층이 보이고 검은 곳은 가려집니다. |
| **양 % (Amount %)** | 그 층이 보이는 정도 |
| **섞는 방식 (Blend Mode)** | 섞기, 곱하기, 더하기, 스크린, 오버레이 등 16가지. Normal 칸에서는 항상 섞기로 계산합니다. |
| **그림의 투명도 쓰기 (Use the transparency of images)** | PNG처럼 투명한 곳이 있는 그림은 그 부분에 아래층이 보입니다. Mix Output에 있습니다. |


### BlackBoxGradient

색 16개까지로 그라디언트를 만드는 맵입니다. 3ds Max의 Gradient, Gradient Ramp와 같은 그림이 나옵니다.

| 옵션 | 설명 |
|---|---|
| **모양 (Shape)** | 왼쪽에서 오른쪽, 아래에서 위, 원형, 상자, 대각선, 모서리, 양쪽 접기, 나선, 부채꼴, 격자. Another map은 다른 맵의 밝기를 색으로 바꿉니다. |
| **섞임 (Blend)** | 색 사이를 고르게(Linear), 부드럽게(Smooth), 끊어서(Hard steps) 잇습니다. |
| **Color 1~16** | 체크한 색만 씁니다. 숫자는 위치(%)입니다. 9번부터는 More Gradient Colors에 있습니다. |
| **뒤집기 / 고르게 놓기 (Reverse / Space Evenly)** | 색 순서를 뒤집거나 간격을 고르게 놓습니다. |
| **그라디언트 노이즈 (Gradient Noise)** | 경계를 불규칙하게 흩뜨립니다. Amount가 0이면 쓰지 않습니다. |

장면을 변환하거나 .bbscene으로 저장하면 3ds Max의 Noise, Gradient, Gradient Ramp가 이 두 맵으로 바뀝니다. 똑같이 옮길 수 없는 것(Gradient나 Gradient Ramp의 색 자리에 맵을 넣은 것, Lighting·Normal 종류, 출력 곡선을 쓴 것)은 원래 맵으로 남습니다.


### BlackBoxMultiTex

![](../installer/guide_img/p_multitex_ko.png)

*BlackBoxMultiTex의 설정.*

그림이나 색을 10개까지 넣고 물체·덩어리·타일마다 하나씩 골라 씁니다. 마루판, 벽돌, 책에 알맞습니다.

| 옵션 | 설명 |
|---|---|
| **이미지 여러 장 불러오기... (Load Several Images...)** | 그림 여러 장을 한 번에 넣습니다. |
| **Use** | 체크한 칸을 모두 쓸지, 한 칸만 쓸지 고릅니다. 한 칸을 고르면 체크를 풀지 않고도 그 색이나 맵 하나만 써 볼 수 있습니다. |
| **칸 1–10 (Slot 1–10)** | 쓸지 여부, 색, 맵. 맵이 있으면 색 대신 맵을 씁니다. |
| **달라지는 단위 (Vary By)** | Each tile은 아래 칸 나누기로 고릅니다. |
| **순서 (Order)** | Random은 무작위, In order는 차례대로 |
| **색조 ± ° (Hue ± °)** | 색상을 무작위로 바꾸는 폭 |
| **채도 ± (Saturation ±)** | 채도 폭 |
| **밝기 ± (Brightness ±)** | 밝기 폭 |
| **감마 ± (Gamma ±)** | 감마 폭 |
| **씨앗값 (Seed)** | 무작위 배치 번호 |
| **타일 수 U / V (Tiles U / V)** | Each tile에서 가로·세로로 나누는 칸 수 |
| **줄 어긋남 (Row Shift)** | 줄마다 옆으로 미는 양. 0.5면 벽돌 쌓기 |


## 조명: BlackBoxLight

![](../installer/guide_img/r_light.jpg)

*사각형 조명 하나로 비춘 장면. 왼쪽부터 기본값, 방향성 0.85(빛이 앞쪽으로 모임), 색온도 2800K.*

![](../installer/guide_img/p_light_ko.png)

*BlackBoxLight의 설정 패널(모양: 사각형).*

![](../installer/guide_img/p_light_dome_ko.png)

*모양을 돔으로 바꾼 패널. 배경 칸이 나타납니다.*

| 옵션 | 설명 |
|---|---|
| **켜기 (On)** | 켜기 |
| **모양 (Shape)** | Rectangle(사각), Disk(원판), Sphere(공), Dome(하늘 전체), Objects(선택된 물체), Cylinder(원기둥), Spline(스플라인) |
| **폭/지름 (Width/Dia.)** | 너비나 지름 |
| **길이 (Length)** | 길이 |
| **밝기 (Intensity)** | 세기 |
| **단위 (Units)** | 세기의 단위. Lumens는 전구에 적힌 값입니다. |
| **색 방식 (Color Mode)** | 색으로 정할지 색온도로 정할지 |
| **색상 (Color)** | 빛의 색 |
| **켈빈 (Kelvin)** | 색온도. 2700 전구색, 6500 주광색 |
| **텍스처 (Texture)** | 빛에 입힐 그림. Dome에는 HDRI를 넣습니다. |

<b>돔에 HDRI 넣기</b>: Shape을 Dome으로 바꾸고 Texture 단추에서 BlackBoxBitmap을 고르면 파일 선택 창이 바로 열립니다. 그림을 고르면 360° 구형 매핑으로 맞춰지고, 아직 값을 바꾸지 않은 돔은 그림의 밝기와 색 그대로 비추도록 세기도 1로 맞춰집니다.

고른 모양에 필요한 칸만 보입니다. Dome에는 Light Target과 Light Objects가 나오지 않습니다.


### 조명 타깃 (Light Target)

조명이 늘 타깃을 바라봅니다. 타깃을 옮기면 조명이 따라 돕니다.

| 옵션 | 설명 |
|---|---|
| **타깃 추가 / 타깃 빼기 (Add Target / Remove Target)** | 조명 앞쪽 면에 타깃을 놓거나 뺍니다. 조명 방향은 그대로입니다. |
| **타깃 선택 (Select Target)** | 타깃을 고릅니다. 옮기거나 3ds Max의 Align으로 다른 물체에 맞출 수 있습니다. |
| **비출 곳 찍기 (Click Where to Aim)** | 뷰에서 면을 누르면 그 자리를 비춥니다. |
| **물체에 맞추기... (Aim at Object...)** | 누른 물체의 가운데를 비춥니다. 물체나 조명을 옮겨도 계속 그 물체를 비춥니다. |


### 조명 물체 (Light Objects)

물체를 고르고 <b>Objects to Light</b> 명령을 실행하면 그 물체들이 조명이 됩니다. Lumens로 정하면 목록 전체를 합한 값입니다.

| 옵션 | 설명 |
|---|---|
| **물체 선택 (Pick Object)** | 화면에서 선택해 더합니다. |
| **빼기 (Remove)** | 고른 줄을 뺍니다. |
| **목록에서 선택... (Choose from List...)** | 목록에서 여러 개를 선택합니다. |
| **비우기 (Clear)** | 모두 뺍니다. |
| **물체 재질 유지 (Keep object material)** | 원래 재질 위에 빛을 더합니다. |


### 스플라인 조명 (Spline Light)

![](../installer/guide_img/p_light_spline_ko.png)

*모양을 스플라인으로 바꾸면 스플라인 조명 칸이 나타납니다.*

Shape를 Spline으로 고르면 고른 스플라인이 이 두께의 관 모양으로 빛납니다. 네온이나 LED 줄 조명에 알맞습니다. Lumens로 정하면 스플라인 전체를 합한 값입니다.

| 옵션 | 설명 |
|---|---|
| **스플라인 선택 (Pick Spline)** | 화면에서 스플라인을 선택해 더합니다. |
| **목록에서 선택... (Choose from List...)** | 목록에서 여러 개를 선택합니다. |
| **빼기 (Remove)** | 고른 줄을 뺍니다. |
| **비우기 (Clear)** | 모두 뺍니다. |
| **두께 (Thickness)** | 빛나는 관의 두께 |
| **열린 스플라인의 양끝도 빛내기 (Light the ends of open splines)** | 열린 스플라인의 양끝 뚜껑도 빛나게 합니다. 끄면 끝이 뚫린 관이 됩니다. 원처럼 닫힌 스플라인에는 끝이 없습니다. |


### 모양과 보이기 (Shape and Visibility)

| 옵션 | 설명 |
|---|---|
| **IES 밝기 (IES Brightness)** | IES 파일에 적힌 밝기에 곱하는 값 |
| **뷰의 IES 크기 cm (IES View Size cm)** | 뷰에 그리는 배광 모양의 크기. 빛은 바뀌지 않습니다. |
| **방향성 (Directional)** | 빛을 앞쪽으로 모으는 정도. 0이면 앞쪽 180도 전체로 퍼집니다. |
| **원뿔 각도 (Cone Angle)** | 빛이 퍼지는 각도. 180이면 제한 없음 |
| **부드러움 (Softness)** | 원뿔 경계가 부드러운 정도 |
| **양면 (Two-sided)** | 양면에서 빛을 냅니다. |
| **카메라에 보임 (Visible to camera)** | 끄면 렌더 화면에 조명 모양이 보이지 않습니다. 장면은 그대로 밝힙니다. |
| **반사에 보임 (Visible in reflections)** | 끄면 거울, 금속, 광택 재질에 조명과 하이라이트가 비치지 않습니다. |
| **굴절에 보임 (Visible in refractions)** | 끄면 유리처럼 빛이 굴절되는 재질 너머로 조명이 보이지 않습니다. |
| **조명 그룹 (Light Group)** | 그룹 번호(1–8). Light Mix를 그룹 번호로 바꿨을 때 씁니다. |
| **IES 파일 / IES 파일 고르기... (IES File / Choose IES File...)** | 조명 회사가 주는 배광 파일. 인테리어용 기본 파일 5개가 함께 설치되어 있고, 단추를 누르면 그 폴더가 먼저 열립니다: Spot 15(좁은 스폿), Downlight 36(일반 다운라이트), Flood 60(넓게 퍼지는 다운라이트), Scallop(벽에 호 모양을 그리는 등), Wall Up Down(위아래로 비추는 벽등). |

뷰포트에는 조명의 모양과 방향 화살표만 보입니다. Shape and Visibility의 <b>뷰에 크기와 각도 표시 (Show size and angle in views)</b>(뷰에 크기와 각도 표시)를 켜면 세기와 퍼지는 각도까지 보입니다. 이때 화살표는 빛의 방향, 옆으로 벌어진 선과 활 모양은 퍼지는 정도입니다. Directional이 0이면 앞쪽 180도 전체로 펼쳐지고, 올릴수록 좁아집니다. 길이는 세기, 선의 색은 조명의 색입니다. IES 파일을 넣으면 그 배광 모양이 조명 자리에 보입니다. 그려지는 크기는 <b>뷰의 IES 크기 cm (IES View Size cm)</b>(뷰의 IES 크기, 기본 30)에서 정하며 빛에는 영향이 없습니다.


## 해와 하늘: BlackBoxSun

![](../installer/guide_img/r_sun.jpg)

*태양 높이 60°, 25°, 6°. 해가 낮아질수록 그림자가 길어지고 빛이 붉어집니다.*

![](../installer/guide_img/p_sun_ko.png)

*BlackBoxSun의 설정 패널.*

| 옵션 | 설명 |
|---|---|
| **켜기 (On)** | 켜기 |
| **안개 / 안개 색 (Haze / Haze Color)** | 하늘 전체에 고르게 더하는 뿌연 빛과 그 색. 0이면 쓰지 않습니다. |
| **위치 (Position)** | Icon or Target(놓은 자리에서 타깃 쪽으로), Angles(방위와 높이), Date/Time(날짜와 장소) |
| **방위각 ° (Azimuth °)** | 해의 방위 |
| **고도 ° (Altitude °)** | 해의 높이 |
| **월 / 일 / 시 (Month / Day / Hour)** | 날짜와 시각 |
| **위도 / 경도 (Latitude / Longitude)** | 위도와 경도(기본값은 서울) |
| **시간대 (Time Zone)** | 표준시. 한국은 9 |
| **북쪽 ° (North °)** | 북쪽 방향 |
| **태양 세기 (Sun Power)** | 해의 세기 |
| **태양 크기 (Sun Size)** | 해의 크기. 크면 그림자가 부드럽습니다. |
| **태양 색 (Sun Color)** | 해에 물들일 색 |
| **하늘 세기 (Sky/HDRI Power)** | 하늘이나 HDRI의 세기 |
| **탁함 (Turbidity)** | 대기가 흐린 정도 |
| **땅 색 (Ground)** | 지평선 아래 색 |
| **태양 보임 / 하늘 보임 (Sun visible / Sky visible)** | 배경에 해와 하늘을 보일지 |
| **태양 그룹 / 하늘 그룹 (Sun Group / Sky Group)** | 해와 하늘의 조명 그룹 번호 |


### 태양 타깃 (Sun Target)

햇빛은 태양 아이콘에서 타깃 쪽으로 비칩니다. 아이콘이나 타깃을 옮기면 해의 방향이 바뀝니다. 단추는 조명의 타깃과 같습니다.

| 옵션 | 설명 |
|---|---|
| **타깃 추가 / 타깃 빼기 (Add Target / Remove Target)** | 지금 해의 방향 그대로 타깃을 놓거나 뺍니다. |
| **비출 곳 찍기 (Click Where to Aim)** | 뷰에서 누른 자리를 비춥니다. |
| **물체에 맞추기... (Aim at Object...)** | 누른 물체를 계속 비춥니다. |


### 하늘 HDRI (Sky HDRI)

HDRI 파일을 비워 두면 해에 맞는 하늘을 BLACK BOX RENDER가 만듭니다. HDRI를 고르면 그림 속에서 해를 찾아 해의 위치, 색, 세기를 맞춥니다. 흐린 날처럼 해가 뚜렷하지 않은 그림에서는 해를 쓰지 않습니다.

| 옵션 | 설명 |
|---|---|
| **HDRI 파일 / HDRI 고르기 (HDRI File / Choose HDRI...)** | .hdr, .exr 파일 |
| **만든 하늘 (Use Made Sky)** | HDRI를 빼고 만든 하늘을 씁니다. |
| **회전 ° (Rotation °)** | 그림과 해를 함께 돌립니다. |
| **태양 (Sun)** | 해를 HDRI에 맞출지, 직접 놓을지, 해 없이 HDRI만 쓸지 |
| **노출 EV (Exposure EV)** | HDRI의 밝기. 1 올리면 두 배 |
| **감마 (Gamma)** | HDRI의 중간 밝기와 대비 |
| **색상 (Color)** | HDRI에 물들일 색 |
| **색조 ° (Hue °)** | 색상 돌리기 |
| **채도 (Saturation)** | 채도. 0이면 흑백 |
| **흐림 ° (Blur °)** | 그림을 흐리게. 배경을 흐리거나 빛을 부드럽게 할 때 |


### 배경 (Background)

HDRI로 장면을 밝히면서 배경에는 다른 그림이나 색을 보여 줍니다. BlackBoxSun과, 모양이 Dome인 BlackBoxLight에 있습니다. 카메라에 바로 보이는 곳과 맑은 유리 너머만 바뀌고, 조명과 반사, 노출은 그대로입니다.

| 옵션 | 설명 |
|---|---|
| **조명과 같게 (Same as lighting)** | 장면을 밝히는 HDRI나 하늘을 그대로 보입니다. |
| **다른 HDRI (Another HDRI)** | 다른 그림을 배경에 보입니다. 밝기는 조명에 맞춰지고, Exposure EV로 조절하고 Rotation °로 돌립니다. |
| **배경 HDRI 고르기... (Choose Background HDRI...)** | 배경에 쓸 360도 그림 고르기 |
| **색상 (Color)** | 고른 색을 노출과 상관없이 그대로 보입니다. 톤 매핑 같은 후보정은 배경에도 적용됩니다. |


## 카메라: BlackBoxCamera

![](../installer/guide_img/r_cam.jpg)

*왼쪽부터 기본, 피사계 심도(DOF)를 켠 모습, 직교.*

![](../installer/guide_img/p_cam_ko.png)

*BlackBoxCamera의 설정 패널.*

만들기 패널의 Cameras &gt; BLACK BOX RENDER에서 만들거나, <b>지금 뷰에 맞추기 (Match Current View)</b>로 지금 보고 있는 뷰를 그대로 옮깁니다.


### BlackBoxCamera 보기 (BlackBoxCamera View)

| 옵션 | 설명 |
|---|---|
| **종류 (Type)** | Perspective는 원근이 있는 뷰, Orthographic은 왜곡 없는 직교 뷰 |
| **렌즈 mm (Lens mm)** | 작을수록 넓게 보입니다. 실내는 20~28, 건물 밖은 24~35 |
| **필름 mm (Film mm)** | 필름 너비. 보통 36 |
| **직교 폭 (Ortho Width)** | 직교 뷰에 담기는 너비 |
| **등각 / 위 / 앞 / 옆 (Iso / Top / Front / Side)** | 등각, 위, 앞, 옆에서 보는 직교 뷰. 다시 누르면 다음 면으로 갑니다. |
| **카메라로 보기 (Look Through)** | 이 카메라로 봅니다. |
| **지금 뷰에 맞추기 (Match Current View)** | 지금 뷰에 카메라를 맞춥니다. |
| **타깃 추가 / 빼기 (Add / Remove Target)** | 바라볼 점을 넣거나 뺍니다. |


### 수직선 세우기 (Straight Verticals)

건축·인테리어에서 벽과 기둥이 기울지 않게 세웁니다.

| 옵션 | 설명 |
|---|---|
| **수직선 똑바로 (Keep verticals straight)** | 위나 아래를 봐도 세로선을 곧게 |
| **강도 (Amount)** | 세우는 정도. 1이면 완전히 |
| **위로 밀기 % / 옆으로 밀기 % (Shift Up % / Shift Right %)** | 카메라를 돌리지 않고 화면만 옮깁니다. |
| **카메라 수평 맞추기 (Level the Camera)** | 카메라를 수평으로 놓습니다. |


### 초점과 흐림 (DOF) (Focus and Blur (DOF))

| 옵션 | 설명 |
|---|---|
| **피사계 심도 (DOF) (Depth of field)** | 초점 앞뒤를 흐리게 |
| **초점 기준 (Focus On)** | 타깃, 거리, 물체 가운데 무엇에 맞출지 |
| **거리 (Distance)** | 초점까지의 거리 |
| **물체 (Object)** | 초점을 맞출 물체 |
| **뷰에서 초점 찍기 (Click Focus in View)** | 뷰에서 또렷하게 할 곳을 누릅니다. |
| **흐림 기준 (Blur By)** | f-stop은 실제 렌즈처럼, Blur size는 흐림 크기를 바로 정합니다. |
| **흐림 크기 % (Blur Size %)** | 멀리 있는 빛이 번지는 크기(화면 너비의 %) |
| **흐림 배율 (Blur x)** | 흐림을 몇 배로 |
| **조리개 날 (Blades)** | 조리개 날 수. 0이면 둥글게 |
| **날 회전 ° (Blade Rot. °)** | 날의 각도 |


### 노출 (Exposure)

| 옵션 | 설명 |
|---|---|
| **이 값 사용 (Use these values)** | 이 카메라의 ISO, 조리개, 셔터로 밝기를 정합니다. |
| **ISO** | 높을수록 밝습니다. |
| **조리개 (f-stop)** | 작을수록 밝고 초점 앞뒤가 더 흐립니다. |
| **셔터 1/초 (Shutter 1/s)** | 숫자가 클수록 어둡습니다. |
| **EV 더하기 (EV Offset)** | 1 올리면 두 배 밝게 |


### 자르기 (Clipping)

| 옵션 | 설명 |
|---|---|
| **앞뒤 자르기 (Cut near and far)** | 카메라를 막는 벽처럼 가깝거나 먼 것을 잘라 냅니다. |
| **앞 / 뒤 (Near / Far)** | 자르는 거리 |


## 뿌리기: BlackBoxScatter

![](../installer/guide_img/p_scatter_ko.png)

*BlackBoxScatter의 설정 패널.*

1. BlackBoxScatter 도움 물체를 만듭니다.
2. <b>1. 덮을 면 (1. Surfaces to cover)</b>에 땅을, <b>2. 뿌릴 물체 (2. Objects to scatter)</b>에 나무·풀·돌을 넣습니다. 그룹과 연결된 물체는 함께 움직입니다. 조명도 넣을 수 있습니다. 조명만 넣거나 그룹 안에 넣으면(기둥과 묶은 가로등 등) 사각·원판·구·원통·스폿·IES 조명이 렌더에서 자리마다 함께 복사됩니다.
3. 개수와 크기, 회전을 정합니다.
4. 놓인 물체 가운데 아무것이나 뷰포트에서 클릭하면 그 BlackBoxScatter가 선택됩니다.
5. 물체가 표면 밖으로 나가지 않게 하려면 <b>자르기 (Cutting)</b>에서 <b>표면 경계에서 자르기 (Cut at the surface edge)</b>를 켭니다.

복사본은 메모리를 거의 쓰지 않아 수십만 개도 렌더할 수 있습니다.

| 옵션 | 설명 |
|---|---|
| **선택된 물체 양 (Selected Amount)** | 목록에서 선택된 물체의 양. 목록의 줄마다 그 물체의 몫이 %로 보입니다. |
| **비율 (Mix)** | 물체마다 얼마나 섞을지. 목록 순서대로 5, 2, 1처럼 한 번에 적을 수도 있습니다. |
| **빈 자리 넣기 (Add an empty slot)** | 목록에 빈 자리를 넣습니다. 그 몫만큼의 자리는 비워 둡니다. 무리 짓기를 켜면 빈 자리가 모여 물체 사이에 빈 땅이 생깁니다. |
| **빈 자리 양 (Empty Amount)** | 빈 자리의 양. 물체의 양과 같은 단위입니다(물체 둘이 1씩이고 빈 자리가 2면 절반이 빕니다). |


### 양과 무늬 (Amount and Pattern)

| 옵션 | 설명 |
|---|---|
| **배치 (Pattern)** | 무작위, 줄 맞춤, 격자, 엇갈림, 지그재그, 육각, 벌집, 불규칙, 무더기, 동심원, 나선, 물결, 스플라인 따라, 고정 배치. 패널 위의 그림이 지금 고른 배치를 보여 줍니다. 고정 배치는 Forest Pack 물체를 바꿀 때 저장한 자리를 그대로 쓰고, 다른 배치로 바꾸면 패널의 값으로 다시 뿌립니다. |
| **그림으로 고르기... (Choose by Picture...)** | 배치를 그림으로 보고 고릅니다. 패널의 그림을 눌러도 열립니다. |
| **개수 기준 (Amount By)** | 전체 개수로 정할지, 1제곱미터당 개수로 정할지 |
| **개수 / m²당 (Number / Per m²)** | 개수 |
| **간격 X / 간격 Y (Gap X / Gap Y)** | 무늬의 가로·세로 간격. 동심원은 고리 위의 간격과 고리 사이, 나선은 선 위의 간격과 한 바퀴 사이입니다. |
| **각도 ° (Angle °)** | 무늬의 방향 |
| **줄 어긋남 (Row Shift)** | 줄마다 엇갈리는 양(줄 맞춤, 물결) |
| **흩뜨리기 % (Scatter %)** | 제자리에서 흐트러지는 정도 |
| **무늬 모양 (Pattern Shape)** | 지그재그와 물결의 높이, 불규칙의 흐트러진 정도, 무더기의 크기 |
| **겹치지 않게 (No overlapping)** | 서로 겹치지 않게 |
| **간격 배율 (Spacing x)** | 겹침을 막는 간격의 배수 |
| **겹침 허용 % (Overlap %)** | 두 물체가 서로 파고들 수 있는 정도. 0이면 닿지 않습니다. |
| **한도 (Limit)** | 최대 개수 |
| **씨앗값 (Seed)** | 무작위 배치 번호 |
| **다시 배치 (New Arrangement)** | 다른 배치로 바꾸기 |

동심원과 나선의 가운데는 BlackBoxScatter 아이콘의 자리입니다. 아이콘을 옮기면 무늬도 따라 움직입니다.


### 스플라인 따라 놓기 (Along Splines)

Pattern이 <b>스플라인 따라 (Along splines)</b>일 때 씁니다. 목록의 스플라인 위에 물체를 줄지어 놓습니다. 표면을 넣지 않아도 됩니다.

| 옵션 | 설명 |
|---|---|
| **간격 (Spacing)** | 물체 사이의 간격. 닫힌 선에서는 처음과 끝 사이도 같아지게 조금 고칩니다. |
| **옆으로 띄우기 (Side Offset)** | 선에서 옆으로 띄우는 거리. 진행 방향의 왼쪽이 +입니다. |
| **옆으로 퍼짐 (Side Spread)** | 선 양옆으로 무작위로 퍼지는 폭 |
| **방향 (Direction)** | Follow the spline: 물체가 스플라인 방향을 따릅니다. Keep as it is: 돌리지 않고 원래 방향 그대로 놓습니다. Turn as in Variation: Variation의 회전 값대로 돌립니다. |
| **표면에 내려놓기 (Drop onto the surfaces)** | 스플라인 아래위에 목록의 표면이 있으면 그 표면에 내려놓습니다. |


### 무리 짓기 (Groups)

| 옵션 | 설명 |
|---|---|
| **같은 물체끼리 모으기 (Group by object)** | 물체를 여러 개 넣었을 때 종류끼리 불규칙한 무리로 모읍니다. |
| **무리 크기 (Group Size)** | 무리 하나의 크기 |
| **경계 불규칙 (Uneven Edge)** | 무리 경계가 들쭉날쭉한 정도 |
| **섞임 (Blend)** | 다른 무리와 섞이는 정도 |
| **빈 곳 % (Empty %)** | 아무것도 없는 곳의 비율 |
| **무리 모양 (Group Shape)** | 무리의 모양: 조각, 구름, 줄무늬 |
| **굴곡 크기 (Noise Size)** | 경계가 구불거리는 크기. 0이면 무리 크기와 같습니다. |
| **부드러운 경계 (Soft Border)** | 경계에서 이 거리 안에서는 이웃 무리와 섞여 경계가 부드러워집니다. |
| **줄무늬 각도 ° (Stripe °)** | 줄무늬의 방향 |


### 자르기 (Cutting)

| 옵션 | 설명 |
|---|---|
| **표면 경계에서 자르기 (Cut at the surface edge)** | 표면으로 쓴 스플라인이나 열린 3D 표면의 경계에서 물체를 정확히 잘라, 밖으로 나간 부분이 보이지 않습니다. |
| **위치의 영역에서도 자르기 (Cut at the areas in Where)** | Where에 넣은 닫힌 스플라인과 물체의 경계에서도 자릅니다. |

경계는 위에서 내려다본 모양을 따르고, 잘린 면은 열린 상태로 남습니다. 뷰포트와 렌더, Make Real Objects에 모두 적용됩니다.


### 변화 (Variation)

| 옵션 | 설명 |
|---|---|
| **최소 크기 / 최대 크기 (Size Min / Size Max)** | 가장 작은 크기와 가장 큰 크기 |
| **돌리기 ° ± (Turn ° ±)** | 무작위로 도는 폭 |
| **돌리는 방식 (Turn By)** | Any angle: 폭 안에서 자유롭게. Steps: Step °마다(예: 90이면 0, 90, 180, 270). Listed angles: Angles °에 적은 각도 가운데 하나(예: 0, 90, 180, 270). |
| **기울기 ° ± (Tilt ° ±)** | 무작위로 기우는 폭 |
| **경사 따르기 (Follow Slope)** | 1이면 경사면에 수직으로, 0이면 곧게 |
| **기준점 (Base)** | 바닥 가운데를 놓을지, 피벗을 놓을지 |
| **띄우기 (Raise)** | 위로 띄우는 높이 |
| **키 늘림 최소 / 키 늘림 최대 (Stretch Min / Stretch Max)** | 높이만 따로 늘리거나 줄이는 폭 |
| **물체별 크기 (Sizes)** | 목록의 물체마다 따로 주는 크기. 1, 2, 0.5처럼 목록 순서대로 적습니다. |


### 위치 (Where)

| 옵션 | 설명 |
|---|---|
| **최대 경사 ° (Slope Max °)** | 이보다 가파른 곳에는 뿌리지 않습니다. |
| **최소 경사 ° (Slope Min °)** | 이보다 평평한 곳에는 뿌리지 않습니다. |
| **높이 제한 (Limit the height)** | 켜면 Lowest와 Highest 사이의 높이에만 뿌립니다. |
| **밀도 맵 (Density Map)** | 흰 곳은 많이, 검은 곳은 없이 |
| **이 스플라인이나 물체 안에만 (Only inside these splines or objects)** | 이 안에만 |
| **이 스플라인이나 물체는 피하기 (Keep away from these splines or objects)** | 여기는 비우기 |
| **여유 (Margin)** | 비울 곳에서 더 떨어뜨리는 거리 |


### 경계 근처 (Near the Edges)

표면의 테두리나 Where에 넣은 영역의 경계에서 Distance 안쪽까지 크기와 양을 바꿉니다.

| 옵션 | 설명 |
|---|---|
| **경계 근처에서 바꾸기 (Change near the edges)** | 켜기 |
| **경계 기준 (Edges Of)** | 표면과 영역, 표면만, 영역만 가운데 어느 경계에서 잴지 |
| **거리 (Distance)** | 경계에서 이 거리만큼 들어가면 원래대로 돌아옵니다. |
| **크기 배율 (Size x)** | 경계 바로 위에서의 크기 배율. 1보다 작으면 경계로 갈수록 작아지고 크면 커집니다. |
| **양 % (Amount %)** | 경계 바로 위에서의 양. 100보다 작으면 경계로 갈수록 줄고 크면 늘어납니다. 자리가 정해진 배치에서는 100을 넘기면 안쪽을 대신 솎습니다. |


### 뷰포트와 물체 (Viewport and Objects)

| 옵션 | 설명 |
|---|---|
| **보기 방식 (Show As)** | 뷰포트에 보이는 모양. Full은 실제 모양입니다. 느려지면 Show Max를 줄이세요. |
| **최대 표시 (Show Max)** | 뷰포트에 보이는 최대 개수. 렌더에는 모두 나옵니다. |
| **진짜 물체로 만들기 (Make Real Objects)** | 실제 인스턴스 물체로 만듭니다. |


### 털과 풀 (Fur and Grass)

뿌릴 물체 목록을 비워 두고 <b>털과 풀 (Fur and Grass)</b>(털과 풀) 롤아웃에서 <b>여기서 가닥 만들기 (Make strands here)</b>(여기서 가닥 만들기)를 켜면, BlackBoxScatter가 가닥 모양 몇 개를 직접 만들어 물체처럼 표면에 뿌립니다. 그래서 양, 배치 무늬, 영역, 밀도 맵 같은 다른 설정이 그대로 통합니다. 물체를 빙 둘러 털을 내려면 Follow Slope를 1, Slope Max를 180으로 두세요. 잔디는 땅을 표면으로 넣고 납작한 잎을 쓰면 됩니다.

| 옵션 | 설명 |
|---|---|
| **길이 / 두께 (Length / Thickness)** | 가닥 하나의 길이와 굵기(장면 단위) |
| **끝 가늘기 (Taper)** | 끝이 가늘어지는 정도. 1이면 끝이 뾰족합니다. |
| **중력 (Gravity)** | 가닥이 아래로 처지는 정도. 벽이나 물체 아래쪽에서 자란 가닥도 땅 쪽으로 휩니다. 음수면 곧게 섭니다. |
| **기울기 (Lean)** | 가닥마다 제각각의 방향으로 기울어지는 정도 |
| **곱슬 ° (Curl °)** | 가닥이 이 각도만큼 말립니다. |
| **길이 차이 % / 두께 차이 % / 중력 차이 % (Length Var % / Thick Var % / Gravity Var %)** | 가닥마다 길이·굵기·처짐이 서로 다른 정도 |
| **마디 수 (Segments)** | 가닥 하나를 나누는 마디 수. 많을수록 부드럽게 휘고 삼각형도 늘어납니다. |
| **가닥 모양 (Strand)** | 풀과 잎에는 납작한 잎(Flat blade), 털에는 3·4·6각의 둥근 가닥 |
| **모양 수 (Shapes)** | 서로 다른 가닥을 몇 개 만들지. 뿌릴 때 이 가운데서 무작위로 고릅니다. |
| **Material** | 가닥의 재질. 없으면 BlackBoxScatter 물체의 색으로 나옵니다. V 좌표가 뿌리(0)에서 끝(1)으로 가므로 그라디언트 맵으로 길이를 따라 색을 바꿀 수 있습니다. |

가닥의 수는 스캐터의 양(Amount)으로 정합니다. <b>진짜 물체로 만들기 (Make Real Objects)</b>도 5,000개까지는 가닥에 쓸 수 있습니다.


## 데칼: BlackBoxDecal

![](../installer/guide_img/p_decal_ko.png)

*BlackBoxDecal의 설정 패널.*

1. 만들기 패널의 Geometry &gt; BLACK BOX RENDER에서 BlackBoxDecal을 고르고 표면 위에서 끕니다. 표면 방향에 맞춰 붙습니다.
2. 재질을 고르거나 <b>PBR 맵 불러오기... (Load PBR Maps...)</b>로 불러옵니다. 재질 편집기에서 바로 적용해도 됩니다. 데칼의 재질을 고치려면 재질 단추를 재질 편집기로 끌어 놓거나 <b>재질 편집기에서 보기 (Show in Material Editor)</b>(재질 편집기에서 보기)를 누르세요. 복사본이 아니라 같은 재질이 재질 편집기에 올라옵니다. 재질이 없으면 Color와 Color Map을 씁니다.
3. 모양을 오려 내려면 <b>마스크 맵 (Mask Map)</b>에 흑백 그림을 넣습니다.
4. <b>위치 (Where)</b>의 목록에 물체를 넣으면 그 물체에만 붙고, <b>목록의 물체는 빼기 (Leave out the objects in the list)</b>(목록의 물체는 빼기)를 켜면 그 물체만 빼고 붙습니다.

뷰포트에는 틀만 보이고, 그림은 실시간 렌더와 최종 렌더에서 보입니다.

| 옵션 | 설명 |
|---|---|
| **표면에 붙이기 (Place on Surface)** | 누른 자리의 표면으로 옮겨 붙입니다. |
| **폭 / 길이 (Width / Length)** | 데칼의 크기 |
| **깊이 (Depth)** | 표면에서 앞뒤로 닿는 깊이 |
| **순서 (Order)** | 겹치면 숫자가 높은 데칼이 위에 옵니다. |
| **구부리기 ° / 구부릴 축 (Bend ° / Bend Along)** | 기둥처럼 둥근 곳에 감기도록 구부리는 각도와 방향 |
| **마스크 맵 / 마스크 반전 (Mask Map / Invert mask)** | 흰 곳은 보이고 검은 곳은 가려집니다. 재질과 색에 모두 쓸 수 있습니다. |
| **불투명도 (Opacity)** | 불투명도 |
| **변위 사용 / 변위 배수 (Use displacement / Displace x)** | 재질의 변위 맵으로 표면을 솟게 할지, 그 높이의 배수 |
| **최대 각도 ° (Angle Max °)** | 데칼 방향에서 이보다 많이 돌아간 면에는 붙이지 않습니다. |
| **뒷면에도 붙이기 (Also on back faces)** | 뒷면에도 붙입니다. |
| **Only on these objects** | 선택된 물체에만 붙입니다. 비우면 상자가 닿는 모든 물체입니다. |


## 변위: BlackBoxMtl의 Displacement

| 옵션 | 설명 |
|---|---|
| **변위 사용 (Use displacement)** | 높이 맵으로 표면을 실제로 솟게 합니다. |
| **높이 맵 (Height Map)** | 맵과 높이(mm). Load PBR Maps로 불러오면 저절로 들어갑니다. |
| **디테일 크기 (Detail Size)** | 만들어지는 가장 작은 모양의 크기(mm). 선과 모서리에 먼저 쓰고 평평한 곳은 성기게 둡니다. 0은 자동입니다. 보이고 싶은 가장 가는 선의 3분의 1쯤으로 정하세요. 작을수록 메모리를 더 씁니다. 큰 물체에 너무 작은 값을 주면 기록(Log)에 알려 줍니다. |
| **선 너비 (Line Width)** | 단위 mm. 타일 줄눈이나 홈처럼 맵에서 어두운 선을 넓히거나(0보다 크게) 좁힙니다(0보다 작게). 타일 위의 무늬는 그대로입니다. |
| **선 선명도 (Line Sharpness)** | 선과 경계의 벽을 가파르게 세웁니다. |
| **잔무늬 배수 (Fine Pattern x)** | 잔무늬의 세기. 0은 선과 큰 모양만 남기고, 1은 맵 그대로입니다. |
| **잔무늬 크기 (Pattern Size)** | 이 크기(mm)보다 작은 모양을 잔무늬로 봅니다. 잔무늬 배수를 바꿔도 변화가 작으면 이 값을 키우세요. 선 선명도도 이 거리 안을 봅니다. |
| **낮음 / 높음 (Low / High)** | 맵에서 이 밝기 구간만 씁니다. Low보다 어두우면 맨 아래, High보다 밝으면 맨 위가 됩니다. 뷰포트 변위 보기에는 높이만 나오고 디테일 값들은 렌더에서만 나옵니다. |
| **뷰포트에서 보기 / 끄기 (Show / Hide in Viewport)** | 뷰포트에서도 변위를 보여 줍니다. 뷰포트에만 쓰는 Displace 수정자를 넣으며, 렌더보다 거칩니다. Edged Faces(F4)를 끄면 잘 보입니다. 다시 누르면 뺍니다. |


## BlackBoxMask와 BlackBoxClip

![](../installer/guide_img/p_mask_ko.png)

*BlackBoxMask의 설정 패널.*

![](../installer/guide_img/p_clip_ko.png)

*BlackBoxClip의 설정 패널.*

| 옵션 | 설명 |
|---|---|
| **BlackBoxMask** | 선택된 물체를 마스크 그림 한 장으로 저장합니다. |
| **이름 (Name)** | 마스크 이름 |
| **마스크 대상 (Mask of)** | 선택된 물체만 넣을지, 그 재질을 쓰는 모든 물체를 넣을지 |
| **물체 / 그림자 / 반사 / 굴절 (Object / Shadow / Reflection / Refraction)** | 흰색으로 할 것: 물체, 다른 면에 생긴 그림자, 비친 모습, 유리 너머로 보이는 모습 |
| **뷰에서 클릭해 선택 (Pick in View)** | 뷰에서 물체를 클릭해 넣습니다. 다시 클릭하면 빠지고, 오른쪽 클릭으로 끝냅니다. |
| **목록에서 선택... / 비우기 (Choose from List... / Clear)** | 목록에서 고르거나 비웁니다. |

보통은 렌더 창의 <b>마스크 레이어</b>로 충분하고, 렌더한 뒤에도 추가할 수 있습니다. BlackBoxMask는 마스크를 다른 장면으로 가져가거나 스크립트로 만들 때 씁니다.

BlackBoxClip은 만들기 패널의 Geometry &gt; BLACK BOX RENDER에 있습니다. 물체를 선택하고 <b>Objects to Clip</b>을 실행하면(Customize User Interface의 BLACK BOX RENDER 분류) 그 물체들이 바로 자르는 모양이 됩니다. 재질 편집기에서 BlackBoxClip에 재질을 적용하면 단면 재질 칸에 같은 재질이 인스턴스로 연결됩니다.

| 옵션 | 설명 |
|---|---|
| **BlackBoxClip** | 상자나 다른 물체 모양으로 잘라 속을 보여 줍니다. 잘린 물체는 닫힌 상태가 됩니다. |
| **폭 / 길이 / 높이 (Width / Length / Height)** | 상자 크기 |
| **모양 바깥쪽을 자르기 (Cut outside the shape)** | 모양 바깥쪽을 자릅니다. |
| **Cut with these objects** | 자르는 모양으로 쓸 닫힌 물체들. 여러 개를 넣을 수 있고, 렌더에는 나오지 않습니다. 비우거나 Use the Box를 누르면 상자로 자릅니다. |
| **뷰에서 클릭해 선택 (Pick in View)** | 뷰에서 물체를 클릭해 넣습니다. 다시 클릭하면 빠집니다. |
| **Material / 재질 제거 (Material / Remove Material)** | 잘린 단면의 재질. 제거하면 각 물체의 재질로 단면을 표현합니다. |
| **맵 크기 (Map Size)** | 단면에 맵 한 장이 차지하는 크기 |
| **자를 물체 (Objects to Cut)** | 자를 물체. 비우면 모든 물체를 자릅니다. |


## 렌더 설정 (Render Setup, F10)

![](../installer/guide_img/p_render_ko.png)

*Render Setup 창의 Renderer 탭.*


### BLACK BOX RENDER 품질 (BLACK BOX RENDER Quality)

| 옵션 | 설명 |
|---|---|
| **품질 (Quality)** | 준비된 품질. Preview는 확인용, Default는 최종 렌더에 권합니다. |
| **슈퍼샘플링 (Supersampling)** | 2배로 렌더한 뒤 절반으로 줄여 선명하고 깨끗하게 만듭니다. 시간은 늘지만 기준 노이즈를 높게 두어도 되어 전체로는 효율이 좋습니다. |
| **노이즈 한도 % (Noise Limit %)** | 이만큼 깨끗해지면 멈춥니다. |
| **최대 샘플 (Max Samples)** | 픽셀마다 계산하는 최대 횟수 |
| **시간 한도(초) (Time Limit (s))** | 최대 시간(초). 0이면 제한 없음 |
| **빛 반사 횟수 (Light Bounces)** | 빛이 튕기는 최대 횟수 |
| **GI 캐시(실내가 빨라짐) (GI Cache (faster interiors))** | 면 사이에서 튀는 빛을 렌더 전에 한 번 계산해 두고 두 번째 반사부터 다시 씁니다. 창으로 빛이 드는 실내는 같은 노이즈에 닿는 시간이 약 3분의 1로 줄고 밝기는 그대로입니다. 기본으로 켜져 있고, 정확한 기준 그림이 필요하면 끕니다. 실시간과, 애니메이션 GI 없이 여러 프레임을 렌더할 때는 쓰지 않습니다. |
| **노이즈 제거 (Denoise)** | Off, Remove fireflies only(튀는 점만), Intel AI Denoiser |
| **강도 (Amount)** | 디노이즈를 섞는 양 |
| **채널도 노이즈 제거 (Denoise channels too)** | 채널 이미지에도 적용 |
| **장치 (Device)** | Auto는 GPU를 먼저 씁니다. |
| **튀는 점 제한 (Firefly Clamp)** | 튀는 밝은 점을 누르는 기준. 작을수록 강합니다. 유리·거울·광택 면을 거쳐 조명에 닿는 빛에 걸립니다. 벽과 바닥에서 고르게 튄 간접광은 이 값의 100배까지 그대로 두어, 창에서 먼 방도 어두워지지 않습니다. |
| **GI 색 번짐 줄이기 % (GI Desaturate %)** | 색이 강한 재질이 옆 벽과 바닥을 물들이는 것(색 번짐)을 줄입니다. 다른 면에 튄 빛에서만 채도를 빼고, 카메라에 보이는 색은 그대로 둡니다. 기본 70%, 0이면 물리적으로 정확한 빛. V-Ray나 Corona 장면을 장면 변환으로 바꾸면 원래 렌더러의 값(대부분 0)으로 맞춰져 색이 같게 나옵니다. 재질 하나만 덜 번지게 하려면 그 BlackBoxMtl의 색 번짐(Color Bleed)을 내립니다. |
| **코스틱(켜 둔 재질만) (Caustics (materials that have it on))** | 재질에서 코스틱을 켠 물체의 빛무늬를 그립니다. 기본으로 켜져 있고, 끄면 장면 전체를 코스틱 없이 렌더합니다. |
| **광자 수(백만) (Photons (million))** | 쏘는 빛 알갱이 수(백만 개). 많을수록 무늬가 곱고 조금 더 걸립니다. 보통 16이면 충분합니다. |
| **렌더 창 열기 (Open the render window)** | 렌더할 때 BLACK BOX RENDER 창을 엽니다. |


### 노출과 환경 (Exposure and Environment)

| 옵션 | 설명 |
|---|---|
| **노출 (Exposure)** | From camera(카메라의 ISO·조리개·셔터, 기본값), Auto(장면 밝기에 맞춤), Manual (EV), ISO·조리개·셔터 직접 입력 |
| **ISO / 조리개, 셔터 1/초 (ISO / f-stop, Shutter 1/s)** | 직접 입력을 골랐을 때 쓰는 값 |
| **Render 단추 (Render Button)** | 3ds Max의 Render 단추가 실시간 렌더를 켤지, 최종 렌더를 할지 |
| **EV 더하기 (EV Offset)** | 1 올리면 두 배 밝아집니다. |
| **환경 맵 (Env. Map)** | 환경 맵(HDRI)과 세기 |
| **환경 회전 ° (Env. Rot. °)** | 환경 맵 회전 |
| **배경에 환경 보이기 (Show environment in background)** | 배경에 환경을 보입니다. |
| **조명 조절 (Light Mix)** | 조명을 하나씩 따로 조절할지(기본값), 그룹 번호로 묶을지 |
| **덮어쓸 재질 (Override Mtl)** | 모든 물체를 이 재질로 렌더합니다(흰 모형 확인). |
| **AO 거리 (AO Distance)** | AO 채널이 살피는 거리. 0이면 자동 |


### Render Channels (렌더 채널)

합성에 쓸 채널을 고릅니다. 최종 이미지와 함께 저장되고, 렌더 창의 Channels 탭에서 하나씩 볼 수 있습니다. <b>채널도 노이즈 제거 (Denoise channels too)</b>를 켜면 채널도 노이즈를 없앤 값으로 저장합니다.

| 옵션 | 설명 |
|---|---|
| **확산 직접광 / 확산 간접광 (GI) (Diffuse Direct / Diffuse Indirect (GI))** | 확산면에 바로 닿은 빛과 다른 면에서 튕겨 온 빛 |
| **하이라이트 (Specular)** | 조명이 만든 하이라이트 |
| **반사 (Reflection)** | 하이라이트를 뺀 나머지 반사 |
| **굴절 (Refraction)** | 유리를 지나온 빛 |
| **반투과 / SSS (피부, 왁스) (Translucency / SSS)** | 얇은 면을 지나온 빛, 피부나 왁스 속을 지나온 빛 |
| **발광 / 배경 (Emission / Background)** | 빛나는 면과 보이는 조명, 하늘이나 배경 |
| **그림자 (Shadow)** | 흰색은 빛이 모두 닿는 곳, 검은색은 완전히 가린 곳. 포토샵에서 Multiply(곱하기) 레이어로 씁니다. |
| **확산 색 (Diffuse Color)** | 빛이 없는 표면 색 |
| **Raw Light / Raw GI** | 표면 색을 뺀 빛. Diffuse Color를 곱하면 다시 확산 빛이 됩니다. |
| **조명마다 (Each light)** | 조명마다 한 장(Light Mix) |
| **재질 색 / 노멀 / 깊이 / 주변 차폐 (AO) (Albedo / Normal / Depth / Ambient Occlusion)** | 재질 색, 면 방향, 거리, 구석의 어두움 |
| **물체 ID / 재질 ID (Object ID / Material ID)** | 물체와 재질을 색으로 나눈 그림 |

정확하게 합성하려면 <b>EXR</b>을 켭니다. Diffuse Direct부터 Background까지 빛 채널 9개를 리니어에서 더하면 보정 전 최종 이미지가 됩니다. PNG와 PSD의 채널은 화면과 같은 노출과 톤이 들어가 있어 더한 값이 조금 다릅니다.


### 채널과 저장 (Channels and Saving)

| 옵션 | 설명 |
|---|---|
| **렌더 뒤 자동 저장 (Save automatically after render)** | 렌더가 끝나면 저절로 저장 |
| **폴더 / 폴더 고르기... (Folder / Choose Folder...)** | 저장할 폴더 |
| **파일 이름 (File Name)** | 파일 이름 |
| **PNG 따로따로 (Separate PNGs)** | 최종 이미지, 채널, 마스크를 각각 PNG로 |
| **PSD 하나 (모든 레이어) (One PSD (all layers))** | 모든 이미지를 레이어로 담은 PSD 하나 |
| **EXR** | 보정 전 원래 값 |
| **16비트로 저장 (Save as 16-bit)** | 16비트로 저장 |
| **BLACK BOX RENDER 렌더 창 열기 (Open BLACK BOX RENDER Render Window)** | 렌더 창 열기 |


### 애니메이션 (Animation)

맨 위 줄에 3ds Max에 설정된 프레임 범위와 초당 프레임 수가 나옵니다. 누르면 그 범위가 시작·끝 프레임에 들어가고, 원하는 프레임을 직접 적어도 됩니다. 폴더, 파일 이름, 확장자를 정하고 <b>애니메이션 렌더 (Render Animation)</b>을 누르면 프레임이 이름0000, 이름0001 … 로 저장됩니다.

| 옵션 | 설명 |
|---|---|
| **시작 프레임 / 끝 프레임 (From Frame / To Frame)** | 렌더할 처음과 마지막 프레임 |
| **몇 프레임마다 (Every Nth Frame)** | 몇 프레임마다 렌더할지. 1이면 모든 프레임 |
| **GI 먼저 계산(흔들림 없음) (Calculate GI first (no flicker))** | 프레임을 그리기 전에 카메라 길을 따라 건너가며 간접광(GI)만 먼저 계산합니다(그림은 만들지 않음). 모든 프레임이 같은 GI를 쓰므로 프레임 사이에 빛이 흔들리거나 반짝이지 않고, 프레임마다 더 빠르고 깨끗하게 렌더됩니다. 카메라가 멈춰 있는 프레임은 한 번만 계산합니다. 3ds Max의 렌더 단추로 프레임 범위를 렌더할 때도 같습니다. |
| **GI 계산 간격(프레임) (GI Every N Frames)** | GI를 계산할 프레임 간격. 2~3이 알맞고, 마지막 프레임은 늘 포함합니다. |
| **폴더 / 폴더 고르기... (Folder / Choose Folder...)** | 프레임을 저장할 폴더 |
| **파일 이름 (File Name)** | 파일 이름. 뒤에 네 자리 프레임 번호가 붙습니다. |
| **확장자 (Format)** | 확장자. png, jpg, tif, tga, bmp, exr처럼 3ds Max가 저장할 수 있는 형식 |
| **영상 파일도 만들기(AVI, 압축 없음) (Also make a video (AVI, not compressed))** | 모든 프레임을 렌더한 뒤 압축하지 않은 AVI 파일 하나로도 묶습니다. 초당 프레임 수는 3ds Max 설정을 따릅니다. 파일이 큽니다(1920 x 1080에서 프레임당 약 6MB). |
| **애니메이션 렌더 (Render Animation)** | 애니메이션 렌더를 시작합니다. |

GI 먼저 계산은 카메라만 움직이는 장면에 맞습니다. 물체나 조명이 움직이면 끄고 렌더합니다(프레임마다 GI를 따로 계산).


### V-Ray와 Corona 장면 (V-Ray and Corona Scenes)

<b>장면 전체를 바꾸기</b>: 장면을 먼저 저장합니다. 뷰포트의 빈 곳을 오른쪽 클릭하고 <b>BLACK BOX RENDER</b> &gt; <b>V-Ray / Corona 장면 바꾸기...</b>를 누릅니다. 일부만 바꾸려면 물체를 선택하고 <b>선택된 물체만 바꾸기...</b>를 누릅니다. 재질과 맵, 조명, 태양과 하늘, 돔 HDRI, 카메라, V-Ray와 Corona 프록시가 BLACK BOX RENDER 것으로 바뀌고 렌더러도 함께 바뀝니다. 바꾸는 동안 마우스 옆의 작은 막대가 지금 바꾸는 것과 진행률을 보여 줍니다.

Corona 장면에서는 Corona 렌더 설정의 Scene Environment에 넣은 HDRI가 돔 모양 BlackBoxLight가 되고, 그 HDRI가 Texture에 연결됩니다. 장면에 이미 돔 조명이 있으면 그 조명을 그대로 쓰고 결과 창에 알립니다. 저장하기 전에 변환하세요. 렌더러만 바꾸고 저장하면 Corona 환경은 장면을 다시 열 때 사라집니다. 인스턴스 조명은 바꾼 뒤에도 인스턴스이므로 하나를 고치면 모두 바뀝니다.

Multi/Sub-Object 재질은 칸마다 따로 바뀝니다. 그래서 같은 재질을 쓰는 창틀과 유리도 각자 제 재질을 유지합니다.

결과 창은 똑같이 옮기지 못한 항목과, 장면에 아직 V-Ray나 Corona가 필요한지를 알려 줍니다. Ctrl+Z로 되돌릴 수 있지만, 원본을 남기려면 새 이름으로 저장하세요. 짝이 없는 플러그인 맵은 장면 옆 <b>BlackBox_Maps</b> 폴더에 이미지로 만들어 넣습니다. V-Ray와 Corona의 데칼은 크기, 깊이, 굽힘, 순서, 마스크, 물체 목록을 가진 <b>BlackBoxDecal</b>로 바뀝니다. 각도에 따라 흐려지는 값과 레이어·물체 ID로 빼는 설정은 옮기지 않고, Corona 데칼은 Corona가 설치된 3ds Max에서만 읽습니다. 바꾸지 않은 데칼도 렌더에는 나옵니다. 자르기 물체(Clipper)는 바꾸지 않습니다.

텍스처의 회전, 반복, 위치는 그대로 옮겨집니다. 한 재질의 맵들이 같은 반복 수와 각도를 쓰면 BlackBoxMtl의 Repeat와 Map Angle 칸에도 그 값이 나오므로 거기서 이어서 고칠 수 있습니다.

<b>V-Ray Fur</b> 물체는 Fur and Grass를 켠 <b>BlackBoxScatter</b>로 바뀝니다. 길이, 굵기, 끝 가늘기, 마디 수, 차이 값, 넓이당·면당 개수, 밀도 맵, 재질을 옮깁니다. 가닥 모양 몇 개를 여러 번 뿌리는 방식이라 원래와 똑같지는 않고 비슷한 모습이 됩니다. 길이·굵기·굽힘·방향 맵과 선택된 면에만 내는 설정은 옮기지 않고 결과 창에 적습니다. V-Ray가 설치된 3ds Max에서 바꾸세요.

<b>Forest Pack</b>: 장면 전체나 선택된 물체를 바꿀 때 Forest Pack 물체는 <b>BlackBoxScatter</b>로 바뀝니다. 나무와 풀, 돌 하나하나가 Forest Pack이 놓은 자리와 방향, 크기를 그대로 가지므로, 저장한 장면은 Forest Pack이 없는 3ds Max에서도 열리고 렌더됩니다. 놓인 자리는 Forest Pack이 있어야 읽을 수 있으니, 자리를 그대로 지키려면 Forest Pack이 설치된 3ds Max에서 바꾸세요. <b>선택된 물체만 바꾸기...</b>로 Forest Pack 물체를 바꾸면 그 물체가 뿌리는 나무와 풀의 재질도 함께 바뀝니다.

뿌릴 물체와 비율·크기, 표면, 채울 영역과 비울 영역, 크기·회전·경사·겹침 값도 함께 옮겨지므로 Pattern을 Placed에서 Random으로 바꾸면 다시 뿌릴 수 있습니다. 장면의 물체가 아닌 것(판 모양과 라이브러리 물체)은 빠지고 결과 창에 적힙니다. Forest Color 맵은 물체마다 무작위로 고르는 맵이나 조금씩 다른 밝기로, Forest Edge 맵은 안에 든 맵만 남습니다. 장면 전체를 바꾸면 재질 편집기에만 남아 있던 옛 재질과 맵도 새것으로 바뀌어, 저장한 파일이 Forest Pack을 더 찾지 않습니다.

<b>Forest Pack이 없을 때</b>: Forest Pack이 없는 3ds Max에서 Forest Pack 물체가 든 장면을 열거나 합치면, BlackBoxScatter로 바꿀지 묻습니다. 이때는 놓인 자리를 읽을 수 없어서 Forest Pack의 설정으로 다시 뿌립니다. 뿌릴 물체와 비율·크기, 표면, 채울 영역과 비울 영역, 분포 맵과 그 크기에서 나온 양, 줄이 맞는 분포 맵(Grid, Staggered), 선을 따라 놓기(Along splines), 크기·회전·경사·높이·겹침·무리 짓기 값이 옮겨집니다. 모습은 비슷하지만 놓인 자리는 예전과 다릅니다. 손으로 놓은 물체도 설정으로 다시 뿌려지고 결과 창에 이름이 적힙니다. 기준 물체나 입자 위에 놓은 것, 판 모양, 라이브러리 물체는 옮길 수 없습니다. Forest Pack은 카메라에 보이는 곳에만 뿌릴 수 있지만 BlackBoxScatter는 영역 전체에 뿌리므로, 넓은 풀밭은 Limit(한도)를 확인하세요. 아니요를 고르면 장면을 다음에 열 때 다시 묻고, 바꿀 수 있는 물체가 하나도 없으면 묻지 않습니다. 스크립트나 창 없는 렌더에서는 묻지 않고 장면도 바꾸지 않습니다. 그때는 <b>BlackBoxRender.convertForest false false</b>로 바꿉니다.

<b>Chaos Scatter</b>: V-Ray나 Corona 장면의 Chaos Scatter 물체는 장면 전체나 선택된 물체를 바꿀 때 <b>BlackBoxScatter</b>로 바뀝니다. 어떤 설정과 맵으로 놓였든, 세 가지 방식(표면 위, 스플라인 따라, 상자 안) 모두 V-Ray나 Corona가 렌더하는 자리와 방향, 크기를 개체 하나하나 그대로 간직합니다. 그룹은 목록에서 물체 하나로 남습니다. 수십만 개도 1초 안에 바뀌고, 저장한 장면은 Chaos Scatter가 없는 3ds Max에서도 열리고 렌더됩니다.

뿌릴 물체와 비율, 표면이나 스플라인, 넣을 영역과 뺄 영역, 개수·크기·회전·표면 맞춤·경사·높이·겹침·밀도 맵 값도 함께 옮겨지므로 Pattern을 Placed에서 Random으로 바꾸면 다시 뿌릴 수 있습니다. 카메라에 보이는 곳에만 뿌리던 것은 화면 밖의 자리까지 모두 간직합니다. 가장자리 다듬기는 표면 가장자리에서 자르기로 바뀝니다. 움직이는 표면 위의 스캐터는 지금 프레임의 자리를 간직합니다. 놓인 자리는 Chaos Scatter가 있어야 읽을 수 있으니 Chaos Scatter가 설치된 3ds Max에서 바꾸세요. 스크립트에서는 <b>BlackBoxRender.convertChaosScatter false</b>로 Chaos Scatter 물체만 바꿉니다(true: 선택된 것만).

<b>V-Ray Clipper</b>는 장면 전체나 선택된 물체를 바꿀 때 <b>BlackBoxClip</b>으로 바뀝니다. 평면 클리퍼는 장면을 덮는 큰 상자가 되어 같은 평면에서 같은 쪽을 자릅니다. 메시로 자르는 클리퍼는 그 메시를 모양으로 쓰고, 안쪽을 자를지 바깥쪽을 자를지도 그대로 옮깁니다. 넣을 물체·뺄 물체 목록, 단면 재질, Use object material도 옮겨집니다. <b>Corona Slicer</b> 재질이 붙은 물체에는 그 물체를 모양으로 쓰는 BlackBoxClip이 새로 생깁니다(닫힌 모양만 자릅니다). 스크립트에서는 <b>BlackBoxRender.convertClippers false</b>로 클리퍼만 바꿀 수 있습니다(true: 선택된 것만).

V-Ray와 Corona 장면은 바꾸지 않고 그대로 렌더할 수도 있습니다. 재질을 BlackBoxMtl로 고쳐 쓰고 싶을 때만 아래 단추를 누릅니다(실행 취소 가능). Corona 프록시(.cgeo)는 Corona 없이 읽고, V-Ray 프록시(.vrmesh)는 V-Ray가 설치돼 있어야 읽습니다. V-Ray나 Corona 없이 쓰려면 아래의 BlackBoxProxy로 바꿉니다.

| 옵션 | 설명 |
|---|---|
| **모든 재질을 BlackBoxMtl로 바꾸기 (Convert All Materials to BlackBoxMtl)** | 장면의 모든 재질 바꾸기 |
| **선택된 물체의 재질 바꾸기 (Convert Materials of Selected Objects)** | 선택된 물체의 재질만 바꾸기 |
| **모든 조명을 BLACK BOX RENDER로 바꾸기 (Convert All Lights to BLACK BOX RENDER)** | 모든 조명 바꾸기 |
| **프록시를 BlackBoxProxy로 바꾸기... (Convert Proxies to BlackBoxProxy...)** | 모든 V-Ray·Corona 프록시를 .bbproxy 파일로 저장하고 BlackBoxProxy로 바꾸기 |


### BlackBoxProxy (V-Ray 없이 쓰는 프록시)

![](../installer/guide_img/p_proxy_ko.png)

*BlackBoxProxy의 설정 패널.*

1. 장면을 열고 먼저 저장합니다. V-Ray 프록시가 있으면 V-Ray가 있는 컴퓨터에서 하고, Corona 프록시는 Corona가 없어도 됩니다.
2. <b>프록시를 BlackBoxProxy로 바꾸기... (Convert Proxies to BlackBoxProxy...)</b>를 누릅니다. 장면 옆 <b>BlackBox_Proxies</b> 폴더에 .bbproxy 파일이 저장되고, 그 자리에 BlackBoxProxy가 들어갑니다.
3. V-Ray 재질과 조명을 썼다면 위의 재질·조명 바꾸기도 실행합니다. 장면을 저장하고 BlackBox_Proxies 폴더와 함께 옮깁니다.

CoronaShadowCatcherMtl, Matte surface를 켠 VRayMtlWrapper, 3ds Max의 Matte/Shadow는 <b>BlackBoxMatte</b>로, CoronaRaySwitchMtl과 VRayOverrideMtl은 <b>BlackBoxRaySwitch</b>로 바뀝니다. V-Ray 유리는 반사 Fresnel을 꺼도 유리로 바뀌고, Fog Units Scale이 켜져 있으면 안개 깊이를 cm로 읽습니다.

재질과 조명을 바꿀 때 V-Ray 비트맵도 반복, 자르기, 감마, 밝기를 그대로 둔 채 3ds Max의 일반 Bitmap으로 바뀝니다. 결과 창은 장면에 V-Ray가 필요한 것이 남아 있으면 <b>아직 V-Ray가 필요합니다 (Still needs V-Ray)</b> 뒤에 그 종류를, 없으면 <b>이제 이 장면에는 V-Ray가 없어도 됩니다 (The scene no longer needs V-Ray)</b>를 보여 줍니다.

위치, 인스턴스, 수정자, 재질 번호, UV가 그대로 유지됩니다. .vrmesh 파일은 바뀌지 않고, Ctrl+Z로 되돌릴 수 있습니다. 움직이는 프록시, 헤어, 파티클, 일부만 보이게 한 프록시는 바꾸지 않고 결과 창에 이유를 적습니다.

| 옵션 | 설명 |
|---|---|
| **파일 (File)** | .bbproxy 파일 |
| **표시 (Display)** | 화면에 보이는 모양. Preview는 간략한 모양, Box는 상자, Full mesh는 전체. 렌더에는 항상 전체 모양이 나옵니다. |


## 렌더 창

| 옵션 | 설명 |
|---|---|
| **지금 마치기 (Finish Now)** | 지금까지 렌더한 것에 디노이즈를 적용하고 끝냅니다. |
| **멈추기 (Stop)** | 렌더를 멈춥니다. 그때까지 계산한 것으로 노이즈를 제거해 최종 이미지와 채널을 만듭니다. 자동 저장은 하지 않고, 애니메이션은 여기서 멈춥니다. |
| **최종 렌더 (Final Render)** | 지금 3ds Max 장면을 최종 품질로 렌더합니다. |
| **실시간 켜짐 / 끄기 (Real-time On / Off)** | 실시간 렌더를 켜고 끕니다. 끄면 그때까지 계산한 화면으로 노이즈를 제거한 최종 이미지를 만듭니다. |
| **비율 / 긴 변 (Aspect / Longest Side)** | 렌더 크기. Render Setup에도 반영됩니다. |
| **실시간 크기 (Real-time Size)** | 실시간 화면의 긴 변 제한 |
| **저장... (Save...)** | 저장 |
| **영역 (Region)** | 켜고 이미지 위를 끌면 그 부분만 렌더합니다. 테두리 밖에는 지금까지의 이미지가 그대로 남습니다. 옆의 화살표에서 <b>영역 끌기</b>, <b>선택된 물체</b>, <b>이미지 전체</b> 가운데 고릅니다. |
| **선택된 물체 (Selected Objects)** | Region 옆 화살표에서 고르면 3ds Max에서 선택된 물체만 렌더합니다. 그 물체의 그림자나 반사가 다른 물체에 생긴 부분은 다시 그리지 않습니다. 최종 렌더가 끝나면 그 물체의 마스크 레이어가 Masks 탭에 저절로 생깁니다. 앞 이미지가 없으면 물체만 투명한 배경에 나옵니다. |
| **비교 (Compare)** | 지금 이미지를 왼쪽에 두고 바뀌는 이미지와 비교합니다. |
| **렌더 지우기 (Clear Render)** | 이전 렌더를 창에서 지웁니다. 채널과 메시지도 함께 지우고, 장면과 설정은 그대로 둡니다. |
| **맞춤 (Fit)** | 창에 맞게 보기 |


### Post (보정)

![](../installer/guide_img/w_post_ko.png)

*보정 탭. 길어서 세 줄로 나눠 놓았습니다.*

렌더를 다시 하지 않고 바로 바뀝니다. 저장한 파일은 화면에 보이는 그대로입니다. 슬라이더나 숫자를 마우스 오른쪽 단추로 누르면 처음 값으로 돌아갑니다. 바꾼 값 앞의 초록 점을 눌러도 같습니다.

| 옵션 | 설명 |
|---|---|
| **프리셋 (Presets)** | 보정 값 저장하고 불러오기 |
| **노출 (EV) (Exposure (EV))** | 노출 |
| **밝은 곳 압축 (Highlight Compress)** | 창문처럼 밝은 곳이 하얗게 날아가지 않게 누릅니다. |
| **톤 매핑 (Tone Mapping)** | ACES, AgX, Filmic 방식 |
| **대비 / 밝기 / 감마 (Contrast / Brightness / Gamma)** | 대비, 밝기, 중간 밝기 |
| **어두운 곳 밝게 / 흰색 / 검은색 (Lift Shadows / Whites / Blacks)** | 어두운 곳 올리기, 흰 점, 검은 점 |
| **필름 밝은 곳 / 필름 어두운 곳 (Film Highlights / Film Shadows)** | 필름처럼 밝은 곳과 어두운 곳을 부드럽게 |
| **카메라 노출 사용 (Use Camera Exposure)** | 3ds Max 카메라의 노출 값을 씁니다. |
| **LUT** | .cube, .3dl 파일로 색 분위기를 입힙니다. 기본 LUT 5개가 목록 맨 위에 있습니다: 영화 느낌의 Cinema Teal Orange, Film Warm, Bleach Bypass, 밝고 깨끗한 광고 느낌의 Commercial Clean, 부드럽고 따뜻한 Vlog Soft. LUT Amount로 세기를 정하고, Load LUT File...로 넣은 파일은 그 아래에 보입니다. |
| **노이즈 제거 (Denoise)** | 디노이즈 방식과 양. 렌더 뒤에도 바꿀 수 있습니다. |
| **화이트 밸런스(K) / 초록-자홍 (White Balance (K) / Green-Magenta)** | 색온도와 초록-자주 균형 |
| **채도 / 활기 (Saturation / Vibrance)** | 채도, 옅은 색 위주 채도 |
| **색상 균형 (Color Balance)** | 어두운 곳(Shadows), 중간(Midtones), 밝은 곳(Highlights)의 색 |
| **커브 (Curves)** | 밝기 곡선. 처음에는 양끝 점만 있는 직선입니다. 곡선을 누르면 그 자리에 점이 생기고(최대 4개) 끌어 옮깁니다. 점을 오른쪽 단추로 누르면 지우고, 빈 곳을 누르면 직선으로 돌아갑니다. |
| **빛 번짐 / 빛줄기 (Bloom / Glare)** | 밝은 곳의 번짐과 빛줄기 |
| **시작 밝기 (Threshold)** | 이보다 밝은 곳만 번집니다. |
| **가장자리 어둡게 (Vignette)** | 가장자리 어둡게 |
| **색 번짐 (Chromatic Aberr.)** | 가장자리 색 번짐 |
| **선명하게 / 필름 입자 (Sharpen / Film Grain)** | 선명하게, 필름 입자 |


### Lights (조명 목록과 조명 레이어)

![](../installer/guide_img/w_lights_ko.png)

*조명 탭.*

실시간이나 최종 렌더를 시작하면 장면의 모든 조명이 목록에 나옵니다. 인스턴스 조명은 한 줄로 묶이고, 이름은 같은 앞부분만 보입니다(CoronaLight001, 002, 003 → CoronaLight x3). 레이어에도 조명 하나로 들어갑니다. 조명마다 켜고 끄기, 밝기, 색을 렌더를 다시 하지 않고 바꿉니다. 값은 3ds Max 장면과 함께 저장되어 다음 렌더와 저장한 그림에도 적용됩니다.

조명마다 따로 렌더해 두므로 조명이나 레이어를 켜고 끄면 실시간 중에도, 렌더가 끝난 뒤에도 바로 보입니다. 그래픽카드 메모리가 모자랄 때만 실시간에서 다시 렌더합니다. 하늘을 끈 뒤처럼 남은 조명이 아주 어두우면 <b>노출 맞추기</b>를 눌러 보고, <b>노출 되돌리기</b>로 돌아갑니다.

3ds Max에서 선택된 조명은 목록에서 이름이 주황색으로 보입니다. 인스턴스 가운데 하나만 선택해도 같습니다. 이름 옆 화살표를 누르면 그 조명과 인스턴스가 모두 3ds Max에서 선택됩니다. <b>HDR</b>은 HDRI를 쓰는 조명이나 환경입니다. 색 칸은 장면에서 정한 조명 색을 그대로 보여 줍니다.

1. 목록에서 조명을 체크하고 <b>체크한 조명으로 새 레이어 (New Layer from Checked)</b>를 누릅니다.
2. 낮, 저녁, 포인트 조명처럼 레이어를 여러 개 만듭니다. 한 조명을 여러 레이어에 넣을 수 있습니다.
3. 레이어를 켜고 끄며 조명 느낌을 비교합니다. 레이어를 하나라도 켜 두면 그 안의 조명은 켜집니다.

레이어를 눌러 선택하면 그 레이어의 조명이 목록에서 초록으로 보이고, 3ds Max 뷰에서도 그 레이어의 BLACK BOX RENDER 조명이 초록으로 그려져 어느 조명이 들어 있는지 바로 알 수 있습니다. 렌더 창을 닫으면 원래 색으로 돌아옵니다.

| 옵션 | 설명 |
|---|---|
| **체크한 조명 넣기 / 체크한 조명 빼기 (Add Checked / Remove Checked)** | 선택된 레이어에 체크한 조명을 넣거나 뺍니다. 조명을 오른쪽 단추로 눌러도 됩니다. |
| **S** | 이 조명이나 레이어만 보기 |
| **조명 찾기 (Find a light)** | 이름으로 찾기 |
| **모든 조명 되돌리기 (Reset All Lights)** | 모든 조명을 처음 값으로. 레이어는 남습니다. |

조명이 아주 많아 메모리가 모자라면 Render Setup의 <b>조명 조절 (Light Mix)</b>를 <b>조명 그룹 번호별 (1~8) (By the Light Group numbers (1 to 8))</b>로 바꿉니다. 이때는 그룹 번호끼리 묶어 조절합니다. 목록의 조명 이름을 두 번 눌러도 3ds Max에서 그 조명이 선택됩니다.


### Channels (채널)

![](../installer/guide_img/w_channels_ko.png)

*채널 탭.*

| 옵션 | 설명 |
|---|---|
| **보기 (View)** | 볼 채널 고르기 |


### Masks (마스크 레이어)

![](../installer/guide_img/w_masks_ko.png)

*마스크 탭.*

1. 3ds Max에서 물체를 선택하고 <b>선택된 물체 추가 (Add Selected Objects)</b>(선택된 물체 추가)를 누르면 레이어가 생깁니다.
2. <b>Show in white</b>(흰색으로 할 것)에서 물체, 그림자, 반사, 굴절을 켭니다.
3. 최종 렌더를 하면 마스크도 이어서 계산됩니다.
4. Save 탭의 <b>모두 저장... (Save All...)</b>을 누르면 렌더 이미지와 마스크가 PSD 하나에 함께 저장됩니다. 마스크는 최종 이미지 위의 <b>마스크 (Masks)</b> 폴더에 들어 있고, 폴더는 꺼진 상태입니다.

| 옵션 | 설명 |
|---|---|
| **선택된 물체 추가 (Add Selected Objects)** | 3ds Max에서 선택된 물체로 새 레이어 |
| **선택된 재질 추가 (Add Their Material)** | 선택된 물체의 재질을 쓰는 모든 물체로 새 레이어 |
| **앞의 점** | 저장할지 말지 켜고 끄기 |
| **레이어 이름 두 번 누르기** | 이름 바꾸기 |
| **보기 / 돌아가기 (View / Back)** | 그 마스크 보기, 최종 이미지로 돌아가기 |
| **물체 (Object)** | 물체 자체 |
| **그림자 (Shadow)** | 그 물체가 다른 면의 빛을 가린 곳. 많이 가릴수록 희게 나옵니다. |
| **반사 (Reflection)** | 거울과 매끈한 면에 비친 모습 |
| **굴절 (Refraction)** | 유리 너머로 보이는 모습 |
| **추가 / 선택 빼기 (Add / Remove Selection)** | 3ds Max에서 선택된 물체를 이 레이어에 더하거나 빼기 |
| **3ds Max에서 선택 (Select in 3ds Max)** | 레이어의 물체를 3ds Max에서 선택 |
| **화살표** | 순서 바꾸기. 목록 순서대로 PSD에 쌓입니다. |
| **마스크 렌더 (Render Masks)** | 렌더한 뒤 레이어를 바꿨을 때 마스크만 다시 계산 |
| **눌러서 선택 (Pick by Click)** | 켜고 이미지에서 물체를 눌러 선택. By Object는 물체별, By Material은 재질별 |
| **새 레이어 / 이 레이어에 더하기 (New Layer / Add to This Layer)** | 누른 것으로 새 레이어를 만들거나 지금 레이어에 더하기 |

레이어는 3ds Max 장면 파일에 함께 저장됩니다.


### Save (저장)

![](../installer/guide_img/w_save_ko.png)

*저장 탭.*

| 옵션 | 설명 |
|---|---|
| **PNG 이미지 (PNG images)** | 최종 이미지, 채널, 마스크를 각각 PNG로 |
| **PSD 파일 하나 (모든 레이어) (One PSD file (all layers))** | PSD 하나에 모든 이미지를 레이어로 |
| **EXR (보정 전 원본 값) (EXR (raw values before post))** | 보정 전 값 |
| **재질마다 마스크 하나 / object (One mask per material / object)** | 재질마다, 물체마다 마스크를 자동으로 |
| **모두 저장... (Save All...)** | 고른 형식으로 모두 저장 |
| **최종 이미지만 (PNG)... (Final Image Only (PNG)...)** | 최종 이미지만 저장 |


### Settings (설정)

![](../installer/guide_img/w_settings_ko.png)

*설정 탭.*

| 옵션 | 설명 |
|---|---|
| **목표 노이즈 (%) (Target Noise (%))** | 3ds Max 없이 장면 파일을 열어 Render Again을 할 때 쓰는 노이즈 기준 |
| **렌더를 시작하면 창 열기 (Show window when rendering starts)** | 렌더할 때 창 열기 |
| **늘 맨 위에 (Always on top)** | 항상 위에 두기 |
| **사용 설명서 (User Guide)** | 이 도움말 열기 |
| **기록 (Log)** | 읽지 못한 항목과 걸린 시간 |


## AI 렌더

최종 렌더가 끝난 뒤 <b>AI 렌더 (AI Render)</b>를 누르면 렌더 창이 노드 화면으로 바뀝니다. 보정까지 적용된 렌더 이미지가 <b>원본 이미지 (Source Image)</b> 노드에 저절로 들어가 있습니다.

1. <b>AI 계정 (AI Accounts)</b>에서 Google API 키를 넣거나 Higgsfield에 로그인합니다(웹 브라우저가 열립니다). 키와 로그인 정보는 이 컴퓨터에 암호로 바꿔 저장합니다.
2. 시간대·날씨·느낌 그림을 고르거나, 바꾸고 싶은 점을 글로 적거나, 참고 이미지를 넣습니다.
3. AI 노드에서 서비스와 모델을 고르고 <b>이미지 만들기 (Create Image)</b>를 누릅니다. Higgsfield는 단추에 예상 크레딧이 먼저 보입니다.
4. <b>최종 결과 (Final Result)</b>에서 원본과 비교하고, 고칠 곳만 표시하거나 칠해서 다시 만들고, PSD로 저장합니다.

| 옵션 | 설명 |
|---|---|
| **+ 노드 (+ Node)** | 노드를 더합니다. 노드 옆의 점을 끌어 선을 잇고, 들어오는 선을 끌면 떼어집니다. |
| **영상 (Video)** | 이미지를 짧은 영상으로 만듭니다. |
| **맞춤 (Fit)** | 모든 노드가 보이게 |
| **처음 배치로 (Reset Nodes)** | 노드를 처음 배치로 되돌립니다. |
| **결과 지우기** | 오른쪽 결과 목록에서 이미지를 오른쪽 클릭하고 <b>선택된 결과 지우기</b>나 <b>결과 모두 지우기...</b>를 고릅니다. Ctrl이나 Shift를 누르고 클릭하면 여러 개를 선택하고, Del 키로도 지웁니다. 지운 파일은 휴지통으로 갑니다. 폴더에서 직접 지운 이미지도 목록에서 사라집니다. |

만들기 단추를 누르면 원본, 참고 이미지, 지시문이 고른 서비스로 전송되고 비용은 사용자 계정에 청구됩니다. 이미 시작한 작업은 취소해도 크레딧이 쓰일 수 있습니다.


## BLACK BOX 장면 파일 (.bbscene)

BLACK BOX RENDER로 세팅한 장면을 그림까지 함께 든 <b>.bbscene</b> 파일 하나로 저장할 수 있습니다. 다른 컴퓨터에서 열거나 텍스처 폴더가 옮겨진 뒤에 열어도 그림이 빠지지 않습니다.

1. 뷰포트의 빈 곳을 오른쪽 클릭하고 <b>BLACK BOX RENDER</b> &gt; <b>BLACK BOX 장면 저장...</b>을 고릅니다.
2. 다시 불러올 때는 <b>BLACK BOX 장면 열기...</b>를 고릅니다. 지금 장면이 비어 있지 않으면 새 장면을 먼저 시작할지, 지금 장면에 추가할지 묻습니다.
3. 그림은 파일 옆에 파일 이름 뒤에 <b>_files</b>가 붙은 폴더로 꺼내지고, 모든 맵이 그 폴더를 가리킵니다. 파일과 이 폴더를 함께 두세요. 폴더가 없어져도 파일을 다시 열면 새로 만들어집니다.

| 옵션 | 설명 |
|---|---|
| **저장되는 것** | 물체와 그 위치·레이어·보이기 설정·물체 ID, 재질과 맵, BLACK BOX 조명·해·카메라·클립·데칼·스캐터·프록시, 환경, 지금 보는 카메라나 뷰, 렌더 설정, 렌더 창의 보정값(Post), 조명 믹스(조명마다 켜고 끄기·밝기·색과 조명 레이어), 마스크 레이어. 보정값은 파일을 열면 바로 렌더 창에 나타납니다. 그림·HDRI·IES·프록시 파일은 파일 안에 들어갑니다. |
| **수정자가 있는 물체** | 수정자를 적용한 결과 모양으로 저장되고 Editable Poly로 열립니다. 인스턴스는 인스턴스로 남습니다. 렌더 두께를 준 스플라인은 그 메시로 저장됩니다. |
| **Displace 수정자** | 물체의 UV로 맵을 쓰는 Displace나 VRayDisplacementMod 수정자는 모양에 굽지 않습니다. 맵과 세기, 중심값을 그 물체 BlackBoxMtl의 Displacement로 옮겨서, 전처럼 렌더할 때 디테일이 만들어집니다. 같은 재질을 쓰는 다른 물체는 바뀌지 않습니다. |

저장되지 않는 것: 두께 없는 스플라인(헬퍼가 됩니다), 애니메이션(지금 프레임이 저장됩니다), 수정자 목록, 맵의 출력 곡선. 그룹은 그룹으로 열립니다. 3ds Max의 Noise, Gradient, Gradient Ramp는 같은 그림이 나오는 BlackBoxNoise와 BlackBoxGradient로, Smoke는 BlackBoxSmoke로 저장됩니다. 똑같이 옮길 수 없는 것(색 자리에 맵을 넣은 그라디언트, Lighting·Normal 종류, 출력 곡선을 쓴 것)과 그 밖의 예전 방식 맵만 3ds Max 맵 데이터로 통째로 들어갑니다. 이런 파일을 메뉴에서 열면 그 데이터를 읽을지 묻습니다. 3ds Max 파일을 여는 것과 같은 방식으로 읽으므로 믿을 수 있는 곳에서 받은 파일일 때만 예를 고르세요. 아니요를 고르거나 스크립트로 열면 그 맵은 기본 설정으로 열립니다. 파일 안에 적힌 네트워크 경로는 따라가지 않습니다. 똑같이 저장하지 못한 것은 결과 창에 나옵니다. 스크립트에서는 <b>BlackBoxRender.saveScene "파일" false</b>, <b>BlackBoxRender.openScene "파일" false</b>를 씁니다. 저장해도 .max 장면은 바뀌지 않습니다.


## 메뉴에 넣을 수 있는 명령

Customize &gt; Customize User Interface에서 분류 <b>BLACK BOX RENDER</b>를 고르고 메뉴, 툴바, 단축키로 끌어다 놓습니다.

| 옵션 | 설명 |
|---|---|
| **Use BLACK BOX RENDER** | 렌더러를 BLACK BOX RENDER로 바꾸기 |
| **BLACK BOX RENDER Render Window** | 렌더 창 열기 |
| **Convert V-Ray / Corona Scene, Convert Selected Objects** | 장면 전체 또는 선택된 물체의 재질, 조명, 카메라를 한 번에 바꾸기 |
| **Convert Materials / Convert Lights** | V-Ray·Corona 재질과 조명 바꾸기 |
| **Convert Proxies** | V-Ray·Corona 프록시를 BlackBoxProxy로 바꾸기 |
| **저장 / BLACK BOX 장면 열기 (Save / Open BLACK BOX Scene)** | 장면을 그림까지 든 .bbscene 파일 하나로 저장하고 다시 열기 |
| **Objects to Light** | 선택된 물체를 조명으로 |
| **Objects to Clip** | 선택된 물체를 자르는 모양(BlackBoxClip)으로 |
| **Aim Lights at Object** | 선택된 조명을 모두 누른 물체에 맞추기 |
| **PBR Material from Files** | PBR 그림 묶음으로 재질을 만들어 선택된 물체에 넣기. UV가 없으면 Triplanar로 넣습니다. |
| **추가 / Remove Dirt (Add / Remove Dirt)** | 선택된 물체의 BlackBoxMtl에 때 넣기·빼기 |
| **추가 / Remove Edge Wear (Add / Remove Edge Wear)** | 닳은 모서리 넣기·빼기 |
| **BlackBoxCamera from View** | 지금 뷰와 똑같이 보이는 BlackBoxCamera 만들기 |
| **Scatter on Surface** | 뿌릴 물체를 선택하고 실행한 뒤 덮을 면을 누르기 |
| **Randomize per Object On/Off** | 복사한 물체들이 똑같아 보이지 않게 맵을 조금씩 다르게 |


## 아직 지원하지 않는 것

모션 블러, 볼륨 안개, V-Ray·Corona 재질의 변위(범프로 대신함), 일부 스캐터 플러그인. 읽지 못한 항목은 렌더 창의 Log에 나옵니다.


## 3ds Max 버전

설치 프로그램이 컴퓨터에 있는 3ds Max 2018~2027을 모두 찾아 한 번에 설치합니다. 나중에 이 가운데 다른 버전을 더 설치해도 BLACK BOX RENDER가 바로 나타납니다.

3ds Max 2025부터는 색상 관리 기본값(OCIO)이 프레임 창과 저장 파일에 서로 다른 색 변환을 씁니다. 렌더가 저장한 파일과 BLACK BOX RENDER 창에서 저장한 파일은 BLACK BOX RENDER 창과 같습니다. Save File을 켠 렌더에서는 3ds Max 프레임 창이 다르게 보일 수 있으니 색은 BLACK BOX RENDER 창에서 확인하세요.


## 설치와 업데이트

3ds Max를 닫고 <code>BlackBoxRender_Setup.exe</code>를 실행합니다. 설치 창은 한글로 열리고, 창 가운데의 <b>English</b> 단추를 누르면 영어로 바뀝니다. 예전 버전 위에 설치해도 설정과 프리셋은 그대로 남습니다.

새 버전이 나오면 렌더 창 맨 위에 안내 줄이 나타납니다. <b>지금 업데이트 (Update Now)</b>를 누르면 새 설치 파일을 받아 릴리스에 올라온 파일과 같은지 확인한 뒤 바로 엽니다. 작업을 저장하고 3ds Max와 렌더 창을 닫은 다음 설치를 누르세요. <b>바뀐 점 보기 (What's New)</b>는 바뀐 점을 적은 쪽을 열고, <b>나중에 (Later)</b>는 창을 다음에 열 때까지 안내 줄을 숨깁니다.

설정 탭의 <b>업데이트 (Updates)</b> 칸에서 설치된 버전을 보고, <b>지금 새 버전 확인 (Check for Updates Now)</b>로 바로 확인하거나 자동 확인을 끌 수 있습니다. 확인할 때는 내려받는 곳에 최신 버전 번호만 물어보며, 사용자나 장면에 관한 것은 보내지 않습니다.


## 제거하기

Windows의 설치된 앱 목록에서 BLACK BOX RENDER를 제거하거나, 설치 폴더의 <code>Uninstall.exe</code>를 실행합니다.


## 만든 사람

- 만든 사람: xxxsky
- 유튜브: <a href="https://youtube.com/joycg">youtube.com/joycg</a>
- 커뮤니티: <a href="https://cafe.naver.com/xxxsky">cafe.naver.com/xxxsky</a>

© 2026 xxxsky. All rights reserved.

3ds Max는 Autodesk, Inc.의 상표입니다. BLACK BOX RENDER는 독립된 제품이며 Autodesk와 제휴하거나 Autodesk의 후원·보증을 받지 않습니다. V-Ray와 Corona는 각 소유자의 상표입니다.

