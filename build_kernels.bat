@echo off
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" -vcvars_ver=14.44 >nul
if not exist "%~dp0build" mkdir "%~dp0build"
"%CUDA_PATH%\bin\nvcc.exe" --optix-ir -O3 --use_fast_math -std=c++17 -m64 -Xcompiler /utf-8 -I"%~dp0third_party\optix\optix-dev-8.1.0\include" -o "%~dp0build\blackbox_kernels.optixir" "%~dp0core\optix_programs.cu" || exit /b 1

