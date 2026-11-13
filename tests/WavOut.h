#pragma once
#include <cstdio>
#include <vector>
#include <cstdint>
#include <cmath>
inline void writeWav(const char* path, const std::vector<float>& L, const std::vector<float>& R, int sr){
  FILE* f=fopen(path,"wb"); if(!f) return; uint32_t n=(uint32_t)L.size(); uint32_t data=n*4;
  auto w32=[&](uint32_t v){fwrite(&v,4,1,f);}; auto w16=[&](uint16_t v){fwrite(&v,2,1,f);};
  fwrite("RIFF",1,4,f); w32(36+data); fwrite("WAVEfmt ",1,8,f); w32(16); w16(1); w16(2); w32(sr); w32(sr*4); w16(4); w16(16);
  fwrite("data",1,4,f); w32(data);
  for(uint32_t i=0;i<n;i++){ for(float v: {L[i],R[i]}){ float c=v<-1?-1:(v>1?1:v); int16_t s=(int16_t)lrintf(c*32767); fwrite(&s,2,1,f);} }
  fclose(f);
}
