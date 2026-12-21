# 빌드와 배포

[English](BUILD.md)

## 준비물

| 무엇 | 버전 | 비고 |
|---|---|---|
| Visual Studio (C++ 데스크톱 개발) | MSVC 도구 14.44와 14.29 | 14.29는 3ds Max 2023·2024 플러그인, 14.44는 엔진과 2025 이상 플러그인에 씁니다. CMake와 Ninja는 Visual Studio에 든 것을 씁니다 |
| NVIDIA CUDA Toolkit | 12.6 | 환경 변수 `CUDA_PATH`가 있어야 합니다 |
| .NET Framework | 4.x | 설치 프로그램을 `csc.exe`로 컴파일합니다(Windows에 들어 있음) |
| Python | 3.10 이상 | 도구용. 일부 시험 도구는 `numpy`, `Pillow`를 씁니다 |

빌드 스크립트에는 Visual Studio 경로가 `C:\Program Files\Microsoft Visual Studio\18\Community`로 적혀 있습니다. 다른 곳에 설치했다면 `build_core.bat`, `build_kernels.bat`, `build_max.bat`의 그 줄을 고치세요. 저장소는 빈칸이 없는 경로에 두세요.

## third_party 폴더

다시 배포할 수 없는 SDK가 있어서 저장소에 넣지 않습니다. 각 사이트에서 받아 아래처럼 둡니다.

```
third_party/
  optix/optix-dev-8.1.0/include/        NVIDIA OptiX 8.1 헤더
  embree/{include,lib,bin}/             Intel Embree 4.5.0 (Windows x64)
  oidn/oidn-2.5.1.x64.windows/          Intel Open Image Denoise 2.5.1 (Windows x64)
  imgui/imgui-1.93.1/                   Dear ImGui 1.93.1 소스
  maxsdk/<연도>/Program Files/Autodesk/3ds Max <연도> SDK/maxsdk/
                                        3ds Max SDK 2023, 2025, 2026, 2027
```

3ds Max 2024 SDK만은 기본 설치 위치 `C:\Program Files\Autodesk\3ds Max 2024 SDK\maxsdk`에서 찾습니다. 필요한 연도만 받아도 됩니다(`tools\bmall.ps1 -Years 2024`).

## 빌드 순서

엔진과 렌더 창(`build\core\BlackBoxRender.exe`). `-Kernels`는 `core\sg_kernel.h`, `mask_kernel.h`, `optix_programs.cu`처럼 GPU 커널에 들어가는 파일을 고쳤을 때와 처음 빌드할 때 붙입니다. 끝에 `BUILD_OK`가 나옵니다.

```powershell
.\build.ps1 -Kernels -Core
```

플러그인(`build\max\<연도>\SkyGI\BlackBoxRender.dlr`). 연도마다 `BUILD_OK`가 나옵니다.

```powershell
.\tools\bmall.ps1
```

설치 파일(`dist\BlackBoxRender_Setup.exe`). `SETUP_OK`와 크기가 나옵니다.

```powershell
.\build_setup.ps1
```

### 시리얼 코드 (지금은 꺼 둠)

설치 파일은 시리얼 코드를 묻지 않습니다. 코드 검사는 나중에 판매할 때 쓰려고 소스(`installer\Serial.cs`, `installer\Keygen.cs`)에 그대로 두었습니다. 켜는 방법:

1. 시리얼 코드 발급기(`keygen\BlackBoxRender_Keygen.exe`)를 만듭니다. 처음 만들 때 비밀 키 `keygen\serial.key`도 함께 만듭니다. `KEYGEN_OK`와 키 지문 네 글자가 나옵니다.

   ```powershell
   .\build_keygen.ps1
   ```

2. 설치 파일을 `-Serial`로 만듭니다. 그러면 설치 파일이 키를 품고, 첫 화면에 시리얼 코드 칸이 나오며, 발급기로 만든 코드가 있어야 설치됩니다. 이때 나오는 키 지문이 발급기의 것과 같아야 합니다.

   ```powershell
   .\build_setup.ps1 -Serial
   ```

`keygen` 폴더(발급기, 비밀 키, 발급 기록 `issued.csv`)는 저장소에 올라가지 않습니다. 남에게 주지 말고 따로 백업해 두세요. 키가 바뀌면 그 전에 보낸 코드는 새 설치 파일에서 맞지 않습니다.

## 고칠 때 지킬 것

- 소스는 UTF-8(BOM)입니다. `build.ps1`이 BOM이 없는 파일에 붙여 줍니다.
- 코드가 있는 줄의 중간에 `//` 주석을 쓰지 않습니다(뒤의 코드가 주석이 됩니다). `/* */`를 씁니다. `python tools\cmt.py`가 검사하고, `bmall.ps1`이 빌드 전에 돌립니다.
- 화면 글은 코드에 영어로 쓰고, 한국어는 `core\lang_b.tsv`에 `영어<탭>한국어`로 넣은 뒤 `python tools\lang.py`를 돌립니다. 빠진 글을 알려 줍니다.
- 사용 설명서는 `tools\guide.py` 안의 글을 고치고 `python tools\guide.py`를 돌립니다. `installer\guide.html`, `guide_ko.html`과 `docs\GUIDE.md`, `GUIDE.ko.md`가 함께 만들어집니다. 만들어진 파일을 직접 고치지 않습니다.
- 함께 넣는 기본 LUT와 IES 파일(`installer\luts`, `installer\ies`)은 `python tools\stock.py`가 만듭니다. 거기의 식을 고치고 다시 돌립니다. 파일을 손으로 고치지 않습니다.
- 설명서의 그림은 `installer\guide_img`에 있습니다. `tools\drive.ps1 -Start`로 시험용 3ds Max를 띄우고 `python tools\gshots.py ko all`, `python tools\gshots.py en all`을 돌리면 다시 만듭니다. 칸을 모두 펼친 패널, 렌더 창의 탭, 예시 렌더가 나옵니다. 패널 글은 3ds Max를 켤 때 정해지므로 화면 언어를 먼저 맞춥니다. 이름이 `_ko`로 끝나는 것이 한글 화면입니다. 패널을 고친 뒤에 돌립니다.

## 시험

- 명령줄 렌더: `build\core\skygi_cli.exe 장면.sgs -o 결과 -w 640 -h 400 --spp 512`
- `tools\drive.ps1`은 시험용 3ds Max를 띄워 MAXScript를 하나씩 보냅니다. 이 도구들은 저장소가 `E:\SkyGI`에 있다고 보고 쓴 것이어서 다른 곳에서는 경로를 고쳐야 합니다.
- 업데이트 안내 시험: `python tools\fakeupd.py 8791 9.9.9 <아무 exe>`로 가짜 릴리스 서버를 띄우고, 환경 변수 `SKYGI_UPDATE_TEST=http://127.0.0.1:8791`을 준 채 `BlackBoxRender.exe`를 실행합니다. 127.0.0.1 주소만 받습니다.

## 새 버전 내기

업데이트 안내는 깃허브 저장소의 최신 릴리스를 봅니다. 저장소는 `core\version.h`의 `BBR_REPO`에 `"소유자/이름"`으로 적습니다. 비어 있으면 확인하지 않습니다. 로그인 없이 읽을 수 있어야 하므로 **공개 저장소**여야 합니다.

1. 버전을 올립니다. 버전이 적힌 모든 파일을 한 번에 고칩니다.

   ```powershell
   python tools\ver.py 0.2.0
   ```

2. `CHANGELOG.md`에 바뀐 점을 적습니다.
3. 위의 빌드 순서대로 엔진, 플러그인, 설치 파일을 다시 만듭니다.
4. 깃허브에서 태그 `v0.2.0`으로 릴리스를 만들고 `dist\BlackBoxRender_Setup.exe`를 **이 이름 그대로** 올립니다. 미리 보기(pre-release)나 초안은 안내에 나오지 않습니다.

그러면 예전 버전의 렌더 창이 열릴 때 새 버전을 알리고, "지금 업데이트"를 누르면 그 설치 파일을 받아 크기와 SHA-256(깃허브가 릴리스에 적어 둔 값)을 확인한 뒤 실행합니다. 릴리스의 버전이 설치된 버전보다 높을 때만, 그리고 그 릴리스에 설치 파일이 있을 때만 알립니다.
