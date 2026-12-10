#
# DreamShell MIE firmware
# Build the Z80 image
# (c)2026 SWAT <http://www.dc-swat.ru>
#

include ../../sdk/Makefile.cfg

SDCC ?= sdcc
SDAS ?= sdasz80

BUILD := build
IMAGE := $(BUILD)/mie_z80.bin
INSTALL_DIRS := $(DS_RES) $(DS_BUILD)

MIE_SERIAL ?= 0
MIE_JVS_EXTRA ?= 1

CFLAGS := -mz80 --std-sdcc11 -c --opt-code-size --fomit-frame-pointer -Iinclude \
		-I../../include
ifneq ($(MIE_SERIAL),0)
CFLAGS += -DMIE_SERIAL
endif
ifneq ($(MIE_JVS_EXTRA),0)
CFLAGS += -DMIE_JVS_EXTRA
endif

CSRCS := main.c maple.c cmd.c eeprom.c jvs.c jvs_map.c gpio.c serial.c pad.c util.c
ASMS := crt0.s abs.s

CRELS := $(addprefix $(BUILD)/,$(CSRCS:.c=.rel))
ARELS := $(addprefix $(BUILD)/,$(ASMS:.s=.rel))

.PHONY: all install clean

all: $(IMAGE)

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/layout.mk: include/layout.h packbin.py | $(BUILD)
	$(PYTHON) packbin.py --make include/layout.h > $@

-include $(BUILD)/layout.mk
LDFLAGS := -mz80 --no-std-crt0 --nostdlib --code-loc $(MIE_CODE_BASE) \
		--data-loc $(MIE_DATA_BASE) -Wl-b_VECTORS=$(MIE_VECTORS)

$(BUILD)/%.rel: src/%.c | $(BUILD)
	$(SDCC) $(CFLAGS) -o $@ $<

$(BUILD)/layout.inc: include/layout.h packbin.py | $(BUILD)
	$(PYTHON) packbin.py --asm include/layout.h $@

$(BUILD)/%.rel: src/%.s $(BUILD)/layout.inc | $(BUILD)
	$(SDAS) -plosgff -I$(BUILD) -o $@ $<

$(BUILD)/mie.ihx: $(ARELS) $(CRELS) $(BUILD)/layout.mk
	$(SDCC) $(LDFLAGS) -o $@ $(BUILD)/crt0.rel $(filter-out $(BUILD)/crt0.rel,$(ARELS) $(CRELS))

$(IMAGE): $(BUILD)/mie.ihx packbin.py
	$(PYTHON) packbin.py $(BUILD)/mie.ihx $(IMAGE)

install: $(IMAGE)
	for dir in $(INSTALL_DIRS); do cp $(IMAGE) $$dir/firmware/; done

clean:
	rm -rf $(BUILD)
