import sys,numpy as np, scipy.io.wavfile as w, scipy.signal as sg
bands=[63,125,250,500,1000,2000,4000,8000,12000]
print('%-16s'%'file'+''.join('%7d'%b for b in bands))
for f in sys.argv[1:]:
    sr,x=w.read(f); x=(x.astype(float)/(np.iinfo(x.dtype).max+1)) if x.dtype.kind=='i' else x.astype(float); x=x.mean(1)
    fr,P=sg.welch(x,sr,nperseg=8192)
    out=[]
    for b in bands:
        m=(fr>=b/2**(1/2))&(fr<b*2**(1/2)); out.append(10*np.log10(np.sum(P[m])+1e-20))
    out=np.array(out); out-=out[4]  # relative to 1k
    print('%-16s'%f[:16]+''.join('%7.1f'%v for v in out))
print('pink-ish ref    '+''.join('%7.1f'%v for v in [-0.5*0+2,1.5,1,0.5,0,-1.5,-4,-8,-11]))
