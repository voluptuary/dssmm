/*
 * Copyright (C) 2025 David Guillen Fandos <david@davidgf.net>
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

// Support for various GBA emulators that require some minimal header/rom list.

#include <string.h>

#include "emu.h"
#include "util.h"
#include "config.h"
#include "fatfs/ff.h"

#pragma GCC optimize ("Os")

/* PocketNES is served through the portable PogoShell loader (bundled
   PNES payload): the pogo.gba build reads its ROM address from the
   PogoShell ABI block, which the native header path never writes, so
   native loading can only present a black screen. A user file named
   nes.* in /SYSTEM/PLUG still wins in the portable probe. */
const t_emu_loader nes_loaders[] = {
  { NULL, NULL },
};

/* S8GBA RomHeader (pogo.gba build): the payload's legacy scan accepts
   this 64-byte header appended after the plugin image. */
typedef struct {
  uint32_t ident;
  uint32_t filesize;
  uint32_t flags;
  uint32_t spritefollow;
  uint8_t bios;
  uint8_t reserved[15];
  char name[32];
} t_s8gba_header;
_Static_assert(sizeof(t_s8gba_header)<=EMU_HEADER_MAX_BYTES,"Native emulator header exceeds RAM staging");

unsigned s8gba_header(uint8_t *buffer, const char *fn, unsigned fs) {
  // Copy the base filename into the name buffer
  t_s8gba_header hdr;
  const char *bname = file_basename(fn);
  const char *ext = find_extension(fn);

  memset(&hdr, 0, sizeof(hdr));
  strbcpy(hdr.name,bname,sizeof(hdr.name));
  hdr.filesize = fs;
  hdr.ident = 0x1A534D53;   // SMS + 0x1A (little endian), S8GBA SMSID
  if (ext && !strcasecmp(ext, "gg"))
    hdr.flags = 1u << 2;    // GG_MODE
  else if (ext && !strcasecmp(ext, "sg"))
    hdr.flags = 1u << 3;    // SG_MODE
  else if (ext && !strcasecmp(ext, "sc"))
    hdr.flags = 1u << 4;    // SC_MODE
  else if (ext && !strcasecmp(ext, "col"))
    hdr.flags = 1u << 8;    // COL_MODE
  {
    /* Japan flag from the basename only (a "(j)" directory earlier in the
       path must not mislabel a USA ROM), case-insensitive. */
    const char *base = strrchr(fn, '/');
    const char *p;
    base = base ? base + 1 : fn;
    for (p = base; p[0] && p[1] && p[2]; p++) {
      if (p[0] == '(' && (p[1] == 'j' || p[1] == 'J') && p[2] == ')') {
        hdr.flags |= 1u << 1;   // COUNTRY (Japan)
        break;
      }
    }
  }
  memcpy32(buffer, &hdr, sizeof(hdr));

  return sizeof(hdr);
}

typedef struct {
  uint8_t rid;
  uint8_t pad1[5];
  uint8_t flags;
  uint8_t pad2;
  uint8_t ggmode;
  uint8_t pad3[3];
  char title[28];
} t_drsms_header;

static unsigned drsms_header(uint8_t *buffer, const char *fn, unsigned fs, uint8_t mode) {
  t_drsms_header hdr = {
    .rid = 1,
    .pad1 = {0},
    .flags = 0,
    .pad2 = 0,
    .ggmode = mode,
    .pad3 = {0},
  };
  // Copy the base filename into the name buffer
  const char *bname = file_basename(fn);

  strbcpy(hdr.title,bname,sizeof(hdr.title));
  memcpy32(buffer, &hdr, sizeof(hdr));

  return sizeof(hdr);
}

unsigned drsms_header_gg(uint8_t *buffer, const char *fn, unsigned fs) {
  return drsms_header(buffer, fn, fs, 1);
}

unsigned drsms_header_sms(uint8_t *buffer, const char *fn, unsigned fs) {
  return drsms_header(buffer, fn, fs, 0);
}

const t_emu_loader sms_loaders[] = {
  { "drsms", drsms_header_sms },
  { "s8gba", s8gba_header },
  { "vfs:S8GB", s8gba_header },
  { NULL, NULL },
};

const t_emu_loader gg_loaders[] = {
  { "drsms", drsms_header_gg },
  { "s8gba", s8gba_header },
  { "vfs:S8GB", s8gba_header },
  { NULL, NULL },
};

const t_emu_loader sg_loaders[] = {
  { "s8gba", s8gba_header },
  { "vfs:S8GB", s8gba_header },
  { NULL, NULL },
};

const t_emu_loader sc_loaders[] = {
  { "s8gba", s8gba_header },
  { "vfs:S8GB", s8gba_header },
  { NULL, NULL },
};

const t_emu_loader col_loaders[] = {
  { "s8gba", s8gba_header },
  { "vfs:S8GB", s8gba_header },
  { NULL, NULL },
};


typedef struct {
  uint32_t ident;
  uint32_t romsize;
  uint32_t flags;
  uint32_t undef;
  uint8_t isbios;
  uint8_t padding[15];
  char title[32];
} t_ngpgba_header;
_Static_assert(sizeof(t_ngpgba_header)<=EMU_HEADER_MAX_BYTES,"Native emulator header exceeds RAM staging");

unsigned ngpgba_header(uint8_t *buffer, const char *fn, unsigned fs) {
  // Copy the base filename into the name buffer
  t_ngpgba_header hdr;
  const char *bname = file_basename(fn);

  memset(&hdr, 0, sizeof(hdr));
  strbcpy(hdr.title,bname,sizeof(hdr.title));
  hdr.romsize = fs;
  hdr.ident = 0x1A50474E;   // PGN + 0x1A (little endian)
  memcpy32(buffer, &hdr, sizeof(hdr));

  return sizeof(hdr);
}

const t_emu_loader ngc_loaders[] = {
  { "ngpgba", ngpgba_header },
  { "vfs:NGPG", ngpgba_header },
  { NULL, NULL },
};

typedef struct {
  char title[32];
  uint32_t romsize;
  uint32_t flags;
  uint32_t spriteflags;
  uint32_t padding;
  // Fake header pretending to pass as a NES ROM
  uint32_t nes_sig;
  char padding2[12];
} t_pceadvance_header;
_Static_assert(sizeof(t_pceadvance_header)<=EMU_HEADER_MAX_BYTES,"Native emulator header exceeds RAM staging");

unsigned pceadvance_header(uint8_t *buffer, const char *fn, unsigned fs) {
  // Probably some bad copy paste made them parse the ROM as a NES ROM.
  // We add a "fake" header to the ROM.
  t_pceadvance_header hdr = {
    .title = "",
    .romsize = fs + 16,
    .flags = 0x4,            // Should be zero for Japanese ROMs? They work anyway?
    .spriteflags = 0,
    .padding = 0,
    .nes_sig = 0x1A53454E,
    .padding2 = "@          ",
  };
  // Copy the base filename into the name buffer
  const char *bname = file_basename(fn);
  strbcpy(hdr.title,bname,sizeof(hdr.title));

  memcpy32(buffer, &hdr, sizeof(hdr));
  return sizeof(hdr);
}

const t_emu_loader pce_loaders[] = {
  { "pceadvance", pceadvance_header },
  { NULL, NULL },
};

const t_emu_loader gbc_loaders[] = {
  { "gbc-emu", NULL },
  { "vfs:GCEM", NULL },
  { NULL, NULL },
};

const t_emu_loader a26_loaders[] = {
  { NULL, NULL },
};

const t_emu_loader agv_loaders[] = {
  { NULL, NULL },
};

const t_emu_loader img_loaders[] = {
  { NULL, NULL },
};

/* GBAmp3 is portable-only (bundled MP3G asset or PLUG/mp3.gba). */
const t_emu_loader mp3_loaders[] = {
  { NULL, NULL },
};

const t_emu_loader pogo_plugin_loader = { "pogo:", NULL };

// Emulator loader table. Add entries here!

const t_emu_platform emu_platforms[] = {
  {"gb",  gbc_loaders},
  {"gbc", gbc_loaders},
  {"nes", nes_loaders},
  {"sms", sms_loaders},
  {"gg",  gg_loaders},
  {"sg",  sg_loaders},
  {"sc",  sc_loaders},
  {"col", col_loaders},
  {"ngp", ngc_loaders},
  {"ngc", ngc_loaders},
  {"pce", pce_loaders},
  {"a26", a26_loaders},
  {"agv", agv_loaders},
  {"jpg", img_loaders},
  {"jpeg", img_loaders},
  {"png", img_loaders},
  {"gif", img_loaders},
  {"bmp", img_loaders},
  {"mp3", mp3_loaders},
  {NULL, NULL},        // End marker!
};

const t_emu_loader * get_emu_info(const char *ext) {
  for (unsigned i = 0; emu_platforms[i].extension; i++)
    if (!strcasecmp(ext, emu_platforms[i].extension))
      return emu_platforms[i].loaders;

  return NULL;
}



const char *pogo_plugin_extension(const char *filename) {
  const char *ext=find_extension(filename);
  return ext && !strcasecmp(ext,"gg")?"sms":ext;
}

/* The basename is the ROM extension, matching the DE plugin convention. */
bool find_pogo_plugin(const char *filename,char path[64]) {
  const char *ext=pogo_plugin_extension(filename);
  if(!ext || !*ext || strlen(ext)>16)return false;
  const char *suffixes[]={".bin",".gba",".mb",".mbz"};
  for(unsigned i=0;i<4;i++) {
    strcpy(path,EMULATORS_PATH);char *p=path+strlen(path);
    for(const char *e=ext;*e;e++)*p++=(*e>='A'&&*e<='Z')?*e+32:*e;
    strcpy(p,suffixes[i]);FILINFO info;
    if(f_stat(path,&info)==FR_OK && !(info.fattrib&AM_DIR))return true;
  }
  return false;
}
