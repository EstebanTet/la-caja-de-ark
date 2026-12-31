"""The things of the Box, cut out one by one: iconos.py <sheet> <columns> <order.json> <folder>

The sheet is on magenta; <order.json>: the number in the game of each cell. Leaves "<number>.webp", all square and
of one size, so that the small ones stay small."""
import json
import os
import sys

import numpy as np
from PIL import Image, ImageFilter

SIZE = 160


def main():
    sheet, columns, order, to = Image.open(sys.argv[1]).convert('RGB'), int(sys.argv[2]), json.load(open(sys.argv[3])), sys.argv[4]
    rows = -(-len(order) // columns)
    a = np.asarray(sheet).astype(float)
    r, g, b = a[..., 0], a[..., 1], a[..., 2]
    over = np.minimum(r, b) - g
    # The violet things have some magenta of their own: only what touches the background is mixed with it.
    behind = Image.fromarray(((over > 200) * 255).astype('uint8')).filter(ImageFilter.MinFilter(3)).filter(ImageFilter.MaxFilter(3))
    near = np.asarray(behind.filter(ImageFilter.MaxFilter(7))) > 0
    alpha = np.where(near, np.clip((1 - over / 238 - .08) / .8, 0, 1), 1)
    m = np.maximum(alpha, .2)[..., None]
    c = np.where((near & (alpha < 1))[..., None], np.clip((a - (1 - alpha[..., None]) * np.array([255., 0, 255])) / m, 0, 255), a)
    left = np.clip(np.minimum(c[..., 0], c[..., 2]) - c[..., 1], 0, 255) * near * (alpha < 1)
    c[..., 0] -= left
    c[..., 2] -= left
    whole = Image.fromarray(np.dstack([c, alpha * 255]).astype('uint8'), 'RGBA')
    solid = Image.fromarray(((alpha > .4) * 255).astype('uint8'))
    w, h = sheet.width / columns, sheet.height / rows
    parts = []
    for i, number in enumerate(order):
        x, y = i % columns * w, i // columns * h
        cell = tuple(round(v) for v in (x, y, x + w, y + h))
        box = solid.crop(cell).getbbox()
        parts.append((number, whole.crop(cell).crop(box)))
        if box[0] < 3 or box[1] < 3 or box[2] > w - 3 or box[3] > h - 3:
            print('touches the edge:', i + 1)
    most = max(max(p.size) for _, p in parts)
    for number, p in parts:
        out = Image.new('RGBA', (most, most))
        out.paste(p, ((most - p.width) // 2, (most - p.height) // 2))
        out.convert('RGBa').resize((SIZE, SIZE), Image.LANCZOS).convert('RGBA').save(os.path.join(to, f'{number}.webp'), quality=88, method=6)
    print(len(parts), 'things, of', most)


main()
