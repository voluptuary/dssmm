"""Exercise byte-exact AIR image editing without the upstream binary."""
import argparse
import hashlib
import json
from pathlib import Path
import random
import re
import struct
import sys
import tempfile
import unittest
from unittest.mock import patch

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))

import air_theme
import image_bin_tool as tool
import package_air


class ImageBin(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name)
        self.upstream = self.root / "upstream.bin"
        self.edits = self.root / "edits"
        self.output = self.root / "output.bin"
        self.original = random.Random(41).randbytes(tool.ASSET_SIZE)
        self.upstream.write_bytes(self.original)
        pins = patch.multiple(
            package_air,
            UPSTREAM_IMAGE_SHA256=hashlib.sha256(self.original).hexdigest(),
            LX16_SHA256=hashlib.sha256(self.original[tool.LX16_OFFSET:]).hexdigest(),
        )
        pins.start()
        self.addCleanup(pins.stop)

    def extract(self):
        tool.cmd_extract(argparse.Namespace(image=None, upstream=self.upstream, out=self.edits))

    def rebuild(self):
        tool.cmd_build(argparse.Namespace(dir=self.edits, upstream=self.upstream, out=self.output))

    def test_layout_matches_kernel(self):
        header = (ROOT / "source/ez_define.h").read_text(encoding="latin1")
        offsets = dict(re.findall(r"#define\s+gImage_(\w+)\s+\(void\*\)(0x[0-9a-fA-F]+)", header))
        regions = {region["name"]: region["offset"] for region in tool.REGIONS}
        # The stock header leaves the help_reserved slot undefined; the
        # DSSMM kernel names it gImage_SD_HORZ for the horizontal carousel.
        regions["SD_HORZ"] = regions["help_reserved"]
        # The vertical carousel background likewise lives in the HELP slot.
        regions["SD_VERT"] = regions["HELP"]
        for name, offset in offsets.items():
            self.assertEqual(regions[name], int(offset, 16) - 0x08100000, name)
        self.assertIn("SD", offsets)
        self.assertIn("RECENTLY", offsets)
        color_offsets = dict(re.findall(
            r"#define\s+(gl_color_\w+)\s+(?:AirAppearance_Selection)?"
            r"\(\*\(u16\*\)(0x[0-9a-fA-F]+)\)", header
        ))
        for name, offset in tool.COLOR_NAMES:
            self.assertEqual(offset, int(color_offsets[name], 16) - 0x08100000, name)
        self.assertEqual(regions["LX16"], tool.LX16_OFFSET)
        lx16_offset = re.search(r"LX16_newomega_top_bin_address\s+\(void\*\)(0x[0-9a-fA-F]+)", header)
        lx16_size = re.search(r"LX16_newomega_top_bin_size\s+(0x[0-9a-fA-F]+)", header)
        self.assertEqual(tool.LX16_OFFSET, int(lx16_offset[1], 16) - 0x08100000)
        self.assertEqual(tool.LX16_SIZE, int(lx16_size[1], 16))


    def test_every_bundled_asset_decodes_for_rendering(self):
        """Every region of the shipped (themed) image must read and decode."""
        asset = package_air.LOCAL_UPSTREAM
        if not asset.is_file():
            self.skipTest("pinned upstream image.bin not present")
        upstream = asset.read_bytes()
        self.assertEqual(len(upstream), tool.ASSET_SIZE)
        tail = hashlib.sha256(upstream[tool.LX16_OFFSET:]).hexdigest()
        for label, data in (("upstream", upstream), ("themed", air_theme.apply_theme(upstream))):
            with patch.multiple(package_air, LX16_SHA256=tail):
                tool.verify_image(data)  # layout, region dimensions and LX16/FPGA tail
            for region in tool.REGIONS:
                chunk = data[region["offset"]:region["offset"] + region["size"]]
                self.assertEqual(len(chunk), region["size"], f'{label}/{region["name"]} short read')
                if region["kind"] == "image":
                    image = tool.decode_image(chunk, region["w"], region["h"])
                    self.assertEqual(image.size, (region["w"], region["h"]),
                                     f'{label}/{region["name"]} decoded size')
            for name, offset in tool.COLOR_NAMES:
                value = struct.unpack_from("<H", data, offset)[0]
                self.assertNotEqual(value, 0xFFFF, f'{label}/{name} is erased')

    def test_png_and_color_round_trip_preserve_other_bytes(self):
        self.extract()
        self.rebuild()
        self.assertEqual(self.original, self.output.read_bytes())
        self.assertEqual(self.original, self.upstream.read_bytes())

        with Image.open(self.edits / "SD.png") as source:
            image = source.copy()
        image.putpixel((0, 0), (255, 0, 0))
        image.save(self.edits / "SD.png")
        colors_path = self.edits / "colors.json"
        colors = json.loads(colors_path.read_text())
        colors["gl_color_text"]["bgr555"] = "0x1234"
        colors_path.write_text(json.dumps(colors))
        # The exported tail is informational. Rebuild always uses the pin.
        (self.edits / "LX16.bin").write_bytes(b"ignored")

        self.rebuild()
        expected = bytearray(self.original)
        offset = 0x2A490
        original_word = struct.unpack_from("<H", expected, offset)[0]
        struct.pack_into("<H", expected, offset, (original_word & 0x8000) | 31)
        struct.pack_into("<H", expected, 0x94410, 0x1234)
        self.assertEqual(expected, self.output.read_bytes())
        self.assertEqual(self.original, self.upstream.read_bytes())

        Image.new("RGB", (1, 1)).save(self.edits / "SD.png")
        with self.assertRaisesRegex(ValueError, "dimensions"):
            self.rebuild()
        self.assertEqual(expected, self.output.read_bytes())
        self.assertEqual(self.original, self.upstream.read_bytes())

    def test_theme_preserves_opaque_regions_and_rejects_bad_tail(self):
        themed = air_theme.apply_theme(self.original)
        tool.verify_image(themed)
        self.assertEqual(themed, air_theme.apply_theme(self.original))
        theme_regions = {"splash", "NOR", "SD", "SET", "HELP", "RECENTLY", "MENU", "colors", "help_reserved"}
        for region in tool.REGIONS:
            start = region["offset"]
            end = start + region["size"]
            if region["name"] in theme_regions:
                self.assertNotEqual(themed[start:end], self.original[start:end])
            else:
                self.assertEqual(themed[start:end], self.original[start:end])
        bad = bytearray(themed)
        bad[tool.LX16_OFFSET] ^= 1
        with self.assertRaisesRegex(ValueError, "LX16/FPGA"):
            tool.verify_image(bad)

    def test_themed_splash_matches_committed_artwork(self):
        # Pins the owner-supplied splash (images/SPLASH.png, copied from
        # docs/media/SPLASH-DSSMM.png) as converted into AIR's splash region.
        splash = next(region for region in tool.REGIONS if region["name"] == "splash")
        start = splash["offset"]
        pixels = air_theme.apply_theme(self.original)[start:start + splash["size"]]
        self.assertEqual(hashlib.sha256(pixels).hexdigest(),
                         "014885bf8aae6291898a1235c9173771fc24322ffcfac366335e5d9277b6d637")


if __name__ == "__main__":
    unittest.main()
