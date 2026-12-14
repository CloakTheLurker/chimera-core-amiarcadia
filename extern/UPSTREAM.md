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
  pvi.c, interton.c} plus headers da.h, engine.h, games.h,
  arcadia.h, interton.h. Everything else in the submodule
  (android.c, coin-ops.c, zaccaria.*, malzak.*, elektor.*,
  formats.c, the Java/Android tree, WinArcadia/) is not compiled.
- patches/0001-0003 (see patches/): console-only trim of da.h and
  games.h (Elektor entries and coin-op memmaps removed), coin-op
  banking/interrupt paths out of 2650.c with the input-poll and
  LCG hooks in, coin-op sense masking and Elektor fixes out of
  pvi.c. waterbox/platform.c replaces android.c.
- Licence: upstream's source-available non-commercial terms; see
  ../licenses/amiarcadia.txt. The fork itself carries no licence
  file.
