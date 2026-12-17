# Building

This core is built on Linux. The result, `core.wbx`, is one file that
runs in Chimera on Linux and on Windows.

## What is needed

- GCC 13 or newer (C and C++), meson, ninja, git, python3.
- A checkout of Chimera with miniBox built, with its C++ guest
  toolchain (Chimera's `AGENTS.md`, "Build"). Below, `<miniBox>` is its
  `extern/chimera-common-minibox` folder.
- On this machine: WSL (Ubuntu), with this checkout reached as
  `/mnt/c/Users/admin/Documents/AIOpenChamber/Chimera Dev/chimera-core-amiarcadia`
  - quote the path everywhere, it has spaces. `core.autocrlf=false` in
  this repo and in the submodule, or the `.sh` scripts arrive with CRLF
  endings and dash refuses them (`set: Illegal option -`). The same
  applies after any edit of a `.sh` file with a Windows editor: strip
  CRs (`sed -i 's/\r$//' waterbox/*.sh`).

## Upstream's source

WinArcadia/DroidArcadia by James Jacobs (Amigan), via the
warmenhoven/amiarcadia libretro fork, is a submodule,
`extern/amiarcadia`, pinned at
8ca27c925833fe0021475155512c7f467924f647 (see `extern/UPSTREAM.md`).
Only the console engine files are compiled
(`DroidArcadia/app/src/main/cpp/2650.c`, `arcadia.c`, `pvi.c`,
`interton.c`, `elektor.c`); the Android front end, the libretro
shim and the Zaccaria/Kitronix coin-op files are not built.
The platform layer is `waterbox/platform.c` (upstream's `android.c` is not
compiled), and `waterbox/cinterface.cpp` is what Chimera calls.
Upstream's third-party WinArcadia images that would violate copyright
(box art scans, overlay card photos, bezel art, hardware/product
photos, game glyph icons and similar) are deleted from the working
tree; see `extern/UPSTREAM.md` for what was removed and kept.

Changes from upstream are numbered patches in `patches/`, never edits
left in the submodule tree:

- `0001-headers`: da.h trimmed to the three consoles (coin-op
  machines and memmaps removed, MACHINES is 3 with the Elektor
  row, Elektor POS defines kept), plus the Chimera hook
  declarations. games.h needs no patch: the trimmed table with
  the Elektor block restored round-trips to upstream HEAD.
- `0002-2650`: coin-op banking/interrupt paths out of 2650.c; the
  input-poll, trace-fetch, SENSE-poll and LCG hooks in; host
  `rand()` out.
- `0003-pvi`: coin-op sense masking out of pvi.c (the Elektor
  Queen fix and Moonlanding exception stay); the demultiplex
  Asteroids variant out with that feature.
- `0004-arcadia`: restore the colltable writes DroidArcadia dropped
  (WinArcadia has them; without them sprite/background collisions
  never fire in the per-pixel renderer).

Edit the files in `extern/amiarcadia`, build and test, adjust the
series list in `waterbox/make-patches.sh`, and run that script.
`waterbox/apply-patches.sh` lays the patches over the submodule (the
build runs it) and must say "already applied" on a patched tree.

## The two flavors

- `native`: for the host. `run-native` is the reference the tests
  compare the sandbox with.
- `guest`: for miniBox's sandbox. This is `core.wbx`, and `run-wbx`
  runs it.

```sh
meson setup build/meson-native -Dminibox_dir=<miniBox> && ninja -C build/meson-native
waterbox/setup-guest.sh -m <miniBox> && ninja -C build/meson-guest
```

Both runners take a work folder that holds what the sandbox would
see: the cartridge under its name, a file `slots`
(`{"game":["game.bin"]}`) and a file `settings`. The VC 4000 folder
needs `{"machine":"VC4000","region":"PAL"}`; the Elektor folder
a `.tvc` cassette with `{"machine":"ELEKTOR","region":"PAL"}`. `waterbox/gate-harness.h`
lists the options they share (`--frames`, `--report`, `--press`,
`--axis`, `--inputs`, `--watch`, `--vid-out`, `--av-stream`,
`--dump-domain`, `--list-panel`, `--trace-out`, `--dump-registers`,
`--set-register`, `--rerecord`, `--session`, `--rewind`).
`tests/bgra-to-png.py` turns a `--vid-out` picture into a PNG.

## The package

```sh
waterbox/build-package.sh -r <chimera checkout>
```

builds the sandbox core and writes `build/Cores/amiarcadia.chimeraCore`
in that checkout. Beside `core.wbx` the package carries `waterbox.config`,
`file_slots.json`, `default_keybinds.json`, the 26 language tables in
`languages/` and the licence texts. `tests/make-project.py` writes a project for a
cartridge, which Chimera's `chimera-run --project` then plays.

## The tests

```sh
CHIMERA_ROOT=<chimera checkout> bash waterbox/run-gate.sh
```

It runs every test and says, for each, what was compared. Everything
runs with no file of anyone's: `tests/make-testprog.py` writes 2650
test programs of this repository's own (one per machine) that draw
characters and a sprite, set the sound registers, count frames by
polling SENSE, count VC 4000 and Elektor interrupts, and echo
keypad, paddle and collision reads into a results block;
`tests/results.py` reads it.

As built and gated: with the local games in `tests/games-local/`
(ignored by git) the gate ends **78 passed, 0 failed, 2 skipped**
(the key-name check needs a `key_codes.inc` CSX does not carry;
CargoShip.tvc is a static picture program, skipped by name because it
draws once and halts). Without local games in
`tests/games-local/arc/`, `tests/games-local/vc/` or
`tests/games-local/elektor/` (`.tvc`), the game legs skip too
(2,000 frames each through both runners; a game passes with at least
five different pictures or five different sound digests in its 20
reports). The gate's engine legs
play the test program in Chimera's own headless runner and compare
its RAM with the sandbox runner's, including live input polls. Several legs failed
during development on real bugs (button layout, paddle register,
collision table, trace export visibility) and pass now; that is the
broken-on-purpose evidence for those legs.

`tests/run-frontend.sh` (the windowed frontend test from the minima68
template) was not run for this first build; the gate's headless-engine
legs cover the package in the real frontend engine.
