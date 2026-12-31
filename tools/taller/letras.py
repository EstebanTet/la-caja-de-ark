"""De la lámina de letras redibujada a una tipografía de verdad.

  python3 letras.py <lámina redibujada> <salida.ttf>     (hacen falta pillow, numpy, scipy, potracer y fonttools)

La lámina es una cuadrícula de 10 por 10: cada letra del juego, de 16 x 16 puntos, a 11 por punto en un cuadrado de 2048.
Lo que el juego no tiene (mayúsculas con tilde, comillas latinas, rayas...) se compone con trozos de lo que sí.
"""
import sys

import numpy as np
import potrace
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.cu2quPen import Cu2QuPen
from fontTools.pens.ttGlyphPen import TTGlyphPen
from PIL import Image
from scipy import ndimage

SIGNS = ('\0\0ABCDEFGH' 'IJKLMNOPQR' 'STUVWXYZáé' 'íñóºabcdef' 'ghijklmnop' 'qrstuvwxyz' 'úü¿¡?()012' '3456789!,:' '→←↑↓“’°%+—' '/.')
CELL, K, PAD, FINE = 204, 11, 14, 3   # la cuadrícula, y cuánto más grande se sigue el contorno
P = K * FINE                          # un punto del juego
BASE = 13                             # la línea, en puntos desde arriba
UNIT = 62.5                           # un punto, en unidades de la letra
SIDE = .5                             # aire a cada lado, en puntos

sheet = np.asarray(Image.open(sys.argv[1]).convert('L').resize((2048 * FINE,) * 2, Image.LANCZOS)) > 128


def cell(i):
    """Una letra con sitio alrededor: la fila BASE + 6 es su línea."""
    x, y, over = i % 10 * CELL + PAD, i // 10 * CELL + PAD, 14
    out = np.zeros((26 * P, 24 * P), bool)
    y0, x0 = max(0, (y - over) * FINE), max(0, (x - over) * FINE)
    a = sheet[y0:(y - PAD + CELL - 2) * FINE, x0:(x - PAD + CELL - 2) * FINE]
    ty, tx = 6 * P + y0 - y * FINE, 4 * P + x0 - x * FINE
    out[ty:ty + a.shape[0], tx:tx + a.shape[1]] = a
    lab, n = ndimage.label(out)   # motas del JPEG
    for k in range(1, n + 1):
        if (lab == k).sum() < P * P * .3: out[lab == k] = False
    return out


ink = {c: cell(i) for i, c in enumerate(SIGNS) if c != '\0'}
# La línea, donde se apoyan de verdad las mayúsculas.
foot = int(np.median([np.where(ink[c].any(1))[0][-1] + 1 for c in 'HIKMNXAEF']))


for c in '.?':   # estas las trae algo caídas
    ink[c] = np.roll(ink[c], foot - 1 - np.where(ink[c].any(1))[0][-1], 0)


def box(a):
    ys, xs = np.where(a.any(1))[0], np.where(a.any(0))[0]
    return xs[0], ys[0], xs[-1] + 1, ys[-1] + 1


def cut(a):
    x0, y0, x1, y1 = box(a)
    return a[y0:y1, x0:x1]


def parts(a):
    """Las piezas sueltas, de arriba abajo."""
    lab, n = ndimage.label(a)
    return sorted((lab == k for k in range(1, n + 1)), key=lambda m: box(m)[1])


def put(*those):
    """[(dibujo, x del medio, y de arriba)...]"""
    out = np.zeros((26 * P, 30 * P), bool)
    for a, mid, top in those:
        x, y = int(mid - a.shape[1] / 2), int(top)
        out[y:y + a.shape[0], x:x + a.shape[1]] |= a
    return out


def top(m): return box(m)[1]


mid = 12 * P
acute, tilde, dot = (cut(parts(ink[c])[0]) for c in 'áñi')
two = cut(np.logical_or(*parts(ink['ü'])[:2]))
for upper, mark in zip('AEIOUN', (acute,) * 5 + (tilde,)):
    body = cut(ink[upper])
    ink[dict(A='Á', E='É', I='Í', O='Ó', U='Ú', N='Ñ')[upper]] = put((body, mid, top(ink[upper])), (mark, mid + (0 if upper == 'N' else .4 * P), top(ink[upper]) - mark.shape[0] - .55 * P))
ink['Ü'] = put((cut(ink['U']), mid, top(ink['U'])), (two, mid, top(ink['U']) - two.shape[0] - .55 * P))
for c, low in zip('àèìòù', 'aeiou'):
    of = 'í' if low == 'i' else None
    body = cut(max(parts(ink[of or low]), key=lambda m: m.sum()))
    ink[c] = put((body, mid, foot - body.shape[0]), (acute[:, ::-1], mid, top(ink['á'])))
for c, low in zip('äëö', 'aeo'):
    ink[c] = put((cut(ink[low]), mid, top(ink[low])), (two, mid, top(ink['ü'])))
bar = cut(ink['—'])
ink['-'] = put((np.hstack([bar[:, :int(2.4 * P)], bar[:, -int(2.4 * P):]]), mid, foot - 4.6 * P))
ink['–'] = put((np.hstack([bar[:, :int(3.4 * P)], bar[:, -int(3.4 * P):]]), mid, foot - 4.6 * P))
ink['_'] = put((bar, mid, foot + P))
ink['='] = put((bar, mid, foot - 6 * P), (bar, mid, foot - 3 * P))
ink["'"] = put((ndimage.zoom(cut(parts(ink['!'])[0]).astype(float), (.45, .8), order=1) > .5, mid, top(ink['H'])))
quote = cut(ink["'"])
ink['"'] = put((quote, mid - 1.4 * P, top(ink['H'])), (quote, mid + 1.4 * P, top(ink['H'])))
ink['‘'] = put((cut(ink['’'])[::-1, ::-1], mid, top(ink['’'])))
ink['”'] = put((cut(ink['“'])[::-1, ::-1], mid, top(ink['“'])))
ink[';'] = put((dot, mid, top(ink[':'])), (cut(ink[',']), mid, top(ink[','])))
ink['…'] = put(*((cut(ink['.']), mid + d * 3 * P, top(ink['.'])) for d in (-1, 0, 1)))
ink['•'] = ink['·'] = put((dot, mid, foot - 5 * P))
yy, xx = np.mgrid[:26 * P, :30 * P] / P


def line(x0, y0, x1, y1, w=.75):
    """Una raya de punta redonda, en puntos: y hacia arriba desde la línea."""
    y0, y1 = foot / P - y0, foot / P - y1
    dx, dy = x1 - x0, y1 - y0
    t = np.clip(((xx - x0) * dx + (yy - y0) * dy) / (dx * dx + dy * dy), 0, 1)
    return np.hypot(xx - x0 - t * dx, yy - y0 - t * dy) < w


def angle(x, s, h=4.6, b=2.6, y=3.8): return line(x + s * b / 2, y + h / 2, x - s * b / 2, y, .62) | line(x - s * b / 2, y, x + s * b / 2, y - h / 2, .62)


ink['«'], ink['»'] = angle(10, 1) | angle(12.6, 1), angle(10, -1) | angle(12.6, -1)
ink['‹'], ink['›'] = angle(12, 1), angle(12, -1)
ink['<'], ink['>'] = angle(12, 1, 6.4, 5, 4.4), angle(12, -1, 6.4, 5, 4.4)
ink['×'] = line(9.6, 2, 14.4, 6.8) | line(9.6, 6.8, 14.4, 2)
ink['*'] = line(12, 12, 12, 7.4, .55) | line(10, 10.8, 14, 8.6, .55) | line(10, 8.6, 14, 10.8, .55)
ink['|'] = line(12, 13, 12, -2, .6)
ink['\\'] = put((cut(ink['/'])[:, ::-1], mid, top(ink['/'])))
ink['['], ink[']'] = line(11, 12.4, 11, -1.4) | line(11, 12.4, 13.4, 12.4, .6) | line(11, -1.4, 13.4, -1.4, .6), line(13, 12.4, 13, -1.4) | line(10.6, 12.4, 13, 12.4, .6) | line(10.6, -1.4, 13, -1.4, .6)
ink['#'] = line(11, 11.5, 9.6, .8, .5) | line(14.4, 11.5, 13, .8, .5) | line(8.6, 8, 15.4, 8, .5) | line(8.4, 4.2, 15.2, 4.2, .5)

order = ['.notdef', 'space'] + ['u%04X' % ord(c) for c in ink]
glyphs, wide = {'.notdef': TTGlyphPen(None).glyph(), 'space': TTGlyphPen(None).glyph()}, {'.notdef': (500, 0), 'space': (int(4 * UNIT), 0)}
for c, a in ink.items():
    x0, _, x1, _ = box(a)
    if c in 'jyRQ': x0, _, x1, _ = box(a[:foot - 2 * P])   # la cola pasa por debajo de la vecina
    if c == 'j': x0 -= int(.7 * P)
    at = lambda p: ((p.x - x0) / P * UNIT + SIDE * UNIT, (p.y - (a.shape[0] - foot)) / P * UNIT)
    pen = TTGlyphPen(None)
    to = Cu2QuPen(pen, 1, reverse_direction=False)
    for curve in potrace.Bitmap(~a[::-1]).trace(turdsize=20, alphamax=1.0, opttolerance=.4):
        to.moveTo(at(curve.start_point))
        for s in curve.segments:
            if s.is_corner: to.lineTo(at(s.c)), to.lineTo(at(s.end_point))
            else: to.curveTo(at(s.c1), at(s.c2), at(s.end_point))
        to.closePath()
    name = 'u%04X' % ord(c)
    glyphs[name] = pen.glyph()
    wide[name] = (round(((x1 - x0) / P + 2 * SIDE) * UNIT), round(SIDE * UNIT))
font = FontBuilder(1000, isTTF=True)
font.setupGlyphOrder(order)
font.setupCharacterMap({32: 'space', 160: 'space', **{ord(c): 'u%04X' % ord(c) for c in ink}})
font.setupGlyf(glyphs)
font.setupHorizontalMetrics({k: (w, getattr(font.font['glyf'][k], 'xMin', 0)) for k, (w, _) in wide.items()})
font.setupHorizontalHeader(ascent=1050, descent=-260)
font.setupNameTable(dict(familyName='Krista', styleName='Regular'))
font.setupOS2(sTypoAscender=1050, sTypoDescender=-260, usWinAscent=1100, usWinDescent=300)
font.setupPost()
font.save(sys.argv[2])
print(len(ink), 'signos')
