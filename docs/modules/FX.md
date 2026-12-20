# CHARACTER DELAY

<img src="../../images/FX.png" height="380" alt="CHARACTER DELAY in VCV Rack">

A stereo delay with eight characters, from clean to tape to reverse. On the panel it is named DELAY.

## First patch

1. Patch your sound into **IN L**, or both inputs for stereo.
2. Patch **L** and **R** out to your mixer.
3. Click a character on the screen, then set **TIME**, **FBK** and **MIX**.
4. To lock it to your song, patch a clock into **CLK**.

## Characters

| Name | Sound |
|---|---|
| **CLEAN** | Plain repeats |
| **TAPE** | Warm, with wow and flutter |
| **ANALOG** | Darker, like an old bucket-brigade delay |
| **MODERN** | Very clean, softened hits, a little wider |
| **PING** | Bounces from side to side |
| **DYNAMIC** | Repeats that react to how loud you play |
| **SPACE** | Smeared and wide, close to a reverb |
| **REVERSE** | Plays each chunk backwards |

## Controls

| Control | What it does |
|---|---|
| **TIME** | Delay time, when there is no clock |
| **FBK** | How many repeats |
| **MIX** | Clean to delayed |
| **TONE** | Dark to bright repeats |
| **DEPTH**, **RATE** | Amount and speed of the wobble |
| **DUCK** | Pushes the repeats down while you play |
| **WIDTH** | Stereo width of the repeats |
| **HOLD** | Loops what is in the delay and lets nothing new in |
| **CLEAR** | Empties the delay |
| **DIV** (on the screen) | With a clock, the delay is the whole beat pulse, 3/4 of it or 2/3 of it. Click or scroll to change it. |

## Jacks

The jack below each knob is its CV input.

| Jack | What it does |
|---|---|
| **CLK** | Clock |
| **IN L**, **IN R** | Audio in. A mono cable in L feeds both sides. |
| **L**, **R** | Audio out |
| **SIDE** | Only the difference between left and right |

## In the plugin

Part of **SynTHBloK 2.4.1**, the free NoiZee ToyZ plugin for VCV Rack 2 (GPL-3.0). In Rack: **Library**, search **SynTHBloK**, **Add**. Builds for Windows, Mac and Linux are on the [Releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases) page.

## Code

- [`src/SynTHBloKFXModule.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/blob/master/src/SynTHBloKFXModule.cpp)

## History

- [Every change to `SynTHBloKFXModule.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/commits/master/src/SynTHBloKFXModule.cpp)
- [All SynTHBloK releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases)
- Earlier history, from when it was its own plugin: [NoiZeeToyZ/SynTHBloK-CharacterDelay](https://github.com/NoiZeeToyZ/SynTHBloK-CharacterDelay/commits) (archived)

[All module pages](README.md) · [SynTHBloK](https://github.com/NoiZeeToyZ/SynTHBloK) · [NoiZee ToyZ](https://github.com/NoiZeeToyZ)
