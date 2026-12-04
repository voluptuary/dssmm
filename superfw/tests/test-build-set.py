#!/usr/bin/env python3
"""Reject self-consistent packages with the wrong board or invalid boot metadata."""
import hashlib
from pathlib import Path
import struct
import sys
import unittest

scripts = Path(__file__).resolve().parents[1] / "scripts"
sys.path.insert(0, str(scripts))
from firmware_limits import check_image


def seal(image):
    image[0xE0:0xF0] = bytes(16)
    image[0xE0:0xF0] = hashlib.sha256(image).digest()[:16]
    return bytes(image)


def fixture():
    image = bytearray(512)
    struct.pack_into("<I", image, 0, 0xEA00002E)
    struct.pack_into("<I", image, 0xC0, 0xEA00000E)
    struct.pack_into("<I", image, 0xCC, len(image))
    image[0xB2] = 0x96
    image[0xBD] = (-sum(image[0xA0:0xBD]) - 0x19) & 255
    image[0xD0:0xD8] = b"LiteWRLD"
    image[0xF0:0x100] = b"SUPERFW~DAVIDGF\0"
    return image


class BuildSet(unittest.TestCase):
    def test_resealed_wrong_board(self):
        image = seal(fixture())
        self.assertEqual(check_image("lite", image)["firmware_bytes"], 512)
        for board in ("sd", "chis"):
            with self.assertRaisesRegex(ValueError, "wrong embedded board"):
                check_image(board, image)

    def test_resealed_bad_metadata(self):
        for offset, message in ((0xC0, "boot branch"), (0xCC, "embedded size"),
                                (0xD4, "firmware variant"), (0xF0, "magic")):
            with self.subTest(offset=offset):
                image = fixture()
                image[offset] ^= 0x80
                with self.assertRaisesRegex(ValueError, message):
                    check_image("lite", seal(image))

    def test_corrupt_payload(self):
        image = bytearray(seal(fixture()))
        image[-1] ^= 1
        with self.assertRaisesRegex(ValueError, "seal"):
            check_image("lite", bytes(image))


if __name__ == "__main__":
    unittest.main()
