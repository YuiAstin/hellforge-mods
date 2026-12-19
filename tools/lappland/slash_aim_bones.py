# Her slash clip's aim bones, as the game's swing clips keep them: fixed points 2 m ahead of her at chest height,
# facing ahead, whatever her body, chest and sword hand do. The swing's constraints turn her trunk by where these are.
# HD2SDK exports them unposed, riding on their parents: weapon_aim follows her sword hand and ends under her feet.
import struct
# (bone, its parents up to the model's root, the game's place and rotation for it in model space: x right, y ahead, z up)
S = 0.70710678
BONES = (
    (5, (2,), (0.0, 2.02, 1.32), (0.0, 0.0, 0.0, 1.0)),                         # boss_aim, under boss
    (28, (29, 7, 6, 3, 2), (0.0, 2.02, 1.32), (0.0, 0.0, S, S)),                # aim_weapon: attach_weapon, chest, spine2, spine1, boss
    (23, (16, 14, 13, 12, 8, 7, 6, 3, 2), (0.0, 2.00, 1.33), (0.0, 0.0, 0.0, 1.0)),   # weapon_aim: her right hand's chain
)
def qinv(q): return (-q[0], -q[1], -q[2], q[3])
def qmul(a, b):
    ax, ay, az, aw = a; bx, by, bz, bw = b
    return (aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx, aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz)
def rotv(q, v):
    x, y, z, w = q; vx, vy, vz = v
    tx, ty, tz = 2 * (y * vz - z * vy), 2 * (z * vx - x * vz), 2 * (x * vy - y * vx)
    return (vx + w * tx + (y * tz - z * ty), vy + w * ty + (z * tx - x * tz), vz + w * tz + (x * ty - y * tx))
def walk(d, base):
    """the places of every bone's rest pose and float keys in one copy of the body: {(bone, frame): [pos at, rot at]}"""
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
    return n, at
def world(d, at, cur, chain, f):
    """the model-space rotation and place of the first bone of chain at frame f (cur keeps each bone's last key)"""
    q, p = (0.0, 0.0, 0.0, 1.0), (0.0, 0.0, 0.0)
    for b in reversed(chain):
        pa, qa = at.get((b, f), (None, None))
        lp, lq = cur.setdefault(b, [None, None])
        if pa is not None: lp = cur[b][0] = struct.unpack_from('<3f', d, pa)
        if qa is not None: lq = cur[b][1] = struct.unpack_from('<4f', d, qa)
        p = tuple(a + c for a, c in zip(p, rotv(q, lp)))
        q = qmul(q, lq)
    return q, p
def fix(data):
    d = bytearray(data); half = len(d) // 2
    assert d[:12] == d[half:half + 12] and d[16:half] == d[half + 16:], 'the body is not written twice'
    report = []
    for base in (0, half):
        n, at = walk(d, base)
        frames = sorted({f for (b, f) in at})
        for bone, chain, place, turn in BONES:
            cur = {}
            for f in frames:
                pq, pp = world(d, at, cur, chain, f)
                pa, qa = at.get((bone, f), (None, None))
                assert pa is not None and qa is not None, ('bone', bone, 'has no key at frame', f)
                inv = qinv(pq)
                struct.pack_into('<3f', d, pa, *rotv(inv, tuple(t - p for t, p in zip(place, pp))))
                struct.pack_into('<4f', d, qa, *qmul(inv, turn))
        if base == 0:
            for bone, chain, place, turn in BONES:
                cur = {}
                for f in frames:
                    q, p = world(d, at, cur, (bone,) + chain, f)
                    report.append((bone, f, tuple(round(x, 3) for x in p), tuple(round(x, 3) for x in q)))
    assert d[16:half] == d[half + 16:]
    return bytes(d), report
