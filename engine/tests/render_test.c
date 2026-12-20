/* Offline smoke test: triggers each voice of the ported engine and writes a WAV. GPL-3.0-only. */
#include <stdio.h>
#include <stdint.h>
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include "host_engine.h"

static void wr32(FILE*f,uint32_t v){fwrite(&v,4,1,f);} static void wr16(FILE*f,uint16_t v){fwrite(&v,2,1,f);}
int main(int argc, char** argv){
  const char* path = argc>1?argv[1]:"render.wav";
  host_engine_init();
  if(argc>2) host_engine_setOversampling(atoi(argv[2]));
  const int blocksPerHit = 260;   /* ~0.38 s */
  const int nVoices = 7, nBlocks = blocksPerHit*nVoices;
  const int n = nBlocks*HOST_ENGINE_BLOCK;
  static int16_t pcm[2*64*260*7];
  float L[64],R[64],L2[64],R2[64];
  double peak[7]={0}, sumsq[7]={0}; int nans=0;
  for(int b=0;b<nBlocks;b++){
    if(b%blocksPerHit==0) host_engine_noteOn((uint8_t)(b/blocksPerHit), 63, 100);
    host_engine_render(L,R,L2,R2);
    for(int i=0;i<64;i++){
      float l=L[i]+L2[i], r=R[i]+R2[i];
      if(isnan(l)||isnan(r)) nans++;
      int v=b/blocksPerHit; double a=fabs(l)>fabs(r)?fabs(l):fabs(r); if(a>peak[v])peak[v]=a; sumsq[v]+=l*l+r*r;
      int idx=(b*64+i)*2; pcm[idx]=(int16_t)(fmaxf(-1,fminf(1,l))*32767); pcm[idx+1]=(int16_t)(fmaxf(-1,fminf(1,r))*32767);
    }
  }
  FILE*f=fopen(path,"wb"); fwrite("RIFF",1,4,f); wr32(f,36+n*4); fwrite("WAVEfmt ",1,8,f); wr32(f,16); wr16(f,1); wr16(f,2); wr32(f,44140); wr32(f,44140*4); wr16(f,4); wr16(f,16); fwrite("data",1,4,f); wr32(f,n*4); fwrite(pcm,4,n,f); fclose(f);
  const char* names[7]={"drum1","drum2","drum3","snare","cymbal","hh closed","hh open"};
  int silent=0;
  for(int v=0;v<7;v++){ printf("%-10s peak %.3f rms %.4f\n",names[v],peak[v],sqrt(sumsq[v]/(blocksPerHit*64*2))); if(peak[v]<0.001) silent++; }
  printf("nans %d\n",nans);
  return (nans||silent)?1:0;
}
