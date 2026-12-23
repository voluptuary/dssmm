/* DSSMM modification to SuperFW (GPL-3.0-or-later), 2026-12-04: validate and close
 * the reopened update image before erase, and bound the staged tail. */
/*
 * DSSMM modification to SuperFW (GPL-3.0-or-later), 2026-12-03:
 * Adds the themed pending-save screen, ROM-option arrows and recent carousels;
 * shifts pending-save artwork down 5 pixels, stabilizes GBA launch paths before
 * recent-list reordering, and routes 128KiB Flash saves through recovery.
 *
 * Original project: SuperFW by David Guillen Fandos, GPL-3.0-or-later.
 * DSSMM modification: flush pending saves before the SRAM diagnostic overwrites
 * cartridge SRAM (2026-12-02).
 */
/*
 * Copyright (C) 2024 David Guillen Fandos <david@davidgf.net>
 *
 * This program is free software: you can redistribute it and/or
 * modify it under the terms of the GNU General Public License as
 * published by the Free Software Foundation, either version 3 of the
 * License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.	 See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see
 * <http://www.gnu.org/licenses/>.
 */

#include <string.h>

#include "compiler.h"
#include "gbahw.h"
#include "patchengine.h"
#include "fatfs/ff.h"
#include "common.h"
#include "settings.h"
#include "menu_workspace.h"
#include "loader_layout.h"
#include "artwork_file.h"
#include "browser_carousel.h"
#include "browser_motion.h"
#include "dssmm_background.h"
#include "update_unlock.h"
#include "util.h"
#include "utf_util.h"
#include "fonts/font_render.h"
#include "nanoprintf.h"
#include "messages.h"
#include "save.h"
#include "cheats.h"
#include "ingame.h"
#include "emu.h"
#include "recent.h"
#include "favourite.h"
#include "key_gestures.h"
#include "flash_mgr.h"
#include "flash.h"
#include "sha256.h"
#include "supercard_driver.h"

#include "res/icons.h"
#include "res/icon-gamegear.h"
#include "res/icon-pce.h"
#include "res/icon-ngp.h"
#include "res/icon-ngpc.h"
#include "res/icon-a26.h"
#include "res/icon-video.h"
#include "res/icon-image.h"
#include "res/icon-sg.h"
#include "res/icon-sc.h"
#include "res/icon-col.h"
#include "res/icon-music.h"
#ifdef DSSMM_SFXD_NOSTARTUP
#include "res/sfx-de-nostartup.h"
#else
#include "res/sfx-de.h"
#endif
#include "res/logo.h"
#include "res/dssmm-panel.h"

extern t_card_info sd_info;
extern bool fastew;
extern bool slowsd;

enum {
  MENUTAB_RECENT,        // Browses recently loaded ROMs (can be disabled / hidden)
  MENUTAB_ROMBROWSE,     // Browses ROMs and launches games.
  #ifdef SUPPORT_NORGAMES
  MENUTAB_NORBROWSE,     // Browses Flash games and launches them.
  #endif
  MENUTAB_SETTINGS,      // General settings / defaults
  MENUTAB_UILANG,        // UI / Language settings
  MENUTAB_VIEWOPTS,      // DE-parity View options sub-pane
  MENUTAB_TOOLS,         // Tools (advaned menu)
  MENUTAB_INFO,          // Info / About / Updater?
  MENUTAB_MAX,
};

#define ANIM_INITIAL_WAIT     128    // Intial wait (in anim cycles)

#define KEY_REPEAT_INITIAL    384    // Initial wait for key repeat
#define KEY_REPEAT_MID        160    // Next key presses
#define KEY_REPEAT_FAST        96    // End speed
#define KEY_REPEAT_CNT1         5

enum {
  POPUP_NONE,
  POPUP_GBA_LOAD,              // Load a GBA ROM
  POPUP_SAVFILE,               // Load/Store a SAV file
  POPUP_FWFLASH,               // Flash a new firmware image
  POPUP_FILE_MGR,              // Write ROM to flash, delete, hide/unhide...
#ifdef SUPPORT_NORGAMES
  POPUP_GBA_NORWRITE,          // Write a GBA ROM to NOR
  POPUP_GBA_NORLOAD,           // Launch a NOR game
#endif
};

/* List rows start below the 19px top bar. SD/NOR lists show 7 rows so the
   last row clears the y=144 bottom bar; Recents has no bottom bar and
   keeps 8 rows. */
#define BROWSER_ROWS                 7
#define BROWSER_ROW_TOP              20
#define RECENT_ROWS                  8
#define RECENT_ROW_TOP               20
#define NORGAMES_ROWS                7
#define NOR_ROW_TOP                  20

// First entries reserved for the logo palette.
#define FG_COLOR         16
#define BG_COLOR         17
#define FT_COLOR         18
#define HI_COLOR         19
#define TOP_BG          246
#define TOP_TEXT        247
#define TOP_SELECT      255
#define SELECTED_TEXT   236
#define IGM_PAL_FG      240
#define IGM_PAL_BG      241
#define IGM_PAL_HI      242
#define IGM_PAL_SH      243
#define IGM_PAL_BL      244
#define IGM_PAL_FONT    (240+IGM_FONT_PALETTE_SLOT)
#define SEL_COLOR       255

#define FLASH_GO_KEYS          (KEY_BUTTUP|KEY_BUTTL|KEY_BUTTR)

enum {
  UiSetTheme = 0,
  UiSetArtwork,
  UiSetView,
  UiSetViewOptions,
  UiSetLang,
  UiSetRect,
  UiSetASpd,
  UiSetHid,
  UiSetAccent,
  UiSetTopBar,
  UiSetClean,
  UiSetClock,
  UiSetWrap,
  UiSetArtPos,
  UiSetListFolders,
  UiSetSideSize,
  UiSetArtBorder,
  UiSetRounded,
  UiSetBootTo,
  UiSetAnimations,
  UiSetStartScreen,
  UiSetVertSide,
  UiSetHorizSide,
  UiSetSounds,
  UiSetBootMode,
  UiSetQuickStart,
  UiSetLastLaunch,
  UiSetTimeSettings,
  UiSetLoadStyle,
  UiSetSave, /* retired sentinel; no selectable Save action */
  UiSetMAX = UiSetLoadStyle,
};

enum {
  ToolsSDRAMTest = 0,
  ToolsSRAMTest,
  ToolsBatteryTest,
  ToolsSDBench,
  ToolsFlashBak,
  #ifdef SUPPORT_NORGAMES
  ToolsFlashClr,
  #endif
  ToolsMAX,
};

enum {
  SettTitle1 = 0,
  SettHotkey,
  SettBootType,
  SettFastSD,
  #ifdef SUPPORT_NORGAMES
  SettVerifyNOR,
  #endif
  SettFastEWRAM,
  SettSaveBkp,
  SettCheatEn,
  SettTitle2,
  DefsPatchEng,
  DefsGamMenu,
  DefsRTCEnb,
  DefsRTCVal,
  DefsRTCSpeed,
  DefsLoadPol,
  DefsSavePol,
  DefsPrefDS,
  SettSave, /* retired sentinel; no selectable Save action */
  SettMAX = SettSave
};

enum {
  DefsSave     = 4,
  DefsMAX      = 4,
};

enum {
  GbaLoadPopInfo  = 0,
  GbaLoadPopLoadS = 1,
  GbaLoadPopPatch = 2,
  GbaLoadCNT      = 3,

  GbaNorWrPatch   = 1,
  GbaNorWrCNT     = 2,

  GbaNorLoad      = 1,
  GbaNorLoadCNT   = 2,
};

enum {
  GBAInfoCNT   = 1,
  GBALoadButt  = 0,

  GBALdSetCNT    = 5,
  GBALdSetLoadP  = 0,
  GBALdSetSaveP  = 1,
  GBALdSetRTC    = 2,
  GBALdSetCheats = 3,
  GBALdRemember  = 4,

  GBAPatchCNT  = 5,
  GBALoadPatch = 0,
  GBASavePatch = 1,
  GBAInGameMen = 2,
  GBARTCPatch  = 3,
  GBAPatchGen  = 4,
};

enum {
  SaveWrite  = 0,
  SavLoad    = 1,
  SavClear   = 2,
  SavQuit    = 3,
  SavMAX     = 3,
};

enum {
  FlashingReady    = 0,
  FlashingLoading  = 1,
  FlashingChecking = 2,
  FlashingErasing  = 3,
  FlashingWriting  = 4,
};

enum {
  FiMgrDelete,
  FiMgrHide,
#ifdef SUPPORT_NORGAMES
  FiMgrWriteNOR,
#endif
  FiMgrCNT
};

typedef struct {
  // ROM information
  char romfn[MAX_FN_LEN];             // File to load/write
  uint32_t romfs;                     // File ROM size
  char gcode[5];                      // ASCII sanitized game code.
  t_rom_header romh;                  // ROM header (for info purposes)
  // Patching info
  t_patch patches_datab;              // Loaded patches (from DB)
  t_patch patches_cache;              // Loaded patches (from patch engine's cache)
  bool patches_datab_found;           // Whether we had a patch match in the database
  bool patches_cache_found;           // Same but for the patch cache
  // Patching configuration
  t_patch_policy patch_type;          // Patching type
  bool use_dsaving;                   // Whether we use direct-saving mode
  bool ingame_menu_enabled;           // Enable the in-game menu.
  bool rtc_patch_enabled;             // Patch for RTC workarounds.
} t_load_gba_info;

typedef struct {
  // Save read/write policies and info
  t_sram_load_policy sram_load_type;  // SRAM loading policy
  t_sram_save_policy sram_save_type;  // SRAM auto-saving policy
  char savefn[MAX_FN_LEN];            // Save file path.
  bool savefile_found;                // Whether there's a .sav file.
  // RTC config
  uint32_t rtcval;                    // Initial RTC value.
  // Cheats policy
  bool use_cheats;                    // Whether we want to load cheats to use them.
  bool cheats_found;                  // Whether there's a cheats file (not parsed tho!)
  unsigned cheats_size;               // Size of the cheat buffer
  char cheatsfn[MAX_FN_LEN];          // Cheats file path.
} t_load_gba_lcfg;

typedef void (*t_mrender_fn)(volatile uint8_t *frame);
typedef void (*t_mkeyupd_fn)(unsigned newkeys);

// Info and state for the menu tab
static struct {
  uint8_t menu_tab;

  unsigned anim_state;            // Animation (text rotation) status.

  // Recent ROMs state
  struct {
    int selector;                 // Pointed file offset
    int seloff;                   // Entry at the top of the list
    int maxentries;               // Total file/dir count in current dir
  } recent;

  // ROM browser state
  struct {
    char cpath[MAX_FN_LEN];       // Current path
    int selector;                 // Pointed file offset
    int seloff;                   // Entry at the top of the list
    int filecount;                // Total file/dir count in current dir (unfiltered)
    int dispentries;              // Maximum number of visible entries (filtered)
    uint16_t selhist[16];         // History of directory offsets
  } browser;

  // Flash ROM browser state
  struct {
    int selector;                 // Pointed file offset
    int seloff;                   // Entry at the top of the list
    uint8_t maxentries;           // Total file/dir count in current dir
    uint8_t usedblks, freeblks;   // NOR usage info
  } fbrowser;

  // UI settings
  struct {
    int selector;                 // Pointed option
    int seloff;                   // First visible option
  } uiset;

  // Main settings
  struct {
    int selector;                 // Pointed option
  } set;

  // Tools menu
  struct {
    int selector;                 // Render panel
  } tools;

  // Info/About menu
  struct {
    int selector;                 // Render panel
    char tstr[64];                // Temp message render
  } info;
} smenu;

/* Start/settings navigation is independent of native tab numbering. */
#ifdef DSSMM_HELP_CATEGORY
#define LAUNCHER_CATEGORY_COUNT 6
#else
#define LAUNCHER_CATEGORY_COUNT 5
#endif
static uint8_t launcher_page,launcher_selected=1,launcher_category,launcher_settings_group,launcher_browser_panel=1;
#ifdef DSSMM_HELP_CATEGORY
static uint8_t launcher_help_topic;
#endif
static bool launcher_valid[2];
typedef struct { int16_t x,y,w,h; } t_start_rect;
static struct { t_start_rect from,to; unsigned start; bool active; } launcher_motion;
static struct { int16_t from_y,to_y; unsigned start; bool active; } settings_motion;
static struct { int16_t from_y,to_y; unsigned start; bool active; } interface_motion;
#ifdef DSSMM_HELP_CATEGORY
static struct { int16_t from_y,to_y; unsigned start; bool active; } help_motion;
#endif
static unsigned ui_return_selector;
static struct { int16_t from_y,to_y; unsigned start; bool active; } set_motion;
static struct { int16_t from_y,to_y; unsigned start; bool active; } tools_motion;
static bool restart_required;
static bool recent_dirty;
/* DE hold/double-tap events and the shared favourites list. */
#define KEY_START_LONG    0x8000
#define KEY_SELECT_DOUBLE 0x4000
#ifdef DSSMM_FAVOURITES
static t_favourites favourites __attribute__((section(".sbss"),aligned(4)));
#endif
static void launcher_invalidate(void) {launcher_valid[0]=launcher_valid[1]=false;}
unsigned insert_recent_fn(t_rentry *rentries, unsigned rcount, const char *fn, unsigned flags);

// Same but for popups.
static struct {
  const char *alert_msg;          // Extra pop-up message

  uint8_t pop_num;                // Current pop-up in display
  char submenu;                   // Which submenu tab we are in (if any)
  char selector;                  // Option selector (if any)
  unsigned anim;                  // Animation state

  // Pop up message (for whatever action). Allows returning to previous popup.
  struct {
    const char *message;
    const char *default_button;
    const char *confirm_button;
    void (*callback)(bool confirm);       // Function to call on "confirm".
    uint8_t option;                       // Selected button
    bool clear_popup_ok;                  // Whether any pop up must be cleared.
  } qpop;

  // RTC time set pop up, a bit special.
  struct {
    t_dec_date val;
    int selector;
    bool menu_clock;
    void (*callback)();                   // Function to call on "save"
  } rtcpop;

  union {
    // GBA launch ROM pop up menu
    struct {
      t_load_gba_info i;                  // ROM/Patch info and patch policy.
      t_load_gba_lcfg l;                  // ROM loading info and settings;
    } load;

    // Write GBA game to NOR memory
    struct {
      t_load_gba_info i;                  // ROM/Patch info and patch policy.
    } norwr;
    // Launch GBA game from NOR memory
    struct {
      t_load_gba_lcfg l;                  // ROM loading info and settings;
      const t_flash_game_entry *e;        // NOR game entry on RAM
    } norld;

    // Save file menu (.sav files)
    struct {
      char savfn[MAX_FN_LEN];             // SAV file to load/store/mangle
    } savopt;
    // Update menu (for .fw files)
    struct {
      char fn[MAX_FN_LEN];                // FW file to load and flash
      bool issfw;                         // The firmware is a superFW image.
      uint32_t superfw_ver;               // Reported FW version.
      uint32_t fw_size;                   // Size in bytes reported by stat.
      unsigned curr_state;                // Flashing FSM state.
    } update;

    // Not really a pop up, but used as "popup" data for menu questions.
    struct {
      char fn[MAX_FN_LEN];
      unsigned fs;
    } pdb_ld;
  } p;
} spop;

typedef struct {
  uint32_t filesize;
  uint16_t isdir;
  uint16_t attr;
  char fname[MAX_FN_LEN];
  uint16_t sortname[MAX_FN_LEN];       // Pre-decoded and sort-friendly name.
} t_centry;
_Static_assert (sizeof(t_centry) % 4 == 0, "t_centry must be word-friendly");

// Pointer to SDRAM, where we place some data:
//  - Scratch area 2MiB (for FW updates)
//  - File list order (~64KiB)
//  - File list filtered (~64KiB)
//  - Browser file information (~13MB)
//  - Recently played ROMs table (~64KiB)
//  - Font data (placed by the bootloader at the 15..16MB range)
// At the end of the SDRAM, ro-data can be loaded by the loader.
#define scratch_mem_size (2*1024*1024)
typedef struct {
  uint8_t scratch[scratch_mem_size];
  t_centry *fileorder[BROWSER_MAXFN_CNT];
  t_centry *filefilter[BROWSER_MAXFN_CNT];
  t_centry fentries[BROWSER_MAXFN_CNT];
  t_rentry rentries[RECENT_MAXFN_CNT];
  t_reg_entry_max nordata;
  struct {
    uint16_t pixels[ARTWORK_MAX_PIXELS / 2];
  } carousel_art[ARTWORK_CACHE_SLOTS];
  uint16_t artwork_pixels[ARTWORK_MAX_PIXELS / 2];
  uint8_t artwork_bmp_buffer[ARTWORK_BMP_MAX_SIZE] __attribute__((aligned(4)));
} t_sdram_state;

/* Fixed work buffers live in the SDRAM gap between the state and the font
   base (0x08E80000). The asserts keep every region from overlapping. */
#define MENU_SFX_BOUNCE_ADDR   0x08E20000u
#define CAROUSEL_BG_CACHE_ADDR 0x08E40000u
#define MENU_SFXD_RAM_ADDR     0x08E4A000u
_Static_assert (sizeof(t_sdram_state) <= MENU_SFX_BOUNCE_ADDR - 0x08000000,
                "SDRAM state overlaps the SFX bounce buffer");
_Static_assert (MENU_SFX_BOUNCE_ADDR + 0x20000 <= CAROUSEL_BG_CACHE_ADDR,
                "SFX bounce buffer overlaps the carousel background cache");
_Static_assert (CAROUSEL_BG_CACHE_ADDR + 240 * 160 <= MENU_SFXD_RAM_ADDR,
                "Carousel background cache overlaps the SFXD bank");
_Static_assert (MENU_SFXD_RAM_ADDR + 0x10000 <= 0x08E80000,
                "SFXD bank overlaps the font partition");

t_sdram_state *sdr_state = (t_sdram_state*)0x08000000;
uint8_t *hiscratch = (uint8_t*)ROM_HISCRATCH_U8;

typedef struct {
  uint16_t x, y;
  unsigned tn;
} t_oamobj;

static bool enable_flashing = false;
static update_unlock_state update_unlock;
static uint16_t fresh_keys;
static unsigned framen = 0;
static unsigned objnum = 0;
/* Written before use each frame; keep pixel code and the full stack in IWRAM. */
static t_oamobj fobjs[64] __attribute__((section(".sbss"),aligned(4)));

#pragma GCC optimize ("Os")

unsigned lang_lookup(uint16_t code) {
  for (unsigned i = 0; i < LANG_COUNT; i++)
    if (lang_codes[i] == code)
      return i;

  return 0;  // Fallback to default (english)
}

static inline uint16_t curr_pressed_keys() {
  return REG_KEYINPUT ^ 0x3FF;
}

uint16_t lang_getcode() {
  return lang_codes[lang_id];
}

static inline bool isascii(char code) {
  // Abuse signed :D
  return code >= 32;
}

// Uses the FAT attribute and also the unix filename convention.
static inline bool ishidden(const t_centry *e) {
  return (e->attr & AM_HID) || e->fname[0] == '.';
}

bool is_superfw(const t_rom_header *h) {
  return !memcmp(&h->data[SUPERFW_COMMENT_DOFFSET], "SUPERFW~DAVIDGF", 16);
}

static int strcmp16(const uint16_t *a, const uint16_t *b) {
  while (*a && *a == *b) {
    a++;
    b++;
  }
  return *a - *b;
}

NOINLINE int filesort(const void *a, const void *b) {
  const t_centry *ca = *(t_centry**)a;
  const t_centry *cb = *(t_centry**)b;

  // Directories some up first.
  if (ca->isdir != cb->isdir)
    return cb->isdir - ca->isdir;

  // Other files are string-ordered
  return strcmp16(ca->sortname, cb->sortname);
}

NOINLINE int romsort(const void *a, const void *b) {
  const t_flash_game_entry *ca = (t_flash_game_entry*)a;
  const t_flash_game_entry *cb = (t_flash_game_entry*)b;

  return strcasecmp(&ca->game_name[ca->bnoffset], &cb->game_name[cb->bnoffset]);
}

enum progress_action {
  ProgressGame,ProgressEmulator,ProgressPrepareEmulator,ProgressSave,ProgressPrepareSave,
  ProgressPatches,ProgressBackup,ProgressRamTest,ProgressSdTest,ProgressNor
};
static enum progress_action progress_action;
static void render_progress_panel(volatile uint8_t *frame,unsigned done,unsigned total,enum progress_action action);

/* Callbacks retain a stable ABI for real loaders and native visual/ARM probes. */
__attribute__((noipa))
static void loadrom_progress(unsigned done,unsigned total) {
  render_progress_panel(&MEM_VRAM_U8[0xa000*framen],done,total,progress_action);
  dma_memset16(MEM_OAM,0,256);
  REG_DISPCNT=(REG_DISPCNT&~0x10)|(framen<<4);framen^=1;
}
static void loadpogo_progress(unsigned done,unsigned total) {
  progress_action=plugin_loading_game()?ProgressGame:ProgressEmulator;
  loadrom_progress(done,total);
}

static bool loadrom_progress_abort(unsigned done, unsigned total) {
  loadrom_progress(done, total);

  // Start aborts the native diagnostic.
  return ((~REG_KEYINPUT) & KEY_BUTTSTA);
}


bool generate_patches_progress(const char *fn, unsigned fs) {
  progress_action=ProgressPatches;
  FIL fd;
  if (f_open(&fd, fn, FA_READ) != FR_OK) return false;
  if (f_size(&fd) != fs) {f_close(&fd);return false;}

  t_patch_builder pb;
  patchengine_init(&pb, fs);
  const unsigned capacity = 8*1024*1024;
  const unsigned step = capacity - PATCH_SCAN_LOOKBEHIND - PATCH_SCAN_LOOKAHEAD;

  for (unsigned scan = 0; scan < fs; scan += step) {
    unsigned start = scan > PATCH_SCAN_LOOKBEHIND ? scan-PATCH_SCAN_LOOKBEHIND : 0;
    unsigned available = MIN(capacity, fs-start);
    unsigned begin = scan-start, count = MIN(step, fs-scan);
    if (f_lseek(&fd, start) != FR_OK) goto read_failed;
    for (unsigned j = 0; j < available; j += 4096) {
      UINT got;
      uint32_t tmp[4096/4];
      unsigned expected = MIN(sizeof(tmp), available-j);
      if (f_read(&fd, tmp, expected, &got) != FR_OK || got != expected) goto read_failed;
      unsigned padded = (expected+3)&~3u;
      memset((uint8_t*)tmp+expected, 0, padded-expected);
      set_supercard_mode(MAPPED_SDRAM, true, false);
      dma_memcpy32(&hiscratch[j], tmp, padded/4);
      set_supercard_mode(MAPPED_SDRAM, true, true);
      if (!(j & 0xffff)) loadrom_progress((scan*2+j)>>8, MAX(1,fs>>7));
    }
    void upd_pe_prog(unsigned progress) {
      loadrom_progress((scan*2+count+progress*4)>>8, MAX(1,fs>>7));
    }
    pb.rom_offset = start;
    set_supercard_mode(MAPPED_SDRAM, true, false);
    bool ok = patchengine_process_window((uint32_t*)hiscratch, available,
                                         begin, begin+count, &pb, upd_pe_prog);
    set_supercard_mode(MAPPED_SDRAM, true, true);
    if (!ok) goto read_failed;
  }
  if (f_close(&fd) != FR_OK) return false;
  patchengine_finalize(&pb);

  WRITE_LOG("Patch engine done. Found wcnt: %d save: %d (save mode: %d) irqh: %d rtc: %d",
            pb.p.wcnt_ops, pb.p.save_ops, pb.p.save_mode, pb.p.irqh_ops, pb.p.rtc_ops);

  // Proceed to write patches to their cache.
  return write_patches_cache(fn, &pb.p);

read_failed:
  f_close(&fd);
  return false;
}

bool dump_flashmem_backup() {
  progress_action=ProgressBackup;
  f_mkdir(SUPERFW_DIR);

  // Use a different file name to ensure we do not overwrite firmwares by
  // accident. This adds some minimal overhead.
  SHA256_State st;
  sha256_init(&st);

  FIL fd;
  FRESULT res = f_open(&fd, FLASHBACKUPTMP_FILEPATH, FA_WRITE | FA_CREATE_ALWAYS);
  if (res != FR_OK)
    return false;

  const unsigned fsize = flashinfo.size ? flashinfo.size : FW_MAX_SIZE_KB*1024;
  for (unsigned i = 0; i < fsize; i += 4*1024) {
    const uint8_t *faddr = (uint8_t*)(ROM_FLASHFIRMW_ADDR + i);

    uint32_t tmp[4096/4];
    set_supercard_mode(MAPPED_FIRMWARE, true, false);
    dma_memcpy32(tmp, faddr, 1024);
    set_supercard_mode(MAPPED_SDRAM, true, true);

    sha256_transform(&st, tmp, sizeof(tmp));

    UINT wrbytes;
    if (FR_OK != f_write(&fd, tmp, sizeof(tmp), &wrbytes) || wrbytes != sizeof(tmp)) {
      f_close(&fd);
      return false;
    }

    loadrom_progress(i >> 10, fsize >> 10);
  }

  if (f_close(&fd) != FR_OK)
    return false;

  // Calculate the final hash, use a hash prefix as the filename.
  uint8_t h256[32];
  sha256_finalize(&st, h256);

  char finalfn[64];
  npf_snprintf(finalfn, sizeof(finalfn), FLASHBACKUP_FILEPTRN,
               h256[0], h256[1], h256[2], h256[3]);
  if (f_rename(FLASHBACKUPTMP_FILEPATH, finalfn) != FR_OK)
    return false;

  return true;
}

#ifdef SUPPORT_NORGAMES
static bool gba_write_nor;
static bool nor_replace_games;
static void request_nor_write(void);
#endif

void patch_gen_callback(bool confirm);

void sram_battery_test_callback(bool confirm) {
  if (confirm) {
    unsigned error = flush_pending_saves_before_reuse();
    if (error) {
      spop.alert_msg = msgs[lang_id][error == ERR_SAVE_FLUSH_WRITEFAIL ?
        MSG_ERR_SAVEWR : MSG_ERR_SAVERD];
      return;
    }

    // Fill SRAM with some pseudorandom data to test later.
    sram_pseudo_fill();
    // Program a check on the next reboot!
    program_sram_check();

    spop.alert_msg = msgs[lang_id][MSG_SRAMTST_RDY];
  }
}


static const t_patch * get_game_patch(const t_load_gba_info *info) {
  return info->patch_type == PatchDatabase && info->patches_datab_found ? &info->patches_datab :
         info->patch_type == PatchEngine   && info->patches_cache_found ? &info->patches_cache : NULL;
}

bool ingame_menu_avail_sdram(const t_load_gba_info *info) {
  const t_patch *p = get_game_patch(info);
  uint32_t required;
  t_loader_layout layout;
  if (!loader_menu_size(ingame_menu_runtime_size,font_block_size(),spop.p.load.l.cheats_size,&required) ||
      !loader_plan(info->romfs,required,0,p?p->hole_addr:0,p?p->hole_size:0,&layout))
    return false;

  // Check if the patches exist and have proper IRQ support.
  return p && p->irqh_ops > 0;
}

bool ingame_menu_avail_flash(const t_load_gba_info *info) {
  const t_patch *p = get_game_patch(info);

  // Checks if the ROM is small enough so the last 4MiB block can be remapped.
  if (info->romfs > MAX_GBA_ROM_SIZE - NOR_BLOCK_SIZE) {
    // Otherwise find a gap to flash on NOR our tiny payload
    if (!p || (p->hole_addr & 3) || p->hole_addr > info->romfs ||
        p->hole_size > info->romfs - p->hole_addr || p->hole_size < DIRSAVE_REQ_SPACE + ingame_trampoline_payload_size)
      return false;   // Too big to fit!
  }

  // Check if the patches exist and have proper IRQ support.
  return p && p->irqh_ops > 0;
}

// Calculates whether DirectSaving can be used given some information.
bool dirsav_avail_sdram(const t_load_gba_info *info) {
  const t_patch *p = get_game_patch(info);

  // Check if there's enough space for it! (Placing it at the end).
  if (info->romfs > MAX_GBA_ROM_SIZE - DIRSAVE_REQ_SPACE) {
    if (!p || p->hole_size < DIRSAVE_REQ_SPACE || p->hole_addr + p->hole_size > info->romfs)
      return false;   // Too big to fit!
  }

  return (p && supports_directsave(p->save_mode));
}

bool dirsav_avail_flash(const t_load_gba_info *info) {
  const t_patch *p = get_game_patch(info);

  // Checks if the ROM is small enough so the last 4MiB block can be remapped.
  if (info->romfs > MAX_GBA_ROM_SIZE - NOR_BLOCK_SIZE) {
    // Otherwise find a gap to flash on NOR our tiny payload
    if (!p || (p->hole_addr & 3) || p->hole_addr > info->romfs ||
        p->hole_size > info->romfs - p->hole_addr || p->hole_size < DIRSAVE_REQ_SPACE)
      return false;   // Too big to fit!
  }

  return (p && supports_directsave(p->save_mode));
}

bool rtcemu_avail(const t_load_gba_info *info) {
  const t_patch *p = get_game_patch(info);
  return (p && p->rtc_ops);
}

static bool prepare_gba_info(
  t_load_gba_info *info, const t_rom_load_settings *st,
  const char *fn, uint32_t fs,
  bool load_sdram
) {
  // Pre-load ROM header
  if (preload_gba_rom(fn, fs, &info->romh))
    return false;

  // Fill/copy ROM info.
  if (fn != info->romfn)
    strcpy(info->romfn, fn);
  info->romfs = fs;

  // Sanitize the game code for display
  for (unsigned i = 0; i < 4; i++)
    info->gcode[i] = isascii(info->romh.gcode[i]) ? info->romh.gcode[i] : 0x1A;
  info->gcode[4] = 0;

  // Look up patches, have them handy.
  uint8_t gamecode[5] = {
    info->romh.gcode[0], info->romh.gcode[1],
    info->romh.gcode[2], info->romh.gcode[3],
    info->romh.version
  };
  set_supercard_mode(MAPPED_SDRAM, true, false);
  info->patches_datab_found = patchmem_lookup(gamecode, (uint8_t*)ROM_PATCHDB_U8, &info->patches_datab);
  set_supercard_mode(MAPPED_SDRAM, true, true);

  if (!info->patches_datab_found)
    WRITE_LOG("No patches in PatchDB found for '%s' with gamecode %c%c%c%c-%d",
              fn, gamecode[0], gamecode[1], gamecode[2], gamecode[3], (int)gamecode[4]);

  // Attempt to load any existing patch and check also the PE cache dir.
  info->patches_cache_found = load_rom_patches(fn, &info->patches_cache);
  if (!info->patches_cache_found) {
    WRITE_LOG("No patch file found for '%s'", fn);
    info->patches_cache_found = load_cached_patches(fn, &info->patches_cache);
    if (!info->patches_cache_found)
      WRITE_LOG("No patch file found in patches cache dir for '%s'", fn);
  }

  // If PatchAuto is selected, resolve it. Downgrade if not found.
  if (st->patch_policy == PatchAuto) {
    if (info->patches_cache_found)
      info->patch_type = PatchEngine;      // Try existing patches
    else if (info->patches_datab_found)
      info->patch_type = PatchDatabase;    // Try the database then
    else
      info->patch_type = PatchNone;
  }
  else {
    // Use the specified patch type.
    info->patch_type = st->patch_policy;

    // Downgrade to no patches if the specified was not found.
    if ((info->patch_type == PatchDatabase && !info->patches_datab_found) ||
        (info->patch_type == PatchEngine   && !info->patches_cache_found))
      info->patch_type = PatchNone;
  }

  // Fill defaults as requested if possible.
  bool allowds = load_sdram ? dirsav_avail_sdram(info) : dirsav_avail_flash(info);
  bool allowigm = load_sdram ? ingame_menu_avail_sdram(info) : ingame_menu_avail_flash(info);

  info->rtc_patch_enabled = st->use_rtc && rtcemu_avail(info);
  info->use_dsaving = st->use_dsaving && allowds;
  info->ingame_menu_enabled = st->use_igm && allowigm;

  return true;
}

static void prepare_gba_cheats(const char *gcode, uint8_t ver, t_load_gba_lcfg *data, const char *fn, bool prefer_cheats) {
  // Attempt to find a cheat file if cheats are enabled.
  data->cheats_size = 0;
  data->cheats_found = false;
  if (enable_cheats) {
    strcpy(data->cheatsfn, fn);
    replace_extension(data->cheatsfn, ".cht");
    data->cheats_found = check_file_exists(data->cheatsfn);
    if (!data->cheats_found) {
      WRITE_LOG("No cheat file found at '%s'", data->cheatsfn);
      // Create a path using the game ID and version.
      npf_snprintf(data->cheatsfn, sizeof(data->cheatsfn), CHEATS_PATH "%c%c%c%c-%02x.cht",
                   gcode[0], gcode[1], gcode[2], gcode[3], ver);
      data->cheats_found = check_file_exists(data->cheatsfn);
    }
    // Load the cheats into memory whichever path was found.
    if (data->cheats_found) {
      // Load the cheats to the ROM area, just after the font pack. This is for easier relocation.
      uint8_t *cheat_area = (uint8_t*)(ROM_FONTBASE_U8 + font_block_size());
      unsigned max_area = 1536*1024 - font_block_size();    // 1.5MB is reserved at the end.
      int cheatsz = open_read_cheats(cheat_area, max_area, data->cheatsfn);
      if (cheatsz < 0)
        data->cheats_found = false;
      else
        data->cheats_size = cheatsz;

      WRITE_LOG("Loaded cheats returned %d", cheatsz);
    }
  }
  data->use_cheats = enable_cheats && data->cheats_found && prefer_cheats;
}

static void prepare_gba_settings(t_load_gba_lcfg *data, bool uses_dsaving, uint32_t rtcts, bool game_no_save) {
  // Calculate the .sav file name, and check its existance.
  data->savefile_found = check_file_exists(data->savefn);
  if (data->savefile_found)
    WRITE_LOG("Savefile found at '%s'", data->savefn);
  else
    WRITE_LOG("No savefile found for '%s'", data->savefn);

  // Use default settings (and file existance) to fill in default choice.
  // DirectSaving enabled overrides the other settings.
  if (uses_dsaving) {
    data->sram_load_type = data->savefile_found ? SaveLoadSav : SaveLoadReset;
    data->sram_save_type = SaveDirect;
  }
  else {
    data->sram_load_type = game_no_save         ? SaveLoadDisable :
                           !autoload_default    ? SaveLoadDisable :
                           data->savefile_found ? SaveLoadSav :
                                                  SaveLoadReset;
    data->sram_save_type = autosave_default && !game_no_save ? SaveReboot : SaveDisable;
  }

  data->rtcval = rtcts;
}


static bool insert_recent_flush(const char *fn,unsigned flags);
static void keypress_popup_loadgba(unsigned newkeys);
#ifdef SUPPORT_NORGAMES
static void keypress_popup_norload(unsigned newkeys);
#endif

static void browser_open_gba(const char *fn, uint32_t fs, bool prompt_patchgen) {
  /* Recents may be reordered below; keep fn valid for save/cheat path lookup. */
  char stable_filename[MAX_FN_LEN];
  strbcpy(stable_filename, fn, sizeof(stable_filename));
  fn = stable_filename;

  if (fs > MAX_GBA_ROM_SIZE) {
    // The ROM is too big to be loaded!
    spop.alert_msg = msgs[lang_id][MSG_ERR_TOOBIG];
  } else {
    // Default to global settings (in case the file is not found).
    t_rom_load_settings ld_sett = {
      .patch_policy = patcher_default,
      .use_igm = ingamemenu_default,
      .use_rtc = rtcpatch_default,
      .use_dsaving = autosave_prefer_ds
    };
    t_rom_launch_settings lh_sett = {
      .use_cheats = true,              // Defaults to true (just preferred, might be disabled/N/A)
      .rtcts = rtcvalue_default
    };
    // Check for any game-specific config file, so we don't have to guess the config.
    // The config file can be partial, hence the defaults.
    load_rom_settings(fn, &ld_sett, &lh_sett);

    if (!prepare_gba_info(&spop.p.load.i, &ld_sett, fn, fs, true))
      spop.alert_msg = msgs[lang_id][MSG_ERR_READ];
    else {
      const t_rom_header *rmh = &spop.p.load.i.romh;

      // If patch engine is selected but no patches found, prompt for generation.
      // If auto is selected and no patches nor DB entries found, do prompt too.
      bool no_patches = (ld_sett.patch_policy == PatchAuto &&
                         !spop.p.load.i.patches_datab_found && !spop.p.load.i.patches_cache_found);
      bool no_engine  = (ld_sett.patch_policy == PatchEngine && !spop.p.load.i.patches_cache_found);
      bool issfw = is_superfw(rmh);
      if(prompt_patchgen && !issfw) {
        smenu.recent.maxentries = insert_recent_fn(sdr_state->rentries, smenu.recent.maxentries, spop.p.load.i.romfn, FLAG_RECENT_SD);
        launcher_invalidate();
        recent_dirty = true;
      }

      if (prompt_patchgen && !issfw && (no_patches || no_engine)) {
        // No patches found, ask the user if they want to generate patches
        // using the patch engine.
        spop.qpop.message = msgs[lang_id][no_patches ? MSG_Q1_NOPATCH : MSG_Q1_PATCHENG];
        spop.qpop.default_button = msgs[lang_id][MSG_Q_NO];
        spop.qpop.confirm_button = msgs[lang_id][MSG_Q_YES];
        spop.qpop.option = 0;
        spop.qpop.callback = patch_gen_callback;
        spop.qpop.clear_popup_ok = true;
        return;
      }

      // What if the game doesn't have a save method? Select sane defaults.
      const t_patch *p = get_game_patch(&spop.p.load.i);
      bool game_no_save = (p && p->save_mode == SaveTypeNone) || issfw;

      // Attempt to find a cheat file if cheats are enabled.
      prepare_gba_cheats((char*)&rmh->gcode[0], rmh->version, &spop.p.load.l, fn, lh_sett.use_cheats);

      // Load and set default and sane settings honoring defaults and preferences.
      sram_filename_calc(fn, spop.p.load.l.savefn);
      prepare_gba_settings(&spop.p.load.l, spop.p.load.i.use_dsaving, lh_sett.rtcts, game_no_save);

      // Show load ROM menu.
      spop.pop_num = POPUP_GBA_LOAD;
      spop.anim = 0;
      spop.submenu = GbaLoadPopInfo;
      spop.selector = GBALoadButt;
      if(menu_boot_mode){
        if(menu_boot_mode==1){
          spop.p.load.l.use_cheats=false;
          spop.p.load.i.patch_type=PatchNone;
          spop.p.load.i.ingame_menu_enabled=false;
          spop.p.load.i.rtc_patch_enabled=false;
        }
        keypress_popup_loadgba(KEY_BUTTA);
      }
      #ifdef SUPPORT_NORGAMES
      gba_write_nor = false;
      #endif
    }
  }
}

#ifdef SUPPORT_NORGAMES
static void browser_open_nor(const t_flash_game_entry * e) {
  // Use attributes to determine patched save method.
  const bool game_no_save = GET_GATTR_SAVEM(e->gattrs) <= SaveTypeNone;
  const bool game_uses_dsaving = (e->gattrs & GATTR_SAVEDS);

  t_rom_launch_settings lh_sett = {
    .use_cheats = true,              // Defaults to true (just preferred, might be disabled/N/A)
    .rtcts = rtcvalue_default
  };
  load_rom_settings(e->game_name, NULL, &lh_sett);

  // Attempt to find a cheat file if cheats are enabled.
  prepare_gba_cheats((char*)&e->gamecode, e->gamever, &spop.p.norld.l, e->game_name, lh_sett.use_cheats);

  // Load and set default and sane settings honoring defaults and preferences.
  sram_filename_calc(e->game_name, spop.p.norld.l.savefn);
  WRITE_LOG("loadp: %d savep: %d uses_ds: %d gamens: %d",
            spop.p.norld.l.sram_load_type, spop.p.norld.l.sram_save_type,
            game_uses_dsaving, game_no_save);
  prepare_gba_settings(&spop.p.norld.l, game_uses_dsaving, lh_sett.rtcts, game_no_save);

  smenu.recent.maxentries = insert_recent_fn(sdr_state->rentries, smenu.recent.maxentries, e->game_name, FLAG_RECENT_NOR);
  launcher_invalidate();
  recent_dirty = true;
  // Save entry pointer
  spop.p.norld.e = e;

  // Show load ROM menu.
  spop.pop_num = POPUP_GBA_NORLOAD;
  spop.submenu = GbaLoadPopInfo;
  spop.selector = 0;
  if(menu_boot_mode){
    if(menu_boot_mode==1)spop.p.norld.l.use_cheats=false;
    keypress_popup_norload(KEY_BUTTA);
  }
}
#endif

void patch_gen_callback(bool confirm) {
  // Generate patches if confirm was selected
  if (confirm) {
    spop.alert_msg = msgs[lang_id][generate_patches_progress(spop.p.load.i.romfn, spop.p.load.i.romfs) ?
                        MSG_PATCHGEN_OK : MSG_ERR_GENERIC];
  }

  // Either way, show the popup screen afterwards without prompt
  browser_open_gba(spop.p.load.i.romfn, spop.p.load.i.romfs, false);
}

static void load_patchdb_action(bool confirm) {
  if (confirm) {
    FIL fd;
    FRESULT res = f_open(&fd, spop.p.pdb_ld.fn, FA_READ);
    if (res != FR_OK) {
      spop.alert_msg = msgs[lang_id][MSG_ERR_GENERIC];
      return;
    } else {
      for (unsigned off = 0; off < spop.p.pdb_ld.fs; off += 1024) {
        UINT rdbytes;
        uint32_t tmp[1024/4];
        unsigned chunk = spop.p.pdb_ld.fs - off < sizeof(tmp) ? spop.p.pdb_ld.fs - off : sizeof(tmp);
        if (FR_OK != f_read(&fd, tmp, chunk, &rdbytes) || rdbytes != chunk) {
          f_close(&fd);
          spop.alert_msg = msgs[lang_id][MSG_ERR_GENERIC];
          return;
        }

        set_supercard_mode(MAPPED_SDRAM, true, false);
        dma_memcpy32(ROM_PATCHDB_U8 + off, tmp, (rdbytes + 3) / 4);
        set_supercard_mode(MAPPED_SDRAM, true, true);
      }
      f_close(&fd);
    }
    spop.alert_msg = msgs[lang_id][MSG_OK_GENERIC];
  }
}

unsigned guess_file_type(const uint8_t *header) {
  const t_rom_header *gbah = (t_rom_header*)header;
  uint32_t sig;
  memcpy(&sig, header, sizeof(sig));
  uint32_t ngp_magic_a, ngp_magic_b;
  memcpy(&ngp_magic_a, header + 12, sizeof(ngp_magic_a));
  memcpy(&ngp_magic_b, header + 24, sizeof(ngp_magic_b));

  if (gbah->fixed == 0x96 && gbah->unit_code == 0x00 && gbah->devtype == 0x00 &&
      header[3] == 0xEA /* Starts with an unconditional branch */ &&
      validate_gba_header(header))
    return FileTypeGBA;
  else if (validate_gb_header(&header[0x100]))
    return FileTypeGB;
  else if (sig == 0x1A53454E)
    return FileTypeNES;
  else if (sig == 0x31424450)
    return FileTypePatchDB;
  else if (ngp_magic_a == 0x4B4E5320 && ngp_magic_b == 0x4E4F4954)
    return FileTypeNGP;

  return FileTypeUnknown;
}

static bool insert_recent_flush(const char *fn, unsigned flags) {
  // Insert element.
  smenu.recent.maxentries = insert_recent_fn(sdr_state->rentries, smenu.recent.maxentries, fn, flags);
  launcher_invalidate();
  return recent_flush(sdr_state->rentries, smenu.recent.maxentries);
}

static bool delete_recent_flush(unsigned entry_num) {
  smenu.recent.maxentries = delete_recent(sdr_state->rentries, smenu.recent.maxentries, entry_num);

  smenu.recent.selector = MIN(smenu.recent.maxentries - 1, smenu.recent.selector);
  if (!smenu.recent.maxentries)
    smenu.menu_tab = MENUTAB_ROMBROWSE;

  return recent_flush(sdr_state->rentries, smenu.recent.maxentries);
}

static void recent_reload() {
  smenu.recent.selector = 0;
  smenu.recent.seloff = 0;
  smenu.anim_state = 0;
  smenu.recent.maxentries = recent_load_merged(sdr_state->rentries,(t_rentry*)sdr_state->scratch);
}

#ifdef DSSMM_FAVOURITES
/* Toggle a path in the shared favourites list and persist it; a failed save
   reloads the on-disk list so the cache never disagrees with the card. */
static bool favourite_toggle_path(const char *path) {
  char stable[FAVOURITE_PATH_MAX];
  strbcpy(stable, path, sizeof(stable));
  if (!favourite_toggle(&favourites, stable)) return false;
  if (!favourite_save(&favourites)) { favourite_load(&favourites); return false; }
  return true;
}
#endif

static void browser_invalidate_artwork(void);
static void browser_reload(void);
static void flashbrowser_reload(void);
/* Failed loads can already have overwritten directory/cache tables in SDRAM. */
static void recover_emu_browser(void) {
  smenu.browser.filecount=smenu.browser.dispentries=0;
  smenu.browser.selector=smenu.browser.seloff=0;
  browser_invalidate_artwork();
  browser_reload();flashbrowser_reload();recent_reload();
}

void start_emu_game(const t_emu_loader *ldinfo, const char *fn, uint32_t fs) {
  char stable_filename[MAX_FN_LEN];
  strbcpy(stable_filename,fn,sizeof(stable_filename));fn=stable_filename;
  if(!insert_recent_flush(fn,FLAG_RECENT_SD)){spop.alert_msg="Could not update recent games.";return;}
  // Load: Sav/Reset Save: Reboot/Disable
  sram_filename_calc(fn, spop.p.load.l.savefn);
  t_sram_load_policy lp = check_file_exists(spop.p.load.l.savefn) ? SaveLoadSav : SaveLoadReset;
  progress_action=lp==SaveLoadSav?ProgressSave:ProgressPrepareSave;loadrom_progress(0,1);
  unsigned errsave = prepare_sram_based_savegame(lp, SaveReboot, spop.p.load.l.savefn);
  if (errsave) {
    unsigned errmsg = (errsave == ERR_SAVE_BADSAVE)   ? MSG_ERR_SAVERD :
                                                        MSG_ERR_SAVEWR;
    spop.alert_msg = msgs[lang_id][errmsg];
  }
  else {
    progress_action=ProgressPrepareEmulator;loadrom_progress(0,1);
    unsigned plugin_error=load_extemu_rom(fn,fs,&pogo_plugin_loader,loadpogo_progress);
    const char *portable_failure=0;
    if(plugin_error!=ERR_LOAD_NOEMU) {
      write_log("emulator",plugin_error,"bytes=%lu game=%s",(unsigned long)fs,fn);
      portable_failure=plugin_load_error();
      /* Keep the native PCE fallback when a portable plugin cannot load. */
      if(ldinfo!=get_emu_info("pce"))
      {
        recover_emu_browser();spop.alert_msg=portable_failure;return;
      }
    }
    // Try to load the emu and ROM, keep trying if there's more than one emulatior option.
    unsigned errcode = ERR_LOAD_NOEMU;
    while (ldinfo->emu_name) {

      progress_action=ProgressGame;
      errcode = load_extemu_rom(fn, fs, ldinfo, loadrom_progress);
      if (errcode && errcode != ERR_LOAD_NOEMU) {
        write_log("native-emu",errcode,"core=%s",ldinfo->emu_name);
        break;
      }
      ldinfo++;
    }
    recover_emu_browser();
    write_log("emulator",errcode,"bytes=%lu game=%s",(unsigned long)fs,fn);
    unsigned errmsg = (errcode == ERR_LOAD_NOEMU) ? MSG_ERR_NOEMU :
                                                    MSG_ERR_READ;
    spop.alert_msg = portable_failure && errcode==ERR_LOAD_NOEMU?portable_failure:msgs[lang_id][errmsg];
  }
}

NOINLINE static void browser_open(const char *fn, uint32_t fs) {
  const char *ext = find_extension(fn);
  if (ext && !strcasecmp(ext, "gba"))
    // GBA ROMs (most likely)
    browser_open_gba(fn, fs, true);
  else if (ext && !strcasecmp(ext, "sav")) {
    spop.pop_num = POPUP_SAVFILE;
    spop.selector = SavMAX;
    strbcpy(spop.p.savopt.savfn, fn, sizeof(spop.p.savopt.savfn));
  }
  else if (ext && !strcasecmp(ext, "fw")) {
    // A SuperFW firmware update is selected!
    if (!enable_flashing)
      spop.alert_msg = msgs[lang_id][MSG_FWUP_DISABLED];
    else if (fs > FW_MAX_SIZE_KB*1024 || (flashinfo.size && fs > flashinfo.size))
      spop.alert_msg = msgs[lang_id][MSG_FWUP_ERRSZ];
    else {
      // Read the header and perform some more basic checks!
      FIL fd;
      FRESULT res = f_open(&fd, fn, FA_READ);
      if (res != FR_OK)
        spop.alert_msg = msgs[lang_id][MSG_FWUP_ERRRD];
      else {
        UINT rdbytes;
        uint8_t tmp[512];
        FRESULT rres = f_read(&fd, tmp, sizeof(tmp), &rdbytes);
        f_close(&fd);
        if (FR_OK != rres || rdbytes != sizeof(tmp))
          spop.alert_msg = msgs[lang_id][MSG_FWUP_ERRRD];
        else if (!validate_gba_header(tmp))  // Is it a valid GBA ROM header?
          spop.alert_msg = msgs[lang_id][MSG_FWUP_BADHD];
        else {
          spop.p.update.issfw = check_superfw(tmp, &spop.p.update.superfw_ver);
          spop.p.update.fw_size = fs;
          spop.p.update.curr_state = FlashingReady;
          spop.pop_num = POPUP_FWFLASH;
          strbcpy(spop.p.update.fn, fn, sizeof(spop.p.update.fn));
        }
      }
    }
  }
  else {
    // Any emulator-based console supported
    if (ext) {
      const t_emu_loader *ldinfo = get_emu_info(ext);
      if (ldinfo) {
        start_emu_game(ldinfo, fn, fs);
        return;
      }
    }

    /* Other extension-named plugins can handle formats outside the built-ins. */
    char plugin_path[64];
    if(ext && find_pogo_plugin(fn,plugin_path)) {
      static const t_emu_loader empty_loaders[]={{NULL,NULL}};
      start_emu_game(empty_loaders,fn,fs);
      if(spop.alert_msg!=msgs[lang_id][MSG_ERR_NOEMU])return;
      spop.alert_msg=NULL;
    }

    // Attempt to load the file magic and detect what kind of file this is.
    if (fs >= 512) {
      FIL fi;
      if (FR_OK == f_open(&fi, fn, FA_READ)) {
        uint32_t tmphdr[512 / 4];
        UINT rdbytes;
        if (FR_OK == f_read(&fi, tmphdr, sizeof(tmphdr), &rdbytes) && rdbytes == sizeof(tmphdr)) {
          unsigned guesstype = guess_file_type((uint8_t*)tmphdr);
          switch (guesstype) {
          case FileTypeGBA:
            browser_open_gba(fn, fs, true); break;
          case FileTypeGB:
            start_emu_game(get_emu_info("gbc"), fn, fs);
            break;
          case FileTypeNES:
            start_emu_game(get_emu_info("nes"), fn, fs);
            break;
          case FileTypeNGP:
            start_emu_game(get_emu_info("ngp"), fn, fs);
            break;
          case FileTypePatchDB:
            strbcpy(spop.p.pdb_ld.fn, fn, sizeof(spop.p.pdb_ld.fn));
            spop.p.pdb_ld.fs = fs;
            spop.qpop.message = msgs[lang_id][MSG_Q3_LOADPDB];
            spop.qpop.default_button = msgs[lang_id][MSG_Q_NO];
            spop.qpop.confirm_button = msgs[lang_id][MSG_Q_YES];
            spop.qpop.option = 0;
            spop.qpop.callback = load_patchdb_action;
            spop.qpop.clear_popup_ok = false;
            break;
          default:
            spop.alert_msg = msgs[lang_id][MSG_ERR_UNKTYP];
            break;
          };
        }
        f_close(&fi);
      }
    }
  }
}

static void browser_reload_sort() {
  // We take the list of files and sort them using a list of pointers instead of
  // actually copying entries. Faster, less memory and allows us to play with it later.

  // Init pointer table, then sort them.
  for (unsigned i = 0; i < smenu.browser.filecount; i++)
    sdr_state->fileorder[i] = &sdr_state->fentries[i];

  heapsort4(sdr_state->fileorder, smenu.browser.filecount, sizeof(t_centry*) / sizeof(uint32_t), filesort);
}

static void browser_reload_filter() {
  // Process the sorted pointer table and filter out files that we don't want to display.

  unsigned fcount = 0;
  for (unsigned i = 0; i < smenu.browser.filecount; i++) {
    if (hide_hidden && ishidden(sdr_state->fileorder[i]))
      continue;

    sdr_state->filefilter[fcount++] = sdr_state->fileorder[i];
  }

  if (smenu.browser.selector >= fcount)
    smenu.browser.selector = fcount - 1;
  smenu.browser.seloff = MAX(0, smenu.browser.selector - BROWSER_ROWS / 2);
  smenu.browser.dispentries = fcount;
}

// Loads a new directory list in the ROM browser.
// TODO: Implement filtering (.gba/.rom/.bin... etc) using settings
static bool artwork_cached, artwork_valid;
/* Cold filename storage leaves IWRAM for pixel loops and the native stack. */
static char artwork_rom[MAX_FN_LEN] __attribute__((section(".sbss"),aligned(4)));
static unsigned artwork_cached_mode;
static artwork_info preview_info;
/* Byte flags and path strings must live in GBA RAM, not the 16-bit cart bus. */
static struct {
  bool cached, valid;
  uint16_t index; /* Uses former alignment padding; stays off the cartridge bus. */
  unsigned mode;
  char rom[MAX_FN_LEN];
  artwork_info info;
} carousel_meta[ARTWORK_CACHE_SLOTS];
/* Settings may temporarily borrow the selected-artwork hot workspace. */
static unsigned carousel_hot_generation;
static bool carousel_hot_valid;
static int carousel_hot_index;
static int browser_motion_offset;
static browser_motion_state browser_motion;
/* The RLE background decode costs ~90k instructions; during carousel
   motion it ran every frame on top of three scaled blits. Cache the
   decoded frame per (dark,kind): settled frames DMA it whole, motion
   frames restore only previous/current item rects from it. The address
   is in the SDRAM layout block near t_sdram_state. */
static int carousel_bg_cache_kind = -1;
static bool carousel_bg_cache_dark;
/* Previous item rects per Mode 4 page: pages alternate per flip, so
   the page being rendered last showed items from two frames ago.
   Restoring only the last rendered frame's rects left ghost slivers
   of the frame before at intermediate positions. */
static browser_carousel_item carousel_prev_items[2][3];
static unsigned carousel_prev_count[2];
static int carousel_prev_kind[2] = {-1, -1};
static bool browser_fast_reuse, browser_fast_valid[2];
static int browser_fast_selection[2];
static unsigned browser_fast_view[2], browser_fast_mode[2];

static unsigned carousel_find_slot(int index) {
  for(unsigned slot=0;slot<ARTWORK_CACHE_SLOTS;++slot)
    if(carousel_meta[slot].cached && carousel_meta[slot].index==index)return slot;
  return ARTWORK_CACHE_SLOTS;
}

static void browser_invalidate_artwork(void) {
  browser_fast_valid[0] = browser_fast_valid[1] = false;
  artwork_cached = false;
  carousel_hot_valid = false;
  for (unsigned i = 0; i < ARTWORK_CACHE_SLOTS; ++i) {
    carousel_meta[i].cached = false;
    carousel_meta[i].valid = false;
  }
}

static void browser_reload() {
  browser_invalidate_artwork();
  browser_motion_offset = 0;
  smenu.anim_state = 0;

  unsigned fcount = 0;
  DIR d;
  if (FR_OK != f_opendir(&d, smenu.browser.cpath))
    return;   // FIXME: Implement error reporting!

  while (1) {
    FILINFO info;
    if (f_readdir(&d, &info) != FR_OK || !info.fname[0])
      break;

    if (fcount >= BROWSER_MAXFN_CNT)
      break;

    t_centry *e = &sdr_state->fentries[fcount++];
    e->filesize = (uint32_t) info.fsize;  // TODO: Support 4GB+ files?
    e->isdir = (info.fattrib & AM_DIR) ? 1 : 0;
    e->attr = info.fattrib;
    dma_memcpy16(e->fname, info.fname, MAX_FN_LEN/2);
    sortable_utf8_u16(info.fname, e->sortname);
  }
  f_closedir(&d);

  smenu.browser.filecount = fcount;

  // Sort and filter the new list of files/dirs
  browser_reload_sort();
  browser_reload_filter();
}

// Loads NOR game entries so they can be browsed.
static void flashbrowser_reload() {
  #ifdef SUPPORT_NORGAMES
  smenu.fbrowser.selector = 0;
  smenu.anim_state = 0;

  if (!flashmgr_load(ROM_FLASHMETA_ADDR, FLASH_METADATA_SIZE, (t_reg_entry*)&sdr_state->nordata))
    // No data found, reset the entries
    memset(&sdr_state->nordata, 0, sizeof(sdr_state->nordata));

  // Calculate block usage, free space, etc.
  smenu.fbrowser.usedblks = 0;
  for (unsigned i = 0; i < sdr_state->nordata.gamecnt; i++) {
    const t_flash_game_entry *e = &sdr_state->nordata.games[i];
    for (unsigned j = 0; j < MAX_GAME_BLOCKS; j++)
      if (e->blkmap[j])
        smenu.fbrowser.usedblks++;
  }
  smenu.fbrowser.freeblks = NOR_GAMEBLOCK_COUNT - smenu.fbrowser.usedblks;

  smenu.fbrowser.maxentries = sdr_state->nordata.gamecnt;
  heapsort4(sdr_state->nordata.games, smenu.fbrowser.maxentries, sizeof(t_flash_game_entry) / sizeof(uint32_t), romsort);
  #endif
}

#pragma GCC optimize ("O2")

static inline void render_icon(unsigned x, unsigned y, unsigned iconn) {
  fobjs[objnum++] = (t_oamobj){x, y, 8*iconn };
}

static inline void render_icon_trans(unsigned x, unsigned y, unsigned iconn) {
  fobjs[objnum++] = (t_oamobj){x, y | 0x0400, 8*iconn };
}

// Guess the file type based on the file name.
static unsigned guessicon(const char *path) {
  const char *ext = find_extension(path);

  if (ext) {
    static const struct {
      const char *ext;
      unsigned icon;
    } exticon[] = {
      {"gba", ICON_GBACART},
      {"gb",  ICON_GBCART},
      {"gbc", ICON_GBCCART},
      {"nes", ICON_NESCART},
      {"sms", ICON_SMSCART},
      {"gg", ICON_GGCART},
      {"sg", ICON_SGCART},
      {"sc", ICON_SCCART},
      {"col", ICON_COLCART},
      {"pce", ICON_PCECARD},
      {"ngp", ICON_NGPCART},
      {"ngc", ICON_NGPCCART},
      {"ngpc", ICON_NGPCCART},
      {"a26", ICON_A26CART},
      {"agv", ICON_VIDEO},
      {"mp3", ICON_MUSIC},
      {"txt", ICON_BINFILE},
      {"jpg", ICON_IMAGE},
      {"jpeg", ICON_IMAGE},
      {"png", ICON_IMAGE},
      {"gif", ICON_IMAGE},
      {"bmp", ICON_IMAGE},
      {"fw",  ICON_UPDFILE},
    };
    for (unsigned i = 0; i < sizeof(exticon)/sizeof(exticon[0]); i++)
      if (!strcasecmp(exticon[i].ext, ext))
        return exticon[i].icon;
  }

  return ICON_BINFILE;
}

/* DE parity: DS-style values carry no < > arrows. Localized knob/boot/
   patch messages embed them ("< Enabled >"); strip only in DS themes. */
static void ds_value_copy(char *dst, size_t size, const char *value) {
  size_t len;
  if(value[0] == '<') value += 2;
  len = strlen(value);
  while(len && (value[len - 1] == '>' || value[len - 1] == ' ')) --len;
  if(len >= size) len = size - 1;
  memcpy(dst, value, len);
  dst[len] = 0;
}
static const char *ds_maybe_strip(bool ds_style, const char *value, char *buf, size_t size) {
  if(!ds_style) return value;
  ds_value_copy(buf, size, value);
  return buf;
}

// Draws text adding some support for overflow.
#define THREEDOTS_WIDTH  (menu_theme>=THEME_DSSMM_LIGHT?18:9)
#pragma GCC optimize ("Os")

static void draw_text_ovf_color(const char *t, volatile uint8_t *frame, unsigned x, unsigned y, unsigned maxw, uint8_t color) {
  if(y<19 && menu_theme>=THEME_DSSMM_LIGHT)color=TOP_TEXT;
  uint8_t *basept = (uint8_t*)&frame[y * SCREEN_WIDTH + x];
  unsigned twidth = font_width(t);
  if (twidth <= maxw)
    draw_text_idx8_bus16(t, basept, SCREEN_WIDTH, color);
  else {
    char tmpbuf[256];
    /* A narrow field must not underflow into an unbounded copy. */
    unsigned room = maxw > THREEDOTS_WIDTH ? maxw - THREEDOTS_WIDTH : 0;
    unsigned numchars = font_width_cap(t, room);
    if (numchars > sizeof(tmpbuf) - 4)
      numchars = sizeof(tmpbuf) - 4;
    memcpy(tmpbuf, t, numchars);
    memcpy(&tmpbuf[numchars], "...", 4);
    draw_text_idx8_bus16(tmpbuf, basept, SCREEN_WIDTH, color);
  }
}
static void draw_text_ovf(const char *t,volatile uint8_t *frame,unsigned x,unsigned y,unsigned maxw) {
  draw_text_ovf_color(t,frame,x,y,maxw,FT_COLOR);
}

/* Text colour that stays legible on the selection bar (dark accents). */
static uint8_t selection_text_color(void) {
  uint16_t color = MEM_PALETTE[HI_COLOR];
  unsigned brightness = (color & 31) * 3 + ((color >> 5) & 31) * 6 + ((color >> 10) & 31);
  return brightness > 31 * 5 ? FT_COLOR : SELECTED_TEXT;
}

/* Selection rows in the GBA load popup share the light-theme fill. */
static uint8_t popup_row_text(unsigned row, unsigned selector) {
  return menu_theme >= THEME_DSSMM_LIGHT && row == selector ?
    selection_text_color() : FT_COLOR;
}


static void draw_text_leftovf(const char *t, volatile uint8_t *frame, unsigned x, unsigned y, unsigned maxw) {
  uint8_t *basept = (uint8_t*)&frame[y * SCREEN_WIDTH + x];
  unsigned numchars = font_width_lcap(t, maxw - THREEDOTS_WIDTH);
  if (numchars) {
    draw_text_idx8_bus16("...", basept, SCREEN_WIDTH, (y<19 && menu_theme>=THEME_DSSMM_LIGHT?TOP_TEXT:FT_COLOR));
    draw_text_idx8_bus16(&t[numchars], basept + THREEDOTS_WIDTH, SCREEN_WIDTH, (y<19 && menu_theme>=THEME_DSSMM_LIGHT?TOP_TEXT:FT_COLOR));
  } else {
    draw_text_idx8_bus16(t, basept, SCREEN_WIDTH, (y<19 && menu_theme>=THEME_DSSMM_LIGHT?TOP_TEXT:FT_COLOR));
  }
}

static void draw_text_ovf_rotate_color(const char *t, volatile uint8_t *frame, unsigned x, unsigned y, unsigned maxw, unsigned *franim, uint8_t color) {
  uint8_t *basept = (uint8_t*)&frame[y * SCREEN_WIDTH + x];
  unsigned twidth = font_width(t);
  if (twidth <= maxw)
    draw_text_idx8_bus16(t, basept, SCREEN_WIDTH, color);
  else {
    unsigned anim = *franim > ANIM_INITIAL_WAIT ? (*franim - ANIM_INITIAL_WAIT) >> 4 : 0;

    // Wrap around once the text end reaches the mid point aprox.
    char tmpbuf[540];
    { size_t tl = strlen(t); if(tl > sizeof(tmpbuf) - 8) tl = sizeof(tmpbuf) - 8; memcpy(tmpbuf, t, tl); memcpy(tmpbuf + tl, "      ", 7); tmpbuf[tl + 7] = 0; }
    unsigned pixw = font_width(tmpbuf);
    if (anim > pixw)
      *franim = ANIM_INITIAL_WAIT + ((anim - pixw) << 4);
    { size_t cur = strlen(tmpbuf), room = sizeof(tmpbuf) - 1 - cur, add = strlen(t); if(add > room) add = room; memcpy(tmpbuf + cur, t, add); tmpbuf[cur + add] = 0; }

    draw_text_idx8_bus16_range(tmpbuf, basept, anim, maxw, SCREEN_WIDTH, color);
  }
}

static void draw_text_ovf_rotate(const char *t, volatile uint8_t *frame, unsigned x, unsigned y, unsigned maxw, unsigned *franim) {
  draw_text_ovf_rotate_color(t, frame, x, y, maxw, franim,
    (y<19 && menu_theme>=THEME_DSSMM_LIGHT?TOP_TEXT:FT_COLOR));
}

static void draw_box_outline(volatile uint8_t *frame, unsigned left, unsigned right, unsigned top, unsigned bottom, uint8_t color) {
  dma_memset16(&frame[SCREEN_WIDTH * top + left], dup8(color), (right - left) / 2);
  dma_memset16(&frame[SCREEN_WIDTH * (top + 1) + left], dup8(color), (right - left) / 2);
  dma_memset16(&frame[SCREEN_WIDTH * (bottom - 1) + left], dup8(color), (right - left) / 2);
  dma_memset16(&frame[SCREEN_WIDTH * (bottom - 2) + left], dup8(color), (right - left) / 2);
  while (top < bottom) {
    *((uint16_t*)&frame[SCREEN_WIDTH * top + left]) = dup8(color);
    *((uint16_t*)&frame[SCREEN_WIDTH * top + right - 2]) = dup8(color);
    top++;
  }
}

static void draw_box_full(
  volatile uint8_t *frame, unsigned left, unsigned right, unsigned top, unsigned bottom,
  uint8_t outlinecolor, uint8_t bgcolor
) {
  draw_box_outline(frame, left, right, top, bottom, outlinecolor);
  for (unsigned i = top + 2; i < bottom - 2; i++)
    dma_memset16(&frame[SCREEN_WIDTH * i + left + 2], dup8(bgcolor), (right - left - 4) / 2);
}

/* Extend the Settings right-hand panel while retaining its original bevel. */
static void draw_lined_panel(volatile uint8_t *frame) {
  bool dark = menu_theme == THEME_DSSMM_DARK;
  dssmm_background_clear(frame, dark, 0, 16, 240, 144);
  for (unsigned y = 21; y < 152; ++y) {
    const uint8_t *p = dssmm_panel_profile[dark][y - 21];
    volatile uint16_t *row = (volatile uint16_t *)(frame + y * 240);
    dma_memset16(row + 1, dup8(p[1]), 118);
    row[1] = (p[0] & 15) | ((p[0] >> 4) << 8);
    row[117] = (p[2] & 15) | ((p[2] >> 4) << 8);
    row[118] = (p[3] & 15) | ((p[3] >> 4) << 8);
    if(y>=23 && y<=149)row[2]=(row[2]&0xff00)|(dark?11:0); /* Match the dark frame contrast. */
  }
}

static void draw_button_box(
  volatile uint8_t *frame, unsigned left, unsigned right, unsigned top, unsigned bottom, bool selected
) {
  if (selected)
    draw_box_full(frame, left, right, top, bottom, FG_COLOR, HI_COLOR);
  else
    draw_box_outline(frame, left, right, top, bottom, FG_COLOR);
}


static void draw_rightj_text_color(const char *t, volatile uint8_t *frame, unsigned x, unsigned y, uint8_t color) {
  unsigned twidth = font_width(t);
  uint8_t *basept = (uint8_t*)&frame[y * SCREEN_WIDTH + x - twidth];
  draw_text_idx8_bus16(t, basept, SCREEN_WIDTH, color);
}

static void draw_rightj_text(const char *t, volatile uint8_t *frame, unsigned x, unsigned y) {
  draw_rightj_text_color(t, frame, x, y, (y<19 && menu_theme>=THEME_DSSMM_LIGHT?TOP_TEXT:FT_COLOR));
}

static void draw_central_text_color(const char *t, volatile uint8_t *frame, unsigned x, unsigned y, uint8_t color) {
  unsigned twidth = font_width(t);
  uint8_t *basept = (uint8_t*)&frame[y * SCREEN_WIDTH + x - twidth / 2];
  draw_text_idx8_bus16(t, basept, SCREEN_WIDTH, color);
}

static void draw_central_text(const char *t, volatile uint8_t *frame, unsigned x, unsigned y) {
  unsigned twidth = font_width(t);
  uint8_t *basept = (uint8_t*)&frame[y * SCREEN_WIDTH + x - twidth / 2];
  draw_text_idx8_bus16(t, basept, SCREEN_WIDTH, (y<19 && menu_theme>=THEME_DSSMM_LIGHT?TOP_TEXT:FT_COLOR));
}

static void draw_central_text_ovf_color(const char *t, volatile uint8_t *frame, unsigned x, unsigned y, unsigned maxw, uint8_t color) {
  unsigned twidth = font_width(t);
  if (twidth <= maxw) {
    uint8_t *basept = (uint8_t*)&frame[y * SCREEN_WIDTH + x - twidth / 2];
    draw_text_idx8_bus16(t, basept, SCREEN_WIDTH, color);
  } else {
    char tmpbuf[256];
    /* A narrow field must not underflow into an unbounded copy. */
    unsigned room = maxw > THREEDOTS_WIDTH ? maxw - THREEDOTS_WIDTH : 0;
    unsigned numchars = font_width_cap(t, room);
    if (numchars > sizeof(tmpbuf) - 4)
      numchars = sizeof(tmpbuf) - 4;
    memcpy(tmpbuf, t, numchars);
    memcpy(&tmpbuf[numchars], "...", 4);
    uint8_t *basept = (uint8_t*)&frame[y * SCREEN_WIDTH + x - maxw / 2];
    draw_text_idx8_bus16(tmpbuf, basept, SCREEN_WIDTH, color);
  }
}

static void draw_central_text_ovf(const char *t, volatile uint8_t *frame, unsigned x, unsigned y, unsigned maxw) {
  draw_central_text_ovf_color(t, frame, x, y, maxw,
    (y<19 && menu_theme>=THEME_DSSMM_LIGHT?TOP_TEXT:FT_COLOR));
}

static void draw_central_text_wrapped(const char *t, volatile uint8_t *frame, unsigned x, unsigned y, unsigned maxw) {
  while (*t) {
    char tmp[128];
    unsigned outw = 0;
    unsigned linechars = font_width_cap_space(t, maxw, &outw);
    unsigned charcnt = linechars ?: utf8_strlen(t);
    /* A single unbreakable word can exceed the line buffer. */
    if (charcnt > sizeof(tmp) - 1)
      charcnt = sizeof(tmp) - 1;
    if (!charcnt)
      break;
    uint8_t *basept = (uint8_t*)&frame[y * SCREEN_WIDTH + x - outw / 2];

    memcpy(tmp, t, charcnt);
    tmp[charcnt] = 0;
    draw_text_idx8_bus16(tmp, basept, SCREEN_WIDTH, (y<19 && menu_theme>=THEME_DSSMM_LIGHT?TOP_TEXT:FT_COLOR));

    t += charcnt;      // Advance text
    y += 16;           // Move down in the buffer
  }
}

#pragma GCC optimize ("O2")

static void render_browser_carousel(volatile uint8_t *frame,bool vertical);

/* Framebuffer selection leaves text crisp and avoids the native tiled OAM bar. */
static void draw_menu_selection(volatile uint8_t *frame, unsigned y,
                                unsigned left, unsigned right) {
  /* DE uses a 13px highlight within each 14px settings row. The DS
     font's ink sits ~4px into its cell (measured on the Interface
     screen: ink rows row_y+4..+12). The DS bar is 15px starting at
     the row top: bottom edge unchanged from the centered 13px bar
     (owner-confirmed good), the two extra pixels on top close the
     gap to the frame border on the first row without touching the
     ink. The bottom clamp keeps the lowest row inside the frame. */
  unsigned height=menu_theme>=THEME_DSSMM_LIGHT?15:16;
  unsigned bottom=menu_theme>=THEME_DSSMM_LIGHT?149:160;
  for(unsigned row=0;row<height && y+row<bottom;++row)
    dma_memset16(frame+(y+row)*SCREEN_WIDTH+left,dup8(HI_COLOR),(right-left)/2);
}

void render_recent(volatile uint8_t *frame) {
  if(browser_view) {
    render_browser_carousel(frame,browser_view==2);
    return;
  }

  // Render the list from memory.
  if (smenu.recent.maxentries)
    draw_menu_selection(frame, RECENT_ROW_TOP +
        (smenu.recent.selector - smenu.recent.seloff) * 16, 0, SCREEN_WIDTH);
  for (unsigned i = 0; i < RECENT_ROWS; i++) {
    if (smenu.recent.seloff + i >= smenu.recent.maxentries)
      break;

    t_rentry *e = &sdr_state->rentries[smenu.recent.seloff + i];
    unsigned y = RECENT_ROW_TOP + i * 16;
    const char *fn = &e->fpath[e->fname_offset];
    char display[MAX_FN_LEN];if(clean_list){clean_display_name(display,sizeof(display),fn);fn=display;}
    render_icon(2, y, guessicon(e->fpath+e->fname_offset));

    // Animate the row entries if they are too long!
    if (i == smenu.recent.selector - smenu.recent.seloff)
      draw_text_ovf_rotate_color(fn, frame, 20, y,
                           SCREEN_WIDTH - 24, &smenu.anim_state, selection_text_color());
    else
      draw_text_ovf(fn, frame, 20, y, SCREEN_WIDTH - 24);
  }

  if (menu_theme < THEME_DSSMM_LIGHT)
    for (unsigned i = 0; i < 240; i += 16)
      render_icon_trans(i, RECENT_ROW_TOP +
          (smenu.recent.selector - smenu.recent.seloff) * 16, 63);
}

#ifdef SUPPORT_NORGAMES
void render_flashbrowser(volatile uint8_t *frame) {
  if(browser_view){render_browser_carousel(frame,browser_view==2);return;}
  // List mode retains NOR capacity and management controls.
  dma_memset16(&frame[240*144],dup8(FG_COLOR),240*16/2);

  // Render the list from memory.
  if (!smenu.fbrowser.maxentries)
    draw_central_text(msgs[lang_id][MSG_NOR_EMPTY], frame, SCREEN_WIDTH/2, SCREEN_HEIGHT/2-8);
  else {
    draw_menu_selection(frame, NOR_ROW_TOP +
        (smenu.fbrowser.selector - smenu.fbrowser.seloff) * 16, 0, SCREEN_WIDTH);
    for (unsigned i = 0; i < NORGAMES_ROWS; i++) {
      if (smenu.fbrowser.seloff + i >= smenu.fbrowser.maxentries)
        break;

      const t_flash_game_entry *e = &sdr_state->nordata.games[smenu.fbrowser.seloff + i];
      render_icon(2, NOR_ROW_TOP + i * 16, ICON_GBACART);

      // Animate the row entries if they are too long!
      char szstr[16];
      human_size(szstr, sizeof(szstr), e->numblks * NOR_BLOCK_SIZE);
      if (i == smenu.fbrowser.selector - smenu.fbrowser.seloff)
        draw_rightj_text_color(szstr, frame, SCREEN_WIDTH - 2, NOR_ROW_TOP + i * 16, selection_text_color());
      else
        draw_rightj_text(szstr, frame, SCREEN_WIDTH - 2, NOR_ROW_TOP + i * 16);

      // Animate the row entries if they are too long!
      const char *romname = &e->game_name[e->bnoffset];
      char display[MAX_FN_LEN];if(clean_list){clean_display_name(display,sizeof(display),romname);romname=display;}
      if (i == smenu.fbrowser.selector - smenu.fbrowser.seloff)
        draw_text_ovf_rotate_color(romname, frame, 20, NOR_ROW_TOP + i * 16,
                             SCREEN_WIDTH - 26 - font_width(szstr), &smenu.anim_state, selection_text_color());
      else
        draw_text_ovf(romname, frame, 20, NOR_ROW_TOP + i * 16, SCREEN_WIDTH - 26 - font_width(szstr));
    }

    if (menu_theme < THEME_DSSMM_LIGHT)
      for (unsigned i = 0; i < 240; i += 16)
        render_icon_trans(i, NOR_ROW_TOP + (smenu.fbrowser.selector - smenu.fbrowser.seloff) * 16, 63);
  }

  char tmp[32], tmp1[32], tmp2[32];
  npf_snprintf(tmp, sizeof(tmp), "%u/%d", smenu.fbrowser.selector + 1, smenu.fbrowser.maxentries);
  draw_rightj_text(tmp, frame, SCREEN_WIDTH - 1, 1);

  human_size(tmp1, sizeof(tmp1), smenu.fbrowser.usedblks * NOR_BLOCK_SIZE);
  human_size(tmp2, sizeof(tmp2), NOR_GAMEBLOCK_COUNT * NOR_BLOCK_SIZE);
  npf_snprintf(tmp,sizeof(tmp),"NOR %s/%s",tmp1,tmp2);
  draw_text_ovf(tmp,frame,8,144,140);
  draw_box_outline(frame,156,234,148,158,FT_COLOR);
  unsigned filled=(uint64_t)MIN(smenu.fbrowser.usedblks,NOR_GAMEBLOCK_COUNT)*74/NOR_GAMEBLOCK_COUNT;
  for(unsigned y=150;y<156;++y)
    dma_memset16(frame+y*240+158,dup8(HI_COLOR),(filled&~1u)/2);
}
#endif

/* DE-parity thumbnail decoration: rounded-corner masking (corner pixels
   restored from a pre-blit framebuffer snapshot) and a one-pixel art
   border. Applied on custom-art blit paths only. */
static bool wrap_enabled_for(const char *path)
{
	if(wrap_list_mode == 1) return true;
	if(wrap_list_mode != 2) return false;
	return !(path && !strncasecmp(path, "/SYSTEM", 7) && (path[7] == '/' || path[7] == 0));
}

/* DE Launcher_RoundedCornersForCustom parity: Rounded corners mode
   3 (CUSTOM Only) rounds only art loaded from a CUSTOM folder;
   Full/No Start round all list/carousel art. (Start-screen art uses
   the Full-only gate at its call site, as in DE.) */
static bool thumb_rounded_for(const artwork_info *info)
{
	if(art_rounded_corners == 3)
		return info && info->custom;
	return art_rounded_corners != 0;
}

__attribute__((optimize("Os")))
static bool thumb_pixel_visible(int dx, int dy, int w, int h, bool rounded)
{
	if((unsigned)dx >= (unsigned)w || (unsigned)dy >= (unsigned)h) return false;
	if(!rounded) return true;
	static const uint8_t insets[] = {5, 3, 2, 1, 1};
	int by = dy < h / 2 ? dy : h - 1 - dy;
	int inset = by < 5 ? insets[by] : 0;
	return dx >= inset && dx < w - inset;
}

__attribute__((optimize("Os")))
static void thumb_corner_transfer(volatile uint8_t *frame, int x, int y, int w, int h, uint8_t *saved, bool restore)
{
  unsigned n = 0;
  int dx0 = x < 0 ? -x : 0, dy0 = y < 0 ? -y : 0;
  int dx1 = w < 240 - x ? w : 240 - x, dy1 = h < 160 - y ? h : 160 - y;
  for(int dy = dy0; dy < dy1; dy++)
  {
    if(dy >= 5 && dy < h - 5) continue; /* middle rows are fully visible */
    for(int dx = dx0; dx < dx1; dx++)
      if(!thumb_pixel_visible(dx, dy, w, h, true))
      {
        int sx = x + dx, sy = y + dy;
        if(restore) {
          uint8_t px = saved[n++];
          frame[sy * 240 + sx] = px;
        } else {
          saved[n++] = frame[sy * 240 + sx];
        }
      }
  }
}

__attribute__((optimize("Os"), unused))
static uint8_t art_border_color(bool selected)
{
  switch(art_border_mode)
  {
    case 1: return selected ? HI_COLOR : FT_COLOR;
    case 2: return 0;
    case 3: return FT_COLOR;
    case 4: return SELECTED_TEXT;
    default: return 0;
  }
}

__attribute__((optimize("Os"), unused))
static void thumb_draw_border(volatile uint8_t *frame, int x, int y, int w, int h, uint8_t color, bool rounded)
{
	/* Border pixels are the ring just outside the visible thumb area:
	   the full rectangle outline when square, or the rounded contour
	   (including corner steps) when rounded corners are active. */
	for(int dy = -1; dy <= h; dy++)
	{
		int sy = y + dy;
		if((unsigned)sy >= 160) continue;
		volatile uint8_t *row = frame + sy * 240;
		for(int dx = -1; dx <= w; dx++)
		{
			int sx = x + dx;
			if((unsigned)sx >= 240) continue;
			if(thumb_pixel_visible(dx, dy, w, h, rounded)) continue;
			if(thumb_pixel_visible(dx - 1, dy, w, h, rounded) ||
			   thumb_pixel_visible(dx + 1, dy, w, h, rounded) ||
			   thumb_pixel_visible(dx, dy - 1, w, h, rounded) ||
			   thumb_pixel_visible(dx, dy + 1, w, h, rounded))
				row[sx] = color;
		}
	}
}


/* Compose the list artwork over the already-rendered list, including the
   selection bar: no opaque backing is painted, so the blit's transparency
   mask keeps the selection bar and background visible through transparent
   pixels while opaque pixels cover them. */
static void render_list_artwork(volatile uint8_t *frame, unsigned xoff, unsigned ay,
                                unsigned aw, unsigned ah) {
  bool rounded = thumb_rounded_for(&preview_info);
  uint8_t corner_saved[48];
#ifdef DSSMM_DE_LIST_ART_RAIL
  unsigned w = aw, h = ah;
  if(rounded) thumb_corner_transfer(frame, xoff, ay, w, h, corner_saved, false);
  bool drawn = artwork_blit_scaled((volatile uint16_t *)frame, sdr_state->artwork_pixels,
                                   &preview_info, xoff, ay, w, h);
#else
  (void)aw; (void)ah;
  unsigned w = preview_info.width, h = preview_info.height;
  if(rounded) thumb_corner_transfer(frame, xoff, ay, w, h, corner_saved, false);
  bool drawn = artwork_blit_frame((volatile uint16_t *)frame, sdr_state->artwork_pixels,
                                  &preview_info, xoff, ay);
#endif
  if(drawn) {
    if(rounded) thumb_corner_transfer(frame, xoff, ay, w, h, corner_saved, true);
    if(art_border_mode) thumb_draw_border(frame, xoff, ay, w, h, art_border_color(true), rounded);
  }
}

static void render_browser_list(volatile uint8_t *frame) {
  /* The list always spans the full width; the artwork preview below is
     drawn over the list instead of reserving the right half for it. */
  unsigned list_width = SCREEN_WIDTH;
  // Render bar below to show path URI
  dma_memset16(&frame[240*144], dup8(FG_COLOR), 240*16/2);

  /* Resolve the artwork rectangle before drawing the rows. The selection
     bar runs full width behind the art so transparent pixels reveal it and
     opaque pixels cover it. Names and sizes are clipped around the art
     rectangle (DE parity) so they do not show through its transparent
     canvas. */
  bool art_shown = false;
  unsigned art_x = 0, art_y = 0, art_w = 0, art_h = 0;
  if (artwork_mode && smenu.browser.dispentries > 0 && smenu.browser.selector >= 0) {
    const t_centry *selected = sdr_state->filefilter[smenu.browser.selector];
    char rom[MAX_FN_LEN];
    int n = npf_snprintf(rom, sizeof(rom), "%s%s", smenu.browser.cpath, selected->fname);
    if (n > 0 && (unsigned)n < sizeof(rom)) {
      if (!artwork_cached || artwork_cached_mode != artwork_mode || strcmp(artwork_rom, rom)) {
        strbcpy(artwork_rom, rom, sizeof(artwork_rom));
        artwork_cached_mode = artwork_mode;
        artwork_valid = (selected->isdir ? artwork_load_directory : artwork_load)(rom, artwork_mode - 1,
          (uint8_t *)sdr_state->artwork_pixels, ARTWORK_MAX_PIXELS,
          sdr_state->artwork_bmp_buffer, sizeof(sdr_state->artwork_bmp_buffer), &preview_info);
        artwork_cached = true;  // Cache misses too; avoid SD probes every frame.
      }
      if (artwork_valid) {
        art_shown = true;
#ifdef DSSMM_DE_LIST_ART_RAIL
        /* DE list-art rail geometry: a fixed 90x60 (Title) or 60x60 (Box)
           slot eight pixels from the right edge, Top/Center/Bottom. Chis-only
           because the SD/Lite firmware image is already at its flash limit. */
        art_w = preview_info.width <= 80 ? 60 : 90;
        art_h = 60;
        art_x = SCREEN_WIDTH - 8 - art_w;
        art_y = art_position == 0 ? 27 : art_position == 1 ? 20 + (140 - art_h) / 2 : SCREEN_HEIGHT - 8 - art_h;
        /* Keep the rail above the bottom address bar (16px). */
        if(art_y + art_h > SCREEN_HEIGHT - 16)
          art_y = SCREEN_HEIGHT - 16 - art_h;
#else
        art_x = 120 + (120 - preview_info.width) / 2;
        art_y = 40;
        if(preview_info.height < 92)
          art_y = art_position == 0 ? 40 : art_position == 1 ? 40 + (92 - preview_info.height) / 2 : 40 + 92 - preview_info.height;
        art_h = preview_info.height;
#endif
      }
    }
  }

  if (!smenu.browser.dispentries)
    draw_central_text(msgs[lang_id][MSG_BROW_EMPTY], frame, SCREEN_WIDTH/2, SCREEN_HEIGHT/2-8);
  else {
    for (unsigned i = 0; i < BROWSER_ROWS; i++) {
      if (smenu.browser.seloff + i >= smenu.browser.dispentries)
        break;

      char szstr[16] = {0};
      t_centry *e = sdr_state->filefilter[smenu.browser.seloff + i];

      unsigned iconidx = ishidden(e)        ? ((e->attr & AM_DIR) ? ICON_HFOLDER : ICON_HFILE) :
                         (e->attr & AM_DIR) ? ICON_FOLDER :
                         guessicon(e->fname);

      const unsigned row_y = BROWSER_ROW_TOP + i * 16;
      bool row_hits_art = art_shown && row_y < art_y + art_h && row_y + 16 > art_y;
      if (smenu.browser.selector == smenu.browser.seloff + i)
        draw_menu_selection(frame, row_y, 0, list_width);
      render_icon(2, row_y, iconidx);

      if (!(e->attr & AM_DIR)) {
        human_size(szstr, sizeof(szstr), e->filesize);
        if (!row_hits_art)
          draw_rightj_text_color(szstr, frame, SCREEN_WIDTH - 2, row_y,
            smenu.browser.selector == smenu.browser.seloff + i ? selection_text_color() : FT_COLOR);
      }

      char display[MAX_FN_LEN];const char *shown=e->fname;
      if(clean_list && !(e->attr&AM_DIR)){clean_display_name(display,sizeof(display),shown);shown=display;}
      unsigned text_maxw = list_width - 26 - font_width(szstr);
      if (row_hits_art) {
        unsigned art_room = art_x > 22 ? art_x - 22 : 0;  /* 2px gap after the art edge */
        if (art_room < text_maxw) text_maxw = art_room;
      }
      // Animate the row entries if they are too long!
      if (i == smenu.browser.selector - smenu.browser.seloff)
        draw_text_ovf_rotate_color(shown, frame, 20, row_y, text_maxw, &smenu.anim_state, selection_text_color());
      else
        draw_text_ovf(shown, frame, 20, row_y, text_maxw);
    }

    /* The DS themes use the framebuffer bar alone. Native themes keep the
       tiled OAM bar only when it cannot overlap the artwork layer. */
    const unsigned sel_row_y = BROWSER_ROW_TOP + (smenu.browser.selector - smenu.browser.seloff) * 16;
    bool sel_hits_art = art_shown && sel_row_y < art_y + art_h && sel_row_y + 16 > art_y;
    if (menu_theme < THEME_DSSMM_LIGHT && !sel_hits_art)
      for (unsigned i = 0; i < list_width; i += 16)
        render_icon_trans(i, sel_row_y, 63);
  }

  if (art_shown)
    render_list_artwork(frame, art_x, art_y, art_w, art_h);

  // Draw path, cut left part if necessary.
  draw_text_leftovf(smenu.browser.cpath, frame, 8, 144, SCREEN_WIDTH - 88);
  draw_rightj_text(menu_theme>=THEME_DSSMM_LIGHT?"Start: Home":"Start: Art", frame, SCREEN_WIDTH - 2, 144);

  char selinfo[16];
  npf_snprintf(selinfo, sizeof(selinfo), "%u/%d", smenu.browser.selector + 1, smenu.browser.dispentries);
  draw_rightj_text(selinfo, frame, SCREEN_WIDTH - 1, 1);
}

static unsigned browser_entry_icon(const t_centry *entry) {
  return ishidden(entry)        ? ((entry->attr & AM_DIR) ? ICON_HFOLDER : ICON_HFILE) :
         (entry->attr & AM_DIR) ? ICON_FOLDER : guessicon(entry->fname);
}

/* SD and NOR share one five-image cache and renderer. */
#pragma GCC push_options
#pragma GCC optimize ("Os")
static bool carousel_source_nor(void) {
#ifdef SUPPORT_NORGAMES
  return smenu.menu_tab==MENUTAB_NORBROWSE;
#else
  return false;
#endif
}
static bool carousel_source_recent(void) {
  return smenu.menu_tab==MENUTAB_RECENT;
}
static bool recent_artwork_load_to(const t_rentry *entry,uint8_t *pixels,
    artwork_info *info);
static bool carousel_source_active(void) {
  return carousel_source_recent() || smenu.menu_tab==MENUTAB_ROMBROWSE ||
      carousel_source_nor();
}
static unsigned carousel_source_key(void) {
  return browser_view|(carousel_source_nor()?4:0)|(carousel_source_recent()?8:0);
}
static unsigned carousel_source_count(void) {
  if(carousel_source_recent())return smenu.recent.maxentries;
#ifdef SUPPORT_NORGAMES
  if(carousel_source_nor())return smenu.fbrowser.maxentries;
#endif
  return smenu.browser.dispentries;
}
static int carousel_source_selected(void) {
  if(carousel_source_recent())return smenu.recent.selector;
#ifdef SUPPORT_NORGAMES
  if(carousel_source_nor())return smenu.fbrowser.selector;
#endif
  return smenu.browser.selector;
}
static const char *carousel_entry_name(unsigned index) {
  if(carousel_source_recent()) {
    const t_rentry *entry=&sdr_state->rentries[index];
    return entry->fpath+entry->fname_offset;
  }
#ifdef SUPPORT_NORGAMES
  if(carousel_source_nor()) {
    const t_flash_game_entry *game=&sdr_state->nordata.games[index];
    return game->game_name+game->bnoffset;
  }
#endif
  return sdr_state->filefilter[index]->fname;
}
static bool carousel_entry_path(unsigned index,char *path,size_t capacity) {
  if(carousel_source_recent()) {
    const char *name=sdr_state->rentries[index].fpath;
    size_t length=strlen(name);
    if(length>=capacity)return false;
    memcpy(path,name,length+1);
    return true;
  }
#ifdef SUPPORT_NORGAMES
  if(carousel_source_nor()) {
    const char *name=sdr_state->nordata.games[index].game_name;
    if(strlen(name)>=capacity)return false;
    strbcpy(path,name,capacity);return true;
  }
#endif
  int n=npf_snprintf(path,capacity,"%s%s",smenu.browser.cpath,sdr_state->filefilter[index]->fname);
  return n>0 && (unsigned)n<capacity;
}
static unsigned carousel_entry_icon(unsigned index) {
  if(carousel_source_recent())
    return guessicon(carousel_entry_name(index));
#ifdef SUPPORT_NORGAMES
  if(carousel_source_nor())return ICON_GBACART;
#endif
  return browser_entry_icon(sdr_state->filefilter[index]);
}
static bool carousel_entry_directory(unsigned index) {
  if(carousel_source_recent())return false;
#ifdef SUPPORT_NORGAMES
  if(carousel_source_nor())return false;
#endif
  return sdr_state->filefilter[index]->attr&AM_DIR;
}
static bool carousel_entry_art(unsigned index,const char *path,uint8_t *pixels,artwork_info *info) {
  if(carousel_source_recent())
    return recent_artwork_load_to(&sdr_state->rentries[index],pixels,info);
#ifdef SUPPORT_NORGAMES
  if(carousel_source_nor()) {
    if(artwork_load_named(path,artwork_mode-1,pixels,ARTWORK_MAX_PIXELS,
        sdr_state->artwork_bmp_buffer,sizeof(sdr_state->artwork_bmp_buffer),info))return true;
    if(artwork_mode!=1)return false;
    char code[4];memcpy(code,&sdr_state->nordata.games[index].gamecode,sizeof(code));
    return artwork_load_gamecode(code,pixels,ARTWORK_MAX_PIXELS,
        sdr_state->artwork_bmp_buffer,sizeof(sdr_state->artwork_bmp_buffer),info);
  }
#endif
  return (carousel_entry_directory(index)?artwork_load_directory:artwork_load)(path,artwork_mode-1,
    pixels,ARTWORK_MAX_PIXELS,sdr_state->artwork_bmp_buffer,sizeof(sdr_state->artwork_bmp_buffer),info);
}

#pragma GCC pop_options

/* One bounded SD read per settled frame; hot drawing stays in the renderer. */
__attribute__((optimize("Os")))
static void browser_cache_prepare(const int candidates[ARTWORK_CACHE_SLOTS]) {
  for (unsigned c = 0; c < ARTWORK_CACHE_SLOTS; ++c) {
    int index = candidates[c];
    if (index < 0 || (unsigned)index >= carousel_source_count()) continue;
    char rom[MAX_FN_LEN];
    if(!carousel_entry_path(index,rom,sizeof(rom)))continue;
    unsigned slot=carousel_find_slot(index);
    if(slot<ARTWORK_CACHE_SLOTS && carousel_meta[slot].mode==artwork_mode &&
        !strcmp(carousel_meta[slot].rom,rom))continue;
    if(slot==ARTWORK_CACHE_SLOTS)for(unsigned s=0;s<ARTWORK_CACHE_SLOTS;++s) {
      bool keep=false;
      if(carousel_meta[s].cached)for(unsigned c=0;c<ARTWORK_CACHE_SLOTS;++c)
        if(candidates[c]==carousel_meta[s].index)keep=true;
      if(!keep){slot=s;break;}
    }
    if(slot==ARTWORK_CACHE_SLOTS)continue;
    if(carousel_hot_valid && carousel_meta[slot].cached &&
        carousel_meta[slot].index==carousel_hot_index)carousel_hot_valid=false;
    carousel_meta[slot].index=index;
    strbcpy(carousel_meta[slot].rom, rom, MAX_FN_LEN);
    carousel_meta[slot].mode = artwork_mode;
    carousel_meta[slot].valid=carousel_entry_art(index,rom,
        (uint8_t *)sdr_state->carousel_art[slot].pixels,&carousel_meta[slot].info);
    carousel_meta[slot].cached = true;
    if (index==candidates[0] || index==candidates[1] || index==candidates[2]) {
      browser_fast_reuse = false;
      browser_fast_valid[0] = browser_fast_valid[1] = false;
    }
    break;
  }
}

static void carousel_background_restore_rects(volatile uint8_t *frame,
    const browser_carousel_item *items, unsigned count) {
  const uint8_t *cache = (const uint8_t *)CAROUSEL_BG_CACHE_ADDR;
  for (unsigned i = 0; i < count; ++i) {
    /* Expand by a pixel each side: the blit path even-aligns x/width
       (and recenters 80px box art), so layout rect edges can differ
       from drawn rect edges by a column. */
    int x0 = (items[i].x - 1 < 0 ? 0 : items[i].x - 1) & ~1;
    int x1 = items[i].x + (int)items[i].w + 1 > 240 ? 240 : (items[i].x + (int)items[i].w + 2) & ~1;
    int y0 = items[i].y < 16 ? 16 : items[i].y;
    int y1 = items[i].y + (int)items[i].h > 160 ? 160 : items[i].y + (int)items[i].h;
    if (x1 <= x0 || y1 <= y0) continue;
    for (int y = y0; y < y1; ++y)
      dma_memcpy16(frame + y * 240 + x0, cache + y * 240 + x0, (x1 - x0) / 2);
  }
}

/* Restore one halfword-aligned rect of the cached decoded
   background (name-text band during motion; see below). */
static void carousel_background_restore_rect(volatile uint8_t *frame,
    int x0, int y0, int x1, int y1) {
  const uint8_t *cache = (const uint8_t *)CAROUSEL_BG_CACHE_ADDR;
  x0 &= ~1;
  x1 &= ~1;
  if(x0 < 0) x0 = 0;
  if(x1 > 240) x1 = 240;
  if(y0 < 16) y0 = 16;
  if(y1 > 160) y1 = 160;
  for(int y = y0; y < y1; ++y)
    dma_memcpy16(frame + y * 240 + x0, cache + y * 240 + x0, (x1 - x0) / 2);
}

/* Ensure the decoded carousel background for (dark,kind) is cached
   and present in frame. Returns false when kind is not a carousel
   background (caller draws it directly). During motion with a
   valid cache this does nothing: render_browser_carousel restores
   only the item and name-text rects. */
static bool carousel_background_frame(volatile uint8_t *frame, bool dark, unsigned kind) {
  if (kind != DSSMM_BG_HORIZONTAL && kind != DSSMM_BG_VERTICAL) return false;
  if (carousel_bg_cache_kind == (int)kind && carousel_bg_cache_dark == dark) {
    if (browser_motion_offset == 0)
      dma_memcpy32(frame, (const void *)CAROUSEL_BG_CACHE_ADDR, 240 * 160 / 4);
    return true;
  }
  dssmm_background_draw((volatile uint8_t *)CAROUSEL_BG_CACHE_ADDR, dark, kind);
  carousel_bg_cache_kind = (int)kind;
  carousel_bg_cache_dark = dark;
  carousel_prev_kind[0] = carousel_prev_kind[1] = -1;
  dma_memcpy32(frame, (const void *)CAROUSEL_BG_CACHE_ADDR, 240 * 160 / 4);
  return true;
}

static void render_browser_carousel(volatile uint8_t *frame, bool vertical) {
  /* Native themes never populate the DS background cache; drop any stale
     DS entry so motion restores cannot replay it under a native theme. */
  if(menu_theme<THEME_DSSMM_LIGHT) carousel_bg_cache_kind = -1;
  unsigned count=carousel_source_count();
  int selected=carousel_source_selected();
  if (!browser_fast_reuse) {
    /* DS backgrounds were drawn once by menu_render before the header. */
    if(menu_theme<THEME_DSSMM_LIGHT)
      dma_memset16(&frame[240 * 16],dup8(BG_COLOR),240*(144-16)/2);
  } else {
    unsigned tx = vertical ? 98 : 42, ty = vertical ? 85 : 122;
    unsigned tw = vertical ? 136 : 156;
    unsigned bg_kind = vertical ? DSSMM_BG_VERTICAL : DSSMM_BG_HORIZONTAL;
    /* dssmm_background_clear reproduces only the SD_LIST scanlines; the
       carousel streams differ, so restore the band from the decoded cache
       when it matches (same rects as the motion path). */
    if(menu_theme>=THEME_DSSMM_LIGHT &&
       carousel_bg_cache_kind == (int)bg_kind &&
       carousel_bg_cache_dark == (menu_theme==THEME_DSSMM_DARK))
      carousel_background_restore_rect(frame, tx, ty, tx + tw, ty + 16);
    else if(menu_theme>=THEME_DSSMM_LIGHT)dssmm_background_clear(frame,menu_theme==THEME_DSSMM_DARK,tx,ty,tw,16);
    else for (unsigned row = 0; row < 16; ++row)
      dma_memset16(frame + (ty+row)*240 + tx, dup8(BG_COLOR), tw/2);
    if(menu_theme<THEME_DSSMM_LIGHT)dma_memset16(frame+144*240,dup8(BG_COLOR),240*16/2);
  }

  if (!count) {
    draw_central_text(msgs[lang_id][MSG_BROW_EMPTY], frame, 120, 72);
  } else {
    bool wrap = wrap_enabled_for(carousel_source_recent() || carousel_source_nor() ? NULL : smenu.browser.cpath);
    browser_carousel_item items[3];
    unsigned item_count = browser_carousel_layout(vertical, selected,
        count, browser_motion_offset, wrap, side_size, vertical_side_align, horizontal_side_align, items);
    /* During motion the caller skipped the full background decode;
       restore only the vacated/current item rects from the cached
       decoded background instead of recompositing the whole frame. */
    if(browser_motion_offset != 0) {
      unsigned bg_kind = vertical ? DSSMM_BG_VERTICAL : DSSMM_BG_HORIZONTAL;
      if(carousel_bg_cache_kind == (int)bg_kind &&
         carousel_bg_cache_dark == (menu_theme==THEME_DSSMM_DARK)) {
        unsigned page = ((uintptr_t)frame >= 0x0600A000u) ? 1 : 0;
        if(carousel_prev_kind[page] == (int)bg_kind)
          carousel_background_restore_rects(frame, carousel_prev_items[page], carousel_prev_count[page]);
        carousel_background_restore_rects(frame, items, item_count);
        /* The name text is drawn after the items and overlaps no
           item rect: restore its band from the cached background
           too, or the previous selection's name ghosts under the
           incoming one for the length of the shorter name. */
        if(menu_theme>=THEME_DSSMM_LIGHT) {
          if(vertical)
            carousel_background_restore_rect(frame, 98, 85, 234, 101);
          else
            carousel_background_restore_rect(frame, 42, 122, 198, 138);
        }
      }
    }
    /* Populate one missing slot per settled frame, selected entry first. */
    int candidates[ARTWORK_CACHE_SLOTS] = {selected, selected-1, selected+1, selected-2, selected+2};
    for(unsigned c=0;c<ARTWORK_CACHE_SLOTS;++c)
      candidates[c]=browser_carousel_index(candidates[c],count,wrap);
    if(artwork_mode && browser_motion_offset==0)browser_cache_prepare(candidates);
    int focus_index = selected;
    for (unsigned i = 0; i < item_count; ++i) {
      const browser_carousel_item *item = &items[i];
      if (item->focused) focus_index = item->index;
      /* Skip fully offscreen items: they waste cycles on blit/fallback and
       * cause visible edge-icon flicker when clamped to screen bounds. */
      if (item->x + (int)item->w <= 0 || item->x >= 240 ||
          item->y + (int)item->h <= 16 || item->y >= 160)
        continue;
      unsigned slot=carousel_find_slot(item->index);
      char rom[MAX_FN_LEN];
      bool have_path=carousel_entry_path(item->index,rom,sizeof(rom));
      bool drawn = false;
      if (artwork_mode && have_path &&
          slot<ARTWORK_CACHE_SLOTS && carousel_meta[slot].cached && carousel_meta[slot].valid &&
          carousel_meta[slot].mode == artwork_mode &&
          !strcmp(carousel_meta[slot].rom, rom)) {
        const artwork_info *info = &carousel_meta[slot].info;
        const uint16_t *pixels = sdr_state->carousel_art[slot].pixels;
        if (item->focused) {
          unsigned generation;
          uint16_t *hot_pixels=menu_workspace_artwork(&generation);
          if (hot_pixels) {
            if (!carousel_hot_valid || carousel_hot_index != item->index ||
                carousel_hot_generation != generation) {
              dma_memcpy16(hot_pixels, pixels, info->width*info->height/2);
              carousel_hot_index = item->index;
              carousel_hot_generation = generation;
              carousel_hot_valid = true;
            }
            pixels = hot_pixels;
          }
        }
        int x = item->x;
        unsigned width = item->w, height = item->h;
        if (info->width == 80) { width = height; x += (item->w - width) / 2; }

        x &= ~1u;
        width &= ~1u;
        bool rounded = thumb_rounded_for(info);
        uint8_t corner_saved[48];
        bool corner_saved_on = false;
        if(!browser_fast_reuse && rounded) {
          thumb_corner_transfer(frame, x, item->y, width, height, corner_saved, false);
          corner_saved_on = true;
        }
        if (browser_fast_reuse) drawn = true;
        else if (width == info->width && height == info->height && x >= 0 && x+(int)width <= 240 && item->y >= 16 && item->y+(int)height <= 160)
          drawn = artwork_blit_frame((volatile uint16_t *)frame,
              pixels, info, x,
              item->y);
        else
          drawn = artwork_blit_scaled_cropped((volatile uint16_t *)frame,
              pixels, info, x, item->y, width, height);
        if (drawn && !browser_fast_reuse) {
          if (corner_saved_on) thumb_corner_transfer(frame, x, item->y, width, height, corner_saved, true);
          if (art_border_mode) thumb_draw_border(frame, x, item->y, width, height, art_border_color(item->focused), rounded);
        }
      }
      if (!drawn) {
        unsigned icon_x = MAX(0, MIN(224, item->x + item->w/2 - 8));
        unsigned icon_y = MAX(16, MIN(128, item->y + item->h/2 - 8));

        render_icon(icon_x, icon_y, carousel_entry_icon(item->index));
      }
    }

    { unsigned page = ((uintptr_t)frame >= 0x0600A000u) ? 1 : 0;
      memcpy(carousel_prev_items[page], items, item_count * sizeof(browser_carousel_item));
      carousel_prev_count[page] = item_count;
      carousel_prev_kind[page] = vertical ? DSSMM_BG_VERTICAL : DSSMM_BG_HORIZONTAL; }
    char display[MAX_FN_LEN];const char *shown=carousel_entry_name(focus_index);
    if(clean_list && !carousel_entry_directory(focus_index)){clean_display_name(display,sizeof(display),shown);shown=display;}
    if (vertical)
      draw_text_ovf_rotate(shown, frame, 98, 85,
                           136, &smenu.anim_state);
    else if(font_width(shown)<=154)
      draw_central_text_ovf(shown,frame,120,122,154);
    else
      draw_text_ovf_rotate(shown, frame, 43, 122, 154, &smenu.anim_state);
  }

  if(menu_theme<THEME_DSSMM_LIGHT) {
  draw_text_leftovf(carousel_source_recent()?"Recents":
      carousel_source_nor()?"NOR Flash":smenu.browser.cpath,
      frame, 8, 144, SCREEN_WIDTH - 88);
  draw_rightj_text(menu_theme>=THEME_DSSMM_LIGHT?"Start: Home":"Start: Art", frame, SCREEN_WIDTH - 2, 144);
  }
  char selinfo[16];
  npf_snprintf(selinfo, sizeof(selinfo), "%u/%u", (unsigned)(selected+1), count);
  draw_rightj_text(selinfo, frame, SCREEN_WIDTH - 1, 1);
}

/* DE parity: with List folders on, an SD folder holding no launchable
   files renders as a list even when a carousel view is selected. */
static bool browser_entry_launchable(const char *fname)
{
  const char *ext = strrchr(fname, '.');
  if(!ext)
    return false;
  ext++;
  return !strcasecmp(ext, "gba") || get_emu_info(ext) != NULL ||
         pogo_plugin_extension(fname) != NULL;
}

static bool browser_folders_only(void)
{
  static unsigned folders_only_frame = 0xFFFFFFFFu;
  static bool folders_only_result = false;
  /* Called up to four times per frame (fast-path/background/render);
     memoize within the frame: directory contents cannot change
     mid-frame, and the full scan is O(dispentries). */
  if(folders_only_frame == frame_count) return folders_only_result;
  folders_only_frame = frame_count;
  folders_only_result = false;
  if(!list_folders || !browser_view || smenu.menu_tab != MENUTAB_ROMBROWSE ||
     smenu.browser.dispentries <= 0)
    return folders_only_result;
  for(int i = 0; i < smenu.browser.dispentries; i++)
  {
    const t_centry *entry = sdr_state->filefilter[i];
    if(entry && !entry->isdir && browser_entry_launchable(entry->fname))
      return folders_only_result;
  }
  folders_only_result = true;
  return folders_only_result;
}

void render_browser(volatile uint8_t *frame) {
  if ((browser_view == 1 || browser_view == 2) && !browser_folders_only())
    render_browser_carousel(frame, browser_view == 2);
  else
    render_browser_list(frame);
}

/* Text-heavy dialogs favor size; browser/font pixel loops keep O2. */
#pragma GCC optimize ("Os")

/* No cartridge assets are safe after a failed full-ROM transfer. */
static void render_restart_required(volatile uint8_t *frame) {
  font_set_style(FONT_STYLE_DSSMM);
  MEM_PALETTE[BG_COLOR]=0x7fff;
  MEM_PALETTE[FT_COLOR]=0;
  dma_memset16(frame,dup8(BG_COLOR),240*160/2);
  draw_box_outline(frame,8,232,32,128,FT_COLOR);
  draw_central_text("Game loading failed",frame,120,46);
  draw_central_text("Restart the console",frame,120,76);
  draw_central_text("before continuing.",frame,120,92);
}

void render_fw_flash_popup(volatile uint8_t *frame) {
  // Opaque notification panel hides the browser underneath.
  if(menu_theme>=THEME_DSSMM_LIGHT)draw_lined_panel(frame);
  else draw_box_full(frame, 2, 240-2, 18, 158, FT_COLOR, BG_COLOR);

  draw_central_text(msgs[lang_id][MSG_FWUPD_MENU], frame, 120, 30);

  draw_box_outline(frame, 16, 224, 64, 92, FG_COLOR);
  if (spop.p.update.issfw) {
    char tmp[32];
    npf_snprintf(tmp, sizeof(tmp), "SuperFW (ver %lu.%lu)",
                 spop.p.update.superfw_ver >> 16,
                 spop.p.update.superfw_ver & 0xFFFF);
    draw_central_text(tmp, frame, 120, 70);
  } else {
    draw_central_text(msgs[lang_id][MSG_FWUPD_UNK], frame, 120, 70);
  }

  const char *smsg[] = {
    msgs[lang_id][MSG_FWUPD_GO],
    msgs[lang_id][MSG_FWUPD_LOADING],
    msgs[lang_id][MSG_FWUPD_CHECKING],
    msgs[lang_id][MSG_FWUPD_ERASING],
    msgs[lang_id][MSG_FWUPD_PROGRAM],
  };

  draw_central_text(smsg[spop.p.update.curr_state], frame, 120, 120);
}

void render_sav_menu_popup(volatile uint8_t *frame) {
  // Render a box to give a pop-up feeling
  if(menu_theme<THEME_DSSMM_LIGHT)draw_box_outline(frame, 2, 240-2, 18, 158, FG_COLOR);

  for (unsigned i = 0; i < 3; i++) {
    draw_button_box(frame, 20, 220, 32 + 28 * i, 32 + 28 * i + 20, spop.selector == i);
    draw_text_ovf(msgs[lang_id][MSG_SAVOPT_OPT0 + i], frame, 24, 34 + 28 * i, 192);
  }
  draw_button_box(frame, 20, 220, 124, 144, spop.selector == SavQuit);
  draw_central_text(msgs[lang_id][MSG_CANCEL], frame, 120, 126);
}

static void render_gbarom_info(volatile uint8_t *frame, const char *dispname,
                               bool issf, const char *gcode, uint8_t ver, int save_type) {
  char tmp[64];
  if(menu_theme>=THEME_DSSMM_LIGHT)
    draw_central_text_ovf(msgs[lang_id][MSG_GBALOAD_MINFO],frame,120,23,192);
  else
    draw_text_ovf(msgs[lang_id][MSG_GBALOAD_MINFO],frame,24,23,192);

  const char *romname = file_basename(dispname);
  draw_text_ovf_rotate(romname, frame, 12, 52, SCREEN_WIDTH-24, &spop.anim);

  npf_snprintf(tmp, sizeof(tmp), msgs[lang_id][MSG_LOADINFO_GAME], gcode, ver);
  draw_text_ovf(tmp, frame, 12, 82, SCREEN_WIDTH - 24);

  if (save_type < 0)
    draw_text_ovf(msgs[lang_id][MSG_LOADINFO_UNKW], frame, 12, 102, SCREEN_WIDTH - 24);
  else if (issf)
    draw_text_ovf("SuperFW firmware", frame, 12, 102, SCREEN_WIDTH - 24);
  else {
    const char *stype[] = {
      msgs[lang_id][MSG_SAVETYPE_NONE],       // SaveTypeNone
      msgs[lang_id][MSG_SAVETYPE_SRAM],       // SaveTypeSRAM
      msgs[lang_id][MSG_SAVETYPE_EEPROM],     // SaveTypeEEPROM4K
      msgs[lang_id][MSG_SAVETYPE_EEPROM],     // SaveTypeEEPROM64K
      msgs[lang_id][MSG_SAVETYPE_FLASH],      // SaveTypeFlash512K
      msgs[lang_id][MSG_SAVETYPE_FLASH],      // SaveTypeFlash1024K
    };
    const char *ssize[] = {
      "0KB",       // SaveTypeNone
      "32KB",      // SaveTypeSRAM
      "0.5KB",     // SaveTypeEEPROM4K
      "8KB",       // SaveTypeEEPROM64K
      "64KB",      // SaveTypeFlash512K
      "128KB",     // SaveTypeFlash1024K
    };

    npf_snprintf(tmp, sizeof(tmp), msgs[lang_id][MSG_LOADINFO_SAVE], stype[save_type], ssize[save_type]);
    draw_text_ovf(tmp, frame, 12, 102, SCREEN_WIDTH - 24);
  }

  if(menu_theme<THEME_DSSMM_LIGHT)draw_box_full(frame, 20, 220, 132, 152, FG_COLOR, HI_COLOR);
}

static const char *render_gbarom_patching(volatile uint8_t *frame, const t_load_gba_info *info, int selector) {
  char tmp[64];
  if (menu_theme >= THEME_DSSMM_LIGHT)
    draw_menu_selection(frame, 44 + 18*selector, 8, 232);
  if(menu_theme>=THEME_DSSMM_LIGHT)
    draw_central_text_ovf(msgs[lang_id][MSG_GBALOAD_MPATCH],frame,120,23,192);
  else
    draw_text_ovf(msgs[lang_id][MSG_GBALOAD_MPATCH],frame,24,23,192);
  uint8_t c0=popup_row_text(0,selector), c1=popup_row_text(1,selector);
  uint8_t c2=popup_row_text(2,selector), c3=popup_row_text(3,selector);
  uint8_t c4=popup_row_text(4,selector);
  draw_text_ovf_color(msgs[lang_id][MSG_DEFS_PATCH], frame, 12, 44, 116, c0);
  draw_text_ovf_color(ds_maybe_strip(menu_theme>=THEME_DSSMM_LIGHT,msgs[lang_id][MSG_PATCH_TYPE0 + info->patch_type],tmp,sizeof(tmp)), frame, 132, 44, 96, c0);
  draw_text_ovf_color(msgs[lang_id][MSG_LOADER_SAVET], frame, 12, 62, 116, c1);
  draw_text_ovf_color(ds_maybe_strip(menu_theme>=THEME_DSSMM_LIGHT,msgs[lang_id][MSG_LOADER_ST0 + (info->use_dsaving ? 0 : 1)],tmp,sizeof(tmp)), frame, 132, 62, 96, c1);
  draw_text_ovf_color(msgs[lang_id][MSG_LOADER_MENU], frame, 12, 80, 116, c2);
  draw_text_ovf_color(ds_maybe_strip(menu_theme>=THEME_DSSMM_LIGHT,msgs[lang_id][info->ingame_menu_enabled ? MSG_KNOB_ENABLED : MSG_KNOB_DISABLED],tmp,sizeof(tmp)), frame, 132, 80, 96, c2);
  draw_text_ovf_color(msgs[lang_id][MSG_LOADER_RTCE], frame, 12, 98, 116, c3);
  draw_text_ovf_color(ds_maybe_strip(menu_theme>=THEME_DSSMM_LIGHT,msgs[lang_id][info->rtc_patch_enabled ? MSG_KNOB_ENABLED : MSG_KNOB_DISABLED],tmp,sizeof(tmp)), frame, 132, 98, 96, c3);

  draw_text_ovf_color(msgs[lang_id][MSG_LOADER_PTCH], frame, 12, 116, 116, c4);
  if(menu_theme<THEME_DSSMM_LIGHT)draw_box_outline(frame, 170 - 20, 170 + 20, 115, 133, FG_COLOR);
  draw_central_text_color("▸", frame, 170, 116, c4);

  return (selector == GBALoadPatch) ? msgs[lang_id][MSG_PATCH_TYPE_I0 + info->patch_type] :
         (selector == GBASavePatch) ? msgs[lang_id][MSG_LOADER_ST_I0 + (info->use_dsaving ? 0 : 1)] :
         (selector == GBAInGameMen) ? msgs[lang_id][MSG_INGAME_I] :
         (selector == GBARTCPatch)  ? msgs[lang_id][MSG_PATCHRTC_I] :
         (selector == GBAPatchGen)  ? msgs[lang_id][MSG_PATCHE_I] : NULL;
}

static const char *render_gbarom_loading(volatile uint8_t *frame, const t_load_gba_lcfg *data, bool rtc_patching, int selector) {
  if (menu_theme >= THEME_DSSMM_LIGHT)
    draw_menu_selection(frame, 44 + 18*selector, 8, 232);
  char tmp[64];
  if(menu_theme>=THEME_DSSMM_LIGHT)
    draw_central_text_ovf(msgs[lang_id][MSG_GBALOAD_OPTS],frame,120,23,192);
  else
    draw_text_ovf(msgs[lang_id][MSG_GBALOAD_OPTS],frame,24,23,192);
  uint8_t c0=popup_row_text(0,selector), c1=popup_row_text(1,selector);
  uint8_t c2=popup_row_text(2,selector), c3=popup_row_text(3,selector);
  uint8_t c4=popup_row_text(4,selector);
  draw_text_ovf_color(msgs[lang_id][MSG_LOADER_LOADP], frame, 12, 44, 116, c0);
  draw_text_ovf_color(ds_maybe_strip(menu_theme>=THEME_DSSMM_LIGHT,msgs[lang_id][MSG_LOADER_LOADP0 + data->sram_load_type],tmp,sizeof(tmp)), frame, 132, 44, 96, c0);
  draw_text_ovf_color(msgs[lang_id][MSG_LOADER_SAVEP], frame, 12, 62, 116, c1);
  draw_text_ovf_color(ds_maybe_strip(menu_theme>=THEME_DSSMM_LIGHT,msgs[lang_id][MSG_LOADER_SAVEP0 + data->sram_save_type],tmp,sizeof(tmp)), frame, 132, 62, 96, c1);
  draw_text_ovf_color(msgs[lang_id][MSG_DEF_RTCVAL], frame, 12, 80, 116, c2);
  if (rtc_patching) {
    t_dec_date d;
    timestamp2date(data->rtcval, &d);
    npf_snprintf(tmp, sizeof(tmp), "%02d/%02d/%02d %02d:%02d",
      d.year, d.month, d.day, d.hour, d.min);
    draw_text_ovf_color(tmp, frame, 112, 80, 120, c2);
  }
  else
    draw_text_ovf_color("-", frame, 132, 80, 96, c2);
  draw_text_ovf_color(msgs[lang_id][MSG_SETT_LDCHT], frame, 12, 98, 116, c3);
  draw_text_ovf_color(ds_maybe_strip(menu_theme>=THEME_DSSMM_LIGHT,msgs[lang_id][data->use_cheats ? MSG_KNOB_ENABLED : MSG_KNOB_DISABLED],tmp,sizeof(tmp)), frame, 132, 98, 96, c3);

  if(menu_theme<THEME_DSSMM_LIGHT)draw_box_outline(frame, 170 - 20, 170 + 20, 115, 133, FG_COLOR);
  draw_text_ovf_color(msgs[lang_id][MSG_SETT_REMEMB], frame, 12, 116, 116, c4);
  render_icon(170-8, 116, ICON_DISK);

  return (selector == GBALdSetLoadP) ? msgs[lang_id][MSG_LOADER_LOADP_I0 + data->sram_load_type] :
         (selector == GBALdSetSaveP) ? msgs[lang_id][MSG_LOADER_SAVEP_I0 + data->sram_save_type] :
         (selector == GBALdSetCheats && !enable_cheats) ? msgs[lang_id][MSG_CHEATSDIS_I] :
         (selector == GBALdSetCheats && !data->cheats_found) ? msgs[lang_id][MSG_CHEATSNOA_I] :
         (selector == GBALdRemember) ? msgs[lang_id][MSG_REMEMB_I] : NULL;
}

static void render_gba_action(volatile uint8_t *frame, const char *label, bool selectable) {
  unsigned y=134;
  if(menu_theme>=THEME_DSSMM_LIGHT) {
    draw_menu_selection(frame,y,8,232);
    draw_central_text_ovf_color(label, frame, 120, y, 192, selection_text_color());
  } else {
    draw_central_text_ovf(label, frame, 120, y, 192);
  }
  if (selectable && menu_theme<THEME_DSSMM_LIGHT) {
    draw_text_ovf("<", frame, 12, y, 16);
    draw_rightj_text(">", frame, 228, y);
  }
}

static void render_gba_help(volatile uint8_t *frame, const char *text) {
  if (!text)return;
  unsigned y=menu_theme>=THEME_DSSMM_LIGHT?(menu_font==FONT_STYLE_DSSMM?135:133):137;
  if (font_width(text)>SCREEN_WIDTH-20)
    draw_text_ovf_rotate(text,frame,10,y,SCREEN_WIDTH-20,&spop.anim);
  else
    draw_central_text_ovf(text,frame,SCREEN_WIDTH/2,y,SCREEN_WIDTH-20);
}

static void draw_frame_pixel(volatile uint8_t *frame, unsigned x, unsigned y, uint8_t color) {
  volatile uint16_t *pair=(volatile uint16_t *)(frame+y*SCREEN_WIDTH+(x&~1u));
  uint16_t pixel=*pair;
  /* Mode 4 VRAM only supports halfword writes. */
  *pair=x&1?(pixel&0x00ff)|((uint16_t)color<<8):(pixel&0xff00)|color;
}

static void draw_arrow_row(volatile uint8_t *frame, unsigned y, unsigned left,
                           unsigned width, uint8_t color) {
  if (left&1) {
    draw_frame_pixel(frame,left++,y,color);
    --width;
  }
  if (width&1) {
    --width;
    draw_frame_pixel(frame,left+width,y,color);
  }
  if (width)
    dma_memset16(frame+y*SCREEN_WIDTH+left,dup8(color),width/2);
}

static void draw_tab_letter(volatile uint8_t *frame, unsigned center_x, uint8_t color, bool right) {
  static const uint8_t glyphs[2][7]={
    {0x10,0x10,0x10,0x10,0x10,0x10,0x1f},
    {0x1e,0x11,0x11,0x1e,0x14,0x12,0x11}
  };
  const uint8_t *glyph=glyphs[right?1:0];
  unsigned x0=center_x-2;
  for(unsigned y=0;y<7;++y)
    for(unsigned x=0;x<5;++x)if(glyph[y]&(1u<<(4-x))) {
      draw_frame_pixel(frame,x0+x,27+y,color);
    }
}

static void render_gba_tab_hints(volatile uint8_t *frame) {
  uint8_t arrow_color=menu_theme>=THEME_DSSMM_LIGHT?FT_COLOR:BG_COLOR;
  uint8_t letter_color=menu_theme>=THEME_DSSMM_LIGHT?BG_COLOR:FT_COLOR;
  static const uint8_t arrow_widths[]={4,8,12,16,18,20,20,18,16,12,8,4};
  for(unsigned row=0;row<sizeof(arrow_widths);++row) {
    int width=arrow_widths[row];
    int y=25+row;
    int left=27-width,right=212;
    draw_arrow_row(frame,y,left,width,arrow_color);
    draw_arrow_row(frame,y,right,width,arrow_color);
  }
  draw_tab_letter(frame,22,letter_color,false);
  draw_tab_letter(frame,217,letter_color,true);
}

void render_gba_load_popup(volatile uint8_t *frame) {
  if(menu_theme<THEME_DSSMM_LIGHT)draw_box_outline(frame, 2, 240-2, 18, 158, FG_COLOR);
  render_gba_tab_hints(frame);

  const t_load_gba_info *info = &spop.p.load.i;
  const t_patch *p = get_game_patch(info);
  const char *ht = NULL;
  switch (spop.submenu) {
  case GbaLoadPopInfo:
    render_gbarom_info(frame, info->romfn, is_superfw(&info->romh), info->gcode,
                       info->romh.version, p ? p->save_mode : -1);
    #ifdef SUPPORT_NORGAMES
    render_gba_action(frame, gba_write_nor ? "Write GBA ROM to NOR" : msgs[lang_id][MSG_LOAD_GBA], true);
    #else
    render_gba_action(frame, msgs[lang_id][MSG_LOAD_GBA], false);
    #endif
    break;
  case GbaLoadPopLoadS:
    ht = render_gbarom_loading(frame, &spop.p.load.l, info->rtc_patch_enabled, spop.selector);
    break;
  case GbaLoadPopPatch:
    ht = render_gbarom_patching(frame, &spop.p.load.i, spop.selector);
    break;
  };

  // Show some help if necessary
  render_gba_help(frame,ht);

  if (spop.submenu != GbaLoadPopInfo) {
    const unsigned offy = 43;
    if (menu_theme < THEME_DSSMM_LIGHT)
    for (unsigned i = 8; i < 232; i += 16) {
      render_icon_trans(i, offy + 0 + spop.selector * 18, 63);
      render_icon_trans(i, offy + 2 + spop.selector * 18, 63);
    }
  }
}

void render_filemgr(volatile uint8_t *frame) {
  // Draw the file name and the options available
  if(menu_theme<THEME_DSSMM_LIGHT)draw_box_outline(frame, 2, 240-2, 18, 158, FG_COLOR);

  t_centry *e = sdr_state->filefilter[smenu.browser.selector];
  const char *bn = file_basename(e->fname);

  unsigned twidth = font_width(bn);
  if (twidth > SCREEN_WIDTH - 20)
    draw_text_ovf_rotate(bn, frame, 10, 32, SCREEN_WIDTH - 20, &spop.anim);
  else
    draw_central_text_ovf(bn, frame, SCREEN_WIDTH/2, 32, SCREEN_WIDTH - 20);

  for (unsigned i = 0; i < FiMgrCNT; i++)
    draw_button_box(frame, 20, 220, 60 + i*30, 80 + i*30, i == spop.selector);

  draw_text_ovf_color(msgs[lang_id][MSG_FMGR_DEL], frame, 24, 62 + 30*FiMgrDelete, 192,
    FiMgrDelete == spop.selector ? selection_text_color() : FT_COLOR);
  draw_text_ovf_color(msgs[lang_id][(e->attr & AM_HID) ? MSG_FMGR_UNHIDE : MSG_FMGR_HIDE], frame, 24, 62 + 30*FiMgrHide, 192,
    FiMgrHide == spop.selector ? selection_text_color() : FT_COLOR);

  #ifdef SUPPORT_NORGAMES
  draw_text_ovf_color(msgs[lang_id][MSG_NOR_WRITE], frame, 24, 62 + 30*FiMgrWriteNOR, 192,
    FiMgrWriteNOR == spop.selector ? selection_text_color() : FT_COLOR);
  #endif
}


#ifdef SUPPORT_NORGAMES
void render_gba_norwrite(volatile uint8_t *frame) {
  if(menu_theme<THEME_DSSMM_LIGHT)draw_box_outline(frame, 2, 240-2, 18, 158, FG_COLOR);
  render_gba_tab_hints(frame);

  if (spop.submenu == GbaLoadPopInfo) {
    const t_load_gba_info *info = &spop.p.norwr.i;
    const t_patch *p = get_game_patch(info);
    render_gbarom_info(frame, info->romfn, is_superfw(&info->romh),
                       info->gcode, info->romh.version, p ? p->save_mode : -1);
    render_gba_action(frame,msgs[lang_id][MSG_NOR_WRITE],false);
  } else {
    const char *ht = render_gbarom_patching(frame, &spop.p.norwr.i, spop.selector);
    render_gba_help(frame,ht);
    const unsigned offy = 43;
    if (menu_theme < THEME_DSSMM_LIGHT)
    for (unsigned i = 8; i < 232; i += 16) {
      render_icon_trans(i, offy + 0 + spop.selector * 18, 63);
      render_icon_trans(i, offy + 2 + spop.selector * 18, 63);
    }
  }
}

void render_gba_norload(volatile uint8_t *frame) {
  if(menu_theme<THEME_DSSMM_LIGHT)draw_box_outline(frame, 2, 240-2, 18, 158, FG_COLOR);
  render_gba_tab_hints(frame);

  const t_flash_game_entry *e = spop.p.norld.e;
  if (spop.submenu == GbaLoadPopInfo) {
    int save_type = GET_GATTR_SAVEM(e->gattrs);
    char gcode[5] = {
      e->gamecode & 0xFF, (e->gamecode >> 8) & 0xFF, (e->gamecode >> 16) & 0xFF, e->gamecode >> 24, 0
    };
    render_gbarom_info(frame, e->game_name, false, gcode, e->gamever, save_type);
    render_gba_action(frame,msgs[lang_id][MSG_NOR_LAUNCH],false);
  } else {
    bool rtc_patching = e->gattrs & GATTR_RTC;
    const char *ht = render_gbarom_loading(frame, &spop.p.norld.l, rtc_patching, spop.selector);
    render_gba_help(frame,ht);
    const unsigned offy = 43;
    if (menu_theme < THEME_DSSMM_LIGHT)
    for (unsigned i = 8; i < 232; i += 16) {
      render_icon_trans(i, offy + 0 + spop.selector * 18, 63);
      render_icon_trans(i, offy + 2 + spop.selector * 18, 63);
    }
  }
}
#endif

void render_popupq(volatile uint8_t *frame, unsigned fcnt) {
  if(menu_theme<THEME_DSSMM_LIGHT)draw_box_outline(frame, 2, 240-2, 18, 158, FG_COLOR);

  // Draw question and two buttons
  draw_central_text_wrapped(spop.qpop.message, frame, SCREEN_WIDTH/2, 32, SCREEN_WIDTH - 20);

  if (spop.qpop.option == 0) {
    draw_box_full(frame, 20, 220, 90, 90 + 20, FG_COLOR, HI_COLOR);
    draw_box_outline(frame, 20, 220, 120, 120 + 20, FG_COLOR);
  } else {
    draw_box_full(frame, 20, 220, 120, 120 + 20, FG_COLOR, HI_COLOR);
    draw_box_outline(frame, 20, 220, 90, 90 + 20, FG_COLOR);
  }

  if (spop.qpop.option == 0) {
    draw_central_text_color(spop.qpop.default_button, frame, 120, 92, selection_text_color());
    draw_central_text(spop.qpop.confirm_button, frame, 120, 122);
  } else {
    draw_central_text(spop.qpop.default_button, frame, 120, 92);
    draw_central_text_color(spop.qpop.confirm_button, frame, 120, 122, selection_text_color());
  }
}

void render_rtcpop(volatile uint8_t *frame) {
  if(spop.rtcpop.menu_clock) {
    draw_central_text("Set time",frame,120,30);
    char time[8];npf_snprintf(time,sizeof(time),"%02u:%02u",(unsigned)(uint8_t)spop.rtcpop.val.hour%24,(unsigned)(uint8_t)spop.rtcpop.val.min%60);
    draw_central_text(time,frame,120,70);
    char hours[3]={time[0],time[1],0},minutes[3]={time[3],time[4],0};
    unsigned x=120-font_width(time)/2+(spop.rtcpop.selector==3?font_width(hours)/2:font_width(hours)+font_width(":")+font_width(minutes)/2);
    draw_central_text("⯅",frame,x,52);draw_central_text("⯆",frame,x,88);
    draw_central_text("A: Set   B: Cancel",frame,120,112);
    draw_central_text("Clock runs while menu is open",frame,120,menu_font==FONT_STYLE_DSSMM?134:132);
    return;
  }
  if(menu_theme<THEME_DSSMM_LIGHT)draw_box_outline(frame, 2, 240-2, 18, 158, FG_COLOR);

  draw_central_text(menu_theme>=THEME_DSSMM_LIGHT?"Set time":msgs[lang_id][MSG_DEF_RTCVAL], frame, SCREEN_WIDTH/2, 32);

  const t_dec_date *v = &spop.rtcpop.val;
  char thour[3] = {'0' + v->hour /10, '0' + v->hour  % 10, 0};
  char tmins[3] = {'0' + v->min  /10, '0' + v->min   % 10, 0};
  char tdays[3] = {'0' + v->day  /10, '0' + v->day   % 10, 0};
  char tmont[3] = {'0' + v->month/10, '0' + v->month % 10, 0};
  char tyear[5] = {'2', '0', '0' + v->year/10, '0' + v->year % 10, 0};

  draw_central_text(tyear, frame,  60, 70);
  draw_central_text("-",   frame,  80, 70);
  draw_central_text(tmont, frame,  94, 70);
  draw_central_text("-",   frame, 106, 70);
  draw_central_text(tdays, frame, 120, 70);
  draw_central_text(thour, frame, 154, 70);
  draw_central_text(":",   frame, 166, 70);
  draw_central_text(tmins, frame, 180, 70);

  const uint8_t cox[] = {
    60, 94, 120, 154, 180
  };
  draw_central_text("⯅", frame, cox[spop.rtcpop.selector], 54);
  draw_central_text("⯆", frame, cox[spop.rtcpop.selector], 84);
  draw_central_text("A: Set   B: Cancel",frame,120,112);
}

static void render_dssmm_settings_background(volatile uint8_t *frame,const char *title);
static unsigned settings_visible_rows(void) {
  return menu_theme<THEME_DSSMM_LIGHT?5:9; /* DS themes always use the 6px DSSMM font */
}
static unsigned ui_visible_rows(void) {
  return menu_theme<THEME_DSSMM_LIGHT?6:9;
}

/* Filter settings by category while retaining original enum/action identities. */
static const uint8_t settings_games[]={SettHotkey,SettSaveBkp,SettCheatEn,DefsPatchEng,DefsGamMenu,DefsRTCEnb,DefsRTCVal,DefsRTCSpeed,DefsLoadPol,DefsSavePol,DefsPrefDS};
static const uint8_t settings_hardware[]={SettBootType,SettFastSD,
#ifdef SUPPORT_NORGAMES
  SettVerifyNOR,
#endif
  SettFastEWRAM};
static unsigned settings_group_total(void) {
  if(menu_theme<THEME_DSSMM_LIGHT)return SettMAX;
  if(!launcher_settings_group)return SettMAX-2;
  return launcher_settings_group==1?sizeof(settings_games):sizeof(settings_hardware);
}
static unsigned settings_option_at(unsigned index) {
  if(menu_theme<THEME_DSSMM_LIGHT)return index;
  if(!launcher_settings_group){unsigned option=index+1;return option>=SettTitle2?option+1:option;}
  return launcher_settings_group==1?settings_games[index]:settings_hardware[index];
}
static unsigned settings_position(unsigned option) {
  for(unsigned i=0;i<settings_group_total();++i)if(settings_option_at(i)==option)return i;
  return settings_group_total();
}
static bool settings_row_visible(unsigned option,unsigned base) {
  unsigned position=settings_position(option);
  return position<settings_group_total() && position>=base && position<base+settings_visible_rows();
}

static void settings_move(unsigned newkeys) {
  unsigned position=settings_position(smenu.set.selector),total=settings_group_total();
  if(position>=total){position=0;smenu.set.selector=settings_option_at(0);}
  if (newkeys & KEY_BUTTUP)
    smenu.set.selector = settings_option_at(position?position-1:0);
  if (newkeys & KEY_BUTTDOWN)
    smenu.set.selector = settings_option_at(MIN(total-1,position+1));
}

static int set_sel_y(void) {
  bool ds_style=menu_theme>=THEME_DSSMM_LIGHT;
  unsigned position=settings_position(smenu.set.selector),total=settings_group_total();
  if(position>=total)position=0;
  unsigned visible=settings_visible_rows(),half=visible/2;
  unsigned baseopt=total<=visible || position<=half?0:position>=total-half?total-visible:position-half;
  unsigned offy = ds_style?24:29;
  unsigned rowh = ds_style?14:20;
  return offy+(int)(position-baseopt)*(int)rowh;
}
static int set_motion_y(void) {
  int target=set_sel_y();
  if(!set_motion.active)return target;
  unsigned step=MIN(frame_count-set_motion.start,8);
  return set_motion.from_y+((int)(target-set_motion.from_y)*(int)step)/8;
}

void render_settings(volatile uint8_t *frame) {
  char tmp[128];
  bool ds_style=menu_theme>=THEME_DSSMM_LIGHT;
  if(ds_style)render_dssmm_settings_background(frame,launcher_settings_group==1?"Games":launcher_settings_group==2?"Hardware":"Settings");
  unsigned position=settings_position(smenu.set.selector),total=settings_group_total();
  if(position>=total)position=0;
  unsigned visible=settings_visible_rows(),half=visible/2;
  unsigned baseopt=total<=visible || position<=half?0:position>=total-half?total-visible:position-half;

  if(position>half)draw_central_text("⯅",frame,ds_style?232:120,ds_style?20:15);
  if(position+half+1<total)draw_central_text("⯆",frame,ds_style?232:120,ds_style?136:125);

  const unsigned maxrows = visible;
  unsigned optnum = 0, optcnt = 0;
  const unsigned value_x = ds_style?119:128;
  const unsigned offy = ds_style?24:29;
  const unsigned rowh = ds_style?14:20;
  unsigned motion_step=set_motion.active?MIN(frame_count-set_motion.start,8):8;
  if (menu_theme >= THEME_DSSMM_LIGHT)
    draw_menu_selection(frame,set_motion_y(),112,224);
  if(set_motion.active && motion_step==8)set_motion.active=false;

  if (settings_row_visible(optnum++,baseopt) && optcnt < maxrows)
    draw_text_ovf_rotate(msgs[lang_id][MSG_SET_TITL1], frame, ds_style?19:8, offy + rowh*optcnt++, ds_style?93:224, &smenu.anim_state);

  if (settings_row_visible(optnum++,baseopt) && optcnt < maxrows) {
    npf_snprintf(tmp, sizeof(tmp), ds_style?"%s":"< %s >", hotkey_list[hotkey_combo].cname);
    draw_text_ovf_rotate(ds_style?"Addon hotkey":msgs[lang_id][MSG_SETT_HOTK], frame, ds_style?19:8, offy + rowh*optcnt, ds_style?93:116, &smenu.anim_state);
    draw_text_ovf_color(tmp, frame, value_x, offy + rowh*optcnt, 104, ds_style && baseopt+optcnt==position?SELECTED_TEXT:FT_COLOR); ++optcnt;
  }

  if (settings_row_visible(optnum++,baseopt) && optcnt < maxrows) {
    draw_text_ovf_rotate(msgs[lang_id][MSG_SETT_BOOT], frame, ds_style?19:8, offy + rowh*optcnt, ds_style?93:116, &smenu.anim_state);
    draw_text_ovf_color(ds_maybe_strip(ds_style,msgs[lang_id][MSG_BOOT_TYPE0 + boot_bios_splash],tmp,sizeof(tmp)), frame, value_x, offy + rowh*optcnt, 104, ds_style && baseopt+optcnt==position?SELECTED_TEXT:FT_COLOR); ++optcnt;
  }

  if (settings_row_visible(optnum++,baseopt) && optcnt < maxrows) {
    draw_text_ovf_rotate(msgs[lang_id][MSG_SETT_FASTSD], frame, ds_style?19:8, offy + rowh*optcnt, ds_style?93:116, &smenu.anim_state);
    draw_text_ovf_color(ds_maybe_strip(ds_style,msgs[lang_id][use_slowld ? MSG_KNOB_DISABLED : MSG_KNOB_ENABLED],tmp,sizeof(tmp)), frame, value_x, offy + rowh*optcnt, 104, ds_style && baseopt+optcnt==position?SELECTED_TEXT:FT_COLOR); ++optcnt;
  }

  #ifdef SUPPORT_NORGAMES
  if (settings_row_visible(optnum++,baseopt) && optcnt < maxrows) {
    draw_text_ovf_rotate(msgs[lang_id][MSG_SETT_VERNOR], frame, ds_style?19:8, offy + rowh*optcnt, ds_style?93:116, &smenu.anim_state);
    draw_text_ovf_color(ds_maybe_strip(ds_style,msgs[lang_id][use_verify_nor ? MSG_KNOB_ENABLED : MSG_KNOB_DISABLED],tmp,sizeof(tmp)), frame, value_x, offy + rowh*optcnt, 104, ds_style && baseopt+optcnt==position?SELECTED_TEXT:FT_COLOR); ++optcnt;
  }
  #endif

  if (settings_row_visible(optnum++,baseopt) && optcnt < maxrows) {
    draw_text_ovf_rotate(msgs[lang_id][MSG_SETT_FASTEW], frame, ds_style?19:8, offy + rowh*optcnt, ds_style?93:116, &smenu.anim_state);
    draw_text_ovf_color(ds_maybe_strip(ds_style,msgs[lang_id][use_fastew ? MSG_KNOB_ENABLED : MSG_KNOB_DISABLED],tmp,sizeof(tmp)), frame, value_x, offy + rowh*optcnt, 104, ds_style && baseopt+optcnt==position?SELECTED_TEXT:FT_COLOR); ++optcnt;
  }

  if (settings_row_visible(optnum++,baseopt) && optcnt < maxrows) {
    npf_snprintf(tmp, sizeof(tmp), ds_style?"%u":"< %u >", backup_sram_default);
    draw_text_ovf_rotate(msgs[lang_id][MSG_SETT_SAVEBK], frame, ds_style?19:8, offy + rowh*optcnt, ds_style?93:116, &smenu.anim_state);
    draw_text_ovf_color(tmp, frame, value_x, offy + rowh*optcnt, 104, ds_style && baseopt+optcnt==position?SELECTED_TEXT:FT_COLOR); ++optcnt;
  }

  if (settings_row_visible(optnum++,baseopt) && optcnt < maxrows) {
    draw_text_ovf_rotate(msgs[lang_id][MSG_SETT_CHTEN], frame, ds_style?19:8, offy + rowh*optcnt, ds_style?93:116, &smenu.anim_state);
    draw_text_ovf_color(ds_maybe_strip(ds_style,msgs[lang_id][enable_cheats ? MSG_KNOB_ENABLED : MSG_KNOB_DISABLED],tmp,sizeof(tmp)), frame, value_x, offy + rowh*optcnt, 104, ds_style && baseopt+optcnt==position?SELECTED_TEXT:FT_COLOR); ++optcnt;
  }

  if (settings_row_visible(optnum++,baseopt) && optcnt < maxrows)
    draw_text_ovf_rotate(msgs[lang_id][MSG_SET_TITL2], frame, ds_style?19:8, offy + rowh*optcnt++, ds_style?93:224, &smenu.anim_state);

  if (settings_row_visible(optnum++,baseopt) && optcnt < maxrows) {
    draw_text_ovf_rotate(msgs[lang_id][MSG_DEFS_PATCH], frame, ds_style?19:8, offy + rowh*optcnt, ds_style?93:116, &smenu.anim_state);
    draw_text_ovf_color(ds_maybe_strip(ds_style,msgs[lang_id][MSG_PATCH_TYPE0 + patcher_default],tmp,sizeof(tmp)), frame, value_x, offy + rowh*optcnt, 104, ds_style && baseopt+optcnt==position?SELECTED_TEXT:FT_COLOR); ++optcnt;
  }

  if (settings_row_visible(optnum++,baseopt) && optcnt < maxrows) {
    draw_text_ovf_rotate(msgs[lang_id][MSG_LOADER_MENU], frame, ds_style?19:8, offy + rowh*optcnt, ds_style?93:116, &smenu.anim_state);
    draw_text_ovf_color(ds_maybe_strip(ds_style,msgs[lang_id][MSG_KNOB_DISABLED + ingamemenu_default],tmp,sizeof(tmp)), frame, value_x, offy + rowh*optcnt, 104, ds_style && baseopt+optcnt==position?SELECTED_TEXT:FT_COLOR); ++optcnt;
  }

  if (settings_row_visible(optnum++,baseopt) && optcnt < maxrows) {
    draw_text_ovf_rotate(msgs[lang_id][MSG_LOADER_RTCE], frame, ds_style?19:8, offy + rowh*optcnt, ds_style?93:116, &smenu.anim_state);
    draw_text_ovf_color(ds_maybe_strip(ds_style,msgs[lang_id][MSG_KNOB_DISABLED + rtcpatch_default],tmp,sizeof(tmp)), frame, value_x, offy + rowh*optcnt, 104, ds_style && baseopt+optcnt==position?SELECTED_TEXT:FT_COLOR); ++optcnt;
  }

  if (settings_row_visible(optnum++,baseopt) && optcnt < maxrows) {
    t_dec_date d;
    timestamp2date(rtcvalue_default, &d);
    npf_snprintf(tmp, sizeof(tmp), "%02d/%02d/%02d %02d:%02d",
      d.year, d.month, d.day, d.hour, d.min);
    draw_text_ovf_rotate(msgs[lang_id][MSG_DEF_RTCVAL], frame, ds_style?19:8, offy + rowh*optcnt, ds_style?93:116, &smenu.anim_state);
    draw_text_ovf_color(tmp, frame, ds_style?119:112, offy + rowh*optcnt, ds_style?104:120, ds_style && baseopt+optcnt==position?SELECTED_TEXT:FT_COLOR); ++optcnt;
  }

  if (settings_row_visible(optnum++,baseopt) && optcnt < maxrows) {
    unsigned spdmsg = rtcspeed_default ? (MSG_UIS_SPD0 + rtcspeed_default - 1) :
                                          MSG_STILLRTC;
    npf_snprintf(tmp, sizeof(tmp), ds_style?"%s":"< %s >", msgs[lang_id][spdmsg]);
    draw_text_ovf_rotate(msgs[lang_id][MSG_DEF_SPEED], frame, ds_style?19:8, offy + rowh*optcnt, ds_style?93:116, &smenu.anim_state);
    draw_text_ovf_color(tmp, frame, value_x, offy + rowh*optcnt, 104, ds_style && baseopt+optcnt==position?SELECTED_TEXT:FT_COLOR); ++optcnt;
  }

  if (settings_row_visible(optnum++,baseopt) && optcnt < maxrows) {
    draw_text_ovf_rotate(msgs[lang_id][MSG_LOADER_LOADP], frame, ds_style?19:8, offy + rowh*optcnt, ds_style?93:116, &smenu.anim_state);
    draw_text_ovf_color(ds_maybe_strip(ds_style,msgs[lang_id][MSG_DEF_LOADP0 + (autoload_default ^ 1)],tmp,sizeof(tmp)), frame, value_x, offy + rowh*optcnt, 104, ds_style && baseopt+optcnt==position?SELECTED_TEXT:FT_COLOR); ++optcnt;
  }

  if (settings_row_visible(optnum++,baseopt) && optcnt < maxrows) {
    draw_text_ovf_rotate(msgs[lang_id][MSG_LOADER_SAVEP], frame, ds_style?19:8, offy + rowh*optcnt, ds_style?93:116, &smenu.anim_state);
    draw_text_ovf_color(ds_maybe_strip(ds_style,msgs[lang_id][autosave_default ? MSG_DEF_SAVEP0 : MSG_DEF_SAVEP1],tmp,sizeof(tmp)), frame, value_x, offy + rowh*optcnt, 104, ds_style && baseopt+optcnt==position?SELECTED_TEXT:FT_COLOR); ++optcnt;
  }

  if (settings_row_visible(optnum++,baseopt) && optcnt < maxrows) {
    draw_text_ovf_rotate(msgs[lang_id][MSG_LOADER_PREFDS], frame, ds_style?19:8, offy + rowh*optcnt, ds_style?93:116, &smenu.anim_state);
    draw_text_ovf_color(ds_maybe_strip(ds_style,msgs[lang_id][autosave_prefer_ds ? MSG_KNOB_ENABLED : MSG_KNOB_DISABLED],tmp,sizeof(tmp)), frame, value_x, offy + rowh*optcnt, 104, ds_style && baseopt+optcnt==position?SELECTED_TEXT:FT_COLOR); ++optcnt;
  }

  if(!ds_style) {
  // Render bar below for help messge
  dma_memset16(&frame[240*140], dup8(FG_COLOR), 240*20/2);

  {
    unsigned help_msg = smenu.set.selector == SettBootType ? MSG_BOOT_TYPE_I0 + boot_bios_splash :
                        smenu.set.selector == SettSaveBkp  ? MSG_BACKUP_I :
                        smenu.set.selector == SettFastSD   ? MSG_FASTSD_I :
                        smenu.set.selector == SettFastEWRAM? MSG_FASTEW_I :
                        smenu.set.selector == DefsPatchEng ? MSG_PATCH_TYPE_I0 + patcher_default :
                        smenu.set.selector == DefsLoadPol  ? MSG_DEF_LOADP_I0 + (autoload_default ^ 1) :
                        smenu.set.selector == DefsSavePol  ? MSG_DEF_SAVEP_I0 + (autosave_default ^ 1) :
                        smenu.set.selector == DefsPrefDS   ? MSG_LOADER_PREFDSI :
                        #ifdef SUPPORT_NORGAMES
                        smenu.set.selector == SettVerifyNOR ? MSG_VERNOR_I :
                        #endif
                        MSG_EMPTY;
    draw_text_ovf_rotate(msgs[lang_id][help_msg], frame, 4, SCREEN_HEIGHT - 18, 232, &smenu.anim_state);
  }

  }
  if (menu_theme < THEME_DSSMM_LIGHT && smenu.set.selector != SettSave)
    for (unsigned i = 0; i < 240; i += 16)
      render_icon_trans(i, offy + (position - baseopt) * 20, 63);
}

static unsigned ui_option_at(unsigned index);
static unsigned ui_option_position(unsigned option);
static int interface_motion_y(void) {
  if(interface_motion.active) {
    unsigned step=MIN(frame_count-interface_motion.start,8);
    return interface_motion.from_y+
      ((int)(interface_motion.to_y-interface_motion.from_y)*(int)step)/8;
  }
  return 24+(ui_option_position(smenu.uiset.selector)-smenu.uiset.seloff)*
    (menu_theme>=THEME_DSSMM_LIGHT?14:18);
}


/* DE-ordered Interface pane (SF-only rows trail the DE block) and
   the View options sub-pane, mirroring ezfomegade's categories. */
static const uint8_t ui_interface_items[]={UiSetTimeSettings,UiSetClock,UiSetLang,UiSetSounds,UiSetTheme,UiSetTopBar,UiSetAccent,UiSetView,UiSetViewOptions,UiSetWrap,UiSetStartScreen,UiSetBootTo,UiSetRect,UiSetASpd,UiSetBootMode,UiSetQuickStart,UiSetLastLaunch};
static const uint8_t ui_view_options_items[]={UiSetHid,UiSetClean,UiSetListFolders,UiSetArtwork,UiSetArtPos,UiSetSideSize,UiSetVertSide,UiSetHorizSide,UiSetArtBorder,UiSetRounded,UiSetAnimations};
/* DE View options filtering: carousel-only rows, art-position rows only
   with side art, art border hidden in plain list view. */
static bool ui_view_item_visible(unsigned option) {
  bool carousel = browser_view!=0;
  switch(option) {
    case UiSetListFolders: case UiSetAnimations: case UiSetSideSize:
      return carousel;
    case UiSetArtPos: case UiSetVertSide: case UiSetHorizSide:
      return (browser_view==0 && artwork_mode!=0) || (carousel && !side_size);
    case UiSetArtBorder:
      return !(browser_view==0 && artwork_mode==0);
    default: return true;
  }
}
static unsigned ui_option_count(void) {
  if(menu_theme<THEME_DSSMM_LIGHT)return UiSetMAX+1;
  if(smenu.menu_tab==MENUTAB_VIEWOPTS) {
    unsigned count=0;
    for(unsigned i=0;i<sizeof(ui_view_options_items)/sizeof(ui_view_options_items[0]);++i)
      if(ui_view_item_visible(ui_view_options_items[i]))++count;
    return count;
  }
  return sizeof(ui_interface_items)/sizeof(ui_interface_items[0]);
}
static unsigned ui_option_at(unsigned index) {
  if(menu_theme<THEME_DSSMM_LIGHT)return index;
  if(smenu.menu_tab==MENUTAB_VIEWOPTS) {
    for(unsigned i=0;i<sizeof(ui_view_options_items)/sizeof(ui_view_options_items[0]);++i) {
      unsigned option=ui_view_options_items[i];
      if(ui_view_item_visible(option) && !index--)return option;
    }
    return ui_view_options_items[0];
  }
  return ui_interface_items[index];
}
static unsigned ui_option_position(unsigned option) {
  for(unsigned i=0;i<ui_option_count();++i)if(ui_option_at(i)==option)return i;
  return ui_option_count();
}

void render_ui_settings(volatile uint8_t *frame) {
  static const char * const theme_names[THEME_COUNT] = {
    "White", "Orange", "Blue", "Green", "Purple", "Gray",
    "Light", "Dark"
  };
  static const char * const artwork_names[] = { "List", "Title", "Box" };
  static const char * const view_names[] = { "List", "Horizontal", "Vertical" };
  bool ds_style=menu_theme>=THEME_DSSMM_LIGHT;
  if(ds_style)render_dssmm_settings_background(frame,smenu.menu_tab==MENUTAB_VIEWOPTS?"View options":"Interface");
  const unsigned value_x=ds_style?119:128;
  const unsigned rows=ui_visible_rows(),line_h=ds_style?14:18;
  const unsigned opt_count=ui_option_count();
  unsigned motion_step=interface_motion.active?MIN(frame_count-interface_motion.start,8):8;
  int selected_y=interface_motion_y();
  if(ds_style)draw_menu_selection(frame,selected_y,112,224);
  if(interface_motion.active && motion_step==8)interface_motion.active=false;
  if(smenu.uiset.seloff>0)draw_central_text("⯅",frame,ds_style?232:120,ds_style?20:15);
  if(smenu.uiset.seloff+rows<opt_count)draw_central_text("⯆",frame,ds_style?232:120,ds_style?136:125);
  char tmpbuf[64];
  const char * const labels[UiSetSave] = {
    msgs[lang_id][MSG_UIS_THEME], "Thumbnails", "View mode", "View options", msgs[lang_id][MSG_UIS_LANG],
    msgs[lang_id][MSG_UIS_RECNT], msgs[lang_id][MSG_UIS_ANSPD], msgs[lang_id][MSG_UIS_BHID], "Accent", "Top bar color", "Clean list", "Clock format", "Wrap around", "Art position", "List folders", "Side size", "Art border", "Rounded corners", "Boot to", "Animations", "Start screen", "Vertical side", "Horizontal side", "Sound effects", "Boot mode", "Quick start", "Last launch", "Time settings", "Load style"
  };
  for (unsigned row = 0; row < rows; ++row) {
    if(smenu.uiset.seloff + row >= opt_count)break;
    unsigned option = ui_option_at(smenu.uiset.seloff + row);
    unsigned y=(ds_style?24:20)+row*line_h;
    const char *value = "";
    switch (option) {
    case UiSetTheme: value = theme_names[menu_theme < THEME_COUNT ? menu_theme : 0]; break;
    case UiSetArtwork: value = artwork_names[artwork_mode < 3 ? artwork_mode : 0]; break;
    case UiSetView: value = view_names[browser_view < 3 ? browser_view : 0]; break;
    case UiSetViewOptions: value = ">"; break;
    case UiSetLang: value = msgs[lang_id][MSG_LANG_NAME]; break;
    case UiSetRect: value = msgs[lang_id][recent_menu ? MSG_KNOB_ENABLED : MSG_KNOB_DISABLED]; break;
    case UiSetASpd: value = msgs[lang_id][MSG_UIS_SPD0 + anim_speed]; break;
    case UiSetHid: value = msgs[lang_id][ds_style?(hide_hidden ? MSG_KNOB_ENABLED : MSG_KNOB_DISABLED):(hide_hidden ? MSG_KNOB_DISABLED : MSG_KNOB_ENABLED)]; break;
    case UiSetWrap: value = wrap_names[wrap_list_mode < 3 ? wrap_list_mode : 1]; break;
    case UiSetArtPos: value = artpos_names[art_position < 3 ? art_position : 2]; break;
    case UiSetListFolders: value = msgs[lang_id][list_folders ? MSG_KNOB_ENABLED : MSG_KNOB_DISABLED]; break;
    case UiSetSideSize: value = side_size ? "Equal" : "Small"; break;
    case UiSetArtBorder: value = art_border_names[art_border_mode < 5 ? art_border_mode : 0]; break;
    case UiSetRounded: value = art_rounded_names[art_rounded_corners < 4 ? art_rounded_corners : 0]; break;
    case UiSetBootTo: value = boot_to_names[menu_boot_to < 6 ? menu_boot_to : 0]; break;
    case UiSetAnimations: value = msgs[lang_id][menu_animations ? MSG_KNOB_ENABLED : MSG_KNOB_DISABLED]; break;
    case UiSetStartScreen: value = msgs[lang_id][start_screen_enabled ? MSG_KNOB_ENABLED : MSG_KNOB_DISABLED]; break;
    case UiSetVertSide: value = vertical_side_names[vertical_side_align < 4 ? vertical_side_align : 2]; break;
    case UiSetHorizSide: value = horizontal_side_names[horizontal_side_align < 4 ? horizontal_side_align : 2]; break;
    case UiSetSounds: value = msgs[lang_id][menu_sounds ? MSG_KNOB_ENABLED : MSG_KNOB_DISABLED]; break;
    case UiSetBootMode: value = boot_mode_names[menu_boot_mode < 3 ? menu_boot_mode : 0]; break;
    case UiSetQuickStart: value = quick_start_names[quick_start_hotkey < 11 ? quick_start_hotkey : 0]; break;
    case UiSetLastLaunch: value = last_launch_names[last_launch_mode < 2 ? last_launch_mode : 0]; break;
    case UiSetTimeSettings: value = ">"; break;
    case UiSetLoadStyle: value = use_slowld ? "Slow" : "Fast"; break;
    case UiSetClock: value=menu_clock_24?"24 hour":"12 hour";break;
    case UiSetClean: value=msgs[lang_id][clean_list?MSG_KNOB_ENABLED:MSG_KNOB_DISABLED];break;
    case UiSetTopBar: value=topbar_names[menu_topbar<TOPBAR_COUNT?menu_topbar:0];break;
    case UiSetAccent: value = accent_names[menu_accent < ACCENT_COUNT ? menu_accent : 0]; break;
    }
    draw_text_ovf(option==UiSetTheme&&ds_style?"Theme":option==UiSetAccent&&ds_style?"Accent color":option==UiSetHid&&ds_style?"Hide system":labels[option],frame,ds_style?19:8,y,ds_style?93:116);
    /* DE parity: DS-style values carry no < > arrows (native themes keep them);
       the View options row keeps its bare ">" submenu indicator. */
    if(option==UiSetViewOptions || option==UiSetTimeSettings) memcpy(tmpbuf,">",2);
    else if(ds_style)
      ds_value_copy(tmpbuf, sizeof(tmpbuf), value);
    else
      npf_snprintf(tmpbuf, sizeof(tmpbuf), value[0] == '<' ? "%s" : "< %s >", value);
    draw_text_ovf_color(tmpbuf,frame,value_x,y,104,ds_style && (int)option==smenu.uiset.selector?SELECTED_TEXT:FT_COLOR);
  }

  if (menu_theme < THEME_DSSMM_LIGHT && smenu.uiset.selector != UiSetSave)
    for (unsigned i = 0; i < 240; i += 16)
      render_icon_trans(i, 20+(smenu.uiset.selector-smenu.uiset.seloff)*18, 63);


}

void render_info(volatile uint8_t *frame) {
  if(menu_theme>=THEME_DSSMM_LIGHT)draw_lined_panel(frame);
  uint32_t vmaj = VERSION_WORD >> 16;
  uint32_t vmin = VERSION_WORD & 0xFFFF;
  char tmp[64], tmp2[32];

  if(menu_theme<THEME_DSSMM_LIGHT) {
    init_logo_palette(&MEM_PALETTE[1]);
    render_logo((uint16_t*)frame,SCREEN_WIDTH/2,40,4);
  } else {
    init_logo_palette(&MEM_PALETTE[236]);
    render_logo_indexed((uint16_t*)frame,120,46,4,236);
  }

  switch (smenu.info.selector) {
  case 0:
    npf_snprintf(tmp, sizeof(tmp), "SuperFW %lu.%lu (%08lx)", vmaj, vmin,
                 (unsigned long)VERSION_SLUG_WORD);
    draw_central_text_ovf(tmp, frame, 120, 70, 216);
    npf_snprintf(tmp, sizeof(tmp), "DSSMM %s Build %lu", DSSMM_RELEASE_VERSION,
                 (unsigned long)DSSMM_BUILD_NUMBER);
    draw_central_text(tmp, frame, 120, 95);
    draw_central_text(FW_FLAVOUR " variant", frame, 120, 114);
    break;
  case 1:
    draw_text_ovf("Flash info", frame, 12, 70, 216);
    npf_snprintf(tmp, sizeof(tmp), "Dev ID: %08lx", flashinfo.deviceid);
    draw_central_text(tmp, frame, 120, 95);
    if (flashinfo.size && flashinfo.blksize && flashinfo.blkcount) {
      human_size_kb(tmp2, sizeof(tmp2), flashinfo.size >> 10);
      npf_snprintf(tmp, sizeof(tmp), "%s [%lu * %lu]", tmp2, flashinfo.blksize, flashinfo.blkcount);
      if (flashinfo.regioncnt != 1)
        strcat(tmp, " !");
      draw_text_ovf(tmp, frame, 12, 115, 216);
    } else {
      npf_snprintf(tmp, sizeof(tmp), "No CFI! (hardwired %dKiB)", FW_MAX_SIZE_KB);
      draw_text_ovf(tmp, frame, 12, 115, 216);
    }
    break;
  case 2:
    draw_text_ovf(msgs[lang_id][MSG_DBPINFO], frame, 12, 70, 216);
    npf_snprintf(tmp, sizeof(tmp), "%s - %s", pdbinfo.version, pdbinfo.date);
    draw_text_ovf(tmp, frame, 12, 90, 216);
    npf_snprintf(tmp, sizeof(tmp), "Game count: %lu", pdbinfo.patch_count);
    draw_text_ovf(tmp, frame, 12, 110, 216);
    break;
  case 3:
    npf_snprintf(tmp, sizeof(tmp), "SD Card ID: %02x | %04x", sd_info.manufacturer, sd_info.oemid);
    draw_text_ovf(tmp, frame, 12, 70, 216);
    human_size_kb(tmp2, sizeof(tmp2), sd_info.block_cnt / 2);
    npf_snprintf(tmp, sizeof(tmp), "Type: %s  Size: %s", sd_info.sdhc ? "SDHC" : "SDSC", tmp2);
    draw_text_ovf(tmp, frame, 12, 90, 216);
    npf_snprintf(tmp, sizeof(tmp), "Info: %c%c%c%c%c (%d/%d)",
      sd_info.prodname[0] ?: '#', sd_info.prodname[1] ?: '#',
      sd_info.prodname[2] ?: '#', sd_info.prodname[3] ?: '#',
      sd_info.prodname[4] ?: '#', 2000 + sd_info.year, sd_info.month);
    draw_text_ovf(tmp, frame, 12, 110, 216);
    break;
  }

  // Flashing info
  if(menu_theme<THEME_DSSMM_LIGHT)dma_memset16(&frame[138*SCREEN_WIDTH],dup8(FG_COLOR),SCREEN_WIDTH*22/2);
  unsigned unlock_y=menu_theme>=THEME_DSSMM_LIGHT?(menu_font==FONT_STYLE_DSSMM?135:133):141;
  draw_text_ovf_rotate(enable_flashing ? msgs[lang_id][MSG_FWUP_ENABLED] : msgs[lang_id][MSG_FWUP_HOTKEY], frame,
                       5, unlock_y, menu_theme>=THEME_DSSMM_LIGHT?228:SCREEN_WIDTH-10, &smenu.anim_state);
}

static int tools_sel_y(void) {
  unsigned pitch=menu_theme>=THEME_DSSMM_LIGHT?14:18;
  return 86 - ((int)pitch*((int)ToolsMAX-1)+16)/2 + (int)pitch*smenu.tools.selector;
}
static int tools_motion_y(void) {
  int target=tools_sel_y();
  if(!tools_motion.active)return target;
  unsigned step=MIN(frame_count-tools_motion.start,8);
  return tools_motion.from_y+((int)(target-tools_motion.from_y)*(int)step)/8;
}

void render_tools(volatile uint8_t *frame) {
  unsigned pitch=menu_theme<THEME_DSSMM_LIGHT?22:14;
  if (menu_theme >= THEME_DSSMM_LIGHT) {
    draw_lined_panel(frame);
    unsigned motion_step=tools_motion.active?MIN(frame_count-tools_motion.start,8):8;
    draw_menu_selection(frame, tools_motion_y(), 18, 232);
    if(tools_motion.active && motion_step==8)tools_motion.active=false;
  }
  unsigned top = menu_theme>=THEME_DSSMM_LIGHT ? 86 - (pitch*(ToolsMAX-1)+16)/2 : 26;
  for (unsigned i = 0; i < ToolsMAX; i++) {
    /* The selection bar is dark for dark accents; keep its text legible. */
    if (menu_theme >= THEME_DSSMM_LIGHT && i == smenu.tools.selector)
      draw_text_ovf_color(msgs[lang_id][MSG_TOOLS0_SDRAM + i], frame, 22, top + pitch * i, 206, SELECTED_TEXT);
    else
      draw_text_ovf(msgs[lang_id][MSG_TOOLS0_SDRAM + i], frame, 22, top + pitch * i, 206);
  }

  smenu.anim_state = (smenu.anim_state + 1) & 255;
  draw_central_text("▸", frame, menu_theme>=THEME_DSSMM_LIGHT?10:11 + (smenu.anim_state >> 6), top + pitch * smenu.tools.selector);

  if (menu_theme < THEME_DSSMM_LIGHT)
    for (unsigned i = 0; i < 240; i += 16)
      render_icon_trans(i, 26 + smenu.tools.selector * 22, 63);
}

static unsigned topbar_index(unsigned shade) {
  return shade==3?TOP_BG:249+MIN(shade,6)-(shade>3);
}
static uint16_t topbar_shade(uint16_t base,unsigned shade) {
  unsigned result=0;
  for(unsigned shift=0;shift<15;shift+=5) {
    int value=(int)((base>>shift)&31)+(3-(int)shade)*3/2;
    result|=(unsigned)MIN(31,MAX(0,value))<<shift;
  }
  return result;
}
static void render_topbar_styled(volatile uint8_t *frame) {
  for(unsigned y=0;y<19;++y) {
    unsigned shade=MIN(y/2,6),next=shade+((y&1) && shade<6);
    dma_memset16(frame+y*240,topbar_index(shade)|(topbar_index(next)<<8),120);
  }
}

static void render_topbar_background(volatile uint8_t *frame) {
  if(menu_theme<THEME_DSSMM_LIGHT)dma_memset16(frame,dup8(FG_COLOR),240*19/2);
  else render_topbar_styled(frame);
}

void reload_theme(unsigned thnum) {
  font_set_style(menu_theme>=THEME_DSSMM_LIGHT?FONT_STYLE_DSSMM:menu_font);
  launcher_invalidate();
  const t_theme_colors colors = menu_theme_colors(thnum, menu_accent);
  for (unsigned i = 0; i < ARTWORK_PALETTE_SIZE; ++i)
    MEM_PALETTE[ARTWORK_PALETTE_BASE + i] = artwork_palette_color(i);
  // Palette 0..15 contains the main menu template colors
  MEM_PALETTE[FG_COLOR] = colors.fg_color;
  MEM_PALETTE[BG_COLOR] = colors.bg_color;
  MEM_PALETTE[FT_COLOR] = colors.ft_color;
  MEM_PALETTE[HI_COLOR] = colors.hi_color;
  MEM_PALETTE[TOP_BG]=menu_topbar==5?0x318c:
      menu_topbar?menu_theme_colors(thnum,menu_topbar).hi_color:themes[THEME_DSSMM_LIGHT].fg_color;
  MEM_PALETTE[TOP_TEXT]=menu_topbar?0x7fff:0;
  MEM_PALETTE[TOP_SELECT]=menu_topbar?0x7fff:colors.hi_color;
  uint16_t topbar_base=MEM_PALETTE[TOP_BG];
  for(unsigned shade=0;shade<7;++shade)
    MEM_PALETTE[topbar_index(shade)]=topbar_shade(topbar_base,shade);
  MEM_PALETTE[SELECTED_TEXT]=0x7fff;
  // In-game menu palette
  MEM_PALETTE[IGM_PAL_FG] = colors.fg_color;
  MEM_PALETTE[IGM_PAL_BG] = colors.bg_color;
  MEM_PALETTE[IGM_PAL_HI] = colors.ft_color;
  MEM_PALETTE[IGM_PAL_SH] = colors.sh_color;
  MEM_PALETTE[IGM_PAL_BL] = colors.hi_blend;
  MEM_PALETTE[IGM_PAL_FONT] = menu_theme>=THEME_DSSMM_LIGHT?FONT_STYLE_DSSMM:menu_font;

  // Palette entries for icons and other objects
  MEM_PALETTE[256 + SEL_COLOR] = colors.hi_blend;
}

/* Shared header format; persisted time remains24-hour seconds. */
static void format_menu_clock(char *out,unsigned size,uint32_t seconds) {
  if(seconds==UINT32_MAX){strbcpy(out,"--:--:--",size);return;}
  unsigned hour=seconds/3600%24;
  if(menu_clock_24)npf_snprintf(out,size,"%02u:%02u:%02u",hour,(unsigned)(seconds/60%60),(unsigned)(seconds%60));
  else npf_snprintf(out,size,"%02u:%02u %s",hour%12?hour%12:12,(unsigned)(seconds/60%60),hour<12?"AM":"PM");
}

/* Mask partial Mode4 pairs; odd-width strokes never byte-write VRAM. */
static void launcher_corner_span(volatile uint8_t *frame,unsigned x,unsigned y,unsigned width) {
  for(unsigned px=x&~1u;px<x+width;px+=2) {
    volatile uint16_t *dest=(volatile uint16_t *)(frame+y*240+px);
    unsigned mask=(px>=x?255:0)|((px+1<x+width)?0xff00:0);
    *dest=(*dest&~mask)|(dup8(y<19?TOP_SELECT:HI_COLOR)&mask);
  }
}
static void launcher_corners(volatile uint8_t *frame,unsigned x,unsigned y,unsigned w,unsigned h) {
  if(w<8 || h<8 || x+w>240 || y+h>160)return;
  unsigned arm=MIN(8,MIN((w-4)/2,(h-4)/2)),stroke=h<20?3:4;
  for(unsigned row=0;row<h;++row) {
    unsigned width=(row<3 || row>=h-3)?arm:stroke;
    if(row<arm || row>=h-arm) {
      launcher_corner_span(frame,x,y+row,width);
      launcher_corner_span(frame,x+w-width,y+row,width);
    }
  }
}

static t_start_rect launcher_selection_rect(unsigned selected) {
  static const t_start_rect boxes[5]={{24,43,192,47},{24,91,96,47},
    {120,91,96,47},{109,142,23,16},{178,0,62,19}};
  return boxes[selected<5?selected:1];
}
static t_start_rect launcher_motion_rect(void) {
  if(!launcher_motion.active)return launcher_selection_rect(launcher_selected);
  unsigned step=MIN(frame_count-launcher_motion.start,8);
  t_start_rect from=launcher_motion.from,to=launcher_motion.to;
  return (t_start_rect){
    from.x+((int)(to.x-from.x)*(int)step)/8,
    from.y+((int)(to.y-from.y)*(int)step)/8,
    from.w+((int)(to.w-from.w)*(int)step)/8,
    from.h+((int)(to.h-from.h)*(int)step)/8};
}
static void launcher_draw_selection(volatile uint8_t *frame) {
  t_start_rect box=launcher_motion_rect();
  launcher_corners(frame,box.x,box.y,box.w,box.h);
  if(launcher_motion.active && frame_count-launcher_motion.start>=8)
    launcher_motion.active=false;
}

/* NOR uses metadata codes; filename overrides never require the old SD ROM. */
__attribute__((optimize("Os")))
static bool recent_artwork_load_to(const t_rentry *entry,uint8_t *pixels,
    artwork_info *info) {
  bool valid;
  valid=((entry->flags&FLAG_RECENT_NOR)?artwork_load_named:artwork_load)(entry->fpath,artwork_mode-1,
    pixels,ARTWORK_MAX_PIXELS,sdr_state->artwork_bmp_buffer,
    sizeof(sdr_state->artwork_bmp_buffer),info);
#ifdef SUPPORT_NORGAMES
  if(!valid && artwork_mode==1 && (entry->flags&FLAG_RECENT_NOR)) {
    for(unsigned i=0;i<sdr_state->nordata.gamecnt;++i) {
      const t_flash_game_entry *game=&sdr_state->nordata.games[i];
      if(strcmp(entry->fpath,game->game_name))continue;
      char code[4];memcpy(code,&game->gamecode,sizeof(code));
      valid=artwork_load_gamecode(code,pixels,ARTWORK_MAX_PIXELS,
        sdr_state->artwork_bmp_buffer,sizeof(sdr_state->artwork_bmp_buffer),info);
      break;
    }
  }
#endif
  return valid;
}

static bool recent_artwork_load(const t_rentry *entry) {
  return recent_artwork_load_to(entry,(uint8_t *)sdr_state->artwork_pixels,
      &preview_info);
}

/* SD/Lite substitute Recents for the Chis-only NOR shortcut. */
__attribute__((optimize("Os")))
static void render_start(volatile uint8_t *frame) {
  dssmm_background_draw(frame,menu_theme==THEME_DSSMM_DARK,true);
  char title_buffer[MAX_FN_LEN];
  const char *title="No recent game";
  if(smenu.recent.maxentries) {
    const t_rentry *entry=&sdr_state->rentries[0];
    strbcpy(title_buffer,file_basename(entry->fpath),sizeof(title_buffer));
    if(clean_list)clean_display_name(title_buffer,sizeof(title_buffer),entry->fpath);
    else {char *extension=strrchr(title_buffer,'.');if(extension)*extension=0;}
    title=title_buffer;
    if(artwork_mode) {
      if(!artwork_cached || artwork_cached_mode!=artwork_mode || strcmp(artwork_rom,entry->fpath)) {
        strbcpy(artwork_rom,entry->fpath,sizeof(artwork_rom));artwork_cached_mode=artwork_mode;
        artwork_valid=recent_artwork_load(entry);
        artwork_cached=true;
      }
      if(artwork_valid) {
        bool srounded = art_rounded_corners == 1;
        uint8_t corner_saved[48];
        int sx = preview_info.width == 80 ? 39 : 30;
        int sw = preview_info.width == 80 ? 37 : 56;
        if(srounded) thumb_corner_transfer(frame, sx, 48, sw, 37, corner_saved, false);
        if(artwork_blit_scaled_cropped((volatile uint16_t *)frame,
            sdr_state->artwork_pixels, &preview_info, sx, 48, sw, 37) && srounded)
          thumb_corner_transfer(frame, sx, 48, sw, 37, corner_saved, true);
      }
      else draw_central_text("GBA",frame,60,60);
    } else draw_central_text("GBA",frame,60,60);
  } else if(artwork_mode) {
    /* Empty Recents keeps the same art-slot placeholder as missing artwork. */
    draw_central_text("GBA",frame,60,60);
  }
  const unsigned lines=menu_font==FONT_STYLE_DSSMM?3:2;
  unsigned rows=0;
  for(const char *scan=title;rows<lines && *scan;++rows) {
    unsigned width,count=font_width_cap_space(scan,110,&width);
    if(!count)count=font_width_cap(scan,110);
    if(!count)break;
    scan+=count;while(*scan==' ')++scan;
  }
  unsigned top=launcher_title_top(rows,menu_font==FONT_STYLE_DSSMM);
  for(unsigned row=0;row<lines && *title;++row) {
    unsigned width,count=font_width_cap_space(title,110,&width);
    if(!count)count=font_width_cap(title,110);
    if(!count)break;
    char line[128];if(count>=sizeof(line))count=sizeof(line)-1;
    memcpy(line,title,count);line[count]=0;
    draw_central_text_ovf(line,frame,150,top+row*(lines==3?11:16),110);
    title+=count;while(*title==' ')++title;
  }
  draw_central_text("SD Card",frame,72,106);
#ifdef SUPPORT_NORGAMES
  draw_central_text("NOR Flash",frame,168,106);
#else
  draw_central_text("Recents",frame,168,106);
#endif
}

static void render_start_bar(volatile uint8_t *frame) {
  render_topbar_background(frame);
  draw_text_ovf(menu_username,frame,3,1,132);
  uint32_t seconds=launcher_clock_get();char text[12];
  format_menu_clock(text,sizeof(text),seconds);
  draw_rightj_text(text,frame,234,1);
}

static void render_dssmm_settings_header(volatile uint8_t *frame,const char *title) {
  render_topbar_background(frame);
  draw_text_ovf(menu_username,frame,3,1,84);
  draw_central_text_ovf(title,frame,120,1,96);
  uint32_t seconds=launcher_clock_get();char time[12];
  format_menu_clock(time,sizeof(time),seconds);
  draw_rightj_text(time,frame,234,1);
}

/* Loading never reads SD art or external fonts: large ROMs/tests may overwrite them. */
static void progress_text(const char *text,volatile uint8_t *frame,unsigned y,uint8_t color) {
  unsigned width=MIN(200,font_width(text));
  draw_text_ovf_color(text,frame,120-width/2,y,200,color);
}
static void render_progress_panel(volatile uint8_t *frame,unsigned done,unsigned total,enum progress_action action) {
  static const char * const labels[]={
    "Loading game from SD","Loading emulator from SD","Preparing emulator",
    "Loading save to SRAM","Preparing save memory","Generating game patches",
    "Backing up firmware to SD","Testing cartridge SDRAM","Testing SD read speed",
    "Writing game to NOR"
  };
  dssmm_background_palette(MEM_PALETTE,menu_theme==THEME_DSSMM_DARK);
  draw_lined_panel(frame);render_topbar_styled(frame);
  const char *heading=action==ProgressNor?"NOR Flash":action==ProgressPatches?"Patches":
      action>=ProgressBackup?"System":"Loading";
  progress_text(heading,frame,1,TOP_TEXT);
  char name[13],time[12];unsigned used=0;
  for(unsigned i=0;i<LAUNCHER_NAME_BYTES && menu_username[i] && used<12;++i) {
    unsigned c=(uint8_t)menu_username[i];
    if((c&0xc0)!=0x80)name[used++]=(c>=32 && c<127)?c:'?';
  }
  name[used]=0;draw_text_ovf_color(name,frame,3,1,84,TOP_TEXT);
  format_menu_clock(time,sizeof(time),launcher_clock_get());
  draw_text_ovf_color(time,frame,234-font_width(time),1,72,TOP_TEXT);
  uint8_t text=menu_theme>=THEME_DSSMM_LIGHT?FT_COLOR:0;
  progress_text(labels[MIN((unsigned)action,(unsigned)ProgressNor)],frame,42,text);
  draw_box_outline(frame,18,222,76,96,text);
  if (total) {
    unsigned width=(uint64_t)MIN(done,total)*200/total;
    for(unsigned y=78;y<94;++y)dma_memset16(frame+y*240+20,dup8(HI_COLOR),(width&~1u)/2);
    char percent[12];npf_snprintf(percent,sizeof(percent),"%u%%",(unsigned)((uint64_t)MIN(done,total)*100/total));
    progress_text(percent,frame,106,text);
  }
  progress_text(action==ProgressNor?"Do not power off":
      action==ProgressRamTest || action==ProgressSdTest?"Start: Cancel":"Please wait",frame,132,text);
}

static bool pending_save_artwork_load(const t_rentry *entry) {
  return ((entry->flags & FLAG_RECENT_NOR) ? artwork_load_named : artwork_load)(
    entry->fpath, artwork_mode - 1, (uint8_t *)sdr_state->artwork_pixels,
    ARTWORK_MAX_PIXELS, sdr_state->artwork_bmp_buffer,
    sizeof(sdr_state->artwork_bmp_buffer), &preview_info);
}

__attribute__((noinline, externally_visible))
void menu_render_pending_save(const char *rom_path, bool is_nor, const char *error_message) {
  const bool from_recent = rom_path == NULL;
  const t_rentry *entry = NULL;
  if (from_recent) {
    recent_reload();
    if (smenu.recent.maxentries) {
      entry = &sdr_state->rentries[0];
      rom_path = entry->fpath;
      is_nor = (entry->flags & FLAG_RECENT_NOR) != 0;
    }
    artwork_cached = artwork_valid = false;
  }

  char game_name[MAX_FN_LEN];
  if (rom_path) {
    if (clean_list) clean_display_name(game_name, sizeof(game_name), rom_path);
    else {
      strbcpy(game_name, file_basename(rom_path), sizeof(game_name));
      char *extension = strrchr(game_name, '.');
      if (extension) *extension = 0;
    }
  } else {
    strbcpy(game_name, "Previous game", sizeof(game_name));
  }

  if (artwork_mode && rom_path &&
      (!artwork_cached || artwork_cached_mode != artwork_mode || strcmp(artwork_rom, rom_path))) {
    strbcpy(artwork_rom, rom_path, sizeof(artwork_rom));
    artwork_cached_mode = artwork_mode;
    t_rentry selected = {.flags = is_nor ? FLAG_RECENT_NOR : FLAG_RECENT_SD};
    strbcpy(selected.fpath, rom_path, sizeof(selected.fpath));
    artwork_valid = pending_save_artwork_load(entry ? entry : &selected);
    artwork_cached = true;
  }

  if (from_recent) {
    reload_theme(menu_theme);
    launcher_clock_set(menu_clock_seed);
  }
  volatile uint8_t *frame = &MEM_VRAM_U8[0xa000 * framen];
  dssmm_background_palette(MEM_PALETTE, menu_theme == THEME_DSSMM_DARK);
  draw_lined_panel(frame);
  render_topbar_styled(frame);
  progress_text(error_message ? "Save error" : "Saving", frame, 1, TOP_TEXT);
  char name[13], time[12];
  unsigned used = 0;
  for (unsigned i = 0; i < LAUNCHER_NAME_BYTES && menu_username[i] && used < 12; ++i) {
    unsigned c = (uint8_t)menu_username[i];
    if ((c & 0xc0) != 0x80) name[used++] = (c >= 32 && c < 127) ? c : '?';
  }
  name[used] = 0;
  draw_text_ovf_color(name, frame, 3, 1, 84, TOP_TEXT);
  format_menu_clock(time, sizeof(time), launcher_clock_get());
  draw_text_ovf_color(time, frame, 234 - font_width(time), 1, 72, TOP_TEXT);

  uint8_t text = menu_theme >= THEME_DSSMM_LIGHT ? FT_COLOR : 0;
  progress_text(error_message ? error_message : "Saving previous game",
                frame, 27, text);
  if (!artwork_mode) {
    draw_menu_selection(frame, 70, 20, 220);
    draw_text_ovf_color("GBA", frame, 28, 68, 32, SELECTED_TEXT);
    draw_text_ovf_color(game_name, frame, 68, 68, 144, SELECTED_TEXT);
  } else {
    progress_text(game_name, frame, 42, text);
    if (artwork_valid) {
      unsigned width = preview_info.width * 3 / 4;
      unsigned height = 60;
      unsigned x = ((SCREEN_WIDTH - width) / 2) & ~1u;
      artwork_blit_scaled_cropped((volatile uint16_t *)frame,
          sdr_state->artwork_pixels, &preview_info, x, 63, width, height);
    } else {
      draw_central_text("GBA", frame, SCREEN_WIDTH / 2, 88);
    }
  }
  progress_text(error_message ? "Check SD card" : "Please wait", frame, 134, text);
}

static void render_dssmm_settings_background(volatile uint8_t *frame,const char *title) {
  dssmm_background_palette(MEM_PALETTE,menu_theme==THEME_DSSMM_DARK);
  dssmm_background_draw(frame,menu_theme==THEME_DSSMM_DARK,DSSMM_BG_SETTINGS);
  render_dssmm_settings_header(frame,title);
}

static void render_settings_home(volatile uint8_t *frame) {
  static const char * const labels[]={"Interface","Games","Hardware","System","Info"
#ifdef DSSMM_HELP_CATEGORY
    ,"Help"
#endif
  };
  render_dssmm_settings_background(frame,"Settings");
  int line_h=menu_theme>=THEME_DSSMM_LIGHT?14:18;
  unsigned step=settings_motion.active?MIN(frame_count-settings_motion.start,8):8;
  int highlight_y=settings_motion.active?
    settings_motion.from_y+((int)(settings_motion.to_y-settings_motion.from_y)*(int)step)/8:
    24+(int)launcher_category*line_h;
  draw_menu_selection(frame,highlight_y,112,224);
  if(settings_motion.active && step==8)settings_motion.active=false;
  for(unsigned i=0;i<LAUNCHER_CATEGORY_COUNT;++i) {
    unsigned y=(menu_theme>=THEME_DSSMM_LIGHT?24:menu_font==FONT_STYLE_DSSMM?22:24)+i*line_h;
    draw_text_ovf(labels[i],frame,19,y,93);
    draw_text_ovf_color(">",frame,119,y,104,i==launcher_category?SELECTED_TEXT:FT_COLOR);
  }

}

#ifdef DSSMM_HELP_CATEGORY
/* DSSMM_HELP_DATA_BEGIN */
static const char *const help_controls_lines[]={
  "D-pad  Select a panel",
  "A      Open or confirm",
  "B      Back one page",
  "Start   Return home",
  "Up/Down Choose topic",
  "Hold Start deletes",
  "Double Select favourites",
  NULL
};
static const char *const help_operation_lines[]={
  "Settings save to",
  "SYSTEM/SETTINGS.TXT",
  "Interface sets font,",
  "theme, view and art.",
  "Games and Hardware",
  "filter native options.",
  "Clock runs in menu.",
  NULL
};
static const char *const help_artwork_lines[]={
  "IMGS: wide art",
  "IMGS2: box art",
  "CUSTOM overrides names",
  "and folder artwork.",
  "Title art may use the",
  "GBA header code BMP.",
  "Artwork Off hides art.",
  NULL
};
static const char *const help_plugins_lines[]={
  "PLUG/<ext> runs a",
  "PogoShell plugin first.",
  "Built-ins vary by board;",
  "Info lists this card.",
  "Plugins get the file,",
  "the full path and a",
  "0x58-byte argument block.",
  NULL
};
static const char *const help_about_lines[]={
  "SuperFW DSSMM Kernel",
  "SuperFW by davidgfnet",
  "DS Style by FrankieT19",
  "Mixed by Merkin",
  NULL
};
static unsigned launcher_help_topic_total(void) {return 5;}
static const char *launcher_help_topic_name(unsigned topic) {
  switch(topic) {
  case 1:return "Operation";
  case 2:return "Artwork";
  case 3:return "Plugins";
  case 4:return "About";
  default:return "Controls";
  }
}
static const char *const *launcher_help_lines(unsigned topic) {
  switch(topic) {
  case 1:return help_operation_lines;
  case 2:return help_artwork_lines;
  case 3:return help_plugins_lines;
  case 4:return help_about_lines;
  default:return help_controls_lines;
  }
}
static unsigned launcher_help_line_total(unsigned topic) {
  const char *const *lines=launcher_help_lines(topic);
  unsigned count=0;
  while(lines[count] && *lines[count])count++;
  return count;
}
static int launcher_help_line_y(unsigned row) {
  const int line_h=menu_font==FONT_STYLE_DSSMM?14:18;
  return (menu_font==FONT_STYLE_DSSMM?22:24)+(int)row*line_h;
}
static int launcher_help_highlight_y(void) {
  if(!help_motion.active)return launcher_help_line_y(launcher_help_topic);
  unsigned step=MIN(frame_count-help_motion.start,8);
  int y=help_motion.from_y+((int)(help_motion.to_y-help_motion.from_y)*(int)step)/8;
  if(step==8)help_motion.active=false;
  return y;
}
/* DSSMM_HELP_DATA_END */

static void render_launcher_help_list(volatile uint8_t *frame) {
  render_dssmm_settings_background(frame,"Help");
  draw_menu_selection(frame,launcher_help_highlight_y(),112,224);
  for(unsigned i=0;i<launcher_help_topic_total();++i)
    draw_text_ovf_color(">",frame,119,launcher_help_line_y(i),104,
                        i==launcher_help_topic?SELECTED_TEXT:FT_COLOR);
  for(unsigned i=0;i<launcher_help_topic_total();++i)
    draw_text_ovf(launcher_help_topic_name(i),frame,23,launcher_help_line_y(i),88);
}

static void render_launcher_help_topic(volatile uint8_t *frame) {
  /* Same full-width lined panel as the Info menu, with padded text. */
  draw_lined_panel(frame);
  render_dssmm_settings_header(frame,launcher_help_topic_name(launcher_help_topic));
  const char *const *lines=launcher_help_lines(launcher_help_topic);
  const int row0=26;
  const int line_h=14;
  unsigned rows=launcher_help_line_total(launcher_help_topic);
  if(rows>7)rows=7;
  for(unsigned i=0;i<rows;++i)
    draw_text_ovf(lines[i],frame,8,row0+(int)i*line_h,224);
  /* One fixed hint row on every topic page, two pixels below the old
     seven-line position. */
  const int hint_y=menu_font==FONT_STYLE_DSSMM?134:132;
  draw_text_ovf("B: Back",frame,8,hint_y,96);
  draw_rightj_text("Start: Home",frame,232,hint_y);
}
#endif

static const struct {
  const t_mrender_fn render;
  const int max_submenu;
} popup_windows[] = {
  { render_gba_load_popup, GbaLoadCNT },
  { render_sav_menu_popup, 1 },
  { render_fw_flash_popup, 1 },
  { render_filemgr,        1 },
  #ifdef SUPPORT_NORGAMES
  { render_gba_norwrite,   GbaNorWrCNT },
  { render_gba_norload,    GbaNorLoadCNT },
  #endif
};

static launcher_notice save_notice;
static void render_menu_notice(volatile uint8_t *frame) {
  const char *notice=spop.alert_msg;
  if(!notice && save_notice.visible)notice="Saving settings...";
  if (notice) {
    draw_box_full(frame, 15, 227, SCREEN_HEIGHT / 2 - 20, SCREEN_HEIGHT / 2 + 20, FG_COLOR, HI_COLOR);
    draw_central_text_color(notice, frame, SCREEN_WIDTH / 2, SCREEN_HEIGHT / 2 - 8, selection_text_color());
    REG_WIN0H = 226 | (14 << 8);
    REG_WIN0V = (SCREEN_HEIGHT / 2 + 20) | ((SCREEN_HEIGHT / 2 - 20) << 8);
  } else {
    REG_WIN0H = 0;
    REG_WIN0V = 0;
  }
}

// Renders the menu. Arg0 represents the frame count difference with the
// previous rendered frame (for animations and similar stuff).
#pragma GCC optimize ("O2")

/* Routing favors size; pixel/scaling functions retain their own hot settings. */
__attribute__((optimize("Os")))
void menu_render(unsigned fcnt) {
  bool notice_was_visible=save_notice.visible;
  launcher_notice_update(&save_notice,frame_count,settings_save_preparing());
  if(notice_was_visible!=save_notice.visible) {
    launcher_invalidate();
    browser_fast_valid[0]=browser_fast_valid[1]=false;
  }
  objnum = 0;
  volatile uint8_t *frame = &MEM_VRAM_U8[0xA000*framen];
  if (restart_required) {
    REG_DISPCNT=(REG_DISPCNT&0x10)|0x0404;
    REG_WIN0H=REG_WIN0V=0;
    render_restart_required(frame);
    return;
  }
  if (carousel_source_active() && browser_view && menu_animations)
    /* One trajectory step per rendered frame, like the EZ-FLASH animation
       loop. Advancing by elapsed VBlanks skipped intermediate positions
       whenever a frame overran, which is the visible carousel choppiness. */
    browser_motion_offset = browser_motion_advance(&browser_motion, browser_motion_offset, fcnt ? 1 : 0);
  else
    browser_motion_offset = 0;
  if(!menu_animations){
    interface_motion.active=false;
    launcher_motion.active=false;
    settings_motion.active=false;
  }

  bool ds_style=menu_theme>=THEME_DSSMM_LIGHT;
  bool launcher=ds_style && launcher_page && !spop.pop_num &&
      !spop.qpop.message && !spop.rtcpop.callback && !spop.alert_msg;
  if(launcher && launcher_page==1 && launcher_motion.active)
    launcher_invalidate();
  if(launcher && launcher_page==2 && settings_motion.active)
    launcher_invalidate();
  if(ds_style)
    dssmm_background_palette(MEM_PALETTE,menu_theme==THEME_DSSMM_DARK);
  if(!(launcher && launcher_page==1 && launcher_valid[framen]))
    render_topbar_background(frame);

  bool fast_carousel = !launcher && carousel_source_active() && browser_view && !browser_folders_only() &&
      browser_motion_offset == 0 && !spop.qpop.message && !spop.rtcpop.callback &&
      !spop.pop_num && !spop.alert_msg;
  if (!fast_carousel) browser_fast_valid[0] = browser_fast_valid[1] = false;
  browser_fast_reuse = fast_carousel && browser_fast_valid[framen] &&
      browser_fast_selection[framen] == carousel_source_selected() &&
      browser_fast_view[framen] == carousel_source_key() &&
      browser_fast_mode[framen] == artwork_mode;
  // Preserve stable artwork in each Mode 4 page; text is refreshed separately.
  if (!browser_fast_reuse && !(launcher && launcher_valid[framen])) {
    if(ds_style && !launcher) {
      /* List views (including the folders-only list fallback) get the
         DE SD_LIST background; repaint the top bar over its top rows. */
      bool list_view = !browser_view || browser_folders_only();
      if((smenu.menu_tab==MENUTAB_RECENT && list_view) ||
          (smenu.menu_tab==MENUTAB_ROMBROWSE && list_view)
#ifdef SUPPORT_NORGAMES
          || (smenu.menu_tab==MENUTAB_NORBROWSE && list_view)
#endif
        )
      {
        dssmm_background_draw(frame,menu_theme==THEME_DSSMM_DARK,DSSMM_BG_LIST);
        render_topbar_background(frame);
      }
      else {
        unsigned kind=(carousel_source_active() && !browser_folders_only())?(browser_view==2?DSSMM_BG_VERTICAL:DSSMM_BG_HORIZONTAL):
                      DSSMM_BG_GRID;
        if(!carousel_background_frame(frame,menu_theme==THEME_DSSMM_DARK,kind))
          dssmm_background_draw(frame,menu_theme==THEME_DSSMM_DARK,kind);
        render_topbar_background(frame);
      }
    } else dma_memset16(&frame[16*SCREEN_WIDTH],dup8(BG_COLOR),SCREEN_WIDTH*(SCREEN_HEIGHT-16)/2);
  }
  if(!ds_style) {
    int mintab=(recent_menu && smenu.recent.maxentries)?MENUTAB_RECENT:MENUTAB_ROMBROWSE;
    for(unsigned i=mintab;i<MENUTAB_MAX;++i)
      if(i==smenu.menu_tab)render_icon((i-mintab)*16,0,i+ICON_RECENT);
      else render_icon_trans((i-mintab)*16,0,i+ICON_RECENT);
  }

  if(launcher || (smenu.menu_tab!=MENUTAB_UILANG && smenu.menu_tab!=MENUTAB_VIEWOPTS))interface_motion.active=false;
  if(launcher || smenu.menu_tab!=MENUTAB_SETTINGS)set_motion.active=false;
  if(launcher || smenu.menu_tab!=MENUTAB_TOOLS)tools_motion.active=false;
#ifdef DSSMM_HELP_CATEGORY
  if(launcher && launcher_page==3 && help_motion.active)launcher_invalidate();
#endif
  if(launcher) {
    if(!launcher_valid[framen]) {
      if(launcher_page==1)render_start(frame);
      else if(launcher_page==2) {dssmm_background_clear(frame,menu_theme==THEME_DSSMM_DARK,0,16,240,144);render_settings_home(frame);}
#ifdef DSSMM_HELP_CATEGORY
      else if(launcher_page==3)render_launcher_help_list(frame);
      else render_launcher_help_topic(frame);
#endif
      launcher_valid[framen]=true;
    }
    if(launcher_page==1){render_start_bar(frame);launcher_draw_selection(frame);}
    else if(launcher_page==2)render_dssmm_settings_header(frame,"Settings");
#ifdef DSSMM_HELP_CATEGORY
    /* The top bar background is redrawn every frame, so the header text must
       be too, or the cached page loses it after the first frame. */
    else if(launcher_page==3)render_dssmm_settings_header(frame,"Help");
    else render_dssmm_settings_header(frame,launcher_help_topic_name(launcher_help_topic));
#endif
    render_menu_notice(frame);
    return;
  }
  launcher_invalidate();

  if(ds_style && (spop.pop_num || spop.qpop.message || spop.rtcpop.callback))
    draw_lined_panel(frame);
  if (spop.qpop.message)
    render_popupq(frame, fcnt);
  else if (spop.rtcpop.callback)
    render_rtcpop(frame);
  else {
    if (spop.pop_num) {
      popup_windows[spop.pop_num - 1].render(frame);
      spop.anim += fcnt * animspd_lut[anim_speed];
    } else {
      static const t_mrender_fn renderfns[] = {
        render_recent,
        render_browser,
        #ifdef SUPPORT_NORGAMES
        render_flashbrowser,
        #endif
        render_settings,
        render_ui_settings,
        render_ui_settings,
        render_tools,
        render_info,
      };
      renderfns[smenu.menu_tab](frame);
      smenu.anim_state += fcnt * animspd_lut[anim_speed];
    }
  }

  if (fast_carousel) {
    browser_fast_valid[framen] = true;
    browser_fast_selection[framen] = carousel_source_selected();
    browser_fast_view[framen] = carousel_source_key();
    browser_fast_mode[framen] = artwork_mode;
  }

  if(ds_style) {
    static const char *const titles[]={"Recents","SD Card",
#ifdef SUPPORT_NORGAMES
      "NOR Flash",
#endif
      "Settings","Interface","View options","System","Info"};
    const char *title=titles[smenu.menu_tab];
    if(smenu.menu_tab==MENUTAB_SETTINGS && launcher_settings_group)
      title=launcher_settings_group==1?"Games":"Hardware";
    render_dssmm_settings_header(frame,title);
  }
  render_menu_notice(frame);
}

void menu_flip() {
  for (unsigned i = 0; i < objnum; i++) {
    MEM_OAM[i*4+0] = fobjs[i].y | 0x2000;  // Use 256 entries palette
    MEM_OAM[i*4+1] = fobjs[i].x | 0x4000;  // Size 16x16
    MEM_OAM[i*4+2] = fobjs[i].tn + 512;    // OBJ numbers start at 512 for Mode 4
  }
  dma_memset16(&MEM_OAM[objnum*4], 0, 256 - objnum*2);  // Clear unused objects
  REG_DISPCNT = (REG_DISPCNT & ~0x10) | (framen << 4);
  framen ^= 1;
  if (recent_dirty) {
    recent_flush(sdr_state->rentries, smenu.recent.maxentries);
    recent_dirty = false;
  }
  /* Show the snapshot notice before a synchronous read or large-file fallback. */
  if(!settings_save_poll())spop.alert_msg=msgs[lang_id][MSG_ERR_SETSAVE];
}

/* Cold setup/action paths favor size; rendering above retains -O2. */
#pragma GCC optimize ("Os")

static void boot_select_last_game(void)
{
  launcher_page=0;
  smenu.menu_tab=MENUTAB_ROMBROWSE;
  if(!smenu.recent.maxentries) return;
  const t_rentry *last=&sdr_state->rentries[0];
  if(last->flags & FLAG_RECENT_NOR) return;
  if(!last->fname_offset) return;
  memcpy(smenu.browser.cpath,last->fpath,last->fname_offset);
  smenu.browser.cpath[last->fname_offset]=0;
  browser_reload();
  for(unsigned i=0;i<smenu.browser.dispentries;i++)
    if(!strcmp(sdr_state->filefilter[i]->fname,last->fpath+last->fname_offset)){
      smenu.browser.selector=i;
      smenu.browser.seloff=MAX(0,(int)i-BROWSER_ROWS/2);
      break;
    }
}

void menu_init(int sram_testres) {
  restart_required=false;
  save_notice=(launcher_notice){0};
  update_unlock.position=0;
  browser_invalidate_artwork();
  // Reset to ROM browser and SD card root.
  memset(&smenu, 0, sizeof(smenu));
  memset(&spop, 0, sizeof(spop));

  // Reset the file browser as well.
  strcpy(smenu.browser.cpath, "/");
  browser_reload();
  flashbrowser_reload();

  // Load recent ROMs (we could disable this for speed)
  recent_reload();
#ifdef DSSMM_FAVOURITES
  favourite_load(&favourites);
#endif

  reload_theme(menu_theme);
  launcher_page=menu_theme>=THEME_DSSMM_LIGHT?1:0;launcher_selected=1;
  launcher_clock_set(menu_clock_seed);

  smenu.menu_tab = (recent_menu && smenu.recent.maxentries) ? MENUTAB_RECENT : MENUTAB_ROMBROWSE;

  /* DE-parity Boot to destination (shared persisted menu_boot_to). */
  switch(menu_boot_to) {
    case 1: /* SD */
      launcher_page=0;
      smenu.menu_tab=MENUTAB_ROMBROWSE;
      break;
    case 2: /* NOR (Recents substitute where unsupported) */
      launcher_page=0;
#ifdef SUPPORT_NORGAMES
      smenu.menu_tab=MENUTAB_NORBROWSE;
#else
      if(smenu.recent.maxentries)smenu.menu_tab=MENUTAB_RECENT;
#endif
      break;
    case 3: /* Last game */
      boot_select_last_game();
      break;
    case 4: /* Recents */
    case 5: /* Favorites (no favorites page on SuperFW; Recents substitute) */
      launcher_page=0;
      if(smenu.recent.maxentries)smenu.menu_tab=MENUTAB_RECENT;
      break;
    default: /* Start: keep launcher_page/tab defaults above */
      if(!start_screen_enabled){launcher_page=0;smenu.menu_tab=MENUTAB_ROMBROWSE;}
      break;
  }

  if(quick_start_hotkey && smenu.recent.maxentries &&
     !(sdr_state->rentries[0].flags & FLAG_RECENT_NOR)){
    static const uint16_t masks[]={0,KEY_BUTTA,KEY_BUTTB,KEY_BUTTSEL,KEY_BUTTSTA,KEY_BUTTRIGHT,KEY_BUTTLEFT,KEY_BUTTUP,KEY_BUTTDOWN,KEY_BUTTR,KEY_BUTTL};
    if(quick_start_hotkey < sizeof(masks)/sizeof(masks[0]) && (~REG_KEYINPUT & masks[quick_start_hotkey])){
      boot_select_last_game();
      if(smenu.browser.dispentries && smenu.browser.selector<smenu.browser.dispentries){
        char path[512];
        unsigned qidx=smenu.browser.selector;
        if(carousel_entry_path(qidx,path,sizeof(path))){
          uint8_t saved_mode=menu_boot_mode;
          menu_boot_mode=last_launch_mode?2:1;
          browser_open_gba(path,sdr_state->filefilter[qidx]->filesize,true);
          menu_boot_mode=saved_mode;
        }
      }
    }
  }

  // One read-only tile stream; extended cards reuse the native palette.
  enum { MenuIconBytes=sizeof(icons_img)+sizeof(gamegear_pixels)+sizeof(pce_pixels)+sizeof(ngp_pixels)+sizeof(ngpc_pixels)+sizeof(a26_pixels)+sizeof(video_pixels)+sizeof(image_pixels)+sizeof(sg_pixels)+sizeof(sc_pixels)+sizeof(col_pixels)+sizeof(music_pixels) };
#ifdef DSSMM_EXTERNAL_BACKGROUNDS
  const uint8_t *icon_pixels=dssmm_icon_pixels(MenuIconBytes);
  if(icon_pixels)dma_memcpy16(MEM_VRAM_OBJS,icon_pixels,MenuIconBytes/2);
  else {dma_memset16(MEM_VRAM_OBJS,0,MenuIconBytes/2);restart_required=true;}
#else
  dma_memcpy16(MEM_VRAM_OBJS,icons_img,sizeof(icons_img)/2);
  dma_memcpy16(MEM_VRAM_OBJS+sizeof(icons_img),gamegear_pixels,sizeof(gamegear_pixels)/2);
  dma_memcpy16(MEM_VRAM_OBJS+sizeof(icons_img)+sizeof(gamegear_pixels),pce_pixels,sizeof(pce_pixels)/2);
  dma_memcpy16(MEM_VRAM_OBJS+sizeof(icons_img)+sizeof(gamegear_pixels)+sizeof(pce_pixels),ngp_pixels,sizeof(ngp_pixels)/2);
  dma_memcpy16(MEM_VRAM_OBJS+sizeof(icons_img)+sizeof(gamegear_pixels)+sizeof(pce_pixels)+sizeof(ngp_pixels),ngpc_pixels,sizeof(ngpc_pixels)/2);
  dma_memcpy16(MEM_VRAM_OBJS+sizeof(icons_img)+sizeof(gamegear_pixels)+sizeof(pce_pixels)+sizeof(ngp_pixels)+sizeof(ngpc_pixels),a26_pixels,sizeof(a26_pixels)/2);
  dma_memcpy16(MEM_VRAM_OBJS+sizeof(icons_img)+sizeof(gamegear_pixels)+sizeof(pce_pixels)+sizeof(ngp_pixels)+sizeof(ngpc_pixels)+sizeof(a26_pixels),video_pixels,sizeof(video_pixels)/2);
  dma_memcpy16(MEM_VRAM_OBJS+sizeof(icons_img)+sizeof(gamegear_pixels)+sizeof(pce_pixels)+sizeof(ngp_pixels)+sizeof(ngpc_pixels)+sizeof(a26_pixels)+sizeof(video_pixels),image_pixels,sizeof(image_pixels)/2);
  dma_memcpy16(MEM_VRAM_OBJS+sizeof(icons_img)+sizeof(gamegear_pixels)+sizeof(pce_pixels)+sizeof(ngp_pixels)+sizeof(ngpc_pixels)+sizeof(a26_pixels)+sizeof(video_pixels)+sizeof(image_pixels),sg_pixels,sizeof(sg_pixels)/2);
  dma_memcpy16(MEM_VRAM_OBJS+sizeof(icons_img)+sizeof(gamegear_pixels)+sizeof(pce_pixels)+sizeof(ngp_pixels)+sizeof(ngpc_pixels)+sizeof(a26_pixels)+sizeof(video_pixels)+sizeof(image_pixels)+sizeof(sg_pixels),sc_pixels,sizeof(sc_pixels)/2);
  dma_memcpy16(MEM_VRAM_OBJS+sizeof(icons_img)+sizeof(gamegear_pixels)+sizeof(pce_pixels)+sizeof(ngp_pixels)+sizeof(ngpc_pixels)+sizeof(a26_pixels)+sizeof(video_pixels)+sizeof(image_pixels)+sizeof(sg_pixels)+sizeof(sc_pixels),col_pixels,sizeof(col_pixels)/2);
  dma_memcpy16(MEM_VRAM_OBJS+sizeof(icons_img)+sizeof(gamegear_pixels)+sizeof(pce_pixels)+sizeof(ngp_pixels)+sizeof(ngpc_pixels)+sizeof(a26_pixels)+sizeof(video_pixels)+sizeof(image_pixels)+sizeof(sg_pixels)+sizeof(sc_pixels)+sizeof(col_pixels),music_pixels,sizeof(music_pixels)/2);
#endif
  dma_memcpy16(&MEM_PALETTE[256], icons_pal, sizeof(icons_pal) / 2);
  dma_memcpy16(&MEM_PALETTE[256+sizeof(icons_pal)/2],gamegear_palette,sizeof(gamegear_palette)/2);
  // Generate some icons (selector)
  dma_memset16(&MEM_VRAM_OBJS[63 * 256], dup8(SEL_COLOR), 256 / 2);

  // Further setup initial video regs. BG2 is setup in the bootloader already!
  REG_WININ  = 0x0004;     // Only BG2 is enabled in Win0
  REG_WINOUT = 0x0014;     // BG2 and OBJ enabled outside of Win0
  REG_WIN0H = 0;
  REG_WIN0V = 0;
  REG_DISPCNT |= 0x2000;   // Enable window 0

  // Setup alpha blending for the selector knob
  REG_BLDCNT = 0x1F40;
  REG_BLDALPHA = 0x0808;  // 50% alpha

  // If there's a test result to report, create a popup
  if (sram_testres >= 0)
    spop.alert_msg = sram_testres ? msgs[lang_id][MSG_SRAMTST_FAIL] :
                                    msgs[lang_id][MSG_SRAMTST_OK];
  else if (!settings_loaded_ok())
    spop.alert_msg="Could not read SETTINGS.TXT.";
}

int movedir_up() {
  char *p = smenu.browser.cpath;
  p = &p[strlen(p)-1];

  if (p != smenu.browser.cpath) {
    do {
      p--;
      if (*p == '/') {
        p[1] = 0;   // Shorten the path here
        return 1;
      }
    } while (p != smenu.browser.cpath);
  }
  return 0;
}

void start_flash_update(const char *fn, unsigned fwsize, bool validate_superfw) {
  // Flashing blocks the main loop (poll never runs): stop any looping
  // SFX chunk first or it screeches through the whole update.
  menu_sfx_stop();
  // Check again after confirmation, before opening or staging the update.
  if (fwsize < 512 || (fwsize & 1) || fwsize > FW_MAX_SIZE_KB*1024 ||
      (flashinfo.size && fwsize > flashinfo.size)) {
    spop.alert_msg = msgs[lang_id][MSG_FWUP_ERRSZ];
    return;
  }
  FIL fd;
  FRESULT res = f_open(&fd, fn, FA_READ);
  if (res != FR_OK)
    spop.alert_msg = msgs[lang_id][MSG_FWUP_ERRRD];
  else {
    bool loaded = f_size(&fd) == fwsize;
    spop.p.update.curr_state = FlashingLoading;
    menu_render(1); menu_flip();
    for (unsigned i = 0; loaded && i < fwsize; i += 4*1024) {
      UINT rdbytes;
      unsigned tord = MIN(4*1024u, fwsize - i);
      uint32_t tmp[1024];
      // The flash writers read complete 512-byte staging blocks.
      unsigned staged = (tord + 511) & ~511u;
      if (staged != tord)
        memset(tmp, 0xff, staged);
      loaded = f_read(&fd, tmp, tord, &rdbytes) == FR_OK && rdbytes == tord;
      if (loaded)
        dma_memcpy32(&sdr_state->scratch[i], tmp, staged / sizeof(tmp[0]));
    }
    if (f_close(&fd) != FR_OK || !loaded) {
      spop.alert_msg = msgs[lang_id][MSG_FWUP_ERRRD];
      return;
    }
    if (!validate_gba_header(sdr_state->scratch) ||
        check_superfw(sdr_state->scratch, NULL) != validate_superfw) {
      spop.alert_msg = msgs[lang_id][MSG_FWUP_BADHD];
      return;
    }
    spop.p.update.curr_state = FlashingChecking;
    menu_render(1); menu_flip();

    // Now proceed to validate the superfw if necessary.
    if (validate_superfw && !validate_superfw_variant(sdr_state->scratch))
      spop.alert_msg = msgs[lang_id][MSG_FWUP_BADFL];
    else if (validate_superfw && !validate_superfw_checksum(sdr_state->scratch, fwsize))
      spop.alert_msg = msgs[lang_id][MSG_FWUPD_BADCHK];
    else {
      // Can start the flashing!
      spop.p.update.curr_state = FlashingErasing;
      menu_render(1); menu_flip();

      bool erased_ok;
      #ifdef SUPPORT_NORGAMES
      if (flashinfo.blksize)
        erased_ok = flash_erase_sectors(ROM_FLASHFIRMW_ADDR, flashinfo.blksize,
                                        (fwsize + flashinfo.blksize - 1) / flashinfo.blksize);
      else
      #endif
        erased_ok = flash_erase_chip();

      if (!erased_ok)
        spop.alert_msg = msgs[lang_id][MSG_FWUP_ERRCL];
      else {
        spop.p.update.curr_state = FlashingWriting;
        menu_render(1); menu_flip();

        bool programmed_ok;
        #ifdef SUPPORT_NORGAMES
        if (flashinfo.size && flashinfo.blksize && flashinfo.blkcount && flashinfo.blkwrite)
          programmed_ok = flash_program_buffered(ROM_FLASHFIRMW_ADDR, sdr_state->scratch, fwsize, flashinfo.blkwrite);
        else
        #endif
          programmed_ok = flash_program(ROM_FLASHFIRMW_ADDR, sdr_state->scratch, fwsize);

        if (!programmed_ok)
          spop.alert_msg = msgs[lang_id][MSG_FWUP_ERRPG];
        else {
          if (!flash_verify(ROM_FLASHFIRMW_ADDR, sdr_state->scratch, fwsize))
            spop.alert_msg = msgs[lang_id][MSG_FWUP_ERRVR];
          else {
            // Done! Show a pop up, also go up with pop ups too.
            spop.alert_msg = msgs[lang_id][MSG_FWUPD_DONE];
          }
        }
      }
    }
    spop.pop_num = 0;
  }
}

static void keypress_popup_loadgba(unsigned newkeys) {
  #ifdef SUPPORT_NORGAMES
  if (spop.submenu == GbaLoadPopInfo &&
      (newkeys & (KEY_BUTTUP | KEY_BUTTDOWN | KEY_BUTTLEFT | KEY_BUTTRIGHT))) {
    gba_write_nor = !gba_write_nor;
    return;
  }
  #endif
  const unsigned maxm[] = {
    GBAInfoCNT,
    GBALdSetCNT,
    GBAPatchCNT,
  };
  unsigned maxsel = maxm[(int)spop.submenu];

  const int psel = spop.selector;
  if (newkeys & KEY_BUTTUP)
    spop.selector += maxsel - 1;
  if (newkeys & KEY_BUTTDOWN)
    spop.selector++;

  // Limit selector to its max value
  spop.selector %= maxsel;

  if (newkeys & KEY_BUTTLEFT) {
    if (spop.submenu == GbaLoadPopLoadS) {
      if (spop.selector == GBALdSetCheats)
        spop.p.load.l.use_cheats = !spop.p.load.l.use_cheats;
      if (spop.p.load.i.use_dsaving) {
        if (spop.selector == GBALdSetLoadP)
          spop.p.load.l.sram_load_type = (spop.p.load.l.sram_load_type + SaveLoadDSCNT - 1) % SaveLoadDSCNT;
      } else {
        if (spop.selector == GBALdSetLoadP)
          spop.p.load.l.sram_load_type = (spop.p.load.l.sram_load_type + SaveLoadCNT - 1) % SaveLoadCNT;
        else if (spop.selector == GBALdSetSaveP)
          spop.p.load.l.sram_save_type = (spop.p.load.l.sram_save_type + SaveCNT - 1) % SaveCNT;
      }
    }
    else if (spop.submenu == GbaLoadPopPatch) {
      if (spop.selector == GBALoadPatch)
        spop.p.load.i.patch_type = (spop.p.load.i.patch_type + PatchOptCNT - 1) % PatchOptCNT;
      else if (spop.selector == GBAInGameMen)
        spop.p.load.i.ingame_menu_enabled = !spop.p.load.i.ingame_menu_enabled;
      else if (spop.selector == GBASavePatch)
        spop.p.load.i.use_dsaving = !spop.p.load.i.use_dsaving;
      else if (spop.selector == GBARTCPatch)
        spop.p.load.i.rtc_patch_enabled = !spop.p.load.i.rtc_patch_enabled;
    }

    // Handle the different cases where the user attempts to select an invalid option.
    if (!spop.p.load.i.patches_cache_found && spop.p.load.i.patch_type == PatchEngine)
      spop.p.load.i.patch_type = PatchDatabase;  // Might be invalid, handled below.
    if (!spop.p.load.i.patches_datab_found && spop.p.load.i.patch_type == PatchDatabase)
      spop.p.load.i.patch_type = PatchNone;

    if (!dirsav_avail_sdram(&spop.p.load.i))
      spop.p.load.i.use_dsaving = false;

    // DirSav forces automatic saving
    if (spop.p.load.i.use_dsaving)
      spop.p.load.l.sram_save_type = SaveDirect;
    else if (spop.p.load.l.sram_save_type == SaveDirect)
      spop.p.load.l.sram_save_type = autosave_default ? SaveReboot : SaveDisable;

    // If DS is selected, do not allow manual mode.
    if (spop.p.load.l.sram_load_type == SaveLoadDisable && spop.p.load.i.use_dsaving)
      spop.p.load.l.sram_load_type = SaveLoadSav;
    // If no .sav is available, do not allow that option!
    if (spop.p.load.l.sram_load_type == SaveLoadSav && !spop.p.load.l.savefile_found)
      spop.p.load.l.sram_load_type = spop.p.load.i.use_dsaving ? SaveLoadReset : SaveLoadDisable;
  }
  if (newkeys & KEY_BUTTRIGHT) {
    if (spop.submenu == GbaLoadPopLoadS) {
      if (spop.selector == GBALdSetCheats)
        spop.p.load.l.use_cheats = !spop.p.load.l.use_cheats;
      if (spop.p.load.i.use_dsaving) {
        if (spop.selector == GBALdSetLoadP)
          spop.p.load.l.sram_load_type = (spop.p.load.l.sram_load_type + 1) % SaveLoadDSCNT;
      } else {
        if (spop.selector == GBALdSetLoadP)
          spop.p.load.l.sram_load_type = (spop.p.load.l.sram_load_type + 1) % SaveLoadCNT;
        else if (spop.selector == GBALdSetSaveP)
          spop.p.load.l.sram_save_type = (spop.p.load.l.sram_save_type + 1) % SaveCNT;
      }
    }
    else if (spop.submenu == GbaLoadPopPatch) {
      if (spop.selector == GBALoadPatch)
        spop.p.load.i.patch_type = (spop.p.load.i.patch_type + 1) % PatchOptCNT;
      else if (spop.selector == GBAInGameMen)
        spop.p.load.i.ingame_menu_enabled = !spop.p.load.i.ingame_menu_enabled;
      else if (spop.selector == GBASavePatch)
        spop.p.load.i.use_dsaving = !spop.p.load.i.use_dsaving;
      else if (spop.selector == GBARTCPatch)
        spop.p.load.i.rtc_patch_enabled = !spop.p.load.i.rtc_patch_enabled;
    }

    // If the database has no entry, then do not let the user select that mode.
    if (!spop.p.load.i.patches_datab_found && spop.p.load.i.patch_type == PatchDatabase)
      spop.p.load.i.patch_type = PatchEngine;  // Might be invalid, handled below.
    if (!spop.p.load.i.patches_cache_found && spop.p.load.i.patch_type == PatchEngine)
      spop.p.load.i.patch_type = PatchNone;

    if (!dirsav_avail_sdram(&spop.p.load.i))
      spop.p.load.i.use_dsaving = false;

    // DirSav forces automatic saving
    if (spop.p.load.i.use_dsaving)
      spop.p.load.l.sram_save_type = SaveDirect;
    else if (spop.p.load.l.sram_save_type == SaveDirect)
      spop.p.load.l.sram_save_type = autosave_default ? SaveReboot : SaveDisable;

    // If DS is selected, do not allow manual mode.
    if (spop.p.load.l.sram_load_type == SaveLoadDisable && spop.p.load.i.use_dsaving)
      spop.p.load.l.sram_load_type = SaveLoadSav;
    // If no .sav is available, do not allow that option!
    if (spop.p.load.l.sram_load_type == SaveLoadSav && !spop.p.load.l.savefile_found)
      spop.p.load.l.sram_load_type = SaveLoadReset;
  }

  // Disable ingame-menu if not available.
  if (!ingame_menu_avail_sdram(&spop.p.load.i))
    spop.p.load.i.ingame_menu_enabled = false;

  // If no RTC patches are available, force them to false.
  if (!rtcemu_avail(&spop.p.load.i))
    spop.p.load.i.rtc_patch_enabled = false;

  // Disable cheat loading if no cheats are avail, or IGM is disabled
  if (!spop.p.load.l.cheats_found || !spop.p.load.i.ingame_menu_enabled)
    spop.p.load.l.use_cheats = false;

  if (newkeys & KEY_BUTTA) {
    if (spop.submenu == GbaLoadPopLoadS && spop.selector == GBALdSetRTC && spop.p.load.i.rtc_patch_enabled) {
      void accept_rtc() {
        spop.p.load.l.rtcval = date2timestamp(&spop.rtcpop.val);
      }
      if (spop.p.load.i.rtc_patch_enabled) {
        timestamp2date(spop.p.load.l.rtcval, &spop.rtcpop.val);
        spop.rtcpop.menu_clock=false;
    spop.rtcpop.callback = accept_rtc;
      }
    }
    else if (spop.submenu == GbaLoadPopPatch && spop.selector == GBAPatchGen) {
      spop.alert_msg = msgs[lang_id][generate_patches_progress(spop.p.load.i.romfn, spop.p.load.i.romfs) ?
                          MSG_PATCHGEN_OK : MSG_ERR_GENERIC];
      // Try/Load the just-generated patches.
      spop.p.load.i.patches_cache_found = load_cached_patches(spop.p.load.i.romfn, &spop.p.load.i.patches_cache);
    }
    else if (spop.submenu == GbaLoadPopLoadS && spop.selector == GBALdRemember) {
      // Save settings to disk now!
      t_rom_load_settings ld_sett = {
        .patch_policy = spop.p.load.i.patch_type,
        .use_igm = spop.p.load.i.ingame_menu_enabled,
        .use_rtc = spop.p.load.i.rtc_patch_enabled,
        .use_dsaving = spop.p.load.i.use_dsaving
      };
      t_rom_launch_settings lh_sett = {
        .use_cheats = spop.p.load.l.use_cheats,
        .rtcts = spop.p.load.l.rtcval
      };

      save_rom_settings(spop.p.load.i.romfn, &ld_sett, &lh_sett);
      spop.alert_msg = msgs[lang_id][MSG_REMEMB_CFG_OK];
    }
    else if (GbaLoadPopInfo == spop.submenu) {
      #ifdef SUPPORT_NORGAMES
      if (gba_write_nor) {
        request_nor_write();
        return;
      }
      #endif

      // Honor load.patch_type.
      const t_patch *p = get_game_patch(&spop.p.load.i);
      EnumSavetype st = p ? p->save_mode : SaveTypeNone;

      // Prepare the savegame (load and store stuff, directsave...)
      t_dirsave_info dsinfo;
      progress_action=spop.p.load.l.sram_load_type==SaveLoadSav?ProgressSave:ProgressPrepareSave;loadrom_progress(0,1);
      unsigned errsave = prepare_savegame(
        spop.p.load.l.sram_load_type, spop.p.load.l.sram_save_type,
        st, &dsinfo, spop.p.load.l.savefn);
      if (errsave) {
        unsigned errmsg = (errsave == ERR_SAVE_BADSAVE)   ? MSG_ERR_SAVERD :
                          (errsave == ERR_SAVE_CANTALLOC) ? MSG_ERR_SAVEPR :
                          (errsave == ERR_SAVE_BADARG)    ? MSG_ERR_SAVEIT :
                                                            MSG_ERR_SAVEWR;
        spop.alert_msg = msgs[lang_id][errmsg];
        return;
      }

      t_rtc_info rtci = {
        .timestamp = spop.p.load.l.rtcval,
        .ts_step = rtcspeed_default
      };

      progress_action=ProgressGame;
      last_launch_mode = (spop.p.load.i.patch_type!=PatchNone || spop.p.load.i.ingame_menu_enabled || spop.p.load.i.rtc_patch_enabled || spop.p.load.l.use_cheats) ? 1 : 0;
      settings_save_request();settings_save_flush();
      unsigned err = load_gba_rom(
        spop.p.load.i.romfn, spop.p.load.i.romfs,
        spop.p.load.l.sram_save_type == SaveDisable ? NULL : spop.p.load.l.savefn, p,
        spop.p.load.l.sram_save_type == SaveDirect ? &dsinfo : NULL,
        spop.p.load.i.ingame_menu_enabled,
        spop.p.load.i.rtc_patch_enabled ? &rtci : NULL,
        spop.p.load.l.use_cheats ? spop.p.load.l.cheats_size : 0,
        loadrom_progress);
      if (err) {
        if (err==ERR_LOAD_RESTART) restart_required=true;
        else spop.alert_msg=msgs[lang_id][MSG_ERR_READ];
      }
    }
  }

  if (psel != spop.selector)
    spop.anim = 0;
}

static void keypress_popup_savefile(unsigned newkeys) {
  if (newkeys & KEY_BUTTUP)
    spop.selector = MAX(0, spop.selector - 1);
  if (newkeys & KEY_BUTTDOWN)
    spop.selector = MIN(SavMAX, spop.selector + 1);

  if (newkeys & KEY_BUTTA) {
    switch (spop.selector) {
    case SaveWrite:
      if (write_save_sram(spop.p.savopt.savfn))
        spop.alert_msg = msgs[lang_id][MSG_SAVOPT_MSG0];
      else
        spop.alert_msg = msgs[lang_id][MSG_SAVOPT_MSG_WERR];
      break;
    case SavLoad:
      if (load_save_sram(spop.p.savopt.savfn))
        spop.alert_msg = msgs[lang_id][MSG_SAVOPT_MSG1];
      else
        spop.alert_msg = msgs[lang_id][MSG_SAVOPT_MSG_RERR];
      break;
    case SavClear:
      if (wipe_sav_file(spop.p.savopt.savfn))
        spop.alert_msg = msgs[lang_id][MSG_SAVOPT_MSG2];
      else
        spop.alert_msg = msgs[lang_id][MSG_SAVOPT_MSG_WERR];
      break;
    case SavQuit:
      spop.pop_num = 0;
      break;
    };
  }
}

static void keypress_popup_flash(unsigned newkeys) {
  if ((curr_pressed_keys() & FLASH_GO_KEYS) == FLASH_GO_KEYS)
    start_flash_update(spop.p.update.fn, spop.p.update.fw_size, spop.p.update.issfw);
}

#ifdef SUPPORT_NORGAMES
/* The load and NOR-write popups share their leading t_load_gba_info. */
static unsigned nor_write_blocks(void) {
  return spop.p.norwr.i.romfs / NOR_BLOCK_SIZE + (spop.p.norwr.i.romfs % NOR_BLOCK_SIZE != 0);
}

/* Presentation only: native SuperChis allocation/erase/write/verify remain unchanged. */
/* Stable callback ABI also keeps native visual probes independent of LTO clones. */
__attribute__((noipa,optimize("Os")))
static void nor_write_progress(unsigned done,unsigned total) {
  /* Flash helpers return with SDRAM/SD mapped; keep fonts available to the UI. */
  set_supercard_mode(MAPPED_SDRAM,true,true);
  render_progress_panel(&MEM_VRAM_U8[0xa000*framen],done,total,ProgressNor);
  dma_memset16(MEM_OAM,0,256);
  REG_DISPCNT=(REG_DISPCNT&~0x10)|(framen<<4);framen^=1;
}

static void confirm_nor_write(bool confirm) {
  if (!confirm) return;
  unsigned blkcnt = nor_write_blocks();
  if (spop.p.norwr.i.romfs < 192 || spop.p.norwr.i.romfs > MAX_GBA_ROM_SIZE ||
      blkcnt > NOR_GAMEBLOCK_COUNT) {
    spop.alert_msg = "GBA ROM is too large to fit in NOR.";
    return;
  }
  /* Validate the source before discarding any existing NOR entries. */
  FIL fd;
  if (f_open(&fd, spop.p.norwr.i.romfn, FA_READ) != FR_OK) {
    spop.alert_msg = msgs[lang_id][MSG_ERR_READ];
    return;
  }
  bool source_ok = f_size(&fd) == spop.p.norwr.i.romfs;
  if (f_close(&fd) != FR_OK) source_ok = false;
  if (!source_ok) {
    spop.alert_msg = msgs[lang_id][MSG_ERR_READ];
    return;
  }
  if (nor_replace_games) {
    if (!flashmgr_wipe(ROM_FLASHMETA_ADDR, FLASH_METADATA_SIZE)) {
      spop.alert_msg = msgs[lang_id][MSG_ERR_NORUPD];
      return;
    }
  }
  flashbrowser_reload();
  if (smenu.fbrowser.freeblks < blkcnt || smenu.fbrowser.maxentries >= FLASHG_MAXFN_CNT) {
    spop.alert_msg = msgs[lang_id][MSG_ERR_NORSPC];
    return;
  }
  const t_load_gba_info *info = &spop.p.norwr.i;
  const t_patch *p = get_game_patch(info);
  const bool dirsaving = info->use_dsaving && dirsav_avail_flash(info);
  const bool ingame_menu = info->ingame_menu_enabled && ingame_menu_avail_flash(info);

  // Allocate the last entry for the new game.
  t_flash_game_entry ne = {
    .gamecode = *(uint32_t*)info->romh.gcode,
    .gamever = info->romh.version,
    .numblks = blkcnt,
    .gattrs = (dirsaving                 ? GATTR_SAVEDS : 0) |
              (ingame_menu               ? GATTR_IGM    : 0) |
              (info->rtc_patch_enabled   ? GATTR_RTC    : 0) |
              GATTR_SAVEM(p),
    .bnoffset = (uint8_t)(file_basename(info->romfn) - info->romfn),
    .entry_addr = ROM_ENTRYPOINT(info->romh)
  };
  memset(&ne.blkmap, 0, sizeof(ne.blkmap));
  strbcpy(ne.game_name, info->romfn, sizeof(ne.game_name));

  if (!flashmgr_allocate_blocks(ne.blkmap, blkcnt, (t_reg_entry*)&sdr_state->nordata)) {
    flashbrowser_reload();
    spop.alert_msg = msgs[lang_id][MSG_ERR_NORSPC];
    return;
  }

  /* Flashing remaps cartridge windows while the accept clip may
     still be playing: DMA1 would stream flash bytes as audio.
     Stop SFX first (firmware update already does this). */
  menu_sfx_stop();
  // Go ahead and start the flasher-loader with patching support.
  unsigned errc = flash_gba_nor(info->romfn, info->romfs, &info->romh, p,
                                dirsaving, ingame_menu,
                                info->rtc_patch_enabled,
                                ne.blkmap, nor_write_progress,
                                sdr_state->scratch, scratch_mem_size);
  if (errc)
    spop.alert_msg = msgs[lang_id][errc == ERR_LOAD_BADROM ? MSG_ERR_READ : MSG_ERR_NORUPD];
  else {
    // Now we can just write the metadata entry!
    memcpy32(&sdr_state->nordata.games[smenu.fbrowser.maxentries], &ne, sizeof(ne));
    sdr_state->nordata.gamecnt++;
    if (!flashmgr_store(ROM_FLASHMETA_ADDR, FLASH_METADATA_SIZE, (t_reg_entry*)&sdr_state->nordata))
      spop.alert_msg = msgs[lang_id][MSG_ERR_NORUPD];
    else {
      spop.alert_msg = msgs[lang_id][MSG_NOR_WROK];
      spop.pop_num = POPUP_NONE;
    }
  }

  flashbrowser_reload();
}

static void request_nor_write(void) {
  flashbrowser_reload();
  unsigned blkcnt = nor_write_blocks();
  if (spop.p.norwr.i.romfs < 192 || spop.p.norwr.i.romfs > MAX_GBA_ROM_SIZE ||
      blkcnt > NOR_GAMEBLOCK_COUNT) {
    spop.alert_msg = "GBA ROM is too large to fit in NOR.";
    return;
  }
  nor_replace_games = smenu.fbrowser.freeblks < blkcnt ||
                      smenu.fbrowser.maxentries >= FLASHG_MAXFN_CNT;
  spop.qpop.message = nor_replace_games
    ? "Erase existing NOR games and write this ROM?"
    : "Write this GBA ROM to NOR?";
  spop.qpop.default_button = msgs[lang_id][MSG_Q_NO];
  spop.qpop.confirm_button = msgs[lang_id][MSG_Q_YES];
  spop.qpop.option = 0;
  spop.qpop.callback = confirm_nor_write;
  spop.qpop.clear_popup_ok = false;
}

static void keypress_popup_norwrite(unsigned newkeys) {
  if (newkeys & KEY_BUTTUP)
    spop.selector = MAX(0, spop.selector - 1);
  if (newkeys & KEY_BUTTDOWN)
    spop.selector = MIN(GBAPatchCNT - 1, spop.selector + 1);

  if (spop.submenu == GbaNorWrPatch) {
    if (newkeys & (KEY_BUTTLEFT|KEY_BUTTRIGHT)) {
      if (spop.selector == GBALoadPatch)
        spop.p.norwr.i.patch_type = (spop.p.norwr.i.patch_type +
                                     ((newkeys & KEY_BUTTRIGHT) ? 1 : PatchOptCNT - 1)) % PatchOptCNT;
      else if (spop.selector == GBAInGameMen)
        spop.p.norwr.i.ingame_menu_enabled = !spop.p.norwr.i.ingame_menu_enabled;
      else if (spop.selector == GBASavePatch)
        spop.p.norwr.i.use_dsaving = !spop.p.norwr.i.use_dsaving;
      else if (spop.selector == GBARTCPatch)
        spop.p.norwr.i.rtc_patch_enabled = !spop.p.norwr.i.rtc_patch_enabled;
    }

    if (newkeys & KEY_BUTTLEFT) {
      // Handle the different cases where the user attempts to select an invalid option.
      if (!spop.p.norwr.i.patches_cache_found && spop.p.norwr.i.patch_type == PatchEngine)
        spop.p.norwr.i.patch_type = PatchDatabase;  // Might be invalid, handled below.
      if (!spop.p.norwr.i.patches_datab_found && spop.p.norwr.i.patch_type == PatchDatabase)
        spop.p.norwr.i.patch_type = PatchNone;
    }
    if (newkeys & KEY_BUTTRIGHT) {
      // If the database has no entry, then do not let the user select that mode.
      if (!spop.p.norwr.i.patches_datab_found && spop.p.norwr.i.patch_type == PatchDatabase)
        spop.p.norwr.i.patch_type = PatchEngine;  // Might be invalid, handled below.
      if (!spop.p.norwr.i.patches_cache_found && spop.p.norwr.i.patch_type == PatchEngine)
        spop.p.norwr.i.patch_type = PatchNone;
    }

    // Disable certain features (depends on patch types)
    if (!dirsav_avail_flash(&spop.p.norwr.i))
      spop.p.norwr.i.use_dsaving = false;
    if (!ingame_menu_avail_flash(&spop.p.norwr.i))
      spop.p.norwr.i.ingame_menu_enabled = false;
    if (!rtcemu_avail(&spop.p.norwr.i))
      spop.p.norwr.i.rtc_patch_enabled = false;

    if ((newkeys & KEY_BUTTA) && spop.selector == GBAPatchGen) {
      spop.alert_msg = msgs[lang_id][generate_patches_progress(spop.p.norwr.i.romfn, spop.p.norwr.i.romfs) ?
                          MSG_PATCHGEN_OK : MSG_ERR_GENERIC];
      // Try/Load the just-generated patches.
      spop.p.norwr.i.patches_cache_found = load_cached_patches(spop.p.norwr.i.romfn, &spop.p.norwr.i.patches_cache);
    }
  } else {
    if (newkeys & KEY_BUTTA) {
      request_nor_write();
    }
  }
}

static void keypress_popup_norload(unsigned newkeys) {
  if (newkeys & KEY_BUTTUP)
    spop.selector = MAX(0, spop.selector - 1);
  if (newkeys & KEY_BUTTDOWN)
    spop.selector = MIN(GBALdSetCNT - 1, spop.selector + 1);

  const t_flash_game_entry *e = spop.p.norld.e;
  bool uses_dsave = e->gattrs & GATTR_SAVEDS;
  bool uses_igm   = e->gattrs & GATTR_IGM;
  bool uses_rtc   = e->gattrs & GATTR_RTC;

  if (newkeys & KEY_BUTTLEFT) {
    if (spop.submenu == GbaNorLoad) {
      if (spop.selector == GBALdSetCheats)
        spop.p.norld.l.use_cheats = !spop.p.norld.l.use_cheats;
      if (uses_dsave) {
        if (spop.selector == GBALdSetLoadP)
          spop.p.norld.l.sram_load_type = (spop.p.norld.l.sram_load_type + SaveLoadDSCNT - 1) % SaveLoadDSCNT;
      } else {
        if (spop.selector == GBALdSetLoadP)
          spop.p.norld.l.sram_load_type = (spop.p.norld.l.sram_load_type + SaveLoadCNT - 1) % SaveLoadCNT;
        else if (spop.selector == GBALdSetSaveP)
          spop.p.norld.l.sram_save_type = (spop.p.norld.l.sram_save_type + SaveCNT - 1) % SaveCNT;
      }
    }

    // DirSav forces automatic saving
    if (uses_dsave)
      spop.p.norld.l.sram_save_type = SaveDirect;
    else if (spop.p.norld.l.sram_save_type == SaveDirect)
      spop.p.norld.l.sram_save_type = autosave_default ? SaveReboot : SaveDisable;

    // If DS is selected, do not allow manual mode.
    if (spop.p.norld.l.sram_load_type == SaveLoadDisable && uses_dsave)
      spop.p.norld.l.sram_load_type = SaveLoadSav;
    // If no .sav is available, do not allow that option!
    if (spop.p.norld.l.sram_load_type == SaveLoadSav && !spop.p.norld.l.savefile_found)
      spop.p.norld.l.sram_load_type = uses_dsave ? SaveLoadReset : SaveLoadDisable;
  }
  if (newkeys & KEY_BUTTRIGHT) {
    if (spop.submenu == GbaNorLoad) {
      if (spop.selector == GBALdSetCheats)
        spop.p.norld.l.use_cheats = !spop.p.norld.l.use_cheats;
      if (uses_dsave) {
        if (spop.selector == GBALdSetLoadP)
          spop.p.norld.l.sram_load_type = (spop.p.norld.l.sram_load_type + 1) % SaveLoadDSCNT;
      } else {
        if (spop.selector == GBALdSetLoadP)
          spop.p.norld.l.sram_load_type = (spop.p.norld.l.sram_load_type + 1) % SaveLoadCNT;
        else if (spop.selector == GBALdSetSaveP)
          spop.p.norld.l.sram_save_type = (spop.p.norld.l.sram_save_type + 1) % SaveCNT;
      }
    }

    // DirSav forces automatic saving
    if (uses_dsave)
      spop.p.norld.l.sram_save_type = SaveDirect;
    else if (spop.p.norld.l.sram_save_type == SaveDirect)
      spop.p.norld.l.sram_save_type = autosave_default ? SaveReboot : SaveDisable;

    // If DS is selected, do not allow manual mode.
    if (spop.p.norld.l.sram_load_type == SaveLoadDisable && uses_dsave)
      spop.p.norld.l.sram_load_type = SaveLoadSav;
    // If no .sav is available, do not allow that option!
    if (spop.p.norld.l.sram_load_type == SaveLoadSav && !spop.p.norld.l.savefile_found)
      spop.p.norld.l.sram_load_type = SaveLoadReset;
  }

  // Disable cheat loading if no cheats are avail, or IGM is disabled
  if (!spop.p.norld.l.cheats_found || !uses_igm)
    spop.p.norld.l.use_cheats = false;

  if (newkeys & KEY_BUTTA) {
    if (spop.submenu == GbaLoadPopInfo) {
      const int stype = GET_GATTR_SAVEM(e->gattrs);
      const EnumSavetype st = stype < 0 ? SaveTypeNone : stype;
      bool uses_dsave = e->gattrs & GATTR_SAVEDS;
      bool uses_igm   = e->gattrs & GATTR_IGM;
      bool uses_rtc   = e->gattrs & GATTR_RTC;

      t_dirsave_info dsinfo;
      progress_action=spop.p.norld.l.sram_load_type==SaveLoadSav?ProgressSave:ProgressPrepareSave;loadrom_progress(0,1);
      unsigned errsave = prepare_savegame(
        spop.p.norld.l.sram_load_type, spop.p.norld.l.sram_save_type,
        st, &dsinfo, spop.p.norld.l.savefn);
      if (errsave) {
        unsigned errmsg = (errsave == ERR_SAVE_BADSAVE)   ? MSG_ERR_SAVERD :
                          (errsave == ERR_SAVE_CANTALLOC) ? MSG_ERR_SAVEPR :
                          (errsave == ERR_SAVE_BADARG)    ? MSG_ERR_SAVEIT :
                                                            MSG_ERR_SAVEWR;
        spop.alert_msg = msgs[lang_id][errmsg];
        return;
      }
      t_rtc_info rtci = {
        .timestamp = spop.p.norld.l.rtcval,
        .ts_step = rtcspeed_default
      };


      last_launch_mode = spop.p.norld.l.use_cheats ? 1 : 0;
      settings_save_request();settings_save_flush();
      unsigned err = launch_gba_nor(
        e->game_name,
        spop.p.norld.l.sram_save_type == SaveDisable ? NULL : spop.p.norld.l.savefn,
        e->blkmap, e->numblks,
        uses_dsave ? &dsinfo : NULL,
        uses_rtc ? &rtci : NULL,
        uses_igm,
        spop.p.norld.l.use_cheats ? spop.p.norld.l.cheats_size : 0);
      if (err) spop.alert_msg=msgs[lang_id][MSG_ERR_READ];
    }
    else if (spop.selector == GBALdRemember) {
      // Save settings to disk now!
      t_rom_load_settings ld_sett = {  // Use defaults in case it doesn't really exist
        .patch_policy = patcher_default,
        .use_igm = ingamemenu_default,
        .use_rtc = rtcpatch_default,
        .use_dsaving = autosave_prefer_ds
      };
      t_rom_launch_settings lh_sett = {
        .use_cheats = spop.p.norld.l.use_cheats,
        .rtcts = spop.p.norld.l.rtcval
      };

      // We load the loading settings to ensure we do not overwrite them.
      load_rom_settings(e->game_name, &ld_sett, NULL);
      save_rom_settings(e->game_name, &ld_sett, &lh_sett);
      spop.alert_msg = msgs[lang_id][MSG_REMEMB_CFG_OK];
    }
    else if (spop.selector == GBALdSetRTC) {
      void accept_rtc() {
        spop.p.norld.l.rtcval = date2timestamp(&spop.rtcpop.val);
      }
      if (uses_rtc) {
        timestamp2date(spop.p.norld.l.rtcval, &spop.rtcpop.val);
        spop.rtcpop.menu_clock=false;
    spop.rtcpop.callback = accept_rtc;
      }
    }
  }
}
#endif

static void keypress_popup_filemgr(unsigned newkeys) {
  if (newkeys & KEY_BUTTUP)
    spop.selector = MAX(0, spop.selector - 1);
  if (newkeys & KEY_BUTTDOWN)
    spop.selector = MIN(FiMgrCNT - 1, spop.selector + 1);

  if (newkeys & KEY_BUTTA) {
    t_centry *e = sdr_state->filefilter[smenu.browser.selector];
    switch (spop.selector) {
    case FiMgrDelete:
      {
        void remove_file_action(bool confirm) {
          char tmpfn[MAX_FN_LEN];
          npf_snprintf(tmpfn, sizeof(tmpfn), "%s%s", smenu.browser.cpath, sdr_state->filefilter[smenu.browser.selector]->fname);

          if (confirm) {
            if (FR_OK != f_unlink(tmpfn))
              spop.alert_msg = msgs[lang_id][MSG_ERR_DELFILE];
            else
              spop.alert_msg = msgs[lang_id][MSG_OK_DELFILE];

            browser_reload();   // Force reload so the file disappears!
          }
        }
        spop.qpop.message = msgs[lang_id][MSG_Q0_DELFILE];
        spop.qpop.default_button = msgs[lang_id][MSG_Q_NO];
        spop.qpop.confirm_button = msgs[lang_id][MSG_Q_YES];
        spop.qpop.option = 0;
        spop.qpop.callback = remove_file_action;
        spop.qpop.clear_popup_ok = true;
      }
      break;
    case FiMgrHide:
      {
        char tmpfn[MAX_FN_LEN];
        npf_snprintf(tmpfn, sizeof(tmpfn), "%s%s", smenu.browser.cpath, sdr_state->filefilter[smenu.browser.selector]->fname);

        if (FR_OK == f_chmod(tmpfn, e->attr ^ AM_HID, AM_HID))
          e->attr ^= AM_HID;
        else
          spop.alert_msg = msgs[lang_id][MSG_ERR_GENERIC];
      }
      spop.pop_num = POPUP_NONE;
      break;

    #ifdef SUPPORT_NORGAMES
    case FiMgrWriteNOR:
      if (e->filesize > MAX_GBA_ROM_SIZE)
        spop.alert_msg = msgs[lang_id][MSG_ERR_TOOBIG];
      else {
        char path[MAX_FN_LEN];
        npf_snprintf(path, sizeof(path), "%s%s", smenu.browser.cpath, e->fname);

        // Load default loading settings if any.
        t_rom_load_settings ld_sett = {
          .patch_policy = patcher_default,
          .use_igm = ingamemenu_default,
          .use_rtc = rtcpatch_default,
          .use_dsaving = autosave_prefer_ds
        };
        load_rom_settings(path, &ld_sett, NULL);

        if (!prepare_gba_info(&spop.p.norwr.i, &ld_sett, path, e->filesize, false))
          spop.alert_msg = msgs[lang_id][MSG_ERR_READ];
        else {
          spop.pop_num = POPUP_GBA_NORWRITE;
          spop.submenu = GbaLoadPopInfo;
          spop.selector = 0;
        }
      }
      break;
    #endif
    };
  }
}

static void show_game_selection_feedback(void) {
  progress_action=ProgressGame;
  /* Header/patch reads have no step count; an empty bar beats a stuck 0%. */
  loadrom_progress(0,0);
}

static void keypress_menu_recent(unsigned newkeys) {
  if (smenu.recent.maxentries) {
    if(browser_view) {
      int previous=smenu.recent.selector;
      /* DE/OMEGA carousel parity: Up/Down jump ten entries. */
      int carousel_jump=browser_view?10:1;
      if(newkeys&KEY_BUTTUP)
        smenu.recent.selector=browser_carousel_step(smenu.recent.selector,
            smenu.recent.maxentries,-carousel_jump,carousel_wrap);
      if(newkeys&KEY_BUTTDOWN)
        smenu.recent.selector=browser_carousel_step(smenu.recent.selector,
            smenu.recent.maxentries,carousel_jump,carousel_wrap);
      if(newkeys&KEY_BUTTLEFT)
        smenu.recent.selector=browser_carousel_step(smenu.recent.selector,
            smenu.recent.maxentries,-1,carousel_wrap);
      if(newkeys&KEY_BUTTRIGHT)
        smenu.recent.selector=browser_carousel_step(smenu.recent.selector,
            smenu.recent.maxentries,1,carousel_wrap);
      if(previous!=smenu.recent.selector &&
          (newkeys&(KEY_BUTTUP|KEY_BUTTDOWN|KEY_BUTTLEFT|KEY_BUTTRIGHT))) {
        int direction=(newkeys&(KEY_BUTTDOWN|KEY_BUTTRIGHT))?1:-1;
        browser_motion_offset=browser_motion_retarget(&browser_motion,browser_motion_offset,direction);
      }
    } else {
      if (newkeys & KEY_BUTTUP)
        smenu.recent.selector = MAX(0, smenu.recent.selector - 1);
      else if (newkeys & KEY_BUTTDOWN)
        smenu.recent.selector = MIN(smenu.recent.maxentries - 1, smenu.recent.selector + 1);
      if (newkeys & KEY_BUTTLEFT) {
        smenu.recent.selector = MAX(0, smenu.recent.selector - RECENT_ROWS);
        smenu.recent.seloff   = MAX(0, smenu.recent.seloff - RECENT_ROWS);
      }
      else if (newkeys & KEY_BUTTRIGHT) {
        smenu.recent.selector = MIN(smenu.recent.maxentries - 1, smenu.recent.selector + RECENT_ROWS);
        smenu.recent.seloff   = MIN(smenu.recent.maxentries - 1, smenu.recent.seloff   + RECENT_ROWS);
      }
    }
    if (newkeys & KEY_BUTTA) {
      show_game_selection_feedback();
      t_rentry *e = &sdr_state->rentries[smenu.recent.selector];
      #ifdef SUPPORT_NORGAMES
      if (e->flags & FLAG_RECENT_NOR) {
        // Try to find the ROM in the current flash metadata.
        for (unsigned i = 0; i < sdr_state->nordata.gamecnt; i++) {
          const t_flash_game_entry *fe = &sdr_state->nordata.games[i];
          if (!strcmp(e->fpath, fe->game_name)) {
            browser_open_nor(fe);
            return;
          }
        }
        spop.alert_msg = msgs[lang_id][MSG_ERR_GENERIC];
      }
      else
      #endif
      {
        // stat() the file since we need the size, and validate that it exists!
        FILINFO info;
        FRESULT res = f_stat(e->fpath, &info);
        if (res == FR_OK)
          browser_open(e->fpath, info.fsize);
        else
          spop.alert_msg = msgs[lang_id][MSG_ERR_READ];
      }
    }
#ifdef DSSMM_FAVOURITES
    else if (newkeys & KEY_SELECT_DOUBLE) {
      // DE gesture: double SELECT toggles the selected entry's favourite.
      if (smenu.recent.selector < smenu.recent.maxentries)
        favourite_toggle_path(sdr_state->rentries[smenu.recent.selector].fpath);
    }
#endif
    else if (newkeys & KEY_START_LONG) {
      void recent_del_cb(bool confirm) {
        if (confirm)
          delete_recent_flush(smenu.recent.selector);
      }
      spop.qpop.message = msgs[lang_id][MSG_Q4_DELREC];
      spop.qpop.default_button = msgs[lang_id][MSG_Q_NO];
      spop.qpop.confirm_button = msgs[lang_id][MSG_Q_YES];
      spop.qpop.option = 0;
      spop.qpop.callback = recent_del_cb;
      spop.qpop.clear_popup_ok = false;
    }
  }

  if (smenu.recent.selector < smenu.recent.seloff)
    smenu.recent.seloff = smenu.recent.selector;
  else if (smenu.recent.selector >= smenu.recent.seloff + RECENT_ROWS)
    smenu.recent.seloff = smenu.recent.selector - RECENT_ROWS + 1;
}

static void keypress_menu_browse(unsigned newkeys) {
  int old_selector = smenu.browser.selector;
  if (menu_theme<THEME_DSSMM_LIGHT && (newkeys & KEY_BUTTSTA)) {
    artwork_mode = (artwork_mode + 1) % 3;
    browser_invalidate_artwork();
  }
  if (smenu.browser.dispentries) {
    // Move menu up and down
    /* DE/OMEGA carousel parity: Up/Down jump ten entries, Left/Right one. */
    /* Folder listings stay a list even in carousel view. */
    int browser_jump = (browser_view && !browser_folders_only()) ? 10 : 1;
    if (newkeys & KEY_BUTTUP)
      smenu.browser.selector=browser_carousel_step(smenu.browser.selector,smenu.browser.dispentries,-browser_jump,browser_view && wrap_enabled_for(smenu.browser.cpath));
    if (newkeys & KEY_BUTTDOWN)
      smenu.browser.selector=browser_carousel_step(smenu.browser.selector,smenu.browser.dispentries,browser_jump,browser_view && wrap_enabled_for(smenu.browser.cpath));
    if (newkeys & KEY_BUTTLEFT) {
      int step = browser_view ? 1 : BROWSER_ROWS;
      smenu.browser.selector=browser_view?browser_carousel_step(smenu.browser.selector,smenu.browser.dispentries,-1,wrap_enabled_for(smenu.browser.cpath)):MAX(0,smenu.browser.selector-step);
      smenu.browser.seloff   = MAX(0, smenu.browser.seloff - step);
    }
    if (newkeys & KEY_BUTTRIGHT) {
      int step = browser_view ? 1 : BROWSER_ROWS;
      smenu.browser.selector=browser_view?browser_carousel_step(smenu.browser.selector,smenu.browser.dispentries,1,wrap_enabled_for(smenu.browser.cpath)):MIN(smenu.browser.dispentries-1,smenu.browser.selector+step);
      smenu.browser.seloff   = MIN(smenu.browser.dispentries - 1, smenu.browser.seloff   + step);
    }
    // Move into a new dir and/or open a file
    if (newkeys & KEY_BUTTA) {
      t_centry *e = sdr_state->filefilter[smenu.browser.selector];
      if (e->isdir) {
        if(strlen(smenu.browser.cpath) + strlen(e->fname) + 2 < MAX_FN_LEN)
        {
        strcat(smenu.browser.cpath, e->fname);
        strcat(smenu.browser.cpath, "/");
        // Push selector history and reset it in the new dir
        memmove(&smenu.browser.selhist[1], &smenu.browser.selhist[0],
                sizeof(smenu.browser.selhist) - sizeof(smenu.browser.selhist[0]));
        smenu.browser.selhist[0] = smenu.browser.selector;
        smenu.browser.selector = 0;
        browser_reload();
        }
      } else {
        show_game_selection_feedback();
        char path[MAX_FN_LEN];
        npf_snprintf(path, sizeof(path), "%s%s", smenu.browser.cpath, e->fname);
        browser_open(path, e->filesize);
      }
    }
    else if (newkeys & KEY_START_LONG) {
      // Shows a file management menu.
      spop.pop_num = POPUP_FILE_MGR;
      spop.anim = 0;
      spop.selector = 0;
    }
#ifdef DSSMM_FAVOURITES
    else if (newkeys & KEY_SELECT_DOUBLE) {
      // DE gesture: double SELECT toggles the selected file's favourite.
      t_centry *e = sdr_state->filefilter[smenu.browser.selector];
      if (e && !(e->attr & AM_DIR)) {
        char path[MAX_FN_LEN];
        npf_snprintf(path, sizeof(path), "%s%s", smenu.browser.cpath, e->fname);
        favourite_toggle_path(path);
      }
    }
#endif
  }
  if (newkeys & KEY_BUTTB) {
    // Try to go up in the dir structure
    if (movedir_up()) {
      smenu.browser.selector = smenu.browser.selhist[0];
      memmove(&smenu.browser.selhist[0], &smenu.browser.selhist[1],
              sizeof(smenu.browser.selhist) - sizeof(smenu.browser.selhist[0]));
      browser_reload();
    }
  }

  // Selector was updated, figure out how we update the menu params so it
  // can be rendered properly.
  if (smenu.browser.selector < smenu.browser.seloff)
    smenu.browser.seloff = smenu.browser.selector;
  else if (smenu.browser.selector >= smenu.browser.seloff + BROWSER_ROWS)
    smenu.browser.seloff = smenu.browser.selector - BROWSER_ROWS + 1;

  if (browser_view && smenu.browser.selector != old_selector &&
      (newkeys & (KEY_BUTTUP | KEY_BUTTDOWN | KEY_BUTTLEFT | KEY_BUTTRIGHT))) {
    int direction=(newkeys&(KEY_BUTTDOWN|KEY_BUTTRIGHT))?1:-1;
    browser_motion_offset=browser_motion_retarget(&browser_motion,browser_motion_offset,direction);
    artwork_cached = false;
  carousel_hot_valid = false;
  }
}

#ifdef SUPPORT_NORGAMES
static void keypress_menu_norbrowse(unsigned newkeys) {
  int old_selector=smenu.fbrowser.selector;
  if (smenu.fbrowser.maxentries) {
    /* DE/OMEGA carousel parity: Up/Down jump ten entries, Left/Right one. */
    int nor_jump = browser_view ? 10 : 1;
    if (newkeys & KEY_BUTTUP)
      smenu.fbrowser.selector = browser_carousel_step(smenu.fbrowser.selector,smenu.fbrowser.maxentries,-nor_jump,browser_view && wrap_enabled_for(NULL));
    if (newkeys & KEY_BUTTDOWN)
      smenu.fbrowser.selector = browser_carousel_step(smenu.fbrowser.selector,smenu.fbrowser.maxentries,nor_jump,browser_view && wrap_enabled_for(NULL));
    if (newkeys & KEY_BUTTLEFT) {
      smenu.fbrowser.selector = browser_view?browser_carousel_step(smenu.fbrowser.selector,smenu.fbrowser.maxentries,-1,wrap_enabled_for(NULL)):MAX(0,smenu.fbrowser.selector-NORGAMES_ROWS);
      smenu.fbrowser.seloff   = MAX(0, smenu.fbrowser.seloff - NORGAMES_ROWS);
    }
    if (newkeys & KEY_BUTTRIGHT) {
      smenu.fbrowser.selector = browser_view?browser_carousel_step(smenu.fbrowser.selector,smenu.fbrowser.maxentries,1,wrap_enabled_for(NULL)):MIN(smenu.fbrowser.maxentries-1,smenu.fbrowser.selector+NORGAMES_ROWS);
      smenu.fbrowser.seloff   = MIN(smenu.fbrowser.maxentries - 1, smenu.fbrowser.seloff   + NORGAMES_ROWS);
    }

    if (newkeys & KEY_BUTTA)
      browser_open_nor(&sdr_state->nordata.games[smenu.fbrowser.selector]);
    else if (newkeys & KEY_START_LONG) {
      // Prompt NOR entry deletion.
      void remove_nor_action(bool confirm) {
        if (!confirm)
          return;

        // Remove game entry, just memmove the other games on top.
        sdr_state->nordata.gamecnt--;
        memmove32(&sdr_state->nordata.games[smenu.fbrowser.selector],
                  &sdr_state->nordata.games[smenu.fbrowser.selector + 1],
                  (sdr_state->nordata.gamecnt - smenu.fbrowser.selector) * sizeof(t_flash_game_entry));

        // Go ahead and write a new metadata entry;
        if (!flashmgr_store(ROM_FLASHMETA_ADDR, FLASH_METADATA_SIZE, (t_reg_entry*)&sdr_state->nordata))
          spop.alert_msg = msgs[lang_id][MSG_ERR_NORUPD];
        flashbrowser_reload();   // Force list reload, free block calculation, etc.
      }
      spop.qpop.message = msgs[lang_id][MSG_Q5_DELNORG];
      spop.qpop.default_button = msgs[lang_id][MSG_Q_NO];
      spop.qpop.confirm_button = msgs[lang_id][MSG_Q_YES];
      spop.qpop.option = 0;
      spop.qpop.callback = remove_nor_action;
      spop.qpop.clear_popup_ok = true;
    }

    if (smenu.fbrowser.selector < smenu.fbrowser.seloff)
      smenu.fbrowser.seloff = smenu.fbrowser.selector;
    else if (smenu.fbrowser.selector >= smenu.fbrowser.seloff + NORGAMES_ROWS)
      smenu.fbrowser.seloff = smenu.fbrowser.selector - NORGAMES_ROWS + 1;
  }
  if(browser_view && old_selector!=smenu.fbrowser.selector &&
      (newkeys&(KEY_BUTTUP|KEY_BUTTDOWN|KEY_BUTTLEFT|KEY_BUTTRIGHT))) {
    int direction=(newkeys&(KEY_BUTTDOWN|KEY_BUTTRIGHT))?1:-1;
    browser_motion_offset=browser_motion_retarget(&browser_motion,browser_motion_offset,direction);
    artwork_cached=false;carousel_hot_valid=false;
  }

}
#endif

static void keypress_menu_settings(unsigned newkeys) {
  unsigned previous=smenu.set.selector;
  int from=set_motion_y();
  settings_move(newkeys);
  if(smenu.set.selector!=previous) {
    set_motion.from_y=from;
    set_motion.start=frame_count;
    set_motion.active=true;
  }
  if (newkeys & KEY_BUTTLEFT) {
    if (smenu.set.selector == SettHotkey)
      hotkey_combo = (hotkey_combo + hotkey_listcnt - 1) % hotkey_listcnt;
    else if (smenu.set.selector == SettSaveBkp)
      backup_sram_default = backup_sram_default ? backup_sram_default - 1 : 0;
    else if (smenu.set.selector == DefsPatchEng)
      patcher_default = (patcher_default + PatchTotalCNT - 1) % PatchTotalCNT;
    else if (smenu.set.selector == DefsRTCSpeed)
      rtcspeed_default = (rtcspeed_default + RTC_SPEED_CNT - 1) % RTC_SPEED_CNT;
  }
  if (newkeys & KEY_BUTTRIGHT) {
    if (smenu.set.selector == SettHotkey)
      hotkey_combo = (hotkey_combo + 1) % hotkey_listcnt;
    else if (smenu.set.selector == SettSaveBkp)
      backup_sram_default = MIN(MAX_BACKUP_CNT, backup_sram_default + 1);
    else if (smenu.set.selector == DefsPatchEng)
      patcher_default = (patcher_default + 1) % PatchTotalCNT;
    else if (smenu.set.selector == DefsRTCSpeed)
      rtcspeed_default = (rtcspeed_default + 1) % RTC_SPEED_CNT;
  }
  if (newkeys & (KEY_BUTTLEFT | KEY_BUTTRIGHT)) {
    if (smenu.set.selector == SettBootType)
      boot_bios_splash ^= 1;
    else if (smenu.set.selector == SettCheatEn)
      enable_cheats ^= 1;
    else if (smenu.set.selector == DefsGamMenu)
      ingamemenu_default ^= 1;
    else if (smenu.set.selector == DefsRTCEnb)
      rtcpatch_default ^= 1;
    else if (smenu.set.selector == DefsLoadPol)
      autoload_default ^= 1;
    else if (smenu.set.selector == DefsSavePol)
      autosave_default ^= 1;
    else if (smenu.set.selector == DefsPrefDS)
      autosave_prefer_ds ^= 1;
    else if (smenu.set.selector == SettFastSD)
      use_slowld ^= 1;
    else if (smenu.set.selector == SettFastEWRAM)
      use_fastew = fastew ? (use_fastew ^ 1) : 0;
    #ifdef SUPPORT_NORGAMES
    else if (smenu.set.selector == SettVerifyNOR)
      use_verify_nor ^= 1;
    #endif
  }

  if (newkeys & KEY_BUTTA && smenu.set.selector == DefsRTCVal) {
    void accept_rtc() {
      rtcvalue_default = date2timestamp(&spop.rtcpop.val);
    }
    timestamp2date(rtcvalue_default, &spop.rtcpop.val);
    spop.rtcpop.menu_clock=false;
    spop.rtcpop.callback = accept_rtc;
  }

}

/* Keep saved palette IDs stable while presenting Dark immediately after Default. */
static uint8_t step_color_choice(uint8_t current, int direction, uint8_t count) {
  static const uint8_t order[] = {0, 5, 1, 2, 3, 4, 6};
  unsigned position = 0;
  while (position < count && order[position] != current) ++position;
  if (position == count) position = 0;
  position = (position + (direction < 0 ? count - 1 : 1)) % count;
  return order[position];
}

static void accept_menu_clock(void) {
  menu_clock_seed=(unsigned)spop.rtcpop.val.hour*3600+(unsigned)spop.rtcpop.val.min*60;
  launcher_clock_set(menu_clock_seed);launcher_invalidate();
  settings_save_request();
}
static void open_menu_clock(void) {
  uint32_t seconds=launcher_clock_get();if(seconds==UINT32_MAX)seconds=12*3600;
  spop.rtcpop.val=(t_dec_date){.year=0,.month=1,.day=1,.hour=seconds/3600,.min=seconds/60%60};
  spop.rtcpop.selector=3;spop.rtcpop.menu_clock=true;spop.rtcpop.callback=accept_menu_clock;
}

static void keypress_menu_uisettings(unsigned newkeys) {
  /* DE parity: A on a value row applies the same change as Right. The rows
     with a dedicated A action still handle it below. */
  if (newkeys & KEY_BUTTA)
    newkeys |= KEY_BUTTRIGHT;
  int previous=smenu.uiset.selector,previous_off=smenu.uiset.seloff;
  int from=interface_motion_y();
  unsigned previous_font=menu_font;
  { unsigned pos=ui_option_position(smenu.uiset.selector), count=ui_option_count();
    if(pos>=count){pos=0;smenu.uiset.selector=ui_option_at(0);}
    if (newkeys & KEY_BUTTUP)
      smenu.uiset.selector = ui_option_at(pos?pos-1:0);
    if (newkeys & KEY_BUTTDOWN)
      smenu.uiset.selector = ui_option_at(MIN(count-1,pos+1)); }
  if (newkeys & KEY_BUTTLEFT) {
    if (smenu.uiset.selector == UiSetTheme)
      menu_theme = (menu_theme + THEME_COUNT - 1) % THEME_COUNT;
    else if (smenu.uiset.selector == UiSetArtwork)
      artwork_mode = (artwork_mode + 2) % 3;
    else if (smenu.uiset.selector == UiSetView) {
      browser_view = (browser_view + 2) % 3;
      browser_motion_offset = 0;
      browser_invalidate_artwork();
    }

    else if (smenu.uiset.selector == UiSetTopBar)
      menu_topbar = step_color_choice(menu_topbar, -1, TOPBAR_COUNT);
    else if (smenu.uiset.selector == UiSetAccent)
      menu_accent = step_color_choice(menu_accent, -1, ACCENT_COUNT);
    else if (smenu.uiset.selector == UiSetASpd)
      anim_speed = (anim_speed + animspd_cnt - 1) % animspd_cnt;
    else if (smenu.uiset.selector == UiSetWrap)
      wrap_list_mode = (wrap_list_mode + 2) % 3, carousel_wrap = wrap_list_mode != 0, browser_invalidate_artwork();
    else if (smenu.uiset.selector == UiSetArtPos)
      art_position = (art_position + 2) % 3;
    else if (smenu.uiset.selector == UiSetListFolders)
      list_folders ^= 1;
    else if (smenu.uiset.selector == UiSetSideSize)
      side_size ^= 1;
    else if (smenu.uiset.selector == UiSetArtBorder)
      art_border_mode = (art_border_mode + 4) % 5;
    else if (smenu.uiset.selector == UiSetRounded)
      art_rounded_corners = (art_rounded_corners + 3) % 4;
    else if (smenu.uiset.selector == UiSetBootTo)
      menu_boot_to = (menu_boot_to + 5) % 6;
    else if (smenu.uiset.selector == UiSetAnimations)
      menu_animations ^= 1;
    else if (smenu.uiset.selector == UiSetStartScreen)
      start_screen_enabled ^= 1;
    else if (smenu.uiset.selector == UiSetVertSide)
      vertical_side_align = (vertical_side_align + 3) % 4;
    else if (smenu.uiset.selector == UiSetHorizSide)
      horizontal_side_align = (horizontal_side_align + 3) % 4;
    else if (smenu.uiset.selector == UiSetSounds)
    { menu_sounds ^= 1; if(!menu_sounds) menu_sfx_stop(); }
    else if (smenu.uiset.selector == UiSetLoadStyle)
      use_slowld ^= 1;
    else if (smenu.uiset.selector == UiSetBootMode)
      menu_boot_mode = (menu_boot_mode + 2) % 3;
    else if (smenu.uiset.selector == UiSetQuickStart)
      quick_start_hotkey = (quick_start_hotkey + 10) % 11;
    else if (smenu.uiset.selector == UiSetLastLaunch)
      last_launch_mode ^= 1;

    else if (smenu.uiset.selector == UiSetClock)
      menu_clock_24 ^= 1;
    else if (smenu.uiset.selector == UiSetClean)
      clean_list ^= 1;
    else if (smenu.uiset.selector == UiSetHid)
      hide_hidden ^= 1;
    else if (smenu.uiset.selector == UiSetRect)
      recent_menu ^= 1;
    else if (smenu.uiset.selector == UiSetLang)
      lang_id = (lang_id + LANG_COUNT - 1) % LANG_COUNT;
  }
  if (newkeys & KEY_BUTTRIGHT) {
    if (smenu.uiset.selector == UiSetTheme)
      menu_theme = (menu_theme + 1) % THEME_COUNT;
    else if (smenu.uiset.selector == UiSetArtwork)
      artwork_mode = (artwork_mode + 1) % 3;
    else if (smenu.uiset.selector == UiSetView) {
      browser_view = (browser_view + 1) % 3;
      browser_motion_offset = 0;
      browser_invalidate_artwork();
    }

    else if (smenu.uiset.selector == UiSetTopBar)
      menu_topbar = step_color_choice(menu_topbar, 1, TOPBAR_COUNT);
    else if (smenu.uiset.selector == UiSetAccent)
      menu_accent = step_color_choice(menu_accent, 1, ACCENT_COUNT);
    else if (smenu.uiset.selector == UiSetASpd)
      anim_speed = (anim_speed + 1) % animspd_cnt;
    else if (smenu.uiset.selector == UiSetWrap)
      wrap_list_mode = (wrap_list_mode + 1) % 3, carousel_wrap = wrap_list_mode != 0, browser_invalidate_artwork();
    else if (smenu.uiset.selector == UiSetArtPos)
      art_position = (art_position + 1) % 3;
    else if (smenu.uiset.selector == UiSetListFolders)
      list_folders ^= 1;
    else if (smenu.uiset.selector == UiSetSideSize)
      side_size ^= 1;
    else if (smenu.uiset.selector == UiSetArtBorder)
      art_border_mode = (art_border_mode + 1) % 5;
    else if (smenu.uiset.selector == UiSetRounded)
      art_rounded_corners = (art_rounded_corners + 1) % 4;
    else if (smenu.uiset.selector == UiSetBootTo)
      menu_boot_to = (menu_boot_to + 1) % 6;
    else if (smenu.uiset.selector == UiSetAnimations)
      menu_animations ^= 1;
    else if (smenu.uiset.selector == UiSetStartScreen)
      start_screen_enabled ^= 1;
    else if (smenu.uiset.selector == UiSetVertSide)
      vertical_side_align = (vertical_side_align + 1) % 4;
    else if (smenu.uiset.selector == UiSetHorizSide)
      horizontal_side_align = (horizontal_side_align + 1) % 4;
    else if (smenu.uiset.selector == UiSetSounds)
    { menu_sounds ^= 1; if(!menu_sounds) menu_sfx_stop(); }
    else if (smenu.uiset.selector == UiSetLoadStyle)
      use_slowld ^= 1;
    else if (smenu.uiset.selector == UiSetBootMode)
      menu_boot_mode = (menu_boot_mode + 1) % 3;
    else if (smenu.uiset.selector == UiSetQuickStart)
      quick_start_hotkey = (quick_start_hotkey + 1) % 11;
    else if (smenu.uiset.selector == UiSetLastLaunch)
      last_launch_mode ^= 1;

    else if (smenu.uiset.selector == UiSetClock)
      menu_clock_24 ^= 1;
    else if (smenu.uiset.selector == UiSetClean)
      clean_list ^= 1;
    else if (smenu.uiset.selector == UiSetHid)
      hide_hidden ^= 1;
    else if (smenu.uiset.selector == UiSetRect)
      recent_menu ^= 1;
    else if (smenu.uiset.selector == UiSetLang)
      lang_id = (lang_id + 1) % LANG_COUNT;
  }

  unsigned rows=ui_visible_rows();
  { unsigned pos=ui_option_position(smenu.uiset.selector);
    if ((int)pos < smenu.uiset.seloff)
      smenu.uiset.seloff = (int)pos;
    else if ((int)pos >= smenu.uiset.seloff + (int)rows)
      smenu.uiset.seloff = (int)pos-(int)rows+1; }

  if(menu_theme>=THEME_DSSMM_LIGHT && previous!=smenu.uiset.selector &&
     previous_off==smenu.uiset.seloff && previous_font==menu_font) {
    interface_motion.from_y=from;
    interface_motion.to_y=24+(ui_option_position(smenu.uiset.selector)-smenu.uiset.seloff)*
      (menu_theme>=THEME_DSSMM_LIGHT?14:18);
    interface_motion.start=frame_count;
    interface_motion.active=true;
  } else if(previous_off!=smenu.uiset.seloff || previous_font!=menu_font ||
            menu_theme<THEME_DSSMM_LIGHT)interface_motion.active=false;

  if((newkeys & KEY_BUTTA) && smenu.uiset.selector == UiSetTimeSettings) { open_menu_clock(); return; }
  if((newkeys & KEY_BUTTA) && smenu.uiset.selector == UiSetViewOptions &&
     smenu.menu_tab!=MENUTAB_VIEWOPTS) {
    ui_return_selector=smenu.uiset.selector;
    smenu.menu_tab=MENUTAB_VIEWOPTS;
    smenu.uiset.selector=ui_option_at(0);smenu.uiset.seloff=0;
    interface_motion.active=false;
    return;
  }
  // Apply settings immediately
  reload_theme(menu_theme);

  // This is relatively cheap, we can trigger it here already (no sorting)
  if ((newkeys & (KEY_BUTTLEFT | KEY_BUTTRIGHT)) && smenu.uiset.selector == UiSetHid)
    browser_reload_filter();
}

static void keypress_menu_tools(unsigned newkeys) {
  unsigned previous=smenu.tools.selector;
  int from=tools_motion_y();
  if (newkeys & KEY_BUTTUP)
    smenu.tools.selector = MAX(0, smenu.tools.selector - 1);
  if (newkeys & KEY_BUTTDOWN)
    smenu.tools.selector = MIN(ToolsMAX - 1, smenu.tools.selector + 1);
  if(smenu.tools.selector!=previous) {
    tools_motion.from_y=from;
    tools_motion.start=frame_count;
    tools_motion.active=true;
  }

  if (newkeys & KEY_BUTTA) {
    if (smenu.tools.selector == ToolsSDRAMTest) {
      // Performs a test on the SRAM/SDRAM, ensure they are fine.
      set_supercard_mode(MAPPED_SDRAM, true, false);

      progress_action=ProgressRamTest;
      { int sdres = sdram_test(loadrom_progress_abort);
        spop.alert_msg = sdres < 0 ? msgs[lang_id][MSG_BAD_SDRAM] :
                         sdres > 0 ? msgs[lang_id][MSG_CANCEL] :
                                     msgs[lang_id][MSG_GOOD_RAM]; }

      set_supercard_mode(MAPPED_SDRAM, true, true);
    }
    if (smenu.tools.selector == ToolsSRAMTest) {
      if (sram_test())
        spop.alert_msg = msgs[lang_id][MSG_BAD_SRAM];
      else
        spop.alert_msg = msgs[lang_id][MSG_GOOD_RAM];
    }
    else if (smenu.tools.selector == ToolsBatteryTest) {
      // Go ahead and fill in SRAM with a pattern.
      spop.qpop.message = msgs[lang_id][MSG_Q2_SRAMTST];
      spop.qpop.default_button = msgs[lang_id][MSG_Q_NO];
      spop.qpop.confirm_button = msgs[lang_id][MSG_Q_YES];
      spop.qpop.option = 0;
      spop.qpop.callback = sram_battery_test_callback;
      spop.qpop.clear_popup_ok = true;
    }
    else if (smenu.tools.selector == ToolsSDBench) {
      slowsd = use_slowld;
      progress_action=ProgressSdTest;
      int ret = sdbench_read(loadrom_progress_abort);
      slowsd = true;
      if (ret <= 0)
        spop.alert_msg = msgs[lang_id][MSG_ERR_GENERIC];
      else {
        unsigned speed = 8*1024*1024 / (unsigned)ret;
        npf_snprintf(smenu.info.tstr, sizeof(smenu.info.tstr), msgs[lang_id][MSG_BENCHSPD], speed);
        spop.alert_msg = smenu.info.tstr;
      }
    }
    else if (smenu.tools.selector == ToolsFlashBak) {
      // Backup the flash contents to a file.
      if (dump_flashmem_backup())
        spop.alert_msg = msgs[lang_id][MSG_FLASH_READOK];
      else
        spop.alert_msg = msgs[lang_id][MSG_ERR_GENERIC];

      browser_reload();
    }
    #ifdef SUPPORT_NORGAMES
    else if (smenu.tools.selector == ToolsFlashClr) {
      void flash_clear_callback(bool confirm) {
        if (confirm) {
          // Delete all metadata (data is not really wiped, takes too long)
          if (flashmgr_wipe(ROM_FLASHMETA_ADDR, FLASH_METADATA_SIZE))
            spop.alert_msg = msgs[lang_id][MSG_NOR_CLOK];
          else
            spop.alert_msg = msgs[lang_id][MSG_ERR_NORUPD];

          flashbrowser_reload();     // Ensure we clear the NOR entries from RAM.
        }
      }
      // Prompt the user for clearing the memory.
      spop.qpop.message = msgs[lang_id][MSG_Q6_CLRNOR];
      spop.qpop.default_button = msgs[lang_id][MSG_Q_NO];
      spop.qpop.confirm_button = msgs[lang_id][MSG_Q_YES];
      spop.qpop.option = 0;
      spop.qpop.callback = flash_clear_callback;
      spop.qpop.clear_popup_ok = true;
    }
    #endif
  }
}

static void keypress_menu_info(unsigned newkeys) {
  if(update_unlock_feed(&update_unlock,newkeys&fresh_keys,frame_count)){enable_flashing=true;return;}
  if (newkeys & KEY_BUTTA)
    smenu.info.selector = (smenu.info.selector + 1) % 4;
}



static void launcher_move(unsigned newkeys) {
  unsigned previous=launcher_selected;
  t_start_rect from=launcher_motion_rect();
  if(launcher_selected==1 || launcher_selected==2)launcher_browser_panel=launcher_selected;
  if(newkeys&KEY_BUTTDOWN)launcher_selected=launcher_selected==0?launcher_browser_panel:launcher_selected<=2?3:launcher_selected==3?4:0;
  else if(newkeys&KEY_BUTTUP)launcher_selected=launcher_selected==0?4:launcher_selected==4?3:launcher_selected==3?launcher_browser_panel:0;
  if(newkeys&KEY_BUTTLEFT && launcher_selected==2)launcher_selected=1;
  if(newkeys&KEY_BUTTRIGHT && launcher_selected==1)launcher_selected=2;
  if(launcher_selected==1 || launcher_selected==2)launcher_browser_panel=launcher_selected;
  if(launcher_selected!=previous) {
    launcher_motion.from=from;
    launcher_motion.to=launcher_selection_rect(launcher_selected);
    launcher_motion.start=frame_count;
    launcher_motion.active=true;
  }
}

static void launcher_settings_move(unsigned newkeys) {
  unsigned previous=launcher_category;
  int line_h=menu_theme>=THEME_DSSMM_LIGHT?14:18;
  int from=settings_motion.active?
    settings_motion.from_y+((int)(settings_motion.to_y-settings_motion.from_y)*
      (int)MIN(frame_count-settings_motion.start,8))/8:
    24+(int)previous*line_h;
  if(newkeys&KEY_BUTTUP)launcher_category=launcher_category?launcher_category-1:0;
  if(newkeys&KEY_BUTTDOWN)launcher_category=MIN(LAUNCHER_CATEGORY_COUNT-1,launcher_category+1);
  if(newkeys&KEY_BUTTL)launcher_category=launcher_category?launcher_category-1:LAUNCHER_CATEGORY_COUNT-1;
  if(newkeys&KEY_BUTTR)launcher_category=(launcher_category+1)%LAUNCHER_CATEGORY_COUNT;
  if(launcher_category!=previous) {
    settings_motion.from_y=from;
    settings_motion.to_y=24+launcher_category*line_h;
    settings_motion.start=frame_count;
    settings_motion.active=true;
  }
}

#ifdef DSSMM_HELP_CATEGORY
/* DSSMM_HELP_INPUT_BEGIN */
static void launcher_help_move(unsigned newkeys) {
  unsigned previous=launcher_help_topic,count=launcher_help_topic_total();
  int from=launcher_help_highlight_y();
  if(newkeys&KEY_BUTTUP)launcher_help_topic=launcher_help_topic?launcher_help_topic-1:0;
  if(newkeys&KEY_BUTTDOWN)launcher_help_topic=MIN(count-1,(unsigned)launcher_help_topic+1);
  if(launcher_help_topic!=previous) {
    help_motion.from_y=from;
    help_motion.to_y=launcher_help_line_y(launcher_help_topic);
    help_motion.start=frame_count;
    help_motion.active=true;
  }
}
/* DSSMM_HELP_INPUT_END */
#endif

/* Menu sound effects: DE (ezfomegade) UIAudio samples converted
   byte-exact by tools/convert-de-sfx.py into the raw SFXD ROM-tail
   asset, played through the GBA sound FIFO (DMA1 + timer 0) with
   DE's routing values. Trigger pairing mirrors DE UIAudio:
   startup/move(D-pad)/accept(A)/back(B)/tab(L/R)/menu(START/SELECT).
   The DE launch clip has no SuperFW trigger and is not converted. */
enum {
	MENU_SFX_STARTUP = 0,
	MENU_SFX_MOVE,
	MENU_SFX_ACCEPT,
	MENU_SFX_BACK,
	MENU_SFX_TAB,
	MENU_SFX_MENU,
};
static int menu_sfx_playing;
volatile int menu_sfx_expired;
static uint32_t menu_sfx_clip_samples;
static uint16_t menu_sfx_last_tm1;
/* Whole-clip bounce buffer after the SDRAM state and before the font
   base (see the layout asserts near t_sdram_state), far more than any
   clip's padded length (max 36704 samples today; play() refuses
   >65520). The gap stays
   readable while the SD interface is mapped (like the fonts),
   unlike the assets region at 0x09E00000 under the SD overlay. Playback mirrors DE
   UIAudio exactly: DMA1 FIFO + REPEAT + 4-word count loops the
   clip while Timer1 cascades from Timer0 and expires after the
   clip's padded sample count; the Timer1 IRQ halts DMA/Timer1 at
   expiry (menu_sfx_stop_from_irq), so no chunking, refill, or poll
   timing can loop or replay a clip. Cart-window scan/DMA proved
   inaudible and contending on SuperChis (Builds 1543-1546);
   chunked EWRAM refill (1547-1552) left boundary/refill artifacts. */
/* SFXD asset is UPKR-compressed in flash (17,216 of 49,200 bytes)
   and unpacked once, on first play, after the carousel background
   cache. The bounce buffer above remains the per-clip staging area. */
static bool menu_sfxd_ready;
static bool menu_sfxd_tried;
static void menu_sfx_stop_hw(void)
{
	*(volatile uint32_t *)0x040000C4 = 0; /* DMA1CNT off */
	*(volatile uint16_t *)0x04000102 = 0; /* TM0CNT_H off */
	*(volatile uint16_t *)0x04000106 = 0; /* TM1CNT_H off */
	*(volatile uint32_t *)0x040000BC = 0; /* DMA1SAD */
	*(volatile uint32_t *)0x040000C0 = 0; /* DMA1DAD */
	*(volatile uint16_t *)0x04000082 |= 0x0800; /* SOUNDCNT_H FIFO-A reset (DE parity) */
	*(volatile uint16_t *)0x04000200 &= ~0x0010u; /* IE: Timer1 off (bit 4) */
	*(volatile uint16_t *)0x04000202 = 0x0010u; /* IF: clear Timer1 (bit 4) */
	menu_sfx_expired = 0;
	menu_sfx_playing = 0;
}

void menu_sfx_stop(void)
{
	menu_sfx_stop_hw();
}

/* Timer1 expiry, from IRQ context (DE parity: UIAudio_Timer1IRQ
 * stops the hardware immediately via StopHardware). Register
 * writes only. The previous DMA1+TM1-only stop left TM0 clocking
 * an empty FIFO (held-sample buzz) and could append one stale
 * prefetched burst past the clip end until poll ran. */
void menu_sfx_stop_from_irq(void)
{
	menu_sfx_stop_hw();
	menu_sfx_expired = 1;
}

void menu_sfx_poll(void)
{
	if(!menu_sfx_playing) return;
	/* Toggling Sound effects off mid-clip must silence playback at
	 * once, not just gate future plays (owner-reported on 1547:
	 * disabling sounds left the looping chunk/static running). */
	if(!menu_sounds)
	{
		menu_sfx_stop_hw();
		return;
	}
	/* Expiry normally stops DMA/Timer1 in the IRQ; poll only finishes
	 * the stop (and catches an expiry flag lost to the VBlank
	 * handler's clear-all-IF via the Timer1 counter wrap: the
	 * counter reloads on overflow, so a decreased value since the
	 * last poll means it wrapped). */
	{
		uint16_t tm1 = *(volatile uint16_t *)0x04000104;
		if(tm1 < menu_sfx_last_tm1) menu_sfx_expired = 1;
		menu_sfx_last_tm1 = tm1;
	}
	if(menu_sfx_expired)
		menu_sfx_stop_hw();
}

static void menu_sfx_play(unsigned id)
{
	const uint8_t *base;
	const menu_sfx_entry *e;
	uint32_t padded, words, i;
	volatile uint32_t *dst;
	if(!menu_sounds || id >= MENU_SFX_COUNT) return;
	e = &menu_sfx_table[id];
	menu_sfx_stop_hw();
	/* TM1 expires after a single up-count; refuse clips that cannot
	   be represented (DE caps at 65520 samples). Table is static
	   today (max 36704) — this guards future asset changes. */
	if(((e->length + 15) & ~15u) > 65520) return;
	set_supercard_mode(MAPPED_SDRAM, true, false);
	if(!menu_sfxd_ready && !menu_sfxd_tried)
	{
		/* The unpacker has no output bound; the packed asset is pinned
		   and byte-verified at build/test time to exactly the generated
		   bank size (sum of the padded clip lengths; capacity to the
		   next SDRAM block is 131072). Attempt once: a length mismatch
		   must not re-decode on every keypress. */
		const void *packed = get_vfile_ptr("SFXD");
		uint32_t bank_bytes = 0;
		for(i = 0; i < MENU_SFX_COUNT; i++)
			bank_bytes += (menu_sfx_table[i].length + 3) & ~3u;
		menu_sfxd_tried = true;
		if(packed && upkr_unpack16((uint8_t *)MENU_SFXD_RAM_ADDR,
			(const uint8_t *)packed) == bank_bytes)
			menu_sfxd_ready = true;
	}
	base = menu_sfxd_ready ? (const uint8_t *)MENU_SFXD_RAM_ADDR : NULL;
	if(base)
	{
		const volatile uint32_t *src = (const volatile uint32_t *)(base + e->offset);
		dst = (volatile uint32_t *)MENU_SFX_BOUNCE_ADDR;
		padded = (e->length + 15) & ~15u;
		words = e->length / 4;
		for(i = 0; i < words; i++) dst[i] = src[i];
		if(e->length & 3)
			dst[words] = src[words] & ((1u << ((e->length & 3) * 8)) - 1u);
		for(i = (e->length + 3) / 4; i < padded / 4; i++) dst[i] = 0;
		menu_sfx_clip_samples = padded;
	}
	set_supercard_mode(MAPPED_SDRAM, true, true);
	if(!base) return;
	/* Removed clip (SD/Lite no-startup SFXD variant): stay silent
	   instead of programming DMA for a zero-length bounce. */
	if(!menu_sfx_clip_samples) return;
	/* DE sets routing/master once at init (with bias/master settle
	   delays) and never touches SOUNDCNT_X per play. Only run the
	   off->on sequence when the master bit is actually clear
	   (first play, or after the in-game menu restored sound
	   registers); toggling master on every retrigger pops. */
	if(!(*(volatile uint16_t *)0x04000084 & 0x0080) ||
	   *(volatile uint16_t *)0x04000082 != 0x0B04 ||
	   *(volatile uint16_t *)0x04000080 != 0)
	{
		*(volatile uint16_t *)0x04000084 = 0;      /* SOUNDCNT_X off while reconfiguring */
		*(volatile uint16_t *)0x04000080 = 0;      /* SOUNDCNT_L */
		*(volatile uint16_t *)0x04000082 = 0;      /* SOUNDCNT_H */
		*(volatile uint16_t *)0x04000088 = 0x0200; /* bias (DE parity) */
		*(volatile uint16_t *)0x04000084 = 0x0080; /* master sound on */
		*(volatile uint16_t *)0x04000082 = 0x0B04; /* DE FIFO-A routing/volume */
	}
	*(volatile uint32_t *)0x040000BC = MENU_SFX_BOUNCE_ADDR; /* DMA1SAD */
	*(volatile uint32_t *)0x040000C0 = 0x040000A0; /* DMA1DAD: FIFO A */
	/* DMA1CNT: count 4, enable, FIFO timing, 32-bit, repeat, dst fixed (DE). */
	*(volatile uint32_t *)0x040000C4 = 4 |
		0x80000000u | 0x30000000u | 0x04000000u | 0x02000000u | 0x00400000u;
	*(volatile uint16_t *)0x04000100 = (uint16_t)(65536 - 16777216 / e->rate); /* TM0D */
	*(volatile uint16_t *)0x04000104 = /* TM1D: expire after this clip's samples */
		(uint16_t)(0x10000u - menu_sfx_clip_samples);
	*(volatile uint16_t *)0x04000202 = 0x0010u; /* IF: clear Timer1 (bit 4) */
	menu_sfx_expired = 0;
	menu_sfx_last_tm1 = (uint16_t)(0x10000u - menu_sfx_clip_samples);
	*(volatile uint16_t *)0x04000106 = 0x00C4; /* TM1: enable, count-up (cascade), IRQ */
	*(volatile uint16_t *)0x04000102 = 0x0080; /* TM0 enable, F/1 */
	*(volatile uint16_t *)0x04000200 |= 0x0010u; /* IE: Timer1 expiry capture on (bit 4) */
	menu_sfx_playing = 1;
}

/* DE startup-sound parity: the startup clip when the menu opens. */
void menu_startup_sound(void)
{
	menu_sfx_play(MENU_SFX_STARTUP);
}

void menu_keypress(unsigned newkeys) {
	if(menu_sounds){
		/* DE trigger priority (UIAudio_HandleKeysEx): A > B >
		   START/SELECT > L/R > D-pad move. Non-move clips fire only
		   on fresh key edges: held A/B auto-repeat (96 ms in fast
		   phase) otherwise hard-restarts their 110/77 ms clips
		   mid-waveform every tick. MOVE repeats with D-pad holds. */
		if((newkeys&fresh_keys)&KEY_BUTTA)menu_sfx_play(MENU_SFX_ACCEPT);
		else if((newkeys&fresh_keys)&KEY_BUTTB)menu_sfx_play(MENU_SFX_BACK);
		else if((newkeys&fresh_keys)&(KEY_BUTTSTA|KEY_BUTTSEL))menu_sfx_play(MENU_SFX_MENU);
		else if((newkeys&fresh_keys)&(KEY_BUTTL|KEY_BUTTR))menu_sfx_play(MENU_SFX_TAB);
		else if(newkeys&(KEY_BUTTUP|KEY_BUTTDOWN|KEY_BUTTLEFT|KEY_BUTTRIGHT))menu_sfx_play(MENU_SFX_MOVE);
	}
  /* Finish the pending transaction before actions can remap cartridge memory. */
  if((newkeys&KEY_BUTTA) && settings_save_pending() &&
      (spop.pop_num || (!launcher_page &&
       (smenu.menu_tab==MENUTAB_ROMBROWSE || smenu.menu_tab==MENUTAB_RECENT)))) {
    if(!settings_save_flush()){spop.alert_msg=msgs[lang_id][MSG_ERR_SETSAVE];return;}
  }

  if (restart_required) return;
  if(smenu.menu_tab!=MENUTAB_INFO || launcher_page || spop.pop_num || spop.alert_msg || spop.qpop.message || spop.rtcpop.callback || (newkeys&(KEY_BUTTB|KEY_BUTTSEL|KEY_BUTTSTA|KEY_BUTTL|KEY_BUTTR)))update_unlock.position=0;
  /* Actions/tools may reuse cartridge RAM; never reuse the preview afterward. */
  if (newkeys & (KEY_BUTTA | KEY_BUTTSEL | KEY_BUTTL | KEY_BUTTR))
    browser_invalidate_artwork();
  if (spop.alert_msg) {
    // Modal message pop up!
    if (newkeys & (KEY_BUTTA | KEY_BUTTB))
      spop.alert_msg = NULL;
  }
  else if (spop.qpop.message) {
    // Modal confirm/question dialog
    if (newkeys & (KEY_BUTTUP | KEY_BUTTDOWN))
      spop.qpop.option ^= 1;
    else if (newkeys & KEY_BUTTB)
      spop.qpop.message = NULL;   // Exit the modal dialog.
    else if (newkeys & KEY_BUTTA) {
      if (spop.qpop.callback) {
        if (spop.qpop.option && spop.qpop.clear_popup_ok)
          spop.pop_num = POPUP_NONE;
        spop.qpop.callback(spop.qpop.option);
      }
      spop.qpop.message = NULL;   // Exit the modal dialog.
    }
  }
  else if (spop.rtcpop.callback) {
    if (newkeys & KEY_BUTTLEFT)
      spop.rtcpop.selector = MAX(spop.rtcpop.menu_clock?3:0, spop.rtcpop.selector - 1);
    if (newkeys & KEY_BUTTRIGHT)
      spop.rtcpop.selector = MIN(4, spop.rtcpop.selector + 1);

    if (newkeys & KEY_BUTTUP)
      ((uint8_t*)&spop.rtcpop.val)[spop.rtcpop.selector]++;
    if (newkeys & KEY_BUTTDOWN)
      ((uint8_t*)&spop.rtcpop.val)[spop.rtcpop.selector]--;

    if (newkeys & (KEY_BUTTUP|KEY_BUTTDOWN))
      fixdate(&spop.rtcpop.val);

    if (newkeys & KEY_BUTTB) {
      spop.rtcpop.selector = 0;
      spop.rtcpop.callback = NULL;
    }
    else if (newkeys & KEY_BUTTA) {
      spop.rtcpop.selector = 0;
      spop.rtcpop.callback();
      spop.rtcpop.callback = NULL;
    }
  }
  else if (spop.pop_num) {
    const int subcnt = popup_windows[spop.pop_num - 1].max_submenu;
    if (newkeys & KEY_BUTTL)
      spop.submenu = (spop.submenu + subcnt - 1) % subcnt;
    if (newkeys & KEY_BUTTR)
      spop.submenu = (spop.submenu + 1) % subcnt;

    // Close pop-up on B button
    if (newkeys & KEY_BUTTB)
      spop.pop_num = 0;
    else {
      const t_mkeyupd_fn keyfns[] = {
        NULL,
        keypress_popup_loadgba,
        keypress_popup_savefile,
        keypress_popup_flash,
        keypress_popup_filemgr,
        #ifdef SUPPORT_NORGAMES
        keypress_popup_norwrite,
        keypress_popup_norload,
        #endif
      };
      keyfns[spop.pop_num](newkeys);
    }
  } else {
    /* Queue a snapshot on exit; filesystem steps run between menu frames. */
    bool settings_tab=!launcher_page && (smenu.menu_tab==MENUTAB_SETTINGS || smenu.menu_tab==MENUTAB_UILANG || smenu.menu_tab==MENUTAB_VIEWOPTS);
    if(settings_tab && (newkeys&(KEY_BUTTB|KEY_BUTTSTA|KEY_BUTTL|KEY_BUTTR))) {
      settings_save_request();
      if((newkeys&KEY_BUTTB) && smenu.menu_tab==MENUTAB_VIEWOPTS){
        smenu.menu_tab=MENUTAB_UILANG;smenu.uiset.selector=ui_return_selector;
        {unsigned pos=ui_option_position(ui_return_selector);if((int)pos<smenu.uiset.seloff)smenu.uiset.seloff=pos;}
        return;}
      if(menu_theme<THEME_DSSMM_LIGHT && (newkeys&KEY_BUTTB)){smenu.menu_tab=MENUTAB_ROMBROWSE;return;}
    }
    if(menu_theme>=THEME_DSSMM_LIGHT) {
      if(newkeys)launcher_invalidate();
      if((newkeys&KEY_BUTTSTA) && launcher_page!=1 && start_screen_enabled) {launcher_page=1;browser_invalidate_artwork();return;}
      if((newkeys&KEY_BUTTSTA) && launcher_page==1)newkeys=(newkeys&~KEY_BUTTSTA)|KEY_BUTTA;
      if(launcher_page==1) {
        launcher_move(newkeys);
        if(newkeys&KEY_BUTTA) {
          browser_invalidate_artwork();
          if(launcher_selected==0) {
            if(smenu.recent.maxentries){smenu.recent.selector=smenu.recent.seloff=0;keypress_menu_recent(KEY_BUTTA);}
          } else if(launcher_selected==1){launcher_page=0;smenu.menu_tab=MENUTAB_ROMBROWSE;}
          else if(launcher_selected==2){launcher_page=0;
#ifdef SUPPORT_NORGAMES
            smenu.menu_tab=MENUTAB_NORBROWSE;
#else
            smenu.menu_tab=MENUTAB_RECENT;
#endif
          } else if(launcher_selected==3)launcher_page=2;
          else open_menu_clock();
        }
        return;
      }
      if(launcher_page==2) {
        launcher_settings_move(newkeys);
        if(newkeys&KEY_BUTTB)launcher_page=1;
        if(newkeys&KEY_BUTTA) {
          static const uint8_t tabs[]={MENUTAB_UILANG,MENUTAB_SETTINGS,MENUTAB_SETTINGS,MENUTAB_TOOLS,MENUTAB_INFO};
#ifdef DSSMM_HELP_CATEGORY
          if(launcher_category==5){launcher_page=3;return;}
#endif
          launcher_page=0;smenu.menu_tab=tabs[launcher_category];
          if(launcher_category==1 || launcher_category==2) {
            launcher_settings_group=launcher_category;smenu.set.selector=settings_option_at(0);
          }
        }
        return;
      }
#ifdef DSSMM_HELP_CATEGORY
      if(launcher_page==3) {
        launcher_help_move(newkeys);
        if(newkeys&KEY_BUTTB)launcher_page=2;
        if(newkeys&KEY_BUTTA)launcher_page=4;
        return;
      }
      if(launcher_page==4) {
        if(newkeys&KEY_BUTTB)launcher_page=3;
        return;
      }
#endif
#ifdef SUPPORT_NORGAMES
      if((newkeys&KEY_BUTTB) && smenu.menu_tab==MENUTAB_NORBROWSE){launcher_page=1;launcher_selected=launcher_browser_panel=2;return;}
#endif
      if((newkeys&KEY_BUTTB) && smenu.menu_tab==MENUTAB_RECENT){launcher_page=1;launcher_selected=0;return;}
      if((newkeys&KEY_BUTTB) && smenu.menu_tab==MENUTAB_ROMBROWSE && !strcmp(smenu.browser.cpath,"/")){launcher_page=1;launcher_selected=launcher_browser_panel=1;return;}
      if((newkeys&KEY_BUTTB) && smenu.menu_tab==MENUTAB_VIEWOPTS){
        smenu.menu_tab=MENUTAB_UILANG;smenu.uiset.selector=ui_return_selector;
        {unsigned pos=ui_option_position(ui_return_selector);if((int)pos<smenu.uiset.seloff)smenu.uiset.seloff=pos;}
        return;}
      if((newkeys&KEY_BUTTB) && smenu.menu_tab>=MENUTAB_SETTINGS){launcher_page=2;return;}
    }
    // Menu change via trigger buttons
    int mintab = (recent_menu && smenu.recent.maxentries) ? MENUTAB_RECENT : MENUTAB_ROMBROWSE;
    if (newkeys & KEY_BUTTL)
      smenu.menu_tab = MAX((int)smenu.menu_tab - 1, mintab);
    else if (newkeys & KEY_BUTTR)
      smenu.menu_tab = MIN(smenu.menu_tab + 1, MENUTAB_MAX - 1);

    if((newkeys&(KEY_BUTTL|KEY_BUTTR)) && smenu.menu_tab==MENUTAB_SETTINGS)
      launcher_settings_group=0;
    if (newkeys & (KEY_BUTTL | KEY_BUTTR | KEY_BUTTUP | KEY_BUTTDOWN))
      smenu.anim_state = 0;

    const t_mkeyupd_fn keyfns[] = {
      keypress_menu_recent,
      keypress_menu_browse,
      #ifdef SUPPORT_NORGAMES
      keypress_menu_norbrowse,
      #endif
      keypress_menu_settings,
      keypress_menu_uisettings,
      keypress_menu_uisettings,
      keypress_menu_tools,
      keypress_menu_info,
    };
    keyfns[smenu.menu_tab](newkeys);
  }
}

// Only repeat keys A/B and Dir
const uint16_t keyrep = 0x0F3;
#ifdef DSSMM_DE_GESTURES
static key_gesture_state gestures;

/* Lists where DE uses long START to delete and double SELECT to favourite. */
static bool menu_list_context(void) {
  if(launcher_page || spop.pop_num || spop.qpop.message || spop.alert_msg ||
     spop.rtcpop.callback) return false;
  if(smenu.menu_tab == MENUTAB_RECENT) return !browser_view;
#ifdef SUPPORT_NORGAMES
  if(smenu.menu_tab == MENUTAB_NORBROWSE) return !browser_view;
#endif
  return smenu.menu_tab == MENUTAB_ROMBROWSE && !browser_view;
}
#endif
static uint32_t keyreptmr[10] = {0};
static uint8_t  keyrepcnt[10] = {0};
static uint32_t prev_keys = 0;

// Handle button input. Supports key re-press whenever a button is held for a while.
// This key repeat pattern can be tuned for speed and what not.
uint16_t get_keypress() {
  uint32_t ckeys = curr_pressed_keys();
  fresh_keys=ckeys&~prev_keys;
  uint32_t mkeys = 0;
  for (unsigned i = 0; i < 10; i++) {
    if (ckeys & (1 << i)) {
      if (!(prev_keys & (1 << i))) {
        keyreptmr[i] = systime() + KEY_REPEAT_INITIAL;
        mkeys |= (1 << i);
        keyrepcnt[i] = 0;
      }
      else if (((1 << i) & keyrep) && systime() > keyreptmr[i]) {
        if (keyrepcnt[i] > KEY_REPEAT_CNT1)
          keyreptmr[i] = systime() + KEY_REPEAT_FAST;
        else {
          keyreptmr[i] = systime() + KEY_REPEAT_MID;
          keyrepcnt[i]++;
        }
        mkeys |= (1 << i);
      }
    }
    else
      keyreptmr[i] = 0;
  }

#ifdef DSSMM_DE_GESTURES
  unsigned events = key_gesture_step(&gestures, ckeys & KEY_BUTTSTA,
      mkeys & KEY_BUTTSTA, mkeys & KEY_BUTTSEL, menu_list_context());
  mkeys &= ~(KEY_BUTTSTA | KEY_BUTTSEL);
  if(events & KEY_GESTURE_START) mkeys |= KEY_BUTTSTA;
  if(events & KEY_GESTURE_START_LONG) mkeys |= KEY_START_LONG;
  if(events & KEY_GESTURE_SELECT_DOUBLE) mkeys |= KEY_SELECT_DOUBLE;
#else
  /* Boards without the DE gesture layer keep SELECT's established action. */
  if(mkeys & KEY_BUTTSEL) mkeys |= KEY_START_LONG;
  mkeys &= ~KEY_BUTTSEL;
#endif
  prev_keys = ckeys;
  return mkeys;
}
