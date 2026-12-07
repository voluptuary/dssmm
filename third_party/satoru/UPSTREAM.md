# Satoru vendored source

This directory contains the build inputs from
[voluptuary/pogo.gba](https://github.com/voluptuary/pogo.gba) at tag
`v0.99-rc1` (commit `92bfc8e63df55085760c49048a11f01f4e8abd27`), directory
`satoru/`:

- `Makefile`
- `src/`
- `LICENSE` (GNU GPL v2)

That tree is Merkin's Mix of Excalica's Satoru v0.99-rc1 (upstream credits
to FluBBa, Dwedit, and others are in the pogo.gba release notes and
`LICENSES/THIRD_PARTY_NOTICES.md` in the v0.99-rc1 download). It supersedes
the previous direct Excalica vendoring (commit
`5dc935226636a009af70a1350a05e32f67a52cfe`): the DSSMM menu/loader
adaptations that used to live in per-lane `scripts/satoru-dssmm.patch`
files are already merged in this tree, so lanes now build it unpatched
with `VARIANT=ezflash` (EZ-Flash family: DE/Original OMEGA/BLUE/AIR) or
`VARIANT=supercard` (SuperCard family, defines `SLOW_ROM_CART=1`).

DSSMM does not fetch Satoru during a build. Each kernel lane's
`scripts/build-satoru.sh` copies this tree to a temporary directory and
builds the requested variant locally with devkitARM. Generated `.elf`,
`.gba` and build directories are never committed. Vendor history is a
squashed copy (the pogo.gba repository history is the upstream record);
this note is the provenance record for the import.
