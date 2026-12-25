#!/usr/bin/env python3
"""The two ice shaders' maths over a made-up scene, without the game: ice_preview.py <barrier.png> <shatter.png> <out.png>
(the baked pictures, ice_bake.py --preview). Keep it the same as mods/macchiato/shaders/."""
import sys
import numpy as np
from PIL import Image
B, S = (np.asarray(Image.open(p).convert('L'), float) / 255 for p in sys.argv[1:3])
W = 460
sat = lambda x: np.clip(x, 0, 1)
ss = lambda a, b, x: (lambda t: t * t * (3 - 2 * t))(sat((x - a) / (b - a)))
def pic(T, u, v):
    n = T.shape[0]; x, y = u * n - .5, v * n - .5; i, j = np.floor(x), np.floor(y); f, g = x - i, y - j
    f, g = f * f * (3 - 2 * f), g * g * (3 - 2 * g); i, j = i.astype(int) % n, j.astype(int) % n; I, J = (i + 1) % n, (j + 1) % n
    return (T[j, i] * (1 - f) + T[j, I] * f) * (1 - g) + (T[J, i] * (1 - f) + T[J, I] * f) * g
def scene(x, y):   # x, y in 0..1, y down
    c = np.stack([.55 - .3 * y, .5 - .22 * y, .42 - .1 * y], -1)
    g = y > .62; c[g] = np.stack([.25 + .06 * np.sin(x * 60), .22 + .05 * np.sin(x * 60 + y * 90), .17 + 0 * x], -1)[g]
    for bx, bw, top in ((.1, .1, .3), (.75, .16, .22)): c[(abs(x - bx) < bw / 2) & (y > top) & (y < .66)] = (.17, .18, .2)
    c[((x - .5) / .035) ** 2 + ((y - .30) / .05) ** 2 < 1] = (.10, .10, .11)
    c[(abs(x - .5) < .075 - .03 * abs(y - .45)) & (y > .34) & (y < .60)] = (.13, .12, .11)
    c[(abs(abs(x - .5) - .035) < .027) & (y >= .6) & (y < .84)] = (.09, .09, .10)
    return c
yy, xx = np.mgrid[0:W, 0:W] / W
luma = lambda c: c @ np.array([.21, .72, .07])
v3 = lambda *a: np.array(a, float)
def bubble(hurt):
    R = .34; cx, cy = .5, .55
    x, y = (xx - cx) / R, -(yy - cy) / R; r = np.hypot(x, y); m = r < 1; z = np.sqrt(sat(1 - r * r))
    n = np.stack([x, -z, y], -1)       # x right, y away, z up
    w = abs(n) ** 6; w /= w.sum(-1, keepdims=True) + 1e-9
    ice = pic(B, n[..., 1] * .55, n[..., 2] * .55) * w[..., 0] + pic(B, n[..., 0] * .55 + .37, n[..., 2] * .55 + .37) * w[..., 1] + pic(B, n[..., 0] * .55 + .71, n[..., 1] * .55 + .71) * w[..., 2]
    edge = 1 - z; rim = edge * edge; ridge, frost = ss(.55, .9, ice), ss(.12, .55, ice)
    a = .010 * rim + .012 * (ice - .35) * (.3 + rim); back = scene(xx + x * a, yy - y * a); L = np.clip(luma(back), .05, 6)
    cover = sat(.05 + .17 * frost + .30 * ridge + rim * (.38 + .55 * frost + .45 * ridge))[..., None]
    tone = v3(.22, .5, .58) + (v3(.88, .98, 1) - v3(.22, .5, .58)) * sat(ice * 1.2)[..., None]
    c = back * (1 + (v3(.8, .95, 1) - 1) * (.5 + .5 * rim)[..., None]) * (1 - cover) + tone * (L * 1.6 + .12)[..., None] * cover
    f = 1.02 - .52 * hurt; crack = ss(f, f + .1, ice) * hurt
    c += v3(.55, .92, 1) * (crack * (L * .9 + .25) * (.5 + rim))[..., None] + v3(.6, .9, 1) * ((L * .5 + .1) * edge ** 7)[..., None]
    out = scene(xx, yy); out[m] = c[m]; return out
def turn(x, y, a): return x * np.cos(a) - y * np.sin(a), x * np.sin(a) + y * np.cos(a)
def shards(x, y, s): q, t = x / s, y / s; return np.where((abs(q) < .98) & (abs(t) < .98), pic(S, q * .5 + .5, t * .5 + .5), 0)
def burst(k):
    x, y = (xx - .5) / .42, -(yy - .5) / .42; size = .7 + .3 * k * (2 - k); x, y = x / size, y / size
    r = np.hypot(x, y); o = 1 - (1 - k) ** 3
    N = shards(x, y, .4 + .58 * o); F = shards(*turn(x, y, 2.1), .28 + .5 * o)
    g = .12 + .75 * ss(.35, 1, np.array(k)); a = ss(g, g + .12, N); b = ss(g, g + .12, F) * (1 - a)
    h = .62 * ss(.2, 1, np.array(k)); a = a * ss(h - .22, h + .02, r); b = b * ss(h - .3, h - .05, r)
    ring = np.exp(-((r - .15 - .8 * o) / .07) ** 2) * (1 - k); d = .022 * ring + .012 * a * N; R = np.maximum(r, 1e-3)
    back = scene(xx + x / R * d, yy - y / R * d); L = np.clip(luma(back), .08, 6)
    fade = (1 - ss(.7, 1, np.array(k))) * (1 - ss(.92, 1, r)); mix = lambda p, q, t: p + (q - p) * t[..., None]
    ft = mix(v3(.1, .34, .42) + 0 * back, v3(.55, .85, .92), F); nt = mix(v3(.2, .5, .58) + 0 * back, v3(.95, 1, 1), N)
    h = np.sin(np.floor(np.arctan2(y, x) * 3.5) * 12.9898) * 43758.5453; nt = mix(nt, v3(1, .72, .45), ss(.8, .95, N) * ((h - np.floor(h)) > .72) * .6)
    c = mix(back, ft * (L * 1.2 + .15)[..., None], b * fade * .75); c = mix(c, nt * (L * 1.8 + .35)[..., None], a * fade * .92)
    c += v3(.6, .93, 1) * ((L * 1.5 + .4) * (.35 * ring + (1 - ss(0, .55, r)) * sat(1 - k * 4.5)) * (1 - ss(.92, 1, r)))[..., None]
    out = scene(xx, yy); m = r < 1; out[m] = c[m]; return out
rows = [np.concatenate([bubble(h) for h in (0, .35, .7, 1)], 1), np.concatenate([burst(k) for k in (.05, .25, .5, .8)], 1)]
im = np.concatenate(rows, 0); im = im * 1.7 / (1 + im * .7)
Image.fromarray((sat(im) ** (1 / 2.2) * 255).astype('uint8')).save(sys.argv[3])
