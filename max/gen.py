import re, os, math
from PIL import ImageFont
# 값 정의(ParamBlock2)와 대화상자(.rc)를 한 표에서 만든다. 실행: python gen.py → ui_gen.h, SkyGI.rc
# 한 줄: R(이름표, 칸...)  칸: F 실수, I 정수, W 길이(장면 단위), C 색, T 맵, M 재질, B 체크, L 목록, N 노드, S 문자
from collections import OrderedDict
IDC = [1000]; IDS = [100]; strs = OrderedDict(); dlgs = []; ids = []
def nid(): IDC[0] += 1; return IDC[0]
def sid(s):
    if s not in strs: strs[s] = IDS[0]; IDS[0] += 1
    return strs[s]
def q(s): return s.replace('"', '""')
# 글이 잘리지 않게 글 칸의 크기를 잰다. 패널 글꼴은 Tahoma 8pt(11px, 한글은 맑은 고딕으로 바뀐다), 가로 1칸(DU)은 1.5px, 한 줄은 13px
FE = ImageFont.truetype('C:/Windows/Fonts/tahoma.ttf', 11); FK = ImageFont.truetype('C:/Windows/Fonts/malgun.ttf', 11); KO = {}; notes = []
for _n in ('lang_a.tsv', 'lang_b.tsv'):
    for _l in open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'core', _n), encoding='utf-8-sig'):
        if '\t' in _l and not _l.startswith('#'): _a, _b = _l.rstrip('\n').split('\t')[:2]; KO[_a] = _b
def tw(t): return sum((FK if ord(c) > 0x2E7F else FE).getlength(c) for c in t)   # 글의 너비(px)
def both(t): return [t, KO[t]] if t in KO else [t]   # 영어와 한글 화면 글
def need(t): return max(math.ceil(tw(u) / 1.5) for u in both(t))   # 한 줄로 쓸 때 필요한 너비(DU)
def lines(t, wdu):   # 그 너비에서 낱말 단위로 줄을 바꿀 때의 줄 수
    n = 1; x = 0; sp = tw(' ')
    for w in t.split(' '):
        ww = tw(w)
        if x and x + sp + ww > wdu * 1.5 - 2: n += 1; x = ww
        else: x += (sp if x else 0) + ww
    return n
def th(t, wdu): return max(math.ceil(13 * lines(u, wdu) / 1.5) for u in both(t))   # 글 칸의 높이(DU)
class P:
    def __init__(s, k, name, d=None, lo=0, hi=1, step=.01, ui='', items=None, key=None): s.k, s.name, s.d, s.lo, s.hi, s.step, s.ui, s.items, s.key, s.acc = k, name, d, lo, hi, step, ui, items, key or name, ''
    def on(s, acc): s.acc = acc; return s   # 값을 바꿀 때 부를 PBAccessor
F = lambda n, d, lo=0, hi=1, step=.01, ui='slider': P('F', n, d, lo, hi, step, ui)
FS = lambda n, d, lo=0, hi=1, step=.01: P('F', n, d, lo, hi, step, 'spin')
W = lambda n, d, lo=0, hi=1e9, step=.1: P('W', n, d, lo, hi, step, 'spin')
I = lambda n, d, lo=0, hi=100: P('I', n, d, lo, hi, 1, 'spin')
C = lambda n, r, g, b: P('C', n, (r, g, b))
T = lambda n: P('T', n); M = lambda n: P('M', n); N = lambda n: P('N', n); NT = lambda n: P('NT', n)
B = lambda n, d, label: P('B', n, d, ui=label)
L = lambda n, d, *it: P('L', n, d, items=it)
S = lambda n, d='': P('S', n, d)
FN = lambda n, cap, ext, own=False: P('FN', n, ui='own' if own else '', items=(cap, ext))   # 파일 고르기 단추. own: 3ds Max의 창 대신 코드가 직접 연다(IDC_묶음_이름)
R = lambda label, *p: ('row', label, p)
TXT = lambda s, h=9: ('text', s, h)
AT = lambda n: ('at', n)   # 다음 줄부터 값 번호를 n으로 매긴다. None이면 원래 번호로 돌아온다(예전 장면 파일의 번호를 지킨다)
BTN = lambda key, label: ('btn', key, label)
CMB = lambda key, label: ('cmb', key, label)
BTNS = lambda *kl: ('btns', kl)   # 한 줄에 단추 여러 개
SPIN = lambda key, label: ('spin', key, label)   # 값에 묶이지 않은 숫자 칸. 코드가 직접 읽고 쓴다
PIC = lambda key, h: ('pic', key, h)   # 코드가 직접 그리는 그림 칸. 누르면 단추처럼 알려 준다
HID = lambda *p: ('hid', '', p)

def f(x): s = repr(float(x)); return s + 'f' if 'e' in s or '.' in s else s + '.0f'
# 스캐터: 나중에 더한 묶음(PATH, EDGE)은 바로 앞 묶음과 같은 순서 값을 쓴다. 3ds Max가 예전 묶음의 순서 값(4001~4006)을 제목으로 기억하고 있어서,
# 새 값을 주면 새 묶음이 맨 위로 올라간다. 값이 같으면 넣은 차례대로 놓인다
CAT = {('CT', 'MAIN'): 0, ('CT', 'AMOUNT'): 1, ('CT', 'PATH'): 1, ('CT', 'GROUP'): 2, ('CT', 'CUT'): 3, ('CT', 'VARY'): 4, ('CT', 'WHERE'): 5, ('CT', 'EDGE'): 5, ('CT', 'SHOW'): 6}
def build(blk, refs, width, rolls, nid0=0):
    """refs: {'T': 시작 참조번호, 'M': ..., 'PB': 블록 참조번호}. 반환: C++ 조각"""
    cat = blk in ('SL', 'SU', 'CT')   # 묶음 순서를 정해 둔다. 3ds Max는 순서를 제목으로 기억하므로 순서를 바꿀 때는 제목도 새로 짓는다
    out = []; enum = []; pid = nid0; tex = []; mtl = []
    out_maps = []
    used = set(); names = {p.name.lower() for roll in rolls for row in roll[3] if row[0] not in ('at', 'text', 'btn', 'btns', 'cmb', 'list', 'pic', 'spin') for p in row[2]}
    def local(label, p): # MAXScript는 화면 이름으로도 속성을 찾는다. 다른 값의 이름과 겹치면 자기 이름을 풀어 쓴다(normalAmount -> Normal Amount)
        t = label or p.ui or p.name; k = t.replace(' ', '').lower()
        return t if k == p.name.lower() or k not in names else re.sub(r'(?<!^)(?=[A-Z])', ' ', p.name[0].upper() + p.name[1:])
    for mi, roll in enumerate(rolls):
        title, key, flags, rows, proc = roll[:5]; keep = pid; proc = '&koProc' if proc == 'nullptr' else proc
        if len(roll) > 5: pid = roll[5]   # 나중에 더한 값은 번호를 따로 매겨 예전 장면 파일의 번호를 지킨다
        y = 3; ctl = []; dlg = 2000 + len(dlgs); narrow = width < 150
        lw = 40 if narrow else 54; right = width - 4
        def edw(p): return (42 if abs(p.d) >= 100000 else 34) if p.k == 'W' else 38 if p.k == 'I' and p.hi >= 10000000 else 34 if p.k == 'I' and p.hi >= 1000000 else 28   # 일곱 자리가 넘는 정수는 칸을 넓힌다
        def fixed(p, last):   # 그 칸이 적어도 차지해야 하는 너비
            if p.k in ('F', 'W', 'I'): return edw(p) + (46 if p.ui == 'slider' and not narrow else 12)
            if p.k == 'C': return 32
            if p.k == 'T': return 60
            if p.k == 'B': return need(p.ui) + 12 if last else (70 if p.ui else 12) + 2
            if p.k == 'L': return min(right - lw - 4, max(need(z) for z in p.items) + 14)
            return 30
        def fit(label, room):   # 이름표가 길면 그 줄만 이름표 칸을 넓힌다(오른쪽 칸에 남는 자리만큼)
            n = need(label)
            if n <= lw: return lw
            r = lw + max(0, min(n - lw, room)); notes.append(f'{blk} {title}: "{label}" {lw} -> {r}' + (f' (still short, needs {n})' if r < n else '')); return r
        for row in rows:
            if row[0] == 'at':
                if row[1] is None: pid = back
                else: back, pid = pid, row[1]
                continue
            if row[0] == 'text':
                hh = max(row[2], th(row[1], width - 8))
                if hh > row[2]: notes.append(f'{blk} {title}: text height {row[2]} -> {hh} "{row[1][:40]}"')
                ctl.append(f'LTEXT "{q(row[1])}",-1,4,{y},{width-8},{hh}'); y += hh + 2; continue
            if row[0] == 'btn':
                i = nid(); ids.append((f'IDC_{blk}_{row[1]}', i)); ctl.append(f'CONTROL "{q(row[2])}",{i},"CustButton",WS_TABSTOP,4,{y},{width-8},14'); y += 17; continue
            if row[0] == 'pic':
                i = nid(); ids.append((f'IDC_{blk}_{row[1]}', i)); ctl.append(f'CONTROL "",{i},"Static",SS_OWNERDRAW | SS_NOTIFY,4,{y},{width-8},{row[2]}'); y += row[2] + 3; continue
            if row[0] == 'btns':
                n = len(row[1]); bw = (width - 8 - 3 * (n - 1)) // n
                for k, (kk, lb) in enumerate(row[1]): i = nid(); ids.append((f'IDC_{blk}_{kk}', i)); ctl.append(f'CONTROL "{q(lb)}",{i},"CustButton",WS_TABSTOP,{4 + k * (bw + 3)},{y},{bw},14')
                y += 17; continue
            if row[0] == 'cmb':
                i = nid(); ids.append((f'IDC_{blk}_{row[1]}', i)); lr = fit(row[2], right - lw - 4 - 44); ctl.append(f'LTEXT "{q(row[2])}",-1,4,{y+2},{lr},9'); ctl.append(f'COMBOBOX {i},{lr+4},{y},{right-lr-4},300,CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP'); y += 16; continue
            if row[0] == 'spin':
                e, sp = nid(), nid(); ids.append((f'IDC_{blk}_{row[1]}_E', e)); ids.append((f'IDC_{blk}_{row[1]}_S', sp)); lr = fit(row[2], right - lw - 4 - 40)
                ctl.append(f'LTEXT "{q(row[2])}",-1,4,{y+1},{lr},9'); ctl.append(f'CONTROL "",{e},"CustEdit",WS_TABSTOP,{lr+4},{y},28,10'); ctl.append(f'CONTROL "",{sp},"SpinnerControl",0x0,{lr+32},{y},7,10'); y += 13; continue
            if row[0] == 'list': # 물체 목록: 화면에서 찍어 넣고, 고른 줄을 뺀다
                p = row[1]; a, b, c = nid(), nid(), nid(); en = f'{blk}_{p.name}'; enum.append((en, pid)); hw = (width - 10) // 2; ids.append((f'IDC_{blk}_{p.name.upper()}_LB', a))
                ctl.append(f'LISTBOX {a},4,{y},{width-8},58,LBS_NOINTEGRALHEIGHT | WS_VSCROLL | WS_BORDER | WS_TABSTOP'); y += 60; ctl.append(f'CONTROL "{row[2]}",{b},"CustButton",WS_TABSTOP,4,{y},{hw},13'); ctl.append(f'CONTROL "{row[3]}",{c},"CustButton",WS_TABSTOP,{6+hw},{y},{hw},13'); y += 16
                out.append(f'  {en}, _T("{p.name}"), TYPE_INODE_TAB, 0, P_VARIABLE_SIZE, {sid(title)}, p_ui, {mi}, TYPE_NODELISTBOX, {a}, {b}, 0, {c}, ' + ('p_sclassID, GEOMOBJECT_CLASS_ID, p_accessor, &lightAcc' if len(row) < 5 else (row[5] if len(row) > 5 else '') + f'p_accessor, &{row[4]}') + ', p_end,'); pid += 1; continue
            label, ps = row[1], row[2]; x = 4; hid = row[0] == 'hid'
            if label and not hid:
                lr = fit(label, right - lw - 4 - sum(fixed(p, p is ps[-1]) for p in ps))
                own = False
                if len(ps) == 1 and ps[0].k == 'L':   # 목록의 가장 긴 글이 다 보여야 한다. 모자라면 이름표 칸을 줄이고, 그래도 모자라면 목록을 아랫줄에 둔다
                    wc = max(need(z) for z in ps[0].items) + 17; l2 = max(need(label), right - 4 - wc)
                    if right - lr - 4 < wc:
                        if right - l2 - 4 >= wc: notes.append(f'{blk} {title}: "{label}" list {lr} -> {l2}'); lr = l2
                        else: own = True; notes.append(f'{blk} {title}: "{label}" list on its own line' + (' (still short)' if right - 4 < wc else ''))
                if own: ctl.append(f'LTEXT "{q(label)}",-1,4,{y+1},{right-4},9'); y += 11; x = 4
                else: ctl.append(f'LTEXT "{q(label)}",-1,4,{y+1},{lr},9'); x = lr + 4
            elif label: ctl.append(f'LTEXT "{q(label)}",-1,4,{y+1},{lw},9'); x = lw + 4
            hasT = any(p.k in 'TM' for p in ps); h = 13
            for p in ps:
                en = f'{blk}_{p.name}'; enum.append((en, pid)); ty = {'F': 'TYPE_FLOAT', 'W': 'TYPE_WORLD', 'I': 'TYPE_INT', 'C': 'TYPE_RGBA', 'T': 'TYPE_TEXMAP', 'M': 'TYPE_MTL', 'B': 'TYPE_BOOL', 'L': 'TYPE_INT', 'N': 'TYPE_INODE', 'NT': 'TYPE_INODE_TAB', 'S': 'TYPE_STRING', 'FN': 'TYPE_FILENAME'}[p.k]
                anim = 'P_ANIMATABLE' if p.k in 'FWC' else 'P_VARIABLE_SIZE' if p.k == 'NT' else '0'
                o = [f'  {en}, _T("{p.name}"), {ty}, ' + ('0, ' if p.k == 'NT' else '') + f'{anim}, {sid(local(label, p))}']
                if p.k == 'F' or p.k == 'W': o.append(f'p_default, {f(p.d)}, p_range, {f(p.lo)}, {f(p.hi)}')
                if p.k == 'I': o.append(f'p_default, {p.d}, p_range, {p.lo}, {p.hi}')
                if p.k == 'L': o.append(f'p_default, {p.d}, p_range, 0, {len(p.items)-1}')
                if p.k == 'B': o.append(f'p_default, {"TRUE" if p.d else "FALSE"}')
                if p.k == 'C': o.append(f'p_default, Color({f(p.d[0])}, {f(p.d[1])}, {f(p.d[2])})')
                if p.k == 'S' and p.d: o.append(f'p_default, _T("{p.d}")')
                if p.k == 'T': o.append(f'p_subtexno, {len(tex)}'); tex.append(en)
                if p.k == 'M': o.append(f'p_submtlno, {len(mtl)}'); mtl.append(en)
                if not hid:
                    if p.k in 'FWI':
                        e, s = nid(), nid(); et = {'F': 'EDITTYPE_FLOAT', 'W': 'EDITTYPE_UNIVERSE', 'I': 'EDITTYPE_INT'}[p.k]; ew = edw(p)
                        ctl.append(f'CONTROL "",{e},"CustEdit",WS_TABSTOP,{x},{y},{ew},10')
                        if p.ui == 'slider' and not narrow:
                            sw = (right - 62 if hasT else right) - x - ew - 4; ctl.append(f'CONTROL "",{s},"SliderControl",WS_TABSTOP,{x+ew+2},{y-1},{sw},14'); o.append(f'p_ui, {mi}, TYPE_SLIDER, {et}, {e}, {s}, 4'); x += ew + sw + 6; h = 15
                        else: ctl.append(f'CONTROL "",{s},"SpinnerControl",0x0,{x+ew},{y},7,10'); o.append(f'p_ui, {mi}, TYPE_SPINNER, {et}, {e}, {s}, {f(p.step)}'); x += ew + 12
                    elif p.k == 'C': e = nid(); ctl.append(f'CONTROL "",{e},"ColorSwatch",WS_TABSTOP,{x},{y},28,10'); o.append(f'p_ui, {mi}, TYPE_COLORSWATCH, {e}'); x += 32
                    elif p.k in 'TM':
                        e = nid(); bw = 58 if p.k == 'T' else right - x; bx = right - bw; ctl.append(f'CONTROL "None",{e},"CustButton",WS_TABSTOP,{bx},{y},{bw},11'); o.append(f'p_ui, {mi}, {"TYPE_TEXMAPBUTTON" if p.k == "T" else "TYPE_MTLBUTTON"}, {e}')
                    elif p.k == 'B':
                        e = nid(); w = (right - x) if p is ps[-1] else max(70, need(p.ui) + 12) if p.ui else 12; two = bool(p.ui) and need(p.ui) + 12 > w   # 한 줄에 안 들어가는 글은 두 줄로
                        if two: notes.append(f'{blk} {title}: check "{p.ui}" on two lines' + (' (still short)' if need(p.ui) + 12 > 2 * w else '')); h = max(h, 19)
                        ml = ' | BS_MULTILINE | BS_TOP' if two else ''
                        ctl.append(f'AUTOCHECKBOX "{q(p.ui)}",{e},{x},{y},{w},{18 if two else 10},WS_TABSTOP{ml}'); o.append(f'p_ui, {mi}, TYPE_SINGLECHEKBOX, {e}'); x += w + 2
                    elif p.k == 'L': e = nid(); ctl.append(f'COMBOBOX {e},{x},{y},{right-x},200,CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP'); o.append(f'p_ui, {mi}, TYPE_INT_COMBOBOX, {e}, {len(p.items)}, ' + ', '.join(str(sid(z)) for z in p.items)); x = right; h = 15
                    elif p.k == 'N': e = nid(); ctl.append(f'CONTROL "Pick",{e},"CustButton",WS_TABSTOP,{x},{y},{right-x},11'); o.append(f'p_ui, {mi}, TYPE_PICKNODEBUTTON, {e}' + (', p_sclassID, GEOMOBJECT_CLASS_ID' if blk == 'SC' else ''))
                    elif p.k == 'S': e = nid(); ctl.append(f'CONTROL "",{e},"CustEdit",WS_TABSTOP,{x},{y},{right-x},10'); o.append(f'p_ui, {mi}, TYPE_EDITBOX, {e}')
                if p.k == 'FN':
                    if not hid:
                        e = nid(); ctl.append(f'CONTROL "None",{e},"CustButton",WS_TABSTOP,{x},{y},{right-x},11')
                        if p.ui == 'own': ids.append((f'IDC_{blk}_{p.name.upper()}', e))
                        else: o.append(f'p_ui, {mi}, TYPE_FILEOPENBUTTON, {e}')
                    o.append(f'p_caption, {sid(p.items[0])}, p_file_types, {sid(p.items[1])}, p_assetTypeID, MaxSDK::AssetManagement::kOtherAsset')
                if p.acc: o.append(f'p_accessor, &{p.acc}')
                assert pid not in used, (blk, p.name, pid); used.add(pid)
                out.append(', '.join(o) + ', p_end,'); pid += 1
            if not hid: y += h
        if len(roll) > 5: pid = keep
        dlgs.append((dlg, width, y + 2, ctl, title)); out_maps.append(f'  {mi}, {dlg}, {sid(title)}, 0, {flags}, {proc}, ' + (f'{4000 + CAT.get((blk, key), mi)},' if cat else '')); ids.append((f'IDD_{blk}_{key}', dlg)); ids.append((f'IDS_{blk}_{key}', sid(title)))
    h = [f'enum {{ ' + ', '.join(f'{a} = {b}' for a, b in enum) + ' };', f'enum {{ {blk}_NTEX = {len(tex)}, {blk}_NMTL = {len(mtl)}, {blk}_NPAR = {pid} }};']
    h.append(f'#define {blk}_BLOCK(desc, extra) static ParamBlockDesc2 blk{blk}(0, _T("params"), 0, desc, P_AUTO_CONSTRUCT + P_AUTO_UI + P_MULTIMAP + {"P_HASCATEGORY + " if cat else ""}extra, {refs["PB"]}, {len(rolls)}, \\\n' + ' \\\n'.join(out_maps + out) + ' \\\n  p_end)')
    return '\n'.join(h)

CL = 'APPENDROLL_CLOSED'
mtl = build('SM', {'PB': 0, 'T': 1, 'M': 41}, 217, [
 ('BlackBoxMtl Basic', 'BASE', '0', [CMB('PRESET', 'Quick Mtl'),
  R('Color', C('baseColor', .5, .5, .5), F('baseMapAmount', 1), T('baseMap')),
  R('Surface', L('roughMode', 0, 'Roughness (0 smooth, 1 rough)', 'Glossiness (0 rough, 1 smooth)')),
  R('Rough/Gloss', F('roughness', .5), T('roughMap')),
  R('Metalness', F('metalness', 0), T('metalMap')),
  R('Reflection', F('specular', 1), T('specMap')),
  R('IOR', FS('ior', 1.5, 1, 6), ),
  R('Metal Edge', C('edgeColor', 1, 1, 1))], '&mtlProc'),
 ('PBR Maps and Quick Maps', 'PBR', '0', [
  BTN('PBRLOAD', 'Load PBR Maps... (pick any one file of the set)'),
  R('', B('pbrAO', False, 'Use AO map')), HID(B('pbrHeight', False, '')),
  R('Repeat U / V', FS('tileU', 1, .001, 10000, .1).on('tileAcc'), FS('tileV', 1, .001, 10000, .1).on('tileAcc')), R('Map Angle °', FS('tileAngle', 0, -360, 360, 1).on('tileAcc')),
  R('Projection', L('projection', 0, 'UV coordinates', 'Triplanar (no UVs needed)')), R('Tri. Size', W('triSize', 100, .001)),
  BTNS(('QAO', 'AO'), ('QDIRT', 'Dirt'), ('QEDGE', 'Edge Wear'), ('QCC', 'Color Correct')), TXT('Adds the map on top of the color map. Click again to remove it.')], '&mtlProc', 200),
 ('Randomize (whole material)', 'VARY', CL, [
  R('Vary By', L('varyBy', 0, 'Off', 'Each object', 'Each element', 'Each material ID', 'Each texture repeat', 'Each polygon')),
  R('Shift U / V', FS('varyU', 1), FS('varyV', 1)), R('Rotation °', FS('varyRotation', 0, 0, 180, 1), B('varyRot90', False, '90° steps only')),
  R('Size ± %', FS('varySize', 0, 0, 90, 1)), R('Edge Blend', F('varyBlend', .2)),
  R('Hue / Sat. ±', FS('varyHue', 0, 0, 180, 1), FS('varySat', 0)), R('Bright/Gam ±', FS('varyBright', 0), FS('varyGamma', 0)), R('Seed', I('varySeed', 1, 0, 999999)),
  TXT('Moves every map of this material together, so color, roughness and normal stay aligned.', 18)], 'nullptr', 220),
 ('Subsurface Scattering (SSS)', 'SSS', CL, [
  R('SSS', F('sss', 0), T('sssMap')), R('Radius mm', FS('sssRadius', 5, 0, 100000, .5)), R('Scatter Color', C('sssColor', 1, .35, .2)),
  TXT('Skin, wax, milk, marble. Surface Color sets the look; Scatter Color sets how far each color travels. Use closed objects.', 26)], 'nullptr', 240),
 ('Transparency and Glass', 'TRANS', CL, [
  R('Transparency', F('transparency', 0), T('transMap')),
  R('Glass Color', C('transColor', 1, 1, 1), T('transColorMap')),
  R('Absorb Color', C('absorbColor', 1, 1, 1)), R('Absorb Dist.', W('absorbDist', 0)),
  R('', B('thin', False, 'Thin glass (window)')), AT(20),
  R('Opacity', F('opacity', 1), T('opacityMap'))], 'nullptr'),
 ('Translucency (curtain, leaf, paper)', 'TRANSL', CL, [R('Translucency', F('translucency', 0), T('translMap')), R('Transl. Color', C('translColor', .5, .5, .5), T('translColorMap'))], 'nullptr'),
 ('Coat, Sheen, Anisotropy', 'COAT', CL, [
  R('Coat', F('coat', 0), T('coatMap')), R('Coat Rough.', F('coatRoughness', .05), T('coatRoughMap')), R('Coat IOR', FS('coatIor', 1.5, 1, 4)),
  R('Sheen', F('sheen', 0), T('sheenMap')), R('Sheen Color', C('sheenColor', 1, 1, 1)), R('Sheen Rough.', F('sheenRoughness', .5)),
  R('Anisotropy', F('anisotropy', 0), T('anisoMap')), R('Aniso Angle', FS('anisoRotation', 0, -360, 360, 1), T('anisoRotMap'))], 'nullptr'),
 ('Bump', 'BUMP', '0', [
  R('Bump Map', FS('bumpAmount', 1, -1000, 1000, .1), T('bumpMap')), TXT('Height in mm (black to white difference).'),
  AT(260), R('', B('bumpRelative', False, 'Height in % of the map size')), AT(None),
  R('Normal Map', FS('normalAmount', 1, 0, 10), T('normalMap')), R('', B('normalFlipG', False, 'DirectX style'), B('normalFlipR', False, 'Flip red'))], 'nullptr'),
 ('Displacement', 'DISP', '0', [R('', B('dispOn', True, 'Use displacement')), R('Height Map', FS('dispAmount', 5, -10000, 10000, .5), T('dispMap')), TXT('Height in mm (black to white difference).'),
  R('Zero Level', F('dispLevel', .5)), TXT('The gray value that stays in place. The surface itself moves, so it also changes the outline and shadows.', 18),
  AT(290), R('Detail Size', FS('dispDetail', 0, 0, 1000, .1)), TXT('The smallest shape that is built, in mm. Lines and edges get it first. 0 = automatic.', 18),
  R('Line Width', FS('dispLineWidth', 0, -1000, 1000, .1)), TXT('In mm. Above 0 widens dark lines (joints, grooves), below 0 narrows them.', 18),
  R('Line Sharpness', F('dispSharpness', 0)), R('Fine Pattern x', FS('dispFine', 1, 0, 10, .05)), TXT('0 = only lines and large shapes, 1 = as in the map, above 1 = stronger small pattern.', 18),
  R('Pattern Size', FS('dispShape', 5, .01, 1000, .1)), TXT('Shapes smaller than this (mm) count as small pattern. Line Sharpness works over the same distance.', 18),
  R('Low / High', FS('dispLow', 0, -10, 10), FS('dispHigh', 1, -10, 10)), TXT('Only this gray range of the map is used.'), AT(None),
  BTN('DISPVIEW', 'Show / Hide in Viewport')], '&mtlProc', 250),
 ('Emission', 'EMIT', CL, [R('Emission', FS('emission', 0, 0, 1e6, .1), T('emissionMap')), R('Emit Color', C('emissionColor', 1, 1, 1)), R('Light Group', I('lightGroup', 1, 1, 8)), TXT('1 equals screen white (with auto exposure off).')], 'nullptr'),
 ('Global Illumination (GI)', 'GI', CL, [R('Give GI', FS('giGenerate', 1, 0, 100, .1)), R('Receive GI', FS('giReceive', 1, 0, 100, .1)),
  TXT('1 is physically correct. Give GI: how much light this material bounces or passes onto other objects; its own look stays about the same. Receive GI: how much bounced light lights this object. Direct light from lights is not affected.', 50),
  AT(284), R('Color Bleed', FS('giBleed', 1, 0, 1, .01)), AT(None), TXT('How much of this material\'s color goes into the light it bounces onto other objects. 1 = as set by GI Desaturate in Render Setup, 0 = it bounces gray light only. Its own look does not change.', 34)], 'nullptr', 280),
 ('Caustics and Rounded Edges', 'FX', CL, [AT(19), R('', B('caustics', False, 'Caustics from reflection and refraction')), AT(None),
  TXT('Light that this material reflects or refracts makes bright patterns on nearby objects. Fast and close to the real thing. For glass, water, mirrors and polished metal.', 34),
  R('Edge Radius', W('roundRadius', 0)), R('Round', L('roundMode', 0, 'Edges of each object', 'Also between objects of this material')),
  TXT('Sharp edges look rounded by this radius at render time. The model is not changed. 0 = off.', 18)], 'nullptr', 282),
 ('Layered Materials', 'LAYER', CL, [R('Layer 1', M('layer1')), R('Amount', F('layerAmount1', 1), T('layerMask1')), R('Layer 2', M('layer2')), R('Amount', F('layerAmount2', 1), T('layerMask2')), R('Layer 3', M('layer3')), R('Amount', F('layerAmount3', 1), T('layerMask3'))], 'nullptr'),
])
sw = build('SW', {'PB': 0, 'T': 1, 'M': 90}, 217, [('BlackBoxRaySwitch', 'MAIN', '0', [
  TXT('Uses a different material for each kind of ray. Empty slots use the Camera material.', 26),
  R('Camera', M('cameraMtl')), R('GI / Shadow', M('giMtl')), R('Reflection', M('reflectMtl')), R('Refraction', M('refractMtl')),
  TXT('Camera: what you see directly. GI / Shadow: the light it bounces onto other objects and the shadows it casts. Reflection and Refraction: how it looks in mirrors and through glass.', 42)], 'nullptr')])
mt = build('MT', {'PB': 0, 'T': 1, 'M': 90}, 217, [('BlackBoxMatte', 'MAIN', '0', [
  TXT('Shows only the shadows that fall on it. Everywhere else the camera sees the background through it, and the alpha stays empty.', 34),
  R('Shadow', F('shadowAmount', 1)), R('Color', C('color', .5, .5, .5)),
  TXT('Color: used for the light it bounces onto other objects and for its look in reflections.', 26)], 'nullptr')])
def ao_rows(d): return [
  R('Dirt' if d else 'Occluded', C('occColor', *((.07, .05, .035) if d else (0, 0, 0))), T('occMap')), R('Clean' if d else 'Unoccluded', C('unoccColor', *((.5, .5, .5) if d else (1, 1, 1))), T('unoccMap')),
  R('Where', L('where', 0, 'Corners and contacts', 'Edges (worn look)', 'Both')), R('Distance', W('distance', 20 if d else 10), T('distanceMap')),
  R('Strength', F('amount', 1.5 if d else 1, 0, 4)), R('Falloff', FS('falloff', .5 if d else 0, 0, 10, .1)), R('Spread', F('spread', 1)), R('Up/Down Bias', F('bias', 0, -1, 1))] + ([
  R('Breakup', F('breakup', .7)), R('Breakup Size', W('breakupSize', 10, .001))] if d else []) + [R('Samples', I('samples', 4, 1, 64)), R('', B('sameObject', False, 'Only the same object'))]
ao = build('SA', {'PB': 0, 'T': 1, 'M': 90}, 217, [('BlackBoxAO', 'MAIN', '0', ao_rows(False), 'nullptr')])
dirt = build('SD', {'PB': 0, 'T': 1, 'M': 90}, 217, [('BlackBoxDirt', 'MAIN', '0', ao_rows(True), 'nullptr')])
cc = build('SK', {'PB': 0, 'T': 1, 'M': 90}, 217, [('BlackBoxColorCorrect', 'MAIN', '0', [
  R('Color / Map', C('color', .5, .5, .5), T('map')), R('Use Channel', L('channel', 0, 'RGB', 'Red', 'Green', 'Blue', 'Alpha', 'Luminance')),
  R('Hue °', F('hue', 0, -180, 180)), R('Saturation', F('saturation', 0, -1, 1)), R('Brightness', F('brightness', 0, -1, 1)), R('Contrast', F('contrast', 0, -1, 1)), R('Gamma', FS('gamma', 1, .05, 10, .05)),
  R('Tint', C('tint', 1, 1, 1)), R('Amount', F('amount', 1)), R('', B('invert', False, 'Invert'))], 'nullptr')])
uvr = build('SV', {'PB': 0, 'T': 1, 'M': 90}, 217, [('BlackBoxUVRandom', 'MAIN', '0', [
  R('Map', T('map')), R('Vary By', L('varyBy', 3, 'Each object', 'Each element', 'Each material ID', 'Each texture repeat', 'Each polygon')),
  R('Shift U', F('shiftU', 1)), R('Shift V', F('shiftV', 1)), R('Rotation °', F('rotation', 0, 0, 180)), R('', B('rot90', False, '90° steps only')), R('Size Min/Max', FS('sizeMin', 1, .05, 20, .05), FS('sizeMax', 1, .05, 20, .05)),
  R('', B('flipU', False, 'Flip U'), B('flipV', False, 'Flip V')), R('Edge Blend', F('blend', .2)), R('Seed', I('seed', 1, 0, 999999)),
  R('Projection', L('projection', 0, 'UV coordinates', 'Triplanar (no UVs needed)')), R('Tri. Size', W('triSize', 100, .001))], 'nullptr')])
tile = build('ST', {'PB': 0, 'T': 1, 'M': 90}, 217, [('BlackBoxAutoTile', 'MAIN', '0', [
  R('Map', T('map')), TXT('Hides the repeat of a tiling map. Pieces of the map are laid at random places and turns, and their edges fade into each other.', 27),
  R('Edge Softness', F('blend', .5)), R('Piece Size', FS('patch', 1, .05, 100, .05)), R('', B('randPos', True, 'Random position')), R('Rotation ± °', F('rotation', 180, 0, 180)),
  R('Size Min/Max', FS('sizeMin', 1, .05, 20, .05), FS('sizeMax', 1, .05, 20, .05)), R('Seed', I('seed', 1, 0, 999999)),
  R('Projection', L('projection', 0, 'All directions XYZ (no UVs needed)', 'UV coordinates')), R('Map Size', W('size', 100, .001)),
  TXT('All directions XYZ: a flat object is covered on its own plane, a solid object from every side. Map Size is the size of one repeat of the map.', 27)], 'nullptr')])
XYZ = lambda n, d, lo, hi, step: [FS(n + a, d, lo, hi, step) for a in 'XYZ']
OUTROW = lambda: R('Multiply / Add', FS('outMul', 1, -10000, 10000, .05), FS('outAdd', 0, -10000, 10000, .05))
noise = build('NZ', {'PB': 0, 'T': 1, 'M': 90}, 217, [
 ('BlackBoxNoise', 'MAIN', '0', [R('Type', L('type', 0, 'Regular', 'Fractal', 'Turbulence')), R('Size', W('size', 25, .0001, 1e9, .5)), R('Levels', FS('levels', 3, 1, 10, .1)), R('Phase', FS('phase', 0, -1e6, 1e6, .1)),
  R('Low / High', FS('low', 0, 0, 1, .01), FS('high', 1, 0, 1, .01)), R('Color 1', C('color1', 0, 0, 0), B('map1On', True, ''), T('map1')), R('Color 2', C('color2', 1, 1, 1), B('map2On', True, ''), T('map2')),
  TXT('Levels is used by Fractal and Turbulence. The pattern is the same as the 3ds Max Noise map.', 18)], 'nullptr'),
 ('Noise Position', 'COORD', '0', [R('Measured In', L('coord', 0, 'Object', 'World', 'UV coordinates')), R('Map Channel', I('mapChannel', 1, 1, 99)), R('Offset', *XYZ('offset', 0, -1e9, 1e9, .1)), R('Tiling', *XYZ('tile', 1, -10000, 10000, .1)), R('Angle °', *XYZ('angle', 0, -3600, 3600, 1))], 'nullptr'),
 ('Noise Output', 'OUT', CL, [OUTROW()], 'nullptr')])
smoke = build('SF', {'PB': 0, 'T': 1, 'M': 90}, 217, [
 ('BlackBoxSmoke', 'MAIN', '0', [R('Size', W('size', 40, .0001, 1e9, .5)), R('Detail Levels', I('iterations', 5, 1, 20)), R('Exponent', FS('exponent', 1.5, .001, 5, .1)), R('Phase', FS('phase', 0, -1e6, 1e6, .1)),
  R('Color 1', C('color1', 0, 0, 0), B('map1On', True, ''), T('map1')), R('Color 2', C('color2', 1, 1, 1), B('map2On', True, ''), T('map2')),
  TXT('Ripples, smoke and stains. In the Bump slot it makes water waves. The pattern is the same as the 3ds Max Smoke map.', 26)], 'nullptr'),
 ('Smoke Position', 'COORD', '0', [R('Measured In', L('coord', 0, 'Object', 'World', 'UV coordinates')), R('Map Channel', I('mapChannel', 1, 1, 99)), R('Offset', *XYZ('offset', 0, -1e9, 1e9, .1)), R('Tiling', *XYZ('tile', 1, -10000, 10000, .1)), R('Angle °', *XYZ('angle', 0, -3600, 3600, 1))], 'nullptr'),
 ('Smoke Output', 'OUT', CL, [OUTROW()], 'nullptr')])
MIXMODE = ['Mix (normal)', 'Multiply', 'Addition', 'Screen', 'Overlay', 'Subtract', 'Difference', 'Darken', 'Lighten', 'Average', 'Color Burn', 'Linear Burn', 'Color Dodge', 'Soft Light', 'Hard Light', 'Exclusion']   # 엔진의 SgMixMode와 같은 차례
LAYROW = lambda i: [R(f'Layer {i}', B(f'on{i}', i == 1, ''), C(f'color{i}', .8, .8, .8), T(f'map{i}')), R('Mask', T(f'mask{i}')), R('Amount %', F(f'amount{i}', 100, 0, 100, 1)), R('Blend Mode', L(f'mode{i}', 0, *MIXMODE))]
mixmap = build('LX', {'PB': 0, 'T': 1, 'M': 90}, 217, [
 ('BlackBoxMix', 'MAIN', '0', [TXT('Each layer covers the ones under it. A white mask shows the layer, a black mask hides it.', 18), R('Bottom', C('baseColor', .5, .5, .5), T('baseMap')), *LAYROW(1), *LAYROW(2), *LAYROW(3)], 'nullptr'),
 ('More Mix Layers', 'MORE', CL, [q for i in range(4, 9) for q in LAYROW(i)], 'nullptr'),
 ('Mix Output', 'OUT', CL, [R('', B('useAlpha', True, 'Use the transparency of images')), OUTROW()], 'nullptr')])
NKEY = 16
KEYROW = lambda i: R(f'Color {i}', B(f'on{i}', i <= 3, ''), C(f'color{i}', *([(i - 1) * .5] * 3 if i <= 3 else [.5] * 3)), FS(f'pos{i}', (i - 1) * 50 if i <= 3 else 50, 0, 100, 1))
grad = build('GD', {'PB': 0, 'T': 1, 'M': 90}, 217, [
 ('BlackBoxGradient', 'MAIN', '0', [PIC('BAR', 16), R('Shape', L('shape', 0, 'Left to right', 'Bottom to top', 'Radial', 'Box', 'Diagonal', 'Corner', 'Pong', 'Spiral', 'Sweep', 'Tartan', 'Another map')), R('Source Map', T('source')),
  R('Blend', L('blend', 0, 'Linear', 'Smooth', 'Hard steps')), TXT('Checked colors are used. The number is the position in percent.'), *[KEYROW(i) for i in range(1, 9)], BTNS(('REV', 'Reverse'), ('EVEN', 'Space Evenly'))], '&gradProc'),
 ('More Gradient Colors', 'MORE', CL, [KEYROW(i) for i in range(9, NKEY + 1)], '&gradProc'),
 ('Gradient Tiling', 'UV', '0', [R('Repeat U / V', FS('tileU', 1, -10000, 10000, .1), FS('tileV', 1, -10000, 10000, .1)), R('Offset U / V', FS('offsetU', 0, -10000, 10000, .01), FS('offsetV', 0, -10000, 10000, .01)), R('Rotation °', FS('rotW', 0, -3600, 3600, 1)),
  R('Map Channel', I('mapChannel', 1, 1, 99)), R('', B('mirrorU', False, 'Mirror U'), B('mirrorV', False, 'Mirror V')), R('', B('repeatU', True, 'Repeat in U'), B('repeatV', True, 'Repeat in V'))], 'nullptr'),
 ('Gradient Noise', 'NOISE', '0', [R('Amount', F('amount', 0)), R('Type', L('noiseType', 0, 'Regular', 'Fractal', 'Turbulence')), R('Size', FS('noiseSize', 1, .0001, 10000, .1)), R('Levels', FS('levels', 4, 1, 10, .1)), R('Phase', FS('phase', 0, -1e6, 1e6, .1)),
  R('Low / High', FS('low', 0, 0, 1, .01), FS('high', 1, 0, 1, .01)), R('Smooth', FS('smooth', 0, 0, 1, .01)), HID(B('noiseMid', False, ''))], 'nullptr'),
 ('Gradient Output', 'OUT', CL, [OUTROW()], 'nullptr')])
NSLOT = 10
multi = build('SX', {'PB': 0, 'T': 1, 'M': 90}, 217, [('BlackBoxMultiTex Maps and Colors', 'MAPS', '0', [BTN('LOAD', 'Load Several Images...'), AT(40), R('Use', L('useSlot', 0, 'All checked slots', *[f'Slot {i} only' for i in range(1, NSLOT + 1)])), AT(None),
  *[R(f'Slot {i}', B(f'on{i}', i <= 3, ''), C(f'color{i}', *[(.45, .32, .2), (.55, .42, .28), (.36, .25, .16)][(i - 1) % 3]), T(f'map{i}')) for i in range(1, NSLOT + 1)]], '&texProc'),
 ('Random Choice and Color', 'RAND', '0', [R('Vary By', L('varyBy', 0, 'Each object', 'Each element', 'Each material ID', 'Each tile', 'Each polygon')), R('Order', L('order', 0, 'Random', 'In order')),
  R('Hue ± °', F('hue', 0, 0, 180)), R('Saturation ±', F('saturation', 0)), R('Brightness ±', F('brightness', 0)), R('Gamma ±', F('gamma', 0)), R('Seed', I('seed', 1, 0, 999999)),
  R('Tiles U / V', FS('tilesU', 1, .001, 10000, .5), FS('tilesV', 4, .001, 10000, .5)), R('Row Shift', F('rowShift', .5)), TXT('Tiles and Row Shift are used by Each tile. Map Channel 1.')], 'nullptr')])
bmp = build('SB', {'PB': 0, 'T': 1, 'M': 90}, 217, [
 ('BlackBoxBitmap Image', 'IMG', '0', [R('Image', FN('file', 'Choose an image', 'Images|*.jpg;*.jpeg;*.png;*.tif;*.tiff;*.tga;*.bmp;*.exr;*.hdr;*.webp;*.psd;*.dds|All files (*.*)|*.*|', True)), BTN('VIEW', 'View Image'),
  R('Gamma', L('gamma', 0, 'Auto (by slot)', 'sRGB (color image)', 'Linear (data, normal)')), R('Gray', L('mono', 0, 'Auto (by slot)', 'Keep color', 'Always gray')),
  R('Use Channel', L('channel', 0, 'RGB (Alpha in Opacity)', 'Red', 'Green', 'Blue', 'Alpha', 'Luminance')), AT(40), R('Exposure EV', FS('exposure', 0, -20, 20, .1)), AT(None), BTN('SLOT', ''),
  TXT('Auto: in Color slots the image is read as sRGB color. In Normal it is read linear, and in Roughness, Bump, Displacement and other value slots linear and gray.', 34)], '&bmpProc'),
 ('Color Correction', 'CC', '0', [
  R('Hue °', F('hue', 0, -180, 180)), R('Saturation', F('saturation', 0, -1, 1)), R('Brightness', F('brightness', 0, -1, 1)), R('Contrast', F('contrast', 0, -1, 1)), R('Gamma', FS('ccGamma', 1, .05, 10, .05)),
  R('Tint', C('tint', 1, 1, 1)), R('', B('invert', False, 'Invert'))], '&bmpProc', 26),   # 색 보정과 레벨을 반복·회전 위로 올렸다. 값 번호(26~, 33~)는 예전 장면 파일과 같게 그대로 둔다
 ('Levels', 'LEV', CL, [
  R('In Black/White', FS('inBlack', 0, 0, 1, .01), FS('inWhite', 1, 0, 1, .01)), R('Midtones', FS('midGamma', 1, .05, 10, .05)), R('Out Black/White', FS('outBlack', 0, 0, 1, .01), FS('outWhite', 1, 0, 1, .01)),
  TXT('For a curve, open the Output rollout below and turn on Enable Color Map.', 18)], '&bmpProc', 33),
 ('Tiling and Rotation', 'MAP', '0', [
  R('Repeat U / V', FS('tileU', 1, .001, 10000, .1), FS('tileV', 1, .001, 10000, .1)), R('Offset U / V', FS('offsetU', 0, -1000, 1000, .01), FS('offsetV', 0, -1000, 1000, .01)),
  R('W Rotation °', FS('rotW', 0, -360, 360, 1)), R('Map Channel', I('mapChannel', 1, 1, 99)), R('', B('mirrorU', False, 'Mirror U'), B('mirrorV', False, 'Mirror V')),
  AT(41), R('Use As', L('mapping', 0, 'Surface (UV)', 'Environment (360°)')), R('Crop Start U/V', FS('cropU', 0, 0, 1, .01), FS('cropV', 0, 0, 1, .01)), R('Crop Size U/V', FS('cropW', 1, .001, 1, .01), FS('cropH', 1, .001, 1, .01)), R('', B('repeatU', True, 'Repeat in U'), B('repeatV', True, 'Repeat in V')), AT(None)], '&bmpProc'),
 ('Random Placement and Color', 'RAND', '0', [
  R('Vary By', L('varyBy', 0, 'Off', 'Each object', 'Each element', 'Each polygon', 'Each material ID', 'Each texture repeat')),
  R('Shift U / V', FS('shiftU', 1, 0, 1, .05), FS('shiftV', 1, 0, 1, .05)), R('Rotation ± °', FS('rotation', 0, 0, 180, 1), B('rot90', False, '90° steps')),
  R('Size Min/Max', FS('sizeMin', 1, .05, 20, .05), FS('sizeMax', 1, .05, 20, .05)), R('', B('flipU', False, 'Flip U'), B('flipV', False, 'Flip V')), R('Edge Blend', F('blend', .2)),
  R('Vary Hue ± °', F('rndHue', 0, 0, 180)), R('Vary Sat ±', F('rndSat', 0)), R('Vary Bright ±', F('rndBright', 0)), R('Seed', I('seed', 1, 0, 999999)),
  TXT('Rotation turns each piece by a random angle within ± this value. The viewport shows the map without the random part.', 26)], '&bmpProc')])
def BGROWS(): return [TXT('Changes only what the camera sees behind the scene. The light and the reflections stay the same.', 26),
  R('Background', L('bgMode', 0, 'Same as lighting', 'Another HDRI', 'Color')), R('Color', C('bgColor', .8, .8, .8)), R('HDRI File', S('bgHdri')), BTN('BGPICK', 'Choose Background HDRI...'), AT(125), R('HDRI Map', T('bgMap')), AT(None),
  R('Rotation °', FS('bgRotation', 0, -360, 360, 1)), R('Exposure EV', FS('bgExposure', 0, -10, 10, .1))]
light = build('SL', {'PB': 0, 'T': 1, 'M': 90}, 108, [
 ('BlackBoxLight', 'MAIN', '0', [
  R('', B('enabled', True, 'On')), R('Shape', L('shape', 0, 'Rectangle', 'Disk', 'Sphere', 'Dome', 'Objects', 'Cylinder', 'Spline')), R('Width/Dia.', W('width', 100)), R('Length', W('height', 100)),
  R('Intensity', FS('intensity', 1500, 0, 1e9, 10)), R('Units', L('units', 1, 'W/(sr·m²)', 'Lumens', 'Candela', 'Lux')),
  R('Color Mode', L('colorMode', 1, 'Color', 'Temperature')), R('Color', C('color', 1, 1, 1)), R('Kelvin', FS('kelvin', 5000, 1000, 20000, 50)), R('Texture', T('colorMap'))], '&lightProc'),
 ('Light Target', 'TGT', '0', [BTN('TGTINFO', ''), BTNS(('TARGET', 'Add Target'), ('TGTSEL', 'Select Target')), BTN('TGTPT', 'Click Where to Aim'), BTN('TGTOBJ', 'Aim at Object...'),
  TXT('Aim at Object: the light keeps pointing at the object when either one moves.', 26)], '&lightProc'),
 ('Light Objects', 'OBJ', '0', [TXT('The objects below give off light when Shape is Objects.', 18), ('list', NT('nodes'), 'Pick Object', 'Remove'), BTN('OBJLIST', 'Choose from List...'), BTN('OBJCLEAR', 'Clear'),
  R('', B('keepMaterial', False, 'Keep object material'))], '&lightProc'),
 ('Shape and Visibility', 'OPT', '0', [
  R('Directional', FS('directional', 0)), R('Cone Angle', FS('cone', 180, 1, 180, 1)), R('Softness', FS('penumbra', 10, 0, 90, 1)),
  AT(131), R('', B('showExtent', False, 'Show size and angle in views')), AT(None), TXT('Off: views show only the direction arrow.', 18),
  R('', B('twoSided', False, 'Two-sided')), R('', B('visible', True, 'Visible to camera')), R('', B('visibleReflect', True, 'Visible in reflections')), AT(30), R('', B('visibleRefract', True, 'Visible in refractions')), AT(None),
  TXT('Hidden: the light still lights the scene, but its shape and highlights do not show there.', 26),
  R('Light Group', I('lightGroup', 1, 1, 8)), R('IES File', S('iesFile')), BTN('IES', 'Choose IES File...'), AT(130), R('IES Brightness', FS('iesBrightness', 1, 0, 100000, .05)), AT(132), R('IES View Size cm', FS('iesViewSize', 30, 1, 10000, 1)), AT(None)], '&lightProc'),
 ('Background', 'BG', '0', BGROWS(), '&lightProc', 120),
 ('Spline Light', 'SPL', '0', [TXT('The splines below glow as tubes of this thickness.', 18), ('list', NT('splines'), 'Pick Spline', 'Remove', 'lightAcc', 'p_sclassID, SHAPE_CLASS_ID, '), BTN('SPLLIST', 'Choose from List...'), BTN('SPLCLEAR', 'Clear'),
  R('Thickness', W('splineThick', 2, .001)), R('', B('splineCaps', True, 'Light the ends of open splines'))], '&lightProc', 140),
])
sun = build('SU', {'PB': 0, 'T': 1, 'M': 90}, 108, [
 ('BlackBoxSun and Sky', 'MAIN', '0', [
  R('', B('enabled', True, 'On')), R('Position', L('mode', 0, 'Icon or Target', 'Angles', 'Date/Time')),
  R('Azimuth °', FS('azimuth', 135, 0, 360, 1)), R('Altitude °', FS('altitude', 45, -10, 90, 1)),
  R('Month', I('month', 6, 1, 12)), R('Day', I('day', 21, 1, 31)), R('Hour', FS('hour', 15, 0, 24, .25)), R('Latitude', FS('latitude', 37.57, -90, 90, .1)), R('Longitude', FS('longitude', 126.98, -180, 180, .1)), R('Time Zone', FS('timezone', 9, -12, 14, .5)), R('North °', FS('north', 0, 0, 360, 1))], '&sunProc'),
 ('Sun Target', 'TGT', '0', [BTN('TGTINFO', ''), BTNS(('TARGET', 'Add Target'), ('TGTSEL', 'Select Target')), BTN('TGTPT', 'Click Where to Aim'), BTN('TGTOBJ', 'Aim at Object...'),
  TXT('The sun shines from its icon toward the target. Move either one to change the direction.', 34)], '&sunProc'),
 ('Sun and Sky Brightness', 'LOOK', '0', [
  R('Sun Power', FS('sunMul', 1, 0, 1000, .05)), R('Sun Size', FS('sunSize', 1, .1, 100, .1)), R('Sun Color', C('sunColor', 1, 1, 1)), R('Sky/HDRI Power', FS('skyMul', 1, 0, 1000, .05)), AT(130), R('Haze', FS('haze', 0, 0, 1000, .01)), R('Haze Color', C('hazeColor', 1, 1, 1)), AT(None), R('Turbidity', FS('turbidity', 2.5, 1.7, 10, .1)), R('Ground', C('ground', .25, .25, .25)),
  R('', B('sunVisible', True, 'Sun visible')), R('', B('skyVisible', True, 'Sky visible')), R('Sun Group', I('sunGroup', 1, 1, 8)), R('Sky Group', I('skyGroup', 2, 1, 8))], 'nullptr'),
 ('Sky HDRI', 'HDRI', '0', [TXT('Empty: BLACK BOX RENDER makes the sky to match the sun. With an HDRI, the sun moves to where it is in the picture.', 44),
  R('HDRI File', S('hdri').on('sunAcc')), BTNS(('HDRIPICK', 'Choose HDRI...'), ('HDRICLEAR', 'Use Made Sky')), AT(109), R('HDRI Map', T('hdriMap').on('sunAcc')), AT(None),
  R('Rotation °', FS('hdriRotation', 0, -360, 360, 1).on('sunAcc')), R('Sun', L('hdriSun', 0, 'Follow the HDRI sun', 'Place the sun myself', 'HDRI only, no sun').on('sunAcc')), BTN('HDRIINFO', '-'),
  R('Exposure EV', FS('hdriExposure', 0, -10, 10, .1)), R('Gamma', FS('hdriGamma', 1, .1, 5, .02)), R('Color', C('hdriTint', 1, 1, 1)), R('Hue °', FS('hdriHue', 0, -180, 180, 1)), R('Saturation', FS('hdriSaturation', 1, 0, 3, .02)), R('Blur °', FS('hdriBlur', 0, 0, 90, .5))], '&sunProc', 100),
 ('Background', 'BG', '0', BGROWS(), '&sunProc', 120),
])
helper = build('SH', {'PB': 0, 'T': 1, 'M': 90}, 108, [
 ('BlackBoxMask', 'MASK', '0', [TXT('Saves the chosen objects as one mask image.', 18), R('Name', S('maskName', 'Mask')), HID(NT('nodes')), R('Mask of', L('maskOf', 0, 'Chosen objects', 'All with their materials')), TXT('Show in white:'), R('', B('fxObject', True, 'Object')), R('', B('fxShadow', False, 'Shadow')), R('', B('fxReflect', False, 'Reflection')), R('', B('fxRefract', False, 'Refraction')), BTN('PICK', 'Pick in View'), BTN('ADD', 'Choose from List...'), BTN('CLEAR', 'Clear'), BTN('INFO', 'Objects: 0')], '&maskProc')])
clip = build('SC', {'PB': 0, 'T': 1, 'M': 90}, 108, [
 ('BlackBoxClip', 'CLIP', '0', [R('', B('enabled', True, 'On')), R('Width', W('length', 100)), R('Length', W('width', 100)), R('Height', W('height', 100)), R('', B('invert', False, 'Cut outside the shape')),
  HID(N('shapeObject')), TXT('Cut with these objects instead of the box (closed shapes only):', 26), AT(40), ('list', NT('shapeNodes'), 'Pick', 'Remove', 'clipAcc', 'p_sclassID, GEOMOBJECT_CLASS_ID, '), AT(None), BTN('SPICK', 'Pick in View'), BTN('SLIST', 'Choose from List...'), BTN('BOX', 'Use the Box')], '&clipProc'),
 ('Cut Faces', 'CAP', '0', [TXT('Cut objects are closed. Material of the cut faces:', 18), R('Material', M('sectionMtl').on('mtlAcc')), TXT('Drag the button to the Material Editor, or assign a material there.', 18), BTN('EDIT', 'Show in Material Editor'), BTN('NOMTL', 'Remove Material'), BTN('INFO', '-'), R('Map Size', W('mapSize', 100, .001)), TXT('No material: each cut face uses the material of its object.', 18)], '&clipProc', 20),
 ('Objects to Cut', 'ONLY', '0', [TXT('Empty: cuts every object.', 18), ('list', NT('nodes'), 'Pick', 'Remove', 'clipAcc'), BTN('PICK', 'Pick in View'), BTN('LIST', 'Choose from List...'), BTN('CLEAR', 'Clear')], '&clipProc', 30)])
decal = build('DC', {'PB': 0, 'T': 1, 'M': 90}, 108, [
 ('BlackBoxDecal', 'MAIN', '0', [R('', B('enabled', True, 'On')), BTN('PLACE', 'Place on Surface'), R('Width', W('width', 50, .0001)), R('Length', W('length', 50, .0001)), R('Depth', W('depth', 20, .0001)),
  R('Order', I('order', 1, 1, 9999)), TXT('Where decals overlap, the higher number is on top.', 18), R('Bend °', FS('bend', 0, -360, 360, 5)), R('Bend Along', L('bendAxis', 0, 'Width', 'Length'))], '&decalProc'),
 ('Decal Material', 'MTL', '0', [R('Material', M('decalMtl').on('mtlAcc')), TXT('Drag the button to the Material Editor, or assign a material there.', 18), BTN('EDIT', 'Show in Material Editor'), BTN('PBR', 'Load PBR Maps...'), BTN('NOMTL', 'Remove Material'), BTN('INFO', '-'), TXT('Without a material:'), R('Color', C('color', .8, .1, .05)), R('Color Map', T('colorMap')),
  R('Mask Map', T('maskMap')), TXT('White shows the decal, black hides it.', 18), R('', B('maskInvert', False, 'Invert mask')), R('Opacity', FS('opacity', 1, 0, 1, .05)),
  R('', B('useDisp', True, 'Use displacement')), R('Displace x', FS('dispMul', 1, -100, 100, .1)), TXT('Uses the Displacement map of the material.', 18)], '&decalProc', 20),
 ('Where', 'WHERE', '0', [R('Angle Max °', FS('angleMax', 80, 1, 90, 1)), R('', B('bothSides', False, 'Also on back faces')), TXT('Only on these objects. Empty: every object the box touches.', 18), ('list', NT('nodes'), 'Pick', 'Remove', 'decalAcc'), BTN('LIST', 'Choose from List...'), R('', B('excludeNodes', False, 'Leave out the objects in the list'))], '&decalProc', 40)])
rend = build('SR', {'PB': 0, 'T': 1, 'M': 11}, 222, [
 ('BLACK BOX RENDER Quality', 'QUAL', '0', [BTN('FRAME', 'Show the Render Window'), BTN('LANG', 'English / 한국어'), CMB('QPRESET', 'Quality'),
  R('Supersampling', L('superSample', 1, '1x (output size)', '2x, then reduce to 50% (recommended)')),
  R('Noise Limit %', FS('noiseLimit', 15, 0, 100, 1)), R('Max Samples', I('maxSamples', 512, 1, 1000000)), R('Time Limit (s)', FS('timeLimit', 0, 0, 1e6, 10)), R('Light Bounces', I('maxDepth', 12, 1, 64)),
  R('Denoise', L('denoise', 2, 'Off', 'Remove fireflies only', 'Intel AI Denoiser')), R('Amount', F('denoiseAmount', .85)), R('', B('denoiseChannels', True, 'Denoise channels too')),
  R('Device', L('device', 0, 'Auto (GPU first)', 'GPU', 'CPU')), R('Firefly Clamp', FS('clamp', 20, 0, 1e6, 1)),
  AT(330), R('GI Desaturate %', F('giSat', 70, 0, 100, 1)), AT(None), TXT('Takes saturation out of light that bounces off colored surfaces, so strong colors do not tint nearby walls. 0 = exact.', 26), HID(B('caustics', False, 'Allow caustics')), R('', B('showWindow', True, 'Open the render window')), AT(342), R('', B('giCache', True, 'GI Cache (faster interiors)')), AT(None), TXT('Calculates the light that bounces between surfaces once before the render and reuses it, so interiors clear up several times faster. Turn it off for an exact reference render.', 34), AT(331), R('', B('fastCaustics', True, 'Caustics (materials that have it on)')), R('Photons (million)', FS('causticPhotons', 16, 1, 512, 1)), AT(None), AT(303), R('Render Button', L('renderMode', 0, 'Starts real-time (GPU)', 'Starts the final render')), AT(None)], '&rendProc'),
 ('Exposure and Environment', 'ENV', '0', [
  R('Exposure', L('exposureMode', 2, 'Auto (fits scene brightness)', 'Manual (EV)', 'From camera: ISO, f-stop, shutter (default)', 'ISO, f-stop, shutter set below')), R('EV Offset', FS('ev', 0, -20, 20, .1)),
  AT(300), R('ISO / f-stop', FS('iso', 100, 1, 1e6, 10), FS('fstop', 8, .1, 1000, .1)), R('Shutter 1/s', FS('shutter', 60, .0001, 1e6, 1)), AT(None),
  R('Env. Map', FS('envMul', 1, 0, 1000, .1), T('envMap')), R('Env. Rot. °', FS('envRotation', 0, -360, 360, 1)), R('', B('envVisible', True, 'Show environment in background')),
  AT(305), R('Light Mix', L('lightGroups', 0, 'Each light separately (instances together)', 'By the Light Group numbers (1 to 8)')), AT(None),
  R('Override Mtl', M('overrideMtl')), R('AO Distance', W('aoDist', 0))], 'nullptr'),
 ('Render Channels', 'CHAN', '0', [BTNS(('CHALL', 'All On'), ('CHNONE', 'All Off')), TXT('Light channels. Added together in EXR they give the final image:', 18), AT(310),
  R('', B('chDiffuse', True, 'Diffuse (direct, GI)'), B('chSpecular', True, 'Specular')), R('', B('chReflection', True, 'Reflection'), B('chRefraction', True, 'Refraction')),
  R('', B('chTranslucency', True, 'Translucency'), B('chSSS', True, 'SSS')), R('', B('chEmission', True, 'Emission'), B('chBackground', True, 'Background')), AT(None), TXT('For compositing:'), AT(318),
  R('', B('chShadow', True, 'Shadow'), B('chColor', True, 'Diffuse Color')), R('', B('chRaw', True, 'Raw Light and GI'), B('chLights', True, 'Each light')), R('', B('chAlbedo', True, 'Albedo'), B('chNormal', True, 'Normal')),
  R('', B('chDepth', True, 'Depth'), B('chAO', True, 'Ambient Occlusion')), R('', B('chObjectID', True, 'Object ID'), B('chMaterialID', True, 'Material ID')), AT(None),
  TXT('Saved with the final image. Denoised when Denoise channels too is on.', 18)], '&rendProc'),
 ('Channels and Saving', 'SAVE', '0', [TXT('Saves the final image, channels and masks after rendering.'),
  R('', B('autoSave', False, 'Save automatically after render')), R('Folder', S('outDir')), BTN('DIR', 'Choose Folder...'), R('File Name', S('baseName', 'BLACK BOX RENDER')),
  R('', B('savePng', True, 'Separate PNGs'), B('savePsd', True, 'One PSD (all layers)')), R('', B('saveExr', False, 'EXR'), B('save16', False, 'Save as 16-bit')), BTN('SHOW', 'Open BLACK BOX RENDER Render Window')], '&rendProc'),
 ('V-Ray and Corona Scenes', 'CONV', '0', [TXT('V-Ray and Corona scenes are read automatically at render time. The buttons below actually convert the scene (undo is available). They are also in the right-click menu of the viewport.', 26),
  BTN('CONVSCENE', 'Convert Whole Scene to BLACK BOX RENDER...'), BTN('CONVALL', 'Convert All Materials to BlackBoxMtl'), BTN('CONVSEL', 'Convert Materials of Selected Objects'), BTN('CONVLIGHT', 'Convert All Lights to BLACK BOX RENDER'),
  BTN('CONVPROXY', 'Convert Proxies to BlackBoxProxy...'), TXT('Saves V-Ray and Corona proxies as .bbproxy files, so the scene renders without those plugins.', 18)], '&rendProc'),
 ('Animation', 'ANIM', '0', [BTN('ANIMINFO', ''), R('From Frame', I('animStart', 0, -1000000, 1000000)), R('To Frame', I('animEnd', 100, -1000000, 1000000)), R('Every Nth Frame', I('animStep', 1, 1, 1000)),
  R('', B('animGi', True, 'Calculate GI first (no flicker)')), R('GI Every N Frames', I('animGiStep', 3, 1, 100)),
  TXT('Before rendering, GI is calculated at every few frames along the camera path, without making pictures. Every frame then uses the same GI, so the light does not flicker and each frame renders faster. For scenes where only the camera moves.', 42),
  R('Folder', S('animDir')), BTN('ANIMDIR', 'Choose Folder...'), R('File Name', S('animName', 'frame_')), R('Format', S('animExt', 'png')),
  R('', B('animVideo', False, 'Also make a video (AVI, not compressed)')), BTN('ANIMGO', 'Render Animation')], '&rendProc', 333),
])
proxy = build('SY', {'PB': 0, 'T': 1, 'M': 90}, 108, [
 ('BlackBoxProxy', 'MAIN', '0', [R('File', FN('fileName', 'Choose a BLACK BOX RENDER proxy file', 'BLACK BOX RENDER Proxy (*.bbproxy; *.skyproxy)|*.bbproxy;*.skyproxy|All files (*.*)|*.*|')), R('Display', L('display', 0, 'Preview', 'Box', 'Full mesh')), BTN('INFO', 'No file')], '&proxyProc')])
cam = build('CA', {'PB': 0, 'T': 1, 'M': 90}, 108, [
 ('BlackBoxCamera View', 'VIEW', '0', [
  R('Type', L('type', 0, 'Perspective', 'Orthographic').on('camAcc')), R('Lens mm', FS('focal', 28, 1, 5000, 1)), R('Film mm', FS('film', 36, 1, 1000, 1)), R('Ortho Width', W('orthoWidth', 1000, .001)), BTN('INFO', ''),
  BTNS(('ISO', 'Iso'), ('TOP', 'Top'), ('FRONT', 'Front'), ('SIDE', 'Side')), TXT('Orthographic views without distortion. Click again for the next side.', 18),
  BTN('LOOK', 'Look Through'), BTN('MATCH', 'Match Current View'), BTN('TARGET', 'Add / Remove Target')], '&camProc'),
 ('Straight Verticals', 'VERT', '0', [
  R('', B('autoVertical', False, 'Keep verticals straight')), R('Amount', FS('verticalAmount', 1, 0, 1, .05)), R('Shift Up %', FS('shiftY', 0, -500, 500, 1)), R('Shift Right %', FS('shiftX', 0, -500, 500, 1)), BTN('LEVEL', 'Level the Camera')], '&camProc'),
 ('Focus and Blur (DOF)', 'DOF', '0', [
  R('', B('dof', False, 'Depth of field')), R('Focus On', L('focusMode', 0, 'Target', 'Distance', 'Object')), R('Distance', W('focusDist', 1000, .001)), R('Object', N('focusNode')), BTN('PICK', 'Click Focus in View'),
  R('Blur By', L('blurMode', 1, 'f-stop (real lens)', 'Blur size')), R('Blur Size %', FS('blurSize', 2, 0, 100, .1)), R('Blur x', FS('blurMul', 1, 0, 1000, .1)), TXT('Blur size: how wide a far light spreads, as % of the picture width.', 26),
  R('Blades', I('blades', 0, 0, 20)), R('Blade Rot. °', FS('bladeRot', 0, -360, 360, 1)), BTN('RANGE', '')], '&camProc'),
 ('Exposure', 'EXPO', '0', [R('', B('useExposure', True, 'Use these values')), R('ISO', FS('iso', 100, 1, 1e6, 10)), R('f-stop', FS('fstop', 8, .1, 1000, .1)), R('Shutter 1/s', FS('shutter', 60, .0001, 1e6, 1)), R('EV Offset', FS('ev', 0, -20, 20, .1))], '&camProc'),
 ('Clipping', 'CLIP', CL, [R('', B('clip', False, 'Cut near and far')), R('Near', W('nearClip', 1)), R('Far', W('farClip', 100000))], 'nullptr')])
scat = build('CT', {'PB': 0, 'T': 1, 'M': 90}, 108, [
 ('BlackBoxScatter', 'MAIN', '0', [R('', B('enabled', True, 'On')), BTN('INFO', ''), TXT('1. Surfaces to cover'), ('list', NT('surfaces'), 'Pick', 'Remove', 'scatAcc'), BTN('SURFLIST', 'Choose from List...'),
  TXT('2. Objects to scatter'), ('list', NT('sources'), 'Pick', 'Remove', 'scatAcc'), BTN('SRCLIST', 'Choose from List...'), SPIN('SRCAMT', 'Selected Amount'), TXT('Pick a line in the list, then set its amount. The list shows the shares in %.', 18), R('Mix', S('ratios')), TXT('Amounts in list order, for example 5, 2, 1. Blank: equal.', 18),
  AT(200), R('', B('emptyOn', False, 'Add an empty slot')), R('Empty Amount', FS('emptyAmount', 1, 0, 1e6, .1)), TXT('Leaves places empty. With Groups on they gather into bare patches.', 18), AT(None)], '&scatProc'),
 ('Fur and Grass', 'FUR', '0', [R('', B('furOn', False, 'Make strands here')), TXT('Works while the list of objects to scatter is empty. A few strand shapes are made and scattered like objects.', 26),
  R('Length', W('furLength', 50, .0001)), R('Thickness', W('furThick', 2, .00001)), R('Taper', FS('furTaper', .8, 0, 1, .05)), R('Gravity', FS('furGravity', 1, -10, 10, .1)), R('Lean', FS('furLean', .2, 0, 2, .05)), R('Curl °', FS('furCurl', 0, -1440, 1440, 10)),
  R('Length Var %', FS('furLenVar', 20, 0, 100, 5)), R('Thick Var %', FS('furThickVar', 20, 0, 100, 5)), R('Gravity Var %', FS('furGravVar', 20, 0, 100, 5)),
  R('Segments', I('furKnots', 6, 1, 32)), R('Strand', L('furSides', 0, 'Flat blade', 'Round, 3 sides', 'Round, 4 sides', 'Round, 6 sides')), R('Shapes', I('furShapes', 12, 1, 64)), TXT('Shapes: how many different strands are made.', 18),
  R('Material', M('furMtl')), BTN('FUREDIT', 'Show in Material Editor'), TXT('No material: the color of this object. Set Follow Slope to 1 and Slope Max to 180 for fur all around an object.', 34)], '&scatProc', 210),
 ('Amount and Pattern', 'AMOUNT', '0', [PIC('PATPIC', 50), R('Pattern', L('pattern', 0, 'Random', 'Rows', 'Placed', 'Grid', 'Staggered', 'Zigzag', 'Hexagons', 'Honeycomb', 'Irregular', 'Clumps', 'Rings', 'Spiral', 'Waves', 'Along splines')), BTN('PATPICK', 'Choose by Picture...'), TXT('Placed: the saved places of a converted Forest Pack or Chaos Scatter object.', 18), R('Amount By', L('countMode', 0, 'Total number', 'Per square meter')), R('Number', I('count', 500, 0, 5000000)), R('Per m²', FS('density', 1, 0, 1e6, .1)),
  R('Gap X', W('rowX', 100, .001)), R('Gap Y', W('rowY', 100, .001)), R('Angle °', FS('rowAngle', 0, -360, 360, 1)), R('Row Shift', FS('rowShift', 0)), R('Scatter %', FS('rowJitter', 0, 0, 100, 1)),
  AT(150), R('Pattern Shape', FS('patShape', 1, 0, 4, .05)), TXT('Shape: the height of zigzags and waves, how uneven Irregular is, the size of clumps.', 26), AT(None),
  R('', B('noOverlap', False, 'No overlapping')), R('Spacing x', FS('spacing', 1, .01, 100, .05)), AT(151), R('Overlap %', FS('overlap', 0, 0, 100, 5)), TXT('How far two objects may reach into each other. 0: they never touch.', 18), AT(None), R('Limit', I('maxCount', 1000000, 1, 10000000)), R('Seed', I('seed', 1, 0, 999999)), BTN('SEED', 'New Arrangement')], '&scatProc'),
 ('Along Splines', 'PATH', '0', [TXT('For the pattern Along splines: objects in a line on these splines.', 18), ('list', NT('paths'), 'Pick', 'Remove', 'scatAcc', 'p_sclassID, SHAPE_CLASS_ID, '), BTN('PATHLIST', 'Choose from List...'),
  R('Spacing', W('pathStep', 100, .001)), R('Side Offset', W('pathOffset', 0, -1e9)), R('Side Spread', W('pathSpread', 0)), R('Direction', L('pathDir', 0, 'Follow the spline', 'Keep as it is', 'Turn as in Variation')), R('', B('pathSnap', True, 'Drop onto the surfaces'))], '&scatProc', 160),
 ('Groups', 'GROUP', '0', [R('', B('groupOn', False, 'Group by object')), TXT('Each object gathers in irregular patches.', 10), R('Group Size', W('groupSize', 300, .001)), R('Uneven Edge', FS('groupEdge', .6, 0, 1, .05)), R('Blend', FS('groupMix', .1, 0, 1, .05)), R('Empty %', FS('groupEmpty', 0, 0, 95, 5)),
  AT(180), R('Group Shape', L('groupShape', 0, 'Patches', 'Clouds', 'Stripes')), R('Noise Size', W('groupNoise', 0)), TXT('Size of the bumps on the border. 0: same as Group Size.', 18), R('Soft Border', W('groupSoft', 0)), TXT('Neighbors mix inside this distance from the border.', 18), R('Stripe °', FS('groupAngle', 0, -360, 360, 5)), AT(None)], '&scatProc', 110),
 ('Cutting', 'CUT', '0', [R('', B('cutEdge', False, 'Cut at the surface edge')), TXT('Cuts off the parts that stick out past the border of the surface or spline.', 26), R('', B('cutAreas', False, 'Cut at the areas in Where')), TXT('Cuts at the closed splines and objects of Where too.', 18)], '&scatProc', 120),
 ('Variation', 'VARY', '0', [R('Size Min', FS('sizeMin', .8, .001, 1000, .05)), R('Size Max', FS('sizeMax', 1.2, .001, 1000, .05)), R('Turn ° ±', FS('turn', 180, 0, 180, 5)), AT(190), R('Turn By', L('turnMode', 0, 'Any angle', 'Steps', 'Listed angles')), R('Step °', FS('turnStep', 90, .01, 360, 5)), R('Angles °', S('turnList', '0, 90, 180, 270')), AT(None), R('Tilt ° ±', FS('tilt', 0, 0, 180, 1)), R('Follow Slope', FS('align', 0, 0, 1, .1)),
  R('Base', L('base', 0, 'Bottom center', 'Pivot')), R('Raise', W('raise', 0, -1e9)),
  AT(130), R('Stretch Min', FS('tallMin', 1, .001, 1000, .05)), R('Stretch Max', FS('tallMax', 1, .001, 1000, .05)), TXT('Stretch changes the height only.', 9), R('Sizes', S('sizes')), TXT('A size for each object in list order, for example 1, 2, 0.5. Empty: 1.', 18), AT(None)], 'nullptr'),
 ('Where', 'WHERE', '0', [R('Slope Max °', FS('slopeMax', 80, 0, 180, 1)), R('Slope Min °', FS('slopeMin', 0, 0, 180, 1)), AT(140), R('', B('levelOn', False, 'Limit the height')), R('Lowest', W('levelMin', 0, -1e9)), R('Highest', W('levelMax', 1000, -1e9)), AT(None),
  R('Density Map', T('densityMap')), TXT('White: many, black: none. Map channel 1.', 18),
  TXT('Only inside these splines or objects'), ('list', NT('areas'), 'Pick', 'Remove', 'scatAcc'), TXT('Keep away from these splines or objects', 18), ('list', NT('avoid'), 'Pick', 'Remove', 'scatAcc'), R('Margin', W('margin', 0))], 'nullptr'),
 ('Near the Edges', 'EDGE', '0', [R('', B('edgeOn', False, 'Change near the edges')), R('Edges Of', L('edgeFrom', 0, 'Surface and areas', 'Surface only', 'Areas only')), R('Distance', W('edgeDist', 200, .001)), R('Size x', FS('edgeSize', 1, 0, 100, .05)), R('Amount %', FS('edgeAmount', 100, 0, 1000, 5)),
  TXT('Size and amount right at the edge. Both return to normal at the distance.', 26)], 'nullptr', 170),
 ('Viewport and Objects', 'SHOW', '0', [R('Show As', L('display', 1, 'Nothing', 'Boxes', 'Crosses', 'Full')), R('Show Max', I('showMax', 2000, 0, 200000)), TXT('Full: the real shapes. Lower Show Max if the view gets slow.', 18), BTN('BAKE', 'Make Real Objects')], '&scatProc')])
import io, os
here = os.path.dirname(os.path.abspath(__file__))
with io.open(os.path.join(here, 'ui_gen.h'), 'w', encoding='utf-8-sig', newline='\n') as o:
    o.write('// gen.py가 만든 파일. 직접 고치지 말 것\n#pragma once\n' + '\n'.join(f'#define {a} {b}' for a, b in ids) + '\n' + '\n'.join([mtl, ao, dirt, cc, uvr, tile, noise, grad, smoke, mixmap, multi, bmp, light, sun, helper, clip, rend, proxy, cam, scat, decal, sw, mt]) + '\n')
with io.open(os.path.join(here, 'SkyGI.rc'), 'w', encoding='utf-8', newline='\r\n') as o:
    o.write('#pragma code_page(65001)\n#include <windows.h>\nLANGUAGE LANG_ENGLISH, SUBLANG_ENGLISH_US\n')
    import re; ver = re.search(r'#define BBR_VERSION "(\d+\.\d+\.\d+)"', io.open(os.path.join(here, '..', 'core', 'version.h'), encoding='utf-8-sig').read()).group(1); vc = ver.replace('.', ',')   # 버전은 core/version.h 한 곳에서 정한다(tools/ver.py)
    o.write(f'1 VERSIONINFO FILEVERSION {vc},0 PRODUCTVERSION {vc},0 BEGIN BLOCK "StringFileInfo" BEGIN BLOCK "040904B0" BEGIN VALUE "FileDescription","BLACK BOX RENDER Renderer for 3ds Max" VALUE "ProductName","BLACK BOX RENDER" VALUE "FileVersion","{ver}" END END BLOCK "VarFileInfo" BEGIN VALUE "Translation",0x0409,1200 END END\n')
    for i, w, h, c, t in dlgs: o.write(f'{i} DIALOGEX 0,0,{w},{h}\nSTYLE DS_SETFONT | WS_CHILD | WS_VISIBLE\nFONT 8,"MS Sans Serif",0,0,1\nBEGIN\n  CONTROL "{q(t)}",65000,"Static",SS_LEFT | NOT WS_VISIBLE,0,0,1,1\n  ' + '\n  '.join(c) + '\nEND\n')
    o.write('STRINGTABLE\nBEGIN\n' + '\n'.join(f'  {i} "{q(s)}"' for s, i in strs.items()) + '\nEND\n')
print('generated: dialogs', len(dlgs), 'strings', len(strs))
if os.environ.get('GEN_NOTES'): print('\n'.join(notes))   # 글에 맞춰 넓히거나 높인 칸
print('fitted', len(notes), 'still short', sum('still short' in n for n in notes))
