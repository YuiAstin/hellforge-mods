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
def turn(x, y, a): return x * np.cos(a) - y * np.sin(a), x * np.sin(a) + y * np.cos(a)
fr = lambda x: x - np.floor(x)
h3 = lambda x, y, z: fr(np.sin(x * 127.1 + y * 311.7 + z * 74.7) * 43758.5453)
def seg(px, py, ax, ay, bx, by):
    h = sat(((px - ax) * (bx - ax) + (py - ay) * (by - ay)) / ((bx - ax) ** 2 + (by - ay) ** 2)); return np.hypot(px - ax - (bx - ax) * h, py - ay - (by - ay) * h)
def flake_shape(px, py):
    r = np.hypot(px, py); a = np.arctan2(py, px); a = abs(fr(a / 1.0471976 + .5) - .5) * 1.0471976; x, y = np.cos(a) * r, np.sin(a) * r
    return 1 - ss(.03, .075, np.minimum(seg(x, y, 0, 0, .95, 0), np.minimum(seg(x, y, .45, 0, .62, .29), seg(x, y, .7, 0, .8, .17))))
def bubble(hurt, t=3.0):
    R = .34; cx, cy = .5, .55
    x, y = (xx - cx) / R, -(yy - cy) / R; r = np.hypot(x, y); m = r < 1; z = np.sqrt(sat(1 - r * r))
    n = np.stack([x, -z, y], -1)       # the camera looks along +y: right x, up z
    edge = 1 - z; rim = edge * edge
    back = scene(xx + x * .014 * rim, yy - y * .014 * rim); L = np.clip(luma(back), .05, 6)
    snow = 0
    for s_ in range(6):
        d = -.70 + .28 * s_; P = [x * 5, d * 5 + 0 * x, y * 5]
        col = h3(np.floor(P[0]), np.floor(P[1]), 7.0); P[2] = P[2] + t * np.where(col > .5, 1, -1) * (.25 + .35 * fr(col * 7.3))
        c = [np.floor(v) for v in P]; f = [fr(v) - .5 for v in P]; h = h3(*c)
        o = [(h - .5) * .4 + .1 * np.sin(t * .7 + h * 40), (fr(h * 17.3) - .5) * .4 + .1 * np.cos(t * .6 + h * 23), (fr(h * 41.7) - .5) * .4]
        dl = [f[k] - o[k] for k in range(3)]; dl[1] = dl[1] * .3; size = .10 + .09 * fr(h * 91.1)
        snow = snow + (r * r + d * d < .9) * (h >= .22) * (1 - ss(size * .35, size, np.sqrt(dl[0] ** 2 + dl[1] ** 2 + dl[2] ** 2)))
    def flakes(gx, gy, t, seed):
        gh = h3(np.floor(gx), np.floor(gy), seed)
        px = fr(gx) - .5 - (gh - .5) * .2 - .04 * np.sin(t * .5 + gh * 9); py = fr(gy) - .5 - (fr(gh * 13.7) - .5) * .2 - .10 * np.sin(t * .33 + gh * 30)
        px, py = turn(px, py, t * .25 * np.where(gh > .5, 1, -1) + gh * 6); k = .17 + .09 * fr(gh * 5.1); px, py = px / k, py / k
        return (gh >= .4) * flake_shape(px, py) * (px * px + py * py <= 1.1)
    flake = (flakes(x * 1.5 + .3, y * 1.5 + .1, t, 3.0) + .7 * flakes(x * 2.1 + .8, y * 2.1 + .45, t * .8, 11.0)) * (r * r <= .70)
    c = back * (1 + (v3(.84, .94, 1) - 1) * (.2 + .7 * rim)[..., None]) + v3(.7, .9, 1) * ((L * .9 + .15) * (rim * rim * edge * 1.3 + .1 * rim))[..., None]
    gl = v3(-.48, -.62, .62); gl /= np.linalg.norm(gl); c += ((L * 1.2 + .3) * .55 * sat(n @ gl) ** 32)[..., None]
    w = abs(n) ** 6; w /= w.sum(-1, keepdims=True) + 1e-9
    ice = pic(B, n[..., 1] * .55, n[..., 2] * .55) * w[..., 0] + pic(B, n[..., 0] * .55 + .37, n[..., 2] * .55 + .37) * w[..., 1] + pic(B, n[..., 0] * .55 + .71, n[..., 1] * .55 + .71) * w[..., 2]
    bed = ((1 - ss(-.88, -.62, n[..., 2])) * (.75 + .25 * ice))[..., None]
    c = c * (1 - .85 * bed) + v3(.86, .95, 1) * (L * 1.5 + .35)[..., None] * .85 * bed
    c += v3(.9, .97, 1) * ((L * 1.6 + .4) * (.8 * sat(snow) + .9 * flake))[..., None] * (1 - bed)
    f = 1.02 - .57 * hurt; c += v3(.55, .92, 1) * (ss(f, f + .1, ice) * hurt * (L * .9 + .3) * (.6 + rim))[..., None]
    out = scene(xx, yy); out[m] = c[m]; return out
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
rows = [np.concatenate([bubble(h, t) for h, t in ((0, 3.0), (0, 6.5), (.55, 9.0), (1, 12.0))], 1), np.concatenate([burst(k) for k in (.05, .25, .5, .8)], 1)]
im = np.concatenate(rows, 0); im = im * 1.7 / (1 + im * .7)
Image.fromarray((sat(im) ** (1 / 2.2) * 255).astype('uint8')).save(sys.argv[3])
