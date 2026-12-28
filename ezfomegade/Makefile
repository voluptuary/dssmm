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
TARGET		:= $(notdir $(CURDIR))
# Preserve the published 8.3.2 header independently of the checkout directory.
export GAME_TITLE := dssmm-releas
BUILD		:= build
SOURCES		:= source source/ff15
INCLUDES	:= include source/ff15 images
DATA		:=
MUSIC		:=

#---------------------------------------------------------------------------------
# options for code generation
#---------------------------------------------------------------------------------
ARCH	:=	-mthumb -mthumb-interwork

CFLAGS	:=	-g -Wall -O\
		-mcpu=arm7tdmi -mtune=arm7tdmi\
 		-fomit-frame-pointer\
		-ffast-math \
		-ffunction-sections -fdata-sections \
		$(ARCH)

CFLAGS	+=	$(INCLUDE) -DDSSMM_BUILD_STAMP
ifneq ($(strip $(PREVIEW_SCENE)),)
CFLAGS += -DPREVIEW_SCENE=$(PREVIEW_SCENE)
PREVIEW_EXTRA_LDFLAGS := $(PREVIEW_LAUNCH_FLAGS)
endif
ifneq ($(strip $(PREVIEW_THEME_INDEX)),)
CFLAGS += -DPREVIEW_THEME_INDEX=$(PREVIEW_THEME_INDEX)
endif
ifneq ($(strip $(PREVIEW_DARK)),)
CFLAGS += -DPREVIEW_DARK=$(PREVIEW_DARK)
endif
ifeq ($(strip $(PREVIEW_NOR_MOCK)),1)
CFLAGS += -DDSSMM_NOR_MOCK
endif
ifeq ($(strip $(BOOT_HARNESS_RELOC)),1)
# Boot-pipeline harness only (scripts/build-boot-harness.py): relocate the
# PSRAM directory index into a small EWRAM array mGBA can model. Never set
# for production builds; the 8-file cap also bounds the relocated buffer.
CFLAGS += -DDSSMM_BOOT_HARNESS_PSRAM_RELOC -DDSSMM_BOOT_MAX_FILES=8
endif

CXXFLAGS	:=	$(CFLAGS) -fno-rtti -fno-exceptions

ASFLAGS	:=	-g $(ARCH)
# Keep the user stack out of IWRAM .data and leave a bounded heap in EWRAM.
GBA_USER_STACK_TOP := 0x0203F000
GBA_HEAP_END := 0x0203C000
LDFLAGS	=	-g $(ARCH) -Wl,-Map,$(notdir $*.map) \
		-Wl,--gc-sections \
		-Wl,--defsym,__sp_usr=$(GBA_USER_STACK_TOP) \
		-Wl,--defsym,__eheap_end=$(GBA_HEAP_END) $(PREVIEW_EXTRA_LDFLAGS)
KERNEL_SIZE_LIMIT := 2097152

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

#---------------------------------------------------------------------------------
clean:
	@echo clean ...
	@rm -fr $(BUILD) $(TARGET).elf $(TARGET).gba


#---------------------------------------------------------------------------------
else

#---------------------------------------------------------------------------------
# main targets
#---------------------------------------------------------------------------------

$(OUTPUT).gba	:	$(OUTPUT).elf
	$(SILENTCMD)$(OBJCOPY) -O binary $< $@
	@echo built ... $(notdir $@)
	$(SILENTCMD)gbafix $@ -t$(GAME_TITLE) -c$(GAME_CODE) -m$(MAKER_CODE)
	@rom_size=$$(wc -c < "$@"); \
	if [ "$$rom_size" -gt "$(KERNEL_SIZE_LIMIT)" ]; then \
		rm -f "$@"; \
		echo "Kernel image exceeds the 2 MiB compatibility limit: $$rom_size bytes." >&2; \
		exit 1; \
	fi; \
	echo "Kernel image: $$rom_size bytes, $$(( $(KERNEL_SIZE_LIMIT) - rom_size )) bytes below the 2 MiB limit"

$(OUTPUT).elf	:	$(OFILES)

$(filter ezkernelnew.o native-launch-preview.o native-menu-%.o,$(OFILES_SOURCES)): dssmm-build.h

dssmm-build.h: FORCE
	@number=$$(git -C "$(dir $(OUTPUT))" rev-list --count HEAD 2>/dev/null || printf 'unknown'); \
	printf '#define DSSMM_BUILD_TEXT "%s"\n' "$$number" > "$@.tmp"; \
	if cmp -s "$@.tmp" "$@"; then rm -f "$@.tmp"; else mv "$@.tmp" "$@"; fi

satoru.gba: $(dir $(OUTPUT))scripts/build-satoru.sh FORCE
	bash "$<" ezflash "$@"

satoru.gba.lz: satoru.gba
	gbalzss --vram e "$<" "$@"

satoru_payload.o: satoru.gba.lz

pocketnes.gba: $(dir $(OUTPUT))scripts/build-pocketnes.sh FORCE
	bash "$<" "$@"

pocketnes.gba.lz: pocketnes.gba
	gbalzss --vram e "$<" "$@"

pocketnes_payload.o: pocketnes.gba.lz

image.gba: $(dir $(OUTPUT))scripts/build-image.sh FORCE
	bash "$<" "$@"

image.gba.lz: image.gba
	gbalzss --vram e "$<" "$@"

image_payload.o: image.gba.lz

gbavid.gba: $(dir $(OUTPUT))scripts/build-gbavid.sh FORCE
	bash "$<" "$@"

gbavid.gba.lz: gbavid.gba
	gbalzss --vram e "$<" "$@"

gbavid_payload.o: gbavid.gba.lz

a26.gba: $(dir $(OUTPUT))scripts/build-a26.sh FORCE
	bash "$<" "$@"

a26.gba.lz: a26.gba
	gbalzss --vram e "$<" "$@"

a26_payload.o: a26.gba.lz

pceadvance.gba: $(dir $(OUTPUT))scripts/build-pceadvance.sh FORCE
	bash "$<" "$@"

pceadvance.gba.lz: pceadvance.gba
	gbalzss --vram e "$<" "$@"

pceadvance_payload.o: pceadvance.gba.lz

s8gba.gba: $(dir $(OUTPUT))scripts/build-s8gba.sh FORCE
	bash "$<" "$@"

s8gba.gba.lz: s8gba.gba
	gbalzss --vram e "$<" "$@"

s8gba_payload.o: s8gba.gba.lz

ngpgba.gba: $(dir $(OUTPUT))scripts/build-ngpgba.sh FORCE
	bash "$<" "$@"

ngpgba.gba.lz: ngpgba.gba
	gbalzss --vram e "$<" "$@"

ngpgba_payload.o: ngpgba.gba.lz

gbamp3.gba: $(dir $(OUTPUT))scripts/build-gbamp3.sh FORCE
	bash "$<" "$@"

gbamp3.gba.lz: gbamp3.gba
	gbalzss --vram e "$<" "$@"

gbamp3_payload.o: gbamp3.gba.lz

gbatxt.gba: $(dir $(OUTPUT))scripts/build-gbatxt.sh FORCE
	bash "$<" "$@"

gbatxt.gba.lz: gbatxt.gba
	gbalzss --vram e "$<" "$@"

gbatxt_payload.o: gbatxt.gba.lz

# Keep launcher size bounded; hot animation routines select their own optimisation.
ezkernelnew.o: CFLAGS += -Os
ifneq ($(LOAD_PROFILE),)
CFLAGS += -DDSSMM_LOAD_PROFILE
endif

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
