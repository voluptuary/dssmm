#!/usr/bin/env python3
"""Check SuperFW release bundle parsing without a board build."""
from pathlib import Path
import runpy
import struct
import unittest
from unittest.mock import Mock, patch


SCRIPT = Path(__file__).resolve().parents[1] / "scripts/make-plug-bundle.py"
bundled_assets = runpy.run_path(str(SCRIPT))["bundled_assets"]


class BundledAssets(unittest.TestCase):
    def parse(self, tags):
        header = bytes(0xE0)
        directory = b"".join(struct.pack("<4sI4s", tag, 4, b"test") for tag in tags)
        image = Mock(spec=Path)
        image.read_bytes.return_value = header + directory
        symbols = {"_start": 0, "assets_start": len(header),
                   "assets_end": len(header) + len(directory)}
        with patch.dict(bundled_assets.__globals__, {"symbols": lambda _: symbols}):
            return bundled_assets(image, Path("firmware.elf"))

    def test_distinct_tags(self):
        self.assertEqual(self.parse([b"PCEA", b"GBTX"]), ("sd", {"PCEA": 4, "GBTX": 4}))

    def test_duplicate_tags(self):
        with self.assertRaisesRegex(SystemExit, "Invalid bundled asset directory"):
            self.parse([b"PCEA", b"PCEA"])

    def test_split_chis_directory(self):
        header = bytearray(0xE0)
        header[0xD0:0xD4] = b"Chis"
        prefix = struct.pack("<4sI4s", b"GCEM", 8, b"head")
        tail = b"tail" + struct.pack("<4sI4s", b"GBAV", 4, b"test")
        start = len(header) + len(prefix) + 16
        image = Mock(spec=Path)
        image.read_bytes.return_value = bytes(header) + prefix + bytes(16) + tail
        symbols = {"_start": 0, "satoru_prefix": len(header),
                   "satoru_prefix_end": len(header) + len(prefix),
                   "assets_start": start, "assets_end": start + len(tail)}
        with patch.dict(bundled_assets.__globals__, {"symbols": lambda _: symbols}):
            self.assertEqual(bundled_assets(image, Path("firmware.elf")),
                             ("chis", {"GCEM": 8, "GBAV": 4}))


if __name__ == "__main__":
    unittest.main()
