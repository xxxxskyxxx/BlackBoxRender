# BLACK BOX RENDER

A GI renderer for 3ds Max 2023 to 2027. It renders on an NVIDIA RTX graphics card, or on the CPU when no supported card is available.

[한국어 README](README.ko.md) · [User guide](docs/GUIDE.md) · [사용 설명서](docs/GUIDE.ko.md) · [Build and release](docs/BUILD.md) · [Changes](CHANGELOG.md)

![BLACK BOX RENDER](installer/art/banner.jpg)

Version 0.2 is a work in progress.

![The render window](installer/guide_img/w_main.jpg)

![Materials made with BlackBoxMtl](installer/guide_img/r_mtl.jpg)

The [user guide](docs/GUIDE.md) shows every panel and explains each option, with example renders for materials, lights, the sun and the camera.

## What it does

- **Real-time and final render in one window.** The image follows the scene while you move objects, lights and materials. Final Render stops by itself when the noise reaches the limit you set, then removes the rest with AI denoise.
- **GPU first, CPU as well.** Path tracing with NVIDIA OptiX on RTX cards and with Embree on the CPU. Both give the same image.
- **Reads V-Ray and Corona scenes.** Materials, lights, dome and environment HDRI, bitmaps, proxies and instanced lights are converted, and the result no longer needs the other renderer.
- **Its own materials, lights and objects.** BlackBoxMtl with quick PBR loading and smart maps, BlackBoxBitmap, BlackBoxRaySwitch, BlackBoxMatte, BlackBoxLight (area, dome, spline and object lights), BlackBoxSun with sky and HDRI, BlackBoxCamera, BlackBoxScatter, BlackBoxDecal, BlackBoxClip, BlackBoxProxy and displacement.
- **Work after the render.** Change exposure, tone mapping, LUT, curves and lens effects, and the brightness and color of every light or light layer, without rendering again.
- **Channels and masks.** Render channels, automatic and hand-made mask layers, saved as PNG files, one layered PSD, or EXR.
- **AI Render.** A node screen that continues from the final image with image and video models, using your own account.
- **Korean and English.** The whole interface switches with one button.
- **Update notice.** When a newer version is released, the render window says so and can download and start the new setup file.

The [user guide](docs/GUIDE.md) describes every feature.

## Requirements

- Windows 10 or 11, 64-bit
- 3ds Max 2023, 2024, 2025, 2026 or 2027
- For GPU rendering: an NVIDIA RTX graphics card with driver 555 or newer. Without one, rendering uses the CPU.

## Install

1. Download `BlackBoxRender_Setup.exe` from the [Releases page](https://github.com/xxxxskyxxx/BlackBoxRender/releases/latest).
2. Close 3ds Max and run it. The setup window opens in Korean; the **English** button in the middle switches it.
3. In 3ds Max, open Render Setup (F10) and set Renderer to **BLACK BOX RENDER**.

Setup installs for every 3ds Max from 2023 to 2027 it finds. To remove it, use the Windows list of installed apps.

## Folders

| Folder | Contents |
|---|---|
| `core/` | The render engine: scene format, GPU (OptiX) and CPU (Embree) back ends, post, saving, command line tool |
| `app/` | The render window (`BlackBoxRender.exe`): Dear ImGui interface, AI Render, update check |
| `max/` | The 3ds Max plug-in (`BlackBoxRender.dlr`): renderer, materials, lights, objects, scene conversion |
| `installer/` | Setup program, package file, user guide pages, artwork |
| `tools/` | Build helpers and test tools |
| `docs/` | User guide in Markdown, build and release notes |

`third_party/`, `build/` and `dist/` are not in the repository. [docs/BUILD.md](docs/BUILD.md) lists what to download and where to put it.

## Build

See [docs/BUILD.md](docs/BUILD.md). In short:

```powershell
.\build.ps1 -Kernels -Core
```

```powershell
.\tools\bmall.ps1
```

```powershell
.\build_setup.ps1
```

## Third-party software

BLACK BOX RENDER uses NVIDIA OptiX, Intel Embree, Intel Open Image Denoise, oneTBB and Dear ImGui, and the Autodesk 3ds Max SDK. See [THIRD_PARTY.md](THIRD_PARTY.md).

## Creator

| | |
|---|---|
| Creator | **xxxsky** |
| YouTube | [youtube.com/joycg](https://youtube.com/joycg) |
| Community | [cafe.naver.com/xxxsky](https://cafe.naver.com/xxxsky) |

## License

© 2026 xxxsky. All rights reserved. No open-source license has been chosen for the source code yet.

3ds Max is a trademark of Autodesk, Inc. BLACK BOX RENDER is an independent product and is not affiliated with, sponsored or endorsed by Autodesk.
