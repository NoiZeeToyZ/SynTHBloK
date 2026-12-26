# ECHO LOOP

<img src="../../images/Echo.png" height="380" alt="ECHO LOOP in VCV Rack">

A stereo delay with 12 types, and a 60-second stereo looper that keeps time with your song. It used to be called MTX-ECHO, and Rack's module browser still lists it by that name.

## First patch

1. Patch your sound into **IN L** and **IN R**, and the outputs to your mixer.
2. Check that **ON** is lit, then click a delay type.
3. Set the beat with **SUBDIV**, and the number of repeats with **REPEATS**.
4. Turn **ECHO** for the level of the delay.
5. To make a loop, click **1 BAR**, then **REC**. It stops after one bar and plays.

## Delay

| Control | What it does |
|---|---|
| **ON** | Delay on or bypassed |
| **FREEZE** | Holds the repeats |
| **WET ONLY** | Removes the clean sound, for use on a mixer's send |
| **LOOP > ECHO** | Sends the loop through the delay |
| **ECHO > LOOP** | Records the echoes into the loop too |
| **TEMPO** | 40 to 240 BPM. Fully left is FREE, with no beat. |
| **TIME** | Delay time in ms. Turn it to leave the beat. SLAP always uses it, from 20 to 300 ms. |
| **SUBDIV** | Delay time in beats. Turn it to go back to the beat. |
| **REPEATS** | How many repeats |
| **TONE** | Dark to bright |
| **MOD** | Wobble |
| **SPACE** | Reverb on the repeats |
| **ECHO** | Level of the delay. The clean sound stays at full level. |
| **LOOP** | Level of the loop |
| **MASTER** | Output level, up to +6 dB |

**Types:** CLASSIC, 2290, 2290 MOD, ANALOG, TAPE, LO-FI, DYNAMIC (ducks under your playing), REVERSE, PING-PONG, SLAP, CRYSTAL (octave shimmer) and SPACE.

## Presets

**U1** to **U8** are your own. Press **STORE**, then click a slot to save, or click a slot to load it.

Right-click, **Built-in presets**, for 48 more: DRUMS, SYNTH, CINEMATIC, DUB, LO-FI and RHYTHM, with 8 each.

## Looper

| Control | What it does |
|---|---|
| **REC** | Starts a recording, and stops it when pressed again. If there is already a loop, it records a new one in its place. |
| **PLAY** | Plays or stops |
| **ONCE** | Plays one time, then stops |
| **UNDO** | Brings back the loop you last recorded over, and swaps back if pressed again. While recording, it throws the recording away. |
| **CLEAR** | Empties the looper |
| **FREE**, **1 BT** to **8 BAR** | How long to record. FREE records until you press REC or PLAY. |
| **COUNT** | Waits 1 to 4 beats before recording |
| **MON**, **LVL** | MON plays your input and silences the loop. LVL plays the loop. |
| **RUN**, **RESET** | Stop and start the loop, and send it back to its start |

The loop is saved with your patch.

## The pads

Each pad is one eighth of the loop, and the bright pad shows where the loop is.

- **JUMP:** click a pad to play from that point
- **GATE:** click a pad to silence that part. Right-click to accent it.

**CHOP** makes the loop repeat a short piece from where it is playing, from 1/8 of the loop to all of it.

**VIEW** changes the picture: waveform, spectrum or scope. In the waveform view, scroll over the loop to zoom in, up to 32 times.

## Jacks

| Jack | What it does |
|---|---|
| **IN L**, **IN R** | Audio in. A mono cable in L feeds both sides. |
| **CLOCK** | Clock, 1/16 notes. Right-click, **Clock pulse length**, for 1/8 or 1/4. |
| **RUN**, **RESET** | Triggers press those buttons |
| **REC**, **PLAY**, **ONCE**, **UNDO**, **CLEAR** | A trigger presses that looper button |
| **L**, **R** | Audio out |

Right-click, **Trails on bypass**, to choose whether the repeats ring out when you turn the delay off.

## In the plugin

Part of **SynTHBloK 2.4.3**, the free NoiZee ToyZ plugin for VCV Rack 2 (GPL-3.0). In Rack: **Library**, search **SynTHBloK**, **Add**. Builds for Windows, Mac and Linux are on the [Releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases) page.

## Code

- [`src/SynTHBloKEcho.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/blob/master/src/SynTHBloKEcho.cpp)

## History

- [Every change to `SynTHBloKEcho.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/commits/master/src/SynTHBloKEcho.cpp)
- [All SynTHBloK releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases)

[All module pages](README.md) · [SynTHBloK](https://github.com/NoiZeeToyZ/SynTHBloK) · [NoiZee ToyZ](https://github.com/NoiZeeToyZ)
