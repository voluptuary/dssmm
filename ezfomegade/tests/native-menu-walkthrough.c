/* Walkthrough fixture: production Start/Settings windows and the production
   horizontal-carousel draw/motion path, driven by real button input in one
   continuous natural session (Start -> Settings -> back -> SD carousel ->
   Videos -> back -> Start).
   Visual fixture only: directory records and decoded artwork are seeded
   through the same seams as native-menu-preview.c (BMP f_open seam, folder /
   file record stores, seeded Start preview). No card IO is exercised beyond
   those seams; settings saves miss harmlessly through the f_open seam.
   Carousel moves use Launcher_ShiftThumbCache (the production motion path:
   Launcher_AnimateCarouselMove presents the steps, DrawMotionRest presents
   the rest frame, captions redraw without a full-screen redraw head). */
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
#include "../build-walkthrough/walkthrough-artwork.h"

/* Serve builder artwork as BMP files through the FatFs seams so every
   production thumbnail load path (including carousel incoming slots during
   animation) receives real art: Title art from /SYSTEM/IMGS/, Box art from
   /SYSTEM/IMGS2/ (games), custom folder art, and Videos movie art. */
static uint8_t walk_bmp_buffer[54 + 120 * 80 * 2] EWRAM_BSS;
static uint32_t walk_bmp_total;
static int walk_serving;

static int walk_stem_match(const char *stem, size_t stem_len, const char *name)
{
    size_t nl = strlen(name);
    return stem_len == nl && !strncasecmp(stem, name, nl);
}

static FRESULT walk_serve(FIL *file, const u16 *pixels, uint32_t w)
{
    uint32_t total = 54 + w * 80 * 2;
    s32 neg_h = -80;
    u16 planes = 1, bpp = 16;
    uint32_t dib = 40, off = 54, img_size = w * 80 * 2;
    memset(walk_bmp_buffer, 0, total);
    walk_bmp_buffer[0] = 'B'; walk_bmp_buffer[1] = 'M';
    memcpy(walk_bmp_buffer + 2, &total, 4);
    /* DST1 marker: required so the loader/scaler key transparency (it tags
       0x0000 pixels to the 0x8000 sentinel). The builder stores intended
       transparency as 0x0000 and opaque black as 0x0001, so tagging cannot
       punch holes in black art (e.g. the Game Gear wordmark) -- marking
       every served file DST1 over builder arrays that kept opaque black
       as 0x0000 was the corruption this normalization fixes. */
    memcpy(walk_bmp_buffer + 6, "DST1", 4);
    memcpy(walk_bmp_buffer + 10, &off, 4);
    memcpy(walk_bmp_buffer + 14, &dib, 4);
    memcpy(walk_bmp_buffer + 18, &w, 4);
    memcpy(walk_bmp_buffer + 22, &neg_h, 4);
    memcpy(walk_bmp_buffer + 26, &planes, 2);
    memcpy(walk_bmp_buffer + 28, &bpp, 2);
    memcpy(walk_bmp_buffer + 34, &img_size, 4);
    memcpy(walk_bmp_buffer + 54, pixels, w * 80 * 2);
    walk_bmp_total = total;
    walk_serving = 1;
    file->fptr = 0;
    return FR_OK;
}

FRESULT preview_f_open(FIL *file,const TCHAR *path,BYTE mode) {
    (void)mode;
    if(!file || !path) return FR_NO_FILE;
    {
        const char *base = strrchr(path, '/');
        size_t blen;
        base = base ? base + 1 : path;
        blen = strlen(base);
        if(blen > 4 && !strcasecmp(base + blen - 4, ".bmp")) {
            char stem[256];
            size_t sl = blen - 4;
            int want_box = strstr(path, "IMGS2") != NULL;
            unsigned i;
            if(sl < sizeof(stem)) {
                memcpy(stem, base, sl); stem[sl] = 0;
                for(i = 0; i < WALK_FOLDER_COUNT; i++)
                    if(walk_stem_match(stem, sl, walk_folder_names[i]))
                        return walk_serve(file, walk_folder_box_pixels[i], 80);
                if(want_box) {
                    for(i = 0; i < WALK_MOVIE_COUNT; i++)
                        if(walk_stem_match(stem, sl, walk_movie_stems[i]))
                            return walk_serve(file, walk_movie_box_pixels[i], 80);
                }
                for(i = 0; i < WALK_GAME_COUNT; i++) {
                    const char *dot = strrchr(walk_game_names[i], '.');
                    size_t nl = dot ? (size_t)(dot - walk_game_names[i]) : strlen(walk_game_names[i]);
                    if(sl == nl && !strncasecmp(stem, walk_game_names[i], nl))
                        return want_box ? walk_serve(file, walk_game_box_pixels[i], 80)
                                        : walk_serve(file, walk_game_title_pixels[i], 120);
                }
            }
        }
    }
    return FR_NO_FILE;
}
FRESULT preview_f_read(FIL *fp, void *dest, UINT size, UINT *got) {
    if(!walk_serving || !fp || !dest) return FR_DISK_ERR;
    {
        uint32_t avail = fp->fptr < walk_bmp_total ? walk_bmp_total - fp->fptr : 0;
        UINT n = size < avail ? size : avail;
        memcpy(dest, walk_bmp_buffer + fp->fptr, n);
        fp->fptr += n;
        if(got) *got = n;
        return FR_OK;
    }
}
FRESULT preview_f_close(FIL *fp) { (void)fp; walk_serving = 0; return FR_OK; }
/* Directory seam: serve the seeded root (custom folders, then games) and
   /Videos (movies) listings so production path resolution
   (Launcher_ResolveFullPath / ResolveDirectoryEntry) finds the seeded
   entries exactly as it would on the card. */
static char walk_dir_path[256];
static unsigned walk_dir_cursor;
FRESULT preview_f_opendir(DIR *dir,const TCHAR *path){
    (void)dir;
    memset(walk_dir_path, 0, sizeof(walk_dir_path));
    if(path && path[0]) strncpy(walk_dir_path, path, sizeof(walk_dir_path) - 1);
    else strcpy(walk_dir_path, "/");
    walk_dir_cursor = 0;
    return FR_OK;
}
FRESULT preview_f_readdir(DIR *dir,FILINFO *info){
    (void)dir;
    memset(info,0,sizeof(*info));
    if(!strcmp(walk_dir_path, "/")) {
        if(walk_dir_cursor < WALK_FOLDER_COUNT) {
            strcpy(info->fname, walk_folder_names[walk_dir_cursor++]);
            info->fattrib = AM_DIR;
            return FR_OK;
        }
        if(walk_dir_cursor < WALK_FOLDER_COUNT + WALK_GAME_COUNT) {
            strcpy(info->fname, walk_game_names[walk_dir_cursor - WALK_FOLDER_COUNT]);
            walk_dir_cursor++;
            info->fsize = 32768;
            return FR_OK;
        }
        return FR_OK;
    }
    if(!strcmp(walk_dir_path, "/Videos") && walk_dir_cursor < WALK_MOVIE_COUNT) {
        strcpy(info->fname, walk_movie_names[walk_dir_cursor++]);
        info->fsize = 32768;
        return FR_OK;
    }
    /* Custom thumbnail manifest scan (Launcher_LoadCustomThumbManifest
       enumerates <ThumbnailFolder>/CUSTOM): serve the folder-art pack
       entries. The Videos entry is backed by the custom "V" thumb pixels
       in the builder's folder table, as in native-menu-preview.c. */
    if((!strcmp(walk_dir_path, "/SYSTEM/IMGS2/CUSTOM") ||
        !strcmp(walk_dir_path, "/SYSTEM/IMGS/CUSTOM")) &&
        walk_dir_cursor < WALK_FOLDER_COUNT) {
        strcpy(info->fname, walk_folder_names[walk_dir_cursor]);
        strcat(info->fname, ".bmp");
        walk_dir_cursor++;
        return FR_OK;
    }
    if(!strcmp(walk_dir_path, "/SYSTEM")) {
        if(walk_dir_cursor == 0) { strcpy(info->fname, "IMGS"); info->fattrib = AM_DIR; walk_dir_cursor++; return FR_OK; }
        if(walk_dir_cursor == 1) { strcpy(info->fname, "IMGS2"); info->fattrib = AM_DIR; walk_dir_cursor++; return FR_OK; }
        return FR_OK;
    }
    if((!strcmp(walk_dir_path, "/SYSTEM/IMGS2") || !strcmp(walk_dir_path, "/SYSTEM/IMGS")) &&
        walk_dir_cursor == 0) {
        strcpy(info->fname, "CUSTOM");
        info->fattrib = AM_DIR;
        walk_dir_cursor++;
        return FR_OK;
    }
    if(!strcmp(walk_dir_path, "/SYSTEM/IMGS2/Videos") && walk_dir_cursor < WALK_MOVIE_COUNT) {
        strcpy(info->fname, walk_movie_stems[walk_dir_cursor++]);
        strcat(info->fname, ".bmp");
        return FR_OK;
    }
    return FR_OK;
}
FRESULT preview_f_closedir(DIR *dir){(void)dir;return FR_OK;}

/* Seed the Start screen's last-played entry with the first demo game. The
   120x80 Title art scales into the 56x37 Start thumb at its native aspect
   (the same seeding native-menu-preview.c uses). */
static void walk_seed_start_game(void) {
    strcpy(Launcher_FavouritesBuffer()[0],"/Tiny Digger (USA).gba");
    launcher_favourite_count=1;
    launcher_favourites_cache_valid=1;
    launcher_start_uses_favourites=1;
    launcher_favourite_index=0;
    launcher_start_preview_valid[0]=1;
    launcher_start_preview_mode[0]=1;
    launcher_start_preview_index[0]=0;
    strcpy(launcher_start_preview_path[0],"/Tiny Digger (USA).gba");
    Launcher_ScaleThumbToBox(walk_game_title_pixels_sentinel[0],120,80,launcher_start_preview_cache[0],LAUNCHER_START_THUMB_W,LAUNCHER_START_THUMB_H);
}

static void walk_seed_root_records(void) {
    unsigned i;
    folder_total = WALK_FOLDER_COUNT;
    game_total_SD = WALK_GAME_COUNT;
    for(i = 0; i < WALK_FOLDER_COUNT; i++)
        Launcher_StoreFolderRecord(i, walk_folder_names[i], walk_folder_names[i]);
    for(i = 0; i < WALK_GAME_COUNT; i++)
        Launcher_StoreFileRecord(i, walk_game_names[i], NULL, 32768);
    strcpy(currentpath, "/");
}

static void walk_seed_movie_records(void) {
    unsigned i;
    folder_total = 0;
    game_total_SD = WALK_MOVIE_COUNT;
    for(i = 0; i < WALK_MOVIE_COUNT; i++)
        Launcher_StoreFileRecord(i, walk_movie_names[i], NULL, 32768);
    strcpy(currentpath, "/Videos");
}

static void walk_seed_games_only_records(void) {
    unsigned i;
    folder_total = 0;
    game_total_SD = WALK_GAME_COUNT;
    for(i = 0; i < WALK_GAME_COUNT; i++)
        Launcher_StoreFileRecord(i, walk_game_names[i], NULL, 32768);
    strcpy(currentpath, "/");
}

static void walk_seed_folders_only_records(void) {
    unsigned i;
    folder_total = WALK_FOLDER_COUNT;
    game_total_SD = 0;
    for(i = 0; i < WALK_FOLDER_COUNT; i++)
        Launcher_StoreFolderRecord(i, walk_folder_names[i], walk_folder_names[i]);
    strcpy(currentpath, "/");
}

/* Seed the list-art scaled slot from the builder arrays exactly as the
   production loader would after a successful read (the seam pattern
   native-menu-preview.c uses for its list-art scene).  Direct scaler
   seeding bypasses loader DST1 tagging, and ScaleThumbToBox keys
   transparency on the 0x8000 sentinel -- while the loader-path builder
   arrays store transparency as 0x0000 -- so seed from the builder's
   sentinel-variant arrays (ROM-resident; a RAM scratch copy overflowed
   EWRAM and crashed title mode).  Without this, transparent box padding
   (e.g. Space Marauder) scales as a black canvas in the preview. */
static void walk_seed_list_art_slot(unsigned center)
{
    int x,y,w,h;
    int slot;
    const u16 *src;
    u32 src_w;
    if(center >= WALK_GAME_COUNT) return;
    Launcher_GetListArtRect(&x,&y,&w,&h);
    slot = Launcher_FindListArtScaledSlot(center,w,h);
    if(slot < 0) slot = Launcher_ChooseListArtScaledSlot(center);
    if(slot < 0) return;
    if(launcher_thumbnail_style == LAUNCHER_THUMB_STYLE_BOX) {
        src = walk_game_box_pixels_sentinel[center]; src_w = 80;
    } else {
        src = walk_game_title_pixels_sentinel[center]; src_w = 120;
    }
    Launcher_ScaleThumbToBox(src, (int)src_w, 80,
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

static void walk_draw_center_ex(u32 center, const char *title, u32 view)
{
    if(view == LAUNCHER_VIEW_VERTICAL) {
        Draw_ModernLauncher_SD_Vertical_State(0, center);
    } else if(view == LAUNCHER_VIEW_LIST_ART) {
        Launcher_ActivateThumbnailWorkspace(LAUNCHER_VIEW_LIST_ART);
        walk_seed_list_art_slot(center);
        Launcher_DrawListBodyFromCache(0, center, 1);
    } else if(view == LAUNCHER_VIEW_LIST) {
        /* Production list view is DrawListBodyFromCache(...,0) (text rows);
           Draw_ModernLauncher_SD is the horizontal draw only -- calling it
           with LIST active floats the caption at horizontal coordinates
           with no art panel (fixture bug, not a kernel view). */
        Launcher_DrawListBodyFromCache(0, center, 0);
    } else {
        Draw_ModernLauncher_SD(0, center, 1);
    }
    Launcher_DrawTopbarName(SD_list);
    Launcher_DrawTopbarTitle(SD_list, title);
}

/* One browse loop in the given view (root folders+games, the Videos
   movies, or a carousels-tour record set).  Returns the final center index
   when B is pressed.  At the root, A on the Videos folder returns with
   *enter_pressed set (all other A presses are outside the walk and
   ignored).  Horizontal/vertical moves go through the production
   Launcher_ShiftThumbCache motion path; list views redraw the body. */
static u32 walk_browse_ex(const char *title, u32 center, int is_root, int *enter_pressed, u32 view)
{
    *enter_pressed = 0;
    u32 total = Launcher_GetTotalEntries();
    launcher_active_page = SD_list;
    gl_show_Thumbnail = view;
    launcher_effective_show_thumbnail = view;
    launcher_cache_center_index = 0xFFFFFFFF;
    Launcher_DrawThemeBGFull(Launcher_GetBGImage());
    if(view == LAUNCHER_VIEW_HORIZONTAL) Launcher_PreScaleHorzCache();
    else if(view == LAUNCHER_VIEW_VERTICAL) Launcher_PreScaleVertCache();
    walk_draw_center_ex(center, title, view);
    Launcher_DrawStartClock(1);
    while(1) {
        VBlankIntrWait();
        scanKeys();
        {
            u16 keys = keysDown();
            int move = 0;
            u32 next = center;
            if(keys & KEY_B) return center;
            if(is_root && (keys & KEY_A) && center == 4) { *enter_pressed = 1; return center; }
            if(keys & (KEY_RIGHT | KEY_DOWN)) {
                next = center + 1;
                if(next >= total) {
                    if(!Launcher_BrowserWrapAroundEnabled() || total <= 1) continue;
                    next = 0;
                }
                move = 1;
            } else if(keys & (KEY_LEFT | KEY_UP)) {
                if(center == 0) {
                    if(!Launcher_BrowserWrapAroundEnabled() || total <= 1) continue;
                    next = total - 1;
                } else next = center - 1;
                move = -1;
            }
            if(move) {
                if(view == LAUNCHER_VIEW_HORIZONTAL || view == LAUNCHER_VIEW_VERTICAL) {
                    Launcher_ShiftThumbCache(move, next);
                    center = next;
                    walk_draw_center_ex(center, title, view);
                } else {
                    center = next;
                    Launcher_DrawThemeBGFull(Launcher_GetBGImage());
                    walk_draw_center_ex(center, title, view);
                }
            }
        }
    }
}

static u32 walk_browse(const char *title, u32 center, int is_root, int *enter_pressed)
{
    return walk_browse_ex(title, center, is_root, enter_pressed, LAUNCHER_VIEW_HORIZONTAL);
}

static const volatile char walk_save_marker[]="SRAM_V114";
int main(void) {
    (void)walk_save_marker[0];
    irqInit();irqEnable(IRQ_VBLANK);
    SetMode(MODE_3|BG2_ON);
    REG_BG2PA=REG_BG2PD=256;REG_BG2PB=REG_BG2PC=0;REG_BG2X=REG_BG2Y=0;
    LoadEnglish();
    Launcher_ApplyLanguageIndex(1); /* English (US) */
    strcpy(launcher_system_name,"User");
    launcher_theme_index=0;
    launcher_wrap_around = LAUNCHER_WRAP_ON;
    gl_show_Thumbnail = LAUNCHER_VIEW_HORIZONTAL;
    launcher_effective_show_thumbnail = LAUNCHER_VIEW_HORIZONTAL;
    UIAudio_Init();
    walk_seed_start_game();
    /* Boot-mode byte in the pre-written record pack area (builder --mode):
       the recorder splices three segments from three ROM builds of this one
       fixture (G full flow, M Videos movies, R root-at-Videos back-out)
       because the mGBA-read-only PSRAM record window can hold only one
       record set per ROM image. */
    {
        u8 boot_mode = *(volatile u8*)0x08FF0500;
        if(boot_mode == 'M') {
            int entered = 0;
            /* Match the view settings the full-flow segment ends with. */
            launcher_thumbnail_style = LAUNCHER_THUMB_STYLE_BOX;
            launcher_horizontal_side_align = LAUNCHER_SIDE_ALIGN_BOTTOM;
            walk_seed_movie_records();
            while(1) walk_browse("Videos", 0, 0, &entered);
        }
        if(boot_mode == 'R') {
            int entered = 0;
            launcher_thumbnail_style = LAUNCHER_THUMB_STYLE_BOX;
            launcher_horizontal_side_align = LAUNCHER_SIDE_ALIGN_BOTTOM;
            walk_seed_root_records();
            walk_browse("SD Card", 4, 1, &entered);
            launcher_start_selected = 0;
            while(1) Launcher_StartWindow();
        }
        /* Carousels-tour boot modes (record-menu-walkthrough.py
           --carousels): production browse loops in one view each. */
        if(boot_mode == 'H' || boot_mode == 'T' || boot_mode == 'V' ||
           boot_mode == 'F' || boot_mode == 'L' || boot_mode == 'S') {
            int entered = 0;
            u32 view = LAUNCHER_VIEW_HORIZONTAL;
            if(boot_mode == 'H') {
                launcher_thumbnail_style = LAUNCHER_THUMB_STYLE_BOX;
                launcher_carousel_equal_sides = 0;
                launcher_horizontal_side_align = LAUNCHER_SIDE_ALIGN_BOTTOM;
                walk_seed_games_only_records();
            } else if(boot_mode == 'T') {
                launcher_thumbnail_style = LAUNCHER_THUMB_STYLE_TITLE;
                launcher_carousel_equal_sides = 1;
                launcher_horizontal_side_align = LAUNCHER_SIDE_ALIGN_CENTER;
                walk_seed_games_only_records();
            } else if(boot_mode == 'V') {
                view = LAUNCHER_VIEW_VERTICAL;
                launcher_thumbnail_style = LAUNCHER_THUMB_STYLE_BOX;
                launcher_carousel_equal_sides = 0;
                launcher_vertical_side_align = LAUNCHER_SIDE_ALIGN_CENTER;
                walk_seed_games_only_records();
            } else if(boot_mode == 'F') {
                launcher_thumbnail_style = LAUNCHER_THUMB_STYLE_BOX;
                launcher_carousel_equal_sides = 0;
                launcher_horizontal_side_align = LAUNCHER_SIDE_ALIGN_BOTTOM;
                walk_seed_folders_only_records();
            } else if(boot_mode == 'L') {
                view = LAUNCHER_VIEW_LIST_ART;
                launcher_thumbnail_style = LAUNCHER_THUMB_STYLE_BOX;
                walk_seed_games_only_records();
            } else {
                view = LAUNCHER_VIEW_LIST;
                launcher_thumbnail_style = LAUNCHER_THUMB_STYLE_BOX;
                walk_seed_games_only_records();
            }
            while(1) walk_browse_ex("SD Card", 0, 0, &entered, view);
        }
    }
    while(1) {
        u32 res = Launcher_StartWindow();
        if(res == 1) {
            /* Settings: categories, submenus and View options are the
               production windows; B backs out to this Start screen. */
            Launcher_SettingsWindow();
        } else if(res == 0) {
            /* SD Card root carousel (custom folders first, then games). */
            u32 root_center = 0;
            walk_seed_root_records();
            while(1) {
                int entered = 0;
                root_center = walk_browse("SD Card", root_center, 1, &entered);
                if(entered) {
                    /* Videos folder: all movie-art entries. */
                    walk_seed_movie_records();
                    walk_browse("Videos", 0, 0, &entered);
                    walk_seed_root_records();
                    root_center = 4;
                    continue;
                }
                break;
            }
            launcher_start_selected = 0; /* clean loop back to first frame */
        }
        /* res 2 (NOR) / 4 (Last Played launch) are not part of the walk. */
    }
}
