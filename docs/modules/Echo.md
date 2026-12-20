# MTX-ECHO

<img src="../../images/Echo.png" height="380" alt="MTX-ECHO in VCV Rack">

A stereo delay with 12 types, 48 ready-made presets, and a 60-second stereo looper.

## First patch

1. Patch your sound into **IN L** and **IN R**, and the outputs to your mixer.
2. Check that **ON** is lit, then click a delay type.
3. Set the beat with **SUBDIV**, and the number of repeats with **FEEDBACK**.
4. Turn the knob above the inputs for the level of the delay.

## Delay

| Control | What it does |
|---|---|
| **ON** | Delay on or bypassed |
| **MODE** | Steps through the delay types and the preset banks. Scroll it to go both ways. |
| **FREEZE** | Holds the repeats |
| **KILL DRY** | Removes the clean sound, for use on a mixer's send |
| **TEMPO** | 40 to 240 BPM. Fully left is FREE, and TIME sets the delay. |
| **TIME** | Delay time when TEMPO is FREE and there is no clock. SLAP always uses it, from 20 to 300 ms. |
| **SUBDIV** | Delay time in beats, from 1/2 to 1/16, with dotted, triplet and double ones |
| **FEEDBACK** | How many repeats |
| **TONE** | Dark to bright |
| **MOD** | Wobble |
| **SPACE** | Reverb on the repeats |
| Knob above IN | Level of the delay. The clean sound stays at full level. |
| Knob above OUT | Output level, up to +6 dB |

**Types:** CLASSIC, 2290, 2290 MOD, ANALOG, TAPE, LO-FI, DYNAMIC (ducks under your playing), REVERSE, PING-PONG, SLAP, CRYSTAL (octave shimmer) and SPACE.

## Presets

Press **MODE** to reach the banks: DRUMS, SYNTH, CINEMATIC, DUB, LO-FI and RHYTHM, with 8 presets each. **USER** has 11 slots of your own. Press **STORE**, then click a slot to save.

## Looper

| Control | What it does |
|---|---|
| **REC** | Records. On a loop that is playing, it records over it from the top of the loop until you press REC again. |
| **PLAY** | Plays or stops |
| **ONCE** | Plays one time, then stops |
| **UNDO** | Brings back what you recorded over while the loop was playing, and swaps back if pressed again |
| **CLEAR** | Empties the looper |
| **FREE**, **1 BT** to **4 BAR** | How long to record. FREE records until you press REC or PLAY. |
| **COUNT** | Waits 1 to 4 beats before recording |
| **LOOP BEFORE DELAY** | Sends the loop through the delay |
| **LOOP** (knob) | Loop level |

If you press REC while the loop is stopped, it starts a new loop, and UNDO can't bring the old one back.

The loop isn't saved with your patch.

## Jacks

| Jack | What it does |
|---|---|
| **IN L**, **IN R** | Audio in. A mono cable in L feeds both sides. |
| **CLOCK** | Clock, 1/16 notes. Right-click, **Clock pulse length**, for 1/8 or 1/4. |
| **REC**, **PLAY**, **ONCE**, **UNDO**, **CLEAR** | A trigger presses that looper button |
| **L**, **R** | Audio out |

Right-click, **Trails on bypass**, to choose whether the repeats ring out when you turn the delay off.

## In the plugin

Part of **SynTHBloK 2.4.1**, the free NoiZee ToyZ plugin for VCV Rack 2 (GPL-3.0). In Rack: **Library**, search **SynTHBloK**, **Add**. Builds for Windows, Mac and Linux are on the [Releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases) page.

## Code

- [`src/SynTHBloKEcho.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/blob/master/src/SynTHBloKEcho.cpp)

## History

- [Every change to `SynTHBloKEcho.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/commits/master/src/SynTHBloKEcho.cpp)
- [All SynTHBloK releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases)

[All module pages](README.md) · [SynTHBloK](https://github.com/NoiZeeToyZ/SynTHBloK) · [NoiZee ToyZ](https://github.com/NoiZeeToyZ)
