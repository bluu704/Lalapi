# Extract the FluidR3 GM (MIT licensed) Yamaha Grand samples into a compact blob for Nocturne Piano.
import struct, numpy as np
from sf2 import SF2
sf=SF2('/usr/share/sounds/sf2/FluidR3_GM.sf2')
name,pz=sf.preset_zones(0,0); ii=[g[41] for g in pz if 41 in g][0]
zs=sf.inst_zones(ii)
pairs={}
for z in zs:
    s=sf.sh[z[53]]; key=z[43]
    side='L' if z.get(17,0)<0 else 'R'
    pairs.setdefault(key,{})[side]=(z,s)
zones=[]; data=[]; off=0
def tc2s(tc): return 2.0**(tc/1200.0)
for key in sorted(pairs):
    p=pairs[key]; zl,sl=p['L']; zr,sr_=p['R']
    pcmL=np.frombuffer(sf.pcm(sl),dtype='<i2'); pcmR=np.frombuffer(sf.pcm(sr_),dtype='<i2')
    n=min(len(pcmL),len(pcmR))
    ls=sl['ls']-sl['start']+zl.get(2,0)+32768*zl.get(45,0); le=sl['le']-sl['start']+zl.get(3,0)+32768*zl.get(50,0)
    root=zl.get(58,sl['key']); fc=zl.get(8,13500); fcHz=8.176*2**(fc/1200.0)
    zones.append(dict(lo=key[0],hi=key[1],root=root,sr=sl['sr'],decay=tc2s(zl.get(36,0)),fc=min(fcHz,20000),corr=sl['corr'],
                      n=n,ls=ls,le=le,offL=off,offR=off+n))
    data.append(pcmL[:n]); data.append(pcmR[:n]); off+=2*n
blob=b'MPSB'+struct.pack('<II',1,len(zones))
for z in zones:
    blob+=struct.pack('<BBbb',z['lo'],z['hi'],z['root'],z['corr'])+struct.pack('<fff',z['sr'],z['decay'],z['fc'])+struct.pack('<IIIII',z['n'],z['ls'],z['le'],z['offL'],z['offR'])
allpcm=np.concatenate(data).astype('<i2')
blob+=allpcm.tobytes()
open('../assets/GrandSamples.bin','wb').write(blob)
print('zones',len(zones),'bytes %.2f MB'%(len(blob)/1e6))
for z in zones: print(z['lo'],z['hi'],'root',z['root'],'decay %.1fs'%z['decay'],'fc %.0f'%z['fc'],'len %.2fs'%(z['n']/z['sr']),'loop',z['ls'],z['le'],'peak',np.abs(allpcm[z['offL']:z['offL']+z['n']]).max())
