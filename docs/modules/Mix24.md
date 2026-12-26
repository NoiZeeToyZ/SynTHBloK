# MIX FIRE EDITION

<img src="../../images/Mix24.png" height="380" alt="MIX FIRE EDITION in VCV Rack"> <img src="../../images/Mix8.png" height="380" alt="MIX-8"> <img src="../../images/Mix12.png" height="380" alt="MIX-12">

Three stereo mixers that work the same way: **MIX-6**, **MIX-8** and **MIX-12**, with six, eight and twelve channels. Every channel has its own tone, drive and compression, and there is a built-in effect to share.

## First patch

1. Patch each sound into a channel's **L** jack, and **R** too if it is stereo. One cable plays in mono.
2. Patch **L** and **R** under **ROW CV / MAIN OUT** to your audio module.
3. Set the levels with **LVL**.
4. For the effect, turn up **SEND** on a channel, pick a **PROGRAM** and set **RETURN**.

## Each channel

| Control | What it does |
|---|---|
| **LVL** | Level, up to +6 dB |
| **PAN** or **WID** | Left to right, or stereo width |
| **TILT** | Darker or brighter |
| **DRIVE** | Dirt |
| **AIR** | Sparkle at the top |
| **GLUE** | Compression |
| **SEND** | How much goes to the effect |
| **MUTE**, **SOLO** | Silence this channel, or hear only this one |

The small screen above the jacks names what is plugged in. Right-click to choose PAN or WIDTH for each channel.

## Aux FX

| Control | What it does |
|---|---|
| **PROGRAM** | OFF, ROOM, HALL, PLATE, ECHO, PING-PONG, CHORUS or FLANGER |
| **P1**, **P2**, **P3** | Change with the program. The screen names them, for example SIZE, DAMP and PRE. |
| **RETURN** | Level of the effect |
| **SND**, **RTN** (jacks) | Send to your own effect, and bring it back |

## Master

| Control | What it does |
|---|---|
| **LVL** | Overall level |
| **WIDTH** | Stereo width |
| **TILT** | Darker or brighter |
| **GLUE** | Compression on the whole mix |
| **CLIP** | Soft clipping on the whole mix |

The **LEVELS** screen shows every channel and the output, with the peak and a clip light. Click it to reset them.

## Row CV

**LVL**, **PAN**, **TILT**, **DRIVE**, **AIR** and **GLUE** each move that knob on every channel at once.

## In the plugin

Part of **SynTHBloK 2.4.3**, the free NoiZee ToyZ plugin for VCV Rack 2 (GPL-3.0). In Rack: **Library**, search **SynTHBloK**, **Add**. Builds for Windows, Mac and Linux are on the [Releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases) page.

Modules on this page: **MIX-6 Fire Edition**, **MIX-8 Fire Edition**, **MIX-12 Fire Edition**.

## Code

- [`src/SynTHBloKMix12.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/blob/master/src/SynTHBloKMix12.cpp)
- [`src/SynTHBloKMix24.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/blob/master/src/SynTHBloKMix24.cpp)
- [`src/SynTHBloKMix8.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/blob/master/src/SynTHBloKMix8.cpp)

## History

- [Every change to `SynTHBloKMix12.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/commits/master/src/SynTHBloKMix12.cpp)
- [Every change to `SynTHBloKMix24.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/commits/master/src/SynTHBloKMix24.cpp)
- [Every change to `SynTHBloKMix8.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/commits/master/src/SynTHBloKMix8.cpp)
- [All SynTHBloK releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases)
- Earlier history, from when it was its own plugin: [NoiZeeToyZ/SynTHBloK-MixFire](https://github.com/NoiZeeToyZ/SynTHBloK-MixFire/commits) (archived)

[All module pages](README.md) · [SynTHBloK](https://github.com/NoiZeeToyZ/SynTHBloK) · [NoiZee ToyZ](https://github.com/NoiZeeToyZ)
