/* Original project: Satoru by Excalica, GPL-2.0, see LICENSE. DSSMM modification: refresh to Merkin’s Mix v1.13 while retaining the established per-card build configuration. Date: 2026-12-18. */
#ifndef __CONFIG_H__
#define __CONFIG_H__

#define GCC 1

#ifndef SRAM_SIZE
#define SRAM_SIZE 64
#endif

#define VERSION "v1.20"

//#define LITTLESOUNDDJ 0
//Little Sound DJ Hack requires M3/G6/Supercard

//DEFAULT settings
#define RTCSUPPORT 1
#define SPLASH 1
#define CARTSRAM 1
#define USETRIM 1
#define MOVIEPLAYER 0
#define MOVIEPLAYERDEBUG 0
#define RUMBLE 1
#ifndef FLASHCART
#define FLASHCART 0		//batteryless saving to flash ROM (make VARIANT=batteryless_carts only)
#endif
#define RESIZABLE 0
#define POGOSHELL 1
#define VISOLY 1
#define SHANTAE_HACK 1
#define REDUCED_FONT 1
#define FAST_LDI_HL_A 1
#define EARLY_LINE_0 1
#define SPEEDHACKS_NEW 1
#define LCD_HACKS 1
#define LCD_HACKS_ACCURATE 1
#define LCD_HACKS_ACCURATE_DIV 1
#define JOYSTICK_READ_HACKS 0
#define PERF_PROFILE 0	//debug: TM1 IRQ samples the interrupted PC into perf_samples (ring buffer)
#define PERF_PROFILE_PERIOD 4099	//GBA cycles between samples
#define PERF_COUNTER 0	//debug: TM2+TM3 count GBA cycles, latched into perf_cycles every GB frame
//EZFLASH_OMEGA_BUILD and EZFLASH_DE_BUILD are set by make VARIANT=ezo or VARIANT=ezode
#ifndef EZFLASH_DE_BUILD
#define EZFLASH_DE_BUILD 0
#endif
//SLOW_ROM_CART is set by make VARIANT=superchis: the cart's memory is too slow for the ROM wait states
//games use (its loaders patch them not to set WAITCNT), so rom_speed (main.c) leaves them alone
#ifndef SLOW_ROM_CART
#define SLOW_ROM_CART 0
#endif
//RTC_ALWAYS_ON is set by make VARIANT=everdrive: the cart's clock is assumed instead of detected
#ifndef RTC_ALWAYS_ON
#define RTC_ALWAYS_ON 0
#endif
//RUMBLE_GPIO_BUILD is set by make VARIANT=rumble: rumble also on GPIO pin 3 (from MiGoomba's build for Maelle)
//EVERDRIVE_TILT is set by make VARIANT=everdrive_tilt (experimental, not tested on hardware): the EverDrive GBA Pro's tilt sensor, when switched on
//for the ROM in its menu (Configure), tilts MBC7 games (mbc7.c), and GBA SRAM is then 32KB (sram.c)
#ifndef EVERDRIVE_TILT
#define EVERDRIVE_TILT 0
#endif
#ifndef RUMBLE_GPIO_BUILD
#define RUMBLE_GPIO_BUILD 0
#endif

#ifdef _GBAMP_VERSION
	#define RTCSUPPORT 0
	#define CARTSRAM 0
	#define MOVIEPLAYER 1
	#define MOVIEPLAYERDEBUG 1
	#define RUMBLE 0
	#define RESIZABLE 1
	#define POGOSHELL 0
	#define VISOLY 0
	#define SHANTAE_HACK 0
#endif

#define SPEEDHACKS_OLD 0


#endif
