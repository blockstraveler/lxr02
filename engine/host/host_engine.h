/*
 * host_engine.h - C API around the ported LXR firmware sound engine.
 * GPL-3.0-only. Modified version of the LXR firmware; not official Erica Synths software.
 */
#ifndef HOST_ENGINE_H
#define HOST_ENGINE_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

#define HOST_ENGINE_BLOCK 64          /* samples per engine block (OUTPUT_DMA_SIZE) */
#define HOST_ENGINE_FS    44140.0     /* the firmware's real internal sample rate */

void  host_engine_init(void);
/* Render one block of HOST_ENGINE_BLOCK stereo frames for both outputs. Float, +-1 range. */
void  host_engine_render(float *mainL, float *mainR, float *out2L, float *out2R);
void  host_engine_noteOn(uint8_t voice, uint8_t note, uint8_t velocity);
/* Raw MIDI-style message into the firmware's parser (status incl. channel nibble). */
void  host_engine_midi(uint8_t status, uint8_t d1, uint8_t d2);
void  host_engine_setParam(uint16_t paramNumber, uint8_t value);
uint8_t host_engine_getParam(uint16_t paramNumber);
void  host_engine_loadKit(const uint8_t *params);
void  host_engine_loadInitKit(void);
void  host_engine_setFaderVolume(uint8_t idx, float v);
void  host_setFaderVolume(uint8_t idx, float v);
void  host_setOut2Connected(int connected);
/* 0: no second output bus, firmware reroutes "Out 2" voices to main */
void  host_engine_setOut2Connected(int connected);
const void *host_engine_voiceStatePtr(void);
/* Multichannel out: route engine voice 0-5 (hats share 5) to its own output,
 * bypassing main/out 2/FX. After host_engine_render, copy that block out. */
/* Voice oversampling: 1 (off, bit-identical to the firmware), 2 or 4. The voices'
 * per-sample DSP runs at factor x HOST_ENGINE_FS and is decimated back; block
 * size, timing and the FX bus are unchanged. */
void  host_engine_setOversampling(int factor);
int   host_engine_getOversampling(void);
/* Analog behaviour, 0..1 each (0 = off, bit-identical to the firmware).
 * character: slow per-voice pitch/cutoff drift; variance: random pitch, cutoff
 * and level offset on every hit. Seed differently per instance. */
void  host_engine_setAnalog(float character, float variance);
void  host_engine_seedAnalog(uint32_t seed);
void  host_setVoiceOutput(uint8_t voice, int enabled);
void  host_copyVoiceOutput(uint8_t voice, float *l, float *r);

#ifdef __cplusplus
}
#endif
#endif
