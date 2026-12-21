# Build and release

[한국어](BUILD.ko.md)

## What you need

| What | Version | Notes |
|---|---|---|
| Visual Studio (Desktop development with C++) | MSVC tools 14.44 and 14.29 | 14.29 builds the plug-in for 3ds Max 2023 and 2024; 14.44 builds the engine and the plug-in for 2025 and later. CMake and Ninja come with Visual Studio |
| NVIDIA CUDA Toolkit | 12.6 | The `CUDA_PATH` environment variable must be set |
| .NET Framework | 4.x | The setup program is compiled with `csc.exe` (part of Windows) |
| Python | 3.10 or newer | For the tools. Some test tools use `numpy` and `Pillow` |

The build scripts expect Visual Studio in `C:\Program Files\Microsoft Visual Studio\18\Community`. If yours is elsewhere, change that line in `build_core.bat`, `build_kernels.bat` and `build_max.bat`. Keep the repository in a path without spaces.

## The third_party folder

Some SDKs may not be redistributed, so this folder is not in the repository. Download each one from its own site and place it like this:

```
third_party/
  optix/optix-dev-8.1.0/include/        NVIDIA OptiX 8.1 headers
  embree/{include,lib,bin}/             Intel Embree 4.5.0 (Windows x64)
  oidn/oidn-2.5.1.x64.windows/          Intel Open Image Denoise 2.5.1 (Windows x64)
  imgui/imgui-1.93.1/                   Dear ImGui 1.93.1 source
  maxsdk/<year>/Program Files/Autodesk/3ds Max <year> SDK/maxsdk/
                                        3ds Max SDK 2023, 2025, 2026, 2027
```

Only the 3ds Max 2024 SDK is looked for in its default install location, `C:\Program Files\Autodesk\3ds Max 2024 SDK\maxsdk`. You can install just the years you need (`tools\bmall.ps1 -Years 2024`).

## Build steps

The engine and the render window (`build\core\BlackBoxRender.exe`). Add `-Kernels` on the first build and after changing a file that goes into the GPU kernels, such as `core\sg_kernel.h`, `mask_kernel.h` or `optix_programs.cu`. It ends with `BUILD_OK`.

```powershell
.\build.ps1 -Kernels -Core
```

The plug-in (`build\max\<year>\SkyGI\BlackBoxRender.dlr`). Each year prints `BUILD_OK`.

```powershell
.\tools\bmall.ps1
```

The setup file (`dist\BlackBoxRender_Setup.exe`). It prints `SETUP_OK` and the size.

```powershell
.\build_setup.ps1
```

### Serial codes (off for now)

The setup file asks for no serial code. The serial check stays in the code (`installer\Serial.cs`, `installer\Keygen.cs`) for the day the renderer is sold. To turn it on:

1. Build the serial code tool (`keygen\BlackBoxRender_Keygen.exe`). The first build also makes the secret key `keygen\serial.key`. It prints `KEYGEN_OK` and the four-character key mark.

   ```powershell
   .\build_keygen.ps1
   ```

2. Build the setup file with `-Serial`. It then carries the key, shows a serial code box on its first screen and installs only with a code made by the tool. The key mark it prints must be the same as the tool's.

   ```powershell
   .\build_setup.ps1 -Serial
   ```

The `keygen` folder (the tool, the secret key and the list of issued codes `issued.csv`) is not part of the repository. Keep it to yourself and back it up: if the key changes, codes sent before no longer work with new setup files.

## Rules when changing code

- Source files are UTF-8 with BOM. `build.ps1` adds the BOM where it is missing.
- Do not put a `//` comment in the middle of a line of code (the code after it becomes a comment). Use `/* */`. `python tools\cmt.py` checks this and `bmall.ps1` runs it before building.
- Interface text is written in English in the code. Add the Korean to `core\lang_b.tsv` as `English<tab>Korean`, then run `python tools\lang.py`. It reports missing text.
- The user guide is written inside `tools\guide.py`. Run `python tools\guide.py` to make `installer\guide.html`, `guide_ko.html`, `docs\GUIDE.md` and `GUIDE.ko.md`. Do not edit those files by hand.
- The LUTs and IES files that come with the renderer (`installer\luts`, `installer\ies`) are made by `python tools\stock.py`. Change the formulas there and run it again; do not edit the files by hand.
- The pictures of the guide are in `installer\guide_img`. `python tools\gshots.py ko all` and `python tools\gshots.py en all` make them again from a test 3ds Max started with `tools\drive.ps1 -Start`: every panel with all rollouts open, the tabs of the render window and the example renders. Set the interface language first, because panel text is fixed when 3ds Max starts. Files ending in `_ko` are the Korean screens. Run it after changing a panel.

## Testing

- Command line render: `build\core\skygi_cli.exe scene.sgs -o result -w 640 -h 400 --spp 512`
- `tools\drive.ps1` starts a 3ds Max for testing and sends MAXScript to it. These tools were written for a repository at `E:\SkyGI`; change the paths if yours is elsewhere.
- Update notice: start a fake release server with `python tools\fakeupd.py 8791 9.9.9 <any exe>`, then run `BlackBoxRender.exe` with the environment variable `SKYGI_UPDATE_TEST=http://127.0.0.1:8791`. Only 127.0.0.1 addresses are accepted.

## Releasing a new version

The update notice looks at the latest release of a GitHub repository. Write the repository as `"owner/name"` in `BBR_REPO` in `core\version.h`. While it is empty nothing is checked. The repository must be **public**, because the check reads it without signing in.

1. Raise the version. This changes every file that holds it.

   ```powershell
   python tools\ver.py 0.2.0
   ```

2. Write the changes in `CHANGELOG.md`.
3. Build the engine, the plug-in and the setup file again, as above.
4. On GitHub, create a release with the tag `v0.2.0` and attach `dist\BlackBoxRender_Setup.exe` **under exactly that name**. Pre-releases and drafts are not announced.

From then on an older render window announces the new version when it opens. Update Now downloads that setup file, checks its size and SHA-256 (the value GitHub records for the release) and starts it. A release is announced only when its version is higher than the installed one and it has the setup file attached.
