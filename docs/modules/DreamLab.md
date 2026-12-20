# DREAM LAB

<img src="../../images/DreamLab.png" height="380" alt="DREAM LAB in VCV Rack">

Draws new backgrounds for your rack, in the colours of your own picture or colours it makes up. It works together with [BACKDROP](https://github.com/NoiZeeToyZ/SynTHBloK/blob/master/docs/modules/Backdrop.md).

## First use

1. Press **DREAM** on BACKDROP. DREAM LAB opens right beside it.
2. Drop a picture on **DROP IMAGE HERE**, or click it to choose one. DREAM LAB uses only its colours. You can skip this step.
3. Press **DREAM**. A new picture appears in the big view. Press it again for another.
4. When you like one, press **DROP IT**. It is drawn at full size, put on your rack, and saved with your BACKDROP images.

## Controls

| Control | What it does |
|---|---|
| Colour squares | Click to shuffle the colours |
| **BRIGHT** | Darker or brighter |
| **BUSY** | Calm or full of detail |
| **SYMMETRY** | Loose or mirrored |
| **DEPTH** | Flat or deep |
| **DIMENSION** | How often it draws shapes from higher dimensions |

Drag a bar to set it.

## Jacks

Each jack except the first two has a **TRIM** knob for how much it does, and in which direction.

| Jack | What it does |
|---|---|
| **DREAM** | A trigger draws a new dream and fades it onto your rack |
| **DROP IT** | A trigger presses DROP IT |
| **BRIGHT**, **BUSY**, **SYMMETRY**, **DEPTH**, **DIMENSION** | Move those bars for the next dream, 0 to 10 V |
| **PULSE** | Flashes the background. Try your kick's envelope. |
| **TINT** | Changes its colour |
| **ZOOM** | Zooms in, up to twice the size |
| **DIM** | Makes it darker |
| **DRIFT X**, **DRIFT Y** | Slide it sideways, or up and down |

To go back to BACKDROP's own background, right-click and choose **Clear the dream on the rack**.

## In the plugin

Part of **SynTHBloK 2.4.1**, the free NoiZee ToyZ plugin for VCV Rack 2 (GPL-3.0). In Rack: **Library**, search **SynTHBloK**, **Add**. Builds for Windows, Mac and Linux are on the [Releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases) page.

## Code

- [`src/SynTHBloKBackdrop.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/blob/master/src/SynTHBloKBackdrop.cpp)

## History

- [Every change to `SynTHBloKBackdrop.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/commits/master/src/SynTHBloKBackdrop.cpp)
- [All SynTHBloK releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases)

[All module pages](README.md) · [SynTHBloK](https://github.com/NoiZeeToyZ/SynTHBloK) · [NoiZee ToyZ](https://github.com/NoiZeeToyZ)
