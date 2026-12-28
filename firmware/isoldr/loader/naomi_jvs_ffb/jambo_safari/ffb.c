/**
 * DreamShell ISO Loader
 * Jambo Safari JVS force-feedback
 * (c)2026 SWAT <http://www.dc-swat.ru>
 */

#include "jvs.h"

uint32_t naomi_jvs_ffb_safari_out(uint32_t len, uint8_t *pkt) {
    if(pkt == 0 || len < NAOMI_JVS_PKT_MIN || pkt[0] != NAOMI_JVS_OUT_CMD) {
        return len;
    }
    naomi_jvs_write_out(pkt, naomi_jvs_lamp_get(pkt));
    return NAOMI_JVS_OUT_LEN;
}

void naomi_jvs_ffb_safari_lamp(uint8_t *pkt, uint32_t lamp) {
    uint8_t cmd;
    uint8_t packed;

    if(pkt == 0) {
        return;
    }
    cmd = naomi_jvs_spring_cmd();
    if(naomi_jvs_boot == NAOMI_JVS_BOOT_DONE && naomi_jvs_last != 0) {
        if(naomi_jvs_rumble_hold != 0) {
            cmd = naomi_jvs_rumble_tick();
            naomi_jvs_last = cmd;
        }
        else {
            cmd = naomi_jvs_last;
        }
    }
    else {
        cmd = naomi_jvs_issue(cmd);
        naomi_jvs_last = cmd;
    }
    packed = naomi_jvs_rev8((uint8_t)~cmd);
    pkt[0] = NAOMI_JVS_OUT_CMD;
    pkt[1] = NAOMI_JVS_OUT_COUNT;
    naomi_jvs_lamp_put(pkt, naomi_jvs_lamp_map((uint8_t)lamp));
    pkt[NAOMI_JVS_WIRE1_OFF] = (uint8_t)(packed >> NAOMI_JVS_WIRE1_SHIFT);
    pkt[NAOMI_JVS_WIRE2_OFF] = (uint8_t)(packed << NAOMI_JVS_WIRE2_SHIFT);
}
