# SNARE / HAT

<img src="../../images/SnareHat.png" height="380" alt="SNARE / HAT in VCV Rack">

A snare and hi-hats in one module. The closed hat cuts off the open hat, like a real pair.

## First patch

1. Patch triggers into **SNARE**, **C HAT** and **O HAT**.
2. Patch **MIX** to your mixer, or use **SNARE** and **HAT** to mix them separately.

To hear it without triggers, right-click and choose one of the **audition** lines.

## Knobs

| Knob | What it does |
|---|---|
| **TUNE** | Snare pitch, 120 to 400 Hz |
| **SNAP** | Amount of snare noise |
| **S DEC** | Snare length, 60 to 500 ms |
| **H TUNE** | Pitch of the metal in the hats |
| **H DEC** | Closed hat length, 10 to 150 ms |
| **OPEN** | Open hat length, 150 ms to 1.2 s |
| **BODY** | Snare body against noise tone |
| **DRIVE** | Snare distortion |
| **H TONE** | Hat brightness: a high-pass filter, 3 to 10 kHz |
| **S LEVEL**, **H LEVEL** | Snare and hat levels |
| **ACCENT** | How much the trigger's voltage sets how hard each hit plays |

## Jacks

| Jack | What it does |
|---|---|
| **SNARE** (in) | Plays the snare |
| **C HAT** | Plays the closed hat and stops the open one |
| **O HAT** | Plays the open hat |
| **SNARE**, **HAT** (out) | Each sound by itself |
| **MIX** | Both together |

## In the plugin

Part of **SynTHBloK 2.4.1**, the free NoiZee ToyZ plugin for VCV Rack 2 (GPL-3.0). In Rack: **Library**, search **SynTHBloK**, **Add**. Builds for Windows, Mac and Linux are on the [Releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases) page.

## Code

- [`src/SynTHBloKSnareHat.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/blob/master/src/SynTHBloKSnareHat.cpp)

## History

- [Every change to `SynTHBloKSnareHat.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/commits/master/src/SynTHBloKSnareHat.cpp)
- [All SynTHBloK releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases)
- Earlier history, from when it was its own plugin: [NoiZeeToyZ/SynTHBloK-SnareHat](https://github.com/NoiZeeToyZ/SynTHBloK-SnareHat/commits) (archived)

[All module pages](README.md) · [SynTHBloK](https://github.com/NoiZeeToyZ/SynTHBloK) · [NoiZee ToyZ](https://github.com/NoiZeeToyZ)
