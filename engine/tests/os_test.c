/* Voice oversampling: at 2x and 4x the tonal voices must keep their pitch,
 * envelope timing and level (only aliasing may change), output must stay finite,
 * and switching the factor while voices ring must not blow up. GPL-3.0-only. */
#include <stdio.h>
#include <math.h>
#include "host_engine.h"

#define NB 260
static double env[3][NB];   /* per-block RMS for factor 1, 2, 4 */
static double zc[3];        /* zero crossings (pitch proxy) */

static int render_voice(int voice, int slot, int factor)
{
  host_engine_init();
  host_engine_setOversampling(factor);
  host_engine_noteOn((uint8_t)voice, 63, 110);
  float L[64], R[64], L2[64], R2[64], last = 0;
  int bad = 0; zc[slot] = 0;
  for (int b = 0; b < NB; b++) {
    host_engine_render(L, R, L2, R2);
    double s = 0;
    for (int i = 0; i < 64; i++) {
      float x = L[i] + R[i] + L2[i] + R2[i];
      if (!isfinite(x)) bad = 1;
      s += x * x;
      if ((x > 0) != (last > 0) && b < 60) zc[slot]++;
      last = x;
    }
    env[slot][b] = sqrt(s / 64);
  }
  return bad;
}

int main(void)
{
  const char *names[] = { "drum1", "drum2", "drum3", "snare", "cymbal" };
  int fail = 0;
  for (int v = 0; v < 5; v++) {
    const int f[3] = { 1, 2, 4 };
    for (int k = 0; k < 3; k++) if (render_voice(v, k, f[k])) { printf("FAIL %s x%d: non-finite output\n", names[v], f[k]); fail = 1; }
    for (int k = 1; k < 3; k++) {
      double e0 = 0, e1 = 0, worst = 0;
      for (int b = 0; b < NB; b++) {
        e0 += env[0][b] * env[0][b]; e1 += env[k][b] * env[k][b];
        if (env[0][b] > 0.01) { double d = fabs(20 * log10((env[k][b] + 1e-9) / env[0][b])); if (d > worst) worst = d; }
      }
      const double lvl = 10 * log10(e1 / e0);
      const double pitch = zc[k] / (zc[0] > 0 ? zc[0] : 1);
      printf("%-7s x%d: level %+.2f dB, worst block %.2f dB, zero-crossing ratio %.3f\n", names[v], f[k], lvl, worst, pitch);
      /* tonal drums: pitch and envelope must match block for block. Snare and
       * cymbal contain noise / dense FM, so only their overall level is compared. */
      if (fabs(lvl) > 1.5 || (v < 3 && (worst > 1.5 || fabs(pitch - 1) > 0.01))) { printf("FAIL\n"); fail = 1; }
    }
  }
  /* switch factors while everything rings */
  host_engine_init();
  for (int v = 0; v < 7; v++) host_engine_noteOn((uint8_t)v, 63, 127);
  float L[64], R[64], L2[64], R2[64];
  for (int b = 0; b < 300; b++) {
    if (b % 25 == 0) host_engine_setOversampling((int[]){ 1, 2, 4 }[(b / 25) % 3]);
    host_engine_render(L, R, L2, R2);
    for (int i = 0; i < 64; i++) if (!isfinite(L[i] + R[i] + L2[i] + R2[i]) || fabsf(L[i]) > 4) { printf("FAIL: switching factor\n"); return 1; }
  }
  if (!fail) printf("OK: oversampling keeps pitch, timing and level\n");
  return fail;
}
