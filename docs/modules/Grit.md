# GRIT

<img src="../../images/Grit.png" height="380" alt="GRIT in VCV Rack">

A stereo saturator that splits the sound in three. It dirties the mids and leaves your sub clean.

## First patch

1. Patch your sound into **L** and **R**, and the outputs to your mixer. A mono cable in **L** feeds both sides.
2. Pick a **STYLE**, then turn up **DRIVE**.
3. Keep **LOW** at 0 to leave the sub untouched.

Right-click for presets: WARM TAPE, DUB TAPE, GLUE, MID CRUNCH, INDUSTRIAL, HARDCORE and GABBER.

## Controls

| Control | What it does |
|---|---|
| **STYLE** | The kind of dirt, left to right: TAPE, WARM, DRIVE, CRUNCH, CLIP |
| **DRIVE** | How hard the mids are pushed |
| **LOW** | Drive for the lows. At 0 they stay clean. |
| **HIGH** | Drive for the highs |
| **WOBBLE** | Tape wow and flutter |
| **TONE** | Dark to bright |
| **LOW X** | Where the lows end and the mids start, 40 to 600 Hz |
| **HIGH X** | Where the mids end and the highs start, 800 Hz to 8 kHz |
| **MIX** | Clean to driven |
| **OUTPUT** | Output level, -12 to +12 dB |
| **AUTO GAIN** | Keeps the driven sound about as loud as the input, so DRIVE adds dirt and not volume |

The screen shows the style, the sound going through, and how hard each band is working.

## Jacks

| Jack | What it does |
|---|---|
| **STYLE CV**, **DRIVE CV**, **MIX CV** | Move those knobs. 5 V either way covers the whole range. |
| **L**, **R** (in) | Audio in |
| **L**, **R** (out) | Audio out |

## In the plugin

Part of **SynTHBloK 2.4.1**, the free NoiZee ToyZ plugin for VCV Rack 2 (GPL-3.0). In Rack: **Library**, search **SynTHBloK**, **Add**. Builds for Windows, Mac and Linux are on the [Releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases) page.

## Code

- [`src/SynTHBloKGrit.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/blob/master/src/SynTHBloKGrit.cpp)

## History

- [Every change to `SynTHBloKGrit.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/commits/master/src/SynTHBloKGrit.cpp)
- [All SynTHBloK releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases)

[All module pages](README.md) · [SynTHBloK](https://github.com/NoiZeeToyZ/SynTHBloK) · [NoiZee ToyZ](https://github.com/NoiZeeToyZ)
