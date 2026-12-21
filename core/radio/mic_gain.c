// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Microphone gain (mic_gain.h; docs/spec/radio-features.md 3.6)
#include "radio/mic_gain.h"
#include "radio/voice_audio.h"
#include "dsp/miclimit.h"
#if CONFIG_DMR
#include "dmr/ambe/ambeVoice.h"
#endif
#if CONFIG_IMBE
#include "imbe/imbeVoice.h"
#endif
#if CONFIG_DSTAR
#include "dstar/radio_dstar.h"
#endif

static volatile uint8_t mic_step = MIC_GAIN_UNITY;
static volatile uint8_t mic_sens = MIC_SENS_MEDIUM;
// W2WFP (w2wfp.md 36.4): the gain of each mode (MIC_GAIN_MODE_*), MIC_GAIN_MODE_UNSET until one is set, and the mode
// the current gain was resolved for
static volatile uint8_t mode_step[MIC_GAIN_MODES] = { MIC_GAIN_MODE_UNSET, MIC_GAIN_MODE_UNSET, MIC_GAIN_MODE_UNSET,
						     MIC_GAIN_MODE_UNSET, MIC_GAIN_MODE_UNSET, MIC_GAIN_MODE_UNSET };
static volatile uint8_t live_mode;

// The step and the sensitivity to the board's gain or the voice paths' scaling. Sensitivity Medium sends the step as
// it always went, so a radio that never sets it behaves as before
// The step a mode uses: its own when it has one, else the radio's
static uint8_t step_of(uint8_t mode)
{
	uint8_t own = mode < MIC_GAIN_MODES ? mode_step[mode] : MIC_GAIN_MODE_UNSET;
	return own <= MIC_GAIN_STEPS ? own : mic_step;
}

// Gain slots follow menu order. P25 and NXDN differ from radio_mode_t order.
static uint8_t index_of(uint8_t radio_mode)
{
	const radio_mode_t m = (radio_mode_t)radio_mode;
	if (m == RADIO_MODE_FM) {
		return 0;
	}
	if (m == RADIO_MODE_NXDN) {
		return 2;
	}
	if (m == RADIO_MODE_P25) {
		return 3;
	}
	if (m == RADIO_MODE_DSTAR) {
		return MIC_GAIN_MODE_DSTAR;
	}
	if (m == RADIO_MODE_YSF) {
		return MIC_GAIN_MODE_YSF;
	}
	return 1;
}

// The PCM gain before DMR's and P25's encoders, dB: the board's mic_pcm_db, plus the mode's step and the
// sensitivity (W2WFP) when the board doesn't take them in its audio path
static int pcm_db(void)
{
	int db = mic_gain_offset_db(step_of(live_mode)) + mic_sens_db(mic_sens);
	return mic_gain_board_pcm_db() + (mic_gain_on_board() ? 0 : db);
}

static void apply(void)
{
	if (mic_gain_on_board()) {
		board.radio->mic_gain((int8_t)(mic_gain_offset_db(step_of(live_mode)) + mic_sens_db(mic_sens)));
	}
	// Through the peak limiter (core/dsp/miclimit.h), so a gain that lifts a quiet mic doesn't clip a loud one
#if CONFIG_DMR
	ambeVoiceSetMicGainQ8(radio_mic_pcm_q8());
#endif
#if CONFIG_IMBE
	imbeVoiceSetMicGainQ8(radio_mic_pcm_q8());
#endif
#if CONFIG_DSTAR
	// D-STAR's encoder has its own preamp and limiter (radio_dstar.c): the mode's step and the sensitivity only
	radio_dstar_set_mic_gain_db((int8_t)(mic_gain_on_board() ? 0 :
					     mic_gain_offset_db(step_of(live_mode)) + mic_sens_db(mic_sens)));
#endif
}

void radio_set_mic_gain(uint8_t step)
{
	if (step > MIC_GAIN_STEPS) {
		step = MIC_GAIN_STEPS;
	}
	mic_step = step;
	apply();
}

void radio_set_mic_sens(uint8_t sens)
{
	mic_sens = sens <= MIC_SENS_HIGH ? sens : MIC_SENS_MEDIUM;
	apply();
}

uint8_t radio_mic_sens(void)
{
	return mic_sens;
}

uint8_t radio_mic_gain(void)
{
	return mic_step;
}

void radio_set_mic_gain_for(uint8_t mode, uint8_t step)
{
	if (mode >= MIC_GAIN_MODES) {
		return;
	}
	mode_step[mode] = step <= MIC_GAIN_STEPS ? step : MIC_GAIN_MODE_UNSET;
	if (mode == live_mode) {
		apply();
	}
}

uint8_t radio_mic_gain_for(uint8_t mode)
{
	return step_of(mode);
}

void radio_mic_gain_use(uint8_t radio_mode)
{
	const uint8_t mode = index_of(radio_mode);
	if (mode == live_mode) {
		return;	// the gain in force is this mode's already: no work at every keying of the same mode
	}
	live_mode = mode;
	apply();
}

uint8_t radio_mic_gain_mode(void)
{
	return live_mode;
}

int radio_mic_pcm_db(void)
{
	// With the board's gain the step isn't in the samples: scaling them too would count it twice
	return pcm_db();
}

uint16_t radio_mic_pcm_q8(void)
{
	return miclimit_db_q8(radio_mic_pcm_db());
}
