# Third-party software / 함께 쓰는 소프트웨어

None of these are stored in this repository. The setup file contains the run-time parts and their license texts (installed in `Contents\licenses`).

이 저장소에는 아래의 어느 것도 들어 있지 않습니다. 설치 파일에는 실행에 필요한 부분과 각 라이선스 글이 들어갑니다(`Contents\licenses`에 설치됨).

| Software | Version | Used for / 쓰는 곳 | License | In the setup file / 설치 파일에 포함 |
|---|---|---|---|---|
| NVIDIA OptiX | 8.1 | GPU ray tracing / GPU 광선 추적 | NVIDIA OptiX SDK License | No (it is part of the graphics driver) / 아니요(그래픽 드라이버에 들어 있음) |
| NVIDIA CUDA Toolkit | 12.6 | Compiling the GPU kernels / GPU 커널 컴파일 | NVIDIA CUDA EULA | No / 아니요 |
| Intel Embree | 4.5.0 | CPU ray tracing / CPU 광선 추적 | Apache-2.0 | `embree4.dll` |
| Intel Open Image Denoise | 2.5.1 | AI denoise / AI 노이즈 제거 | Apache-2.0 | `OpenImageDenoise*.dll` |
| Intel oneTBB | with Embree and OIDN | Threads / 스레드 | Apache-2.0 | `tbb12.dll` |
| Dear ImGui | 1.93.1 | Render window interface / 렌더 창 화면 | MIT | Compiled in / 프로그램 안에 포함 |
| Autodesk 3ds Max SDK | 2023 – 2027 | The plug-in / 플러그인 | Autodesk SDK License | No / 아니요 |
| Microsoft Visual C++ runtime | 14.x | Run-time library / 실행 라이브러리 | Microsoft redistributable | `msvcp140.dll`, `vcruntime140*.dll` |

OpenEXR is not built in. To read EXR textures and HDRI files the plug-in calls the OpenEXR library that 3ds Max itself installs.

OpenEXR은 따로 넣지 않습니다. EXR 텍스처와 HDRI는 3ds Max가 설치해 둔 OpenEXR 라이브러리를 불러서 읽습니다.

V-Ray and Corona are trademarks of their owners. BLACK BOX RENDER reads scenes made for them; it contains no code from them.

V-Ray와 Corona는 각 소유자의 상표입니다. BLACK BOX RENDER는 그 렌더러용으로 만든 장면을 읽을 뿐이며 그 코드를 담고 있지 않습니다.
