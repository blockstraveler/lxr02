/*
 * host_os.h - optional oversampling of the drum voices (host build only).
 *
 * With a factor N > 1 the per-voice synthesis (oscillators, transients, filter,
 * amp, drive) runs at N x the firmware rate, and each voice is decimated back to
 * the firmware rate before the mixer. Envelopes, LFOs, modulation, the mixer and
 * the FX bus keep running at the firmware rate and block timing, so timing,
 * delay and reverb are unchanged; only aliasing in the voices is reduced.
 * GPL-3.0-only. Not part of the original firmware.
 */
#ifndef HOST_OS_H
#define HOST_OS_H
#include <stdint.h>

#define HOST_OS_MAX 4

extern int host_osFactor;          /* 1, 2 or 4 (part of the swapped engine state) */
extern int host_osInSync;          /* 1 while a voice's per-sample block is rendered */
extern int host_osBaseRateOverride;/* 1 while setting up a firmware-rate oscillator (ring mod) */

/* Oscillator phase increments: the rate the oscillator is evaluated at. */
static inline float host_osOscRate(float baseRate)
{
	return host_osBaseRateOverride ? baseRate : baseRate * (float)host_osFactor;
}
/* One-pole smoothing coefficient, corrected for the voice rate while oversampling. */
double host_osOnePoleCoef(double r);
/* N*64 voice samples in, 64 firmware-rate samples out. */
void host_osDecimate(int voice, const int16_t *in, int16_t *out);
void host_osReset(void);

#endif
