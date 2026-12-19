# 폴더의 PNG를 이름과 함께 한 장으로: python tools/sheet.py 폴더 결과.jpg [칸너비]
import sys, os, math
from PIL import Image, ImageDraw
d, out = sys.argv[1:3]; w = int(sys.argv[3]) if len(sys.argv) > 3 else 260; f = sorted(x for x in os.listdir(d) if x.endswith('.png'))
ims = [Image.open(os.path.join(d, x)).convert('RGB') for x in f]; h = int(w * ims[0].height / ims[0].width); n = 6; S = Image.new('RGB', (n * w, math.ceil(len(f) / n) * (h + 14))); D = ImageDraw.Draw(S)
for i, (x, im) in enumerate(zip(f, ims)): S.paste(im.resize((w, h)), (i % n * w, i // n * (h + 14) + 14)); D.text((i % n * w + 4, i // n * (h + 14) + 1), x[:-4], fill='white')
S.save(out)
