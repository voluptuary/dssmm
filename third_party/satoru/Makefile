MAKEFILE	:=	Makefile 

#---------------------------------------------------------------------------------
# Clear the implicit built in rules
#---------------------------------------------------------------------------------
.SUFFIXES:
#---------------------------------------------------------------------------------
ifeq ($(strip $(DEVKITARM)),)
$(error "Please set DEVKITARM in your environment. export DEVKITARM=<path to>devkitARM)
endif


include $(DEVKITARM)/gba_rules

#--------
# Overrides for default rules

#%.o: %.s
#	@echo $(notdir $<)
#	$(CC) -MMD -MP -MF $(DEPSDIR)/$*.d -x assembler-with-cpp $(ASFLAGS) -c $< -o $@
#
#%.o: %.S
#	@echo $(notdir $<)
#	$(CC) -MMD -MP -MF $(DEPSDIR)/$*.d -x assembler-with-cpp $(ASFLAGS) -c $< -o $@

#OBJCOPY		:=	$(OBJCOPY) -R.pad

# We override the specs file because the default crt0 always clears EWRAM, and we don't want this.
# when DevKitArm changes the specs files, change the copy in the project too!

%.elf:
	@echo linking cartridge CUSTOM
	@$(LD)  $(LDFLAGS) -specs=../src/gba_my.specs $(OFILES) $(LIBPATHS) $(LIBS) -o $@

#-------



#---------------------------------------------------------------------------------
# TARGET is the name of the output
# BUILD is the directory where object files & intermediate files will be placed
# SOURCES is a list of directories containing source code
# INCLUDES is a list of directories containing extra header files
# Universal DSSMM plugin builds:
#   make VARIANT=ezflash   -> build_ezflash/satoru_ezflash.gba
#   make VARIANT=supercard -> build_supercard/satoru_supercard.gba
# VARIANT selects a flash cart build: ezo (EZ-Flash Omega), ezode (Omega Definitive Edition), everdrive
# (EverDrive GBA: clock always on), everdrive_tilt (experimental: the same, and the EverDrive GBA
# Pro's tilt sensor for the MBC7 games; not tested on hardware), superchis (SuperChis / SuperCard with SuperFW:
# the standard build, clock detected, but the ROM wait states stay as they are:
# SLOW_ROM_CART), rumble (rumble also on GPIO pin 3) or
# batteryless_carts (repro carts without a save battery: SRAM kept in the flash ROM, batteryless.c;
# only this build has that code)
#---------------------------------------------------------------------------------
# GAMECODE sets the 4-character game code in the ROM header: SATR in every build (up to v0.9-rc1
# GMBC, Goomba Color's code, and RTCX in the EverDrive build).
# Flash carts and emulators may pick the save type by it: test another one on your carts before
# using it, and pick one no commercial GBA game uses. Given on the command line, it also names the
# output (satoru_XXXX.gba).
#---------------------------------------------------------------------------------
GAMECODE	?=	SATR
ifneq ($(words $(subst  , ,$(GAMECODE))) $(shell printf '%s' '$(GAMECODE)' | wc -c | tr -d ' '),1 4)
$(error GAMECODE must be 4 characters, not "$(GAMECODE)")
endif
GAMECODE_SUFFIX	:=	$(if $(filter command line,$(origin GAMECODE)),_$(GAMECODE))
TARGET		:=	satoru$(if $(VARIANT),_$(VARIANT))$(GAMECODE_SUFFIX)
BUILD		:=	build$(if $(VARIANT),_$(VARIANT))
SOURCES		:=	src
INCLUDES	:=

#---------------------------------------------------------------------------------
# options for code generation
#---------------------------------------------------------------------------------
ARCH	:=	-mthumb -mthumb-interwork

CFLAGS	:=	-g -Wall -Os\
			-mcpu=arm7tdmi -mtune=arm7tdmi\
 			-fomit-frame-pointer\
			-ffast-math \
			-std=c99 \
			$(ARCH)

CFLAGS	+=	$(INCLUDE)

CXXFLAGS := $(CFLAGS) \
 			-fno-rtti -fno-exceptions

ASFLAGS	:=	$(ARCH)
LDFLAGS	=	-g $(ARCH) -Wl,-Map,$(notdir $@).map -Wl,--no-warn-rwx-segments -Wl,--emit-relocs

ifeq ($(VARIANT),ezflash)
VARIANTDEFS	:=	-DEZFLASH_OMEGA_BUILD -DEZFLASH_DE_BUILD=1 -DRUMBLE_GPIO_BUILD=1
else ifeq ($(VARIANT),supercard)
# SuperCard SDRAM cannot run at the fast ROM wait states rom_speed() (main.c)
# tests for; upstream's superchis variant sets the same define. Without it the
# build white-screen-hangs on SuperChis hardware.
VARIANTDEFS	:=	-DSLOW_ROM_CART=1
else ifeq ($(VARIANT),ezo)
VARIANTDEFS	:=	-DEZFLASH_OMEGA_BUILD
else ifeq ($(VARIANT),ezode)
VARIANTDEFS	:=	-DEZFLASH_OMEGA_BUILD -DEZFLASH_DE_BUILD=1 -DRUMBLE_GPIO_BUILD=1
else ifeq ($(VARIANT),everdrive)
VARIANTDEFS	:=	-DRTC_ALWAYS_ON=1
else ifeq ($(VARIANT),everdrive_tilt)
VARIANTDEFS	:=	-DRTC_ALWAYS_ON=1 -DEVERDRIVE_TILT=1
else ifeq ($(VARIANT),superchis)
VARIANTDEFS	:=	-DSLOW_ROM_CART=1
else ifeq ($(VARIANT),superfw)
# SuperFW SD/Lite lane: SuperCard-family wait states, no cheat DB/menu.
VARIANTDEFS	:=	-DSLOW_ROM_CART=1
CHEATS		?=	0
else ifeq ($(VARIANT),rumble)
VARIANTDEFS	:=	-DRUMBLE_GPIO_BUILD=1
else ifeq ($(VARIANT),batteryless_carts)
VARIANTDEFS	:=	-DFLASHCART=1
else ifneq ($(VARIANT),)
$(error Unknown VARIANT "$(VARIANT)": use ezflash, supercard, superfw, ezo, ezode, everdrive, everdrive_tilt, superchis, rumble or batteryless_carts)
endif

# Optional feature overrides for the DSSMM lanes (and any cart without a
# clock): make ... RTCSUPPORT=0 builds without the clock menu/handling.
ifdef RTCSUPPORT
VARIANTDEFS	+=	-DRTCSUPPORT=$(RTCSUPPORT)
endif
# Optional cheat database/menu. The superfw variant defaults to 0.
CHEATS	?=	1
VARIANTDEFS	+=	-DCHEATS=$(CHEATS)

CFLAGS	+=	$(VARIANTDEFS)
ASFLAGS	+=	$(VARIANTDEFS)

#---------------------------------------------------------------------------------
# path to tools - this can be deleted if you set the path in windows
#---------------------------------------------------------------------------------
export PATH		:=	$(DEVKITARM)/bin:$(PATH)

#---------------------------------------------------------------------------------
# any extra libraries we wish to link with the project
#---------------------------------------------------------------------------------
LIBS	:=	-lgba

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

export VPATH	:=	$(foreach dir,$(SOURCES),$(CURDIR)/$(dir))
export PATH	:=	$(DEVKITARM)/bin:$(PATH)
export DEPSDIR	:=	$(CURDIR)/$(BUILD)

#---------------------------------------------------------------------------------
# automatically build a list of object files for our project
#---------------------------------------------------------------------------------
CFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
ifneq ($(VARIANT),batteryless_carts)
CFILES		:=	$(filter-out batteryless.c,$(CFILES))	# only that build has it
endif
CFILES		:=	$(filter-out fsblink.c,$(CFILES))	# (behind the others, see OFILES)
CPPFILES	:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.cpp)))
SFILES		:=	all.s
DATA1		:=	font.lz77
ifeq ($(CHEATS),1)
DATA2		:=	designs.bin cheatdb.bin
else
DATA2		:=	designs.bin
endif
DATA3		:=	#../satoru_mb.gba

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

# fsblink.o last: the veneers the linker makes in the IWRAM keep their places
export OFILES	:= $(CPPFILES:.cpp=.o) $(CFILES:.c=.o) $(SFILES:.s=.o) $(addsuffix .o,$(DATA1) $(DATA2) $(DATA3)) fsblink.o

#---------------------------------------------------------------------------------
# build a list of include paths
#---------------------------------------------------------------------------------
export INCLUDE	:=	$(foreach dir,$(INCLUDES),-I$(CURDIR)/$(dir)) \
					$(foreach dir,$(LIBDIRS),-I$(dir)/include) \
					-I$(CURDIR)/$(BUILD)

#---------------------------------------------------------------------------------
# build a list of library paths
#---------------------------------------------------------------------------------
export LIBPATHS	:=	$(foreach dir,$(LIBDIRS),-L$(dir)/lib)

.PHONY: $(BUILD) clean

#---------------------------------------------------------------------------------
$(BUILD):
	@[ -d $@ ] || mkdir -p $@
	@make --no-print-directory -C $(BUILD) -f $(CURDIR)/$(MAKEFILE)

all	: $(BUILD)

#---------------------------------------------------------------------------------
# playable ROMs: the emulator followed by Game Boy ROMs, each padded (or cut) to the size its header
# declares, as the emulator finds the next game by that size; with several games it shows a menu
#   make game.gbc [OUT=name.gba]                -> game.gba (here)
#   make a.gbc b.gb c.gbc [OUT=name.gba]        -> compilation.gba, games in this order
# (make splits its arguments at spaces: rename such files, or cat satoru.gba "my game.gbc" > out.gba)
#---------------------------------------------------------------------------------
ROMS	:=	$(filter %.gb %.gbc %.GB %.GBC,$(MAKECMDGOALS))
ifneq ($(ROMS),)
ROMOUT	:=	$(if $(OUT),$(OUT),$(if $(word 2,$(ROMS)),compilation.gba,$(basename $(notdir $(ROMS))).gba))
.PHONY: $(ROMS) romfile
$(ROMS): romfile
	@:
romfile: $(BUILD)
	@out="$(ROMOUT)"; cp $(TARGET).gba "$$out.tmp"; n=0; \
	for f in $(ROMS); do \
		if [ ! -f "$$f" ]; then rm "$$out.tmp"; echo "$$f: no such file"; exit 1; fi; \
		if [ "$$(od -An -tx1 -j 260 -N4 "$$f" | tr -d ' \n')" != "ceed6666" ]; then \
			rm "$$out.tmp"; echo "$$f: not a Game Boy ROM (no header)"; exit 1; fi; \
		code=$$(od -An -tu1 -j 328 -N1 "$$f" | tr -d ' \n'); type=$$(od -An -tu1 -j 327 -N1 "$$f" | tr -d ' \n'); \
		have=$$(wc -c < "$$f" | tr -d ' '); odd=0; \
		case " 0 1 2 3 5 6 8 9 11 12 13 15 16 17 18 19 21 22 23 25 26 27 28 29 30 32 34 252 253 254 255 " in *" $$type "*) ;; *) odd=1;; esac; \
		if [ $$type -eq 0 ] && [ $$have -gt 32768 ] && [ "$$(od -An -tx1 -j 308 -N26 "$$f" | tr -d ' \n')" = "00000000000000000000000000000000000000000000000000e7" ]; then odd=1; fi; \
		if [ $$odd = 1 ]; then size=$$(( (have + 32767) / 32768 * 32768 )); else \
		if [ "$$code" -gt 8 ]; then rm "$$out.tmp"; echo "$$f: unsupported ROM size code $$code"; exit 1; fi; \
		size=$$((32768 << code)); fi; \
		head -c $$size "$$f" >> "$$out.tmp"; \
		if [ $$have -lt $$size ]; then head -c $$((size - have)) /dev/zero >> "$$out.tmp"; fi; \
		n=$$((n + 1)); \
	done; \
	total=$$(wc -c < "$$out.tmp" | tr -d ' '); \
	if [ $$total -gt 33554432 ]; then rm "$$out.tmp"; echo "too big for a GBA cart: $$total bytes, 32MB at most"; exit 1; fi; \
	mv "$$out.tmp" "$$out"; if [ $$n -gt 1 ]; then echo "built $$out: $$n games"; else echo "built $$out"; fi
endif
#---------------------------------------------------------------------------------
semiclean:
	@echo deleting intermediate files...
	@rm -fr $(BUILD) $(TARGET).elf

clean: semiclean
	@echo deleting main binary
	@rm -f $(TARGET).gba

#---------------------------------------------------------------------------------
else

DEPENDS	:=	$(OFILES:.o=.d)

%.lz77.o	:	%.lz77
	@echo $(notdir $<)
	@$(bin2o)

%.bin.o	:	%.bin
	@echo $(notdir $<)
	@$(bin2o)

%.gba.o	:	%.gba
	@echo $(notdir $<)
	@$(bin2o)


#---------------------------------------------------------------------------------
# main targets
#---------------------------------------------------------------------------------
$(OUTPUT).gba	:	$(OUTPUT).elf

$(OUTPUT).elf	:	$(OFILES)	gba_crt0_my.o

-include $(DEPENDS)

#replacement rule for gbafix
#---------------------------------------------------------------------------------
%.gba: %.elf
	@$(OBJCOPY) -O binary $< $@
	@echo CUSTOM built ... $(notdir $@)
	@echo gbafix $@ -t SATORU -c $(GAMECODE)
	@gbafix $@ "-tSATORU" "-c$(GAMECODE)"

#---------------------------------------------------------------------------------
endif
#---------------------------------------------------------------------------------
