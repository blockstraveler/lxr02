/*
 * 1PoleLp.h
 *
 *  Created on: 08.04.2012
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


#ifndef ONE_POLELP_H_
#define ONE_POLELP_H_
//-------------------------------------------------------------
#include "stm32f7xx_hal.h"
//-------------------------------------------------------------
#define CALC_FILTER_FREQ(f) (1-expf(-2.f*M_PI*f/(float)REAL_FS))

typedef struct OnePoleStruct
{
	double r;
	double b;
} OnePoleFilter;
//-------------------------------------------------------------
void initOnePole(OnePoleFilter* filter);
float calcOnePole(OnePoleFilter* filter, double input);
float calcOnePoleAdaptiveVolume(OnePoleFilter* filter, double input);
void calcOnePoleBlock(OnePoleFilter* filter, int16_t* buf, const uint16_t size);
void calcOnePoleBlockFixedInput(OnePoleFilter* filter, float input,float* output, const uint16_t size);
void setOnePoleCoef(OnePoleFilter* filter,double val);
void setOnePoleValue(OnePoleFilter* filter,double val);
void setOnePoleFreq(OnePoleFilter* filter,double f);

#endif /* ONE_POLELP_H_ */
