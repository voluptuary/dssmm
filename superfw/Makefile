# Origin: SuperFW by David Guillen Fandos, GPL-3.0-or-later.
# DSSMM modification: validate and reuse exact UPKR encodings and font seeds, 2026-12-04.

VERSION_WORD := 0x00000018
DSSMM_RELEASE_VERSION := 8.5.0
# Stable sequential DSSMM build number from the complete shared repository history.
DSSMM_BUILD_NUMBER ?= $(shell git rev-list --count HEAD 2>/dev/null || echo 0)
.DEFAULT_GOAL := all
# The payload shows the build number on its info screen, so a stamp change
# must rebuild it: this stamp file's mtime only moves when the number
# changes, and firmware.ewram.gba depends on it. (Without this, make
# considered the payload up to date and the screen kept the old number.)
src/build_stamp.h: FORCE
	@printf '#pragma once\n#define DSSMM_BUILD_NUMBER_STAMP %s\n' '$(DSSMM_BUILD_NUMBER)' > $@.tmp
	@cmp -s $@.tmp $@ || mv $@.tmp $@
	@rm -f $@.tmp

FORCE:

.PHONY: FORCE
VERSION_SLUG_WORD := a58934a7

PREFIX		:= arm-none-eabi-
CC		:= $(PREFIX)gcc
CXX		:= $(PREFIX)g++
OBJDUMP		:= $(PREFIX)objdump
OBJCOPY		:= $(PREFIX)objcopy

COMPRESSION_RATIO ?= $(if $(filter sd lite,$(BOARD)),9,4)
# Firmware bytes change with each source build; keep the tight fonts and shared packs at level 9.
FIRMWARE_COMPRESSION_RATIO ?= $(if $(filter sd lite,$(BOARD)),9,$(if $(filter file,$(origin COMPRESSION_RATIO)),6,$(COMPRESSION_RATIO)))
# -Os for every board (SD/Lite already used it): the Chis EWRAM image
# (text+rodata+sbss) reached 257,000/257,024 bytes at -O2; -Os frees ~17.5KB.
FIRMWARE_OPT := -Os
COMPRESSED_FONTS := res/fonts-dssmm.pack.upkr
# SD/Lite images cannot carry the CJK glyph block; see tools/zero-cjk-glyphs.py and res/messages.py.
DROP_LANGS :=

GLOBAL_DEFINES = -D__GBA__ -DDSSMM_EXTERNAL_BACKGROUNDS

# BOARD can be "sd", "lite", "chis"
BOARD ?= sd
ifneq ($(LOAD_PROFILE),)
GLOBAL_DEFINES += -DDSSMM_LOAD_PROFILE
endif

ifeq ($(BOARD),lite)
  GLOBAL_DEFINES += -DSUPERCARD_LITE_IO -DDSSMM_SFXD_NOSTARTUP -DDSSMM_DE_GESTURES -DDSSMM_FAVOURITES -DDSSMM_HELP_CATEGORY
  FIRMWARE_OPT := -Os
  COMPRESSED_FONTS := res/fonts-dssmm-lite.pack.upkr
  DROP_LANGS := zh
  BUNDLE_GBC_EMULATOR = 1
  BUNDLE_POCKETNES = 1
  # A26 not bundled: Satoru v1.20 no longer fits the 496 KiB Lite image.
  BUNDLE_GBAVID = 1
  BUNDLE_GBAMP3 = 1
  BUNDLE_S8GBA = 1
  BUNDLE_SFX = 1
  COMPRESS_FIRMWARE = 1
  COMPRESS_PATCHES = 1
  COMPRESS_FONTS = 1
  MAXFSIZE = 496
  FWFLAVOUR = "Lite"
else ifeq ($(BOARD),sd)
  FIRMWARE_OPT := -Os
  COMPRESSED_FONTS := res/fonts-dssmm-lite.pack.upkr
  DROP_LANGS := zh
  GLOBAL_DEFINES += -DSUPERCARD_FLASH_ADDRPERM -DDSSMM_SFXD_NOSTARTUP -DDSSMM_DE_GESTURES -DDSSMM_FAVOURITES -DDSSMM_HELP_CATEGORY
  BUNDLE_GBC_EMULATOR = 1
  BUNDLE_POCKETNES = 1
  # Matches Lite: if a plugin does not fit Lite it is not bundled here.
  BUNDLE_GBAVID = 1
  BUNDLE_GBAMP3 = 1
  BUNDLE_S8GBA = 1
  BUNDLE_SFX = 1
  COMPRESS_FIRMWARE = 1
  COMPRESS_PATCHES = 1
  COMPRESS_FONTS = 1
  MAXFSIZE = 512
  FWFLAVOUR = "SD"
else ifeq ($(BOARD),chis)
  GLOBAL_DEFINES += -DSUPPORT_NORGAMES -DSUPERCHIS_IO -DFONTS_EXT -DDSSMM_DE_LIST_ART_RAIL -DDSSMM_HELP_CATEGORY -DDSSMM_FAVOURITES -DDSSMM_DE_GESTURES -DDSSMM_BOOT_SPLASH
  BUNDLE_GBC_EMULATOR = 1
  BUNDLE_POCKETNES = 1
  BUNDLE_A26 = 1
  BUNDLE_GBAVID = 1
  BUNDLE_IMAGE = 1
  BUNDLE_SFX = 1
  BUNDLE_OTHER_EMULATORS = 1
  BUNDLE_S8GBA = 1
  BUNDLE_PCEADVANCE = 1
  BUNDLE_GBAMP3 = 1
  BUNDLE_TXT = 1
  # Can't be over 2MiB (hardlimit)
  MAXFSIZE = 2048
  FWFLAVOUR = "Chis"
else
  $(error No valid board specified in BOARD)
endif

FWBINFILES=firmware.ewram.gba res/patches.db res/fonts-dssmm.pack

ifeq ($(ENABLE_DISK_LOGGING),1)
  PAYLOADFLAGS += -DENABLE_DISK_LOGGING
endif
ifeq ($(ENABLE_EMU_LOGGING),1)
  PAYLOADFLAGS += -DENABLE_EMU_LOGGING
endif
ifeq ($(ENABLE_UART_LOGGING),1)
  PAYLOADFLAGS += -DENABLE_UART_LOGGING
endif
ifeq ($(SAVE_DIAGNOSTICS),1)
  PAYLOADFLAGS += -DENABLE_SAVE_DIAGNOSTICS
endif

# Compression is opt-in per resource so Chis can compress firmware and
# patches (reclaiming flash for bundled assets) without switching its
# raw FONTS_EXT pack path.
ifeq ($(COMPRESS_FIRMWARE),1)
  GLOBAL_DEFINES += -DCOMPRESS_FIRMWARE
  FWBINFILES := $(filter-out firmware.ewram.gba,$(FWBINFILES)) firmware.ewram.gba.comp
endif
ifeq ($(COMPRESS_PATCHES),1)
  GLOBAL_DEFINES += -DCOMPRESS_PATCHES
  FWBINFILES := $(filter-out res/patches.db,$(FWBINFILES)) res/patches.db.comp
endif
ifeq ($(COMPRESS_FONTS),1)
  GLOBAL_DEFINES += -DCOMPRESS_FONTS
  FWBINFILES := $(filter-out res/fonts-dssmm.pack,$(FWBINFILES)) $(COMPRESSED_FONTS)
endif

ifeq ($(BUNDLE_GBC_EMULATOR),1)
  GLOBAL_DEFINES += -DBUNDLE_GBC_EMULATOR
  BIEMUFILES += build/satoru.gba.comp
endif

ifeq ($(BUNDLE_POCKETNES),1)
  GLOBAL_DEFINES += -DBUNDLE_POCKETNES
  BIEMUFILES += build/pocketnes.gba.comp
endif

ifeq ($(BUNDLE_A26),1)
  GLOBAL_DEFINES += -DBUNDLE_A26
  BIEMUFILES += build/a26.gba.comp
endif

ifeq ($(BUNDLE_GBAVID),1)
  GLOBAL_DEFINES += -DBUNDLE_GBAVID
  BIEMUFILES += build/agv.gba.comp
endif

ifeq ($(BUNDLE_IMAGE),1)
  GLOBAL_DEFINES += -DBUNDLE_IMAGE
  BIEMUFILES += build/image.gba.comp
endif

ifeq ($(BUNDLE_S8GBA),1)
  GLOBAL_DEFINES += -DBUNDLE_S8GBA
  BIEMUFILES += build/s8gba.gba.comp
endif

ifeq ($(BUNDLE_PCEADVANCE),1)
  GLOBAL_DEFINES += -DBUNDLE_PCEADVANCE
  BIEMUFILES += build/pceadvance.gba.comp
endif

ifeq ($(BUNDLE_GBAMP3),1)
  GLOBAL_DEFINES += -DBUNDLE_GBAMP3
  BIEMUFILES += build/gbamp3.gba.comp
endif

ifeq ($(BUNDLE_TXT),1)
  GLOBAL_DEFINES += -DBUNDLE_TXT
  BIEMUFILES += build/txt.gba.comp
endif

ifeq ($(BUNDLE_SFX),1)
  GLOBAL_DEFINES += -DBUNDLE_SFX
endif

ifeq ($(BUNDLE_OTHER_EMULATORS),1)
  GLOBAL_DEFINES += -DBUNDLE_OTHER_EMULATOR
  BIEMUFILES +=                 build/ngpgba.gba.comp
endif

# GCC16 Thumb1 IPA-RA can misclassify return clobbers; see docs/SETTINGS-ARM-REGRESSION.md.
BASEFLAGS=$(GLOBAL_DEFINES) -mcpu=arm7tdmi -mtune=arm7tdmi -fno-ipa-ra

CFLAGS=$(FIRMWARE_OPT) -ggdb \
       $(BASEFLAGS) $(PAYLOADFLAGS) \
       -DFW_MAX_SIZE_KB=$(MAXFSIZE) -DFW_FLAVOUR="\"$(FWFLAVOUR)\"" \
       -DSC_FAST_ROM_MIRROR="use_fast_mirror()" \
       -DSD_PREERASE_BLOCKS_WRITE \
       -DVERSION_WORD="$(VERSION_WORD)" \
       -DVERSION_SLUG_WORD="0x$(VERSION_SLUG_WORD)" \
       -DDSSMM_RELEASE_VERSION='"$(DSSMM_RELEASE_VERSION)"' \
       -DDSSMM_BUILD_NUMBER="$(DSSMM_BUILD_NUMBER)" \
       -Wall -Isrc -I. -mthumb -flto -flto-partition=none


INGAME_CFLAGS=-Os -ggdb \
              $(BASEFLAGS) \
              -DNO_SUPERCARD_INIT \
              -DSD_PREERASE_BLOCKS_WRITE \
              -Wall -Isrc -I. \
              -mthumb -flto

DLDI_CFLAGS=-Os -ggdb \
            $(BASEFLAGS) -DSDDRV_TIMEOUT_MULT=2 \
            -DSD_PREERASE_BLOCKS_WRITE \
            -Wall -Isrc -I. \
            -mthumb -flto -fPIC

DIRECTSAVE_CFLAGS=-Os -ggdb \
                 $(BASEFLAGS) -DSDDRV_TIMEOUT_MULT=16 \
                 -DNO_SUPERCARD_INIT \
                 -Wall -Isrc -I. \
                 -marm -flto -fPIC

FATFSFILES=fatfs/diskio.c \
           fatfs/ff.c \
           fatfs/ffsystem.c \
           fatfs/ffunicode.c

DLDIFILES=src/dldi.S \
          src/dldi_driver.c \
          src/crc.c \
          src/supercard_io.S \
          src/supercard_driver.c

DIRECTSAVEFILES=src/directsaver.S \
                src/directsave_emu.c \
                src/crc.c \
                src/supercard_driver.c

MENUFILES=src/ingame.S \
          src/ingame_menu.c \
          src/cimpl.c \
          src/fonts/font_render.c \
          src/save.c \
          src/util.c \
          src/utf_util.c \
          src/fileutil.c \
          src/crc.c \
          src/nanoprintf.c \
          src/supercard_io.S \
          src/supercard_driver.c \
          ${FATFSFILES}

INFILES=src/gba_ewram_crt0.S \
        src/main.c src/menu_workspace.c src/settings_io.c src/system_layout.c src/launcher_profile.c src/update_unlock.c \
        src/log.c \
        src/cimpl.c \
        src/settings.c \
        src/loader.c \
        src/save.c \
        src/patchengine.c \
        src/patcher.c \
        src/patches.S \
        src/menu.c \
        src/browser_carousel.c src/dssmm_background.c \
        src/artwork.c \
        src/artwork_file.c \
        src/recent.c \
        src/favourite.c \
        src/cheats.c \
        src/flash.c \
        src/sha256.c \
        src/misc.c \
        src/util.c \
        src/utf_util.c \
        src/emu.c src/pogo_plugin.c src/loader_layout.c \
        src/fileutil.c \
        src/asmutil.S \
        src/gbahw.c \
        src/virtfs.c \
        src/flash_mgr.c \
        src/binassets.S \
        src/crc.c \
        src/nds_loader.c \
        src/dldi_patcher.c \
        src/supercard_driver.c \
        src/supercard_io.S \
        src/heapsort.c \
        src/nanoprintf.c \
        src/fonts/font_render.c \
        ${FATFSFILES}

# Optional boot-pipeline harness bridge (empty in production builds).
INFILES += $(BOOT_HARNESS_BRIDGE)
CFLAGS += $(BOOT_HARNESS_EXTRA)

all:	$(FWBINFILES) $(BIEMUFILES) res/sfx-de.bin.comp res/sfx-de-nostartup.bin.comp directsave.payload ingame_trampoline.payload
	# Wrap the firmware around a ROM->EWRAM loader
	$(CC) $(CFLAGS) -o firmware.elf rom_boot.S -T ldscripts/gba_romboot.ld -nostartfiles -nostdlib -Wl,--defsym,MAX_FLASH_SIZE=$(MAXFSIZE)K
	$(OBJCOPY) --output-target=binary firmware.elf superfw.gba
	# Fix the header/checksum.
	./tools/fw-fixer.py superfw.gba

firmware.ewram.gba: $(INFILES) ingamemenu.payload.comp superfw.dldi.payload directsave.payload ingame_trampoline.payload src/sighash.h src/messages_data.h src/build_stamp.h ldscripts/gba_ewram.ld.i
	# Build the actual firmware image
	$(CC) $(CFLAGS) -o firmware.ewram.elf $(INFILES) -T ldscripts/gba_ewram.ld.i -nostartfiles -Wl,-Map=firmware.ewram.map -Wl,--print-memory-usage -fno-builtin
	$(OBJCOPY) --output-target=binary firmware.ewram.elf firmware.ewram.gba

superfw.dldi.payload:	$(DLDIFILES)
	# Build in-game menu
	$(CC) $(DLDI_CFLAGS) -o superfw.dldi.elf $(DLDIFILES) -T ldscripts/gba_dldi.ld \
			-nostartfiles -fno-builtin -Wl,-Map=superfw.dldi.map -Wl,--print-memory-usage
	$(OBJCOPY) --output-target=binary superfw.dldi.elf superfw.dldi.payload

directsave.payload:	$(DIRECTSAVEFILES)
	$(CC) $(DIRECTSAVE_CFLAGS) -o directsave.elf $(DIRECTSAVEFILES) -T ldscripts/gba_directsave.ld \
			-nostartfiles -fno-builtin -Wl,-Map=directsave.map -Wl,--print-memory-usage
	$(OBJCOPY) --output-target=binary directsave.elf directsave.payload

ingamemenu.payload:	$(MENUFILES) src/menu_messages.h
	# Build in-game menu
	$(CC) $(INGAME_CFLAGS) -o ingamemenu.elf $(MENUFILES) -T ldscripts/gba_ingame.ld \
			-nostartfiles -fno-builtin -Wl,-Map=firmware.ingame.map -Wl,--print-memory-usage
	$(OBJCOPY) --output-target=binary ingamemenu.elf ingamemenu.payload

ingame_trampoline.payload:	src/ingame_trampoline.S
	$(CC) $(BASEFLAGS) -nostartfiles -T ldscripts/gba_ingametramp.ld -o ingame_trampoline.elf src/ingame_trampoline.S
	$(OBJCOPY) --output-target=binary ingame_trampoline.elf ingame_trampoline.payload

src/messages_data.h:	res/messages.py Makefile
	./res/messages.py h main "$(DROP_LANGS)" > src/messages_data.h

src/menu_messages.h:	res/messages.py Makefile
	./res/messages.py h menu "$(DROP_LANGS)" > src/menu_messages.h

src/sighash.h:	src/save_signatures.h tools/gensighash.py
	./tools/gensighash.py src/save_signatures.h --max-ops=1 > $@

ingamemenu.payload.comp: ingamemenu.payload ./upkr.elf scripts/compress-resource.py
	python3 scripts/compress-resource.py ./upkr.elf $(COMPRESSION_RATIO) $< $@

firmware.ewram.gba.comp:	firmware.ewram.gba ./upkr.elf scripts/compress-resource.py
	python3 scripts/compress-resource.py ./upkr.elf $(FIRMWARE_COMPRESSION_RATIO) $< $@

%.gba.comp:	%.gba.bin ./upkr.elf scripts/compress-resource.py
	python3 scripts/compress-resource.py ./upkr.elf $(COMPRESSION_RATIO) $< $@

build/satoru.gba: scripts/build-satoru.sh FORCE
	mkdir -p build
	bash "$<" supercard "$@"

build/satoru.gba.comp: build/satoru.gba ./upkr.elf scripts/compress-resource.py
	python3 scripts/compress-resource.py ./upkr.elf $(COMPRESSION_RATIO) $< $@

build/pocketnes.gba: scripts/build-pocketnes.sh FORCE
	mkdir -p build
	bash "$<" "$@"

build/ngpgba.gba: scripts/build-ngpgba.sh FORCE
	mkdir -p build
	bash "$<" "$@"

build/ngpgba.gba.comp: build/ngpgba.gba ./upkr.elf scripts/compress-resource.py
	python3 scripts/compress-resource.py ./upkr.elf $(COMPRESSION_RATIO) $< $@

build/s8gba.gba: scripts/build-s8gba.sh FORCE
	mkdir -p build
	bash "$<" "$@"

build/s8gba.gba.comp: build/s8gba.gba ./upkr.elf scripts/compress-resource.py
	python3 scripts/compress-resource.py ./upkr.elf $(COMPRESSION_RATIO) $< $@

build/a26.gba: scripts/build-a26.sh FORCE
	mkdir -p build
	bash "$<" "$@"

build/a26.gba.comp: build/a26.gba ./upkr.elf scripts/compress-resource.py
	python3 scripts/compress-resource.py ./upkr.elf $(COMPRESSION_RATIO) $< $@

build/agv.gba: scripts/build-gbavid.sh FORCE
	mkdir -p build
	bash "$<" "$@"

build/agv.gba.comp: build/agv.gba ./upkr.elf scripts/compress-resource.py
	python3 scripts/compress-resource.py ./upkr.elf $(COMPRESSION_RATIO) $< $@

build/image.gba: scripts/build-image.sh FORCE
	mkdir -p build
	bash "$<" "$@"

build/image.gba.comp: build/image.gba ./upkr.elf scripts/compress-resource.py
	python3 scripts/compress-resource.py ./upkr.elf $(COMPRESSION_RATIO) $< $@

build/pocketnes.gba.comp: build/pocketnes.gba ./upkr.elf scripts/compress-resource.py
	python3 scripts/compress-resource.py ./upkr.elf $(COMPRESSION_RATIO) $< $@

build/pceadvance.gba: scripts/build-pceadvance.sh FORCE
	mkdir -p build
	bash "$<" "$@"

build/pceadvance.gba.comp: build/pceadvance.gba ./upkr.elf scripts/compress-resource.py
	python3 scripts/compress-resource.py ./upkr.elf $(COMPRESSION_RATIO) $< $@

build/gbamp3.gba: scripts/build-gbamp3.sh FORCE
	mkdir -p build
	bash "$<" "$@"

build/gbamp3.gba.comp: build/gbamp3.gba ./upkr.elf scripts/compress-resource.py
	python3 scripts/compress-resource.py ./upkr.elf $(COMPRESSION_RATIO) $< $@

build/txt.gba: scripts/build-gbatxt.sh FORCE
	mkdir -p build
	bash "$<" "$@"

build/txt.gba.comp: build/txt.gba ./upkr.elf scripts/compress-resource.py
	python3 scripts/compress-resource.py ./upkr.elf $(COMPRESSION_RATIO) $< $@

res/sfx-de-nostartup.bin.comp: res/sfx-de-nostartup.bin ./upkr.elf scripts/compress-resource.py
	python3 scripts/compress-resource.py ./upkr.elf $(COMPRESSION_RATIO) $< $@

res/sfx-de.bin.comp: res/sfx-de.bin ./upkr.elf scripts/compress-resource.py
	python3 scripts/compress-resource.py ./upkr.elf 9 $< $@


%.db.comp:	%.db ./upkr.elf scripts/compress-resource.py
	python3 scripts/compress-resource.py ./upkr.elf $(COMPRESSION_RATIO) $< $@

%.pack.upkr:	%.pack ./upkr.elf scripts/compress-resource.py
	python3 scripts/compress-resource.py ./upkr.elf $(COMPRESSION_RATIO) $< $@

res/fonts-dssmm-nocjk.pack: res/fonts-dssmm.pack tools/zero-cjk-glyphs.py
	python3 tools/zero-cjk-glyphs.py $< $@

res/fonts-dssmm-nocjk.pack.upkr: res/upkr-seeds/manifest.json res/upkr-seeds/sd-lite-fonts.upkr

res/fonts-dssmm-lite.pack.upkr: res/fonts-dssmm-nocjk.pack tools/pack-lite-font-planes.py ./upkr.elf scripts/compress-resource.py res/upkr-seeds/manifest.json res/upkr-seeds/sd-lite-fonts.upkr
	@set -e; trap 'rm -f "$@.input.comp" "$@.output.comp"' EXIT; \
	python3 tools/pack-lite-font-planes.py "$<" "$@.input.comp"; \
	python3 scripts/compress-resource.py ./upkr.elf $(COMPRESSION_RATIO) "$@.input.comp" "$@.output.comp"; \
	mv "$@.output.comp" "$@"

%.ld.i:	%.ld
	cpp $< -o $@

apultra.elf:	tools/apultra.cc
	g++ -std=c++20 -O3 $< -o $@

upkr.elf:	tools/upkr.cc
	g++ -o $@ $< -O3 -ffast-math

clean:
	rm -f ldscripts/*.i *.gba *.elf *.payload *.map res/*.comp res/*.upkr emu/*.comp *.comp src/menu_messages.h src/messages_data.h src/sighash.h src/build_stamp.h


# Optional DSSMM bitmap/renderer metadata are shared by kernel and in-game payload.
firmware.ewram.gba ingamemenu.payload: src/fonts/dssmm_ascii.h src/fonts/font_render.h

firmware.ewram.gba: src/dssmm_background_data.h src/dssmm_background.h src/dssmm_background_offsets.h res/fonts-dssmm.pack res/fonts-ext-dssmm.pack

src/res/icon-gamegear.h src/res/icon-pce.h src/res/icon-ngp.h src/res/icon-ngpc.h src/res/icon-a26.h src/res/icon-video.h src/res/icon-image.h &: assets/icons/gamegear-source.json assets/icons/gamegear.rgb555 assets/icons/pce-source.json assets/icons/pce.rgb555 assets/icons/ngp-source.json assets/icons/ngp.rgb555 assets/icons/ngpc-source.json assets/icons/ngpc.rgb555 assets/icons/a26-source.json assets/icons/a26.rgb555 assets/icons/video-source.json assets/icons/video.rgb555 assets/icons/image-source.json assets/icons/image.rgb555 tools/generate-cartridge-icons.py src/res/icons.h
	python3 tools/generate-cartridge-icons.py

res/fonts-dssmm.pack res/fonts-ext-dssmm.pack src/dssmm_background_offsets.h &: res/fonts.pack res/fonts-ext.pack src/dssmm_background_data.h tools/pack-dssmm-resources.py src/res/icons.h src/res/icon-gamegear.h src/res/icon-pce.h src/res/icon-ngp.h src/res/icon-ngpc.h src/res/icon-a26.h src/res/icon-video.h src/res/icon-image.h
	python3 tools/pack-dssmm-resources.py
