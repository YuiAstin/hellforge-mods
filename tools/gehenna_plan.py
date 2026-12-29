import math
from PIL import Image,ImageDraw
CX,CY=230,414   # plan units (3 to the metre); the circle in the Great Court is the map's middle, north up
def R(x,y,w,h): return ((x-CX)/3,(CY-y-h)/3,(x+w-CX)/3,(CY-y)/3)
rooms={'Great Court':R(150,300,160,176),'Kitchen Court':R(330,290,100,110),'Cafeteria':R(330,165,100,85),'Training hall':R(330,50,100,85),
'Saloon':R(165,50,130,75),'Great Hall':R(150,145,160,120),'Long Library':R(30,150,60,162),'Stable Court':R(30,330,100,110)}
doors=[R(310,345,20,26),R(400,250,28,40),R(400,135,28,30),R(295,101,35,24),R(215,125,30,20),R(90,155,60,26),R(45,312,30,18),R(130,372,20,26)]
free=list(rooms.values())+doors
E=.02
def isfree(x,y): return any(a-E<=x<=c+E and b-E<=y<=d+E for a,b,c,d in free)
# wall samples: just outside the free ground, all along its edge
S=[]
for a,b,c,d in free:
    n=int((c-a)/.25)
    for i in range(n+1):
        x=a+(c-a)*i/n
        for y,o in((b,-1),(d,1)):
            if not isfree(x,y+o*.3): S.append((x,y+o*.3,0,o))
    n=int((d-b)/.25)
    for i in range(n+1):
        y=b+(d-b)*i/n
        for x,o in((a,-1),(c,1)):
            if not isfree(x+o*.3,y): S.append((x+o*.3,y,o,0))
for a,b,c,d in free:   # and outside every corner, where two walls would only touch
    for x,ox in((a,-1),(c,1)):
        for y,oy in((b,-1),(d,1)):
            if not isfree(x+ox*.3,y+oy*.3) and not isfree(x+ox*.3,y) and not isfree(x,y+oy*.3): S.append((x+ox*.3,y+oy*.3,ox,0)); S.append((x+ox*.3,y+oy*.3,0,oy))
S=sorted(set((round(p[0],2),round(p[1],2),p[2],p[3]) for p in S))
SIZE=((6,.5),(2.02,1.635))   # half of a wall (12 x 1 m) and of a pillar (4.04 x 3.27 m)
def half(c): a,b=SIZE[c[3]]; return (a,b) if c[2]==0 else (b,a)
def hits(cx,cy,hx,hy):   # reaches into free ground
    e=.06
    return any(cx-hx+e<c and cx+hx-e>a and cy-hy+e<d and cy+hy-e>b for a,b,c,d in free)
C={}
for x,y,ox,oy in S:
    for kind,(a,b) in enumerate(SIZE):
        for hx,hy,r in((a,b,0),(b,a,90)):
            for k in range(-20,21):
                t=k/20
                cx,cy=(x+t*hx,y-oy*.3+oy*(hy+.03)) if oy else (x-ox*.3+ox*(hx+.03),y+t*hy)
                c=(round(cx,2),round(cy,2),r,kind)
                if c not in C and not hits(c[0],c[1],hx,hy): C[c]=None
import collections
grid=collections.defaultdict(list)
for i,p in enumerate(S): grid[(int(p[0]//10),int(p[1]//10))].append(i)
SLACK=.2   # pieces reach past each other by this much, or a slit is left between them; where a doorway stops one, a second pass goes without
def cover(c,slack=0):
    hx,hy=half(c); out=set(); hx,hy=(hx-slack,hy) if hx>hy else (hx,hy-slack)
    for gx in range(int((c[0]-hx)//10),int((c[0]+hx)//10)+1):
        for gy in range(int((c[1]-hy)//10),int((c[1]+hy)//10)+1):
            for i in grid[(gx,gy)]:
                if abs(S[i][0]-c[0])<=hx+.01 and abs(S[i][1]-c[1])<=hy+.01: out.add(i)
    return out
left=set(range(len(S))); W=[]
for slack in (SLACK,0):
    for c in C: C[c]=cover(c,slack)
    if slack==0:
        for c in W: left-=C[c]
    while left:
        c=max(C,key=lambda c:(len(C[c]&left),-c[3],-abs(c[0])-abs(c[1]))); g=C[c]&left
        if len(g)<(3 if slack else 1): break
        W.append(c); left-=g
print(len(S),'samples',len(C),'candidates',len(W),'cabins; not covered:',[S[i] for i in left][:20],len(left))
# free ground still joined: flood from the middle on a 0.5 m grid with a 0.6 m body
def solid(x,y): return any(abs(x-c[0])<half(c)[0]+.6 and abs(y-c[1])<half(c)[1]+.6 for c in W)
seen={(0,0)}; q=[(0,0)]; out=False
while q:
    i,j=q.pop()
    for a,b in((i+1,j),(i-1,j),(i,j+1),(i,j-1)):
        if (a,b) in seen: continue
        if abs(a)>180 or not -80<b<290: out=True; continue
        if solid(a*.5,b*.5): continue
        seen.add((a,b)); q.append((a,b))
print('gets out of the walls:',out,'; rooms reached:',{n:((round((a+c))),(round((b+d)))) in seen for n,(a,b,c,d) in rooms.items()})
# nothing of 0.1 m gets out: while something does, the tightest place on its way gets another piece
from collections import deque
G=.1; NX,NY=1800,1900
def grid_of(W):
    g=bytearray(NX*NY)
    for c in W:
        hx,hy=half(c)
        for j in range(max(0,int((c[1]-hy+45)/G+.5)),min(NY,int((c[1]+hy+45)/G+.5))):
            i0=max(0,int((c[0]-hx+90)/G+.5)); i1=min(NX,int((c[0]+hx+90)/G+.5)); g[j*NX+i0:j*NX+i1]=b'\1'*(i1-i0)
    return g
def way_out(g):
    s0=450*NX+900; prev={s0:-1}; q=deque([s0])
    while q:
        k=q.popleft(); x,y=k%NX,k//NX
        if x in(0,NX-1) or y in(0,NY-1):
            p=[]
            while k>=0: p.append(k); k=prev[k]
            return p
        for m in(k+1,k-1,k+NX,k-NX):
            if m not in prev and not g[m]: prev[m]=k; q.append(m)
def room(g,k,most=40):   # how far to the nearest wall
    x,y=k%NX,k//NX
    for r in range(1,most):
        for d in range(-r,r+1):
            for u,v in((x+d,y+r),(x+d,y-r),(x+r,y+d),(x-r,y+d)):
                if 0<=u<NX and 0<=v<NY and g[v*NX+u]: return r
    return most
for turn in range(12):
    g=grid_of(W); p=way_out(g)
    if not p: print('nothing gets out'); break
    near=lambda x,y:any(a-1.6<x<c+1.6 and b-1.6<y<d+1.6 for a,b,c,d in free)
    p=[k for k in p if not isfree(k%NX*G-90,k//NX*G-45) and near(k%NX*G-90,k//NX*G-45)]   # on the wall line, not in a nook outside
    t=min(p,key=lambda k:room(g,k)); x,y=t%NX*G-90,t//NX*G-45
    best=max((c for c in C if abs(c[0]-x)<half(c)[0]-.15 and abs(c[1]-y)<half(c)[1]-.15),key=lambda c:min(half(c)[0]-abs(c[0]-x),half(c)[1]-abs(c[1]-y)),default=None)
    print('a leak at %.1f %.1f, closed with'%(x,y),best)
    if best is None: break
    W.append(best)
im=Image.new('RGB',(1180,1240),'white'); D=ImageDraw.Draw(im); K=7.6
P=lambda x,y:(590+x*K,(127-y)*K+10)
for a,b,c,d in free: D.rectangle([*P(a,d),*P(c,b)],fill='#EAF3DE')
for c in W:
    x,y=c[:2]; hx,hy=half(c); D.rectangle([*P(x-hx,y+hy),*P(x+hx,y-hy)],fill='#8FB1DD',outline='#23456F',width=2)
for n,(a,b,c,d) in rooms.items(): D.text(P((a+c)/2-6,(b+d)/2),n+' %.0fx%.0f'%(c-a,d-b),fill='black')
im.save('/tmp/walls.png')
import json; json.dump({'walls':W,'rooms':rooms,'doors':doors},open('plan.json','w'))
print({n:[round(v,1) for v in r] for n,r in rooms.items()})
# cuts: cabins that line up and touch, as one box each; a second layer round the Great Hall
def rect(c):
    hx,hy=half(c); return [c[0]-hx,c[1]-hy,c[0]+hx,c[1]+hy]
B=[rect(c) for c in W]; again=True
while again:
    again=False
    for i in range(len(B)):
        for j in range(i+1,len(B)):
            a,b=B[i],B[j]
            for p,q in((0,1),(1,0)):
                if abs(a[p]-b[p])<.12 and abs(a[p+2]-b[p+2])<.12 and a[q]<=b[q+2]+.6 and b[q]<=a[q+2]+.6:
                    m=[min(a[0],b[0]),min(a[1],b[1]),max(a[2],b[2]),max(a[3],b[3])]
                    cx,cy,hx,hy=(m[0]+m[2])/2,(m[1]+m[3])/2,(m[2]-m[0])/2,(m[3]-m[1])/2
                    if not hits(cx,cy,hx-.15,hy-.15): B[i]=m; del B[j]; again=True
                    break
            if again: break
        if again: break
print(len(B),'cuts;',sum(c[3]==0 for c in W),'walls,',sum(c[3] for c in W),'pillars')
# where a piece's own origin goes, so its box is at its place; pieces that overlap in one line stand a little apart, or their faces flicker
CEN=((-.5,-6),(-2.02,1.635))
out=[]
for i,c in enumerate(sorted(W,key=lambda c:c[0]**2+c[1]**2)):
    turn=c[2]==0 if c[3]==0 else c[2]==90   # the wall's box is long in y, the pillar's in x
    x,y=CEN[c[3]]; ox,oy=(-y,x) if turn else (x,y); k=.012*(i%3)
    out.append('{%.3ff, %.3ff, %d, %d}'%(c[0]-ox+(k if c[2] else 0),c[1]-oy+(0 if c[2] else k),turn,c[3]))
with open('walls.h','w') as f:
    f.write('/* Written by tools/gehenna_plan.py from floor plan v2: every piece (where its origin goes, 1: turned 90 degrees, 0: a wall of\n * 12 x 1 x 11 m, 1: a pillar of 4 x 3.3 x 11.5 m) and the boxes no enemy path goes through (middle, wide, deep). Metres; the drop\n * is 0, 0; north is +y. */\n')
    f.write('typedef struct Piece { float x, y; uint8_t turned, pillar; } Piece;\nstatic const Piece kPiece[] = {\n')
    for i in range(0,len(out),5): f.write('    '+', '.join(out[i:i+5])+',\n')
    f.write('};\nstatic const float kCut[][4] = {\n')
    rows=['{%.2ff, %.2ff, %.2ff, %.2ff}'%((a+c)/2,(b+d)/2,c-a,d-b) for a,b,c,d in B]
    for i in range(0,len(rows),4): f.write('    '+', '.join(rows[i:i+4])+',\n')
    f.write('};\n')
