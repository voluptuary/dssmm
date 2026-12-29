@	#include "equates.h"
@	#include "lcd.h"

	global_func Sound_reset
	global_func _FF10W
	global_func _FF11W
	global_func _FF12W
	global_func _FF13W
	global_func _FF14W
	global_func _FF16W
	global_func _FF17W
	global_func _FF18W
	global_func _FF19W
	global_func _FF1AW
	global_func _FF1BW
	global_func _FF1CW
	global_func _FF1DW
	global_func _FF1EW
	global_func _FF20W
	global_func _FF21W
	global_func _FF22W
	global_func _FF23W
	global_func _FF24W
	global_func _FF25W
	global_func _FF26W
	global_func _FF30W

	global_func _FF10R
	global_func _FF11R
	global_func _FF12R
	global_func _FF13R
	global_func _FF14R
	global_func _FF16R
	global_func _FF17R
	global_func _FF18R
	global_func _FF19R
	global_func _FF1AR
	global_func _FF1BR
	global_func _FF1CR
	global_func _FF1DR
	global_func _FF1ER
	global_func _FF20R
	global_func _FF21R
	global_func _FF22R
	global_func _FF23R
	global_func _FF24R
	global_func _FF25R
	global_func _FF26R
	global_func _FF30R
 .align
 .pool
 .text
 .align
 .pool

@----------------------------------------------------------------------------
Sound_reset:
@----------------------------------------------------------------------------
	mov r1,#REG_BASE

	mov r0,#0xF1			@NR52: sound on first. The GBA takes no write to NR10-NR51 while it is off:
	strh r0,[r1,#REG_SGCNT_X]	@games that leave NR50, NR51 as the boot ROM does were silent or at 1/8
	ldr r0,=0x0002F377		@stop all channels, output ratio=full range. NR50,NR51 & GBA mixer
	str r0,[r1,#REG_SGCNT_L]
	ldr r2,=cpustate+32		@nr50
	strb r0,[r2]
	ldrh r0,[r1,#REG_SGBIAS]		@PSG sampled at 262 kHz (6-bit), not 32 kHz: the GB noise channel clocks
	orr r0,r0,#0xC000		@up to 262 kHz and aliases at 32 kHz (Kaeru no Tame ni coin: harsh buzz)
	strh r0,[r1,#REG_SGBIAS]


	mov r0,#0x0000
	strh r0,[r1,#REG_SG1CNT_L]	@NR10
	strh r0,[r1,#REG_SG1CNT_H]	@NR11,NR12, should read 0xF3BF
	strh r0,[r1,#REG_SG1CNT_X]	@(NR13),NR14, should read 0xBF00

	strh r0,[r1,#REG_SG2CNT_L]	@NR21,NR22
	strh r0,[r1,#REG_SG2CNT_H]	@NR24

	mov r2,#0x40			@(bank 1: _FF1AW)
	strh r2,[r1,#REG_SG3CNT_L]	@NR30, should read 0x7F
	strh r0,[r1,#REG_SG3CNT_H]	@NR31,NR32 should read 0x9FFF
	strh r0,[r1,#REG_SG3CNT_X]	@NR33, should read 0xBF

	strh r0,[r1,#REG_SG4CNT_L]	@NR41,NR42
	strh r0,[r1,#REG_SG4CNT_H]	@NR43,NR44

	b sq_normal

@----------------------------------------------------------------------------
_FF10W:@		NR10 - Channel 1 Sweep register
@----------------------------------------------------------------------------
	mov addy,#REG_BASE
	strb r0,[addy,#REG_SG1CNT_L]
	mov pc,lr
@----------------------------------------------------------------------------
_FF11W:@		NR11 - Channel 1 Sound length/Wave pattern duty
@----------------------------------------------------------------------------
	mov addy,#REG_BASE
	strb r0,[addy,#REG_SG1CNT_H]
	strb_ r0,sound_shadow+0
	mov pc,lr
@----------------------------------------------------------------------------
_FF12W:@		NR12 - Channel 1 Volume Envelope
@----------------------------------------------------------------------------
	mov addy,#REG_BASE
	strb r0,[addy,#REG_SG1CNT_H+1]
	mov pc,lr
@----------------------------------------------------------------------------
_FF13W:@		NR13 - Channel 1 Frequency lo
@----------------------------------------------------------------------------
	.macro sq_to nr,to		@r1 = io_write_tbl
	ldr r2,=\to
	str r2,[r1,#0x\nr*4]
	.endm
	mov addy,#REG_BASE
	strb r0,[addy,#REG_SG1CNT_X]
	strb_ r0,sound_shadow+1
	cmp r0,#0xFF
	movne pc,lr
	ldr r1,=io_write_tbl		@131 kHz, if NR14 has 7 or gets it next (_FF14W_7FF)
	sq_to 13,_FF13W_7FF
	sq_to 14,_FF14W_7FF
	ldrb_ r1,sound_shadow+2
	and r1,r1,#7
	cmp r1,#7
	moveq r1,#0xFE
	streqb r1,[addy,#REG_SG1CNT_X]
	mov pc,lr
@----------------------------------------------------------------------------
_FF14W:@		NR14 - Channel 1 Frequency hi
@----------------------------------------------------------------------------
	mov addy,#REG_BASE
	strb r0,[addy,#REG_SG1CNT_X+1]
	strb_ r0,sound_shadow+2
	mov pc,lr

@----------------------------------------------------------------------------
_FF16W:@		NR21 - Channel 2 Sound Length/Wave Pattern Duty
@----------------------------------------------------------------------------
	mov addy,#REG_BASE
	strb r0,[addy,#REG_SG2CNT_L]
	strb_ r0,sound_shadow+3
	mov pc,lr
@----------------------------------------------------------------------------
_FF17W:@		NR22 - Channel 2 Volume Envelope
@----------------------------------------------------------------------------
	mov addy,#REG_BASE
	strb r0,[addy,#REG_SG2CNT_L+1]
	mov pc,lr
@----------------------------------------------------------------------------
_FF18W:@		NR23 - Channel 2 Frequency lo
@----------------------------------------------------------------------------
	mov addy,#REG_BASE
	strb r0,[addy,#REG_SG2CNT_H]
	strb_ r0,sound_shadow+4
	cmp r0,#0xFF
	movne pc,lr
	ldr r1,=io_write_tbl		@(as _FF13W)
	sq_to 18,_FF18W_7FF
	sq_to 19,_FF19W_7FF
	ldrb_ r1,sound_shadow+5
	and r1,r1,#7
	cmp r1,#7
	moveq r1,#0xFE
	streqb r1,[addy,#REG_SG2CNT_H]
	mov pc,lr
@----------------------------------------------------------------------------
_FF19W:@		NR24 - Channel 2 Frequency hi
@----------------------------------------------------------------------------
	mov addy,#REG_BASE
	strb r0,[addy,#REG_SG2CNT_H+1]
	strb_ r0,sound_shadow+5
	mov pc,lr
	@NR14, NR24 after NR13, NR23 = $FF. Frequency $7FF, 131 kHz, goes to the GBA as $7FE, 65 kHz: nobody hears either,
	@and games play recorded sounds by the volume of such a channel (Gauntlet II: NR12 and NR22, 5,000 times a second).
	@The GBA looks at its channels 262144 times a second, twice in a wave of 131 kHz and always at the same places in it:
	@such a sound was twice as loud, right, or silent, by the moment it started. In a wave of 65 kHz it is four places,
	@and with a duty of 75 % always three of them high. With 50 % (Gensan Quiz) the halves cancel out on the GBA, whose
	@channels swing around the middle: 75 % as long as it runs.
	@Medarot 3 to 5, Telefang and Pocket Monsters Crystal let the wave run at $7FF for so many cycles, to a place where it
	@is high, and hold it there: they start the channel again, with $1FF or $000, 16,000 times a second, before it goes on.
	@Here it stood anywhere, and often the two channels cancelled out. So, behind such a run: the third start in a row with
	@the same frequency, none more than two lines after the one before: held, and the GBA goes on with the 65 kHz and the 75 %,
	@until NR13 or NR14 has another value or the sound is switched off.
	@The entries of io_write_tbl are the state: _7FF (NR13 is $FF, nothing yet), _pre (it runs), _first (NR13 is another one), _again (started with
	@that), _held. r0-r2,addy = ?
	.macro sq_handlers c,a,b,rf,rd,sd,sl,sh
_FF\a\()W_7FF:
	cmp r0,#0xFF
	moveq pc,lr			@(Medarot 4 writes it for every sample)
	ldr r1,=io_write_tbl
	sq_to \a,_FF\a\()W
	sq_to \b,_FF\b\()W
	b _FF\a\()W
_FF\b\()W_7FF:
	mov addy,#REG_BASE
	and r1,r0,#0x47			@(with the length counter, bit 6, it is a tone that goes off: music. NR11 would load the
	cmp r1,#7			@counter anew)
	movne r1,#0xFF			@as ever then, but NR13 stays $FF, and a 7 can still come: Yakouchuu starts with $FF
	strneb r1,[addy,#\rf]		@once and goes on with $87
	bne _FF\b\()W
	mov r1,#0xFE
	strb r1,[addy,#\rf]
	ldrb_ r1,sound_shadow+\sd
	and r2,r1,#0xC0
	cmp r2,#0x80
	orreq r1,r1,#0xC0
	streqb r1,[addy,#\rd]
	ldr r1,=io_write_tbl
	sq_to \a,_FF\a\()W_pre
	sq_to \b,_FF\b\()W_pre
	b _FF\b\()W
_FF\a\()W_pre:
	cmp r0,#0xFF
	moveq pc,lr
	ldrb_ r1,sound_shadow+\sd
	mov addy,#REG_BASE
	strb r1,[addy,#\rd]
	ldr r1,=io_write_tbl
	sq_to \a,_FF\a\()W
	sq_to \b,_FF\b\()W_first
	b _FF\a\()W
_FF\b\()W_pre:
	ldrb_ r1,sound_shadow+\sh
	mov addy,#REG_BASE
	cmp r1,r0
	streqb r0,[addy,#\rf+1]
	moveq pc,lr
	and r1,r0,#0x47
	cmp r1,#7
	beq _FF\b\()W
	mov r1,#0xFF			@$xFF
	strb r1,[addy,#\rf]
	ldrb_ r1,sound_shadow+\sd
	strb r1,[addy,#\rd]
_FF\b\()W_first:
	tst r0,#0x80
	beq 8f
	ldr_ r1,frame
	ldrb_ r2,scanline
	mov addy,#154			@(line 0 comes after line 153: Medarot 4 starts its sounds in the VBlank)
	mla r1,addy,r1,r2
	mov r1,r1,lsl#2			@SQ_STATE: when it was started, and how often since then
	ldr r2,=SQ_STATE+(\c-1)*4
	str r1,[r2]
	ldr r1,=io_write_tbl
	sq_to \a,_FF\a\()W_again
	sq_to \b,_FF\b\()W_again
	b _FF\b\()W
_FF\b\()W_again:
	ldrb_ r1,sound_shadow+\sh
	cmp r1,r0
	bne 8f
	ldr_ r1,frame
	ldrb_ r2,scanline
	mov addy,#154
	mla r1,addy,r1,r2
	ldr r2,=SQ_STATE+(\c-1)*4
	ldr addy,[r2]
	rsb addy,addy,r1,lsl#2		@lines * 4 - starts
	add addy,addy,#3
	cmp addy,#12
	bhs _FF\b\()W_first		@(too late: from here on)
	ldr addy,[r2]
	and addy,addy,#3
	add addy,addy,#1
	orr r1,addy,r1,lsl#2
	str r1,[r2]
	cmp addy,#2
	blo _FF\b\()W
	mov addy,#REG_BASE
	mov r1,#0xFE
	strb r1,[addy,#\rf]
	ldrb_ r1,sound_shadow+\sd
	orr r1,r1,#0xC0
	strb r1,[addy,#\rd]
	ldr r1,=io_write_tbl
	sq_to \b,_FF\b\()W_held
_FF\b\()W_held:
	ldrb_ r1,sound_shadow+\sh
	mov addy,#REG_BASE
	cmp r1,r0
	orreq r1,r0,#7
	streqb r1,[addy,#\rf+1]
	moveq pc,lr
	ldrb_ r1,sound_shadow+\sd
	strb r1,[addy,#\rd]
8:	mov addy,#REG_BASE		@(it is anything here)
	ldrb_ r1,sound_shadow+\sl	@as ever. NR13 is $FF (it was not written now): perhaps the next run
	strb r1,[addy,#\rf]
	cmp r1,#0xFF
	ldr r1,=io_write_tbl
	ldreq r2,=_FF\a\()W_7FF
	ldrne r2,=_FF\a\()W
	str r2,[r1,#0x\a*4]
	ldreq r2,=_FF\b\()W_7FF
	ldrne r2,=_FF\b\()W
	str r2,[r1,#0x\b*4]
	mov pc,r2
_FF\a\()W_again:	@(and held)
	ldrb_ r1,sound_shadow+\sl
	cmp r1,r0
	moveq pc,lr
	mov addy,#REG_BASE
	ldrb_ r1,sound_shadow+\sd
	strb r1,[addy,#\rd]
	ldrb_ r1,sound_shadow+\sh	@(the frequency's upper bits, without a start)
	bic r1,r1,#0x80
	strb r1,[addy,#\rf+1]
	ldr r1,=io_write_tbl
	sq_to \a,_FF\a\()W
	sq_to \b,_FF\b\()W
	b _FF\a\()W
	.ltorg
	.endm
	sq_handlers 1,13,14,REG_SG1CNT_X,REG_SG1CNT_H,0,1,2
	sq_handlers 2,18,19,REG_SG2CNT_H,REG_SG2CNT_L,3,4,5
sq_normal:	@the sound is switched off, or a game starts: NR13, NR14, NR23, NR24 as ever. r1,r2 = ?
	ldr r1,=io_write_tbl
	ldr r2,=_FF13W
	str r2,[r1,#0x13*4]
	ldr r2,=_FF14W
	str r2,[r1,#0x14*4]
	ldr r2,=_FF18W
	str r2,[r1,#0x18*4]
	ldr r2,=_FF19W
	str r2,[r1,#0x19*4]
	bx lr
	.ltorg

@----------------------------------------------------------------------------
_FF1AW:@		NR30 - Channel 3 Sound on/off
@----------------------------------------------------------------------------
	mov addy,#REG_BASE
	and r0,r0,#0x80			@Bank 1 is always the one that plays, and bank 0, which the GBA then shows at
	orr r0,r0,#0x40			@90-9F, holds the wave as the game wrote it: the GBA turns the one that plays
	strb r0,[addy,#REG_SG3CNT_L]
	mov pc,lr
@----------------------------------------------------------------------------
_FF1BW:@		NR31 - Channel 3 Sound Length
@----------------------------------------------------------------------------
	mov addy,#REG_BASE
	strb r0,[addy,#REG_SG3CNT_H]
	strb_ r0,sound_shadow+6
	mov pc,lr
@----------------------------------------------------------------------------
_FF1CW:@		NR32 - Channel 3 Select output level
@----------------------------------------------------------------------------
	mov addy,#REG_BASE
	and r0,r0,#0x60
	strb r0,[addy,#REG_SG3CNT_H+1]
	mov pc,lr
@----------------------------------------------------------------------------
_FF1DW:@		NR33 - Channel 3 Frequency lo
@----------------------------------------------------------------------------
	mov addy,#REG_BASE
	strb r0,[addy,#REG_SG3CNT_X]
	strb_ r0,sound_shadow+7
	mov pc,lr
@----------------------------------------------------------------------------
_FF1EW:@		NR34 - Channel 3 Frequency hi
@----------------------------------------------------------------------------
	mov addy,#REG_BASE
	strb_ r0,sound_shadow+8
	tst r0,#0x80			@start: the wave from bank 0 to bank 1 (_FF1AW). Written to it only here, it is
	ldrneb r1,[addy,#REG_SG3CNT_L]	@whole and from its beginning whenever the game wrote it, or a byte of it: Ninja
	tstne r1,#0x80			@Taro and Rolan's Curse do after NR30 = $80, and Star Hawk's one byte would go
	beq 1f				@to a wave turned by some notes
	stmfd sp!,{r3-r6}
	add r1,addy,#REG_SGWR0_L
	ldmia r1,{r3-r6}
	mov r2,#0			@(off, so that bank 0 does not turn)
	strb r2,[addy,#REG_SG3CNT_L]
	stmia r1,{r3-r6}
	mov r2,#0xC0
	strb r2,[addy,#REG_SG3CNT_L]
	ldmfd sp!,{r3-r6}
1:	strb r0,[addy,#REG_SG3CNT_X+1]
	mov pc,lr

@----------------------------------------------------------------------------
_FF30W:@		Channel 3 wave data
@----------------------------------------------------------------------------
	mov r1,#REG_BASE
	ldrb addy,[r1,#REG_SGCNT_X]
	add r2,r2,#0x60			@GB 30-3F, GBA 90-9F: bank 0 (_FF1AW)
	tst addy,#4			@lost while it plays. (VBA-M: the bit stays when NR30 turns it off, _FF26R)
	ldrneb addy,[r1,#REG_SG3CNT_L]
	tstne addy,#0x80
	streqb r0,[r1,r2]
	mov pc,lr

@----------------------------------------------------------------------------
_FF20W:@		NR41 - Channel 4 Sound Length
@----------------------------------------------------------------------------
	mov addy,#REG_BASE
	strb r0,[addy,#REG_SG4CNT_L]
	mov pc,lr
@----------------------------------------------------------------------------
_FF21W:@		NR42 - Channel 4 Volume Envelope
@----------------------------------------------------------------------------
	mov addy,#REG_BASE
	strb r0,[addy,#REG_SG4CNT_L+1]
	mov pc,lr
@----------------------------------------------------------------------------
_FF22W:@		NR43 - Channel 4 Polynomial Counter
@----------------------------------------------------------------------------
	mov addy,#REG_BASE
	strb r0,[addy,#REG_SG4CNT_H]
	mov pc,lr
@----------------------------------------------------------------------------
_FF23W:@		NR44 - Channel 4 Counter/consecutive; Inital
@----------------------------------------------------------------------------
	mov addy,#REG_BASE
	strb r0,[addy,#REG_SG4CNT_H+1]
	mov pc,lr

@----------------------------------------------------------------------------
_FF24W:@		NR50 - Channel control / ON-OFF / Volume
@----------------------------------------------------------------------------
	strb_ r0,nr50
	mov addy,#REG_BASE
	strb r0,[addy,#REG_SGCNT_L]
	mov pc,lr
@----------------------------------------------------------------------------
_FF25W:@		NR51 - Selection of Sound output terminal
@----------------------------------------------------------------------------
	mov addy,#REG_BASE
	strb r0,[addy,#REG_SGCNT_L+1]
	mov pc,lr
@----------------------------------------------------------------------------
_FF26W:@		NR52 - Sound on/off
@----------------------------------------------------------------------------
	mov addy,#REG_BASE
	ldrb r1,[addy,#REG_SGCNT_X]
	eor r2,r1,r0
	tst r2,#0x80
	bne wave_power
0:	and r1,r1,r0
	tst r1,#0x80			@off, or on again: NR50 is 0. What was written to it meanwhile is lost, and
	moveq r1,#0			@a game that reads it back must see that: Ninja Taro and Rolan's Curse write
	streqb_ r1,nr50			@it only if it is not as it should be, and were nearly silent
	tst r0,#0x80			@on: the GB channels at 100 % again (in mGBA, sound off sets them to 25 %)
	movne r0,#2
	strneb r0,[addy,#REG_SGCNT_H]
	mov pc,lr
wave_power:
	stmfd sp!,{r1,lr}
	bl sq_normal
	ldmfd sp!,{r1,lr}
	@NR52 changes. Off, the GBA selects bank 0 and shows bank 1: the wave goes there before that, and
	stmfd sp!,{r3-r6}		@back when it is on again, as the game may write it meanwhile. As little as
	tst r0,#0x80			@possible after that: the GBA's length counters start with it
	moveq r2,#0x40
	streqb r2,[addy,#REG_SG3CNT_L]
	add r2,addy,#REG_SGWR0_L
	ldmia r2,{r3-r6}
	strneb r0,[addy,#REG_SGCNT_X]	@on
	moveq r2,#0
	movne r2,#0x40
	strb r2,[addy,#REG_SG3CNT_L]
	add r2,addy,#REG_SGWR0_L
	stmia r2,{r3-r6}
	ldmfd sp!,{r3-r6}
	streqb r0,[addy,#REG_SGCNT_X]	@off
	b 0b

@----------------------------------------------------------------------------


@----------------------------------------------------------------------------
_FF10R:@		NR10 - Channel 1 Sweep register
@----------------------------------------------------------------------------
	mov r1,#REG_BASE
	ldrb r0,[r1,#REG_SG1CNT_L]
	orr r0,r0,#0x80		@unused bit reads as 1
	mov pc,lr
@----------------------------------------------------------------------------
_FF11R:@		NR11 - Channel 1 Sound length/Wave pattern duty
@----------------------------------------------------------------------------
	mov r1,#REG_BASE
	ldrb r0,[r1,#REG_SG1CNT_H]
	mov pc,lr
@----------------------------------------------------------------------------
_FF12R:@		NR12 - Channel 1 Volume Envelope
@----------------------------------------------------------------------------
	mov r1,#REG_BASE
	ldrb r0,[r1,#REG_SG1CNT_H+1]
	mov pc,lr
@----------------------------------------------------------------------------
_FF13R:@		NR13 - Channel 1 Frequency lo
@----------------------------------------------------------------------------
	mov r1,#REG_BASE
	ldrb r0,[r1,#REG_SG1CNT_X]
	mov pc,lr
@----------------------------------------------------------------------------
_FF14R:@		NR14 - Channel 1 Frequency hi
@----------------------------------------------------------------------------
	mov r1,#REG_BASE
	ldrb r0,[r1,#REG_SG1CNT_X+1]
	mov pc,lr

@----------------------------------------------------------------------------
_FF16R:@		NR21 - Channel 2 Sound Length/Wave Pattern Duty
@----------------------------------------------------------------------------
	mov r1,#REG_BASE
	ldrb r0,[r1,#REG_SG2CNT_L]
	mov pc,lr
@----------------------------------------------------------------------------
_FF17R:@		NR22 - Channel 2 Volume Envelope
@----------------------------------------------------------------------------
	mov r1,#REG_BASE
	ldrb r0,[r1,#REG_SG2CNT_L+1]
	mov pc,lr
@----------------------------------------------------------------------------
_FF18R:@		NR23 - Channel 2 Frequency lo
@----------------------------------------------------------------------------
	mov r1,#REG_BASE
	ldrb r0,[r1,#REG_SG2CNT_H]
	mov pc,lr
@----------------------------------------------------------------------------
_FF19R:@		NR24 - Channel 2 Frequency hi
@----------------------------------------------------------------------------
	mov r1,#REG_BASE
	ldrb r0,[r1,#REG_SG2CNT_H+1]
	mov pc,lr

@----------------------------------------------------------------------------
_FF1AR:@		NR30 - Channel 3 Sound on/off
@----------------------------------------------------------------------------
	mov r1,#REG_BASE
	ldrb r0,[r1,#REG_SG3CNT_L]
	and r0,r0,#0x80
	orr r0,r0,#0x7F		@unused bits read as 1
	mov pc,lr
@----------------------------------------------------------------------------
_FF1BR:@		NR31 - Channel 3 Sound Length
@----------------------------------------------------------------------------
	mov r1,#REG_BASE
	ldrb r0,[r1,#REG_SG3CNT_H]
	mov pc,lr
@----------------------------------------------------------------------------
_FF1CR:@		NR32 - Channel 3 Select output level
@----------------------------------------------------------------------------
	mov r1,#REG_BASE
	ldrb r0,[r1,#REG_SG3CNT_H+1]
	and r0,r0,#0x60
	orr r0,r0,#0x9F		@unused bits read as 1
	mov pc,lr
@----------------------------------------------------------------------------
_FF1DR:@		NR33 - Channel 3 Frequency lo
@----------------------------------------------------------------------------
	mov r1,#REG_BASE
	ldrb r0,[r1,#REG_SG3CNT_X]
	mov pc,lr
@----------------------------------------------------------------------------
_FF1ER:@		NR34 - Channel 3 Frequency hi
@----------------------------------------------------------------------------
	mov r1,#REG_BASE
	ldrb r0,[r1,#REG_SG3CNT_X+1]
	mov pc,lr

@----------------------------------------------------------------------------
_FF30R:@		Channel 3 wave data
@----------------------------------------------------------------------------
	mov r1,#REG_BASE
	add r2,r2,#0x60			@GB 30-3F, GBA 90-9F: bank 0 (_FF1AW)
	ldrb r0,[r1,r2]
	mov pc,lr

@----------------------------------------------------------------------------
_FF20R:@		NR41 - Channel 4 Sound Length
@----------------------------------------------------------------------------
	mov r0,#0xFF		@write-only, reads as $FF
	mov pc,lr
@----------------------------------------------------------------------------
_FF21R:@		NR42 - Channel 4 Volume Envelope
@----------------------------------------------------------------------------
	mov r1,#REG_BASE
	ldrb r0,[r1,#REG_SG4CNT_L+1]
	mov pc,lr
@----------------------------------------------------------------------------
_FF22R:@		NR43 - Channel 4 Polynomial Counter
@----------------------------------------------------------------------------
	mov r1,#REG_BASE
	ldrb r0,[r1,#REG_SG4CNT_H]
	mov pc,lr
@----------------------------------------------------------------------------
_FF23R:@		NR44 - Channel 4 Counter/consecutive; Inital
@----------------------------------------------------------------------------
	mov r1,#REG_BASE
	ldrb r0,[r1,#REG_SG4CNT_H+1]
	and r0,r0,#0x40		@only the length enable bit is readable
	orr r0,r0,#0xBF
	mov pc,lr

@----------------------------------------------------------------------------
_FF24R:@		NR50 - Channel control / ON-OFF / Volume
@----------------------------------------------------------------------------
	mov r1,#REG_BASE
	ldrb r1,[r1,#REG_SGCNT_X]	@sound off: 0
	ldrb_ r2,autoborderstate	@(but in the SGB border's dry run Satoru has it off: main.c autoborder_frame)
	cmp r2,#1
	orreq r1,r1,#0x80
	ldrb_ r0,nr50			@as written: SOUNDCNT_L reads the Vin bits 3 and 7 as 0, and
	tst r1,#0x80			@Animaniacs fades out until NR50 reads $88 (black after the intro)
	moveq r0,#0
	mov pc,lr
@----------------------------------------------------------------------------
_FF25R:@		NR51 - Selection of Sound output terminal
@----------------------------------------------------------------------------
	mov r1,#REG_BASE
	ldrb r0,[r1,#REG_SGCNT_L+1]
	mov pc,lr
@----------------------------------------------------------------------------
_FF26R:@		NR52 - Sound on/off
@----------------------------------------------------------------------------
	mov r1,#REG_BASE
	ldrb r0,[r1,#REG_SGCNT_X]
	@work around for bugs in VBA-M, fixes Zelda Oracles games when running in that emulator
	ldrb r2,[r1,#REG_SG3CNT_L]	@is channel 3 "play" flag off?
	tst r2,#0x80
	biceq r0,#0x04				@clear "channel 3 is playing" bit
	orr r0,r0,#0x70		@unused bits read as 1
	mov pc,lr

@----------------------------------------------------------------------------
	@.end

