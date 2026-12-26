"""Macchiato's WA 2000 as a HellForge weapon model, from "Walther WA 2000 Semi-auto Sniper Rifle" by DaLivelyGhost
(Sketchfab, CC BY 4.0: https://sketchfab.com/3d-models/walther-wa-2000-semi-auto-sniper-rifle-d9d4b04eb0294e41b412184c9141c4e8).

Usage: python3 wa2000_build.py <the downloaded glb> <mod folder> [preview.png]

Writes models/wa2000.glb (one mesh, material "WA2000") and textures/wa2000_albedo.png (the file's sixteen colour
textures, one tile each of a 4 x 4 sheet).

- In the file the rifle lies along x (muzzle +x), up is +y, and it is about 5 units long. Game axes: x right, y forward
  (the muzzle), z up, metres; stored as glTF's Y-up, (x, y, z) to (x, z, -y). Scaled to LENGTH overall.
- The origin is the trigger hand (IK_right), at the top of the pistol grip.
- LEFT_OUT: parts to leave out, were the game to draw its own there (a weapon's attachments are its base's units,
  drawn at the attach_ joints). The scope: played with the file's own, the first-person view sat under it.
"""
import io
import sys
import numpy as np
import pygltflib
from PIL import Image

SRC, OUT = sys.argv[1], sys.argv[2]
PREVIEW = sys.argv[3] if len(sys.argv) > 3 else None
LENGTH = 0.905
TILE, GRID, PAD = 512, 4, 6
LEFT_OUT = ('Scope',)   # the game's own optic is drawn at attach_optic: its lens is seen through and has the reticle

g = pygltflib.GLTF2().load(SRC)
blob = g.binary_blob()


def acc(i):
    a = g.accessors[i]
    bv = g.bufferViews[a.bufferView]
    dt = {5126: np.float32, 5125: np.uint32, 5123: np.uint16, 5121: np.uint8}[a.componentType]
    n = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4}[a.type]
    size = dt().itemsize * n
    stride = bv.byteStride or size
    raw = np.frombuffer(blob, np.uint8, (a.count - 1) * stride + size, bv.byteOffset + (a.byteOffset or 0))
    return np.lib.stride_tricks.as_strided(raw, (a.count, size), (stride, 1)).copy().view(dt).reshape(a.count, n)


def local(n):
    if n.matrix:
        return np.array(n.matrix).reshape(4, 4).T
    m = np.eye(4)
    if n.scale:
        m = np.diag(list(n.scale) + [1]) @ m
    if n.rotation:
        x, y, z, w = n.rotation
        t = np.eye(4)
        t[:3, :3] = [[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)], [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                     [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]]
        m = t @ m
    if n.translation:
        t = np.eye(4)
        t[:3, 3] = n.translation
        m = t @ m
    return m


world = {}


def walk(i, m):
    world[i] = m @ local(g.nodes[i])
    for c in g.nodes[i].children or []:
        walk(c, world[i])


for r in g.scenes[g.scene or 0].nodes:
    walk(r, np.eye(4))

# every part in the file's space, its UVs moved into its material's tile of the sheet
parts = []
for i, node in enumerate(g.nodes):
    if node.mesh is None:
        continue
    for p in g.meshes[node.mesh].primitives:
        name = g.materials[p.material].name
        P = acc(p.attributes.POSITION).astype(np.float64)
        N = acc(p.attributes.NORMAL).astype(np.float64)
        UV = acc(p.attributes.TEXCOORD_0).astype(np.float64)
        I = acc(p.indices).astype(np.int64).reshape(-1, 3)
        W = (np.c_[P, np.ones(len(P))] @ world[i].T)[:, :3]
        Wn = N @ np.linalg.inv(world[i][:3, :3])          # normals: the inverse transpose
        if np.linalg.det(world[i][:3, :3]) < 0:
            I = I[:, ::-1]
        col, row = p.material % GRID, p.material // GRID
        inner = (TILE - 2 * PAD) / TILE
        uv = (np.c_[col, row] + PAD / TILE + np.clip(UV, 0, 1) * inner) / GRID
        parts.append(dict(name=name, W=W, Wn=Wn, uv=uv, I=I, material=p.material))

allW = np.vstack([p['W'] for p in parts])
lo, hi = allW.min(0), allW.max(0)
scale = LENGTH / (hi[0] - lo[0])


def game(w, origin=np.zeros(3)):
    """the file's (x, y, z) to the game's (right, forward, up), in metres"""
    return np.c_[w[:, 2], w[:, 0], w[:, 1]] * scale - origin


centre = {p['name']: game(p['W']).mean(0) for p in parts}
box = {p['name']: (game(p['W']).min(0), game(p['W']).max(0)) for p in parts}

# ---- where things are on it, measured on a side view (metres from the butt's end and from its lowest point) -----------
BACK, LOW = game(allW)[:, 1].min(), game(allW)[:, 2].min()
GRIP = np.array([0.0, 0.295, 0.060])          # the middle of the pistol grip, behind the trigger guard
BORE = 0.150
# the AR-23 Liberator's trigger hand is at (0.038, -0.094, 0.001) from its unit's origin (HellForge's models page): the
# same here, so she holds it as the game's rifles are held
HAND = np.array([0.038, -0.094, 0.001])
origin = np.array([0.0, BACK + GRIP[1], LOW + GRIP[2]]) - np.array([0.0, HAND[1], HAND[2]])


def at(y, z, x=0.0):
    """a place measured on the side view, as the unit's own coordinates"""
    return (x, BACK + y - origin[1], LOW + z - origin[2])


JOINTS = {
    'IK_right': tuple(HAND),
    'IK_left': at(0.580, 0.095, -0.074),      # under the fore-end
    'sight': at(0.250, 0.232),                # the scope's axis, at its rear
    'attach_muzzle': at(0.905, BORE),
    'attach_mag': at(0.180, 0.118),           # the magazine well, behind the grip
    'attach_optic': at(0.420, 0.195),         # on the rail, between the file's scope rings
    'attach_underbarrel': at(0.700, 0.087),
    'attach_paintjob': at(0.380, 0.150),
    'ejector': at(0.420, 0.155, 0.017),       # the port, on the right
}
JOINTS.update({
    'root': (0.0, 0.0, 0.0), 'boss': (0.0, 0.0, 0.0), 'pivot': (0.0, 0.0, 0.0), 'shadow_mesh': (0.0, 0.0, 0.0),
    'cog': at(0.400, 0.140),
    'attach_ammo': at(0.180, 0.118),
})
# the game's weapons turn attach_underbarrel half round about the barrel (as Hoshino's pistol's, this repo)
TURNED = {'attach_underbarrel': [0.0, 0.0, 1.0, 0.0]}


def to_gltf(v):
    return np.c_[v[..., 0], v[..., 2], -v[..., 1]] if v.ndim > 1 else np.array([v[0], v[2], -v[1]])


kept = [p for p in parts if p['name'] not in LEFT_OUT]
pos, nrm, uvs, idx, base = [], [], [], [], 0
for p in kept:
    G = game(p['W'], origin)
    n = np.c_[p['Wn'][:, 2], p['Wn'][:, 0], p['Wn'][:, 1]]
    n /= np.linalg.norm(n, axis=1, keepdims=True) + 1e-12
    pos.append(to_gltf(G))
    nrm.append(to_gltf(n))
    uvs.append(p['uv'])
    idx.append(p['I'] + base)
    base += len(G)
pos, nrm, uvs = (np.vstack(a).astype(np.float32) for a in (pos, nrm, uvs))
idx = np.vstack(idx).astype(np.uint32).reshape(-1)
data = b''.join(a.tobytes() for a in (pos, nrm, uvs, idx))
out = pygltflib.GLTF2(asset=pygltflib.Asset(version='2.0'), scene=0)
nodes = [pygltflib.Node(name='body', mesh=0)]
for name, where in JOINTS.items():
    nodes.append(pygltflib.Node(name=name, translation=to_gltf(np.array(where, float)).tolist(), rotation=TURNED.get(name)))
out.nodes = nodes
out.scenes = [pygltflib.Scene(nodes=list(range(len(nodes))))]
out.materials = [pygltflib.Material(name='WA2000')]
off, bvs = 0, []
for a, tgt in ((pos, 34962), (nrm, 34962), (uvs, 34962), (idx, 34963)):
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
out.save(OUT + '/models/wa2000.glb')
print('wrote models/wa2000.glb: %d vertices, %d triangles, %.3f m long' % (len(pos), idx.size // 3, LENGTH))

# ---- the colour sheet: each material's own texture in its tile, its edge spread into the tile's margin ---------------------
sheet = Image.new('RGB', (TILE * GRID, TILE * GRID))
for k, m in enumerate(g.materials):
    bv = g.bufferViews[g.images[g.textures[m.pbrMetallicRoughness.baseColorTexture.index].source].bufferView]
    im = Image.open(io.BytesIO(blob[bv.byteOffset:bv.byteOffset + bv.byteLength])).convert('RGB')
    inner = TILE - 2 * PAD
    a = np.asarray(im.resize((inner, inner), Image.LANCZOS))
    a = np.pad(a, ((PAD, PAD), (PAD, PAD), (0, 0)), mode='edge')
    sheet.paste(Image.fromarray(a), ((k % GRID) * TILE, (k // GRID) * TILE))
sheet.save(OUT + '/textures/wa2000_albedo.png')
print('wrote textures/wa2000_albedo.png', sheet.size)

if PREVIEW:
    from PIL import ImageDraw
    S, W_, H_ = 1900, 1900, 760
    im = Image.new('RGB', (W_, H_), (20, 20, 24))
    d = ImageDraw.Draw(im)
    px = lambda y, z: (60 + (y - BACK + origin[1]) * S, H_ - 80 - (z - LOW + origin[2]) * S)
    tex = np.asarray(sheet)
    for p in kept:
        G = game(p['W'], origin)
        for t in p['I'][::2]:
            c = tex[min(tex.shape[0] - 1, int(p['uv'][t[0], 1] * tex.shape[0])), min(tex.shape[1] - 1, int(p['uv'][t[0], 0] * tex.shape[1]))]
            pts = [px(G[v, 1], G[v, 2]) for v in t]
            d.polygon(pts, fill=tuple(int(x) for x in np.clip(c.astype(int) + 25, 0, 255)))
    for name, w in JOINTS.items():
        x, y = px(w[1], w[2])
        d.ellipse([x - 5, y - 5, x + 5, y + 5], outline=(255, 80, 80), width=2)
        d.text((x + 7, y - 14), name, fill=(255, 200, 80))
    im.save(PREVIEW)
