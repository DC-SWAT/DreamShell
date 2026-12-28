/**
 * DreamShell ISO Loader
 * JVS cabinet input and lamp mapping
 * (c)2026 SWAT <http://www.dc-swat.ru>
 */

#ifndef NAOMI_JVS_MAP_H
#define NAOMI_JVS_MAP_H

#include "jvs.h"

#define NAOMI_JVS_P1                 0
#define NAOMI_JVS_P2                 1
#define NAOMI_JVS_SW_LO              0
#define NAOMI_JVS_SW_HI              1
#define NAOMI_JVS_MAP_KEEP           0
#define NAOMI_JVS_MAP_CLEAR_SRC      1
#define NAOMI_JVS_MAP_CLEAR_DST      2
#define NAOMI_JVS_LAMP0              0x01
#define NAOMI_JVS_LAMP1              0x02
#define NAOMI_JVS_LAMP2              0x04
#define NAOMI_JVS_LAMP3              0x08
#define NAOMI_JVS_LAMP4              0x10
#define NAOMI_JVS_LAMP5              0x20
#define NAOMI_JVS_LAMP6              0x40
#define NAOMI_JVS_LAMP7              0x80
#define NAOMI_JVS_CAB_VIEW_PLAYER    NAOMI_JVS_P1
#define NAOMI_JVS_CAB_VIEW_BYTE      NAOMI_JVS_SW_LO
#define NAOMI_JVS_CAB_VIEW_MASK      NAOMI_JVS_DOWN
#define NAOMI_JVS_CAB_HORN_PLAYER    NAOMI_JVS_P1
#define NAOMI_JVS_CAB_HORN_BYTE      NAOMI_JVS_SW_LO
#define NAOMI_JVS_CAB_HORN_MASK      NAOMI_JVS_HORN
#define NAOMI_JVS_CAB_SHIFT_PLAYER   NAOMI_JVS_P2
#define NAOMI_JVS_CAB_SHIFT_BYTE     NAOMI_JVS_SW_LO
#define NAOMI_JVS_CAB_SHIFT_UP       NAOMI_JVS_UP
#define NAOMI_JVS_CAB_SHIFT_DOWN     NAOMI_JVS_DOWN

typedef struct {
    uint8_t src_player;
    uint8_t src_byte;
    uint8_t src_mask;
    uint8_t dst_player;
    uint8_t dst_byte;
    uint8_t dst_mask;
    uint8_t flags;
} naomi_jvs_in_map_t;

typedef struct {
    uint8_t src_mask;
    uint8_t dst_mask;
} naomi_jvs_lamp_map_t;

void naomi_jvs_in_apply(volatile uint8_t *sw, const naomi_jvs_in_map_t *map,
    uint32_t count);
void naomi_jvs_lamp_bind(const naomi_jvs_lamp_map_t *map, uint32_t count);
uint8_t naomi_jvs_lamp_map(uint8_t lamp);
uint8_t naomi_jvs_lamp_get(const volatile uint8_t *pkt);
void naomi_jvs_lamp_put(volatile uint8_t *pkt, uint8_t lamp);

#endif
