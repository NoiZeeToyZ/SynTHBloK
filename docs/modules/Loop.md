# MTX-LOOP

<img src="../../images/Loop.png" height="380" alt="MTX-LOOP in VCV Rack">

MTX-LOOP records up to eight loops and keeps them in time with each other. Each track holds up to 20 seconds, in mono or stereo, and the loops are saved with your patch.

## Your first loop

1. Patch a sound into the top **IN** jack. Patch **OUT L** and **R** to your audio module.
2. Click **1** at the top to select track 1.
3. Click **1 BAR** on the screen to set how long to record.
4. Click **REC**. Recording starts on the next beat, stops after one bar, and the loop plays straight away.
5. Click **2**, patch a sound into the second **IN** jack, and do it again.

While you record, the module switches to **MON**, so you hear your input and not the loops. It switches back to **LVL** when the recording is done. To hear your other loops as you record, see [Recording over your other loops](#recording-over-your-other-loops).

## Recording and playing

These five buttons work on the selected track.

| Button | What it does |
|---|---|
| **REC** | Starts a recording, and stops it when pressed again. On a track that already has a loop, it records a new one in its place. Press it again before recording starts to cancel. |
| **PLAY** | Plays or stops the loop, on the beat. While recording, it ends the recording and plays it. |
| **ONCE** | Plays the loop one time, then stops |
| **UNDO** | Brings back the loop you last recorded over, and swaps back if pressed again. While recording, it throws the recording away. |
| **CLEAR** | Empties the track |
| **ALL 8** | The small button under REC, PLAY or CLEAR does the same on all eight tracks |

Click a track number, a track tile or a waveform to select that track.

### Recording length

Each track has its own length.

- **FREE:** records until you press REC or PLAY. With a tempo running, the loop is rounded to whole beats.
- **1 BT, 2 BT, 1 BAR, 2 BAR, 4 BAR, 8 BAR:** stops by itself at that length. A bar is four beats. 8 BAR needs 96 BPM or faster to fit in 20 seconds.
- **COUNT:** waits 1 to 4 beats before recording. Click it to step through, or scroll over it.

### Recording over your other loops

Right-click the panel and turn off **Auto monitor-off after recording**. The module then stays on **LVL**, so you hear the loops and your input together.

## Tempo and clock

| Control | What it does |
|---|---|
| **TEMPO** | 40 to 240 BPM. Turn it fully left for no beat grid: recording starts and stops the moment you press. |
| **CLOCK** | Follows your clock instead of the TEMPO knob. It expects 1/16 notes. For 1/8 or 1/4 notes, right-click and change **Clock pulse length**. |
| **RUN** | Stops and starts every loop. A trigger at the jack does the same. |
| **RESET** | Sends every loop back to its start. With a tempo or clock, they restart together on the beat. |

## Levels

| Control | What it does |
|---|---|
| **MON** | You hear the inputs, and the eight strips set the input gain |
| **LVL** | You hear the loops, and the eight strips set the track levels |
| **GAIN** | Input gain for each track, up to +6 dB |
| **MUTE** | Silences a track while its loop keeps running |
| **MASTER** | Level of the L and R outputs, up to +6 dB |

## The pads

Each row is a track. Each pad is one eighth of its loop, and the bright pad shows where the loop is.

- **JUMP:** click a pad to play from that point. With a tempo, it jumps on the next beat. Click again before then to cancel.
- **GATE:** click a pad to silence that part of the loop. Right-click to make it twice as loud.

**CHOP** makes every loop repeat a short piece from where it is playing, from 1/8 of the loop to FULL. Use the arrows, or click or scroll the display. At FULL, the loops carry on from where they would have been.

## RAND

RAND shuffles the loops as they play and leaves the recordings unchanged. Click **RAND** at the top of the pads to turn it on or off.

Each waveform has a small box beside its track number. Click it to step through the eight effects and off, or right-click it for the full list and the amount (LOW, MED, HIGH).

| Effect | What it does |
|---|---|
| **1/8**, **1/16** | Swaps in another eighth or sixteenth |
| **1/32**, **1/64** | Short roll |
| **STUTTER** | Repeats the sixteenth just played |
| **BEAT**, **BAR** | Swaps in another beat or bar |
| **ORDER** | Plays the eighths in reverse order |

On the screen, the eight small squares beside **RAND** set one effect on all tracks. With RAND on, click the word **RAND** there to deal a random mix.

## Scenes

Each scene, **U1** to **U8**, keeps its own RAND settings. Click one to select it. RAND changes you make after that are kept in that scene.

**STORE**, then a scene, also remembers which tracks are playing. Clicking a scene never starts or stops a track. The stored tracks are used when a song module such as COMPOSER runs the loops.

## The screen

**VIEW** has four squares: waveform, spectrum of the loop, live spectrum, and scope. In the waveform view, scroll over the waveforms to zoom in, up to 32 times.

## Jacks

| Jack | What it does |
|---|---|
| **IN** 1 to 8 | One per track. A cable with 2 channels records in stereo. |
| **OUT** 1 to 8 | Each track by itself, after its level and mute. Stereo tracks send 2 channels. |
| **L**, **R** | All tracks mixed |
| **CLOCK** | 1/16 clock in |
| **RUN**, **RESET** | Triggers press those buttons |
| **REC ALL**, **PLAY ALL** | A trigger records, or plays and stops, all eight tracks |
| **ONCE**, **UNDO**, **CLEAR** | A trigger presses that button for the selected track |

With a polyphonic cable in REC ALL, PLAY ALL, ONCE, UNDO or CLEAR, channel 1 controls track 1, channel 2 controls track 2, and so on.

## Using a controller

MTX-LOOP works with a Maschine JAM, and other grids can be picked under right-click, **Controller**. Click the **IN** and **OUT** lines on the small screen at the top right to choose your MIDI ports. The **MIDI** button turns the controller on or off.

| Maschine JAM | What it does |
|---|---|
| Pads | The same as the pads on the panel |
| Top row of buttons | Select a track |
| Touch strips | The eight strips |
| PLAY, REC, CLEAR | PLAY, REC, CLEAR |
| DUPLICATE, SONG | ONCE, UNDO |
| GRID | RAND on or off |
| TEMPO | Count-in |
| Arrows | Up and down: track level or input gain. Left and right: recording length. |
| Hold MUTE or SOLO, then a pad | Mute that track, or play and stop it |

## Right-click menu

- **Light panel:** switches to the light faceplate
- **Controller:** choose your grid controller
- **Clock pulse length:** 1/16, 1/8 or 1/4
- **JAM matrix page:** must match the page set on the JAM
- **Input monitor:** choose which inputs you hear
- **Auto monitor-off after recording:** switches to MON when you record, and back to LVL after

## In the plugin

Part of **SynTHBloK 2.4.3**, the free NoiZee ToyZ plugin for VCV Rack 2 (GPL-3.0). In Rack: **Library**, search **SynTHBloK**, **Add**. Builds for Windows, Mac and Linux are on the [Releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases) page.

## Code

- [`src/SynTHBloKLoop.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/blob/master/src/SynTHBloKLoop.cpp)

## History

- [Every change to `SynTHBloKLoop.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/commits/master/src/SynTHBloKLoop.cpp)
- [All SynTHBloK releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases)

[All module pages](README.md) · [SynTHBloK](https://github.com/NoiZeeToyZ/SynTHBloK) · [NoiZee ToyZ](https://github.com/NoiZeeToyZ)
