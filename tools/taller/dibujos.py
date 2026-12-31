"""The drawings of the museum, cut out one by one: dibujos.py <enlarged> <order.json> <folder>

<enlarged>: "<sheet>-<cell>.png", four times as large; sheet 0 is on magenta and sheet 1 on green.
<order.json>: for each sheet, [name, set of the museum] of each cell. Leaves "<set>.webp"."""
import json
import os
import sys
from multiprocessing import Pool

import numpy as np
from PIL import Image, ImageFilter

TALL, WIDE = 640, 720


def cut(path, magenta):
    whole = Image.open(path).convert('RGB')
    k = min(1, 1000 / max(whole.size))
    whole = whole.resize((round(whole.width * k), round(whole.height * k)), Image.LANCZOS)
    a = np.asarray(whole).astype(float).copy()
    back = np.array([255, 0, 255] if magenta else [0, 255, 0], float)
    # Past the edge of the sheet there is black.
    for lines in (a, a[::-1], a.swapaxes(0, 1), a.swapaxes(0, 1)[::-1]):
        for i in range(40):
            if (lines[i].max(-1) < 60).mean() > .85:
                lines[:i + 4] = back
    if not magenta:  # what is left of the background between a hair and the next: nobody on this sheet is of that green
        a[..., 1] = np.where(a[..., 1] - np.maximum(a[..., 0], a[..., 2]) > 150, a[..., 1], np.minimum(a[..., 1], np.maximum(a[..., 0], a[..., 2]) + 12))
    r, g, b = a[..., 0], a[..., 1], a[..., 2]
    over = np.minimum(r, b) - g if magenta else g - np.maximum(r, b)
    behind = Image.fromarray(((over > 170) * 255).astype('uint8'))
    # A lone point of that colour inside the drawing is of the drawing.
    behind = behind.filter(ImageFilter.MinFilter(5)).filter(ImageFilter.MaxFilter(5))
    near = np.asarray(behind.filter(ImageFilter.MaxFilter(9))) > 0
    sure = np.asarray(behind) > 0
    alpha = np.clip((1 - np.clip(over, 0, 255) / 235 - .1) / .8, 0, 1)
    alpha = np.where(sure, np.minimum(alpha, np.clip((200 - over) / 60, 0, 1)), np.where(near, alpha, 1))
    m = np.maximum(alpha, .15)[..., None]
    c = np.where((near & (alpha < 1))[..., None], np.clip((a - (1 - alpha[..., None]) * back) / m, 0, 255), a)
    # What is left of that colour around the edge.
    left = np.clip(np.minimum(c[..., 0], c[..., 2]) - c[..., 1] if magenta else c[..., 1] - np.maximum(c[..., 0], c[..., 2]), 0, 255) * near
    if magenta:
        c[..., 0] -= left
        c[..., 2] -= left
    else:
        c[..., 1] -= left
    p = Image.fromarray(np.dstack([c, alpha * 255]).astype('uint8'), 'RGBA')
    p = p.crop(Image.fromarray(((alpha > .15) * 255).astype('uint8')).filter(ImageFilter.MinFilter(3)).getbbox())
    k = min(1, TALL / p.height, WIDE / p.width)
    return p.convert('RGBa').resize((round(p.width * k), round(p.height * k)), Image.LANCZOS).convert('RGBA')


def one(path, magenta, to):
    cut(path, magenta).save(to, quality=84, method=6)


if __name__ == '__main__':
    source, order, to = sys.argv[1:4]
    all_of = [(os.path.join(source, f'{sheet}-{i:02}.png'), sheet == 0, os.path.join(to, f'{number}.webp'))
              for sheet, cells in enumerate(json.load(open(order))) for i, (name, number) in enumerate(cells)]
    with Pool() as pool:
        pool.starmap(one, all_of)
