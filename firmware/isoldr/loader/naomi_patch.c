/**
 * DreamShell ISO Loader
 * NAOMI ROM patches
 * (c)2026 SWAT <http://www.dc-swat.ru>
 *
 * Find cart PIO/DMA/G1/window I/O in the loaded NAOMI binary and
 * patch it in RAM to gdGdcCartRead. The dump file is never rewritten.
 */

#include <main.h>
#include <arch/cache.h>
#include <naomi.h>

#define BAL1_IO_TEST_FRAMES 180
#define BAL1_TEXT_FRAME_DELAY 1

/* If the loader was relocated, rewrite a function pointer to the live copy. */
static uint32_t naomi_reloc_addr(uint32_t fn) {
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

/* Patch wait pointer inside a game-specific DMA overlay (offset 52). */
static void naomi_dma_stub_set_wait(uint8_t *stub) {
    *(uint32_t *)(stub + 52) = naomi_reloc_addr((uint32_t)naomi_cart_wait_dma);
}

/* Calls gdGdcCartRead. Waits only when the game passed r7 == 0.
 * Literal at +0x34 is the wait address. r7 is preserved. */
static const uint8_t dma_stub_tmpl[56] = {
    0x22, 0x4f, 0x76, 0x2f, 0xf0, 0x7f, 0x01, 0xe0,
    0x42, 0x2f, 0x51, 0x1f, 0x62, 0x1f, 0x03, 0x1f,
    0xf3, 0x64, 0x07, 0xd0, 0x02, 0x60, 0x0b, 0x40,
    0x10, 0xe7, 0x10, 0x7f, 0xf6, 0x67, 0x78, 0x27,
    0x02, 0x8b, 0x04, 0xd0, 0x0b, 0x40, 0x09, 0x00,
    0x26, 0x4f, 0x0b, 0x00, 0x09, 0x00, 0x09, 0x00,
    0xbc, 0x00, 0x00, 0xac, 0xac, 0x00, 0x00, 0xac
};

static const uint8_t pio_stub[40] = {
    0x22, 0x4f, 0xf0, 0x7f, 0x00, 0xe0, 0x42, 0x2f,
    0x51, 0x1f, 0x62, 0x1f, 0x03, 0x1f, 0xf3, 0x64,
    0x03, 0x65, 0x03, 0x66, 0x03, 0xd0, 0x02, 0x60,
    0x0b, 0x40, 0x10, 0xe7, 0x10, 0x7f, 0x26, 0x4f,
    0x0b, 0x00, 0x09, 0x00, 0xbc, 0x00, 0x00, 0xac
};

static const uint8_t dma_stub_bal1[56] = {
    0x22, 0x4f, 0x76, 0x2f, 0xf0, 0x7f, 0x01, 0xe0,
    0x42, 0x2f, 0x51, 0x1f, 0x62, 0x1f, 0x03, 0x1f,
    0xf3, 0x64, 0x07, 0xd0, 0x02, 0x60, 0x0b, 0x40,
    0x10, 0xe7, 0x10, 0x7f, 0xf6, 0x67, 0x78, 0x27,
    0x02, 0x8b, 0x04, 0xd0, 0x0b, 0x40, 0x09, 0x00,
    0x26, 0x4f, 0x0b, 0x00, 0x09, 0x00, 0x09, 0x00,
    0xbc, 0x00, 0x00, 0xac, 0xac, 0x00, 0x00, 0xac
};

/* SH-4 32-bit stores need 4-byte alignment; insert nop if the site is at +2. */
static uint32_t naomi_align4(uint8_t *dst, uint32_t start, uint32_t need, uint32_t size) {
    if(start & 2) {
        if(start + 2 + need > size) {
            return 0xffffffff;
        }
        dst[start] = 0x09;
        dst[start + 1] = 0x00;
        start += 2;
    }
    if(start + need > size) {
        return 0xffffffff;
    }
    return start;
}

/* Replace a matched cart-DMA site with dma_stub_tmpl (idempotent). */
static void naomi_dma_stub_apply(uint8_t *dst, uint32_t start) {
    naomi_state_t *naomi = get_naomi();

    if(!memcmp(dst + start, dma_stub_tmpl, 8)
        || !memcmp(dst + start, dma_stub_bal1, 8)) {
        return;
    }
    if(naomi->game_id == NAOMI_ID_BAL1) {
        memcpy(dst + start, dma_stub_bal1, sizeof(dma_stub_bal1));
    }
    else {
        memcpy(dst + start, dma_stub_tmpl, sizeof(dma_stub_tmpl));
    }
    *(uint32_t *)(dst + start + 0x34) = naomi_reloc_addr((uint32_t)naomi_cart_wait_dma);
}

/* Align + idempotence check + apply; returns 1 if the site was patched. */
static int naomi_dma_stub_patch(uint8_t *dst, uint32_t start, uint32_t size) {
    start = naomi_align4(dst, start, sizeof(dma_stub_tmpl), size);
    if(start == 0xffffffff
        || !memcmp(dst + start, dma_stub_tmpl, 8)
        || !memcmp(dst + start, dma_stub_bal1, 8)) {
        return 0;
    }
    naomi_dma_stub_apply(dst, start);
    return 1;
}

/* Match BIOS-style programmed-I/O cart read prologue. */
static int naomi_pio_head(const uint16_t *w, uint32_t i, uint32_t size) {
    uint32_t hi;
    uint32_t j;
    int has_bd;

    if(i + 16 > size) {
        return 0;
    }
    hi = i >> 1;
    if((w[hi] & SH4_OPCODE_MOVL_PC_MASK) != SH4_OPCODE_MOVL_PC_RN(2)) {
        return 0;
    }
    if(w[hi + 1] != 0x634d || w[hi + 2] != 0x2232) {
        return 0;
    }
    if((w[hi + 3] & SH4_OPCODE_MOVL_PC_MASK) != SH4_OPCODE_MOVL_PC_RN(3)
        && (w[hi + 3] & SH4_OPCODE_MOVL_PC_MASK) != SH4_OPCODE_MOVL_PC_RN(0)) {
        return 0;
    }
    if((w[hi + 4] & SH4_OPCODE_MOVL_PC_MASK) != SH4_OPCODE_MOVL_PC_RN(1)) {
        return 0;
    }
    if(w[hi + 5] != 0x6032 && w[hi + 5] != 0x6302) {
        return 0;
    }
    if(w[hi + 6] != 0x2419) {
        return 0;
    }
    if((w[hi + 7] & SH4_OPCODE_MOVL_PC_MASK) != SH4_OPCODE_MOVL_PC_RN(2)) {
        return 0;
    }
    has_bd = 0;
    for(j = (i + 3) & ~3; j + 4 <= i + 0x100 && j + 4 <= size; j += 4) {
        uint32_t lit = *(uint32_t *)((const uint8_t *)w + j);

        if(lit == 0xa05f7000 || lit == 0xa05f7008 || lit == 0xa05f7004) {
            has_bd = 1;
            break;
        }
    }
    return has_bd;
}

static int naomi_eq16(const uint8_t *p, const uint16_t *sig, uint32_t n) {
    const uint16_t *s = (const uint16_t *)p;
    uint32_t i;

    for(i = 0; i < n; i++) {
        if(s[i] != sig[i]) {
            return 0;
        }
    }
    return 1;
}

/* Match cart DMA setup (size in r2). */
static int naomi_dma_head(const uint16_t *w, uint32_t i, uint32_t size) {
    uint32_t j;
    uint32_t hi;
    int has_tst = 0;

    if(i + 8 > size) {
        return 0;
    }
    hi = i >> 1;
    if(w[hi] == 0x2668 && w[hi + 1] == 0xe2e0
        && (w[hi + 2] == 0x7ffc || w[hi + 2] == 0x7ff8)) {
        return 1;
    }
    if(w[hi] != 0x2fe6) {
        return 0;
    }
    if(w[hi + 1] == 0x2668 && w[hi + 2] == 0xe2e0
        && (w[hi + 3] == 0x7ffc || w[hi + 3] == 0x7ff8)) {
        return 1;
    }
    if(w[hi + 1] != 0x7ffc && w[hi + 1] != 0x7ff8) {
        return 0;
    }
    for(j = i + 4; j + 2 <= i + 40 && j + 2 <= size; j += 2) {
        uint16_t op = w[j >> 1];

        if(!has_tst) {
            if(op == 0x2668) {
                has_tst = 1;
            }
            continue;
        }
        if(op == 0xe2e0) {
            return 1;
        }
    }
    return 0;
}

/* Initial D cart PIO: r4 offset, r5 dest, r6 bytes. Word pump from 0xA05F7008. */
static int naomi_id_pio_read(const uint8_t *p, uint32_t size, uint32_t off) {
    static const uint8_t head[] = { 0xe6, 0x2f, 0xf3, 0x6e, 0x63, 0x60 };
    static const uint8_t mid[] = { 0x4d, 0x61, 0x12, 0x22 };
    static const uint8_t tail[] = { 0x29, 0x44 };
    static const uint8_t loop[] = { 0x22, 0x61, 0x11, 0x25, 0x02, 0x75 };
    uint32_t j;
    uint32_t end;

    if(off + 0x40 > size || memcmp(p + off, head, sizeof(head)) != 0) {
        return 0;
    }
    if(p[off + 7] != 0xd2 || memcmp(p + off + 8, mid, sizeof(mid)) != 0) {
        return 0;
    }
    if(p[off + 13] != 0xd3 || memcmp(p + off + 14, tail, sizeof(tail)) != 0) {
        return 0;
    }
    end = off + 0x40;
    for(j = off + 16; j + sizeof(loop) <= end; j += 2) {
        if(memcmp(p + j, loop, sizeof(loop)) == 0) {
            return 1;
        }
    }
    return 0;
}

/* Initial D cart DMA: r4 offset, r5 dest, r6 bytes, r7 wait. Aligns r4 down itself. */
static int naomi_id_rom_dma(const uint8_t *p, uint32_t size, uint32_t off) {
    static const uint8_t head[] = {
        0x86, 0x2f, 0x96, 0x2f, 0xe6, 0x2f, 0xfc, 0x7f, 0xf3, 0x6e,
        0x53, 0x68, 0x63, 0x65, 0x73, 0x69, 0xe0, 0xe1, 0x19, 0x24
    };

    if(off + sizeof(head) > size) {
        return 0;
    }
    return memcmp(p + off, head, sizeof(head)) == 0;
}

/* Function that pokes Holly G1 (0xa05f74xx) to start a cart DMA. */
static int naomi_g1dma_body(const uint16_t *w, uint32_t i, uint32_t size) {
    static const uint16_t head[9] = {
        0x2fe6, 0x2fd6, 0x2fc6, 0x2fb6, 0x2fa6,
        0x2f96, 0x2f86, 0x4f22, 0x7ff8
    };
    uint32_t j;

    if(i + 18 > size) {
        return 0;
    }
    if(!naomi_eq16((const uint8_t *)w + i, head, 9)) {
        return 0;
    }
    for(j = i; j + 4 <= i + 0x100 && j + 4 <= size; j += 2) {
        if(w[j >> 1] == 0x700c && w[(j >> 1) + 1] == 0xa05f) {
            return 1;
        }
    }
    return 0;
}

static int naomi_g1_poll(uint16_t *w, uint32_t i, uint32_t size) {
    uint32_t hi;
    uint32_t k;
    uint32_t t;
    uint32_t hi2232;

    if(i + 12 > size) {
        return 0;
    }
    hi = i >> 1;
    if(w[hi] != 0x6416 || w[hi + 1] != 0x2469 || w[hi + 2] != 0x3400
        || w[hi + 4] != 0x7501 || w[hi + 5] != 0x3573) {
        return 0;
    }
    if(i >= 2 && w[hi - 1] == 0x2232) {
        hi2232 = hi - 1;
        for(k = 1; k <= 8 && hi2232 >= k; k++) {
            if(w[hi2232 - k] == 0xe500) {
                w[hi2232 - k] = SH4_OPCODE_NOP;
                for(t = hi2232 - k + 1; t < hi2232; t++) {
                    if((w[t] & SH4_OPCODE_NIBBLE_MASK) == SH4_OPCODE_MOVL_PC) {
                        w[t] = SH4_OPCODE_NOP;
                    }
                }
                break;
            }
        }
        for(k = 1; k <= 8 && hi2232 >= k; k++) {
            if(w[hi2232 - k] == 0xe708) {
                w[hi2232 - k] = SH4_OPCODE_NOP;
                break;
            }
        }
    }
    w[hi] = SH4_OPCODE_RTS;
    w[hi + 1] = SH4_OPCODE_NOP;
    return 1;
}

/* Rewrite a G1 DMA kick so it does not wait on missing cart hardware. */
static int naomi_g1_kick(uint16_t *w, uint32_t i, uint32_t size) {
    uint32_t hi;
    uint32_t k;
    uint32_t imm;
    uint32_t st;
    uint32_t t;
    uint16_t op;

    if(i + 4 > size) {
        return 0;
    }
    hi = i >> 1;
    if(w[hi] != 0xe770) {
        return 0;
    }
    imm = 0xffffffff;
    for(k = 1; k <= 8 && hi >= k; k++) {
        op = w[hi - k];
        if(op == 0xe700 || op == 0xe400) {
            imm = hi - k;
            break;
        }
    }
    if(imm == 0xffffffff) {
        return 0;
    }
    st = 0xffffffff;
    for(t = imm + 1; t <= hi + 6 && (t << 1) + 2 <= size; t++) {
        op = w[t];
        if(op == 0x2372 || op == 0x2342 || op == 0x4223) {
            st = t;
            break;
        }
    }
    if(st == 0xffffffff || (st << 1) + 6 > size) {
        return 0;
    }
    w[imm] = (uint16_t)((w[imm] & 0xff00) | 0x0001);
    for(t = imm + 1; t < st; t++) {
        w[t] = SH4_OPCODE_NOP;
    }
    w[st + 1] = SH4_OPCODE_RTS;
    w[st + 2] = SH4_OPCODE_NOP;
    return 1;
}

/* ROM-board stub in high RAM (BAL1 etc.). Keep the first cache/CCR jsr;
 * nop later mov.l/jsr pairs in +0x10..+0x50 that talk to cart MMIO. */
static int naomi_skip_cart_boot(uint8_t *dst, uint16_t *w, uint32_t size) {
    uint32_t i;
    uint32_t lim;
    uint32_t base;
    int n = 0;

    if(PHYS_ADDR((uint32_t)dst) < 0x0d000000) {
        return 0;
    }
    lim = 0x50;
    if(lim > size) {
        lim = size;
    }
    base = PHYS_ADDR((uint32_t)dst);
    for(i = 0x10; i + 4 <= lim; i += 2) {
        uint16_t op;
        uint32_t rn;
        uint32_t lit_off;
        uint32_t fn;

        op = w[i >> 1];
        if((op & SH4_OPCODE_NIBBLE_MASK) != SH4_OPCODE_MOVL_PC) {
            continue;
        }
        rn = (op >> 8) & 0xf;
        if(w[(i >> 1) + 1] != (uint16_t)(0x400b | (rn << 8))) {
            continue;
        }
        lit_off = (i & ~3) + 4 + (op & 0xff) * 4;
        if(lit_off + 4 > size) {
            continue;
        }
        fn = PHYS_ADDR(*(uint32_t *)(dst + lit_off));
        if(fn < base || fn >= base + size) {
            continue;
        }
        w[(i >> 1) + 1] = SH4_OPCODE_NOP;
        n++;
        LOGF("NAOMI skip cart boot jsr %08lx at %p\n", fn, dst + i);
    }
    return n;
}

/* True if lit is NAOMI cart mailbox MMIO (0xa080xxxx). */
static int naomi_cart_mbox_lit(uint32_t lit) {
    return lit >= 0xa0800000 && lit < 0xa0810000;
}

/* BAL1: nop branches that wait on cart mailbox (no board present). */
static int naomi_fix_cart_mbox(uint8_t *dst, uint32_t size) {
    uint16_t *w = (uint16_t *)dst;
    uint32_t i;
    int n = 0;

    for(i = 0; i + 8 <= size; i += 2) {
        uint16_t op = w[i >> 1];
        uint32_t disp;
        uint32_t poff;
        uint32_t lit;
        uint32_t rm;
        uint32_t rn;
        uint16_t ld;
        uint16_t tst;
        uint16_t br;
        uint32_t rn2;
        uint32_t k;
        int hit;

        if((op & SH4_OPCODE_NIBBLE_MASK) == SH4_OPCODE_MOVL_PC) {
            disp = op & 0xff;
            poff = (i & ~3) + 4 + disp * 4;
            if(poff + 4 > size) {
                continue;
            }
            lit = *(uint32_t *)(dst + poff);
            if(!naomi_cart_mbox_lit(lit)) {
                continue;
            }
            rm = (op >> 8) & 0xf;
            ld = w[(i >> 1) + 1];
            if((ld & 0xf00f) != 0x6002 || ((ld >> 4) & 0xf) != rm) {
                continue;
            }
            rn = (ld >> 8) & 0xf;
            tst = w[(i >> 1) + 2];
            if(tst != (uint16_t)(0x2008 | (rn << 8) | (rn << 4))) {
                continue;
            }
            br = w[(i >> 1) + 3];
            if(((br & 0xff00) == 0x8900 || (br & 0xff00) == 0x8b00
                || (br & 0xff00) == 0x8f00) && (br & 0x80)) {
                w[(i >> 1) + 3] = SH4_OPCODE_NOP;
                n++;
            }
            continue;
        }

        if(op != 0xe3ff || i + 10 > size) {
            continue;
        }
        ld = w[(i >> 1) + 1];
        if((ld & 0xf00f) != 0x2002 || ((ld >> 4) & 0xf) != 3) {
            continue;
        }
        rn2 = (ld >> 8) & 0xf;
        if((w[(i >> 1) + 2] & 0xf00f) != 0x6002
            || ((w[(i >> 1) + 2] >> 4) & 0xf) != rn2
            || w[(i >> 1) + 3] != 0x88ff
            || (w[(i >> 1) + 4] & 0xff00) != 0x8b00
            || !(w[(i >> 1) + 4] & 0x80)) {
            continue;
        }
        hit = 0;
        for(k = 2; k < 0x40 && i >= k * 2; k++) {
            uint16_t p = w[(i >> 1) - k];
            uint32_t pd;
            uint32_t pp;
            uint32_t pl;

            if((p & SH4_OPCODE_NIBBLE_MASK) != SH4_OPCODE_MOVL_PC) {
                continue;
            }
            if(((p >> 8) & 0xf) != rn2) {
                continue;
            }
            pd = p & 0xff;
            pp = ((i - k * 2) & ~3) + 4 + pd * 4;
            if(pp + 4 > size) {
                continue;
            }
            pl = *(uint32_t *)(dst + pp);
            if(naomi_cart_mbox_lit(pl)) {
                hit = 1;
                break;
            }
        }
        if(hit) {
            w[(i >> 1) + 4] = SH4_OPCODE_NOP;
            n++;
        }
    }
    return n;
}

/* Optical comm board DMA keeps GDST next to COMM_CTRL. Cart DMA does not. */
static int naomi_gdst_is_comm(const uint8_t *dst, uint32_t size, uint32_t poff) {
    uint32_t off = poff > 0x20 ? poff - 0x20 : 0;
    uint32_t end = poff + 0x20;

    if(end > size) {
        end = size;
    }
    off &= ~3;
    for(; off + 4 <= end; off += 4) {
        if(*(const uint32_t *)(dst + off) == 0xa05f7018) {
            return 1;
        }
    }
    return 0;
}

/* Point G1 GDST (0xa05f7418) load sites at our fake cart DMA status word. */
static int naomi_replace_gdst(uint8_t *dst, uint32_t size) {
    naomi_state_t *naomi = get_naomi();
    uint16_t *w = (uint16_t *)dst;
    uint32_t i;
    int n = 0;

    if(naomi->game_id == NAOMI_ID_BCW0) {
        return 0;
    }
    for(i = 0; i + 4 <= size; i += 2) {
        uint16_t op = w[i >> 1];
        uint32_t disp;
        uint32_t poff;
        uint16_t ld;
        uint32_t rm;

        if((op & SH4_OPCODE_NIBBLE_MASK) != SH4_OPCODE_MOVL_PC) {
            continue;
        }
        disp = op & 0xff;
        poff = (i & ~3) + 4 + disp * 4;
        if(poff + 4 > size) {
            continue;
        }
        if(*(uint32_t *)(dst + poff) != 0xa05f7418) {
            continue;
        }
        if(naomi_gdst_is_comm(dst, size, poff)) {
            continue;
        }
        rm = (op >> 8) & 0xf;
        ld = w[(i >> 1) + 1];
        if((ld & 0xf00f) != 0x6002 || ((ld >> 4) & 0xf) != rm) {
            continue;
        }
        *(uint32_t *)(dst + poff) = NONCACHED_ADDR(NAOMI_CART_DMA_STATUS_ADDR);
        n++;
    }
    return n;
}

static int naomi_fix_gdst_wait(uint8_t *dst, uint32_t size) {
    naomi_state_t *naomi = get_naomi();
    uint16_t *w = (uint16_t *)dst;
    uint32_t i;
    int n = 0;

    if(naomi->game_id != NAOMI_ID_BDS0) {
        return 0;
    }
    for(i = 0; i + 12 <= size; i += 2) {
        uint16_t op = w[i >> 1];
        uint32_t disp;
        uint32_t poff;
        uint32_t lit;

        if((op & SH4_OPCODE_MOVL_PC_MASK) != SH4_OPCODE_MOVL_PC_RN(0)) {
            continue;
        }
        disp = op & 0xff;
        poff = (i & ~3) + 4 + disp * 4;
        if(poff + 4 > size) {
            continue;
        }
        lit = *(uint32_t *)(dst + poff);
        if(lit != 0xac0000ac && lit != 0xa05f7418) {
            continue;
        }
        if(w[(i >> 1) + 1] != 0x6202) {
            continue;
        }
        if(w[(i >> 1) + 2] != 0x2228) {
            continue;
        }
        if((w[(i >> 1) + 3] & 0xff00) != 0x8900) {
            continue;
        }
        if(w[(i >> 1) + 4] != SH4_OPCODE_RTS || w[(i >> 1) + 5] != SH4_OPCODE_MOV_0_R0) {
            continue;
        }
        w[i >> 1] = 0xe001;
        w[(i >> 1) + 1] = SH4_OPCODE_RTS;
        w[(i >> 1) + 2] = SH4_OPCODE_NOP;
        n++;
    }
    return n;
}

static const uint32_t bdu0_exe_addr = 0x0c021000;
static const uint32_t bdu0_pio_off = 0x13ec90;
static const uint32_t bdu0_dma_off = 0x13ecc0;
static const uint32_t bdu0_gdst_ready_off = 0x13ed60;
static const uint32_t bdu0_g1_off[] = { 0x13d380, 0x13d3b0 };
static const uint32_t bdu0_win_off[] = { 0x13dd20, 0x13ddb0, 0x13dee0 };
static const uint32_t bdu0_win_st_off = 0x14023a;
static const uint32_t bdu0_win_ld_off = 0x14023c;
static const uint32_t bdu0_ac_wait_bf_off[] = {
    0x1406d6, 0x140708, 0x140738, 0x14076a, 0x140796, 0x1407b6
};
static const uint16_t bdu0_gdst_ready_op = 0xd00d;
static const uint16_t bdu0_g1_op[] = { 0xd230, 0xd224 };
static const uint16_t bdu0_win_op = 0x2fe6;
static const uint16_t bdu0_win_st_op = 0x2132;
static const uint16_t bdu0_win_ld_op = 0xd33e;
static const uint16_t bdu0_win_deref_op = 0x6032;
static const uint16_t bdu0_ac_wait_bf_op = 0x8bfc;

static int naomi_bdu0_gdst(uint8_t *dst, uint32_t size) {
    static const uint8_t ready[] = { 0x01, 0xe0, 0x0b, 0x00, 0x09, 0x00 };
    static const uint8_t rts_nop[] = { 0x0b, 0x00, 0x09, 0x00 };
    static const uint8_t mov0[] = { 0x00, 0xe0, 0x09, 0x00 };
    uint16_t *w;
    uint32_t i;

    if(get_naomi()->game_id != NAOMI_ID_BDU0) {
        return 0;
    }
    if(PHYS_ADDR((uint32_t)dst) != bdu0_exe_addr) {
        return 0;
    }
    if(size <= bdu0_ac_wait_bf_off[sizeof(bdu0_ac_wait_bf_off) / sizeof(bdu0_ac_wait_bf_off[0]) - 1] + 2) {
        return 0;
    }
    memcpy(dst + bdu0_pio_off, pio_stub, sizeof(pio_stub));
    memcpy(dst + bdu0_dma_off, dma_stub_tmpl, sizeof(dma_stub_tmpl));
    naomi_dma_stub_set_wait(dst + bdu0_dma_off);
    w = (uint16_t *)(dst + bdu0_gdst_ready_off);
    if(w[0] == bdu0_gdst_ready_op) {
        memcpy(dst + bdu0_gdst_ready_off, ready, sizeof(ready));
    }
    for(i = 0; i < sizeof(bdu0_g1_off) / sizeof(bdu0_g1_off[0]); i++) {
        w = (uint16_t *)(dst + bdu0_g1_off[i]);
        if(w[0] == bdu0_g1_op[i]) {
            memcpy(dst + bdu0_g1_off[i], rts_nop, sizeof(rts_nop));
        }
    }
    for(i = 0; i < sizeof(bdu0_win_off) / sizeof(bdu0_win_off[0]); i++) {
        w = (uint16_t *)(dst + bdu0_win_off[i]);
        if(w[0] == bdu0_win_op) {
            memcpy(dst + bdu0_win_off[i], rts_nop, sizeof(rts_nop));
        }
    }
    w = (uint16_t *)(dst + bdu0_win_st_off);
    if(w[0] == bdu0_win_st_op) {
        w[0] = SH4_OPCODE_NOP;
    }
    w = (uint16_t *)(dst + bdu0_win_ld_off);
    if(w[0] == bdu0_win_ld_op && w[1] == bdu0_win_deref_op) {
        memcpy(dst + bdu0_win_ld_off, mov0, sizeof(mov0));
    }
    for(i = 0; i < sizeof(bdu0_ac_wait_bf_off) / sizeof(bdu0_ac_wait_bf_off[0]); i++) {
        w = (uint16_t *)(dst + bdu0_ac_wait_bf_off[i]);
        if(w[0] == bdu0_ac_wait_bf_op) {
            w[0] = SH4_OPCODE_NOP;
        }
    }
    return 1;
}

static const uint32_t bcz0_exe_addr = 0x0c020000;
static const uint32_t bcz0_g1_off[] = { 0x5bec0, 0x5bef0 };
static const uint32_t bcz0_win_off[] = { 0x5c930, 0x5c9c0, 0x5caf0 };
static const uint32_t bcz0_ac_wait_bf_off[] = { 0x5c016, 0x5f238, 0x5f268 };
static const uint16_t bcz0_g1_op[] = { 0xd230, 0xd224 };
static const uint16_t bcz0_win_op = 0x2fe6;
static const uint16_t bcz0_ac_wait_bf_op = 0x8bfc;

static int naomi_bcz0_gdst(uint8_t *dst, uint32_t size) {
    static const uint8_t rts_nop[] = { 0x0b, 0x00, 0x09, 0x00 };
    uint16_t *w;
    uint32_t i;

    if(get_naomi()->game_id != NAOMI_ID_BCZ0) {
        return 0;
    }
    if(PHYS_ADDR((uint32_t)dst) != bcz0_exe_addr) {
        return 0;
    }
    if(size <= bcz0_ac_wait_bf_off[sizeof(bcz0_ac_wait_bf_off) / sizeof(bcz0_ac_wait_bf_off[0]) - 1] + 2) {
        return 0;
    }
    for(i = 0; i < sizeof(bcz0_g1_off) / sizeof(bcz0_g1_off[0]); i++) {
        w = (uint16_t *)(dst + bcz0_g1_off[i]);
        if(w[0] == bcz0_g1_op[i]) {
            memcpy(dst + bcz0_g1_off[i], rts_nop, sizeof(rts_nop));
        }
    }
    for(i = 0; i < sizeof(bcz0_win_off) / sizeof(bcz0_win_off[0]); i++) {
        w = (uint16_t *)(dst + bcz0_win_off[i]);
        if(w[0] == bcz0_win_op) {
            memcpy(dst + bcz0_win_off[i], rts_nop, sizeof(rts_nop));
        }
    }
    for(i = 0; i < sizeof(bcz0_ac_wait_bf_off) / sizeof(bcz0_ac_wait_bf_off[0]); i++) {
        w = (uint16_t *)(dst + bcz0_ac_wait_bf_off[i]);
        if(w[0] == bcz0_ac_wait_bf_op) {
            w[0] = SH4_OPCODE_NOP;
        }
    }
    return 1;
}

int naomi_is_aw_stub(uint8_t *dst, uint32_t size) {
    uint16_t *w;

    if(PHYS_ADDR((uint32_t)dst) != 0x0d000000 || size < 0x710) {
        return 0;
    }
    w = (uint16_t *)NONCACHED_ADDR((uint32_t)dst);
    if(w[0x500 >> 1] != 0xd066 || w[0x502 >> 1] != 0x400e) {
        return 0;
    }
    return 1;
}

void naomi_aw_patch_stub(uint8_t *dst, uint32_t size) {
    uint16_t *w;
    uint32_t i;
    uint32_t caddr;

    dst = (uint8_t *)NONCACHED_ADDR((uint32_t)dst);
    w = (uint16_t *)dst;

    w[0x500 >> 1] = SH4_OPCODE_NOP;
    w[0x502 >> 1] = SH4_OPCODE_NOP;
    w[0x506 >> 1] = SH4_OPCODE_NOP;
    w[0x50a >> 1] = SH4_OPCODE_NOP;
    for(i = 0x50e; i < 0x56e; i += 2) {
        w[i >> 1] = SH4_OPCODE_NOP;
    }
    w[0x58c >> 1] = SH4_OPCODE_NOP;

    w[0x111a >> 1] = SH4_OPCODE_NOP;
    w[0x111c >> 1] = 0x6533;    /* mov r3, r5 */
    w[0x111e >> 1] = SH4_OPCODE_MOVL_R0_PC(8);
    w[0x1120 >> 1] = 0x400b;    /* jsr @r0 */
    w[0x1122 >> 1] = SH4_OPCODE_NOP;
    w[0x1124 >> 1] = SH4_OPCODE_RTS;
    w[0x1126 >> 1] = SH4_OPCODE_MOV_0_R0;
    *(uint32_t *)(dst + 0x1128) = naomi_reloc_addr((uint32_t)naomi_aw_gdst_read);
    for(i = 0x112c; i < 0x1136; i += 2) {
        w[i >> 1] = SH4_OPCODE_NOP;
    }

    w[0x120e >> 1] = 0x64e3;    /* mov r14, r4 */
    w[0x1210 >> 1] = 0x6563;    /* mov r6, r5 */
    w[0x1212 >> 1] = 0x6633;    /* mov r3, r6 */
    w[0x1214 >> 1] = 0x67b3;    /* mov r11, r7 */
    w[0x1216 >> 1] = SH4_OPCODE_MOVL_R0_PC(8);
    w[0x1218 >> 1] = 0x400b;    /* jsr @r0 */
    w[0x121a >> 1] = SH4_OPCODE_NOP;
    w[0x121c >> 1] = SH4_OPCODE_RTS;
    w[0x121e >> 1] = SH4_OPCODE_MOV_0_R0;
    *(uint32_t *)(dst + 0x1220) = naomi_reloc_addr((uint32_t)naomi_aw_gdst_xor);
    for(i = 0x1224; i < 0x1232; i += 2) {
        w[i >> 1] = SH4_OPCODE_NOP;
    }

    if(*(uint32_t *)(dst + 0x6f4) == 0 && *(uint32_t *)(dst + 0x6d4) == 0xa05f6890) {
        *(uint32_t *)(dst + 0x6f4) = 0xa5000000;
        *(uint32_t *)(dst + 0x6f8) = 0xad100000;
    }

    caddr = CACHED_ADDR((uint32_t)dst);
    dcache_flush_range(caddr, size);
    icache_flush_range(caddr, size);
    get_naomi()->aw = true;
    LOGF("NAOMI AW converter stub patched\n");
}

static void naomi_id_test_enter(uint8_t *dst, uint32_t size) {
    static const uint8_t head[] = {
        0x86, 0x2f, 0xe6, 0x2f, 0x22, 0x4f, 0xf3, 0x6e,
        0x09, 0xd8, 0x0b, 0x48, 0x09, 0x00, 0x08, 0x20,
        0xfb, 0x89, 0x08, 0xd1, 0x12, 0x61, 0x40, 0x71,
        0x11, 0x51, 0x07, 0xd2, 0x2c, 0x31, 0x0b, 0x41
    };
    uint32_t i;
    uint32_t call_off = 0x12;
    uint32_t lit_off = 0x38;
    uint32_t need = lit_off + sizeof(uint32_t);
    uint32_t aligned;
    uint32_t disp;
    uint32_t n;
    uint16_t *p;

    if(size < need) {
        return;
    }
    aligned = call_off & ~3u;
    disp = (lit_off - (aligned + 4)) >> 2;
    for(i = 0; i + need <= size; i += 2) {
        if(memcmp(dst + i, head, sizeof(head)) != 0) {
            continue;
        }
        if(*(uint32_t *)(dst + i + lit_off) != 0xa0000000) {
            continue;
        }
        p = (uint16_t *)(dst + i);
        p[0x0a >> 1] = SH4_OPCODE_NOP;
        p[0x10 >> 1] = SH4_OPCODE_NOP;
        p[call_off >> 1] = SH4_OPCODE_MOVL_PC_RN(1) | disp;
        p[(call_off >> 1) + 1] = 0x410b;
        for(n = (call_off + 4) >> 1; n <= (0x1e >> 1); n++) {
            p[n] = SH4_OPCODE_NOP;
        }
        *(uint32_t *)(dst + i + lit_off) =
            naomi_reloc_addr((uint32_t)naomi_enter_test);
    }
}

/* Test image calls this on exit. Jump back to the game image. */
static void naomi_id_test_ret(uint8_t *dst, uint32_t size) {
    static const uint8_t head[] = {
        0x86, 0x2f, 0xe6, 0x2f, 0x22, 0x4f, 0xf3, 0x6e,
        0x09, 0xd8, 0x0b, 0x48, 0x09, 0x00, 0x08, 0x20,
        0xfb, 0x89, 0x08, 0xd1, 0x12, 0x61, 0x40, 0x71,
        0x11, 0x51, 0x07, 0xd2, 0x2c, 0x31, 0x0b, 0x41
    };
    uint32_t i;
    uint32_t lit_off = 0x38;
    uint32_t need = lit_off + sizeof(uint32_t);
    uint32_t disp = (lit_off - 4) >> 2;
    uint16_t *p;

    if(size < need) {
        return;
    }
    for(i = 0; i + need <= size; i += 2) {
        if(memcmp(dst + i, head, sizeof(head)) != 0) {
            continue;
        }
        if(*(uint32_t *)(dst + i + lit_off) != 0xa0000000) {
            continue;
        }
        p = (uint16_t *)(dst + i);
        p[0] = SH4_OPCODE_MOVL_PC_RN(0) | disp;
        p[1] = SH4_OPCODE_JMP_R0;
        p[2] = SH4_OPCODE_NOP;
        *(uint32_t *)(dst + i + lit_off) =
            naomi_reloc_addr((uint32_t)naomi_enter_game);
    }
}

static void naomi_id_bios_keep(uint8_t *dst, uint32_t size) {
    static const uint8_t head[] = {
        0xe6, 0x2f, 0xf3, 0x6e, 0x0e, 0xd1, 0x0f, 0xd2, 0x22, 0x21, 0x0f, 0xd6
    };
    static const uint8_t ret[] = {
        0xe3, 0x6f, 0xf6, 0x6e, 0x0b, 0x00, 0x09, 0x00
    };
    uint32_t i;
    uint32_t lit_off = 0x44;
    uint32_t need = lit_off + (sizeof(uint32_t) * 2);

    if(size < need) {
        return;
    }
    for(i = 0; i + need <= size; i += 2) {
        if(memcmp(dst + i, head, sizeof(head)) != 0) {
            continue;
        }
        if(*(uint32_t *)(dst + i + lit_off) != 0xac018000
            || *(uint32_t *)(dst + i + lit_off + sizeof(uint32_t)) != 0xa0060000) {
            continue;
        }
        memcpy(dst + i + 10, ret, sizeof(ret));
    }
}

static int naomi_id_jvs_spec(uint8_t *dst, uint32_t size) {
    static const uint8_t sig_12[] = {
        0xcc, 0x97, 0x12, 0x63, 0x77, 0x03, 0x75, 0xd6,
        0xc9, 0x91, 0x1a, 0x00, 0x6c, 0x30, 0x1c, 0x02,
        0x01, 0xe1, 0x16, 0x32, 0x0f, 0x8f, 0x1a, 0x00,
        0xc2, 0x91, 0x6c, 0x30, 0x1c, 0x02, 0x0c, 0xe1,
        0x16, 0x32, 0x08, 0x8f, 0x1a, 0x00, 0xbc, 0x91,
        0x6c, 0x30, 0x1c, 0x01, 0x18, 0x21, 0x02, 0x89
    };
    static const uint8_t pass_12[] = { 0x1c, 0x7e, 0x04, 0xa1, 0x09, 0x00 };
    static const uint8_t sig_3[] = {
        0x58, 0x97, 0x22, 0x63, 0x77, 0x03, 0x3c, 0xd6,
        0x55, 0x91, 0x1a, 0x00, 0x6c, 0x30, 0x1c, 0x02,
        0x01, 0xe1, 0x16, 0x32, 0x0c, 0x8f, 0x1a, 0x00,
        0x4e, 0x91, 0x6c, 0x30, 0x1c, 0x02, 0x0c, 0xe1,
        0x16, 0x32, 0x05, 0x8f, 0x1a, 0x00, 0x48, 0x91,
        0x6c, 0x30, 0x1c, 0x01, 0x18, 0x21, 0x37, 0x8b
    };
    static const uint8_t pass_3[] = { 0xe3, 0x6f, 0x26, 0x4f };
    static const uint32_t pass_off_12 = 0x30;
    static const uint32_t pass_off_3 = 0xa0;
    static const struct {
        const uint8_t *sig;
        uint32_t sig_len;
        const uint8_t *pass;
        uint32_t pass_len;
        uint32_t pass_off;
    } site[] = {
        { sig_12, sizeof(sig_12), pass_12, sizeof(pass_12), pass_off_12 },
        { sig_3, sizeof(sig_3), pass_3, sizeof(pass_3), pass_off_3 }
    };
    uint32_t n;
    uint32_t i;

    for(n = 0; n < sizeof(site) / sizeof(site[0]); n++) {
        uint32_t need = site[n].pass_off + site[n].pass_len;

        if(size < need) {
            continue;
        }
        for(i = 0; i + need <= size; i += 2) {
            uint16_t *p;
            int32_t disp;

            if(memcmp(dst + i, site[n].sig, site[n].sig_len) != 0
                || memcmp(dst + i + site[n].pass_off, site[n].pass,
                    site[n].pass_len) != 0) {
                continue;
            }
            p = (uint16_t *)(dst + i);
            disp = ((int32_t)site[n].pass_off - SH4_BRA_PC_BIAS) >> 1;
            p[0] = (uint16_t)(SH4_OPCODE_BRA | (disp & SH4_BRA_DISP_MASK));
            p[1] = SH4_OPCODE_NOP;
            return 1;
        }
    }
    return 0;
}

static void naomi_bios_keep(uint8_t *dst, uint32_t size) {
    static const uint8_t copy[] = {
        0x19, 0xd2, 0x08, 0xe7, 0x17, 0xd3, 0x00, 0xe5,
        0x19, 0xd0, 0x1a, 0xd6, 0x17, 0xd1, 0x32, 0x22
    };
    static const uint8_t poke[] = {
        0x09, 0xd3, 0x08, 0xd7, 0x0c, 0x95, 0x72, 0x23
    };
    uint32_t i;
    uint32_t copy_svc = 0x64;
    uint32_t copy_bios = 0x6c;
    uint32_t poke_lit = 0x24;
    uint16_t *p;

    if(size < copy_bios + sizeof(uint32_t)) {
        return;
    }
    for(i = 0; i + copy_bios + sizeof(uint32_t) <= size; i += 2) {
        if(memcmp(dst + i, copy, sizeof(copy)) == 0
            && *(uint32_t *)(dst + i + copy_svc) == 0xac018000
            && *(uint32_t *)(dst + i + copy_bios) == 0xa0060000) {
            p = (uint16_t *)(dst + i + sizeof(copy));
            p[0] = SH4_OPCODE_RTS;
            p[1] = SH4_OPCODE_NOP;
            dcache_flush_range((uint32_t)p, 2 * sizeof(uint16_t));
            icache_flush_range((uint32_t)p, 2 * sizeof(uint16_t));
        }
        if(i + poke_lit + sizeof(uint32_t) <= size
            && memcmp(dst + i, poke, sizeof(poke)) == 0
            && *(uint32_t *)(dst + i + poke_lit) == 0xac018000) {
            p = (uint16_t *)(dst + i + sizeof(poke));
            if(p[0] == 0xa005 && p[1] == 0x6673) {
                p[0] = SH4_OPCODE_RTS;
                p[1] = SH4_OPCODE_NOP;
                dcache_flush_range((uint32_t)p, 2 * sizeof(uint16_t));
                icache_flush_range((uint32_t)p, 2 * sizeof(uint16_t));
            }
        }
    }
}

static void naomi_bgd1_skip_branch(uint8_t *dst, uint32_t off, uint32_t size, uint16_t op) {
    uint16_t *p;

    if(size < off + sizeof(uint16_t)) {
        return;
    }
    p = (uint16_t *)(dst + off);
    if(*p != 0x8902) {
        return;
    }
    *p = op;
    dcache_flush_range((uint32_t)p, sizeof(uint16_t));
    icache_flush_range((uint32_t)p, sizeof(uint16_t));
}

static void naomi_bgd1_rom_ret(uint8_t *dst, uint32_t size, uint32_t off,
    uint16_t op0, uint16_t op1, uint32_t lit_off, uint32_t lit) {
    uint16_t *p;

    if(size < off + 3 * sizeof(uint16_t) || size < lit_off + sizeof(uint32_t)) {
        return;
    }
    if(*(uint32_t *)(dst + lit_off) != lit) {
        return;
    }
    p = (uint16_t *)(dst + off);
    if(p[0] != op0 || p[1] != op1) {
        return;
    }
    p[0] = SH4_OPCODE_MOV_0_R0;
    p[1] = SH4_OPCODE_RTS;
    p[2] = SH4_OPCODE_NOP;
    dcache_flush_range((uint32_t)p, 3 * sizeof(uint16_t));
    icache_flush_range((uint32_t)p, 3 * sizeof(uint16_t));
}

static void naomi_bgd1_rom_peek(uint8_t *dst, uint32_t size) {
    uint16_t *peek;
    uint16_t *poke;

    if(size < 0x90740 + sizeof(uint32_t)) {
        return;
    }
    if(*(uint32_t *)(dst + 0x9073c) != 0xa0200000
        || *(uint32_t *)(dst + 0x90740) != 0xa0200004) {
        return;
    }
    peek = (uint16_t *)(dst + 0x9063e);
    poke = (uint16_t *)(dst + 0x90642);
    if(*peek != 0x6032 || *poke != 0x2202) {
        return;
    }
    *peek = SH4_OPCODE_MOV_0_R0;
    *poke = SH4_OPCODE_NOP;
    dcache_flush_range((uint32_t)peek, (uint32_t)((uint8_t *)poke - (uint8_t *)peek) + sizeof(uint16_t));
    icache_flush_range((uint32_t)peek, (uint32_t)((uint8_t *)poke - (uint8_t *)peek) + sizeof(uint16_t));
}

static void naomi_bgd1_rom_skip(uint8_t *dst, uint32_t size) {
    static const struct {
        uint32_t off;
        uint16_t op0;
        uint16_t op1;
        uint32_t lit;
        uint32_t addr;
    } rom[] = {
        { 0x8e190, 0x2fe6, 0x2fd6, 0x8e20c, 0xa0200000 },
        { 0x8e220, 0x2fe6, 0x2fd6, 0x8e344, 0xa0200000 },
        { 0x8e350, 0x2fe6, 0x2fd6, 0x8e424, 0xa0200000 },
        { 0x8e440, 0xd239, 0xd338, 0x8e528, 0xa020000c },
        { 0x8f2a0, 0xd548, 0xd649, 0x8f3c4, 0xa02001f8 },
        { 0x8f2c0, 0xd542, 0xd643, 0x8f3cc, 0xa0200208 },
        { 0x8f2e0, 0xd13e, 0xd33c, 0x8f3d8, 0xa0200218 }
    };
    uint32_t i;

    naomi_bgd1_rom_peek(dst, size);
    for(i = 0; i < sizeof(rom) / sizeof(rom[0]); i++) {
        naomi_bgd1_rom_ret(dst, size, rom[i].off, rom[i].op0, rom[i].op1,
            rom[i].lit, rom[i].addr);
    }
}

static void naomi_bgd1_game(uint8_t *dst, uint32_t size) {
    static const uint32_t bt[] = { 0x71fd8, 0x72086 };
    uint16_t *p;
    uint32_t i;

    if(size < 0x8faf0 + 0x1e + sizeof(uint16_t)) {
        return;
    }
    if(*(uint16_t *)(dst + 0x8faf0) != 0x4f22
        || *(uint16_t *)(dst + 0x8faf0 + 0x0e) != 0xe044
        || *(uint16_t *)(dst + 0x8faf0 + 0x1e) != 0x422b) {
        return;
    }
    p = (uint16_t *)(dst + 0x8faf0);
    p[0] = SH4_OPCODE_RTS;
    p[1] = SH4_OPCODE_NOP;
    dcache_flush_range((uint32_t)p, 2 * sizeof(uint16_t));
    icache_flush_range((uint32_t)p, 2 * sizeof(uint16_t));
    for(i = 0; i < sizeof(bt) / sizeof(bt[0]); i++) {
        naomi_bgd1_skip_branch(dst, bt[i], size, SH4_OPCODE_BRA | 2);
    }
    naomi_bgd1_rom_skip(dst, size);
}

static void naomi_bgd1_menu(uint8_t *dst, uint32_t size) {
    static const uint32_t bt[] = { 0xcfb8, 0xd066 };
    uint16_t *p;
    uint32_t i;

    for(i = 0; i < sizeof(bt) / sizeof(bt[0]); i++) {
        naomi_bgd1_skip_branch(dst, bt[i], size, SH4_OPCODE_BRA | 2);
    }
    if(size < 0x562 + 10) {
        return;
    }
    p = (uint16_t *)(dst + 0x562);
    if(p[0] != (SH4_OPCODE_MOVL_PC_RN(1) | 0x11) || p[2] != 0x410b) {
        return;
    }
    p[0] = SH4_OPCODE_MOVL_PC_RN(0) | 1;
    p[1] = SH4_OPCODE_JMP_R0;
    p[2] = SH4_OPCODE_NOP;
    *(uint32_t *)(dst + 0x562 + 6) = naomi_reloc_addr((uint32_t)naomi_enter_game);
    dcache_flush_range((uint32_t)p, 10);
    icache_flush_range((uint32_t)p, 10);
}

static void naomi_skip_g1_bank(uint8_t *dst, uint32_t size) {
    uint32_t i;

    for(i = 0; i + 5 * sizeof(uint16_t) <= size; i += 2) {
        uint16_t *p = (uint16_t *)(dst + i);
        uint32_t disp;
        uint32_t poff;

        if((p[0] & SH4_OPCODE_MOVL_PC_MASK) != SH4_OPCODE_MOVL_PC_RN(2)) {
            continue;
        }
        if(p[1] != 0x6362 || p[2] != 0x2232 || p[3] != 0xe001 || p[4] != SH4_OPCODE_RTS) {
            continue;
        }
        disp = p[0] & 0xff;
        poff = (i & ~3) + 4 + disp * 4;
        if(poff + sizeof(uint32_t) > size || *(uint32_t *)(dst + poff) != 0xa05f7000) {
            continue;
        }
        p[0] = SH4_OPCODE_MOV_IMM_RN(0, 1);
        p[1] = SH4_OPCODE_RTS;
        p[2] = SH4_OPCODE_NOP;
        dcache_flush_range((uint32_t)p, 3 * sizeof(uint16_t));
        icache_flush_range((uint32_t)p, 3 * sizeof(uint16_t));
    }
}

static void naomi_bgd1_idle(uint8_t *dst, uint32_t size) {
    uint32_t i;

    for(i = 0; i + 6 * sizeof(uint16_t) <= size; i += 2) {
        uint16_t *p = (uint16_t *)(dst + i);
        uint32_t disp;
        uint32_t poff;

        if((p[0] & SH4_OPCODE_MOVL_PC_MASK) != SH4_OPCODE_MOVL_PC_RN(0)) {
            continue;
        }
        if(p[1] != 0x6202 || p[2] != 0x2228 || p[3] != 0x8903
            || p[4] != SH4_OPCODE_RTS || p[5] != SH4_OPCODE_MOV_0_R0) {
            continue;
        }
        disp = p[0] & 0xff;
        poff = (i & ~3) + 4 + disp * 4;
        if(poff + sizeof(uint32_t) > size || *(uint32_t *)(dst + poff) != 0xa05f7418) {
            continue;
        }
        p[0] = SH4_OPCODE_MOV_IMM_RN(0, 1);
        p[1] = SH4_OPCODE_RTS;
        p[2] = SH4_OPCODE_NOP;
        dcache_flush_range((uint32_t)p, 3 * sizeof(uint16_t));
        icache_flush_range((uint32_t)p, 3 * sizeof(uint16_t));
    }
}

static void naomi_bgd1_test_enter(uint8_t *dst, uint32_t size) {
    naomi_bios_keep(dst, size);
    naomi_skip_g1_bank(dst, size);
    naomi_bgd1_idle(dst, size);
    if(size > 0x100000) {
        naomi_bgd1_game(dst, size);
        return;
    }
    naomi_bgd1_menu(dst, size);
}

static int naomi_bhl0_ret(uint8_t *dst, uint32_t size, uint32_t off, uint32_t lit_off) {
    uint16_t *p;

    if(size < off + 3 * sizeof(uint16_t) || size < lit_off + sizeof(uint32_t)) {
        return 0;
    }
    if(*(uint32_t *)(dst + lit_off) != 0xa0200000) {
        return 0;
    }
    p = (uint16_t *)(dst + off);
    if(p[0] != 0x2fe6 || p[1] != 0x2fd6) {
        return 0;
    }
    p[0] = SH4_OPCODE_MOV_0_R0;
    p[1] = SH4_OPCODE_RTS;
    p[2] = SH4_OPCODE_NOP;
    dcache_flush_range((uint32_t)p, 3 * sizeof(uint16_t));
    icache_flush_range((uint32_t)p, 3 * sizeof(uint16_t));
    return 1;
}

static int naomi_bhl0_nop_store(uint8_t *dst, uint32_t size, uint32_t off, uint32_t lit_off) {
    uint16_t *p;

    if(size < off + sizeof(uint16_t) || size < lit_off + sizeof(uint32_t)) {
        return 0;
    }
    if(*(uint32_t *)(dst + lit_off) != 0xa0200000) {
        return 0;
    }
    p = (uint16_t *)(dst + off);
    if(*p != 0x2642) {
        return 0;
    }
    *p = SH4_OPCODE_NOP;
    dcache_flush_range((uint32_t)p, sizeof(uint16_t));
    icache_flush_range((uint32_t)p, sizeof(uint16_t));
    return 1;
}

static int naomi_bhl0_peek(uint8_t *dst, uint32_t size) {
    uint16_t *load;
    uint16_t *store;

    if(size < 0x908e0 + sizeof(uint32_t)) {
        return 0;
    }
    if(*(uint32_t *)(dst + 0x908dc) != 0xa0200000
        || *(uint32_t *)(dst + 0x908e0) != 0xa0200004) {
        return 0;
    }
    load = (uint16_t *)(dst + 0x907de);
    store = (uint16_t *)(dst + 0x907e2);
    if(*load != 0x6032 || *store != 0x2202) {
        return 0;
    }
    *load = SH4_OPCODE_MOV_0_R0;
    *store = SH4_OPCODE_NOP;
    dcache_flush_range((uint32_t)load, (uint32_t)((uint8_t *)store - (uint8_t *)load) + sizeof(uint16_t));
    icache_flush_range((uint32_t)load, (uint32_t)((uint8_t *)store - (uint8_t *)load) + sizeof(uint16_t));
    return 1;
}

static int naomi_bhl0_bank(uint8_t *dst, uint32_t size) {
    uint16_t *p;

    if(size < 0x8f2a4 + sizeof(uint32_t)) {
        return 0;
    }
    if(*(uint32_t *)(dst + 0x8f2a4) != 0xa05f7000) {
        return 0;
    }
    p = (uint16_t *)(dst + 0x8f270);
    if(p[0] != 0xd20c || p[1] != 0x6362 || p[2] != 0x2232 || p[3] != 0xe001) {
        return 0;
    }
    p[2] = SH4_OPCODE_NOP;
    dcache_flush_range((uint32_t)p, 4 * sizeof(uint16_t));
    icache_flush_range((uint32_t)p, 4 * sizeof(uint16_t));
    return 1;
}

static int naomi_bhl0_dma(uint8_t *dst, uint32_t size) {
    uint16_t *p;

    if(size < 0x88e0c + sizeof(uint32_t)) {
        return 0;
    }
    if(*(uint32_t *)(dst + 0x88e0c) != 0xa05f7418) {
        return 0;
    }
    p = (uint16_t *)(dst + 0x88d90);
    if(p[0] != 0x2fe6 || p[1] != 0x7ffc) {
        return 0;
    }
    naomi_dma_stub_apply(dst, 0x88d90);
    return 1;
}

static int naomi_bhl0_exit(uint8_t *dst, uint32_t size) {
    uint16_t *p;

    if(size < 0x2f3c0 + sizeof(uint32_t)) {
        return 0;
    }
    if(*(uint32_t *)(dst + 0x2f3c0) != 0xa0000000) {
        return 0;
    }
    p = (uint16_t *)(dst + 0x2f2a0);
    if(p[0] != 0x4f22 || p[1] != 0x7ffc || p[2] != 0xbb74 || p[3] != 0x0009) {
        return 0;
    }
    p[0] = SH4_OPCODE_MOVL_PC_RN(0) | 1;
    p[1] = SH4_OPCODE_JMP_R0;
    p[2] = SH4_OPCODE_NOP;
    *(uint32_t *)(dst + 0x2f2a0 + 8) = naomi_reloc_addr((uint32_t)naomi_enter_game);
    dcache_flush_range((uint32_t)p, 12);
    icache_flush_range((uint32_t)p, 12);
    return 1;
}

static void naomi_bhl0_rom(uint8_t *dst, uint32_t size) {
    static const struct {
        uint32_t off;
        uint32_t lit;
    } ret[] = {
        { 0x8e330, 0x8e3ac },
        { 0x8e3c0, 0x8e4e4 },
        { 0x8e4f0, 0x8e5c4 }
    };
    static const struct {
        uint32_t off;
        uint32_t lit;
    } store[] = {
        { 0x8e350, 0x8e3ac },
        { 0x8e3e0, 0x8e4e4 }
    };
    uint32_t i;
    int n = 0;

    naomi_bios_keep(dst, size);
    for(i = 0; i < sizeof(ret) / sizeof(ret[0]); i++) {
        n += naomi_bhl0_ret(dst, size, ret[i].off, ret[i].lit);
    }
    for(i = 0; i < sizeof(store) / sizeof(store[0]); i++) {
        n += naomi_bhl0_nop_store(dst, size, store[i].off, store[i].lit);
    }
    n += naomi_bhl0_peek(dst, size);
    n += naomi_bhl0_bank(dst, size);
    n += naomi_bhl0_dma(dst, size);
    n += naomi_bhl0_exit(dst, size);
    LOGF("BHL0 rom %d\n", n);
    (void)n;
}

#define BDB1_DMA_SWAP_OFF 8
#define BDB1_DMA_SWAP_DST 10
#define BDB1_DMA_MOVL_R5_SP 0x52
#define BDB1_DMA_MOVL_R4_SP4 0x41
#define BDB1_DMA_WAIT_LIT 0x34

static void naomi_bdb1_cart(uint8_t *dst, uint32_t size) {
    static const uint8_t pio_sig[] = {
        0x19, 0x92, 0x43, 0x67, 0x12, 0xd3, 0x29, 0x47
    };
    static const uint8_t dma_sig[] = {
        0xe6, 0x2f, 0xf8, 0x7f, 0x68, 0x26, 0xe0, 0xe3
    };
    static const uint8_t dma_swap_sig[] = {
        0xe6, 0x2f, 0xd6, 0x2f, 0xf8, 0x7f, 0x68, 0x26,
        0xe0, 0xe2
    };
    uint8_t dma_swap[sizeof(dma_stub_tmpl)];
    uint32_t i;
    uint32_t start;

    for(i = 0; i + sizeof(pio_stub) <= size; i += 2) {
        if(memcmp(dst + i, pio_sig, sizeof(pio_sig)) != 0) {
            continue;
        }
        start = naomi_align4(dst, i, sizeof(pio_stub), size);
        if(start == 0xffffffff || !memcmp(dst + start, pio_stub, 8)) {
            continue;
        }
        memcpy(dst + start, pio_stub, sizeof(pio_stub));
    }
    for(i = 0; i + sizeof(dma_stub_tmpl) <= size; i += 2) {
        if(memcmp(dst + i, dma_sig, sizeof(dma_sig)) != 0) {
            continue;
        }
        naomi_dma_stub_patch(dst, i, size);
    }
    memcpy(dma_swap, dma_stub_tmpl, sizeof(dma_swap));
    dma_swap[BDB1_DMA_SWAP_OFF] = BDB1_DMA_MOVL_R5_SP;
    dma_swap[BDB1_DMA_SWAP_DST] = BDB1_DMA_MOVL_R4_SP4;
    *(uint32_t *)(dma_swap + BDB1_DMA_WAIT_LIT) = naomi_reloc_addr((uint32_t)naomi_cart_wait_dma);
    for(i = 0; i + sizeof(dma_swap) <= size; i += 2) {
        if(memcmp(dst + i, dma_swap_sig, sizeof(dma_swap_sig)) != 0) {
            continue;
        }
        start = naomi_align4(dst, i, sizeof(dma_swap), size);
        if(start == 0xffffffff || !memcmp(dst + start, dma_swap, 8)) {
            continue;
        }
        memcpy(dst + start, dma_swap, sizeof(dma_swap));
    }
    dcache_flush_range((uint32_t)dst, size);
    icache_flush_range((uint32_t)dst, size);
}

/* Slots 0x40..0x4c already hold P2 addresses. Drop the extra 0xa0000000. */
static int naomi_bcj0_unbias(uint8_t *dst, uint32_t size, uint32_t off,
    uint32_t lit) {
    uint16_t *p;
    uint16_t imm;

    if(size < lit + sizeof(uint32_t) || size < off + 8 * sizeof(uint16_t)) {
        return 0;
    }
    if(*(uint32_t *)(dst + lit) != 0xa0000000) {
        return 0;
    }
    p = (uint16_t *)(dst + off);
    if(p[0] != 0x7ffc) {
        return 0;
    }
    imm = p[2];
    if(imm != 0xe040 && imm != 0xe044 && imm != 0xe048 && imm != 0xe04c) {
        return 0;
    }
    if((p[6] & 0xff0f) != 0x340c) {
        return 0;
    }
    p[6] = SH4_OPCODE_NOP;
    dcache_flush_range((uint32_t)(p + 6), sizeof(uint16_t));
    icache_flush_range((uint32_t)(p + 6), sizeof(uint16_t));
    return 1;
}

static int naomi_bcj0_sega(uint8_t *dst, uint32_t size, uint32_t store,
    uint32_t start) {
    uint16_t *p;

    if(size < start + 12 || size < store + sizeof(uint16_t)) {
        return 0;
    }
    if(*(uint16_t *)(dst + store) != 0x2462
        || *(uint32_t *)(dst + start) != 0x8c00c000
        || *(uint32_t *)(dst + start + 4) != 0x41474553
        || *(uint32_t *)(dst + start + 8) != 0x8c00f400) {
        return 0;
    }
    p = (uint16_t *)(dst + store);
    *p = SH4_OPCODE_NOP;
    dcache_flush_range((uint32_t)p, sizeof(uint16_t));
    icache_flush_range((uint32_t)p, sizeof(uint16_t));
    return 1;
}

static void naomi_bcj0_test(uint8_t *dst, uint32_t size) {
    static const uint32_t game_off[] = { 0x28060, 0x28076, 0x2808c, 0x280ac };
    static const uint32_t test_off[] = { 0x3dde, 0x3df2, 0x3e08, 0x3e28 };
    uint32_t i;
    int n = 0;

    naomi_bcj0_sega(dst, size, 0x505ce, 0x50750);
    naomi_bcj0_sega(dst, size, 0xe8ee, 0xea70);
    for(i = 0; i < sizeof(game_off) / sizeof(game_off[0]); i++) {
        n += naomi_bcj0_unbias(dst, size, game_off[i], 0x28108);
    }
    for(i = 0; i < sizeof(test_off) / sizeof(test_off[0]); i++) {
        n += naomi_bcj0_unbias(dst, size, test_off[i], 0x3e84);
    }
    if(n) {
        LOGF("NAOMI BCJ0 boot %d\n", n);
    }
    (void)n;
}

static int naomi_bcf0_game(uint8_t *dst, uint32_t size) {
    int patched = 0;

    if(PHYS_ADDR((uint32_t)dst) != 0x0c020000 || size <= 0x82374) {
        return 0;
    }
    if(*(uint16_t *)(dst + 0x82290) == 0x2118
        && *(uint16_t *)(dst + 0x82292) == 0x8b05
        && *(uint16_t *)(dst + 0x82370) == 0x2118
        && *(uint16_t *)(dst + 0x82372) == 0x8b05) {
        *(uint16_t *)(dst + 0x82292) = SH4_OPCODE_NOP;
        *(uint16_t *)(dst + 0x82372) = SH4_OPCODE_NOP;
        patched = 1;
    }
    if(*(uint16_t *)(dst + 0x14466) == 0x880e
        && *(uint16_t *)(dst + 0x14468) == 0x8d0e
        && *(uint16_t *)(dst + 0x1446c) == 0xafe8
        && *(uint16_t *)(dst + 0x14482) == 0x8802
        && *(uint16_t *)(dst + 0x14484) == 0x8fdc
        && *(uint16_t *)(dst + 0x14486) == 0xe410) {
        *(uint16_t *)(dst + 0x1446c) = 0xa00b;
        *(uint16_t *)(dst + 0x14484) = 0x8f00;
        patched = 1;
    }
    if(*(uint32_t *)(dst + 0x811d0) == 0xa1008000
        && *(uint16_t *)(dst + 0x81210) == SH4_OPCODE_NOP) {
        *(uint32_t *)(dst + 0x811d0) = 0x0c0a1210;
        patched = 1;
    }
    if(*(uint16_t *)(dst + 0x80f40) == 0x2fe6
        && *(uint16_t *)(dst + 0x80f42) == 0x7ff0) {
        *(uint16_t *)(dst + 0x80f40) = SH4_OPCODE_RTS;
        *(uint16_t *)(dst + 0x80f42) = SH4_OPCODE_NOP;
        patched = 1;
    }
    if(*(uint16_t *)(dst + 0x812f8) == 0x61e3
        && *(uint16_t *)(dst + 0x812fa) == 0x7140
        && *(uint16_t *)(dst + 0x813aa) == 0xe000) {
        *(uint16_t *)(dst + 0x812f8) = 0xa057;
        patched = 1;
    }
    if(patched) {
        LOGF("NAOMI BCF0 single board\n");
    }
    if(*(uint16_t *)(dst + 0x12180) == 0x2fe6
        && *(uint16_t *)(dst + 0x12182) == 0x6ef3
        && *(uint16_t *)(dst + 0x12184) == 0xe1fc
        && *(uint16_t *)(dst + 0x12186) == 0x2419
        && *(uint32_t *)(dst + 0x121e8) == 0xa05f7008) {
        *(uint16_t *)(dst + 0x12180) = 0x6043;
        *(uint16_t *)(dst + 0x12182) = 0x6453;
        *(uint16_t *)(dst + 0x12184) = 0x6503;
        *(uint16_t *)(dst + 0x12186) = SH4_OPCODE_NOP;
        memcpy(dst + 0x12188, pio_stub, sizeof(pio_stub));
        *(uint16_t *)(dst + 0x121aa) = 0xe000;
        patched = 1;
        LOGF("NAOMI BCF0 cart pio\n");
    }
    if(*(uint16_t *)(dst + 0x123e0) == 0x2f86
        && *(uint16_t *)(dst + 0x123e2) == 0x2fe6
        && *(uint16_t *)(dst + 0x123e4) == 0x6ef3
        && *(uint32_t *)(dst + 0x12478) == 0xa05f7404) {
        *(uint16_t *)(dst + 0x123e0) = 0x6043;
        *(uint16_t *)(dst + 0x123e2) = 0x6453;
        *(uint16_t *)(dst + 0x123e4) = 0x6503;
        *(uint16_t *)(dst + 0x123e6) = SH4_OPCODE_NOP;
        naomi_dma_stub_apply(dst, 0x123e8);
        *(uint16_t *)(dst + 0x12414) = 0xe000;
        patched = 1;
        LOGF("NAOMI BCF0 cart dma\n");
    }
    if(*(uint16_t *)(dst + 0x125ca) == 0xd147
        && *(uint16_t *)(dst + 0x125ce) == 0x918a
        && *(uint16_t *)(dst + 0x125d0) == 0x2218
        && *(uint16_t *)(dst + 0x125d2) == 0x8f15
        && *(uint16_t *)(dst + 0x125e4) == SH4_OPCODE_NOP
        && *(uint16_t *)(dst + 0x1262e) == 0x2212
        && *(uint16_t *)(dst + 0x12634) == 0x2212
        && *(uint16_t *)(dst + 0x1263a) == 0x2118
        && *(uint16_t *)(dst + 0x1263c) == 0x8d4d
        && *(uint16_t *)(dst + 0x1264a) == 0x2212
        && *(uint16_t *)(dst + 0x12f60) == 0xa016
        && *(uint16_t *)(dst + 0x12f64) == SH4_OPCODE_NOP
        && *(uint16_t *)(dst + 0x12f80) == 0x61b2
        && *(uint16_t *)(dst + 0x12f84) == 0x8b04) {
        *(uint16_t *)(dst + 0x125ca) = 0xd106;
        *(uint16_t *)(dst + 0x125ce) = 0x2228;
        *(uint16_t *)(dst + 0x125d0) = 0x8f16;
        *(uint16_t *)(dst + 0x125d2) = 0xe200;
        *(uint32_t *)(dst + 0x125e4) = 0x0c1c124c;
        *(uint16_t *)(dst + 0x1262e) = SH4_OPCODE_NOP;
        *(uint16_t *)(dst + 0x12634) = SH4_OPCODE_NOP;
        *(uint16_t *)(dst + 0x1263c) = SH4_OPCODE_NOP;
        *(uint16_t *)(dst + 0x1264a) = SH4_OPCODE_NOP;
        *(uint16_t *)(dst + 0x12f64) = 0xd103;
        *(uint16_t *)(dst + 0x12f66) = 0x410b;
        *(uint16_t *)(dst + 0x12f68) = SH4_OPCODE_NOP;
        *(uint16_t *)(dst + 0x12f6a) = 0xa011;
        *(uint16_t *)(dst + 0x12f6c) = SH4_OPCODE_NOP;
        *(uint32_t *)(dst + 0x12f74) = 0x0c0325c0;
        *(uint16_t *)(dst + 0x12f84) = 0x8bee;
        patched = 1;
        LOGF("NAOMI BCF0 cart done\n");
    }
    if(*(uint32_t *)(dst + 0xc0438) == 0x0c0e13e0
        && *(uint32_t *)(dst + 0xc15ac) == 0xa05f6900
        && *(uint16_t *)(dst + 0xc13d4) == SH4_OPCODE_NOP
        && *(uint16_t *)(dst + 0xc13de) == SH4_OPCODE_NOP) {
        *(uint16_t *)(dst + 0xc13d4) = 0xd175;
        *(uint16_t *)(dst + 0xc13d6) = 0xe250;
        *(uint16_t *)(dst + 0xc13d8) = 0x4208;
        *(uint16_t *)(dst + 0xc13da) = 0x7210;
        *(uint16_t *)(dst + 0xc13dc) = 0x2212;
        *(uint16_t *)(dst + 0xc13de) = 0xa000;
        *(uint32_t *)(dst + 0xc0438) = 0x0c0e13d4;
        patched = 1;
        LOGF("NAOMI BCF0 irq ack\n");
    }
    if(*(uint16_t *)(dst + 0x12c08) == 0x9219
        && *(uint16_t *)(dst + 0x12c0a) == 0x212b
        && *(uint16_t *)(dst + 0x12c0c) == 0x2312) {
        *(uint16_t *)(dst + 0x12c0a) = SH4_OPCODE_NOP;
        *(uint16_t *)(dst + 0x12c0c) = SH4_OPCODE_NOP;
        patched = 1;
        LOGF("NAOMI BCF0 g1 irq\n");
    }
    if(*(uint16_t *)(dst + 0x84e60) == 0x2fe6
        && *(uint16_t *)(dst + 0x84e62) == 0x6ef3
        && *(uint32_t *)(dst + 0x84ea0) == 0xa05f74b8) {
        *(uint16_t *)(dst + 0x84e60) = SH4_OPCODE_RTS;
        *(uint16_t *)(dst + 0x84e62) = SH4_OPCODE_NOP;
        patched = 1;
        LOGF("NAOMI BCF0 g1 setup\n");
    }
    if(*(uint16_t *)(dst + 0x84ec0) == 0x2fe6
        && *(uint16_t *)(dst + 0x84ec2) == 0x6ef3
        && *(uint32_t *)(dst + 0x84efc) == 0xa05f74b8) {
        *(uint16_t *)(dst + 0x84ec0) = SH4_OPCODE_RTS;
        *(uint16_t *)(dst + 0x84ec2) = SH4_OPCODE_NOP;
        patched = 1;
    }
    if(*(uint16_t *)(dst + 0x12af2) == 0xd154
        && *(uint16_t *)(dst + 0x12af6) == 0x2122
        && *(uint32_t *)(dst + 0x12c44) == 0xa05f7490) {
        *(uint16_t *)(dst + 0x12af2) = 0xa008;
        *(uint16_t *)(dst + 0x12af4) = SH4_OPCODE_NOP;
        patched = 1;
        LOGF("NAOMI BCF0 g1 timing\n");
    }
    if(*(uint16_t *)(dst + 0x12828) == 0xd12a
        && *(uint16_t *)(dst + 0x1282a) == 0x410b
        && *(uint16_t *)(dst + 0x1282c) == 0x6ef3) {
        *(uint16_t *)(dst + 0x1282a) = 0xa049;
        patched = 1;
        LOGF("NAOMI BCF0 rom check\n");
    }
    if(*(uint16_t *)(dst + 0x12b18) == 0xd14f
        && *(uint32_t *)(dst + 0x12c58) == 0x00400000) {
        *(uint32_t *)(dst + 0x12c58) = 0x00800000;
        patched = 1;
        LOGF("NAOMI BCF0 flash base\n");
    }
    if(*(uint16_t *)(dst + 0x12b64) == 0x4b0b
        && *(uint16_t *)(dst + 0x12b66) == 0xe620) {
        *(uint16_t *)(dst + 0x12b66) = 0xe618;
        patched = 1;
    }
    if(*(uint16_t *)(dst + 0x12b76) == 0x410b
        && *(uint16_t *)(dst + 0x12b7a) == 0xc350) {
        *(uint16_t *)(dst + 0x12b7a) = SH4_OPCODE_NOP;
        patched = 1;
    }
    if(*(uint16_t *)(dst + 0x12b98) == 0x480b
        && *(uint16_t *)(dst + 0x12b9c) == 0xc350) {
        *(uint16_t *)(dst + 0x12b9c) = SH4_OPCODE_NOP;
        patched = 1;
    }
    if(*(uint16_t *)(dst + 0x44fe0) == 0x2fe6
        && *(uint16_t *)(dst + 0x44fe2) == 0x6ef3
        && *(uint16_t *)(dst + 0x44fe4) == 0xc350
        && *(uint16_t *)(dst + 0x44fe6) == 0xaffe) {
        *(uint16_t *)(dst + 0x44fe0) = SH4_OPCODE_RTS;
        *(uint16_t *)(dst + 0x44fe2) = SH4_OPCODE_NOP;
        patched = 1;
        LOGF("NAOMI BCF0 flash halt\n");
    }
    if(size > 0xc270a
        && *(uint16_t *)(dst + 0xc2702) == 0x5011
        && *(uint16_t *)(dst + 0xc2704) == 0x8806
        && *(uint16_t *)(dst + 0xc2706) == 0x8901
        && *(uint16_t *)(dst + 0xc2708) == 0xaffe
        && *(uint16_t *)(dst + 0xc270a) == SH4_OPCODE_NOP) {
        *(uint16_t *)(dst + 0xc2708) = SH4_OPCODE_NOP;
        patched = 1;
        LOGF("NAOMI BCF0 game ready\n");
    }
    return patched;
}

static int naomi_bcf0_test(uint8_t *dst, uint32_t size) {
    int patched = 0;

    if(PHYS_ADDR((uint32_t)dst) != 0x0c180000 || size <= 0x12680) {
        return 0;
    }
    if(*(uint16_t *)(dst + 0x1257c) == 0xd340
        && *(uint16_t *)(dst + 0x1257e) == 0x9479
        && *(uint32_t *)(dst + 0x12680) == 0xa05f7490) {
        *(uint16_t *)(dst + 0x1257c) = 0xa009;
        *(uint16_t *)(dst + 0x1257e) = SH4_OPCODE_NOP;
        patched = 1;
        LOGF("NAOMI BCF0 test g1\n");
    }
    if(*(uint16_t *)(dst + 0x125a8) == 0xd23c
        && *(uint32_t *)(dst + 0x1269c) == 0x00400000) {
        *(uint32_t *)(dst + 0x1269c) = 0x00800000;
        patched = 1;
        LOGF("NAOMI BCF0 test flash\n");
    }
    if(*(uint16_t *)(dst + 0x125bc) == 0xd23a
        && *(uint16_t *)(dst + 0x125be) == 0xe620) {
        *(uint16_t *)(dst + 0x125be) = 0xe618;
        patched = 1;
    }
    if(*(uint16_t *)(dst + 0x125dc) == 0x8b00
        && *(uint16_t *)(dst + 0x125de) == 0xc350) {
        *(uint16_t *)(dst + 0x125de) = SH4_OPCODE_NOP;
        patched = 1;
    }
    if(*(uint16_t *)(dst + 0x125ec) == 0x8900
        && *(uint16_t *)(dst + 0x125ee) == 0xc350) {
        *(uint16_t *)(dst + 0x125ee) = SH4_OPCODE_NOP;
        patched = 1;
    }
    if(*(uint16_t *)(dst + 0x11faa) == 0xd129
        && *(uint16_t *)(dst + 0x11fac) == 0x6753
        && *(uint16_t *)(dst + 0x11fae) == 0x6373
        && *(uint16_t *)(dst + 0x11fb0) == 0x4329
        && *(uint32_t *)(dst + 0x1205c) == 0xa05f7000) {
        *(uint16_t *)(dst + 0x11faa) = 0xa001;
        *(uint16_t *)(dst + 0x11fac) = SH4_OPCODE_NOP;
        *(uint16_t *)(dst + 0x11fb0) = 0x6043;
        *(uint16_t *)(dst + 0x11fb2) = 0x6453;
        *(uint16_t *)(dst + 0x11fb4) = 0x6503;
        *(uint16_t *)(dst + 0x11fb6) = SH4_OPCODE_NOP;
        memcpy(dst + 0x11fb8, pio_stub, sizeof(pio_stub));
        *(uint16_t *)(dst + 0x11fda) = 0xe000;
        patched = 1;
        LOGF("NAOMI BCF0 test pio\n");
    }
    if(*(uint32_t *)(dst + 0x21a38) == 0xa1008000
        && *(uint32_t *)(dst + 0x21a3c) == 0xa1020000
        && *(uint32_t *)(dst + 0x21a40) == 0xa1040000
        && *(uint32_t *)(dst + 0x21a44) == 0xa1060000) {
        *(uint32_t *)(dst + 0x21a38) = 0x0c210000;
        *(uint32_t *)(dst + 0x21a3c) = 0x0c210100;
        *(uint32_t *)(dst + 0x21a40) = 0x0c210200;
        *(uint32_t *)(dst + 0x21a44) = 0x0c210300;
        patched = 1;
        LOGF("NAOMI BCF0 test g2\n");
    }
    if(size > 0x67010
        && *(uint32_t *)(dst + 0x1e5cc) == 0xa5000000
        && *(uint32_t *)(dst + 0x62bb0) == 0xa5000000
        && *(uint32_t *)(dst + 0x64744) == 0xa5000000
        && *(uint32_t *)(dst + 0x64d08) == 0xa5000000
        && *(uint32_t *)(dst + 0x67010) == 0xa5000000) {
        *(uint32_t *)(dst + 0x1e5cc) = 0x0c300000;
        *(uint32_t *)(dst + 0x62bb0) = 0x0c300000;
        *(uint32_t *)(dst + 0x64744) = 0x0c300000;
        *(uint32_t *)(dst + 0x64d08) = 0x0c300000;
        *(uint32_t *)(dst + 0x67010) = 0x0c300000;
        patched = 1;
        LOGF("NAOMI BCF0 test a5\n");
    }
    if(size > 0x62a8a
        && *(uint16_t *)(dst + 0x62a82) == 0x6032
        && *(uint16_t *)(dst + 0x62a84) == 0x8806
        && *(uint16_t *)(dst + 0x62a86) == 0x8901
        && *(uint16_t *)(dst + 0x62a88) == 0xaffe
        && *(uint16_t *)(dst + 0x62a8a) == SH4_OPCODE_NOP) {
        *(uint16_t *)(dst + 0x62a88) = SH4_OPCODE_NOP;
        patched = 1;
        LOGF("NAOMI BCF0 test ready\n");
    }
    return patched;
}

/* Rewrite cart reads in loaded code to gdGdcCartRead. Game-specific overlays
 * run first; Jambo/Crazy Taxi return without the generic scan. */
void naomi_patch_cart_read(uint8_t *dst, uint32_t size) {
    static const uint16_t win_head[5] = {
        0x2fa6, 0x2fb6, 0x2fc6, 0x2fd6, 0x2fe6
    };
    static const uint8_t win_stub[8] = {
        0x02, 0xd0, 0x2b, 0x40, 0x00, 0xd4, 0x09, 0x00
    };
    uint32_t caddr = CACHED_ADDR((uint32_t)dst);
    naomi_state_t *naomi = get_naomi();
    uint16_t *w;
    uint32_t i;
    int n_pio = 0;
    int n_dma = 0;
    int n_win = 0;
    int n_boot = 0;
    int n_gdst = 0;
    int n_mbox = 0;
    int patched = 0;

    if(size < 56) {
        return;
    }
    dcache_inval_range(caddr, size);
    dst = (uint8_t *)caddr;
#ifdef HAVE_NAOMI_FFB
    naomi_jvs_ffb_patch(dst, size);
#endif
    if(naomi->game_id == NAOMI_ID_BCF0) {
        if(naomi_bcf0_game(dst, size)) {
            patched = 1;
        }
        if(naomi_bcf0_test(dst, size)) {
            patched = 1;
        }
    }
    if(naomi->game_id == NAOMI_ID_BAL1
        && PHYS_ADDR((uint32_t)dst) == 0x0c020000
        && size > 0x97e) {
        if(*(uint16_t *)(dst + 0x97c) == 0x0708) {
            *(uint16_t *)(dst + 0x97c) = BAL1_IO_TEST_FRAMES;
            patched = 1;
            LOGF("NAOMI BAL1 I/O test %df\n", BAL1_IO_TEST_FRAMES);
        }
        if(*(uint16_t *)(dst + 0x3ce) == 0xe303) {
            *(uint16_t *)(dst + 0x3ce) = 0xe300 | BAL1_TEXT_FRAME_DELAY;
            *(uint16_t *)(dst + 0x406) = 0xe200 | BAL1_TEXT_FRAME_DELAY;
            *(uint16_t *)(dst + 0x440) = 0xe300 | BAL1_TEXT_FRAME_DELAY;
            *(uint16_t *)(dst + 0x498) = 0xe300 | BAL1_TEXT_FRAME_DELAY;
            *(uint16_t *)(dst + 0x4f2) = 0xe300 | BAL1_TEXT_FRAME_DELAY;
            *(uint16_t *)(dst + 0x55a) = 0xe200 | BAL1_TEXT_FRAME_DELAY;
            *(uint16_t *)(dst + 0x7f8) = 0xe300 | BAL1_TEXT_FRAME_DELAY;
            patched = 1;
            LOGF("NAOMI BAL1 text speedup (%df/char)\n", BAL1_TEXT_FRAME_DELAY);
        }
    }
    if(naomi->game_id == NAOMI_ID_ABC0
        && PHYS_ADDR((uint32_t)dst) == 0x0c021000
        && size > 0x424fe
        && *(uint16_t *)(dst + 0x424fc) == 0xaffe) {
        *(uint16_t *)(dst + 0x424fc) = SH4_OPCODE_NOP;
        *(uint16_t *)(dst + 0x424fe) = SH4_OPCODE_NOP;
        patched = 1;
        LOGF("NAOMI ABC0 boot spin nop\n");
    }
    if(naomi->game_id == NAOMI_ID_BBJ0
        && PHYS_ADDR((uint32_t)dst) == 0x0c021000
        && size > 0x720
        && *(uint16_t *)(dst + 0x71e) == 0xaffe) {
        *(uint16_t *)(dst + 0x71e) = SH4_OPCODE_NOP;
        *(uint16_t *)(dst + 0x720) = SH4_OPCODE_NOP;
        patched = 1;
        LOGF("NAOMI BBJ0 boot spin nop\n");
    }
    if(naomi->game_id == NAOMI_ID_BBK0
        && PHYS_ADDR((uint32_t)dst) == 0x0c020000
        && size > 0xc59b0) {
        typedef struct {
            uint32_t boot;
            uint32_t pio;
            uint32_t dma;
            uint32_t poll;
            uint32_t store_7068;
            uint32_t poke_7000;
            uint32_t gdst_ready;
            uint32_t win0;
            uint32_t win1;
            uint32_t win2;
        } bbk0_off_t;
        static const bbk0_off_t std = {
            0x1b28, 0xc5050, 0xc5080, 0xc59a0,
            0xc4ea0, 0xc5010, 0xc5100,
            0xc41c0, 0xc4250, 0xc4380
        };
        static const bbk0_off_t dx = {
            0x1ad8, 0xc4a70, 0xc4aa0, 0xc53c0,
            0xc48c0, 0xc4a30, 0xc4b20,
            0xc3be0, 0xc3c70, 0xc3da0
        };
        static const uint8_t rts_nop[] = { 0x0b, 0x00, 0x09, 0x00 };
        static const uint8_t ready[] = { 0x01, 0xe0, 0x0b, 0x00, 0x09, 0x00 };
        const bbk0_off_t *o = NULL;

        if(naomi_pio_head((uint16_t *)dst, std.pio, size)) {
            o = &std;
        }
        else if(naomi_pio_head((uint16_t *)dst, dx.pio, size)) {
            o = &dx;
        }
        if(o) {
            *(uint16_t *)(dst + o->boot) = SH4_OPCODE_NOP;
            *(uint16_t *)(dst + o->boot + 2) = SH4_OPCODE_NOP;
            memcpy(dst + o->pio, pio_stub, sizeof(pio_stub));
            naomi_dma_stub_apply(dst, o->dma);
            memcpy(dst + o->store_7068, rts_nop, sizeof(rts_nop));
            memcpy(dst + o->poke_7000, ready, sizeof(ready));
            memcpy(dst + o->win0, rts_nop, sizeof(rts_nop));
            memcpy(dst + o->win1, rts_nop, sizeof(rts_nop));
            naomi_replace_gdst(dst, size);
            dcache_flush_range(caddr, size);
            icache_flush_range(caddr, size);
            LOGF("NAOMI BBK0 overlay applied\n");
            return;
        }
    }
    /* Zombie Revenge: dump sites + shared pio/G1; skip generic DMA/window. */
    if(naomi->game_id == NAOMI_ID_BAD0
        && PHYS_ADDR((uint32_t)dst) == 0x0c020000
        && size > 0xcd5ac
        && *(uint16_t *)(dst + 0xc92c8) == 0x2fa6) {
        static const uint8_t nop6[] = { 0x09,0x00,0x09,0x00,0x09,0x00 };
        static const uint8_t nop_rts[] = { 0x09,0x00,0x0b,0x00,0x09,0x00 };
        static const uint8_t win[] = {
            0x03,0xc7,0x04,0x61,0x10,0x25,0x10,0x46,
            0xfb,0x8f,0x01,0x75,0x0b,0x00,0x09,0x00,
            0x0b,0x42,0x31,0x54,0x20,0xd1,0x12,0x63,
            0x20,0xd0,0x02,0x62,0x1b,0xd1,0x3c,0x32,
            0x01,0x72,0x12,0x63,0x26,0x33,0x01,0x8b,
            0x04,0xa0,0xe3,0x6c,0x18,0xd3,0x32,0x62
        };
        static const uint8_t dma0[] = { 0x22,0x4f,0xf0 };
        static const uint8_t dma1[] = {
            0x01,0xe0,0x42,0x2f,0x51,0x1f,0x62,0x1f,
            0x03,0x1f,0xf3,0x64,0x00,0xe5,0x00,0xe6,
            0x06,0xd0,0x02,0x60,0x0b,0x40,0x10,0xe7,
            0x05,0xd0
        };
        static const uint8_t dma2[] = {
            0x18,0x21,0xfc,0x8f,0x12,0x2f,0x10,0x7f,
            0x26,0x4f,0x0b,0x00,0x09,0x00,0x09,0x00,
            0xbc,0x00,0x00,0xac,0xac,0x00,0x00,0xac
        };

        memcpy(dst + 0x12be, nop6, sizeof(nop6));
        dst[0x12cc] = 0x53;
        dst[0x12d2] = 0x53;
        dst[0x12d8] = 0x53;
        dst[0x12f8] = 0x53;
        *(uint16_t *)(dst + 0x1308) = SH4_OPCODE_NOP;
        *(uint32_t *)(dst + 0x1338) = 0xffffffff;
        memcpy(dst + 0xc9284, nop6, sizeof(nop6));
        dst[0xc928c] = 0x01;
        memcpy(dst + 0xc92c8, win, sizeof(win));
        memcpy(dst + 0xcc232, nop6, sizeof(nop6));
        *(uint16_t *)(dst + 0xcc23e) = SH4_OPCODE_NOP;
        memcpy(dst + 0xcc240, pio_stub, sizeof(pio_stub));
        memcpy(dst + 0xcc290, dma0, sizeof(dma0));
        memcpy(dst + 0xcc294, dma1, sizeof(dma1));
        memcpy(dst + 0xcc2b0, dma2, sizeof(dma2));
        memcpy(dst + 0xcc310, nop6, sizeof(nop6));
        naomi_g1_poll((uint16_t *)dst, 0xccb66, size);
        naomi_g1_kick((uint16_t *)dst, 0xcd1f8, size);
        memcpy(dst + 0xcd5a6, nop_rts, sizeof(nop_rts));
        dcache_flush_range(caddr, size);
        icache_flush_range(caddr, size);
        LOGF("NAOMI BAD0 overlay applied\n");
        return;
    }
    /* Jambo Safari: known-good cart-read overlay, skip generic scan. */
    if(naomi->game_id == NAOMI_ID_BAU0
        && PHYS_ADDR((uint32_t)dst) == 0x0c020000
        && size > 0x308954) {
        static const uint8_t p0[] = { 0x09,0x00,0x09,0x00,0x09,0x00 };
        static const uint8_t p1[] = {
            0x22,0x4f,0xf0,0x7f,0x01,0xe0,0x42,0x2f,0x51,0x1f,0x62,0x1f,
            0x03,0x1f,0xf3,0x64,0x03,0xd0,0x0b,0x40,0x09,0x00,0x10,0x7f,
            0x26,0x4f,0x0b,0x00,0x09,0x00,0x00,0x00,0x00,0x00
        };
        static const uint32_t p1_wait = sizeof(p1) - 4;
        static const uint8_t p5[] = { 0x09,0x00 };
        static const uint8_t p6[] = { 0x09,0x00,0x09,0x00,0x09,0x00,0x09,0x00 };
        static const uint8_t p7[] = { 0x0b,0x00,0x09,0x00 };
        static const uint8_t p8[] = { 0x01 };
        static const uint8_t p9[] = { 0x72,0x23,0x0b,0x00,0x09,0x00 };
        static const uint8_t p10[] = { 0x09,0x00,0x09,0x00,0x09,0x00 };
        static const uint32_t copy = 0x0023f604;
        memcpy(dst + 0x000c85c2, p0, sizeof(p0));
        memcpy(dst + 0x000c85ce, p1, sizeof(p1));
        *(uint32_t *)(dst + 0x000c85ce + p1_wait) = naomi_reloc_addr((uint32_t)naomi_cart_read_sync);
        naomi_dma_stub_apply(dst, 0x000c8638);
        memcpy(dst + 0x000c8e08, p5, sizeof(p5));
        memcpy(dst + 0x000c8e0c, p6, sizeof(p6));
        memcpy(dst + 0x000c8e16, p7, sizeof(p7));
        memcpy(dst + 0x000c9348, p8, sizeof(p8));
        memcpy(dst + 0x000c934a, p9, sizeof(p9));
        memcpy(dst + 0x000cc0a6, p10, sizeof(p10));
        memcpy(dst + 0x000c85c2 + copy, p0, sizeof(p0));
        memcpy(dst + 0x000c85ce + copy, p1, sizeof(p1));
        *(uint32_t *)(dst + 0x000c85ce + copy + p1_wait) = naomi_reloc_addr((uint32_t)naomi_cart_read_sync);
        naomi_dma_stub_apply(dst, 0x000c8638 + copy);
        memcpy(dst + 0x000c8e08 + copy, p5, sizeof(p5));
        memcpy(dst + 0x000c8e0c + copy, p6, sizeof(p6));
        memcpy(dst + 0x000c8e16 + copy, p7, sizeof(p7));
        memcpy(dst + 0x000c9348 + copy, p8, sizeof(p8));
        memcpy(dst + 0x000c934a + copy, p9, sizeof(p9));
        dcache_flush_range(caddr, size);
        icache_flush_range(caddr, size);
        LOGF("NAOMI jambo overlay applied\n");
        return;
    }
    if(naomi->game_id == NAOMI_ID_BEE0
        && PHYS_ADDR((uint32_t)dst) == 0x0c020000
        && size > 0xf4786
        && *(uint16_t *)(dst + 0xf4640) == 0x2fe6
        && *(uint16_t *)(dst + 0xf46a0) == 0x2f86
        && *(uint16_t *)(dst + 0xf4780) == 0x2fe6) {
        static const uint8_t ready[] = { 0x01, 0xe0, 0x0b, 0x00, 0x09, 0x00 };

        naomi_dma_stub_apply(dst, 0xf4640);
        naomi_dma_stub_apply(dst, 0xf46a0);
        memcpy(dst + 0xf4780, ready, sizeof(ready));
#ifdef HAVE_NAOMI_FFB
        naomi_midi_ffb_patch(dst, size);
#endif
        dcache_flush_range(caddr, size);
        icache_flush_range(caddr, size);
        LOGF("NAOMI BEE0 cart stubs applied\n");
        return;
    }
    if(naomi->game_id == NAOMI_ID_BDG0
        && PHYS_ADDR((uint32_t)dst) == 0x0c020000
        && size > 0x16c406
        && *(uint16_t *)(dst + 0x16c350) == 0xd235
        && *(uint16_t *)(dst + 0x16c352) == 0x634d
        && *(uint16_t *)(dst + 0x16c380) == 0x2fe6
        && *(uint16_t *)(dst + 0x16c382) == 0x7ffc
        && *(uint16_t *)(dst + 0x16c400) == 0xd00f) {
        static const uint8_t ready[] = { 0x01, 0xe0, 0x0b, 0x00, 0x09, 0x00 };

        memcpy(dst + 0x16c350, pio_stub, sizeof(pio_stub));
        naomi_dma_stub_apply(dst, 0x16c380);
        memcpy(dst + 0x16c400, ready, sizeof(ready));
        naomi_replace_gdst(dst, size);
        if(*(uint32_t *)(dst + 0x16dd30) == 0xa05f7418
            && *(uint16_t *)(dst + 0x16dbc6) == 0x6242) {
            *(uint32_t *)(dst + 0x16dd30) = 0xac0000ac;
        }
        {
            static const uint32_t ata_off[] = {
                0x1750f0, 0x175100, 0x175130, 0x175890, 0x1758a0
            };
            static const uint16_t ata_op[] = {
                0xd325, 0xd222, 0xd515, 0xd208, 0xd30b
            };
            uint32_t n;

            for(n = 0; n < sizeof(ata_off) / sizeof(ata_off[0]); n++) {
                uint16_t *p = (uint16_t *)(dst + ata_off[n]);

                if(p[0] != ata_op[n]) {
                    continue;
                }
                p[0] = SH4_OPCODE_RTS;
                p[1] = SH4_OPCODE_NOP;
            }
        }
        static const uint32_t dma2[] = { 0x18f0b0, 0x18f100 };
        static const uint32_t reboot_lit[] = { 0x4a924, 0x848bc, 0x84a00, 0x84af4 };
        uint32_t n;

        if(*(uint16_t *)(dst + dma2[0]) == 0x2fe6
            && *(uint16_t *)(dst + dma2[1]) == 0x2fe6
            && *(uint32_t *)(dst + 0x18f164) == 0xa05f7404) {
            naomi_dma_stub_apply(dst, dma2[0]);
            naomi_dma_stub_apply(dst, dma2[1]);
        }
        if(*(uint16_t *)(dst + 0x4a8a0) == 0xd120
            && *(uint32_t *)(dst + reboot_lit[0]) == 0x0c1622a0) {
            for(n = 0; n < sizeof(reboot_lit) / sizeof(reboot_lit[0]); n++) {
                uint32_t *lit = (uint32_t *)(dst + reboot_lit[n]);

                if(*lit != 0x0c1622a0) {
                    continue;
                }
                *lit = 0x0c0ada60;
            }
        }
        if(*(uint16_t *)(dst + 0x1422a0) == 0x4f22
            && *(uint32_t *)(dst + 0x1422fc) == 0x0c18ce30) {
            uint8_t test_enter[16] = {
                0x02, 0xd1, 0x05, 0xe0, 0x02, 0x21, 0x0b, 0x00,
                0x09, 0x00, 0x09, 0x00, 0x00, 0x00, 0x00, 0x00
            };

            *(uint32_t *)(test_enter + 12) = 0x0cb682c4;
            memcpy(dst + 0x1422a0, test_enter, sizeof(test_enter));
        }
        naomi_bios_keep(dst, size);
        if(size >= 0x141edc + 20 && *(uint16_t *)(dst + 0x141edc) == 0xb1e0) {
            uint8_t test_exit[20] = {
                0x03, 0xd1, 0x00, 0xe0, 0x02, 0x21, 0x08, 0x7f,
                0x26, 0x4f, 0x0b, 0x00, 0x09, 0x00, 0x09, 0x00,
                0x00, 0x00, 0x00, 0x00
            };

            *(uint32_t *)(test_exit + 16) = 0x0cb682c4;
            memcpy(dst + 0x141edc, test_exit, sizeof(test_exit));
        }
        dcache_flush_range(caddr, size);
        icache_flush_range(caddr + 0x16c350, 0x16c406 - 0x16c350);
        icache_flush_range(caddr + 0x4a8a0, 8);
        icache_flush_range(caddr + 0x1422a0, 16);
        icache_flush_range(caddr + 0x141edc, 20);
        for(n = 0; n < sizeof(reboot_lit) / sizeof(reboot_lit[0]); n++) {
            icache_flush_range(caddr + reboot_lit[n], sizeof(uint32_t));
        }
        LOGF("NAOMI BDG0 cart stubs applied\n");
        return;
    }
    /* Crazy Taxi: known-good cart-read overlay, skip generic scan. */
    if(naomi->game_id == NAOMI_ID_BAC0
        && PHYS_ADDR((uint32_t)dst) == 0x0c020000
        && size > 0x4b322) {
        static const uint8_t p0[] = {
            0x09,0x00,0x09,0x00
        };
        static const uint8_t p2[] = {
            0x09,0x00,0x09,0x00,0x09,0x00,0x09,0x00,0x09,0x00
        };
        static const uint8_t p3[] = {
            0x09,0x00,0x09,0x00,0x09,0x00,0x01,0xe0,0x0b,0x00,0x09,0x00,
            0x09,0x00,0x09,0x00,0x09,0x00,0x22,0x4f,0xf0,0x7f,0x00,0xe0,
            0x42,0x2f,0x51,0x1f,0x62,0x1f,0x03,0x1f,0xf3,0x64,0x03,0x65,
            0x03,0x66,0x03,0xd0,0x02,0x60,0x0b,0x40,0x10,0xe7,0x10,0x7f,
            0x26,0x4f,0x0b,0x00,0x09,0x00,0xbc,0x00,0x00,0xac,0x09,0x00,
            0x09,0x00,0x09,0x00,0x09,0x00,0x22,0x4f,0xf0,0x7f,0x01,0xe0,
            0x42,0x2f,0x51,0x1f,0x62,0x1f,0x03,0x1f,0xf3,0x64,0x00,0xe5,
            0x00,0xe6,0x06,0xd0,0x02,0x60,0x0b,0x40,0x10,0xe7,0x05,0xd0,
            0x0b,0x40,0x09,0x00,0x09,0x00,0x12,0x2f,0x10,0x7f,0x26,0x4f,
            0x0b,0x00,0x09,0x00,0x09,0x00,0xbc,0x00,0x00,0xac,0xac,0x00,
            0x00,0xac
        };
        static const uint8_t p4[] = {
            0x09,0x00,0x09,0x00,0x09,0x00
        };
        static const uint8_t p5[] = {
            0x09,0x00,0x27,0xd3,0x09,0x00,0x32,0x22,0x0b,0x00,0x09,0x00
        };
        static const uint8_t p6[] = {
            0x01,0xe7,0x09,0x00,0x09,0x00,0x72,0x23,0x0b,0x00,0x09,0x00,
            0x09,0x00
        };
        static const uint8_t p7[] = {
            0x0b,0x00,0x09,0x00
        };
        memcpy(dst + 0x0000b416, p0, sizeof(p0));
        memcpy(dst + 0x0000b87c, p0, sizeof(p0));
        memcpy(dst + 0x0003e6e6, p2, sizeof(p2));
        memcpy(dst + 0x0004a026, p3, sizeof(p3));
        naomi_dma_stub_set_wait(dst + 0x0004a026 + sizeof(p3) - 56);
        memcpy(dst + 0x0004a120, p4, sizeof(p4));
        memcpy(dst + 0x0004a948, p5, sizeof(p5));
        memcpy(dst + 0x0004af96, p6, sizeof(p6));
        memcpy(dst + 0x0004b322, p7, sizeof(p7));
        dcache_flush_range(caddr, size);
        icache_flush_range(caddr, size);
        LOGF("NAOMI crazy taxi overlay applied\n");
        return;
    }
    if(naomi_is_initial_d() && PHYS_ADDR((uint32_t)dst) == 0x0c020000) {
        for(i = 0; i + sizeof(pio_stub) <= size; i += 2) {
            uint32_t start;

            if(naomi_id_pio_read(dst, size, i)) {
                start = naomi_align4(dst, i, sizeof(pio_stub), size);
                if(start != 0xffffffff && memcmp(dst + start, pio_stub, 8) != 0) {
                    memcpy(dst + start, pio_stub, sizeof(pio_stub));
                    n_pio++;
                }
            }
            if(naomi_id_rom_dma(dst, size, i) && naomi_dma_stub_patch(dst, i, size)) {
                n_dma++;
            }
        }
        naomi_id_bios_keep(dst, size);
        if(naomi_id_jvs_spec(dst, size)) {
            LOGF("NAOMI Initial D JVS spec check skipped\n");
        }
#ifdef HAVE_NAOMI_FFB
        naomi_midi_ffb_patch(dst, size);
#endif
        if(size > 0x100000) {
            naomi_id_test_enter(dst, size);
        }
        else {
            naomi_id_test_ret(dst, size);
        }
        dcache_flush_range(caddr, size);
        icache_flush_range(caddr, size);
        LOGF("NAOMI Initial D cart stubs pio %d dma %d\n", n_pio, n_dma);
        return;
    }
    if(naomi->game_id == NAOMI_ID_BHL0
        && PHYS_ADDR((uint32_t)dst) == 0x0c020000) {
        naomi_bhl0_rom(dst, size);
    }
    if(naomi->game_id == NAOMI_ID_BGD1) {
        naomi_bgd1_test_enter(dst, size);
    }
    if(naomi->game_id == NAOMI_ID_BDB1
        && PHYS_ADDR((uint32_t)dst) == 0x0c020000) {
        naomi_bdb1_cart(dst, size);
    }
    if(naomi->game_id == NAOMI_ID_BCJ0) {
        naomi_bcj0_test(dst, size);
    }
    /* Generic scan: PIO, DMA, G1 wait/kick, cart window memcpy. */
    w = (uint16_t *)dst;
    for(i = 0; i + 16 <= size; i += 2) {
        uint32_t start;

        if(!naomi_pio_head(w, i, size)) {
            continue;
        }
        start = naomi_align4(dst, i, sizeof(pio_stub), size);
        if(start == 0xffffffff || !memcmp(dst + start, pio_stub, 8)) {
            continue;
        }
        memcpy(dst + start, pio_stub, sizeof(pio_stub));
        n_pio++;
    }
    for(i = 0; i + sizeof(dma_stub_tmpl) <= size; i += 2) {
        if(!naomi_dma_head(w, i, size)) {
            continue;
        }
        if(naomi_dma_stub_patch(dst, i, size)) {
            n_dma++;
        }
    }
    for(i = 2; i + 8 <= size; i += 2) {
        uint32_t start;
        uint32_t hi = i >> 1;

        if(w[hi] != 0x7ffc || w[hi + 1] != 0x6ef3) {
            continue;
        }
        if(!(w[hi + 2] == 0x2668)
            && !(w[hi + 2] == 0x6873 && i + 8 <= size
                && w[hi + 3] == 0x2668)) {
            continue;
        }
        start = i;
        if(w[hi - 1] == 0x2fe6) {
            start = i - 2;
        }
        if(start >= 2 && w[(start >> 1) - 1] == 0x2f86) {
            start -= 2;
        }
        if(naomi_dma_stub_patch(dst, start, size)) {
            n_dma++;
        }
    }
    for(i = 0; i + sizeof(dma_stub_tmpl) <= size; i += 2) {
        if(!naomi_g1dma_body(w, i, size)) {
            continue;
        }
        if(naomi_dma_stub_patch(dst, i, size)) {
            n_dma++;
        }
    }
    for(i = 0; i + 4 <= size; i += 2) {
        if(naomi_g1_kick(w, i, size)) {
            n_dma++;
            i += 8;
        }
    }
    /* memcpy from cart window (0xa0xxxxxx, not Holly 0xa05fxxxx). */
    for(i = 0; i + 0xa0 <= size && naomi->game_id != NAOMI_ID_BAD0; i += 2) {
        uint32_t start;
        uint32_t off;
        uint32_t win;
        uint32_t j;
        uint32_t fn;

        if(w[i >> 1] != win_head[0] || !naomi_eq16(dst + i, win_head, 5)) {
            continue;
        }
        win = 0;
        for(j = (i + 3) & ~3; j + 4 <= i + 0xa0 && j + 4 <= size; j += 4) {
            uint32_t lit = *(uint32_t *)(dst + j);

            if(lit >= 0xa0000000 && lit < 0xa2000000
                && (lit & 0xff0000) != 0x5f0000
                && (lit & 0xffff) == 0
                && lit != 0xa0600000) {
                win = lit;
            }
        }
        if(!win) {
            continue;
        }
        start = naomi_align4(dst, i, 16, size);
        if(start == 0xffffffff || !memcmp(dst + start, win_stub, 8)) {
            continue;
        }
        off = naomi->win_off ? naomi->win_off : PHYS_ADDR(win);
        memcpy(dst + start, win_stub, sizeof(win_stub));
        fn = naomi_reloc_addr((uint32_t)naomi_cart_win_hook);
        *(uint32_t *)(dst + start + 8) = off;
        *(uint32_t *)(dst + start + 12) = fn;
        n_win++;
        naomi->have_win = true;
        if(!naomi->win_off) {
            naomi->win_off = off;
        }
        LOGF("NAOMI cart window %08lx -> off %08lx at %p\n", win, off, dst + start);
    }
    n_boot = naomi_skip_cart_boot(dst, w, size);
    n_gdst += naomi_replace_gdst(dst, size);
    n_gdst += naomi_fix_gdst_wait(dst, size);
    n_gdst += naomi_bdu0_gdst(dst, size);
    n_gdst += naomi_bcz0_gdst(dst, size);
    if(naomi->game_id == NAOMI_ID_BAL1) {
        n_mbox = naomi_fix_cart_mbox(dst, size);
    }
    if(!n_pio && !n_dma && !n_win && !n_boot && !n_gdst && !n_mbox && !patched) {
        return;
    }
    dcache_flush_range(caddr, size);
    icache_flush_range(caddr, size);
    LOGF("NAOMI cart read patched pio %d dma %d win %d boot %d gdst %d mbox %d\n",
        n_pio, n_dma, n_win, n_boot, n_gdst, n_mbox);
}
