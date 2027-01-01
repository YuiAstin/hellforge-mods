"""Hina's boss bar: the frames and fillings (made by an image model, the frames on flat green) cut out and sized for the screen.
  python3 hina_bar.py <folder with frame_a|b|c.png, fill_health|shield.png> <mods/hina-boss/bar> [a|b|c]
Writes frame.rgba, health.rgba, shield.rgba: u32 width, u32 height, four floats (the opening's box in the picture, 0 to 1), then RGBA8 rows.
A frame is drawn smaller than a stretched one would be and its plain rails are lengthened, so that its ends keep their shape."""
import sys, os, struct
import numpy as np
from PIL import Image
PX=2                 # picture pixels for a unit of the screen (1/1080 of its height)
WIDE,HIGH=640,22     # the opening, units
# the columns of the source that may be stretched (plain rail): one stretch, or one each side of a centre piece
RAIL={'a':[(330,1010)],'b':[(350,1000)],'c':[(260,475),(870,1085)]}
def cut(im):
    a=np.asarray(im.convert('RGB')).astype(float)/255; r,g,b=a[...,0],a[...,1],a[...,2]
    spill=g-np.maximum(r,b); alpha=1-np.clip((spill-.06)/.80,0,1); alpha[alpha<.03]=0
    col=a.copy(); col[...,1]=np.minimum(g,np.maximum(r,b))          # no green left in the edges
    col=np.where(alpha[...,None]>.02,np.clip(col/np.maximum(alpha,.25)[...,None],0,1),0)
    return np.dstack([col,alpha])
def size(a,w,h):     # premultiplied, so that edges do not darken or glow
    p=a.copy(); p[...,:3]*=p[...,3:]; c=[np.asarray(Image.fromarray(p[...,i].astype('float32')).resize((w,h),Image.LANCZOS)) for i in range(4)]
    p=np.clip(np.dstack(c),0,1); al=np.maximum(p[...,3:],1e-4); return np.dstack([np.clip(p[...,:3]/al,0,1)*(p[...,3:]>.004),p[...,3]])
def put(path,a,box):
    h,w=a.shape[:2]; open(path,'wb').write(struct.pack('<2I4f',w,h,*box)+(a*255).round().astype('u1').tobytes()); print(os.path.basename(path),w,h,['%.4f'%v for v in box])
def opening(al):     # the box of the hole: from its middle out
    h,w=al.shape; mid=w//4; rows=np.nonzero(al[:,mid]>.5)[0]; gap=np.diff(rows); k=gap.argmax(); t,b=rows[k]+1,rows[k+1]
    l=r=0
    for y in range(t,b):
        s=np.nonzero(al[y]>.5)[0]; L=s[s<mid].max()+1; R=s[s>mid+5]; R=R[R>w*.7].min(); l=L if not l else min(l,L); r=max(r,R)
    return l,t,r,b
def frame(src,name):
    a=cut(Image.open('%s/frame_%s.png'%(src,name))); ys,xs=np.nonzero(a[...,3]>.02); y0,y1,x0,x1=ys.min(),ys.max()+1,xs.min(),xs.max()+1
    a=a[y0:y1,x0:x1]; l,t,r,b=opening(a[...,3]); k=HIGH*PX/(b-t); H=round(a.shape[0]*k)
    rails=[(p-x0,q-x0) for p,q in RAIL[name]]; plain=sum(q-p for p,q in rails); grow=(WIDE*PX/k-(r-l)+plain)/plain
    parts=[]; at=0; moved=lambda x:sum(0 if x<=p else (min(x,q)-p)*(grow-1) for p,q in rails)+x
    for p,q in rails+[(a.shape[1],a.shape[1])]:
        if p>at: parts.append((a[:,at:p],1))
        if q>p: parts.append((a[:,p:q],grow))
        at=q
    row=np.hstack([size(x,max(1,round(x.shape[1]*g)),x.shape[0]) if g!=1 else x for x,g in parts]); W=round(row.shape[1]*k); out=size(row,W,H)
    full=row.shape[1]; return out,(moved(l)/full,t/a.shape[0],moved(r)/full,b/a.shape[0])
def soft(a,r):       # a wide blur, edges held
    im=[Image.fromarray(a[...,i].astype('float32')) for i in range(3)]; h,w=a.shape[:2]
    return np.dstack([np.asarray(i.resize((max(2,w//r),max(2,h//r)),Image.BOX).resize((w,h),Image.BICUBIC)) for i in im])
def fill(src,name):  # a strip of it at its own proportions, its detail brought out, and its mirror image after it: it repeats without a seam
    a=np.asarray(Image.open('%s/fill_%s.png'%(src,name)).convert('RGB')).astype(float)/255; n=HIGH*PX
    if name=='health':
        a=a[215:365]; base=soft(a,75); a=base+(a-base)*3.2; wide=1.9        # one bright stream with its wisps, drawn out lengthwise
    else:
        g=a.mean(2); best=lambda lo,hi:max(range(lo,hi),key=lambda c:(lambda l,r:(l*r).sum()/np.sqrt((l*l).sum()*(r*r).sum()))(*(lambda q,t:(q-q.mean(),t-t.mean()))(g[500:700,c-90:c][:,::-1],g[500:700,c+1:c+91])))
        x0,x1=best(110,200),best(1130,1230); a=a[561:675,x0:x1+1]; d=(a-soft(a,57)).mean(2); d=d/np.percentile(d,97); wide=1    # between two hexagons' middles
        a=np.array([.48,.76,.93])*(.88+0*d[...,None])+np.clip(d,-.25,1)[...,None]*np.array([.48,.26,.10])
    h,w=a.shape[:2]; a=np.hstack([a,a[:,::-1]]); W=round(2*w*n/h*wide); a=np.clip(a,0,1)
    a=np.dstack([np.asarray(Image.fromarray(a[...,i].astype('float32')).resize((W,n),Image.LANCZOS)) for i in range(3)])
    y=np.linspace(0,1,n)[:,None,None]; a=a*(1.10-.38*y**2); a[:2]=a[:2]*1.15+.06          # a little darker below, lit at the upper edge
    return np.dstack([np.clip(a,0,1),np.ones(a.shape[:2])])
if __name__=='__main__':
    src,dst=sys.argv[1:3]; os.makedirs(dst,exist_ok=True)
    put(dst+'/frame.rgba',*frame(src,sys.argv[3] if len(sys.argv)>3 else 'b'))    # Yui's pick of the three
    for n in('health','shield'): put('%s/%s.rgba'%(dst,n),fill(src,n),(0,0,1,1))
