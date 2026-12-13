#include <gba_systemcalls.h>
#include <stdio.h>
#include <stdlib.h>
#include <gba_base.h>
#include <gba_input.h>
#include <string.h>
#include <gba_dma.h>

#include "ez_define.h"
#include "lang.h"
#include "ezkernel.h"
#include "RTC.h"
#include "draw.h"
#include "Ezcard_OP.h"

//extern const unsigned char __attribute__((aligned(4)))gImage_SET[76800];
extern u16 gl_select_lang;
extern u16 gl_engine_sel;
extern u16 gl_show_Thumbnail;
extern u16 gl_ingame_RTC_open_status;
extern void UIAudio_HandleKeys(u16 keysdown, u16 keysrepeat);
extern void Show_error_num(u8 error_num);

extern void CheckSwitch(void);
extern void CheckLanguage(void);
u16 SET_info_buffer [0x200]EWRAM_BSS;

void Draw_select_icon(u32 X,u32 Y,u32 mode)
{

	Clear(X+2, Y+2, 8, 8, gl_color_text, 1);
	Clear(X+3, Y+3, 6, 6, RGB(4,8,12), 1);
	if(mode)
		Clear(X+4, Y+4, 4, 4, gl_color_selected, 1);
}

