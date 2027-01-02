# 여러 3ds Max 버전의 플러그인을 빌드한다. 사용: bmall.ps1 [-Years 2018,2027]
param([int[]]$Years = @(2018, 2019, 2020, 2021, 2022, 2023, 2024, 2025, 2026, 2027))
Set-Location (Split-Path -Parent $PSScriptRoot)
python tools\cmt.py; if ($LASTEXITCODE) { 'COMMENTED_CODE: build stopped'; exit 1 }
foreach ($y in $Years) {
  cmd /c ".\build_max.bat SkyGI $y > build\max_log_$y.txt 2>&1"
  "== $y"
  Select-String -Path "build\max_log_$y.txt" -Pattern 'error C|fatal|error LNK|error RC|BUILD_|NO_SDK' | Select-Object -First 25 | ForEach-Object { $_.Line.Substring(0, [Math]::Min(300, $_.Line.Length)) }
}
