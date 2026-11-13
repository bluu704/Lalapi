import sys,json,numpy as np, scipy.io.wavfile as w, scipy.signal as sg
sr,x=w.read(sys.argv[1]); x=x[:,0].astype(float)/2**31
b,a=sg.butter(4,3000/(sr/2),'high'); h=sg.lfilter(b,a,x)
fr=int(0.002*sr); E=np.array([np.mean(h[i:i+fr]**2) for i in range(0,len(h)-fr,fr)])
cnt=0; worst=0
for i in range(12,len(E)-12):
    nb=np.concatenate([E[i-12:i-2],E[i+3:i+13]]); med=np.median(nb)
    if E[i]>1e-8 and med>0:
        r=10*np.log10(E[i]/med); worst=max(worst,r)
        if r>8: cnt+=1
print(sys.argv[1],'click-like HF bursts (>8 dB above surroundings):',cnt,' worst %.1f dB'%worst)
