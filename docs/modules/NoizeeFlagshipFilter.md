# MORPH FILTER

<img src="../../images/NoizeeFlagshipFilter.png" height="380" alt="MORPH FILTER in VCV Rack">

A stereo filter that blends from low-pass through band-pass to high-pass on one knob, with drive in front.

## First patch

1. Patch your sound into **L**, or **L** and **R** for stereo.
2. Patch **L** and **R** out to your mixer.
3. Turn **CUTOFF**, then sweep **MORPH**.

## Knobs

Each big knob has its CV jack right below it.

| Knob | What it does |
|---|---|
| **CUTOFF** | Filter frequency, 20 Hz to 20 kHz. Its jack is 1 volt per octave. |
| **RES** | Resonance: a peak at the cutoff |
| **MORPH** | Low-pass on the left, band-pass in the middle, high-pass on the right |
| **DRIVE** | Distortion before the filter |
| **FM** | How much the sound in the FM jack moves the cutoff, fast enough for audio |
| **KEY** | How much the pitch in the KEY jack moves the cutoff. 100% follows the notes exactly. |
| **CHAOS** | Random drift of the cutoff |
| **WIDTH** | 0% is mono, 50% leaves the stereo as it came in, 100% spreads the two sides' cutoffs apart |
| **MIX** | Clean to filtered |

## Extra CV jacks

| Jack | What it does |
|---|---|
| **MODE** | Offsets MORPH |
| **P DECAY** | Damping |
| **C RATE** | Speed of the CHAOS drift |
| **P TONE** | Tilts between the low-pass and high-pass sides |
| **OFFSET** | Makes the drive uneven, for a different tone |
| **R BOOST** | Adds resonance |
| **D TONE** | Adds drive |
| **N WIDTH** | Offsets WIDTH |

## In the plugin

Part of **SynTHBloK 2.4.1**, the free NoiZee ToyZ plugin for VCV Rack 2 (GPL-3.0). In Rack: **Library**, search **SynTHBloK**, **Add**. Builds for Windows, Mac and Linux are on the [Releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases) page.

## Code

- [`src/NoizeeFlagshipFilter.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/blob/master/src/NoizeeFlagshipFilter.cpp)

## History

- [Every change to `NoizeeFlagshipFilter.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/commits/master/src/NoizeeFlagshipFilter.cpp)
- [All SynTHBloK releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases)
- Earlier history, from when it was its own plugin: [NoiZeeToyZ/SynTHBloK-MorphFilter](https://github.com/NoiZeeToyZ/SynTHBloK-MorphFilter/commits) (archived)

[All module pages](README.md) · [SynTHBloK](https://github.com/NoiZeeToyZ/SynTHBloK) · [NoiZee ToyZ](https://github.com/NoiZeeToyZ)
