# EUCLID

<img src="../../images/Euclid.png" height="380" alt="EUCLID in VCV Rack">

Four rhythm channels from one clock. Each one spreads a number of hits as evenly as it can over a number of steps.

## First patch

1. Patch a 1/16 clock into **CLOCK**.
2. Patch **CH 1** to a kick's trigger input.
3. Set CH 1 to **STEPS** 16 and **HITS** 4 for four to the floor.
4. Patch **CH 2** to a hat, and try **HITS** 5 or 7.

Give the channels different **STEPS** and they drift against each other, for longer patterns that take time to repeat.

## Knobs, one set per channel

| Knob | What it does |
|---|---|
| **STEPS** | Length of the pattern, 1 to 32 |
| **HITS** | How many of those steps play. It can't go past STEPS. |
| **ROTATE** | Moves the pattern along, so it starts in a different place |

## Jacks

| Jack | What it does |
|---|---|
| **CLOCK** | Every pulse moves all four channels on by one step |
| **RESET** | All four start again from step 1 on the next clock |
| **RUN** | A gate: the channels play while it is high. With no cable, they always play. |
| **CH 1** to **CH 4** | A 10 V trigger, 10 ms long, on every hit |

## In the plugin

Part of **SynTHBloK 2.4.1**, the free NoiZee ToyZ plugin for VCV Rack 2 (GPL-3.0). In Rack: **Library**, search **SynTHBloK**, **Add**. Builds for Windows, Mac and Linux are on the [Releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases) page.

## Code

- [`src/SynTHBloKEuclid.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/blob/master/src/SynTHBloKEuclid.cpp)

## History

- [Every change to `SynTHBloKEuclid.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/commits/master/src/SynTHBloKEuclid.cpp)
- [All SynTHBloK releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases)
- Earlier history, from when it was its own plugin: [NoiZeeToyZ/SynTHBloK-Euclid](https://github.com/NoiZeeToyZ/SynTHBloK-Euclid/commits) (archived)

[All module pages](README.md) · [SynTHBloK](https://github.com/NoiZeeToyZ/SynTHBloK) · [NoiZee ToyZ](https://github.com/NoiZeeToyZ)
