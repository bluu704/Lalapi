import sys,numpy as np, scipy.io.wavfile as w
sr,x=w.read(sys.argv[1]); x=x[:,0].astype(float)/32768
lo,step=21,0.5
for k in [21,28,33,40,48,60,72,84,96,103]:
    s=int((k-lo)*step*sr); f0=440*2**((k-69)/12)
    seg=x[s+int(0.03*sr):s+int(0.03*sr)+8192]*np.hanning(8192); X=np.abs(np.fft.rfft(seg)); f=np.fft.rfftfreq(8192,1/sr)
    hs=[]
    for h in range(1,9):
        fh=h*f0
        if fh>sr/2-500: break
        m=(f>fh*0.96-3)&(f<fh*1.06+3); hs.append(20*np.log10(X[m].max()+1e-12))
    hs=np.array(hs); hs-=hs.max()
    # decay: level 50ms vs 400ms
    e1=np.sqrt(np.mean(x[s+int(0.02*sr):s+int(0.07*sr)]**2)); e2=np.sqrt(np.mean(x[s+int(0.35*sr):s+int(0.4*sr)]**2))
    pk=np.abs(x[s:s+int(0.01*sr)]).max(); body=np.sqrt(np.mean(x[s+int(0.05*sr):s+int(0.3*sr)]**2))
    print('%3d f0 %6.0f  H:%s  decay50-400ms %5.1f dB  attack crest %4.1f dB'%(k,f0,' '.join('%4.0f'%v for v in hs),20*np.log10(e2/e1+1e-9),20*np.log10(pk/body)))
