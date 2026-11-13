#include "../piano/PianoEngine.h"
#include "WavOut.h"
#include <chrono>
#include <cstdio>
#include <string>
using namespace mint::piano;
int main(int argc,char**argv){ const int sr=48000; PianoEngine e; e.prepare(sr); PianoParams p; p.model=argc>1?atoi(argv[1]):0;
 struct N{int k; float s,l,v;}; std::vector<N> notes;
 int ch[3][4]={{48,55,64,67},{45,52,60,64},{41,48,57,65}}; float t=0.1f;
 for(auto&c:ch){ for(int k:c) notes.push_back({k,t,0.9f,0.6f}); t+=1.0f; }
 int mel[]={72,74,76,79,84,88,91,96,100,105}; for(int k:mel){ notes.push_back({k,t,0.25f,0.85f}); t+=0.22f; }
 notes.push_back({21,t,2.0f,0.9f}); notes.push_back({33,t,2.0f,0.9f}); t+=2.2f;
 for(int i=0;i<6;i++) notes.push_back({60,t+i*0.15f,0.1f,0.2f+i*0.15f});
 // big pedal chord for CPU
 float tp=t+1.2f; for(int k=36;k<=96;k+=3) notes.push_back({k,tp,3.0f,0.7f});
 int total=(int)((tp+4.5f)*sr); std::vector<float> L(total),R(total); double cpu=0; int maxV=0;
 for(int pos=0;pos<total;pos+=256){ int n=std::min(256,total-pos); float ts=(float)pos/sr, te=(float)(pos+n)/sr;
   for(auto&m:notes){ if(m.s>=ts&&m.s<te) e.noteOn(m.k,m.v,p); if(m.s+m.l>=ts&&m.s+m.l<te) e.noteOff(m.k,p);} 
   auto a=std::chrono::steady_clock::now(); e.render(&L[pos],&R[pos],n); cpu+=std::chrono::duration<double>(std::chrono::steady_clock::now()-a).count(); maxV=std::max(maxV,e.activeVoices.load()); }
 float pk=0; double rms=0; int nan=0; for(int i=0;i<total;i++){ if(!std::isfinite(L[i])) nan++; pk=std::max(pk,std::abs(L[i])); rms+=L[i]*L[i]; }
 printf("model %d (%s): peak %.3f rms %.4f nan %d cpu %.2f%% maxVoices %d\n",p.model,models()[p.model].name,pk,std::sqrt(rms/total),nan,100*cpu/((double)total/sr),maxV);
 writeWav(("out/piano_m"+std::to_string(p.model)+".wav").c_str(),L,R,sr);
}
