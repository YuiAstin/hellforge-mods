"""The Iron Horus (from "[Blue Archive Weapon] - Takanashi Hoshino" by A-Time, Sketchfab) as three bands that the probe
places on the SH-20 Ballistic Shield's animated joints, so the game's draw and holster (or the Iron Horus mod's fold)
move them.

Usage: python3 iron_horus_build.py <the downloaded glb> <probe folder>

Writes models/band_{top,mid,bot,window}.glb, models/rig.glb and textures/iron_horus_albedo.png, textures/flat_normal.png.

- Scaled 1.5x (the SH-20 is larger than the file's shield) and cut on the SH-20's hinges, 0.265 m above and 0.252 m
  below its centre, where the scaled shield's own seams also fall: the top band rides shield_top, the bottom band
  shield_bot, the middle boss. Triangles across a cut are split on it.
- Each band is in its joint's frame, from the SH-20's rest poses (HellForge.Cli unit-joints on 0x967ED15E0BAE363B).
  The Iron Horus mod's fold (Nexus 17132) is used with its author's permission.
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


def clip(tris, z, keep_above, axis=2):
    """Splits triangles (lists of (pos, nrm, uv) per corner) on the plane at z along axis (2: height), keeping one side."""
    out = []
    for tri in tris:
        side = [(c[0][axis] >= z) == keep_above for c in tri]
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
                t = (z - a[0][axis]) / (b[0][axis] - a[0][axis])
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
# The window: a slot in the top band, where the SH-20's own viewport is (Yui: the windows are up top), hidden while she
# aims in first person so she sees past the shield (the Iron Horus mod's way, from HAL9000/FAL9000's Immersive First
# Person View); the rest of the top band stays
WX, WZ0, WZ1 = 0.20, 0.39, 0.64   # down 5 cm (played), and up to where a two-handed weapon pushes the shield down to
top = bands['top']
inner = clip(clip(top, -WX, True, 0), WX, False, 0)
bands['window'] = clip(clip(inner, WZ0, True), WZ1, False)
bands['top'] = clip(top, -WX, False, 0) + clip(top, WX, True, 0) + clip(inner, WZ0, False) + clip(inner, WZ1, True)
print({k: len(v) for k, v in bands.items()})


def to_gltf(v):                 # the game's (x, y, z) as glTF's: HellForge turns (x, y, z) into (x, -z, y)
    return np.array([v[0], v[2], -v[1]])


# the SH-20's joints the bands ride: name, parent, the game-axes position, the rotation (x, y, z, w)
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
    # the SH-20's look_hole (named in HD2SDK's bone hash list): the game's first-person view with the shield up looks
    # through it (played: the camera sat right behind it). At the window's centre, the SH-20's 0.03 m behind the boss
    ('look_hole', 'ballistic_shield_backpack', (0, -0.03, (WZ0 + WZ1) / 2), (0, 0, 0, 1)),
]
world = {}
for name, parent, pos, _ in JOINTS:
    world[name] = np.array(pos, float) + (world[parent] if parent else 0)
MESHES = [('panel_top', 'shield_top', 'top'), ('panel_mid', 'boss', 'mid'), ('panel_bot', 'shield_bot', 'bot'), ('panel_window', 'shield_top', 'window')]

# The bands as units of their own (band_top, band_mid, band_bot), each in its joint's frame: the probe places them on
# the SH-20's animated joints every frame, as HellForge 0.5.0-beta's model units draw every mesh at rest.
for mname, joint, band in MESHES:
    tris = bands[band]
    pos = np.array([to_gltf(c[0] - world[joint]) for t in tris for c in t], np.float32)
    nrm = np.array([to_gltf(c[1]) for t in tris for c in t], np.float32)
    nrm /= np.linalg.norm(nrm, axis=1, keepdims=True) + 1e-12
    uv = np.array([c[2] for t in tris for c in t], np.float32)
    idx = np.arange(len(pos), dtype=np.uint32)
    blob_ = b''.join(a.tobytes() for a in (pos, nrm, uv, idx))
    one = pygltflib.GLTF2(asset=pygltflib.Asset(version='2.0'), scene=0, scenes=[pygltflib.Scene(nodes=[0])])
    one.nodes = [pygltflib.Node(name='band', mesh=0)]
    one.materials = [pygltflib.Material(name='iron_horus')]
    off, bvs = 0, []
    for a, tgt in ((pos, 34962), (nrm, 34962), (uv, 34962), (idx, 34963)):
        bvs.append(pygltflib.BufferView(buffer=0, byteOffset=off, byteLength=a.nbytes, target=tgt))
        off += a.nbytes
    one.bufferViews = bvs
    one.accessors = [
        pygltflib.Accessor(bufferView=0, componentType=5126, count=len(pos), type='VEC3', min=pos.min(0).tolist(), max=pos.max(0).tolist()),
        pygltflib.Accessor(bufferView=1, componentType=5126, count=len(pos), type='VEC3'),
        pygltflib.Accessor(bufferView=2, componentType=5126, count=len(pos), type='VEC2'),
        pygltflib.Accessor(bufferView=3, componentType=5125, count=idx.size, type='SCALAR')]
    one.meshes = [pygltflib.Mesh(primitives=[pygltflib.Primitive(attributes=pygltflib.Attributes(POSITION=0, NORMAL=1, TEXCOORD_0=2), indices=3, material=0)])]
    one.buffers = [pygltflib.Buffer(byteLength=len(blob_))]
    one.set_binary_blob(blob_)
    one.save(f'{OUT}/models/{mname.replace("panel", "band")}.glb')

# The rig the SH-20 wears in place of its own unit: its twelve joints in its order (HellForge numbers them depth-first,
# and the clips find them by number), so its clips, or the Iron Horus mod's, play on them; its one mesh is a 1 mm
# triangle, as a model unit needs a mesh and the bands are what shows.
rig = pygltflib.GLTF2(asset=pygltflib.Asset(version='2.0'), scene=0, scenes=[pygltflib.Scene(nodes=[0])])
tri = np.array([[0, 0, 0], [0.001, 0, 0], [0, 0.001, 0]], np.float32)
tn = np.array([[0, 0, 1]] * 3, np.float32)
tuv = np.zeros((3, 2), np.float32)
ti = np.arange(3, dtype=np.uint32)
rblob = b''.join(a.tobytes() for a in (tri, tn, tuv, ti))
off, bvs = 0, []
for a, tgt in ((tri, 34962), (tn, 34962), (tuv, 34962), (ti, 34963)):
    bvs.append(pygltflib.BufferView(buffer=0, byteOffset=off, byteLength=a.nbytes, target=tgt))
    off += a.nbytes
rig.bufferViews = bvs
rig.accessors = [
    pygltflib.Accessor(bufferView=0, componentType=5126, count=3, type='VEC3', min=tri.min(0).tolist(), max=tri.max(0).tolist()),
    pygltflib.Accessor(bufferView=1, componentType=5126, count=3, type='VEC3'),
    pygltflib.Accessor(bufferView=2, componentType=5126, count=3, type='VEC2'),
    pygltflib.Accessor(bufferView=3, componentType=5125, count=3, type='SCALAR')]
rig.materials = [pygltflib.Material(name='iron_horus')]
rig.meshes = [pygltflib.Mesh(primitives=[pygltflib.Primitive(attributes=pygltflib.Attributes(POSITION=0, NORMAL=1, TEXCOORD_0=2), indices=3, material=0)])]
rig.buffers = [pygltflib.Buffer(byteLength=len(rblob))]
rig.set_binary_blob(rblob)
rnodes, rindex = [], {}
for name, parent, pos, rot in JOINTS:
    rindex[name] = len(rnodes)
    rnodes.append(pygltflib.Node(name=name, translation=to_gltf(np.array(pos, float)).tolist(), rotation=[rot[0], rot[2], -rot[1], rot[3]], children=[]))
for name, parent, _, _ in JOINTS:
    if parent:
        rnodes[rindex[parent]].children.append(rindex[name])
rnodes[rindex['boss']].mesh = 0
for nd in rnodes:
    if not nd.children:
        nd.children = None
rig.nodes = rnodes
rig.save(f'{OUT}/models/rig.glb')

os.makedirs(f'{OUT}/textures', exist_ok=True)
im = g.images[g.textures[g.materials[0].pbrMetallicRoughness.baseColorTexture.index].source]
bv = g.bufferViews[im.bufferView]
Image.open(io.BytesIO(blob[bv.byteOffset:bv.byteOffset + bv.byteLength])).convert('RGB').save(f'{OUT}/textures/iron_horus_albedo.png')
Image.new('RGB', (64, 64), (128, 128, 255)).save(f'{OUT}/textures/flat_normal.png')
print('written')
