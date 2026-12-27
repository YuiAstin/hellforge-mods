"""Lappland's sword as a HellForge weapon model, from the Sketchfab model "Lappland's Sword - Arknights" by lemonjoos
(CC BY 4.0, https://sketchfab.com/3d-models/lapplands-sword-arknights-59b2c190a668464a8c4956b3b7f37f26).

    python sword_build.py <the downloaded .glb> [<mods/lappland>]

Writes models/sword.glb, textures/sword_albedo.png and textures/flat_normal.png. The model is laid out as the CQC-2
Saber's unit is, since the sword is a copy of it: the grip at the origin, the blade up the game's +Z, the hand guard
toward +Y. One node, "body" (LOD 0), and one material, "Sword": each part's faces sit on one cell of a small palette
texture, so one material copy colours the whole sword. Needs numpy and Pillow; no Blender.
"""
import json, os, struct, sys
import numpy as np
from PIL import Image

LENGTH = 1.15          # metres, pommel to tip
GRIP = 0.5             # where the hand sits along the handle (0 the guard's end, 1 the pommel)
# the parts' colours (sRGB), by the source's material names
PALETTE = {
    "Scuffed_Titanium_PBR": (224, 228, 234),   # the blades: bright steel
    "Degradable_Metal": (150, 154, 162),       # the guard: grey steel
    "Metal_Plates": (58, 60, 68),              # the handle
    "Black_Metal_Paint": (20, 20, 24),
}
CT = {5120: 'b', 5121: 'B', 5122: 'h', 5123: 'H', 5125: 'I', 5126: 'f'}
NC = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4, 'MAT4': 16}


def read(path):
    """Every mesh of the default scene in the scene's space: (positions, normals, triangles, material name, node name)."""
    d = open(path, 'rb').read()
    n = struct.unpack('<I', d[12:16])[0]
    j = json.loads(d[20:20 + n])
    blob = d[20 + n + 8:]

    def acc(i):
        a = j['accessors'][i]
        bv = j['bufferViews'][a['bufferView']]
        c = np.dtype('<' + CT[a['componentType']])
        nc = NC[a['type']]
        off = bv.get('byteOffset', 0) + a.get('byteOffset', 0)
        stride = bv.get('byteStride') or c.itemsize * nc
        return np.array([np.frombuffer(blob, dtype=c, count=nc, offset=off + k * stride) for k in range(a['count'])])

    def local(nd):
        if 'matrix' in nd:
            return np.array(nd['matrix'], float).reshape(4, 4).T
        m = np.eye(4)
        if 'scale' in nd:
            m = np.diag(list(nd['scale']) + [1.0])
        if 'rotation' in nd:
            x, y, z, w = nd['rotation']
            r = np.eye(4)
            r[:3, :3] = [[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
                         [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                         [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]]
            m = r @ m
        if 'translation' in nd:
            t = np.eye(4)
            t[:3, 3] = nd['translation']
            m = t @ m
        return m

    out = []

    def walk(i, m, name):
        nd = j['nodes'][i]
        w = m @ local(nd)
        if 'mesh' in nd:
            for p in j['meshes'][nd['mesh']]['primitives']:
                pos = acc(p['attributes']['POSITION']).astype(float)
                nor = acc(p['attributes']['NORMAL']).astype(float)
                tri = acc(p['indices']).reshape(-1, 3).astype(int)
                pw = (w[:3, :3] @ pos.T).T + w[:3, 3]
                nw = (np.linalg.inv(w[:3, :3]).T @ nor.T).T
                nw /= np.linalg.norm(nw, axis=1, keepdims=True) + 1e-12
                if np.linalg.det(w[:3, :3]) < 0:
                    tri = tri[:, ::-1]
                out.append((pw, nw, tri, j['materials'][p['material']]['name'], name))
        for c in nd.get('children', []):
            walk(c, w, nd.get('name', name))

    for r in j['scenes'][j.get('scene', 0)]['nodes']:
        walk(r, np.eye(4), '')
    return out


def main():
    src = sys.argv[1]
    mod = sys.argv[2] if len(sys.argv) > 2 else os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    parts = read(src)
    by = lambda key: np.concatenate([p[0] for p in parts if key in p[4]])
    handle, blade, crescent = by('Handle'), by('Blade_'), by('Curved Blade')
    hc = handle.mean(0)
    tip = blade[np.argmax(np.linalg.norm(blade - hc, axis=1))]
    axis = (tip - hc) / np.linalg.norm(tip - hc)                    # pommel to tip
    c = crescent.mean(0) - hc
    c -= axis * (c @ axis)
    c /= np.linalg.norm(c)                                          # the crescent guard's side
    side = np.cross(c, axis)
    every = np.concatenate([p[0] for p in parts])
    along = (every - hc) @ axis
    scale = LENGTH / (along.max() - along.min())
    ha = (handle - hc) @ axis
    origin = hc + axis * (ha.max() + (ha.min() - ha.max()) * GRIP)  # ha.max(): the guard's end of the handle
    rot = np.stack([side, c, axis])                                 # scene to the game's axes: x right, y the guard, z up the blade

    names = list(PALETTE)
    pos, nor, uv, idx = [], [], [], []
    base = 0
    for p, n, t, mat, node in parts:
        g = ((p - origin) @ rot.T) * scale
        gn = n @ rot.T
        # the source's windings and normals disagree in places and its materials are two-sided: each face is wound to
        # its own normal, and a part that is an open sheet (the blade) gets its faces a second time, turned over
        fn = np.cross(g[t[:, 1]] - g[t[:, 0]], g[t[:, 2]] - g[t[:, 0]])
        t = np.where(((fn * gn[t].mean(1)).sum(1) < 0)[:, None], t[:, ::-1], t)
        edges = {}
        for a, b, cc in t:
            for e in ((a, b), (b, cc), (cc, a)):
                k = tuple(sorted((tuple(np.round(g[e[0]], 5)), tuple(np.round(g[e[1]], 5)))))
                edges[k] = edges.get(k, 0) + 1
        sheet = any(v == 1 for v in edges.values())
        cell = ((names.index(mat) + 0.5) / len(names), 0.5)
        pos.append(g); nor.append(gn); uv.append(np.tile(cell, (len(g), 1))); idx.append(t + base)
        base += len(g)
        if sheet:
            pos.append(g); nor.append(-gn); uv.append(np.tile(cell, (len(g), 1))); idx.append(t[:, ::-1] + base)
            base += len(g)
        print('%-16s %-22s %4d verts %4d faces%s' % (node, mat, len(g), len(t), ', an open sheet: both sides' if sheet else ''))
    pos, nor, uv, idx = np.concatenate(pos), np.concatenate(nor), np.concatenate(uv), np.concatenate(idx)
    print('the sword: %d vertices, %d faces; x %.3f..%.3f, y %.3f..%.3f, z %.3f..%.3f m' % (
        len(pos), len(idx), pos[:, 0].min(), pos[:, 0].max(), pos[:, 1].min(), pos[:, 1].max(), pos[:, 2].min(), pos[:, 2].max()))

    # glTF is Y-up: HellForge turns (x, y, z) back to the game's (x, -z, y)
    gp = np.stack([pos[:, 0], pos[:, 2], -pos[:, 1]], 1).astype('<f4')
    gn = np.stack([nor[:, 0], nor[:, 2], -nor[:, 1]], 1).astype('<f4')
    gu = uv.astype('<f4')
    gi = idx.astype('<u4').reshape(-1)
    chunks = [gp.tobytes(), gn.tobytes(), gu.tobytes(), gi.tobytes()]
    views, off = [], 0
    for k, c_ in enumerate(chunks):
        views.append({"buffer": 0, "byteOffset": off, "byteLength": len(c_), "target": 34963 if k == 3 else 34962})
        off += len(c_)
    doc = {
        "asset": {"version": "2.0", "generator": "sword_build.py",
                  "copyright": "Lappland's Sword - Arknights by lemonjoos (CC BY 4.0), rescaled and re-oriented"},
        "scene": 0, "scenes": [{"nodes": [0]}],
        "nodes": [{"name": "body", "mesh": 0}],
        "meshes": [{"primitives": [{"attributes": {"POSITION": 0, "NORMAL": 1, "TEXCOORD_0": 2}, "indices": 3, "material": 0, "mode": 4}]}],
        "materials": [{"name": "Sword", "doubleSided": False}],
        "accessors": [
            {"bufferView": 0, "componentType": 5126, "count": len(gp), "type": "VEC3", "min": gp.min(0).tolist(), "max": gp.max(0).tolist()},
            {"bufferView": 1, "componentType": 5126, "count": len(gn), "type": "VEC3"},
            {"bufferView": 2, "componentType": 5126, "count": len(gu), "type": "VEC2"},
            {"bufferView": 3, "componentType": 5125, "count": len(gi), "type": "SCALAR"}],
        "bufferViews": views, "buffers": [{"byteLength": off}],
    }
    js = json.dumps(doc, separators=(',', ':')).encode()
    js += b' ' * (-len(js) % 4)
    blob = b''.join(chunks)
    blob += b'\0' * (-len(blob) % 4)
    os.makedirs(os.path.join(mod, 'models'), exist_ok=True)
    os.makedirs(os.path.join(mod, 'textures'), exist_ok=True)
    with open(os.path.join(mod, 'models', 'sword.glb'), 'wb') as f:
        f.write(struct.pack('<4sII', b'glTF', 2, 12 + 8 + len(js) + 8 + len(blob)))
        f.write(struct.pack('<I4s', len(js), b'JSON') + js)
        f.write(struct.pack('<I4s', len(blob), b'BIN\0') + blob)
    tex = Image.new('RGB', (16 * len(names), 16))
    for k, name in enumerate(names):
        tex.paste(PALETTE[name], (16 * k, 0, 16 * k + 16, 16))
    tex.save(os.path.join(mod, 'textures', 'sword_albedo.png'))
    Image.new('RGB', (16, 16), (128, 128, 255)).save(os.path.join(mod, 'textures', 'flat_normal.png'))


main()
