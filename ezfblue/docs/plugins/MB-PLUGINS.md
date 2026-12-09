# .mb plugin support (wrap-load regression fix)

FluBBa-format `.mb` plugins (e.g. PCEAdvance's `pce.mb`,
310,044 bytes) are RAM images loaded by copying the file into
EWRAM at `0x02000000` and jumping to base. Images larger than
256 KiB are **wrap-loaded**: the copy runs past the EWRAM mirror
boundary and the entry stub lands at EWRAM base by design. This
was the pre-hardening kernel behaviour and how these files were
authored to be loaded.

The Nov-2026 plugin-handoff hardening added a 261,624-byte
(`0x3FBF8`) acceptance gate in `LoadEMU2PSRAM`
(`KernelPluginPayloadValid` mode 2) and the same bound in
`Blue_BootHandoff` (its copy loop was already unbounded), which rejects legitimate wrap-designed `.mb`
images (owner-reported: `pce.mb` 310,044 bytes → "File error"
popup on stock 8.4.3, while the same file launches on SuperFW via
its bundled PCEAdvance). The gate is now `0x80000` (twice EWRAM)
in `kernel_boot_policy.h` and in the handoff compare, restoring
wrap-load semantics with a sanity bound; `.mbz` (mode 4,
BIOS-decompressed) keeps the stricter decompressed-size limit.

Verification: `tests/test-kernel-boot-host.py` executes the linked
`Blue_BootHandoff` (its copy loop was already unbounded) under Unicorn including a 310,044-byte wrap case
(EWRAM mirror modelled); the native-launch fixture gained
`pce-plugin` (.gba, 47,964 B) and `pce-mb-plugin` (.mb,
310,044 B) cases reaching the bootmode-2/3 handoffs, and
`tests/test-blue-boot.py` executes the linked handoff including
a 310,044-byte wrap case (EWRAM mirror modelled). Full
`make verify-ezfblue` passes. Software evidence only.
