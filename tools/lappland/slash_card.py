#!/usr/bin/env python3
"""Write Lappland's slash card, cut to the arc its shader paints: slash_card.py <out.obj>.

The refract host paints the scene behind a card without some effects (an explosion showed the whole rectangle), so
the card is a band along the arc: wide enough for the white stroke's glow and a little of the splatter ahead of it,
and no wider. Its UVs are those of the 2 x 1 rectangle it is cut from, so the shader's numbers stay as they are.
The numbers below are the shader's: the arc's bend and drop, the stroke's length and width, its swell.
"""
import math, os, sys

BEND, DROP, ALONG, WIDTH = 0.52, 0.30, 1.86, 0.105
SEGMENTS = 20

def swell(t):
    t = min(max(t, 0.0), 1.0)
    return t ** 1.25 * (1.0 - t) ** 0.7 * 3.55

def main(out):
    below, above = [], []
    for i in range(SEGMENTS + 1):
        t = i / SEGMENTS
        u = 2 * t - 1
        x = (t - 0.5) * ALONG * 1.03          # (a little past the stroke's ends)
        spine = BEND * (1 - u * u) - DROP
        slope = BEND * 4 * u / ALONG
        half = WIDTH * swell(t) * math.sqrt(1 + slope * slope) * 1.9 + 0.02
        below.append((x, max(spine - half, -0.5)))
        above.append((x, min(spine + half + 0.04, 0.5)))
    verts = below + above
    lines = ['# Lappland\'s slash card: a band along the arc its shader paints, cut from a 2 x 1 rectangle (OBJ x and y,',
             '# facing +z; y up). Written by tools/lappland/slash_card.py.']
    lines += ['v %.4f %.4f 0' % v for v in verts]
    lines += ['vt %.4f %.4f' % (x / 2 + 0.5, y + 0.5) for x, y in verts]
    lines.append('vn 0 0 1')
    n = SEGMENTS + 1
    def face(a, b, c): return 'f %d/%d/1 %d/%d/1 %d/%d/1' % (a, a, b, b, c, c)
    for i in range(SEGMENTS):
        b0, b1, t0, t1 = i + 1, i + 2, n + i + 1, n + i + 2
        lines += [face(b0, b1, t1), face(b0, t1, t0)]
    lines.append('# the same faces wound the other way: the refract host draws only the side that faces the camera')
    for i in range(SEGMENTS):
        b0, b1, t0, t1 = i + 1, i + 2, n + i + 1, n + i + 2
        lines += [face(t1, b1, b0), face(t0, t1, b0)]
    open(out + '.new', 'w').write('\n'.join(lines) + '\n')
    os.replace(out + '.new', out)
    ys = [y for _, y in verts]
    area = sum((above[i][1] - below[i][1] + above[i + 1][1] - below[i + 1][1]) / 2 * (below[i + 1][0] - below[i][0]) for i in range(SEGMENTS))
    print('%s: %d vertices, %d faces, y %.2f to %.2f, %.0f%% of the rectangle' % (out, len(verts), 4 * SEGMENTS, min(ys), max(ys), area / 2.0 * 100))

if __name__ == '__main__':
    main(sys.argv[1])
