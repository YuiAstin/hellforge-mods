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

JOINTS = {
    'IK_right': (0.0, 0.0, 0.0),
    'IK_left': (-0.025, 0.01, -0.035),
    'sight': (0.0, lo[1] + 0.01, hi[2] + 0.005),
    'attach_muzzle': (0.0, hi[1], hi[2] - 0.02),
    'ejector': (0.008, (lo[1] + hi[1]) * 0.35, hi[2] - 0.01),
    'attach_mag': (0.0, 0.0, lo[2]),
    'attach_optic': (0.0, (lo[1] + hi[1]) * 0.5, hi[2]),
    'attach_paintjob': (0.0, 0.0, 0.02),
}


def to_gltf(v):
    return np.c_[v[..., 0], v[..., 2], -v[..., 1]] if v.ndim > 1 else np.array([v[0], v[2], -v[1]])


pos = to_gltf(G[tris].reshape(-1, 3)).astype(np.float32)
nrm = to_gltf(Gn[tris].reshape(-1, 3)).astype(np.float32)
nrm /= np.linalg.norm(nrm, axis=1, keepdims=True) + 1e-12
uv = UV[tris].reshape(-1, 2).astype(np.float32)
idx = np.arange(len(pos), dtype=np.uint32)
data = b''.join(a.tobytes() for a in (pos, nrm, uv, idx))
out = pygltflib.GLTF2(asset=pygltflib.Asset(version='2.0'), scene=0)
nodes = [pygltflib.Node(name='body', mesh=0)]
for name, at in JOINTS.items():
    nodes.append(pygltflib.Node(name=name, translation=to_gltf(np.array(at, float)).tolist()))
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
out.save(OUT + '/models/pistol.glb')
print('wrote', OUT + '/models/pistol.glb')
