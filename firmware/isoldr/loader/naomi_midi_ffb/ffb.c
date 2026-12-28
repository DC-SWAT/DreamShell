/**
 * DreamShell ISO Loader
 * Naomi MIDI force-feedback translator
 * (c)2026 SWAT <http://www.dc-swat.ru>
 */

#include "ffb.h"

unsigned char bit_reverse8(unsigned char value);

uint8_t ffb_profile = FFB_PROFILE_18W;
uint8_t ffb_mode = FFB_MODE_CK;
static uint8_t hold_phase;
static uint8_t damp_tick;

ffb_state_t ffb_state = {
	{0},
	0,
	0,
	FFB_CMD_STOP,
	0,
	0,
	0,
	0,
	FFB_MIDI_MASK,
	0,
	0,
	0,
	FFB_DAMPER_OFF,
	FFB_CMD_TORQUE_NEG,
	0,
	0
};

void ffb_reset(void) {
	uint32_t i;

	for(i = 0; i < FFB_Q_LEN; i++) {
		ffb_state.q[i] = 0;
	}
	ffb_state.head = 0;
	ffb_state.tail = 0;
	ffb_state.last = FFB_CMD_STOP;
	ffb_state.flags = 0;
	ffb_state.wire1 = 0;
	ffb_state.wire2 = 0;
	ffb_state.power = 0;
	ffb_state.maxspr = FFB_MIDI_MASK;
	ffb_state.lamp = 0;
	ffb_state.spring = 0;
	ffb_state.speed = 0;
	ffb_state.damper = FFB_DAMPER_OFF;
	ffb_state.torque = FFB_CMD_TORQUE_NEG;
	ffb_state.rumble = 0;
	ffb_state.rumble_wait = 0;
	hold_phase = FFB_HOLD_SPRING;
	damp_tick = 0;
}

static void enqueue(uint8_t cmd) {
	uint8_t next;

	next = (uint8_t)((ffb_state.tail + 1) & FFB_Q_MASK);
	if(next == ffb_state.head) {
		return;
	}
	ffb_state.q[ffb_state.tail] = cmd;
	ffb_state.tail = next;
}

static uint8_t hold_cmd(void);
static uint8_t damper_hold(void);

static uint8_t hold_cmd(void) {
	if((ffb_state.last & FFB_CMD_RUMBLE_MASK) != FFB_CMD_RUMBLE) {
		return ffb_state.last;
	}
	if(ffb_profile == FFB_PROFILE_F355) {
		return (uint8_t)(FFB_CMD_SPRING | (ffb_state.speed << FFB_SPEED_SHIFT) | ffb_state.spring);
	}
	return (uint8_t)(FFB_CMD_18W_GAIN | ffb_state.spring);
}

uint8_t ffb_dequeue(void) {
	uint8_t cmd;

	if((ffb_mode == FFB_MODE_KR
		|| (ffb_state.flags & FFB_FLAG_CAR) != 0)
		&& ffb_state.damper > FFB_DAMPER_OFF) {
		damp_tick = (uint8_t)(damp_tick + 1);
		if(damp_tick >= FFB_DAMPER_REFRESH) {
			damp_tick = 0;
			if(hold_phase == FFB_HOLD_DAMPER_LO) {
				hold_phase = FFB_HOLD_SPRING;
				ffb_state.last = (uint8_t)(FFB_CMD_DAMPER_LO
					| (ffb_state.damper & FFB_NIBBLE_MASK));
			}
			else {
				hold_phase = FFB_HOLD_DAMPER_LO;
				ffb_state.last = (uint8_t)(FFB_CMD_DAMPER_HI
					| ((ffb_state.damper >> 4) & FFB_NIBBLE_MASK));
			}
			return ffb_state.last;
		}
	}
	if(ffb_state.head == ffb_state.tail) {
		ffb_state.last = damper_hold();
		return ffb_state.last;
	}
	cmd = ffb_state.q[ffb_state.head];
	ffb_state.head = (uint8_t)((ffb_state.head + 1) & FFB_Q_MASK);
	ffb_state.last = cmd;
	return cmd;
}

void ffb_pack_wire(uint8_t cmd) {
	uint8_t packed;

	packed = bit_reverse8((uint8_t)~cmd);
	ffb_state.wire1 = (uint8_t)(packed >> 6);
	ffb_state.wire2 = (uint8_t)(packed << 2);
}

static uint8_t torque_step(uint8_t mag) {
	uint8_t step;

	if(mag > FFB_MIDI_CENTER) {
		mag = FFB_MIDI_CENTER;
	}
	step = (uint8_t)((mag * FFB_TORQUE_STEP_MAX) >> 7);
	if(step == 0) {
		step = 1;
	}
	if(step > FFB_TORQUE_STEP_MAX) {
		step = FFB_TORQUE_STEP_MAX;
	}
	return step;
}

static uint8_t power_cmd(uint8_t level) {
	uint8_t pct;

	pct = (uint8_t)(((uint16_t)level * FFB_POWER_PCT_MAX) / FFB_MIDI_MASK);
	if(pct < FFB_POWER_SPLIT_60) {
		return FFB_CMD_POWER_60;
	}
	if(pct < FFB_POWER_SPLIT_80) {
		return FFB_CMD_POWER_80;
	}
	if(pct < FFB_POWER_SPLIT_90) {
		return FFB_CMD_POWER_90;
	}
	return FFB_CMD_POWER_100;
}

static void enqueue_spring(void) {
	if(ffb_profile == FFB_PROFILE_F355) {
		enqueue((uint8_t)(FFB_CMD_SPRING | (ffb_state.speed << FFB_SPEED_SHIFT) | ffb_state.spring));
		return;
	}
	enqueue((uint8_t)(FFB_CMD_18W_GAIN | ffb_state.spring));
	if(ffb_mode == FFB_MODE_KR) {
		enqueue((uint8_t)(FFB_CMD_18W_CURVE | FFB_CMD_18W_CURVE_HIGH));
	}
	else {
		enqueue((uint8_t)(FFB_CMD_18W_CURVE | FFB_CMD_18W_CURVE_LIGHT));
	}
}

static void enqueue_damper(void) {
	enqueue((uint8_t)(FFB_CMD_DAMPER_HI | ((ffb_state.damper >> 4) & FFB_NIBBLE_MASK)));
	enqueue((uint8_t)(FFB_CMD_DAMPER_LO | (ffb_state.damper & FFB_NIBBLE_MASK)));
}

static void enqueue_damper_off(void) {
	enqueue((uint8_t)(FFB_CMD_DAMPER_HI | ((FFB_DAMPER_OFF >> 4) & FFB_NIBBLE_MASK)));
	enqueue((uint8_t)(FFB_CMD_DAMPER_LO | (FFB_DAMPER_OFF & FFB_NIBBLE_MASK)));
}

static void enqueue_restore(void) {
	enqueue_spring();
	if(ffb_state.damper > FFB_DAMPER_OFF) {
		enqueue_damper_off();
		enqueue_damper();
	}
}

static uint8_t damper_hold(void) {
	uint8_t phase;

	if(ffb_mode != FFB_MODE_KR
		&& (ffb_state.flags & FFB_FLAG_CAR) == 0) {
		return hold_cmd();
	}
	if(ffb_state.damper <= FFB_DAMPER_OFF) {
		return hold_cmd();
	}
	phase = hold_phase;
	hold_phase = (uint8_t)(hold_phase + 1);
	if(hold_phase >= FFB_HOLD_CYCLE) {
		hold_phase = FFB_HOLD_SPRING;
	}
	if(phase == FFB_HOLD_DAMPER_HI) {
		return (uint8_t)(FFB_CMD_DAMPER_HI | ((ffb_state.damper >> 4) & FFB_NIBBLE_MASK));
	}
	if(phase == FFB_HOLD_DAMPER_LO) {
		return (uint8_t)(FFB_CMD_DAMPER_LO | (ffb_state.damper & FFB_NIBBLE_MASK));
	}
	if(ffb_profile == FFB_PROFILE_F355) {
		return (uint8_t)(FFB_CMD_SPRING | (ffb_state.speed << FFB_SPEED_SHIFT) | ffb_state.spring);
	}
	return (uint8_t)(FFB_CMD_18W_GAIN | ffb_state.spring);
}

static void ensure_ready(void) {
	if((ffb_state.flags & FFB_FLAG_READY) != 0) {
		return;
	}
	ffb_state.flags = (uint8_t)(ffb_state.flags | FFB_FLAG_READY);
	enqueue(FFB_CMD_STOP);
	if(ffb_state.power == 0) {
		if(ffb_mode == FFB_MODE_KR) {
			ffb_state.power = FFB_CMD_POWER_100;
		}
		else
		if(ffb_mode == FFB_MODE_CAR) {
			ffb_state.power = FFB_CMD_POWER_90;
		}
		else {
			ffb_state.power = FFB_CMD_POWER_80;
		}
	}
	enqueue(ffb_state.power);
	if(ffb_mode == FFB_MODE_CAR || ffb_mode == FFB_MODE_KR) {
		if(ffb_state.spring == 0) {
			ffb_state.spring = FFB_SPRING_CAR_HOLD;
		}
		enqueue_spring();
	}
}

int midi_xlat(const uint8_t *pkt) {
	uint8_t cmd;
	uint8_t b1;
	uint8_t b2;
	uint16_t val;
	uint8_t mag;
	uint8_t step;
	uint8_t damp;
	uint8_t gain;

	cmd = (uint8_t)(pkt[0] & FFB_MIDI_MASK);
	b1 = (uint8_t)(pkt[1] & FFB_MIDI_MASK);
	b2 = (uint8_t)(pkt[2] & FFB_MIDI_MASK);
	if(ffb_mode == FFB_MODE_CAR) {
		ffb_state.flags = (uint8_t)(ffb_state.flags | FFB_FLAG_CAR);
	}
	ensure_ready();
	if(cmd == FFB_MIDI_CMD_ENABLE) {
		if((b2 & FFB_MIDI_ENABLE_BIT) == 0) {
			enqueue(FFB_CMD_STOP);
			ffb_state.rumble = 0;
			ffb_state.rumble_wait = 0;
			ffb_state.flags = (uint8_t)(ffb_state.flags & (uint8_t)~FFB_FLAG_ON);
		}
		else {
			enqueue(FFB_CMD_ENABLE);
			ffb_state.flags = (uint8_t)(ffb_state.flags | FFB_FLAG_ON);
			enqueue_restore();
		}
		return 1;
	}
	if(cmd == FFB_MIDI_CMD_MAXSPR) {
		ffb_state.maxspr = b1;
		return 1;
	}
	if(cmd == FFB_MIDI_CMD_POWER) {
		ffb_state.power = power_cmd(b1);
		if(ffb_mode == FFB_MODE_CAR
			&& ffb_state.power > FFB_CMD_POWER_90) {
			ffb_state.power = FFB_CMD_POWER_90;
		}
		enqueue(FFB_CMD_STOP);
		enqueue(ffb_state.power);
		if((ffb_state.flags & FFB_FLAG_ON) != 0) {
			enqueue(FFB_CMD_ENABLE);
			enqueue_restore();
		}
		return 1;
	}
	if(cmd == FFB_MIDI_CMD_TORQUE) {
		val = (uint16_t)(((uint16_t)b1 << 7) | b2);
		if(val == FFB_MIDI_CENTER) {
			ffb_state.torque = FFB_CMD_TORQUE_NEG;
			enqueue(ffb_state.torque);
			return 1;
		}
		if(val > FFB_MIDI_CENTER) {
			mag = (uint8_t)(val - FFB_MIDI_CENTER);
			step = torque_step(mag);
			ffb_state.torque = (uint8_t)(FFB_CMD_TORQUE_POS | step);
			enqueue(ffb_state.torque);
			return 1;
		}
		mag = (uint8_t)(FFB_MIDI_CENTER - val);
		step = torque_step(mag);
		ffb_state.torque = (uint8_t)(FFB_CMD_TORQUE_NEG | step);
		enqueue(ffb_state.torque);
		return 1;
	}
	if(cmd == FFB_MIDI_CMD_RUMBLE) {
		if(b2 <= FFB_RUMBLE_OFF) {
			if(ffb_state.rumble != 0) {
				ffb_state.rumble = 0;
				ffb_state.rumble_wait = 0;
				enqueue_spring();
				if((ffb_state.flags & FFB_FLAG_CAR) != 0
					&& ffb_state.damper > FFB_DAMPER_OFF) {
					enqueue_damper();
				}
			}
			return 1;
		}
		if((ffb_state.flags & FFB_FLAG_CAR) != 0) {
			mag = FFB_RUMBLE_WAVE;
		}
		else {
			mag = (uint8_t)(b2 - 1);
			if(mag > FFB_RUMBLE_MIDI_MAX) {
				mag = FFB_RUMBLE_MIDI_MAX;
			}
			mag = (uint8_t)(((uint16_t)mag * FFB_RUMBLE_MAX) / FFB_RUMBLE_MIDI_MAX);
			if(mag == 0) {
				mag = 1;
			}
		}
		if(ffb_state.rumble == mag) {
			ffb_state.rumble_wait = (uint8_t)(ffb_state.rumble_wait + 1);
			if(ffb_state.rumble_wait < FFB_RUMBLE_GAP) {
				return 1;
			}
		}
		ffb_state.rumble = mag;
		ffb_state.rumble_wait = 0;
		enqueue((uint8_t)(FFB_CMD_RUMBLE | mag));
		enqueue_spring();
		if((ffb_state.flags & FFB_FLAG_CAR) != 0
			&& ffb_state.damper > FFB_DAMPER_OFF) {
			enqueue_damper();
		}
		return 1;
	}
	if(cmd == FFB_MIDI_CMD_DAMPER) {
		if((ffb_state.flags & FFB_FLAG_CAR) != 0) {
			if(b2 == 0) {
				if((ffb_state.flags & FFB_FLAG_ON) != 0) {
					damp = (uint8_t)(FFB_DAMPER_OFF + FFB_DAMPER_CAR_MIN);
				}
				else {
					damp = FFB_DAMPER_OFF;
				}
			}
			else
			if(b1 == FFB_DAMPER_CAR_MENU_ID) {
				damp = (uint8_t)(FFB_DAMPER_OFF + FFB_DAMPER_CAR_MENU);
			}
			else {
				damp = (uint8_t)(b2 >> FFB_DAMPER_CAR_SHIFT);
				if(damp < FFB_DAMPER_CAR_MIN) {
					damp = FFB_DAMPER_CAR_MIN;
				}
				if(damp > FFB_DAMPER_CAR_MAX) {
					damp = FFB_DAMPER_CAR_MAX;
				}
				damp = (uint8_t)(FFB_DAMPER_OFF + damp);
			}
		}
		else
		if(b2 == 0) {
			damp = FFB_DAMPER_OFF;
		}
		else {
			damp = (uint8_t)(FFB_DAMPER_OFF + b2);
		}
		ffb_state.damper = damp;
		enqueue_damper();
		if(ffb_mode == FFB_MODE_KR) {
			enqueue_spring();
		}
		return 1;
	}
	if(cmd == FFB_MIDI_CMD_CENTER) {
		if(ffb_profile == FFB_PROFILE_F355) {
			return 1;
		}
		val = (uint16_t)(((uint16_t)b1 << 7) | b2);
		if(val < FFB_MIDI_CENTER) {
			step = (uint8_t)((FFB_MIDI_CENTER - val) >> FFB_CENTER_SHIFT);
			if(step > FFB_NIBBLE_MASK) {
				step = FFB_NIBBLE_MASK;
			}
			enqueue((uint8_t)(FFB_CMD_18W_CENTER_ADD | step));
			return 1;
		}
		step = (uint8_t)((val - FFB_MIDI_CENTER) >> FFB_CENTER_SHIFT);
		if(step > FFB_NIBBLE_MASK) {
			step = FFB_NIBBLE_MASK;
		}
		enqueue((uint8_t)(FFB_CMD_18W_CENTER_SUB | step));
		return 1;
	}
	if(cmd == FFB_MIDI_CMD_HOME) {
		if(ffb_profile == FFB_PROFILE_F355) {
			return 1;
		}
		enqueue(FFB_CMD_18W_CENTER_ADD);
		return 1;
	}
	if(cmd == FFB_MIDI_CMD_SPRING) {
		gain = b1;
		if(ffb_state.maxspr != 0 && gain > ffb_state.maxspr) {
			gain = ffb_state.maxspr;
		}
		if(ffb_mode == FFB_MODE_KR) {
			gain = (uint8_t)(gain >> 2);
		}
		else {
			gain = (uint8_t)(gain >> 3);
		}
		if(gain > FFB_GAIN_MAX) {
			gain = FFB_GAIN_MAX;
		}
		if((ffb_state.flags & FFB_FLAG_CAR) != 0 && gain != 0
			&& gain < FFB_SPRING_CAR_MIN) {
			gain = FFB_SPRING_CAR_MIN;
		}
		ffb_state.spring = gain;
		enqueue_spring();
		return 1;
	}
	if(cmd == FFB_MIDI_CMD_RESET) {
		ffb_state.head = 0;
		ffb_state.tail = 0;
		ffb_state.rumble = 0;
		ffb_state.rumble_wait = 0;
		hold_phase = FFB_HOLD_SPRING;
		enqueue(FFB_CMD_STOP);
		ffb_state.flags = (uint8_t)(ffb_state.flags & (uint8_t)~FFB_FLAG_ON);
		return 1;
	}
	return 1;
}
