/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "posix-fatfs-fixture.h"
#include "recent.h"
#include "util.h"
void dma_memcpy16(volatile void *dst,const void *src,uint16_t words){memcpy((void*)dst,src,words*2);}
static t_rentry entries[RECENT_MAXFN_CNT],loaded[RECENT_MAXFN_CNT],scratch[RECENT_MAXFN_CNT];
int main(void){char tmp[]="/tmp/dssmm-recents-XXXXXX";assert(mkdtemp(tmp));strcpy(root,tmp);
 t_rentry launch_entries[2]={0};
 unsigned launch_count=insert_recent_fn(launch_entries,0,"/Games/Emerald.gba",FLAG_RECENT_SD);
 launch_count=insert_recent_fn(launch_entries,launch_count,"/Games/Blue.gba",FLAG_RECENT_SD);
 const char *selected_path=launch_entries[1].fpath;
 char stable_path[MAX_FN_LEN];strbcpy(stable_path,selected_path,sizeof(stable_path));
 launch_count=insert_recent_fn(launch_entries,launch_count,stable_path,FLAG_RECENT_SD);
 assert(launch_count==2&&!strcmp(stable_path,"/Games/Emerald.gba"));
 assert(!strcmp(launch_entries[0].fpath,stable_path));
 assert(strcmp(selected_path,stable_path));
 t_rentry newest_entries[2]={0};
 unsigned newest_count=insert_recent_fn(newest_entries,0,"/Games/Blue.gba",FLAG_RECENT_SD);
 newest_count=insert_recent_fn(newest_entries,newest_count,"/Games/Emerald.gba",FLAG_RECENT_SD);
 const char *newest_path=newest_entries[0].fpath;
 char newest_snapshot[MAX_FN_LEN];strbcpy(newest_snapshot,newest_path,sizeof(newest_snapshot));
 newest_count=insert_recent_fn(newest_entries,newest_count,newest_snapshot,FLAG_RECENT_SD);
 assert(newest_count==2&&!strcmp(newest_path,newest_snapshot));

 unsigned count=0;
 for(unsigned i=0;i<20;i++){char name[256];snprintf(name,sizeof(name),"/Game Boy Advance/%u/Game (USA) %u.gba",i,i);count=insert_recent_fn(entries,count,name,FLAG_RECENT_SD);}
 assert(count==20);count=insert_recent_fn(entries,count,"/NOR Game.gba",FLAG_RECENT_NOR);assert(count==21);
 assert(recent_flush(entries,count));
 char text[10000];read_file(RECENT_FILEPATH,text,sizeof(text));assert(!strncmp(text,"nor:/NOR Game.gba\n",17));
 assert(f_stat(LEGACY_RECENT_FILEPATH,0)==FR_NO_FILE);
 unsigned n=recent_load_merged(loaded,scratch);assert(n==21&&!strcmp(loaded[0].fpath,"/NOR Game.gba")&&loaded[0].flags==FLAG_RECENT_NOR);
 /* A previous build's sidecar is merged behind canonical entries. */
 write_file(LEGACY_RECENT_FILEPATH,text);
 write_file(RECENT_FILEPATH,"/External (Europe).gba\r\n/Game Boy Advance/19/Game (USA) 19.gba\r\n");
 n=recent_load_merged(loaded,scratch);assert(n==22&&!strcmp(loaded[0].fpath,"/External (Europe).gba"));
 assert(!strcmp(loaded[1].fpath,"/Game Boy Advance/19/Game (USA) 19.gba"));
 char before[10000];read_file(RECENT_FILEPATH,before,sizeof(before));
 short_write=1;assert(!recent_flush(loaded,n));short_write=0;
 read_file(RECENT_FILEPATH,text,sizeof(text));assert(!strcmp(text,before));assert(f_stat(LEGACY_RECENT_FILEPATH,0)==FR_OK);
 assert(recent_flush(loaded,n));assert(f_stat(LEGACY_RECENT_FILEPATH,0)==FR_NO_FILE);
 read_file(RECENT_FILEPATH,text,sizeof(text));assert(strstr(text,"nor:")&&!strchr(text,'\r'));
 unsigned same=insert_recent_fn(loaded,n,"/External (Europe).gba",FLAG_RECENT_SD);assert(same==n&&!strcmp(loaded[0].fpath,"/External (Europe).gba"));
 assert(f_rename(RECENT_FILEPATH,RECENT_FILEPATH ".bak")==FR_OK);
 assert(recent_load_merged(loaded,scratch)==n);
 /* Overlong lines must be discarded whole, never parsed as chunk tails. */
 char adversarial[3000];memset(adversarial,'x',sizeof(adversarial));
 strcpy(adversarial+1500,"/Fake tail.gba\n/Real.gba\n");
 write_file(RECENT_FILEPATH,adversarial);
 assert(recent_load_merged(loaded,scratch)==1 && !strcmp(loaded[0].fpath,"/Real.gba"));
 char longest[MAX_FN_LEN];longest[0]='/';memset(longest+1,'a',MAX_FN_LEN-2);longest[MAX_FN_LEN-1]=0;
 snprintf(adversarial,sizeof(adversarial),"nor:%s\r\n%s\r\n",longest,longest);write_file(RECENT_FILEPATH,adversarial);
 assert(recent_load_merged(loaded,scratch)==2 && loaded[0].flags==FLAG_RECENT_NOR && !strcmp(loaded[0].fpath,longest) && !strcmp(loaded[1].fpath,longest));
 read_error=1;assert(recent_load_merged(loaded,scratch)==0);
 assert(!recent_flush(entries,count));read_error=0;
 read_file(RECENT_FILEPATH,text,sizeof(text));assert(!strcmp(text,adversarial));
 assert(recent_load_merged(loaded,scratch)==2);assert(recent_flush(loaded,2));
 for(unsigned i=0;i<8;i++)assert(!handles[i]);
 assert(f_unlink(RECENT_FILEPATH)==FR_OK);
 char q[1024];path(q,"/SYSTEM");assert(!rmdir(q));assert(!rmdir(root));
 puts("Recent writes create SYSTEM, single-file SD/NOR history, legacy migration, CRLF, recovery and failed-write preservation passed.");
}
