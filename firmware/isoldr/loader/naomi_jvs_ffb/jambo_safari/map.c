/**
 * DreamShell ISO Loader
 * Jambo Safari cabinet mapping
 * (c)2026 SWAT <http://www.dc-swat.ru>
 */

#include "map.h"

static const naomi_jvs_in_map_t safari_in_map[] = {
    { NAOMI_JVS_CAB_SHIFT_PLAYER, NAOMI_JVS_CAB_SHIFT_BYTE, NAOMI_JVS_CAB_SHIFT_UP,
        NAOMI_JVS_P2, NAOMI_JVS_SW_LO, NAOMI_JVS_DOWN,
        NAOMI_JVS_MAP_CLEAR_SRC | NAOMI_JVS_MAP_CLEAR_DST },
    { NAOMI_JVS_CAB_SHIFT_PLAYER, NAOMI_JVS_CAB_SHIFT_BYTE, NAOMI_JVS_CAB_SHIFT_DOWN,
        NAOMI_JVS_P2, NAOMI_JVS_SW_LO, NAOMI_JVS_UP,
        NAOMI_JVS_MAP_CLEAR_SRC | NAOMI_JVS_MAP_CLEAR_DST }
};

static const naomi_jvs_lamp_map_t safari_lamp_map[] = {
    { NAOMI_JVS_LAMP0, NAOMI_JVS_LAMP0 },
    { NAOMI_JVS_LAMP1, NAOMI_JVS_LAMP1 },
    { NAOMI_JVS_LAMP2, NAOMI_JVS_LAMP2 },
    { NAOMI_JVS_LAMP3, NAOMI_JVS_LAMP3 },
    { NAOMI_JVS_LAMP4, NAOMI_JVS_LAMP4 },
    { NAOMI_JVS_LAMP5, NAOMI_JVS_LAMP5 },
    { NAOMI_JVS_LAMP6, NAOMI_JVS_LAMP6 },
    { NAOMI_JVS_LAMP7, NAOMI_JVS_LAMP7 }
};

static void naomi_jvs_safari_map(volatile uint8_t *sw) {
    naomi_jvs_in_apply(sw, safari_in_map, sizeof(safari_in_map) / sizeof(safari_in_map[0]));
}

void naomi_jvs_ffb_safari_game_map(void) {
    naomi_jvs_safari_map((volatile uint8_t *)0x0c2892f5);
}

void naomi_jvs_ffb_safari_test_map(void) {
    naomi_jvs_safari_map((volatile uint8_t *)0x0c07ee31);
}

void naomi_jvs_safari_map_bind(void) {
    naomi_jvs_lamp_bind(safari_lamp_map, sizeof(safari_lamp_map) / sizeof(safari_lamp_map[0]));
}
