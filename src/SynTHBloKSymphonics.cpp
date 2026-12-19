// SYMPHONICS (Nov 12 2026, docs/symphonics.md): a 4-voice orchestral layer, CV only. Contrabass, cello, viola and violin
// follow the song's chords with real voice leading (src/Symphonics_dsp.hpp: registers, no crossing, no parallel fifths /
// octaves, the violin moving against the bass) and play them in one of three styles: ADAGIO (legato, slow swells),
// SPICCATO (driving 8th pulses on cello + viola over a held bass and a slow violin), STABS (marcato hits).
// Harmony: RANDROYD writes the song's four chords into it (data "chords", pitch classes, root first) and the Composer
// conducts it over SongLink like any MTX module (its pattern = the chord: 1-4, 5-7 the same chords again, 8 a rest).
// Patched ROOT (1V/oct) + CHORD (0-10 V: min maj m7 7 maj7 sus2 sus4 power) override that. Outputs: 4-channel poly
// PITCH / GATE / EXPRESSION (0-10 V swell, e.g. into POLY's VCA CV) and the contrabass alone (BASS pitch + gate).
#include "plugin.hpp"
#include "SongLink.hpp"
#include "OledUi.hpp"
#include "Symphonics_dsp.hpp"
#include "Matrix8_ui.hpp"   // POLISH LOOK: PolishTheme.hpp builds on its parts
#include "JackLed.hpp"     // POLISH LOOK: (PolishTheme.hpp needs it; unused here)
#include "BoldFont.hpp"    // POLISH LOOK: the bold header title

namespace {

static const char* const kStyleName[3] = {"ADAGIO", "SPICCATO", "STABS"};
static const char* const kNote[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
// CHORD input qualities (0-10 V in 8 steps): intervals above the root
static const int kQual[8][4] = {{0, 3, 7, -1}, {0, 4, 7, -1}, {0, 3, 7, 10}, {0, 4, 7, 10}, {0, 4, 7, 11}, {0, 2, 7, -1}, {0, 5, 7, -1}, {0, 7, -1, -1}};

struct Symphonics : Module, songlink::Member {
    enum ParamId { STYLE_PARAM, SPREAD_PARAM, MOTION_PARAM, CHAOS_PARAM, NUM_PARAMS };
    enum InputId { CLOCK_INPUT, RESET_INPUT, ROOT_INPUT, CHORD_INPUT, STYLE_INPUT, NUM_INPUTS };
    enum OutputId { PITCH_OUTPUT, GATE_OUTPUT, EXPR_OUTPUT, BASS_PITCH_OUTPUT, BASS_GATE_OUTPUT, NUM_OUTPUTS };

    symph::Engine eng;
    std::vector<int> chords[4];   // RANDROYD's chords (pitch classes, root first)
    int curPat = 0;               // the Composer's pattern: 0-3 / 4-6 chords, 7 a rest
    bool chordDirty = true;
    int inRoot = -1, inQual = -1; // the ROOT / CHORD inputs' last chord
    dsp::SchmittTrigger clkTrig, rstTrig;
    int step = -1;                // 16th in the bar
    float sinceClock = 10.f, period = 0.125f;
    float gateLeft[4] = {0, 0, 0, 0};
    float expr[4] = {0, 0, 0, 0}, exprTarget[4] = {0, 0, 0, 0};
    bool chordStep = false;       // the chord changed on this step (a retrigger for legato voices)
    float retrig = 0.f;           // a 2 ms gap in held gates on a chord change, so envelopes restart
    uint32_t rng = 12345u;
    float rnd01() { rng = rng * 1664525u + 1013904223u; return (rng >> 8) / 16777216.f; }

    Symphonics() {
        config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, 0);
        songlink::join(this, this, "SYMPH", 8, false);
        songFollowSetup(CLOCK_INPUT, -1);   // SONG CLOCK: a COMPOSER steps / runs it while CLOCK is unpatched
        configSwitch(STYLE_PARAM, 0.f, 2.f, 0.f, "Style", {"Adagio (legato swells)", "Spiccato (driving pulses)", "Stabs (marcato hits)"});
        configParam(SPREAD_PARAM, 0.f, 1.f, 0.4f, "Spread (how high the violin sits)", "%", 0.f, 100.f);
        configParam(MOTION_PARAM, 0.f, 1.f, 0.3f, "Motion (how far the inner voices move)", "%", 0.f, 100.f);
        configParam(CHAOS_PARAM, 0.f, 1.f, 0.2f, "Chaos (bass inversions, bigger leaps)", "%", 0.f, 100.f);
        configInput(CLOCK_INPUT, "Clock (16th notes)");
        configInput(RESET_INPUT, "Reset");
        configInput(ROOT_INPUT, "Chord root (1V/oct; overrides RANDROYD's chords)");
        configInput(CHORD_INPUT, "Chord quality (0-10 V: min, maj, m7, 7, maj7, sus2, sus4, power)");
        configInput(STYLE_INPUT, "Style CV (0-10 V: adagio, spiccato, stabs)");
        configOutput(PITCH_OUTPUT, "Pitch (4 channels: contrabass, cello, viola, violin; 1V/oct)");
        configOutput(GATE_OUTPUT, "Gate (4 channels)");
        configOutput(EXPR_OUTPUT, "Expression (4 channels, 0-10 V: bow / breath swell)");
        configOutput(BASS_PITCH_OUTPUT, "Contrabass pitch (1V/oct)");
        configOutput(BASS_GATE_OUTPUT, "Contrabass gate");
        chords[0] = {2, 5, 9}; chords[1] = {10, 2, 5}; chords[2] = {5, 9, 0}; chords[3] = {0, 4, 7};   // Dm Bb F C until told
    }
    ~Symphonics() { songlink::leave(this); }

    int songPatternNow() override { return curPat; }
    void songSetPattern(int p) override { if (p != curPat) { curPat = clamp(p, 0, 7); chordDirty = true; } }

    int style() {
        float v = params[STYLE_PARAM].getValue();
        if (inputs[STYLE_INPUT].isConnected()) v = inputs[STYLE_INPUT].getVoltage() * 0.3f;
        return clamp((int) std::round(v), 0, 2);
    }
    bool resting() { return (curPat == 7 && !inputs[ROOT_INPUT].isConnected()) || songMuted.load(); }

    // the chord now: from the ROOT / CHORD inputs when patched, else RANDROYD's chord for the Composer's pattern
    std::vector<int> chordNow() {
        if (inputs[ROOT_INPUT].isConnected()) {
            int r = ((int) std::round(inputs[ROOT_INPUT].getVoltage() * 12.f) % 12 + 12) % 12;
            int q = clamp((int) (inputs[CHORD_INPUT].getVoltage() * 0.8f), 0, 7);
            std::vector<int> pcs;
            for (int k = 0; k < 4; k++) if (kQual[q][k] >= 0) pcs.push_back((r + kQual[q][k]) % 12);
            return pcs;
        }
        return chords[clamp(curPat, 0, 7) % 4];
    }

    void process(const ProcessArgs& args) override {
        const float dt = args.sampleTime;
        songPoll(dt);
        // a patched ROOT / CHORD that changed is a new chord
        if (inputs[ROOT_INPUT].isConnected()) {
            int r = ((int) std::round(inputs[ROOT_INPUT].getVoltage() * 12.f) % 12 + 12) % 12;
            int q = clamp((int) (inputs[CHORD_INPUT].getVoltage() * 0.8f), 0, 7);
            if (r != inRoot || q != inQual) { inRoot = r; inQual = q; chordDirty = true; }
        }
        if (rstTrig.process(inputs[RESET_INPUT].getVoltage()) | cwReset()) { step = -1; }
        int rollN = 1;
        bool clk = cwClock(clkTrig.process(inputs[CLOCK_INPUT].getVoltage()), rollN);
        sinceClock += dt;
        if (clk) { if (sinceClock < 4.f) period = sinceClock; sinceClock = 0.f; }
        if (songFed()) period = songPeriod();
        int st = style();
        if (clk) {
            step = (step + 1) % 16;
            chordStep = false;
            if (chordDirty && !resting()) {
                // MOTION and SPREAD shape the solve: the violin's target register and how much the inner voices may move
                eng.spread = params[SPREAD_PARAM].getValue();
                eng.motion = params[MOTION_PARAM].getValue();
                eng.chord(chordNow(), params[CHAOS_PARAM].getValue(), rnd01());
                chordDirty = false;
                chordStep = true;
                retrig = 0.002f;
                for (int i = 0; i < 4; i++) exprTarget[i] = 0.f;
            }
            bool gate[4]; float frac[4];
            symph::Engine::gates((symph::Style) st, step, chordStep, gate, frac);
            for (int i = 0; i < 4; i++) {
                if (resting()) { gateLeft[i] = 0.f; continue; }
                if (gate[i]) gateLeft[i] = frac[i] >= 1.f ? 1e9f : frac[i] * period;
                else if (frac[i] < 1.f && st != symph::ADAGIO) gateLeft[i] = std::min(gateLeft[i], 0.f);
            }
            // expression: adagio swells up over ~2 bars after a chord, spiccato pulses on the beat, stabs hit and fall
            for (int i = 0; i < 4; i++) {
                if (st == symph::ADAGIO) exprTarget[i] = 9.f;
                else if (st == symph::SPICCATO) exprTarget[i] = (i == 1 || i == 2) ? (step % 4 == 0 ? 9.5f : 6.f) : 8.f;
                else exprTarget[i] = gate[i] ? 10.f : 0.f;
            }
        }
        float tau = st == symph::ADAGIO ? 32.f * period : st == symph::SPICCATO ? 0.02f : 0.06f;   // ~2 bars for a swell
        float k = 1.f - std::exp(-dt / std::max(1e-3f, tau));
        retrig = std::max(0.f, retrig - dt);
        bool rest = resting();
        for (int i = 0; i < 4; i++) {
            gateLeft[i] -= dt;
            expr[i] += ((rest ? 0.f : exprTarget[i]) - expr[i]) * k;
        }
        outputs[PITCH_OUTPUT].setChannels(4);
        outputs[GATE_OUTPUT].setChannels(4);
        outputs[EXPR_OUTPUT].setChannels(4);
        for (int i = 0; i < 4; i++) {
            bool g = !rest && gateLeft[i] > 0.f && retrig <= 0.f;
            outputs[PITCH_OUTPUT].setVoltage((eng.note[i] - 60) / 12.f, i);
            outputs[GATE_OUTPUT].setVoltage(g ? 10.f : 0.f, i);
            outputs[EXPR_OUTPUT].setVoltage(expr[i], i);
        }
        outputs[BASS_PITCH_OUTPUT].setVoltage((eng.note[0] - 60) / 12.f);
        outputs[BASS_GATE_OUTPUT].setVoltage(!rest && gateLeft[0] > 0.f && retrig <= 0.f ? 10.f : 0.f);
    }

    json_t* dataToJson() override {
        json_t* r = json_object();
        json_t* cs = json_array();
        for (int c = 0; c < 4; c++) {
            json_t* a = json_array();
            for (int p : chords[c]) json_array_append_new(a, json_integer(p));
            json_array_append_new(cs, a);
        }
        json_object_set_new(r, "chords", cs);
        json_object_set_new(r, "pattern", json_integer(curPat));
        return r;
    }
    void dataFromJson(json_t* r) override {
        if (json_t* cs = json_object_get(r, "chords"))
            for (int c = 0; c < 4 && c < (int) json_array_size(cs); c++) {
                json_t* a = json_array_get(cs, c);
                std::vector<int> v;
                for (size_t i = 0; i < json_array_size(a); i++) v.push_back(((int) json_integer_value(json_array_get(a, i)) % 12 + 12) % 12);
                if (!v.empty()) chords[c] = v;
            }
        if (json_t* p = json_object_get(r, "pattern")) curPat = clamp((int) json_integer_value(p), 0, 7);
        chordDirty = true;
    }
};

// a chord's name from its pitch classes (root first): Dm, Bb, F7, Gsus4, A5 ...
static std::string chordName(const std::vector<int>& pcs) {
    if (pcs.empty()) return "-";
    int r = pcs[0];
    bool has[12] = {};
    for (int p : pcs) has[((p - r) % 12 + 12) % 12] = true;
    std::string q = has[4] ? "" : has[3] ? "m" : has[5] ? "sus4" : has[2] ? "sus2" : "5";
    if (has[10]) q += "7"; else if (has[11]) q += "maj7";
    if (has[2] && (has[3] || has[4])) q += "9";
    return std::string(kNote[r]) + q;
}

inline void syText(NVGcontext* vg, float x, float y, float size, NVGcolor c, int align, const std::string& t) {
    std::shared_ptr<window::Font> font = APP->window->uiFont;
    if (!font) return;
    nvgFontFaceId(vg, font->handle);
    nvgFontSize(vg, size);
    nvgTextLetterSpacing(vg, 0.f);
    nvgTextAlign(vg, align);
    nvgFillColor(vg, c);
    nvgText(vg, x, y, t.c_str(), NULL);
}

// POLISH LOOK (Dec 17 2026, Nick's approved mock-up Symphonics_polish_v1, mocks/POLISH_STANDARD.md): MTX-DRUM's look, see
// PolishTheme.hpp: one orange (#ff7a00) for lit / on things, the value arcs and the strip fills; everything else neutral
// grey; no outlines or frames. Its local `oled` namespace hides ::oled for the code after it in this file only.
#include "PolishTheme.hpp"

// the display: the chord, the four notes, and a bar per voice for its gate / swell
// (POLISH LOOK: the four string colours are gone: names dim grey, notes light grey, the score orange)

// (Nov 17 2026, Nick: "symphonics needs upgrade to look as well") the chord and style on top, the four strings with their
// notes in their colours, and a live score under them: four lanes that scroll with the music, lit while a string plays,
// brighter the harder it bows (EXPR), with a line where the chord changed.
struct SyDisplay : TransparentWidget {
    Symphonics* m = NULL;
    static const int kN = 96;
    float hist[4][kN] = {};     // 0 = silent, else the string's expression 0.15..1
    bool mark[kN] = {};         // the chord changed in this slice
    int wpos = 0;
    double lastT = 0.0;
    std::string lastChord;
    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer != 1) return;
        NVGcontext* vg = args.vg;
        float W = box.size.x, H = box.size.y;
        oled::box(args, W, H);
        std::string ch = m ? (m->resting() ? std::string("REST") : chordName(m->chordNow())) : std::string("Dm9");
        syText(vg, 4.f, 11.f, 13.f, oled::amber(), NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE, ch);
        syText(vg, W - 4.f, 11.f, 6.f, oled::amber(190), NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE, kStyleName[m ? m->style() : 0]);
        // one slice of history about 24 times a second (the screen's own clock: nothing runs on the audio thread)
        double now = system::getTime();
        if (m && now - lastT >= 1.0 / 24.0) {
            lastT = now;
            for (int i = 0; i < 4; i++) hist[i][wpos] = m->gateLeft[i] > 0.f ? 0.15f + 0.85f * clamp(m->expr[i] / 10.f, 0.f, 1.f) : 0.f;
            mark[wpos] = ch != lastChord; lastChord = ch;
            wpos = (wpos + 1) % kN;
        }
        static const char* const VN[4] = {"CB", "VC", "VA", "VN"};
        static const int DEMO[4] = {38, 50, 57, 74};
        float colW = (W - 8.f) / 4.f;
        for (int i = 0; i < 4; i++) {
            float x = 4.f + i * colW;
            int n = m ? m->eng.note[i] : DEMO[i];
            char t[8];
            snprintf(t, sizeof t, "%s%d", kNote[n % 12], n / 12 - 1);
            bool on = m ? m->gateLeft[i] > 0.f : i != 2;
            syText(vg, x, 23.f, 5.f, oled::dim(), NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE, VN[i]);
            syText(vg, x + 9.f, 23.f, 7.f, on ? oled::amber() : oled::dim(), NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE, t);
        }
        // the live score: VN on top, CB at the bottom
        float y0 = 30.f, y1 = H - 4.f, lh = (y1 - y0) / 4.f, cw = (W - 8.f) / kN;
        for (int i = 0; i < 4; i++) {
            float ly = y0 + (3 - i) * lh;
            nvgBeginPath(vg); nvgRect(vg, 4.f, ly + lh * 0.5f - 0.25f, W - 8.f, 0.5f); nvgFillColor(vg, oled::grey(0xb4, 45)); nvgFill(vg);
            for (int k = 0; k < kN; k++) {
                int idx = (wpos + k) % kN;
                float v = m ? hist[i][idx] : (((k / (6 + 3 * i)) + i) % 3 ? 0.35f + 0.6f * std::fabs(std::sin(k * 0.07f + i)) : 0.f);
                if (v <= 0.f) continue;
                nvgBeginPath(vg); nvgRect(vg, 4.f + k * cw, ly + 1.f, cw + 0.2f, lh - 2.f);
                { NztAccentOff off; nvgFillColor(vg, nztFire(0.15f + 0.85f * k / (float) kN, (int) (60 + 195 * v))); nvgFill(vg); }   // FIRE (Dec 17 2026): deep red (oldest) .. pale (now)
            }
        }
        for (int k = 0; k < kN; k++) {
            bool mk = m ? mark[(wpos + k) % kN] : (k == 30 || k == 62);
            if (mk) { nvgBeginPath(vg); nvgRect(vg, 4.f + k * cw, y0, 0.8f, y1 - y0); nvgFillColor(vg, oled::amber(170)); nvgFill(vg); }
        }
    }
};

// the NoiZee dress: a lit ring round each knob, section plates
struct SyRing : TransparentWidget {
    Module* module = NULL;
    int param = 0;
    float width = 1.8f;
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
// POLISH LOOK: the header title, narrow-module form (TITLE rule, Nick's approved mock Symphonics_polish_v1): the name in
// white bold, centred and shrunk to clear the screw spots (SVG size 10.8, spacing 2.13), the description centred on a
// small grey second line (SVG size 4.6, spacing 1.0). Positions in Rack px from the mock (DejaVu Sans / Bold metrics).
struct SyTitle : TransparentWidget {
    void draw(const DrawArgs& args) override {   // HEADER TITLE (Dec 17 2026): the one shared rule (NztTitleFont.hpp)
        nztHeaderTitle(args.vg, this, "SYMPHONICS", "ORCHESTRAL LAYER");
    }
};
// POLISH LOOK: the face below follows the light panel again (PolishTheme.hpp turned the map off for the screens above)
#define nvgFillColor(vg, c) nztFillColorMapped(vg, c)
#define nvgStrokeColor(vg, c) nztStrokeColorMapped(vg, c)
static void syPlate(NVGcontext* vg, float x, float y, float w, float h) {   // (POLISH LOOK: its warm edge dropped)
    nvgBeginPath(vg); nvgRoundedRect(vg, x, y, w, h, mm2px(1.f));
    nvgFillColor(vg, nvgRGB(0x0e, 0x0e, 0x0e)); nvgFill(vg);
}

static const float PW = 60.96f;   // 12 HP

struct SymphonicsWidget : ModuleWidget {
    SymphonicsWidget(Symphonics* module) {
        setModule(module);
        addLightSwap(this, "");   // LIGHT PANEL (Dec 5 2026)
        box.size = Vec(mm2px(PW), RACK_GRID_HEIGHT);
        addStdScrews(this);   // polish Nov 29 2026: VCV's screw spots (were 3.5 mm in from each corner)
        addNztFooter(this);
        {   // POLISH LOOK: the header title (narrow form)
            SyTitle* t = createWidget<SyTitle>(Vec(0.f, 0.f));
            t->box.size = Vec(mm2px(PW), mm2px(7.f));
            addChild(t);
        }
        SyDisplay* d = new SyDisplay;
        d->m = module;
        d->box.pos = mm2px(Vec(4.f, 10.5f));
        d->box.size = mm2px(Vec(PW - 8.f, 24.f));   // (taller since the live score)
        addChild(d);
        for (int i = 0; i < 3; i++) {   // style cells
            oled::Cell* c = createParam<oled::Cell>(mm2px(Vec(4.f + i * 17.9f, 36.4f)), module, Symphonics::STYLE_PARAM);
            c->box.size = mm2px(Vec(16.9f, oled::kCellH));
            c->module = module; c->setTo = i; c->label = kStyleName[i]; c->fontSize = 6.f;
            c->keyTint = true; c->keyCol = nztRampCol(i / 2.f);   // COLOUR PASS (Dec 18 2026): yellow -> red
            addParam(c);
        }
        const float KX[3] = {11.5f, PW * 0.5f, PW - 11.5f};
        const int KP[3] = {Symphonics::SPREAD_PARAM, Symphonics::MOTION_PARAM, Symphonics::CHAOS_PARAM};
        for (int i = 0; i < 3; i++) {
            SyRing* r = createWidget<SyRing>(mm2px(Vec(KX[i] - 5.5f, 52.f - 5.5f)));
            r->box.size = mm2px(Vec(11.f, 11.f)); r->module = module; r->param = KP[i];
            addChild(r);
            addParam(createParamCentered<NztGK_S>(mm2px(Vec(KX[i], 52.f)), module, KP[i]));
        }
        const float JX[3] = {11.5f, PW * 0.5f, PW - 11.5f};
        addInput(createInputCentered<SmallJack>(mm2px(Vec(JX[0], 68.f)), module, Symphonics::CLOCK_INPUT));
        addInput(createInputCentered<SmallJack>(mm2px(Vec(JX[1], 68.f)), module, Symphonics::RESET_INPUT));
        addInput(createInputCentered<SmallJack>(mm2px(Vec(JX[2], 68.f)), module, Symphonics::STYLE_INPUT));
        addInput(createInputCentered<SmallJack>(mm2px(Vec(JX[0], 82.f)), module, Symphonics::ROOT_INPUT));
        addInput(createInputCentered<SmallJack>(mm2px(Vec(JX[1], 82.f)), module, Symphonics::CHORD_INPUT));
        addOutput(createOutputCentered<SmallJack>(mm2px(Vec(JX[0], 101.f)), module, Symphonics::PITCH_OUTPUT));
        addOutput(createOutputCentered<SmallJack>(mm2px(Vec(JX[1], 101.f)), module, Symphonics::GATE_OUTPUT));
        addOutput(createOutputCentered<SmallJack>(mm2px(Vec(JX[2], 101.f)), module, Symphonics::EXPR_OUTPUT));
        addOutput(createOutputCentered<SmallJack>(mm2px(Vec(JX[0], 115.f)), module, Symphonics::BASS_PITCH_OUTPUT));
        addOutput(createOutputCentered<SmallJack>(mm2px(Vec(JX[1], 115.f)), module, Symphonics::BASS_GATE_OUTPUT));
        if (module) addChild(songlink::RowBadge::create(box.size, module));
    }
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
        const NVGcolor lab = nvgRGB(0xb0, 0xb0, 0xb0), dim = nvgRGB(0x80, 0x80, 0x80);
        // (POLISH LOOK: the title is SyTitle, a child)
        const NVGcolor org = nvgRGB(0xff, 0xff, 0xff);   // POLISH LOOK: the output captions white, as the house OUT captions (were orange)
        syPlate(vg, mm2px(3.6f), mm2px(43.2f), w - mm2px(7.2f), mm2px(15.f));     // the knobs
        syPlate(vg, mm2px(3.6f), mm2px(59.4f), w - mm2px(7.2f), mm2px(28.2f));    // in
        syPlate(vg, mm2px(3.6f), mm2px(90.f), w - mm2px(7.2f), mm2px(30.6f));     // out
        const char* KN[3] = {"SPREAD", "MOTION", "CHAOS"};
        const float KX[3] = {11.5f, PW * 0.5f, PW - 11.5f};
        for (int i = 0; i < 3; i++) syText(vg, mm2px(KX[i]), mm2px(45.6f), 5.5f, lab, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, KN[i]);
        const float JX[3] = {11.5f, PW * 0.5f, PW - 11.5f};
        const char* L1[3] = {"CLOCK", "RESET", "STYLE"};
        const char* L2[2] = {"ROOT", "CHORD"};
        const char* L3[3] = {"PITCH", "GATE", "EXPR"};
        const char* L4[2] = {"BASS", "B.GATE"};
        for (int i = 0; i < 3; i++) syText(vg, mm2px(JX[i]), mm2px(62.5f), 5.5f, lab, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, L1[i]);
        for (int i = 0; i < 2; i++) syText(vg, mm2px(JX[i]), mm2px(76.5f), 5.5f, lab, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, L2[i]);
        for (int i = 0; i < 3; i++) syText(vg, mm2px(JX[i]), mm2px(95.5f), 5.5f, org, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, L3[i]);   // the outputs (POLISH LOOK: white)
        for (int i = 0; i < 2; i++) syText(vg, mm2px(JX[i]), mm2px(109.5f), 5.5f, org, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, L4[i]);
        syText(vg, mm2px(JX[2]), mm2px(79.f), 5.f, dim, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, "IN");
        syText(vg, mm2px(JX[2]), mm2px(112.f), 5.f, org, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, "OUT");
        ModuleWidget::draw(args);
    }
    void appendContextMenu(Menu* menu) override { addLightMenu(menu, module); }   // LIGHT PANEL (Dec 5 2026)
};

}  // namespace

Model* modelSynTHBloKSymphonics = createModel<WithLight<Symphonics>, SymphonicsWidget>("Symphonics");
