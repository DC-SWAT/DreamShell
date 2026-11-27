/**
 * DreamShell MIE firmware
 * RAM map. Move MIE_RAM_BASE and MIE_IRQ_PAGE; the other addresses follow.
 * The image ends at the interrupt table, so the gap above the code is not uploaded.
 * (c)2026 SWAT <http://www.dc-swat.ru>
 */

#ifndef MIE_LAYOUT_H
#define MIE_LAYOUT_H

#define MIE_CODE_BASE       0x8010
#define MIE_CODE_LIMIT      0xB500
#define MIE_DATA_BASE       0xB500
#define MIE_IRQ_PAGE        0xB6
#define MIE_VECTOR_LO       0xF2
#define MIE_VECTOR_BYTES    14
#define MIE_IMAGE_END       0xB700
#define MIE_RAM_BASE        0xB700
#define MIE_SELFTEST        0xF500
#define MIE_NODE_SLOTS      0x20
#define MIE_NODE_STRIDE     0x100

#define MIE_OFF_REPLY       0x0000
#define MIE_OFF_JVS_STATE   0x0280
#define MIE_OFF_JVS_NODE    0x0282
#define MIE_OFF_JVS_MARK    0x0284
#define MIE_OFF_JVS_SAVED   0x02B0
#define MIE_OFF_ACTIVE      0x02C8
#define MIE_OFF_PKT         0x02CE
#define MIE_OFF_RUMBLE_FX   0x02D0
#define MIE_OFF_RUMBLE_SEQ  0x02D4
#define MIE_OFF_JVS_FRAME   0x0600
#define MIE_OFF_SAVED       0x0800
#define MIE_OFF_MACRO       0x0A00
#define MIE_OFF_SIDE        0x0F00
#define MIE_OFF_EEPROM      0x1000
#define MIE_OFF_EEPROM_WR   0x1100
#define MIE_OFF_SERIAL_MARK 0x1210
#define MIE_OFF_SERIAL_STATE 0x1211
#define MIE_OFF_SERIAL_LATCH 0x1212
#define MIE_OFF_SERIAL_POS  0x1240
#define MIE_OFF_SERIAL_PTR  0x1242
#define MIE_OFF_SERIAL_LIMIT 0x1244
#define MIE_OFF_SERIAL_B    0x1600
#define MIE_OFF_SERIAL_C    0x1A00
#define MIE_OFF_NODES       0x1E00

#define MIE_VECTORS         ((MIE_IRQ_PAGE << 8) | MIE_VECTOR_LO)
#define MIE_REPLY           (MIE_RAM_BASE + MIE_OFF_REPLY)
#define MIE_JVS_STATE       (MIE_RAM_BASE + MIE_OFF_JVS_STATE)
#define MIE_JVS_NODE        (MIE_RAM_BASE + MIE_OFF_JVS_NODE)
#define MIE_JVS_MARK        (MIE_RAM_BASE + MIE_OFF_JVS_MARK)
#define MIE_JVS_SAVED       (MIE_RAM_BASE + MIE_OFF_JVS_SAVED)
#define MIE_ACTIVE          (MIE_RAM_BASE + MIE_OFF_ACTIVE)
#define MIE_PKT             (MIE_RAM_BASE + MIE_OFF_PKT)
#define MIE_RUMBLE_FX       (MIE_RAM_BASE + MIE_OFF_RUMBLE_FX)
#define MIE_RUMBLE_SEQ      (MIE_RAM_BASE + MIE_OFF_RUMBLE_SEQ)
#define MIE_JVS_FRAME       (MIE_RAM_BASE + MIE_OFF_JVS_FRAME)
#define MIE_SAVED           (MIE_RAM_BASE + MIE_OFF_SAVED)
#define MIE_MACRO           (MIE_RAM_BASE + MIE_OFF_MACRO)
#define MIE_SIDE            (MIE_RAM_BASE + MIE_OFF_SIDE)
#define MIE_EEPROM          (MIE_RAM_BASE + MIE_OFF_EEPROM)
#define MIE_EEPROM_WR       (MIE_RAM_BASE + MIE_OFF_EEPROM_WR)
#define MIE_SERIAL_MARK     (MIE_RAM_BASE + MIE_OFF_SERIAL_MARK)
#define MIE_SERIAL_STATE    (MIE_RAM_BASE + MIE_OFF_SERIAL_STATE)
#define MIE_SERIAL_LATCH    (MIE_RAM_BASE + MIE_OFF_SERIAL_LATCH)
#define MIE_SERIAL_POS      (MIE_RAM_BASE + MIE_OFF_SERIAL_POS)
#define MIE_SERIAL_PTR      (MIE_RAM_BASE + MIE_OFF_SERIAL_PTR)
#define MIE_SERIAL_LIMIT    (MIE_RAM_BASE + MIE_OFF_SERIAL_LIMIT)
#define MIE_SERIAL_B        (MIE_RAM_BASE + MIE_OFF_SERIAL_B)
#define MIE_SERIAL_C        (MIE_RAM_BASE + MIE_OFF_SERIAL_C)
#define MIE_NODES           (MIE_RAM_BASE + MIE_OFF_NODES)

#endif
