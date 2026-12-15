# Chip Dream Seq

This is the Chip Dream Seq, a plugin module for VCV Rack. It
is a sequencer in the old-school style of tracker sequencers,
used to make chiptune music from back in the day. As a totally
blind person, for a long while I have wanted to make chiptune
music, but the hardware and software and tracker sequencers
used to make chiptune music have been, and still remain
inaccessible to blind users. With the advent of the RackAccess
solution and VCV Rack becoming accessible to blind users, I
wondered if I could make some modules that would assist me in
my goal of making chiptune music. This is one of those modules.
This is the third of three modules in the ChipDream System. It
is completely compatible with the RackAccess accessibility
solution and should be 100% usable by blind users running
screen readers. It was vibe-coded with AI, OpenCode
specifically. I am not a software developer and I do not claim
to be. If you are a user, feel free to enjoy this plugin and
report any bugs or errors you may find. If you are a developer
and feel that you can make a meaningful contribution to the
development of this plugin, then please feel free to submit
your contributions for review.

Part of the **ChipDream System**: Chip Dream Synth, Chip Dream
Groove, and Chip Dream Seq (separate packages, built in order).

An accessible tracker sequencer for VCV Rack, built
RackAccess-first: a Song/Chain/Phrase tracker for
four fixed sound channels, with instruments by number, tables,
grooves, the full command set, live cueing, and a complete
spoken editing workflow. Sequencer only — it plays Chip Dream
Synth and Chip Dream Groove (or any V/Oct voice) over
ordinary CV cables. Original clean-room implementation from
public documentation; no third-party code, songs, or assets.

## Using with VoiceOver and RackAccess

Transport strip first (Run, BPM, Live, Scale/Root, spoken
Playback Position, per-track Mute/Solo/Cue), then Screen/
Track/Number/Step selectors with a relabelled editor pool that
speaks specific names per screen. Values speak in real units
(note names, semitones, percent, BPM, ticks). Editing actions
(clone, copy/cut/paste, transpose, purge) live in the module
context menu, each one undoable step.

Full control list: ChipDreamSeq_Control_Spec.md.

## Building from source

Requirements: VCV Rack 2.x and the Rack SDK, GNU Make, C++11.
No extra dependencies.

```
export RACK_DIR=/path/to/Rack-SDK
make            # build plugin
make dist       # create .vcvplugin package
```

Windows: MSYS2 (mingw64) with the Windows Rack SDK. GitHub
Actions builds all four platforms; a tag matching the
`plugin.json` version publishes (MAJOR must match Rack ABI,
currently 2).

## Licence

GPL-3.0-or-later (see LICENSE).
