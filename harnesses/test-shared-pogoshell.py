#!/usr/bin/env python3
"""Check all kernels against one offline FAT32 card and PogoShell ABI vectors."""
import json
import re
import shutil
import struct
import subprocess
import tempfile
from pathlib import Path, PurePosixPath


ROOT = Path(__file__).resolve().parents[1]
FIXTURE = ROOT / "harnesses/fixtures/shared-card.json"
SANITIZER_FLAGS = [
    "-fsanitize=address,undefined",
    "-fno-omit-frame-pointer",
    "-fno-pie",
    "-no-pie",
]
EZ_SOURCES = {
    "ezfomegade": ROOT / "ezfomegade/source/ezkernelnew.c",
    "ezfomega": ROOT / "ezfomega/source/ezkernelnew.c",
    "ezfblue": ROOT / "ezfblue/targets/blue/source/ezbluekernel.c",
}
FATFS_DIRS = {
    "ezfomegade": ROOT / "ezfomegade/source/ff15",
    "ezfomega": ROOT / "ezfomega/source/ff15",
    "ezfblue": ROOT / "ezfblue/targets/blue/source/ff15",
    "superfw": ROOT / "superfw/fatfs",
}


def run(command, *, cwd=ROOT, capture=False, binary=False):
    return subprocess.run(
        command,
        cwd=cwd,
        check=True,
        stdin=subprocess.DEVNULL,
        text=not binary,
        stdout=subprocess.PIPE if capture else None,
        stderr=subprocess.PIPE if capture else None,
        timeout=120,
    )


def c_literal(value):
    if not isinstance(value, str):
        raise AssertionError("C fixture strings must be text")
    try:
        value.encode("ascii")
    except UnicodeEncodeError as error:
        raise AssertionError("C fixture strings must be ASCII") from error
    if any(ord(character) < 0x20 for character in value):
        raise AssertionError("C fixture strings must not contain controls")
    return json.dumps(value)


def validate_manifest(manifest):
    if manifest.get("format") != "FAT32":
        raise AssertionError("The common test card must remain FAT32")
    size_mib = manifest.get("size_mib")
    if not isinstance(size_mib, int) or not 32 <= size_mib <= 128:
        raise AssertionError("The test card size must be between 32 and 128 MiB")
    files = manifest.get("files")
    if not isinstance(files, list) or not files or len(files) > 128:
        raise AssertionError("The card fixture must contain 1 to 128 files")

    image_size = size_mib * 1024 * 1024
    total_size = 0
    paths = set()
    for item in files:
        path = item.get("path")
        size = item.get("size")
        seed = item.get("seed")
        c_literal(path)
        parts = PurePosixPath(path).parts
        if not path.startswith("/") or ".." in parts:
            raise AssertionError(f"Fixture path must be rooted and bounded: {path}")
        if not re.fullmatch(r"[A-Za-z0-9_./ -]+", path):
            raise AssertionError(f"Fixture path has unsupported characters: {path}")
        if not isinstance(size, int) or not 1 <= size <= image_size:
            raise AssertionError(f"Invalid fixture size for {path}")
        if not isinstance(seed, int) or not 0 <= seed <= 255:
            raise AssertionError(f"Invalid fixture seed for {path}")
        key = path.casefold()
        if key in paths:
            raise AssertionError(f"Duplicate case-insensitive fixture path: {path}")
        paths.add(key)
        total_size += size
    if total_size > image_size:
        raise AssertionError("Fixture payloads exceed the test card capacity")

    cases = manifest.get("resolution_cases")
    if not isinstance(cases, list) or not cases or len(cases) > 128:
        raise AssertionError("The resolver fixture must contain 1 to 128 cases")
    for case in cases:
        filename = case.get("filename")
        c_literal(filename)
        if not re.fullmatch(r"[A-Za-z0-9_. -]+", filename):
            raise AssertionError(f"Invalid resolver filename: {filename}")
        plugin = case.get("plugin")
        if plugin is not None:
            c_literal(plugin)
            if plugin.casefold() not in paths:
                raise AssertionError(f"Resolver plugin is absent from card fixture: {plugin}")
        expected_type = case.get("type", case.get("builtin_type", 255))
        if not isinstance(expected_type, int) or not 0 <= expected_type <= 255:
            raise AssertionError(f"Invalid resolver type for {filename}")
        for key in ("ez_type", "ez_builtin_type"):
            if key in case and (not isinstance(case[key], int)
                                or not 0 <= case[key] <= 255):
                raise AssertionError(f"Invalid resolver {key} for {filename}")

    vector = manifest.get("abi_vector")
    if not isinstance(vector, dict):
        raise AssertionError("Missing PogoShell ABI vector")
    for key in ("plugin", "game"):
        c_literal(vector.get(key))
    for key in ("plugin_size", "game_size"):
        value = vector.get(key)
        if not isinstance(value, int) or not 0 <= value <= image_size:
            raise AssertionError(f"Invalid PogoShell ABI {key}")


def extract_function(source, name):
    declaration = re.compile(
        rf"(?m)^[ \t]*(?:static[ \t]+)?"
        rf"(?:[A-Za-z_][A-Za-z_0-9]*[ \t*]+)+"
        rf"(?:IWRAM_CODE[ \t]+)?{re.escape(name)}[ \t]*\("
    )
    for match in declaration.finditer(source):
        brace = source.find("{", match.end())
        semicolon = source.find(";", match.end())
        if brace < 0 or (semicolon >= 0 and semicolon < brace):
            continue
        depth = 0
        index = brace
        state = "code"
        while index < len(source):
            char = source[index]
            following = source[index + 1] if index + 1 < len(source) else ""
            if state == "code":
                if char == "/" and following == "/":
                    state = "line-comment"
                    index += 1
                elif char == "/" and following == "*":
                    state = "block-comment"
                    index += 1
                elif char == '"':
                    state = "string"
                elif char == "'":
                    state = "character"
                elif char == "{":
                    depth += 1
                elif char == "}":
                    depth -= 1
                    if depth == 0:
                        return source[match.start():index + 1]
            elif state == "line-comment":
                if char == "\n":
                    state = "code"
            elif state == "block-comment":
                if char == "*" and following == "/":
                    state = "code"
                    index += 1
            elif state in ("string", "character"):
                if char == "\\":
                    index += 1
                elif (state == "string" and char == '"') or (
                    state == "character" and char == "'"
                ):
                    state = "code"
            index += 1
    raise AssertionError(f"Could not extract production function {name}")


def fixture_bytes(item):
    return bytes((index * 29 + item["seed"]) & 0xFF for index in range(item["size"]))


def build_card(manifest, directory):
    for tool in ("mkfs.vfat", "mmd", "mcopy"):
        if shutil.which(tool) is None:
            raise RuntimeError(f"Required offline tool is missing: {tool}")
    validate_manifest(manifest)

    image = directory / "shared-card.img"
    with image.open("wb") as stream:
        stream.truncate(manifest["size_mib"] * 1024 * 1024)
    run(["mkfs.vfat", "-F", "32", "-n", "DSSMMTEST", str(image)])
    for path in ("SYSTEM", "SYSTEM/PLUG", "ROMS"):
        run(["mmd", "-i", str(image), f"::{path}"])

    payload_root = directory / "payloads"
    payload_root.mkdir()
    expected = {}
    for index, item in enumerate(manifest["files"]):
        payload = fixture_bytes(item)
        source = payload_root / f"payload-{index:02}.bin"
        source.write_bytes(payload)
        run(["mcopy", "-i", str(image), str(source), f"::{item['path']}"])
        extracted = payload_root / f"extracted-{index:02}.bin"
        run(["mcopy", "-i", str(image), f"::{item['path']}", str(extracted)])
        if extracted.read_bytes() != payload:
            raise AssertionError(f"Card image content mismatch: {item['path']}")
        expected[item["path"].casefold()] = item
    return image, expected


def compile_and_run(name, source, directory, extra_sources=(), includes=()):
    c_file = directory / f"{name}.c"
    executable = directory / name
    c_file.write_text(source, encoding="utf-8")
    command = [
        "gcc",
        "-std=c99",
        "-O2",
        *SANITIZER_FLAGS,
        "-Wall",
        "-Wextra",
        "-Werror",
        *(f"-I{path}" for path in includes),
        str(c_file),
        *(str(path) for path in extra_sources),
        "-o",
        str(executable),
    ]
    run(command)
    return executable


def card_test_c(manifest):
    rows = ",\n".join(
        f'    {{{c_literal(item["path"])}, {item["size"]}, {item["seed"]}}}'
        for item in manifest["files"]
    )
    return f"""
typedef struct {{
    const char *path;
    uint32_t size;
    uint32_t seed;
}} FixtureFile;
static const FixtureFile fixture_files[] = {{
{rows}
}};
static FILE *card_image;
static LBA_t card_sectors;
DSTATUS disk_initialize(BYTE drive) {{
    return drive == 0 ? 0 : STA_NOINIT;
}}
DSTATUS disk_status(BYTE drive) {{
    return drive == 0 ? 0 : STA_NOINIT;
}}
DRESULT disk_read(BYTE drive, BYTE *buffer, LBA_t sector, UINT count) {{
    if (drive != 0 || !count || sector > card_sectors ||
        count > card_sectors - sector) return RES_PARERR;
    if (fseek(card_image, (long)sector * 512, SEEK_SET) != 0) return RES_ERROR;
    return fread(buffer, 512, count, card_image) == count ? RES_OK : RES_ERROR;
}}
DRESULT disk_write(BYTE drive, const BYTE *buffer, LBA_t sector, UINT count) {{
    (void)buffer;
    (void)sector;
    (void)count;
    return drive == 0 ? RES_WRPRT : RES_PARERR;
}}
DRESULT disk_ioctl(BYTE drive, BYTE command, void *buffer) {{
    if (drive != 0) return RES_PARERR;
    switch (command) {{
    case CTRL_SYNC: return RES_OK;
    case GET_SECTOR_COUNT: *(LBA_t *)buffer = card_sectors; return RES_OK;
    case GET_SECTOR_SIZE: *(WORD *)buffer = 512; return RES_OK;
    case GET_BLOCK_SIZE: *(DWORD *)buffer = 1; return RES_OK;
    default: return RES_PARERR;
    }}
}}
DWORD get_fattime(void) {{ return 0; }}
static int verify_fixture_files(void) {{
    for (unsigned i = 0; i < sizeof(fixture_files) / sizeof(fixture_files[0]); ++i) {{
        const FixtureFile *expected = &fixture_files[i];
        FILINFO info;
        FIL file;
        if (f_stat(expected->path, &info) != FR_OK || info.fsize != expected->size)
            return 0;
        if (f_open(&file, expected->path, FA_READ) != FR_OK) return 0;
        BYTE buffer[1024];
        uint32_t offset = 0;
        while (offset < expected->size) {{
            UINT requested = expected->size - offset < sizeof(buffer)
                ? (UINT)(expected->size - offset) : sizeof(buffer);
            UINT received = 0;
            if (f_read(&file, buffer, requested, &received) != FR_OK ||
                received != requested) {{
                f_close(&file);
                return 0;
            }}
            for (UINT j = 0; j < received; ++j)
                if (buffer[j] != (BYTE)(((offset + j) * 29 + expected->seed) & 0xFF)) {{
                    f_close(&file);
                    return 0;
                }}
            offset += received;
        }}
        if (f_close(&file) != FR_OK) return 0;
    }}
    return 1;
}}
static int mount_fixture(const char *path) {{
    card_image = fopen(path, "rb");
    if (!card_image || fseek(card_image, 0, SEEK_END) != 0) return 0;
    long length = ftell(card_image);
    if (length <= 0 || length % 512 != 0) return 0;
    card_sectors = (LBA_t)(length / 512);
    rewind(card_image);
    static FATFS filesystem;
    return f_mount(&filesystem, "0:", 1) == FR_OK && verify_fixture_files();
}}
"""


def compile_fatfs_harness(name, source, fatfs_dir, directory, includes=(),
                          extra_sources=()):
    c_file = directory / f"{name}.c"
    executable = directory / name
    c_file.write_text(source, encoding="utf-8")
    objects = []
    for source_path in (fatfs_dir / "ff.c", fatfs_dir / "ffunicode.c"):
        object_path = directory / f"{name}-{source_path.stem}.o"
        run([
            "gcc", "-std=c99", "-O2", *SANITIZER_FLAGS,
            "-w", f"-I{fatfs_dir}",
            "-c", str(source_path), "-o", str(object_path),
        ])
        objects.append(object_path)
    for source_path in extra_sources:
        object_path = directory / f"{name}-{source_path.stem}.o"
        run([
            "gcc", "-std=c99", "-O2", *SANITIZER_FLAGS,
            "-w", f"-I{fatfs_dir}", *(f"-I{path}" for path in includes),
            "-c", str(source_path), "-o", str(object_path),
        ])
        objects.append(object_path)
    harness_object = directory / f"{name}-harness.o"
    include_flags = [f"-I{fatfs_dir}", *(f"-I{path}" for path in includes)]
    run([
        "gcc", "-std=c99", "-O2", *SANITIZER_FLAGS,
        "-Wall", "-Wextra", "-Werror",
        *include_flags, "-c", str(c_file), "-o", str(harness_object),
    ])
    run([
        "gcc", *SANITIZER_FLAGS, str(harness_object),
        *(str(path) for path in objects), "-o", str(executable),
    ])
    return executable


def test_ez_resolver(name, source_path, manifest, image, directory):
    source = source_path.read_text(encoding="utf-8", errors="replace")
    function = extract_function(source, "Check_file_type")
    cases = manifest["resolution_cases"]
    case_rows = ",\n".join(
        f'    {c_literal(case["filename"])}' for case in cases
    )
    harness = f"""
#include "ff.h"
#include "diskio.h"
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <strings.h>
typedef uint32_t u32;
char plugin[256] = {{0}};
{card_test_c(manifest)}
{function}
int main(int argc, char **argv) {{
    if (argc != 2 || !mount_fixture(argv[1])) return 2;
    const char *names[] = {{
{case_rows}
    }};
    for (unsigned i = 0; i < sizeof(names) / sizeof(names[0]); ++i) {{
        memset(plugin, 0, sizeof(plugin));
        u32 type = Check_file_type((TCHAR *)names[i]);
        if (memchr(plugin, 0, sizeof(plugin)) == NULL) return 3;
        printf("%u\\t%s\\n", type, plugin);
    }}
    return 0;
}}
"""
    executable = compile_fatfs_harness(
        f"{name}-resolver", harness, FATFS_DIRS[name], directory
    )
    lines = run([str(executable), str(image)], capture=True).stdout.splitlines()
    if len(lines) != len(cases):
        raise AssertionError(f"{name}: resolver returned an incomplete result")
    for case, line in zip(cases, lines):
        returned_type, returned_path = line.split("\t", 1)
        # Seeded PLUG files must take priority over EZ built-ins, matching the
        # lane launch contract. Other cases assert the built-in when no PLUG
        # candidate exists.
        ez_builtin = "ez_builtin_type" in case or "ez_type" in case
        expected_type = case.get(
            "ez_type", case.get("ez_builtin_type",
                                case.get("type", case.get("builtin_type", 255)))
        )
        if int(returned_type) != expected_type:
            raise AssertionError(
                f"{name}: {case['filename']} returned type {returned_type}, "
                f"expected {expected_type}"
            )
        if ("plugin" in case and not ez_builtin
                and returned_path.casefold() != case["plugin"].casefold()):
            raise AssertionError(
                f"{name}: {case['filename']} chose {returned_path}, "
                f"expected {case['plugin']}"
            )


def test_superfw_resolver(manifest, image, directory):
    emu = (ROOT / "superfw/src/emu.c").read_text(encoding="utf-8")
    util = (ROOT / "superfw/src/util.c").read_text(encoding="utf-8")
    functions = "\n".join(
        extract_function(source, name)
        for source, name in (
            (util, "find_extension"),
            (emu, "pogo_plugin_extension"),
            (emu, "find_pogo_plugin"),
        )
    )
    cases = manifest["resolution_cases"]
    case_rows = ",\n".join(
        f'    {c_literal(case["filename"])}' for case in cases
    )
    harness = f"""
#include "ff.h"
#include "diskio.h"
#include "pogo_plugin.h"
#include <stdio.h>
#include <stdbool.h>
#include <string.h>
#include <strings.h>
#define AM_DIR 0x10
#define EMULATORS_PATH "/SYSTEM/PLUG/"
{card_test_c(manifest)}
{functions}
int main(int argc, char **argv) {{
    if (argc != 2 || !mount_fixture(argv[1])) return 2;
    const char *names[] = {{
{case_rows}
    }};
    for (unsigned i = 0; i < sizeof(names) / sizeof(names[0]); ++i) {{
        char path[64] = {{0}};
        bool found = find_pogo_plugin(names[i], path);
        printf("%u\\t%s\\n", (unsigned)found, path);
    }}
    return 0;
}}
"""
    executable = compile_fatfs_harness(
        "superfw-resolver", harness, FATFS_DIRS["superfw"], directory,
        includes=(ROOT / "superfw/src",),
        extra_sources=(ROOT / "superfw/src/pogo_plugin.c",),
    )
    lines = run([str(executable), str(image)], capture=True).stdout.splitlines()
    if len(lines) != len(cases):
        raise AssertionError("SuperFW resolver returned an incomplete result")
    for case, line in zip(cases, lines):
        found, path = line.split("\t", 1)
        expected_found = "plugin" in case
        if bool(int(found)) != expected_found:
            raise AssertionError(
                f"SuperFW: {case['filename']} found={found}, "
                f"expected {expected_found}"
            )
        if expected_found and path.casefold() != case["plugin"].casefold():
            raise AssertionError(
                f"SuperFW: {case['filename']} chose {path}, "
                f"expected {case['plugin']}"
            )


def short_name(path):
    name = PurePosixPath(path).name
    encoded = name.encode("ascii")
    if len(encoded) <= 31:
        return encoded
    dot = encoded.rfind(b".")
    extension = encoded[dot:] if dot >= 0 else b""
    if len(extension) > 31:
        return extension[:31]
    return encoded[:31 - len(extension)] + extension


def expected_abi(vector):
    plugin_size = vector["plugin_size"]
    game_size = vector["game_size"]
    plugin_offset = (plugin_size + 3) & ~3
    table_offset = (plugin_offset + game_size + 32767) & ~32767
    command = short_name(vector["plugin"])
    full_path = vector["game"].encode("ascii")
    filename_full = vector["game"].rsplit("/", 1)[-1].encode("ascii")
    game_address = 0x08000000 + plugin_offset

    ram = bytearray(96)
    struct.pack_into("<4I", ram, 0, game_size, game_address, 0xFAB0BABE, 2)
    filename_room = 96 - (16 + len(b"/" + command + b"\0/")) - 1
    filename = filename_full[:min(47, filename_room)]
    arguments = b"/" + command + b"\0/" + filename + b"\0"
    ram[16:16 + len(arguments)] = arguments
    # The second argument keeps up to 47 UTF-8 bytes; the third string
    # receives the full path in the remaining 96-byte ABI block.
    third_start = 16 + len(arguments)
    room = 96 - third_start
    path_bytes = full_path[:max(0, room - 1)]
    if room > 1:
        ram[third_start:third_start + len(path_bytes)] = path_bytes

    table = bytearray(88)
    struct.pack_into("<II", table, 0, 0xFAB0BABE, 0x80000050)
    table[8:40] = command.ljust(32, b"\0")
    struct.pack_into(
        "<II",
        table,
        40,
        plugin_offset,
        (-(table_offset + 8)) & 0xFFFFFFFF,
    )
    legacy_file_field = (filename + b"\0" + path_bytes + b"\0")[:32]
    table[48:80] = legacy_file_field.ljust(32, b"\0")
    struct.pack_into(
        "<II",
        table,
        80,
        game_size,
        (plugin_offset - (table_offset + 8)) & 0xFFFFFFFF,
    )
    return bytes(ram + table)


def test_ez_abi(name, source_path, vector, directory):
    source = source_path.read_text(encoding="utf-8", errors="replace")
    converter = extract_function(source, "Launcher_GbkToUtf8Bounded")
    function = extract_function(source, "make_pogoshell_arguments")
    plugin_offset = (vector["plugin_size"] + 3) & ~3
    table_offset = (plugin_offset + vector["game_size"] + 32767) & ~32767
    harness = f"""
#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#ifndef MAP_FIXED_NOREPLACE
#error "MAP_FIXED_NOREPLACE is required to avoid clobbering host mappings"
#endif
typedef uint32_t u32;
typedef uint16_t WCHAR;
typedef char TCHAR;
#define IWRAM_CODE
WCHAR ff_oem2uni(WCHAR oem, uint16_t cp) {{ (void)oem; (void)cp; return 0; }}
{converter}
unsigned char pReadCache[256];
unsigned char cartridge[65536];
unsigned char *PSRAMBase_S98 = cartridge;
void dmaCopy(const void *source, void *destination, unsigned size) {{
    memcpy(destination, source, size);
}}
{function}
int main(int argc, char **argv) {{
    if (argc != 3) return 2;
    void *requested = (void *)0x0203f000;
    void *mapped = mmap(requested, 0x1000,
        PROT_READ | PROT_WRITE,
        MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
    if (mapped == MAP_FAILED || mapped != requested) return 3;
    const char *plugin_base = strrchr(argv[1], '/');
    const char *game_base = strrchr(argv[2], '/');
    plugin_base = plugin_base ? plugin_base + 1 : argv[1];
    game_base = game_base ? game_base + 1 : argv[2];
    make_pogoshell_arguments((TCHAR *)plugin_base, (TCHAR *)game_base, (TCHAR *)argv[2],
        {plugin_offset}, {vector["game_size"]}, {table_offset}, {table_offset});
    if (fwrite((void *)0x0203fbf8, 1, 96, stdout) != 96) return 4;
    if (fwrite(cartridge + {table_offset}, 1, 88, stdout) != 88) return 5;
    return 0;
}}
"""
    executable = compile_and_run(f"{name}-abi", harness, directory)
    result = run(
        [str(executable), vector["plugin"], vector["game"]],
        capture=True,
        binary=True,
    )
    return result.stdout


def test_superfw_abi(vector, directory):
    source = f"""
#include <stdio.h>
#include <stdint.h>
#include "pogo_plugin.h"
int main(void) {{
    uint32_t ram[24], table[22], file_offset, table_offset;
    if (!pogo_layout({vector["plugin_size"]}, {vector["game_size"]},
                     &file_offset, &table_offset)) return 2;
    pogo_arguments(ram, table, {c_literal(vector["plugin"])},
                   {c_literal(vector["game"])},
                   file_offset, {vector["game_size"]}, table_offset);
    if (fwrite(ram, 1, 96, stdout) != 96) return 3;
    if (fwrite(table, 1, 88, stdout) != 88) return 4;
    return 0;
}}
"""
    executable = compile_and_run(
        "superfw-abi",
        source,
        directory,
        extra_sources=(ROOT / "superfw/src/pogo_plugin.c",),
        includes=(ROOT / "superfw/src",),
    )
    return run([str(executable)], capture=True, binary=True).stdout


def main():
    manifest = json.loads(FIXTURE.read_text(encoding="utf-8"))
    validate_manifest(manifest)
    with tempfile.TemporaryDirectory(prefix="dssmm-shared-card-") as work:
        directory = Path(work)
        image, _ = build_card(manifest, directory)
        for name, source in EZ_SOURCES.items():
            test_ez_resolver(name, source, manifest, image, directory)
        test_superfw_resolver(manifest, image, directory)

        vector = manifest["abi_vector"]
        expected = expected_abi(vector)
        actual = test_superfw_abi(vector, directory)
        if actual != expected:
            raise AssertionError("SuperFW PogoShell arguments differ from the shared ABI")

        for name, source_path in EZ_SOURCES.items():
            actual = test_ez_abi(name, source_path, vector, directory)
            if actual != expected:
                raise AssertionError(
                    f"{name} PogoShell arguments differ from the shared ABI"
                )
        print(
            "Shared FAT32 card paths and PogoShell ABI vectors passed for "
            "DE, OMEGA, BLUE, and SuperFW."
        )
        print(f"Verified one {manifest['size_mib']} MiB FAT32 image: {image.name}")


if __name__ == "__main__":
    main()
