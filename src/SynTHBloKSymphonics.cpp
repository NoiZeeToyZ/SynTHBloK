#include "plugin.hpp"
#include "SongLink.hpp"
#include "OledUi.hpp"
#include "Symphonics_dsp.hpp"
#include "Matrix8_ui.hpp"
#include "JackLed.hpp"
#include "BoldFont.hpp"
#include "NztSoftKey.hpp"
#define NZT_SOFT_KEYS

namespace {

static const char* const kStyleName[3] = {"ADAGIO", "SPICCATO", "STABS"};
static const char* const kNote[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};

static const int kQual[8][4] = {{0, 3, 7, -1}, {0, 4, 7, -1}, {0, 3, 7, 10}, {0, 4, 7, 10}, {0, 4, 7, 11}, {0, 2, 7, -1}, {0, 5, 7, -1}, {0, 7, -1, -1}};

struct Symphonics : Module, songlink::Member {
    enum ParamId { STYLE_PARAM, SPREAD_PARAM, MOTION_PARAM, CHAOS_PARAM, NUM_PARAMS };
    enum InputId { CLOCK_INPUT, RESET_INPUT, ROOT_INPUT, CHORD_INPUT, STYLE_INPUT, NUM_INPUTS };
    enum OutputId { PITCH_OUTPUT, GATE_OUTPUT, EXPR_OUTPUT, BASS_PITCH_OUTPUT, BASS_GATE_OUTPUT, VIOLIN_GATE_OUTPUT, CELLO_GATE_OUTPUT, VIOLIN_PITCH_OUTPUT, CELLO_PITCH_OUTPUT, VIOLIN_EXPR_OUTPUT, VIOLA_PITCH_OUTPUT, VIOLA_GATE_OUTPUT, VIOLA_EXPR_OUTPUT, CELLO_EXPR_OUTPUT, BASS_EXPR_OUTPUT, NUM_OUTPUTS };

    symph::Engine eng;
    std::vector<int> chords[4];
    int curPat = 0;
    bool chordDirty = true;
    int inRoot = -1, inQual = -1;
    dsp::SchmittTrigger clkTrig, rstTrig;
    int step = -1;
    float sinceClock = 10.f, period = 0.125f;
    float gateLeft[4] = {0, 0, 0, 0};
    float expr[4] = {0, 0, 0, 0}, exprTarget[4] = {0, 0, 0, 0};
    bool chordStep = false;
    float retrig = 0.f;
    uint32_t rng = 12345u;
    float rnd01() { rng = rng * 1664525u + 1013904223u; return (rng >> 8) / 16777216.f; }

    Symphonics() {
        config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, 0);
        songlink::join(this, this, "SYMPH", 8, false);
        songFollowSetup(CLOCK_INPUT, -1);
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
        configOutput(VIOLIN_GATE_OUTPUT, "Violin gate");
        configOutput(CELLO_GATE_OUTPUT, "Cello gate");
        configOutput(VIOLIN_PITCH_OUTPUT, "Violin pitch (1V/oct)");
        configOutput(CELLO_PITCH_OUTPUT, "Cello pitch (1V/oct)");
        configOutput(VIOLIN_EXPR_OUTPUT, "Violin expression (0-10 V)");
        configOutput(VIOLA_PITCH_OUTPUT, "Viola pitch (1V/oct)");
        configOutput(VIOLA_GATE_OUTPUT, "Viola gate");
        configOutput(VIOLA_EXPR_OUTPUT, "Viola expression (0-10 V)");
        configOutput(CELLO_EXPR_OUTPUT, "Cello expression (0-10 V)");
        configOutput(BASS_EXPR_OUTPUT, "Contrabass expression (0-10 V)");
        chords[0] = {2, 5, 9}; chords[1] = {10, 2, 5}; chords[2] = {5, 9, 0}; chords[3] = {0, 4, 7};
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

            for (int i = 0; i < 4; i++) {
                if (st == symph::ADAGIO) exprTarget[i] = 9.f;
                else if (st == symph::SPICCATO) exprTarget[i] = (i == 1 || i == 2) ? (step % 4 == 0 ? 9.5f : 6.f) : 8.f;
                else exprTarget[i] = gate[i] ? 10.f : 0.f;
            }
        }
        float tau = st == symph::ADAGIO ? 32.f * period : st == symph::SPICCATO ? 0.02f : 0.06f;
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
        outputs[VIOLIN_GATE_OUTPUT].setVoltage(!rest && gateLeft[3] > 0.f && retrig <= 0.f ? 10.f : 0.f);
        outputs[CELLO_GATE_OUTPUT].setVoltage(!rest && gateLeft[1] > 0.f && retrig <= 0.f ? 10.f : 0.f);
        outputs[VIOLIN_PITCH_OUTPUT].setVoltage((eng.note[3] - 60) / 12.f);
        outputs[CELLO_PITCH_OUTPUT].setVoltage((eng.note[1] - 60) / 12.f);
        outputs[VIOLIN_EXPR_OUTPUT].setVoltage(expr[3]);
        outputs[VIOLA_PITCH_OUTPUT].setVoltage((eng.note[2] - 60) / 12.f);
        outputs[VIOLA_GATE_OUTPUT].setVoltage(!rest && gateLeft[2] > 0.f && retrig <= 0.f ? 10.f : 0.f);
        outputs[VIOLA_EXPR_OUTPUT].setVoltage(expr[2]);
        outputs[CELLO_EXPR_OUTPUT].setVoltage(expr[1]);
        outputs[BASS_EXPR_OUTPUT].setVoltage(expr[0]);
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

#include "PolishTheme.hpp"
#include "NztLook.hpp"
#include "NztWordKey.hpp"

struct SyDisplay : TransparentWidget {
    Symphonics* m = NULL;
    static const int kN = 96;
    float hist[4][kN] = {};
    bool mark[kN] = {};
    int wpos = 0;
    double lastT = 0.0;
    std::string lastChord;
    void drawLayer(const DrawArgs& args, int layer) override {
        NztKeepDark keepDark;
        if (layer != 1) return;
        NVGcontext* vg = args.vg;
        float W = box.size.x, H = box.size.y;
        nztGlass(vg, W, H);
        std::string ch = m ? (m->resting() ? std::string("REST") : chordName(m->chordNow())) : std::string("Dm9");
        syText(vg, 4.f, 11.f, 13.f, kNztSnow, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE, ch);
        syText(vg, W - 4.f, 11.f, 6.f, kNztSnow, NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE, kStyleName[m ? m->style() : 0]);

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
            syText(vg, x, 23.f, 5.f, kNztSnow, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE, VN[i]);
            syText(vg, x + 9.f, 23.f, 7.f, on ? kNztSnow : kNztSnow, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE, t);
        }

        float y0 = 30.f, y1 = H - 4.f, lh = (y1 - y0) / 4.f, cw = (W - 8.f) / kN;
        for (int i = 0; i < 4; i++) {
            float ly = y0 + (3 - i) * lh;
            nvgBeginPath(vg); nvgRect(vg, 4.f, ly + lh * 0.5f - 0.25f, W - 8.f, 0.5f); nvgFillColor(vg, oled::grey(0xb4, 45)); nvgFill(vg);
            for (int k = 0; k < kN; k++) {
                int idx = (wpos + k) % kN;
                float v = m ? hist[i][idx] : (((k / (6 + 3 * i)) + i) % 3 ? 0.35f + 0.6f * std::fabs(std::sin(k * 0.07f + i)) : 0.f);
                if (v <= 0.f) continue;
                nvgBeginPath(vg); nvgRect(vg, 4.f + k * cw, ly + 1.f, cw + 0.2f, lh - 2.f);
                { NztAccentOff off; nvgFillColor(vg, nztFire(0.15f + 0.85f * k / (float) kN, (int) (60 + 195 * v))); nvgFill(vg); }
            }
        }
        for (int k = 0; k < kN; k++) {
            bool mk = m ? mark[(wpos + k) % kN] : (k == 30 || k == 62);
            if (mk) { nvgBeginPath(vg); nvgRect(vg, 4.f + k * cw, y0, 0.8f, y1 - y0); nvgFillColor(vg, oled::amber(170)); nvgFill(vg); }
        }
    }
};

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
        nvgStrokeColor(vg, oled::grey(0xb4, 40)); nvgStrokeWidth(vg, width); nvgStroke(vg);
        if (v > 0.001f) {
            nvgBeginPath(vg); nvgArc(vg, cx, cy, rr, a0, a0 + (a1 - a0) * v, NVG_CW);
            nvgStrokeColor(vg, oled::acc(235)); nvgStrokeWidth(vg, width); nvgStroke(vg);
        }
    }
};

struct SyTitle : TransparentWidget {
    void draw(const DrawArgs& args) override {
        nztHeaderTitle(args.vg, this, "SYMPHONICS", "ORCHESTRAL LAYER");
    }
};

#define nvgFillColor(vg, c) nztFillColorMapped(vg, c)
#define nvgStrokeColor(vg, c) nztStrokeColorMapped(vg, c)
static void syPlate(NVGcontext* vg, float x, float y, float w, float h) {
    nvgBeginPath(vg); nvgRoundedRect(vg, x, y, w, h, mm2px(1.f));
    nvgFillColor(vg, nvgRGB(0x0e, 0x0e, 0x0e)); nvgFill(vg);
}

static const float PW = 60.96f;

static const float kSyJX[4] = {10.5f, 25.98f, 38.18f, 50.38f}, kSyJY = 70.6f, kSyJD = 11.4f;
static const int kSyIn[5] = {Symphonics::CLOCK_INPUT, Symphonics::RESET_INPUT, Symphonics::ROOT_INPUT, Symphonics::CHORD_INPUT, Symphonics::STYLE_INPUT};
static const int kSyOut[3][5] = {{Symphonics::PITCH_OUTPUT, Symphonics::BASS_PITCH_OUTPUT, Symphonics::CELLO_PITCH_OUTPUT, Symphonics::VIOLA_PITCH_OUTPUT, Symphonics::VIOLIN_PITCH_OUTPUT},
                                 {Symphonics::GATE_OUTPUT, Symphonics::BASS_GATE_OUTPUT, Symphonics::CELLO_GATE_OUTPUT, Symphonics::VIOLA_GATE_OUTPUT, Symphonics::VIOLIN_GATE_OUTPUT},
                                 {Symphonics::EXPR_OUTPUT, Symphonics::BASS_EXPR_OUTPUT, Symphonics::CELLO_EXPR_OUTPUT, Symphonics::VIOLA_EXPR_OUTPUT, Symphonics::VIOLIN_EXPR_OUTPUT}};

struct SyRows : TransparentWidget {
    void draw(const DrawArgs& args) override {
        NztAccentOff none;
        for (int i = 0; i < 5; i++) {
            NVGcolor c = nztRampCol(i / 4.f);
            c.a = 0.26f;
            nvgBeginPath(args.vg);
            nvgRoundedRect(args.vg, 0.f, mm2px(i * kSyJD), box.size.x, mm2px(10.5f), mm2px(0.8f));
            nvgFillColorRaw(args.vg, c);
            nvgFill(args.vg);
        }
    }
};

struct SymphonicsWidget : ModuleWidget {
    SymphonicsWidget(Symphonics* module) {
        setModule(module);
        addLightSwap(this, "");
        box.size = Vec(mm2px(PW), RACK_GRID_HEIGHT);
        addStdScrews(this);
        addNztFooter(this);
        {
            SyTitle* t = createWidget<SyTitle>(Vec(0.f, 0.f));
            t->box.size = Vec(mm2px(PW), mm2px(7.f));
            addChild(t);
        }
        SyDisplay* d = new SyDisplay;
        d->m = module;
        d->box.pos = mm2px(Vec(4.f, 10.5f));
        d->box.size = mm2px(Vec(PW - 8.f, 24.f));
        fsAddScreen(this, d);
        for (int i = 0; i < 3; i++) {
            FsWord* c = createParam<FsWord>(mm2px(Vec(4.f + i * 17.9f, 36.4f)), module, Symphonics::STYLE_PARAM);
            c->box.size = mm2px(Vec(16.9f, oled::kCellH));
            c->module = module; c->setTo = i; c->label = kStyleName[i]; c->fontSize = 6.f;
            c->keyTint = true; c->keyCol = nztRampCol(i / 2.f);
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
        PTOutPlate* op = createWidget<PTOutPlate>(mm2px(Vec(19.f, 59.4f)));
        op->lift = 0x21 - 0x16;
        op->box.size = mm2px(Vec(38.36f, 61.2f));
        addChild(op);
        SyRows* rows = createWidget<SyRows>(mm2px(Vec(20.f, kSyJY - 6.65f)));
        rows->box.size = mm2px(Vec(36.36f, 57.f));
        addChild(rows);
        for (int i = 0; i < 5; i++) {
            SmallJack* in = createInputCentered<SmallJack>(mm2px(Vec(kSyJX[0], kSyJY + i * kSyJD)), module, kSyIn[i]);
            for (int c = 0; c < 3; c++) addOutput(createOutputCentered<SmallJack>(mm2px(Vec(kSyJX[1 + c], kSyJY + i * kSyJD)), module, kSyOut[c][i]));
            addInput(in);
        }
        if (module) addChild(songlink::RowBadge::create(box.size, module));
    }
    void draw(const DrawArgs& args) override {
        NztLightScope nztScope(this);
        NVGcontext* vg = args.vg;
        float w = box.size.x, h = box.size.y;
        nvgBeginPath(vg); nvgRect(vg, 0, 0, w, h); nvgFillColorRaw(vg, nztFace(nvgRGB(0x11, 0x11, 0x11), nvgRGB(0x2b, 0x2b, 0x2b))); nvgFill(vg);
        if (!nztLightNow()) { nvgFillPaint(vg, nvgLinearGradient(vg, 0, 0, 0, h, nvgRGBA(255, 255, 255, 9), nvgRGBA(0, 0, 0, 41))); nvgFill(vg); }
        nvgBeginPath(vg); nvgRect(vg, 0, mm2px(7.f) - 0.45f, w, 0.9f); nvgFillColor(vg, nvgRGBA(255, 122, 0, 190)); nvgFill(vg);
        float ci = mm2px(2.5f);
        nvgBeginPath(vg); nvgRoundedRect(vg, ci, mm2px(9.f), w - 2.f * ci, mm2px(113.f), mm2px(1.2f));
        nvgFillColor(vg, nvgRGB(0x16, 0x16, 0x16)); nvgFill(vg);
        const NVGcolor lab = nvgRGB(0xb0, 0xb0, 0xb0), dim = nvgRGB(0x80, 0x80, 0x80);

        const NVGcolor org = nvgRGB(0xff, 0xff, 0xff);
        syPlate(vg, mm2px(3.6f), mm2px(43.2f), w - mm2px(7.2f), mm2px(15.f));
        syPlate(vg, mm2px(3.6f), mm2px(59.4f), mm2px(13.8f), mm2px(61.2f));
        const char* KN[3] = {"SPREAD", "MOTION", "CHAOS"};
        const float KX[3] = {11.5f, PW * 0.5f, PW - 11.5f};
        for (int i = 0; i < 3; i++) syText(vg, mm2px(KX[i]), mm2px(45.3f), 7.f, lab, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, KN[i]);
        static const char* const IN[5] = {"CLOCK", "RESET", "ROOT", "CHORD", "STYLE"};
        static const char* const OUT[3][5] = {{"PITCH", "BASS", "CELLO", "VIOLA", "VIOLIN"}, {"GATE", "B.GATE", "C.GATE", "VA.GATE", "V.GATE"}, {"EXPR", "B.EXPR", "C.EXPR", "VA.EXPR", "V.EXPR"}};
        syText(vg, mm2px(kSyJX[0]), mm2px(61.8f), 9.f, dim, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, "IN");
        for (int i = 0; i < 5; i++) syText(vg, mm2px(kSyJX[0]), mm2px(kSyJY + i * kSyJD - 5.1f), 7.f, lab, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, IN[i]);
        ModuleWidget::draw(args);
        NztKeepDark keepDark;
        syText(vg, mm2px(kSyJX[2]), mm2px(61.8f), 9.f, org, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, "OUT");
        for (int c = 0; c < 3; c++) for (int i = 0; i < 5; i++) syText(vg, mm2px(kSyJX[1 + c]), mm2px(kSyJY + i * kSyJD - 5.1f), 7.f, org, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, OUT[c][i]);
    }
    void appendContextMenu(Menu* menu) override { addLightMenu(menu, module); }
};

}

Model* modelSynTHBloKSymphonics = createModel<WithLight<Symphonics>, SymphonicsWidget>("Symphonics");
