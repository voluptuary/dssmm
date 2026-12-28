#!/usr/bin/env python3
"""Focused tests for AIR GBA payload header and layout checks."""
import importlib.util
import hashlib
from pathlib import Path
import struct
import sys
import unittest
from unittest.mock import patch


ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location(
    "verify_air_payload", ROOT / "scripts/verify_air_payload.py"
)
CHECKER = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(CHECKER)
sys.path.insert(0, str(ROOT / "scripts"))
import package_air


def valid_payload():
    payload = bytearray(1024)
    struct.pack_into("<I", payload, 0, 0xEA00002E)
    payload[0xA0:0xAC] = b"ezairkernel\0"
    payload[0xAC:0xB0] = b"0000"
    payload[0xB0:0xB2] = b"00"
    payload[0xB2] = 0x96
    payload[0xBC] = 0
    payload[0xBD] = (-sum(payload[0xA0:0xBD]) - 0x19) & 0xFF
    payload[0xC0] = 0xEA
    return payload


class AirPayload(unittest.TestCase):
    def test_valid_rom_header_passes(self):
        result = CHECKER.validate(valid_payload())
        self.assertEqual("ezairkernel", result["title"])
        self.assertEqual(0xC0, result["entry_offset"])

    def test_truncated_and_unaligned_payloads_fail(self):
        with self.assertRaisesRegex(ValueError, "shorter"):
            CHECKER.validate(b"\0" * 100)
        with self.assertRaisesRegex(ValueError, "word-aligned"):
            CHECKER.validate(valid_payload()[:-1])

    def test_invalid_entry_opcode_and_target_fail(self):
        payload = valid_payload()
        struct.pack_into("<I", payload, 0, 0xE1A00000)
        with self.assertRaisesRegex(ValueError, "branch instruction"):
            CHECKER.validate(payload)
        struct.pack_into("<I", payload, 0, 0xEA7FFFFF)
        with self.assertRaisesRegex(ValueError, "outside"):
            CHECKER.validate(payload)

    def test_fixed_header_byte_and_checksum_fail_closed(self):
        payload = valid_payload()
        payload[0xB2] = 0
        with self.assertRaisesRegex(ValueError, "fixed header"):
            CHECKER.validate(payload)
        payload = valid_payload()
        payload[0xBD] ^= 1
        with self.assertRaisesRegex(ValueError, "checksum"):
            CHECKER.validate(payload)

    def test_non_printable_title_is_rejected(self):
        payload = valid_payload()
        payload[0xA0] = 0x01
        payload[0xBD] = (-sum(payload[0xA0:0xBD]) - 0x19) & 0xFF
        with self.assertRaisesRegex(ValueError, "title"):
            CHECKER.validate(payload)

    def test_payload_must_fit_before_fixed_assets(self):
        payload = valid_payload()
        payload.extend(b"\0" * (CHECKER.ASSET_OFFSET - len(payload)))
        CHECKER.validate(payload)
        with self.assertRaisesRegex(ValueError, "asset segment"):
            CHECKER.validate(payload + b"\0" * 4)

    def test_ewram_static_data_must_fit(self):
        self.assertEqual(0x1000, CHECKER.validate_ewram("__eheap_start B 203f000"))
        self.assertEqual(0, CHECKER.validate_ewram("__eheap_start B 2040000"))
        with self.assertRaisesRegex(ValueError, "outside EWRAM"):
            CHECKER.validate_ewram("__eheap_start B 2040628")
        with self.assertRaisesRegex(ValueError, "missing"):
            CHECKER.validate_ewram("__eheap_end A 2040000")

    def test_info_logo_slot_matches_themed_sources(self):
        logos = package_air.INFO_LOGO_FILE.read_bytes()
        self.assertEqual(6660, len(logos))
        self.assertEqual(b"EZL1", logos[:4])
        palette = struct.unpack("<256H", logos[4:516])
        media = ROOT.parent / "docs/media"
        for offset, name in ((516, "ez-flash.bmp"),
                             (516 + 128 * 24, "ez-flash-logo.bmp")):
            bmp = (media / name).read_bytes()
            width, height = struct.unpack_from("<ii", bmp, 18)
            bpp = struct.unpack_from("<H", bmp, 28)[0]
            data_offset = struct.unpack_from("<I", bmp, 10)[0]
            self.assertEqual((128, 24, 32), (width, height, bpp))
            expected = []
            for y in range(abs(height)):
                row = abs(height) - 1 - y if height > 0 else y
                start = data_offset + row * width * 4
                for x in range(width):
                    blue, green, red, _ = bmp[start + x * 4:start + x * 4 + 4]
                    expected.append((red >> 3) | ((green >> 3) << 5) |
                                    ((blue >> 3) << 10))
            pixels = logos[offset:offset + 128 * 24]
            self.assertEqual(expected, [palette[index] for index in pixels])

    def test_update_layout_and_asset_pin(self):
        payload = bytes(valid_payload())
        assets = bytearray(b"synthetic AIR assets".ljust(package_air.LX16_OFFSET + package_air.LX16_SIZE, b"\0"))
        lx = bytes(range(256)) * (package_air.LX16_SIZE // 256) + bytes(range(package_air.LX16_SIZE % 256))
        assets[package_air.LX16_OFFSET:package_air.LX16_OFFSET + package_air.LX16_SIZE] = lx
        assets = bytes(assets)
        with patch.multiple(package_air, ASSET_SIZE=len(assets),
                            LX16_SHA256=hashlib.sha256(lx).hexdigest()):
            update = package_air.assemble(payload, assets)
            self.assertEqual(payload, update[:len(payload)])
            self.assertEqual(bytes(CHECKER.ASSET_OFFSET - len(payload)),
                             update[len(payload):CHECKER.ASSET_OFFSET])
            bundled = update[CHECKER.ASSET_OFFSET:]
            start = package_air.INFO_LOGO_OFFSET
            logos = package_air.INFO_LOGO_FILE.read_bytes()
            end = start + len(logos)
            self.assertEqual(assets[:start], bundled[:start])
            self.assertEqual(logos, bundled[start:end])
            self.assertEqual(assets[end:], bundled[end:])
            # Custom UI with same LX16 tail is allowed.
            custom = bytearray(assets)
            custom[0] ^= 1
            custom_update = package_air.assemble(payload, bytes(custom))[CHECKER.ASSET_OFFSET:]
            self.assertEqual(bytes(custom[:start]), custom_update[:start])
            self.assertEqual(bundled[start:], custom_update[start:])
            # Wrong size or corrupted LX16 tail rejected.
            with self.assertRaisesRegex(ValueError, "size"):
                package_air.assemble(payload, assets + b"!")
            bad = bytearray(assets)
            bad[package_air.LX16_OFFSET] ^= 1
            with self.assertRaisesRegex(ValueError, "LX16/FPGA"):
                package_air.assemble(payload, bytes(bad))


if __name__ == "__main__":
    unittest.main()
