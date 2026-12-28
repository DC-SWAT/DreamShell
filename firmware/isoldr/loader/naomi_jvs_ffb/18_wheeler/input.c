/**
 * DreamShell ISO Loader
 * 18 Wheeler JVS input patch
 * (c)2026 SWAT <http://www.dc-swat.ru>
 */

#include "jvs.h"

#define WHEELER_GAME_SIZE            0x00300000
#define WHEELER_TEST_SIZE            0x00040000
#define WHEELER_PACKER_EPI           0x10c
#define WHEELER_P2_PACKED_OFF        28
#define WHEELER_SPEC_ID              0xb0

static const uint8_t wheeler_game_sig[] = {
    0xe6, 0x2f, 0xd6, 0x2f, 0xc6, 0x2f, 0xb6, 0x2f,
    0xa6, 0x2f, 0x96, 0x2f, 0x86, 0x2f, 0x22, 0x4f
};
static const uint8_t wheeler_game_epi[] = {
    0x26, 0x4f, 0xf6, 0x68, 0xf6, 0x69, 0xf6, 0x6a,
    0xf6, 0x6b, 0xf6, 0x6c, 0xf6, 0x6d, 0x0b, 0x00,
    0xf6, 0x6e
};
static const uint8_t wheeler_test_sig[] = {
    0x08, 0x7f, 0x16, 0x4f, 0xf6, 0x68, 0xf6, 0x69,
    0xf6, 0x6a, 0xf6, 0x6b, 0xf6, 0x6c, 0x0b, 0x00,
    0xf6, 0x6d
};

static int naomi_jvs_wheeler_game(uint8_t *dst, uint32_t size, uint32_t packer,
    uint32_t player, uint32_t spec) {
    uint32_t epi = packer + WHEELER_PACKER_EPI;

    if(size != WHEELER_GAME_SIZE) {
        return 0;
    }
    if(packer + sizeof(wheeler_game_sig) > size
        || epi + sizeof(wheeler_game_epi) > size) {
        return 0;
    }
    if(memcmp(dst + packer, wheeler_game_sig, sizeof(wheeler_game_sig)) != 0) {
        return 0;
    }
    if(!naomi_jvs_patch_one(dst, size, WHEELER_GAME_SIZE,
        epi, wheeler_game_epi, sizeof(wheeler_game_epi),
        (uint32_t)naomi_jvs_ffb_wheeler_game_stub)) {
        return 0;
    }
    naomi_jvs_wheeler_bind((volatile uint8_t *)(spec + WHEELER_SPEC_ID),
        (volatile uint16_t *)(player + WHEELER_P2_PACKED_OFF), 0);
    return 1;
}

void naomi_jvs_wheeler_patch(uint8_t *dst, uint32_t size) {
    if(naomi_jvs_wheeler_game(dst, size, 0x00002878, 0x0c2b55c0, 0x0c5cc3b8)) {
        return;
    }
    if(naomi_jvs_wheeler_game(dst, size, 0x000027d8, 0x0c2b4fd8, 0x0c5cbdc0)) {
        return;
    }
    if(naomi_jvs_patch_one(dst, size, WHEELER_TEST_SIZE,
        0x00002df8, wheeler_test_sig, sizeof(wheeler_test_sig),
        (uint32_t)naomi_jvs_ffb_wheeler_test_stub)) {
        naomi_jvs_wheeler_bind((volatile uint8_t *)(0x0c222560 + WHEELER_SPEC_ID),
            0, (volatile uint32_t *)0x0c220354);
        return;
    }
    if(naomi_jvs_patch_one(dst, size, WHEELER_TEST_SIZE,
        0x00002aec, wheeler_test_sig, sizeof(wheeler_test_sig),
        (uint32_t)naomi_jvs_ffb_wheeler_test_stub)) {
        naomi_jvs_wheeler_bind((volatile uint8_t *)(0x0c222558 + WHEELER_SPEC_ID),
            0, (volatile uint32_t *)0x0c22034c);
    }
}
