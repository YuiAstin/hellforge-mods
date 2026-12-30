"""only kRun, from the hold that is in the mod already (emit.py moves the hold: once)"""
import sys; sys.path.insert(0,'/home/claude/rk'); from run import *
s=Scene(); C,A=runpose(s,0,{})
names=['chest','neck','head','r_clavicle','r_shoulder','r_elbow','r_hand','l_clavicle','l_shoulder','l_elbow','l_hand']
q=lambda m:(lambda a:[a.x,a.y,a.z,a.w])(m.to_quaternion().normalized())
g=lambda x:('%.5f'%x).rstrip('0').rstrip('.'); f=lambda v:'{'+', '.join(g(x)+('f' if '.' in g(x) else '') for x in v)+'}'
p=M+'src/arms.h'; t=open(p).read(); a=t.index('static const float kRun['); a=t.index('\n',a)+1; z=t.index('};\n',a)
open(p,'w').write(t[:a]+''.join('    %s,\n'%f(q(A[n])) for n in names)+t[z:]); print('ok')
