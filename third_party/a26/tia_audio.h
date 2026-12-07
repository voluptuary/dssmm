#ifndef DSSMM_TIA_AUDIO_H
#define DSSMM_TIA_AUDIO_H
#include "types.h"

#define A26_AUDIO_OFF 0
#define A26_AUDIO_PCM 1
#define A26_AUDIO_PSG 2

void tia_audio_init(void);
unsigned tia_audio_next_mode(unsigned mode);
void tia_audio_select_mode(unsigned mode);
/* index is the offset of an AUDC, AUDF or AUDV register from AUDC0. */
void tia_audio_write(unsigned index, BYTE value);
unsigned tia_audio_mix(void);
/* Call only while PCM audio is selected. */
void tia_audio_refill(void);
void tia_audio_suspend(void);
void tia_audio_resume(void);
#endif
