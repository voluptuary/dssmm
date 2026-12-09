/* DSSMM original harness shim for scripts/build-air-package-harness.py
 * (2026-12-09): string operations and __real_ sinks so the boot bridge
 * (tests/air-boot-bridge.c) can link standalone into the package padding
 * zone. The production SRAM/FPGA pokes behind __real_SetRampage,
 * __real_Bank_Switching, __real_WriteSram and __real_ReadSram are sinks
 * in mGBA; mirror SRAM accesses to the SRAM window. */
#include <stddef.h>
#include <stdint.h>

void *memcpy(void *dst, const void *src, size_t n)
{
	uint8_t *d = dst; const uint8_t *s = src;
	while (n--) *d++ = *s++;
	return dst;
}
void *memmove(void *dst, const void *src, size_t n)
{
	uint8_t *d = dst; const uint8_t *s = src;
	if (d < s) while (n--) *d++ = *s++;
	else { d += n; s += n; while (n--) *--d = *--s; }
	return dst;
}
void *memset(void *dst, int v, size_t n)
{
	uint8_t *d = dst;
	while (n--) *d++ = (uint8_t)v;
	return dst;
}

char *strcpy(char *dst, const char *src)
{
	char *d = dst;
	while ((*d++ = *src++) != '\0') {}
	return dst;
}

char *strncpy(char *dst, const char *src, size_t n)
{
	size_t i;
	for (i = 0; i < n && src[i]; i++) dst[i] = src[i];
	for (; i < n; i++) dst[i] = '\0';
	return dst;
}

void __real_SetRampage(uint16_t page) { (void)page; }
void __real_Bank_Switching(uint8_t bank) { (void)bank; }
void __real_WriteSram(uint32_t address, uint8_t *data, uint32_t size)
{
	memcpy((void *)address, data, size);
}
void __real_ReadSram(uint32_t address, uint8_t *data, uint32_t size)
{
	memcpy(data, (const void *)address, size);
}
