# PULSE

<img src="../../images/Pulse.png" height="380" alt="PULSE in VCV Rack">

One oscillator that runs from a very slow LFO up to audio, with an envelope, filter, pitch sweep and drive. Use it for sub kicks, 808s, wobble or tremolo.

## First patch: a sub kick

1. Right-click, **Presets**, and choose **ULTRA-LOW KICK**.
2. Patch a trigger into **TRIG**, or press the **TRIG** key.
3. Patch **AUDIO** to your mixer.

The other presets are SMOOTH SUB, FLUTTER PAD, 808 BOOM, SUB DROP, WOBBLE LFO, TREMOLO LFO and PSY CHIRP.

## Modes

| Key | What it does |
|---|---|
| **FREE** | Runs all the time, as an ordinary LFO or drone |
| **LOOP** | The envelope repeats by itself |
| **1-SHOT** | Plays once per trigger. With a gate, it holds while the gate is high. |
| **TRIG** | Plays it by hand |

## Knobs

| Knob | What it does |
|---|---|
| **TUNE** | 0.01 Hz to 8 kHz |
| **WAVE** | Sine, triangle, saw, square, and everything between |
| **PHASE** | Where in the wave it starts. 90 degrees gives a punchy kick. |
| **DRIVE/VCA** | Level up to 1, drive above that |
| **P.SWEEP** | Pitch sweep at the start, up to 48 semitones up or down |
| **S.TIME** | How long the sweep takes |
| **FLUTTER** | Tape-like wobble |
| **TIGHT** | How tight or loose that wobble is |
| **CUTOFF**, **RES** | Filter frequency and resonance |
| **LP>BP** | Low-pass to band-pass |
| **ATTACK**, **DECAY**, **SUSTAIN**, **RELEASE** | The envelope |
| **EXP**, **LIN**, **LOG** | Shape of the envelope's curves |
| **LFO UNI** | LFO output from 0 to 10 V, in place of -5 to +5 V |
| **30 HZ HP** | Cuts rumble below 30 Hz |

## Jacks

| Jack | What it does |
|---|---|
| **TRIG** | Restarts the wave, sweep and envelope |
| **GATE** | Holds the envelope. In LOOP, it loops while high. |
| **V/OCT** | Plays notes, up to 16 voices |
| **RATE**, **CUT** | Move TUNE and CUTOFF at 1 volt per octave |
| **FLUT** | Adds flutter |
| **VCA** | Level, 0 to 10 V |
| **AUDIO** | The finished sound |
| **LFO** | The raw wave, before the filter and level |
| **ENV** | The envelope, 0 to 10 V |
| **EOC** | A trigger at the end of each cycle |

## Tuning

With a cable in **V/OCT**, TUNE only picks the octave, so notes match their names. Right-click, **V/OCT tuning**, to snap TUNE to the nearest note or leave it exactly as set.

## In the plugin

Part of **SynTHBloK 2.4.3**, the free NoiZee ToyZ plugin for VCV Rack 2 (GPL-3.0). In Rack: **Library**, search **SynTHBloK**, **Add**. Builds for Windows, Mac and Linux are on the [Releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases) page.

## Code

- [`src/SynTHBloKPulse.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/blob/master/src/SynTHBloKPulse.cpp)

## History

- [Every change to `SynTHBloKPulse.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/commits/master/src/SynTHBloKPulse.cpp)
- [All SynTHBloK releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases)
- Earlier history, from when it was its own plugin: [NoiZeeToyZ/SynTHBloK-Pulse](https://github.com/NoiZeeToyZ/SynTHBloK-Pulse/commits) (archived)

[All module pages](README.md) · [SynTHBloK](https://github.com/NoiZeeToyZ/SynTHBloK) · [NoiZee ToyZ](https://github.com/NoiZeeToyZ)
