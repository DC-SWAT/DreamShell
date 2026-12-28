/**
 * DreamShell ISO Loader
 * Wild Riders JVS input patch
 * (c)2026 SWAT <http://www.dc-swat.ru>
 */

#include "jvs.h"

static const uint8_t riders_sig[] = {
    0x53, 0x64, 0x19, 0xd5, 0x0f, 0xe3, 0xd1, 0x85,
    0x50, 0x65, 0x1c, 0xe2
};
static const uint8_t send_sig[] = {
    0xe6, 0x2f, 0x63, 0x6e, 0x22, 0x4f
};

void naomi_jvs_riders_patch(uint8_t *dst, uint32_t size) {
    if(naomi_jvs_patch_one(dst, size, 0x002f0000,
        0x0013e17e, riders_sig, sizeof(riders_sig),
        (uint32_t)naomi_jvs_ffb_riders_stub)) {
        naomi_jvs_arm(0, NAOMI_JVS_SPRING_GAIN, NAOMI_JVS_POWER);
        naomi_jvs_redirect(dst, size, 0x0c18c100,
            send_sig, sizeof(send_sig), (uint32_t)naomi_jvs_ffb_send_stub);
    }
}
