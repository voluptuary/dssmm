#define _GNU_SOURCE
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>

#include "posix-fatfs-fixture.h"
#include "common.h"
#include "directsave.h"
#include "save.h"
#include "settings.h"
#include "supercard_driver.h"
#include "util.h"

#define SRAM_ADDRESS 0x0E000000u
#define SRAM_WINDOW_SIZE (16u * 1024u * 1024u)
#define SAVE_BASE_SECTOR 4096u
#define SAVE_SIZE (128u * 1024u)

static uint8_t flash_image[SAVE_SIZE];
static bool fail_next_write;
static unsigned write_count;
uint8_t backup_sram_default;

void create_basepath(const char *filename) {
  (void)filename;
}

bool check_file_exists(const char *filename) {
  return f_stat(filename, NULL) == FR_OK;
}

unsigned parseuint(const char *text) {
  return (unsigned)strtoul(text, NULL, 10);
}

void replace_extension(char *filename, const char *new_extension) {
  char *slash = strrchr(filename, '/');
  char *dot = strrchr(filename, '.');
  if (!dot || (slash && dot < slash))
    dot = filename + strlen(filename);
  strcpy(dot, new_extension);
}

int ds_write_byte_flash(uint32_t offset, uint8_t value);
int ds_read_flash(uint8_t *buffer, uint32_t offset, uint32_t bytecount);

uint32_t base_sector(void) {
  return SAVE_BASE_SECTOR;
}

uint32_t get_memory_size(void) {
  return SAVE_SIZE;
}

void set_supercard_mode(unsigned mapped_area, bool write_access, bool sdcard_interface) {
  (void)mapped_area;
  (void)write_access;
  (void)sdcard_interface;
}

void sram_superchis_bank(unsigned bankn) {
  (void)bankn;
}

unsigned sdcard_read_blocks(uint8_t *buffer, uint32_t blocknum, unsigned blkcnt) {
  if (blocknum < SAVE_BASE_SECTOR ||
      blkcnt > SAVE_SIZE / 512 ||
      blocknum - SAVE_BASE_SECTOR > SAVE_SIZE / 512 - blkcnt)
    return 1;
  memcpy(buffer, flash_image + (blocknum - SAVE_BASE_SECTOR) * 512, blkcnt * 512);
  return 0;
}

unsigned sdcard_write_blocks(const uint8_t *buffer, uint32_t blocknum, unsigned blkcnt) {
  if (fail_next_write) {
    fail_next_write = false;
    return 1;
  }
  if (blocknum < SAVE_BASE_SECTOR ||
      blkcnt > SAVE_SIZE / 512 ||
      blocknum - SAVE_BASE_SECTOR > SAVE_SIZE / 512 - blkcnt)
    return 1;
  memcpy(flash_image + (blocknum - SAVE_BASE_SECTOR) * 512, buffer, blkcnt * 512);
  write_count++;
  return 0;
}

static void set_directsave_config(void) {
  union {
    t_dirsave_config config;
    uint32_t words[DIRSAV_CFG_SIZE / sizeof(uint32_t)];
  } data = {
    .config = {
      .magic = DIRSAV_CFG_MAGIC,
      .nrandom = 0x12345678,
      .memory_size = SAVE_SIZE,
      .base_sector = SAVE_BASE_SECTOR,
      .drv_rca = 0x1234,
      .drv_issdhc = 1,
      .sd_mutex = 0
    }
  };
  uint32_t checksum = 0;
  for (unsigned i = 0; i < DIRSAV_CFG_SIZE / sizeof(uint32_t); i++)
    checksum ^= data.words[i];
  data.config.checksum = checksum;

  memcpy((void*)(SRAM_ADDRESS + 64u * 1024u - sizeof(data.config)),
         &data.config, sizeof(data.config));
  memcpy((void*)(0x0F000000u - sizeof(data.config)),
         &data.config, sizeof(data.config));
}

static t_dirsave_flash_cache *cache_metadata(void) {
  return (t_dirsave_flash_cache*)(SRAM_ADDRESS + DIRSAV_FLASH_CACHE_META_OFF);
}

static void write_sequential_bytes(uint32_t first, const uint8_t *bytes, unsigned count) {
  for (unsigned i = 0; i < count; i++)
    assert(ds_write_byte_flash(first + i, bytes[i]) == 0);
}

int main(void) {
  void *memory = mmap((void*)SRAM_ADDRESS, SRAM_WINDOW_SIZE,
                      PROT_READ | PROT_WRITE,
                      MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE,
                      -1, 0);
  assert(memory == (void*)SRAM_ADDRESS);
  memset(memory, 0xFF, SRAM_WINDOW_SIZE);
  memset(flash_image, 0xFF, sizeof(flash_image));
  set_directsave_config();

  char temp[] = "/tmp/dssmm-directsave-cache-XXXXXX";
  assert(mkdtemp(temp));
  strcpy(root, temp);
  char system_dir[1024];
  path(system_dir, "/SYSTEM");
  assert(mkdir(system_dir, 0700) == 0);
  write_file("/SYSTEM/fixture", "fixture");

  const uint8_t first_write[] = { 0xA1 };
  write_sequential_bytes(7, first_write, sizeof(first_write));
  assert(flash_image[7] == 0xA1);
  assert(cache_metadata()->dirty == 0);

  const uint8_t deferred_write[] = { 0xB2 };
  write_sequential_bytes(8, deferred_write, sizeof(deferred_write));
  assert(cache_metadata()->dirty == 1);
  assert(flash_image[8] == 0xFF);

  unsigned writes_before_flush = write_count;
  assert(flush_pending_directsave_cache());
  assert(flash_image[8] == 0xB2);
  assert(write_count == writes_before_flush + 1);
  assert(cache_metadata()->magic == 0xFFFFFFFF);
  assert(flush_pending_directsave_cache());
  assert(write_count == writes_before_flush + 1);

  const uint8_t evict_write[] = { 0xA7, 0xB8 };
  write_sequential_bytes(20, evict_write, sizeof(evict_write));
  fail_next_write = true;
  uint8_t readback;
  assert(ds_read_flash(&readback, 0, 1) == -1);
  assert(cache_metadata()->dirty == 1);
  assert(flash_image[21] == 0xFF);
  assert(flush_pending_directsave_cache());
  assert(flash_image[20] == 0xA7 && flash_image[21] == 0xB8);

  fail_next_write = true;
  assert(ds_write_byte_flash(30, 0xC9) == -1);
  assert(cache_metadata()->dirty == 1);
  assert(flush_pending_directsave_cache());
  assert(flash_image[30] == 0xC9);

  const uint8_t recover_write[] = { 0xC3, 0xD4 };
  write_sequential_bytes(9, recover_write, sizeof(recover_write));
  assert(cache_metadata()->dirty == 1);
  fail_next_write = true;
  assert(!flush_pending_directsave_cache());
  assert(cache_metadata()->dirty == 1);
  assert(flash_image[10] == 0xFF);
  assert(flush_pending_directsave_cache());
  assert(flash_image[9] == 0xC3 && flash_image[10] == 0xD4);

  const uint8_t invalid_config_write[] = { 0xE5, 0xF6 };
  write_sequential_bytes(11, invalid_config_write, sizeof(invalid_config_write));
  assert(cache_metadata()->dirty == 1);
  uint8_t *config = (uint8_t*)(SRAM_ADDRESS + 64u * 1024u -
                               sizeof(t_dirsave_config));
  uint8_t saved_checksum = config[offsetof(t_dirsave_config, checksum)];
  config[offsetof(t_dirsave_config, checksum)] ^= 1;
  assert(!flush_pending_directsave_cache());
  assert(cache_metadata()->dirty == 1);
  config[offsetof(t_dirsave_config, checksum)] = saved_checksum;
  assert(flush_pending_directsave_cache());
  assert(flash_image[11] == 0xE5 && flash_image[12] == 0xF6);

  assert(program_sram_dump("/SYSTEM/Plugin", 0));
  memset(memory, 0x33, 64u * 1024u);
  assert(prepare_sram_based_savegame(SaveLoadReset, SaveReboot,
                                     "/SYSTEM/Next.sav") == 0);
  char saved_data[64];
  assert(read_file("/SYSTEM/Plugin.sav", saved_data, sizeof(saved_data)) > 0);
  assert((uint8_t)saved_data[0] == 0x33);
  char pending[128];
  assert(read_file(PENDING_SAVE_FILEPATH, pending, sizeof(pending)) > 0);
  assert(!strcmp(pending, "/SYSTEM/Next\nbackup_count=0"));

  assert(program_sram_dump("/SYSTEM/Retry", 0));
  memset(memory, 0x55, 64u * 1024u);
  short_write = 1;
  assert(flush_pending_saves_before_reuse() == ERR_SAVE_FLUSH_WRITEFAIL);
  assert(f_stat(PENDING_SAVE_FILEPATH, NULL) == FR_OK);
  short_write = 0;
  assert(flush_pending_saves_before_reuse() == 0);
  assert(f_stat(PENDING_SAVE_FILEPATH, NULL) == FR_NO_FILE);

  assert(munmap(memory, SRAM_WINDOW_SIZE) == 0);
  const char *files[] = {
    "/SYSTEM/fixture", "/SYSTEM/Plugin.sav", "/SYSTEM/Next.sav",
    "/SYSTEM/Retry.sav", "/SYSTEM/pending-save.txt"
  };
  for (unsigned i = 0; i < sizeof(files) / sizeof(files[0]); i++) {
    char filename[1024];
    path(filename, files[i]);
    unlink(filename);
  }
  assert(rmdir(system_dir) == 0);
  assert(rmdir(root) == 0);
  puts("Deferred DirectSave writes and pending SRAM saves flush before SRAM reuse.");
  return 0;
}
