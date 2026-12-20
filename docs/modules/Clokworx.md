# CLOKWORX

<img src="../../images/Clokworx.png" height="380" alt="CLOKWORX in VCV Rack">

One clock for up to eight devices. Each one gets its own speed, swing, length and rolls.

## First patch

1. Patch your 1/16 clock into **CLK**, or leave it empty and set the **BPM** knob.
2. Click a lane's name under **DEVICE** and pick a module. The list shows the NoiZee ToyZ modules in your rack that CLOKWORX can drive with no cable.
3. For any other module, patch that lane's **CLK** jack to its clock input.
4. Press **RUN**.

To fill the lanes in one go, right-click and choose **Fill empty lanes with free MTX modules**.

## Each lane

Drag a value up or down, or scroll over it.

| Column | What it does |
|---|---|
| **RATE** | Speed: /4, /3, /2, dotted, 3/4, x1, 4/3, triplets, x2, x3 or x4 |
| **SWING** | 50% is straight, 75% is full swing |
| **LEN** | Restarts the device every 1 to 16 ticks, so lanes can run at different lengths |
| **ROLL ON STEP** | Light a step and it repeats very fast. The pattern waits for it, so nothing is skipped. |
| **HITS** | How many times a roll repeats, 2 to 4 |
| **CHANCE** | How often the rolls happen |
| **FILL** | Whether this lane joins in when you press FILL |

## Top row

| Control | What it does |
|---|---|
| **BPM** | Tempo, when nothing is patched into CLK |
| **RUN**, **RESET** | Start and stop, and send every lane back to step 1 |
| **FILL** | Hold it and every lane with FILL lit rolls |
| **AUTO FILL** | Does that by itself every 1, 2, 4, 8 or 16 bars |
| **LAST** | How long the auto fill lasts, in 1/16 notes |

## Jacks

| Jack | What it does |
|---|---|
| **CLK** (top) | Master clock, 1/16 notes |
| **RST** | Reset |
| **RUN** | A trigger starts or stops |
| **FILL** | A gate rolls the lanes while it is high |
| **SWG** | Adds swing to every lane |
| **ROLL** (top) | Adds to every lane's chance, 0 to 10 V |
| **CLK**, **ROLL** (each lane) | A trigger on every tick, and on each extra roll hit |

## Right-click menu

- **STOP:** silence at the end of a section, for the moment before a drop. Choose which sections (A to H), how long a section is, how long the silence lasts, and which lanes go quiet.
- **Empty every lane:** gives the devices back their own clocks
- **Every lane back to x1, no swing, no rolls:** starts over

## In the plugin

Part of **SynTHBloK 2.4.1**, the free NoiZee ToyZ plugin for VCV Rack 2 (GPL-3.0). In Rack: **Library**, search **SynTHBloK**, **Add**. Builds for Windows, Mac and Linux are on the [Releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases) page.

## Code

- [`src/SynTHBloKClokworx.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/blob/master/src/SynTHBloKClokworx.cpp)

## History

- [Every change to `SynTHBloKClokworx.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/commits/master/src/SynTHBloKClokworx.cpp)
- [All SynTHBloK releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases)

[All module pages](README.md) · [SynTHBloK](https://github.com/NoiZeeToyZ/SynTHBloK) · [NoiZee ToyZ](https://github.com/NoiZeeToyZ)
