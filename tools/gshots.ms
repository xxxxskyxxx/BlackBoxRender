-- 설명서 그림용 도우미. tools/gshots.py 가 시험용 3ds Max 에 한 번 불러 놓고 쓴다
global gwin, gqt, gwheel, gclick, gmove, gmtl, gcam, gshot, gscene, gdir, gfloor, gwall, gs, gsun, gl, gc1, gc2
gdir = "E:\\SkyGI\\build\\test\\guide\\"
-- 제목으로 창 찾기("" 는 3ds Max 창)
fn gwin pat = ( local h = windows.getMAXHWND(); if pat != "" do for w in (windows.getChildrenHWND (windows.getDesktopHWND())) where matchPattern w[5] pattern:pat do h = w[1]; h )
-- 보이는 창인지 묻는 도우미. 숨은 패널(만들기 패널 등)도 같은 자리에 창을 두고 있어서, 거기로 누르는 신호가 가면 엉뚱한 명령이 실행된다
global gU32 = undefined
fn gvis h = ( if gU32 == undefined do ( local p = dotNetObject "Microsoft.CSharp.CSharpCodeProvider"; local o = dotNetObject "System.CodeDom.Compiler.CompilerParameters"; o.GenerateInMemory = true
  local r = p.CompileAssemblyFromSource o #("using System; using System.Runtime.InteropServices; public class GU32 { [DllImport(\"user32.dll\")] static extern bool IsWindowVisible(IntPtr h); public bool Vis(long h) { return IsWindowVisible(new IntPtr(h)); } }"); gU32 = r.CompiledAssembly.CreateInstance "GU32" )
 gU32.Vis (h as integer64) )
-- 그 창 안에서 화면의 한 점을 품은, 보이는 Qt 창을 작은 것부터 세어 k 번째(패널이 그려지는 곳). 없으면 그 창
fn gqt pat sx sy k = ( local h = gwin pat; local v = #(); for c in (windows.getChildrenHWND h) where (matchPattern c[4] pattern:"Qt*QWindowIcon") do ( local b = windows.getWindowPos c[1]
  if sx >= b.x and sx < b.x + b.w and sy >= b.y and sy < b.y + b.h and (gvis c[1]) do append v #(b.w * b.h, c[1]) )
 qsort v (fn cmp a b = (if a[1] < b[1] then -1 else if a[1] > b[1] then 1 else 0)); if v.count == 0 then h else v[amin k v.count][2] )
-- 창 안의 한 점에서 휠을 n 칸 돌린다(양수는 아래로)
fn gwheel pat n wx wy = ( local b = windows.getWindowPos (gwin pat); local x = b.x + wx; local y = b.y + wy; local h = if pat == "" then gwin pat else gqt pat x y 99; local d = if n > 0 then (65536 - 120) else 120
 for k = 1 to (abs n) do windows.postMessage h 0x20A (bit.shift d 16) (x + y * 65536) )
-- 창 안의 한 점을 누른다(패널의 칸 제목을 펼칠 때). k: 안 눌리면 다음으로 큰 창에 보낸다
fn gclick pat wx wy k = ( local b = windows.getWindowPos (gwin pat); local hq = gqt pat (b.x + wx) (b.y + wy) k; local q = windows.getWindowPos hq; local l = (b.x + wx - q.x) + (b.y + wy - q.y) * 65536
 windows.postMessage hq 0x200 0 l; windows.postMessage hq 0x201 1 l; windows.postMessage hq 0x202 0 l; windows.postMessage hq 0x2A3 0 0 )
-- 마우스를 창 안의 다른 곳으로 옮긴다(누른 제목에 남는 밝은 표시를 없앤다)
fn gmove pat wx wy = ( local b = windows.getWindowPos (gwin pat); local hq = gqt pat (b.x + wx) (b.y + wy) 1; local q = windows.getWindowPos hq; windows.postMessage hq 0x200 0 ((b.x + wx - q.x) + (b.y + wy - q.y) * 65536) )
fn gmtl nm col rough = ( local m = BlackBoxMtl name:nm; m.basecolor = col; m.roughness = rough; m )
fn gcam pos tgt = ( local z = normalize (pos - tgt); local x = normalize (cross [0,0,1] z); local y = cross z x; local c = BlackBoxCamera(); c.transform = matrix3 x y z pos; c.useExposure = false; c )
fn gshot c nm w h = ( local bm = render camera:c outputsize:[w,h] vfb:false quiet:true; bm.filename = gdir + nm + ".png"; save bm; close bm; skyP ("saved " + nm) )
-- 예시 장면: 바닥, 뒷벽, 공 n 개, 해
fn gscene n = ( resetMaxFile #noPrompt
 gfloor = Plane length:4000 width:4000 pos:[0,0,0] name:"Floor"; gfloor.material = gmtl "Floor" (color 150 150 150) 0.7
 gwall = Box length:10 width:4000 height:1200 pos:[0,330,0] name:"Wall"; gwall.material = gmtl "Wall" (color 160 160 160) 0.8
 gs = #(); for i = 1 to n do ( local s = Sphere radius:32 segs:64 pos:[(i - (n + 1) / 2.0) * 82, 0, 32] name:("Ball" + i as string); s.material = gmtl "White" (color 215 215 215) 0.5; append gs s )
 gsun = BlackBoxSun name:"Sun"; gsun.mode = 1; gsun.azimuth = 215; gsun.altitude = 42
 renderers.current = BLACK_BOX_RENDER()
 gc1 = gcam [0,-520,150] [0,0,26]; gc1.focal = 45; gc1.name = "Camera" )
skyP "gshots ok"
