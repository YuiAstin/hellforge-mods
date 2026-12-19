# Her slash clip's boss_aim, as the game's swing clips keep it: a point 2.02 m ahead of her at 1.32 m, facing ahead,
# whatever her body root (boss) does. HD2SDK exports it unposed: 2.02 m along boss's own y axis.
import struct, math
BOSS, BOSS_AIM = 2, 5          # their places in the Helldiver's bones resource
TARGET = (0.0, 2.02, 1.32)
def qinv(q): return (-q[0], -q[1], -q[2], q[3])
def rotv(q, v):
    x, y, z, w = q; vx, vy, vz = v
    tx, ty, tz = 2 * (y * vz - z * vy), 2 * (z * vx - x * vz), 2 * (x * vy - y * vx)
    return (vx + w * tx + (y * tz - z * ty), vy + w * ty + (z * tx - x * tz), vz + w * tz + (x * ty - y * tx))
def walk(d, base):
    """the places of every bone's rest pose and float keys in one copy of the body: {(bone, frame): (pos at, rot at)}"""
    n = struct.unpack_from('<I', d, base + 4)[0]; h1, h2 = struct.unpack_from('<II', d, base + 16)
    o = base + 24 + 8 * (h1 + h2) + 2
    nbytes = (3 * n + 7) // 8
    assert not any(d[o:o + nbytes]), 'a quantized channel'
    o += nbytes
    while not all(abs(sum(x * x for x in struct.unpack_from('<4f', d, o + 40 * k + 12)) - 1) < 1e-3 for k in range(n)): o += 1
    at = {}
    for k in range(n): at[(k, 0)] = [o + 40 * k, o + 40 * k + 12]
    o += 40 * n + 4 * h1
    while True:
        sub = struct.unpack_from('<H', d, o)[0]
        if sub == 3: break
        bone, t = struct.unpack_from('<If', d, o + 2); f = round(t * 30)
        e = at.setdefault((bone, f), [None, None])
        if sub == 4: e[0] = o + 10; o += 22
        elif sub == 5: e[1] = o + 10; o += 26
        elif sub == 6: o += 22
        else: raise SystemExit('entry subtype %d at %d' % (sub, o))
    return n, at, o + 2
def fix(data):
    d = bytearray(data); half = len(d) // 2
    assert d[:12] == d[half:half + 12] and d[16:half] == d[half + 16:], 'the body is not written twice'
    report = []
    for base in (0, half):
        n, at, end = walk(d, base)
        frames = sorted(f for (b, f) in at if b == BOSS)
        cur_p, cur_q = None, None
        for f in frames:
            pb, qb = at[(BOSS, f)]
            if pb is not None: cur_p = struct.unpack_from('<3f', d, pb)
            if qb is not None: cur_q = struct.unpack_from('<4f', d, qb)
            pa, qa = at.get((BOSS_AIM, f), (None, None))
            assert pa is not None and qa is not None, ('boss_aim has no key at frame', f)
            inv = qinv(cur_q)
            local = rotv(inv, tuple(t - p for t, p in zip(TARGET, cur_p)))
            struct.pack_into('<3f', d, pa, *local); struct.pack_into('<4f', d, qa, *inv)
            if base == 0:
                wp = tuple(p + v for p, v in zip(cur_p, rotv(cur_q, local)))
                report.append((f, tuple(round(x, 3) for x in wp)))
    assert d[16:half] == d[half + 16:]
    return bytes(d), report
