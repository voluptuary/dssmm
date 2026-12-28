/* Actual kernel renderer with deterministic clock/filesystem seams; no card IO. */
#define main dssmm_kernel_main
#define rtc_enable preview_rtc_enable
#define rtc_disenable preview_rtc_disable
#define rtc_gettime preview_rtc_gettime
#define f_open preview_f_open
#define f_opendir preview_f_opendir
#define f_readdir preview_f_readdir
#define f_closedir preview_f_closedir
#define f_stat preview_f_stat
#define f_chdir preview_f_chdir
#define f_getcwd preview_f_getcwd
#define f_read preview_f_read
#define f_close preview_f_close
#include "../source/ezkernelnew.c"
#undef main

void preview_rtc_enable(void) {}
void preview_rtc_disable(void) {}
int preview_rtc_gettime(u8 *time) {time[0]=0x10;time[1]=0x47;time[2]=0x23;return 0;}
FRESULT preview_f_open(FIL *file,const TCHAR *path,BYTE mode);
FRESULT preview_f_stat(const TCHAR *path,FILINFO *info) {(void)path;(void)info;return FR_NO_FILE;}
FRESULT preview_f_chdir(const TCHAR *path) {(void)path;return FR_NO_PATH;}
FRESULT preview_f_getcwd(TCHAR *path,UINT size) {if(size>1){path[0]='/';path[1]=0;}return FR_OK;}
#include "../build-preview/preview-artwork.h"
/* Directory seam names + Start favourite path come from the builder
 * (preview_dir_names / PREVIEW_START_PATH in preview-artwork.h) so
 * --games-file showcase sets match the artwork arrays and ROM packs;
 * scenes 7-10 preset their cache indices and do not enumerate, so the
 * names only matter for path resolution here. */
static unsigned preview_dir_cursor;
/* Serve builder artwork as BMP files through the FatFs seams so every
   production thumbnail load path (including carousel incoming slots
   during animation) receives real art in this fixture. */
static uint8_t preview_bmp_buffer[54 + 120 * 80 * 2] EWRAM_BSS;
static uint32_t preview_bmp_total;
static int preview_serving;
static u32 preview_f_open_calls;
static u32 preview_f_opendir_calls;
FRESULT preview_f_open(FIL *file,const TCHAR *path,BYTE mode) {
    preview_f_open_calls++;
    (void)mode;
    if(!file || !path) return FR_NO_FILE;
#if PREVIEW_EXTERNAL_ART
    {
        const char *base = strrchr(path, '/');
        size_t blen;
        base = base ? base + 1 : path;
        blen = strlen(base);
        if(blen > 4 && !strcasecmp(base + blen - 4, ".bmp")) {
            char stem[256];
            size_t sl = blen - 4;
            if(sl < sizeof(stem)) {
                memcpy(stem, base, sl); stem[sl] = 0;
                for(unsigned i = 0; i < 5; i++) {
                    const char *dot = strrchr(preview_dir_names[i], '.');
                    size_t nl = dot ? (size_t)(dot - preview_dir_names[i]) : strlen(preview_dir_names[i]);
                    if(strlen(stem) == nl && !strncasecmp(stem, preview_dir_names[i], nl)) {
                        uint32_t w = PREVIEW_ART_STYLE == LAUNCHER_THUMB_STYLE_BOX ? 80 : 120;
                        uint32_t total = 54 + w * 80 * 2;
                        s32 neg_h = -80;
                        u16 planes = 1, bpp = 16;
                        uint32_t dib = 40, off = 54, img_size = w * 80 * 2;
                        memset(preview_bmp_buffer, 0, total);
                        preview_bmp_buffer[0] = 'B'; preview_bmp_buffer[1] = 'M';
                        memcpy(preview_bmp_buffer + 2, &total, 4);
                        memcpy(preview_bmp_buffer + 10, &off, 4);
                        memcpy(preview_bmp_buffer + 14, &dib, 4);
                        memcpy(preview_bmp_buffer + 18, &w, 4);
                        memcpy(preview_bmp_buffer + 22, &neg_h, 4);
                        memcpy(preview_bmp_buffer + 26, &planes, 2);
                        memcpy(preview_bmp_buffer + 28, &bpp, 2);
                        memcpy(preview_bmp_buffer + 34, &img_size, 4);
                        memcpy(preview_bmp_buffer + 54, preview_artwork_pixels[i], w * 80 * 2);
                        preview_bmp_total = total;
                        preview_serving = 1;
                        file->fptr = 0;
                        return FR_OK;
                    }
                }
            }
        }
    }
#endif
    return FR_NO_FILE;
}
FRESULT preview_f_read(FIL *fp, void *dest, UINT size, UINT *got) {
    if(!preview_serving || !fp || !dest) return FR_DISK_ERR;
    {
        uint32_t avail = fp->fptr < preview_bmp_total ? preview_bmp_total - fp->fptr : 0;
        UINT n = size < avail ? size : avail;
        memcpy(dest, preview_bmp_buffer + fp->fptr, n);
        fp->fptr += n;
        if(got) *got = n;
        return FR_OK;
    }
}
FRESULT preview_f_close(FIL *fp) { (void)fp; preview_serving = 0; return FR_OK; }
FRESULT preview_f_opendir(DIR *dir,const TCHAR *path){preview_f_opendir_calls++;(void)dir;(void)path;preview_dir_cursor=0;return FR_OK;}
FRESULT preview_f_readdir(DIR *dir,FILINFO *info){(void)dir;memset(info,0,sizeof(*info));if(preview_dir_cursor<PREVIEW_GAME_COUNT){strcpy(info->fname,preview_dir_names[preview_dir_cursor++]);info->fsize=32768;}return FR_OK;}
FRESULT preview_f_closedir(DIR *dir){(void)dir;return FR_OK;}

static u32 preview_check_system_lookup_policy(void)
{
    char display_name[64];
    u32 opens_before, dirs_before;

    strcpy(currentpath,"/SYSTEM");
    folder_total=0;
    game_total_SD=1;
    recents_view_active=0;
    Launcher_StoreFileRecord(0,"SETTINGS.TXT","SETTINGS.TXT",0);
    memset(Launcher_FavouritesBuffer(),0,
        LAUNCHER_MAX_FAVOURITES*LAUNCHER_FAVOURITE_PATH_LEN);
    strcpy(Launcher_FavouritesBuffer()[0],"/GAMES/ONE.GBA");
    launcher_favourite_count=1;
    launcher_favourites_cache_valid=1;

    opens_before=preview_f_open_calls;
    dirs_before=preview_f_opendir_calls;
    if(Launcher_LoadThumbnailForPath("SETTINGS.TXT","/SYSTEM",
        pReadCache+0x10000,0,0,0) || preview_f_open_calls!=opens_before ||
        preview_f_opendir_calls!=dirs_before)
        return 0;

    dirs_before=preview_f_opendir_calls;
    Launcher_GetSDListDisplayNameWithFavourite(0,20,display_name,sizeof(display_name));
    strcpy(currentpath,"/");
    return preview_f_opendir_calls==dirs_before;
}

/* NOR write replay: the real NORflash_OP.c runs, but card/flash access is
   mocked (DSSMM_NOR_MOCK) and the ROM comes from a generated virtual file.
   The first programmed block parks in the Writing panel so the wrapper can
   screenshot it and check the rendered artwork. */
static u32 preview_nor_rom_size, preview_nor_rom_pos;
static u8 preview_nor_hold;
static unsigned preview_current_scene;
int NOR_MockFOpen(FIL *file,const TCHAR *path,BYTE mode) {
    (void)mode;
    const char *dot=path?strrchr(path,'.'):NULL;
    if(!file || !dot || strcasecmp(dot,".gba")) return FR_NO_FILE;
    file->fptr=0; file->obj.objsize=preview_nor_rom_size;
    preview_nor_rom_pos=0;
    return FR_OK;
}
u32 NOR_MockFSize(FIL *file){(void)file;return preview_nor_rom_size;}
int NOR_MockFLseek(FIL *file,u32 offset){(void)file;if(offset>preview_nor_rom_size)return FR_DISK_ERR;preview_nor_rom_pos=offset;return FR_OK;}
int NOR_MockFRead(FIL *file,void *buffer,UINT count,UINT *read) {
    (void)file;
    u32 available=preview_nor_rom_size-preview_nor_rom_pos;
    UINT n=count<available?count:available;
    for(UINT i=0;i<n;++i)((u8*)buffer)[i]=(u8)(((preview_nor_rom_pos+i)*29u)>>4);
    preview_nor_rom_pos+=n;
    if(read)*read=n;
    return FR_OK;
}
int NOR_MockFClose(FIL *file){(void)file;return FR_OK;}
u8 NOR_MockBlockErase(u32 block_add){(void)block_add;return 1;}
u16 NOR_MockReadId(void){return 0x223D;}
u8 __wrap_Save_NOR_info_with_art_path(u16 *buffer, u32 size, u32 slot,
	const char *art_path, u8 clear_art_paths)
{
	(void)buffer;
	(void)size;
	(void)slot;
	(void)art_path;
	(void)clear_art_paths;
	return 1;
}
int NOR_MockWrite32(u32 address,u8 *buffer,u32 size) {
    (void)address;(void)buffer;(void)size;
    if(preview_nor_hold) {
        volatile u16 *vram=(volatile u16*)0x06000000;
        volatile u8 *status=(volatile u8*)0x0e000000;
        unsigned chromatic=0;
        for(unsigned y=47;y<111;++y)
            for(unsigned x=72;x<168;++x) {
                u16 c=vram[y*240+x];
                unsigned r=c&31,g=(c>>5)&31,b=(c>>10)&31;
                unsigned hi=r>g?(r>b?r:b):(g>b?g:b), lo=r<g?(r<b?r:b):(g<b?g:b);
                if(hi-lo>4)++chromatic;
            }
        status[0]=0xd5;status[1]=(u8)preview_current_scene;status[2]=0xaa;
        status[3]=chromatic>500;
        status[4]=(u8)(chromatic>>8);
        while(1)VBlankIntrWait();
    }
    return 1;
}
/* Seed the Start screen's last-played entry (favourite 0) and its preview
 * cache slot with the first demo game's artwork, scaled like the real
 * thumbnail path. The favourites cache-valid flag stops the loader from
 * wiping the seeded buffer when the FAT seams miss. */
static void preview_seed_start_game(void) {
    strcpy(Launcher_FavouritesBuffer()[0],PREVIEW_START_PATH);
    launcher_favourite_count=1;
    launcher_favourites_cache_valid=1;
    launcher_start_uses_favourites=1;
    launcher_favourite_index=0;
    launcher_start_preview_valid[0]=1;
    launcher_start_preview_mode[0]=1;
    launcher_start_preview_index[0]=0;
    strcpy(launcher_start_preview_path[0],PREVIEW_START_PATH);
#if PREVIEW_EXTERNAL_ART
    Launcher_ScaleThumbToBox(preview_artwork_pixels[0],PREVIEW_ART_STYLE==LAUNCHER_THUMB_STYLE_BOX?80:120,80,launcher_start_preview_cache[0],LAUNCHER_START_THUMB_W,LAUNCHER_START_THUMB_H);
#else
    for(unsigned y=0;y<LAUNCHER_START_THUMB_H;++y)for(unsigned x=0;x<LAUNCHER_START_THUMB_W;++x)launcher_start_preview_cache[0][y*LAUNCHER_START_THUMB_W+x]=RGB((x/8)%32,(y/6)%32,(x/12+y/8)%32);
#endif
}
#ifndef PREVIEW_SCENE
#define PREVIEW_SCENE 0
#endif
static void preview_artwork(unsigned center,unsigned scene) {
#ifndef PREVIEW_FOLDER_COUNT
#define PREVIEW_FOLDER_COUNT 5
#endif
    folder_total=scene==9?(PREVIEW_FOLDER_ART?PREVIEW_FOLDER_COUNT:1):0;game_total_SD=scene==9?4:5;
#if !PREVIEW_FOLDER_IN_ROM
    if(scene==9) {
        static const char *const console_folders[]={"Game Boy","NES","PC Engine","Game Gear","Videos","Music"};
        if(PREVIEW_FOLDER_ART) {
            for(unsigned i=0;i<PREVIEW_FOLDER_COUNT;++i)Launcher_StoreFolderRecord(i,console_folders[i],console_folders[i]);
        } else Launcher_StoreFolderRecord(0,"RETRO GAMES","RETRO GAMES");
    }
#endif
    /* Populate file records once (default game set only) so carousel
       motion image resolution works in this fixture like on hardware. */
    {
        static int preview_records_ready;
        if(!preview_records_ready) {
#ifdef PREVIEW_GAMES_ARE_DEFAULT
            for(unsigned i=0;i<PREVIEW_GAME_COUNT;i++) Launcher_StoreFileRecord(i,preview_dir_names[i],NULL,32768);
#endif
            preview_records_ready=1;
        }
    }
    launcher_active_page=SD_list;launcher_thumbnail_style=PREVIEW_ART_STYLE;
    Launcher_ResetThumbCache();launcher_cache_center_index=center;
    LauncherThumbCache *cache[]={&launcher_cache_prev,&launcher_cache_selected,&launcher_cache_next};
    for(unsigned tile=0;tile<3;++tile) {
        cache[tile]->valid=cache[tile]->has_thumbnail=cache[tile]->custom_thumbnail=1;
        unsigned index_mod=(scene==9&&PREVIEW_FOLDER_ART)?PREVIEW_FOLDER_COUNT:5;
        unsigned index=(center+tile+index_mod-1)%index_mod;
        cache[tile]->absolute_index=index;
        u16 *pixels=(u16*)cache[tile]->thumb_data;
#if PREVIEW_EXTERNAL_ART || PREVIEW_FOLDER_ART
        {
            u8 *header=(u8*)pixels-LAUNCHER_THUMB_BMP_HEADER;
            u32 width=PREVIEW_ART_STYLE==LAUNCHER_THUMB_STYLE_BOX?80:120;
            s32 height=-80;
            u32 size=LAUNCHER_THUMB_BMP_HEADER+width*80*2;
            memset(header,0,LAUNCHER_THUMB_BMP_HEADER);
            header[0]='B';header[1]='M';memcpy(header+2,&size,4);
            memcpy(header+6,"DST1",4);header[10]=LAUNCHER_THUMB_BMP_HEADER;
            header[14]=40;memcpy(header+18,&width,4);memcpy(header+22,&height,4);
            header[26]=1;header[28]=16;
        }
#endif
        if(scene==9 && index<folder_total) {
#if PREVIEW_FOLDER_ART
            dmaCopy((const void*)(PREVIEW_FOLDER_ROM_ADDR+index*PREVIEW_FOLDER_PIXEL_COUNT*2),pixels,PREVIEW_FOLDER_PIXEL_COUNT*2);
#else
            cache[tile]->has_thumbnail=0;
#endif
            continue;
        }
#if PREVIEW_EXTERNAL_ART
        dmaCopy(preview_artwork_pixels[index],pixels,sizeof(preview_artwork_pixels[index]));
#else
        unsigned width=PREVIEW_ART_STYLE==LAUNCHER_THUMB_STYLE_BOX?80:120;
        for(unsigned y=0;y<80;++y)for(unsigned x=0;x<width;++x)
            pixels[y*width+x]=RGB((x/8+index*7)%32,(y/6+index*9)%32,(x/12+y/8+index*4)%32);
#endif
    }
}
#if PREVIEW_EXTERNAL_ART
/* The list-art scaled slot normally loads via SD (the seam misses
   in this fixture); seed it from the demo pixels exactly as the
   loader would after a successful read. Called after workspace
   activation: switching modes memsets the workspace and
   invalidates the slots, so seeding must happen post-activation. */
static void preview_seed_list_art_slot(unsigned center)
{
    int x,y,w,h;
    Launcher_GetListArtRect(&x,&y,&w,&h);
    int slot=Launcher_FindListArtScaledSlot(center,w,h);
    if(slot<0)slot=Launcher_ChooseListArtScaledSlot(center);
    if(slot<0)return;
    Launcher_ScaleThumbToBox(preview_artwork_pixels[center],
        Launcher_ThumbnailSourceWidth(),Launcher_ThumbnailSourceHeight(),
        Launcher_ListArtScaledBuffer((u32)slot),w,h);
    launcher_list_art_scaled_index[slot]=center;
    launcher_list_art_scaled_valid[slot]=1;
    launcher_list_art_scaled_has_art[slot]=1;
    launcher_list_art_scaled_custom[slot]=1;
    launcher_list_art_scaled_sig_w[slot]=(u8)w;
    launcher_list_art_scaled_sig_h[slot]=(u8)h;
    launcher_list_art_scaled_sig_style[slot]=(u8)launcher_thumbnail_style;
    Launcher_TouchListArtScaledSlot((u32)slot);
}
#endif
static u32 preview_list_body_hash(void)
{
    const volatile u16 *screen = (const volatile u16 *)0x06000000;
    u32 hash = 2166136261u;
    for(unsigned i = 19 * 240; i < 160 * 240; ++i)
        hash = (hash ^ screen[i]) * 16777619u;
    return hash;
}

static int preview_list_art_pixels_match(unsigned slot)
{
    const volatile u16 *screen = (const volatile u16 *)0x06000000;
    int x, y, w, h;
    Launcher_GetListArtRect(&x, &y, &w, &h);
    const u16 *art = Launcher_ListArtScaledBuffer(slot);
    for(int row = h / 2; row < h / 2 + 4; ++row)
    {
        unsigned screen_y = y + row;
        u16 stripe = launcher_dark_mode ?
            (screen_y & 1 ? 0 : RGB(3, 3, 3)) :
            (screen_y & 1 ? RGB(31, 31, 31) : RGB(28, 28, 28));
        for(int col = w - 8; col < w - 2; ++col)
        {
            u16 pixel = art[row * w + col];
            if(pixel == LAUNCHER_THUMB_TRANSPARENT_SENTINEL)
                pixel = stripe;
            if(screen[screen_y * 240 + x + col] != pixel)
                return 0;
        }
    }
    return 1;
}

static unsigned preview_check_list_background(void)
{
    gl_show_Thumbnail = launcher_effective_show_thumbnail = LAUNCHER_VIEW_LIST_ART;
    preview_artwork(0, 11);
    Launcher_ActivateThumbnailWorkspace(LAUNCHER_VIEW_LIST_ART);
    Launcher_ApplyThemeColours();

    int w, h;
    Launcher_GetListArtRect(NULL, NULL, &w, &h);
    for(unsigned slot = 0; slot < 3; ++slot)
    {
        u16 *pixels = Launcher_ListArtScaledBuffer(slot);
        for(int y = 0; y < h; ++y)
            for(int x = 0; x < w; ++x)
                pixels[y * w + x] = slot && (x + y) % 5 < 3 ?
                    LAUNCHER_THUMB_TRANSPARENT_SENTINEL : RGB(31 - slot * 8, slot * 8, 10);
        launcher_list_art_scaled_index[slot] = slot;
        launcher_list_art_scaled_valid[slot] = 1;
        launcher_list_art_scaled_has_art[slot] = 1;
        launcher_list_art_scaled_custom[slot] = 1;
        launcher_list_art_scaled_sig_w[slot] = w;
        launcher_list_art_scaled_sig_h[slot] = h;
        launcher_list_art_scaled_sig_style[slot] = launcher_thumbnail_style;
    }

    Launcher_DrawThemeBGFull(Launcher_GetBGImage());
    Launcher_DrawListBodyFromCache(0, 0, 1);
    Launcher_DrawListArtSelectionChange(0, 1, 0);
    u32 moved = preview_list_body_hash();
    if(!launcher_list_art_screen_has_art || launcher_list_art_scaled_selected_slot != 1 ||
       !preview_list_art_pixels_match(1))
        return 1;
    Launcher_DrawThemeBGFull(Launcher_GetBGImage());
    Launcher_DrawListBodyFromCache(0, 1, 1);
    if(moved != preview_list_body_hash())
        return 2;

    Launcher_DrawListArtScrolledBody(1, 1, 1);
    u32 scrolled = preview_list_body_hash();
    if(!launcher_list_art_screen_has_art || launcher_list_art_scaled_selected_slot != 2 ||
       !preview_list_art_pixels_match(2))
        return 3;
    Launcher_DrawThemeBGFull(Launcher_GetBGImage());
    Launcher_DrawListBodyFromCache(1, 1, 1);
    return scrolled == preview_list_body_hash() ? 0x5a : 4;
}

static void preview_draw(unsigned scene,unsigned selected) {
    preview_current_scene=scene;
    Launcher_ApplyThemeColours();
    if(scene==0){Launcher_DrawStartWindow(selected%4);Launcher_DrawStartClock(1); }
    else if(scene==1)Launcher_SettingsDrawList("Settings",SETTINGS_CATEGORY_TOTAL,selected%SETTINGS_CATEGORY_TOTAL,0,Launcher_SettingsCategoryGetLine);
    else if(scene<6) {
        const unsigned categories[]={SETTINGS_CATEGORY_INTERFACE,SETTINGS_CATEGORY_GAMES,SETTINGS_CATEGORY_HARDWARE,SETTINGS_CATEGORY_VIEW};
        unsigned category=categories[scene-2];Launcher_SettingsSelectCategory(category);
        Launcher_SettingsDrawList(Launcher_SettingsCategoryTitle(category),launcher_settings_active_total,selected%launcher_settings_active_total,0,Launcher_SettingsActiveGetLine);
    } else if(scene==6) {
        Launcher_DrawHelpTextPage("Info", launcher_info_lines,
            sizeof(launcher_info_lines) / sizeof(launcher_info_lines[0]), 0);
    } else {
        gl_show_Thumbnail=scene==8?LAUNCHER_VIEW_VERTICAL:scene==11?LAUNCHER_VIEW_LIST_ART:scene==12?LAUNCHER_VIEW_LIST:LAUNCHER_VIEW_HORIZONTAL;
        launcher_effective_show_thumbnail=gl_show_Thumbnail;
        unsigned total=(scene==9&&PREVIEW_FOLDER_ART)?PREVIEW_FOLDER_COUNT:5;
        preview_artwork(selected%total,scene);Launcher_DrawThemeBGFull(Launcher_GetBGImage());
        if(scene==11){
            Launcher_ActivateThumbnailWorkspace(LAUNCHER_VIEW_LIST_ART);
#if PREVIEW_EXTERNAL_ART
            preview_seed_list_art_slot(selected%total);
#endif
            Launcher_DrawListBodyFromCache(0,selected%total,1);
        }
        else if(scene==12){Draw_ModernLauncher_SD(0,selected%total,1);}
        else if(scene!=8){Launcher_PreScaleHorzCache();Draw_ModernLauncher_SD(0,selected%total,1);}
        else {Launcher_PreScaleVertCache();Draw_ModernLauncher_SD_Vertical_State(0,selected%total);}
        Launcher_DrawTopbarName(SD_list);Launcher_DrawTopbarTitle(SD_list,scene==13?"Videos":scene==10?"RETRO GAMES":"SD Card");Launcher_DrawStartClock(1);
    }
    volatile u8 *status=(volatile u8*)0x0e000000;
    status[0]=0xd5;status[1]=scene;status[2]=0xaa;
}

static const volatile char preview_save_marker[]="SRAM_V113";
int main(void) {
    (void)preview_save_marker[0];
    irqInit();irqEnable(IRQ_VBLANK);
    SetMode(MODE_3|BG2_ON);
    REG_BG2PA=REG_BG2PD=256;REG_BG2PB=REG_BG2PC=0;REG_BG2X=REG_BG2Y=0;
    LoadEnglish();
    u32 system_lookup_ok=preview_check_system_lookup_policy();
#ifdef PREVIEW_LANGUAGE_INDEX
    Launcher_ApplyLanguageIndex(PREVIEW_LANGUAGE_INDEX);
#endif
    strcpy(launcher_system_name,"User");
#ifndef PREVIEW_THEME_INDEX
#define PREVIEW_THEME_INDEX 0
#endif
    launcher_theme_index=PREVIEW_THEME_INDEX;
    launcher_topbar_colour=PREVIEW_THEME_INDEX;
#ifdef PREVIEW_DARK
    launcher_dark_mode=PREVIEW_DARK;
#endif
#ifdef PREVIEW_ART_POSITION
    launcher_list_art_position=PREVIEW_ART_POSITION;
#endif
    preview_seed_start_game();
    unsigned scene=PREVIEW_SCENE,selected=PREVIEW_SCENE==9?0:(PREVIEW_SCENE==10?3:(PREVIEW_SCENE>=7?1:0));
    const volatile u8 *request=(const volatile u8*)0x0e000000;
    if(request[0]==0xd6 && request[1]<14 && request[2]==0xaa)scene=request[1];
    if(scene>=7)selected=scene==9?0:(scene==10?3:1);
    if(scene==11)
    {
        u16 position = launcher_list_art_position;
        u16 corners = launcher_art_rounded_corners;
        u16 border = launcher_art_border_mode;
        launcher_list_art_position = LAUNCHER_SIDE_ALIGN_BOTTOM;
        launcher_art_rounded_corners = 1;
        launcher_art_border_mode = 2;
        ((volatile u8*)0x0e000000)[8] = preview_check_list_background();
        launcher_list_art_position = position;
        launcher_art_rounded_corners = corners;
        launcher_art_border_mode = border;
    }
    preview_draw(scene,selected);
    ((volatile u8*)0x0e000000)[7]=system_lookup_ok?0x5a:0;
    while(1) {
        VBlankIntrWait();scanKeys();u16 keys=keysDown();
        /* Keep scene 6 out of the Start/Settings/browser recording cycle. */
        if(keys&KEY_R){scene=(scene+1)%14; if(scene==6)scene=7; selected=scene==9?0:(scene==10?3:(scene>=7?1:0));}
        if(keys&KEY_L){scene=(scene+13)%14; if(scene==6)scene=5; selected=scene==9?0:(scene==10?3:(scene>=7?1:0));}
        if(scene==9 && (keys&KEY_A)){scene=(PREVIEW_FOLDER_ART&&selected==4)?13:10;selected=scene==13?1:3;}
        else if((scene==10||scene==13) && (keys&KEY_B)){int was_videos=(scene==13);scene=9;selected=was_videos?4:0;}
        if(scene>=7 && scene!=11 && (keys&(KEY_DOWN|KEY_UP|KEY_LEFT|KEY_RIGHT))) {
            int move=(keys&(KEY_DOWN|KEY_RIGHT))?1:-1;
            unsigned total=(scene==9&&PREVIEW_FOLDER_ART)?PREVIEW_FOLDER_COUNT:5;
            unsigned next=(selected+total+move)%total;
            Launcher_AnimateCarouselMove(move,next);
            selected=next;
        } else {
            if(keys&KEY_DOWN)++selected;
            if(keys&KEY_UP)selected=selected?selected-1:0;
        }
        if(keys)preview_draw(scene,selected);
    }
}
