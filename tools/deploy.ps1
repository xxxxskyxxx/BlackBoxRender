# 시험용: 빌드한 파일을 설치 폴더에 넣는다. 쓰는 중인 파일은 이름을 바꿔 비켜 둔다
$d = 'C:\ProgramData\Autodesk\ApplicationPlugins\BlackBoxRender\Contents'; $s = Get-Date -Format HHmmss
Get-ChildItem $d -Recurse -Filter '*.old_*' | ForEach-Object { try { Remove-Item $_.FullName -Force -ErrorAction Stop } catch {} }
function Put-One($a, $b) { if (-not (Test-Path $a)) { return }; if ((Test-Path $b) -and (Get-FileHash $a).Hash -eq (Get-FileHash $b).Hash) { return }; if (Test-Path $b) { Rename-Item $b ((Split-Path $b -Leaf) + ".old_$s") }; Copy-Item $a $b; "updated $b" }
foreach ($y in 2023..2027) { Put-One "E:\SkyGI\build\max\$y\SkyGI\BlackBoxRender.dlr" "$d\$y\BlackBoxRender.dlr" }
Put-One 'E:\SkyGI\build\core\BlackBoxRender.exe' "$d\engine\BlackBoxRender.exe"; Put-One 'E:\SkyGI\installer\SkyGI.mcr' "$d\BlackBoxRender.mcr"
Get-ChildItem $d -Recurse -Filter '*.old_*' | ForEach-Object { try { Remove-Item $_.FullName -Force -ErrorAction Stop } catch { "in use: $($_.Exception.Message)" } }
