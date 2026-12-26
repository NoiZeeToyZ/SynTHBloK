# MTX-1

<img src="../../images/Jam.png" height="380" alt="MTX-1 in VCV Rack">

A step sequencer with eight trigger tracks and eight CV strips, made for the Maschine JAM. It also works with other grids, or only with the mouse. It makes no sound by itself: it plays your other modules.

## First patch

1. Patch the jacks to the right of the pads to your drums' trigger inputs. Row 1 is the top jack.
2. Press **RUN**, then click some pads.
3. Press **RAND** for a new groove. Ctrl+Z takes it back.
4. Patch **CLK O** to your other sequencers to keep them in time.

## Left side

| Control | What it does |
|---|---|
| **1** to **8** | Pick one of eight patterns |
| **RAND** | A new pattern in the current slot |
| Pads | Steps on and off. Ctrl-click one to accent that step. |
| **A** to **H** | Pick one of eight banks for the strips |
| Strips | CV you set by hand, sent to the jacks above them |
| **LOOP** arrows | Make the pattern shorter or longer, 1 to 8 steps |

## Right side

| Control | What it does |
|---|---|
| **TEMPO** | 40 to 240 BPM, when nothing is patched into CLK I |
| **SWING** | Delays every second step |
| **LENGTH** | 1 to 8 steps |
| **CHANCE** | How often a step plays. The first step of track 1 always does. |
| **ACCENT** | Level of the ACC jack on accented steps |
| **DIR** | Steps through the directions: forward, reverse, ping-pong and random |
| **JAM KNOB** | Follows the knob on the JAM, and goes out at the KNOB jack |
| **LINK** (screen) | Click TEMPO, SWING, LENGTH or CHANCE, and the JAM KNOB moves them too |
| **MIDI** | Controller on or off |

## The screen

It shows the tempo, the step, the direction, the strip bank and the clock it follows. Click the **IN** or **OUT** line to choose your controller's MIDI ports. Click or scroll on **DIR** to change the direction.

## Keys

| Key | What it does |
|---|---|
| **RUN**, **RESET** | Start and stop, and back to step 1 |
| **CLEAR** | Empties the current pattern |
| **±5V** | The strip jacks send -5 to +5 V, in place of 0 to 10 V |
| **LEARN** | Finds which page your JAM is on. Press it, then press the JAM's top-left pad. |

## Jacks

| Jack | What it does |
|---|---|
| Right of the pads | A trigger for each track |
| Under the pads | The eight strips as CV |
| **DIR** | CV picks the direction: 0 to 2.5 V forward, then reverse, ping-pong and random |
| **KNOB** | The JAM KNOB, 0 to 10 V |
| **ACC** | The ACCENT level, on accented steps |
| **RUN**, **RST** | Triggers press RUN and RESET |
| **CLK I** | 1/16 clock in |
| **CLK O** | 1/16 clock out |

## Maschine JAM

| On the JAM | What it does |
|---|---|
| Pads, strips, buttons 1 to 8 and A to H | The same as on the panel |
| PLAY, CLEAR, REC | RUN, CLEAR, LEARN |
| SONG | RAND |
| DUPLICATE | Copies the pattern to the next slot and goes there |
| TEMPO | RESET |
| GRID | ±5V |
| Arrow keys | Up and down: length. Left and right: strip bank. |
| Hold MUTE or SOLO, then a pad | Mutes or solos that track |

Right-click to pick another grid under **Controller**, or to change the colours of the JAM's lights.

## In the plugin

Part of **SynTHBloK 2.4.3**, the free NoiZee ToyZ plugin for VCV Rack 2 (GPL-3.0). In Rack: **Library**, search **SynTHBloK**, **Add**. Builds for Windows, Mac and Linux are on the [Releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases) page.

## Code

- [`src/SynTHBloKJam.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/blob/master/src/SynTHBloKJam.cpp)

## History

- [Every change to `SynTHBloKJam.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/commits/master/src/SynTHBloKJam.cpp)
- [All SynTHBloK releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases)
- Earlier history, from when it was its own plugin: [NoiZeeToyZ/SynTHBloK-MTX1](https://github.com/NoiZeeToyZ/SynTHBloK-MTX1/commits) (archived)

[All module pages](README.md) · [SynTHBloK](https://github.com/NoiZeeToyZ/SynTHBloK) · [NoiZee ToyZ](https://github.com/NoiZeeToyZ)
