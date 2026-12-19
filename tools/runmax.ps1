# 사용: runmax.ps1 이름 [초]   tools\이름.ms 를 3ds Max 2024에서 화면 없이 실행한다
param([string]$Name, [int]$Sec = 420, [int]$Year = 2024)
$env:SKYGI_ENGINE = 'E:\SkyGI\build\core\SkyGI.exe'
New-Item -ItemType Directory -Force E:\SkyGI\build\test | Out-Null
Set-Content "E:\SkyGI\build\test\$Name.log" ""
$o = "E:\SkyGI\build\test\$Name.batch.txt"
$p = Start-Process "C:\Program Files\Autodesk\3ds Max $Year\3dsmaxbatch.exe" -ArgumentList "`"E:\SkyGI\tools\$Name.ms`"", '-v', '2' -RedirectStandardOutput $o -NoNewWindow -PassThru
if (-not $p.WaitForExit($Sec * 1000)) { "시간 초과. 시작한 프로세스 $($p.Id)만 끝냅니다"; Stop-Process -Id $p.Id -Force }
Get-Content "E:\SkyGI\build\test\$Name.log" -Encoding UTF8 -ErrorAction SilentlyContinue
"--- batch"; Get-Content $o -Encoding Unicode | Select-String -NotMatch "corona|Task Complet|^\s*$" | Select-Object -Last 8 -ErrorAction SilentlyContinue
