# SYMPHONICS

<img src="../../images/Symphonics.png" height="380" alt="SYMPHONICS in VCV Rack">

Four string voices (contrabass, cello, viola and violin) that play your chords, each with its own line. It makes no sound by itself: it sends notes to a synth.

## First patch

It pairs well with [POLY](https://github.com/NoiZeeToyZ/SynTHBloK/blob/master/docs/modules/Poly.md).

1. Patch a 1/16 clock into **CLOCK**.
2. Patch **PITCH** to POLY's **VOCT**, **GATE** to its **GATE**, and **EXPR** to its **VCA** input.
3. Patch a chord's root note into **ROOT** (1 volt per octave) and set the kind of chord at **CHORD**.

It needs the clock to play. With nothing in CHORD, the chord is minor. With nothing in ROOT, it holds its own D minor chord. A song module such as COMPOSER can move it through four chords.

## Controls

| Control | What it does |
|---|---|
| **ADAGIO** | Long notes that swell slowly |
| **SPICCATO** | Short, driving notes over a held bass |
| **STABS** | Hard hits |
| **SPREAD** | How high the violin sits |
| **MOTION** | How far the middle voices move from chord to chord |
| **CHAOS** | More unusual bass notes and bigger jumps |

The screen shows the chord, the note each voice plays, and a score that lights up as they play.

## Jacks

| Jack | What it does |
|---|---|
| **CLOCK** | 1/16 notes |
| **RESET** | Back to the start of the bar |
| **STYLE** | 0 to 10 V: adagio, spiccato, stabs |
| **ROOT** | The chord's root note, 1 volt per octave |
| **CHORD** | 0 to 10 V in eight steps: minor, major, m7, 7, maj7, sus2, sus4, power |
| **PITCH** | Four channels, in this order: contrabass, cello, viola, violin |
| **GATE** | Four channels, one per voice |
| **EXPR** | Four channels, 0 to 10 V: how hard each voice is bowed |
| **BASS**, **CELLO**, **VIOLA**, **VIOLIN** | Each voice's notes by itself, 1 volt per octave |
| **B.GATE**, **C.GATE**, **VA.GATE**, **V.GATE** | Each voice's gate |
| **B.EXPR**, **C.EXPR**, **VA.EXPR**, **V.EXPR** | How hard each voice is bowed, 0 to 10 V |

Use **PITCH**, **GATE** and **EXPR** to play all four on one polyphonic synth, or the rows below to give each voice its own synth.

## In the plugin

Part of **SynTHBloK 2.4.3**, the free NoiZee ToyZ plugin for VCV Rack 2 (GPL-3.0). In Rack: **Library**, search **SynTHBloK**, **Add**. Builds for Windows, Mac and Linux are on the [Releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases) page.

## Code

- [`src/SynTHBloKSymphonics.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/blob/master/src/SynTHBloKSymphonics.cpp)

## History

- [Every change to `SynTHBloKSymphonics.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/commits/master/src/SynTHBloKSymphonics.cpp)
- [All SynTHBloK releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases)

[All module pages](README.md) · [SynTHBloK](https://github.com/NoiZeeToyZ/SynTHBloK) · [NoiZee ToyZ](https://github.com/NoiZeeToyZ)
