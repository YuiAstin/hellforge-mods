import re,json
p='/home/claude/wt-hina/mods/hina-boss/animations/hina.json'; raw=open(p).read(); L=raw.splitlines(True)
head=''.join(l for l in L if l.lstrip().startswith('//')); j=json.loads(''.join(l for l in L if not l.lstrip().startswith('//')))
c=j['clips']['run']; T=.32; N=12
assert c['length']==T
for n,k in c['keys'].items():
    r=k['rotation']
    if len(r)==1: continue
    cyc=r[:-1]; out=[]; prev=None
    for i in range(N):
        for q in cyc:
            t=q[0] if q[0]>.0015 else 0.0; v=q[1:]
            if prev and sum(a*b for a,b in zip(prev,v))<0: v=[-x for x in v]
            out.append([round(max(.001,i*T+t),4)]+v); prev=v
    k['rotation']=out
c['length']=round(N*T,3); j['layers'][0]['states']['run'].pop('loop')
head=head.replace('// `run` is the legs','// `run` (one long clip: a loop would show the rest pose, a clip\'s time 0, at each turn) is the legs').replace('Both are written by tools/hina_poses.','Both are written by tools/hina_poses.')
def dump(o,ind=0):
    if isinstance(o,dict) and ind<4: return '{\n'+',\n'.join(' '*(2*ind+2)+json.dumps(k)+': '+dump(v,ind+1) for k,v in o.items())+'\n'+' '*(2*ind)+'}'
    return json.dumps(o)
open(p,'w').write(head+dump(j)+'\n'); print(c['length'],len(c['keys']['l_thigh']['rotation']),j['layers'][0]['states'])
