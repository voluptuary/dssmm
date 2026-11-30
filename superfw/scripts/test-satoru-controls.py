#!/usr/bin/env python3
"""Exercise the DSSMM controls in Satoru's libmGBA harness."""
import argparse
from pathlib import Path
import sys
import tempfile

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("harness", type=Path, help="Satoru tools/gbtest directory after build.sh")
parser.add_argument("image", type=Path, help="Satoru .gba, with the game appended if --game is omitted")
parser.add_argument("elf", type=Path, help="Matching Satoru .elf")
parser.add_argument("--game", type=Path, help="GB or GBC ROM to append to the standalone image")
args = parser.parse_args()
sys.path.insert(0, str(args.harness.resolve()))
from harness import Harness, Satoru, symbols

LEFT, DOWN, A, B, SELECT, START, L, R = 32, 128, 1, 2, 4, 8, 512, 256

with tempfile.TemporaryDirectory(prefix="satoru-controls-") as folder:
    image = Path(folder) / "cart.gba"
    image.write_bytes(args.image.read_bytes() + (args.game.read_bytes() if args.game else b""))
    syms = symbols(args.elf)
    h = Harness(image)

    def keys(held, frames=8):
        h.cmd(f"keys {held:x}")
        h.frames(frames)

    def mode():
        return h.read(syms["stretchmode"], 1)[0]

    def selection():
        return int.from_bytes(h.read(syms["main_ui_selection"], 4), "little", signed=True)

    try:
        game = Satoru(h, syms)
        h.frames(150)
        assert game.gb_frame() > 20 and selection() == -1 and mode() == 0
        keys(L)
        assert mode() == 0
        keys(0, 60)
        assert mode() == 1

        # Chords may start with a shoulder held alone. Releasing their second
        # button first must not turn the tail of the chord into a solo tap.
        for chord in (START, SELECT):
            keys(R)
            keys(R | chord)
            keys(R)
            keys(0, 90)
            assert mode() == 1, f"R+{chord} turned fullscreen off"
        keys(L)
        keys(L | LEFT)
        keys(L)
        keys(0, 60)
        assert mode() == 2, "L+Left did not retain the expected aspect-ratio mode"

        for first in (L, R, 0):
            keys(first)
            keys(L | R, 65)
            if first:
                keys((L | R) ^ first)
            keys(0, 40)
            assert selection() == 0, "L+R did not open the menu"
            keys(DOWN)
            keys(0)
            assert selection() == 1, "text menu did not navigate by row"
            if not first:
                keys(DOWN)
                keys(0)
                assert selection() == 2
                keys(A, 65)
                assert h.u32(syms["ui_x"]) & 0x100, "A did not open Display"
                keys(0)
                keys(B)
                keys(0, 65)
                assert selection() == 2 and not (h.u32(syms["ui_x"]) & 0x100)
            keys(B)
            keys(0, 90)
            assert selection() == -1 and mode() == 2

        keys(R)
        keys(R | A)
        keys(R)
        keys(0, 60)
        assert mode() == 2
        keys(R)
        assert mode() == 2
        keys(0, 60)
        assert mode() == 0
        for chord in (START, SELECT):
            keys(L)
            keys(L | chord)
            keys(L)
            keys(0, 60)
            assert selection() == -1 and mode() == 0
    finally:
        h.close()

print(f"{args.game or args.image}: GB execution, text-menu navigation, and solo/chord controls passed")
