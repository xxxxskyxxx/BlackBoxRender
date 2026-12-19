# PNG/PSD의 색 표시를 읽고, 두 그림의 화소 차이를 잰다
import sys
from PIL import Image, ImageChops, ImageStat, ImageCms
import io
for p in sys.argv[1:]:
    im = Image.open(p); i = im.info; s = ''
    if i.get('icc_profile'): s = 'icc ' + ImageCms.getProfileDescription(ImageCms.ImageCmsProfile(io.BytesIO(i['icc_profile']))).strip()
    print(p, im.size, im.mode, 'srgb', i.get('srgb'), 'gamma', i.get('gamma'), s)
a = [Image.open(p).convert('RGB') for p in sys.argv[1:3]]
if len(a) == 2 and a[0].size == a[1].size:
    d = ImageChops.difference(*a); print('max diff', [e[1] for e in d.getextrema()], 'mean', [round(x, 3) for x in ImageStat.Stat(d).mean])
