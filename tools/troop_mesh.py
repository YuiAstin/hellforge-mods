"""One of Hina's troops: her body, halo and gun out of an FBX on a Bip001 skeleton, as arrays for troop_pack.py. Needs bpy.
  python3 troop_mesh.py <model.fbx> <albedo.png> <out.npz>"""
import bpy, re, sys, numpy as np
src, png, out = sys.argv[1:4]
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=src, global_scale=100)
bpy.context.view_layer.update()
SIDE = {"Thigh": "thigh", "Calf": "knee", "Foot": "foot", "Toe0": "ball", "Clavicle": "clavicle", "Deltoid": "shoulder", "UpperArm": "shoulder", "Forearm": "elbow", "ForeArm Twist": "elbow", "Hand": "hand",
        "Finger0": "thumb_finger1", "Finger01": "thumb_finger2", "Finger1": "index_finger1", "Finger11": "index_finger2", "Finger2": "middle_finger1", "Finger21": "middle_finger2"}
def joint(n):   # the SEAF's joint for one of hers; "gun" for what she holds
    if re.search(r"Weapon|magazine|buttstock|Chain", n): return "gun"
    m = re.match(r"(?:Bip001(?:_B_| )|Bone )([LR]) (.+)$", n)
    if m and m.group(2) in SIDE: return m.group(1).lower() + "_" + SIDE[m.group(2)]
    if n.startswith("bone_skirt"): return "skirt"
    if n == "Bip001 Neck": return "neck"
    if n == "Bip001 Spine1" or n == "bone_Nameplate": return "chest"
    if n == "Bip001 Spine": return "spine2"
    if n in ("Bip001", "Bip001 Pelvis"): return "hips"
    if re.match(r"Bip001 (Head|eye|bone_eye|Xtra)|bone_hair", n): return "head"
    sys.exit("no joint for " + n)
img = bpy.data.images.load(png); W, H = img.size; px = np.array(img.pixels[:]).reshape(H, W, 4)[:, :, :3]
white = np.unravel_index(np.argmax(np.minimum.reduce([np.roll(px.min(2), (a, b), (0, 1)) for a in (-2, 0, 2) for b in (-2, 0, 2)])), (H, W))
turn = np.diag([-1.0, -1.0, 1.0])                                    # she faces +y in the game
names, P, N, U, T, G = [], [], [], [], [], []
gid = lambda n: names.index(n) if n in names else names.append(n) or len(names) - 1
base = 0
for o in [o for o in bpy.data.objects if o.type == "MESH"]:
    me, M = o.data, np.array(o.matrix_world); R = np.linalg.inv(M[:3, :3]).T
    halo = "Halo" in o.name; me.calc_loop_triangles()
    co = np.array([v.co for v in me.vertices]) @ M[:3, :3].T + M[:3, 3]
    vn = {g.index: g.name for g in o.vertex_groups}
    W8 = []
    for v in me.vertices:
        acc = {}
        for g in v.groups:
            if g.weight > 0: j = gid(joint(vn[g.group])); acc[j] = acc.get(j, 0) + g.weight
        if halo: acc = {gid("head"): 1.0}
        a = sorted(acc.items(), key=lambda q: -q[1])[:4]; s = sum(q[1] for q in a) or sys.exit("a vertex without weights")
        W8.append([(q[0], q[1] / s) for q in a])
    uv = me.uv_layers[0].data; seen = {}
    for t in me.loop_triangles:
        tri = []
        for l in t.loops:
            vi = me.loops[l].vertex_index; n = np.array(me.corner_normals[l].vector) @ R.T; n /= np.linalg.norm(n) or 1
            q = ((white[1] + .5) / W, (white[0] + .5) / H) if halo else tuple(uv[l].uv)
            k = (vi, tuple(np.round(n, 3)), tuple(np.round(q, 5)))
            if k not in seen:
                seen[k] = base + len(seen); P.append(co[vi] @ turn); N.append(n @ turn); U.append((q[0], 1 - q[1])); G.append(W8[vi])
            tri.append(seen[k])
        T.append(tri)
    base += len(seen)
arm = [o for o in bpy.data.objects if o.type == "ARMATURE"][0]; A = np.array(arm.matrix_world)
sk = [(np.array(getattr(b, e)) @ A[:3, :3].T + A[:3, 3]) @ turn for b in arm.data.bones if b.name.startswith("bone_skirt") for e in ("head_local",)]; top, end = max(q[2] for q in sk), min(q[2] for q in sk)
if "skirt" in names:       # a skirt or a coat's tails: with the hips at the top, more and more with the thighs further down, and from one thigh to the other across the front
    S, hips, th = names.index("skirt"), gid("hips"), (gid("l_thigh"), gid("r_thigh")); step = lambda t: (lambda t: t * t * (3 - 2 * t))(min(1, max(0, t)))
    for i, a in enumerate(G):
        d = dict(a); w = d.pop(S, 0)
        if not w: continue
        f = .8 * step((top - P[i][2]) / (top - end) * 1.1); right = step(P[i][0] / .16 + .5)
        for j, q in ((hips, 1 - f), (th[0], f * (1 - right)), (th[1], f * right)): d[j] = d.get(j, 0) + w * q
        a = sorted(d.items(), key=lambda q: -q[1])[:4]; G[i] = [(j, q / sum(v for _, v in a)) for j, q in a]
P, N, U, T = np.array(P), np.array(N), np.array(U), np.array(T)
wi = np.zeros((len(P), 4), int); ww = np.zeros((len(P), 4))
for i, a in enumerate(G):
    for k, (j, w) in enumerate(a): wi[i, k], ww[i, k] = j, w
heads = {}
for b in arm.data.bones:
    j = joint(b.name)
    if j not in heads and not re.search("Twist|Deltoid|skirt|hair|eye|Xtra|Nameplate|^Bip001$", b.name): heads[j] = (np.array(b.head_local) @ A[:3, :3].T + A[:3, 3]) @ turn
gun = names.index("gun") if "gun" in names else -1
isgun = (ww * (wi == gun)).sum(1) > .5
tg = isgun[T].all(1); assert (isgun[T].any(1) == tg).all(), "a triangle between body and gun"
np.savez(out, p=P, n=N, uv=U, body=T[~tg], gun=T[tg], wi=wi, ww=ww, names=np.array(names), hn=np.array(list(heads)), hp=np.array(list(heads.values())))
print(len(P), "vertices, body", (~tg).sum(), "gun", tg.sum(), "triangles;", names, "; white texel", white, px[white]); print({k: v.round(3).tolist() for k, v in heads.items()})
