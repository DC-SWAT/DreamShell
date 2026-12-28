/**
 * DreamShell ISO Loader
 * JVS cabinet input and lamp mapping
 * (c)2026 SWAT <http://www.dc-swat.ru>
 */

#include "map.h"

#define MAP_MAX                      8

static const naomi_jvs_lamp_map_t *naomi_jvs_lamp_map_ptr;
static uint32_t naomi_jvs_lamp_map_count;

static uint8_t naomi_jvs_sw_off(uint8_t player, uint8_t byte) {
    return (uint8_t)(player * NAOMI_JVS_PLAYER_STRIDE + byte);
}

void naomi_jvs_in_apply(volatile uint8_t *sw, const naomi_jvs_in_map_t *map,
    uint32_t count) {
    uint8_t hit[MAP_MAX];
    uint32_t i;
    uint8_t src_off;
    uint8_t dst_off;

    if(sw == 0 || map == 0 || count == 0) {
        return;
    }
    if(count > MAP_MAX) {
        return;
    }
    for(i = 0; i < count; i++) {
        src_off = naomi_jvs_sw_off(map[i].src_player, map[i].src_byte);
        hit[i] = (uint8_t)(sw[src_off] & map[i].src_mask);
    }
    for(i = 0; i < count; i++) {
        dst_off = naomi_jvs_sw_off(map[i].dst_player, map[i].dst_byte);
        if(map[i].flags & NAOMI_JVS_MAP_CLEAR_DST) {
            sw[dst_off] = (uint8_t)(sw[dst_off] & (uint8_t)~map[i].dst_mask);
        }
        if(map[i].flags & NAOMI_JVS_MAP_CLEAR_SRC) {
            src_off = naomi_jvs_sw_off(map[i].src_player, map[i].src_byte);
            sw[src_off] = (uint8_t)(sw[src_off] & (uint8_t)~map[i].src_mask);
        }
    }
    for(i = 0; i < count; i++) {
        if(hit[i] == 0) {
            continue;
        }
        dst_off = naomi_jvs_sw_off(map[i].dst_player, map[i].dst_byte);
        sw[dst_off] = (uint8_t)(sw[dst_off] | map[i].dst_mask);
    }
}

void naomi_jvs_lamp_bind(const naomi_jvs_lamp_map_t *map, uint32_t count) {
    naomi_jvs_lamp_map_ptr = map;
    naomi_jvs_lamp_map_count = count;
}

uint8_t naomi_jvs_lamp_map(uint8_t lamp) {
    uint8_t out;
    uint32_t i;

    if(naomi_jvs_lamp_map_ptr == 0 || naomi_jvs_lamp_map_count == 0) {
        return lamp;
    }
    out = 0;
    for(i = 0; i < naomi_jvs_lamp_map_count; i++) {
        if(lamp & naomi_jvs_lamp_map_ptr[i].src_mask) {
            out = (uint8_t)(out | naomi_jvs_lamp_map_ptr[i].dst_mask);
        }
    }
    return out;
}

uint8_t naomi_jvs_lamp_get(const volatile uint8_t *pkt) {
    if(pkt == 0) {
        return 0;
    }
    return pkt[NAOMI_JVS_LAMP_OFF];
}

void naomi_jvs_lamp_put(volatile uint8_t *pkt, uint8_t lamp) {
    if(pkt == 0) {
        return;
    }
    pkt[NAOMI_JVS_LAMP_OFF] = lamp;
}

void naomi_jvs_mask_motor(volatile uint8_t *sw) {
    uint32_t i;

    for(i = 0; i < NAOMI_JVS_PLAYER_COUNT; i++) {
        sw[i * NAOMI_JVS_PLAYER_STRIDE + 1] &= (uint8_t)~NAOMI_JVS_MOTOR_MASK;
    }
}
