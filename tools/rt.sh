# 시험 스크립트 하나를 돌리고 기록을 보여 준다: bash tools/rt.sh cv1 [초]
cd /e/SkyGI; : > build/test/drive.log; powershell -NoProfile -ExecutionPolicy Bypass -File tools/drive.ps1 -Run E:/SkyGI/build/test/$1.ms -Sec ${2:-240} | cut -c1-1500 | tail -90
