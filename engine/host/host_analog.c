/*
 * host_analog.c - see host_analog.h. GPL-3.0-only. Not part of the original firmware.
 */
#include <math.h>
#include "host_analog.h"
#include "Soundengine/DSPAudio/DrumVoice.h"
#include "Soundengine/DSPAudio/Snare.h"
#include "Soundengine/DSPAudio/HiHat.h"
#include "Soundengine/DSPAudio/CymbalVoice.h"
#include "Soundengine/DSPAudio/Oscillator.h"

/* Full-scale amounts (knob at 100 %). */
#define DRIFT_CENTS      7.0f   /* slow pitch wander, +- */
#define DRIFT_CUTOFF     0.06f  /* slow cutoff wander, +- fraction */
#define VAR_CENTS        18.0f  /* per-hit pitch, +- */
#define VAR_CUTOFF       0.10f  /* per-hit cutoff, +- fraction */
#define VAR_DB           1.5f   /* per-hit level, +- dB */

#define NV 6
int host_anActive = 0;
static float s_character, s_variance;
static uint32_t s_rng = 0x2545F491u;
/* drift: mean-reverting random walk smoothed by a one-pole, per voice */
static float s_walkP[NV], s_driftP[NV], s_walkC[NV], s_driftC[NV];
/* per-hit offsets */
static float s_hitCents[NV], s_hitCut[NV], s_hitGain[NV] = { 1, 1, 1, 1, 1, 1 };
/* resulting multipliers for this block */
static float s_pitchMul[NV] = { 1, 1, 1, 1, 1, 1 }, s_cutMul[NV] = { 1, 1, 1, 1, 1, 1 };

void host_analog_seed(uint32_t seed) { s_rng = seed ? seed : 0x2545F491u; }

static float rnd(void)   /* uniform -1..1 */
{
	s_rng ^= s_rng << 13; s_rng ^= s_rng >> 17; s_rng ^= s_rng << 5;
	return (float)(s_rng >> 8) * (2.f / 16777216.f) - 1.f;
}
static float rndTri(void) { return 0.5f * (rnd() + rnd()); }   /* favours small offsets */

static void update(int v)
{
	const float cents = s_character * DRIFT_CENTS * s_driftP[v] + s_hitCents[v];
	s_pitchMul[v] = exp2f(cents / 1200.f);
	s_cutMul[v]   = (1.f + s_character * DRIFT_CUTOFF * s_driftC[v]) * (1.f + s_hitCut[v]);
}

void host_analog_set(float character, float variance)
{
	character = character < 0 ? 0 : character > 1 ? 1 : character;
	variance  = variance  < 0 ? 0 : variance  > 1 ? 1 : variance;
	const int was = host_anActive;
	s_character = character; s_variance = variance;
	host_anActive = (character > 0 || variance > 0);
	if (!host_anActive && was) {
		for (int v = 0; v < NV; v++) {
			s_hitCents[v] = s_hitCut[v] = 0; s_hitGain[v] = 1;
			s_pitchMul[v] = s_cutMul[v] = 1;
		}
	}
	if (variance == 0)
		for (int v = 0; v < NV; v++) { s_hitCents[v] = s_hitCut[v] = 0; s_hitGain[v] = 1; }
}

void host_analog_onTrigger(int engineVoice)
{
	if (!host_anActive || s_variance <= 0) return;
	const int v = engineVoice > 5 ? 5 : engineVoice;
	if (v < 0) return;
	s_hitCents[v] = s_variance * VAR_CENTS * rndTri();
	s_hitCut[v]   = s_variance * VAR_CUTOFF * rndTri();
	s_hitGain[v]  = powf(10.f, s_variance * VAR_DB * rndTri() / 20.f);
	update(v);
}

void host_analog_tick(void)
{
	if (!host_anActive) return;
	/* block rate is ~690 Hz; the walk wanders on a time scale of seconds */
	for (int v = 0; v < NV; v++) {
		/* mean-reverting walk: ~2 s time constant, standard deviation ~0.35 */
		s_walkP[v] += 0.0228f * (rnd() - 0.031f * s_walkP[v]);
		s_walkC[v] += 0.0228f * (rnd() - 0.031f * s_walkC[v]);
		s_driftP[v] += 0.01f * (s_walkP[v] - s_driftP[v]);
		s_driftC[v] += 0.01f * (s_walkC[v] - s_driftC[v]);
		if (s_driftP[v] > 1) s_driftP[v] = 1; else if (s_driftP[v] < -1) s_driftP[v] = -1;
		if (s_driftC[v] > 1) s_driftC[v] = 1; else if (s_driftC[v] < -1) s_driftC[v] = -1;
		update(v);
	}
	/* the snare, cymbal and hat oscillators only recompute their phase step when
	 * a parameter changes, so refresh them here (the drum voices do it every block) */
	osc_setFreq(&snareVoice.osc);   osc_setFreq(&snareVoice.noiseOsc);
	osc_setFreq(&cymbalVoice.osc);  osc_setFreq(&cymbalVoice.modOsc); osc_setFreq(&cymbalVoice.modOsc2);
	osc_setFreq(&hatVoice.osc);     osc_setFreq(&hatVoice.modOsc);    osc_setFreq(&hatVoice.modOsc2);
}

static int voiceOfOsc(const void *o)
{
	for (int v = 0; v < 3; v++)
		if (o == &voiceArray[v].osc || o == &voiceArray[v].modOsc) return v;
	if (o == &snareVoice.osc || o == &snareVoice.noiseOsc) return 3;
	if (o == &cymbalVoice.osc || o == &cymbalVoice.modOsc || o == &cymbalVoice.modOsc2) return 4;
	if (o == &hatVoice.osc || o == &hatVoice.modOsc || o == &hatVoice.modOsc2) return 5;
	return -1;   /* e.g. the ring modulator on the FX bus */
}

float host_analog_pitchMul(const void *osc)
{
	if (!host_anActive) return 1.f;
	const int v = voiceOfOsc(osc);
	return v < 0 ? 1.f : s_pitchMul[v];
}

float host_analog_cutoffMul(const void *filter)
{
	if (!host_anActive) return 1.f;
	for (int v = 0; v < 3; v++) if (filter == &voiceArray[v].filter) return s_cutMul[v];
	if (filter == &snareVoice.filter)  return s_cutMul[3];
	if (filter == &cymbalVoice.filter) return s_cutMul[4];
	if (filter == &hatVoice.filter)    return s_cutMul[5];
	return 1.f;
}

void host_analog_applyGain(int v, int16_t *buf, int n)
{
	if (!host_anActive || s_hitGain[v] == 1.f) return;
	const float g = s_hitGain[v];
	for (int i = 0; i < n; i++) {
		const float x = buf[i] * g;
		buf[i] = (int16_t)(x > 32767.f ? 32767 : x < -32768.f ? -32768 : x);
	}
}
