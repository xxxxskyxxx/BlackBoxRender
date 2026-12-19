# 그림 여러 장을 위아래로 붙인다: python tools/vs.py 결과 a b ...
import sys; from PIL import Image
D='E:/SkyGI/build/test/cv/'; L=[Image.open(D+n+'.png').convert('RGB') for n in sys.argv[2:]]
o=Image.new('RGB',(max(i.width for i in L),sum(i.height for i in L))); y=0
for i in L: o.paste(i,(0,y)); y+=i.height
o.save(D+sys.argv[1]+'.png')
