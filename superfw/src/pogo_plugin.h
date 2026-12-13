/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef DSSMM_POGO_PLUGIN_H
#define DSSMM_POGO_PLUGIN_H
#include <stdbool.h>
#include <stdint.h>
/* Portable Pogoshell ABI, independently implemented from the format used by
 * DSSMM/DS Style on EZ-FLASH. No EZ-FLASH storage protocol is used. */
/* Recognized FluBBa ARM startup: retain safe SuperCard ROM wait states. */
bool pogo_fix_waitcnt(uint32_t *data,uint32_t size);
bool pogo_plugin_candidate_path(char *path, const char *ext, unsigned i);
#define POGO_PAYLOAD_LIMIT (14u*1024*1024)
bool pogo_layout(uint32_t plugin_size, uint32_t file_size,
                 uint32_t *file_offset, uint32_t *table_offset);
/* Plugin-only layout used when the game does not fit the appended
 * layout: the caller passes file_size 0 in the ABI arguments (the file
 * name strings are still provided), so storage-capable plugins can
 * open the named file themselves instead of failing the launch. */
bool pogo_layout_plugin_only(uint32_t plugin_size,
                             uint32_t *file_offset, uint32_t *table_offset);
bool pogo_ram_valid(const uint8_t *data, uint32_t size, unsigned mode);
void pogo_arguments(uint32_t ram[24], uint32_t table[22], const char *plugin,
                    const char *filename, uint32_t file_offset,
                    uint32_t file_size, uint32_t table_offset);
#define POGO_RETURN_BACKUP 0x09800000u
#define POGO_RETURN_STUB 0x09a00000u
bool pogo_return_available(const uint32_t *backup,const uint32_t *stub,uint32_t version,uint32_t limit);
unsigned pogo_unpack16(const uint8_t *data,uint32_t size,uint16_t *out);
unsigned pogo_adapt_image(uint32_t *image,uint32_t size,uint32_t return_address);
#endif
