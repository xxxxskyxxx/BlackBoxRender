# 시험용: 창에 클릭을 보내고 화면을 저장한다.  shot.ps1 <제목> <저장.png> [x,y ...]
param([string]$Title, [string]$Out, [string[]]$Click = @())
Add-Type -AssemblyName System.Drawing
Add-Type @'
using System; using System.Runtime.InteropServices;
public class WinShot { [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern IntPtr FindWindow(string c, string t); [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr dc, uint f); [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out R r); [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l); [DllImport("user32.dll")] public static extern bool SetProcessDPIAware(); public struct R { public int l, t, r, b; } }
'@
[void][WinShot]::SetProcessDPIAware(); $h = [WinShot]::FindWindow([NullString]::Value, $Title); if ($h -eq [IntPtr]::Zero) { "창을 찾지 못했습니다: $Title"; exit 1 }
foreach ($c in $Click) { $p = $c.Split(':'); $l = [IntPtr](([int]$p[1] -shl 16) -bor [int]$p[0]); [void][WinShot]::PostMessage($h, 0x800A, [IntPtr]0, $l); Start-Sleep -Milliseconds 120; [void][WinShot]::PostMessage($h, 0x800A, [IntPtr]1, $l); Start-Sleep -Milliseconds 120; [void][WinShot]::PostMessage($h, 0x800A, [IntPtr]2, $l); Start-Sleep -Milliseconds 400 }
$r = New-Object WinShot+R; [void][WinShot]::GetClientRect($h, [ref]$r); $b = New-Object Drawing.Bitmap($r.r, $r.b); $g = [Drawing.Graphics]::FromImage($b); $dc = $g.GetHdc(); [void][WinShot]::PrintWindow($h, $dc, 3); $g.ReleaseHdc($dc); $b.Save($ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Out)); "$($r.r) x $($r.b)"
