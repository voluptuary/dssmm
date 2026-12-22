# PCEAdvance (FluBBa v7.5) DSSMM plugin - original SDT build.
#
# Builds the pristine upstream sources with ARM SDT 2.51 (armasm /
# armcc / armlink) under Wine. The proprietary toolchain zip is
# vendored in this repository (vendor/offline/toolchain/) and
# extracted by scripts/setup-offline-workspace.py to:
#   work/sdt-dl/ARM_SDT_251/ARM251   (default, gitignored work area)
# Needs wine with wine32:i386 on Ubuntu (see ADAPTATION.md).
# Override SDT_DIR / WINE / WINEPREFIX for other installs.
#
# Restart note (2026-12-09): the earlier devkitPro/GAS conversion
# builds black-screen freeze on GB Micro/SuperChis hardware while
# FluBBa's SDT-built binaries (EZ4/SuperFW) run there. This build
# therefore uses the original sources and compiler verbatim; see
# ADAPTATION.md.

ROOT      := $(abspath $(dir $(lastword $(MAKEFILE_LIST)))/..)
SDT_DIR   ?= $(ROOT)/work/sdt-dl/ARM_SDT_251/ARM251
BIN       := $(SDT_DIR)/Bin
WINE      ?= wine
export WINEPREFIX ?= $(ROOT)/work/sdt/wineprefix
export WINEDEBUG  ?= -all
# wine refuses to start when WINEPREFIX (including parent dirs) does
# not exist yet — the fresh-clone case. Create it up front; wine
# initializes the prefix contents on first use.
$(shell mkdir -p $(WINEPREFIX))

SRC       := src
OBJS      := $(SRC)/boot.o $(SRC)/io.o $(SRC)/main.o $(SRC)/cart.o \
             $(SRC)/ui.o $(SRC)/sound.o $(SRC)/sram.o \
             $(SRC)/h6280.o $(SRC)/vdc.o $(SRC)/cdrom.o $(SRC)/memory.o \
             $(SRC)/arcadecard.o

ASMFLAGS  := -APCS 3/interwork -CPU ARM7TDMI -ARCH 4T -LIttleend \
             -PreDefine 'BUILD SETS "GBA"'
# BUILD_NUMBER pinned to the v7.7.3 release tag count (1842) so
# rebuilds stay byte-identical from any later HEAD. Update
# tag/count with each pceadvance release.
BUILD_NUMBER := $(shell git rev-list --count pceadvance-v7.7.3 2>/dev/null || echo 1842)
CCFLAGS   := -c -Ospace -apcs 3/interwork -Isrc -DPCEADVANCE_BUILD_NUMBER=$(BUILD_NUMBER)

all: pceadvance.gba

# Header deps (SDT audit 043): .s files INCLUDE equates.h (+macros)
# and .c files include gba.h/font8x8n.h; without these deps,
# incremental builds silently kept stale objects assembled
# against old equates (candidates 039-042 were such mixes -
# e.g. cdrom.o still referenced pre-039 CD buffer addresses).
HEADERS := $(wildcard $(SRC)/*.h)

# io.s INCLUDEs visoly.s: explicit rule so visoly.s edits always relink io.o
# (a plain prerequisite here would hijack $< and assemble visoly.s alone).
$(SRC)/io.o: $(SRC)/io.s $(SRC)/visoly.s $(HEADERS)
	cd $(SRC) && $(WINE) $(BIN)/armasm.exe $(ASMFLAGS) -o io.o io.s

$(SRC)/%.o: $(SRC)/%.s $(HEADERS)
	cd $(SRC) && $(WINE) $(BIN)/armasm.exe $(ASMFLAGS) -o $(notdir $@) $(notdir $<)

$(SRC)/%.o: $(SRC)/%.c $(HEADERS)
	cd $(SRC) && $(WINE) $(BIN)/armcc.exe $(CCFLAGS) -o $(notdir $@) $(notdir $<)

pceadvance.gba: $(OBJS)
	cd $(SRC) && $(WINE) $(BIN)/armlink.exe -ro-base 0x02000000 \
	  -rw-base 0x03000000 -first 'boot.o(rom_code)' \
	  -libpath $(SDT_DIR)/lib/embedded -bin -o ../pceadvance.gba \
	  boot.o io.o main.o cart.o ui.o sound.o sram.o \
	  h6280.o vdc.o cdrom.o memory.o arcadecard.o

clean:
	rm -f $(OBJS) pceadvance.gba

.PHONY: all clean
