"""Las parejas de las que aprende la red: cada recorte del juego y el mismo, cuatro veces mayor.

    python3 maestro.py <carpeta>

En la carpeta, sacados de la propia ROM (no van en el repositorio): fondos/*.png y figuras/*.png (estas con transparencia).
Deja al lado de cada uno otro acabado en -4.png. Hace falta anime6.onnx, que es RealESRGAN_x4plus_anime_6B (BSD-3)
pasado a ONNX con entrada «x», en la misma carpeta. Tarda: unos segundos por recorte.
"""
import glob
import os
import sys

import numpy as np
import onnxruntime
from PIL import Image, ImageFilter

DIR = sys.argv[1]
NET = onnxruntime.InferenceSession(os.path.join(DIR, 'anime6.onnx'))


def net(im):
    a = np.asarray(im.convert('RGB'), np.float32).transpose(2, 0, 1)[None] / 255
    a = np.pad(a, ((0, 0), (0, 0), (8, 8), (8, 8)), mode='edge')
    y = NET.run(None, {'x': a})[0][0].transpose(1, 2, 0)[32:-32, 32:-32]
    return Image.fromarray((y.clip(0, 1) * 255 + .5).astype(np.uint8))


def scale2x(a):
    p = np.pad(a, 1, mode='edge')
    P, A, D, C, B = p[1:-1, 1:-1], p[:-2, 1:-1], p[2:, 1:-1], p[1:-1, :-2], p[1:-1, 2:]
    o = np.repeat(np.repeat(P, 2, 0), 2, 1)
    o[0::2, 0::2] = np.where((C == A) & (C != D) & (A != B), A, P)
    o[0::2, 1::2] = np.where((A == B) & (A != C) & (B != D), B, P)
    o[1::2, 0::2] = np.where((D == C) & (D != B) & (C != A), C, P)
    o[1::2, 1::2] = np.where((B == D) & (B != A) & (D != C), D, P)
    return o


def four(im):
    a = np.array(im.convert('RGBA'))
    a[a[..., 3] == 0] = 0
    v = scale2x(scale2x(a.view(np.uint32)[..., 0].copy()))
    return Image.fromarray(v.view(np.uint8).reshape(v.shape + (4,)).copy())


def ground(im):
    small = four(im).convert('RGB').resize((im.width * 2, im.height * 2), Image.BOX)
    return net(small).resize((im.width * 4, im.height * 4), Image.LANCZOS)


def spread(im, n=6):
    """Los colores del borde hacia fuera, para que la red no vea un fondo."""
    a = np.array(im.convert('RGBA')).astype(np.float32)
    m = a[..., 3] > 0
    for _ in range(n):
        s, k = np.zeros_like(a[..., :3]), np.zeros(m.shape)
        for way in ((0, 1), (1, 0), (0, -1), (-1, 0)):
            on = np.roll(m, way, (0, 1))
            s += np.roll(a[..., :3], way, (0, 1)) * on[..., None]
            k += on
        new = ~m & (k > 0)
        a[new, :3] = (s / np.maximum(k, 1)[..., None])[new]
        m = m | new
    return Image.fromarray(a[..., :3].astype(np.uint8))


def near(m):
    p = np.pad(m, 1)
    return p[:-2, 1:-1] | p[2:, 1:-1] | p[1:-1, :-2] | p[1:-1, 2:]


def figure(im, inner=2, rim=3):
    """A ocho veces, el color se come el trazo oscuro por dentro y por fuera; la línea se cierra otra vez, fina; y a cuatro."""
    alpha = im.getchannel('A')
    a = np.asarray(net(four(spread(im)).convert('RGB').resize((im.width * 2, im.height * 2), Image.BOX))).astype(np.float32)
    al = four(Image.merge('RGBA', [alpha] * 3 + [Image.new('L', alpha.size, 255)])).getchannel('R')
    al = al.resize((im.width * 8, im.height * 8), Image.BICUBIC).filter(ImageFilter.GaussianBlur(2.2))
    there = np.asarray(al) > 127
    e = there.copy()
    for _ in range(rim):
        e &= ~near(~e)
    dark = a @ np.array([.3, .59, .11]) < 52
    for _ in range(inner):
        ok, s, k = there & ~dark, np.zeros_like(a), np.zeros(dark.shape)
        for dy in (-1, 0, 1):
            for dx in (-1, 0, 1):
                if dy or dx:
                    on = np.roll(ok, (dy, dx), (0, 1))
                    s += np.roll(a, (dy, dx), (0, 1)) * on[..., None]
                    k += on
        new = dark & there & (k >= 2)
        a[new] = (s / np.maximum(k, 1)[..., None])[new] * .93
        dark &= ~new
    b = Image.fromarray(a.clip(0, 255).astype(np.uint8)).filter(ImageFilter.MedianFilter(3)).filter(ImageFilter.UnsharpMask(1.5, 60, 0))
    b, i = np.asarray(b).astype(np.float32).copy(), e.copy()
    for _ in range(3):
        i &= ~near(~i)
    edge = e & ~i
    b[edge] = b[edge] * .34 + np.array([26, 18, 34]) * .62
    o = Image.fromarray(b.clip(0, 255).astype(np.uint8))
    o.putalpha(Image.fromarray((e * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(.9)))
    return o.resize((im.width * 4, im.height * 4), Image.LANCZOS)


for kind, how in (('fondos', ground), ('figuras', figure)):
    for f in sorted(glob.glob(f'{DIR}/{kind}/*.png')):
        if not f.endswith('-4.png') and not os.path.exists(f[:-4] + '-4.png'):
            how(Image.open(f).convert('RGBA')).save(f[:-4] + '-4.png')
