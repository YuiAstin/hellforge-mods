#!/usr/bin/env python3
"""Compile a mod shader for HellForge: shader_build.py <in.hlsl> <out.dxbc> [--compiler <vkd3d-compiler>] [-I <dir>].

vkd3d-compiler (2.2 or newer) names a pixel shader's code chunk SHDR; the game's stages carry SHEX, and HellForge
takes only that. This compiles, renames the chunk and signs the container again (DXBC's own MD5, as vkd3d-shader's
checksum.c). The HellForge shader headers are found in -I, or beside the .hlsl.
"""
import argparse, math, os, shutil, struct, subprocess, sys, tempfile

K = [int(abs(math.sin(i + 1)) * 2 ** 32) & 0xFFFFFFFF for i in range(64)]
TURN = [7, 12, 17, 22] * 4 + [5, 9, 14, 20] * 4 + [4, 11, 16, 23] * 4 + [6, 10, 15, 21] * 4

def md5_block(state, block):
    x = struct.unpack('<16I', block)
    a, b, c, d = state
    for i in range(64):
        if i < 16: f, g = (b & c) | (~b & d), i
        elif i < 32: f, g = (d & b) | (~d & c), (5 * i + 1) % 16
        elif i < 48: f, g = b ^ c ^ d, (3 * i + 5) % 16
        else: f, g = c ^ (b | ~d), (7 * i) % 16
        f = (f + a + K[i] + x[g]) & 0xFFFFFFFF
        a, d, c = d, c, b
        b = (b + ((f << TURN[i]) | (f >> (32 - TURN[i])))) & 0xFFFFFFFF
    return [(s + v) & 0xFFFFFFFF for s, v in zip(state, (a, b, c, d))]

def checksum(container):
    """DXBC's hash of everything after it: MD5's rounds, with the length in the last block's first and last words."""
    data = container[20:]
    state = [0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476]
    whole = len(data) // 64 * 64
    for o in range(0, whole, 64): state = md5_block(state, data[o:o + 64])
    rest, bits = data[whole:], (len(data) * 8) & 0xFFFFFFFF
    if len(rest) >= 56:
        state = md5_block(state, (rest + b'\x80').ljust(64, b'\0'))
        last = bytearray(64)
    else:
        last = bytearray((bytes(4) + rest + b'\x80').ljust(64, b'\0'))
    last[0:4] = struct.pack('<I', bits)
    last[60:64] = struct.pack('<I', (bits >> 2) | 1)
    return struct.pack('<4I', *md5_block(state, bytes(last)))

def fix(raw):
    assert raw[:4] == b'DXBC', 'not a DXBC container'
    count = struct.unpack_from('<I', raw, 28)[0]
    chunks = []
    for o in struct.unpack_from('<%dI' % count, raw, 32):
        size = struct.unpack_from('<I', raw, o + 4)[0]
        chunks.append((b'SHEX' if raw[o:o + 4] == b'SHDR' else raw[o:o + 4], raw[o + 8:o + 8 + size]))
    assert any(name == b'SHEX' for name, _ in chunks), 'no code chunk'
    body, offsets, at = b'', [], 32 + 4 * count
    for name, data in chunks:
        offsets.append(at + len(body))
        body += name + struct.pack('<I', len(data)) + data
    out = bytearray(b'DXBC' + bytes(16) + struct.pack('<III', 1, at + len(body), count) + struct.pack('<%dI' % count, *offsets) + body)
    out[4:20] = checksum(bytes(out))
    return bytes(out), dict((name.decode(), len(data)) for name, data in chunks)

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('hlsl'); ap.add_argument('dxbc')
    ap.add_argument('--compiler', default=os.environ.get('VKD3D_COMPILER', 'vkd3d-compiler'))
    ap.add_argument('-I', dest='include', default=None)
    a = ap.parse_args()
    with tempfile.TemporaryDirectory() as tmp:
        src = os.path.join(tmp, os.path.basename(a.hlsl))
        shutil.copy(a.hlsl, src)
        for d in (os.path.dirname(os.path.abspath(a.hlsl)), a.include):
            if d:
                for f in os.listdir(d):
                    if f.endswith('.hlsli'): shutil.copy(os.path.join(d, f), tmp)
        raw = os.path.join(tmp, 'raw.dxbc')
        r = subprocess.run([a.compiler, '-x', 'hlsl', '-b', 'dxbc-tpf', '-p', 'ps_5_0', '-e', 'main', '-o', raw, os.path.basename(src)], cwd=tmp, capture_output=True, text=True)
        if r.returncode or not os.path.exists(raw):
            sys.exit('compile failed (vkd3d-compiler 2.2 or newer is needed):\n' + r.stdout + r.stderr)
        out, chunks = fix(open(raw, 'rb').read())
    open(a.dxbc + '.new', 'wb').write(out)
    os.replace(a.dxbc + '.new', a.dxbc)
    print('%s: %d bytes, chunks %s' % (a.dxbc, len(out), chunks))

if __name__ == '__main__':
    main()
