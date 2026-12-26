#!/usr/bin/env python3
"""Her ice shaders' maths over a made-up scene, without the game: ice_preview.py <out.png>. Top: the globe whole at three
times, then cracked and nearly broken. Bottom: the shatter as it goes. Keep it the same as mods/macchiato/shaders/."""
import sys
import numpy as np
from PIL import Image
W = 460
sat = lambda x: np.clip(x, 0, 1)
ss = lambda a, b, x: (lambda t: t * t * (3 - 2 * t))(sat((x - a) / (b - a)))
fr = lambda x: x - np.floor(x)
h2 = lambda x, y: fr(np.sin(x * 127.1 + y * 311.7) * 43758.5453)
h3 = lambda x, y, z: fr(np.sin(x * 127.1 + y * 311.7 + z * 74.7) * 43758.5453)
v3 = lambda *a: np.array(a, float)
luma = lambda c: c @ v3(.21, .72, .07)
mix = lambda p, q, t: p + (q - p) * np.asarray(t)[..., None]
def turn(x, y, a): return x * np.cos(a) - y * np.sin(a), x * np.sin(a) + y * np.cos(a)
def scene(x, y):   # x, y in 0..1, y down
    c = np.stack([.55 - .3 * y, .5 - .22 * y, .42 - .1 * y], -1)
    g = y > .62; c[g] = np.stack([.25 + .06 * np.sin(x * 60), .22 + .05 * np.sin(x * 60 + y * 90), .17 + 0 * x], -1)[g]
    for bx, bw, top in ((.1, .1, .3), (.75, .16, .22)): c[(abs(x - bx) < bw / 2) & (y > top) & (y < .66)] = (.17, .18, .2)
    c[((x - .5) / .035) ** 2 + ((y - .30) / .05) ** 2 < 1] = (.10, .10, .11)
    c[(abs(x - .5) < .075 - .03 * abs(y - .45)) & (y > .34) & (y < .60)] = (.13, .12, .11)
    c[(abs(abs(x - .5) - .035) < .027) & (y >= .6) & (y < .84)] = (.09, .09, .10)
    return c
yy, xx = np.mgrid[0:W, 0:W] / W
def seg(px, py, ax, ay, bx, by):
    h = sat(((px - ax) * (bx - ax) + (py - ay) * (by - ay)) / ((bx - ax) ** 2 + (by - ay) ** 2)); return np.hypot(px - ax - (bx - ax) * h, py - ay - (by - ay) * h)
def flake_shape(px, py):
    r = np.hypot(px, py); a = np.arctan2(py, px); a = abs(fr(a / 1.0471976 + .5) - .5) * 1.0471976; x, y = np.cos(a) * r, np.sin(a) * r
    return 1 - ss(.03, .075, np.minimum(seg(x, y, 0, 0, .95, 0), np.minimum(seg(x, y, .45, 0, .62, .29), seg(x, y, .7, 0, .8, .17))))
def h33(x, y, z): s = np.sin; return [fr(s(x * 127.1 + y * 311.7 + z * 74.7) * 43758.5453), fr(s(x * 269.5 + y * 183.3 + z * 246.1) * 43758.5453), fr(s(x * 113.5 + y * 271.9 + z * 124.6) * 43758.5453)]
def plates(x, y, z):
    c = [np.floor(v) for v in (x, y, z)]; f = [fr(v) for v in (x, y, z)]; f1 = 8 + 0 * x; f2 = 8 + 0 * x
    for k in (-1, 0, 1):
        for j in (-1, 0, 1):
            for i in (-1, 0, 1):
                h = h33(c[0] + i, c[1] + j, c[2] + k); d = (i + h[0] - f[0]) ** 2 + (j + h[1] - f[1]) ** 2 + (k + h[2] - f[2]) ** 2
                f2 = np.minimum(f2, np.maximum(f1, d)); f1 = np.minimum(f1, d)
    return np.sqrt(f2) - np.sqrt(f1)
def bubble(hurt, t):
    R = .34; cx, cy = .5, .55
    x, y = (xx - cx) / R, -(yy - cy) / R; r = np.hypot(x, y); m = r < 1; z = np.sqrt(sat(1 - r * r))
    n = np.stack([x, -z, y], -1)       # the camera looks along +y: right x, up z
    edge = 1 - z; rim = edge * edge
    back = scene(xx + x * .014 * rim, yy - y * .014 * rim); L = np.clip(luma(back), .05, 6)
    snow = 0
    for s_ in range(5):
        d = -.66 + .33 * s_; P = [x * 13, d * 13 + 0 * x, y * 13]
        col = h3(np.floor(P[0]), np.floor(P[1]), 7.0); P[2] = P[2] + 4.2 * np.sin(t * (.35 + .2 * fr(col * 7.3)) + col * 6.2831853)
        c = [np.floor(v) for v in P]; f = [fr(v) - .5 for v in P]; h = h3(*c)
        o = [(h - .5) * .5 + .1 * np.sin(t * .7 + h * 40), (fr(h * 17.3) - .5) * .5 + .1 * np.cos(t * .6 + h * 23), (fr(h * 41.7) - .5) * .5]
        dl = [f[k] - o[k] for k in range(3)]; dl[1] = dl[1] * .3; size = .065 + .05 * fr(h * 91.1)
        snow = snow + (r * r + d * d < .9) * (h >= .5) * (1 - ss(size * .35, size, np.sqrt(dl[0] ** 2 + dl[1] ** 2 + dl[2] ** 2)))
    flake = 0
    for k in range(5):
        h, hh = h2(k, 2.0), h2(k, 9.0)
        px, py = turn(x - ((h - .5) * 1.15 + .07 * np.sin(t * .8 + h * 20)), y - .55 * np.sin(t * (.5 + .3 * hh) + h * 6.2831853), t * .5 * (1 if hh > .5 else -1) + h * 6)
        px, py = px / (.09 + .05 * hh), py / (.09 + .05 * hh); flake = np.maximum(flake, flake_shape(px, py) * (px * px + py * py <= 1.1))
    flake = flake * (1 - ss(.62, .8, r * r))
    c = back * (1 + (v3(.84, .94, 1) - 1) * (.2 + .7 * rim)[..., None]) + v3(.7, .9, 1) * ((L * .9 + .15) * (rim * rim * edge * 1.3 + .1 * rim))[..., None]
    gl = v3(-.48, -.62, .62); gl /= np.linalg.norm(gl); c += ((L * 1.2 + .3) * .55 * sat(n @ gl) ** 32)[..., None]
    bed = (1 - ss(-.88, -.66, n[..., 2] + .05 * np.sin(n[..., 0] * 9) * np.sin(n[..., 1] * 7)))[..., None]
    c = c * (1 - .85 * bed) + v3(.86, .95, 1) * (L * 1.5 + .35)[..., None] * .85 * bed
    c += v3(.9, .97, 1) * ((L * 1.6 + .4) * (.75 * sat(snow) + .9 * flake))[..., None] * (1 - bed)
    line = plates(*(n[..., k] * 2.4 + 3.7 for k in range(3))); thin = .012
    begun = ss(-.15, 0, hurt * 1.2 - (.5 + .5 * np.sin(n[..., 0] * 3.1 + 1) * np.sin(n[..., 1] * 2.7 + 2) * np.sin(n[..., 2] * 3.3 + .5)))
    wide = .012 + .035 * hurt; crack = (1 - ss(wide, wide + thin, line)) * begun * (hurt > .001); glow = (1 - ss(wide, wide + .18, line)) * begun * hurt
    c += v3(.6, .93, 1) * ((L * 1.1 + .35) * (crack + .15 * glow) * (.7 + rim))[..., None]
    out = scene(xx, yy); out[m] = c[m]; return out
def shards(px_, py_, count, seed, dist, length, k, pix):
    id0 = np.floor((np.arctan2(py_, px_) / 6.2831853 + .5) * count); bc = 0 * px_; bs = 0 * px_
    for j in (-1, 0, 1):
        i = id0 + j; key = np.mod(i + count, count); h, hb, hc = h2(key, seed), h2(key, seed + 3.1), h2(key, seed + 7.7)
        qx, qy = turn(px_, py_, -((i + .5 + (h - .5) * .5) / count - .5) * 6.2831853); qx = qx - dist * (.55 + .75 * hb); qx, qy = turn(qx, qy, (hc - .5) * 3.2 * k)
        size = length * (.6 + .8 * hc) * (1 - .45 * k); wide = size * (.16 + .16 * h); u, v = qx / size, qy / wide
        e = np.where(u < 0, 1 + u / .4, 1 - u) - abs(v); cover = ss(0, 2 * pix / wide, e); shade = np.where(v > 0, .95, .5) + .3 * (hb - .5) - .25 * sat(-u * 2)
        take = cover > bc; bc = np.where(take, cover, bc); bs = np.where(take, shade, bs)
    return bc, bs
def burst(k):
    x, y = (xx - .5) / .42, -(yy - .5) / .42; size = .7 + .3 * k * (2 - k); x, y = x / size, y / size
    pix = 1 / (W * .42 * size); r = np.hypot(x, y); o = 1 - (1 - k) ** 3
    big = shards(x, y, 9, 1, .10 + .52 * o, .34, k, pix); mid = shards(*turn(x, y, .4), 14, 5, .10 + .70 * o, .20, k, pix); bit = shards(*turn(x, y, 1.3), 24, 9, .08 + .86 * o, .09, k, pix)
    ring = np.exp(-((r - .15 - .8 * o) / .07) ** 2) * (1 - k); d = .022 * ring + .014 * np.maximum(big[0], mid[0]); R = np.maximum(r, 1e-3)
    back = scene(xx + x / R * d, yy - y / R * d); L = np.clip(luma(back), .08, 6)
    fade = (1 - ss(.65, 1, np.array(k))) * (1 - ss(.84, .92, r)); deep, pale = v3(.10, .36, .46), v3(.95, 1, 1); tone = lambda s: deep + (pale - deep) * s[..., None]
    c = mix(back, tone(bit[1]) * (L * 1.4 + .25)[..., None], bit[0] * fade * .8); c = mix(c, tone(mid[1]) * (L * 1.6 + .3)[..., None], mid[0] * fade * .9)
    lit = mix(tone(big[1]), v3(1, .74, .48), .5 * (big[1] >= .9) * (h2(np.floor((np.arctan2(y, x) / 6.2831853 + .5) * 9), 2.0) >= .6))
    c = mix(c, lit * (L * 1.8 + .35)[..., None], big[0] * fade * .94)
    lg = (1 - k) ** 2; hr = (r - (.12 + .55 * o)) / .38
    c += v3(.45, .85, 1) * (fade * (7.0 * big[0] * big[1] + 5.0 * mid[0] * mid[1] + 4.0 * bit[0]) * (.4 + .6 * lg))[..., None]
    c += v3(.35, .75, 1) * (3.5 * np.exp(-hr * hr) * lg * (1 - ss(.55, .9, r)))[..., None]
    a = np.arctan2(y, x) * 3; nz = h2(np.floor(a), 4.0); nz = nz + (h2(np.floor(a) + 1, 4.0) - nz) * ss(0, 1, fr(a))
    reach = .25 + .7 * sat(k * 4); rays = ss(.55, .85, nz) * (1 - ss(reach * .3, reach, r)) * sat(1 - k * 3.5)
    c += v3(.6, .93, 1) * ((L * 1.5 + .4) * (.35 * ring + rays + (1 - ss(0, .5, r)) * sat(1 - k * 4.5)) * (1 - ss(.84, .92, r)))[..., None]
    out = scene(xx, yy); m = r < 1; out[m] = c[m]; return out
rows = [np.concatenate([bubble(h, t) for h, t in ((0, 3.0), (0, 5.0), (0, 7.0), (.5, 9.0), (.95, 11.0))], 1), np.concatenate([burst(k) for k in (.04, .2, .4, .6, .85)], 1)]
im = np.concatenate(rows, 0); im = im * 1.7 / (1 + im * .7)
Image.fromarray((sat(im) ** (1 / 2.2) * 255).astype('uint8')).save(sys.argv[1])
