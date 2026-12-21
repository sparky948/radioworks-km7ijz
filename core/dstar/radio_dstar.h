// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 lyra XE1POC
#ifndef RADIO_DSTAR_H
#define RADIO_DSTAR_H

#include "hal_audio.h"
#include "codeplug/codeplug.h"
#include "radio/radio_air.h"
#include "dv_frame.h"

typedef struct {
	char source[9], destination[9], message[DSTAR_MESSAGE_CHARS + 1];
	bool rx, played;
} radio_dstar_view_t;

typedef struct {
	char source[9], message[DSTAR_MESSAGE_CHARS + 1];
	int32_t lat_e7, lon_e7;
	uint32_t message_ms, position_ms;
	bool has_message, has_position;
} radio_dstar_received_t;

// The latest caller that supplied checked metadata, retained in RAM across call
// end and mode changes. Ages are separate; a new source never inherits fields.
// False before any metadata, or if a concurrent update prevents a stable copy.
bool radio_dstar_received(radio_dstar_received_t *out);

void radio_dstar_init(const hal_audio_t *audio);
bool radio_dstar_fits(void);
bool radio_dstar_running(void);
bool radio_dstar_streaming(void);
void radio_dstar_begin(void);
bool radio_dstar_set_tx_route(const channel_t *channel, uint16_t number);
void radio_dstar_end(void);
bool radio_dstar_poll(radio_dstar_view_t *view);
// The microphone gain, dB relative to the board's level (radio/mic_gain.c, as P25's)
void radio_dstar_set_mic_gain_db(int8_t db);
extern const radio_air_ops_t radio_dstar_air;

// Bench counters for the transmission in progress or the last one, reset at each key-up (debug link view audio,
// dstar.tx_*): audio blocks the codec saw while keyed, those without microphone samples, the largest microphone
// sample before gain, frames encoded and queued, blocks skipped after "Codec too slow", and the frames the engine
// sent with encoded voice and as silence
typedef struct {
	uint32_t start_ms, duration_ms;
	uint32_t blocks, mic_null, encoded, slow, voice_frames, silence_frames;
	uint32_t mic_active, rx_good, rx_bad, spk_active;
	uint16_t mic_peak;
} radio_dstar_tx_debug_t;
#define DSTAR_HISTORY 3u
uint32_t radio_dstar_history_id(void);
bool radio_dstar_history_read(uint32_t newest, unsigned age, radio_dstar_tx_debug_t *out);
void radio_dstar_tx_debug(radio_dstar_tx_debug_t *out);

#endif
