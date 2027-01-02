# BLACK BOX RENDER

A GI renderer for 3ds Max 2018 to 2027. It renders on an NVIDIA RTX graphics card, or on the CPU when no supported card is available.

3ds Max 2018~2027용 GI 렌더러입니다. NVIDIA RTX 그래픽카드로 렌더하고, 쓸 수 있는 카드가 없으면 CPU로 렌더합니다.

[User guide](docs/GUIDE.md) · [사용 설명서](docs/GUIDE.ko.md) · [Build and release](docs/BUILD.md) · [빌드와 배포](docs/BUILD.ko.md) · [Changes / 바뀐 점](CHANGELOG.md)

![BLACK BOX RENDER](installer/art/banner.jpg)

The current version is **0.4.5**, still a work in progress.

지금 버전은 **0.4.5**이며 아직 만드는 중입니다.

![The render window / 렌더 창](installer/guide_img/w_main_ko.jpg)

## New in 0.4 / 0.4에서 새로 생긴 것

- **GI Cache: interiors about three times faster.** The light that bounces between surfaces is calculated once before the render and reused. In an interior lit through windows (900 x 1200, RTX 4090) a 35 second render reached the noise level that V-Ray GPU reached in 128 seconds, at the same brightness. On by default in Render Setup.
  **GI 캐시: 실내가 약 세 배 빨라집니다.** 면 사이에서 튀는 빛을 렌더 전에 한 번 계산해 두고 다시 씁니다. 창으로 빛이 드는 실내 장면(900 x 1200, RTX 4090)에서 35초 렌더가 V-Ray GPU의 128초 렌더와 같은 노이즈 수준에 닿았고 밝기는 그대로입니다. 렌더 설정에서 기본으로 켜져 있습니다.
- **Converted V-Ray interiors look closer to V-Ray.** Glass, objects without a material, dome light direction, randomized wood maps and color bleeding now follow what V-Ray renders. BlackBoxMtl has a Color Bleed value for one material.
  **변환한 V-Ray 실내 장면이 V-Ray에 더 가깝게 나옵니다.** 유리, 재질 없는 물체, 돔 조명 방향, 무작위 나무 맵, 색 번짐이 V-Ray의 결과를 따릅니다. BlackBoxMtl에 재질 하나의 색 번짐 값이 생겼습니다.

## New in 0.3 / 0.3에서 새로 생긴 것

- **Animation without flicker.** Before rendering, GI is calculated along the camera path and shared by every frame, so the light does not flicker or sparkle between frames and each frame finishes sooner. Frames are saved as images and can be joined into one uncompressed AVI at the end.
  **흔들림 없는 애니메이션.** 렌더 전에 카메라 길을 따라 GI만 먼저 계산하고 모든 프레임이 그 값을 함께 써서, 프레임 사이에 빛이 흔들리거나 반짝이지 않고 프레임마다 더 빨리 끝납니다. 프레임을 이미지로 저장하고, 끝나면 압축 없는 AVI 하나로 묶을 수 있습니다.
- **Fast caustics.** One option on a material makes its reflection and refraction throw light patterns on the objects around it. Photons are sent once before the render, so it adds very little time.
  **빠른 코스틱.** 재질에서 옵션 하나를 켜면 반사와 굴절이 만드는 빛무늬가 주변 물체에 생깁니다. 렌더 전에 광자를 한 번 쏘아 모으는 방식이라 시간이 거의 늘지 않습니다.
- **Rounded edges.** Give a material a radius and its edges render rounded, without changing the model. Choose the edges of each object only, or also where objects of the same material meet.
  **둥근 모서리.** 재질에 반지름을 주면 모델을 바꾸지 않고 모서리가 둥글게 렌더됩니다. 물체마다 자기 모서리만, 또는 같은 재질의 물체끼리 만나는 곳까지 고를 수 있습니다.
- **BlackBoxScatter copies lights.** Scatter a light, or a group with a light in it (a street lamp with its pole), and the light is copied to every place.
  **조명도 뿌리는 BlackBoxScatter.** 조명이나 조명이 든 그룹(기둥과 묶은 가로등 등)을 뿌리면 조명이 자리마다 함께 복사됩니다.
- **Chaos Scatter becomes BlackBoxScatter.** Every instance stays exactly where V-Ray or Corona renders it, on surfaces, along splines or inside a box, and the converted scene opens without Chaos Scatter.
  **Chaos Scatter를 BlackBoxScatter로.** 표면 위든 스플라인 위든 상자 안이든, V-Ray나 Corona가 렌더하는 자리 그대로 개체 하나하나를 옮기고, 바꾼 장면은 Chaos Scatter 없이 열립니다.
- **V-Ray Clipper becomes BlackBoxClip.** A clipper plane or mesh cuts the same side after conversion, with its include / exclude list and cut-face material. An object with a Corona Slicer material gets a BlackBoxClip too.
  **V-Ray Clipper를 BlackBoxClip으로.** 평면이든 메시든 바꾼 뒤에도 같은 쪽을 자르고, 넣을 물체·뺄 물체 목록과 단면 재질도 옮깁니다. Corona Slicer 재질이 붙은 물체에도 BlackBoxClip이 생깁니다.

## What it does / 기능

### Rendering / 렌더

- **Real-time and final render in one window.** The image follows the scene while you move objects, lights and materials. Final Render stops by itself when the noise reaches the limit you set, then removes the rest with AI denoise.
  **실시간 렌더와 최종 렌더를 한 창에서.** 물체, 조명, 재질을 바꾸면 그림이 바로 따라옵니다. 최종 렌더는 노이즈가 정한 값에 이르면 스스로 멈추고, 남은 노이즈는 AI 노이즈 제거로 지웁니다.
- **GPU first, CPU as well.** Path tracing with NVIDIA OptiX on RTX cards and with Embree on the CPU. Both give the same image.
  **GPU 우선, CPU 겸용.** RTX 카드에서는 NVIDIA OptiX로, CPU에서는 Embree로 경로 추적을 합니다. 두 방식의 그림은 같습니다.
- **Animation.** Set the frame range, folder, file name and format, with GI calculated first and an AVI at the end as options.
  **애니메이션.** 프레임 범위, 폴더, 파일 이름과 확장자를 정해 렌더하고, GI 먼저 계산과 AVI 만들기를 고를 수 있습니다.
- **Caustics.** Calculated only for materials that have the option on.
  **코스틱.** 옵션을 켜 둔 재질에서만 계산합니다.

![Materials made with BlackBoxMtl / BlackBoxMtl로 만든 재질](installer/guide_img/r_mtl.jpg)

### Materials and maps / 재질과 맵

- **BlackBoxMtl.** Metal, glass, subsurface scattering, translucency, coat, sheen and emission in one material, with a whole PBR map set loaded in one step.
  금속·유리·속 산란·반투과·코팅·천 광택·발광을 한 재질에서 다루고, PBR 맵 한 벌을 한 번에 넣습니다.
- **Smart maps / 스마트 맵.** BlackBoxBitmap, BlackBoxAO, BlackBoxDirt, BlackBoxColorCorrect, BlackBoxUVRandom, BlackBoxAutoTile, BlackBoxMultiTex, BlackBoxNoise, BlackBoxSmoke, BlackBoxGradient, BlackBoxMix.
- **Special materials / 특수 재질.** BlackBoxRaySwitch (a different material for each kind of ray), BlackBoxMatte (a floor that only takes shadows), layered materials and displacement.
  BlackBoxRaySwitch(광선마다 다른 재질), BlackBoxMatte(그림자만 받는 바닥), 겹친 재질, 변위.

### Lights and camera / 조명과 카메라

- **BlackBoxLight.** Area, disk, sphere, cylinder, dome and spline lights, lights that make objects glow, and IES.
  면·원판·구·원통·돔·스플라인 조명과 물체를 빛나게 하는 조명, IES.
- **BlackBoxSun.** Sun and sky, sky HDRI and background.
  해와 하늘, 하늘 HDRI, 배경.
- **BlackBoxCamera.** Exposure, straight verticals, focus and blur (DOF).
  노출, 수직선 세우기, 초점과 흐림(DOF).

![Sun and sky / 해와 하늘](installer/guide_img/r_sun.jpg)

### Objects / 물체

- **BlackBoxScatter.** Scatters objects, groups and lights over surfaces, with patterns, areas, density maps, and fur and grass. It converts Forest Pack and Chaos Scatter objects.
  표면에 물체·그룹·조명을 뿌립니다. 배치 무늬, 영역, 밀도 맵, 털과 풀 만들기가 있고 Forest Pack과 Chaos Scatter 물체를 바꿔 줍니다.
- **BlackBoxDecal, BlackBoxClip, BlackBoxProxy.** Stickers on surfaces, cutaway views, and heavy models kept in a file.
  스티커 붙이기, 잘라 보기, 무거운 모델을 파일로 빼 두기.

### Scenes from other renderers / 다른 렌더러의 장면

- **Reads V-Ray and Corona scenes.** Materials, lights, dome and environment HDRI, bitmaps, proxies and instanced lights are converted, and the result no longer needs the other renderer.
  **V-Ray·Corona 장면 읽기.** 재질, 조명, 돔과 환경 HDRI, 비트맵, 프록시, 인스턴스 조명을 바꿔 주고, 바꾼 장면은 원래 렌더러 없이 열립니다.

### After the render / 렌더 뒤

- **Post.** Change exposure, tone mapping, LUT, curves and lens effects, and the brightness and color of every light or light layer, without rendering again.
  **보정.** 노출, 톤 매핑, LUT, 커브, 렌즈 효과와 조명별·조명 레이어별 밝기와 색을 다시 렌더하지 않고 바꿉니다.
- **Channels and masks.** Render channels, automatic and hand-made mask layers, saved as PNG files, one layered PSD, or EXR.
  **채널과 마스크.** 렌더 채널, 자동 마스크와 직접 만든 마스크 레이어를 PNG, 레이어가 든 PSD 하나, EXR로 저장합니다.
- **AI Render.** A node screen that continues from the final image with image and video models, using your own account.
  **AI 렌더.** 최종 그림에서 이어서 이미지·영상 모델로 작업하는 노드 화면입니다. 사용자의 계정을 씁니다.

### Also / 그 밖에

- **Korean and English.** The whole interface switches with one button.
  **한국어와 영어.** 단추 하나로 화면 전체가 바뀝니다.
- **Update notice.** When a newer version is released, the render window says so and can download and start the new setup file.
  **업데이트 안내.** 새 버전이 나오면 렌더 창이 알려 주고, 새 설치 파일을 받아 바로 실행할 수 있습니다.

## Requirements / 필요한 것

- Windows 10 or 11, 64-bit / Windows 10 또는 11 (64비트)
- 3ds Max 2018 to 2027 / 3ds Max 2018~2027
  3ds Max 2018 to 2022 are new and have been tested less. In these versions the Full preview of BlackBoxScatter draws simpler shapes, and very large scatters redraw more slowly.
  2018~2022는 새로 지원하는 버전이라 시험이 적습니다. 이 버전에서는 BlackBoxScatter의 전체 미리보기가 단순한 모양으로 그려지고, 아주 많이 뿌리면 화면이 느려집니다.
- For GPU rendering: an NVIDIA RTX graphics card with driver 555 or newer. Without one, rendering uses the CPU.
  GPU 렌더: NVIDIA RTX 그래픽카드와 드라이버 555 이상. 없으면 CPU로 렌더합니다.

## Install / 설치

1. Download `BlackBoxRender_Setup.exe` from the [Releases page](https://github.com/xxxxskyxxx/BlackBoxRender/releases/latest).
   [Releases 쪽](https://github.com/xxxxskyxxx/BlackBoxRender/releases/latest)에서 `BlackBoxRender_Setup.exe`를 내려받습니다.
2. Close 3ds Max and run it. The setup window opens in Korean; the **English** button in the middle switches it.
   3ds Max를 닫고 실행합니다. 설치 창은 한글로 열리고, 가운데의 **English** 단추로 영어로 바꿀 수 있습니다.
3. In 3ds Max, open Render Setup (F10) and set Renderer to **BLACK BOX RENDER**.
   3ds Max에서 Render Setup(F10)을 열고 Renderer를 **BLACK BOX RENDER**로 정합니다.

| 1. Start / 시작 | 2. Done / 끝 |
|---|---|
| ![Setup window / 설치 창](docs/img/setup_start_ko.png) | ![Installed / 설치 끝](docs/img/setup_done_ko.png) |
| ![Setup window in English / 영어 설치 창](docs/img/setup_start_en.png) | ![Installed, in English / 영어 설치 끝](docs/img/setup_done_en.png) |

The window lists the 3ds Max versions it found. Press **Install** (설치), wait for the bar to fill, then **Close** (닫기). It takes a few seconds and needs no administrator rights.

설치 창에는 컴퓨터에서 찾은 3ds Max 버전이 나옵니다. **설치**를 누르고 막대가 다 차면 **닫기**를 누릅니다. 몇 초면 끝나고 관리자 권한은 필요 없습니다.

Setup installs for every 3ds Max from 2018 to 2027 it finds. To remove it, use the Windows list of installed apps.

설치 프로그램은 컴퓨터에 있는 3ds Max 2018~2027 모두에 한 번에 설치합니다. 제거는 Windows의 설치된 앱 목록에서 합니다.

## Good to know / 알아 둘 점

- The first GPU render after installing a new version can take a few minutes to get ready. This happens once.
  새 버전을 설치한 뒤 처음 GPU로 렌더할 때는 준비에 몇 분이 걸릴 수 있습니다. 한 번뿐입니다.
- Calculating GI first is for animations where only the camera moves. Turn it off when objects or lights move.
  애니메이션의 GI 먼저 계산은 카메라만 움직이는 장면용입니다. 물체나 조명이 움직이면 끄고 렌더합니다.
- Caustics appear in the final render only, not in the real-time render.
  코스틱은 최종 렌더에만 나오고 실시간 렌더에는 나오지 않습니다.
- BlackBoxScatter copies area, disk, sphere, cylinder, spot and IES lights. Sun, dome, spline, mesh and object lights are not copied.
  BlackBoxScatter가 복사하는 조명은 사각·원판·구·원통·스폿·IES 조명입니다. 해, 돔, 스플라인, 메시, 물체 조명은 복사하지 않습니다.

## Folders / 폴더

| Folder | Contents | 내용 |
|---|---|---|
| `core/` | The render engine: scene format, GPU (OptiX) and CPU (Embree) back ends, post, saving, command line tool | 렌더 엔진: 장면 형식, GPU·CPU 계산, 보정, 저장, 명령줄 도구 |
| `app/` | The render window (`BlackBoxRender.exe`): interface, AI Render, update check | 렌더 창: 화면, AI 렌더, 업데이트 확인 |
| `max/` | The 3ds Max plug-in (`BlackBoxRender.dlr`): renderer, materials, lights, objects, scene conversion | 3ds Max 플러그인: 렌더러, 재질, 조명, 물체, 장면 변환 |
| `installer/` | Setup program, package file, user guide pages, artwork | 설치 프로그램, 패키지 파일, 사용 설명서, 그림 |
| `tools/` | Build helpers and test tools | 빌드 도구와 시험 도구 |
| `docs/` | User guide in Markdown, build and release notes | Markdown 사용 설명서, 빌드와 배포 방법 |

`third_party/`, `build/` and `dist/` are not in the repository. [docs/BUILD.md](docs/BUILD.md) lists what to download and where to put it.

`third_party/`, `build/`, `dist/`는 저장소에 올리지 않습니다. 무엇을 내려받아 어디에 두는지는 [docs/BUILD.ko.md](docs/BUILD.ko.md)에 있습니다.

## Build / 빌드

See [docs/BUILD.md](docs/BUILD.md) / [docs/BUILD.ko.md](docs/BUILD.ko.md). In short / 줄이면:

```powershell
.\build.ps1 -Kernels -Core
```

```powershell
.\tools\bmall.ps1
```

```powershell
.\build_setup.ps1
```

## Third-party software / 함께 쓰는 소프트웨어

NVIDIA OptiX, Intel Embree, Intel Open Image Denoise, oneTBB, Dear ImGui, Autodesk 3ds Max SDK. See / 자세히는 [THIRD_PARTY.md](THIRD_PARTY.md).

## Creator / 만든 사람

| | |
|---|---|
| Creator / 만든 사람 | **xxxsky** |
| YouTube / 유튜브 | [youtube.com/joycg](https://youtube.com/joycg) |
| Community / 커뮤니티 | [cafe.naver.com/xxxsky](https://cafe.naver.com/xxxsky) |

## License / 라이선스

© 2026 xxxsky. All rights reserved. No open-source license has been chosen for the source code yet.

소스 코드의 공개 라이선스는 아직 정하지 않았습니다.

3ds Max is a trademark of Autodesk, Inc. BLACK BOX RENDER is an independent product and is not affiliated with, sponsored or endorsed by Autodesk.

3ds Max는 Autodesk, Inc.의 상표입니다. BLACK BOX RENDER는 독립된 제품이며 Autodesk와 제휴하거나 Autodesk의 후원·보증을 받지 않습니다.
