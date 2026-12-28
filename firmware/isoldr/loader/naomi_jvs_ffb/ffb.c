/**
 * DreamShell ISO Loader
 * JVS force-feedback translator
 * (c)2026 SWAT <http://www.dc-swat.ru>
 */

#include "jvs.h"

uint32_t naomi_jvs_ffb_out_len;
uint8_t *naomi_jvs_ffb_out_pkt;
uint32_t naomi_jvs_ffb_orig_send;
uint8_t naomi_jvs_boot;
uint8_t naomi_jvs_translate;
uint8_t naomi_jvs_spring;
uint8_t naomi_jvs_power;
uint8_t naomi_jvs_last;
uint8_t naomi_jvs_rumble_hold;

static uint8_t naomi_jvs_rumble;
static uint8_t naomi_jvs_rumble_wait;
static uint8_t naomi_jvs_pkt[NAOMI_JVS_PKT_MAX];

uint8_t naomi_jvs_rev8(uint8_t value) {
    value = (uint8_t)(((value >> 4) & 0x0f) | (value << 4));
    value = (uint8_t)(((value & 0xcc) >> 2) | ((value & 0x33) << 2));
    value = (uint8_t)(((value & 0xaa) >> 1) | ((value & 0x55) << 1));
    return value;
}

uint8_t naomi_jvs_spring_cmd(void) {
    return (uint8_t)(NAOMI_JVS_GAIN | naomi_jvs_spring);
}

static uint8_t naomi_jvs_rumble_cmd(void) {
    if(naomi_jvs_rumble == NAOMI_JVS_RUMBLE_WAVE) {
        naomi_jvs_rumble_wait = (uint8_t)(naomi_jvs_rumble_wait + 1);
        if(naomi_jvs_rumble_wait < NAOMI_JVS_RUMBLE_GAP) {
            return naomi_jvs_spring_cmd();
        }
    }
    naomi_jvs_rumble = NAOMI_JVS_RUMBLE_WAVE;
    naomi_jvs_rumble_wait = 0;
    return (uint8_t)(NAOMI_JVS_RUMBLE | NAOMI_JVS_RUMBLE_WAVE);
}

static void naomi_jvs_rumble_stop(void) {
    naomi_jvs_rumble = 0;
    naomi_jvs_rumble_wait = 0;
    naomi_jvs_rumble_hold = 0;
}

static uint8_t naomi_jvs_rumble_start(void) {
    naomi_jvs_rumble_hold = NAOMI_JVS_RUMBLE_HOLD;
    return naomi_jvs_rumble_cmd();
}

uint8_t naomi_jvs_rumble_tick(void) {
    if(naomi_jvs_rumble_hold == 0) {
        return naomi_jvs_spring_cmd();
    }
    naomi_jvs_rumble_hold = (uint8_t)(naomi_jvs_rumble_hold - 1);
    if(naomi_jvs_rumble_hold == 0) {
        naomi_jvs_rumble_stop();
        return naomi_jvs_spring_cmd();
    }
    return naomi_jvs_rumble_cmd();
}

static uint8_t naomi_jvs_m3_to_18w(uint8_t cmd) {
    uint8_t level;
    uint8_t gain;

    if(cmd == NAOMI_JVS_M3_INIT || cmd == NAOMI_JVS_M3_CLEAR
        || cmd == NAOMI_JVS_M3_RESET || cmd == NAOMI_JVS_M3_POWER_MODE) {
        return NAOMI_JVS_ENABLE;
    }
    if(cmd == NAOMI_JVS_M3_IDLE) {
        return naomi_jvs_spring_cmd();
    }
    if(cmd >= NAOMI_JVS_M3_SEQ && cmd <= NAOMI_JVS_M3_SEQ_LAST) {
        return naomi_jvs_rumble_start();
    }
    if(cmd >= NAOMI_JVS_M3_FX && cmd <= NAOMI_JVS_M3_FX_LAST) {
        return naomi_jvs_rumble_start();
    }
    if(cmd >= NAOMI_JVS_M3_POWER
        && cmd <= (uint8_t)(NAOMI_JVS_M3_POWER + NAOMI_JVS_M3_POWER_LAST)) {
        level = (uint8_t)(cmd - NAOMI_JVS_M3_POWER);
        if(level < NAOMI_JVS_M3_POWER_SPLIT) {
            return NAOMI_JVS_POWER_60;
        }
        if(level < NAOMI_JVS_M3_POWER_HIGH) {
            return NAOMI_JVS_POWER;
        }
        return NAOMI_JVS_POWER_100;
    }
    if(cmd >= NAOMI_JVS_M3_CENTER
        && cmd <= (uint8_t)(NAOMI_JVS_M3_CENTER + NAOMI_JVS_M3_LEVEL7)) {
        level = (uint8_t)(cmd - NAOMI_JVS_M3_CENTER);
        gain = (uint8_t)(NAOMI_JVS_SAFARI_GAIN_BASE + (level >> 1));
        if(gain > NAOMI_JVS_SAFARI_GAIN_CAP) {
            gain = NAOMI_JVS_SAFARI_GAIN_CAP;
        }
        naomi_jvs_spring = gain;
        return naomi_jvs_spring_cmd();
    }
    if(cmd >= NAOMI_JVS_M3_SPRING
        && cmd <= (uint8_t)(NAOMI_JVS_M3_SPRING + NAOMI_JVS_M3_LEVEL7)) {
        return (uint8_t)(NAOMI_JVS_CURVE | 1);
    }
    if(cmd >= NAOMI_JVS_M3_VIBRATE
        && cmd <= (uint8_t)(NAOMI_JVS_M3_VIBRATE + NAOMI_JVS_M3_NIBBLE)) {
        level = (uint8_t)(cmd - NAOMI_JVS_M3_VIBRATE);
        if(level == 0) {
            naomi_jvs_rumble_stop();
            return naomi_jvs_spring_cmd();
        }
        return naomi_jvs_rumble_start();
    }
    if(cmd >= NAOMI_JVS_M3_TORQUE_A && cmd <= NAOMI_JVS_M3_TORQUE_LAST) {
        level = (uint8_t)(cmd & NAOMI_JVS_M3_NIBBLE);
        if(level >= NAOMI_JVS_M3_TORQUE_HIT) {
            return naomi_jvs_rumble_start();
        }
    }
    return naomi_jvs_spring_cmd();
}

static uint8_t naomi_jvs_boot_or(uint8_t cmd) {
    if(naomi_jvs_boot == 0) {
        naomi_jvs_boot = 1;
        return NAOMI_JVS_ENABLE;
    }
    if(naomi_jvs_boot == 1) {
        naomi_jvs_boot = 2;
        return naomi_jvs_power;
    }
    if(naomi_jvs_boot == 2) {
        naomi_jvs_boot = 3;
        return (uint8_t)(NAOMI_JVS_GAIN | naomi_jvs_spring);
    }
    if(naomi_jvs_boot == 3) {
        naomi_jvs_boot = NAOMI_JVS_BOOT_DONE;
        return (uint8_t)(NAOMI_JVS_CURVE | 1);
    }
    return cmd;
}

uint8_t naomi_jvs_issue(uint8_t cmd) {
    uint8_t out;

    out = naomi_jvs_boot_or(cmd);
    if(out != cmd) {
        naomi_jvs_rumble_stop();
    }
    return out;
}

void naomi_jvs_ffb_prepare(uint32_t len, uint8_t *pkt) {
    uint8_t cmd;
    uint8_t lamp;
    uint8_t packed;
    uint32_t i;
    uint32_t copy;

    naomi_jvs_ffb_out_len = len;
    naomi_jvs_ffb_out_pkt = pkt;
    if(pkt == 0 || len < NAOMI_JVS_PKT_MIN) {
        return;
    }
    if(pkt[0] != NAOMI_JVS_OUT_CMD) {
        return;
    }
    if(len > NAOMI_JVS_PKT_MAX) {
        if(naomi_jvs_translate) {
            return;
        }
        len = NAOMI_JVS_OUT_LEN;
    }
    lamp = naomi_jvs_lamp_map(naomi_jvs_lamp_get(pkt));
    cmd = (uint8_t)(NAOMI_JVS_GAIN | naomi_jvs_spring);
    if(naomi_jvs_translate && len >= NAOMI_JVS_OUT_LEN) {
        packed = (uint8_t)((pkt[NAOMI_JVS_WIRE1_OFF] << NAOMI_JVS_WIRE1_SHIFT)
            | (pkt[NAOMI_JVS_WIRE2_OFF] >> NAOMI_JVS_WIRE2_SHIFT));
        cmd = naomi_jvs_m3_to_18w((uint8_t)~naomi_jvs_rev8(packed));
    }
    cmd = naomi_jvs_issue(cmd);
    naomi_jvs_last = cmd;
    packed = naomi_jvs_rev8((uint8_t)~cmd);
    copy = len;
    if(copy > NAOMI_JVS_PKT_MAX) {
        copy = NAOMI_JVS_PKT_MAX;
    }
    for(i = 0; i < copy; i++) {
        naomi_jvs_pkt[i] = pkt[i];
    }
    naomi_jvs_pkt[0] = NAOMI_JVS_OUT_CMD;
    naomi_jvs_pkt[1] = NAOMI_JVS_OUT_COUNT;
    naomi_jvs_lamp_put(naomi_jvs_pkt, lamp);
    naomi_jvs_pkt[NAOMI_JVS_WIRE1_OFF] = (uint8_t)(packed >> NAOMI_JVS_WIRE1_SHIFT);
    naomi_jvs_pkt[NAOMI_JVS_WIRE2_OFF] = (uint8_t)(packed << NAOMI_JVS_WIRE2_SHIFT);
    naomi_jvs_ffb_out_len = len < NAOMI_JVS_OUT_LEN ? NAOMI_JVS_OUT_LEN : len;
    naomi_jvs_ffb_out_pkt = naomi_jvs_pkt;
}

void naomi_jvs_arm(uint8_t translate, uint8_t spring, uint8_t power) {
    naomi_jvs_boot = 0;
    naomi_jvs_translate = translate;
    naomi_jvs_spring = spring;
    naomi_jvs_power = power;
    naomi_jvs_last = 0;
    naomi_jvs_rumble = 0;
    naomi_jvs_rumble_wait = 0;
    naomi_jvs_rumble_hold = 0;
}

void naomi_jvs_write_out(volatile uint8_t *pkt, uint8_t lamp) {
    uint8_t cmd;
    uint8_t packed;

    cmd = (uint8_t)(NAOMI_JVS_GAIN | naomi_jvs_spring);
    if(naomi_jvs_translate) {
        packed = (uint8_t)((pkt[NAOMI_JVS_WIRE1_OFF] << NAOMI_JVS_WIRE1_SHIFT)
            | (pkt[NAOMI_JVS_WIRE2_OFF] >> NAOMI_JVS_WIRE2_SHIFT));
        cmd = naomi_jvs_m3_to_18w((uint8_t)~naomi_jvs_rev8(packed));
    }
    cmd = naomi_jvs_issue(cmd);
    naomi_jvs_last = cmd;
    packed = naomi_jvs_rev8((uint8_t)~cmd);
    pkt[0] = NAOMI_JVS_OUT_CMD;
    pkt[1] = NAOMI_JVS_OUT_COUNT;
    naomi_jvs_lamp_put(pkt, naomi_jvs_lamp_map(lamp));
    pkt[NAOMI_JVS_WIRE1_OFF] = (uint8_t)(packed >> NAOMI_JVS_WIRE1_SHIFT);
    pkt[NAOMI_JVS_WIRE2_OFF] = (uint8_t)(packed << NAOMI_JVS_WIRE2_SHIFT);
}
