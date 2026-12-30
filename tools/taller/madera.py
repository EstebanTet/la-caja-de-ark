"""Paints a board of old wood out of noise, with nothing that repeats: madera.py <to.webp>"""
import sys
import numpy as np
from PIL import Image

W, H = 1600, 900
rnd = np.random.default_rng(1995)


def noise(cells_x, cells_y):
    n = Image.fromarray(rnd.random((cells_y + 1, cells_x + 1)).astype('float32'))
    return np.asarray(n.resize((W, H), Image.BICUBIC)) - .5


y, x = np.mgrid[0:H, 0:W].astype(float)
# The rings of the tree cut along: long waves, that close around a few knots.
v = y / 15 + noise(5, 7) * 9 + noise(14, 20) * 1.6
for _ in range(5):
    kx, ky, r = rnd.uniform(0, W), rnd.uniform(0, H), rnd.uniform(30, 60)
    v += 5 * np.exp(-(((x - kx) / (r * 2.6)) ** 2 + ((y - ky) / r) ** 2)) * np.sign(y - ky + 1e-6)
v = np.asarray(Image.fromarray(v.astype('float32')).resize((W // 4, H // 4), Image.BILINEAR).resize((W, H), Image.BICUBIC))
ring = (v % 1)
ring = np.where(ring < .82, ring / .82, (1 - ring) / .18)  # it darkens slowly and clears at once
fibre = noise(30, 900) * .5 + noise(80, 450) * .35 + noise(8, 200) * .4
light = .5 + noise(6, 5) * .22 + fibre * .42 - ring * .17
light = np.clip(light + .06, 0, 1)[..., None]
dark, mid, high = (np.array(c, float) for c in ((92, 50, 22), (166, 102, 48), (214, 150, 82)))
c = np.where(light < .5, dark + (mid - dark) * light * 2, mid + (high - mid) * (light - .5) * 2)
pores = (rnd.random((H, W)) > .9985).astype('float32')
pores = np.asarray(Image.fromarray(pores).resize((W // 9, H), Image.BOX).resize((W, H), Image.BILINEAR))
c = c * .84 * (1 - np.clip(pores * 2.2, 0, .35)[..., None])
Image.fromarray(np.clip(c, 0, 255).astype('uint8')).save(sys.argv[1], quality=85, method=6)
