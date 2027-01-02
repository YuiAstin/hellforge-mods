"""The Hina Troops mod's own files from troop_mesh.py's arrays: the two guns (models/*.glb), the textures, hellforge-data.json and src/rest.h.
  python3 troop_data.py <folder of smg.npz, hmg.npz> <smg albedo.png> <hmg albedo.png> <hina_rest.json> <seaf_joints.txt> <the mod's folder>"""
import json, os, struct, sys
import numpy as np
from PIL import Image
src, pa, pb, rest, joints, mod = sys.argv[1:7]; K = 1.336      # as troop_pack.py scales them
# where the base guns have their joints (HellForge.Cli unit-joints): place and turn (x y z w)
BASE = {'smg': {'IK_right': ((.048, -.06, .016), (.49, .48, .47, .56)), 'IK_left': ((-.103, .172, .063), (.88, .2, -.36, -.22)), 'sight': ((0, -.182, .19), (0, .71, .71, 0)), 'attach_muzzle': ((0, .396, .139), None), 'attach_mag': ((-.012, .154, .139), (0, .71, 0, .71)),
                'attach_optic': ((0, .178, .183), None), 'attach_underbarrel': ((0, .261, .064), (0, 1, 0, 0)), 'attach_ammo': ((-.057, .174, .139), (0, .71, .71, 0)), 'attach_paintjob': ((0, .035, .124), (0, .71, .71, 0)), 'ejector': ((.014, .168, .139), (-.41, -.58, -.47, .52)), 'cog': ((0, .058, .115), (0, .71, .71, 0))},
        'hmg': {'IK_right': ((.05, -.075, .014), (.51, .49, .46, .53)), 'IK_left': ((-.07, .338, .061), (.92, .27, -.28, -.03)), 'sight': ((0, -.1, .187), None), 'attach_muzzle': ((0, .81, .06), None), 'attach_mag': ((.002, .146, -.054), None), 'attach_optic': ((0, .139, .021), (0, 0, 1, 0)),
                'attach_ammo': ((.061, .199, -.03), None), 'attach_paintjob': ((0, .059, .12), None), 'ejector': ((-.031, .201, .125), (-.43, .57, .38, .59)), 'cog': ((0, .27, .106), None), 'bolt': ((0, .142, .151), None)}}
MOVE = {'smg': (0, -.02, .065), 'hmg': (0, .2, .04)}           # the gun's grip to where theirs is
LAST = {'smg': .592, 'hmg': .843}                              # further out than this lie her second gun and a loose belt
def glb(path, p, n, uv, t, nodes):
    up = lambda a: np.stack([a[:, 0], a[:, 2], -a[:, 1]], 1).astype('<f4'); blob = b''; views = []; acc = []
    for a, ct, ty, tg in ((up(p), 5126, 'VEC3', 34962), (up(n), 5126, 'VEC3', 34962), (uv.astype('<f4'), 5126, 'VEC2', 34962), (t.reshape(-1).astype('<u4'), 5125, 'SCALAR', 34963)):
        b = a.tobytes(); views.append({'buffer': 0, 'byteOffset': len(blob), 'byteLength': len(b), 'target': tg}); e = {'bufferView': len(acc), 'componentType': ct, 'count': len(a), 'type': ty}
        if not acc: e.update(min=a.min(0).tolist(), max=a.max(0).tolist())
        acc.append(e); blob += b
    ns = [{'name': 'body', 'mesh': 0}]
    for k, (at, q) in nodes.items():
        e = {'name': k, 'translation': [at[0], at[2], -at[1]]}
        if q: q = np.array(q) / np.linalg.norm(q); e['rotation'] = [float(q[0]), float(q[2]), float(-q[1]), float(q[3])]
        ns.append(e)
    j = json.dumps({'asset': {'version': '2.0'}, 'scene': 0, 'scenes': [{'nodes': list(range(len(ns)))}], 'nodes': ns, 'materials': [{'name': 'Gun'}], 'meshes': [{'primitives': [{'attributes': {'POSITION': 0, 'NORMAL': 1, 'TEXCOORD_0': 2}, 'indices': 3, 'material': 0}]}],
                    'accessors': acc, 'bufferViews': views, 'buffers': [{'byteLength': len(blob)}]}).encode(); j += b' ' * (-len(j) % 4)
    open(path, 'wb').write(struct.pack('<4sII', b'glTF', 2, 28 + len(j) + len(blob)) + struct.pack('<I4s', len(j), b'JSON') + j + struct.pack('<I4s', len(blob), b'BIN\0') + blob)
for k, png in (('smg', pa), ('hmg', pb)):
    z = np.load(os.path.join(src, k + '.npz')); h = dict(zip(z['hn'], z['hp']))['gun']; T = z['gun']; T = T[z['p'][T][:, :, 0].mean(1) < LAST[k]]; u = np.unique(T); new = np.zeros(len(z['p']), int); new[u] = np.arange(len(u))
    p = ((z['p'][u] - h) * K)[:, [1, 2, 0]] + MOVE[k]; glb(os.path.join(mod, 'models', k + '.glb'), p, z['n'][u][:, [1, 2, 0]], z['uv'][u], new[T], dict(BASE[k], root=((0, 0, 0), None), boss=((0, 0, 0), None), pivot=((0, 0, 0), None), shadow_mesh=((0, 0, 0), None), collision=((0, 0, 0), None)))
    print(k, 'gun', len(u), 'vertices', len(T), 'triangles', p.min(0).round(3), p.max(0).round(3)); Image.open(png).convert('RGBA').resize((512, 512), Image.LANCZOS).convert('RGB').convert('RGBA').save(os.path.join(mod, 'textures', k + '_albedo.png'))
q = np.array([[0, 0, 0], [.0005, 0, 0], [0, .0005, 0]]); glb(os.path.join(mod, 'models', 'none.glb'), q, np.array([[0, 0, 1.]] * 3), np.zeros((3, 2)), np.array([[0, 1, 2]]), {})
Image.new('RGBA', (64, 64), (0, 154, 255, 255)).save(os.path.join(mod, 'textures', 'mask.png'))
# the boss mod's hit bodies, under the troops' names
hina = json.load(open(os.path.join(mod, '../hina-boss/hellforge-data.json'))); arch = [p for p in hina['patches'] if 'archives' in p][0]; res = []
for k in ('smg', 'hmg'): res += json.loads(json.dumps(arch['resources']).replace('yui/hina-boss/hina', 'yui/hina-troops/sukeban_' + k))
own = [{'texture': 'textures/%s_albedo.png' % k, 'name': 'yui/hina-troops/sukeban_%s_albedo' % k, 'format': 'bc1'} for k in ('smg', 'hmg')] + [{'texture': 'textures/mask.png', 'name': 'yui/hina-troops/mask', 'format': 'bc3'}, {'texture': 'textures/normal.png', 'name': 'yui/hina-troops/normal', 'format': 'bc5'}]
own += [{'type': 'material', 'copy': '0x7CFCE6C5BD563D9A', 'name': 'yui/hina-troops/m_gun_' + k, 'textures': {'color_map': 'yui/hina-troops/sukeban_%s_albedo' % k, 'normal_map': 'yui/hina-troops/normal'}} for k in ('smg', 'hmg')]
own += [{'model': 'models/%s.glb' % k, 'name': 'yui/hina-troops/gun_' + k, 'materials': {'Gun': 'yui/hina-troops/m_gun_' + k}, 'physics': b} for k, b in (('smg', '0x4E4A613EB9BF5C24'), ('hmg', '0x11C27D3BABB38956'))]
own += [{'model': 'models/none.glb', 'name': 'yui/hina-troops/none', 'materials': {'Gun': 'yui/hina-troops/m_gun_smg'}}]
json.dump({'format': 1, 'patches': [{'archives': arch['archives'], 'resources': res}, {'package': 'yui/hina-troops/package', 'load': 'session', 'resources': own}]}, open(os.path.join(mod, 'hellforge-data.json'), 'w'), indent=1)
# her joints' places, and the trooper's hips to scale how his go up and down
R = json.load(open(rest))['rest']; boss = [j for j in json.load(open(joints)) if j['name'] == 'boss'][0]['position']
with open(os.path.join(mod, 'src/rest.h'), 'w', newline='\n') as f:
    f.write('/* Written by tools/troop_data.py: where a chibi\'s joints sit on their parents (Hina\'s, whose skeleton the troops have). */\nstatic const float kBossWas[3] = {%s}, kBossIs[3] = {%s};   /* the trooper\'s own hips, and hers */\nstatic const struct { const char* name; float at[3]; } kRest[] = {\n' % tuple(', '.join('%.5ff' % v for v in a) for a in (boss, R['boss']['position'])))
    for n, v in R.items():
        if n != 'boss': f.write('    {"%s", {%s}},\n' % (n, ', '.join('%.5ff' % x for x in v['position'])))
    f.write('};\n')
