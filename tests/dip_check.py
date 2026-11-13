import sys,json,numpy as np, scipy.io.wavfile as w
sr,x=w.read(sys.argv[1]); x=x[:,0].astype(float)/2**31
notes=[tuple(map(float,t.split(','))) for t in json.load(open('register.json'))['0'].split(';')]
def rms(a,b): seg=x[int(a*sr):int(b*sr)]; return np.sqrt(np.mean(seg**2))+1e-9
d=[]
for (m,t,l,v) in notes[1:]:
    before=rms(t-0.012,t-0.002); minr=min(rms(t+k*0.002,t+k*0.002+0.004) for k in range(0,6)); d.append(20*np.log10(minr/before))
d=np.array(d); print(sys.argv[1],'level dip right after onset: median %.1f dB, worst %.1f dB'%(np.median(d),d.min()))
