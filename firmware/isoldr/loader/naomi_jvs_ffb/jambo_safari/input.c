/**
 * DreamShell ISO Loader
 * Jambo Safari JVS input patch
 * (c)2026 SWAT <http://www.dc-swat.ru>
 */

#include "jvs.h"

static const uint8_t safari_game_sig[] = {
    0x18, 0x7f, 0x90, 0x62, 0x16, 0x4f, 0x75, 0xd3,
    0x26, 0x4f, 0x20, 0x23, 0xe0, 0x29, 0xf6, 0x68
};
static const uint8_t safari_test_sig[] = {
    0x10, 0x7f, 0xe0, 0x28, 0x16, 0x4f, 0x26, 0x4f,
    0xf6, 0x68, 0xf6, 0x69
};
static const uint8_t safari_game_ffb_sig[] = {
    0x0b, 0xd2, 0x0b, 0x42, 0x53, 0x64, 0x08, 0xd3
};
static const uint8_t safari_game_lamp_sig[] = {
    0x01, 0xe5, 0xd2, 0x80, 0x78, 0xd3, 0x03, 0xe6
};
static const uint8_t safari_test_ffb_sig[] = {
    0x29, 0xd2, 0x0b, 0x42, 0x53, 0x64, 0x25, 0xd3
};
static const uint8_t safari_test_lamp_sig[] = {
    0x01, 0xe5, 0xd2, 0x80, 0x23, 0xd3, 0x03, 0xe6
};

void naomi_jvs_safari_patch(uint8_t *dst, uint32_t size) {
    if(naomi_jvs_patch_one(dst, size, 0,
        0x000014fc, safari_game_sig, sizeof(safari_game_sig),
        (uint32_t)naomi_jvs_ffb_safari_game_stub)) {
        naomi_jvs_arm(1, NAOMI_JVS_SPRING_GAIN, NAOMI_JVS_POWER);
        naomi_jvs_safari_map_bind();
        naomi_jvs_patch_one(dst, size, 0,
            0x000014b4, safari_game_ffb_sig,
            sizeof(safari_game_ffb_sig),
            (uint32_t)naomi_jvs_ffb_safari_game_ffb_stub);
        naomi_jvs_patch_one(dst, size, 0,
            0x000014ee, safari_game_lamp_sig,
            sizeof(safari_game_lamp_sig),
            (uint32_t)naomi_jvs_ffb_safari_game_lamp_stub);
        return;
    }
    if(naomi_jvs_patch_one(dst, size, 0,
        0x00000b26, safari_test_sig, sizeof(safari_test_sig),
        (uint32_t)naomi_jvs_ffb_safari_test_stub)) {
        naomi_jvs_arm(1, NAOMI_JVS_SPRING_GAIN, NAOMI_JVS_POWER);
        naomi_jvs_safari_map_bind();
        naomi_jvs_patch_one(dst, size, 0,
            0x00000b06, safari_test_ffb_sig,
            sizeof(safari_test_ffb_sig),
            (uint32_t)naomi_jvs_ffb_safari_test_ffb_stub);
        naomi_jvs_patch_one(dst, size, 0,
            0x00000b18, safari_test_lamp_sig,
            sizeof(safari_test_lamp_sig),
            (uint32_t)naomi_jvs_ffb_safari_test_lamp_stub);
    }
}
