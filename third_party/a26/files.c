/*****************************************************************************

   This file is part of Virtual VCS, the Atari 2600 Emulator
   ===================================================

   Copyright 1996 Daniel Boris. For contributions see the file CREDITS.

   This software is distributed under the terms of the GNU General Public
   License. This is free software with ABSOLUTELY NO WARRANTY.

   See the file COPYING for Details.

******************************************************************************/
/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Experimental 2/4 KiB and standard F8/F6 input through the kernel's Pogoshell ABI. */
#include <stdint.h>
#include <string.h>
#include "types.h"
#include "vmachine.h"
#include "resource.h"

/* ROM size in bytes (2048/4096/8192/16384/32768) as loaded by loadCart().
   Scheme is inferred from size alone (the kernel ABI carries no scheme
   metadata): 32K=F4 (bank 5), 16K=F6 (1), 8K=F8 (2), else no bankswitch. */
unsigned atari_rom_size __attribute__((section(".sbss")));

int loadCart(char *name) {
    const volatile uint32_t *abi = (const volatile uint32_t *)0x0203fbf8;
    uint32_t size = abi[0], address = abi[1];
    (void)name;
    if (abi[2] != 0xfab0babe || abi[3] != 2 ||
        (size != 2048 && size != 4096 && size != 8192 && size != 16384 && size != 32768) || (address & 3) ||
        address < 0x08000000 || address > 0x08e00000 - size)
        return -1;
    app_data.bank = size == 32768 ? 5 : size == 16384 ? 1 : size == 8192 ? 2 : 0;
    memcpy(cart, (const void *)address, size);
    memcpy(theRom, cart + (size > 4096 ? size - 4096 : 0),
           size > 4096 ? 4096 : size);
    if (size == 2048)
        memcpy(theRom + 2048, cart, 2048);
    atari_rom_size = size;
    return 0;
}

/* Restore the power-on bank layout and clear cartridge RAM. */
void restoreCartBank(void) {
    unsigned size = atari_rom_size;
    memcpy(theRom, cart + (size > 4096 ? size - 4096 : 0),
           size > 4096 ? 4096 : size);
    if (size == 2048)
        memcpy(theRom + 2048, cart, 2048);
    memset(cartram, 0, sizeof(cartram));
}
