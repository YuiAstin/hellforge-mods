import sys; sys.path.insert(0,'/home/claude/rk'); from pose import *
import itertools
def frame(across,fingers):
    y=fingers.normalized(); x=(across-across.dot(y)*y).normalized(); z=x.cross(y); return Matrix((x,y,z)).transposed()
def ik(W,L,s,side,wrist,Rh,pole):
    """arm of `side` with its hand's frame at (wrist,Rh); clavicle kept; elbow toward pole"""
    sh,el,ha=side+'_shoulder',side+'_elbow',side+'_hand'
    S=W[sh].translation; a=L[el].translation.length; b=L[ha].translation.length
    d=wrist-S; n=min(d.length,(a+b)*.998); u=d.normalized(); p=(pole-pole.dot(u)*u).normalized()
    al=(a*a-b*b+n*n)/(2*n); E=S+u*al+p*math.sqrt(max(0,a*a-al*al)); H=S+u*n
    def aim(R0,off,to):   # turn R0 so that its child's offset points along `to`
        c=(R0@off).normalized(); return c.rotation_difference(to.normalized()).to_matrix()@R0
    Rs=aim(W[sh].to_3x3().normalized(),L[el].translation,E-S)
    Re0=Rs@L[el].to_3x3(); Re=aim(Re0,L[ha].translation,H-E)
    # share the forearm's twist: turn the elbow frame about its own axis half way to the hand's
    X={}
    mk=lambda R,t:Matrix.Translation(t)@R.to_4x4()
    WS,WE,WH=mk(Rs,S),mk(Re,E),mk(Rh,H)
    P=W[side+'_clavicle']; X[sh]=P.inverted()@WS; X[el]=WS.inverted()@WE; X[ha]=WE.inverted()@WH
    return X,(wrist-S).length/(a+b),E
def solve(s,shift=(0,0,0),yaw=-35,pitch=0,roll=0,lift=.0,polel=(-.6,.2,-1),poler=(.8,-.4,-.6),curl=None,twist=0,lean=0,protract=0,drop=0):
    L=s.local(); W=s.world(L); g=s.gunhold(); G=W['attach_hand_r']@g; hand0=W['r_hand'].copy(); C={}
    if twist or lean:
        R=(Matrix.Rotation(math.radians(twist),3,'Z')@Matrix.Rotation(math.radians(lean),3,'X')); c=W['chest']; n=W['head'].to_3x3()
        C['chest']=W['spine2'].inverted()@(Matrix.Translation(c.translation)@(R@c.to_3x3()).to_4x4())
        L=s.local(C); W2=s.world(L); C['head']=W2['neck'].inverted()@(Matrix.Translation(W2['head'].translation)@(n).to_4x4()); L=s.local(C); W=s.world(L)
    if protract or drop:
        c=W['r_clavicle']; R=Matrix.Rotation(math.radians(protract),3,'Z')@Matrix.Rotation(math.radians(drop),3,'Y')
        C['r_clavicle']=W['chest'].inverted()@(Matrix.Translation(c.translation)@(R@c.to_3x3()).to_4x4()); L=s.local(C); W=s.world(L)
    sh=Vector(shift); G2=Matrix.Translation(sh)@G
    Rr=hand0.to_3x3(); XR,rr,er=ik(W,L,s,'r',hand0.translation+sh,Rr,Vector(poler))
    # the left hand's own frame, from its joints
    k=lambda n:(W['l_hand'].inverted()@W[n]).translation
    F=frame(Vector((0,-1,0)),Vector((1,0,0)))   # fingers +x, thumb side -y, palm -z
    y,p,r=(math.radians(v) for v in (yaw,pitch,roll))
    D=Matrix.Rotation(y,3,'Z')@Matrix.Rotation(p,3,'X')@Matrix.Rotation(r,3,'Y')   # columns: across, fingers, back of the hand
    Rl=D@F.inverted()
    bar=G2@Vector((0,-.057,.327))
    palm=Vector((.078,.036,-.020-lift))     # under the knuckles
    wrist=bar-Rl@palm
    XL,rl,elb=ik(W,L,s,'l',wrist,Rl,Vector(polel))
    X={**C,**XR,**XL}
    if curl:
        hy=Vector((0,1,0))
        for f in ('index','middle','ring','pinky','thumb'):
            R=Matrix.Identity(3)
            for j in (1,2):
                n='l_%s_finger%d'%(f,j); c=(curl[2] if f=='thumb' else curl[0]) if j==1 else (curl[3] if f=='thumb' else curl[1])
                ax=R.inverted()@hy; q=Matrix.Rotation(math.radians(c),3,ax)@L[n].to_3x3(); X[n]=Matrix.Translation(L[n].translation)@q.to_4x4(); R=R@q
    return X,rr,rl,G2
if __name__=='__main__':
    s=Scene(); s.axis='X'
    L=s.local(); W=s.world(L)
    print('fingers local',[(n,[round(v,3) for v in (W['l_hand'].inverted()@W[n]).translation]) for n in W if n.startswith('l_') and ('finger' in n) or n=='attach_hand_l'])
    if sys.argv[1]=='search':
        out=[]
        for tw in (-15,-20,-25,-30,-35):
            for dx in (-.08,-.06,-.04,-.02):
                for dy in np.arange(0,.12,.02):
                    for dz in (-.03,-.01,.01,.03):
                        X,rr,rl,g=solve(s,(dx,dy,dz),yaw=-45,polel=(-.2,.6,-1),twist=tw,protract=30,drop=15)
                        if rr<.975 and rl<.96: out.append((round(2*dy-1.5*dz-.004*tw-1.0*abs(dx+.05),4),tw,dx,round(float(dy),2),dz,round(rr,3),round(rl,3)))
        out.sort(reverse=True); print(len(out)); [print(o) for o in out[:10]]; sys.exit()
    import ast
    A=ast.literal_eval(sys.argv[1]); X,rr,rl,_=solve(s,**A); print('reach',rr,rl); W=s.world(s.local(X)); s.put(W); c=W['chest'].translation; h=s.gw@Vector((0,-.057,.3))
    for i,(az,el) in enumerate(((0,5),(45,20),(-50,20),(90,5),(20,65))): s.shot('/tmp/i%d.png'%i,az,el,c,1.0)
    for i,(az,el) in enumerate(((0,10),(60,25),(-60,25),(180,30))): s.shot('/tmp/j%d.png'%i,az,el,h,.36)
