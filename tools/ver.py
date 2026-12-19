# 버전을 한 곳(core/version.h)에서 정하고 나머지 파일을 맞춘다
# 실행: python tools/ver.py          지금 버전과, 어긋난 파일이 있으면 알려 준다
#       python tools/ver.py 0.2.0    모든 파일을 0.2.0으로 고친다. 그다음 build.ps1 -Core → tools/bmall.ps1 → build_setup.ps1
import os, re, sys
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
V = r'(\d+\.\d+\.\d+)'; C = r'(\d+,\d+,\d+)'
# (파일, 정규식, 쉼표 표기인가). 정규식의 1번 묶음이 버전이다
spots = [('core/version.h', r'#define BBR_VERSION "' + V + '"', 0), ('app/app.rc', r'FILEVERSION ' + C + r',0', 1), ('app/app.rc', r'PRODUCTVERSION ' + C + r',0', 1), ('app/app.rc', r'"FileVersion", "' + V + '"', 0), ('app/app.rc', r'"ProductVersion", "' + V + '"', 0),
         ('max/SkyGI.rc', r'FILEVERSION ' + C + r',0', 1), ('max/SkyGI.rc', r'PRODUCTVERSION ' + C + r',0', 1), ('max/SkyGI.rc', r'"FileVersion", ?"' + V, 0),
         ('installer/PackageContents.xml', r'AppVersion="' + V + '"', 0), ('installer/PackageContents.xml', r'FriendlyVersion="' + V + '"', 0), ('installer/PackageContents.xml', r' Version="' + V + '"', 0),
         ('installer/Setup.cs', r'AssemblyVersion\("' + V + r'\.0"\)', 0), ('installer/Setup.cs', r'AssemblyFileVersion\("' + V + r'\.0"\)', 0), ('installer/Setup.cs', r'"DisplayVersion", "' + V + '"', 0)]
new = sys.argv[1] if len(sys.argv) > 1 else None
if new and not re.fullmatch(V, new): sys.exit('버전은 0.2.0처럼 숫자 셋으로 적습니다')
cur = re.search(spots[0][1], open(os.path.join(root, spots[0][0]), encoding='utf-8-sig').read()).group(1); want = new or cur; bad = 0; files = {}
for f, rx, comma in spots:
    if f not in files: files[f] = open(os.path.join(root, f), 'rb').read().decode('utf-8-sig' if open(os.path.join(root, f), 'rb').read(3) == b'\xef\xbb\xbf' else 'utf-8')
    w = want.replace('.', ',') if comma else want; n = 0
    def sub(m):
        global n, bad
        n += 1
        if m.group(1) == w: return m.group(0)
        if not new: bad += 1; print('어긋남:', f, m.group(0))
        return m.group(0)[:m.start(1) - m.start(0)] + w + m.group(0)[m.end(1) - m.start(0):]
    files[f + '\0'] = files.get(f + '\0', files[f]); files[f + '\0'] = re.sub(rx, sub, files[f + '\0'])
    if not n: bad += 1; print('찾지 못함:', f, rx)
if new:
    for f in [k for k in files if not k.endswith('\0')]:
        raw = open(os.path.join(root, f), 'rb').read(); bom = raw[:3] == b'\xef\xbb\xbf'; t = files[f + '\0']
        if t != files[f]: open(os.path.join(root, f), 'wb').write((b'\xef\xbb\xbf' if bom else b'') + t.encode('utf-8')); print('고침:', f)
    print('버전', cur, '→', new)
else: print('버전', cur, '| 어긋남', bad); sys.exit(1 if bad else 0)
