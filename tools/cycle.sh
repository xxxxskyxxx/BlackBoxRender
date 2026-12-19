# 시험용 3ds Max를 끄고, 빌드하고, 2024 시험본에 넣고, 다시 켠다.  cycle.sh [-c 엔진도 빌드]
D="powershell -NoProfile -ExecutionPolicy Bypass -File E:/SkyGI/tools/drive.ps1"; $D -Quit
if [ "$1" = "-c" ]; then powershell -NoProfile -ExecutionPolicy Bypass -File E:/SkyGI/build.ps1 -Core | tee /tmp/b1; grep -q BUILD_OK /tmp/b1 || exit 1; fi
powershell -NoProfile -ExecutionPolicy Bypass -File E:/SkyGI/tools/bmall.ps1 -Years 2024 | tee /tmp/b2; grep -q BUILD_OK /tmp/b2 || exit 1
cp /e/SkyGI/build/max/2024/SkyGI/BlackBoxRender.dlr /c/ProgramData/Autodesk/ApplicationPlugins/BlackBoxRender/Contents/2024/BlackBoxRender.dlr && $D -Start
