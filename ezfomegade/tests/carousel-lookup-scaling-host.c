/* Reuse the real in-memory FatFs fixture; counters are injected only in its
   temporary host copy of ff.c, never in firmware or on the target. */
#include <strings.h>

#define TEST_SECTORS 73728U
#define main existing_long_name_tests
#define disk_read read_fixture_disk
#include "fatfs-long-name-host.c"
#undef disk_read
#undef main
unsigned long metric_dir_find, metric_dir_next, metric_f_open, metric_f_open_by_dirent, metric_f_read;
static unsigned long metric_sectors;

DRESULT disk_read(BYTE pdrv, BYTE *buffer, LBA_t sector, UINT count)
{
    metric_sectors += count;
    return read_fixture_disk(pdrv, buffer, sector, count);
}

static void reset_metrics(void)
{
    metric_dir_find=metric_dir_next=metric_f_open=metric_f_open_by_dirent=metric_f_read=0;
    metric_sectors=0;
}
static unsigned long open_case(const char *directory, unsigned n, int missing)
{
    char path[180]; FIL file; FRESULT result; UINT got; char bytes[3];
    snprintf(path,sizeof(path),"%s/Game Collection Item %03u.gba",directory,missing ? n+9 : n-1);
    reset_metrics();
    result=f_open(&file,path,FA_READ);
    if(missing) check(result==FR_NO_FILE,"missing file stays absent");
    else
    {
        check(result==FR_OK,"late-position existing file opens");
        check(f_read(&file,bytes,sizeof(bytes),&got)==FR_OK && got==3 && !memcmp(bytes,"rom",3),"opened identity has expected payload");
        check(f_close(&file)==FR_OK,"close measured file");
    }
    check(metric_f_open==1,"one measured open");
    printf("FatFs N=%u %s: opens=%lu reads=%lu dir_find=%lu dir_next=%lu\n",n,missing?"missing":"last ordinary LFN",metric_f_open,metric_f_read,metric_dir_find,metric_dir_next);
    return metric_dir_next;
}
static unsigned long indexed_open_case(const char *directory, unsigned n)
{
    DIR dir; FILINFO info; FIL file; DWORD offset=0xFFFFFFFF; DWORD size=0;
    char alias[FF_SFN_BUF+1]={0}; char path[180]; char bytes[3]; UINT got=0;
    unsigned target=n-1; int found=0; FRESULT result; unsigned long fast_dir_next;
    snprintf(path,sizeof(path),"%s/Game Collection Item %03u.gba",directory,target);
    check(f_opendir(&dir,directory)==FR_OK,"open directory to capture indexed file offset");
    while(f_readdir_with_offset(&dir,&info,&offset)==FR_OK && info.fname[0])
    {
        if(strcmp(info.fname,strrchr(path,'/')+1)==0)
        {
            size=info.fsize;
            strncpy(alias,info.altname[0]?info.altname:info.fname,sizeof(alias)-1);
            alias[sizeof(alias)-1]=0;
            found=1;
            break;
        }
    }
    check(f_closedir(&dir)==FR_OK && found,"capture target file offset and SFN");
    check(offset!=0xFFFFFFFF,"FAT readdir returns the current SFN entry offset");
    reset_metrics();
    result=f_open_by_dirent(&file,directory,offset,alias,size);
    check(result==FR_OK,"open indexed FAT entry");
    check(f_read(&file,bytes,sizeof(bytes),&got)==FR_OK && got==3 && !memcmp(bytes,"rom",3),
        "indexed open reads the same ROM payload");
    check(f_close(&file)==FR_OK,"close indexed ROM file");
    check(metric_f_open_by_dirent==1,"one indexed open call");
    check(metric_dir_next<20,"indexed open avoids scanning the large title directory");
    fast_dir_next=metric_dir_next;
    printf("FatFs N=%u validated indexed open: opens=%lu dir_find=%lu dir_next=%lu\n",
        n,metric_f_open_by_dirent,metric_dir_find,fast_dir_next);

    /* Stale or mismatched hints fail closed; the normal path still opens the
       requested object and remains the production fallback. */
    reset_metrics();
    check(f_open_by_dirent(&file,directory,offset,"WRONG.GBA",size)!=FR_OK,
        "mismatched SFN hint is rejected");
    check(f_open(&file,path,FA_READ)==FR_OK,"ordinary path fallback opens after a stale hint");
    check(f_close(&file)==FR_OK,"close path-fallback file");
    check(f_open_by_dirent(&file,directory,offset,alias,size+1)!=FR_OK,
        "changed-size hint is rejected");
    return fast_dir_next;
}

typedef unsigned int u32;
typedef unsigned char u8;
#define MAX_files 512
static volatile u32 pMirror_index[MAX_files];
static DIR launcher_mirror_index_dir;
static FILINFO launcher_path_resolve_info;
static const char *launcher_mirror_index_root;
static u32 launcher_mirror_index_count;
static u8 launcher_mirror_index_done;
static FIL gfile;
static u32 Launcher_ThumbnailReadSize(void) { return 3; }
static void UIAudio_StopForSharedBufferUse(void) {}
static u32 Launcher_ReadThumbnailBytes(FIL *file, u8 *dst, u32 size, UINT *got)
{
    return f_read(file, dst, size, got);
}

static const char *art_root;
static const char *Launcher_ThumbnailFolder(void) { return art_root; }

#include "mirror-index.impl.h"

static void mirrored_art_case(BYTE format, const char *label)
{
    const char *directory = "0:/SYSTEM/IMGS/Game Collections/Role Playing";
    const unsigned count = 240;
    MKFS_PARM options = { .fmt = format | FM_SFD, .au_size = SECTOR_SIZE };
    unsigned char work[4096], bytes[3];
    unsigned long ordinary_steps, ordinary_sectors, build_sectors;
    char path[180], first[180], previous[180];

    f_mount(NULL, "0:", 0);
    check(f_mkfs("0:", &options, work, sizeof(work)) == FR_OK, "format artwork volume");
    mount_disk();
    check(f_mkdir("0:/SYSTEM") == FR_OK, "create SYSTEM");
    check(f_mkdir("0:/SYSTEM/IMGS") == FR_OK, "create IMGS");
    check(f_mkdir("0:/SYSTEM/IMGS/Game Collections") == FR_OK, "create artwork parent");
    check(f_mkdir(directory) == FR_OK, "create nested artwork directory");
    for(unsigned i = 0; i < count; i++)
    {
        snprintf(path, sizeof(path), "%s/Role Playing Game %03u.bmp", directory, i);
        write_file(path, i == count - 1 ? "end" : "art");
    }
    snprintf(first, sizeof(first), "%s/Role Playing Game 000.bmp", directory);
    snprintf(previous, sizeof(previous), "%s/Role Playing Game %03u.bmp", directory, count - 2);
    art_root = "0:/SYSTEM/IMGS";

    DIR probe;
    FILINFO info;
    DWORD record;
    check(f_opendir(&probe, directory) == FR_OK, "open nested directory");
    check(f_readdir_with_record(&probe, &info, &record) == FR_OK &&
          !strcmp(info.fname, "Role Playing Game 000.bmp"), "enumerate first LFN record");
    FRESULT opened = f_open_from_record(&gfile, &probe, record, info.fname);
    if(opened != FR_OK)
        fprintf(stderr, "%s: first record offset %lu, open result %u\n",
                label, (unsigned long)record, (unsigned)opened);
    check(opened == FR_OK, "open first LFN record directly");
    check(f_close(&gfile) == FR_OK && f_closedir(&probe) == FR_OK, "close test handles");

    reset_metrics();
    check(Launcher_LoadThumbnailFile(path, bytes) && !memcmp(bytes, "end", 3),
        "ordinary nested art read returns the last image");
    ordinary_steps = metric_dir_next;
    ordinary_sectors = metric_sectors;

    reset_metrics();
    check(Launcher_LoadIndexedMirror(first, bytes) && !memcmp(bytes, "art", 3),
        "prime the mirror directory and read the first file");
    check(launcher_mirror_index_count == 1, "initial lookup indexes only the first record");
    build_sectors = metric_sectors;
    check(Launcher_LoadIndexedMirror(previous, bytes) && !memcmp(bytes, "art", 3),
        "index can resume after an intervening file read");
    check(launcher_mirror_index_count == count - 1, "index stops at the requested image");

    reset_metrics();
    check(Launcher_LoadIndexedMirror(path, bytes) && !memcmp(bytes, "end", 3),
        "sequential lookup resumes at the next record and returns the same art");
    check(launcher_mirror_index_count == count, "all encountered image records retained");
    check(!metric_f_open && !metric_dir_find && metric_dir_next < 24,
        "warm lookup avoids path traversal and artwork directory scan");
    check(metric_sectors * 2 < ordinary_sectors,
        "warm art lookup issues fewer metadata sector reads");
    printf("%s nested mirror (%u LFN files): ordinary %lu directory steps/%lu sectors; "
           "next record %lu steps/%lu sectors; initial lookup %lu sectors\n",
           label, count, ordinary_steps, ordinary_sectors, metric_dir_next, metric_sectors,
           build_sectors);
    reset_metrics();
    check(Launcher_LoadIndexedMirror(first, bytes) && !memcmp(bytes, "art", 3) &&
          !metric_f_open && !metric_dir_find,
        "reverse move reuses an already indexed record");

    /* A colliding hint must not load the first image in place of the last. */
    pMirror_index[count - 1] = (pMirror_index[count - 1] & 0xFFFF0000) |
                               (pMirror_index[0] & 0xFFFF);
    check(!Launcher_LoadIndexedMirror(path, bytes), "wrong LFN record rejected");
    check(Launcher_LoadThumbnailFile(path, bytes) && !memcmp(bytes, "end", 3),
        "ordinary full path recovers a rejected hint");
    Launcher_ResetMirrorIndex();
    check(Launcher_LoadIndexedMirror(path, bytes) && !memcmp(bytes, "end", 3),
        "index rebuild after leaving a directory");
    Launcher_ResetMirrorIndex();
}

int main(void)
{
    const unsigned counts[]={30,60,90,120,240};
    unsigned i, entries; unsigned long prev_hit=0,prev_miss=0,hit,miss,indexed;
    char directory[24];
    memset(disk,0,sizeof(disk)); format_disk();
    for(i=0;i<sizeof(counts)/sizeof(counts[0]);i++)
    {
        snprintf(directory,sizeof(directory),"0:/SCALE%u",counts[i]);
        entries=run_indexed_name_performance_case(counts[i],directory);
        printf("indexed N=%u: complete names 0 resolver scans; clipped scan=%u returned entries\n",counts[i],entries);
        hit=open_case(directory,counts[i],0); miss=open_case(directory,counts[i],1);
        indexed=indexed_open_case(directory,counts[i]);
        check(hit>prev_hit && miss>prev_miss,"ordinary directory traversal grows with fixture size");
        check(indexed<20,"indexed open remains bounded as the title directory grows");
        prev_hit=hit; prev_miss=miss;
    }
    mirrored_art_case(FM_FAT32, "FAT32");
    mirrored_art_case(FM_EXFAT, "exFAT");
    puts("Metadata and sector counts only; no physical SD latency or frame-time claim.");
    return 0;
}
