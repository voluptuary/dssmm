/* DSSMM modification to SuperFW (GPL-3.0-or-later), 2026-12-27:
 * start the Chis boot sound during the splash with VBlank and audio IRQs enabled. */
/*
 * DSSMM modification to SuperFW (GPL-3.0-or-later), 2026-12-02:
 * Initializes the themed pending-save display before flushing GBA saves.
 *
 * Original project: SuperFW by David Guillen Fandos, GPL-3.0-or-later.
 * DSSMM modification: recover deferred DirectSave cache before SRAM tests or
 * loading another title (2026-12-02).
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

#include "gbahw.h"
#include "settings.h"
#include "system_layout.h"
#include "save.h"
#include "patchengine.h"
#include "supercard_driver.h"
#include "nanoprintf.h"
#include "fonts/font_render.h"
#include "common.h"
#include "fatfs/ff.h"
#include "flash.h"
#ifdef DSSMM_BOOT_SPLASH
#include "res/splash.h"
#endif

// Global variables
FATFS sdfs;          // FatFS mounted filesystem
bool isgba = true;   // Has some alternative paths for NDS.
bool fastew = false; // EWRAM can be overclocked (from the look of it at least).
bool slowsd = true;  // Whether we use slow SD mirrors for SD operations.

t_flash_info flashinfo;
t_card_info sd_info;
t_patchdb_info pdbinfo;

/* Keep the runtime font pointer visible to native/IGM integration probes. */
void *font_base_addr __attribute__((externally_visible)) = (void*)ROM_FONTBASE_U8;

static void wait_for_vblank() {
  while (!(REG_DISPSTAT & DISPSTAT_VBLANK));
}

void setup_video() {
  // Stop screen, clear VRAM and palette RAM.
  REG_DISPCNT = 0x80;
  dma_memset16(MEM_VRAM, 0xffff, MEM_VRAM_SIZE / 2);
  dma_memset16(MEM_PALETTE, 0xffff, MEM_PALETTE_SIZE / 2);
  MEM_PALETTE[0] = 0x0;

  // Setup BG mode 4, with single buffering, enable display now!
  wait_for_vblank();
  REG_DISPCNT = 0x4 | 0x1400 | 0x40;
}

#define display_info_msg_fmt(msg, ...) {   \
  unsigned off = (isgba ? (SCREEN_HEIGHT - 32) * SCREEN_WIDTH + 16 : \
                          (NDS_SCREEN_HEIGHT - 32) * NDS_SCREEN_WIDTH + 16); \
  uint8_t *basept = (uint8_t*)&MEM_VRAM_U8[off]; \
  char buf[40];                       \
  npf_snprintf(buf, sizeof(buf), msg, __VA_ARGS__); \
  draw_text_idx8_bus16(buf, basept, isgba ? SCREEN_WIDTH : NDS_SCREEN_WIDTH, 0x5); \
}

#define display_info_msg(msg) {   \
  unsigned off = (isgba ? (SCREEN_HEIGHT - 32) * SCREEN_WIDTH + 16 : \
                          (NDS_SCREEN_HEIGHT - 32) * NDS_SCREEN_WIDTH + 16); \
  uint8_t *basept = (uint8_t*)&MEM_VRAM_U8[off]; \
  draw_text_idx8_bus16(msg, basept, isgba ? SCREEN_WIDTH : NDS_SCREEN_WIDTH, 0x5); \
}

#define display_info_clear() {   \
  unsigned off = (isgba ? (SCREEN_HEIGHT - 32) * SCREEN_WIDTH + 16 : \
                          (NDS_SCREEN_HEIGHT - 32) * NDS_SCREEN_WIDTH + 16); \
  uint8_t *basept = (uint8_t*)&MEM_VRAM_U8[off]; \
  dma_memset16(basept, 0x0000, 8 * (isgba ? SCREEN_WIDTH : NDS_SCREEN_WIDTH)); \
}

#define fatal_init_error(msg, ...) {    \
  display_info_msg_fmt(msg, __VA_ARGS__);   \
  while(1);    /* Hang in here, not much to do! */ \
}

void init_sdcard_and_mount() {
  // Init the SD card hardware
  unsigned ret = sdcard_init(&sd_info);
  if (ret)
    fatal_init_error("Fatal SD card init err: %d", ret);

  // Attempt to mount the FAT/exFAT filesystem, see if it is valid!
  ret = f_mount(&sdfs, "0:", 1);
  if (ret)
    fatal_init_error("Cannot mount FATfs: %d", ret);

  ret=system_layout_migrate();
  if(ret) {
    display_info_msg("Move .superfw files into SYSTEM.");
    display_info_msg("Resolve duplicates; keep your saves.");
    fatal_init_error("SYSTEM migration stopped: %d",ret);
  }
}

bool check_pending_saves() {
  // Check if there's a pending save in the SRAM, and dump it.
  // TODO: Add a key combo to skip dumping the pending save.
  if (FR_OK == f_stat(PENDING_SAVE_FILEPATH, NULL)) {
    if (isgba) {
      menu_render_pending_save(NULL, false, NULL);
      menu_flip();
    } else {
      display_info_msg("Writing previous savegame ...");
    }

  }

  unsigned ecode = flush_pending_saves_before_reuse();
  if (ecode) {
    const char *message = ecode == ERR_SAVE_FLUSH_WRITEFAIL ?
      "Failed to write savegame to SD!" : "Could not read previous savegame!";
    if (isgba) {
      menu_render_pending_save(NULL, false, message);
      menu_flip();
    } else {
      display_info_clear();
      display_info_msg(message);
    }
    wait_ms(4000);
    return false;
  }

  return true;
}

volatile unsigned frame_count = 0;

void irq_handler_fn() {
  // Service only VBlank/Timer1 (the sources this handler enables)
  // and ack exactly the serviced bits. The previous clear-all-IF
  // could wipe a Timer1 expiry latched between the check and the
  // store (lost expiry -> SFX clip loops garbage), and counted
  // Timer1 entries as frames (systime/key-repeat drift).
  uint32_t pending = REG_IF & 0x0011u;
  if(pending & 0x0010) menu_sfx_stop_from_irq(); /* IRQ_TIMER1 = bit 4 */
  if(pending & 0x0001) frame_count++;            /* IRQ_VBLANK = bit 0 */
  REG_IF = pending;
}

uint32_t systime() {
  return (frame_count * 50) / 3;
}

#ifdef DSSMM_BOOT_SPLASH
/* Boot splash: the 8bpp index bitmap decompresses in place into the Mode 4
   framebuffer (no extra RAM) and the tiny palette goes to MEM_PALETTE. */
static __attribute__((noinline)) void render_boot_splash(void) {
  /* Palette first: decoding into the framebuffer under the previous boot
     palette is what showed as an inverted flash. */
  volatile uint16_t *palette = (volatile uint16_t *)0x05000000;
  for (unsigned i = 0; i < SPLASH_PALETTE_COUNT; i++)
    palette[i] = splash_palette[i];
  upkr_unpack16((uint8_t *)0x06000000, (const uint8_t *)splash_upkr);
  menu_startup_sound();
  /* wait_for_vblank can return more than once in the same blank. Count
     actual VBlank interrupts so the splash gets its intended hold. */
  unsigned shown = frame_count;
  while (frame_count - shown < 60)
    wait_for_vblank();
}
#endif

static int main_gba() {
  // Setup (if enabled) the SIO in UART mode so we can log stuff.
  #ifdef ENABLE_UART_LOGGING
    REG_RCNT   = 0x0000;
    REG_SIOCNT = 0x0000;
    REG_SIOCNT = 0x3583;  // UART MODE (115200bps)
  #endif

  // Setup WAITCNT for faster SD-card access.
  REG_WAITCNT = 0x40c0;    // 0x8-0x9: Use 4/2 waitstates (default, slow for SDRAM)
                           // 0xA-0xB: Use 2/1 for fast SD interface access

  // Video is configured in Mode 4 with the logo rendered on the screen.

  // Setup the ROM mapping to allow SD driver. Allow SDRAM usage (as buffer)
  set_supercard_mode(MAPPED_SDRAM, true, true);

  // This hangs on failure since it is fatal.
  init_sdcard_and_mount();

  // Load settings before the pending-save screen so its theme and artwork mode
  // match the menu. The save must still be flushed before the SRAM test.
  load_settings();

  // Configure video and V-Blank timing for the pending-save screen and menu.
  setup_video();
  REG_DISPSTAT |= DISPSTAT_VBLANK_IRQ;
  REG_IRQ_HANDLER_ADDR = (uintptr_t)&gba_irq_handler;
  REG_IF = 0xFFFF;
  REG_IE = 0x0001;
  REG_IME = 1;
  set_irq_enable(true);
#ifdef DSSMM_BOOT_SPLASH
  render_boot_splash();
#endif

  // Check if we need to save SRAM before doing anything else.
  if (!check_pending_saves())
    fatal_init_error("%s", "Could not preserve pending save.");

  // Check if there's a pending SRAM test and perform it.
  int sram_tres = check_peding_sram_test();

  // Load patchdb info.
  set_supercard_mode(MAPPED_SDRAM, true, false);
  memset(&pdbinfo, 0, sizeof(pdbinfo));
  patchmem_dbinfo((uint8_t*)ROM_PATCHDB_U8, &pdbinfo.patch_count, pdbinfo.version, pdbinfo.date, pdbinfo.creator);
  set_supercard_mode(MAPPED_SDRAM, true, true);

  // Initialize menu, start displaying some UI to the user.
  menu_init(sram_tres);

#ifndef DSSMM_BOOT_SPLASH
  menu_startup_sound();
#endif

  menu_render(1);
  menu_flip();

  unsigned prev_frame = frame_count;
  while (1) {
    uint16_t mkeys = get_keypress();
    if (mkeys)
      menu_keypress(mkeys);
    menu_sfx_poll();

    unsigned cframe = frame_count;
    menu_render(frame_count - prev_frame);

    wait_for_vblank();    // Avoid tearing.
    menu_flip();
    prev_frame = cframe;
  }

  return 0;
}

static int main_nds() {
  // Video is already ON and inited along with some basic initialization.

  // Mount SD card.
  set_supercard_mode(MAPPED_SDRAM, true, true);
  init_sdcard_and_mount();

  // Check if we need to save SRAM before doing anything else.
  if (!check_pending_saves())
    fatal_init_error("%s", "Could not preserve pending save.");

  // Proceed to load BOOT.NDS from disk, if exists
  unsigned errc = load_nds("/BOOT.NDS", (void*)dldi_payload);

  if (errc)
    fatal_init_error("Cannot load BOOT.NDS: %d", errc);

  // Proceed with ARM7 sync and reset to homebrew.
  nds_launch();

  // Should never reach here :D
  while (1);

  return 0;
}

int main() {
  // Detect whether we are running on GBA or NDS.
  isgba = !running_on_nds();
  // Similarly detect if EWRAM seems overclockable (GBA but not micro).
  fastew = test_fast_ewram();

  // Take a look at what flash we have.
  flash_identify(&flashinfo);

  if (isgba)
    return main_gba();
  else
    return main_nds();
}

