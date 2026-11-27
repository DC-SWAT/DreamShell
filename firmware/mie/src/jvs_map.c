/**
 * DreamShell MIE firmware
 * Per-game JVS button and analog remap
 * (c)2026 SWAT <http://www.dc-swat.ru>
 */

#include "hw.h"
#include "maple.h"
#include "jvs_map.h"
#include <naomi/jvs_map.h>

#define JVS_MAP_PLAYERS     2
#define JVS_MAP_CODE_BASE   1
#define JVS_MAP_SYS         (DS_JVS_MAP_PANEL + 2)

static const uint8_t player_byte[DS_JVS_MAP_PLAYER] = {
    0, 0, 0, 0, 0, 0, 0,
    1, 1, 1, 1, 1, 1, 1, 1,
    0
};

static const uint8_t player_mask[DS_JVS_MAP_PLAYER] = {
    0x80, 0x20, 0x10, 0x08, 0x04, 0x02, 0x01,
    0x80, 0x40, 0x20, 0x10, 0x08, 0x04, 0x02, 0x01,
    0x40
};

static uint8_t map_bytes[DS_JVS_MAP_SRC];
static uint8_t map_got[DS_JVS_MAP_SRC];
static uint8_t sticky;
static const uint8_t *armed_req;
static uint8_t armed_len;

uint8_t jvs_map_sticky(void) {
    return sticky;
}

void mie_stay(void) {
    if (sticky) {
        for (;;) {
        }
    }
    mie_rom();
}

void jvs_map_arm(const uint8_t *req, uint8_t len) {
    armed_req = req;
    armed_len = len;
}

static void map_ack(void) {
    reply_buf[0] = MAPLE_RESP_IO;
    reply_buf[1] = 0;
    reply_buf[2] = MAPLE_ADDR;
    reply_buf[3] = 1;
    reply_buf[4] = MAPLE_IO_JVS_MAP_ACK;
    reply_buf[5] = 0;
    reply_buf[6] = 0;
    reply_buf[7] = 0;
    maple_reply_iy();
}

void ior_jvs_map(uint8_t *payload) {
    uint8_t off;
    uint8_t n;
    uint8_t i;
    uint8_t words;
    uint8_t full;

    off = payload[JVS_MAP_PAY_OFF];
    words = MAPLE_BUF[3];
    if (words == 0 || off >= DS_JVS_MAP_SRC) {
        map_ack();
        return;
    }
    n = (uint8_t)((words << 2) - JVS_MAP_PAY_DATA);
    if ((uint16_t)off + n > DS_JVS_MAP_SRC) {
        n = (uint8_t)(DS_JVS_MAP_SRC - off);
    }
    for (i = 0; i < n; i++) {
        map_bytes[off + i] = payload[JVS_MAP_PAY_DATA + i];
        map_got[off + i] = 1;
    }
    full = 1;
    for (i = 0; i < DS_JVS_MAP_SRC; i++) {
        if (map_got[i] == 0) {
            full = 0;
            break;
        }
    }
    if (full) {
        sticky = 1;
    }
    map_ack();
}

static void read_player(uint8_t *on, uint8_t base, const uint8_t *bytes, uint8_t nbytes) {
    uint8_t i;

    for (i = 0; i < DS_JVS_MAP_PLAYER; i++) {
        if (player_byte[i] >= nbytes) {
            continue;
        }
        if (bytes[player_byte[i]] & player_mask[i]) {
            on[base + i] = 1;
        }
    }
}

static void write_player(const uint8_t *out, uint8_t base, uint8_t *bytes, uint8_t nbytes) {
    uint8_t i;

    for (i = 0; i < DS_JVS_MAP_PLAYER; i++) {
        uint8_t b;

        if (player_byte[i] >= nbytes) {
            continue;
        }
        b = player_byte[i];
        bytes[b] = (uint8_t)(bytes[b] & (uint8_t)~player_mask[i]);
        if (out[base + i]) {
            bytes[b] = (uint8_t)(bytes[b] | player_mask[i]);
        }
    }
}

static void apply_buttons(const uint8_t *on, uint8_t *out) {
    uint8_t i;

    for (i = 0; i < DS_JVS_MAP_BUTTON; i++) {
        out[i] = 0;
    }
    for (i = 0; i < DS_JVS_MAP_BUTTON; i++) {
        uint8_t code;
        uint8_t dest;

        if (on[i] == 0) {
            continue;
        }
        code = map_bytes[i];
        if (code == DS_JVS_REMAP_KEEP) {
            dest = i;
        }
        else
        if (code == DS_JVS_REMAP_NONE) {
            continue;
        }
        else {
            dest = (uint8_t)(code - JVS_MAP_CODE_BASE);
            if (dest >= DS_JVS_MAP_BUTTON) {
                continue;
            }
        }
        out[dest] = 1;
    }
}

static void remap_switches(uint8_t *sys, uint8_t players, uint8_t nbytes) {
    uint8_t on[DS_JVS_MAP_BUTTON];
    uint8_t out[DS_JVS_MAP_BUTTON];
    uint8_t i;
    uint8_t p;
    uint8_t nplay;

    for (i = 0; i < DS_JVS_MAP_BUTTON; i++) {
        on[i] = 0;
    }
    if (sys[0] & JVS_SYS_TEST) {
        on[JVS_MAP_SYS] = 1;
    }
    nplay = players;
    if (nplay > JVS_MAP_PLAYERS) {
        nplay = JVS_MAP_PLAYERS;
    }
    for (p = 0; p < nplay; p++) {
        read_player(on, (uint8_t)(p * DS_JVS_MAP_PLAYER),
                    sys + 1 + (uint16_t)p * nbytes, nbytes);
    }
    apply_buttons(on, out);
    sys[0] = (uint8_t)(sys[0] & (uint8_t)~JVS_SYS_TEST);
    if (out[JVS_MAP_SYS]) {
        sys[0] = (uint8_t)(sys[0] | JVS_SYS_TEST);
    }
    for (p = 0; p < nplay; p++) {
        write_player(out, (uint8_t)(p * DS_JVS_MAP_PLAYER),
                     sys + 1 + (uint16_t)p * nbytes, nbytes);
    }
}

static void remap_analog(uint8_t *data, uint8_t n) {
    uint8_t raw[DS_JVS_MAP_ANALOG * 2];
    uint8_t count;
    uint8_t i;

    count = n;
    if (count > DS_JVS_MAP_ANALOG) {
        count = DS_JVS_MAP_ANALOG;
    }
    for (i = 0; i < (uint8_t)(count * 2); i++) {
        raw[i] = data[i];
    }
    for (i = 0; i < count; i++) {
        data[i * 2] = 0;
        data[i * 2 + 1] = 0;
    }
    for (i = 0; i < count; i++) {
        uint8_t code;
        uint8_t dest;

        code = map_bytes[DS_JVS_MAP_BUTTON + i];
        if (code == DS_JVS_REMAP_NONE) {
            continue;
        }
        if (code == DS_JVS_REMAP_KEEP) {
            dest = i;
        }
        else {
            if (code <= DS_JVS_MAP_BUTTON) {
                continue;
            }
            dest = (uint8_t)(code - JVS_MAP_CODE_BASE - DS_JVS_MAP_BUTTON);
            if (dest >= count) {
                continue;
            }
        }
        data[dest * 2] = raw[i * 2];
        data[dest * 2 + 1] = raw[i * 2 + 1];
    }
}

static uint8_t take(const uint8_t **p, uint8_t *left, uint8_t *out) {
    if (*left == 0) {
        return 0;
    }
    *out = **p;
    (*p)++;
    (*left)--;
    return 1;
}

static uint8_t block_len(uint8_t n, uint8_t width, uint8_t extra, uint8_t *len) {
    uint16_t bytes;

    bytes = (uint16_t)n * width + extra;
    if (bytes > 0xFF) {
        return 0;
    }
    *len = (uint8_t)bytes;
    return 1;
}

static void fix_sum(uint8_t *pkt, uint8_t stored) {
    uint8_t sum;
    uint8_t i;

    if (stored < 5) {
        return;
    }
    sum = 0;
    for (i = 1; i < (uint8_t)(stored - 1); i++) {
        sum = (uint8_t)(sum + pkt[i]);
    }
    pkt[stored - 1] = sum;
}

void jvs_map_reply(const uint8_t *req, uint8_t req_len, uint8_t *pkt, uint8_t pkt_len) {
    uint8_t *rep;
    uint8_t rep_left;
    uint8_t cmd;

    if (sticky == 0 || req == 0 || pkt == 0 || pkt_len < 5) {
        return;
    }
    if (pkt[3] != JVS_STATUS_OK) {
        return;
    }
    rep = pkt + 4;
    rep_left = (uint8_t)(pkt_len - 5);
    while (req_len != 0 && rep_left != 0) {
        uint8_t arg;
        uint8_t arg2;
        uint8_t report;
        uint8_t blen;
        uint16_t step;

        cmd = *req;
        req++;
        req_len--;
        if (cmd == JVS_CMD_SWINP) {
            if (!take(&req, &req_len, &arg) || !take(&req, &req_len, &arg2)) {
                break;
            }
            if (!block_len(arg, arg2, 1, &blen)) {
                break;
            }
            step = (uint16_t)blen + 1;
            if (rep_left < step) {
                break;
            }
            report = *rep;
            if (report != JVS_REPORT_OK) {
                break;
            }
            remap_switches(rep + 1, arg, arg2);
            rep += step;
            rep_left = (uint8_t)(rep_left - step);
        }
        else
        if (cmd == JVS_CMD_COININP) {
            if (!take(&req, &req_len, &arg)) {
                break;
            }
            if (!block_len(arg, 2, 0, &blen)) {
                break;
            }
            step = (uint16_t)blen + 1;
            if (rep_left < step) {
                break;
            }
            if (*rep != JVS_REPORT_OK) {
                break;
            }
            rep += step;
            rep_left = (uint8_t)(rep_left - step);
        }
        else
        if (cmd == JVS_CMD_ANLINP) {
            if (!take(&req, &req_len, &arg)) {
                break;
            }
            if (!block_len(arg, 2, 0, &blen)) {
                break;
            }
            step = (uint16_t)blen + 1;
            if (rep_left < step) {
                break;
            }
            if (*rep != JVS_REPORT_OK) {
                break;
            }
            remap_analog(rep + 1, arg);
            rep += step;
            rep_left = (uint8_t)(rep_left - step);
        }
        else {
            break;
        }
    }
    fix_sum(pkt, pkt_len);
}

void jvs_map_reply_last(uint8_t *pkt, uint8_t pkt_len) {
    jvs_map_reply(armed_req, armed_len, pkt, pkt_len);
}
