# Origin: EZ-FLASH AIR Kernel by EZ-FLASH team; Apache-2.0.
# DSSMM modification: package AIR assets, enable fixture hooks and embed the
# GBAtxt built-in payload and stage Satoru separately. Date: 2026-12-28.
#---------------------------------------------------------------------------------
.SUFFIXES:
#---------------------------------------------------------------------------------

ifeq ($(strip $(DEVKITARM)),)
$(error "Please set DEVKITARM in your environment. export DEVKITARM=<path to>devkitARM")
endif

include $(DEVKITARM)/gba_rules

#---------------------------------------------------------------------------------
# TARGET is the name of the output
# BUILD is the directory where object files & intermediate files will be placed
# SOURCES is a list of directories containing source code
# INCLUDES is a list of directories containing extra header files
# DATA is a list of directories containing binary data
# GRAPHICS is a list of directories containing files to be processed by grit
#
# All directories are specified relative to the project directory where
# the makefile is found
#
#---------------------------------------------------------------------------------
TARGET		:=	ezairkernel
BUILD		:= build
SOURCES		:= source source/ff16
INCLUDES	:= include source/ff16
DATA		:=
MUSIC		:=

#---------------------------------------------------------------------------------
# options for code generation
#---------------------------------------------------------------------------------
ARCH	:=	-mthumb -mthumb-interwork

# -ffunction-sections/-fdata-sections + --gc-sections (2026-12-11):
# reclaim dead-code space so the GBAmp3 built-in fits the 1 MiB AIR
# asset boundary (53,856 bytes recovered, measured). The SD-mGBA
# fixture matrix (all plugin launches + appearance scenes) is the
# regression gate for this link change.
CFLAGS	:=	-g -Wall -Os -ffunction-sections -fdata-sections\
		-mcpu=arm7tdmi -mtune=arm7tdmi\
		$(ARCH)

CFLAGS	+=	$(INCLUDE)
ifeq ($(AIR_MGBA_FIXTURE),1)
CFLAGS	+=	-DAIR_CAROUSEL_FIXTURE
endif

CXXFLAGS	:=	$(CFLAGS) -fno-rtti -fno-exceptions

ASFLAGS	:=	-g $(ARCH)
LDFLAGS	=	-g $(ARCH) -Wl,-Map,$(notdir $*.map) -Wl,--gc-sections

# The standalone kernel must end before the pinned upstream asset segment at
# 0x08100000, so the package assembler can place image.bin without overlap.
KERNEL_SIZE_LIMIT := 1048576

#---------------------------------------------------------------------------------
# any extra libraries we wish to link with the project
#---------------------------------------------------------------------------------
LIBS	:= -lmm -lgba


#---------------------------------------------------------------------------------
# list of directories containing libraries, this must be the top level containing
# include and lib
#---------------------------------------------------------------------------------
LIBDIRS	:=	$(LIBGBA)

#---------------------------------------------------------------------------------
# no real need to edit anything past this point unless you need to add additional
# rules for different file extensions
#---------------------------------------------------------------------------------


ifneq ($(BUILD),$(notdir $(CURDIR)))
#---------------------------------------------------------------------------------

export OUTPUT	:=	$(CURDIR)/$(TARGET)

export VPATH	:=	$(foreach dir,$(SOURCES),$(CURDIR)/$(dir)) \
			$(foreach dir,$(DATA),$(CURDIR)/$(dir)) \
			$(foreach dir,$(GRAPHICS),$(CURDIR)/$(dir))

export DEPSDIR	:=	$(CURDIR)/$(BUILD)

CFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
CPPFILES	:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.cpp)))
SFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.s)))
BINFILES	:=	$(foreach dir,$(DATA),$(notdir $(wildcard $(dir)/*.*)))

ifneq ($(strip $(MUSIC)),)
	export AUDIOFILES	:=	$(foreach dir,$(notdir $(wildcard $(MUSIC)/*.*)),$(CURDIR)/$(MUSIC)/$(dir))
	BINFILES += soundbank.bin
endif

#---------------------------------------------------------------------------------
# use CXX for linking C++ projects, CC for standard C
#---------------------------------------------------------------------------------
ifeq ($(strip $(CPPFILES)),)
#---------------------------------------------------------------------------------
	export LD	:=	$(CC)
#---------------------------------------------------------------------------------
else
#---------------------------------------------------------------------------------
	export LD	:=	$(CXX)
#---------------------------------------------------------------------------------
endif
#---------------------------------------------------------------------------------

export OFILES_BIN := $(addsuffix .o,$(BINFILES))

export OFILES_SOURCES := $(CPPFILES:.cpp=.o) $(CFILES:.c=.o) $(SFILES:.s=.o)

export OFILES := $(OFILES_BIN) $(OFILES_SOURCES)

export HFILES := $(addsuffix .h,$(subst .,_,$(BINFILES)))

export INCLUDE	:=	$(foreach dir,$(INCLUDES),-iquote $(CURDIR)/$(dir)) \
					$(foreach dir,$(LIBDIRS),-I$(dir)/include) \
					-I$(CURDIR)/$(BUILD)

export LIBPATHS	:=	$(foreach dir,$(LIBDIRS),-L$(dir)/lib)

.PHONY: $(BUILD) clean

#---------------------------------------------------------------------------------
$(BUILD):
	@[ -d $@ ] || mkdir -p $@
	@$(MAKE)  BUILDDIR=`cd $(BUILD) && pwd`  --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile

.PHONY: package
package: $(BUILD)
	python3 scripts/package_air.py "$(OUTPUT).gba" "build-package/ezairkernel.bin" \
		$(if $(AIR_ASSETS),--assets "$(AIR_ASSETS)",--dssmm $(if $(AIR_UPSTREAM),--upstream "$(AIR_UPSTREAM)"))
	mkdir -p build-package/SYSTEM/PLUG
	bash scripts/build-satoru.sh ezflash build-package/satoru.gba
	cp build-package/satoru.gba build-package/SYSTEM/PLUG/gb.gba
	cp build-package/satoru.gba build-package/SYSTEM/PLUG/gbc.gba

# Image.bin framework: extract/edit/rebuild UI assets while preserving the
# pinned LX16/FPGA tail. Set AIR_ASSETS to a custom or upstream image.bin.
.PHONY: image-theme image-extract image-build image-verify
image-theme:
	python3 scripts/image_bin_tool.py theme \
		$(if $(AIR_UPSTREAM),--upstream "$(AIR_UPSTREAM)",) \
		--out "$(or $(AIR_IMAGE_OUT),build-image/image.bin)"

image-extract:
	python3 scripts/image_bin_tool.py extract \
		$(if $(AIR_ASSETS),--image "$(AIR_ASSETS)",) \
		$(if $(AIR_UPSTREAM),--upstream "$(AIR_UPSTREAM)",) \
		--out "$(or $(AIR_IMAGE_DIR),build-image/image)"

image-build:
	python3 scripts/image_bin_tool.py build \
		--dir "$(or $(AIR_IMAGE_DIR),build-image/image)" \
		$(if $(AIR_UPSTREAM),--upstream "$(AIR_UPSTREAM)",) \
		--out "$(or $(AIR_IMAGE_OUT),build-image/image.bin)"

image-verify:
	python3 scripts/image_bin_tool.py verify "$(or $(AIR_IMAGE_OUT),build-image/image.bin)"

#---------------------------------------------------------------------------------
clean:
	@echo clean ...
	@rm -fr $(BUILD) build-mgba build-package build-image $(TARGET).elf $(TARGET).gba


#---------------------------------------------------------------------------------
else

#---------------------------------------------------------------------------------
# main targets
#---------------------------------------------------------------------------------

$(OUTPUT).gba	:	$(OUTPUT).elf
	@$(OBJCOPY) -O binary $< $@
	@echo built ... $(notdir $@)
	@rom_size=$$(wc -c < "$@"); \
	if [ "$$rom_size" -gt "$(KERNEL_SIZE_LIMIT)" ]; then \
		rm -f "$@"; \
		echo "Kernel image exceeds the 1 MiB AIR asset boundary: $$rom_size bytes." >&2; \
		exit 1; \
	fi; \
	echo "Kernel image: $$rom_size bytes, $$(( $(KERNEL_SIZE_LIMIT) - rom_size )) bytes below the 1 MiB AIR asset boundary"
	@gbafix $@ -t$(GAME_TITLE) -c$(GAME_CODE) -m$(MAKER_CODE)

$(OUTPUT).elf	:	$(OFILES)

pocketnes.gba: $(CURDIR)/../scripts/build-pocketnes.sh FORCE
	bash "$<" "$@"

pocketnes.gba.lz: pocketnes.gba
	gbalzss --vram e "$<" "$@"

pocketnes_payload.o: pocketnes.gba.lz

image.gba: $(CURDIR)/../scripts/build-image.sh FORCE
	bash "$<" "$@"

image.gba.lz: image.gba
	gbalzss --vram e "$<" "$@"

image_payload.o: image.gba.lz

a26.gba: $(CURDIR)/../scripts/build-a26.sh FORCE
	bash "$<" "$@"

a26.gba.lz: a26.gba
	gbalzss --vram e "$<" "$@"

a26_payload.o: a26.gba.lz

pceadvance.gba: $(CURDIR)/../scripts/build-pceadvance.sh FORCE
	bash "$<" "$@"

pceadvance.gba.lz: pceadvance.gba
	gbalzss --vram e "$<" "$@"

pceadvance_payload.o: pceadvance.gba.lz

gbavid.gba: $(CURDIR)/../scripts/build-gbavid.sh FORCE
	bash "$<" "$@"

gbavid.gba.lz: gbavid.gba
	gbalzss --vram e "$<" "$@"

gbavid_payload.o: gbavid.gba.lz

s8gba.gba: $(CURDIR)/../scripts/build-s8gba.sh FORCE
	bash "$<" "$@"

s8gba.gba.lz: s8gba.gba
	gbalzss --vram e "$<" "$@"

s8gba_payload.o: s8gba.gba.lz

gbamp3.gba: $(CURDIR)/../scripts/build-gbamp3.sh FORCE
	bash "$<" "$@"

gbamp3.gba.lz: gbamp3.gba
	gbalzss --vram e "$<" "$@"

gbamp3_payload.o: gbamp3.gba.lz

gbatxt.gba: $(CURDIR)/../scripts/build-gbatxt.sh FORCE
	bash "$<" "$@"

gbatxt.gba.lz: gbatxt.gba
	gbalzss --vram e "$<" "$@"

gbatxt_payload.o: gbatxt.gba.lz

$(OFILES_SOURCES) : $(HFILES)

#---------------------------------------------------------------------------------
# The bin2o rule should be copied and modified
# for each extension used in the data directories
#---------------------------------------------------------------------------------

#---------------------------------------------------------------------------------
# rule to build soundbank from music files
#---------------------------------------------------------------------------------
soundbank.bin soundbank.h : $(AUDIOFILES)
#---------------------------------------------------------------------------------
	@mmutil $^ -osoundbank.bin -hsoundbank.h

#---------------------------------------------------------------------------------
# This rule links in binary data with the .bin extension
#---------------------------------------------------------------------------------
%.bin.o	%_bin.h :	%.bin
#---------------------------------------------------------------------------------
	@echo $(notdir $<)
	@$(bin2o)


-include $(DEPSDIR)/*.d
#---------------------------------------------------------------------------------------
endif
#---------------------------------------------------------------------------------------

.PHONY: FORCE
FORCE:
