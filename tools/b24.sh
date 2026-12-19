# 한 해 플러그인만 빌드하고 오류를 보여 준다: bash tools/b24.sh 2024
cd /e/SkyGI; Y=${1:-2024}; powershell -NoProfile -ExecutionPolicy Bypass -File tools/bmall.ps1 -Years $Y 2>&1 | tail -1; python -c "
import re;s=open('build/max_log_$Y.txt','rb').read().decode('cp949','replace')
for l in dict.fromkeys(l for l in s.splitlines() if 'error' in l):print(l[:300])"
