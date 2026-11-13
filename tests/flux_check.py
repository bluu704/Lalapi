import sys,json,numpy as np, scipy.io.wavfile as w
# spectral flux peak in the first 80 ms of each note (pop = sudden spectral change), relative to the median flux of the note body
def run(f,notesjson,key):
    sr,x=w.read(f); x=x[:,0].astype(float)/2**31
    notes=[tuple(map(float,t.split(','))) for t in json.load(open(notesjson))[key].split(';')]
    N=512; hop=128; win=np.hanning(N); res=[]
    for (m,t,l,v) in notes[1:]:
        s=int(t*sr)-N
        frames=[np.abs(np.fft.rfft(x[s+i*hop:s+i*hop+N]*win)) for i in range(int((0.15*sr)//hop))]
        fl=[np.sum(np.maximum(0,np.log10(frames[i]+1e-6)-np.log10(frames[i-1]+1e-6))) for i in range(1,len(frames))]
        fl=np.array(fl); onset=fl[2:int(0.08*sr/hop)+4].max(); body=np.median(fl[int(0.09*sr/hop):]) if len(fl)>int(0.09*sr/hop)+2 else np.median(fl)
        res.append(onset/body)
    return np.array(res)
for f,key in [(sys.argv[i],sys.argv[i+1]) for i in range(1,len(sys.argv),2)]:
    r=run(f,'register.json',key); print('%-14s onset flux / body flux: median %.2f  p90 %.2f'%(f,np.median(r),np.percentile(r,90)))
