# 함께 넣는 기본 자료를 만든다: installer/luts/*.cube (LUT 5개), installer/ies/*.ies (배광 5개)
# 모두 이 스크립트가 식으로 계산한 것이다. 다른 곳의 파일을 가져오지 않았으므로 함께 배포해도 된다
import io, math, os
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LUM = np.array([.2126, .7152, .0722])

def lum(c): return (c @ LUM)[:, None]

def curve(x, pts):
    # 점들을 부드럽게 잇는 단조 곡선(Fritsch-Carlson). 꺾인 자리가 없어야 그러데이션에 띠가 생기지 않는다
    xs = np.array([p[0] for p in pts], float); ys = np.array([p[1] for p in pts], float); h = np.diff(xs); d = np.diff(ys) / h
    m = np.zeros_like(xs); m[0] = d[0]; m[-1] = d[-1]
    for i in range(1, len(xs) - 1): m[i] = 0 if d[i - 1] * d[i] <= 0 else 3 * (h[i - 1] + h[i]) / ((2 * h[i] + h[i - 1]) / d[i - 1] + (h[i] + 2 * h[i - 1]) / d[i])
    x = np.clip(x, xs[0], xs[-1]); k = np.clip(np.searchsorted(xs, x, side='right') - 1, 0, len(xs) - 2); t = (x - xs[k]) / h[k]
    return (2 * t**3 - 3 * t**2 + 1) * ys[k] + (t**3 - 2 * t**2 + t) * h[k] * m[k] + (-2 * t**3 + 3 * t**2) * ys[k + 1] + (t**3 - t**2) * h[k] * m[k + 1]

def tone(c, pts): return curve(c, pts)
def sat(c, s): l = lum(c); return l + (c - l) * s
def vib(c, s): l = lum(c); mx = c.max(1, keepdims=True); mn = c.min(1, keepdims=True); q = np.where(mx > 1e-5, (mx - mn) / np.maximum(mx, 1e-5), 0); return l + (c - l) * (1 + s * (1 - q))  # 옅은 색을 더 올린다
def split(c, sh, hi, mid=(0, 0, 0)):
    # 어두운 곳, 밝은 곳, 중간 밝기에 색을 조금씩 얹는다
    l = lum(np.clip(c, 0, 1)); return c + (1 - l)**2 * np.array(sh) + l**2 * np.array(hi) + 4 * l * (1 - l) * np.array(mid)
def axis(c, col, along, across):
    # 색을 한 축(주황-청록) 쪽으로 모은다
    a = np.array(col, float); a = a - a @ LUM; a /= np.linalg.norm(a); l = lum(c); ch = c - l; par = (ch @ a)[:, None] * a; return l + par * along + (ch - par) * across

def teal_orange(c):
    c = tone(c, [(0, 0), (.25, .2), (.5, .5), (.75, .8), (1, 1)]); c = axis(c, (1, .55, .2), 1.15, .6)
    return split(c, (-.035, .01, .04), (.03, .01, -.03))
def film_warm(c):
    c = tone(c, [(0, .02), (.25, .22), (.5, .52), (.75, .79), (1, .97)]); c = sat(c, .92)
    return split(c, (-.012, 0, .022), (.03, .012, -.04), (.012, .006, -.01))
def bleach(c):
    c = sat(c, .55); c = tone(c, [(0, 0), (.25, .16), (.5, .5), (.75, .85), (1, 1)])
    return split(c, (-.01, .008, .012), (0, 0, 0))
def commercial(c):
    c = tone(c, [(0, 0), (.25, .27), (.5, .56), (.75, .83), (1, 1)]); c = vib(c, .28)
    return split(c, (0, 0, 0), (0, .004, .012))
def vlog(c):
    c = tone(c, [(0, .06), (.25, .3), (.5, .55), (.75, .78), (1, .97)]); c = sat(c, .9)
    return split(c, (-.006, .01, .012), (.02, .008, -.02), (.02, .008, -.016))

LUTS = [('BlackBox Cinema Teal Orange', teal_orange, 'Film look: orange skin and lights against teal shadows, with more contrast.'),
        ('BlackBox Film Warm', film_warm, 'Film print look: warm highlights, soft blacks and a gentle roll-off.'),
        ('BlackBox Bleach Bypass', bleach, 'Film look: strong contrast and washed-out color, for a hard, moody image.'),
        ('BlackBox Commercial Clean', commercial, 'Commercial look: bright, clean and a little more colorful, with crisp whites.'),
        ('BlackBox Vlog Soft', vlog, 'Vlog look: soft contrast, lifted blacks and a warm pastel tone.')]

def write(path, text):
    os.makedirs(os.path.dirname(path), exist_ok=True); io.open(path, 'w', encoding='ascii', newline='').write(text.replace('\n', '\r\n'))

def make_luts(n=25):
    g = np.linspace(0, 1, n); B, G, R = np.meshgrid(g, g, g, indexing='ij'); src = np.stack([R, G, B], -1).reshape(-1, 3)  # .cube는 빨강이 가장 빨리 바뀐다
    for name, fn, what in LUTS:
        c = np.clip(fn(src.copy()), 0, 1)
        head = '# %s\n# %s\n# Made for BLACK BOX RENDER by formula (tools/stock.py). Free to use and to share.\n# Input: the finished image (sRGB). Keep "Log-input LUT" off.\nTITLE "%s"\nLUT_3D_SIZE %d\nDOMAIN_MIN 0 0 0\nDOMAIN_MAX 1 1 1\n' % (name, what, name, n)
        write(os.path.join(ROOT, 'installer', 'luts', name + '.cube'), head + ''.join('%.5f %.5f %.5f\n' % tuple(v) for v in c))

# ---------------------------------------------------------------- IES (IESNA LM-63-2002, 유형 C, 축 대칭)
def lobe(a, center, fwhm): return np.exp(-math.log(2) * ((a - center) / (fwhm / 2))**2)
def shield(a, lo, hi): t = np.clip((hi - a) / (hi - lo), 0, 1); return t * t * (3 - 2 * t)  # 매입등의 테두리가 옆으로 새는 빛을 가린다
def down(fwhm): return lambda a: (lobe(a, 0, fwhm) + .06 * lobe(a, 0, fwhm * 2.6)) * shield(a, 70, 88)

IES = [('BlackBox Spot 15', 'BB-SP-15', 'Recessed spot, narrow beam 15 deg. Accent light for pictures and objects.', 700, 8, 90, down(15)),
       ('BlackBox Downlight 36', 'BB-DL-36', 'Recessed downlight, medium beam 36 deg. General room lighting.', 800, 10, 90, down(36)),
       ('BlackBox Flood 60', 'BB-FL-60', 'Recessed downlight, wide beam 60 deg. Even light for low ceilings.', 900, 12, 90, down(60)),
       ('BlackBox Scallop', 'BB-SC-30', 'Downlight with a bright ring around the beam. Draws arcs (scallops) on a near wall.', 800, 10, 90, lambda a: (lobe(a, 0, 26) + .5 * lobe(a, 40, 11) + .04 * lobe(a, 0, 90)) * shield(a, 62, 80)),
       ('BlackBox Wall Up Down', 'BB-UD-28', 'Wall light with one beam down and one beam up, 28 deg each.', 600, 9, 180, lambda a: lobe(a, 0, 28) + .85 * lobe(a, 180, 28))]

def make_ies():
    for name, cat, what, lumens, watts, top, fn in IES:
        a = np.arange(0, top + 1, 1.0); i = fn(a); fine = np.linspace(0, top, top * 20 + 1); f = fn(fine)
        total = 2 * math.pi * np.trapz(f * np.sin(np.radians(fine)), np.radians(fine)); cd = i * lumens / total; cd[cd < .05] = 0  # 전체 광속이 lumens가 되게 칸델라를 맞춘다
        rows = lambda v, fmt: '\n'.join(' '.join(fmt % x for x in v[k:k + 10]) for k in range(0, len(v), 10))
        text = ('IESNA:LM-63-2002\n[TEST] Computed by formula (tools/stock.py), not measured\n[MANUFAC] BLACK BOX RENDER\n[LUMCAT] %s\n[LUMINAIRE] %s\n[LAMP] LED %d W, %d lm\n[OTHER] Made for BLACK BOX RENDER. Free to use and to share.\nTILT=NONE\n'
                '1 %d 1 %d 1 1 2 0 0 0\n1 1 %d\n%s\n0\n%s\n') % (cat, what, watts, lumens, lumens, len(a), watts, rows(a, '%g'), rows(cd, '%.1f'))
        write(os.path.join(ROOT, 'installer', 'ies', name + '.ies'), text)
        print('%-24s %4d lm  peak %7.0f cd  angles %d' % (name, lumens, cd.max(), len(a)))

if __name__ == '__main__':
    make_luts(); make_ies(); print('luts', len(LUTS), 'ies', len(IES))
    import shutil  # 개발용 빌드도 찾을 수 있게 엔진 폴더 옆(build)에도 둔다
    if os.path.isdir(os.path.join(ROOT, 'build')):
        for d in ('luts', 'ies'): shutil.copytree(os.path.join(ROOT, 'installer', d), os.path.join(ROOT, 'build', d), dirs_exist_ok=True)
