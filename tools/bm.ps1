# 플러그인을 빌드하고 시험 설치본에 넣는다
param([int]$Year = 2024)
Set-Location E:\SkyGI
$ErrorActionPreference = 'Continue'
cmd /c ".\build_max.bat SkyGI $Year > build\max_log.txt 2>&1"
$r = Select-String -Path build\max_log.txt -Pattern 'error C|error LNK|error RC|BUILD_' | Select-Object -First 30 | ForEach-Object { $_.Line.Substring(0, [Math]::Min(330, $_.Line.Length)) }
$r
if ($r -match 'BUILD_OK') {
  $d = 'C:\ProgramData\Autodesk\ApplicationPlugins\BlackBoxRender\Contents'
  Copy-Item installer\PackageContents.xml (Split-Path $d) -Force; New-Item -ItemType Directory -Force "$d\$Year" | Out-Null; Copy-Item "build\max\$Year\SkyGI\BlackBoxRender.dlr" "$d\$Year" -Force; Copy-Item build\core\BlackBoxRender.exe, build\core\blackbox_kernels.optixir "$d\engine" -Force; Copy-Item installer\SkyGI.mcr "$d\BlackBoxRender.mcr" -Force; 'installed'
}
