# GreasyCratez Morphz 0.2.1

![Morphz](docs/screenshots/morphz.png)

Standalone instrument • own skin • standard MIDI • 23 December 2026

An additive morphing synthesizer for Akai MPC standalones. Four sources sit at the corners of a square. The puck does not crossfade them: every note is 64 sine
partials and 16 bands of noise, and the puck interpolates the level of each partial, the tuning of each partial, the
noise and the way each source changes over a note. Half way between a bell and a choir is not a bell plus a choir, it
is one instrument whose partials are part way from a bell's tuning to a voice's.

## Status (honest)

- **0.2.1 was tested on an MPC Key 61 (MPC OS 3.11.0.12)** (`tested.json`). Not tried on a 64-bit (Gen2)
  MPC or in the MPC desktop software.
- **Built and tested on the PC** (0.2.1 on 2026-12-22): engine probe (pitch, the morph, every program, the Drift and
  Steps paths over many cycles, display limits,
  stress at 44.1 / 48 / 96 kHz), SDK validator 0 errors / 0 warnings, host simulator 19 passed / 0 warnings / 0
  failures, preset report PASS, native + arm32 + arm64 builds, desktop snapshot of all six pages.
- The programs were levelled by measurement (loudness, peaks, left/right balance, spectrograms).
- Details not separately checked and worth watching on an MPC: the live light (a second XY pad that only shows, moved by the plugin about 15 times a
  second) under the player's puck, and the 16 live spectrum bars.
- CPU on the PC: 8 voices of 64 partials use about 2.6 % of one core, 12 voices 3.5 %. The MPC's processor is several
  times slower; no hardware CPU figure is claimed. If the MPC's CPU meter climbs, lower **Voices** on the PLAY page.

## Not in this version

- **No sample or picture import.** The 32 source models are formulas (`src/mz_models.h`); nothing analyses a WAV,
  AIFF or BMP. Resynthesis of your own samples is the obvious next step and is not started.
- No drawing of single harmonics, no multisample layers, no timeline of breakpoints: motion comes from the ten
  **Path** shapes, the mod envelope, the wheel and pressure.
- No BENT page yet, no MPE, no desktop (MPC software) layout: the desktop shows the touch pages.
- It does not run on the MPC Sample (instruments do not).

## Install

1. Copy the whole **GreasyCratez - VST - Morphz** folder into **VST2 Plugins** at the top of a drive.
2. The MPC must run **MPC OS 3.10.1 or later**, with Preferences → Enhancements (Beta) → **Enable Enhancements** and
   **External Plugin Support** switched on. Restart with the drive in, then add Morphz to a plugin track.

## Pages (Q-Links are vertical columns of four on every page: top knob = top control)

| Page | Columns |
| --- | --- |
| **MORPH** | The square: touch it to move the puck (A top left, B top right, C bottom left, D bottom right). The soft light shows where the sound really is after the path, envelope, wheel and pressure; the bars above are the live spectrum. **MORPH** Morph X, Morph Y, Size, Rate · **PATH** Path, Sync, Start, Turn · **SOUND** Bright, Formant, Time, Volume |
| **SOURCES** | One column per source, under a picture of its model: Model (32), Level, Tune, Tone |
| **SHAPE** | **HARMONICS** Odd Even, Stretch, Drift, Spread · **FILTER** Cutoff, Peak, Env, Key · **VOICE** Vowel, Mix, Noise, Tone |
| **ENV** | **AMP** and **MOD** envelopes (Attack, Decay, Sustain, Release) · **LFO** Rate, Vibrato, Wobble, Delay · **ROUTING** Env to X, Env to Y, Vel Bright, Vel Level |
| **FX** | **CHORUS** Chorus, Rate, Depth, Width · **DELAY** Delay, Time, Repeat, Tone · **REVERB** Reverb, Size, Damp, Mod · **TONE** Drive, Low, High |
| **PLAY** | **KEYS** Voices, Glide, Bend, Fine Tune · **WHEEL** destination, amount · **PRESSURE** destination, amount |

In the MPC's Program mode the 16 Q-Links are: Morph X / Y / Size / Rate, Bright / Formant / Time / Volume,
Cutoff / Peak / Filter Env / Drift, Attack / Release / Reverb / Chorus.

## What the controls do

- **Path** moves the puck by itself: Circle, Eight, Corners, Diagonal, Sweep X, Sweep Y, Spiral, Drift (never quite
  repeats), Steps (jumps to a corner four times a cycle, in another order each cycle). **Size** is how far, **Rate** how fast; **Sync** locks a
  cycle to 8 bars … 1/16 of the MPC's tempo; **Turn** rotates the shape. **Start**: Free = one path for all notes,
  Note = every note starts its own, Once = it runs one time and stays.
- **Time** stretches how fast every source moves through its own life (attack, bloom, decay, the slow swing of the
  pads) without changing pitch. **Formant** moves the body of the sound without moving the notes. **Bright** tilts
  the partials.
- **Tune** of a source is morphed too: with A at 0 and B at +12 the puck glides the pitch between them.
- **Stretch** pulls the partials apart like a bell or a piano string, or together. **Drift** lets each partial wander
  a few cents on its own. **Spread** fans the partials out left and right.
- **Cutoff / Peak** are a low-pass worked on the partials themselves (no filter circuit, nothing to alias);
  Cutoff 100 % is fully open. **Vowel** (Ah, Eh, Ee, Oh, Oo) with **Mix** puts a mouth round any sound.
- **Noise** scales the sources' breath, bow and hammer noise; **Tone** makes it darker or brighter.

## Programs (32)

Pads that move: First Light, Glass Cathedral, Velvet Section, Choir Circle, Hollow Tide, Metal Sky, Slow Aurora, Warm
Blanket, Fifth Season, Air Organ. Keys: Tine Dream (wheel = Morph X), Hammer And Air, Nylon Halo, Crystal Keys, Pipe
Loft, Drawbar Spin. Bells: Bell Bloom (a bell that opens into glass), Mallet Garden, Gong Ritual, Stretch Bells, Breath
Of Bells. Voices and winds: Vox Machine, Odd Voices, Flute Breath (pressure = Morph X), Reed Lead, Brass Rise. Bass and
lead: Deep Sub, Acid Morph, Wide Saws. Rhythm (set the tempo): Step Shards, Pulse Engine. And Clean Slate to start
from.

All are levelled to the same loudness on a four-note chord (`python tools/bank.py --level`).

## Build

`python tools/build_all.py` from this folder (SDK 1.2, Pillow, NumPy): parameter contract → programs → engine probe →
native build → skin (live parts laid on the baked 3D plates in `tools/chassis/`) → logo check → tile → native + arm32 + arm64 → host simulator → preset report →
previews → zip in `dist/`. Add `--wav` to also write every program as a WAV into `build/demo/`.

The parameter list (order and ids are permanent) lives in `tools/panel.py`; the programs in `tools/bank.py`.

The skin (0.2.0) is Culturez's sister: the same bench, dressed for light. A midnight-blue panel between honey-maple
cheeks, black knobs with satin aluminium caps, glass read-outs in ice blue, and on MORPH a square glass light table
in a nickel frame with a jewel lamp for each source. Positions are in `tools/panel_geom.py`; the print is
`tools/panel_paint.py`; the plates are baked with Blender 5 (`blender -b -P tools/render_plates.py -- --page MORPH`,
only needed when the panel itself changes). The sound, parameters, programs and Q-Link map are those of 0.1.0.

## Changes

- **0.2.1**: fixes the **Drift** and **Steps** paths when Path Start is Free (the default). Drift jumped once a cycle
  instead of wandering on, and Steps went round the same four corners for ever; now Drift runs on smoothly and Steps takes
  another order each cycle, free-running and synced. Synced to a playing song, the same bar always gets the same moves.
  **Projects that use Drift or Steps with Start = Free will move differently from before**, and so will the programs
  Glass Cathedral, Metal Sky, Warm Blanket, Mallet Garden and Step Shards. The other paths, Start = Note and Once, and
  the other 27 programs sound exactly as in 0.2.0. Parameters and programs are unchanged.
- **0.2.0**: first public release. The skin: a midnight-blue panel between honey-maple cheeks, black knobs with satin
  aluminium caps, ice-blue glass read-outs, a square glass light table on MORPH with a jewel lamp for each source, and
  the Greasy.wtf mark. 97 parameters, 32 programs, six pages.

## Contact

Found a bug? Open an issue here with the plugin version, your MPC model and MPC OS version.
Anything else: [support@greasy.wtf](mailto:support@greasy.wtf). New releases and announcements:
[Discord](https://greasy.wtf/discord). Made something with it? We love being tagged:
[X @GreasyCratez](https://x.com/GreasyCratez) · [Instagram @greasy.wtf](https://instagram.com/greasy.wtf) ·
[Reddit u/GreasyCratez](https://www.reddit.com/user/GreasyCratez/),
or post it in #show-and-tell on [Discord](https://greasy.wtf/discord).
All GreasyCratez plugins: [greasy.wtf/cratez](https://greasy.wtf/cratez).

## Licence and credits

MIT (see LICENSE), Copyright (c) 2026 GreasyCratez. The synthesis is our own code; no code, presets, samples or artwork
from any other product are used. The knobs are our own Blender models (the Culturez knob with an aluminium cap); their pointer is the family's engraved line (`tools/knob_indent_line.py`). Fonts:
Barlow Semi Condensed and Titillium Web (SIL Open Font License, `tools/fonts/`).
