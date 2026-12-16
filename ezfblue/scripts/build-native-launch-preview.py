#!/usr/bin/env python3
"""Keep SD_list_MENU unchanged; isolate physical/storage side effects for mGBA."""
from pathlib import Path
import argparse,re,subprocess,struct,shutil,json,hashlib
root=Path(__file__).resolve().parents[1];p=argparse.ArgumentParser();p.add_argument('--mode',type=int,choices=(0,1,2),default=0);p.add_argument("--no-alias",action="store_true");p.add_argument("--long-name",action="store_true");p.add_argument("--matrix",action="store_true");a=p.parse_args()
kernel=root/'targets/blue';out=root/'build/native-launch';out.mkdir(parents=True,exist_ok=True)
s=(kernel/'source/ezbluekernel.c').read_text()
names=['Process_savefile','init_FAT_table','Check_game_RTS_FAT','Make_recently_play_file','Save_last_launch_mode']
for name in names:
 pattern=r'(^\s*(?:static\s+)?(?:u8|u32|void)\s+)'+name+r'(\s*\([^;{}]*\)\s*\{)'
 s,count=re.subn(pattern,lambda m:m[1]+'fixture_unused_'+name+m[2],s,flags=re.M);assert count==1,(name,count)
prototypes='''
u8 Process_savefile(u32,TCHAR*,u32,BYTE);
void init_FAT_table(void);
u32 Check_game_RTS_FAT(TCHAR*,u32);
void Make_recently_play_file(TCHAR*,TCHAR*);
static void Save_last_launch_mode(u32);
'''
s=s.replace('#include "select_raw.h"','#include "select_raw.h"\n'+prototypes)
s=re.sub(r'#include \"([^\"]+)\"',lambda m:'#include \"'+str((kernel/'source'/m[1]).resolve())+'\"' if (kernel/'source'/m[1]).is_file() else m[0],s)
fixture_source=out/'kernel.c'
if not fixture_source.exists() or fixture_source.read_text()!=s:
 fixture_source.write_text(s)
files=[p.name for directory in ('source','source/ff15')for p in (kernel/directory).glob('*.c')if p.name!='ezbluekernel.c'];files+=['native-launch-preview.c']
wrap='f_opendir f_readdir f_readdir_with_offset f_closedir f_chdir f_getcwd f_stat f_open f_read f_lseek f_close f_mkdir Read_SET_info Read_sav_info Check_mde_file Check_cheat_file Set_64MROM_flag Send_FATbuffer GBApatch_Cleanrom GBApatch_DDR rtc_enable rtc_disenable rtc_gettime Blue_BootNative SetRompageWithHardReset keysDown'.split()
subprocess.run(['make','-j2','BUILD=build-launch','TARGET=native-launch','SOURCES=source source/ff15 ../../tests','CFILES='+' '.join(files),'PREVIEW_SCENE=0','PREVIEW_LAUNCH_FLAGS='+' '.join('-Wl,--wrap='+x for x in wrap)],cwd=kernel,check=True)
scenarios=(
 ('fat-sfn',0,False,False), ('exfat',0,True,False),
 ('exfat-long',0,True,True), ('quick-clean',1,True,False),
 ('quick-addon',2,True,False), ('pocketnes-plugin',0,True,False),
  ('image-plugin',0,True,False), ('a26-plugin',0,True,False), ('gbavid-plugin',0,True,False), ('pce-plugin',0,True,False), ('s8gba-plugin',0,True,False), ('ngpgba-plugin',0,True,False), ('gbamp3-plugin',0,True,False), ('txt-plugin',0,True,False),
)
commit=subprocess.check_output(['git','rev-parse','HEAD'],cwd=root,text=True).strip()
source_hash=hashlib.sha256((kernel/'source/ezbluekernel.c').read_bytes()).hexdigest()
base=(kernel/'native-launch.gba').read_bytes()
assert len(base)<0xff0000
for case, mode, no_alias, long_name in scenarios if a.matrix else ((None,a.mode,a.no_alias,a.long_name),):
 target=out/case if case else out
 target.mkdir(parents=True,exist_ok=True)
 shutil.copy2(kernel/'native-launch.elf',target/'native-launch.elf')
 name='PocketNES probe (USA).nes' if case=='pocketnes-plugin' else 'Image probe (USA).png' if case=='image-plugin' else 'Atari probe (USA).a26' if case=='a26-plugin' else 'GBAviad probe (USA).agv' if case=='gbavid-plugin' else 'Turbo probe (USA).pce' if case=='pce-plugin' else 'S8GBA probe (USA).sms' if case=='s8gba-plugin' else 'NGP probe (USA).ngp' if case=='ngpgba-plugin' else 'MP3 probe (USA).mp3' if case=='gbamp3-plugin' else 'Text probe (USA).txt' if case=='txt-plugin' else ('Native long filename '+('A'*130)+' (USA).gba') if long_name else 'Native launch test (USA).gba'
 data=bytearray(base.ljust(0xff0000,b'\xff'))
 data+=struct.pack('<100sI13sB2x',name.encode()[:99],32768,b'' if no_alias else b'NATIVE~1.GBA',int(len(name)>=99))
 data=data.ljust(0xfff000,b'\xff')
 data+=struct.pack('<4I',0x20,mode,no_alias,long_name)+name.encode()+b'\0'
 rom=target/'native-launch.gba'
 rom.write_bytes(data)
 (target/'fixture.json').write_text(json.dumps({'mode':mode,'no_alias':no_alias,'name':name,'source_commit':commit,'source_sha256':source_hash,'rom_sha256':hashlib.sha256(data).hexdigest(),'seams':'real launch UI/path resolution/metadata and PogoShell plugin typing/loading; mocked save, FAT transfer, patch and boot hardware; no physical card qualification'},indent=2)+'\n')
 print(rom)
