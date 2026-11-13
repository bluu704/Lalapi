#include "../voice/SingerEngine.h"
#include "WavOut.h"
#include <chrono>
#include <cstdio>
using namespace mint::voice;
int main(){
  const int sr=48000; SingerEngine eng; 
  auto t0=std::chrono::steady_clock::now(); eng.prepare(sr);
  auto t1=std::chrono::steady_clock::now();
  printf("prepare %.1f ms\n", std::chrono::duration<double,std::milli>(t1-t0).count());
  for(int v=0;v<V_Count;v++) printf("comp[%d]=%.3f\n",v,SingerVoice::sharedVowelComp[v]);
  auto lyr=std::make_shared<std::vector<Syllable>>(parseLyrics("la la la la la la la la pi pi pi pi pi pi pi pi ka sa ta na ha ma ya ra wa"));
  printf("syllables %zu\n", lyr->size());
  eng.setLyrics(lyr);
  VoiceParams p; p.mode=2;
  // melody: notes (midi, start beat, length beats) at 150bpm
  struct N{int k; float s,l;}; std::vector<N> mel;
  int seq[]={76,74,72,74,76,76,76,0, 79,79,81,79,76,74,72,74, 72,74,76,77,79,81,83,84,86,84,81};
  float beat=60.f/150; float t=0.2f; 
  for(int k: seq){ if(k) mel.push_back({k,t,beat*0.45f}); t+=beat*0.5f; }
  int total=(int)((t+1.5f)*sr); std::vector<float> L(total),R(total);
  const int B=256; double cpu=0;
  for(int pos=0;pos<total;pos+=B){ int n=std::min(B,total-pos); float ts=(float)pos/sr, te=(float)(pos+n)/sr;
    for(auto&m:mel){ if(m.s>=ts&&m.s<te) eng.noteOn(m.k,0.8f,p); if(m.s+m.l>=ts&&m.s+m.l<te) eng.noteOff(m.k,p);} 
    auto a=std::chrono::steady_clock::now(); eng.render(&L[pos],&R[pos],n,p); auto b=std::chrono::steady_clock::now(); cpu+=std::chrono::duration<double>(b-a).count(); }
  float pk=0; double rms=0; int nan=0; for(int i=0;i<total;i++){ if(!std::isfinite(L[i])) nan++; pk=std::max(pk,std::abs(L[i])); rms+=L[i]*L[i]; }
  printf("peak %.3f rms %.4f nan %d cpu %.2f%% realtime\n",pk,std::sqrt(rms/total),nan,100*cpu/((double)total/sr));
  writeWav("out/voice_melody.wav",L,R,sr);
}
