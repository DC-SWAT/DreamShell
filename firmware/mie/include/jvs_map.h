/**
 * DreamShell MIE firmware
 * Per-game JVS remap
 * (c)2026 SWAT <http://www.dc-swat.ru>
 */

#ifndef MIE_JVS_MAP_H
#define MIE_JVS_MAP_H

#include <stdint.h>

uint8_t jvs_map_sticky(void);
void mie_stay(void);
void ior_jvs_map(uint8_t *payload);
void jvs_map_arm(const uint8_t *req, uint8_t len);
void jvs_map_reply(const uint8_t *req, uint8_t req_len, uint8_t *pkt, uint8_t pkt_len);
void jvs_map_reply_last(uint8_t *pkt, uint8_t pkt_len);

#endif
