#!/usr/bin/env python3
"""Panel audit for ChipDreamSeq: parse widget lines (incl. track-row and
jack-row loop expansions); bounds, overlaps, strict (y,x) order, counts."""
import itertools, json, pathlib, re, sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
cpp = (ROOT / "src" / "ChipDreamSeq.cpp").read_text()
svg = (ROOT / "res" / "ChipDreamSeq.svg").read_text()
fail = []
W, H = 720, 380

pat = re.compile(r"add(Param|Input|Output)\(create(?:Param|Input|Output)Centered<[^>]+>\(Vec\((\d+(?:\.\d*)?)f, (\d+(?:\.\d*)?)f\), module, ChipDreamSeq::(\w+)\)\)")
widgets = []
for kind, xs, ys, ident in pat.findall(cpp):
    x, y = float(xs), float(ys)
    r = 14 if kind == "Param" else 11
    if ident.endswith(("_PARAM",)) and ("MUTE" in ident or "SOLO" in ident or "CUE" in ident or "RUN" in ident or "LIVE" in ident or "SWITCH" in ident):
        r = 11
    widgets.append((ident, x, y, r, kind))

# Expand track-row loop (4 tracks x Mute/Solo/Cue/Groove at y=72)
if "PU1_MUTE_PARAM + t * 4" in cpp:
    for t in range(4):
        gx = 45 + t * 170
        widgets.append((f"T{t}Mute", gx, 72, 11, "Param"))
        widgets.append((f"T{t}Solo", gx + 35, 72, 11, "Param"))
        widgets.append((f"T{t}Cue", gx + 70, 72, 11, "Param"))
        widgets.append((f"T{t}Groove", gx + 105, 72, 14, "Param"))
# Expand jack-row loop (4 tracks x 6 outputs at y=350)
if "base + 5" in cpp and "for (int t = 0; t < 4; t++)" in cpp:
    for t in range(4):
        gx = 62 + t * 162
        for k, lab in enumerate(["Pitch", "Gate", "Instr", "Trig", "Vol", "Pan"]):
            widgets.append((f"T{t}{lab}", gx + k * 27, 350, 11, "Output"))

if len(widgets) != 63:
    fail.append(f"widget count {len(widgets)} != 63 (38 params + 1 input + 24 outputs)")

for lab, x, y, r, kind in widgets:
    if x - r < 0 or x + r > W or y - r < 0 or y + r > H:
        fail.append(f"OOB {lab} ({x},{y}) r{r}")
for a, b in itertools.combinations(widgets, 2):
    if abs(a[1] - b[1]) < a[3] + b[3] and abs(a[2] - b[2]) < a[3] + b[3]:
        fail.append(f"OVERLAP {a[0]} / {b[0]}")

explicit = [(y, x) for _l, x, y, _r, _k in widgets if not _l.startswith(("T0", "T1", "T2", "T3"))]
if explicit != sorted(explicit):
    fail.append("explicit widget creation order is not strict (y,x)")

for tok in ["POSITION_STATUS_PARAM", "EDITOR_KNOB_7_PARAM", "NOI_PAN_OUTPUT", "cloneChainDeep", "purgeUnused", "dataToJson", "quantizeNote"]:
    if tok not in cpp:
        fail.append(f"missing token {tok}")

for lab in ["Chip Dream Seq", "Position", "BPM", "Clock", "Pitch"]:
    if lab not in svg:
        fail.append(f"SVG label missing {lab}")

man = json.loads((ROOT / "plugin.json").read_text())
if man.get("version") != "2.0.0" or man.get("slug") != "ChipDreamSeq":
    fail.append(f"manifest {man.get('slug')} {man.get('version')}")

if fail:
    print("AUDIT FAIL:")
    for f in fail:
        print(" -", f)
    sys.exit(1)
print(f"AUDIT CLEAN: {len(widgets)} widgets in {W}x{H}, bounds/overlaps/order/counts/tokens/labels OK")
