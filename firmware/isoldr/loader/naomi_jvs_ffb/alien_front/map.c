/**
 * DreamShell ISO Loader
 * Alien Front cabinet mapping
 * (c)2026 SWAT <http://www.dc-swat.ru>
 */

#include "map.h"

#define AF_STRAFE_R                  0x01
#define AF_STRAFE_L                  0x40
#define AF_RIGHT_SHOT                0x80
#define AF_LEFT_SHOT                 0x02

static const naomi_jvs_in_map_t alien_in_map[] = {
    { NAOMI_JVS_CAB_HORN_PLAYER, NAOMI_JVS_CAB_HORN_BYTE, NAOMI_JVS_CAB_HORN_MASK,
        NAOMI_JVS_P1, NAOMI_JVS_SW_HI, AF_RIGHT_SHOT, NAOMI_JVS_MAP_CLEAR_SRC },
    { NAOMI_JVS_CAB_VIEW_PLAYER, NAOMI_JVS_CAB_VIEW_BYTE, NAOMI_JVS_CAB_VIEW_MASK,
        NAOMI_JVS_P1, NAOMI_JVS_SW_LO, AF_LEFT_SHOT, NAOMI_JVS_MAP_KEEP },
    { NAOMI_JVS_CAB_SHIFT_PLAYER, NAOMI_JVS_CAB_SHIFT_BYTE, NAOMI_JVS_CAB_SHIFT_UP,
        NAOMI_JVS_P1, NAOMI_JVS_SW_HI, AF_STRAFE_L, NAOMI_JVS_MAP_KEEP },
    { NAOMI_JVS_CAB_SHIFT_PLAYER, NAOMI_JVS_CAB_SHIFT_BYTE, NAOMI_JVS_CAB_SHIFT_DOWN,
        NAOMI_JVS_P1, NAOMI_JVS_SW_LO, AF_STRAFE_R, NAOMI_JVS_MAP_KEEP }
};

static const naomi_jvs_lamp_map_t alien_lamp_map[] = {
    { NAOMI_JVS_LAMP0, NAOMI_JVS_LAMP0 },
    { NAOMI_JVS_LAMP1, NAOMI_JVS_LAMP1 },
    { NAOMI_JVS_LAMP2, NAOMI_JVS_LAMP2 },
    { NAOMI_JVS_LAMP3, NAOMI_JVS_LAMP3 },
    { NAOMI_JVS_LAMP4, NAOMI_JVS_LAMP4 },
    { NAOMI_JVS_LAMP5, NAOMI_JVS_LAMP5 },
    { NAOMI_JVS_LAMP6, NAOMI_JVS_LAMP6 },
    { NAOMI_JVS_LAMP7, NAOMI_JVS_LAMP7 }
};

void naomi_jvs_ffb_alien_map(void) {
    volatile uint8_t *sw = (volatile uint8_t *)(0x0c22e424 + 0x379);

    naomi_jvs_mask_motor(sw);
    naomi_jvs_in_apply(sw, alien_in_map, sizeof(alien_in_map) / sizeof(alien_in_map[0]));
}

void naomi_jvs_alien_map_bind(void) {
    naomi_jvs_lamp_bind(alien_lamp_map, sizeof(alien_lamp_map) / sizeof(alien_lamp_map[0]));
}
