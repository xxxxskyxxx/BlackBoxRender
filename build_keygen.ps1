# 시리얼 코드 발급기 만들기: keygen\BlackBoxRender_Keygen.exe
# keygen 폴더에는 비밀 키(serial.key)와 발급 기록(issued.csv)이 함께 있다. 이 폴더는 저장소에 올리지 않고 남에게 주지 않는다
# 키가 없으면 새로 만든다. 키가 바뀌면 전에 보낸 코드는 새 설치 파일에서 맞지 않으므로 이 폴더를 백업해 둔다
$ErrorActionPreference = 'Stop'
$r = Split-Path -Parent $MyInvocation.MyCommand.Path; $d = "$r\keygen"; New-Item -ItemType Directory -Force $d | Out-Null; $x = "$d\BlackBoxRender_Keygen.exe"
$ico = Get-ChildItem "$r\app" -Filter *.ico | Select-Object -First 1; $ia = @(); if ($ico) { $ia = @("/win32icon:$($ico.FullName)") }
& C:\Windows\Microsoft.NET\Framework64\v4.0.30319\csc.exe /nologo /target:winexe /platform:x64 /optimize+ /codepage:65001 "/win32manifest:$r\installer\setup.manifest" @ia "/out:$x" "$r\installer\Keygen.cs" "$r\installer\Serial.cs"
if ($LASTEXITCODE) { 'KEYGEN_FAIL'; return }
$had = Test-Path "$d\serial.key"; $p = Start-Process $x '/init' -PassThru -Wait; if ($p.ExitCode -or -not (Test-Path "$d\serial.key")) { 'KEYGEN_FAIL serial.key could not be read or made'; return }
$kt = (Get-Content "$d\serial.key" -Raw).Trim(); $kb = [byte[]](0..31 | ForEach-Object { [Convert]::ToByte($kt.Substring($_ * 2, 2), 16) })
"KEYGEN_OK key $([BitConverter]::ToString([Security.Cryptography.SHA256]::Create().ComputeHash($kb), 0, 2).Replace('-', '')) ($(if ($had) { 'kept' } else { 'NEW' }))"
