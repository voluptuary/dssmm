/* Live menu-flow fixture: the real kernel main() (boot -> Start screen ->
 * Settings -> SD browser) running under mGBA with a virtual SD card behind
 * the FatFs/RTC/card seams. Unlike native-menu-preview.c, which draws
 * individual scenes directly, this fixture never forces a scene: every
 * screen is reached through the kernel's own Launcher_StartWindow /
 * Launcher_SettingsWindow / SD_list_MENU loops driven by real D-pad and
 * button input, exactly as on hardware. Storage is synthetic (showcase
 * only); no flash/save/SD protocol qualification is implied. */
#define main dssmm_kernel_main
#define rtc_enable live_rtc_enable
#define rtc_disenable live_rtc_disable
#define rtc_gettime live_rtc_gettime
#define f_mount live_f_mount
#define f_open live_f_open
#define f_close live_f_close
#define f_read live_f_read
#define f_write live_f_write
#define f_lseek live_f_lseek
#define f_sync live_f_sync
#define f_truncate live_f_truncate
#define f_opendir live_f_opendir
#define f_closedir live_f_closedir
#define f_readdir live_f_readdir
#define f_readdir_with_offset live_f_readdir_with_offset
#define f_open_by_dirent live_f_open_by_dirent
#define f_mkdir live_f_mkdir
#define f_unlink live_f_unlink
#define f_rename live_f_rename
#define f_stat live_f_stat
#define f_chdir live_f_chdir
#define f_getcwd live_f_getcwd
#define f_gets live_f_gets
#define f_puts live_f_puts
#define f_printf live_f_printf
#define Check_FW_update live_check_fw_update
#define Read_SET_info live_read_set_info
#define Read_sav_info live_read_sav_info
/* NOR flash is not emulated: without these seams the boot-time NOR-info
 * save polls flash status at 0x08000000 forever (ROM bytes classify BUSY). */
#define Read_NOR_info live_read_nor_info
#define GetFileListFromNor live_get_file_list_from_nor
#define Save_NOR_info_with_art_path live_save_nor_info_with_art_path
/* File-record list backing store for the patched kernel copy (see
 * build-native-menu-live.py). Sized for the full MAX_files record array
 * (120 B each = 0xF000) plus the u32 dirent-offset index behind it; the
 * earlier 0x800 sizing corrupted neighbouring globals for any directory
 * entry past index 8 (static asserts below pin the layout). */
static unsigned char live_file_list_ram[0x10000] __attribute__((section(".sbss")));
#include "../build-preview/live-kernel.c"
_Static_assert(sizeof(FM_FILE_FS) * MAX_files <= 0xF000, "live record area too small for MAX_files");
_Static_assert(0xF000 + sizeof(u32) * MAX_files <= 0x10000, "live dirent index does not fit backing store");
#undef main
#include <stdarg.h>
#include "../build-preview/live-artwork.h"

void live_rtc_enable(void) {}
void live_rtc_disable(void) {}
int live_rtc_gettime(u8 *time) {time[0]=0x10;time[1]=0x47;time[2]=0x23;return 0;}
void live_check_fw_update(void) {}
u16 live_read_set_info(u32 offset) {(void)offset;return 0;}
u16 live_read_sav_info(u32 offset) {(void)offset;return 0;}
void live_read_nor_info(void) {}
/* Return a nonzero count so boot skips its NOR-info save block: that
 * block's flash-programming path polls NOR status at 0x08000000, which
 * never settles in emulation. The NOR page is not used by this fixture. */
u32 live_get_file_list_from_nor(void) {return 1;}
u8 live_save_nor_info_with_art_path(u16 *buf,u32 size,u32 slot,const char *art_path,u8 clear_art){
    (void)buf;(void)size;(void)slot;(void)art_path;(void)clear_art;
    return 1;
}

/* ---------------- virtual SD card ---------------- */
typedef struct { const char *name; u8 is_dir; u32 size; } LiveEntry;
static const LiveEntry live_root_entries[]={
    {"Game Boy",1,0},{"Game Gear",1,0},{"Music",1,0},{"NES",1,0},{"PC Engine",1,0},{"Videos",1,0},
    {"Cyber Fox (USA).nes",0,32768},{"Dino Splash (USA).gba",0,32768},{"Preview Song.mp3",0,262144},
    {"Solar Knight (USA).gba",0,32768},{"Space Marauder (USA).gbc",0,32768},{"Tiny Digger (USA).gba",0,32768}};
static const LiveEntry live_gameboy_entries[]={
    {"Space Marauder (USA).gbc",0,32768},{"Tiny Digger (USA).gba",0,32768}};
static const LiveEntry live_nes_entries[]={{"Cyber Fox (USA).nes",0,32768}};
static const LiveEntry live_pce_entries[]={{"Neutopia (USA).pce",0,262144}};
static const LiveEntry live_gg_entries[]={{"Ax Battler (USA).gg",0,262144}};
static const LiveEntry live_videos_entries[]={
    {"Blade Runner.agv",0,5242880},{"Pulp Fiction.agv",0,5242880}};
static const LiveEntry live_music_entries[]={{"Preview Song.mp3",0,262144}};
/* The kernel builds a hash manifest of /SYSTEM/IMGS/CUSTOM by scanning the
 * directory; folder CUSTOM art is only attempted for names in it. List every
 * BMP stem this fixture can serve. */
static const LiveEntry live_custom_entries[]={
    {"Tiny Digger (USA).bmp",0,19254},{"Dino Splash (USA).bmp",0,19254},{"Solar Knight (USA).bmp",0,19254},
    {"Cyber Fox (USA).bmp",0,19254},{"Space Marauder (USA).bmp",0,19254},
    {"Blade Runner.bmp",0,19254},{"Pulp Fiction.bmp",0,19254},
    {"Game Boy.bmp",0,19254},{"NES.bmp",0,19254},{"PC Engine.bmp",0,19254},
    {"Game Gear.bmp",0,19254},{"Videos.bmp",0,19254},{"Music.bmp",0,19254},
    {"TDGR.bmp",0,19254},{"DSPL.bmp",0,19254},{"SOLK.bmp",0,19254},{"CYFX.bmp",0,19254},{"SPMR.bmp",0,19254},
    {"Tiny Digger.bmp",0,19254},{"Dino Splash.bmp",0,19254},{"Solar Knight.bmp",0,19254},
    {"Cyber Fox.bmp",0,19254},{"Space Marauder.bmp",0,19254}};
static const char *const live_folder_names[]={"Game Boy","NES","PC Engine","Game Gear","Videos","Music"};
static const char *const live_movie_names[]={"Blade Runner","Pulp Fiction"};
static const char *const live_game_codes[]={"TDGR","DSPL","SOLK","CYFX","SPMR"};
/* preview_dir_names order from the builder artwork arrays. */
static const char *const live_game_stems[]={
    "Tiny Digger (USA)","Dino Splash (USA)","Solar Knight (USA)","Cyber Fox (USA)","Space Marauder (USA)"};
/* Artwork paths use the kernel's cleaned title (region tags stripped). */
static const char *const live_game_clean_stems[]={
    "Tiny Digger","Dino Splash","Solar Knight","Cyber Fox","Space Marauder"};
static const char live_name_text[]="User\n";
static const char live_favourites_text[]="/Tiny Digger (USA).gba\n";
static const char live_recent_text[]="/Tiny Digger (USA).gba\n";

static char live_cwd[128]="/";
static char live_dir_path[128]="/";
static unsigned live_dir_cursor;
static const u8 *live_serve_ptr;
static u32 live_serve_len;
static int live_serving; /* 0 none, 1 read buffer, 2 write-discard, 3 synthesized BMP */
/* BMP files are synthesized on the fly in live_f_read (54-byte header plus
 * pixels streamed from the ROM artwork arrays), so no scratch buffer is
 * needed. */
static u8 live_bmp_header[54];
static const u16 *live_bmp_pixels;
static u8 live_rom_buffer[0xc0] EWRAM_BSS;

static void live_normalize(const char *path,char *out,u32 outsz){
    char combined[256];
    u32 olen=1;
    char *p;
    if(outsz<2)return;
    combined[0]=0;
    if(!path||!*path)path=".";
    if(path[0]=='/'){strncpy(combined,path,sizeof(combined)-1);}
    else{strncpy(combined,live_cwd,sizeof(combined)-1);strncat(combined,"/",sizeof(combined)-strlen(combined)-1);strncat(combined,path,sizeof(combined)-strlen(combined)-1);}
    combined[sizeof(combined)-1]=0;
    out[0]='/';out[1]=0;
    p=combined;
    while(*p){
        char *start;u32 len;
        while(*p=='/')p++;
        if(!*p)break;
        start=p;while(*p&&*p!='/')p++;
        len=(u32)(p-start);
        if(len==1&&start[0]=='.')continue;
        if(len==2&&start[0]=='.'&&start[1]=='.'){
            if(olen>1){u32 i=olen-1;while(i>0&&out[i]!='/')i--;olen=i?i:1;out[olen]=0;if(olen==1)out[1]=0;}
            continue;
        }
        if(olen>1&&olen<outsz-1)out[olen++]='/';
        if(len>outsz-1-olen)len=outsz-1-olen;
        memcpy(out+olen,start,len);olen+=len;out[olen]=0;
    }
}
static const LiveEntry *live_dir_table(const char *canonical,unsigned *count){
    if(!strcmp(canonical,"/")){*count=sizeof(live_root_entries)/sizeof(live_root_entries[0]);return live_root_entries;}
    if(!strcasecmp(canonical,"/Game Boy")){*count=2;return live_gameboy_entries;}
    if(!strcasecmp(canonical,"/NES")){*count=1;return live_nes_entries;}
    if(!strcasecmp(canonical,"/PC Engine")){*count=1;return live_pce_entries;}
    if(!strcasecmp(canonical,"/Game Gear")){*count=1;return live_gg_entries;}
    if(!strcasecmp(canonical,"/Videos")){*count=2;return live_videos_entries;}
    if(!strcasecmp(canonical,"/Music")){*count=1;return live_music_entries;}
    if(!strcasecmp(canonical,"/SYSTEM")){*count=0;return live_music_entries;}
    if(!strcasecmp(canonical,"/SYSTEM/IMGS/CUSTOM")||!strcasecmp(canonical,"/SYSTEM/IMGS2/CUSTOM")){
        *count=sizeof(live_custom_entries)/sizeof(live_custom_entries[0]);return live_custom_entries;
    }
    *count=0;return 0;
}
static void live_canonical_dir(const char *norm,char *out,u32 outsz){
    unsigned i;
    if(!strcmp(norm,"/")){strncpy(out,"/",outsz);out[outsz-1]=0;return;}
    if(!strcasecmp(norm,"/SYSTEM")){strncpy(out,"/SYSTEM",outsz);out[outsz-1]=0;return;}
    for(i=0;i<6;i++){
        char cand[64];
        snprintf(cand,sizeof(cand),"/%s",live_folder_names[i]);
        if(!strcasecmp(norm,cand)){strncpy(out,cand,outsz);out[outsz-1]=0;return;}
    }
    strncpy(out,norm,outsz);out[outsz-1]=0;
}
static const char *live_basename(const char *path){
    const char *base=strrchr(path,'/');
    return base?base+1:path;
}
static int live_stem_eq(const char *stem_base,const char *stem_with_ext,const char *target){
    size_t blen=strlen(stem_base),tlen=strlen(target);
    /* stem_base excludes the ".bmp" suffix already */
    return blen==tlen&&!strncasecmp(stem_base,target,tlen);
    (void)stem_with_ext;
}
static int live_serve_bmp(FIL *fp,const u16 *pixels){
    u32 total=54u+120u*80u*2u;
    s32 neg_h=-80;
    u16 planes=1,bpp=16;
    u32 dib=40,off=54,img_size=120u*80u*2u;
    memset(live_bmp_header,0,sizeof(live_bmp_header));
    live_bmp_header[0]='B';live_bmp_header[1]='M';
    memcpy(live_bmp_header+2,&total,4);
    memcpy(live_bmp_header+10,&off,4);
    memcpy(live_bmp_header+14,&dib,4);
    memcpy(live_bmp_header+18,(const u32[]){120u},4);
    memcpy(live_bmp_header+22,&neg_h,4);
    memcpy(live_bmp_header+26,&planes,2);
    memcpy(live_bmp_header+28,&bpp,2);
    memcpy(live_bmp_header+34,&img_size,4);
    live_bmp_pixels=pixels;live_serving=3;live_serve_len=total;
    fp->fptr=0;fp->obj.objsize=total;
    return 1;
}
static int live_open_bmp_for_path(FIL *fp,const char *canonical){
    const char *base=live_basename(canonical);
    size_t blen=strlen(base);
    char stem[256];
    size_t sl;
    unsigned i;
    if(blen<=4||strcasecmp(base+blen-4,".bmp"))return 0;
    sl=blen-4;if(sl>=sizeof(stem))return 0;
    memcpy(stem,base,sl);stem[sl]=0;
    for(i=0;i<5;i++)if(live_stem_eq(stem,stem,live_game_stems[i])||live_stem_eq(stem,stem,live_game_clean_stems[i]))return live_serve_bmp(fp,preview_artwork_pixels[i]);
    for(i=0;i<2;i++)if(live_stem_eq(stem,stem,live_movie_names[i]))return live_serve_bmp(fp,preview_movie_pixels[i]);
    for(i=0;i<6;i++)if(live_stem_eq(stem,stem,live_folder_names[i]))return live_serve_bmp(fp,preview_folder_pixels[i]);
    for(i=0;i<5;i++)if(live_stem_eq(stem,stem,live_game_codes[i]))return live_serve_bmp(fp,preview_artwork_pixels[i]);
    return 0;
}
static int live_open_text(FIL *fp,const char *canonical,const char *text){
    live_serve_ptr=(const u8*)text;live_serve_len=(u32)strlen(text);live_serving=1;
    fp->fptr=0;fp->obj.objsize=live_serve_len;
    return 1;
}
static int live_open_rom_for_path(FIL *fp,const char *canonical){
    const char *base=live_basename(canonical);
    size_t blen=strlen(base);
    unsigned i;
    if(blen<=4)return 0;
    if(strcasecmp(base+blen-4,".gba")&&strcasecmp(base+blen-4,".nes")&&strcasecmp(base+blen-4,".gbc"))return 0;
    for(i=0;i<5;i++){
        size_t nl=strlen(live_game_stems[i]);
        if(blen>nl&&base[nl]=='.'&&!strncasecmp(base,live_game_stems[i],nl)){
            memset(live_rom_buffer,0,sizeof(live_rom_buffer));
            memcpy(live_rom_buffer+0xac,live_game_codes[i],4);
            live_serve_ptr=live_rom_buffer;live_serve_len=sizeof(live_rom_buffer);live_serving=1;
            fp->fptr=0;fp->obj.objsize=live_serve_len;
            return 1;
        }
    }
    return 0;
}
FRESULT live_f_mount(FATFS *fs,const TCHAR *path,BYTE opt){(void)fs;(void)path;(void)opt;return FR_OK;}
FRESULT live_f_open(FIL *fp,const TCHAR *path,BYTE mode){
    char norm[160],canon[160];
    if(!fp||!path)return FR_NO_FILE;
    memset(fp,0,sizeof(*fp));
    live_serving=0;live_serve_ptr=0;live_serve_len=0;
    if(mode&FA_WRITE){live_serving=2;fp->flag=mode;return FR_OK;}
    live_normalize(path,norm,sizeof(norm));
    live_canonical_dir(norm,canon,sizeof(canon));
    if(!strcasecmp(canon,"/SYSTEM/SETTINGS.TXT")){live_open_text(fp,canon,live_settings_text);return FR_OK;}
    if(!strcasecmp(canon,"/SYSTEM/NAME.TXT")||!strcasecmp(canon,"/SYSTEM/NAME")){live_open_text(fp,canon,live_name_text);return FR_OK;}
    if(!strcasecmp(canon,"/SYSTEM/FAVOURITES.TXT")){live_open_text(fp,canon,live_favourites_text);return FR_OK;}
    if(!strcasecmp(canon,"/SYSTEM/RECENT.TXT")){live_open_text(fp,canon,live_recent_text);return FR_OK;}
    if(live_open_bmp_for_path(fp,canon))return FR_OK;
    if(live_open_rom_for_path(fp,canon))return FR_OK;
    return FR_NO_FILE;
}
FRESULT live_f_close(FIL *fp){(void)fp;live_serving=0;live_serve_ptr=0;live_serve_len=0;return FR_OK;}
FRESULT live_f_read(FIL *fp,void *dest,UINT size,UINT *got){
    if(!got)return FR_INVALID_PARAMETER;
    *got=0;
    if(!fp||!dest)return FR_NO_FILE;
    if(live_serving==2)return FR_OK;
    if(live_serving==3){
        u8 *out=(u8*)dest;
        UINT n=0;
        while(n<size&&fp->fptr<live_serve_len){
            u32 pos=(u32)fp->fptr++;
            out[n++]=(u8)(pos<54?live_bmp_header[pos]:((const u8*)live_bmp_pixels)[pos-54]);
        }
        *got=n;
        return FR_OK;
    }
    if(live_serving!=1||!live_serve_ptr)return FR_OK;
    {
        u32 avail=fp->fptr<live_serve_len?live_serve_len-(u32)fp->fptr:0;
        UINT n=size<avail?size:avail;
        memcpy(dest,live_serve_ptr+fp->fptr,n);
        fp->fptr+=n;*got=n;
    }
    return FR_OK;
}
FRESULT live_f_write(FIL *fp,const void *buff,UINT btw,UINT *bw){
    (void)buff;
    if(bw)*bw=btw;
    if(fp)fp->fptr+=btw;
    return FR_OK;
}
FRESULT live_f_lseek(FIL *fp,FSIZE_t ofs){if(fp)fp->fptr=ofs;return FR_OK;}
FRESULT live_f_sync(FIL *fp){(void)fp;return FR_OK;}
FRESULT live_f_truncate(FIL *fp){(void)fp;return FR_OK;}
static FRESULT live_readdir_common(FILINFO *info,DWORD *entry_offset){
    unsigned count=0;
    const LiveEntry *entries=live_dir_table(live_dir_path,&count);
    memset(info,0,sizeof(*info));
    if(!entries||live_dir_cursor>=count){
        info->fname[0]=0;
        if(entry_offset)*entry_offset=0xffffffffu;
        return FR_OK;
    }
    {
        const LiveEntry *e=&entries[live_dir_cursor];
        strncpy(info->fname,e->name,sizeof(info->fname)-1);
        info->fname[sizeof(info->fname)-1]=0;
        info->altname[0]=0;
        info->fsize=e->size;
        info->fattrib=e->is_dir?AM_DIR:AM_ARC;
    }
    if(entry_offset)*entry_offset=(DWORD)(live_dir_cursor*0x20u);
    live_dir_cursor++;
    return FR_OK;
}
FRESULT live_f_opendir(DIR *dp,const TCHAR *path){
    char norm[160],canon[160];
    (void)dp;
    if(!path)path="/";
    live_normalize(path,norm,sizeof(norm));
    live_canonical_dir(norm,canon,sizeof(canon));
    strncpy(live_dir_path,canon,sizeof(live_dir_path)-1);live_dir_path[sizeof(live_dir_path)-1]=0;
    live_dir_cursor=0;
    return FR_OK;
}
FRESULT live_f_closedir(DIR *dp){(void)dp;return FR_OK;}
FRESULT live_f_readdir(DIR *dp,FILINFO *info){(void)dp;if(!info)return FR_INVALID_PARAMETER;return live_readdir_common(info,0);}
FRESULT live_f_readdir_with_offset(DIR *dp,FILINFO *info,DWORD *entry_offset){(void)dp;if(!info)return FR_INVALID_PARAMETER;return live_readdir_common(info,entry_offset);}

FRESULT live_f_open_by_dirent(FIL *fp,const TCHAR *directory,DWORD entry_offset,const TCHAR *expected_sfn,DWORD expected_size){
    (void)fp;(void)directory;(void)entry_offset;(void)expected_sfn;(void)expected_size;
    return FR_NO_FILE;
}
FRESULT live_f_mkdir(const TCHAR *path){(void)path;return FR_OK;}
FRESULT live_f_unlink(const TCHAR *path){(void)path;return FR_OK;}
FRESULT live_f_rename(const TCHAR *path_old,const TCHAR *path_new){(void)path_old;(void)path_new;return FR_OK;}
FRESULT live_f_stat(const TCHAR *path,FILINFO *info){
    char norm[160],canon[160];
    unsigned count=0;
    const LiveEntry *entries;
    if(!path||!info)return FR_NO_FILE;
    memset(info,0,sizeof(*info));
    live_normalize(path,norm,sizeof(norm));
    live_canonical_dir(norm,canon,sizeof(canon));
    entries=live_dir_table(canon,&count);
    if(entries){info->fattrib=AM_DIR;info->fsize=0;return FR_OK;}
    if(!strcasecmp(canon,"/SYSTEM/SETTINGS.TXT")){info->fattrib=AM_ARC;info->fsize=(FSIZE_t)strlen(live_settings_text);return FR_OK;}
    if(!strcasecmp(canon,"/SYSTEM/NAME.TXT")||!strcasecmp(canon,"/SYSTEM/NAME")){info->fattrib=AM_ARC;info->fsize=(FSIZE_t)strlen(live_name_text);return FR_OK;}
    if(!strcasecmp(canon,"/SYSTEM/FAVOURITES.TXT")){info->fattrib=AM_ARC;info->fsize=(FSIZE_t)strlen(live_favourites_text);return FR_OK;}
    if(!strcasecmp(canon,"/SYSTEM/RECENT.TXT")){info->fattrib=AM_ARC;info->fsize=(FSIZE_t)strlen(live_recent_text);return FR_OK;}
    {
        const char *base=live_basename(canon);
        size_t blen=strlen(base);
        unsigned i;
        if(blen>4&&!strcasecmp(base+blen-4,".bmp")){
            char stem[256];size_t sl=blen-4;
            if(sl<sizeof(stem)){
                memcpy(stem,base,sl);stem[sl]=0;
                for(i=0;i<5;i++)if(!strcasecmp(stem,live_game_stems[i])||!strcasecmp(stem,live_game_clean_stems[i])||!strcasecmp(stem,live_game_codes[i])){info->fattrib=AM_ARC;info->fsize=54+120*80*2;return FR_OK;}
                for(i=0;i<2;i++)if(!strcasecmp(stem,live_movie_names[i])){info->fattrib=AM_ARC;info->fsize=54+120*80*2;return FR_OK;}
                for(i=0;i<6;i++)if(!strcasecmp(stem,live_folder_names[i])){info->fattrib=AM_ARC;info->fsize=54+120*80*2;return FR_OK;}
            }
        }
    }
    {
        char parent[160];
        const char *slash=strrchr(canon,'/');
        if(slash){
            unsigned n=0;const LiveEntry *tab;
            const char *base=slash+1;
            size_t plen=(size_t)(slash-canon);
            if(plen==0)plen=1;
            if(plen>=sizeof(parent))plen=sizeof(parent)-1;
            memcpy(parent,canon,plen);parent[plen]=0;
            tab=live_dir_table(parent,&n);
            if(tab){
                unsigned i;
                for(i=0;i<n;i++)if(!strcasecmp(base,tab[i].name)){info->fattrib=tab[i].is_dir?AM_DIR:AM_ARC;info->fsize=tab[i].size;return FR_OK;}
            }
        }
    }
    return FR_NO_FILE;
}
FRESULT live_f_chdir(const TCHAR *path){
    char norm[160],canon[160];
    unsigned count=0;
    if(!path)return FR_NO_PATH;
    live_normalize(path,norm,sizeof(norm));
    live_canonical_dir(norm,canon,sizeof(canon));
    if(live_dir_table(canon,&count)){
        strncpy(live_cwd,canon,sizeof(live_cwd)-1);live_cwd[sizeof(live_cwd)-1]=0;
        return FR_OK;
    }
    return FR_NO_PATH;
}
FRESULT live_f_getcwd(TCHAR *buff,UINT len){
    if(!buff||len<2)return FR_INVALID_PARAMETER;
    strncpy(buff,live_cwd,len-1);buff[len-1]=0;
    return FR_OK;
}
TCHAR *live_f_gets(TCHAR *buff,int len,FIL *fp){
    int n=0;
    if(!buff||len<=0||!fp)return 0;
    if(live_serving!=1||!live_serve_ptr){buff[0]=0;return 0;}
    while(n<len-1){
        char c;
        if(fp->fptr>=live_serve_len)break;
        c=(char)live_serve_ptr[fp->fptr++];
        buff[n++]=c;
        if(c=='\n')break;
    }
    buff[n]=0;
    return n?buff:0;
}
int live_f_puts(const TCHAR *str,FIL *fp){
    int n=str?(int)strlen(str):0;
    if(fp)fp->fptr+=(FSIZE_t)n;
    return n;
}
int live_f_printf(FIL *fp,const TCHAR *str,...){
    char scratch[256];
    va_list ap;
    int n;
    if(!str)return 0;
    va_start(ap,str);
    n=vsnprintf(scratch,sizeof(scratch),str,ap);
    va_end(ap);
    if(n<0)n=0;
    if((u32)n>=sizeof(scratch))n=(int)sizeof(scratch)-1;
    if(fp)fp->fptr+=(FSIZE_t)n;
    return n;
}

static const volatile char live_save_marker[]="SRAM_V113";
int main(void) {
    (void)live_save_marker[0];
    return dssmm_kernel_main();
}
