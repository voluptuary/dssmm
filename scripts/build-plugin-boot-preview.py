#!/usr/bin/env python3
"""Boot a PogoShell plugin payload with a real ROM in stock mGBA (universal tool).

The payload is linked for ROM base 0x08000000, so a small IWRAM-resident
stub copies payload+game down to 0x08000000, writes the PogoShell ABI block
(synthetic ROM unless --rom-file is given), and jumps to the payload entry.
Exit hooks patched by pogo_adapt_image land on a green marker at 0x08080000.
SuperFW's scptch payloads use superfw/scripts/build-plugin-preview.py instead.
"""
import argparse
import ctypes as C
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
p = argparse.ArgumentParser()
p.add_argument("plugin", type=Path)
p.add_argument("--system", choices=["sms", "gg", "sg", "sc", "col", "nes", "gb", "gbc", "pce", "ngp", "ngc", "a26", "agv"], default="sms")
p.add_argument("--rom-file", type=Path, help="Real ROM bytes to boot (default: synthetic 32K smoke ROM)")
p.add_argument("--out", type=Path, required=True)
a = p.parse_args()
a.out.mkdir(parents=True, exist_ok=True)

with tempfile.TemporaryDirectory() as tmp:
    lib = Path(tmp) / "pogo.so"
    subprocess.run(["gcc", "-shared", "-fPIC", "-O2", "-I" + str(ROOT / "superfw/src"),
                    str(ROOT / "superfw/src/pogo_plugin.c"), "-o", str(lib)], check=True)
    dll = C.CDLL(str(lib))
    dll.pogo_adapt_image.argtypes = [C.c_void_p, C.c_uint, C.c_uint]
    data = a.plugin.read_bytes()
    buf = (C.c_uint32 * ((len(data) + 3) // 4))()
    C.memmove(buf, data, len(data))
    hooks = dll.pogo_adapt_image(buf, len(data), 0x08080000)
    (a.out / "plugin.bin").write_bytes(bytes(buf))

    if a.rom_file:
        game = bytearray(a.rom_file.read_bytes())
    else:
        game = bytearray(32768)
        if a.system in ("sms", "gg", "sg", "sc", "col"):
            game[:2] = b"\x18\xfe"
            game[0x7ff0:0x7ff8] = b"TMR SEGA"
            game[0x7fff] = 0x6c if a.system == "gg" else 0x4c
        elif a.system == "nes":
            game[:16] = b"NES\x1a\x01\x01" + bytes(10)
        elif a.system in ("gb", "gbc"):
            game[0x100:0x104] = b"\x00\xc3\x50\x01"
            game[0x134:0x143] = b"SMOKE".ljust(15, b"\0")
            game[0x143] = 0xC0 if a.system == "gbc" else 0x00
            game[0x14D] = (-(sum(game[0x134:0x14D]) + 0x19)) & 0xFF
            game[0x150:0x153] = b"\x3e\xff\x76"
            game[0x153:0x155] = b"\x18\xfd"
        else:
            game[:2] = b"\x80\xfe"
            game[0x1ffe:0x2000] = b"\x00\xe0"
    (a.out / "game.bin").write_bytes(game)
    game_size = len(game)
    filename = "Smoke." + a.system
    if a.rom_file:
        filename = a.rom_file.name
    command = a.plugin.name
    (a.out / "data.S").write_text(f""".text
.global iwram_copy,iwram_copy_end
iwram_copy:
 ldr r3,[r0],#4
 str r3,[r1],#4
 subs r2,r2,#4
 bne iwram_copy
 ldr pc,=0x08000000
iwram_copy_end:
.section .rodata
.balign 4
.global plugin_data,plugin_end,game_data
plugin_data:
.incbin "{(a.out / 'plugin.bin').resolve()}"
plugin_end:
game_data:
.incbin "{(a.out / 'game.bin').resolve()}"
.section .pogo_exit,"ax"
.arm
.global exit_marker
exit_marker:
 mov r0,#0x04000000
 mov r1,#0
 str r1,[r0,#0x208]
 strh r1,[r0,#0xba]
 strh r1,[r0,#0xc6]
 strh r1,[r0,#0xd2]
 strh r1,[r0,#0xde]
 strh r1,[r0,#0x50]
 str r1,[r0,#0x28]
 str r1,[r0,#0x2c]
 mov r1,#0x100
 strh r1,[r0,#0x20]
 strh r1,[r0,#0x26]
 mov r1,#0x400
 orr r1,r1,#3
 strh r1,[r0]
 mov r0,#0x06000000
 mov r1,#0x3e0
 mov r2,#38400
1: strh r1,[r0],#2
 subs r2,r2,#1
 bne 1b
2: b 2b
""")
    (a.out / "main.c").write_text(f"""#include <stdint.h>
extern const uint8_t plugin_data[],plugin_end[],game_data[];
extern const uint8_t iwram_copy[],iwram_copy_end[];
int main(void) {{
 *(volatile uint16_t*)0x04000204=0x4000;
 *(volatile uint16_t*)0x04000000=0x0403;
 volatile uint16_t *vram=(volatile uint16_t*)0x06000000;
 for(int i=0;i<240*160;i++) vram[i]=0x001f;
 uint32_t plugin_size = (uint32_t)(plugin_end - plugin_data);
 uint32_t plugin_aligned = (plugin_size + 3) & ~3u;
 uint8_t *stage = (uint8_t*)0x02000000;
 uint8_t *base = (uint8_t*)0x08000000;
 for(uint32_t i=0;i<plugin_size;i++) stage[i]=plugin_data[i];
 for(uint32_t i=0;i<{game_size};i++) stage[plugin_aligned+i]=game_data[i];
 for(int i=0;i<240*160;i++) vram[i]=0x03e0;
 /* ABI block first: after the copy-down jump nothing in ROM runs again. */
 volatile uint32_t *args=(volatile uint32_t*)0x0203fbf8;
 args[0]={game_size};args[1]=(uintptr_t)(base+plugin_aligned);args[2]=0xfab0babe;args[3]=2;
 const char text[]="/{command}\\0/{filename}\\0/{filename}";
 for(unsigned i=0;i<sizeof(text);i++)((volatile char*)(args+4))[i]=text[i];
 for(int i=0;i<240*160;i++) vram[i]=0x7fff;
 /* Install the copy routine in IWRAM and run it there: it must not
    execute from ROM, as the copy overwrites the stub at 0x08000000.
    It tail-jumps to the payload entry and never returns. */
 uint8_t *iwr = (uint8_t*)0x03000000;
 for(const uint8_t *s=iwram_copy;s<iwram_copy_end;) *iwr++=*s++;
 uint32_t total = (plugin_aligned + {game_size} + 3) & ~3u;
 ((void (*)(const uint8_t*,uint8_t*,uint32_t))0x03000000)(stage, base, total);
 for(;;);
}}
""")
    subprocess.run(["arm-none-eabi-gcc", "-O2", "-marm", "-mcpu=arm7tdmi", "-specs=gba.specs",
                    "-Wl,--section-start=.pogo_exit=0x08080000", "-Wl,-u,exit_marker",
                    str(a.out / "main.c"), str(a.out / "data.S"), "-o", str(a.out / "preview.elf")], check=True)
    subprocess.run(["arm-none-eabi-objcopy", "--change-section-lma", ".pogo_exit=0x08080000",
                    "-O", "binary", str(a.out / "preview.elf"), str(a.out / "preview.gba")], check=True)
print(a.out / "preview.gba", f"({hooks} exact exit hooks; system {a.system}, game {game_size} bytes)")
