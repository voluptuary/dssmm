# GBAtxt text editor (.txt/.md)

The current development kernel embeds GBAtxt v1.0.2 from the vendored source in
`third_party/gbatxt` (pinned and licensed in `UPSTREAM.md`) as plugin type 15.
The published v8.5.0 AIR package (replaced in place on 2026-12-17) predates this
roll and bundles GBAtxt v1.0.1; the package is refreshed with this roll once the
lane checks pass.
The embedded LZ77 payload is 30,588 bytes. Space comes from representing
FatFs's sorted Unicode-to-GBK lookup table as a 16-bit index into its existing
GBK-to-Unicode table; an exhaustive table comparison found identical mappings.
This saves 43,738 bytes while retaining the reverse table sentinel required by
FatFs's fixed 16-step search.
The built kernel is 1,024,712 bytes, 23,864 bytes below AIR's 1 MiB asset
boundary. NGPGBA remains PLUG-only because it does not fit the remaining room.

AIR resolves `/SYSTEM/PLUG/txt.*` before the built-in, so a user plugin can
override `.txt` and `.md`. Without an override, selecting either extension
loads the embedded editor with the selected file staged through the
PogoShell launch ABI. Editor controls, undo, the 128 KiB cap and SRAM-persisted
Options are documented in `third_party/gbatxt/README.md`.

## Software verification

`make verify-ezfair` passes, including the SD/mGBA scenario 32 fixture. That
fixture enters through the production AIR menu and checks the GBAtxt command
and selected-file arguments in the PogoShell block. AIR hardware is unavailable
to the owner, so this is software evidence only.
