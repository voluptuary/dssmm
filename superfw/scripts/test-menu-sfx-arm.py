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
import re, struct, subprocess, tempfile
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB, UC_HOOK_MEM_READ, UC_HOOK_MEM_WRITE
from unicorn.arm_const import UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_SP, UC_ARM_REG_LR

root = Path(__file__).resolve().parents[1]
elf = (root / 'firmware.ewram.elf').read_bytes()
rom = (root / 'superfw.gba').read_bytes()
syms = {r.split()[-1]: int(r.split()[0], 16)
        for r in subprocess.check_output(
            ['arm-none-eabi-nm', str(root / 'firmware.ewram.elf')], text=True).splitlines()
        if len(r.split()) == 3}
for name in ('menu_sfx_play', 'menu_sfx_poll', 'menu_startup_sound', 'menu_sounds', 'menu_sfx_expired'):
    assert name in syms, name

# Expected asset location and table, parsed from committed generated files.
# ROM_ASSETS_U8 is the relocated base 0x09E00000 (see common.h); the test
# maps the packaged asset directory slice there, like the native-plugin tests.
boot_syms = {r.split()[-1]: int(r.split()[0], 16)
             for r in subprocess.check_output(
                 ['arm-none-eabi-nm', str(root / 'firmware.elf')], text=True).splitlines()
             if len(r.split()) == 3}
assets = rom[boot_syms['assets_start'] - 0x08000000:boot_syms['assets_end'] - 0x08000000]
if 'satoru_prefix' in boot_syms:
 assets=rom[boot_syms['satoru_prefix']-0x08000000:boot_syms['satoru_prefix_end']-0x08000000]+assets
tag = assets.index(b'SFXD')
asset_size = struct.unpack_from('<I', assets, tag + 4)[0]
asset_base = 0x09E00000 + tag + 8
def parse_rows(header_name):
    header = (root / 'src/res' / header_name).read_text()
    parsed = [(int(a), int(b), int(c)) for a, b, c in
              re.findall(r'\{\s*(\d+), /\* [A-Z_]+ \*/ (\d+), (\d+) \}', header)]
    assert len(parsed) == 6, parsed
    return parsed
# The SFXD asset is UPKR-compressed in flash; unpacking it must
# reproduce the raw sample bank byte-exactly. SD/Lite package the
# no-startup variant (startup entry length 0); select by content.
with tempfile.TemporaryDirectory() as tmp:
    packed_file = Path(tmp) / 'sfxd.comp'
    unpacked_file = Path(tmp) / 'sfxd.bin'
    packed_file.write_bytes(assets[tag + 8:tag + 8 + asset_size])
    subprocess.run([str(root / 'upkr.elf'), '-d', str(packed_file), str(unpacked_file)], check=True)
    raw_bank = unpacked_file.read_bytes()
    if raw_bank == (root / 'res/sfx-de.bin').read_bytes():
        rows = parse_rows('sfx-de.h')
    elif raw_bank == (root / 'res/sfx-de-nostartup.bin').read_bytes():
        rows = parse_rows('sfx-de-nostartup.h')
    else:
        raise AssertionError('SFXD bank matches neither the full nor no-startup variant')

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
    # The first play also unpacks the compressed SFXD bank once
    # (~49K output), which needs far more than the old 400K cap.
    cpu.emu_start(fn | 1, 0x01000000, count=40000000)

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
    if length == 0:
        # Removed clip (SD/Lite no-startup variant): play is a silent
        # no-op and never programs DMA.
        assert u32(cpu, 0x040000BC) == 0, (label, 'removed clip programmed DMA')
        print(f"sfx {label}: removed on this board (silent no-op).")
        continue
    # Whole clip is bounced to the SDRAM gap and DMA-streamed from
    # there (no chunk refill); Timer1 expiry stops it in the IRQ.
    buf = int(re.search(r'#define MENU_SFX_BOUNCE_ADDR\s+(0x[0-9A-Fa-f]+)',
                        (root / 'src/menu.c').read_text()).group(1), 16)
    assert u32(cpu, 0x040000BC) == buf, (label, hex(u32(cpu, 0x040000BC)))
    sample = raw_bank[offset:offset + length]
    padded = sample + bytes((length + 15) // 16 * 16 - length)
    assert bytes(cpu.mem_read(buf, len(padded))) == padded, (label, 'bounce contents differ')
    assert u32(cpu, 0x040000C0) == 0x040000A0, label  # FIFO A
    cnt = u32(cpu, 0x040000C4)
    # DE mechanism: repeat DMA with a 4-word count loops the clip;
    # Timer1 (cascade) expires after the clip's padded sample count.
    assert cnt & 0xFFFF == 4, (label, hex(cnt))
    assert cnt & 0x80000000 and (cnt >> 28) & 3 == 3 and cnt & 0x04000000 and (cnt >> 21) & 3 == 2, (label, hex(cnt))
    assert cnt & 0x02000000, (label, hex(cnt))  # repeat on (DE parity)
    assert u16(cpu, 0x04000104) == 0x10000 - len(padded), label  # TM1D reload
    assert u16(cpu, 0x04000106) == 0x00C4, label     # TM1 enable|count-up|IRQ
    assert u16(cpu, 0x04000200) & 0x0010, label      # IE Timer1 on (bit 4, not serial bit 7)
    assert u16(cpu, 0x04000100) == 65536 - 16777216 // rate, label  # TM0D
    assert u16(cpu, 0x04000102) == 0x0080, label     # TM0 enable F/1
    assert u16(cpu, 0x04000082) == 0x0B04, label     # DE FIFO-A routing/volume
    assert u16(cpu, 0x04000084) == 0x0080, label     # master on
    assert u16(cpu, 0x04000088) == 0x0200, label     # bias
    # Poll with frames remaining: still playing, no stop writes to TM0.
    before = len(writes)
    call(cpu, syms['menu_sfx_poll'])
    assert not any(a == 0x04000102 for a, _s, _v in writes[before:]), label
    # Simulate Timer1 expiry (IRQ stop already halted DMA/Timer1 and
    # set the flag): poll finishes the stop.
    cpu.mem_write(syms['menu_sfx_expired'], struct.pack('<i', 1))
    call(cpu, syms['menu_sfx_poll'])
    assert u16(cpu, 0x04000102) == 0 and u16(cpu, 0x04000106) == 0 and u32(cpu, 0x040000C4) == 0, label
    assert not (u16(cpu, 0x04000200) & 0x0010), label  # IE Timer1 off after stop
    assert u16(cpu, 0x04000082) & 0x0800, label
    print(f"sfx {label}: DMA1 FIFO repeat from SDRAM bounce (SFXD+{offset}), {length} samples @{rate} Hz, TM1 expiry ok.")

# Toggling sounds off mid-clip: poll must stop the hardware at once
# (1547 owner report: disabling sounds left static playing).
writes = []
cpu = fresh_cpu(writes)
cpu.mem_write(syms['menu_sounds'], b'\x01')
call(cpu, syms['menu_sfx_play'], 1)  # move clip, DMA running
assert u16(cpu, 0x04000102) == 0x0080
cpu.mem_write(syms['menu_sounds'], b'\x00')
call(cpu, syms['menu_sfx_poll'])
assert u16(cpu, 0x04000102) == 0 and u32(cpu, 0x040000C4) == 0, 'sounds-off toggle must stop playback'
print('Sounds-off toggle: poll stops in-flight playback.')

# Wrap-detect expiry (lost-IF race): with the expired flag clear,
# a Timer1 counter wrap since the last poll must still stop the clip.
writes = []
cpu = fresh_cpu(writes)
cpu.mem_write(syms['menu_sounds'], b'\x01')
call(cpu, syms['menu_sfx_play'], 2)  # accept clip, single chunk
reload_tm1 = u16(cpu, 0x04000104)
cpu.mem_write(0x04000104, struct.pack('<H', reload_tm1 - 100))  # counter wrapped past reload
call(cpu, syms['menu_sfx_poll'])
assert u16(cpu, 0x04000102) == 0 and u32(cpu, 0x040000C4) == 0, 'TM1 wrap must expire the clip without the IRQ flag'
print('TM1 wrap-detect: lost-IF expiry still stops playback.')

# Sounds-off gate: no DMA/timer programming at all.
writes = []
cpu = fresh_cpu(writes)
cpu.mem_write(syms['menu_sounds'], b'\x00')
call(cpu, syms['menu_startup_sound'])
call(cpu, syms['menu_sfx_play'], 2)
assert not any(a in (0x040000BC, 0x040000C0, 0x040000C4, 0x04000100, 0x04000102)
               for a, _s, _v in writes), writes
print('Sounds off: startup and direct play write no DMA/timer registers.')

if 'render_boot_splash' in syms:
    cpu = fresh_cpu([])
    cpu.mem_write(syms['menu_sounds'], b'\x01')
    elapsed = []

    def vblank(uc, access, address, size, value, user):
        if not elapsed:
            assert any(cpu.mem_read(0x06000000, 240 * 160)), 'splash bitmap missing'
            assert u32(cpu, 0x040000C4) & (1 << 31), 'startup sound must start before the splash hold'
        elapsed.append(address)
        cpu.mem_write(0x04000004, struct.pack('<H', 1))
        cpu.mem_write(syms['frame_count'], struct.pack('<I', len(elapsed)))

    cpu.hook_add(UC_HOOK_MEM_READ, vblank, begin=0x04000004, end=0x04000005)
    call(cpu, syms['render_boot_splash'])
    assert len(elapsed) == 60, 'splash must hold for 60 distinct VBlanks'
    print('Linked Chis splash starts sound before the 60-VBlank hold.')

print('Linked menu SFX (DE-converted DMA FIFO) programming and gating passed.')
