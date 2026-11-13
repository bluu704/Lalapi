# Minimal SoundFont 2 parser (presets -> instrument zones -> samples)
import struct
GEN={0:'startAddrsOffset',1:'endAddrsOffset',2:'startloopAddrsOffset',3:'endloopAddrsOffset',4:'startAddrsCoarseOffset',8:'initialFilterFc',
     12:'endAddrsCoarseOffset',17:'pan',33:'delayVolEnv',34:'attackVolEnv',35:'holdVolEnv',36:'decayVolEnv',37:'sustainVolEnv',38:'releaseVolEnv',
     41:'instrument',43:'keyRange',44:'velRange',45:'startloopAddrsCoarseOffset',48:'initialAttenuation',50:'endloopAddrsCoarseOffset',
     51:'coarseTune',52:'fineTune',53:'sampleID',54:'sampleModes',56:'scaleTuning',58:'overridingRootKey'}
def chunks(data,off,end):
    while off<end:
        cid=data[off:off+4]; size=struct.unpack('<I',data[off+4:off+8])[0]
        yield cid,off+8,size
        off+=8+size+(size&1)
class SF2:
    def __init__(self,path):
        d=open(path,'rb').read(); self.d=d
        assert d[:4]==b'RIFF' and d[8:12]==b'sfbk'
        for cid,o,s in chunks(d,12,len(d)):
            if cid==b'LIST':
                t=d[o:o+4]
                for c2,o2,s2 in chunks(d,o+4,o+s):
                    if t==b'sdta' and c2==b'smpl': self.smpl=(o2,s2)
                    if t==b'pdta': setattr(self,c2.decode().strip(),d[o2:o2+s2])
        def rec(b,fmt):
            n=struct.calcsize(fmt); return [struct.unpack(fmt,b[i:i+n]) for i in range(0,len(b),n)]
        self.ph=[(r[0].split(b'\0')[0].decode('latin1'),r[1],r[2],r[3]) for r in rec(self.phdr,'<20sHHHIII')]
        self.pb=rec(self.pbag,'<HH'); self.pg=rec(self.pgen,'<HH')
        self.ins=[(r[0].split(b'\0')[0].decode('latin1'),r[1]) for r in rec(self.inst,'<20sH')]
        self.ib=rec(self.ibag,'<HH'); self.ig=rec(self.igen,'<HH')
        self.sh=[dict(name=r[0].split(b'\0')[0].decode('latin1'),start=r[1],end=r[2],ls=r[3],le=r[4],sr=r[5],key=r[6],corr=r[7],link=r[8],type=r[9]) for r in rec(self.shdr,'<20sIIIIIBbHH')]
    def gens(self,glist,a,b):
        out={}
        for i in range(a,b):
            op,amt=glist[i]
            if op in (43,44): out[op]=(amt&0xff,amt>>8)
            else: out[op]=amt if amt<32768 or op in (41,53,54,58) else amt-65536
        return out
    def preset_zones(self,bank,prog):
        for pi,(name,p,b,bagi) in enumerate(self.ph[:-1]):
            if p==prog and b==bank:
                nb=self.ph[pi+1][3]; zones=[]
                for z in range(bagi,nb):
                    g=self.gens(self.pg,self.pb[z][0],self.pb[z+1][0]); zones.append(g)
                return name,zones
        return None,[]
    def inst_zones(self,ii):
        a=self.ins[ii][1]; b=self.ins[ii+1][1]; zs=[]
        glob={}
        for z in range(a,b):
            g=self.gens(self.ig,self.ib[z][0],self.ib[z+1][0])
            if 53 not in g: glob=g; continue
            m=dict(glob); m.update(g); zs.append(m)
        return zs
    def pcm(self,s):
        o,_=self.smpl; return self.d[o+2*s['start']:o+2*s['end']]
