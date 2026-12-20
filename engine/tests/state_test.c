/* Verifies that two engine "instances" kept via host_state snapshots are fully
 * independent and bit-identical to a single uninterrupted engine. GPL-3.0-only. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "host_engine.h"
#include "host_state.h"

#define NB 400
static float ref[NB*64], a[NB*64];
static void run(float* dst, int b){ float L[64],R[64],L2[64],R2[64]; host_engine_render(L,R,L2,R2); for(int i=0;i<64;i++) dst[b*64+i]=L[i]+R[i]+L2[i]+R2[i]; }

int main(void){
  size_t n = host_state_size();
  printf("state size: %zu bytes\n", n);
  if (n < 100000 || !host_state_contains(host_engine_voiceStatePtr())) { printf("FAIL: engine state not in host sections\n"); return 1; }
  unsigned char *pristine = malloc(n), *sA = malloc(n), *sB = malloc(n);
  host_state_save(pristine);

  /* reference: one engine, kick at block 0 */
  host_engine_init(); host_engine_noteOn(0, 63, 127);
  for (int b=0;b<NB;b++) run(ref,b);

  /* instance A: same as reference; instance B: snare hits + param changes, interleaved */
  host_state_load(pristine); host_engine_init(); host_engine_noteOn(0,63,127); host_state_save(sA);
  host_state_load(pristine); host_engine_init(); host_engine_setOversampling(4); host_state_save(sB); /* B oversampled, A not */
  float junk[NB*64];
  for (int b=0;b<NB;b++){
    host_state_load(sA); run(a,b); host_state_save(sA);
    host_state_load(sB); if(b%7==0) host_engine_noteOn(3,63,127); host_engine_setParam(b%100, (unsigned char)(b*13)); run(junk,b); host_state_save(sB);
  }
  if (memcmp(ref, a, sizeof ref) != 0) { printf("FAIL: instances interfere\n"); return 1; }
  printf("OK: interleaved instance output is bit-identical to a solo engine\n");
  return 0;
}
