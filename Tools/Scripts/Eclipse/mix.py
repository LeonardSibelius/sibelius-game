"""Build Eclipse's matched stereo masters and retain the publisher's CC0 records.
Run with Python, numpy, scipy and ffmpeg. Place the WSOS media, LICENSES.json
and FirstLight.wav alongside this file. Use the filenames in the manifest.
"""
import numpy as np, json,hashlib,subprocess,wave,sys,os
from pathlib import Path
from scipy import signal
here=Path(__file__).resolve().parent
os.chdir(here)
R=48000
N=R*64
source=json.loads(Path("LICENSES.json").read_text(encoding="utf8"))
deck=['low-tide-lantern','cobalt-hallway','ember-lounge','slow-burn-signal','driftwood-telegraph','FirstLight']
dest=Path('EclipseDJ')
dest.mkdir(exist_ok=True)
proof={k:source[k] for k in ('about','license','uses','generator')}
proof['tracks']=[]
def digest(p):return hashlib.sha256(Path(p).read_bytes()).hexdigest()
for code in deck:
    if code=='FirstLight':
        file='FirstLight.wav'
        start=0
        size=N
    else:
        entry=next(t for t in source['tracks'] if t['id']==code)
        file=entry['file']
        assert entry['license']=='CC0-1.0' and digest(file)==entry['sha256']
        start=round(entry['loopStart']*R)
        size=round(entry['seconds']*R)
        proof['tracks'].append(entry|dict(page='https://wsos.app/music/'+code,download='https://wsos.app/media/music/'+file))
    raw=subprocess.check_output(['ffmpeg','-v','error','-i',file,'-f','f32le','-ar',str(R),'-ac','2','-'])
    a=np.frombuffer(raw,'<f4').reshape(-1,2)[start:start+size]
    assert len(a)==size,(code,len(a),size)
    # Varispeed as on a turntable. Periodic resampling keeps all 128 beats sample-exact.
    if size!=N: a=signal.resample(a,N,axis=0)
    bass=signal.sosfilt(signal.butter(4,130,fs=R,output='sos'),a.mean(axis=1))
    env=np.sqrt((bass**2).reshape(128,100,-1).mean(axis=2))
    # Match the loop levels with a soft ceiling to leave mix headroom.
    a=a*(.168/np.sqrt(np.mean(a*a)))
    a=.93*np.tanh(a/.93)
    print(code,'RMS',round(np.mean(a*a)**.5,3),'bass peak ms',np.argmax(env.mean(axis=0))*5,'seam',np.round(a[0]-a[-1],3))
    out=dest/(code+'.wav')
    with wave.open(str(out),'wb') as w:
        w.setparams((2,2,R,0,'NONE','NONE'))
        w.writeframes(np.rint(a*32767).astype('<i2').tobytes())
    if code!='FirstLight':proof['tracks'][-1]['game_master_sha256']=digest(out)
proof['edit']='Stereo 48 kHz. Publisher loop points, resampled to 32 bars at 120 BPM and gain matched. First Light is the separate original Sibelius score.'
proof['manifest']='https://wsos.app/media/music/LICENSES.json'
(dest/'CC0.json').write_text(json.dumps(proof,ensure_ascii=False,indent=2),encoding='utf8')
