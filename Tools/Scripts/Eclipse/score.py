"""First Light • a seamless 32 bar original synth-house instrumental in D minor."""
import numpy as np,wave
from pathlib import Path
R=44100
length=64*R
rng=np.random.default_rng(413)
pi=np.pi
mix=np.zeros((length,2))
def put(start,w,pan=0):
    i=int(start*R)%length
    x=w[:,None]*[1-pan,1+pan]
    n=min(length-i,len(w))
    mix[i:i+n]+=x[:n]
    if n<len(w):mix[:len(w)-n]+=x[n:]
def time(d):return np.arange(round(d*R))/R
def note(step,midi,d,kind,amp,pan=0):
    t=time(d);freq=440*2**((midi-69)/12);a=2*pi*freq*t
    if kind=='pad':
        w=sum(np.sin(a*h*(1+.002*j))/h for h in range(1,7) for j in [-1,1])*.5
        w*=np.minimum(t*3,1)*np.minimum((d-t)*2,1)*(.19+.81*np.sin(2*pi*t)**2)
    if kind=='bass':
        w=(np.sin(a)+.38*np.sin(2*a)+.13*np.sin(3*a)+.06*np.sin(5*a))*np.exp(-3*t)
    if kind=='bell':
        w=(np.sin(a+1.4*np.sin(a*2)*np.exp(-10*t))+.52*np.sin(2.004*a)+.24*np.sin(3*a))*np.exp(-4*t)
    w*=amp*np.minimum(1,t*155)*np.minimum(1,(d-t)*24)
    put(step,w,pan)
    if kind=='bell':
        for i in range(1,5):put(step+.375*i,w*.39**i,-.58*(-1)**i)
chords=[(38,[57,60,65,69]),(34,[53,57,62,65]),(41,[57,60,64,67]),(36,[55,58,62,64])]
for bar in range(32):
    root,ch=chords[(bar//2)%4];s=bar*2
    for j,m in enumerate(ch):note(s,m,2.4,'pad',.058,(j-1.5)*.26)
    for j in range(4):
        b=s+j*.5
        if bar not in [15,16,17,18] and not (bar==19 and j>1):
            t=time(.43)
            put(b,.68*np.sin(2*pi*(50*t+2.34*(1-np.exp(-36*t))))*np.exp(-9*t)*np.minimum(1,t*750)*np.minimum(1,(.43-t)*50))
            note(b+.212,root+(12 if j==3 and bar%2 else 0),.242,'bass',.34)
            if j in [1,3]:
                t=time(.18);z=rng.normal(size=len(t));z=np.diff(z,prepend=0)
                put(b,.081*z*(np.exp(-24*t)+.64*np.exp(-120*np.abs(t-.018))+.52*np.exp(-110*np.abs(t-.036))))
        if bar not in [16,17]:
            for off in [.25,.375] if bar%8>2 else [.25]:
                t=time(.14);z=np.diff(rng.normal(size=len(t)+1))
                put(b+off,z*.04*np.exp(-t*(33 if off==.25 else 110)),.26 if off==.25 else -.25)
    pat=[0,2,1,3,1,2,1,2] if bar%4<2 else [2,1,0,3,1,0,2,0]
    for j in ([0,3,6] if 16<=bar<20 else [0,2,3,5,6,7]):
        note(s+j*.25,ch[pat[j]]+(12 if j==3 or bar%8==7 else 0),1.45,'bell',.065 if j%2 else .084,.27*np.sin(j))
    if bar%8==7:
        t=time(1.87)
        put(s,np.diff(rng.normal(size=len(t)+1))*t**3*.004*np.minimum(1,(1.87-t)*12))
pcm=np.int16(np.tanh(mix*1.13)*31600)
with wave.open(str(Path(__file__).with_name('FirstLight.wav')),'wb') as w:
    w.setparams((2,2,R,0,'NONE','NONE'));w.writeframes(pcm.tobytes())
print('stereo rms',np.sqrt(np.mean((pcm/32768.)**2)))
