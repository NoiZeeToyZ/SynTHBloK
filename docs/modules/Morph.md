# MORPH

<img src="../../images/Morph.png" height="380" alt="MORPH in VCV Rack">

One knob that moves every NoiZee knob in your rack. Save up to 8 snapshots of your rack, then blend or glide between them.

## First patch

1. Set your rack how you like it and press **SAVE START**.
2. Change the sound and press **SAVE END**.
3. Turn **MORPH**. The whole rack moves between the two.

It moves the knobs of NoiZee ToyZ modules only, and never touches cables, buttons, tempo or master levels. A knob you are holding stays yours.

## Controls

| Control | What it does |
|---|---|
| **SNAPSHOTS 1 to 8** | Click to glide there. Shift-click to save the rack there. Right-click for more. |
| **MORPH** | Blends from START to END |
| **SAVE START**, **SAVE END** | Save the rack as the start or end sound |
| **MUTATE** | Makes END a small random variation of START |
| **GLIDE** (knob) | How long a glide takes, from instant to 16 bars |
| **GLIDE** (button) | Glides to END |
| **NEXT** | Glides to the next saved snapshot |
| **BACK** | Glides back to snapshot 1 |

Right-click a snapshot to glide there, save it, make it START or END, or clear it.

## Jacks

| Jack | What it does |
|---|---|
| **CLOCK** | 1/16 notes. Glides are timed on it and only move while it runs. |
| **RESET** | Restarts a glide |
| **MORPH CV** | Adds to the MORPH knob, 0 to 10 V |
| **GLIDE**, **NEXT**, **BACK** | A trigger presses that button |
| **END** | A pulse when a glide finishes. Patch it into NEXT to keep moving through your snapshots. |

## Right-click menu

- **Tempo:** used when nothing is patched into CLOCK
- **CV picks the snapshot:** 0 to 7 V at MORPH CV chooses snapshot 1 to 8
- **Leave a module alone (LOCK):** MORPH won't touch that module
- **Clear a snapshot**

## In the plugin

Part of **SynTHBloK 2.4.1**, the free NoiZee ToyZ plugin for VCV Rack 2 (GPL-3.0). In Rack: **Library**, search **SynTHBloK**, **Add**. Builds for Windows, Mac and Linux are on the [Releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases) page.

## Code

- [`src/SynTHBloKMorph.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/blob/master/src/SynTHBloKMorph.cpp)

## History

- [Every change to `SynTHBloKMorph.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/commits/master/src/SynTHBloKMorph.cpp)
- [All SynTHBloK releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases)

[All module pages](README.md) · [SynTHBloK](https://github.com/NoiZeeToyZ/SynTHBloK) · [NoiZee ToyZ](https://github.com/NoiZeeToyZ)
