# KICK

<img src="../../images/Kick.png" height="380" alt="KICK in VCV Rack">

A hard techno kick: a pitch-swept sine with a click, drive and tone, plus a separate rumble tail that the kick can push down.

## First patch

1. Patch a trigger into **TRIG**. EUCLID's **CH 1** works well.
2. Patch **KICK** to your mixer.
3. Set the note with **TUNE**, then shape it with **SWEEP** and **DECAY**.
4. Turn up **RUMBLE** for the techno tail, and **DUCK** so the tail stays out of the kick's way.

No trigger yet? Right-click and choose **Trigger kick (audition)**.

## Knobs

| Knob | What it does |
|---|---|
| **TUNE** | The note the kick lands on, 30 to 120 Hz |
| **SWEEP** | How far above that note it starts, up to 5 octaves |
| **P DEC** | How fast it falls to the note, 4 to 250 ms |
| **DECAY** | Length of the body, 60 ms to 1.2 s |
| **PUNCH** | Level of the click at the start |
| **TONE** | Low-pass filter, 300 Hz to 20 kHz |
| **DRIVE** | Distortion, up to 30 dB |
| **RUMBLE** | Level of the rumble tail |
| **R DEC** | Length of the rumble, 150 ms to 1.5 s |
| **LEVEL** | Output level |
| **ACCENT** | How much the ACC input changes each hit. It needs a cable in ACC. |
| **DUCK** | How far the kick pushes the rumble down |

## Jacks

| Jack | What it does |
|---|---|
| **TRIG** | Plays the kick |
| **ACC** | Accent, 0 to 10 V |
| **V/OCT** | Moves TUNE by 1 volt per octave |
| **KICK** | Kick and rumble together |
| **RUMBLE** | The rumble by itself |
| **ENV** | The kick's envelope, 0 to 10 V. Use it to duck a bass or pad. |

## In the plugin

Part of **SynTHBloK 2.4.1**, the free NoiZee ToyZ plugin for VCV Rack 2 (GPL-3.0). In Rack: **Library**, search **SynTHBloK**, **Add**. Builds for Windows, Mac and Linux are on the [Releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases) page.

## Code

- [`src/SynTHBloKKick.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/blob/master/src/SynTHBloKKick.cpp)

## History

- [Every change to `SynTHBloKKick.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/commits/master/src/SynTHBloKKick.cpp)
- [All SynTHBloK releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases)
- Earlier history, from when it was its own plugin: [NoiZeeToyZ/SynTHBloK-Kick](https://github.com/NoiZeeToyZ/SynTHBloK-Kick/commits) (archived)

[All module pages](README.md) · [SynTHBloK](https://github.com/NoiZeeToyZ/SynTHBloK) · [NoiZee ToyZ](https://github.com/NoiZeeToyZ)
