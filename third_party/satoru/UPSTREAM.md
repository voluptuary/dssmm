# Satoru vendored source

This directory contains the unmodified build inputs from
[Excalica/Satoru](https://github.com/Excalica/Satoru) at commit
`5dc935226636a009af70a1350a05e32f67a52cfe`:

- `Makefile`
- `src/`
- `LICENSE` (GNU GPL v2)

DSSMM does not fetch Satoru during a build. `scripts/build-satoru.sh` copies
this tree to a temporary directory, applies the project's
`scripts/satoru-dssmm.patch`, and builds the requested variant locally. The
patch and these sources together are the GPL corresponding source for the
bundled core.

Generated `.elf`, `.gba` and build directories are never committed.
