# Chip Dream Seq — Design Spec

**Final owner name (2026-12-15).**

Module 3 of 3 (separate packages, built in order 1 → 2 → 3):
1. **Chip Dream Synth**: raw four-channel sound hardware.
2. **Chip Dream Groove**: LSDJ-style instrument layer.
3. **Chip Dream Seq** (this module): LSDJ-style tracker
   sequencer — **sequencer capability only**. No sound
   generation, no effects (the M8's engines/FX are explicitly
   not imported; owner decision 2026-12-15).

Brand: Warrior Audio Labs. Licence GPL-3.0-or-later. Manifest
version 2.0.0 (Rack ABI major gate).

## Concept and structure (LSDJ-faithful, M8-grafted)

A chain/phrase tracker in the LSDJ tradition (itself the
ancestor of the modern M8 Tracker's interface), implemented
clean-room from the public LSDJ manual's documented concepts,
with three sequencer-only refinements grafted from the M8:
an explicit per-step **Volume column**, a **second command
column** per phrase step, and **true-BPM transport** with
Clock sync. (A fourth earlier graft — key/scale constraint —
is also included in v1 per owner decision; see below.)

- **Tracks (fixed, owner decision):** Pulse 1, Pulse 2, Wave,
  Noise — permanently mapped to Modules 1/2 channels. Not a
  general-purpose tracker for the whole suite.
- **Hierarchy:** Song (255 rows (0–254) × 4 tracks of chain numbers, per the public manual's limit)
  → Chains (128 shared chains; each a list of phrase numbers
  with per-row transpose) → Phrases (255 shared phrases × 16
  steps). Pools are **shared across tracks** (LSDJ-faithful:
  one chain can play on multiple tracks — the detune trick).
- **Phrase step fields:** Note (off/cut/note names; Noise
  steps use note-name entry over the hardware noise range),
  Volume (explicit graft column), Instrument (off or 1–32,
  valid range per track type; **numbers only** — definitions
  live in Module 2), Command 1 + Value 1, Command 2 + Value 2
  (full LSDJ command set, spoken by full name, values spoken
  in their real units per command).
- **Tables (in v1, owner decision):** 32 shared tables × 16 (manual limit $00–$1F)
  rows (Envelope volume/speed, Transpose, Command 1+Value,
  Command 2+Value). **Tracker-side assignment:** for each
  type + instrument number (3 × 32) an optional default table
  auto-starts on instrument trigger; phrase/table A-commands
  can also start/stop tables explicitly. Module 2 carries no
  Table field.
- **Grooves (in v1):** 16 shared grooves × 16 steps of
  tick-length pairs (builder freeze from the public manual:
  default groove straight 6/6 equivalent), selected per track
  by the Groove command / track groove setting; tempo derived
  from BPM × ticks/step.
- **Commands (full set in v1):** Table, Maybe (probability),
  Chord (arpeggio), Delay Note, Envelope, Frame/Fine-Tune,
  Groove, Hop, Kill, Slide, Master Volume, Output (Pan),
  Pitch Bend, Retrigger/Resync, Sweep/Shape, Tempo, Vibrato,
  Duty/Wave Frame, Randomize — adapted to our outputs, each
  with its documented value semantics (builder freezes in the
  Control Spec; command letters never spoken alone).
- **Scale/Key (M8 graft, in v1):** global Scale selector +
  Root selector quantising **note playback** (and optionally
  note-entry stepping — builder freeze: playback quantise
  only, stored notes unchanged, so switching scale re-voices
  the song). Chromatic when Scale = Chromatic (default).
- **Transport:** internal true-BPM tempo (BPM knob 40–295
  naming builder-frozen range, Run/Stop switch) standalone
  like LSDJ; **Clock input** when patched is measured and
  followed, overriding internal tempo (owner decision).
  Tempo commands change the internal tempo when no clock is
  patched; with clock patched they are ignored for tempo
  (builder freeze, documented).
- **Live performance (in v1):** Live Mode switch; per-track
  **Cue** controls queued to the chain boundary (builder
  freeze: phrase boundary option via double-cue, LSDJ-style,
  only if trivially safe — default chain boundary), per-track
  Mute/Solo switches, chain-island looping from empty Song
  rows. Start position follows the editor's Song row / Chain /
  Phrase selection (playback-from-here selectors in the strip).
- **Editing suite (full, in v1):** slim clone (chain reusing
  phrases), deep clone (chain + copied phrases), clone phrase,
  copy/cut/paste of steps, phrases, chains, tables, grooves
  and marked ranges, clear phrase, clear instrument column
  (legato conversion), transpose blocks/phrases by chosen
  semitones, purge-unused cleanup — all as context-menu actions
  on the module, each a single history-wrapped ModuleChange.
  No mouse-only or gesture-only editing anywhere.
- **Outputs per track (owner decision):** Pitch CV (V/Oct,
  commands/transposes/scale applied), Gate (note length,
  retrigger-articulated per instrument semantics),
  Instrument CV (0–10 V scaled 0–31; holds last number),
  **Instrument Trigger** pulse (fires when a step carries an
  instrument number), Volume CV (0–10 V), Pan CV (−5…+5 V).
  Commands are applied inside the tracker to these outputs;
  pitch-mode (Fast/Tick/Step/Drum) semantics that belong to
  instrument definitions stay in Module 2.

## Accessibility design

Focused-cell editor (suite pattern): always-live transport
strip (Run, BPM, Live, Scale/Root, status), then Screen
selector (Song/Chain/Phrase/Table/Groove), Track selector,
context Number selector (chain/phrase/table/groove/row),
Step selector (1–16), and a shared relabelled pool whose
controls speak specific names per screen ("Phrase Step Note",
"Table Row Transpose", "Groove Step Ticks"…). A tabbable
read-only **Playback Position** status control speaks the
current track/screen/step as playback runs. Every value speaks
in real units (note names, semitones, %, BPM, ticks). Panel
creation order = reading order: strip → editor → jack groups
by track.

## Clean-room rules (binding)

Original implementation from the public LSDJ manual's
documented concepts + Pan Docs (for note/period ranges).
No source code from LSDJ, any emulator, the M8 firmware, or
Potato Chips read or copied; no song/kit/sample assets (the
factory demo song is our own original composition generated in
code); command names/behaviour rewritten in our own specs.
Final names/descriptions trademark-free (no "LSDJ"/"M8"/
"Game Boy" branding). The M8 contributes **sequencer concepts
only** (volume column, second FX column, true BPM, scale) —
none of its sound engines, effects, or firmware.

## Persistence and presets

Module JSON: song[255][4] chain ids (−1 empty), chains[128]
(lengths + phrase ids + transposes), phrases[255][16] step
structs, tables[32][16], grooves[16][16], table assignments
per type/instrument, plus panel params (BPM, scale/root,
track mutes/solos/groove defaults). Starter presets: Init
song + one short original demo song showcasing chains/phrases/
tables/grooves (owner decision; composed for this module, not
transcribed from any existing song).

Out of scope: sound generation (Modules 1/2), general-purpose
sequencing of arbitrary Rack gear beyond the fixed GB tracks,
MIDI (MIDI-Map natively), sample/speech instruments, song file
import/export formats (.lsdsng etc. — considered only as a
future amendment if ever wanted; none in v1).
