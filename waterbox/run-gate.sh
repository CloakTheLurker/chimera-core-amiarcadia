#!/bin/bash
# The core's tests. Each line says what was compared. The script ends with a
# count of tests that passed, failed and were skipped, and with an error if
# any failed. A skipped test is not a pass.
#
#   waterbox/run-gate.sh
#
# CHIMERA_ROOT=<a Chimera checkout> adds the package check (default key
# names, when the checkout names them) and the test that runs the package
# in Chimera's own headless runner.
#
# Needs the native build (meson setup build/meson-native ... && ninja) and
# the sandboxed core (waterbox/setup-guest.sh && ninja -C build/meson-guest):
# docs/BUILDING.md. And Python 3.
#
# WHAT RUNS WITH NO FILES OF YOURS: everything. tests/make-testprog.py
# writes 2650 test programs of this repository's own (Arcadia, VC 4000
# and Elektor TVC).
#
# WHAT NEEDS YOUR FILES (skipped without them):
#   tests/games-local/arc/*.bin  Arcadia 2001 cartridges (2000 frames each)
#   tests/games-local/vc/*.bin   VC 4000 cartridges
#   tests/games-local/elektor/*.tvc  Elektor TVC cassettes
#
# The ways a test passes on a broken thing that these are written against:
# a machine that did nothing agrees with itself, so a run is first checked
# to have counted its frames and changed its picture; the end of a run
# hides a run that went another way and came back, so runs are compared as
# a stream of digests; and a comparison that cannot fail proves nothing,
# so each "the same" has a run beside it that must come out different.
set -u
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/.." && pwd)"
native="$root/build/meson-native/run-native"
runwbx="$root/build/meson-native/run-wbx"
core="$root/build/meson-guest/core.wbx"
chimera_root="${CHIMERA_ROOT:-}"
games="$root/tests/games-local"
games_arc="$games/arc"
games_vc="$games/vc"

work="$(mktemp -d)"
if [ -n "${GATE_KEEP:-}" ]; then trap 'echo "work folder kept: $work"' EXIT; else trap 'rm -rf "$work"' EXIT; fi
ok=0; failed=0; skipped=0
report() {
	printf '%-24s %-6s %s\n' "$1" "$2" "$3"
	case "$2" in PASS) ok=$((ok + 1)) ;; FAIL) failed=$((failed + 1)) ;; *) skipped=$((skipped + 1)) ;; esac
}
check() {
	ck_test="$1"; ck_what="$2"; shift 2
	if "$@"; then report "$ck_test" PASS "$ck_what"; else report "$ck_test" FAIL "$ck_what"; fi
}
stream() { grep '^frame' "$1"; }
same() { [ -s "$1" ] && [ -s "$2" ] && cmp -s "$1" "$2"; }
differ() { [ -s "$1" ] && [ -s "$2" ] && ! cmp -s "$1" "$2"; }
field() { stream "$1" | tail -1 | awk -v f="$2" '{for (i = 1; i <= NF; i++) if ($i == f) { print $(i + 1); exit }}'; }
pictures() { stream "$1" | awk '{print $7}' | sort -u | wc -l; }
sounds() { stream "$1" | awk '{print $10}' | sort -u | wc -l; }
size() { stream "$1" | tail -1 | awk '{print $6}'; }
ra() { python3 "$root/tests/results.py" "$1" arc "$2" 2> /dev/null; }
rv() { python3 "$root/tests/results.py" "$1" vc "$2" 2> /dev/null; }
re() { python3 "$root/tests/results.py" "$1" elek "$2" 2> /dev/null; }
folder() {
	fd_name="$1"; fd_game="$2"; fd_settings="${3-{\}}"
	rm -rf "${work:?}/$fd_name"; mkdir -p "$work/$fd_name"
	cp "$fd_game" "$work/$fd_name/$(basename "$fd_game")"
	printf '{"game":["%s"]}' "$(basename "$fd_game")" > "$work/$fd_name/slots"
	printf '%s' "$fd_settings" > "$work/$fd_name/settings"
}
nat() { nt_out="$1"; nt_dir="$2"; shift 2; "$native" "$work/$nt_dir" "$@" > "$work/$nt_out.out" 2> "$work/$nt_out.err"; }
box() { bx_out="$1"; bx_dir="$2"; shift 2; "$runwbx" "$core" "$work/$bx_dir" "$@" > "$work/$bx_out.out" 2> "$work/$bx_out.err"; }
index() { "$native" "$work/$1" --frames 1 --list-panel 2> /dev/null | grep "'$2'" | head -1 | awk '{print $2}'; }
repeats() {
	awk -v a="$2" -v b="$3" -v n="$4" -v step="$5" '
		/^frame/ { f = $2; $1 = ""; $2 = ""; sub(/ lag [0-9]+$/, ""); line[f] = $0 }
		END {
			for (i = step; i < n; i += step) {
				if (!((a + i) in line) || !((b + i) in line) || line[a + i] != line[b + i]) exit 1
				seen++
			}
			exit seen > 0 ? 0 : 1
		}' "$1"
}

if [ ! -x "$native" ] || [ ! -x "$runwbx" ] || [ ! -f "$core" ]; then
	echo "not built: this needs build/meson-native/run-native and run-wbx, and build/meson-guest/core.wbx (docs/BUILDING.md)" >&2
	exit 1
fi

# ------------------------------------------------- the source and the package
patches="$(ls "$root"/patches/*.patch 2> /dev/null | wc -l)"
check "source:pinned" "extern/amiarcadia is the pinned commit, with the $patches patches of patches/" \
	sh -c "sh '$here/apply-patches.sh' > '$work/patches.log' 2>&1 && [ \"\$(git -C '$root' ls-files -s extern/amiarcadia | awk '{print \$2}')\" = \"\$(git -C '$root/extern/amiarcadia' rev-parse HEAD)\" ]"

stale=""
for src in "$here"/cinterface.cpp "$here"/platform.c "$root"/meson.build "$root"/patches/*.patch; do
	[ -e "$src" ] || continue
	[ "$core" -nt "$src" ] || stale="$stale $(basename "$src")"
	[ "$native" -nt "$src" ] || stale="$stale $(basename "$src")(native)"
done
check "package:fresh" "core.wbx and run-native are not older than their sources${stale:+ (older than:$stale)}" [ -z "$stale" ]

# ------------------------------------------------- the test program
progs="$work/progs"
mkdir -p "$progs"
python3 "$root/tests/make-testprog.py" "$progs/testprog-arc.bin" arc
python3 "$root/tests/make-testprog.py" "$progs/testprog-vc.bin" vc
python3 "$root/tests/make-testprog.py" "$progs/testprog-elek.tvc" elek
python3 "$root/tests/make-testprog.py" "$progs/nolag.bin" arc nolag
folder t "$progs/testprog-arc.bin"
folder q "$progs/nolag.bin"
folder tv "$progs/testprog-vc.bin" '{"machine":"VC4000","region":"PAL"}'
folder te "$progs/testprog-elek.tvc" '{"machine":"ELEKTOR","region":"PAL"}'

"$native" "$work/t" --frames 1 --list-panel > "$work/panel.out" 2> /dev/null
"$native" "$work/te" --frames 1 --list-panel > "$work/panel-elek.out" 2> /dev/null
check "package:controls" "the package's machine declares the core's own buttons, in the core's order, all live ($(grep -c '^panel' "$work/panel.out") of them)" \
	python3 - "$here/waterbox.config" "$work/panel.out" <<'PYEOF'
import json, sys
cfg = json.load(open(sys.argv[1]))
lines = [l for l in open(sys.argv[2]).read().splitlines() if l.startswith("panel ")]
panel = [l[l.index("'") + 1:l.rindex("'")] for l in lines]
live = [l[l.index("'") + 1:l.rindex("'")] for l in lines if l.endswith("active")]
want = cfg["machines"][0]["input"]["buttons"]
sys.exit(0 if panel == want and live == want else 1)
PYEOF
check "package:controls-elek" "the Elektor machine declares the same 37 buttons in the same order, all live" \
	python3 - "$here/waterbox.config" "$work/panel-elek.out" <<'PYEOF'
import json, sys
cfg = json.load(open(sys.argv[1]))
lines = [l for l in open(sys.argv[2]).read().splitlines() if l.startswith("panel ")]
panel = [l[l.index("'") + 1:l.rindex("'")] for l in lines]
live = [l[l.index("'") + 1:l.rindex("'")] for l in lines if l.endswith("active")]
want = cfg["machines"][2]["input"]["buttons"]
sys.exit(0 if panel == want and live == want else 1)
PYEOF

if [ -n "$chimera_root" ] && [ -f "$chimera_root/source/ui/qt/key_codes.inc" ]; then
	check "package:key-names" "every host key the package's default bindings name is a key Chimera knows: $(python3 "$root/tests/check-key-names.py" "$chimera_root" "$here/default_keybinds.json" 2>&1)" \
		sh -c "python3 '$root/tests/check-key-names.py' '$chimera_root' '$here/default_keybinds.json' > /dev/null 2>&1"
else
	report "package:key-names" SKIP "needs CHIMERA_ROOT, whose source names the keys Chimera knows"
fi

nat idle t --frames 200 --report 25 --dump-domain RAM "$work/idle.ram"
check "prog:runs" "the Arcadia test program runs: it counted $(ra "$work/idle.ram" frames) frames in 200 (sense seen $(ra "$work/idle.ram" senseSeen), sprite collision read $(ra "$work/idle.ram" collide1)), with $(pictures "$work/idle.out") different pictures in 8 reports, at $(size "$work/idle.out")" \
	sh -c "[ '$(ra "$work/idle.ram" frames)' = 200 ] && [ '$(ra "$work/idle.ram" senseSeen)' = 1 ] && [ '$(ra "$work/idle.ram" collide1)' = 254 ] && [ $(pictures "$work/idle.out") -ge 5 ] && [ '$(size "$work/idle.out")' = 128x208 ]"

nat idlev tv --frames 200 --report 25 --dump-domain RAM "$work/idlev.ram"
check "prog:runs-vc" "the VC 4000 test program runs: it counted $(rv "$work/idlev.ram" frames) frames in 200 at $(size "$work/idlev.out"), with $(pictures "$work/idlev.out") different pictures in 8 reports" \
	sh -c "[ '$(rv "$work/idlev.ram" frames)' = 200 ] && [ '$(size "$work/idlev.out")' = 128x200 ] && [ $(pictures "$work/idlev.out") -ge 5 ]"

nat int60 tv --frames 60 --dump-domain RAM "$work/int60.ram"
check "prog:interrupts" "the VC 4000 interrupts fire twice a frame (vblank and sprite-complete): $(rv "$work/int60.ram" interrupts) in 60 frames" \
	sh -c "[ '$(rv "$work/int60.ram" interrupts)' -ge 115 ] && [ '$(rv "$work/int60.ram" interrupts)' -le 121 ]"

nat idlee te --frames 200 --report 25 --dump-domain RAM "$work/idlee.ram"
check "prog:runs-elek" "the Elektor test program runs: it counted $(re "$work/idlee.ram" frames) frames in 200 (sense seen $(re "$work/idlee.ram" senseSeen), paddle at the Elektor centre $(re "$work/idlee.ram" paddle)), with $(pictures "$work/idlee.out") different pictures in 8 reports at $(size "$work/idlee.out")" \
	sh -c "[ '$(re "$work/idlee.ram" frames)' = 200 ] && [ '$(re "$work/idlee.ram" senseSeen)' = 1 ] && [ '$(re "$work/idlee.ram" paddle)' = 111 ] && [ $(pictures "$work/idlee.out") -ge 5 ] && [ '$(size "$work/idlee.out")' = 128x200 ]"

nat inte60 te --frames 60 --dump-domain RAM "$work/inte60.ram"
check "prog:interrupts-elek" "the Elektor vblank and sprite-complete interrupts fire twice a frame: $(re "$work/inte60.ram" interrupts) in 60 frames" \
	sh -c "[ '$(re "$work/inte60.ram" interrupts)' -ge 115 ] && [ '$(re "$work/inte60.ram" interrupts)' -le 121 ]"

fire="$(index t 'P1 Fire')"; key5="$(index t 'P1 Key5')"; kclear="$(index t 'P1 KeyClear')"; startb="$(index t Start)"
"$native" "$work/t" --frames 120 --press "$fire":60:60 --dump-domain RAM "$work/eb.ram" > /dev/null 2>&1
arc_fire="$(ra "$work/eb.ram" keysM)"
"$native" "$work/t" --frames 120 --press "$key5":60:60 --dump-domain RAM "$work/eb.ram" > /dev/null 2>&1
arc_key5="$(ra "$work/eb.ram" keysM)"
"$native" "$work/t" --frames 120 --press "$kclear":60:60 --dump-domain RAM "$work/eb.ram" > /dev/null 2>&1
arc_clear="$(ra "$work/eb.ram" keysL)"
"$native" "$work/t" --frames 120 --press "$startb":60:60 --dump-domain RAM "$work/eb.ram" > /dev/null 2>&1
arc_start="$(ra "$work/eb.ram" console)"
"$native" "$work/tv" --frames 120 --press "$fire":60:60 --dump-domain RAM "$work/eb.ram" > /dev/null 2>&1
vc_fire="$(rv "$work/eb.ram" keysM)"
"$native" "$work/tv" --frames 120 --press "$key5":60:60 --dump-domain RAM "$work/eb.ram" > /dev/null 2>&1
vc_key5="$(rv "$work/eb.ram" keysM)"
"$native" "$work/tv" --frames 120 --press "$kclear":60:60 --dump-domain RAM "$work/eb.ram" > /dev/null 2>&1
vc_clear="$(rv "$work/eb.ram" keysL)"
"$native" "$work/tv" --frames 120 --press "$startb":60:60 --dump-domain RAM "$work/eb.ram" > /dev/null 2>&1
vc_start="$(rv "$work/eb.ram" console)"
check "prog:buttons" "each button alone lands on its own keypad/panel bit and no other: Arcadia Fire/Key5/Clear/Start read $arc_fire/$arc_key5/$arc_clear/$arc_start, VC 4000 $vc_fire/$vc_key5/$vc_clear/$vc_start" \
	sh -c "[ '$arc_fire' = 8 ] && [ '$arc_key5' = 4 ] && [ '$arc_clear' = 1 ] && [ '$arc_start' = 1 ] && [ '$vc_fire' = 143 ] && [ '$vc_key5' = 79 ] && [ '$vc_clear' = 31 ] && [ '$vc_start' = 79 ]"

"$native" "$work/t" --frames 120 --axis 1:127:60:60 --dump-domain RAM "$work/eb.ram" > /dev/null 2>&1
arc_axis="$(ra "$work/eb.ram" paddle)"
"$native" "$work/tv" --frames 120 --axis 0:-128:60:60 --dump-domain RAM "$work/eb.ram" > /dev/null 2>&1
vc_axis="$(rv "$work/eb.ram" paddle)"
check "prog:axes" "the stick axes reach the paddle registers at their extremes: Arcadia Y full-down reads $arc_axis (digipos top 254), VC 4000 X full-left reads $vc_axis (digipos bottom 1)" \
	sh -c "[ '$arc_axis' = 254 ] && [ '$vc_axis' = 1 ]"

"$native" "$work/te" --frames 120 --press "$fire":60:60 --dump-domain RAM "$work/eb.ram" > /dev/null 2>&1
elek_fire="$(re "$work/eb.ram" keysM)"
"$native" "$work/te" --frames 120 --press "$key5":60:60 --dump-domain RAM "$work/eb.ram" > /dev/null 2>&1
elek_key5="$(re "$work/eb.ram" keysM)"
"$native" "$work/te" --frames 120 --press "$kclear":60:60 --dump-domain RAM "$work/eb.ram" > /dev/null 2>&1
elek_clear="$(re "$work/eb.ram" keysL)"
"$native" "$work/te" --frames 120 --press "$startb":60:60 --dump-domain RAM "$work/eb.ram" > /dev/null 2>&1
elek_start="$(re "$work/eb.ram" console)"
check "prog:buttons-elek" "the Elektor keypad answers like the VC 4000's: Fire/Key5/Clear/Start read $elek_fire/$elek_key5/$elek_clear/$elek_start" \
	sh -c "[ '$elek_fire' = 143 ] && [ '$elek_key5' = 79 ] && [ '$elek_clear' = 31 ] && [ '$elek_start' = 79 ]"

"$native" "$work/te" --frames 120 --axis 0:-128:60:60 --dump-domain RAM "$work/eb.ram" > /dev/null 2>&1
elek_axis="$(re "$work/eb.ram" paddle)"
check "prog:axes-elek" "the Elektor stick drives the same paddle register at the Elektor digital scale: X full-left reads $elek_axis (digipos bottom 1, centre 111)" \
	sh -c "[ '$elek_axis' = 1 ]"

nat lag q --frames 200 --report 100
check "prog:lag" "a frame is a lag frame when the program neither polls SENSE nor reads a control: the sense-polling program has $(field "$work/idle.out" lag) lag frames in 200, its twin that spins without polling has $(field "$work/lag.out" lag)" \
	sh -c "[ '$(field "$work/idle.out" lag)' = 0 ] && [ '$(field "$work/lag.out" lag)' = 200 ]"

mkdir -p "$work/snd-av" "$work/idle-av"
nat snd t --frames 600 --report 5 --press 4:100:400 --av-stream "$work/snd-av"
nat idleav t --frames 600 --report 5 --av-stream "$work/idle-av"
total="$(( $(wc -c < "$work/snd-av/audio.raw" 2> /dev/null) / 4 ))"
idle_total="$(( $(wc -c < "$work/idle-av/audio.raw" 2> /dev/null) / 4 ))"
idle_nonzero="$(python3 -c "import sys; d=open(sys.argv[1],'rb').read(); print(any(d))" "$work/idle-av/audio.raw" 2> /dev/null)"
expect_snd="$(python3 -c "print((600 * 59474 * 32768) // 3579545)")"
check "prog:sound" "600 frames hold $total samples (expected $expect_snd within a few, the exact pixel-clock rational), the same pressed or idle, and not silent ($idle_nonzero)" \
	sh -c "[ $total -ge $((expect_snd - 8)) ] && [ $total -le $((expect_snd + 8)) ] && [ $idle_total = $total ] && [ '$idle_nonzero' = True ] && cmp -s '$work/snd-av/audio.raw' '$work/idle-av/audio.raw'"

mkdir -p "$work/esnd-av" "$work/esnd-psg"
nat esnd te --frames 600 --report 5 --av-stream "$work/esnd-av"
nat esndpsg te --frames 600 --report 5 --poke 0x1D08:1:0:1:600 --av-stream "$work/esnd-psg"
etotal="$(( $(wc -c < "$work/esnd-av/audio.raw" 2> /dev/null) / 4 ))"
enonzero="$(python3 -c "import sys; d=open(sys.argv[1],'rb').read(); print(any(d))" "$work/esnd-av/audio.raw" 2> /dev/null)"
check "prog:sound-elek" "600 Elektor frames hold $etotal samples (the cpl=226 raster runs a touch short of the nominal PAL rational, program-dependently, so the count is pinned measured rather than derived), not silent ($enonzero), and muting the AY voice (PSG amplitude at \$1D08 poked to 0) changes the sound" \
	sh -c "[ $etotal -ge 391200 ] && [ $etotal -le 391310 ] && [ '$enonzero' = True ] && ! cmp -s '$work/esnd-av/audio.raw' '$work/esnd-psg/audio.raw'"

folder lpon "$progs/testprog-arc.bin"; printf '{"lowPass":true}' > "$work/lpon/settings"
folder lpoff "$progs/testprog-arc.bin"; printf '{"lowPass":false}' > "$work/lpoff/settings"
mkdir -p "$work/lpdef-av" "$work/lpon-av" "$work/lponbox-av" "$work/lpoff-av" "$work/lponrr-av"
lprun="--frames 600 --report 5 --press 4:100:400"
nat lpdef t $lprun --av-stream "$work/lpdef-av"
nat lponr lpon $lprun --av-stream "$work/lpon-av"
box lpon-box lpon $lprun --av-stream "$work/lponbox-av"
box lpon-rr lpon $lprun --rerecord --av-stream "$work/lponrr-av"
nat lpoffr lpoff $lprun --av-stream "$work/lpoff-av"
lpfirst="$(python3 -c "
import struct, sys
on = struct.unpack('<h', open(sys.argv[1], 'rb').read(2))[0]
off = struct.unpack('<h', open(sys.argv[2], 'rb').read(2))[0]
print(abs(on) * 4 <= abs(off) + 4)" "$work/lpon-av/audio.raw" "$work/lpoff-av/audio.raw" 2> /dev/null)"
check "prog:sound-filter" "with no setting given the sound is the filtered one (Low-pass on by default): its 600 frames hold the same $(($(wc -c < "$work/lpon-av/audio.raw" 2> /dev/null) / 4)) samples as explicit on and as off, the filtered first sample is a small fraction of the raw one's ($lpfirst), the filtered sound differs from the raw one, a state saved and loaded every frame continues it unchanged, the sandbox's filtered sound is the native one, and the machine's memory, picture and lag are the same filtered or not" \
	sh -c "[ $(wc -c < '$work/lpdef-av/audio.raw') = $(wc -c < '$work/lpoff-av/audio.raw') ] && cmp -s '$work/lpdef-av/audio.raw' '$work/lpon-av/audio.raw' && cmp -s '$work/lpon-av/audio.raw' '$work/lponbox-av/audio.raw' && cmp -s '$work/lpon-av/audio.raw' '$work/lponrr-av/audio.raw' && ! cmp -s '$work/lpon-av/audio.raw' '$work/lpoff-av/audio.raw' && [ '$lpfirst' = True ] && awk '/^frame/ {print \$2, \$4, \$7, \$12}' '$work/lponr.out' > '$work/lpon.stream2' && awk '/^frame/ {print \$2, \$4, \$7, \$12}' '$work/lpoffr.out' > '$work/lpoff.stream2' && cmp -s '$work/lpon.stream2' '$work/lpoff.stream2'"

# ------------------------------------------------- native and sandbox, states
allrun="--frames 600 --report 10 --press 0:80:30 --press 4:200:100 --press 34:400:5"
nat all t $allrun
nat idle10 t --frames 600 --report 10
box all-box t $allrun
box all-rerecord t $allrun --rerecord
box all-session t $allrun --session
for n in all all-box all-rerecord all-session idle10; do stream "$work/$n.out" > "$work/$n.stream"; done
check "prog:sandbox" "native and sandbox print the same $(wc -l < "$work/all.stream") digests of memory, picture and sound, with buttons pressed" \
	same "$work/all.stream" "$work/all-box.stream"
check "prog:presses-change-the-run" "the run with presses differs from the idle one" differ "$work/all.stream" "$work/idle10.stream"
check "prog:state-every-frame" "a state saved and loaded every frame changes nothing ($(cat "$work/all-rerecord.out" "$work/all-rerecord.err" | grep -o 'stateBytes=[0-9]*' | head -1 | sed 's/stateBytes=//') bytes a state)" \
	same "$work/all-box.stream" "$work/all-rerecord.stream"
check "prog:state-other-box" "a state moved to a new sandbox half way changes nothing" \
	same "$work/all-box.stream" "$work/all-session.stream"
box rewind t --frames 1600 --report 5 --rewind --press 4:900:40 --press 4:1300:40
check "prog:state-rewind" "a state kept at frame 800 and loaded at 1200: the frames after the load repeat those after the save" \
	repeats "$work/rewind.out" 800 1200 380 5

allrune="--frames 600 --report 10 --press 0:80:30 --press 4:200:100 --press 34:400:5"
nat alle te $allrune
box alle-box te $allrune
for n in alle alle-box; do stream "$work/$n.out" > "$work/$n.stream"; done
check "prog:sandbox-elek" "native and sandbox print the same $(wc -l < "$work/alle.stream") Elektor digests of memory, picture and sound, with buttons pressed" \
	same "$work/alle.stream" "$work/alle-box.stream"

# ------------------------------------------------- the bus
nat bus t --frames 200 --report 25 --dump-domain RAM "$work/bus.ram"
stream "$work/bus.out" > "$work/bus.stream"; stream "$work/idle.out" > "$work/idle.stream"
check "prog:domain" "the RAM domain is the machine's 32 KB ($(( $(wc -c < "$work/bus.ram") )) bytes dumped), holding the program's results where it put them (frames $(ra "$work/bus.ram" frames), senseSeen $(ra "$work/bus.ram" senseSeen)), and dumping it changes nothing in the run" \
	sh -c "[ $(wc -c < "$work/bus.ram") = 32768 ] && [ '$(ra "$work/bus.ram" frames)' = 200 ] && cmp -s '$work/bus.stream' '$work/idle.stream'"

# ------------------------------------------------- breakpoints, watchpoints and trace
# The VC 4000 interrupt entry at $0003 (a BCTA to the handler), taken
# twice a frame (vblank + sprite-complete): 119 hits in 60 frames.
whits() { grep '^memcb-watch' "$1" | sed 's/.*hits=\([0-9]*\).*/\1/'; }
nat wex tv --frames 60 --memcb-scopes
box wex-box tv --frames 60 --memcb-scopes
nat wex0 tv --frames 60
for n in wex wex-box wex0; do stream "$work/$n.out" > "$work/$n.stream"; done
check "watch:exports" "the scopes answer: 'System Bus' (scope 0), replaceable 6 (reads and writes may be answered with a replacement byte); a run with the callback handed over but no watch added prints the plain run's digests and no hit, native and sandbox" \
	sh -c "grep -q '^memcb-scope 0 System Bus' '$work/wex.out' && grep -q '^memcb-scope 0 System Bus' '$work/wex-box.out' && grep -q '^memcb-replaceable 6' '$work/wex.out' && grep -q '^memcb hits 0' '$work/wex.out' && cmp -s '$work/wex.stream' '$work/wex0.stream' && cmp -s '$work/wex-box.stream' '$work/wex0.stream'"

nat wexe tv --frames 60 --memwatch exec:0:0x0003
box wexe-box tv --frames 60 --memwatch exec:0:0x0003
nat wexe0 tv --frames 60 --memwatch exec:0:0x0005
check "watch:execute" "an execute watch on the interrupt entry (\$0003): hits=$(whits "$work/wexe.out") in 60 frames, kind 0, in the sandbox too; the mid-instruction byte at \$0005 never hits" \
	sh -c "grep -Eq '^memcb-watch kind=0 scope=0 addr=3 hits=[0-9]+ value=0' '$work/wexe.out' && [ $(whits "$work/wexe.out") -ge 115 ] && grep '^memcb-watch' '$work/wexe.out' > '$work/wexe.watch' && grep '^memcb-watch' '$work/wexe-box.out' > '$work/wexe-box.watch' && cmp -s '$work/wexe.watch' '$work/wexe-box.watch' && grep -Eq '^memcb-watch kind=0 scope=0 addr=5 hits=0' '$work/wexe0.out'"

nat wxrw tv --frames 60 --memwatch read:0:0x1E88 --memwatch write:0:0x1000 --memwatch read:0:0x0003 --memwatch exec:0:0x0003
check "watch:read-write" "a read watch on the keypad (once a frame) and a write watch on the frame counter (once a frame, last value 60) both fire; a read watch on the interrupt entry does not fire for its opcode fetch, where the execute watch on it does" \
	sh -c "grep -Eq '^memcb-watch kind=1 scope=0 addr=1e88 hits=[0-9]+ ' '$work/wxrw.out' && grep -Eq '^memcb-watch kind=2 scope=0 addr=1000 hits=[0-9]+ value=0 last=60' '$work/wxrw.out' && grep -Eq '^memcb-watch kind=1 scope=0 addr=3 hits=0' '$work/wxrw.out'"

nat wval tv --frames 120 --press "$fire":60:200 --memwatch write:0:0x1000 --memwatch read:0:0x1E89
box wval-box tv --frames 120 --press "$fire":60:200 --memwatch write:0:0x1000 --memwatch read:0:0x1E89
check "watch:value" "hits carry the access's byte: the frame counter writes run to 120 at frame 120, and the mid-keypad reads go from \$0F idle to \$8F with Fire held (last 143), native and sandbox" \
	sh -c "grep -Eq '^memcb-watch kind=2 scope=0 addr=1000 hits=[0-9]+ value=0 last=120' '$work/wval.out' && grep -Eq '^memcb-watch kind=1 scope=0 addr=1e89 hits=[0-9]+ value=0 last=143' '$work/wval.out' && grep -Eq '^memcb-watch kind=2 scope=0 addr=1000 hits=[0-9]+ value=0 last=120' '$work/wval-box.out'"

nat wrwc tv --frames 60 --dump-domain RAM "$work/wrwc.ram"
nat wrw tv --frames 60 --dump-domain RAM "$work/wrw.ram" --memwatch write:0:0x1000 --memreplace write:0:0x1000:0
box wrw-box tv --frames 60 --dump-domain RAM "$work/wrw-box.ram" --memwatch write:0:0x1000 --memreplace write:0:0x1000:0
check "watch:replace-write" "every frame-counter write answered with 0: the counter never moves ($(rv "$work/wrw.ram" frames) against the control's $(rv "$work/wrwc.ram" frames)), sandbox the same" \
	sh -c "[ '$(rv "$work/wrw.ram" frames)' = 0 ] && [ '$(rv "$work/wrwc.ram" frames)' = 60 ] && cmp -s '$work/wrw.ram' '$work/wrw-box.ram'"

nat wrrc tv --frames 120 --press "$fire":60:30 --dump-domain RAM "$work/wrrc.ram"
nat wrr tv --frames 120 --press "$fire":60:30 --dump-domain RAM "$work/wrr.ram" --memwatch read:0:0x1000 --memreplace read:0:0x1000:0
box wrr-box tv --frames 120 --press "$fire":60:30 --dump-domain RAM "$work/wrr-box.ram" --memwatch read:0:0x1000 --memreplace read:0:0x1000:0
check "watch:replace-read" "every frame-counter read answered with 0: the program increments from 0 each frame and stores 1, so it ends at $(rv "$work/wrr.ram" frames) against the control's $(rv "$work/wrrc.ram" frames), sandbox the same" \
	sh -c "[ '$(rv "$work/wrr.ram" frames)' = 1 ] && [ '$(rv "$work/wrrc.ram" frames)' = 120 ] && cmp -s '$work/wrr.ram' '$work/wrr-box.ram'"

nat wld tv --frames 60 --memwatch exec:0:0x0003
box wld-box tv --frames 60 --memwatch exec:0:0x0003
box wld-rr tv --frames 60 --memwatch exec:0:0x0003 --rerecord
box wld-ss tv --frames 60 --memwatch exec:0:0x0003 --session
nat wld30 tv --frames 30 --memwatch exec:0:0x0003
check "watch:load" "a watch on the interrupt entry: a state saved and loaded every frame (rerecord) and the sandbox count them all ($(whits "$work/wld.out") hits in 60 frames, native and sandbox the same); in a new sandbox half way the invisible watch table is gone with the old machine, and the count stops at the swap ($(whits "$work/wld-ss.out"), the 30-frame run's count)" \
	sh -c "[ '$(whits "$work/wld-box.out")' = '$(whits "$work/wld.out")' ] && [ '$(whits "$work/wld-rr.out")' = '$(whits "$work/wld.out")' ] && [ '$(whits "$work/wld-ss.out")' = '$(whits "$work/wld30.out")' ] && [ '$(whits "$work/wld-ss.out")' -lt '$(whits "$work/wld.out")' ]"

nat wfull tv --frames 5 --memwatch-fill exec:0:65:0x2000 --memwatch-remove exec:0:0x2000:1 --memwatch exec:0:0x3000:2
check "watch:full" "the table holds 64 a kind: of 65 fills exactly one is refused (the 65th, printed), removing one at frame 1 makes room, and the refill at frame 2 is taken ($(grep -c 'memcb-add' "$work/wfull.out") adds)" \
	sh -c "[ \"\$(grep -c 'memcb-add .* = 0' '$work/wfull.out')\" = 1 ] && [ \"\$(grep -c 'memcb-add .* = 1' '$work/wfull.out')\" = 65 ]"

nat wany tv --frames 10 --trace-out "$work/wany.txt" --memwatch exec:0:any
nat wany5 tv --frames 5 --trace-out "$work/wany5.txt"
nat wanyr tv --frames 10 --memwatch exec:0:any --memwatch-remove exec:0:any:6
wany_hits="$(grep '^memcb hits' "$work/wany.out" | awk '{print $3}')"
wanyr_hits="$(grep '^memcb hits' "$work/wanyr.out" | awk '{print $3}')"
check "watch:any" "an any-address execute watch: one hit an instruction ($wany_hits hits = $(wc -l < "$work/wany.txt") traced lines in 10 frames), and removed at frame 6 it stops ($wanyr_hits = the 5-frame trace's $(wc -l < "$work/wany5.txt"))" \
	sh -c "[ '$wany_hits' = \"\$(wc -l < '$work/wany.txt')\" ] && [ '$wanyr_hits' = \"\$(wc -l < '$work/wany5.txt')\" ]"

nat wdet0 tv --frames 300 --report 10 --press 0:100:20 --dump-domain RAM "$work/wdet0.ram"
nat wdet tv --frames 300 --report 10 --press 0:100:20 --dump-domain RAM "$work/wdet.ram" --memwatch read:0:0x1000 --memwatch write:0:0x1000 --memwatch exec:0:0x0003
box wdet-box tv --frames 300 --report 10 --press 0:100:20 --dump-domain RAM "$work/wdet-box.ram" --memwatch read:0:0x1000 --memwatch write:0:0x1000 --memwatch exec:0:0x0003
for n in wdet0 wdet wdet-box; do stream "$work/$n.out" > "$work/$n.stream"; done
check "watch:determinism" "300 frames with presses, watched ($(grep '^memcb hits' "$work/wdet.out" | awk '{print $3}') hits) against unwatched: the same digests and RAM, native and sandbox - the callbacks change no byte" \
	sh -c "cmp -s '$work/wdet0.stream' '$work/wdet.stream' && cmp -s '$work/wdet0.stream' '$work/wdet-box.stream' && cmp -s '$work/wdet0.ram' '$work/wdet.ram' && grep -Eq '^memcb hits [1-9]' '$work/wdet-box.out'"

nat trn tv --frames 60 --report 10 --trace-out "$work/trn.txt"
box trb tv --frames 60 --report 10 --trace-out "$work/trb.txt"
nat troff tv --frames 60 --report 10
stream "$work/trn.out" > "$work/trn.stream"; stream "$work/trb.out" > "$work/trb.stream"; stream "$work/troff.out" > "$work/troff.stream"
check "trace:sandbox" "the trace the sandbox writes is the native trace ($(wc -l < "$work/trn.txt") lines in 60 frames, headed $(head -1 "$work/trn.out")), and tracing changes no frame digest against the untraced run" \
	sh -c "cmp -s '$work/trn.txt' '$work/trb.txt' && cmp -s '$work/trn.stream' '$work/troff.stream' && cmp -s '$work/trb.stream' '$work/troff.stream' && grep -q '^trace-header 2650: PC, bytes' '$work/trn.out'"

nat wexe-e te --frames 60 --memwatch exec:0:0x0003
box wexe-e-box te --frames 60 --memwatch exec:0:0x0003
check "watch:execute-elek" "an execute watch on the monitor's interrupt entry (\$0003, taken through the trampoline the loader installs): hits=$(whits "$work/wexe-e.out") in 60 frames, native and sandbox the same" \
	sh -c "[ '$(whits "$work/wexe-e.out")' -ge 115 ] && grep '^memcb-watch' '$work/wexe-e.out' > '$work/wexe-e.watch' && grep '^memcb-watch' '$work/wexe-e-box.out' > '$work/wexe-e-box.watch' && cmp -s '$work/wexe-e.watch' '$work/wexe-e-box.watch'"

nat wxrw-e te --frames 60 --memwatch read:0:0x1E88 --memwatch write:0:0x1000 --memwatch read:0:0x0003 --memwatch exec:0:0x0003
check "watch:read-write-elek" "on the Elektor the same keypad, counter and monitor-entry watches fire as on the VC 4000 (read of the opcode fetch is not a data read)" \
	sh -c "grep -Eq '^memcb-watch kind=1 scope=0 addr=1e88 hits=[0-9]+ ' '$work/wxrw-e.out' && grep -Eq '^memcb-watch kind=2 scope=0 addr=1000 hits=[0-9]+ value=0 last=60' '$work/wxrw-e.out' && grep -Eq '^memcb-watch kind=1 scope=0 addr=3 hits=0' '$work/wxrw-e.out'"

nat wdet0-e te --frames 300 --report 10 --press 0:100:20 --dump-domain RAM "$work/wdet0-e.ram"
nat wdet-e te --frames 300 --report 10 --press 0:100:20 --dump-domain RAM "$work/wdet-e.ram" --memwatch read:0:0x1000 --memwatch write:0:0x1000 --memwatch exec:0:0x0003
box wdet-e-box te --frames 300 --report 10 --press 0:100:20 --dump-domain RAM "$work/wdet-e-box.ram" --memwatch read:0:0x1000 --memwatch write:0:0x1000 --memwatch exec:0:0x0003
for n in wdet0-e wdet-e wdet-e-box; do stream "$work/$n.out" > "$work/$n.stream"; done
check "watch:determinism-elek" "300 Elektor frames with presses, watched ($(grep '^memcb hits' "$work/wdet-e.out" | awk '{print $3}') hits) against unwatched: the same digests and RAM, native and sandbox - the callbacks change no byte" \
	sh -c "cmp -s '$work/wdet0-e.stream' '$work/wdet-e.stream' && cmp -s '$work/wdet0-e.stream' '$work/wdet-e-box.stream' && cmp -s '$work/wdet0-e.ram' '$work/wdet-e.ram' && grep -Eq '^memcb hits [1-9]' '$work/wdet-e-box.out'"

nat trn-e te --frames 60 --report 10 --trace-out "$work/trn-e.txt"
box trb-e te --frames 60 --report 10 --trace-out "$work/trb-e.txt"
stream "$work/trn-e.out" > "$work/trn-e.stream"; stream "$work/trb-e.out" > "$work/trb-e.stream"
check "trace:sandbox-elek" "the Elektor trace in the sandbox is the native trace ($(wc -l < "$work/trn-e.txt") lines in 60 frames)" \
	sh -c "cmp -s '$work/trn-e.txt' '$work/trb-e.txt' && cmp -s '$work/trn-e.stream' '$work/trb-e.stream'"

# ------------------------------------------------- what is refused
mkdir -p "$work/none"
printf '{"game":[]}' > "$work/none/slots"; printf '{}' > "$work/none/settings"
nat none none --frames 1
check "refused:no-game" "a machine with no cartridge is refused, and says so" grep -q "Init failed.*error.no_file" "$work/none.out" "$work/none.err"
: > "$work/empty.bin"
folder empty "$work/empty.bin"
nat empty empty --frames 1
check "refused:empty" "an empty file is refused, and says so" grep -q "Init failed.*error.too_short" "$work/empty.out" "$work/empty.err"
python3 -c "open('$work/big.bin','wb').write(b'x' * 7000)"
folder big "$work/big.bin" '{"machine":"VC4000","region":"PAL"}'
nat big big --frames 1
check "refused:too-long" "a VC 4000 file longer than 6 KB is refused, and says so" grep -q "Init failed.*error.too_long" "$work/big.out" "$work/big.err"
python3 -c "
for name, mm in [('astrowars', 9), ('malzak1', 13)]:
    d = bytearray(64); d[0] = 0xBF; d[1] = 5; d[2] = 2; d[3] = mm
    open('$work/%s.bin' % name, 'wb').write(d)"
folder coinaw "$work/astrowars.bin"
nat coinaw coinaw --frames 1
folder coinmz "$work/malzak1.bin"
nat coinmz coinmz --frames 1
check "refused:coinop" "COS snapshots naming a Zaccaria (Astro Wars) or Kitronix (Malzak 1) memmap are refused by name" \
	sh -c "grep -q \"Init failed.*error.coinop.*Astro Wars\" '$work/coinaw.out' '$work/coinaw.err' && grep -q \"Init failed.*error.coinop.*Malzak 1\" '$work/coinmz.out' '$work/coinmz.err'"
python3 -c "open('$work/notvc.bin','wb').write(b'x' * 100)"
folder notvc "$work/notvc.bin" '{"machine":"ELEKTOR","region":"PAL"}'
nat notvc notvc --frames 1
check "refused:bin-on-elek" "a raw .bin on the Elektor machine is refused as the wrong format (Elektor loads TVC cassettes)" grep -q "Init failed.*error.bad_format" "$work/notvc.out" "$work/notvc.err"
python3 -c "open('$work/big.tvc','wb').write(bytes([2, 16, 0, 16, 0]) + b'x' * 13000)"
folder bigtvc "$work/big.tvc" '{"machine":"ELEKTOR","region":"PAL"}'
nat bigtvc bigtvc --frames 1
check "refused:too-long-elek" "a TVC cassette longer than 12 KB is refused, and says so" grep -q "Init failed.*error.too_long" "$work/bigtvc.out" "$work/bigtvc.err"

# ------------------------------------------------- Chimera's engine
runner="$chimera_root/build/dll/chimera-run"
package="$chimera_root/build/Cores/amiarcadia.chimeraCore"
if [ -n "$chimera_root" ] && [ -x "$runner" ] && [ -f "$package" ]; then
	mkdir -p "$work/proj"
	cp "$progs/testprog-arc.bin" "$work/proj/"
	python3 "$root/tests/make-project.py" "$package" "$work/proj/test.chimeraProject" 300 \
		"press=P1 Fire:199:101" "press=P1 Down:249:51" panel="$work/panel.out" -- game="$work/proj/testprog-arc.bin" > /dev/null
	"$runner" --project "$work/proj/test.chimeraProject" "$package" --files "$work/proj" --frames 300 \
		--dump "RAM=$work/engine.ram" > "$work/engine.log" 2>&1
	box eng t --frames 300 --press "$fire":200:101 --press "$(index t 'P1 Down')":250:51 --dump-domain RAM "$work/eng.ram"
	check "engine:project" "a project of the test program with presses plays in Chimera's headless runner to the sandbox runner's memory ($(wc -c < "$work/eng.ram" 2> /dev/null) bytes; the program saw Fire as keysM $(ra "$work/engine.ram" keysM) and Down as paddle $(ra "$work/engine.ram" paddle))" \
		sh -c "cmp -s '$work/engine.ram' '$work/eng.ram' && [ '$(ra "$work/engine.ram" keysM)' = 8 ] && [ '$(ra "$work/engine.ram" paddle)' = 254 ]"
	"$runner" --project "$work/proj/test.chimeraProject" "$package" --files "$work/proj" --frames 300 --count-input-polls \
		--dump "RAM=$work/polls.ram" --meta "$work/polls.meta" > "$work/polls.log" 2>&1
	polls=$(sed -n 's/^inputPolls=//p' "$work/polls.meta" 2> /dev/null)
	lags=$(sed -n 's/^lagFrames=//p' "$work/polls.meta" 2> /dev/null)
	check "engine:input-polls" "the program's reads of the controls reach Chimera as they happen: ${polls:-none} in 300 frames, ${lags:-?} of them lag frames, at the machine's recommended display aspect of $(sed -n 's/^aspect=//p' "$work/polls.meta" 2> /dev/null); the memory is the run's without counting" \
		sh -c "[ '${polls:-none}' != none ] && [ '${polls:-0}' -ge $(( 300 - ${lags:-300} )) ] && [ '${lags:-300}' -lt 300 ] && grep -q '^aspect=4:3' '$work/polls.meta' && cmp -s '$work/polls.ram' '$work/engine.ram'"
else
	report "engine:project" SKIP "needs CHIMERA_ROOT with build/dll/chimera-run and build/Cores/amiarcadia.chimeraCore"
	report "engine:input-polls" SKIP "needs CHIMERA_ROOT with build/dll/chimera-run and build/Cores/amiarcadia.chimeraCore"
	report "engine:project-elek" SKIP "needs CHIMERA_ROOT with build/dll/chimera-run and build/Cores/amiarcadia.chimeraCore"
fi

if [ -n "$chimera_root" ] && [ -x "$runner" ] && [ -f "$package" ]; then
	mkdir -p "$work/proje"
	cp "$progs/testprog-elek.tvc" "$work/proje/"
	python3 "$root/tests/make-project.py" "$package" "$work/proje/test.chimeraProject" 300 \
		"machine=ELEKTOR" "region=PAL" \
		"press=P1 Fire:199:101" "press=P1 Right:249:51" panel="$work/panel-elek.out" -- game="$work/proje/testprog-elek.tvc" > /dev/null
	"$runner" --project "$work/proje/test.chimeraProject" "$package" --files "$work/proje" --frames 300 \
		--dump "RAM=$work/engine-e.ram" > "$work/engine-e.log" 2>&1
	box eng-e te --frames 300 --press "$(index te 'P1 Fire')":200:101 --press "$(index te 'P1 Right')":250:51 --dump-domain RAM "$work/eng-e.ram"
	check "engine:project-elek" "an Elektor TVC project plays in Chimera's headless runner to the sandbox runner's memory ($(wc -c < "$work/eng-e.ram" 2> /dev/null) bytes; the program saw Fire as keysM $(re "$work/engine-e.ram" keysM) and Right as paddle $(re "$work/engine-e.ram" paddle))" \
		sh -c "cmp -s '$work/engine-e.ram' '$work/eng-e.ram' && [ '$(re "$work/engine-e.ram" keysM)' = 143 ] && [ '$(re "$work/engine-e.ram" paddle)' = 225 ]"
fi

# ------------------------------------------------- the programs of yours
# Detection: a cartridge's machine (and Arcadia region) come from the
# core's own CRC identification (SuggestSettings), not from the folder
# it happens to sit in - a stray Arcadia ROM in vc/ must not be run as
# a VC 4000. The folder is only the fallback for a ROM the table does
# not know. Discovery is by extension case-insensitively, deduplicated
# by content hash, so a .BIN matched by two case patterns (or copied
# into both folders) runs exactly once. The press sequence starts
# games the way a player would: console Start (34), Option/A (35),
# Fire/keypad-2 (4) held through play, keypad 1/2/Enter and digits,
# direction holds, and stick sweeps - several titles sit on a title
# screen until one of those lands. Four cartridges are excluded by
# name (owner's instruction, 2026-12-14): 31k, Mole, rainbow and
# ManualTestCartridge are static demo/test programs whose picture
# does not change under any start input; they SKIP by name rather
# than fail the picture count. CargoShip (Elektor) is the same kind
# of static picture program: it draws one picture at once and halts
# (no input read, no sound), so it SKIPs by name too. Elektor games
# get the extra key presses below (Clear, Key7 and Enter, plus the
# alternating Key7/Start) because its keyboard-based titles start
# and advance on keys the console sequence does not press.
found=0
seen_hashes=""
game_idx=0
while IFS= read -r g; do
	[ -f "$g" ] || continue
	ghash="$(sha1sum "$g" | awk '{print $1}')"
	case " $seen_hashes " in *" $ghash "*) continue ;; esac
	seen_hashes="$seen_hashes $ghash"
	found=1
	game_idx=$((game_idx + 1))
	n="$(basename "$g")"
	case "$n" in
	31k.bin|31K.BIN|Mole.bin|MOLE.BIN|rainbow.BIN|rainbow.bin|ManualTestCartridge.bin|MANUALTESTCARTRIDGE.BIN)
		report "game:$n" SKIP "excluded static demo/test cartridge (owner's instruction)"
		continue ;;
	CargoShip.tvc|CARGOSHIP.TVC)
		report "game:$n" SKIP "static picture program: draws one picture and halts (no input or sound)"
		continue ;;
	esac
	case "$g" in
	*/vc/*) fb_machine="VC4000"; fb_region="PAL" ;;
	*/elektor/*) fb_machine="ELEKTOR"; fb_region="PAL" ;;
	*) fb_machine="ARC2001"; fb_region="NTSC" ;;
	esac
	folder "probe-$game_idx" "$g"
	sugg="$("$native" "$work/probe-$game_idx" --suggest 2> /dev/null)"
	det_machine="$(printf '%s' "$sugg" | python3 -c 'import json, sys
print(json.load(sys.stdin).get("values", {}).get("machine", ""))' 2> /dev/null)"
	det_region="$(printf '%s' "$sugg" | python3 -c 'import json, sys
print(json.load(sys.stdin).get("values", {}).get("region", ""))' 2> /dev/null)"
	[ -n "$det_machine" ] || det_machine="$fb_machine"
	[ -n "$det_region" ] || det_region="$fb_region"
	folder "game-$game_idx" "$g" "{\"machine\":\"$det_machine\",\"region\":\"$det_region\"}"
	gp="--frames 2000 --report 100 --press 34:200:30 --press 4:300:300 --press 6:600:30 --press 35:800:30 --press 7:1000:30 --press 16:1500:30 --press 34:1700:30 --press 4:1200:300 --press 0:400:200 --press 3:700:200 --press 1:1000:200 --press 2:1300:200 --press 5:1500:30 --press 8:1600:30 --press 10:1700:30 --press 14:1800:30 --axis 0:127:400:100 --axis 0:-128:700:100 --axis 1:127:1000:100 --axis 1:-128:1300:100"
	if [ "$det_machine" = ELEKTOR ]; then
		gp="$gp --press 15:400:30 --press 12:500:30 --press 16:600:30 --press 12:700:30 --press 34:900:30 --press 12:1100:30 --press 34:1300:30 --press 12:1500:30"
	fi
	nat "game-$game_idx" "game-$game_idx" $gp
	box "game-$game_idx-box" "game-$game_idx" $gp
	stream "$work/game-$game_idx.out" > "$work/game-$game_idx.stream"; stream "$work/game-$game_idx-box.out" > "$work/game-$game_idx-box.stream"
	check "game:$n" "runs 2,000 frames as $det_machine/$det_region: $(pictures "$work/game-$game_idx.out") different pictures and $(sounds "$work/game-$game_idx.out") sound digests in 20 reports; the sandbox gives the native build's digests" \
		sh -c "{ [ $(pictures "$work/game-$game_idx.out") -ge 5 ] || [ $(sounds "$work/game-$game_idx.out") -ge 5 ]; } && [ $(wc -l < $work/game-$game_idx.stream) = 20 ] && cmp -s '$work/game-$game_idx.stream' '$work/game-$game_idx-box.stream'"
done <<EOF_GAMES
$(find "$games_arc" "$games_vc" -maxdepth 1 -type f -iname '*.bin' 2> /dev/null | sort)
$(find "$games/elektor" -maxdepth 1 -type f -iname '*.tvc' 2> /dev/null | sort)
EOF_GAMES
[ "$found" = 1 ] || report "game:*" SKIP "no .bin program in tests/games-local/arc or tests/games-local/vc, and no .tvc in tests/games-local/elektor"

echo
echo "$ok passed, $failed failed, $skipped skipped"
[ "$failed" -eq 0 ]
