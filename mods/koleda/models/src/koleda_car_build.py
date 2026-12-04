"""Koleda's car from "Cyberpunk car" by 4d_Bob (Sketchfab, CC BY 4.0), fitted to the M-103 FRV.

Usage: python3 koleda_car_build.py <cyberpunk_car glb (the 4K one)> <mod folder>

Writes models/koleda_car_body.glb, models/koleda_car_wheel_{fl,fr,rl,rr}.glb and textures/car_{albedo,mra,normal}.png.

- The model is one mesh; its wheels are the pieces (tyre, rim, hub) around each corner's axle, split off by connectivity.
- The FRV's axles are 3.35 m apart, the car's 2.89 m: the body is stretched 16% lengthwise and 6% upward so its arches
  sit on the FRV's wheels; the wheels are scaled 6%, kept round.
- Then all of it 1.2x about the ground under the FRV's root (its seat sat too high in the car); koleda_car.h spreads the
  wheels' places by the same factor (CAR_SIZE).
- Origins: the body's on the FRV's root (the wheel centres 0.15 m above it, as the FRV's wheel joints are), each wheel's
  on its own centre. glTF axes as the source: x right, y up, -z forward.
- The triangles the model's emissive map lights (the head and tail lights, the rims' rings) are a second primitive on
  their own primitive: Material_1 where the map is blue (front lights, rims), Material_2 where it is warm (tail
  lights); the rest is Material_0.
- Textures at 2048: albedo; mra from glTF's ORM (R occlusion, G roughness, B metal) as R metal, G roughness, B occlusion;
  the normal map as it is.
"""
import io, os, sys
import numpy as np
import pygltflib
from PIL import Image

SRC, OUT = sys.argv[1], sys.argv[2]
LONG, UP = 3.35 / 2.89, 1.06
WHEEL_Z = 0.15
SIZE = 1.2          # the whole car 20% larger about the ground under the FRV's root (Koleda's car_size); the wheels spread with it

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
T = acc(prim.attributes.TANGENT).astype(np.float64) if prim.attributes.TANGENT is not None else None
UV = acc(prim.attributes.TEXCOORD_0).astype(np.float32)
I = acc(prim.indices).astype(np.int64).reshape(-1, 3)

M = np.eye(4)
for k in range(4):
    if g.nodes[k].matrix:
        M = M @ np.array(g.nodes[k].matrix).reshape(4, 4).T
W = (np.c_[P, np.ones(len(P))] @ M.T)[:, :3] / 100.0          # metres
R = M[:3, :3] / np.linalg.norm(M[:3, :3], axis=0)
Nw = N @ R.T
Tw = np.c_[T[:, :3] @ R.T, T[:, 3]] if T is not None else None

# pieces by shared positions (UV seams do not split them)
_, inv = np.unique(np.round(W, 5), axis=0, return_inverse=True)
inv = inv.ravel()
par = np.arange(inv.max() + 1)


def find(x):
    while par[x] != x:
        par[x] = par[par[x]]
        x = par[x]
    return x


for a, b, c in inv[I]:
    ra = find(a)
    par[find(b)] = ra
    par[find(c)] = ra
piece = np.array([find(x) for x in inv[I[:, 0]]])

# a wheel piece: one corner's tyre, rim or hub (low, outside the cabin, within a wheel's span of an axle)
tyres = []
for r in np.unique(piece):
    v = np.unique(I[piece == r].ravel())
    lo, hi = W[v].min(0), W[v].max(0)
    if hi[1] > 0.78 and hi[1] < 0.85 and lo[1] < 0.06 and (hi[2] - lo[2]) > 0.75 and abs(lo[0] + hi[0]) > 1.0:
        tyres.append(((lo + hi) / 2, (hi[2] - lo[2]) / 2))
assert len(tyres) == 4, f"found {len(tyres)} tyres"
centres = {}
for c, rad in tyres:
    key = ('f' if c[2] < 0 else 'r') + ('l' if c[0] < 0 else 'r')
    centres[key] = (np.array([c[0], c[1], c[2]]), rad)

tri_c = W[I].mean(1)
wheel_of = np.full(len(I), '', dtype=object)
for key, (c, rad) in centres.items():
    near = (np.abs(tri_c[:, 2] - c[2]) < rad * 1.02) & (np.abs(tri_c[:, 1] - c[1]) < rad * 1.02) & (np.abs(tri_c[:, 0] - c[0]) < 0.25)
    for r in np.unique(piece[near]):
        v = np.unique(I[piece == r].ravel())
        lo, hi = W[v].min(0), W[v].max(0)
        if np.all(np.abs((lo + hi) / 2 - c) < [0.25, 0.05, 0.05]) and (hi[1] - lo[1]) < 2 * rad + 0.02 and (hi[0] - lo[0]) < 0.4 and abs((lo[0] + hi[0]) / 2 - c[0]) < 0.2:
            wheel_of[piece == r] = key
print({k: int((wheel_of == k).sum()) for k in centres}, 'body', int((wheel_of == '').sum()))

# a triangle glows when the emissive map is lit anywhere at its corners, edge middles or centre
_pb = g.materials[0]
_im = g.images[g.textures[_pb.emissiveTexture.index].source]
_bv = g.bufferViews[_im.bufferView]
EC = np.array(Image.open(io.BytesIO(blob[_bv.byteOffset:_bv.byteOffset + _bv.byteLength])).convert('RGB')).astype(int)
EM = EC.max(2)
tuv = UV[I].astype(np.float64)
points = [tuv[:, k] for k in range(3)] + [(tuv[:, k] + tuv[:, (k + 1) % 3]) / 2 for k in range(3)] + [tuv.mean(1)]
best = np.zeros(len(I), int)
warm = np.zeros(len(I), bool)
for q in points:
    x = np.clip((q[:, 0] % 1) * EM.shape[1], 0, EM.shape[1] - 1).astype(int)
    y = np.clip((q[:, 1] % 1) * EM.shape[0], 0, EM.shape[0] - 1).astype(int)
    v = EM[y, x]
    brighter = v > best
    warm[brighter] = EC[y, x, 0][brighter] > EC[y, x, 2][brighter]
    best = np.maximum(best, v)
lit = np.where(best > 40, np.where(warm, 2, 1), 0)
print('glowing triangles: blue', int((lit == 1).sum()), 'warm', int((lit == 2).sum()))

mid_z = (centres['fl'][0][2] + centres['rl'][0][2]) / 2
axle_y = np.mean([c[1] for c, _ in centres.values()])


def write(path, tris, pos, nrm, tan):
    used, remap = np.unique(I[tris].ravel(), return_inverse=True)
    idx = remap.reshape(-1, 3).astype(np.uint32)
    glow = lit[tris]
    mats = [m for m in (0, 1, 2) if (glow == m).any()]
    groups = [idx[glow == m] for m in mats]
    idx = np.concatenate(groups)
    attrs = [pos[used].astype(np.float32), nrm[used].astype(np.float32)]
    if tan is not None:
        attrs.append(tan[used].astype(np.float32))
    attrs.append(UV[used])
    data = b''.join(a.tobytes() for a in attrs) + idx.tobytes()
    out = pygltflib.GLTF2(asset=pygltflib.Asset(version='2.0'), scene=0, scenes=[pygltflib.Scene(nodes=[0])])
    out.nodes = [pygltflib.Node(name='body', mesh=0)]
    out.materials = [pygltflib.Material(name=f'Material_{k}') for k in range(3)]
    views, accs, off = [], [], 0
    kinds = ['VEC3', 'VEC3'] + (['VEC4'] if tan is not None else []) + ['VEC2']
    for a, kind in zip(attrs, kinds):
        views.append(pygltflib.BufferView(buffer=0, byteOffset=off, byteLength=a.nbytes, target=34962))
        accs.append(pygltflib.Accessor(bufferView=len(views) - 1, componentType=5126, count=len(a), type=kind,
                                       min=a.min(0).tolist() if kind == 'VEC3' and len(accs) == 0 else None,
                                       max=a.max(0).tolist() if kind == 'VEC3' and len(accs) == 0 else None))
        off += a.nbytes
    views.append(pygltflib.BufferView(buffer=0, byteOffset=off, byteLength=idx.nbytes, target=34963))
    at = pygltflib.Attributes(POSITION=0, NORMAL=1, TEXCOORD_0=len(attrs) - 1)
    if tan is not None:
        at.TANGENT = 2
    prims, start = [], 0
    for grp, mat in zip(groups, mats):
        accs.append(pygltflib.Accessor(bufferView=len(views) - 1, byteOffset=start * 4, componentType=5125, count=grp.size, type='SCALAR'))
        prims.append(pygltflib.Primitive(attributes=at, indices=len(accs) - 1, material=mat))
        start += grp.size
    out.bufferViews, out.accessors = views, accs
    out.meshes = [pygltflib.Mesh(primitives=prims)]
    out.buffers = [pygltflib.Buffer(byteLength=len(data))]
    out.set_binary_blob(data)
    out.save(path)
    print(path, len(idx), 'triangles,', int((glow > 0).sum()), 'glowing')


os.makedirs(f'{OUT}/models', exist_ok=True)
S = np.array([1.0, UP, LONG])
body = wheel_of == ''
bp = (W - [0, axle_y, mid_z]) * S + [0, WHEEL_Z, 0]
ground = WHEEL_Z - axle_y * UP
bp = (bp - [0, ground, 0]) * SIZE + [0, ground, 0]
print('ground under the root at', round(ground, 3))
bn = Nw / S
bn /= np.linalg.norm(bn, axis=1, keepdims=True)
bt = None
if Tw is not None:
    t3 = Tw[:, :3] * S
    t3 /= np.linalg.norm(t3, axis=1, keepdims=True)
    bt = np.c_[t3, Tw[:, 3]]
write(f'{OUT}/models/koleda_car_body.glb', body, bp, bn, bt)
for key, (c, _) in centres.items():
    name = {'fl': 'fl', 'fr': 'fr', 'rl': 'rl', 'rr': 'rr'}[key]
    write(f'{OUT}/models/koleda_car_wheel_{name}.glb', wheel_of == key, (W - c) * UP * SIZE, Nw, Tw)

# textures
mat = g.materials[0]
pb = mat.pbrMetallicRoughness


def image(tex_index):
    im = g.images[g.textures[tex_index].source]
    bv = g.bufferViews[im.bufferView]
    return Image.open(io.BytesIO(blob[bv.byteOffset:bv.byteOffset + bv.byteLength]))


os.makedirs(f'{OUT}/textures', exist_ok=True)
size = (2048, 2048)
image(pb.baseColorTexture.index).convert('RGB').resize(size, Image.LANCZOS).save(f'{OUT}/textures/car_albedo.png')
orm = np.array(image(pb.metallicRoughnessTexture.index).convert('RGB').resize(size, Image.LANCZOS))
Image.fromarray(orm[:, :, [2, 1, 0]]).save(f'{OUT}/textures/car_mra.png')
image(mat.normalTexture.index).convert('RGB').resize(size, Image.LANCZOS).save(f'{OUT}/textures/car_normal.png')
print('textures written')
