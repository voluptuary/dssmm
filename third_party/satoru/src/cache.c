#include "includes.h"

#define page_size (16)
#define page_size_2 (page_size*1024)

#define CRAP_AMOUNT 512

u8 *const bank_1=(u8*)0x06010000-CRAP_AMOUNT;

#if MOVIEPLAYER
int cache_queue_cursor;
u16 prgcache[MAX_CACHE_SIZE];
u8* cache_location[MAX_CACHE_SIZE];
u8* cachebase;
u8 cachepages;
u32* pageoffsets;
#endif

//a 16 KB bank of the ROM as the cart has it (INSTANT_PAGES can point to a copy: bank 0 in VRAM,
//cheats.c's banks with Game Genie codes)
const u8 *rom_page(const u8 *rom_base, int i)
{
#if USETRIM
	const u32 *p=(const u32*)rom_base;
	if (*p==TRIM)
	{
		return rom_base+p[2+i];
	}
#endif
	return rom_base+16384*i;
}

u8 *make_instant_pages(u8* rom_base)
{
	//this is for cases where there is no caching!
	u32 *p=(u32*)rom_base;
	u8 *page0_rom;
//	u8 cartsizebyte;
	int i;
	
#if MOVIEPLAYER
	if (usingcache)
	{
		return rom_base;
	}
#endif

#if USETRIM
	if (*p==TRIM)
	{
		p+=2;
//		num_pages=p[0]/4-8;
//		page_mask=num_pages-1;
		for (i=0;i<256;i++)
		{
			u32 off=p[i];
			INSTANT_PAGES[i]=rom_base+(off<=0x02000000 ? off : 0);//&page_mask];
		}
	}
	else
#endif
	{
//		num_pages=(2<<rom_base[148]);
//		page_mask=num_pages-1;
		for (i=0;i<256;i++)
		{
			INSTANT_PAGES[i]=rom_base+16384*(i);//&page_mask);
		}
	}
	page0_rom=INSTANT_PAGES[0];
//	cartsizebyte=page0_rom[0x148];

//	if (cartsizebyte>0)
	{
		//copy bank 0 to VRAM
//		memcpy(bank_1,page0_rom,16384);
		extern const u8 *layout_bild;	//(layout.c: translated code lies there)
		if (layout_bild) INSTANT_PAGES[0]=(u8*)layout_bild;
		else
		{
		memcpy(bank_1,page0_rom,16384+CRAP_AMOUNT);
		INSTANT_PAGES[0]=bank_1;
		}
	}
	{
		extern void cheat_stale(void);
		cheat_stale();		//(a game started again with Game Genie codes on: cheats.c)
	}
	code_pages();		//(layout.c)
	return page0_rom;
}

#if !MOVIEPLAYER
void init_cache() {}
#endif

static int sachen_unscramble(int a)
{
	return (a&0xFFAC) | ((a&0x40)>>6) | ((a&0x10)>>3) | ((a&0x02)<<3) | ((a&0x01)<<6);
}

//Scrambled Sachen carts check the logo tiles the boot ROM left in VRAM against a table (else they
//wait forever). The boot ROM reads the logo while the cart is still locked: from $0180-$01B3,
//scrambled. Satoru starts without a boot ROM: make those tiles (and the (R) and the map) here.
extern u32 DIRTY_TILE_BITS[];
static void boot_logo(const u8 *rom, int scrambled)
{
	static const u8 reg[8]={0x3C,0x42,0xB9,0xA5,0xB9,0xA5,0x42,0x3C};
	u8 *v=XGB_VRAM+0x10;
	int i, j;
	for (i=0; i<48; i++)
	{
		int b=rom[scrambled ? sachen_unscramble((0x104+i)|0x80) : 0x104+i];
		for (j=0; j<2; j++)
		{
			int n=(j ? b : b>>4) & 15, k, r=0;
			for (k=3; k>=0; k--)
				r=(r<<2) | (((n>>k)&1)*3);
			v[0]=v[2]=r;
			v+=4;
		}
	}
	for (i=0; i<8; i++)
		XGB_VRAM[0x190+i*2]=reg[i];
	for (i=0; i<12; i++)
	{
		XGB_VRAM[0x1904+i]=i+1;
		XGB_VRAM[0x1924+i]=i+13;
	}
	XGB_VRAM[0x1910]=0x19;
	memset(DIRTY_TILE_BITS, 0xFF, 48);
	memset(dirty_map_words, 0xFF, 64);
}

void sachen_boot_logo(const u8 *rom)
{
	boot_logo(rom, 1);
}

//Exodus, Joshua and the Bibles write "is a registered trademark of Nintendo of America, Inc." below the logo and scroll both
//up: the sentence began in the middle
extern int wisdom_tree(const u8 *p);	//main.c
void wisdom_boot_logo(const u8 *rom)
{
	if (wisdom_tree(rom))
		boot_logo(rom, 0);
}

//Sachen multicarts (mappers.s): bank 0 copy with another 16KB bank, its $0100-$01FF page
//unscrambled on scrambled carts (address bits 0<->6 and 1<->4 swapped). VRAM: 16-bit writes.
//kind: mappers.s sachen_kind. 1: every bank's page is scrambled. 2 (8-in-1, its own logo): the menus'
//pages are plain ("nop / jp $73D0" at $0100) and the games' scrambled as on their own carts, and its
//start code jumps to $0100 of the game's bank: scrambled where the entry point's nop / jp only
//shows unscrambled. (Without that the jump ran "nop / nop / nop / ld hl,$00CE / ... call z,$8800"
//and where that ended depended on what the memory behind held: the build's layout.)
void sachen_fill0(void)
{
	memset32(bank_1, 0xFFFFFFFF, 16384+CRAP_AMOUNT);
}

void sachen_copy0(const u8 *src, int kind)
{
	int i;
	int scrambled = kind == 1;
	if (kind == 2 && !(src[0x100] == 0x00 && src[0x101] == 0xC3))
	{
		scrambled = src[sachen_unscramble(0x100)] == 0x00 && src[sachen_unscramble(0x101)] == 0xC3;
	}
	memcpy32(bank_1, src, 16384+CRAP_AMOUNT);
	if (scrambled)
	{
		u16 *d = (u16*)(bank_1 + 0x100);
		for (i = 0; i < 256; i += 2)
		{
			d[i>>1] = src[sachen_unscramble(0x100+i)] | (src[sachen_unscramble(0x101+i)] << 8);
		}
	}
}

#if MOVIEPLAYER

void init_cache()
{
	int i;
	u8* dest=ewram_start;
	
#if RESIZABLE
	u8 *end_of_cache=END_of_exram;
#else
	u8 *end_of_cache=(u8*)(&END_OF_EXRAM);
#endif
	if (!usingcache) return;
	
//	g_banks[0]=0;
//	g_banks[1]=1;
	
	cachebase=dest;
	cachepages=(end_of_cache-cachebase)/page_size_2;
	//set up cache locations, first few are sequential
	for (i=0;i<cachepages;i++)
	{
		cache_location[i+1]=cachebase+page_size_2*i;
	}
	//extra page in VRAM to accelerate games
	cache_location[0]=bank_1;
	cachepages++;
	
	clear_instant_prg();
	flushcache();
//	usingcompcache=0;
}

void flushcache()
{
	int i;

	for (i=0;i<cachepages;i++)
	{
		prgcache[i]=65535;
	}
	cache_queue_cursor=0;
}

void clear_instant_prg()
{
	int i;
	int l = 256;
	u32 *instant_prg = (u32*)INSTANT_PAGES;
	for (i=0;i<l;i++)
	{
		instant_prg[i]=0xC0000000;
	}
}

void regenerate_instant_prg()
{
	int i;
	u8**instant_prg=INSTANT_PAGES;

	for (i=0;i<cachepages;i++)
	{
		int p=prgcache[i];
		if (p<65535)
		{
			instant_prg[p]=cache_location[i];
		}
	}
}

void loadcachepage(int i,int bank) //i=slot, bank=bank that goes into the slot
{
	u8 *dest;
	if (usinggbamp)
	{
		FAT_fseek(rom_file, bank*page_size_2,SEEK_SET);
		dest =cache_location[i];
		FAT_fread(dest,1,page_size_2,rom_file);
	}
	else
	{
		dest =cache_location[i];
		memcpy(dest,romstart+bank*page_size_2,page_size_2);
		waitframe();
		waitframe();
		waitframe();
	}
}

void getbank(int kilobyte)
{
	int bank;
	u32 i,j;
	int slotcontent;
//	u8 *src, *dest;
	u32 *banks=g_banks;
	bank=kilobyte/page_size;
	
	//page is in cache?
	for (i=0;i<cachepages;i++)
	{
		if (prgcache[i]==bank)
		{
			return;
		}
	}
	
slot_is_locked:
	i=cache_queue_cursor;
	cache_queue_cursor++;
	slotcontent=prgcache[i];
	if (cache_queue_cursor>=cachepages) cache_queue_cursor=0;

	for (j=0;j<2;j++)
	{
		if (slotcontent!=65535)
		{
			if (banks[j]*16/page_size==slotcontent)
			{
				goto slot_is_locked;
			}
		}
	}
	prgcache[i]=bank;

#if 0
	if (usingcompcache)
	{
		int srcoffset;
		srcoffset = 16 + pageoffsets[bank];
//		dest = (u8*)06014000;
//		FAT_fseek(rom_file,srcoffset,SEEK_SET);
//		src=FAT_fread_16(dest,1,16384,rom_file);

		dest = cachebase+0x4000*cachepages;
		FAT_fseek(rom_file,srcoffset,SEEK_SET);
		FAT_fread(dest,1,16384,rom_file);
		src=dest;
		dest =cachebase+0x4000*i;
		depack(src,dest);
	}
	else
#endif
	loadcachepage(i,bank);
}

void get_rom_map()
{
	u32 *banks=g_banks;
	u8**memmap = g_memmap_tbl;
	u8**instant_prg = INSTANT_PAGES;
	int i;
	int j;

	for (i=0;i<2;i++)
	{
		u8* data=instant_prg[banks[i]]-(i*16384);
		for (j=0;j<4;j++)
		{
			memmap[i*4+j]=data;
		}
	}
}
void update_cache()
{
	//updates the cache's state, and all the lookup tables
	//also fixes the memory map and vram map
	u32 *banks=g_banks;
	int i;

	clear_instant_prg();
	for (i=0;i<2;i++)
	{
		getbank(banks[i]*16);
	}
	regenerate_instant_prg();
	get_rom_map();
}

#if RESIZABLE
void add_exram()
{
	GBC_exramsize=0x6000;
	GBC_exram=END_of_exram-GBC_exramsize;
	memset(GBC_exram,0,GBC_exramsize);
	END_of_exram=GBC_exram;
	init_cache();
	update_cache();
}
#endif

/*
void reload_vram_page1()
{
	int i=cachepages-2;
	int bank=prgcache[i];
	if (bank<65535)
	{
		loadcachepage(i,bank);
	}
}
*/

#endif
