@I need to do this to get around limitations of gnu assembler
	#include "config.h"
	#include "equates.h"
	#include "gbz80mac.h"
	
	.global MULTIBOOT_LIMIT
	.global QUICKHACK_STATE
	
	#include "gbz80.s"
	#include "timeout.s"
	#include "gamespecific.s"
	#include "memory.s"
	#include "cart.s"
	#include "mappers.s"
	#include "tama5.s"
	#include "lcd.s"
	#include "io.s"
	#include "sound.s"
	#include "sgb.s"
	#include "gbpalettes.s"
	#include "state.s"
	#include "fullscreen.s"

	.end
