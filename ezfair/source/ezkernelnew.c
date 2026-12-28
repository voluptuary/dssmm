/* EZ-FLASH AIR upstream (Apache-2.0); DSSMM browser navigation,
   bounds fixes, NOR catalog safety and artwork, long-name aliases, Recents,
   Favorites, NOR carousel art and built-in GBAtxt (.txt/.md), 2026-12-16. */
/* DSSMM (2026-12-27): add the themed Info page to Settings. */
/* DSSMM (2026-12-28): center the Info board row and outline the logo. */
/* DSSMM (2026-12-27): draw Online Help as a striped panel over the NOR grid. */
/* DSSMM (2026-12-05): align Settings categories and immediate edits with DE. */
/* DSSMM (2026-12-05): use shared SD settings for Interface changes. */
/* DSSMM (2026-12-05): add the Settings categories and Interface editor. */
/* DSSMM (2026-12-05): add Start navigation and runtime appearance controls. */
/* DSSMM (2026-12-05): render selected Title/Box artwork in the AIR NOR list. */
/* DSSMM (2026-12-04): persist artwork styles and stage SD list writes safely. */
/* DSSMM (2026-12-09): clear a band before boot error text so it stays
   readable over the splash art (stock splash is plain; themed splash
   carries the health-warning text in the same band). */
#include <gba_video.h>
#include <gba_interrupt.h>
#include <gba_systemcalls.h>
#include <gba_input.h>
#include <stdio.h>
#include <stdlib.h>
#include <gba_base.h>
#include <gba_dma.h>
#include <gba_sound.h>
#include <string.h>
#include <stdarg.h>
#include <gba_timers.h>

#include "air_settings.h"
#include "ez_define.h"
#include "ff.h"
#include "draw.h"
#include "ezkernel.h"
#include "launcher_navigation.h"
#include "start_art.h"
#include "launcher_favourites.h"
#include "launcher_names.h"
#include "Ezcard_OP.h"
#include "saveMODE.h"
#include "RTC.h"
#include "NORflash_OP.h"
#include "lang.h"
#include "GBApatch.h"
#include "showcht.h"
#include "helpwindow.h"
#include "fat_table_builder.h"


extern const u32 satoru_lz[]; /* LZ77-built Satoru core (see satoru_payload.s). */
extern const u32 pocketnes_lz[]; /* LZ77 PocketNES plugin (see pocketnes_payload.s). */
extern const u32 image_lz[]; /* LZ77 image viewer plugin (see image_payload.s). */
extern const u32 a26_lz[]; /* LZ77 Atari 2600 plugin (see a26_payload.s). */
extern const u32 pceadvance_lz[]; /* PCEAdvance ROM plugin (see pceadvance_payload.s). */
extern const u32 gbavid_lz[]; /* LZ77 GBAvid plugin (see gbavid_payload.s). */
extern const u32 s8gba_lz[]; /* LZ77 S8GBA plugin (see s8gba_payload.s). */
extern const u32 gbamp3_lz[]; /* LZ77 GBAmp3 plugin (see gbamp3_payload.s). */
extern const u32 gbatxt_lz[]; /* LZ77 GBAtxt plugin (see gbatxt_payload.s). */

#include "icon_IMG.h" /* DSSMM system icon for image files (type 8). */
#include "icon_a26.h" /* DSSMM system icon for .a26 files (type 9). */
#include "icon_PCE.h" /* DSSMM system icon for .pce files (type 10). */
#include "icon_video.h" /* DSSMM system icon for .agv files (type 11). */
#include "icon_music.h" /* DSSMM system icon for .mp3 files (type 13). */
#include "icon_TXT.h" /* DSSMM system icon for .txt files (type 14). */
#include "icon_SMS.h" /* DSSMM system icon for SEGA 8-bit files (type 12). */
#include "icon_GBC.h" /* DSSMM system icon for type 1 (.gbc) files. */
#include "icon_GG.h" /* DSSMM system icon for type 12 (.gg) files. */
#include "icon_SG.h" /* DSSMM system icon for type 12 (.sg) files. */
#include "icon_sc3000.h" /* DSSMM system icon for type 12 (.sc) files. */
#include "icon_CV.h" /* DSSMM system icon for type 12 (.col) files. */

/* File-type list icon, extension-aware inside the SEGA 8-bit type. */
static const u16 *Air_FileTypeIcon(const char *filename, u32 type)
{
	switch(type) {
		case 0: return (u16*)gImage_icon_gba;
		case 1: return (u16*)gImage_icon_GBC;
		case 2: return (u16*)gImage_icon_GB;
		case 3: return (u16*)gImage_icon_FC;
		case 8: return (u16*)gImage_icon_IMG;
		case 9: return (u16*)gImage_icon_a26;
		case 10: return (u16*)gImage_icon_PCE;
		case 11: return (u16*)gImage_icon_video;
		case 13: return (u16*)gImage_icon_music;
		case 15: return (u16*)gImage_icon_TXT;
		case 14: return (u16*)gImage_icon_TXT;
		case 12: {
			const char *ext = filename ? strrchr(filename, '.') : NULL;
			ext = ext ? ext + 1 : "";
			if(!strcasecmp(ext, "gg")) return (u16*)gImage_icon_GG;
			if(!strcasecmp(ext, "sg")) return (u16*)gImage_icon_SG;
			if(!strcasecmp(ext, "sc")) return (u16*)gImage_icon_SC3000;
			if(!strcasecmp(ext, "col")) return (u16*)gImage_icon_CV;
			return (u16*)gImage_icon_SMS;
		}
		default: return (u16*)gImage_icon_other;
	}
}



FM_FILE_FS pFilename_buffer[MAX_files]EWRAM_BSS;
FM_NOR_FS pNorFS[MAX_NOR]EWRAM_BSS;
FM_Folder_FS pFolder[MAX_folder]EWRAM_BSS;

/* exFAT entries have no 8.3 alias; names >= 100 chars cannot fit the
   record filename[100] and were dropped at scan. Preserve up to 8
   full LFNs per directory scan in this overflow table and resolve
   them in File_io_name/Folder_io_name so launch/art paths address
   the real file instead of a truncated prefix (DE a948b93 class).
   Slots are reset at each scan; files beyond the table stay visible
   with their truncated display name but unresolvable (open fails)
   rather than being dropped or aliased to a shorter prefix file. */
#define LAUNCHER_LONGNAME_SLOTS 8
static char launcher_longname_table[LAUNCHER_LONGNAME_SLOTS][256]EWRAM_BSS;
static u8 launcher_longname_file_slot[MAX_files]EWRAM_BSS;
static u8 launcher_longname_folder_slot[MAX_folder]EWRAM_BSS;
static u32 launcher_longname_count;

FM_FILE_FS pFilename_temp;
FM_Folder_FS pFolder_temp;

u32 FAT_table_buffer[FAT_table_size/4]EWRAM_BSS;
u8 pReadCache [MAX_pReadCache_size]EWRAM_BSS;

u8 NOR_FAT_buffer[NOR_FAT_SIZE]EWRAM_BSS;

TCHAR currentpath[MAX_path_len];//
TCHAR currentpath_temp[MAX_path_len];

u16 p_folder_select_show_offset[100]EWRAM_BSS;
u8 p_folder_select_file_select[100]EWRAM_BSS;
u32 folder_select;

#define MAX_RECENT 10
#define RECENT_PATH_MAX 128
char p_recently_play[MAX_RECENT][RECENT_PATH_MAX]EWRAM_BSS;
u32 recent_total = 0;
static char air_favourites[AIR_MAX_FAVOURITES][AIR_FAVOURITE_PATH_MAX]EWRAM_BSS;
static u32 air_favourite_total;

u32 game_total_SD;
u32 game_total_NOR;
u32 folder_total;

u32 gl_currentpage;
u32 gl_norOffset;
u16 gl_select_lang;
u16 gl_engine_sel;


// Persisted in the existing artwork settings word; retain the legacy 0 and 1.
enum ThumbnailMode
{
	ThumbnailOff = 0,
	ThumbnailShared = 1,
	ThumbnailTitle = 2,
	ThumbnailBox = 3,
	ThumbnailCarouselTitle = 4,
	ThumbnailCarouselBox = 5,
	ThumbnailVerticalTitle = 6,
	ThumbnailVerticalBox = 7
};

u16 gl_show_Thumbnail;
static u16 air_clean_list;
static u16 air_animations = 1;
static u16 air_sounds = 1;
static u16 air_side_equal;
static u16 air_boot_mode;
static const char *const air_boot_mode_names[] = {"Menu", "Clean", "Addon"};
static const char *const air_quickstart_names[] = {"START", "SELECT", "L", "A", "B"};
static const u16 air_quickstart_masks[] = {KEY_START, KEY_SELECT, KEY_L, KEY_A, KEY_B};
static u16 air_quickstart_key;
static u16 air_last_launch_addon;
static unsigned thumb_load_generation;
static u16 air_art_border;
static u16 air_rounded_corners;
static const char *const air_art_border_names[] = {"Off", "Accent", "Black", "Grey", "White"};
static const char *const air_rounded_names[] = {"Off", "Full", "No Start"};
static u16 air_clock_24_hour = 1;
static u16 air_list_folders;
static u16 air_hide_system_files = 1;
static u16 air_list_art_position = 2;
static const char *const air_list_art_names[] = {"Center", "Top", "Bottom"};
static u32 air_sd_launchable_file_count;
u16 gl_ingame_RTC_open_status;


u8 __attribute__((aligned(4)))GAMECODE[4];

FATFS EZcardFs;
FILINFO fileinfo;
DIR dir;
FIL gfile;
u8 dwName;

u16 gl_reset_on;
//u16 gl_rts_on;
//u16 gl_sleep_on;
u16 gl_cheat_on;


u16 gl_auto_save_sel;
u16 gl_ModeB_init;



u8 __attribute__((aligned(4)))Tempbuff[16];
//----------------------------------------

u16 SAV_info_buffer [0x200]EWRAM_BSS;

/* Long names are displayed truncated but addressed through FatFs's unique 8.3
   alias, so launching, deleting or loading art cannot target a shorter file
   with the same prefix. */
static TCHAR *File_io_name(FM_FILE_FS *file)
{
	if(file >= pFilename_buffer && file < pFilename_buffer + MAX_files)
	{
		u8 slot = launcher_longname_file_slot[file - pFilename_buffer];
		if(slot)
			return (TCHAR *)launcher_longname_table[slot - 1];
	}
	return (TCHAR *)LauncherIoName(file->filename, file->altname);
}

static TCHAR *Folder_io_name(FM_Folder_FS *folder)
{
	if(folder >= pFolder && folder < pFolder + MAX_folder)
	{
		u8 slot = launcher_longname_folder_slot[folder - pFolder];
		if(slot)
			return (TCHAR *)launcher_longname_table[slot - 1];
	}
	return (TCHAR *)LauncherIoName(folder->filename, folder->altname);
}

static int Store_file_record(FM_FILE_FS *file, const char *name,
	const char *altname, u32 filesize)
{
	if(!LauncherStoreName(file->filename, sizeof(file->filename),
		file->altname, sizeof(file->altname), name, altname))
	{
		size_t len = name ? strlen(name) : 0;
		if(len >= sizeof(file->filename) && len < 256 &&
		   launcher_longname_count < LAUNCHER_LONGNAME_SLOTS)
		{
			u32 slot = launcher_longname_count++;
			memcpy(launcher_longname_table[slot], name, len + 1);
			memcpy(file->filename, name, sizeof(file->filename) - 1);
			file->filename[sizeof(file->filename) - 1] = 0;
			file->altname[0] = 0;
			launcher_longname_file_slot[file - pFilename_buffer] = (u8)(slot + 1);
		}
		else
		{
			/* Table full (or len >= 256): stay visible with the truncated
			   display name and no slot (open fails) instead of vanishing. */
			if(len) {
				memcpy(file->filename, name, sizeof(file->filename) - 1);
				file->filename[sizeof(file->filename) - 1] = 0;
			} else {
				file->filename[0] = 0;
			}
			file->altname[0] = 0;
			launcher_longname_file_slot[file - pFilename_buffer] = 0;
		}
	}
	file->filesize = filesize;
	return 1;
}

static int Store_folder_record(FM_Folder_FS *folder, const char *name,
	const char *altname)
{
	if(LauncherStoreName(folder->filename, sizeof(folder->filename),
		folder->altname, sizeof(folder->altname), name, altname))
		return 1;
	{
		size_t len = name ? strlen(name) : 0;
		if(len >= sizeof(folder->filename) && len < 256 &&
		   launcher_longname_count < LAUNCHER_LONGNAME_SLOTS)
		{
			u32 slot = launcher_longname_count++;
			memcpy(launcher_longname_table[slot], name, len + 1);
			memcpy(folder->filename, name, sizeof(folder->filename) - 1);
			folder->filename[sizeof(folder->filename) - 1] = 0;
			folder->altname[0] = 0;
			launcher_longname_folder_slot[folder - pFolder] = (u8)(slot + 1);
			return 1;
		}
		{
			/* Table full (or len >= 256): stay visible truncated, no slot. */
			if(len) {
				memcpy(folder->filename, name, sizeof(folder->filename) - 1);
				folder->filename[sizeof(folder->filename) - 1] = 0;
			} else {
				folder->filename[0] = 0;
			}
			folder->altname[0] = 0;
			launcher_longname_folder_slot[folder - pFolder] = 0;
			return 1;
		}
	}
	return 0;
}

//******************************************************************************
void delay(u32 R0)
{
  int volatile i;

  for ( i = R0; i; --i );
  return;
}
//---------------------------------------------------------------------------------
void wait_btn()
{
	while(1)
	{
		VBlankIntrWait();
		scanKeys();
		u16 keys = keysUp();
		if (keys & KEY_B) {
			break;
		}
	}
	//while(*(vu16*)0x04000130 == 0x3FF );
	//while(*(vu16*)0x04000130 != 0x3FF );
}
//---------------------------------------------------------------------------------

//---------------------------------------------------------------------------------
void Get_file_size(u32 num,char*str)
{
		u32 filesize;

		filesize = (pFilename_buffer[num].filesize) >>20 ;//M
		sprintf(str,"%4luM",filesize);
		if(filesize ==0)
		{
			filesize = (pFilename_buffer[num].filesize) /1024 ;//K
			sprintf(str,"%4luK",filesize);
		}
		if(filesize ==0)
		{
			filesize = pFilename_buffer[num].filesize  ;
			sprintf(str,"%4luB",filesize);
		}
}
//---------------------------------------------------------------------------------
u32 Get_file_size_NOR(u32 show_offset,u32 line,char*str)
{
		u32 filesize;

		filesize = pNorFS[show_offset+line].filesize >>20 ;//M
		sprintf(str,"%4luM",filesize);
		if(filesize ==0)
		{
			filesize = pNorFS[show_offset+line].filesize /1024 ;//K
			sprintf(str,"%4luK",filesize);
		}
		if(filesize ==0)
		{
			filesize = pNorFS[show_offset+line].filesize  ;
			sprintf(str,"%4luB",filesize);
		}
		return filesize;
}
//---------------------------------------------------------------------------------
static TCHAR air_plugin[100]; /* PogoShell plugin for the current extension (DE parity). */
static u32 Check_file_type(const TCHAR *pfilename)
{
	TCHAR *ext = strrchr(pfilename, '.');
	if(!ext)
		return 0xff;
	ext++;
	/* DE resolves extensions through /SYSTEM/PLUG before builtins. */
	snprintf(air_plugin, sizeof(air_plugin), "/SYSTEM/PLUG/%s.bin", ext);
	if(f_stat(air_plugin, NULL) == FR_OK)
		return 4;
	snprintf(air_plugin, sizeof(air_plugin), "/SYSTEM/PLUG/%s.gba", ext);
	if(f_stat(air_plugin, NULL) == FR_OK)
		return 5;
	snprintf(air_plugin, sizeof(air_plugin), "/SYSTEM/PLUG/%s.mb", ext);
	if(f_stat(air_plugin, NULL) == FR_OK)
		return 6;
	snprintf(air_plugin, sizeof(air_plugin), "/SYSTEM/PLUG/%s.mbz", ext);
	if(f_stat(air_plugin, NULL) == FR_OK)
		return 7;
	if(!strcasecmp(ext, "gba"))
		return 0;
	else if(!strcasecmp(ext, "gbc"))
		return 1;
	else if(!strcasecmp(ext, "gb"))
		return 2;
	else if(!strcasecmp(ext, "nes"))
		return 3;
	else if(!strcasecmp(ext, "jpg") || !strcasecmp(ext, "jpeg") ||
		!strcasecmp(ext, "png") || !strcasecmp(ext, "gif") ||
		!strcasecmp(ext, "bmp"))
		return 8; /* built-in image viewer; /SYSTEM/PLUG still wins above */
	else if(!strcasecmp(ext, "a26"))
		return 9; /* built-in Atari 2600; /SYSTEM/PLUG still wins above */
	else if(!strcasecmp(ext, "pce"))
		return 10; /* built-in PCEAdvance; /SYSTEM/PLUG still wins above */
	else if(!strcasecmp(ext, "agv"))
		return 11; /* built-in GBAvid; /SYSTEM/PLUG still wins above */
	else if(!strcasecmp(ext, "sms") || !strcasecmp(ext, "gg") ||
		!strcasecmp(ext, "sg") || !strcasecmp(ext, "sc") ||
		!strcasecmp(ext, "col"))
		return 12; /* built-in S8GBA; /SYSTEM/PLUG still wins above */
	else if(!strcasecmp(ext, "mp3"))
		return 13; /* built-in GBAmp3; /SYSTEM/PLUG still wins above */
	else if(!strcasecmp(ext, "txt") || !strcasecmp(ext, "md"))
		return 15; /* built-in GBAtxt; /SYSTEM/PLUG still wins above (type 14 was document-icon-only) */
	return 0xff;
}
//---------------------------------------------------------------------------------
static int Air_Should_hide_system_entry(const TCHAR *name, u8 attrib)
{
	static const char *const hidden_dirs[] = {
		"SYSTEM", "SAVER", "RTS", "CHEAT", "PATCH", "BACKUP", "IMGS",
		"IMGS2", "THEMES", "KERNELS", "System Volume Information",
		"$RECYCLE.BIN", ".Trashes", ".Spotlight-V100"
	};
	static const char *const hidden_files[] = {
		"ezkernel.bin", "ezkernelnew.bin", "ezkernel.tmp",
		"ezkernelnew.tmp", ".DS_Store", "desktop.ini", "Thumbs.db",
		"IndexerVolumeGuid", "WPSettings.dat"
	};
	u32 is_dir = (attrib & AM_DIR) != 0;
	unsigned i;
	if(!name)
		return 0;
	if(name[0] == '.')
		return 1;
	if(is_dir)
	{
		for(i = 0; i < sizeof(hidden_dirs) / sizeof(hidden_dirs[0]); i++)
			if(!strcasecmp(name, hidden_dirs[i]))
				return 1;
		return !strncasecmp(name, ".Trash", 6);
	}
	if(!strncasecmp(name, "._", 2))
		return 1;
	for(i = 0; i < sizeof(hidden_files) / sizeof(hidden_files[0]); i++)
		if(!strcasecmp(name, hidden_files[i]))
			return 1;
	return 0;
}

static void AirCleanDisplayName(const char *src, char *dst, unsigned dst_size)
{
	unsigned i, j = 0;
	int paren = 0, bracket = 0;
	char temp[128];
	char *dot;
	if(!dst || !dst_size)
		return;
	dst[0] = '\0';
	if(!src)
		return;
	memset(temp, 0, sizeof(temp));
	strncpy(temp, src, sizeof(temp) - 1);
	dot = strrchr(temp, '.');
	if(dot)
		*dot = '\0';
	for(i = 0; temp[i] != '\0' && j < dst_size - 1; i++)
	{
		if(temp[i] == '(')
		{
			paren = 1;
			continue;
		}
		if(temp[i] == ')')
		{
			paren = 0;
			continue;
		}
		if(temp[i] == '[')
		{
			bracket = 1;
			continue;
		}
		if(temp[i] == ']')
		{
			bracket = 0;
			continue;
		}
		if(!paren && !bracket)
			dst[j++] = temp[i];
	}
	dst[j] = '\0';
	while(j > 0 && (dst[j - 1] == ' ' || dst[j - 1] == '\t'))
		dst[--j] = '\0';
	if(dst[0] == '\0')
	{
		strncpy(dst, temp, dst_size - 1);
		dst[dst_size - 1] = '\0';
	}
}

static const char *Air_DisplayName(const char *name, char *buffer,
	unsigned size, int is_dir)
{
	if(!air_clean_list || is_dir || !name)
		return name;
	AirCleanDisplayName(name, buffer, size);
	return buffer[0] ? buffer : name;
}

void Show_ICON_filename_SD(u32 show_offset,u32 file_select,u32 haveThumbnail)
{
	u32 need_show_game;
	u32 need_show_folder;
	u32 line;
	u32 char_num;
	char cleanbuf[128];

	if(show_offset >= folder_total)
	{
		need_show_folder = 0;
	}
	else
	{
		need_show_folder = folder_total-show_offset;
		if(need_show_folder > 10)
			need_show_folder = 10;
	}
	need_show_game = 10-need_show_folder;
	if(need_show_game > game_total_SD)
		need_show_game = game_total_SD;


	u32 y_offset= 20;
	u16 name_color = gl_color_text;

	for(line=0;line<need_show_folder;line++)
	{
		if(haveThumbnail)
		{
			if(line>3){
				char_num = 17;
			}
			else{
				char_num = 32;
			}
		}
		else{
			char_num = 32;
		}
		
		u16 name_color = (line == file_select) ? 0x7FFF : gl_color_text;
		if(line== file_select)
		{			
			Clear(0,20 + file_select*14,(char_num == 17)?(17*6+1+16):(240),13,gl_color_selectBG_sd,1);
		}

		DrawPic((u16*)(gImage_icon_folder/*gImage_icons+0*16*14*2*/),
			0,
			y_offset + line*14,
			16,
			14,
			1,
			gl_color_text,
			1);

		DrawHZText12(pFolder[show_offset+line].filename, char_num, 1+16, y_offset + line*14, name_color,1);
					
		if(!((haveThumbnail==1)&&(line>3)))
		{
			char msg[20];
			sprintf(msg,"%s","DIR");
			DrawHZText12(msg,0,212,y_offset + line*14, name_color,1);
		}
	}


	u32 offset=0;
	TCHAR *pfilename;
	if(show_offset >= folder_total)
		offset = show_offset - folder_total;
									
	for(line=need_show_folder;line < need_show_folder+need_show_game;line++)
	{
		if(haveThumbnail)
		{
			if(line>3){
				char_num = 17;
			}
			else{
				char_num = 32;
			}
		}
		else{
			char_num = 32;
		}
		
		u16 name_color = (line == file_select) ? 0x7FFF : gl_color_text;
		if(line== file_select)
		{
			Clear(0,20 + file_select*14,(char_num == 17)?(17*6+1+16):(240),13,gl_color_selectBG_sd,1);
		}

		u32 showy = y_offset +(line)*14;
		pfilename = File_io_name(&pFilename_buffer[offset+line-need_show_folder]);
		u16 *icon;
		icon = (u16*)Air_FileTypeIcon(pfilename, Check_file_type(pfilename));
		DrawPic(icon,
			0,
			showy,
			16,
			14,
			1,
			gl_color_text,
			1);

		DrawHZText12(Air_DisplayName(pFilename_buffer[offset+line-need_show_folder].filename, cleanbuf, sizeof(cleanbuf), 0), char_num, 1+16, showy, name_color,1);
		if(!((haveThumbnail==1)&&(line>3)))
		{		
			char msg[20];
			Get_file_size(offset+line-need_show_folder,msg);
			DrawHZText12(msg,0,208,showy, name_color,1);
		}
	}
}
//---------------------------------------------------------------------------------
void IWRAM_CODE Refresh_filename(u32 show_offset,u32 file_select,u32 updown,u32 haveThumbnail)
{
	u32 need_show_game;
	u32 need_show_folder;
	char msg[20];
	u32 y_offset= 20;	
		
	u32 char_num1;
	u32 char_num2;
	u32 clean_len1;
	u32 clean_len2;
	char cleanbuf[128];
	
	if(show_offset >= folder_total)
	{
		need_show_folder = 0;
	}
	else
	{
		need_show_folder = folder_total-show_offset;
		if(need_show_folder > 10)
			need_show_folder = 10;
	}
	need_show_game = 10-need_show_folder;
	if(need_show_game > game_total_SD)
		need_show_game = game_total_SD;

	u32 offset=0;
	if(show_offset >= folder_total)
		offset = show_offset - folder_total;

	u16 name_color1;
	//u16 name_color2;
	u32 xx1;
	u32 xx2;
	u32 showy1;
	u32 showy2;

	if(haveThumbnail)
	{
		switch(file_select)
		{
			case 0:
			case 1:
			case 2:
				char_num1 = 32;
				char_num2 = 32;
				clean_len1 = 240-17;
				clean_len2 = 240-17;
				break;
			case 3:
				if(updown ==3){
					char_num1 = 32;
					char_num2 = 17;
					clean_len1 = 240-17;
					clean_len2 = 17*6+1;
				}
				else{
					char_num1 = 32;
					char_num2 = 32;
					clean_len1 = 240-17;
					clean_len2 = 240-17;
				}
				break;	
			case 4:
				if(updown ==2){
					char_num1 = 32;
					char_num2 = 17;
					clean_len1 = 240-17;
					clean_len2 = 17*6+1;
				}
				else{
					char_num1 = 17;
					char_num2 = 17;
					clean_len1 = 17*6+1;
					clean_len2 = 17*6+1;
				}	
				break;
			case 5:
				if(updown ==2){
					char_num1 = 17;
					char_num2 = 17;
					clean_len1 = 240-17;
					clean_len2 = 17*6+1;
				}
				else{
					char_num1 = 17;
					char_num2 = 17;
					clean_len1 = 17*6+1;
					clean_len2 = 17*6+1;
				}	
				break;
			default:
				char_num1 = 17;
				char_num2 = 17;
				clean_len1 = 17*6+1;
				clean_len2 = 17*6+1;	
				break;
		}
	}
	else{
		char_num1 = 32;
		char_num2 = 32;
		clean_len1 = 240-17;
		clean_len2 = 240-17;
	}
		

	name_color1 = gl_color_text;
	u16 name_color_sel = 0x7FFF;
	u16 color1, color2;
	if(updown ==2) //down
	{
		xx1 = file_select-1;
		xx2 = file_select;
		showy1 = y_offset +(file_select-1)*14;
		showy2 = y_offset +(file_select)*14;
		ClearWithBG((u16*)gImage_SD,0, 20 + xx1*14, clean_len1+16, 13, 1);
		Clear(0,20 + xx2*14,clean_len2+16,13,gl_color_selectBG_sd,1);
		color1 = name_color1;
		color2 = name_color_sel;
	}
	else// if(updown ==3)//up
	{
		xx1 = file_select;
		xx2 = file_select+1;
		showy1 = y_offset +(file_select)*14;
		showy2 = y_offset +(file_select+1)*14;	
		Clear(0,20 + xx1*14,clean_len1+16,13,gl_color_selectBG_sd,1);	
		ClearWithBG((u16*)gImage_SD,0, 20 + xx2*14,clean_len2+16, 13, 1);	
		color1 = name_color_sel;
		color2 = name_color1;
	}

	if((file_select == (need_show_folder-1)) && (updown ==3))
	{
		u16 *icon2;
		TCHAR *pfn2 = File_io_name(&pFilename_buffer[0]);
		DrawPic((u16*)gImage_icon_folder, 0, showy1, 16, 14, 1, gl_color_text, 1);
		icon2 = (u16*)Air_FileTypeIcon(pfn2, Check_file_type(pfn2));
		DrawPic(icon2, 0, showy2, 16, 14, 1, gl_color_text, 1);
		DrawHZText12(pFolder[show_offset+xx1].filename, char_num1, 1+16, showy1, color1,1);
		DrawHZText12(Air_DisplayName(pFilename_buffer[0].filename, cleanbuf, sizeof(cleanbuf), 0), char_num2, 1+16, showy2, color2,1);
		
		if(char_num1==32){
			sprintf(msg,"%s","DIR");
			DrawHZText12(msg,0,212,showy1, color1,1);
		}
		if(char_num2==32){
			Get_file_size(0,msg);
			DrawHZText12(msg,0,208,showy2, color2,1);			
		}
	}
	else if(file_select < need_show_folder)
	{
		DrawPic((u16*)gImage_icon_folder, 0, showy1, 16, 14, 1, gl_color_text, 1);
		DrawPic((u16*)gImage_icon_folder, 0, showy2, 16, 14, 1, gl_color_text, 1);
		DrawHZText12(pFolder[show_offset+xx1].filename, char_num1, 1+16, showy1, color1,1);
		DrawHZText12(pFolder[show_offset+xx2].filename, char_num2, 1+16, showy2, color2,1);

		sprintf(msg,"%s","DIR");
		if(char_num1==32){
			DrawHZText12(msg,0,212,showy1, color1,1);			
		}
		if(char_num2==32){
			DrawHZText12(msg,0,212,showy2, color2,1);
		}
	}
	else if((file_select == need_show_folder)&& (updown ==2))
	{
		u16 *icon2;
		TCHAR *pfn2 = File_io_name(&pFilename_buffer[0]);
		DrawPic((u16*)gImage_icon_folder, 0, showy1, 16, 14, 1, gl_color_text, 1);
		icon2 = (u16*)Air_FileTypeIcon(pfn2, Check_file_type(pfn2));
		DrawPic(icon2, 0, showy2, 16, 14, 1, gl_color_text, 1);
		DrawHZText12(pFolder[show_offset+xx1].filename,char_num1, 1+16, showy1, color1,1);
		DrawHZText12(Air_DisplayName(pFilename_buffer[0].filename, cleanbuf, sizeof(cleanbuf), 0), char_num2, 1+16, showy2, color2,1);
		
		if(char_num1==32){
			sprintf(msg,"%s","DIR");			
			DrawHZText12(msg,0,212,showy1, color1,1);			
		}
		if(char_num2==32){
			Get_file_size(0,msg);
			DrawHZText12(msg,0,208,showy2, color2,1);
		}
	}
	else
	{
		u16 *icon1, *icon2;
		TCHAR *pfn1 = File_io_name(&pFilename_buffer[offset+xx1-need_show_folder]);
		TCHAR *pfn2 = File_io_name(&pFilename_buffer[offset+xx2-need_show_folder]);
		icon1 = (u16*)Air_FileTypeIcon(pfn1, Check_file_type(pfn1));
		icon2 = (u16*)Air_FileTypeIcon(pfn2, Check_file_type(pfn2));
		DrawPic(icon1, 0, showy1, 16, 14, 1, gl_color_text, 1);
		DrawPic(icon2, 0, showy2, 16, 14, 1, gl_color_text, 1);
		DrawHZText12(Air_DisplayName(pFilename_buffer[offset+xx1-need_show_folder].filename, cleanbuf, sizeof(cleanbuf), 0), char_num1, 1+16, showy1, color1,1);
		DrawHZText12(Air_DisplayName(pFilename_buffer[offset+xx2-need_show_folder].filename, cleanbuf, sizeof(cleanbuf), 0), char_num2, 1+16, showy2, color2,1);

		if(char_num1==32){
			Get_file_size(offset+xx1-need_show_folder,msg);
			DrawHZText12(msg,0,208,showy1, color1,1);		
		}
		if(char_num2==32){
			Get_file_size(offset+xx2-need_show_folder,msg);
			DrawHZText12(msg,0,208,showy2, color2,1);
		}
	}
}
//---------------------------------------------------------------------------------
static void Show_ICON_filename_NOR(u32 show_offset, u32 file_select,
	int preview_visible)
{
	char size[20];
	char cleanbuf[128];
	if(game_total_NOR > MAX_NOR || show_offset >= game_total_NOR)
		return;
	u32 rows = game_total_NOR - show_offset;
	if(rows > 10)
		rows = 10;

	for(u32 line = 0; line < rows; line++)
	{
		u32 y = 20 + line * 14;
		int compact = preview_visible && y + 14 > 80;
		u16 color = line == file_select ? 0x7fff : gl_color_text;
		if(line == file_select)
			Clear(0, y, compact ? 120 : 240, 13, gl_color_selectBG_nor, 1);

		DrawPic(gImage_icon_nor, 0, y, 16, 14, 1, gl_color_text, 1);
		DrawHZText12(Air_DisplayName(pNorFS[show_offset + line].filename, cleanbuf, sizeof(cleanbuf), 0), compact ? 17 : 31,
			17, y, color, 1);
		if(!compact)
		{
			Get_file_size_NOR(show_offset, line, size);
			DrawHZText12(size, 0, 208, y, color, 1);
		}
	}
}
//---------------------------------------------------------------------------------
void Refresh_filename_NOR(u32 show_offset,u32 file_select,u32 updown)
{
	char msg[20];
	char cleanbuf[128];
	u16 name_color1;
	u32 xx1;
	u32 xx2;
	u32 showy1;
	u32 showy2;
	u32 y_offset= 20;
	u32 char_num;
	u32 clean_len;
	u32 filesize;
	
	char_num = 32;
	clean_len = 240-17;
	
	name_color1 = gl_color_text;
	u16 color1, color2;

	if(updown ==2) //down
	{
		xx1 = file_select-1;
		xx2 = file_select;
		showy1 = y_offset +(file_select-1)*14;
		showy2 = y_offset +(file_select)*14;
		ClearWithBG((u16*)gImage_NOR,0, 20 + xx1*14, clean_len+16, 13, 1);
		Clear(0,20 + xx2*14,clean_len+16,13,gl_color_selectBG_nor,1);
		color1 = name_color1;
		color2 = 0x7FFF;
	}
	else //if(updown ==3)//up
	{
		xx1 = file_select;
		xx2 = file_select+1;
		showy1 = y_offset +(file_select)*14;
		showy2 = y_offset +(file_select+1)*14;
		Clear(0,20 + xx1*14,clean_len+16,13,gl_color_selectBG_nor,1);
		ClearWithBG((u16*)gImage_NOR,0, 20 + xx2*14,clean_len+16, 13, 1);
		color1 = 0x7FFF;
		color2 = name_color1;
	}

	DrawPic((u16*)gImage_icon_nor, 0, showy1, 16, 14, 1, gl_color_text, 1);
	DrawPic((u16*)gImage_icon_nor, 0, showy2, 16, 14, 1, gl_color_text, 1);
	DrawHZText12(Air_DisplayName(pNorFS[show_offset+xx1].filename, cleanbuf, sizeof(cleanbuf), 0), char_num, 1+16, showy1, color1,1);
	DrawHZText12(Air_DisplayName(pNorFS[show_offset+xx2].filename, cleanbuf, sizeof(cleanbuf), 0), char_num, 1+16, showy2, color2,1);

	filesize = Get_file_size_NOR(show_offset,xx1,msg);		
	DrawHZText12(msg,0,208,showy1, color1,1);
	
	filesize = Get_file_size_NOR(show_offset,xx2,msg);		
	DrawHZText12(msg,0,208,showy2, color2,1);

}
//---------------------------------------------------------------------------------
static void Recolor_TopBarRect(const u16 *bg, int x, int y, int w, int h, int direct);
static void Restore_TopBarRect(const u16 *bg, int x, int y, int w, int h, int direct);

void Show_game_num(u32 count,u32 page_num)
{
	char msg[20];
	if(page_num == SD_list){
		if(game_total_SD+folder_total==0)
			count = 0;
		sprintf(msg,"[%03lu/%03lu]",count,game_total_SD+folder_total);
		/* Clear first: callers only repaint the clock slice, so a bare
		   redraw stacks the new digits over the old counter. */
		Restore_TopBarRect((u16*)gImage_SD, 84, 2, 96, 13, 1);
		DrawHZText12(msg,0,(240 - (int)strlen(msg) * 6) / 2,3, 0x7fff,1);
	}
}
//---------------------------------------------------------------------------------
void Show_free_space(void)
{
	char msg[20];
	sprintf(msg,"[%s%luM]",gl_free,(unsigned long)((0x8000000-gl_norOffset)/0x100000));
	ClearWithBG((u16*)gImage_NOR, 84, 2, 96, 13, 1);
	DrawHZText12(msg,0,(240 - (int)strlen(msg) * 6) / 2,3, 0x7fff,1);
}
//---------------------------------------------------------------------------------
void Filename_loop(u32 shift,u32 show_offset,u32 file_select,u32 haveThumbnail)
{
	u32 need_show_folder;
	//u32 line;
	u32 char_num;	
	u32 y_offset= 20;	
	int namelen;
	static u32 orgtt = 123455;
	u32 timeout = 20;
	//u8 dwName=0;	
	char msg[128];
	char temp_filename[100];
	
	if(shift > timeout)
	{
		if(show_offset >= folder_total)
		{
			need_show_folder = 0;
		}
		else
		{
			need_show_folder = folder_total-show_offset;
			if(need_show_folder > 10)
				need_show_folder = 10;
		}

		if(haveThumbnail)
		{
			if(file_select>3){
				char_num = 17;
			}
			else{
				char_num = 33;
			}
		}
		else{
			char_num = 33;
		}

		
		u32 offset=0;
		if(show_offset >= folder_total)
			offset = show_offset - folder_total;

		if(file_select < need_show_folder)
		{
			strncpy(temp_filename,pFolder[show_offset+file_select].filename , 100 );
		
		}
		else
		{
			strncpy(temp_filename,pFilename_buffer[offset+file_select-need_show_folder].filename , 100 );		
		}
		
		namelen = strlen(temp_filename);
		if(namelen >(char_num-1) ) 
		{
			u32  tt = ((shift-timeout)/8)% (namelen);
			if(orgtt!= tt )
			{	
				orgtt = tt ;
				snprintf(msg, sizeof(msg), "%s   %.*s", temp_filename + tt,
					(int)tt, temp_filename);
				if(temp_filename[tt] > 0x80)
				{						
					if(dwName)
					{
						msg[0] = 0x20;
						dwName = 0;
					}
					else
						dwName = 1;
				}
				else
					dwName = 0;
					
				Clear(17,20 + file_select*14,(char_num)*6,13,gl_color_selectBG_sd,1);	
				DrawHZText12(msg, char_num-1, 1+16, y_offset + file_select*14, 0x7fff,1);
			}	
		}
	}		
}
//---------------------------------------------------------------------------------
static void Draw_MenuPanel(void)
{
	u16 fill = air_dark ? RGB(4, 4, 4) : RGB(31, 31, 31);
	u16 stripe = air_dark ? RGB(2, 2, 2) : RGB(28, 28, 28);
	Clear(36, 25, 168, 110, 0, 1);
	Clear(37, 26, 166, 108, fill, 1);
	Clear(38, 27, 164, 106, 0, 1);
	for(unsigned row = 3; row < 107; ++row)
		Clear(39, 25 + row, 162, 1, (row & 1) ? fill : stripe, 1);
}

void Show_MENU_btn()
{
	char msg[30];
	Clear(60,118-1,55,14,gl_color_selectBG_sd,1);
	Clear(125,118-1,55,14,gl_color_selectBG_sd,1);
	sprintf(msg,"%s",gl_menu_btn);
	DrawHZText12(msg,0,60,118, gl_color_selected,1);
}
//---------------------------------------------------------------------------------
void Show_MENU(u32 menu_select,PAGE_NUM page,u32 havecht,u32 Save_num,u32 is_menu,u32 firstgame)
{
	int line;
	u32 y_offset;
	u16 name_color;
	char msg[30];
	u8 MAXline=3;
	
	u32 linemax;// = (page==NOR_list)?3:(5+havecht);
	if(page==NOR_list){
		if(firstgame){
			linemax = 5;//load and save sav file
		}
		else {
			linemax = MAXline;
		}
	}
	else{
		linemax = MAXline + havecht;
	}
		
	
	
	if(is_menu){
		linemax = 1;
	}
	y_offset = 25 + (110 - (linemax * 14 - 1)) / 2;
	if(page == NOR_list)
		y_offset -= 5;
		
	for(line=0;line<linemax;line++)
	{		
		if(line== menu_select){
			name_color = gl_color_selected;
		}
		else if(line == 1){
			name_color = gl_color_text;	

		}
		else if(line == MAXline){
			if(havecht==1 && gl_cheat_on==0)
			{
				name_color = gl_color_MENU_btn;
			}
			else if(gl_cheat_count)
			{
				name_color = gl_color_cheat_count;
			}
			else{
				name_color = gl_color_text;
			}			
		}				
		else{
			name_color = gl_color_text;
		}

		for(int r = 0; r < 13; r++)
		{
			u8 shade = (((y_offset + line*14 - 25) + r) % 4 == 0) ? 29 : 30;
			Clear(42, y_offset + line*14 + r, 156, 1, RGB(shade, shade, shade), 1);
		}
		if(line== menu_select)
			Clear(42, y_offset + line*14, 156, 13, gl_color_selectBG_sd, 1);
		if(page==NOR_list)
			DrawHZText12(gl_nor_op[line], 32, 47, y_offset + line*14, name_color,1);
		else
		{
			if(line == MAXline)//cheat
			{
				sprintf(msg,"%s(%lu)",gl_rom_menu[line],gl_cheat_count);
				DrawHZText12(msg, 32, 47, y_offset + line*14, name_color,1);
			}
			else{
				DrawHZText12(gl_rom_menu[line], 32, 47, y_offset + line*14, name_color,1);
							
				if(line == (MAXline-1))//save tpye
				{				
					switch(Save_num)
					{
						case 1:sprintf(msg,"%s","<  SRAM  >");//0x11
							break;
						case 2:sprintf(msg,"%s","<EEPROM8K>");//0x22
							break;
						case 3:sprintf(msg,"%s","<EEPROM512>");//0x23
							break;				
						case 4:sprintf(msg,"%s","<FLASH64 >");//0x32
							break;
						case 5:sprintf(msg,"%s","<FLASH128>");//0x31
							break;	
						case 0:	
						default:	
							sprintf(msg,"%s",     "<  AUTO  >");	
							break;			
						
					}
					//ClearWithBG((u16*)gImage_MENU -64,60+60, y_offset + line*14, 10*6, 13, 1);
					DrawHZText12(msg, 32, 60+54, y_offset + line*14, name_color,1);					
				}
			}
		}
	}
}
//------------------------------------------------------------------
void Draw_use(u32 X,u32 Y,u32 mode)
{
	
	Clear(X+0, Y+0, 3, 8, 0x7fff, 1);
	Clear(X+1, Y+1, 2, 6, RGB(3,31,3), 1);
	//if(mode)
		//Clear(X+2, Y+2, 4, 4, gl_color_selected, 1);
}
//---------------------------------------------------------------------------------
void Show_NOR_fat_use(void)
{	
	u32 xx,line;
	
	u32 x;
	u32 use=0;
	char msg[100];
	//DrawPic((u16*)gImage_RECENTLY, 0, 0, 240, 160, 0, 0, 1);
	Clear(0, 0, 240, 160, RGB(4,8,12), 1);
	
	DrawHZText12(gl_NOR_FAT_use,0,25,6, 0x7fff,1);//TITLE(240-strlen(gl_NOR_FAT_use)*6)/2

	Clear(24, 25, 240-48, 160-32,   gl_color_MENU_btn, 1);	
	
	for(xx=0;xx<64;xx++){
		//Draw_use(4+xx*8,25, 0x1);
		Clear(24+xx*3+0, 25+0, 3, 8, 0x7fff, 1);
		Clear(24+xx*3+1, 25+1, 2, 6, RGB(0,0,0), 1);
	}
			
	for(line=1;line<16;line++){
		
		for(x=0;x<64;x++){
			if(NOR_FAT_buffer[(line-1)*64+x] == 0xff){
				Draw_use(24+x*3,25+line*8, 0x1);
				use++;			
			}

		}
	}	
	sprintf(msg,"[%luMB/120MB]",(unsigned long)(use/8));		
	DrawHZText12(msg,0,140,6, 0x7fff,1);
			
	while(1)
	{
		VBlankIntrWait();
		VBlankIntrWait();	
		scanKeys();
		u16 keysup = keysUp();
		if(keysup & KEY_B){				
			break;
		}
	}
}
//---------------------------------------------------------------------------------
void init_FAT_table(void)
{
	//memset(FAT_table_buffer,0,0x200);
	FAT_table_buffer[0] = 0x00000000;
	CpuFastSet( FAT_table_buffer, FAT_table_buffer, FILL | (FAT_table_size/4));
	FAT_table_buffer[2] = 0xFFFFFFFF;
}
//---------------------------------------------------------------------------------
u32 Check_game_RTS_FAT(TCHAR *filename,u32 game_save_rts)
{
	u32 res;
	//u32 ret;
	FIL file;
	u32 *FAT_table_P;
	u32 *FAT_table_end;
	u32 getcluster;
	u32 getcluster_old;
	u32 cluster_num = 0;
	u32 lastest_cluster;

	res = f_open(&file, filename, FA_READ);

	if(res != FR_OK)
			return 0xffffffff;


	#ifdef DEBUG
	#endif
	if((&EZcardFs)->fs_type == FS_FAT16)
	{
		lastest_cluster = 0xFFF7; // FAT16 EOC starts at 0xFFF8
	}
	else{
		lastest_cluster = 0xFFFFFF7;
	}
	getcluster =  (&file)->obj.sclust;

	if(game_save_rts == 1)
	{
		FAT_table_P = FAT_table_buffer;
	}
	else
	{
		FAT_table_P = FAT_table_buffer+ FAT_table_RTS_offset/4;
	}	


	FAT_table_end = FatTableLimit(FAT_table_buffer, game_save_rts == 1);

	if(!FatTableAppendPair(&FAT_table_P, FAT_table_end, 0x00000000,
		(ClustToSect(&EZcardFs,getcluster))))
	{
		f_close(&file);
		return 0xffffffff;
	}

	getcluster_old = getcluster;
	do {
		getcluster =  Get_NextCluster(&(&file)->obj,getcluster);
		cluster_num++;
		if(getcluster != (getcluster_old+1)) {
			#ifdef DEBUG
			#endif
			if(!FatTableAppendPair(&FAT_table_P, FAT_table_end,
				(cluster_num * (&EZcardFs)->csize),//sector_per_cluster
				(ClustToSect(&EZcardFs,getcluster))))//getcluster
			{
				f_close(&file);
				return 0xffffffff;
			}
		}
		getcluster_old = getcluster;
	} while(getcluster < lastest_cluster);
	*--FAT_table_P = 0x0;
	*--FAT_table_P = 0xffffffff;

	f_close(&file);
	return 0;
}
//---------------------------------------------------------------------------------
u32 IWRAM_CODE Loadsavefile(TCHAR *filename)
{
	UINT ret;
	UINT filesize;
	FSIZE_t full_size;
	FIL file;
	unsigned attempt;

	/* Stage the complete save before changing cartridge SRAM so a short or
	   failed SD read cannot copy stale or partial data into the save chip.
	   Stock AIR ignored read errors here and booted anyway; a transient SD
	   timeout must not become a hard load failure, so retry the staged
	   read before giving up. A close error on this read-only file cannot
	   affect the bytes already staged in RAM, so it is not a failure. */
	for(attempt=0; attempt<3; attempt++)
	{
		if(f_open(&file, filename, FA_READ) != FR_OK)
			continue;

		full_size = f_size(&file);
		filesize = full_size > 128*1024 ? 128*1024 : (UINT)full_size;

		if(f_read(&file, pReadCache, filesize, &ret) != FR_OK || ret != filesize)
		{
			f_close(&file);
			continue;
		}
		f_close(&file);
		break;
	}
	if(attempt == 3)
		return 0;

	SetRampage(0x0);
	if(filesize > 64*1024)
	{
		WriteSram(SRAMSaver, pReadCache, 64*1024);
		SetRampage(0x10);
		WriteSram(SRAMSaver, pReadCache + 64*1024, filesize - 64*1024);
	}
	else
		WriteSram(SRAMSaver, pReadCache, filesize);
	SetRampage(0x0);
	return 1;
}
//---------------------------------------------------------------------------------
u32 IWRAM_CODE Save_savefile(TCHAR *filename,u32 savesize)
{
	FIL file;
	FRESULT write_result = FR_OK;
	UINT written;
	u32 ok = 1;
	u32 expected = 0;
	int i;
	char tempname[128];
	char backupname[128];
	FILINFO info;

	if(savesize==0) return 0xff;
	/* Write to a staged sibling first and only replace the existing
	   save once the new copy is complete and size-checked, mirroring
	   the Favourites/Recents commit sequence. A failed write therefore
	   never destroys the previous save. */
	if(strlen(filename) + 2 >= sizeof(tempname))
		return 0;
	snprintf(tempname, sizeof(tempname), "%s~T", filename);
	snprintf(backupname, sizeof(backupname), "%s~B", filename);
	if(f_open(&file, tempname, FA_WRITE | FA_CREATE_ALWAYS) != FR_OK)
		return 0;

	SetRampage(0x0);
	if(savesize < 0x800)
	{
		ReadSram(SRAMSaver,pReadCache,savesize);
		for(i=0;i<(savesize+0x1FF)/0x200 ;i++)
		{
			write_result = f_write(&file, pReadCache+0x200*i, 0x200, &written);
			expected += 0x200;
			if(write_result != FR_OK || written != 0x200) { ok = 0; break; }
		}
	}
	else if(savesize>64*1024)
	{
		ReadSram(SRAMSaver, pReadCache , 64*1024 );
		for(i=0;i<64*1024/0x800 ;i++)
		{
			write_result = f_write(&file, pReadCache+0x800*i, 0x200*4, &written);
			expected += 0x200*4;
			if(write_result != FR_OK || written != 0x200*4) { ok = 0; break; }
		}
		if(ok) SetRampage(0x10);
		if(ok)
		{
			ReadSram(SRAMSaver, pReadCache , 64*1024 );
			for(i=0;i<64*1024/0x800 ;i++)
			{
				write_result = f_write(&file, pReadCache+0x800*i, 0x200*4, &written);
				expected += 0x200*4;
				if(write_result != FR_OK || written != 0x200*4) { ok = 0; break; }
			}
		}
	}
	else
	{
		ReadSram(SRAMSaver, pReadCache, savesize );
		for(i=0;i<(savesize+0x7FF)/0x800 ;i++)
		{
			u32 chunk = savesize - i*0x800;
			if(chunk > 0x800) chunk = 0x800;
			write_result = f_write(&file, pReadCache+0x800*i, chunk, &written);
			expected += chunk;
			if(write_result != FR_OK || written != chunk) { ok = 0; break; }
		}
	}

	SetRampage(0x0);
	FRESULT closed = f_close(&file);
	if(!ok || closed != FR_OK)
	{
		f_unlink(tempname);
		return 0;
	}
	if(f_stat(tempname, &info) != FR_OK || info.fsize != expected)
	{
		f_unlink(tempname);
		return 0;
	}
	{
		FRESULT result = f_stat(filename, NULL);
		int existed = result == FR_OK;
		if(!existed && (result != FR_NO_FILE && result != FR_NO_PATH))
		{
			f_unlink(tempname);
			return 0;
		}
		if(existed)
		{
			result = f_unlink(backupname);
			if(result != FR_OK && (result != FR_NO_FILE && result != FR_NO_PATH))
			{
				f_unlink(tempname);
				return 0;
			}
			if(f_rename(filename, backupname) != FR_OK)
			{
				f_unlink(tempname);
				return 0;
			}
		}
		if(f_rename(tempname, filename) == FR_OK)
		{
			f_unlink(backupname);
			return 1;
		}
		if(existed)
			f_rename(backupname, filename);
		return 0;
	}
}
//---------------------------------------------------------------------------------
u32 SavefileWrite(TCHAR *filename,u32 savesize)
{
	FIL file;
	FRESULT write_result = FR_OK;
	UINT written;
	u32 ok = 1;
	int i;

	if(savesize==0) return 0xff;
	if(f_open(&file, filename, FA_WRITE | FA_CREATE_ALWAYS) != FR_OK)
		return false;

	memset(pReadCache,0xFF,0x200*4);
	if(savesize < 0x800)
	{
		for(i=0;i<(savesize+0x1FF)/0x200 ;i++)
		{
			write_result = f_write(&file, pReadCache, 0x200, &written);
			if(write_result != FR_OK || written != 0x200) { ok = 0; break; }
		}
	}
	else
	{
		for(i=0;i<(savesize+0x1FF)/0x800 ;i++)
		{
			write_result = f_write(&file, pReadCache, 0x200*4, &written);
			if(write_result != FR_OK || written != 0x200*4) { ok = 0; break; }
		}
	}

	if(!ok || f_close(&file) != FR_OK)
		return 0;
	return 1;
}
//---------------------------------------------------------------
u8 Check_saveMODE(u8 gamecode[])
{
	u32 i;
	BYTE savemode = 0x10;
	dmaCopy((void*)saveMODE_table, (void*)pReadCache, sizeof(saveMODE_table));
	for(i=0;i<sizeof(saveMODE_table)/sizeof(SAVE_MODE_);i++)
	{
		if( memcmp( ((SAVE_MODE_*)pReadCache)[i].gamecode,"FFFF",4) ==0)
		{			
			break;
		}	
		else if(  memcmp( ((SAVE_MODE_*)pReadCache)[i].gamecode,gamecode,4) ==0 )
		{
			savemode = ((SAVE_MODE_*)pReadCache)[i].savemode;
			break;
		}
	}
	return savemode;
}
//---------------------------------------------------------------
u8 Get_saveMODE(u8 Save_num,u32 gamefilesize)
{
	u8 saveMODE;
	if(Save_num==0)//auto
	{
		saveMODE = Check_saveMODE(GAMECODE);
	}
	else //Manual selection
	{
		switch(Save_num)
		{
			case 0x1:saveMODE=0x11;break;//SRAM
			case 0x2:
				if(gamefilesize> 0x1200000){//some eeprom modify rom 
					saveMODE=0x23;//32M //EEPROM8K
				}
				else{ 
					saveMODE=0x22;//EEPROM8K
				}
				break;
			case 0x3:saveMODE=0x21;break;//EEPROM512
			case 0x4:saveMODE=0x32;break;//FLASH64
			case 0x5:saveMODE=0x31;break;//FLASH128
			case 0xf:saveMODE=0x10;break;	
			default:saveMODE=0x00;break;					
		}
	}
	return saveMODE;
}
//---------------------------------------------------------------------------------
void CheckLanguage(void)
{
	//read setting
	gl_select_lang =  Read_SET_info(address_language);
	if( (gl_select_lang != 0xE1E1) && (gl_select_lang != 0xE2E2))
	{
		gl_select_lang = 0xE1E1;
	}
	
	if(gl_select_lang == 0xE1E1)//english
	{
		LoadEnglish();
	}
	else//ÖÐÎÄ
	{
		LoadChinese();
	}
}
//---------------------------------------------------------------------------------
void CheckSwitch(void)
{
	gl_reset_on = Read_SET_info(address_v_reset);

	gl_cheat_on = Read_SET_info(address_v_cheat);
	if( (gl_reset_on != 0x0) && (gl_reset_on != 0x1))
	{
		gl_reset_on = 0x0;
	}

	if( (gl_cheat_on != 0x0) && (gl_cheat_on != 0x1))
	{
		gl_cheat_on = 0x0;
	}		
	
	gl_show_Thumbnail = Read_SET_info(address_show_Thumbnail);
	if(gl_show_Thumbnail > ThumbnailVerticalBox)
		gl_show_Thumbnail = ThumbnailOff;
	
	
	gl_auto_save_sel = Read_SET_info(address_auto_save_sel);
	if( (gl_auto_save_sel != 0x0) && (gl_auto_save_sel != 0x1))
	{
		gl_auto_save_sel = 0x0;
	}	
	
	gl_ModeB_init = Read_SET_info(address_ModeB_INIT);
	if( (gl_ModeB_init != 0x0) && (gl_ModeB_init != 0x1) )
	{
		gl_ModeB_init = 0x1;
	}
		
}
//---------------------------------------------------------------------------------
static int Air_ListArtY(void)
{
	if(air_list_art_position == 1)
		return 27;
	if(air_list_art_position == 0)
		return 50;
	return 80;
}

static void Format_air_clock(char *out, u32 out_size, u8 HH, u8 MM, u8 SS)
{
	if(!out || !out_size)
		return;
	if(air_clock_24_hour)
		snprintf(out, out_size, "%02u:%02u:%02u", HH, MM, SS);
	else
	{
		u8 hour = HH % 12;
		if(!hour)
			hour = 12;
		snprintf(out, out_size, "%2u:%02u %s", hour, MM, HH >= 12 ? "PM" : "AM");
	}
}

/* The browser clock only redraws when its text changes (DE-style);
   redrawing every loop iteration leaves half-erased frames visible. */
static char air_clock_cache[16];
static u32 air_clock_cache_page = 0xFFFFFFFF;
static void Invalidate_air_clock(void)
{
	air_clock_cache_page = 0xFFFFFFFF;
	air_clock_cache[0] = 0;
}

void ShowTime(u32 page_num ,u32 page_mode)
{
	u8 datetime[3];
	char msgtime[50];
	//get time
	rtc_enable();
	rtc_gettime(datetime);
	rtc_disenable();
	delay(5);
	
	u8 HH = UNBCD(datetime[0]&0x3F);
	u8 MM = UNBCD(datetime[1]&0x7F);
	u8 SS = UNBCD(datetime[2]&0x7F);
	if(HH >23)HH=0;
	if(MM >59)MM=0;
	if(SS >59)SS=0;
	
	Format_air_clock(msgtime, sizeof(msgtime), HH, MM, SS);
	if(page_num == air_clock_cache_page && !strcmp(msgtime, air_clock_cache))
		return;
	if(page_num==SD_list)
		Restore_TopBarRect((u16*)gImage_SD,184, 3, 50, 13, 1);
	else if (page_num==NOR_list)
		ClearWithBG((u16*)gImage_NOR,184, 3, 50, 13, 1);
	DrawHZText12(msgtime,0,232 - (int)strlen(msgtime) * 6,3,0x7fff,1);
	strncpy(air_clock_cache, msgtime, sizeof(air_clock_cache) - 1);
	air_clock_cache[sizeof(air_clock_cache) - 1] = 0;
	air_clock_cache_page = page_num;
}

//---------------------------------------------------------------------------------
//---------------------------------------------------------------
static int Air_FlushNorBlock(u32 address, u8 *block);
static int air_nor_flush_failed;
/* GB/GBC launch via the built-in Satoru core (replaces Goomba): the
   LZ77 payload decompresses straight into the NOR stream and the game
   ROM follows at the exact decoded size, mirroring DE's ezode loader.
   The .esv save path (Process_savefile) is unchanged. */
static u8 air_lz_window[4096];

static int Air_LzStreamWrite(const u32 *lz, u8 *block, u32 *pos_io, u32 *nor_addr_io,
	u32 total)
{
	const u8 *src = (const u8 *)lz + 4;
	u32 out_total = 0;
	while(out_total < total)
	{
		u8 flags = *src++;
		for(int bit = 7; bit >= 0 && out_total < total; bit--)
		{
			u8 b;
			if(flags & (1 << bit))
			{
				u16 v = (src[0] << 8) | src[1];
				src += 2;
				int dist = (v & 0xFFF) + 1;
				int len = (v >> 12) + 3;
				for(int k = 0; k < len && out_total < total; k++)
				{
					b = air_lz_window[(out_total - dist) & 4095];
					air_lz_window[out_total & 4095] = b;
					block[(*pos_io)++] = b;
					out_total++;
					if(*pos_io == 0x20000) { if(!Air_FlushNorBlock(*nor_addr_io, block)) return 0; *nor_addr_io += 0x20000; *pos_io = 0; }
				}
			}
			else
			{
				b = *src++;
				air_lz_window[out_total & 4095] = b;
				block[(*pos_io)++] = b;
				out_total++;
				if(*pos_io == 0x20000) { if(!Air_FlushNorBlock(*nor_addr_io, block)) return 0; *nor_addr_io += 0x20000; *pos_io = 0; }
			}
		}
	}
	return 1;
}

static u32 Air_AlignUp(u32 value, u32 alignment);
/* Extension-preserving 31-char truncation for PogoShell ABI name
 * strings (duplicated for cmdname and filename). */
static void Air_CopyArgName(char *ptr, const char *src)
{
	if(strlen(src) > 31)
	{
		const char *ext = strrchr(src, '.');
		if(!ext)
		{ memcpy(ptr, src, 31); ptr[31] = '\0'; }
		else if(strlen(ext) > 31)
		{ memcpy(ptr, ext, 31); ptr[31] = '\0'; }
		else
		{
			int extlen = strlen(ext);
			memcpy(ptr, src, 31 - extlen);
			memcpy(ptr + 31 - extlen, ext, extlen + 1);
		}
	}
	else
		strcpy(ptr, src);
}

static void Air_PogoShellArguments(const char *cmdname, const char *filename, const char *fullpath,
	u32 cmdsize, u32 filesize, u32 args_offset, u32 *rom_block);
/* Built-in plugin loader: an embedded LZ77 plugin payload plus the
   game file and the PogoShell argument header, streamed to NOR
   (same layout as LoadPlugin2NOR, payload from ROM instead of SD). */
static void Air_BuildSelectedFullPath(const char *filename, char *out, size_t out_size)
{
	int len;
	if(filename[0] == '/')
		len = snprintf(out, out_size, "%s", filename);
	else if(currentpath[0] && strcmp(currentpath, "/"))
		len = snprintf(out, out_size, "%s/%s", currentpath, filename);
	else
		len = snprintf(out, out_size, "/%s", filename);
	if(len < 0 || (size_t)len >= out_size)
		out[0] = 0; /* truncated path: fail open downstream, never a wrong file */
}

/* Shared NOR streaming loops for the builtin/satoru/plugin loaders:
 * file-fed blocks and zero-pad-to-boundary blocks, both latching the
 * first flush failure so callers abort promptly with the file closed. */
static int Air_StreamFileToNorBlock(FIL *fil, u32 remaining, u8 *block, u32 *pos_io, u32 *nor_addr_io)
{
	while(remaining)
	{
		u32 chunk = remaining < 0x20000 - *pos_io ? remaining : 0x20000 - *pos_io;
		UINT br = 0;
		if(f_read(fil, block + *pos_io, chunk, &br) != FR_OK || br != chunk)
			return 0;
		*pos_io += br; remaining -= br;
		if(*pos_io == 0x20000) { Air_FlushNorBlock(*nor_addr_io, block); *nor_addr_io += 0x20000; *pos_io = 0; if(air_nor_flush_failed) return 0; }
	}
	return 1;
}

static int Air_PadNorBlock(u32 remaining, u8 *block, u32 *pos_io, u32 *nor_addr_io)
{
	while(remaining)
	{
		u32 chunk = remaining < 0x20000 - *pos_io ? remaining : 0x20000 - *pos_io;
		*pos_io += chunk; remaining -= chunk;
		if(*pos_io == 0x20000) { Air_FlushNorBlock(*nor_addr_io, block); *nor_addr_io += 0x20000; *pos_io = 0; if(air_nor_flush_failed) return 0; }
	}
	return 1;
}

static u32 Air_LoadBuiltinPlugin2NOR(TCHAR *filename, u32 is_EMU,
	const u32 *lz, const char *cmdname, const char *gamename)
{
	FM_NOR_FS tmpNorFS;
	u32 args_block[0x58 / 4];
	u32 filesize, rom_start, args_offset, need, res, nor_addr, pos = 0, remaining;
	UINT br;
	u8 *block = pReadCache;

	if((lz[0] & 0xFF) != 0x10)
		return 1;
	rom_start = lz[0] >> 8;
	if(!rom_start || (rom_start & 3))
		return 1;
	res = f_open(&gfile, filename, FA_READ);
	if(res != FR_OK)
		return 1;
	filesize = f_size(&gfile);
	f_close(&gfile);
	if(!filesize)
		return 1;
	/* Oversize GBAvid (type 11), GBAmp3 (type 13) and GBAtxt (type 15)
	   launch plugin-only: store a plugin-only NOR entry (ABI filesize 0)
	   instead of copying the movie into NOR; the player streams it
	   from SD by name. */
	u32 abi_filesize = filesize;
	int omit_file = 0;
	if((is_EMU == 11 || is_EMU == 13 || is_EMU == 15) && (unsigned long long)rom_start + filesize > 0xE00000)
	{
		omit_file = 1;
		abi_filesize = 0;
	}
	args_offset = Air_AlignUp(rom_start + abi_filesize, 0x8000);
	need = Air_AlignUp(args_offset + 0x58, 0x40000);
	Check_NOR_flash();
	u32 Write2Addr = Find_NOR_space(need);
	if(Write2Addr == 0)
		return 2;
	if(game_total_NOR >= MAX_NOR)
		return 2;
	memset(&tmpNorFS, 0, sizeof(tmpNorFS));
	tmpNorFS.rompage = Write2Addr >> 17;
	tmpNorFS.filesize = need;
	tmpNorFS.have_patch = 0;
	tmpNorFS.have_RTS = (u16)(abi_filesize & 0xFFFF);
	tmpNorFS.is_64MBrom = 0;
	tmpNorFS.savemode = 0xee;
	tmpNorFS.reserved1 = (u8)is_EMU;
	tmpNorFS.reserved2 = (u16)(abi_filesize >> 16);
	snprintf(tmpNorFS.filename, sizeof(tmpNorFS.filename), "%s", filename);
	memcpy(tmpNorFS.gamename, gamename, 16);
	{
		char fullpath[256];
		Air_BuildSelectedFullPath(filename, fullpath, sizeof(fullpath));
		Air_PogoShellArguments(cmdname, filename, fullpath, rom_start, abi_filesize,
			args_offset, args_block);
	}
	dmaCopy(&tmpNorFS, &pNorFS[game_total_NOR], sizeof(FM_NOR_FS));
	memset(block, 0xFF, 0x20000);
	nor_addr = Write2Addr;
	air_nor_flush_failed = 0;
	if(!Air_LzStreamWrite(lz, block, &pos, &nor_addr, rom_start)) return 3;
	if(!omit_file)
	{
	res = f_open(&gfile, filename, FA_READ);
	if(res != FR_OK)
		return 1;
	remaining = filesize;
	if(!Air_StreamFileToNorBlock(&gfile, remaining, block, &pos, &nor_addr)) { f_close(&gfile); return 3; }
	f_close(&gfile);
	}
	remaining = args_offset - (rom_start + abi_filesize);
	if(!Air_PadNorBlock(remaining, block, &pos, &nor_addr)) return 3;
	memcpy(block + pos, args_block, 0x58);
	pos += 0x58;
	if(pos == 0x20000) { Air_FlushNorBlock(nor_addr, block); nor_addr += 0x20000; pos = 0; } if(air_nor_flush_failed) { f_close(&gfile); return 3; }
	remaining = need - (args_offset + 0x58);
	if(!Air_PadNorBlock(remaining, block, &pos, &nor_addr)) return 3;
	if(pos && !Air_FlushNorBlock(nor_addr, block)) return 3;
	if(air_nor_flush_failed) return 3;
	Save_NORgame_info((u16*)pNorFS, sizeof(FM_NOR_FS)*0x40);
	Read_NORgame_info();
	if(pNorFS[game_total_NOR].rompage != (Write2Addr >> 17) ||
	   pNorFS[game_total_NOR].filesize != need)
		return 3;
	return 0;
}

static u32 Air_LoadSatoru2NOR(TCHAR *filename, u32 is_EMU)
{
	FM_NOR_FS tmpNorFS;
	u32 filesize, rom_start, need, res, nor_addr, pos = 0, remaining;
	UINT br;
	u8 *block = pReadCache;

	if((satoru_lz[0] & 0xFF) != 0x10)
		return 1;
	rom_start = satoru_lz[0] >> 8;
	if(!rom_start || (rom_start & 3))
		return 1;
	res = f_open(&gfile, filename, FA_READ);
	if(res != FR_OK)
		return 1;
	filesize = f_size(&gfile);
	f_close(&gfile);
	if(!filesize)
		return 1;
	need = (rom_start + filesize + 0x3FFFF) & ~0x3FFFF;
	Check_NOR_flash();
	u32 Write2Addr = Find_NOR_space(need);
	if(Write2Addr == 0)
		return 2;
	if(game_total_NOR >= MAX_NOR)
		return 2;
	memset(&tmpNorFS, 0, sizeof(tmpNorFS));
	tmpNorFS.rompage = Write2Addr >> 17;
	tmpNorFS.filesize = need;
	tmpNorFS.have_patch = 0;
	tmpNorFS.is_64MBrom = 0;
	tmpNorFS.savemode = 0xee;
	tmpNorFS.reserved1 = (u8)is_EMU;
	snprintf(tmpNorFS.filename, sizeof(tmpNorFS.filename), "%s", filename);
	memcpy(tmpNorFS.gamename, "SATORU GB/GBC   ", 16);
	dmaCopy(&tmpNorFS, &pNorFS[game_total_NOR], sizeof(FM_NOR_FS));
	memset(block, 0xFF, 0x20000);
	nor_addr = Write2Addr;
	air_nor_flush_failed = 0;
	if(!Air_LzStreamWrite(satoru_lz, block, &pos, &nor_addr, rom_start)) return 3;
	res = f_open(&gfile, filename, FA_READ);
	if(res != FR_OK)
		return 1;
	remaining = filesize;
	if(!Air_StreamFileToNorBlock(&gfile, remaining, block, &pos, &nor_addr)) { f_close(&gfile); return 3; }
	f_close(&gfile);
	remaining = need - (rom_start + filesize);
	if(!Air_PadNorBlock(remaining, block, &pos, &nor_addr)) return 3;
	if(pos && !Air_FlushNorBlock(nor_addr, block)) return 3;
	if(air_nor_flush_failed) return 3;
	Save_NORgame_info((u16*)pNorFS, sizeof(FM_NOR_FS)*0x40);
	Read_NORgame_info();
	if(pNorFS[game_total_NOR].rompage != (Write2Addr >> 17) ||
	   pNorFS[game_total_NOR].filesize != need)
		return 3;
	return 0;
}

u32 IWRAM_CODE LoadEMU2NOR(TCHAR *filename, u32 NORaddress,u32 is_EMU)
{
	UINT  ret;
	u32 filesize;
	u32 res;
	u32 blocknum;
	char msg[20];
	
	u32 Address;
	vu16 page=0;
	//SetPSRampage(page);
	u32 readsize;
	FM_NOR_FS tmpNorFS ;
	char temp[50];
	
	u32 fileneedsize;
	
	u32 rom_start_address=0;
	
	Clear(60,160-15,120,15,gl_color_cheat_black,1);
	DrawHZText12(gl_writing,0,78,160-15,gl_color_text,1);
	if(is_EMU == 1 || is_EMU == 2)
		return Air_LoadSatoru2NOR(filename, is_EMU);
	if(is_EMU == 3)
		return Air_LoadBuiltinPlugin2NOR(filename, is_EMU, pocketnes_lz,
			"nes.gba", "PocketNES       ");
	if(is_EMU == 8)
		return Air_LoadBuiltinPlugin2NOR(filename, is_EMU, image_lz,
			"img.gba", "IMAGE VIEWER    ");
	if(is_EMU == 9)
		return Air_LoadBuiltinPlugin2NOR(filename, is_EMU, a26_lz,
			"a26.gba", "ATARI 2600      ");
	if(is_EMU == 10)
		return Air_LoadBuiltinPlugin2NOR(filename, is_EMU, pceadvance_lz,
			"pce.gba", "PCE ADVANCE     ");
	if(is_EMU == 11)
		return Air_LoadBuiltinPlugin2NOR(filename, is_EMU, gbavid_lz,
			"agv.gba", "GBA VIDEO       ");
	if(is_EMU == 12)
		return Air_LoadBuiltinPlugin2NOR(filename, is_EMU, s8gba_lz,
			"s8gba.gba", "S8GBA           ");
	if(is_EMU == 13)
		return Air_LoadBuiltinPlugin2NOR(filename, is_EMU, gbamp3_lz,
			"mp3.gba", "GBAMP3          ");
	if(is_EMU == 15)
		return Air_LoadBuiltinPlugin2NOR(filename, is_EMU, gbatxt_lz,
			"txt.gba", "GBATXT          ");
	
	res = f_open(&gfile, filename, FA_READ);
	if(res == FR_OK)
	{
		filesize = f_size(&gfile);	
		
		fileneedsize = 0;
	}	
	else 
		return 1;
		
	if(filesize > 0x07C00000) { f_close(&gfile); return 2; }
	{
		unsigned long long need = ((((unsigned long long)fileneedsize+filesize+0x3FFFF)/0x40000)*0x40000);
		if(need > 0x8000000ULL) { f_close(&gfile); return 2; }
		fileneedsize = (u32)need;
	}

	if(game_total_NOR >= MAX_NOR) { f_close(&gfile); return 2; }
	Check_NOR_flash();		
	u32 Write2Addr = Find_NOR_space(fileneedsize);
	if(Write2Addr==0) { f_close(&gfile); return 2; }
			
	

	{		 		 
		memset(&tmpNorFS, 0, sizeof(tmpNorFS));
		tmpNorFS.rompage = Write2Addr >> 17;
		tmpNorFS.filesize = fileneedsize;
		tmpNorFS.have_patch = 0;
		tmpNorFS.is_64MBrom = 0;
		tmpNorFS.savemode = 0xee;
		tmpNorFS.reserved1 = is_EMU;
		
		snprintf(tmpNorFS.filename, sizeof(tmpNorFS.filename), "%s", filename);
		dmaCopy(&tmpNorFS,&pNorFS[game_total_NOR], sizeof(FM_NOR_FS));
			
		f_lseek(&gfile, 0x0000);		
		readsize = 0x20000 - rom_start_address;
		u32 want = filesize < readsize ? filesize : readsize;
		if(f_read(&gfile, pReadCache+rom_start_address, want, &ret) != FR_OK || ret != want) { f_close(&gfile); return 3; }
		if(want < readsize) memset(pReadCache+rom_start_address+want, 0xFF, readsize-want);

		if(!Block_Erase(Write2Addr)) { f_close(&gfile); return 3; }//²âÊÔ0
		if(!WriteFlash_with64word(Write2Addr,pReadCache,0x20000)) { f_close(&gfile); return 3; }

		blocknum = 0x20000;
		for(u32 readaddress=readsize;readaddress<filesize;readaddress+=0x20000)
		{		
			sprintf(msg,"%luMb",(blocknum)/0x20000);
			Clear(78+54,160-15,110,15,gl_color_cheat_black,1);
			DrawHZText12(msg,0,78+54,160-15,gl_color_text,1);

			u32 want = filesize - readaddress < 0x20000 ? filesize - readaddress : 0x20000;
			if(f_read(&gfile, pReadCache, want, &ret) != FR_OK || ret != want) { f_close(&gfile); return 3; }
			if(want < 0x20000) memset(pReadCache+want, 0xFF, 0x20000-want);

			if(!Block_Erase(Write2Addr+blocknum)) { f_close(&gfile); return 3; }
			if(!WriteFlash_with64word(Write2Addr+blocknum,pReadCache,0x20000)) { f_close(&gfile); return 3; }
			blocknum += 0x20000;
		}
		f_close(&gfile);
		Save_NORgame_info((u16*)pNorFS,sizeof(FM_NOR_FS)*0x40);
		Read_NORgame_info();
		if(pNorFS[game_total_NOR].rompage != (Write2Addr >> 17) ||
		   pNorFS[game_total_NOR].filesize != fileneedsize)
			return 3;
		
		return 0;
	}
	
	//return 0;
}
//---------------------------------------------------------------------------------
/* PogoShell plugin launch (DE parity, adapted to the AIR NOR writer):
   plugin bytes, then the target file right behind them, then the
   0x58-byte argument header at a 0x8000 boundary. The IWRAM argument
   block (magic, argc, argv strings, sizes) is rebuilt at boot time
   from the NOR catalog entry, as the menu keeps running in between. */
static u32 Air_AlignUp(u32 value, u32 alignment)
{
	return (value + alignment - 1) & ~(alignment - 1);
}

/* DSSMM (2026-12-14): convert a CP936 (GBK) string to UTF-8 for the
 * PogoShell ABI argument block. Built-in SD plugins (GBAmp3, GBAvid,
 * image viewer) open files through their own UTF-8 FatFs (gbaSD
 * FF_LFN_UNICODE=2), so raw kernel GBK bytes garble any non-ASCII
 * path segment and such files fail to open in the plugin. ASCII is
 * unchanged. Writes at most cap-1 chars plus NUL and never splits a
 * UTF-8 sequence. Returns chars written excluding the NUL. */
static u32 Air_GbkToUtf8Bounded(const char *src, char *dst, u32 cap)
{
	u32 o = 0;
	if(!cap)
		return 0;
	while((*src != '\0') && (o + 1 < cap))
	{
		unsigned char b0 = (unsigned char)*src;
		if(b0 < 0x80)
		{
			dst[o++] = (char)b0;
			src++;
			continue;
		}
		if(src[1] == '\0')
			break;
		{
			WCHAR wc = ff_oem2uni((WCHAR)((b0 << 8) | (unsigned char)src[1]), 936);
			char enc[3];
			u32 n;
			if(!wc)
				wc = '?';
			if(wc < 0x80)
			{
				enc[0] = (char)wc;
				n = 1;
			}
			else if(wc < 0x800)
			{
				enc[0] = (char)(0xC0 | (wc >> 6));
				enc[1] = (char)(0x80 | (wc & 0x3F));
				n = 2;
			}
			else
			{
				enc[0] = (char)(0xE0 | (wc >> 12));
				enc[1] = (char)(0x80 | ((wc >> 6) & 0x3F));
				enc[2] = (char)(0x80 | (wc & 0x3F));
				n = 3;
			}
			if(o + n >= cap)
				break;
			memcpy(dst + o, enc, n);
			o += n;
			src += 2;
		}
	}
	dst[o] = '\0';
	return o;
}

static void Air_PogoShellArguments(const char *cmdname, const char *filename, const char *fullpath,
	u32 cmdsize, u32 filesize, u32 args_offset, u32 *rom_block)
{
	u32 *p, addr;
	char *ptr, *cmdptr, *fileptr;

	addr = 0x08000000 + cmdsize;
	p = (u32 *)(0x02000000 + 255 * 1024);
	p[0] = 0xFAB0BABE;
	ptr = (char *)&p[2];
	*ptr++ = '/';
	cmdptr = ptr;
Air_CopyArgName(ptr, cmdname);
	ptr += (strlen(ptr) + 1);
	*ptr++ = '/';
	fileptr = ptr;
/* DSSMM (2026-12-14): pass the filename untruncated (bounded by
	 * the plugin's 47-char ABI name buffer and the remaining block
	 * room), converting GBK to UTF-8; see the DE lane rationale. */
	{
		char *filename_end = (char*)p + 88;
		u32 filename_room = (ptr < filename_end) ? (u32)(filename_end - ptr - 1) : 0;
		if(filename_room > 47)
			filename_room = 47;
		ptr += Air_GbkToUtf8Bounded(filename, ptr, filename_room + 1) + 1;
	}

	/* Third string: the selected file's full path, bounded by the
	   96-byte ABI block at 0x0203FBF8 (AIR port of SuperFW PR #34).
	   Storage plugins launched without an appended game open it
	   directly; older plugins stop at the second string. NULL
	   (NOR-catalog boots, path unknown) leaves it empty. */
	{
		char *end = (char*)p + 88;
		if(fullpath && ptr < end)
		{
			size_t room = (size_t)(end - ptr - 1);
			/* DSSMM (2026-12-14): deliver the full path as UTF-8;
			 * storage plugins open it through their UTF-8 FatFs. */
			ptr += Air_GbkToUtf8Bounded(fullpath, ptr, room + 1);
		}
		if(ptr < end) *ptr = '\0';
	}

	p[1] = 2;
	p[-1] = addr;
	p[-2] = filesize;
	if(rom_block)
	{
		u32 *q = rom_block;
		u32 offset = args_offset + 0x08000000 + 8;
		*q++ = 0xFAB0BABE;
		*q++ = (2 * (32 + 4 + 4)) | 0x80000000;
		memcpy(q, cmdptr, 32); q += 32 / 4;
		*q++ = cmdsize;
		*q++ = 0x08000000 - offset;
		memcpy(q, fileptr, 32); q += 32 / 4;
		*q++ = filesize;
		*q++ = addr - offset;
	}
}

static int Air_FlushNorBlock(u32 address, u8 *block)
{
	/* Latch the first failure: streaming callers check the latch
	   before saving the NOR catalog, and further flush attempts
	   become no-ops instead of writing to a NOR that just failed. */
	if(air_nor_flush_failed)
		return 0;
	if(!Block_Erase(address) ||
	   !WriteFlash_with64word(address, block, 0x20000))
	{
		air_nor_flush_failed = 1;
		return 0;
	}
	memset(block, 0xFF, 0x20000);
	return 1;
}

u32 IWRAM_CODE LoadPlugin2NOR(TCHAR *filename, u32 is_EMU)
{
	FILINFO pinfo;
	FM_NOR_FS tmpNorFS;
	u32 args_block[0x58 / 4];
	u32 plugin_size, filesize, rom_start, args_offset, need, res;
	u32 nor_addr, pos = 0, remaining;
	UINT br;
	u8 *block = pReadCache;

	Clear(60,160-15,120,15,gl_color_cheat_black,1);
	DrawHZText12(gl_writing,0,78,160-15,gl_color_text,1);
	if(f_stat(air_plugin, &pinfo) != FR_OK || !pinfo.fsize)
		return 1;
	plugin_size = pinfo.fsize;
	res = f_open(&gfile, filename, FA_READ);
	if(res != FR_OK)
		return 1;
	filesize = f_size(&gfile);
	f_close(&gfile);
	if(!filesize)
		return 1;
	if((unsigned long long)rom_start + filesize > 0xE00000)
		return 2;
	rom_start = Air_AlignUp(plugin_size, 4);
	args_offset = Air_AlignUp(rom_start + filesize, 0x8000);
	need = Air_AlignUp(args_offset + 0x58, 0x40000);
	Check_NOR_flash();
	u32 Write2Addr = Find_NOR_space(need);
	if(Write2Addr == 0)
		return 2;
	if(game_total_NOR >= MAX_NOR)
		return 2;
	memset(&tmpNorFS, 0, sizeof(tmpNorFS));
	tmpNorFS.rompage = Write2Addr >> 17;
	tmpNorFS.filesize = need;
	tmpNorFS.have_patch = 0;
	tmpNorFS.have_RTS = (u16)(filesize & 0xFFFF);
	tmpNorFS.is_64MBrom = 0;
	tmpNorFS.savemode = 0xee;
	tmpNorFS.reserved1 = (u8)is_EMU;
	tmpNorFS.reserved2 = (u16)(filesize >> 16);
	snprintf(tmpNorFS.filename, sizeof(tmpNorFS.filename), "%s", filename);
	{
		const char *base = strrchr(air_plugin, '/');
		base = base ? base + 1 : air_plugin;
		strncpy(tmpNorFS.gamename, base, 15);
		tmpNorFS.gamename[15] = 0;
		{
			char fullpath[256];
			Air_BuildSelectedFullPath(filename, fullpath, sizeof(fullpath));
			Air_PogoShellArguments(base, filename, fullpath, rom_start, filesize,
				args_offset, args_block);
		}
	}
	dmaCopy(&tmpNorFS, &pNorFS[game_total_NOR], sizeof(FM_NOR_FS));
	memset(block, 0xFF, 0x20000);
	nor_addr = Write2Addr;
	air_nor_flush_failed = 0;
	res = f_open(&gfile, air_plugin, FA_READ);
	if(res != FR_OK)
		return 1;
	remaining = plugin_size;
	if(!Air_StreamFileToNorBlock(&gfile, remaining, block, &pos, &nor_addr)) { f_close(&gfile); return 3; }
	f_close(&gfile);
	remaining = rom_start - plugin_size;
	if(!Air_PadNorBlock(remaining, block, &pos, &nor_addr)) return 3;
	res = f_open(&gfile, filename, FA_READ);
	if(res != FR_OK)
		return 1;
	remaining = filesize;
	if(!Air_StreamFileToNorBlock(&gfile, remaining, block, &pos, &nor_addr)) { f_close(&gfile); return 3; }
	f_close(&gfile);
	remaining = args_offset - (rom_start + filesize);
	if(!Air_PadNorBlock(remaining, block, &pos, &nor_addr)) return 3;
	memcpy(block + pos, args_block, 0x58);
	pos += 0x58;
	if(pos == 0x20000) { Air_FlushNorBlock(nor_addr, block); nor_addr += 0x20000; pos = 0; } if(air_nor_flush_failed) { f_close(&gfile); return 3; }
	remaining = need - (args_offset + 0x58);
	if(!Air_PadNorBlock(remaining, block, &pos, &nor_addr)) return 3;
	if(pos && !Air_FlushNorBlock(nor_addr, block)) return 3;
	if(air_nor_flush_failed) return 3;
	Save_NORgame_info((u16*)pNorFS, sizeof(FM_NOR_FS)*0x40);
	Read_NORgame_info();
	if(pNorFS[game_total_NOR].rompage != (Write2Addr >> 17) ||
	   pNorFS[game_total_NOR].filesize != need)
		return 3;
	return 0;
}

extern u16 SET_info_buffer [0x200]EWRAM_BSS;
void save_set_info_SELECT(void)
{
	u32 address;
	for(address=0;address < address_max;address++)
	{
		SET_info_buffer[address] = Read_SET_info(address);
	}
	SET_info_buffer[address_show_Thumbnail] = gl_show_Thumbnail;
	
	//save to nor 
	Save_SET_info(SET_info_buffer,0x200);
}
//---------------------------------------------------------------------------------
//Sort folder
void Sort_folder(u32 folder_total)
{
	u32 gap;
	u32 i;
	u32 j;

	/* Shell sort (DE a6c3aaf parity): the old bubble sort is O(n^2)
	   comparisons with three DMA copies per swap. */
	for(gap = folder_total / 2; gap > 0; gap /= 2)
	{
		for(i = gap; i < folder_total; i++)
		{
			const char *temp_name = Folder_io_name(&pFolder[i]);
			u8 temp_slot = launcher_longname_folder_slot[i];
			dmaCopy(&pFolder[i], &pFolder_temp, sizeof(FM_Folder_FS));
			for(j = i; j >= gap; j -= gap)
			{
				int get = strcmp(pFolder[j - gap].filename, pFolder_temp.filename);
				if(get == 0)
					get = strcmp(Folder_io_name(&pFolder[j - gap]), temp_name);
				if(get <= 0)
					break;
				dmaCopy(&pFolder[j - gap], &pFolder[j], sizeof(FM_Folder_FS));
				launcher_longname_folder_slot[j] = launcher_longname_folder_slot[j - gap];
			}
			dmaCopy(&pFolder_temp, &pFolder[j], sizeof(FM_Folder_FS));
			launcher_longname_folder_slot[j] = temp_slot;
		}
	}
}
//---------------------------------------------------------------------------------
//Sort file 
void Sort_file(u32 game_total_SD)
{
	u32 gap;
	u32 i;
	u32 j;

	/* Shell sort (DE Sort_file parity): the old bubble sort is
	   O(n^2) comparisons with three DMA copies per swap. */
	for(gap = game_total_SD / 2; gap > 0; gap /= 2)
	{
		for(i = gap; i < game_total_SD; i++)
		{
			const char *temp_name = File_io_name(&pFilename_buffer[i]);
			u8 temp_slot = launcher_longname_file_slot[i];
			dmaCopy(&pFilename_buffer[i], &pFilename_temp, sizeof(FM_FILE_FS));
			for(j = i; j >= gap; j -= gap)
			{
				int get = strcmp(pFilename_buffer[j - gap].filename, pFilename_temp.filename);
				if(get == 0)
					get = strcmp(File_io_name(&pFilename_buffer[j - gap]), temp_name);
				if(get <= 0)
					break;
				dmaCopy(&pFilename_buffer[j - gap], &pFilename_buffer[j], sizeof(FM_FILE_FS));
				launcher_longname_file_slot[j] = launcher_longname_file_slot[j - gap];
			}
			dmaCopy(&pFilename_temp, &pFilename_buffer[j], sizeof(FM_FILE_FS));
			launcher_longname_file_slot[j] = temp_slot;
		}
	}
}	
//---------------------------------------------------------------------------------
enum { THUMBNAIL_HEADER = 54, TITLE_WIDTH = 120, BOX_WIDTH = 80, THUMBNAIL_HEIGHT = 80 };
static u16 shared_thumbnail_width = TITLE_WIDTH;
#define AIR_CAROUSEL_CACHE_OFFSET 0xB000
#define AIR_CAROUSEL_MOTION_STEPS 4
static u32 carousel_cache_index = 0xFFFFFFFF;
static u16 carousel_cache_width;
static u8 carousel_cache_page;
static u8 carousel_cache_mode;
static u8 carousel_cache_transparent;
static u8 carousel_cache_valid;

#ifdef AIR_CAROUSEL_FIXTURE
extern void AirCarouselMotionFixtureObserve(void);
#define AIR_CAROUSEL_MOTION_OBSERVE() AirCarouselMotionFixtureObserve()
#else
#define AIR_CAROUSEL_MOTION_OBSERVE() ((void)0)
#endif

static u16 Thumbnail_width(void)
{
	if(gl_show_Thumbnail == ThumbnailShared)
		return shared_thumbnail_width;
	return gl_show_Thumbnail == ThumbnailBox ||
		gl_show_Thumbnail == ThumbnailCarouselBox ||
		gl_show_Thumbnail == ThumbnailVerticalBox ? BOX_WIDTH : TITLE_WIDTH;
}

static int Thumbnail_is_carousel(void)
{
	return gl_show_Thumbnail == ThumbnailCarouselTitle ||
		gl_show_Thumbnail == ThumbnailCarouselBox ||
		gl_show_Thumbnail == ThumbnailVerticalTitle ||
		gl_show_Thumbnail == ThumbnailVerticalBox;
}

static int Thumbnail_is_vertical(void)
{
	return gl_show_Thumbnail == ThumbnailVerticalTitle ||
		gl_show_Thumbnail == ThumbnailVerticalBox;
}

static void Clear_Carousel_Thumbnail_Cache(void)
{
	carousel_cache_valid = 0;
	carousel_cache_index = 0xFFFFFFFF;
}

static void Cache_Carousel_Thumbnail(u32 page, u32 index, u16 width,
	int transparent)
{
	if(!width || width != Thumbnail_width() ||
	   (page != SD_list && page != NOR_list))
	{
		Clear_Carousel_Thumbnail_Cache();
		return;
	}

	memcpy(pReadCache + AIR_CAROUSEL_CACHE_OFFSET,
		pReadCache + 0x10000 + THUMBNAIL_HEADER,
		width * THUMBNAIL_HEIGHT * sizeof(u16));
	carousel_cache_index = index;
	carousel_cache_page = (u8)page;
	carousel_cache_mode = (u8)gl_show_Thumbnail;
	carousel_cache_width = width;
	carousel_cache_transparent = transparent != 0;
	carousel_cache_valid = 1;
}

static char *Trim_artwork_setting(char *text)
{
	text += strspn(text, " \t\r\n");
	char *end = text + strlen(text);
	while(end > text && strchr(" \t\r\n", end[-1]))
		*--end = 0;
	return text;
}

static const char *const air_boot_names[] = {"Start", "SD", "NOR", "Recents", "Favorites", "Last game"};
static const PAGE_NUM air_boot_pages[] = {START_PAGE, SD_list, NOR_list, RECENT, FAVOURITES, SD_list};
#define AIR_BOOT_COUNT (sizeof(air_boot_pages) / sizeof(air_boot_pages[0]))
static u16 air_boot;
static int start_panel_favourites;
static int air_start_enabled = 1;
static int shared_view_explicit;
static u16 air_wrap = 1;
static const char *const air_wrap_names[] = {"Off", "On", "On, Not SYSTEM"};

static void Read_launcher_preferences(void)
{
	char line[96];
	int have_thumbnails = 0, have_theme = 0, have_colour = 0;
	int view = -1;
	const u16 *skin = gImage_SD;
	if(skin[18 * 240] == RGB(0, 0, 0) && skin[20 * 240] == RGB(28, 28, 28))
	{
		air_theme = 1;
		air_accent = 1;
	}
	if(AirSettings_Open(&gfile) != FR_OK)
		goto apply_saved_appearance;
	while(f_gets(line, sizeof(line), &gfile))
	{
		if(!strchr(line, '\n') && !f_eof(&gfile))
		{
			while(f_gets(line, sizeof(line), &gfile) && !strchr(line, '\n'))
				;
			continue;
		}
		line[strcspn(line, "#;")] = 0;
		char *value = strchr(line, '=');
		if(!value)
			continue;
		*value++ = 0;
		char *key = Trim_artwork_setting(line);
		value = Trim_artwork_setting(value);
		if(!strcasecmp(key, "Thumbnails") && !have_thumbnails)
		{
			have_thumbnails = 1;
			if(!strcasecmp(value, "Box") || !strcmp(value, "1"))
				shared_thumbnail_width = BOX_WIDTH;
		}
		else if(!strcasecmp(key, "Theme"))
		{
			if(!strcasecmp(value, "DSSMM")) { air_theme = 1; have_theme = 1; }
			for(u16 i = 0; i < AIR_THEME_COUNT; i++)
				if(!strcasecmp(value, air_theme_names[i]))
				{
					air_theme = i + 1;
					have_theme = 1;
				}
			if(!strcasecmp(value, "Lite")) { air_theme = 1; have_theme = 1; }
		}
		else if(!strcasecmp(key, "Colour") || !strcasecmp(key, "Color"))
		{
			if(!strcasecmp(value, "Default")) { air_accent = 0; have_colour = 1; }
			for(u16 i = 0; i < AIR_ACCENT_COUNT; i++)
				if(!strcasecmp(value, air_accent_names[i]))
				{
					air_accent = i + 1;
					have_colour = 1;
				}
		}
		else if(!strcasecmp(key, "View mode"))
		{
			if(!strcasecmp(value, "List")) view = 0;
			else if(!strcasecmp(value, "List + art")) view = 1;
			else if(!strcasecmp(value, "Horizontal")) view = 2;
			else if(!strcasecmp(value, "Vertical")) view = 3;
		}
		else if(!strcasecmp(key, "Wrap list") || !strcasecmp(key, "Wrap around"))
		{
			for(u16 i = 0; i < 3; i++)
				if(!strcasecmp(value, air_wrap_names[i]))
					air_wrap = i;
		}
		else if(!strcasecmp(key, "Clock format"))
		{
			if(!strcasecmp(value, "12 hour") || !strcasecmp(value, "12-hour") ||
			   !strcasecmp(value, "12H") || !strcmp(value, "12") || !strcmp(value, "1"))
				air_clock_24_hour = 0;
			else if(!strcasecmp(value, "24 hour") || !strcasecmp(value, "24-hour") ||
			   !strcasecmp(value, "24H") || !strcmp(value, "24"))
				air_clock_24_hour = 1;
		}
		else if(!strcasecmp(key, "List folders"))
		{
			if(!strcasecmp(value, "On")) air_list_folders = 1;
			else if(!strcasecmp(value, "Off")) air_list_folders = 0;
		}
		else if(!strcasecmp(key, "Hide system files"))
		{
			if(!strcasecmp(value, "On")) air_hide_system_files = 1;
			else if(!strcasecmp(value, "Off")) air_hide_system_files = 0;
		}
		else if(!strcasecmp(key, "List art"))
		{
			if(!strcasecmp(value, "Center") || !strcasecmp(value, "Centre")) air_list_art_position = 0;
			else if(!strcasecmp(value, "Top")) air_list_art_position = 1;
			else if(!strcasecmp(value, "Bottom")) air_list_art_position = 2;
		}
		else if(!strcasecmp(key, "Clean list"))
		{
			if(!strcasecmp(value, "On")) air_clean_list = 1;
			else if(!strcasecmp(value, "Off")) air_clean_list = 0;
		}
		else if(!strcasecmp(key, "Animations"))
		{
			if(!strcasecmp(value, "On")) air_animations = 1;
			else if(!strcasecmp(value, "Off")) air_animations = 0;
		}
		else if(!strcasecmp(key, "Sounds"))
		{
			if(!strcasecmp(value, "On")) air_sounds = 1;
			else if(!strcasecmp(value, "Off")) air_sounds = 0;
		}
		else if(!strcasecmp(key, "Side size"))
		{
			if(!strcasecmp(value, "Equal")) air_side_equal = 1;
			else if(!strcasecmp(value, "Small")) air_side_equal = 0;
		}
		else if(!strcasecmp(key, "Boot mode"))
		{
			for(u16 i = 0; i < 3; i++)
				if(!strcasecmp(value, air_boot_mode_names[i])) air_boot_mode = i;
		}
		else if(!strcasecmp(key, "Quick start hotkey"))
		{
			for(u16 i = 0; i < 5; i++)
				if(!strcasecmp(value, air_quickstart_names[i])) air_quickstart_key = i;
		}
		else if(!strcasecmp(key, "Last launch mode"))
		{
			if(!strcasecmp(value, "Addon")) air_last_launch_addon = 1;
			else if(!strcasecmp(value, "Clean")) air_last_launch_addon = 0;
		}
		else if(!strcasecmp(key, "Start screen"))
		{
			if(!strcasecmp(value, "On")) air_start_enabled = 1;
			else if(!strcasecmp(value, "Off")) air_start_enabled = 0;
		}
		else if(!strcasecmp(key, "Start source"))
		{
			if(!strcasecmp(value, "Favourites") || !strcasecmp(value, "Favorites")) start_panel_favourites = 1;
			else if(!strcasecmp(value, "Recents") || !strcasecmp(value, "Last Played")) start_panel_favourites = 0;
		}
		else if(!strcasecmp(key, "In-game RTC"))
		{
			if(!strcasecmp(value, "On")) gl_ingame_RTC_open_status = 1;
			else if(!strcasecmp(value, "Off")) gl_ingame_RTC_open_status = 0;
		}
		else if(!strcasecmp(key, "Art border"))
		{
			for(u16 i = 0; i < 5; i++)
				if(!strcasecmp(value, air_art_border_names[i])) air_art_border = i;
		}
		else if(!strcasecmp(key, "Rounded corners"))
		{
			for(u16 i = 0; i < 3; i++)
				if(!strcasecmp(value, air_rounded_names[i])) air_rounded_corners = i;
		}
		else if(!strcasecmp(key, "Boot to"))
		{
			for(u16 i = 0; i < AIR_BOOT_COUNT; i++)
				if(!strcasecmp(value, air_boot_names[i]))
					air_boot = i;
			if(!strcasecmp(value, "SD Card") || !strcmp(value, "1")) air_boot = 1;
			if(!strcmp(value, "2")) air_boot = 2;
			if(!strcmp(value, "4")) air_boot = 3;
			if(!strcasecmp(value, "Favorites") || !strcmp(value, "5")) air_boot = 4;
		}
	}
	f_close(&gfile);

apply_saved_appearance:;
	u16 stored = Read_SET_info(address_air_appearance);
	if((stored & 0xff80) == 0xa600 && (stored & 31) <= AIR_ACCENT_COUNT)
	{
		if(!have_theme) air_theme = (stored >> 5) & 3;
		if(!have_colour) air_accent = stored & 31;
	}
	shared_view_explicit = view >= 0;
	if(view == 0)
		gl_show_Thumbnail = ThumbnailOff;
	else if(view == 1)
		gl_show_Thumbnail = shared_thumbnail_width == BOX_WIDTH ? ThumbnailBox : ThumbnailTitle;
	else if(view == 2)
		gl_show_Thumbnail = shared_thumbnail_width == BOX_WIDTH ? ThumbnailCarouselBox : ThumbnailCarouselTitle;
	else if(view == 3)
		gl_show_Thumbnail = shared_thumbnail_width == BOX_WIDTH ? ThumbnailVerticalBox : ThumbnailVerticalTitle;
	/* Themes are Light/Dark/Auto only; legacy DSSMM/no-key defaults to Light. */
	if(air_theme < 1 || air_theme > AIR_THEME_COUNT)
		air_theme = 1;
}

static void Apply_theme_mode(void)
{
	air_dark = air_theme == 2;
	if(air_theme == 3)
	{
		u8 time[3] = {0xff, 0, 0};
		rtc_enable();
		rtc_gettime(time);
		rtc_disenable();
		u8 bcd = time[0] & 0x3f;
		if((bcd & 15) < 10)
		{
			u8 hour = UNBCD(bcd);
			air_dark = hour < 24 && (hour < 8 || hour >= 20);
		}
	}
}

static u16 Read_thumbnail_file(const TCHAR *path, u16 width, int *transparent)
{
	u8 *bitmap = pReadCache + 0x10000;
	const UINT size = THUMBNAIL_HEADER + width * THUMBNAIL_HEIGHT * 2;
	UINT bytes_read;
	if(f_open(&gfile, path, FA_READ) != FR_OK)
		return 0;
	FRESULT result = f_read(&gfile, bitmap, size, &bytes_read);
	f_close(&gfile);
	if(result != FR_OK || bytes_read != size)
		return 0;
	thumb_load_generation++;
	if(!transparent)
		return width; // Match the original AIR game-code pack reader.

	// Both DSSMM bitmap height signs use the renderer's existing row order.
	static const u8 dib_prefix[] = {54,0,0,0, 40,0,0,0};
	static const u8 top_down[] = {0xb0,0xff,0xff,0xff};
	static const u8 bottom_up[] = {80,0,0,0};
	static const u8 pixel_format[] = {1,0, 16,0, 0,0,0,0};
	if(bitmap[0] != 'B' || bitmap[1] != 'M' ||
	   memcmp(bitmap + 10, dib_prefix, sizeof(dib_prefix)) ||
	   bitmap[18] != width || bitmap[19] || bitmap[20] || bitmap[21] ||
	   (memcmp(bitmap + 22, top_down, sizeof(top_down)) &&
	    memcmp(bitmap + 22, bottom_up, sizeof(bottom_up))) ||
	   memcmp(bitmap + 26, pixel_format, sizeof(pixel_format)))
		return 0;
	*transparent = !memcmp(bitmap + 6, "DST1", 4);
	if(*transparent)
	{
		/* DE method: disk transparent pixels are black (0x0000); tag them
		   with the 0x8000 sentinel in RAM so draws can skip them. */
		u16 *pixels = (u16 *)(bitmap + THUMBNAIL_HEADER);
		u32 count = (u32)width * THUMBNAIL_HEIGHT;
		for(u32 i = 0; i < count; i++)
			if(!pixels[i])
				pixels[i] = 0x8000;
	}
	return width;
}

static const char *Thumbnail_root(void)
{
	return Thumbnail_width() == BOX_WIDTH ? "/SYSTEM/IMGS2" : "/SYSTEM/IMGS";
}

static u32 Launcher_IsSystemPath(const char *path)
{
	return path && !strncasecmp(path, "/SYSTEM", 7) &&
		(!path[7] || path[7] == '/');
}

static u16 Read_mirrored_thumbnail(const TCHAR *filename, int *transparent)
{
	TCHAR directory[MAX_path_len];
	TCHAR image_path[MAX_path_len * 2 + 32];
	if(f_stat(filename, &fileinfo) != FR_OK ||
	   f_getcwd(directory, sizeof(directory)) != FR_OK)
		return 0;

	const char *dot = strrchr(fileinfo.fname, '.');
	if(!dot || dot == fileinfo.fname)
		return 0;
	int size = snprintf(image_path, sizeof(image_path), "%s%s%s%.*s.bmp",
		Thumbnail_root(), directory, directory[1] ? "/" : "",
		(int)(dot - fileinfo.fname), fileinfo.fname);
	if(size <= 0 || (size_t)size >= sizeof(image_path))
		return 0;
	return Read_thumbnail_file(image_path, Thumbnail_width(), transparent);
}

static u16 Load_Thumbnail(TCHAR *filename, u32 file_type, int *transparent)
{
	if(file_type == 0xff)
		return 0;
	/* System files are maintenance/settings content, not ROMs. */
	if(Launcher_IsSystemPath(currentpath))
		return 0;
	u16 width = Read_mirrored_thumbnail(filename, transparent);
	if(width)
		return width;
	if(file_type != 0)
		return width;

	TCHAR picpath[40];
	u8 gamecode[4];
	UINT bytes_read;
	FRESULT res;
	if(f_open(&gfile, filename, FA_READ) != FR_OK)
		return 0;
	res = f_lseek(&gfile, 0xAC);
	if(res == FR_OK)
		res = f_read(&gfile, gamecode, 4, &bytes_read);
	f_close(&gfile);
	if(res != FR_OK || bytes_read != 4)
		return 0;
	for(unsigned int i = 0; i < 4; i++)
	{
		u8 c = gamecode[i];
		if(!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')))
			return 0;
	}

	const char *format = "%s/%c/%c/%c%c%c%c.bmp";
	snprintf(picpath, sizeof(picpath), format, Thumbnail_root(),
		gamecode[0], gamecode[1], gamecode[0], gamecode[1], gamecode[2], gamecode[3]);
	width = Read_thumbnail_file(picpath, Thumbnail_width(), transparent);
	if(width)
		return width;
	snprintf(picpath, sizeof(picpath), format, "/IMGS",
		gamecode[0], gamecode[1], gamecode[0], gamecode[1], gamecode[2], gamecode[3]);
	return Read_thumbnail_file(picpath, TITLE_WIDTH, NULL);
}

static u16 Load_NOR_Thumbnail(u32 index, int *transparent)
{
	const u8 *gamecode;
	char picpath[40];
	int length;

	if(index >= game_total_NOR || index >= MAX_NOR ||
	   pNorFS[index].reserved1 != 0)
		return 0;

	gamecode = (const u8 *)&pNorFS[index].gamename[12];
	for(u32 i = 0; i < 4; i++)
		if(!((gamecode[i] >= 'A' && gamecode[i] <= 'Z') ||
		     (gamecode[i] >= '0' && gamecode[i] <= '9')))
			return 0;

	length = snprintf(picpath, sizeof(picpath), "%s/%c/%c/%c%c%c%c.bmp",
		Thumbnail_root(), gamecode[0], gamecode[1], gamecode[0],
		gamecode[1], gamecode[2], gamecode[3]);
	if(length <= 0 || (size_t)length >= sizeof(picpath))
		return 0;
	u16 width = Read_thumbnail_file(picpath, Thumbnail_width(), transparent);
	if(width || Thumbnail_width() == BOX_WIDTH)
		return width;

	length = snprintf(picpath, sizeof(picpath), "/IMGS/%c/%c/%c%c%c%c.bmp",
		gamecode[0], gamecode[1], gamecode[0], gamecode[1],
		gamecode[2], gamecode[3]);
	if(length <= 0 || (size_t)length >= sizeof(picpath))
		return 0;
	return Read_thumbnail_file(picpath, TITLE_WIDTH, NULL);
}

/* Nearest-neighbour scale for Start/carousel thumbnails. */
static int Air_RoundedVisible(int dx, int dy, int w, int h)
{
	/* DE corner cutouts: rows 0..4 / h-5..h-1 lose 5/3/2/1/1 columns. */
	int by = dy < h / 2 ? dy : h - 1 - dy;
	int inset = by == 0 ? 5 : by == 1 ? 3 : by == 2 ? 2 : by <= 4 ? 1 : 0;
	return dx >= inset && dx < w - inset;
}

static void Draw_BorderClear(int x, int y, int w, int h, u16 colour)
{
	if(x < 0) { w += x; x = 0; }
	if(y < 0) { h += y; y = 0; }
	if(x >= 240 || y >= 160 || w <= 0 || h <= 0)
		return;
	if(x + w > 240) w = 240 - x;
	if(y + h > 160) h = 160 - y;
	Clear(x, y, w, h, colour, 1);
}

static void Draw_ArtBorder(int x, int y, int w, int h, int selected, int rounded)
{
	u16 colour;
	if(!air_art_border)
		return;
	switch(air_art_border)
	{
		case 1: colour = selected ? gl_color_selectBG_sd : RGB(16, 16, 16); break;
		case 2: colour = RGB(0, 0, 0); break;
		case 3: colour = RGB(16, 16, 16); break;
		default: colour = RGB(31, 31, 31); break;
	}
	if(rounded)
	{
		Draw_BorderClear(x + 5, y - 1, w - 10, 1, colour);
		Draw_BorderClear(x + 5, y + h, w - 10, 1, colour);
		Draw_BorderClear(x - 1, y + 5, 1, h - 10, colour);
		Draw_BorderClear(x + w, y + 5, 1, h - 10, colour);
		Draw_BorderClear(x + 3, y, 2, 1, colour);
		Draw_BorderClear(x + 2, y + 1, 1, 1, colour);
		Draw_BorderClear(x + 1, y + 2, 1, 1, colour);
		Draw_BorderClear(x, y + 3, 1, 2, colour);
		Draw_BorderClear(x + w - 5, y, 2, 1, colour);
		Draw_BorderClear(x + w - 3, y + 1, 1, 1, colour);
		Draw_BorderClear(x + w - 2, y + 2, 1, 1, colour);
		Draw_BorderClear(x + w - 1, y + 3, 1, 2, colour);
		Draw_BorderClear(x + 3, y + h - 1, 2, 1, colour);
		Draw_BorderClear(x + 2, y + h - 2, 1, 1, colour);
		Draw_BorderClear(x + 1, y + h - 3, 1, 1, colour);
		Draw_BorderClear(x, y + h - 5, 1, 2, colour);
		Draw_BorderClear(x + w - 5, y + h - 1, 2, 1, colour);
		Draw_BorderClear(x + w - 3, y + h - 2, 1, 1, colour);
		Draw_BorderClear(x + w - 2, y + h - 3, 1, 1, colour);
		Draw_BorderClear(x + w - 1, y + h - 5, 1, 2, colour);
		return;
	}
	Draw_BorderClear(x - 1, y - 1, w + 2, 1, colour);
	Draw_BorderClear(x - 1, y + h, w + 2, 1, colour);
	Draw_BorderClear(x - 1, y - 1, 1, h + 2, colour);
	Draw_BorderClear(x + w, y - 1, 1, h + 2, colour);
}

static void Draw_ScaledThumb(int x, int y, int w, int h, const u16 *source,
	int src_w, int src_h, int transparent, int rounded)
{
	u16 *destination = VideoBuffer;
	for(int dy = 0; dy < h; dy++)
	{
		int source_y = dy * src_h / h;
		for(int dx = 0; dx < w; dx++)
		{
			if(rounded && !Air_RoundedVisible(dx, dy, w, h))
				continue;
			u16 pixel = source[source_y * src_w + dx * src_w / w];
			if(!transparent || (pixel && pixel != 0x8000))
				destination[(y + dy) * 240 + x + dx] = pixel;
		}
	}
}

/* Draw a scaled thumbnail inside the box at its native aspect ratio, */
/* centered, instead of squishing it to fill the box (DE ScaleThumbToBox). */
static void Draw_ScaledThumbFit(int x, int y, int w, int h, const u16 *source,
	int src_w, int src_h, int transparent, int rounded, int border_selected)
{
	int fit_w = w;
	int fit_h = h;
	int fit_x, fit_y;
	if(src_w <= 0 || src_h <= 0 || w <= 0 || h <= 0)
		return;
	if(src_w * h > w * src_h)
		fit_h = src_h * w / src_w;
	else
		fit_w = src_w * h / src_h;
	if(fit_w < 1)
		fit_w = 1;
	if(fit_h < 1)
		fit_h = 1;
	fit_x = x + (w - fit_w) / 2;
	fit_y = y + (h - fit_h) / 2;
	Draw_ScaledThumb(fit_x, fit_y,
		fit_w, fit_h, source, src_w, src_h, transparent, rounded);
	if(border_selected >= 0)
		Draw_ArtBorder(fit_x, fit_y, fit_w, fit_h, border_selected, rounded);
}

static u16 Load_FolderThumbnail(const char *name, int *transparent)
{
	/* DE CUSTOM folder art: <Thumbnail_root>/CUSTOM/<folder name>.bmp, */
	/* matched by complete folder name; opened directly, no manifest. */
	char picpath[128];
	if(!name || !name[0])
		return 0;
	snprintf(picpath, sizeof(picpath), "%s/CUSTOM/%s.bmp", Thumbnail_root(), name);
	return Read_thumbnail_file(picpath, Thumbnail_width(), transparent);
}

static void Draw_ScaledThumbFitClipped(int x, int y, int w, int h,
	const u16 *source, int src_w, int src_h, int transparent, int rounded,
	int clip_left, int clip_top, int clip_right, int clip_bottom);
static void Draw_NORCarouselSide(u32 index, int rx, int ry, int rw, int rh, int equal);
static void Draw_NORCarouselVerticalSide(u32 index, int rx, int ry, int rw, int rh, int equal);

static void Draw_Carousel_ScaledThumbnail(int x, int y, u16 width,
	int transparent)
{
	Draw_ScaledThumbFit(x, y, 60, 40,
		(const u16 *)(pReadCache + 0x10000 + THUMBNAIL_HEADER),
		width, THUMBNAIL_HEIGHT, transparent, air_rounded_corners != 0, 0);
}

/* DE Launcher_SplitTitle: at most three lines (20/20/24 chars), word
   wrap at spaces, ellipsis on the last line when truncated. */
static int Air_SplitCarouselTitle(const char *title, char lines[3][32])
{
	int title_len;
	int pos = 0;
	int line_count = 0;
	int i;

	memset(lines, 0, sizeof(char) * 3 * 32);
	title_len = strlen(title);
	while(pos < title_len && line_count < 3)
	{
		int remaining = title_len - pos;
		int max_take = (line_count < 2) ? 20 : 24;
		int take = (remaining > max_take) ? max_take : remaining;
		int split = pos + take;

		if(split < title_len)
		{
			for(i = split; i > pos + 8; i--)
			{
				if(title[i] == ' ')
				{
					split = i;
					break;
				}
			}
		}
		if(split <= pos)
			split = pos + take;
		strncpy(lines[line_count], title + pos, split - pos);
		lines[line_count][split - pos] = '\0';
		while(lines[line_count][0] == ' ')
			memmove(lines[line_count], lines[line_count] + 1, strlen(lines[line_count]));
		pos = split;
		while(title[pos] == ' ')
			pos++;
		line_count++;
	}
	if(pos < title_len && line_count > 0)
	{
		int last = line_count - 1;
		int len = strlen(lines[last]);
		if(len > 21)
			len = 21;
		while(len > 0 && lines[last][len - 1] == ' ')
			len--;
		lines[last][len] = '\0';
		strcat(lines[last], "...");
	}
	if(line_count == 0)
	{
		strcpy(lines[0], " ");
		line_count = 1;
	}
	return line_count;
}

static void Draw_CarouselTitleInBox(const char *text, int box_x, int box_y,
	int box_w, int box_h)
{
	char lines[3][32];
	int line_count = Air_SplitCarouselTitle(text, lines);
	int line_h = 12;
	int text_y = box_y + ((box_h - (line_count * line_h)) / 2);
	if(text_y < box_y + 2)
		text_y = box_y + 2;
	for(int i = 0; i < line_count; i++)
	{
		int text_x = box_x + ((box_w - (int)strlen(lines[i]) * 6) / 2);
		if(text_x < box_x + 4)
			text_x = box_x + 4;
		DrawHZText12(lines[i], 0, text_x, text_y + i * line_h, gl_color_text, 1);
	}
}


static int init_favourites(void);

static int Air_IsFavouriteFile(const char *filename)
{
	static char path[256];
	if(!filename || !init_favourites())
		return 0;
	if(snprintf(path, sizeof(path), "%s%s%s", currentpath, currentpath[1] ? "/" : "", filename) >= (int)sizeof(path))
		return 0;
	for(unsigned i = 0; i < air_favourite_total; i++)
		if(!strcmp(air_favourites[i], path))
			return 1;
	return 0;
}

static void Draw_FavouriteHeart(int x, int y)
{
	/* DE 7x6 favorite heart in the carousel title boxes. */
	u16 colour = RGB(31, 5, 10);
	Clear(x + 1, y + 0, 2, 1, colour, 1);
	Clear(x + 4, y + 0, 2, 1, colour, 1);
	Clear(x + 0, y + 1, 7, 1, colour, 1);
	Clear(x + 0, y + 2, 7, 1, colour, 1);
	Clear(x + 1, y + 3, 5, 1, colour, 1);
	Clear(x + 2, y + 4, 3, 1, colour, 1);
	Clear(x + 3, y + 5, 1, 1, colour, 1);
}

static void Draw_CarouselSide(u32 index, u32 total, int x)
{
	int rx = x, ry = 47, rw = 60, rh = 40, equal = 0;
	if(air_side_equal && air_animations)
	{
		u16 cw = Thumbnail_width();
		int cx = (240 - cw) / 2;
		equal = 1; rw = cw; rh = 80; ry = 27;
		rx = x == 0 ? cx - cw - 5 : cx + cw + 5;
	}
	if(!equal)
		ClearWithBG((u16 *)gImage_SD_HORZ, rx, ry, rw, rh, 1);
	if(index >= total)
		return;

	if(index < folder_total)
	{
		int transparent = 0;
		u16 width = Load_FolderThumbnail(pFolder[index].filename, &transparent);
		if(width)
		{
			if(equal)
				Draw_ScaledThumbFitClipped(rx, ry, rw, rh,
					(const u16 *)(pReadCache + 0x10000 + THUMBNAIL_HEADER),
					width, THUMBNAIL_HEIGHT, transparent, air_rounded_corners != 0, 0, 20, 240, 127);
			else
				Draw_Carousel_ScaledThumbnail(rx, ry, width, transparent);
		}
		else
		{
			int ix = rx + (rw - 16) / 2, iy = ry + (rh - 14) / 2;
			if(ix >= 0 && ix + 16 <= 240)
				DrawPic((u16 *)gImage_icon_folder, ix, iy, 16, 14, 1, 0, 1);
		}
		return;
	}

	u32 file_index = index - folder_total;
	TCHAR *filename = File_io_name(&pFilename_buffer[file_index]);
	int transparent = 0;
	u16 width = Load_Thumbnail(filename, Check_file_type(filename), &transparent);
	if(width)
	{
		if(equal)
			Draw_ScaledThumbFitClipped(rx, ry, rw, rh,
				(const u16 *)(pReadCache + 0x10000 + THUMBNAIL_HEADER),
				width, THUMBNAIL_HEIGHT, transparent, air_rounded_corners != 0, 0, 20, 240, 127);
		else
			Draw_Carousel_ScaledThumbnail(rx, ry, width, transparent);
	}
	else
	{
		u16 *icon = (u16 *)gImage_icon_other;
		icon = (u16*)Air_FileTypeIcon(filename, Check_file_type(filename));
		{
			int ix = rx + (rw - 16) / 2, iy = ry + (rh - 14) / 2;
			if(ix >= 0 && ix + 16 <= 240)
				DrawPic(icon, ix, iy, 16, 14, 1, gl_color_text, 1);
		}
	}
}

static void Draw_CarouselVerticalSideSD(u32 index, u32 total, int x, int y)
{
	int equal = air_side_equal && air_animations;
	int rx = equal ? 7 : x, ry = equal ? (y == 24 ? 0 : 124) : y;
	int rw = equal ? 84 : 48, rh = equal ? 56 : 32;
	if(index < total)
	{
		if(index < folder_total)
		{
			int transparent = 0;
			u16 width = Load_FolderThumbnail(pFolder[index].filename, &transparent);
			if(width)
			{
				if(equal)
					Draw_ScaledThumbFitClipped(rx + 3, ry + 3, rw - 6, rh - 6,
						(const u16 *)(pReadCache + 0x10000 + THUMBNAIL_HEADER),
						width, THUMBNAIL_HEIGHT, transparent, air_rounded_corners != 0, 0, 20, 97, 160);
				else
					Draw_ScaledThumbFit(x + 3, y + 3, 42, 26,
						(const u16 *)(pReadCache + 0x10000 + THUMBNAIL_HEADER),
						width, THUMBNAIL_HEIGHT, transparent, air_rounded_corners != 0, 0);
			}
			else
			{
				int ix = rx + (rw - 16) / 2, iy = ry + (rh - 14) / 2;
				if(iy >= 20)
					DrawPic((u16 *)gImage_icon_folder, ix, iy, 16, 14, 1, 0, 1);
			}
		}
		else
		{
			u32 file_index = index - folder_total;
			TCHAR *filename = File_io_name(&pFilename_buffer[file_index]);
			int transparent = 0;
			u16 width = Load_Thumbnail(filename, Check_file_type(filename), &transparent);
			if(width)
			{
				if(equal)
					Draw_ScaledThumbFitClipped(rx, ry, rw, rh,
						(const u16 *)(pReadCache + 0x10000 + THUMBNAIL_HEADER),
						width, THUMBNAIL_HEIGHT, transparent, air_rounded_corners != 0, 0, 20, 97, 160);
				else
					Draw_ScaledThumbFit(x, y, 48, 32,
						(const u16 *)(pReadCache + 0x10000 + THUMBNAIL_HEADER),
						width, THUMBNAIL_HEIGHT, transparent, air_rounded_corners != 0, 0);
			}
			else
			{
				u16 *icon = (u16 *)gImage_icon_other;
				icon = (u16*)Air_FileTypeIcon(filename, Check_file_type(filename));
				{
					int ix = rx + (rw - 16) / 2, iy = ry + (rh - 14) / 2;
					if(iy >= 20)
						DrawPic(icon, ix, iy, 16, 14, 1, gl_color_text, 1);
				}
			}
		}
	}
}

/* DE carousel motion compositor (adapted): four slots (prev, center, next,
   incoming) lerp with DE ease-out progress; Side size picks the slot rects. */
#define AIR_MOTION_PREV_OFFSET 0x0000
#define AIR_MOTION_NEWCENTRE_OFFSET 0x4B00
#define AIR_MOTION_INCOMING_OFFSET 0x15000
#define AIR_THUMB_PIXELS ((const u16 *)(pReadCache + 0x10000 + THUMBNAIL_HEADER))

static void Draw_ScaledThumbFitClipped(int x, int y, int w, int h,
	const u16 *source, int src_w, int src_h, int transparent, int rounded,
	int clip_left, int clip_top, int clip_right, int clip_bottom)
{
	int fit_w = w, fit_h = h, fit_x, fit_y;
	if(src_w <= 0 || src_h <= 0 || w <= 0 || h <= 0)
		return;
	if(src_w * h > w * src_h)
		fit_h = src_h * w / src_w;
	else
		fit_w = src_w * h / src_h;
	if(fit_w < 1) fit_w = 1;
	if(fit_h < 1) fit_h = 1;
	fit_x = x + (w - fit_w) / 2;
	fit_y = y + (h - fit_h) / 2;
	for(int dy = 0; dy < fit_h; dy++)
	{
		int screen_y = fit_y + dy;
		if(screen_y < clip_top || screen_y >= clip_bottom || screen_y < 0 || screen_y >= 160)
			continue;
		int source_y = dy * src_h / fit_h;
		for(int dx = 0; dx < fit_w; dx++)
		{
			int screen_x = fit_x + dx;
			if(screen_x < clip_left || screen_x >= clip_right || screen_x < 0 || screen_x >= 240)
				continue;
			if(rounded && !Air_RoundedVisible(dx, dy, fit_w, fit_h))
				continue;
			u16 pixel = source[source_y * src_w + dx * src_w / fit_w];
			if(!transparent || (pixel && pixel != 0x8000))
				((u16 *)VideoBuffer)[screen_y * 240 + screen_x] = pixel;
		}
	}
}

static void Carousel_MotionSlotRect(int slot, int vertical, u16 centre_w,
	int *x, int *y, int *w, int *h)
{
	if(vertical)
	{
		if(!slot) { *x = 7; *y = 62; *w = 84; *h = 56; }
		else if(air_side_equal)
		{
			*w = 84; *h = 56; *x = 7;
			*y = slot < 0 ? 0 : 124;
			if(slot < -1) *y -= 62;
			if(slot > 1) *y += 62;
		}
		else
		{
			*w = 48; *h = 32; *x = 25;
			*y = slot < 0 ? 24 : 124;
			if(slot < -1) *y -= 38;
			if(slot > 1) *y += 38;
		}
		return;
	}
	{
		int centre_x = (240 - centre_w) / 2;
		if(!slot) { *x = centre_x; *y = 27; *w = centre_w; *h = 80; }
		else if(air_side_equal)
		{
			*w = centre_w; *h = 80; *y = 27;
			*x = slot < 0 ? centre_x - centre_w - 5 : centre_x + centre_w + 5;
			if(slot < -1) *x -= centre_w + 5;
			if(slot > 1) *x += centre_w + 5;
		}
		else
		{
			*w = 60; *h = 40; *y = 47;
			*x = slot < 0 ? 0 : 180;
			if(slot < -1) *x -= 65;
			if(slot > 1) *x += 65;
		}
	}
}

static int Capture_SD_MotionThumb(u32 index, u32 total, u16 *dst,
	u16 *out_width, int *out_transparent)
{
	u16 width;
	if(index >= total)
		return 0;
	if(index < folder_total)
		width = Load_FolderThumbnail(pFolder[index].filename, out_transparent);
	else
	{
		TCHAR *filename = File_io_name(&pFilename_buffer[index - folder_total]);
		width = Load_Thumbnail(filename, Check_file_type(filename), out_transparent);
	}
	if(!width || width != Thumbnail_width())
		return 0;
	if(dst != (u16 *)AIR_THUMB_PIXELS)
		memcpy(dst, AIR_THUMB_PIXELS, width * THUMBNAIL_HEIGHT * sizeof(u16));
	*out_width = width;
	return 1;
}

static int Capture_NOR_MotionThumb(u32 index, u16 *dst,
	u16 *out_width, int *out_transparent)
{
	u16 width = Load_NOR_Thumbnail(index, out_transparent);
	if(!width || width != Thumbnail_width())
		return 0;
	if(dst != (u16 *)AIR_THUMB_PIXELS)
		memcpy(dst, AIR_THUMB_PIXELS, width * THUMBNAIL_HEIGHT * sizeof(u16));
	*out_width = width;
	return 1;
}

static void Animate_Carousel_Move(u32 page, u32 selected, u32 total,
	int vertical, u16 new_width, int new_transparent)
{
	static const u16 progress[] = {85, 158, 211, 243, 256};
	const u16 *images[4];
	u16 widths[4];
	int transparents[4];
	int from_slot[4];
	int move, frame;
	if(!carousel_cache_valid || !new_width || new_width != carousel_cache_width ||
	   carousel_cache_page != page || carousel_cache_mode != gl_show_Thumbnail)
		return;
	if(selected == carousel_cache_index + 1)
		move = 1;
	else if(carousel_cache_index == selected + 1)
		move = -1;
	else
		return;
	/* Preserve the incoming center (callers loaded it into the active
	   buffer) before the capture loads reuse that buffer. */
	memcpy(pReadCache + AIR_MOTION_NEWCENTRE_OFFSET, AIR_THUMB_PIXELS,
		new_width * THUMBNAIL_HEIGHT * sizeof(u16));
	memset(images, 0, sizeof(images));
	images[1] = (const u16 *)(pReadCache + AIR_CAROUSEL_CACHE_OFFSET);
	widths[1] = carousel_cache_width;
	transparents[1] = carousel_cache_transparent;
	from_slot[1] = 0;
	if(page == SD_list)
	{
		if(carousel_cache_index > 0)
		{
			int tr = 0; u16 w = 0;
			if(Capture_SD_MotionThumb(carousel_cache_index - 1, total,
				(u16 *)(pReadCache + AIR_MOTION_PREV_OFFSET), &w, &tr))
			{ images[0] = (const u16 *)(pReadCache + AIR_MOTION_PREV_OFFSET); widths[0] = w; transparents[0] = tr; }
		}
		{
			long incoming = (long)selected + move;
			int tr = 0; u16 w = 0;
			if(incoming >= 0 && Capture_SD_MotionThumb((u32)incoming, total,
				(u16 *)(pReadCache + AIR_MOTION_INCOMING_OFFSET), &w, &tr))
			{ images[3] = (const u16 *)(pReadCache + AIR_MOTION_INCOMING_OFFSET); widths[3] = w; transparents[3] = tr; }
		}
		/* Old next stays in the active buffer; load it last. */
		if(Capture_SD_MotionThumb(carousel_cache_index + 1, total,
			(u16 *)AIR_THUMB_PIXELS, &widths[2], &transparents[2]))
			images[2] = AIR_THUMB_PIXELS;
	}
	else
	{
		if(carousel_cache_index > 0)
		{
			int tr = 0; u16 w = 0;
			if(Capture_NOR_MotionThumb(carousel_cache_index - 1,
				(u16 *)(pReadCache + AIR_MOTION_PREV_OFFSET), &w, &tr))
			{ images[0] = (const u16 *)(pReadCache + AIR_MOTION_PREV_OFFSET); widths[0] = w; transparents[0] = tr; }
		}
		{
			long incoming = (long)selected + move;
			int tr = 0; u16 w = 0;
			if(incoming >= 0 && Capture_NOR_MotionThumb((u32)incoming,
				(u16 *)(pReadCache + AIR_MOTION_INCOMING_OFFSET), &w, &tr))
			{ images[3] = (const u16 *)(pReadCache + AIR_MOTION_INCOMING_OFFSET); widths[3] = w; transparents[3] = tr; }
		}
		/* Old next stays in the active buffer; load it last. */
		if(Capture_NOR_MotionThumb(carousel_cache_index + 1,
			(u16 *)AIR_THUMB_PIXELS, &widths[2], &transparents[2]))
			images[2] = AIR_THUMB_PIXELS;
	}
	from_slot[0] = -1; from_slot[2] = 1; from_slot[3] = move * 2;
	(void)new_transparent;
	for(frame = 0; frame < (int)(sizeof(progress) / sizeof(progress[0])); frame++)
	{
		int p = progress[frame];
		VBlankIntrWait();
		if(vertical)
			ClearWithBG((u16 *)gImage_SD_VERT, 0, 20, 97, 140, 1);
		else
			ClearWithBG((u16 *)gImage_SD_HORZ, 0, 20, 240, 107, 1);
		for(int order = 0; order < 4; order++)
		{
			int item = order;
			int focus = move > 0 ? 2 : 0;
			if(order == 3) item = focus;
			else if(item == focus) item = 3;
			if(!images[item])
				continue;
			int fx, fy, fw, fh, tx, ty, tw, th;
			Carousel_MotionSlotRect(from_slot[item], vertical, widths[1], &fx, &fy, &fw, &fh);
			Carousel_MotionSlotRect(from_slot[item] - move, vertical, widths[1], &tx, &ty, &tw, &th);
			int cx = (fx * (256 - p) + tx * p + 128) >> 8;
			int cy = (fy * (256 - p) + ty * p + 128) >> 8;
			int cw = (fw * (256 - p) + tw * p + 128) >> 8;
			int ch = (fh * (256 - p) + th * p + 128) >> 8;
			if(vertical)
				Draw_ScaledThumbFitClipped(cx, cy, cw, ch, images[item], widths[item], THUMBNAIL_HEIGHT,
					transparents[item], air_rounded_corners != 0, 0, 20, 97, 160);
			else
				Draw_ScaledThumbFitClipped(cx, cy, cw, ch, images[item], widths[item], THUMBNAIL_HEIGHT,
					transparents[item], air_rounded_corners != 0, 0, 20, 240, 127);
		}
		AIR_CAROUSEL_MOTION_OBSERVE();
	}
	/* Restore the incoming center for the caller's rest draw. */
	memcpy((u16 *)AIR_THUMB_PIXELS, pReadCache + AIR_MOTION_NEWCENTRE_OFFSET,
		new_width * THUMBNAIL_HEIGHT * sizeof(u16));
}

static void Draw_SD_CarouselVertical(u32 show_offset, u32 file_select,
	u16 preview_width, int center_transparent)
{
	char cleanbuf[128];
	u32 total = folder_total + game_total_SD;
	u32 selected = show_offset + file_select;
	int wrap = LauncherNavigationWrapAllowed(air_wrap, currentpath);
	u32 previous = LauncherNavigationNeighbour(selected, total, -1, wrap);
	u32 next = LauncherNavigationNeighbour(selected, total, 1, wrap);
	int file_index = LauncherNavigationFileIndex(selected, folder_total,
		game_total_SD);
	if(file_index >= 0 && air_animations && preview_width == Thumbnail_width())
		Animate_Carousel_Move(SD_list, selected, total, 1,
			preview_width, center_transparent);
	ClearWithBG((u16 *)gImage_SD_VERT, 0, 20, 240, 140, 1);
	if(file_index >= 0)
	{
		if(preview_width)
			Draw_ScaledThumbFit(7, 62, 84, 56,
				(const u16 *)(pReadCache + 0x10000 + THUMBNAIL_HEADER),
				preview_width, THUMBNAIL_HEIGHT, center_transparent, air_rounded_corners != 0, 1);
		else
			Draw_ScaledThumbFit(7, 62, 84, 56, (const u16 *)gImage_NOTFOUND,
				TITLE_WIDTH, THUMBNAIL_HEIGHT, 0, air_rounded_corners != 0, 1);
		Cache_Carousel_Thumbnail(SD_list, selected, preview_width, center_transparent);
		Draw_CarouselTitleInBox(Air_DisplayName(pFilename_buffer[file_index].filename, cleanbuf, sizeof(cleanbuf), 0), 93, 62, 141, 56);
		if(Air_IsFavouriteFile(File_io_name(&pFilename_buffer[file_index])))
			Draw_FavouriteHeart(97, 64);
	}
	else
	{
		int transparent = 0;
		u16 width = Load_FolderThumbnail(pFolder[selected].filename, &transparent);
		Clear_Carousel_Thumbnail_Cache();
		if(width)
			Draw_ScaledThumbFit(7, 62, 84, 56,
				(const u16 *)(pReadCache + 0x10000 + THUMBNAIL_HEADER),
				width, THUMBNAIL_HEIGHT, transparent, air_rounded_corners != 0, 1);
		else
			DrawPic((u16 *)gImage_icon_folder, 41, 83, 16, 14, 1, gl_color_text, 1);
		Draw_CarouselTitleInBox(pFolder[selected].filename, 93, 62, 141, 56);
	}
	Draw_CarouselVerticalSideSD(previous, total, 25, 24);
	Draw_CarouselVerticalSideSD(next, total, 25, 124);
	Show_game_num(selected + 1, SD_list);
}

static void Draw_NOR_CarouselVertical(u32 show_offset, u32 file_select)
{
	char cleanbuf[128];
	u32 selected = show_offset + file_select;
	int transparent = 0;
	u16 width;
	ClearWithBG((u16 *)gImage_SD_VERT, 0, 20, 240, 140, 1);
	if(!game_total_NOR || game_total_NOR > MAX_NOR || selected >= game_total_NOR)
	{
		Clear_Carousel_Thumbnail_Cache();
		Show_free_space();
		return;
	}
	int wrap = LauncherNavigationWrapAllowed(air_wrap, currentpath);
	u32 previous = LauncherNavigationNeighbour(selected, game_total_NOR, -1, wrap);
	u32 next = LauncherNavigationNeighbour(selected, game_total_NOR, 1, wrap);
	width = Load_NOR_Thumbnail(selected, &transparent);
	if(width == Thumbnail_width() && air_animations)
		Animate_Carousel_Move(NOR_list, selected, game_total_NOR, 1,
			width, transparent);
	if(width)
		Draw_ScaledThumbFit(7, 62, 84, 56,
			(const u16 *)(pReadCache + 0x10000 + THUMBNAIL_HEADER),
			width, THUMBNAIL_HEIGHT, transparent, air_rounded_corners != 0, 1);
	else
		DrawPic((u16 *)gImage_icon_nor, 41, 83, 16, 14, 1, gl_color_text, 1);
	Cache_Carousel_Thumbnail(NOR_list, selected, width, transparent);
	{
		int equal = air_side_equal && air_animations;
		int srw = equal ? 84 : 48, srh = equal ? 56 : 32;
		int prev_y = equal ? 0 : 24, next_y = 124;
		if(previous < game_total_NOR)
			Draw_NORCarouselVerticalSide(previous, equal ? 7 : 25, prev_y, srw, srh, equal);
		if(next < game_total_NOR)
			Draw_NORCarouselVerticalSide(next, equal ? 7 : 25, next_y, srw, srh, equal);
	}
	Draw_CarouselTitleInBox(Air_DisplayName(pNorFS[selected].filename, cleanbuf, sizeof(cleanbuf), 0), 93, 62, 141, 56);
	Show_free_space();
}

static void Draw_SD_Carousel(u32 show_offset, u32 file_select,
	u16 preview_width, int center_transparent)
{
	char cleanbuf[128];
	u32 total = folder_total + game_total_SD;
	u32 selected = show_offset + file_select;
	int wrap = LauncherNavigationWrapAllowed(air_wrap, currentpath);
	u32 previous = LauncherNavigationNeighbour(selected, total, -1, wrap);
	u32 next = LauncherNavigationNeighbour(selected, total, 1, wrap);
	int file_index = LauncherNavigationFileIndex(selected, folder_total,
		game_total_SD);
	u16 center_width = Thumbnail_width();
	int centre_x = (240 - center_width) / 2;

	if(file_index >= 0 && air_animations && preview_width == center_width)
		Animate_Carousel_Move(SD_list, selected, total, 0,
			preview_width, center_transparent);
	ClearWithBG((u16 *)gImage_SD_HORZ, 0, 20, 240, 140, 1);
	if(file_index >= 0)
	{
		if(preview_width && (air_art_border || air_rounded_corners))
			Draw_ScaledThumbFit(centre_x, 27, preview_width, THUMBNAIL_HEIGHT,
				(const u16 *)(pReadCache + 0x10000 + THUMBNAIL_HEADER),
				preview_width, THUMBNAIL_HEIGHT, center_transparent,
				air_rounded_corners != 0, 1);
		else if(preview_width)
			DrawPic((u16 *)(pReadCache + 0x10000 + THUMBNAIL_HEADER),
				centre_x, 27, preview_width, THUMBNAIL_HEIGHT,
				center_transparent, 0, 1);
		else
			DrawPic((u16 *)gImage_NOTFOUND, centre_x, 27,
				center_width, THUMBNAIL_HEIGHT, 0, 0, 1);
		Cache_Carousel_Thumbnail(SD_list, selected, preview_width,
			center_transparent);
		Draw_CarouselTitleInBox(Air_DisplayName(pFilename_buffer[file_index].filename, cleanbuf, sizeof(cleanbuf), 0), 39, 115, 162, 39);
		if(Air_IsFavouriteFile(File_io_name(&pFilename_buffer[file_index])))
			Draw_FavouriteHeart(45, 118);
	}
	else
	{
		int transparent = 0;
		u16 width = Load_FolderThumbnail(pFolder[selected].filename, &transparent);
		Clear_Carousel_Thumbnail_Cache();
		if(width && (air_art_border || air_rounded_corners))
			Draw_ScaledThumbFit(centre_x, 27, width, THUMBNAIL_HEIGHT,
				(const u16 *)(pReadCache + 0x10000 + THUMBNAIL_HEADER),
				width, THUMBNAIL_HEIGHT, transparent,
				air_rounded_corners != 0, 1);
		else if(width)
			DrawPic((u16 *)(pReadCache + 0x10000 + THUMBNAIL_HEADER),
				centre_x, 27, width, THUMBNAIL_HEIGHT, transparent, 0, 1);
		else
			DrawPic((u16 *)gImage_icon_folder, centre_x + (center_width - 16) / 2,
				60, 16, 14, 1, gl_color_text, 1);
		Draw_CarouselTitleInBox(pFolder[selected].filename, 39, 115, 162, 39);
	}
	Draw_CarouselSide(previous, total, 0);
	Draw_CarouselSide(next, total, 180);
	Show_game_num(selected + 1, SD_list);
}

static void Draw_NORCarouselSide(u32 index, int rx, int ry, int rw, int rh, int equal)
{
	int transparent = 0;
	u16 width;
	if(!equal)
		ClearWithBG((u16 *)gImage_SD_HORZ, rx, ry, rw, rh, 1);
	width = Load_NOR_Thumbnail(index, &transparent);
	if(width)
	{
		if(equal)
			Draw_ScaledThumbFitClipped(rx, ry, rw, rh,
				(const u16 *)(pReadCache + 0x10000 + THUMBNAIL_HEADER),
				width, THUMBNAIL_HEIGHT, transparent, air_rounded_corners != 0, 0, 20, 240, 127);
		else
			Draw_Carousel_ScaledThumbnail(rx, ry, width, transparent);
	}
	else
	{
		int ix = rx + (rw - 16) / 2, iy = ry + (rh - 14) / 2;
		if(ix >= 0 && ix + 16 <= 240)
			DrawPic((u16 *)gImage_icon_nor, ix, iy, 16, 14, 1, gl_color_text, 1);
	}
}

static void Draw_NORCarouselVerticalSide(u32 index, int rx, int ry, int rw, int rh, int equal)
{
	int transparent = 0;
	u16 width = Load_NOR_Thumbnail(index, &transparent);
	if(width)
	{
		if(equal)
			Draw_ScaledThumbFitClipped(rx, ry, rw, rh,
				(const u16 *)(pReadCache + 0x10000 + THUMBNAIL_HEADER),
				width, THUMBNAIL_HEIGHT, transparent, air_rounded_corners != 0, 0, 20, 97, 160);
		else
			Draw_ScaledThumbFit(rx, ry, rw, rh,
				(const u16 *)(pReadCache + 0x10000 + THUMBNAIL_HEADER),
				width, THUMBNAIL_HEIGHT, transparent, air_rounded_corners != 0, 0);
	}
	else
	{
		int ix = rx + (rw - 16) / 2, iy = ry + (rh - 14) / 2;
		if(iy >= 20)
			DrawPic((u16 *)gImage_icon_nor, ix, iy, 16, 14, 1, gl_color_text, 1);
	}
}

static void Draw_NOR_Carousel(u32 show_offset, u32 file_select)
{
	char cleanbuf[128];
	u32 selected = show_offset + file_select;
	u16 width;
	u16 center_width = Thumbnail_width();
	int transparent = 0;
	int centre_x = (240 - center_width) / 2;
	ClearWithBG((u16 *)gImage_SD_HORZ, 0, 20, 240, 140, 1);
	if(!game_total_NOR || game_total_NOR > MAX_NOR || selected >= game_total_NOR)
	{
		Clear_Carousel_Thumbnail_Cache();
		Show_free_space();
		return;
	}
	int wrap = LauncherNavigationWrapAllowed(air_wrap, currentpath);
	u32 previous = LauncherNavigationNeighbour(selected, game_total_NOR, -1, wrap);
	u32 next = LauncherNavigationNeighbour(selected, game_total_NOR, 1, wrap);

	width = Load_NOR_Thumbnail(selected, &transparent);
	if(width == center_width && air_animations)
		Animate_Carousel_Move(NOR_list, selected, game_total_NOR, 0,
			width, transparent);
	if(width && (air_art_border || air_rounded_corners))
		Draw_ScaledThumbFit(centre_x, 27, width, THUMBNAIL_HEIGHT,
			(const u16 *)(pReadCache + 0x10000 + THUMBNAIL_HEADER),
			width, THUMBNAIL_HEIGHT, transparent,
			air_rounded_corners != 0, 1);
	else if(width)
		DrawPic((u16 *)(pReadCache + 0x10000 + THUMBNAIL_HEADER),
			centre_x, 27, width, THUMBNAIL_HEIGHT, transparent, 0, 1);
	else
		DrawPic((u16 *)gImage_icon_nor,
			centre_x + (center_width - 16) / 2, 60, 16, 14,
			1, gl_color_text, 1);

	Draw_CarouselTitleInBox(Air_DisplayName(pNorFS[selected].filename, cleanbuf, sizeof(cleanbuf), 0), 39, 115, 162, 39);
	Cache_Carousel_Thumbnail(NOR_list, selected, width, transparent);
	{
		int equal = air_side_equal && air_animations;
		int srw = equal ? center_width : 60, srh = equal ? 80 : 40, sry = equal ? 27 : 47;
		int prev_x = equal ? centre_x - center_width - 5 : 0;
		int next_x = equal ? centre_x + center_width + 5 : 180;
		if(previous < game_total_NOR)
			Draw_NORCarouselSide(previous, prev_x, sry, srw, srh, equal);
		if(next < game_total_NOR)
			Draw_NORCarouselSide(next, next_x, sry, srw, srh, equal);
	}
	Show_free_space();
}
//---------------------------------------------------------------------------------
static void Draw_Topbar_PageTitle(const char *title)
{
	u8 time[3] = {0};
	char clockmsg[16];
	rtc_enable();
	rtc_gettime(time);
	rtc_disenable();
	Format_air_clock(clockmsg, sizeof(clockmsg),
		UNBCD(time[0] & 0x3f), UNBCD(time[1] & 0x7f), UNBCD(time[2] & 0x7f));
	DrawHZText12("DS Style", 0, 7, 4, 0x7fff, 1);
	DrawHZText12((char *)title, 0, (240 - (int)strlen(title) * 6) / 2, 4, 0x7fff, 1);
	DrawHZText12(clockmsg, 0, 232 - (int)strlen(clockmsg) * 6, 4, 0x7fff, 1);
}

#define AIR_RECENT_PATH "/SYSTEM/RECENT.TXT"
#define AIR_RECENT_TEMP "/SYSTEM/RECENT.TMP"
#define AIR_RECENT_BACKUP "/SYSTEM/RECENT.BAK"

static int Recent_missing(FRESULT result)
{
	return result == FR_NO_FILE || result == FR_NO_PATH;
}

static int init_recently_play(void)
{
	FIL file;
	char line[RECENT_PATH_MAX + 2]; // Allow a full path followed by CRLF.

	recent_total = 0;
	FRESULT result = f_open(&file, AIR_RECENT_PATH, FA_READ);
	if(Recent_missing(result))
		result = f_open(&file, AIR_RECENT_BACKUP, FA_READ);
	if(result != FR_OK)
		return Recent_missing(result);
	while(recent_total < MAX_RECENT && f_gets(line, sizeof(line), &file))
	{
		size_t length = strlen(line);
		if(length && line[length - 1] != '\n' && !f_eof(&file))
		{
			while(f_gets(line, sizeof(line), &file) && !strchr(line, '\n'))
				;
			continue;
		}
		while(length && (line[length - 1] == '\r' || line[length - 1] == '\n'))
			line[--length] = 0;
		if(length > 1 && length < RECENT_PATH_MAX && line[0] == '/')
			memcpy(p_recently_play[recent_total++], line, length + 1);
	}
	int read_ok = !f_error(&file);
	if(f_close(&file) != FR_OK || !read_ok)
	{
		recent_total = 0;
		return 0;
	}
	return 1;
}

static void Write_recent_snapshot(void)
{
	FRESULT result = f_mkdir("/SYSTEM");
	if(result != FR_OK && result != FR_EXIST)
		return;

	FIL file;
	if(f_open(&file, AIR_RECENT_TEMP, FA_WRITE | FA_CREATE_ALWAYS) != FR_OK)
		return;
	u32 i;
	for(i = 0; i < recent_total; i++)
	{
		if(f_puts(p_recently_play[i], &file) < 0 || f_putc('\n', &file) != 1)
			break;
	}
	if(f_close(&file) != FR_OK || i != recent_total)
		return;

	// Only move the original after the complete replacement is closed.
	result = f_stat(AIR_RECENT_PATH, NULL);
	int existed = result == FR_OK;
	if(!existed && !Recent_missing(result))
		return;
	if(existed)
	{
		result = f_unlink(AIR_RECENT_BACKUP);
		if(result != FR_OK && !Recent_missing(result))
			return;
		if(f_rename(AIR_RECENT_PATH, AIR_RECENT_BACKUP) != FR_OK)
			return;
	}
	if(f_rename(AIR_RECENT_TEMP, AIR_RECENT_PATH) == FR_OK)
		f_unlink(AIR_RECENT_BACKUP);
	else if(existed)
		f_rename(AIR_RECENT_BACKUP, AIR_RECENT_PATH);
}

static void Make_recently_play_file(TCHAR* path, TCHAR* gamefilename)
{
	char fullname[RECENT_PATH_MAX];
	u32 i, j;
	int len;

	if(!path || !gamefilename) return;
	if(path[0]=='/' && path[1]==0)
		len = snprintf(fullname, sizeof(fullname), "/%s", gamefilename);
	else
		len = snprintf(fullname, sizeof(fullname), "%s/%s", path, gamefilename);
	if(len <= 0 || (u32)len >= sizeof(fullname)) return;

	if(!init_recently_play())
		return;
	/* remove existing duplicate */
	for(i=0;i<recent_total;i++) {
		if(strcasecmp(p_recently_play[i], fullname)==0) {
			for(j=i; j+1<recent_total; j++)
				strcpy(p_recently_play[j], p_recently_play[j+1]);
			recent_total--;
			break;
		}
	}
	if(recent_total < MAX_RECENT) recent_total++;
	for(i=recent_total-1; i>0; i--)
		strcpy(p_recently_play[i], p_recently_play[i-1]);
	strncpy(p_recently_play[0], fullname, RECENT_PATH_MAX-1);
	p_recently_play[0][RECENT_PATH_MAX-1]=0;

	Write_recent_snapshot();
}

#define AIR_FAVOURITE_PATH "/SYSTEM/FAVOURITE.TXT"
#define AIR_FAVOURITE_TEMP "/SYSTEM/FAVOURITE.TMP"
#define AIR_FAVOURITE_BACKUP "/SYSTEM/FAVOURITE.BAK"

static int init_favourites(void)
{
	FIL file;
	char line[AIR_FAVOURITE_PATH_MAX + 2];
	FRESULT result;

	air_favourite_total = 0;
	memset(air_favourites, 0, sizeof(air_favourites));
	result = f_open(&file, AIR_FAVOURITE_PATH, FA_READ);
	if(Recent_missing(result))
		result = f_open(&file, AIR_FAVOURITE_BACKUP, FA_READ);
	if(Recent_missing(result))
		return 1;
	if(result != FR_OK)
		return 0;

	while(air_favourite_total < AIR_MAX_FAVOURITES &&
		f_gets(line, sizeof(line), &file))
	{
		size_t length = strlen(line);
		if(length && line[length - 1] != '\n' && !f_eof(&file))
		{
			while(f_gets(line, sizeof(line), &file) && !strchr(line, '\n'))
				;
			continue;
		}
		while(length && (line[length - 1] == '\r' || line[length - 1] == '\n'))
			line[--length] = 0;
		if(length < 2 || length >= AIR_FAVOURITE_PATH_MAX || line[0] != '/' ||
			strchr(line, '\r') || strchr(line, '\n'))
			continue;
		u32 duplicate = 0;
		for(u32 i = 0; i < air_favourite_total; i++)
			if(!strcasecmp(air_favourites[i], line))
				duplicate = 1;
		if(!duplicate)
			memcpy(air_favourites[air_favourite_total++], line, length + 1);
	}

	int read_ok = !f_error(&file);
	if(f_close(&file) != FR_OK || !read_ok)
	{
		air_favourite_total = 0;
		memset(air_favourites, 0, sizeof(air_favourites));
		return 0;
	}
	return 1;
}

static int Write_favourites(void)
{
	FRESULT result = f_mkdir("/SYSTEM");
	if(result != FR_OK && result != FR_EXIST)
		return 0;

	FIL file;
	if(f_open(&file, AIR_FAVOURITE_TEMP, FA_WRITE | FA_CREATE_ALWAYS) != FR_OK)
		return 0;
	u32 i;
	for(i = 0; i < air_favourite_total; i++)
	{
		if(f_puts(air_favourites[i], &file) < 0 ||
			f_putc('\n', &file) != 1)
			break;
	}
	if(f_close(&file) != FR_OK || i != air_favourite_total)
		return 0;

	result = f_stat(AIR_FAVOURITE_PATH, NULL);
	int existed = result == FR_OK;
	if(!existed && !Recent_missing(result))
		return 0;
	if(existed)
	{
		result = f_unlink(AIR_FAVOURITE_BACKUP);
		if(result != FR_OK && !Recent_missing(result))
			return 0;
		if(f_rename(AIR_FAVOURITE_PATH, AIR_FAVOURITE_BACKUP) != FR_OK)
			return 0;
	}
	if(f_rename(AIR_FAVOURITE_TEMP, AIR_FAVOURITE_PATH) == FR_OK)
	{
		f_unlink(AIR_FAVOURITE_BACKUP);
		return 1;
	}
	if(existed)
		f_rename(AIR_FAVOURITE_BACKUP, AIR_FAVOURITE_PATH);
	return 0;
}

static int Toggle_favourite(const char *path)
{
	if(!init_favourites())
		return AIR_FAVOURITE_INVALID;
	int result = AirFavouriteToggle(air_favourites, &air_favourite_total, path);
	if(result == AIR_FAVOURITE_ADDED || result == AIR_FAVOURITE_REMOVED)
	{
		if(!Write_favourites())
		{
			init_favourites();
			return AIR_FAVOURITE_INVALID;
		}
	}
	return result;
}

static u32 show_path_list(char *title,
	char paths[AIR_MAX_FAVOURITES][AIR_FAVOURITE_PATH_MAX],
	u32 *total, u32 allow_remove)
{
	u32 select = 0;
	u32 re_show = 1;
	u32 i;
	char msg[128];

	if(!total || !*total) {
		DrawPic((u16*)gImage_RECENTLY, 0, 0, 240, 160, 0, 0, 1);
		if(air_accent)
			Recolor_TopBarRect((u16*)gImage_RECENTLY, 0, 0, 240, 19, 1);
		Draw_Topbar_PageTitle(title);
		DrawHZText12(allow_remove ? "No favorites yet" : "No recent games",
			0,(240 - (int)strlen(allow_remove ? "No favorites yet" : "No recent games") * 6) / 2,74,gl_color_text,1);
		while(1) {
			VBlankIntrWait();
			scanKeys();
			{
				u16 keysup = keysUp();
				if(keysup & KEY_L) return 0xBB01;
				if(keysup & KEY_R) return 0xBB02;
			}
			if(keysDown() & (KEY_B|KEY_A)) return 0xBB;
		}
	}

	setRepeat(15,1);
	while(1) {
		VBlankIntrWait();
		if(re_show) {
			DrawPic((u16*)gImage_RECENTLY, 0, 0, 240, 160, 0, 0, 1);
			if(air_accent)
				Recolor_TopBarRect((u16*)gImage_RECENTLY, 0, 0, 240, 19, 1);
			Draw_Topbar_PageTitle(title);
			for(i=0;i<*total && i<AIR_MAX_FAVOURITES;i++) {
				u16 color = (i==select)?0x7FFF:gl_color_text;
				u32 y = 20 + i*14;
				if(i==select) Clear(0,y,240,13,gl_color_selectBG_sd,1);
				strncpy(msg, paths[i], sizeof(msg)-1);
				msg[sizeof(msg)-1]=0;
				DrawHZText12(msg, 32, 1, y, color, 1);
			}
			re_show = 0;
		}
		scanKeys();
		u16 keysrepeat = keysDownRepeat();
		u16 keysdown = keysDown();
		{
			u16 keysup = keysUp();
			if(keysup & KEY_L) return 0xBB01;
			if(keysup & KEY_R) return 0xBB02;
		}
		if(keysrepeat & KEY_DOWN) { if(select+1<*total){select++; re_show=1;} }
		else if(keysrepeat & KEY_UP) { if(select>0){select--; re_show=1;} }
		else if(keysdown & KEY_B) return 0xBB;
		else if(keysdown & KEY_A) return select;
		else if(allow_remove && (keysdown & KEY_START))
		{
			char selected_path[AIR_FAVOURITE_PATH_MAX];
			memcpy(selected_path, paths[select], sizeof(selected_path));
			int result = Toggle_favourite(selected_path);
			if(result == AIR_FAVOURITE_REMOVED)
			{
				if(!*total)
					return 0xBB;
				if(select >= *total && select)
					select--;
				re_show = 1;
			}
			else
			{
				DrawHZText12("Unable to update favorites",0,12,148,
					gl_color_text,1);
			}
		}
	}
}

void SD_list_L_START(u32 show_offset,u32 file_select,u32 folder_total)
{
	//u32 res;	
	Draw_MenuPanel();//show menu pic		
	Show_MENU_btn();

	DrawHZText12(gl_LSTART_help,0,60,56,gl_color_text,1);//use sure?gl_LSTART_help
	{
		const char *delname = pFilename_buffer[show_offset+file_select-folder_total].filename;
		DrawHZText12((char *)delname,20,60,70,0x7fff,1);
		if(strlen(delname) > 20)
			DrawHZText12((char *)delname+20,20,60,82,0x7fff,1);
	}
	DrawHZText12(gl_formatnor_info,5,60,96,gl_color_text,1);//use sure?
	while(1){
		VBlankIntrWait();
		scanKeys();
		u16 keysdown  = keysDown();
		if (keysdown & KEY_A) {
			TCHAR *pdelfilename;			
			pdelfilename = File_io_name(&pFilename_buffer[show_offset+file_select-folder_total]);	
			if(f_unlink(pdelfilename) != FR_OK)
				DrawHZText12("Delete failed",0,66,118-15,RGB(31,00,00),1);
			break;
		}
		else if(keysdown & KEY_B){
			break;
		}
	}	
}
//---------------------------------------------------------------------------------
//---------------------------------------------------------------------------------
void Show_error_num(u8 error_num)
{
	char msg[50];

	Restore_TopBarRect((u16*)gImage_SD,90, 2, 90, 13, 1);
	switch(error_num)
	{
		case 0x0:
			sprintf(msg,"%s",gl_error_0);
			break;
		case 0x1:
			sprintf(msg,"%s",gl_error_1);
			break;
		case 0x2:
			sprintf(msg,"%s",gl_error_2);
			break;
		case 0x3:
			sprintf(msg,"%s",gl_error_3);
			break;
		case 0x4:
			sprintf(msg,"%s",gl_error_4);
			break;
		case 0x5:
			sprintf(msg,"%s",gl_error_5);
			break;
		case 0x6:
			sprintf(msg,"%s",gl_error_6?gl_error_6:"RTS error");
			break;
		default:
			sprintf(msg,"%s","error?");
			break;				
	}

	DrawHZText12(msg,0,90,2, RGB(31,00,00),1);
	wait_btn();
}
//---------------------------------------------------------------------------------
u32 Get_savefilesize(BYTE saveMODE)
{
	u32 savefilesize;
	switch(saveMODE)
	{
		case 0x00:savefilesize=0x0;break;//no save
		case 0x11:savefilesize=0x8000;break;//SRAM_TYPE 32k
		case 0x21:savefilesize=0x200;break;//EEPROM_TYPE 512
		case 0x22:savefilesize=0x2000;break;//EEPROM_TYPE 8k	
		case 0x23:savefilesize=0x2000;break;//EEPROM_TYPE v125 v126 must use 8k
		case 0x32:savefilesize=0x10000;break;//FLASH_TYPE 64k
		case 0x33:savefilesize=0x10000;break;//FLASH512_TYPE 64k	
		case 0x31:savefilesize=0x20000;break;//FLASH1M_TYPE 128k
		case 0xee:savefilesize=0x10000;break;//EMU 64k	
		default:	savefilesize=0x10000;break;//UNKNOW,FF  for homebrew SRAM_TYPE	//2018-4-23 some emu homebrew need 64kByte	
	}
	return 	savefilesize;
}
//---------------------------------------------------------------------------------
u8 Process_savefile(u32 is_EMU,TCHAR *pfilename,u32 gamefilesize,BYTE saveMODE)
{
	/* The built-in image viewer (type 8) keeps no save state: skip the
	   .esv creation/SRAM load and the save-back prompt entirely. */
	if(is_EMU == 8 || is_EMU == 11)
		return 0;
	u32 res;
	u32 savefilesize=0;	
	TCHAR savfilename[100];
	u32 strlen8;
	
	res=f_chdir(SAVER_FOLDER);	
	if(res != FR_OK){
		return 2;
	}
	
	memcpy(savfilename,pfilename,100);
	savfilename[99] = 0;
	strlen8 = strlen(savfilename);
	if(strlen8 < 4) return 2;		
	if(is_EMU == 2 && strlen8 > 98)
	{
		strlen8 = 98;
		savfilename[strlen8] = 0;
	}
	if(is_EMU){
		if(is_EMU ==2){//gb
			(savfilename)[strlen8-2] = 'e';
			(savfilename)[strlen8-1] = 's';
			(savfilename)[strlen8-0] = 'v';		
			(savfilename)[strlen8+1] = 0;	
		}		
		else{
			(savfilename)[strlen8-3] = 'e';
			(savfilename)[strlen8-2] = 's';
			(savfilename)[strlen8-1] = 'v';
		}	
		
		
	}
	else{//gba		
		(savfilename)[strlen8-3] = 's';
		(savfilename)[strlen8-2] = 'a';
		(savfilename)[strlen8-1] = 'v';
	}
	//#ifdef DEBUG
	//#endif
		
	res = f_open(&gfile,savfilename, FA_OPEN_EXISTING);	
		
	if(res == FR_OK)//have a old save file
	{
		savefilesize = f_size(&gfile);		
		f_close(&gfile);				
	}					
	else //make a new one
	{	
		ShowbootProgress(gl_make_sav);					
		savefilesize = Get_savefilesize(saveMODE);	
		
		res = SavefileWrite(savfilename, savefilesize);
		if(res == 0){
			u8 error_num = 5;
			return error_num;
		}
	}
	if(savefilesize)
	{			
		Bank_Switching(0);
		res = Loadsavefile(savfilename);
		if(res == 0)
			return 1; /* save never reached cart SRAM: do not boot */
		
		memset(SAV_info_buffer,0x00,sizeof(SAV_info_buffer));
		SAV_info_buffer[0] = 0x11;
		SAV_info_buffer[1] = savefilesize>>9;
		//memcpy(&SAV_info_buffer[2],savfilename,100);
		strcpy((char*)&SAV_info_buffer[2],savfilename);
		Save_sav_info(SAV_info_buffer,0x200);								
	}					

	if(is_EMU) saveMODE = 0x10;
	
	
	
	FAT_table_buffer[0x1F0/4] = gamefilesize;//size
	FAT_table_buffer[0x1F4/4] = DMA_COPY_MODE;  //rom copy to psram
	FAT_table_buffer[0x1F8/4] = (&EZcardFs)->csize;//0x40;  //secort of cluster
	FAT_table_buffer[0x1FC/4] = (saveMODE<<24) | savefilesize;  //save mode and save file size
	return 0;
}
//---------------------------------------------------------------------------------
void Check_save_flag(void)
{
	//check save
	u16 readd;
	u32 savefilesize;
	readd = Read_sav_info(0);
	savefilesize = Read_sav_info(1)<<9;
	if(readd==0x11)
	{
			//u32 res;     
			register u32 loopwrite ;
			DrawPic((u16*)gImage_NOR, 0, 0, 240, 160, 0, 0, 1);
			Invalidate_air_clock();
			for(loopwrite=0;loopwrite<0x200/2;loopwrite++)
			{
				((u16*)SAV_info_buffer)[loopwrite] = Read_sav_info(loopwrite+2);
			}				
			Draw_MenuPanel();//show menu pic		
			

			DrawHZText12(gl_save_sav,0,60,28,gl_color_text,1);//use sure?gl_LSTART_help
			DrawHZText12((TCHAR *)SAV_info_buffer,   20,60,40,0x7fff,1);//file name
			DrawHZText12((TCHAR *)SAV_info_buffer+20,20,60,52,0x7fff,1);//file name
			DrawHZText12((TCHAR *)SAV_info_buffer+40,20,60,64,0x7fff,1);//file name
			//DrawHZText12(gl_formatnor_info,5,60,90,gl_color_text,1);//use sure?
			
			int saved = 0, discard = 0, warn = 0;
			if(gl_auto_save_sel){
					DrawHZText12(gl_save_ing,0,60,88,gl_color_text,1);//use sure?gl_LSTART_help
					f_mkdir(SAVER_FOLDER);//"/SAVER"
					f_chdir(SAVER_FOLDER); 
					saved = Save_savefile((TCHAR *)SAV_info_buffer,savefilesize) == 1;
					if(!saved)
						DrawHZText12("Save failed",0,60,100,gl_color_text,1);
			}
			else{
				Show_MENU_btn();
				while(1){
					VBlankIntrWait();
					scanKeys();
					u16 keysdown  = keysDown();
					if (keysdown & KEY_A) {
						DrawHZText12(gl_save_ing,0,60,88,gl_color_text,1);//use sure?gl_LSTART_help
						f_mkdir(SAVER_FOLDER);
						f_chdir(SAVER_FOLDER);
						saved = Save_savefile((TCHAR *)SAV_info_buffer,savefilesize) == 1;
						if(saved)
							break;
						DrawHZText12("Save failed",0,60,100,gl_color_text,1);
					}
					else if(warn && (keysdown & KEY_START)){
						discard = 1;
						break;
					}
					else if(keysdown & KEY_B){
						if(!warn)
						{
							warn = 1;
							DrawHZText12("Press START to discard",0,60,100,gl_color_text,1);
						}
						else
						{
							warn = 0;
							Draw_MenuPanel();
							DrawHZText12(gl_save_sav,0,60,28,gl_color_text,1);
							DrawHZText12((TCHAR *)SAV_info_buffer,   20,60,40,0x7fff,1);
							DrawHZText12((TCHAR *)SAV_info_buffer+20,20,60,52,0x7fff,1);
							DrawHZText12((TCHAR *)SAV_info_buffer+40,20,60,64,0x7fff,1);
						}
					}
				}
			}
			/* Only clear the pending-save flag once the save is safely on
			   the SD card (or the player explicitly discards it with B). */
			if(saved || discard)
			{
				memset(SAV_info_buffer,0x00,sizeof(SAV_info_buffer));//clean flag
				Save_sav_info(SAV_info_buffer,0x200);
			}

	}
}
//---------------------------------------------------------------------------------
void Set_saveMODE(BYTE saveMODE)
{
	u32 address;
	for(address=0;address < address_max;address++)
	{
		SET_info_buffer[address] = Read_SET_info(address);
	}
	
	SET_info_buffer[address_saveMODE] = saveMODE;


	
	//save to nor 
	Save_SET_info(SET_info_buffer,0x200);
}
//---------------------------------------------------------------------------------
//---------------------------------------------------------------------------------
//---------------------------------------------------------------------------------
enum { START_THEME = 6, START_COLOUR, START_FAVOURITE, START_CANCEL };

static unsigned start_panel_favourite_index;

static const char *Start_Panel_Path(void)
{
	if(start_panel_favourites)
	{
		if(init_favourites() && air_favourite_total)
		{
			if(start_panel_favourite_index >= air_favourite_total)
				start_panel_favourite_index = air_favourite_total - 1;
			return air_favourites[start_panel_favourite_index];
		}
		return 0;
	}
	if(init_recently_play() && recent_total)
		return p_recently_play[0];
	return 0;
}

static void Draw_StartLastPlayed(void)
{
	static char cache_path[RECENT_PATH_MAX];
	static u16 cache_width;
	static int cache_transparent;
	static u16 cache_mode = 0xFFFF;
	static unsigned cache_generation;
	const char *path = 0;
	const char *name = 0;
	char cleanbuf[128];
	u16 mode = Thumbnail_width();
	u16 width = 0;
	int transparent = 0;
	path = Start_Panel_Path();
	if(path)
	{
		name = strrchr(path, '/');
		name = name ? name + 1 : path;
	}
	if(path && !strcmp(cache_path, path) && cache_mode == mode && cache_generation == thumb_load_generation)
	{
		width = cache_width;
		transparent = cache_transparent;
	}
	else if(path)
	{
		char dirbuf[RECENT_PATH_MAX];
		char saved[MAX_path_len];
		const char *slash = strrchr(path, '/');
		unsigned dirlen = slash ? (unsigned)(slash - path) : 0;
		if(dirlen >= sizeof(dirbuf))
			dirlen = sizeof(dirbuf) - 1;
		memcpy(dirbuf, path, dirlen);
		dirbuf[dirlen] = '\0';
		if(!dirlen)
			strcpy(dirbuf, "/");
		strcpy(saved, currentpath);
		if(f_chdir(dirbuf) == FR_OK)
		{
			width = Load_Thumbnail((TCHAR *)name, Check_file_type(name), &transparent);
			strcpy(currentpath, dirbuf);
		}
		if(f_chdir(saved) == FR_OK)
			strcpy(currentpath, saved);
		else
			strcpy(currentpath, saved);
		strncpy(cache_path, path, sizeof(cache_path) - 1);
		cache_path[sizeof(cache_path) - 1] = '\0';
		cache_width = width;
		cache_transparent = transparent;
		cache_mode = mode;
		cache_generation = thumb_load_generation;
	}
	if(width)
		Draw_ScaledThumbFit(30, 48, 56, 37,
			(const u16 *)(pReadCache + 0x10000 + THUMBNAIL_HEADER),
			width, THUMBNAIL_HEIGHT, transparent, air_rounded_corners == 1, -1);
	else
		Draw_ScaledThumbFit(30, 48, 56, 37,
			(const u16 *)gImage_NOTFOUND, TITLE_WIDTH, THUMBNAIL_HEIGHT, 0, air_rounded_corners == 1, -1);
	{
		const char *text = name ? Air_DisplayName(name, cleanbuf, sizeof(cleanbuf), 0) : (start_panel_favourites ? "No favorites" : "No recent game");
		char lines[3][48];
		int line_count = 0;
		int pos = 0;
		while(text[pos] && line_count < 3)
		{
			int width_px = 0;
			int start = pos;
			int last_space = -1;
			while(text[pos] && width_px + ((unsigned char)text[pos] < 0x80 ? 6 : 12) <= 114)
			{
				if(text[pos] == ' ')
					last_space = pos;
				width_px += (unsigned char)text[pos] < 0x80 ? 6 : 12;
				pos++;
			}
			int end = pos;
			if(text[pos] && last_space > start)
			{
				end = last_space;
				pos = last_space + 1;
			}
			int len = end - start;
			if(len > 47)
				len = 47;
			memcpy(lines[line_count], text + start, len);
			lines[line_count][len] = '\0';
			line_count++;
		}
		if(text[pos] && line_count == 3)
		{
			char *line = lines[2];
			int len = (int)strlen(line);
			while(len > 0)
			{
				int width_px = 0;
				for(const unsigned char *p = (const unsigned char *)line; *p; p++)
					width_px += *p < 0x80 ? 6 : 12;
				if(width_px + 18 <= 114)
					break;
				line[--len] = '\0';
			}
			strcat(line, "...");
		}
		{
			int first_y = line_count == 3 ? 49 : line_count == 2 ? 55 : 60;
			for(int i = 0; i < line_count; i++)
			{
				int width_px = 0;
				for(const unsigned char *p = (const unsigned char *)lines[i]; *p; p++)
					width_px += *p < 0x80 ? 6 : 12;
				DrawHZText12(lines[i], 0, 150 - width_px / 2,
					first_y + i * 11, gl_color_text, 1);
			}
		}
	}
}

static u16 TopBar_RowColour(int y)
{
	if(y >= 18)
		return 0;
	u16 base = air_accent ? gl_color_selectBG_sd : RGB(10, 14, 17);
	int r = base & 31;
	int g = (base >> 5) & 31;
	int b = (base >> 10) & 31;
	/* Smooth row bands lightened toward white at the top (the DE strip */
	/* shape), with no per-pixel dither dots. */
	int lift = 17 - y;
	int rr = r + 2 + (31 - r) * lift / 68;
	int gg = g + 2 + (31 - g) * lift / 68;
	int bb = b + 2 + (31 - b) * lift / 68;
	return RGB(rr > 31 ? 31 : rr, gg > 31 ? 31 : gg, bb > 31 ? 31 : bb);
}

static void Draw_TopBarGradient(int direct)
{
	for(int y = 0; y < 19; y++)
		Clear(0, y, 240, 1, TopBar_RowColour(y), direct);
}

/* Recolour the baked browser strip to the selected accent while keeping its
   baked glyph pixels (the SD logo). Only used for non-default accents, so the
   default appearance stays byte-identical. */
static void Recolor_TopBarRect(const u16 *bg, int x, int y, int w, int h, int direct)
{
	u16 *dst = direct ? (u16 *)VideoBuffer : (u16 *)Vcache;
	for(int row = y; row < y + h && row < 19; row++)
	{
		u16 colour = TopBar_RowColour(row);
		for(int col = x; col < x + w && col < 240; col++)
		{
			int index = row * 240 + col;
			dst[index] = bg[index] == 0x7fff ? 0x7fff : colour;
		}
	}
}

static void Restore_TopBarRect(const u16 *bg, int x, int y, int w, int h, int direct)
{
	if(air_accent)
		Recolor_TopBarRect(bg, x, y, w, h, direct);
	else
		ClearWithBG((u16 *)bg, x, y, w, h, direct);
}


static void Draw_Info_Page(void)
{
	static const struct { const char *text; u8 y; } rows[] = {
		{"DSSMM 8.5.0", 70},
		{"EZ-FLASH AIR", 96},
		{"For more info visit:", 122},
		{"github.com/voluptuary/dssmm", 136},
	};

	ClearWithBG((u16 *)gImage_SD, 0, 19, 240, 141, 1);
	Draw_TopBarGradient(1);
	Draw_Topbar_PageTitle("Info");
	u16 edge = air_dark ? RGB(15, 15, 15) : 0;
	for(unsigned inset = 0; inset <= 2; inset += 2)
	{
		Clear(5 + inset, 20 + inset, 230 - 2 * inset, 1, edge, 1);
		Clear(5 + inset, 154 - inset, 230 - 2 * inset, 1, edge, 1);
		Clear(5 + inset, 21 + inset, 1, 133 - 2 * inset, edge, 1);
		Clear(234 - inset, 21 + inset, 1, 133 - 2 * inset, edge, 1);
	}
	/* The package reserves the unused stock English-manual slot for Info. */
	const u32 *logo = gImage_English_manual;
	if(logo[0] == 0x314c5a45) /* EZL1 */
	{
		const u16 *palette = (const u16 *)(logo + 1);
		const u8 *pixels = (const u8 *)(palette + 256) + (air_dark ? 128 * 24 : 0);
		const u16 outline = air_dark ? 0x7fff : 0x0000;
		volatile u16 *screen = (volatile u16 *)VideoBuffer;
		for(unsigned x = 55; x <= 184; ++x)
		{
			screen[33 * 240 + x] = outline;
			screen[58 * 240 + x] = outline;
		}
		for(unsigned y = 34; y < 58; ++y)
		{
			screen[y * 240 + 55] = outline;
			screen[y * 240 + 184] = outline;
		}
		for(unsigned y = 34; y < 58; ++y)
		{
			volatile u16 *dst = screen + y * 240 + 56;
			for(unsigned x = 0; x < 128; ++x)
				dst[x] = palette[*pixels++];
		}
	}
	for(unsigned i = 0; i < sizeof(rows) / sizeof(rows[0]); ++i)
	{
		const char *text = rows[i].text;
		DrawHZText12(text, 0, (240 - 6 * strlen(text)) / 2, rows[i].y, gl_color_text, 1);
	}
}

static const char *const help_controls_lines[] =
{
		"A: Accept / Enter",
		"B: Cancel / Back",
		"D-pad / L / R: Navigation",
		"Start (browser): Open the",
		"  Start screen.",
		"Select (browser): Cycle the",
		"  view mode.",
		"L + Start (SD): Delete file",
		"Start screen: Left/Right cycle",
		"  favorite entries.",
		"Help: R opens Recents,",
		"  Select opens Favorites.",
		"L + R + Start: Reset hotkey",
		"L + R + Select: Cheat toggle",
};

static const char *const help_operation_lines[] =
{
		"Interface",
		"- Date & time sets the clock",
		"  shown in the top bar.",
		"- Clock format chooses a",
		"  12-hour or 24-hour time.",
		"- Language changes menu text.",
		"- Theme chooses Light or Dark.",
		"  Auto uses Dark from 8 pm to",
		"  8 am, then returns to Light.",
		"",
		"Interface",
		"- Color changes accents.",
		"- View mode chooses List, List",
		"  + Art, Horizontal or Vertical.",
		"- Wrap list loops browsing",
		"  between first and last games.",
		"  On, Not SYSTEM excludes it.",
		"",
		"Interface",
		"- Boot to chooses Start screen,",
		"  SD, NOR, Recents or Favorites",
		"  at startup.",
		"- Start screen turns the opening",
		"  screen on or off.",
		"- Start source chooses Recents",
		"  or Favorites for the Start",
		"  panel.",
		"",
		"Start screen",
		"- The panel shows the last",
		"  played or a favorite game.",
		"- Left and right cycle",
		"  favorite entries when the",
		"  source is Favorites.",
		"",
		"Games",
		"- Auto save controls save",
		"  prompts when launching.",
		"- Addons chooses Reset and",
		"  Cheat behavior in games.",
		"",
		"Artwork display",
		"- Art position changes with",
		"  the selected View mode.",
		"  Only relevant options show.",
		"- Art border draws an outline",
		"  around selected artwork.",
		"- Rounded corners softens",
		"  artwork corners.",
		"",
		"Artwork display",
		"- Animations toggles carousel",
		"  sliding and selector motion.",
		"- List folders keeps non-game",
		"  folders visible in lists.",
		"- Clean list shortens browser",
		"  names in the list.",
		"",
		"System files",
		"- Open SYSTEM in Settings to",
		"  browse system files and saves.",
		"- Press B to go up a folder.",
		"  From SYSTEM, B returns to",
		"  Settings.",
		"- L + Start on a file deletes",
		"  it after confirming.",
		"",
		"Hardware",
		"- Mode B chooses Rumble or Link",
		"  behavior with the rear switch.",
		"- In-game RTC supports clocks",
		"  in compatible games.",
		"",
};

static const char *const help_artwork_lines[] =
{
		"Artwork folders",
		"IMGS holds wide artwork.",
		"IMGS2 holds square artwork.",
		"SYSTEM/IMGS/CUSTOM and",
		"SYSTEM/IMGS2/CUSTOM hold",
		"folder artwork by name.",
		"",
		"Custom artwork",
		"For ROMs, use the exact file",
		"name under IMGS/ROMS or",
		"IMGS2/ROMS, ending in .bmp.",
		"Folder CUSTOM art matches",
		"the complete folder name.",
		"",
		"Use the Thumbnail Scraper",
		"to build artwork packs on PC.",
};

static const char *const help_about_lines[] =
{
		"DS Style Merkin's Mix",
		"(EZ-FLASH AIR port)",
		"",
		"A Nintendo DS inspired menu",
		"for the EZ-FLASH AIR card.",
		"",
		"Created by FrankieT19.",
		"Free and open source.",
		"Credit requested when shared.",
		"",
		"Credits",
		"Original kernel source by",
		"EZ-FLASH.",
		"DS Style by FrankieT19.",
		"Contributions by Merkin.",
		"AIR port by DSSMM contributors.",
		"PogoShell plugin support",
		"inherited from stock AIR.",
};

static void Draw_Settings_Panes(int category, int page, int focus_options,
	const char *const *labels, const char *const *values, u32 count, u32 selected);
static u16 Wrap_setting(u16 value, u16 count, int direction);

/* Short square-wave UI beeps (channel 1, hardware envelope decay). */
static void Air_PlaySfx(u16 freq_hz)
{
	u16 period;
	static int sfx_ready;
	if(!air_sounds || !freq_hz)
		return;
	if(!sfx_ready)
	{
		REG_SOUNDCNT_X = 0x80;
		REG_SOUNDCNT_L = 0x1177;
		REG_SOUNDCNT_H = 0x1177;
		sfx_ready = 1;
	}
	period = 131072 / freq_hz;
	if(period > 2048)
		period = 2048;
	REG_SOUND1CNT_L = (2 << 8);
	REG_SOUND1CNT_H = 0x0F00 | (1 << 11);
	REG_SOUND1CNT_X = (u16)((2048 - period) | (1 << 11) | (1 << 12));
}

#define AIR_SFX_MOVE() Air_PlaySfx(880)
#define AIR_SFX_ACCEPT() Air_PlaySfx(1175)
#define AIR_SFX_BACK() Air_PlaySfx(587)
#define AIR_SFX_MENU() Air_PlaySfx(990)

static int Help_Line_Should_Center(const char *line)
{
	static const char *const headings[] = {
		"Interface", "Artwork display", "System files", "Start screen",
		"Games", "Hardware", "Artwork folders", "Custom artwork", "Credits"};
	if(!line || !line[0])
		return 0;
	if(!strncmp(line, "DS Style ", 9))
		return 1;
	for(unsigned i = 0; i < sizeof(headings) / sizeof(headings[0]); i++)
		if(!strcmp(line, headings[i]))
			return 1;
	return 0;
}

static void Draw_Help_Text_Page(const char *title, const char *const *text_lines, u32 line_count, u32 page)
{
	const u32 lines_per_page = 9;
	u32 start = page * lines_per_page;
	u32 y = 24;
	char pagemsg[24];
	ClearWithBG((u16 *)gImage_SD, 0, 19, 240, 141, 1);
	Draw_TopBarGradient(1);
	DrawHZText12("DS Style", 0, 7, 4, 0x7fff, 1);
	DrawHZText12((char *)title, 0, (240 - (int)strlen(title) * 6) / 2, 4, 0x7fff, 1);
	snprintf(pagemsg, sizeof(pagemsg), "%lu/%lu", (unsigned long)(page + 1),
		(unsigned long)((line_count + lines_per_page - 1) / lines_per_page));
	DrawHZText12(pagemsg, 0, 232 - (int)strlen(pagemsg) * 6, 4, 0x7fff, 1);
	for(u32 i = 0; i < lines_per_page && start + i < line_count; i++)
	{
		const char *line = text_lines[start + i];
		int x = 14;
		if(!strcmp(title, "Controls"))
		{
			const char *colon = line[0] == ' ' ? 0 : strchr(line, ':');
			if(colon && colon[1] == ' ')
			{
				char keybuf[32];
				int keylen = (int)(colon - line) + 1;
				if(keylen > 31)
					keylen = 31;
				memcpy(keybuf, line, keylen);
				keybuf[keylen] = '\0';
				DrawHZText12(keybuf, 0, 14, y, gl_color_selected, 1);
				DrawHZText12((char *)colon + 2, 0, 118, y, gl_color_text, 1);
				y += 14;
				continue;
			}
			if(line[0] == ' ')
			{
				while(*line == ' ')
					line++;
				DrawHZText12((char *)line, 0, 118, y, gl_color_text, 1);
				y += 14;
				continue;
			}
		}
		if(Help_Line_Should_Center(line))
		{
			int w = (int)strlen(line) * 6;
			x = (240 - w) / 2;
			if(x < 0)
				x = 0;
		}
		DrawHZText12((char *)line, 0, x, y, gl_color_text, 1);
		y += 14;
	}
}

static void Show_Help_Text_Pages(const char *title, const char *const *text_lines, u32 line_count)
{
	u32 page_count = (line_count + 8) / 9;
	u32 page = 0;
	if(!page_count)
		page_count = 1;
	for(;;)
	{
		Draw_Help_Text_Page(title, text_lines, line_count, page);
		for(;;)
		{
			VBlankIntrWait();
			scanKeys();
			u16 keys = keysDown();
			if(keys & KEY_B)
			{ AIR_SFX_BACK(); return; }
			if((keys & (KEY_A | KEY_RIGHT)) && page + 1 < page_count)
			{
				AIR_SFX_MOVE(); page++;
				break;
			}
			if((keys & (KEY_L | KEY_LEFT)) && page > 0)
			{
				AIR_SFX_MOVE(); page--;
				break;
			}
		}
	}
}

static void Show_Info_Page(void)
{
	Draw_Info_Page();
	do
	{
		VBlankIntrWait();
		scanKeys();
	} while(!(keysDown() & KEY_B));
	AIR_SFX_BACK();
}

enum { AIR_SETTINGS_INFO = 4, AIR_SETTINGS_HELP, AIR_SETTINGS_TOTAL };

static int Show_Help_System(void)
{
	static const char *const topic_labels[] = {"Controls", "Using DS Style", "Artwork", "About"};
	static const char *const topic_values[] = {">", ">", ">", ">"};
	const u32 topic_count = sizeof(topic_labels) / sizeof(topic_labels[0]);
	u32 selected = 0;
	int dirty = 1;
	for(;;)
	{
		VBlankIntrWait();
		if(dirty)
		{
			Draw_Settings_Panes(AIR_SETTINGS_HELP, 0, 1, topic_labels, topic_values, topic_count, selected);
			dirty = 0;
		}
		scanKeys();
		u16 keys = keysDown();
		/* R/Select exits fire on release (stock help semantics) so the held */
		/* press cannot tab-switch the Recents/Favorites list it opens. */
		if(keysUp() & KEY_R)
			return 1;
		if(keys & (KEY_B | KEY_L))
			return 0;
		if(keys & KEY_SELECT)
			return 2;
		if(keys & KEY_DOWN)
		{
			AIR_SFX_MOVE(); selected = Wrap_setting(selected, topic_count, 1);
			dirty = 1;
		}
		else if(keys & KEY_UP)
		{
			AIR_SFX_MOVE(); selected = Wrap_setting(selected, topic_count, -1);
			dirty = 1;
		}
		else if(keys & (KEY_A | KEY_RIGHT))
		{
			AIR_SFX_ACCEPT();
			switch(selected)
			{
				case 0: Show_Help_Text_Pages("Controls", help_controls_lines, sizeof(help_controls_lines) / sizeof(help_controls_lines[0])); break;
				case 1: Show_Help_Text_Pages("Using DS Style", help_operation_lines, sizeof(help_operation_lines) / sizeof(help_operation_lines[0])); break;
				case 2: Show_Help_Text_Pages("Artwork", help_artwork_lines, sizeof(help_artwork_lines) / sizeof(help_artwork_lines[0])); break;
				default: Show_Help_Text_Pages("About", help_about_lines, sizeof(help_about_lines) / sizeof(help_about_lines[0])); break;
			}
			dirty = 1;
		}
	}
}

static void Draw_StartTileFill(int x, int y, int w, int h)
{
	/* Banded grey gradient with transition-row dither matching DE blank */
	/* START.bmp panels: bands 31/30/28/26/24, white last interior row. */
	static const u8 bands[] = {31, 30, 28, 26, 24};
	int interior = h - 2;
	for(int row = 1; row < h - 1; row++)
	{
		int frac = interior > 1 ? (row - 1) * 100 / (interior - 1) : 0;
		int band = frac < 11 ? 0 : frac < 25 ? 1 : frac < 43 ? 2 : frac < 64 ? 3 : 4;
		u8 shade = row >= interior ? 31 : bands[band];
		if(air_dark) shade = AirAppearance_DarkShade(shade);
		Clear(x + 1, y + row, w - 2, 1, RGB(shade, shade, shade), 1);
		if(row < interior && band < 4)
		{
			int next_start = band == 0 ? 11 : band == 1 ? 25 : band == 2 ? 43 : 64;
			if(frac >= next_start - 6)
				for(int col = 1 + ((x + y + row) & 1); col < w - 1; col += 2)
				{
					u8 dot = bands[band + 1]; if(air_dark) dot = AirAppearance_DarkShade(dot);
					Clear(x + col, y + row, 1, 1, RGB(dot, dot, dot), 1);
				}
		}
	}
}

static void Draw_StartBox(int x, int y, int w, int h, const char *label, int selected)
{
	(void)selected; /* selection corners are drawn by Draw_StartCorners */
	Draw_StartTileFill(x, y, w, h);
	Clear(x, y, w, 1, 0, 1);
	Clear(x, y + h - 1, w, 1, 0, 1);
	Clear(x, y, 1, h, 0, 1);
	Clear(x + w - 1, y, 1, h, 0, 1);
	if(label && label[0])
	{
		int tw = (int)strlen(label) * 6;
		DrawHZText12((char *)label, 0, x + (w - tw) / 2, y + (h - 12) / 2, gl_color_text, 1);
	}
}

static void Draw_StartCornerAt(int cx, int cy, int sx, int sy, int arm, int thickness, u16 colour)
{
	int hx = (sx < 0) ? (cx - arm + 1) : cx;
	int hy = (sy < 0) ? (cy - thickness + 1) : cy;
	int vx = (sx < 0) ? (cx - thickness + 1) : cx;
	int vy = (sy < 0) ? (cy - arm + 1) : cy;
	/* Pale tint of the selected accent, as in DE Launcher_DrawStartCornerAt. */
	u16 highlight = (u16)((31 - ((31 - (colour & 31)) >> 2)) |
		((31 - ((31 - ((colour >> 5) & 31)) >> 2)) << 5) |
		((31 - ((31 - ((colour >> 10) & 31)) >> 2)) << 10));
	Clear(hx - 1, hy - 1, arm + 2, thickness + 2, highlight, 1);
	Clear(vx - 1, vy - 1, thickness + 2, arm + 2, highlight, 1);
	Clear(hx, hy, arm, thickness, colour, 1);
	Clear(vx, vy, thickness, arm, colour, 1);
}

static void Start_CornerPositions(u32 item, int cx[4], int cy[4], int *arm, int *thickness)
{
	/* DE start boxes; item 3 uses the adjusted settings-icon marker box. */
	static const int boxes[4][4] = {
		{25, 43, 190, 47}, {25, 92, 95, 45}, {120, 92, 95, 45}, {109, 142, 23, 16}};
	int x = boxes[item][0], y = boxes[item][1], w = boxes[item][2], h = boxes[item][3];
	*arm = item == 3 ? 6 : 9;
	*thickness = item == 3 ? 2 : 3;
	cx[0] = x; cx[1] = x + w - 1; cx[2] = x; cx[3] = x + w - 1;
	cy[0] = y; cy[1] = y; cy[2] = y + h - 1; cy[3] = y + h - 1;
	if(item != 3)
	{
		/* Per-item corner nudges matching DE Launcher_GetStartCornerPos. */
		for(int c = 0; c < 4; c++)
		{
			if(item == 0 && c >= 2)
				cy[c]--;
			if(item == 1 && c < 2)
				cy[c]--;
			if(item == 1 && (c == 1 || c == 3))
				cx[c]--;
			if(item == 2 && c < 2)
				cy[c]--;
			if(item == 2 && (c == 0 || c == 2))
				cx[c]++;
			if(c == 1 || c == 3)
				cx[c]++;
			if(c == 2 || c == 3)
				cy[c]++;
		}
	}
}

static void Draw_StartCornersAt(const int cx[4], const int cy[4], int arm, int thickness)
{
	static const int sx[4] = {1, -1, 1, -1};
	static const int sy[4] = {1, 1, -1, -1};
	for(int c = 0; c < 4; c++)
		Draw_StartCornerAt(cx[c], cy[c], sx[c], sy[c], arm, thickness, gl_color_selectBG_sd);
}

static void Draw_StartCorners(u32 item)
{
	int cx[4], cy[4], arm, thickness;
	Start_CornerPositions(item, cx, cy, &arm, &thickness);
	Draw_StartCornersAt(cx, cy, arm, thickness);
}

/* DE start-selection motion: corners glide between boxes over ten */
/* refreshes with the same progress table and rounding. */
static void Draw_StartCornersBetween(u32 from, u32 to, int step)
{
	int fx[4], fy[4], tx[4], ty[4], cx[4], cy[4];
	int from_arm, to_arm, from_thickness, to_thickness;
	Start_CornerPositions(from, fx, fy, &from_arm, &from_thickness);
	Start_CornerPositions(to, tx, ty, &to_arm, &to_thickness);
	for(int c = 0; c < 4; c++)
	{
		cx[c] = fx[c] + (((tx[c] - fx[c]) * step + 128) >> 8);
		cy[c] = fy[c] + (((ty[c] - fy[c]) * step + 128) >> 8);
	}
	Draw_StartCornersAt(cx, cy,
		from_arm + (((to_arm - from_arm) * step + 128) >> 8),
		from_thickness + (((to_thickness - from_thickness) * step + 128) >> 8));
}

/* DE blank START settings button, drawn procedurally instead of stored: */
/* grey side edges, white face, dark top/left and black right/bottom */
/* borders, plus motif, center window, and bottom shading. */
static void Draw_StartSettingsButton(void)
{
	Clear(111, 145, 18, 11, RGB(air_dark ? AirAppearance_DarkShade(24) : 24, air_dark ? AirAppearance_DarkShade(24) : 24, air_dark ? AirAppearance_DarkShade(24) : 24), 1);
	Clear(111, 155, 18, 1, RGB(air_dark ? AirAppearance_DarkShade(20) : 20, air_dark ? AirAppearance_DarkShade(20) : 20, air_dark ? AirAppearance_DarkShade(20) : 20), 1);
	Clear(111, 145, 1, 9, RGB(air_dark ? AirAppearance_DarkShade(26) : 26, air_dark ? AirAppearance_DarkShade(26) : 26, air_dark ? AirAppearance_DarkShade(26) : 26), 1);
	Clear(128, 145, 1, 9, RGB(air_dark ? AirAppearance_DarkShade(26) : 26, air_dark ? AirAppearance_DarkShade(26) : 26, air_dark ? AirAppearance_DarkShade(26) : 26), 1);
	Clear(112, 145, 1, 9, RGB(air_dark ? AirAppearance_DarkShade(31) : 31, air_dark ? AirAppearance_DarkShade(31) : 31, air_dark ? AirAppearance_DarkShade(31) : 31), 1);
	Clear(114, 146, 14, 7, RGB(air_dark ? AirAppearance_DarkShade(31) : 31, air_dark ? AirAppearance_DarkShade(31) : 31, air_dark ? AirAppearance_DarkShade(31) : 31), 1);
	Clear(113, 145, 15, 1, RGB(air_dark ? AirAppearance_DarkShade(9) : 9, air_dark ? AirAppearance_DarkShade(9) : 9, air_dark ? AirAppearance_DarkShade(9) : 9), 1);
	Clear(113, 145, 1, 9, RGB(air_dark ? AirAppearance_DarkShade(9) : 9, air_dark ? AirAppearance_DarkShade(9) : 9, air_dark ? AirAppearance_DarkShade(9) : 9), 1);
	Clear(127, 145, 1, 9, RGB(air_dark ? AirAppearance_DarkShade(0) : 0, air_dark ? AirAppearance_DarkShade(0) : 0, air_dark ? AirAppearance_DarkShade(0) : 0), 1);
	Clear(114, 153, 14, 1, RGB(air_dark ? AirAppearance_DarkShade(0) : 0, air_dark ? AirAppearance_DarkShade(0) : 0, air_dark ? AirAppearance_DarkShade(0) : 0), 1);
	Clear(114, 152, 13, 1, RGB(air_dark ? AirAppearance_DarkShade(28) : 28, air_dark ? AirAppearance_DarkShade(28) : 28, air_dark ? AirAppearance_DarkShade(28) : 28), 1);
	Clear(115, 147, 3, 5, RGB(air_dark ? AirAppearance_DarkShade(28) : 28, air_dark ? AirAppearance_DarkShade(28) : 28, air_dark ? AirAppearance_DarkShade(28) : 28), 1);
	Clear(115, 148, 1, 3, RGB(air_dark ? AirAppearance_DarkShade(15) : 15, air_dark ? AirAppearance_DarkShade(15) : 15, air_dark ? AirAppearance_DarkShade(15) : 15), 1);
	Clear(116, 149, 2, 1, RGB(air_dark ? AirAppearance_DarkShade(15) : 15, air_dark ? AirAppearance_DarkShade(15) : 15, air_dark ? AirAppearance_DarkShade(15) : 15), 1);
	Clear(118, 147, 5, 1, RGB(air_dark ? AirAppearance_DarkShade(9) : 9, air_dark ? AirAppearance_DarkShade(9) : 9, air_dark ? AirAppearance_DarkShade(9) : 9), 1);
	Clear(118, 147, 1, 4, RGB(air_dark ? AirAppearance_DarkShade(9) : 9, air_dark ? AirAppearance_DarkShade(9) : 9, air_dark ? AirAppearance_DarkShade(9) : 9), 1);
	Clear(119, 148, 4, 3, RGB(air_dark ? AirAppearance_DarkShade(15) : 15, air_dark ? AirAppearance_DarkShade(15) : 15, air_dark ? AirAppearance_DarkShade(15) : 15), 1);
	Clear(124, 147, 3, 5, RGB(air_dark ? AirAppearance_DarkShade(28) : 28, air_dark ? AirAppearance_DarkShade(28) : 28, air_dark ? AirAppearance_DarkShade(28) : 28), 1);
	Clear(126, 148, 1, 1, RGB(air_dark ? AirAppearance_DarkShade(15) : 15, air_dark ? AirAppearance_DarkShade(15) : 15, air_dark ? AirAppearance_DarkShade(15) : 15), 1);
	Clear(124, 149, 1, 1, RGB(air_dark ? AirAppearance_DarkShade(15) : 15, air_dark ? AirAppearance_DarkShade(15) : 15, air_dark ? AirAppearance_DarkShade(15) : 15), 1);
}


/* DE Start artwork: the 8bpp index bitmap decompresses into the free lower
   half of the file cache (the last-played thumbnail uses +0x10000). */
#define START_ART_BUFFER (pReadCache)

static void Materialize_Start_Art(void)
{
	const u8 *src = (const u8 *)start_art_lz + 4;
	u8 *dst = START_ART_BUFFER;
	u32 out = 0;
	while(out < START_ART_PIXELS)
	{
		u8 flags = *src++;
		for(int bit = 7; bit >= 0 && out < START_ART_PIXELS; bit--)
		{
			if(flags & (1 << bit))
			{
				u16 token = (src[0] << 8) | src[1];
				src += 2;
				int distance = (token & 0xFFF) + 1;
				int length = (token >> 12) + 3;
				for(int k = 0; k < length && out < START_ART_PIXELS; k++, out++)
					dst[out] = dst[out - distance];
			}
			else
				dst[out++] = *src++;
		}
	}
}

static void Draw_Start_Art(void)
{
	u16 palette[START_ART_PALETTE_COUNT];
	for(int i = 0; i < START_ART_PALETTE_COUNT; i++)
		palette[i] = AirAppearance_Pixel(start_art_palette[i], 0);
	u16 *screen = (u16 *)VideoBuffer;
	for(int i = 0; i < START_ART_PIXELS; i++)
		screen[i] = palette[START_ART_BUFFER[i]];
}

static u32 Show_Start_window(u32 *selection)
{
	u32 selected = *selection;
	if(selected > 3)
		selected = 1;
	int anim_from = -1;
	u32 anim_step = 0;
	static const u16 anim_progress[] = {69, 125, 169, 203, 226, 241, 250, 254, 255, 256};
	Materialize_Start_Art();
	for(;;)
	{
		VBlankIntrWait();
		Draw_Start_Art();
		Draw_TopBarGradient(1);
		{
			u8 time[3] = {0};
			char clockmsg[16];
			rtc_enable();
			rtc_gettime(time);
			rtc_disenable();
			Format_air_clock(clockmsg, sizeof(clockmsg),
				UNBCD(time[0] & 0x3f), UNBCD(time[1] & 0x7f), UNBCD(time[2] & 0x7f));
			DrawHZText12("DS Style", 0, 7, 4, 0x7fff, 1);
			DrawHZText12(clockmsg, 0, 232 - (int)strlen(clockmsg) * 6, 4, 0x7fff, 1);
		}
		Draw_StartLastPlayed();
		Draw_StartBox(25, 92, 94, 45, "SD Card", selected == 1);
		Draw_StartBox(122, 92, 93, 45, "NOR Flash", selected == 2);
		Draw_StartSettingsButton();
		if(anim_from >= 0)
		{
			Draw_StartCornersBetween((u32)anim_from, selected, anim_progress[anim_step]);
			if(++anim_step >= 10)
			{
				anim_from = -1;
				Draw_StartCorners(selected);
			}
		}
		else
			Draw_StartCorners(selected);

		if(anim_from >= 0)
			continue;
		for(;;)
		{
			VBlankIntrWait();
			scanKeys();
			u16 keys = keysDown();
			if(keys & KEY_B) { AIR_SFX_BACK(); return START_CANCEL; }
			if(keys & KEY_SELECT)
			{
				if(selected == 0)
				{
					AIR_SFX_MENU();
					start_panel_favourites = !start_panel_favourites;
					start_panel_favourite_index = 0;
					break;
				}
				return START_FAVOURITE;
			}
			if(keys & (KEY_A | KEY_START)) { AIR_SFX_ACCEPT(); *selection = selected; return selected; }
			if(keys & KEY_DOWN)
			{
				if(selected == 0) { AIR_SFX_MOVE(); if(air_animations) { anim_from = 0; anim_step = 0; } selected = 1; }
				else if(selected == 1 || selected == 2) { AIR_SFX_MOVE(); if(air_animations) { anim_from = (int)selected; anim_step = 0; } selected = 3; }
				break;
			}
			if(keys & KEY_UP)
			{
				if(selected == 3) { AIR_SFX_MOVE(); if(air_animations) { anim_from = 3; anim_step = 0; } selected = 1; }
				else if(selected == 1 || selected == 2) { AIR_SFX_MOVE(); if(air_animations) { anim_from = (int)selected; anim_step = 0; } selected = 0; }
				break;
			}
			if(keys & (KEY_RIGHT | KEY_R))
			{
				if(selected == 0)
				{
					if(start_panel_favourites && air_favourite_total > 1)
					{
						start_panel_favourite_index++;
						if(start_panel_favourite_index >= air_favourite_total)
							start_panel_favourite_index = 0;
					}
				}
				else if(selected == 1) { AIR_SFX_MOVE(); if(air_animations) { anim_from = 1; anim_step = 0; } selected = 2; }
				break;
			}
			if(keys & (KEY_LEFT | KEY_L))
			{
				if(selected == 0)
				{
					if(start_panel_favourites && air_favourite_total > 1)
					{
						if(!start_panel_favourite_index)
							start_panel_favourite_index = air_favourite_total - 1;
						else
							start_panel_favourite_index--;
					}
				}
				else if(selected == 2) { AIR_SFX_MOVE(); if(air_animations) { anim_from = 2; anim_step = 0; } selected = 1; }
				break;
			}
		}
	}
}

//---------------------------------------------------------------------------------
static const char *const settings_categories[AIR_SETTINGS_TOTAL] = {"Interface", "Games", "Hardware", "System", "Info", "Help"};
static u32 settings_category_sel;
static u32 settings_option_sel[6];

/* Filled-triangle scroll arrows (SuperFW parity): bitmap glyphs
   instead of the ^/v text characters. Plots into Vcache like the
   surrounding settings text (flushed to VideoBuffer at draw end). */
static void Air_DrawScrollArrow(u32 x, u32 y, u32 down)
{
    static const u16 arrow_up[7] = {0x010,0x038,0x07C,0x0FE,0x1FF,0x1FF,0x1FF};
    static const u16 arrow_down[7] = {0x1FF,0x1FF,0x1FF,0x0FE,0x07C,0x038,0x010};
    const u16 *glyph = down ? arrow_down : arrow_up;
    u32 row, col;
    for(row = 0; row < 7; row++)
        for(col = 0; col < 9; col++)
            if(glyph[row] & (1u << (8 - col)))
                ((u16 *)Vcache)[(y + row) * 240 + x + col] = gl_color_text;
}

static void Draw_Settings_Panes(int category, int page, int focus_options,
	const char *const *labels, const char *const *values, u32 count, u32 selected)
{
	const char *title = page == 1 ? "View options" : page == 2 ? "Addons" : page == 3 ? "Date & time" : settings_categories[category];
	DrawPic(gImage_SET, 0, 0, 240, 160, 0, 0, 0);
	Draw_TopBarGradient(0);
	DrawHZText12("DS Style", 0, 7, 4, 0x7fff, 0);
	DrawHZText12((char *)title, 0, (240 - (int)strlen(title) * 6) / 2, 4, 0x7fff, 0);
	{
		u8 time[3] = {0};
		char clockmsg[16];
		rtc_enable();
		rtc_gettime(time);
		rtc_disenable();
		Format_air_clock(clockmsg, sizeof(clockmsg),
			UNBCD(time[0] & 0x3f), UNBCD(time[1] & 0x7f), UNBCD(time[2] & 0x7f));
		DrawHZText12(clockmsg, 0, 232 - (int)strlen(clockmsg) * 6, 4, 0x7fff, 0);
	}
	if(!focus_options)
	{
		for(int i = 0; i < AIR_SETTINGS_TOTAL; i++)
		{
			u32 y = 24 + i * 14;
			if(i == category)
			{
				Clear(16, y - 1, 96, 13, gl_color_selectBG_sd, 0);
				DrawHZText12((char *)settings_categories[i], 0, 23, y, 0x7fff, 0);
			}
			else
				DrawHZText12((char *)settings_categories[i], 0, 23, y, gl_color_text, 0);
		}
		{
			u32 top = count > 9 ? (selected > 4 ? selected - 4 : 0) : 0;
			if(count > 9 && top > count - 9)
				top = count - 9;
			for(u32 row = top; row < count && row < top + 9; row++)
				DrawHZText12((char *)labels[row], 0, 119, 24 + (row - top) * 14, gl_color_text, 0);
			if(top > 0)
				Air_DrawScrollArrow(228, 27, 0);
			if(top + 9 < count)
				Air_DrawScrollArrow(228, 140, 1);
		}
	}
	else
	{
		u32 top = count > 9 ? (selected > 4 ? selected - 4 : 0) : 0;
		if(count > 9 && top > count - 9)
			top = count - 9;
		for(u32 row = top; row < count && row < top + 9; row++)
		{
			u32 y = 24 + (row - top) * 14;
			int sel = row == selected;
			DrawHZText12((char *)labels[row], 0, 23, y, gl_color_text, 0);
			if(values && values[row])
			{
				if(sel)
					Clear(112, y, 112, 13, gl_color_selectBG_sd, 0);
				DrawHZText12((char *)values[row], 0, 119, y, sel ? 0x7fff : gl_color_text, 0);
			}
		}
		if(top > 0)
			Air_DrawScrollArrow(228, 27, 0);
		if(top + 9 < count)
			Air_DrawScrollArrow(228, 140, 1);
	}	dmaCopy((void *)Vcache, (void *)VideoBuffer, 240 * 160 * 2);

}

static u16 Wrap_setting(u16 value, u16 count, int direction)
{
	return (value + count + direction) % count;
}

static int Artwork_view(u16 mode)
{
	if(mode == ThumbnailVerticalTitle || mode == ThumbnailVerticalBox)
		return 3;
	return mode == ThumbnailOff ? 0 :
		mode == ThumbnailCarouselTitle || mode == ThumbnailCarouselBox ? 2 : 1;
}

static int Save_AIR_interface(u16 previous_theme, u16 previous_accent,
	u16 previous_thumbnail, u16 previous_boot)
{
	int artwork_changed = gl_show_Thumbnail != previous_thumbnail;
	int changed_view = artwork_changed && (!shared_view_explicit ||
		Artwork_view(previous_thumbnail) != Artwork_view(gl_show_Thumbnail));
	const char *values[AIR_SETTING_COUNT] = {
		air_theme != previous_theme ? air_theme_names[air_theme - 1] : NULL,
		air_accent != previous_accent ? air_accent_names[air_accent - 1] : NULL,
		artwork_changed && gl_show_Thumbnail ? (Thumbnail_width() == BOX_WIDTH ? "Box" : "Title") : NULL,
		changed_view ? (!gl_show_Thumbnail ? "List" :
			Thumbnail_is_vertical() ? "Vertical" :
			Thumbnail_is_carousel() ? "Horizontal" : "List + art") : NULL,
		air_boot != previous_boot ? air_boot_names[air_boot] : NULL
	};
	if(air_theme == previous_theme && air_accent == previous_accent &&
	   !artwork_changed && air_boot == previous_boot)
		return 1;
	if(AirSettings_Write(values))
	{
		if(changed_view)
			shared_view_explicit = 1;
		if(artwork_changed && gl_show_Thumbnail)
			shared_thumbnail_width = Thumbnail_width();
		return 1;
	}

	air_theme = previous_theme;
	air_accent = previous_accent;
	gl_show_Thumbnail = previous_thumbnail;
	air_boot = previous_boot;
	Apply_theme_mode();
	DrawPic(gImage_SET, 0, 0, 240, 160, 0, 0, 1);
	DrawHZText12("Unable to save SD settings", 0, 27, 73, gl_color_text, 1);
	wait_btn();
	return 0;
}

static int Save_Standalone_view_option(AirSetting key, const char *value)
{
	const char *values[AIR_SETTING_COUNT] = {0};
	values[key] = value;
	if(AirSettings_Write(values))
		return 1;
	DrawPic(gImage_SET, 0, 0, 240, 160, 0, 0, 1);
	DrawHZText12("Unable to save SD settings", 0, 27, 73, gl_color_text, 1);
	wait_btn();
	return 0;
}

extern u16 v_reset;
extern u16 v_cheat;
extern u16 language_sel;
extern u16 auto_save_sel;
extern u16 ModeB_INIT;
extern void save_setw_info(void);

/* Persist the SET-info block with the setwindow.c globals synced from the */
/* kernel runtime values, as save_setw_info does for its legacy editors. */
static void Save_Synced_SetInfo(void)
{
	language_sel = (gl_select_lang == 0xE1E1) ? 0 : 1;
	auto_save_sel = gl_auto_save_sel;
	ModeB_INIT = gl_ModeB_init;
	v_reset = gl_reset_on;
	v_cheat = gl_cheat_on;
	save_setw_info();
	CheckSwitch();
}

static u8 air_time_edit[7];
static char air_time_text[7][16];

static u8 Air_DaysInMonth(u8 year, u8 month)
{
	static const u8 days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
	if(month < 1 || month > 12)
		return 31;
	if(month == 2 && (year % 4) == 0)
		return 29;
	return days[month - 1];
}

static void Air_TimeNormalise(void)
{
	u8 max_day;
	if(air_time_edit[1] < 1)
		air_time_edit[1] = 1;
	if(air_time_edit[1] > 12)
		air_time_edit[1] = 12;
	max_day = Air_DaysInMonth(air_time_edit[0], air_time_edit[1]);
	if(air_time_edit[2] < 1)
		air_time_edit[2] = 1;
	if(air_time_edit[2] > max_day)
		air_time_edit[2] = max_day;
	if(air_time_edit[3] > 6) air_time_edit[3] = 0;
	if(air_time_edit[4] > 23)
		air_time_edit[4] = 0;
	if(air_time_edit[5] > 59)
		air_time_edit[5] = 0;
	if(air_time_edit[6] > 59)
		air_time_edit[6] = 0;
}

static void Load_air_time_edits(void)
{
	u8 datetime[7];
	rtc_enable();
	rtc_get(datetime);
	rtc_disenable();
	air_time_edit[0] = UNBCD(datetime[0]);
	air_time_edit[1] = UNBCD(datetime[1] & 0x1F);
	air_time_edit[2] = UNBCD(datetime[2] & 0x3F);
	air_time_edit[3] = UNBCD(datetime[3] & 0x07);
	air_time_edit[4] = UNBCD(datetime[4] & 0x3F);
	air_time_edit[5] = UNBCD(datetime[5] & 0x7F);
	air_time_edit[6] = UNBCD(datetime[6] & 0x7F);
	Air_TimeNormalise();
}

static void Apply_air_time_edits(void)
{
	rtc_enable();
	rtc_set(air_time_edit);
	rtc_disenable();
}

static void Air_TimeAdjust(u32 item, int dir)
{
	u8 *value = &air_time_edit[item];
	switch(item)
	{
		case 0: *value = dir < 0 ? (*value == 0 ? 99 : *value - 1) : (*value == 99 ? 0 : *value + 1); break;
		case 1: *value = dir < 0 ? (*value <= 1 ? 12 : *value - 1) : (*value >= 12 ? 1 : *value + 1); break;
		case 2: { u8 max_day = Air_DaysInMonth(air_time_edit[0], air_time_edit[1]);
			*value = dir < 0 ? (*value <= 1 ? max_day : *value - 1) : (*value >= max_day ? 1 : *value + 1); } break;
		case 3: *value = dir < 0 ? (*value == 0 ? 6 : *value - 1) : (*value == 6 ? 0 : *value + 1); break;
		case 4: *value = dir < 0 ? (*value == 0 ? 23 : *value - 1) : (*value == 23 ? 0 : *value + 1); break;
		case 5: *value = dir < 0 ? (*value == 0 ? 59 : *value - 1) : (*value == 59 ? 0 : *value + 1); break;
		case 6: *value = dir < 0 ? (*value == 0 ? 59 : *value - 1) : (*value == 59 ? 0 : *value + 1); break;
	}
	Air_TimeNormalise();
}

static int Show_Settings_menu(void)
{
	static const char *const interface_labels[] = {
		"Date & time", "Clock format", "Language", "Sounds", "Theme", "Color", "View mode", "View options", "Start screen", "Boot to", "Start source"
	};
	static const char *const view_labels[] = {"Thumbnails", "Wrap list", "Clean list", "List folders", "Hide system", "Art position", "Animations", "Side size", "Art border", "Rounded corners"};
	static const char *const games_labels[] = {"Addons", "Auto save", "Boot mode", "Quick start"};
	static const char *const hardware_labels[] = {"Mode B", "In-game RTC"};
	static const char *const system_labels[] = {"Open SYSTEM", "Reset settings"};
	static const char *const system_values[] = {">", ">"};
	static const char *const help_labels[] = {"Controls"};
	static const char *const time_labels[] = {"Year", "Month", "Day", "Weekday", "Hour", "Minute", "Second"};
	static const char *const opener_values[] = {">", ">"};
	static u32 addon_option_sel;
	static u32 time_option_sel;
	int page = 0;
	int focus_options = 0;
	for(;;)
	{
		const char *interface_values[11];
		const char *addon_labels[2];
		const char *addon_values[2];
		const char *games_values[4];
		const char *hardware_values[2];
		const char *time_values[7];
		const char *view_values[10];
		const char *const *labels;
		const char *const *values;
		u32 count;
		u32 *sel_ptr;
		interface_values[0] = ">";
		interface_values[1] = air_clock_24_hour ? "24 hour" : "12 hour";
		interface_values[2] = (gl_select_lang == 0xE1E1) ? gl_en_lang : gl_zh_lang;
		interface_values[3] = air_sounds ? "On" : "Off";
		interface_values[4] = air_theme_names[air_theme - 1];
		interface_values[5] = air_accent ? air_accent_names[air_accent - 1] : "Pale Blue";
		interface_values[6] = Thumbnail_is_vertical() ? "Vertical" : Thumbnail_is_carousel() ? "Horizontal" : gl_show_Thumbnail ? "List + art" : "List";
		interface_values[7] = ">";
		interface_values[8] = air_start_enabled ? "On" : "Off";
		interface_values[9] = air_boot == 4 ? "Favorites" : air_boot_names[air_boot];
		interface_values[10] = start_panel_favourites ? "Favorites" : "Recents";
		addon_labels[0] = gl_reset;
		addon_labels[1] = gl_cheat;
		addon_values[0] = gl_reset_on ? "On" : "Off";
		addon_values[1] = gl_cheat_on ? "On" : "Off";
		games_values[0] = ">";
		games_values[1] = gl_auto_save_sel ? "On" : "Off";
		games_values[2] = air_boot_mode_names[air_boot_mode];
		games_values[3] = air_quickstart_names[air_quickstart_key];
		hardware_values[0] = gl_ModeB_init ? gl_modeB_LINK : gl_modeB_RUMBLE;
		hardware_values[1] = gl_ingame_RTC_open_status ? "On" : "Off";
		{
			const char *weekday_names[7] = {gl_Sun, gl_Mon, gl_Tues, gl_Wed, gl_Thur, gl_Fri, gl_Sat};
			snprintf(air_time_text[0], sizeof(air_time_text[0]), "20%02u", air_time_edit[0]);
			snprintf(air_time_text[1], sizeof(air_time_text[1]), "%02u", air_time_edit[1]);
			snprintf(air_time_text[2], sizeof(air_time_text[2]), "%02u", air_time_edit[2]);
			snprintf(air_time_text[4], sizeof(air_time_text[4]), "%02u", air_time_edit[4]);
			snprintf(air_time_text[5], sizeof(air_time_text[5]), "%02u", air_time_edit[5]);
			snprintf(air_time_text[6], sizeof(air_time_text[6]), "%02u", air_time_edit[6]);
			for(int i = 0; i < 7; i++)
				time_values[i] = i == 3 ? weekday_names[air_time_edit[3]] : air_time_text[i];
		}
		{
			int box = (gl_show_Thumbnail ? Thumbnail_width() : shared_thumbnail_width) == BOX_WIDTH;
			view_values[0] = box ? "Box" : "Title";
		}
		view_values[1] = air_wrap_names[air_wrap];
		view_values[2] = air_clean_list ? "On" : "Off";
		view_values[3] = air_list_folders ? "On" : "Off";
		view_values[4] = air_hide_system_files ? "On" : "Off";
		view_values[5] = air_list_art_names[air_list_art_position];
		view_values[6] = air_animations ? "On" : "Off";
		view_values[7] = air_side_equal ? "Equal" : "Small";
		view_values[8] = air_art_border_names[air_art_border];
		view_values[9] = air_rounded_names[air_rounded_corners];
		if(page == 3)
		{
			labels = time_labels;
			values = time_values;
			count = 7;
			sel_ptr = &time_option_sel;
		}
		else if(page == 2)
		{
			labels = addon_labels;
			values = addon_values;
			count = 2;
			sel_ptr = &addon_option_sel;
		}
		else if(page == 1)
		{
			labels = view_labels;
			values = view_values;
			count = 10;
			sel_ptr = &settings_option_sel[5];
		}
		else if(settings_category_sel == 0)
		{
			labels = interface_labels;
			values = interface_values;
			count = 11;
			sel_ptr = &settings_option_sel[0];
		}
		else if(settings_category_sel == 1)
		{
			labels = games_labels;
			values = games_values;
			count = 4;
			sel_ptr = &settings_option_sel[1];
		}
		else if(settings_category_sel == 2)
		{
			labels = hardware_labels;
			values = hardware_values;
			count = 2;
			sel_ptr = &settings_option_sel[2];
		}
		else if(settings_category_sel == 3)
		{
			labels = system_labels;
			values = system_values;
			count = 2;
			sel_ptr = &settings_option_sel[3];
		}
		else
		{
			labels = help_labels;
			values = opener_values;
			count = settings_category_sel == AIR_SETTINGS_HELP ? 1 : 0;
			sel_ptr = &settings_option_sel[4];
		}
		if(*sel_ptr >= count)
			*sel_ptr = 0;
		VBlankIntrWait();
		Draw_Settings_Panes(settings_category_sel, page, focus_options, labels, values, count, *sel_ptr);
		u16 keys;
		do {
			VBlankIntrWait();
			scanKeys();
			keys = (keysDown() & ~(KEY_L | KEY_R)) | (keysUp() & (KEY_L | KEY_R));
		} while(!(keys & (KEY_A | KEY_B | KEY_L | KEY_R | KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT)));
		if(!focus_options && settings_category_sel == AIR_SETTINGS_INFO && (keys & (KEY_A | KEY_RIGHT | KEY_R)))
		{
			AIR_SFX_ACCEPT();
			Show_Info_Page();
			continue;
		}
		if(keys & KEY_R)
		{
			if(!focus_options)
			{
				focus_options = 1;
				continue;
			}
			keys |= KEY_RIGHT;
		}
		if(keys & KEY_B)
		{
			AIR_SFX_BACK();
			if(page != 0) { if(page == 3) Apply_air_time_edits(); page = 0; continue; }
			if(focus_options) { focus_options = 0; continue; }
			return 0;
		}
		if(keys & KEY_L)
		{
			if(page != 0) { if(page == 3) Apply_air_time_edits(); page = 0; continue; }
			if(focus_options) { focus_options = 0; continue; }
			return 0;
		}
		if(!focus_options)
		{
			if(keys & KEY_UP)
			{ AIR_SFX_MOVE(); settings_category_sel = Wrap_setting(settings_category_sel, AIR_SETTINGS_TOTAL, -1); }
			else if(keys & KEY_DOWN)
			{ AIR_SFX_MOVE(); settings_category_sel = Wrap_setting(settings_category_sel, AIR_SETTINGS_TOTAL, 1); }
			else if(keys & (KEY_A | KEY_RIGHT))
				focus_options = 1;
			continue;
		}
		if(keys & KEY_UP)
		{
			AIR_SFX_MOVE(); *sel_ptr = Wrap_setting(*sel_ptr, count, -1);
			continue;
		}
		if(keys & KEY_DOWN)
		{
			AIR_SFX_MOVE(); *sel_ptr = Wrap_setting(*sel_ptr, count, 1);
			continue;
		}
		{
			AIR_SFX_ACCEPT();
			int activate = (keys & (KEY_A | KEY_RIGHT)) != 0;
			int direction = activate ? 1 : -1;
			if(!activate && !(keys & KEY_LEFT))
				continue;
			u32 row = *sel_ptr;
			if(page == 3)
			{
				Air_TimeAdjust(row, direction);
				continue;
			}
			if(page == 2)
			{
				if(row == 0)
					gl_reset_on ^= 1;
				else
					gl_cheat_on ^= 1;
				Save_Synced_SetInfo();
				continue;
			}
			if(page == 1)
			{
				int box = (gl_show_Thumbnail ? Thumbnail_width() : shared_thumbnail_width) == BOX_WIDTH;
				if(row == 0)
				{
					if(Save_Standalone_view_option(AIR_SETTING_THUMBNAILS, box ? "Title" : "Box"))
					{
						shared_thumbnail_width = box ? TITLE_WIDTH : BOX_WIDTH;
						if(gl_show_Thumbnail)
							gl_show_Thumbnail = Thumbnail_is_vertical() ?
								(box ? ThumbnailVerticalTitle : ThumbnailVerticalBox) :
								Thumbnail_is_carousel() ?
								(box ? ThumbnailCarouselTitle : ThumbnailCarouselBox) :
								(box ? ThumbnailTitle : ThumbnailBox);
					}
				}
				else if(row == 1)
				{
					u16 next = Wrap_setting(air_wrap, 3, direction);
					if(Save_Standalone_view_option(AIR_SETTING_WRAP, air_wrap_names[next]))
						air_wrap = next;
				}
				else if(row == 2)
				{
					if(Save_Standalone_view_option(AIR_SETTING_CLEANLIST, air_clean_list ? "Off" : "On"))
						air_clean_list ^= 1;
				}
				else if(row == 3)
				{
					if(Save_Standalone_view_option(AIR_SETTING_LISTFOLDERS, air_list_folders ? "Off" : "On"))
						air_list_folders ^= 1;
				}
				else if(row == 4)
				{
					if(Save_Standalone_view_option(AIR_SETTING_HIDESYSTEM, air_hide_system_files ? "Off" : "On"))
						air_hide_system_files ^= 1;
				}
				else if(row == 5)
				{
					u16 next = Wrap_setting(air_list_art_position, 3, direction);
					if(Save_Standalone_view_option(AIR_SETTING_LISTART, air_list_art_names[next]))
						air_list_art_position = next;
				}
				else if(row == 6)
				{
					if(Save_Standalone_view_option(AIR_SETTING_ANIMATIONS, air_animations ? "Off" : "On"))
						air_animations ^= 1;
				}
				else if(row == 7)
				{
					if(Save_Standalone_view_option(AIR_SETTING_SIDESIZE, air_side_equal ? "Small" : "Equal"))
						air_side_equal ^= 1;
				}
				else if(row == 8)
				{
					u16 next = Wrap_setting(air_art_border, 5, direction);
					if(Save_Standalone_view_option(AIR_SETTING_ARTBORDER, air_art_border_names[next]))
						air_art_border = next;
				}
				else
				{
					u16 next = Wrap_setting(air_rounded_corners, 3, direction);
					if(Save_Standalone_view_option(AIR_SETTING_ROUNDEDCORNERS, air_rounded_names[next]))
						air_rounded_corners = next;
				}
				continue;
			}
			if(settings_category_sel == 0)
			{
				if(row == 0)
				{
					if(activate) { Load_air_time_edits(); page = 3; }
				}
				else if(row == 1)
				{
					int next_24_hour = !air_clock_24_hour;
					if(Save_Standalone_view_option(AIR_SETTING_CLOCK_FORMAT, next_24_hour ? "24 hour" : "12 hour"))
						air_clock_24_hour = next_24_hour;
				}
				else if(row == 2)
				{
					gl_select_lang = (gl_select_lang == 0xE1E1) ? 0xE2E2 : 0xE1E1;
					CheckLanguage();
					Save_Synced_SetInfo();
				}
				else if(row == 7)
				{
					if(activate) page = 1;
				}
				else
				{
					u16 previous_theme = air_theme, previous_accent = air_accent;
					u16 previous_thumbnail = gl_show_Thumbnail, previous_boot = air_boot;
					if(row == 3)
					{
						air_sounds ^= 1;
						Save_Standalone_view_option(AIR_SETTING_SOUNDS, air_sounds ? "On" : "Off");
					}
					else if(row == 4)
					{
						air_theme = air_theme ? Wrap_setting(air_theme - 1, AIR_THEME_COUNT, direction) + 1 : (direction > 0 ? 1 : AIR_THEME_COUNT);
						Apply_theme_mode();
					}
					else if(row == 5)
						air_accent = air_accent ? Wrap_setting(air_accent - 1, AIR_ACCENT_COUNT, direction) + 1 : (direction > 0 ? 1 : AIR_ACCENT_COUNT);
					else if(row == 6)
					{
						int box = (gl_show_Thumbnail ? Thumbnail_width() : shared_thumbnail_width) == BOX_WIDTH;
						u16 next = Wrap_setting(Artwork_view(gl_show_Thumbnail), 4, direction);
						gl_show_Thumbnail = next == 0 ? ThumbnailOff : next == 1 ? (box ? ThumbnailBox : ThumbnailTitle) : next == 2 ? (box ? ThumbnailCarouselBox : ThumbnailCarouselTitle) : (box ? ThumbnailVerticalBox : ThumbnailVerticalTitle);
					}
					else
						if(row == 8)
					{
						air_start_enabled ^= 1;
						Save_Standalone_view_option(AIR_SETTING_STARTSCREEN, air_start_enabled ? "On" : "Off");
					}
					else if(row == 10)
					{
						start_panel_favourites ^= 1;
						start_panel_favourite_index = 0;
						Save_Standalone_view_option(AIR_SETTING_START_SOURCE, start_panel_favourites ? "Favorites" : "Recents");
					}
					else air_boot = Wrap_setting(air_boot, AIR_BOOT_COUNT, direction);
					Save_AIR_interface(previous_theme, previous_accent, previous_thumbnail, previous_boot);
				}
			}
			else if(settings_category_sel == 1)
			{
				if(row == 0)
				{
					if(activate)
						page = 2;
				}
				else if(row == 1)
				{
					gl_auto_save_sel ^= 1;
					Save_Synced_SetInfo();
				}
				else if(row == 2)
				{
					u16 next = Wrap_setting(air_boot_mode, 3, direction);
					if(Save_Standalone_view_option(AIR_SETTING_BOOTMODE, air_boot_mode_names[next]))
						air_boot_mode = next;
				}
				else
				{
					u16 next = Wrap_setting(air_quickstart_key, 5, direction);
					if(Save_Standalone_view_option(AIR_SETTING_QUICKSTARTKEY, air_quickstart_names[next]))
						air_quickstart_key = next;
				}
			}
			else if(settings_category_sel == 2)
			{
				if(row == 0)
				{
					gl_ModeB_init ^= 1;
					Save_Synced_SetInfo();
				}
				else
				{
					gl_ingame_RTC_open_status ^= 1;
					Save_Standalone_view_option(AIR_SETTING_INGAMERTC, gl_ingame_RTC_open_status ? "On" : "Off");
				}
			}
			else if(settings_category_sel == 3)
			{
				if(row == 0 && activate)
					return 2;
				if(row == 1 && activate)
				{
					DrawPic(gImage_SET, 0, 0, 240, 160, 0, 0, 1);
					DrawHZText12("Delete SETTINGS.TXT and backup?", 0, 24, 70, gl_color_text, 1);
					DrawHZText12("A: Delete   B: Cancel", 0, 24, 90, gl_color_text, 1);
					for(;;)
					{
						VBlankIntrWait();
						scanKeys();
						u16 confirm = keysDown();
						if(confirm & KEY_B)
							break;
						if(confirm & KEY_A)
						{
							f_unlink("/SYSTEM/SETTINGS.TXT");
							f_unlink("/SYSTEM/SETTINGS.BAK");
							DrawPic(gImage_SET, 0, 0, 240, 160, 0, 0, 1);
							DrawHZText12("Settings file deleted", 0, 24, 70, gl_color_text, 1);
							DrawHZText12("Defaults apply on next boot", 0, 24, 90, gl_color_text, 1);
							wait_btn();
							break;
						}
					}
				}
			}
			else if(activate)
				return 1;
		}
	}
}

//---------------------------------------------------------------------------------
// Program entry point
//---------------------------------------------------------------------------------
int main(void) {

	irqInit();
	irqEnable(IRQ_VBLANK);

	REG_IME = 1;

	u32 res;
	u32 game_folder_total=0;
	const TCHAR *recent_filename = NULL;
	int quicklaunch_pending = 0;
	u32 file_select;
	unsigned int show_offset;
	u32 updata;
	u32 continue_MENU;
	PAGE_NUM page_num=SD_list;
	u32 page_mode;
	u32 shift;
	u32 short_filename=0;
	
	u8 error_num;

	//TCHAR savfilename[100];		
	//BYTE saveMODE;
		
	gl_currentpage = 0x0000 ;//OS mode flash0

	SetMode (MODE_3 | BG2_ENABLE );
		
	SD_Disable();	
	Set_RTC_status(1);

	//check FW
	Check_FW_update();	
		
	DrawPic((u16*)gImage_splash, 0, 0, 240, 160, 0, 0, 1);	
	CheckLanguage();	
	CheckSwitch();

	res = f_mount(&EZcardFs, "", 1);
	if( res != FR_OK)
	{
		Clear(0, 16, 240, 34, 0x7FFF, 1);
		DrawHZText12(gl_init_error,0,2,20, gl_color_cheat_black,1);
		DrawHZText12(gl_power_off,0,2,33, gl_color_cheat_black,1);
		while(1);
	}
	VBlankIntrWait();	

	Check_save_flag();
	Read_launcher_preferences();
	Apply_theme_mode();
	scanKeys();
	int quicklaunch_held =
		(keysHeld() & air_quickstart_masks[air_quickstart_key]) != 0;

	strcpy(currentpath, "/");
	folder_select = 1;
	u32 start_origin = SD_list;
	u32 start_selection = 0;
	int sd_ready = 0;
	page_num = air_boot_pages[air_boot];
	if(!air_start_enabled && air_boot == 0) { air_boot = 1; page_num = air_boot_pages[air_boot]; }
	if((air_boot == 5 || quicklaunch_held) && page_num == SD_list &&
	   init_recently_play() && recent_total)
	{
		const TCHAR *path = p_recently_play[0];
		const TCHAR *slash = strrchr(path, '/');
		if(slash && slash[1] && f_stat(path, &fileinfo) == FR_OK &&
		   !(fileinfo.fattrib & AM_DIR))
		{
			size_t dir_length = slash == path ? 1 : (size_t)(slash - path);
			memcpy(currentpath_temp, path, dir_length);
			currentpath_temp[dir_length] = 0;
			if(f_chdir(currentpath_temp) == FR_OK)
			{
				strcpy(currentpath, currentpath_temp);
				folder_select = 1;
				recent_filename = slash + 1;
				if(quicklaunch_held)
					quicklaunch_pending = 1;
			}
		}
	}
	int return_to_start = air_start_enabled && (page_num == RECENT || page_num == FAVOURITES);
	char *start_notice = NULL;
	memset(p_folder_select_show_offset, 0, sizeof(p_folder_select_show_offset));
	memset(p_folder_select_file_select, 0, sizeof(p_folder_select_file_select));

	
refind_file:
	

	if(page_num== SD_list)
	{
		sd_ready = 1;
		folder_total = 0;
		game_total_SD = 0;
		air_sd_launchable_file_count = 0;
		memset(launcher_longname_file_slot, 0, sizeof(launcher_longname_file_slot));
		memset(launcher_longname_folder_slot, 0, sizeof(launcher_longname_folder_slot));
		launcher_longname_count = 0; 

		res = f_chdir(currentpath);
		if(res == FR_OK)
			res = f_opendir(&dir, currentpath);
		if (res == FR_OK)
		{
			while(1)
			{
				res = f_readdir(&dir, &fileinfo);                   //read next
				if (res != FR_OK || fileinfo.fname[0] == 0) break;
				if(air_hide_system_files && !strcmp(currentpath, "/") &&
				   Air_Should_hide_system_entry(fileinfo.fname, fileinfo.fattrib))
					continue;

				if(fileinfo.fattrib & AM_DIR)//DIR and exFAT dir
				{
					if(folder_total == MAX_folder)
						continue;
					if(Store_folder_record(&pFolder[folder_total], fileinfo.fname,
						fileinfo.altname))
						folder_total++;
				}
				else if(	(fileinfo.fattrib == AM_ARC) || (fileinfo.fattrib == 0x21) )
				{
					if(game_total_SD == MAX_files)
						continue;
					if(Store_file_record(&pFilename_buffer[game_total_SD], fileinfo.fname,
						fileinfo.altname, fileinfo.fsize))
					{
						{ u8 ft = Check_file_type(File_io_name(&pFilename_buffer[game_total_SD]));
						  if(ft != 0xff && ft != 14)
							air_sd_launchable_file_count++; }
						game_total_SD++;
					}
				}
				if(folder_total == MAX_folder && game_total_SD == MAX_files)
					break;
			}
			f_closedir(&dir);
		}
		
		game_folder_total = folder_total + game_total_SD;
		
		Sort_folder(folder_total);//folder
		Sort_file(game_total_SD);//file 
  }
  else if(page_num== NOR_list)
  {
  	
 	 	DrawPic((u16*)gImage_NOR, 0, 0, 240, 160, 0, 0, 1);
 	 	Invalidate_air_clock();
  	DrawHZText12(gl_Loading,0,(240-strlen(gl_Loading)*6)/2,74, gl_color_text,1);
		DrawHZText12(gl_NOR_FAT_use2,0,(240-strlen(gl_NOR_FAT_use2)*6)/2,92, gl_color_text,1);
		Check_NOR_flash();

  }
  
  if(page_num == SD_list){
		file_select = p_folder_select_file_select[folder_select];
		show_offset = p_folder_select_show_offset[folder_select];
		file_select = LauncherNavigationShowIndex(show_offset + file_select,
			game_folder_total, &show_offset);
		if(recent_filename)
		{
			for(u32 index = 0; index < game_total_SD; index++)
			{
				if(strcasecmp(File_io_name(&pFilename_buffer[index]), recent_filename) == 0)
				{
					file_select = LauncherNavigationShowIndex(folder_total + index,
						game_folder_total, &show_offset);
					break;
				}
			}
			recent_filename = NULL;
		}
		if(quicklaunch_pending && game_folder_total &&
		   show_offset + file_select >= folder_total)
		{
			u16 old_boot_mode = air_boot_mode;
			air_boot_mode = air_last_launch_addon ? 2 : 1;
			quicklaunch_pending = 0;
			res = SD_list_MENU(show_offset, file_select);
			air_boot_mode = old_boot_mode;
			if(res)
			{
				if(res == 2)
					page_num = NOR_list;
				goto refind_file;
			}
		}
		quicklaunch_pending = 0;
  }
  else{	
		file_select = 0;
		show_offset = 0;
	}
	continue_MENU = 0;
	
	u32 preview_was_visible = 0;
	
//NOR_list:
//SD_list:
re_showfile:
	
	shift =0;
	page_mode=0;
  updata=1;
	Clear_Carousel_Thumbnail_Cache();
  u32 key_L=0;
	/* Fixed timing: a 10-frame press-vs-hold window, then one step per
	 * 5-frame carousel animation (no adaptive scaling). */
	setRepeat(10,5);
	
	if(page_num==NOR_list)
	{
		DrawPic((u16*)gImage_NOR, 0, 0, 240, 160, 0, 0, 1);	
		Invalidate_air_clock();
	}
	else if(page_num==SD_list)
	{
		DrawPic((u16*)gImage_SD, 0, 0, 240, 160, 0, 0, 1);	
		if(air_accent)
			Recolor_TopBarRect((u16*)gImage_SD, 0, 0, 240, 19, 1);
		Invalidate_air_clock();
	}
	
	while(1)
	{
		while(1)//2
		{
			VBlankIntrWait();
			VBlankIntrWait();			
			if((shift==0) || (gl_show_Thumbnail==0)){
				short_filename = 0;				
			}
			if(shift==0){
				dwName =0;
			}			
			shift++;
			
			u16 preview_width = 0;
			int preview_transparent = 0;
			int preview_visible = 0;
			int in_system = page_num == SD_list && Launcher_IsSystemPath(currentpath);
			int sd_list_only = page_num == SD_list && gl_show_Thumbnail &&
				(in_system || (air_list_folders && !air_sd_launchable_file_count &&
					Thumbnail_is_carousel()));
			
			if(updata && gl_show_Thumbnail && page_num == SD_list && !sd_list_only)
			{
				int file_index = LauncherNavigationFileIndex(show_offset + file_select,
					folder_total, game_total_SD);
				if(file_index >= 0)
				{
					TCHAR *filename = File_io_name(&pFilename_buffer[file_index]);
					u32 file_type = Check_file_type(filename);
					preview_width = Load_Thumbnail(filename, file_type, &preview_transparent);
					preview_visible = preview_width || file_type == 0;
				}
				if(preview_visible != preview_was_visible)
					updata = 1;
				short_filename = preview_visible;
				preview_was_visible = preview_visible;
			}
			if(updata && page_num == NOR_list && gl_show_Thumbnail &&
				!Thumbnail_is_carousel())
			{
				preview_width = Load_NOR_Thumbnail(show_offset + file_select,
					&preview_transparent);
				updata = 1;
			}
	    if(updata > 1 && Thumbnail_is_carousel() && !sd_list_only)
	    	updata = 1;
	    if(updata==1){//reshow all
	    	if(page_num==SD_list)
	    	{
	    		Restore_TopBarRect((u16*)gImage_SD,0, 0, 90, 20, 1);
	    		Restore_TopBarRect((u16*)gImage_SD,185+6, 3, 6*3, 16, 1);
	    			Invalidate_air_clock();
	    		if(Thumbnail_is_vertical() && !sd_list_only)
	    		{
	    			Draw_SD_CarouselVertical(show_offset, file_select, preview_width,
	    				preview_transparent);
	    		}
	    		else if(Thumbnail_is_carousel() && !sd_list_only)
	    		{
	    			Draw_SD_Carousel(show_offset, file_select, preview_width,
	    				preview_transparent);
	    		}
	    		else
	    		{
	    			Clear_Carousel_Thumbnail_Cache();
	    			ClearWithBG((u16*)gImage_SD,0, 20, 240, 160-20, 1);
	    			Show_ICON_filename_SD(show_offset,file_select,preview_visible);
	    			Show_game_num(file_select+show_offset+1,page_num);
	    		}
	    	}
	    	else if(page_num == START_PAGE)
	    	{
				static const u32 destinations[] = {
					SD_list, SD_list, NOR_list, SET_win
				};
				u32 action = Show_Start_window(&start_selection);
				if(action == START_FAVOURITE && start_origin == SD_list && sd_ready)
				{
					int index = LauncherNavigationFileIndex(show_offset + file_select,
						folder_total, game_total_SD);
					if(index >= 0)
					{
						TCHAR *name = File_io_name(&pFilename_buffer[index]);
						if(Check_file_type(name) != 0xff)
						{
							char path[AIR_FAVOURITE_PATH_MAX];
							int length = snprintf(path, sizeof(path), "%s%s%s", currentpath,
								currentpath[1] ? "/" : "", name);
							int result = AIR_FAVOURITE_INVALID;
							if(length >= 0 && (size_t)length < sizeof(path))
								result = Toggle_favourite(path);
							start_notice = result == AIR_FAVOURITE_ADDED ? "Added favorite" :
								result == AIR_FAVOURITE_REMOVED ? "Removed favorite" :
								result == AIR_FAVOURITE_FULL ? "Favorites list full" :
								"Unable to update favorites";
						}
					}
				}
				if(action >= START_FAVOURITE)
				{
					page_num = start_origin;
					if(page_num == SD_list && !sd_ready)
						goto refind_file;
					goto re_showfile;
				}
				if(action == 0)
				{
					const char *panel_path = Start_Panel_Path();
					if(panel_path)
					{
						static char start_path[RECENT_PATH_MAX];
						char *slash;
						strncpy(start_path, panel_path, sizeof(start_path) - 1);
						start_path[sizeof(start_path) - 1] = '\0';
						slash = strrchr(start_path, '/');
						if(slash && slash[1] && f_stat(panel_path, &fileinfo) == FR_OK &&
						   !(fileinfo.fattrib & AM_DIR))
						{
							*slash = '\0';
							if(!start_path[0])
								strcpy(start_path, "/");
							if(f_chdir(start_path) == FR_OK)
							{
								strcpy(currentpath, start_path);
								folder_select = 1;
								memset(p_folder_select_show_offset, 0, sizeof(p_folder_select_show_offset));
								memset(p_folder_select_file_select, 0, sizeof(p_folder_select_file_select));
								recent_filename = slash + 1;
								return_to_start = 0;
								page_num = SD_list;
								goto refind_file;
							}
						}
					}
					goto re_showfile;
				}
				page_num = destinations[action];
				if(page_num == SD_list || page_num == NOR_list)
				{
					if(page_num == start_origin && (page_num == NOR_list || sd_ready))
						goto re_showfile;
					goto refind_file;
				}
				return_to_start = 1;
				goto re_showfile;
	    	}
	    	else if(page_num==SET_win)//set windows
	    	{
					res = Show_Settings_menu();
					if(return_to_start && !res)
					{
						return_to_start = 0;
						page_num = START_PAGE;
						goto re_showfile;
					}
					if(res==2){
						strcpy(currentpath, "/SYSTEM");
						folder_select = 1;
						memset(p_folder_select_show_offset, 0, sizeof(p_folder_select_show_offset));
						memset(p_folder_select_file_select, 0, sizeof(p_folder_select_file_select));
						return_to_start = 0;
						page_num = SD_list;
						goto refind_file;
					}
					if(res==0){//return keysdown KEY_L
						//DrawPic((u16*)gImage_NOR, 0, 0, 240, 160, 0, 0, 1);
						//page_num = NOR_list;//NOR
						page_num = SD_list;
						goto refind_file;
					}
					else{//return keysdown KEY_R
						page_num = HELP;//HELP
					}
					goto re_showfile;
	    	}
	    	else if(page_num==HELP)//HELP windows
	    	{
	    				int help_result = Show_Help_System();
	    				page_num = help_result == 2 ? FAVOURITES :
	    					(help_result ? RECENT : return_to_start ? START_PAGE : SET_win);
	    				if(page_num == START_PAGE)
	    					return_to_start = 0;
					goto re_showfile;
	    	}
	    	else if(page_num==RECENT || page_num==FAVOURITES)
	    	{
				char (*paths)[AIR_FAVOURITE_PATH_MAX];
				u32 *total;
				u32 selected;
				if(page_num == FAVOURITES)
				{
					if(!init_favourites())
					{
						DrawPic((u16*)gImage_RECENTLY, 0, 0, 240, 160, 0, 0, 1);
						if(air_accent)
							Recolor_TopBarRect((u16*)gImage_RECENTLY, 0, 0, 240, 19, 1);
						Draw_Topbar_PageTitle("Favorites"); DrawHZText12("Unable to read favorites",0,48,74,
							gl_color_text,1);
						wait_btn();
						page_num = return_to_start ? START_PAGE : HELP;
						return_to_start = 0;
						goto re_showfile;
					}
					paths = air_favourites;
					total = &air_favourite_total;
					selected = show_path_list("Favorites", paths, total, 1);
				}
				else
				{
					if(!init_recently_play())
					{
						DrawPic((u16*)gImage_RECENTLY, 0, 0, 240, 160, 0, 0, 1);
						if(air_accent)
							Recolor_TopBarRect((u16*)gImage_RECENTLY, 0, 0, 240, 19, 1);
						Draw_Topbar_PageTitle("Recent games"); DrawHZText12("Unable to read recent games",0,45,74,
							gl_color_text,1);
						wait_btn();
						page_num = return_to_start ? START_PAGE : HELP;
						return_to_start = 0;
						goto re_showfile;
					}
					paths = (char (*)[AIR_FAVOURITE_PATH_MAX])p_recently_play;
					total = &recent_total;
					selected = show_path_list("Recent games", paths, total, 0);
				}
				if(selected == 0xBB01 || selected == 0xBB02)
				{
					int tab_left = selected == 0xBB01;
					start_origin = page_num;
					if(page_num == RECENT)
						page_num = tab_left ? NOR_list : SD_list;
					else
						page_num = tab_left ? SD_list : NOR_list;
					return_to_start = page_num == RECENT || page_num == FAVOURITES;
					shift = 0;
					goto refind_file;
				}
				if(selected < *total)
				{
					const TCHAR *path = paths[selected];
					const TCHAR *slash = strrchr(path, '/');
					if(slash && slash[1] && f_stat(path, &fileinfo) == FR_OK &&
					   !(fileinfo.fattrib & AM_DIR))
					{
						size_t dir_length = slash == path ? 1 : (size_t)(slash - path);
						memcpy(currentpath_temp, path, dir_length);
						currentpath_temp[dir_length] = 0;
						if(f_chdir(currentpath_temp) == FR_OK)
						{
							strcpy(currentpath, currentpath_temp);
							folder_select = 1;
							memset(p_folder_select_show_offset, 0, sizeof(p_folder_select_show_offset));
							memset(p_folder_select_file_select, 0, sizeof(p_folder_select_file_select));
							recent_filename = slash + 1;
							page_num = SD_list;
							return_to_start = 0;
							goto refind_file;
						}
					}
				}
				page_num = return_to_start ? START_PAGE : HELP;
				return_to_start = 0;
				goto re_showfile;
	    	}
	    	else
	    	{    		
	      	if(Thumbnail_is_carousel())
	      		if(Thumbnail_is_vertical()) Draw_NOR_CarouselVertical(show_offset, file_select); else Draw_NOR_Carousel(show_offset, file_select);
	      	else
	      	{
	      		Clear_Carousel_Thumbnail_Cache();
	      		DrawPic((u16*)gImage_NOR, 0, 0, 240, 160, 0, 0, 1);
	      		Invalidate_air_clock();
	      		Show_ICON_filename_NOR(show_offset, file_select, preview_width != 0);
	      		if(preview_width)
	      		{
	      			int art_y = Air_ListArtY();
	      			ClearWithBG(gImage_NOR, 120, art_y, TITLE_WIDTH, THUMBNAIL_HEIGHT, 1);
	      			if(air_art_border || air_rounded_corners)
	      				Draw_ScaledThumbFit(120, art_y, TITLE_WIDTH, THUMBNAIL_HEIGHT,
	      					(const u16 *)(pReadCache + 0x10000 + THUMBNAIL_HEADER),
	      					preview_width, THUMBNAIL_HEIGHT, preview_transparent,
	      					air_rounded_corners != 0, 1);
	      			else
	      				DrawPic((u16 *)(pReadCache + 0x10000 + THUMBNAIL_HEADER),
	      				120 + (TITLE_WIDTH - preview_width) / 2, art_y,
	      				preview_width, THUMBNAIL_HEIGHT, preview_transparent, 0, 1);
	      		}
	      		Show_free_space();
	      	}
	    	}
	    	//
	  	}
	  	else if(updata >1){
	    	if(page_num==NOR_list)
	    	{
					Refresh_filename_NOR(show_offset,file_select,updata);
					//ClearWithBG(gImage_NOR,185, 0, 30, 18, 1);
	    	}
	    	else
	    	{
	    		Refresh_filename(show_offset,file_select,updata,preview_visible);
	    		Restore_TopBarRect((u16*)gImage_SD,185, 0, 30, 18, 1);
	    			Invalidate_air_clock();
	    		Show_game_num(file_select+show_offset+1,page_num );
	    	}
	    	//
	  	}
	  	
			if(updata && preview_visible && page_num == SD_list &&
				!Thumbnail_is_carousel() && !sd_list_only)
			{
				int art_y = Air_ListArtY();
				if(preview_width)
				{
					ClearWithBG(gImage_SD, 120, art_y, TITLE_WIDTH, THUMBNAIL_HEIGHT, 1);
					if(air_art_border || air_rounded_corners)
						Draw_ScaledThumbFit(120, art_y, TITLE_WIDTH, THUMBNAIL_HEIGHT,
							(const u16 *)(pReadCache + 0x10000 + THUMBNAIL_HEADER),
							preview_width, THUMBNAIL_HEIGHT, preview_transparent,
							air_rounded_corners != 0, 1);
					else
						DrawPic((u16*)(pReadCache + 0x10000 + THUMBNAIL_HEADER),
						120 + (TITLE_WIDTH - preview_width) / 2, art_y,
						preview_width, THUMBNAIL_HEIGHT, preview_transparent, 0, 1);
				}
				else
					DrawPic(gImage_NOTFOUND, 120, art_y, TITLE_WIDTH, THUMBNAIL_HEIGHT, 0, 0, 1);
			}
			if(start_notice)
			{
				Clear(4, 144, 232, 15, gl_color_selectBG_sd, 1);
				DrawHZText12(start_notice, 0, 8, 145, 0x7fff, 1);
				start_notice = NULL;
			}
			if(continue_MENU) break;
			if(page_num==SD_list){
				if(game_folder_total && (!Thumbnail_is_carousel() || sd_list_only))
					Filename_loop(shift,show_offset,file_select,short_filename);
			}
				
	    updata=0;
			scanKeys();
			u16 keysdown  = keysDown();
			u16 keys_released = keysUp();
			u16 keysrepeat = keysDownRepeat();

			u32 list_game_total;
			if(page_num==NOR_list)
			{
				list_game_total = game_total_NOR;
			}
			else
			{
				list_game_total = game_folder_total;
			}

			if(keysrepeat & (KEY_DOWN | KEY_UP))
			{
				int direction = (keysrepeat & KEY_DOWN) ? 1 : -1;
				unsigned int current = show_offset + file_select;
				int in_system = page_num == SD_list && Launcher_IsSystemPath(currentpath);
				unsigned int next = LauncherNavigationStepIndex(current, list_game_total,
					direction, air_wrap == 1 || (air_wrap == 2 && !in_system));
				if(next != current)
				{
					unsigned int previous_offset = show_offset;
					file_select = LauncherNavigationShowIndex(next, list_game_total, &show_offset);
					if(show_offset != previous_offset ||
					   (direction > 0 ? next < current : next > current))
						updata = 1;
					else
						updata = direction > 0 ? 2 : 3;
					shift = 0;
				}
			}
			else if(keysrepeat & KEY_LEFT)
			{
		    if ( show_offset )
		    {
		      if ( show_offset > 9 )
		        show_offset -= 10;
		      else
		        show_offset = 0;

		      updata=1;
		    }
		    else{
		    	if(file_select){
		    		file_select=0;
		    		updata=1;
		   	 	}
		    }
		    shift = 0;
			}
			else if(keysrepeat & KEY_RIGHT)
			{
	      if ( show_offset + 10 < list_game_total )
	      {
	        if ( show_offset + 20 <= list_game_total )
	          show_offset += 10;
	        else
	          show_offset = list_game_total - 10;

					updata=1;
	      }
	      shift = 0;
			}
			else if(keysdown & KEY_L)
			{
				key_L = 1;	
			
				
				
			}
			else if(keys_released & KEY_L)
			{
				key_L = 0;
				if(page_num == SD_list || page_num == NOR_list)
				{
					start_origin = page_num;
					if(page_num == SD_list)
					{
						p_folder_select_show_offset[folder_select] = show_offset;
						p_folder_select_file_select[folder_select] = file_select;
						return_to_start = 1;
						page_num = RECENT;
					}
					else
					{
						return_to_start = 1;
						page_num = FAVOURITES;
					}
				}
				else if(page_num == RECENT)
				{
					page_num = NOR_list;
				}
				else if(page_num == FAVOURITES)
				{
					page_num = SD_list;
					return_to_start = 0;
				}
				else continue;
				shift = 0;
				goto refind_file;
			}
			else if(keys_released/*keysdown*/ & KEY_R)
			{
				if(page_num == SD_list)
				{
					p_folder_select_show_offset[folder_select] = show_offset;
					p_folder_select_file_select[folder_select] = file_select;
					start_origin = page_num;
					return_to_start = 1;
					page_num = FAVOURITES;
				}
				else if(page_num == NOR_list)
				{
					start_origin = page_num;
					return_to_start = 1;
					page_num = RECENT;
				}
				else if(page_num == FAVOURITES)
				{
					page_num = NOR_list;
				}
				else if(page_num == RECENT)
				{
					page_num = SD_list;
					return_to_start = 0;
				}
				else continue;
				updata=1;
				shift = 0;
				goto refind_file;
			}
			else if(keysdown & KEY_B)//return
			{
				if(page_num == SD_list)
				{
	   			//res = f_getcwd(currentpath, sizeof currentpath / sizeof *currentpath);
	   			if(strcmp(currentpath,"/") !=0 ){		
		    		strcpy(currentpath_temp, currentpath);
						TCHAR *parent_end = strrchr(currentpath_temp, '/');
						if(parent_end == currentpath_temp)
							parent_end++;
						*parent_end = '\0';
						res = f_chdir(currentpath_temp);
						if(res != FR_OK){
							error_num = 10;
							Show_error_num(error_num);
							goto re_showfile;
						}						
						
						strcpy(currentpath, currentpath_temp);
						p_folder_select_show_offset[folder_select] = 0;//clean
						p_folder_select_file_select[folder_select] = 0;//clean
						if(folder_select){
							folder_select--;
						}												
				    goto refind_file;
			    }
		  	}
			}
			else if(keysdown & KEY_SELECT)
			{
				if(page_num==SD_list){
					u16 previous_thumbnail = gl_show_Thumbnail;		
					int box = Thumbnail_width() == BOX_WIDTH;
					if(keysdown & KEY_START)
					{
						if(Thumbnail_is_vertical())
							gl_show_Thumbnail = box ? ThumbnailBox : ThumbnailTitle;
						else if(Thumbnail_is_carousel())
							gl_show_Thumbnail = box ? ThumbnailVerticalBox : ThumbnailVerticalTitle;
						else
							gl_show_Thumbnail = box ? ThumbnailCarouselBox : ThumbnailCarouselTitle;
					}
					else if(Thumbnail_is_carousel())
						gl_show_Thumbnail = Thumbnail_is_vertical() ?
							(box ? ThumbnailVerticalTitle : ThumbnailVerticalBox) :
							(box ? ThumbnailCarouselTitle : ThumbnailCarouselBox);
					else if(gl_show_Thumbnail == ThumbnailOff)
						gl_show_Thumbnail = ThumbnailTitle;
					else if(Thumbnail_width() == TITLE_WIDTH)
						gl_show_Thumbnail = ThumbnailBox;
					else
						gl_show_Thumbnail = ThumbnailOff;
					if(shared_view_explicit)
						Save_AIR_interface(air_theme, air_accent, previous_thumbnail, air_boot);
					else
						save_set_info_SELECT();
					updata=1;
				}

			}	
			else if(keysdown & KEY_A)
			{
				if(page_num==SD_list){
					//res = f_getcwd(currentpath, sizeof currentpath / sizeof *currentpath);		
		      if( show_offset+file_select <  folder_total)
		      {	   				
	   				const TCHAR *separator = currentpath[1] ? "/" : "";
						int length = snprintf(currentpath_temp, sizeof(currentpath_temp),
							"%s%s%s", currentpath, separator,
							Folder_io_name(&pFolder[show_offset + file_select]));
						if(folder_select + 1 >= sizeof(p_folder_select_file_select) ||
						   length < 0 || (size_t)length >= sizeof(currentpath_temp))
						{
							Show_error_num(0);
							goto re_showfile;
						}
						res = f_chdir(currentpath_temp);
						if(res != FR_OK){
							error_num = 0;
							Show_error_num(error_num);
							goto re_showfile;
						}	
											
						p_folder_select_show_offset[folder_select] = show_offset;
						p_folder_select_file_select[folder_select] = file_select;
						strcpy(currentpath, currentpath_temp);
						folder_select++;

			      goto refind_file;
			    }
		      else if(show_offset + file_select < game_folder_total){   //SD_list file
		      	res = SD_list_MENU(show_offset,file_select);
						if(res){
							if(res==2){
								page_num = NOR_list;
							}
							goto refind_file ;
						}
						else{
							goto re_showfile;
						} 
						//break;
					}
				}
				else{   //NOR gba file
					if(game_total_NOR){
						res = NOR_list_MENU(show_offset,file_select);
						if(res){
							goto refind_file ;
						}
						else{
							goto re_showfile;
						} 
						//break;
					}
				} 
					
			}		
			else if(keysdown & (KEY_START)  ) 
			{
				if(page_num==SD_list){//only work on sd list								
					if(key_L)
					{
						if(LauncherNavigationFileIndex(show_offset + file_select, folder_total, game_total_SD) >= 0){
							SD_list_L_START(show_offset,file_select,folder_total);
							p_folder_select_show_offset[folder_select] = show_offset;
							p_folder_select_file_select[folder_select] = file_select;
							goto refind_file;	
						}				
					}
					else
					{
						start_origin = page_num;
						start_selection = 1;
						if(air_start_enabled) page_num = START_PAGE;
						goto re_showfile;
					}

				}
				else if(page_num == NOR_list)
				{
					if(key_L)
					{
						Read_NOR_FAT_info();
						Show_NOR_fat_use();
					}
					else
					{
						start_origin = page_num;
						start_selection = 2;
						if(air_start_enabled) page_num = START_PAGE;
					}
					goto re_showfile;
				}
			}
				
			ShowTime(page_num,page_mode);
		}	//2
	}
}
//---------------------------------------------------------------
void Boot_NOR_game(u32 show_offset,	u32 file_select,u32 key_L)
{
	//TCHAR savfilename[100];	
	TCHAR *pfilename;
	u32 gamefilesize=0;
	BYTE SAVEMODE; 
	BYTE error_num;
	u32 res;
	u8 is_EMU;
	
	Clear(0, 0, 240, 160, gl_color_cheat_black, 1);
	DrawHZText12(gl_Loading,0,(240-strlen(gl_Loading)*6)/2,74, gl_color_text,1);

	init_FAT_table();		
	
	res = f_mkdir(SAVER_FOLDER);//"/SAVER"
	if((res != FR_OK) && (res != FR_EXIST)){
		error_num = 2;
		Show_error_num(error_num);
		return;
	}
		
	//boot nor game 
	pfilename = pNorFS[show_offset+file_select].filename;
	gamefilesize = pNorFS[show_offset+file_select].filesize;
	SAVEMODE = pNorFS[show_offset+file_select].savemode;	
	is_EMU = pNorFS[show_offset+file_select].reserved1;
	
	ShowbootProgress(gl_check_sav);				
	//memcpy(savfilename,pfilename,100);
	error_num = Process_savefile(is_EMU,pfilename,gamefilesize,SAVEMODE);
	if(error_num != 0){
		Show_error_num(error_num);
		return;
	}
	if(is_EMU >= 3)
	{
		FILINFO pinfo;
		u32 target_size = pNorFS[show_offset+file_select].have_RTS |
			((u32)pNorFS[show_offset+file_select].reserved2 << 16);
		if(is_EMU == 3)
		{
			if((pocketnes_lz[0] & 0xFF) == 0x10)
			{
				u32 cmdsize = Air_AlignUp(pocketnes_lz[0] >> 8, 4);
				Air_PogoShellArguments("nes.gba", pfilename, NULL, cmdsize, target_size,
					Air_AlignUp(cmdsize + target_size, 0x8000), NULL);
			}
		}
		else if(is_EMU == 8)
		{
			if((image_lz[0] & 0xFF) == 0x10)
			{
				u32 cmdsize = Air_AlignUp(image_lz[0] >> 8, 4);
				Air_PogoShellArguments("img.gba", pfilename, NULL, cmdsize, target_size,
					Air_AlignUp(cmdsize + target_size, 0x8000), NULL);
			}
		}
		else if(is_EMU == 9)
		{
			if((a26_lz[0] & 0xFF) == 0x10)
			{
				u32 cmdsize = Air_AlignUp(a26_lz[0] >> 8, 4);
				Air_PogoShellArguments("a26.gba", pfilename, NULL, cmdsize, target_size,
					Air_AlignUp(cmdsize + target_size, 0x8000), NULL);
			}
		}
		else if(is_EMU == 10)
		{
			if((pceadvance_lz[0] & 0xFF) == 0x10)
			{
				u32 cmdsize = Air_AlignUp(pceadvance_lz[0] >> 8, 4);
				Air_PogoShellArguments("pce.gba", pfilename, NULL, cmdsize, target_size,
					Air_AlignUp(cmdsize + target_size, 0x8000), NULL);
			}
		}
		else if(is_EMU == 11)
		{
			if((gbavid_lz[0] & 0xFF) == 0x10)
			{
				u32 cmdsize = Air_AlignUp(gbavid_lz[0] >> 8, 4);
				Air_PogoShellArguments("agv.gba", pfilename, NULL, cmdsize, target_size,
					Air_AlignUp(cmdsize + target_size, 0x8000), NULL);
			}
		}
		else if(is_EMU == 12)
		{
			if((s8gba_lz[0] & 0xFF) == 0x10)
			{
				u32 cmdsize = Air_AlignUp(s8gba_lz[0] >> 8, 4);
				Air_PogoShellArguments("s8gba.gba", pfilename, NULL, cmdsize, target_size,
					Air_AlignUp(cmdsize + target_size, 0x8000), NULL);
			}
		}
		else if(is_EMU == 13)
		{
			if((gbamp3_lz[0] & 0xFF) == 0x10)
			{
				u32 cmdsize = Air_AlignUp(gbamp3_lz[0] >> 8, 4);
				Air_PogoShellArguments("mp3.gba", pfilename, NULL, cmdsize, target_size,
					Air_AlignUp(cmdsize + target_size, 0x8000), NULL);
			}
		}
		else if(is_EMU == 15)
		{
			if((gbatxt_lz[0] & 0xFF) == 0x10)
			{
				u32 cmdsize = Air_AlignUp(gbatxt_lz[0] >> 8, 4);
				Air_PogoShellArguments("txt.gba", pfilename, NULL, cmdsize, target_size,
					Air_AlignUp(cmdsize + target_size, 0x8000), NULL);
			}
		}
		else if(Check_file_type(pfilename) >= 4 && f_stat(air_plugin, &pinfo) == FR_OK)
		{
			u32 cmdsize = Air_AlignUp(pinfo.fsize, 4);
			const char *cmdname = strrchr(air_plugin, '/');
			Air_PogoShellArguments(cmdname ? cmdname + 1 : air_plugin, pfilename, NULL,
				cmdsize, target_size,
				Air_AlignUp(cmdsize + target_size, 0x8000), NULL);
		}
	}
	
	FAT_table_buffer[0x1F4/4] = SET_PARAMETER_MODE;
	Send_FATbuffer(FAT_table_buffer,1); //only RTS FAT and some parameter
	SetRompageWithHardReset(pNorFS[show_offset+file_select].rompage,key_L);
	while(1);	
}
//---------------------------------------------------------------
u8 FRAM_save_op(u8 OP)
{
	u32 res;
	u32 savefilesize=0;	
	TCHAR savfilename[100];
	u32 strlen8;

	TCHAR *pfilename;
	BYTE SAVEMODE; 	

	res = f_mkdir(SAVER_FOLDER);//"/SAVER"
	if((res != FR_OK) && (res != FR_EXIST)){
		return 2;
	}		
	res=f_chdir(SAVER_FOLDER);	
	if(res != FR_OK){
		return 2;
	}
	
	pfilename = pNorFS[0].filename;
	SAVEMODE = pNorFS[0].savemode;	
	
	memcpy(savfilename,pfilename,100);
	savfilename[99] = 0;
	strlen8 = strlen(savfilename);
	if(strlen8 < 4) return 2;			
	(savfilename)[strlen8-3] = 's';
	(savfilename)[strlen8-2] = 'a';
	(savfilename)[strlen8-1] = 'v';
		
	res = f_open(&gfile,savfilename, FA_OPEN_EXISTING);	
	
	if(OP == OP_LOAD){ //load to fram
		if(res == FR_OK)//have a old save file
		{
			f_close(&gfile);		
			Bank_Switching(0);
			res = Loadsavefile(savfilename);
			if(res == 1)
				DrawHZText12(gl_save_loaded,0,66,118-15,RGB(00,31,00),1);
			else
				DrawHZText12("Load failed",0,66,118-15,RGB(31,00,00),1);
		}	
		else {
			DrawHZText12(gl_file_noexist,0,66,118-15,RGB(31,00,00),1);			
		}	
		wait_btn();		
	}		
	else if(OP == OP_SAVE){ //bak fram save
		if(res == FR_OK)//have a old save file	
		{					
			f_close(&gfile);
			DrawHZText12(gl_file_exist,0,66,118-15,RGB(31,00,00),1);
			while(1){
				VBlankIntrWait();
				scanKeys();
				u16 keysdown  = keysDown();
				if (keysdown & KEY_A) {
					Draw_MenuPanel();//show menu pic
					Show_MENU_btn();															
					break;
				}
				else if(keysdown & KEY_B){
					return 0;
					//break;
				}
			}	
		}
		savefilesize = Get_savefilesize(SAVEMODE);
		if(Save_savefile(savfilename,savefilesize) == 1)
			DrawHZText12(gl_save_saved,0,66,118-15,RGB(00,31,00),1);
		else
			DrawHZText12("Save failed",0,66,118-15,RGB(31,00,00),1);
		wait_btn();											
	}	
	
	return 0;
	
}
//---------------------------------------------------------------
static inline int AirNorCatalogRemove(FM_NOR_FS entries[MAX_NOR],
	u32 *count, u32 index)
{
	if(!entries || !count || *count > MAX_NOR || index >= *count)
		return 0;

	for(u32 next = index + 1; next < *count; next++)
		entries[next - 1] = entries[next];
	memset(&entries[--(*count)], 0, sizeof(entries[0]));
	return 1;
}

static inline int AirNorCatalogPageRange(u32 page, u32 file_size,
	u32 *fat_start, u32 *page_count)
{
	const u32 first_page = First_game_address >> 17;
	const u32 end_page = NOR_end_address >> 17;
	if(!fat_start || !page_count || page < first_page || page >= end_page ||
		!file_size || (file_size & 0x1ffff))
		return 0;

	u32 start = page - first_page;
	u32 count = file_size >> 17;
	if(!count || start >= NOR_FAT_SIZE || count > NOR_FAT_SIZE - start ||
		count > end_page - page)
		return 0;
	*fat_start = start;
	*page_count = count;
	return 1;
}

static inline int AirNorCatalogPagesAllocated(const u8 *fat,
	u32 start, u32 count)
{
	if(!fat || !count || start >= NOR_FAT_SIZE ||
		count > NOR_FAT_SIZE - start)
		return 0;
	for(u32 page = 0; page < count; page++)
		if(fat[start + page] != 0xff)
			return 0;
	return 1;
}

static int AirNorCatalogResetAfterFormat(u32 format_confirmed)
{
	if(!format_confirmed)
		return 0;

	memset(pNorFS, 0, sizeof(FM_NOR_FS) * MAX_NOR);
	memset(NOR_FAT_buffer, 0, NOR_FAT_SIZE);
	game_total_NOR = 0;
	Save_NORgame_info((u16*)pNorFS, sizeof(FM_NOR_FS) * MAX_NOR);
	Save_NOR_FAT_info();
	return 1;
}

u8 NOR_list_MENU(u32 show_offset,	u32 file_select)
{
	//u32 res;
	u32 MENU_max;
	u32 MENU_line=0;
	u32 re_menu=1;
	u16 keysdown;
	u16 keysup;
	u16 keys_released;

	//TCHAR *pfilename;

	u32 key_L=0;
	u8 error_num;
	u32 selected_index;

	if(show_offset > 0xffffffffUL - file_select)
	{
		Show_error_num(1);
		return 0;
	}
	selected_index = show_offset + file_select;
	if(game_total_NOR == 0 || game_total_NOR > MAX_NOR ||
		selected_index >= game_total_NOR)
	{
		Show_error_num(1);
		return 0;
	}

	if(selected_index==0){
		MENU_max = 4;	//first game	
	}
	else{
		MENU_max = 2;		
	}
	Draw_MenuPanel();//show menu pic		
	Show_MENU_btn();			
	while(1)//3
	{
		if(re_menu)
		{				
			Show_MENU(MENU_line,NOR_list, 0,0,0,(selected_index==0));								
		}
		VBlankIntrWait();
		
    re_menu=0;
		scanKeys();
		keysdown  = keysDown();
		keysup  = keysUp();

		if (keysdown & KEY_DOWN) {
			if (MENU_line < MENU_max) {
       	MENU_line++;
        re_menu=1;
			}
			else if(MENU_line == MENU_max){
        MENU_line=0;
        re_menu=1;	
			}
		}
		else if(keysdown & KEY_UP)
		{
			if (MENU_line ) {
				MENU_line--;
				re_menu=1;
			}
			else if(MENU_line == 0){
				MENU_line=MENU_max;
				re_menu=1;
			}
		}
		else if(keysup & KEY_B)
		{
			return 0;
		}
		else if(keysdown & KEY_L)
		{
			key_L = 1;	
		}
		/*else if(keys_released & KEY_L)
		{
			key_L = 0;
		}*/
		else if(keysdown & KEY_A)
		{
    	if(MENU_line==0){//boot to NOR.page
				Boot_NOR_game(show_offset,file_select,key_L);
			}
			else if(MENU_line==1){
				//delete lastest geme
				/*if(show_offset+file_select+1 == game_total_NOR){
					Block_Erase(gl_norOffset-pNorFS[show_offset+file_select].filesize);
				}
				else{
					DrawHZText12(gl_lastest_game,0,66,118-15,gl_color_delete_geme,1);	
					wait_btn();
				}*/
				u32 thisgame_page = pNorFS[selected_index].rompage;
				u32 startpage;
				u32 pagesize;
				if(!AirNorCatalogPageRange(thisgame_page,
					pNorFS[selected_index].filesize, &startpage, &pagesize))
				{
					Show_error_num(1);
					return 0;
				}
				if(!AirNorCatalogPagesAllocated(NOR_FAT_buffer, startpage, pagesize))
				{
					Show_error_num(1);
					return 0;
				}

				if(!Block_Erase(thisgame_page << 17))
				{
					Show_error_num(1);
					return 0;
				}

				if(!AirNorCatalogRemove(pNorFS, &game_total_NOR, selected_index))
				{
					Show_error_num(1);
					return 0;
				}
				for(u32 page = 0; page < pagesize; page++)
					NOR_FAT_buffer[startpage + page] = 0x00;

				Save_NORgame_info((u16*)pNorFS,sizeof(FM_NOR_FS)*MAX_NOR);
				
				Save_NOR_FAT_info();
				
				return 1;	
			}
			else if(MENU_line==2){ //
				if(!AirNorCatalogResetAfterFormat(FormatNor()))
					return 0;
				return 1;				
			}
			else if(MENU_line==3){ //load save data to FARM
				
				error_num = FRAM_save_op(OP_LOAD);
				if(error_num != 0){
					Show_error_num(error_num);
				}				
				return 0;
			}
			else{//save FRAM data
				error_num = FRAM_save_op(OP_SAVE);
				if(error_num != 0){
					Show_error_num(error_num);
				}				
				return 0;			
			}
		}
		/*else if(keysdown & (KEY_START) ) 
		{
			Screenshot();	
		}*/
		ShowTime(NOR_list,0);
	}	//3
	
	return 0;
}
//---------------------------------------------------------------
void Show_NOR_FULL(void)
{
	Clear(0,160-15,200,15,gl_color_cheat_black,1);
	DrawHZText12(gl_NOR_full,0,0,160-15, gl_color_NORFULL,1);//"NOR FULL!"
	wait_btn();
}
//---------------------------------------------------------------
u8 SD_list_MENU(u32 show_offset, u32 file_select)
{
	u32 res;
	u8 Save_num=0;//save tpye: auto
	u8 old_Save_num=0;		
	u32 havecht;	
	u32 MENU_line=0;
	u32 re_menu=1;
	u32 MENU_max;			
	u32 is_EMU;
	//u32 continue_MENU = 0;
	u16 keysdown;
	u16 keysup;

	u8 error_num;
	//u32 page_mode;
	//TCHAR savfilename[100];	
	BYTE SAVEMODE;
	TCHAR *pfilename = File_io_name(&pFilename_buffer[show_offset + file_select - folder_total]);

	is_EMU=Check_file_type(pfilename);
	gl_cheat_count = 0; /* no carry-over from the previous game's menu */
	if(is_EMU == 0xff) //can not boot (a /SYSTEM/PLUG txt plugin returns 4-7 instead of built-in type 15)
	{
		return 0;
	}							
	else if(is_EMU)
	{
		havecht = 0;
		Save_num = 0xF;
		MENU_max = 0;
		MENU_line = 0;
		goto air_sd_load_file; /* DE loads emulator files without a menu. */
	}
	else{ //gba file
		res=f_chdir(currentpath);//can open  re list game
		havecht = Check_cheat_file(pfilename);	
		old_Save_num = Check_mde_file(pfilename);	
		Save_num	= old_Save_num;
		MENU_max = 2 + ((gl_cheat_on==1)? ((havecht>0)?1:0):0) ;
		if(air_boot_mode == 1 || air_boot_mode == 2)
		{ MENU_line = air_boot_mode - 1; goto air_sd_load_file; }			
	}
		
re_show_menu:
	Draw_MenuPanel();//show menu pic		
	Show_MENU_btn();			
	while(1)//3
	{
		if(re_menu)
		{				
			Show_MENU(MENU_line,SD_list, ((havecht>0)?1:0),Save_num,is_EMU,(show_offset+file_select==0));								
		}
		VBlankIntrWait();
		
    re_menu=0;
		scanKeys();
		keysdown  = keysDown();
		keysup  = keysUp();

		if (keysdown & KEY_DOWN) {
			if (MENU_line < MENU_max) {
       	MENU_line++;
        re_menu=1;
			}
			else if(MENU_line == MENU_max){
        MENU_line=0;
        re_menu=1;	
			}
		}
		else if(keysdown & KEY_UP)
		{
			if (MENU_line ) {
				MENU_line--;
				re_menu=1;
			}
			else if(MENU_line == 0){
				MENU_line=MENU_max;
				re_menu=1;
			}
		}
		else if(keysup & KEY_B)
		{
			gl_cheat_count = 0;
			f_chdir(currentpath);//return to old folder
			return 0;
		}
		else if(keysdown & KEY_LEFT)
		{
			if(MENU_line==2){//save type
				if(Save_num){
					Save_num--;
					re_menu=1;
					Draw_MenuPanel();//show menu pic
					Show_MENU_btn();
				}
			}
		}
		else if(keysdown & KEY_RIGHT)
		{
			if(MENU_line==2){//save type
				if(Save_num<5){
					Save_num++;	
					re_menu=1;
					Draw_MenuPanel();//show menu pic
					Show_MENU_btn();
				}
			}
		}	
		else if(keysdown & KEY_A)
		{
			if(MENU_line==1){//check switch
				if((gl_reset_on/* |  gl_rts_on| gl_sleep_on*/| gl_cheat_on) == 0)	{
				 //do nothing
				}
				else break;
			}
			else if(MENU_line==3){
				//open cht file
				Open_cht_file(pfilename,havecht);	
				re_menu=1;
				MENU_line=1;
				goto re_show_menu;	
			}
			else if(MENU_line==2){//save type
				// do nothing
			}
			else{ //MENU_line==0   load to NOR
				break;
			}
			
		}
		ShowTime(SD_list,0);
	}	//3

Save_Standalone_view_option(AIR_SETTING_LASTLAUNCHMODE, MENU_line == 1 ? "Addon" : "Clean");
	air_last_launch_addon = MENU_line == 1;
air_sd_load_file:
	Clear(0, 0, 240, 160, gl_color_cheat_black, 1);
	DrawHZText12(gl_Loading,0,(240-strlen(gl_Loading)*6)/2,74, gl_color_text,1);

	u32 gamefilesize=0;
	//u32 savefilesize=0;		
	u32 ret;
	//u32 have_pat=0;
	
	init_FAT_table();		
			
	//Load to NOR 

	f_chdir(currentpath);//return to game folder	
	res = f_open(&gfile, pfilename, FA_READ);
	if(res == FR_OK)			{
		f_lseek(&gfile, 0xAC);
		f_read(&gfile, GAMECODE, 4, (UINT *)&ret);			
		gamefilesize = f_size(&gfile);
		f_close(&gfile);
	}
	else{
		memset(GAMECODE,'F',4);
	}	
	//check
	
	SAVEMODE = Get_saveMODE(Save_num,gamefilesize);			
				
	if(is_EMU) // emu game
	{			
		ShowbootProgress(gl_loading_game);	
		f_chdir(currentpath);//return to game folder
		
	  FAT_table_buffer[0x1F4/4] = SET_PARAMETER_MODE;
		Send_FATbuffer(FAT_table_buffer,1);	
		res = (is_EMU >= 4 && is_EMU < 8) ? LoadPlugin2NOR(pfilename, is_EMU) : LoadEMU2NOR(pfilename,gl_norOffset,is_EMU);
		if(res==0)
		{
			Make_recently_play_file(currentpath, pfilename);
		}
		else if(res==2)
		{
			Show_NOR_FULL();
		}
		else {
			Show_error_num(1);
		}
		//SetRompageWithHardReset(0x200,key_L);
		return 2; //return NOR list
	}		
	else {	//gba file
		if(old_Save_num != Save_num){
			error_num = Make_mde_file(pfilename,Save_num);
			if(error_num == 2){
				Show_error_num(error_num);
				return 0;
			}
		}
		
		f_chdir(currentpath);//return to game folder
		res = Check_game_RTS_FAT(pfilename,1);//game FAT
		if(res == 0xffffffff){
			error_num = 1;
			Show_error_num(error_num);
			return 0;
		}
  	switch(MENU_line){
	    case 0://WRITE TO NOR CLEAN    	   	
	    	f_chdir(currentpath);//return to game folder
				res = Loadfile2NOR(pfilename, gl_norOffset,0x0,SAVEMODE);
				if(res==0)//ok
				{
					if(gl_norOffset == First_game_address)//first game need set saveMODE
					{
						Set_saveMODE(SAVEMODE);
					}
					Make_recently_play_file(currentpath, pfilename);
					return 2;
				}
				else if(res==2)
				{
					Show_NOR_FULL();
					return 1;
				}
				else if(res==3)
				{
					Show_error_num(1);
					return 1;
				}
	    	break;
	    case 1://WRITE TO NOR ADDON
	    	gl_reset_on = Read_SET_info(address_v_reset);
				gl_cheat_on = Read_SET_info(address_v_cheat);
														
				f_chdir(currentpath);//return to game folder	
				u32 needpatch = 0;
				if((gl_reset_on==1) || (gl_cheat_on==1))		    	
	    	{      				
					//get the location of the patch
					res = f_open(&gfile,pfilename, FA_READ);	
					if(res==FR_OK){
						f_lseek(&gfile, (gamefilesize-1)&0xFFFE0000);
						f_read(&gfile, pReadCache, 0x20000, (UINT*)&ret);
						f_close(&gfile);
						SetTrimSize(pReadCache,gamefilesize,0x20000,0x1,SAVEMODE);
					}
					needpatch = 1;
				}
				res = Loadfile2NOR(pfilename, gl_norOffset,needpatch,SAVEMODE);
				if(res==0)
				{
					if(gl_norOffset == First_game_address)//first game need set saveMODE
					{
						Set_saveMODE(SAVEMODE);
					}
					Make_recently_play_file(currentpath, pfilename);
					return 2;
				}	
				else if(res==2)
				{
					Show_NOR_FULL();
					return 0;
				}
				else if(res==3)
				{
					Show_error_num(1);
					return 0;
				}
	    	break;
	    default:
	    	break;
	  }
	}	
	return 0;
}