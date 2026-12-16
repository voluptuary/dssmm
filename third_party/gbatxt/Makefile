# GBAtxt: lightweight text/.md viewer+editor plugin for DSSMM (PogoShell)
# kernels. Skeleton adapted from gbamp3 (PocketNES-style menus, FatFs/gbaSD
# shared from ../gbavid/gbaSD, same kernel-exit paths); the editor itself
# is original code for this repository.
ifeq ($(strip $(DEVKITARM)),)
$(error "Please set DEVKITARM in your environment. source work/offline/devkitpro/devkitarm.sh")
endif

CROSS	:= $(DEVKITARM)/bin/arm-none-eabi-
CC		:= $(CROSS)gcc
OBJCOPY	:= $(CROSS)objcopy
GBAFIX	:= gbafix

OUT	:= txt
GBASD	:= ../gbavid/gbaSD
CFLAGS	:= -mcpu=arm7tdmi -mthumb -mthumb-interwork -Os -std=gnu99 -Wall -fno-builtin -fno-strict-aliasing \
			-Wno-unused-parameter -ffunction-sections -fdata-sections \
			-fno-unwind-tables -fno-asynchronous-unwind-tables -fomit-frame-pointer \
			-I. -I$(GBASD)/include -I$(GBASD)/fatfs
ASFLAGS	:= -mcpu=arm7tdmi -mthumb -mthumb-interwork -I. -I$(GBASD)/include -I$(GBASD)/fatfs
# GBATXT_VERSION_STRING defaults to "1.0.0" in main.c (keep in sync with release tag).

BUILD	:= build
GBASD_SRC	:= $(filter-out $(GBASD)/src/edgba_driver.c,$(wildcard $(GBASD)/src/*.c))
# sc_disk.c replaces gbaSD fatfs/diskio.c (runtime SuperCard data-path select).
FATFS_SRC	:= $(filter-out $(GBASD)/fatfs/diskio.c $(GBASD)/fatfs/exfat_repair.c,$(wildcard $(GBASD)/fatfs/*.c))
SC_ASM		:= $(GBASD)/src/supercard_io.s $(GBASD)/src/supercard_write.s

OBJS	:= $(BUILD)/startup.o $(BUILD)/main.o $(BUILD)/sc_disk.o $(BUILD)/edgba_stub.o \
			$(patsubst $(GBASD)/src/%.c,$(BUILD)/gbasd-%.o,$(GBASD_SRC)) \
			$(patsubst $(GBASD)/fatfs/%.c,$(BUILD)/fatfs-%.o,$(FATFS_SRC)) \
			$(patsubst $(GBASD)/src/%.s,$(BUILD)/gbasd-%.o,$(SC_ASM))

.PHONY: all clean
all: $(OUT).gba

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/startup.o: startup.S | $(BUILD)
	$(CC) $(ASFLAGS) -c $< -o $@

$(BUILD)/main.o: main.c font_dssmm.h ffconf.h $(wildcard $(GBASD)/include/*.h) $(wildcard $(GBASD)/fatfs/*.h) | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/sc_disk.o: sc_disk.c ffconf.h $(wildcard $(GBASD)/include/*.h) $(wildcard $(GBASD)/fatfs/*.h) | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/edgba_stub.o: edgba_stub.c $(wildcard $(GBASD)/include/*.h) | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

GBASD_HDRS := ffconf.h $(wildcard $(GBASD)/include/*.h) $(wildcard $(GBASD)/fatfs/*.h)
$(BUILD)/gbasd-%.o: $(GBASD)/src/%.c $(GBASD_HDRS) | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/fatfs-%.o: $(GBASD)/fatfs/%.c $(GBASD_HDRS) | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/gbasd-%.o: $(GBASD)/src/%.s $(GBASD_HDRS) | $(BUILD)
	$(CC) $(ASFLAGS) -x assembler-with-cpp -c $< -o $@

$(OUT).gba: $(OUT).elf
	$(OBJCOPY) -O binary $< $@
	$(GBAFIX) -t"GBAtxt" -c"GBTX" $@ >/dev/null

$(OUT).elf: $(OBJS)
	$(CC) -specs=gba.specs -nostartfiles -Wl,--gc-sections,-Map=$(OUT).map $(OBJS) -o $@ -lm

clean:
	rm -rf $(BUILD) $(OUT).elf $(OUT).gba
