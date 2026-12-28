/**
 * DreamShell ISO Loader
 * JVS input and force-feedback patches
 * (c)2026 SWAT <http://www.dc-swat.ru>
 */

#include "jvs.h"

#define CART_RAM                     0x0c020000
#define HOOK_ALIGN                   4
#define HOOK_SPAN                    12
#define MOVL_R0                      0xd000
#define JMP_R0                       0x402b
#define PC_BIAS                      4
#define MOVL_MASK                    0xf000
#define MOVL_DISP                    0x00ff

static uint32_t naomi_jvs_reloc(uint32_t fn) {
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

static void naomi_jvs_put16(uint8_t *dst, uint32_t off, uint16_t val) {
    dst[off] = (uint8_t)val;
    dst[off + 1] = (uint8_t)(val >> 8);
}

static void naomi_jvs_put32(uint8_t *dst, uint32_t off, uint32_t val) {
    dst[off] = (uint8_t)val;
    dst[off + 1] = (uint8_t)(val >> 8);
    dst[off + 2] = (uint8_t)(val >> 16);
    dst[off + 3] = (uint8_t)(val >> 24);
}

static uint32_t naomi_jvs_get32(uint8_t *dst, uint32_t off) {
    return (uint32_t)dst[off]
        | ((uint32_t)dst[off + 1] << 8)
        | ((uint32_t)dst[off + 2] << 16)
        | ((uint32_t)dst[off + 3] << 24);
}

static uint32_t naomi_jvs_disp(uint32_t pc, uint32_t lit) {
    uint32_t base = (pc + PC_BIAS) & ~(HOOK_ALIGN - 1);
    return (lit - base) >> 2;
}

static int naomi_jvs_match(uint8_t *dst, uint32_t size, uint32_t off,
    const uint8_t *sig, uint32_t sig_len) {
    if(off + sig_len > size) {
        return 0;
    }
    return memcmp(dst + off, sig, sig_len) == 0;
}

static void naomi_jvs_hook(uint8_t *dst, uint32_t off, uint32_t target) {
    uint32_t pc = CART_RAM + off;
    uint32_t lit = (off + 6 + HOOK_ALIGN - 1) & ~(HOOK_ALIGN - 1);
    uint32_t i;

    naomi_jvs_put16(dst, off, (uint16_t)(MOVL_R0 | naomi_jvs_disp(pc, CART_RAM + lit)));
    naomi_jvs_put16(dst, off + 2, JMP_R0);
    naomi_jvs_put16(dst, off + 4, SH4_OPCODE_NOP);
    for(i = off + 6; i < lit; i += 2) {
        naomi_jvs_put16(dst, i, SH4_OPCODE_NOP);
    }
    naomi_jvs_put32(dst, lit, target);
    for(i = lit + HOOK_ALIGN; i < off + HOOK_SPAN; i += 2) {
        naomi_jvs_put16(dst, i, SH4_OPCODE_NOP);
    }
}

int naomi_jvs_patch_one(uint8_t *dst, uint32_t size, uint32_t expect_size,
    uint32_t off, const uint8_t *sig, uint32_t sig_len, uint32_t stub) {
    if(expect_size != 0 && size != expect_size) {
        return 0;
    }
    if(!naomi_jvs_match(dst, size, off, sig, sig_len)) {
        return 0;
    }
    naomi_jvs_hook(dst, off, naomi_jvs_reloc(stub));
    dcache_flush_range((uint32_t)(dst + off), HOOK_SPAN);
    icache_flush_range((uint32_t)(dst + off), HOOK_SPAN);
    return 1;
}

void naomi_jvs_redirect(uint8_t *dst, uint32_t size, uint32_t send,
    const uint8_t *sig, uint32_t sig_len, uint32_t stub) {
    uint32_t off;
    uint32_t i;
    uint32_t wrap;

    off = send - CART_RAM;
    if(!naomi_jvs_match(dst, size, off, sig, sig_len)) {
        return;
    }
    wrap = naomi_jvs_reloc(stub);
    naomi_jvs_ffb_orig_send = send;
    for(i = 0; i + 2 <= size; i += 2) {
        uint16_t op;
        uint32_t pc;
        uint32_t lit;
        uint32_t loff;

        op = (uint16_t)(dst[i] | (dst[i + 1] << 8));
        if((op & MOVL_MASK) != MOVL_R0) {
            continue;
        }
        pc = CART_RAM + i;
        lit = ((pc + PC_BIAS) & ~(HOOK_ALIGN - 1))
            + (uint32_t)(op & MOVL_DISP) * HOOK_ALIGN;
        if(lit < CART_RAM || lit + HOOK_ALIGN > CART_RAM + size) {
            continue;
        }
        loff = lit - CART_RAM;
        if(naomi_jvs_get32(dst, loff) != send) {
            continue;
        }
        naomi_jvs_put32(dst, loff, wrap);
        dcache_flush_range((uint32_t)(dst + loff), HOOK_ALIGN);
    }
}

void naomi_jvs_ffb_patch(uint8_t *dst, uint32_t size) {
    naomi_state_t *naomi = get_naomi();

    if(PHYS_ADDR((uint32_t)dst) != 0x0c020000) {
        return;
    }
    if(naomi->game_id == NAOMI_ID_BAC0) {
        naomi_jvs_taxi_patch(dst, size);
        return;
    }
    if(naomi->game_id == NAOMI_ID_BCQ0) {
        naomi_jvs_alien_patch(dst, size);
        return;
    }
    if(naomi->game_id == NAOMI_ID_BAU0) {
        naomi_jvs_safari_patch(dst, size);
        return;
    }
    if(naomi->game_id == NAOMI_ID_BBK0) {
        naomi_jvs_wheeler_patch(dst, size);
        return;
    }
    if(naomi->game_id == NAOMI_ID_BDG0) {
        naomi_jvs_riders_patch(dst, size);
    }
}
