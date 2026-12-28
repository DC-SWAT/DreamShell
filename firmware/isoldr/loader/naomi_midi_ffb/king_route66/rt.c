/**
 * DreamShell ISO Loader
 * King of Route 66 MIDI force-feedback to JVS translator
 * (c)2026 SWAT <http://www.dc-swat.ru>
 */

#include "ffb.h"

#define JVS_PKT_LEN 5
#define NODE_MAX 3
#define LEN_BASE 0x0c37b134

void naomi_midi_kr_reply(void) {
	volatile uint8_t *st;
	volatile uint32_t *rx;

	st = (volatile uint8_t *)0x0c3a0438;
	rx = (volatile uint32_t *)0x0c197148;
	st[0] = 0x40;
	st[1] = 0;
	st[2] = 0x90;
	st[3] = 0x50;
	*rx = *rx + 1;
}

uint32_t naomi_midi_kr_apply(uint32_t node, uint32_t len, uint8_t *pkt) {
	uint32_t *slot;

	if(pkt == 0 || node > NODE_MAX) {
		return len;
	}
	naomi_midi_kr_reply();
	if((ffb_state.flags & FFB_FLAG_READY) == 0) {
		return len;
	}
	if(len >= 3 && pkt[0] == FFB_JVS_OUT_CMD) {
		ffb_state.lamp = pkt[2];
	}
	else
	if(len != 0) {
		return len;
	}
	ffb_pack_wire(ffb_dequeue());
	pkt[0] = FFB_JVS_OUT_CMD;
	pkt[1] = FFB_JVS_OUT_COUNT;
	pkt[2] = ffb_state.lamp;
	pkt[3] = (uint8_t)((pkt[3] & 0xfc) | ffb_state.wire1);
	pkt[4] = (uint8_t)((pkt[4] & 0x03) | ffb_state.wire2);
	slot = (uint32_t *)(LEN_BASE + (node << 2));
	*slot = JVS_PKT_LEN;
	return JVS_PKT_LEN;
}
