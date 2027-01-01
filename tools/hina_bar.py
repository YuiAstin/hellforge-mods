"""Hina's boss bar: the frames and fillings (made by an image model, the frames on flat green) cut out and sized for the screen.
  python3 hina_bar.py <folder with frame_a|b|c.png, fill_health|shield.png> <mods/hina-boss/bar>
Writes frame1..3.rgba, health.rgba, shield.rgba: u32 width, u32 height, four floats (the opening's box in the picture, 0 to 1), then RGBA8 rows.
A frame is drawn smaller than a stretched one would be and its plain rails are lengthened, so that its ends keep their shape."""
import sys, os, struct
import numpy as np
from PIL import Image
PX=2                 # picture pixels for a unit of the screen (1/1080 of its height)
WIDE,HIGH=640,18     # the opening, units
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
def fill(src,name):
    im=Image.open('%s/fill_%s.png'%(src,name)).convert('RGB'); w,h=im.size
    if name=='shield': im=im.crop((0,0,w,round(w*HIGH/WIDE*2.2)))
    a=np.asarray(im.resize((WIDE*PX,HIGH*PX),Image.LANCZOS)).astype(float)/255; n=a.shape[0]; y=np.linspace(0,1,n)[:,None,None]
    if name=='shield': a=np.clip((a-.55)*1.5+.50,0,1)*np.array([.62,.86,1.0]); 
    a=a*(1.12-.45*y); a[:2]=np.clip(a[:2]*1.25+.08,0,1)          # lit from above, a bright upper edge
    return np.dstack([np.clip(a,0,1),np.ones(a.shape[:2])])
if __name__=='__main__':
    src,dst=sys.argv[1:3]; os.makedirs(dst,exist_ok=True)
    for i,n in enumerate('abc',1): put('%s/frame%d.rgba'%(dst,i),*frame(src,n))
    for n in('health','shield'): put('%s/%s.rgba'%(dst,n),fill(src,n),(0,0,1,1))
