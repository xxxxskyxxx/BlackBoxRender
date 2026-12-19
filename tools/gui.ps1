# 3ds Max를 화면과 함께 띄우고, g1.ms 가 단계마다 남기는 READY 신호에 맞춰 그 3ds Max와 SkyGI 창만 캡처한다
param([string]$Name = 'g1', [int]$Sec = 240, [int]$Year = 2024)
Add-Type -AssemblyName System.Drawing, UIAutomationClient, UIAutomationTypes
$asked = $null; $bn = 0
Add-Type -ReferencedAssemblies System.Drawing @'
using System; using System.Collections.Generic; using System.Drawing; using System.Runtime.InteropServices; using System.Text;
public static class Cap {
  delegate bool E(IntPtr h, IntPtr l); [DllImport("user32.dll")] static extern bool EnumWindows(E e, IntPtr l); [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint p); [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr h, out R r); [DllImport("user32.dll")] static extern bool PrintWindow(IntPtr h, IntPtr d, uint f); [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetWindowText(IntPtr h, StringBuilder s, int n); [DllImport("user32.dll")] static extern bool SetProcessDPIAware(); [DllImport("user32.dll")] static extern bool MoveWindow(IntPtr h, int x, int y, int w, int t, bool r);
  public static void Tall(uint pid, string has, int t) { SetProcessDPIAware(); EnumWindows((h, l) => { uint p; GetWindowThreadProcessId(h, out p); if (p != pid || !IsWindowVisible(h)) return true; var s = new StringBuilder(200); GetWindowText(h, s, 200); if (s.ToString().Contains(has)) { R r; GetWindowRect(h, out r); MoveWindow(h, r.l, 0, r.r - r.l, t, true); } return true; }, IntPtr.Zero); }
  struct R { public int l, t, r, b; }
  public static List<string> Shot(uint[] pids, string pre) { SetProcessDPIAware(); var o = new List<string>(); int i = 0; EnumWindows((h, l) => { uint p; GetWindowThreadProcessId(h, out p); if (Array.IndexOf(pids, p) < 0 || !IsWindowVisible(h)) return true; R r; GetWindowRect(h, out r); int w = r.r - r.l, t = r.b - r.t; if (w < 200 || t < 120) return true; var s = new StringBuilder(200); GetWindowText(h, s, 200);
      using (var b = new Bitmap(w, t)) { using (var g = Graphics.FromImage(b)) { var d = g.GetHdc(); PrintWindow(h, d, 2); g.ReleaseHdc(d); } string f = pre + "_" + (i++) + ".png"; b.Save(f); o.Add(f + " | " + w + "x" + t + " | " + s); } return true; }, IntPtr.Zero); return o; }
}
'@
$env:SKYGI_ENGINE = $null; $log = "E:\SkyGI\build\test\$Name.log"; Set-Content $log ''
$p = Start-Process "C:\Program Files\Autodesk\3ds Max $Year\3dsmax.exe" -ArgumentList '-q', '-U', 'MAXScript', "`"E:\SkyGI\tools\$Name.ms`"" -PassThru
$end = (Get-Date).AddSeconds($Sec); $seen = @{}
while (-not $p.HasExited -and (Get-Date) -lt $end) {
  Start-Sleep -Milliseconds 400
  if (-not $asked) { $c = [Windows.Automation.AutomationElement]::RootElement.FindFirst('Children', (New-Object Windows.Automation.AndCondition((New-Object Windows.Automation.PropertyCondition([Windows.Automation.AutomationElement]::ProcessIdProperty, $p.Id)), (New-Object Windows.Automation.PropertyCondition([Windows.Automation.AutomationElement]::NameProperty, 'Startup Failure Detection')))))
    if ($c) { $b = $c.FindFirst('Descendants', (New-Object Windows.Automation.PropertyCondition([Windows.Automation.AutomationElement]::NameProperty, 'Continue Without Restore'))); if ($b) { $b.GetCurrentPattern([Windows.Automation.InvokePattern]::Pattern).Invoke(); $asked = 1; 'continued without restore' } } }
  if ($Name -eq 'k5') { $c = [Windows.Automation.AutomationElement]::RootElement.FindFirst('Descendants', (New-Object Windows.Automation.AndCondition((New-Object Windows.Automation.PropertyCondition([Windows.Automation.AutomationElement]::ProcessIdProperty, $p.Id)), (New-Object Windows.Automation.PropertyCondition([Windows.Automation.AutomationElement]::NameProperty, 'Material/Map Browser')))))
    if ($c) { [Cap]::Tall([uint32]$p.Id, 'Material/Map Browser', 2000); Start-Sleep 2; $bn++; $c.FindAll('Descendants', [Windows.Automation.Condition]::TrueCondition) | ForEach-Object { $_.Current.Name } | Where-Object { $_ -match 'Sky' } | Select-Object -First 30; [Cap]::Shot([uint32[]]@([uint32]$p.Id), "E:\SkyGI\build\test\gui_browse$bn"); $w = $null; try { $c.GetCurrentPattern([Windows.Automation.WindowPattern]::Pattern).Close() } catch { "close: $_" }; Start-Sleep 1 } }
  foreach ($l in (Get-Content $log -Encoding UTF8)) { if ($l -match '^READY (\S+)' -and -not $seen[$Matches[1]]) { $k = $Matches[1]; $seen[$k] = 1; if ($k -match '^p_') { [Cap]::Tall([uint32]$p.Id, 'Material Editor', 1900) }; Start-Sleep -Milliseconds 2200
      $ids = @([uint32]$p.Id) + @(Get-CimInstance Win32_Process -Filter "Name='SkyGI.exe'" | Where-Object { $_.CommandLine -match "--parent $($p.Id)\b" } | ForEach-Object { [uint32]$_.ProcessId }); [Cap]::Shot([uint32[]]$ids, "E:\SkyGI\build\test\gui_$k") } }
}
if (-not $p.HasExited) { "시간 초과. 시작한 3ds Max $($p.Id)만 끝냅니다"; [Cap]::Shot([uint32[]]@([uint32]$p.Id), 'E:\SkyGI\build\test\gui_timeout'); Stop-Process -Id $p.Id -Force }
Get-Content $log -Encoding UTF8
