# POLY

<img src="../../images/Poly.png" height="380" alt="POLY in VCV Rack">

A polyphonic synth voice with up to eight notes, stacked saws, a filter, an envelope and a chorus.

## First patch

1. Patch a polyphonic pitch cable into **VOCT** and the matching gates into **GATE**. Rack's MIDI to CV module gives you both.
2. Patch **L** and **R** to your mixer.
3. Turn **UNISON** to stack intervals on each note, and press **MODE** for chorus.

## Controls

| Control | What it does |
|---|---|
| **A**, **D**, **S**, **R** | The envelope: attack, decay, sustain, release |
| **UNISON** | What is stacked on each note: single, 5th, octave, 5th + octave, two octaves, minor, major, octave + 5th, stacked 5ths, stacked octaves, or full |
| **TONE** | Each voice's filter, dark to bright |
| **MODE** | Chorus: OFF, LITE, WIDE, ENS (ensemble) |
| **CHORUS** | Chorus amount |
| **GAIN** | Output level |

The screen shows the stack (STK), the chorus (CHO), its amount (AMT) and how many voices are playing (V).

## Jacks

| Jack | What it does |
|---|---|
| **VOCT** | Notes, one channel per voice |
| **GATE** | Gates, one channel per voice |
| **SPREAD** | CV for how far the voices are detuned |
| **RESET** | Restarts every oscillator together |
| **ENV** (in) | Your own envelope, in place of A D S R |
| **VCA** (in) | Level, 0 to 10 V |
| **FLT** (in) | Audio into each voice's filter |
| **ENV**, **VCA**, **FLT**, **PITCH** (out) | Each voice's envelope, level, filtered sound and pitch, as polyphonic cables |
| **L**, **R** | The finished stereo sound |

## In the plugin

Part of **SynTHBloK 2.4.1**, the free NoiZee ToyZ plugin for VCV Rack 2 (GPL-3.0). In Rack: **Library**, search **SynTHBloK**, **Add**. Builds for Windows, Mac and Linux are on the [Releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases) page.

## Code

- [`src/SynTHBloKPoly.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/blob/master/src/SynTHBloKPoly.cpp)

## History

- [Every change to `SynTHBloKPoly.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/commits/master/src/SynTHBloKPoly.cpp)
- [All SynTHBloK releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases)
- Earlier history, from when it was its own plugin: [NoiZeeToyZ/SynTHBloK-Poly](https://github.com/NoiZeeToyZ/SynTHBloK-Poly/commits) (archived)

[All module pages](README.md) · [SynTHBloK](https://github.com/NoiZeeToyZ/SynTHBloK) · [NoiZee ToyZ](https://github.com/NoiZeeToyZ)
