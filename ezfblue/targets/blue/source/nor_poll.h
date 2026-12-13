#ifndef NOR_POLL_H
#define NOR_POLL_H

/* Shared NOR stable-poll (16M double-reads). Must stay inline in the
   IWRAM_CODE writers: after SetRompage_MODE the ROM aperture shows the
   NOR data page, so an out-of-line ROM copy would execute from the wrong
   page on hardware. Timeouts are reported to callers, never success. */
static inline __attribute__((always_inline)) int NorPollStable(volatile u16 *addr)
{
	u32 tries = 0;
	vu16 v1, v2;
	do
	{
		v1 = *addr;
		v2 = *addr;
	}while(v1!=v2 && ++tries < 0x1000000);
	return v1 == v2;
}

#endif
