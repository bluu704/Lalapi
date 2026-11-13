#include "../common/dsp/PitchTracker.h"
#include <cstdio>
#include <vector>
using namespace mint;
// Karplus-Strong guitar pluck
std::vector<float> pluck(float hz,int sr,float dur,float amp,uint32_t seed){ int n=(int)(dur*sr); std::vector<float> o(n); int N=(int)(sr/hz); std::vector<float> buf(N); Rng r; r.seed(seed); for(auto&b:buf) b=r.bi()*amp; int p=0; float last=0;
 for(int i=0;i<n;i++){ float v=buf[p]; int q=(p+1)%N; float nv=0.996f*0.5f*(buf[p]+buf[q]); buf[p]=nv; p=q; o[i]=v; } return o; }
int main(){ int sr=48000; std::vector<float> sig(sr*8,0.f);
 struct N{float hz,t,dur,amp;}; std::vector<N> notes={{82.4f,0.2f,0.8f,0.5f},{110,1.1f,0.5f,0.3f},{146.8f,1.7f,0.4f,0.4f},{196,2.2f,0.3f,0.2f},{196,2.55f,0.3f,0.25f},{329.6f,3.0f,0.6f,0.3f},{440,3.7f,0.5f,0.15f},{659.3f,4.3f,0.5f,0.1f},{987.8f,5.0f,0.6f,0.1f}};
 uint32_t sd=1; for(auto&nn:notes){ auto p=pluck(nn.hz,sr,nn.dur,nn.amp,sd++); int s0=(int)(nn.t*sr); for(size_t i=0;i<p.size()&&s0+i<sig.size();i++) sig[s0+i]+=p[i]*(i>p.size()-2400? (p.size()-i)/2400.f:1.f);}
 Rng nz; for(auto&s:sig) s+=nz.bi()*0.0005f;
 PitchTracker t; t.prepare(sr); t.setParams(-45,0.5f); std::vector<PitchTracker::Event> ev;
 for(int pos=0;pos<(int)sig.size();pos+=256){ ev.clear(); t.process(&sig[pos],256,ev); for(auto&e:ev){ const char* nm[]={"ON","OFF","CHG","REPLUCK"}; printf("%.3fs %-7s pitch %.2f vel %.2f\n",(pos+e.sampleOffset)/(float)sr,nm[e.type],e.pitch,e.velocity);} }
 printf("expected midi: 40 45 50 55 55 64 69 76 83\n");
}
