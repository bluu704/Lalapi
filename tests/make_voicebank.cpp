// Builds a synthetic UTAU CV voicebank (Shift-JIS oto.ini) for testing the loader / PSOLA engine.
#include "../voice/SingerEngine.h"
#include <cstdio>
#include <string>
#include <fstream>
using namespace mint::voice;
static void writeMono16(const std::string& path,const std::vector<float>& x,int sr){ FILE*f=fopen(path.c_str(),"wb"); uint32_t n=x.size(),d=n*2;
 auto w32=[&](uint32_t v){fwrite(&v,4,1,f);}; auto w16=[&](uint16_t v){fwrite(&v,2,1,f);};
 fwrite("RIFF",1,4,f); w32(36+d); fwrite("WAVEfmt ",1,8,f); w32(16); w16(1); w16(1); w32(sr); w32(sr*2); w16(2); w16(16); fwrite("data",1,4,f); w32(d);
 for(float v:x){ int16_t s=(int16_t)lrintf(std::max(-1.f,std::min(1.f,v))*32767); fwrite(&s,2,1,f);} fclose(f);}
int main(int argc,char**argv){ std::string dir=argv[1]; const int sr=44100;
 const char* kana[]={"あ","い","う","え","お","か","き","く","け","こ","さ","し","す","せ","そ","た","ち","つ","て","と","な","に","ぬ","ね","の","は","ひ","ふ","へ","ほ","ま","み","む","め","も","や","ゆ","よ","ら","り","る","れ","ろ","わ","ん","が","ぎ","ぐ","げ","ご","ざ","じ","ず","ぜ","ぞ","だ","で","ど","ば","び","ぶ","べ","ぼ","ぱ","ぴ","ぷ","ぺ","ぽ"};
 std::string oto;
 int idx=0;
 for(const char* k: kana){
   auto syl=parseLyrics(k); if(syl.empty()) continue;
   SingerEngine e; e.prepare(sr); auto ly=std::make_shared<std::vector<Syllable>>(syl); e.setLyrics(ly);
   VoiceParams p; p.mode=1; p.size=1.08f; p.vibDepth=0; p.scoop=0; p.humanize=0.2f; p.release=80;
   int total=(int)(1.1*sr); std::vector<float> L(total),R(total);
   int on=(int)(0.15*sr), off=(int)(0.95*sr);
   for(int pos=0;pos<total;pos+=256){ int n=std::min(256,total-pos); if(on>=pos&&on<pos+n) e.noteOn(60,0.8f,p); if(off>=pos&&off<pos+n) e.noteOff(60,p); e.render(&L[pos],&R[pos],n,p);} 
   for(auto&v:L) v*=1.6f;
   std::string fn="cv"+std::to_string(idx++)+".wav";
   writeMono16(dir+"/"+fn,L,sr);
   // offset 100ms, consonant 150ms, cutoff -800ms (length), preutter 60, overlap 20
   oto+=fn+"="+k+",100,150,-800,60,20\r\n";
 }
 std::ofstream(dir+"/oto_utf8.txt",std::ios::binary)<<oto;
 std::ofstream(dir+"/character.txt",std::ios::binary)<<"name=Test Voice\r\nauthor=Mintleaf\r\n";
 printf("generated %d samples\n",idx);
}
