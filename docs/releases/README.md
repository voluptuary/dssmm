# Canonical GitHub release notes

Each published release uses four ordered changelog sections: New features, New
fixes, Summary of past features, Summary of past fixes. GitHub displays the build
in its release title, so bodies begin with model/status information. Cumulative
summaries describe only changes already present in that historical version.

Original bodies are preserved in [the pre-unification archive](../history/releases/before-unified-notes-2026-11-12.json). The immediately prior public notes and metadata are preserved in [the end-user cleanup archive](../history/releases/before-end-user-cleanup-2026-11-12.json).
Public notes focus on user-relevant changes and model guidance; GitHub already
displays downloadable assets, so notes omit source-archive notices, redundant
asset filenames/sizes, development-file warnings and checksums. Kernel source,
tags, assets and release flags are unaffected by note edits.
Plugin-level changes are named with a link to that plugin's release on
[voluptuary/pogo.gba](https://github.com/voluptuary/pogo.gba/releases) (for
example `[GBAtxt v1.0.2](https://github.com/voluptuary/pogo.gba/releases/tag/gbatxt-v1.0.2)`);
only fixes made in this repository's kernel-side code are itemized.

Never re-add note text the owner deleted: the live release body is
authoritative for existing content. Fetch it before editing, append only new
kernel changes or specifically requested items, and do not upload a whole
canonical notes file over owner edits; keep the canonical file in sync with the
owner-edited body.

Release refreshes happen only from a clean, committed source tree after the
affected lanes' full verifiers pass. They are in-place updates: preserve the
release ID, tag and unrelated assets, replace only the intended binaries, and
download and hash-verify each replacement. Update the notes rather than
replacing them: append kernel-level changes in the appropriate sections, keep
the built-in plugin versions listed in each body correct and current, and add a
dated plugin-roll summary at the absolute bottom of the body. Keep only the
most recent plugin-roll note; remove superseded roll notes (their text remains
in Git history). Update the root
`README.md` and all affected pointers and references in the same change, and
retitle the SuperFW release with its new build number.
Older draft/report documents remain historical; the files below are canonical.

| Release | Model | Canonical notes | GitHub |
| --- | --- | --- | --- |
| v8.5.0 | ezfomegade | [Notes](../../ezfomegade/docs/releases/v8.5.0.md) | [Release](https://github.com/voluptuary/dssmm/releases/tag/v8.5.0) |
| v8.5.0-omega | ezfomega | [Notes](../../ezfomega/docs/releases/v8.5.0-omega.md) | [Release](https://github.com/voluptuary/dssmm/releases/tag/v8.5.0-omega) |
| v8.5.0-blue | ezfblue | [Notes](../../ezfblue/docs/releases/v8.5.0-blue.md) | [Release](https://github.com/voluptuary/dssmm/releases/tag/v8.5.0-blue) |
| v8.5.0-air | ezfair | [Notes](../../ezfair/docs/releases/v8.5.0-air.md) | [Release](https://github.com/voluptuary/dssmm/releases/tag/v8.5.0-air) |
| v8.5.0-superfw | superfw (SD/Lite/Chis) | [Notes](../../superfw/docs/releases/v8.5.0-superfw.md) | [Release](https://github.com/voluptuary/dssmm/releases/tag/v8.5.0-superfw) |
| v8.4.3 | ezfomegade | [Notes](../../ezfomegade/docs/releases/v8.4.3.md) | [Release](https://github.com/voluptuary/dssmm/releases/tag/v8.4.3) |
| v8.4.3-omega | ezfomega | [Notes](../../ezfomega/docs/releases/v8.4.3-omega.md) | [Release](https://github.com/voluptuary/dssmm/releases/tag/v8.4.3-omega) |
| v8.4.3-blue | ezfblue | [Notes](../../ezfblue/docs/releases/v8.4.3-blue.md) | [Release](https://github.com/voluptuary/dssmm/releases/tag/v8.4.3-blue) |
| v8.4.3-air-fix1 | ezfair | [Notes](../../ezfair/docs/releases/v8.4.3-air-fix1.md) | [Release](https://github.com/voluptuary/dssmm/releases/tag/v8.4.3-air-fix1) |
| v8.4.3-air | ezfair | [Notes](../../ezfair/docs/releases/v8.4.3-air.md) | [Release](https://github.com/voluptuary/dssmm/releases/tag/v8.4.3-air) |
| v8.4.3-superfw | superfw (SD/Lite/Chis) | [Notes](../../superfw/docs/releases/v8.4.3-superfw.md) | [Release](https://github.com/voluptuary/dssmm/releases/tag/v8.4.3-superfw) |
| v8.4.2 | ezfomegade | [Notes](../../ezfomegade/docs/releases/v8.4.2.md) | [Release](https://github.com/voluptuary/dssmm/releases/tag/v8.4.2) |
| v8.4.2-omega | ezfomega | [Notes](../../ezfomega/docs/releases/v8.4.2-omega.md) | [Release](https://github.com/voluptuary/dssmm/releases/tag/v8.4.2-omega) |
| v8.4.2-blue | ezfblue | [Notes](../../ezfblue/docs/releases/v8.4.2-blue.md) | [Release](https://github.com/voluptuary/dssmm/releases/tag/v8.4.2-blue) |
| v8.4.2-superfw | superfw (SD/Lite/Chis) | [Notes](../../superfw/docs/releases/v8.4.2-superfw.md) | [Release](https://github.com/voluptuary/dssmm/releases/tag/v8.4.2-superfw) |
| superfw-build822 | superfw (SD/Lite/Chis) | [Notes](../../superfw/docs/releases/superfw-build822.md) | [Release](https://github.com/voluptuary/dssmm/releases/tag/superfw-build822) |
| superfw-test1 | superfw (SD/Lite/Chis) | [Notes](../../superfw/docs/releases/superfw-test1.md) | [Release](https://github.com/voluptuary/dssmm/releases/tag/superfw-test1) |
| v8.4.1-blue-test4 | ezfblue | [Notes](../../ezfblue/docs/releases/v8.4.1-blue-test4.md) | [Release](https://github.com/voluptuary/dssmm/releases/tag/v8.4.1-blue-test4) |
| v8.4.0 | ezfomegade | [Notes](../../ezfomegade/docs/releases/v8.4.0.md) | [Release](https://github.com/voluptuary/dssmm/releases/tag/v8.4.0) |
| v8.4.0-omega-test4 | ezfomega | [Notes](../../ezfomega/docs/releases/v8.4.0-omega-test4.md) | [Release](https://github.com/voluptuary/dssmm/releases/tag/v8.4.0-omega-test4) |
| v8.4.0-blue-test3 | ezfblue | [Notes](../../ezfblue/docs/releases/v8.4.0-blue-test3.md) | [Release](https://github.com/voluptuary/dssmm/releases/tag/v8.4.0-blue-test3) |
| v8.3.2 | ezfomegade | [Notes](../../ezfomegade/docs/releases/v8.3.2.md) | [Release](https://github.com/voluptuary/dssmm/releases/tag/v8.3.2) |
| v8.3.1-omega-test3 | ezfomega | [Notes](../../ezfomega/docs/releases/v8.3.1-omega-test3.md) | [Release](https://github.com/voluptuary/dssmm/releases/tag/v8.3.1-omega-test3) |
| v8.3.1-omega-test2 | ezfomega | [Notes](../../ezfomega/docs/releases/v8.3.1-omega-test2.md) | [Release](https://github.com/voluptuary/dssmm/releases/tag/v8.3.1-omega-test2) |
| v8.3.1-blue-test2 | ezfblue | [Notes](../../ezfblue/docs/releases/v8.3.1-blue-test2.md) | [Release](https://github.com/voluptuary/dssmm/releases/tag/v8.3.1-blue-test2) |
| v8.3.1-blue-test1 | ezfblue | [Notes](../../ezfblue/docs/releases/v8.3.1-blue-test1.md) | [Release](https://github.com/voluptuary/dssmm/releases/tag/v8.3.1-blue-test1) |
| v8.3.1 | ezfomegade | [Notes](../../ezfomegade/docs/releases/v8.3.1.md) | [Release](https://github.com/voluptuary/dssmm/releases/tag/v8.3.1) |
| v8.3.1-omega-test1 | ezfomega | [Notes](../../ezfomega/docs/releases/v8.3.1-omega-test1.md) | [Release](https://github.com/voluptuary/dssmm/releases/tag/v8.3.1-omega-test1) |
| v8.3.0 | ezfomegade | [Notes](../../ezfomegade/docs/releases/v8.3.0.md) | [Release](https://github.com/voluptuary/dssmm/releases/tag/v8.3.0) |
| v8.2.0 | ezfomegade | [Notes](../../ezfomegade/docs/releases/v8.2.0.md) | [Release](https://github.com/voluptuary/dssmm/releases/tag/v8.2.0) |
| v8.1.0 | ezfomegade | [Notes](../../ezfomegade/docs/releases/v8.1.0.md) | [Release](https://github.com/voluptuary/dssmm/releases/tag/v8.1.0) |
| v8.0.0 | ezfomegade | [Notes](../../ezfomegade/docs/releases/v8.0.0.md) | [Release](https://github.com/voluptuary/dssmm/releases/tag/v8.0.0) |
| v7.4.6b | ezfomegade | [Notes](../../ezfomegade/docs/releases/v7.4.6b.md) | [Release](https://github.com/voluptuary/dssmm/releases/tag/v7.4.6b) |
| v7.4.5 | ezfomegade | [Notes](../../ezfomegade/docs/releases/v7.4.5.md) | [Release](https://github.com/voluptuary/dssmm/releases/tag/v7.4.5) |
| v7.4.3 | ezfomegade | [Notes](../../ezfomegade/docs/releases/v7.4.3.md) | [Release](https://github.com/voluptuary/dssmm/releases/tag/v7.4.3) |
| v7.4.2-fallback | ezfomegade | [Notes](../../ezfomegade/docs/releases/v7.4.2-fallback.md) | [Release](https://github.com/voluptuary/dssmm/releases/tag/v7.4.2-fallback) |
