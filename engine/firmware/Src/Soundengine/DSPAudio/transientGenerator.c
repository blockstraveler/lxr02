/*
 * transientGenerator.c
 *
 *  Created on: 29.06.2012
 *
 * Copyright (C) 2012-2026 Erica Synths
 * SPDX-License-Identifier: GPL-3.0-only
 * HOST PORT (2026): block sizes and loop counters widened from uint8_t to uint16_t so voices can
 * render oversampled blocks (Tincture plugin). Other host changes are marked "HOST PORT" inline.
 *
 * This file is part of the LXR firmware. It is licensed under the GNU General
 * Public License version 3, with the additional permission and terms in
 * NOTICE.md. See LICENSE and NOTICE.md in the root of the repository.
 */



#ifdef HOST_BUILD /* HOST PORT: transient playback rate follows the optional voice oversampling */
#include "host_os.h"
#define TRANS_OS ((float)host_osFactor)
#else
#define TRANS_OS 1.f
#endif
#include "Soundengine/DSPAudio/transientGenerator.h"
#include "Soundengine/config.h"
#include <string.h>
//---------------------------------------------------------------
void transient_init(TransientGenerator* transient)
{
	transient->pitch 	= 1.f;
	transient->output 	= 0;
	transient->phase	= 0;
	transient->waveform	= 0;
	transient->volume	= 1.f;
};
//---------------------------------------------------------------
IN_ITCM_RAM void transient_setWaveform(TransientGenerator* transient, const uint8_t waveform)
{
	if(waveform < NUM_TRANSIENTS + 2)
		transient->waveform = waveform;
	else
		transient->waveform = 0;
}
//---------------------------------------------------------------
void transient_trigger(TransientGenerator* transient)
{
	//reset the phase to the beginning when the generator is triggered
	transient->phase	= 0;
}
//---------------------------------------------------------------
/*IN_ITCM_RAM*/ void transient_calcBlock(TransientGenerator* transient, int16_t* buf, const uint16_t size)
{
	if((transient->waveform<=1) || (transient->phase>=2311061504u)) //no sample for snap and offset, no sample data if phase >= sample length
	{
		memset((int32_t*)buf,0,size/2*sizeof(int32_t));
		return; //snapEg and offset
	}

	uint16_t i;
	for(i=0;i<size;i++)
	{
		//if phase is < then table size, we increment it
		//transient->phase += (transient->phase<2311061504u) * (transient->pitch*(1<<20)); //2311061504 => 2204<<20
		if(transient->phase<2311061504u)
		{
			uint32_t phase = transient->phase;
			phase = phase >> 20;
			buf[i] = transient->volume*(transientData[transient->waveform-2][phase]<<8) * (phase < TRANSIENT_SAMPLE_LENGTH);//* transientVolumeTable[phase>>5];
			transient->phase +=  (transient->pitch*(1<<20)/TRANS_OS); //2311061504 => 2204<<20
		}
		else
		{
			buf[i]=0;
		}

	}
}
//---------------------------------------------------------------
void transient_calc(TransientGenerator* transient)
{
	uint32_t phase = transient->phase;
	//if phase is < than table size we increment it
	phase += (phase<2311061504u) * (transient->pitch*(1<<20)/TRANS_OS); //2311061504 => 2204<<20
	transient->phase = phase;
	phase = phase >> 20;
	if(transient->waveform==0)
	{
		//click
		transient->output = transient->volume * 32512 * transientVolumeTable[phase>>5];

	}
	else
	{
		transient->output = transient->volume*(transientData[transient->waveform-1][phase]<<8) * transientVolumeTable[phase>>5];
	}

};
//---------------------------------------------------------------
