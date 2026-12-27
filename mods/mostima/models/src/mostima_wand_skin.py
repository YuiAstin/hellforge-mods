"""Turns models/wand.glb (mostima_wand_rig.py's export) into a skinned one, in place.

0.2.4 played (2026-12-01): the swing joint turns 33-58 degrees a cast and the tip joint moves 0.3-0.4 m against her hand,
yet the wand on screen stays still: HellForge draws a rigid mesh where its node rests, not where the animation puts it.
Its models page says a skinned mesh puts each vertex on the joint that weights it most, so here every vertex of `body` is
weighted to `swing` and every vertex of `ring_mesh` to `ring` (weight 1), with the positions moved to the model's own
space and the skin's inverse bind matrices taken from the joints' rest places. Run: python3 mostima_wand_skin.py <glb>
"""
import struct
import sys
import numpy as np
import pygltflib
from pygltflib import Accessor, BufferView, Skin

path = sys.argv[1]
g = pygltflib.GLTF2().load(path)
blob = bytearray(g.binary_blob())
idx = {n.name: i for i, n in enumerate(g.nodes)}
parent = {c: i for i, n in enumerate(g.nodes) for c in (n.children or [])}


def world_t(i):
    t = np.zeros(3)
    while i is not None:
        t += np.array(g.nodes[i].translation or [0, 0, 0])
        i = parent.get(i)
    return t


def add(data, ctype, atype, count, target=None):
    while len(blob) % 4:
        blob.append(0)
    off = len(blob)
    blob.extend(data)
    g.bufferViews.append(BufferView(buffer=0, byteOffset=off, byteLength=len(data), target=target))
    g.accessors.append(Accessor(bufferView=len(g.bufferViews) - 1, componentType=ctype, count=count, type=atype))
    return len(g.accessors) - 1


def read(acc):
    a = g.accessors[acc]
    bv = g.bufferViews[a.bufferView]
    n = {'VEC3': 3, 'VEC2': 2}[a.type]
    return np.frombuffer(bytes(blob[bv.byteOffset + (a.byteOffset or 0): bv.byteOffset + (a.byteOffset or 0) + a.count * n * 4]), dtype='<f4').reshape(a.count, n)


joints = [idx['swing'], idx['ring']]
ibm = []
for j in joints:
    m = np.eye(4, dtype='<f4')
    m[:3, 3] = -world_t(j)
    ibm.append(m.T.flatten())   # glTF matrices are column-major
ibm_acc = add(np.array(ibm, dtype='<f4').tobytes(), 5126, 'MAT4', len(joints))
g.skins = [Skin(name='wand', joints=joints, inverseBindMatrices=ibm_acc, skeleton=idx['swing'])]

for node_name, joint_slot in (('body', 0), ('ring_mesh', 1)):
    n = g.nodes[idx[node_name]]
    n.skin = 0
    prim = g.meshes[n.mesh].primitives[0]
    pos = read(prim.attributes.POSITION) + world_t(idx[node_name]).astype('<f4')   # into the model's space
    p_acc = add(pos.astype('<f4').tobytes(), 5126, 'VEC3', len(pos), 34962)
    g.accessors[p_acc].min = pos.min(0).tolist()
    g.accessors[p_acc].max = pos.max(0).tolist()
    prim.attributes.POSITION = p_acc
    jd = np.zeros((len(pos), 4), dtype='u1'); jd[:, 0] = joint_slot
    wd = np.zeros((len(pos), 4), dtype='<f4'); wd[:, 0] = 1
    prim.attributes.JOINTS_0 = add(jd.tobytes(), 5121, 'VEC4', len(pos), 34962)
    prim.attributes.WEIGHTS_0 = add(wd.tobytes(), 5126, 'VEC4', len(pos), 34962)
    print('%s: %d vertices weighted to %s, moved by %s' % (node_name, len(pos), g.nodes[joints[joint_slot]].name, world_t(idx[node_name])))

g.buffers[0].byteLength = len(blob)
g.set_binary_blob(bytes(blob))
g.save_binary(path)
print('skinned:', path)
