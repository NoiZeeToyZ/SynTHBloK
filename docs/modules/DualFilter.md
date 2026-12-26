# DUAL FILTER

<img src="../../images/DualFilter.png" height="380" alt="DUAL FILTER in VCV Rack">

Two stereo filters in one module, with an LFO, an envelope, a phaser and a three-band EQ.

## First patch

1. Patch your sound into **IN L**, or both inputs for stereo.
2. Patch **L** and **R** out to your mixer.
3. Turn filter A's **CUTOFF**. In **SERIES**, the sound goes through A and then B.

## Filters A and B

| Control | What it does |
|---|---|
| **CUTOFF** | Filter frequency |
| **RES** | Resonance: a peak at the cutoff |
| **DRIVE** | Thickens the sound before the filter |
| **MODE** | Sweeps from low-pass through band-pass and notch to high-pass |
| **LP**, **BP**, **NT**, **HP** | Jump straight to one of those types |

## Movement and mix

| Control | What it does |
|---|---|
| **LFO RATE** | LFO speed |
| **LFO → CUT** | How far the LFO moves the cutoffs, up to 4 octaves |
| **ENV AMT** | How far the envelope moves the cutoffs, up or down |
| **PHASER** | Phaser level |
| **OFFSET** | With LINK on, how many octaves B sits above or below A |
| **MIX** | Clean to filtered |
| **SERIES**, **PARALLEL**, **STEREO** | A into B, both side by side, or A on the left and B on the right |
| **LINK** | B's cutoff follows A's |
| **TRIG** | Plays the envelope for as long as you hold it |
| **SYNC** | Locks the LFO to the SYNC jack. LFO RATE then picks the clock division. |

## The screen

The curves show both filters. Click a tab (**FILTER A**, **FILTER B**, **LFO**, **ENVELOPE**, **PHASER**, **EQ · MIX**) to see all its settings. Click the arrows or scroll on a line to change it, and right-click a line to type an exact value.

Some settings are only here:

- **SLOPE:** 12, 24 or 48 dB, for each filter
- **LFO:** SHAPE (triangle, saw, square, random), MOVES (both filters, A or B) and TO RES
- **ENVELOPE:** SOURCE is FOLLOW (the input's loudness) or ADSR (the GATE jack or TRIG), with attack, decay, sustain and release
- **PHASER:** rate, depth and feedback
- **EQ:** low, mid and high, 12 dB up or down

## Jacks

| Jack | What it does |
|---|---|
| **IN L**, **IN R** | Audio in. A mono cable in L feeds both sides. |
| **V/OCT** | Moves both cutoffs, 1 volt per octave |
| **CUT A**, **CUT B** | Move one cutoff each |
| **SYNC** | Clock for the LFO |
| **GATE** | Plays the envelope |
| **A**, **B** | Each filter by itself, in mono |
| **L**, **R** | The finished stereo sound |

## In the plugin

Part of **SynTHBloK 2.4.3**, the free NoiZee ToyZ plugin for VCV Rack 2 (GPL-3.0). In Rack: **Library**, search **SynTHBloK**, **Add**. Builds for Windows, Mac and Linux are on the [Releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases) page.

## Code

- [`src/SynTHBloKDualFilter.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/blob/master/src/SynTHBloKDualFilter.cpp)

## History

- [Every change to `SynTHBloKDualFilter.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/commits/master/src/SynTHBloKDualFilter.cpp)
- [All SynTHBloK releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases)
- Earlier history, from when it was its own plugin: [NoiZeeToyZ/SynTHBloK-DualFilter](https://github.com/NoiZeeToyZ/SynTHBloK-DualFilter/commits) (archived)

[All module pages](README.md) · [SynTHBloK](https://github.com/NoiZeeToyZ/SynTHBloK) · [NoiZee ToyZ](https://github.com/NoiZeeToyZ)
