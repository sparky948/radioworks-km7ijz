// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Microphone gain (Settings > Audio > Mic gain; docs/spec/radio-features.md 3.6): a step 0..10, 2 dB a step,
// 5 = the board's own levels. A board with hal_radio_t.mic_gain gets the step as a dB offset for FM and DMR (the
// modem's microphone gain); otherwise the step scales the mic PCM before DMR's and P25's encoders and FM isn't
// changed. A board whose PCM is quiet (hal_radio_t.mic_pcm_db) has that much more gain on the PCM at every step; the
// PCM gain always goes through a peak limiter (core/dsp/miclimit.h). DMR and P25 get the same PCM gain.
//
// Threading: any task. Both paths only store a value; the next transmission takes it. RAM only: the UI stores the
// setting (settings_t.mic_gain) and applies it at start-up.
#ifndef RADIO_MIC_GAIN_H
#define RADIO_MIC_GAIN_H

#include <stdint.h>
#include <stdbool.h>
#include "board.h"
#include "config.h"

#define MIC_GAIN_STEPS		10u	// steps 0..10
#define MIC_GAIN_UNITY		5u	// the board's levels
#define MIC_GAIN_STEP_DB	2

// The dB offset of a step (clamped to 0..10): -10..+10
static inline int8_t mic_gain_offset_db(uint8_t step)
{
	return (int8_t)(((int)(step > MIC_GAIN_STEPS ? MIC_GAIN_STEPS : step) - (int)MIC_GAIN_UNITY) * MIC_GAIN_STEP_DB);
}

// The board sets the gain in its audio path (FM and DMR)
static inline bool mic_gain_on_board(void)
{
	return board.radio != NULL && board.radio->mic_gain != NULL;
}

// The setting does something in this build on this radio
static inline bool mic_gain_available(void)
{
	return CONFIG_DMR || mic_gain_on_board();
}

void radio_set_mic_gain(uint8_t step);

// The board's extra PCM gain, dB (hal_radio_t.mic_pcm_db; 0 without one)
static inline int8_t mic_gain_board_pcm_db(void)
{
	return board.radio != NULL ? board.radio->mic_pcm_db : 0;
}

// The gain on the mic PCM before a vocoder's encoder now, dB and Q8 (with the step in force): the board's
// mic_pcm_db, plus the step's offset when the board doesn't take the step in its audio path. DMR and P25 have it
// pushed by radio_set_mic_gain (ambeVoiceSetMicGainQ8, imbeVoiceSetMicGainQ8); another encoder can read it at each
// block
int radio_mic_pcm_db(void);
uint16_t radio_mic_pcm_q8(void);
// The step last set (MIC_GAIN_UNITY until the first call)
uint8_t radio_mic_gain(void);
// W2WFP (w2wfp.md 36): Mic sensitivity, MIC_SENS_* (radio/voice_audio.h): Low -6 dB, Medium 0, High +6 dB, added to the
// step's offset. Applied as radio_set_mic_gain applies the step
void radio_set_mic_sens(uint8_t sens);
uint8_t radio_mic_sens(void);

// W2WFP (w2wfp.md 36.4): the microphone gain for a mode of its own. FM, DMR, NXDN, P25, D-STAR and YSF have independent steps.
// MIC_GAIN_MODE_UNSET
// means the radio's Mic gain (radio_set_mic_gain) is used for that mode, which is what an older radio has
#define MIC_GAIN_MODE_UNSET	0xFFu
#define MIC_GAIN_MODE_DSTAR	4u
#define MIC_GAIN_MODE_YSF	5u
#define MIC_GAIN_MODES		6u
void radio_set_mic_gain_for(uint8_t mode, uint8_t step);
// The step a mode uses now: its own, else the radio's
uint8_t radio_mic_gain_for(uint8_t mode);
// The radio is keying a transmission on a channel of this mode (radio_mode_t): its step takes effect before the
// transmitter opens. Called by every keying (radio_sm.c key_tx)
void radio_mic_gain_use(uint8_t radio_mode);
// The mode last used, MIC_GAIN_MODE_*: the one the current gain belongs to
uint8_t radio_mic_gain_mode(void);

#endif
