# 창 순서와 함께 종료 시험: 3ds Max를 앞으로 가져와도 SkyGI 창이 위에 있는지, 3ds Max를 끝내면 SkyGI도 끝나는지
param([int]$Year = 2027)
Add-Type @'
using System; using System.Text; using System.Collections.Generic; using System.Runtime.InteropServices;
public static class Z { delegate bool E(IntPtr h, IntPtr l); [DllImport("user32.dll")] static extern bool EnumWindows(E e, IntPtr l); [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint p); [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h); [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h); [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h, IntPtr a, int x, int y, int w, int t, uint f); [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetWindowText(IntPtr h, StringBuilder s, int n); [DllImport("user32.dll")] static extern IntPtr GetWindow(IntPtr h, uint c);
  public static List<string> List(uint[] p, List<IntPtr> hs) { var o = new List<string>(); EnumWindows((h, l) => { uint q; GetWindowThreadProcessId(h, out q); if (Array.IndexOf(p, q) >= 0 && IsWindowVisible(h)) { var s = new StringBuilder(200); GetWindowText(h, s, 200); if (s.Length > 0) { o.Add(q + " | " + s + " | owner " + GetWindow(h, 4)); hs.Add(h); } } return true; }, IntPtr.Zero); return o; } }
'@
Set-Content 'E:\SkyGI\build\test\k6.log' ''
$p = Start-Process "C:\Program Files\Autodesk\3ds Max $Year\3dsmax.exe" -ArgumentList '-q', '-U', 'MAXScript', '"E:\SkyGI\tools\k6.ms"' -PassThru
$t = 0; while ((Get-Content 'E:\SkyGI\build\test\k6.log' -Raw) -notmatch 'SHOWN' -and $t++ -lt 300 -and -not $p.HasExited) { Start-Sleep -Milliseconds 500 }; Start-Sleep 3
$e = (Get-CimInstance Win32_Process -Filter "Name='SkyGI.exe'" | Where-Object { $_.CommandLine -match "--parent $($p.Id)\b" }); "engine $($e.ProcessId) : $($e.CommandLine)"
$ids = [uint32[]]@([uint32]$p.Id, [uint32]$e.ProcessId); $hs = New-Object 'System.Collections.Generic.List[IntPtr]'
'--- order after show'; [Z]::List($ids, $hs); $p.Refresh(); $m = $p.MainWindowHandle
[void][Z]::SetWindowPos($m, [IntPtr]::Zero, 0, 0, 0, 0, 3); [void][Z]::SetForegroundWindow($m); Start-Sleep 1
'--- order after raising 3ds Max'; $hs.Clear(); [Z]::List($ids, $hs)
Stop-Process -Id $p.Id -Force; $t0 = Get-Date; while ((Get-Process -Id $e.ProcessId -ErrorAction SilentlyContinue) -and ((Get-Date) - $t0).TotalSeconds -lt 15) { Start-Sleep -Milliseconds 100 }
"--- engine alive after 3ds Max was killed: $([bool](Get-Process -Id $e.ProcessId -ErrorAction SilentlyContinue)) ($([math]::Round(((Get-Date)-$t0).TotalSeconds,1)) s)"
