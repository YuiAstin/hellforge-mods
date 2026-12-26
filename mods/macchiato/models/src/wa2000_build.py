"""Macchiato's WA 2000 as a HellForge weapon model, from "Walther WA 2000 Semi-auto Sniper Rifle" by DaLivelyGhost
(Sketchfab, CC BY 4.0: https://sketchfab.com/3d-models/walther-wa-2000-semi-auto-sniper-rifle-d9d4b04eb0294e41b412184c9141c4e8).

Usage: python3 wa2000_build.py <the downloaded glb> <mod folder> [preview.png]

Writes models/wa2000.glb (one mesh, material "WA2000") and textures/wa2000_base_data.png and wa2000_zones_*.png (the
file's sixteen materials, one tile each of a 4 x 4 sheet).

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
LENGTH = 0.905 * 1.25   # the real rifle's length, and a quarter more: the game's guns are large in the hands (played at 0.905: too small)
TILE, GRID, PAD = 512, 4, 6
LEFT_OUT = ('Scope', 'Magazine')   # the game's optic is drawn at attach_optic; the magazine is a unit of its own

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

# ---- where things are on it, measured on a side view of the file at 0.905 m (metres from the butt's end and from its
# lowest point); K is this build's scale against that
K = LENGTH / 0.905
BACK, LOW = game(allW)[:, 1].min(), game(allW)[:, 2].min()
BORE = 0.150
# The R-63 Diligence's joints (its unit's own, read from the game: positions and turns). Her rifle is held with the
# Diligence's hands, so its two hand joints are the Diligence's exactly, and the rifle is put under them: the Diligence's
# trigger hand closes on a grip about its unit's origin, 0.103 m under its bore.
D_BORE = 0.1026
D_RIGHT = ((0.0503, -0.0745, 0.0136), ((0.09042, 0.99447, -0.05344), (0.00678, 0.05305, 0.99857), (0.99588, -0.09065, -0.00195)))
D_LEFT = ((-0.0832, 0.3026, 0.0586), ((0.65775, 0.46575, -0.59198), (0.47998, -0.86486, -0.14712), (-0.58050, -0.18737, -0.79241)))
D_EJECT = ((-0.43478, -0.02196, 0.90027), (0.89942, 0.03919, 0.43533), (-0.04484, 0.99899, 0.00271))
HALF_ROUND = ((-1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, 0.0, -1.0))   # about the barrel: its underbarrel, paint and ammunition joints
GRIP_Y = 0.295                                # the middle of the pistol grip, behind the trigger guard
origin = np.array([0.0, BACK + (GRIP_Y * K - 0.010), LOW + BORE * K - D_BORE])


def at(y, z, x=0.0):
    """a place measured on the side view, as the unit's own coordinates"""
    return (x * K, BACK + y * K - origin[1], LOW + z * K - origin[2])


JOINTS = {
    'IK_right': D_RIGHT[0],
    'IK_left': D_LEFT[0],
    'attach_muzzle': at(0.905, BORE),
    'attach_mag': at(0.180, 0.118),           # the magazine well, behind the grip: its own magazine hangs here
    'attach_optic': at(0.420, 0.195),         # on the rail
    'attach_underbarrel': at(0.700, 0.087),
    'attach_paintjob': at(0.380, 0.150),
    'ejector': at(0.420, 0.155, 0.017),       # the port, on the right
}
# the Diligence's sight is over its grip, 0.018 m above its optic's rail
JOINTS['sight'] = (0.0, 0.002, JOINTS['attach_optic'][2] + 0.018)
JOINTS.update({
    'root': (0.0, 0.0, 0.0), 'boss': (0.0, 0.0, 0.0), 'pivot': (0.0, 0.0, 0.0), 'shadow_mesh': (0.0, 0.0, 0.0),
    'cog': at(0.400, 0.140),
    'attach_ammo': at(0.180, 0.118),
})


def quat(rows):
    """a joint's turn (its three axes as the game's unit stores them, a row each) as a glTF rotation. HellForge reads
    a glTF rotation as the game's (x, -z, y, w), so the game's (x, y, z, w) is written (x, z, -y, w)."""
    m = np.array(rows, float).T
    w = np.sqrt(max(0.0, 1 + m[0, 0] + m[1, 1] + m[2, 2])) / 2
    x = np.sqrt(max(0.0, 1 + m[0, 0] - m[1, 1] - m[2, 2])) / 2
    y = np.sqrt(max(0.0, 1 - m[0, 0] + m[1, 1] - m[2, 2])) / 2
    z = np.sqrt(max(0.0, 1 - m[0, 0] - m[1, 1] + m[2, 2])) / 2
    k = int(np.argmax([w, x, y, z]))
    if k == 0:
        x, y, z = (m[2, 1] - m[1, 2]) / (4 * w), (m[0, 2] - m[2, 0]) / (4 * w), (m[1, 0] - m[0, 1]) / (4 * w)
    elif k == 1:
        w, y, z = (m[2, 1] - m[1, 2]) / (4 * x), (m[0, 1] + m[1, 0]) / (4 * x), (m[0, 2] + m[2, 0]) / (4 * x)
    elif k == 2:
        w, x, z = (m[0, 2] - m[2, 0]) / (4 * y), (m[0, 1] + m[1, 0]) / (4 * y), (m[1, 2] + m[2, 1]) / (4 * y)
    else:
        w, x, y = (m[1, 0] - m[0, 1]) / (4 * z), (m[0, 2] + m[2, 0]) / (4 * z), (m[1, 2] + m[2, 1]) / (4 * z)
    q = np.array([x, z, -y, w])
    return (q / np.linalg.norm(q)).tolist()


TURNED = {'IK_right': quat(D_RIGHT[1]), 'IK_left': quat(D_LEFT[1]), 'ejector': quat(D_EJECT), 'attach_underbarrel': quat(HALF_ROUND),
          'attach_paintjob': quat(HALF_ROUND), 'attach_ammo': quat(HALF_ROUND)}


def to_gltf(v):
    return np.c_[v[..., 0], v[..., 2], -v[..., 1]] if v.ndim > 1 else np.array([v[0], v[2], -v[1]])


def write(path, kept, joints, about=np.zeros(3)):
    """one mesh "body" of these parts, moved so that `about` is its origin, and these joints"""
    pos, nrm, uvs, idx, base = [], [], [], [], 0
    for p in kept:
        G = game(p['W'], origin) - about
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
    for name, where in joints.items():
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
    out.save(OUT + path)
    print('wrote %s: %d vertices, %d triangles' % (path, len(pos), idx.size // 3))


kept = [p for p in parts if p['name'] not in LEFT_OUT]
write('/models/wa2000.glb', kept, JOINTS)
# its own magazine, a unit of its own drawn at attach_mag (the weapon's magazine_unit, rifle.h): the file's, where the
# file has it
write('/models/wa2000_mag.glb', [p for p in parts if p['name'] == 'Magazine'], {}, np.array(JOINTS['attach_mag'], float))

# ---- its textures, for a copy of the Diligence's own weapon material (the armory draws only that kind: played with a
# plain colour material, the rifle showed in a mission and not in the armory). A weapon material has no colour
# texture: each pixel names a zone (id_masks) and the zone's colour is a row of the material's lookup texture.
# Each of the file's materials has a tile of the sheets, its edge spread into the tile's margin.
def sheet_of(pick, mode, fill):
    out = Image.new(mode, (TILE * GRID, TILE * GRID), fill)
    for k, m in enumerate(g.materials):
        t = pick(m)
        if t is None:
            continue
        bv = g.bufferViews[g.images[g.textures[t.index].source].bufferView]
        im = Image.open(io.BytesIO(blob[bv.byteOffset:bv.byteOffset + bv.byteLength])).convert(mode)
        inner = TILE - 2 * PAD
        a = np.asarray(im.resize((inner, inner), Image.LANCZOS))
        a = np.pad(a, ((PAD, PAD), (PAD, PAD), (0, 0)), mode='edge')
        out.paste(Image.fromarray(a), ((k % GRID) * TILE, (k // GRID) * TILE))
    return out


colour = np.asarray(sheet_of(lambda m: m.pbrMetallicRoughness.baseColorTexture, 'RGB', (40, 40, 40))).astype(np.float32)
orm = np.asarray(sheet_of(lambda m: m.pbrMetallicRoughness.metallicRoughnessTexture, 'RGB', (255, 128, 0)))
nrm_map = np.asarray(sheet_of(lambda m: m.normalTexture, 'RGB', (128, 128, 255)))
# base_data: R, G the normal's x and y; B full; A the file's roughness (glTF keeps it in green) pressed into the low
# range the game's own weapons use. Played with B as shading and A as the roughness itself: the zones' colours did not
# show (the steel went black with glints, the wood white).
rough = 55 + orm[..., 1].astype(np.float32) * (35 / 255)
base = np.dstack([nrm_map[..., 0], nrm_map[..., 1], np.full(orm.shape[:2], 255, np.uint8), rough.astype(np.uint8)]).astype(np.uint8)
Image.fromarray(base, 'RGBA').save(OUT + '/textures/wa2000_base_data.png')
# zones: 0 its steel, 1 its wood (walnut: clearly more red than blue)
wood = (colour[..., 0] > colour[..., 2] * 1.35) & (colour[..., 0] > 45)
z0 = np.zeros(colour.shape[:2] + (4,), np.uint8)
z0[..., 0] = np.where(wood, 0, 255)
z0[..., 1] = np.where(wood, 255, 0)
Image.fromarray(z0, 'RGBA').resize((1024, 1024), Image.NEAREST).save(OUT + '/textures/wa2000_zones_0.png')
Image.fromarray(np.zeros((1024, 1024, 4), np.uint8), 'RGBA').save(OUT + '/textures/wa2000_zones_1.png')
lin = lambda c: np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)
for name, mask in (('steel', ~wood), ('wood', wood)):
    print('zone %s: %.1f%% of the sheet, colour (linear) %s' % (name, 100 * mask.mean(), np.round(lin(colour[mask] / 255).mean(0), 3).tolist()))
sheet = Image.fromarray(colour.astype(np.uint8))
# decal_sheet: none (the material's own sheet is the Diligence's markings, which would land anywhere on these UVs; played
# with the file's colours there: the sheet is masks for white markings, not colours)
Image.fromarray(np.zeros((64, 64, 4), np.uint8), 'RGBA').save(OUT + '/textures/wa2000_decals.png')

if PREVIEW:
    from PIL import ImageDraw
    S, W_, H_ = 1500, 1900, 760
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
