// ============================================================================
// SynTHBloK-D  SNARE / HAT MODULE
//  Snare: two-oscillator body with pitch drop + filtered noise snap.
//  Hats : six detuned square oscillators (808 ratios), band/high-passed, with a
//         closed and an open trigger. The closed hat chokes the open hat.
//  Trigger amplitude (0..10 V) sets velocity when ACCENT is turned up.
// ============================================================================
#include "plugin.hpp"
#include "SynTHBloKSnareHat_layout.hpp"
#include "BoldFont.hpp"   // POLISH LOOK: the bold header title
#include <cmath>
#include <atomic>

struct SynTHBloKSnareHat : Module {
    enum ParamIds {
        TUNE_PARAM, SNAP_PARAM, SDEC_PARAM,
        HTUNE_PARAM, HDEC_PARAM, OPEN_PARAM,
        BODY_PARAM, DRIVE_PARAM, HTONE_PARAM,
        SLEVEL_PARAM, HLEVEL_PARAM, ACCENT_PARAM,
        NUM_PARAMS
    };
    enum InputIds { SNARE_INPUT, CHAT_INPUT, OHAT_INPUT, NUM_INPUTS };
    enum OutputIds { SNARE_OUTPUT, HAT_OUTPUT, MIX_OUTPUT, NUM_OUTPUTS };
    enum LightIds { TRIG_LIGHT, ENUMS(KNOB_LIGHT, 12 * 3), ENUMS(JACK_LIGHT, 6 * 3), NUM_LIGHTS };

    dsp::SchmittTrigger trigS, trigC, trigO;
    std::atomic<int> manual{0};   // 1 snare, 2 closed hat, 3 open hat

    // snare
    float sPh1 = 0.f, sPh2 = 0.f, sPitch = 0.f, sBodyE = 0.f, sNoiseE = 0.f, sVel = 1.f;
    float nHp = 0.f, nLp = 0.f, nBp1 = 0.f, nBp2 = 0.f;
    // hats
    float hPh[6] = {0, 0, 0, 0, 0, 0};
    float hE = 0.f, hOpen = 0.f, hVel = 1.f, hHp1 = 0.f, hHp2 = 0.f, hLp = 0.f;
    bool hatIsOpen = false;

    SynTHBloKSnareHat() {
        config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, NUM_LIGHTS);
        configParam(TUNE_PARAM, 120.f, 400.f, 190.f, "Snare tune", " Hz");
        configParam(SNAP_PARAM, 0.f, 1.f, 0.6f, "Snare snap (noise amount)", "%", 0.f, 100.f);
        configParam(SDEC_PARAM, 0.f, 1.f, 0.4f, "Snare decay (60 to 500 ms)");
        configParam(HTUNE_PARAM, 0.f, 1.f, 0.5f, "Hat tune (metal pitch)");
        configParam(HDEC_PARAM, 0.f, 1.f, 0.3f, "Closed hat decay (10 to 150 ms)");
        configParam(OPEN_PARAM, 0.f, 1.f, 0.5f, "Open hat decay (150 ms to 1.2 s)");
        configParam(BODY_PARAM, 0.f, 1.f, 0.5f, "Snare body vs noise tone");
        configParam(DRIVE_PARAM, 0.f, 1.f, 0.2f, "Snare drive", "%", 0.f, 100.f);
        configParam(HTONE_PARAM, 0.f, 1.f, 0.5f, "Hat tone (high-pass, 3 to 10 kHz)");
        configParam(SLEVEL_PARAM, 0.f, 1.f, 0.8f, "Snare level", "%", 0.f, 100.f);
        configParam(HLEVEL_PARAM, 0.f, 1.f, 0.7f, "Hat level", "%", 0.f, 100.f);
        configParam(ACCENT_PARAM, 0.f, 1.f, 0.5f, "Accent depth (trigger voltage sets velocity)", "%", 0.f, 100.f);
        configInput(SNARE_INPUT, "Snare trigger");
        configInput(CHAT_INPUT, "Closed hat trigger");
        configInput(OHAT_INPUT, "Open hat trigger");
        configOutput(SNARE_OUTPUT, "Snare");
        configOutput(HAT_OUTPUT, "Hat");
        configOutput(MIX_OUTPUT, "Mix");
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
        sBodyE = sNoiseE = sPitch = hE = 0.f;
        nHp = nLp = nBp1 = nBp2 = hHp1 = hHp2 = hLp = 0.f;
    }

    float velFrom(float trigV) {
        float v = clamp(trigV / 10.f, 0.f, 1.f);
        return 1.f - params[ACCENT_PARAM].getValue() * (1.f - v);
    }

    void process(const ProcessArgs& args) override {
        const float dt = args.sampleTime;
        const float TWO_PI = 6.28318530718f;
        const float sr = args.sampleRate;

        int man = manual.exchange(0);
        bool goS = trigS.process(inputs[SNARE_INPUT].getVoltage()) || man == 1;
        bool goC = trigC.process(inputs[CHAT_INPUT].getVoltage()) || man == 2;
        bool goO = trigO.process(inputs[OHAT_INPUT].getVoltage()) || man == 3;

        if (goS) { sVel = velFrom(inputs[SNARE_INPUT].getVoltage()); sBodyE = 1.f; sNoiseE = 1.f; sPitch = 1.f; }
        if (goC) { hVel = velFrom(inputs[CHAT_INPUT].getVoltage()); hE = 1.f; hatIsOpen = false; }
        if (goO) { hVel = velFrom(inputs[OHAT_INPUT].getVoltage()); hE = 1.f; hatIsOpen = true; }

        // ---------------- snare ----------------
        float decS = 0.06f * std::pow(8.33f, params[SDEC_PARAM].getValue());          // 60..500 ms
        float tune = params[TUNE_PARAM].getValue();
        sPitch *= std::exp(-dt / 0.012f);
        float f1 = std::min(tune * (1.f + 0.8f * sPitch), 0.45f * sr);
        float f2 = std::min(tune * 1.62f * (1.f + 0.5f * sPitch), 0.45f * sr);
        sPh1 += f1 * dt; sPh1 -= std::floor(sPh1);
        sPh2 += f2 * dt; sPh2 -= std::floor(sPh2);
        sBodyE *= std::exp(-6.9078f * dt / (decS * 0.55f));
        sNoiseE *= std::exp(-6.9078f * dt / decS);
        float body = (std::sin(TWO_PI * sPh1) * 0.7f + std::sin(TWO_PI * sPh2) * 0.3f) * sBodyE;

        float n = random::uniform() * 2.f - 1.f;
        // tone: low = darker noise band, high = brighter noise
        float bodyK = params[BODY_PARAM].getValue();
        float hpFc = 400.f + 2200.f * bodyK;
        float hpA = 1.f - std::exp(-TWO_PI * std::min(hpFc, 0.45f * sr) * dt);
        nLp += (n - nLp) * hpA;
        float nHi = n - nLp;                                    // high-passed noise
        float lpFc = 3500.f + 9000.f * bodyK;
        float lpA = 1.f - std::exp(-TWO_PI * std::min(lpFc, 0.45f * sr) * dt);
        nHp += (nHi - nHp) * lpA;
        float noise = nHp * sNoiseE * params[SNAP_PARAM].getValue() * 1.6f;

        float sx = (body * (1.f - 0.35f * params[SNAP_PARAM].getValue()) + noise) * sVel;
        float g = std::pow(10.f, params[DRIVE_PARAM].getValue() * 24.f / 20.f);
        sx = std::tanh(g * sx) / std::tanh(g);
        float snare = sx * 5.f * params[SLEVEL_PARAM].getValue();

        // ---------------- hats ----------------
        static const float R[6] = {205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f};
        float ht = 0.6f + params[HTUNE_PARAM].getValue() * 1.6f;                        // 0.6..2.2
        float sq = 0.f;
        for (int i = 0; i < 6; i++) {
            float fi = std::min(R[i] * ht, 0.45f * sr);
            hPh[i] += fi * dt; hPh[i] -= std::floor(hPh[i]);
            sq += (hPh[i] < 0.5f) ? 1.f : -1.f;
        }
        sq *= (1.f / 6.f);
        float cDec = 0.010f * std::pow(15.f, params[HDEC_PARAM].getValue());           // 10..150 ms
        float oDec = 0.150f * std::pow(8.f, params[OPEN_PARAM].getValue());            // 150 ms..1.2 s
        float hd = hatIsOpen ? oDec : cDec;
        hE *= std::exp(-6.9078f * dt / hd);
        float hpF = 3000.f + 7000.f * params[HTONE_PARAM].getValue();
        float ha = 1.f - std::exp(-TWO_PI * std::min(hpF, 0.45f * sr) * dt);
        hHp1 += (sq - hHp1) * ha;
        float h1 = sq - hHp1;
        hHp2 += (h1 - hHp2) * ha;
        float h2 = h1 - hHp2;
        float hx = h2 * hE * hVel;
        float hat = hx * 5.f * params[HLEVEL_PARAM].getValue();

        auto lim = [](float v) { return std::min(10.f, std::max(-10.f, v)); };
        outputs[SNARE_OUTPUT].setVoltage(lim(snare));
        outputs[HAT_OUTPUT].setVoltage(lim(hat));
        outputs[MIX_OUTPUT].setVoltage(lim(snare + hat));
        lights[TRIG_LIGHT].setSmoothBrightness(std::max(sNoiseE, hE), dt);

        for (int i = 0; i < 12; i++) setParamLED(KNOB_LIGHT + i * 3, paramQuantities[i]->getScaledValue());
        setSignalLED(JACK_LIGHT + 0 * 3, inputs[SNARE_INPUT].getVoltage());
        setSignalLED(JACK_LIGHT + 1 * 3, inputs[CHAT_INPUT].getVoltage());
        setSignalLED(JACK_LIGHT + 2 * 3, inputs[OHAT_INPUT].getVoltage());
        setSignalLED(JACK_LIGHT + 3 * 3, outputs[SNARE_OUTPUT].getVoltage());
        setSignalLED(JACK_LIGHT + 4 * 3, outputs[HAT_OUTPUT].getVoltage());
        setSignalLED(JACK_LIGHT + 5 * 3, outputs[MIX_OUTPUT].getVoltage());
    }
};

// extra-small LED
template <typename TBase>
struct MicroLightSH : TinyLight<TBase> {
    MicroLightSH() { this->box.size = mm2px(Vec(0.9f, 0.9f)); }
};

// ---- POLISH LOOK (Dec 16 2026, Nick's approved mock-up mocks/SnareHat_polish_v1, rules mocks/POLISH_STANDARD.md): one accent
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

struct SynTHBloKSnareHatWidget : ModuleWidget {
    SynTHBloKSnareHatWidget(SynTHBloKSnareHat* module) {
        setModule(module);
        setPanel(APP->window->loadSvg(asset::plugin(pluginInstance, "res/SynTHBloKSnareHat.svg")));
        using namespace rack::componentlibrary;

        // Panel polish (Nov 29 2026): VCV screw spots + NoiZee ToYz lettering on the bottom rail
        addStdScrews(this);
        addNztFooter(this);
        addLightSwap(this, "res/SynTHBloKSnareHat.svg");   // LIGHT PANEL (Dec 5 2026): the menu's light face
        plOutPlate(this, 3.0f, 109.0f, 42.7f, 122.4f);   // POLISH LOOK: solid orange edge;   // output plate: audio outs SNARE / HAT / MIX (Nov 29 2026)
        {   // POLISH LOOK: the header title (was in the panel SVG); "SNARE/HAT" drawn smaller so it fits between the screws and clears the TRIG light
            PLTitle* t = PLTitle::createNarrow(SHL::PANEL_W, "SNARE/HAT", "DRUM VOICE");
            t->nameSize = 9.4f; t->nameLs = 1.2f; t->nameBase = 11.2f;
            addChild(t);
        }
        addChild(plLight<PLOrangeLight>(mm2px(Vec(SHL::PANEL_W - 10.4f, 4.6f))   /* HEADER TITLE (Dec 17 2026): just left of the top-right screw, clear of the centred name */, 0.9f, module, SynTHBloKSnareHat::TRIG_LIGHT));   // POLISH LOOK: orange (was red)

        for (int r = 0; r < 4; r++)
            for (int c = 0; c < 3; c++) {
                addChild(plValueLight(Vec(SHL::KX[c], SHL::KY[r] - 4.8f), 0.9f, module, SynTHBloKSnareHat::KNOB_LIGHT + (r * 3 + c) * 3, r * 3 + c));   // POLISH LOOK: orange = the knob's value
                addParam(createParamCentered<PLK_T>(mm2px(Vec(SHL::KX[c], SHL::KY[r])), module, r * 3 + c));
            }
        // ALIGN (Dec 17 2026, Nick): the OUTPUTS row sits on DELAY's bottom-row line, 115.6 mm (was SHL::OUT_Y 113.2); its
        // LEDs go just above the jacks (DELAY's CV-LED spacing, 4.6 mm) so the captions under them still fit in the plate.
        const float kOutY = 115.6f;
        for (int j = 0; j < 6; j++)
            addChild(plValueLight(Vec(SHL::KX[j % 3], j < 3 ? SHL::IN_Y + 5.2f : kOutY - 4.6f), 0.9f, module, SynTHBloKSnareHat::JACK_LIGHT + j * 3));   // POLISH LOOK: orange = the signal
        addInput(createInputCentered<BlackJack>(mm2px(Vec(SHL::KX[0], SHL::IN_Y)), module, SynTHBloKSnareHat::SNARE_INPUT));
        addInput(createInputCentered<BlackJack>(mm2px(Vec(SHL::KX[1], SHL::IN_Y)), module, SynTHBloKSnareHat::CHAT_INPUT));
        addInput(createInputCentered<BlackJack>(mm2px(Vec(SHL::KX[2], SHL::IN_Y)), module, SynTHBloKSnareHat::OHAT_INPUT));
        addOutput(createOutputCentered<BlackJack>(mm2px(Vec(SHL::KX[0], kOutY)), module, SynTHBloKSnareHat::SNARE_OUTPUT));
        addOutput(createOutputCentered<BlackJack>(mm2px(Vec(SHL::KX[1], kOutY)), module, SynTHBloKSnareHat::HAT_OUTPUT));
        addOutput(createOutputCentered<BlackJack>(mm2px(Vec(SHL::KX[2], kOutY)), module, SynTHBloKSnareHat::MIX_OUTPUT));
    }

    void appendContextMenu(Menu* menu) override {
        addLightMenu(menu, module);   // LIGHT PANEL (Dec 5 2026)
        auto* m = dynamic_cast<SynTHBloKSnareHat*>(module);
        if (!m) return;
        menu->addChild(new MenuSeparator);
        menu->addChild(createMenuItem("Trigger snare (audition)", "", [=]() { m->manual = 1; }));
        menu->addChild(createMenuItem("Trigger closed hat (audition)", "", [=]() { m->manual = 2; }));
        menu->addChild(createMenuItem("Trigger open hat (audition)", "", [=]() { m->manual = 3; }));
    }
};

Model* modelSynTHBloKSnareHat = createModel<WithLight<SynTHBloKSnareHat>, SynTHBloKSnareHatWidget>("SnareHat");
