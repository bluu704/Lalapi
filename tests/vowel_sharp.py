import sys,numpy as np, scipy.io.wavfile as w, scipy.signal as sg
# per syllable: energy 2.5-4.5k relative to 0.3-2.5k, and peakiness (max/mean of dB spectrum in 2-4.5k)
f=sys.argv[1]; labels=sys.argv[2].split(','); starts=[float(x) for x in sys.argv[3].split(',')]
sr,x=w.read(f); x=x[:,0].astype(float)/2**31
for lab,t in zip(labels,starts):
    seg=x[int((t+0.08)*sr):int((t+0.32)*sr)]; fr,P=sg.welch(seg,sr,nperseg=2048)
    hi=10*np.log10(P[(fr>2500)&(fr<4500)].sum()/P[(fr>300)&(fr<2500)].sum())
    band=10*np.log10(P[(fr>2000)&(fr<4500)]+1e-20); peak=band.max()-np.median(band)
    print('%-4s 2.5-4.5k/0.3-2.5k %6.1f dB   peak-over-median(2-4.5k) %5.1f dB'%(lab,hi,peak))
