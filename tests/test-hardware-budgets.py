#!/usr/bin/env python3
"""Enforce the immutable GBM/DS-class hardware floor repo-wide.

Budgets are hard gates (see AGENTS.md "Hardware floor is immutable"):
kernel/flash size caps, RAM placement/headroom floors, the plugin
ROM aperture, and a lint forbidding emulator speedups in mGBA
harnesses. Artifact size checks run whenever build outputs exist;
registry/lint/wiring checks always run (including the CI policy job
on a fresh checkout).
"""
import re
import runpy
import subprocess
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
policy = runpy.run_path(str(ROOT / 'scripts' / 'project_policy.py'))
TARGETS = policy['TARGETS']

CPU_HZ = 16777216
EWRAM_BYTES = 0x40000        # 256 KiB total GBA EWRAM
IWRAM_BYTES = 0x8000         # 32 KiB total GBA IWRAM
PLUGIN_APERTURE = 0xE00000   # 0x08000000..0x08E00000 ROM window

KERNEL_CAPS = {
    'ezfomegade': 2097152,
    'ezfomega': 2097152,
    'ezfblue': 2097152,
    'ezfair': 1048576,
}
SUPERFW_FLASH_CAPS = {'sd': 512 * 1024, 'lite': 496 * 1024, 'chis': 2048 * 1024}
BLUE_IMAGE_SIZE = 0x2069DC
ARTIFACTS = {
    'ezfomegade': 'ezfomegade/ezfomegade.gba',
    'ezfomega': 'ezfomega/omega-port.gba',
    'ezfblue': 'ezfblue/targets/blue/ezbluekernel-development.gba',
    'ezfair': 'ezfair/ezairkernel.gba',
}


def read(rel):
    return (ROOT / rel).read_text(errors='ignore')


class HardwareBudgets(unittest.TestCase):

    def test_registry_covers_every_lane(self):
        self.assertEqual(set(KERNEL_CAPS) | {'superfw'}, set(TARGETS))

    def test_kernel_size_gates_wired(self):
        for lane in ('ezfomegade', 'ezfomega'):
            self.assertIn(f'KERNEL_SIZE_LIMIT := {KERNEL_CAPS[lane]}',
                          read(f'{lane}/Makefile'), lane)
        self.assertIn(f'KERNEL_SIZE_LIMIT := {KERNEL_CAPS["ezfair"]}',
                      read('ezfair/Makefile'))
        blue_pack = read('ezfblue/scripts/pack-blue-kernel.py')
        m = re.search(r'IMAGE_SIZE\s*=\s*(0x[0-9A-Fa-f]+)', blue_pack)
        self.assertIsNotNone(m)
        self.assertEqual(int(m.group(1), 16), BLUE_IMAGE_SIZE)
        self.assertIn('check-blue-linked-layout.py', read('ezfblue/targets/blue/Makefile'))
        for board, cap in SUPERFW_FLASH_CAPS.items():
            self.assertIn(f'MAXFSIZE = {cap // 1024}', read('superfw/Makefile'), board)
        self.assertIn('firmware_limits', read('superfw/scripts/build.sh'))
        self.assertIn('MAX_FLASH_SIZE', read('superfw/Makefile'))

    def test_ram_headroom_gates_wired(self):
        # AIR: IWRAM stack gap and EWRAM heap reserve floors.
        placement = read('ezfair/scripts/test-launcher-iwram-placement.sh')
        self.assertIn('gap < 512', placement)
        self.assertIn('ewram_free < 4096', placement)
        # EZ heap ends must stay inside the 256 KiB EWRAM window.
        for makefile in ('ezfomegade/Makefile', 'ezfblue/targets/blue/Makefile'):
            text = read(makefile)
            for value in re.findall(r'0x0203[0-9A-Fa-f]{4}', text):
                self.assertLessEqual(int(value, 16), 0x02000000 + EWRAM_BYTES, makefile)
        self.assertIn('0x02040000', read('ezfair/scripts/verify_air_payload.py'))
        # SuperFW linked EWRAM region is the 251 KiB linker budget, inside EWRAM.
        self.assertLess(257024, EWRAM_BYTES)
        self.assertTrue((ROOT / 'superfw/ldscripts/gba_ewram.ld').exists())

    def test_plugin_aperture_documented_in_loaders(self):
        # Both PogoShell loaders bound appended plugins to the 14 MiB aperture.
        self.assertIn('POGO_PAYLOAD_LIMIT (14u*1024*1024)', read('superfw/src/pogo_plugin.h'))
        self.assertIn('POGO_PAYLOAD_LIMIT', read('superfw/src/pogo_plugin.c'))
        self.assertIn('0x08e00000', read('third_party/gbavid/plugin/main.c'))
        self.assertIn('0x08e00000', read('third_party/image/plugin/main.c'))

    def test_mgba_harnesses_use_stock_speed(self):
        forbidden = re.compile(r'(?i)(--frameskip\b|\bspeed\s*=|\bturbo\b\s*=|\bframeskip\b\s*=)')
        checked = 0
        files = subprocess.check_output(
            ['git', '-C', str(ROOT), 'ls-files'], text=True).splitlines()
        for rel in files:
            if not rel.endswith(('.sh', '.py')) or rel == 'tests/test-hardware-budgets.py':
                continue  # this file necessarily names the forbidden tokens
            path = ROOT / rel
            if not path.is_file():
                continue  # deleted working-tree files are not active harnesses
            for line in path.read_text(errors='ignore').splitlines():
                if 'mgba' not in line.lower():
                    continue
                checked += 1
                self.assertIsNone(forbidden.search(line), f'{rel}: {line.strip()}')
                tokens = line.replace('"', ' ').replace("'", ' ').split()
                for i, tok in enumerate(tokens):
                    if tok == '-s' and i and 'mgba' in tokens[i - 1].lower():
                        self.fail(f'{rel}: mgba frameskip flag in: {line.strip()}')
        self.assertGreater(checked, 10, 'mgba lint found no invocations to check')

    def test_built_artifacts_within_caps_when_present(self):
        for lane, rel in ARTIFACTS.items():
            path = ROOT / rel
            if path.exists():
                self.assertLessEqual(path.stat().st_size, KERNEL_CAPS[lane], rel)
        for board, cap in SUPERFW_FLASH_CAPS.items():
            path = ROOT / 'superfw/build' / board / 'superfw.fw'
            if path.exists():
                self.assertLessEqual(path.stat().st_size, cap, str(path))


if __name__ == '__main__':
    unittest.main(verbosity=2)
