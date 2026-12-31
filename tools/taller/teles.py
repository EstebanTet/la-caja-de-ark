"""The borders that are a television: teles.py <picture of 16:9> <name> <inner edge> <outer edge of the narrow one>, in 2000ths.

Their sides are wider than what a picture of 4:3 leaves on 16:9: some of the outer edge goes, and the rest is squeezed a
little. For longer screens the casing goes on outwards."""
import sys

import numpy as np
from PIL import Image

source, name, inner, outer = sys.argv[1], sys.argv[2], int(sys.argv[3]), int(sys.argv[4])
a = Image.open(source).convert('RGB')
TALL, NARROW, WIDE = 1080, 240, 454
x = [round(v * a.width / 2000) for v in (outer, inner, 2000 - inner, 2000 - outer)]


def both(left, right, half, file):
    out = Image.new('RGB', (2 * half, TALL))
    out.paste(left, (0, 0))
    out.paste(right, (half, 0))
    out.save(f'app/src/main/assets/borders/{name}-{file}.webp', quality=88, method=6)


both(*(a.crop((p, 0, q, a.height)).resize((NARROW, TALL), Image.LANCZOS) for p, q in ((x[0], x[1]), (x[2], x[3]))), NARROW, 'narrow')
k = TALL / a.height
sides = [np.asarray(a.crop((p, 0, q, a.height)).resize((round((q - p) * k), TALL), Image.LANCZOS)) for p, q in ((0, x[1]), (x[2], a.width))]
more = WIDE - sides[0].shape[1]
edge = [np.repeat(sides[0][:, 3:4], more, 1), np.repeat(sides[1][:, -4:-3], more, 1)]
both(Image.fromarray(np.concatenate([edge[0], sides[0]], 1)), Image.fromarray(np.concatenate([sides[1], edge[1]], 1)[:, :WIDE]), WIDE, 'wide')
