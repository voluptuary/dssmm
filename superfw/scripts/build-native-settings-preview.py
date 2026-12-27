#!/usr/bin/env python3
"""Build a ROM running the linked firmware settings/menu with SRAM-backed test SD."""
from pathlib import Path
import argparse,struct,subprocess,os,json,re,hashlib
root=Path(__file__).resolve().parents[1]
recent_carousel_scenes={28,29,30,31,32,33,34}
SYSTEM_FOLDERS=('NES','Game Boy','Game Boy Color','Game Gear','PC Engine')
SD_GAMES=('Tiny Digger (USA).gba','Dino Splash (USA).gba','Solar Knight (USA).gba','Cyber Fox (USA).nes','Space Marauder (USA).gbc')
RECENT_GAMES=('Tiny Digger (USA).gba','Dino Splash (USA).gba','Solar Knight (USA).gba')
p=argparse.ArgumentParser()
p.add_argument('--elf',type=Path,default=root/'firmware.ewram.elf')
p.add_argument('--out',type=Path,default=root/'build/native-settings')
p.add_argument('--scene',type=int,choices=tuple(n for n in range(38) if n not in (25,26)),default=0,help='Preview scene (25/26 removed; 36/37 are the Help topic list and first topic, Chis builds)')
p.add_argument('--font',type=int,choices=(0,1),default=None,help='Override font: 0 native, 1 DSSMM (default: DSSMM in DS themes)')
p.add_argument("--reference",action="store_true")
p.add_argument('--clock-format',type=str,choices=('24','12'),default='24',help="Reference-mode clock format; 12 shows AM/PM")
p.add_argument("--art-dir",type=Path,help="Optional original showcase PNGs")
p.add_argument("--folder-art-archive",type=Path,help="Folder-art ZIP for the SD folder scene")
p.add_argument("--save-during-carousel",action="store_true",help="Exercise real settings IO while rendering cached NOR art")
p.add_argument("--carousel-effects",action="store_true",help="Compare dirty and full redraws during NOR carousel motion")
p.add_argument("--showcase",action="store_true",help="D-pad navigation in Start and synthetic artwork carousels; no launch actions")
p.add_argument("--progress-action",type=int,choices=range(10),default=0)
p.add_argument("--recent-title",help="Read-only synthetic recent filename")
p.add_argument("--pending-art",choices=("list","title","box"),help="Pending-save screen artwork mode")
p.add_argument('--theme',type=int,choices=(6,7),default=6)
p.add_argument('--topbar',type=int,choices=range(7),default=0)
p.add_argument("--recent-art",choices=("title","box"))
p.add_argument('--accent',type=int,choices=range(7),help="Override menu accent color 0..6")
p.add_argument('--view',type=int,choices=(-1,0,1,2),default=-1,help="Override browser view:0 list,1 horizontal,2 vertical")
p.add_argument('--art-position',type=int,choices=(0,1,2),default=None,help='Override list art position: 0 top, 1 center, 2 bottom')
p.add_argument('--list-folders',type=int,choices=(0,1),default=None,help='Override List folders setting')
p.add_argument('--side-size',type=int,choices=(0,1),default=None,help='Override Side size: 0 small, 1 equal')
p.add_argument('--art-border',type=int,choices=(0,1,2,3,4),default=None,help='Override Art border: 0 off, 1 accent, 2 black, 3 gray, 4 white')
p.add_argument('--rounded',type=int,choices=(0,1,2,3),default=None,help='Override Rounded corners: 0 off, 1 full, 2 no start, 3 custom only')
p.add_argument('--boot-to',type=int,choices=(0,1,2,3,4,5),default=None,help='Override Boot to: 0 start, 1 sd, 2 nor, 3 last game, 4 recents, 5 favorites')
p.add_argument('--wrap-list',type=int,choices=(0,1,2),default=None,help='Override Wrap list: 0 off, 1 on, 2 on not system')
p.add_argument('--animations',type=int,choices=(0,1),default=None,help='Override Animations: 0 off, 1 on')
p.add_argument('--start-screen',type=int,choices=(0,1),default=None,help='Override Start screen: 0 off, 1 on')
p.add_argument('--vertical-side',type=int,choices=(0,1,2,3),default=None,help='Override Vertical side: 0 left, 1 right, 2 center, 3 custom')
p.add_argument('--horizontal-side',type=int,choices=(0,1,2,3),default=None,help='Override Horizontal side: 0 top, 1 bottom, 2 center, 3 custom')
p.add_argument('--sounds',type=int,choices=(0,1),default=None,help='Override Sounds: 0 off, 1 on')
p.add_argument('--boot-mode',type=int,choices=(0,1,2),default=None,help='Override Boot mode: 0 menu, 1 clean, 2 addon')
p.add_argument('--quick-start',type=int,choices=range(0,11),default=None,help='Override Quick start hotkey index')
p.add_argument('--last-launch',type=int,choices=(0,1),default=None,help='Override Last launch mode: 0 clean, 1 addon')
p.add_argument('--sd-folders',action='store_true',help="Scene24: per-system folder art instead of game art")
p.add_argument('--folder-art-mode',choices=('title','box'),default='box',help="Folder art size/title-or-box source")
a=p.parse_args()
assert not a.recent_art or (a.scene==10 and a.recent_title),"Start art needs scene10 and --recent-title"
assert not a.pending_art or (a.scene==27 and a.recent_title),"Pending-save art needs scene27 and --recent-title"
assert a.scene!=27 or a.recent_title,"Pending-save scene needs --recent-title"
assert a.clock_format!='12' or a.reference,"12-hour clock needs --reference"
a.out.mkdir(parents=True,exist_ok=True)
if a.scene==24 and not a.art_dir and not a.sd_folders:p.error('SD artwork showcase needs --art-dir')
if a.sd_folders and not (a.scene==24 and a.folder_art_archive):p.error('Per-system folder art needs scene24 and --folder-art-archive')
if a.scene==23 and not a.folder_art_archive:p.error('SD folder showcase needs --folder-art-archive')
FOLDER_QUANT=[0,0,0,0,1,1,1,1,1,1,2,2,2,2,2,2,3,3,3,3,3,3,4,4,4,4,4,4,5,5,5,5]
def folder_transparent(name,mode):
 import zipfile
 base='SYSTEM/IMGS2/CUSTOM/' if mode==2 else 'SYSTEM/IMGS/CUSTOM/'
 with zipfile.ZipFile(a.folder_art_archive) as archive:bmp=archive.read(base+name+'.bmp')
 return bmp[6:10]==b'DST1'
def folder_pixels(name,mode=2):
 import zipfile
 base='SYSTEM/IMGS2/CUSTOM/' if mode==2 else 'SYSTEM/IMGS/CUSTOM/'
 width=80 if mode==2 else 120
 with zipfile.ZipFile(a.folder_art_archive) as archive:bmp=archive.read(base+name+'.bmp')
 assert bmp[:2]==b'BM' and struct.unpack_from('<iiHHI',bmp,18)==(width,-80,1,16,0),(name,mode,base+name+'.bmp')
 transparent=bmp[6:10]==b'DST1'
 offset=struct.unpack_from('<I',bmp,10)[0];pixels=struct.unpack_from('<%dH'%(width*80),bmp,offset)
 def pixel_index(pixel):
  p=pixel&0x7fff
  return 20+FOLDER_QUANT[p&31]+6*FOLDER_QUANT[(p>>5)&31]+36*FOLDER_QUANT[(p>>10)&31]
 return bytes(0 if transparent and not (pixel&0x7fff) else pixel_index(pixel) for pixel in pixels)
if a.save_during_carousel and (not 16<=a.scene<20 or a.reference):p.error('save-during-carousel needs a non-reference NOR scene')
if a.carousel_effects and (not 16<=a.scene<20 or a.reference or a.showcase):p.error('carousel-effects needs a non-reference NOR scene')
def png_transparent(slug,mode):
 from PIL import Image
 style='box' if mode==2 else 'title'
 image=Image.open(a.art_dir/(slug+'-'+style+'.png')).convert('RGBA')
 return any(px[3]<128 for px in image.getdata())
def sample_pixels(index,mode):
 from PIL import Image
 names=('tiny-digger','dino-splash','solar-knight','cyber-fox','space-marauder') if a.scene==24 else ('tiny-digger','dino-splash','solar-knight')
 name=names[index%len(names)];style='box' if mode==2 else 'title'
 image=Image.open(a.art_dir/(name+'-'+style+'.png')).convert('RGBA')
 if image.size==(240,160):image=image.resize((120,80),Image.Resampling.LANCZOS)
 assert image.size==((80,80) if mode==2 else (120,80))
 quant=lambda c:((c>>3)+2)//6
 return bytes(0 if a.scene==24 and alpha<128 else 20+quant(r)+6*quant(g)+36*quant(b) for r,g,b,alpha in image.getdata())
def nor_name(index):
 names=('Tiny Digger (USA).gba','Dino Splash (USA).gba','Solar Knight (USA).gba','Tiny Digger DX.gba','Dino Splash EX.gba')
 return '/NOR/'+(names[index] if a.art_dir else 'Game '+chr(65+index)+'.gba')
elf=a.elf.read_bytes();nm=subprocess.check_output(['arm-none-eabi-nm',str(a.elf)],text=True)
syms={r.split()[-1]:int(r.split()[0],16) for r in nm.splitlines() if len(r.split())==3}
if a.scene in (4,13) and 'nor_write_progress' not in syms:p.error('NOR scene is unavailable in this linked board image')
text='#include <stdint.h>\n'
def blob(name,data):
 global text
 path=a.out/(name+'.bin');path.write_bytes(data)
 subprocess.run(['arm-none-eabi-objcopy','-I','binary','-O','elf32-littlearm','-B','arm','--rename-section','.data=.rodata,alloc,load,readonly,data,contents',str(path),str(a.out/(name+'.o'))],check=True)
 prefix='_binary_'+re.sub(r'[^A-Za-z0-9_]', '_', str(path))
 text+='extern const uint8_t '+prefix+'_start[];\n'
 return prefix+'_start'
segments=[];off=struct.unpack_from('<I',elf,28)[0];size,count=struct.unpack_from('<HH',elf,42)
for i in range(count):
 kind,pos,vaddr,_,filesz,memsz,_,_=struct.unpack_from('<8I',elf,off+i*size)
 if kind==1 and memsz:
  source=blob('native-segment-'+str(i),elf[pos:pos+filesz]) if filesz else '0'
  segments.append((vaddr,filesz,memsz,source))
text+='static const struct {uint32_t address,filesz,memsz;const uint8_t *source;} native_segments[]={\n'
for address,filesz,memsz,source in segments:text+=f'{{0x{address:x},{filesz},{memsz},{source}}},\n'
text+='};\n'
for name in ['FatFs','sdfs','load_settings','settings_save_flush','settings_save_request','settings_save_pending','settings_save_poll','launcher_page','launcher_selected','launcher_category','f_mkdir','f_stat','sdcard_read_blocks','sdcard_write_blocks','menu_keypress','menu_render','menu_render_pending_save','menu_flip','reload_theme','smenu','spop','menu_theme','clean_list','menu_accent','browser_view','artwork_mode','art_position','list_folders','side_size','art_border_mode','art_rounded_corners','menu_boot_to','wrap_list_mode','menu_animations','start_screen_enabled','vertical_side_align','horizontal_side_align','menu_sounds','menu_boot_mode','quick_start_hotkey','last_launch_mode','menu_font','frame_count','framen','menu_topbar','font_base_addr','menu_username','progress_action','loadrom_progress']:
 text+='#define NATIVE_'+name+f' 0x{syms[name]:08x}u\n'
if a.save_during_carousel:
 for name in ['settings_busy','menu_clock_24','browser_fast_valid']:
  text+='#define NATIVE_'+name+f' 0x{syms[name]:08x}u\n'
if a.reference:
 for name in ['clock_seconds','clock_frame','menu_clock_24']:
  text+='#define NATIVE_'+name+f' 0x{syms[name]:08x}u\n'
text+='#define NATIVE_nor_write_progress '+(f'0x{syms["nor_write_progress"]:08x}u' if 'nor_write_progress' in syms else '0')+'\n'
# Struct offsets are queried from the actual ELF, never from a host ABI.
fields=[('smenu',f) for f in ['menu_tab','uiset.selector','uiset.seloff','tools.selector','info.selector']]
text+='#define TEST_CAROUSEL_EFFECTS '+str(int(a.carousel_effects))+'\n'
if a.carousel_effects:
 fields.append(('smenu','anim_state'))
 for name in ['browser_fast_valid','carousel_prev_kind','browser_motion_offset']:
  text+='#define NATIVE_'+name+' '+hex(syms[name])+'u\n'
if a.recent_title or a.scene in recent_carousel_scenes:
 fields.append(('smenu','recent.maxentries'))
if a.scene in recent_carousel_scenes:
 fields += [('smenu',f) for f in ['recent.selector','recent.seloff']]
if 16<=a.scene<20:
 assert 'nor_write_progress' in syms,'NOR scenes need a Chis ELF'
 fields += [('smenu',f) for f in ['fbrowser.maxentries','fbrowser.selector','fbrowser.seloff']]
if a.scene in (23,24):
 fields += [('smenu',f) for f in ['browser.filecount','browser.dispentries','browser.selector','browser.seloff','browser.cpath']]
fields += [('spop',f) for f in ['pop_num','submenu','selector','qpop.message','qpop.default_button','qpop.confirm_button','p.load.i.romfn','p.load.i.gcode','p.norld.e','p.update.issfw','p.update.superfw_ver']]
def debug_layout(expression):
 # ptype reads DWARF types even when optimizer location lists cannot materialize
 # an object's address. This GDB build intentionally has no Python interpreter.
 output=subprocess.check_output(['arm-none-eabi-gdb','-batch','-ex','file '+str(a.elf),'-ex','ptype /o '+expression],text=True)
 stack=[];tree=None
 for line in output.splitlines():
  offset=re.search(r'/\*\s*(\d+)\s*\|',line)
  if 'struct {' in line or 'union {' in line:
   stack.append({'offset':int(offset[1]) if offset else (stack[-1]['offset'] if stack else 0),'children':{}})
  elif '}' in line and stack:
   node=stack.pop();name=re.search(r'}\s*(\w+)',line)
   if name and stack:stack[-1]['children'][name[1]]=node
   else:tree=node
  elif offset and stack:
   name=re.search(r'([A-Za-z_]\w*)(?:\[[^]]+\])?\s*;',line)
   if name:stack[-1]['children'][name[1]]={'offset':int(offset[1]),'children':{}}
 assert tree is not None,expression
 result={}
 def visit(node,prefix):
  for name,child in node['children'].items():
   key=prefix+name;result[key]=child['offset'];visit(child,key+'.')
 visit(tree,'');return result
layouts={}
def field_offset(obj,path):
 expression=obj;remaining=path;base=0
 while True:
  if expression not in layouts:layouts[expression]=debug_layout(expression)
  table=layouts[expression]
  if remaining in table:return base+table[remaining]
  prefixes=[key for key in table if remaining.startswith(key+'.')]
  assert prefixes,(expression,remaining)
  prefix=max(prefixes,key=len);base+=table[prefix];expression+='.'+prefix;remaining=remaining[len(prefix)+1:]
for obj,f in fields:text+='#define OFFSET_'+obj+'_'+f.replace('.','_')+' '+str(field_offset(obj,f))+'\n'
# Preserve existing concise Interface field names for the persistence fixture.
for f in ['menu_tab','uiset_selector','uiset_seloff']:text+='#define OFFSET_'+f+' OFFSET_smenu_'+f+'\n'
text+='#define TEST_THEME '+str(a.theme)+'\n#define TEST_TOPBAR '+str(a.topbar)+'\n'
text+='#define TEST_PROGRESS_ACTION '+str(a.progress_action)+'\n'
text+='#define TEST_RECENT '+str(int(bool(a.recent_title)))+'\n'
text+='#define TEST_PENDING_ART_MODE '+str({'list':0,'title':1,'box':2}.get(a.pending_art,0))+'\n'
text+='#define TEST_WORKSPACE_SAVE '+str(int(a.save_during_carousel))+'\n'
text+='#define TEST_SHOWCASE '+str(int(a.showcase))+'\n'
text+='#define TEST_REFERENCE '+str(int(a.reference))+'\n#define TEST_CLOCK12 '+str(int(a.clock_format=='12'))+'\n#define TEST_SCENE '+str(a.scene)+'\n#define TEST_FONT '+str(a.font if a.font is not None else (1 if a.theme>=6 else 0))+'\n'
text+='#define TEST_ACCENT '+str(a.accent if a.accent is not None else -1)+'\n'
text+='#define TEST_VIEW '+str(a.view)+'\n'
text+='#define TEST_ARTPOS '+str(a.art_position if a.art_position is not None else -1)+'\n'
text+='#define TEST_LISTFOLDERS '+str(a.list_folders if a.list_folders is not None else -1)+'\n'
text+='#define TEST_SIDESIZE '+str(a.side_size if a.side_size is not None else -1)+'\n'
text+='#define TEST_ARTBORDER '+str(a.art_border if a.art_border is not None else -1)+'\n'
text+='#define TEST_ROUNDED '+str(a.rounded if a.rounded is not None else -1)+'\n'
text+='#define TEST_BOOTTO '+str(a.boot_to if a.boot_to is not None else -1)+'\n'
text+='#define TEST_WRAPLIST '+str(a.wrap_list if a.wrap_list is not None else -1)+'\n'
text+='#define TEST_ANIMATIONS '+str(a.animations if a.animations is not None else -1)+'\n'
text+='#define TEST_STARTSCREEN '+str(a.start_screen if a.start_screen is not None else -1)+'\n'
text+='#define TEST_VERTSIDE '+str(a.vertical_side if a.vertical_side is not None else -1)+'\n'
text+='#define TEST_HORZSIDE '+str(a.horizontal_side if a.horizontal_side is not None else -1)+'\n'
text+='#define TEST_SOUNDS '+str(a.sounds if a.sounds is not None else -1)+'\n'
text+='#define TEST_BOOTMODE '+str(a.boot_mode if a.boot_mode is not None else -1)+'\n'
text+='#define TEST_QUICKSTART '+str(a.quick_start if a.quick_start is not None else -1)+'\n'
text+='#define TEST_LASTLAUNCH '+str(a.last_launch if a.last_launch is not None else -1)+'\n'
text+='#define TEST_SD_FOLDERS '+str(int(a.sd_folders))+'\n'
text+='#define TEST_FOLDER_ART_MODE '+str(1 if a.folder_art_mode=='title' else 2)+'\n'
text+='#define TEST_UI_TAB '+('4' if 'nor_write_progress' in syms else '3')+'\n'  # MENUTAB_UILANG (VIEWOPTS inserted after it)
text+='#define TEST_NOR_CAROUSEL '+str(int(16<=a.scene<20))+'\n'
text+='#define TEST_SD_CAROUSEL '+str(int(a.scene in (23,24)))+'\n'
text+='#define TEST_RECENT_CAROUSEL '+str(int(a.scene in recent_carousel_scenes))+'\n'
if a.scene in (23,24):text+='#define TEST_SD_COUNT '+str(1 if a.scene==23 else 5)+'\nstatic const char native_sd_path[]='+json.dumps('/' if a.scene==23 else '/RETRO GAMES/')+';\n'
def debug_size(expression):
 output=subprocess.check_output(['arm-none-eabi-gdb','-batch','-ex','file '+str(a.elf),'-ex','p sizeof('+expression+')'],text=True)
 return int(re.search(r'= (\d+)',output)[1])
if 16<=a.scene<20 or a.scene in (23,24) or a.scene in recent_carousel_scenes:
 text+='#define NATIVE_carousel_meta '+hex(syms['carousel_meta'])+'u\n'
 text+='#define NATIVE_carousel_wrap '+hex(syms['carousel_wrap'])+'u\n'
 count=1 if a.scene==23 else 5 if 16<=a.scene<20 or a.scene==24 else 3
 mode=2 if a.scene>=18 and a.scene<20 or a.scene in (23,24,30,31) else 1
 if a.scene==24 and a.sd_folders:mode=1 if a.folder_art_mode=='title' else 2
 width=80 if mode==2 else 120
 meta_size=debug_size('carousel_meta[0]');cache=bytearray(meta_size*count)
 for i in range(count):
  base=i*meta_size
  if a.scene==23:
   name='/RETRO GAMES';art='R'
  elif a.scene==24:
   short=(SYSTEM_FOLDERS if a.sd_folders else SD_GAMES)[i];name='/RETRO GAMES/'+short;art=short if a.sd_folders else ''
  elif 16<=a.scene<20:
   name=nor_name(i);art=''
  else:
   name=f'/Games/{RECENT_GAMES[i]}';art=''
  transparent=int(a.scene==23 or (a.scene==24 and a.sd_folders and folder_transparent(art,mode)) or (a.scene==24 and not a.sd_folders and a.art_dir and png_transparent(('tiny-digger','dino-splash','solar-knight','cyber-fox','space-marauder')[i],mode)))
  for field,value,fmt in [('cached',1,'B'),('valid',1,'B'),('index',i,'H'),('mode',mode,'I'),('info.width',width,'H'),('info.height',80,'H'),('info.transparent',int(a.carousel_effects or transparent),'B')]:
   struct.pack_into('<'+fmt,cache,base+field_offset('carousel_meta[0]',field),value)
  encoded=name.encode()+b'\0';off=base+field_offset('carousel_meta[0]','rom');cache[off:off+len(encoded)]=encoded
 text+='static const uint16_t native_cache_seed[]={'+','.join(hex(x[0]) for x in struct.iter_unpack('<H',cache))+'};\n'
text+='#define TEST_START_ART '+str(0 if not a.recent_art else 2 if a.recent_art=='box' else 1)+'\n'
fixture_art=a.recent_art or (a.scene==27 and a.pending_art in ('title','box'))
fixture_art_mode=({'title':1,'box':2}.get(a.recent_art,0) if a.recent_art else
                  {'title':1,'box':2}.get(a.pending_art,0))
if a.recent_title:
 text+='static const char native_recent_path[]='+json.dumps('/Games/'+a.recent_title)+';\n'
if fixture_art:
 for name in ['artwork_cached','artwork_valid','artwork_cached_mode','artwork_rom','preview_info']:
  text+='#define NATIVE_'+name+' '+hex(syms[name])+'u\n'
(a.out/'native-settings-image.h').write_text(text)
objects=[str(x) for x in a.out.glob('native-segment-*.o')]
subprocess.run(['arm-none-eabi-gcc','-Os','-fno-ipa-ra','-fno-builtin','-Wall','-Wextra','-Werror','-mthumb','-mcpu=arm7tdmi','-I',str(a.out),'-I',str(root/'src'),'-specs=gba.specs',str(root/'tests/native-settings-preview.c'),*objects,'-o',str(a.out/'native-settings.elf')],check=True)
subprocess.run(['arm-none-eabi-objcopy','-O','binary',str(a.out/'native-settings.elf'),str(a.out/'native-settings.gba')],check=True)
rom=bytearray((a.out/'native-settings.gba').read_bytes());assert len(rom)<0xe80000
rom+=b'\xff'*(0xe80000-len(rom))
def insert_record(position,data):
 assert position+len(data)<=len(rom) and rom[position:position+len(data)]==b'\xff'*len(data),'Fixture record overlaps live ROM'
 rom[position:position+len(data)]=data

if a.recent_title:
 recent=('/Games/'+a.recent_title).encode('utf-8')+b'\0'
 max_name=int(re.search(r'^#define MAX_FN_LEN\s+(\d+)',(root/'src/config.h').read_text(),re.M)[1])
 assert len(recent)<=max_name,'Synthetic recent path exceeds bounded record'
 position=field_offset('sdr_state[0]','rentries')
 path_offset=field_offset('sdr_state[0].rentries[0]','fpath')
 record=struct.pack('<HH',0,7)+bytes(path_offset-4)+recent
 insert_record(position,record)
if a.scene in recent_carousel_scenes:
 position=field_offset('sdr_state[0]','rentries')
 entry_size=debug_size('sdr_state[0].rentries[0]')
 flags_offset=field_offset('sdr_state[0].rentries[0]','flags')
 name_offset=field_offset('sdr_state[0].rentries[0]','fname_offset')
 path_offset=field_offset('sdr_state[0].rentries[0]','fpath')
 for i in range(3):
  record=bytearray(entry_size)
  name=f'/Games/{RECENT_GAMES[i]}'
  encoded=name.encode()+b'\0'
  struct.pack_into('<H',record,flags_offset,0)
  struct.pack_into('<H',record,name_offset,len('/Games/'))
  record[path_offset:path_offset+len(encoded)]=encoded
  insert_record(position+i*entry_size,record)
if a.scene in (23,24):
 names=('RETRO GAMES',) if a.scene==23 else (SYSTEM_FOLDERS if a.sd_folders else SD_GAMES)
 entries=field_offset('sdr_state[0]','fentries');entry_size=debug_size('sdr_state[0].fentries[0]')
 for i,name in enumerate(names):
  record=bytearray(entry_size)
  for field,value,fmt in [('filesize',0 if a.scene==23 or a.sd_folders else 32768,'I'),('isdir',int(a.scene==23 or a.sd_folders),'H'),('attr',0x10 if a.scene==23 or a.sd_folders else 0,'H')]:
   struct.pack_into('<'+fmt,record,field_offset('sdr_state[0].fentries[0]',field),value)
  off=field_offset('sdr_state[0].fentries[0]','fname');encoded=name.encode()+b'\0';record[off:off+len(encoded)]=encoded
  insert_record(entries+i*entry_size,record)
 filter_base=field_offset('sdr_state[0]','filefilter')
 insert_record(filter_base,struct.pack('<'+str(len(names))+'I',*(0x08000000+entries+i*entry_size for i in range(len(names)))))
if 16<=a.scene<20:
 position=field_offset('sdr_state[0]','nordata')
 games=field_offset('sdr_state[0]','nordata.games')-position
 game_size=debug_size('sdr_state[0].nordata.games[0]');record=bytearray(games+game_size*5)
 struct.pack_into('<I',record,field_offset('sdr_state[0]','nordata.gamecnt')-position,5)
 for i in range(5):
  base=games+i*game_size;name=nor_name(i).encode()+b'\0'
  for field,value,fmt in [('gamecode',0x45525042,'I'),('numblks',1,'B'),('bnoffset',5,'B')]:
   struct.pack_into('<'+fmt,record,base+field_offset('sdr_state[0].nordata.games[0]',field),value)
  off=base+field_offset('sdr_state[0].nordata.games[0]','game_name');record[off:off+len(name)]=name
 insert_record(position,record)
 position=field_offset('sdr_state[0]','carousel_art');image_size=debug_size('sdr_state[0].carousel_art[0]')
 width=80 if a.scene>=18 else 120
 for i in range(5):
  pixels=bytearray([70+i*20])*(width*80)
  if a.art_dir:pixels=sample_pixels(i,2 if a.scene>=18 else 1)
  elif a.showcase:
   rgb=lambda r,g,b:20+r+6*g+36*b
   for y in range(80):
    for x in range(width):
     c=rgb(1,3,5)
     if (x-width*3//4)**2+(y-18)**2<64:c=rgb(5,5,2)
     if y>48-abs(x-width//3)*2//3:c=rgb(1,2+i%2,3)
     if y>60-abs(x-width*4//5)//3:c=rgb(1,3,1)
     if y>=68:c=rgb(0,1,2)
     if 71<=y<76 and 12<=x<width-12:c=rgb(2+i%3,3,4-i%3)
     if x==0 or x==width-1 or y==0 or y==79:c=rgb(0,1,2)
     pixels[y*width+x]=c
  if a.carousel_effects:
   for y in range(80):
    for x in range(width):
     if (x+2*y+i)%17<4:pixels[y*width+x]=0
  insert_record(position+i*image_size,pixels+bytes(image_size-width*80))
if a.scene in (23,24):
 position=field_offset('sdr_state[0]','carousel_art');image_size=debug_size('sdr_state[0].carousel_art[0]')
 for i in range(1 if a.scene==23 else 5):
  pixels=folder_pixels('R',2) if a.scene==23 else (folder_pixels((SYSTEM_FOLDERS if a.sd_folders else SD_GAMES)[i],mode) if a.scene==24 and a.sd_folders else sample_pixels(i,2))
  insert_record(position+i*image_size,bytes(pixels)+bytes(image_size-len(pixels)))
if a.scene in recent_carousel_scenes:
 position=field_offset('sdr_state[0]','carousel_art');image_size=debug_size('sdr_state[0].carousel_art[0]')
 width=80 if a.scene in (30,31) else 120
 mode=2 if a.scene in (30,31) else 1
 for i in range(3):
  pixels=sample_pixels(i,mode) if a.art_dir else bytes([70+i*20])*(width*80)
  insert_record(position+i*image_size,bytes(pixels)+bytes(image_size-width*80))
if fixture_art:
 insert_record(field_offset('sdr_state[0]','artwork_pixels'),sample_pixels(0,fixture_art_mode) if a.art_dir else bytes([70])*(80 if fixture_art_mode==2 else 120)*80)
font=(root/('res/fonts-ext-dssmm.pack' if 'nor_write_progress' in syms else 'res/fonts-dssmm.pack')).read_bytes();rom+=font
# Standard GBA header complement; commercial BIOS is not needed for the harness.
rom[0xb2]=0x96;rom[0xbd]=(-sum(rom[0xa0:0xbd])-0x19)&255
(a.out/'native-settings.gba').write_bytes(rom)
(a.out/'fixture.json').write_text(json.dumps({'save_during_carousel':a.save_during_carousel,'external_sample_art':bool(a.art_dir),'showcase':a.showcase,'nor_carousel_fixture':16<=a.scene<20,'sd_carousel_fixture':a.scene in (23,24),'recent_carousel_fixture':a.scene in recent_carousel_scenes,'folder_letter_art':a.scene==23,'sd_entries':'ROM-backed synthetic directory records and decoded artwork cache' if a.scene in (23,24) else None,'progress_action':a.progress_action,'recent_title':a.recent_title,'recent_art':a.recent_art,'scene':a.scene,'font':a.font,'reference':a.reference,'clock_format':a.clock_format,'native_elf_sha256':hashlib.sha256(elf).hexdigest(),'native_elf':str(a.elf),'nor_supported':'nor_write_progress' in syms,'virtual_sd':'64KiB sparse FAT12; low32KiB persists in SRAM','firmware_functions':'actual linked menu/settings/FatFs; only physical SD entrypoints replaced','bios':'not used','limits':('Synthetic recent records and artwork caches; not SD enumeration, card protocol or physical powercycle qualification' if a.scene in recent_carousel_scenes else 'SD showcase entries are synthetic renderer data; not SD enumeration, card protocol or physical powercycle qualification' if a.scene in (23,24) else 'not SuperCard protocol or physical powercycle qualification')},indent=2)+'\n')
print(a.out/'native-settings.gba')
