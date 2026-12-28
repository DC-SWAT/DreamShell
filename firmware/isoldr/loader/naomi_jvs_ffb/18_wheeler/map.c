/**
 * DreamShell ISO Loader
 * 18 Wheeler cabinet mapping
 * (c)2026 SWAT <http://www.dc-swat.ru>
 */

#include "map.h"

#define WHEELER_GAME_DOWN            0x02
#define WHEELER_GAME_LEFT            0x04
#define WHEELER_TEST_DOWN            0x1000
#define WHEELER_TEST_LEFT            0x0800
#define WHEELER_ID_LEN               80

static volatile uint8_t *wheeler_id;
static volatile uint16_t *wheeler_game_p2;
static volatile uint32_t *wheeler_test_packed;

void naomi_jvs_wheeler_bind(volatile uint8_t *id,
    volatile uint16_t *game_p2, volatile uint32_t *test_packed) {
    wheeler_id = id;
    wheeler_game_p2 = game_p2;
    wheeler_test_packed = test_packed;
}

static int naomi_jvs_wheeler_has(const char *tag) {
    uint32_t i;
    uint32_t n;
    uint32_t j;

    if(wheeler_id == 0 || tag == 0) {
        return 0;
    }
    for(n = 0; tag[n] != 0; n++) {
    }
    if(n == 0 || n >= WHEELER_ID_LEN) {
        return 0;
    }
    for(i = 0; i + n < WHEELER_ID_LEN; i++) {
        for(j = 0; j < n; j++) {
            if(wheeler_id[i + j] != (uint8_t)tag[j]) {
                break;
            }
        }
        if(j == n) {
            return 1;
        }
        if(wheeler_id[i] == 0) {
            return 0;
        }
    }
    return 0;
}

static int naomi_jvs_wheeler_type1(void) {
    return naomi_jvs_wheeler_has("837-13551");
}

void naomi_jvs_ffb_wheeler_game_map(void) {
    uint16_t packed;

    if(!naomi_jvs_wheeler_type1() || wheeler_game_p2 == 0) {
        return;
    }
    packed = *wheeler_game_p2;
    if(packed & WHEELER_GAME_DOWN) {
        *wheeler_game_p2 = (uint16_t)(packed | WHEELER_GAME_LEFT);
    }
}

void naomi_jvs_ffb_wheeler_test_map(void) {
    uint32_t packed;

    if(!naomi_jvs_wheeler_type1() || wheeler_test_packed == 0) {
        return;
    }
    packed = *wheeler_test_packed;
    if(packed & WHEELER_TEST_DOWN) {
        *wheeler_test_packed = packed | WHEELER_TEST_LEFT;
    }
}
