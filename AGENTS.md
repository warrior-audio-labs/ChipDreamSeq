# Chip Dream Seq — project notes

Final owner name/slug `ChipDreamSeq` (owner decision
2026-12-15). Module 3 of 3 (separate Warrior Audio Labs
packages, built in order 1 → 2 → 3): LSDJ-style tracker
sequencer, sequencer capability only (no sound generation, no
effects — M8 engines/FX explicitly excluded by owner decision).
Design contract: `ChipDreamSeq_Design_Spec.md`; frozen
controls: `ChipDreamSeq_Control_Spec.md`; build phases:
`ChipDreamSeq_Implementation_Plan.md`; owner ear tests:
`ChipDreamSeq_Acceptance_Checklist.md`.

Suite rules in the workspace root AGENTS.md apply in full
(RackAccess first, standard widgets, creation order = panel
order, real-unit spoken values, append-only enums, manifest
ABI-major gate, mandatory per-build completion cycle, GitHub
publish/live copy only on owner explicit go-ahead/request).

## Clean-room rules (binding)

Original implementation from the public LSDJ manual's
documented concepts, Pan Docs ranges, and M8 **sequencer**
concepts only (volume column, second FX column, true BPM,
scale). No source code from LSDJ, the M8 firmware, any emulator,
or Potato Chips read or copied; no song/kit/sample assets (demo
song is our own generated composition); final names/
descriptions trademark-free (no "LSDJ"/"M8"/"Game Boy" branding).

## Key decisions (2026-12-15 design session)

Fixed 4 GB tracks; shared pools at LSDJ scale (Song 255 rows,
Chains 128, Phrases 255); Tables + Grooves + full command set
in v1; Volume column + second command column grafts; scale/
key constraint in v1; instrument numbers only (definitions in
Module 2) with tracker-side table assignments; dedicated
Instrument Trigger pulses; live cueing in v1 (queued, per-track
Mute/Solo/Cue); full editing suite (clone slim/deep, copy/cut/
paste, clear, transpose, purge) as history-wrapped menus;
Noise steps by note name; internal BPM + Clock sync hybrid;
per-track Pitch/Gate/Instrument CV/Instrument Trigger/
Volume CV/Pan CV outputs; starter presets incl. original demo
song. Not a general-purpose tracker for the whole suite
(owner decision).

## Owner build procedure (2026-12-15, ChipDream System)

After the module build passes the full completion cycle below:
(1) confirm manifest ABI-major gate; (2) package; (3) clean-install
hash-verified into the Rack plugins folder; (4) copy the plain-named
package to BOTH the default test-build location AND the owner's
live-machine folder; (5) THEN publish to GitHub (owner's 2026-12-15
instruction is the standing explicit go-ahead for publishing and for
live-machine copying for the ChipDream System); (6) Battlestation
refresh after all three modules; (7) plain-English completion report.
This order is specific to the ChipDream System.

## Mandatory build completion cycle
After every build, without exception: bug sweep + fixes;
behaviour-preserving cleanup with clean rebuild;
accessibility/stability/reliability sweep; safe refinements
re-verified. Only when all pass: manifest ABI-major check,
GitHub publish **only on owner explicit go-ahead**,
hash-verified clean install, plain package to default
test-build location, live-machine copy only on owner request.
Full rule: suite AGENTS.md `## Mandatory per-build completion
cycle`.
