# Satoru (Merkin's Mix)

Game Boy / Game Boy Color emulator PogoShell plugin. Upstream is
Excalica's Satoru; this tree is Merkin's Mix with the PogoShell and
flash-cart adaptations.

## Build

    source work/offline/devkitpro/devkitarm.sh   # from the pogo.gba root
    make -C satoru VARIANT=ezflash               # EZ-Flash family
    make -C satoru VARIANT=supercard             # SuperCard family (SLOW_ROM_CART=1)
    make -C satoru VARIANT=ezflash RTCSUPPORT=0  # cart without a clock

Clean the matching variant before switching: `make -C satoru VARIANT=<v> clean`.

## DSSMM vendoring

DSSMM copies this directory over `third_party/satoru`; keep it drop-in:
self-contained build inputs, LF line endings, and no DSSMM-only edits
inside the tree. The contract and the full switch list are in the
pogo.gba repository's
[`docs/provenance/dssmm-vendoring.md`](https://github.com/voluptuary/pogo.gba/blob/main/docs/provenance/dssmm-vendoring.md).

The `ezflash`/`supercard` variants are the lane interface, and
`RTCSUPPORT=0` covers clockless carts. Stock EZ-Flash kernels and DSSMM
both run the same binaries; card behaviour is selected at runtime.
