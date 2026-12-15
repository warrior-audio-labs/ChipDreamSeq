# Chip Dream Seq Control Spec (frozen build contract)

Frozen 2026-12-15. Implements `ChipDreamSeq_Design_Spec.md`
(owner decisions 2026-12-15). Final owner name/slug `ChipDreamSeq`.
Manifest 2.0.0 (Rack
ABI major gate).

## Panel format

Focused editor, wide panel (builder freezes exact px size/
coords at build start; SVG generated from final coordinates).
Strip (always live, tab order first): **Run** switch,
**Tempo BPM** knob (40–295, log, speaks BPM), **Live Mode**
switch, **Scale** selector (Chromatic default + major/natural
minor/dorian/mixolydian/major pentatonic/minor pentatonic/
blues builder-frozen set), **Root** selector (C…B snap),
**Playback Position** status control (locked/read-only
quantity speaking e.g. "Phrase 04 Step 09" per screen,
updated in widget step), per-track **Mute** and **Solo**
switches (grouped PU1/PU2/WAV/NOI), per-track **Cue**
momentary switches. Then editor selectors: **Screen**
(Song/Chain/Phrase/Table/Groove), **Track** (Pulse 1/Pulse 2/
Wave/Noise), **Number** (context), **Step** (1–16) / **Row**
(chain/table position), then the shared pool: 7 knobs +
4 selectors + 1 switch = 12 slots, dynamically named per
screen (unused = "Not applicable" inert). Jack row last:
Clock input, then per-track output groups (Pitch, Gate,
Instrument CV, Instrument Trigger, Volume CV, Pan CV) × 4.

### Editor pool fields per screen (builder freeze)

- **Song:** Number = Song Row (0–254); pool: Chain selector
  (for selected Track at Row; −1 empty spoken "Empty").
- **Chain:** Number = Chain (0–127); Row = position in chain
  (1–64 rows, builder-frozen adaptation — the public manual
  states no chain-length cap, so 64 is our documented limit);
  pool: Phrase selector (0–254), Transpose knob (−12…+12
  semitones), Chain Length selector (1–64).
- **Phrase:** Number = Phrase (0–254); Step = 1–16; pool:
  Note selector (Off = hold previous state, Cut = kill this
  step, then note names C2–C8, 73 notes, mapped via the
  Pan Docs period/frequency formulas (pulse
  131072/(2048−p), wave 65536/(2048−p)); Noise track notes
  map to noise clock shift/divisor by frequency), Volume
  selector (— / 0–100%), Instrument selector (— / 1–32),
  Command 1 selector (full names below), Value 1 selector
  (0–255 with per-command spoken units), Command 2, Value 2.
- **Table:** Number = Table (0–31); Step = Row 1–16; pool:
  Envelope Volume selector (0–15), Envelope Speed selector
  (0–15, hold encoding builder-frozen), Transpose selector
  (−12…+12 + "Hold"), Command 1/Value 1, Command 2/Value 2,
  plus two always-present Table-screen pool fields:
  Assignment Target selector (None / Pulse 01–32 / Wave 01–32 /
  Noise 01–32, spoken by type and number) and Assignment
  Table selector (None / Table 0–31) — the tracker-side
  default-table map (3 types × 32 numbers).
- **Groove:** Number = Groove (0–15); Step = 1–16; pool:
  Ticks selector (1–15 ticks for this step; default groove 0
  = 6 ticks every step, per manual examples 6/6 straight and
  8/5 swing by alternating even/odd step values), plus
  per-track Default Groove selector shown in Track context.

### Command list (selector order, spoken full names)

Off, Table, Maybe (Probability), Chord, Delay Note,
Envelope, Frame/Fine-Tune, Groove, Hop, Kill, Slide,
Master Volume, Output (Pan), Pitch Bend, Retrigger/Resync,
Sweep/Shape, Tempo, Vibrato, Duty/Wave Frame, Randomize.
Value semantics per command are builder-frozen from the
public manual (e.g. Chord = two semitone offsets, Tempo =
BPM value, Vibrato = speed/depth nibbles spoken as Hz and
semitones) — each command's two nibbles get spoken sub-names
in the editor where the quantity allows (builder freeze:
Value 1 selector speaks the command-specific reading).

## Inputs/outputs

Inputs (1): CLOCK_INPUT. Outputs (24): per track in order
PU1_PITCH_OUTPUT, PU1_GATE_OUTPUT, PU1_INSTRUMENT_OUTPUT,
PU1_INSTRUMENT_TRIGGER_OUTPUT, PU1_VOLUME_OUTPUT,
PU1_PAN_OUTPUT, then PU2_*, WAV_*, NOI_* same order. No lights
(status is the Position control).

## Engine rules (builder freezes)

- Timing: true-BPM step clock. Step = 16th note at current
  BPM (internal knob/default 140 builder freeze, or measured
  clock period when Clock patched: Schmitt edges, EMA period,
  last interval held when unpatched). Ticks subdivide each
  step per the track's groove (ticks A/B pair lengths);
  tables/commands that act per tick use the tick accumulator.
  LSDJ tempo-command values map to BPM (same 40–295 range;
  builder freeze documented).
- Playback: Song rows advance per track independently when a
  chain ends (empty Song cell = track rests that row; live
  islands stop at empty rows in Live Mode). Chain rows advance
  phrases with per-row transpose added to note pitch
  (pitch CV computed in tracker; scale quantisation applied
  at note onset when Scale ≠ Chromatic; stored notes
  unmodified).
- Phrase steps: Note onset sets pitch (hardware note range;
  Noise notes map to noise periods) and gate behaviour —
  gate held until next note/cut/kill/step gate-length builder
  freeze (default: gate high for the step, retrigger per
  step). Instrument field present → Instrument CV = (n−1)/31
  × 10 V, Trigger pulse = 10 V for one tick, default table
  (tracker assignment) auto-starts; absent → CV holds, no
  pulse (legato). Volume field sets Volume CV 0–10 V ×
  fraction; absent holds. Commands execute per their frozen
  semantics against pitch/volume/pan/outputs; table rows run
  per tick while active (envelope steps volume, transpose
  offsets pitch, commands dispatch; table Hop/Groove rules
  builder-frozen from the manual).
- Commands needing instrument-side behaviour (Duty/Wave
  Frame, Sweep/Shape, Frame) output via pitch/volume/pan side
  effects where mappable (e.g. Duty → output duties are
  Module 2's; builder freeze: these commands instead emit
  their effect as pitch/volume/pan CV shaping in the tracker
  AND are documented as no-ops when driving Module 1 raw —
  honest builder freeze to avoid a private protocol; the
  audible LSDJ articulations that matter — bends, slides,
  vibrato, envelopes, hops, kills, pans, arps, retriggers —
  land on the standard outputs).
- Live cueing: Cue switch per track queues the chain at the
  editor's Song Row for that track; takes effect at the next
  chain boundary (phrase boundary if Live double-quantise
  builder option proves safe); Solo/Mute gate the track's
  outputs (gate low, CVs held). Start-from-here: Run starts
  playback at the editor's current Song Row/Chain/Phrase
  context per screen.
- Editing actions: slim/deep clone, clone phrase/table/
  groove, copy/cut/paste steps & marked ranges (range = editor
  Number/Step bounds set by builder-frozen mark actions in the
  context menu), clear phrase/instrument column, transpose
  phrase/range, purge unused chains/phrases/tables — all
  ModuleChange-wrapped, all clamped to pool bounds, next-free
  slot search downward from the clone source (frozen).
- All stored numbers clamped on JSON load (ids, notes,
  volumes, commands 0–18, values 0–255); missing pools default
  empty/Init. Effective spoken values: pool quantities speak
  stored fields (not playback-modulated values — playback
  cursor is the Position control's job).

## Persistence

Module JSON keys: `song` (255×4), `chains`, `phrases`, `tables` (32×16),
`grooves`, `tableAssign` (per type/instrument, −1 or 0–31),
per-track groove defaults live in params. Presets = same JSON shape;
demo song preset generated in code (original composition).

## Manifest

Slug `ChipDreamSeq`, name "Chip Dream Seq", version
2.0.0, tags ["Sequencer", "Utility"] (confirm at build).

## Phase 0 pinned IDs, coordinates, and command readings (2026-12-15)

Verified against the public LSDJ v9.2.6 + v5.7.6 manuals and
Pan Docs. Corrections to earlier builder freezes: Song rows
**255 (0–254)**, Tables **32 (0–31)** (manual limits), groove
= one tick count per step (1–15, default 6).

Param IDs in config order (42): RUN_SWITCH, BPM_KNOB,
LIVE_MODE_SWITCH, SCALE_SELECTOR, ROOT_SELECTOR,
POSITION_STATUS, then per track PU1/PU2/WAV/NOI:
MUTE_SWITCH, SOLO_SWITCH, CUE_SWITCH, GROOVE_SELECTOR (×4),
SCREEN_SELECTOR, TRACK_SELECTOR, NUMBER_SELECTOR,
STEP_ROW_SELECTOR, pool EDITOR_SELECT_1..4,
EDITOR_SWITCH_1, EDITOR_KNOB_1..7.

Panel 720 × 380, creation order strict (y, x):
- Strip y=38: Run switch x=40; BPM knob x=95; Live switch
  x=150; Scale selector x=205; Root selector x=260; Position
  status x=315.
- Track row y=72: per track group at x=45+i·170: Mute, Solo,
  Cue switches (35 px stride), Groove selector.
- Editor selectors y=112: Screen x=60; Track x=140; Number
  x=230; Step/Row x=320.
- Pool band y=152: 12 slots x=45+i·52 — Select 1–4, Switch,
  Knobs 1–7.
- Jack row y=350: Clock x=35, then 24 outputs at 27 px stride
  (x=62 + i·27), grouped Pitch/Gate/Instrument/Trigger/
  Volume/Pan per track.

Command value readings (builder-frozen constants, spoken by
the Value selectors in these units):
- Table (A): 0–31 start table, 32 = Stop Table.
- Maybe (B): high nibble = trigger probability %
  (nibble/16 × 100, builder constant); low nibble stored,
  spoken but unused without Kit instruments.
- Chord (C): two semitone offsets (0–15 each); arp cycle
  [0, x, y] per tick; Noise: relative shape offset every
  2 ticks.
- Delay (D): 0–15 ticks (low nibble).
- Envelope (E): Pulse/Noise — high nibble initial volume
  0–15, low nibble release (0/8 none, 1–7 decrease speed,
  9–F increase speed) as a single-segment override until the
  next instrument trigger; Wave — value 0–3 = 0/25/50/100%.
- Frame (F): Pulse — high nibble PU2 transpose semitones
  (−8…+7), low nibble fine tune in 1/32 semitones
  (−8…+7 steps); Wave — relative frame offset −128…+127
  wraps within the instrument's cycle.
- Groove (G): groove 0–15.
- Hop (H): Phrase — 0x00–0x0F next phrase at step (low
  nibble), 0x10–0xFE hop back (high nibble = count−1) to step,
  0xFF stop; Table — high nibble loop count (0 = forever),
  low nibble destination row.
- Kill (K): 0–255 ticks (0 = immediate).
- Slide (L): duration in ticks (builder freeze: always ticks
  in this true-BPM engine — documented deviation from the
  manual's FAST-mode seconds).
- Master Volume (M): nibbles L/R independently — 0–7 absolute
  (×1/7), 8 none, 9–B +1…+3 steps, C none, D–F −1…−3 steps.
- Output (O): low 2 bits — 0 Left, 1 Right, 2 Both, 3 None.
- Pitch Bend (P): signed byte speed; pitch rate =
  value/16 semitones per step (builder constant), applied per
  instrument Pitch Mode semantics in Module 2 / per tick here.
- Retrigger (R): high nibble volume change (0 none, 1–7 up
  steps, 8–F down steps), low nibble interval index into
  [1,2,3,4,6,8,12,16,24,32,48,64,96,128,192,Once] ticks.
- Sweep/Shape (S): Pulse 1 only — high nibble pitch shift
  digit, low nibble velocity digit mapped to Module 1
  hardware sweep shift/pace equivalents (builder constants,
  no-op on Pulse 2); Noise — relative octave/divisor offsets
  signed nibbles −8…+7.
- Tempo (T): byte → BPM (0–39 → 256+byte, 40–255 → byte);
  applied only when no Clock is patched.
- Vibrato (V): high nibble speed, low nibble depth into
  [0, 0.125, 0.25, 0.375, 0.5, 0.75, 1, 1.5, 2, 2.5, 3, 3.5,
  4, 5, 6, 8] semitones (builder table).
- Wave (W): Pulse — low 2 bits duty index; Wave — high nibble
  speed override, low nibble length override (0 = no change).
- Randomize (Z): repeats the previous non-Z/H/G/D command
  adding seeded-RNG 0..nibble per digit.

Gate semantics (pinned): a note step raises Gate for that
step's duration (groove ticks); Off leaves the previous
gate/envelope state running; Cut kills immediately; Kill
command schedules expiry in ticks; instrument steps pulse
Instrument Trigger for exactly one tick.
