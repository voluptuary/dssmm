# image DSSM/PogoShell plugin build (host devkitARM, no Docker).
# JPG/BMP/GIF/PNG viewer; see ../README.md.
ifeq ($(strip $(DEVKITARM)),)
$(error "Please set DEVKITARM in your environment. source work/offline/devkitpro/devkitarm.sh")
endif

CROSS	:= $(DEVKITARM)/bin/arm-none-eabi-
CC		:= $(CROSS)gcc
OBJCOPY	:= $(CROSS)objcopy
GBAFIX	:= gbafix

OUT	:= image
GBASD_DIR := ../../gbavid/gbaSD
CFLAGS	:= -mcpu=arm7tdmi -mthumb -mthumb-interwork -O2 -std=gnu99 -Wall -fno-builtin -fno-strict-aliasing \
			-Wno-unused-parameter -ffunction-sections -fdata-sections \
			-I. -I$(GBASD_DIR)/include -I$(GBASD_DIR)/fatfs
ASFLAGS	:= -mcpu=arm7tdmi -mthumb -mthumb-interwork -I. -I$(GBASD_DIR)/include -I$(GBASD_DIR)/fatfs
BUILD_NUMBER := $(shell git -C ../.. rev-list --count HEAD 2>/dev/null)
ifeq ($(strip $(BUILD_NUMBER)),)
BUILD_NUMBER := 0
endif
CFLAGS	+= -DIMAGE_BUILD_NUMBER=$(BUILD_NUMBER)

# Hot decoder/view code: ARM state at -O3 (interworking veneers at the
# Thumb boundaries), key loops additionally placed in IWRAM.
HOT_CFLAGS	:= -mcpu=arm7tdmi -marm -mthumb-interwork -O3 -std=gnu99 -Wall -fno-builtin -fno-strict-aliasing \
			-Wno-unused-parameter -ffunction-sections -fdata-sections \
			-I. -I$(GBASD_DIR)/include -I$(GBASD_DIR)/fatfs \
			-DIMAGE_BUILD_NUMBER=$(BUILD_NUMBER)

BUILD	:= build
GBASD_SRC	:= $(wildcard $(GBASD_DIR)/src/*.c)
# sc_disk.c replaces gbaSD fatfs/diskio.c (runtime SuperCard data-path select).
FATFS_SRC	:= $(filter-out $(GBASD_DIR)/fatfs/diskio.c,$(wildcard $(GBASD_DIR)/fatfs/*.c))
SC_ASM		:= $(GBASD_DIR)/src/supercard_io.s $(GBASD_DIR)/src/supercard_write.s

IMG_SRC	:= img_reader.c img_view.c img_bmp.c img_gif.c img_png.c img_jpg.c img_dispatch.c tjpgd.c
OBJS	:= $(BUILD)/startup.o $(BUILD)/main.o $(BUILD)/sc_disk.o \
			$(patsubst %.c,$(BUILD)/%.o,$(IMG_SRC)) \
			$(patsubst $(GBASD_DIR)/src/%.c,$(BUILD)/gbasd-%.o,$(GBASD_SRC)) \
			$(patsubst $(GBASD_DIR)/fatfs/%.c,$(BUILD)/fatfs-%.o,$(FATFS_SRC)) \
			$(patsubst $(GBASD_DIR)/src/%.s,$(BUILD)/gbasd-%.o,$(SC_ASM))

.PHONY: all clean
all: $(OUT).gba

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/startup.o: startup.S | $(BUILD)
	$(CC) $(ASFLAGS) -c $< -o $@

$(BUILD)/img_%.o: img_%.c ffconf.h $(wildcard $(GBASD_DIR)/include/*.h) $(wildcard $(GBASD_DIR)/fatfs/*.h) | $(BUILD)
	$(CC) $(HOT_CFLAGS) -c $< -o $@

$(BUILD)/tjpgd.o: tjpgd.c tjpgd.h | $(BUILD)
	$(CC) $(HOT_CFLAGS) -c $< -o $@
	$(OBJCOPY) $@ \
		--rename-section .text.jd_decomp=.iwram.jd_decomp \
		--rename-section .text.jd_prepare=.iwram.jd_prepare \
		--rename-section .text.block_idct=.iwram.block_idct \
		--rename-section .text.mcu_load=.iwram.mcu_load \
		--rename-section .text.mcu_output=.iwram.mcu_output \
		--rename-section .text.restart=.iwram.restart \
		--rename-section .text.huffext=.iwram.huffext \
		--rename-section .text.bitext=.iwram.bitext \
		--rename-section .text.BYTECLIP=.iwram.BYTECLIP

$(BUILD)/%.o: %.c ffconf.h $(wildcard $(GBASD_DIR)/include/*.h) $(wildcard $(GBASD_DIR)/fatfs/*.h) | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/sc_disk.o: sc_disk.c ffconf.h $(wildcard $(GBASD_DIR)/include/*.h) $(wildcard $(GBASD_DIR)/fatfs/*.h) | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

GBASD_HDRS := ffconf.h $(wildcard $(GBASD_DIR)/include/*.h) $(wildcard $(GBASD_DIR)/fatfs/*.h)
$(BUILD)/gbasd-%.o: $(GBASD_DIR)/src/%.c $(GBASD_HDRS) | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/fatfs-%.o: $(GBASD_DIR)/fatfs/%.c $(GBASD_HDRS) | $(BUILD)
	$(CC) $(CFLAGS) -Wno-maybe-uninitialized -c $< -o $@

$(BUILD)/gbasd-%.o: $(GBASD_DIR)/src/%.s | $(BUILD)
	$(CC) $(ASFLAGS) -x assembler-with-cpp -c $< -o $@

$(OUT).elf: $(OBJS)
	$(CC) -specs=gba.specs -nostartfiles -Wl,--gc-sections,-Map=$(OUT).map $(OBJS) -o $@

$(OUT).gba: $(OUT).elf
	$(OBJCOPY) -O binary $< $@
	$(GBAFIX) $@

clean:
	rm -rf $(BUILD) $(OUT).elf $(OUT).gba $(OUT).map
