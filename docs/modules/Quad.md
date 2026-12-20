# QUAD

<img src="../../images/Quad.png" height="380" alt="QUAD in VCV Rack">

A synth voice with up to four oscillators, a filter, an envelope, accent, glide and an LFO.

## First patch

1. Patch notes into **1V/O IN** and their gate into **EG IN**.
2. Patch **L** and **R** (bottom left) to your mixer.
3. Press the button beside **FREQ** to step through 1, 2, 3 or 4 oscillators.
4. Bring down **CUTOFF**, then raise **FILTER ENV** so each note opens the filter.

QUAD stays silent until something is patched into **1V/O IN**, **EG IN**, **FLT IN** or **VCA IN**.

## Oscillator

| Control | What it does |
|---|---|
| **CLOCK** | Tempo of the built-in clock |
| **FREQ**, **FINE** | Tuning |
| **FM CV**, **PWM CV** | How much those jacks move the pitch and the square's width |
| **accent** (switch) | Accent on or off |

## Filter

| Control | What it does |
|---|---|
| **FILTER ENV** | How much the envelope opens the filter |
| **CUT CV** | How much the CUT CV jack moves the cutoff. With no cable there, the LFO does it. |
| **CUTOFF**, **RES** | Filter frequency and resonance |
| Small knob and jack between CUTOFF and RES | Makes the filter follow your notes |
| Small knob and jack beside RES (**ACC CV**) | Accent amount, and its CV |
| **LFO RATE** | LFO speed |
| **range** (switch) | Slow or fast LFO |

## Envelope

| Control | What it does |
|---|---|
| **A**, **D**, **R** | Attack, decay, release |
| Small knob and jack (**SUS CV**) | Sustain level, and its CV |
| **GLIDE** | Slides from note to note |
| **sustain** (switch) | With sustain or without |

## Mixer

| Control | What it does |
|---|---|
| Three wave knobs | Levels of the triangle, saw and square |
| Saw switch | Plain saw, or BLADE, a sharper shape. **BLADE CV** moves it. |
| **MOD** | How much the MOD CV jack changes the waves |
| **SUB** | Level of a sub oscillator |
| **MIX OUT** | Level of the MIX OUT jack |
| **VCA OUT** | Level of the finished voice |
| **lfo** (switch) | LFO on or off |

## LFO advanced

| Control | What it does |
|---|---|
| **RETRIG** | Restarts the LFO on each note |
| **SYNC** | Locks the LFO to the clock. LFO RATE then picks the note length. |
| **FADE** | Fades the LFO in |
| **MORPH** | Changes the LFO's shape |

## Jacks

| Jack | What it does |
|---|---|
| **IN**, **OUT** (top) | Clock in and clock out. A cable in IN takes over from the CLOCK knob. |
| **RESET** | Has no effect in version 2.4.1 |
| **1V/O IN** | Notes, 1 volt per octave |
| **PWM CV IN**, **FM CV IN**, **CUT CV IN**, **MOD CV IN**, **VCA CV IN** | CV for pulse width, pitch, cutoff, wave shape and level |
| **EG IN** | Gate for the envelope |
| **FLT IN**, **VCA IN** | Your own audio through QUAD's filter and level, in place of its oscillators |
| **SINE**, **TRI**, **SAW**, **SQR**, **MIX OUT** | Each wave, and the mix |
| **LFO TRI**, **LFO SQR** | The LFO as triangle and square |
| **EG OUT**, **FLT OUT**, **VCA OUT** | The envelope, the filtered sound and the finished voice in mono |
| **L**, **R** | The finished voice in stereo |

## Right-click menu

**Filter drive** adds dirt. **Unison spread** detunes the oscillators by up to 50 cents and widens the stereo.

## In the plugin

Part of **SynTHBloK 2.4.1**, the free NoiZee ToyZ plugin for VCV Rack 2 (GPL-3.0). In Rack: **Library**, search **SynTHBloK**, **Add**. Builds for Windows, Mac and Linux are on the [Releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases) page.

## Code

- [`src/SynTHBloK.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/blob/master/src/SynTHBloK.cpp)

## History

- [Every change to `SynTHBloK.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/commits/master/src/SynTHBloK.cpp)
- [All SynTHBloK releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases)
- Earlier history, from when it was its own plugin: [NoiZeeToyZ/SynTHBloK-Quad](https://github.com/NoiZeeToyZ/SynTHBloK-Quad/commits) (archived)

[All module pages](README.md) · [SynTHBloK](https://github.com/NoiZeeToyZ/SynTHBloK) · [NoiZee ToyZ](https://github.com/NoiZeeToyZ)
