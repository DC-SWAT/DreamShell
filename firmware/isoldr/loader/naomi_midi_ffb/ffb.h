/**
 * DreamShell ISO Loader
 * NAOMI MIDI force-feedback translator
 * (c)2026 SWAT <http://www.dc-swat.ru>
 */

#ifndef NAOMI_MIDI_FFB_H
#define NAOMI_MIDI_FFB_H

#include <stdint.h>
#include "profile.h"

#define FFB_Q_LEN 32
#define FFB_Q_MASK 31
#define FFB_FLAG_READY 1
#define FFB_FLAG_ON 2
#define FFB_FLAG_CAR 4
#define FFB_MIDI_MASK 0x7f
#define FFB_MIDI_CENTER 0x80
#define FFB_MIDI_CMD_ENABLE 0
#define FFB_MIDI_CMD_MAXSPR 1
#define FFB_MIDI_CMD_POWER 3
#define FFB_MIDI_CMD_TORQUE 4
#define FFB_MIDI_CMD_RUMBLE 5
#define FFB_MIDI_CMD_DAMPER 6
#define FFB_MIDI_CMD_CENTER 7
#define FFB_MIDI_CMD_SPRING 11
#define FFB_MIDI_CMD_HOME 0x70
#define FFB_MIDI_CMD_RESET 0x7f
#define FFB_MIDI_ENABLE_BIT 1
#define FFB_CENTER_SHIFT 3
#define FFB_CMD_STOP 0xff
#define FFB_CMD_ENABLE 0xfe
#define FFB_CMD_POWER_100 0xfa
#define FFB_CMD_POWER_90 0xfb
#define FFB_CMD_POWER_80 0xfc
#define FFB_CMD_POWER_60 0xfd
#define FFB_CMD_SPRING 0x40
#define FFB_CMD_18W_GAIN 0x40
#define FFB_CMD_18W_CENTER_ADD 0x50
#define FFB_CMD_18W_CURVE 0x60
#define FFB_CMD_18W_CENTER_SUB 0x70
#define FFB_CMD_18W_CURVE_LIGHT 1
#define FFB_CMD_18W_CURVE_HIGH 5
#define FFB_CMD_RUMBLE 0x80
#define FFB_CMD_RUMBLE_MASK 0xc0
#define FFB_CMD_DAMPER_LO 0xc0
#define FFB_CMD_DAMPER_HI 0xd0
#define FFB_CMD_TORQUE_NEG 0xe0
#define FFB_CMD_TORQUE_POS 0xe8
#define FFB_TORQUE_STEP_MAX 7
#define FFB_GAIN_MAX 15
#define FFB_SPEED_MAX 3
#define FFB_SPEED_SHIFT 4
#define FFB_RUMBLE_MAX 63
#define FFB_RUMBLE_MIDI_MAX 80
#define FFB_RUMBLE_OFF 1
#define FFB_RUMBLE_WAVE 24
#define FFB_RUMBLE_GAP 8
#define FFB_DAMPER_REFRESH 6
#define FFB_DAMPER_CAR_SHIFT 2
#define FFB_DAMPER_CAR_MENU 1
#define FFB_DAMPER_CAR_MENU_ID 8
#define FFB_DAMPER_CAR_MIN 8
#define FFB_DAMPER_CAR_MAX 20
#define FFB_SPRING_CAR_MIN 4
#define FFB_SPRING_CAR_HOLD 6
#define FFB_HOLD_SPRING 0
#define FFB_HOLD_DAMPER_HI 1
#define FFB_HOLD_DAMPER_LO 2
#define FFB_HOLD_CYCLE 3
#define FFB_NIBBLE_MASK 15
#define FFB_POWER_PCT_MAX 100
#define FFB_POWER_SPLIT_60 70
#define FFB_POWER_SPLIT_80 85
#define FFB_POWER_SPLIT_90 95
#define FFB_DAMPER_OFF 0x80
#define FFB_JVS_OUT_CMD 0x32
#define FFB_JVS_OUT_COUNT 3

enum {
	FFB_MODE_CK = 0,
	FFB_MODE_CAR,
	FFB_MODE_KR
};

typedef struct {
	uint8_t q[FFB_Q_LEN];
	uint8_t head;
	uint8_t tail;
	uint8_t last;
	uint8_t flags;
	uint8_t wire1;
	uint8_t wire2;
	uint8_t power;
	uint8_t maxspr;
	uint8_t lamp;
	uint8_t spring;
	uint8_t speed;
	uint8_t damper;
	uint8_t torque;
	uint8_t rumble;
	uint8_t rumble_wait;
} ffb_state_t;

extern ffb_state_t ffb_state;
extern uint8_t ffb_profile;
extern uint8_t ffb_mode;

void ffb_reset(void);
uint8_t ffb_dequeue(void);
void ffb_pack_wire(uint8_t cmd);
int midi_xlat(const uint8_t *pkt);

#endif
