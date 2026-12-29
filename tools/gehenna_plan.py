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
S=sorted(set((round(p[0],2),round(p[1],2),p[2],p[3]) for p in S))
HX,HY=4.75,2.75
def hits(cx,cy,hx,hy):   # reaches into free ground
    e=.06
    return any(cx-hx+e<c and cx+hx-e>a and cy-hy+e<d and cy+hy-e>b for a,b,c,d in free)
C={}
for x,y,ox,oy in S:
    for hx,hy,r in((HX,HY,0),(HY,HX,90)):
        for k in range(-20,21):
            t=k/20
            cx,cy=(x+t*hx,y-oy*.3+oy*(hy+.05)) if oy else (x-ox*.3+ox*(hx+.05),y+t*hy)
            cx,cy=round(cx,2),round(cy,2)
            if (cx,cy,r) not in C and not hits(cx,cy,hx,hy): C[(cx,cy,r)]=None
import collections
grid=collections.defaultdict(list)
for i,p in enumerate(S): grid[(int(p[0]//10),int(p[1]//10))].append(i)
def cover(c):
    hx,hy=(HX,HY) if c[2]==0 else (HY,HX); out=set()
    for gx in range(int((c[0]-hx)//10),int((c[0]+hx)//10)+1):
        for gy in range(int((c[1]-hy)//10),int((c[1]+hy)//10)+1):
            for i in grid[(gx,gy)]:
                if abs(S[i][0]-c[0])<=hx+.01 and abs(S[i][1]-c[1])<=hy+.01: out.add(i)
    return out
for c in C: C[c]=cover(c)
left=set(range(len(S))); W=[]
while left:
    c=max(C,key=lambda c:(len(C[c]&left),-abs(c[0])-abs(c[1]))); g=C[c]&left
    if not g: break
    W.append(c); left-=g
print(len(S),'samples',len(C),'candidates',len(W),'cabins; not covered:',[S[i] for i in left][:20],len(left))
# free ground still joined: flood from the middle on a 0.5 m grid with a 0.6 m body
def solid(x,y): return any(abs(x-c[0])<(HX if c[2]==0 else HY)+.6 and abs(y-c[1])<(HY if c[2]==0 else HX)+.6 for c in W)
seen={(0,0)}; q=[(0,0)]; out=False
while q:
    i,j=q.pop()
    for a,b in((i+1,j),(i-1,j),(i,j+1),(i,j-1)):
        if (a,b) in seen: continue
        if abs(a)>180 or not -80<b<290: out=True; continue
        if solid(a*.5,b*.5): continue
        seen.add((a,b)); q.append((a,b))
print('gets out of the walls:',out,'; rooms reached:',{n:((round((a+c))),(round((b+d)))) in seen for n,(a,b,c,d) in rooms.items()})
im=Image.new('RGB',(1180,1240),'white'); D=ImageDraw.Draw(im); K=7.6
P=lambda x,y:(590+x*K,(127-y)*K+10)
for a,b,c,d in free: D.rectangle([*P(a,d),*P(c,b)],fill='#EAF3DE')
for x,y,r in W:
    hx,hy=(HX,HY) if r==0 else (HY,HX); D.rectangle([*P(x-hx,y+hy),*P(x+hx,y-hy)],fill='#8FB1DD',outline='#23456F',width=2)
for n,(a,b,c,d) in rooms.items(): D.text(P((a+c)/2-6,(b+d)/2),n+' %.0fx%.0f'%(c-a,d-b),fill='black')
im.save('/tmp/walls.png')
import json; json.dump({'walls':W,'rooms':rooms,'doors':doors},open('plan.json','w'))
print({n:[round(v,1) for v in r] for n,r in rooms.items()})
# cuts: cabins that line up and touch, as one box each; a second layer round the Great Hall
def rect(c):
    hx,hy=(HX,HY) if c[2]==0 else (HY,HX); return [c[0]-hx,c[1]-hy,c[0]+hx,c[1]+hy]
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
h=rooms['Great Hall']
up=[c for c in W if (lambda r: r[0]<h[2]+.6 and r[2]>h[0]-.6 and r[1]<h[3]+.6 and r[3]>h[1]-.6)(rect(c))]
print(len(B),'cuts;',len(up),'more cabins on top round the hall')
with open('walls.h','w') as f:
    f.write('/* Written by tools/gehenna_plan.py from floor plan v2: every wall piece (its middle, 1: turned 90 degrees, 1: on top of\n * another) and the boxes no enemy path goes through (middle, wide, deep). Metres; the drop is 0, 0; north is +y. */\n')
    f.write('typedef struct Piece { float x, y; uint8_t turned, up; } Piece;\nstatic const Piece kPiece[] = {\n')
    rows=['{%.2ff, %.2ff, %d, 0}'%(c[0],c[1],c[2]//90) for c in sorted(W,key=lambda c:c[0]**2+c[1]**2)]+['{%.2ff, %.2ff, %d, 1}'%(c[0],c[1],c[2]//90) for c in up]
    for i in range(0,len(rows),5): f.write('    '+', '.join(rows[i:i+5])+',\n')
    f.write('};\nstatic const float kCut[][4] = {\n')
    rows=['{%.2ff, %.2ff, %.2ff, %.2ff}'%((a+c)/2,(b+d)/2,c-a,d-b) for a,b,c,d in B]
    for i in range(0,len(rows),4): f.write('    '+', '.join(rows[i:i+4])+',\n')
    f.write('};\n')
