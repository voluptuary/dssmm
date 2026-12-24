#ifndef EZ_DEFINE_HEADER
#define EZ_DEFINE_HEADER

void Launcher_DrawNORWriteBackground(void);
void Launcher_UpdateNORWriteClock(unsigned int force);
void Launcher_DrawPopupPanelAt(unsigned int x, unsigned int y);
void Launcher_RestoreNorPanelRows(unsigned long rel_y, unsigned long h);
void Launcher_PrepareNorWaitPanel(void);
void Launcher_InvalidateMenuImage(void);

#define MAX_pReadCache_size 0x20000
#define PSRAM_CAPACITY_BYTES 0x02000000UL
#define PSRAM_WINDOW_BYTES 0x00800000UL
#define PSRAM_WINDOW_PAGE_STEP 0x1000U
#define PSRAM_PLUGIN_WINDOW_BYTES 0x00400000UL
#define PSRAM_PLUGIN_PAGE_STEP 0x0800U
#define MAX_files     0x200
#define MAX_folder    0x60
#define MAX_NOR				0x40

#define MAX_path_len 0x100

#define FAT_table_size 0x400
#define FAT_table_SAV_offset 0x200
#define FAT_table_RTS_offset 0x300

#define DEBUG

#define VideoBuffer    (u16*)0x6000000
#define Vcache         (u16*)pReadCache
#define RGB(r,g,b) ((r)+(g<<5)+(b<<10))

#define PSRAMBase_S98			(void*)0x08800000
#define FlashBase_S98 		(u32)0x09000000
#define FlashBase_S98_end (u32)0x09800000

#define SAVE_sram_base (u32)0x0E000000
#define SRAMSaver		   (u32)0x0E000000

#define UNBCD(x) (((x) & 0xF) + (((x) >> 4) * 10))
#define _BCD(x) ((((x) / 10)<<4) + ((x) % 10))
#define _YEAR	0
#define _MONTH	1
#define _DAY	2
#define _WKD	3
#define _HOUR	4
#define _MIN	5
#define _SEC	6

#define	_UnusedVram 		(void*)0x06012c00

#define FlashBase_S71		(void*)0x08000000

#define SAVE_info_offset 0x790000
#define NOR_info_offset 0x7A0000
#define SET_info_offset 0x7B0000


#define SAVER_FOLDER "/SYSTEM/SAVER"

#define  DMA_COPY_MODE 0X1
#define  SET_PARAMETER_MODE  0x2







#define address_language 0
#define address_v_reset 1
#define address_v_rts	2
#define address_v_sleep 3
#define address_v_cheat 4
#define address_edit_sleephotkey_0 5
#define address_edit_sleephotkey_1 6
#define address_edit_sleephotkey_2 7
#define address_edit_rtshotkey_0 8
#define address_edit_rtshotkey_1 9
#define address_edit_rtshotkey_2 10
#define address_engine_sel  11
#define address_show_Thumbnail 12
#define address_ingame_RTC_open_status 13
#define address_auto_save_sel 14
#define address_ModeB_INIT 15
#define address_led_open_sel 16
#define address_Breathing_R 17
#define address_Breathing_G 18
#define address_Breathing_B 19
#define address_SD_R 20
#define address_SD_G 21
#define address_SD_B 22
#define address_toggle_reset 23
#define address_toggle_backup 24

#define address_saveMODE 64
#define address_max 65

#define newomega_top_bin_size  0x535bc////0x536d0//0x534A8//
#define newomega_top_bin_address (void*)0x08195000


#define LX9_FW_built_in_ver 5
#define LX16_FW_built_in_ver 7

#define LX9_newomega_top_bin_address (void*)0x08195000
#define LX9_newomega_top_bin_size  0x535bc////0x536d0//0x534A8//
#define LX9_wirte_address 0x80000
#define LX9_FW_crc32 0x7E33C4FB //0x76352215:fw4

#define LX16_newomega_top_bin_address (void*)0x08200000
#define LX16_newomega_top_bin_size  0x716A0
#define LX16_wirte_address 0x100000
#define LX16_FW_crc32 0x709EF09C

extern const unsigned char gImage_English_manual[9800]__attribute__((aligned(4)));
extern const unsigned char gImage_Chinese_manual[9800]__attribute__((aligned(4)));
extern const unsigned char gImage_HELP[76800]__attribute__((aligned(4)));
extern const unsigned char gImage_icons[1344]__attribute__((aligned(4)));
extern const unsigned char gImage_MENU[36960]__attribute__((aligned(4)));
extern const unsigned char gImage_SET[76800]__attribute__((aligned(4)));
extern const unsigned char gImage_START[76800]__attribute__((aligned(4)));

const unsigned char *Launcher_ImageHELP(void);
const unsigned char *Launcher_ImageMENU(void);
const unsigned char *Launcher_ImageSDList(void);
const unsigned char *Launcher_ImageSET(void);
const unsigned char *Launcher_ImageSTART(void);
const unsigned short *Launcher_ImageIconGBA(void);
const unsigned short *Launcher_ImageIconFolder(void);
const unsigned short *Launcher_ImageIconChip(void);

#ifndef LAUNCHER_THEME_ASSET_DEFINITIONS
#define gImage_HELP (Launcher_ImageHELP())
#define gImage_MENU (Launcher_ImageMENU())
#define gImage_NOR (Launcher_ImageSDList())
#define gImage_SD (Launcher_ImageSDList())
#define gImage_SET (Launcher_ImageSET())
#define gImage_START (Launcher_ImageSTART())
#define gImage_icon_gba (Launcher_ImageIconGBA())
#define gImage_icon_folder (Launcher_ImageIconFolder())
#define gImage_icon_chip (Launcher_ImageIconChip())
#endif

#endif
