The bundled GB/GBC core is MiGoomba v0.1 by michyprima, based on Jaga's
Jagoomba Color, Dwedit's Goomba Color and FluBBa's Goomba. This is the generic
build from upstream commit4b401e2ac7876aed9f89face867fd43d89ce189d:
https://github.com/michyprima/migoomba/tree/4b401e2ac7876aed9f89face867fd43d89ce189d
See docs/plugins/migoomba.json for source, build and payload identity. No EZ-FLASH
hardware variant is imported. The older Jagoomba binary remains a reference and
is not included in firmware assets.


Goombacolor was downloaded as a binary from
https://github.com/EvilJagaGenius/jagoombacolor/releases/tag/v0.5

PocketNES was downloaded as a binary from
https://www.dwedit.org/gba/pocketnes.php

WasabiGBA was downloaded as a binary from
https://github.com/FluBBaOfWard/WasabiGBA/releases/tag/v0.2.4

NGPGBA was downloaded as a binary from
https://github.com/FluBBaOfWard/NGPGBA/releases/tag/v0.5.7

PCE-Advance was downloaded as binary from
https://github.com/patters-match/pceadvance/releases/download/v7.5/PCEAdvance75SC.zip
It was then manually WAITCNT' patched (2 bytes). The scptch build
was removed 2026-12-11 when the bundled PCEA asset became the
pogo.gba v7.7.3 ROM (`third_party/pceadvance`, portable loader);
the file remains in git history.

