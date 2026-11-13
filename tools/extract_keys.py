# Extract keyboard instruments from FluidR3 GM (MIT license) into one blob for Nocturne Piano.
import struct, numpy as np
from sf2 import SF2
sf=SF2('/usr/share/sounds/sf2/FluidR3_GM.sf2')
PROGS=[(0,'Grand'),(2,'Electric Grand'),(4,'Tine EP'),(5,'Suitcase EP'),(6,'Harpsichord'),(7,'Clavinet'),(8,'Celesta'),(10,'Music Box')]
def tc2s(tc): return 2.0**(tc/1200.0)
insts=[]; data=[]; off=0
for prog,label in PROGS:
    name,pz=sf.preset_zones(0,prog); ii=[g[41] for g in pz if 41 in g][0]
    zs=sf.inst_zones(ii)
    groups={}
    for z in zs:
        s=sf.sh[z[53]]; key=z.get(43,(0,127))
        side='M' if s['type']==1 else ('L' if (z.get(17,0)<0 or s['type']==4) else 'R')
        groups.setdefault(key,{})[side]=(z,s)
    zones=[]
    for key in sorted(groups):
        g=groups[key]
        if 'M' in g: zl,sl=g['M']; zr,sr_=g['M']
        else:
            zl,sl=g.get('L',g.get('R')); zr,sr_=g.get('R',g.get('L'))
        pl=np.frombuffer(sf.pcm(sl),dtype='<i2'); pr=np.frombuffer(sf.pcm(sr_),dtype='<i2'); n=min(len(pl),len(pr))
        loop = zl.get(54,0) in (1,3)
        ls=sl['ls']-sl['start']+zl.get(2,0)+32768*zl.get(45,0); le=sl['le']-sl['start']+zl.get(3,0)+32768*zl.get(50,0)
        if not loop or le<=ls or le>n: ls=le=0
        root=zl.get(58,sl['key']); fine=zl.get(52,0)+100*zl.get(51,0)
        dec=tc2s(zl.get(36,-12000)); sus=max(0,zl.get(37,0))/10.0   # dB of attenuation reached after the decay
        mono = 'M' in g
        zones.append(dict(lo=key[0],hi=key[1],root=root,corr=sl['corr']-fine,sr=sl['sr'],decay=dec,sus=min(sus,100.0),
                          n=n,ls=ls,le=le,offL=off,offR=off if mono else off+n,mono=mono))
        data.append(pl[:n]);
        if not mono: data.append(pr[:n]); off+=2*n
        else: off+=n
    # loudness: rms of the first 0.4 s of the zone holding middle C
    zc=[z for z in zones if z['lo']<=60<=z['hi']] or zones
    z=zc[0]; allp=np.concatenate(data).astype(np.float32)
    seg=allp[z['offL']:z['offL']+int(0.4*z['sr'])]/32768.0; rms=float(np.sqrt(np.mean(seg**2))+1e-9)
    insts.append(dict(name=label,zones=zones,gain=0.12/rms))
    print('%-15s zones %2d  gain %.2f  looped %d/%d  mono %s'%(label,len(zones),0.12/rms,sum(1 for z in zones if z['le']>z['ls']),len(zones),zones[0]['mono']))
pcm=np.concatenate(data).astype('<i2')
blob=b'MPSB'+struct.pack('<II',2,len(insts))
for ins in insts:
    nm=ins['name'].encode()[:31]; blob+=nm+b'\0'*(32-len(nm))+struct.pack('<If',len(ins['zones']),ins['gain'])
    for z in ins['zones']:
        blob+=struct.pack('<BBbbffffIIIII',z['lo'],z['hi'],z['root'],max(-128,min(127,z['corr'])),z['sr'],z['decay'],z['sus'],12000.0,z['n'],z['ls'],z['le'],z['offL'],z['offR'])
blob+=pcm.tobytes()
open('../assets/KeysSamples.bin','wb').write(blob)
print('total %.1f MB'%(len(blob)/1e6))
