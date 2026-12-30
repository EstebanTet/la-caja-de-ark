"""Takes the flat green from behind a drawing: recorta.py <drawing> <to.webp> <height> [left top right bottom, in hundredths]"""
import sys
import numpy as np
from PIL import Image

src, to, tall = sys.argv[1], sys.argv[2], int(sys.argv[3])
a = np.asarray(Image.open(src).convert('RGB')).astype(float)
r, g, b = a[..., 0], a[..., 1], a[..., 2]
over = g - np.maximum(r, b)
alpha = np.where(over < 14, 1, np.clip((np.clip(1 - (over - 12) / 190, 0, 1) - .12) / .8, 0, 1))
# At the edges, what the green left in the colour goes away.
c = np.stack([r, np.where(over > 0, np.maximum(r, b), g), b], -1)
c = np.where(alpha[..., None] < 1, np.clip(c / np.maximum(alpha[..., None], .35), 0, 255), c)
p = Image.fromarray(np.dstack([c, alpha * 255]).astype('uint8'), 'RGBA')
if len(sys.argv) > 4:
    x0, y0, x1, y1 = (int(v) / 100 for v in sys.argv[4:8])
    p = p.crop((int(p.width * x0), int(p.height * y0), int(p.width * x1), int(p.height * y1)))
else:
    p = p.crop(Image.fromarray((alpha > .1).astype('uint8') * 255).getbbox())
p = p.convert('RGBa').resize((round(p.width * tall / p.height), tall), Image.LANCZOS).convert('RGBA')
p.save(to, quality=90, method=6)
print(to, p.size)
