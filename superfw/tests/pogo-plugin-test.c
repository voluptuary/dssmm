/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <setjmp.h>
#include "fatfs/ff.h"
#include "emu.h"
#include "pogo_plugin.h"
#include "config.h"
const char *find_extension(const char *s);
#define LOAD_BS 8192
#define VERSION_SLUG_WORD 0
#define FW_MAX_SIZE_KB 2048
static const uint32_t backup[64],stub[2];
#define POGO_BACKUP_IMAGE backup
#define POGO_STUB_IMAGE stub
static uint16_t unpack_area[0x40000/2];
#define ROM_HISCRATCH_U8 unpack_area
#define ERR_LOAD_NOEMU 1
#define ERR_LOAD_BADROM 2
#define MAPPED_SDRAM 0
static unsigned char cartridge[14*1024*1024] __attribute__((aligned(4)));
#define GBA_ROM_ADDR cartridge
static unsigned REG_WAITCNT;
static bool use_fastew=false;
typedef void(*progress_fn)(unsigned,unsigned);
static int missing=0,fail_read=0,short_read=0,close_error=0,opens=0,closes=0;
static unsigned available_plugins=1,expected_mode;
FRESULT f_stat(const TCHAR *path,FILINFO *info) {
  const char *suffix=strrchr(path,'.');unsigned bit=!strcmp(suffix,".bin")?1:!strcmp(suffix,".gba")?2:!strcmp(suffix,".mb")?4:8;
  if(!(available_plugins&bit))return FR_NO_FILE;
  assert(!strncmp(path,"/SYSTEM/PLUG/nes.",17) || !strncmp(path,"/SYSTEM/PLUG/sms.",17));
  memset(info,0,sizeof(*info));return FR_OK;
}
static unsigned logged_stage,logged_count;
void write_log(const char *name,int stage,const char *format,...){(void)name;(void)format;logged_stage=stage;++logged_count;}
static uint32_t ps=257,fs=8193,abi[24],expected_size;
static const uint8_t compressed[]={0x10,64,0,0,0x78,0x42,0xf0,0,0xf0,0,0xf0,0,0x60,0};static jmp_buf launched;
FRESULT f_open(FIL *f,const TCHAR *path,BYTE mode) {
  (void)mode;opens++;
  if(strstr(path,"/PLUG/")) {
    const char *suffix=strrchr(path,'.');unsigned bit=!strcmp(suffix,".bin")?1:!strcmp(suffix,".gba")?2:!strcmp(suffix,".mb")?4:8;
    if(missing || !(available_plugins&bit))return FR_NO_FILE;
  }
  memset(f,0,sizeof(*f));f->obj.id=strstr(path,"/PLUG/")?1:2;f->obj.objsize=strstr(path,"/PLUG/")?ps:fs;return FR_OK;
}
FRESULT f_read(FIL *f,void *buf,UINT n,UINT *got) {
  if(fail_read==1 || (fail_read==2 && f->obj.id==2))return FR_DISK_ERR;
  if(n>f_size(f)-f->fptr)n=f_size(f)-f->fptr;
  if(short_read&&n)n--;
  for(unsigned i=0;i<n;i++)((unsigned char*)buf)[i]=(available_plugins==8 && f->obj.id==1)?compressed[f->fptr+i]:(f->fptr+i)*17+3;
  *got=n;f->fptr+=n;return FR_OK;
}
FRESULT f_lseek(FIL *f,FSIZE_t offset){f->fptr=offset;return FR_OK;}
FRESULT f_close(FIL *f){(void)f;closes++;return close_error?FR_DISK_ERR:FR_OK;}
static void set_supercard_mode(int a,bool b,bool c){(void)a;(void)b;(void)c;}
static void rom_copy_write16(void *dst,const void *src,unsigned n) {
  assert(!((uintptr_t)dst&1));assert(!((uintptr_t)src&1));assert(!(n&31));
  assert((unsigned char*)dst>=cartridge && (unsigned char*)dst+n<=cartridge+sizeof(cartridge));
  memcpy(dst,src,n);
}
static void memcpy32(void *dst,const void *src,unsigned n){assert(dst==(void*)0x0203fbf8);assert(n==96);memcpy(abi,src,n);}
void launch_pogo_reset(bool fast,unsigned mode,unsigned size,bool returning){assert(!returning);assert(!fast && mode==expected_mode && size==(expected_size?expected_size:mode==1?(ps+3)&~3u:ps));longjmp(launched,1);}
static const void *get_vfile_ptr(const char *tag){(void)tag;return NULL;}
static void menu_sfx_stop(void){} /* loader stops menu SFX at launch entry */
static unsigned upkr_unpack16(void *dst,const void *src){(void)dst;(void)src;return 0;}
#include "pogo-loader-under-test.h"
static unsigned seen_progress;
static void trace_progress(unsigned done,unsigned total){assert(done<=total);seen_progress|=plugin_loading_game()?2:1;}
int main(void) {
  char resolved[64];
  assert(find_pogo_plugin("/Game.NES",resolved)&&!strcmp(resolved,"/SYSTEM/PLUG/nes.bin"));
  available_plugins=14;assert(find_pogo_plugin("/Game.NES",resolved)&&!strcmp(resolved,"/SYSTEM/PLUG/nes.gba"));
  available_plugins=12;assert(find_pogo_plugin("/Game.NES",resolved)&&!strcmp(resolved,"/SYSTEM/PLUG/nes.mb"));
  available_plugins=8;assert(find_pogo_plugin("/Game.NES",resolved)&&!strcmp(resolved,"/SYSTEM/PLUG/nes.mbz"));
  available_plugins=0;assert(!find_pogo_plugin("/Game.NES",resolved));
  assert(!find_pogo_plugin("/no-extension",resolved));available_plugins=1;
  assert(find_pogo_plugin("/Sonic.GG",resolved)&&!strcmp(resolved,"/SYSTEM/PLUG/sms.bin"));
  assert(find_pogo_plugin("/Sonic.SMS",resolved)&&!strcmp(resolved,"/SYSTEM/PLUG/sms.bin"));
  const t_emu_loader *gg=get_emu_info("gg"),*sms=get_emu_info("sms");
  for(unsigned i=0;gg[i].emu_name;i++)assert(!strcmp(gg[i].emu_name,sms[i].emu_name));
  uint8_t header[64] __attribute__((aligned(4)));
  assert(gg[0].hndlr(header,"/Sonic.gg",1234)==40 && header[8]==1);
  assert(sms[0].hndlr(header,"/Sonic.sms",1234)==40 && header[8]==0);
  gg[1].hndlr(header,"/Sonic.gg",1234);assert(header[8]==4);
  sms[1].hndlr(header,"/Sonic.sms",1234);assert(header[8]==0);
  uint32_t startup[16]={0xe3a00014,0xe59f1008,0xe1c100b0,0,0,0x04000204};
  assert(pogo_fix_waitcnt(startup,sizeof(startup)) && startup[0]==0xe3a00901);
  assert(!pogo_fix_waitcnt(startup,sizeof(startup)));
  startup[0]=0xe3a00014;startup[5]=0x04000208;
  assert(!pogo_fix_waitcnt(startup,sizeof(startup)) && startup[0]==0xe3a00014);
  startup[5]=0x04000204;assert(!pogo_fix_waitcnt(startup,20));
  startup[1]=0xe59f1009;assert(!pogo_fix_waitcnt(startup,sizeof(startup)));
  startup[1]=0xe59f1fff;assert(!pogo_fix_waitcnt(startup,sizeof(startup)));
  uint32_t fo,to,ram[24],table[22];
  assert(pogo_layout(257,8193,&fo,&to)&&fo==260&&to==32768);
  assert(!pogo_layout(0,1,&fo,&to));assert(!pogo_layout(1,0,&fo,&to));
  assert(!pogo_layout(0xffffffff,1,&fo,&to));assert(!pogo_layout(1,0xffffffff,&fo,&to));
  assert(!pogo_layout(14*1024*1024,1,&fo,&to));
  assert(pogo_layout(257,8193,&fo,&to));
  pogo_arguments(ram,table,"/SYSTEM/PLUG/nes.bin","/Games/A game (USA).nes",fo,8193,to);
  assert(ram[0]==8193&&ram[1]==0x08000104&&ram[2]==0xfab0babe&&ram[3]==2);
  assert(!strcmp((char*)&ram[4],"/nes.bin"));
  assert(!strcmp((char*)&ram[4]+9,"/A game (USA).nes"));
  { const char *third=(char*)&ram[4]+9; third+=strlen(third)+1; assert(!strcmp(third,"/Games/A game (USA).nes")); }
  assert(table[0]==ram[2]&&table[1]==0x80000050&&table[10]==260);
  assert(!strcmp((char*)(table+2),"nes.bin")&&!strcmp((char*)(table+12),"A game (USA).nes"));
  assert(table[11]+0x08008008==0x08000000&&table[21]+0x08008008==ram[1]);
  pogo_arguments(ram,table,"nes.gba","/a-very-long-file-name-with-many-extra-characters.nes",fo,8193,to);
  { const char *argument=(char*)&ram[4]+9;
    assert(argument[0]=='/' && strlen(argument+1)==47);
    assert(!memcmp(table+12,argument+1,32)); }
  uint8_t lz[]={0x10,4,0,0,0,1,2,3,4};
  assert(pogo_ram_valid(lz,sizeof(lz),2));
  assert(!pogo_ram_valid(lz,sizeof(lz)-1,2));
  lz[4]=0x80;assert(!pogo_ram_valid(lz,sizeof(lz),2));
  assert(pogo_ram_valid(lz,4,1));assert(!pogo_ram_valid(lz,3,1));
  assert(pogo_ram_valid(lz,0x3fbfc,1));assert(pogo_ram_valid(lz,0x80000,1));
  assert(!pogo_ram_valid(lz,0x80001,1));
  memset(cartridge,0xcc,sizeof(cartridge));
  if(!setjmp(launched)){load_pogo_plugin("/Game.NES",fs,trace_progress);assert(0);}
  assert(seen_progress==3);
  assert(REG_WAITCNT==0x4000&&abi[0]==fs&&abi[1]==0x08000104);
  for(unsigned i=0;i<ps;i++)assert(cartridge[i]==(unsigned char)(i*17+3));
  for(unsigned i=ps;i<fo;i++)assert(cartridge[i]==0);
  for(unsigned i=0;i<fs;i++)assert(cartridge[fo+i]==(unsigned char)(i*17+3));
  assert(cartridge[fo+fs]==0&&cartridge[fo+fs+3]==0xcc);
  uint32_t *loaded=(uint32_t*)(cartridge+to);
  assert(loaded[0]==0xfab0babe&&loaded[20]==fs&&loaded[21]+0x08008008==abi[1]);
  /* Raw MB tail is already zero-filled; reset must copy its padded word. */
  available_plugins=4;expected_mode=1;
  if(!setjmp(launched)){load_pogo_plugin("/Game.PCE",fs,NULL);assert(0);}
  assert(cartridge[ps]==0 && cartridge[ps+1]==0 && cartridge[ps+2]==0);
  available_plugins=8;ps=sizeof(compressed);expected_mode=1;expected_size=64;
  if(!setjmp(launched)){load_pogo_plugin("/Game.NSF",fs,NULL);assert(0);}
  assert(abi[1]==0x08000040);
  for(unsigned i=0;i<64;++i)assert(cartridge[i]==0x42);
  for(unsigned i=0;i<fs;++i)assert(cartridge[64+i]==(unsigned char)(i*17+3));
  ps=257;expected_size=0;
  available_plugins=1;expected_mode=0;
  missing=1;assert(load_pogo_plugin("/Game.nes",fs,NULL)==ERR_LOAD_NOEMU);missing=0;
  assert(!logged_count);
  fail_read=1;assert(load_pogo_plugin("/Game.nes",fs,NULL)==ERR_LOAD_BADROM);assert(logged_stage==PogoReadPlugin && !strcmp(plugin_load_error(),"Could not read plugin."));
  fail_read=2;assert(load_pogo_plugin("/Game.nes",fs,NULL)==ERR_LOAD_BADROM);assert(logged_stage==PogoReadGame && !strcmp(plugin_load_error(),"Could not read game."));fail_read=0;
  short_read=1;assert(load_pogo_plugin("/Game.nes",fs,NULL)==ERR_LOAD_BADROM);short_read=0;
  close_error=1;assert(load_pogo_plugin("/Game.nes",fs,NULL)==ERR_LOAD_BADROM);close_error=0;
  /* Oversize games now launch the plugin alone (ABI game size 0) instead
     of failing with PogoLayout; the plugin name/file strings remain. */
  if(!setjmp(launched)){load_pogo_plugin("/Game.nes",0xffffffff,NULL);assert(0);}
  assert(abi[0]==0&&abi[1]==0x08000104);
  puts("Pogoshell layout, arguments, exact/tail cartridge transfers and read/close failures passed.");
}
