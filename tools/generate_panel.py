#!/usr/bin/env python3
"""Generate res/ChipDreamSeq.svg from frozen panel coordinates (720x380)."""
import pathlib

PX_W, PX_H = 720.0, 380.0
MM_W, MM_H = 243.8, 128.5
FX, FY = MM_W / PX_W, MM_H / PX_H

def text(x_px, y_px, s, size=2.0, anchor="middle", bold=False, fill="#d7dde2"):
    w = ' font-weight="bold"' if bold else ""
    return (f'<text x="{x_px * FX:.2f}" y="{y_px * FY:.2f}" font-family="Arial, sans-serif" '
            f'font-size="{size}" fill="{fill}" text-anchor="{anchor}"{w}>{s}</text>')

parts = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{MM_W}mm" height="{MM_H}mm" viewBox="0 0 {MM_W} {MM_H}">',
         f'<rect width="{MM_W}" height="{MM_H}" fill="#1f2630"/>',
         f'<rect x="0.3" y="0.3" width="{MM_W - 0.6:.1f}" height="{MM_H - 0.6:.1f}" fill="none" stroke="#4a5560"/>',
         text(PX_W / 2, 14, "Chip Dream Seq", size=4, bold=True, fill="#f0f0f0")]

for x, lab in [(40, "Run"), (95, "BPM"), (150, "Live"), (205, "Scale"), (260, "Root"), (315, "Position")]:
    parts.append(text(x, 20, lab, size=1.8))
for t in range(4):
    gx = 45 + t * 170
    for dx, lab in [(0, "Mute"), (35, "Solo"), (70, "Cue"), (105, "Groove")]:
        parts.append(text(gx + dx, 54, lab, size=1.6))
for x, lab in [(60, "Screen"), (140, "Track"), (230, "Number"), (320, "Step/Row")]:
    parts.append(text(x, 94, lab, size=1.8))
for i, lab in enumerate(["Sel 1", "Sel 2", "Sel 3", "Sel 4", "Sw", "K1", "K2", "K3", "K4", "K5", "K6", "K7"]):
    parts.append(text(45 + i * 52, 134, lab, size=1.7))
parts.append(text(35, 332, "Clock", size=1.7))
for t in range(4):
    gx = 62 + t * 162
    for dx, lab in [(0, "Pitch"), (27, "Gate"), (54, "Instr"), (81, "Trig"), (108, "Vol"), (135, "Pan")]:
        parts.append(text(gx + dx, 332, lab, size=1.5))

parts.append("</svg>")
out = pathlib.Path(__file__).resolve().parent.parent / "res" / "ChipDreamSeq.svg"
out.write_text("\n".join(parts) + "\n")
print("wrote", out)
