import sys; sys.path.insert(0,'/home/claude/rk'); from grip import *
GRIP={'shift':(-.06,.08,0),'yaw':-45,'pitch':-5,'curl':(35,60,10,20),'polel':(-.1,.8,-1),'twist':-32,'protract':30,'drop':15}
rx=lambda d:Matrix.Rotation(math.radians(d),3,'X')
def legs(s,W0,ph):
    """world turns of the leg joints at phase ph"""
    o={}
    for side,p in (('l',ph),('r',ph+math.pi)):
        a=34+40*math.sin(p); k=14+84*max(0,math.cos(p))**1.2; o[side]=(a,a-k,a-k-38)
    return o
def runpose(s,ph,X,lean=-60,hip=-8):
    """(locals of the clip's joints, locals of the arms' joints) of the run"""
    L0=s.local(X); W0=s.world(L0); R0={b.name:b.matrix_local.to_3x3() for b in s.rig.data.bones}
    C={}; b=W0['boss']; C['boss']=W0[s.rig.data.bones['boss'].parent.name].inverted()@(Matrix.Translation(b.translation)@(rx(hip)@b.to_3x3()).to_4x4())
    def setw(n,R):
        L=s.local({**X,**C}); W=s.world(L); par=W[s.rig.data.bones[n].parent.name]; C[n]=Matrix.Translation(L[n].translation)@(par.to_3x3().inverted()@R).to_4x4()
    for side,(a,k,f) in legs(s,W0,ph).items():
        setw(side+'_thigh',rx(a)@R0[side+'_thigh']); setw(side+'_knee',rx(k)@R0[side+'_knee']); setw(side+'_foot',rx(f)@R0[side+'_foot'])
    setw('spine2',rx(lean*.72)@R0['spine2'])
    A={}
    # chest straight on the leaned hips, head up to look where she goes
    base=s.world(s.local(C)); st=s.world({n:(b.parent.matrix_local.inverted()@b.matrix_local if b.parent else b.matrix_local) for n,b in ((b.name,b) for b in s.rig.data.bones)})
    def seta(n,R):
        L=s.local({**C,**A}); W=s.world(L); par=W[s.rig.data.bones[n].parent.name]; A[n]=Matrix.Translation(L[n].translation)@(par.to_3x3().inverted()@R).to_4x4()
    for n,t in (('chest',lean-6),('neck',lean+18),('head',-14)): seta(n,rx(t)@R0[n])
    for c in ('l_clavicle','r_clavicle'): seta(c,rx(lean-6)@R0[c])
    W=s.world(s.local({**C,**A})); L=s.local({**C,**A})
    # the gun aimed behind her, the hand on it as the hold has it
    g=s.gunhold(); H=s.world(L0); G=H['attach_hand_r']@g; hand_in_gun=G.to_3x3().inverted()@H['r_hand'].to_3x3()
    d=Vector((-.02,-1,.62)).normalized(); r=Vector((d.y,-d.x,0)).normalized(); u=r.cross(d); GR=Matrix((r,d,u)).transposed()
    Rr=GR@hand_in_gun; S=W['r_shoulder'].translation; reach=(L['r_elbow'].translation.length+L['r_hand'].translation.length)*.985
    Xr,_,_=ik(W,L,s,'r',S+Vector((.42,-1,-.22)).normalized()*reach,Rr,Vector((.5,0,-1))); A.update(Xr)
    S=W['l_shoulder'].translation; dl=Vector((-.30,-1,.14)).normalized()
    F=frame(Vector((0,-1,0)),Vector((1,0,0))); D=frame(Vector((-.2,0,-1)),dl); Xl,_,_=ik(W,L,s,'l',S+dl*reach,D@F.inverted(),Vector((-.5,0,-1))); A.update(Xl)
    return C,A
if __name__=='__main__':
    s=Scene(); X,rr,rl,_=solve(s,**GRIP); n=0
    for v,(az,el) in enumerate(((90,8),(40,18),(150,10))):
        for k in range(4):
            C,A=runpose(s,k*math.pi/4,X); W=s.world(s.local({**{q:m for q,m in X.items() if 'finger' in q},**C,**A})); s.put(W)
            s.shot('/tmp/r%02d.png'%n,az,el,W['boss'].translation+Vector((0,0,.15)),2.3,(440,440)); n+=1
