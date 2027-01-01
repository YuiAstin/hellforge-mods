"""Hina's gun: a long burst and its ending out of each recording. The long one is the recording's own start, then its steady middle repeated,
LONG s in all (1 and 2 open with a rising whoosh, to 0.45 s, and a tone comes at 1.6 s: the loop keeps clear of both); the ending is its last shots and the echo.
  python3 hina_gun_sounds.py <recording 1> <2> <3>      writes sounds/ here (needs ffmpeg and numpy)."""
import numpy as np, subprocess, wave, sys, os
def load(i):
    f=sys.argv[i]; d=subprocess.run(['ffmpeg','-v','error','-i',f,'-ac','1','-f','f32le','-ar','22050','-'],capture_output=True).stdout
    return np.frombuffer(d,'<f4').astype(float)
FS=22050; LONG=16.0; XF=int(.018*FS)
SET={1:dict(loop=(.6113,1.3894),match=.87,end=1.86,rms=.40),2:dict(loop=(.6113,1.3894),match=.83,end=1.86,rms=.27),3:dict(cut=.055,loop=(0.2636,1.8210),match=0.54,end=1.995,rms=.27)}
def extend(x,s,rng=None):
    """the recording to the end of its loop, then the loop again and again, joined over XF where the waveform lines up"""
    a,b=int(s['loop'][0]*FS),int(s['loop'][1]*FS); t=np.linspace(0,1,XF); w1,w0=np.sin(t*np.pi/2)**2,np.cos(t*np.pi/2)**2
    if s['match']<.9: w1,w0=w1**.5,w0**.5
    out=x[:b].copy()
    while len(out)<LONG*FS: out[-XF:]=out[-XF:]*w0+x[a-XF:a]*w1; out=np.concatenate([out,x[a:b]])
    return out[:int(LONG*FS)],[s['match']]
def put(n,y):
    with wave.open(n,'wb') as w: w.setnchannels(1); w.setsampwidth(2); w.setframerate(FS); w.writeframes((np.clip(y,-1,1)*32767).round().astype('<i2').tobytes())
os.makedirs('sounds',exist_ok=True)
for n,s in SET.items():
    x=load(n)[int(s.get("cut",0)*FS):]; L,q=extend(x,s); g=s['rms']/np.sqrt((x[int(.2*FS):int(1.8*FS)]**2).mean())
    soft=lambda y:np.where(abs(y)>.8,np.sign(y)*(.8+.2*np.tanh((abs(y)-.8)/.2)),y)
    E=x[int(s['end']*FS):].copy(); f=int(.012*FS); E[:f]*=np.linspace(0,1,f); e=np.nonzero(abs(E)>.0015)[0][-1]; E=E[:e]; E[-400:]*=np.linspace(1,0,400)
    put('sounds/gun%d_long.wav'%n,soft(L*g)); put('sounds/gun%d_end.wav'%n,soft(E*g)); lv=[np.sqrt((L[i:i+1102]**2).mean())*g for i in range(0,len(L)-1102,1102)]
    print(n,'joins',len(q),'match %.2f-%.2f'%(min(q),max(q)),'end %.2fs'%(len(E)/FS),'level 50ms: min %.3f max %.3f'%(min(lv),max(lv)),'peak',round(abs(L*g).max(),2))
    d=5.0; k=int(d*FS); m=np.zeros(k+len(E)+100); m[:k]+=L[:k]*g; fade=int(.04*FS); m[k-fade:k]*=np.linspace(1,0,fade); m[k-fade:k-fade+len(E)]+=E*g; put('demo%d.wav'%n,soft(m))
