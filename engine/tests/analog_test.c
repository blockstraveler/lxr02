/* Analog character / variance: hits must vary by a bounded amount, drift must
 * stay small, output must stay finite, and 0/0 must leave the sound untouched.
 * GPL-3.0-only. */
#include <stdio.h>
#include <math.h>
#include "host_engine.h"

/* Strongest spectral peak of x[0..n) between 30 Hz and 4 kHz (Hann window,
 * coarse DFT grid, then a fine search around the best bin). */
static float win[8000];
static double dftMag(const float *x, int n, double hz)
{
  /* rotating phasor instead of sin/cos per sample */
  const double w = 2 * M_PI * hz / 44140.0, cr = cos(w), ci = -sin(w);
  double pr = 1, pi = 0, re = 0, im = 0;
  for (int i = 0; i < n; i++) {
    const double v = win[i] * x[i];
    re += v * pr; im += v * pi;
    const double t = pr * cr - pi * ci; pi = pr * ci + pi * cr; pr = t;
  }
  return re * re + im * im;
}
static double peakHz(const float *x, int n)
{
  if (win[1] == 0) for (int i = 0; i < 8000; i++) win[i] = (float)(0.5 - 0.5 * cos(2 * M_PI * i / 7999));
  double best = 30, bm = -1;
  for (double hz = 30; hz < 1500; hz += 4) { const double m = dftMag(x, n, hz); if (m > bm) { bm = m; best = hz; } }
  double c = best;
  for (double hz = best - 4; hz <= best + 4; hz += 0.05) { const double m = dftMag(x, n, hz); if (m > bm) { bm = m; c = hz; } }
  return c;
}

/* trigger voice, render nb blocks; return the peak frequency of the first
 * 8000 samples (or -1 if the output is not finite) and the RMS */
static int wantPeak = 1;
static double hit(int voice, int nb, double *rmsOut)
{
  static float buf[1 << 16];
  host_engine_noteOn((uint8_t)voice, 63, 110);
  float L[64], R[64], L2[64], R2[64];
  double s = 0; int n = 0;
  for (int b = 0; b < nb; b++) {
    host_engine_render(L, R, L2, R2);
    for (int i = 0; i < 64; i++) {
      const float x = L[i] + R[i] + L2[i] + R2[i];
      if (!isfinite(x)) return -1;
      s += x * x;
      if (n < (int)(sizeof buf / sizeof buf[0])) buf[n++] = x;
    }
  }
  *rmsOut = sqrt(s / (nb * 64));
  return wantPeak ? peakHz(buf, n < 8000 ? n : 8000) : 1.0;
}

#include <stdlib.h>
#include "host_state.h"

#define HITS 24
static unsigned char *pristine;
static void reset(void) { host_state_load(pristine); host_engine_init(); }

/* run HITS hits of `voice`, nb blocks apart, recording frequency and RMS */
static int sequence(int voice, int nb, float character, float variance, int os, double *f, double *r)
{
  reset(); host_engine_seedAnalog(1234); host_engine_setOversampling(os); host_engine_setAnalog(character, variance);
  for (int k = 0; k < HITS; k++) { f[k] = hit(voice, nb, &r[k]); if (f[k] <= 0) return 1; }
  return 0;
}

int main(void)
{
  pristine = malloc(host_state_size()); host_state_save(pristine);
  int fail = 0;
  const int voice = 2;                 /* Drum 3: tonal, mid pitch */
  double f0[HITS], r0[HITS], f[HITS], r[HITS];

  /* variance only, hits 0.35 s apart */
  sequence(voice, 240, 0, 0, 1, f0, r0);
  if (sequence(voice, 240, 0, 1, 1, f, r)) { printf("FAIL: non-finite/silent hit\n"); return 1; }
  double minC = 1e9, maxC = -1e9, minDb = 1e9, maxDb = -1e9;
  for (int k = 0; k < HITS; k++) {
    const double c = 1200 * log2(f[k] / f0[k]), db = 20 * log10(r[k] / r0[k]);
    if (c < minC) minC = c; if (c > maxC) maxC = c;
    if (db < minDb) minDb = db; if (db > maxDb) maxDb = db;
  }
  printf("variance 100%%: pitch %+.1f..%+.1f cents, level %+.2f..%+.2f dB\n", minC, maxC, minDb, maxDb);
  if (maxC - minC < 3 || minC < -25 || maxC > 25 || minDb < -3 || maxDb > 3) { printf("FAIL: variance range\n"); fail = 1; }

  /* character only: slow drift, hits a second apart */
  sequence(voice, 690, 0, 0, 1, f0, r0);
  if (sequence(voice, 690, 1, 0, 1, f, r)) { printf("FAIL: non-finite/silent hit\n"); return 1; }
  minC = 1e9; maxC = -1e9;
  for (int k = 0; k < HITS; k++) {
    const double c = 1200 * log2(f[k] / f0[k]);
    if (c < minC) minC = c; if (c > maxC) maxC = c;
  }
  printf("character 100%%: drift %+.1f..%+.1f cents over %d s\n", minC, maxC, HITS);
  if (maxC - minC < 0.5 || minC < -12 || maxC > 12) { printf("FAIL: drift range\n"); fail = 1; }

  /* everything at once, all voices, with oversampling */
  wantPeak = 0;
  for (int v = 0; v < 7; v++) if (sequence(v, 100, 1, 1, 2, f, r)) { printf("FAIL: voice %d not finite\n", v); fail = 1; }

  /* turned back to 0/0 the engine is exactly the firmware again (RMS compared bit for bit) */
  sequence(voice, 120, 0, 0, 1, f0, r0);
  reset(); host_engine_setAnalog(1, 1); host_engine_setAnalog(0, 0);
  for (int k = 0; k < HITS; k++) { f[k] = hit(voice, 120, &r[k]); if (f[k] != f0[k] || r[k] != r0[k]) { printf("FAIL: 0/0 is not bit-identical\n"); fail = 1; break; } }

  if (!fail) printf("OK: analog character and variance\n");
  return fail;
}
