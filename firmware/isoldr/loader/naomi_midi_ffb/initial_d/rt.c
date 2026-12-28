/**
 * DreamShell ISO Loader
 * Initial D MIDI force-feedback to JVS translator
 * (c)2026 SWAT <http://www.dc-swat.ru>
 */

#include "ffb.h"

#define JVS_PKT_LEN 5
#define JVS_PKT_MAX 32
#define NODE_MAX 4
#define LEN_BASE 0x0c4124c4
#define SW_BASE 0x0c400670
#define SW_STRIDE 16
#define SW_MOTOR 0xf0
#define SW_PLAYERS 2

uint32_t naomi_midi_id_builder = 0x0c0578e0;

uint8_t ffb_is_ready(void) {
	ffb_state.flags = (uint8_t)(ffb_state.flags | FFB_FLAG_CAR);
	return (uint8_t)(ffb_state.flags & FFB_FLAG_READY);
}

void ffb_mask_motor(void) {
	uint32_t i;
	volatile uint8_t *sw;

	sw = (volatile uint8_t *)SW_BASE;
	for(i = 0; i < SW_PLAYERS; i++) {
		sw[i * SW_STRIDE + 1] &= (uint8_t)~SW_MOTOR;
	}
}

void ffb_next_wire(void) {
	ffb_pack_wire(ffb_dequeue());
}

uint8_t ffb_wire1(void) {
	return ffb_state.wire1;
}

uint8_t ffb_wire2(void) {
	return ffb_state.wire2;
}

uint32_t ffb_send(uint32_t node, uint32_t len, uint8_t *pkt) {
	uint32_t *lens;
	uint32_t off;
	uint8_t lamp;

	if(pkt == 0 || node >= NODE_MAX) {
		return len;
	}
	if((ffb_state.flags & FFB_FLAG_READY) == 0) {
		return len;
	}
	if(len > JVS_PKT_MAX) {
		return len;
	}
	off = 0;
	lamp = 0;
	if(len >= 3 && pkt[0] == FFB_JVS_OUT_CMD) {
		lamp = pkt[2];
		if(len < JVS_PKT_LEN) {
			len = JVS_PKT_LEN;
		}
	}
	else {
		if(len + JVS_PKT_LEN > JVS_PKT_MAX) {
			return len;
		}
		off = len;
		len = len + JVS_PKT_LEN;
	}
	ffb_next_wire();
	pkt[off] = FFB_JVS_OUT_CMD;
	pkt[off + 1] = FFB_JVS_OUT_COUNT;
	pkt[off + 2] = lamp;
	pkt[off + 3] = ffb_state.wire1;
	pkt[off + 4] = ffb_state.wire2;
	lens = (uint32_t *)LEN_BASE;
	lens[node] = len;
	return len;
}
