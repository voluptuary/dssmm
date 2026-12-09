#!/usr/bin/env python3
"""EZ-FLASH AIR package-bytes harness: run a shipped ezairkernel.bin
package in mGBA as the cartridge bootloader leaves it.

Stage 1 (host, shared with scripts/build-air-boot-harness.py): the
package is placed on a FAT32 SD image and re-extracted with the host
bootloader model; the extracted bytes must match the package file.

Stage 2 (mGBA): the *exact* package bytes (production payload padding
plus the image.bin segment, verbatim) are mapped at 0x08000000. Unlike
the boot harness -- which rebuilds the payload from source with
archive wraps and splices only the asset segment -- this harness keeps
the shipped code layout, symbol addresses and asset offsets intact and
redirects only the cartridge boundary: each wrapped function entry is
patched (direct entry sequence, or BL/B call-site retargets for tiny
clustered stubs whose neighbours are too close) to a shim in the ROM
padding zone that calls the boot bridge (tests/air-boot-bridge.c)
linked into the same padding. FatFs, settings parsing, the renderer
and the firmware-update prompt are the shipped implementations.

Residual gaps vs real hardware: the stock bootloader's own FAT reader
and the FPGA/SPI SD transport, RTC chip and NOR flash remain modeled
at function level, not silicon (see scripts/boot_harness_common.py);
this needs the payload ELF symbol map, so hosted stock binaries
without symbols cannot be redirected (upstream-source rebuilds can).
DMAs/IRQs/LCD are mGBA's real GBA emulation.
"""
import argparse
import hashlib
import os
import struct
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
REPO = ROOT.parent
sys.path.insert(0, str(REPO / "scripts"))
sys.path.insert(0, str(ROOT / "scripts"))

from boot_harness_common import (assemble_boot_rom, bootloader_extract,
                                 canary_magenta_count, capture_rom,
                                 make_populated_sd_image, make_sd_image,
                                 pack_fault_word)
from package_air import ASSET_SIZE, LX16_OFFSET, verify_asset
from verify_air_payload import ASSET_OFFSET, validate

WRAPS = (
    "disk_initialize disk_status disk_read disk_write SD_Disable "
    "Set_RTC_status SD_Response Read_FPGA_ver Check_FW_update rtc_enable "
    "rtc_disenable rtc_gettime Read_SET_info Save_SET_info Read_sav_info "
    "Save_sav_info Save_NORgame_info Read_NORgame_info "
    "SetRampage Bank_Switching WriteSram ReadSram "
    "SPI_Write_Enable SPI_Write_Disable "
    "Check_NOR_flash scanKeys keysDown keysUp keysDownRepeat keysHeld"
).split()
DEPSYMS = ["game_total_NOR", "gl_norOffset", "pNorFS",
           "__eheap_start", "__iwram_overlay_start", "FW_update"]
BUILD = ROOT / "build-package-harness"
ROM_BASE = 0x08000000


def symbols(elf, nm):
    out = subprocess.check_output([nm, str(elf)], text=True)
    syms = {}
    for line in out.splitlines():
        p = line.split()
        if len(p) == 3:
            try:
                syms[p[2]] = int(p[0], 16)
            except ValueError:
                pass
    return syms


def align(v, a):
    return (v + a - 1) & ~(a - 1)


def bl_pair(off):
    # Thumb BL encode; verified against arm-none-eabi-as (both signs).
    assert off % 2 == 0 and -(1 << 22) <= off < (1 << 22), hex(off)
    du = off & 0xFFFFFF
    s, i1, i2 = (du >> 23) & 1, (du >> 22) & 1, (du >> 21) & 1
    immh = (du >> 12) & 0x3FF
    imm_l = (du >> 1) & 0x3FF
    b10 = (du >> 11) & 1
    j1, j2 = 1 ^ (i1 ^ s), 1 ^ (i2 ^ s)
    return (0xF000 | (s << 10) | immh,
            0xD000 | (j1 << 13) | (j2 << 11) | (b10 << 10) | imm_l)


def bl_decode(h1, h2, site_vma):
    s = (h1 >> 10) & 1
    j1 = (h2 >> 13) & 1
    j2 = (h2 >> 11) & 1
    i1, i2 = 1 ^ (j1 ^ s), 1 ^ (j2 ^ s)
    du = ((s << 23) | (i1 << 22) | (i2 << 21) | ((h1 & 0x3FF) << 12) |
          (((h2 >> 10) & 1) << 11) | ((h2 & 0x3FF) << 1))
    off = du - (1 << 24) if du >> 23 else du
    return site_vma + 4 + off


def entry_seq(entry_vma, target_addr):
    # push {r4,lr}; ldr r4,[pc,#imm]; mov lr,pc; bx r4; nop..; .word shim
    # BLX-register does not exist on ARMv4T; mov lr,pc + bx r4 is the
    # absolute-call idiom. Thumb POP's P-bit loads PC, not LR.
    pool_abs = align(entry_vma + 8, 4)
    imm = (pool_abs - ((entry_vma + 6) & ~3)) // 4
    assert 0 <= imm <= 255
    seq = struct.pack("<4H", 0xB510, 0x4C00 | (4 << 8) | imm, 0x46FE, 0x4720)
    seq += b"\0\xbf" * ((pool_abs - entry_vma - 8) // 2)
    seq += struct.pack("<I", target_addr)
    assert len(seq) == pool_abs - entry_vma + 4
    return seq


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--package", type=Path, required=True,
                        help="shipped ezairkernel.bin to execute verbatim")
    parser.add_argument("--payload-gba", type=Path,
                        default=ROOT / "ezairkernel.gba",
                        help="production payload the package was assembled from")
    parser.add_argument("--payload-elf", type=Path,
                        help="payload ELF for symbols (default: sibling of --payload-gba)")
    parser.add_argument("--exclude", default="",
                        help="comma list of wrap names to skip (bisection aid)")
    parser.add_argument("--sd-image", type=Path,
                        help="existing SD image already containing the package")
    parser.add_argument("--populated", action="store_true",
                        help="build a populated SD image (dummy ROM tree) instead of package-only")
    parser.add_argument("--rom-count", type=int, default=150)
    parser.add_argument("--settings-file", type=Path,
                        help="SETTINGS.TXT bytes for the populated image")
    parser.add_argument("--fragment", action="store_true",
                        help="fragment the package file in the SD image")
    parser.add_argument("--fpga-fw", type=int, default=5)
    parser.add_argument("--fpga-rev", type=int, default=0)
    parser.add_argument("--rtc-mode", type=int, choices=(0, 1, 2, 3, 4, 5), default=1)
    parser.add_argument("--setinfo-mode", type=int, choices=(0, 1, 2), default=0)
    parser.add_argument("--key-script", type=int, choices=(0, 1, 2, 3, 4, 5), default=0)
    parser.add_argument("--bridge-lx16-ver", type=int,
                        help="compile the bridge with this LX16 built-in ver (FW4-constant payloads)")
    parser.add_argument("--bridge-lx16-crc", type=lambda v: int(v, 0),
                        help="compile the bridge with this LX16 CRC32 (e.g. 0x55740508)")
    parser.add_argument("--bridge-lx16-size", type=lambda v: int(v, 0),
                        help="compile the bridge with this LX16 size")
    parser.add_argument("--no-inline-sd-response", action="store_true",
                        help="do not patch inlined SD_Response FPGA-register reads")
    parser.add_argument("--sd-fault-mode", type=int, choices=(0, 1, 2, 3), default=0)
    parser.add_argument("--sd-fault-param", type=int, default=0)
    parser.add_argument("--fault-flags", type=int, default=0)
    parser.add_argument("--out", type=Path, default=BUILD / "air-package-harness.gba")
    parser.add_argument("--work", type=Path, default=BUILD)
    parser.add_argument("--capture", type=Path, help="PNG path for the settled screen")
    parser.add_argument("--settle", type=float, default=5.0)
    args = parser.parse_args()

    devkitarm = Path(os.environ.get("DEVKITARM", "/opt/devkitpro/devkitARM"))
    devkitpro = Path(os.environ.get("DEVKITPRO", devkitarm.parent))
    gcc = devkitarm / "bin/arm-none-eabi-gcc"
    nm = devkitarm / "bin/arm-none-eabi-nm"
    objdump = devkitarm / "bin/arm-none-eabi-objdump"
    objcopy = devkitarm / "bin/arm-none-eabi-objcopy"

    work = args.work; work.mkdir(parents=True, exist_ok=True)
    payload = args.payload_gba.read_bytes()
    validate(payload)
    elf = args.payload_elf or args.payload_gba.with_suffix(".elf")
    psyms = symbols(elf, nm)
    pkg = args.package.read_bytes()
    assets = pkg[ASSET_OFFSET:ASSET_OFFSET + ASSET_SIZE]
    if len(assets) != ASSET_SIZE:
        raise SystemExit("package asset segment has the wrong size")
    try:
        verify_asset(assets)
    except ValueError as error:
        print(f"warning: LX16 tail differs from the pinned FW5 asset ({error}); "
              "continuing with diagnostic package bytes")
    assert pkg[:ASSET_OFFSET] == payload.ljust(ASSET_OFFSET, b"\0"), \
        "package payload segment != supplied payload (wrong --payload-gba?)"

    # Stage 1: place the package on SD and re-extract it like the
    # cartridge bootloader would.
    if args.sd_image:
        sd_image = args.sd_image
    elif args.populated:
        settings = args.settings_file.read_bytes() if args.settings_file else None
        sd_image = make_populated_sd_image(
            "fat32", 64, args.package, "ezairkernel.bin", args.fragment,
            work / "sd-populated.img", rom_count=args.rom_count, settings=settings)
    else:
        sd_image = make_sd_image("fat32", 64, args.package, "ezairkernel.bin",
                                 args.fragment, work / "sd-fat32.img")
    extracted = bootloader_extract(sd_image, "ezairkernel.bin")
    matches = extracted["data"] == pkg
    print(f"bootloader extraction: fs={extracted['fs']} "
          f"first_cluster={extracted['first_cluster']} "
          f"clusters={extracted['clusters']} runs={extracted['runs']} "
          f"size={len(extracted['data'])} sha256={extracted['sha256'][:16]} "
          f"matches_package={matches}")
    if not matches:
        raise SystemExit("bootloader extraction does not match the package file")

    # ELF sections (IWRAM_CODE functions have ROM LMAs distinct from VMA).
    sections = []
    for line in subprocess.check_output([objdump, "-h", str(elf)], text=True).splitlines():
        p = line.split()
        if len(p) >= 7 and p[0].isdigit():
            try:
                sections.append([p[1], int(p[2], 16), int(p[3], 16), int(p[4], 16), False])
            except ValueError:
                pass
        elif sections and "CODE" in p:
            sections[-1][4] = True
    sections = [tuple(s) for s in sections]

    def file_off(vma):
        for _n, size, svma, slma, _c in sections:
            if svma <= vma < svma + size and ROM_BASE <= slma < ROM_BASE + ASSET_OFFSET:
                return slma + (vma - svma) - ROM_BASE
        return None

    all_addrs = sorted({v & ~1 for v in psyms.values() if v >= 0x02000000})

    def next_gap(entry):
        for a in all_addrs:
            if a > entry:
                return a - entry
        return 1 << 20

    excluded = {n for n in args.exclude.split(",") if n}
    plan = {}
    for name in WRAPS:
        if name in excluded:
            continue
        if name not in psyms:
            print(f"  absent {name}"); continue
        entry = psyms[name] & ~1
        off = file_off(entry)
        assert off is not None, (name, hex(entry))
        seq_len = align(entry + 8, 4) - entry + 4
        kind = "direct" if next_gap(entry) >= seq_len else "sites"
        plan[name] = dict(entry=entry, off=off, kind=kind)

    pad_off = align(len(payload), 0x1000)
    if pad_off >= ASSET_OFFSET:
        raise SystemExit("payload leaves no padding room for the bridge")
    bridge_off = pad_off
    bridge_base = ROM_BASE + bridge_off

    defsyms = []
    for name in DEPSYMS:
        if name not in psyms:
            raise SystemExit(f"payload symbol {name} missing from {elf}")
        defsyms.append(f"-Wl,--defsym,{name}={hex(psyms[name] & ~1)}")
    cflags = ["-mthumb", "-mthumb-interwork", "-mcpu=arm7tdmi", "-mtune=arm7tdmi",
              "-Os", "-g", f"-I{ROOT}/source", f"-I{ROOT}/source/ff16",
              f"-I{devkitpro}/libgba/include",
              f"-I{devkitarm}/arm-none-eabi/include"]
    if args.bridge_lx16_ver is not None:
        cflags.append(f"-DLX16_FW_built_in_ver={args.bridge_lx16_ver}")
    if args.bridge_lx16_crc is not None:
        cflags.append(f"-DLX16_FW_crc32={hex(args.bridge_lx16_crc)}")
    if args.bridge_lx16_size is not None:
        cflags.append(f"-DLX16_newomega_top_bin_size={hex(args.bridge_lx16_size)}")
    subprocess.run([str(gcc), *cflags, "-DAIR_PACKAGE_BRIDGE", "-c",
                    str(ROOT / "tests/air-boot-bridge.c"), "-o", str(work / "bridge.o")], check=True)
    subprocess.run([str(gcc), *cflags, "-c",
                    str(ROOT / "tests/air-package-bridge-shim.c"),
                    "-o", str(work / "shim.o")], check=True)
    subprocess.run([str(gcc), "-nostdlib", "-mthumb", "-mthumb-interwork",
                    "-Wl,-e,__wrap_disk_initialize",
                    f"-Wl,--section-start=.text={hex(bridge_base)}",
                    "-Wl,--section-start=.data=0x0203F000",
                    "-Wl,--section-start=.bss=0x0203F100",
                    *defsyms, str(work / "bridge.o"), str(work / "shim.o"),
                    "-lgcc", "-o", str(work / "bridge.elf")], check=True)
    subprocess.run([str(objcopy), "-O", "binary", "-j", ".text", "-j", ".rodata",
                    str(work / "bridge.elf"), str(work / "bridge.bin")], check=True)
    bridge_bin = (work / "bridge.bin").read_bytes()
    bsyms = symbols(work / "bridge.elf", nm)
    shim_base_off = align(bridge_off + len(bridge_bin), 16)
    print(f"bridge {len(bridge_bin)}B at ROM {hex(bridge_base)} (payload {len(payload)}B)")

    # Bridge .data/.bss live at the top of EWRAM (zero-initialized by
    # mGBA; excluded from the heap canary fill in package mode) and
    # must fit below 0x02040000.
    for line in subprocess.check_output([str(objdump), "-h", str(work / "bridge.elf")],
                                        text=True).splitlines():
        p = line.split()
        if len(p) >= 5 and p[0].isdigit() and p[1] in (".data", ".bss"):
            end = int(p[3], 16) + int(p[2], 16)
            assert end <= 0x02040000, f"bridge {p[1]} ends {hex(end)} beyond EWRAM top reserve"

    # Shims: push {lr}; bl __wrap_F; pop {r3}; pop {r4,pc}  (direct)
    #        push {lr}; bl __wrap_F; pop {r3}; bx r3       (call site)
    shim_blob = bytearray()
    shim_addr = {}
    for name in plan:
        wrap = "__wrap_" + name
        assert wrap in bsyms, wrap
        shim_vma = ROM_BASE + shim_base_off + len(shim_blob)
        # BL starts at shim_vma+2 (after push {lr}); PC+4 = shim_vma+6.
        h1, h2 = bl_pair((bsyms[wrap] & ~1) - (shim_vma + 6))
        if plan[name]["kind"] == "direct":
            shim_blob += struct.pack("<5H", 0xB500, h1, h2, 0xBC08, 0xBD10)
        else:
            shim_blob += struct.pack("<5H", 0xB500, h1, h2, 0xBC08, 0x4718)
        shim_blob += b"\0" * (16 - len(shim_blob) % 16) if len(shim_blob) % 16 else b""
        shim_addr[name] = shim_vma | 1
    if shim_base_off + len(shim_blob) >= ROM_BASE + ASSET_OFFSET:
        raise SystemExit("bridge+shims overflow the payload padding zone")

    patched = bytearray(payload)
    for name, pl in plan.items():
        if pl["kind"] == "direct":
            seq = entry_seq(pl["entry"], shim_addr[name])
            patched[pl["off"]:pl["off"] + len(seq)] = seq
    # Call-site retargets for tiny clustered stubs.
    site_targets = {pl["entry"]: name for name, pl in plan.items() if pl["kind"] == "sites"}
    stats = {name: [0, 0] for name in site_targets.values()}  # patched, skipped
    if site_targets:
        for _sn, size, svma, slma, code in sections:
            if not code or not size or not (ROM_BASE <= slma < ROM_BASE + ASSET_OFFSET):
                continue
            base_off = slma - ROM_BASE
            for rel in range(0, size - 3, 2):
                site_vma = svma + rel
                foff = base_off + rel
                h1, h2 = struct.unpack_from("<HH", patched, foff)
                if h1 & 0xF800 == 0xF000 and h2 & 0xD000 == 0xD000:
                    tgt = bl_decode(h1, h2, site_vma) & ~1
                    if tgt in site_targets:
                        name = site_targets[tgt]
                        try:
                            nh1, nh2 = bl_pair((shim_addr[name] & ~1) - (site_vma + 4))
                        except AssertionError:
                            stats[name][1] += 1; continue
                        struct.pack_into("<HH", patched, foff, nh1, nh2)
                        stats[name][0] += 1
                elif h1 & 0xF800 == 0xE000:
                    imm = h1 & 0x7FF
                    off = (imm - (1 << 11) if imm >> 10 else imm) * 2
                    tgt = (site_vma + 4 + off) & ~1
                    if tgt in site_targets:
                        name = site_targets[tgt]
                        delta = (shim_addr[name] & ~1) - (site_vma + 4)
                        if -2048 <= delta <= 2046 and delta % 2 == 0:
                            struct.pack_into("<H", patched, foff,
                                             0xE000 | ((delta // 2) & 0x7FF))
                            stats[name][0] += 1
                        else:
                            stats[name][1] += 1
        for name, (p, s) in sorted(stats.items()):
            print(f"  sites {name}: patched={p} skipped={s}")
    n_direct = sum(1 for pl in plan.values() if pl["kind"] == "direct")
    print(f"redirected {len(plan)} functions ({n_direct} direct entries, "
          f"{len(plan) - n_direct} call-site stubs)")

    # Inlined SD_Response sites: Ezcard_OP inlines the FPGA status read
    # (*(vu16 *)0x9E00000) into Wait_SD_Response and friends, bypassing
    # the entry redirect. In the fixture ROM that address aliases SD
    # image bytes, so an unpatched read returns sector data as FPGA
    # status. Patch each inlined load to `movs rD, #0` (ready), matching
    # the bridge's SD_Response model. The SD_Response entry definition
    # itself matches the pattern too; patching its (bypassed) body is
    # harmless.
    if not args.no_inline_sd_response:
        patched_inline = 0
        for _sn, size, svma, slma, code in sections:
            if not code or not size or not (ROM_BASE <= slma < ROM_BASE + ASSET_OFFSET):
                continue
            base_off = slma - ROM_BASE
            words = struct.unpack_from(f"<{size // 2}H", patched, base_off)
            for i, hw in enumerate(words):
                if hw & 0xF800 != 0x2000 or (hw & 0xFF) != 0x9E:
                    continue
                rn = (hw >> 8) & 7
                # lsls rn, rn, #20 within the next 8 halfwords
                lsl_at = next((j for j in range(i + 1, min(i + 9, len(words)))
                               if words[j] == 0x0500 | (rn << 3) | rn), None)
                if lsl_at is None:
                    continue
                # ldrh rD, [rn, #0] within the next 6 halfwords after it
                for j in range(lsl_at + 1, min(lsl_at + 7, len(words))):
                    if words[j] & 0xFFC0 == 0x8800 and ((words[j] >> 3) & 7) == rn:
                        rd = words[j] & 7
                        struct.pack_into("<H", patched, base_off + 2 * j,
                                         0x2000 | (rd << 8))
                        patched_inline += 1
                        break
        print(f"inlined SD_Response reads neutralized: {patched_inline}")

    rom_image = bytearray(bytes(patched).ljust(ASSET_OFFSET, b"\0"))
    extra = bridge_bin + bytes(shim_base_off - bridge_off - len(bridge_bin)) + bytes(shim_blob)
    assert not any(rom_image[bridge_off:bridge_off + len(extra)]), \
        "payload padding zone is not zero"
    rom_image[bridge_off:bridge_off + len(extra)] = extra
    rom_bytes = bytes(rom_image) + assets

    packed = ((args.fpga_fw & 0xFF) | ((args.fpga_rev & 0xFF) << 8)
              | ((args.rtc_mode & 0xFF) << 16) | ((args.setinfo_mode & 0xFF) << 24))
    fault_word = pack_fault_word(args.sd_fault_mode, args.sd_fault_param,
                                 args.fault_flags)
    rom = assemble_boot_rom(rom_bytes, sd_image, packed, args.key_script,
                            fault_word=fault_word)
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_bytes(rom)
    print(f"{args.out}: {len(rom)} bytes, SHA-256 {hashlib.sha256(rom).hexdigest()}")

    if args.capture:
        capture_rom(args.out, args.capture, args.settle)
        magenta = canary_magenta_count(args.capture)
        print(f"memory canary: magenta_pixels={magenta}")
        if magenta > 100:
            raise SystemExit("memory canary violation: "
                             "EWRAM heap or IWRAM stack overflow detected")


if __name__ == "__main__":
    main()
