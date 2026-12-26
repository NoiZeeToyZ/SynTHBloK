# MTX-8

<img src="../../images/Matrix8.png" height="380" alt="MTX-8 in VCV Rack">

A groovebox with eight synth voices and a step sequencer. You can play it from a Maschine JAM or another grid, or only with the mouse.

## First patch

1. Patch **L** and **R** to your mixer.
2. Press **RUN**, then click some pads. Each row is a voice, and each column is a step.
3. Press **RAND** for new patterns and sounds in key. Press it again until you like it.

## Left side

| Control | What it does |
|---|---|
| **1** to **8** | Pick one of eight patterns |
| **RAND** | Makes new patterns in all 8 slots and new sounds. It replaces what is there. |
| Pads | Steps on and off |
| **A** to **H** | Choose what the eight strips change |
| Strips | One per voice |
| **LOOP** arrows | Make the pattern shorter or longer, 1 to 8 steps. You can also click the bar. |

| Bank | The strips set |
|---|---|
| **A** | Pitch |
| **B** | Cutoff |
| **C** | Resonance |
| **D** | Decay |
| **E** | Wave |
| **F** | Level |
| **G** | Pan |
| **H** | Drive |

## The screen

It shows the tempo, the step, the key and scale, and what the strips change. Click or scroll on the key or scale to change it. Click the **IN** or **OUT** line to choose your controller's MIDI ports.

With nothing patched into **CLK**, right-click to set the tempo.

## Knobs

| Knob | What it does |
|---|---|
| **CUTOFF**, **RES** | A second filter for all the voices |
| **ENV** | How far the envelope moves it |
| **MODE** | Low-pass, band-pass, high-pass |
| **ATK**, **DEC**, **SUS**, **REL** | The envelope |
| **DELAY** | Ping-pong delay, dotted 1/8 |
| **SPACE** | Reverb |
| **MASTER** | Volume |

## Keys

| Key | What it does |
|---|---|
| **RUN**, **RESET** | Start and stop, and back to step 1 |
| **CLEAR** | Empties the current pattern |
| **KEY**, **SCALE** | Step through the keys and scales. The voices stay in them. |
| **±5V** | The strip jacks send -5 to +5 V, in place of 0 to 10 V |
| **LEARN** | Finds which page your JAM is on. Press it, then press the JAM's top-left pad. |

## Jacks

| Jack | What it does |
|---|---|
| Right of the pads | A trigger for each voice |
| Under the pads | The eight strips as CV |
| **RUN** | A trigger starts or stops |
| **RST** | Back to step 1 |
| **CLK** | 1/16 clock. With no cable, it uses its own tempo. |
| **KNOB** | The MASTER knob as CV |
| **L**, **R** | Audio out |

## Maschine JAM

| On the JAM | What it does |
|---|---|
| Pads, strips, buttons 1 to 8 and A to H | The same as on the panel |
| Knob | Volume, delay or reverb, depending on the knob's page |
| PLAY, CLEAR, REC | RUN, CLEAR, LEARN |
| SONG | RAND |
| DUPLICATE | Copies the pattern to the next slot and goes there |
| TEMPO | RESET |
| GRID | ±5V |
| Arrow keys | Up and down: length. Left and right: strip bank. |
| Hold MUTE or SOLO, then a pad | Mutes or solos that voice |

Right-click, **Controller**, to pick another grid.

## In the plugin

Part of **SynTHBloK 2.4.3**, the free NoiZee ToyZ plugin for VCV Rack 2 (GPL-3.0). In Rack: **Library**, search **SynTHBloK**, **Add**. Builds for Windows, Mac and Linux are on the [Releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases) page.

## Code

- [`src/SynTHBloKMatrix8.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/blob/master/src/SynTHBloKMatrix8.cpp)

## History

- [Every change to `SynTHBloKMatrix8.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/commits/master/src/SynTHBloKMatrix8.cpp)
- [All SynTHBloK releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases)
- Earlier history, from when it was its own plugin: [NoiZeeToyZ/SynTHBloK-MTX8](https://github.com/NoiZeeToyZ/SynTHBloK-MTX8/commits) (archived)

[All module pages](README.md) · [SynTHBloK](https://github.com/NoiZeeToyZ/SynTHBloK) · [NoiZee ToyZ](https://github.com/NoiZeeToyZ)
