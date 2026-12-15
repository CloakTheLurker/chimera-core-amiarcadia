# Upstream pin

Appended to extern/amiarcadia (a submodule of the whole
warmenhoven/amiarcadia repository) at build time by nobody - this
note lives beside the submodule; the submodule itself is untouched
except by patches/ (see waterbox/apply-patches.sh).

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
