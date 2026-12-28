/**
 * DreamShell ISO Loader
 * MIDI force-feedback patches
 * (c)2026 SWAT <http://www.dc-swat.ru>
 */

#include <main.h>
#include <arch/cache.h>
#include <naomi.h>
#include "naomi_midi_ffb/ffb.h"

#define NAOMI_MIDI_FFB_RAM           0x0c020000
#define NAOMI_MIDI_FFB_ALIGN         4
#define NAOMI_MIDI_FFB_NOP           0x0009
#define NAOMI_MIDI_FFB_JSR_R1        0x410b
#define NAOMI_MIDI_FFB_JMP_R0        0x402b
#define NAOMI_MIDI_FFB_MOVL_R0       0xd000
#define NAOMI_MIDI_FFB_MOVL_R1       0xd100
#define NAOMI_MIDI_FFB_BRA           0xa000
#define NAOMI_MIDI_FFB_BRA_MASK      0x0fff
#define NAOMI_MIDI_FFB_PC_BIAS       4
#define NAOMI_MIDI_FFB_GAME_COPY_SKIP 0x2e
#define NAOMI_MIDI_FFB_KR_HOOK_SPAN  12
#define NAOMI_MIDI_FFB_GAME_SIZE     0x100000

static const uint8_t naomi_midi_ffb_midi_sig[] = {
	0x86, 0x2f, 0x1a, 0xd2, 0x01, 0xe1, 0x00, 0xe3,
	0xe6, 0x2f, 0x02, 0xe7, 0xfc, 0x7f, 0x12, 0x22
};
static const uint8_t naomi_midi_ffb_game_copy_sig[] = {
	0x6e, 0x05, 0xc3, 0x63, 0x34, 0x61, 0x1a, 0x00,
	0x5c, 0x30, 0x14, 0x0a
};
static const uint8_t naomi_midi_ffb_game_builder_sig[] = {
	0x07, 0xd2, 0x32, 0xe1, 0xe6, 0x2f, 0x10, 0x22
};
static const uint8_t naomi_midi_ffb_test_send_sig[] = {
	0xe6, 0x2f, 0xf3, 0x6e, 0x40, 0xe1, 0x17, 0x04,
	0x1a, 0x02, 0x13, 0xd1
};
static const uint8_t naomi_midi_ffb_kr_midi_sig[] = {
	0x86, 0x2f, 0x32, 0xd1, 0x96, 0x2f, 0x4c, 0x60,
	0xa6, 0x2f, 0x5c, 0x67
};
static const uint8_t naomi_midi_ffb_kr_jvs_sig[] = {
	0xe6, 0x2f, 0xf3, 0x6e, 0x40, 0xe1, 0x17, 0x04,
	0x1a, 0x02, 0x13, 0xd1
};

void naomi_midi_ffb_id_game_jvs_stub(void);
void naomi_midi_ffb_id_game_midi_stub(void);
void naomi_midi_ffb_id_test_send_stub(void);
void naomi_midi_ffb_id_test_midi_stub(void);
void naomi_midi_ffb_kr_jvs_stub(void);
void naomi_midi_ffb_kr_midi_stub(void);

extern uint32_t naomi_midi_id_builder;

static uint32_t naomi_midi_ffb_reloc(uint32_t fn) {
	uint32_t phys = PHYS_ADDR(fn);
	uint32_t link = PHYS_ADDR(LOADER_ADDR);
	uint32_t live = PHYS_ADDR(loader_addr);

	if(phys >= live && phys < live + loader_size + ISOLDR_PARAMS_SIZE) {
		return NONCACHED_ADDR(fn);
	}
	if(phys >= link) {
		fn = loader_addr + (phys - link);
	}
	return NONCACHED_ADDR(fn);
}

static uint32_t naomi_midi_ffb_find(uint8_t *dst, uint32_t size, const uint8_t *sig, uint32_t sig_len) {
	uint32_t i;

	if(size < sig_len) {
		return 0xffffffff;
	}
	for(i = 0; i + sig_len <= size; i += 2) {
		if(memcmp(dst + i, sig, sig_len) == 0) {
			return i;
		}
	}
	return 0xffffffff;
}

static void naomi_midi_ffb_put16(uint8_t *dst, uint32_t off, uint16_t val) {
	dst[off] = (uint8_t)val;
	dst[off + 1] = (uint8_t)(val >> 8);
}

static void naomi_midi_ffb_put32(uint8_t *dst, uint32_t off, uint32_t val) {
	dst[off] = (uint8_t)val;
	dst[off + 1] = (uint8_t)(val >> 8);
	dst[off + 2] = (uint8_t)(val >> 16);
	dst[off + 3] = (uint8_t)(val >> 24);
}

static uint32_t naomi_midi_ffb_disp(uint32_t pc, uint32_t lit) {
	uint32_t base;

	base = (pc + NAOMI_MIDI_FFB_PC_BIAS) & ~(NAOMI_MIDI_FFB_ALIGN - 1);
	return (lit - base) >> 2;
}

static void naomi_midi_ffb_hook(uint8_t *dst, uint32_t off, uint32_t target, uint32_t resume, uint32_t span) {
	uint32_t pc;
	uint32_t lit;
	uint32_t i;
	int32_t bra;

	pc = PHYS_ADDR((uint32_t)dst) + off;
	if(resume == 0) {
		lit = (off + 6 + NAOMI_MIDI_FFB_ALIGN - 1) & ~(NAOMI_MIDI_FFB_ALIGN - 1);
		naomi_midi_ffb_put16(dst, off, (uint16_t)(NAOMI_MIDI_FFB_MOVL_R0 | naomi_midi_ffb_disp(pc, PHYS_ADDR((uint32_t)dst) + lit)));
		naomi_midi_ffb_put16(dst, off + 2, NAOMI_MIDI_FFB_JMP_R0);
		naomi_midi_ffb_put16(dst, off + 4, NAOMI_MIDI_FFB_NOP);
		i = off + 6;
	}
	else {
		lit = (off + 10 + NAOMI_MIDI_FFB_ALIGN - 1) & ~(NAOMI_MIDI_FFB_ALIGN - 1);
		naomi_midi_ffb_put16(dst, off, (uint16_t)(NAOMI_MIDI_FFB_MOVL_R1 | naomi_midi_ffb_disp(pc, PHYS_ADDR((uint32_t)dst) + lit)));
		naomi_midi_ffb_put16(dst, off + 2, NAOMI_MIDI_FFB_JSR_R1);
		naomi_midi_ffb_put16(dst, off + 4, NAOMI_MIDI_FFB_NOP);
		bra = ((int32_t)resume - (int32_t)(off + 6) - NAOMI_MIDI_FFB_PC_BIAS) >> 1;
		naomi_midi_ffb_put16(dst, off + 6, (uint16_t)(NAOMI_MIDI_FFB_BRA | (bra & NAOMI_MIDI_FFB_BRA_MASK)));
		naomi_midi_ffb_put16(dst, off + 8, NAOMI_MIDI_FFB_NOP);
		i = off + 10;
	}
	for(; i < lit; i += 2) {
		naomi_midi_ffb_put16(dst, i, NAOMI_MIDI_FFB_NOP);
	}
	naomi_midi_ffb_put32(dst, lit, target);
	for(i = lit + NAOMI_MIDI_FFB_ALIGN; i < off + span; i += 2) {
		naomi_midi_ffb_put16(dst, i, NAOMI_MIDI_FFB_NOP);
	}
	dcache_flush_range((uint32_t)(dst + off), span);
	icache_flush_range((uint32_t)(dst + off), span);
}

static void naomi_midi_ffb_arm(uint8_t mode) {
	ffb_reset();
	ffb_mode = mode;
	ffb_profile = FFB_PROFILE_18W;
}

static void naomi_midi_ffb_kr_patch(uint8_t *dst, uint32_t size) {
	uint32_t midi;
	uint32_t jvs;

	midi = naomi_midi_ffb_find(dst, size, naomi_midi_ffb_kr_midi_sig, sizeof(naomi_midi_ffb_kr_midi_sig));
	if(midi == 0xffffffff) {
		return;
	}
	jvs = naomi_midi_ffb_find(dst, size, naomi_midi_ffb_kr_jvs_sig, sizeof(naomi_midi_ffb_kr_jvs_sig));
	if(jvs == 0xffffffff) {
		return;
	}
	naomi_midi_ffb_arm(FFB_MODE_KR);
	naomi_midi_ffb_hook(dst, jvs, naomi_midi_ffb_reloc((uint32_t)naomi_midi_ffb_kr_jvs_stub), 0, NAOMI_MIDI_FFB_KR_HOOK_SPAN);
	naomi_midi_ffb_hook(dst, midi, naomi_midi_ffb_reloc((uint32_t)naomi_midi_ffb_kr_midi_stub), 0, NAOMI_MIDI_FFB_KR_HOOK_SPAN);
	LOGF("NAOMI King of Route 66 MIDI FFB midi %08lx jvs %08lx\n",
		PHYS_ADDR((uint32_t)dst) + midi, PHYS_ADDR((uint32_t)dst) + jvs);
}

void naomi_midi_ffb_patch(uint8_t *dst, uint32_t size) {
	uint32_t midi;
	uint32_t ram;
	uint32_t copy;
	uint32_t builder;
	uint32_t out;
	int game;

	copy = 0;
	out = 0;
	builder = 0xffffffff;

	dst = (uint8_t *)CACHED_ADDR((uint32_t)dst);
	ram = PHYS_ADDR((uint32_t)dst);
	if(ram != NAOMI_MIDI_FFB_RAM) {
		return;
	}
	midi = naomi_midi_ffb_find(dst, size, naomi_midi_ffb_midi_sig, sizeof(naomi_midi_ffb_midi_sig));
	if(midi == 0xffffffff) {
		naomi_midi_ffb_kr_patch(dst, size);
		return;
	}
	game = size > NAOMI_MIDI_FFB_GAME_SIZE;
	if(game) {
		copy = naomi_midi_ffb_find(dst, size, naomi_midi_ffb_game_copy_sig, sizeof(naomi_midi_ffb_game_copy_sig));
		if(copy == 0xffffffff) {
			return;
		}
	}
	else {
		out = naomi_midi_ffb_find(dst, size, naomi_midi_ffb_test_send_sig, sizeof(naomi_midi_ffb_test_send_sig));
		if(out == 0xffffffff) {
			return;
		}
	}
	naomi_midi_ffb_arm(FFB_MODE_CAR);
	if(game) {
		builder = naomi_midi_ffb_find(dst, size, naomi_midi_ffb_game_builder_sig, sizeof(naomi_midi_ffb_game_builder_sig));
		if(builder != 0xffffffff) {
			naomi_midi_id_builder = ram + builder;
		}
		naomi_midi_ffb_hook(dst, copy + 2, naomi_midi_ffb_reloc((uint32_t)naomi_midi_ffb_id_game_jvs_stub),
			copy + NAOMI_MIDI_FFB_GAME_COPY_SKIP, NAOMI_MIDI_FFB_GAME_COPY_SKIP - 2);
		naomi_midi_ffb_hook(dst, midi, naomi_midi_ffb_reloc((uint32_t)naomi_midi_ffb_id_game_midi_stub), 0, 12);
	}
	else {
		naomi_midi_ffb_hook(dst, out, naomi_midi_ffb_reloc((uint32_t)naomi_midi_ffb_id_test_send_stub), 0, 12);
		naomi_midi_ffb_hook(dst, midi, naomi_midi_ffb_reloc((uint32_t)naomi_midi_ffb_id_test_midi_stub), 0, 12);
	}
	LOGF("NAOMI MIDI FFB midi %08lx\n", ram + midi);
}
