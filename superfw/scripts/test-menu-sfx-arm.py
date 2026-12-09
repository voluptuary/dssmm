#!/usr/bin/env python3
"""Actual linked SuperFW menu SFX engine under Unicorn ARM.

Plays every DE-converted sample through menu_sfx_play and checks the
DMA1/timer0/FIFO programming against independently computed values
from the generated table (src/res/sfx-de.h), the SFXD asset location
in the packaged ROM, and the poll-based stop path. Also checks the
Sounds-off gate. Closest-to-hardware note: Unicorn models registers
and DMA programming, not analog output or FIFO sample consumption.
"""
from pathlib import Path
import re, struct, subprocess
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB, UC_HOOK_MEM_WRITE
from unicorn.arm_const import UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_SP, UC_ARM_REG_LR

root = Path(__file__).resolve().parents[1]
elf = (root / 'firmware.ewram.elf').read_bytes()
rom = (root / 'superfw.gba').read_bytes()
syms = {r.split()[-1]: int(r.split()[0], 16)
        for r in subprocess.check_output(
            ['arm-none-eabi-nm', str(root / 'firmware.ewram.elf')], text=True).splitlines()
        if len(r.split()) == 3}
for name in ('menu_sfx_play', 'menu_sfx_poll', 'menu_startup_sound', 'menu_sounds'):
    assert name in syms, name

# Expected asset location and table, parsed from committed generated files.
# ROM_ASSETS_U8 is the relocated base 0x09E00000 (see common.h); the test
# maps the packaged asset directory slice there, like the native-plugin tests.
boot_syms = {r.split()[-1]: int(r.split()[0], 16)
             for r in subprocess.check_output(
                 ['arm-none-eabi-nm', str(root / 'firmware.elf')], text=True).splitlines()
             if len(r.split()) == 3}
assets = rom[boot_syms['assets_start'] - 0x08000000:boot_syms['assets_end'] - 0x08000000]
tag = assets.index(b'SFXD')
asset_size = struct.unpack_from('<I', assets, tag + 4)[0]
asset_base = 0x09E00000 + tag + 8
header = (root / 'src/res/sfx-de.h').read_text()
rows = [(int(a), int(b), int(c)) for a, b, c in
        re.findall(r'\{\s*(\d+), /\* [A-Z_]+ \*/ (\d+), (\d+) \}', header)]
assert len(rows) == 6 and asset_size == 49200, (rows, asset_size)
assert assets[tag + 8:tag + 8 + 16] == (root / 'res/sfx-de.bin').read_bytes()[:16]

def fresh_cpu(writes):
    cpu = Uc(UC_ARCH_ARM, UC_MODE_THUMB)
    for address, size in ((0x02000000, 0x40000), (0x027C0000, 0x40000),
                          (0x03000000, 0x8000), (0x04000000, 0x1000),
                          (0x05000000, 0x1000), (0x06000000, 0x20000),
                          (0x08000000, 0x2000000), (0x01000000, 0x1000)):
        cpu.mem_map(address, size)
    cpu.mem_write(0x08000000, rom)
    cpu.mem_write(0x09E00000, assets)
    phoff = struct.unpack_from('<I', elf, 28)[0]
    phsize, phnum = struct.unpack_from('<HH', elf, 42)
    for i in range(phnum):
        kind, off, address, _, size, _, _, _ = struct.unpack_from('<8I', elf, phoff + i * phsize)
        if kind == 1 and size:
            cpu.mem_write(address, elf[off:off + size])
    def record(uc, access, address, size, value, user):
        writes.append((address, size, value))
    cpu.hook_add(UC_HOOK_MEM_WRITE, record, begin=0x04000060, end=0x040000D0)
    return cpu

def call(cpu, fn, r0=0, r1=0):
    cpu.reg_write(UC_ARM_REG_R0, r0)
    cpu.reg_write(UC_ARM_REG_R1, r1)
    cpu.reg_write(UC_ARM_REG_SP, 0x03007F00)
    cpu.reg_write(UC_ARM_REG_LR, 0x01000001)
    cpu.emu_start(fn | 1, 0x01000000, count=400000)

def u16(cpu, addr):
    return struct.unpack_from('<H', cpu.mem_read(addr, 2))[0]
def u32(cpu, addr):
    return struct.unpack_from('<I', cpu.mem_read(addr, 4))[0]

names = ['startup', 'move', 'accept', 'back', 'tab', 'menu']
for sfx_id, ((offset, length, rate), label) in enumerate(zip(rows, names)):
    writes = []
    cpu = fresh_cpu(writes)
    cpu.mem_write(syms['menu_sounds'], b'\x01')
    call(cpu, syms['menu_sfx_play'], sfx_id)
    assert u32(cpu, 0x040000BC) == asset_base + offset, (label, hex(u32(cpu, 0x040000BC)))
    assert u32(cpu, 0x040000C0) == 0x040000A0, label  # FIFO A
    cnt = u32(cpu, 0x040000C4)
    assert cnt & 0xFFFF == (length + 3) // 4, (label, hex(cnt))
    assert cnt & 0x80000000 and (cnt >> 28) & 3 == 3 and cnt & 0x04000000 and (cnt >> 21) & 3 == 2, (label, hex(cnt))
    assert not cnt & 0x02000000, (label, hex(cnt))  # repeat off; poll stops
    assert u16(cpu, 0x04000100) == 65536 - 16777216 // rate, label  # TM0D
    assert u16(cpu, 0x04000102) == 0x0080, label     # TM0 enable F/1
    assert u16(cpu, 0x04000082) == 0x0B04, label     # DE FIFO-A routing/volume
    assert u16(cpu, 0x04000084) == 0x0080, label     # master on
    assert u16(cpu, 0x04000088) == 0x0200, label     # bias
    # Poll with frames remaining: still playing, no stop writes to TM0.
    before = len(writes)
    call(cpu, syms['menu_sfx_poll'])
    assert not any(a == 0x04000102 for a, _s, _v in writes[before:]), label
    # Simulate DMA exhaustion: poll must stop the hardware.
    cpu.mem_write(0x040000C4, struct.pack('<H', 0))
    call(cpu, syms['menu_sfx_poll'])
    assert u16(cpu, 0x04000102) == 0 and u32(cpu, 0x040000C4) == 0, label
    assert u16(cpu, 0x04000082) & 0x0800, label
    print(f"sfx {label}: DMA1 FIFO from SFXD+{offset}, {length} samples @{rate} Hz, poll-stop ok.")

# Sounds-off gate: no DMA/timer programming at all.
writes = []
cpu = fresh_cpu(writes)
cpu.mem_write(syms['menu_sounds'], b'\x00')
call(cpu, syms['menu_startup_sound'])
call(cpu, syms['menu_sfx_play'], 2)
assert not any(a in (0x040000BC, 0x040000C0, 0x040000C4, 0x04000100, 0x04000102)
               for a, _s, _v in writes), writes
print('Sounds off: startup and direct play write no DMA/timer registers.')
print('Linked menu SFX (DE-converted DMA FIFO) programming and gating passed.')
