/**
 * DreamShell ISO Loader
 * Wild Riders cabinet mapping
 * (c)2026 SWAT <http://www.dc-swat.ru>
 */

#include "map.h"

static const naomi_jvs_in_map_t riders_in_map[] = {
    { NAOMI_JVS_CAB_SHIFT_PLAYER, NAOMI_JVS_CAB_SHIFT_BYTE, NAOMI_JVS_CAB_SHIFT_UP,
        NAOMI_JVS_P1, NAOMI_JVS_SW_LO, NAOMI_JVS_RIGHT,
        NAOMI_JVS_MAP_CLEAR_SRC | NAOMI_JVS_MAP_CLEAR_DST },
    { NAOMI_JVS_CAB_SHIFT_PLAYER, NAOMI_JVS_CAB_SHIFT_BYTE, NAOMI_JVS_CAB_SHIFT_DOWN,
        NAOMI_JVS_P1, NAOMI_JVS_SW_LO, NAOMI_JVS_LEFT,
        NAOMI_JVS_MAP_CLEAR_SRC | NAOMI_JVS_MAP_CLEAR_DST },
    { NAOMI_JVS_CAB_VIEW_PLAYER, NAOMI_JVS_CAB_VIEW_BYTE, NAOMI_JVS_CAB_VIEW_MASK,
        NAOMI_JVS_P1, NAOMI_JVS_SW_LO, NAOMI_JVS_LEFT,
        NAOMI_JVS_MAP_CLEAR_SRC },
    { NAOMI_JVS_CAB_HORN_PLAYER, NAOMI_JVS_CAB_HORN_BYTE, NAOMI_JVS_CAB_HORN_MASK,
        NAOMI_JVS_P1, NAOMI_JVS_SW_LO, NAOMI_JVS_RIGHT,
        NAOMI_JVS_MAP_CLEAR_SRC }
};

void naomi_jvs_ffb_riders_map(void) {
    volatile uint8_t *sw = (volatile uint8_t *)0x0cb694c9;

    naomi_jvs_mask_motor(sw);
    naomi_jvs_in_apply(sw, riders_in_map,
        sizeof(riders_in_map) / sizeof(riders_in_map[0]));
}
