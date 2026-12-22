/*
 * host_analog.h - optional "analog" behaviour for the host build (Tincture plugin).
 *
 *  character: slow, independent pitch and filter-cutoff drift per voice (like
 *             free-running analog oscillators warming up); the plugin also adds
 *             a gentle output saturation.
 *  variance:  every hit gets a small random offset of pitch, cutoff and level,
 *             so repeated hits are never identical.
 *
 * Both default to 0, where nothing changes and the output is bit-identical to
 * the firmware. GPL-3.0-only. Not part of the original firmware.
 */
#ifndef HOST_ANALOG_H
#define HOST_ANALOG_H
#include <stdint.h>

extern int host_anActive;   /* 1 when character or variance is above 0 */

void  host_analog_set(float character, float variance);   /* 0..1 each */
void  host_analog_seed(uint32_t seed);                    /* different per instance */
void  host_analog_onTrigger(int engineVoice);             /* 0..6, hats share voice 5 */
void  host_analog_tick(void);                             /* once per engine block */
/* multipliers looked up by the oscillator / filter code (1 when inactive) */
float host_analog_pitchMul(const void *osc);
float host_analog_cutoffMul(const void *filter);
void  host_analog_applyGain(int voice, int16_t *buf, int n);

#endif
