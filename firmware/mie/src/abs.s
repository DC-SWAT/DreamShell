; DreamShell MIE firmware
; Fixed RAM addresses
; (c)2026 SWAT <http://www.dc-swat.ru>

.module ram
.include "layout.inc"
.area _CODE

.globl _reply_buf
.globl _jvs_state
.globl _jvs_node_id
.globl _jvs_mark
.globl _jvs_saved
.globl _active_flag
.globl _pkt_flag
.globl _rumble_fx
.globl _rumble_seq
.globl _jvs_frame
.globl _eeprom_buf
.globl _eeprom_wr
.globl _serial_state
.globl _serial_mark
.globl _serial_latch
.globl _serial_pos
.globl _serial_ptr
.globl _serial_limit
.globl _serial_buf_b
.globl _serial_buf_c
.globl _selftest_byte

_reply_buf = MIE_REPLY
_jvs_state = MIE_JVS_STATE
_jvs_node_id = MIE_JVS_NODE
_jvs_mark = MIE_JVS_MARK
_jvs_saved = MIE_JVS_SAVED
_active_flag = MIE_ACTIVE
_pkt_flag = MIE_PKT
_rumble_fx = MIE_RUMBLE_FX
_rumble_seq = MIE_RUMBLE_SEQ
_jvs_frame = MIE_JVS_FRAME
_eeprom_buf = MIE_EEPROM
_eeprom_wr = MIE_EEPROM_WR
_serial_state = MIE_SERIAL_STATE
_serial_mark = MIE_SERIAL_MARK
_serial_latch = MIE_SERIAL_LATCH
_serial_pos = MIE_SERIAL_POS
_serial_ptr = MIE_SERIAL_PTR
_serial_limit = MIE_SERIAL_LIMIT
_serial_buf_b = MIE_SERIAL_B
_serial_buf_c = MIE_SERIAL_C
_selftest_byte = MIE_SELFTEST
