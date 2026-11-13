import sys, numpy as np, scipy.io.wavfile as w, scipy.signal as sg, matplotlib
matplotlib.use('Agg'); import matplotlib.pyplot as plt
path=sys.argv[1]; out=sys.argv[2]; t0=float(sys.argv[3]) if len(sys.argv)>3 else 0; t1=float(sys.argv[4]) if len(sys.argv)>4 else None
sr,x=w.read(path); x=(x.astype(float)/(np.iinfo(x.dtype).max+1) if x.dtype.kind=="i" else x.astype(float)); x=x[:,0] if x.ndim>1 else x
if t1: x=x[int(t0*sr):int(t1*sr)]
f,t,S=sg.spectrogram(x,sr,nperseg=1024,noverlap=896)
plt.figure(figsize=(14,6)); plt.subplot(2,1,1); plt.pcolormesh(t+t0,f,10*np.log10(S+1e-12),vmin=-110,vmax=-20,shading='auto',cmap='magma'); plt.ylim(0,12000); plt.colorbar()
plt.subplot(2,1,2); plt.plot(np.arange(len(x))/sr+t0,x,lw=0.3); plt.xlim(t0,t0+len(x)/sr)
plt.tight_layout(); plt.savefig(out,dpi=70)
