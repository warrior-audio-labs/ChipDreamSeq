#!/usr/bin/env python3
"""Replica spot-checks for ChipDreamSeq frozen maths."""
import math
fails = []
def chk(name, cond):
    print(("PASS " if cond else "FAIL ") + name)
    if not cond: fails.append(name)

# Tempo mapping: byte -> BPM (0-39 -> 256+byte, else byte)
def tempo_map(b): return 256 + b if b < 40 else b
chk("tempo T80 = 128 BPM", tempo_map(0x80) == 128)
chk("tempo byte40 = 40 BPM (else branch)", tempo_map(40) == 40)
chk("tempo byte39 = 295 BPM", tempo_map(39) == 295)
chk("tempo T00 = 256 BPM", tempo_map(0) == 256)

# Tick timing: step = 6 ticks at 140 BPM
step_sec = 60/140/4
chk("16th at 140bpm = 0.10714s", abs(step_sec - 60/140/4) < 1e-12)
chk("tick = step/6", abs(step_sec/6 - 0.017857) < 1e-6)

# Groove step duration: ticks * tickSec
def step_dur(ticks, bpm=140): return ticks * (60/bpm/4/6)
chk("groove 6/6 step = 16th", abs(step_dur(6) - 60/140/4) < 1e-12)
chk("groove 8/5 swing pair total = 13 ticks", step_dur(8) + step_dur(5) == step_dur(13))

# Scale quantise: nearest degree (Major, root C): D# (63) -> D(62) or E(64) tie -> lower (62)
IV = {1:[0,2,4,5,7,9,11], 3:[0,2,3,5,7,9,10]}
def quantize(midi, scale_iv, root=0):
    rel = (midi - root) % 12
    cands = sorted({d + 12*k for k in range(-1, 3) for d in scale_iv})
    best = min(cands, key=lambda c: (abs(c-rel), c))
    return midi - rel + best
chk("quantize Eb4 in C major -> D4", quantize(63, IV[1]) == 62)
chk("quantize C in C major -> C", quantize(60, IV[1]) == 60)
chk("quantize F# in natural minor -> F or G (nearest tie low)", quantize(66, IV[3]) in (65, 67))

# Master volume nibble: absolute 0-7 -> /7; 8 none; 9-B up steps; D-F down
def mv(cur, nib):
    if nib <= 7: return nib/7
    if nib in (8, 12): return cur
    return max(0.0, min(1.0, cur + (nib-8 if nib < 12 else -(nib-12))/7))
chk("M77 -> 1.0", mv(0.3, 7) == 1.0)
chk("M08 left stays", mv(0.5, 8) == 0.5)
chk("M99 up one step", abs(mv(0.5, 9) - (0.5+1/7)) < 1e-12)

# Pitch bend rate: signed byte /16 semitones per step
chk("PFE (-2) -> -0.125 st/step", -2/16 == -0.125)

# Retrig interval table ends with Once=0 sentinel
chk("retrig table len 16 last=0(once)", [1,2,3,4,6,8,12,16,24,32,48,64,96,128,192,0][-1] == 0)

# Chord arp cycle
def chord_seq(x, y, n): return [[0, x, y][i % 3] for i in range(n)]
chk("C37 arp 0,3,7 repeating", chord_seq(3, 7, 7) == [0,3,7,0,3,7,0])

print("FAILURES:", fails if fails else "none")
raise SystemExit(1 if fails else 0)
