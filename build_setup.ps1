# 설치 파일 만들기: dist\BlackBoxRender_Setup.exe
$ErrorActionPreference = 'Stop'
$r = Split-Path -Parent $MyInvocation.MyCommand.Path; $stamp = Get-Date -Format 'yyyyMMdd_HHmmss'
$s = "$r\build\stage_$stamp"; $c = "$s\Contents"; $e = "$c\engine"; $l = "$c\licenses"
New-Item -ItemType Directory -Force $e, $l, "$r\dist" | Out-Null
Copy-Item "$r\installer\PackageContents.xml" $s
# MAXScript와 3ds Max가 한글을 바르게 읽도록 BOM을 붙인다
[IO.File]::WriteAllText("$c\BlackBoxRender.mcr", [IO.File]::ReadAllText("$r\installer\SkyGI.mcr", [Text.Encoding]::UTF8), (New-Object Text.UTF8Encoding($true)))
foreach ($y in 2023..2027) { New-Item -ItemType Directory -Force "$c\$y" | Out-Null; Copy-Item "$r\build\max\$y\SkyGI\BlackBoxRender.dlr" "$c\$y" }
Copy-Item "$r\installer\guide.html", "$r\installer\guide_ko.html" $c; Copy-Item "$r\installer\art\banner.jpg" "$c\guide.jpg"; Copy-Item "$r\installer\guide_img" $c -Recurse  # 설명서의 그림(tools/gshots.py 가 만든다)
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
& C:\Windows\Microsoft.NET\Framework64\v4.0.30319\csc.exe /nologo /target:winexe /platform:x64 /optimize+ /codepage:65001 "/win32manifest:$r\installer\setup.manifest" @ia "/resource:$z,payload.zip" "/resource:$r\installer\art\banner.jpg,banner.jpg" /r:System.IO.Compression.dll /r:System.IO.Compression.FileSystem.dll "/out:$r\dist\BlackBoxRender_Setup.exe" "$r\installer\Setup.cs"
if ($LASTEXITCODE) { 'SETUP_FAIL' } else { "SETUP_OK $([math]::Round((Get-Item "$r\dist\BlackBoxRender_Setup.exe").Length/1MB,1)) MB" }
