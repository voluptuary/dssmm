# Original project: GBAmp3 in voluptuary/pogo.gba; GPL-2.0-or-later (Helix decoder notices are separate in LICENSES/). DSSMM modification: keep the local build target/version synchronized with v1.0.9. Date: 2026-12-18.
# gbamp3: DSSMM PogoShell MP3 player plugin build (host devkitARM, no Docker).
# SD/FatFs layer is shared with gbavid (../gbavid/gbaSD, GPL-3.0-or-later);
# sc_disk.c (runtime SuperCard data-path select), startup.S and ffconf.h are
# local copies adapted from gbavid/plugin. Decoder: vendored fixed-point
# Helix (GPL-3.0-or-later, see helix/LICENSE).
ifeq ($(strip $(DEVKITARM)),)
$(error "Please set DEVKITARM in your environment. source work/offline/devkitpro/devkitarm.sh")
endif

CROSS	:= $(DEVKITARM)/bin/arm-none-eabi-
CC		:= $(CROSS)gcc
OBJCOPY	:= $(CROSS)objcopy
GBAFIX	:= gbafix

OUT	:= mp3
GBASD	:= ../gbavid/gbaSD
CFLAGS	:= -mcpu=arm7tdmi -marm -mthumb-interwork -O3 -std=gnu99 -Wall -fno-builtin -fno-strict-aliasing \
			-Wno-unused-parameter -ffunction-sections -fdata-sections \
			-I. -Ihelix -Ihelix/libhelix/pub -I$(GBASD)/include -I$(GBASD)/fatfs
ASFLAGS	:= -mcpu=arm7tdmi -mthumb -mthumb-interwork -I. -I$(GBASD)/include -I$(GBASD)/fatfs
# Helix decoder hot loops: ARM state + O3 (Thumb generic C was ~6x realtime cost).
HCFLAGS	:= $(filter-out -mthumb,$(CFLAGS)) -O3 -marm
# GBAMP3_VERSION_STRING defaults to "1.0.10" in main.c (keep in sync with release tag).

BUILD	:= build
GBASD_SRC	:= $(wildcard $(GBASD)/src/*.c)
# sc_disk.c replaces gbaSD fatfs/diskio.c (runtime SuperCard data-path select).
FATFS_SRC	:= $(filter-out $(GBASD)/fatfs/diskio.c,$(wildcard $(GBASD)/fatfs/*.c))
SC_ASM		:= $(GBASD)/src/supercard_io.s $(GBASD)/src/supercard_write.s

# polyphase.c / dct32.c replaced by upstream ARM assembly and a
# hand-written ARM FDCT32 (same xmp3_ statname symbols).
HELIX_SRC	:= helix/helix_mp3.c $(wildcard helix/libhelix/*.c) $(filter-out helix/libhelix/real/polyphase.c helix/libhelix/real/dct32.c,$(wildcard helix/libhelix/real/*.c))
HELIX_OBJS	:= $(foreach f,$(HELIX_SRC),$(BUILD)/$(notdir $(f:.c=.o)))

OBJS	:= $(BUILD)/startup.o $(BUILD)/main.o $(BUILD)/sc_disk.o $(HELIX_OBJS) $(BUILD)/asmpoly_gcc.o $(BUILD)/asmdct32.o $(BUILD)/asmdct9.o $(BUILD)/asmdequant.o \
			$(patsubst $(GBASD)/src/%.c,$(BUILD)/gbasd-%.o,$(GBASD_SRC)) \
			$(patsubst $(GBASD)/fatfs/%.c,$(BUILD)/fatfs-%.o,$(FATFS_SRC)) \
			$(patsubst $(GBASD)/src/%.s,$(BUILD)/gbasd-%.o,$(SC_ASM))

.PHONY: all clean
all: $(OUT).gba

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/startup.o: startup.S | $(BUILD)
	$(CC) $(ASFLAGS) -c $< -o $@

$(BUILD)/main.o: main.c helix/helix_mp3.h font8x8n.h ffconf.h $(wildcard $(GBASD)/include/*.h) $(wildcard $(GBASD)/fatfs/*.h) | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/sc_disk.o: sc_disk.c ffconf.h $(wildcard $(GBASD)/include/*.h) $(wildcard $(GBASD)/fatfs/*.h) | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

GBASD_HDRS := ffconf.h $(wildcard $(GBASD)/include/*.h) $(wildcard $(GBASD)/fatfs/*.h)
$(BUILD)/gbasd-%.o: $(GBASD)/src/%.c $(GBASD_HDRS) | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/fatfs-%.o: $(GBASD)/fatfs/%.c $(GBASD_HDRS) | $(BUILD)
	$(CC) $(CFLAGS) -Wno-maybe-uninitialized -c $< -o $@

$(BUILD)/gbasd-%.o: $(GBASD)/src/%.s | $(BUILD)
	$(CC) $(ASFLAGS) -x assembler-with-cpp -c $< -o $@

HELIX_HDRS := $(wildcard helix/*.h) $(wildcard helix/libhelix/pub/*.h) $(wildcard helix/libhelix/real/*.h)
$(BUILD)/%.o: helix/%.c $(HELIX_HDRS) | $(BUILD)
	$(CC) $(HCFLAGS) -c $< -o $@

$(BUILD)/%.o: helix/libhelix/%.c $(HELIX_HDRS) | $(BUILD)
	$(CC) $(HCFLAGS) -c $< -o $@

$(BUILD)/%.o: helix/libhelix/real/%.c $(HELIX_HDRS) | $(BUILD)
	$(CC) $(HCFLAGS) -c $< -o $@

$(BUILD)/asmpoly_gcc.o: helix/libhelix/real/arm/asmpoly_gcc.S | $(BUILD)
	$(CC) $(ASFLAGS) -marm -c $< -o $@

$(BUILD)/asmdct32.o: helix/libhelix/real/arm/asmdct32.S | $(BUILD)
	$(CC) $(ASFLAGS) -marm -c $< -o $@

$(BUILD)/asmdct9.o: helix/libhelix/real/arm/asmdct9.S | $(BUILD)
	$(CC) $(ASFLAGS) -marm -c $< -o $@

$(BUILD)/asmdequant.o: helix/libhelix/real/arm/asmdequant.S | $(BUILD)
	$(CC) $(ASFLAGS) -marm -c $< -o $@

$(OUT).elf: $(OBJS)
	$(CC) -specs=gba.specs -nostartfiles -Wl,--gc-sections,-Map=$(OUT).map $(OBJS) -o $@ -lm

$(OUT).gba: $(OUT).elf
	$(OBJCOPY) -O binary $< $@
	$(GBAFIX) $@

clean:
	rm -rf $(BUILD) mp3.elf mp3.gba mp3.map
