#include "plugin.hpp"
#include "SynTHBloKEuclid_layout.hpp"
#include "BoldFont.hpp"
#include <cmath>

struct SynTHBloKEuclid : Module {
    enum ParamIds { PARAMS_START, NUM_PARAMS = 12 };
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

namespace {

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

struct PLOrangeLight : GrayModuleLightWidget {
    PLOrangeLight() {
        bgColor = nvgRGB(0x3a, 0x3a, 0x3d);
        addBaseColor(nvgRGB(0xff, 0x7a, 0x00));
    }
};

struct PLOutPlate : NztOutPlate {
    void draw(const DrawArgs& a) override {
        const float r = mm2px(1.f);
        nztPlateFill(a.vg, box.size, r, lift, light && !darkCard);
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

struct PLTitle : TransparentWidget {
    const char* name = "";
    const char* desc = "";
    bool narrow = false;
    float nameSize = 13.2f, nameLs = 2.6f, nameBase = 12.3f;
    void draw(const DrawArgs& args) override {
        nztHeaderTitle(args.vg, this, name, desc);
    }
    static PLTitle* create(const char* name, const char* desc) {
        PLTitle* t = createWidget<PLTitle>(mm2px(Vec(11.5f, 0.f)));
        t->box.size = mm2px(Vec(130.f, 7.f));
        t->name = name; t->desc = desc;
        return t;
    }
    static PLTitle* createNarrow(float panelWmm, const char* name, const char* desc) {
        PLTitle* t = createWidget<PLTitle>(Vec(0.f, 0.f));
        t->box.size = Vec(mm2px(panelWmm), mm2px(7.f));
        t->name = name; t->desc = desc; t->narrow = true;
        return t;
    }
};
}

struct SynTHBloKEuclidWidget : ModuleWidget {
    SynTHBloKEuclidWidget(SynTHBloKEuclid* module) {
        setModule(module);
        setPanel(APP->window->loadSvg(asset::plugin(pluginInstance, "res/SynTHBloKEuclid.svg")));
        using namespace rack::componentlibrary;

        addStdScrews(this);
        addNztFooter(this);
        addLightSwap(this, "res/SynTHBloKEuclid.svg");
        addChild(PLTitle::createNarrow(EUL::PANEL_W, "EUCLID", "4-CH RHYTHMS"));

        for (int r = 0; r < 4; r++)
            for (int c = 0; c < 3; c++) {
                addChild(plValueLight(Vec(EUL::KX[c], EUL::KY[r] - 4.8f), 0.9f, module, SynTHBloKEuclid::KNOB_LIGHT + (r * 3 + c) * 3, r * 3 + c));
                addParam(createParamCentered<PLK_T>(mm2px(Vec(EUL::KX[c], EUL::KY[r])), module, r * 3 + c));
            }
        for (int j = 0; j < 3; j++) {
            addChild(plValueLight(Vec(EUL::KX[j], EUL::IN_Y + 5.2f), 0.9f, module, SynTHBloKEuclid::JACK_LIGHT + j * 3));
            addInput(createInputCentered<BlackJack>(mm2px(Vec(EUL::KX[j], EUL::IN_Y)), module, SynTHBloKEuclid::CLOCK_INPUT + j));
        }

        const float kOutY = 115.6f;
        for (int j = 0; j < 4; j++) {
            addChild(plValueLight(Vec(EUL::OX[j], kOutY - 4.6f), 0.9f, module, SynTHBloKEuclid::JACK_LIGHT + (3 + j) * 3));
            addOutput(createOutputCentered<BlackJack>(mm2px(Vec(EUL::OX[j], kOutY)), module, SynTHBloKEuclid::CH1_OUTPUT + j));
        }
    }
    void appendContextMenu(Menu* menu) override { addLightMenu(menu, module); }
};

Model* modelSynTHBloKEuclid = createModel<WithLight<SynTHBloKEuclid>, SynTHBloKEuclidWidget>("Euclid");
