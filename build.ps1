# 사용: build.ps1 [-Kernels] [-Core]
param([switch]$Kernels, [switch]$Core)
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$enc = New-Object System.Text.UTF8Encoding($true)
# MSVC·nvcc가 한글 주석을 바르게 읽도록 BOM을 붙인다
Get-ChildItem "$root\core", "$root\app", "$root\max" -Include *.h, *.cpp, *.cu, *.inl -Recurse -ErrorAction SilentlyContinue | ForEach-Object {
  $b = [IO.File]::ReadAllBytes($_.FullName)
  if ($b.Length -lt 3 -or $b[0] -ne 0xEF -or $b[1] -ne 0xBB) { [IO.File]::WriteAllText($_.FullName, [Text.Encoding]::UTF8.GetString($b), $enc) }
}
if ($Kernels) { & "$root\build_kernels.bat" *>&1 | ForEach-Object { "$_" } | Select-String ' error |error:|fatal' -Context 0, 2 | Select-Object -First 25 | ForEach-Object { "$_" } }
if ($Core) { & "$root\build_core.bat" *>&1 | ForEach-Object { "$_" } | Select-String 'error|FAILED|BUILD_OK|unresolved' | Select-Object -First 40 | ForEach-Object { "$_".Substring(0, [Math]::Min(300, "$_".Length)) } }
