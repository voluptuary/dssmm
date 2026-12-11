#---------------------------------------------------------------------------------
# Clear the implicit built in rules
#---------------------------------------------------------------------------------
.SUFFIXES:
#---------------------------------------------------------------------------------

ifeq ($(strip $(DEVKITARM)),)
$(error "Please set DEVKITARM in your environment. export DEVKITARM=<path to>devkitARM")
endif

GAME_TITLE		:=	NGPGBA
GAME_CODE		:=	NGPE
MAKER_CODE		:=	00

include $(DEVKITARM)/gba_rules

#---------------------------------------------------------------------------------
# TARGET is the name of the output, if this ends with _mb a multiboot image is generated
# BUILD is the directory where object files & intermediate files will be placed
# SOURCES is a list of directories containing source code
# INCLUDES is a list of directories containing extra header files
# DATA is a list of directories containing binary files
# GRAPHICS is a list of directories containing files to be processed by grit
# All directories are relative to this makefile
#---------------------------------------------------------------------------------
TARGET		:= $(notdir $(CURDIR))
BUILD		:= build
SOURCES		:=	source \
				source/Shared \
				source/Shared/ECL \
				source/TLCS900H \
				source/ARMZ80 \
				source/K2GE \
				source/SN76496 \
				source/NGPFlash
DATA		:=	data
INCLUDES	:=	include
GRAPHICS	:=	graphics \

#---------------------------------------------------------------------------------
# options for code generation
#---------------------------------------------------------------------------------
ARCH	:=	-mthumb -mthumb-interwork -march=armv4t -mcpu=arm7tdmi -mtune=arm7tdmi
FLAGS	:=	-DGBA -DZ80_FAST -DSN_NGP

ifeq ($(DEBUG),1)
	CFLAGS	:=	-gdwarf-2 -Wall -ffast-math $(ARCH)
else
	CFLAGS	:=	-g -Wall -O3 -fomit-frame-pointer -ffast-math $(ARCH)
endif

# MB builds run entirely from EWRAM, so size matters more than the last
# bit of speed: optimize for size and let --gc-sections drop dead code.
ifneq ($(filter %_mb,$(OUTPUT)),)
	CFLAGS	:=	-g -Wall -Os -fomit-frame-pointer -ffunction-sections -fdata-sections -DFLASH_OVERLAY_SCRATCH $(ARCH)
endif

CFLAGS	+=	$(INCLUDE) $(FLAGS)

CXXFLAGS	:=	$(CFLAGS) -fno-rtti -fno-exceptions

ASFLAGS	:=	-g $(ARCH) $(INCLUDE) $(FLAGS)

# The MB RAM layout has no room for a separate 32K flash overlay, so MB
# builds alias the overlay onto SCRATCH_BUFF (BUFFER1) instead: the SRAM
# save-state paths that use BUFFER1 are inert in MB plugin mode and are
# hard-disabled under FLASH_OVERLAY_SCRATCH (see SRAMHandler.c, Cart.s).
# Cart builds keep a dedicated overlay allocation. (Hardware: the MB
# build without any overlay still failed Sonic's save check, so the
# overlay is required in both layouts.)
ifneq ($(filter %_mb,$(OUTPUT)),)
ASFLAGS	+=	-DFLASH_OVERLAY_SCRATCH
endif
LDFLAGS	=	-g $(ARCH) -Wl,-Map,$(notdir $@).map

#---------------------------------------------------------------------------------
# path to tools - this can be deleted if you set the path to the toolchain in windows
#---------------------------------------------------------------------------------
export PATH		:=	$(DEVKITARM)/bin:$(PATH)

#---------------------------------------------------------------------------------
# any extra libraries we wish to link with the project
#---------------------------------------------------------------------------------
LIBS	:= -lgba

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

#---------------------------------------------------------------------------------
# automatically build a list of object files for our project
#---------------------------------------------------------------------------------
CFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
CPPFILES	:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.cpp)))
SFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.s)))
BINFILES	:=	$(foreach dir,$(DATA),$(notdir $(wildcard $(dir)/*.*)))
PNGFILES	:=	$(foreach dir,$(GRAPHICS),$(notdir $(wildcard $(dir)/*.png)))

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

export OFILES	:=	$(addsuffix .o,$(BINFILES)) \
					$(PNGFILES:.png=.o) \
					$(BMPFILES:.bmp=.o) \
					$(CPPFILES:.cpp=.o) $(CFILES:.c=.o) $(SFILES:.s=.o)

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
	@$(MAKE) BUILDDIR=`cd $(BUILD) && pwd` --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile

all	: $(BUILD)
#---------------------------------------------------------------------------------
clean:
	@echo clean ...
	@rm -fr $(BUILD) $(TARGET).elf $(TARGET).gba

#---------------------------------------------------------------------------------
else

DEPENDS	:=	$(OFILES:.o=.d)

# grit-generated headers must exist before any compilation that
# includes them. Without this, clean parallel builds race grit
# against the C compiles and fail intermittently (same fix as s8gba).
$(CFILES:.c=.o) $(CPPFILES:.cpp=.o) $(SFILES:.s=.o) : $(PNGFILES:.png=.h) $(BMPFILES:.bmp=.h)

#---------------------------------------------------------------------------------
# main targets
#---------------------------------------------------------------------------------
# Multiboot (MB) builds (TARGET ending _mb) link with the repository
# gba_mb.ld; cartridge builds link with the repository gba_cart.ld via
# gba_cart.specs (newlib malloc/reent data in EWRAM; stack assert).
$(OUTPUT).gba	:	$(OUTPUT).elf
	$(SILENTCMD)$(OBJCOPY) -O binary $< $@
	@echo built ... $(notdir $@)
	$(SILENTCMD)gbafix $@ -t$(GAME_TITLE) -c$(GAME_CODE) -m$(MAKER_CODE)
	python3 ../patch-crt0.py $@

$(OUTPUT).elf	:	$(OFILES)

ifneq ($(filter %_mb,$(OUTPUT)),)
$(OUTPUT).elf	:	$(OFILES)
	$(SILENTMSG) linking multiboot
	$(ADD_COMPILE_COMMAND) end
	$(SILENTCMD)$(LD) -specs=../gba_mb.specs $(LDFLAGS) $(OFILES) $(LIBPATHS) $(LIBS) -o $@
endif
ifeq ($(filter %_mb,$(OUTPUT)),)
$(OUTPUT).elf	:	$(OFILES)
	$(SILENTMSG) linking cartridge
	$(ADD_COMPILE_COMMAND) end
	$(SILENTCMD)$(LD) -specs=../gba_cart.specs $(LDFLAGS) $(OFILES) $(LIBPATHS) $(LIBS) -o $@
endif


#---------------------------------------------------------------------------------
# The bin2o rule should be copied and modified
# for each extension used in the data directories
#---------------------------------------------------------------------------------

#---------------------------------------------------------------------------------
# This rule links in binary data with the .bin extension
#---------------------------------------------------------------------------------
%.bin.o	:	%.bin
#---------------------------------------------------------------------------------
	@echo $(notdir $<)
	@$(bin2o)


#---------------------------------------------------------------------------------
%.s %.h	: %.png %.grit
#---------------------------------------------------------------------------------
	grit $< -fts -o$*

-include $(DEPENDS)

#---------------------------------------------------------------------------------------
endif
#---------------------------------------------------------------------------------------
