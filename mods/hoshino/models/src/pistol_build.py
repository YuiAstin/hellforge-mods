"""Hoshino's pistol (from "[Blue Archive Weapon] - Takanashi Hoshino" by A-Time, Sketchfab, CC BY) as a HellForge
weapon model: the file's pistol, which iron_horus_build.py leaves out, with the joints a pistol needs.

Usage: python3 pistol_build.py <the downloaded glb> <mod folder>

Writes models/pistol.glb (material "iron_horus": the shield's texture holds the pistol's colours too).

- In the file the pistol lies left of the shield (x below -0.3), muzzle up (+y), grip towards the shield (+x). Its four
  shells are separate pieces below it and are left out.
- Game axes: x right, y forward (the muzzle), z up; stored as glTF's Y-up, (x, y, z) to (x, z, -y).
- Scaled to LENGTH overall. The origin is the trigger hand (IK_right), at the top of the grip under the slide.
"""
import sys
import numpy as np
import pygltflib

SRC, OUT = sys.argv[1], sys.argv[2]
LENGTH = 0.21

g = pygltflib.GLTF2().load(SRC)
blob = g.binary_blob()


def acc(i):
    a = g.accessors[i]
    bv = g.bufferViews[a.bufferView]
    dt = {5126: np.float32, 5125: np.uint32, 5123: np.uint16}[a.componentType]
    n = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4}[a.type]
    arr = np.frombuffer(blob, dt, a.count * n, bv.byteOffset + (a.byteOffset or 0))
    return arr.reshape(a.count, n) if n > 1 else arr


prim = g.meshes[0].primitives[0]
P = acc(prim.attributes.POSITION).astype(np.float64)
N = acc(prim.attributes.NORMAL).astype(np.float64)
UV = acc(prim.attributes.TEXCOORD_0).astype(np.float64)
I = acc(prim.indices).astype(np.int64).reshape(-1, 3)
M = np.eye(4)
for node in g.nodes[:5]:
    if node.matrix:
        M = M @ np.array(node.matrix).reshape(4, 4).T
W = (np.c_[P, np.ones(len(P))] @ M.T)[:, :3]
Wn = N @ M[:3, :3].T

# the pistol's triangles: left of the shield, in pieces joined by shared positions; the shells are the small pieces
side = I[np.all(W[I][:, :, 0] < -0.3, axis=1)]
key = {tuple(np.round(W[v], 5)): v for v in np.unique(side)}
canon = {v: key[tuple(np.round(W[v], 5))] for v in np.unique(side)}
parent = {v: v for v in key.values()}


def find(a):
    while parent[a] != a:
        parent[a] = parent[parent[a]]
        a = parent[a]
    return a


for t in side:
    a, b, c = (find(canon[v]) for v in t)
    parent[b] = a
    parent[find(c)] = a
groups = {}
for k, t in enumerate(side):
    groups.setdefault(find(canon[t[0]]), []).append(k)
pieces = sorted(groups.values(), key=len, reverse=True)
for p in pieces:
    v = W[np.unique(side[p])]
    print('piece: %4d triangles, y %.3f .. %.3f' % (len(p), v[:, 1].min(), v[:, 1].max()))
keep = [k for p in pieces if W[np.unique(side[p])][:, 1].min() > 0 for k in p]   # the shells lie below y 0
tris = side[keep]
print('pistol: %d triangles' % len(tris))

# to the game's axes: x right = the file's z, y forward = the file's y, z up = minus the file's x
G = np.c_[W[:, 2], W[:, 1], -W[:, 0]]
Gn = np.c_[Wn[:, 2], Wn[:, 1], -Wn[:, 0]]
used = np.unique(tris)
lo, hi = G[used].min(0), G[used].max(0)
s = LENGTH / (hi[1] - lo[1])
G = (G - (lo + hi) / 2) * s
lo, hi = G[used].min(0), G[used].max(0)
# the grip: the part below the slide; the slide's bottom is where the grip's width starts
slide_bottom = lo[2] + (hi[2] - lo[2]) * 0.62
below = used[G[used, 2] < slide_bottom]
grip_y = G[below, 1].mean()
hand = np.array([0.0, grip_y, slide_bottom - 0.02])
G -= hand
lo, hi = G[used].min(0), G[used].max(0)
print('pistol: x %.3f..%.3f, y %.3f..%.3f, z %.3f..%.3f (m)' % (lo[0], hi[0], lo[1], hi[1], lo[2], hi[2]))

# the magazine well: the grip's middle a little above the grip's bottom, below the trigger guard (the grip alone there);
# the magazine (hers, or a drum) hangs from it. 0.4.0 had it at the trigger hand's y and the grip's bottom: too far
# forward and too low (played)
band = used[(G[used, 2] > lo[2] + 0.005) & (G[used, 2] < lo[2] + 0.03)]   # the grip alone
mag_well = (0.0, float((G[band, 1].min() + G[band, 1].max()) / 2), float(lo[2] + 0.045))
print('magazine well at y %.3f, z %.3f' % mag_well[1:])

JOINTS = {
    'IK_right': (0.0, 0.0, 0.0),
    'IK_left': (-0.025, 0.01, -0.035),
    'sight': (0.0, lo[1] + 0.01, hi[2] + 0.005),
    'attach_muzzle': (0.0, hi[1], hi[2] - 0.02),
    'ejector': (0.008, (lo[1] + hi[1]) * 0.35, hi[2] - 0.01),
    'attach_mag': mag_well,
    # at the slide's rear above the trigger hand, where a Beretta's optic plate sits, below the front sight's bump (played:
    # the slide's middle drew it ahead of and above the slide)
    'attach_optic': (0.0, -0.035, hi[2] - 0.027),
    'attach_paintjob': (0.0, 0.0, 0.02),
    'attach_underbarrel': (0.0, hi[1] - 0.045, 0.012),   # under the barrel, ahead of the trigger guard
}
# joints every game weapon has (the P-2's, the Defender's, the Liberator's and the Stalwart's units) and the file's
# pistol had none of: the root ones at the origin, its centre of mass (cog) and its ammunition at the magazine well.
# Played: with the Iron Horus up in first person, the game moved its own weapons' view to the shield, not hers
JOINTS.update({
    'root': (0.0, 0.0, 0.0),
    'boss': (0.0, 0.0, 0.0),
    'pivot': (0.0, 0.0, 0.0),
    'shadow_mesh': (0.0, 0.0, 0.0),
    'cog': (0.0, (lo[1] + hi[1]) / 2, (lo[2] + hi[2]) / 2),
    'attach_ammo': JOINTS['attach_mag'],
})


def to_gltf(v):
    return np.c_[v[..., 0], v[..., 2], -v[..., 1]] if v.ndim > 1 else np.array([v[0], v[2], -v[1]])


pos = to_gltf(G[tris].reshape(-1, 3)).astype(np.float32)
nrm = to_gltf(Gn[tris].reshape(-1, 3)).astype(np.float32)
nrm /= np.linalg.norm(nrm, axis=1, keepdims=True) + 1e-12
uv = UV[tris].reshape(-1, 2).astype(np.float32)
idx = np.arange(len(pos), dtype=np.uint32)
data = b''.join(a.tobytes() for a in (pos, nrm, uv, idx))
# The game's weapons turn attach_underbarrel half round about the barrel (the P-2's, the Liberator's and the One-Two's:
# game rotation 0, 1, 0, 0); the underbarrel models are made for that and hang wrong without it. HellForge reads a
# glTF rotation as the game's (x, -z, y, w), so the game's half round about y is glTF's about z
TURNED = {'attach_underbarrel': [0.0, 0.0, 1.0, 0.0]}
# The hands' joints turned as the P-2's are (its unit's IK_right and IK_left, game xyzw, as glTF's (x, z, -y, w)): every
# game weapon's IK joints are turned so, hers were not, and with the Iron Horus up in first person the game's weapons
# came up behind its window while hers stayed low (played)
def _game_to_gltf(q):
    return [q[0], q[2], -q[1], q[3]]
TURNED['IK_right'] = _game_to_gltf([0.5653195476799705, 0.363416799353402, 0.43710739892155936, 0.5977283411708663])
TURNED['IK_left'] = _game_to_gltf([0.6450525978501113, 0.4759784793610151, -0.45362190136594016, -0.3893312441192446])


def save(path, joints):
    out = pygltflib.GLTF2(asset=pygltflib.Asset(version='2.0'), scene=0)
    nodes = [pygltflib.Node(name='body', mesh=0)]
    for name, at in joints.items():
        nodes.append(pygltflib.Node(name=name, translation=to_gltf(np.array(at, float)).tolist(), rotation=TURNED.get(name)))
    out.nodes = nodes
    out.scenes = [pygltflib.Scene(nodes=list(range(len(nodes))))]
    out.materials = [pygltflib.Material(name='iron_horus')]
    off, bvs = 0, []
    for a, tgt in ((pos, 34962), (nrm, 34962), (uv, 34962), (idx, 34963)):
        bvs.append(pygltflib.BufferView(buffer=0, byteOffset=off, byteLength=a.nbytes, target=tgt))
        off += a.nbytes
    out.bufferViews = bvs
    out.accessors = [
        pygltflib.Accessor(bufferView=0, componentType=5126, count=len(pos), type='VEC3', min=pos.min(0).tolist(), max=pos.max(0).tolist()),
        pygltflib.Accessor(bufferView=1, componentType=5126, count=len(pos), type='VEC3'),
        pygltflib.Accessor(bufferView=2, componentType=5126, count=len(pos), type='VEC2'),
        pygltflib.Accessor(bufferView=3, componentType=5125, count=idx.size, type='SCALAR')]
    out.meshes = [pygltflib.Mesh(primitives=[pygltflib.Primitive(attributes=pygltflib.Attributes(POSITION=0, NORMAL=1, TEXCOORD_0=2), indices=3, material=0)])]
    out.buffers = [pygltflib.Buffer(byteLength=len(data))]
    out.set_binary_blob(data)
    out.save(path)
    print('wrote', path)


save(OUT + '/models/pistol.glb', JOINTS)
# the laser sight (the P-69 Veto's) is drawn ahead of where the game's own underbarrels sit (played): a unit of its own
# with the joint further back, chosen by the pistol's unit when it carries the laser
LASER_BACK = 0.07   # (played: 4 cm still left it ahead of the slide)
save(OUT + '/models/pistol_laser.glb', dict(JOINTS, attach_underbarrel=(0.0, JOINTS['attach_underbarrel'][1] - LASER_BACK, JOINTS['attach_underbarrel'][2])))
# the Stoker's flamethrower hangs from its joint well above where the others do (played: it covered the slide): a unit
# of its own with the joint lower
FLAMER_DOWN = 0.08
save(OUT + '/models/pistol_flamer.glb', dict(JOINTS, attach_underbarrel=(0.0, JOINTS['attach_underbarrel'][1], JOINTS['attach_underbarrel'][2] - FLAMER_DOWN)))


# Her magazine: the game spawns a magazine unit at attach_mag (the weapon's own magazine attachment is the P-2's, in a
# package HellForge cannot load), so the reload has a magazine to take out. The grip's base plate and the magazine body
# under it, in attach_mag's frame.
mag_at = np.array(JOINTS['attach_mag'])
plate = tris[np.all(G[tris][:, :, 2] < lo[2] + 0.012, axis=1)]
mpos = (G[plate].reshape(-1, 3) - mag_at)
mnrm = Gn[plate].reshape(-1, 3)
muv = UV[plate].reshape(-1, 2)
# the body: a box inside the grip, coloured as the plate's first corner
w, d = 0.011, 0.016
b0, b1 = lo[2] - mag_at[2], 0.03   # from the grip's bottom up past the well
box = np.array([[-w, -d, b0], [w, -d, b0], [w, d, b0], [-w, d, b0], [-w, -d, b1], [w, -d, b1], [w, d, b1], [-w, d, b1]])
faces = [(0, 1, 5, 4, (0, -1, 0)), (1, 2, 6, 5, (1, 0, 0)), (2, 3, 7, 6, (0, 1, 0)), (3, 0, 4, 7, (-1, 0, 0)), (4, 5, 6, 7, (0, 0, 1)), (0, 3, 2, 1, (0, 0, -1))]
bpos, bnrm = [], []
for a_, b_, c_, d_, n in faces:
    for t in ((a_, b_, c_), (a_, c_, d_)):
        bpos += [box[k] for k in t]
        bnrm += [n] * 3
bpos, bnrm = np.array(bpos), np.array(bnrm, float)
buv = np.repeat(muv[:1], len(bpos), axis=0) if len(muv) else np.zeros((len(bpos), 2))
mpos = to_gltf(np.r_[mpos, bpos]).astype(np.float32)
mnrm = to_gltf(np.r_[mnrm, bnrm]).astype(np.float32)
mnrm /= np.linalg.norm(mnrm, axis=1, keepdims=True) + 1e-12
muv = np.r_[muv, buv].astype(np.float32)
midx = np.arange(len(mpos), dtype=np.uint32)
mdata = b''.join(a.tobytes() for a in (mpos, mnrm, muv, midx))
mag = pygltflib.GLTF2(asset=pygltflib.Asset(version='2.0'), scene=0, scenes=[pygltflib.Scene(nodes=[0])])
mag.nodes = [pygltflib.Node(name='body', mesh=0)]
mag.materials = [pygltflib.Material(name='iron_horus')]
off, bvs = 0, []
for a, tgt in ((mpos, 34962), (mnrm, 34962), (muv, 34962), (midx, 34963)):
    bvs.append(pygltflib.BufferView(buffer=0, byteOffset=off, byteLength=a.nbytes, target=tgt))
    off += a.nbytes
mag.bufferViews = bvs
mag.accessors = [
    pygltflib.Accessor(bufferView=0, componentType=5126, count=len(mpos), type='VEC3', min=mpos.min(0).tolist(), max=mpos.max(0).tolist()),
    pygltflib.Accessor(bufferView=1, componentType=5126, count=len(mpos), type='VEC3'),
    pygltflib.Accessor(bufferView=2, componentType=5126, count=len(mpos), type='VEC2'),
    pygltflib.Accessor(bufferView=3, componentType=5125, count=midx.size, type='SCALAR')]
mag.meshes = [pygltflib.Mesh(primitives=[pygltflib.Primitive(attributes=pygltflib.Attributes(POSITION=0, NORMAL=1, TEXCOORD_0=2), indices=3, material=0)])]
mag.buffers = [pygltflib.Buffer(byteLength=len(mdata))]
mag.set_binary_blob(mdata)
mag.save(OUT + '/models/pistol_mag.glb')
print('wrote', OUT + '/models/pistol_mag.glb', len(plate), 'plate triangles')

# Her silencer: the game has none among its muzzle attachments, so a plain tube of hers, drawn as the muzzle unit at
# attach_muzzle, forward along the barrel, coloured as the muzzle's own end
SIL_LEN, SIL_R, SIDES = 0.11, 0.0135, 16
tip = used[np.argmax(G[used, 1])]
suv = UV[tip].astype(np.float32)
ring = [(SIL_R * np.cos(2 * np.pi * k / SIDES), SIL_R * np.sin(2 * np.pi * k / SIDES)) for k in range(SIDES)]
spos, snrm = [], []
for k in range(SIDES):
    (x0, z0), (x1, z1) = ring[k], ring[(k + 1) % SIDES]
    n0, n1 = (x0 / SIL_R, 0, z0 / SIL_R), (x1 / SIL_R, 0, z1 / SIL_R)
    a, b, c, d = (x0, 0, z0), (x1, 0, z1), (x1, SIL_LEN, z1), (x0, SIL_LEN, z0)
    spos += [a, c, b, a, d, c]
    snrm += [n0, n1, n1, n0, n0, n1]
    spos += [(0, SIL_LEN, 0), (x0, SIL_LEN, z0), (x1, SIL_LEN, z1)]   # the front cap
    snrm += [(0, 1, 0)] * 3
spos = to_gltf(np.array(spos, float)).astype(np.float32)
snrm = to_gltf(np.array(snrm, float)).astype(np.float32)
suvs = np.repeat(suv[None], len(spos), axis=0)
sidx = np.arange(len(spos), dtype=np.uint32)
sdata = b''.join(a_.tobytes() for a_ in (spos, snrm, suvs, sidx))
sil = pygltflib.GLTF2(asset=pygltflib.Asset(version='2.0'), scene=0, scenes=[pygltflib.Scene(nodes=[0])])
sil.nodes = [pygltflib.Node(name='body', mesh=0)]
sil.materials = [pygltflib.Material(name='iron_horus')]
off, bvs = 0, []
for a_, tgt in ((spos, 34962), (snrm, 34962), (suvs, 34962), (sidx, 34963)):
    bvs.append(pygltflib.BufferView(buffer=0, byteOffset=off, byteLength=a_.nbytes, target=tgt))
    off += a_.nbytes
sil.bufferViews = bvs
sil.accessors = [
    pygltflib.Accessor(bufferView=0, componentType=5126, count=len(spos), type='VEC3', min=spos.min(0).tolist(), max=spos.max(0).tolist()),
    pygltflib.Accessor(bufferView=1, componentType=5126, count=len(spos), type='VEC3'),
    pygltflib.Accessor(bufferView=2, componentType=5126, count=len(spos), type='VEC2'),
    pygltflib.Accessor(bufferView=3, componentType=5125, count=sidx.size, type='SCALAR')]
sil.meshes = [pygltflib.Mesh(primitives=[pygltflib.Primitive(attributes=pygltflib.Attributes(POSITION=0, NORMAL=1, TEXCOORD_0=2), indices=3, material=0)])]
sil.buffers = [pygltflib.Buffer(byteLength=len(sdata))]
sil.set_binary_blob(sdata)
sil.save(OUT + '/models/pistol_silencer.glb')
print('wrote', OUT + '/models/pistol_silencer.glb')
