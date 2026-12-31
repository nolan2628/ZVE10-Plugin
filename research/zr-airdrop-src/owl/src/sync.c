/*
 * OWL: an open Apple Wireless Direct Link (AWDL) implementation
 * Copyright (C) 2018  The Open Wireless Link Project (https://owlink.org)
 * Copyright (C) 2018  Milan Stute
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include "sync.h"
#include "ieee80211.h"

void awdl_sync_state_init(struct awdl_sync_state *state, uint64_t now) {
	state->last_update = now;
	state->aw_counter = 0;
	state->aw_period = 16;
	state->presence_mode = 4;

	state->meas_err = 0;
	state->meas_total = 0;
}

uint16_t awdl_sync_next_aw_tu(uint64_t now_usec, const struct awdl_sync_state *state) {
	uint64_t eaw_period = (uint64_t) state->presence_mode * (uint64_t) state->aw_period;
	uint64_t diff_us = (now_usec > state->last_update) ? (now_usec - state->last_update) : 0;
	uint64_t time_since = ieee80211_usec_to_tu(diff_us);
	uint64_t next_aw_tu = eaw_period - (time_since % eaw_period);
	return (uint16_t) next_aw_tu;
}

uint64_t awdl_sync_next_aw_us(uint64_t now_usec, const struct awdl_sync_state *state) {
	uint64_t eaw_period = ieee80211_tu_to_usec((uint64_t) state->presence_mode * (uint64_t) state->aw_period);
	uint64_t diff_us = (now_usec > state->last_update) ? (now_usec - state->last_update) : 0;
	uint64_t next_aw_us = eaw_period - (diff_us % eaw_period);
	return next_aw_us;
}

uint16_t awdl_sync_current_aw(uint64_t now_usec, const struct awdl_sync_state *state) {
	uint64_t eaw_period = (uint64_t) state->presence_mode * (uint64_t) state->aw_period;
	uint64_t diff_us = (now_usec > state->last_update) ? (now_usec - state->last_update) : 0;
	uint64_t time_since = ieee80211_usec_to_tu(diff_us);
	uint64_t current_aw = state->aw_counter + /* last counter */
	                      (time_since % eaw_period) / state->aw_period + /* within EAW */
	                      state->presence_mode * (time_since / eaw_period); /* correction for EAWs */
	return (uint16_t) current_aw;
}

uint16_t awdl_sync_current_eaw(uint64_t now_usec, const struct awdl_sync_state *state) {
	return (awdl_sync_current_aw(now_usec, state) / state->presence_mode);
}

int64_t awdl_sync_error_tu(uint64_t now_usec, uint16_t time_to_next_aw, uint16_t aw_counter,
                           const struct awdl_sync_state *state) {
	int64_t eaw_diff = (int64_t)(int16_t)((aw_counter / state->presence_mode) -
	                                      awdl_sync_current_eaw(now_usec, state));
	int64_t period_tu = (int64_t)state->presence_mode * (int64_t)state->aw_period;
	int64_t rem_diff = (int64_t)time_to_next_aw - (int64_t)awdl_sync_next_aw_tu(now_usec, state);
	return (eaw_diff * period_tu) - rem_diff;
}

void awdl_sync_update_last(uint64_t now_usec, uint16_t time_to_next_aw, uint16_t aw_counter,
                           struct awdl_sync_state *state) {
	uint64_t eaw_period = (uint64_t) state->presence_mode * (uint64_t) state->aw_period;
	uint64_t elapsed_tu = (time_to_next_aw <= eaw_period) ? (eaw_period - time_to_next_aw) : 0;
	uint64_t elapsed_us = ieee80211_tu_to_usec(elapsed_tu);
	state->last_update = (now_usec > elapsed_us) ? (now_usec - elapsed_us) : 0;
	state->aw_counter = aw_counter & 0xfffc; /* mask last two bits, effectively 'aw_counter/4*4' */
}
