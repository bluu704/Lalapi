import sys,numpy as np, scipy.io.wavfile as w, scipy.signal as sg
sr,x=w.read(sys.argv[1]); x=x[:,0].astype(float)/32768
# A-weighting
def aw(fs):
    f1,f2,f3,f4=20.598997,107.65265,737.86223,12194.217; A1000=1.9997
    nums=[(2*np.pi*f4)**2*(10**(A1000/20)),0,0,0,0]; dens=np.polymul([1,4*np.pi*f4,(2*np.pi*f4)**2],[1,4*np.pi*f1,(2*np.pi*f1)**2]); dens=np.polymul(np.polymul(dens,[1,2*np.pi*f3]),[1,2*np.pi*f2])
    return sg.bilinear(nums,dens,fs)
b,a=aw(sr); xa=sg.lfilter(b,a,x)
lo,hi,step=21,108,0.5
names=['C','C#','D','D#','E','F','F#','G','G#','A','A#','B']
for k in range(lo,hi+1,1):
    s=int((k-lo)*step*sr); seg=xa[s:s+int(0.3*sr)]; raw=x[s:s+int(0.3*sr)]
    lv=20*np.log10(np.sqrt(np.mean(seg**2))+1e-9)
    X=np.abs(np.fft.rfft(raw*np.hanning(len(raw)))); f=np.fft.rfftfreq(len(raw),1/sr); cen=np.sum(f*X)/np.sum(X)
    att=20*np.log10(np.max(np.abs(raw[:int(0.01*sr)]))+1e-9)-20*np.log10(np.sqrt(np.mean(raw[int(0.05*sr):int(0.3*sr)]**2))+1e-9)
    if k%3==0 or k>84: print('%3d %-4s A-lvl %6.1f dB  centroid %6.0f Hz  f0 %6.0f  crest(att) %5.1f'%(k,names[k%12]+str(k//12-1),lv,cen,440*2**((k-69)/12),att))
