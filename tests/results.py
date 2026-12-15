#!/usr/bin/env python3
"""Prints what the test program (tests/make-testprog.py) left in the
machine's memory, from a dump of the RAM domain (the 32 KB bus):
one name=value a line.

usage: results.py RAM.bin <arc|vc|elek> [NAME]"""

import sys

w = open(sys.argv[1], "rb").read()
variant = sys.argv[2] if len(sys.argv) > 2 else "arc"
base = {"arc": 0x18D0, "vc": 0x1000, "elek": 0x1000}[variant]
if len(w) < 0x8000:
    sys.exit("too short to be the 32 KB bus")
v = {
    "frames": w[base + 0],
    "senseSeen": w[base + 1],
    "keysL": w[base + 2],
    "keysM": w[base + 3],
    "keysR": w[base + 4],
    "paddle": w[base + 5],
    "collide1": w[base + 6],
    "collide2": w[base + 7],
    "collide3": w[base + 8],
    "pitch": w[base + 9],
    "interrupts": w[base + 10],
    "console": w[base + 11],
}
if len(sys.argv) > 3:
    print(v[sys.argv[3]])
else:
    for k, x in v.items():
        print(f"{k}={x}")
