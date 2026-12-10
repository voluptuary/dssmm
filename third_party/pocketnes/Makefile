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

%_mb.elf:
	@echo linking multiboot CUSTOM
	@$(LD) $(LDFLAGS) -specs=../src/gba_mb_my.specs $(OFILES) $(LIBPATHS) $(LIBS) -o $@
%.elf:
	@echo linking cartridge CUSTOM
	@$(LD)  $(LDFLAGS) -specs=../src/gba_my.specs $(OFILES) $(LIBPATHS) $(LIBS) -o $@

#-------



#---------------------------------------------------------------------------------
# TARGET is the name of the output, if this ends with _mb generates a multiboot image
# BUILD is the directory where object files & intermediate files will be placed
# SOURCES is a list of directories containing source code
# INCLUDES is a list of directories containing extra header files
#---------------------------------------------------------------------------------
TARGET		:=	pocketnes
BUILD		:=	build
SOURCES		:=	src
MAPPERS		:=	src/mappers
INCLUDES	:=	

#---------------------------------------------------------------------------------
# options for code generation
#---------------------------------------------------------------------------------
ARCH	:=	-mthumb -mthumb-interwork

CFLAGS	:=	-g -Wall -Os\
			-mcpu=arm7tdmi -mtune=arm7tdmi\
 			-fomit-frame-pointer\
			-ffast-math \
			-std=gnu99 \
			$(ARCH)

CFLAGS	+=	$(INCLUDE)


CXXFLAGS := $(CFLAGS) \
 			-fno-rtti -fno-exceptions

ASFLAGS	:=	$(ARCH)
LDFLAGS	=	-g $(ARCH) -Wl,-Map,$(notdir $@).map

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

export VPATH	:=	$(foreach dir,$(SOURCES),$(CURDIR)/$(dir)) $(foreach dir,$(MAPPERS),$(CURDIR)/$(dir))
export PATH	:=	$(DEVKITARM)/bin:$(PATH)
export DEPSDIR	:=	$(CURDIR)/$(BUILD)

#---------------------------------------------------------------------------------
# automatically build a list of object files for our project
#---------------------------------------------------------------------------------
# Pinned source lists (order matters: it is the link order and therefore
# part of the binary). Do not replace with $(wildcard): GNU make's glob
# sort order differs between host make (C locale, ASCII) and the
# devkitPro container make (locale collation), which permutes mapper
# objects and changes pocketnes.gba bytes. This order reproduces the
# shipped v9.99 binary byte-for-byte with the vendored offline
# devkitARM — the only supported build method in this repository
# (do not build via Docker). When adding a file, insert it in this
# list and re-verify the hash in scripts/build-all-plugins.sh.
CFILES		:= bigchr.c cache.c cheat.c crash.c disasm.c interrupt.c loadcart.c main.c mbclient.c minilzo.c \
	new_speed_hack.c pocketnes_text.c rommenu.c savestate2.c spritecache.c sram.c ui.c
CPPFILES	:=
SFILES		:= 6502.s apack.s bindata.s cart.s cf.s chrram.s dac.s deferred_calls.s ifokay.s \
	interruptdispatcher.s io.s link.s memcopy.s memory.s mem.s ppu.s sound.s speedhack_asm.s timeout.s \
	visoly.s waitcnt.s konami.s map023771.s map105.s map113.s map114.s map1166.s map151.s map15.s map163.s \
	map16.s map17.s map184.s map18.s map19.s map1.s map211.s map2125.s map225.s map228.s map22.s map232.s \
	map23.s map2426.s map28.s map30.s map32.s map33.s map34.s map37.s map38.s map40.s map41.s map42.s map4.s \
	map5.s map64.s map65.s map67.s map68.s map69.s map70152.s map72.s map73.s map75.s map76.s map77.s map78.s \
	map79.s map80.s map82.s map85.s map86.s map87.s map88.s map89.s map92.s map93.s map94.s map97.s map99.s \
	map9.s
#SFILES		:=	all.s $(foreach dir,$(MAPPERS),$(notdir $(wildcard $(dir)/*.s)))
#SFILES		:=	$(foreach dir,$(MAPPERS),$(notdir $(wildcard $(dir)/*.S)))
#SFILES		:=	all.s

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

export OFILES	:= $(CPPFILES:.cpp=.o) $(CFILES:.c=.o) $(SFILES:.s=.o)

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
	@# SuperCard/SuperFW: the cart can't run at 3/1 wait states, so only set_fast_waitstates
	@# (src/waitcnt.s) may set WAITCNT, after checking the cart can take it. See CLAUDE.md.
	@# Any mention of WAITCNT, its address (also as an offset from REG_BASE, #0x204) or the
	@# fast setting stops the build, except in waitcnt.s and on lines marked waitcnt-ok.
	@if grep -rnE 'WAITCNT|0x0?4000204|0x4317|#(0x204|516)\]' $(CURDIR)/src --include='*.[chsS]' | grep -v '/src/waitcnt\.s:' | grep -v 'waitcnt-ok'; then \
		echo "error: WAITCNT set outside src/waitcnt.s (breaks SuperCard/SuperFW, see CLAUDE.md)"; exit 1; fi
	@make --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile

all	: $(BUILD)
#---------------------------------------------------------------------------------
semiclean:
	@echo deleting intermediate files...
	@rm -fr $(BUILD) $(TARGET).elf

clean: semiclean
	@echo deleting main binary
	@rm -f $(TARGET).gba
	$(MAKE) -C . -f Makefile_mb clean

#---------------------------------------------------------------------------------
else

DEPENDS	:=	$(OFILES:.o=.d)

#%.o	:	%.lz77
#	@echo $(notdir $<)
#	@$(bin2o)
#
#%.o	:	%.bin
#	@echo $(notdir $<)
#	@$(bin2o)


#---------------------------------------------------------------------------------
# main targets
#---------------------------------------------------------------------------------
$(OUTPUT).gba	:	$(OUTPUT).elf

$(OUTPUT).elf	:	$(OFILES) gba_crt0_my.o gba_cart_my.ld

#rule for building Multiboot version first so that bindata.s can be built
bindata.o: bindata.s ../pocketnes_mb.gba font2.lz77 fontpal.bin

../pocketnes_mb.gba :
	$(MAKE) -C .. -f Makefile_mb

-include $(DEPENDS)

%.gba: %.elf
	@$(OBJCOPY) -O binary $< $@
	@echo built ... $(notdir $@)
	@gbafix $@ -cPNES -tPocketNES

#---------------------------------------------------------------------------------
endif
#---------------------------------------------------------------------------------
