"""Entrena la red pequeña que aumenta los gráficos dentro del juego y la escribe en app/src/main/cpp/light/net.h.

    python3 entrena.py <carpeta de maestro.py> <minutos> [red.pkl de la que seguir]

Entran, por cada punto, las cuatro esquinas de lo que hace Scale2x dos veces, y si es de una figura; cuatro capas de 3x3 con
16 números; y para cada uno de sus 16 puntos sale cuánto tomar de cada uno de los 9 cercanos y qué sumar.
Primero así; después otra vez, siguiendo, con FIGURAS=4 para que cuide más el trazo de las figuras. Hacen falta jax y optax.
"""
import glob
import os
import pickle
import sys
import time

import jax
import jax.numpy as jnp
import numpy as np
import optax
from PIL import Image

DIR, MINUTES = sys.argv[1], float(sys.argv[2])
FIGURES = float(os.environ.get('FIGURAS', 1.5))
WIDE, LAYERS, P = 16, 4, 32
NEAR = [(0, 0), (-1, 0), (1, 0), (0, -1), (0, 1), (-2, 0), (2, 0), (0, -2), (0, 2)]
K = len(NEAR)
R = np.random.default_rng(0)


def pairs(kind, mode):
    out = [[np.asarray(Image.open(p).convert(mode)) for p in (f[:-6] + '.png', f)] for f in sorted(glob.glob(f'{DIR}/{kind}/*-4.png'))]
    return out[::16], [p for i, p in enumerate(out) if i % 16]


def scale2x(a):
    p = np.pad(a, 1, mode='edge')
    M, A, D, C, B = p[1:-1, 1:-1], p[:-2, 1:-1], p[2:, 1:-1], p[1:-1, :-2], p[1:-1, 2:]
    o = np.repeat(np.repeat(M, 2, 0), 2, 1)
    o[0::2, 0::2] = np.where((C == A) & (C != D) & (A != B), A, M)
    o[0::2, 1::2] = np.where((A == B) & (A != C) & (B != D), B, M)
    o[1::2, 0::2] = np.where((D == C) & (D != B) & (C != A), C, M)
    o[1::2, 1::2] = np.where((B == D) & (B != A) & (D != C), D, M)
    return o


def one(grounds, figures, R, change):
    small, large = grounds[R.integers(len(grounds))]
    y, x = R.integers(0, small.shape[0] - P + 1), R.integers(0, small.shape[1] - P + 1)
    a = small[y:y + P, x:x + P].astype(np.float32)
    b = large[4 * y:4 * (y + P), 4 * x:4 * (x + P)].astype(np.float32)
    m = np.zeros((P, P), np.float32)
    for _ in range(R.integers(0, 3)):
        s, l = figures[R.integers(len(figures))]
        h, w = s.shape[:2]
        oy, ox = R.integers(-h + 8, P - 7), R.integers(-w + 8, P - 7)
        y0, y1, x0, x1 = max(oy, 0), min(oy + h, P), max(ox, 0), min(ox + w, P)
        c = s[y0 - oy:y1 - oy, x0 - ox:x1 - ox]
        on = c[..., 3:] > 127
        a[y0:y1, x0:x1] = np.where(on, c[..., :3], a[y0:y1, x0:x1])
        m[y0:y1, x0:x1] = np.maximum(m[y0:y1, x0:x1], on[..., 0])
        d = l[4 * (y0 - oy):4 * (y1 - oy), 4 * (x0 - ox):4 * (x1 - ox)].astype(np.float32)
        at = np.s_[4 * y0:4 * y1, 4 * x0:4 * x1]
        b[at] += (d[..., :3] - b[at]) * d[..., 3:] / 255
    if change:  # otros colores, otra luz, del revés
        order, light = R.permutation(3), R.uniform(.35, 1.1)
        a, b = np.minimum(a[..., order] * light, 255).round(), np.minimum(b[..., order] * light, 255)
        if R.random() < .5:
            a, b, m = a[:, ::-1], b[:, ::-1], m[:, ::-1]
    q = a.astype(np.uint32)
    v = scale2x(scale2x(q[..., 0] | q[..., 1] << 8 | q[..., 2] << 16))
    return m, np.stack([v & 255, v >> 8 & 255, v >> 16 & 255], -1).astype(np.float32) / 255, b / 255


def batch(n, *what):
    m, e, t = (np.stack(q) for q in zip(*[one(*what) for _ in range(n)]))
    wide = np.pad(e, ((0, 0), (2, 2), (2, 2), (0, 0)), mode='edge')

    def fold(a):
        return a.reshape(n, P, 4, P, 4, 3).transpose(0, 1, 3, 2, 4, 5)

    near = np.stack([fold(wide[:, 2 + dy:2 + dy + 4 * P, 2 + dx:2 + dx + 4 * P]).reshape(n, P, P, 16, 3) for dy, dx in NEAR], 4)
    x = np.concatenate([fold(e)[:, :, :, ::3, ::3].reshape(n, P, P, 12) * 2 - .8, m[..., None] * 2 - 1], -1)
    return x.astype(np.float32), near, t.astype(np.float32)


def net(p, x, near):
    for w, b in p:
        last = w.shape[0] == 1
        x = jax.lax.conv_general_dilated(x, w, (1, 1), 'SAME', dimension_numbers=('NHWC', 'HWIO', 'NHWC')) + b
        x = x if last else jnp.maximum(x, 0)
    n = x.shape[0]
    x = x.reshape(n, P, P, 16, K + 3)
    much = jax.nn.softmax(x[..., :K] + jnp.array([3.] + [0.] * (K - 1)))
    y = jnp.einsum('bhwsk,bhwskc->bhwsc', much, near) + x[..., K:] * .3
    return y.reshape(n, P, P, 4, 4, 3).transpose(0, 1, 3, 2, 4, 5).reshape(n, 4 * P, 4 * P, 3)


def loss(p, x, near, t):
    o, t = net(p, x, near)[:, 8:-8, 8:-8], t[:, 8:-8, 8:-8]
    w = 1 + FIGURES * jnp.repeat(jnp.repeat(x[..., 12:] * .5 + .5, 4, 1), 4, 2)[:, 8:-8, 8:-8]
    across = jnp.abs((o[:, 1:] - o[:, :-1]) - (t[:, 1:] - t[:, :-1])).mean() + jnp.abs((o[:, :, 1:] - o[:, :, :-1]) - (t[:, :, 1:] - t[:, :, :-1])).mean()
    return jnp.mean(w * jnp.sqrt((o - t) ** 2 + 1e-5)) + .6 * across


def begin():
    p, c = [], 13
    for _ in range(LAYERS):
        p.append((jnp.array(R.normal(0, 1.4 / np.sqrt(9 * c), (3, 3, c, WIDE)), jnp.float32), jnp.zeros(WIDE) + .02))
        c = WIDE
    return p + [(jnp.array(R.normal(0, .01, (1, 1, c, 16 * (K + 3))), jnp.float32), jnp.zeros(16 * (K + 3)))]


def write(p, path):
    numbers, scales = [], []
    for w, b in p:
        z = np.concatenate([np.asarray(w, float).ravel(), np.asarray(b, float).ravel()])
        scales.append(max(abs(z).max(), 1e-6) / 32000)
        numbers += np.round(z / scales[-1]).astype(int).tolist()
    text = open(path).read()
    head, rest = text.split('constexpr float kNetScale[] = {', 1)
    rest = rest.split('constexpr int16_t kNetNumbers[] = {\n', 1)[1].split('};\n', 1)[1]
    rows = '\n'.join(','.join(map(str, numbers[i:i + 24])) + ',' for i in range(0, len(numbers), 24))
    open(path, 'w').write(head + 'constexpr float kNetScale[] = {' + ', '.join('%.8gf' % s for s in scales) + '};\nconstexpr int16_t kNetNumbers[] = {\n' + rows + '\n};\n' + rest)


kept_g, grounds = pairs('fondos', 'RGB')
kept_f, figures = pairs('figuras', 'RGBA')
p = jax.tree.map(jnp.array, pickle.load(open(sys.argv[3], 'rb'))) if len(sys.argv) > 3 else begin()
adam = optax.chain(optax.clip_by_global_norm(1.), optax.inject_hyperparams(optax.adam)(learning_rate=4e-3))
state = adam.init(p)


@jax.jit
def step(p, state, *q):
    l, g = jax.value_and_grad(loss)(p, *q)
    u, state = adam.update(g, state, p)
    return optax.apply_updates(p, u), state


check, n, start = batch(64, kept_g, kept_f, np.random.default_rng(9), False), 0, time.time()
while (part := (time.time() - start) / 60 / MINUTES) < 1:
    state[1].hyperparams['learning_rate'] = jnp.array(4e-3 * (.02 + .98 * np.cos(part * np.pi / 2) ** 2), jnp.float32)
    p, state = step(p, state, *batch(16, grounds, figures, R, True))
    n += 1
    if n % 200 == 0:
        print(n, round(float(loss(p, *check)), 5), flush=True)
pickle.dump(jax.tree.map(np.asarray, p), open(f'{DIR}/red.pkl', 'wb'))
write(p, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../../app/src/main/cpp/light/net.h'))
print('hecho', n, float(loss(p, *check)))
