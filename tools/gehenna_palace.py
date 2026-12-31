"""The Gehenna dungeon's looks: a pale neoclassical palace, all our own models and textures. Run in the mod folder, with the plan's
rooms and passages in plan.json (tools/gehenna_plan.py). Writes models/*.glb, textures/*.png and src/palace.h.
  core walls   plain blocks on the game's solid boxes (wall, pillar): what stops people and shots
  fronts       one mesh a room, standing 0.2 m out of the core: panels, windows, pilasters, cornice, balustrade. No body of their own:
               they borrow the wall's box and keep it 60 m under the ground
  columns      a visible one on a thin solid plate, and more plates turned across it"""
import json,math,struct,sys
import numpy as np
from PIL import Image
T=4.0
class Mesh:
    def __init__(s): s.p={}
    def quad(s,m,c,n,uv=None):
        u,v=[[c[i][j]-c[0][j] for j in range(3)] for i in(1,2)]; q=n[0] if isinstance(n[0],(tuple,list)) else n   # turned to face its normal
        if (u[1]*v[2]-u[2]*v[1])*q[0]+(u[2]*v[0]-u[0]*v[2])*q[1]+(u[0]*v[1]-u[1]*v[0])*q[2]<0:
            c=c[::-1]; n=n[::-1] if isinstance(n[0],(tuple,list)) else n; uv=uv[::-1] if uv else uv
        P,N,U,I=s.p.setdefault(m,([],[],[],[])); k=len(P); P.extend(c); N.extend(n if isinstance(n[0],(tuple,list)) else [n]*len(c))
        if uv is None:
            q=n if not isinstance(n[0],(tuple,list)) else n[0]; a=max(range(3),key=lambda i:abs(q[i]))
            uv=[((v[1] if a==0 else v[0])/T,-(v[2] if a<2 else v[1])/T) for v in c]
        U.extend(uv)
        for i in range(1,len(c)-1): I.extend((k,k+i,k+i+1))
    def tris(s): return sum(len(v[3])//3 for v in s.p.values())
    def save(s,path,joint=None,sunk=0):
        buf=bytearray(); views=[]; acc=[]; prims=[]; mats=[]
        def add(a,tgt,comp,typ,mm=False):
            d=a.tobytes(); views.append({'buffer':0,'byteOffset':len(buf),'byteLength':len(d),'target':tgt}); buf.extend(d+b'\0'*(-len(d)%4))
            e={'bufferView':len(views)-1,'componentType':comp,'count':len(a),'type':typ}
            if mm: e['min']=a.min(0).tolist(); e['max']=a.max(0).tolist()
            acc.append(e); return len(acc)-1
        for m,(P,N,U,I) in s.p.items():
            p=np.array(P,'<f4')[:,[0,2,1]]; p[:,2]*=-1; n=np.array(N,'<f4')[:,[0,2,1]]; n[:,2]*=-1; mats.append({'name':m})
            prims.append({'attributes':{'POSITION':add(p.copy(),34962,5126,'VEC3',True),'NORMAL':add(n.copy(),34962,5126,'VEC3'),'TEXCOORD_0':add(np.array(U,'<f4'),34962,5126,'VEC2')},
                'indices':add(np.array(I,'<u4'),34963,5125,'SCALAR'),'material':len(mats)-1})
        nodes=[{'name':'body','mesh':0}]; top=[0]
        if joint: nodes+=[{'name':'collision','children':[2]},{'name':joint,'translation':[0,-sunk,0]}]; top.append(1)
        g={'asset':{'version':'2.0'},'scene':0,'scenes':[{'nodes':top}],'nodes':nodes,'meshes':[{'primitives':prims}],'materials':mats,'accessors':acc,'bufferViews':views,'buffers':[{'byteLength':len(buf)}]}
        j=json.dumps(g).encode(); j+=b' '*(-len(j)%4)
        open(path,'wb').write(struct.pack('<4sII',b'glTF',2,28+len(j)+len(buf))+struct.pack('<I4s',len(j),b'JSON')+j+struct.pack('<I4s',len(buf),b'BIN\0')+bytes(buf))
        print('%-28s %6d triangles, at most %d vertices a material'%(path,s.tris(),max(len(v[0]) for v in s.p.values())))
class Front:
    """a stretch of wall seen from its room: s to the right, d out into the room, z up"""
    def __init__(f,M,o,t,n): f.M,f.o,f.t,f.n=M,o,t,n
    def P(f,s,d,z): return (f.o[0]+f.t[0]*s+f.n[0]*d,f.o[1]+f.t[1]*s+f.n[1]*d,z)
    def V(f,s,d,z=0): return (f.t[0]*s+f.n[0]*d,f.t[1]*s+f.n[1]*d,z)
    def face(f,m,s0,s1,z0,z1,d): f.M.quad(m,[f.P(s0,d,z0),f.P(s1,d,z0),f.P(s1,d,z1),f.P(s0,d,z1)],f.V(0,1))
    def box(f,m,s0,s1,d0,d1,z0,z1,bottom=True,back=False):
        P=f.P; f.face(m,s0,s1,z0,z1,d1)
        f.M.quad(m,[P(s0,d0,z0),P(s0,d1,z0),P(s0,d1,z1),P(s0,d0,z1)],f.V(-1,0)); f.M.quad(m,[P(s1,d1,z0),P(s1,d0,z0),P(s1,d0,z1),P(s1,d1,z1)],f.V(1,0))
        f.M.quad(m,[P(s0,d1,z1),P(s1,d1,z1),P(s1,d0,z1),P(s0,d0,z1)],(0,0,1))
        if bottom: f.M.quad(m,[P(s0,d0,z0),P(s1,d0,z0),P(s1,d1,z0),P(s0,d1,z0)],(0,0,-1))
        if back: f.M.quad(m,[P(s1,d0,z0),P(s0,d0,z0),P(s0,d0,z1),P(s1,d0,z1)],f.V(0,-1))
    def opening(f,c,w,z0,z1,arch,D,glass,bars):
        """a window: reveal, pane, bars; arch: the top is half a circle over z1"""
        a,b=c-w/2,c+w/2; P=f.P; r=w/2; e=.03
        f.M.quad('Trim',[P(a,D,z0),P(a,e,z0),P(a,e,z1),P(a,D,z1)][::-1],f.V(1,0)); f.M.quad('Trim',[P(b,e,z0),P(b,D,z0),P(b,D,z1),P(b,e,z1)][::-1],f.V(-1,0))
        f.M.quad('Trim',[P(a,D,z0),P(b,D,z0),P(b,e,z0),P(a,e,z0)],(0,0,1)); f.face(glass,a,b,z0,z1,e)
        if arch:
            K=8; pts=[(c-r*math.cos(math.pi*i/K),z1+r*math.sin(math.pi*i/K)) for i in range(K+1)]
            for (x0,y0),(x1,y1) in zip(pts,pts[1:]):
                f.M.quad(glass,[P(c,e,z1),P(x1,e,y1),P(x0,e,y0)],f.V(0,1))
                nx,nz=c-(x0+x1)/2,z1-(y0+y1)/2; l=math.hypot(nx,nz); f.M.quad('Trim',[P(x0,e,y0),P(x1,e,y1),P(x1,D,y1),P(x0,D,y0)],f.V(nx/l,0,nz/l))
                f.M.quad('Stone',[P(x0,D,y0),P(x1,D,y1),P(x1,D,z1+r),P(x0,D,z1+r)],f.V(0,1))   # the wall over the curve
                o=1.16; q=lambda x,y:(c+(x-c)*o,z1+(y-z1)*o); (X0,Y0),(X1,Y1)=q(x0,y0),q(x1,y1); F=D+.07
                f.M.quad('Trim',[P(x0,F,y0),P(x1,F,y1),P(X1,F,Y1),P(X0,F,Y0)],f.V(0,1)); f.M.quad('Trim',[P(X0,F,Y0),P(X1,F,Y1),P(X1,D,Y1),P(X0,D,Y0)],f.V(-nx/l,0,-nz/l))
                f.M.quad('Trim',[P(x0,D,y0),P(x1,D,y1),P(x1,F,y1),P(x0,F,y0)],f.V(nx/l,0,nz/l))
            f.box('Trim',c-.13,c+.13,D,D+.14,z1+r-.04,z1+r+.34)
        else:
            f.box('Trim',a-.12,b+.12,D,D+.07,z1,z1+.13); f.box('Trim',a-.2,b+.2,D,D+.16,z1+.13,z1+.23)
        top=z1+(r if arch else 0)
        for i in range(1,bars[0]): x=a+w*i/bars[0]; f.box('Trim',x-.025,x+.025,e,e+.05,z0,z1+(math.sqrt(max(0,r*r-(x-c)**2)) if arch else 0),False)
        for i in range(1,bars[1]+(1 if arch else 0)): z=z0+(z1-z0)*i/bars[1]; f.box('Trim',a,b,e,e+.05,z-.025,z+.025,False)
        f.box('Trim',a-.12,a,D,D+.07,z0,z1,False); f.box('Trim',b,b+.12,D,D+.07,z0,z1,False); f.box('Trim',a-.2,b+.2,D,D+.14,z0-.16,z0)
        return a,b,z0,top
H=9.48   # the core's top
def lathe(M,m,cx,cy,prof,seg=12,flute=0):
    for (r0,z0),(r1,z1) in zip(prof,prof[1:]):
        dz,dr=z1-z0,r1-r0; l=math.hypot(dz,dr) or 1; nr,nz=dz/l,-dr/l
        for i in range(seg):
            a,b=2*math.pi*i/seg,2*math.pi*(i+1)/seg; ca,sa,cb,sb=math.cos(a),math.sin(a),math.cos(b),math.sin(b)
            c=[(cx+r0*ca,cy+r0*sa,z0),(cx+r0*cb,cy+r0*sb,z0),(cx+r1*cb,cy+r1*sb,z1),(cx+r1*ca,cy+r1*sa,z1)]
            M.quad(m,c,[(ca*nr,sa*nr,nz),(cb*nr,sb*nr,nz),(cb*nr,sb*nr,nz),(ca*nr,sa*nr,nz)],[(i/seg*1.2,-z0/T),((i+1)/seg*1.2,-z0/T),((i+1)/seg*1.2,-z1/T),(i/seg*1.2,-z1/T)])
rng=np.random.default_rng(11)
def front(M,o,t,n,L,door=False,lit=.35,clear=0,open_=True):
    """clear: no windows this near its ends (an archway stands there)"""
    f=Front(M,o,t,n); D=.2; nb=max(1,round(L/4.1)); w=L/nb
    if door and nb%2==0: nb+=1; w=L/nb
    for i in range(nb):
        s0,s1=i*w,(i+1)*w; c=(s0+s1)/2; holes=[]
        if w>2.7 and c-1>=clear and c+1<=L-clear:
            ww=min(1.5,w*.4); glass=lambda:'Lit' if rng.random()<lit else 'Glass'
            if door and i==nb//2:
                holes.append(f.opening(c,2.2,.05,3.4,True,D,'Lit',(2,3)))
                for x in(-.55,.55):   # the door's leaves
                    f.box('Door',c+x-.53,c+x+.53,.04,.1,.05,2.7,False)
                    for z in(.35,1.55): f.box('Door',c+x-.36,c+x+.36,.1,.13,z,z+.95)
                f.box('Trim',c-1.1,c+1.1,.04,.14,2.7,2.86)
            else: holes.append(f.opening(c,ww,1.25,3.35,True,D,glass(),(3,4)))
            holes.append(f.opening(c,ww*.86,5.9,7.35,False,D,glass(),(3,3)))
        z=0   # the wall round the openings, in rows
        for a,b,z0,z1 in holes:
            f.face('Stone',s0,s1,z,z0,D); f.face('Stone',s0,a,z0,z1,D); f.face('Stone',b,s1,z0,z1,D); z=z1
        f.face('Stone',s0,s1,z,8.45,D)
        for x in ([s0] if i else [])+[s0+.0]*0:   # pilasters between the bays
            f.box('Trim',x-.3,x+.3,D,D+.16,.95,8.45,False); f.box('Trim',x-.38,x+.38,D,D+.24,.95,1.2); f.box('Trim',x-.36,x+.36,D,D+.22,8.0,8.12); f.box('Trim',x-.4,x+.4,D,D+.28,8.27,8.45)
        k=max(2,round(w/.52))
        for j in range(k): x=s0+w*(j+.5)/k; f.box('Trim',x-.12,x+.12,D+.1,D+.24,8.78,8.98)
        if not open_: continue
        # the balustrade, on the core
        for x in [s0]+([s1] if i==nb-1 else []): a,b=max(0,x-.3),min(L,x+.3); f.box('Trim',a,b,-.62,D+.02,H,10.55,False,True); f.box('Trim',max(0,a-.06),min(L,b+.06),-.68,D+.08,10.55,10.7,True,True)
        k=max(1,int((w-.7)/.5))
        for j in range(k):
            x=s0+.35+(w-.7)*(j+.5)/k; q=f.P(x,-.22,0); lathe(M,'Trim',q[0],q[1],[(.07,9.66),(.13,9.86),(.05,10.18),(.08,10.36)],5)
    gap=[] if not door else [((nb//2+.5)*w-1.22,(nb//2+.5)*w+1.22)]   # the foot stops at the door
    ends=[0]+[x for g in gap for x in g]+[L]
    for a,b in zip(ends[::2],ends[1::2]): f.box('Trim',a,b,D,D+.12,0,.8,False); f.box('Trim',a,b,D,D+.17,.8,.95)
    f.box('Trim',0,L,D,D+.1,4.85,5.0); f.box('Trim',0,L,D,D+.15,5.0,5.15)
    f.box('Trim',0,L,D-.2,D+.1,8.45,8.98,False); f.box('Trim',0,L,D-.2,D+.34,8.98,9.16); f.box('Trim',0,L,D-.7,D+.42,9.16,H+.02,True,True)
    if open_: f.box('Trim',0,L,-.42,-.02,H,9.66,False,True); f.box('Trim',0,L,-.46,.02,10.36,10.5,True,True)
    for s in(0,L):   # what shows of it at a doorway
        f.M.quad('Stone',[f.P(s,0,0),f.P(s,D,0),f.P(s,D,8.45),f.P(s,0,8.45)] if s==0 else [f.P(s,D,0),f.P(s,0,0),f.P(s,0,8.45),f.P(s,D,8.45)],f.V(-1 if s==0 else 1,0))
def column(M,cx,cy,z0,z1,r):
    h=z1-z0
    def slab(e,a,b): Front(M,(cx-e,cy),(1,0),(0,-1)).box('Trim',0,2*e,-e,e,a,b,True,True)
    slab(r*1.42,z0,z0+.18); lathe(M,'Trim',cx,cy,[(r*1.36,z0+.18),(r*1.4,z0+.28),(r*1.3,z0+.38),(r*1.12,z0+.44),(r*1.2,z0+.54),(r*1.02,z0+.62)],16)
    lathe(M,'Trim',cx,cy,[(r,z0+.62),(r*.99,z0+h*.35),(r*.85,z1-1.2)],20)
    lathe(M,'Trim',cx,cy,[(r*.95,z1-1.2),(r*.95,z1-1.12),(r*.84,z1-1.1),(r*.9,z1-.6),(r*1.25,z1-.2)],16)
    for ring,(zz,hh,rr,num) in enumerate(((z1-1.08,.42,.9,8),(z1-.74,.46,.98,8))):   # two rings of leaves, curling out
        for i in range(num):
            a=2*math.pi*(i+ring*.5)/num; u=(math.cos(a),math.sin(a)); v=(-u[1],u[0]); q=lambda s,d,z:(cx+u[0]*d+v[0]*s,cy+u[1]*d+v[1]*s,z); R=r*rr
            for (w0,d0,y0),(w1,d1,y1) in zip(((.13,R,0),(.15,R+.05,hh*.6),(.09,R+.17,hh)),((.15,R+.05,hh*.6),(.09,R+.17,hh),(.05,R+.2,hh*.82))):
                n=(u[0]*.9,u[1]*.9,-.3 if y1>y0 else .4); M.quad('Trim',[q(w0,d0,zz+y0),q(-w0,d0,zz+y0),q(-w1,d1,zz+y1),q(w1,d1,zz+y1)][::-1],n); M.quad('Trim',[q(w0,d0,zz+y0),q(-w0,d0,zz+y0),q(-w1,d1,zz+y1),q(w1,d1,zz+y1)],tuple(-x for x in n))
    slab(r*1.4,z1-.2,z1)
def portico(M,x0,x1,yb,yf,ztop):
    """the roof the columns carry: beam, cornice and gable. yb the wall, yf the front (south of it)"""
    f=Front(M,(x0,yf),(1,0),(0,-1)); L=x1-x0; dep=yb-yf
    f.box('Trim',0,L,-dep,0,ztop,ztop+1.0,True); f.box('Stone',.5,L-.5,0,.06,ztop+.25,ztop+.85); f.box('Trim',-.15,L+.15,-dep,.15,ztop+1.0,ztop+1.15)
    k=int(L/.5)
    for j in range(k): s=L*(j+.5)/k; f.box('Trim',s-.12,s+.12,0,.22,ztop+1.15,ztop+1.35)
    f.box('Trim',-.35,L+.35,-dep,.38,ztop+1.35,ztop+1.55); z=ztop+1.55; g=L*.2; P=f.P; e=.35
    f.M.quad('Stone',[P(0,.0,z),P(L,.0,z),P(L/2,.0,z+g)],f.V(0,1))
    for (a,za,b,zb) in((-e,z,L/2,z+g+.1),(L/2,z+g+.1,L+e,z)):   # the two slopes: raking cornice and roof
        l=math.hypot(b-a,zb-za); nx,nz=-(zb-za)/l,(b-a)/l; th=.42
        q=lambda s,zz,d,o:P(s+nx*o,d,zz+nz*o)
        f.M.quad('Trim',[q(a,za,.38,0),q(b,zb,.38,0),q(b,zb,.38,th),q(a,za,.38,th)],f.V(0,1)); f.M.quad('Trim',[q(a,za,.0,0),q(b,zb,.0,0),q(b,zb,.38,0),q(a,za,.38,0)],f.V(-nx,0,-nz))
        f.M.quad('Trim',[q(a,za,.38,th),q(b,zb,.38,th),q(b,zb,-dep,th),q(a,za,-dep,th)],f.V(nx,0,nz))
    c=f.P(L/2,.0,z+g*.42)   # a plain round window in the gable
    for r0,r1,d0,d1,m in((0,.62,.03,.03,'Lit'),(.62,.8,.1,.1,'Trim')):
        for i in range(16):
            a,b=2*math.pi*i/16,2*math.pi*(i+1)/16; h=lambda r,a,d:f.P(L/2+r*math.cos(a),d,z+g*.42+r*math.sin(a))
            f.M.quad(m,[h(r0,a,d0),h(r1,a,d1),h(r1,b,d1),h(r0,b,d0)],f.V(0,1))
    for s,zz in((0,z),(L/2,z+g+.45),(L,z)):   # what stands on its corners
        f.box('Trim',s-.35,s+.35,-.35,.3,zz,zz+.55,False,True); q=f.P(s,-.02,0); lathe(M,'Trim',q[0],q[1],[(.12,zz+.55),(.3,zz+.8),(.34,zz+1.0),(.16,zz+1.25),(.2,zz+1.35),(.02,zz+1.75)],10)
def arch(M,o,t,n,L,th,spring,jamb,foot):
    """a wall th thick (from d 0 back to -th) over a gap L wide, with a round arch in it. foot: jambs down to the ground, else it
    stands on columns at both ends. Seen from both sides, no body"""
    a,b=jamb,L-jamb; c=L/2; rx=(b-a)/2; rz=min(rx,8.05-spring); K=16; pts=[(c-rx*math.cos(math.pi*i/K),spring+rz*math.sin(math.pi*i/K)) for i in range(K+1)]; top=8.45
    f=Front(M,o,t,n); g=Front(M,(o[0]+t[0]*L-n[0]*th,o[1]+t[1]*L-n[1]*th),(-t[0],-t[1]),(-n[0],-n[1]))
    for q in(f,g):
        q.face('Stone',0,a,0 if foot else spring,top,0); q.face('Stone',b,L,0 if foot else spring,top,0)
        for (x0,z0),(x1,z1) in zip(pts,pts[1:]):
            q.M.quad('Stone',[q.P(x0,0,z0),q.P(x1,0,z1),q.P(x1,0,top),q.P(x0,0,top)],q.V(0,1))
            for k0,k1,d in((1.0,1.09,.07),(1.09,1.17,.12)):   # the moulding round the arch
                P=[(c+(x-c)*k,spring+(z-spring)*k) for x,z,k in((x0,z0,k0),(x1,z1,k0),(x1,z1,k1),(x0,z0,k1))]; nx,nz=c-(x0+x1)/2,spring-(z0+z1)/2; l=math.hypot(nx,nz); nx/=l; nz/=l
                q.M.quad('Trim',[q.P(x,d,z) for x,z in P],q.V(0,1)); q.M.quad('Trim',[q.P(*P[0][:1],0,P[0][1]),q.P(P[1][0],0,P[1][1]),q.P(P[1][0],d,P[1][1]),q.P(P[0][0],d,P[0][1])],q.V(nx,0,nz)); q.M.quad('Trim',[q.P(P[3][0],0,P[3][1]),q.P(P[2][0],0,P[2][1]),q.P(P[2][0],d,P[2][1]),q.P(P[3][0],d,P[3][1])],q.V(-nx,0,-nz))
        q.box('Trim',c-.2,c+.2,0,.2,spring+rz-.08,min(top,spring+rz*1.17+.12))
        for u,v in((0,a),(b,L)):
            if foot: q.box('Trim',u,v,0,.1,0,.95,False); q.box('Trim',u,v,0,.1,spring-.3,spring)
        q.box('Trim',0,L,0,.1,8.45,8.98); q.box('Trim',0,L,0,.34,8.98,9.16); q.box('Trim',0,L,0,.42,9.16,9.5)
        k=max(2,round(L/.52))
        for j in range(k): x=L*(j+.5)/k; q.box('Trim',x-.12,x+.12,.1,.24,8.78,8.98)
    for (x0,z0),(x1,z1) in zip(pts,pts[1:]):   # under the arch
        nx,nz=c-(x0+x1)/2,spring-(z0+z1)/2; l=math.hypot(nx,nz); M.quad('Trim',[f.P(x0,0,z0),f.P(x1,0,z1),f.P(x1,-th,z1),f.P(x0,-th,z0)],f.V(nx/l,0,nz/l))
    for s,k in((a,1),(b,-1)):
        if foot: M.quad('Stone',[f.P(s,0,0),f.P(s,-th,0),f.P(s,-th,spring),f.P(s,0,spring)],f.V(k,0))
    if not foot:
        for u,v in((0,a),(b,L)): M.quad('Trim',[f.P(u,0,spring),f.P(v,0,spring),f.P(v,-th,spring),f.P(u,-th,spring)],(0,0,-1))
    if foot: f.box('Trim',0,L,-th,0,9.5,10.4,False,True); f.box('Trim',0,L,-th-.08,.08,10.4,10.58,True,True)
# ---- where the fronts go: every edge of the free ground that is not open to more of it
plan=json.load(open(sys.argv[1] if len(sys.argv)>1 else 'plan.json')); rooms=plan['rooms']; doors=plan['doors']; free=list(rooms.values())+doors
def runs(rect):
    a,b,c,d=rect
    for fixed,lo,hi,out,axis in((d,a,c,1,'x'),(b,a,c,-1,'x'),(c,b,d,1,'y'),(a,b,d,-1,'y')):
        cuts=[]
        for r in free:
            if r is rect: continue
            (p,q,u,v)=(r[1],r[3],r[0],r[2]) if axis=='x' else (r[0],r[2],r[1],r[3])
            if p-.03<=fixed+out*.05<=q+.03: cuts.append((max(lo,u),min(hi,v)))
        x=lo
        for u,v in sorted(k for k in cuts if k[1]>k[0])+[(hi,hi)]:
            if u-x>.3: yield axis,fixed,out,x,u
            x=max(x,v)
def frame(axis,fixed,out,lo,hi):   # origin, right as seen from the room, towards the room
    if axis=='x': return ((lo,fixed),(1,0),(0,-1)) if out>0 else ((hi,fixed),(-1,0),(0,1))
    return ((fixed,hi),(0,-1),(-1,0)) if out>0 else ((fixed,lo),(0,1),(1,0))
OPEN=('Great Court','Kitchen Court','Stable Court')   # the yards: no roof
WJ='c_tutorial_bug_zoo_wall_02_01'; PJ='c_tutorial_bug_zoo_wall_01'; names=[]; total=0; ARCADE=15.0; LOW=5.0; low=[]
sets=[(n,[r]) for n,r in rooms.items()]+[('Passages',doors)]
for n,rs in sets:
    M=Mesh()
    for r in rs:
        for e in runs(r):
            o,t,nn=frame(*e); front(M,o,t,nn,e[4]-e[3],door=(n=='Great Court' and e[0]=='x' and e[2]>0) or (n=='Great Hall' and e[0]=='x' and e[2]<0),lit=.4 if 'Great' in n else .25,clear=1.7 if n=='Passages' else 0,open_=n in OPEN)
    if n=='Great Court':
        y=r[3]-5.0; portico(M,-11.2,11.2,r[3],y-.75,8.3)
    A=Mesh()   # the arches, a model of their own
    if n=='Great Hall':   # an arcade down each side: six bays from wall to wall on five columns
        bay=(r[3]-r[1])/6
        for x in(-ARCADE,ARCADE):
            for i in range(6): arch(A,(x+.45,r[1]+i*bay),(0,1),(1,0),bay,.9,LOW,.5,False)
        low=[(x,r[1]+bay*i) for x in(-ARCADE,ARCADE) for i in range(1,6)]
    if n=='Passages':     # an archway at both ends of each
        for a,b,c,d in rs:
            along=any(e[0]=='x' for e in runs([q for q in free if tuple(q)==(a,b,c,d)][0]))
            for k in(0,1):
                if along: arch(A,((c-.5 if k else a+1.6),b),(0,1),(1,0),d-b,1.1,4.3,.42,True)
                else: arch(A,(a,(d-1.6 if k else b+.5)),(1,0),(0,-1),c-a,1.1,4.3,.42,True)
    k=n.lower().replace(' ','_'); M.save('models/%s.glb'%k,WJ,60); names.append(k); total+=M.tris()
    if A.p: k={'great_hall':'arcade'}.get(k,'archways'); A.save('models/%s.glb'%k,WJ,60); names.append(k); total+=A.tris()
# ---- the roofs (Yui: "cover the dungeon up with roofs, spare only the areas that are planned to have open sky")
# seen: a coffered ceiling a room and a plain top; the Great Hall's middle is higher, with windows, a vault and a slate gable.
# solid: the game's two boxes laid flat, and standing on the hall's arcades, all without a look of their own (kRoof)
CEIL=9.5
def beam(M,x0,y0,x1,y1,z0,z1,m='Trim'): Front(M,(x0,y0),(1,0),(0,-1)).box(m,0,x1-x0,-(y1-y0),0,z0,z1,True,True)
def ceiling(M,x0,y0,x1,y1,cell=4.2,drop=.42):
    M.quad('Stone',[(x0,y0,CEIL),(x1,y0,CEIL),(x1,y1,CEIL),(x0,y1,CEIL)],(0,0,-1)); w,d=x1-x0,y1-y0
    nx,ny=max(1,round(w/cell)),max(1,round(d/cell)); u,v=w/nx,d/ny
    for i in range(1,nx): x=x0+u*i; beam(M,x-.2,y0,x+.2,y1,CEIL-drop,CEIL)
    for j in range(1,ny): y=y0+v*j; beam(M,x0,y-.19,x1,y+.19,CEIL-drop+.012,CEIL)
    for i in range(nx):   # a frame and a boss in every field
        for j in range(ny):
            cx,cy=x0+u*(i+.5),y0+v*(j+.5); a,b=u/2-.42,v/2-.42
            if min(a,b)<.5: continue
            for q in((cx-a,cy-b,cx+a,cy-b+.14),(cx-a,cy+b-.14,cx+a,cy+b),(cx-a,cy-b+.14,cx-a+.14,cy+b-.14),(cx+a-.14,cy-b+.14,cx+a,cy+b-.14)): beam(M,*q,CEIL-.12,CEIL)
            lathe(M,'Trim',cx,cy,[(.02,CEIL-.3),(.16,CEIL-.24),(.2,CEIL-.12),(.42,CEIL-.06),(.46,CEIL)],10)
def top(M,x0,y0,x1,y1,z=10.2): beam(M,x0,y0,x1,y1,z-.3,z,'Slate')
def clerestory(M,o,t,n,L,bays,z0,z1,lit):
    """one side of a wall over the roofs: a round-headed window a bay between pilasters"""
    f=Front(M,o,t,n); w=L/bays; D=.2
    for i in range(bays):
        s0,s1=i*w,(i+1)*w; c=(s0+s1)/2; ww=min(2.4,w*.42); a,b,p,q=f.opening(c,ww,z0+1.0,z1-.75-ww/2,True,D,'Lit' if rng.random()<lit else 'Glass',(4,2))
        f.face('Stone',s0,s1,z0,p,D); f.face('Stone',s0,a,p,q,D); f.face('Stone',b,s1,p,q,D); f.face('Stone',s0,s1,q,z1,D)
        for x in ([s0] if i else []): f.box('Trim',x-.34,x+.34,D,D+.18,z0,z1-.3,False); f.box('Trim',x-.44,x+.44,D,D+.28,z1-.3,z1-.1)
    f.box('Trim',0,L,D-.2,D+.22,z0,z0+.3); f.box('Trim',0,L,D-.2,D+.34,z1-.1,z1+.12,True,True)
R0=Mesh(); HR=Mesh(); roofed=[(n,r) for n,r in rooms.items() if n not in OPEN and n!='Great Hall']+[('passage',r) for r in doors]
hall=rooms['Great Hall']; yards=[rooms[n] for n in OPEN]
def side(r,k):   # is this side of it (0 west, 1 south, 2 east, 3 north) on a yard?
    a,b,c,d=r
    for p,q,u,v in yards:
        if k in(0,2) and abs((a if k==0 else c)-(u if k==0 else p))<.05 and min(d,v)>max(b,q): return True
        if k in(1,3) and abs((b if k==1 else d)-(v if k==1 else q))<.05 and min(c,u)>max(a,p): return True
    return False
solid=[]   # kind, x, y, z of the piece's own corner
def cover1(lo,hi,size,lo_free,hi_free):
    """where pieces of this size start, to cover lo..hi without reaching over an end that is on a yard; None when they cannot"""
    lo-=.4*lo_free; hi+=.4*hi_free
    if hi-lo<size:
        if lo_free and hi_free: return [(lo+hi-size)/2]
        if lo_free: return [hi-size]
        return [lo] if hi_free else None
    n=math.ceil((hi-lo)/(size-.05)); return [lo+(hi-lo-size)*i/max(1,n-1) for i in range(n)]
def cover(r,base):
    free_=[not side(r,k) for k in range(4)]; best=None
    for kind,(sx,sy) in enumerate(((10.98,12.0),(12.0,10.98),(4.04,10.98),(10.98,4.04))):
        X=cover1(r[0],r[2],sx,free_[0],free_[2]); Y=cover1(r[1],r[3],sy,free_[1],free_[3])
        if X and Y and (best is None or len(X)*len(Y)<len(best)): best=[(kind,x,y,base) for x in X for y in Y]
    assert best,r; solid.extend(best); return len(best)
def joined(r,k):   # does more ground go on at this side?
    a,b,c,d=r
    return any(abs((a if k==0 else c)-(q[2] if k==0 else q[0]))<.05 and min(d,q[3])>max(b,q[1]) if k in(0,2) else abs((b if k==1 else d)-(q[3] if k==1 else q[1]))<.05 and min(c,q[2])>max(a,q[0]) for q in free)
R2=Mesh()
for n,(a,b,c,d) in roofed:
    r=(a,b,c,d); w=[0 if side(r,k) or (n=='passage' and joined(r,k)) else .6 for k in range(4)]; R=R0 if n in('Cafeteria','Training hall') else R2
    ceiling(R,a-.1,b-.1,c+.1,d+.1); top(R,a-w[0],b-w[1],c+w[2],d+w[3],10.15 if n=='passage' else 10.2)
    print(n,'roof:',cover((a,b,c,d),CEIL),'pieces')
a,b,c,d=hall; N=ARCADE+.45; Z1=15.0; bay=(d-b)/6
for x0,x1 in((a-.1,-N+.02),(N-.02,c+.1)): ceiling(HR,x0,b-.1,x1,d+.1); top(HR,x0-(.5 if x0<0 else 0),b-.6,x1+(.5 if x1>0 else 0),d+.6)
n_=cover((a,b,-N,d),CEIL)+cover((N,b,c,d),CEIL)
# the middle's walls: inside on the arcades' faces and over the end walls, outside over the other roofs
I=ARCADE-.45
for o,t,nn,L,k in(((-I-.2,b),(0,1),(1,0),d-b,6),((I+.2,d),(0,-1),(-1,0),d-b,6),((I+.2,b),(-1,0),(0,1),2*I+.4,5),((-I-.2,d),(1,0),(0,-1),2*I+.4,5)): clerestory(HR,o,t,nn,L,k,CEIL,13.0,.5)
for o,t,nn,L,k in(((-N,d+.6),(0,-1),(-1,0),d-b+1.2,6),((N,b-.6),(0,1),(1,0),d-b+1.2,6),((-N,b-.6),(1,0),(0,-1),2*N,5),((N,d+.6),(-1,0),(0,1),2*N,5)): clerestory(HR,o,t,nn,L,k,10.0,Z1,.6)
K=24; rise=3.7; spring=13.0; arc=lambda i,k=1.0:(-I*k*math.cos(math.pi*i/K),spring+rise*k*math.sin(math.pi*i/K)-(0 if k==1 else 0))
for i in range(K):   # the vault, with a rib at every bay
    (x0,z0),(x1,z1)=arc(i),arc(i+1); nn=lambda x,z:(-x/I**2,0,-(z-spring)/rise**2) ; u=lambda v:tuple(q/math.hypot(v[0],v[2]) for q in v)
    s0,s1=[I*1.05*math.pi*j/K/T for j in(i,i+1)]
    HR.quad('Stone',[(x0,b,z0),(x1,b,z1),(x1,d,z1),(x0,d,z0)],[u(nn(x0,z0)),u(nn(x1,z1)),u(nn(x1,z1)),u(nn(x0,z0))],[(s0,b/T),(s1,b/T),(s1,d/T),(s0,d/T)])
    for j in range(7):
        y0,y1=max(b,b+bay*j-.35),min(d,b+bay*j+.35); (p0,h0),(p1,h1)=arc(i,.97),arc(i+1,.97)
        HR.quad('Trim',[(p0,y0,h0),(p1,y0,h1),(p1,y1,h1),(p0,y1,h0)],u(nn((x0+x1)/2,(z0+z1)/2)))
        for y,k in((y0,-1),(y1,1)):
            if b<y<d: HR.quad('Trim',[(p0,y,h0),(p1,y,h1),(x1,y,z1),(x0,y,z0)],(0,k,0))
    for y,k in((b+.21,1),(d-.21,-1)):   # the end walls under it
        HR.quad('Stone',[(x0,y,spring),(x1,y,spring),(x1,y,z1),(x0,y,z0)],(0,k,0))
EV,RI=Z1+.1,Z1+4.6; e=N+.6; y0,y1=b-.9,d+.9
for k in(-1,1):   # the gable roof over it
    l=math.hypot(e,RI-EV); nn=(k*(RI-EV)/l,0,e/l); HR.quad('Slate',[(k*e,y0,EV),(0,y0,RI),(0,y1,RI),(k*e,y1,EV)],nn); HR.quad('Slate',[(k*e,y0,EV-.05),(0,y0,RI-.05),(0,y1,RI-.05),(k*e,y1,EV-.05)],tuple(-q for q in nn))
for y,k in((b-.85,-1),(d+.85,1)):
    f=Front(HR,(-e,y) if k<0 else (e,y),(-k,0),(0,k)); f.M.quad('Stone',[f.P(0,0,EV),f.P(2*e,0,EV),f.P(e,0,RI)],f.V(0,1))
    f.box('Trim',0,2*e,-.3,.25,EV-.12,EV+.18,True,True)
    for a_,za,b_,zb in((-.2,EV,e,RI+.1),(e,RI+.1,2*e+.2,EV)):
        l=math.hypot(b_-a_,zb-za); nx,nz=-(zb-za)/l,(b_-a_)/l; th=.4; q=lambda s_,z_,d_,o_:f.P(s_+nx*o_,d_,z_+nz*o_)
        f.M.quad('Trim',[q(a_,za,.3,-.2),q(b_,zb,.3,-.2),q(b_,zb,.3,th),q(a_,za,.3,th)],f.V(0,1)); f.M.quad('Trim',[q(a_,za,-.4,-.2),q(b_,zb,-.4,-.2),q(b_,zb,.3,-.2),q(a_,za,.3,-.2)],f.V(-nx,0,-nz)); f.M.quad('Trim',[q(a_,za,.3,th),q(b_,zb,.3,th),q(b_,zb,-.6,th),q(a_,za,-.6,th)],f.V(nx,0,nz))
# its solid parts: the flat boxes at the vault's crown, and boxes standing on the arcades and the end walls (they reach over the gable, unseen)
n_+=cover((-N,b,N,d),spring+rise)
for x in(-ARCADE,ARCADE):
    for i in range(4): solid.append((4,x+.5,b-.4+(d-b+.8-12)*i/3+12,CEIL))
for y in(b-.5,d+.5):
    for i in range(3): solid.append((5,-N+(2*N-12)*i/2,y+.5,CEIL))
print('Great Hall roof:',n_+14,'pieces; all:',len(solid))
R0.save('models/roofs_east.glb',WJ,60); R2.save('models/roofs.glb',WJ,60); names+=['roofs_east','roofs']; HR.save('models/hall_roof.glb',WJ,60); names.append('hall_roof'); total+=R0.tris()+R2.tris()+HR.tris()
print('all fronts:',total,'triangles')
# the solid core, plain; and the column with its plates (their box hangs 4.66 m down from the joint they have: the root)
def block(x0,y0,x1,y1,h): M=Mesh(); Front(M,(x0,y0),(1,0),(0,-1)).box('Stone',0,x1-x0,-(y1-y0),0,0,h,False,True); return M
block(-1,-12,0,0,10.98).save('models/wall.glb',WJ); block(-4.04,0,0,3.27,10.98).save('models/pillar.glb',PJ)
for k,j in(('slab',WJ),('beam',PJ)): M=Mesh(); M.quad('Trim',[(0,0,-1),(.02,0,-1),(0,.02,-1)],(0,0,1)); M.save('models/%s.glb'%k,j)   # a body and nothing to see
M=Mesh(); column(M,0,0,-4.66,8.3-4.66,.62); M.save('models/column.glb')
M=Mesh(); column(M,0,0,-4.66,LOW-4.66,.55); M.save('models/column_low.glb')
M=Mesh(); M.quad('Trim',[(0,0,-6),(.02,0,-6),(0,.02,-6)],(0,0,1)); M.save('models/plate.glb')
cols=[(x,33.0,0) for x in(-10.4,-6.4,-2.4,2.4,6.4,10.4)]+[(x,y,1) for x,y in low]
with open('src/palace.h','w') as h:
    h.write('/* Written by tools/gehenna_palace.py: the fronts\' names, and where the columns stand (1: a low one, of the arcades),\n * and the solid boxes of the roofs: which (0 to 5: ROOF in gehenna_dungeon.c), and the lowest corner of the ground it covers. */\nstatic const char* const kFront[] = {%s};\nstatic const float kColumn[][3] = {%s};\nstatic const float kRoof[][4] = {%s};\n/* the ground people walk on: rooms, then passages (x0 y0 x1 y1); the first OPEN_YARDS are open to the sky */\n#define OPEN_YARDS %d\nstatic const float kFree[][4] = {%s};\n'%(', '.join('"%s"'%n for n in names),', '.join('{%.2ff, %.2ff, %d}'%c for c in cols),', '.join('{%d, %.2ff, %.2ff, %.2ff}'%c for c in solid),len(OPEN),', '.join('{%.2ff, %.2ff, %.2ff, %.2ff}'%tuple(q) for q in yards+[r for n,r in rooms.items() if n not in OPEN]+doors)))
# ---- textures, 4 x 4 m
n=1024; rng=np.random.default_rng(4)
def noise(*oct):
    o=np.zeros((n,n))
    for k,a in oct:
        g=rng.random((k,k)); g=np.pad(g,((0,1),(0,1)),'wrap'); im=Image.fromarray((g*255).astype('u1')).resize((n+n//k,n+n//k),Image.BICUBIC); o+=a*(np.asarray(im,float)[:n,:n]/255-.5)
    return o
def normal(h,k):
    dx=(np.roll(h,-1,1)-np.roll(h,1,1))*k; dy=(np.roll(h,-1,0)-np.roll(h,1,0))*k; l=np.sqrt(dx*dx+dy*dy+1); return np.stack([(-dx/l)*.5+.5,(dy/l)*.5+.5,1/l*.5+.5],-1)
def save(a,p): Image.fromarray((np.clip(a,0,1)*255).astype('u1')).save('textures/'+p,optimize=True)
yy,xx=np.mgrid[0:n,0:n]; Hh=8; bh=n//Hh; row=yy//bh; W=n//4; sh=(row%2)*(W//2); bx=((xx+sh)%n)//W; e=np.minimum(np.minimum((xx+sh)%W,W-1-(xx+sh)%W),np.minimum(yy%bh,bh-1-yy%bh))
joint=np.clip(e/3.0,0,1); tone=rng.random((Hh,4))[row,bx]; grain=noise((6,.6),(24,.35),(96,.25),(512,.15)); streak=np.asarray(Image.fromarray((rng.random((8,128))*255).astype('u1')).resize((n,n),Image.BICUBIC),float)/255-.5
z=np.zeros((n,n)); lum=(.92+.05*(tone-.5)+.10*grain+.06*streak)*(.78+.22*joint)
save(lum[...,None]*np.array([.74,.70,.69]),'stone_albedo.png'); save(normal(joint+grain*.08,1.2),'stone_normal.png'); save(np.stack([z,.78+.1*grain,.75+.25*joint],-1),'stone_mra.png')
g=noise((6,.5),(48,.3),(256,.2)); save((.95+.10*g+.05*streak)[...,None]*np.array([.80,.76,.75]),'trim_albedo.png'); save(normal(g,.35),'trim_normal.png'); save(np.stack([z,.62+.1*g,z+1],-1),'trim_mra.png')
one=lambda c,p:Image.new('RGB',(64,64),c).save('textures/'+p); one((22,26,40),'glass_albedo.png'); one((0,40,255),'glass_mra.png'); one((62,34,28),'door_albedo.png'); one((52,55,66),'slate_albedo.png'); one((0,130,255),'door_mra.png'); one((128,128,255),'flat_normal.png')
