/* DreamShell ##version##

   main.c - MIE/JVS manager
   Copyright (C) 2026 Ruslan Rostovtsev

*/

#include "ds.h"
#include <dc/maple/mie.h>

#define MIE_CMD_FFB_POWER_DEFAULT   60
#define MIE_CMD_FFB_POWER_MAX       100
#define MIE_CMD_FFB_GAIN_DEFAULT    10
#define MIE_CMD_FFB_GAIN_MAX        15
#define MIE_CMD_FFB_SPEED_MAX       3
#define MIE_CMD_FFB_DAMPER_OFF      0x80
#define MIE_CMD_FFB_BYTE_MAX        255
#define MIE_CMD_FFB_RUMBLE_MAX      63
#define MIE_CMD_FFB_TORQUE_MAX      7
#define MIE_CMD_FFB_DRIVE_MAX       7
#define MIE_CMD_FFB_RALLY_MAX       63
#define MIE_CMD_READY_WAIT_MS       15000
#define MIE_CMD_READY_POLL_MS       50

static const mie_ffb_profile_t mie_cmd_ffb_ids[] = {
    MIE_FFB_PROFILE_F355,
    MIE_FFB_PROFILE_18WHEELER,
    // MIE_FFB_PROFILE_TOKYO_BUS,
    // MIE_FFB_PROFILE_JAMBO,
    MIE_FFB_PROFILE_RALLY2,
    MIE_FFB_PROFILE_NASCAR,
    MIE_FFB_PROFILE_DAYTONA2
    // MIE_FFB_PROFILE_SCUD,
    // MIE_FFB_PROFILE_DIRT_DEVILS,
    // MIE_FFB_PROFILE_ECA,
    // MIE_FFB_PROFILE_INDY500,
    // MIE_FFB_PROFILE_TOURING_CAR,
    // MIE_FFB_PROFILE_OVER_REV,
    // MIE_FFB_PROFILE_SUPER_GT,
    // MIE_FFB_PROFILE_LE_MANS,
};

static const char *const mie_cmd_ffb_keys[] = {
    "f355",
    "18wheeler",
    // "tokyobus",
    // "jambo",
    "rally2",
    "nascar",
    "daytona2"
    // "scud",
    // "dirtdevils",
    // "eca",
    // "indy500",
    // "touringcar",
    // "overrev",
    // "supergt",
    // "lemans",
};

static const char *const mie_cmd_ffb_names[] = {
    "F355 Challenge (2)",
    "18 Wheeler",
    // "Tokyo Bus",
    // "Jambo Safari",
    "Sega Rally 2",
    "Nascar",
    "Daytona 2"
    // "Scud Race",
    // "Dirt Devils",
    // "ECA",
    // "Indy 500",
    // "Touring Car",
    // "Over Rev",
    // "Super GT",
    // "Le Mans 24",
};

#define MIE_CMD_FFB_PROFILE_COUNT \
    ((uint8_t)(sizeof(mie_cmd_ffb_ids) / sizeof(mie_cmd_ffb_ids[0])))

static const char *const mie_cmd_ffb_speeds[] = {
    "abrupt",
    "light",
    "medium",
    "high"
};

static const char *mie_cmd_port_name(mie_port0_mode_t mode) {
    switch(mode) {
    case MIE_PORT0_JVS:
        return "JVS";
    case MIE_PORT0_MAPLE:
        return "Maple";
    case MIE_PORT0_UNKNOWN:
        return "unknown";
    default:
        return "invalid";
    }
}

static const char *mie_cmd_calib_step(mie_analog_calib_step_t step) {
    switch(step) {
    case MIE_ANALOG_CALIB_WHEEL:
        return "wheel range: turn fully both ways";
    case MIE_ANALOG_CALIB_WHEEL_CENTER:
        return "wheel center: hold centered";
    case MIE_ANALOG_CALIB_ACCEL:
        return "accelerator: release then press fully";
    case MIE_ANALOG_CALIB_BRAKE:
        return "brake: release then press fully";
    default:
        return "idle";
    }
}

static void mie_cmd_hex_dump(const uint8_t *data, size_t size) {
    size_t i;

    for(i = 0; i < size; i++) {
        if(i && !(i & 15)) {
            ds_printf("\n");
        }
        ds_printf("%02x ", data[i]);
    }
    ds_printf("\n");
}

static mie_state_t *mie_cmd_dev_state(void) {
    maple_device_t *dev;

    dev = maple_enum_dev(0, 0);
    if(!dev || !(dev->info.functions & MAPLE_FUNC_MIE)) {
        return NULL;
    }

    return (mie_state_t *)maple_dev_status(dev);
}

static int mie_cmd_check_jvs(void) {
    uint64_t start;
    mie_port0_mode_t mode;

    start = timer_ms_gettime64();
    mode = mie_port0_mode();

    while(mode == MIE_PORT0_UNKNOWN) {
        if((timer_ms_gettime64() - start) >= MIE_CMD_READY_WAIT_MS) {
            break;
        }
        thd_sleep(MIE_CMD_READY_POLL_MS);
        mode = mie_port0_mode();
    }

    if(mode != MIE_PORT0_JVS) {
        ds_printf("DS_ERROR: Port A is not in JVS mode (%s)\n",
                  mie_cmd_port_name(mode));
        return 0;
    }
    return 1;
}

static int mie_cmd_status(int argc, char *argv[]) {
    char id[MIE_ID_SIZE];
    mie_port0_mode_t mode;

    (void)argc;
    (void)argv;

    mode = mie_port0_mode();
    ds_printf("DS_INFO: Port A mode: %s\n", mie_cmd_port_name(mode));

    if(mode != MIE_PORT0_JVS) {
        return CMD_OK;
    }

    if(mie_get_id(id)) {
        ds_printf("DS_INFO: Board ID: %s\n", id);
    }
    else {
        ds_printf("DS_INFO: Board ID: unavailable\n");
    }

    ds_printf("DS_INFO: Outputs: 0x%08lx\n",
              (unsigned long)mie_jvs_get_outputs());

    if(mie_analog_calib_active()) {
        ds_printf("DS_INFO: Calibration: active (%s)\n",
                  mie_cmd_calib_step(mie_analog_calib_current()));
    }
    else if(mie_analog_calib_valid()) {
        ds_printf("DS_INFO: Calibration: valid\n");
    }
    else {
        ds_printf("DS_INFO: Calibration: not set\n");
    }

    return CMD_OK;
}

static void mie_cmd_print_inputs(const mie_state_t *st) {
    ds_printf("DS_INFO: Mapped controller:\n");
    ds_printf("DS_INFO: buttons=0x%08lx joyx=%d ltrig=%d rtrig=%d\n",
              (unsigned long)st->cont.buttons,
              st->cont.joyx, st->cont.ltrig, st->cont.rtrig);
    ds_printf("DS_INFO: JVS sys=0x%02x p1=0x%04x p2=0x%04x\n",
              st->jvs.system.raw, st->jvs.p1.raw, st->jvs.p2.raw);
    ds_printf("DS_INFO: panel dip=0x%x psw=%d%d\n",
              st->jvs.panel.dip.raw,
              st->jvs.panel.psw.test, st->jvs.panel.psw.service);
    ds_printf("DS_INFO: coin0=%u coin1=%u pulse=0x%02x\n",
              st->jvs.coin[0].count, st->jvs.coin[1].count, st->jvs.coin_pulse);
    ds_printf("DS_INFO: wheel=0x%04x accel=0x%04x brake=0x%04x\n",
              st->jvs.wheel, st->jvs.accel, st->jvs.brake);
    if(mie_analog_calib_valid()) {
        ds_printf("DS_INFO: norm wheel=%d accel=%d brake=%d\n",
                  mie_analog_norm_wheel(st->jvs.wheel),
                  mie_analog_norm_accel(st->jvs.accel),
                  mie_analog_norm_brake(st->jvs.brake));
    }
}

static int mie_cmd_input(int argc, char *argv[]) {
    mie_state_t *st;

    (void)argc;
    (void)argv;

    if(!mie_cmd_check_jvs()) {
        return CMD_ERROR;
    }

    st = mie_cmd_dev_state();
    if(!st) {
        ds_printf("DS_ERROR: MIE device not found\n");
        return CMD_ERROR;
    }

    mie_cmd_print_inputs(st);
    return CMD_OK;
}

static int mie_cmd_wait_outputs(uint32_t mask) {
    uint64_t start;

    start = timer_ms_gettime64();

    while(!mie_jvs_set_outputs(mask, true)) {
        if(mie_port0_mode() != MIE_PORT0_JVS) {
            return 0;
        }
        if((timer_ms_gettime64() - start) >= MIE_CMD_READY_WAIT_MS) {
            return 0;
        }
        thd_sleep(MIE_CMD_READY_POLL_MS);
    }

    return 1;
}

static int mie_cmd_wait_output(uint8_t idx, int on) {
    uint64_t start;

    start = timer_ms_gettime64();

    while(!mie_jvs_set_output(idx, on, true)) {
        if(mie_port0_mode() != MIE_PORT0_JVS) {
            return 0;
        }
        if((timer_ms_gettime64() - start) >= MIE_CMD_READY_WAIT_MS) {
            return 0;
        }
        thd_sleep(MIE_CMD_READY_POLL_MS);
    }

    return 1;
}

static int mie_cmd_output(int argc, char *argv[]) {
    uint32_t mask;
    int idx;

    if(!mie_cmd_check_jvs()) {
        return CMD_ERROR;
    }

    if(argc < 3) {
        ds_printf("DS_INFO: Outputs: 0x%08lx\n",
                  (unsigned long)mie_jvs_get_outputs());
        return CMD_OK;
    }

    if(!strcmp(argv[2], "set") && argc > 3) {
        mask = (uint32_t)strtoul(argv[3], NULL, 0);
        if(!mie_cmd_wait_outputs(mask)) {
            ds_printf("DS_ERROR: Failed to set outputs\n");
            return CMD_ERROR;
        }
        ds_printf("DS_OK: Outputs set to 0x%08lx\n",
                  (unsigned long)mie_jvs_get_outputs());
        return CMD_OK;
    }

    if(!strcmp(argv[2], "clear")) {
        if(!mie_cmd_wait_outputs(0)) {
            ds_printf("DS_ERROR: Failed to clear outputs\n");
            return CMD_ERROR;
        }
        ds_printf("DS_OK: Outputs cleared\n");
        return CMD_OK;
    }

    if(!strcmp(argv[2], "on") && argc > 3) {
        idx = atoi(argv[3]);
        if(idx < 0 || idx >= MIE_JVS_OUTPUT_COUNT) {
            ds_printf("DS_ERROR: Failed to turn output %d on\n", idx);
            return CMD_ERROR;
        }
        if(!mie_cmd_wait_output((uint8_t)idx, 1)) {
            ds_printf("DS_ERROR: Failed to turn output %d on\n", idx);
            return CMD_ERROR;
        }
        ds_printf("DS_OK: Output %d on (0x%08lx)\n", idx,
                  (unsigned long)mie_jvs_get_outputs());
        return CMD_OK;
    }

    if(!strcmp(argv[2], "off") && argc > 3) {
        idx = atoi(argv[3]);
        if(idx < 0 || idx >= MIE_JVS_OUTPUT_COUNT) {
            ds_printf("DS_ERROR: Failed to turn output %d off\n", idx);
            return CMD_ERROR;
        }
        if(!mie_cmd_wait_output((uint8_t)idx, 0)) {
            ds_printf("DS_ERROR: Failed to turn output %d off\n", idx);
            return CMD_ERROR;
        }
        ds_printf("DS_OK: Output %d off (0x%08lx)\n", idx,
                  (unsigned long)mie_jvs_get_outputs());
        return CMD_OK;
    }

    ds_printf("DS_ERROR: Unknown output action '%s'\n", argv[2]);
    return CMD_ERROR;
}

static void mie_cmd_print_calib(const mie_analog_calib_t *c) {
    ds_printf("DS_INFO: wheel min=0x%04x center=0x%04x max=0x%04x\n",
              c->wheel.min, c->wheel.center, c->wheel.max);
    ds_printf("DS_INFO: accel min=0x%04x max=0x%04x\n",
              c->accel.min, c->accel.max);
    ds_printf("DS_INFO: brake min=0x%04x max=0x%04x\n",
              c->brake.min, c->brake.max);
}

static int mie_cmd_calib(int argc, char *argv[]) {
    const mie_analog_calib_t *calib;
    const mie_state_t *st;
    Settings_t *settings;

    if(!mie_cmd_check_jvs()) {
        return CMD_ERROR;
    }

    if(argc < 3) {
        ds_printf("Usage: mie calib start|cancel|capture|status|reset|show|load\n");
        return CMD_NO_ARG;
    }

    if(!strcmp(argv[2], "start")) {
        mie_analog_calib_start();
        ds_printf("DS_OK: Calibration started\n");
        ds_printf("DS_INFO: %s\n", mie_cmd_calib_step(mie_analog_calib_current()));
        ds_printf("DS_INFO: Run 'mie calib capture' to confirm step\n");
        return CMD_OK;
    }

    if(!strcmp(argv[2], "cancel")) {
        mie_analog_calib_cancel();
        ds_printf("DS_OK: Calibration cancelled\n");
        return CMD_OK;
    }

    if(!strcmp(argv[2], "reset")) {
        mie_analog_calib_reset();
        settings = GetSettings();
        memset(&settings->analog, 0, sizeof(settings->analog));
        if(!SaveSettings()) {
            ds_printf("DS_ERROR: Failed to save settings\n");
            return CMD_ERROR;
        }
        ds_printf("DS_OK: Calibration reset\n");
        return CMD_OK;
    }

    if(!strcmp(argv[2], "load")) {
        settings = GetSettings();
        mie_analog_calib_set(&settings->analog);
        if(!mie_analog_calib_valid()) {
            ds_printf("DS_INFO: No valid calibration in settings\n");
            return CMD_OK;
        }
        ds_printf("DS_OK: Calibration loaded from settings\n");
        mie_cmd_print_calib(mie_analog_calib_get());
        return CMD_OK;
    }

    if(!strcmp(argv[2], "show")) {
        if(!mie_analog_calib_valid()) {
            ds_printf("DS_INFO: No valid calibration\n");
            return CMD_OK;
        }
        mie_cmd_print_calib(mie_analog_calib_get());
        return CMD_OK;
    }

    if(!strcmp(argv[2], "status")) {
        if(mie_analog_calib_active()) {
            st = mie_cmd_dev_state();
            ds_printf("DS_INFO: Step: %s\n",
                      mie_cmd_calib_step(mie_analog_calib_current()));
            ds_printf("DS_INFO: Run 'mie calib capture' to confirm step\n");
            if(st) {
                ds_printf("DS_INFO: raw wheel=0x%04x accel=0x%04x brake=0x%04x\n",
                          st->jvs.wheel, st->jvs.accel, st->jvs.brake);
            }
        }
        else if(mie_analog_calib_valid()) {
            ds_printf("DS_INFO: Calibration valid\n");
            mie_cmd_print_calib(mie_analog_calib_get());
        }
        else {
            ds_printf("DS_INFO: Not calibrated\n");
        }
        return CMD_OK;
    }

    if(!strcmp(argv[2], "capture")) {
        if(!mie_analog_calib_active()) {
            ds_printf("DS_ERROR: No calibration session active\n");
            return CMD_ERROR;
        }

        if(mie_analog_calib_capture()) {
            if(mie_analog_calib_valid()) {
                settings = GetSettings();
                calib = mie_analog_calib_get();
                settings->analog = *calib;
                if(!SaveSettings()) {
                    ds_printf("DS_ERROR: Failed to save settings\n");
                    return CMD_ERROR;
                }
                ds_printf("DS_OK: Calibration saved\n");
                mie_cmd_print_calib(calib);
            }
            else {
                ds_printf("DS_ERROR: Calibration invalid\n");
                return CMD_ERROR;
            }
        }
        else {
            ds_printf("DS_OK: Step captured\n");
            ds_printf("DS_INFO: %s\n", mie_cmd_calib_step(mie_analog_calib_current()));
            ds_printf("DS_INFO: Run 'mie calib capture' to confirm step\n");
        }
        return CMD_OK;
    }

    ds_printf("DS_ERROR: Unknown calib action '%s'\n", argv[2]);
    return CMD_ERROR;
}

static int mie_cmd_eeprom(int argc, char *argv[]) {
    uint8_t buf[MIE_EEPROM_SIZE];
    char path[NAME_MAX];
    file_t fd;
    ssize_t n;
    int fix_crc = 0;
    int i;

    if(!mie_cmd_check_jvs()) {
        return CMD_ERROR;
    }

    if(argc < 3) {
        ds_printf("Usage: mie eeprom read [file]|write <file> [--fix-crc]|crc\n");
        return CMD_NO_ARG;
    }

    if(!strcmp(argv[2], "read")) {
        if(!mie_get_eeprom(buf)) {
            ds_printf("DS_ERROR: EEPROM read failed\n");
            return CMD_ERROR;
        }

        if(argc > 3) {
            fs_normalize_path(argv[3], path);
            fd = fs_open(path, O_WRONLY | O_CREAT | O_TRUNC);
            if(fd == FILEHND_INVALID) {
                ds_printf("DS_ERROR: Can't create %s\n", path);
                return CMD_ERROR;
            }
            n = fs_write(fd, buf, MIE_EEPROM_SIZE);
            fs_close(fd);
            if(n != MIE_EEPROM_SIZE) {
                ds_printf("DS_ERROR: Write failed\n");
                return CMD_ERROR;
            }
            ds_printf("DS_OK: EEPROM saved to %s\n", path);
        }
        else {
            ds_printf("DS_INFO: EEPROM (%d bytes):\n", MIE_EEPROM_SIZE);
            mie_cmd_hex_dump(buf, MIE_EEPROM_SIZE);
        }
        return CMD_OK;
    }

    if(!strcmp(argv[2], "write") && argc > 3) {
        for(i = 4; i < argc; i++) {
            if(!strcmp(argv[i], "--fix-crc")) {
                fix_crc = 1;
            }
        }

        fs_normalize_path(argv[3], path);
        fd = fs_open(path, O_RDONLY);
        if(fd == FILEHND_INVALID) {
            ds_printf("DS_ERROR: Can't open %s\n", path);
            return CMD_ERROR;
        }

        if((size_t)fs_total(fd) != MIE_EEPROM_SIZE) {
            fs_close(fd);
            ds_printf("DS_ERROR: File must be %d bytes\n", MIE_EEPROM_SIZE);
            return CMD_ERROR;
        }

        n = fs_read(fd, buf, MIE_EEPROM_SIZE);
        fs_close(fd);
        if(n != MIE_EEPROM_SIZE) {
            ds_printf("DS_ERROR: Read failed\n");
            return CMD_ERROR;
        }

        if(fix_crc) {
            mie_eeprom_fix_crc(buf);
        }

        if(!mie_set_eeprom(buf)) {
            ds_printf("DS_ERROR: EEPROM write failed\n");
            return CMD_ERROR;
        }

        ds_printf("DS_OK: EEPROM written from %s\n", path);
        return CMD_OK;
    }

    if(!strcmp(argv[2], "crc")) {
        if(!mie_get_eeprom(buf)) {
            ds_printf("DS_ERROR: EEPROM read failed\n");
            return CMD_ERROR;
        }
        ds_printf("DS_INFO: EEPROM CRC16: 0x%04x\n",
                  mie_eeprom_crc16(buf, MIE_EEPROM_SIZE));
        return CMD_OK;
    }

    ds_printf("DS_ERROR: Unknown eeprom action '%s'\n", argv[2]);
    return CMD_ERROR;
}

static int mie_cmd_fw(int argc, char *argv[]) {
    char path[NAME_MAX];

    if(argc < 4 || strcmp(argv[2], "load")) {
        ds_printf("Usage: mie fw load <file>\n");
        return CMD_NO_ARG;
    }

    fs_normalize_path(argv[3], path);
    ds_printf("DS_PROCESS: Loading MIE firmware from %s...\n", path);

    if(!mie_init_fw(path)) {
        ds_printf("DS_ERROR: Firmware load failed\n");
        return CMD_ERROR;
    }

    ds_printf("DS_OK: Firmware loaded, port mode: %s\n",
              mie_cmd_port_name(mie_port0_mode()));
    return CMD_OK;
}

static int mie_cmd_coin(int argc, char *argv[]) {
    mie_jvs_coin_slot_t slots[MIE_JVS_COIN_SLOTS];
    const mie_state_t *st;
    int slot, amount;
    int i;

    if(!mie_cmd_check_jvs()) {
        return CMD_ERROR;
    }

    if(argc < 3) {
        ds_printf("Usage: mie coin show|read|add <slot> <amount>|dec <slot> <amount>\n");
        return CMD_NO_ARG;
    }

    if(!strcmp(argv[2], "show")) {
        st = mie_cmd_dev_state();
        for(i = 0; i < MIE_JVS_COIN_SLOTS; i++) {
            ds_printf("DS_INFO: slot %d count=%u meter=%u\n",
                      i,
                      st ? st->jvs.coin[i].count : 0,
                      mie_get_coin_meter((uint8_t)i));
        }
        return CMD_OK;
    }

    if(!strcmp(argv[2], "read")) {
        if(!mie_read_coin_input(slots, MIE_JVS_COIN_SLOTS)) {
            ds_printf("DS_ERROR: Coin read failed\n");
            return CMD_ERROR;
        }
        for(i = 0; i < MIE_JVS_COIN_SLOTS; i++) {
            ds_printf("DS_INFO: slot %d raw=0x%04x count=%u busy=0x%04x\n",
                      i, slots[i].raw, slots[i].count,
                      (unsigned)(slots[i].raw & MIE_JVS_COIN_BUSY));
        }
        return CMD_OK;
    }

    if((!strcmp(argv[2], "add") || !strcmp(argv[2], "dec")) && argc > 4) {
        slot = atoi(argv[3]);
        amount = atoi(argv[4]);
        if(slot < 0 || slot >= MIE_JVS_COIN_SLOTS || amount <= 0) {
            ds_printf("DS_ERROR: Invalid slot or amount\n");
            return CMD_ERROR;
        }

        if(!strcmp(argv[2], "add")) {
            if(!mie_coin_add((uint8_t)slot, (uint16_t)amount, true)) {
                ds_printf("DS_ERROR: Coin add failed\n");
                return CMD_ERROR;
            }
            ds_printf("DS_OK: Added %d credits to slot %d\n", amount, slot);
        }
        else {
            if(!mie_coin_decrease((uint8_t)slot, (uint16_t)amount, true)) {
                ds_printf("DS_ERROR: Coin decrease failed\n");
                return CMD_ERROR;
            }
            ds_printf("DS_OK: Removed %d credits from slot %d\n", amount, slot);
        }
        return CMD_OK;
    }

    ds_printf("DS_ERROR: Unknown coin action '%s'\n", argv[2]);
    return CMD_ERROR;
}

static int mie_cmd_dip(int argc, char *argv[]) {
    const mie_state_t *st;

    (void)argc;
    (void)argv;

    if(!mie_cmd_check_jvs()) {
        return CMD_ERROR;
    }

    st = mie_cmd_dev_state();
    if(!st) {
        ds_printf("DS_ERROR: MIE device not found\n");
        return CMD_ERROR;
    }

    ds_printf("DS_INFO: DIP raw=0x%02x sw1=%u sw2=%u sw3=%u sw4=%u\n",
              st->jvs.panel.dip.raw,
              st->jvs.panel.dip.sw1, st->jvs.panel.dip.sw2,
              st->jvs.panel.dip.sw3, st->jvs.panel.dip.sw4);
    ds_printf("DS_INFO: coin0=%u coin1=%u\n",
              st->jvs.coin[0].count, st->jvs.coin[1].count);
    return CMD_OK;
}

static int mie_cmd_ffb_parse(const char *text, long min, long max, long *out) {
    char *end;
    long value;

    value = strtol(text, &end, 0);
    if(end == text || *end != '\0' || value < min || value > max) {
        return 0;
    }
    *out = value;
    return 1;
}

static int mie_cmd_ffb_profile_index(mie_ffb_profile_t profile) {
    uint8_t i;

    for(i = 0; i < MIE_CMD_FFB_PROFILE_COUNT; i++) {
        if(mie_cmd_ffb_ids[i] == profile) {
            return i;
        }
    }
    return -1;
}

static const char *mie_cmd_ffb_profile_name(mie_ffb_profile_t profile) {
    int index;

    index = mie_cmd_ffb_profile_index(profile);
    if(index < 0) {
        return "unknown";
    }
    return mie_cmd_ffb_names[index];
}

static int mie_cmd_ffb_profile_from_name(const char *text, mie_ffb_profile_t *profile) {
    uint8_t i;
    long index;

    for(i = 0; i < MIE_CMD_FFB_PROFILE_COUNT; i++) {
        if(!strcasecmp(text, mie_cmd_ffb_keys[i])
                || !strcasecmp(text, mie_cmd_ffb_names[i])) {
            *profile = mie_cmd_ffb_ids[i];
            return 1;
        }
    }

    if(!mie_cmd_ffb_parse(text, 0, MIE_CMD_FFB_PROFILE_COUNT - 1, &index)) {
        return 0;
    }
    *profile = mie_cmd_ffb_ids[index];
    return 1;
}

static const char *mie_cmd_ffb_speed_name(uint8_t speed) {
    if(speed > MIE_CMD_FFB_SPEED_MAX) {
        return "unknown";
    }
    return mie_cmd_ffb_speeds[speed];
}

static int mie_cmd_ffb_speed_from_name(const char *text, mie_ffb_spring_t *speed) {
    uint8_t i;
    long value;

    for(i = 0; i <= MIE_CMD_FFB_SPEED_MAX; i++) {
        if(!strcasecmp(text, mie_cmd_ffb_speeds[i])) {
            *speed = (mie_ffb_spring_t)i;
            return 1;
        }
    }

    if(!mie_cmd_ffb_parse(text, 0, MIE_CMD_FFB_SPEED_MAX, &value)) {
        return 0;
    }
    *speed = (mie_ffb_spring_t)value;
    return 1;
}

static int mie_cmd_ffb_is_rally(mie_ffb_profile_t profile) {
    return profile == MIE_FFB_PROFILE_RALLY2
        || profile == MIE_FFB_PROFILE_NASCAR;
}

static void mie_cmd_ffb_print_profiles(void) {
    uint8_t i;

    ds_printf("DS_INFO: Profiles:");
    for(i = 0; i < MIE_CMD_FFB_PROFILE_COUNT; i++) {
        ds_printf(" %s", mie_cmd_ffb_keys[i]);
    }
    ds_printf("\n");
}

static int mie_cmd_ffb_status(void) {
    const mie_ffb_fx_t *fx;
    uint8_t reply;

    fx = mie_ffb_fx();
    reply = mie_ffb_reply();

    ds_printf("DS_INFO: Profile: %s\n", mie_cmd_ffb_profile_name(fx->profile));
    ds_printf("DS_INFO: Active: %s board: %s test: %s\n",
              fx->active ? "yes" : "no",
              fx->board_present ? "yes" : "no",
              fx->test_mode ? "yes" : "no");
    ds_printf("DS_INFO: Power: %u spring: %u/%s damper: 0x%02x\n",
              fx->power_pct, fx->spring_gain,
              mie_cmd_ffb_speed_name(fx->spring_speed), fx->damper);
    ds_printf("DS_INFO: Rumble: %u torque: %d cmd: 0x%02x reply: 0x%02x\n",
              fx->rumble, fx->torque, fx->cmd, reply);
    return CMD_OK;
}

static int mie_cmd_ffb_apply_start_fx(const mie_ffb_fx_t *fx) {
    uint8_t gain;
    mie_ffb_spring_t speed;

    if(mie_cmd_ffb_is_rally(fx->profile)) {
        return 1;
    }

    gain = fx->spring_gain;
    speed = (mie_ffb_spring_t)fx->spring_speed;
    if(gain == 0) {
        gain = MIE_CMD_FFB_GAIN_DEFAULT;
        speed = MIE_FFB_SPRING_MEDIUM;
    }
    if(!mie_ffb_set_spring(gain, speed)) {
        ds_printf("DS_ERROR: Spring write failed\n");
        return 0;
    }

    if(fx->profile == MIE_FFB_PROFILE_DAYTONA2) {
        return 1;
    }
    if(!mie_ffb_set_damper(fx->damper)) {
        ds_printf("DS_ERROR: Damper write failed\n");
        return 0;
    }
    return 1;
}

static int mie_cmd_ffb(int argc, char *argv[]) {
    const mie_ffb_fx_t *fx;
    mie_ffb_profile_t profile;
    mie_ffb_spring_t speed;
    uint8_t reply;
    long value;
    int drive_max;

    if(!mie_cmd_check_jvs()) {
        return CMD_ERROR;
    }

    if(argc < 3 || !strcmp(argv[2], "status")) {
        return mie_cmd_ffb_status();
    }

    fx = mie_ffb_fx();

    if(!strcmp(argv[2], "profile")) {
        if(argc < 4) {
            ds_printf("DS_INFO: Profile: %s\n",
                      mie_cmd_ffb_profile_name(fx->profile));
            mie_cmd_ffb_print_profiles();
            return CMD_OK;
        }
        if(!mie_cmd_ffb_profile_from_name(argv[3], &profile)) {
            ds_printf("DS_ERROR: Unknown profile '%s'\n", argv[3]);
            mie_cmd_ffb_print_profiles();
            return CMD_ERROR;
        }
        if(fx->active && !mie_ffb_stop()) {
            ds_printf("DS_ERROR: Failed to stop FFB\n");
            return CMD_ERROR;
        }
        if(!mie_ffb_set_profile(profile)) {
            ds_printf("DS_ERROR: Profile rejected\n");
            return CMD_ERROR;
        }
        ds_printf("DS_OK: Profile set to %s\n",
                  mie_cmd_ffb_profile_name(profile));
        ds_printf("DS_INFO: Run 'mie ffb start' to initialize the board\n");
        return CMD_OK;
    }

    if(!strcmp(argv[2], "start")) {
        value = MIE_CMD_FFB_POWER_DEFAULT;
        if(argc > 3 && !mie_cmd_ffb_parse(argv[3], 0, MIE_CMD_FFB_POWER_MAX, &value)) {
            ds_printf("DS_ERROR: Power must be 0..%d\n", MIE_CMD_FFB_POWER_MAX);
            return CMD_ERROR;
        }
        if(!mie_ffb_start((uint8_t)value)) {
            reply = mie_ffb_reply();
            ds_printf("DS_ERROR: FFB start failed, reply 0x%02x\n", reply);
            return CMD_ERROR;
        }
        fx = mie_ffb_fx();
        if(!mie_cmd_ffb_apply_start_fx(fx)) {
            return CMD_ERROR;
        }
        ds_printf("DS_OK: FFB started\n");
        return mie_cmd_ffb_status();
    }

    if(!strcmp(argv[2], "stop")) {
        if(!mie_ffb_stop()) {
            ds_printf("DS_ERROR: FFB stop failed\n");
            return CMD_ERROR;
        }
        ds_printf("DS_OK: FFB stopped\n");
        return CMD_OK;
    }

    if(!strcmp(argv[2], "enable")) {
        if(argc < 4) {
            ds_printf("Usage: mie ffb enable on|off\n");
            return CMD_NO_ARG;
        }
        if(!strcmp(argv[3], "on") || !strcmp(argv[3], "1")) {
            if(!mie_ffb_enable(true)) {
                ds_printf("DS_ERROR: FFB enable failed\n");
                return CMD_ERROR;
            }
            ds_printf("DS_OK: FFB enabled\n");
            return CMD_OK;
        }
        if(!strcmp(argv[3], "off") || !strcmp(argv[3], "0")) {
            if(!mie_ffb_enable(false)) {
                ds_printf("DS_ERROR: FFB disable failed\n");
                return CMD_ERROR;
            }
            ds_printf("DS_OK: FFB disabled\n");
            return CMD_OK;
        }
        ds_printf("DS_ERROR: Use on or off\n");
        return CMD_ERROR;
    }

    if(!strcmp(argv[2], "power")) {
        if(argc < 4) {
            ds_printf("Usage: mie ffb power <0-%d>\n", MIE_CMD_FFB_POWER_MAX);
            return CMD_NO_ARG;
        }
        if(!mie_cmd_ffb_parse(argv[3], 0, MIE_CMD_FFB_POWER_MAX, &value)) {
            ds_printf("DS_ERROR: Power must be 0..%d\n", MIE_CMD_FFB_POWER_MAX);
            return CMD_ERROR;
        }
        if(!mie_ffb_set_power((uint8_t)value)) {
            ds_printf("DS_ERROR: Power write failed\n");
            return CMD_ERROR;
        }
        ds_printf("DS_OK: Power set to %u\n", mie_ffb_fx()->power_pct);
        return CMD_OK;
    }

    if(!strcmp(argv[2], "spring")) {
        if(argc < 4) {
            ds_printf("Usage: mie ffb spring <0-%d> [abrupt|light|medium|high]\n",
                      MIE_CMD_FFB_GAIN_MAX);
            return CMD_NO_ARG;
        }
        if(mie_cmd_ffb_is_rally(fx->profile)) {
            ds_printf("DS_ERROR: Spring is not available for this profile\n");
            return CMD_ERROR;
        }
        if(!mie_cmd_ffb_parse(argv[3], 0, MIE_CMD_FFB_GAIN_MAX, &value)) {
            ds_printf("DS_ERROR: Spring gain must be 0..%d\n", MIE_CMD_FFB_GAIN_MAX);
            return CMD_ERROR;
        }
        speed = (mie_ffb_spring_t)fx->spring_speed;
        if(argc > 4 && !mie_cmd_ffb_speed_from_name(argv[4], &speed)) {
            ds_printf("DS_ERROR: Spring speed must be abrupt, light, medium or high\n");
            return CMD_ERROR;
        }
        if(!mie_ffb_set_spring((uint8_t)value, speed)) {
            ds_printf("DS_ERROR: Spring write failed\n");
            return CMD_ERROR;
        }
        fx = mie_ffb_fx();
        ds_printf("DS_OK: Spring set to %u/%s\n",
                  fx->spring_gain, mie_cmd_ffb_speed_name(fx->spring_speed));
        return CMD_OK;
    }

    if(!strcmp(argv[2], "damper")) {
        if(argc < 4) {
            ds_printf("Usage: mie ffb damper <value> (0x%02x is off)\n",
                      MIE_CMD_FFB_DAMPER_OFF);
            return CMD_NO_ARG;
        }
        if(mie_cmd_ffb_is_rally(fx->profile)
                || fx->profile == MIE_FFB_PROFILE_DAYTONA2) {
            ds_printf("DS_ERROR: Damper is not available for this profile\n");
            return CMD_ERROR;
        }
        if(!mie_cmd_ffb_parse(argv[3], 0, MIE_CMD_FFB_BYTE_MAX, &value)) {
            ds_printf("DS_ERROR: Damper must be 0..%d or 0x00..0x%02x\n",
                      MIE_CMD_FFB_BYTE_MAX, MIE_CMD_FFB_BYTE_MAX);
            return CMD_ERROR;
        }
        if(!mie_ffb_set_damper((uint8_t)value)) {
            ds_printf("DS_ERROR: Damper write failed\n");
            return CMD_ERROR;
        }
        ds_printf("DS_OK: Damper set to 0x%02x\n", mie_ffb_fx()->damper);
        return CMD_OK;
    }

    if(!strcmp(argv[2], "rumble")) {
        if(argc < 4) {
            ds_printf("Usage: mie ffb rumble <0-%d>\n", MIE_CMD_FFB_RUMBLE_MAX);
            return CMD_NO_ARG;
        }
        if(mie_cmd_ffb_is_rally(fx->profile)) {
            ds_printf("DS_ERROR: Rumble is not available for this profile\n");
            return CMD_ERROR;
        }
        if(!mie_cmd_ffb_parse(argv[3], 0, MIE_CMD_FFB_RUMBLE_MAX, &value)) {
            ds_printf("DS_ERROR: Rumble must be 0..%d\n", MIE_CMD_FFB_RUMBLE_MAX);
            return CMD_ERROR;
        }
        if(!mie_ffb_set_rumble((uint8_t)value)) {
            ds_printf("DS_ERROR: Rumble write failed\n");
            return CMD_ERROR;
        }
        ds_printf("DS_OK: Rumble set to %u\n", mie_ffb_fx()->rumble);
        return CMD_OK;
    }

    if(!strcmp(argv[2], "torque")) {
        if(argc < 4) {
            ds_printf("Usage: mie ffb torque <-%d..%d>\n",
                      MIE_CMD_FFB_TORQUE_MAX, MIE_CMD_FFB_TORQUE_MAX);
            return CMD_NO_ARG;
        }
        if(!mie_cmd_ffb_parse(argv[3], -MIE_CMD_FFB_TORQUE_MAX,
                MIE_CMD_FFB_TORQUE_MAX, &value)) {
            ds_printf("DS_ERROR: Torque must be -%d..%d\n",
                      MIE_CMD_FFB_TORQUE_MAX, MIE_CMD_FFB_TORQUE_MAX);
            return CMD_ERROR;
        }
        if(!mie_ffb_set_torque((int8_t)value)) {
            ds_printf("DS_ERROR: Torque write failed\n");
            return CMD_ERROR;
        }
        ds_printf("DS_OK: Torque set to %d\n", mie_ffb_fx()->torque);
        return CMD_OK;
    }

    if(!strcmp(argv[2], "drive")) {
        if(argc < 4) {
            ds_printf("Usage: mie ffb drive <steps>\n");
            return CMD_NO_ARG;
        }
        drive_max = mie_cmd_ffb_is_rally(fx->profile)
            ? MIE_CMD_FFB_RALLY_MAX : MIE_CMD_FFB_DRIVE_MAX;
        if(!mie_cmd_ffb_parse(argv[3], -drive_max, drive_max, &value)) {
            ds_printf("DS_ERROR: Drive must be -%d..%d\n", drive_max, drive_max);
            return CMD_ERROR;
        }
        if(!mie_ffb_drive((int8_t)value)) {
            ds_printf("DS_ERROR: Drive write failed\n");
            return CMD_ERROR;
        }
        ds_printf("DS_OK: Drive set to %ld\n", value);
        return CMD_OK;
    }

    if(!strcmp(argv[2], "cmd")) {
        if(argc < 4) {
            ds_printf("Usage: mie ffb cmd <byte>\n");
            return CMD_NO_ARG;
        }
        if(!mie_cmd_ffb_parse(argv[3], 0, MIE_CMD_FFB_BYTE_MAX, &value)) {
            ds_printf("DS_ERROR: Command must be 0..%d or 0x00..0x%02x\n",
                      MIE_CMD_FFB_BYTE_MAX, MIE_CMD_FFB_BYTE_MAX);
            return CMD_ERROR;
        }
        if(!mie_ffb_command((uint8_t)value)) {
            ds_printf("DS_ERROR: Command write failed\n");
            return CMD_ERROR;
        }
        reply = mie_ffb_reply();
        ds_printf("DS_OK: Command 0x%02x sent, reply 0x%02x\n",
                  (unsigned)value, reply);
        return CMD_OK;
    }

    if(!strcmp(argv[2], "reply")) {
        reply = mie_ffb_reply();
        ds_printf("DS_INFO: Reply: 0x%02x\n", reply);
        return CMD_OK;
    }

    ds_printf("DS_ERROR: Unknown ffb action '%s'\n", argv[2]);
    ds_printf("Usage: mie ffb status|profile [name]|start [pct]|stop|enable on|off|"
              "power <pct>|spring <gain> [speed]|damper <val>|rumble <lvl>|"
              "torque <n>|drive <n>|cmd <byte>|reply\n");
    return CMD_ERROR;
}

int main(int argc, char *argv[]) {

    if(argc < 2) {
        ds_printf("Usage: mie command [args...]\n\n"
                  "Commands:\n"
                  " status                     Port mode, board ID, outputs, calibration\n"
                  " input                      JVS inputs snapshot\n"
                  " output [set <mask>|on <n>|off <n>|clear]\n"
                  " calib start|cancel|capture|status|reset|show|load\n"
                  " eeprom read [file]|write <file> [--fix-crc]|crc\n"
                  " fw load <file>             Upload Z80 firmware\n"
                  " coin show|read|add <slot> <n>|dec <slot> <n>\n"
                  " dip                        DIP switches and coin counts\n"
                  " ffb status|profile [name]|start [pct]|stop|enable on|off\n"
                  "     power|spring|damper|rumble|torque|drive|cmd|reply\n");
        return CMD_NO_ARG;
    }

    if(!strcmp(argv[1], "status")) {
        return mie_cmd_status(argc, argv);
    }

    if(!strcmp(argv[1], "input")) {
        return mie_cmd_input(argc, argv);
    }

    if(!strcmp(argv[1], "output")) {
        return mie_cmd_output(argc, argv);
    }

    if(!strcmp(argv[1], "calib")) {
        return mie_cmd_calib(argc, argv);
    }

    if(!strcmp(argv[1], "eeprom")) {
        return mie_cmd_eeprom(argc, argv);
    }

    if(!strcmp(argv[1], "fw")) {
        return mie_cmd_fw(argc, argv);
    }

    if(!strcmp(argv[1], "coin")) {
        return mie_cmd_coin(argc, argv);
    }

    if(!strcmp(argv[1], "dip")) {
        return mie_cmd_dip(argc, argv);
    }

    if(!strcmp(argv[1], "ffb")) {
        return mie_cmd_ffb(argc, argv);
    }

    ds_printf("DS_ERROR: Unknown mie command '%s'\n", argv[1]);
    return CMD_ERROR;
}
