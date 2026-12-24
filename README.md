# chimera-core-amiarcadia

AmiArcadia: James Jacobs' WinArcadia/DroidArcadia engine as a Chimera
core: the Signetics 2650 machines it emulates, minus the coin-ops.
Built and gated: with the local cartridges and cassettes in `tests/games-local/`
the gate ends 78 passed, 0 failed, 2 skipped (the key-name check needs
a `key_codes.inc` CSX does not carry; CargoShip is a static picture
program that draws once and halts, and is skipped by name; without
local games the game legs skip too). Read docs/SCOPE.md for the scope and
verified hardware facts, docs/BUILDING.md for building, and
AGENTS.md for the rules and the decisions already taken.

It produces one file, `amiarcadia.chimeraCore`: the pinned
DroidArcadia console engine (extern/amiarcadia, with numbered
patches cutting the coin-ops out and the third-party WinArcadia
images that would violate copyright removed), a platform layer
(waterbox/platform.c) in place of upstream's android.c, integer
sound including the Elektor AY-3-8910 pair, trace and memory
watches, the package declarations and 26 language tables, and
three machines:

- **Arcadia 2001** (machine `ARC2001`): Signetics 2650 + 2637 UVI,
  NTSC or PAL, 128x208 picture.
- **VC 4000** (machine `VC4000`): Signetics 2650 + 2636 PVI, PAL or
  NTSC, 128x200 picture.
- **Elektor TV Games Computer** (machine `ELEKTOR`): Signetics
  2650 + 2636 PVI + AY-3-8910 pair, PAL or NTSC, 128x200
  picture, loaded from TVC cassettes (`.tvc`).

Each player has a two-axis analogue stick (declared axes, with
direction buttons merged over them), a Fire button wired to keypad
2 as on the hardware, and a 12-key keypad; the console adds Start,
Option and Select panel keys.

Explicitly out, per the owner's instruction of 2026-12-13:

- Zaccaria coin-ops (Astro Wars, Galaxia, Laser Battle, Lazarian).
- Kitronix coin-ops (Malzak 1, Malzak 2).

A COS snapshot naming one is refused by name at load, and the gate
proves it. Also out: every other WinArcadia machine (trainers,
computers, Pong systems, Type-right). Upstream's terms are non-commercial use
only (see licenses/amiarcadia.txt). The repository is published at
https://github.com/CloakTheLurker/chimera-core-amiarcadia with packages on its
Releases page; the roster row in Chimera is the owner's to decide.

## Build and test

```sh
git submodule update --init
meson setup build/meson-native -Dminibox_dir=<miniBox> && ninja -C build/meson-native
waterbox/setup-guest.sh -m <miniBox> && ninja -C build/meson-guest
waterbox/build-package.sh -r <chimera checkout>
CHIMERA_ROOT=<chimera checkout> bash waterbox/run-gate.sh
```

This core is built on Linux (in WSL on this machine); see
docs/BUILDING.md. Run the gate before every commit that touches
what it covers, and say in the commit what it printed.
