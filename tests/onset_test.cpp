#include "../voice/SingerEngine.h"
#include <cstdio>
using namespace mint::voice;
int main(int argc,char**argv){ const int sr=48000; SingerEngine e; e.prepare(sr);
 auto ly=std::make_shared<std::vector<Syllable>>(parseLyrics(argc>1?argv[1]:"a")); e.setLyrics(ly);
 VoiceParams p; p.mode=2; p.scoop=0; p.punch=0; p.humanize=0; p.vibDepth=0; p.attack=12; p.body=0.6f; p.bright=0.3f; p.size=1.1f; p.tension=0.48f; p.breath=0.14f;
 int total=256*94; std::vector<float> L(total),R(total);
 for(int pos=0;pos<total;pos+=256){ if(pos==0) e.noteOn(67,0.8f,p); e.render(&L[pos],&R[pos],256,p);} 
 mint::Biquad hp; hp.set(mint::Biquad::HighPass,5000,0.7f,0,sr); 
 // HF peak per 10ms window
 for(int w=0;w<20;w++){ float pk=0,full=0; for(int i=w*480;i<(w+1)*480;i++){ float h=hp.process(L[i]); pk=std::max(pk,std::abs(h)); full=std::max(full,std::abs(L[i]));} printf("%3dms HF %.4f full %.3f\n",w*10,pk,full);} }
