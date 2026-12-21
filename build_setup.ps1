# 설치 파일 만들기: dist\BlackBoxRender_Setup.exe
# 기본은 시리얼 코드를 묻지 않는 설치 파일이다. 판매할 때 -Serial을 주면 코드를 묻는 설치 파일을 만든다. 그때는 keygen\serial.key가 있어야 한다(build_keygen.ps1이 만든다)
param([switch]$Serial)
$ErrorActionPreference = 'Stop'
$r = Split-Path -Parent $MyInvocation.MyCommand.Path; $stamp = Get-Date -Format 'yyyyMMdd_HHmmss'
$s = "$r\build\stage_$stamp"; $c = "$s\Contents"; $e = "$c\engine"; $l = "$c\licenses"
$key = "$r\keygen\serial.key"; $ka = @(); $kn = 'serial check off'
if ($Serial) {
  if (-not (Test-Path $key)) { 'SETUP_FAIL no keygen\serial.key: run build_keygen.ps1 first'; return }
  $kt = (Get-Content $key -Raw).Trim(); if ($kt -notmatch '^[0-9A-Fa-f]{64}$') { 'SETUP_FAIL keygen\serial.key is not 64 hex characters'; return }
  $kb = [byte[]](0..31 | ForEach-Object { [Convert]::ToByte($kt.Substring($_ * 2, 2), 16) }); $ka = @("/resource:$key,serial.key"); $kn = 'serial check on, key ' + [BitConverter]::ToString([Security.Cryptography.SHA256]::Create().ComputeHash($kb), 0, 2).Replace('-', '')
}
New-Item -ItemType Directory -Force $e, $l, "$r\dist" | Out-Null
Copy-Item "$r\installer\PackageContents.xml" $s
# MAXScript와 3ds Max가 한글을 바르게 읽도록 BOM을 붙인다
[IO.File]::WriteAllText("$c\BlackBoxRender.mcr", [IO.File]::ReadAllText("$r\installer\SkyGI.mcr", [Text.Encoding]::UTF8), (New-Object Text.UTF8Encoding($true)))
foreach ($y in 2023..2027) { New-Item -ItemType Directory -Force "$c\$y" | Out-Null; Copy-Item "$r\build\max\$y\SkyGI\BlackBoxRender.dlr" "$c\$y" }
Copy-Item "$r\installer\guide.html", "$r\installer\guide_ko.html" $c; Copy-Item "$r\installer\art\banner.jpg" "$c\guide.jpg"; Copy-Item "$r\installer\luts", "$r\installer\ies" $c -Recurse  # 기본 LUT와 IES(tools/stock.py 가 만든다)
Copy-Item "$r\installer\guide_img" $c -Recurse  # 설명서의 그림(tools/gshots.py 가 만든다)
foreach ($f in 'BlackBoxRender.exe', 'blackbox_kernels.optixir', 'OpenImageDenoise.dll', 'OpenImageDenoise_core.dll', 'OpenImageDenoise_device_cpu.dll', 'OpenImageDenoise_device_cuda.dll', 'embree4.dll', 'tbb12.dll') { Copy-Item "$r\build\core\$f" $e }
$crt = Get-ChildItem 'C:\Program Files\Microsoft Visual Studio\18\Community\VC\Redist\MSVC\*\x64\Microsoft.VC143.CRT' | Sort-Object FullName | Select-Object -Last 1
foreach ($f in 'msvcp140.dll', 'vcruntime140.dll', 'vcruntime140_1.dll') { Copy-Item "$($crt.FullName)\$f" $e }
$t = "$r\third_party"; $em = "$t\embree\share\doc\Embree_superbuild"; $od = "$t\oidn\oidn-2.5.1.x64.windows\doc"
Copy-Item "$em\LICENSE.txt" "$l\Embree_LICENSE.txt"; Copy-Item "$em\third-party-programs.txt" "$l\Embree_third-party.txt"; Copy-Item "$em\third-party-programs-TBB.txt" "$l\oneTBB.txt"
Copy-Item "$od\LICENSE.txt" "$l\OpenImageDenoise_LICENSE.txt"; Copy-Item "$od\third-party-programs.txt" "$l\OpenImageDenoise_third-party.txt"
Copy-Item "$t\imgui\imgui-1.93.1\LICENSE.txt" "$l\DearImGui_LICENSE.txt"; Copy-Item "$t\optix\optix-dev-8.1.0\LICENSE.txt" "$l\OptiX_LICENSE.txt"
Add-Type -AssemblyName System.IO.Compression.FileSystem
$z = "$r\build\payload_$stamp.zip"; [IO.Compression.ZipFile]::CreateFromDirectory($s, $z, 'Optimal', $false)
$ico = Get-ChildItem "$r\app" -Filter *.ico | Select-Object -First 1; $ia = @(); if ($ico) { $ia = @("/win32icon:$($ico.FullName)") }
& C:\Windows\Microsoft.NET\Framework64\v4.0.30319\csc.exe /nologo /target:winexe /platform:x64 /optimize+ /codepage:65001 "/win32manifest:$r\installer\setup.manifest" @ia "/resource:$z,payload.zip" "/resource:$r\installer\art\banner.jpg,banner.jpg" @ka /r:System.IO.Compression.dll /r:System.IO.Compression.FileSystem.dll "/out:$r\dist\BlackBoxRender_Setup.exe" "$r\installer\Setup.cs" "$r\installer\Serial.cs"
if ($LASTEXITCODE) { 'SETUP_FAIL' } else { "SETUP_OK $([math]::Round((Get-Item "$r\dist\BlackBoxRender_Setup.exe").Length/1MB,1)) MB, $kn" }
