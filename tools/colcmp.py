# 색 시험 장면: 재질 색, 저장 PNG, PSD, 3ds Max 저장 값을 나란히 적는다
from PIL import Image
I={n:Image.open(p).convert('RGB') for n,p in dict(png='build/test/col/col.png',psd='build/test/col/col.psd',max='build/test/col_max.png').items()}
enc=lambda v:round(255*((12.92*v) if v<=.0031308 else 1.055*v**(1/2.4)-.055)); cs=[(128,)*3,(46,)*3,(204,)*3,(190,50,35),(40,120,60),(30,60,170),(230,180,40),(8,8,8)]
W,H=I['png'].size; s=W/(400*0.4663076)
for i,c in enumerate(cs):
    q=(int(W/2+(i%4*40-60)*s),int(H/2-(20 if i<4 else -20)*s)); print(c,'swatch',tuple(enc(x/255) for x in c),*[(n,im.getpixel(q)) for n,im in I.items()])
