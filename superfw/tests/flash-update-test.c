/* Execute the production update orchestration with fault-controlled I/O. */
#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "sha256.h"

#define FW_MAX_SIZE_KB 496
#define FA_READ 1
#define FR_OK 0
#define ROM_FLASHFIRMW_ADDR 0x08000000u
#define MIN(a, b) ((a) < (b) ? (a) : (b))

typedef unsigned UINT;
typedef int FRESULT;
typedef struct { unsigned offset, size; } FIL;
#define f_size(file) ((file)->size)
typedef struct {
    uint32_t instruction, logo_data[39];
    uint8_t metadata[29], checksum;
} t_rom_header;

enum {
    MSG_FWUP_ERRRD, MSG_FWUP_ERRSZ, MSG_FWUP_BADHD, MSG_FWUP_BADFL,
    MSG_FWUPD_BADCHK, MSG_FWUP_ERRCL, MSG_FWUP_ERRPG, MSG_FWUP_ERRVR, MSG_FWUPD_DONE
};
enum { FlashingLoading, FlashingChecking, FlashingErasing, FlashingWriting };
static const unsigned msgs[1][9] = {{0, 1, 2, 3, 4, 5, 6, 7, 8}};
static const unsigned lang_id = 0;
static struct {
    unsigned alert_msg, pop_num;
    struct { struct { unsigned curr_state; } update; } p;
} spop;
static struct { unsigned size, blksize, blkcount, blkwrite; } flashinfo;
static struct { _Alignas(4) uint8_t scratch[8192]; } memory;
#define sdr_state (&memory)

static _Alignas(4) uint8_t input[4098];
static unsigned closes, erased, programmed, verified, actual_size;
static bool short_read, close_error, erase_error, write_error, verify_error;

static FRESULT f_open(FIL *file, const char *name, unsigned mode)
{
    assert(name && mode == FA_READ);
    *file = (FIL){0, actual_size};
    return FR_OK;
}

static FRESULT f_read(FIL *file, void *dest, unsigned count, UINT *read)
{
    assert(file->offset + count <= sizeof(input));
    *read = count - (short_read && file->offset != 0);
    memcpy(dest, input + file->offset, *read);
    file->offset += *read;
    return FR_OK;
}

static FRESULT f_close(FIL *file) { (void)file; closes++; return close_error; }
static void menu_render(unsigned flags) { (void)flags; }
static void menu_flip(void) {}
static void dma_memcpy32(void *dest, const void *src, unsigned words)
{
    assert(words && (uint8_t *)dest + words * 4 <= memory.scratch + sizeof(memory.scratch));
    memcpy(dest, src, words * 4);
}

static bool flash_erase_chip(void)
{
    assert(closes == 1 && !programmed);
    erased++;
    return !erase_error;
}

static bool flash_program(unsigned address, const uint8_t *data, unsigned size)
{
    assert(erased == 1 && address == ROM_FLASHFIRMW_ADDR);
    assert(size == sizeof(input) && !memcmp(input, data, size));
    for (unsigned i = size; i < 4608; ++i) assert(data[i] == 0xff);
    assert(data[4608] == 0xa5);
    programmed++;
    return !write_error;
}

#ifdef SUPPORT_NORGAMES
static bool flash_erase_sectors(unsigned address, unsigned sector, unsigned count)
{
    assert(address == ROM_FLASHFIRMW_ADDR && sector == 4096 && count == 2);
    return flash_erase_chip();
}

static bool flash_program_buffered(unsigned address, const uint8_t *data, unsigned size, unsigned chunk)
{
    assert(chunk == 512);
    return flash_program(address, data, size);
}
#endif

static bool flash_verify(unsigned address, const uint8_t *data, unsigned size)
{
    assert(address == ROM_FLASHFIRMW_ADDR && programmed == 1 && !memcmp(data, input, size));
    verified++;
    return !verify_error;
}

static void menu_sfx_stop(void){} /* update entry stops menu SFX */
#include "gba-header.inc"
#include "envelope.inc"
#include "update.inc"

static void prepare(void)
{
    memset(input, 0, sizeof(input));
    memset(memory.scratch, 0xa5, sizeof(memory.scratch));
    t_superfw_header *header = (t_superfw_header *)(void *)input;
    const uint32_t logo_check = 0xf8cff8fc;
    memcpy(input + 4, &logo_check, sizeof(logo_check));
    input[0xb2] = 0x96;
    input[0xbd] = (uint8_t)(-0x19 - 0x96);
    header->fw_size = sizeof(input);
    memcpy(header->hw_variant, FW_FLAVOUR, strlen(FW_FLAVOUR));
    memcpy(header->magic, "SUPERFW~DAVIDGF", sizeof(header->magic));
    SHA256_State state;
    uint8_t digest[32];
    sha256_init(&state);
    sha256_transform(&state, input, sizeof(input));
    sha256_finalize(&state, digest);
    memcpy(header->checksum, digest, sizeof(header->checksum));
    closes = erased = programmed = verified = 0;
    actual_size = sizeof(input);
    short_read = close_error = erase_error = write_error = verify_error = false;
#ifdef SUPPORT_NORGAMES
    flashinfo.blksize = 4096; flashinfo.blkcount = 128; flashinfo.blkwrite = 512;
#endif
}

static void expect(unsigned message, bool native, unsigned size, unsigned erase,
                   unsigned program, unsigned readback, unsigned close)
{
    start_flash_update("test.fw", size, native);
    assert(spop.alert_msg == message);
    assert(erased == erase && programmed == program && verified == readback && closes == close);
}

int main(void)
{
    const unsigned size = sizeof(input);
    prepare(); expect(MSG_FWUPD_DONE, true, size, 1, 1, 1, 1);
    prepare(); expect(MSG_FWUP_ERRSZ, true, size - 1, 0, 0, 0, 0);
    prepare(); actual_size--; expect(MSG_FWUP_ERRRD, true, size, 0, 0, 0, 1);
    prepare(); short_read = true; expect(MSG_FWUP_ERRRD, true, size, 0, 0, 0, 1);
    prepare(); close_error = true; expect(MSG_FWUP_ERRRD, true, size, 0, 0, 0, 1);
    prepare(); input[0xbd] ^= 1; expect(MSG_FWUP_BADHD, true, size, 0, 0, 0, 1);
    prepare(); input[0xf0] ^= 1; expect(MSG_FWUP_BADHD, true, size, 0, 0, 0, 1);
    prepare(); expect(MSG_FWUP_BADHD, false, size, 0, 0, 0, 1);
    prepare(); input[0xd0] ^= 1; expect(MSG_FWUP_BADFL, true, size, 0, 0, 0, 1);
    prepare(); input[size - 1] ^= 1; expect(MSG_FWUPD_BADCHK, true, size, 0, 0, 0, 1);
    prepare(); erase_error = true; expect(MSG_FWUP_ERRCL, true, size, 1, 0, 0, 1);
    prepare(); write_error = true; expect(MSG_FWUP_ERRPG, true, size, 1, 1, 0, 1);
    prepare(); verify_error = true; expect(MSG_FWUP_ERRVR, true, size, 1, 1, 1, 1);
    prepare(); input[0xf0] ^= 1; expect(MSG_FWUPD_DONE, false, size, 1, 1, 1, 1);
    puts("Flash update preflight, bounded staging and failure ordering passed (" FW_FLAVOUR ").");
}
