/*
 * host_engine.c - drives the ported LXR firmware sound engine on a desktop
 * computer: init, kit loading, note triggering and block rendering.
 *
 * Modified version of the LXR firmware, GPL-3.0-only. Not official Erica
 * Synths software. Logic adapted from Soundengine.c and presetManager.c.
 */
#include <string.h>
#include "host_engine.h"
#include "Soundengine/Soundengine.h"
#include "Soundengine/FxBus.h"
#include "Soundengine/DSPAudio/mixer.h"
#include "Soundengine/DSPAudio/lfo.h"
#include "Soundengine/MIDI/MidiParser.h"
#include "Soundengine/MIDI/MidiVoiceControl.h"
#include "Soundengine/MIDI/MidiMessages.h"
#include "Preset/InitKit.h"
#include "frontPanelParser_ui.h"
#include "menu/menu.h"
#include "Parameters.h"
#include "Soundengine/MIDI/ParameterArray.h"
#include "Soundengine/DSPAudio/DrumVoice.h"
#include "Soundengine/DSPAudio/Snare.h"
#include "Soundengine/DSPAudio/HiHat.h"
#include "Soundengine/DSPAudio/CymbalVoice.h"
#include "host_os.h"
#include "host_analog.h"

void parameterArray_init();
void paramToModTargetInit();
uint8_t getNumModTargets();

static uint32_t s_nullParam[2];
static int16_t s_out1[OUTPUT_DMA_SIZE * 2];   /* DAC1: main out */
static int16_t s_out2[OUTPUT_DMA_SIZE * 2];   /* DAC2: out 2 */

/* Same routing as preset_sendDrumsetParametersImmediate(): params < 128 go
 * through MIDI_CC with the +1 offset, the rest through CC_2. */
static void host_sendParam(uint16_t paramNumber, uint8_t val)
{
	MidiMsg msg;
	memset(&msg, 0, sizeof msg);
	if (paramNumber < 128) {
		msg.status = MIDI_CC;
		msg.data1  = (uint8_t)((paramNumber + 1) & 0x7f);
	} else {
		msg.status = CC_2;
		msg.data1  = (uint8_t)((paramNumber - 128) & 0x7f);
	}
	msg.data2 = val;
	midiParser_ccHandler(msg, 1, 0, 0.f);
}

static void host_applyModTargets(void)
{
	const uint8_t nmt = getNumModTargets();
	for (uint8_t i = 0; i < 6; i++) {
		if (activeParameters[PAR_VEL_DEST_1 + i] >= nmt)  activeParameters[PAR_VEL_DEST_1 + i] = 0;
		if (activeParameters[PAR_TARGET_LFO1 + i] >= nmt) activeParameters[PAR_TARGET_LFO1 + i] = 0;
		if (activeParameters[PAR_VOICE_LFO1 + i] < 1 || activeParameters[PAR_VOICE_LFO1 + i] > 6)
			activeParameters[PAR_VOICE_LFO1 + i] = 1;

		modNode_setDestination(&velocityModulators[i],
			(uint8_t)modTargets[activeParameters[PAR_VEL_DEST_1 + i]].param);

		const uint8_t lfoTarget = (uint8_t)modTargets[activeParameters[PAR_TARGET_LFO1 + i]].param;
		switch (i) {
		case 0: case 1: case 2: modNode_setDestination(&voiceArray[i].lfo.modTarget, lfoTarget); break;
		case 3: modNode_setDestination(&snareVoice.lfo.modTarget, lfoTarget);  break;
		case 4: modNode_setDestination(&cymbalVoice.lfo.modTarget, lfoTarget); break;
		case 5: modNode_setDestination(&hatVoice.lfo.modTarget, lfoTarget);    break;
		}
	}
}

static int host_isTransportParameter(uint16_t p)
{
	return p == PAR_NRPN_DATA_ENTRY_COARSE || p == PAR_NRPN_FINE ||
	       p == PAR_NRPN_COARSE || p == PAR_BANK_CHANGE;
}

void host_engine_loadKit(const uint8_t *params /* END_OF_SOUND_PARAMETERS bytes */)
{
	memcpy(activeParameters, params, END_OF_SOUND_PARAMETERS);
	host_applyModTargets();
	for (uint32_t i = 0; i < END_OF_SOUND_PARAMETERS; i++) {
		const uint8_t p = parameterOrder[i];
		if (host_isTransportParameter(p)) continue;
		host_sendParam(p, activeParameters[p]);
	}
}

void host_engine_loadInitKit(void)
{
	uint8_t kit[END_OF_SOUND_PARAMETERS];
	memset(kit, 0, sizeof kit);
	for (int i = 8; i < END_OF_SOUND_PARAMETERS + 8 && i < INIT_KIT_SIZE; i++)
		kit[i - 8] = initKit[i];
	host_engine_loadKit(kit);
}

void host_engine_init(void)
{
	mixer_init();
	parameterArray_init();
	/* On the MCU a NULL parameter pointer reads harmlessly from flash at
	 * address 0 (e.g. PAR_NONE, the default modulation destination). On a
	 * desktop that is a crash, so point unused entries at a scratch word. */
	for (int i = 0; i < END_OF_SOUND_PARAMETERS; i++)
		if (parameterArray[i].ptr == NULL) parameterArray[i].ptr = &s_nullParam;
	paramToModTargetInit();
	for (int i = 0; i < 6; i++) modNode_init(&velocityModulators[i]);
	memset(midi_MidiChannels, 0, 8);
	initDrumVoice();
	Snare_init();
	HiHat_init();
	Cymbal_init();
	host_engine_loadInitKit();
}

void host_engine_setParam(uint16_t paramNumber, uint8_t value)
{
	if (paramNumber >= END_OF_SOUND_PARAMETERS) return;
	activeParameters[paramNumber] = value;
	if ((paramNumber >= PAR_VEL_DEST_1 && paramNumber < PAR_VEL_DEST_1 + 6) ||
	    (paramNumber >= PAR_TARGET_LFO1 && paramNumber < PAR_TARGET_LFO1 + 6) ||
	    (paramNumber >= PAR_VOICE_LFO1 && paramNumber < PAR_VOICE_LFO1 + 6))
		host_applyModTargets();
	if (!host_isTransportParameter(paramNumber))
		host_sendParam(paramNumber, value);
}

uint8_t host_engine_getParam(uint16_t paramNumber)
{
	return paramNumber < END_OF_SOUND_PARAMETERS ? activeParameters[paramNumber] : 0;
}

void host_engine_noteOn(uint8_t voice, uint8_t note, uint8_t velocity)
{
	if (voice > 6 || velocity == 0) return;
	host_analog_onTrigger(voice);
	voiceControl_noteOn(voice, note, velocity, 0);
}

void host_engine_midi(uint8_t status, uint8_t d1, uint8_t d2)
{
	MidiMsg msg;
	memset(&msg, 0, sizeof msg);
	msg.status = status; msg.data1 = d1; msg.data2 = d2;
	midiParser_parseMidiMessage(msg);
}

void host_engine_setFaderVolume(uint8_t idx, float v) { host_setFaderVolume(idx, v); }
void host_engine_setOut2Connected(int c)              { host_setOut2Connected(c); }

void host_engine_setOversampling(int factor)
{
	if (factor != 2 && factor != 4) factor = 1;
	if (factor == host_osFactor) return;
	host_osFactor = factor;
	host_osReset();
	/* phase increments are per evaluated sample: recompute them for the new rate */
	for (int v = 0; v < 3; v++) { osc_setFreq(&voiceArray[v].osc); osc_setFreq(&voiceArray[v].modOsc); }
	osc_setFreq(&snareVoice.osc);   osc_setFreq(&snareVoice.noiseOsc);
	osc_setFreq(&cymbalVoice.osc);  osc_setFreq(&cymbalVoice.modOsc); osc_setFreq(&cymbalVoice.modOsc2);
	osc_setFreq(&hatVoice.osc);     osc_setFreq(&hatVoice.modOsc);    osc_setFreq(&hatVoice.modOsc2);
}
int host_engine_getOversampling(void) { return host_osFactor; }

void host_engine_setAnalog(float character, float variance) { host_analog_set(character, variance); }
void host_engine_seedAnalog(uint32_t seed) { host_analog_seed(seed); }

void host_engine_render(float *mainL, float *mainR, float *out2L, float *out2R)
{
	systick_ticks++;
	host_analog_tick();
	/* mixer_calcNextSampleBlock(output, output2): routing "St1"/DAC1 (the
	 * default, main out) is written to output2, "St2"/DAC2 (out 2) to output. */
	mixer_calcNextSampleBlock(s_out2, s_out1);
	const float k = 1.f / 32768.f;
	for (int i = 0; i < OUTPUT_DMA_SIZE; i++) {
		mainL[i] = s_out1[2 * i]     * k;
		mainR[i] = s_out1[2 * i + 1] * k;
		out2L[i] = s_out2[2 * i]     * k;
		out2R[i] = s_out2[2 * i + 1] * k;
		/* s_out1 holds DAC1 = main, s_out2 holds DAC2 = out 2 (see call above) */
	}
}

/* Address of a known piece of voice state, used by tests to check that the
 * state-section mechanism really captured the firmware globals. */
const void *host_engine_voiceStatePtr(void) { return &voiceArray[0]; }
