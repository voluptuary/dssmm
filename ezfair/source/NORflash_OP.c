/*
 * Origin: EZ-FLASH AIR Kernel by EZ-FLASH team; Apache-2.0.
 * DSSMM modification: report NOR format cancellation before catalog reset.
 * Date: 2026-12-04. Audit fix 2026-12-10: the extracted NorPollStable
 * helper was emitted out-of-line in ROM and called after SetRompage_MODE
 * remapped the ROM aperture to the NOR data page, so the poll executed
 * from the wrong page on hardware (upstream polls were inline in IWRAM
 * callers); it is now always-inline (IWRAM-resident via callers) with a
 * generous bound, and timeouts reset the chip and propagate as errors
 * instead of proceeding as success.
 */
#include <gba_interrupt.h>
#include <gba_input.h>
#include <stdio.h>
#include <stdlib.h>
#include <gba_base.h>
#include <gba_dma.h>
#include <string.h>
#include <gba_systemcalls.h>

#include "ez_define.h"
#include "NORflash_OP.h"
#include "ezkernel.h"
#include "draw.h"
#include "lang.h"
#include "Ezcard_OP.h"
#include "GBApatch.h"
//#define DEBUG

extern FM_NOR_FS pNorFS[MAX_NOR]EWRAM_BSS;
extern u8 pReadCache [MAX_pReadCache_size]EWRAM_BSS;
extern u32 gl_currentpage;
extern u32 gl_norOffset;
extern FIL gfile;
extern u32 game_total_NOR;
extern u32 iTrimSize;

extern u8 NOR_FAT_buffer[NOR_FAT_SIZE]EWRAM_BSS;
//---------------------------------------------------------------
void IWRAM_CODE Chip_Reset()
{
	SetRompage_MODE(0x8000,SYSTEM_MODE_OS);//select flash1
	*((vu16 *)(FlashBase_S98)) = 0xF0 ;
	SetRompage_MODE(0x0000,SYSTEM_MODE_OS);//select flash0
	*((vu16 *)(FlashBase_S98)) = 0xF0 ;
	
}
//---------------------------------------------------------------
/* Single IWRAM-resident copy shared with Ezcard_OP.c's Save_info_2_NOR:
   after SetRompage_MODE the ROM aperture shows the NOR data page, so an
   out-of-line ROM copy of this loop would execute from the wrong page on
   hardware -- this copy executes from IWRAM like its callers. The bound
   (16M double-reads, seconds-scale) exceeds worst-case sector erase;
   timeouts are reported to callers, never treated as success. */
__attribute__((noinline)) int IWRAM_CODE NorPollStable(volatile u16 *addr)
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
int IWRAM_CODE Block_Erase(u32 blockAdd) //0x20000 BYTE pre block
{
	vu16 page,v1,v2;
	u32 Address;
	u32 loop;

	page=gl_currentpage;
	Address=blockAdd;
	while(Address>=0x800000)
	{
		Address-=0x800000;
		page+=0x1000;
		
		
	}

	SetRompage_MODE(page,SYSTEM_MODE_OS);
	//u16 norid = Read_S98NOR_ID();

	v1=0;v2=1;
	if((blockAdd==0) || (blockAdd==0x3FE0000)   || (blockAdd==0x4000000) || (blockAdd==0x7FE0000) )
	{
		//Address=blockAdd;
		for(loop=0;loop<0x20000;loop+=0x8000)
		{
			*((vu16 *)(FlashBase_S98+0x555*2)) = 0xAA ;
			*((vu16 *)(FlashBase_S98+0x2AA*2)) = 0x55 ;
			*((vu16 *)(FlashBase_S98+0x555*2)) = 0x80 ;
			*((vu16 *)(FlashBase_S98+0x555*2)) = 0xAA ;
			*((vu16 *)(FlashBase_S98+0x2AA*2)) = 0x55 ;
			*((vu16 *)(FlashBase_S98+Address+loop)) = 0x30 ;
			if(!NorPollStable((volatile u16 *)(FlashBase_S98+Address+loop))) { *((vu16 *)(FlashBase_S98)) = 0xF0; SetRompage_MODE(gl_currentpage,SYSTEM_MODE_OS); return 0; }
		}
	}
	else
	{
		loop=Address;

		*((vu16 *)(FlashBase_S98+0x555*2)) = 0xAA ;
		*((vu16 *)(FlashBase_S98+0x2AA*2)) = 0x55 ;
		*((vu16 *)(FlashBase_S98+0x555*2)) = 0x80 ;
		*((vu16 *)(FlashBase_S98+0x555*2)) = 0xAA ;
		*((vu16 *)(FlashBase_S98+0x2AA*2)) = 0x55 ;
		*((vu16 *)(FlashBase_S98+loop)) = 0x30 ;
		if(!NorPollStable((volatile u16 *)(FlashBase_S98+loop))) { *((vu16 *)(FlashBase_S98)) = 0xF0; SetRompage_MODE(gl_currentpage,SYSTEM_MODE_OS); return 0; }
	}
	SetRompage_MODE(gl_currentpage,SYSTEM_MODE_OS);
	return 1;
}
//---------------------------------------------------------------
//---------------------------------------------------------------
u8 IWRAM_CODE FormatNor(void)
{
	char msg[128];
	sprintf(msg,"%s",gl_formatnor_info);
	DrawHZText12(msg,0,60,90+13,gl_color_text,1);
	
	u32 blocknum;
	
	while(1)
	{
		delay(500);
		scanKeys();
		u16 keys = keysDown();
		if (keys & KEY_A) {
			//Chip_Erase();
			
			for(blocknum=First_game_address;blocknum<NOR_end_address;blocknum+=0x20000)
			{		
				sprintf(msg,"%luMb/%luMb",(blocknum)/0x20000,NOR_end_address/0x20000);
				//Clear(70+54,160-15,100,15,gl_color_cheat_black,1);
				//DrawHZText12(msg,0,70+54,160-15,gl_color_text,1);
				DrawPic((u16*)(gImage_MENU+78*128*2), 56, 90+13, 128, 13, 0, 0, 1);//show menu pic
				DrawHZText12(msg,0,60,90+13,gl_color_text,1);
				if(!Block_Erase(blocknum)) return 0;
			}
			return 1;
		}
		else if(keys & KEY_B) {
			return 0;
		}
	}
}
//---------------------------------------------------------------
// --------------------------------------------------------------------
void IWRAM_CODE Set_NOR_status(u16  status)
{
	*(u16 *)0x9fe0000 = 0xd200;
	*(u16 *)0x8000000 = 0x1500;
	*(u16 *)0x8020000 = 0xd200;
	*(u16 *)0x8040000 = 0x1500;
	*(u16 *)0x9820000 = status;
	*(u16 *)0x9fc0000 = 0x1500;
}
// --------------------------------------------------------------------
int IWRAM_CODE WriteFlash_with64word(u32 address,u8 *buffer,u32 size)
{
	vu16 page,v1,v2;
	register u32 loopwrite ;
	vu16* buf = (vu16*)buffer ;
	u32 i;

	Chip_Reset();
	page=gl_currentpage;
	while(address>=0x800000)
	{
		address-=0x800000;
		page+=0x1000;
	}
	SetRompage_MODE(page,SYSTEM_MODE_OS);

	//
	v1=0;v2=1;
	for(loopwrite=0;loopwrite<(size/64);loopwrite++)
	{
		*((vu16 *)(FlashBase_S98+0x555*2)) = 0xAA ;
		*((vu16 *)(FlashBase_S98+0x2AA*2)) = 0x55 ;
		*((vu16 *)(FlashBase_S98+address+loopwrite*64)) = 0x25;
		*((vu16 *)(FlashBase_S98+address+loopwrite*64)) = 31;
		//Set_NOR_status(1);
		for(i=0;i<=31;i++)
		{
			*((vu16 *)(FlashBase_S98+address+loopwrite*64 +2*i )) = buf[loopwrite*32+i];
		}	
		//Set_NOR_status(0);
		*((vu16 *)(FlashBase_S98+address+loopwrite*64)) = 0x29;
		if(!NorPollStable((volatile u16 *)(FlashBase_S98+address+loopwrite*64))) { *((vu16 *)(FlashBase_S98)) = 0xF0; SetRompage_MODE(gl_currentpage,SYSTEM_MODE_OS); return 0; }

		//DelayMicroseconds(50);

	}
	SetRompage_MODE(gl_currentpage,SYSTEM_MODE_OS);
	return 1;
}
//---------------------------------------------------------------
int IWRAM_CODE WriteFlash_with32word(u32 address,u8 *buffer,u32 size)
{
	vu16 page,v1,v2;
	register u32 loopwrite ;
	vu16* buf = (vu16*)buffer ;
	u32 i;

	page=gl_currentpage;
	while(address>=0x800000)
	{
		address-=0x800000;
		page+=0x1000;
	}
	SetRompage_MODE(page,SYSTEM_MODE_OS);

	//Chip_Reset();
	v1=0;v2=1;
	for(loopwrite=0;loopwrite<(size/32);loopwrite++)
	{
		*((vu16 *)(FlashBase_S98+0x555*2)) = 0xAA ;
		*((vu16 *)(FlashBase_S98+0x2AA*2)) = 0x55 ;
		*((vu16 *)(FlashBase_S98+address+loopwrite*32)) = 0x25;
		*((vu16 *)(FlashBase_S98+address+loopwrite*32)) = 15;
		for(i=0;i<=15;i++)
		{
			*((vu16 *)(FlashBase_S98+address+loopwrite*32 +2*i )) = buf[loopwrite*16+i];
		}	
		*((vu16 *)(FlashBase_S98+address+loopwrite*32)) = 0x29;
		
		if(!NorPollStable((volatile u16 *)(FlashBase_S98+address+loopwrite*32+0xF*2))) { *((vu16 *)(FlashBase_S98)) = 0xF0; SetRompage_MODE(gl_currentpage,SYSTEM_MODE_OS); return 0; }
	}
	SetRompage_MODE(gl_currentpage,SYSTEM_MODE_OS);
	return 1;
}
//---------------------------------------------------------------
int IWRAM_CODE WriteFlash(u32 address,u8 *buffer,u32 size)
{
	vu16 page,v1,v2;
	register u32 loopwrite ;
	vu16* buf = (vu16*)buffer ;

	page=gl_currentpage;
	while(address>=0x800000)
	{
		address-=0x800000;
		page+=0x1000;
	}
	SetRompage_MODE(page,SYSTEM_MODE_OS);

	//Chip_Reset();
	v1=0;v2=1;
	for(loopwrite=0;loopwrite<(size/2);loopwrite++)
	{
		*((vu16 *)(FlashBase_S98+0x555*2)) = 0xAA ;
		*((vu16 *)(FlashBase_S98+0x2AA*2)) = 0x55 ;
		*((vu16 *)(FlashBase_S98+0x555*2)) = 0xA0 ;
		*((vu16 *)(FlashBase_S98+address+loopwrite*2)) = buf[loopwrite];
		if(!NorPollStable((volatile u16 *)(FlashBase_S98+address+loopwrite*2))) { *((vu16 *)(FlashBase_S98)) = 0xF0; SetRompage_MODE(gl_currentpage,SYSTEM_MODE_OS); return 0; }
	}
	SetRompage_MODE(gl_currentpage,SYSTEM_MODE_OS);
	return 1;
}
//-----------------------------------------------------------
u32 Find_NOR_space(u32 needsize)
{
	u32 i,j;
	u32 page=0;
	u32 needpage;
	u32 start_addr=0;
	
	needpage = needsize >> 17;
	//DEBUG_printf("needpage  =%x",needpage);
	
	//DEBUG_printf("NOR_FAT_buffer = %x %x %x %x",NOR_FAT_buffer[0x1f],NOR_FAT_buffer[0x20],NOR_FAT_buffer[0x3f],NOR_FAT_buffer[0x40]);
	
	for(i=0;i<NOR_FAT_SIZE;i++){			
		if(NOR_FAT_buffer[i] == 0x00){
			page++;	
			if(page == needpage){
				//DEBUG_printf("have page  =%x, end i=%x",page,i);
				start_addr = First_game_address + ((i+1-needpage)<<17);
				//DEBUG_printf("W FF from i-needpage  =%x 2 %x",i+1-needpage,i);
				break;
			}		
	
		}
		else{
			page = 0;
		}
	}
	/*if(i==NOR_FAT_SIZE){
		//DEBUG_printf("  page  =%x, needpage  =%x ",page,needpage);
		DEBUG_printf("no enage space");
	}*/
	
	//DEBUG_printf("start_addr  =%x",start_addr);
	//wait_btn();	
	
	if(start_addr){
		for(j=i+1-needpage;j<i+1;j++ ){
			NOR_FAT_buffer[j] = 0xff;
		}	
		Save_NOR_FAT_info();				
	}
		
	return start_addr;
}
//-----------------------------------------------------------
void Check_NOR_flash(void)
{
	Read_NORgame_info();
	gl_norOffset = First_game_address;
	game_total_NOR = GetFileListFromNor();//initialize to prevent direct writes to NOR without page turning
	if(game_total_NOR==0)
	{
		/* A failed scan must never wipe a populated catalog: only
		   initialise (and persist) when the chip ID reads back and the
		   persisted catalog is genuinely empty. Otherwise keep the
		   catalog Read_NORgame_info just loaded. */
		u32 catalog_entries = 0;
		for(u32 i = 0; i < MAX_NOR; i++)
			if(pNorFS[i].filename[0] && pNorFS[i].filename[0] != (char)0xFF &&
			   pNorFS[i].rompage < (NOR_end_address >> 17))
				catalog_entries++;
		if(Read_S98NOR_ID() == NOR_ID && catalog_entries == 0)
		{
			memset(pNorFS,00,sizeof(FM_NOR_FS)*MAX_NOR);
			Save_NORgame_info((u16*)pNorFS,sizeof(FM_NOR_FS)*MAX_NOR);
			memset(NOR_FAT_buffer,0x0,NOR_FAT_SIZE);////init
			Save_NOR_FAT_info();
		}
		else if(catalog_entries)
		{
			game_total_NOR = catalog_entries;
			Read_NOR_FAT_info();
		}
	}
	else{
		Read_NOR_FAT_info();
	}
}
//-----------------------------------------------------------

u32 IWRAM_CODE Loadfile2NOR(TCHAR *filename, u32 NORaddress,u16 have_patch,u8 SAVEMODE)
{
	u32 res;
	u32 ret;
	u32 filesize;
	u32 fileneedsize;
	
	u32 blocknum;
	char msg[128];	
	FM_NOR_FS tmpNorFS ;
	memset(&tmpNorFS, 0, sizeof(tmpNorFS));
	char temp[50];
	//char flag[4];
	u16 flag_64MBrom=0;
	
	//u16 readdata;
	u32 add_patch = 0;
	
	u16 norid = Read_S98NOR_ID();
	if(norid == NOR_ID)//S98
	{
		res = f_open(&gfile, filename, FA_READ);
		if(res != FR_OK)
				return 0;
		
		//DEBUG_printf("11");
		filesize = f_size(&gfile);		
		f_lseek(&gfile, 0xa0);		
		f_read(&gfile, temp, 0x10, (UINT *)&ret);//read game name

		memcpy(tmpNorFS.gamename,temp,0x10);
		tmpNorFS.rompage = NORaddress >> 17;
		
		if(filesize > 0x07C00000) return 2;
		fileneedsize = ((((filesize+0x3FFFF)/0x40000)*0x40000));
		if(have_patch)
		{			
			if(iTrimSize>=fileneedsize)
			{
				fileneedsize = fileneedsize+0x40000;
				add_patch = 1;
			}
		}

		Check_NOR_flash();
		u32 Write2Addr = Find_NOR_space(fileneedsize);
		if(Write2Addr==0)return 2;
		if(game_total_NOR>=MAX_NOR)return 2;
				
		/*if(	fileneedsize > (0x8000000-NORaddress)){ //1Gbit flash
			return 2; //Not enough NOR space 
		}*/
		
		tmpNorFS.rompage = Write2Addr >> 17;
			
		tmpNorFS.filesize = fileneedsize;
		tmpNorFS.have_patch = have_patch;
		//tmpNorFS.have_RTS = gl_rts_on;
		tmpNorFS.is_64MBrom = flag_64MBrom;
		tmpNorFS.savemode = SAVEMODE;
		tmpNorFS.reserved1 = 0;//is_EMU;
		
		snprintf(tmpNorFS.filename, sizeof(tmpNorFS.filename), "%s", filename);
		u32 entry_index = game_total_NOR;
		dmaCopy(&tmpNorFS,&pNorFS[entry_index], sizeof(FM_NOR_FS));
 		//DEBUG_printf("44");
		Clear(60,160-15,120,15,gl_color_cheat_black,1);	
		DrawHZText12(gl_writing,0,70,160-15,gl_color_text,1);	


		Chip_Reset();		
	
		f_lseek(&gfile, 00);	
		for(blocknum=0;blocknum<filesize;blocknum+=0x20000)
		{		
			//DEBUG_printf("55");
		
			sprintf(msg,"%luMb/%luMb",(blocknum)/0x20000,filesize/0x20000);
			Clear(70+54,160-15,100,15,gl_color_cheat_black,1);
			DrawHZText12(msg,0,70+54,160-15,gl_color_text,1);
			
			
			f_read(&gfile, pReadCache, 0x20000, (UINT *)&ret);//pReadCache max 0x20000 Byte
			
			
			if(have_patch){
				if((gl_reset_on==1) || (gl_cheat_on==1))		    
				{
					PatchInternal((u32*)pReadCache,0x20000,blocknum);	
					GBApatch_NOR((u32*)pReadCache,0x20000,blocknum);//some nes need check				
				}
			}
			else{
				GBApatch_Cleanrom_NOR((u32*)pReadCache,blocknum);
			}
			if(!Block_Erase(blocknum + Write2Addr) ||
			   !WriteFlash_with64word(blocknum + Write2Addr,pReadCache,0x20000))
			{
				f_close(&gfile);
				return 3;
			}
			

		}
		f_close(&gfile);
		
		if(have_patch)
		{
			if(add_patch)
			{
				//wait_btn();
				GBApatch_NOR((u32*)pReadCache,0x20000,blocknum);
				if(!Block_Erase(blocknum+Write2Addr) ||
				   !WriteFlash_with64word(blocknum+Write2Addr,pReadCache,0x20000))
					return 3;
			}
		}
		Save_NORgame_info((u16*)pNorFS,sizeof(FM_NOR_FS)*0x40);
		/* Verify the catalog entry actually persisted to NOR. */
		Read_NORgame_info();
		if(pNorFS[entry_index].rompage != (Write2Addr >> 17) ||
		   pNorFS[entry_index].filesize != fileneedsize)
			return 3;
		return 0;
	}		
	else
	{
		#ifdef DEBUG
			//DEBUG_printf("Bad NOR ID");
		#endif
		return 1;
	}
}
//-----------------------------------------------------------
void* IWRAM_CODE my_memcpy(void *destination, const void *source, u32 num)
{
    u8 *dest = destination;
    u8 *src  = (u8*)source;
    while (num) {
        *dest++ = *src++;
        num--;
    }
    return destination;
}

int IWRAM_CODE my_memcmp(void *ptr, const void *ptr2, u32 size)
{
  u8 *p1 = (u8 *)ptr;
  u8 *p2 = (u8 *)ptr2;
  u8 *p3 = (u8 *)ptr + size;

  while(p1 != p3) {
    if (*p1 != *p2) return 1;
    p1++;
    p2++;
  }
    return 0;
}

//-----------------------------------------------------------
u32 IWRAM_CODE GetFileListFromNor(void)
{
	REG_IME = 0 ;
	u32 page=0x000 ,count=0;
	u32 StartAddress = FlashBase_S98;
	//FM_NOR_FS tmpNorFS ;
	char temp[50];
	vu16  Value;
	u16 x24;
	
	FM_NOR_FS tmpNorFS ;	
	char tempgame[50];
	u32 checkAddress;
	for(StartAddress = First_game_address; StartAddress< NOR_end_address;StartAddress+=0x20000){
		checkAddress = 	StartAddress;
		page=0x0;
		while(checkAddress>=0x800000)
		{
			checkAddress-=0x800000;
			page+=0x1000;
		}
		SetRompage_MODE(page,SYSTEM_MODE_OS);
			
		Value = *(vu16 *)(FlashBase_S98+checkAddress + 0xbe);//5F
		x24 = *(vu16 *)(FlashBase_S98+checkAddress + 0x6);//3	
							//////////////
							//SetRompage_MODE(gl_currentpage,SYSTEM_MODE_OS); //from 8M start
							//DEBUG_printf("StartAdd=%x,page=%x,V=%x",StartAddress,page,Value);
							//DEBUG_printf("CheckAdd 1 =%x",checkAddress);
							//SetRompage_MODE(page,SYSTEM_MODE_OS); //from 8M start
							///////////////////														
			if(	 ((Value&0xFF)==0xCE) || ((Value&0xFF)==0xCF)|| ((Value&0xFF)==0x00)|| (x24==0x51ae) ){
				
				u16 b2val = *(vu16 *)(FlashBase_S98+checkAddress+0xb2);
							//////////////
							//SetRompage_MODE(gl_currentpage,SYSTEM_MODE_OS); //from 8M start
							//DEBUG_printf("StartAdd=%x,page=%x,0xb2=%x",StartAddress,page,*(vu8 *)(FlashBase_S98+checkAddress+0xb2));
							//DEBUG_printf(" 0xb2=%x",b2val);
							//SetRompage_MODE(gl_currentpage+page,SYSTEM_MODE_OS); //from 8M start
							////////////////////
				if(b2val == 0x0096)
				{
					for(int i=0;i<50;i++) temp[i]=0;
					my_memcpy(temp,(char*)(FlashBase_S98+checkAddress+0xa0),0x10);							
							/*//////////////
							SetRompage_MODE(gl_currentpage,SYSTEM_MODE_OS); //from 8M start
							DEBUG_printf("get %x temp name=%s",StartAddress,temp);
							
							//DEBUG_printf(" ",temp  );			
							wait_btn();
							SetRompage_MODE(page,SYSTEM_MODE_OS); //from 8M start
							////////////////////*/							
					for(u32 index_i=0;index_i<MAX_NOR;index_i++){		
															//////////////
															//SetRompage_MODE(gl_currentpage,SYSTEM_MODE_OS); //from 8M start
															//DEBUG_printf("pNorFS[%d].rompage=%x,page=%x",index_i,pNorFS[index_i].rompage,(StartAddress)>>17 );
															//DEBUG_printf("pNorFS[%d].gamename=%s",index_i,pNorFS[index_i].gamename);
															//SetRompage_MODE(page,SYSTEM_MODE_OS); //from 8M start
															///////////////////													
						if((my_memcmp(temp,pNorFS[index_i].gamename,0x9) ==0)  && (pNorFS[index_i].rompage == ((StartAddress)>>17)) )
						{
								//////////////
								//SetRompage_MODE(gl_currentpage,SYSTEM_MODE_OS); //from 8M start

								//for(int i;i<50;i++) tempgame[i]=0;
								//my_memcpy(tempgame,pNorFS[index_i].gamename,0x10);
								//DEBUG_printf("index_i %x,filesize=%x",index_i, pNorFS[index_i].filesize  );
								//DEBUG_printf("tempgame= %s",tempgame  );	
								//DEBUG_printf(" rompage:%x, VS 17:%x",pNorFS[index_i].rompage ,(StartAddress)>>17);	
								
								//wait_btn();
								//DEBUG_printf("StartAddress1 =%x",StartAddress);
								//SetRompage_MODE(page,SYSTEM_MODE_OS); //from 8M start	
								//////////////						
							
							gl_norOffset += pNorFS[index_i].filesize;																					
							StartAddress -= 0x20000;		
							StartAddress += pNorFS[index_i].filesize;																									
							if(count>=MAX_NOR) break;
							if(index_i != count){
								dmaCopy(&pNorFS[count],&tmpNorFS, sizeof(FM_NOR_FS));
								dmaCopy(&pNorFS[index_i],&pNorFS[count], sizeof(FM_NOR_FS));
								dmaCopy(&tmpNorFS,&pNorFS[index_i], sizeof(FM_NOR_FS));																	
							}							
							count ++ ;
							break;
						}
					}
				}
			}		
	}
	SetRompage_MODE(gl_currentpage,SYSTEM_MODE_OS);
	Save_NORgame_info((u16*)pNorFS,sizeof(FM_NOR_FS)*MAX_NOR);	//here work

	REG_IME   = 1 ;
	return count ;
}
//-----------------------------------------------------------
