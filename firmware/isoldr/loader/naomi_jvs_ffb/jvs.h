/**
 * DreamShell ISO Loader
 * JVS input and force-feedback patches
 * (c)2026 SWAT <http://www.dc-swat.ru>
 */

#ifndef NAOMI_JVS_FFB_H
#define NAOMI_JVS_FFB_H

#include <main.h>
#include <arch/cache.h>
#include <naomi.h>

#define NAOMI_JVS_PLAYER_STRIDE      16
#define NAOMI_JVS_PLAYER_COUNT       2
#define NAOMI_JVS_MOTOR_MASK         0xf0
#define NAOMI_JVS_UP                 0x20
#define NAOMI_JVS_DOWN               0x10
#define NAOMI_JVS_LEFT               0x08
#define NAOMI_JVS_RIGHT              0x04
#define NAOMI_JVS_HORN               0x02
#define NAOMI_JVS_VIEW               0x80
#define NAOMI_JVS_OUT_CMD            0x32
#define NAOMI_JVS_OUT_COUNT          3
#define NAOMI_JVS_OUT_LEN            5
#define NAOMI_JVS_PKT_MIN            3
#define NAOMI_JVS_PKT_MAX            12
#define NAOMI_JVS_LAMP_OFF           2
#define NAOMI_JVS_WIRE1_OFF          3
#define NAOMI_JVS_WIRE2_OFF          4
#define NAOMI_JVS_WIRE1_SHIFT        6
#define NAOMI_JVS_WIRE2_SHIFT        2
#define NAOMI_JVS_ENABLE             0xfe
#define NAOMI_JVS_POWER              0xfc
#define NAOMI_JVS_POWER_60           0xfd
#define NAOMI_JVS_POWER_100          0xfa
#define NAOMI_JVS_GAIN               0x40
#define NAOMI_JVS_CURVE              0x60
#define NAOMI_JVS_RUMBLE             0x80
#define NAOMI_JVS_SPRING_GAIN        3
#define NAOMI_JVS_AF_GAIN            5
#define NAOMI_JVS_BOOT_DONE          4
#define NAOMI_JVS_M3_CLEAR           0xc6
#define NAOMI_JVS_M3_INIT            0xc7
#define NAOMI_JVS_M3_RESET           0xcb
#define NAOMI_JVS_M3_POWER_MODE      0xc4
#define NAOMI_JVS_M3_IDLE            0x00
#define NAOMI_JVS_M3_SEQ             0x01
#define NAOMI_JVS_M3_SEQ_LAST        7
#define NAOMI_JVS_M3_CENTER          0x08
#define NAOMI_JVS_M3_SPRING          0x10
#define NAOMI_JVS_M3_VIBRATE         0x30
#define NAOMI_JVS_M3_TORQUE_A        0x50
#define NAOMI_JVS_M3_TORQUE_LAST     0x6f
#define NAOMI_JVS_M3_TORQUE_HIT      13
#define NAOMI_JVS_M3_FX              0x90
#define NAOMI_JVS_M3_FX_LAST         0x9f
#define NAOMI_JVS_M3_POWER           0x70
#define NAOMI_JVS_M3_POWER_LAST      5
#define NAOMI_JVS_M3_LEVEL7          7
#define NAOMI_JVS_M3_NIBBLE          15
#define NAOMI_JVS_M3_POWER_SPLIT     2
#define NAOMI_JVS_M3_POWER_HIGH      4
#define NAOMI_JVS_SAFARI_GAIN_BASE   2
#define NAOMI_JVS_SAFARI_GAIN_CAP    6
#define NAOMI_JVS_RUMBLE_WAVE        25
#define NAOMI_JVS_RUMBLE_GAP         8
#define NAOMI_JVS_RUMBLE_HOLD        16

void naomi_jvs_ffb_taxi_game_stub(void);
void naomi_jvs_ffb_taxi_test_stub(void);
void naomi_jvs_ffb_alien_stub(void);
void naomi_jvs_ffb_safari_game_stub(void);
void naomi_jvs_ffb_safari_test_stub(void);
void naomi_jvs_ffb_wheeler_game_stub(void);
void naomi_jvs_ffb_wheeler_test_stub(void);
void naomi_jvs_ffb_riders_stub(void);
void naomi_jvs_ffb_send_stub(void);
void naomi_jvs_ffb_alien_lamp_stub(void);
void naomi_jvs_ffb_safari_game_ffb_stub(void);
void naomi_jvs_ffb_safari_game_lamp_stub(void);
void naomi_jvs_ffb_safari_test_ffb_stub(void);
void naomi_jvs_ffb_safari_test_lamp_stub(void);

extern uint32_t naomi_jvs_ffb_out_len;
extern uint8_t *naomi_jvs_ffb_out_pkt;
extern uint32_t naomi_jvs_ffb_orig_send;
extern uint8_t naomi_jvs_boot;
extern uint8_t naomi_jvs_translate;
extern uint8_t naomi_jvs_spring;
extern uint8_t naomi_jvs_power;
extern uint8_t naomi_jvs_last;
extern uint8_t naomi_jvs_rumble_hold;

void naomi_jvs_mask_motor(volatile uint8_t *sw);
int naomi_jvs_patch_one(uint8_t *dst, uint32_t size, uint32_t expect_size,
    uint32_t off, const uint8_t *sig, uint32_t sig_len, uint32_t stub);
void naomi_jvs_redirect(uint8_t *dst, uint32_t size, uint32_t send,
    const uint8_t *sig, uint32_t sig_len, uint32_t stub);
void naomi_jvs_arm(uint8_t translate, uint8_t spring, uint8_t power);
void naomi_jvs_write_out(volatile uint8_t *pkt, uint8_t lamp);
uint8_t naomi_jvs_spring_cmd(void);
uint8_t naomi_jvs_rumble_tick(void);
uint8_t naomi_jvs_issue(uint8_t cmd);
uint8_t naomi_jvs_rev8(uint8_t value);
uint8_t naomi_jvs_lamp_map(uint8_t lamp);
uint8_t naomi_jvs_lamp_get(const volatile uint8_t *pkt);
void naomi_jvs_lamp_put(volatile uint8_t *pkt, uint8_t lamp);
void naomi_jvs_taxi_map_bind(void);
void naomi_jvs_alien_map_bind(void);
void naomi_jvs_safari_map_bind(void);
void naomi_jvs_wheeler_bind(volatile uint8_t *id,
    volatile uint16_t *game_p2, volatile uint32_t *test_packed);
void naomi_jvs_ffb_wheeler_game_map(void);
void naomi_jvs_ffb_wheeler_test_map(void);
void naomi_jvs_ffb_riders_map(void);
void naomi_jvs_taxi_patch(uint8_t *dst, uint32_t size);
void naomi_jvs_alien_patch(uint8_t *dst, uint32_t size);
void naomi_jvs_safari_patch(uint8_t *dst, uint32_t size);
void naomi_jvs_wheeler_patch(uint8_t *dst, uint32_t size);
void naomi_jvs_riders_patch(uint8_t *dst, uint32_t size);

#endif
