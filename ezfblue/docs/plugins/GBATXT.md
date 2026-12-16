# GBAtxt text editor (.txt/.md) — PLUG staging on BLUE

BLUE does not bundle GBAtxt: the compact payload sits within
5,912 bytes of the 2 MiB kernel cap (and the fused layout's
fixed asset offset), with no room for the 30,588-byte LZ77
payload. The same plugin ships built-in on DE, Original OMEGA
and SuperFW-Chis.

Stage `txt.gba` (GBAtxt v1.0.1 from
[voluptuary/pogo.gba](https://github.com/voluptuary/pogo.gba)
`current/txt.gba`, or built from the vendored tree in
`third_party/gbatxt` by another lane's
`scripts/build-gbatxt.sh`) in `/SYSTEM/PLUG`: the kernel probe
resolves `txt`/`md` extensions to PLUG plugins before any
built-in branch, so `.txt` and `.md` files launch the editor
directly with the selected file staged. Editor behaviour
(controls, undo, 128 KiB cap, SRAM-persisted Options via the
kernel save stage) is the plugin's; see
`third_party/gbatxt/README.md`.
