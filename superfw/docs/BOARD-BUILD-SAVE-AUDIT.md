# SuperFW board save and build audit

This audit distinguishes firmware-visible board behavior from physical
specifications. Host and ARM fixtures validate the software paths; they do not
qualify a cartridge.

## Firmware-visible differences

| Board | Build profile | 128 KiB SRAM banking | Other relevant path |
| --- | --- | --- | --- |
| SD | `SUPERCARD_FLASH_ADDRPERM`, 512 KiB image limit, `-Os`, no-CJK font pack (Chinese dropped), PocketNES bundled, compression ratio 9 | Standard SuperCard mode value `0x01 | (bank << 2)`; mode bit 2 selects the 64 KiB window | Standard SD bus routines |
| Lite | `SUPERCARD_LITE_IO`, 496 KiB image limit, `-Os`, Lite no-CJK font pack (Chinese dropped), PocketNES bundled, compression ratio 9 | Same bit-2 SRAM bank selection as SD | Separate Lite SD data path (`sd_stm2`) and halfword-packed writes |
| Chis | `SUPERCHIS_IO`, 2 MiB image limit, `SUPPORT_NORGAMES`, extended fonts (full CJK and Chinese retained), compression ratio 4 | Chis mode value `0x70 | (bank << 3)`; mode bit 3 selects the 64 KiB window | Chis NOR mapping and additional bundled emulators |

These are firmware/build settings, not claims about physical chip capacities.
The save implementation models two 64 KiB SRAM windows for 128 KiB Flash
conversion. The available upstream SuperFW documentation states a 32 MiB ROM
limit and battery-backed SRAM save handling, but does not publish per-board
SRAM capacities for SD, Lite and Chis.

## Build isolation

`scripts/verify.sh` builds SD and Lite in separate detached worktrees on a clean
checkout with matching source bytes and `flock`; Chis builds in the primary
checkout. Each build has its own working tree and `build/<board>` output.
Dirty or mismatched checkouts, or missing `flock`, select sequential builds.
`scripts/build.sh` passes each explicit board to Make, whose board profile sets
the flags and resource limits above.

The verifier checks each packaged image's embedded board flavour and
board-specific resources with `test-boot-resources-arm.py`. The final set is
checked by `check-build-set.py` for a shared commit, build number and source
fingerprint, the expected board labels, image sizes, hashes, GBA header size
and checksum, and firmware seals. The 128 KiB save fixtures now compile and
exercise SD, Lite and Chis separately, including all 32 Flash sectors.

## Evidence boundary and open hardware question

The firmware-visible profile and isolated build design are source-verifiable;
the physical component capacities and every card revision's electrical
behavior are not established by those checks. The public SuperChis README
describes a CPLD, DDR SDRAM, Flash, SRAM and SD interface, without quantitative
capacities. Its published HDL exposes `SRAM_A16` and bank-control logic, but it
does not document enough revision-specific detail to independently certify the
firmware's `0x70`/`0x78` SRAM-bank mode on the owner's card. In particular, the
HDL describes `SRAM_A16` using `config_write_enable` or `config_sram_bank`, with
the latter set through a `0x09000000` access; the firmware's Chis helper instead
writes `0x70`/`0x78` mode values. The public README does not establish that this
HDL/revision is the owner's Prime design. Treat this as an unresolved source
mismatch, not proof either that the firmware mapping is wrong or that it is
correct. Physical bank-switch/read-back verification on the exact board is
required.

The owner narrowed the Build 1079 Emerald warning to launching Emerald from
Recents when it was not already the most-recent entry. It loads correctly from
the SD browser and from Recents when already first; the reported configuration
was Chis, DirectSave, `Load`, `Automatic`, and `Database`, with Pokemon Blue
via Satoru 0.9-rc1 played between Emerald launches.

The matching source path was unsafe: `keypress_menu_recent` passed a filename
pointer into the recent-entry table to `browser_open_gba`. That function then
promoted the selected entry through `insert_recent_fn`, moving the table, but
later used the original pointer for cheat and save-path lookup. When the
selected game was not first, the pointer could resolve to the previous top
entry's filename. Build 1096 snapshots the path before this mutation. The
focused regression and full software verifier pass; a Chis hardware retest is
still required to confirm the user's save is loaded correctly. This does not
change the separate evidence boundary for physical SRAM capacities or the
revision-specific Chis bank mapping.

## References

- [SuperFW upstream README](https://github.com/davidgfnet/superfw#saving-games)
- [SuperChis project README](https://github.com/ChisBread/SuperChis)
- [SuperChis HDL](https://github.com/ChisBread/SuperChis/blob/master/superchis.vhd)
- Local profiles and checks: `Makefile`, `src/supercard_driver.c`,
  `src/patches.S`, `src/directsaver.S`, `scripts/verify.sh`,
  `scripts/build.sh`, `scripts/test-boot-resources-arm.py`,
  `scripts/check-build-set.py`, and `scripts/test-superfw-save-bank-switch.py`.
