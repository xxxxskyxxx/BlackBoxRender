# 화면에 나오는 한글 문구를 뽑거나(list) 번역표로 바꾼다(apply). 주석은 건드리지 않는다
import sys, re, glob, json, os
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
F = [f for p in ('app/*.cpp', 'core/*.cpp', 'core/*.h', 'core/*.inl', 'core/*.cu', 'max/*.cpp', 'max/*.h', 'max/gen.py', 'installer/Setup.cs', 'installer/SkyGI.mcr', 'app/app.rc') for f in glob.glob(os.path.join(R, p))]
F = [f for f in F if os.path.basename(f) not in ('ui_gen.h', 'SkyGI.rc', 'probe.cpp')]
H = re.compile('[가-힣ㄱ-ㅎㅏ-ㅣ]')
def scan(s, kind):  # (시작, 끝) 문자열 본문 위치
    out = []; i = 0; n = len(s); line = {'cpp': '//', 'cs': '//', 'py': '#', 'mcr': '--'}[kind]
    while i < n:
        if s.startswith(line, i): i = s.find('\n', i); i = n if i < 0 else i; continue
        if kind in ('cpp', 'cs') and s.startswith('/*', i): i = s.find('*/', i) + 2; continue
        c = s[i]
        if c == '"' or (c == "'" and kind != 'mcr'):
            verb = kind == 'cs' and c == '"' and s[i - 1] == '@'; j = i + 1
            while j < n and s[j] != c:
                j += 2 if s[j] == '\\' and not verb else 1
            out.append((i + 1, j)); i = j + 1; continue
        i += 1
    return out
def kind(f): return {'.py': 'py', '.cs': 'cs', '.mcr': 'mcr'}.get(os.path.splitext(f)[1], 'cpp')
def read(f): b = open(f, 'rb').read(); return b.startswith(b'\xef\xbb\xbf'), b.decode('utf-8-sig')
if sys.argv[1] == 'list':
    seen = {}
    for f in F:
        _, s = read(f)
        for a, b in scan(s, kind(f)):
            if H.search(s[a:b]): seen.setdefault(s[a:b], os.path.basename(f))
    for k, v in seen.items(): print(v + '\t' + k)
    print(len(seen), file=sys.stderr)
else:
    T = {}
    for l in open(sys.argv[2], encoding='utf-8-sig'):
        l = l.rstrip('\r\n')
        if '\t' in l: k, v = l.split('\t', 1); T[k] = v + ' ' if k.endswith(' ') and not v.endswith(' ') else v
    left = set(); n = 0
    for f in F:
        bom, s = read(f); o = s
        for a, b in reversed(scan(s, kind(f))):
            t = s[a:b]
            if not H.search(t): continue
            t = os.path.basename(f) + "|" + t if os.path.basename(f) + "|" + t in T else t
            if t in T: s = s[:a] + T[t] + s[b:]; n += 1
            else: left.add(os.path.basename(f) + '\t' + t)
        if s != o: open(f, 'wb').write((b'\xef\xbb\xbf' if bom else b'') + s.encode('utf-8'))
    print('changed', n, 'left', len(left)); print('\n'.join(sorted(left)))
