# 설치 시험: 창 캡처 -> 조용히 업그레이드 -> 파일 목록 확인
$root = 'C:\ProgramData\Autodesk\ApplicationPlugins\SkyGI'; $exe = 'E:\SkyGI\dist\SkyGI_Setup.exe'
$p = Start-Process $exe -PassThru; Start-Sleep 4; $p.Refresh(); "title: $($p.MainWindowTitle)"
& E:\SkyGI\tools\shot.ps1 $p.MainWindowTitle E:\SkyGI\build\test\setup.png; Stop-Process -Id $p.Id
"before: " + ((Get-ChildItem "$root\Contents" -Recurse -Filter *.dlr).FullName.Replace($root,'') -join ' ')
$q = Start-Process $exe '/S' -PassThru -Wait; "exit $($q.ExitCode)"
"after: " + ((Get-ChildItem "$root\Contents" -Recurse -Filter *.dlr).FullName.Replace($root,'') -join ' ')
foreach ($y in 2023..2027) { "$y same: " + ((Get-FileHash "$root\Contents\$y\SkyGI.dlr").Hash -eq (Get-FileHash "E:\SkyGI\build\max\$y\SkyGI\SkyGI.dlr").Hash) }
Get-ItemProperty 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\*','HKLM:\Software\Microsoft\Windows\CurrentVersion\Uninstall\*' -ErrorAction SilentlyContinue | Where-Object DisplayName -like 'SkyGI*' | Select-Object DisplayName, DisplayVersion | Format-List
