# JAM PROBE

<img src="../../images/JamProbe.png" height="380" alt="JAM PROBE in VCV Rack">

Shows every MIDI message your controller sends, and sends test messages back to find out which lights they turn on. It can also teach the JAM modules a new grid controller.

## First use

1. Click the box under **MIDI IN** and choose your controller.
2. Press its pads and turn its knobs. Each message appears in the **MESSAGE LOG**, with its channel, number and value.
3. Choose the same controller under **MIDI OUT** to send messages to its lights.

In the log, RX is a message coming in and TX is one you sent.

## Auto probe

This sends every number in turn, so you can watch which lights come on.

| Control | What it does |
|---|---|
| **AUTO** | Starts and stops it |
| **SPEED** | Time between messages |
| **+ CC** | Sends control changes after the notes |
| Button labelled **LOOP** | Press it when something lights up. The log notes the number that was just sent. |

## Test messages

| Control | What it does |
|---|---|
| **NUM** | Note or CC number |
| **VAL** | Velocity or value. On many controllers, this picks the colour. |
| Knob labelled **NOTE/CC** | MIDI channel, 1 to 16 |
| Button labelled **SWEEP** | Switches between notes and control changes |
| **SEND** | Sends the message |
| **ALL OFF** | Turns every note off |
| **CLEAR** | Empties the log |
| **SAVE** | Saves a summary to a text file in Rack's user folder |
| **COPY** | Copies the summary |

Three labels on the 2.4.1 panel don't match their controls. The table above says what each one really does. Hover over a control in Rack to see its real name.

## Teaching it a new grid

Any 8x8 grid can work with MTX-1, MTX-8, MTX-LOOP and GLITCH-ECHO.

1. Set **MIDI IN** to your grid.
2. Right-click and choose **LEARN: start**.
3. Follow the instructions in the log. Choose **LEARN: skip this button** for anything your grid doesn't have.
4. Choose **LEARN: finish and save**.
5. On the other module, right-click, **Controller**, and pick your grid.

**LEARN: lights** sets how your grid shows colours. **Decode as controller** makes the log name a known controller's pads and buttons.

## In the plugin

Part of **SynTHBloK 2.4.1**, the free NoiZee ToyZ plugin for VCV Rack 2 (GPL-3.0). In Rack: **Library**, search **SynTHBloK**, **Add**. Builds for Windows, Mac and Linux are on the [Releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases) page.

## Code

- [`src/SynTHBloKJamProbe.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/blob/master/src/SynTHBloKJamProbe.cpp)

## History

- [Every change to `SynTHBloKJamProbe.cpp`](https://github.com/NoiZeeToyZ/SynTHBloK/commits/master/src/SynTHBloKJamProbe.cpp)
- [All SynTHBloK releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases)
- Earlier history, from when it was its own plugin: [NoiZeeToyZ/SynTHBloK-JamProbe](https://github.com/NoiZeeToyZ/SynTHBloK-JamProbe/commits) (archived)

[All module pages](README.md) · [SynTHBloK](https://github.com/NoiZeeToyZ/SynTHBloK) · [NoiZee ToyZ](https://github.com/NoiZeeToyZ)
