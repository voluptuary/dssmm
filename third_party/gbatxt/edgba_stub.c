/* SPDX-License-Identifier: GPL-2.0-or-later */
/* EverDrive stub for GBAtxt: DSSMM kernels target EZ-Flash and
 * SuperCard only (no EverDrive kernel exists in the DSSMM family), so
 * the full gbaSD EverDrive driver (~6 KB) is replaced by these stubs.
 * cart_detect() therefore never reports an EverDrive; disk I/O falls
 * back to the SuperCard path only if detection misfires, which the
 * SC probe in sc_disk.c guards. Modified in this repository. */
#include <stdint.h>
#include "edgba_driver.h"

unsigned edgba_detect(void)
{
    return EDGBA_NONE;
}

unsigned edgba_read(void *buffer, uint32_t lba, unsigned count)
{
    (void)buffer; (void)lba; (void)count;
    return 1;
}

unsigned edgba_write(const void *buffer, uint32_t lba, unsigned count)
{
    (void)buffer; (void)lba; (void)count;
    return 1;
}
