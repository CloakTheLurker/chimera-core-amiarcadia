# AmiArcadia core for Chimera - scope

WinArcadia (Amigan, by James Jacobs) is a multi-emulator for
Signetics 2650-based machines. This scope wraps its console subset
as a Chimera (https://github.com/ToolAssisted-run/chimera) core,
modelled on chimera-core-minima68 and chimera-core-z80tvgame: one
`waterbox/cinterface.cpp` around the machine, native and guest
builds from the same sources, a run-native/run-wbx gate harness,
and a package built with `waterbox/build-package.sh -r
<chimera-csx checkout>`. It produces one file,
`amiarcadia.chimeraCore`.

Owner's instruction for this scope (2026-12-13): scope the
AmiArcadia core, excluding Zaccaria and Kitronix coin-ops. That
exclusion is load-bearing below, not a footnote: upstream carries
the coin-ops inside the same machine files as the consoles, so
"leave them untested" is not an exclusion - they have to be cut
out of the taken code, the ROM table, and the machine list, and
the gate has to prove a coin-op ROM is refused.

## The machines

Three machines in one package:

- **Arcadia 2001** (machine `ARC2001`): the Emerson Arcadia 2001
  family (Bandai, Grandstand, Intervision, Leisure-Vision,
  Leonardo, MPT-03, Ormatu, Palladium, Tele-Fever, Tunix, and the
  other rebadges upstream lists), c. 1982. Signetics 2650 CPU,
  Signetics 2637 UVI video/sound chip. Region setting: NTSC
  default (60 pictures a second), PAL selectable (50).
- **VC 4000** (machine `VC4000`): the Interton VC 4000 family
  (Acetronic, Hanimex, Prinztronic, Radofin, Rowtron, Soundic,
  Voltmace, Waddingtons, and the rest), c. 1978. Signetics 2650,
  Signetics 2636 PVI (the earlier sibling of the 2637). Region
  setting: PAL default (50), NTSC selectable (60).
- **Elektor TV Games Computer** (machine `ELEKTOR`): the 1979
  hobby-module computer on the same 2650 and 2636 PVI as the VC
  4000, with an expanded memmap carrying an AY-3-8910 pair.
  Region setting: PAL default (50), NTSC selectable (60). Loads
  TVC cassettes (`.tvc`).

All three are declared as the `machine` enum setting, with a
`region` enum setting (NTSC/PAL) shown for each. The frontend takes
the frame rate from the core's `GetVsyncNumerator/Denominator` (the
chimera-core-ares pattern), so PAL projects in any machine run at
50 and NTSC at 60 from the same package.

### Excluded: Zaccaria and Kitronix coin-ops

Not in the package, in any form:

- Zaccaria (1979-1981): Astro Wars, Galaxia, Laser Battle,
  Lazarian.
- Kitronix (c. 1981): Malzak 1, Malzak 2.

In upstream terms that means all of these stay out of the package:
the files `zaccaria.c/.h`, `malzak.c/.h` and `coin-ops.c`; the
memmaps `MEMMAP_ASTROWARS`, `MEMMAP_GALAXIA`, `MEMMAP_LASERBATTLE`,
`MEMMAP_LAZARIAN`, `MEMMAP_MALZAK1`, `MEMMAP_MALZAK2` (memmaps
9-14 in `da.h`); the coin-op branches such branches force into the
shared files (`2650.c` and `pvi.c` both switch on those memmaps);
the coin-op entries in the per-game ROM table (`games.h`); the
bezels, overlays, DIP-switch and hi-score machinery; and any
coin, 1UP/2UP or cabinet button in the declared controls. The
240x240 coin-op box size and the `coinop` flag in upstream's
machine table go with them.

A ROM that upstream identifies as one of these six titles is
refused at load with the reason named, like an oversize ROM in
the other cores: the gate carries this as its own leg. Nothing
about the coin-ops is deferred into the core and left switchable:
if they are ever wanted, that is a new scope and a new decision,
not a setting in this package.

### Out

Nothing is deferred: the Elektor TV Games Computer
(1979) ships as the third machine (see The machines). It
shares the 2650 and the 2636 PVI with the VC 4000 (upstream
memmaps E basic and F expanded, `elektor.c`), and its
cassette format, BIOS variants and AY sound shipped with it.

Out of this package entirely (upstream machines, none of them
console-overlays of the machines above): PIPBUG/BINBUG machines,
Signetics Instructor 50, Signetics TWIN, Central Data 2650,
PHUNSY, Ravensburger Selbstbaucomputer, Hofacker MIKIT 2650,
AY-3-8500/8550/8600 Pong systems, VTech Type-right. Each brings
tape, printers, floppies or a full keyboard; none is a variant
of the machines above, and taking any of them in would
roughly double the core.

## What is taken from upstream, and the licence problem

There is no separable upstream "core library" the way Minima68's
`core/` or libgambatte are separable. WinArcadia 37.11 is a Win32
program (GUI, DirectInput, resources) with the machine code
interleaved in it. Two upstream facts shape this scope:

1. The same author ships **DroidArcadia**, whose `cpp/` tree is
   the shared C engine with the GUI stripped out: `2650.c`,
   `pvi.c`, `arcadia.c`, `interton.c`, `elektor.c`, `formats.c`,
   `engine.h`, `da.h`, `games.h`. A third party has already
   proved these files separable: the `warmenhoven/amiarcadia`
   libretro fork builds them as a RetroArch core (Arcadia 2001,
   VC 4000 and Elektor, plus - excluded here - the Zaccaria and
   Malzak coin-ops), replacing `android.c`'s JNI platform layer
   with a libretro shim. Our `waterbox/cinterface.cpp` takes
   that platform layer's place.
2. The separable files are coupled by globals, not by an object:
   `da.h` declares the machine state as exported globals
   (`memory[32768]`, `cycles_2650`, `machine`, `memmap`,
   `whichgame`, ...), `engine.h` is a 4,800-line header of
   tables, and the timing is done in doubles (`cpf` cycles per
   frame, a float pixels-per-cycle accumulator in `pvi.c`).
   The libretro fork carries no licence file; its README states
   the upstream terms as **non-commercial use only**, and we
   found no SPDX licence in the fork to contradict that.

That licence position is an owner's decision, stated here before
any code is taken, following the other cores' rule that anything
a licence does not plainly allow is theirs to decide. The three
routes, in the order this scope recommends trying them:

- **Route B (recommended if the licence is cleared): extract.**
  Vendor only the DroidArcadia console files above, pinned at a
  named commit of the author's own source release (preferred) or
  of the libretro fork if the author's release cannot be pinned
  that way. Never edited in place: every change is a numbered
  patch in `patches/` - cutting the coin-op memmaps and branches
  out of `2650.c`/`pvi.c`/`da.h`, trimming `games.h` to console
  entries, removing the libretro/Android remnants, and
  integerising the frame and pixel timing - and
  `waterbox/apply-patches.sh` must say "already applied" after.
- **Route C (fallback if the licence is not cleared): fresh
  machine.** Write the 2650, 2636 PVI and 2637 UVI for this
  repository, the way chimera-core-z80tvgame wrote its machine,
  reading the Signetics data books, the console coding guide and
  MAME's GPL-2+ `arcadia` driver as references and copying no
  code from any of them. This is the larger job (the PVI/UVI
  register model alone is over a hundred registers) and it
  forfeits upstream's per-game knowledge, but it has no licence
  exposure and its timing is integer from the start.
- **Route A (rejected): wrap WinArcadia itself.** The Win32
  program is GUI-first (ReAction on Amiga, Win32 on Windows),
  host-timed, and its machine files are the DroidArcadia ones
  grown together with `ibm.h`/`aa.h` host headers. There is
  nothing to gain over Route B except the parts we must not
  ship anyway.

MAME's driver is kept as an independent oracle either way: it
documents the Arcadia memory map, the built-in character set
(read from a Palladium machine), the UVI sound clock (15,734 Hz
NTSC, 15,625 Hz PAL, a 9-bit LFSR with taps at bits 0 and 4) and
the keypad wiring. It is GPL-2+, so it is read, not copied,
under both routes.

Nothing from another emulator - no movie, snapshot, save or
other file - enters this repository, even for a test, as in the
other cores.

## The machines

### Common: the Signetics 2650

An 8-bit CPU addressing 32 KB, of which the consoles wire 13
address lines (8 KB of space, everything above mirrored - see
the maps below). Reset starts execution at $0000. Two pins
matter to the wrapper:

- **SENSE**: games read the vertical-blank state through it
  (it is logic 1 in VBLANK on the Arcadia). Frame synchronisation
  in console software is polling SENSE, not taking an interrupt,
  so the wrapper must model SENSE against the cycle count within
  the frame, instruction by instruction - not just raise a vsync
  at the frame's end. Whether interrupts are wired at all is
  per-family (MAME: "interrupts are not supported" on the
  Arcadia); upstream's `checkinterrupt` path is taken only where
  the hardware has it, verified per machine during the build.
- **FLAG**: selects which joystick potentiometer pair the PVI's
  analogue-to-digital converters are reading. Input (below)
  lives or dies by getting this right.

The 2650's instruction timing is cycle-counted in upstream
(`cycles_2650` advances 6/9/12 a register/memory cycle). The
wrapper steps one instruction at a time and stops at the frame
boundary, the minima68/z80tvgame pattern; an instruction that
crosses the boundary finishes inside the ending frame.

### Arcadia 2001 (2637 UVI)

From MAME's driver header and the UVI datasheet summary in its
video file, cross-checked against upstream `arcadia.c`:

- CPU clock: 894,886.25 Hz NTSC (3,579,545 pixel clock / 4),
  886,723.75 Hz PAL (3,546,895 / 4) - verified against the
  coding guide's clock table and upstream's `update_margins`;
  see Frame timing for the exact frame rates. MAME's
  895,000 Hz (3,580,000/4) is the same clock rounded.
- Memory: $0000-$0FFF cartridge ROM block 1; $2000-$2FFF block 2
  on 8K cartridges (Jungler and the other long carts; the Golf
  cartridge's extra block sits at $4000 instead, and Palladium
  machines map the mirrors differently - upstream memmaps G
  Emerson, H Tele-Fever, I Palladium). The UVI window is
  $1800-$1BFF inside the 8 KB space, mirrored above $2000.
  RAM is 512 bytes usable of the 1K fitted.
- Inside the UVI window: $1800-$18CF upper screen (13 lines of
  16 characters), $18D0-$18EF user RAM, $18F0-$18F7 sprite
  x/y coordinates, $18F8-$1908 UVI registers, $1980-$19BF the
  eight user-defined characters, $19F8-$19FF registers,
  $1A00-$1ACF lower screen, $1AD0-$1AFF user RAM.
- Picture: 16x26 characters of 8x8 (128x208), 2 colours per
  character from 4 palette pairs (screen colour in $19F9 bits
  0-2, character colour bits 3-5; per-character colour from the
  top two bits of each screen byte). $19F8 bit 6 halves the
  picture to 16x13 (the lower page becomes program RAM); bit 7
  is the block-graphics mode in which a line starting at $C0 or
  above draws 3x2-pixel blocks. Character codes $00-$37 are the
  chip's built-in set (read from hardware by MAME; upstream
  carries the same table in `arcadia.h`); $38-$3F are the
  user-defined characters. Four sprites, 8x8 or 8x16 ($19FA/$19FB
  size bits), drawn from the first four user-defined character
  slots. Sprite coordinates (verified 2026-12-13 against both
  upstream's renderer and MAME's code - the two agree once the
  margins cancel): screen column = regX - 43 - ($18FE >> 5),
  screen row = 1 + $18FC - regY, both relative to the background
  origin ($18FE bits 5-7 are the horizontal scroll, $18FC the
  vertical scroll register). MAME's header comment ("subtract
  16 from y") is stale against its own code.
- Collisions: $19FC (sprite vs background, bits 0-3) and $19FD
  (sprite vs sprite, six pairs), active low, reset to all-ones
  at the trailing edge of vertical blank (upstream's
  `unvblank`, the datasheet's wording), and read-once: a read of
  $19FC-$19FF returns the value and resets the register
  (to $FF on the Arcadia). Software-visible, so the wrapper
  computes them during the frame's render, exactly as the chip
  does, and the test program reads them back.
- Sound: one channel in the UVI. Pitch byte $18FD (bits 0-6),
  volume and mode in $18FE (bits 0-2 volume, bit 3 sound on,
  bit 4 noise on; bits 5-7 are the row delay in the datasheet's
  account). Tone at the display line rate divided by
  2*(pitch+1), noise from the 9-bit LFSR. MAME's refined clocks
  (15,734 Hz NTSC / 15,625 Hz PAL) and its LFSR initial state
  keeping sample noise in sync are noted as reference numbers;
  the wrapper resamples to 32,768 Hz with integers, the house
  rule, so native and guest agree bit for bit.
- Panel and keypads: $1908 carries the console keys (bit 0
  Start, bit 1 Option, bit 2 Select/Difficulty). Each player's
  12-key keypad (rows 1/4/7, 2/5/8/0, 3/6/9/Enter/Clear as the
  matrix falls out) is read at $1900-$1902 (player 1) and
  $1904-$1906 (player 2), topmost key at bit 3. The side fire
  buttons are wired to keypad **2** - there is no separate fire
  bit - and the wrapper's Fire button must therefore press
  keypad 2, not invent a line. Palladium adds four keys a
  player at $1903/$1907; here they read as no key (no console
  we target needs them to boot, and the keypad has no Chimera
  buttons to spare for keys no movie can use - recorded here so
  the omission is a decision, not an accident).

### VC 4000 (2636 PVI)

From upstream `interton.c`/`pvi.c` and the coding guide:

- PVI base $1F00 in the 8 KB space; $1600-$17FF mirrors
  $1E00-$1FFF, $2000 and up mirrors $0000-$1FFF, with a tertiary
  mirror on the PVI registers themselves (`$1C0A`/`$1C0B` are
  semi-mirrored). The 2636 exposes 108 registers - picture
  control, four objects, sound, collisions, two analogue reads,
  roughly 37 bytes of general RAM - and the console adds an
  effects latch (74LS378) driven from CPU memory writes: sound
  on/off, white noise on/off, explosion, four volume levels,
  and a background-invert bit.
- Cartridge memmaps A-D by size: A 2K ROM/no RAM, B 4K/no RAM,
  C 4K + 1K cartridge RAM, D 6K (5.5K usable) + 1K. Above
  $1E00: $1E80 is a hardware register, $1E88-$1E8E read-only
  hardware registers, $1FFF a randomiser upstream already
  replaces with a deterministic substitute - the wrapper must
  keep a deterministic source there (a seeded counter in guest
  memory), never host randomness.
- **No console BIOS** (verified 2026-12-13, correcting the
  first draft of this scope): the 287 bytes upstream copies to
  $0000-$011E (`i_bios`, and `a_bios`'s 348 on the Arcadia) are
  the author's own stub test programs, loaded only when no
  cartridge is present (`usestubs` in the WinArcadia tree). A
  cartridge load overwrites them from $0000 up, and cartridge
  code runs at $0000. Neither console needs a firmware file
  slot. The stubs themselves are not shipped: Chimera projects
  always load a ROM file, and ours is the test program.
- Picture: the 2636 draws a background grid, four objects and
  score digits much like the 2637 but not identically (upstream
  renders `newpvi` for Interton/Elektor and `uvi` for Arcadia).
  The active window is verified in upstream's pixel code: the
  grid occupies PVI x 32-159 by y 20-219, i.e. a canonical
  **128x200** picture, matching the console's published
  resolution. Upstream's own display buffer is a wider crop
  (164 wide including margins, region-dependent height) - not
  taken. The package reports its live size per machine via
  `GetVideoWidth/GetVideoHeight` (the chimera-core-ares
  pattern): 128x208 for ARC2001, 128x200 for VC4000, config
  capacity 128x208. Display aspect 4:3 for both.
- Interrupts: the 2636 raises an interrupt at vertical blank
  (vector $0003, taken when the CPU's II bit is clear, cleared
  at the trailing edge of VRST per the datasheet) - upstream's
  `pvi_vblank` sets it. The VC 4000 wrapper raises it at the
  vblank boundary below; the Arcadia's UVI does not (sense
  only). Cartridges that enable interrupts and wait on them
  per frame depend on this; the test program covers it.

### Elektor TV Games Computer (2636 PVI + AY-3-8910 pair)

The 1979 hobby-module computer on the same 2650 + 2636 as the
VC 4000, with an expanded memmap carrying a pair of AY-3-8910
sound chips. Machine `ELEKTOR`, PAL default (NTSC also runs).
Upstream's `elektor.c`/`elektor.h` compile unpatched; the
Elektor ROM-table entries stay in `games.h`, used for memmap
and BIOS-variant identification only (the test program is
this repository's own, so `games.h` needs no patch).

Loading is TVC cassettes (`.tvc`), not cartridges: magic $02,
load address, start address, then the program. The default
memmap is F expanded (E basic where the table says so); room
is 12 KB. A raw `.bin` on the Elektor machine is refused as
the wrong format, and an over-long cassette is refused - the
gate carries both legs. The test program loads at $0900 with
a boot jump at $0900 and the interrupt-handler jump at $0903:
the monitor vectors the frame-1 vblank interrupt through
($08B9) = $0903, and the reset trampoline at $8BD jumps to
the TVC start address.

The picture is the same 128x200 PVI window as the VC 4000,
rendered by upstream's `newpvi` and cropped the same way.
Input reuses the VC 4000 keypad/paddle/console model (Fire is
keypad 2, directions force paddle extremes). The paddle
register reads the X axis: P1 Right reaches digipos top 225,
P1 Left digipos bottom 1, centre 111 (the per-title Enterprise,
Hamish and Launching overrides in `configure` keep
upstream's 0/1 scale for those titles).

Sound adds the AY pair on expanded machines: 6 tone and 6
noise voices as integer square waves at 110837/pitch Hz, the
envelope bit reading as full volume exactly as upstream
approximates it. Pitch 0 is voiced as pitch 1; a noise voice
with pitch 0 stays silent. The gate's sound leg pokes the AY
amplitude silent mid-run and checks the mix changes.

Timing follows upstream's per-title `cpl`: the Elektor default is 226
(set by `elektor_setmemmap`; with 227 the bottom-left BIOS digits are
not always visible), a known title's `games.h` entry overrides it
(Lotto 226, Hanoi 223), and a known Elektor title whose stored cpl is
0 gets 227 as upstream `configure` does (CargoShip). An Elektor frame
therefore runs a touch short of the nominal PAL 17,706 cycles - about
17,646 on the test program (unknown CRC, default 226), program-dependent
through the cpl phase effect, with about 652.09 audio samples a frame
against the nominal 654. The gate pins the measured counts rather than
the derived rational.

### Input and lag

This is the part upstream's GUI-centric input model does not
carry over, and the scope's main design work.

The machines give each player: a two-axis analogue joystick
(potentiometers, read through the PVI converters under FLAG/MUX
control at $19FE/$19FF on the Arcadia, the $1Fxx paddle registers
on the VC 4000 and Elektor), a 12-key keypad, and a fire button that is
keypad 2. The console itself adds Start and Option/Select (and
a Reset that restarts the CPU at $0000, which Chimera provides by
reloading state, not by a button).

Analogue axes are real in CSX (verified 2026-12-13 in
`C:\chimera-csx`: the engine applies movie axis values through
`SetAxis` on advance and on seek, the movie format records them
per frame, and chimera-core-ares already declares axes in its
config). The package therefore declares four axes - P1/P2 stick X and Y,
range -128..127, neutral 0 - and maps them into the paddle
registers with upstream's digital scale (`machines[].digipos`:
centre byte 112, extremes 1 and 225 on the Arcadia 2001 and
VC 4000, centre 111 on the Elektor; the
per-axis direction of that scale is a build-time check against
the test program's echo). Digital directions are kept as well,
merged in the wrapper: a pressed Up/Down/Left/Right button
forces that axis to its extreme for the frame, whatever the
axis value says. A movie records both, and either alone replays
deterministically.

- Declared buttons per player (12 keypad keys, fire folded into
  keypad 2, four directions), named with their player so the
  frontend groups them under Player 1 / Player 2: P1 Up, P1 Down,
  P1 Left, P1 Right, P1 Fire, P1 Key0-Key9, P1 KeyClear,
  P1 KeyEnter, and the P2 set likewise. Plus console Start,
  Option and Select, and the four axes above.
- Self-centring sticks vary by console (the coding guide warns
  programmers about it): a game written for a non-centring stick
  reads paddle positions absolutely, which the axes serve
  directly. Per-game paddle corrections of the kind upstream's
  `games.h` carries (`paddleup`/`paddledown` per title - guest
  keys to synthesise from a held direction) are dropped: our
  directions and axes drive the paddles generically, and a
  title that needs a specific keypad key held is played with
  that keypad button, which the movie records. Upstream's
  per-title `startkey` auto-press drops for the same reason:
  Start and the keypad are declared buttons.
- The paddle and collision registers are read-once (see
  Collisions above; on the VC 4000 the read-once reset value
  is 0, on the Arcadia $FF - upstream's
  `machines[].readonce`). The wrapper preserves that; the
  test program reads twice and asserts the reset.
- $1FFF on the VC 4000 is a randomiser upstream serves from
  host `rand()` (`2650.c`'s RANDOM read path, unseeded). The
  wrapper replaces it with an LCG whose state is guest memory
  (a named patch): different steps in native and guest builds
  would break the gate's identical-output rule.

Lag reporting: a frame is not a lag frame when the program reads
a player input register ($1900-$1902/$1904-$1906, paddle reads, and
the VC 4000 equivalents) or polls SENSE for its frame sync -
the SENSE poll is how these games wait out a frame, so the
wrapper counts a SENSE read during vertical blank as an input
poll too. The exact register set per machine is verified against
upstream's read handlers while extracting; the principle (reads
the game makes to synchronise or sample its controls end lag)
is the other cores' rule.

### Sound

One channel, two sources mixed by the chip (tone, noise, or
tone-and-noise), at the UVI/PVI sound clock. The wrapper generates
it at 32,768 Hz with integer arithmetic like the other cores:
the LFSR and tone divider step by cycle time inside the frame,
samples are the share of each sample window the level was high,
duplicated to both channels. Upstream's float tone generator
(`generate_tone`/`generate_noise` at host rates) is not taken.
A `lowPass` project setting (bool, default on, one-pole integer
filter at about 1.5 kHz, state in guest memory, read at Init
only) follows the other cores.

## Frame timing

A frame is one full raster, never host time, as in every other
core. The exact rates are now frozen (verified 2026-12-13): the
coding guide's clock table and upstream's `update_margins` agree
on every figure, and MAME's rounder numbers (895,000 Hz, 60 Hz
screen) are approximations of the same clocks.

- NTSC: pixel clock 3,579,545 Hz, 227 pixels a line, 262 lines
  (59,474 pixels a frame). CPU clock = pixel/4 = 894,886.25 Hz;
  frame = 59,474/4 = 14,868.5 CPU cycles; frame rate =
  3,579,545/59,474 = 60.1867 Hz (upstream's `cpf` 14868.5 at
  60.18672).
- PAL: pixel clock 3,546,895 Hz, 227 pixels a line, 312 lines
  (70,824 pixels a frame). CPU clock = 886,723.75 Hz; frame =
  17,706 cycles exactly; frame rate = 3,546,895/70,824 =
  50.0804 Hz.

`GetVsyncNumerator/Denominator` exports those exact rationals
per region (the fuse/zxpoly pattern: the nominal 60/1 or 50/1
in the config is only the fallback). Frame n runs
`floor((n+1)*cycles) - floor(n*cycles)` cycles for NTSC
(14,868/14,869 alternating, Bresenham from the frame counter in
guest memory) and a flat 17,706 for PAL. The gate asserts the
counts. Audio samples per frame follow from the same rates at
32,768 Hz (about 544 NTSC, 654 PAL - capacity 1024 stands).

SENSE and VRST boundaries, verified against upstream's frame
loops (`uvi`/`newpvi`, identical structure) and the coding
guide: vertical blank starts 10 pixels (NTSC) or 6 pixels (PAL)
into line 0 and ends the same number of pixels into line 20
(NTSC) or 43 (PAL). In CPU cycles (4 pixels a cycle) that is
NTSC [2.5, 1137.5), PAL [1.5, 2441.75). The wrapper's integer
rule, frozen here so movies are stable: SENSE (PSU_S) is high
for an instruction when its starting cycle-in-frame is at
least the boundary rounded to nearest (3 and 1138 NTSC, 2 and
2442 PAL) and below the end boundary; upstream's own per-pixel
stepping samples sense at instruction starts too, within an
instruction of the same place. At the same boundaries the
wrapper also: writes the Arcadia's $18FF CHARLINE register
($FD in vblank, $FF after), resets the collision registers at
the trailing edge, and (VC 4000 only) raises the vblank
interrupt. The picture is rendered at the frame's end from the
UVI/PVI window (the named minima68 exception): games that
rewrite the screen mid-frame for beam effects (Alien Invaders
scrolls via $18FE/$18FF) get their final-line state, which is
what upstream's per-line renderer also ends the frame showing
in all but the raced lines; any title that visibly races is
recorded as a known limit, not fixed by simulating the beam
in this core.

## The wrapper (waterbox/cinterface.cpp)

One C++ file on the minima68/z80tvgame skeleton, native and
guest from the same sources. Under Route B it replaces
upstream's `android.c` platform layer: upstream's globals become
the guest-memory machine state (`memory[32K]` including ROM,
RAM and the PVI window, CPU registers and cycle counters, PVI
registers and collision latches, paddle and keypad bytes, the
deterministic randomiser counter, frame and audio counters).
The picture buffer, the input-poll flag, the trace buffer and the
watch table are ECL_INVISIBLE, so a savestate is the
guest memory copy and a Turbo seek stores the same bytes drawn
or not - the check every core now runs. Upstream's COS
serialisation and snapshot formats are not used.

Float state found in the taken files (the pixel accumulator in
`pvi.c`, `cpf`, the tone generator) is either integerised by
named patch or kept in guest memory as integers; a floating
point value that differs between the native and guest builds
would break the gate's bit-identical rule, so the gate's audio
and picture hashes are the proof, not an assumption.

Loading: ROM file slots `.bin` for the cartridge machines
(raw cartridge images) and `.tvc` for the Elektor (cassette
images: magic $02, load address, start address, then the
program). Upstream `formats.c`'s other containers - AOF, COS
snapshots, ZIP - are out.
A cartridge is copied into the 32K space at its memmap
addresses. Memmap selection, audited 2026-12-13 over upstream's
461-entry ROM table (136 Arcadia, 108 Interton, 217 Elektor -
kept whole, since the Elektor entries identify its memmap E/F
and BIOS variants):

- Arcadia: memmap G (Emerson) covers 131 titles; memmap I
  (all-ROM-except-UVI-window mirrors) covers 5 - Golf, Golf
  overdump, Dictionary in both language orders, and the
  author's 31K example. Size alone decides G (4K at $0000,
  second 4K at $2000, Golf's extra block mirrored at $4000 by
  upstream's load-time placement for its two dumps); the CRC
  table is needed only to pick I over G.
- VC 4000: A (76 titles, 2K) and D (3: Chess 2, the fixed
  Munch & Crunch, and the author's stub) follow from size.
  Between 2K and 4K, B (22 titles, no cartridge RAM) and C
  (7 titles, 1K RAM) cannot be separated by size; upstream's
  unknown-ROM default is C ("generally safer" - a B cartridge
  on C merely gains writable RAM nothing writes; a C cartridge
  on B loses its RAM and breaks). The trimmed CRC table
  (machine, memmap, CRC32, size - nothing else) separates B
  from C and I from G, and defaults everything unknown by the
  same size rules upstream uses.
- Coin-ops have no ROM-table entries at all upstream (they load
  as COS snapshots whose header byte names memmap 9-14). The
  wrapper recognises that header: a COS-headed image naming a
  coin-op memmap is refused as a coin-op by name, any other COS
  as an unsupported format. The gate carries both legs.
- No ROM is patched. Upstream's `patchrom` - trainer toggles,
  plus unconditional compatibility writes for a handful of
  console titles (Space Attack B/C, Space Squadron 2, Frogger,
  Monaco Grand Prix, Hobo, and a few RAM initialisations) -
  is dropped whole. A title that cannot run unpatched is a
  recorded known limit until a games-local run proves a named
  patch necessary, and then it enters as a numbered patch with
  its reason, never as a table edit.

`waterbox.config` declaration: machines `ARC2001`, `VC4000`
and `ELEKTOR`; settings `machine` (enum), `region` (enum
NTSC/PAL), `lowPass` (bool, default on); video capacity
128x208 with the live size from `GetVideoWidth/GetVideoHeight`
per machine (128x208 ARC2001, 128x200 VC4000 and Elektor),
nominal vsync 60/1 with the exact per-region rationals
exported; audio 32,768 Hz, capacity 1024 samples a frame, 2
channels; deterministic; no firmware. Controls and axes as
listed under Input; the tables in `cinterface.cpp` and
`waterbox.config` must agree, checked by the gate. Beside the core
the package carries the 26 language tables (`waterbox/languages/`,
English plus 25 translations with identical keys), `file_slots.json`,
`default_keybinds.json` and the licence texts.

## Savestate shape

miniBox saves guest memory, so a state is: the 32K memory array
(ROM included, immutable but present as in every other core),
CPU registers and cycle counters, UVI/PVI registers and objects,
collision latches, paddle/keypad bytes, panel keys, sound
divider and LFSR state, the randomiser counter, frame counter
and audio remainder. To prove in the gate: a save/load between
instructions continues identically, and a state stored after a
frame run with rendering off is byte-identical to the same frame
drawn.

## Tests (gambatte/minima68 rules: own test inputs, broken first)

- `tests/make-testprog.py` writes three 2650 programs of this
  repository's own, machine code assembled in the script (one per
  machine: Arcadia, VC 4000 and Elektor TVC): each draws built-in
  and user-defined characters, places a sprite, sets sound
  registers, echoes keypads, paddles and collisions into a results
  block, polls SENSE to count frames into RAM, and reads the
  collision registers twice for the read-once reset. The VC 4000
  and Elektor programs enable interrupts and count vblank
  interrupts in RAM; the Elektor cassette loads at $0900 with the
  boot jump at $0900 and the interrupt-handler jump at $0903, as
  the monitor vectors the frame-1 vblank through ($08B9). No game
  ROM is committed.
- Gate (run-native vs run-wbx): N frames -> identical BGRA
  picture hash, audio sequence and RAM dumps in both builds;
  savestate round-trip continues identically; the test programs
  boot to their expected pictures and frame counts under
  ARC2001-NTSC, ARC2001-PAL, VC4000-PAL and ELEKTOR-PAL; frame
  cycle counts assert the frozen rationals (14,868/14,869
  Bresenham NTSC, 17,706 PAL), with the Elektor test program's default
  cpl=226 raster measured around 17,646 and pinned by the gate; lag
  counts 0 when the program polls SENSE and reads its keypad every
  frame; a COS-headed image naming a Zaccaria memmap and one naming a
  Malzak memmap are refused by name; an oversize ROM, a raw `.bin`
  on the Elektor machine and an over-long TVC cassette are refused.
- Frontend test in real Chimera: project with the test program,
  run frames (including with axis values set), save/load,
  advance; `engine:turbo-states` check; PAL project reports
  the exact 3,546,895/70,824 vsync from the export.
- Games of yours (`tests/games-local/`, ignored by git): a
  spread of Arcadia and VC 4000 cartridges and Elektor `.tvc`
  cassettes run 2,000 frames through both runners to the same hash;
  a game passes when its 20 reports hold at least five different
  pictures or five different sound digests (music programs such as
  FurElise have a fixed title but changing sound). Elektor runs get
  extra key presses (Clear, Key7, Enter and Start) so keyboard-driven
  titles such as Lotto and Hanoi advance. Static `CargoShip.tvc`
  draws one picture and halts with no input or sound, and SKIPs by
  name like the static console cartridges. A skip is not a pass.
- Break the test on purpose once per leg (swapped paddle bits,
  wrong sprite offset, SENSE inverted, coin-op refusal removed)
  and see the gate fail before trusting it.

## Explicitly out

- Zaccaria and Kitronix coin-ops, as above: files, memmaps,
  ROM-table entries, bezels, DIP switches, hi-scores, coin
  buttons - all of it, with a gate leg proving refusal.
- Every other WinArcadia machine (trainers, computers, Pong,
  Type-right).
- Upstream's third-party WinArcadia images that would violate
  copyright (box art scans, overlay card photos, bezel art,
  hardware and product photos, game glyph icons and similar
  artwork clear the Wikimedia Commons threshold of originality);
  they are deleted from the working tree, and only the developer's
  own images, simple UI/machine icons, diagrams and cursor glyphs
  remain. See extern/UPSTREAM.md.
- Upstream's own-code/text/image container formats and ZIP
  loading in `formats.c`.
- Per-game hardware hacks from `games.h` beyond memmap and
  title identification, unless a named game cannot run without
  one (then: a named patch, a comment, a games-local leg). The
  audit (2026-12-13) found every `whichgame` branch in the
  taken files to be one of: input translation (dropped - the
  declared buttons/axes do it generically), display effects
  (dejitter, demultiplexing, undither colour tables for Escape
  and Robot Killer - dropped with those features), the demux
  prev-sprite bookkeeping including its Asteroids collision
  variant, or Golf's load-time mirror (kept, as memmap
  placement). `patchrom` is dropped whole, trainer and
  compatibility writes alike (see Loading).
- Sprite demultiplexing (upstream's flicker-reduction display
  trick): it changes the picture a TAS would record, so the
  core draws every sprite every frame as the chip does.
- Trace logger, registers panel and memory watches: on the
  CPU's fetch/read/write hooks, after the gate passed without
  them (shipped with the Elektor machine).
- The roster row in Chimera: the owner's. The repository is published
  at https://github.com/CloakTheLurker/chimera-core-amiarcadia under
  the non-commercial upstream terms.

## Verifications done (2026-12-13, before the build)

From upstream's own pages and source (WinArcadia 37.11 readme at
amigan.yatho.com; the DroidArcadia tree in the libretro fork,
cloned at 8ca27c925833fe0021475155512c7f467924f647 for this
pass), MAME's `arcadia` driver (GPL-2+), the Signetics coding
guide, and the CSX checkout at `C:\chimera-csx`. Source was
read and audited with scripts, not run: no program below has
been executed under this scope, and the fork's build was not
re-run here (the heavy-build helper would not spawn on this
machine during the pass; separability rests on the fork's own
build, item 2).

1. Machine list: WinArcadia emulates the Arcadia 2001 family,
   VC 4000 family, Elektor TV Games Computer, the trainers and
   computers listed above, the Zaccaria four and Malzak two
   coin-ops, AY-3-8500 Pong systems and the VTech Type-right.
   The six coin-ops are the owner's named exclusion.
2. Separability: the DroidArcadia `cpp/` files build without
   the Android GUI (the libretro fork does exactly this, with
   `LIBRETRO` guards in `da.h` and the platform layer in
   `android.c`/`src/libretro.c`), and the same files with the
   coin-op memmaps removed are the Route B take. The coupling
   is globals plus `engine.h` tables; no second platform
   dependency hides in `2650.c`/`pvi.c` beyond `da.h`.
3. Licence: no licence file in the libretro fork; its README
   gives upstream's terms as non-commercial use only. Route B
   therefore needs the owner's clearance or the author's
   written terms before a byte is vendored. This remains the
   owner's decision; verification cannot settle it.
4. Arcadia map, characters, sprites, collisions, keypad wiring
   (fire = keypad 2), read-once registers and sound clock:
   MAME's driver (`arcadia.cpp`, `arcadia_v.cpp`,
   `arcadia_a.cpp`) and upstream's `arcadia.c` agree on every
   address named above, and on the sprite conversion once the
   margins cancel (see Arcadia 2001). The character set:
   upstream's default table (no C64, no ROBSON, no IDEALIZED -
   all three are compile-time alternatives upstream documents
   as wrong or cosmetic) is glyph-for-glyph MAME's table, which
   MAME read from a Palladium's screen; both are hardware
   captures of the same chip ROM. Under Route B the table
   arrives with the vendored file; under Route C its licence
   position is the owner's, as flagged.
5. VC 4000 memmaps A-D, PVI base $1F00, the three-level
   mirroring, $1E80 effects latch, $1E88-$1E8E keypad/console
   reads: read in upstream `interton.c` directly. The supposed
   BIOS does not exist (see VC 4000): `i_bios`/`a_bios` are the
   author's stub programs, overwritten by any cartridge.
6. Rates frozen (see Frame timing): NTSC 3,579,545 pixels/s,
   59,474 a frame, 14,868.5 CPU cycles a frame, 60.1867 Hz;
   PAL 3,546,895, 70,824, 17,706, 50.0804 Hz. Coding guide
   clock table, upstream `update_margins`, and the arithmetic
   all agree; MAME's 895,000 Hz/60 Hz are roundings.
7. SENSE/VRST: blank is lines 0 to 20 (NTSC) / 43 (PAL) with
   the 10/6-pixel offsets, in both upstream frame loops and
   the coding guide; the rounded-cycle integer rule is in
   Frame timing. The VC 4000 also interrupts at vblank
   ($0003); the Arcadia does not.
8. VC 4000 picture: active grid PVI x 32-159, y 20-219 -
   128x200, from upstream's pixel code. Per-machine live
   video size is supported (ares `GetVideoWidth/Height`).
9. Input: analogue paddles via converters under FLAG control,
   12-key keypads, panel keys at $1908; `digipos` centre 112.
   Axes verified end to end in CSX (engine `session.cpp`
   applies `SetAxis` on advance and seek; the movie format
   and editor carry axis values; ares declares axes in its
   config). Read-once collision/paddle registers and the
   host-`rand()` randomiser at $1FFF (to be LCG-patched) are
   upstream behaviours, located in `2650.c`.
10. Memmaps audited over all 461 ROM-table entries (see
    Loading): G 131 + I 5 Arcadia; A 76, B 22, C 7, D 3
    Interton. Only I-vs-G and B-vs-C need the CRC table;
    unknown-ROM defaults match upstream's, including its
    "C is generally safer" for the B/C ambiguity. Coin-ops
    have no table entries: they arrive as COS snapshots
    naming memmap 9-14 in the header.
11. Per-game branches audited in every taken file (see
    Explicitly out): all are input translation, display
    effects, demux bookkeeping, or Golf's mirror. `patchrom`
    is trainers plus a handful of unconditional compatibility
    writes (Space Attack B/C, Space Squadron 2, Frogger,
    Monaco Grand Prix, Hobo, RAM inits); dropped whole.
12. PAL/NTSC in one package: chimera-core-ares already exports
    per-region vsync from the core; no engine change needed.

## Remaining for the build (not verifications of fact)

1. The licence route (owner's decision, item 3 above) and,
   under Route C, the character-set table's position.
2. The SENSE boundary rounding (3/1138 NTSC, 2/2442 PAL) is a
   frozen convention, one instruction wide against upstream's
   own sampling; the gate's test program asserts transitions
   at exactly those counts. Hardware truth at single-cycle
   grain is not recoverable from the sources and is not
   claimed.
3. Axis direction/scale into the paddle registers, and the
   Interton Tetris titles' different `digipos`, settled by
   the test program's echo leg on real runs.
4. Whether any title in the `patchrom` compatibility list
   (item 11) fails unpatched on a games-local run; each proof
   becomes a named patch.
5. The trimmed CRC table's region field, if any: the package keeps
   region a user setting (NTSC Arcadia, PAL VC 4000 and Elektor
   defaults) and uses the table for memmap only.

## Status: Route B built and gated; Elektor third machine; 26 languages

Route B was taken on the owner's instruction. The package builds
(native reference + miniBox guest, `check-wbx` clean) and, with the
local games in `tests/games-local/` (ignored by git: 9 Arcadia and
11 VC 4000 cartridges and 11 Elektor cassettes), the gate ends
**78 passed, 0 failed, 2 skipped** (the key-name check needs a
`key_codes.inc` CSX does not carry; CargoShip.tvc is a static picture
program skipped by name; without local games the game legs skip too).
The package carries the 26 language tables. The engine legs play the
test program in Chimera's own headless runner against the real
produced package.

Deviations from the frame model above, taken during the build and
recorded in AGENTS.md: the frame runner is upstream's
`uvi()`/`newpvi()` per-pixel loop (SENSE, collisions, CHARLINE and
the VC 4000 vblank interrupt land at the raster positions derived
in Frame timing, reconciled with the frozen cycle boundaries),
the picture is cropped from upstream's screen[] at the frame's
end, and patch 0004 restores the colltable writes DroidArcadia
dropped. The Elektor TV Games Computer ships as the third
machine (TVC cassettes, Philips and hobby-module BIOS
variants, AY-3-8910 pair as integer square waves, 128x200
picture, the $0903 interrupt contract); its default cpl=226 raster
runs about 17,646 cycles a frame against the nominal PAL
17,706, program-dependently (known titles use their games.h cpl),
and the gate pins the measured sound count rather than the derived
rational. The trace
logger and memory watches shipped with it, on the CPU's
fetch/read/write hooks. Known limits beyond the scope's list: the VC 4000
explosion effect is shaped noise while held, not upstream's
sampled burst; the Kaboom pitch-0 click is not played; Escape and
Robot Killer keep their undithered colours; the local cartridges
and Elektor cassettes in tests/games-local/ were run (the 10
playable Elektor cassettes through the gate, CargoShip verified
static and skipped by name), and upstream's third-party WinArcadia
images are removed (see extern/UPSTREAM.md).

## Effort estimate

Route B (licence cleared): repository skeleton on the minima68
template (meson native/guest, scripts, gate harness), vendoring
the trimmed DroidArcadia files: two to three days, most of it
the coin-op excision and its patches. Machine wrapper (frame
loop with SENSE, integer timing and sound, keypad/paddle/panel
input, both memmap families): three to four days. Test program
and gate, frontend run, games-local pass: three to four days.
Total roughly nine to twelve focused days. Route C (fresh
machine) adds about a week for the 2650+PVI/UVI written from the
data books, and forfeits upstream's per-title knowledge.
The Elektor machine with its trace/watches scope shipped after
the first build on the same pattern. The repository is published
at https://github.com/CloakTheLurker/chimera-core-amiarcadia; the
roster row in Chimera remains the owner's to decide.
