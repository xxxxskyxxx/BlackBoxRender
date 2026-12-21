# BLACK BOX RENDER

3ds Max 2023~2027용 GI 렌더러입니다. NVIDIA RTX 그래픽카드로 렌더하고, 쓸 수 있는 카드가 없으면 CPU로 렌더합니다.

[English README](README.md) · [사용 설명서](docs/GUIDE.ko.md) · [User guide](docs/GUIDE.md) · [빌드와 배포](docs/BUILD.ko.md) · [바뀐 점](CHANGELOG.md)

![BLACK BOX RENDER](installer/art/banner.jpg)

버전 0.2는 아직 만드는 중입니다.

![렌더 창](installer/guide_img/w_main_ko.jpg)

![BlackBoxMtl로 만든 재질](installer/guide_img/r_mtl.jpg)

[사용 설명서](docs/GUIDE.ko.md)에 모든 패널의 화면과 옵션 설명, 재질·조명·해·카메라의 예시 렌더가 있습니다.

## 기능

- **실시간 렌더와 최종 렌더를 한 창에서.** 물체, 조명, 재질을 바꾸면 그림이 바로 따라옵니다. 최종 렌더는 노이즈가 정한 값에 이르면 스스로 멈추고, 남은 노이즈는 AI 노이즈 제거로 지웁니다.
- **GPU 우선, CPU 겸용.** RTX 카드에서는 NVIDIA OptiX로, CPU에서는 Embree로 경로 추적을 합니다. 두 방식의 그림은 같습니다.
- **V-Ray·Corona 장면 읽기.** 재질, 조명, 돔과 환경 HDRI, 비트맵, 프록시, 인스턴스 조명을 바꿔 주고, 바꾼 장면은 원래 렌더러 없이 열립니다.
- **전용 재질·조명·물체.** PBR 맵 빠르게 넣기와 스마트 맵이 있는 BlackBoxMtl, BlackBoxBitmap, BlackBoxRaySwitch, BlackBoxMatte, BlackBoxLight(면·돔·스플라인·물체 조명), 하늘과 HDRI가 있는 BlackBoxSun, BlackBoxCamera, BlackBoxScatter, BlackBoxDecal, BlackBoxClip, BlackBoxProxy, 변위.
- **렌더 뒤 보정.** 노출, 톤 매핑, LUT, 커브, 렌즈 효과와 조명별·조명 레이어별 밝기와 색을 다시 렌더하지 않고 바꿉니다.
- **채널과 마스크.** 렌더 채널, 자동 마스크와 직접 만든 마스크 레이어를 PNG, 레이어가 든 PSD 하나, EXR로 저장합니다.
- **AI 렌더.** 최종 그림에서 이어서 이미지·영상 모델로 작업하는 노드 화면입니다. 사용자의 계정을 씁니다.
- **한국어와 영어.** 단추 하나로 화면 전체가 바뀝니다.
- **업데이트 안내.** 새 버전이 나오면 렌더 창이 알려 주고, 새 설치 파일을 받아 바로 실행할 수 있습니다.

모든 기능의 설명은 [사용 설명서](docs/GUIDE.ko.md)에 있습니다.

## 필요한 것

- Windows 10 또는 11 (64비트)
- 3ds Max 2023, 2024, 2025, 2026, 2027 중 하나
- GPU 렌더: NVIDIA RTX 그래픽카드와 드라이버 555 이상. 없으면 CPU로 렌더합니다.

## 설치

1. [Releases 쪽](https://github.com/xxxxskyxxx/BlackBoxRender/releases/latest)에서 `BlackBoxRender_Setup.exe`를 내려받습니다.
2. 3ds Max를 닫고 실행합니다. 설치 창은 한글로 열리고, 가운데의 **English** 단추로 영어로 바꿀 수 있습니다.
3. 3ds Max에서 Render Setup(F10)을 열고 Renderer를 **BLACK BOX RENDER**로 정합니다.

설치 프로그램은 컴퓨터에 있는 3ds Max 2023~2027 모두에 한 번에 설치합니다. 제거는 Windows의 설치된 앱 목록에서 합니다.

## 폴더

| 폴더 | 내용 |
|---|---|
| `core/` | 렌더 엔진: 장면 형식, GPU(OptiX)·CPU(Embree) 계산, 보정, 저장, 명령줄 도구 |
| `app/` | 렌더 창(`BlackBoxRender.exe`): Dear ImGui 화면, AI 렌더, 업데이트 확인 |
| `max/` | 3ds Max 플러그인(`BlackBoxRender.dlr`): 렌더러, 재질, 조명, 물체, 장면 변환 |
| `installer/` | 설치 프로그램, 패키지 파일, 사용 설명서, 그림 |
| `tools/` | 빌드 도구와 시험 도구 |
| `docs/` | Markdown 사용 설명서, 빌드와 배포 방법 |

`third_party/`, `build/`, `dist/`는 저장소에 올리지 않습니다. 무엇을 내려받아 어디에 두는지는 [docs/BUILD.ko.md](docs/BUILD.ko.md)에 있습니다.

## 빌드

자세한 방법은 [docs/BUILD.ko.md](docs/BUILD.ko.md)에 있습니다. 줄이면 이렇습니다.

```powershell
.\build.ps1 -Kernels -Core
```

```powershell
.\tools\bmall.ps1
```

```powershell
.\build_setup.ps1
```

## 함께 쓰는 소프트웨어

NVIDIA OptiX, Intel Embree, Intel Open Image Denoise, oneTBB, Dear ImGui와 Autodesk 3ds Max SDK를 씁니다. [THIRD_PARTY.md](THIRD_PARTY.md)를 보세요.

## 만든 사람

| | |
|---|---|
| 만든 사람 | **xxxsky** |
| 유튜브 | [youtube.com/joycg](https://youtube.com/joycg) |
| 커뮤니티 | [cafe.naver.com/xxxsky](https://cafe.naver.com/xxxsky) |

## 라이선스

© 2026 xxxsky. All rights reserved. 소스 코드의 공개 라이선스는 아직 정하지 않았습니다.

3ds Max는 Autodesk, Inc.의 상표입니다. BLACK BOX RENDER는 독립된 제품이며 Autodesk와 제휴하거나 Autodesk의 후원·보증을 받지 않습니다.
