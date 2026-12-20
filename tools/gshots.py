# 설명서(tools/guide.py)에 들어가는 그림을 만든다: installer/guide_img/
#   시험용 3ds Max 를 먼저 띄운다:  tools/drive.ps1 -Start
#   python tools/gshots.py ko|en panels|renders|window|all [이름 ...]
# ko, en 은 %LOCALAPPDATA%\BlackBoxRender\language.txt 의 값과 같아야 한다(패널 글은 3ds Max 를 켤 때 정해진다).
# 패널은 칸을 모두 펼치고 아래로 내리며 이어 찍은 뒤 여러 줄로 나눠 한 장으로 만든다.
import io, os, subprocess, sys, time
import numpy as np
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))).replace('\\', '/')
T = ROOT + '/build/test/guide'; OUT = ROOT + '/installer/guide_img'
os.makedirs(T, exist_ok=True); os.makedirs(OUT, exist_ok=True)
MAX = 'Autodesk 3ds Max'; MED = 'Material Editor'

def drive(*a):
    return subprocess.run(['powershell', '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', ROOT + '/tools/drive.ps1', *a], capture_output=True, text=True, encoding='utf-8', errors='replace').stdout

def ms(code, sec=60):
    io.open(T + '/_t.ms', 'w', encoding='utf-8').write('try (\n' + code + '\n) catch ( skyP ("ERR " + getCurrentException()) )\n')
    o = drive('-Run', T + '/_t.ms', '-Sec', str(sec))
    if 'ERR ' in o: raise SystemExit('MAXScript: ' + o[-600:])
    return o

def shot(win):
    f = ROOT + '/build/test/g_shot.png'
    if os.path.exists(f): os.remove(f)
    drive('-Shot', 'g_shot', '-Win', win)
    return Image.open(f).convert('RGB')

def titles(im, box):
    # 칸 제목 줄을 찾는다: 오른쪽의 점 아홉 개 무늬. 돌려주는 값은 (창 안의 y, 펼쳐졌는가)
    x0, y0, x1, y1 = box; g = np.asarray(im).astype(int).sum(2)[y0:y1, x0:x1]; m = g > np.median(g, axis=1, keepdims=True) + 60; h, w = m.shape; out = []
    for x in range(w - 70, w - 12):
        dot = m[:, x] & m[:, x + 2] & m[:, x + 4] & ~m[:, x + 1] & ~m[:, x + 3] & ~m[:, x - 1] & ~m[:, x + 5]; gap = ~m[:, x - 1:x + 6].any(1)
        for y in np.nonzero(dot[1:h - 5] & dot[3:h - 3] & dot[5:h - 1] & gap[2:h - 4] & gap[4:h - 2] & gap[0:h - 6])[0]:
            ty = y + 3; band = g[max(ty - 7, 0):ty + 8, 2:19]; tri = band > np.median(band) + 60; ws = tri.sum(1).max() if tri.size else 0  # 세모 둘레의 밝기와 견준다(마우스가 올라가 있으면 제목 줄 전체가 밝아진다)
            out.append((int(ty) + y0, bool(ws >= 6)))
    return sorted(set(out))

def rowsig(a): return (a[:, 4:-16].astype(np.int64) * np.arange(1, a.shape[1] - 19)[None, :, None]).sum((1, 2))

def stitch(parts):
    out = np.asarray(parts[0])
    for p in parts[1:]:
        b = np.asarray(p); h = b.shape[0]; sa = rowsig(out[-h:]); sb = rowsig(b); best = (2.0, 0)
        for s in range(1, h - 30):
            e = float((sa[s:] != sb[:h - s]).mean())
            if e < best[0]: best = (e, s)
        if best[0] > 0.2: break  # 이어지는 곳을 못 찾으면 여기서 멈춘다
        out = np.vstack([out, b[h - best[1]:]])
    return out

def longcap(win, box, pat):
    # 끝까지 내려가며 닫힌 칸을 모두 펼친 다음, 맨 위부터 다시 내려가며 찍어 잇는다
    x0, y0, x1, y1 = box; cx, cy = (x0 + x1) // 2, (y0 + y1) // 2; step = max(4, int((y1 - y0) * 0.55 / 29)); top = f'gwheel "{pat}" -150 {cx} {cy}'; down = f'gwheel "{pat}" {step} {cx} {cy}'
    same = lambda a, b: b is not None and (np.asarray(a) != np.asarray(b)).mean() < 0.002
    ms(top); time.sleep(0.6); prev = None; was = None; k = 1
    for _ in range(80):
        im = shot(win); shut = [t for t in titles(im, box) if not t[1]]
        if shut:
            k = k + 1 if shut == was else 1; was = shut  # 그대로면 눌리지 않은 것이다
            if k <= 4: ms(f'gclick "{pat}" {x0 + 70} {shut[0][0]} {k}\ngmove "{pat}" {x0 + 100} {y1 - 4}'); time.sleep(0.9); prev = None; continue
        c = im.crop(box)
        if same(c, prev): break
        prev = c; ms(down); time.sleep(0.6)
    ms(top); time.sleep(0.8); parts = []
    while len(parts) < 14:
        c = shot(win).crop(box)
        if parts and same(c, parts[-1]): break
        parts.append(c); ms(down); time.sleep(0.6)
    return stitch(parts)

def sheet(a, name, maxh=700):
    # 긴 패널을 칸 단위로 잘라 여러 줄로 놓는다
    h, w = a.shape[:2]; im = Image.fromarray(a); mid = a[:, 12:w - 30]; end = h  # 맨 아래의 빈 곳은 잘라 낸다
    while end > 40 and (mid[end - 1] == mid[-1, 0]).all(): end -= 1
    end = min(h, end + 6); ts = [t[0] for t in titles(im, (0, 0, w, end))]; cuts = [0] + [t - 12 for t in ts[1:]] + [end]
    blocks = [im.crop((0, cuts[i], w, cuts[i + 1])) for i in range(len(cuts) - 1) if cuts[i + 1] - cuts[i] > 4]
    cols = max(1, -(-end // maxh)); target = end / cols; col = [[]]; y = 0
    for b in blocks:
        if col[-1] and y + b.height / 2 > target and len(col) < cols: col.append([]); y = 0
        col[-1].append(b); y += b.height
    bg = tuple(int(v) for v in a[min(6, h - 1), 2]); pad = 10; H = max(sum(b.height for b in c) for c in col); o = Image.new('RGB', (len(col) * (w + pad) + pad, H + pad * 2), bg)
    for i, c in enumerate(col):
        y = pad
        for b in c: o.paste(b, (pad + i * (w + pad), y)); y += b.height
    o.save(f'{OUT}/{name}.png', optimize=True); print(name, o.size, 'rollouts', len(ts), flush=True)

def cmdpanel(name, code):
    ms('MatEditor.Close(); windows.setWindowPos (windows.getMAXHWND()) 402 0 1939 1460 true; max modify mode\n' + code); time.sleep(1.2)
    im = shot(MAX); sheet(longcap(MAX, (1716, 340, 1928, im.height - 132), ''), name)

def medit(name, code):
    ms('MatEditor.mode = #basic; MatEditor.Open()\n' + code + '\nactiveMeditSlot = 1'); time.sleep(1.2)
    im = shot(MED); sheet(longcap(MED, (8, 335, im.width - 8, im.height - 12), MED + '*'), name)

def rsetup(name, code):
    ms('MatEditor.Close(); renderers.current = BLACK_BOX_RENDER(); renderSceneDialog.open(); tabbedDialogs.setCurrentPage #render (tabbedDialogs.getPageID #render 2)'); time.sleep(1.5)
    im = shot('Render Setup'); sheet(longcap('Render Setup', (6, 178, im.width - 6, im.height - 8), 'Render Setup*'), name); ms('renderSceneDialog.close()')

PANELS = {
    'p_render': (rsetup, ''),
    'p_light': (cmdpanel, 'local o = BlackBoxLight name:"Light" pos:[0,0,200]; select o'),
    'p_light_dome': (cmdpanel, 'local o = BlackBoxLight name:"Dome" pos:[0,0,200]; o.shape = 3; select o'),
    'p_light_spline': (cmdpanel, 'local o = BlackBoxLight name:"Line Light" pos:[0,0,200]; o.shape = 6; select o'),
    'p_sun': (cmdpanel, 'local o = BlackBoxSun name:"Sun"; select o'),
    'p_cam': (cmdpanel, 'local o = BlackBoxCamera name:"Camera" pos:[0,-300,100]; select o'),
    'p_scatter': (cmdpanel, 'local o = BlackBoxScatter name:"Scatter"; select o'),
    'p_decal': (cmdpanel, 'local o = BlackBoxDecal name:"Decal"; select o'),
    'p_clip': (cmdpanel, 'local o = BlackBoxClip name:"Clip"; select o'),
    'p_mask': (cmdpanel, 'local o = BlackBoxMask name:"Mask"; select o'),
    'p_proxy': (cmdpanel, 'local o = BlackBoxProxy name:"Proxy"; select o'),
    'p_mtl': (medit, 'meditMaterials[1] = BlackBoxMtl name:"Material"'),
    'p_matte': (medit, 'meditMaterials[1] = BlackBoxMatte name:"Matte"'),
    'p_raysw': (medit, 'meditMaterials[1] = BlackBoxRaySwitch name:"RaySwitch"'),
    'p_bitmap': (medit, 'meditMaterials[1] = BlackBoxBitmap name:"Bitmap"'),
    'p_multitex': (medit, 'meditMaterials[1] = BlackBoxMultiTex name:"MultiTex"'),
    'p_uvrandom': (medit, 'meditMaterials[1] = BlackBoxUVRandom name:"UVRandom"'),
    'p_autotile': (medit, 'meditMaterials[1] = BlackBoxAutoTile name:"AutoTile"'),
    'p_colorcorrect': (medit, 'meditMaterials[1] = BlackBoxColorCorrect name:"ColorCorrect"'),
    'p_ao': (medit, 'meditMaterials[1] = BlackBoxAO name:"AO"'),
    'p_dirt': (medit, 'meditMaterials[1] = BlackBoxDirt name:"Dirt"'),
}

def panels(lang, only):
    ms('resetMaxFile #noPrompt')
    for n, (fn, code) in PANELS.items():
        if only and n not in only: continue
        fn(n + ('_ko' if lang == 'ko' else ''), code)
    ms('MatEditor.Close(); windows.setWindowPos (windows.getMAXHWND()) 402 73 1939 1091 true')

MTL6 = '''gs[1].material = gmtl "Matte" (color 190 60 50) 0.65
gs[2].material = gmtl "Glossy" (color 40 90 180) 0.06
local m = gmtl "Gold" (color 255 190 90) 0.2; m.metalness = 1; gs[3].material = m
m = gmtl "Glass" (color 255 255 255) 0.0; m.transparency = 1; gs[4].material = m
m = gmtl "Car Paint" (color 120 10 15) 0.45; m.coat = 1; gs[5].material = m
m = gmtl "Wax" (color 235 205 170) 0.35; m.sss = 1; m.sssRadius = 12; gs[6].material = m'''

def row(names, out, gap=6):
    # 렌더 여러 장을 옆으로 나란히 한 장으로
    ims = [Image.open(f'{T}/{n}.png').convert('RGB') for n in names]; w = sum(i.width for i in ims) + gap * (len(ims) - 1); o = Image.new('RGB', (w, ims[0].height), (255, 255, 255)); x = 0
    for i in ims: o.paste(i, (x, 0)); x += i.width + gap
    o.save(f'{OUT}/{out}.jpg', quality=90); print(out, o.size, flush=True)

def renders(only):
    R = {}
    R['r_mtl'] = ('gscene 6\n' + MTL6 + '\ngc1 = gcam [0,-760,110] [0,0,36]; gc1.focal = 45; gshot gc1 "r_mtl" 1200 420', ['r_mtl'])
    R['r_rough'] = ('gscene 5\nfor i = 1 to 5 do gs[i].material = gmtl "Rough" (color 40 90 180) #(0.0, 0.15, 0.3, 0.6, 1.0)[i]\ngc1 = gcam [0,-680,105] [0,0,36]; gc1.focal = 45; gshot gc1 "r_rough" 1200 420', ['r_rough'])
    R['r_metal'] = ('gscene 5\nfor i = 1 to 5 do ( local m = gmtl "Metal" (color 235 235 235) #(0.0, 0.15, 0.3, 0.6, 1.0)[i]; m.metalness = 1; gs[i].material = m )\ngc1 = gcam [0,-680,105] [0,0,36]; gc1.focal = 45; gshot gc1 "r_metal" 1200 420', ['r_metal'])
    R['r_sun'] = ('gscene 6\n' + MTL6 + '\ngc1 = gcam [0,-760,110] [0,0,36]; gc1.focal = 45\nfor a in #(60, 25, 6) do ( gsun.altitude = a; gshot gc1 ("r_sun" + a as string) 600 300 )', ['r_sun60', 'r_sun25', 'r_sun6'])
    R['r_cam'] = ('gscene 6\n' + MTL6 + '''
gc2 = gcam [-330,-300,70] [0,0,30]; gc2.focal = 50; gshot gc2 "r_cam_a" 600 340
gc2.DOF = true; gc2.focusDist = distance gc2.pos gs[3].pos; gc2.blurSize = 8; gshot gc2 "r_cam_b" 600 340
gc2 = gcam [-660,-600,330] [0,0,30]; gc2.type = 1; gc2.orthoWidth = 560; gshot gc2 "r_cam_c" 600 340''', ['r_cam_a', 'r_cam_b', 'r_cam_c'])
    R['r_light'] = ('''gscene 6
gsun.enabled = false; gc1 = gcam [0,-760,110] [0,0,36]; gc1.focal = 45; gl = BlackBoxLight name:"Light" pos:[0,-40,230]; gl.width = 160; gl.height = 160
gshot gc1 "r_light_a" 600 300; gl.directional = 0.85; gshot gc1 "r_light_b" 600 300; gl.directional = 0; gl.kelvin = 2800; gshot gc1 "r_light_c" 600 300''', ['r_light_a', 'r_light_b', 'r_light_c'])
    for n, (code, parts) in R.items():
        if only and n not in only: continue
        ms(code, 600); row(parts, n)

APP = 'BLACK BOX'; TABS = ('post', 'lights', 'channels', 'masks', 'save', 'settings')

def segs(v, least):
    # 참인 구간들의 (시작, 끝)
    o = []; a = None
    for i, t in enumerate(list(v) + [False]):
        if t and a is None: a = i
        if not t and a is not None:
            if i - a >= least: o.append((a, i))
            a = None
    return o

def split(a, name, maxh=640, pad=10):
    # 긴 띠를 빈 줄에서 잘라 여러 줄로 놓는다
    h, w = a.shape[:2]; u, n = np.unique(a[:, 6], axis=0, return_counts=True); flat = (a[:, 6:w - 6] == u[n.argmax()]).all((1, 2)); end = h  # 빈 줄: 바탕색만 있는 줄(단추 안쪽은 아니다)
    while end > 40 and flat[end - 1]: end -= 1
    end = min(h, end + 8); n = max(1, -(-end // maxh)); cuts = [0]
    for k in range(1, n):
        t = end * k // n; c = [y for y in range(max(t - 90, 1), min(t + 90, end - 1)) if flat[y]]; cuts.append(min(c, key=lambda y: abs(y - t)) if c else t)
    cuts.append(end); H = max(cuts[i + 1] - cuts[i] for i in range(n)); bg = tuple(int(v) for v in a[0, 0]); o = Image.new('RGB', (n * (w + pad) + pad, H + pad * 2), bg)
    for i in range(n): o.paste(Image.fromarray(a[cuts[i]:cuts[i + 1]]), (pad + i * (w + pad), pad))
    o.save(f'{OUT}/{name}.png', optimize=True); print(name, o.size, flush=True)

def window(lang, only):
    # 렌더 창: 예시 장면을 렌더해 띄우고 탭마다 오른쪽 칸을 끝까지 내려가며 찍는다
    sfx = '_ko' if lang == 'ko' else ''
    ms('gscene 6\n' + MTL6 + '\ngc1 = gcam [0,-700,150] [0,0,40]; gc1.focal = 40; gl = BlackBoxLight name:"Key Light" pos:[-260,-220,260]; gl.width = 200; gl.height = 200; gl.intensity = 4000; gl.kelvin = 3200; BlackBoxRender.aimLightAtPoint gl [0,0,30]\ngshot gc1 "w_scene" 1280 720\nBlackBoxRender.showWindow()', 600); time.sleep(3)
    im = shot(APP); W, H = im.size; g = np.asarray(im).astype(int).sum(2); ty = None
    for y in range(100, 170):
        t = segs(g[y, W - 410:W - 20] > g[y, W - 12] + 20, 24)
        if len(t) == len(TABS): ty = y + 10; tx = [W - 410 + (a + b) // 2 for a, b in t]; break
    if ty is None: raise SystemExit('탭을 찾지 못했습니다')
    box = (W - 400, ty + 20, W - 18, H - 20); sx = W - 27
    for n, x in zip(TABS, tx):
        if only and n not in only: continue
        drive('-Click', f'{x},{ty}', '-Win', APP); time.sleep(0.8); parts = []
        bar = lambda im: segs((lambda c: c > c.min() + 40)(np.asarray(im).astype(int).sum(2)[box[1]:box[3], sx]), 6)
        up = bar(shot(APP))
        if up and up[0][0] > 3: y = box[1] + (up[0][0] + up[0][1]) // 2; drive('-Drag', f'{sx},{y},{sx},{box[1] - 400}', '-Win', APP); time.sleep(0.6)  # 지난번에 내려 둔 자리를 맨 위로
        while len(parts) < (3 if n == 'settings' else 8):
            im = shot(APP)
            if not parts and n == 'post': im.save(f'{OUT}/w_main{sfx}.jpg', quality=90)
            c = im.crop(box)
            if parts and (np.asarray(c) != np.asarray(parts[-1])).mean() < 0.002: break
            parts.append(c); grab = bar(im)
            if not grab or grab[0][1] >= box[3] - box[1] - 6: break  # 내릴 것이 없다
            y = box[1] + (grab[0][0] + grab[0][1]) // 2; d = int((grab[0][1] - grab[0][0]) * 0.6); drive('-Drag', f'{sx},{y},{sx},{y + d}', '-Win', APP); time.sleep(0.6)
        a = stitch(parts)
        if len(parts) > 1: a = a[:, :-14]  # 내림 막대는 뺀다
        if n == 'settings':  # 기록 칸(마지막 제목 줄)부터는 뺀다: 렌더할 때마다 내용이 달라진다
            w = a.shape[1]; line = (a[:, w // 2 + 40:w - 16] == a[:, w // 2 + 40:w // 2 + 41]).all((1, 2)) & (a[:, w // 2 + 40].astype(int).sum(1) > a[0, 0].astype(int).sum() + 30); hd = [q for q in segs(line, 1) if q[1] - q[0] <= 3]  # 제목 줄의 가는 선만(단추는 두껍다)
            if len(hd) >= 2: a = a[:hd[-1][0] - 14]
        split(a, f'w_{n}{sfx}')

if __name__ == '__main__':
    lang, what, only = sys.argv[1], sys.argv[2], sys.argv[3:]
    ms(f'fileIn "{ROOT}/tools/gshots.ms"')
    if what in ('panels', 'all'): panels(lang, only)
    if what in ('renders', 'all'): renders(only)
    if what in ('window', 'all'): window(lang, only)
