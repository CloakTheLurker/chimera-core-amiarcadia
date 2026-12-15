#!/usr/bin/env python3
"""Writes the test programs (testprog-arc.bin, testprog-vc.bin,
testprog-elek.tvc) of this repository's own: Signetics 2650 machine
code, assembled by the small assembler below. They are nobody's games.

The console programs set up their video chip (Arcadia: 2637 UVI;
VC 4000: 2636 PVI), draw built-in and user-defined characters with a
sprite overlapping a background block, set the tone/noise registers,
enable the vblank interrupt (handler counting at the results), then
loop once per frame: wait for SENSE high, sample collisions (twice,
for the read-once reset), keypads, paddle and pitch echo into the
results block, wait for SENSE low, and count the frame. The Elektor
program is the VC 4000 program rebuilt at $0A00 with an AY PSG tone
added, wrapped as a TVC cassette. The gate presses buttons and axes
and checks the echoes in tests/results.py.

usage: make-testprog.py <out.bin> <arc|vc|elek> [nopad]

nopad writes the twin that never reads keypad or paddle (for the lag
test: it still polls SENSE, so on this core it is not a lag frame
either - the gate's lag leg compares against a program that does
neither by using --press-free runs and the harness's own counting;
see run-gate.sh).

Opcodes are the ones in upstream's dispatch (extern/amiarcadia
2650.c, whose case numbers are the opcode bytes). Address operands
are the 2650's: high byte (bit 7 = indirect, unused here) then low
byte, within the current 8K page; our code and data are in page 0.
Relative branches take a signed 7-bit displacement from abitrary
bit 6, so displacements are in [-64, 63]."""

import sys

CC = {"eq": 0, "gt": 1, "lt": 2, "un": 3}

# mnemonic, form -> opcode. Forms: i8 (immediate byte), a (absolute
# address), r (relative), - (none). Register operand Rn is in the text.
OPS = {
    ("LODI", "i8"): lambda n: 4 + n,
    ("LODA", "a"): lambda n: 12 + n,
    ("BCTA", "a"): lambda c: 28 + CC[c],
    ("BSTA", "a"): lambda c: 60 + CC[c],
    ("BCTR", "r"): lambda c: 24 + CC[c],
    ("ADDI", "i8"): lambda n: 132 + n,
    ("SUBI", "i8"): lambda n: 164 + n,
    ("ANDI", "i8"): lambda n: 68 + n,
    ("IORI", "i8"): lambda n: 100 + n,
    ("EORI", "i8"): lambda n: 36 + n,
    ("STRA", "a"): lambda n: 204 + n,
    ("TPSU", "i8"): lambda n: 180,
    ("PPSU", "i8"): lambda n: 118,
    ("CPSU", "i8"): lambda n: 116,
    ("SPSU", "-"): lambda n: 18,
    ("SPSL", "-"): lambda n: 19,
    ("RETC", "-"): lambda c: 20 + CC[c],
    ("RETE", "-"): lambda c: 52 + CC[c],
    ("NOP", "-"): lambda n: 192,
}


def num(text):
    text = text.strip().lstrip('#')
    if text.startswith("$"):
        return int(text[1:], 16)
    return int(text, 0)


def reg(text):
    return int(text[1:])


def assemble(lines, origin=0):
    labels = {}
    items = []  # (opcode, form, operand, ea)
    ea = origin
    for raw in lines:
        line = raw.strip()
        if not line or line.startswith(";"):
            continue
        while ":" in line:
            name, line = line.split(":", 1)
            labels[name.strip()] = ea
            line = line.strip()
        if not line:
            continue
        parts = line.split(None, 1)
        mn = parts[0]
        operand = parts[1] if len(parts) > 1 else ""
        if mn == "BCTA":
            cond, addr = operand.split(",", 1)
            items.append((OPS[("BCTA", "a")](cond.strip()), "a", addr.strip(), ea))
            ea += 3
        elif mn == "BSTA":
            cond, addr = operand.split(",", 1)
            items.append((OPS[("BSTA", "a")](cond.strip()), "a", addr.strip(), ea))
            ea += 3
        elif mn == "BCTR":
            cond, addr = operand.split(",", 1)
            items.append((OPS[("BCTR", "r")](cond.strip()), "r", addr.strip(), ea))
            ea += 2
        elif mn in ("RETC", "RETE"):
            items.append((OPS[(mn, "-")](operand.strip()), "-", "", ea))
            ea += 1
        elif mn in ("TPSU", "PPSU", "CPSU"):
            items.append((OPS[(mn, "i8")](0), "i8", operand.strip(), ea))
            ea += 2
        elif mn in ("SPSU", "SPSL", "NOP"):
            items.append((OPS[(mn, "-")](0), "-", "", ea))
            ea += 1
        else:
            rn, op = operand.split(",", 1)
            n = reg(rn.strip())
            op = op.strip()
            if op.startswith("#"):
                items.append((OPS[(mn, "i8")](n), "i8", op[1:], ea))
                ea += 2
            else:
                items.append((OPS[(mn, "a")](n), "a", op, ea))
                ea += 3
    out = bytearray()
    for opcode, form, operand, at in items:
        out.append(opcode)
        if form == "i8":
            out.append(num(operand) & 0xFF)
        elif form == "a":
            addr = labels[operand] if operand in labels else num(operand)
            out.append((addr >> 8) & 0x7F)
            out.append(addr & 0xFF)
        elif form == "r":
            target = labels[operand] if operand in labels else num(operand)
            disp = target - (at + 2)
            assert -64 <= disp <= 63, "relative branch out of range: %s (%d)" % (operand, disp)
            out.append(disp & 0x7F)
    return bytes(out)


def hexbytes(lines):
    pass


def program(variant, nopad):
    origin = {"arc": 0, "vc": 0, "elek": 0x0900}[variant]
    if variant == "arc":
        res = 0x18D0
        keyaddrs = [0x1900, 0x1901, 0x1902]
        lines = [
            "BCTA un, start",
            "BCTA un, hang",
            "hang: NOP",
            "BCTA un, hang",
            "start: LODI r0, #$F7",          # $18FC vscroll (NTSC crop top)
            "STRA r0, $18FC",
            "LODI r0, #$87",                  # $19F9: black bg, white chars, 8x8
            "STRA r0, $19F9",
            "LODI r0, #$40",                  # $19F8: 26 rows
            "STRA r0, $19F8",
            "LODI r0, #$10",                  # sprite0 colour 2 at $19FB
            "STRA r0, $19FB",
            "LODI r0, #$00",
            "STRA r0, $19FA",
        ]
        # sprite0 imagery (UDC0 at $1980): diagonal
        for i, b in enumerate([0x80, 0x40, 0x20, 0x10, 0x08, 0x04, 0x02, 0x01]):
            lines.append("LODI r0, #$%02X" % b)
            lines.append("STRA r0, $%04X" % (0x1980 + i))
        # UDC4 (char $3C) at $19A0: checker
        for i, b in enumerate([0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55]):
            lines.append("LODI r0, #$%02X" % b)
            lines.append("STRA r0, $%04X" % (0x19A0 + i))
        # sprite0 at screen (40,40): regX = 40+43, regY = 1+$F7-40
        lines += [
            "LODI r0, #$D0", "STRA r0, $18F0",
            "LODI r0, #$53", "STRA r0, $18F1",
            "LODI r0, #$00", "STRA r0, $18F2",
            "LODI r0, #$00", "STRA r0, $18F3",
            "LODI r0, #$00", "STRA r0, $18F4",
            "LODI r0, #$00", "STRA r0, $18F5",
            "LODI r0, #$00", "STRA r0, $18F6",
            "LODI r0, #$00", "STRA r0, $18F7",
        ]
        # screen row 1: "2650" digits (chars $12 $16 $15 $10)
        for i, ch in enumerate([0x12, 0x16, 0x15, 0x10]):
            lines.append("LODI r0, #$%02X" % ch)
            lines.append("STRA r0, $%04X" % (0x1800 + 16 + i))
        # solid block at (col5,row5) under sprite0, UDC at (col4,row2)
        lines += [
            "LODI r0, #$03", "STRA r0, $1855",
            "LODI r0, #$3C", "STRA r0, $1824",
            "LODI r0, #$24", "STRA r0, $18FD",   # pitch
            "LODI r0, #$1B", "STRA r0, $18FE",   # vol 3, tone+noise on
        ]
        collide1, collide2, collide3 = 0x19FC, 0x19FC, 0x19FD
        paddle = 0x19FF  # A_P1PADDLE (A_P2PADDLE is $19FE)
        pitchreg = 0x18FD
        intcount = None
    else:
        res = 0x1000
        keyaddrs = [0x1E88, 0x1E89, 0x1E8A]
        lines = [
            "BCTA un, start",
            "BCTA un, ihandler",
            "start: LODI r0, #$0F",           # $1FC6 PVI_BGCOLOUR: grid on, black bg
            "STRA r0, $1FC6",
            "LODI r0, #$00",                  # $1FC3 score digits at top
            "STRA r0, $1FC3",
            "LODI r0, #$24",                  # $1FC8 score left "2", right "4"
            "STRA r0, $1FC8",
            "LODI r0, #$00",                  # $1FC0 sizes: all size 1
            "STRA r0, $1FC0",
            "LODI r0, #$10",                  # $1FC1 sprite0 colour 2
            "STRA r0, $1FC1",
            "LODI r0, #$00",
            "STRA r0, $1FC2",
        ]
        # sprite0 imagery at $1F00 (8 rows diagonal)
        for i, b in enumerate([0x80, 0x40, 0x20, 0x10, 0x08, 0x04, 0x02, 0x01]):
            lines.append("LODI r0, #$%02X" % b)
            lines.append("STRA r0, $%04X" % (0x1F00 + i))
        # sprite0 AX=$47 (col 40), AY=$3B (row 40), BX dup off, BY=$FF
        lines += [
            "LODI r0, #$47", "STRA r0, $1F0A",
            "LODI r0, #$00", "STRA r0, $1F0B",
            "LODI r0, #$3B", "STRA r0, $1F0C",
            "LODI r0, #$C8", "STRA r0, $1F0D",   # BY=200: dup copy lands past the displayable raster
            "LODI r0, #$00", "STRA r0, $1F1A",
            "LODI r0, #$FD", "STRA r0, $1F1C",   # parked sprites 1-3: AY=253 never activates
            "LODI r0, #$FD", "STRA r0, $1F2C",
            "LODI r0, #$FD", "STRA r0, $1F4C",
            "LODI r0, #$24", "STRA r0, $1FC7",   # pitch
            "LODI r0, #$0D", "STRA r0, $1E80",   # tone+noise on, vol 15, no explosion
        ]
        # grid: fill vertgrid with block pattern
        lines.append("LODI r0, #$FF")
        for a in range(0x1F80, 0x1FA8):
            lines.append("STRA r0, $%04X" % a)
        lines.append("LODI r0, #$FF")
        for a in range(0x1FA8, 0x1FB0):
            lines.append("STRA r0, $%04X" % a)
        collide1, collide2, collide3 = 0x1FCA, 0x1FCA, 0x1FCB
        paddle = 0x1FCC
        pitchreg = 0x1E80  # IE_NOISE: PVI_PITCH is write-only, this reads back $0C upstream
        intcount = res + 10
        if variant == "elek":
            # AY-3-8910 voice: tone A at 110837/200 Hz, full volume,
            # mixer left as reset (all tones enabled). Proves the PSG
            # path contributes to the mixed sound.
            lines += [
                "LODI r0, #$C8", "STRA r0, $1D00",   # PSG pitch A low
                "LODI r0, #$00", "STRA r0, $1D01",   # PSG pitch A high
                "LODI r0, #$0F", "STRA r0, $1D08",   # PSG amplitude A1 = 15
            ]

    # zero the results block (16 bytes)
    lines.append("LODI r0, #$00")
    for a in range(res, res + 16):
        lines.append("STRA r0, $%04X" % a)

    if variant in ("vc", "elek"):
        lines += [
            "CPSU #$20",                      # enable interrupts (clear PSU II inhibit)
        ]

    if nopad == "nolag":
        body = [
            "spin: LODA r0, $%04X" % res,
            "ADDI r0, #$01",
            "STRA r0, $%04X" % res,
            "BCTA un, spin",
        ]
        lines += body
        code = assemble(lines)
        if variant == "vc":
            code = code + bytes(4096 - len(code))
        return code
    body = []
    body += [
        "waithigh: TPSU #$80",
        "BCTR lt, waithigh",
        "LODI r0, #$01",
        "STRA r0, $%04X" % (res + 1),          # senseSeen
    ]
    if not nopad:
        body += [
            "LODA r0, $%04X" % collide1,
            "STRA r0, $%04X" % (res + 6),
            "LODA r0, $%04X" % collide2,
            "STRA r0, $%04X" % (res + 7),
            "LODA r0, $%04X" % collide3,
            "STRA r0, $%04X" % (res + 8),
            "LODA r0, $%04X" % keyaddrs[0],
            "STRA r0, $%04X" % (res + 2),
            "LODA r0, $%04X" % keyaddrs[1],
            "STRA r0, $%04X" % (res + 3),
            "LODA r0, $%04X" % keyaddrs[2],
            "STRA r0, $%04X" % (res + 4),
            "LODA r0, $%04X" % paddle,
            "STRA r0, $%04X" % (res + 5),
            "LODA r0, $%04X" % pitchreg,
            "STRA r0, $%04X" % (res + 9),
        ]
        if variant == "arc":
            body += [
                "LODA r0, $1908",
                "STRA r0, $%04X" % (res + 11),
            ]
        else:
            body += [
                "LODA r0, $1E8B",
                "STRA r0, $%04X" % (res + 11),
            ]
    body += [
        "waitlow: TPSU #$80",
        "BCTR eq, waitlow",
        "LODA r0, $%04X" % res,
        "ADDI r0, #$01",
        "STRA r0, $%04X" % res,
    ]
    # move sprite 0 a few pixels with the frame count, so the picture
    # changes between reports (the gate's prog:runs leg)
    if variant == "arc":
        body += [
            "ANDI r0, #$07",
            "ADDI r0, #$53",
            "STRA r0, $18F1",
        ]
    else:
        body += [
            "ANDI r0, #$07",
            "ADDI r0, #$47",
            "STRA r0, $1F0A",
        ]
    body += ["BCTA un, waithigh"]
    lines += body
    if variant in ("vc", "elek"):
        lines += [
            # the handler preserves r0 and the condition codes: the main
            # loop branches on TPSU's CC, and an interrupt landing
            # between TPSU and its branch must not change it (the 2650
            # pushes only IAR; games save PSL themselves). ANDI with the
            # saved mask sets CC to exactly the saved CC by set_cc's rule.
            "ihandler: STRA r0, $%04X" % (res + 12),
            "SPSL",
            "STRA r0, $%04X" % (res + 13),
            "LODA r1, $%04X" % intcount,
            "ADDI r1, #$01",
            "STRA r1, $%04X" % intcount,
            "LODA r0, $%04X" % (res + 12),
            "LODA r1, $%04X" % (res + 13),
            "ANDI r1, #$C0",
            "RETE un",
        ]
    code = assemble(lines, origin=origin)
    if variant == "vc":
        # pad to 4096 so an unknown ROM lands on memmap C (cartridge RAM)
        code = code + bytes(4096 - len(code))
    if variant == "elek":
        # TVC cassette: magic $02, load address, start address, program.
        # Loads at $0900 into Elektor user RAM; the monitor's vblank
        # vector jumps indirect through ($08B9) = $0903 from the very
        # first frame, so $0900 holds a boot jump and $0903 the jump to
        # the interrupt handler (the program's own first two words).
        assert len(code) < 0x700, "elektor test program must fit $0900..$0FFF"
        code = bytes([0x02, 0x09, 0x00, 0x09, 0x00]) + code
    return code


def main():
    out = sys.argv[1]
    variant = sys.argv[2] if len(sys.argv) > 2 else "arc"
    nopad = sys.argv[3] if len(sys.argv) > 3 else ""
    data = program(variant, nopad)
    with open(out, "wb") as f:
        f.write(data)
    print("%s: %d bytes (%s%s)" % (out, len(data), variant, " " + nopad if nopad else ""))


if __name__ == "__main__":
    main()
