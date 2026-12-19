# 여러 물체의 설정 패널을 찍는다: pan.sh 이름 'MAXScript' [창 이름]
cd /e/SkyGI; D="powershell -NoProfile -ExecutionPolicy Bypass -File tools/drive.ps1"
echo "$2" > build/test/pan.ms; $D -Run build/test/pan.ms -Sec 40 | grep -v "^DONE"; sleep 1; $D -Shot pan_$1 -Win "${3:-Autodesk 3ds Max}"
