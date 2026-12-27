import struct,sys,hashlib
# DXBC checksum: MD5 with a non-standard final block (as in vkd3d / Wine's dxbc checksum)
def _md5_blocks(state,data):
    import math
    s=[7,12,17,22]*4+[5,9,14,20]*4+[4,11,16,23]*4+[6,10,15,21]*4
    K=[int(abs(math.sin(i+1))*2**32)&0xffffffff for i in range(64)]
    for off in range(0,len(data),64):
        M=struct.unpack_from('<16I',data,off); a,b,c,d=state
        for i in range(64):
            if i<16: f=(b&c)|(~b&d); g=i
            elif i<32: f=(d&b)|(~d&c); g=(5*i+1)%16
            elif i<48: f=b^c^d; g=(3*i+5)%16
            else: f=c^(b|~d&0xffffffff); g=(7*i)%16
            f=(f+a+K[i]+M[g])&0xffffffff
            a,d,c=d,c,b
            b=(b+((f<<s[i]|f>>(32-s[i]))&0xffffffff))&0xffffffff
        state=[(x+y)&0xffffffff for x,y in zip(state,(a,b,c,d))]
    return state
def dxbc_checksum(buf):
    data=buf[20:]; n=len(data); bits=n*8
    state=[0x67452301,0xefcdab89,0x98badcfe,0x10325476]
    full=n//64*64; state=_md5_blocks(state,data[:full])
    last=data[full:]; ll=len(last)
    if ll>=56:
        blk=last+b'\x80'+b'\0'*(64-ll-1); state=_md5_blocks(state,blk)
        blk=struct.pack('<I',bits)+b'\0'*56+struct.pack('<I',(bits>>2)|1)
        state=_md5_blocks(state,blk)
    else:
        blk=struct.pack('<I',bits)+last+b'\x80'+b'\0'*(56-ll-1)
        blk=blk[:60]+struct.pack('<I',(bits>>2)|1)
        state=_md5_blocks(state,blk)
    return struct.pack('<4I',*state)
d=bytearray(open(sys.argv[1],'rb').read())
n=struct.unpack_from('<I',d,28)[0]
for o in struct.unpack_from('<%dI'%n,d,32):
    if d[o:o+4]==b'SHDR': d[o:o+4]=b'SHEX'
d[4:20]=dxbc_checksum(bytes(d))
open(sys.argv[2],'wb').write(d)
