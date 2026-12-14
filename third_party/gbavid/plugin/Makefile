# gbavid DSMSM PogoShell plugin build (host devkitARM, no Docker).
# Appended-autoplay + SD-streaming AGV player; see ../README.md.
ifeq ($(strip $(DEVKITARM)),)
$(error "Please set DEVKITARM in your environment. source work/offline/devkitpro/devkitarm.sh")
endif

CROSS	:= $(DEVKITARM)/bin/arm-none-eabi-
CC		:= $(CROSS)gcc
OBJCOPY	:= $(CROSS)objcopy
GBAFIX	:= gbafix

OUT	:= agv
CFLAGS	:= -mcpu=arm7tdmi -mthumb -mthumb-interwork -O2 -std=gnu99 -Wall -fno-builtin -fno-strict-aliasing \
			-Wno-unused-parameter -ffunction-sections -fdata-sections \
			-I. -I../gbaSD/include -I../gbaSD/fatfs
ASFLAGS	:= -mcpu=arm7tdmi -mthumb -mthumb-interwork -I. -I../gbaSD/include -I../gbaSD/fatfs
# BUILD_NUMBER pinned to the v1.0.3 release tag count (1660) so
# rebuilds stay byte-identical from any later HEAD. Update
# tag/count with each gbavid release.
BUILD_NUMBER := $(shell git -C ../.. rev-list --count gbavid-v1.0.3 2>/dev/null)
ifeq ($(strip $(BUILD_NUMBER)),)
BUILD_NUMBER := 1660
endif
CFLAGS	+= -DGBAVID_BUILD_NUMBER=$(BUILD_NUMBER)
ifdef AUTOPLAY_SD
CFLAGS	+= -DGBAVID_SD_AUTOPLAY_LARGEST
OUT	:= agv_sdtest
endif

BUILD	:= build
GBASD_SRC	:= $(wildcard ../gbaSD/src/*.c)
# sc_disk.c replaces gbaSD fatfs/diskio.c (runtime SuperCard data-path select).
FATFS_SRC	:= $(filter-out ../gbaSD/fatfs/diskio.c,$(wildcard ../gbaSD/fatfs/*.c))
SC_ASM		:= ../gbaSD/src/supercard_io.s ../gbaSD/src/supercard_write.s

OBJS	:= $(BUILD)/startup.o $(BUILD)/main.o $(BUILD)/sc_disk.o \
			$(patsubst ../gbaSD/src/%.c,$(BUILD)/gbasd-%.o,$(GBASD_SRC)) \
			$(patsubst ../gbaSD/fatfs/%.c,$(BUILD)/fatfs-%.o,$(FATFS_SRC)) \
			$(patsubst ../gbaSD/src/%.s,$(BUILD)/gbasd-%.o,$(SC_ASM))

.PHONY: all clean
all: $(OUT).gba

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/startup.o: startup.S | $(BUILD)
	$(CC) $(ASFLAGS) -c $< -o $@

$(BUILD)/main.o: main.c ffconf.h $(wildcard ../gbaSD/include/*.h) $(wildcard ../gbaSD/fatfs/*.h) | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/sc_disk.o: sc_disk.c ffconf.h $(wildcard ../gbaSD/include/*.h) $(wildcard ../gbaSD/fatfs/*.h) | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

GBASD_HDRS := ffconf.h $(wildcard ../gbaSD/include/*.h) $(wildcard ../gbaSD/fatfs/*.h)
$(BUILD)/gbasd-%.o: ../gbaSD/src/%.c $(GBASD_HDRS) | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/fatfs-%.o: ../gbaSD/fatfs/%.c $(GBASD_HDRS) | $(BUILD)
	$(CC) $(CFLAGS) -Wno-maybe-uninitialized -c $< -o $@

$(BUILD)/gbasd-%.o: ../gbaSD/src/%.s | $(BUILD)
	$(CC) $(ASFLAGS) -x assembler-with-cpp -c $< -o $@

$(OUT).elf: $(OBJS)
	$(CC) -specs=gba.specs -nostartfiles -Wl,--gc-sections,-Map=$(OUT).map $(OBJS) -o $@

$(OUT).gba: $(OUT).elf
	$(OBJCOPY) -O binary $< $@
	$(GBAFIX) $@

clean:
	rm -rf $(BUILD) agv.elf agv.gba agv.map agv_sdtest.elf agv_sdtest.gba agv_sdtest.map
