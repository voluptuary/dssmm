#!/usr/bin/env python3
"""Focused regression: incoming carousel slot must keep transparent-padding header.

The upcoming game is loaded into a scratch slot and later copied into a real
cache slot. Only pixels used to be copied, dropping the BMP header that marks
transparent padding (DST1 + 0x8000 sentinel), so transparency was lost.
"""
from pathlib import Path
import os, re, subprocess, tempfile
root = Path(__file__).resolve().parents[1]
motion = (root / 'source/carousel_motion.h').read_text()
name = 'Launcher_MotionLoadIncoming'
match = re.search(r'^static void \b' + name + r'\([^;]*?\n\{', motion, re.M)
assert match, name
body = motion[match.start():motion.index('\n}', match.start()) + 2]

harness = r'''#include <stdio.h>
#include <string.h>
#include <stdint.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32;
#define LAUNCHER_THUMB_BMP_HEADER 0x36
typedef struct { u32 valid, absolute_index, has_thumbnail, custom_thumbnail; u8 *thumb_data; } LauncherThumbCache;
typedef struct { LauncherThumbCache incoming; } LauncherMotionWork;
static LauncherMotionWork work;
#define LAUNCHER_MOTION_WORK (&work)
static u32 launcher_motion_incoming_ready;
static u32 Launcher_ThumbnailSourceWidth(void){return 4;}
static u32 Launcher_ThumbnailSourceHeight(void){return 4;}
static void dmaCopy(const void *s, void *d, u32 n){ memcpy(d,s,n); }
static u32 Launcher_LoadThumbCacheForIndex(LauncherThumbCache *c, u32 i){ (void)c;(void)i; return 0; }
''' + body + r'''
int main(void){
    u8 inc_buf[0x36 + 32]; u8 cache_buf[0x36 + 32];
    memset(inc_buf,0,sizeof inc_buf); memset(cache_buf,0,sizeof cache_buf);
    for(int i=0;i<0x36;i++){ inc_buf[i]=(u8)(0xA0+i); }
    inc_buf[6]='D'; inc_buf[7]='S'; inc_buf[8]='T'; inc_buf[9]='1';
    u16 *inc_px=(u16*)(inc_buf+0x36); u16 *cache_px=(u16*)(cache_buf+0x36);
    for(int i=0;i<16;i++){ inc_px[i]=(u16)(i==3 ? 0x8000 : (i+1)); }
    LauncherThumbCache inc={1,5,1,1,inc_buf+0x36};
    work.incoming=inc;
    LauncherThumbCache slot={0,0,0,0,cache_buf+0x36};
    launcher_motion_incoming_ready=1;
    Launcher_MotionLoadIncoming(&slot,5);
    if(!slot.has_thumbnail){ puts("has_thumbnail lost"); return 1; }
    if(memcmp(cache_buf, inc_buf, 0x36)!=0){ puts("header NOT propagated"); return 2; }
    if(memcmp(cache_px, inc_px, 32)!=0){ puts("pixels NOT propagated"); return 3; }
    if(cache_px[3]!=0x8000){ puts("transparent sentinel lost"); return 4; }
    if(cache_buf[6]!='D'||cache_buf[7]!='S'||cache_buf[8]!='T'||cache_buf[9]!='1'){ puts("DST1 marker missing"); return 5; }
    puts("carousel incoming header propagation passed");
    return 0;
}
'''

with tempfile.TemporaryDirectory() as folder:
    src = Path(folder) / 'test.c'
    exe = Path(folder) / 'test'
    src.write_text(harness)
    subprocess.run([os.environ.get('CC', 'cc'), '-std=c99', '-O1', '-Wall', '-Wextra', '-Werror',
                    str(src), '-o', str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
