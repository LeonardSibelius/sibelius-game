"""Last Table. Original 24-bar score for the Luna room. python luna_score.py output.wav"""
import sys,wave
import numpy as np
sr=44100
beat=.84
n=round(96*beat*sr)
out=np.zeros((n,2))
rng=np.random.default_rng(76)
def note(time,pitch,dur,gain,pan=0,bass=False):
    t=np.arange(int(sr*dur))/sr
    f=440*2**((pitch-69)/12)
    a=2*np.pi*f*t
    bell=.8*np.exp(-5*t)*np.sin(2.003*a)
    if bass:
        s=np.sin(a)+.48*np.sin(2*a)+.14*np.sin(3*a)
    else:
        s=.68*np.sin(a+bell)+.32*np.sin(a*1.002+bell)+.1*np.sin(2.99*a)*np.exp(-4*t)
    s*=gain*(1-np.exp(-160*t))*np.exp(-(1.25 if bass else .95)*t)*np.minimum(1,(dur-t)*6)
    i=round(time*beat*sr)
    out[(np.arange(len(t))+i)%n]+=s[:,None]*np.sqrt([1-pan,1+pan])
chords=[(38,[53,57,60,64]),(43,[53,57,59,64]),(36,[52,55,59,62]),(33,[52,55,58,61]),
        (38,[53,57,60,64]),(43,[53,56,59,62]),(36,[52,57,59,62]),(33,[52,55,60,64])]
for bar in range(24):
    root,ch=chords[bar%8]
    at=bar*4
    note(at,root,2.4,.24,0,True)
    if bar%3: note(at+2.66,root+7,1.02,.12,0,True)
    for j,k in enumerate(ch):
        note(at+.05+j*.035,k,3.8,.092,(j-1.5)*.24)
        if bar%2==0: note(at+2.54+j*.02,k,1.3,.035,-.18)
    if bar in (0,4,8,12,18):
        for i,(when,k) in enumerate([(1,69),(1.66,72),(2,76),(3.5,74),(4.66,71),(6,67),(7.66,64),(8,62)]):
            note(at+when,k+(12 if bar==12 else 0),2.6,.091 if i%2 else .115,.18)
    if bar in (3,7,11,15,21):
        for when,k in [(0,64),(1.6,67),(2,69)]:note(at+when,k,2,.082,-.24)
for d,g in [(.052,.12),(.083,.08),(.319,.085),(.63,.12),(.84,.055)]:
    out+=np.roll(out[:,::-1],round(sr*d),axis=0)*g
out=.82*out/np.max(abs(out))
with wave.open(sys.argv[1],'wb') as w:
    w.setparams((2,2,sr,0,'NONE',''))
    w.writeframes((out*32767).astype('<i2').tobytes())
