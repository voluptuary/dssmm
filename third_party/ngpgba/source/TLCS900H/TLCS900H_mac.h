//
//  TLCS900H_mac.h
//  TLCS900H
//
//  Created by Fredrik Ahlström on 2008-04-02.
//  Copyright © 2008-2026 Fredrik Ahlström. All rights reserved.
//
#if !__ASSEMBLER__
	#error This header file is only for use in assembly files!
#endif

#include "TLCS900H.i"

	.macro t9fetch count
#ifdef GBA
	subs t9cycles,t9cycles,#(\count)*T9CYCLE
	b tlcsLoop
#else
	t9fetchR \count
#endif
	.endm

	.macro t9fetchR count
//	t9fetch \count
	subs t9cycles,t9cycles,#(\count)*T9CYCLE
	ldrbpl t9opCode,[t9pc],#1
	ldrpl pc,[t9ptr,t9opCode,lsl#2]
	b tlcsEnd
	.endm

	.macro t9eatcycles count
	sub t9cycles,t9cycles,#(\count)*T9CYCLE
	.endm
