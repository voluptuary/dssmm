/* Modified in this repository; see Git history for details. */
#include "includes.h"
#include "cheats.h"

//#define UI_TILEMAP_NUMBER 30
//#define SCREENBASE (u16*)(MEM_VRAM+UI_TILEMAP_NUMBER*2048)
//#define FONT_MEM (u16*)(MEM_VRAM+0x4000)
#define COLOR_ZERO_TILES (u16*)(MEM_VRAM+0xC000)


#if MOVIEPLAYER
int usinggbamp;
int usingcache;
//File rom_file=NO_FILE;
char save_slot;
#endif

//EWRAM_BSS int ui_y;
EWRAM_BSS u32 oldinput;
#if PERF_PROFILE
EWRAM_BSS u32 perf_samples[4096];
u32 perf_sample_count;
#endif
#if PERF_COUNTER
u32 perf_cycles;
u32 perf_jrcount;	//jr_wrapcheck executions
u32 perf_jrcount_latched;
#endif
EWRAM_BSS u8 *textstart;//points to first GB rom (initialized by boot.s)
EWRAM_BSS u8 *ewram_start;//points to first NES rom (initialized by boot.s)
EWRAM_BSS int roms;//total number of roms
//Names for the game list, written by Satoru-Multi-Patcher in front of the first ROM: this text (16
//bytes with its zeros), the table's size in bytes, the number of names, then 24 bytes a name
//(zero-terminated; empty: the header's title). The patcher finds the text in a build that reads it
static const char names_magic[16]="SATORU-NAMES-1";
EWRAM_BSS const u8 *romnames;
EWRAM_BSS int selectedrom=0;
#if POGOSHELL
EWRAM_BSS char pogoshell_romname[32];	//keep track of rom name (for state saving, etc)
EWRAM_BSS char pogoshell=0;
#endif
//Always defined, also with RTCSUPPORT 0: the UI and the config keep the
//clock/design/border flags even when the clock code is not built.
EWRAM_BSS char rtc=0;	//bit 0: the cart has a clock, bit 1: not used for the games' clocks (ui.c), bit 2: white_seen (ui.h)
EWRAM_BSS char gameboyplayer=0;
EWRAM_BSS char gbaversion;

#define TRIM 0x4D495254

//A Game Boy ROM dumped with a copier keeps the copier's 512-byte header in front of it (Battle Arena
//Toshinden, FIFA Soccer '97, Home Alone 2, Mini 4 Boy in some sets): the cartridge header, with the
//Nintendo logo at $104, then sits 512 bytes later. Only looked at when the ROMs are found (start,
//ROM menu), also for a ROM a flash cart's menu put behind Satoru (EverDrive, EZ-Flash).
#define GB_LOGO_ID 0x6666edce
static u8 *skip_copier_header(u8 *p)
{
	if (*(u32*)(p+0x104)!=GB_LOGO_ID && *(u32*)(p+0x304)==GB_LOGO_ID)
		return p+512;
	return p;
}

//Sachen multicarts (mappers.s sachen_kind): the logo scrambled (also at $0184), or Sachen's own logo
static int sachen_header(const u8 *p)
{
	if (*(u32*)(p+0x104)==GB_LOGO_ID)
		return 0;
	return (p[0x104]==0xCE && p[0x144]==0xED && p[0x114]==0x66) ||
		(p[0x184]==0xCE && p[0x1C4]==0xED && p[0x194]==0x66) ||
		*(u32*)(p+0x104)==0x00C0E77C;
}

//Rocket Games carts (ATV Racing, Karate Joe, Full Time Soccer, Hang Time Basketball): their own data
//where the logo goes, cart type $97 or $99 and an MBC1-compatible mapper (cart.s: odd_cart 3)
static int rocket_header(const u8 *p)
{
	return *(u32*)(p+0x104)==0x1EF12311 && *(u32*)(p+0x108)==0x00F02201 && (p[0x147]==0x97 || p[0x147]==0x99);
}

//La Sa Ma Chuan Qi (Story of Lasama) [Fixed]: its logo is at $0084 (the header copied 128 bytes
//lower), the one at $0104 is not; an MBC1 cart as its header says
static int low_logo_header(const u8 *p)
{
	return *(u32*)(p+0x104)!=GB_LOGO_ID && *(u32*)(p+0x84)==GB_LOGO_ID && *(u32*)(p+0xB4)==*(u32*)(p+0x134) && p[0x147]<=3;
}

static int gb_header(const u8 *p)
{
	return *(u32*)(p+0x104)==GB_LOGO_ID || sachen_header(p) || rocket_header(p) || low_logo_header(p);
}

static int header_checksum_ok(const u8 *p)
{
	int i, c=0;
	for (i=0x134; i<0x14D; i++)
		c=c-p[i]-1;
	return (u8)c==p[0x14D];
}

//Wisdom Tree carts (Exodus, Joshua, Spiritual Warfare, the Bibles): an empty header (title, type,
//sizes 0, so its checksum is $E7) and WISDOM TREE in the code, as mGBA detects them. Their mapper
//switches 32KB at once by the address written to $0000-$3FFF (mappers.s wisdomtree_W).
int wisdom_tree(const u8 *p)
{
	int i;
	if (p[0x147]!=0 || p[0x14D]!=0xE7)
		return 0;
	for (i=0x134; i<0x14D; i++)
		if (p[i])
			return 0;
	for (i=0xF0; i<0x100; i++)
		if (p[i])
			return 0;
	for (i=0x300; i<0x20000-11; i++)
		if (p[i]=='W' && !memcmp(p+i,"WISDOM",6) && !memcmp(p+i+7,"TREE",4))
			return 1;
	return 0;
}

//A cart type Satoru has no mapper for (pirate carts such as Sonic 3D Blast 5, Beast Fighter,
//La Sa Ma Chuan Qi): its header bytes are garbage, so runs as MBC5 like mGBA does (cart.s).
static int known_cart_type(int t)
{
	return t<=3 || t==5 || t==6 || t==8 || t==9 || (t>=0x0B && t<=0x0D) || (t>=0x0F && t<=0x13) ||
		(t>=0x15 && t<=0x17) || (t>=0x19 && t<=0x1E) || t==0x20 || t==0x22 || t>=0xFC;
}

//Li Cheng carts (Tezhong Budui 2 - Jidi): their own logo at $0184 (mGBA: CRC32 $D2B57657), and an
//MBC1 header that says 64KB on a 2MB ROM, as mGBA detects them (GB_UNL_LI_CHENG). An MBC5 that
//ignores writes to $2101-$2FFF (mappers.s lichenginit); the size comes from the image, as for odd carts.
static const u8 li_cheng_logo[0x30]={
	0xCE,0xED,0x66,0x66,0xCC,0x0D,0x00,0x0B,0x03,0x73,0x00,0x83,0x00,0x0C,0x00,0x0D,
	0x00,0x08,0x11,0x1F,0x88,0x89,0x00,0x0E,0xDC,0xCC,0x6E,0xE6,0xDD,0xDC,0xBB,0xBE,
	0x33,0x33,0x66,0x63,0x66,0x6C,0xDD,0xD7,0xBB,0xB1,0x11,0x1F,0xBB,0xB1,0x3F,0x0E};
static int li_cheng(const u8 *p)
{
	return p[0x147]==0x01 && !memcmp(p+0x184,li_cheng_logo,0x30);
}

//cart.s: 1 Wisdom Tree, 2 an unknown cart type (MBC5), 3 Rocket Games and a "ROM only" header on
//more than 32KB (MBC1, RAM and battery as its header says), 4 Li Cheng (MBC5 with a gap), 0 any
//other (also Sachen: sachen_kind). Final Robot (Unl) says ROM only and 256KB and switches banks at
//$2000 (a cart taken out of a multicart): without a mapper it waits for bank 6 forever
int odd_cart(const u8 *p)
{
	if (sachen_header(p))
		return 0;
	if (rocket_header(p))
		return 3;
	if (wisdom_tree(p))
		return 1;
	if (p[0x147]==0 && p[0x148]!=0)
		return 3;
	if (li_cheng(p))
		return 4;
	return known_cart_type(p[0x147]) ? 0 : 2;
}

//ROM size from the header. A Sachen header doesn't say (scrambled, or 32KB on the 8-in-1): up to
//the next ROM's header (a plain one with its checksum: the banks inside a Sachen cart have
//scrambled headers too, and a game inside it a plain one), else 1MB, or 2MB/4MB while the cart's
//scrambled banks go on (the last ROM; batteryless saves go after it). So a Sachen multicart
//starts its own menu; Satoru's game list is for images with several ROMs. Wisdom Tree and
//unknown cart types don't say either (Satoru-Multi-Patcher keeps them whole, in 32KB steps): up to the
//next ROM's header, else 4MB.
//Stone Age (Unl): 4MB, two 2MB halves with a header each ("N STONE AGE SC", MBC5, and
//"N STONE AGE R1" at $200000), both saying 2MB; the game switches to banks $81-$FF, the second
//half. With the header's size those wrapped into the first half and the game started again, and
//the second half was a game of its own in the list. (Satoru-Multi-Patcher gives such a ROM the size
//it has; this is for the ROM as it is. Not by a rule: a next game's header looks the same)
//(always inline: as a function of its own, called from loadcart through big_cart_rommask, the
//EverDrive GBA build stayed black at the start on hardware, v1.20 test builds of 20.12.2026; the
//cause is not known, no emulator shows it)
static inline __attribute__((always_inline)) int stone_age(const u8 *p)
{
	return p[0x148]==6 && !memcmp(p+0x134,"N STONE AGE SC",14) && !memcmp(p+0x200134,"N STONE AGE R1",14);
}

u32 gb_rom_size(const u8 *p)
{
	u32 s;
	if (stone_age(p))
		return 0x400000;
	if (rocket_header(p))	//its size is in the header (the 2-in-1 cart's second game is inside it)
		return 0x8000<<(p[0x148] > 8 ? 8 : p[0x148]);
	if (odd_cart(p))
	{
		for (s=0x8000; s<0x400000; s+=0x8000)
		{
			const u8 *n=p+s;
			if (*(u32*)(n+0x104)!=GB_LOGO_ID && *(u32*)(n+0x304)==GB_LOGO_ID)
				n+=512;
			if (*(u32*)(n+0x104)==GB_LOGO_ID && header_checksum_ok(n) && memcmp(n+0x134,p+0x134,0x1A))
				return s;	//(a Wisdom Tree cart repeats its header in every 32KB bank)
		}
		return 0x400000;
	}
	if (!sachen_header(p))
		return 0x8000<<(p[0x148] > 8 ? 8 : p[0x148]);
	for (s=0x8000; s<0x400000; s<<=1)
	{
		const u8 *n=p+s;
		if (s>=0x100000 && !sachen_header(n))	//past 1MB only while its scrambled banks go on
			return s;			//(31-in-1: 2MB)
		if (*(u32*)(n+0x104)!=GB_LOGO_ID && *(u32*)(n+0x304)==GB_LOGO_ID)
			n+=512;
		if (*(u32*)(n+0x104)==GB_LOGO_ID && header_checksum_ok(n) &&
			!sachen_header(n+(0x8000<<(n[0x148]&7))))	//a game inside the cart, followed by
			return s;		//more of its scrambled banks (4B-002/4B-004/8B-002: a Tetris
	}				//at $20000), is not a next ROM
	return 0x400000;
}

//cart.s: the ROM bank mask of a Wisdom Tree or unknown-type cart: its size up to a power of two, less 1
//cart.s: the ROM bank mask of a cart whose ROM is larger than its header says, 0 for any other
u32 big_cart_rommask(const u8 *p)
{
	return stone_age(p) ? 0x3FFFFF : 0;
}

u32 odd_cart_rommask(const u8 *p)
{
	u32 s=gb_rom_size(p), m=0x8000;
	while (m<s)
		m<<=1;
	return m-1;
}

//82048 is an upper bound on the save state size
//The formula is an upper bound LZO estimate on worst case compression
//#define WORSTCASE ((82048)+(82048)/64+16+4+64)

#if GCC
EWRAM_BSS u32 copiedfromrom=0;
int main()
{
	//this function does what boot.s used to do
	extern u8 __rom_end__[]; //using this instead of __end__, because it's also cart compatible
	extern u8 __eheap_start[];
	
	u32 end_addr = (u32)(&__rom_end__);
	textstart = (u8*)(end_addr);
	u32 heap_addr = (u32)(&__eheap_start);
	ewram_start = (u8*)heap_addr;
	
	if (end_addr < 0x08000000 && copiedfromrom)
	{
		textstart += (0x08000000 - 0x02000000);
	}

	extern int main_ui_selection;
	main_ui_selection = -1;		//no in-game menu yet (pocketnes_text.c menu tiles)
	ewram_canary_1 = 0xDEADBEEF;
	ewram_canary_2 = 0xDEADBEEF;

	C_entry();
	return 0;
}

#endif

/*
void loadfont()
{
	LZ77UnCompVram(&font_lz77,FONT_MEM);
}
*/

#if LITTLESOUNDDJ
EWRAM_BSS vu16 *const SC_UNLOCK = (vu16*)0x09FFFFFE;
EWRAM_BSS vu16 *const M3_UNLOCK = (vu16*)0x09FFEFFE;

bool test_mem()
{
	u32 oldbyte;
	u32 deadbeef=0xDEADBEEF;
	vu32* address=(u32*)0x09876540;
	bool success;
	oldbyte=*address;
	*address=deadbeef;
	success=*address==deadbeef;
	*address=oldbyte;
	return success;
}

__inline bool unlock_sc()
{
	//unlock SuperCard
	*SC_UNLOCK = 0xA55A;
	*SC_UNLOCK = 0xA55A;
	*SC_UNLOCK = 0x0005;
	*SC_UNLOCK = 0x0005;
	return test_mem();
}
__inline bool unlock_g6()
{
	//unlock G6
	*SC_UNLOCK = 0xAA55;
	return test_mem();
}
__inline bool unlock_m3()
{
	//unlock M3
	*M3_UNLOCK = 0xAA55;
	return test_mem();
}

int enable_ram()
{
	int cardtype;
	cardtype=0;
	if (test_mem())
	{
		cardtype=4;
	}
	else if (unlock_sc())
	{
		cardtype=1;
	}
	else if (unlock_g6())
	{
		cardtype=2;
	}
	else if (unlock_m3())
	{
		cardtype=3;
	}
	return cardtype;
}
#endif



//ROM wait states (WAITCNT). The BIOS leaves 4 for a first access and 2 for a sequential one. Games set
//3 and 1 and turn the prefetch buffer on, which every cart that runs them unpatched can do; with that
//a GB opcode fetched from the cart costs a cycle less and Satoru's ROM code runs a third faster (3-7 %
//of all work in most games, up to 18 %). SuperCard-type carts are too slow for it (their loaders patch
//games not to set WAITCNT): so romsum (io.s), run from RAM, has to read Satoru's own ROM image the
//same with the new setting, twice, or the old one comes back. WAITCNT's other fields (SRAM, the ROM
//mirrors) stay as they are. gettime (the cart's clock) and batteryless.c (flash writes) keep the
//old timing. Not saved: every start tests again.
#define REG_WAITCNT (*(vu16*)0x4000204)
#define ROM_WAIT_BITS 0x401C
#define ROM_WAIT_FAST 0x4014
int rom_fast(void)
{
	return (REG_WAITCNT & ROM_WAIT_BITS) == ROM_WAIT_FAST;
}
//The large DATA2 blobs are left out: only data, but big, and the start would take longer.
//n: the bytes in front of them, m: behind them.
static u32 rom_sums(u32 (*sum)(u32 address, u32 bytes), u32 n, u32 behind, u32 m)
{
	return sum(0x08000000, n) + sum(behind, m);
}
void rom_speed(int fast)
{
	extern const u32 romsum[], romsum_end[];
	extern const u8 designs_bin[];
#if CHEATS
	extern const u8 cheatdb_bin_end[];	//(next to each other in Makefile DATA2)
#else
	extern const u8 designs_bin_end[];
#endif
	extern u8 __rom_end__[];
	u32 code[24];
	u32 (*sum)(u32 address, u32 bytes) = (u32 (*)(u32, u32))code;
	u32 n, m, behind, slow;
	u16 old = REG_WAITCNT;
	if (!fast)
	{
		REG_WAITCNT = old & ~ROM_WAIT_BITS;
		return;
	}
	if (SLOW_ROM_CART || (u32)romsum < 0x08000000 || rom_fast())	//(multiboot: no cart)
	{
		return;
	}
	n = ((u32)designs_bin - 0x08000000) & ~31;
#if CHEATS
	behind = ((u32)cheatdb_bin_end + 31) & ~31;
#else
	behind = ((u32)designs_bin_end + 31) & ~31;
#endif
	m = ((u32)__rom_end__ - behind) & ~31;
	memcpy(code, romsum, (u8*)romsum_end - (u8*)romsum);
	slow = rom_sums(sum, n, behind, m);
	REG_WAITCNT = (old & ~ROM_WAIT_BITS) | ROM_WAIT_FAST;
	if (rom_sums(sum, n, behind, m) != slow || rom_sums(sum, n, behind, m) != slow)
	{
		REG_WAITCNT = old;
	}
}

void C_entry()
{
	int i,j;
	#if PERF_PROFILE
	*(vu32*)0x4000104=(0x10000-PERF_PROFILE_PERIOD)|0x00C00000;	//TM1: enable, IRQ
	#endif
	#if PERF_COUNTER
	*(vu32*)0x400010C=0x00840000;	//TM3: enable, count-up from TM2
	*(vu32*)0x4000108=0x00800000;	//TM2: enable, 1 cycle per tick
	#endif
	#if RTCSUPPORT
	vu16 *timeregs=(u16*)0x080000c8;
	#endif
	#if POGOSHELL
	u32 temp=(u32)(*(u8**)0x0203FBFC);
	pogoshell=((temp & 0xFE000000) == 0x08000000)?1:0;

	if(pogoshell)
	{
		char *d=(char*)0x203fc08;
		char *dend=(char*)0x02040000;	//end of the ABI string area in EWRAM
		while(d<dend && *d) d++;		//end of the plugin name
		if(d<dend) d++;			//past its NUL
		while(d<dend && *d) d++;		//end of the rom path
		while(d>(char*)0x203fc08 && *d!='/') d--;
		if(*d=='/') d++;			//d=GB rom name

		roms=1;
		textstart=(*(u8**)0x0203FBFC);
		/* Copy at most 31 chars and always terminate: names >= 32 chars
		 * (ordinary long filenames) must not leave pogoshell_romname
		 * unterminated for the strcpy()s into title[32] in sram.c. */
		{
			int n=0;
			while(d<dend && *d && n<31) pogoshell_romname[n++]=*d++;
			pogoshell_romname[n]=0;
		}
	}
	#endif

	#if !GCC
	ewram_start=(u8*)&Image$$RO$$Limit;
	if (ewram_start>=(u8*)0x08000000)
	{
		ewram_start=(u8*)0x02000000;
	}
	#endif



	#if LITTLESOUNDDJ
	enable_ram();
	#endif

	#if RTCSUPPORT
	*timeregs=1;
    #if !defined(EZFLASH_OMEGA_BUILD) && !RTC_ALWAYS_ON
	if(*timeregs & 1)
	#endif
        rtc=1;
    #endif
	rom_speed(1);
	layout_start();
	gbaversion=CheckGBAVersion();
	request_gba_mode=gbaversion==1 || gbaversion==2;	//a GBA: GBC games are told so (GB mode menu), until switched off there
	vblankfptr=&vbldummy;
	
	GFX_init_irq();
//	vcountfptr=&vbldummy;
	#if RUMBLE
	SerialIn = 0;
	#endif

	// The maximal space
	#if CARTSRAM
	{
		//buffer1=(ewram_start);
		//buffer2=(ewram_start+0x10000);
		//buffer3=(ewram_start+0x20000);
	}
	#endif

	#if POGOSHELL
	if(!pogoshell)
	#endif
	{
		u8 *p;
		u8 *q;

		#if MOVIEPLAYER
		if (!disc_IsInserted())
		{
		#endif
		romnames=NULL;
		if (!memcmp(textstart,names_magic,16))
		{
			romnames=textstart;
			textstart+=((u32*)textstart)[4];
		}
		textstart+=cheat_table_skip(textstart);	//the cheat table behind it (cheats.c)
		#if SPLASH
		bool wantToSplash = false;
		const u16 *splashImage = NULL;
		//splash screen present?
		p=textstart;
		#if USETRIM
		if(*((u32*)p)==TRIM) p+=((u32*)p)[2];
		#endif
		if(!gb_header(skip_copier_header(p))) {
			wantToSplash = true;
			splashImage = (const u16*)textstart;
			//splash();
			textstart+=76800;
		}
		#endif	

		i=-1;
		p=textstart;
		//count roms
		do
		{
			#if USETRIM
			if(*((u32*)p)==TRIM)
			{
				if (((u32*)p)[1] == 0) break;	//zero next-offset: stop counting instead of hanging
				q=p+((u32*)p)[2];
				p=p+((u32*)p)[1];
			}
			else
			#endif
			{
				p=skip_copier_header(p);
				q=p;
				p+=gb_rom_size(p);
			}
			i++;
		} while (gb_header(q));
		roms=i;
		#if FLASHCART
		if (!batteryless_init((u32)p))
		{
			get_ready_to_display_text();
			cls(3);
			ui_x=0;
			move_ui();
			drawtext(7,"The ROMs reach into the",0);
			drawtext(8,"flash block for saves.",0);
			drawtext(10,"Use fewer or smaller",0);
			drawtext(11,"Game Boy ROMs.",0);
			drawtext(19,SATORU_VERSION,0);
			while (1)
			{
				waitframe();
			}
		}
		#endif
		if(!i)roms=1;					//Stop Satoru from crashing if there are no ROMs
		
		if (i == 0)
		{
			get_ready_to_display_text();
			cls(3);
			ui_x=0;
			move_ui();
			drawtext(0,"No ROMS found!",0);
			drawtext(1,"Append a Game Boy ROM:",0);
			drawtext(2,"cat satoru.gba",0);
			drawtext(3,"  game.gb > game.gba",0);
			drawtext(4,"or use Pogoshell with a",0);
			drawtext(5,"supported flash cartridge.",0);
			drawtext(19,SATORU_VERSION,0);
			while (1)
			{
				waitframe();
			}
		}
		if (wantToSplash)
		{
			splash(splashImage);
		}
		
		#if MOVIEPLAYER
		}
		#endif
	}
	
	//Fade either from white, or from whatever bitmap is visible
	if(REG_DISPCNT==FORCE_BLANK)	//is screen OFF?
	{
		REG_DISPCNT=0;				//screen ON
	}
	//start up graphics
	*MEM_PALETTE=0x7FFF;			//white background
	REG_BLDMOD=0x00ff;				//brightness decrease all
	for (i=0;i<17;i++)
	{
		REG_BLDY=i;
		waitframe();
	}
	*MEM_PALETTE=0;					//black background (avoids blue flash when doing multiboot)
	REG_DISPCNT=0;					//screen ON, MODE0
	
	//clear VRAM
	memset32(MEM_VRAM,0,0x18000);
	
	//new: load VRAM code
	extern u8 __vram1_start[], __vram1_lma[], __vram1_end[];
	int vram1_size = ((((u8*)__vram1_end - (u8*)__vram1_start) - 1) | 3) + 1;
	memcpy32((u32*)__vram1_start,(const u32*)__vram1_lma,vram1_size);
	
	//Start up interrupt system
	GFX_init();
	vblankfptr=&vblankinterrupt;
	


//	vcountfptr=&vcountinterrupt;
#if CARTSRAM
	lzo_init();	//init compression lib for savestates
#endif

	//make 16 solid tiles
	{
		u32*  p=(u32*)COLOR_ZERO_TILES;
		for (i=0;i<16;i++)
		{
			u32 val=(u32)i*(u32)0x11111111;
			for (j=0;j<8;j++)
			{
				*p=val;
				p++;
			}
		}
	}


	//load font+palette
	loadfont();
	loadfontpal();
	stime=3;		//autosleep off unless the saved settings say otherwise: on some consoles
				//(IPS screen/LED mods) the keys can't wake the GBA from sleep
#if CARTSRAM
	readconfig();
	loadfontpal();		//the saved menu design's colours (the ROM menu, its logo and chips, the loading screen)
#endif
	sleepapply();

	jump_to_rommenu();
}

#if SPLASH
//show splash screen
void splash(const u16 *splashImage)
{
	int i;

	REG_DISPCNT=FORCE_BLANK;	//screen OFF
	memcpy((u16*)MEM_VRAM,splashImage,240*160*2);
	waitframe();
	REG_BG2CNT=0x0000;
	REG_DISPCNT=BG2_EN|MODE3;
	for(i=16;i>=0;i--) {	//fade from white
		setbrightnessall(i);
		waitframe();
	}
	for(i=0;i<150;i++) {	//wait 2.5 seconds
		waitframe();
		if (REG_P1==0x030f)
		{
			gameboyplayer=1;
			gbaversion=3;
			request_gba_mode=1;
		}
	}
}
#endif

#if MOVIEPLAYER
int get_saved_sram()
{
	return get_saved_sram_CF(SramName);
}

int get_saved_sram_CF(char* sramname)
{
	if(g_cartflags&2 && g_rammask!=0)
	{	//if rom uses SRAM
		File file;
		file=FAT_fopen(sramname,"r");
		if (file!=NO_FILE)
		{
#if !RESIZABLE
#define XGB_sram XGB_SRAM
#endif
			FAT_fread(XGB_sram,1,g_rammask+1,file);
			FAT_fclose(file);
			return 1;
		}
		return 2;
	}
	else
	{
		return 0;
	}
}
int save_sram_CF(char* sramname)
{
	if(g_cartflags&2 && g_rammask!=0)
	{	//if rom uses SRAM
		File file;
		file=FAT_fopen(sramname,"r+");
		if (file==NO_FILE)
			file=FAT_fopen(sramname,"w");
		if (file!=NO_FILE)
		{
			FAT_fwrite(XGB_sram,1,g_rammask+1,file);
			FAT_fclose(file);
		}
		return 1;
	}
	return 0;
}
#endif

void jump_to_rommenu(void)
{
#if GCC
	extern u8 __sp_usr[];
	u32 newstack=(u32)(&__sp_usr);
	__asm__ volatile ("mov sp,%0": :"r"(newstack));
#else
	__asm {mov r0,#0x3007f00}		//stack reset
	__asm {mov sp,r0}
#endif
	rommenu();
	run(1);
	while (true);
}


void autoborder_frame(void);
void rommenu(void)
{
	cheat_clear();	//the cheats switched on were the last game's (cheats.c)
	{
		extern int main_ui_selection;
		ui_sound = 0;
		main_ui_selection = -1;	//from the in-game menu's Restart: its tile glyphs (# $ % [ ] _ and & black)
	}				//are not the ROM menu's: a name's & was a gap (pocketnes_text.c make_ui_visible)
	cls(3);
	ui_x=0x100;

	setdarkness(16);
//	resetSIO((joycfg&~0xff000000) + 0x40000000);//back to 1P
	
#if MOVIEPLAYER
	usingcache=MOVIEPLAYERDEBUG;
	usinggbamp=0;
#endif
	cls(3);
	make_ui_visible();
#if CARTSRAM
	if (sram_unpacked & 2)
	{
		backup_gb_sram(1);	//Restart, and the game's cart RAM had no room: the last chance
	}
	backup_gb_sram(0); //includes emergency delete menu
#endif

#if MOVIEPLAYER
	if (disc_IsInserted())
	{
		File file;
		usinggbamp=1;
		if (rom_file!=NO_FILE)
		{
			FAT_fclose(rom_file);
		}
		file=cfmenu();
		rom_file=file;
		cls(3);
		
		loadcart(0,g_emuflags&0x300);
//		get_saved_sram_CF(SramName);
	}
	else
#endif

#if POGOSHELL
	if(pogoshell)
	{
		loadcart(0,g_emuflags&0x300);
//#if CARTSRAM
//		get_saved_sram();
//#endif
	}
	else
#endif
	{
		int i,lastselected=-1;
		int key;

		int romz=roms;	//globals=bigger code :P
		int sel=selectedrom;
		char glyphs[4];	//drawmenu's, for as long as the list is up (no static: the games keep their RAM)

		oldinput=AGBinput=~REG_P1;

		if(romz>1){
#if CARTSRAM
			rom_preview=1;	//the games under the cursor only run as a preview
#endif
			i=drawmenu(sel,-1,glyphs);
			loadcart(sel,i|(g_emuflags&0x300));  //(keep old gfxmode)
//#if CARTSRAM
//			get_saved_sram();
//#endif
			lastselected=sel;
			for(i=0;i<8;i++)
			{
				ui_x=224-i*32;
				move_ui_wait();
			}
			waitframe();
			setdarkness(16);		//black behind the list, as behind the in-game menu
		}
		do {
			key=getinput();
			if(key&RIGHT) {
				sel+=10;
				if(sel>romz-1) sel=romz-1;
			}
			if(key&LEFT) {
				sel-=10;
				if(sel<0) sel=0;
			}
			if(key&UP)
				sel=sel+romz-1;
			if(key&DOWN)
				sel++;
			selectedrom=sel%=romz;
			if(lastselected!=sel) {
				i=drawmenu(sel,lastselected,glyphs);
#if CARTSRAM
				if(romz>1) sram_preview_leave();	//what the last one wrote isn't kept (one ROM: no list, nothing loaded yet)
#endif
				loadcart(sel,i|(g_emuflags&0x300));  //(keep old gfxmode)
//#if CARTSRAM
//				get_saved_sram();
//#endif
				lastselected=sel;
			}
			run(0);
		} while(romz>1 && !(key&(A_BTN+B_BTN+START)));
#if CARTSRAM
		sram_preview_end();	//chosen: it keeps running as the game
#endif
		for(i=1;i<9;i++)
		{
			setdarkness(8-i);	//Lighten screen
			ui_x=i*32;
			move_ui_scroll();
			run(0);
			move_ui_expose();
		}
		cls(3);	//leave BG2 on for debug output
		while(AGBinput&(A_BTN+B_BTN+START)) {
			AGBinput=0;
			run(0);
		}
	}
#if CARTSRAM
	cheat_restore();	//the cheats switched on in this game the last time (cheats.c)
	if (_autoborderstate != 1)	//not into the SGB border's dry run: the game starts again after it
		autoload();		//(sram.c autoload_after_border)
#endif
	extern u8 stretchmode;
	stretchmode = 0;
	full_leave();
	setdarkness(0);
	loadfont();	//known-good font state for the game
	cls(3);	//no menu text left in the UI map: started as a plugin (Pogoshell path), the SRAM and
		//load messages stayed there and showed as marks on the top lines (EZ-Flash Omega DE, SuperChis)
	make_ui_invisible();
	if (_autoborderstate == 1)	//the SGB border dry run: muted/unthrottled from the start (autoborder_frame)
		autoborder_frame();
	
	//run(1);
}

#if MOVIEPLAYER
u8 *findrom(int n)
{
	return cache_location[0];
}

u8 *findrom2(int n)
{
	return cache_location[0];
}

u8 *findrom2_next(u8 *p)
{
	return cache_location[0];
}
#else

//returns the start address of the ROM (including TRIM header)
u8 *findrom2(int n)
{
	u8 *p=textstart;
#if POGOSHELL
	if (pogoshell) return skip_copier_header(p);
#endif
	while(n--)
	{
#if USETRIM
		if (*((u32*)p)==TRIM) //trimmed
		{
			if (((u32*)p)[1] == 0) break;
			p+=((u32*)p)[1];
		}
		else
		{
			p=skip_copier_header(p);
			p+=gb_rom_size(p);
		}
#else
		p=skip_copier_header(p);
		p+=gb_rom_size(p);
#endif
	}
#if USETRIM
	if (*((u32*)p)!=TRIM)
#endif
		p=skip_copier_header(p);
	return p;
}

//the next ROM's start as findrom2 gives it, from one's (findrom2(n + 1) from findrom2(n)): for going
//through all ROMs without walking from the first each time (sram.c rom_keys)
u8 *findrom2_next(u8 *p)
{
#if POGOSHELL
	if (pogoshell) return p;
#endif
#if USETRIM
	if (*((u32*)p)==TRIM) //trimmed
	{
		p+=((u32*)p)[1];
	}
	else
#endif
	{
		p+=gb_rom_size(p);	//(findrom2 has skipped its copier header)
	}
#if USETRIM
	if (*((u32*)p)!=TRIM)
#endif
		p=skip_copier_header(p);
	return p;
}

//returns the first page of the ROM
u8 *findrom(int n)
{
	u8 *p=findrom2(n);
#if USETRIM
	if (*((u32*)p)==TRIM) //trimmed
	{
		u32 off=((u32*)p)[2];
		if (off <= 0x02000000) p+=off;	//bogus offset: stay on the wrapper page
	}
#endif
	return p;
}
#endif

char *getcartname(u8 *rom_base)
{
	//assigns cartridge name (with gamecode removed) to global variable, str
	bool gbcmode;
	char *cartname;
	int i;
	bool anyzeroes;

	cartname=str;
	strncpy(cartname,(char*)(rom_base+0x134),16);
	cartname[16]=0;
	gbcmode=rom_base[0x143] >= 0x80;
	if (gbcmode)
	{
		cartname[15]=0;
		anyzeroes=false;
		for (i=11;i<=14;i++)
		{
			if (cartname[i]==0)
			{
				anyzeroes=true;
				break;
			}
		}
		if (!anyzeroes)
		{
			for (i=11;i<=14;i++)
			{
				cartname[i]=0;
			}
		}
	}
	if (!cartname[0] && wisdom_tree(rom_base))	//a Wisdom Tree cart has no title in its header
		strcpy(cartname,"WISDOM TREE");
	return cartname;
}

//the Multi-Patcher's name for ROM n, or 0 (also sram.c: the save menus show it)
const char *rom_listname(int n)
{
	if (romnames && n<(int)((u32*)romnames)[5] && romnames[24+n*24])
		return (const char*)romnames+24+n*24;
	return 0;
}

//the name the game list shows for ROM n: the Multi-Patcher's (romnames), else the header's
static int headername(u32 n)
{
	return (int)getcartname(findrom(n));
}
static char *menuname(int n)
{
	const char *s = rom_listname(n);
	return s ? (char*)s : (char*)menu_stack(headername, n);	//(where a ROM begins goes deep)
}

//returns options for selected rom
//The ROM menu, in the in-game menu's style (#176): the header line, the title in the highlight
//colour, a page of names with the marker, and the page number under them like the icon menu's
#define ROMS_PAGE 14
static void drawmenu_page(int page, int pages)
{
	char t[8], c[2];
	int n = 0, i, col;
	c[1] = 0;
	t[n++] = '<';
	if (page + 1 >= 10) t[n++] = '0' + (page + 1) / 10;
	t[n++] = '0' + (page + 1) % 10;
	t[n++] = '/';
	if (pages >= 10) t[n++] = '0' + pages / 10;
	t[n++] = '0' + pages % 10;
	t[n++] = '>';
	col = (30 - n) / 2;
	for (i = 0; i < n; i++)
	{	//(drawtextat, not drawtile: the first page is drawn before it is scrolled in, into the text buffer)
		c[0] = t[i];
		drawtextat(19, col + i, c, t[i] >= '0' && t[i] <= '9' && i < n / 2);
	}
}

//The logo small, top right: 3x5 blocks of its two blues, like the in-game menu's S, and a small
//chip in front of each name, like the clock menu's (8x8: the page keeps its 14 lines). Three
//glyphs that no name on the page uses carry them (rommenu's loadfont() brings them back): g[0]
//and g[1] the logo's blocks, g[2] the chip, all in the font's colours 10 and 11 (the menu
//design's blues; the highlighted font's are lighter, so the selected line's chip lights up).
//Returns how many it found: 2 or more the logo, 3 the chips too. A name uses a glyph if it has a
//character drawn with it: " # and & are drawn with the glyphs of ; @ and ^ (lookup_character)
static int name_shows(const char *s, int c)
{
	int cell = lookup_character(c);
	for (; *s >= ' '; s++)
		if (lookup_character(*s) == cell)
			return 1;
	return 0;
}
static int menu_glyphs_find(int first, int n, char *g)
{
	static const char cand[] = "#$%[]_@^=;:?!*+";	//(not < > /: the marker and the page line)
	int k = 0, i, j, r;
	for (i = 0; cand[i] && k < 3; i++)
	{
		for (j = 0; j < n; j++)
			if (name_shows(menuname(first + j), cand[i]))
				break;
		for (r = 0; r < k; r++)		//(nor a glyph taken already: # and @ are one)
			if (lookup_character(g[r]) == lookup_character(cand[i]))
				j = -1;
		if (j == n)
			g[k++] = cand[i];
	}
	return k;
}
//The font's own glyphs for menu_glyphs_find's characters (@ is #'s), as loadfont() makes them from
//font.lz77. All of the font again took longer than the blanking: with names that leave no three
//glyphs free in the whole list, half the list showed for a frame at a new page
static const char glyph_chars[] = "#$%[]_^=;:?!*+";
static const u32 glyph_font[sizeof(glyph_chars) - 1][8] = {
	{ 0x11111111, 0x11811811, 0x18888881, 0x11711711, 0x11611611, 0x15555551, 0x11511511, 0x11111111 },	//#
	{ 0x11118111, 0x11888881, 0x18418148, 0x11127471, 0x11646211, 0x15315135, 0x12555551, 0x11115111 },	//$
	{ 0x11111111, 0x28111881, 0x14811661, 0x11371111, 0x11136111, 0x15513511, 0x14411351, 0x11111121 },	//%
	{ 0x11688811, 0x11116811, 0x11116811, 0x11114711, 0x11114611, 0x11114511, 0x11455511, 0x11111111 },	//[
	{ 0x11688811, 0x11681111, 0x11681111, 0x11471111, 0x11461111, 0x11451111, 0x11455511, 0x11111111 },	//]
	{ 0x11111111, 0x11111111, 0x11111111, 0x11111111, 0x11111111, 0x11111111, 0x14555555, 0x11111111 },	//_
	{ 0x11114811, 0x11148181, 0x11114821, 0x27117371, 0x13461136, 0x11541115, 0x25134551, 0x11111111 },	//^
	{ 0x11111111, 0x11111111, 0x16888888, 0x11111111, 0x14666666, 0x11111111, 0x11111111, 0x11111111 },	//=
	{ 0x11881881, 0x11881881, 0x11661661, 0x11111111, 0x11111111, 0x11111111, 0x11111111, 0x11111111 },	//;
	{ 0x11111111, 0x11188111, 0x11166111, 0x11111111, 0x11166111, 0x11144111, 0x11111111, 0x11111111 },	//:
	{ 0x11888811, 0x18814881, 0x18811881, 0x13771111, 0x11366111, 0x11111111, 0x11255111, 0x11111111 },	//?
	{ 0x11188111, 0x11168111, 0x11168111, 0x11137111, 0x11111111, 0x11155111, 0x11144111, 0x11111111 },	//!
	{ 0x11118111, 0x12818181, 0x11286811, 0x11127111, 0x11264611, 0x12515251, 0x11115111, 0x11111111 },	//*
	{ 0x11116111, 0x11118111, 0x11118111, 0x14777777, 0x11116111, 0x11115111, 0x11115111, 0x11111111 },	//+
};
static void menu_glyphs_restore(void)
{
	int i;
	for (i = 0; glyph_chars[i]; i++)
		memcpy32((u32*)FONT_MEM + lookup_character(glyph_chars[i]) * 8, glyph_font[i], 32);
}
static void menu_glyphs_draw(int k, const char *g)
{
	int i, r;
	if (k < 2)
		return;
	for (i = 0; i < 2; i++)
	{
		u32 *t = (u32*)FONT_MEM + lookup_character(g[i]) * 8;
		for (r = 0; r < 7; r++)
			t[r] = i ? 0x0BBBBBBB : 0x0AAAAAAA;	//font palette colours 10 and 11
		t[7] = 0;
	}
	if (k == 3)
	{
		static const u32 chip[8] = { 0x00AAAAA0, 0x0AAAAAAA, 0x0AAAAAAA, 0x0AAAAAAA,
			0x0AAAAAAA, 0x0BBBBBBB, 0x00BBBBB0, 0 };	//7x7 as the text, corners cut, the
							//lowest two rows darker (the clock menu's chips)
		u32 *t = (u32*)FONT_MEM + lookup_character(g[2]) * 8;
		for (r = 0; r < 8; r++)
			t[r] = chip[r];
	}
}
static void menu_logo(const char *g)
{
	static const u8 shape[15] = { 1,1,1, 1,0,0, 1,1,1, 0,0,2, 2,2,2 };
	char c[2];
	int i;
	c[1] = 0;
	for (i = 0; i < 15; i++)
		if (shape[i])
		{
			c[0] = g[shape[i] - 1];
			drawtextat(i / 3, 26 + i % 3, c, 0);	//(as the page number: also before the page is scrolled in)
		}
}

//was: the game the marker was on, when the list is on screen (-1: draw all of it). On the same page
//only its line and the new one are drawn again: all of it, cleared first, took a frame or more with
//the list gone or half there (the game behind it can have an interrupt on every line), a black
//flicker at every step
int drawmenu(int sel, int was, char *g)
{
	int i, n, page, pages, first, have;
	char title[32], line[28];

	if (roms <= 1)
		return 0;
	page = sel / ROMS_PAGE;
	pages = (roms + ROMS_PAGE - 1) / ROMS_PAGE;
	first = page * ROMS_PAGE;
	n = roms - first < ROMS_PAGE ? roms - first : ROMS_PAGE;
	//g[4], rommenu's: the three glyphs (' ': none left), g[3] if no name in the whole list uses them.
	//The same glyphs on every page, if the names leave three: with a choice per page, the page being left
	//showed the new one's for a frame, and a name could have a character that was the last page's logo.
	//Per page they are looked for once, not at every step: the lines were drawn late then, half of them
	//a frame after the others
	if (was < 0)
		g[3] = menu_glyphs_find(0, roms, g) == 3;
	if (!g[3] && (was < 0 || was / ROMS_PAGE != page))
		for (i = menu_glyphs_find(first, n, g); i < 3; i++)
			g[i] = ' ';
	have = g[2] != ' ' ? 3 : g[1] != ' ' ? 2 : 0;
	if (was >= 0 && was / ROMS_PAGE == page)
	{
		//The picture reaches the first of the two lines while they are drawn, and is not past the
		//second (the game behind the list let the key through late): in the blanking then. The
		//next picture was the first complete one anyway, and this one had both markers
		i = REG_VCOUNT;
		if (i < 160 && i + 40 >= (4 + (was < sel ? was : sel) - first) * 8
			&& i < (5 + (was > sel ? was : sel) - first) * 8)
			while (REG_VCOUNT < 160);
		for (i = 0; i < n; i++)
		{
			if (first + i != sel && first + i != was)
				continue;
			line[0] = have == 3 ? g[2] : ' ';
			line[1] = ' ';
			strncpy(line + 2, menuname(first + i), 23);
			line[25] = 0;
			drawtextl(4 + i, line, first + i == sel, 25);
		}
		if (have >= 2 && (sel == first || was == first))	//(the first name's line has the logo's last row)
			menu_logo(g);
		return 0;
	}
	move_ui_wait();		//(the wait first: with it after cls the list was gone for a frame at every step,
	cls(1);			//a black flicker; cleared and drawn again in the same blanking it stays)
	if (!g[3] && was >= 0)
		menu_glyphs_restore();	//the last page's logo glyphs may be in a name of this one
	menu_glyphs_draw(have, g);
	draw_menu_header();
	title[0] = ' ';
	strncpy(title + 1, LANG->selectrom, 29);
	title[30] = 0;
	drawtext(2, title, -2);
	for (i = 0; i < n; i++)
	{
		line[0] = have == 3 ? g[2] : ' ';	//the chip, a space, the name
		line[1] = ' ';
		strncpy(line + 2, menuname(first + i), 23);	//(a header's title has 16; the logo is at column 26)
		line[25] = 0;
		drawtextl(4 + i, line, first + i == sel, 25);
		if (i == 0 && have >= 2)	//the logo (rows 0-4, over what the lines above left blank there) as soon
			menu_logo(g);		//as its rows are through: from the top down, ahead of the picture's lines
	}
	if (n == 0 && have >= 2)
		menu_logo(g);
	if (pages > 1)
		drawmenu_page(page, pages);
	return 0;
}

int getinput()
{
	static int lastdpad,repeatcount=0;
	int dpad;
	int keyhit=(oldinput^AGBinput)&AGBinput;
	oldinput=AGBinput;

	dpad=AGBinput&(UP+DOWN+LEFT+RIGHT);
	if(lastdpad==dpad) {
		repeatcount++;
		if(repeatcount<25 || repeatcount&3)	//delay/repeat
			dpad=0;
	} else {
		repeatcount=0;
		lastdpad=dpad;
	}
	EMUinput=0;	//disable game input
	return dpad|(keyhit&(A_BTN+B_BTN+START));
}
/*
void move_ui()
{
	ui_y_real = ui_y;
	move_ui_asm();
}

void cls(int chrmap)
{
	int i,len;
	u32 *scr=(u32*)SCREENBASE;
	if (chrmap&1)
	{
		len=0x540/4;
		for(i=0;i<len;i++)				//512x256
		{
			scr[i]=0x00000000;
		}
	}
	if(chrmap&2)
	{
		len=0x540/4+0x200;
		for(i=0x200;i<len;i++)				//512x256
		{
			scr[i]=0x00000000;
		}
	}
	ui_y=0;
	move_ui();
}
*/

/*
void drawtext(int row,char *str,int hilite)
{
	drawtextl(row,str,hilite,29);
}
void drawtextl(int row,char *str,int hilite,int len)
{
	u16 *here=SCREENBASE+row*32;
	int i=0;

	*here=hilite?0x500a:0x5000;
	hilite=(hilite<<12)+0x5000;
	here++;
	while(str[i]>=' ' && i<len) {
		here[i]=(str[i]-32)|hilite;
		i++;
	}
	for(;i<31;i++)
		here[i]=0x5000;
}
*/
/*
void setdarkness(int dark)
{
	darkness=dark;
	//int ui_layer_bit=(ui_border_visible==3 ? 4 : 8);
	//REG_BLDMOD=0x1FF ^ ui_layer_bit;
	//REG_BLDY=dark;					//Darken screen
	//REG_BLDALPHA=(0x10-dark)<<8;	//set blending for OBJ affected BG0
}

void setbrightnessall(int light)
{
	darkness=light|0x80;
//	REG_BLDMOD=0x00bf;				//brightness increase all
//	REG_BLDY=light;
}
*/

#if 0
void make_ui_visible()
{
	ui_border_visible|=1;
	
	loadfont();
	cls(3);
//	REG_WININ=0x3D3A;  //BG3 visible regardless of window
//	REG_WINOUT=0x3F28; //BG3 visible outside of window
	move_ui();
}

void make_ui_invisible()
{
	ui_border_visible&=~1;
//	REG_WININ=0x353A;  //settings back to normal
//	REG_WINOUT=0x3F20; 
//#if MOVIEPLAYER
//	reload_vram_page1();
//#endif
	move_ui();
}
#endif

// SGB auto border (#111): CGB+SGB games whose dry run in SGB mode gets no border in its 255
// frames, measured over the collection (tools: forced SGB mode, 3000 frames, with and without
// key presses). wait 0: the game sends no border, start it as GBC at once; 1-254: it sends the
// border after that many 8-frame steps; 255: it sends it only after key presses, which the dry
// run gives (Start and A in turn, io.s refreshNESjoypads), wait for it (1792 frames at most).
// Key: the first 4 title bytes, the header checksum ($014D) and the global checksum ($014E).
static const struct { u8 title[4]; u8 hc; u8 wait; u16 gc; } autoborder_table[] = {
	{{0x41,0x4E,0x50,0x41}, 0x2D,   0, 0x64DB},	// Soreike! Anpanman - Fushigi na Nikoniko Album (J)
	{{0x42,0x41,0x52,0x44}, 0x4E,   0, 0x9CD2},	// Barcode Taisen Bardigun (J) (Rev 1) (SGB Enhanced) (GB Compatible)
	{{0x42,0x41,0x52,0x44}, 0x4F,   0, 0x6824},	// Barcode Taisen Bardigun (J)
	{{0x42,0x41,0x53,0x53}, 0x35,  46, 0xC16E},	// Super Black Bass Pocket 3 (J)
	{{0x42,0x45,0x41,0x53}, 0xCF,  60, 0x1789},	// Kettou Beast Wars - Beast Senshi Saikyou Ketteisen (J)
	{{0x43,0x4F,0x4E,0x4B}, 0xB7, 255, 0x7EB9},	// Conker's Pocket Tales (UE)
	{{0x44,0x4F,0x4B,0x41}, 0x69,   0, 0x3FDF},	// Dokapon! - Millenium Quest (J)
	{{0x44,0x51,0x31,0x26}, 0x66,   0, 0xC280},	// Dragon Quest I & II (J); Yongzhe Dou Elong 1 & 2 (Unl) (C)
	{{0x44,0x51,0x4D,0x32}, 0xD9, 255, 0x05BA},	// Dragon Quest Monsters 2 - Maruta no Fushigi na Kagi - Ruka no Tabidachi (J) (Rev 1) (SGB E
	{{0x44,0x51,0x4D,0x32}, 0xDA, 255, 0x04BC},	// Dragon Quest Monsters 2 - Maruta no Fushigi na Kagi - Ruka no Tabadachi (J)
	{{0x44,0x51,0x4D,0x32}, 0xE6, 255, 0xF95B},	// Dragon Quest Monsters 2 - Maruta no Fushigi na Kagi - Iru no Bouken (J)
	{{0x44,0x54,0x20,0x47}, 0x92,  60, 0xA73A},	// DT - Lords of Genomes (J)
	{{0x44,0x57,0x31,0x26}, 0x64,   0, 0x2349},	// Dragon Warrior I & II (U)
	{{0x44,0x57,0x4D,0x32}, 0xD9, 255, 0x853C},	// Dragon Warrior Monsters 2 - Tara's Adventure (U)
	{{0x44,0x57,0x4D,0x32}, 0xE7, 255, 0x859E},	// Dragon Warrior Monsters 2 - Cobi's Journey (U)
	{{0x48,0x2D,0x4D,0x4F}, 0xB1,   0, 0xE5F7},	// Harvest Moon 2 GBC (E)
	{{0x48,0x2D,0x4D,0x4F}, 0xBC,   0, 0x271C},	// Harvest Moon 2 GBC (U)
	{{0x48,0x2D,0x4D,0x4F}, 0xBD,   0, 0xB3DC},	// Harvest Moon 2 GBC (G)
	{{0x48,0x41,0x52,0x56}, 0x6F,  46, 0x834C},	// Harvest Moon GB (U) [GBC, US]
	{{0x48,0x41,0x52,0x56}, 0x8C,  45, 0x4F63},	// Harvest Moon GB (G)
	{{0x48,0x41,0x52,0x56}, 0x8C,  45, 0xA6D6},	// Harvest Moon GB (E)
	{{0x48,0x4F,0x4C,0x45}, 0x2A,   0, 0x640D},	// Hole in One Golf (U)
	{{0x48,0x4F,0x54,0x53}, 0x09,   0, 0x9E9A},	// Hot Wheels - Stunt Track Driver (UE)
	{{0x4B,0x41,0x52,0x41}, 0x63,  53, 0xC45B},	// Karamuchou ha Oosawagi! - Okawari! (J)
	{{0x4B,0x41,0x52,0x41}, 0x69,  53, 0xF8D0},	// Karamuchou ha Oosawagi! - Porinkiis to Okashina Nakamatachi (J)
	{{0x4B,0x41,0x53,0x45}, 0xC4,  57, 0x2E79},	// Kaseki Sousei Reborn II - Monster Digger (J)
	{{0x4B,0x41,0x57,0x41}, 0x2B,   0, 0x326C},	// Kawa no Nushi Tsuri 4 (J)
	{{0x4B,0x49,0x4E,0x44}, 0xE3,  60, 0x8005},	// Kindaichi Shounen no Jikenbo - 10nenme no Shoutaijou (J)
	{{0x4D,0x46,0x20,0x43}, 0x08,  42, 0x6D6C},	// Monster Farm Battle Card GB (J)
	{{0x4D,0x4B,0x41,0x50}, 0x25,   0, 0x4697},	// Mary-Kate & Ashley - Pocket Planner (UE)
	{{0x4D,0x4F,0x4E,0x53}, 0xB6,   0, 0x2051},	// Sheng Shou Wu Yu - Shen Long Chuan Shuo (Unl) (C) (Multicart Rip) [Header Fix]
	{{0x4D,0x4F,0x4E,0x53}, 0xB6,   0, 0xE11B},	// Sheng Shou Wu Yu - Shen Long Chuan Shuo (Unl) (C) (Multicart Rip)
	{{0x4D,0x52,0x20,0x43}, 0x00,  42, 0x196D},	// Monster Rancher Battle Card GB (U)
	{{0x4D,0x53,0x50,0x41}, 0x47,   0, 0x5298},	// Ms. Pac-Man - Special Color Edition (SGB Enhanced) (GB Compatible) (U)
	{{0x4D,0x55,0x53,0x48}, 0x85,   0, 0xC17F},	// Get Mushi Club - Minna no Konchu Daizukan (J)
	{{0x4E,0x50,0x20,0x4D}, 0xD3,   0, 0x19E8},	// Nintendo Power Menu Program (J)
	{{0x4E,0x50,0x4D,0x45}, 0x6D,   0, 0x18E8},	// Loppi Puzzle Magazine - Nintendo Power Menu (J)
	{{0x50,0x41,0x43,0x2D}, 0xAB,   0, 0xD09A},	// Pac-Man - Special Color Edition (SGB Enhanced) (GB Compatible) (U)
	{{0x50,0x41,0x43,0x48}, 0x6B,  53, 0xD7CB},	// Pachi Pachi Pachi-Slot - New Pulsar Hen (J)
	{{0x50,0x41,0x57,0x41}, 0xBB,   0, 0xA977},	// Power Pro Kun Pocket 2 (J)
	{{0x50,0x4F,0x43,0x4B}, 0x62,   0, 0xF8B7},	// Pocket King (J)
	{{0x50,0x4F,0x43,0x4B}, 0xB6,   0, 0x7E6B},	// Pocket Monsters GO!GO!GO! (Unl) (C)
	{{0x50,0x4F,0x4B,0x45}, 0x1F, 255, 0xB440},	// Pokemon Trading Card Game (E) (En,Es,It) (Rev 1) (SGB Enhanced) (GB Compatible)
	{{0x50,0x4F,0x4B,0x45}, 0x20, 255, 0xC869},	// Pokemon Trading Card Game (SGB Enhanced) (GB Compatible) (E)
	{{0x50,0x4F,0x4B,0x45}, 0x27, 255, 0x49CD},	// Pokemon Trading Card Game (E) (En,Fr,De) (Rev 1) (SGB Enhanced) (GB Compatible)
	{{0x50,0x4F,0x4B,0x45}, 0x28, 255, 0x5E22},	// Pokemon Trading Card Game (E) (En,Fr,De) (SGB Enhanced) (GB Compatible)
	{{0x50,0x4F,0x4B,0x45}, 0x9B,  53, 0x41CB},	// Pocket Bomberman (UE)
	{{0x50,0x4F,0x4B,0x4D}, 0x28,   0, 0x5208},	// Feng Kuang Da Fu Weng (Unl) (C) (Multicart Rip) [Header Fix]
	{{0x50,0x4F,0x4B,0x4D}, 0x2A,   0, 0xE11B},	// feng kuang da fu weng (unlicensed, chinese) (multicart rip) [raw dump]
	{{0x50,0x50,0x20,0x53}, 0xAE,   0, 0xB727},	// Power Pro Kun Pocket (Rev 1) (J)
	{{0x50,0x50,0x20,0x53}, 0xAF,   0, 0xC4E9},	// Power Pro Kun Pocket (SGB Enhanced) (GB Compatible) (J)
	{{0x52,0x49,0x56,0x45}, 0x5E,   0, 0xBFE5},	// Legend of the River King 2 (E)
	{{0x52,0x49,0x56,0x45}, 0x69,   0, 0xBFE5},	// Legend of the River King 2 (U)
	{{0x52,0x4F,0x42,0x4F}, 0x1D,  53, 0x9E0A},	// Robot Ponkottsu - Moon Version (J)
	{{0x52,0x4F,0x42,0x4F}, 0x49,  53, 0x0453},	// Robot Ponkottsu - Star Version (J)
	{{0x52,0x4F,0x42,0x4F}, 0x76,  53, 0x4527},	// Robot Poncots - Comic Bom Bom Special Version (SGB Enhanced) (GB Compatible) (J)
	{{0x52,0x4F,0x42,0x4F}, 0x8D,  53, 0xFD8C},	// Robot Ponkottsu - Sun Version (J)
	{{0x53,0x55,0x4E,0x00}, 0x89,  53, 0xDA57},	// Robopon - Sun Version (U)
	{{0x53,0x55,0x50,0x45}, 0x54,   0, 0x0C51},	// Bakukyuu Renpatsu!! Super B-Daman - Gekitan! Rising Valkyre!! (J)
	{{0x53,0x75,0x70,0x65}, 0xDF,  57, 0xE11B},	// Super Fighters '99 (Unl) (C)
	{{0x54,0x44,0x20,0x4F}, 0x99,   0, 0x5221},	// Test Drive Off-Road 3 (U)
	{{0x54,0x48,0x45,0x20}, 0x79,  49, 0xB4FC},	// Legend of the River King GB (U) [GBC, US]
	{{0x54,0x48,0x45,0x20}, 0x86,  49, 0xF253},	// Legend of the River King GB (G)
	{{0x54,0x48,0x45,0x20}, 0xAA,  49, 0x0979},	// Legend of the River King GB (E)
	{{0x54,0x4E,0x4E,0x20}, 0x6C,  46, 0xDDE6},	// TNN Outdoors Fishing Champ (U)
	{{0x56,0x41,0x53,0x54}, 0x75,   0, 0x67A5},	// Fire Bird GB Cheat Code Card (Unl) (C)
	{{0x5A,0x4F,0x43,0x4B}, 0xC0,   0, 0xE11B},	// Rockman DX3 (Unl) (C)
};

// The dry run's picture and sound are thrown away at the reboot: run it without sound and
// unthrottled (#175), showing the frames as they come. frame_work calls autoborder_frame
// every frame of the dry run while the game runs (not in the ROM menu's preview); loadcart
// calls autoborder_end.
void autoborder_frame(void)
{
	*(vu16*)0x4000084 = 0;			// sound off (SOUNDCNT_X; a game's NR52 write turns it on)
	novblankwait = 1;			// no wait for VBlank (run() sets it back to 0, as after the menu)
}
void autoborder_end(int reboot)		// reboot: the dry run got its border, else another game loads
{
	if (_autoborderstate != 1 || novblankwait != 1)	// no loading screen (not started, or the
		return;					// ROM menu's preview: run() keeps it 0)
	novblankwait = 0;
	if (reboot)
	{
		*(vu16*)0x4000084 = 0x80;	// sound on before Sound_reset writes the mixer
		setdarkness(0);
		cls(3);
		loadfont();			// known-good font state for the game
		make_ui_invisible();
	}
}

// -1: not listed (255 frames); otherwise the wait as above. Called by loadcart for the dry run.
int autoborder_lookup(const u8 *rom)
{
	int i;
	u16 gc = (rom[0x14E] << 8) | rom[0x14F];
	for (i = 0; i < (int)(sizeof(autoborder_table) / sizeof(autoborder_table[0])); i++)
	{
		if (autoborder_table[i].gc == gc && autoborder_table[i].hc == rom[0x14D] &&
			memcmp(autoborder_table[i].title, rom + 0x134, 4) == 0)
			return autoborder_table[i].wait;
	}
	return -1;
}
