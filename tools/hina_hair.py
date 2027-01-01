"""Hina Boss Model: her hair and wings on joints of their own, so that the mod can swing them (src/swing.h).
  python3 -I hina_hair.py <folder of the pack's original files> <folder to write> [<src/swing_rest.h to write>]
Run it again on a pack built anew in Blender: the strands are found by where they are. Her model stands on the SEAF's skeleton, whose 16 face joints and the
8 of a cape are in the pack's list of bones and carry nothing. Each becomes a joint of a strand: it gets its place (the bind matrix), and the vertices of the
strand are weighted along it. The unit is written again at the end of the patch file with a longer list of bones; nothing else in the pack moves.
Needs numpy. The pack is made from the game's files: it stays on the PC."""
import os, shutil, struct, sys
import numpy as np
M=(1<<64)-1
def murmur(data):
    m,r=0xc6a4a7935bd1e995,47; h=(len(data)*m)&M; n=len(data)//8
    for i in range(n): k=struct.unpack_from('<Q',data,i*8)[0]; k=k*m&M; k^=k>>r; k=k*m&M; h^=k; h=h*m&M
    t=data[n*8:]
    for i in range(len(t)-1,-1,-1): h^=t[i]<<(8*i)
    if t: h=h*m&M
    h^=h>>r; h=h*m&M; return h^(h>>r)
h32=lambda s:murmur(s.encode())>>32
# strand: kind, the joint it hangs from, its own joints, their places and the tip in model space (x right, y ahead, z up, metres), for her left (-x) mirrored
def pair(kind,root,left,right,pts): return [(kind,root,left,[(-x,y,z) for x,y,z in pts],-1),(kind,root,right,pts,1)]
STRANDS=[('tail','head',['upper_lip','eye_l','eye_r'],[(0,-.20,1.17),(0,-.34,1.03),(0,-.46,.83),(0,-.56,.58)],0)]
STRANDS+=pair('side','head',['eyelid_upper_l','eyelid_lower_l'],['eyelid_upper_r','eyelid_lower_r'],[(.05,-.23,1.14),(.19,-.35,.90),(.24,-.56,.60)])
STRANDS+=pair('long','head',['eyebrow_l','cheek_l','mouth_corner_l'],['eyebrow_r','cheek_r','mouth_corner_r'],[(.17,-.13,.92),(.21,-.22,.68),(.32,-.34,.44),(.31,-.43,.16)])
STRANDS+=[('ahoge','head',['jaw'],[(0,-.12,1.19),(0,.08,1.25)],0)]
STRANDS+=pair('front','head',['tongue'],['lower_lip'],[(.15,.06,.92),(.18,.10,.60)])
STRANDS+=pair('wing','chest',['cape1','cape2'],['cape3','cape4'],[(.02,-.06,.45),(.27,-.57,.38),(.62,-.40,.50)])
class Unit:
    def __init__(s,folder):
        n=[f for f in os.listdir(folder) if f.endswith('.patch_0')]; assert len(n)==1; s.name=n[0]
        s.d=bytearray(open(os.path.join(folder,s.name),'rb').read()); s.g=bytearray(open(os.path.join(folder,s.name+'.gpu_resources'),'rb').read())
        magic,nt,nf=struct.unpack_from('<III',s.d,0); assert magic==0xF0000011; hit=[0x48+nt*32+i*80 for i in range(nf) if struct.unpack_from('<Q',s.d,0x48+nt*32+i*80+8)[0]==murmur(b'unit')]
        assert len(hit)==1,'one unit in the pack'; s.e=hit[0]; s.off,_,s.goff=struct.unpack_from('<3Q',s.d,s.e+16); s.size=struct.unpack_from('<I',s.d,s.e+56)[0]
        s.u=bytearray(s.d[s.off:s.off+s.size]); r=s.r; t=r(0x34); n=r(t); s.world=np.frombuffer(bytes(s.u[t+16+64*n:t+16+128*n]),'<f4').reshape(n,4,4).astype(float)
        s.hash=[r(t+16+132*n+4*i) for i in range(n)]
    def r(s,o): return struct.unpack_from('<I',s.u,o)[0]
    def rows(s,o): return [o+s.r(o+4+4*i) for i in range(s.r(o))]
    def node(s,name): return s.hash.index(h32(name))
def pieces(p,I):     # the mesh's loose parts, welded by place
    _,w=np.unique(np.round(p*2e4).astype(int),axis=0,return_inverse=True); w=w.ravel(); up=np.arange(w.max()+1)
    def f(x):
        while up[x]!=x: up[x]=up[up[x]]; x=up[x]
        return x
    for t in w[I]:
        for q in t[1:]: up[f(q)]=f(t[0])
    return np.unique([f(x) for x in w],return_inverse=True)[1]
def along(p,pts):    # how far down the strand each point is (metres, negative above its root), and how far from it
    P=np.array(pts,float); best=np.full(len(p),1e9); at=np.zeros(len(p)); s=0
    for k in range(len(P)-1):
        d=P[k+1]-P[k]; L=np.linalg.norm(d); t=(p-P[k])@d/L; c=np.clip(t,-9 if k==0 else 0,9 if k==len(P)-2 else L); q=np.linalg.norm(p-P[k]-np.clip(t,0,L)[:,None]*d/L,axis=1)
        m=q<best; best[m]=q[m]; at[m]=s+c[m]; s+=L
    return at,best
def main(src,dst,header=None):
    s=Unit(src); r=s.r; bones=s.rows(r(0x58)); streams=s.rows(r(0x5C)); meshes=s.rows(r(0x64)); b=bones[0]
    n=r(b); real=[r(b+r(b+8)+4*i) for i in range(n)]; fo=b+r(b+12); assert r(fo)==1; remap=[r(fo+r(fo+4)+4*i) for i in range(r(fo+8))]; slot={real[q]:i for i,q in enumerate(remap)}
    for o in bones: assert r(o)==n and [r(o+r(o+8)+4*i) for i in range(n)]==real and [r(o+r(o+12)+r(o+r(o+12)+4)+4*i) for i in range(len(remap))]==remap
    joints=[(st[2][k],st[1],(st[2][k-1] if k else st[1]),st[3][k],st[3][k+1],st[0]) for st in STRANDS for k in range(len(st[2]))]
    for j in joints: assert s.node(j[0]) not in slot,j[0]+' already carries vertices: run this on the original pack'
    new=remap+[real.index(s.node(j[0])) for j in joints]; jslot={j[0]:len(remap)+i for i,j in enumerate(joints)}
    # one mesh, written once a level of detail: read the first, weight it, and put it in every copy
    def lod(m):
        st=streams[r(m+60)]; c=r(st+328); sec=m+r(m+124); return st,r(st+356),s.goff+r(st+416)+r(sec+4)*r(st+356),r(sec+8),s.goff+r(st+424)+r(sec+12)*2,r(sec+16)
    skinned=[lod(m) for m in meshes if r(m+56)!=0xFFFFFFFF]; st,stride,at,nv,ia,ni=skinned[0]; kinds={struct.unpack_from('<II',s.u,st+8+20*i):sum({0:4,1:8,2:12,4:4,28:4,30:4,33:4,35:8}[r(st+12+20*q)] for q in range(i)) for i in range(r(st+328))}
    op,ow,ox=kinds[(0,2)],kinds[(7,35)],kinds[(6,28)]; V=np.frombuffer(bytes(s.g[at:at+nv*stride]),'u1').reshape(nv,stride).copy()
    p=np.frombuffer(V[:,op:op+12].tobytes(),'<f4').reshape(-1,3).astype(float); w=np.frombuffer(V[:,ow:ow+8].tobytes(),'<f2').reshape(-1,4).astype(float); x=V[:,ox:ox+4].astype(int)
    I=np.frombuffer(bytes(s.g[ia:ia+ni*2]),'<u2').astype(int).reshape(-1,3); isl=pieces(p,I); num=isl.max()+1
    size=np.bincount(isl); lo=np.array([[p[isl==k][:,a].min() for a in range(3)] for k in range(num)]); hi=np.array([[p[isl==k][:,a].max() for a in range(3)] for k in range(num)])
    on=lambda bone:(w*(x==slot[s.node(bone)])).sum(1)>.5
    hd=np.array([on('head')[isl==k].mean()>.9 for k in range(num)]); ch=np.array([on('chest')[isl==k].mean()>.9 for k in range(num)])
    one=lambda m,what:(lambda q:(q[0] if len(q)==1 else sys.exit('%s: %d pieces match, not 1'%(what,len(q)))))(np.nonzero(m)[0])
    mainh=one(hd&(size>900)&(lo[:,2]<.4),'the long hair'); tail=one(hd&(lo[:,1]<-.5)&(size>150)&(abs(lo[:,0]+hi[:,0])<.1)&(np.arange(num)!=mainh),'the tail')
    sides={g:one(hd&(lo[:,1]<-.5)&(size>120)&((lo[:,0]+hi[:,0])*g>.2),'a side tail') for g in(-1,1)}; aho=one(hd&(size>20)&(lo[:,2]>1.1)&(hi[:,1]>.05)&(hi[:,2]<1.3)&(abs(lo[:,0]+hi[:,0])<.05),'the ahoge')
    wings={g:np.nonzero(ch&(np.where(g>0,hi[:,0],-lo[:,0])>.44)&(np.where(g>0,lo[:,0],-hi[:,0])>-.01))[0] for g in(-1,1)}
    part=[]; root_d={}
    for kind,root,names,pts,g in STRANDS:
        if kind=='tail': m=isl==tail
        elif kind=='side': m=isl==sides[g]
        elif kind=='ahoge': m=isl==aho
        elif kind=='wing': m=np.isin(isl,wings[g])
        else: m=(isl==mainh)&(p[:,0]*g>0)
        part.append(m)
    L=[along(p,st[3]) for st in STRANDS]; byname={(st[0],st[4]):i for i,st in enumerate(STRANDS)}
    for g in(-1,1):                      # the long side and the front lock share a piece: each vertex to the nearer, all over the scalp to neither
        a,f=byname[('long',g)],byname[('front',g)]; nearer=L[f][1]<L[a][1]; part[f]&=nearer; part[a]&=~nearer
    for m,(at_s,_),(kind,root,names,pts,g) in zip(part,L,STRANDS):
        seg=[np.linalg.norm(np.subtract(pts[k+1],pts[k])) for k in range(len(names))]; s0=np.cumsum([0]+seg); cen=[-.15*seg[0]]+[s0[k]+.5*seg[k] for k in range(len(names))]; ids=[slot[s.node(root)]]+[jslot[q] for q in names]
        for i in np.nonzero(m)[0]:
            k=int(np.searchsorted(cen,at_s[i])); ws={ids[0]:1.0} if k==0 else {ids[-1]:1.0} if k==len(cen) else None
            if ws is None: t=(at_s[i]-cen[k-1])/(cen[k]-cen[k-1]); t=t*t*(3-2*t); ws={ids[k-1]:1-t,ids[k]:t}
            a=sorted(ws.items(),key=lambda q:-q[1])+[(0,0.0)]*4; x[i]=[q[0] for q in a[:4]]; w[i]=[q[1] for q in a[:4]]
        print('%-5s %2d  %4d vertices'%(kind,g,m.sum()))
    V[:,ow:ow+8]=np.frombuffer(w.astype('<f2').tobytes(),'u1').reshape(-1,8); V[:,ox:ox+4]=x
    for _,sd,a,c,_,_ in skinned:
        assert sd==stride and c==nv; old=np.frombuffer(bytes(s.g[a:a+nv*stride]),'u1').reshape(nv,stride); keep=[q for q in range(stride) if not(ow<=q<ow+8 or ox<=q<ox+4)]; assert (old[:,keep]==V[:,keep]).all(),'the levels of detail differ'
        s.g[a:a+nv*stride]=V.tobytes()
    # the joints' places: turned as the joint the strand hangs from, so that at rest each only carries its place
    for o in bones:
        for j in joints:
            B=s.world[s.node(j[1])].copy(); B[3,:3]=j[3]; s.u[o+r(o+4)+64*real.index(s.node(j[0])):][:0]; q=o+r(o+4)+64*real.index(s.node(j[0])); s.u[q:q+64]=np.linalg.inv(B).astype('<f4').tobytes()
    s.u+=b'\0'*(-len(s.u)%16); table=len(s.u); s.u+=struct.pack('<%dI'%len(new),*new); s.u+=b'\0'*(-len(s.u)%16)
    for o in bones: f=o+r(o+12); struct.pack_into('<II',s.u,f+4,table-f,len(new))
    s.d+=b'\0'*(-len(s.d)%16); struct.pack_into('<Q',s.d,s.e+16,len(s.d)); struct.pack_into('<I',s.d,s.e+56,len(s.u)); s.d+=s.u
    os.makedirs(dst,exist_ok=True)
    for f in os.listdir(src): (None if f.startswith(s.name) and not f.endswith('.stream') else shutil.copyfile(os.path.join(src,f),os.path.join(dst,f)))
    open(os.path.join(dst,s.name),'wb').write(s.d); open(os.path.join(dst,s.name+'.gpu_resources'),'wb').write(s.g)
    if header:
        out=['/* Written by tools/hina_hair.py with the model pack: where each strand of her hair and wings hangs. */','static const SwingJoint kSwing[] = {   /* joint, hangs from, the one before it, its parent in the skeleton, its place and the next one\'s, as its root sees them, kind */']
        par=lambda n:None
        t=r(0x34); N=r(t); parent=[struct.unpack_from('<H',s.u,t+16+128*N+4*i+2)[0] for i in range(N)]; known={h32(q):q for q in('head','chest')}; known.update({h32(j[0]):j[0] for j in joints})
        order=[j[0] for j in joints]
        for i,j in enumerate(joints):
            R=s.world[s.node(j[1])]; loc=lambda q:(np.array(q)-R[3,:3])@np.linalg.inv(R[:3,:3]); up=known[s.hash[parent[s.node(j[0])]]]
            if up in order: assert order.index(up)<i,'%s before %s'%(j[0],up)
            a,c=loc(j[3]),loc(j[4]); out.append('    {"%s", "%s", %d, "%s", {%s}, {%s}, %s},'%(j[0],j[1],order.index(j[2]) if j[2] in order else -1,up,', '.join('%.4ff'%v for v in a),', '.join('%.4ff'%v for v in c),{'tail':'SW_HAIR','side':'SW_HAIR','long':'SW_HAIR','front':'SW_FRONT','ahoge':'SW_AHOGE','wing':'SW_WING'}[j[5]]))
        open(header,'w',newline='\n').write('\n'.join(out+['};',''])); print('wrote',header)
    print('wrote',dst)
if __name__=='__main__':
    if len(sys.argv) not in(3,4): sys.exit(__doc__)
    main(*sys.argv[1:])
