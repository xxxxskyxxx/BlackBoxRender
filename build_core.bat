@echo off
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" -vcvars_ver=14.44 >nul
set "PATH=%PATH%;C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja"
if not exist "%~dp0build" mkdir "%~dp0build"
cmake -S "%~dp0." -B "%~dp0build\core" -G Ninja -DCMAKE_BUILD_TYPE=Release >"%~dp0build\cmake.log" 2>&1 || (type "%~dp0build\cmake.log" & exit /b 1)
cmake --build "%~dp0build\core" || exit /b 1
set "O=%~dp0third_party\oidn\oidn-2.5.1.x64.windows\bin"
copy /y "%~dp0build\blackbox_kernels.optixir" "%~dp0build\core\" >nul
for %%f in (OpenImageDenoise.dll OpenImageDenoise_core.dll OpenImageDenoise_device_cpu.dll OpenImageDenoise_device_cuda.dll tbb12.dll) do copy /y "%O%\%%f" "%~dp0build\core\" >nul
copy /y "%~dp0third_party\embree\bin\embree4.dll" "%~dp0build\core\" >nul
echo BUILD_OK
