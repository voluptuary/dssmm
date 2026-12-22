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

/* Cold file-loading orchestration; bulk transfers remain in native assembly. */
#pragma GCC optimize ("Os")

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "gbahw.h"
#include "compiler.h"
#include "nanoprintf.h"
#include "save.h"
#include "patchengine.h"
#include "loader_layout.h"
#include "settings.h"
#include "ingame.h"
#include "fonts/font_render.h"
#include "supercard_driver.h"
#include "fatfs/ff.h"
#include "directsave.h"
#include "common.h"
#include "util.h"
#include "flash_mgr.h"
#include "flash.h"
#include "pogo_plugin.h"

// Here we have the ROM loading routines.

#define LOAD_BS     (8*1024)     // Load in 8KB chunks

#define GBA_ROM_ADDR                  ((uint8_t *)0x08000000)
#define GBA_ROM_ADDR16(addr, value)   *((volatile uint16_t *)(0x08000000 + addr)) = (value)
#define GBA_ROM_ADDR32(addr, value)   *((volatile uint32_t *)(0x08000000 + addr)) = (value)

// The firmware block (#0) is mapped to the last 4MiB block, plus its offset.
#define FLASH_DIRSAV_PAYLOAD_W0       (0x0A000000 - NOR_BLOCK_SIZE + 0x00190000)
#define FLASH_IGM_TRAMPOLINE_W0       (0x0A000000 - NOR_BLOCK_SIZE + 0x00198000)

#define ING_PALETTE_BASE    240

extern bool slowsd;

/* DMA3 helpers use a 16-bit halfword count. */
static void rom_fill16(void *dst, unsigned bytes) {
  uint8_t *out = dst;
  while (bytes) {
    unsigned count = MIN(bytes, LOAD_BS);
    dma_memset16(out, 0xffff, count / 2);
    out += count;
    bytes -= count;
  }
}

#ifdef DSSMM_LOAD_PROFILE
/* Millisecond clock from Timer 2 cascading into Timer 3. */
#define PROF_TM2D   (*(volatile uint16_t *)0x04000108)
#define PROF_TM2CNT (*(volatile uint16_t *)0x0400010A)
#define PROF_TM3D   (*(volatile uint16_t *)0x0400010C)
#define PROF_TM3CNT (*(volatile uint16_t *)0x0400010E)
static uint32_t prof_sd, prof_scratch, prof_erase, prof_program, prof_verify;
static uint32_t prof_last;
static uint32_t Prof_Now(void)
{
  uint16_t hi, lo, hi2;
  do { hi = PROF_TM3D; lo = PROF_TM2D; hi2 = PROF_TM3D; } while (hi != hi2);
  return ((uint32_t)hi2 << 16) | lo;
}
static void Prof_Begin(void)
{
  PROF_TM2CNT = 0; PROF_TM3CNT = 0;
  PROF_TM2CNT = 0x0080;   /* enable, prescaler 1 */
  PROF_TM3CNT = 0x0084;   /* enable, cascade from Timer 2 */
  prof_last = Prof_Now();
  /* Marker so an absent file means the SD load path was not used, and a
     "begin"-only file means the final write failed. */
  FIL file;
  if (f_open(&file, "/LOADPROF.TXT", FA_WRITE | FA_CREATE_ALWAYS) == FR_OK) {
    UINT written;
    f_write(&file, "begin\n", 6, &written);
    f_close(&file);
  }
}
static void Prof_Write(uint32_t romsize)
{
  FIL file;
  char out[192];
  int len = npf_snprintf(out, sizeof(out),
    "size=%lu sd=%lu scratch=%lu erase=%lu program=%lu verify=%lu (ms)\n",
    (unsigned long)romsize, (unsigned long)(prof_sd / 16779),
    (unsigned long)(prof_scratch / 16779), (unsigned long)(prof_erase / 16779),
    (unsigned long)(prof_program / 16779), (unsigned long)(prof_verify / 16779));
  if (len > 0 && f_open(&file, "/LOADPROF.TXT", FA_WRITE | FA_CREATE_ALWAYS) == FR_OK) {
    UINT written;
    f_write(&file, out, (UINT)len, &written);
    f_close(&file);
  }
  PROF_TM2CNT = 0; PROF_TM3CNT = 0;
}
#define PROF_RESET() (prof_last = Prof_Now())
#define PROF_ADD(v) do { uint32_t prof_now = Prof_Now(); (v) += prof_now - prof_last; prof_last = prof_now; } while (0)
#else
#define Prof_Begin() do {} while (0)
#define Prof_Write(n) do {} while (0)
#define PROF_RESET() do {} while (0)
#define PROF_ADD(v) do {} while (0)
#endif

static void rom_write16_exact(void *dst,const void *src,unsigned size) {
  unsigned bulk=size&~31u;
  if(bulk)rom_copy_write16(dst,src,bulk);
  volatile uint16_t *d=(volatile uint16_t*)((uint8_t*)dst+bulk);
  const uint16_t *s=(const uint16_t*)((const uint8_t*)src+bulk);
  for(unsigned n=bulk;n<size;n+=2)*d++=*s++;
}

bool validate_gba_header(const uint8_t *header) {
  const t_rom_header *gbah = (t_rom_header*)header;

  // Check that the checksum is OK:
  uint8_t checksum = 0x19;
  for (unsigned i = 0xA0; i < 0xBD; i++)
    checksum += header[i];
  checksum = -checksum;
  if (checksum != gbah->checksum)
    return false;

  // Misc header stuff
  if (header[0xb2] != 0x96)
    return false;

  // Validate the nintendo logo as well
  uint32_t ck = 0;
  for (unsigned i = 0; i < 39; i++)
    ck ^= gbah->logo_data[i];
  if (ck != 0xf8cff8fc)
    return false;

  return true;
}

bool validate_gb_header(const uint8_t *header) {
  // Check that the checksum is OK:
  const t_gbheader* hdr = (t_gbheader*)header;
  uint8_t checksum = 0;
  for (unsigned i = 0x34; i <= 0x4C; i++)
    checksum = checksum - header[i] - 1;
  if (checksum != hdr->checksum)
    return false;

  const uint32_t *logo32 = (uint32_t*)hdr->logo_data;
  uint32_t logocheck = 0;
  for (unsigned i = 0; i < 12; i++)
    logocheck ^= logo32[i];
  if (logocheck != 0x83e1df3b)
    return false;

  return true;
}

void fix_gba_header(volatile uint16_t *header) {
  // Fix header checksum unconditionally.
  header[0xB2 / 2] = 0x0096;     // Device ID/fixed value
  header[0xB4 / 2] = 0x0000;
  header[0xB6 / 2] = 0x0000;
  // 0xB8 and 0xBA are left out (contain IGM information)
  header[0xBC / 2] = header[0xBC / 2] & 0xFF; // Preserve version num

  uint8_t crc = header[0xBC / 2];
  for (unsigned i = 0; i < 14; i++) {
    uint16_t v = header[0xA0 / 2 + i];
    crc += (v & 0xFF) + (v >> 8);
  }

  header[0xBC / 2] = (-(0x19+crc)) << 8 | header[0xBC / 2];
}

// Installs the menu only when its rounded runtime/font/cheat allocation fits.
// addr must be 4 byte aligned.
bool load_ingame_menu(
  uint32_t base_addr, uint32_t total_size, bool useds,
  const char* savefn, const char* statefn,
  bool rtc_patches, unsigned cheats
) {
  const unsigned menu_size = ingame_menu_runtime_size;
  const unsigned fontsz = font_block_size();
  uint32_t required;
  if ((base_addr&3) || base_addr<GBA_ROM_BASE || base_addr>GBA_ROM_BASE+MAX_GBA_ROM_SIZE ||
      total_size>GBA_ROM_BASE+MAX_GBA_ROM_SIZE-base_addr ||
      !loader_menu_size(menu_size,fontsz,cheats,&required) || required>total_size)
    return false;

  set_supercard_mode(MAPPED_SDRAM, true, false);

  // Copy the font pack first, using memmove to handle collisions properly.
  // TODO: Allow partial font copying to reduce memory use in 32 MiB ROMs.
  uint8_t *ptr = (uint8_t*)base_addr;
  uint8_t *font_ptr = (uint8_t*)ROM_FONTBASE_U8;
  // Copy fonts, and cheats (appended right after the cheat buffer)
  memmove32(&ptr[menu_size], font_ptr, fontsz + cheats);

  // Decode the fixed built-in payload into the same native install allocation.
  t_igmenu *igm = (t_igmenu*)base_addr;
  if (upkr_unpack16(ptr,ingame_menu_packed) != menu_size)
    return false;

  // Decode the start instruction, calculate branch target.
  uint16_t hotk = hotkey_list[hotkey_combo].mask;
  set_abort_lr(hotk << 16);        // Write key to register as well

  // Patch the menu header to provide necessary data.
  igm->drv_issdhc = sc_issdhc();              // SD driver data (no init happens)
  igm->drv_rca = sc_rca();
  igm->menu_hotkey = hotk;                    // Configured hotkey
  igm->menu_lang = lang_id;                   // Use the current lang id
  igm->menu_use_directsave = useds;           // DirectSave in use
  igm->menu_anim_speed = anim_speed;          // Menu animation speed
  igm->menu_font_base = base_addr + menu_size;// Base addr where the fonts live
  igm->menu_cheats_base = cheats ? base_addr + menu_size + fontsz : 0;
  igm->scratch_space_base = base_addr + menu_size + fontsz + cheats;
  igm->scratch_space_size = total_size - (menu_size + fontsz + cheats);
  igm->menu_has_rtc_support = rtc_patches;    // Using RTC patches
  igm->savefile_backups = backup_sram_default;// Backup count
  for (unsigned i = 0; i < sizeof(igm->menu_palette) / sizeof(igm->menu_palette[0]); i++)
    igm->menu_palette[i] = MEM_PALETTE[ING_PALETTE_BASE + i];

  // Calculate the basename, so we can produce proper sav/backup files
  // Only used if saving is enabled and DirSav is disabled.
  if (savefn && !useds) {
    char save_basename[MAX_FN_LEN];
    npf_snprintf(save_basename, sizeof(save_basename), "%s", savefn);
    replace_extension(save_basename, "");
    memcpy32(igm->savefile_pattern, save_basename, sizeof(igm->savefile_pattern));
  }
  else
    memset32(igm->savefile_pattern, 0, sizeof(igm->savefile_pattern));

  memcpy32(igm->statefile_pattern, statefn, sizeof(igm->statefile_pattern));

  set_supercard_mode(MAPPED_SDRAM, true, true);
  return true;
}

void load_directsave_config(const t_dirsave_info *dsinfo) {
  t_dirsave_config cfg = {
    .magic = DIRSAV_CFG_MAGIC,
    .checksum = 0,
    .nrandom = 0xdeadbeef ^ systime(),
    .memory_size = dsinfo->save_size,
    .base_sector = dsinfo->sector_lba,
    .drv_issdhc = sc_issdhc(),
    .drv_rca = sc_rca(),
    .sd_mutex = 0
  };
  const uint32_t *cfg32 = (uint32_t*)(&cfg);
  uint32_t checksum = 0;
  for (unsigned i = 0; i < sizeof(cfg) / 4; i++)
    checksum ^= *cfg32++;
  cfg.checksum = checksum;

  write_sram_buffer((uint8_t*)(&cfg), 64*1024 - sizeof(cfg), sizeof(cfg));
}

void load_rtcclock_data(const t_rtc_info *rtcinfo) {
  set_undef_lrsp(rtcinfo->timestamp, rtcinfo->ts_step);
}

// Loads ROM header from disk for inspection.
unsigned preload_gba_rom(const char *fn, uint32_t fs, t_rom_header *romh) {
  FIL fd;
  FRESULT res = f_open(&fd, fn, FA_READ);
  if (res != FR_OK)
    return ERR_LOAD_BADROM;

  UINT rdbytes;
  bool err = (FR_OK != f_read(&fd, romh, sizeof(*romh), &rdbytes) || rdbytes != sizeof(*romh));

  f_close(&fd);
  return err ? ERR_LOAD_BADROM : 0;
}

NOINLINE
unsigned load_gba_rom(
  const char *fn, uint32_t fs,
  const char *savefn,
  const t_patch *ptch,
  const t_dirsave_info *dsinfo,
  bool ingame_menu,
  const t_rtc_info *rtcinfo,
  unsigned cheats,
  progress_fn progress
) {

  if (fs<sizeof(t_rom_header) || fs>MAX_GBA_ROM_SIZE) return ERR_LOAD_BADROM;
  bool use_rtc_patches = rtcinfo != NULL;

  uint32_t menu_bytes=0;
  if (ingame_menu && !loader_menu_size(ingame_menu_runtime_size,font_block_size(),cheats,&menu_bytes))
    return ERR_LOAD_MENU;
  t_loader_layout layout;
  if (!loader_plan(fs,menu_bytes,dsinfo?DIRSAVE_REQ_SPACE:0,
                   ptch?ptch->hole_addr:0,ptch?ptch->hole_size:0,&layout))
    return ERR_NO_PAYLOAD_SPACE;
  uint32_t ds_addr=GBA_ROM_BASE+layout.directsave;
  uint32_t igm_addr=GBA_ROM_BASE+layout.menu,igm_space=layout.menu_space;
  uint32_t gap_start=layout.gap_start,gap_end=layout.gap_end;

  FIL fd;
  if (f_open(&fd,fn,FA_READ)!=FR_OK) return ERR_LOAD_BADROM;
  if (f_size(&fd)!=fs) {f_close(&fd);return ERR_LOAD_BADROM;}
  bool changed=false;
  if (ingame_menu) {
    char sfn[MAX_FN_LEN];
    savestate_filename_calc(fn,sfn);
    if (!load_ingame_menu(igm_addr,igm_space,dsinfo,savefn,sfn,use_rtc_patches,cheats)) {
      f_close(&fd);
      return ERR_LOAD_MENU;
    }
    changed=true;
  }

  // Calculate progress bar steps, carefully consider the gap (if any).
  const uint32_t load_steps = (gap_end <= fs  ? (fs - (gap_end - gap_start)) :
                               gap_start < fs ? (fs - gap_start)             : fs) / LOAD_BS;
  uint32_t steps = 0;

  // Honor fast loading (switch mirror if appropriate)
  slowsd = use_slowld;

  uint8_t *ptr = (uint8_t*)(GBA_ROM_ADDR);
  /* Load only the file spans outside an internal payload hole. */
  for (unsigned span=0;span<2;++span) {
    unsigned start=span?gap_end:0, end=span?fs:MIN(fs,gap_start);
    if (start>=end) continue;
    if (start && f_lseek(&fd,start)!=FR_OK) goto read_failed;
    for (unsigned offset=start;offset<end;offset+=LOAD_BS,++steps) {
      if (progress && !(steps&31)) progress(steps,MAX(1,load_steps));
      unsigned count=MIN(LOAD_BS,end-offset),padded=(count+3)&~3u;
      uint32_t tmp[LOAD_BS/4];UINT got;
      if (f_read(&fd,tmp,count,&got)!=FR_OK || got!=count) goto read_failed;
      memset((uint8_t*)tmp+count,0xff,padded-count);
      set_supercard_mode(MAPPED_SDRAM,true,false);
      if (use_slowld) rom_write16_exact(ptr+offset,tmp,padded);
      else dma_memcpy32(ptr+offset,tmp,padded/4);
      set_supercard_mode(MAPPED_SDRAM,true,true);
      changed=true;
    }
  }
  /* Padding is outside file data and never overlaps installed menu payloads. */
  if (gap_start>fs) {
    unsigned padded=(fs+3)&~3u;
    set_supercard_mode(MAPPED_SDRAM,true,false);
    rom_fill16(ptr+padded,gap_start-padded);
    set_supercard_mode(MAPPED_SDRAM,true,true);
  }
  if (progress) progress(1, 1);  // Mark as complete

  slowsd = true;

  if (f_close(&fd) != FR_OK) return changed?ERR_LOAD_RESTART:ERR_LOAD_BADROM;

  // Proceed to patch the ROM
  set_supercard_mode(MAPPED_SDRAM, true, false);

  // Load/Patch the DirectSave payload if necessary.
  if (dsinfo)
    payload_apply_rom(GBA_ROM_ADDR, MAX_GBA_ROM_SIZE, GBA_ROM_BASE, directsave_payload, directsave_payload_size, ds_addr);

  // Actually apply patches
  if (ptch) {
    patch_apply_rom(GBA_ROM_ADDR, MAX_GBA_ROM_SIZE, 0, true, ptch, use_rtc_patches,
                    ingame_menu ? igm_addr : 0, dsinfo ? ds_addr : 0);
    if (rtcinfo)
      load_rtcclock_data(rtcinfo);
  }

  // Fix header checksum unconditionally (just in case we boot to BIOS).
  fix_gba_header((uint16_t*)GBA_ROM_ADDR);

  // Go ahead and load config in SRAM, if applicable.
  if (dsinfo)
    load_directsave_config(dsinfo);

  // Set the ROM into read only mode, disable SD card reader as well. Maps SRAM bank 0.
  set_supercard_mode(MAPPED_SDRAM, false, false);

  REG_WAITCNT = 0x4000;
  launch_reset(boot_bios_splash, use_fastew);

  return ERR_LOAD_RESTART;

read_failed:
  slowsd=true;
  f_close(&fd);
  return changed?ERR_LOAD_RESTART:ERR_LOAD_BADROM;
}

// Flashes a game to NOR patching it as necessary. This includes DirSav as well as IGM.
NOINLINE
unsigned flash_gba_nor(
  const char *fn, uint32_t fs,
  const t_rom_header *rom_header,
  const t_patch *ptch,
  bool dirsaving,
  bool ingame_menu,
  bool rtc_patches,
  const uint8_t *blkmap,
  progress_fn progress,
  uint8_t *scratch, unsigned ssize
) {
  if (!flashinfo.size || !flashinfo.blksize || !flashinfo.blkcount || !flashinfo.blkwrite)
    return ERR_FLASH_OP;

  if (fs < sizeof(t_rom_header) || fs > MAX_GBA_ROM_SIZE ||
      !scratch || ssize < LOAD_BS || ssize % flashinfo.blksize || ssize % LOAD_BS)
    return ERR_LOAD_BADROM;

  // Determine if the DirSav payload must be flashed in a ROM gap or not.
  const bool flashmap0 = fs <= MAX_GBA_ROM_SIZE - NOR_BLOCK_SIZE;
  unsigned gap_required = ingame_menu ? DIRSAVE_REQ_SPACE + ingame_trampoline_payload_size :
                          dirsaving ? directsave_payload_size : 0;
  if (!flashmap0 && gap_required && (!ptch || (ptch->hole_addr & 3) ||
      ptch->hole_addr > fs || ptch->hole_size > fs - ptch->hole_addr ||
      ptch->hole_size < gap_required))
    return ERR_LOAD_BADROM;
  uint32_t ds_flashoffset = !flashmap0 && dirsaving ? ptch->hole_addr : 0;
  uint32_t igm_flashoffset = !flashmap0 && ingame_menu ? ptch->hole_addr + DIRSAVE_REQ_SPACE : 0;

  // Calculate where the DirSav / IGM is (flash mapped block0 or flashed on top of the game).
  uint32_t dsaddr  =  ds_flashoffset ? 0x08000000 +  ds_flashoffset : FLASH_DIRSAV_PAYLOAD_W0;
  uint32_t igmaddr = igm_flashoffset ? 0x08000000 + igm_flashoffset : FLASH_IGM_TRAMPOLINE_W0;

  FIL fd;
  FRESULT res = f_open(&fd, fn, FA_READ);
  if (res != FR_OK)
    return ERR_LOAD_BADROM;

  if (f_size(&fd) != fs) {
    f_close(&fd);
    return ERR_LOAD_BADROM;
  }

  // Map the game to the base 32MiB address space.
  set_superchis_normap(blkmap);
  Prof_Begin();

  t_flash_erase_state erst;
  for (uint32_t bigoff = 0; bigoff < fs; bigoff += ssize) {
    rom_fill16(scratch, ssize);
    // Start clearing the flash block we will be writing to!
    flash_erase_fsm_start(&erst, GBA_ROM_BASE_WS1 + bigoff, flashinfo.blksize, ssize / flashinfo.blksize);

    // Load the ROM in chunks to the scratch area. So that we can mange it.
    for (uint32_t offset = 0; offset < ssize && offset + bigoff < fs; offset += LOAD_BS) {
      uint32_t absoff = offset + bigoff;
      if ((absoff & (128*1024-1)) == 0) {
        if (progress)
          progress((bigoff + offset / 4) >> 8, fs >> 8);

        flash_erase_fsm_step(&erst);
      }

      unsigned toread = MIN(LOAD_BS, fs - absoff);
      UINT rdbytes;
      uint32_t tmp[LOAD_BS/4];
      PROF_RESET();
      if (FR_OK != f_read(&fd, tmp, toread, &rdbytes) || rdbytes != toread) {
        f_close(&fd);
        reset_superchis_normap();
        return ERR_LOAD_BADROM;
      }
      PROF_ADD(prof_sd);

      unsigned padded = (toread + 3) & ~3u;
      for (unsigned i = toread; i < padded; ++i) ((uint8_t*)tmp)[i] = 0xff;
      PROF_RESET();
      dma_memcpy32(&scratch[offset], tmp, padded/4);
      PROF_ADD(prof_scratch);
    }

    // Patch ROM, don't need WAITCNT patches
    patch_apply_rom(scratch, ssize, bigoff, false, ptch, rtc_patches, ingame_menu ? igmaddr : 0, dirsaving ? dsaddr : 0);

    // Copy (partial) DirSav / IGM trampoline payloads if necessary
    if (dirsaving && ds_flashoffset)
      payload_apply_rom(scratch, ssize, bigoff, directsave_payload, directsave_payload_size, ds_flashoffset);

    if (ingame_menu && igm_flashoffset)
      payload_apply_rom(scratch, ssize, bigoff, ingame_trampoline_payload, ingame_trampoline_payload_size, igm_flashoffset);

    // Wait until erasing is complete (if it didn't complete in the meantime)
    PROF_RESET();
    while (1) {
      int r = flash_erase_fsm_step(&erst);
      if (r > 0)
        break;
      if (r < 0) {
        f_close(&fd);
        reset_superchis_normap();
        return ERR_FLASH_OP;
      }
    }
    PROF_ADD(prof_erase);

    // Write flash blocks.
    for (uint32_t offset = 0; offset < ssize && offset + bigoff < fs; offset += flashinfo.blksize) {
      uint32_t absoff = offset + bigoff;
      uint32_t flashaddr = GBA_ROM_BASE_WS1 + absoff;
      if (progress && (absoff & (128*1024-1)) == 0)
        progress((bigoff + ssize / 4 + offset * 3/4) >> 8, fs >> 8);

      unsigned toflash = (MIN(flashinfo.blksize, fs - absoff) + 3) & ~3u;
      PROF_RESET();
      bool wr_ok = flash_program_buffered(flashaddr, &scratch[offset], toflash, flashinfo.blkwrite);
      PROF_ADD(prof_program);

      // Check the written block if so configured
      if (wr_ok && use_verify_nor) {
        PROF_RESET();
        wr_ok = flash_verify(flashaddr, &scratch[offset], toflash);
        PROF_ADD(prof_verify);
      }

      if (!wr_ok) {
        f_close(&fd);
        reset_superchis_normap();
        return ERR_FLASH_OP;
      }
    }
  }

  bool closed = f_close(&fd) == FR_OK;
  reset_superchis_normap();
  Prof_Write(fs);
  return closed ? 0 : ERR_LOAD_BADROM;
}

NOINLINE
unsigned launch_gba_nor(
  const char *romfn, const char *savefn,
  const uint8_t *normap, unsigned blkcnts,
  const t_dirsave_info *dsinfo,
  const t_rtc_info *rtcinfo,
  bool ingame_menu,
  unsigned cheats
) {

  bool use_rtc_patches = rtcinfo != NULL;

  // Now the IGM: it sits along in the SDRAM (at 0x0 offset)
  uint32_t igm_addr = GBA_ROM_BASE;
  // IGM can use as much SDRAM as it needs, use 16MiB for now
  uint32_t igm_space = 16*1024*1024;

  // Install the menu before loading the ROM, otherwise we overwrite relevant assets.
  if (ingame_menu) {
    char sfn[MAX_FN_LEN];
    savestate_filename_calc(romfn, sfn);
    if (!load_ingame_menu(igm_addr, igm_space, dsinfo, savefn, sfn, use_rtc_patches, cheats))
      return ERR_LOAD_MENU;
  }

  if (dsinfo)
    load_directsave_config(dsinfo);

  if (rtcinfo)
    load_rtcclock_data(rtcinfo);

  // Map the game NOR blocks. Unused blocks are zero mapped (to firmware)
  set_superchis_normap(normap);

  // Set the ROM into read only mode, disable SD card reader as well.
  set_supercard_mode(MAPPED_FIRMWARE, false, false);

  REG_WAITCNT = 0x4000;
  launch_reset(boot_bios_splash, use_fastew);

  return 0;
}

#ifndef POGO_BACKUP_IMAGE
#define POGO_BACKUP_IMAGE ((const uint32_t*)POGO_RETURN_BACKUP)
#define POGO_STUB_IMAGE ((const uint32_t*)POGO_RETURN_STUB)
#endif
/* Extension-named portable Pogoshell plugins, with ROM or RAM entry. */
extern void launch_pogo_reset(bool ewram_overclock,unsigned mode,unsigned size,bool returning);
enum pogo_stage {
  PogoOpen=1,PogoLayout,PogoFormat,PogoGameOpen,PogoSizeChanged,
  PogoReadPlugin,PogoReadGame,PogoClosePlugin,PogoCloseGame
};
static unsigned current_pogo_stage;
static unsigned pogo_fail(enum pogo_stage stage,unsigned detail,const char *plugin,unsigned ps,unsigned fs) {
  current_pogo_stage=stage;
  write_log("pogo",stage,"detail=%lx p=%lu g=%lu %s",(unsigned long)detail,(unsigned long)ps,(unsigned long)fs,plugin);
  return ERR_LOAD_BADROM;
}
bool plugin_loading_game(void) {return current_pogo_stage==PogoReadGame;}
const char *plugin_load_error(void) {
  if(current_pogo_stage==PogoLayout)return "Invalid plugin/game size.";
  if(current_pogo_stage==PogoFormat)return "Plugin format unsupported.";
  if(current_pogo_stage==PogoGameOpen || current_pogo_stage==PogoSizeChanged ||
      current_pogo_stage==PogoReadGame || current_pogo_stage==PogoCloseGame)
    return "Could not read game.";
  return "Could not read plugin.";
}
static unsigned load_pogo_plugin(const char *fn, uint32_t fs, progress_fn progress) {
  /* SFX is not stopped here: the accept clip finishes naturally via
   * its Timer1 IRQ stop during unpack (owner-reported garble when
   * loader entry truncated it on 1547+). DMA source is internal RAM. */
  current_pogo_stage=0;
  const char *ext=pogo_plugin_extension(fn);
  if(!ext || strlen(ext)>16)return ERR_LOAD_NOEMU;
  char path[64];FIL file={0};bool found=false;unsigned mode=0;
  for(unsigned i=0;i<4;i++) {
    pogo_plugin_candidate_path(path,ext,i);
    FRESULT r=f_open(&file,path,FA_READ);
    if(r==FR_OK){found=true;mode=i<2?0:i-1;break;}
    if(r!=FR_NO_FILE && r!=FR_NO_PATH)return pogo_fail(PogoOpen,r,path,0,fs);
  }
  const void *bundled_payload=NULL;
  if(!found) {
    /* Bundled PogoShell plugins (GBAviad/A26/PocketNES/S8GBA/PCEAdvance/
       GBAmp3 assets) when no PLUG file exists for the extension.
       PocketNES must come through here: its payload reads the ROM
       address from the ABI block. S8GBA built-in likewise goes through
       here (owner report: the native vfs:S8GB legacy-header path does
       not play sms/gg on hardware, while the same payload via PLUG
       does; the portable ABI path is the proven one — the native
       loaders remain as fallback). PCEAdvance likewise: the bundled
       PCEA asset is the pogo.gba ROM build, launched portably; the
       native header path remains only for user EMU-folder builds. */
    const char *tag = !strcasecmp(ext,"agv") ? "GBAV" : !strcasecmp(ext,"a26") ? "A260" :
      !strcasecmp(ext,"nes") ? "PNES" : !strcasecmp(ext,"pce") ? "PCEA" :
      !strcasecmp(ext,"mp3") ? "MP3G" :
      (!strcasecmp(ext,"txt") || !strcasecmp(ext,"md")) ? "GBTX" :
      (!strcasecmp(ext,"sms") || !strcasecmp(ext,"sg") || !strcasecmp(ext,"sc") ||
       !strcasecmp(ext,"col")) ? "S8GB" :
      (!strcasecmp(ext,"jpg") || !strcasecmp(ext,"jpeg") || !strcasecmp(ext,"png") ||
       !strcasecmp(ext,"gif") || !strcasecmp(ext,"bmp")) ? "IMGV" : NULL;
    if(tag) {
      set_supercard_mode(MAPPED_SDRAM,true,false);
      bundled_payload = get_vfile_ptr(tag);
      set_supercard_mode(MAPPED_SDRAM,true,true);
      if(bundled_payload)found=true;
    }
  }
  if(!found)return ERR_LOAD_NOEMU;
  uint32_t ps,logical,fo,to;
  if(bundled_payload) {
    set_supercard_mode(MAPPED_SDRAM,true,false);
    ps = upkr_unpack16(GBA_ROM_ADDR,bundled_payload);
    set_supercard_mode(MAPPED_SDRAM,true,true);
    if(!ps)return pogo_fail(PogoFormat,0,path,0,fs);
    logical=ps;
  } else {
    ps=f_size(&file);logical=ps;
  }
  if(mode==2) {
    uint8_t header[4];UINT count=0;
    FRESULT result=f_read(&file,header,4,&count);
    if(result!=FR_OK || count!=4) {
      f_close(&file);return pogo_fail(PogoReadPlugin,(result<<16)|count,path,ps,fs);
    }
    if(header[0]!=0x10){f_close(&file);return pogo_fail(PogoFormat,header[0],path,ps,fs);}
    result=f_lseek(&file,0);
    if(result!=FR_OK){f_close(&file);return pogo_fail(PogoReadPlugin,result<<16,path,ps,fs);}
    logical=header[1]|((uint32_t)header[2]<<8)|((uint32_t)header[3]<<16);
    if(!logical || logical>0x3fbf8){f_close(&file);return pogo_fail(PogoFormat,logical,path,ps,fs);}
    if(logical<ps)logical=ps;
  }
  bool omit_game=false;
  if(!pogo_layout(logical,fs,&fo,&to)){
    /* The game does not fit the appended SDRAM layout (e.g. a large
     * .agv for the streaming gbavid plugin). Launch the plugin alone
     * with ABI game size 0; storage-capable plugins open the named
     * file from SD themselves. Plugins without storage show their own
     * no-game screen instead of this loader failing the launch. */
    if(!pogo_layout_plugin_only(logical,&fo,&to)){f_close(&file);return pogo_fail(PogoLayout,logical,path,ps,fs);}
    omit_game=true;
  }
  /* Internal buffers only: cartridge SDRAM rejects byte stores. Padding is
   * deterministic and all writes use aligned halfwords, including short tails. */
  for(unsigned part=0;part<2;part++) {
    if(part&&omit_game)break;
    current_pogo_stage=part?PogoReadGame:PogoReadPlugin;
    if(!part && bundled_payload) {
      if(progress)progress(ps,ps+fs);
      continue;
    }
    uint32_t size=part?fs:ps,base=part?fo:0;
    if(part){FRESULT result=f_open(&file,fn,FA_READ);if(result!=FR_OK)return pogo_fail(PogoGameOpen,result,path,ps,fs);}
    if(f_size(&file)!=size){unsigned actual=f_size(&file);f_close(&file);return pogo_fail(PogoSizeChanged,actual,path,ps,fs);}
    for(uint32_t off=0;off<size;) {
      uint32_t tmp[LOAD_BS/4];UINT got=0;
      unsigned count=size-off>LOAD_BS?LOAD_BS:size-off;
      FRESULT result=f_read(&file,tmp,count,&got);
      if(result!=FR_OK || got!=count){f_close(&file);return pogo_fail(part?PogoReadGame:PogoReadPlugin,(result<<16)|got,path,ps,fs);}
      memset((uint8_t*)tmp+count,0,((count+3)&~3u)-count);

      set_supercard_mode(MAPPED_SDRAM,true,false);
      rom_write16_exact(GBA_ROM_ADDR+base+off,tmp,(count+3)&~3u);
      set_supercard_mode(MAPPED_SDRAM,true,true);
      off+=count;if(progress)progress(part?ps+off:off,ps+fs);
    }
    FRESULT closed=f_close(&file);
    if(closed!=FR_OK)return pogo_fail(part?PogoCloseGame:PogoClosePlugin,closed,path,ps,fs);
  }
  unsigned launch_size=mode==1?(ps+3)&~3u:ps;
  set_supercard_mode(MAPPED_SDRAM,true,false);
  if(!pogo_ram_valid(GBA_ROM_ADDR,launch_size,mode)) {
    set_supercard_mode(MAPPED_SDRAM,true,true);return pogo_fail(PogoFormat,mode,path,ps,fs);
  }
  if(mode==2) {
    uint16_t *unpacked=(uint16_t*)ROM_HISCRATCH_U8;
    launch_size=pogo_unpack16(GBA_ROM_ADDR,ps,unpacked);
    if(!launch_size){set_supercard_mode(MAPPED_SDRAM,true,true);return pogo_fail(PogoFormat,mode,path,ps,fs);}
    /* Scratch is separate from compressed input, game data and return image. */
    for(unsigned off=0;off<(launch_size+3u)/4;off++)
      ((volatile uint16_t*)GBA_ROM_ADDR)[off*2]=unpacked[off*2],
      ((volatile uint16_t*)GBA_ROM_ADDR)[off*2+1]=unpacked[off*2+1];
    launch_size=(launch_size+3)&~3u;mode=1;
  }
  bool returning=pogo_return_available(POGO_BACKUP_IMAGE,POGO_STUB_IMAGE,
                                       VERSION_SLUG_WORD,FW_MAX_SIZE_KB*1024u);
  unsigned exit_hooks=pogo_adapt_image((uint32_t*)GBA_ROM_ADDR,mode?launch_size:ps,returning?POGO_RETURN_STUB:0);
  set_supercard_mode(MAPPED_SDRAM,true,true);
  uint32_t ram[24],table[22];pogo_arguments(ram,table,path,fn,fo,omit_game?0u:fs,to);
  set_supercard_mode(MAPPED_SDRAM,true,false);
  rom_write16_exact(GBA_ROM_ADDR+to,table,sizeof(table));
  set_supercard_mode(MAPPED_SDRAM,false,false);
  REG_WAITCNT=0x4000;
  /* No C calls after overwriting the fixed ABI block at the top of EWRAM. */
  memcpy32((void*)0x0203fbf8,ram,sizeof(ram));
  /* Known Exit hooks already return safely; preserve their ROM entry/header. */
  launch_pogo_reset(use_fastew,mode,launch_size,returning && !exit_hooks);
  return 0;
}

// Generic-emulator (ie. NES, SMS, ...) loader
/* Read only requested bytes; the caller owns the file and final close check. */
static bool native_emulator_copy(FIL *file,void *destination,uint32_t size,progress_fn progress) {
  uint32_t buffer[LOAD_BS/4];
  for(uint32_t offset=0;offset<size;) {
    unsigned count=size-offset<LOAD_BS?size-offset:LOAD_BS;UINT got=0;
    if(f_read(file,buffer,count,&got)!=FR_OK || got!=count)return false;
    unsigned padded=(count+3)&~3u;
    memset((uint8_t*)buffer+count,0,padded-count);
    if(progress && !(offset&65535))progress(offset,size);
    set_supercard_mode(MAPPED_SDRAM,true,false);
    if(use_slowld)rom_write16_exact((uint8_t*)destination+offset,buffer,padded);
    else dma_memcpy32((uint8_t*)destination+offset,buffer,padded/4);
    set_supercard_mode(MAPPED_SDRAM,true,true);
    offset+=count;
  }
  if(progress)progress(size,size);
  return true;
}

NOINLINE
unsigned load_extemu_rom(const char *fn,uint32_t fs,const t_emu_loader *ldinfo,progress_fn progress) {
  if(ldinfo==&pogo_plugin_loader)return load_pogo_plugin(fn,fs,progress);
  if(!fs || fs>8*1024*1024 || !ldinfo || !ldinfo->emu_name)return ERR_LOAD_BADROM;
  unsigned room=POGO_PAYLOAD_LIMIT-((fs+3)&~3u)-EMU_HEADER_MAX_BYTES;
  uint32_t emulator_size;FIL file;
  if(!memcmp(ldinfo->emu_name,"vfs:",4)) {
    set_supercard_mode(MAPPED_SDRAM,true,false);
    const void *payload=get_vfile_ptr(ldinfo->emu_name+4);
    if(!payload){set_supercard_mode(MAPPED_SDRAM,true,true);return ERR_LOAD_NOEMU;}
    emulator_size=upkr_unpack16(GBA_ROM_ADDR,payload);
    set_supercard_mode(MAPPED_SDRAM,true,true);
    if(!emulator_size || emulator_size>room || ((emulator_size+3)&~3u)>room)return ERR_LOAD_BADROM;
  } else {
    char path[64];
    if(strlen(EMULATORS_PATH)+strlen(ldinfo->emu_name)+sizeof(".gba")>sizeof(path))return ERR_LOAD_BADROM;
    strcpy(path,EMULATORS_PATH);strcat(path,ldinfo->emu_name);strcat(path,".gba");
    FRESULT opened=f_open(&file,path,FA_READ);
    if(opened!=FR_OK)return opened==FR_NO_FILE || opened==FR_NO_PATH?ERR_LOAD_NOEMU:ERR_LOAD_BADROM;
    FSIZE_t bytes=f_size(&file);
    bool copied=false;
    if(bytes && bytes<=room && (((uint32_t)bytes+3)&~3u)<=room)
      copied=native_emulator_copy(&file,GBA_ROM_ADDR,(uint32_t)bytes,0);
    FRESULT closed=f_close(&file);
    if(!copied || closed!=FR_OK)return ERR_LOAD_BADROM;
    emulator_size=(uint32_t)bytes;
  }
  uint8_t *destination=GBA_ROM_ADDR+((emulator_size+3)&~3u);
  if(ldinfo->hndlr) {
    uint32_t header[EMU_HEADER_MAX_BYTES/4]={0};
    unsigned bytes=ldinfo->hndlr((uint8_t*)header,fn,fs);
    if(!bytes || bytes>sizeof(header) || (bytes&3))return ERR_LOAD_BADROM;
    set_supercard_mode(MAPPED_SDRAM,true,false);
    rom_write16_exact(destination,header,bytes);
    set_supercard_mode(MAPPED_SDRAM,true,true);
    destination+=bytes;
  }
  if(f_open(&file,fn,FA_READ)!=FR_OK)return ERR_LOAD_BADROM;
  bool copied=f_size(&file)==fs && native_emulator_copy(&file,destination,fs,progress);
  FRESULT closed=f_close(&file);
  if(!copied || closed!=FR_OK)return ERR_LOAD_BADROM;
  /* Native PCE uses the same verified Exit body as its portable counterpart. */
  const t_emu_loader *pce=get_emu_info("pce");
  if(pce && ldinfo->hndlr==pce->hndlr) {
    set_supercard_mode(MAPPED_SDRAM,true,false);
    bool returning=pogo_return_available(POGO_BACKUP_IMAGE,POGO_STUB_IMAGE,
      VERSION_SLUG_WORD,FW_MAX_SIZE_KB*1024u);
    pogo_adapt_image((uint32_t*)GBA_ROM_ADDR,emulator_size,returning?POGO_RETURN_STUB:0);
  }
  set_supercard_mode(MAPPED_SDRAM,false,false);
  REG_WAITCNT=0x4000;
  launch_reset(false,use_fastew);
  return 0;
}
