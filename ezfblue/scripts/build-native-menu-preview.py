#!/usr/bin/env python3
"""Compile the real kernel translation unit with a visual-only entry point."""
from pathlib import Path
import argparse,os,subprocess,struct,json,hashlib
root=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--scene',type=int,default=0,choices=range(11));p.add_argument('--art-dir',type=Path);p.add_argument('--art-style',choices=('title','box'),default='title');p.add_argument('--folder-art-archive',type=Path);a=p.parse_args()
preview=root/'build-preview';preview.mkdir(exist_ok=True)
art='#define PREVIEW_EXTERNAL_ART '+str(int(bool(a.art_dir)))+'\n'
art+='#define PREVIEW_ART_STYLE '+('LAUNCHER_THUMB_STYLE_BOX' if a.art_style=='box' else 'LAUNCHER_THUMB_STYLE_TITLE')+'\n'
art+='#define PREVIEW_FOLDER_ART '+str(int(bool(a.folder_art_archive)))+'\n'
art+='#define PREVIEW_DARK '+str(int(os.environ.get('DSSMM_PREVIEW_DARK') == '1'))+'\n'
art+='#define PREVIEW_FOLDER_IN_ROM 1\n'
art+='#define PREVIEW_FOLDER_ROM_ADDR 0x08ff0258u\n'
art+='#define PREVIEW_FOLDER_PIXEL_COUNT '+str((80 if a.art_style=='box' else 120)*80)+'\n'
art+='#define PREVIEW_EXTRA_ART_ROM_ADDR '+hex(0x08ff0258+(0 if not a.folder_art_archive else (80 if a.art_style=='box' else 120)*80*2))+'u\n'
art+='#define PREVIEW_EXTRA_ART_PIXEL_COUNT '+str((80 if a.art_style=='box' else 120)*80)+'\n'
if a.art_dir:
 from PIL import Image
 values=[]
 for name in ('cyber-fox','space-marauder'):
  image=Image.open(a.art_dir/(name+'-'+a.art_style+'.png')).convert('RGBA')
  if image.size==(240,160): image=image.resize((120,80),Image.Resampling.LANCZOS)
  assert image.size==((80,80) if a.art_style=='box' else (120,80))
  values.append(','.join(str(0x8000 if alpha<128 else (r>>3)|((g>>3)<<5)|((b>>3)<<10))for r,g,b,alpha in image.getdata()))
 art+='static const u16 preview_artwork_pixels[2]['+str(len(image.getdata()))+']={'+','.join('{'+v+'}'for v in values)+'};\n'
(preview/'preview-artwork.h').write_text(art)
kernel=root/'targets/blue'
files=[p.name for directory in ('source','source/ff15') for p in (kernel/directory).glob('*.c') if p.name!='ezbluekernel.c']
files.append('native-menu-preview.c')
(root/'build').mkdir(exist_ok=True)
obj=kernel/'build-preview/native-menu-preview.o'
if obj.exists():obj.unlink()
subprocess.run(['make','-j2','BUILD=build-preview','TARGET=native-preview','SOURCES=source source/ff15 ../../tests','CFILES='+' '.join(files),'PREVIEW_SCENE='+str(a.scene)],cwd=kernel,check=True)
import shutil
for suffix in ('elf','gba'):
 shutil.copy2(kernel/('native-preview.'+suffix),root/'build'/('native-preview.'+suffix))
rom=root/'build/native-preview.gba'
data=bytearray(rom.read_bytes());assert len(data)<0xff0000
data+=b'\xff'*(0xff0000-len(data))
names=('Tiny Digger (USA).gba','Dino Splash (USA).gba','Solar Knight (USA).gba','Cyber Fox (USA).nes','Space Marauder (USA).gbc') if a.art_dir else ('First game (USA).gba','Native menu test ROM (USA).gba','Third game (USA).gba','Fourth game (USA).nes','Fifth game (USA).gbc')
for name in names:
 data+=struct.pack('<100sI13sB2x',name.encode(),32768,b'FAKE.GBA',0)
if a.scene==9:
 folder=struct.pack('<100s13sB',b'RETRO GAMES',b'RETRO GAMES',0)
 assert data[0xfe0000:0xfe0000+len(folder)]==b'\xff'*len(folder)
 data[0xfe0000:0xfe0000+len(folder)]=folder
if a.folder_art_archive:
 import zipfile
 member=('SYSTEM/IMGS2/CUSTOM/R.bmp' if a.art_style=='box' else 'SYSTEM/IMGS/CUSTOM/R.bmp')
 with zipfile.ZipFile(a.folder_art_archive) as archive:bmp=archive.read(member)
 width=80 if a.art_style=='box' else 120
 assert bmp[:2]==b'BM' and bmp[6:10]==b'DST1'
 assert struct.unpack_from('<iiHHI',bmp,18)==(width,-80,1,16,0)
 offset=struct.unpack_from('<I',bmp,10)[0]
 pixels=struct.unpack_from('<'+str(width*80)+'H',bmp,offset)
 assert len(data)==0xff0258
 data+=struct.pack('<'+str(len(pixels))+'H',*(0x8000 if pixel==0 else pixel for pixel in pixels))
if a.art_dir:
 from PIL import Image
 width=80 if a.art_style=='box' else 120
 for name in ('tiny-digger','dino-splash','solar-knight'):
  image=Image.open(a.art_dir/(name+'-'+a.art_style+'.png')).convert('RGBA')
  if image.size==(240,160): image=image.resize((120,80),Image.Resampling.LANCZOS)
  assert image.size==(width,80)
  pixels=(0x8000 if alpha<128 else (r>>3)|((g>>3)<<5)|((b>>3)<<10) for r,g,b,alpha in image.getdata())
  data+=struct.pack('<'+str(width*80)+'H',*pixels)
rom.write_bytes(data)
(root/'build/native-preview.json').write_text(json.dumps({'art_style':a.art_style,'external_sample_art':bool(a.art_dir),'extra_art_in_rom':bool(a.art_dir),'folder_letter_art':bool(a.folder_art_archive),'scene':a.scene,'source_commit':subprocess.check_output(['git','rev-parse','HEAD'],cwd=root,text=True).strip(),'source_dirty':bool(subprocess.check_output(['git','status','--porcelain','--','.'],cwd=root,text=True).strip()),'renderer':'actual project kernel translation unit; deterministic clock and filesystem seams','fixture':'ROM-backed read-only PSRAM directory, synthetic decoded artwork cache and folder navigation','limits':'visual tests only; folder navigation is simulated in fixture, no flash/save/SD protocol qualification','sha256':hashlib.sha256(data).hexdigest()},indent=2)+'\n')
print(rom)
