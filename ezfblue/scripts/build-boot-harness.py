#!/usr/bin/env python3
"""BLUE boot-pipeline harness (see scripts/boot_harness_common.py).

Stage 1 extracts the production kernel .gba from a FAT/exFAT SD image
with the host bootloader model; stage 2 runs the payload rebuilt with
only cart-boundary wraps (tests/boot-bridge.c) in mGBA. BLUE is
firmware-free and has no FPGA-update gate to emulate.
"""
import argparse
import hashlib
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
KERNEL = ROOT / "targets" / "blue"
REPO_ROOT = ROOT.parent
sys.path.insert(0, str(REPO_ROOT / "scripts"))

from boot_harness_common import (assemble_boot_rom, bootloader_extract,
                                 capture_rom, make_sd_image)

BUILD = KERNEL / "build-boot-harness"

WRAPS = (
    "disk_initialize disk_status disk_read disk_write SD_Disable "
    "Set_RTC_status SD_Response Read_FPGA_ver "
    "Read_SET_info Save_SET_info Read_sav_info Save_sav_info "
    "rtc_enable rtc_disenable rtc_gettime "
    "scanKeys keysDown keysUp keysDownRepeat keysHeld"
).split()


def build_payload():
    for suffix in (".gba", ".elf"):
        (KERNEL / f"ezbluekernel-boot{suffix}").unlink(missing_ok=True)
    sources = sorted(p.name for directory in ("source", "source/ff15")
                     for p in (KERNEL / directory).glob("*.c"))
    subprocess.run([
        "make", "-j2", f"BUILD={BUILD.name}", "TARGET=ezbluekernel-boot",
        "SOURCES=source source/ff15 ../../tests",
        "CFILES=" + " ".join(sources + ["boot-bridge.c"]),
        # PREVIEW_SCENE is inert in kernel TUs; it gates
        # PREVIEW_LAUNCH_FLAGS into LDFLAGS in the lane Makefile.
        "PREVIEW_SCENE=0",
        "PREVIEW_LAUNCH_FLAGS=" + " ".join("-Wl,--wrap=" + s for s in WRAPS),
    ], cwd=KERNEL, check=True)
    return (KERNEL / "ezbluekernel-boot.gba").read_bytes()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--package", type=Path,
                        default=KERNEL / "ezbluekernel-development.gba",
                        help="production kernel .gba to place on the SD image")
    parser.add_argument("--sd-image", type=Path,
                        help="existing SD image already containing the package")
    parser.add_argument("--make-image", choices=("fat12", "fat16", "fat32", "exfat"),
                        help="create a formatted SD image holding the package")
    parser.add_argument("--size-mb", type=int, default=64)
    parser.add_argument("--fragment", action="store_true",
                        help="fragment the package file's cluster chain")
    parser.add_argument("--rtc-mode", type=int, choices=(0, 1, 2, 3, 4, 5), default=1,
                        help="0 zero time, 1 BCD 10:47:23, 2 garbage, 3 BCD 23:59:58")
    parser.add_argument("--key-script", type=int, choices=(0, 1, 2, 3, 4, 5), default=2,
                        help="0 none, 1 A@180, 2 B@180 (default: dismisses the "
                             "emulated-cart save-error wait at boot), 3 A@600")
    parser.add_argument("--sd-fault-mode", type=int, choices=(0, 1, 2, 3), default=0)
    parser.add_argument("--sd-fault-param", type=int, default=0)
    parser.add_argument("--fault-flags", type=int, default=0)
    parser.add_argument("--out", type=Path, default=BUILD / "ezbluekernel-boot-harness.gba")
    parser.add_argument("--capture", type=Path, help="PNG path for the settled screen")
    parser.add_argument("--settle", type=float, default=5.0)
    args = parser.parse_args()

    BUILD.mkdir(parents=True, exist_ok=True)
    package = args.package.read_bytes()
    target_name = args.package.name

    if args.sd_image:
        sd_image = args.sd_image
    else:
        fs = args.make_image or "fat32"
        sd_image = make_sd_image(fs, args.size_mb, args.package, target_name,
                                 args.fragment, BUILD / f"sd-{fs}.img")

    extracted = bootloader_extract(sd_image, target_name)
    matches = extracted["data"] == package
    print(f"bootloader extraction: fs={extracted['fs']} "
          f"first_cluster={extracted['first_cluster']} "
          f"clusters={extracted['clusters']} runs={extracted['runs']} "
          f"size={len(extracted['data'])} sha256={extracted['sha256'][:16]} "
          f"matches_package={matches}")
    if not matches:
        raise SystemExit("bootloader extraction does not match the packaged file")

    payload = build_payload()
    packed = (args.rtc_mode & 0xFF) << 16
    fault_word = ((args.sd_fault_mode & 0xF)
                | ((args.sd_fault_param & 0xFFF) << 4)
                | ((args.fault_flags & 0xFF) << 16))
    rom = assemble_boot_rom(payload, sd_image, packed, args.key_script,
                            fault_word=fault_word)
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_bytes(rom)
    print(f"{args.out}: {len(rom)} bytes, SHA-256 {hashlib.sha256(rom).hexdigest()}")

    if args.capture:
        capture_rom(args.out, args.capture, args.settle)


if __name__ == "__main__":
    main()
