#include "../piano/PianoEngine.h"
#include "WavOut.h"
#include <cstdio>
#include <string>
using namespace mint::piano;
int main(int argc,char**argv){ const int sr=48000; PianoEngine e; e.prepare(sr); PianoParams p; p.model=argc>1?atoi(argv[1]):0; float vel=argc>2?atof(argv[2]):0.7f;
 int lo=21,hi=108; float step=0.5f; int total=(int)(((hi-lo+1)*step+2)*sr); std::vector<float> L(total),R(total);
 for(int pos=0;pos<total;pos+=256){ int n=std::min(256,total-pos); float ts=(float)pos/sr, te=(float)(pos+n)/sr;
  for(int k=lo;k<=hi;k++){ float s=(k-lo)*step; if(s>=ts&&s<te) e.noteOn(k,vel,p); if(s+0.4f>=ts&&s+0.4f<te) e.noteOff(k,p);} e.render(&L[pos],&R[pos],n);} 
 writeWav(("out/scale_m"+std::to_string(p.model)+".wav").c_str(),L,R,sr);}
