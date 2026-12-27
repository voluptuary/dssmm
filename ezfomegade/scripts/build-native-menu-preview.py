#!/usr/bin/env python3
"""Compile the real kernel translation unit with a visual-only entry point."""
from pathlib import Path
import argparse,os,subprocess,struct,json,hashlib
root=Path(__file__).resolve().parents[1]
FOLDERS=('Game Boy','NES','PC Engine','Game Gear','Videos','Music')
p=argparse.ArgumentParser();p.add_argument('--scene',type=int,default=0,choices=range(14));p.add_argument('--art-dir',type=Path);p.add_argument('--art-style',choices=('title','box'),default='title');p.add_argument('--folder-art-archive',type=Path);p.add_argument('--games-file',type=Path,help='JSON list of five {"name","slug"} entries staged with --art-dir (showcase sets)');p.add_argument('--theme',type=int,default=0);p.add_argument('--dark',action='store_true');p.add_argument('--language',choices=('uk','us'),default='uk');p.add_argument('--art-position',choices=('bottom','center','top'),default='bottom');a=p.parse_args()
DEFAULT_GAMES=[{"name":"Tiny Digger (USA).gba","slug":"tiny-digger"},{"name":"Dino Splash (USA).gba","slug":"dino-splash"},{"name":"Solar Knight (USA).gba","slug":"solar-knight"},{"name":"Cyber Fox (USA).nes","slug":"cyber-fox"},{"name":"Space Marauder (USA).gbc","slug":"space-marauder"}]
games=json.loads(a.games_file.read_text()) if a.games_file else DEFAULT_GAMES
assert len(games)==5 and all(set(g)=={"name","slug"} for g in games),games
preview=root/'build-preview';preview.mkdir(exist_ok=True)
art='#define PREVIEW_EXTERNAL_ART '+str(int(bool(a.art_dir)))+'\n'
if a.language=='us': art+='#define PREVIEW_LANGUAGE_INDEX 1\n'
if not a.games_file: art+='#define PREVIEW_GAMES_ARE_DEFAULT 1\n'
art+='#define PREVIEW_ART_STYLE '+('LAUNCHER_THUMB_STYLE_BOX' if a.art_style=='box' else 'LAUNCHER_THUMB_STYLE_TITLE')+'\n'
art+='#define PREVIEW_FOLDER_ART '+str(int(bool(a.folder_art_archive)))+'\n'
art+='#define PREVIEW_FOLDER_IN_ROM 0\n'
art+='#define PREVIEW_FOLDER_ROM_ADDR 0x08ff0258u\n'
art+='#define PREVIEW_FOLDER_PIXEL_COUNT '+str((80 if a.art_style=='box' else 120)*80)+'\n'
art+='#define PREVIEW_FOLDER_COUNT '+str(len(FOLDERS))+'\n'
art+='#define PREVIEW_ART_POSITION '+str({'center':0,'top':1,'bottom':2}[a.art_position])+'\n'
c_names=tuple(g['name'] for g in games) if a.art_dir else ('First game (USA).gba','Native menu test ROM (USA).gba','Third game (USA).gba','Fourth game (USA).nes','Fifth game (USA).gbc')
art+='static const char *const preview_dir_names[]={'+','.join(json.dumps(n) for n in c_names)+'};\n'
art+='#define PREVIEW_GAME_COUNT '+str(len(c_names))+'\n'
art+=f"#define PREVIEW_START_PATH \"/{c_names[0]}\"\n"
if a.art_dir:
 from PIL import Image
 values=[]
 for name in (g['slug'] for g in games):
  image=Image.open(a.art_dir/(name+'-'+a.art_style+'.png')).convert('RGBA')
  if image.size==(240,160): image=image.resize((120,80),Image.Resampling.LANCZOS)
  assert image.size==((80,80) if a.art_style=='box' else (120,80))
  values.append(','.join(str(0x8000 if alpha<128 else (r>>3)|((g>>3)<<5)|((b>>3)<<10))for r,g,b,alpha in image.getdata()))
 art+='static const u16 preview_artwork_pixels[5]['+str(len(image.getdata()))+']={'+','.join('{'+v+'}'for v in values)+'};\n'
(preview/'preview-artwork.h').write_text(art)
files=[p.name for directory in ('source','source/ff15') for p in (root/directory).glob('*.c') if p.name!='ezkernelnew.c']
files.append('native-menu-preview.c')
(root/'build').mkdir(exist_ok=True)
obj=root/'build-preview/native-menu-preview.o'
if obj.exists():obj.unlink()
subprocess.run(['make','-j2','BUILD=build-preview','TARGET=native-preview','SOURCES=source source/ff15 tests','CFILES='+' '.join(files),'PREVIEW_SCENE='+str(a.scene),'PREVIEW_THEME_INDEX='+str(a.theme),'PREVIEW_DARK='+str(int(a.dark)),'PREVIEW_NOR_MOCK=1','PREVIEW_LAUNCH_FLAGS=-Wl,--wrap=Save_NOR_info_with_art_path'],cwd=root,check=True)
import shutil
for suffix in ('elf','gba'):
 shutil.copy2(root/('native-preview.'+suffix),root/'build'/('native-preview.'+suffix))
rom=root/'build/native-preview.gba'
data=bytearray(rom.read_bytes());assert len(data)<0xff0000
data+=b'\xff'*(0xff0000-len(data))
names=c_names
for name in names:
 data+=struct.pack('<100sI13sB2x',name.encode(),32768,b'FAKE.GBA',0)
if a.folder_art_archive:
 import zipfile
 width=80 if a.art_style=='box' else 120
 folder_prefix='SYSTEM/IMGS2/CUSTOM/' if a.art_style=='box' else 'SYSTEM/IMGS/CUSTOM/'
 assert len(data)==0xff0258
 with zipfile.ZipFile(a.folder_art_archive) as archive:
  for folder_name in FOLDERS:
   try:
    bmp=archive.read(folder_prefix+folder_name+'.bmp')
   except KeyError: # folders without dedicated art use their first-letter art
    bmp=archive.read(folder_prefix+folder_name[0].upper()+'.bmp')
   assert bmp[:2]==b'BM',folder_name
   assert struct.unpack_from('<iiHHI',bmp,18)==(width,-80,1,16,0),folder_name
   offset=struct.unpack_from('<I',bmp,10)[0]
   pixels=struct.unpack_from('<'+str(width*80)+'H',bmp,offset)
   if bmp[6:10]==b'DST1': # letter art: file zeroes become transparent markers
    pixels=tuple(0x8000 if pixel==0 else pixel for pixel in pixels)
   data+=struct.pack('<'+str(len(pixels))+'H',*pixels)
rom.write_bytes(data)
(root/'build/native-preview.json').write_text(json.dumps({'art_style':a.art_style,'external_sample_art':bool(a.art_dir),'games':[g['name'] for g in games] if a.art_dir else [],'folder_letter_art':bool(a.folder_art_archive),'scene':a.scene,'source_commit':subprocess.check_output(['git','rev-parse','HEAD'],cwd=root,text=True).strip(),'source_dirty':bool(subprocess.check_output(['git','status','--porcelain','--','.'],cwd=root,text=True).strip()),'renderer':'actual project kernel translation unit; deterministic clock and filesystem seams','fixture':'ROM-backed read-only PSRAM directory, synthetic decoded artwork cache and folder navigation','limits':'visual tests only; folder navigation is simulated in fixture, no flash/save/SD protocol qualification','sha256':hashlib.sha256(data).hexdigest()},indent=2)+'\n')
print(rom)
