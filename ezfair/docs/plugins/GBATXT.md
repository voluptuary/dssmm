# GBAtxt text editor (.txt/.md) — PLUG staging on AIR

AIR does not bundle GBAtxt: the kernel image sits within
10,504 bytes of its 1 MiB cap, with no room for the 30,588-byte
LZ77 payload (the same boundary that keeps NGPGBA PLUG-only).
The same plugin ships built-in on DE, Original OMEGA and
SuperFW-Chis.

Stage `txt.gba` (GBAtxt v1.0.1 from
[voluptuary/pogo.gba](https://github.com/voluptuary/pogo.gba)
`current/txt.gba`, or built from the vendored tree in
`third_party/gbatxt` by another lane's
`scripts/build-gbatxt.sh`) in `/SYSTEM/PLUG`: the kernel
resolves `txt`/`md` extensions through `/SYSTEM/PLUG` before
built-ins, so `.txt` and `.md` files launch the editor
directly with the selected file staged. Editor behaviour
(controls, undo, 128 KiB cap, SRAM-persisted Options via the
kernel save stage) is the plugin's; see
`third_party/gbatxt/README.md`. No AIR hardware qualification
is implied (owner has no AIR hardware).
