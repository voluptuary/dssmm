#!/usr/bin/env python3
"""Build AIR with an mGBA SD bridge and a bounded test-only write overlay."""
import argparse
from pathlib import Path
import struct
import subprocess

from air_theme import apply_theme
from package_air import ASSET_OFFSET, ASSET_SIZE, assemble, with_info_logos
from verify_air_payload import validate


ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build-mgba"
CARD_OFFSET = 0x400000
ROM_LIMIT = 0x2000000
SECTOR = 512
WRAPS = (
    "disk_initialize disk_status disk_read disk_write SD_Disable Set_RTC_status "
    "Check_FW_update rtc_enable rtc_disenable rtc_gettime DrawHZText12 Read_SET_info Save_SET_info Read_sav_info "
    "Check_NOR_flash f_mount f_open f_rename f_chdir Check_cheat_file scanKeys keysDown keysUp keysDownRepeat keysHeld"
).split()


def build_kernel(build_dir=None):
    dirs = ("source", "source/ff16")
    sources = sorted(p.name for directory in dirs for p in (ROOT / directory).glob("*.c"))
    output = (build_dir or BUILD) / "air-mgba-payload"
    subprocess.run([
        "make", "AIR_MGBA_FIXTURE=1", "BUILD=build-mgba", "TARGET=air-mgba-payload", f"OUTPUT={output}",
        "SOURCES=source source/ff16 tests",
        "CFILES=" + " ".join(sources + ["air-sd-mgba.c"]),
        "LDFLAGS=-g -mthumb -mthumb-interwork -Wl,-Map,air-mgba.map "
        + " ".join("-Wl,--wrap=" + symbol for symbol in WRAPS),
    ], cwd=ROOT, check=True)
    return output.with_suffix(".gba").read_bytes()


def write_thumbnail(path, pixel, width=120, transparent=False, transparent_point=(1, 10)):
    pixels = bytearray(struct.pack("<H", pixel) * (width * 80))
    if transparent:
        x, y = transparent_point
        struct.pack_into("<HH", pixels, 2 * (y * width + x), 0, 0)
    marker = b"DST1" if transparent else bytes(4)
    header = struct.pack("<2sI4sI", b"BM", 54 + len(pixels), marker, 54)
    header += struct.pack("<IiiHHIIiiII", 40, width, -80, 1, 16, 0, len(pixels), 0, 0, 0, 0)
    path.write_bytes(header + pixels)



def make_gb_test_rom(path):
    """Minimal DMG cartridge (SuperFW preview style): LCD on, BGP set."""
    logo = bytes.fromhex(
        'CE ED 66 66 CC 0D 00 0B 03 73 00 83 00 0C 00 0D 00 08 11 1F 88 89 00 0E '
        'DC CC 6E E6 DD DD D9 99 BB BB 67 63 6E 0E EC CC DD DC 99 9F BB B9 33 3E')
    assert len(logo) == 48
    rom = bytearray(32768)
    rom[0x100:0x104] = bytes.fromhex('c3500100')
    rom[0x104:0x134] = logo
    rom[0x134:0x143] = b'DSSMM TEST'.ljust(15, b' ')
    code = bytearray.fromhex('f33100d0afe04021008006083eaa223ecc220520f7afe042e0433ee4e047')
    code += bytes.fromhex('3e91e04018fe')
    rom[0x150:0x150 + len(code)] = code
    checksum = 0
    for v in rom[0x134:0x14d]:
        checksum = (checksum - v - 1) & 255
    rom[0x14d] = checksum
    struct.pack_into('>H', rom, 0x14e, (sum(rom[:0x14e]) + sum(rom[0x150:])) & 65535)
    path.write_bytes(bytes(rom))


def make_nes_test_rom(path):
    """Minimal iNES cartridge: solid tile-1 background, infinite loop."""
    prg = bytearray(16384)
    chr_data = bytearray(8192)
    chr_data[16:24] = b'\xff' * 8  # tile 1: solid pattern row bits
    code = bytearray()
    code += bytes.fromhex('78d8a2ff9a')  # SEI CLD LDX#$FF TXS
    for _ in range(2):
        code += bytes.fromhex('2c022010fb')  # BIT $2002 BPL -5 (wait vblank)
    code += bytes.fromhex('a93f8d0620a9008d0620a90f8d0720a9308d0720')  # palette
    code += bytes.fromhex('a9208d0620a9008d0620')  # PPUADDR $2000
    for _ in range(4):
        code += bytes.fromhex('a200a9018d0720e8d0f8')  # fill 256 tile-1 bytes per pass
    code += bytes.fromhex('a9008d0020a91e8d0120')  # PPUCTRL=0, PPUMASK=bg on
    jmp = 0x8000 + len(code)
    code += bytes([0x4C, jmp & 0xFF, jmp >> 8])  # JMP self
    prg[0:len(code)] = code
    prg[0x3FFA:0x4000] = bytes([0, 0, 0, 0x80, 0, 0])  # vectors: RESET $8000
    header = b'NES\x1a' + bytes([1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0])
    path.write_bytes(header + bytes(prg) + bytes(chr_data))

def make_fixture_card(payload, card, box, favorites, empty_favorites=False,
                      nor_carousel_box=False, start_screen=False, saved_appearance=False,
                      boot_last_game=False, gb_test=False, nes_test=False, image_test=False,
                      a26_test=False, pce_test=False, gbavid_test=False,
                      s8gba_test=False, gbamp3_test=False, gbatxt_test=False,
                      carousel_motion=False, build_dir=None):
    # Copy the standard GBA header and give our synthetic ROM a distinct game
    # code. Its only instruction is a branch to itself.
    game = bytearray(payload[:0xc0])
    game[0xac:0xb0] = b"ARFX"
    game[0xbd] = (-sum(game[0xa0:0xbd]) - 0x19) & 0xff
    game += struct.pack("<I", 0xeafffffe)
    rom = BUILD / "AIRTEST.GBA"
    rom.write_bytes(game)
    legacy_rom = BUILD / "ZZLEGACY.GBA"
    game[0xac:0xb0] = b"ZBFX"
    game[0xbd] = (-sum(game[0xa0:0xbd]) - 0x19) & 0xff
    legacy_rom.write_bytes(game)
    plugin = BUILD / "nes.bin"
    plugin.write_bytes(b"AIR POGO" + bytes(249))
    nes = BUILD / "PROBE.NES"
    nes.write_bytes(b"NES\x1a\x01" + bytes(11 + 16384))
    recent = BUILD / "RECENT.TXT"
    recent.write_text("/ROMS/PROBE.NES\n/AIRTEST.GBA\n", encoding="ascii")
    favorite = BUILD / "FAVOURITE.TXT"
    favorite.write_text("" if empty_favorites else "/ROMS/PROBE.NES\n", encoding="ascii")
    with card.open("wb") as file:
        file.truncate(64 * 1024 * 1024)
    subprocess.run(["mkfs.fat", "-F", "32", str(card)], check=True)
    subprocess.run(["mmd", "-i", str(card), "::/SYSTEM", "::/SYSTEM/PLUG", "::/ROMS",
                    "::/SYSTEM/IMGS", "::/SYSTEM/IMGS/ROMS", "::/SYSTEM/IMGS/A", "::/SYSTEM/IMGS/A/R",
                    "::/IMGS", "::/IMGS/Z", "::/IMGS/Z/B", "::/SYSTEM/IMGS2",
                    "::/SYSTEM/IMGS2/ROMS", "::/SYSTEM/IMGS2/A", "::/SYSTEM/IMGS2/A/R",
                    "::/SYSTEM/IMGS2/Z", "::/SYSTEM/IMGS2/Z/B"], check=True)
    # Exceed the browser display field so ROM lookup uses the short alias.
    mirror_title = "Z Mirrored Game " + "Artwork " * 14 + "Title"
    mirrored = BUILD / "mirror.bmp"
    fallback = BUILD / "fallback.bmp"
    legacy = BUILD / "legacy.bmp"
    malformed = BUILD / "malformed.bmp"
    write_thumbnail(mirrored, 0x031a)
    write_thumbnail(fallback, 0x5615, transparent=carousel_motion,
                    transparent_point=(100, 53))
    write_thumbnail(legacy, 0x1703)
    malformed.write_bytes(b"BM" + bytes(54 + 120 * 80 - 2))
    for local, dest in (
        (rom, "::/"), (plugin, "::/SYSTEM/PLUG/"), (nes, "::/ROMS/"),
        (nes, "::/ROMS/AARDVARK.NES"), (recent, "::/SYSTEM/"),
        (rom, f"::/ROMS/{mirror_title}.GBA"), (rom, "::/ROMS/ZZFALL.GBA"),
        (mirrored, f"::/SYSTEM/IMGS/ROMS/{mirror_title}.bmp"),
        (malformed, "::/SYSTEM/IMGS/ROMS/ZZFALL.bmp"),
        (fallback, "::/SYSTEM/IMGS/A/R/ARFX.bmp"), (legacy_rom, "::/ROMS/"),
        (legacy, "::/IMGS/Z/B/ZBFX.bmp"),
    ):
        subprocess.run(["mcopy", "-i", str(card), str(local), dest], check=True)
    if gb_test:
        plugin = card.parent / "satoru.gba"
        subprocess.run(["bash", str(ROOT / "scripts/build-satoru.sh"), "ezflash", str(plugin)], check=True)
        subprocess.run(["mcopy", "-i", str(card), str(plugin), "::/SYSTEM/PLUG/gb.gba"], check=True)
        gb_rom = BUILD / "gb-test.gb"
        make_gb_test_rom(gb_rom)
        subprocess.run(["mcopy", "-i", str(card), str(gb_rom), "::/ROMS/TEST.GB"], check=True)
    if nes_test:
        subprocess.run(["mdel", "-i", str(card), "::/SYSTEM/PLUG/nes.bin"], check=True)
        nes_rom = BUILD / "nes-test.nes"
        make_nes_test_rom(nes_rom)
        subprocess.run(["mcopy", "-i", str(card), str(nes_rom), "::/ROMS/TEST.NES"], check=True)
    if a26_test:
        # No PLUG/a26.* is seeded: the launch must use the built-in player.
        a26_rom = BUILD / "a26-test.a26"
        a26_rom.write_bytes(b"AIR A26" + bytes(8192 - 7))
        subprocess.run(["mcopy", "-i", str(card), str(a26_rom), "::/ROMS/TEST.A26"], check=True)
    if image_test:
        # No PLUG/jpg.* is seeded: the launch must use the built-in viewer.
        # Content is a JPEG-magic placeholder of a known size; the fixture
        # asserts the PogoShell argument block, not decoded pixels.
        jpg = BUILD / "image-test.jpg"
        jpg.write_bytes(b"\xff\xd8\xff\xe0" + bytes(12345 - 4))
        subprocess.run(["mcopy", "-i", str(card), str(jpg), "::/ROMS/TEST.JPG"], check=True)
    if pce_test:
        # No PLUG/pce.* is seeded: the launch must use the built-in player.
        pce_rom = BUILD / "pce-test.pce"
        pce_rom.write_bytes(b"AIR PCE" + bytes(8192 - 7))
        subprocess.run(["mcopy", "-i", str(card), str(pce_rom), "::/ROMS/TEST.PCE"], check=True)
    if gbavid_test:
        # No PLUG/agv.* is seeded: the launch must use the built-in player.
        agv = BUILD / "gbavid-test.agv"
        agv.write_bytes(b"AGV!" + bytes(12345 - 4))
        subprocess.run(["mcopy", "-i", str(card), str(agv), "::/ROMS/TEST.AGV"], check=True)
    if s8gba_test:
        # No PLUG/sms.* is seeded: the launch must use the built-in player.
        sms_rom = BUILD / "s8gba-test.sms"
        sms_rom.write_bytes(b"AIR SMS" + bytes(16384 - 7))
        subprocess.run(["mcopy", "-i", str(card), str(sms_rom), "::/ROMS/TEST.SMS"], check=True)
    if gbamp3_test:
        # No PLUG/mp3.* is seeded: the launch must use the built-in player.
        # Content is an ID3-magic placeholder of a known size; the fixture
        # asserts the PogoShell argument block, not decoded audio.
        mp3 = BUILD / "gbamp3-test.mp3"
        mp3.write_bytes(b"ID3" + bytes(12345 - 3))
        subprocess.run(["mcopy", "-i", str(card), str(mp3), "::/ROMS/TEST.MP3"], check=True)
    if gbatxt_test:
        # No PLUG/txt.* is seeded: the launch must use the built-in player.
        # Content is a GBAtxt placeholder of a known size; the fixture
        # asserts the PogoShell argument block, not decoded text.
        txt = BUILD / "gbatxt-test.txt"
        txt.write_bytes(b"GBTX" + bytes(12345 - 4))
        subprocess.run(["mcopy", "-i", str(card), str(txt), "::/ROMS/TEST.TXT"], check=True)
    if favorites:
        subprocess.run(["mcopy", "-i", str(card), str(favorite),
                        "::/SYSTEM/FAVOURITE.TXT"], check=True)

    settings = BUILD / "SETTINGS.TXT"
    preferences = "Boot to = Start\n" if start_screen else "Boot to = Last game\n" if boot_last_game else "Boot to = SD\n"
    if not saved_appearance:
        preferences += "Theme = Dark\nColour = Purple\n" if start_screen else "Theme = Light\nColour = Default\n"
    preferences += "# keep this comment\nClock format = 24h\nHide system files = Off\n"
    if box:
        preferences += " Thumbnails = Box ; comment\n"
    settings.write_bytes(preferences.replace("\n", "\r\n").encode("ascii"))
    subprocess.run(["mcopy", "-i", str(card), str(settings), "::/SYSTEM/"], check=True)

    if box:
        title_probe = BUILD / "title-probe.bmp"
        legacy_box = BUILD / "legacy-box.bmp"
        write_thumbnail(title_probe, 0x6194)
        write_thumbnail(mirrored, 0x29b4, width=80)
        write_thumbnail(fallback, 0x544a, width=80)
        write_thumbnail(legacy_box, 0x6194, width=80)
        probe = BUILD / "probe.bmp"
        write_thumbnail(probe, 0x2710, width=80, transparent=True)
        for local, dest in (
            (probe, "::/SYSTEM/IMGS2/ROMS/PROBE.bmp"),
            (title_probe, "::/SYSTEM/IMGS/ROMS/PROBE.bmp"),
            (mirrored, f"::/SYSTEM/IMGS2/ROMS/{mirror_title}.bmp"),
            (fallback, "::/SYSTEM/IMGS2/A/R/ARFX.bmp"),
        ):
            subprocess.run(["mcopy", "-i", str(card), str(local), dest], check=True)
        if nor_carousel_box:
            subprocess.run(["mcopy", "-i", str(card), str(legacy_box),
                            "::/SYSTEM/IMGS2/Z/B/ZBFX.bmp"], check=True)


def embed_card(rom, card, automated):
    size = card.stat().st_size
    if not size or size % SECTOR or size // SECTOR > 0xffffffff:
        raise ValueError("SD image must contain whole 512-byte sectors")
    if len(rom) > CARD_OFFSET - 16:
        raise ValueError("AIR emulator ROM overlaps the SD image metadata")
    # The GBA ROM window is 32 MiB. Reconstruct the unused zero-filled tail
    # in the sector bridge so ordinary larger FAT images can still be used.
    limit = ROM_LIMIT - CARD_OFFSET
    with card.open("rb") as stream:
        data = stream.read(limit)
        while chunk := stream.read(1024 * 1024):
            if chunk.strip(b"\0"):
                raise ValueError("nonzero SD image data exceeds the mGBA fixture's ROM window")
    sectors = (len(data.rstrip(b"\0")) + SECTOR - 1) // SECTOR
    metadata = struct.pack("<4sIII", b"SAIR", size // SECTOR, sectors, automated)
    return rom.ljust(CARD_OFFSET - len(metadata), b"\0") + metadata + data[:sectors * SECTOR]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sd-image", type=Path, help="use an existing image instead of building the fixture")
    parser.add_argument("--payload", type=Path, default=None,
                        help="reuse an already-built kernel payload instead of rebuilding (test script builds once)")
    parser.add_argument("--out-dir", type=Path, default=None,
                        help="per-run output directory for fixture ROM/card (parallel fixture runs)")
    parser.add_argument("--assets", type=Path, help="use a verified stock or custom image.bin instead of synthetic assets")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--box", action="store_true", help="seed shared Box artwork settings and assets")
    mode.add_argument("--saved-title", action="store_true", help="boot a saved Title override on a shared Box card")
    mode.add_argument("--carousel", action="store_true", help="replay AIR's SD carousel with mirrored artwork")
    mode.add_argument("--carousel-box", action="store_true", help="replay the Box-art AIR carousel")
    mode.add_argument("--nor-carousel", action="store_true", help="replay GBA-code artwork in the AIR NOR carousel")
    mode.add_argument("--nor-carousel-box", action="store_true", help="replay Box artwork in the AIR NOR carousel")
    mode.add_argument("--nor-list-title", action="store_true", help="verify Title artwork in the AIR NOR list")
    mode.add_argument("--nor-list-box", action="store_true", help="verify Box artwork in the AIR NOR list")
    mode.add_argument("--carousel-motion", action="store_true", help="verify animated SD artwork transitions")
    mode.add_argument("--start-screen", action="store_true", help="verify Start navigation and runtime appearance")
    mode.add_argument("--start-screen-saved", action="store_true", help="restore a saved Light/Pale Blue appearance")
    mode.add_argument("--interface-settings", action="store_true", help="exercise Interface preview, cancel and save")
    mode.add_argument("--plugin-launch", action="store_true", help="verify PogoShell plugin launch arguments")
    mode.add_argument("--boot-last-game", action="store_true", help="verify Boot to Last game selection")
    mode.add_argument("--quickstart-launch", action="store_true", help="verify held-hotkey quick launch")
    mode.add_argument("--gb-test", action="store_true", help="verify GB launch into the external Satoru plugin")
    mode.add_argument("--nes-test", action="store_true", help="verify NES launch into the built-in PocketNES plugin")
    mode.add_argument("--image-test", action="store_true", help="verify JPG launch into the built-in image viewer plugin")
    mode.add_argument("--a26-test", action="store_true", help="verify A26 launch into the built-in Atari 2600 plugin")
    mode.add_argument("--pce-test", action="store_true", help="verify PCE launch into the built-in PCEAdvance plugin")
    mode.add_argument("--gbavid-test", action="store_true", help="verify AGV launch into the built-in GBAvid plugin")
    mode.add_argument("--s8gba-test", action="store_true", help="verify SMS launch into the built-in S8GBA plugin")
    mode.add_argument("--gbamp3-test", action="store_true", help="verify MP3 launch into the built-in GBAmp3 plugin")
    mode.add_argument("--gbatxt-test", action="store_true", help="verify TXT launch into the built-in GBAtxt plugin")
    parser.add_argument("--favorites", action="store_true", help="seed and replay a Favorites selection")
    parser.add_argument("--favorites-write", action="store_true",
                        help="remove a Favorite through the writable SD fixture")
    parser.add_argument("--favorites-add", action="store_true",
                        help="add a Favorite through the writable SD fixture")
    parser.add_argument("--scenario", type=int, default=None,
                        help="override the fixture scenario (test-only showcase capture)")
    args = parser.parse_args()
    out_dir = args.out_dir or BUILD
    out_dir.mkdir(parents=True, exist_ok=True)
    payload = args.payload.read_bytes() if args.payload else build_kernel(out_dir if args.out_dir else None)
    validate(payload)
    if args.assets:
        rom = assemble(payload, args.assets.read_bytes())
    else:
        assets = bytearray(ASSET_SIZE)
        struct.pack_into("<H", assets, 0x94410, 0x7fff)  # text
        rom = payload.ljust(ASSET_OFFSET, b"\0") + with_info_logos(apply_theme(assets))
    card = args.sd_image
    if card is None:
        card = out_dir / "fixture-sd.img"
        favorites = args.favorites or args.favorites_write or args.favorites_add
        make_fixture_card(payload, card, args.box or args.saved_title or args.carousel_box or
                          args.nor_carousel_box or args.nor_list_box, favorites,
                          args.favorites_add, args.nor_carousel_box or args.nor_list_box,
                          args.start_screen or args.start_screen_saved or args.interface_settings,
                          args.start_screen_saved, args.boot_last_game,
                          args.gb_test, args.nes_test, args.image_test, args.a26_test,
                          args.pce_test, args.gbavid_test, args.s8gba_test,
                          args.gbamp3_test, args.gbatxt_test, args.carousel_motion,
                          build_dir=out_dir)
    output = out_dir / "air-sd-fixture.gba"
    scenario = args.scenario if args.scenario is not None else (0 if args.sd_image else (
        32 if args.gbatxt_test else 31 if args.gbamp3_test else 30 if args.s8gba_test else 29 if args.gbavid_test else 28 if args.pce_test else 27 if args.a26_test else 26 if args.image_test else 25 if args.nes_test else 24 if args.gb_test else
        23 if args.quickstart_launch else
        22 if args.boot_last_game else
        21 if args.plugin_launch else
        16 if args.interface_settings else 15 if args.start_screen_saved else 14 if args.start_screen else
        13 if args.nor_list_box else 12 if args.nor_list_title else
        11 if args.carousel_motion else
        10 if args.nor_carousel_box else 9 if args.nor_carousel else
        8 if args.carousel_box else 7 if args.carousel else
        6 if args.favorites_add else 5 if args.favorites_write else
        4 if args.favorites else 3 if args.saved_title else 2 if args.box else 1))
    output.write_bytes(embed_card(rom, card, scenario))
    print(output)


if __name__ == "__main__":
    main()
