#!/usr/bin/env python3
"""A gray picture as a shader's own numbers: ice_bake.py <in.png> <out.hlsli> [--size 256] [--low 2 --high 98] [--round].
SIZE x SIZE, 16 grays (diffused, so they do not band), 8 pixels a word, 32 a row of the array. --round: black outside the circle."""
import argparse
import numpy as np
from PIL import Image
ap = argparse.ArgumentParser(); ap.add_argument('png'); ap.add_argument('out'); ap.add_argument('--size', type=int, default=256)
ap.add_argument('--low', type=float, default=2); ap.add_argument('--high', type=float, default=98); ap.add_argument('--round', action='store_true'); ap.add_argument('--preview')
a = ap.parse_args(); n = a.size
g = np.asarray(Image.open(a.png).convert('L').resize((n, n), Image.BOX), float)
lo, hi = np.percentile(g, [a.low, a.high]); g = np.clip((g - lo) / max(hi - lo, 1), 0, 1)
if a.round:
    y, x = np.mgrid[0:n, 0:n]; r = np.hypot(x - n / 2 + .5, y - n / 2 + .5) / (n / 2); g *= np.clip((1 - r) / .06, 0, 1)
g = g * 15; q = np.zeros((n, n), int)
for y in range(n):
    for x in range(n):
        v = min(15, max(0, int(round(g[y, x])))); e = (g[y, x] - v) * .8; q[y, x] = v
        if x + 1 < n: g[y, x + 1] += e * 7 / 16
        if y + 1 < n:
            g[y + 1, x] += e * 5 / 16
            if x: g[y + 1, x - 1] += e * 3 / 16
            if x + 1 < n: g[y + 1, x + 1] += e / 16
f = q.reshape(-1); w = [sum(int(f[i + k]) << (4 * k) for k in range(8)) for i in range(0, n * n, 8)]
rows = [w[i:i + 4] for i in range(0, len(w), 4)]
open(a.out, 'w').write('// Written by tools/macchiato/ice_bake.py from %s.\n#define SIZE %d\nstatic const uint4 Ice[%d] = {\n' % (a.png.split('/')[-1], n, len(rows))
    + ',\n'.join('{0x%08X, 0x%08X, 0x%08X, 0x%08X}' % tuple(r) for r in rows) + '\n};\n')
if a.preview: Image.fromarray((q * 17).astype('uint8')).save(a.preview)
print(a.out, n, 'x', n, len(w) * 4, 'bytes')
