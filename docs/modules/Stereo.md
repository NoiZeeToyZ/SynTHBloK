# STEREO PHASER

<img src="../../images/Stereo.png" height="380" alt="STEREO PHASER in VCV Rack">

Takes a mono sound and gives you a wide, polished stereo one, with tone, compression and clipping along the way.

## First patch

1. Patch a sound into **INPUT**, at the bottom left. It is a mono input. Before 2.4.3 this jack was labelled MAIN.
2. Patch **L** and **R** to your mixer.
3. Turn **WIDTH** past the middle for a wider sound.

## Knobs

Every knob except LEVEL and MIX has its CV jack right below it.

| Knob | What it does |
|---|---|
| **TILT** | Darker to the left, brighter to the right |
| **WIDTH** | Mono to the left, extra wide to the right |
| **AIR** | Adds sparkle at the top |
| **GLUE** | Compression that holds the sound together |
| **PUNCH** | Brings out the start of each hit |
| **CLIP** | Clipping, from gentle to hard |
| **LEVEL** | Output level |
| **MIX** | Clean to processed |

## The screen

The left side shows your sound as dots. A narrow column in the middle is mono, and dots spread towards **L** and **R** as the sound gets wider.

| Readout | What it shows |
|---|---|
| **WIDTH** | Current width, including CV |
| **TILT** | Current tilt, including CV: minus is darker, plus is brighter |
| **GLUE** | How many dB the compressor is pulling down |
| **PHASE** | How alike left and right are. +1 is mono, near 0 is wide. Below 0, parts of the sound get quieter if it is played in mono. |
| **OUT L**, **OUT R** | Output levels |

## In the plugin

Part of **SynTHBloK 2.4.3**, the free NoiZee ToyZ plugin for VCV Rack 2 (GPL-3.0). In Rack: **Library**, search **SynTHBloK**, **Add**. Builds for Windows, Mac and Linux are on the [Releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases) page.

## Code

- [`src/SynTHBloKStereo.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/blob/master/src/SynTHBloKStereo.cpp)

## History

- [Every change to `SynTHBloKStereo.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/commits/master/src/SynTHBloKStereo.cpp)
- [All SynTHBloK releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases)
- Earlier history, from when it was its own plugin: [NoiZeeToyZ/SynTHBloK-StereoPhaser](https://github.com/NoiZeeToyZ/SynTHBloK-StereoPhaser/commits) (archived)

[All module pages](README.md) · [SynTHBloK](https://github.com/NoiZeeToyZ/SynTHBloK) · [NoiZee ToyZ](https://github.com/NoiZeeToyZ)
