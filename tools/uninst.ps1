$root = 'C:\ProgramData\Autodesk\ApplicationPlugins\SkyGI'; $exe = 'E:\SkyGI\dist\SkyGI_Setup.exe'
Start-Process $exe '/uninstall','/S' -Wait; Start-Sleep 6; "after uninstall, folder exists: $(Test-Path $root)"
if (Test-Path $root) { (Get-ChildItem $root -Recurse -File).FullName }
Start-Process $exe '/S' -Wait; "reinstalled dlr: " + (Get-ChildItem "$root\Contents" -Recurse -Filter *.dlr).Count + ", engine: " + (Test-Path "$root\Contents\engine\SkyGI.exe")
