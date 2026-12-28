/**
 * DreamShell ISO Loader
 * Crazy Taxi JVS input patch
 * (c)2026 SWAT <http://www.dc-swat.ru>
 */

#include "jvs.h"

static const uint8_t taxi_game_sig[] = {
    0x08, 0x7f, 0x16, 0x4f, 0x26, 0x4f, 0xf6, 0x68,
    0xf6, 0x69, 0xf6, 0x6a, 0xf6, 0x6b, 0xf6, 0x6d,
    0x0b, 0x00, 0xf6, 0x6e
};
static const uint8_t taxi_test_sig[] = {
    0x0c, 0x7f, 0x16, 0x4f, 0x26, 0x4f, 0xf6, 0x68,
    0xf6, 0x69, 0xf6, 0x6a, 0xf6, 0x6c, 0xf6, 0x6d,
    0x0b, 0x00, 0xf6, 0x6e
};
static const uint8_t send_sig[] = {
    0xe6, 0x2f, 0x63, 0x6e, 0x22, 0x4f
};

void naomi_jvs_taxi_patch(uint8_t *dst, uint32_t size) {
    if(naomi_jvs_patch_one(dst, size, 0x002e0000,
        0x0000b0fc, taxi_game_sig, sizeof(taxi_game_sig),
        (uint32_t)naomi_jvs_ffb_taxi_game_stub)) {
        naomi_jvs_arm(0, NAOMI_JVS_SPRING_GAIN, NAOMI_JVS_POWER);
        naomi_jvs_taxi_map_bind();
        naomi_jvs_redirect(dst, size, 0x0c068b58,
            send_sig, sizeof(send_sig), (uint32_t)naomi_jvs_ffb_send_stub);
        return;
    }
    if(naomi_jvs_patch_one(dst, size, 0x00100000,
        0x00001916, taxi_test_sig, sizeof(taxi_test_sig),
        (uint32_t)naomi_jvs_ffb_taxi_test_stub)) {
        naomi_jvs_arm(0, NAOMI_JVS_SPRING_GAIN, NAOMI_JVS_POWER);
        naomi_jvs_taxi_map_bind();
        naomi_jvs_redirect(dst, size, 0x0c0264b8,
            send_sig, sizeof(send_sig), (uint32_t)naomi_jvs_ffb_send_stub);
    }
}
