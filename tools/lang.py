# core/lang_a.tsv, lang_b.tsv → core/lang_ko.h. 빠진 글과 어긋난 자리를 알려 준다. 실행: python tools/lang.py
import re, glob, os, sys
os.chdir(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SP = re.compile(r'%%|%[-+0-9.]*(?:l|z)*[a-zA-Z]'); T = {}; bad = 0
def spec(s): return [('s' if x[-1] == 's' else 'n') for x in SP.findall(s) if x != '%%']
for f in ('core/lang_a.tsv', 'core/lang_b.tsv'):
    for n, l in enumerate(open(f, encoding='utf-8'), 1):
        l = l.rstrip('\n')
        if not l or l.startswith('#'): continue
        p = l.split('\t')
        if len(p) != 2: print(f, n, '칸이 맞지 않음:', l); bad += 1; continue
        if spec(p[0]) != spec(p[1]): print(f, n, '자리가 다름:', l); bad += 1
        if p[0] in T and T[p[0]] != p[1]: print(f, n, '두 번 나옴:', p[0], '|', T[p[0]], '|', p[1]); bad += 1
        T.setdefault(p[0], p[1])
with open('core/lang_ko.h', 'w', encoding='utf-8-sig', newline='\n') as o:
    o.write('// tools/lang.py가 만든 파일. 직접 고치지 말 것\ninline const E kKo[] = {\n' + ''.join(f'  {{"{a}", "{b}"}},\n' for a, b in T.items()) + '};\n')
pats = []
for k in T:
    if '%' in k: pats.append(re.compile('^' + ''.join('.+' if SP.fullmatch(x) and x != '%%' else ('%' if x == '%%' else re.escape(x).replace('\\ ', ' +')) for x in re.split('(' + SP.pattern + ')', k)) + '$', re.S))
def ok(t):
    t = t.strip(); return not t or t in T or any(p.match(t) for p in pats) or any(k.startswith(t) for k in T if len(t) > 4) or all(ok(x) for x in t.split('\\n')) if '\\n' in t or True else False
def has(t):
    t = t.strip()
    if not t or t in T or any(p.match(t) for p in pats): return True
    if len(t) > 3 and any(t in k for k in T): return True
    return '\\n' in t and all(has(x) for x in t.split('\\n'))
miss = []
rc = open('max/SkyGI.rc', encoding='utf-8').read()
for t in re.findall(r'(?:LTEXT|AUTOCHECKBOX|CONTROL|CAPTION) "((?:[^"]|"")*)"', rc): miss += [('rc', t.replace('""', '"'))]
src = open('max/gen.py', encoding='utf-8-sig').read()
for m in re.finditer(r"L\('\w+', \d+, ([^)]*(?:\([^)]*\)[^)]*)*)\)", src): miss += [('list', x) for x in re.findall(r"'((?:[^'\\]|\\.)*)'", m[1])]
S = re.compile(r'"((?:[^"\\\n]|\\.)*)"')
for f in ['app/main.cpp', 'app/ai.cpp', 'core/engine.cpp', 'core/gpu_backend.cpp', 'core/cpu_backend.cpp', 'core/scene.cpp', 'core/output.cpp'] + sorted(glob.glob('max/*.cpp')):
    if 'probe' in f: continue
    for l in open(f, encoding='utf-8-sig'):
        if l.strip().startswith(('//', '#include')): continue
        miss += [(f, m[1]) for m in S.finditer(l) if re.search(r'[a-z]{2}', m[1]) and (' ' in m[1] or m[1][:1].isupper())]
seen = set()
for f, t in miss:
    if re.search('[a-zA-Z]{2}', t) and not has(t) and t not in seen: seen.add(t); print('없음', f, '|', t[:150])
print('글', len(T), '| 어긋남', bad)
