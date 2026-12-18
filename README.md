# SynTHBloK

[![Fuzz test](https://github.com/NoiZeeToyZ/SynTHBloK/actions/workflows/fuzz.yml/badge.svg)](https://github.com/NoiZeeToyZ/SynTHBloK/actions/workflows/fuzz.yml)

A free VCV Rack 2 plugin by **NoiZee ToyZ** (part of the SynTHBloK series).

![BACKDROP](images/Backdrop.png)
![DREAM LAB](images/DreamLab.png)
![BLANK](images/Blank.png)
![BloKMaster](images/BlokMaster.png)
![Character Delay](images/FX.png)
![CLOKWORX](images/Clokworx.png)
![Dual Filter](images/DualFilter.png)
![MTX-ECHO](images/Echo.png)
![Euclid](images/Euclid.png)
![GLITCH-ECHO](images/GlitchEcho.png)
![GRAIN-FORGE](images/GrainForge.png)
![GRIT](images/Grit.png)
![JAM Probe](images/JamProbe.png)
![Kick](images/Kick.png)
![MTX-LOOP](images/Loop.png)
![MTX-1](images/Jam.png)
![MTX-8](images/Matrix8.png)
![MIX-6 Fire Edition](images/Mix24.png)
![MIX-8 Fire Edition](images/Mix8.png)
![MIX-12 Fire Edition](images/Mix12.png)
![MORPH](images/Morph.png)
![Morph Filter](images/NoizeeFlagshipFilter.png)
![Player Plus](images/Player.png)
![MIDI + Expansion](images/PlayerView.png)
![Poly](images/Poly.png)
![PULSE](images/Pulse.png)
![QUAD](images/Quad.png)
![Resonator](images/Resonator.png)
![Snare/Hat](images/SnareHat.png)
![Stereo Phaser](images/Stereo.png)
![SYMPHONICS](images/Symphonics.png)

| Module | What it does |
|---|---|
| **BACKDROP** | Dresses the whole rack: a background (colour, SynTHBloK looks or your image), a case around the modules from a library of case styles, and the patch title |
| **DREAM LAB** | BACKDROP expander: draws new backgrounds from your own pictures (or at random) with 28 art styles, sacred geometry, fractals, nature, depth and your BACKDROP art |
| **BLANK** | A NoiZee ToyZ blank panel for empty rack space: badge, backlit or circuit look, 1 to 32 HP |
| **BloKMaster** | Mastering strip: trim, tilt EQ, shelves, glue compressor, punch, limiter, stereo tools, air and output gain |
| **Character Delay** | Stereo delay with eight characters (clean, tape, analog, modern, ping-pong, dynamic, space, reverse), clock sync, hold and clear |
| **CLOKWORX** | Clock utility for up to 8 devices: each lane runs an MTX module (found with no cables) or any module by its CLK jack at its own rate (1/4 to x4, dotted, triplets), swing, polymeter length and true rolls (the step repeats 2-4 times, by step, chance or FILL) |
| **Dual Filter** | Two stereo multimode filters (LP / BP / notch / HP sweep, 12 / 24 / 48 dB) with drive, run in series, parallel or stereo, linked cutoffs, a four-shape LFO, an ADSR or envelope follower, a stereo phaser and a three-band EQ |
| **MTX-ECHO** | Stereo delay and looper: 12 delay types (MTX ping-pong, clean digital, chorused, analog, tape, lo-fi, ducking, reverse, ping-pong, slap, octave shimmer, multi-head space echo), tap tempo and clock with 11 subdivisions incl. dual, freeze, kill dry, trails, reverb, 6 presets, 60 s stereo looper with overdub, play once and undo |
| **Euclid** | Four-channel Euclidean rhythm generator: steps, hits and rotate per channel, clock/reset/run inputs, 10 ms trigger outputs for drums and gates |
| **GLITCH-ECHO** | Tempo-locked glitch and echo: hold a pad to stutter (1/16, 1/32, 1/64), reverse, pitch down, tape stop or chop the sound, with crush and filter sweep on top, then an echo with freeze; AUTO glitches by itself at the genre's rate |
| **GRAIN-FORGE** | Beat shuffler, glitch, robot vocoder, clock-locked gate/filter and a warp delay whose repeats loop back through the robot and pulse stages; clock-locked stereo FX chain |
| **GRIT** | 3-band saturator for the mids: STYLE goes from warm tape to hard clip, DRIVE pushes 200 Hz - 2 kHz while the sub stays clean, tape wobble, tone, mix and auto gain; presets from warm tape to gabber |
| **JAM Probe** | MIDI monitor and test transmitter for mapping controllers such as the Maschine JAM: live message log, per-control statistics, test notes/CCs, auto sweep, copy/save map summary |
| **Kick** | Hard techno kick: pitch-swept sine, click, drive, tone, schranz rumble tail with ducking, accent and envelope out |
| **MTX-LOOP** | 8-track loop sampler built on the MTX-ECHO looper: record / replace, play / stop, play once, undo / redo and clear per track, tempo-locked lengths with count-in, clock or tempo knob, mono or stereo (poly) tracks, 8 inputs with gain and monitor, 8 outputs and a stereo mix, scenes, a JAM-style grid and an OLED showing all 8 loops |
| **MTX-1** | Maschine JAM controller: 8x8 pad trigger sequencer with 8 patterns, plus the 8 touch strips as CV outputs with 8 banks; JAM lights follow the module |
| **MTX-8** | Maschine JAM groovebox: 8x8 step sequencer driving 8 built-in synth voices (morphing oscillator, resonant filter, envelopes, drive, pan) in a key and scale, random grooves, internal tempo, touch strips shape each voice, stereo out |
| **MIX-6 Fire Edition** | Six-channel stereo mixer with per-channel tilt, drive, air and glue, mute/solo, meters and an aux FX bus |
| **MIX-8 Fire Edition** | Eight-channel stereo mixer with per-channel tilt, drive, air and glue, mute/solo, meters and an aux FX bus |
| **MIX-12 Fire Edition** | Twelve-channel stereo mixer with per-channel tilt, drive, air and glue, mute/solo, meters and an aux FX bus |
| **MORPH** | One knob for the whole rig: 8 snapshots of every NoiZee knob in the rack, a MORPH knob that blends two of them, timed glides to a snapshot on a section change, and RAND B for a bounded variation; locked and hand-held knobs stay put |
| **Morph Filter** | Stereo drive into a state-variable filter that morphs LP to BP to HP, with audio-rate FM, 1V/oct keytrack, random chaos drift and cutoff spread |
| **Player Plus** | MIDI file player with a watch folder: 16 poly tracks (pitch, gate, velocity), 16th-note clock, reset and end outputs, speed and transpose |
| **MIDI + Expansion** | MIDI display for Player Plus: scrolling piano roll of the loaded MIDI with playhead, track activity and transport readout |
| **Poly** | Polyphonic unison engine for SynTHBloK |
| **PULSE** | Triggerable LFO / VCA voice: one oscillator from 0.01 Hz to audio with wave morph, start phase, pitch sweep, looping ADSR, LP / BP filter, drive and tape flutter; FREE / LOOP / 1-SHOT for sub kicks, flutter bass, pads and slow modulation |
| **QUAD** | Quad-oscillator synth voice with filter, envelope, glide, accent and LFO |
| **Resonator** | Stereo modal resonator with metal, wood, membrane and tube bodies |
| **Snare/Hat** | Techno snare and hi-hat voice: two-oscillator snare body with noise snap, six-oscillator metallic hats with closed/open triggers and choke, drive, tone and accent |
| **Stereo Phaser** | Stereo width, tilt, air, glue, punch and clip, with analyzer |
| **SYMPHONICS** | Four-voice orchestral layer (contrabass, cello, viola, violin) that follows the song's chords with real voice leading and plays them legato, as driving pulses or as stabs; poly pitch, gate and expression CV |

## Install

In VCV Rack 2: **Library**, search **SynTHBloK**, **Add**.

## Build

```
make RACK_DIR=/path/to/Rack-SDK   # or: make dist / make install
```

## Testing

Every module is fuzz-tested on each change and weekly: built with AddressSanitizer + UBSan and given thousands of random actions (knobs, 0-16 channel inputs, NaN / Inf voltages, sample-rate changes, reset / bypass, save + load). See the Fuzz badge above. It uses the public [Fuzzy Wuzzy Bear](https://github.com/NoiZeeToyZ/vcv-fuzz-action) GitHub Action.

## Licence

GPL-3.0-or-later (see `LICENSE.txt`). The SynTHBloK and NoiZee ToyZ names and logos are not covered by the licence.
