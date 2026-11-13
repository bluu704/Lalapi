# click/pop detector at note onsets + per-syllable timbre (centroid, loudness)
import sys, numpy as np, scipy.io.wavfile as w, scipy.signal as sg
f=sys.argv[1]; onsets=[float(t) for t in sys.argv[2].split(',')]
sr,x=w.read(f); x=x[:,0].astype(float)/(2**31 if x.dtype==np.int32 else 32768)
b,a=sg.butter(4,5000/(sr/2),'high'); hp=sg.lfilter(b,a,x)
for t in onsets:
    s=int(t*sr); on=np.abs(hp[s:s+int(0.02*sr)]).max(); st=np.abs(hp[s+int(0.12*sr):s+int(0.2*sr)]).max()
    seg=x[s+int(0.06*sr):s+int(0.2*sr)]; X=np.abs(np.fft.rfft(seg*np.hanning(len(seg)))); fr=np.fft.rfftfreq(len(seg),1/sr)
    P=X**2; cen=np.sum(fr*P)/np.sum(P); lv=20*np.log10(np.sqrt(np.mean(seg**2))+1e-9)
    print('t=%.2f  onset-HF/steady-HF %5.1f dB   centroid %5.0f Hz  level %5.1f dB'%(t,20*np.log10(on/(st+1e-9)),cen,lv))
