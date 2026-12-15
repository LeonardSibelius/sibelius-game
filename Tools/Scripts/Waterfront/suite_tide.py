"""Run under Python + NumPy with a target WAV, then as a UE commandlet with SIB_TIDE pointing to that WAV."""
import sys, os
if 'unreal' not in sys.modules:
    import wave, numpy as np
    sr=44100
    n=sr*36
    t=np.arange(n)*2*np.pi/n
    gen=np.random.default_rng(214)
    def swell(center,spread):
        return np.exp((np.cos(t-center)-1)/spread**2)
    def surf(low,high):
        f=np.fft.rfftfreq(n,1/sr)
        a=np.fft.rfft(gen.normal(size=n))
        b=np.fft.irfft(a*(1.-np.exp(-(f/low)**2))/(1+(f/high)**2))
        return b/np.std(b)
    tide=.28+sum(swell(c,.285)*amp for c,amp in zip([.4,1.75,2.88,4.27,5.57],[1,.62,.9,.55,.82]))
    wash=surf(55,315)*tide
    channels=[]
    for side in [-1,1]:
        foam=np.roll(tide,int(sr*(.56+.17*side)))**2
        channels.append(wash+.36*surf(170,1050)*tide+.24*surf(500,3600)*foam+.08*surf(200,6900)*foam)
    stereo=np.array(channels).T
    with wave.open(sys.argv[1],'wb') as f:
        f.setparams((2,2,sr,0,'NONE',''))
        f.writeframes((stereo*(26200/np.abs(stereo).max())).astype('<i2').tobytes())
else:
    import unreal as u
    lib=u.EditorAssetLibrary
    path='/Game/SibeliusSuite/HarborTide'
    if not lib.does_asset_exist(path):
        task=u.AssetImportTask()
        for k,v in dict(automated=True,filename=os.environ['SIB_TIDE'],destination_name='HarborTide',destination_path='/Game/SibeliusSuite',save=True,replace_existing=False).items():
            task.set_editor_property(k,v)
        u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    sound=lib.load_asset(path)
    assert sound
    sound.set_editor_property('looping',True)
    lib.save_loaded_asset(sound,False)
    u.log('HOTEL tide ready')

