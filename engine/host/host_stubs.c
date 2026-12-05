/*
 * host_stubs.c - desktop replacements for firmware modules that the sound
 * engine calls but which belong to the hardware UI, sequencer or I/O.
 *
 * Part of a modified version of the LXR firmware (GPL-3.0-only). This is
 * not official Erica Synths software.
 */
#include <stdint.h>
#include <string.h>
#include "stm32f7xx_hal.h"
#include "menu/menu.h"
#include "Soundengine/Sequencer/sequencer.h"
#include "Soundengine/Sequencer/clockSync.h"
#include "Soundengine/MIDI/MidiMessages.h"
#include "Soundengine/MIDI/Uart.h"
#include "Soundengine/USB/usb_manager.h"
#include "IO/adcPots.h"
#include "host_engine.h"
#include "main.h"

GPIO_TypeDef host_gpio[5] = {           /* all output jacks "plugged" */
	{ 0xFFFFFFFFu, 0, 0 }, { 0xFFFFFFFFu, 0, 0 }, { 0xFFFFFFFFu, 0, 0 },
	{ 0xFFFFFFFFu, 0, 0 }, { 0xFFFFFFFFu, 0, 0 } };
FPU_Type     host_fpu;
DWT_Type     host_dwt;
RNG_HandleTypeDef hrng;
volatile uint32_t systick_ticks;

uint8_t activeParameters[NUM_PARAMS];
uint8_t menu_activePage = 0;          /* never SEQ_PAGE / FX_MODE_PAGE on the host */
uint8_t frontParser_activeTrack = 0;
PatternSet seq_patternSet;

/* ---- host-controlled values -------------------------------------------- */
static float    s_faderVolume[7] = {1,1,1,1,1,1,1};
static uint32_t s_rng = 0x12345678u;
static uint8_t  s_muted[8];

void  host_setFaderVolume(uint8_t idx, float v) { if (idx < 7) s_faderVolume[idx] = v; }
float adc_getFaderVolume(uint8_t idx)          { return idx < 7 ? s_faderVolume[idx] : 1.f; }

/* xorshift32 stands in for the STM32 hardware RNG */
uint32_t HAL_RNG_GetRandomNumber(RNG_HandleTypeDef *h) {
	(void)h;
	s_rng ^= s_rng << 13; s_rng ^= s_rng >> 17; s_rng ^= s_rng << 5;
	return s_rng;
}
uint32_t HAL_GetTick(void)           { return systick_ticks; }
uint32_t HAL_RCC_GetHCLKFreq(void)   { return 216000000u; }
void     HAL_Delay(uint32_t ms)      { (void)ms; }

/* ---- UI / menu: no display on the host ---------------------------------- */
uint8_t menu_getActiveVoice(void)                     { return 0; }
uint8_t menu_getSubPage(void)                         { return 0; }
uint8_t menu_getViewedPattern(void)                   { return 0; }
void    menu_repaint(void)                            {}
void    menu_switchSubPage(uint8_t p, uint8_t t)      { (void)p; (void)t; }

/* ---- sequencer: the host DAW is the sequencer ---------------------------- */
uint16_t seq_getBpm(void)                             { return 120; }
uint8_t  seq_getExtSync(void)                         { return 1; }
uint8_t  seq_isRunning(void)                          { return 0; }
void     seq_setRunning(uint8_t r)                    { (void)r; }
void     seq_sync(void)                               {}
void     seq_setNextPattern(const uint8_t p)          { (void)p; }
void     seq_setMute(uint8_t t, uint8_t m)            { if (t < 8) s_muted[t] = m; }
uint8_t  seq_isTrackMuted(uint8_t t)                  { return t < 8 ? s_muted[t] : 0; }
void     seq_addNote(uint8_t t, uint8_t v, uint8_t n) { (void)t; (void)v; (void)n; }
void     seq_recordAutomation(uint8_t v, uint8_t d, uint8_t val) { (void)v; (void)d; (void)val; }
void     seq_midiNoteOff(uint8_t c)                   { (void)c; }
void     seq_sendMidiNoteOn(const uint8_t c, const uint8_t n, const uint8_t v) { (void)c; (void)n; (void)v; }
void     sync_midiResetPosition(void)                 {}
void     sync_midiStartStop(uint8_t s)                { (void)s; }

/* ---- serial / USB MIDI out: discarded --------------------------------- */
void uart_sendFrontpanelByte(uint8_t d) { (void)d; }
void uart_sendMidi(MidiMsg m)           { (void)m; }
void usb_sendMidi(MidiMsg m)            { (void)m; }

/* Out 2 = DAC2 jacks (switch_l2/r2). When the host has no second output bus,
 * "unplug" them so the firmware's own fallback routes everything to main. */
void host_setOut2Connected(int connected)
{
	if (connected) { switch_l2_GPIO_Port->IDR |=  (switch_l2_Pin | switch_r2_Pin); }
	else           { switch_l2_GPIO_Port->IDR &= ~(uint32_t)(switch_l2_Pin | switch_r2_Pin); }
}

/* ---- multichannel output (see HOST_MIX in mixer.c) ---------------------- */
static uint8_t s_voiceTapOn[6];
static float   s_voiceOut[6][2][OUTPUT_DMA_SIZE];

void host_setVoiceOutput(uint8_t voice, int enabled) { if (voice < 6) s_voiceTapOn[voice] = (uint8_t)(enabled != 0); }

int host_voiceTap(uint8_t voice, float panL, float panR, const int16_t *data)
{
	if (voice >= 6 || !s_voiceTapOn[voice]) return 0;
	for (int i = 0; i < OUTPUT_DMA_SIZE; i++) {
		s_voiceOut[voice][0][i] = data[i] * panL * (1.f / 32768.f);
		s_voiceOut[voice][1][i] = data[i] * panR * (1.f / 32768.f);
	}
	return 1;
}

void host_copyVoiceOutput(uint8_t voice, float *l, float *r)
{
	if (voice >= 6) return;
	if (!s_voiceTapOn[voice]) { memset(l, 0, sizeof(float) * OUTPUT_DMA_SIZE); memset(r, 0, sizeof(float) * OUTPUT_DMA_SIZE); return; }
	memcpy(l, s_voiceOut[voice][0], sizeof(float) * OUTPUT_DMA_SIZE);
	memcpy(r, s_voiceOut[voice][1], sizeof(float) * OUTPUT_DMA_SIZE);
}
