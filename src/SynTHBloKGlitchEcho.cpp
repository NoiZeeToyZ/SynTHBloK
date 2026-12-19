// GLITCH-ECHO (Nov 12 2026, docs/glitch_echo.md; paid NoiZee ToyZ, MTX FX + Loop set). A stereo, tempo-locked
// performance effect: hold a pad and the sound stutters (1/16, 1/32, both = 1/64), plays backwards, falls in pitch, stops
// like tape or chops on the grid; CRUSH and SWEEP stack on any of them. The ECHO module's echo engines follow, with
// FREEZE. AUTO plays it by itself: a chance per bar, on the 16ths and with the moves RANDROYD sets for the genre (data
// "auto"), never on a phrase's downbeat, FILLS ONLY = only in a phrase's last bar.
// Engine: src/GlitchEcho_dsp.hpp (offline test tools/glitch_echo_test.sh).
// Clock: CLOCK IN (16ths) or a CLOKWORX lane over SongLink (no cable); the BPM knob when neither. Maschine JAM: the top
// row's 8 pads are the 8 hold pads, row 2 pads 1 / 2 = FREEZE / AUTO (the last clicked JAM module owns it).
#include "plugin.hpp"
#include "SongLink.hpp"
#include "OledUi.hpp"
#include "Matrix8_ui.hpp"
#include "JamOwner.hpp"
#include "GridPort.hpp"
#include "GlitchEcho_dsp.hpp"
#include "JackLed.hpp"     // POLISH LOOK: PolishTheme.hpp builds on it (unused here)
#include "BoldFont.hpp"    // POLISH LOOK: the bold header title
#include <atomic>
#include <thread>
#include <chrono>

namespace {

static const char* const kPadName[8] = {"ROLL 1/16", "ROLL 1/32", "REVERSE", "PITCH DN", "TAPE STOP", "GATE", "CRUSH", "SWEEP"};
static const char* const kTypeName[ET_NUM] = {"CLASSIC", "DIGITAL", "DIG MOD", "ANALOG", "TAPE", "LO-FI", "DYNAMIC", "REVERSE",
                                              "PING-PONG", "SLAP", "CRYSTAL", "SPACE"};

struct GlitchEcho : Module, songlink::Member {
    enum ParamId {
        ENUMS(PAD_PARAM, 8), FREEZE_PARAM, AUTO_PARAM, AMOUNT_PARAM, PITCH_PARAM, BITS_PARAM, RATE_PARAM, SWEEP_PARAM,
        GATE_PARAM, ETIME_PARAM, FDBK_PARAM, TONE_PARAM, ETYPE_PARAM, EMIX_PARAM, CHANCE_PARAM, BPM_PARAM, MIDI_ON_PARAM,
        NUM_PARAMS
    };
    enum InputId { IN_L_INPUT, IN_R_INPUT, CLOCK_INPUT, RESET_INPUT, ENUMS(PAD_INPUT, 8), FREEZE_INPUT, AUTO_INPUT, NUM_INPUTS };
    enum OutputId { OUT_L_OUTPUT, OUT_R_OUTPUT, GLITCH_OUTPUT, CLOCK_OUTPUT, NUM_OUTPUTS };   // CLOCK_OUTPUT (Dec 18 2026): CLK OUT

    ge::Engine eng;
    ge::Params P;
    float lastSr = 0.f;
    dsp::SchmittTrigger clkTrig, rstTrig;
    dsp::PulseGenerator glitchPulse, clkPulse;   // clkPulse: CLK OUT, one per 16th (Dec 18 2026)
    int step = -1;                       // 16ths since RESET
    float since = 0.f, period = 0.125f;  // seconds since the last tick, seconds per 16th
    bool clockSeen = false;
    float clockAge = 10.f;
    // AUTO (RANDROYD sets these per genre: data "auto")
    int autoMask = 0x8888;               // the 16ths AUTO may glitch on (bit 0 = the bar's first)
    int autoMoves = 0x07;                // which pads AUTO plays (bit = pad)
    bool fillsOnly = false;
    int phrase = 8;                      // bars per phrase (its downbeat is left alone; FILLS ONLY = its last bar)
    int autoPad = -1, autoLeft = 0, autoAt = -1;   // the planned / playing AUTO move: pad, 16ths left, the 16th it starts on
    uint32_t rng = 0x2468aceu;
    float rnd01() { rng = rng * 1664525u + 1013904223u; return (rng >> 8) * (1.f / 16777216.f); }
    // JAM
    midi::InputQueue midiIn;
    midi::Output midiOut;
    gridctl::Port ctl;   // which grid controller (GridPort.hpp): JAM bytes pass straight through
    jamown::Link jam;
    bool jamPad[8] = {}, jamSlow = false;
    int lastLed[16];
    // for the display
    std::atomic<int> moveNow{0};
    // THE FEED (Nov 17 2026, Nick: "show live audio in feed and fx triggers on the feed ... life is what we are after"): the
    // last few seconds of sound as peaks, in and out, with the pad that was playing in each slice (255 = none). Written by
    // the audio thread one slice at a time, read by the screen.
    static const int kFeed = 240;
    float feedIn[kFeed] = {}, feedOut[kFeed] = {};
    uint8_t feedPad[kFeed];
    std::atomic<int> feedW{0};
    float fAccIn = 0.f, fAccOut = 0.f;
    int fN = 0;
    int key = 0;

    GlitchEcho() {
        for (int i = 0; i < kFeed; i++) feedPad[i] = 255;
        config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, 0);
        songlink::join(this, this, "GLITCH", 0, false);
        songFollowSetup(CLOCK_INPUT, -1, BPM_PARAM);   // SONG CLOCK: a COMPOSER steps / runs it while CLOCK is unpatched
        for (int i = 0; i < 8; i++) configButton(PAD_PARAM + i, std::string(kPadName[i]) + " (hold)");
        configSwitch(FREEZE_PARAM, 0.f, 1.f, 0.f, "Freeze (hold the echo)", {"Off", "On"});
        configSwitch(AUTO_PARAM, 0.f, 1.f, 0.f, "Auto (glitches by itself at CHANCE)", {"Off", "On"});
        configParam(AMOUNT_PARAM, 0.f, 1.f, 0.85f, "Amount (glitch wet)", "%", 0.f, 100.f);
        configParam(PITCH_PARAM, -24.f, 24.f, -12.f, "Pitch (PITCH DOWN's target)", " st");
        configParam(BITS_PARAM, 0.f, 1.f, 0.5f, "Bits (16 to 4)", "%", 0.f, 100.f);
        configParam(RATE_PARAM, 0.f, 1.f, 0.4f, "Rate (sample-rate cut, 1x to 32x)", "%", 0.f, 100.f);
        configParam(SWEEP_PARAM, 0.f, 1.f, 0.25f, "Sweep target (left: low-pass, right: high-pass)", "%", 0.f, 100.f);
        configSwitch(GATE_PARAM, 0.f, ge::kGateSteps - 1.f, 1.f, "Gate chop", {"1/8", "1/16", "1/32", "1/64"});
        configSwitch(ETIME_PARAM, 0.f, ge::kEchoSteps - 1.f, 4.f, "Echo time", {"1/16", "1/8 triplet", "1/8", "1/4 triplet", "1/8 dotted", "1/4", "1/4 dotted", "1/2"});
        configParam(FDBK_PARAM, 0.f, 0.95f, 0.48f, "Echo feedback", "%", 0.f, 100.f);
        configParam(TONE_PARAM, 0.f, 1.f, 0.5f, "Echo tone", "%", 0.f, 100.f);
        std::vector<std::string> types(kTypeName, kTypeName + ET_NUM);
        configSwitch(ETYPE_PARAM, 0.f, ET_NUM - 1.f, (float) ET_PINGPONG, "Echo type", types);
        configParam(EMIX_PARAM, 0.f, 1.f, 0.3f, "Echo mix", "%", 0.f, 100.f);
        configParam(CHANCE_PARAM, 0.f, 0.5f, 0.06f, "Auto chance per bar", "%", 0.f, 100.f);
        configParam(BPM_PARAM, 40.f, 240.f, 128.f, "Tempo (when nothing clocks it)", " BPM");
        configSwitch(MIDI_ON_PARAM, 0.f, 1.f, 1.f, "JAM MIDI (off = ignore the JAM, its lights dark)", {"Off", "On"});
        paramQuantities[GATE_PARAM]->snapEnabled = true;
        paramQuantities[ETIME_PARAM]->snapEnabled = true;
        paramQuantities[ETYPE_PARAM]->snapEnabled = true;
        configInput(IN_L_INPUT, "Left (or mono)");
        configInput(IN_R_INPUT, "Right");
        configInput(CLOCK_INPUT, "Clock (16th notes)");
        configInput(RESET_INPUT, "Reset");
        for (int i = 0; i < 8; i++) configInput(PAD_INPUT + i, std::string(kPadName[i]) + " gate");
        configInput(FREEZE_INPUT, "Freeze gate");
        configInput(AUTO_INPUT, "Auto chance CV (0-10 V adds up to 50 %)");
        configOutput(OUT_L_OUTPUT, "Left");
        configOutput(OUT_R_OUTPUT, "Right");
        configOutput(GLITCH_OUTPUT, "Glitch (a trigger when a move starts)");
        configOutput(CLOCK_OUTPUT, "Clock out (16th notes: the clock it is following, or its own TEMPO)");
        configBypass(IN_L_INPUT, OUT_L_OUTPUT);
        configBypass(IN_R_INPUT, OUT_R_OUTPUT);
        for (int i = 0; i < 16; i++) lastLed[i] = -1;
    }
    ~GlitchEcho() { songlink::leave(this); }

    // ---- JAM ----
    static int padNote(int r, int c) { return 56 + c - 8 * r; }
    void sendNote(int n, int v) {
        midi::Message m; m.bytes = {0x90, (uint8_t) n, (uint8_t) clamp(v, 0, 127)};
        if (jamSlow) std::this_thread::sleep_for(std::chrono::microseconds(400));
        ctl.send(midiOut, m, padNote(0, 0));
    }
    void clearLeds() { for (int i = 0; i < 16; i++) { sendNote(padNote(i / 8, i % 8), 0); lastLed[i] = -1; } }
    int desiredLed(int i, const bool held[8]) {
        if (i < 8) return held[i] ? kJamWhite : kJamBright[i];
        if (i == 8) return params[FREEZE_PARAM].getValue() > 0.5f ? kJamWhite : kJamDim[0];
        if (i == 9) return params[AUTO_PARAM].getValue() > 0.5f ? kJamWhite : kJamDim[2];
        return 0;
    }
    void onRemove(const RemoveEvent& e) override { if (jam.active) clearLeds(); jamown::release(id); }
    void onBypass(const BypassEvent& e) override { if (jam.active) clearLeds(); jamown::release(id); jam.active = false; }

    bool padHeld(int i) {
        return params[PAD_PARAM + i].getValue() > 0.5f || inputs[PAD_INPUT + i].getVoltage() > 1.f || jamPad[i] || (autoPad == i && autoLeft > 0 && autoAt < 0);
    }

    void process(const ProcessArgs& args) override {
        const float sr = args.sampleRate, dt = args.sampleTime;
        if (sr != lastSr) { eng.init(sr); lastSr = sr; }
        float songG = songPoll(dt);
        // JAM: own it -> resend all; lose it -> dark
        int own = jam.update(id, params[MIDI_ON_PARAM].getValue() > 0.5f);
        if (own > 0) for (int i = 0; i < 16; i++) lastLed[i] = -1;
        else if (own < 0) clearLeds();
        midi::Message msg;
        while (ctl.pop(midiIn, midiOut, &msg, args.frame, padNote(0, 0), jam.active)) {
            if (msg.bytes.size() < 3 || !jam.active) continue;
            int st = msg.bytes[0] & 0xf0, a = msg.bytes[1], b = msg.bytes[2];
            bool on = st == 0x90 && b > 0, off = st == 0x80 || (st == 0x90 && b == 0);
            for (int c = 0; c < 8; c++) {
                if (a == padNote(0, c)) { if (on) jamPad[c] = true; if (off) jamPad[c] = false; }
                if (a == padNote(1, c) && on && c < 2) {
                    int p = c == 0 ? FREEZE_PARAM : AUTO_PARAM;
                    params[p].setValue(params[p].getValue() > 0.5f ? 0.f : 1.f);
                }
            }
        }

        // ---- clock: CLOCK IN or a CLOKWORX lane; the BPM knob when neither has ticked for 2 s ----
        int rollN = 1;
        bool tick = cwClock(clkTrig.process(inputs[CLOCK_INPUT].getVoltage()), rollN);
        clockAge += dt;
        since += dt;
        if (rstTrig.process(inputs[RESET_INPUT].getVoltage()) | cwReset()) { step = -1; since = 0.f; autoPad = -1; autoLeft = 0; }
        if (tick) { if (since < 4.f && clockSeen) period = since; clockSeen = true; clockAge = 0.f; since = 0.f; }
        if (songFed()) period = songPeriod();
        bool internal = clockAge > 2.f && !songFed();
        if (internal) {
            period = 15.f / params[BPM_PARAM].getValue();
            if (since >= period) { since -= period; tick = true; }
        }
        if (tick) { step++; onStep(); clkPulse.trigger(1e-3f); }
        float frac = clamp(since / std::max(1e-3f, period), 0.f, 0.999f);
        float pos16 = (float) std::max(0, step) + frac;

        // ---- the move: ROLL 1/16 + 1/32 together = 1/64; otherwise the first held pad in panel order ----
        bool held[8];
        for (int i = 0; i < 8; i++) held[i] = padHeld(i);
        int mv = ge::MV_NONE;
        if (held[0] && held[1]) mv = ge::MV_ROLL64;
        else if (held[0]) mv = ge::MV_ROLL16;
        else if (held[1]) mv = ge::MV_ROLL32;
        else if (held[2]) mv = ge::MV_REVERSE;
        else if (held[3]) mv = ge::MV_PITCH;
        else if (held[4]) mv = ge::MV_TAPESTOP;
        else if (held[5]) mv = ge::MV_GATE;
        if (mv != ge::MV_NONE && eng.cur == ge::MV_NONE && eng.pending == ge::MV_NONE) glitchPulse.trigger(1e-3f);
        P.move = mv;
        P.crush = held[6];
        P.sweep = held[7];
        P.freeze = params[FREEZE_PARAM].getValue() > 0.5f || inputs[FREEZE_INPUT].getVoltage() > 1.f;
        P.amount = params[AMOUNT_PARAM].getValue();
        P.pitch = params[PITCH_PARAM].getValue();
        P.bits = params[BITS_PARAM].getValue();
        P.rate = params[RATE_PARAM].getValue();
        P.sweepTo = params[SWEEP_PARAM].getValue();
        P.gateStep = (int) std::round(params[GATE_PARAM].getValue());
        P.echoStep = (int) std::round(params[ETIME_PARAM].getValue());
        P.echoType = (int) std::round(params[ETYPE_PARAM].getValue());
        P.fb = params[FDBK_PARAM].getValue();
        P.tone = params[TONE_PARAM].getValue();
        P.echoMix = params[EMIX_PARAM].getValue();

        float inL = inputs[IN_L_INPUT].getVoltage();
        float inR = inputs[IN_R_INPUT].isConnected() ? inputs[IN_R_INPUT].getVoltage() : inL;
        float oL, oR;
        eng.process(inL, inR, P, pos16, period * sr, oL, oR);
        outputs[OUT_L_OUTPUT].setVoltage(clamp(oL * songG, -12.f, 12.f));
        outputs[OUT_R_OUTPUT].setVoltage(clamp(oR * songG, -12.f, 12.f));
        outputs[GLITCH_OUTPUT].setVoltage(glitchPulse.process(dt) ? 10.f : 0.f);
        outputs[CLOCK_OUTPUT].setVoltage(clkPulse.process(dt) ? 10.f : 0.f);
        songMeter(oL * songG, oR * songG);
        moveNow.store(eng.cur, std::memory_order_relaxed);
        {   // the feed: one slice every 1/72 s (about 3.3 s across the screen)
            fAccIn = std::max(fAccIn, std::max(std::fabs(inL), std::fabs(inR)));
            fAccOut = std::max(fAccOut, std::max(std::fabs(oL), std::fabs(oR)) * songG);
            if (++fN >= (int) (sr / 72.f)) {
                int w = feedW.load(std::memory_order_relaxed);
                uint8_t pad = 255;
                for (int i = 0; i < 8; i++) if (padHeld(i)) { pad = (uint8_t) i; break; }
                feedIn[w] = fAccIn; feedOut[w] = fAccOut; feedPad[w] = pad;
                feedW.store((w + 1) % kFeed, std::memory_order_relaxed);
                fAccIn = fAccOut = 0.f; fN = 0;
            }
        }

        // JAM lights (only what changed)
        if (jam.active)
            for (int i = 0; i < 10; i++) {
                int d = desiredLed(i, held);
                if (d != lastLed[i]) { lastLed[i] = d; sendNote(padNote(i / 8, i % 8), d); }
            }
    }

    // a new 16th: AUTO plans at the bar's start (a chance per bar), starts on the planned 16th, counts down
    void onStep() {
        int s = ((step % 16) + 16) % 16, bar = step / 16;
        if (autoPad >= 0) {
            if (autoAt >= 0 && s == autoAt) autoAt = -1;           // it plays from here
            else if (autoAt < 0 && --autoLeft <= 0) { autoPad = -1; autoLeft = 0; }
        }
        bool autoOn = params[AUTO_PARAM].getValue() > 0.5f;
        if (!autoOn || s != 0 || autoPad >= 0) return;
        int inPhrase = phrase > 0 ? bar % phrase : 0;
        if (fillsOnly && inPhrase != phrase - 1) return;
        float chance = clamp(params[CHANCE_PARAM].getValue() + inputs[AUTO_INPUT].getVoltage() * 0.05f, 0.f, 0.5f);
        if (rnd01() >= chance) return;
        int spots[16], n = 0;
        for (int i = 0; i < 16; i++) if (autoMask >> i & 1 && !(i == 0 && inPhrase == 0)) spots[n++] = i;   // never the phrase's downbeat
        int pads[8], np = 0;
        for (int i = 0; i < 8; i++) if (autoMoves >> i & 1) pads[np++] = i;
        if (!n || !np) return;
        autoPad = pads[std::min(np - 1, (int) (rnd01() * np))];
        autoAt = spots[std::min(n - 1, (int) (rnd01() * n))];
        autoLeft = 1 + (int) (rnd01() * 3.f);                       // 1-3 16ths
        if (autoAt == 0) autoAt = -1;                                // (starts now)
    }

    json_t* dataToJson() override {
        json_t* r = json_object();
        json_t* a = json_object();
        json_object_set_new(a, "mask", json_integer(autoMask));
        json_object_set_new(a, "moves", json_integer(autoMoves));
        json_object_set_new(a, "fillsOnly", json_boolean(fillsOnly));
        json_object_set_new(a, "phrase", json_integer(phrase));
        json_object_set_new(r, "auto", a);
        json_object_set_new(r, "scale", json_integer(P.scaleMask));
        json_object_set_new(r, "key", json_integer(key));
        json_object_set_new(r, "in", midiIn.toJson());
        json_object_set_new(r, "out", midiOut.toJson()); ctl.toJson(r);
        return r;
    }
    void dataFromJson(json_t* r) override {
        if (json_t* a = json_object_get(r, "auto")) {
            if (json_t* v = json_object_get(a, "mask")) autoMask = (int) json_integer_value(v) & 0xFFFF;
            if (json_t* v = json_object_get(a, "moves")) autoMoves = (int) json_integer_value(v) & 0xFF;
            if (json_t* v = json_object_get(a, "fillsOnly")) fillsOnly = json_is_true(v);
            if (json_t* v = json_object_get(a, "phrase")) phrase = clamp((int) json_integer_value(v), 1, 64);
        }
        if (json_t* v = json_object_get(r, "scale")) P.scaleMask = (int) json_integer_value(v) & 0xFFF;
        if (json_t* v = json_object_get(r, "key")) key = clamp((int) json_integer_value(v), 0, 11);
        if (json_t* j = json_object_get(r, "in")) midiIn.fromJson(j);
        if (json_t* j = json_object_get(r, "out")) midiOut.fromJson(j); ctl.fromJson(r);
    }
};

inline void geText(NVGcontext* vg, float x, float y, float size, NVGcolor c, int align, const std::string& t) {
    std::shared_ptr<window::Font> font = APP->window->uiFont;
    if (!font) return;
    nvgFontFaceId(vg, font->handle);
    nvgFontSize(vg, size);
    nvgTextLetterSpacing(vg, 0.f);
    nvgTextAlign(vg, align);
    nvgFillColor(vg, c);
    nvgText(vg, x, y, t.c_str(), NULL);
}

// POLISH LOOK (Dec 17 2026, Nick's approved mock-up GlitchEcho_polish_v1, mocks/POLISH_STANDARD.md): MTX-DRUM's look, see
// PolishTheme.hpp: one orange (#ff7a00) for lit / on things, the value arcs and the strip fills; everything else neutral
// grey; no outlines or frames. Its local `oled` namespace hides ::oled for the code after it in this file only.
#include "PolishTheme.hpp"

// the display: the move playing (big), the 16-step bar with the playhead and AUTO's 16ths, the echo, the slice waveform
struct GeDisplay : TransparentWidget {
    GlitchEcho* m = NULL;
    float liveH = 0.f;   // px: the live part's height (the rest of the screen is the menu)
    // (Nov 17 2026, Nick: "add more data to GLITCH OLED, big and boring") left: the move playing and where the song is (bar in
    // the phrase, tempo, whose clock); middle: the 8 moves as small pads in their row colours (lit = playing, bright edge =
    // AUTO may play it); right: the echo (time, type, feedback / mix / tone) and AUTO; foot: the bars of the phrase and the
    // 16 steps (AUTO's 16ths outlined, the playhead filled).
    void drawLayer(const DrawArgs& args, int layer) override {
        NztKeepDark nztKeepDark;   // (Dec 17 2026, Nick: no white screens or keys) dark-face look on a light face too
        if (layer != 1) return;
        NVGcontext* vg = args.vg;
        float W = box.size.x, H = box.size.y;
        oled::box(args, W, H);
        if (liveH > 0.f) H = liveH;   // BIG SCREEN (Dec 18 2026): the live view keeps its 24 mm; GeMenu draws under it
        int mv = m ? m->moveNow.load() : ge::MV_ROLL16;
        bool fz = m && m->P.freeze;
        std::string big = mv != ge::MV_NONE ? ge::kMoveName[mv] : fz ? std::string("FREEZE") : std::string("READY");
        geText(vg, 4.f, 11.f, 13.f, mv != ge::MV_NONE || fz ? oled::amber() : oled::amber(120), NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE, big);
        // where the song is
        int st = m ? m->step : 36, phrase = m ? std::max(1, m->phrase) : 8;
        int bar = st >= 0 ? (st / 16) % phrase : -1;
        bool ext = m ? (m->clockSeen && m->clockAge < 2.f) : true;
        float bpm = m ? (ext && m->period > 0.f ? 15.f / m->period : m->params[GlitchEcho::BPM_PARAM].getValue()) : 141.f;
        std::string pos = (bar >= 0 ? string::f("BAR %d/%d", bar + 1, phrase) : std::string("BAR -/") + std::to_string(phrase))
                        + string::f("   %d BPM   %s", (int) std::round(bpm), ext ? "CLOCK IN" : "OWN CLOCK");
        geText(vg, 4.f, 24.f, 5.5f, oled::grey(0xb8), NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE, pos);
        // the 8 moves
        static const char* const SH[8] = {"R16", "R32", "REV", "PIT", "STOP", "GATE", "CRSH", "SWP"};
        float px = W * 0.36f, pw = W * 0.068f, ph = 9.5f, py = 5.f;
        int am = m ? m->autoMoves : 0x07;
        for (int i = 0; i < 8; i++) {
            bool on = m ? m->padHeld(i) : i == 0;
            float x = px + (i % 4) * (pw + 2.f), y = py + (i / 4) * (ph + 2.f);
            // POLISH LOOK: held = filled orange, else filled grey (no row colours, no edges); AUTO's moves a light-grey name
            NztAccentOff bankOff;   // BANK COLOURS (Dec 18 2026): the tags in their glitch's colour
            NVGcolor tc = nztBankCol(i);
            nvgBeginPath(vg); nvgRoundedRect(vg, x, y, pw, ph, 1.2f);
            nvgFillColorRaw(vg, on ? nvgLerpRGBA(tc, nvgRGB(0xff, 0xff, 0xff), 0.18f) : nvgLerpRGBA(oled::offFill(), tc, 0.25f)); nvgFill(vg);
            geText(vg, x + pw * 0.5f, y + ph * 0.5f, 5.f, on ? (i < 5 ? nvgRGB(0x10, 0x10, 0x10) : nvgRGB(0xff, 0xf4, 0xe8)) : am >> i & 1 ? nztBankInk(i) : nvgTransRGBA(nztBankInk(i), 130),
                   NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, SH[i]);
            if (m && on && m->autoPad == i && m->autoLeft > 0) {   // AUTO is the one playing it (UX review: Gemini): a corner (POLISH LOOK: dark ink on the orange pad)
                nvgBeginPath(vg); nvgMoveTo(vg, x + pw - 5.f, y); nvgLineTo(vg, x + pw, y); nvgLineTo(vg, x + pw, y + 5.f); nvgClosePath(vg);
                nvgFillColor(vg, oled::ink()); nvgFill(vg);
            }
        }
        // how hard the glitch is set: the six GLITCH knobs as small bars (UX review: Gemini, "the active move's depth")
        {
            static const char* const GN[6] = {"AMT", "PIT", "BITS", "RATE", "SWP", "GATE"};
            static const int GP[6] = {GlitchEcho::AMOUNT_PARAM, GlitchEcho::PITCH_PARAM, GlitchEcho::BITS_PARAM, GlitchEcho::RATE_PARAM, GlitchEcho::SWEEP_PARAM, GlitchEcho::GATE_PARAM};
            float gx = 4.f, gw = (W - 8.f) / 6.f, gy = H - 21.5f;
            for (int i = 0; i < 6; i++) {
                float v = m ? m->paramQuantities[GP[i]]->getScaledValue() : 0.3f + 0.1f * i;
                float x = gx + i * gw;
                geText(vg, x, gy, 4.8f, oled::dim(), NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE, GN[i]);
                float bx = x + 19.f, bw2 = gw - 25.f;
                nvgBeginPath(vg); nvgRect(vg, bx, gy - 1.2f, bw2, 2.4f); nvgFillColor(vg, oled::offFill()); nvgFill(vg);   // POLISH LOOK: grey track, orange fill
                nvgBeginPath(vg); nvgRect(vg, bx, gy - 1.2f, bw2 * clamp(v, 0.f, 1.f), 2.4f); nvgFillColor(vg, oled::acc(mv != ge::MV_NONE ? 255 : 170)); nvgFill(vg);
            }
        }
        // the echo and AUTO
        std::string e1, e2;
        if (m) {
            int et = (int) std::round(m->params[GlitchEcho::ETIME_PARAM].getValue());
            int ty = (int) std::round(m->params[GlitchEcho::ETYPE_PARAM].getValue());
            e1 = string::f("ECHO %s %s", ge::kEchoName[clamp(et, 0, ge::kEchoSteps - 1)], kTypeName[clamp(ty, 0, ET_NUM - 1)]);
            auto pc = [&](int id) { return (int) std::round(m->paramQuantities[id]->getScaledValue() * 100.f); };
            e2 = string::f("FDBK %d  MIX %d  TONE %d", pc(GlitchEcho::FDBK_PARAM), pc(GlitchEcho::EMIX_PARAM), pc(GlitchEcho::TONE_PARAM));
        }
        else { e1 = "ECHO 1/8D PING-PONG"; e2 = "FDBK 40  MIX 30  TONE 50"; }
        geText(vg, W - 4.f, 7.f, 5.5f, oled::amber(), NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE, e1);
        geText(vg, W - 4.f, 15.f, 5.5f, oled::dim(), NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE, e2);
        bool autoOn = m ? m->params[GlitchEcho::AUTO_PARAM].getValue() > 0.5f : true;
        std::string au = autoOn ? string::f("AUTO %d%%%s", (int) std::round((m ? m->params[GlitchEcho::CHANCE_PARAM].getValue() : 0.06f) * 100.f),
                                            m && m->fillsOnly ? " FILLS" : "") : std::string("AUTO OFF");
        geText(vg, W - 4.f, 23.f, 5.5f, autoOn ? oled::green() : oled::dim(), NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE, au);
        // THE FEED: the sound scrolling by, newest on the right. Dim = what comes in, bright = what goes out; a slice where a
        // move played takes that move's colour, with a line where it started.
        {
            const int N = GlitchEcho::kFeed;
            float fy0 = 29.f, fy1 = H - 27.f, fc = (fy0 + fy1) * 0.5f, fh = (fy1 - fy0) * 0.5f, cwf = (W - 8.f) / N;
            nvgBeginPath(vg); nvgRect(vg, 4.f, fc - 0.25f, W - 8.f, 0.5f); nvgFillColor(vg, oled::grey(0xb4, 50)); nvgFill(vg);
            int w = m ? m->feedW.load() : 0, prevPad = 255;
            for (int k = 0; k < N; k++) {
                int idx = (w + k) % N;
                float in = m ? m->feedIn[idx] : 3.f + 3.f * std::fabs(std::sin(k * 0.21f)) * (k % 20 < 12 ? 1.f : 0.25f);
                float out = m ? m->feedOut[idx] : in * (k > 150 && k < 190 ? 1.25f : 0.9f);
                int pad = m ? m->feedPad[idx] : (k > 150 && k < 190 ? 0 : k > 60 && k < 80 ? 2 : 255);
                float x = 4.f + k * cwf;
                float ai = clamp(in / 8.f, 0.f, 1.f) * fh, ao = clamp(out / 8.f, 0.f, 1.f) * fh;
                if (ai > 0.3f) { nvgBeginPath(vg); nvgRect(vg, x, fc - ai, cwf + 0.2f, 2.f * ai); nvgFillColor(vg, oled::grey(0x9a, 77)); nvgFill(vg); }
                if (ao > 0.3f) {
                    NztAccentOff bankOff;   // BANK COLOURS (Dec 18 2026): a move's slices in its glitch's colour
                    NVGcolor c = pad < 8 ? nztBankCol(pad) : oled::amber(210);
                    nvgBeginPath(vg); nvgRect(vg, x, fc - ao, cwf + 0.2f, 2.f * ao); nvgFillColor(vg, c); nvgFill(vg);
                }
                if (pad < 8 && pad != prevPad) {   // the move starts here
                    nvgBeginPath(vg); nvgRect(vg, x, fy0, 0.9f, fy1 - fy0); nvgFillColor(vg, oled::acc()); nvgFill(vg);
                }
                prevPad = pad;
            }
        }
        // the phrase: one cell per bar (the playing bar lit, FILLS ONLY's last bar edged brighter)
        float bw = (W - 8.f) / phrase, yb = H - 14.f;
        for (int i = 0; i < phrase && phrase <= 32; i++) {
            nvgBeginPath(vg); nvgRect(vg, 4.f + i * bw + 0.6f, yb, bw - 1.2f, 2.2f);
            // POLISH LOOK: the playing bar orange, the last bar a lighter grey, the rest soft grey
            nvgFillColor(vg, i == bar ? oled::acc() : i == phrase - 1 ? nvgRGB(0x4a, 0x4a, 0x4d) : oled::offFill()); nvgFill(vg);
        }
        // the bar: 16 cells, AUTO's 16ths outlined brighter, the playhead filled
        int s16 = m ? ((m->step % 16) + 16) % 16 : 4;
        int mask = m ? m->autoMask : 0x8888;
        float cw = (W - 8.f) / 16.f, y = H - 9.f;
        for (int i = 0; i < 16; i++) {
            nvgBeginPath(vg);
            nvgRect(vg, 4.f + i * cw + 0.6f, y, cw - 1.2f, 5.f);
            // POLISH LOOK: the playhead orange, AUTO's 16ths a lighter grey, the rest soft grey (no outlines)
            nvgFillColor(vg, i == s16 ? oled::acc() : mask >> i & 1 ? nvgRGB(0x4a, 0x4a, 0x4d) : oled::offFill()); nvgFill(vg);
        }
    }
};

// THE MENU (Dec 18 2026, Nick: "a bigger OLED ... a click-through menu ... user-friendly and non-cluttered"): under the live
// view, three tabs (GLITCH | AUTO | ECHO, as the keys under the pads) and one line per setting: its name, then < value >.
// Click the arrows (or scroll on a line) to step it; right-click a line for the exact value. The GLITCH lines follow the pads.
namespace gem {
enum Kind { SW, LIST, INT, FILLS, PHRASE, PADS };
struct Row { const char* name; int param; Kind kind; std::vector<float> steps; };
static const std::vector<Row>& page(int p) {
    typedef GlitchEcho G;
    static const std::vector<Row> glitch = {
        {"AMOUNT", G::AMOUNT_PARAM, LIST, {0.f, 0.1f, 0.25f, 0.4f, 0.5f, 0.6f, 0.75f, 0.85f, 1.f}},
        {"PITCH DN", G::PITCH_PARAM, LIST, {-24.f, -19.f, -17.f, -12.f, -7.f, -5.f, -3.f, -2.f, -1.f, 1.f, 2.f, 3.f, 5.f, 7.f, 12.f, 19.f, 24.f}},
        {"GATE", G::GATE_PARAM, SW, {}},
        {"CRUSH BITS", G::BITS_PARAM, LIST, {0.f, 2.f / 12.f, 4.f / 12.f, 6.f / 12.f, 8.f / 12.f, 10.f / 12.f, 11.f / 12.f, 1.f}},
        {"CRUSH RATE", G::RATE_PARAM, LIST, {0.f, 0.2f, 0.4f, 0.6f, 0.8f, 1.f}},
        {"SWEEP", G::SWEEP_PARAM, LIST, {0.f, 0.125f, 0.25f, 0.375f, 0.5f, 0.625f, 0.75f, 0.875f, 1.f}}};
    static const std::vector<Row> autoP = {
        {"AUTO", G::AUTO_PARAM, SW, {}},
        {"CHANCE", G::CHANCE_PARAM, LIST, {0.f, 0.02f, 0.04f, 0.06f, 0.1f, 0.15f, 0.2f, 0.3f, 0.4f, 0.5f}},
        {"AUTO PADS", -1, PADS, {}},
        {"FILLS ONLY", -1, FILLS, {}},
        {"PHRASE", -1, PHRASE, {}},
        {"JAM MIDI", G::MIDI_ON_PARAM, SW, {}}};
    static const std::vector<Row> echo = {
        {"TIME", G::ETIME_PARAM, SW, {}},
        {"TYPE", G::ETYPE_PARAM, SW, {}},
        {"FEEDBACK", G::FDBK_PARAM, LIST, {0.f, 0.15f, 0.3f, 0.4f, 0.48f, 0.6f, 0.7f, 0.8f, 0.9f, 0.95f}},
        {"TONE", G::TONE_PARAM, LIST, {0.f, 0.15f, 0.3f, 0.4f, 0.5f, 0.6f, 0.7f, 0.85f, 1.f}},
        {"MIX", G::EMIX_PARAM, LIST, {0.f, 0.1f, 0.2f, 0.3f, 0.4f, 0.5f, 0.6f, 0.75f, 0.9f, 1.f}},
        {"TEMPO", G::BPM_PARAM, INT, {}}};
    return p == 0 ? glitch : p == 1 ? autoP : echo;
}
inline std::string upper(std::string s) { for (char& ch : s) ch = (char) std::toupper((unsigned char) ch); return s; }
static std::string show(GlitchEcho* m, const Row& r) {
    typedef GlitchEcho G;
    if (r.kind == PADS) return "";
    if (r.kind == FILLS) return m ? (m->fillsOnly ? "ON" : "OFF") : "OFF";
    if (r.kind == PHRASE) return string::f("%d BARS", m ? m->phrase : 8);
    if (!m) {   // the browser's picture
        static const char* pv[3][6] = {{"85 %", "-12 st", "1/16", "10 bit", "4x", "LP 50"}, {"ON", "6 % / BAR", "OFF", "8 BARS", "OFF", "ON"},
                                       {"1/8 DOTTED", "PING-PONG", "48 %", "50 %", "30 %", "128 BPM"}};
        (void) pv;
        return "";
    }
    ParamQuantity* q = m->paramQuantities[r.param];
    float v = q->getValue();
    switch (r.param) {
        case G::AMOUNT_PARAM: case G::FDBK_PARAM: case G::TONE_PARAM: case G::EMIX_PARAM:
            return string::f("%d %%", (int) std::round(v * 100.f));
        case G::PITCH_PARAM: return string::f("%+d st", (int) std::round(v));
        case G::BITS_PARAM: return string::f("%d bit", (int) std::round(16.f - 12.f * v));
        case G::RATE_PARAM: return string::f("%dx", (int) std::round(std::pow(2.f, 5.f * v)));
        case G::SWEEP_PARAM: {
            int a = (int) std::round(std::fabs(v - 0.5f) * 200.f);
            return a == 0 ? std::string("OPEN") : string::f(v < 0.5f ? "LP %d" : "HP %d", a);
        }
        case G::CHANCE_PARAM: return string::f("%d %% / BAR", (int) std::round(v * 100.f));
        case G::BPM_PARAM: return string::f("%d BPM", (int) std::round(v));
        default: return upper(q->getDisplayValueString());
    }
}
static void step(GlitchEcho* m, const Row& r, int dir) {
    if (!m) return;
    if (r.kind == PADS) return;
    if (r.kind == FILLS) { m->fillsOnly = !m->fillsOnly; return; }
    if (r.kind == PHRASE) {
        static const int ph[4] = {4, 8, 16, 32};
        int i = 0;
        while (i < 3 && ph[i] < m->phrase) i++;
        m->phrase = ph[clamp(i + dir, 0, 3)];
        return;
    }
    ParamQuantity* q = m->paramQuantities[r.param];
    float v = q->getValue();
    if (r.kind == SW || r.kind == INT) { q->setValue(clamp(std::round(v) + dir, q->getMinValue(), q->getMaxValue())); return; }
    const std::vector<float>& s = r.steps;
    float nv = v;
    if (dir > 0) { for (float x : s) if (x > v + 1e-4f) { nv = x; break; } }
    else { for (int i = (int) s.size() - 1; i >= 0; i--) if (s[i] < v - 1e-4f) { nv = s[i]; break; } }
    q->setValue(clamp(nv, q->getMinValue(), q->getMaxValue()));
}
}  // namespace gem

struct GeMenu : OpaqueWidget {
    GlitchEcho* m = NULL;
    int page = 0, sel[3] = {1, 1, 1};
    static constexpr float kTabH = 3.8f, kTop = 5.4f, kRowH = 3.8f, kPadsX0 = 36.f, kPadsDX = 4.f;
    void draw(const DrawArgs& args) override {}
    void drawLayer(const DrawArgs& args, int layer) override {
        OpaqueWidget::drawLayer(args, layer);
        if (layer != 1) return;
        NztKeepDark nztKeepDark;
        NVGcontext* vg = args.vg;
        float W = box.size.x;
        nvgBeginPath(vg); nvgRect(vg, mm2px(1.f), 0.f, W - mm2px(2.f), 0.6f); nvgFillColor(vg, oled::grey(0xb4, 40)); nvgFill(vg);
        static const char* const TN[3] = {"GLITCH", "AUTO", "ECHO"};
        float tw = (W - mm2px(4.f)) / 3.f;
        for (int i = 0; i < 3; i++) {
            float x = mm2px(2.f) + i * tw;
            bool on = i == page;
            NVGcolor col = i == 1 ? oled::green() : oled::acc();
            nvgBeginPath(vg); nvgRoundedRect(vg, x + 1.f, mm2px(1.f), tw - 2.f, mm2px(kTabH - 0.6f), 1.5f);
            nvgFillColorRaw(vg, on ? col : oled::offFill()); nvgFill(vg);
            geText(vg, x + tw * 0.5f, mm2px(1.f + (kTabH - 0.6f) * 0.5f), 6.f, on ? oled::ink() : oled::grey(0x9a), NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, TN[i]);
        }
        const std::vector<gem::Row>& rows = gem::page(page);
        for (int i = 0; i < (int) rows.size(); i++) {
            float y = mm2px(kTop + i * kRowH), h = mm2px(kRowH), yc = y + h * 0.5f;
            bool s = i == sel[page];
            if (s) { nvgBeginPath(vg); nvgRoundedRect(vg, mm2px(1.f), y + 0.5f, W - mm2px(2.f), h - 1.f, 1.5f); nvgFillColorRaw(vg, nvgRGB(0x2a, 0x1c, 0x0e)); nvgFill(vg); }
            geText(vg, mm2px(3.f), yc, 6.f, s ? oled::grey(0xe6) : oled::grey(0x96), NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE, rows[i].name);
            if (rows[i].kind == gem::PADS) {   // AUTO PADS (Dec 18 2026, Nick: the mute belongs in the list): lit = AUTO plays it
                for (int k = 0; k < 8; k++) {
                    bool am = m ? (m->autoMoves >> k & 1) != 0 : (k != 3 && k != 6);
                    float bx = W - mm2px(kPadsX0) + k * mm2px(kPadsDX);
                    nvgBeginPath(vg); nvgRoundedRect(vg, bx, y + mm2px(0.6f), mm2px(kPadsDX - 0.5f), h - mm2px(1.2f), 1.5f);
                    nvgFillColorRaw(vg, am ? nztBankCol(k) : nztBankCol(k, 50)); nvgFill(vg);
                    geText(vg, bx + mm2px(kPadsDX - 0.5f) * 0.5f, yc, 5.5f, am ? nvgRGB(0x14, 0x14, 0x14) : oled::grey(0x70), NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, string::f("%d", k + 1).c_str());
                }
                nvgBeginPath(vg); nvgRect(vg, mm2px(2.f), y + h - 0.5f, W - mm2px(4.f), 0.5f); nvgFillColor(vg, oled::grey(0xb4, 18)); nvgFill(vg);
                continue;
            }
            std::string v = gem::show(m, rows[i]);
            if (!m) {
                static const char* pv[3][6] = {{"85 %", "-12 st", "1/16", "10 bit", "4x", "LP 50"}, {"ON", "6 % / BAR", "", "OFF", "8 BARS", "ON"},
                                               {"1/8 DOTTED", "PING-PONG", "48 %", "50 %", "30 %", "128 BPM"}};
                v = pv[page][i];
            }
            geText(vg, W - mm2px(13.f), yc, 6.5f, oled::amber(), NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE, v);
            NVGcolor ar = s ? oled::acc() : oled::grey(0x5a);
            geText(vg, W - mm2px(31.f), yc, 6.f, ar, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, "\xe2\x97\x80");
            geText(vg, W - mm2px(8.5f), yc, 6.f, ar, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, "\xe2\x96\xb6");
            nvgBeginPath(vg); nvgRect(vg, mm2px(2.f), y + h - 0.5f, W - mm2px(4.f), 0.5f); nvgFillColor(vg, oled::grey(0xb4, 18)); nvgFill(vg);
        }
    }
    int rowAt(Vec p) {
        float y = p.y / mm2px(1.f) - kTop;
        if (y < 0.f) return -1;
        int i = (int) (y / kRowH);
        return i < (int) gem::page(page).size() ? i : -1;
    }
    void onButton(const ButtonEvent& e) override {
        if (e.action != GLFW_PRESS) return;
        float W = box.size.x, xm = e.pos.x / mm2px(1.f), Wm = W / mm2px(1.f);
        if (e.pos.y < mm2px(kTop - 0.4f)) {   // a tab
            if (e.button == GLFW_MOUSE_BUTTON_LEFT) page = clamp((int) ((e.pos.x - mm2px(2.f)) / ((W - mm2px(4.f)) / 3.f)), 0, 2);
            e.consume(this);
            return;
        }
        int r = rowAt(e.pos);
        if (r < 0) return;
        sel[page] = r;
        const gem::Row& row = gem::page(page)[r];
        if (e.button == GLFW_MOUSE_BUTTON_LEFT && row.kind == gem::PADS) {
            int k = (int) std::floor((xm - (Wm - kPadsX0)) / kPadsDX);
            if (m && k >= 0 && k < 8) m->autoMoves ^= 1 << k;
        } else if (e.button == GLFW_MOUSE_BUTTON_LEFT) {
            if (xm >= Wm - 35.f && xm < Wm - 26.f) gem::step(m, row, -1);
            else if (xm >= Wm - 26.f) gem::step(m, row, +1);
        } else if (e.button == GLFW_MOUSE_BUTTON_RIGHT && m && row.param >= 0) {   // the exact value
            ui::Menu* menu = createMenu();
            menu->addChild(createMenuLabel(row.name));
            ui::Slider* sl = new ui::Slider;
            sl->quantity = m->paramQuantities[row.param];
            sl->box.size.x = 220.f;
            menu->addChild(sl);
        }
        e.consume(this);
    }
    void onHoverScroll(const HoverScrollEvent& e) override {
        int r = rowAt(e.pos);
        if (r < 0 || e.scrollDelta.y == 0.f) { OpaqueWidget::onHoverScroll(e); return; }
        sel[page] = r;
        gem::step(m, gem::page(page)[r], e.scrollDelta.y > 0.f ? 1 : -1);
        e.consume(this);
    }
};

// a hold pad in its row colour (yellow -> red), lit while held (pad, gate, JAM or AUTO)
struct GePad : app::ParamWidget {
    GlitchEcho* m = NULL;
    int idx = 0;
    void drawLayer(const DrawArgs& args, int layer) override {
        NztKeepDark nztKeepDark;   // (Dec 17 2026, Nick: no white screens or keys) dark-face look on a light face too
        ParamWidget::drawLayer(args, layer);
        if (layer != 1) return;
        bool on = m ? m->padHeld(idx) : idx == 0;
        float W = box.size.x, H = box.size.y;
        // POLISH LOOK: idle = filled soft grey with a light-grey name, held = filled orange with dark ink (no row colours,
        // edges or glow)
        // BANK COLOURS (Dec 18 2026, Nick): each glitch its own colour (yellow .. deep red), softly lit, held bright with a glow
        NztAccentOff bankOff;
        NVGcolor col = nztBankCol(idx);
        if (on) nztPadGlow(args.vg, box.size, col);
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 0.f, 0.f, W, H, 1.6f);
        nvgFillColorRaw(args.vg, on ? nvgLerpRGBA(col, nvgRGB(0xff, 0xff, 0xff), 0.18f) : nvgLerpRGBA(oled::idle(), col, 0.28f));
        nvgFill(args.vg);
        geText(args.vg, W * 0.5f, H * 0.5f, 7.f, on ? (idx < 5 ? nvgRGB(0x10, 0x10, 0x10) : nvgRGB(0xff, 0xf4, 0xe8)) : nztBankInk(idx), NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, kPadName[idx]);
    }

    void onButton(const ButtonEvent& e) override {
        if (e.button == GLFW_MOUSE_BUTTON_LEFT && e.action == GLFW_PRESS) {
            if (module && getParamQuantity() && e.button == GLFW_MOUSE_BUTTON_LEFT) APP->scene->rack->setTouchedParam(this);   // MIDI-MAP learn (Dec 3 2026)
            if (ParamQuantity* pq = getParamQuantity()) pq->setValue(1.f);
            e.consume(this);
            return;
        }
        ParamWidget::onButton(e);
    }
    void onDragStart(const DragStartEvent& e) override {}
    void onDragEnd(const DragEndEvent& e) override {
        if (e.button == GLFW_MOUSE_BUTTON_LEFT) if (ParamQuantity* pq = getParamQuantity()) pq->setValue(0.f);
    }
};

// THE NOIZEE DRESS (Nov 17 2026, Nick: "needs to stand out a bit more, staying in theme" / "isn't really in theme"): the lit
// knob ring the MTX modules wear (MTX-ECHO's EchoRing): a dim track, an orange arc up to the knob's value.
struct GeRing : TransparentWidget {
    Module* module = NULL;
    int param = 0;
    float width = 1.8f;
    bool fire = false;   // (POLISH LOOK: unused; every ring is the plain orange value arc)
    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer != 1) return;
        NVGcontext* vg = args.vg;
        float v = module ? module->paramQuantities[param]->getScaledValue() : 0.55f;
        float cx = box.size.x * 0.5f, cy = box.size.y * 0.5f, rr = box.size.x * 0.5f - width * 0.8f;
        float a0 = M_PI * 0.75f, a1 = M_PI * 2.25f;
        nvgBeginPath(vg); nvgArc(vg, cx, cy, rr, a0, a1, NVG_CW);
        nvgStrokeColor(vg, oled::grey(0xb4, 40)); nvgStrokeWidth(vg, width); nvgStroke(vg);   // POLISH LOOK: neutral track
        if (v > 0.001f) {
            nvgBeginPath(vg); nvgArc(vg, cx, cy, rr, a0, a0 + (a1 - a0) * v, NVG_CW);
            nvgStrokeColor(vg, oled::acc(235)); nvgStrokeWidth(vg, width); nvgStroke(vg);
        }
    }
};
// POLISH LOOK: the face below follows the light panel again (PolishTheme.hpp turned the map off for the screens above)
#define nvgFillColor(vg, c) nztFillColorMapped(vg, c)
#define nvgStrokeColor(vg, c) nztStrokeColorMapped(vg, c)
// POLISH LOOK: the house output plate (addOutPlate's lift) with PTOutPlate's solid orange edge
static PTOutPlate* ptLiftPlate(app::ModuleWidget* mw, float x0, float y0, float x1, float y1, int lift) {
    PTOutPlate* p = createWidget<PTOutPlate>(mm2px(Vec(x0, y0)));
    p->lift = lift;
    p->box.size = mm2px(Vec(x1 - x0, y1 - y0));
    mw->addChild(p);
    return p;
}
// a section plate, as on MTX-ECHO: a darker inset (POLISH LOOK: its warm edge dropped)
static void gePlate(NVGcontext* vg, float x, float y, float w, float h) {
    nvgBeginPath(vg); nvgRoundedRect(vg, x, y, w, h, mm2px(1.f));
    nvgFillColor(vg, nvgRGB(0x0e, 0x0e, 0x0e)); nvgFill(vg);
}

static const float PW = 101.6f;   // 20 HP (Dec 12 2026, Nick: "GLITCH ECHO narrower"; was 28 HP = 142.24 mm)
static const float KX0 = 13.f, KDX = 15.1f;          // knob columns (were 14 / 22.8)
static const float JX0 = 7.5f, JDX = 11.f;            // jack columns (were 9 / 15.5)
static const float OX[3] = {PW - 9.24f - 10.f, PW - 9.24f, PW - 9.24f - 20.f};
// BIG SCREEN LAYOUT (Dec 18 2026): the screen 52.5 mm tall, the pads + keys under it, two rows of 9 jacks on one grid
static const float kGeScreenH = 52.5f, kGePadY = 65.2f, kGeJY1 = 100.4f, kGeJY2 = 116.f;
inline float geGX(int i) { return 8.8f + i * (PW - 17.6f) / 8.f; }   // OUT L, OUT R, GLITCH: 10 mm apart (Dec 12 2026, Nick: GLITCH to the left of the audio outs)

struct GlitchEchoWidget : ModuleWidget {
    GlitchEchoWidget(GlitchEcho* module) {
        setModule(module);
        addLightSwap(this, "");   // LIGHT PANEL (Dec 5 2026)
        box.size = Vec(mm2px(PW), RACK_GRID_HEIGHT);
        addStdScrews(this);   // polish Nov 29 2026: VCV's screw spots (were 3.5 mm in from each corner)
        addNztFooter(this);
        addChild(PTTitle::create("GLITCH-ECHO", "GLITCH \xc2\xb7 ECHO"));   // POLISH LOOK: the one-line header title
        // BIG SCREEN (Dec 18 2026, Nick): the live view (24 mm, as before) with the menu under it, 52.5 mm in all
        GeDisplay* d = new GeDisplay;
        d->m = module;
        d->box.pos = mm2px(Vec(5.f, 10.5f));
        d->box.size = mm2px(Vec(PW - 10.f, kGeScreenH));
        d->liveH = mm2px(24.f);
        addChild(d);
        GeMenu* gm = createWidget<GeMenu>(mm2px(Vec(5.f, 10.5f + 24.f)));
        gm->box.size = mm2px(Vec(PW - 10.f, kGeScreenH - 24.f));
        gm->m = module;
        addChild(gm);
        // 8 hold pads, 2 rows of 4 (the corner light: AUTO may play it)
        float pw = (PW - 10.f - 3.f * 2.f) / 4.f;
        for (int i = 0; i < 8; i++) {
            GePad* p = createParam<GePad>(mm2px(Vec(5.f + (i % 4) * (pw + 2.f), kGePadY + (i / 4) * 7.f)), module, GlitchEcho::PAD_PARAM + i);
            p->box.size = mm2px(Vec(pw, 6.f));
            p->m = module; p->idx = i;
            addParam(p);
        }
        // latches: FREEZE, AUTO, MIDI (under the AUTO tab's column: AUTO in the middle)
        const int LP[3] = {GlitchEcho::FREEZE_PARAM, GlitchEcho::AUTO_PARAM, GlitchEcho::MIDI_ON_PARAM};
        const char* LN[3] = {"FREEZE", "AUTO", "JAM"};
        const float lw = (PW - 10.f - 2.f * 2.f) / 3.f;
        for (int i = 0; i < 3; i++) {
            oled::Cell* c = createParam<oled::Cell>(mm2px(Vec(5.f + i * (lw + 2.f), kGePadY + 14.4f)), module, LP[i]);
            c->box.size = mm2px(Vec(lw, oled::kCellH));
            c->module = module; c->latch = true; c->label = LN[i]; c->fontSize = 6.5f;
            if (i == 0) c->jack = GlitchEcho::FREEZE_INPUT;
            addParam(c);
        }
        // JACKS (Dec 18 2026, Nick: two rows, the same number of jacks, spaced equally): one grid of 9 columns.
        // Top: the 8 pad gates + CLK OUT. Bottom: IN L, IN R, CLOCK, RESET, FREEZE, AUTO | GLITCH, OUT L, OUT R.
        ptLiftPlate(this, geGX(8) - 4.775f, kGeJY1 - 7.6f, geGX(8) + 4.775f, kGeJY1 + 4.8f, 0x21 - 0x0e);
        ptLiftPlate(this, geGX(6) - 4.775f, kGeJY2 - 7.6f, geGX(8) + 4.775f, kGeJY2 + 4.8f, 0x21 - 0x0e);
        for (int i = 0; i < 8; i++) addInput(createInputCentered<SmallJack>(mm2px(Vec(geGX(i), kGeJY1)), module, GlitchEcho::PAD_INPUT + i));
        addOutput(createOutputCentered<SmallJack>(mm2px(Vec(geGX(8), kGeJY1)), module, GlitchEcho::CLOCK_OUTPUT));
        const int J1[6] = {GlitchEcho::IN_L_INPUT, GlitchEcho::IN_R_INPUT, GlitchEcho::CLOCK_INPUT, GlitchEcho::RESET_INPUT, GlitchEcho::FREEZE_INPUT, GlitchEcho::AUTO_INPUT};
        for (int i = 0; i < 6; i++) addInput(createInputCentered<SmallJack>(mm2px(Vec(geGX(i), kGeJY2)), module, J1[i]));
        const int O1[3] = {GlitchEcho::GLITCH_OUTPUT, GlitchEcho::OUT_L_OUTPUT, GlitchEcho::OUT_R_OUTPUT};
        for (int i = 0; i < 3; i++) addOutput(createOutputCentered<SmallJack>(mm2px(Vec(geGX(6 + i), kGeJY2)), module, O1[i]));
        if (module) addChild(songlink::RowBadge::create(box.size, module));
    }
    void onButton(const ButtonEvent& e) override {   // a click on the module takes the JAM (as on the other MTX modules)
        GlitchEcho* m = dynamic_cast<GlitchEcho*>(module);
        if (m && e.action == GLFW_PRESS && m->jam.wasEnabled) jamown::claim(m->id);
        ModuleWidget::onButton(e);
    }
    void appendContextMenu(Menu* menu) override {
        addLightMenu(menu, module);   // LIGHT PANEL (Dec 5 2026)
        GlitchEcho* m = dynamic_cast<GlitchEcho*>(module);
        if (!m) return;
        menu->addChild(new MenuSeparator);
        m->ctl.appendMenu(menu);   // Controller: Auto / Maschine JAM / APC mini mk2 / Launchpad ...
        menu->addChild(createMenuLabel("AUTO"));
        menu->addChild(createBoolPtrMenuItem("Fills only (a phrase's last bar)", "", &m->fillsOnly));
        menu->addChild(createSubmenuItem("Phrase length", string::f("%d bars", m->phrase), [=](Menu* sub) {
            for (int b : {4, 8, 16, 32}) sub->addChild(createCheckMenuItem(string::f("%d bars", b), "", [=]() { return m->phrase == b; }, [=]() { m->phrase = b; }));
        }));
        menu->addChild(createSubmenuItem("Moves AUTO plays", "", [=](Menu* sub) {
            for (int i = 0; i < 8; i++)
                sub->addChild(createCheckMenuItem(kPadName[i], "", [=]() { return (m->autoMoves >> i & 1) != 0; }, [=]() { m->autoMoves ^= 1 << i; }));
        }));
        menu->addChild(createSubmenuItem("16ths AUTO may glitch on", "", [=](Menu* sub) {
            for (int i = 0; i < 16; i++)
                sub->addChild(createCheckMenuItem(string::f("%d", i + 1), "", [=]() { return (m->autoMask >> i & 1) != 0; }, [=]() { m->autoMask ^= 1 << i; }));
        }));
        menu->addChild(new MenuSeparator);
        menu->addChild(createMenuLabel("JAM"));
        menu->addChild(createMenuItem("MIDI IN port (the JAM)...", "", [=]() { oled::midiMenu(&m->midiIn, "MIDI IN port"); }));
        menu->addChild(createMenuItem("MIDI OUT port (its lights)...", "", [=]() { oled::midiMenu(&m->midiOut, "MIDI OUT port"); }));
    }
    void draw(const DrawArgs& args) override {
        NztLightScope nztScope(this);   // LIGHT PANEL: this face's grey / white parts follow the light face
        NVGcontext* vg = args.vg;
        float w = box.size.x, h = box.size.y;
        nvgBeginPath(vg); nvgRect(vg, 0, 0, w, h); nvgFillColorRaw(vg, nztFace(nvgRGB(0x0e, 0x0e, 0x0e), nvgRGB(0x26, 0x26, 0x26))); nvgFill(vg);   // DARK FACE (Dec 12 2026): flat, the shaded #2b2b2b faces' mid tone   // (Nov 29 2026) flat face, as the SVG panels
        nvgBeginPath(vg); nvgRect(vg, 0, mm2px(7.f) - 0.45f, w, 0.9f); nvgFillColor(vg, nvgRGBA(255, 122, 0, 190)); nvgFill(vg);
        float ci = mm2px(2.5f);
        nvgBeginPath(vg); nvgRoundedRect(vg, ci, mm2px(9.f), w - 2.f * ci, mm2px(113.f), mm2px(1.2f));
        nvgFillColor(vg, nvgRGB(0x14, 0x14, 0x14)); nvgFill(vg);   // POLISH LOOK: the card's frame dropped
        const NVGcolor lab = nvgRGB(0xb0, 0xb0, 0xb0), dim = nvgRGB(0x80, 0x80, 0x80);
        // (POLISH LOOK: the title is PTTitle, a child)
        // section plates: the pads + keys, the jacks (BIG SCREEN, Dec 18 2026: no knob plates)
        gePlate(vg, mm2px(3.6f), mm2px(kGePadY - 1.4f), w - mm2px(7.2f), mm2px(14.4f + oled::kCellH + 2.8f));
        gePlate(vg, mm2px(3.6f), mm2px(kGeJY1 - 8.6f), w - mm2px(7.2f), mm2px(kGeJY2 - kGeJY1 + 14.2f));
        for (int i = 0; i < 8; i++) geText(vg, mm2px(geGX(i)), mm2px(kGeJY1 - 4.8f), 5.f, lab, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, kPadName[i]);
        geText(vg, mm2px(geGX(8)), mm2px(kGeJY1 - 4.8f), 5.5f, nvgRGB(255, 255, 255), NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, "CLK OUT");
        const char* J2[9] = {"IN L", "IN R", "CLOCK", "RESET", "FREEZE", "AUTO", "GLITCH", "L OUT", "R OUT"};
        for (int i = 0; i < 9; i++) geText(vg, mm2px(geGX(i)), mm2px(kGeJY2 - 4.8f), 6.f, i >= 6 ? nvgRGB(255, 255, 255) : lab, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, J2[i]);
        (void) dim;
        // (Dec 7 2026, Nick: "remove label") the "PAD GATES" caption right of the pad-gate jacks is gone
        ModuleWidget::draw(args);
    }
};

}  // namespace

Model* modelSynTHBloKGlitchEcho = createModel<WithLight<GlitchEcho>, GlitchEchoWidget>("GlitchEcho");
