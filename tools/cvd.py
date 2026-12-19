# 두 그림의 평균 차이: python tools/cvd.py a b
import sys,numpy as np
from PIL import Image
D='E:/SkyGI/build/test/cv/'
for i in range(1,len(sys.argv)-1,2):
    a,b=[np.asarray(Image.open(D+n+'.png').convert('RGB')).astype(float) for n in sys.argv[i:i+2]]
    d=np.abs(a-b);print(sys.argv[i],sys.argv[i+1],'mean %.2f'%d.mean(),'>20: %.2f%%'%((d.max(2)>20).mean()*100),'avg %.1f %.1f'%(a.mean(),b.mean()))
    Image.fromarray(np.hstack([a,b,np.clip(d*4,0,255)]).astype('uint8')).resize((1500,312)).save(D+sys.argv[i+1]+'_d.png')
