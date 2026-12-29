/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Classic handheld-emulator menu; no card writes or game save format changes. */
#include <stdint.h>
#include <string.h>
#include "types.h"
#include "display.h"
#include "vmachine.h"
#include "resource.h"
#include "tia_audio.h"
#include "files.h"
#include "ui.h"
#include "mouse.h"
#include "cpu.h"

#define KEYS (*(volatile uint16_t *)0x04000130)
#define VCOUNT (*(volatile uint16_t *)0x04000006)
#define VIDEO ((volatile uint16_t *)0x06000000)
#define LR 0x300u
/* Keep in sync with the bare-version release tag (1.0.0); shown in
 * the footer and on the About page. Bump with each a26.gba release. */
#define A26_VERSION_STRING "1.0.0"
static uint16_t saved_frame[240 * 160] __attribute__((section(".sbss")));
static uint8_t goomba_font_tiles[2752] __attribute__((section(".sbss")));
static uint16_t goomba_font_colors[32] __attribute__((section(".sbss")));
extern const uint8_t goomba_font[];
extern const uint8_t goomba_fontpal[];
static unsigned goomba_font_ready;

static unsigned char goomba_lookup(unsigned c) {
    if(c < 32)return 32;
    if(c < 43) {
        static const unsigned char map[]={'*','|',';','@','\\','~','^','`','{','}','\x7f'};
        c=map[c-32];
    }
    if(c<32)return 32;
    c-=32;
    c-=10;
    if(c>85)c=0;
    return c;
}

static void goomba_font_unpack(void) {
    const uint8_t *src=goomba_font;
    unsigned ip=4,op=0,size=src[1]|((unsigned)src[2]<<8)|((unsigned)src[3]<<16);
    unsigned i;
    if(src[0]!=0x10 || size>2752)return;
    while(op<size) {
        unsigned flags=src[ip++],bit;
        for(bit=0;bit<8 && op<size;++bit) {
            if(flags&(128u>>bit)) {
                unsigned a=src[ip++],b=src[ip++];
                unsigned length=(a>>4)+3,distance=((a&15)<<8)+b+1;
                if(distance>op)return;
                while(length-- && op<size) {
                    goomba_font_tiles[op]=goomba_font_tiles[op-distance];
                    ++op;
                }
            }else {
                if(ip>=1724)return;
                goomba_font_tiles[op++]=src[ip++];
            }
        }
    }
    /* PocketNES palette 4 (normal) and palette 5 (highlight) in BGR555. */
    for(i=0;i<32;++i)
        goomba_font_colors[i]=(uint16_t)(goomba_fontpal[i*2]|((uint16_t)goomba_fontpal[i*2+1]<<8));
    goomba_font_ready=1;
}

static void goomba_tile(unsigned c,unsigned x,unsigned y,unsigned highlight) {
    unsigned tile=goomba_lookup(c),row,col,byte,nibble;
    const uint16_t *colors=goomba_font_colors+(highlight?16:0);
    if(!goomba_font_ready)goomba_font_unpack();
    if(!goomba_font_ready)return;
    for(row=0;row<8;++row) {
        byte=(tile*32)+(row*4);
        for(col=0;col<8;++col) {
            nibble=(goomba_font_tiles[byte+(col>>1)]>>((col&1)*4))&15u;
            if(nibble)VIDEO[(y+row)*240+x+col]=colors[nibble];
        }
    }
}

/* Original compact raster glyphs; lower-case labels follow the familiar menus. */
static const uint8_t capitals[26][7] = {
 {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},
 {30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
 {14,17,16,23,17,17,15},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},
 {7,2,2,2,18,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
 {17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},
 {30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
 {15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},
 {17,17,17,17,17,10,4},{17,17,17,21,21,27,17},{17,17,10,4,10,17,17},
 {17,17,10,4,4,4,4},{31,1,2,4,8,16,31}
};
static const uint8_t small[26][7] = {
 {0,0,14,1,15,17,15},{16,16,22,25,17,17,30},{0,0,14,16,16,17,14},
 {1,1,13,19,17,17,15},{0,0,14,17,31,16,14},{6,9,8,28,8,8,8},
 {0,0,15,17,15,1,14},{16,16,22,25,17,17,17},{4,0,12,4,4,4,14},
 {2,0,6,2,2,18,12},{16,16,18,20,24,20,18},{12,4,4,4,4,4,14},
 {0,0,26,21,21,17,17},{0,0,22,25,17,17,17},{0,0,14,17,17,17,14},
 {0,0,30,17,30,16,16},{0,0,15,17,15,1,1},{0,0,22,25,16,16,16},
 {0,0,15,16,14,1,30},{8,8,28,8,8,9,6},{0,0,17,17,17,19,13},
 {0,0,17,17,17,10,4},{0,0,17,17,21,21,10},{0,0,17,10,4,10,17},
 {0,0,17,17,15,1,14},{0,0,31,2,4,8,31}
};
static const uint8_t numbers[10][7] = {
 {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},
 {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
 {14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},
 {14,17,17,15,1,1,14}
};
static uint8_t glyph(unsigned c,unsigned row) {
    if(c>='A' && c<='Z')return capitals[c-'A'][row];
    if(c>='a' && c<='z')return small[c-'a'][row];
    if(c>='0' && c<='9')return numbers[c-'0'][row];
    if(c==':')return row==2||row==5?4:0;
    if(c=='>')return row==1||row==5?8:row==2||row==4?4:row==3?2:0;
    if(c=='-')return row==3?14:0;
    if(c=='+')return row==3?14:row==2||row==4?4:0;
    if(c=='/')return row<5?1u<<row:0;
    if(c=='*')return row==2||row==4?10:row==3?31:0;
    if(c=='!')return (row==1||row==2||row==3||row==4)?16:row==6?16:0;
    if(c=='.')return row==6?16:0;
    if(c==',')return row==5?16:row==6?8:0;
    if(c=='_')return row==6?31:0;
    if(c=='|')return row>=1&&row<=5?16:0;
    if(c==';')return row==3?12:row==4?16:row==5?8:row==6?16:0;
    if(c=='@')return row==1?14:row==2?17:row==3?19:row==4?21:row==5?14:row==6?31:0;
    if(c=='\\')return row<5?16u>>row:0;
    if(c=='~')return row==3?5:row==4?10:0;
    if(c=='^')return row==1?4:row==2?10:0;
    if(c=='`')return row==1?16:row==2?8:0;
    if(c=='{' )return row==1||row==5?6:row==2||row==4?16:row==3?24:0;
    if(c=='}')return row==1||row==5?24:row==2||row==4?1:row==3?3:0;
    if(c=='(')return row==1||row==5?8:row==2||row==4?16:row==3?16:0;
    if(c==')')return row==1||row==5?2:row==2||row==4?1:row==3?1:0;
    if(c=='[')return row==1||row==5?14:row>=2&&row<=4?16:0;
    if(c==']')return row==1||row==5?28:row>=2&&row<=4?1:0;
    if(c=='\'')return row==1||row==2?4:0;
    if(c=='\"')return row==1||row==2?10:0;
    return 0;
}
static void text(const char *s,unsigned x,unsigned y,unsigned highlight) {
    unsigned row,col,color=highlight?0x7ff7u:0x7fffu;
    while(*s && x+8<=240) {
        if(goomba_font_ready) {
            goomba_tile((unsigned char)*s,x,y,highlight);
            ++s;x+=8;
        } else {
            for(row=0;row<7;++row)for(col=0;col<5;++col)
                if(glyph((unsigned char)*s,row)&(16u>>col))VIDEO[(y+row)*240+x+col]=color;
            ++s;x+=6;
        }
    }
}
static void blank(void) {
    unsigned i;for(i=0;i<240*160;++i)VIDEO[i]=0;
}
static void wait_frame(void) {
    while(VCOUNT>=160){}while(VCOUNT<160){}
}
static void release_keys(void) {while((KEYS&0x30f)!=0x30f)wait_frame();}
static void footer(void) {
    /* PocketNES-style bottom line (standardized across this
     * repository's plugins): name and release version,
     * centered. Bump the version with each a26.gba release. */
    const char *s = "2600 GBA v" A26_VERSION_STRING;
    unsigned len = 0;
    while (s[len]) ++len;
    text(s, (240 - (len * 8)) / 2, 152, 0);
}
static void title(const char *s) {
    text(s,8,24,0);
}
int atari_return_ready(void) {
    const volatile uint32_t *image=(const volatile uint32_t *)0x09800000;
    const volatile uint32_t *stub=(const volatile uint32_t *)0x09a00000;
    uint32_t size=image[0xcc/4];
    return image[0xa0/4]==0x45505553 && image[0xa4/4]==0x00574652 &&
        size>=256 && size<=0x200000 && !(size&511) && stub[1]==0x54525344;
}
/* PocketNES-style kernel exit (its io.s doReset + visoly.s reset
 * code): no cart detection -- run both carts' "map the kernel back"
 * register sequences blindly (each cart ignores the other's), then
 * SoftReset through the BIOS into the mapped kernel entry. The
 * SuperCard-safe preamble keeps the EZ unlock writes from touching
 * a SuperCard's SDRAM. This runs from EWRAM (copied there by
 * startup.S at boot): the cartridge mapping changes underneath the
 * PC, but EWRAM stays mapped throughout, and IWRAM -- where the
 * stack headroom is measured in hundreds of bytes -- is untouched.
 * The DSSMM return stub checked in atari_exit is still tried first
 * where a SuperCard kernel provides it. */
__attribute__((section(".ewram"), target("arm"), noinline))
static void a26_cart_reset(void) {
    volatile uint16_t *r16;
    r16=(volatile uint16_t *)0x040000BA;*r16=0;      /* DMA0CNT_H */
    r16=(volatile uint16_t *)0x040000C6;*r16=0;      /* DMA1CNT_H */
    r16=(volatile uint16_t *)0x040000D2;*r16=0;      /* DMA2CNT_H */
    r16=(volatile uint16_t *)0x040000DE;*r16=0;      /* DMA3CNT_H */
    r16=(volatile uint16_t *)0x04000208;*r16=0;      /* IME off */
    r16=(volatile uint16_t *)0x04000204;*r16=0;      /* WAITCNT default */
    /* SuperCard safe mode: SDRAM mapped, SD off, SDRAM writes off. */
    r16=(volatile uint16_t *)0x09FFFFFE;
    *r16=0xA55A;*r16=0xA55A;*r16=0x0001;*r16=0x0001;
    /* EZ-Flash: unlock, map the kernel page, lock. */
    r16=(volatile uint16_t *)0x09FE0000;*r16=0xD200;
    r16=(volatile uint16_t *)0x08000000;*r16=0x1500;
    r16=(volatile uint16_t *)0x08020000;*r16=0xD200;
    r16=(volatile uint16_t *)0x08040000;*r16=0x1500;
    r16=(volatile uint16_t *)0x09880000;*r16=0x8002; /* kernel page */
    r16=(volatile uint16_t *)0x09FC0000;*r16=0x1500;
    /* SuperCard: map the firmware NOR back, read-only. */
    r16=(volatile uint16_t *)0x09FFFFFE;
    *r16=0xA55A;*r16=0xA55A;*r16=0x0000;*r16=0x0000;
    /* SoftReset must re-enter via the cartridge, not EWRAM boot. */
    *(volatile uint16_t *)0x03007FFA=0;
    __asm__ volatile("swi 0x000000" ::: "memory");
    for(;;){}
}
void atari_exit(void) {
    tia_audio_suspend();
    if(atari_return_ready())((void(*)(void))0x09a00000)();
    a26_cart_reset();
    blank();text("Return unavailable",52,64,0);
    text("Power off to return",44,80,0);
    for(;;)wait_frame();
}
void atari_bad_rom(void) {
    blank();text("Unsupported ROM",60,48,0);
    text("Use 2K 4K F8 or F6",40,64,0);
    text("L+R to exit",76,88,0);
    release_keys();while(KEYS&LR)wait_frame();atari_exit();
}
static void draw_menu(unsigned page,unsigned selected,unsigned sub) {
    blank();footer();
    if(!page) {
        text("Controls->",8,56,0==selected);
        text("Display->",8,64,1==selected);
        text(app_data.audio==A26_AUDIO_PSG?"Audio: PSG":app_data.audio==A26_AUDIO_PCM?"Audio: PCM":"Audio: Off",8,72,2==selected);
        text("About->",8,80,3==selected);
        text("Restart",8,88,4==selected);
        text("Exit",8,96,5==selected);
        text("*",0,56+selected*8,1);
    } else if(page==1) {
        title("Controls");
        text("*",0,64+sub*8,1);
        text(app_data.swap?"Player: 2":"Player: 1",8,64,sub==0);
        /* The font's "I" starts three pixels into its tile; shift this
           line so its ink aligns with the other labels at x=8. */
        text(app_data.left==PADDLE?"Input: Paddle":"Input: Joystick",5,72,sub==1);
        /* Action list in the standardized two columns used by the
           GBAvid/GBAmp3 Controls pages (keys x=8, actions x=104). */
        text("D-pad",8,88,0);text("Joystick/Paddle",104,88,0);
        text("A",8,96,0);text("Fire",104,96,0);
        text("B",8,104,0);text("Paddle button",104,104,0);
        text("Start",8,112,0);text("Reset",104,112,0);
        text("Select",8,120,0);text("Game select",104,120,0);
    } else if(page==2) {
        title("Display Settings");
        text("*",0,64+sub*8,1);
        text(app_data.scaling==2?"Scaling: PAL":app_data.scaling?"Scaling: NTSC":"Scaling: NONE",8,64,sub==0);
        text(app_data.renderer==3?"Renderer: Plaid":app_data.renderer==2?"Renderer: Turbo":app_data.renderer==1?"Renderer: Fast":"Renderer: Normal",8,72,sub==1);
        text(riotRead[0x282]&8?"Console: Color":"Console: B/W",8,80,sub==2);
    } else {
        /* Same layout as the GBAvid/GBAmp3 About pages: Version line
           with the version highlighted, description, then credits
           (people only). Control hints live on the Controls page. */
        title("About");
        text("Version ",8,44,0);text(A26_VERSION_STRING,72,44,1);
        text("Atari 2600 player for DSSMM",8,58,0);
        text("ROMs: 2K 4K F8 F6",8,72,0);
        text("Audio: 2600 TIA sound",8,82,0);
        text("Based on original work by",8,96,0);
        text("MikeDX",8,106,0);
        text("Alex Hornby",8,116,0);
        text("Daniel Boris",8,126,0);
        text("Plugin port: Merkin",8,136,0);
    }
}
/* Restart: reload the game (ROM banking, RAM, TIA, CPU) keeping the
   current user settings (scaling, audio, swap, console color). */
void atari_restart(void) {
    unsigned swchb_color=riotRead[0x282]&8u;   /* keep console Color/BW choice */
    blank();
    tv_clear_pixel_cache();
    restoreCartBank();
    init_hardware();                            /* resets TIA/RIOT/CPU; app_data kept */
    riotRead[0x282]=(riotRead[0x282]&~8u)|swchb_color;
    SP=0xFF;                                    /* 2600 reset stack */
    tia_audio_resume();                         /* re-arm audio per app_data */
}
int atari_menu(void) {
    unsigned i,page=0,selected=0,parent=0,sub=0,previous,pressed,held,scaling_changed=0;
    goomba_font_unpack();
    for(i=0;i<240*160;++i)saved_frame[i]=VIDEO[i];
    tia_audio_suspend();
    release_keys();previous=0;draw_menu(page,selected,sub);
    for(;;) {
        wait_frame();held=(~KEYS)&0x3ff;pressed=held&~previous;previous=held;
        if(!pressed)continue;
        if(pressed&2) {
            if(!page)break;
            page=0;selected=parent;
        } else if(!page) {
            if((pressed&64) && selected)--selected;
            if((pressed&128) && selected<5)++selected;
            if(pressed&(1|16|32)) {
                if(selected==0)parent=0,page=1,sub=0;
                else if(selected==1)parent=1,page=2,sub=0;
                else if(selected==2) {
                    tia_audio_select_mode(tia_audio_next_mode((unsigned)app_data.audio));
                }
                else if(selected==3)parent=3,page=3,sub=0;
                else if(selected==4){
                    /* Restart: reload the game with current user settings;
                       return 0 (resume) with hardware re-initialised. */
                    atari_restart();
                    release_keys();return 0;
                }
                else atari_exit();
            }
        } else if(pressed&(1|16|32|64|128)) {
            if(page==1) {
                if((pressed&64) && sub)--sub;
                if((pressed&128) && sub<1)++sub;
                if(pressed&(1|16|32)) {
                    if(!sub) app_data.swap^=1;
                    else {
                        app_data.left = app_data.right =
                            (app_data.left==PADDLE) ? STICK : PADDLE;
                        if(app_data.left==PADDLE) { init_mouse(); mouse_sensitivity(app_data.pad_sens*10); }
                    }
                }
            }
            if(page==2) {
                if((pressed&64) && sub)--sub;
                if((pressed&128) && sub<2)++sub;
                if(pressed&(1|16|32)) {
                    if(!sub) {
                        app_data.scaling=(app_data.scaling+1)%3;
                        tv_clear_pixel_cache();
                        /* Clear the whole screen: the other scaling mode
                           leaves pixels it never rewrites behind. */
                        blank();
                        scaling_changed=1;
                    } else if(sub==1) {
                        app_data.renderer = (app_data.renderer + 1) % 4;
                        atari_update_render();
                        tv_clear_pixel_cache();
                        blank();
                        scaling_changed=1;
                    } else {
                        riotRead[0x282]^=8;
                        tv_clear_pixel_cache();   /* repaint in color or B/W */
                    }
                }
            }
        }
        draw_menu(page,selected,sub);
    }
    if(scaling_changed) {
        /* Do not restore the pre-menu frame drawn with the other mode. */
        blank();
    } else {
        for(i=0;i<240*160;++i)VIDEO[i]=saved_frame[i];
    }
    tia_audio_resume();
    release_keys();return 0;
}
