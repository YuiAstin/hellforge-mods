"""The Gehenna dungeon's wall and pillar: glTF models on two of the game's solid boxes, and their textures (all our own work).
Run in the mod folder. The boxes: wall x -1..0, y -12..0, z 0..10.98; pillar x -4.04..0, y 0..3.27, z 0..11.49.
They stand 1.5 m in the ground, so that no crater opens a way under them: the plinth is that much higher."""
import json,struct
import numpy as np
from PIL import Image
def glb(path,parts,joint):
    """parts: {material: [(4 corners counter-clockwise from outside, normal, uv of each)]}; game axes, metres. joint: the one
    the borrowed box hangs on; without it the engine puts the box nowhere and dies in its collision tree"""
    buf=b''; views=[]; acc=[]; prims=[]; mats=[]
    def add(a,target,comp,typ,mm=False):
        nonlocal buf
        d=a.tobytes(); views.append({'buffer':0,'byteOffset':len(buf),'byteLength':len(d),'target':target}); buf+=d+b'\0'*(-len(d)%4)
        e={'bufferView':len(views)-1,'componentType':comp,'count':len(a),'type':typ}
        if mm: e['min']=a.min(0).tolist(); e['max']=a.max(0).tolist()
        acc.append(e); return len(acc)-1
    for m,quads in parts.items():
        P=[];N=[];U=[];I=[]
        for c,n,uv in quads:
            k=len(P)
            for q,t in zip(c,uv): P.append((q[0],q[2],-q[1])); N.append((n[0],n[2],-n[1])); U.append(t)
            I+=[k,k+1,k+2,k,k+2,k+3]
        mats.append({'name':m})
        prims.append({'attributes':{'POSITION':add(np.array(P,'<f4'),34962,5126,'VEC3',True),'NORMAL':add(np.array(N,'<f4'),34962,5126,'VEC3'),'TEXCOORD_0':add(np.array(U,'<f4'),34962,5126,'VEC2')},
            'indices':add(np.array(I,'<u2'),34963,5123,'SCALAR'),'material':len(mats)-1})
    g={'asset':{'version':'2.0'},'scene':0,'scenes':[{'nodes':[0,1]}],'nodes':[{'name':'body','mesh':0},{'name':'collision','children':[2]},{'name':joint}],'meshes':[{'primitives':prims}],'materials':mats,'accessors':acc,'bufferViews':views,'buffers':[{'byteLength':len(buf)}]}
    j=json.dumps(g).encode(); j+=b' '*(-len(j)%4)
    open(path,'wb').write(struct.pack('<4sII',b'glTF',2,20+len(j)+8+len(buf))+struct.pack('<I4s',len(j),b'JSON')+j+struct.pack('<I4s',len(buf),b'BIN\0')+buf)
    print(path,sum(len(q) for q in parts.values())*2,'triangles')
T=4.0   # a texture is 4 m
def box(x0,y0,z0,x1,y1,z1,skip=()):
    v=lambda a,b:(a/T,-b/T); Q=[]
    F={'x+':(((x1,y0,z0),(x1,y1,z0),(x1,y1,z1),(x1,y0,z1)),(1,0,0),1),'x-':(((x0,y1,z0),(x0,y0,z0),(x0,y0,z1),(x0,y1,z1)),(-1,0,0),1),
       'y+':(((x1,y1,z0),(x0,y1,z0),(x0,y1,z1),(x1,y1,z1)),(0,1,0),0),'y-':(((x0,y0,z0),(x1,y0,z0),(x1,y0,z1),(x0,y0,z1)),(0,-1,0),0),
       'z+':(((x0,y0,z1),(x1,y0,z1),(x1,y1,z1),(x0,y1,z1)),(0,0,1),-1),'z-':(((x0,y1,z0),(x1,y1,z0),(x1,y0,z0),(x0,y0,z0)),(0,0,-1),-1)}
    for k,(c,n,a) in F.items():
        if k in skip: continue
        Q.append((c,n,[v(q[a],q[2]) if a>=0 else v(q[0],q[1]) for q in c]))
    return Q
def dressed(x0,y0,x1,y1,h,ends):
    s=box(x0,y0,0,x1,y1,h-.02,('z-',)); t=[]
    g=lambda o,a,b:box(x0-o,y0-(o if ends else 0),a,x1+o,y1+(o if ends else 0),b,('z-',) if a==0 else ())
    t+=g(.14,0,2.6); t+=g(.08,2.6,2.75); t+=g(.08,8.1,8.35); t+=g(.12,h-.75,h-.45); t+=g(.22,h-.45,h)
    return s,t
s,t=dressed(-1,-12,0,0,10.98,False)
for y in (-12,-8.2,-4.5,-.7): t+=box(-1.09,y,2.75,.09,y+.7,10.23,('z-','z+'))    # pilasters, on both sides
glb('models/wall.glb',{'Stone':s,'Trim':t},'c_tutorial_bug_zoo_wall_02_01')
s,t=dressed(-4.04,0,0,3.27,11.49,True); glb('models/pillar.glb',{'Stone':s,'Trim':t},'c_tutorial_bug_zoo_wall_01')
# ---- textures, 4 x 4 m: ashlar for the wall, plain dark stone for the trim
n=1024; rng=np.random.default_rng(4)
def noise(*oct):
    o=np.zeros((n,n))
    for k,a in oct:
        g=rng.random((k,k)); g=np.pad(g,((0,1),(0,1)),'wrap'); im=Image.fromarray((g*255).astype('u1')).resize((n+n//k,n+n//k),Image.BICUBIC)
        o+=a*(np.asarray(im,float)[:n,:n]/255-.5)
    return o
yy,xx=np.mgrid[0:n,0:n]; H=8; bh=n//H; row=yy//bh; W=n//4
sh=(row%2)*(W//2); bx=((xx+sh)%n)//W; ex=np.minimum((xx+sh)%W,W-1-(xx+sh)%W); ey=np.minimum(yy%bh,bh-1-yy%bh); e=np.minimum(ex,ey)
joint=np.clip(e/5.0,0,1); tone=rng.random((H,4))[row,bx]
grain=noise((8,.5),(32,.35),(128,.3),(512,.25)); height=joint*1.0+grain*.12+tone*.05
def normal(h,k):
    dx=(np.roll(h,-1,1)-np.roll(h,1,1))*k; dy=(np.roll(h,-1,0)-np.roll(h,1,0))*k; l=np.sqrt(dx*dx+dy*dy+1)
    return np.stack([(-dx/l)*.5+.5,(dy/l)*.5+.5,1/l*.5+.5],-1)
def save(a,p): Image.fromarray((np.clip(a,0,1)*255).astype('u1')).save('textures/'+p,optimize=True)
lum=(.80+.16*(tone-.5)+.20*grain)*(.45+.55*joint); save(lum[...,None]*np.array([.47,.41,.35]),'stone_albedo.png')
save(normal(height,2.2),'stone_normal.png'); ao=.55+.45*joint; z=np.zeros((n,n)); save(np.stack([z,.82+.1*grain,ao],-1),'stone_mra.png')
g2=noise((8,.4),(64,.4),(256,.3)); save((.85+.22*g2)[...,None]*np.array([.15,.12,.125]),'trim_albedo.png')
save(normal(g2,.8),'trim_normal.png'); save(np.stack([z,.60+.12*g2,z+1],-1),'trim_mra.png')
