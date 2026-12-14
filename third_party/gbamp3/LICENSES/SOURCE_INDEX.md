# Source Index

This directory is the root source index for the `pogo.gba` repository. Source
code is publicly available in this Git repository; this file maps the major
source locations.

## Repository-maintained source

| Path | Description |
|---|---|
| `2600gba/` | Atari 2600 GBA plugin source, build files, and notices. |
| `scripts/` | Build, test, harness, image, and release scripts. |
| `tests/` | Test fixtures and test sources. |
| `harnesses/` | Harness code, card profiles, and local harness tooling. |
| `docs/` | Documentation and provenance records. |
| `reference/` | Reference metadata and catalog files. |
| `test-roms/` | Test ROM inputs used by harness/tests. |

## Third-party source included in tree

| Path | Description | License |
|---|---|---|
| `satoru/` | Satoru GBC emulator for GBA (Excalica) and local modifications. | GPL-2.0-or-later, see `satoru/LICENSE` and `THIRD_PARTY_NOTICES.md`. |
| `ngpgba/` | NGPGBA Neo Geo Pocket emulator for GBA (FluBBa) with its six FluBBaOfWard submodules vendored as subtrees. | No license file upstream as of import (GBA_Shared MIT); treated as GPL-2.0 pending verification — see `THIRD_PARTY_NOTICES.md`. |
| `pocketnes/` | PocketNES NES emulator for GBA (Dwedit), the PogoShell control plugin, with GamingFanboy365/pocketnes changes ported on top (subtree import, history preserved). | No license file upstream as of import; treated as GPL-2.0 per owner authorization — see `THIRD_PARTY_NOTICES.md`. |
| `satoru/src/minilzo.107/` | miniLZO compression library. | GPL-2.0+, see `satoru/src/minilzo.107/COPYING`. |
| `harnesses/third_party/dssmm/` | DSSMM harness components. | Apache-2.0, see `harnesses/third_party/dssmm/LICENSE`. |
| `harnesses/third_party/dssmm/superfw/` | SuperFW component bundled with DSSMM. | GPL-3.0, see `harnesses/third_party/dssmm/superfw/COPYING`. |
| `harnesses/third_party/mgba/` | mGBA test-harness dependency. | MPL-2.0, see `harnesses/third_party/mgba/LICENSE`. |

## Not source

| Path | Description |
|---|---|
| `vendor/offline/` | Pinned offline binaries/inputs; provenance documented in `docs/provenance/` and notices. |
| `work/` | Ignored local build/test artifacts. |
| `candidate/` | Release candidate binaries generated from source. |
| `build/` | Generated build outputs. |

For full licensing and attribution details, see `LICENSE` and
`THIRD_PARTY_NOTICES.md`.
