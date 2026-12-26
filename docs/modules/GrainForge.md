# GRAIN-FORGE

<img src="../../images/GrainForge.png" height="380" alt="GRAIN-FORGE in VCV Rack">

Five effects in a row, all locked to your clock. The sound goes through SHUFFLE, GLITCH, ROBOT, PULSE and WARP DELAY, in that order.

## First patch

1. Patch a drum loop or synth into **IN L** and **IN R**, and the outputs to your mixer.
2. Patch a 1/16 clock into **CLOCK**. With no clock, it runs at 120 BPM.
3. Pick a **PRESET** on the screen: click its arrows, or scroll.
4. Set **DRY / WET**. Click a stage's name to turn it on or off.

## The stages

**SHUFFLE** moves slices of the beat around.

| Knob | What it does |
|---|---|
| **PATTERN** | SWAP, BACKWARD, DOUBLE, HALF, LOOP, THIRDS, SCATTER or RANDOM |
| **AMOUNT** | How often a step is moved |
| **REVERSE**, **OCTAVE** | How many slices play backwards, or an octave up or down |
| **LENGTH** | How much of the beat it works on |
| **MIX** | Clean to shuffled |

**GLITCH** breaks it up.

| Knob | What it does |
|---|---|
| **CHANCE** | How often a glitch happens |
| **ROLL** | Size of the repeats |
| **REVERSE**, **STOP** | How many glitches reverse or stop like tape |
| **CRUSH** | Lowers the bits and sample rate |
| **MIX** | Clean to glitched |

**ROBOT** makes it sing a chord.

| Knob | What it does |
|---|---|
| **ROOT**, **CHORD** | The note and the kind of chord |
| **VOWEL** | A, E, I, O, U |
| **RING** | Metallic ring modulation |
| **RES** | How sharp the vowel is |
| **MIX** | Clean to robot |

**PULSE** gates and filters it in time.

| Control | What it does |
|---|---|
| **CUTOFF**, **RES** | Filter frequency and resonance |
| **DEPTH** | How deep each hit cuts |
| **PATTERN** | 16THS, 8THS, OFFBEAT, TRANCE, DOTTED, SYNCO, BUILD or RANDOM |
| **DECAY** | Length of each hit |
| **MIX** | Clean to pulsed |
| **LP**, **BP**, **HP** | Filter type |

**WARP DELAY** echoes it.

| Control | What it does |
|---|---|
| **TIME** | From 1/64 to 2 bars |
| **FDBK** | How many repeats |
| **WARP** | Changes the pitch of each repeat, up to an octave |
| **ROUTE** | Sends the repeats back through ROBOT and PULSE |
| **TONE** | Dark to bright |
| **ECHO** | Echo level |
| **THROW STEPS** | Only the lit steps go into the delay |

## RND and FREEZE

Light **RND** on a stage and it picks new settings by itself that fit the music. **CYCLE** on the screen sets how often, and **GLIDE** how quickly the knobs move. **FREEZE** keeps what you have. The RND by THROW STEPS rolls a new step pattern.

## The filter at the bottom

| Control | What it does |
|---|---|
| **FILTER**, **RES** | Filter frequency and resonance for the whole chain |
| **ENV** | How far the envelope moves it, up or down |
| **STG** | Slope: 12, 24 or 36 dB |
| **TYPE** | Low-pass, band-pass or high-pass |
| **A**, **D**, **S**, **R** | The filter's envelope |
| **V** | How much the envelope also shapes the volume |
| **BYP** | Takes the envelope off the filter |
| **TRIG** (screen) | What plays the envelope: BEAT, STEP, PULSE, GLITCH, SEQ or GATE |
| Bars | The SEQ pattern. Click or paint the bars. Right-click for its length, a random pattern or clear. |

**INPUT**, **DRY / WET** and **OUTPUT** set the levels.

## Jacks

| Jack | What it does |
|---|---|
| **CLOCK** | 1/16 notes |
| **RESET** | Back to step 1 |
| **OPEN** | While high, PULSE lets everything through |
| **GLITCH** | A trigger makes a glitch now |
| **GATE** | Plays the filter's envelope when TRIG is GATE |
| **IN L**, **IN R** | Audio in. A mono cable in L feeds both sides. |
| **L**, **R** | Audio out |

## In the plugin

Part of **SynTHBloK 2.4.3**, the free NoiZee ToyZ plugin for VCV Rack 2 (GPL-3.0). In Rack: **Library**, search **SynTHBloK**, **Add**. Builds for Windows, Mac and Linux are on the [Releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases) page.

## Code

- [`src/SynTHBloKGrainForge.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/blob/master/src/SynTHBloKGrainForge.cpp)

## History

- [Every change to `SynTHBloKGrainForge.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/commits/master/src/SynTHBloKGrainForge.cpp)
- [All SynTHBloK releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases)
- Earlier history, from when it was its own plugin: [NoiZeeToyZ/SynTHBloK-GrainForge](https://github.com/NoiZeeToyZ/SynTHBloK-GrainForge/commits) (archived)

[All module pages](README.md) · [SynTHBloK](https://github.com/NoiZeeToyZ/SynTHBloK) · [NoiZee ToyZ](https://github.com/NoiZeeToyZ)
