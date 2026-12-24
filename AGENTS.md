# AGENTS.md - AmiArcadia core for Chimera

This repository builds WinArcadia/DroidArcadia's Signetics 2650
console engine (extern/amiarcadia, warmenhoven fork at a pinned
commit; see extern/UPSTREAM.md) as a Chimera core. It produces one
file, `amiarcadia.chimeraCore`: the Arcadia 2001, VC 4000 and
Elektor TV Games Computer console machines, with the Zaccaria and
Kitronix coin-ops excluded by patches (see docs/SCOPE.md).

Read docs/SCOPE.md (the scope, verifications and decisions) and
docs/BUILDING.md (build) before changing how the core works.

## Layout

- `extern/amiarcadia` - the pinned fork submodule. Only
  `DroidArcadia/app/src/main/cpp/{2650,arcadia,pvi,interton,elektor}.c`
  (and their headers) compile. Never edited in place except to
  regenerate `patches/`: `waterbox/make-patches.sh` writes the
  series, `waterbox/apply-patches.sh` must say "already applied"
  after. Upstream's third-party WinArcadia images that would
  violate copyright are deleted from the working tree (not a
  patch; see extern/UPSTREAM.md).
- `waterbox/platform.c` - the platform layer replacing upstream's
  android.c: globals, machine table, margins, ROM loading by memmap,
  pixel sinks, engine reset, CRC table, integer sound, trace/watch
  tables and exports.
- `waterbox/cinterface.cpp` - Chimera's calls: settings, cartridge
  loading and refusals (including COS coin-op detection), buttons
  and axes, one raster frame via upstream's `uvi()`/`newpvi()`,
  picture crop/conversion, bus and registers.
- `waterbox/waterbox.config`, `file_slots.json`,
  `default_keybinds.json`, `package-licenses.json`, `languages/` -
  the package declarations and the 26 language tables (en plus 25
  translations, identical keys in each; default bindings use
  Chimera's key names such as Number0-Number9 for digits).
  `licenses/` holds the upstream terms note.
- `waterbox/run-native.c`, `waterbox/run-wbx.c`,
  `waterbox/gate-harness.h` - the shared gate harness.
- `tests/` - `make-testprog.py` (three 2650 test programs assembled
  in the script: Arcadia, VC 4000 and Elektor TVC), `results.py`,
  `make-project.py`, `run-frontend.sh`, `check-key-names.py`.
  `games-local/{arc,vc,elektor}/` holds cartridges and cassettes of
  yours (ignored by git).

## Build and test (on Linux; WSL on this machine)

```sh
git submodule update --init
meson setup build/meson-native -Dminibox_dir=<miniBox> && ninja -C build/meson-native
waterbox/setup-guest.sh -m <miniBox> && ninja -C build/meson-guest
waterbox/build-package.sh -r <chimera checkout>
CHIMERA_ROOT=<chimera checkout> bash waterbox/run-gate.sh
```

Build in WSL with paths quoted (this checkout's Windows path has
spaces); use `wsl -d Ubuntu -e bash` on this machine.
`core.autocrlf=false` must hold in this repo and in the submodule, or
the `.sh` scripts arrive with CRLF endings and dash refuses them.
Windows-side edits to `.sh` files reintroduce CRs: strip them.

Run the gate before every commit that touches what it covers, and
say in the commit what it printed. A new test is broken on purpose
once and seen to fail.

## Rules (summary; docs/SCOPE.md has the reasoning)

- The machines as upstream has them, with the named patches only:
  console memmaps, ROM placement and per-title configure subset
  (flagline/darkenbg, Tetris paddle scale) as upstream; no other
  per-game behaviour. `patchrom` (trainers and compatibility writes)
  is not called: ROMs run unpatched.
- No coin-ops in any form: files, memmaps, ROM entries, bezels,
  DIP/hi-score machinery, coin buttons. A COS snapshot naming one
  is refused by name at load.
- The machine's own time: one raster per frame (NTSC 59,474 pixels
  = 14,868.5 CPU cycles Bresenham; PAL 17,706), SENSE/VRST modelled
  by upstream's raster loop at the frozen boundaries (sense high
  cycles 3..1138 NTSC, 2..2442 PAL in instruction-start terms),
  sound is integer arithmetic at 32,768 Hz - the same numbers in
  both builds. Host `rand()` is replaced by a guest-memory LCG.
- The machine's state is its memory (savestate = guest memory copy,
  upstream globals included). The picture buffer, screen[] sink,
  trace buffer, watch table and input-poll callback are
  ECL_INVISIBLE.
- Controls in two places that must agree: `cinterface.cpp` tables
  and `waterbox.config` (`package:controls` checks). 17 buttons a
  player (Fire = keypad 2), panel Start/Option/Select, 4 axes;
  direction buttons force paddle extremes over the axis value.
- No program (game) is committed or used as a test input; test
  programs are this repo's own (`tests/make-testprog.py`), local
  cartridges stay in ignored `tests/games-local/`.
- Package texts live in `waterbox/languages/` (26 tables, identical
  keys); `default_keybinds.json` uses Chimera's key names (digit
  keys Number0-Number9). Chimera's package contract test and the
  core's `check-key-names.py` cover them.
- Plain language in commits, documents, comments; `.md` files ASCII.
- Commits: `type(scope): what changed`, body with what/why/tested +
  numbers, explicit paths staged, no amend, no force push.

## Decisions already taken (do not revisit silently)

- Route B extraction (owner's instruction, 2026-12-13): vendor the
  DroidArcadia console files from the pinned warmenhoven fork;
  upstream's terms are non-commercial use only (see `licenses/`).
  Publishing was approved by the owner on 2026-12-23: the repository
  is https://github.com/CloakTheLurker/chimera-core-amiarcadia, with
  releases cut from clean builds under the non-commercial constraint.
- The frame runner is upstream's `uvi()`/`newpvi()` (CPU interleaved
  per pixel), not a hand-written instruction-step loop: SENSE,
  collisions, CHARLINE and the VC 4000 vblank interrupt land where
  the raster puts them. The picture is cropped from upstream's
  screen[] at the frame's end (Arcadia 128x208 at screen x17/y0,
  VC 4000 and Elektor 128x200 at x21/y(20-hidetop)).
- Patch 0004 restores the colltable writes DroidArcadia dropped
  (present in WinArcadia): without them Arcadia sprite/background
  collisions never fire in the per-pixel renderer.
- Demultiplexing, dejitter and undither are off (forced at load);
  their code stays in the files but unreachable. The VC 4000
  explosion effect is shaped noise while its effects bit is held
  past 7,500 cycles, not upstream's sampled burst; the Kaboom
  pitch-0 click sample is not played.
- Trace lines are PC + instruction bytes + registers (no
  disassembler in the taken files). Watches hook the fetch, and the
  2650 data read/write paths; opcode fetches are exec hits, pokes
  through PokeBus are not hits.
- Region is a user setting (NTSC Arcadia / PAL VC 4000 and
  Elektor defaults); the CRC table selects memmaps only.
  `SuggestSettings` suggests machine (and Arcadia region) from a
  known cartridge's CRC.
- Elektor TV Games Computer shipped as the third machine: TVC
  cassettes (`.tvc`, magic $02 + load/start addresses), Philips
  and hobby-module BIOS variants, AY-3-8910 pair as integer
  square waves (envelope bit reads full, pitch 0 voices pitch 1,
  silent noise at pitch 0), 128x200 picture, the $0903
  interrupt contract. Timing applies upstream's per-title cpl:
  default 226 for an unknown Elektor cassette (the test program's
  measured rate pinned in the gate), a known title's games.h cpl
  (e.g. Hanoi 223), and 227 for a known Elektor title whose cpl
  field is 0.

## What is the owner's to decide

The roster row in Chimera, moving the submodule pin, whether the
patchrom compatibility titles are ever taken in, and any licence
change beyond the non-commercial upstream terms.
