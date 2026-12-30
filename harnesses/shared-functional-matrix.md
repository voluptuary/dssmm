# Shared functional verification matrix

The EZ core manifest is the authoritative ordered suite for OMEGA DE, Original
OMEGA, and BLUE. It is exactly the same 33 test wrappers in all three lanes.
AIR and SuperFW manifests run their applicable assertions in the same relative
functional order; implementations remain card-local where they exercise
production code. This table classifies every EZ-core row for AIR. “Equivalent”
means the AIR assertion covers the behavior, not that the implementations or
pixel layouts are identical.

## Ordered EZ-core audit against AIR

| # | EZ core test | AIR classification and exact coverage |
| --- | --- | --- |
| 1 | `test-carousel-incoming-header-host.sh` | **Equivalent** — `test-air-sd-mgba.sh` `carousel-motion` carries AIR's `DST1` transparency metadata through the incoming thumbnail and asserts the transparent pixel reveals the background. AIR carries a transparency flag beside pixels rather than copying DE's BMP header. |
| 2 | `test-carousel-lookup-scaling-host.sh` | **Equivalent** — `test-air-sd-mgba.sh` `carousel`/`carousel-box` assert centered artwork and scaled side previews through the linked AIR renderer. |
| 3 | `test-carousel-motion-host.sh` | **Equivalent** — the AIR SD and NOR mGBA cases assert animated selected-art transitions; `carousel-motion` additionally checks the incoming transparent pixel. |
| 4 | `test-cheat-row-host.sh` | **Equivalent** — AIR-local `test-cheat-row-host.sh` extracts production `Analyze_KEYVAL`; address-only rows must clear the previous row's value. |
| 5 | `test-cheat-state-host.sh` | **Unsupported by design** — AIR's upstream cheat menu has no persistent cheat-state/group-selection cache (`CHS2`/remembered-state behavior). The ordinary cheat parser is separately covered by row 4. |
| 6 | `test-custom-manifest-host.sh` | **Unsupported by design** — AIR resolves artwork using its conventional mirrored path and legacy fallback; it has no DE custom-thumbnail manifest or manifest policy. |
| 7 | `test-fat-table-builder-host.sh` | **Equivalent** — AIR-local `test-fat-table-builder-host.sh` covers the production FPGA FAT/parameter table bounds. |
| 8 | `test-fatfs-long-name-host.sh` | **Equivalent** — AIR-local `test-fatfs-long-name-host.sh` checks its configured FatFs long-name lookup and encoding. |
| 9 | `test-help-background-host.sh` | **Unsupported by design** — DE, Original OMEGA, and BLUE check the Info layout and themed logos through their shared renderer. AIR uses its own renderer and checks both packaged logo blocks in `ezfair/tests/test-air-payload.py`. |
| 10 | `test-interaction-background-host.sh` | **Unsupported by design** — AIR redraws its stock backgrounds and has no DE materialized-background cache whose generation must be invalidated after thumbnail writes. |
| 11 | `test-kernel-size-guard-host.sh` | **Equivalent** — AIR-local `test-kernel-size-guard-host.sh` enforces its linked payload and fixed asset boundary. |
| 12 | `test-launcher-artwork-draw-host.sh` | **Equivalent** — AIR's linked `test-air-sd-mgba.sh` asserts actual Title/Box, mirrored, fallback, scaled, clipped and transparent output. The DE differential helper is not shared with AIR's renderer. |
| 13 | `test-launcher-auto-theme-host.sh` | **Equivalent** — AIR-local `test-launcher-auto-theme-host.sh` extracts production `Apply_theme_mode` and checks Light/Dark, RTC hour boundaries and invalid BCD. |
| 14 | `test-launcher-clean-list-cache-host.sh` | **Equivalent** — AIR-local `test-launcher-clean-name.sh` now checks disabled/enabled clean-name output and folder-name preservation. AIR computes the label on demand and has no matching row-name cache. |
| 15 | `test-launcher-enum-settings-host.sh` | **Equivalent** — AIR-local `test-launcher-settings-readers-host.sh` covers appearance, view, navigation, boot, display and interface enum readers, including saved appearance fallback. |
| 16 | `test-launcher-favourite-toggle-host.sh` | **Equivalent** — `test-launcher-favourites-host.sh`, `test-favourites-store-host.sh`, and the mGBA add/remove cases check AIR's toggle, capacity, staged persistence and reload path. |
| 17 | `test-launcher-navigation-host.sh` | **Equivalent** — AIR-local `test-launcher-navigation-host.sh` covers production navigation index/viewport behavior. |
| 18 | `test-launcher-settings-readers-host.sh` | **Equivalent** — AIR-local `test-launcher-settings-readers-host.sh` checks valid, invalid, legacy and absent-file reader behavior for AIR's own keys. |
| 19 | `test-launcher-thumb-cache-invalidation.sh` | **Equivalent** — AIR-local `test-launcher-thumb-cache-invalidation.sh` extracts production carousel-cache copy/clear functions and checks metadata-key changes and invalid inputs. |
| 20 | `test-launcher-wrap-system-host.sh` | **Equivalent** — `test-launcher-navigation-host.sh` asserts “On, Not SYSTEM” for `/SYSTEM`, descendants, siblings and ordinary directories. |
| 21 | `test-marked-artwork-host.sh` | **Equivalent** — AIR's `DST1` marked-artwork path is exercised by the same linked mGBA transparency assertions in rows 1 and 12. |
| 22 | `test-native-launch-mgba.sh` | **Equivalent** — AIR's linked `test-air-sd-mgba.sh` asserts PogoShell arguments, boot modes, built-in launch handoffs, Recents and quick-start paths. Plugin/card seams remain software fixtures. |
| 23 | `test-native-menu-preview-mgba.sh` | **Unsupported by design** — this is the DE-native menu-preview path. AIR retains a distinct upstream renderer and has no equivalent DE preview mode; AIR's own scenes are checked by its SD mGBA fixture. |
| 24 | `test-nes-patch-host.sh` | **Equivalent** — AIR-local `test-nes-patch-host.sh` extracts production detection/patch functions and checks both signatures, stale-state reset, bounds and NOR writes. |
| 25 | `test-nor-background-host.sh` | **Unsupported by design** — this checks the generated DE NOR background asset. AIR uses packaged upstream screen assets and does not implement that generated background/compositor path. |
| 26 | `test-oem-path-host.sh` | **Equivalent** — AIR-local `test-oem-path-host.sh` extracts `Read_mirrored_thumbnail` and asserts CP936 lead/trail bytes survive mirrored-art path construction. |
| 27 | `test-patch-write-host.sh` | **Equivalent** — AIR-local `test-patch-write-host.sh` extracts production `Write` and checks NOR-window clipping. |
| 28 | `test-psram-load-policy.sh` | **Unsupported by design** — AIR has no PSRAM-backed load policy; its NOR/SD streaming and card protocol are different and remain AIR-local. |
| 29 | `test-save-load-host.sh` | **Equivalent** — AIR-local `test-save-load-host.sh` covers save sizing and production save/load fault handling. |
| 30 | `test-savefile-host.sh` | **Equivalent** — AIR-local `test-savefile-host.sh` covers its production save-file read/write path. |
| 31 | `test-system-path-lookup-host.sh` | **Equivalent** — AIR-local `test-system-path-host.sh` checks case-insensitive `/SYSTEM` root/subtree classification and sibling boundaries. |
| 32 | `test-thumbnail-repeat-delay-host.sh` | **Equivalent** — AIR-local `test-thumbnail-repeat-delay-host.sh` checks fixed input repeat cadence and the five-frame carousel animation sequence. |
| 33 | `test-upstream-ui-host.sh` | **Unsupported by design** — this preserves DE-fork-only Start-title helpers and settings hooks against a DE baseline. AIR has different upstream UI functions; its applicable AIR readers are covered in rows 15 and 18. |

No AIR-supported behavior in this 33-test baseline remains classified as
missing coverage. The AIR manifest puts its composite linked mGBA fixture and
mapped host wrappers in EZ-core relative order, then runs AIR-only checks.

## Cross-lane comparison

| Behavior | OMEGA DE / OMEGA / BLUE | AIR | SuperFW SD / Lite / Chis | Scope or known difference |
| --- | --- | --- | --- | --- |
| FAT-table bounds | `test-fat-table-builder-host.sh` | `test-fat-table-builder-host.sh` | — | AIR/OMEGA-family FPGA launch-table format is not used by SuperFW. |
| FatFs long-name lookup | `test-fatfs-long-name-host.sh` | `test-fatfs-long-name-host.sh` | `test-latin1-lfn.py` | SuperFW checks UTF-8 LFN round-trips; EZ/AIR assert their configured encoding. |
| Firmware/resource size boundary | `test-kernel-size-guard-host.sh` | `test-kernel-size-guard-host.sh` | `test-firmware-limits.py` | Each lane retains its own immutable flash, ROM aperture, and RAM limits. |
| Clean launcher-name rendering | `test-launcher-clean-list-cache-host.sh` | `test-launcher-clean-name.sh` | `test-clean-list.sh` | AIR computes names on demand; `test-launcher-names-host.sh` additionally checks its long-name/alias storage. |
| Favorite add/remove and capacity | `test-launcher-favourite-toggle-host.sh` | `test-launcher-favourites-host.sh`, `test-favourites-store-host.sh` | `test-favourites.sh` | AIR additionally checks staged persistence; board storage protocols remain separate. |
| Launcher navigation | `test-launcher-navigation-host.sh` | `test-launcher-navigation-host.sh` | `test-launcher-navigation.sh` | SuperFW adds its SD/Lite/Chis-specific tabs and NOR behavior in board fixtures. |
| Wrap-list SYSTEM exception | `test-launcher-wrap-system-host.sh` | `test-launcher-navigation-host.sh` | `test-launcher-wrap-system-host.sh` | Asserts the “On, Not SYSTEM” scope; path-lookup tests are not browser-hide tests. |
| Save/load and save-file handling | `test-save-load-host.sh`, `test-savefile-host.sh` | `test-save-load-host.sh`, `test-savefile-host.sh` | `test-superfw-directsave-cache.sh`, `test-superfw-save-bank-switch.py` | Comparable behavior, not shared implementation: save formats, banks, and card protocols differ. |
| Settings persistence | `test-launcher-enum-settings-host.sh`, `test-launcher-settings-readers-host.sh` | `test-launcher-settings-readers-host.sh`, SD mGBA settings scenarios | `test-theme-settings.sh`, `test-settings-io.sh`, native settings fixture | Different keys and storage contracts. |
| Start screen and menu parity | DE, Original OMEGA and BLUE share the 33-test EZ-core baseline | DE-derived Start art and last-played tile, Info and Online Help are present; full runtime theme assets, fuller Settings/boot preferences and shared third-party plugin execution/ABI remain open | AIR's 25 equivalent core behaviors are covered, with eight by-design exclusions; this does not establish full menu parity. |
| Artwork rendering | Core draw/cache tests plus native menu fixture | `test-air-sd-mgba.sh` plus AIR cache/OEM hosts | `test-artwork.sh`, compositor and native visual checks | Renderers and supported screens differ; compare asserted behavior, not pixels across renderers. |
| Recents and native launch | `test-native-launch-mgba.sh` | AIR SD mGBA scenarios and `test-recents.sh` | `test-recents.sh`, PogoShell loader/ARM and plugin-preview fixtures | AIR third-party plugin execution remains open; mocks/emulator checks are software-only. |

AIR-only checks also cover its NOR catalog, SD transfer, image package, linked
memory placement, launcher aliases and Recents persistence. All host, linked
kernel and emulator results are software evidence only.

Save-recovery popup artwork is not applicable to Original OMEGA's save
protocol. DE and BLUE use a persisted save-info recovery record, which their
popup displays; Original OMEGA's `Check_save_flag()` is intentionally empty
because its save write-back is driven by the firmware FAT table and has no
matching recovery record. The generic launch-progress overlay is therefore
not evidence of a missing OMEGA recovery feature. Keep this distinction in
parity reports; it is a software design difference, not a hardware result.

All emulator, host, and linked-kernel results are software evidence only.

## Validation checkpoint (2026-12-26)

At dirty integrated worktree based on `90afc3f22e66`, all five full lane
verifiers passed: OMEGA DE 136 s (47 host scripts in 108 s), Original OMEGA
105 s (42 host scripts in 77 s), BLUE 115 s (36 suites), AIR 199 s (25 host
scripts in 80 s and 27 mGBA cases), and SuperFW 546 s after adding the SYSTEM
wrap-scope assertion. `make check-agent` also passed. These are software results
only.

The DE run exposed an oversized GUI replay: the host suite had taken 199 s,
with the default write+delete boot replay consuming about 121 s. The bridge now
spaces the write/delete key events one emulated second apart, and the normal
verifier runs one production write replay; the optional delete replay remains
available with `bash scripts/test-boot-nor-pipeline.sh delete`. Delete's
production erase/progress behavior remains covered by
`test-nor-delete-title-host.sh`; shared art staging is covered by
`test-nor-write-art-host.sh`, and production format
cancel/confirm/progress/failures/catalog clearing by `test-nor-format-host.sh`.
On rerun the DE host suite passed all 47 scripts in 108 s; the default replay
took 28 s (about 26% of that suite). The optional write+delete replay also
passed in 51 s. SuperFW's ordered shared subset now checks production SYSTEM
wrap scope; its full verifier passed in 546 s.
