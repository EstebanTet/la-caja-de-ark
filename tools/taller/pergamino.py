"""Tears the edges of a picture of parchment: pergamino.py <picture> <to.webp>"""
import sys
import numpy as np
from PIL import Image

W, H = 900, 1100
rnd = np.random.default_rng(1995)


def noise(cells_x, cells_y):
    n = Image.fromarray(rnd.random((cells_y + 1, cells_x + 1)).astype('float32'))
    return np.asarray(n.resize((W, H), Image.BICUBIC)) - .5


c = np.asarray(Image.open(sys.argv[1]).convert('RGB').resize((W, H), Image.LANCZOS)).astype(float)
y, x = np.mgrid[0:H, 0:W]
edge = np.minimum.reduce([x, W - 1 - x, y, H - 1 - y]) - 13 + noise(14, 17) * 15 + noise(75, 90) * 9
c = c * (1 - np.exp(-np.clip(edge, 0, None) / 9)[..., None] * np.array([.38, .5, .62]))
alpha = np.clip(edge / 2.5 + .5, 0, 1) * 255
Image.fromarray(np.dstack([np.clip(c, 0, 255), alpha]).astype('uint8'), 'RGBA').save(sys.argv[2], quality=88, method=6)
