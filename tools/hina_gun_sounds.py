"""Hina's gun: a long burst and its ending out of each recording. The long one is the recording's own start, then pieces of its steady
middle joined where the waveform lines up (never the same jump twice running), LONG s in all; the ending is its last shots and the echo.
  python3 hina_gun_sounds.py <recording 1> <2> <3>      writes sounds/ here (needs ffmpeg and numpy)."""
import numpy as np, wave, sys, os
def load(i):
    f=sys.argv[i]; d=subprocess.run(['ffmpeg','-v','error','-i',f,'-ac','1','-f','f32le','-ar','22050','-'],capture_output=True).stdout
    return np.frombuffer(d,'<f4').astype(float)
FS=22050; LONG=16.0; XF=int(.018*FS)
SET={1:dict(a=.12,b=1.85,end=1.86,period=.0858,rms=.40),2:dict(a=.12,b=1.85,end=1.86,period=.0858,rms=.27),3:dict(cut=.055,a=.10,b=1.99,end=1.995,period=.0643,rms=.27)}
def extend(x,s,rng):
    a,b=int(s['a']*FS),int(s['b']*FS); out=x[:b].copy(); pos=b; W=int(.05*FS); last=None; q=[]   # pos: where in the recording the output has got to
    while len(out)<LONG*FS:
        ref=x[pos-W:pos]; best=[]
        cand=np.arange(a+W,b-int(.45*FS)); seg=np.lib.stride_tricks.sliding_window_view(x,W)[cand-W]
        sc=seg@ref/np.sqrt((seg**2).sum(1)*(ref**2).sum()); order=np.argsort(-sc); picks=[]
        for k in order:
            if all(abs(cand[k]-p[0])>.06*FS for p in picks): picks.append((int(cand[k]),float(sc[k])))
            if len(picks)==5: break
        picks=[p for p in picks if last is None or abs(p[0]-last)>.04*FS]; c,v=picks[rng.integers(min(3,len(picks)))]; last=c; q.append(v)
        stop=b if rng.random()<.5 else int(rng.integers(c+int(.4*FS),b+1)); t=np.linspace(0,1,XF); w1,w0=np.sin(t*np.pi/2)**(2 if v>.5 else 1),np.cos(t*np.pi/2)**(2 if v>.5 else 1)
        new=x[c-XF:stop]; out[-XF:]=out[-XF:]*w0+new[:XF]*w1; out=np.concatenate([out,new[XF:]]); pos=stop
    return out[:int(LONG*FS)],q
def put(n,y):
    with wave.open(n,'wb') as w: w.setnchannels(1); w.setsampwidth(2); w.setframerate(FS); w.writeframes((np.clip(y,-1,1)*32767).round().astype('<i2').tobytes())
os.makedirs('sounds',exist_ok=True)
for n,s in SET.items():
    x=load(n)[int(s.get("cut",0)*FS):]; L,q=extend(x,s,np.random.default_rng(7+n)); g=s['rms']/np.sqrt((x[int(.2*FS):int(1.8*FS)]**2).mean())
    soft=lambda y:np.where(abs(y)>.8,np.sign(y)*(.8+.2*np.tanh((abs(y)-.8)/.2)),y)
    E=x[int(s['end']*FS):].copy(); f=int(.012*FS); E[:f]*=np.linspace(0,1,f); e=np.nonzero(abs(E)>.0015)[0][-1]; E=E[:e]; E[-400:]*=np.linspace(1,0,400)
    put('sounds/gun%d_long.wav'%n,soft(L*g)); put('sounds/gun%d_end.wav'%n,soft(E*g)); lv=[np.sqrt((L[i:i+1102]**2).mean())*g for i in range(0,len(L)-1102,1102)]
    print(n,'joins',len(q),'match %.2f-%.2f'%(min(q),max(q)),'end %.2fs'%(len(E)/FS),'level 50ms: min %.3f max %.3f'%(min(lv),max(lv)),'peak',round(abs(L*g).max(),2))
