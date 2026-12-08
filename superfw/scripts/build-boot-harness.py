#!/usr/bin/env python3
"""SuperFW boot-pipeline harness (see scripts/boot_harness_common.py).

Stage 1 extracts superfw.gba from a FAT/exFAT SD image with the host
bootloader model; stage 2 runs the production firmware (bridge build via
the BOOT_HARNESS_BRIDGE Makefile hook) against the embedded SD image in
mGBA, with only the SD sector transport emulated (tests/boot-bridge.c).
Limit: the ROM->EWRAM loader stages assets in the cartridge SDRAM window
(0x09E00000), which mGBA does not model, so the smoke reaches the loader
logo; menu-level coverage remains the existing preview harness.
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
                                 capture_rom, make_sd_image)

BUILD = ROOT / "build-boot-harness"
TARGET_NAME = "superfw.gba"

WRAPS = (
    "disk_initialize disk_status disk_read disk_write sdcard_init "
    "sdcard_reinit sdcard_read_blocks sdcard_write_blocks "
    "set_supercard_mode write_supercard_mode"
).split()


def build_firmware(board):
    for name in ("superfw.gba", "firmware.ewram.gba",
                 "firmware.ewram.elf", "firmware.elf"):
        (ROOT / name).unlink(missing_ok=True)
    build_number = subprocess.check_output(
        ["git", "-C", str(REPO_ROOT), "rev-list", "--count", "HEAD"],
        text=True).strip()
    subprocess.run([
        "make", f"BOARD={board}", f"DSSMM_BUILD_NUMBER={build_number}",
        "BOOT_HARNESS_BRIDGE=tests/boot-bridge.c",
        # -fno-inline keeps the SD driver entry points wrappable under LTO.
        "BOOT_HARNESS_EXTRA=-fno-inline " + " ".join("-Wl,--wrap=" + s for s in WRAPS),
    ], cwd=ROOT, check=True)
    return ROOT / TARGET_NAME


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--board", choices=("sd", "lite", "chis"), default="sd")
    parser.add_argument("--package", type=Path, default=None,
                        help="firmware .gba to place on the SD image "
                             "(default: bridge build below)")
    parser.add_argument("--sd-image", type=Path,
                        help="existing SD image already containing the package")
    parser.add_argument("--make-image", choices=("fat12", "fat16", "fat32", "exfat"),
                        help="create a formatted SD image holding the package")
    parser.add_argument("--size-mb", type=int, default=64)
    parser.add_argument("--fragment", action="store_true",
                        help="fragment the package file's cluster chain")
    parser.add_argument("--sd-fault-mode", type=int, choices=(0, 1, 2, 3), default=0)
    parser.add_argument("--sd-fault-param", type=int, default=0)
    parser.add_argument("--fault-flags", type=int, default=0)
    parser.add_argument("--out", type=Path, default=BUILD / "superfw-boot-harness.gba")
    parser.add_argument("--capture", type=Path, help="PNG path for the settled screen")
    parser.add_argument("--settle", type=float, default=6.0)
    args = parser.parse_args()

    BUILD.mkdir(parents=True, exist_ok=True)
    package_path = args.package or build_firmware(args.board)
    package = package_path.read_bytes()

    if args.sd_image:
        sd_image = args.sd_image
    else:
        fs = args.make_image or "fat32"
        sd_image = make_sd_image(fs, args.size_mb, package_path, TARGET_NAME,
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

    fault_word = ((args.sd_fault_mode & 0xF)
                  | ((args.sd_fault_param & 0xFFF) << 4)
                  | ((args.fault_flags & 0xFF) << 16))
    rom = assemble_boot_rom(package, sd_image, 0, 0, fault_word=fault_word)
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_bytes(rom)
    print(f"{args.out}: {len(rom)} bytes, SHA-256 {hashlib.sha256(rom).hexdigest()}")

    if args.capture:
        capture_rom(args.out, args.capture, args.settle)


if __name__ == "__main__":
    main()
