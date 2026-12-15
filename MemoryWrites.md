# ChipDreamSeq MemoryWrites (final owner name 2026-12-15)

Project folder `ChipDreamSeq` created 2026-12-15. Module 3 of
3 (separate packages, built in order): LSDJ-style tracker
sequencer, sequencer-only (no M8 sound engines/effects — owner
decision). No build started; build only on owner go-ahead after
renaming, after Modules 1–2.

- DESIGN SESSION 2026-12-15 (owner decisions, Module 3):
  LSDJ skeleton (Song 256×4 → shared Chains 128 → shared
  Phrases 255×16) + M8 sequencer grafts (explicit Volume
  column, second command column, true BPM + Clock sync,
  scale/root constraint in v1); fixed PU1/PU2/WAV/NOI tracks;
  Tables (128×16, tracker-side per-instrument assignments,
  auto-start on trigger) and Grooves (16×16 tick pairs) in v1;
  full 19-command set spoken by full name; instrument numbers
  only (1–32 per type, definitions in Module 2); Noise steps
  by note name; live cueing in v1 (per-track Cue/Mute/Solo,
  queued to chain boundary, islands); full editing suite
  (slim/deep clone, copy/cut/paste ranges, clear phrase/
  instrument column, transpose, purge) as ModuleChange menus;
  outputs per track Pitch/Gate/Instrument CV/Instrument
  Trigger/Volume CV/Pan CV; transport hybrid internal BPM +
  Clock override (owner confirmed on revisit); starter presets
  incl. short original demo song generated in code.
- Owner confirmed: no general-purpose tracker for the whole
  suite — this tracker serves the GB modules only; the three-
  module split stands; owner names modules at end of design.
- CLEAN-ROOM BINDING: public LSDJ manual concepts + Pan Docs +
  M8 sequencer concepts only; no LSDJ/M8/emulator/Potato Chips
  source; no song assets; trademark-free final names.
- Full design set written 2026-12-15 (Design/Control/
  Implementation/Acceptance/AGENTS/README skeleton) under
  working titles, renamed to final owner names 2026-12-15;
  owner review next.
- NAMES FINAL 2026-12-15 (owner): Module 3 = **Chip Dream Seq**
  (slug `ChipDreamSeq`). Folders/files/docs renamed from the
  PocketTracker working title. Owner description still pending
  (README skeleton). Build only on owner go-ahead.
- GROUP NAME 2026-12-15 (owner): the three modules form the
  **ChipDream System** (Module 3 of 3; Chip Dream Synth + Chip Dream
  Groove + Chip Dream Seq, separate packages built in order).
- OWNER DESCRIPTION LOCKED 2026-12-15: Chip Dream Seq owner
  description (spelling-corrected with owner approval) is at
  README.md line 3. Do not alter owner wording.
- BUILD PROCEDURE 2026-12-15 (owner): after each module passes all
  sweeps and packaging — hash-verified install, plain copies to
  test-build location AND live-machine folder, THEN GitHub publish
  (standing authorisation for the ChipDream System). Battlestation
  after all three. Recorded in AGENTS.md.
- PHASE 0 PINNED 2026-12-15 (documentation only, no build):
  public LSDJ manuals (v9.2.6 + v5.7.6) and Pan Docs verified.
  CORRECTIONS to draft freezes: Song = 255 rows (0-254, manual
  limit $00-$FE, not 256); Tables = 32 (0-31, manual limit,
  not 128); groove = one tick count (1-15) per step, default
  groove 0 = 6/step. Chain max 64 rows retained as documented
  builder adaptation (manual states no cap). All 19 command
  value readings, gate semantics, note range (Off/Cut/C2-C8),
  table-assignment selectors, param enum (42), and panel
  coordinates (720x380) frozen in Control Spec Phase 0 section.
- ON ICE 2026-12-15 (owner decision): documents complete and up to
  build standard, ready to build at go-ahead — but builds are
  parked for now. Resume only on owner word (Synth first).
- BUILD COMPLETE+PUBLISHED 2026-12-15 (owner go-ahead): Chip Dream Seq v2.0.0 built phased (tracker engine, tables/grooves, 19 commands, live cueing, editing suite). Panel audit clean (63 widgets), spotchecks pass, scanner 0 blockers (1 RS-W03 label heuristic accepted). Installed hash-verified; copies to test-build + live-machine (ChipDreamSeq/). GitHub publish in same cycle (see suite record). Restart Rack; owner ear tests pending.
