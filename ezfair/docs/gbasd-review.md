# gbaSD and EZ-FLASH AIR

Reviewed [gbaSD at 3ee9d37](https://github.com/Xinon232/gbaSD/tree/3ee9d379b8b3e2818e374ef232e57099c87a12b6).
Halim Jarrar's library provides sector I/O to running GBA homebrew on
SuperCard SD, OMEGA, OMEGA Definitive Edition and EverDrive configurations.
Its OMEGA implementation maps the kernel over game ROM during I/O and uses
RAM-resident routines. The library has no documented AIR backend. That
mapping is specific to the supported OMEGA hardware.

AIR already has an SD-sector path while its own menu runs. Its
`SetSDControl` and read-state handshake need AIR-specific evidence before
extending SD access to homebrew after launch. A register-level AIR model
and a linked check for code/data reachable while cartridge mappings change
would give useful software evidence. Testing in the menu alone cannot
establish that an arbitrary homebrew can access SD while executing.

No source or assets were imported. gbaSD is GPL-3.0-or-later with
component-specific notices. Its [credits](https://github.com/Xinon232/gbaSD/blob/3ee9d379b8b3e2818e374ef232e57099c87a12b6/CREDITS.md)
include David Guillen Fandos for SuperFW, Felix Jones and ApacheThunder
for the OMEGA research, krikzz for edio-gba, and ChaN for FatFs.
