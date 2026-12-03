#!/usr/bin/env python3
"""Execute production 128KiB SRAM-conversion routines in a banked memory model."""
from pathlib import Path
import subprocess
import tempfile

from unicorn import Uc, UC_ARCH_ARM, UC_HOOK_MEM_WRITE, UC_MODE_THUMB
from unicorn.arm_const import (
    UC_ARM_REG_LR,
    UC_ARM_REG_R0,
    UC_ARM_REG_R1,
    UC_ARM_REG_R2,
    UC_ARM_REG_R3,
    UC_ARM_REG_SP,
)


ROOT = Path(__file__).resolve().parents[1]
LINK_BASE = 0x08000000
RETURN = 0x03001000
SRAM_BASE = 0x0E000000
SRAM_WINDOW = 64 * 1024
BANK_REGISTER = 0x09FFFFFE
ROUTINES = (
    "patch_flash_erase_device_sram128k",
    "patch_flash_erase_sector_sram128k",
    "patch_flash_write_sector_sram128k",
    "patch_flash_write_byte_sram128k",
    "patch_flash_read_sram128k",
)


def build_routines(directory: Path, board: str):
    elf = directory / f"{board}.elf"
    binary = directory / f"{board}.bin"
    command = [
        "arm-none-eabi-gcc", "-mcpu=arm7tdmi", "-mthumb", "-nostdlib",
        "-Wl,--build-id=none", f"-Wl,-Ttext={LINK_BASE:#x}",
        f"-Wl,-e,{ROUTINES[0]}",
    ]
    if board == "lite":
        command.append("-DSUPERCARD_LITE_IO")
    elif board == "chis":
        command.append("-DSUPERCHIS_IO")
    command += [str(ROOT / "src/patches.S"), "-o", str(elf)]
    subprocess.run(command, check=True, stdout=subprocess.DEVNULL)
    subprocess.run(
        ["arm-none-eabi-objcopy", "-O", "binary", "--only-section=.text",
         str(elf), str(binary)],
        check=True, stdout=subprocess.DEVNULL,
    )
    output = subprocess.run(
        ["arm-none-eabi-nm", "-n", "--defined-only", str(elf)],
        check=True, text=True, capture_output=True,
    ).stdout
    symbols = {
        fields[-1]: int(fields[0], 16) & ~1
        for line in output.splitlines()
        if len(fields := line.split()) >= 3 and fields[-1] in ROUTINES
    }
    return binary.read_bytes(), {
        name: symbols[name] - LINK_BASE for name in ROUTINES
    }


def check_board(image: bytes, offsets: dict[str, int], board: str) -> None:
    cpu = Uc(UC_ARCH_ARM, UC_MODE_THUMB)
    cpu.mem_map(LINK_BASE, 0x02000000)
    cpu.mem_write(LINK_BASE, image)
    cpu.mem_map(0x02000000, 0x40000)
    cpu.mem_map(0x03000000, 0x8000)
    cpu.mem_map(SRAM_BASE, 2 * SRAM_WINDOW)
    banks = [bytearray(SRAM_WINDOW), bytearray(SRAM_WINDOW)]
    selected_bank = 0
    out_of_window = []
    superchis = board == "chis"
    bank_bit = 3 if superchis else 2
    cpu.mem_write(SRAM_BASE, bytes(banks[0]))

    def observe_write(uc, access, address, size, value, user_data):
        nonlocal selected_bank
        if address == BANK_REGISTER:
            mode = value & 0xFFFF
            if mode in (0x70, 0x78, 0x01, 0x05):
                selected_bank = (mode >> bank_bit) & 1
                uc.mem_write(SRAM_BASE, bytes(banks[selected_bank]))
        elif SRAM_BASE <= address < SRAM_BASE + 2 * SRAM_WINDOW:
            offset = address - SRAM_BASE
            if offset >= SRAM_WINDOW:
                out_of_window.append(offset)
            else:
                banks[selected_bank][offset] = value & 0xFF

    cpu.hook_add(UC_HOOK_MEM_WRITE, observe_write)

    def run(name, *args):
        registers = (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3)
        for register, value in zip(registers, args):
            cpu.reg_write(register, value)
        cpu.reg_write(UC_ARM_REG_SP, 0x03007FE0)
        cpu.reg_write(UC_ARM_REG_LR, RETURN | 1)
        cpu.emu_start(LINK_BASE + offsets[name] | 1, RETURN, count=500_000)
        assert not out_of_window, (
            f"{name} wrote outside the mapped 64KiB SRAM window"
        )

    def fill(first: int, second: int) -> None:
        banks[0][:] = bytes([first]) * SRAM_WINDOW
        banks[1][:] = bytes([second]) * SRAM_WINDOW
        cpu.mem_write(SRAM_BASE, bytes(banks[0]))

    run(ROUTINES[0])
    assert banks[0] == b"\xFF" * SRAM_WINDOW
    assert banks[1] == b"\xFF" * SRAM_WINDOW

    fill(0x21, 0x42)
    for sector in range(32):
        before = (bytes(banks[0]), bytes(banks[1]))
        run(ROUTINES[1], sector)
        bank = sector // 16
        start = (sector % 16) * 4096
        expected = bytearray(before[bank])
        expected[start:start + 4096] = b"\xFF" * 4096
        assert banks[bank] == expected
        assert banks[1 - bank] == before[1 - bank]

    for sector in range(32):
        data = bytes((offset * 37 + sector * 53) & 0xFF
                     for offset in range(4096))
        cpu.mem_write(0x02010000, data)
        run(ROUTINES[2], sector, 0x02010000)
        bank = sector // 16
        start = (sector % 16) * 4096
        assert banks[bank][start:start + 4096] == data

        value = (0xA0 + sector) & 0xFF
        run(ROUTINES[3], sector, 0x321, value)
        assert banks[bank][start + 0x321] == value

        destination = 0x02012000
        run(ROUTINES[4], sector, 0, destination, 4096)
        expected = banks[bank][start:start + 4096]
        assert cpu.mem_read(destination, 4096) == expected

        run(ROUTINES[4], sector, 0x123, destination, 512)
        expected = banks[bank][start + 0x123:start + 0x123 + 512]
        assert cpu.mem_read(destination, 512) == expected


with tempfile.TemporaryDirectory() as temporary:
    temp = Path(temporary)
    for board in ("sd", "lite", "chis"):
        image, offsets = build_routines(temp, board)
        check_board(image, offsets, board)

print("Production 128KiB Flash routines pass all 32 sectors on SD, Lite and Chis mappings.")
