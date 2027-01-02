@echo off
setlocal
set VSLANG=1033
set Y=%2
if "%Y%"=="" set Y=2024
set TS=14.29
set STD=c++17
if %Y% GEQ 2025 set TS=14.44
if %Y% GEQ 2026 set STD=c++20
rem 3ds Max 2018-2022: old headers need relaxed string literals, and the older run-time in those versions has no vcruntime140_1.dll
set OC=& set OL=
if %Y% LEQ 2022 set OC=/Zc:strictStrings- /d2FH4-& set OL=/d2:-FH4- /DELAYLOAD:vcruntime140_1.dll delayimp.lib
set SDK=%~dp0third_party\maxsdk\%Y%\Program Files\Autodesk\3ds Max %Y% SDK\maxsdk
if "%Y%"=="2024" set SDK=C:\Program Files\Autodesk\3ds Max 2024 SDK\maxsdk
if not exist "%SDK%\include\max.h" ( echo NO_SDK %Y%& echo BUILD_FAIL& exit /b 1 )
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvarsall.bat" x64 -vcvars_ver=%TS% >nul
set L=%~dp0build\max\%Y%
if not exist %L%\%1 mkdir %L%\%1
pushd %~dp0max
set LIBS=core.lib geom.lib mesh.lib maxutil.lib maxscrpt.lib paramblk2.lib mnmath.lib bmm.lib gup.lib assetmanagement.lib gfx.lib imageViewers.lib GraphicsUtility.lib GraphicsDriver.lib RenderUtil.lib optimesh.lib MaxGraphicsObjects.lib DataBridge.lib comctl32.lib kernel32.lib user32.lib gdi32.lib comdlg32.lib advapi32.lib shell32.lib ole32.lib shlwapi.lib windowscodecs.lib
if "%1"=="probe" ( set SRC=probe.cpp& set OUT=SkyProbe.gup& set RES=) else ( set SRC=main.cpp material.cpp nodes.cpp renderer.cpp export.cpp convert.cpp sceneconv.cpp client.cpp maps.cpp pbr.cpp proxy.cpp live.cpp camera.cpp scatter.cpp scatview.cpp decal.cpp hdri.cpp uilang.cpp bmpmap.cpp mtl2.cpp filedlg.cpp scenefile.cpp& set OUT=BlackBoxRender.dlr& set RES=%L%\%1\SkyGI.res& rc /nologo /c65001 /I"%SDK%\include" /fo %L%\%1\SkyGI.res SkyGI.rc || goto err)
cl @cl_flags.rsp /std:%STD% %OC% /I"%SDK%\include" /Fo%L%\%1\ %SRC% || goto err
link /nologo /DLL %OL% /OUT:%L%\%1\%OUT% /LIBPATH:"%SDK%\lib\x64\Release" /IGNORE:4099 %L%\%1\*.obj %RES% %LIBS% || goto err
echo BUILD_OK
popd
exit /b 0
:err
echo BUILD_FAIL
popd
exit /b 1
