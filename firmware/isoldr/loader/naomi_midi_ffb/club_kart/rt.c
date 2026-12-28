/**
 * DreamShell ISO Loader
 * Club Kart MIDI force-feedback to JVS translator
 * (c)2026 SWAT <http://www.dc-swat.ru>
 */

#include "ffb.h"

#define NODE_STRIDE 0xac
#define BIT_OFF 0xa0
#define PAYLOAD_SHIFT 3
#define MIN_BITS 22
#define WIRE1_KEEP 0xfc
#define WIRE2_KEEP 0x03
#define NODE_MIN 1

uint32_t naomi_midi_ck_payload = 0x0c53dd00;
uint32_t naomi_midi_ck_node = 0x0c53dd74;

void naomi_midi_ck_apply(uint32_t node) {
	uint8_t *payload;
	uint8_t *bits;

	if(node < NODE_MIN) {
		return;
	}
	if((ffb_state.flags & FFB_FLAG_READY) == 0) {
		return;
	}
	ffb_pack_wire(ffb_dequeue());
	payload = (uint8_t *)(naomi_midi_ck_payload + (node << PAYLOAD_SHIFT));
	payload[1] = (uint8_t)((payload[1] & WIRE1_KEEP) | ffb_state.wire1);
	payload[2] = (uint8_t)((payload[2] & WIRE2_KEEP) | ffb_state.wire2);
	bits = (uint8_t *)(naomi_midi_ck_node + node * NODE_STRIDE + BIT_OFF);
	if(*bits != 0 && *bits < MIN_BITS) {
		*bits = MIN_BITS;
	}
}
