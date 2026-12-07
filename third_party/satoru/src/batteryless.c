#include "includes.h"

//Batteryless saving (VARIANT=batteryless_carts, FLASHCART=1): for repro / bootleg flash carts with
//SRAM but no battery. The GBA SRAM (64KB) is copied to a block of the cart's flash ROM when the
//menu opens (asked, only if it changed), after a quick save, when the menu closes and on exit, and
//copied back into SRAM at power-on. Flash detection and writing are from Lesserkuma's Goomba Color
//fork (github.com/lesserkuma/goombacolor).
//The block: 256KB before the end of the flash chip (its size found by looking for ROM mirrors), or
//the address after "SVLC" appended to the ROM. Holding Select+Up+B at power-on wipes the save.

#if FLASHCART

#define AGB_ROM  ((u8*)0x8000000)
#define AGB_SRAM ((vu8*)0xE000000)
#define BL_SIZE 0x10000
#define _FLASH_WRITE(pa, pd) { *(((vu16 *)AGB_ROM)+((pa)/2)) = pd; __asm("nop"); }

EWRAM_BSS u32 flash_sram_area;
EWRAM_BSS u8 flash_type;
EWRAM_BSS u32 declined_sum;	//SRAM's sum when the question was answered with B (0: none)

void drawtext(int,const char*,int);
void cls(int);
void move_ui(void);
void waitframe(void);
extern int ui_x;
extern u8 language;

static const char *const bl_txt[5][5] = {
	{ "          Saving...", "  Don't turn off the power.", "    Save your progress to", "       Flash ROM now?", "     (A) Yes     (B) No" },
	{ "        Speichere...", "    Nicht ausschalten.", " Spielstand jetzt in den", "   Flash-ROM schreiben?", "     (A) Ja    (B) Nein" },
	{ "        Guardando...", "      No apagues la GBA.", " Guardar el progreso en la", "     Flash ROM ahora?", "     (A) Si     (B) No" },
	{ "       Sauvegarde...", "   N'eteignez pas la GBA.", " Sauvegarder la partie dans", "   la Flash ROM maintenant?", "     (A) Oui   (B) Non" },
	{ "      Salvataggio...", "    Non spegnere la GBA.", "  Salvare i progressi nella", "     Flash ROM adesso?", "     (A) Si     (B) No" },
};
#define BL_TXT(i) bl_txt[language < 5 ? language : 0][i]

//Runs from EWRAM: the ROM can't be read while the flash chip is in a command mode.
//No interrupts meanwhile (their handlers may run ROM code).
__attribute__((section(".ewram"), noinline))
static u32 bl_flash_type(void)
{
	u32 rom_data, data, type = 0;
	u16 ime = REG_IME;
	REG_IME = 0;
	rom_data = *(vu32 *)AGB_ROM;

	_FLASH_WRITE(0, 0xFF);			//types 1 and 4 (Intel command set)
	_FLASH_WRITE(0, 0x90);
	data = *(vu32 *)AGB_ROM;
	_FLASH_WRITE(0, 0xFF);
	if (rom_data != data) {
		_FLASH_WRITE(0x59, 0x42);
		data = *(vu8 *)(AGB_ROM+0xB2);
		_FLASH_WRITE(0x59, 0x96);
		_FLASH_WRITE(0, 0xFF);
		type = data != 0x96 ? 4 : 1;
		goto out;
	}
	_FLASH_WRITE(0, 0xF0);			//type 2 (AMD, A9/56)
	_FLASH_WRITE(0xAAA, 0xA9);
	_FLASH_WRITE(0x555, 0x56);
	_FLASH_WRITE(0xAAA, 0x90);
	data = *(vu32 *)AGB_ROM;
	_FLASH_WRITE(0, 0xF0);
	if (rom_data != data) {
		type = 2;
		goto out;
	}
	_FLASH_WRITE(0, 0xF0);			//type 3 (AMD, AA/55)
	_FLASH_WRITE(0xAAA, 0xAA);
	_FLASH_WRITE(0x555, 0x55);
	_FLASH_WRITE(0xAAA, 0x90);
	data = *(vu32 *)AGB_ROM;
	_FLASH_WRITE(0, 0xF0);
	if (rom_data != data)
		type = 3;
out:
	REG_IME = ime;
	return type;
}

/* Bounded status polls: a misdetected/absent/worn chip must fail the
 * write, not spin forever with interrupts masked. */
#define BL_POLL(cond) do { u32 _t; for (_t = 0; _t < 0x100000u && !(cond); _t++) __asm("nop"); if (_t >= 0x100000u) { REG_IME = ime; return; } } while (0)

__attribute__((section(".ewram"), noinline))
static void bl_flash_write(u32 type, u32 sa)
{
	vu16 *rom = (vu16 *)AGB_ROM;
	u16 ime = REG_IME;
	int i, c;
	REG_IME = 0;
	if (type == 1 || type == 4) {
		_FLASH_WRITE(sa, 0xFF);		//erase the block
		_FLASH_WRITE(sa, 0x60);
		_FLASH_WRITE(sa, 0xD0);
		_FLASH_WRITE(sa, 0x20);
		_FLASH_WRITE(sa, 0xD0);
		if (type == 1) {
			BL_POLL(rom[sa/2] == 0x80);
		} else {
			BL_POLL(rom[sa/2] & 0x80);
		}
		_FLASH_WRITE(sa, 0xFF);
		if (type == 1) {
			for (i = 0; i < BL_SIZE; i += 2) {
				_FLASH_WRITE(sa+i, 0x40);
				_FLASH_WRITE(sa+i, AGB_SRAM[i+1] << 8 | AGB_SRAM[i]);
				BL_POLL(rom[sa/2] == 0x80);
			}
		} else {				//buffered writes of 1KB
			for (c = 0; c < BL_SIZE; c += 1024) {
				_FLASH_WRITE(sa+c, 0xEA);
				BL_POLL(rom[(sa+c)/2] & 0x80);
				_FLASH_WRITE(sa+c, 0x1FF);
				for (i = 0; i < 1024; i += 2)
					_FLASH_WRITE(sa+c+i, AGB_SRAM[c+i+1] << 8 | AGB_SRAM[c+i]);
				_FLASH_WRITE(sa+c, 0xD0);
				BL_POLL(rom[(sa+c)/2] & 0x80);
				_FLASH_WRITE(sa+c, 0xFF);
			}
		}
		_FLASH_WRITE(sa, 0xFF);
	} else if (type == 2 || type == 3) {
		u32 k1 = type == 2 ? 0xA9 : 0xAA, k2 = type == 2 ? 0x56 : 0x55;
		_FLASH_WRITE(sa, 0xF0);		//erase the sector
		_FLASH_WRITE(0xAAA, k1);
		_FLASH_WRITE(0x555, k2);
		_FLASH_WRITE(0xAAA, 0x80);
		_FLASH_WRITE(0xAAA, k1);
		_FLASH_WRITE(0x555, k2);
		_FLASH_WRITE(sa, 0x30);
		BL_POLL(rom[sa/2] == 0xFFFF);
		_FLASH_WRITE(sa, 0xF0);
		for (i = 0; i < BL_SIZE; i += 2) {
			u16 d = AGB_SRAM[i+1] << 8 | AGB_SRAM[i];
			_FLASH_WRITE(0xAAA, k1);
			_FLASH_WRITE(0x555, k2);
			_FLASH_WRITE(0xAAA, 0xA0);
			_FLASH_WRITE(sa+i, d);
			BL_POLL(rom[(sa+i)/2] == d);
		}
		_FLASH_WRITE(sa, 0xF0);
	}
	REG_IME = ime;
}

//Called through pointers: EWRAM is out of a bl's reach from ROM
static u32 (*const volatile p_flash_type)(void) = bl_flash_type;
static void (*const volatile p_flash_write)(u32, u32) = bl_flash_write;

//Flash commands go out with the ROM timing they always had (4 and 2 wait states, no prefetch),
//whatever rom_speed (main.c) chose
#define REG_WAITCNT (*(vu16*)0x4000204)
static u32 flash_type_slow(void)
{
	u16 wait = REG_WAITCNT;
	u32 type;
	REG_WAITCNT = wait & ~0x401C;
	type = p_flash_type();
	REG_WAITCNT = wait;
	return type;
}
static void flash_write_slow(u32 type, u32 sa)
{
	u16 wait = REG_WAITCNT;
	REG_WAITCNT = wait & ~0x401C;
	p_flash_write(type, sa);
	REG_WAITCNT = wait;
}

static int rom_same(u32 a, u32 b)
{
	return memcmp(AGB_ROM+a, AGB_ROM+b, 0x40) == 0;
}

//At power-on, before anything reads SRAM. rom_end: the end of the last appended Game Boy ROM.
//Returns 0 when the compilation reaches into the save block.
int batteryless_init(u32 rom_end)
{
	u32 total = rom_end - 0x8000000, size, i;
	flash_type = flash_type_slow();
	flash_sram_area = 0;
	if (*(u32 *)(AGB_ROM+total) == 0x434C5653)	//"SVLC" + address
		flash_sram_area = *(u32 *)(AGB_ROM+total+4);
	if (flash_type == 0)
		return 1;				//no flash chip found: saves stay in SRAM only
	if (rom_same(4, 4+0x400000)) size = 0x400000;
	else if (rom_same(4, 4+0x800000)) size = 0x800000;
	else if (rom_same(4, 4+0x1000000)) size = 0x1000000;
	else size = 0x2000000;
	if (flash_sram_area == 0)
		flash_sram_area = size - 0x40000;
	if (flash_sram_area > size - BL_SIZE) {	//marker past chip end: refuse (F13)
		flash_type = 0;
		return 0;
	}
	if (total > flash_sram_area) {
		flash_type = 0;
		return 0;
	}
	if ((*(vu16 *)0x4000130) == 0x03B9) {		//Select+Up+B held: start without the save
		AGB_SRAM[0] = 0xFF; AGB_SRAM[1] = 0xFF; AGB_SRAM[2] = 0xFF; AGB_SRAM[3] = 0xFF;
		return 1;
	}
	for (i = 0; i < 64; i++)			//an erased block (never saved) keeps the SRAM
		if (AGB_ROM[flash_sram_area+i] != 0xFF)
			break;
	if (i < 64)
		for (i = 0; i < BL_SIZE; i++)
			AGB_SRAM[i] = AGB_ROM[flash_sram_area+i];
	return 1;
}

static int bl_changed(void)	//SRAM differs from the flash copy?
{
	const u8 *f = AGB_ROM + flash_sram_area;
	int i;
	if (flash_type == 0)
		return 0;
	for (i = 0; i < BL_SIZE; i++)
		if (AGB_SRAM[i] != f[i])
			return 1;
	return 0;
}

static u32 bl_sum(void)
{
	u32 sum = 1, i;
	for (i = 0; i < BL_SIZE; i++)
		sum = sum * 31 + AGB_SRAM[i];
	return sum | 1;
}

static void bl_write_now(int row)
{
	if (row >= 0) {
		drawtext(row, BL_TXT(0), 0);
		drawtext(row+1, BL_TXT(1), 0);
	}
	flash_write_slow(flash_type, flash_sram_area);
}

//Writes the flash copy if SRAM changed. ask: show the question first (A writes, B skips; not
//asked again until SRAM changes once more).
//row: the text row; below 0: no text (the caller shows "Saving..."). Returns 1 when it wrote or
//asked (the screen was cleared).
int batteryless_save(int ask, int row)
{
	if (!bl_changed())
		return 0;
	if (row < 0) {
		bl_write_now(row);
		return 1;
	}
	if (ask && declined_sum && declined_sum == bl_sum())
		return 0;
	cls(3);
	if (ask) {
		int key, old = ~REG_P1 & 0x3FF;
		drawtext(row-1, BL_TXT(2), 0);
		drawtext(row, BL_TXT(3), 0);
		drawtext(row+2, BL_TXT(4), 0);
		for (;;) {
			waitframe();
			key = ~REG_P1 & 0x3FF;
			if (key & ~old & (A_BTN|B_BTN))
				break;
			old = key;
		}
		cls(3);
		if (!(key & A_BTN)) {
			declined_sum = bl_sum();
			return 1;
		}
	}
	declined_sum = 0;
	bl_write_now(row);
	cls(3);
	return 1;
}

int batteryless_found(void)
{
	return flash_type != 0;
}

#endif
