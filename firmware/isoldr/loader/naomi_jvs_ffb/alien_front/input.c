/**
 * DreamShell ISO Loader
 * Alien Front JVS input patch
 * (c)2026 SWAT <http://www.dc-swat.ru>
 */

#include "jvs.h"

static const uint8_t alien_sig[] = {
    0x04, 0x7f, 0x16, 0x4f, 0xf6, 0x68, 0xf6, 0x69,
    0xf6, 0x6a, 0xf6, 0x6b, 0xf6, 0x6d, 0x0b, 0x00,
    0xf6, 0x6e
};
static const uint8_t alien_lamp_sig[] = {
    0x0c, 0xd7, 0x01, 0xe0, 0x0c, 0xd5, 0x32, 0xe3
};

void naomi_jvs_alien_patch(uint8_t *dst, uint32_t size) {
    if(naomi_jvs_patch_one(dst, size, 0x001e0000,
        0x0000a70e, alien_sig, sizeof(alien_sig),
        (uint32_t)naomi_jvs_ffb_alien_stub)) {
        naomi_jvs_arm(0, NAOMI_JVS_AF_GAIN, NAOMI_JVS_POWER);
        naomi_jvs_alien_map_bind();
        naomi_jvs_patch_one(dst, size, 0x001e0000,
            0x0000b20a, alien_lamp_sig, sizeof(alien_lamp_sig),
            (uint32_t)naomi_jvs_ffb_alien_lamp_stub);
    }
}
