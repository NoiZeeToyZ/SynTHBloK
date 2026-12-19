// CLOKWORX (Nov 11 2026): the clock utility for the MTX chain. It runs up to 8 devices at their own time patterns
// without touching their patterns. One master clock (CLOCK IN, 16ths; or the BPM knob) feeds 8 lanes. Each lane has:
//   RATE   /4 /3 /2 DOT(2/3) 3/4 x1 4/3 TRIP(3/2) x2 x3 x4, phase-locked to the master clock
//   SWING  50-75 % on every second tick
//   LEN    polymeter: the lane restarts its device every N ticks (OFF, 1-16)
//   ROLL   8 step cells, HITS (2-4) and CHANCE: a TRUE ROLL replays that step N times and the sequence does not move
//          on. FILL (button or gate) rolls every lane whose F is lit while held: a build into the next section.
//   AUTO FILL  the same on the last 1-8 16ths of every 1-16 bars (counted from RESET: RANDROYD lands it on the
//          Composer's cycle end; its DRUM lane alone has F lit)
// Devices: a lane picks an MTX module over SongLink (no cables; click the lane name). CLOKWORX's ticks then replace
// that module's own clock (songlink::Member::cwClock). Each lane also has jacks: CLK (a trigger per tick) and ROLL
// (a trigger on each extra roll hit), for any module, ours or not.
#include "plugin.hpp"
#include "SongLink.hpp"
#include "OledUi.hpp"
#include "Matrix8_ui.hpp"   // POLISH LOOK: PolishTheme.hpp builds on its parts
#include "JackLed.hpp"     // POLISH LOOK: (PolishTheme.hpp needs it; unused here)
#include "BoldFont.hpp"    // POLISH LOOK: the bold header title

namespace {

static const int kLanes = 8;
static const int kRates = 11;
static const float kRate[kRates] = {0.25f, 1.f / 3.f, 0.5f, 2.f / 3.f, 0.75f, 1.f, 4.f / 3.f, 1.5f, 2.f, 3.f, 4.f};
static const char* const kRateName[kRates] = {"/4", "/3", "/2", "DOT", "3/4", "x1", "4/3", "TRIP", "x2", "x3", "x4"};
static const int kRateX1 = 5;

struct Clokworx : Module {
    enum ParamId {
        BPM_PARAM, RUN_PARAM, RESET_PARAM, FILL_PARAM,
        RATE_PARAM, SWING_PARAM = RATE_PARAM + kLanes, LEN_PARAM = SWING_PARAM + kLanes,
        HITS_PARAM = LEN_PARAM + kLanes, CHANCE_PARAM = HITS_PARAM + kLanes, STEP_PARAM = CHANCE_PARAM + kLanes,
        FILLON_PARAM = STEP_PARAM + kLanes * 8,   // the lane rolls on FILL / AUTO FILL
        AFBARS_PARAM = FILLON_PARAM + kLanes,     // AUTO FILL: every N bars (0 off, 1 2 4 8 16)
        AFLEN_PARAM,                              // AUTO FILL: on its last 1-8 16ths
        // STOP (Nov 11 2026): stop-time, the classic silence right before a drop. The song is counted in sections of
        // STOPBARS (A-H, from RESET, as the Composer's); a section whose STOP is lit ends in STOPLEN 16ths of silence on
        // every lane whose stop switch is on: their steps still advance (they stay in time), nothing plays.
        STOPSEC_PARAM,                            // 8: section A-H ends in a stop
        STOPBARS_PARAM = STOPSEC_PARAM + 8,       // section length: 1 2 4 8 16 bars
        STOPLEN_PARAM,                            // the silence: last 1-16 16ths of the section
        STOPON_PARAM,                             // 8 lanes: the lane goes silent in a stop
        MM_RUN_PARAM = STOPON_PARAM + kLanes,     // (Dec 3 2026) RUN as a press (MIDI-MAP: a press starts / stops)
        NUM_PARAMS
    };
    enum InputId { CLOCK_INPUT, RESET_INPUT, RUN_INPUT, FILL_INPUT, SWING_INPUT, ROLL_INPUT, NUM_INPUTS };
    enum OutputId { CLK_OUTPUT, ROLL_OUTPUT = CLK_OUTPUT + kLanes, NUM_OUTPUTS = ROLL_OUTPUT + kLanes };

    int64_t laneId[kLanes];   // the SongLink member each lane drives (module id; -1: jacks only)
    enum LaneState { LS_NONE, LS_OK, LS_INUSE, LS_GONE };
    int laneState[kLanes];    // for the lane name (set at each tick)

    // master clock
    dsp::SchmittTrigger clkTrig, rstTrig, runTrig, rstBtn;
    float period = 0.125f, sinceTick = 0.f, intTimer = 0.f;
    int64_t masterM = -1;     // master ticks since the reset (-1: waiting for the first)
    bool running = true, wasRunning = false;
    // lanes
    int64_t lastT[kLanes], laneIdx[kLanes];
    bool memberReset[kLanes];
    songlink::RollTimer jackRoll[kLanes];
    dsp::PulseGenerator clkPulse[kLanes], rollPulse[kLanes];
    // for the display (UI thread reads)
    float tickAge[kLanes], rollAge[kLanes], resetFlash = 0.f;
    int laneStep[kLanes];
    bool fillNow = false, autoFill = false, stopNow = false;
    // development test hook: CLOKWORX_LOG=<path> writes <path>.<module id>.txt: "T time lane tick hits reset state"
    // for every tick sent, "P time lane step hits" for every step / roll hit its device really played
    FILE* logF = NULL;
    bool logTried = false;
    double clockT = 0.0;
    int seenHits[kLanes];

    Clokworx() {
        config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, 0);
        configButton(MM_RUN_PARAM, "Run: press to start / stop"); paramQuantities[MM_RUN_PARAM]->randomizeEnabled = false; paramQuantities[MM_RUN_PARAM]->resetEnabled = false;   // (Dec 3 2026)
        configParam(BPM_PARAM, 40.f, 240.f, 120.f, "Tempo (when CLOCK IN is unpatched)", " BPM");
        configSwitch(RUN_PARAM, 0.f, 1.f, 1.f, "Run", {"Stopped", "Running"});
        configButton(RESET_PARAM, "Reset (every lane and its device back to step 1)");
        configButton(FILL_PARAM, "Fill (hold: every lane rolls every step)");
        for (int l = 0; l < kLanes; l++) {
            std::string n = string::f("Lane %d ", l + 1);
            configSwitch(RATE_PARAM + l, 0.f, kRates - 1.f, (float) kRateX1, n + "rate",
                         {"1/4", "1/3", "1/2", "Dotted (2/3)", "3/4", "x1", "4/3", "Triplets (3/2)", "x2", "x3", "x4"});
            configParam(SWING_PARAM + l, 0.f, 1.f, 0.f, n + "swing", " %", 0.f, 25.f, 50.f);
            configParam(LEN_PARAM + l, 0.f, 16.f, 0.f, n + "length (polymeter: restart the device every N ticks; 0 = off)");
            paramQuantities[LEN_PARAM + l]->snapEnabled = true;
            configParam(HITS_PARAM + l, 2.f, 4.f, 2.f, n + "roll hits");
            paramQuantities[HITS_PARAM + l]->snapEnabled = true;
            configParam(CHANCE_PARAM + l, 0.f, 1.f, 1.f, n + "roll chance", " %", 0.f, 100.f);
            for (int s = 0; s < 8; s++) configSwitch(STEP_PARAM + l * 8 + s, 0.f, 1.f, 0.f, n + string::f("roll on step %d", s + 1), {"Off", "Roll"});
            configSwitch(FILLON_PARAM + l, 0.f, 1.f, 1.f, n + "fill (rolls on FILL / AUTO FILL)", {"Off", "On"});
            configOutput(CLK_OUTPUT + l, n + "clock (a trigger per tick)");
            configOutput(ROLL_OUTPUT + l, n + "roll (a trigger on each extra roll hit)");
            laneId[l] = -1;
            laneState[l] = LS_NONE;
        }
        configSwitch(AFBARS_PARAM, 0.f, 5.f, 0.f, "Auto fill every", {"Off", "1 bar", "2 bars", "4 bars", "8 bars", "16 bars"});
        configParam(AFLEN_PARAM, 1.f, 8.f, 2.f, "Auto fill length (last 16ths of the bars)");
        for (int k = 0; k < 8; k++) configSwitch(STOPSEC_PARAM + k, 0.f, 1.f, 0.f, string::f("Stop at the end of section %c", 'A' + k), {"Off", "Stop"});
        configSwitch(STOPBARS_PARAM, 0.f, 4.f, 1.f, "Stop: section length", {"1 bar", "2 bars", "4 bars", "8 bars", "16 bars"});
        configParam(STOPLEN_PARAM, 1.f, 16.f, 4.f, "Stop length (last 16ths of the section)");
        paramQuantities[STOPLEN_PARAM]->snapEnabled = true;
        for (int l = 0; l < kLanes; l++) configSwitch(STOPON_PARAM + l, 0.f, 1.f, 1.f, string::f("Lane %d stops (goes silent in a stop)", l + 1), {"Plays on", "Stops"});
        paramQuantities[AFLEN_PARAM]->snapEnabled = true;
        configInput(CLOCK_INPUT, "Clock (16th notes; the BPM knob when unpatched)");
        configInput(RESET_INPUT, "Reset");
        configInput(RUN_INPUT, "Run (a trigger toggles RUN)");
        configInput(FILL_INPUT, "Fill (gate: every lane rolls while high)");
        configInput(SWING_INPUT, "Swing CV (+-5 V adds to every lane's swing)");
        configInput(ROLL_INPUT, "Roll chance CV (0-10 V adds to every lane's chance)");
        resetLanes();
    }
    ~Clokworx() {
        for (int l = 0; l < kLanes; l++) release(l);
        if (logF) fclose(logF);
    }

    void resetLanes() {
        masterM = -1;
        for (int l = 0; l < kLanes; l++) {
            lastT[l] = 0; laneIdx[l] = -1; memberReset[l] = true; jackRoll[l].stop();
            tickAge[l] = rollAge[l] = 10.f; laneStep[l] = -1;
        }
    }
    // a lane lets its device go: back to its own clock (UI thread, or the destructor)
    void release(int l) {
        if (laneId[l] < 0) return;
        const int64_t me = id;
        songlink::with(laneId[l], [&](songlink::Member& m) {
            if (m.cwOwner.load() != me) return;
            m.cwTicks = 0; m.cwRollN = 1; m.cwResetReq = false; m.cwLane = -1;
            m.cwOwner = -1;
        });
    }
    void setLane(int l, int64_t mid) {
        if (laneId[l] == mid) return;
        release(l);
        for (int k = 0; k < kLanes; k++) if (k != l && laneId[k] == mid && mid >= 0) { release(k); laneId[k] = -1; }   // one lane per device
        laneId[l] = mid;
        memberReset[l] = true;
        laneState[l] = mid < 0 ? LS_NONE : LS_OK;
    }

    void onReset() override {
        for (int l = 0; l < kLanes; l++) { release(l); laneId[l] = -1; laneState[l] = LS_NONE; }
        resetLanes();
    }

    void tickLane(int l, float lanePeriod, bool fill, float chanceCv) {
        int64_t i = ++laneIdx[l];
        int len = (int) std::round(params[LEN_PARAM + l].getValue());
        bool polyReset = len > 0 && i > 0 && i % len == 0;
        int s = (int) (i % 8);
        if (polyReset) laneIdx[l] = i = 0, s = 0;
        laneStep[l] = s;
        float chance = clamp(params[CHANCE_PARAM + l].getValue() + chanceCv, 0.f, 1.f);
        fill = fill && params[FILLON_PARAM + l].getValue() > 0.5f;
        bool silent = stopNow && params[STOPON_PARAM + l].getValue() > 0.5f;   // STOP: the step advances, nothing plays
        if (silent) fill = false;
        bool roll = fill || (params[STEP_PARAM + l * 8 + s].getValue() > 0.5f && (chance >= 0.999f || random::uniform() < chance));
        int hits = silent ? 0 : roll ? clamp((int) std::round(params[HITS_PARAM + l].getValue()), 2, 4) : 1;
        clkPulse[l].trigger(1e-3f);
        tickAge[l] = 0.f;
        if (hits > 1) { jackRoll[l].start(hits, lanePeriod); rollAge[l] = 0.f; }
        else jackRoll[l].stop();
        if (laneId[l] < 0) {
            laneState[l] = LS_NONE; memberReset[l] = false;
            if (logF) { fprintf(logF, "T %.5f %d %lld %d %d %d %s %.3f\n", clockT, l, (long long) i, hits, 0, LS_NONE,
                                outputs[CLK_OUTPUT + l].isConnected() ? "JACK" : "-", params[SWING_PARAM + l].getValue()); fflush(logF); }
            return;
        }
        const int64_t me = id;
        bool rst = memberReset[l] || polyReset;
        int st = LS_GONE;
        const char* nm = "-";
        songlink::with(laneId[l], [&](songlink::Member& m) {
            nm = m.songName;
            int64_t o = -1;
            if (!m.cwOwner.compare_exchange_strong(o, me) && o != me) { st = LS_INUSE; return; }
            st = LS_OK;
            m.cwPeriod = lanePeriod;
            m.cwLane = l;
            if (rst) m.cwResetReq = true;
            if (m.cwRolls) m.cwRollN = hits;
            m.cwTicks.fetch_add(1);
        });
        laneState[l] = st;
        memberReset[l] = false;
        if (logF) { fprintf(logF, "T %.5f %d %lld %d %d %d %s %.3f\n", clockT, l, (long long) i, hits, rst ? 1 : 0, st, nm, params[SWING_PARAM + l].getValue()); fflush(logF); }
    }

    dsp::BooleanTrigger mmRunTrig;   // (Dec 3 2026)
    void process(const ProcessArgs& args) override {
        if (mmRunTrig.process(params[MM_RUN_PARAM].getValue() > 0.5f)) params[RUN_PARAM].setValue(params[RUN_PARAM].getValue() > 0.5f ? 0.f : 1.f);   // RUN: a press starts / stops (Dec 3 2026)
        const float dt = args.sampleTime;
        if (!logTried) {
            logTried = true;
            if (const char* p = getenv("CLOKWORX_LOG")) logF = fopen(string::f("%s.%lld.txt", p, (long long) id).c_str(), "w");
            for (int l = 0; l < kLanes; l++) seenHits[l] = 0;
        }
        clockT += dt;
        if (logF)
            for (int l = 0; l < kLanes; l++) {
                if (laneId[l] < 0) continue;
                int hits = 0, st = -1;
                songlink::with(laneId[l], [&](songlink::Member& m) { hits = m.cwHitCount.load(); st = m.cwStepNow.load(); });
                if (hits != seenHits[l]) { fprintf(logF, "P %.5f %d %d %d\n", clockT, l, st, hits - seenHits[l]); fflush(logF); seenHits[l] = hits; }
            }
        if (runTrig.process(inputs[RUN_INPUT].getVoltage()))
            params[RUN_PARAM].setValue(params[RUN_PARAM].getValue() > 0.5f ? 0.f : 1.f);
        running = params[RUN_PARAM].getValue() > 0.5f;
        bool rst = rstTrig.process(inputs[RESET_INPUT].getVoltage()) | rstBtn.process(params[RESET_PARAM].getValue());
        if (running && !wasRunning) rst = true;   // starting plays step 1 everywhere
        wasRunning = running;
        bool ext = inputs[CLOCK_INPUT].isConnected();
        float intP = 15.f / clamp(params[BPM_PARAM].getValue(), 40.f, 240.f);
        if (rst) { resetLanes(); intTimer = intP; resetFlash = 0.15f; }   // internal clock: the first tick at once
        resetFlash = std::max(0.f, resetFlash - dt);

        // the master clock: CLOCK IN (its period measured) or the BPM knob
        bool tick = false;
        sinceTick += dt;
        if (ext) {
            if (clkTrig.process(inputs[CLOCK_INPUT].getVoltage(), 0.1f, 1.f)) {
                if (sinceTick < 4.f && masterM >= 0) period = sinceTick;
                sinceTick = 0.f;
                tick = true;
            }
        } else {
            period = intP;
            if (running) intTimer += dt;
            if (intTimer >= intP) { intTimer -= intP; intTimer = std::min(intTimer, intP); tick = true; sinceTick = 0.f; }
        }
        if (tick && running) masterM++;

        // AUTO FILL: the last K 16ths of every N bars (counted from the reset, so it lands on the Composer's sections)
        static const int AFB[6] = {0, 1, 2, 4, 8, 16};
        int afBars = AFB[clamp((int) std::round(params[AFBARS_PARAM].getValue()), 0, 5)];
        int afLen = clamp((int) std::round(params[AFLEN_PARAM].getValue()), 1, 8);
        autoFill = afBars > 0 && masterM >= 0 && (int) (masterM % (16 * afBars)) >= 16 * afBars - afLen;
        fillNow = params[FILL_PARAM].getValue() > 0.5f || inputs[FILL_INPUT].getVoltage() > 1.f || autoFill;
        // STOP: the last STOPLEN 16ths of a section whose stop is lit
        static const int SB[5] = {1, 2, 4, 8, 16};
        int secT = 16 * SB[clamp((int) std::round(params[STOPBARS_PARAM].getValue()), 0, 4)];
        int stopLen = clamp((int) std::round(params[STOPLEN_PARAM].getValue()), 1, 16);
        stopNow = false;
        if (masterM >= 0) {
            int sec = (int) ((masterM / secT) % 8), pos = (int) (masterM % secT);
            stopNow = params[STOPSEC_PARAM + sec].getValue() > 0.5f && pos >= secT - stopLen;
        }
        float swingCv = inputs[SWING_INPUT].getVoltage() / 10.f;
        float chanceCv = inputs[ROLL_INPUT].getVoltage() / 10.f;
        if (running && masterM >= 0) {
            float f = std::min(sinceTick / std::max(period, 1e-3f), 0.999f);
            double pos = (double) masterM + f;
            for (int l = 0; l < kLanes; l++) {
#ifdef NZT_DEMO
                if (l >= 4) continue;   // NZT DEMO (Nov 30 2026): lanes 1-4 tick, 5-8 are in the full version
#endif
                int ri = clamp((int) std::round(params[RATE_PARAM + l].getValue()), 0, kRates - 1);
                double r = kRate[ri];
                float sw = clamp(params[SWING_PARAM + l].getValue() + swingCv, 0.f, 1.f);
                // ticks in pairs: the first on the pair's start, the second at 50 % (straight) .. 75 % (full swing)
                double u = pos * r * 0.5 + 1e-6;
                int64_t k = (int64_t) std::floor(u);
                double w = u - (double) k;
                int64_t T = 2 * k + 1 + (w >= 0.5 + 0.25 * sw ? 1 : 0);
                if (T > lastT[l]) { lastT[l] = T; tickLane(l, period / (float) r, fillNow, chanceCv); }
            }
        }
        for (int l = 0; l < kLanes; l++) {
            if (jackRoll[l].tick(dt)) { rollPulse[l].trigger(1e-3f); rollAge[l] = 0.f; }
            outputs[CLK_OUTPUT + l].setVoltage(clkPulse[l].process(dt) ? 10.f : 0.f);
            outputs[ROLL_OUTPUT + l].setVoltage(rollPulse[l].process(dt) ? 10.f : 0.f);
            tickAge[l] += dt; rollAge[l] += dt;
        }
    }

    float bpmNow() { return 15.f / std::max(period, 1e-3f); }

    json_t* dataToJson() override {
        json_t* r = json_object();
        json_t* a = json_array();
        for (int l = 0; l < kLanes; l++) json_array_append_new(a, json_integer(laneId[l]));
        json_object_set_new(r, "lanes", a);
        return r;
    }
    void dataFromJson(json_t* r) override {
        if (json_t* a = json_object_get(r, "lanes"))
            for (int l = 0; l < kLanes && l < (int) json_array_size(a); l++) setLane(l, json_integer_value(json_array_get(a, l)));
    }
};

const NVGcolor kOrange = nvgRGB(255, 122, 0);

inline void cwText(NVGcontext* vg, float x, float y, float size, NVGcolor c, int align, const char* t) {
    std::shared_ptr<window::Font> font = APP->window->uiFont;
    if (!font) return;
    nvgFontFaceId(vg, font->handle);
    nvgFontSize(vg, size);
    nvgTextLetterSpacing(vg, 0.f);
    nvgTextAlign(vg, align);
    nvgFillColor(vg, c);
    nvgText(vg, x, y, t, NULL);
}

// POLISH LOOK (Dec 17 2026, Nick's approved mock-up Clokworx_polish_v1, mocks/POLISH_STANDARD.md): MTX-DRUM's look, see
// PolishTheme.hpp: one orange (#ff7a00) for lit / on things, the value arcs and the strip fills; everything else neutral
// grey; no outlines or frames. Its local `oled` namespace hides ::oled for the code after it in this file only.
#include "PolishTheme.hpp"

// a value cell: drag up / down (or scroll) to change it, its value in OLED amber
struct ValCell : app::Knob {
    Clokworx* cw = NULL;
    int kind = 0;   // 0 rate, 1 swing, 2 len, 3 hits, 4 chance, 5 auto fill bars, 6 auto fill length
    ValCell() { speed = 1.5f; }
    void drawLayer(const DrawArgs& args, int layer) override {
        NztKeepDark nztKeepDark;   // (Dec 17 2026, Nick: no white screens or keys) dark-face look on a light face too
        if (layer != 1) { Knob::drawLayer(args, layer); return; }
        float W = box.size.x, H = box.size.y;
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 0.f, 0.f, W, H, 1.2f);
        nvgFillColor(args.vg, oled::offFill());
        nvgFill(args.vg);   // POLISH LOOK: soft grey, no outline
        ParamQuantity* pq = getParamQuantity();
        float v = pq ? pq->getValue() : (kind == 0 ? (float) kRateX1 : kind == 3 || kind == 6 ? 2.f : kind == 4 ? 1.f : 0.f);
        char t[12];
        bool dim = false;
        switch (kind) {
            case 0: snprintf(t, sizeof t, "%s", kRateName[clamp((int) std::round(v), 0, kRates - 1)]); dim = (int) std::round(v) == kRateX1; break;
            case 1: snprintf(t, sizeof t, "%d%%", (int) std::round(50.f + 25.f * v)); dim = v < 0.005f; break;
            case 2: if ((int) std::round(v) == 0) { snprintf(t, sizeof t, "OFF"); dim = true; } else snprintf(t, sizeof t, "%d", (int) std::round(v)); break;
            case 3: snprintf(t, sizeof t, "x%d", (int) std::round(v)); break;
            case 5: { static const char* const B[6] = {"OFF", "1 BAR", "2 BARS", "4 BARS", "8 BARS", "16 BARS"}; int b = clamp((int) std::round(v), 0, 5); snprintf(t, sizeof t, "%s", B[b]); dim = b == 0; break; }
            case 6: snprintf(t, sizeof t, "%d/16", (int) std::round(v)); break;
            default: snprintf(t, sizeof t, "%d%%", (int) std::round(100.f * v)); break;
        }
        cwText(args.vg, W * 0.5f, H * 0.5f + 0.3f, 6.5f, dim ? oled::dim() : oled::amber(), NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, t);
    }
};

// a roll step cell: lit orange when the step rolls, ringed while the lane is on it (POLISH LOOK: the ring orange, was green)
struct StepCell : oled::Cell {
    Clokworx* cw = NULL;
    int lane = 0, s = 0;
    void drawLayer(const DrawArgs& args, int layer) override {
        NztKeepDark nztKeepDark;   // (Dec 17 2026, Nick: no white screens or keys) dark-face look on a light face too
        if (layer != 1) { oled::Cell::drawLayer(args, layer); return; }
        {   // LANE COLOURS (Dec 18 2026, Nick): each lane in its bank colour; a step softly lit, a rolling step bright with a glow
            NztAccentOff bankOff;
            NVGcolor col = nztBankCol(lane);
            ParamQuantity* pq = getParamQuantity();
            bool on = pq ? pq->getValue() > 0.5f : (s + lane) % 4 == 0;
            if (on) nztPadGlow(args.vg, box.size, col);
            nvgBeginPath(args.vg);
            nvgRoundedRect(args.vg, 0.f, 0.f, box.size.x, box.size.y, 1.2f);
            nvgFillColorRaw(args.vg, on ? nvgLerpRGBA(col, nvgRGB(0xff, 0xff, 0xff), 0.15f) : nvgLerpRGBA(oled::offFill(), col, 0.2f));
            nvgFill(args.vg);
        }
        if (!cw || !cw->running || cw->laneStep[lane] != s || cw->tickAge[lane] > 1.f) return;
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, -0.6f, -0.6f, box.size.x + 1.2f, box.size.y + 1.2f, 1.5f);
        nvgStrokeColor(args.vg, oled::green());
        nvgStrokeWidth(args.vg, 0.9f);
        nvgStroke(args.vg);
    }
};

// the lane's name: the device it drives (click: pick one), flashing on each tick
struct LaneName : OpaqueWidget {
    Clokworx* cw = NULL;
    int lane = 0;
    void drawLayer(const DrawArgs& args, int layer) override {
        NztKeepDark nztKeepDark;   // (Dec 17 2026, Nick: no white screens or keys) dark-face look on a light face too
        if (layer != 1) return;
        float W = box.size.x, H = box.size.y;
        const char* name = "JACKS";
        const char* tag = "";
        bool dim = true;
        if (!cw) { static const char* const demo[kLanes] = {"DRUM", "DUO", "MTX-8", "QUAD", "FORGE", "FX", "JACKS", "JACKS"}; name = demo[lane]; dim = lane >= 6; }
        else if (cw->laneId[lane] >= 0) {
            name = "GONE";
            std::vector<songlink::Info> list = songlink::list();
            for (const songlink::Info& i : list) if (i.id == cw->laneId[lane]) { name = i.name; dim = false; }
            if (cw->laneState[lane] == Clokworx::LS_INUSE) { tag = "IN USE"; dim = true; }
        }
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 0.f, 0.f, W, H, 1.2f);
        // POLISH LOOK: a small near-black screen without its row-coloured outline; the number chip mid grey with a
        // light-grey number; the device name light grey, unused lanes dim grey (no row colours)
        nvgFillColor(args.vg, nvgRGB(0x0f, 0x0f, 0x10));
        nvgFill(args.vg);
        // (Nov 11 2026, Nick: no flicker) the name no longer flashes on each tick; the step ring shows the motion
        float chip = H - 3.f;
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 1.5f, 1.5f, chip, chip, 1.f);
        NztAccentOff bankOff;   // LANE COLOURS (Dec 18 2026, Nick): the number chip and the device name in the lane's colour
        nvgFillColorRaw(args.vg, nvgLerpRGBA(nvgRGB(0x3a, 0x3a, 0x3d), nztBankCol(lane), 0.28f));
        nvgFill(args.vg);
        char rn[2] = {(char) ('1' + lane), 0};
        cwText(args.vg, 1.5f + chip * 0.5f, H * 0.5f + 0.3f, 6.f, nztBankInk(lane), NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, rn);
        cwText(args.vg, chip + 4.f, H * 0.5f + 0.3f, 6.5f, dim ? nvgTransRGBA(nztBankInk(lane), 120) : nztBankInk(lane), NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE, name);
        if (*tag) cwText(args.vg, W - 2.f, H * 0.5f + 0.3f, 5.f, oled::dim(), NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE, tag);
    }
    void onButton(const ButtonEvent& e) override {
        if (e.action == GLFW_PRESS && (e.button == GLFW_MOUSE_BUTTON_LEFT || e.button == GLFW_MOUSE_BUTTON_RIGHT) && cw) {
            e.consume(this);
            Clokworx* m = cw;
            int l = lane;
            // (UI fuzzer, Nov 29 2026) the menu can outlive the module: its items look the module up again by id
            const int64_t cwId = m->id;
            auto M = [cwId]() { return dynamic_cast<Clokworx*>(APP->engine->getModule(cwId)); };
            ui::Menu* menu = createMenu();
            menu->addChild(createMenuLabel(string::f("Lane %d drives", l + 1)));
            menu->addChild(createCheckMenuItem("Nothing (CLK / ROLL jacks only)", "", [=]() { Clokworx* mm = M(); return mm && mm->laneId[l] < 0; }, [=]() { if (Clokworx* mm = M()) mm->setLane(l, -1); }));
            std::vector<songlink::Info> list = songlink::list();
            for (const songlink::Info& i : list) {
                int64_t owner = -1;
                songlink::with(i.id, [&](songlink::Member& mb) { owner = mb.cwOwner.load(); });
                int onLane = -1;
                for (int k = 0; k < kLanes; k++) if (m->laneId[k] == i.id) onLane = k;
                std::string right = owner >= 0 && owner != m->id ? "another CLOKWORX" : onLane >= 0 && onLane != l ? string::f("on lane %d", onLane + 1) : "";
                int64_t mid = i.id;
                menu->addChild(createCheckMenuItem(string::f("%s  (#%lld)", i.name, (long long) (mid % 10000)), right,
                                                   [=]() { Clokworx* mm = M(); return mm && mm->laneId[l] == mid; }, [=]() { if (Clokworx* mm = M()) mm->setLane(l, mid); }));
            }
            if (list.empty()) menu->addChild(createMenuLabel("(no MTX modules in the patch)"));
        }
    }
};

// the BPM / status display
struct CwDisplay : TransparentWidget {
    Clokworx* cw = NULL;
    void drawLayer(const DrawArgs& args, int layer) override {
        NztKeepDark nztKeepDark;   // (Dec 17 2026, Nick: no white screens or keys) dark-face look on a light face too
        if (layer != 1) return;
        float W = box.size.x, H = box.size.y;
        oled::box(args, W, H);
        bool ext = cw ? cw->inputs[Clokworx::CLOCK_INPUT].isConnected() : false;
        char t[24];
        snprintf(t, sizeof t, "%.1f", cw ? cw->bpmNow() : 120.f);
        cwText(args.vg, 4.f, H * 0.42f, 13.f, oled::amber(), NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE, t);
        cwText(args.vg, W - 4.f, H * 0.3f, 6.f, oled::dim(), NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE, "BPM");
        cwText(args.vg, W - 4.f, H * 0.58f, 6.f, ext ? oled::green() : oled::dim(), NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE, ext ? "EXT" : "INT");
        int n = 0;
        if (cw) for (int l = 0; l < kLanes; l++) if (cw->laneId[l] >= 0 && cw->laneState[l] != Clokworx::LS_INUSE) n++;
        snprintf(t, sizeof t, "%d DEVICE%s%s", n, n == 1 ? "" : "S", cw && cw->stopNow ? "  STOP" : cw && cw->fillNow ? "  FILL" : "");
        cwText(args.vg, 4.f, H * 0.82f, 6.f, cw && cw->fillNow ? oled::acc() : oled::dim(), NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE, t);
    }
};

// POLISH LOOK: the face below follows the light panel again (PolishTheme.hpp turned the map off for the screens above)
#define nvgFillColor(vg, c) nztFillColorMapped(vg, c)
#define nvgStrokeColor(vg, c) nztStrokeColorMapped(vg, c)
// layout (mm)
static const float PW = 111.76f;   // 22 HP
static const float LY0 = 41.f, LDY = 10.2f, LH = 6.f;
static const float XN = 4.f, WN = 20.f, XR = 25.5f, WR = 8.5f, XS = 35.f, WS = 7.5f, XL = 43.5f, WL = 6.5f;
static const float XC = 51.5f, DC = 3.f, WC = 2.6f, XH = 76.f, WH = 5.5f, XP = 82.3f, WP = 6.8f, XF = 89.8f, WF = 3.2f;   // polish: WF 3.6 -> 3.2 (FILL cell was 0.5 mm from the CLK jack)
static const float XJ1 = 97.f, XJ2 = 105.f;   // polish: XJ2 105.8 -> 105 (ROLL jacks were 0.36 mm from the plate edge)
static const float JY = 22.5f;
static const float JX[6] = {52.f, 61.f, 70.f, 79.f, 88.f, 97.f};
static const char* const JNAME[6] = {"CLK", "RST", "RUN", "FILL", "SWG", "ROLL"};

struct ClokworxWidget : ModuleWidget {
    ClokworxWidget(Clokworx* module) {
        setModule(module);
        addLightSwap(this, "");   // LIGHT PANEL (Dec 5 2026)
        box.size = Vec(mm2px(PW), RACK_GRID_HEIGHT);
        addStdScrews(this);   // polish Nov 29 2026: VCV's screw spots (were 3.5 mm in from each corner)
        addNztFooter(this);
        addChild(PTTitle::create("CLOKWORX", "8-LANE CLOCK"));   // POLISH LOOK: the one-line header title

        CwDisplay* d = new CwDisplay;
        d->cw = module;
        d->box.pos = mm2px(Vec(4.f, 10.5f));
        d->box.size = mm2px(Vec(30.f, 13.f));
        addChild(d);
        addParam(createParamCentered<NztGK_S>(mm2px(Vec(40.5f, 17.f)), module, Clokworx::BPM_PARAM));
        struct Btn { const char* label; int param; bool latch, green; int jack; };
        const Btn btn[3] = {{"RUN", Clokworx::RUN_PARAM, true, true, Clokworx::RUN_INPUT},
                            {"RESET", Clokworx::RESET_PARAM, false, false, Clokworx::RESET_INPUT},
                            {"FILL", Clokworx::FILL_PARAM, false, false, Clokworx::FILL_INPUT}};
        for (int i = 0; i < 3; i++) {
            oled::Cell* c = createParam<oled::Cell>(mm2px(Vec(4.f + i * 11.f, 25.5f)), module, btn[i].param);
            c->box.size = mm2px(Vec(10.f, oled::kCellH));
            c->module = module; c->label = btn[i].label; c->latch = btn[i].latch; c->green = btn[i].green; c->jack = btn[i].jack;
            if (module && btn[i].param == Clokworx::RESET_PARAM) c->flash = &module->resetFlash;
            addParam(c);
        }
        for (int k = 0; k < 2; k++) {
            ValCell* v = createParam<ValCell>(mm2px(Vec(k ? 86.f : 63.f, 26.6f)), module, k ? Clokworx::AFLEN_PARAM : Clokworx::AFBARS_PARAM);
            v->box.size = mm2px(Vec(k ? 11.f : 13.f, oled::kCellH));
            v->cw = module; v->kind = 5 + k;
            addParam(v);
        }
        const int jin[6] = {Clokworx::CLOCK_INPUT, Clokworx::RESET_INPUT, Clokworx::RUN_INPUT, Clokworx::FILL_INPUT, Clokworx::SWING_INPUT, Clokworx::ROLL_INPUT};
        for (int i = 0; i < 6; i++) addInput(createInputCentered<SmallJack>(mm2px(Vec(JX[i], JY)), module, jin[i]));

        for (int l = 0; l < kLanes; l++) {
            float y = LY0 + l * LDY;
            LaneName* n = new LaneName;
            n->cw = module; n->lane = l;
            n->box.pos = mm2px(Vec(XN, y - LH * 0.5f));
            n->box.size = mm2px(Vec(WN, LH));
            addChild(n);
            const float cx[5] = {XR, XS, XL, XH, XP}, cw[5] = {WR, WS, WL, WH, WP};
            const int cp[5] = {Clokworx::RATE_PARAM, Clokworx::SWING_PARAM, Clokworx::LEN_PARAM, Clokworx::HITS_PARAM, Clokworx::CHANCE_PARAM};
            for (int k = 0; k < 5; k++) {
                ValCell* v = createParam<ValCell>(mm2px(Vec(cx[k], y - LH * 0.5f)), module, cp[k] + l);
                v->box.size = mm2px(Vec(cw[k], LH));
                v->cw = module; v->kind = k;
                addParam(v);
            }
            for (int s = 0; s < 8; s++) {
                StepCell* c = createParam<StepCell>(mm2px(Vec(XC + s * DC, y - LH * 0.5f)), module, Clokworx::STEP_PARAM + l * 8 + s);
                c->box.size = mm2px(Vec(WC, LH));
                c->module = module; c->cw = module; c->lane = l; c->s = s; c->latch = true; c->label = "";
                addParam(c);
            }
            oled::Cell* fc = createParam<oled::Cell>(mm2px(Vec(XF, y - LH * 0.5f)), module, Clokworx::FILLON_PARAM + l);
            fc->box.size = mm2px(Vec(WF, LH));
            fc->module = module; fc->latch = true; fc->label = "F"; fc->fontSize = 6.f;
            addParam(fc);
            addOutput(createOutputCentered<SmallJack>(mm2px(Vec(XJ1, y)), module, Clokworx::CLK_OUTPUT + l));
            addOutput(createOutputCentered<SmallJack>(mm2px(Vec(XJ2, y)), module, Clokworx::ROLL_OUTPUT + l));
        }
        oled::redirectRun(this, Clokworx::RUN_PARAM, Clokworx::MM_RUN_PARAM);   // RUN: a press starts / stops (MIDI-MAP too) (Dec 3 2026)
    }

    // the face (as every SynTHBloK module): #111, the black header strip with its orange rule, the dark card, labels
    void draw(const DrawArgs& args) override {
        NztLightScope nztScope(this);   // LIGHT PANEL: this face's grey / white parts follow the light face
        NVGcontext* vg = args.vg;
        float w = box.size.x, h = box.size.y;
        nvgBeginPath(vg); nvgRect(vg, 0, 0, w, h); nvgFillColorRaw(vg, nztFace(nvgRGB(0x11, 0x11, 0x11), nvgRGB(0x2b, 0x2b, 0x2b))); nvgFill(vg);   // DARK FACE #2b2b2b (Dec 12 2026)
        nvgFillPaint(vg, nvgLinearGradient(vg, 0, 0, 0, h, nvgRGBA(255, 255, 255, 9), nvgRGBA(0, 0, 0, 41))); nvgFill(vg);
        nvgBeginPath(vg); nvgRect(vg, 0, mm2px(7.f) - 0.45f, w, 0.9f); nvgFillColor(vg, nvgRGBA(255, 122, 0, 190)); nvgFill(vg);
        float ci = mm2px(2.5f);
        nvgBeginPath(vg); nvgRoundedRect(vg, ci, mm2px(9.f), w - 2.f * ci, mm2px(113.f), mm2px(1.2f));
        nvgFillColor(vg, nvgRGB(0x16, 0x16, 0x16)); nvgFill(vg);   // POLISH LOOK: the card's frame dropped
        const NVGcolor lab = nvgRGB(0xb0, 0xb0, 0xb0), dimLab = nvgRGB(0x80, 0x80, 0x80);
        // (POLISH LOOK: the title is PTTitle, a child)
        cwText(vg, mm2px(40.5f), mm2px(11.5f), 6.f, lab, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, "BPM");
        for (int i = 0; i < 6; i++) cwText(vg, mm2px(JX[i]), mm2px(JY - 5.f), 6.f, lab, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, JNAME[i]);
        // lane column heads
        float hy = mm2px(LY0 - 6.3f);
        cwText(vg, mm2px(XN + 1.f), hy, 5.5f, lab, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE, "DEVICE");
        cwText(vg, mm2px(XR + WR * 0.5f), hy, 5.5f, lab, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, "RATE");
        cwText(vg, mm2px(XS + WS * 0.5f), hy, 5.5f, lab, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, "SWING");
        cwText(vg, mm2px(XL + WL * 0.5f), hy, 5.5f, lab, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, "LEN");
        cwText(vg, mm2px(XC + 4.f * DC - 0.2f), hy, 5.5f, lab, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, "ROLL ON STEP");
        cwText(vg, mm2px(XH + WH * 0.5f), hy, 5.5f, lab, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, "HITS");
        cwText(vg, mm2px(XP + WP * 0.5f), hy, 5.5f, lab, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, "CHANCE");
        cwText(vg, mm2px(XF + WF * 0.5f), hy, 5.5f, lab, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, "FILL");
        cwText(vg, mm2px(XJ1), hy, 5.5f, lab, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, "CLK");
        cwText(vg, mm2px(47.f), mm2px(28.8f), 6.f, lab, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE, "AUTO FILL");
        cwText(vg, mm2px(81.f), mm2px(28.8f), 6.f, lab, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, "LAST");
        cwText(vg, mm2px(XJ2), hy, 5.5f, lab, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, "ROLL");
        // a thin rule between the master section and the lanes
        nvgBeginPath(vg); nvgRect(vg, mm2px(4.f), mm2px(LY0 - 9.5f), w - mm2px(8.f), 0.6f); nvgFillColor(vg, nvgRGB(0x2c, 0x2c, 0x2c)); nvgFill(vg);
        ModuleWidget::draw(args);
    }

    void appendContextMenu(Menu* menu) override {
        addLightMenu(menu, module);   // LIGHT PANEL (Dec 5 2026)
        Clokworx* m = getModule<Clokworx>();
        if (!m) return;
        menu->addChild(new MenuSeparator);
        menu->addChild(createMenuItem("Fill empty lanes with free MTX modules", "", [=]() {
            std::vector<songlink::Info> list = songlink::list();
            for (const songlink::Info& i : list) {
                if (i.patterns == 0) continue;   // ECHO: no steps to clock
                bool placed = false;
                for (int l = 0; l < kLanes; l++) if (m->laneId[l] == i.id) placed = true;
                int64_t owner = -1;
                songlink::with(i.id, [&](songlink::Member& mb) { owner = mb.cwOwner.load(); });
                if (placed || (owner >= 0 && owner != m->id)) continue;
                for (int l = 0; l < kLanes; l++) if (m->laneId[l] < 0) { m->setLane(l, i.id); break; }
            }
        }));
        menu->addChild(createMenuItem("Empty every lane (devices back to their own clocks)", "", [=]() {
            for (int l = 0; l < kLanes; l++) m->setLane(l, -1);
        }));
        // STOP (stop-time before a drop)
        menu->addChild(new MenuSeparator);
        menu->addChild(createMenuLabel("STOP: silence at the end of a section (before a drop)"));
        menu->addChild(createSubmenuItem("Sections that end in a stop", "", [=](Menu* sm) {
            for (int k = 0; k < 8; k++) {
                int pk = Clokworx::STOPSEC_PARAM + k;
                sm->addChild(createCheckMenuItem(string::f("Section %c", 'A' + k), "", [=]() { return m->params[pk].getValue() > 0.5f; },
                                                 [=]() { m->params[pk].setValue(m->params[pk].getValue() > 0.5f ? 0.f : 1.f); }));
            }
        }));
        menu->addChild(createSubmenuItem("Section length", "", [=](Menu* sm) {
            static const char* const SBN[5] = {"1 bar", "2 bars", "4 bars", "8 bars", "16 bars"};
            for (int i = 0; i < 5; i++)
                sm->addChild(createCheckMenuItem(SBN[i], "", [=]() { return (int) std::round(m->params[Clokworx::STOPBARS_PARAM].getValue()) == i; },
                                                 [=]() { m->params[Clokworx::STOPBARS_PARAM].setValue((float) i); }));
        }));
        menu->addChild(createSubmenuItem("Stop length", "", [=](Menu* sm) {
            for (int n : {1, 2, 4, 8, 12, 16})
                sm->addChild(createCheckMenuItem(string::f("%d/16%s", n, n == 4 ? " (a beat)" : n == 8 ? " (two beats)" : ""), "",
                    [=]() { return (int) std::round(m->params[Clokworx::STOPLEN_PARAM].getValue()) == n; },
                    [=]() { m->params[Clokworx::STOPLEN_PARAM].setValue((float) n); }));
        }));
        menu->addChild(createSubmenuItem("Lanes that stop", "", [=](Menu* sm) {
            for (int l = 0; l < kLanes; l++) {
                int pl = Clokworx::STOPON_PARAM + l;
                sm->addChild(createCheckMenuItem(string::f("Lane %d", l + 1), "", [=]() { return m->params[pl].getValue() > 0.5f; },
                                                 [=]() { m->params[pl].setValue(m->params[pl].getValue() > 0.5f ? 0.f : 1.f); }));
            }
        }));
        menu->addChild(createMenuItem("Every lane back to x1, no swing, no rolls", "", [=]() {
            for (int l = 0; l < kLanes; l++) {
                m->params[Clokworx::RATE_PARAM + l].setValue((float) kRateX1);
                m->params[Clokworx::SWING_PARAM + l].setValue(0.f);
                m->params[Clokworx::LEN_PARAM + l].setValue(0.f);
                for (int s = 0; s < 8; s++) m->params[Clokworx::STEP_PARAM + l * 8 + s].setValue(0.f);
            }
        }));
    }
};

}  // namespace

Model* modelSynTHBloKClokworx = createModel<WithLight<Clokworx>, ClokworxWidget>("Clokworx");
