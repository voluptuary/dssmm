#!/usr/bin/env python3
"""EZ-FLASH AIR boot-pipeline harness (see scripts/boot_harness_common.py).

Stage 1 extracts ezairkernel.bin from a FAT/exFAT SD image with the host
bootloader model; stage 2 runs the payload rebuilt with only
cart-boundary wraps (tests/air-boot-bridge.c) in mGBA.
"""
import argparse
import hashlib
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = ROOT.parent
sys.path.insert(0, str(REPO_ROOT / "scripts"))

from boot_harness_common import (assemble_boot_rom, bootloader_extract,
                                 canary_magenta_count, capture_rom,
                                 make_sd_image, pack_fault_word)
from package_air import ASSET_SIZE
from verify_air_payload import ASSET_OFFSET, validate

BUILD = ROOT / "build-boot-harness"
TARGET_NAME = "ezairkernel.bin"

WRAPS = (
    "disk_initialize disk_status disk_read disk_write SD_Disable "
    "Set_RTC_status SD_Response Read_FPGA_ver Check_FW_update rtc_enable "
    "rtc_disenable rtc_gettime Read_SET_info Save_SET_info Read_sav_info "
    "Save_sav_info Save_NORgame_info Read_NORgame_info "
    "SetRampage Bank_Switching WriteSram ReadSram "
    "SPI_Write_Enable SPI_Write_Disable "
    "Check_NOR_flash scanKeys keysDown keysUp keysDownRepeat keysHeld"
).split()


def build_payload():
    dirs = ("source", "source/ff16")
    sources = sorted(p.name for directory in dirs
                     for p in (ROOT / directory).glob("*.c"))
    output = BUILD / "air-boot-payload"
    subprocess.run([
        "make", f"BUILD={BUILD.name}", "TARGET=air-boot-payload",
        f"OUTPUT={output}", "SOURCES=source source/ff16 tests",
        "CFILES=" + " ".join(sources + ["air-boot-bridge.c"]),
        "LDFLAGS=-g -mthumb -mthumb-interwork "
        + " ".join("-Wl,--wrap=" + symbol for symbol in WRAPS),
    ], cwd=ROOT, check=True)
    return output.with_suffix(".gba").read_bytes()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--package", type=Path,
                        default=ROOT / "build-package/ezairkernel.bin",
                        help="packaged ezairkernel.bin to place on the SD image")
    parser.add_argument("--sd-image", type=Path,
                        help="existing SD image already containing the package")
    parser.add_argument("--make-image", choices=("fat12", "fat16", "fat32", "exfat"),
                        help="create a formatted SD image holding the package")
    parser.add_argument("--size-mb", type=int, default=64)
    parser.add_argument("--fragment", action="store_true",
                        help="fragment the package file's cluster chain")
    parser.add_argument("--fpga-fw", type=int, default=5)
    parser.add_argument("--fpga-rev", type=int, default=0)
    parser.add_argument("--rtc-mode", type=int, choices=(0, 1, 2, 3, 4, 5), default=1,
                        help="0 zero time, 1 BCD 10:47:23, 2 garbage, 3 BCD 23:59:58, "
                             "4 alternating NACK, 5 drifting clock")
    parser.add_argument("--setinfo-mode", type=int, choices=(0, 1, 2), default=0,
                        help="0 stock-like words, 1 all 0xFFFF, 2 all zero")
    parser.add_argument("--key-script", type=int, choices=(0, 1, 2, 3, 4, 5), default=0,
                        help="0 none, 1 A@180, 2 B@180, 3 A@600, 4 bounce, "
                             "5 R-held-at-boot then A (scan counts)")
    parser.add_argument("--sd-fault-mode", type=int, choices=(0, 1, 2, 3), default=0,
                        help="0 none, 1 periodic failure, 2 startup failures, "
                             "3 bad sector window")
    parser.add_argument("--sd-fault-param", type=int, default=0,
                        help="fault period / startup fail count / window start sector")
    parser.add_argument("--fault-flags", type=int, default=0,
                        help="bit flags: 1 SPI busy model, 2 NOR corrupt-on-save, "
                             "4 VRAM garbage fill, 8 seed synthetic NOR catalog")
    parser.add_argument("--out", type=Path, default=BUILD / "air-boot-harness.gba")
    parser.add_argument("--capture", type=Path, help="PNG path for the settled screen")
    parser.add_argument("--settle", type=float, default=5.0)
    args = parser.parse_args()

    BUILD.mkdir(parents=True, exist_ok=True)
    package = args.package.read_bytes()

    if args.sd_image:
        sd_image = args.sd_image
    else:
        fs = args.make_image or "fat32"
        sd_image = make_sd_image(fs, args.size_mb, args.package, TARGET_NAME,
                                 args.fragment, BUILD / f"sd-{fs}.img")

    extracted = bootloader_extract(sd_image, TARGET_NAME)
    matches = extracted["data"] == package
    print(f"bootloader extraction: fs={extracted['fs']} "
          f"first_cluster={extracted['first_cluster']} "
          f"clusters={extracted['clusters']} runs={extracted['runs']} "
          f"size={len(extracted['data'])} sha256={extracted['sha256'][:16]} "
          f"matches_package={matches}")
    if not matches:
        raise SystemExit("bootloader extraction does not match the packaged file")
    assets = extracted["data"][ASSET_OFFSET:ASSET_OFFSET + ASSET_SIZE]

    payload = build_payload()
    validate(payload)
    packed = ((args.fpga_fw & 0xFF) | ((args.fpga_rev & 0xFF) << 8)
              | ((args.rtc_mode & 0xFF) << 16) | ((args.setinfo_mode & 0xFF) << 24))
    rom_bytes = payload.ljust(ASSET_OFFSET, b"\0") + assets
    fault_word = pack_fault_word(args.sd_fault_mode, args.sd_fault_param,
                                 args.fault_flags)
    rom = assemble_boot_rom(rom_bytes, sd_image, packed, args.key_script,
                            fault_word=fault_word)
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_bytes(rom)
    print(f"{args.out}: {len(rom)} bytes, SHA-256 {hashlib.sha256(rom).hexdigest()}")

    if args.capture:
        capture_rom(args.out, args.capture, args.settle)
        # Strict-memory canaries (air-boot-bridge.c) paint BG palette 0
        # magenta (255,0,255) on any EWRAM-heap / IWRAM-stack overflow.
        magenta = canary_magenta_count(args.capture)
        print(f"memory canary: magenta_pixels={magenta}")
        if magenta > 100:
            raise SystemExit("memory canary violation: "
                             "EWRAM heap or IWRAM stack overflow detected")


if __name__ == "__main__":
    main()
