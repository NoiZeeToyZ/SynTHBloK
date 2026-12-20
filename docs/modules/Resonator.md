# RESONATOR

<img src="../../images/Resonator.png" height="380" alt="RESONATOR in VCV Rack">

Turns any sound, or a single strike, into something that rings like metal, wood, a drum skin or a tube.

## First patch

1. Patch **L** and **R** out to your mixer.
2. Press **STRIKE**. You should hear the body ring.
3. Press **MODE** to step through METAL, WOOD, MEMBRANE and TUBE.
4. Patch notes into **V/OCT** and a trigger into **STRIKE** to play it, or patch a drum loop into **L** to ring the body with it.

## Controls

| Control | What it does |
|---|---|
| **BODY** | Tuning of the body |
| **RES** | How long and how clearly it rings |
| **EXCITE** | How hard the body is hit |
| **BLEND** | Clean input to ringing body |
| **DAMPEN** | How quickly the material soaks up the ring |
| **MODE** | Changes the body. The screen shows which one. |
| **STRIKE** | Hits the body once |

## Jacks

| Jack | What it does |
|---|---|
| **BODY CV**, **RES CV**, **EXC CV**, **BLEND CV** | Move the four top knobs |
| **TUNE**, **RES**, **EXCITER**, **DAMPEN** | A second CV input for tuning, resonance, exciter and damping |
| **V/OCT** | Plays the body at 1 volt per octave |
| **STRIKE** | One hit per gate |
| **L**, **R** (in) | Audio in. A mono cable in L feeds both sides. |
| **L**, **R** (out) | Audio out |
| **ENV** | The envelope of the hit |
| **BODY** (out) | The sound of the body by itself |

## In the plugin

Part of **SynTHBloK 2.4.1**, the free NoiZee ToyZ plugin for VCV Rack 2 (GPL-3.0). In Rack: **Library**, search **SynTHBloK**, **Add**. Builds for Windows, Mac and Linux are on the [Releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases) page.

## Code

- [`src/SynTHBloKFilter.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/blob/master/src/SynTHBloKFilter.cpp)

## History

- [Every change to `SynTHBloKFilter.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/commits/master/src/SynTHBloKFilter.cpp)
- [All SynTHBloK releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases)
- Earlier history, from when it was its own plugin: [NoiZeeToyZ/SynTHBloK-Resonator](https://github.com/NoiZeeToyZ/SynTHBloK-Resonator/commits) (archived)

[All module pages](README.md) · [SynTHBloK](https://github.com/NoiZeeToyZ/SynTHBloK) · [NoiZee ToyZ](https://github.com/NoiZeeToyZ)
