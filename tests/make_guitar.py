import numpy as np, scipy.io.wavfile as w
sr=48000; out=np.zeros(sr*7)
def pluck(hz,dur,amp,seed):
    rng=np.random.default_rng(seed); N=int(sr/hz); buf=rng.uniform(-1,1,N)*amp; n=int(dur*sr); o=np.zeros(n); p=0
    for i in range(n):
        q=(p+1)%N; v=buf[p]; buf[p]=0.996*0.5*(buf[p]+buf[q]); p=q; o[i]=v
    o[-2400:]*=np.linspace(1,0,2400); return o
# riff: E3 G3 A3 B3 D4 E4 (x2) + bend-ish
notes=[(164.8,.2),(196,.6),(220,1.0),(246.9,1.4),(293.7,1.8),(329.6,2.2),(329.6,2.6),(293.7,3.0),(246.9,3.4),(220,3.8),(196,4.4),(164.8,5.0)]
for i,(hz,t) in enumerate(notes):
    p=pluck(hz,0.38 if i<11 else 1.2,0.35,i); s=int(t*sr); out[s:s+len(p)]+=p
out+=np.random.default_rng(9).normal(0,0.0003,len(out))
w.write('out/guitar_riff.wav',sr,np.stack([out,out],1).astype(np.float32))
