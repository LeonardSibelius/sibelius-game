"""Crown Arena. 120 BPM original instrumental with a distant crowd, bells and impacts."""
from pathlib import Path
import numpy as np, wave
from scipy.signal import butter,sosfilt,iirpeak,lfilter
R=44100
here=Path(__file__).parent
rng=np.random.default_rng(4012)
pi=np.pi
def begin(s):
    global mix
    mix=np.zeros((int(R*s),2))
def add(at,v,g=1,p=0):
    i=int(R*at)%len(mix)
    b=min(len(mix)-i,len(v))
    a=g*v[:,None]*[1-p,1+p]
    mix[i:i+b]+=a[:b]
    if b<len(v):mix[:len(v)-b]+=a[b:]
def time(d):return np.arange(int(R*d))/R
def band(t,a,b):
    return sosfilt(butter(3,[a,b],btype='bandpass',fs=R,output='sos'),rng.normal(size=len(t)))
def rise(t,d):return 1-np.exp(-t/d)
def horn(at,n,d,g,p=0):
    t=time(d);f=440*2**((n-69)/12)
    y=0
    for i in range(1,10):
        ph=2*pi*i*f*t
        y+=(np.sin(ph+.11*i*np.sin(5*t))+np.sin(ph*1.004+1.6)+np.sin(ph*.997+2.5))*np.exp(-t*.42*i)/i
    add(at,y*rise(t,.064)*np.minimum(1,(d-t)/.54),g,p)
def bell(at,n=62,g=.13):
    t=time(3.5);f=440*2**((n-69)/12)
    y=sum(np.sin(t*2*pi*f*m)*np.exp(-t*z)*a for m,z,a in [(1,1.28,1),(2.023,1.84,.8),(3.14,2,.46),(4.9,3,.36),(6.1,4,.32)])
    add(at,y*rise(t,.003)*np.minimum(1,3.5-t),g)
def drum(at,roll=1):
    t=time(1.45)
    v=np.sin(2*pi*(49*t+5.7*(1-np.exp(-t*28))))*np.exp(-6.3*t)
    v+=band(t,83,210)*2.2*np.exp(-3.9*t)+band(t,1500,8500)*.21*np.exp(-t*65)
    add(at,v,.59*roll)
def cheer(at,g):
    t=time(3.2)
    for p in [-.51,.51]:
        voice=band(t,350,950)*1.6+band(t,1290,1940)*.64+band(t,4100,5800)*.27
        for j in range(10):
            f=rng.uniform(270,520)
            v=np.sin(2*pi*f*(t+.025*np.sin(4.1*t)))+.4*np.sin(4*pi*f*(t+.025*np.sin(4.1*t)))
            voice+=v*.012*rise(t,.35)
        add(at,voice*rise(t,.18)*np.minimum(1,(3.2-t)/1.8)*np.exp(-.54*t),g,p)
def save(name):
    for d in [.041,.089,.183,.287,.481]:mix[:]+=np.roll(mix[:,::-1],int(d*R),axis=0)*.083
    pcm=np.int16(np.tanh(mix)*31200)
    with wave.open(str(here/(name+'.wav')),'wb') as out:
        out.setparams((2,2,R,0,'NONE','NONE'));out.writeframes(pcm.tobytes())
    print(name,np.std(pcm))
begin(32)
for i in range(16):
    s=2*i
    root=[26,26,22,24,26,29,22,24][i%8]
    horn(s,root,2.3,.075)
    horn(s,root+19,2.3,.043,-.28)
    for j in ([0,.75,1,1.625] if i%4!=3 else [0,.5,1,1.25,1.5,1.75]): drum(s+j,1 if j==0 else .57 if j==1 else .31)
    for j in range(8):
        t=time(.19)
        add(s+.25*j,band(t,7200,13200)*np.exp(-t*30),.04 if j%2 else .019,.38 if j%2 else -.38)
    if i>=4:
        for j in [.5,1.5]:
            t=time(.64)
            add(s+j,(band(t,340,6200)+2*band(t,110,300))*np.exp(-9*t),.22)
        for j,k in enumerate([0,12,7,12]):horn(s+j*.5,root+12+k,.58,.057,.33)
    if i>=8:
        n=[62,65,67,64,69,72,70,67][i-8]
        horn(s,n,2.1,.078,-.1)
        horn(s+.75,n-12,1.36,.088,.22)
    if i%4==0:bell(s,74,.094);cheer(s,.16)
    if i%4==3:
        t=time(1.94)
        add(s,band(t,670,9300)*t**3*.013)
save('TheCrown')
begin(3.4);cheer(0,.62);drum(0,.6);save('Ovation')
begin(4);bell(0,76,.31);bell(.265,76,.25);cheer(.21,.41);save('RingBell')
