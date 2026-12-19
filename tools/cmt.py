# 한 줄 주석 뒤에 묻힌 코드를 찾는다. 있으면 빌드를 멈춘다
import glob,re,sys,os
os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)),'..')); bad=0
for f in sorted(sum((glob.glob(p) for p in ('max/*.cpp','max/*.h','app/*.cpp','core/*.cpp','core/*.cu','core/sg_*.h')),[])):
    for n,l in enumerate(open(f,encoding='utf-8-sig',errors='replace'),1):
        s=re.sub(r'L?"(\\\\.|[^"\\\\])*"','""',l.rstrip()); i=s.find('//')
        if i>=0 and re.search(r'(;\s*$|return |\bif \(|\)\s*\{)',s[i+2:]): bad+=1; print('COMMENTED_CODE',f,n,s[i:i+160])
sys.exit(1 if bad else 0)
