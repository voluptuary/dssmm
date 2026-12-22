/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Original project: gbaSD/FatFs disk layer; GPL-3.0-or-later, see ../gbavid/gbaSD/LICENSE. DSSMM modification: writable FatFs disk glue with a runtime-selected SuperCard path. Date: 2026-12-18. */
/* gbatxt: FatFs disk glue with a runtime-selected SuperCard data path.
 * Copied from gbavid/plugin/sc_disk.c in this repository and modified
 * here: a writable disk_write() (CMD25 + the gbaSD asm sector writer
 * through the runtime-selected port) was added so FatFs can save edited
 * text; gbavid's version is read-only.
 * Adapted in this repository from the GPL-3.0-or-later gbaSD sources in
 * ../gbaSD (fatfs/diskio.c, src/supercard_driver.c command protocol and
 * src/supercard_io.s sector readers; see ../gbaSD/LICENSE).
 *
 * gbaSD compiles one SuperCard data path per build (standard 0x09110000
 * port, or Lite/Chis 0x09200000 port with SUPERCHIS_IO/SUPERCARD_LITE_IO).
 * A single DSSMM plugin binary must run on SuperCard SD, Lite and Chis
 * boards, so the CMD bitbang above the data path is shared (identical on
 * all boards) and the sector reader is selected at runtime: sector 0 is
 * probed through the standard port first and validated as a FAT/exFAT
 * boot sector, then through the Lite/Chis port. EZ-Flash/EverDrive
 * carts keep using gbaSD cart_read(). */
#include <stdint.h>
#include <string.h>
#include "ff.h"
#include "diskio.h"
#include "cart_io.h"
#include "supercard_driver.h"
#include "crc.h"

#define SC_CMD_REG   ((volatile uint16_t *)0x09800000u)
#define SC_DATA_REG  ((volatile uint16_t *)0x09110000u)
#define SC_LITE_REG  ((volatile uint32_t *)0x09200000u)

#define WAIT_IDLE_TIMEOUT  0x800000u
#define WAIT_RESP_TIMEOUT  0x60000u
#define WAIT_DATA_TIMEOUT  0x400000u

static int sc_mode = -1; /* 0 = standard port, 1 = Lite/Chis port */

/* gbaSD asm (supercard_io.s): polls DAT0 until the card leaves busy. */
extern int wait_dat0_idle(unsigned timeout);

static void sc_empty_clocks(unsigned count)
{
    while (count--) (void)*SC_CMD_REG;
}

static int sc_wait_idle(void)
{
    uint32_t t = WAIT_IDLE_TIMEOUT;
    while (!(*SC_CMD_REG & 1u)) {
        if (--t == 0) return 0;
    }
    return 1;
}

static int sc_send_command(uint8_t cmd, uint32_t arg)
{
    uint8_t buf[6];
    buf[0] = (uint8_t)(0x40u | cmd);
    buf[1] = (uint8_t)(arg >> 24);
    buf[2] = (uint8_t)(arg >> 16);
    buf[3] = (uint8_t)(arg >> 8);
    buf[4] = (uint8_t)arg;
    buf[5] = crc7(buf, 5);
    if (!sc_wait_idle()) return 0;
    for (unsigned i = 0; i < sizeof(buf); i++) {
        uint16_t v = buf[i];
        for (unsigned b = 0; b < 8; b++) {
            *SC_CMD_REG = v;
            v = (uint16_t)(v << 1);
        }
    }
    return 1;
}

/* Mirror of gbaSD receive_sdcard_response(): the start bit is consumed
 * by the wait loop and counts as the zero MSB of the first byte. */
static int sc_receive_response(uint8_t *buf, unsigned len)
{
    uint32_t t = WAIT_RESP_TIMEOUT;
    for (;;) {
        uint16_t v = *SC_CMD_REG;
        if (!(v & 1u)) break;
        if (--t == 0) return 0;
    }
    for (unsigned i = 0; i < len; i++) {
        uint8_t byte = 0;
        unsigned bits = (i == 0) ? 7u : 8u;
        for (unsigned b = 0; b < bits; b++)
            byte = (uint8_t)((byte << 1) | (*SC_CMD_REG & 1u));
        if (buf) buf[i] = byte;
    }
    return 1;
}

static int sc_wait_token(void)
{
    uint32_t t = WAIT_DATA_TIMEOUT;
    while (*SC_DATA_REG & 0x0100u) {
        if (--t == 0) return -1;
    }
    return 0;
}

/* Standard SuperCard data port (supercard_io.s fast path): each group
 * of eight 32-bit reads yields 8 payload bytes in the odd lanes. */
static int sc_read_block_std(uint32_t *out)
{
    if (sc_wait_token() != 0) return -1;
    volatile uint32_t *port = (volatile uint32_t *)SC_DATA_REG;
    for (unsigned i = 0; i < 64; i++) {
        uint32_t r0 = port[0];
        uint32_t r1 = port[1];
        uint32_t r2 = port[2];
        uint32_t r3 = port[3];
        uint32_t r4 = port[4];
        uint32_t r5 = port[5];
        uint32_t r6 = port[6];
        uint32_t r7 = port[7];
        (void)r0; (void)r2; (void)r4; (void)r6;
        out[2 * i] = (r1 >> 16) | (r3 & 0xFFFF0000u);
        out[2 * i + 1] = (r5 >> 16) | (r7 & 0xFFFF0000u);
    }
    for (unsigned i = 0; i < 8; i++) (void)port[i]; /* checksum clocks */
    (void)*SC_DATA_REG;
    return 0;
}

/* Lite/Chis data port (supercard_io.s Lite path): discard the first
 * word clocked out after the token, then read sequential words. */
static int sc_read_block_lite(uint32_t *out)
{
    if (sc_wait_token() != 0) return -1;
    (void)*(volatile uint16_t *)SC_LITE_REG;
    for (unsigned i = 0; i < 128; i++)
        out[i] = SC_LITE_REG[i & 7u];
    (void)SC_LITE_REG[0]; /* checksum clocks */
    (void)SC_LITE_REG[1];
    (void)*SC_DATA_REG;
    return 0;
}

static uint32_t sc_tmp[128];

static int sc_read_blocks_mode(void *buffer, uint64_t lba, unsigned count, int mode)
{
    uint8_t resp[6];
    uint32_t arg = sc_issdhc() ? (uint32_t)lba : (uint32_t)(lba * 512u);
    int cmd = (count == 1) ? 17 : 18;
    if (!sc_send_command((uint8_t)cmd, arg)) return -1;
    if (!sc_receive_response(resp, sizeof(resp)) || resp[0] != (uint8_t)cmd) {
        /* CMD18 must be stopped even after a failed start (gbaSD note). */
        if (cmd == 18) {
            (void)sc_send_command(12, 0);
            (void)sc_receive_response(resp, sizeof(resp));
            sc_empty_clocks(32);
        }
        return -1;
    }
    uint8_t *dst = (uint8_t *)buffer;
    for (unsigned i = 0; i < count; i++) {
        int err = (mode == 1) ? sc_read_block_lite(sc_tmp) : sc_read_block_std(sc_tmp);
        if (err != 0) {
            if (cmd == 18) {
                (void)sc_send_command(12, 0);
                (void)sc_receive_response(resp, sizeof(resp));
                sc_empty_clocks(32);
            }
            return -1;
        }
        memcpy(dst, sc_tmp, 512);
        dst += 512;
    }
    if (count != 1) {
        if (!sc_send_command(12, 0)) { sc_empty_clocks(32); return -1; }
        if (!sc_receive_response(resp, sizeof(resp))) { sc_empty_clocks(32); return -1; }
        sc_empty_clocks(32);
    } else {
        sc_empty_clocks(8);
    }
    return 0;
}

static int looks_like_boot_sector(const uint8_t *b)
{
    if (b[510] != 0x55 || b[511] != 0xAA) return 0;
    if (memcmp(b + 82, "FAT32   ", 8) == 0) return 1;
    if (memcmp(b + 54, "FAT12   ", 8) == 0) return 1;
    if (memcmp(b + 54, "FAT16   ", 8) == 0) return 1;
    if (memcmp(b + 3, "EXFAT   ", 8) == 0) return 1;
    /* MBR/GPT-partitioned cards: sector 0 is an MBR whose partition
     * table holds at least one typed, non-empty partition entry. */
    for (unsigned i = 0; i < 4; i++) {
        const uint8_t *e = b + 0x1BE + i * 16;
        uint32_t lba = (uint32_t)e[8] | ((uint32_t)e[9] << 8) |
                       ((uint32_t)e[10] << 16) | ((uint32_t)e[11] << 24);
        uint32_t sectors = (uint32_t)e[12] | ((uint32_t)e[13] << 8) |
                           ((uint32_t)e[14] << 16) | ((uint32_t)e[15] << 24);
        if (e[4] != 0 && lba != 0 && sectors != 0 &&
            (e[0] == 0x00 || e[0] == 0x80)) return 1;
    }
    return 0;
}

static int sc_probe_mode(void)
{
    uint8_t *probe = (uint8_t *)sc_tmp;
    if (sc_read_blocks_mode(probe, 0, 1, 0) == 0 && looks_like_boot_sector(probe)) {
        sc_mode = 0;
        return 0;
    }
    if (sc_read_blocks_mode(probe, 0, 1, 1) == 0 && looks_like_boot_sector(probe)) {
        sc_mode = 1;
        return 0;
    }
    return -1; /* leave sc_mode < 0: a later disk_initialize/disk_read re-probes */
}

DSTATUS disk_initialize(BYTE pdrv)
{
    (void)pdrv;
    if (cart_kind == CART_SUPERCARD && sc_mode < 0) {
        if (sc_probe_mode() != 0) return STA_NOINIT;
    }
    return 0;
}

DSTATUS disk_status(BYTE pdrv)
{
    (void)pdrv;
    return 0;
}

DRESULT disk_read(BYTE pdrv, BYTE *buff, LBA_t sector, UINT count)
{
    (void)pdrv;
    if (cart_kind == CART_SUPERCARD) {
        if (sc_mode < 0 && sc_probe_mode() != 0) return RES_ERROR;
        return sc_read_blocks_mode(buff, sector, count, sc_mode) == 0 ? RES_OK : RES_ERROR;
    }
    return cart_read(buff, (uint32_t)sector, count) ? RES_ERROR : RES_OK;
}

int sc_write_sectors_w0(const uint8_t *buffer, unsigned count, unsigned timeout);
int sc_write_sectors_w1(const uint8_t *buffer, unsigned count, unsigned timeout);

/* Multi/single-block write mirroring sc_read_blocks_mode: CMD24/25 with
 * the gbaSD asm data phase (supercard_write.s) through the runtime-
 * selected port, CMD12 stop for multi-block, then DAT0 idle wait. */
static int sc_write_blocks_mode(const uint8_t *buffer, uint64_t lba, unsigned count, int mode)
{
    uint8_t resp[6];
    uint32_t arg = sc_issdhc() ? (uint32_t)lba : (uint32_t)(lba * 512u);
    /* Always CMD25 multi-block write, like gbaSD sdcard_write_once:
     * the asm writers send the 0xFC multi-block token even for one
     * sector, and CMD12 stops the transfer afterwards. */
    int cmd = 25;
    if (!sc_send_command((uint8_t)cmd, arg)) return -1;
    uint32_t status = 0;
    int resp_ok = sc_receive_response(resp, sizeof(resp));
    if (resp_ok) {
        status = (uint32_t)resp[1] << 24 | (uint32_t)resp[2] << 16 |
                 (uint32_t)resp[3] << 8 | resp[4];
    }
    if (!resp_ok || resp[0] != (uint8_t)cmd || (status & 0xfff9e008u)) {
        (void)sc_send_command(12, 0);
        (void)sc_receive_response(resp, sizeof(resp));
        sc_empty_clocks(32);
        return -1;
    }
    /* F1: writes always go through the standard data register, even
     * when reads use the Lite/Chis port (mode): canonical gbaSD never
     * uses the fast-ROM-mirror writer on Lite (supercard_driver.c:
     * SC_FAST_ROM_MIRROR defaults false; "SC lite can't use the
     * faster waitstates"). */
    (void)mode;
    int err = sc_write_sectors_w0(buffer, count, 0x400000u);
    if (err != 0) {
        (void)sc_send_command(12, 0);
        (void)sc_receive_response(resp, sizeof(resp));
        sc_empty_clocks(32);
        return -1;
    }
    if (!sc_send_command(12, 0)) { sc_empty_clocks(32); return -1; }
    if (!sc_receive_response(resp, sizeof(resp))) { sc_empty_clocks(32); return -1; }
    sc_empty_clocks(32);
    if (!wait_dat0_idle(0x200000u)) return -1;
    return 0;
}

DRESULT disk_write(BYTE pdrv, const BYTE *buff, LBA_t sector, UINT count)
{
    (void)pdrv;
    if (cart_kind == CART_SUPERCARD) {
        if (sc_mode < 0 && sc_probe_mode() != 0) return RES_ERROR;
        for (int attempt = 0; attempt < 3; attempt++) {
            if (sc_write_blocks_mode(buff, sector, count, sc_mode) == 0) return RES_OK;
        }
        return RES_ERROR;
    }
    return cart_write(buff, (uint32_t)sector, count) ? RES_ERROR : RES_OK;
}

DRESULT disk_ioctl(BYTE pdrv, BYTE cmd, void *buff)
{
    (void)pdrv;
    switch (cmd) {
    case CTRL_SYNC:
        return RES_OK;
    case GET_SECTOR_SIZE:
        *(WORD *)buff = 512;
        return RES_OK;
    case GET_BLOCK_SIZE:
        *(DWORD *)buff = 1;
        return RES_OK;
    case GET_SECTOR_COUNT:
        /* Only used to create a new filesystem, which this plugin does not. */
        return RES_PARERR;
    default:
        return RES_PARERR;
    }
}
