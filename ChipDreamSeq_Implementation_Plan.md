# Chip Dream Seq — Implementation Plan

Build plan for `ChipDreamSeq_Design_Spec.md` +
`ChipDreamSeq_Control_Spec.md` (frozen 2026-12-15, final owner names). Build
order: Module 3, after Modules 1–2 (interfaces frozen in their
specs; tracker outputs are standard CV only). Sources: public
LSDJ manual concepts (hierarchy, commands, tables, grooves,
live mode) + Pan Docs (note/period ranges) + M8 sequencer
concepts (volume column, second FX column, true BPM, scale)
— concepts only. Clean-room rules binding: no LSDJ/M8/emulator
source read or copied, no song assets (demo song original,
generated in code). Build only on owner go-ahead; compile per
phase; mandatory per-build completion cycle; publish/live copy
only on owner explicit go-ahead/request.

## Phase 0 — manual behaviour freeze

- Verify against the public LSDJ manual: hierarchy limits,
  chain/phrase/table/groove semantics, every command's value
  encoding and effect, live-mode queueing rules, tempo ranges.
  Unpinned items become documented builder freezes (Control
  Spec) — especially: gate-length default, groove tick-pair
  encoding, table envelope encoding, command nibble readings,
  note range per channel.

## Phase 1 — Scaffold, data model, JSON

- Suite scaffold; `plugin.json` 2.0.0 ABI gate; model
  registration.
- Params: strip (Run, BPM, Live, Scale, Root, Position
  status, 4× Mute/Solo/Cue), editor selectors (Screen, Track,
  Number, Step/Row), 12-slot pool. Input: Clock. Outputs:
  6 per track × 4.
- Data structs + JSON schema exactly per Control Spec
  (song/chains/phrases/tables/grooves/tableAssign), clamped
  loads, Init defaults, next-free-slot helpers.

## Phase 2 — Editor (focused-cell) + status

- Screen/Track/Number/Step load-store sync (AmazerQuad
  pattern): pool fields per screen per Control Spec, dynamic
  names, effective spoken readings per command/value.
- Position status control updated from the playback cursor in
  widget step (locked quantity; never writes data).
- Scale/Root selectors; note-entry ranges per track (Noise
  note-name range from hardware periods).

## Phase 3 — Playback engine

- True-BPM timing: internal tempo, Clock measurement/EMA,
  groove tick subdivision, tempo command handling (ignored
  under clock — frozen).
- Song/Chain/Phrase advancement (shared pools, per-track
  positions, empty-cell rest, live islands), chain transpose,
  scale quantise at onset.
- Step engine: note/gate/instrument(+trigger)/volume outputs;
  full command dispatch (all 19 commands) against pitch/
  volume/pan; tables (auto-start assignments + A commands,
  per-tick envelope/transpose/commands); grooves per track.
- Live cueing (queued to chain boundary), Mute/Solo, start-
  from-here per screen.

## Phase 4 — Editing suite (context menus)

- Slim/deep chain clone, clone phrase/table/groove, copy/cut/
  paste steps & marked ranges, clear phrase, clear instrument
  column, transpose phrase/range, purge unused — each a single
  history::ModuleChange, clamped, next-free allocation frozen.

## Phase 5 — Panel, artwork, audit

- Panel per Control Spec; SVG from final coordinates; strip/
  editor/jack labels. Audit gate: bounds/overlaps, (y,x)
  creation order, labels, dead-control scan, editor-pool
  naming audit per screen, JSON load clamping audit.

## Phase 6 — Verification and packaging

- Clean build; Rack Scanner (target 0 blockers; sequencer
  status control present by design).
- Python replica spot-checks: timing math (BPM→step/tick
  schedules incl. grooves, clock EMA), song/chain/phrase
  advancement traces (shared pools, transposes, scale
  quantise, live islands, cue queueing), every command's
  output effect table, table auto-start/assignment, gate/
  trigger emission rules, editing ops (clone slim/deep
  divergence, purge, transpose ranges), JSON round-trips.
- Presets: Init + original demo song (generated in code,
  schema-validated).
- Mandatory completion sweeps (manifest ABI gate);
  hash-verified install; plain package to test-build location.
  Publish/live copy only on owner go-ahead/request. Owner ear
  tests per Acceptance Checklist.
