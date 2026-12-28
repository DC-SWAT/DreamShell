/**
 * DreamShell ISO Loader
 * Alien Front JVS force-feedback
 * (c)2026 SWAT <http://www.dc-swat.ru>
 */

#include "jvs.h"

void naomi_jvs_ffb_alien_lamp(uint32_t lamp) {
    volatile uint32_t *lenp = (volatile uint32_t *)0x0d846c7c;
    volatile uint8_t *buf = (volatile uint8_t *)0x0d846cf4;

    naomi_jvs_write_out(buf + 32, (uint8_t)lamp);
    *lenp = NAOMI_JVS_OUT_LEN;
}
