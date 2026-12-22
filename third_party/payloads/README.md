# Pinned plugin payloads

Generated plugin binaries kept as DSSMM build inputs, outside the vendored
plugin trees (pogo.gba no longer tracks generated payloads).

- `nes.gba` - PocketNES release binary, sha256
  `6ee9fbdf2f934ae66aa9a7803451f7515dcabb30f1b4c6291c42cca646beb502`.
- `pce.gba` - PCEAdvance release binary, sha256
  `8ba9407e58b193ae39e7893d14a18ffc58e623ba352d3dea49be8b34364a372d`.

Both were recovered byte-for-byte from this repository's history (the
pre-drop-in `third_party/pocketnes` and `third_party/pceadvance` trees) and
match the hashes the lane build scripts verify. They are staged, never
modified. The matching source trees live in `third_party/pocketnes` and
`third_party/pceadvance`.
