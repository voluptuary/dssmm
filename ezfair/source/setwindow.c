/* Origin: EZ-FLASH AIR (Apache-2.0). DSSMM Settings category filtering and back navigation, 2026-12-05. */
#include <gba_systemcalls.h>
#include <stdio.h>
#include <stdlib.h>
#include <gba_base.h>
#include <gba_input.h>

#include "ez_define.h"
#include "lang.h"
#include "ezkernel.h"
#include "RTC.h"
#include "draw.h"
#include "Ezcard_OP.h"

//extern const unsigned char __attribute__((aligned(4)))gImage_SET[76800];
extern u16 gl_select_lang;
//extern u16 gl_engine_sel;
extern u16 gl_show_Thumbnail;
//extern u16 gl_ingame_RTC_open_status;
extern u16 gl_auto_save_sel;
extern u16 gl_ModeB_init;


extern void CheckSwitch(void);
extern void CheckLanguage(void);
void save_setw_info(void);

u16 SET_info_buffer [0x200]EWRAM_BSS;

#define	K_A		 	 (0)
#define	K_B		 	 (1)
#define	K_SELECT (2)
#define	K_START  (3)
#define	K_RIGHT	 (4)
#define	K_LEFT	 (5)
#define	K_UP		 (6)
#define	K_DOWN	 (7)
#define	K_R		   (8)
#define	K_L		 	 (9)



u16 v_reset;

u16 v_cheat;
u16 language_sel;	


u16 auto_save_sel;
u16 ModeB_INIT;


//---------------------------------------------------------------------------------
void Draw_select_icon(u32 X,u32 Y,u32 mode)
{
	
	Clear(X+2, Y+2, 8, 8, gl_color_text, 1);
	Clear(X+3, Y+3, 6, 6, RGB(4,8,12), 1);
	if(mode)
		Clear(X+4, Y+4, 4, 4, gl_color_selected, 1);
}
//---------------------------------------------------------------------------------
//---------------------------------------------------------------------------------
void save_setw_info(void)
{
	u32 address;
		
	if(language_sel == 0x0){//english						
		SET_info_buffer[address_language] = 0xE1E1;
	}
	else{					
		SET_info_buffer[address_language] = 0xE2E2;
	}	
	
	SET_info_buffer[address_v_reset] = v_reset;
	SET_info_buffer[address_v_cheat] = v_cheat;	
	
	SET_info_buffer[address_show_Thumbnail] = gl_show_Thumbnail;		
	
	SET_info_buffer[address_auto_save_sel] = auto_save_sel;
	SET_info_buffer[address_ModeB_INIT] = ModeB_INIT;	
	

	for(address=60;address < address_max;address++)
	{
		SET_info_buffer[address] = Read_SET_info(address);
	}		
	//save to nor 
	Save_SET_info(SET_info_buffer,0x200);
}