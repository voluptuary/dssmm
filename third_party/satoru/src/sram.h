#ifndef __SRAM_H__
#define __SRAM_H__

extern int totalstatesize;		//how much SRAM is used
extern u32 sram_owner;

//extern u8 *buffer1;
//extern u8 *buffer2;
//extern u8 *buffer3;

typedef struct {
	u16 size;	//header+data
	u16 type;	//=STATESAVE or SRAMSAVE
	u32 uncompressed_size;
	u32 framecount;
	u32 checksum;
	char title[32];
} stateheader;

#define GAME_PAL_SLOTS 8
#define CUSTOM_PALS 3
typedef struct {		//(modified stateheader)
	u16 size;
	u16 type;	//=CONFIGSAVE
	char display;		//bit 0: GBC colours as the GBC's LCD shows them, bit 1: quick save key on (was: stretched screen), bits 2-4: menu language (0 in older saves), bit 5: full screen, bit 6: full screen 4:3, bit 7: full screen 10:9
	char palettebank;
	char misc;
	char live_sram;		//1: the owner (sram_checksum) is a 32KB game, its cart RAM lives at 8000-ffff
	u32 sram_checksum;	//checksum of rom using SRAM e000-ffff (8000-ffff with live_sram)
	u32 zero;	//=0
	char reserved4[32];  //="CFG"
	u8 game_pal[GAME_PAL_SLOTS * 5];	//palettes chosen by hand: checksum (LE) + palette per game, newest first (not in older, 48-byte configs)
	u16 custom_pal[CUSTOM_PALS][12];	//own palettes (ui.c editor): background, sprites 1, sprites 2; bit 15 of [0]: saved
} configdata;

void bytecopy(u8 *dst,u8 *src,int count);
int GetGamePaletteNumber(u8 *rom);
int get_custom_palette(int n, u16 *cols);
void save_custom_palette(int n, const u16 *cols);
void custom_paletteinit(u16 *dest, int index);
void flush_end_sram(void);
void flush_xgb_sram(void);
void getsram(void);

u32 checksum_this(void);
u32 checksum_mem(u8 *p);
u32 checksum_romnum(int romNumber);
u32 checksum_this_old(void);	//older versions' key (sram.c)
u32 checksum_romnum_old(int romNumber);
//u32 checksum(u8 *p);

void writeerror(void);
int updatestates(int index,int erase,int type);
int twodigits(int n,char *s);
void getstatetimeandsize(char *s,int time,u32 size,u32 freespace);
stateheader* drawstates(int menutype,int *menuitems,int *menuoffset, int needed_size);
void managesram(void);
void savestatemenu(void);
int findstate(u32 checksum,int type,stateheader **stateptr);
void uncompressstate(int rom,stateheader *sh);
int using_flashcart(void);
void quickload(void);
void autoload(void);
void quicksave(void);
int backup_gb_sram(int called_from);
int menu_stack(int (*f)(u32), u32 arg);	//f(arg) with its stack in EWRAM: for what goes deep in a menu
int save_new_sram(u8 *SRAM_SOURCE);	//1, or minus the new entry's size if it doesn't fit
int get_saved_sram(void);
void autosave_work(u32 *work, int set);
void autosave_went_on(void);
int repack_this_sram(void);	//clock menu: the cart RAM into this game's packed save
void cartram_menu_store(int off, int n);	//clock menu: n changed bytes of cart RAM at off into the save
void register_sram_owner(void);
void no_sram_owner(void);
void setup_sram_after_loadstate(int packed);
int find_rom_number_by_checksum(u32 sum);
int find_rom_of_entry(const stateheader *sh);
int findgame(int type, stateheader **stateptr);
void loadstatemenu(void);
void writeconfig(void);
void readconfig(void);
#define CFG_CHEATS_MAX 256	//bytes behind a config for the cheats switched on, all games' (cheats.c cheat_remember)
int config_cheats_load(u8 *rec, int max);
int config_cheats_store(u32 sum, const u8 *rec, int n);

static __inline u32 get_sram_owner()
{
	return sram_owner;
}
void auto_save_sram_hook(void);
extern u8 sram_flags[2];	//sram.c (an array: two bytes apart cost 4 of .sbss)
#define sram_unpacked sram_flags[0]
extern u8 rom_preview;
void sram_preview_leave(void);
void sram_preview_end(void);
#define RTC_SLOTS_SIZE 26
extern u8 rtc_slots[RTC_SLOTS_SIZE];	//rtc.c: kept in configdata.reserved4 after "CFG\0"
void rtc_store_config(void);

#endif
