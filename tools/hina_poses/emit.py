import sys; sys.path.insert(0,'/home/claude/rk'); from run import *
s=Scene(); X,rr,rl,_=solve(s,**GRIP); L=s.local(X)
names=['chest','neck','head','r_clavicle','r_shoulder','r_elbow','r_hand','l_clavicle','l_shoulder','l_elbow','l_hand']
q=lambda m:(lambda a:[a.x,a.y,a.z,a.w])(m.to_quaternion().normalized())
f=lambda v:'{'+', '.join(('%.5f'%x).rstrip('0').rstrip('.')+('f' if '.' in ('%.5f'%x).rstrip('0').rstrip('.') else '') for x in v)+'}'
p=M+'src/arms.h'; t=open(p).read()
par={'chest':-1,'neck':0,'head':1,'r_clavicle':0,'r_shoulder':3,'r_elbow':4,'r_hand':5,'l_clavicle':0,'l_shoulder':7,'l_elbow':8,'l_hand':9}
rows=''.join('    {"%s", %d, %s, %s},\n'%(n,par[n],f(s.J[n][0]),f(q(L[n]))) for n in names)
a=t.index('static const Joint kJoint[JOINTS] = {\n')+len('static const Joint kJoint[JOINTS] = {\n'); z=t.index('};',a); t=t[:a]+rows+t[z:]
C,A=runpose(s,0,X)
if 'kRun[' in t:
    a=t.index('static const float kRun['); t=t[:a]+t[t.index('};\n',a)+3:]
run='static const float kRun[JOINTS][4] = {   /* her dodge: the same joints, arms swept back, the gun aimed behind her */\n'+''.join('    %s,\n'%f(q(A[n])) for n in names)+'};\n'
t=t.replace('static const Joint kAttach',run+'static const Joint kAttach',1); open(p,'w').write(t)
# the clip and the left hand's fingers
p=M+'animations/hina.json'; raw=open(p).read(); head=''.join(l for l in raw.splitlines(True) if l.lstrip().startswith('//')); j=rest()
r5=lambda v:[round(x,5) for x in v]
for n,m in X.items():
    if 'finger' in n and n in j['rest']: j['rest'][n]['rotation']=r5(q(m))
LEN=.32; N=8; keys={}
prev={}
for i in range(N+1):
    C,_=runpose(s,2*math.pi*i/N,X); at=max(.001,LEN*i/N)
    for n,m in C.items():
        v=q(m)
        if n in prev and sum(a*b for a,b in zip(prev[n],v))<0: v=[-x for x in v]
        prev[n]=v; keys.setdefault(n,{'rotation':[]})['rotation'].append([round(at,4)]+r5(v))
for n in keys: assert n in j['bones'],n
for n in ('boss','spine2'): keys[n]['rotation']=keys[n]['rotation'][:1]
j['clips']['run']={'length':LEN,'keys':keys}
S=j['layers'][0]['states']; S['idle']['on']['yui_run']=['run',0.06]; S['hop']['on']['yui_run']=['run',0.06]; S['run']={'clip':'run','loop':True,'on':{'yui_stop':['idle',0.15]}}
def dump(o,ind=0):
    if isinstance(o,dict) and ind<4: return '{\n'+',\n'.join(' '*(2*ind+2)+json.dumps(k)+': '+dump(v,ind+1) for k,v in o.items())+'\n'+' '*(2*ind)+'}'
    return json.dumps(o)
if 'yui_run' not in head: head+='// `run` is the legs and the lean of her dodge (yui_run, yui_stop); her arms in it are kRun of src/arms.h. Both are written by tools/hina_poses.\n'
open(p,'w').write(head+dump(j)+'\n'); print('ok',rr,rl)
