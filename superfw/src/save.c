/*
 * Original project: SuperFW by David Guillen Fandos, GPL-3.0-or-later.
 * DSSMM modifications: flush deferred DirectSave flash writes before SRAM is
 * reused and preserve failed pending-save sentinels (2026-12-02); add
 * targeted save-recovery diagnostics (2026-12-03); preserve pending saves when
 * backup rotation fails (2026-12-02); verify full SRAM save writes and reject
 * incomplete 128KiB Flash save loads (2026-12-03).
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

#include <stdint.h>
#include <stdbool.h>
#include <string.h>

#include "gbahw.h"
#include "util.h"
#include "compiler.h"
#include "settings.h"
#include "supercard_driver.h"
#include "fatfs/ff.h"
#include "common.h"
#include "save.h"
#include "directsave.h"
#include "nanoprintf.h"

#if defined(ENABLE_SAVE_DIAGNOSTICS) && !defined(ENABLE_DISK_LOGGING)
  #define SAVE_DIAG(fmt, ...) write_log(__FILE__, __LINE__, fmt, ##__VA_ARGS__)
#else
  #define SAVE_DIAG(...) WRITE_LOG(__VA_ARGS__)
#endif

#pragma GCC optimize ("Os")

// All reading/writing of SRAM should be centralized here, except for IGM/DirSav/Patches.

#define SRAM_BASE_U8        ((volatile uint8_t *)(0x0E000000))
#define SRAM_BANK_SIZE      ( 64*1024)
#define SRAM_CHIP_SIZE      (128*1024)

// SuperChis maps SRAM bank separatedly (not shared with read/write bit)
#ifdef SUPERCHIS_IO
  #define SRAM_MAP_BANK(bank) sram_superchis_bank((bank))
#else
  #define SRAM_MAP_BANK(bank) set_supercard_mode(MAPPED_SDRAM, (bank) ? true : false, true)
#endif

// Writes data to SRAM, write may not cross a bank boundary.
void write_sram_buffer(const uint8_t *buffer, unsigned offset, unsigned len) {
  SRAM_MAP_BANK(offset / SRAM_BANK_SIZE);
  offset &= (SRAM_BANK_SIZE - 1);

  for (unsigned i = 0; i < len; i++)
    SRAM_BASE_U8[offset + i] = buffer[i];

  set_supercard_mode(MAPPED_SDRAM, true, true);
}

void read_sram_buffer(uint8_t *buffer, unsigned offset, unsigned len) {
  SRAM_MAP_BANK(offset / SRAM_BANK_SIZE);
  offset &= (SRAM_BANK_SIZE - 1);

  for (unsigned i = 0; i < len; i++)
    buffer[i] = SRAM_BASE_U8[offset + i];

  set_supercard_mode(MAPPED_SDRAM, true, true);
}

static bool directsave_config_valid(t_dirsave_config *config) {
  union {
    t_dirsave_config config;
    uint32_t words[DIRSAV_CFG_SIZE / sizeof(uint32_t)];
  } data;
  data.config = *config;
  if (data.config.magic != DIRSAV_CFG_MAGIC)
    return false;

  data.config.sd_mutex = 0;
  uint32_t checksum = 0;
  for (unsigned i = 0; i < DIRSAV_CFG_SIZE / sizeof(uint32_t); i++)
    checksum ^= data.words[i];
  return checksum == 0;
}

bool flush_pending_directsave_cache(void) {
  t_dirsave_flash_cache cache;
  read_sram_buffer((uint8_t*)&cache, DIRSAV_FLASH_CACHE_META_OFF, sizeof(cache));

  SAVE_DIAG("DS cache %08lx %lu %lu", (unsigned long)cache.magic,
            (unsigned long)cache.last_addr, (unsigned long)cache.dirty);

  if (cache.magic != DIRSAV_FLASH_CACHE_MAGIC)
    return true;

  if ((cache.magic ^ cache.last_addr ^ cache.dirty ^ cache.checksum) != 0 ||
      cache.dirty > 1) {
    SAVE_DIAG("DS cache metadata invalid");
    return false;
  }

  uint8_t invalid[sizeof(cache)];
  memset(invalid, 0xFF, sizeof(invalid));
  if (!cache.dirty) {
    write_sram_buffer(invalid, DIRSAV_FLASH_CACHE_META_OFF, sizeof(invalid));
    return true;
  }

  t_dirsave_config config;
  read_sram_buffer((uint8_t*)&config, SRAM_BANK_SIZE - sizeof(config), sizeof(config));
  if (!directsave_config_valid(&config) ||
      (config.memory_size != 512 && config.memory_size != 8*1024 &&
       config.memory_size != 64*1024 && config.memory_size != 128*1024) ||
      cache.last_addr >= config.memory_size) {
    SAVE_DIAG("DS config invalid %lu", (unsigned long)config.memory_size);
    return false;
  }

  uint32_t block = config.base_sector + cache.last_addr / 512;
  if (block < config.base_sector) {
    SAVE_DIAG("DS LBA overflow %lu %lu",
              (unsigned long)config.base_sector, (unsigned long)cache.last_addr);
    return false;
  }

  uint32_t data[512 / sizeof(uint32_t)];
  read_sram_buffer((uint8_t*)data, DIRSAV_FLASH_CACHE_DATA_OFF, sizeof(data));
  if (sdcard_write_blocks((uint8_t*)data, block, 1)) {
    SAVE_DIAG("DS write failed %lu %lu",
              (unsigned long)block, (unsigned long)cache.last_addr);
    return false;
  }

  write_sram_buffer(invalid, DIRSAV_FLASH_CACHE_META_OFF, sizeof(invalid));
  SAVE_DIAG("DS flushed %lu %lu",
            (unsigned long)block, (unsigned long)cache.last_addr);
  return true;
}

unsigned flush_pending_saves_before_reuse(void) {
  FRESULT result = f_stat(PENDING_SAVE_FILEPATH, NULL);
  if (result == FR_OK) {
    SAVE_DIAG("SRAM sentinel found");
    unsigned error = flush_pending_sram();
    if (error) {
      SAVE_DIAG("SRAM flush failed %u", error);
      return error;
    }
    if (f_unlink(PENDING_SAVE_FILEPATH) != FR_OK) {
      SAVE_DIAG("SRAM sentinel removal failed");
      return ERR_SAVE_FLUSH_WRITEFAIL;
    }
  } else if (result != FR_NO_FILE && result != FR_NO_PATH) {
    SAVE_DIAG("SRAM sentinel check failed %u", result);
    return ERR_SAVE_FLUSH_NOSENTINEL;
  }

  if (!flush_pending_directsave_cache()) {
    SAVE_DIAG("DS cache flush failed");
    return ERR_SAVE_FLUSH_WRITEFAIL;
  }

  return 0;
}

static bool load_save_sram_internal(const char *savefn, unsigned expected_size,
                                   bool require_exact_size) {
  if (flush_pending_saves_before_reuse())
    return false;

  FIL fd;
  FRESULT res = f_open(&fd, savefn, FA_READ);
  if (res != FR_OK)
    return false;

  if (require_exact_size && fd.obj.objsize != expected_size) {
    SAVE_DIAG("Save size mismatch %lu %u", (unsigned long)fd.obj.objsize,
              expected_size);
    f_close(&fd);
    return false;
  }

  // Proceed to load the file, up to 128KB
  erase_sram();

  uint8_t buf[4*1024];
  unsigned load_size = require_exact_size ? expected_size : SRAM_CHIP_SIZE;
  for (unsigned i = 0; i < load_size; i += sizeof(buf)) {
    unsigned request = MIN(sizeof(buf), load_size - i);
    UINT rdbytes = 0;
    if (FR_OK != f_read(&fd, buf, request, &rdbytes) ||
        (require_exact_size && rdbytes != request)) {
      f_close(&fd);
      return false;
    }

    write_sram_buffer(buf, i, rdbytes);
    set_supercard_mode(MAPPED_SDRAM, true, true);

    if (rdbytes < request)
      break;   // EOF
  }

  return f_close(&fd) == FR_OK;
}

bool load_save_sram(const char *savefn) {
  return load_save_sram_internal(savefn, SRAM_CHIP_SIZE, false);
}

static bool load_save_sram_exact(const char *savefn, unsigned expected_size) {
  return expected_size > 0 &&
         load_save_sram_internal(savefn, expected_size, true);
}

bool wipe_sav_file(const char *fn) {
  FIL fd;
  FRESULT res = f_open(&fd, fn, FA_WRITE | FA_CREATE_ALWAYS);
  if (res != FR_OK)
    return false;

  uint16_t tmpbuf[4096/2];
  dma_memset16(tmpbuf, 0xFFFF, sizeof(tmpbuf) / 2);

  for (unsigned i = 0; i < SRAM_CHIP_SIZE; i += sizeof(tmpbuf)) {
    UINT wrbytes = 0;
    res = f_write(&fd, tmpbuf, sizeof(tmpbuf), &wrbytes);
    if (res != FR_OK || wrbytes != sizeof(tmpbuf)) {
      f_close(&fd);
      return false;
    }
  }

  WRITE_LOG("Wiped save file: %s", fn);

  return f_close(&fd) == FR_OK;
}

static bool compare_save_sram(const char *fn);

bool write_save_sram(const char *fn) {
  FIL fd;
  FRESULT res = f_open(&fd, fn, FA_WRITE | FA_CREATE_ALWAYS);
  if (res != FR_OK)
    return false;

  for (unsigned i = 0; i < SRAM_CHIP_SIZE; i += 1024) {
    UINT wrbytes = 0;
    uint8_t tmpbuf[1024];
    // Read SRAM using byte access
    volatile uint8_t *sram_ptr = &SRAM_BASE_U8[i % SRAM_BANK_SIZE];
    unsigned bank = i / SRAM_BANK_SIZE;
    SRAM_MAP_BANK(bank);
    for (unsigned j = 0; j < 1024; j++)
      tmpbuf[j] = sram_ptr[j];
    set_supercard_mode(MAPPED_SDRAM, true, true);

    res = f_write(&fd, tmpbuf, sizeof(tmpbuf), &wrbytes);
    if (res != FR_OK || wrbytes != sizeof(tmpbuf)) {
      f_close(&fd);
      return false;
    }
  }

  if (f_close(&fd) != FR_OK)
    return false;

  return compare_save_sram(fn);
}

static bool compare_save_sram(const char *fn) {
  FIL fd;
  FRESULT res = f_open(&fd, fn, FA_READ);
  if (res != FR_OK)
    return false;

  if (fd.obj.objsize != SRAM_CHIP_SIZE) {
    SAVE_DIAG("Save verify size mismatch %lu",
              (unsigned long)fd.obj.objsize);
    f_close(&fd);
    return false;
  }

  bool mism = false;
  for (unsigned i = 0; i < SRAM_CHIP_SIZE && !mism; i += 1024) {
    UINT rdbytes = 0;
    uint8_t tmpbuf[1024];
    res = f_read(&fd, tmpbuf, sizeof(tmpbuf), &rdbytes);
    if (res != FR_OK || rdbytes != sizeof(tmpbuf)) {
      f_close(&fd);
      return false;
    }

    // Read SRAM and compare read values
    volatile uint8_t *sram_ptr = &SRAM_BASE_U8[i % SRAM_BANK_SIZE];
    unsigned bank = i / SRAM_BANK_SIZE;
    SRAM_MAP_BANK(bank);
    for (unsigned j = 0; j < 1024; j++)
      if (tmpbuf[j] != sram_ptr[j])
        mism = true;
    set_supercard_mode(MAPPED_SDRAM, true, true);
  }
  if (f_close(&fd) != FR_OK)
    return false;

  WRITE_LOG("Compared file '%s' to SRAM contents: %s", fn, mism ? "mismatch" : "identical");

  return !mism;
}

static bool savefile_missing(FRESULT result) {
  return result == FR_NO_FILE || result == FR_NO_PATH;
}

static bool remove_savefile_if_present(const char *fn) {
  FRESULT result = f_unlink(fn);
  if (result == FR_OK || savefile_missing(result))
    return true;

  WRITE_LOG("Could not remove save file '%s': %u", fn, result);
  return false;
}

static bool savefile_has_exact_size(const char *fn, unsigned expected_size) {
  FIL fd;
  if (f_open(&fd, fn, FA_READ) != FR_OK)
    return false;

  bool matches = fd.obj.objsize == expected_size;
  if (f_close(&fd) != FR_OK)
    matches = false;
  if (!matches)
    SAVE_DIAG("Save size mismatch %s %u", fn, expected_size);
  return matches;
}

// Performs file rotation. Assumes that a ".tmp.sav" file exists.
// - Unlink (N_backup+1) if present
// - Rename i to i+1
// - Rename .sav to .1.sav
// - Rename .tmp.sav to .sav
// - Unlink i-(N+1) if present
bool rotate_savefile(const char *templ_fn, unsigned max_backups) {
  char tmpfn[MAX_FN_LEN], dstfn[MAX_FN_LEN], srcfn[MAX_FN_LEN];

  WRITE_LOG("Rotating save file '%s' (#backups: %u)", templ_fn, max_backups);

  npf_snprintf(tmpfn, sizeof(tmpfn), "%s.tmp.sav", templ_fn);
  npf_snprintf(dstfn, sizeof(dstfn), "%s.sav", templ_fn);

  FILINFO info;
  FRESULT result = f_stat(tmpfn, &info);
  if (result != FR_OK) {
    WRITE_LOG("Could not find pending save '%s': %u", tmpfn, result);
    return false;
  }

  result = f_stat(dstfn, &info);
  if (savefile_missing(result)) {
    // A prior attempt may have moved the old save aside before promotion
    // failed. Retry promotion directly, preserving that backup until success.
    if (f_rename(tmpfn, dstfn) != FR_OK) {
      WRITE_LOG("Could not promote pending save '%s'", tmpfn);
      return false;
    }

    npf_snprintf(srcfn, sizeof(srcfn), "%s.%u.sav", templ_fn, max_backups+1);
    return remove_savefile_if_present(srcfn);
  }
  if (result != FR_OK) {
    WRITE_LOG("Could not check current save '%s': %u", dstfn, result);
    return false;
  }

  // f_rename does not replace existing destinations.
  npf_snprintf(srcfn, sizeof(srcfn), "%s.%u.sav", templ_fn, max_backups+1);
  if (!remove_savefile_if_present(srcfn))
    return false;

  for (unsigned i = max_backups; i >= 1; i--) {
    npf_snprintf(srcfn, sizeof(srcfn), "%s.%u.sav", templ_fn, i);
    npf_snprintf(dstfn, sizeof(dstfn), "%s.%u.sav", templ_fn, i+1);
    result = f_rename(srcfn, dstfn);
    if (result != FR_OK && !savefile_missing(result)) {
      WRITE_LOG("Could not rotate save backup '%s': %u", srcfn, result);
      return false;
    }
  }

  // Keep the current save as a recovery backup until the new file is promoted.
  npf_snprintf(dstfn, sizeof(dstfn), "%s.1.sav", templ_fn);
  npf_snprintf(srcfn, sizeof(srcfn), "%s.sav", templ_fn);
  result = f_rename(srcfn, dstfn);
  if (result != FR_OK) {
    WRITE_LOG("Could not preserve current save '%s': %u", srcfn, result);
    return false;
  }

  // Rename the pending file to the final name.
  npf_snprintf(dstfn, sizeof(dstfn), "%s.sav", templ_fn);
  result = f_rename(tmpfn, dstfn);
  if (result != FR_OK) {
    WRITE_LOG("Could not promote pending save '%s': %u", tmpfn, result);
    return false;
  }

  // Attempt to remove any overflowing backup file.
  npf_snprintf(srcfn, sizeof(srcfn), "%s.%u.sav", templ_fn, max_backups+1);
  return remove_savefile_if_present(srcfn);
}

// Performs a write to SD and rotates (renames) files as backup goes (see above).
bool write_save_sram_rotate(const char *templ_fn, unsigned max_backups) {
  char tmpfn[MAX_FN_LEN];
  if(strlen(templ_fn) + 8 >= MAX_FN_LEN) return false;
  strcpy(tmpfn, templ_fn);
  strcat(tmpfn, ".tmp.sav");
  if (!write_save_sram(tmpfn))
    return false;

  return rotate_savefile(templ_fn, max_backups);
}

bool write_save_sram_safe_overwrite(const char *templ_fn) {
  char tmpfn[MAX_FN_LEN], finalfn[MAX_FN_LEN];
  if(strlen(templ_fn) + 8 >= MAX_FN_LEN) return false;
  strcpy(tmpfn, templ_fn);
  strcat(tmpfn, ".tmp.sav");
  if (!write_save_sram(tmpfn))
    return false;

  strcpy(finalfn, templ_fn);
  strcat(finalfn, ".sav");

  // No way to do this atomic/safe, this is the closest probably :P
  f_unlink(finalfn);
  /* A failed rename must not report success (callers branch on this
     for the saved/failed popup and the .tmp.sav would be stranded). */
  if(f_rename(tmpfn, finalfn) != FR_OK)
    return false;

  return true;
}

// Writes a save game from SRAM using a pending file sentinel as input.
unsigned flush_pending_sram() {
  FIL fd;
  FRESULT res = f_open(&fd, PENDING_SAVE_FILEPATH, FA_READ);
  if (res != FR_OK)
    return ERR_SAVE_FLUSH_NOSENTINEL;

  // The file contains the save filename template, plus options.
  UINT rdbytes = 0;
  char content[512];
  if (FR_OK != f_read(&fd, content, sizeof(content) - 1, &rdbytes)) {
    f_close(&fd);
    return ERR_SAVE_FLUSH_NOSENTINEL;
  }
  content[rdbytes] = 0;
  if (f_close(&fd) != FR_OK) {
    SAVE_DIAG("SRAM sentinel close failed");
    return ERR_SAVE_FLUSH_NOSENTINEL;
  }

  // Separate options using NULL.
  unsigned l = strlen(content);
  for (unsigned i = 0; i < l; i++)
    if (content[i] == '\n')
      content[i] = 0;

  // Extract the filename and options
  const char *savefn = content;
  const char *bkpn = NULL;
  for (unsigned i = strlen(content) + 1; i < l + 1; ) {
    if (!strncmp(&content[i], "backup_count=", 13))
      bkpn = &content[i + 13];
    i += strlen(&content[i]) + 1;
  }

  // Parse options.
  unsigned backup_num = 0;
  if (bkpn)
    backup_num = parseuint(bkpn);

  // Validate the filename! Should start with "/". Let the FatFS check it too.
  if (savefn[0] != '/')
    return ERR_SAVE_FLUSH_NOSENTINEL;

  // Check if the save file exists and contains the same data.
  {
    char tmpfn[MAX_FN_LEN];
    if(strlen(savefn) + 4 >= MAX_FN_LEN) return ERR_SAVE_CANTWRITE;
    strcpy(tmpfn, savefn);
    strcat(tmpfn, ".sav");
    // Do not write nor rotate backups if the SRAM did not change!
    if (compare_save_sram(tmpfn))
      return 0;
  }

  // Create the base dir (since in some cases like /SAVES/ it won't exist).
  create_basepath(savefn);

  // Use the rotate function to ensure we write this properly.
  if (!write_save_sram_rotate(savefn, backup_num))
    return ERR_SAVE_FLUSH_WRITEFAIL;

  return 0;
}

// Writes/Clears a sentinel file to indicate that SRAM must be dumped and
// stored during the next boot, to preserve the current game save storage.
// The file contains one or more lines: filename template (without .sav),
// options (ie. backup_count=N)
bool program_sram_dump(const char *save_filename, unsigned backup_cnt) {
  if (!save_filename) {
    if (check_file_exists(PENDING_SAVE_FILEPATH)) {
      if (FR_OK != f_unlink(PENDING_SAVE_FILEPATH))
        return false;
    }
  } else {
    // Create the directory (just in case it doesn't exist)
    f_mkdir(SUPERFW_DIR);

    // Write filename along with backup count.
    char content[512];
    npf_snprintf(content, sizeof(content), "%s\nbackup_count=%u", save_filename, backup_cnt);

    FIL fd;
    if (FR_OK != f_open(&fd, PENDING_SAVE_FILEPATH, FA_WRITE | FA_CREATE_ALWAYS))
      return false;
    UINT wrbytes;
    FRESULT res = f_write(&fd, content, strlen(content), &wrbytes);
    f_close(&fd);

    return FR_OK == res && wrbytes == strlen(content);
  }
  return true;
}

// Erases the SRAM (using ones since it seems to be the most common mem type)
void erase_sram() {
  WRITE_LOG("Erasing SRAM");

  // Erase both 64KB banks (ensure we leave on bank 1, for write-enable)
  for (unsigned bankn = 0; bankn < 2; bankn++) {
    SRAM_MAP_BANK(bankn);
    for (unsigned i = 0; i < SRAM_BANK_SIZE; i++)
      SRAM_BASE_U8[i] = 0xFF;
  }
  set_supercard_mode(MAPPED_SDRAM, true, true);
}

bool file_is_contiguous(const char *fn, LBA_t *lba) {
  FIL fd;
  if (FR_OK != f_open(&fd, fn, FA_READ))
    return false;

  int iscont = 0;
  if (FR_OK != test_contiguous_file(&fd, &iscont)) {
    f_close(&fd);
    return false;
  }

  if (iscont) {
    LBA_t lbaoff = fd.obj.fs->database + fd.obj.fs->csize * (fd.obj.sclust - 2);
    if (lba)
      *lba = lbaoff;
    WRITE_LOG("File '%s' is contiguous with LBA %u", fn, lbaoff);
  } else {
    WRITE_LOG("File '%s' is non-contiguous", fn);
  }

  f_close(&fd);
  return iscont;
}

// Creates a copy, or an empty FF file (contiguous)
bool copy_save_contiguous_file(const char *fn, const char *dest, unsigned size,
                               bool require_exact_source) {
  // Ensure the out path exists, create it!
  create_basepath(dest);

  FIL foutput;
  if (FR_OK != f_open(&foutput, dest, FA_WRITE | FA_CREATE_ALWAYS))
    return false;

  if (FR_OK != f_expand(&foutput, size, 1)) {
    f_close(&foutput);
    return false;
  }

  uint8_t buffer[1024*2];
  if (fn) {
    // File copy, block by block. Pad to "size" with ones.
    FIL finput;
    if (FR_OK != f_open(&finput, fn, FA_READ)) {
      f_close(&foutput);
      return false;
    }

    if (require_exact_source && f_size(&finput) != size) {
      f_close(&finput);
      f_close(&foutput);
      return false;
    }

    for (unsigned i = 0; i < size; i += sizeof(buffer)) {
      UINT rdbytes;
      unsigned toread = MIN(sizeof(buffer), size - i);
      if (FR_OK != f_read(&finput, buffer, toread, &rdbytes) ||
          (require_exact_source && rdbytes != toread)) {
        f_close(&foutput);
        f_close(&finput);
        return false;
      }

      // Pad or clear the buffer if the input file wasn't enough!
      if (rdbytes < sizeof(buffer))
        memset(&buffer[rdbytes], 0xFF, sizeof(buffer) - rdbytes);

      UINT wrbytes;
      unsigned towrite = MIN(sizeof(buffer), size - i);
      if (FR_OK != f_write(&foutput, buffer, towrite, &wrbytes) || wrbytes != towrite) {
        f_close(&foutput);
        f_close(&finput);
        return false;
      }
    }

    FRESULT output_close = f_close(&foutput);
    FRESULT input_close = f_close(&finput);
    if (output_close != FR_OK || input_close != FR_OK)
      return false;
  } else {
    // Just write some empty data!
    memset(buffer, 0xFF, sizeof(buffer));

    for (unsigned i = 0; i < size; i += sizeof(buffer)) {
      UINT wrbytes;
      unsigned towrite = MIN(sizeof(buffer), size - i);
      if (FR_OK != f_write(&foutput, buffer, towrite, &wrbytes) || wrbytes != towrite) {
        f_close(&foutput);
        return false;
      }
    }
    if (f_close(&foutput) != FR_OK)
      return false;
  }

  return true;
}

static bool compare_save_files_exact(const char *first, const char *second,
                                     unsigned size) {
  FIL a, b;
  if (f_open(&a, first, FA_READ) != FR_OK)
    return false;
  if (f_open(&b, second, FA_READ) != FR_OK) {
    f_close(&a);
    return false;
  }

  bool identical = f_size(&a) == size && f_size(&b) == size;
  uint8_t a_buffer[512], b_buffer[512];
  for (unsigned offset = 0; identical && offset < size; offset += sizeof(a_buffer)) {
    unsigned request = MIN(sizeof(a_buffer), size - offset);
    UINT a_read = 0, b_read = 0;
    if (f_read(&a, a_buffer, request, &a_read) != FR_OK || a_read != request ||
        f_read(&b, b_buffer, request, &b_read) != FR_OK || b_read != request ||
        memcmp(a_buffer, b_buffer, request))
      identical = false;
  }

  FRESULT a_close = f_close(&a);
  FRESULT b_close = f_close(&b);
  return identical && a_close == FR_OK && b_close == FR_OK;
}

static NOINLINE
unsigned prepare_sram_based_savegame_internal(t_sram_load_policy loadp,
                                              t_sram_save_policy savep,
                                              const char *savefn,
                                              unsigned expected_save_size) {
  SAVE_DIAG("Preparing SRAM-based save game. LdPol: %d SvPol: %d Save file: '%s'",
            loadp, savep, savefn);

  if (flush_pending_saves_before_reuse())
    return ERR_SAVE_CANTWRITE;

  // Clear the SRAM before loading any data (avoid random garbage!), unless in manual mode ofc.
  if (loadp != SaveLoadDisable)
    erase_sram();

  // Process the loading part first:
  if (loadp == SaveLoadSav) {
    bool loaded = expected_save_size ?
      load_save_sram_exact(savefn, expected_save_size) :
      load_save_sram(savefn);
    if (!loaded)
      return ERR_SAVE_BADSAVE;
  }

  // Now proceed to program / de-program the saving on reboot aspect.
  if (savep == SaveReboot) {
    // Program auto-save on reboot, write basename to the config file
    char savetmpl[MAX_FN_LEN];
    strcpy(savetmpl, savefn);
    replace_extension(savetmpl, "");
    if (!program_sram_dump(savetmpl, backup_sram_default))
      return ERR_SAVE_CANTWRITE;
  }
  else { /* Save disabled */
    if (!program_sram_dump(NULL, 0))   // Remove sentinel file, no save on reboot.
      return ERR_SAVE_CANTWRITE;
  }

  return 0;
}

NOINLINE
unsigned prepare_sram_based_savegame(t_sram_load_policy loadp,
                                     t_sram_save_policy savep,
                                     const char *savefn) {
  return prepare_sram_based_savegame_internal(loadp, savep, savefn, 0);
}

NOINLINE
unsigned prepare_savegame(t_sram_load_policy loadp, t_sram_save_policy savep, EnumSavetype stype, t_dirsave_info *dsinfo, const char *savefn) {

  // Ensure the main superfw dir exists
  f_mkdir(SUPERFW_DIR);

  SAVE_DIAG("Preparing save game. LdPol: %d SvPol: %d SavType: %d Uses DirSav: %d Save file: '%s'",
            loadp, savep, stype, dsinfo ? 1 : 0, savefn);

  // Branch on the two main saving modes: DirectSave and SRAM-based saving.
  if (savep == SaveDirect) {
    if (loadp == SaveLoadDisable)
      return ERR_SAVE_BADARG;         // This option is invalid, this should never happen.

    if (flush_pending_saves_before_reuse())
      return ERR_SAVE_CANTWRITE;

    if (loadp == SaveLoadSav && stype == SaveTypeFlash1024K &&
        !savefile_has_exact_size(savefn, SRAM_CHIP_SIZE))
      return ERR_SAVE_BADSAVE;

    if (!program_sram_dump(NULL, 0))   // Remove sentinel file, no save on reboot!
      return ERR_SAVE_CANTWRITE;

    unsigned ssize = savetype_size(stype);
    dsinfo->save_size = ssize;
    // Proceed to perform a backup of the save file if necessary. We rewrite the save
    // in any case. That way we can do backup rotation, and we guarantee it's contiguous.
    // If backups are disabled and the file was already contiguous, we do some unnecessary work.

    char tmpfilen[MAX_FN_LEN];
    strcpy(tmpfilen, savefn);
    replace_extension(tmpfilen, ".tmp.sav");

    if (loadp == SaveLoadReset) {
      if (!copy_save_contiguous_file(NULL, tmpfilen, ssize, false))
        return ERR_SAVE_CANTWRITE;
    } else {
      bool exact_source = stype == SaveTypeFlash1024K;
      if (!copy_save_contiguous_file(savefn, tmpfilen, ssize, exact_source))
        return ERR_SAVE_CANTWRITE;
      if (exact_source && !compare_save_files_exact(savefn, tmpfilen, ssize))
        return ERR_SAVE_CANTWRITE;
    }

    // Proceed to rotate (if at all) the backup.
    strcpy(tmpfilen, savefn);
    replace_extension(tmpfilen, "");
    if (!rotate_savefile(tmpfilen, backup_sram_default))
      return ERR_SAVE_CANTWRITE;

    // Clear SRAM (since config bits are also stored there)
    erase_sram();

    // For EEPROM based DirSave we only flush, so the save needs to be loaded
    if (stype == SaveTypeEEPROM4K || stype == SaveTypeEEPROM64K) {
      // Proceed to load the current save, to SRAM. Or clear it all if necessary.
      if (loadp == SaveLoadSav) {
        if (!load_save_sram(savefn))
          return ERR_SAVE_BADSAVE;
      }
    }

    // Proceed with the saving magic. Validate that the file is contiguous to ensure
    // we do not bork the FAT partition (even tho we know it is!). Calculate the LBA
    // and return it along with the save size.
    LBA_t lba;
    if (!file_is_contiguous(savefn, &lba))
      return ERR_SAVE_CANTALLOC;

    dsinfo->sector_lba = lba;
  } else {
    // SRAM-based (on reboot/manual) saving!
    unsigned expected_size =
      stype == SaveTypeFlash1024K ? SRAM_CHIP_SIZE : 0;
    return prepare_sram_based_savegame_internal(loadp, savep, savefn,
                                                expected_size);
  }

  return 0;
}

