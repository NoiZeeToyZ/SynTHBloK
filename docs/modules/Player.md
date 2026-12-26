# PLAYER PLUS

<img src="../../images/Player.png" height="380" alt="PLAYER PLUS in VCV Rack"> <img src="../../images/PlayerView.png" height="380" alt="MIDI + Expansion in VCV Rack">

**PLAYER PLUS** plays MIDI files on 16 track outputs. **MIDI +** is its display: a piano roll that also sets loops.

## First patch

1. Drop a MIDI file on the module, or click **LOAD**.
2. Patch track 1's **PITCH** and **GATE** to a synth, and do the same for the other tracks.
3. Press **RUN**.
4. For the piano roll, add **MIDI +** and place it right against Player Plus, on its right side.

## Loading files

| Control | What it does |
|---|---|
| **LOAD**, **OPEN MIDI** | Choose a file |
| A track row on the screen | Click to load a file starting at that track output, so several files can play together. Right-click to remove it. |
| **WATCH** | Watches a folder and loads each new MIDI file that appears there. Press again to stop. |
| **CLEAR** | Unloads everything |

Drop several files at once and they go on the next free tracks.

## Running a script

PLAYER PLUS can run a Python script that writes MIDI, and load the result by itself.

1. Copy the script.
2. Click **PASTE SCRIPT**. The screen switches to its **SCRIPT** tab.
3. Click **RUN SCRIPT**. The new tracks are loaded, and the screen says how many tracks and notes it made.

The script runs inside the module, with no access to your files or the internet. One that takes too long is stopped. Your script is saved with the patch. Click **MIDI** or **SCRIPT** at the top of the screen to switch tabs, and scroll to read the script.

Right-click, **Script: each instrument on its own row**, to choose whether each instrument gets its own track output.

## Transport

| Control | What it does |
|---|---|
| **RUN** | Start and stop |
| **RESET** | Back to the beginning |
| **LOOP** | Repeats at the end |
| **BPM** | Tempo. It starts at the file's own tempo. |
| **TRANS** | Moves every track up or down, up to 24 semitones |

## Jacks

| Jack | What it does |
|---|---|
| **RUN** (in) | A trigger starts or stops |
| **RST** | A trigger goes back to the beginning |
| **CLK** (in) | Follows your clock instead of the BPM knob |
| **CLK** (out) | Clock for your other modules |
| **RESET** (out) | A pulse when the song restarts |
| **END** | A pulse at the end of the song |
| **PITCH**, **GATE**, **VEL** | For each of the 16 tracks: note, gate, and velocity from 0 to 10 V |

Right-click to set the pulses per beat for the clock in and out. Both start at 1/16 notes. **Auto-play new files** starts a new file as soon as WATCH loads it.

## MIDI + Expansion

| Part | What it does |
|---|---|
| Piano roll | The notes, with a playhead. Scroll to zoom, or click to step through the zoom sizes. |
| **LOOP** bar | Drag over the song to loop that part. Right-click it to play the whole song again. |
| **1 BEAT** to **32 BARS** | Loops that length from where the song is playing. Click it again to stop the loop. |
| **-**, **+** | Make the loop a beat shorter or longer |
| **FULL** | Plays the whole song |
| **01** to **16** | Click to mute a track, shift-click to solo it, right-click to hide it from the roll |

## In the plugin

Part of **SynTHBloK 2.4.3**, the free NoiZee ToyZ plugin for VCV Rack 2 (GPL-3.0). In Rack: **Library**, search **SynTHBloK**, **Add**. Builds for Windows, Mac and Linux are on the [Releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases) page.

Modules on this page: **Player Plus**, **MIDI + Expansion**.

## Code

- [`src/SynTHBloKPlayer.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/blob/master/src/SynTHBloKPlayer.cpp)
- [`src/SynTHBloKPlayerView.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/blob/master/src/SynTHBloKPlayerView.cpp)

## History

- [Every change to `SynTHBloKPlayer.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/commits/master/src/SynTHBloKPlayer.cpp)
- [Every change to `SynTHBloKPlayerView.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/commits/master/src/SynTHBloKPlayerView.cpp)
- [All SynTHBloK releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases)
- Earlier history, from when it was its own plugin: [NoiZeeToyZ/SynTHBloK-PlayerPlus](https://github.com/NoiZeeToyZ/SynTHBloK-PlayerPlus/commits) (archived)

[All module pages](README.md) · [SynTHBloK](https://github.com/NoiZeeToyZ/SynTHBloK) · [NoiZee ToyZ](https://github.com/NoiZeeToyZ)
