#include "plugin.hpp"
#include "OledUi.hpp"
#include "KnobTicks.hpp"
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "Matrix8_dsp.hpp"
#include "Matrix8_ui.hpp"
#include "JackLed.hpp"
#include "BoldFont.hpp"
#include "Matrix8_seq.hpp"
#include "JamOwner.hpp"
#include "GridPort.hpp"
#include "SongPlay.hpp"
#include "SongLink.hpp"
#include "TempoLink.hpp"
#include "NztSoftKey.hpp"
#define NZT_SOFT_KEYS
#include <thread>
#include <chrono>
namespace {

struct SynTHBloKMatrix8 : Module, songlink::Member {
    enum ParamIds { LEN_PARAM, PAT_PARAM, PAGE_PARAM, OFFC_PARAM, ONC_PARAM, HEADC_PARAM, HITC_PARAM, CLEAR_PARAM, LEARN_PARAM,
                    BANK_PARAM, RANGE_PARAM, BONC_PARAM, BOFFC_PARAM, RUN_PARAM, RESET_PARAM, KNOB_PARAM,
                    DELAY_PARAM, SPACE_PARAM,
                    F2_CUTOFF_PARAM, F2_RES_PARAM, F2_ENV_PARAM, F2_MODE_PARAM,
                    ENV_A_PARAM, ENV_D_PARAM, ENV_S_PARAM, ENV_R_PARAM,

                    RAND_PARAM, KEY_PARAM, SCALE_PARAM, BPM_PARAM,

                    PATSEL_PARAM, BANKSEL_PARAM = PATSEL_PARAM + 8, STRIP_PARAM = BANKSEL_PARAM + 8, PAD_PARAM = STRIP_PARAM + 8,
                    MM_LEN_PARAM = PAD_PARAM + 64,
                    MM_RUN_PARAM = MM_LEN_PARAM + 2,
                    NUM_PARAMS = MM_RUN_PARAM + 1 };
    enum InputIds { CLOCK_INPUT, RESET_INPUT, RUN_INPUT, NUM_INPUTS };
    enum OutputIds { TRIG_OUTPUT, STRIP_OUTPUT = TRIG_OUTPUT + 8, KNOB_OUTPUT = STRIP_OUTPUT + 8,
                     AUDIO_L_OUTPUT, AUDIO_R_OUTPUT, NUM_OUTPUTS };
    enum LightIds { NUM_LIGHTS };

    midi::InputQueue midiIn;
    midi::Output midiOut;
    gridctl::Port ctl;
    bool slowSend = false;
    jamown::Link jam;

    bool pat[8][8][8];
    float val[8][8];
    float sm[8];
    int step = -1;
    songlink::RollTimer roll;
    float rollHold = 0.125f;
    bool pendingReset = false;
    dsp::SchmittTrigger clkTrig, rstTrig, rstBtnTrig, runTrig, clrTrig, randTrig;
    dsp::BooleanTrigger patSelTrig[8], bankSelTrig[8], padTrig[64], mmLenTrig[2], mmRunTrig;
    float lastStrip[8] = {-1.f, -1.f, -1.f, -1.f, -1.f, -1.f, -1.f, -1.f};
    m8seq::IntClock intClock;
    tempolink::Link tlink;
    dsp::PulseGenerator pulse[8];

    bool running = true;
    bool runOnWas = false;
    float resetFlash = 0.f;
    float outMeter[2] = {};
    float sinceClock = 1e9f, clockPeriod = 0.f;

    bool mute[8] = {}, solo[8] = {};
    bool muteHeld = false, soloHeld = false, jamReset = false;
    int knobCC = kKnobFirstCC;
    float knobSm = 0.f;
    M8Voice voice[8] = {M8Voice(1), M8Voice(2), M8Voice(3), M8Voice(4), M8Voice(5), M8Voice(6), M8Voice(7), M8Voice(8)};
    M8Delay delay;
    M8Reverb reverb;
    float delayMix = 0.f, spaceMix = 0.f;

    int knobParam() {
        switch (knobCC) {
            case kKnobFirstCC + 1: return DELAY_PARAM;
            case kKnobFirstCC + 2: return SPACE_PARAM;
            default: return KNOB_PARAM;
        }
    }
    float master = 0.8f;

    int lastLed[kNumLed];
    bool matchColors = true;
    int ledScan = 0, lastBank = -1, lastPage = -1;
    int stripPage = 0, lastStripPage = -1;
    float tokens = 4.f, resync = 0.f;

    SynTHBloKMatrix8() {
        config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, NUM_LIGHTS);
        configButton(MM_RUN_PARAM, "Run: press to start / stop"); paramQuantities[MM_RUN_PARAM]->randomizeEnabled = false; paramQuantities[MM_RUN_PARAM]->resetEnabled = false;
        songlink::join(this, this, "MTX-8", 8, false);
        songFollowSetup(CLOCK_INPUT, RUN_PARAM, BPM_PARAM);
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

        configSwitch(SCALE_PARAM, 0.f, (float) m8seq::kChromatic, 0.f, "Scale (strip A snaps to it)", {"Minor", "Major", "Dorian", "Phrygian", "Mixolydian",
            "Harmonic minor", "Minor pentatonic", "Major pentatonic", "Phrygian dominant (Hijaz)", "Hirajoshi", "Pelog", "Bhairav", "Chromatic (off)"});
        configParam(BPM_PARAM, 40.f, 240.f, 120.f, "Internal tempo (when CLOCK is unpatched)", " BPM");

        for (int i = 0; i < 8; i++) {
            configButton(PATSEL_PARAM + i, string::f("Pattern %d", i + 1));
            configButton(BANKSEL_PARAM + i, string::f("Strip bank %c", 'A' + i));
            configParam(STRIP_PARAM + i, 0.f, 1.f, 0.f, string::f("Touch strip %d (selected bank)", i + 1), "%", 0.f, 100.f);
        }
        for (int k = 0; k < 64; k++) configButton(PAD_PARAM + k, string::f("Pad: track %d, step %d", k / 8 + 1, k % 8 + 1));
        configButton(MM_LEN_PARAM + 0, "LOOP longer"); configButton(MM_LEN_PARAM + 1, "LOOP shorter");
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

    void jamButton(int cc, int b) {
        bool down = b > 0;
        if (cc == CC_SOLO) { soloHeld = down; return; }
        if (cc == CC_MUTE) { muteHeld = down; return; }
        if (!down) return;
        switch (cc) {
            case CC_SONG: randomizeAll(); break;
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
            case CC_PLAY: if (songplay::pressPlay(songOwner.load())) break; params[RUN_PARAM].setValue(params[RUN_PARAM].getValue() > 0.5f ? 0.f : 1.f); break;
            case CC_REC: params[LEARN_PARAM].setValue(params[LEARN_PARAM].getValue() > 0.5f ? 0.f : 1.f); break;
            case CC_PREV: stepParam(PAT_PARAM, -1, 1, 8, true); break;
            case CC_NEXT: stepParam(PAT_PARAM, 1, 1, 8, true); break;
            case CC_TEMPO: jamReset = true; break;
            case CC_GRID: params[RANGE_PARAM].setValue(params[RANGE_PARAM].getValue() > 0.5f ? 0.f : 1.f); break;
        }
    }

    int curPat() { return clamp((int)params[PAT_PARAM].getValue(), 1, 8) - 1; }
    int songPatternNow() override { return curPat(); }
    int songJamLed(int idx) override { return idx >= 0 && idx < 64 ? desiredLed(idx, running) : -1; }
    void songSetPattern(int p) override { params[PAT_PARAM].setValue((float)(clamp(p, 0, 7) + 1)); }
    int curPage() { return clamp((int)params[PAGE_PARAM].getValue(), 1, 6); }
    int bank() { return clamp((int)params[BANK_PARAM].getValue(), 1, 8) - 1; }
    int padNote(int r, int c) { return std::min(127, 12 * (curPage() - 1) + 56 + c - 8 * r); }
    void togglePad(int r, int c) { bool& b = pat[curPat()][r][c]; b = !b; }

    void onReset() override { step = -1; for (float& v : lastStrip) v = -1.f; }
    int key() { return clamp((int)params[KEY_PARAM].getValue(), 0, 11); }
    int scale() { return clamp((int)params[SCALE_PARAM].getValue(), 0, m8seq::kChromatic); }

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

    ~SynTHBloKMatrix8() { tlink.leave(id); songlink::leave(this); if (jam.active) { slowSend = true; clearLeds(); } jamown::release(id); }

    int desiredLed(int idx, bool running) {
        if (idx == kKnobLed) return (int)std::round(params[knobParam()].getValue() * 127.f);
        if (idx >= 88) {
            switch (kBtnCC[idx - 88]) {
                case CC_PLAY: return songplay::light(running ? 127 : 0, songOwner.load());
                case CC_REC: return params[LEARN_PARAM].getValue() > 0.5f ? 127 : 0;
                case CC_TEMPO: return resetFlash > 0.f ? 127 : 0;
                case CC_GRID: return params[RANGE_PARAM].getValue() > 0.5f ? 127 : 0;
                case CC_SOLO: return soloHeld || anySolo() ? 127 : 0;
                case CC_MUTE: return muteHeld || anyMute() ? 127 : 0;
                default: return 127;
            }
        }
        if (matchColors && (idx < 72 || idx >= 80)) {
            if (idx < 64) {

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

            int note = btnNoteFor(cc);
            if (note >= 0 && note > padNote(0, 7)) sendNote(note, d);
        }
    }

    void process(const ProcessArgs& args) override {
        const float songG = songPoll(args.sampleTime);
        int own = jam.update(id, true);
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
                    lastLed[kKnobLed] = b;
                }
                else if (a == kKnobPushCC && b > 0) paramQuantities[knobParam()]->reset();
                else if (a >= 0 && a < 8 && b > 0) params[PAT_PARAM].setValue((float)(a + 1));
                else if (a >= 8 && a < 16 && b > 0) params[BANK_PARAM].setValue((float)(a - 8 + 1));
                else if (a >= 48 && a < 112) {

                    stripPage = (a - 48) / 8;
                    val[bank()][(a - 48) % 8] = b / 127.f;
                }
            }
        }

        if (runTrig.process(inputs[RUN_INPUT].getVoltage()))
            params[RUN_PARAM].setValue(params[RUN_PARAM].getValue() > 0.5f ? 0.f : 1.f);
        running = params[RUN_PARAM].getValue() > 0.5f;

        if (runOnWas && !running) { step = -1; pendingReset = true; roll.stop(); }
        runOnWas = running;
        bool rst = rstTrig.process(inputs[RESET_INPUT].getVoltage()) | rstBtnTrig.process(params[RESET_PARAM].getValue()) | jamReset | cwReset();
        jamReset = false;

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

        for (int i = 0; i < 8; i++) {
            if (patSelTrig[i].process(params[PATSEL_PARAM + i].getValue() > 0.5f)) params[PAT_PARAM].setValue((float)(i + 1));
            if (bankSelTrig[i].process(params[BANKSEL_PARAM + i].getValue() > 0.5f)) params[BANK_PARAM].setValue((float)(i + 1));
        }
        for (int k = 0; k < 64; k++) if (padTrig[k].process(params[PAD_PARAM + k].getValue() > 0.5f)) togglePad(k / 8, k % 8);
        if (mmRunTrig.process(params[MM_RUN_PARAM].getValue() > 0.5f)) params[RUN_PARAM].setValue(params[RUN_PARAM].getValue() > 0.5f ? 0.f : 1.f);
        for (int i = 0; i < 2; i++) if (mmLenTrig[i].process(params[MM_LEN_PARAM + i].getValue() > 0.5f)) {
            ParamQuantity* pq = paramQuantities[LEN_PARAM];
            pq->setValue((float)clamp((int)std::round(pq->getValue()) + (i == 0 ? 1 : -1), 1, (int)pq->getMaxValue()));
        }
        {
            const int b = bank();
            for (int i = 0; i < 8; i++) {
                Param& sp = params[STRIP_PARAM + i];
                if (lastStrip[i] >= 0.f && sp.getValue() != lastStrip[i]) val[b][i] = clamp(sp.getValue(), 0.f, 1.f);
                else if (sp.getValue() != val[b][i]) sp.setValue(val[b][i]);
                lastStrip[i] = sp.getValue();
            }
        }
        int rollN = 1;

        bool edge = ext ? clkTrig.process(inputs[CLOCK_INPUT].getVoltage()) : lo.clock;
        bool clk = cwClock(edge, rollN);
        bool silentStep = cwSilentStep(rollN);
        sinceClock += args.sampleTime;
        if (clk) { if (sinceClock < 4.f) clockPeriod = sinceClock; sinceClock = 0.f; }
        if (!ext) clockPeriod = 15.f / params[BPM_PARAM].getValue();
        if (cwOwned()) clockPeriod = cwPeriod.load();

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
            if (!silentStep) fire(rollHold);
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
                p[VP_PITCH] = m8seq::voiceNote(p[VP_PITCH], ky, sc) / 36.f;
                float s = voice[v].process(args.sampleRate, p, gs);
                float pl, pr;
                voice[v].pan(p[VP_PAN], pl, pr);
                l += s * pl;
                r += s * pr;
            }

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
        const float fall = std::exp(-args.sampleTime / 0.3f);
        for (int i = 0; i < 2; i++) outMeter[i] = std::max(outMeter[i] * fall, std::fabs(outputs[AUDIO_L_OUTPUT + i].getVoltage()) / 5.f);
        songMeter(outputs[AUDIO_L_OUTPUT].getVoltage(), outputs[AUDIO_R_OUTPUT].getVoltage());

        resync += args.sampleTime;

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
        json_object_set_new(r, "keyed", json_boolean(true));
        json_object_set_new(r, "in", midiIn.toJson());
        json_object_set_new(r, "out", midiOut.toJson()); ctl.toJson(r);
        return r;
    }
    void dataFromJson(json_t* r) override {
        for (float& v : lastStrip) v = -1.f;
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
        if (!json_object_get(r, "keyed")) {
            params[KEY_PARAM].setValue(0.f);
            params[SCALE_PARAM].setValue((float)m8seq::kChromatic);
        }
        if (json_t* j = json_object_get(r, "in")) midiIn.fromJson(j);
        if (json_t* j = json_object_get(r, "out")) midiOut.fromJson(j); ctl.fromJson(r);
    }
};

#include "PolishTheme.hpp"

typedef SynTHBloKMatrix8 LM;
enum { L_PAT = LM::PATSEL_PARAM, L_BANK = LM::BANKSEL_PARAM, L_STRIP = LM::STRIP_PARAM, L_PAD = LM::PAD_PARAM };
static bool mlAccent(LM*, int, bool) { return false; }
static void mlLines(LM* m, std::string& r2, std::string& l3, std::string& r3) {
    const int b = m ? m->bank() : 0;
    l3 = string::f("KEY %s %s", m8seq::kKeyName[m ? m->key() : 0], m8seq::kScaleName[m ? m->scale() : 0]);
    r3 = string::f("%c %s", 'A' + b, kBankName[b]);
}
static bool mlStep(LM* m, int row, float x, int d) {
    if (row != 3 || x > 0.55f) return false;
    const int id = x < 0.22f ? LM::KEY_PARAM : LM::SCALE_PARAM, n = id == LM::KEY_PARAM ? 12 : m8seq::kChromatic + 1;
    m->params[id].setValue((float) (((int) m->params[id].getValue() + d + n) % n));
    return true;
}
#include "MtxLook.hpp"

struct SynTHBloKMatrix8Widget : MlWidget {
    SynTHBloKMatrix8Widget(LM* m) {
        face(m, "res/NztMtx8Look.svg", "MTX-8", "JAM GROOVE SYNTH");
        addChild(songlink::RowBadge::create(box.size, m));
        left(m);
        cap(3, 0, LM::LEARN_PARAM, "LEARN", kFsGrey, true);
        cap(0, 1, LM::RANGE_PARAM, "\xC2\xB1" "5V", kFsGrey, true);
        cap(1, 1, LM::KEY_PARAM, "KEY", kFsGrey, false)->count = 12;
        cap(2, 1, LM::SCALE_PARAM, "SCALE", kFsGrey, false)->count = m8seq::kChromatic + 1;
        title(747.f, 160.4f, "FILTER");
        knob(777.f, 194.f, LM::F2_CUTOFF_PARAM, "CUTOFF", 224.5f, true, 0.9f);
        const int F[3] = {LM::F2_RES_PARAM, LM::F2_ENV_PARAM, LM::F2_MODE_PARAM}, E[4] = {LM::ENV_A_PARAM, LM::ENV_D_PARAM, LM::ENV_S_PARAM, LM::ENV_R_PARAM};
        const char* FN[3] = {"RES", "ENV", "MODE"};
        const char* EN[4] = {"ATK", "DEC", "SUS", "REL"};
        const float ev[4] = {0.1f, 0.45f, 0.3f, 0.4f};
        for (int i = 0; i < 3; i++) knob(823.f + 32.5f * i, 194.f, F[i], FN[i], 216.5f, false, i == 2 ? 0.03f : 0.1f);
        for (int i = 0; i < 4; i++) knob(764.f + 40.3f * i, 247.f, E[i], EN[i], 269.f, false, ev[i]);
        knob(770.f, 313.f, LM::DELAY_PARAM, "DELAY", 335.f, false, 0.2f);
        knob(824.5f, 313.f, LM::KNOB_PARAM, "MASTER", 343.5f, true, 0.8f);
        knob(879.f, 313.f, LM::SPACE_PARAM, "SPACE", 335.f, false, 0.25f);
        MlMeter* mt = createWidget<MlMeter>(mp(830.5f + S, 354.f));
        mt->box.size = mp(68.5f, 22.5f); mt->level = m ? m->outMeter : NULL;
        fsAddScreen(this, mt);
        dlPlate(this, mp(829.f + S, 385.f), mp(900.5f + S, 425.f));
        in(764.f, 371.f, LM::RUN_INPUT, "RUN");
        in(804.3f, 371.f, LM::RESET_INPUT, "RST");
        in(764.f, 410.f, LM::CLOCK_INPUT, "CLK");
        out(804.3f, 410.f, LM::KNOB_OUTPUT, "KNOB");
        out(844.6f, 410.f, LM::AUDIO_L_OUTPUT, "L");
        out(884.9f, 410.f, LM::AUDIO_R_OUTPUT, "R");
        name(864.75f + S, 396.5f, "OUT");
        oled::redirectRun(this, LM::RUN_PARAM, LM::MM_RUN_PARAM);
    }

    void appendContextMenu(Menu* menu) override {
        addLightMenu(menu, module);
        SynTHBloKMatrix8* m = getModule<SynTHBloKMatrix8>();
        if (!m) return;
        menu->addChild(new MenuSeparator);
        m->ctl.appendMenu(menu);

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
            ui::Slider* s = new ui::Slider;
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

}

Model* modelSynTHBloKMatrix8 = createModel<WithLight<SynTHBloKMatrix8>, SynTHBloKMatrix8Widget>("Matrix8");
