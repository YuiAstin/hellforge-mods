"""The Iron Horus (from "[Blue Archive Weapon] - Takanashi Hoshino" by A-Time, Sketchfab) on the SH-20 Ballistic
Shield's rig, so the game's own fold, draw and holster animations move it.

Usage: python3 iron_horus_build.py <the downloaded glb> <probe folder>

Writes models/iron_horus.glb and textures/iron_horus_albedo.png, textures/flat_normal.png.

- Scaled 1.5x (the SH-20 is larger than the file's shield) and cut on the SH-20's hinges, 0.265 m above and 0.252 m
  below its centre, where the scaled shield's own seams also fall: the top band rides shield_top, the bottom band
  shield_bot, the middle boss. Triangles across a cut are split on it.
- The joints the SH-20's animations move are here at the SH-20's own names, order and rest poses (HellForge.Cli
  unit-joints on 0x967ED15E0BAE363B), so the unit plays the animations the game has under 0x967ED15E0BAE363B: the
  Iron Horus mod's fold (Nexus 17132, used with its author's permission) when its patch is in.
- The file's pistol and shells (left of the shield) are left out.
- Placement in the game's axes (x right, y forward, z up): the shield centred on x and z, its outer face (the dark side)
  forward, its thickness centred 0.07 m forward (the SH-20's own parts sit at y 0.071).
"""
import io, os, sys
import numpy as np
import pygltflib
from PIL import Image

SRC, OUT = sys.argv[1], sys.argv[2]
SCALE, DEPTH = 1.5, 0.07
TOP, BOT = 0.265, -0.252           # the SH-20's hinges; at 1.5x the shield's own seams fall within 6 mm of them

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
R = M[:3, :3]
Wn = N @ R.T

# the game's axes: turned to face forward (outer, +z in the file, to +y), y up in the file to z
G = np.c_[-W[:, 0], W[:, 2], W[:, 1]]
Gn = np.c_[-Wn[:, 0], Wn[:, 2], Wn[:, 1]]
keep = np.all(W[I][:, :, 0] > -0.3, axis=1)          # the pistol and shells sit left of x -0.3
I = I[keep]
G *= SCALE
used = np.unique(I.ravel())
G[:, 1] += DEPTH - (G[used, 1].min() + G[used, 1].max()) / 2
BACK, FRONT = G[used, 1].min(), G[used, 1].max()
print('faces at y', round(BACK, 3), round(FRONT, 3))


def clip(tris, z, keep_above):
    """Splits triangles (lists of (pos, nrm, uv) per corner) on the plane at height z, keeping one side."""
    out = []
    for tri in tris:
        side = [(c[0][2] >= z) == keep_above for c in tri]
        if all(side):
            out.append(tri)
            continue
        if not any(side):
            continue
        poly = []
        for k in range(3):
            a, b = tri[k], tri[(k + 1) % 3]
            ina, inb = side[k], side[(k + 1) % 3]
            if ina:
                poly.append(a)
            if ina != inb:
                t = (z - a[0][2]) / (b[0][2] - a[0][2])
                poly.append(tuple(a[j] + t * (b[j] - a[j]) for j in range(3)))
        for k in range(1, len(poly) - 1):
            out.append([poly[0], poly[k], poly[k + 1]])
    return out


corners = [[(G[v].copy(), Gn[v].copy(), UV[v].copy()) for v in t] for t in I]
bands = {
    'top': clip(corners, TOP, True),
    'mid': clip(clip(corners, TOP, False), BOT, True),
    'bot': clip(corners, BOT, False),
}
print({k: len(v) for k, v in bands.items()})


def to_gltf(v):                 # the game's (x, y, z) as glTF's: HellForge turns (x, y, z) into (x, -z, y)
    return np.array([v[0], v[2], -v[1]])


# joints: name, parent, the game-axes position, the rotation as a game-axes quaternion (x, y, z, w). In the SH-20's own
# order (its bones resource: StingrayEntityRoot, which HellForge adds, then these): HellForge numbers joints depth-first,
# so the joints whose parents rest at the origin hang straight from ballistic_shield_backpack, which keeps every joint
# where the game's clips expect it by number as well as by name.
JOINTS = [
    ('FbxAxisSystem_ConvertNode', None, (0, 0, 0), (0, 0, 0, 1)),
    ('ballistic_shield_backpack', 'FbxAxisSystem_ConvertNode', (0, 0, 0), (0, 0, 0, 1)),
    ('game_mesh', 'ballistic_shield_backpack', (0, 0, 0), (0, 0, 0, 1)),
    ('collision', 'ballistic_shield_backpack', (0, 0, 0), (0, 0, 0, 1)),
    ('skeleton', 'ballistic_shield_backpack', (0, 0, 0), (0, 0, 0, 1)),
    ('g_ballistic_shield', 'ballistic_shield_backpack', (0, 0, 0), (0, 0, -0.70710678, 0.70710678)),
    ('g_ballistic_shield_broken', 'ballistic_shield_backpack', (0, 0.071, 0.066), (0, 0, 0, 1)),
    ('c_collision', 'ballistic_shield_backpack', (0, 0, -0.002), (0, 0, 0, 1)),
    ('boss', 'ballistic_shield_backpack', (0, 0, 0), (0, 0, 0, 1)),
    ('shield_top', 'boss', (0, 0.092, TOP), (0, 0, 0, 1)),
    ('shield_bot', 'boss', (0, 0.092, BOT), (0, 0, 0, 1)),
    # the bands' own joints, after the SH-20's twelve: the clips move boss, shield_top and shield_bot above by number,
    # and the probe's code copies those turns (or a fold of its own) onto these
    ('hs_boss', 'ballistic_shield_backpack', (0, 0, 0), (0, 0, 0, 1)),
    ('hs_top', 'hs_boss', (0, 0.092, TOP), (0, 0, 0, 1)),
    ('hs_bot', 'hs_boss', (0, 0.092, BOT), (0, 0, 0, 1)),
]
world = {}
for name, parent, pos, _ in JOINTS:
    world[name] = np.array(pos, float) + (world[parent] if parent else 0)
# each band is the mesh of its joint's own node, so no extra node comes between the joints
MESHES = [('panel_top', 'hs_top', 'top'), ('panel_mid', 'hs_boss', 'mid'), ('panel_bot', 'hs_bot', 'bot')]

out = pygltflib.GLTF2(asset=pygltflib.Asset(version='2.0'), scene=0)
out.materials = [pygltflib.Material(name='iron_horus')]
nodes, data, views, accs = [], bytearray(), [], []


def add(arr, kind, target):
    global data
    arr = np.ascontiguousarray(arr)
    views.append(pygltflib.BufferView(buffer=0, byteOffset=len(data), byteLength=arr.nbytes, target=target))
    data += arr.tobytes()
    while len(data) % 4:
        data += b'\0'
    ct = 5125 if arr.dtype == np.uint32 else 5126
    a = pygltflib.Accessor(bufferView=len(views) - 1, componentType=ct, count=arr.shape[0] if kind != 'SCALAR' else arr.size, type=kind)
    if kind == 'VEC3' and target == 34962 and len(accs) % 4 == 0:
        a.min, a.max = arr.min(0).tolist(), arr.max(0).tolist()
    accs.append(a)
    return len(accs) - 1


meshes = []
for mname, joint, band in MESHES:
    tris = bands[band]
    pos = np.array([to_gltf(c[0] - world[joint]) for t in tris for c in t], np.float32)
    nrm = np.array([to_gltf(c[1]) for t in tris for c in t], np.float32)
    nrm /= np.linalg.norm(nrm, axis=1, keepdims=True) + 1e-12
    uv = np.array([c[2] for t in tris for c in t], np.float32)
    idx = np.arange(len(pos), dtype=np.uint32)
    p = add(pos, 'VEC3', 34962); n = add(nrm, 'VEC3', 34962); u = add(uv, 'VEC2', 34962); ix = add(idx, 'SCALAR', 34963)
    meshes.append(pygltflib.Mesh(name=mname, primitives=[pygltflib.Primitive(attributes=pygltflib.Attributes(POSITION=p, NORMAL=n, TEXCOORD_0=u), indices=ix, material=0)]))

index = {}
mesh_of = {joint: k for k, (_, joint, _) in enumerate(MESHES)}
for name, parent, pos, rot in JOINTS:
    q = (rot[0], rot[2], -rot[1], rot[3])
    index[name] = len(nodes)
    nodes.append(pygltflib.Node(name=name, translation=to_gltf(np.array(pos, float)).tolist(), rotation=list(q), children=[], mesh=mesh_of.get(name)))
for name, parent, _, _ in JOINTS:
    if parent:
        nodes[index[parent]].children.append(index[name])
for nd in nodes:
    if not nd.children:
        nd.children = None
out.nodes, out.meshes, out.bufferViews, out.accessors = nodes, meshes, views, accs
out.scenes = [pygltflib.Scene(nodes=[0])]
out.buffers = [pygltflib.Buffer(byteLength=len(data))]
out.set_binary_blob(bytes(data))
os.makedirs(f'{OUT}/models', exist_ok=True)
out.save(f'{OUT}/models/iron_horus.glb')

os.makedirs(f'{OUT}/textures', exist_ok=True)
im = g.images[g.textures[g.materials[0].pbrMetallicRoughness.baseColorTexture.index].source]
bv = g.bufferViews[im.bufferView]
Image.open(io.BytesIO(blob[bv.byteOffset:bv.byteOffset + bv.byteLength])).convert('RGB').save(f'{OUT}/textures/iron_horus_albedo.png')
Image.new('RGB', (64, 64), (128, 128, 255)).save(f'{OUT}/textures/flat_normal.png')
print('written')
