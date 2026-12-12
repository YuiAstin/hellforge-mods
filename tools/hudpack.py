"""Packs a kit's HUD Lua into its data patch (mods/<kit>/data/9ba626afa44a3aa3.patch_0), next to what the patch already
holds (an animation saved with HD2SDK), without HD2Runtime's SDK: the HUD resource is the Lua source wrapped the way that
SDK's build wraps an addon (Bingus Shared Loader v15+ / API 1, HD2Runtime >= the hud-src/hd2runtime.json minimum), as a
"lua" resource named murmur64(<resource>). No images (the tiles draw short names).

    python tools/hudpack.py blaze
"""
import json, os, struct, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
M = 0xC6A4A7935BD1E995
MASK = (1 << 64) - 1


def murmur64(s):
    data = s.encode()
    h = (len(data) * M) & MASK
    n = len(data) // 8 * 8
    for i in range(0, n, 8):
        k = int.from_bytes(data[i:i + 8], 'little')
        k = (k * M) & MASK; k ^= k >> 47; k = (k * M) & MASK
        h ^= k; h = (h * M) & MASK
    if n != len(data):
        h ^= int.from_bytes(data[n:], 'little'); h = (h * M) & MASK
    h ^= h >> 47; h = (h * M) & MASK; h ^= h >> 47
    return h


LUA = murmur64('lua')

WRAP_HEAD = '''-- HD2-Addon: %(res)s
local loader=rawget(_G,'CowboyBingusModLoader')
assert(loader and loader.api==1 and type(loader.version)=='number' and loader.version>=16,
    'Requires Bingus Shared Loader v15+ / API 1')
local hd2=require('mods/skyeshade/hd2runtime')
local function semver(v)
    local core,pre=tostring(v):match('^([^%%-+]+)%%-?([^+]*)')
    local a,b,c=(core or''):match('^(%%d+)%%.(%%d+)%%.(%%d+)$')
    assert(a,'Invalid HD2Runtime version: '..tostring(v))
    local ids={}
    for id in(pre~=''and pre..'.'or''):gmatch('([^%%.]*)%%.')do ids[#ids+1]=id end
    return {tonumber(a),tonumber(b),tonumber(c),ids}
end
local function order(p,q)
    local x,y=tonumber(p:match('^%%d+$')),tonumber(q:match('^%%d+$'))
    if x and y then return x<y and -1 or x>y and 1 or 0 end
    if x then return -1 end
    if y then return 1 end
    return p<q and -1 or p>q and 1 or 0
end
local function at_least(have,need)
    local x,y=semver(have),semver(need)
    for i=1,3 do if x[i]~=y[i]then return x[i]>y[i]end end
    local p,q=x[4],y[4]
    if#p==0 then return true end
    if#q==0 then return false end
    for i=1,math.max(#p,#q)do
        if p[i]==nil then return false end
        if q[i]==nil then return true end
        local o=order(p[i],q[i])
        if o~=0 then return o>0 end
    end
    return true
end
local minimum="%(min)s"
local satisfied=hd2.api_version==1 and at_least(hd2.version,minimum)
if not satisfied and hd2.api_version==1 then
    local compatibility=type(hd2.compatibility)=='table'and hd2.compatibility.require_runtime
    if type(compatibility)=='function'then pcall(compatibility,"%(res)s",minimum,"%(name)s")end
end
assert(satisfied,'HD2Runtime dependency version mismatch')
local key='HD2RuntimeMod:'.."%(res)s"
local existing=rawget(_G,key)
if existing then return existing end
local function start()
'''
WRAP_TAIL = '''
end
local run=type(hd2.events)=='table' and hd2.events.run_as
local state
if type(run)=='function' then state=run("%(res)s",start) else state=start() end
state=state or true
rawset(_G,key,state)
return state
'''


def read_patch(path):
    P = open(path, 'rb').read()
    magic, nt, nf = struct.unpack_from('<III', P, 0)
    assert magic == 0xF0000011, 'not a patch'
    assert len(open(path + '.gpu_resources', 'rb').read()) == 0 and len(open(path + '.stream', 'rb').read()) == 0, 'gpu/stream data: not handled'
    off = 72 + 32 * nt
    files = []
    for i in range(nf):
        name, typ, doff = struct.unpack_from('<QQQ', P, off + 80 * i)
        dsize = struct.unpack_from('<I', P, off + 80 * i + 0x38)[0]
        files.append((typ, name, P[doff:doff + dsize]))
    return files


def write_patch(path, files):
    files = sorted(files)
    types = sorted({t for t, _, _ in files})
    head = 72 + 32 * len(types) + 80 * len(files)
    data, offs = bytearray(), []
    pos = (head + 15) & ~15
    for _, _, d in files:
        offs.append(pos + len(data))
        data += d
        data += b'\0' * ((-len(data)) % 16)
    out = bytearray(struct.pack('<III', 0xF0000011, len(types), len(files)) + b'\0' * 60)
    for t in types:
        out += struct.pack('<QQQII', 0, t, sum(1 for f in files if f[0] == t), 16, 64)
    for i, (t, n, d) in enumerate(files):
        out += struct.pack('<QQQQQQQIIIIII', n, t, offs[i], 0, 0, 0, 0, len(d), 0, 0, 16, 64, i)
    out += b'\0' * (pos - len(out))
    out += data
    open(path, 'wb').write(out)
    open(path + '.gpu_resources', 'wb').close()
    open(path + '.stream', 'wb').close()


def main(kit):
    mod = os.path.join(ROOT, 'mods', kit)
    meta = json.load(open(os.path.join(mod, 'hud-src', 'hd2runtime.json')))
    res, name, minimum = meta['resource'], meta['name'], meta['requires']['hd2runtime']['min_version']
    src = open(os.path.join(mod, 'hud-src', kit + '_hud.lua'), encoding='utf-8').read()
    text = (WRAP_HEAD % {'res': res, 'min': minimum, 'name': name}) + src + (WRAP_TAIL % {'res': res})
    body = text.encode('utf-8')
    lua = struct.pack('<II', len(body), 2) + body
    path = os.path.join(mod, 'data', '9ba626afa44a3aa3.patch_0')
    rid = murmur64(res)
    files = [f for f in read_patch(path) if not (f[0] == LUA and f[1] == rid)]
    files.append((LUA, rid, lua))
    write_patch(path, files)
    check = read_patch(path)
    print('%s: %d resources (%s), HUD %s %d bytes' % (path, len(check), ', '.join('%016x/%016x %d' % (t, n, len(d)) for t, n, d in check), res, len(lua)))


if __name__ == '__main__':
    for k in sys.argv[1:] or sys.exit(__doc__):
        main(k)
