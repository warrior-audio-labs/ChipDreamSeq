# Chip Dream Seq Acceptance Checklist (owner ear tests, VoiceOver + Rack)

Restart Rack after install. Connect outputs to Chip Dream
Synth / Chip Dream Groove (or any V/Oct synth) per track.

## Composition and editing

- [ ] Screen/Track/Number/Step selectors move around the whole
      song; pool fields speak specific names per screen
      (Phrase Step Note, Table Row Transpose, Groove Step
      Ticks…). Note entry speaks note names (Noise steps use
      the noise note range); Off/Cut/empty are clearly distinct.
- [ ] Song → Chain → Phrase playback advances correctly across
      shared pools: the same chain on two tracks plays in both;
      chain transposes shift pitch by the set semitones.
- [ ] Editing suite: slim clone reuses phrases, deep clone
      copies them (verified by editing the copy only); copy/
      cut/paste steps and marked ranges; clear phrase and
      clear instrument column (legato) work; transpose phrase/
      range shifts notes; purge removes unused slots. Each
      action is one undo step.

## Playback, commands, tables, grooves

- [ ] Internal BPM runs standalone; Tempo commands change it;
      patched Clock overrides tempo (measured) and unpatching
      restores internal BPM. Run/Stop and start-from-here per
      screen behave.
- [ ] Every command sounds/effects as named: Pitch Bend,
      Vibrato, Slide, Chord arpeggio, Envelope, Hop, Kill,
      Retrigger, Delay Note, Maybe probability, Randomize,
      Tempo, Groove select, Pan (Output), Master Volume,
      Duty/Wave Frame and Sweep/Shape (documented behaviour
      with Modules 1/2), Table start/stop.
- [ ] Tables: default assignment auto-starts on instrument
      trigger (and A-command starts/stops manually); rows step
      envelope/transpose/commands per tick at groove rate.
- [ ] Grooves: tick-pair lengths swing steps as set; per-track
      groove selection applies independently.
- [ ] Scale/Root: non-Chromatic scales quantise playback notes
      (stored notes unchanged when switching back); Chromatic
      is neutral.

## Live performance and outputs

- [ ] Live Mode cueing: per-track Cue queues the Song-Row chain
      at the next chain boundary; empty-row islands loop;
      Mute/Solo per track silence/emphasise correctly.
- [ ] Per-track outputs: Pitch (V/Oct, commands applied), Gate
      (note lengths, legato on bare notes), Instrument CV
      (holds number, 0–10 V scaled), Instrument Trigger pulses
      only on instrument steps, Volume CV and Pan CV follow
      step volume/Output command values.
- [ ] Demo song preset plays a coherent original piece using
      chains/phrases/tables/grooves; Init song is empty but
      editable; full tab walk in panel order; audit clean.
