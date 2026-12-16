# Upstream pin

Appended to extern/amiarcadia (a submodule of the whole
warmenhoven/amiarcadia repository) at build time by nobody - this
note lives beside the submodule; the submodule itself is untouched
except by patches/ (see waterbox/apply-patches.sh) and by the
WinArcadia image deletions below (working-tree deletions, not a
patch: the files are data, never compiled).

- Repository: https://github.com/warmenhoven/amiarcadia
  (the libretro fork of James Jacobs' DroidArcadia; the author's
  own WinArcadia/DroidArcadia releases are at
  https://amigan.yatho.com/)
- Pinned commit: 8ca27c925833fe0021475155512c7f467924f647
  ("add emscripten and linux-aarch64", 2026-07-24)
- Compiled: DroidArcadia/app/src/main/cpp/{2650.c, arcadia.c,
  pvi.c, interton.c, elektor.c} plus headers da.h, engine.h,
  games.h, arcadia.h, interton.h, elektor.h. Everything else in
  the submodule (android.c, coin-ops.c, zaccaria.*, malzak.*,
  formats.c, the Java/Android tree, WinArcadia/) is not compiled.
- WinArcadia images removed (365 files): the box-art scans
  (box-*.bmp), overlay-card photos (o-*.bmp), bezel art
  (bezel-*.bmp), hardware and product photos (c-*.bmp), game
  glyph icons (e-*.ico, i-*.ico and the top-level game .icos),
  other photos and sprite strips, four game-art machine icons
  and malzak.ico. They are packaging scans, photographed
  hardware and game artwork that would violate copyright under
  Wikimedia Commons rules (they clear the threshold of
  originality). Kept (149 files): generic UI and machine
  icons, tape and cursor glyphs, the three simple hardware
  diagrams (c-phunsy, c-pipbug, c-radiobulletin), the
  developer's own images (amigan.bmp, central.bmp,
  rectangl.bmp) and simple logo and symbol bitmaps.
- patches/0001-0004 (see patches/): console-only trim of da.h
  (coin-op memmaps/machines removed, MACHINES is 3 with the
  Elektor row, Chimera hooks in; games.h needs no patch, its
  Elektor entries stay for memmap and BIOS identification),
  coin-op banking/interrupt paths out of 2650.c with the
  input-poll and LCG hooks in, coin-op sense masking out of
  pvi.c (the Elektor Queen fix stays), and the colltable writes
  restored in arcadia.c. waterbox/platform.c replaces android.c.
- Licence: upstream's source-available non-commercial terms; see
  ../licenses/amiarcadia.txt. The fork itself carries no licence
  file.
