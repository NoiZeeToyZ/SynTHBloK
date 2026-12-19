// ============================================================================
// SynTHBloK Matrix-8  (JAM groovebox: the SynTHBloK-K JAM sequencer + 8 synth voices)
//  Each grid row is a voice: a step plays it. Strip bank = sound parameter, strip = voice:
//   A pitch, B cutoff, C resonance, D decay, E wave, F level, G pan, H drive.
//  Knob = master volume. Stereo out L/R; trigger/strip/knob CV outs as on the JAM module.
//  Native Instruments Maschine JAM, Controller Editor "Template 4", MIDI channel 1.
//   SEQ   : 8 tracks x 8 steps. pad note = min(127, 12*(PAGE-1) + 56 + col(A..H=0..7) - 8*(row-1)),
//           row 1 = top. LED = same note, velocity = colour index. Scene buttons CC 0..7 pick 1 of 8 patterns.
//   STRIPS: touch strip CC = 48 + 8*bank + strip. 8 CV outs, 8 banks (A..H). Group buttons CC 8..15 = bank.
//  Panel: pattern buttons 1..8 and bank buttons A..H; length, page, bank and LED colours
//  are in the right-click menu. All JAM lights go dark when the module is removed or bypassed.
//  FREE single (Nov 16 2026, plugin SynTHBloK-MTX8; was in the paid NoiZee ToyZ), with MTX FORGE's / DUO's upgrades:
//   RAND (random grooves on all 8 patterns + new strip values on all 8 banks, in key), KEY + SCALE (the voices play in
//   key; DUO's 12 scales + CHROMATIC = the old MTX-8) and an internal tempo when CLOCK is unpatched. No FORGE FX.
//   The new params sit at the END of the list, so older patches load unchanged (as CHROMATIC in C: see dataFromJson).
// ============================================================================
#include "plugin.hpp"
#include "OledUi.hpp"   // (BLOX THEMES: MTX parts themed)
#include "KnobTicks.hpp"
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "Matrix8_dsp.hpp"
#include "Matrix8_ui.hpp"
#include "JackLed.hpp"     // POLISH LOOK: PolishTheme.hpp's jack LED (unused here, needed to build it)
#include "BoldFont.hpp"    // POLISH LOOK: the bold header title
#include "Matrix8_seq.hpp"   // KEY / SCALE, internal tempo, RAND
#include "JamOwner.hpp"
#include "GridPort.hpp"
#include "SongPlay.hpp"
#include "SongLink.hpp"
#include "TempoLink.hpp"
#include <thread>
#include <chrono>
namespace {


struct SynTHBloKMatrix8 : Module, songlink::Member {
    enum ParamIds { LEN_PARAM, PAT_PARAM, PAGE_PARAM, OFFC_PARAM, ONC_PARAM, HEADC_PARAM, HITC_PARAM, CLEAR_PARAM, LEARN_PARAM,
                    BANK_PARAM, RANGE_PARAM, BONC_PARAM, BOFFC_PARAM, RUN_PARAM, RESET_PARAM, KNOB_PARAM,
                    DELAY_PARAM, SPACE_PARAM,
                    F2_CUTOFF_PARAM, F2_RES_PARAM, F2_ENV_PARAM, F2_MODE_PARAM,
                    ENV_A_PARAM, ENV_D_PARAM, ENV_S_PARAM, ENV_R_PARAM,
                    // (Nov 16 2026, the free single's upgrades: appended, so older patches line up)
                    RAND_PARAM, KEY_PARAM, SCALE_PARAM, BPM_PARAM,
                    // (Dec 3 2026, MIDI-MAP: the panel's own buttons as params, appended so older patches line up)
                    PATSEL_PARAM, BANKSEL_PARAM = PATSEL_PARAM + 8, STRIP_PARAM = BANKSEL_PARAM + 8, PAD_PARAM = STRIP_PARAM + 8,
                    MM_LEN_PARAM = PAD_PARAM + 64,   // (Dec 3 2026: the LOOP arrows)
                    MM_RUN_PARAM = MM_LEN_PARAM + 2,   // (Dec 3 2026: RUN as a press)
                    NUM_PARAMS = MM_RUN_PARAM + 1 };
    enum InputIds { CLOCK_INPUT, RESET_INPUT, RUN_INPUT, NUM_INPUTS };
    enum OutputIds { TRIG_OUTPUT, STRIP_OUTPUT = TRIG_OUTPUT + 8, KNOB_OUTPUT = STRIP_OUTPUT + 8,
                     AUDIO_L_OUTPUT, AUDIO_R_OUTPUT, NUM_OUTPUTS };
    enum LightIds { NUM_LIGHTS };

    midi::InputQueue midiIn;
    midi::Output midiOut;
    gridctl::Port ctl;   // which grid controller (GridPort.hpp): JAM bytes pass straight through
    bool slowSend = false;
    jamown::Link jam;   // the JAM follows the last clicked module (JamOwner.hpp)

    bool pat[8][8][8];
    float val[8][8];
    float sm[8];
    int step = -1;
    songlink::RollTimer roll;   // CLOKWORX true roll: this step's further hits
    float rollHold = 0.125f;
    bool pendingReset = false;
    dsp::SchmittTrigger clkTrig, rstTrig, rstBtnTrig, runTrig, clrTrig, randTrig;
    dsp::BooleanTrigger patSelTrig[8], bankSelTrig[8], padTrig[64], mmLenTrig[2], mmRunTrig;   // MIDI-MAP presses of the panel buttons (Dec 3 2026)
    float lastStrip[8] = {-1.f, -1.f, -1.f, -1.f, -1.f, -1.f, -1.f, -1.f};   // -1: the strip params take the saved values first
    m8seq::IntClock intClock;     // (unused since the TEMPO LINK, Nov 16 2026)
    tempolink::Link tlink;        // the shared internal clock while CLOCK is unpatched
    dsp::PulseGenerator pulse[8];

    // Shown on the panel: RUN/RESET light from their jacks when patched, clock tempo on the display.
    bool running = true;
    bool runOnWas = false;   // RUN last sample (stop = reset, Dec 17 2026)
    float resetFlash = 0.f;
    float sinceClock = 1e9f, clockPeriod = 0.f;

    // Track (row) mute/solo, set by holding MUTE or SOLO on the JAM and pressing a pad in that row.
    bool mute[8] = {}, solo[8] = {};
    bool muteHeld = false, soloHeld = false, jamReset = false;
    int knobCC = kKnobFirstCC;    // knob page the JAM last sent from, for the value sent back
    float knobSm = 0.f;
    M8Voice voice[8] = {M8Voice(1), M8Voice(2), M8Voice(3), M8Voice(4), M8Voice(5), M8Voice(6), M8Voice(7), M8Voice(8)};
    M8Delay delay;
    M8Reverb reverb;
    float delayMix = 0.f, spaceMix = 0.f;

    // JAM knob pages: MST = master, GRP = delay, IN1 = space, CUE = master.
    int knobParam() {
        switch (knobCC) {
            case kKnobFirstCC + 1: return DELAY_PARAM;
            case kKnobFirstCC + 2: return SPACE_PARAM;
            default: return KNOB_PARAM;
        }
    }
    float master = 0.8f;

    int lastLed[kNumLed];
    bool matchColors = true;      // JAM lights use the panel colours; off = the LED colour sliders
    int ledScan = 0, lastBank = -1, lastPage = -1;
    int stripPage = 0, lastStripPage = -1;   // JAM touch strip page the strips last sent from
    float tokens = 4.f, resync = 0.f;

    SynTHBloKMatrix8() {
        config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, NUM_LIGHTS);
        configButton(MM_RUN_PARAM, "Run: press to start / stop"); paramQuantities[MM_RUN_PARAM]->randomizeEnabled = false; paramQuantities[MM_RUN_PARAM]->resetEnabled = false;   // (Dec 3 2026)
        songlink::join(this, this, "MTX-8", 8, false);
        songFollowSetup(CLOCK_INPUT, RUN_PARAM, BPM_PARAM);   // SONG CLOCK: a COMPOSER steps / runs it while CLOCK is unpatched
        cwRolls = true;
        configParam(LEN_PARAM, 1.f, 8.f, 8.f, "Pattern length (steps)");
        configParam(PAT_PARAM, 1.f, 8.f, 1.f, "Pattern");
        configParam(PAGE_PARAM, 1.f, 6.f, 1.f, "JAM matrix page (must match the JAM)");
        configParam(OFFC_PARAM, 0.f, 127.f, 0.f, "LED colour: empty step");
        configParam(ONC_PARAM, 0.f, 127.f, 127.f, "LED colour: active step");
        configParam(HEADC_PARAM, 0.f, 127.f, 30.f, "LED colour: playhead over empty step");
        configParam(HITC_PARAM, 0.f, 127.f, 90.f, "LED colour: playhead over active step");
        configButton(CLEAR_PARAM, "Clear current pattern");
        configSwitch(LEARN_PARAM, 0.f, 1.f, 0.f, "Learn page: then press the TOP-LEFT pad on the JAM", {"Off", "Armed"});
        configParam(BANK_PARAM, 1.f, 8.f, 1.f, "Strip bank (A..H)");
        configSwitch(RANGE_PARAM, 0.f, 1.f, 0.f, "Strip output range", {"0..10 V", "-5..+5 V"});
        configParam(BONC_PARAM, 0.f, 127.f, 127.f, "LED colour: selected bank button");
        configParam(BOFFC_PARAM, 0.f, 127.f, 20.f, "LED colour: other bank buttons");
        configSwitch(RUN_PARAM, 0.f, 1.f, 1.f, "Run (a trigger at the RUN jack toggles it)", {"Stopped", "Running"});
        configButton(RESET_PARAM, "Reset (a trigger at the RESET jack also resets)");
        configParam(KNOB_PARAM, 0.f, 1.f, 0.8f, "Master volume (JAM knob on MST or CUE)", "%", 0.f, 100.f);
        configParam(DELAY_PARAM, 0.f, 1.f, 0.f, "Delay, ping-pong dotted 1/8 (JAM knob on GRP)", "%", 0.f, 100.f);
        configParam(SPACE_PARAM, 0.f, 1.f, 0.f, "Space / reverb (JAM knob on IN1)", "%", 0.f, 100.f);
        configParam(F2_CUTOFF_PARAM, 0.f, 1.f, 1.f, "Filter 2 cutoff", " Hz", 1000.f, 20.f);
        configParam(F2_RES_PARAM, 0.f, 1.f, 0.f, "Filter 2 resonance", "%", 0.f, 100.f);
        configParam(F2_ENV_PARAM, 0.f, 1.f, 0.f, "Filter 2 envelope amount", "%", 0.f, 100.f);
        configParam(F2_MODE_PARAM, 0.f, 1.f, 0.f, "Filter 2 mode (low-pass -> band-pass -> high-pass)", "%", 0.f, 100.f);
        configParam(ENV_A_PARAM, 0.f, 1.f, 0.f, "Envelope attack", " ms", 2000.f, 1.f);
        configParam(ENV_D_PARAM, 0.f, 1.f, 0.5f, "Envelope decay", " ms", 400.f, 5.f);
        configParam(ENV_S_PARAM, 0.f, 1.f, 1.f, "Envelope sustain", "%", 0.f, 100.f);
        configParam(ENV_R_PARAM, 0.f, 1.f, 0.6f, "Envelope release", " ms", 800.f, 5.f);
        configButton(RAND_PARAM, "Random grooves on all 8 patterns (a theme and variations, in key) and new strip values on all 8 banks");
        configSwitch(KEY_PARAM, 0.f, 11.f, 0.f, "Key", std::vector<std::string>(m8seq::kKeyName, m8seq::kKeyName + 12));
        // DUO's scales in DUO's order, then CHROMATIC (the old MTX-8: strip A in semitones; older patches load as it)
        configSwitch(SCALE_PARAM, 0.f, (float) m8seq::kChromatic, 0.f, "Scale (strip A snaps to it)", {"Minor", "Major", "Dorian", "Phrygian", "Mixolydian",
            "Harmonic minor", "Minor pentatonic", "Major pentatonic", "Phrygian dominant (Hijaz)", "Hirajoshi", "Pelog", "Bhairav", "Chromatic (off)"});
        configParam(BPM_PARAM, 40.f, 240.f, 120.f, "Internal tempo (when CLOCK is unpatched)", " BPM");
        // (Dec 3 2026) MIDI-MAP / MIDI-CAT can learn the pattern + bank buttons, the pads and the touch strips
        for (int i = 0; i < 8; i++) {
            configButton(PATSEL_PARAM + i, string::f("Pattern %d", i + 1));
            configButton(BANKSEL_PARAM + i, string::f("Strip bank %c", 'A' + i));
            configParam(STRIP_PARAM + i, 0.f, 1.f, 0.f, string::f("Touch strip %d (selected bank)", i + 1), "%", 0.f, 100.f);
        }
        for (int k = 0; k < 64; k++) configButton(PAD_PARAM + k, string::f("Pad: track %d, step %d", k / 8 + 1, k % 8 + 1));
        configButton(MM_LEN_PARAM + 0, "LOOP longer"); configButton(MM_LEN_PARAM + 1, "LOOP shorter");   // (Dec 3 2026)
        for (int i = PATSEL_PARAM; i < NUM_PARAMS; i++) paramQuantities[i]->randomizeEnabled = false;
        for (int i = 0; i < CLEAR_PARAM; i++) paramQuantities[i]->snapEnabled = true;
        paramQuantities[BANK_PARAM]->snapEnabled = true;
        paramQuantities[BONC_PARAM]->snapEnabled = true;
        paramQuantities[BOFFC_PARAM]->snapEnabled = true;
        configInput(CLOCK_INPUT, "Clock");
        configInput(RESET_INPUT, "Reset (trigger: same as pressing RESET)");
        configInput(RUN_INPUT, "Run (trigger: toggles RUN, like pressing it)");
        for (int r = 0; r < 8; r++) configOutput(TRIG_OUTPUT + r, "Track " + std::to_string(r + 1) + " trigger");
        for (int i = 0; i < 8; i++) { configOutput(STRIP_OUTPUT + i, "Strip " + std::to_string(i + 1)); sm[i] = 0.f; }
        configOutput(KNOB_OUTPUT, "Knob (0..10 V)");
        configOutput(AUDIO_L_OUTPUT, "Audio left");
        configOutput(AUDIO_R_OUTPUT, "Audio right");
        for (int p = 0; p < 8; p++) for (int r = 0; r < 8; r++) for (int c = 0; c < 8; c++) pat[p][r][c] = false;
        for (int b = 0; b < 8; b++) for (int i = 0; i < 8; i++) val[b][i] = kDefaultVal[b][i];
        for (int i = 0; i < kNumLed; i++) lastLed[i] = -1;
    }

    bool anySolo() { for (int r = 0; r < 8; r++) if (solo[r]) return true; return false; }
    bool anyMute() { for (int r = 0; r < 8; r++) if (mute[r]) return true; return false; }
    bool trackOn(int r) { return !mute[r] && (!anySolo() || solo[r]); }
    void clearPattern(int p) { for (int r = 0; r < 8; r++) for (int c = 0; c < 8; c++) pat[p][r][c] = false; }
    void stepParam(int id, int delta, int lo, int hi, bool wrap) {
        int v = (int)params[id].getValue() + delta;
        if (wrap) v = lo + ((v - lo) % (hi - lo + 1) + (hi - lo + 1)) % (hi - lo + 1);
        params[id].setValue((float)clamp(v, lo, hi));
    }

    // A JAM side/bottom button was pressed (b > 0) or released (b == 0).
    void jamButton(int cc, int b) {
        bool down = b > 0;
        if (cc == CC_SOLO) { soloHeld = down; return; }
        if (cc == CC_MUTE) { muteHeld = down; return; }
        if (!down) return;
        switch (cc) {
            case CC_SONG: randomizeAll(); break;   // (Dec 17 2026, Nick) JAM SONG = the RAND button
            case CC_CLEAR: clearPattern(curPat()); break;
            case CC_DUPLICATE: {
                int from = curPat(), to = (from + 1) % 8;
                for (int r = 0; r < 8; r++) for (int c = 0; c < 8; c++) pat[to][r][c] = pat[from][r][c];
                params[PAT_PARAM].setValue((float)(to + 1));
            } break;
            case CC_UP: stepParam(LEN_PARAM, 1, 1, 8, false); break;
            case CC_DOWN: stepParam(LEN_PARAM, -1, 1, 8, false); break;
            case CC_LEFT: stepParam(BANK_PARAM, -1, 1, 8, false); break;
            case CC_RIGHT: stepParam(BANK_PARAM, 1, 1, 8, false); break;
            case CC_PLAY: if (songplay::pressPlay(songOwner.load())) break; params[RUN_PARAM].setValue(params[RUN_PARAM].getValue() > 0.5f ? 0.f : 1.f); break;   // with a COMPOSER: its RUN (SongPlay.hpp)
            case CC_REC: params[LEARN_PARAM].setValue(params[LEARN_PARAM].getValue() > 0.5f ? 0.f : 1.f); break;
            case CC_PREV: stepParam(PAT_PARAM, -1, 1, 8, true); break;
            case CC_NEXT: stepParam(PAT_PARAM, 1, 1, 8, true); break;
            case CC_TEMPO: jamReset = true; break;
            case CC_GRID: params[RANGE_PARAM].setValue(params[RANGE_PARAM].getValue() > 0.5f ? 0.f : 1.f); break;
        }
    }

    int curPat() { return clamp((int)params[PAT_PARAM].getValue(), 1, 8) - 1; }
    int songPatternNow() override { return curPat(); }
    int songJamLed(int idx) override { return idx >= 0 && idx < 64 ? desiredLed(idx, running) : -1; }   // JAM VIEW (Dec 12 2026)
    void songSetPattern(int p) override { params[PAT_PARAM].setValue((float)(clamp(p, 0, 7) + 1)); }
    int curPage() { return clamp((int)params[PAGE_PARAM].getValue(), 1, 6); }
    int bank() { return clamp((int)params[BANK_PARAM].getValue(), 1, 8) - 1; }
    int padNote(int r, int c) { return std::min(127, 12 * (curPage() - 1) + 56 + c - 8 * r); }
    void togglePad(int r, int c) { bool& b = pat[curPat()][r][c]; b = !b; }

    void onReset() override { step = -1; for (float& v : lastStrip) v = -1.f; }
    int key() { return clamp((int)params[KEY_PARAM].getValue(), 0, 11); }
    int scale() { return clamp((int)params[SCALE_PARAM].getValue(), 0, m8seq::kChromatic); }
    // RAND (MATRIX FORGE's, Matrix8_seq.hpp): on CHROMATIC it picks MINOR or MAJOR and sets SCALE to it, so the strips
    // stay in key when they are moved afterwards
    void randomizeAll() {
        int s = scale();
        if (s == m8seq::kChromatic) { s = random::uniform() < 0.5f ? 0 : 1; params[SCALE_PARAM].setValue((float)s); }
        m8seq::randomize([]() { return random::uniform(); }, s, pat, val);
    }

    void sendNote(int note, int vel) { midi::Message m; m.bytes = {0x90, (uint8_t)note, (uint8_t)clamp(vel, 0, 127)}; if (slowSend) std::this_thread::sleep_for(std::chrono::microseconds(400)); ctl.send(midiOut, m, padNote(0, 0)); }
    void sendCC(int cc, int v) { midi::Message m; m.bytes = {0xB0, (uint8_t)cc, (uint8_t)clamp(v, 0, 127)}; if (slowSend) std::this_thread::sleep_for(std::chrono::microseconds(400)); ctl.send(midiOut, m, padNote(0, 0)); }

    void clearLeds() {
        for (int r = 0; r < 8; r++) for (int c = 0; c < 8; c++) sendNote(padNote(r, c), 0);
        for (int i = 0; i < 8; i++) { sendCC(i, 0); sendCC(8 + i, 0); sendCC(48 + 8 * stripPage + i, 0); }
        for (int i = 0; i < kNumBtn; i++) sendCC(kBtnCC[i], 0);
        for (auto& n : kBtnNote) if (n[0] > padNote(0, 7)) sendNote(n[0], 0);
        for (int i = 0; i < kNumLed; i++) lastLed[i] = -1;
    }
    void onRemove(const RemoveEvent& e) override { if (jam.active) clearLeds(); jamown::release(id); }
    void onBypass(const BypassEvent& e) override { if (jam.active) clearLeds(); jamown::release(id); jam.active = false; }
    void onUnBypass(const UnBypassEvent& e) override { for (int i = 0; i < kNumLed; i++) lastLed[i] = -1; resync = 0.f; }
    // Rack closing / the module deleted: lights off, paced so the JAM takes every message
    ~SynTHBloKMatrix8() { tlink.leave(id); songlink::leave(this); if (jam.active) { slowSend = true; clearLeds(); } jamown::release(id); }

    int desiredLed(int idx, bool running) {
        if (idx == kKnobLed) return (int)std::round(params[knobParam()].getValue() * 127.f);
        if (idx >= 88) {
            switch (kBtnCC[idx - 88]) {
                case CC_PLAY: return songplay::light(running ? 127 : 0, songOwner.load());   // the COMPOSER's RUN when there is one
                case CC_REC: return params[LEARN_PARAM].getValue() > 0.5f ? 127 : 0;
                case CC_TEMPO: return resetFlash > 0.f ? 127 : 0;
                case CC_GRID: return params[RANGE_PARAM].getValue() > 0.5f ? 127 : 0;
                case CC_SOLO: return soloHeld || anySolo() ? 127 : 0;
                case CC_MUTE: return muteHeld || anyMute() ? 127 : 0;
                default: return 127;   // always available
            }
        }
        if (matchColors && (idx < 72 || idx >= 80)) {
            if (idx < 64) {
                // All pads take the loaded page's colour: its off-state (dim) = empty, bright = hit.
                // Muted tracks: hits dim, empty pads dark.
                int r = idx / 8, c = idx % 8, p = curPat();
                bool a = pat[p][r][c];
                if (!trackOn(r)) return a ? kJamDim[p] : 0;
                if (running && step >= 0 && c == step) return a ? kJamWhite : kJamWhite - 2;
                return a ? kJamBright[p] : kJamDim[p];
            }
            int i = idx < 72 ? idx - 64 : idx - 80;
            bool sel = idx < 72 ? i == curPat() : i == bank();
            return sel ? kJamBright[i] : kJamDim[i];
        }
        if (idx < 72) {
            int on = (int)params[ONC_PARAM].getValue(), off = (int)params[OFFC_PARAM].getValue();
            int head = (int)params[HEADC_PARAM].getValue(), hit = (int)params[HITC_PARAM].getValue();
            if (idx < 64) {
                int r = idx / 8, c = idx % 8;
                bool a = pat[curPat()][r][c];
                bool playing = running && step >= 0 && c == step;
                if (playing) return a ? hit : head;
                return a ? on : off;
            }
            return (idx - 64) == curPat() ? on : off;
        }
        if (idx < 80) return (int)std::round(val[bank()][idx - 72] * 127.f);
        return (idx - 80) == bank() ? (int)params[BONC_PARAM].getValue() : (int)params[BOFFC_PARAM].getValue();
    }

    void sendLed(int idx, int d) {
        if (!jam.active) return;
        if (idx < 64) sendNote(padNote(idx / 8, idx % 8), d);
        else if (idx < 72) sendCC(idx - 64, d);
        else if (idx < 80) sendCC(48 + 8 * stripPage + (idx - 72), d);
        else if (idx < 88) sendCC(8 + (idx - 80), d);
        else if (idx == kKnobLed) sendCC(knobCC, d);
        else {
            int cc = kBtnCC[idx - 88];
            sendCC(cc, d);
            // Same light for the Template 1 Live note, unless that note is a pad on this matrix page.
            int note = btnNoteFor(cc);
            if (note >= 0 && note > padNote(0, 7)) sendNote(note, d);
        }
    }

    void process(const ProcessArgs& args) override {
        const float songG = songPoll(args.sampleTime);   // MATRIX-SONG: its pattern requests, and its mute on the audio and triggers
        int own = jam.update(id, true);   // losing the JAM goes dark, gaining it resends all
        if (own > 0) for (int i = 0; i < kNumLed; i++) lastLed[i] = -1;
        else if (own < 0) clearLeds();
        midi::Message msg;
        while (ctl.pop(midiIn, midiOut, &msg, args.frame, padNote(0, 0), jam.active)) {
            if (!jam.active) continue;
            if (msg.bytes.size() < 3) continue;
            int st = msg.bytes[0] & 0xf0, a = msg.bytes[1], b = msg.bytes[2];
            if (st == 0x90 && b > 0) {
                if (params[LEARN_PARAM].getValue() > 0.5f) {
                    int d = a - 56;
                    if (d >= 0 && d % 12 == 0 && d / 12 <= 5) {
                        params[PAGE_PARAM].setValue((float)(d / 12 + 1));
                        params[LEARN_PARAM].setValue(0.f);
                    }
                    continue;
                }
                bool pad = false;
                for (int r = 0; r < 8 && !pad; r++) for (int c = 0; c < 8; c++)
                    if (padNote(r, c) == a) {
                        if (muteHeld) mute[r] = !mute[r];
                        else if (soloHeld) solo[r] = !solo[r];
                        else togglePad(r, c);
                        pad = true; break;
                    }
                if (!pad)
                    for (auto& n : kBtnNote) if (n[0] == a) jamButton(n[1], b);
            } else if (st == 0xB0) {
                bool isBtn = false;
                for (int i = 0; i < kNumBtn; i++) if (kBtnCC[i] == a) isBtn = true;
                if (isBtn) jamButton(a, b);
                else if (a >= kKnobFirstCC && a <= kKnobLastCC) {
                    knobCC = a;
                    params[knobParam()].setValue(b / 127.f);
                    lastLed[kKnobLed] = b;   // already showing on the JAM
                }
                else if (a == kKnobPushCC && b > 0) paramQuantities[knobParam()]->reset();   // back to its default
                else if (a >= 0 && a < 8 && b > 0) params[PAT_PARAM].setValue((float)(a + 1));
                else if (a >= 8 && a < 16 && b > 0) params[BANK_PARAM].setValue((float)(a - 8 + 1));
                else if (a >= 48 && a < 112) {
                    // Strips always write into the bank picked with A..H; whichever JAM strip page
                    // they came from only decides where the strip LEDs are sent back to.
                    stripPage = (a - 48) / 8;
                    val[bank()][(a - 48) % 8] = b / 127.f;
                }
            }
        }

        // A patched jack overrides its button.
        // RUN and RESET jacks act like pressing their buttons: a trigger toggles RUN, or fires RESET.
        if (runTrig.process(inputs[RUN_INPUT].getVoltage()))
            params[RUN_PARAM].setValue(params[RUN_PARAM].getValue() > 0.5f ? 0.f : 1.f);
        running = params[RUN_PARAM].getValue() > 0.5f;
        // RUN = STOP + RESET (Dec 17 2026, Nick: as the COMPOSER / RANDROYD): stopping (RUN button, JAM PLAY, RUN jack, the
        // COMPOSER's SONG CLOCK) sends the playhead home, so the next RUN starts on step 1. Local only: no TEMPO LINK reset.
        if (runOnWas && !running) { step = -1; pendingReset = true; roll.stop(); }
        runOnWas = running;
        bool rst = rstTrig.process(inputs[RESET_INPUT].getVoltage()) | rstBtnTrig.process(params[RESET_PARAM].getValue()) | jamReset | cwReset();
        jamReset = false;
        // TEMPO LINK (Nov 16 2026, Nick: "lock them"): with CLOCK unpatched, one shared clock with MTX-1 & co.; a RESET on
        // any linked module resets this one too
        bool ext = inputs[CLOCK_INPUT].isConnected();
        tempolink::Out lo;
        if (ext) tlink.leave(id);
        else {
            float b = params[BPM_PARAM].getValue();
            lo = tlink.process(id, args.sampleTime, b, rst);
            if (b != params[BPM_PARAM].getValue()) params[BPM_PARAM].setValue(b);
            if (lo.reset) rst = true;
        }
        if (rst) { step = -1; pendingReset = true; resetFlash = 0.15f; roll.stop(); }
        resetFlash = std::max(0.f, resetFlash - args.sampleTime);
        if (clrTrig.process(params[CLEAR_PARAM].getValue())) clearPattern(curPat());
        if (randTrig.process(params[RAND_PARAM].getValue())) randomizeAll();
        // (Dec 3 2026) MIDI-MAP: a press on a mapped button does what a click does (a click acts directly, never via the param)
        for (int i = 0; i < 8; i++) {
            if (patSelTrig[i].process(params[PATSEL_PARAM + i].getValue() > 0.5f)) params[PAT_PARAM].setValue((float)(i + 1));
            if (bankSelTrig[i].process(params[BANKSEL_PARAM + i].getValue() > 0.5f)) params[BANK_PARAM].setValue((float)(i + 1));
        }
        for (int k = 0; k < 64; k++) if (padTrig[k].process(params[PAD_PARAM + k].getValue() > 0.5f)) togglePad(k / 8, k % 8);
        if (mmRunTrig.process(params[MM_RUN_PARAM].getValue() > 0.5f)) params[RUN_PARAM].setValue(params[RUN_PARAM].getValue() > 0.5f ? 0.f : 1.f);   // RUN: a press starts / stops (Dec 3 2026)
        for (int i = 0; i < 2; i++) if (mmLenTrig[i].process(params[MM_LEN_PARAM + i].getValue() > 0.5f)) {   // the LOOP arrows (Dec 3 2026)
            ParamQuantity* pq = paramQuantities[LEN_PARAM];
            pq->setValue((float)clamp((int)std::round(pq->getValue()) + (i == 0 ? 1 : -1), 1, (int)pq->getMaxValue()));
        }
        {   // touch strips: a moved param (MIDI-MAP, host) writes the selected bank; otherwise it follows the panel / JAM / bank
            const int b = bank();
            for (int i = 0; i < 8; i++) {
                Param& sp = params[STRIP_PARAM + i];
                if (lastStrip[i] >= 0.f && sp.getValue() != lastStrip[i]) val[b][i] = clamp(sp.getValue(), 0.f, 1.f);
                else if (sp.getValue() != val[b][i]) sp.setValue(val[b][i]);
                lastStrip[i] = sp.getValue();
            }
        }
        int rollN = 1;
        // the CLOCK jack, or the BPM knob when it is unpatched (as DUO / DRUM)
        bool edge = ext ? clkTrig.process(inputs[CLOCK_INPUT].getVoltage()) : lo.clock;   // the jack, or the linked clock
        bool clk = cwClock(edge, rollN);   // CLOKWORX's tick when it owns this
        bool silentStep = cwSilentStep(rollN);   // CLOKWORX STOP: the step advances, nothing plays
        sinceClock += args.sampleTime;
        if (clk) { if (sinceClock < 4.f) clockPeriod = sinceClock; sinceClock = 0.f; }
        if (!ext) clockPeriod = 15.f / params[BPM_PARAM].getValue();
        if (cwOwned()) clockPeriod = cwPeriod.load();
        // the step's notes (again on each CLOKWORX roll hit), each held for its hit
        auto fire = [&](float hold) {
            cwNote(step);
            for (int r = 0; r < 8; r++)
                if (pat[curPat()][r][step] && trackOn(r) && !songMuted.load()) {
                    pulse[r].trigger(0.01f);
                    voice[r].trigger(hold);
                }
        };
        if (clk && running) {
            int len = clamp((int)params[LEN_PARAM].getValue(), 1, 8);
            step = (pendingReset || step < 0) ? 0 : (step + 1) % len;
            pendingReset = false;
            float sec = clockPeriod > 0.f && clockPeriod < 2.f ? clockPeriod : 0.125f;
            rollHold = sec / rollN;
            roll.start(rollN, sec);
            if (!silentStep) fire(rollHold);   // held for one step (or one roll hit)
        }
        else if (running && step >= 0 && roll.tick(args.sampleTime)) fire(rollHold);
        for (int r = 0; r < 8; r++) outputs[TRIG_OUTPUT + r].setVoltage(pulse[r].process(args.sampleTime) ? 10.f : 0.f);

        float k = 1.f - std::exp(-args.sampleTime * 1000.f);
        bool bip = params[RANGE_PARAM].getValue() > 0.5f;
        for (int i = 0; i < 8; i++) {
            float t = val[bank()][i] * 10.f - (bip ? 5.f : 0.f);
            sm[i] += (t - sm[i]) * k;
            outputs[STRIP_OUTPUT + i].setVoltage(sm[i]);
        }
        knobSm += (params[KNOB_PARAM].getValue() * 10.f - knobSm) * k;
        outputs[KNOB_OUTPUT].setVoltage(knobSm);

        // Voices: strip bank b, strip r = parameter b of voice r.
        if (outputs[AUDIO_L_OUTPUT].isConnected() || outputs[AUDIO_R_OUTPUT].isConnected()) {
            float l = 0.f, r = 0.f;
            M8Global gs;
            gs.cutoff = params[F2_CUTOFF_PARAM].getValue();
            gs.res = params[F2_RES_PARAM].getValue();
            gs.envAmt = params[F2_ENV_PARAM].getValue();
            gs.mode = params[F2_MODE_PARAM].getValue();
            gs.a = params[ENV_A_PARAM].getValue();
            gs.d = params[ENV_D_PARAM].getValue();
            gs.s = params[ENV_S_PARAM].getValue();
            gs.r = params[ENV_R_PARAM].getValue();
            const int ky = key(), sc = scale();
            for (int v = 0; v < 8; v++) {
                float p[8];
                for (int b = 0; b < 8; b++) p[b] = val[b][v];
                p[VP_PITCH] = m8seq::voiceNote(p[VP_PITCH], ky, sc) / 36.f;   // KEY + SCALE (the voice rounds it back)
                float s = voice[v].process(args.sampleRate, p, gs);
                float pl, pr;
                voice[v].pan(p[VP_PAN], pl, pr);   // cos / sin of the pan, worked out when PAN moves
                l += s * pl;
                r += s * pr;
            }
            // Delay locks to the clock: dotted 1/8 = 3 clock pulses at a 16th-note clock.
            float delayTime = (clockPeriod > 0.f && sinceClock < 2.f) ? clockPeriod * 3.f : 0.375f;
            float dl, dr, rl, rr;
            delay.process(l, r, args.sampleRate, delayTime, dl, dr);
            delayMix += (params[DELAY_PARAM].getValue() - delayMix) * k;
            l += dl * delayMix * 0.8f;
            r += dr * delayMix * 0.8f;
            reverb.process(l, r, args.sampleRate, rl, rr);
            spaceMix += (params[SPACE_PARAM].getValue() - spaceMix) * k;
            l += rl * spaceMix;
            r += rr * spaceMix;
            master += (params[KNOB_PARAM].getValue() - master) * k;
            outputs[AUDIO_L_OUTPUT].setVoltage(5.f * std::tanh(l * 0.5f * master) * songG);
            outputs[AUDIO_R_OUTPUT].setVoltage(5.f * std::tanh(r * 0.5f * master) * songG);
        }
        songMeter(outputs[AUDIO_L_OUTPUT].getVoltage(), outputs[AUDIO_R_OUTPUT].getVoltage());

        resync += args.sampleTime;
        // A new bank (or strip page) resends everything, so the strip LEDs show that bank's stored values.
        if (curPage() != lastPage || bank() != lastBank || stripPage != lastStripPage || resync > 3.f) {
            for (int i = 0; i < kNumLed; i++) lastLed[i] = -1;
            lastPage = curPage(); lastBank = bank(); lastStripPage = stripPage; resync = 0.f;
        }
        tokens = std::min(16.f, tokens + args.sampleTime * 2000.f);
        for (int n = 0; n < 3; n++) {
            int d = desiredLed(ledScan, running);
            if (d != lastLed[ledScan]) {
                if (tokens < 1.f) break;
                tokens -= 1.f;
                sendLed(ledScan, d);
                lastLed[ledScan] = d;
            }
            ledScan = (ledScan + 1) % kNumLed;
        }
    }

    json_t* dataToJson() override {
        json_t* r = json_object();
        json_t* arr = json_array();
        for (int p = 0; p < 8; p++) {
            std::string s;
            for (int i = 0; i < 64; i++) s += pat[p][i / 8][i % 8] ? '1' : '0';
            json_array_append_new(arr, json_string(s.c_str()));
        }
        json_object_set_new(r, "patterns", arr);
        json_t* va = json_array();
        for (int b = 0; b < 8; b++) for (int i = 0; i < 8; i++) json_array_append_new(va, json_real(val[b][i]));
        json_object_set_new(r, "values", va);
        json_object_set_new(r, "matchColors", json_boolean(matchColors));
        std::string ms, ss;
        for (int i = 0; i < 8; i++) { ms += mute[i] ? '1' : '0'; ss += solo[i] ? '1' : '0'; }
        json_object_set_new(r, "mute", json_string(ms.c_str()));
        json_object_set_new(r, "solo", json_string(ss.c_str()));
        json_object_set_new(r, "keyed", json_boolean(true));   // saved with KEY / SCALE (older patches: CHROMATIC in C)
        json_object_set_new(r, "in", midiIn.toJson());
        json_object_set_new(r, "out", midiOut.toJson()); ctl.toJson(r);
        return r;
    }
    void dataFromJson(json_t* r) override {
        for (float& v : lastStrip) v = -1.f;   // the saved strip values win over the params (Dec 3 2026)
        if (json_t* arr = json_object_get(r, "patterns"))
            for (int p = 0; p < 8; p++)
                if (json_t* j = json_array_get(arr, p)) {
                    const char* s = json_string_value(j);
                    if (s && strlen(s) >= 64) for (int i = 0; i < 64; i++) pat[p][i / 8][i % 8] = s[i] == '1';
                }
        if (json_t* va = json_object_get(r, "values"))
            for (int i = 0; i < 64; i++)
                if (json_t* j = json_array_get(va, i)) val[i / 8][i % 8] = (float)json_number_value(j);
        if (json_t* j = json_object_get(r, "matchColors")) matchColors = json_boolean_value(j);
        const char* ms = json_string_value(json_object_get(r, "mute"));
        const char* ss = json_string_value(json_object_get(r, "solo"));
        for (int i = 0; i < 8; i++) {
            mute[i] = ms && strlen(ms) >= 8 && ms[i] == '1';
            solo[i] = ss && strlen(ss) >= 8 && ss[i] == '1';
        }
        if (!json_object_get(r, "keyed")) {   // saved before KEY / SCALE: play the strips as before (chromatic, from C)
            params[KEY_PARAM].setValue(0.f);
            params[SCALE_PARAM].setValue((float)m8seq::kChromatic);
        }
        if (json_t* j = json_object_get(r, "in")) midiIn.fromJson(j);
        if (json_t* j = json_object_get(r, "out")) midiOut.fromJson(j); ctl.fromJson(r);
    }
};

// POLISH LOOK (Dec 16 2026, Nick's approved mock-up Matrix8_polish_v1): MTX-DRUM's look, see PolishTheme.hpp
// (one orange for lit / selected / on, value arcs and strip fills; everything else neutral grey; no frames).
#include "PolishTheme.hpp"

struct JSPad : app::ParamWidget {   // a param (Dec 3 2026): MIDI-MAP can learn it
    SynTHBloKMatrix8* mod = NULL;
    int r = 0, c = 0;
    JSPad() { box.size = mm2px(Vec(6.6f, 6.6f)); }
    void draw(const DrawArgs& args) override {
        NztAccentOff fireOff; const int fireP = mod ? clamp(mod->curPat(), 0, 7) : 0;   // BANK COLOURS (Dec 17 2026, Nick): the pads take the current pattern's colour; empty pads softly lit, hits bright with a glow
        bool on = mod ? mod->pat[mod->curPat()][r][c] : ((r == 0 && (c % 4) == 0) || (r == 1 && c == 4) || (r == 3 && (c % 2) == 1));
        bool playing = mod && mod->step >= 0 && mod->step == c;
        // All pads take the loaded page's colour; empty pads look like that page button's
        // off state (dark fill, coloured outline), hits are filled.
        // POLISH LOOK: one orange on every page, unlit = filled grey, no outline
        NVGcolor idle = oled::idle(), col = nztBankCol(fireP), onCol = col;
        idle = nvgLerpRGBA(idle, nztBankCol(fireP), 0.16f); onCol = nvgLerpRGBA(onCol, nvgRGB(0xff, 0xff, 0xff), 0.15f);   // BANK COLOURS: soft-lit empties, bright hits
        if (mod && !mod->trackOn(r)) {   // muted track: faded
            col = nvgLerpRGBA(idle, col, 0.35f);
            onCol = nvgLerpRGBA(idle, onCol, 0.35f);
        }
        if (on) nztPadGlow(args.vg, box.size, onCol);   // BANK COLOURS: a lit hit glows
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 0.f, 0.f, box.size.x, box.size.y, 1.6f);
        NVGcolor fill = on ? onCol : idle;
        if (playing) fill = on ? nvgLerpRGBA(onCol, nvgRGB(0xff, 0xff, 0xff), 0.55f) : nvgLerpRGBA(idle, col, 0.45f);
        nvgFillColor(args.vg, fill);
        nvgFill(args.vg);
        ParamWidget::draw(args);   // MIDI-MAP indicator
    }
    void onButton(const ButtonEvent& e) override {
        if (e.button == GLFW_MOUSE_BUTTON_LEFT && e.action == GLFW_PRESS) {
            if (mod && getParamQuantity()) { APP->scene->rack->setTouchedParam(this); getParamQuantity()->setValue(1.f); }   // process() toggles
            e.consume(this);
        }
    }
    void onDragEnd(const DragEndEvent& e) override { if (getParamQuantity()) getParamQuantity()->setValue(0.f); }
    void onDoubleClick(const DoubleClickEvent& e) override {}
};

struct JSTinyBtn : app::ParamWidget {
    bool latch = false;
    JSTinyBtn() { box.size = mm2px(Vec(4.4f, 4.4f)); }
    void draw(const DrawArgs& args) override {
        ParamQuantity* pq = getParamQuantity();
        bool on = pq && pq->getValue() > 0.5f;
        float cx = box.size.x * 0.5f, cy = box.size.y * 0.5f;
        nvgBeginPath(args.vg);
        nvgCircle(args.vg, cx, cy, mm2px(1.9f));
        nvgFillColor(args.vg, oled::tRGB(0x1a, 0x1a, 0x1a));
        nvgFill(args.vg);
        nvgStrokeColor(args.vg, oled::tRGBA(0xff, 0x7b, 0x00, 0xe0));
        nvgStrokeWidth(args.vg, 1.f);
        nvgStroke(args.vg);
        if (on) {
            nvgBeginPath(args.vg);
            nvgCircle(args.vg, cx, cy, mm2px(1.15f));
            nvgFillColor(args.vg, oled::tRGB(0xff, 0x7a, 0x00));
            nvgFill(args.vg);
        }
    }
    void onButton(const ButtonEvent& e) override {
        if (e.button == GLFW_MOUSE_BUTTON_LEFT && e.action == GLFW_PRESS) {
            if (ParamQuantity* pq = getParamQuantity()) pq->setValue(latch ? (pq->getValue() > 0.5f ? 0.f : 1.f) : 1.f);
            e.consume(this);
            return;
        }
        ParamWidget::onButton(e);
    }
    void onDragStart(const DragStartEvent& e) override {}
    void onDragEnd(const DragEndEvent& e) override {
        if (!latch && e.button == GLFW_MOUSE_BUTTON_LEFT)
            if (ParamQuantity* pq = getParamQuantity()) pq->setValue(0.f);
    }
};


struct JPatBtn : app::ParamWidget {   // a param (Dec 3 2026): MIDI-MAP can learn it
    SynTHBloKMatrix8* mod = NULL;
    int p = 0;
    JPatBtn() { box.size = mm2px(Vec(6.6f, 6.6f)); }
    void draw(const DrawArgs& args) override {
        bool sel = mod ? mod->curPat() == p : p == 0;
        char lab[2] = {(char)('1' + p), 0};
        nztBankButton(args, box.size, p, sel, lab, 11.f);   // BANK COLOURS (Dec 17 2026)
        ParamWidget::draw(args);   // MIDI-MAP indicator
    }
    void onButton(const ButtonEvent& e) override {
        if (e.button == GLFW_MOUSE_BUTTON_LEFT && e.action == GLFW_PRESS) {
            if (mod && getParamQuantity()) { APP->scene->rack->setTouchedParam(this); getParamQuantity()->setValue(1.f); }   // process() selects
            e.consume(this);
        }
    }
    void onDragEnd(const DragEndEvent& e) override { if (getParamQuantity()) getParamQuantity()->setValue(0.f); }
    void onDoubleClick(const DoubleClickEvent& e) override {}
};

struct JStrip : app::ParamWidget {   // a param (Dec 3 2026): MIDI-MAP can learn it
    SynTHBloKMatrix8* mod = NULL;
    int idx = 0;
    JStrip() { box.size = mm2px(Vec(4.8f, 48.f)); }
    float get() { return mod && getParamQuantity() ? getParamQuantity()->getValue() : 0.25f + 0.08f * idx; }   // the param follows the bank
    void set(float v) { if (mod && getParamQuantity()) getParamQuantity()->setValue(clamp(v, 0.f, 1.f)); }   // process() writes the bank (one writer)
    void draw(const DrawArgs& args) override {
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 0.f, 0.f, box.size.x, box.size.y, 1.6f);
        nvgFillColorRaw(args.vg, oled::tRGB(0x14, 0x14, 0x14));   // LIGHT PANEL: strips stay dark
        nvgFill(args.vg);
        float v = get(), h = (box.size.y - 3.f) * v;
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 1.5f, box.size.y - 1.5f - h, box.size.x - 3.f, h, 1.f);
        nvgFillColor(args.vg, oled::acc());   // POLISH LOOK: orange fill, no frame
        nvgFill(args.vg);
        ParamWidget::draw(args);   // MIDI-MAP indicator
    }
    void onButton(const ButtonEvent& e) override {
        if (e.button == GLFW_MOUSE_BUTTON_LEFT && e.action == GLFW_PRESS) {
            if (mod && getParamQuantity()) APP->scene->rack->setTouchedParam(this);
            set(1.f - clamp((e.pos.y - 1.5f) / (box.size.y - 3.f), 0.f, 1.f));
            e.consume(this);
        }
    }
    void onDragMove(const DragMoveEvent& e) override {
        float z = APP->scene->rackScroll->getZoom();
        set(get() - e.mouseDelta.y / z / (box.size.y - 3.f));
    }
    void onDoubleClick(const DoubleClickEvent& e) override {}
};

struct JBankSq : app::ParamWidget {   // a param (Dec 3 2026): MIDI-MAP can learn it
    SynTHBloKMatrix8* mod = NULL;
    int b = 0;
    JBankSq() { box.size = mm2px(Vec(4.8f, 6.6f)); }
    void draw(const DrawArgs& args) override {
        bool sel = mod ? mod->bank() == b : b == 0;
        char lab[2] = {(char)('A' + b), 0};
        nztBankButton(args, box.size, b, sel, lab, 9.f);   // BANK COLOURS (Dec 17 2026)
        ParamWidget::draw(args);   // MIDI-MAP indicator
    }
    void onButton(const ButtonEvent& e) override {
        if (e.button == GLFW_MOUSE_BUTTON_LEFT && e.action == GLFW_PRESS) {
            if (mod && getParamQuantity()) { APP->scene->rack->setTouchedParam(this); getParamQuantity()->setValue(1.f); }   // process() selects
            e.consume(this);
        }
    }
    void onDragEnd(const DragEndEvent& e) override { if (getParamQuantity()) getParamQuantity()->setValue(0.f); }
    void onDoubleClick(const DoubleClickEvent& e) override {}
};

// POLISH LOOK: the MIDI IN / OUT screen (JMidiDisplay: same clicks), near-black, grey text, no frame.
struct M8MidiDisplay : JMidiDisplay {
    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer != 1) return;
        float W = box.size.x, H = box.size.y;
        oled::box(args, W, H);
        nvgBeginPath(args.vg);
        nvgMoveTo(args.vg, 5.f, H * 0.5f);
        nvgLineTo(args.vg, W - 5.f, H * 0.5f);
        oled::dividerStroke(args);
        std::shared_ptr<window::Font> font = APP->window->uiFont;
        if (!font) return;
        nvgScissor(args.vg, 0, 0, W, H);
        nvgFontFaceId(args.vg, font->handle);
        port(args, in, "MIDI IN", 0.f, W, H * 0.5f);
        port(args, out, "MIDI OUT", H * 0.5f, W, H * 0.5f);
        nvgResetScissor(args.vg);
    }
    void port(const DrawArgs& args, midi::Port* p, const char* title, float y, float W, float h) {
        std::string drv = "", dev = "(no device)";
        if (p) {
            if (midi::Driver* d = p->getDriver()) drv = d->getName();
            if (p->getDeviceId() >= 0) dev = p->getDeviceName(p->getDeviceId());
        } else dev = "Maschine Jam - 1";
        nvgFontSize(args.vg, 6.5f);
        nvgTextAlign(args.vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
        nvgFillColor(args.vg, oled::dim());
        nvgText(args.vg, 5.f, y + h * 0.3f, title, NULL);
        nvgTextAlign(args.vg, NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE);
        nvgText(args.vg, W - 5.f, y + h * 0.3f, drv.c_str(), NULL);
        nvgFontSize(args.vg, 8.5f);
        nvgTextAlign(args.vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
        nvgFillColor(args.vg, oled::amber());
        nvgText(args.vg, 5.f, y + h * 0.68f, dev.c_str(), NULL);
    }
};


// Clock display in the MIDI + style, three lines: tempo (the CLOCK jack's 16th-note clock, or the BPM knob when it is
// unpatched) and the strip bank; KEY | SCALE; step and run state. Click (left = up, right = down) or scroll the BPM,
// KEY or SCALE to step it (the BPM only while CLOCK is unpatched), as on MTX-DUO / MTX-DRUM's OLEDs.
struct JClockDisplay : TransparentWidget {
    SynTHBloKMatrix8* module = NULL;
    typedef SynTHBloKMatrix8 M8;
    // line centres and the KEY | SCALE split, of the height / width
    static constexpr float kY0 = 0.2f, kY1 = 0.52f, kY2 = 0.82f, kSplit = 0.36f;
    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer != 1) return;
        float W = box.size.x, H = box.size.y;
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 0.f, 0.f, W, H, 2.f);
        nvgFillColor(args.vg, oled::tRGBA(14, 9, 3, 255));
        nvgFill(args.vg);
        std::shared_ptr<window::Font> font = APP->window->uiFont;
        if (font) {
            NVGcolor amb = oled::amber(), dim = oled::dim();   // POLISH LOOK: light grey values, mid-grey names
            float bigFont = std::max(10.f, H * 0.27f), smallFont = std::max(7.5f, H * 0.2f);
            char bpm[24] = "120 BPM", info[32] = "STEP 1/8";
            bool run = module ? module->running : true;
            if (module) {
                if (!module->inputs[M8::CLOCK_INPUT].isConnected())
                    snprintf(bpm, sizeof bpm, "%.0f BPM", module->params[M8::BPM_PARAM].getValue());
                else if (module->clockPeriod > 0.f && module->sinceClock < 2.f)
                    snprintf(bpm, sizeof bpm, "%.1f BPM", 60.f / (module->clockPeriod * 4.f));
                else snprintf(bpm, sizeof bpm, "--- BPM");
                int len = clamp((int)module->params[M8::LEN_PARAM].getValue(), 1, 8);
                snprintf(info, sizeof info, "STEP %d/%d", module->step + 1, len);
            }
            nvgFontFaceId(args.vg, font->handle);
            nvgTextAlign(args.vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
            nvgFontSize(args.vg, bigFont);
            nvgFillColor(args.vg, amb);
            nvgText(args.vg, 5.f, H * kY0, bpm, NULL);
            // Which sound parameter the strips are on.
            char bankText[16];
            int bk = module ? module->bank() : 0;
            snprintf(bankText, sizeof bankText, "%c %s", 'A' + bk, kBankName[bk]);
            nvgFontSize(args.vg, smallFont);
            nvgTextAlign(args.vg, NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE);
            nvgFillColor(args.vg, amb);
            nvgText(args.vg, W - 5.f, H * kY0, bankText, NULL);
            // KEY | SCALE: a dim name, the value in amber (DUO's OLED)
            int key = module ? module->key() : 0, sc = module ? module->scale() : 0;
            const char* top[2] = {"KEY", "SCALE"};
            const char* v[2] = {m8seq::kKeyName[key], m8seq::kScaleName[sc]};
            const float x0[2] = {0.f, W * kSplit}, x1[2] = {W * kSplit, W};
            for (int i = 0; i < 2; i++) {
                nvgFontSize(args.vg, smallFont * 0.9f);
                nvgFillColor(args.vg, dim);
                nvgTextAlign(args.vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
                nvgText(args.vg, x0[i] + 5.f, H * kY1, top[i], NULL);
                nvgFontSize(args.vg, smallFont);
                nvgFillColor(args.vg, amb);
                nvgTextAlign(args.vg, NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE);
                nvgText(args.vg, x1[i] - 5.f, H * kY1, v[i], NULL);
            }
            nvgTextAlign(args.vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
            nvgFontSize(args.vg, smallFont);
            nvgFillColor(args.vg, dim);
            nvgText(args.vg, 5.f, H * kY2, info, NULL);
            nvgTextAlign(args.vg, NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE);
            nvgFillColor(args.vg, run ? oled::tRGBA(120, 230, 90, 255) : dim);
            nvgText(args.vg, W - 5.f, H * kY2, run ? "RUN" : "STOP", NULL);
            // the dividers round the KEY | SCALE line
            nvgBeginPath(args.vg);
            for (float y : {(kY0 + kY1) * 0.5f, (kY1 + kY2) * 0.5f}) { nvgMoveTo(args.vg, 4.f, H * y); nvgLineTo(args.vg, W - 4.f, H * y); }
            nvgMoveTo(args.vg, W * kSplit, H * (kY0 + kY1) * 0.5f + 2.f); nvgLineTo(args.vg, W * kSplit, H * (kY1 + kY2) * 0.5f - 2.f);
            nvgStrokeWidth(args.vg, 0.6f);
            nvgStrokeColor(args.vg, oled::tRGBA(255, 180, 90, 50));
            nvgStroke(args.vg);
        }
        // POLISH LOOK: no frame round the screen
    }
    // step what sits under (x, y) by d: BPM (top line, left), KEY or SCALE (middle line)
    bool stepAt(Vec pos, int d) {
        if (!module) return false;
        float W = box.size.x, H = box.size.y, y = pos.y / H;
        if (y < (kY0 + kY1) * 0.5f) {
            if (pos.x > W * 0.5f || module->inputs[M8::CLOCK_INPUT].isConnected()) return false;
            module->params[M8::BPM_PARAM].setValue(clamp(std::round(module->params[M8::BPM_PARAM].getValue()) + d, 40.f, 240.f));
            return true;
        }
        if (y > (kY1 + kY2) * 0.5f) return false;
        int id = pos.x < W * kSplit ? M8::KEY_PARAM : M8::SCALE_PARAM;
        int n = id == M8::KEY_PARAM ? 12 : m8seq::kChromatic + 1;
        module->params[id].setValue((float)(((int)module->params[id].getValue() + d + n) % n));
        return true;
    }
    void onButton(const ButtonEvent& e) override {
        if (e.action != GLFW_PRESS || (e.button != GLFW_MOUSE_BUTTON_LEFT && e.button != GLFW_MOUSE_BUTTON_RIGHT)) return;
        if (stepAt(e.pos, e.button == GLFW_MOUSE_BUTTON_LEFT ? 1 : -1)) e.consume(this);
    }
    void onHoverScroll(const HoverScrollEvent& e) override {
        if (e.scrollDelta.y == 0.f) return;
        if (stepAt(e.pos, e.scrollDelta.y > 0.f ? 1 : -1)) e.consume(this);
    }
};


struct SynTHBloKMatrix8Widget : ModuleWidget {
    // FIRE (Dec 17 2026, Nick: "apply to all MTX / 8x8 grid modules"): everything this module draws in code (pads,
    // buttons, readouts, sliders, knob rings, header line) is fire; its panel art still follows the colour theme
    void draw(const DrawArgs& args) override { NztFireMode fireMode; ModuleWidget::draw(args); }
    void drawLayer(const DrawArgs& args, int layer) override { NztFireMode fireMode; ModuleWidget::drawLayer(args, layer); }
    void onButton(const ButtonEvent& e) override {   // clicking the module hands it the JAM
        SynTHBloKMatrix8* m = getModule<SynTHBloKMatrix8>();
        if (m && e.action == GLFW_PRESS && m->jam.wasEnabled) jamown::claim(m->id);
        ModuleWidget::onButton(e);
    }
    SynTHBloKMatrix8Widget(SynTHBloKMatrix8* module) {
        setModule(module);
        setPanel(APP->window->loadSvg(asset::plugin(pluginInstance, "res/SynTHBloKMatrix8.svg")));
        addChild(songlink::RowBadge::create(box.size, module));   // the Composer row conducting it
        using namespace rack::componentlibrary;
        const float PW = 127.0f;
        (void)PW;
        addStdScrews(this);   // polish Nov 29 2026: VCV's screw spots (were 3.5 mm in from each corner)
        addNztFooter(this);
        addLightSwap(this, "res/SynTHBloKMatrix8.svg");   // LIGHT PANEL (Dec 5 2026)
        addChild(PTTitle::create("MTX-8", "JAM GROOVE SYNTH"));   // POLISH LOOK: the one-line header title (was JTitle)

        auto label = [&](float cx, float cy, const char* text) {
            JLabel* l = createWidget<JLabel>(mm2px(Vec(cx - 12.f, cy - 2.f)));
            l->box.size = mm2px(Vec(24.f, 4.f)); l->text = text;
            addChild(l);
        };

        // ---------------- left: laid out like the JAM ----------------
        // page buttons 1..8, pad grid (with its trigger outputs), strip outputs, bank buttons A..H, touch strips.
        // Every column lines up with a pad column.
        auto colX = [](int c) { return 4.9f + 7.4f * c; };
        for (int p = 0; p < 8; p++) {
            JPatBtn* pb = createWidget<JPatBtn>(mm2px(Vec(colX(p), 10.5f)));
            pb->mod = module; pb->p = p;
            pb->module = module; pb->paramId = SynTHBloKMatrix8::PATSEL_PARAM + p; pb->initParamQuantity();
            addParam(pb);
        }
        for (int r = 0; r < 8; r++)
            for (int c = 0; c < 8; c++) {
                JSPad* p = createWidget<JSPad>(mm2px(Vec(colX(c), 19.5f + 7.4f * r)));
                p->mod = module; p->r = r; p->c = c;
                p->module = module; p->paramId = SynTHBloKMatrix8::PAD_PARAM + r * 8 + c; p->initParamQuantity();
                addParam(p);
            }
        {   // RAND (POLISH LOOK: filled grey button)
            PTRandBtn* rb = createParam<PTRandBtn>(mm2px(Vec(69.6f - 3.3f, 10.5f)), module, SynTHBloKMatrix8::RAND_PARAM);
            rb->box.size = mm2px(Vec(6.6f, 6.6f));
            addParam(rb);
        }   // after pattern 8, over the OUT jacks (as FORGE / DUO)
        for (int r = 0; r < 8; r++)
            addOutput(createOutputCentered<PTJack>(mm2px(Vec(69.6f, 22.8f + 7.4f * r)), module, SynTHBloKMatrix8::TRIG_OUTPUT + r));
        for (int i = 0; i < 8; i++) {
            addOutput(createOutputCentered<PTJack>(mm2px(Vec(colX(i) + 3.3f, 81.6f)), module, SynTHBloKMatrix8::STRIP_OUTPUT + i));
            JBankSq* q = createWidget<JBankSq>(mm2px(Vec(colX(i), 85.5f)));
            q->box.size = mm2px(Vec(6.6f, 6.6f));
            q->mod = module; q->b = i;
            q->module = module; q->paramId = SynTHBloKMatrix8::BANKSEL_PARAM + i; q->initParamQuantity();
            addParam(q);
            JStrip* s = createWidget<JStrip>(mm2px(Vec(colX(i) + 0.9f, 93.5f)));
            s->box.size = mm2px(Vec(4.8f, 27.6f));   // polish: ends 121.1 (VCV screws below)
            s->mod = module; s->idx = i;
            s->module = module; s->paramId = SynTHBloKMatrix8::STRIP_PARAM + i; s->initParamQuantity();
            addParam(s);
        }

        // LOOP column beside the strips, under the OUT jacks (JAM cross pad UP / DOWN = length)
        label(69.6f, 81.6f, "LOOP");
        PTLoopArrow<SynTHBloKMatrix8>* up = createWidget<PTLoopArrow<SynTHBloKMatrix8>>(mm2px(Vec(66.1f, 85.5f)));      // level with the bank buttons
        up->box.size = mm2px(Vec(7.f, 6.6f)); up->mod = module;
            up->module = module; up->paramId = SynTHBloKMatrix8::MM_LEN_PARAM + 0; up->initParamQuantity(); up->dir = 1;
        addParam(up);
        PTLoopDisplay<SynTHBloKMatrix8>* ld = createWidget<PTLoopDisplay<SynTHBloKMatrix8>>(mm2px(Vec(66.1f, 93.5f)));  // level with the strips
        ld->box.size = mm2px(Vec(7.f, 20.8f)); ld->module = module;
        addChild(ld);
        PTLoopArrow<SynTHBloKMatrix8>* dn = createWidget<PTLoopArrow<SynTHBloKMatrix8>>(mm2px(Vec(66.1f, 115.1f)));     // level with the bottom buttons
        dn->box.size = mm2px(Vec(7.f, 6.f)); dn->mod = module;
            dn->module = module; dn->paramId = SynTHBloKMatrix8::MM_LEN_PARAM + 1; dn->initParamQuantity(); dn->dir = -1;
        addParam(dn);

        // ---------------- right: everything else ----------------
        const float RX = 78.f, RW = 45.6f, RC = RX + RW * 0.5f;
        M8MidiDisplay* md = createWidget<M8MidiDisplay>(mm2px(Vec(RX, 10.5f)));   // top level with the page buttons
        md->box.size = mm2px(Vec(RW, 18.f));
        md->in = module ? &module->midiIn : NULL;
        md->out = module ? &module->midiOut : NULL;
        addChild(md);
        JClockDisplay* cd = createWidget<JClockDisplay>(mm2px(Vec(RX, 30.5f)));   // tempo display under MIDI
        cd->box.size = mm2px(Vec(RW, 12.f)); cd->module = module;
        addChild(cd);

        // LEARN / CLEAR / RUN / RESET / range.
        struct BtnDef { const char* label; int param; bool latch, green; int jack; };
        const BtnDef defs[5] = {
            {"LEARN", SynTHBloKMatrix8::LEARN_PARAM, true, false, -1},
            {"CLEAR", SynTHBloKMatrix8::CLEAR_PARAM, false, false, -1},
            {"RUN", SynTHBloKMatrix8::RUN_PARAM, true, true, SynTHBloKMatrix8::RUN_INPUT},
            {"RESET", SynTHBloKMatrix8::RESET_PARAM, false, false, SynTHBloKMatrix8::RESET_INPUT},
            {"\xC2\xB1" "5V", SynTHBloKMatrix8::RANGE_PARAM, true, false, -1}};
        for (int i = 0; i < 5; i++) {
            PTAmberBtn<SynTHBloKMatrix8>* b = createParam<PTAmberBtn<SynTHBloKMatrix8>>(mm2px(Vec(RX + 9.3f * i, 115.1f)), module, defs[i].param);   // (polish: 117.5 -> 115.1)   // bottom, level with the strips' end
            b->box.size = mm2px(Vec(8.4f, 6.f));
            b->fontSize = 6.5f;
            b->jam = module; b->label = defs[i].label; b->latch = defs[i].latch;
            b->green = defs[i].green; b->jack = defs[i].jack;
            addParam(b);
        }

        // Sound section under the BPM display, on a 4-column grid:
        //   FILTER 2: CUTOFF RES ENV MODE / ENVELOPE: ATK DEC SUS REL / DELAY MASTER SPACE.
        auto col4 = [&](int i) { return RX + RW * (i + 0.5f) / 4.f; };
        auto smallKnob = [&](float x, float y, int param, const char* name) {
            addChild(PTTicks::create(Vec(x, y)));
            PTKnobRing<SynTHBloKMatrix8>* fr = createWidget<PTKnobRing<SynTHBloKMatrix8>>(mm2px(Vec(x - 5.5f, y - 5.5f)));
            fr->box.size = mm2px(Vec(11.f, 11.f));
            fr->module = module; fr->param = param;
            addChild(fr);
            addParam(createParamCentered<NztGK_S>(mm2px(Vec(x, y)), module, param));
            label(x, y + 7.f, name);
        };
        const int F2[4] = {SynTHBloKMatrix8::F2_CUTOFF_PARAM, SynTHBloKMatrix8::F2_RES_PARAM,
                           SynTHBloKMatrix8::F2_ENV_PARAM, SynTHBloKMatrix8::F2_MODE_PARAM};
        const char* F2N[4] = {"CUTOFF", "RES", "ENV", "MODE"};
        const int EV[4] = {SynTHBloKMatrix8::ENV_A_PARAM, SynTHBloKMatrix8::ENV_D_PARAM,
                           SynTHBloKMatrix8::ENV_S_PARAM, SynTHBloKMatrix8::ENV_R_PARAM};
        const char* EVN[4] = {"ATK", "DEC", "SUS", "REL"};
        for (int i = 0; i < 4; i++) {
            smallKnob(col4(i), 50.f, F2[i], F2N[i]);
            smallKnob(col4(i), 65.f, EV[i], EVN[i]);
        }
        smallKnob(col4(0), 85.f, SynTHBloKMatrix8::DELAY_PARAM, "DELAY");    // JAM knob on GRP
        smallKnob(col4(3), 85.f, SynTHBloKMatrix8::SPACE_PARAM, "SPACE");    // JAM knob on IN1

        // Master volume, synced with the JAM's knob (MST/CUE); its CV output is in the jack row.
        const float KY = 85.f;
        addChild(PTTicks::create(Vec(RC, KY), 19.f / 11.f));   // scaled with the ring
        PTKnobRing<SynTHBloKMatrix8>* ring = createWidgetCentered<PTKnobRing<SynTHBloKMatrix8>>(mm2px(Vec(RC, KY)));
        ring->module = module;
        addChild(ring);
        addParam(createParamCentered<NztGK_L>(mm2px(Vec(RC, KY)), module, SynTHBloKMatrix8::KNOB_PARAM));
        label(RC, KY + 12.f, "MASTER");

        // All right-panel jacks in one row just above the buttons, labels on top.
        const char* JNAME[6] = {"RUN", "RST", "CLK", "KNOB", "L", "R"};
        const int JIN[3] = {SynTHBloKMatrix8::RUN_INPUT, SynTHBloKMatrix8::RESET_INPUT, SynTHBloKMatrix8::CLOCK_INPUT};
        const int JOUT[3] = {SynTHBloKMatrix8::KNOB_OUTPUT, SynTHBloKMatrix8::AUDIO_L_OUTPUT, SynTHBloKMatrix8::AUDIO_R_OUTPUT};
        // (Nov 29 2026) audio L / R on the house output plate with one "L OUT R" caption; the other four 1 mm left to clear it
        ptOutPlate(this, RX + RW * 4.5f / 6.f - 4.475f, 100.0f, RX + RW * 5.5f / 6.f + 4.475f, 111.5f);   // POLISH LOOK: solid orange edge
        label(RX + RW * 5.f / 6.f, 102.f, "OUT");
        for (int i = 0; i < 6; i++) {
            float x = RX + RW * (i + 0.5f) / 6.f - (i < 4 ? 1.f : 0.f);
            label(x, 102.f, JNAME[i]);
            if (i < 3) addInput(createInputCentered<PTJack>(mm2px(Vec(x, 107.f)), module, JIN[i]));
            else addOutput(createOutputCentered<PTJack>(mm2px(Vec(x, 107.f)), module, JOUT[i - 3]));
        }
        oled::redirectRun(this, SynTHBloKMatrix8::RUN_PARAM, SynTHBloKMatrix8::MM_RUN_PARAM);   // RUN: a press starts / stops (MIDI-MAP too) (Dec 3 2026)
    }

    // Settings that used to be panel knobs live in the right-click menu.
    void appendContextMenu(Menu* menu) override {
        addLightMenu(menu, module);   // LIGHT PANEL (Dec 5 2026)
        SynTHBloKMatrix8* m = getModule<SynTHBloKMatrix8>();
        if (!m) return;
        menu->addChild(new MenuSeparator);
        m->ctl.appendMenu(menu);   // Controller: Auto / Maschine JAM / APC mini mk2 / Launchpad ...
        // (UI fuzzer, Nov 29 2026) the menu can outlive the module: every item looks the module up again by id
        const int64_t mid = m->id;
        auto M = [mid]() { return dynamic_cast<SynTHBloKMatrix8*>(APP->engine->getModule(mid)); };
        auto indexItem = [&](const std::string& text, int paramId, std::vector<std::string> labels) {
            menu->addChild(createIndexSubmenuItem(text, labels,
                [=]() { SynTHBloKMatrix8* mm = M(); return mm ? (size_t)(mm->params[paramId].getValue() - 1.f) : (size_t) 0; },
                [=](size_t i) { if (SynTHBloKMatrix8* mm = M()) mm->params[paramId].setValue((float)i + 1.f); }));
        };
        indexItem("Pattern length", SynTHBloKMatrix8::LEN_PARAM, {"1 step", "2 steps", "3 steps", "4 steps", "5 steps", "6 steps", "7 steps", "8 steps"});
        indexItem("JAM matrix page", SynTHBloKMatrix8::PAGE_PARAM, {"1", "2", "3", "4", "5", "6"});
        indexItem("Strip bank", SynTHBloKMatrix8::BANK_PARAM, {"A", "B", "C", "D", "E", "F", "G", "H"});
        menu->addChild(createIndexSubmenuItem("Key", std::vector<std::string>(m8seq::kKeyName, m8seq::kKeyName + 12),
            [=]() { SynTHBloKMatrix8* mm = M(); return mm ? (size_t)mm->key() : (size_t) 0; }, [=](size_t i) { if (SynTHBloKMatrix8* mm = M()) mm->params[SynTHBloKMatrix8::KEY_PARAM].setValue((float)i); }));
        menu->addChild(createIndexSubmenuItem("Scale", dynamic_cast<SwitchQuantity*>(m->paramQuantities[SynTHBloKMatrix8::SCALE_PARAM])->labels,
            [=]() { SynTHBloKMatrix8* mm = M(); return mm ? (size_t)mm->scale() : (size_t) 0; }, [=](size_t i) { if (SynTHBloKMatrix8* mm = M()) mm->params[SynTHBloKMatrix8::SCALE_PARAM].setValue((float)i); }));
        {
            ui::Slider* s = new ui::Slider;   // as on DUO: the internal tempo (CLOCK unpatched)
            s->quantity = m->paramQuantities[SynTHBloKMatrix8::BPM_PARAM];
            s->box.size.x = 220.f;
            menu->addChild(s);
        }
        menu->addChild(new MenuSeparator);
        menu->addChild(createBoolMenuItem("JAM lights match panel colours", "",
            [=]() { SynTHBloKMatrix8* mm = M(); return mm && mm->matchColors; }, [=](bool v) { if (SynTHBloKMatrix8* mm = M()) mm->matchColors = v; }));
        menu->addChild(createMenuLabel("Custom JAM LED colours (when not matching)"));
        for (int id : {SynTHBloKMatrix8::OFFC_PARAM, SynTHBloKMatrix8::ONC_PARAM, SynTHBloKMatrix8::HEADC_PARAM,
                       SynTHBloKMatrix8::HITC_PARAM, SynTHBloKMatrix8::BONC_PARAM, SynTHBloKMatrix8::BOFFC_PARAM}) {
            ui::Slider* s = new ui::Slider;
            s->quantity = m->paramQuantities[id];
            s->box.size.x = 220.f;
            menu->addChild(s);
        }
    }
};

} // namespace

Model* modelSynTHBloKMatrix8 = createModel<WithLight<SynTHBloKMatrix8>, SynTHBloKMatrix8Widget>("Matrix8");
