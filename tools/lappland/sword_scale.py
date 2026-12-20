#!/usr/bin/env python3
"""Scale Lappland's sword model about its grip: sword_scale.py <base.glb> <out.glb> <factor>.

The grip is the model's origin, so the hand keeps its hold. Only vertex positions change (and their bounds); normals,
UVs and the node stay as they are. The base file is kept, so the factor always applies to the model as it was made.
"""
import json, struct, sys, os

def main(src, dst, factor):
    b = open(src, 'rb').read()
    magic, version, _ = struct.unpack_from('<III', b, 0)
    assert magic == 0x46546C67 and version == 2, 'not a glTF 2 binary'
    jlen, jtype = struct.unpack_from('<II', b, 12)
    assert jtype == 0x4E4F534A
    doc = json.loads(b[20:20 + jlen])
    blen, btype = struct.unpack_from('<II', b, 20 + jlen)
    assert btype == 0x004E4942
    data = bytearray(b[28 + jlen:28 + jlen + blen])
    done = set()
    for mesh in doc['meshes']:
        for prim in mesh['primitives']:
            i = prim['attributes']['POSITION']
            if i in done: continue
            done.add(i)
            acc = doc['accessors'][i]
            assert acc['type'] == 'VEC3' and acc['componentType'] == 5126 and 'sparse' not in acc
            view = doc['bufferViews'][acc['bufferView']]
            stride = view.get('byteStride', 12)
            at = view.get('byteOffset', 0) + acc.get('byteOffset', 0)
            for k in range(acc['count']):
                p = struct.unpack_from('<3f', data, at + stride * k)
                struct.pack_into('<3f', data, at + stride * k, *(v * factor for v in p))
            for key in ('min', 'max'):
                if key in acc: acc[key] = [v * factor for v in acc[key]]
    text = json.dumps(doc, separators=(',', ':')).encode()
    text += b' ' * (-len(text) % 4)
    out = struct.pack('<III', magic, version, 12 + 8 + len(text) + 8 + len(data)) + struct.pack('<II', len(text), jtype) + text + struct.pack('<II', len(data), btype) + bytes(data)
    open(dst + '.new', 'wb').write(out)
    os.replace(dst + '.new', dst)
    print('%d position sets scaled by %g: %s' % (len(done), factor, [doc['accessors'][i].get('max') for i in done]))

if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2], float(sys.argv[3]))
