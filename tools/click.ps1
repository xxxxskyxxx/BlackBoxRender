# SkyGI 창의 단추를 눌러 보는 시험. 시작한 3ds Max의 SkyGI 창에만 창 메시지로 누른다(실제 마우스는 움직이지 않는다)
param([int]$Year = 2027)
Add-Type -ReferencedAssemblies System.Drawing @'
using System; using System.Text; using System.Drawing; using System.Runtime.InteropServices;
public static class C { delegate bool E(IntPtr h, IntPtr l); [DllImport("user32.dll")] static extern bool EnumWindows(E e, IntPtr l); [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint p); [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h); [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetWindowText(IntPtr h, StringBuilder s, int n); [DllImport("user32.dll")] static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l); [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr h, out R r); [DllImport("user32.dll")] static extern bool ClientToScreen(IntPtr h, ref P p); [DllImport("user32.dll")] static extern bool PrintWindow(IntPtr h, IntPtr d, uint f); [DllImport("user32.dll")] static extern bool SetProcessDPIAware(); [DllImport("user32.dll")] static extern bool GetGUIThreadInfo(uint t, ref G g); [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  struct R { public int l, t, r, b; } struct P { public int x, y; } [StructLayout(LayoutKind.Sequential)] struct G { public int cb, fl; public IntPtr act, foc, cap, menu, mv, caret; public R rc; }
  public static IntPtr Find(uint pid, string has) { SetProcessDPIAware(); IntPtr o = IntPtr.Zero; EnumWindows((h, l) => { uint p; GetWindowThreadProcessId(h, out p); if (p == pid && IsWindowVisible(h)) { var s = new StringBuilder(200); GetWindowText(h, s, 200); if (s.ToString().Contains(has)) o = h; } return true; }, IntPtr.Zero); return o; }
  public static void Click(IntPtr h, int wx, int wy) { R r; GetWindowRect(h, out r); P c = new P(); ClientToScreen(h, ref c); int x = wx - (c.x - r.l), y = wy - (c.y - r.t); var l = (IntPtr)((y << 16) | x); for (int i = 0; i < 3; i++) { PostMessage(h, 0x200, IntPtr.Zero, l); System.Threading.Thread.Sleep(15); } PostMessage(h, 0x200, IntPtr.Zero, l); PostMessage(h, 0x201, (IntPtr)1, l); PostMessage(h, 0x202, IntPtr.Zero, l); }
  public static void Shot(IntPtr h, string f) { R r; GetWindowRect(h, out r); using (var b = new Bitmap(r.r - r.l, r.b - r.t)) { using (var g = Graphics.FromImage(b)) { var d = g.GetHdc(); PrintWindow(h, d, 2); g.ReleaseHdc(d); } b.Save(f); } }
  public static string Act(IntPtr h) { uint p; uint t = GetWindowThreadProcessId(h, out p); var g = new G(); g.cb = Marshal.SizeOf(g); GetGUIThreadInfo(t, ref g); return "self " + h + " active " + g.act; } }
'@
$log = 'E:\SkyGI\build\test\k8.log'; Set-Content $log ''; $o = 'E:\SkyGI\build\test\k8'
$p = Start-Process "C:\Program Files\Autodesk\3ds Max $Year\3dsmax.exe" -ArgumentList '-q', '-U', 'MAXScript', '"E:\SkyGI\tools\k8.ms"' -PassThru
$t = 0; while ((Get-Content $log -Raw) -notmatch 'GO' -and $t++ -lt 300 -and -not $p.HasExited) { Start-Sleep -Milliseconds 400 }
$e = (Get-CimInstance Win32_Process -Filter "Name='SkyGI.exe'" | Where-Object { $_.CommandLine -match "--parent $($p.Id)\b" }); $h = [C]::Find([uint32]$e.ProcessId, 'SkyGI Render'); $p.Refresh()
[void][C]::SetForegroundWindow($p.MainWindowHandle); Start-Sleep -Milliseconds 300; "max $($p.MainWindowHandle) ; SkyGI $([C]::Act($h))"
Start-Sleep 1; [C]::Click($h, 133, 98); Start-Sleep -Milliseconds 600; [C]::Shot($h, "${o}_aspect.png"); [C]::Click($h, 120, 178); Start-Sleep 3; [C]::Shot($h, "${o}_after_aspect.png")
[C]::Click($h, 348, 98); Start-Sleep -Milliseconds 600; [C]::Shot($h, "${o}_long.png"); [C]::Click($h, 340, 264); Start-Sleep 3; [C]::Shot($h, "${o}_after_long.png")
$rs = [C]::Find([uint32]$p.Id, 'Render Setup'); if ($rs -ne 0) { [C]::Shot($rs, "${o}_setup.png") } else { 'no Render Setup' }
[C]::Click($h, 160, 56); Start-Sleep 2; Add-Content $log '-- clicked realtime (stop)'; [C]::Click($h, 62, 56); Start-Sleep 2; [C]::Shot($h, "${o}_final.png"); Add-Content $log '-- clicked final'
$t = 0; while ((Get-Content $log -Raw) -notmatch 'BUSY' -and $t++ -lt 100 -and -not $p.HasExited) { Start-Sleep -Milliseconds 200 }
[C]::Click($h, 1112, 131); Start-Sleep 1; [C]::Shot($h, "${o}_busy.png")
$t = 0; while (-not $p.HasExited -and $t++ -lt 120) { Start-Sleep -Milliseconds 500 }; if (-not $p.HasExited) { "시간 초과"; Stop-Process -Id $p.Id -Force }; Get-Content $log -Encoding UTF8
