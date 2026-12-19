# 스크립트(SMART_AIRender2.ms)의 프롬프트 문구를 app/ai_text.h로 옮긴다
import re,sys
s=open(sys.argv[1],encoding='utf-8-sig').read()
o=['// tools/aitext.py가 SMART_AIRender2.ms에서 만든 파일. 직접 고치지 않는다','#pragma once']
S=r'"(?:[^"\\]|\\.)*"'
def one(n):
    m=re.search(r'global SAIR_%s\s*=\s*(%s)'%(n,S),s); assert m,n; return m[1]
def arr(n):
    m=re.search(r'global SAIR_%s\s*=\s*#\('%n,s); i=m.end(); out=[];
    while True:
        m=re.compile(r'\s*((?:SAIR_GENERIC\s*\+\s*)?%s|SAIR_GENERIC)\s*(,|\))'%S).match(s,i); assert m,(n,s[i:i+80])
        out.append(m[1].replace('SAIR_GENERIC','AT_GENERIC').replace('+','',1) if m[1].startswith('SAIR') else m[1]); i=m.end()
        if m[2]==')': return out
lit=lambda x: x
for n in 'GENERIC VEG ARCHDET LOCK RENDERNOTE ANALYZE VIDEO EDITMARK EDITLOCK MARKVID MARKNOTE MASKNOTE T_UP T_LAYERS T_CUT T_DEPTH T_NORMAL T_INST T_SVG'.split(): o.append('#define AT_%s %s'%(n,one(n)))
for n in 'PRESETS ROLES ROLE_HOW ROLE_TO RATIOS GMODELS GNAMES VEO VEON HFI HFN HFV HFVN MT_KO MT_EN MT_TX MW_KO MW_EN MW_TX MM_KO MM_EN MM_TX COLORS_KO COLORS_EN COLORS_TX TGT_KO TGT_EN TASKS_KO TASKS_EN'.split():
    a=arr(n); o.append('static const char* const AT_%s[] = {%s};'%(n,',\n  '.join(a)))
open(sys.argv[2],'w',encoding='utf-8-sig').write('\n'.join(o)+'\n'); print(len(o))
