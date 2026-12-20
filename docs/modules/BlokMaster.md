# BLOKMASTER

<img src="../../images/BlokMaster.png" height="380" alt="BLOKMASTER in VCV Rack">

A full mastering strip for the end of your patch: tone, compression, multiband, saturation, stereo and a limiter.

## First patch

1. Patch your mixer into **IN L** and **IN R**, and **L** and **R** out to your audio module.
2. Turn **LIM** down until the limiter starts to work. The **LIM** meter shows how much.
3. Watch **INTEG** for the loudness of the whole track. Click the numbers to start the measurement again.
4. Press **BYPASS** to compare with the sound before it.

## Tone

| Knob | What it does |
|---|---|
| **TRIM** | Input level |
| **LO CUT** | Removes the lows. Fully left is off. |
| **LOW**, **MID**, **HIGH** | 120 Hz, 1 kHz and 6 kHz, 12 dB up or down |
| **MID CUT** | Scoops out the mids |
| **HIGH CUT** | Removes the highs. Fully right is off. |

## Glue compressor

| Knob | What it does |
|---|---|
| **THRESH** | How loud the sound must be before it works |
| **RATIO** | How hard it works |
| **ATK**, **REL** | How fast it grabs and lets go |
| **KNEE** | How gently it starts |
| **SC HP** | Stops the bass from setting it off |
| **MIX** | Blends the compressed sound with the clean one |

## Color, dynamics and mid-side

| Knob | What it does |
|---|---|
| **DRIVE**, **SAT MIX** | Saturation, and how much of it |
| **PUNCH** | Brings out the hits |
| **MULTI** | Evens out the lows, mids and highs separately |
| **MID**, **SIDE** | Level of the centre and of the sides |
| **AIR** | Sparkle at the top |

## Stereo, limiter and out

| Knob | What it does |
|---|---|
| **WIDTH** | Stereo width |
| **MONO** | Makes everything below this frequency mono. Fully left is off. |
| **LIM** | Pushes the sound into the limiter |
| **CEIL** | The loudest it may get |
| **LIM REL** | How fast the limiter lets go |
| **OUTPUT** | Output level, after the limiter |
| **TILT** | Darker or brighter overall |

## Buttons

| Button | What it does |
|---|---|
| **BYPASS** | Hear the sound before BloKMaster |
| **AUTO** | The compressor makes up the level it takes away |
| **MONO** | Check your mix in mono |
| **SIDE** | Hear only the stereo difference |

## Displays

- **ANALYZER:** the spectrum, and loudness: now (MOM), the last few seconds (SHORT), the whole track (INTEG) and the peak
- **TONE:** your EQ curve and the three bands of the multiband
- **METERS:** stereo picture, left-right match (CORR), input and output, and how much each stage turns down
- **DYNAMICS:** the last 4 seconds. Choose the limiter, compressor, multiband or loudness.
- **MULTIBAND:** LOW, MID LO, MID HI and HIGH set where the bands start and end. Right-click for the multiband's speed and range.

## Jacks

| Jack | What it does |
|---|---|
| **THR**, **DRIVE**, **WIDTH** | CV for the compressor's threshold, the drive and the width |
| **IN L**, **IN R** | Audio in. A mono cable in L feeds both sides. |
| **SC** | Another sound sets off the compressor, for example your kick |
| **L**, **R** | Audio out |

## In the plugin

Part of **SynTHBloK 2.4.1**, the free NoiZee ToyZ plugin for VCV Rack 2 (GPL-3.0). In Rack: **Library**, search **SynTHBloK**, **Add**. Builds for Windows, Mac and Linux are on the [Releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases) page.

## Code

- [`src/BloKMaster.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/blob/master/src/BloKMaster.cpp)

## History

- [Every change to `BloKMaster.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/commits/master/src/BloKMaster.cpp)
- [All SynTHBloK releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases)
- Earlier history, from when it was its own plugin: [NoiZeeToyZ/SynTHBloK-BlokMaster](https://github.com/NoiZeeToyZ/SynTHBloK-BlokMaster/commits) (archived)

[All module pages](README.md) · [SynTHBloK](https://github.com/NoiZeeToyZ/SynTHBloK) · [NoiZee ToyZ](https://github.com/NoiZeeToyZ)
