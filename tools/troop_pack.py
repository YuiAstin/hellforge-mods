"""One of Hina's troops as a model pack: the arrays of troop_mesh.py put in place of her mesh in a copy of her unit, moved onto her joints, so that her
skeleton, hit boxes and animations serve them too.   python3 -I troop_pack.py <folder of Hina's ORIGINAL pack> <troop.npz> <name> <out folder> [<check.obj>]
The pack is made from the game's files: it stays on the PC. Its textures are the troops mod's own (yui/hina-troops/<name>_albedo, mask, normal). Needs numpy."""
import json, os, struct, sys
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from hina_hair import Unit, murmur, h32
H = lambda s: murmur(s.encode())
def oct10(n):    # a normal as the game keeps it: octahedral, 10 bits each
    n = n / np.abs(n).sum(1)[:, None]; x, y = n[:, 0], n[:, 1]; f = n[:, 2] < 0
    sx, sy = np.where(x >= 0, 1, -1), np.where(y >= 0, 1, -1)
    x, y = np.where(f, (1 - np.abs(n[:, 1])) * sx, x), np.where(f, (1 - np.abs(n[:, 0])) * sy, y)
    q = lambda v: np.clip(np.round((v + 1) / 2 * 1023), 0, 1023).astype('<u4')
    return q(x) | q(y) << 10
def unoct10(w):
    x, y = (w & 1023) / 1023 * 2 - 1, ((w >> 10) & 1023) / 1023 * 2 - 1; z = 1 - np.abs(x) - np.abs(y); t = np.maximum(-z, 0)
    n = np.stack([x - np.where(x >= 0, t, -t), y - np.where(y >= 0, t, -t), z], 1); return n / np.linalg.norm(n, axis=1)[:, None]
def main(src, npz, name, dst, obj=None):
    s = Unit(src); r = s.r; bones, streams, meshes = s.rows(r(0x58)), s.rows(r(0x5C)), s.rows(r(0x64)); skinned = [m for m in meshes if r(m + 56) != 0xFFFFFFFF]
    # her own normals, read back: is the packing what it is taken for?
    m = skinned[0]; st = streams[r(m + 60)]; sec = m + r(m + 124); nv, ni, sd = r(sec + 8), r(sec + 16), r(st + 356); assert sd == 56
    V = np.frombuffer(bytes(s.g[s.goff + r(st + 416) + r(sec + 4) * 56:][:nv * 56]), 'u1').reshape(nv, 56); I = np.frombuffer(bytes(s.g[s.goff + r(st + 424) + r(sec + 12) * 2:][:ni * 2]), '<u2').astype(int).reshape(-1, 3)
    hp = np.frombuffer(V[:, 4:16].tobytes(), '<f4').reshape(-1, 3).astype(float); fn = np.cross(hp[I[:, 1]] - hp[I[:, 0]], hp[I[:, 2]] - hp[I[:, 0]]); N = np.zeros_like(hp)
    for k in range(3): np.add.at(N, I[:, k], fn)
    N /= np.linalg.norm(N, axis=1)[:, None] + 1e-12; dot = (unoct10(np.frombuffer(V[:, 16:20].tobytes(), '<u4').astype(np.int64)) * N).sum(1); print('her normals against her faces: %.3f' % np.median(dot)); assert abs(np.median(dot)) > .9
    turn = np.sign(np.median(dot))
    z = np.load(npz); names = [str(n) for n in z['names']]; used = np.unique(z['body']); new = np.full(len(z['p']), -1); new[used] = np.arange(len(used))
    P, NN, UV, WI, WW, T = z['p'][used], z['n'][used], z['uv'][used], z['wi'][used], z['ww'][used], new[z['body']]
    at = {str(n): s.world[s.node(str(n))][3, :3] for n in z['hn'] if n != 'gun'}; suk = {str(n): p for n, p in zip(z['hn'], z['hp'])}
    low = lambda d: (d['l_foot'] + d['r_foot'])[2] / 2
    k = (at['head'][2] - low(at)) / (suk['head'][2] - low(suk)); off = {n: at[n] - suk[n] * k for n in at}
    Q = P * k + sum(WW[:, i:i + 1] * np.array([off.get(names[j], np.zeros(3)) for j in WI[:, i]]) for i in range(4))
    Q[:, 2] -= Q[:, 2].min()                                          # feet on the ground
    print('%s: %.3f times as big, %.2f m tall with her halo; joints moved at most %.3f m' % (name, k, Q[:, 2].max(), max(np.linalg.norm(off[n] - (off['l_foot'] + off['r_foot']) / 2) for n in off)))
    fa = np.cross(Q[T[:, 1]] - Q[T[:, 0]], Q[T[:, 2]] - Q[T[:, 0]]); good = (fa * NN[T].sum(1)).sum(1); print('faces that look the way their normals do: %.3f' % (good > 0).mean())
    hf = (fn * unoct10(np.frombuffer(V[:, 16:20].tobytes(), '<u4').astype(np.int64))[I].sum(1)).sum(1)
    if ((good > 0).mean() > .5) != ((hf > 0).mean() > .5): T = T[:, [0, 2, 1]]; print('faces turned, as hers are wound')
    # the joints she needs, and each bone list's slots for them
    need = sorted({names[j] for a, w in zip(WI, WW) for j, q in zip(a, w) if q > 0}); slot = {n: i for i, n in enumerate(need)}; b = bones[0]; real = [r(b + r(b + 8) + 4 * i) for i in range(r(b))]
    table = [real.index(s.node(n)) for n in need]
    for o in bones: assert r(o) == r(b) and [r(o + r(o + 8) + 4 * i) for i in range(r(o))] == real
    W = np.zeros((len(Q), 56), 'u1'); put = lambda o, a: W.__setitem__((slice(None), slice(o, o + a.shape[1] * a.dtype.itemsize)), np.frombuffer(a.tobytes(), 'u1').reshape(len(Q), -1))
    put(0, np.full((len(Q), 1), 0xFFFFFFFF, '<u4')); put(4, Q.astype('<f4')); put(16, oct10(NN / np.linalg.norm(NN, axis=1)[:, None]).reshape(-1, 1))
    uv = UV.astype('<f4'); put(20, uv); put(28, uv); put(44, WW.astype('<f2')); put(52, np.array([[slot[names[j]] if q > 0 else 0 for j, q in zip(a, w)] for a, w in zip(WI, WW)], 'u1'))
    vb = W.tobytes(); ib = T.astype('<u2').tobytes(); assert len(Q) < 65536
    pack = lambda o, *v: struct.pack_into('<%dI' % len(v), s.u, o, *v)
    # the small mesh that is no body (stream 0) is kept; each of the others holds the body once, which all its levels of detail draw
    gpu = bytearray()
    def add(x):
        gpu.extend(b'\0' * (-len(gpu) % 16)); o = len(gpu); gpu.extend(x); return o
    for i, st in enumerate(streams):
        v, x = s.g[s.goff + r(st + 416):][:r(st + 420)], s.g[s.goff + r(st + 424):][:r(st + 428)]
        if i: assert r(st + 356) == 56 and 0 <= len(v) - r(st + 352) * 56 < 64 and 0 <= len(x) - r(st + 392) * 2 < 64; v, x = vb, ib; pack(st + 352, len(Q)); pack(st + 392, T.size)
        a = add(v); c = add(x); pack(st + 416, a, len(v), c, len(x))
    for m in skinned: assert r(m + 120) == 1; sec = m + r(m + 124); pack(sec + 4, 0, len(Q), 0, T.size)
    s.u += b'\0' * (-len(s.u) % 16); ta = len(s.u); s.u += struct.pack('<%dI' % len(table), *table); s.u += b'\0' * (-len(s.u) % 16)
    for o in bones: f = o + r(o + 12); assert r(f) == 1; pack(f + 4, ta - f, len(table))
    nt, nf = struct.unpack_from('<II', s.d, 4); ents = [struct.unpack_from('<7Q6I', s.d, 0x48 + nt * 32 + 80 * i) for i in range(nf)]; tu, tm = H('unit'), H('material')
    mat = [e for e in ents if e[1] == tm][0]; tex = [e for e in ents if e[1] == H('texture')]; M = bytearray(s.d[mat[2]:mat[2] + mat[7]]); u = bytes(s.u)
    # the trooper's own bones and state machine in place of Hina's: his motions (the troops mod puts her lengths back each frame)
    rig = struct.pack('<Q', H('yui/hina-boss/rig')); print('her rig is named %d times, at %s' % (u.count(rig), [i for i in range(0, len(u) - 8, 8) if u[i:i + 8] == rig])); assert u.count(rig) == 2; assert u[8:16] == rig == u[32:40]; u = u[:8] + struct.pack('<Q', 0x7A3637CD33A54E4C) + u[16:32] + struct.pack('<Q', 0x75F7E96AF7DCD303) + u[40:]   # (read from the trooper's unit, 2027-01-02)
    c = u.count(struct.pack('<Q', mat[0])); u = u.replace(struct.pack('<Q', mat[0]), struct.pack('<Q', H('yui/hina-troops/m_' + name)))
    for e in tex:
        fmt = struct.unpack_from('<I', s.d, e[2] + s.d[e[2]:e[2] + e[7]].index(b'DX10') + 44)[0]; to = {71: name + '_albedo', 77: 'mask', 83: 'normal'}[fmt]; o = bytes(M).index(struct.pack('<Q', e[0])); struct.pack_into('<Q', M, o, H('yui/hina-troops/' + to))
    print('%d joints, %d vertices, %d triangles; its material named %d times' % (len(need), len(Q), len(T), c))
    res = [(H('yui/hina-troops/' + name), tu, u, bytes(gpu)), (H('yui/hina-troops/m_' + name), tm, bytes(M), b'')]
    head = bytearray(s.d[:0x48]); struct.pack_into('<II', head, 4, 2, 2); types = b''
    for t in (tu, tm): types += [bytes(s.d[0x48 + 32 * i:0x68 + 32 * i]) for i in range(nt) if struct.unpack_from('<Q', s.d, 0x50 + 32 * i)[0] == t][0]
    main_ = bytearray(); big = bytearray(); toc = b''; start = 0x48 + 64 + 160
    for i, (rid, t, x, gp) in enumerate(res):
        main_ += b'\0' * (-(start + len(main_)) % 16); big += b'\0' * (-len(big) % 64); e = [q for q in ents if q[1] == t][0]
        toc += struct.pack('<7Q6I', rid, t, start + len(main_), 0, len(big), e[5], e[6], len(x), 0, len(gp), e[10], e[11], i + 1); main_ += x; big += gp
    print('header after its counts:', bytes(head[12:]).hex()); os.makedirs(dst, exist_ok=True); f = os.path.join(dst, s.name)
    for end, x in (('', head + types + toc + main_), ('.gpu_resources', big), ('.stream', b'')): open(f + end, 'wb').write(x)
    json.dump({'Version': 1, 'Guid': '%08x-0000-4000-8000-%012x' % (h32(name), h32(name + '2')), 'Name': 'Hina Troops: %s model (local only)' % name, 'Description': 'Built from game data and a third-party model: never share.'}, open(os.path.join(dst, 'manifest.json'), 'w'), indent=1)
    if obj:       # read back from what was written
        q = Unit(dst); m = [m for m in q.rows(q.r(0x64)) if q.r(m + 56) != 0xFFFFFFFF][3]; st = q.rows(q.r(0x5C))[q.r(m + 60)]; sec = m + q.r(m + 124); A = np.frombuffer(bytes(q.g[q.goff + q.r(st + 416):][:q.r(sec + 8) * 56]), 'u1').reshape(-1, 56); J = np.frombuffer(bytes(q.g[q.goff + q.r(st + 424):][:q.r(sec + 16) * 2]), '<u2').reshape(-1, 3) + 1
        p, t, n = np.frombuffer(A[:, 4:16].tobytes(), '<f4').reshape(-1, 3), np.frombuffer(A[:, 20:28].tobytes(), '<f4').reshape(-1, 2), unoct10(np.frombuffer(A[:, 16:20].tobytes(), '<u4').astype(np.int64))
        jn = [s.world[real[x]] for x in table]; w, x = np.frombuffer(A[:, 44:52].tobytes(), '<f2').reshape(-1, 4), A[:, 52:56]; assert x.max() < len(table) and np.abs(w.sum(1) - 1).max() < .01
        np.savez(obj, p=p, uv=t, n=n, t=J - 1, w=w, x=x, names=np.array(need), at=np.array([j[3, :3] for j in jn]))
main(*sys.argv[1:])
