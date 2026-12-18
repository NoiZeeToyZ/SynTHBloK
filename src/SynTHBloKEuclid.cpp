// ============================================================================
// SynTHBloK-E  EUCLID MODULE
//  Four independent Euclidean rhythm channels from one clock.
//  Each channel: STEPS (1..32), HITS (0..STEPS), ROTATE (0..STEPS-1).
//  Different STEPS per channel gives polyrhythms. Outputs are 10 V trigger pulses
//  (10 ms) that drive Kick, Snare/Hat, Quad gates, Player run, etc.
//  RESET restarts all channels on the next clock. RUN (if patched) must be high.
// ============================================================================
#include "plugin.hpp"
#include "SynTHBloKEuclid_layout.hpp"
#include "BoldFont.hpp"   // POLISH LOOK: the bold header title
#include <cmath>

struct SynTHBloKEuclid : Module {
    enum ParamIds { PARAMS_START, NUM_PARAMS = 12 };   // ch*3 + {steps, hits, rotate}
    enum InputIds { CLOCK_INPUT, RESET_INPUT, RUN_INPUT, NUM_INPUTS };
    enum OutputIds { CH1_OUTPUT, CH2_OUTPUT, CH3_OUTPUT, CH4_OUTPUT, NUM_OUTPUTS };
    enum LightIds { ENUMS(KNOB_LIGHT, 12 * 3), ENUMS(JACK_LIGHT, 7 * 3), NUM_LIGHTS };

    dsp::SchmittTrigger clkTrig, rstTrig;
    dsp::PulseGenerator pulse[4];
    int step[4] = {0, 0, 0, 0};
    bool pendingReset = false;
    float flash[4] = {0.f, 0.f, 0.f, 0.f};

    SynTHBloKEuclid() {
        config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, NUM_LIGHTS);
        for (int c = 0; c < 4; c++) {
            std::string ch = "Ch " + std::to_string(c + 1) + " ";
            configParam(c * 3 + 0, 1.f, 32.f, 16.f, ch + "steps");
            configParam(c * 3 + 1, 0.f, 32.f, c == 0 ? 4.f : (c == 1 ? 5.f : (c == 2 ? 7.f : 3.f)), ch + "hits");
            configParam(c * 3 + 2, 0.f, 31.f, 0.f, ch + "rotate");
            for (int k = 0; k < 3; k++) paramQuantities[c * 3 + k]->snapEnabled = true;
            configOutput(CH1_OUTPUT + c, ch + "trigger");
        }
        configInput(CLOCK_INPUT, "Clock");
        configInput(RESET_INPUT, "Reset");
        configInput(RUN_INPUT, "Run (gate; unpatched = always running)");
    }

    // deep yellow -> yellow-orange -> orange -> orange-red -> red -> deep red -> deep dark red -> darker reds -> ember
    static void ledRamp(float w, float& r, float& g, float& b) {
        static const float C[10][3] = {
            {1.00f, 0.72f, 0.00f}, {1.00f, 0.55f, 0.00f}, {1.00f, 0.38f, 0.00f},
            {1.00f, 0.20f, 0.00f}, {1.00f, 0.04f, 0.00f}, {0.70f, 0.00f, 0.00f},
            {0.28f, 0.00f, 0.00f}, {0.16f, 0.00f, 0.00f}, {0.08f, 0.00f, 0.00f}, {0.03f, 0.00f, 0.00f}};
        float p = clamp(w, 0.f, 1.f) * 9.f;
        int i = (int)p; if (i > 8) i = 8;
        float f = p - (float)i;
        r = C[i][0] + (C[i + 1][0] - C[i][0]) * f;
        g = C[i][1] + (C[i + 1][1] - C[i][1]) * f;
        b = C[i][2] + (C[i + 1][2] - C[i][2]) * f;
    }
    inline void setParamLED(int baseId, float x) {
        float rr, gg, bb; ledRamp(x, rr, gg, bb);
        lights[baseId + 0].setSmoothBrightness(rr, 1);
        lights[baseId + 1].setSmoothBrightness(gg, 1);
        lights[baseId + 2].setSmoothBrightness(bb, 1);
    }
    inline void setSignalLED(int baseId, float v) {
        float n = clamp(v / 5.f, -1.f, 1.f);
        if (n < 0.f) {
            lights[baseId + 2].setSmoothBrightness(-n, 1);
            lights[baseId + 0].setSmoothBrightness(0.f, 1);
            lights[baseId + 1].setSmoothBrightness(0.f, 1);
        } else {
            lights[baseId + 0].setSmoothBrightness(n, 1);
            lights[baseId + 1].setSmoothBrightness(n * 0.6f, 1);
            lights[baseId + 2].setSmoothBrightness(0.f, 1);
        }
    }

    void onReset() override {
        for (int c = 0; c < 4; c++) { step[c] = 0; pulse[c].reset(); }
        pendingReset = false;
    }

    // Euclidean test: is there a hit on step i? (evenly spread, then rotated)
    static bool hitAt(int i, int steps, int hits, int rot) {
        if (hits <= 0) return false;
        if (hits >= steps) return true;
        int k = (i + rot) % steps;
        return ((k * hits) % steps) < hits;
    }

    void process(const ProcessArgs& args) override {
        bool running = !inputs[RUN_INPUT].isConnected() || inputs[RUN_INPUT].getVoltage() >= 1.f;
        if (rstTrig.process(inputs[RESET_INPUT].getVoltage())) pendingReset = true;

        if (clkTrig.process(inputs[CLOCK_INPUT].getVoltage()) && running) {
            if (pendingReset) { for (int c = 0; c < 4; c++) step[c] = 0; pendingReset = false; }
            for (int c = 0; c < 4; c++) {
                int steps = clamp((int)std::round(params[c * 3 + 0].getValue()), 1, 32);
                int hits = clamp((int)std::round(params[c * 3 + 1].getValue()), 0, steps);
                int rot = clamp((int)std::round(params[c * 3 + 2].getValue()), 0, steps - 1);
                if (step[c] >= steps) step[c] = 0;
                if (hitAt(step[c], steps, hits, rot)) { pulse[c].trigger(0.010f); flash[c] = 1.f; }
                step[c] = (step[c] + 1) % steps;
            }
        }

        for (int c = 0; c < 4; c++) {
            float v = pulse[c].process(args.sampleTime) ? 10.f : 0.f;
            outputs[CH1_OUTPUT + c].setVoltage(v);
            flash[c] = std::max(0.f, flash[c] - args.sampleTime / 0.12f);
        }

        // LEDs: knobs by position, jacks by signal (outputs hold a short flash so hits stay visible)
        static const float maxv[3] = {32.f, 32.f, 31.f};
        for (int i = 0; i < 12; i++) {
            float lo = paramQuantities[i]->getMinValue(), hi = paramQuantities[i]->getMaxValue();
            setParamLED(KNOB_LIGHT + i * 3, (params[i].getValue() - lo) / std::max(1e-6f, hi - lo));
        }
        (void)maxv;
        setSignalLED(JACK_LIGHT + 0 * 3, inputs[CLOCK_INPUT].getVoltage());
        setSignalLED(JACK_LIGHT + 1 * 3, inputs[RESET_INPUT].getVoltage());
        setSignalLED(JACK_LIGHT + 2 * 3, inputs[RUN_INPUT].isConnected() ? inputs[RUN_INPUT].getVoltage() : 0.f);
        for (int c = 0; c < 4; c++) setSignalLED(JACK_LIGHT + (3 + c) * 3, flash[c] * 5.f);
    }
};

template <typename TBase>
struct MicroLightEU : TinyLight<TBase> {
    MicroLightEU() { this->box.size = mm2px(Vec(0.9f, 0.9f)); }
};

// ---- POLISH LOOK (Dec 16 2026, Nick's approved mock-up mocks/Euclid_polish_v1, rules mocks/POLISH_STANDARD.md): one accent
// #ff7a00 for lit / on things and the knob value arcs, everything else neutral grey, no frames; the one-line header title.
// Local copies of PolishTheme.hpp's parts (that header needs the MTX UI headers), so the shared headers stay as they are.
// Jack rings keep RingPort's colouring (src/JackRings.hpp: audio out orange, audio in gold, the rest grey). ----
namespace {
// GrayKnob (same knob, same ring found from the panel's orange circle / tick-only ring), its value ring drawn on a NEUTRAL
// dim track (was dim orange): grey all round, orange from the minimum up to the value.
// The "tick-only" ring (NztGrayKnob.hpp's ringTickOnly modules: a thin ring just outside the knob) is looked up here once
// the module widget knows its model: GrayKnob looks while the widget is still being built, before Rack sets the model.
template <int K>
struct PLKnob : nztgk::GrayKnob<K> {
    bool plTickTried = false;
    void plTickRing() {
        if (plTickTried || this->ringR > 0.f) return;
        app::ModuleWidget* mw = this->template getAncestorOfType<app::ModuleWidget>();
        if (!mw || !mw->model) return;
        plTickTried = true;
        if (this->parent == mw && nztgk::ringTickOnly(mw->model->slug)) {
            this->ringR = 0.5f * this->box.size.x + mm2px(0.48f);
            this->ringW = mm2px(0.5f);
        }
    }
    void drawLayer(const widget::Widget::DrawArgs& args, int layer) override {
        rack::app::SvgKnob::drawLayer(args, layer);
        if (layer == 1) plTickRing();
        if (layer != 1 || this->ringR <= 0.f) return;
        engine::ParamQuantity* pq = this->getParamQuantity();
        float v = pq ? clamp(pq->getScaledValue(), 0.f, 1.f) : 0.5f;
        float cx = 0.5f * this->box.size.x, cy = 0.5f * this->box.size.y;
        float a0 = (float) M_PI * 0.75f, a1 = (float) M_PI * 2.25f;
        nvgLineCap(args.vg, NVG_ROUND);
        nvgStrokeWidth(args.vg, this->ringW);
        nvgBeginPath(args.vg);
        nvgArc(args.vg, cx, cy, this->ringR, a0, a1, NVG_CW);
        nvgStrokeColor(args.vg, nvgRGBA(0xb4, 0xb4, 0xb4, 40));
        nvgStroke(args.vg);
        if (v > 0.001f) {
            nvgBeginPath(args.vg);
            nvgArc(args.vg, cx, cy, this->ringR, a0, a0 + (a1 - a0) * v, NVG_CW);
            nvgStrokeColor(args.vg, nvgRGB(0xff, 0x7a, 0x00));
            nvgStroke(args.vg);
        }
    }
};
template <int K>
struct PLSnapKnob : PLKnob<K> {
    PLSnapKnob() { this->snap = true; }
};
using PLK_T = PLKnob<0>;
using PLK_S = PLKnob<1>;
using PLK_M = PLKnob<2>;
using PLK_MSnap = PLSnapKnob<2>;

// An RGB status LED (same light ids) in the one orange: brightness = its knob's value (paramId set) or the brightest of
// its three channels; a neutral light-grey lens while off (and in the module browser's preview).
struct PLValueLight : GrayModuleLightWidget {
    int paramId = -1;
    PLValueLight() {
        bgColor = nvgRGB(0xd0, 0xd0, 0xd0);
        addBaseColor(nvgRGB(0xff, 0x7a, 0x00));
    }
    void step() override {
        MultiLightWidget::step();
        float b = 0.f;
        if (module) {
            if (paramId >= 0 && paramId < (int) module->paramQuantities.size() && module->paramQuantities[paramId])
                b = clamp(module->paramQuantities[paramId]->getScaledValue(), 0.f, 1.f);
            else
                for (int i = 0; i < 3; i++) b = std::max(b, module->lights[firstLightId + i].getBrightness());
        }
        setBrightnesses({b});
    }
};
// A light of the given diameter, centred on posPx (a fresh widget's box is infinite, so the size is set before centring).
template <class W>
inline W* plLight(Vec posPx, float dMm, engine::Module* m, int firstLightId) {
    W* l = createWidget<W>(Vec(0.f, 0.f));
    l->box.size = mm2px(Vec(dMm, dMm));
    l->box.pos = posPx.minus(l->box.size.div(2.f));
    l->module = m;
    l->firstLightId = firstLightId;
    return l;
}
inline PLValueLight* plValueLight(Vec posMm, float dMm, engine::Module* m, int firstLightId, int paramId = -1) {
    PLValueLight* l = plLight<PLValueLight>(mm2px(posMm), dMm, m, firstLightId);
    l->paramId = paramId;
    return l;
}
// A single-colour status light (was red / green / yellow): orange when lit, a dark grey lens when off.
struct PLOrangeLight : GrayModuleLightWidget {
    PLOrangeLight() {
        bgColor = nvgRGB(0x3a, 0x3a, 0x3d);
        addBaseColor(nvgRGB(0xff, 0x7a, 0x00));
    }
};

// The house output plate: tonal lift + a SOLID orange 0.3 mm edge (Nick, Dec 16 2026 21:44). Still an NztOutPlate, so
// the LIGHT PANEL swap keeps switching it.
struct PLOutPlate : NztOutPlate {
    void draw(const DrawArgs& a) override {
        const float r = mm2px(1.f);
        nztPlateFill(a.vg, box.size, r, lift, light && !darkCard);   // (Dec 17 2026) light face: the dark plate of mock A
        nvgBeginPath(a.vg);
        const float sw = mm2px(0.3f);
        nvgRoundedRect(a.vg, sw * 0.5f, sw * 0.5f, box.size.x - sw, box.size.y - sw, r);
        nvgStrokeColor(a.vg, nvgRGB(0xff, 0x7a, 0x00));
        nvgStrokeWidth(a.vg, sw);
        nvgStroke(a.vg);
    }
};
inline PLOutPlate* plOutPlate(app::ModuleWidget* mw, float x0, float y0, float x1, float y1, int lift = 13) {
    PLOutPlate* p = createWidget<PLOutPlate>(mm2px(Vec(x0, y0)));
    p->lift = lift;
    p->box.size = mm2px(Vec(x1 - x0, y1 - y0));
    mw->addChild(p);
    return p;
}

// The header title (approved 21:17). One line (PolishTheme.hpp's PTTitle): the name in white bold at x 11.5 mm, then a
// small grey spaced description on the same baseline. Narrow form (`narrow`): the name centred on the panel, the
// description centred on a small second line under it (POLISH_STANDARD TITLE rule for narrow modules).
struct PLTitle : TransparentWidget {
    const char* name = "";
    const char* desc = "";
    bool narrow = false;
    float nameSize = 13.2f, nameLs = 2.6f, nameBase = 12.3f;   // narrow form: SVG font size, spacing, baseline (px)
    void draw(const DrawArgs& args) override {   // HEADER TITLE (Dec 17 2026): the one shared rule (NztTitleFont.hpp)
        nztHeaderTitle(args.vg, this, name, desc);
    }
    static PLTitle* create(const char* name, const char* desc) {   // one line, at mm (11.5, 0)
        PLTitle* t = createWidget<PLTitle>(mm2px(Vec(11.5f, 0.f)));
        t->box.size = mm2px(Vec(130.f, 7.f));
        t->name = name; t->desc = desc;
        return t;
    }
    static PLTitle* createNarrow(float panelWmm, const char* name, const char* desc) {   // centred, two lines
        PLTitle* t = createWidget<PLTitle>(Vec(0.f, 0.f));
        t->box.size = Vec(mm2px(panelWmm), mm2px(7.f));
        t->name = name; t->desc = desc; t->narrow = true;
        return t;
    }
};
} // namespace

struct SynTHBloKEuclidWidget : ModuleWidget {
    SynTHBloKEuclidWidget(SynTHBloKEuclid* module) {
        setModule(module);
        setPanel(APP->window->loadSvg(asset::plugin(pluginInstance, "res/SynTHBloKEuclid.svg")));
        using namespace rack::componentlibrary;

        // Panel polish (Nov 29 2026): VCV's standard screw spots + the NoiZee ToYz lettering on the bottom rail
        addStdScrews(this);
        addNztFooter(this);
        addLightSwap(this, "res/SynTHBloKEuclid.svg");   // LIGHT PANEL (Dec 5 2026): the menu's light face
        addChild(PLTitle::createNarrow(EUL::PANEL_W, "EUCLID", "4-CH RHYTHMS"));   // POLISH LOOK: the header title (was in the panel SVG)

        for (int r = 0; r < 4; r++)
            for (int c = 0; c < 3; c++) {
                addChild(plValueLight(Vec(EUL::KX[c], EUL::KY[r] - 4.8f), 0.9f, module, SynTHBloKEuclid::KNOB_LIGHT + (r * 3 + c) * 3, r * 3 + c));   // POLISH LOOK: orange = the knob's position
                addParam(createParamCentered<PLK_T>(mm2px(Vec(EUL::KX[c], EUL::KY[r])), module, r * 3 + c));
            }
        for (int j = 0; j < 3; j++) {
            addChild(plValueLight(Vec(EUL::KX[j], EUL::IN_Y + 5.2f), 0.9f, module, SynTHBloKEuclid::JACK_LIGHT + j * 3));   // POLISH LOOK: orange = the signal
            addInput(createInputCentered<BlackJack>(mm2px(Vec(EUL::KX[j], EUL::IN_Y)), module, SynTHBloKEuclid::CLOCK_INPUT + j));
        }
        // ALIGN (Dec 17 2026, Nick): the GATE OUTPUTS row sits on DELAY's bottom-row line, 115.6 mm (was EUL::OUT_Y 113.6);
        // its LEDs go just above the jacks (DELAY's CV-LED spacing, 4.6 mm) so the CH captions under them keep their place.
        const float kOutY = 115.6f;
        for (int j = 0; j < 4; j++) {
            addChild(plValueLight(Vec(EUL::OX[j], kOutY - 4.6f), 0.9f, module, SynTHBloKEuclid::JACK_LIGHT + (3 + j) * 3));   // POLISH LOOK: orange = the hit
            addOutput(createOutputCentered<BlackJack>(mm2px(Vec(EUL::OX[j], kOutY)), module, SynTHBloKEuclid::CH1_OUTPUT + j));
        }
    }
    void appendContextMenu(Menu* menu) override { addLightMenu(menu, module); }   // LIGHT PANEL (Dec 5 2026)
};

Model* modelSynTHBloKEuclid = createModel<WithLight<SynTHBloKEuclid>, SynTHBloKEuclidWidget>("Euclid");
