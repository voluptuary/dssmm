#!/usr/bin/env python3
"""Build the live menu-flow fixture: real kernel main() under mGBA with a
virtual SD card (tests/native-menu-live.c). Artwork pixels and the synthetic
/SYSTEM/SETTINGS.TXT are generated into build-preview/live-artwork.h, the
same way build-native-menu-preview.py stages its preview art."""
from pathlib import Path
import argparse, os, subprocess, struct, json, hashlib, shutil, re
root = Path(__file__).resolve().parents[1]
FOLDERS = ('Game Boy', 'NES', 'PC Engine', 'Game Gear', 'Videos', 'Music')
MOVIES = ('Pulp Fiction', 'Blade Runner')
p = argparse.ArgumentParser()
p.add_argument('--art-dir', type=Path, default=root.parent / 'docs/media/game-art')
p.add_argument('--folder-art-archive', type=Path, default=root.parent / '.release-assets/folder-art.zip')
p.add_argument('--movie-art-dir', type=Path, default=root.parent / 'docs/media/movie-art/IMGS')
p.add_argument('--video-folder-art', type=Path, default=root.parent / 'docs/media/default-art/video-folder-title.png')
a = p.parse_args()
DEFAULT_GAMES = [{"name": "Tiny Digger (USA).gba", "slug": "tiny-digger"}, {"name": "Dino Splash (USA).gba", "slug": "dino-splash"}, {"name": "Solar Knight (USA).gba", "slug": "solar-knight"}, {"name": "Cyber Fox (USA).nes", "slug": "cyber-fox"}, {"name": "Space Marauder (USA).gbc", "slug": "space-marauder"}]
preview = root / 'build-preview'
preview.mkdir(exist_ok=True)


def encode_png(path, size):
    from PIL import Image
    image = Image.open(path).convert('RGBA')
    if image.size == (240, 160):
        image = image.resize(size, Image.Resampling.LANCZOS)
    assert image.size == size, (path, image.size)
    return ','.join(str(0x8000 if alpha < 128 else (r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10)) for r, g, b, alpha in image.getdata())


def encode_bmp_pixels(bmp):
    assert bmp[:2] == b'BM'
    assert struct.unpack_from('<iiHHI', bmp, 18) == (120, -80, 1, 16, 0), struct.unpack_from('<iiHHI', bmp, 18)
    offset = struct.unpack_from('<I', bmp, 10)[0]
    pixels = struct.unpack_from('<' + str(120 * 80) + 'H', bmp, offset)
    if bmp[6:10] == b'DST1':
        pixels = tuple(0x8000 if pixel == 0 else pixel for pixel in pixels)
    return ','.join(str(pixel) for pixel in pixels)


art = ''
values = []
for game in DEFAULT_GAMES:
    values.append(encode_png(a.art_dir / (game['slug'] + '-title.png'), (120, 80)))
art += 'static const u16 preview_artwork_pixels[5][9600]={' + ','.join('{' + v + '}' for v in values) + '};\n'
values = []
for movie in MOVIES:
    values.append(encode_png(a.movie_art_dir / (movie + '.bmp'), (120, 80)))
art += 'static const u16 preview_movie_pixels[2][9600]={' + ','.join('{' + v + '}' for v in values) + '};\n'
values = []
import zipfile
with zipfile.ZipFile(a.folder_art_archive) as archive:
    for folder_name in FOLDERS:
        if folder_name == 'Videos' and a.video_folder_art.exists():
            values.append(encode_png(a.video_folder_art, (120, 80)))
            continue
        try:
            bmp = archive.read('SYSTEM/IMGS/CUSTOM/' + folder_name + '.bmp')
        except KeyError:
            bmp = archive.read('SYSTEM/IMGS/CUSTOM/' + folder_name[0].upper() + '.bmp')
        values.append(encode_bmp_pixels(bmp))
art += 'static const u16 preview_folder_pixels[6][9600]={' + ','.join('{' + v + '}' for v in values) + '};\n'
settings_text = 'Language = English (US)\nView mode = Horizontal\nWrap list = On\n'
escaped = settings_text.replace('\\', '\\\\').replace('"', '\\"').replace('\n', '\\n')
art += f'static const char live_settings_text[]="{escaped}";\n'
(preview / 'live-artwork.h').write_text(art)

# The kernel keeps its file-record list in a PSRAM tail window (0x08FF0000).
# mGBA maps that window to ROM, so enumeration writes vanish and browsing
# files shows empty names. For this fixture only, generate a patched kernel
# copy backed by an EWRAM buffer declared in the fixture (the fixture's
# virtual directories hold at most 6 files, so a 1 KiB records area plus
# the dirent index right behind it is ample) with byte-copy loops in place
# of DMA for record staging/sorting. All menu logic, drawing and
# navigation code is unchanged.
kernel_src = (root / 'source/ezkernelnew.c').read_text()
old_addr = '#define LAUNCHER_FILE_LIST_PSRAM_ADDRESS 0x08FF0000'
assert kernel_src.count(old_addr) == 1
kernel_src = kernel_src.replace(old_addr, '#define LAUNCHER_FILE_LIST_PSRAM_ADDRESS ((u32)live_file_list_ram)')
old_dirent = '(LAUNCHER_FILE_LIST_PSRAM_ADDRESS + (sizeof(FM_FILE_FS) * MAX_files))'
assert kernel_src.count(old_dirent) == 1
kernel_src = kernel_src.replace(old_dirent, '(LAUNCHER_FILE_LIST_PSRAM_ADDRESS + 0xF000)')
def byte_copy(dst, src):
    return ('{const u8 *live_s=(const u8*)' + src + ';u8 *live_d=(u8*)' + dst +
            ';u32 live_n=sizeof(FM_FILE_FS);while(live_n--)*live_d++=*live_s++;}')


for old, new in [
    ('dmaCopy(&pFilename_temp, &pFilename_buffer[index], sizeof(FM_FILE_FS));', byte_copy('&pFilename_buffer[index]', '&pFilename_temp')),
    ('dmaCopy(&pFilename_buffer[i], &pFilename_temp, sizeof(FM_FILE_FS));', byte_copy('&pFilename_temp', '&pFilename_buffer[i]')),
    ('dmaCopy(&pFilename_buffer[j - gap], &pFilename_sort_probe, sizeof(FM_FILE_FS));', byte_copy('&pFilename_sort_probe', '&pFilename_buffer[j - gap]')),
    ('dmaCopy(&pFilename_sort_probe, &pFilename_buffer[j], sizeof(FM_FILE_FS));', byte_copy('&pFilename_buffer[j]', '&pFilename_sort_probe')),
    ('dmaCopy(&pFilename_temp, &pFilename_buffer[j], sizeof(FM_FILE_FS));', byte_copy('&pFilename_buffer[j]', '&pFilename_temp')),
    ('dmaCopy(&pFilename_buffer[index], &pFilename_temp, sizeof(pFilename_temp));', byte_copy('&pFilename_temp', '&pFilename_buffer[index]')),
]:
    assert kernel_src.count(old) == 1, old
    kernel_src = kernel_src.replace(old, new)
# Any further record staging/sorting DMA site would silently lose records
# against the read-only ROM window; fail the fixture build instead.
assert 'dmaCopy(&pFilename' not in kernel_src, 'unpatched pFilename dmaCopy site in kernel copy'
kernel_src = re.sub(r'#include "([^"]+)"', lambda m: '#include "' + str((root / 'source' / m[1]).resolve()) + '"' if (root / 'source' / m[1]).is_file() else m[0], kernel_src)
(preview / 'live-kernel.c').write_text(kernel_src)

files = [p.name for directory in ('source', 'source/ff15') for p in (root / directory).glob('*.c') if p.name != 'ezkernelnew.c']
files.append('native-menu-live.c')
(root / 'build').mkdir(exist_ok=True)
obj = root / 'build-preview/native-menu-live.o'
if obj.exists():
    obj.unlink()
subprocess.run(['make', '-j2', 'BUILD=build-preview', 'TARGET=native-live', 'KERNEL_SIZE_LIMIT=33554432', 'SOURCES=source source/ff15 tests', 'CFILES=' + ' '.join(files)], cwd=root, check=True)
for suffix in ('elf', 'gba'):
    shutil.copy2(root / ('native-live.' + suffix), root / ('build/native-live.' + suffix))
rom = root / 'build/native-live.gba'
data = rom.read_bytes()
assert len(data) < 0xff0000
(root / 'build/native-live.json').write_text(json.dumps({
    'fixture': 'real kernel main() (Launcher_StartWindow/SettingsWindow/SD_list_MENU) with virtual SD behind FatFs seams',
    'games': [g['name'] for g in DEFAULT_GAMES],
    'movies': list(MOVIES),
    'folders': list(FOLDERS),
    'settings_text': settings_text,
    'source_commit': subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=root, text=True).strip(),
    'source_dirty': bool(subprocess.check_output(['git', 'status', '--porcelain', '--', '.'], cwd=root, text=True).strip()),
    'renderer': 'actual project kernel translation unit; virtual filesystem, deterministic clock',
    'limits': 'visual live-flow capture only; no flash/save/SD protocol qualification',
    'sha256': hashlib.sha256(data).hexdigest()}, indent=2) + '\n')
print(rom)
