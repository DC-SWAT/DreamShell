/**
 * DreamShell ISO Loader
 * Crazy Taxi cabinet mapping
 * (c)2026 SWAT <http://www.dc-swat.ru>
 */

#include "map.h"

static const naomi_jvs_in_map_t taxi_in_map[] = {
    { NAOMI_JVS_CAB_SHIFT_PLAYER, NAOMI_JVS_CAB_SHIFT_BYTE, NAOMI_JVS_CAB_SHIFT_UP,
        NAOMI_JVS_P1, NAOMI_JVS_SW_LO, NAOMI_JVS_UP, NAOMI_JVS_MAP_CLEAR_DST },
    { NAOMI_JVS_CAB_SHIFT_PLAYER, NAOMI_JVS_CAB_SHIFT_BYTE, NAOMI_JVS_CAB_SHIFT_DOWN,
        NAOMI_JVS_P1, NAOMI_JVS_SW_LO, NAOMI_JVS_DOWN, NAOMI_JVS_MAP_CLEAR_DST },
    { NAOMI_JVS_CAB_VIEW_PLAYER, NAOMI_JVS_CAB_VIEW_BYTE, NAOMI_JVS_CAB_VIEW_MASK,
        NAOMI_JVS_P1, NAOMI_JVS_SW_HI, NAOMI_JVS_VIEW, NAOMI_JVS_MAP_KEEP }
};

static const naomi_jvs_lamp_map_t taxi_lamp_map[] = {
    { NAOMI_JVS_LAMP0, NAOMI_JVS_LAMP0 },
    { NAOMI_JVS_LAMP1, NAOMI_JVS_LAMP1 },
    { NAOMI_JVS_LAMP2, NAOMI_JVS_LAMP2 },
    { NAOMI_JVS_LAMP3, NAOMI_JVS_LAMP3 },
    { NAOMI_JVS_LAMP4, NAOMI_JVS_LAMP4 },
    { NAOMI_JVS_LAMP5, NAOMI_JVS_LAMP5 },
    { NAOMI_JVS_LAMP6, NAOMI_JVS_LAMP6 },
    { NAOMI_JVS_LAMP7, NAOMI_JVS_LAMP7 }
};

static void naomi_jvs_taxi_map(volatile uint8_t *sw) {
    naomi_jvs_mask_motor(sw);
    naomi_jvs_in_apply(sw, taxi_in_map, sizeof(taxi_in_map) / sizeof(taxi_in_map[0]));
}

void naomi_jvs_ffb_taxi_game_map(void) {
    naomi_jvs_taxi_map((volatile uint8_t *)0x0c288179);
}

void naomi_jvs_ffb_taxi_test_map(void) {
    naomi_jvs_taxi_map((volatile uint8_t *)0x0c0843dd);
}

void naomi_jvs_taxi_map_bind(void) {
    naomi_jvs_lamp_bind(taxi_lamp_map, sizeof(taxi_lamp_map) / sizeof(taxi_lamp_map[0]));
}
