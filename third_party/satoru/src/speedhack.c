#include "includes.h"

typedef enum
{
	Nothing = 0,
	Io,
	Immediate,
	Absolute,
	ConditionalBranch,
	UnconditionalBranch,
	ConditionalJump,
	UnconditionalJump,
	ConditionalReturn,
	UnconditionalReturn,
	ChangesA,
	ReadsBC,
	ReadsHL,
	ReadsDE,
	CB,
	Reject
} INS_FLAGS;


//00 = no extra data in instruction
//01 = zeropage/io
//02 = immediate value (8-bit or 16-bit)
//03 = absolute address (16-bit value)
//04 = conditional branch
//05 = unconditional branch
//06 = conditional jump
//07 = unconditional jump
//08 = conditional return
//09 = unconditional return
//0A = changes value of A or HL to something besides a constant
//0B = reads from (bc)
//0C = reads from (hl)
//0D = reads from (de)
//0E = 
//0F = reject
//00 = length 0  (never happens)
//10 = length 1
//20 = length 2
//30 = length 3
//00 = is a read
//40 = Changes A to a constant or value from memory
//80 = is a write  (reject for now)
//C0 = is an increment  (reject for now)

//  NOP     LD BC,nn	LD (BC),A   INC BC      INC B       DEC B       LD B,n      RLC A       LD (nn),SP  ADD HL,BC   LD A,(BC)   DEC BC      INC C       DEC C       LD C,n      RRC A
//  STOP    LD DE,nn    LD (DE),A   INC DE      INC D       DEC D       LD D,n      RL A        JR n        ADD HL,DE   LD A,(DE)   DEC DE      INC E       DEC E       LD E,n      RR A
// JR NZ,n  LD HL,nn    LDI (HL),A  INC HL      INC H       DEC H       LD H,n      DAA         JR Z,n      ADD HL,HL   LDI A,(HL)  DEC HL      INC L       DEC L       LD L,n      CPL
// JR NC,n  LD SP,nn    LDD (HL),A  INC SP      INC (HL)    DEC (HL)    LD (HL),n   SCF         JR C,n      ADD HL,SP   LDD A,(HL)  DEC SP      INC A       DEC A       LD A,n      CCF
// LD B,B   LD B,C      LD B,D      LD B,E      LD B,H      LD B,L      LD B,(HL)   LD B,A      LD C,B      LD C,C      LD C,D      LD C,E      LD C,H      LD C,L      LD C,(HL)   LD C,A
// LD D,B   LD D,C      LD D,D      LD D,E      LD D,H      LD D,L      LD D,(HL)   LD D,A      LD E,B      LD E,C      LD E,D      LD E,E      LD E,H      LD E,L      LD E,(HL)   LD E,A
// LD H,B   LD H,C      LD H,D      LD H,E      LD H,H      LD H,L      LD H,(HL)   LD H,A      LD L,B      LD L,C      LD L,D      LD L,E      LD L,H      LD L,L      LD L,(HL)   LD L,A
//LD (HL),B LD (HL),C   LD (HL),D   LD (HL),E   LD (HL),H   LD (HL),L   HALT        LD (HL),A   LD A,B      LD A,C      LD A,D      LD A,E      LD A,H      LD A,L      LD A,(HL)   LD A,A
// ADD A,B  ADD A,C     ADD A,D     ADD A,E     ADD A,H     ADD A,L     ADD A,(HL)  ADD A,A     ADC A,B     ADC A,C     ADC A,D     ADC A,E     ADC A,H     ADC A,L     ADC A,(HL)  ADC A,A
// SUB A,B  SUB A,C     SUB A,D     SUB A,E     SUB A,H     SUB A,L     SUB A,(HL)  SUB A,A     SBC A,B     SBC A,C     SBC A,D     SBC A,E     SBC A,H     SBC A,L     SBC A,(HL)  SBC A,A
// AND B    AND C       AND D       AND E       AND H       AND L       AND (HL)    AND A       XOR B       XOR C       XOR D       XOR E       XOR H       XOR L       XOR (HL)    XOR A
// OR B     OR C        OR D        OR E        OR H        OR L        OR (HL)     OR A        CP B        CP C        CP D        CP E        CP H        CP L        CP (HL)     CP A
//RET NZ    POP BC      JP NZ,nn    JP nn       CALL NZ,nn  PUSH BC     ADD A,n     RST 0       RET Z       RET         JP Z,nn     *CB*        CALL Z,nn   CALL nn     ADC A,n     RST 8
//RET NC    POP DE      JP NC,nn    XX          CALL NC,nn  PUSH DE     SUB A,n     RST 10      RET C       RETI        JP C,nn     XX          CALL C,nn   XX          SBC A,n     RST 18
//LDH (n),A POP HL      LDH (C),A   XX          XX          PUSH HL     AND n       RST 20      ADD SP,d    JP (HL)     LD (nn),A   XX          XX          XX          XOR n       RST 28
//LDH A,(n) POP AF      XX          DI          XX          PUSH AF     OR n        RST 30      LDHL SP,d   LD SP,HL    LD A,(nn)   EI          XX          XX          CP n        RST 38

const u8 INS_TABLE[] =
{
//////  00   01   02   03   04   05   06   07   08   09   0A   0B   0C   0D   0E   0F
/*00*/0x10,0x32,0x9B,0x1F,0x1F,0x1F,0x22,0x1A,0x9F,0x1F,0x5B,0x1F,0x1F,0x1F,0x22,0x1A,
/*10*/0x1F,0x32,0x9D,0x1F,0x1F,0x1F,0x22,0x1A,0x25,0x1F,0x5D,0x1F,0x1F,0x1F,0x22,0x1A,
/*20*/0x24,0x32,0x9F,0x1F,0x1F,0x1F,0x22,0x1F,0x24,0x1F,0x5F,0x1F,0x1F,0x1F,0x22,0x1A,
/*30*/0x24,0x3F,0x9F,0x1F,0xDC,0xDF,0xAC,0x10,0x24,0x1F,0x5F,0x1F,0x1F,0x1F,0x62,0x10,
/*40*/0x10,0x10,0x10,0x10,0x10,0x10,0x1C,0x10,0x10,0x10,0x10,0x10,0x10,0x10,0x1C,0x10,
/*50*/0x10,0x10,0x10,0x10,0x10,0x10,0x1C,0x10,0x10,0x10,0x10,0x10,0x10,0x10,0x1C,0x10,
/*60*/0x1A,0x1A,0x1A,0x1A,0x10,0x1A,0x1A,0x1A,0x1A,0x1A,0x1A,0x1A,0x1A,0x10,0x1A,0x1A,
/*70*/0x9C,0x9C,0x9C,0x9C,0x9C,0x9C,0x1F,0x9C,0x1A,0x1A,0x1A,0x1A,0x1A,0x1A,0x5C,0x10,
/*80*/0x1A,0x1A,0x1A,0x1A,0x1A,0x1A,0x1A,0x1A,0x1A,0x1A,0x1A,0x1A,0x1A,0x1A,0x1A,0x1A,
/*90*/0x1A,0x1A,0x1A,0x1A,0x1A,0x1A,0x1A,0x50,0x1A,0x1A,0x1A,0x1A,0x1A,0x1A,0x1A,0x1A,
/*A0*/0x1A,0x1A,0x1A,0x1A,0x1A,0x1A,0x1C,0x10,0x1A,0x1A,0x1A,0x1A,0x1A,0x1A,0x1A,0x50,
/*B0*/0x1A,0x1A,0x1A,0x1A,0x1A,0x1A,0x1C,0x10,0x10,0x10,0x10,0x10,0x10,0x10,0x1C,0x10,
/*C0*/0x18,0x1F,0x26,0x27,0x2F,0x1F,0x2A,0x1F,0x18,0x19,0x26,0x2E,0x2F,0x2F,0x2A,0x1F,
/*D0*/0x18,0x1F,0x26,0x1F,0x2F,0x1F,0x2A,0x1F,0x18,0x19,0x26,0x1F,0x2F,0x1F,0x2A,0x1F,
/*E0*/0xA1,0x1F,0x9B,0x1F,0x1F,0x1F,0x2A,0x1F,0x3F,0x1F,0xB3,0x1F,0x1F,0x1F,0x2A,0x1F,
/*F0*/0x61,0x1F,0x1F,0x1F,0x1F,0x1F,0x2A,0x1F,0x22,0x1F,0x73,0x10,0x1F,0x1F,0x22,0x1F
};


/*
speedhacks TODO:


back:
21 xx xx	ld hl,nnnn
CB 46		bit 0,(hl)
20 xx	jr nz ahead
18 xx	jr back
ahead:
DONE

back:
ld a,(ff00+A7)
or a
ret nz
jr back
DONE

back:
ld a,(nnnn)
cp b
ret nz
jr back
DONE

back:
ld a, (ff00 + B8)
and a
jp nz, 2D14
ld a, (FF00 + A9)
cp a,3
jr nz, back
DONE

back:
ld a,(nnnn)
cp c
jr z, back

back:
jr back

back:
ld hl,C138
ld a,(C0CF)
cp (hl)
jr c,back

ld a,(nnnn)
or a
jp nz, back

ld a,(ff00+41)
and 3
dec a
ret z
jr back

ei
ld a,(C12E)
and a
jr z,back


(taito)

ld a,(FF00+9E)
CB 7F   bit 7,a
jr z,  back
ld a,(FF00 + 40)
bit 7,a
jr nz, back



ld a (FF00+41)
and 4
jr z, back
*/


#if SPEEDHACKS_NEW

/*
call_quickhackfinder:
	@r0 = hack number
	@new code was added, TESTME
	@was hack used?
	ldr addy,=speedhacks
	add addy,addy,r0,lsl#4
	ldr   r1,[addy,#4]
	tst   r1,#0x0000FF00 @test hack was used
	beq 0f
	
	bic r1,r1,#0x00FF0000 @clear frames_hack_not_used
	bic r1,r1,#0x0000FF00 @clear hack was used
	str r1,[addy,#4]
	@check if we're installing the PPU hack
	ldr r0,=ppustat_
	ldrb r0,[r0]
	and r0,r0,#0x40
	mov r0,r0,lsr#6
	@maybe include code to make it not pick itself again
	b set_cpu_hack
0:
	stmfd sp!,{r3,lr}
	mov r2,r0
	mov r0,m6502_pc
	ldr_ r1,lastbank
	
	blx_long speedhack_manager
	
	ldmfd sp!,{r3,pc}
*/

static const int LOOKBACK = 32;


	//01 = zp
	//02 = imm
	//03 = abs
	//04 = branch
	//05 = jump
	//06 = read hl
	//0F = reject
	//00 = length 0
	//10 = length 1
	//20 = length 2
	//30 = length 3
	//00 = is a read
	//40 = okay to do math on A after loading this
	//80 = is a write
	//C0 = is an increment

static __inline u8 ins_table(int ins)
{
	return INS_TABLE[ins];
	/*
	//whitelist of instructions:
	//20	jr nz
	//28	jr z
	//30	jr nc
	//38	jr c
	//7E	ld a,(hl)
	//A7	and a
	//B7	or a
	//BE	cp (hl)
	//BF	cp a
	//E6	and #
	//F0	ld a,(FF00 + nn)
	//FA	ld a,(nnnn)
	//FE	cp #nn
	switch (ins)
	{
		case 0x20:	//jr nz
			return 0x24;
		case 0x28:	//jr z
			return 0x24;
		case 0x30:	//jr nc
			return 0x24;
		case 0x38:	//jr c
			return 0x24;
		case 0x7E:	//ld a,(hl)
			return 0x16;
		case 0xA7:	//and a
			return 0x10;
		case 0xB7:	//or a
			return 0x10;
		case 0xBE:	//cp (hl)
			return 0x16;
		case 0xBF:	//cp a
			return 0x10;
		case 0xE6:	//and #
			return 0x22;
		case 0xF0:	//ld a,(FF00 + nn)
			return 0x21;
		case 0xFA:	//ld a,(nnnn)
			return 0x33;
		case 0xFE:	//cp #nn
			return 0x22;
	}
	return 0xFF;
	*/
}

/*
static __inline bool forward_branch_is_jump_back(const u8 *pc, int branchlength, int initpc_16, const u8 *lastbank)
{
	const u8* branch_dest=pc+2+branchlength;
	if ((ins_table(*branch_dest)&0x0F)==5)
	{
		int dest_addr=branch_dest[1]+branch_dest[2]*256;
		if (dest_addr<=initpc_16 && dest_addr>=initpc_16-LOOKBACK)
		{
			return true;
		}
	}
	return false;
}

static __inline bool forward_branch_is_jump_back_2(const u8 *pc, int branchlength, int start_16)
{
	const u8* branch_dest=pc+2+branchlength;
	if ((ins_table(*branch_dest)&0x0F)==5)
	{
		int dest_addr=branch_dest[1]+branch_dest[2]*256;
		if (dest_addr==start_16)
		{
			return true;
		}
	}
	return false;
}
*/

static __inline int gets8(const u8 *p, int i)
{
	return ((const s8*)p)[i];
}

static __inline int getu16(const u8 *p, int i)
{
	return p[i] + p[i+1] * 0x100;
}

static const u8 *find_first_instruction(const u8 *initpc, const u8 *lastbank, const u8 **branchpc)
{
	const u8 *pc_limit=initpc+LOOKBACK - 2;
	const u8 *pc=initpc;
	int init_pc_16=initpc-lastbank;
	while (pc < pc_limit)
	{
		u8 ins=ins_table(*pc);
		int len=(ins>>4)&3;
		int action=ins&0x0F;
		int targetPc = -1;
		
		if (*pc == 0x2A || *pc == 0x3A || *pc == 0x23 || *pc == 0x2B)
		{
			//ld a,(hl+), ld a,(hl-), inc hl, dec hl: find_hack takes them where the loop loads HL
			pc++;
			continue;
		}
		switch (action)
		{
			case Nothing:
				break;
			case Io:
				break;
			case Immediate:
				break;
			case Absolute:
				break;
			case ConditionalBranch:
			case UnconditionalBranch:
				{
					int branchLength = gets8(pc,1);
					targetPc = pc + 1 - lastbank + branchLength;
					
					//conditional branch backwards:
					//  to satisfy the loop rules:
					//	  must be <= to initial PC
					//    must be within LOOKBACK distance
					//  otherwise treat it as a non-looping branch
					//conditional branch forwards:
					//	there must be a later branch that satisfies the rules
					
					if (targetPc <= init_pc_16 && branchLength >= -LOOKBACK)
					{
						//accept it as a loop, then it needs further analysis
						*branchpc = pc;
						return pc + 2 + branchLength;
					}
				}
				//TODO
				break;
			case ConditionalJump:
			case UnconditionalJump:
				{
					targetPc = getu16(pc,1);
					int pc16 = pc - lastbank;
					int branchLength = targetPc - (pc16 + 3);
					
					if (targetPc <= init_pc_16 && branchLength >= -LOOKBACK)
					{
						//(this was the target + 1: the loop was read from its second byte, and
						//"ldh a,($41) / bit 1,a / jp nz" passed as a loop without a STAT read)
						*branchpc = pc;
						return pc + 3 + branchLength;
					}
				}
				break;
			case ConditionalReturn:
				break;
			case UnconditionalReturn:
				return NULL;
			case ChangesA:
				break;
			case ReadsBC:
				break;
			case ReadsHL:
				break;
			case ReadsDE:
				break;
			case CB:
				break;
			case Reject:
				return NULL;
		}
		pc+=len;
	}
	return NULL;
}
//regreads: reads through BC, DE and HL are allowed (the registers are the loop's: cpustate)
static const u8 *find_hack(const u8 *start_pc, const u8 *branchpc, const u8 *lastbank, int regreads)
{
	const u8 *pc = start_pc;
	int aDirty = 0;
	//HL where the loop itself has loaded it (ld hl,nn): what it reads through it is known then,
	//whatever the registers are, and it may count HL up or down (Muhammad Ali's Boxing waits in
	//"ld hl,$DE8C / ld a,(hl+) / or (hl) / jr z,out / ld a,($C0A2) / or a / jp z")
	int hlKnown = -1;
	//ld hl,sp+d: HL is the same in every pass (push, pop, call and whatever else moves SP are
	//rejected) and it is the stack, no register: what the loop reads through it is allowed as
	//with ld hl,nn. Compiled C waits so on a local variable (Magical Drop counts frames in
	//"ld a,($C0E2) / ld e,a / ld hl,sp+3 / ld a,e / cp (hl) / jp c,back"). Kept apart from an
	//address (HL_STACK): ld h,n or ld l,n after it leaves HL unknown. (The table had the
	//instruction as 3 bytes long and rejected.)
	const int HL_STACK = 0x1D000;
	//A is a constant: the instruction before was ld a,n or xor a, or a write of it (below)
	int aConst = 0;
	while (pc < branchpc)
	{
		u8 ins = ins_table(*pc);
		//breakpoint();
		int len = (ins >> 4) & 3;
		if (len == 0)
		{
			//shouldn't happen
			len = 1;
		}
		int action = (ins & 0x0F);
		int isWrite = (ins >> 6);
		if (aConst && (*pc == 0xEA || *pc == 0xE0))
		{
			//ld (nn),a / ldh (n),a of that constant into WRAM or HRAM: every pass writes the
			//same there, so the passes left out change nothing. Qix Adventure spends 56 % of
			//its time in "ei / ld a,1 / ld ($D00B),a / ld a,($C5DC) / cp d / jr nz,out /
			//ldh a,($BF) / cp e / jr z,back"
			int a = (*pc == 0xEA) ? getu16(pc, 1) : 0xFF00 + pc[1];
			if ((a >= 0xC000 && a < 0xE000) || (a >= 0xFF80 && a < 0xFFFF))
			{
				pc += len;
				continue;
			}
		}
		aConst = (*pc == 0x3E || *pc == 0xAF);
		if (*pc == 0x21)
		{
			hlKnown = getu16(pc, 1);
		}
		else if (*pc == 0xF8)
		{
			hlKnown = HL_STACK;
		}
		else if (hlKnown >= HL_STACK - 0x100 && (*pc == 0x26 || *pc == 0x2E))
		{
			hlKnown = -1;
		}
		else if (hlKnown >= 0)
		{
			int op = *pc;
			if (op == 0x2A || op == 0x3A || op == 0x23 || op == 0x2B)
			{
				if (op == 0x2A || op == 0x3A)
				{
					int a = hlKnown & 0xFFFF;
					if (a >= 0xFF00 && a < 0xFF80) return NULL;	//(no register polling this way)
					aDirty = 2;
				}
				hlKnown += (op == 0x2A || op == 0x23) ? 1 : -1;
				pc++;
				continue;
			}
			if (op == 0x26) hlKnown = (hlKnown & 0x00FF) | (pc[1] << 8);		//ld h,n
			else if (op == 0x2E) hlKnown = (hlKnown & 0xFF00) | pc[1];		//ld l,n
			else if (op >= 0x60 && op <= 0x6F && op != 0x64 && op != 0x6D) hlKnown = -1;	//ld h,r / ld l,r
		}
		//for now, reject all writes
		if (isWrite >= 2)
		{
			return NULL;
		}
		
		int addressOfRead = -1;
		
		switch (action)
		{
			case Nothing:
				break;
			case Io:
				addressOfRead = 0xFF00 + pc[1];
				break;
			case Immediate:
				break;
			case Absolute:
				addressOfRead = getu16(pc, 1);
				break;
			case ConditionalBranch:
			case UnconditionalBranch:
			case ConditionalJump:
			case UnconditionalJump:
				break;
			case ConditionalReturn:
				break;
			case UnconditionalReturn:
				return NULL;
			case ChangesA:
				aDirty |= 1;
				break;
			case ReadsBC:
				if (!regreads) return NULL;
				addressOfRead = STATE_BC;
				break;
			case ReadsHL:
				if (hlKnown >= 0)
				{
					addressOfRead = hlKnown & 0xFFFF;
					break;
				}
				if (!regreads) return NULL;
				addressOfRead = STATE_HL;
				break;
			case ReadsDE:
				if (!regreads) return NULL;
				addressOfRead = STATE_DE;
				break;
			case CB:
				{
					int b = pc[1];
					if (b >= 0x40 && b <= 0x7F)
					{
						if ((b & 0x07) == 6)
						{
							if (hlKnown >= 0)
							{
								addressOfRead = hlKnown & 0xFFFF;
							}
							else
							{
								if (!regreads) return NULL;
								addressOfRead = STATE_HL;
							}
						}
					}
					else if (b < 0x40 && (b & 0x07) == 7)
					{
						//rlc a ... srl a: work on A, as and n is
						aDirty |= 1;
					}
					else
					{
						return NULL;
					}
				}
				break;
			case Reject:
				return NULL;
		}
		if (isWrite == 1)
		{
			aDirty = 2;
		}
		
		//check if we are rejecting an IO read
		if (addressOfRead >= 0xFF00)
		{
			int addr = addressOfRead & 0xFF;
			if (addr < 0x80)
			{
				//timer, link, sound registers  (not joypad)
				if (addr >= 0x01 && addr < 0x40)
				{
					return NULL;
				}
				if (addr == 0x44 || addr == 0x41 || addr == 0x55 || addr == 0x56)
				{
					return NULL;
				}
			}
		}
		
		//rules for branches (TODO)
		pc += len;
	}
	if (aDirty == 1)
	{
		return NULL;
	}
	u8 ins2 = ins_table(*branchpc) & 0x0F;
	if (ins2 == ConditionalBranch || ins2 == UnconditionalBranch)
	{
		return branchpc + 2;
	}
	else
	{
		return branchpc + 1;
	}
}

/*
static const u8 *find_hack(const u8 *start_pc, const u8 *branchpc, int hl)
{
	const u8 *pc = start_pc;
	while (pc < branchpc)
	{
		u8 ins = ins_table(*pc);
		int len = (ins>>4)&3;
		int action = ins&0x0F;
		int addr = 0;
		//int iswrite = (ins>>6);
		switch (action)
		{
			case 0:
				break;
			case 1:
				addr = 0xFF00 + pc[1];
				break;
			case 2:
				break;
			case 3:
				addr = pc[1] + (pc[2] << 8);
				break;
			case 4:
			case 5:
			default:
				return NULL;
			case 6:
				addr = hl;
				break;
		}
		//check if the read is to a hardware register that could change
		if (addr >= 0xFF00 && addr < 0xFF80)
		{
			addr = addr & 0xFF;
			if (addr >= 0x01 && addr < 0x40)
			{
				return NULL;
			}
			if (addr == 0x44 || addr == 0x41 || addr == 0x55 || addr == 0x56)
			{
				return NULL;
			}
		}
		pc += len;
	}
	return branchpc + 2;
}
*/

/*
static const u8 *find_hack(const u8 *start_pc, const u8 *branchpc, const u8 *lastbank, int hacknum)
{
	int start_16=start_pc-lastbank;
	const int MAX_READS=16;
	const int MAX_WRITES=16;
	const int MAX_INCS=16;
	
	u16 *const incs= &SPEEDHACK_TEMP_BUF[0];
	u16 *const reads= &SPEEDHACK_TEMP_BUF[16];
	u16 *const writes= &SPEEDHACK_TEMP_BUF[32];
	
	int num_reads=0;
	int num_writes=0;
	int num_incs=0;
	int addr;

	int total_cycles=0;

	int math_a_okay=0;
	int last_instruction_was_increment=0;
	
	const u8 *pc=start_pc;
	if (start_pc==NULL) return NULL;
	while (pc<branchpc)
	{
		//check if an instruction disqualifies
		u8 ins=ins_table(*pc);
		int len=(ins>>4)&3;
		int action=ins&0x0F;
		int iswrite=(ins>>6);
		addr=-1;
		switch (action)
		{
		case 6:  //"math on A", for now just ASL A
			if (!math_a_okay) return NULL;
		case 0:  //implied addressing mode
		case 2:  //immediate addressing mode
			total_cycles+=2;
			break;
		case 1:  //zeropage addressing mode
			addr=pc[1];
			total_cycles+=3;
			break;
		case 3:  //absolute addressing mode
			addr=pc[1]+pc[2]*256;
			total_cycles+=4;
			break;
		case 4:  //branch
			total_cycles+=2;
			{
				int branchlength;
				if (last_instruction_was_increment)
				{
					return NULL;
				}
				branchlength=gets8(pc,1);
				if (forward_branch_is_jump_back_2(pc,gets8(pc,1),start_16))
				{
					total_cycles+=1;
					goto out_loop;
				}
				if (branchlength<0) return NULL;  //only the last branch can be a jump back
			}
			break;
		case 5:	//reject unconditional jumps except at end
		case 0x0F: //reject
		default:
			return NULL;
		}
		if (addr!=-1)
		{
			if (iswrite<2)  //is a read, or "Math on A is okay"
			{
				last_instruction_was_increment = 0;
				if (num_reads==MAX_READS) return NULL;
				reads[num_reads++]=addr;
			}
			else  //is a write or incrmenet
			{
				if ((addr>=0x2000 && addr<0x6000) || (addr>=0x8000)) return NULL;
				if (num_writes==MAX_WRITES) return NULL;
				writes[num_writes++]=addr;
			}
			if (iswrite==1)  //LDA zpg, imm, or abs
			{
				math_a_okay=1;
			}

			if (iswrite==3)  //is an increment
			{
				last_instruction_was_increment = 1;
				total_cycles+=2;
				if (num_incs==MAX_INCS) return NULL;
				incs[num_incs++]=addr;
			}
		}
		pc+=len;
	}
out_loop:
	if (pc!=branchpc) return NULL;
	
	if ((*pc & 0x1F)==0x10) //if it's a branch
	{
		if (last_instruction_was_increment)
		{
			return NULL;
		}
		int end_16=(pc-lastbank)+2;
		total_cycles+=3;
		if ((start_16 & 0xFF00) != (end_16 & 0xFF00))
		{
			total_cycles+=1;
		}
	}
	else	//it's a jump
	{
		total_cycles+=3;
	}
	
	
	//check read and write list for collisions
	if (num_reads!=0 && num_writes!=0)
	{
		int i,j;
		int a,b,lasta,lastb;
		lasta=-1;
		for (i=0;i<num_reads;i++)
		{
			a=reads[i];
			if (lasta==a) continue;
			lasta=a;
			lastb=-1;
			for (j=0;j<num_writes;j++)
			{
				b=writes[j];
				if (lastb==b) continue;
				lastb=b;
				if (a==b) return NULL;
			}
		}
	}
	{
		speedhack_T *hack=&speedhacks[hacknum];
		hack->hack_pc=branchpc;
		hack->num_incs=num_incs;
		total_cycles*=3;
		hack->cycles_per_iteration=total_cycles;
		hack->divider=(u32)((u64)0x100000000LL/(u64)total_cycles)+1;
	}
	memcpy32(&SPEEDHACK_INCS[hacknum*16],&incs[0],16*sizeof(u16));
	return branchpc;
}
*/


//A wait loop found in the code
typedef struct
{
	const u8 *start;	//its first instruction
	const u8 *hack[2];	//for install_speedhack: its other branch back to start (NULL if it has one only), and the one found:
				//put last, it counts if both are of one kind
	u32 sig;		//its first 3 bytes and the branch (opcode ^ offset): the same loop elsewhere in the code
				//has the same. (With the offset alone Wizardry Gaiden 3's "ld a,($DD97) / and c /
				//jr nz,-6" and the "... jr z,-6" behind it were one loop met at two places, and
				//the first got no hack.)
} loop_t;

//What quickhackfinder knows (EWRAM: QUICKHACK_STATE in equates.h, cleared by speedhack_reset)
typedef struct
{
	loop_t slot[2];		//the loops that have a hack: speedhack_pc's and speedhack_pc2's
	u32 rejected;		//sig of a loop that does not get the second hack for now
	u8 idle2;		//calls in a row in which the second hack was used less than MIN2 times
	u8 ever2;		//it was used MIN2 times in a call since it was put
	u8 looks;		//calls since the code was last looked at
	u8 rejage;		//calls since rejected was set: it is forgotten at REJECT
	u8 quiet;		//calls in a row without a use of a hack
	u8 pat;			//bit k: slot k's loop stands at another place too, so its pattern counts;
				//bit 4+k: has_copy has looked for one
	u8 duel;		//the two loops can't both have their hack (clash): 1 = the second has it for
				//this call, 2 = the first (as the second: that one is counted)
	u8 dcnt;		//duel: uses / 4 of the one that went first
	u32 csig[2];		//copies(): the last two loops looked for, and
	u8 cres;		//bit k: csig[k] has a copy
	u8 cnext;		//the entry the next one replaces
	u8 paired;		//the slots hold a pair (below): quickhackfinder is called every other frame, and
	u8 tick;		//bit 0: the next call is not a regular one, bit 7: a hack was used since the last
} quickhack_t;

extern quickhack_t QUICKHACK_STATE;
#define MIN2 36		//uses in the frames of a call from which the second hack is worth what it costs
#define IDLE2 14	//calls it may stay below that
#define LOOK 5		//while a hack is in use the code is looked at every 5th call
#define REJECT 56	//calls a loop stays rejected (a duel's loser: 255)
#define QUIETOUT 20	//calls without a use and without a loop met after which the hacks go
#define PAIROUT 60	//regular calls (four seconds) without a turn after which a pair's delay loop goes

static int is_jump(const u8 *hackpc)
{
	u8 op = hackpc[-1];	//(a branch has its offset here: -18 or more)
	return op == 0xC2 || op == 0xC3 || op == 0xCA || op == 0xD2 || op == 0xDA;
}

//pc is in a delay loop (delay_form) of a ROM bank other than bank 0: it gets a hack as a wait loop
//does, and where that ends the line this one does the passes of the line at once (install_speedhack
//with 4: gamespecific.s delay_apply, the code of _FC_delay). Such loops stand in 271 games (Pac-In-Time
//spends 48 % of its instructions in one, School Fighter 80 % of its time), mostly between Super Game
//Boy packets
static const u8 *delay_form(const u8 *after);
static int find_delay(const u8 *pc, loop_t *l)
{
	const u8 *p, *start;
	if ((u32)pc < 0x08000000) return 0;
	for (p = pc; p < pc + 20; p++)
	{
		u8 b = *p;
		if (b == 0x20)
		{
			start = delay_form(p + 2);
			if (start == NULL || start > pc) return 0;
			l->start = start;
			l->hack[0] = NULL;
			l->hack[1] = p + 2;
			l->sig = start[0] | (start[1] << 8) | (start[2] << 16) | ((p[0] ^ p[1]) << 24);
			return 1;
		}
		if (b != 0x00 && b != 0x0B && b != 0x1B && b != 0x2B && (b < 0x78 || b > 0x7D) && (b < 0xB0 || b > 0xB5) && b != 0xB7) return 0;
	}
	return 0;
}

//The loop from pc to its branch counts in A: add a,n and sub n are only taken as a compare, with a branch, cp n, and n or
//or a behind it. Where A is kept after it, it is a counter: Yars' Revenge counts 16 bits down in "ld a,($C086) / sub 1 /
//ld ($C086),a / jp nc,back". (The table had both as 1 byte long, so n was read as an instruction: this loop passed as a
//wait, a scanline for each pass, and the logo stayed for a minute.) Not in find_hack or find_loop: the stack is deepest
//there
static int __attribute__((noinline)) counts(const u8 *pc, const u8 *branchpc)
{
	while (pc < branchpc)
	{
		int len = (ins_table(*pc) >> 4) & 3;
		if (*pc == 0xC6 || *pc == 0xD6)
		{
			u32 op = pc[2], next = ins_table(op) & 0x0F;
			if (next != ConditionalBranch && next != ConditionalJump && next != ConditionalReturn
				&& op != 0xFE && op != 0xE6 && op != 0xA7 && op != 0xB7) return 1;
		}
		pc += len ? len : 1;
	}
	return 0;
}

//The wait loop at pc, if there is one.
//A loop can have two branches back to its start, and which one a waiting game takes is not in the
//code: Flintstones - King Rock Treasure Island takes both of "ldh a,($9E) / bit 7,a / jr z,-6 /
//ldh a,($40) / bit 7,a / jr nz,-12" in turn, Kirby's Dream Land only the second of "ldh a,($8C) /
//bit 5,a / jr nz,-6 / bit 6,a / jr nz,-10". So both get the hack: the first one of the loop, then
//the one found from pc, which the CPU is on its way to; of two of one kind (one offset each,
//install_speedhack) that one counts.
static int find_loop(const u8 *pc, const u8 *lastbank, int regreads, loop_t *l)
{
	const u8 *found, *b1, *b2, *other;
	const u8 *start = find_first_instruction(pc, lastbank, &found);
	if (start == NULL) return find_delay(pc, l);
	l->hack[1] = find_hack(start, found, lastbank, regreads);
	if (l->hack[1] == NULL) return find_delay(pc, l);
	l->start = start;
	l->hack[0] = NULL;
	l->sig = start[0] | (start[1] << 8) | (start[2] << 16) | ((found[0] ^ found[1]) << 24);
	//its first two branches back to start: the one that is not the one found
	if (find_first_instruction(start, lastbank, &b1) != start) return 1;
	l->sig = (l->sig & 0x00FFFFFF) | ((b1[0] ^ b1[1]) << 24);	//(the same from wherever it was found)
	other = b1;
	if (b1 == found)
	{
		u8 ins = ins_table(*b1) & 0x0F;
		b2 = b1 + ((ins == ConditionalJump || ins == UnconditionalJump) ? 3 : 2);
		if (find_first_instruction(b2, lastbank, &other) != start) return 1;
	}
	l->hack[0] = find_hack(start, other, lastbank, regreads);
	return 1;
}

//The loop stands at another place within 512 bytes too: the same wait written out again (Mask of
//Zorro waits for ($FF91) = 1 at $08BD and at $08ED, Judge Dredd has cp (hl) / jr z,-3 four times in a
//row). Only for ROM, and for loops short enough to have a pattern (install_speedhack). 30,000
//cycles: for a loop that is in use (quickhackfinder).
static int has_copy(const loop_t *l)
{
	const u8 *start = l->start, *p, *end = start + 512;
	int len = l->hack[1] - start, i;
	if (len < 3 || len > 9) return 0;
	if ((u32)start < 0x08000000 && (u32)(start - INSTANT_PAGES[0]) >= 0x4000) return 0;
	for (p = start - 512; p <= end; p++)
	{
		if (p[0] != start[0] || p == start) continue;
		for (i = 1; i < len && p[i] == start[i]; i++);
		if (i == len) return 1;
	}
	return 0;
}

//has_copy, remembered for the last two loops (a game going to and fro between two waits)
static int copies(quickhack_t *q, const loop_t *l)
{
	int k, r;
	for (k = 0; k < 2; k++)
	{
		if (q->csig[k] == l->sig) return (q->cres >> k) & 1;
	}
	r = has_copy(l);
	k = q->cnext & 1;
	q->cnext = !k;
	q->csig[k] = l->sig;
	q->cres = (q->cres & ~(1 << k)) | (r << k);
	return r;
}

//A delay loop that counts a register pair down, "[nop ...] dec rr / ld a,r / or r / jr nz" back to its
//first byte: what gamespecific.s hack_delayloops replaces in bank 0 (the jr nz becomes $FC there).
//after = the PC behind the jr nz -> the loop's first instruction, or NULL. Cart ROM only: bank 0's
//copy has its own, and RAM code can change.
static const u8 *delay_form(const u8 *after)
{
	int len, h;
	const u8 *p, *q;
	if ((u32)after < 0x08000000 || after[-2] != 0x20) return NULL;
	len = 0x100 - after[-1];	//the loop with its jr
	if (len < 5 || len > 20) return NULL;
	q = after - 5;
	for (p = after - len; p < q; p++)
	{
		if (*p != 0x00) return NULL;
	}
	if (q[0] != 0x0B && q[0] != 0x1B && q[0] != 0x2B) return NULL;
	h = (q[0] >> 4) * 2;	//the pair's high register; ld a,high / or low (or a), or ld a,low / or high
	if (q[1] == 0x78 + h && (q[2] == 0xB1 + h || q[2] == 0xB7)) return after - len;
	if (q[1] == 0x79 + h && q[2] == 0xB0 + h) return after - len;
	return NULL;
}

//How long a pass of the wait loop l takes, in M-cycles, for the hack that keeps its place in the loop (gamespecific.s
//phase_apply1, only for the games of hack_phase): 0 if it has a jump or another branch back, or a branch that stays in it,
//or takes more than 31. And 0 in fast forward (speedhack_tempo): the hack that ends the line at once costs much less
static int pass_length(const loop_t *l)
{
	const u8 *p = l->start, *end = l->hack[1] - 2;
	int n = 3;	//the jr back
	if (novblankwait == 1 || l->hack[0] != NULL || is_jump(l->hack[1]) || delay_form(l->hack[1]) != NULL) return 0;
	while (p < end)
	{
		int op = *p, len = (ins_table(op) >> 4) & 3, lo = op & 7, c = 1;
		if (len == 0) len = 1;
		if (op == 0xCB) c = (p[1] & 7) == 6 ? 3 : 2;
		else if (op >= 0x40 && op < 0xC0) c = (lo == 6 || (op & 0xF8) == 0x70) ? 2 : 1;
		else if (op < 0x40)
		{
			if ((op & 0xE7) == 0x20 || op == 0x18)		//jr: out of the loop, not taken
			{
				const u8 *to = p + 2 + gets8(p, 1);
				if (op == 0x18 || (to >= l->start && to <= end)) return 0;
				c = 2;
			}
			else if ((op & 0x0F) == 1) c = 3;			//ld rr,nn
			else if (op == 0x08) return 0;
			else if (lo == 6 || lo == 2 || lo == 3 || (op & 0x0F) == 9) c = op == 0x36 || op == 0x34 || op == 0x35 ? 3 : 2;
			else if (op == 0x34 || op == 0x35) c = 3;
		}
		else if (lo == 6) c = 2;						//add a,n .. cp n
		else if (op == 0xFA || op == 0xEA) c = 4;
		else if (op == 0xF0 || op == 0xE0 || op == 0xF8) c = 3;
		else if (op == 0xF2 || op == 0xE2) c = 2;
		else if ((op & 0xE7) == 0xC0) c = 2;			//ret cc, not taken
		else if ((op & 0xE7) == 0xC2) c = 3;			//jp cc, not taken: it leaves the loop
		else if (op != 0xF3 && op != 0xFB) return 0;
		n += c;
		p += len;
	}
	return p == end && n > 3 && n < 32 ? n : 0;	//(3: a jr to itself)
}

static void put_hack(const u8 *hackpc, int pat, int pass)
{
	if (hackpc == NULL) return;
	if (delay_form(hackpc) != NULL) install_speedhack(hackpc, 4);
	else install_speedhack(hackpc, is_jump(hackpc) | (pat ? 2 : 0) | pass << 8);
}

//The hacks of the two slots, the first slot's last: it is speedhack_pc then, the second speedhack_pc2.
//In a duel the second slot's go last, so its offset is the one looked for, and the two change places
//after that: it is still the one counted.
//A wait loop and a delay loop whose branches clash (jr nz with another offset each: the handler looks
//for one): a pair. Both keep their slot. While the game waits, the wait loop alone has its hack. When
//line 144 finds the CPU in the delay loop (quickhackfinder, every other frame for a pair), the delay loop is
//first and both have their hack: jr nz goes to speedhack_check for every offset from the longer one's
//to -1 (speedhack_range), which costs each such branch of other loops its two looks at the PC, so it
//is over with the first frame in which the delay loop's hack was not used. Batseelor and Momotarou
//Densetsu 1-2 delay 13 frames with "ld bc,$8000 / dec bc / ld a,b / or c / jr nz" and wait with
//"ld a,($C1AD) / cp 0 / jr nz" (+24 % and +22 % with the delay loop left without a hack), Pokemon
//Pinball likewise (+10 %); Dai-2-Ji Super Robot Taisen G's delays are short, and with the delay loop
//in the wait loop's place that one ran unhacked for frames after each (+1.7 %)
static const u8 *delay_form(const u8 *after);
static int clash(const loop_t *a, const loop_t *b);
static int pair(const quickhack_t *q)
{
	if (q->slot[0].start == NULL || q->slot[1].start == NULL) return 0;
	if ((delay_form(q->slot[0].hack[1]) != NULL) == (delay_form(q->slot[1].hack[1]) != NULL)) return 0;
	return clash(&q->slot[0], &q->slot[1]);
}

static void put_slots(quickhack_t *q)
{
	int k;
	speedhack_unhook();
	q->paired = pair(q);
	if (q->paired && delay_form(q->slot[0].hack[1]) != NULL)
	{
		//the delay loop's turn: both, without patterns (other offsets come by)
		u32 n = 0;
		for (k = 0; k < 3; k++)
		{
			const u8 *x = k == 2 ? q->slot[0].hack[1] : q->slot[1].hack[k];
			if (x == NULL) continue;
			put_hack(x, 0, k == 2 ? 0 : pass_length(&q->slot[1]));
			if (!is_jump(x) && x[-2] == 0x20 && 0x100u - x[-1] > n) n = 0x100 - x[-1];
		}
		speedhack_range(n);
		return;
	}
	for (k = 1; k >= 0; k--)
	{
		int j = q->duel ? !k : k;
		if (q->paired && j == 1) continue;	//(the wait loop's turn: the delay loop has no hack)
		if (q->slot[j].start != NULL)
		{
			put_hack(q->slot[j].hack[0], q->pat & (1 << j), 0);
			put_hack(q->slot[j].hack[1], q->pat & (1 << j), pass_length(&q->slot[j]));
		}
	}
	if (q->duel && q->slot[0].start != NULL && q->slot[1].start != NULL) speedhack_swap();
}

//A branch of each loop is of one kind with different offsets: the handler of a kind looks for one
//offset, so only one of the two loops can have its hack
static int clash(const loop_t *a, const loop_t *b)
{
	int i, j;
	for (i = 0; i < 2; i++)
	{
		for (j = 0; j < 2; j++)
		{
			const u8 *x = a->hack[i], *y = b->hack[j];
			if (x != NULL && y != NULL && !is_jump(x) && !is_jump(y) && x[-2] == y[-2] && x[-1] != y[-1]) return 1;
		}
	}
	return 0;
}

static void swap_slots(quickhack_t *q)
{
	loop_t t = q->slot[0];
	q->slot[0] = q->slot[1];
	q->slot[1] = t;
	q->pat = ((q->pat & 0x11) << 1) | ((q->pat >> 1) & 0x11);
}

//Every 3rd or 4th frame, from line 144 (timeout.s quickhack_frame). initpc: where the CPU is; uses1:
//the first hack ended a line in these frames; uses2: the times the second did. Returns when to call
//again: 0 = in 4 frames, 1 = in 3.
//
//It used to look for a loop at initpc only, and only after 8 frames without a use of the one hack.
//That misses a game whose wait ends at another line than 144 or whose interrupt handler runs across
//it (Santa Claus Junior and Robocop spun in their loops unseen), and the second loop of a game with
//two (Pop'n Pop waits in one each frame in turn). So it also looks where the last interrupt was
//taken (_irq_pc): a game waiting in a loop is taken from it there. The registers are not the loop's
//then, so only loops without reads through them count. And there are two hacks.
//
//A hack costs: every branch of its kind a few instructions, those with its offset a call. So:
//- While no hack is in use, the loops met are the hacks, as before (the one at initpc the first).
//  The calls come every 3 frames then and the looks at the 2nd to 5th and every 3rd after that (at
//  each of the first QUIETOUT while there is no hack at all): a fixed 8 frames can keep step with
//  a game that does its work every 2nd or 4th frame, and the loop is never met (Looney Tunes
//  Collector: 200 frames late). Hacks stay while no loop is met, for QUIETOUT calls.
//- While one is in use, the code is looked at every 5th call only (19 frames), and another loop
//  met gets the second hack if that is free or was not used MIN2 times in the last two calls. (Not
//  a jump: those count as uses of the first.)
//- The second hack goes when it was used less than MIN2 times for IDLE2 calls in a row (Ultraman's
//  second loop is for a screen change; Popeye 2's every 11th frame stays). If it never was since
//  it was put, its loop does not get it again for REJECT calls (rejected). When the first was not
//  used at all in a call and the second was, they change places (Altered Space needs the first
//  again a moment later: it stays as the second).
//- Two loops whose branches clash (Kanyoku Kotowaza 210: jr z,-5 in one, jr z,-6 in the other) get
//  the hack for a call each: the one used more keeps it, the other is rejected for 255 calls.
//- A loop's pattern (the same loop at other places ends the line too, speedhack_check) costs every
//  other branch of its kind and offset 11 instructions (Irem Fighter: 4 % of all work), so it is on
//  only for a loop that stands nearby a second time (copies) or was met at another place (same
//  sig, another address).
static int finder(const u8 *initpc, const u8 *lastbank, u32 uses1, u32 uses2);

//The program counter's banks move (layout.c): the places of the loops go with them. f gives an address its new form.
//Called twice, before the move and behind it (again: the hacks are put there anew). Without this they stood at the
//old places until the finder met the loops again: Happy Hippo-Insel ran at 75 % for its first second in full screen
void speedhack_umzug(u32 (*f)(u32), int again)
{
	quickhack_t *q = &QUICKHACK_STATE;
	int k, i;
	if (q->slot[0].start == NULL && q->slot[1].start == NULL) return;
	for (k = 0; k < 2; k++)
	{
		q->slot[k].start = (const u8*)f((u32)q->slot[k].start);
		for (i = 0; i < 2; i++)
		{
			const u8 *x = q->slot[k].hack[i];	//(the PC behind the branch: it can be the next page's first)
			if (x != NULL) q->slot[k].hack[i] = (const u8*)f((u32)x - 1) + 1;
		}
	}
	if (again)
	{
		u32 ime = REG_IME;
		REG_IME = 0;		//(an interrupt in there would go too deep for the stack)
		put_slots(q);
		REG_IME = ime;
	}
}

//Fast forward was switched on or off (ui.c vblset): the hacks are put anew (pass_length)
void speedhack_tempo(void)
{
	quickhack_t *q = &QUICKHACK_STATE;
	u32 ime = REG_IME;
	if (q->slot[0].start == NULL && q->slot[1].start == NULL) return;
	REG_IME = 0;			//(as speedhack_umzug)
	put_slots(q);
	REG_IME = ime;
}

int quickhackfinder(const u8 *initpc, const u8 *lastbank, u32 uses1, u32 uses2)
{
	quickhack_t *q = &QUICKHACK_STATE;
	int next;
	if (q->paired)
	{
		//a pair (put_slots): this is every other frame (some 500 cycles a call: Ultraman - Chou
		//Toushi Gekiden +0.5 % with one every frame). The wait loop's turn: until the CPU is in
		//the delay loop. The delay loop's: until its hack was not used since the last call. The
		//rest at every other call, with what use the hacks were in the frames between
		const loop_t *a = &q->slot[0], *d = &q->slot[1];
		const u8 *end = d->hack[1];
		if (d->hack[0] != NULL && d->hack[0] > end) end = d->hack[0];
		if (uses1 | uses2) q->tick |= 0x80;
		if (delay_form(a->hack[1]) != NULL ? (!uses1 && !(initpc >= a->start && initpc < a->hack[1])) :
			(initpc >= d->start && initpc < end))
		{
			swap_slots(q);
			q->idle2 = 0;
			put_slots(q);
		}
		q->tick ^= 1;
		if (q->tick & 1) return 2;
		uses1 = q->tick >> 7;
		uses2 = 0;
	}
	q->tick = 0;
	next = finder(initpc, lastbank, uses1, uses2);
	return q->paired ? 2 : next;	//(timeout.s line144: 2 = again in two frames)
}

static int finder(const u8 *initpc, const u8 *lastbank, u32 uses1, u32 uses2)
{
	quickhack_t *q = &QUICKHACK_STATE;
	loop_t l[2];
	int have[2];
	int k, j, change = 0, look, next;
	const u8 *irqpc = _irq_pc;

	if (q->duel != 0)
	{
		u32 n = uses2 >> 2;
		if (n > 255) n = 255;
		if (q->duel == 1)
		{
			q->dcnt = n;
			q->duel = 2;
			swap_slots(q);
		}
		else
		{
			//slot 1 (n uses) had the first hack before the duel, slot 0 (dcnt) came new
			if (n >= q->dcnt) swap_slots(q);
			if (n != 0 || q->dcnt != 0)	//(neither was used: no verdict)
			{
				q->rejected = q->slot[1].sig;
				q->rejage = REJECT + 1;
			}
			q->slot[1].start = NULL;
			q->pat &= 0x11;
			q->duel = 0;
			q->idle2 = 0;
			q->ever2 = 0;
		}
		put_slots(q);
		return 0;
	}
	//a loop in use for the second call in a row: its pattern counts if it stands nearby again
	if (uses1 != 0 && q->quiet == 0 && q->slot[0].start != NULL && !(q->pat & 0x10))
	{
		q->pat |= 0x10;
		if (copies(q, &q->slot[0]) && !(q->pat & 1))
		{
			q->pat |= 1;
			change = 1;
		}
	}
	if (q->slot[1].start != NULL)
	{
		if (q->paired)
		{
			//the second of a pair has no hack to use: it counts as idle for a loop met, and a
			//delay loop goes when it had no turn for PAIROUT calls (the pair's calls cost)
			if (q->idle2 < 200) q->idle2++;
			if (q->idle2 >= PAIROUT && delay_form(q->slot[1].hack[1]) != NULL)
			{
				q->slot[1].start = NULL;
				q->pat &= 0x11;
				change = 1;
			}
		}
		else if (uses2 >= MIN2)
		{
			if (q->ever2 && !(q->pat & 0x20))
			{
				q->pat |= 0x20;
				if (copies(q, &q->slot[1]) && !(q->pat & 2))
				{
					q->pat |= 2;
					change = 1;
				}
			}
			q->idle2 = 0;
			q->ever2 = 1;
			if (uses1 == 0 && q->slot[0].start != NULL)
			{
				swap_slots(q);
				change = 1;
			}
		}
		else if (++q->idle2 >= IDLE2)
		{
			if (!q->ever2)
			{
				q->rejected = q->slot[1].sig;
				q->rejage = 0;
			}
			q->slot[1].start = NULL;
			q->pat &= 0x11;
			change = 1;
		}
		else if (q->idle2 == IDLE2 / 2 && !q->ever2 && q->slot[1].hack[0] != NULL)
		{
			//never used as it is: its other branch may be the one the game takes
			const u8 *h = q->slot[1].hack[0];
			q->slot[1].hack[0] = q->slot[1].hack[1];
			q->slot[1].hack[1] = h;
			change = 1;
		}
	}
	if (q->rejected != 0 && ++q->rejage == REJECT) q->rejected = 0;
	if ((uses1 | uses2) != 0)
	{
		q->quiet = 0;
		look = ++q->looks >= LOOK;
		next = look;
	}
	else
	{
		k = q->quiet;
		if (k < 251) q->quiet = ++k;
		else q->quiet = k = 249;	//(keeps k % 3)
		look = (k >= 2 && k <= 5) || k % 3 == 2 || (k < QUIETOUT && q->slot[0].start == NULL && q->slot[1].start == NULL);
		next = 1;
	}
	if (!look)
	{
		if (change) put_slots(q);
		return next;
	}
	q->looks = 0;

	if ((uses1 | uses2) != 0)
	{
		//in a loop that has its hack (most looks): nothing to find. That is the 16 bytes from its
		//start, not LOOKBACK: Tsuri Sensei's second wait loop starts 21 bytes behind its first, and
		//with 32 here it was never looked at (+23 %)
		for (k = 0; k < 2; k++)
		{
			const u8 *start = q->slot[k].start;
			if (start == NULL) continue;
			if ((u32)(initpc - start) < 16) initpc = NULL;
			if ((u32)(irqpc - start) < 16) irqpc = NULL;
		}
	}
	have[0] = 0;
	if (irqpc != NULL && irqpc[-1] != 0x76)	//(not after a HALT: no loop to wait in)
	{
		for (k = 0; k < 16; k++)
		{
			u32 a = (u32)(irqpc - pc_tbl[k]);
			if (a - (u32)k * 0x1000 < 0x1000)
			{
				have[0] = find_loop(irqpc, pc_tbl[k], 0, &l[0]);
				break;
			}
		}
		if (k == 16)
		{
			//not in what is mapped now: a ROM bank the interrupt handler has switched away
			//(Wings of Fury waits there). Banks follow each other in the ROM
			u32 b = (u32)(irqpc - (INSTANT_PAGES[1] - 0x4000)) >> 14;
			if (!(b >= 1 && b < 256 && (u32)(irqpc - INSTANT_PAGES[b]) < 0x4000))
			{
				for (b = 1; b < 256 && (u32)(irqpc - CODE_PAGES[b]) >= 0x4000; b++);	//(a copy of it: layout.c)
			}
			if (b < 256 && (u32)(irqpc - CODE_PAGES[b]) < 0x4000)
			{
				have[0] = find_loop(irqpc, CODE_PAGES[b] - 0x4000, 0, &l[0]);
			}
		}
	}
	have[1] = initpc != NULL && find_loop(initpc, lastbank, 1, &l[1]);
	for (k = 0; k < 2; k++)
	{
		if (!have[k]) continue;
		if (counts(l[k].start, l[k].hack[1])) have[k] = 0;
		else if (l[k].hack[0] != NULL && counts(l[k].start, l[k].hack[0])) l[k].hack[0] = NULL;
	}

	if ((uses1 | uses2) == 0)
	{
		//nothing in use: the loops met now are the hacks
		const u8 *wstart[2], *whack1 = q->slot[0].hack[1];
		u32 wsig[2];
		int wpat = q->pat;
		if (!have[0] && !have[1])
		{
			if (q->quiet == QUIETOUT && (q->slot[0].start != NULL || q->slot[1].start != NULL))
			{
				q->slot[0].start = NULL;
				q->slot[1].start = NULL;
				q->pat = 0;
				change = 1;
			}
			if (change) put_slots(q);
			return next;
		}
		//one of a pair met and no other loop: the pair stays, with that one first
		if (pair(q))
		{
			int m[2];
			for (k = 0; k < 2; k++)
			{
				m[k] = !have[k] ? -2 : l[k].start == q->slot[0].start ? 0 : l[k].start == q->slot[1].start ? 1 : -1;
			}
			if (m[0] != -1 && m[1] != -1)
			{
				if ((m[1] >= 0 ? m[1] : m[0]) == 1)
				{
					swap_slots(q);
					q->idle2 = 0;
					change = 1;
				}
				if (change) put_slots(q);
				return next;
			}
		}
		//only a delay loop met (find_delay), and the first hack is a wait loop's: that one stays, for
		//the frames after the delay, and the delay loop gets the second slot if that is free or a
		//delay loop's. (Dai-2-Ji Super Robot Taisen G waits some frames in "ld de,$09C4 / dec de /
		//ld a,d / or e / jr nz" of its bank; that loop took the place of its wait loop, which then
		//ran unhacked until it was met again: +3.6 % in such scenes)
		if (q->slot[0].start != NULL && delay_form(q->slot[0].hack[1]) == NULL &&
			(!have[0] || delay_form(l[0].hack[1]) != NULL) && (!have[1] || delay_form(l[1].hack[1]) != NULL))
		{
			k = have[1] ? 1 : 0;
			if (l[k].start != q->slot[1].start &&
				(q->slot[1].start == NULL || delay_form(q->slot[1].hack[1]) != NULL))
			{
				q->slot[1] = l[k];
				q->pat &= 0x11;
				q->idle2 = 0;
				q->ever2 = 0;
				change = 1;
				if (pair(q))
				{
					//their branches clash: a pair. The CPU is in the delay loop now: its turn
					q->ever2 = 1;
					if (have[1]) swap_slots(q);
				}
			}
			if (change) put_slots(q);
			return next;
		}
		for (k = 0; k < 2; k++)
		{
			wstart[k] = q->slot[k].start;
			wsig[k] = q->slot[k].sig;
		}
		q->rejected = 0;
		q->idle2 = 0;
		q->ever2 = 0;
		q->pat = 0;
		q->slot[0].start = NULL;
		q->slot[1].start = NULL;
		if (have[1])
		{
			q->slot[0] = l[1];
			if (have[0] && l[0].start != l[1].start && l[0].sig != l[1].sig && !is_jump(l[0].hack[1])) q->slot[1] = l[0];
		}
		else
		{
			q->slot[0] = l[0];
		}
		if (pair(q)) q->ever2 = 1;	//(a pair: no duel below, and the second is not rejected when it goes)
		//a loop that had a hack keeps what is known of its pattern; the same loop at another
		//place: its pattern counts
		for (k = 0; k < 2; k++)
		{
			if (q->slot[k].start == NULL) continue;
			for (j = 0; j < 2; j++)
			{
				if (wstart[j] == NULL || wsig[j] != q->slot[k].sig) continue;
				q->pat |= ((wpat >> j) & 0x11) << k;
				if (wstart[j] != q->slot[k].start) q->pat |= 1 << k;
			}
		}
		if (q->slot[0].start != wstart[0] || q->slot[1].start != wstart[1] || q->pat != wpat) change = 1;
		else if (q->slot[0].hack[0] != NULL)
		{
			//met in the loop that has the hack, and it was not used: of its two branches the other
			//is the one the game takes (Kirby's Dream Land, above)
			if (q->slot[0].hack[1] == whack1)
			{
				q->slot[0].hack[1] = q->slot[0].hack[0];
				q->slot[0].hack[0] = whack1;
			}
			change = 1;
		}
		if (q->slot[1].start != NULL && clash(&q->slot[0], &q->slot[1]) && !pair(q)) q->duel = 1;
	}
	else
	{
		for (k = 0; k < 2; k++)
		{
			if (!have[k]) continue;
			for (j = 0; j < 2; j++)
			{
				if (q->slot[j].start != NULL && q->slot[j].sig == l[k].sig) break;
			}
			if (j < 2)
			{
				//a slot's loop, here or at another place: there its pattern counts from now on
				if (l[k].start != q->slot[j].start && !(q->pat & (1 << j)))
				{
					q->pat |= 1 << j;
					change = 1;
				}
				continue;
			}
			if (l[k].sig == q->rejected) continue;
			if (l[k].start == q->slot[0].start || l[k].start == q->slot[1].start) continue;
			if (is_jump(l[k].hack[1]) || (l[k].hack[0] != NULL && is_jump(l[k].hack[0]))) continue;
			if (q->slot[1].start != NULL && q->idle2 < 2) continue;
			q->slot[1] = l[k];
			q->pat &= 0x11;
			q->idle2 = 0;
			q->ever2 = 0;
			change = 1;
			if (pair(q))
			{
				q->ever2 = 1;	//(a pair: no duel, see put_slots)
				break;
			}
			if (q->slot[0].start != NULL && clash(&q->slot[0], &q->slot[1]))
			{
				q->duel = 1;
				break;
			}
		}
	}
	if (change || q->duel) put_slots(q);
	return next;
}

/*

void speedhack_manager(const u8* initpc, const u8* lastbank, int hacknum)
{
	int hack_to_install;
	
	speedhack_T *sh=&speedhacks[hacknum];

	hack_to_install=0;
	if (hacknum==0 && (ppustat_ & 0x40) )
	{
		hack_to_install=1;
	}

	
//	if (sh->hack_was_used)   //this check was moved to ASM
//	{
//		sh->frames_hack_not_used=0;
//		sh->hack_was_used=0;
//	}
//	else
	{
		sh->frames_hack_not_used++;
		if (sh->frames_hack_not_used==8)
		{
			sh->frames_hack_not_used=0;
			if (quickhackfinder(initpc,lastbank,hacknum))
			{
//				set_cpu_hack(hacknum2);
			}
			else
			{
				sh->hack_pc=NULL;
				set_cpu_hack(hack_to_install);	//remove hack
//				if (frametotal<24)
//				{
//					breakpoint();
					game_specific_hack(initpc,lastbank,hacknum);
//				}
			}
		}
	}
	if (speedhacks[hack_to_install].hack_pc)
	{
		set_cpu_hack(hack_to_install);
	}
}
*/

#endif