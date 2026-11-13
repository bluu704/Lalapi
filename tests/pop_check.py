import sys,numpy as np, scipy.io.wavfile as w
sr,x=w.read(sys.argv[1]); x=(x[:,0].astype(float)/(2**31 if x.dtype==np.int32 else 32768))
hop=int(sr*0.001); env=np.array([np.sqrt(np.mean(x[i:i+hop*2]**2)) for i in range(0,len(x)-hop*2,hop)])
db=20*np.log10(env+1e-6)
# abrupt changes: 2ms difference while signal is loud
d=db[2:]-db[:-2]; loud=db[2:]>-40
jumps=np.where((np.abs(d)>6)&loud)[0]
# also derivative spikes (clicks): sample differences relative to local RMS
dx=np.abs(np.diff(x)); 
print(sys.argv[1],'abrupt level steps:',len(jumps),' max step %.1f dB'%(np.abs(d[loud]).max() if loud.any() else 0))
