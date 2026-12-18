// ============================================================================
// SynTHBloK-K  KICK MODULE
//  Pitch-swept sine kick with click, drive and tone, plus a separate schranz
//  "rumble" tail that is ducked by the kick. Envelope output for sidechaining.
// ============================================================================
#include "plugin.hpp"
#include "SynTHBloKKick_layout.hpp"
#include "BoldFont.hpp"   // POLISH LOOK: the bold header title
#include <cmath>
#include <atomic>

struct SynTHBloKKick : Module {
    enum ParamIds {
        TUNE_PARAM, SWEEP_PARAM, PDEC_PARAM,
        DECAY_PARAM, PUNCH_PARAM, TONE_PARAM,
        DRIVE_PARAM, RUMBLE_PARAM, RDEC_PARAM,
        LEVEL_PARAM, ACCENT_PARAM, DUCK_PARAM,
        NUM_PARAMS
    };
    enum InputIds { TRIG_INPUT, ACC_INPUT, VOCT_INPUT, NUM_INPUTS };
    enum OutputIds { KICK_OUTPUT, RUMBLE_OUTPUT, ENV_OUTPUT, NUM_OUTPUTS };
    enum LightIds { TRIG_LIGHT, ENUMS(KNOB_LIGHT, 12 * 3), ENUMS(JACK_LIGHT, 6 * 3), NUM_LIGHTS };

    dsp::SchmittTrigger trig;
    std::atomic<bool> manual{false};
    // LIGHT PANEL: since Dec 7 2026 KICK uses the shared light face (WithLight / addLightSwap in plugin.hpp) like every
    // other module, same "lightPanel" key, so saved patches keep their choice

    float phase = 0.25f, rPhase = 0.25f;
    float pEnv = 0.f, ampE = 0.f, atk = 1.f, clickE = 0.f, clickLp = 0.f;
    float rAtk = 0.f, rDec = 0.f, vel = 1.f;
    float tone1 = 0.f, tone2 = 0.f, rl1 = 0.f, rl2 = 0.f;

    SynTHBloKKick() {
        config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, NUM_LIGHTS);
        configParam(TUNE_PARAM, 30.f, 120.f, 50.f, "Tune (end pitch)", " Hz");
        configParam(SWEEP_PARAM, 0.f, 1.f, 0.5f, "Pitch sweep depth", " oct", 0.f, 5.f);
        configParam(PDEC_PARAM, 0.f, 1.f, 0.4f, "Pitch decay (4 to 250 ms)");
        configParam(DECAY_PARAM, 0.f, 1.f, 0.5f, "Body decay (60 ms to 1.2 s)");
        configParam(PUNCH_PARAM, 0.f, 1.f, 0.3f, "Click / punch", "%", 0.f, 100.f);
        configParam(TONE_PARAM, 0.f, 1.f, 1.f, "Tone (low-pass, 300 Hz to 20 kHz)");
        configParam(DRIVE_PARAM, 0.f, 1.f, 0.25f, "Drive (0 to 30 dB)", "%", 0.f, 100.f);
        configParam(RUMBLE_PARAM, 0.f, 1.f, 0.f, "Rumble amount", "%", 0.f, 100.f);
        configParam(RDEC_PARAM, 0.f, 1.f, 0.5f, "Rumble decay (150 ms to 1.5 s)");
        configParam(LEVEL_PARAM, 0.f, 1.f, 0.8f, "Level", "%", 0.f, 100.f);
        configParam(ACCENT_PARAM, 0.f, 1.f, 0.6f, "Accent depth (needs ACC input)", "%", 0.f, 100.f);
        configParam(DUCK_PARAM, 0.f, 1.f, 0.7f, "Rumble ducking by the kick", "%", 0.f, 100.f);
        configInput(TRIG_INPUT, "Trigger");
        configInput(ACC_INPUT, "Accent (0 to 10 V)");
        configInput(VOCT_INPUT, "V/OCT tune");
        configOutput(KICK_OUTPUT, "Kick + rumble");
        configOutput(RUMBLE_OUTPUT, "Rumble only");
        configOutput(ENV_OUTPUT, "Envelope (0 to 10 V) for ducking");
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
        float w = std::min(1.f, std::max(0.f, x));
        float blue = std::min(1.f, std::max(0.f, 1.f - (w * 2.f)));
        float red = std::min(1.f, std::max(0.f, (w - 0.5f) * 2.f));
        float yellow = std::min(1.f, std::max(0.f, 1.f - std::fabs(w - 0.5f) * 2.f));
        float rr, gg, bb; ledRamp(w, rr, gg, bb);
        lights[baseId + 0].setSmoothBrightness(rr, 1);
        lights[baseId + 1].setSmoothBrightness(gg, 1);
        lights[baseId + 2].setSmoothBrightness(bb, 1);
    }
    inline void setSignalLED(int baseId, float v) {
        float n = std::min(1.f, std::max(-1.f, v / 5.f));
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
        ampE = 0.f; pEnv = 0.f; clickE = 0.f; rAtk = 0.f; rDec = 0.f;
        tone1 = tone2 = rl1 = rl2 = 0.f;
    }

    void process(const ProcessArgs& args) override {
        const float dt = args.sampleTime;
        const float TWO_PI = 6.28318530718f;

        // ---------------- trigger ----------------
        bool go = trig.process(inputs[TRIG_INPUT].getVoltage());
        if (manual.exchange(false)) go = true;

        float tuneHz = params[TUNE_PARAM].getValue() * std::exp2(inputs[VOCT_INPUT].getVoltage());
        tuneHz = std::min(std::max(tuneHz, 10.f), 400.f);

        if (go) {
            float acc = 1.f;
            if (inputs[ACC_INPUT].isConnected()) {
                float v = std::min(std::max(inputs[ACC_INPUT].getVoltage() / 10.f, 0.f), 1.f);
                acc = 1.f - params[ACCENT_PARAM].getValue() * (1.f - v);
            }
            vel = acc;
            ampE = 1.f; pEnv = 1.f; clickE = 1.f; atk = 0.f;
            phase = 0.25f; rPhase = 0.25f; rAtk = 0.f; rDec = 1.f;
        }

        // ---------------- kick body ----------------
        float pDecS = 0.004f * std::pow(62.5f, params[PDEC_PARAM].getValue());
        float decS = 0.06f * std::pow(20.f, params[DECAY_PARAM].getValue());
        float octs = params[SWEEP_PARAM].getValue() * 5.f;

        pEnv *= std::exp(-dt / (pDecS * 0.5f));
        ampE *= std::exp(-6.9078f * dt / decS);
        atk = std::min(1.f, atk + dt / 0.0005f);

        float f = std::min(tuneHz * std::exp2(octs * pEnv), 0.45f * args.sampleRate);
        phase += f * dt; phase -= std::floor(phase);
        float body = std::sin(TWO_PI * phase) * ampE * atk;

        // click: short high-passed noise burst
        clickE *= std::exp(-dt / 0.0012f);
        float n = random::uniform() * 2.f - 1.f;
        clickLp += (n - clickLp) * 0.25f;
        float click = (n - clickLp) * clickE * params[PUNCH_PARAM].getValue() * 0.9f;

        float x = (body + click) * vel;

        // drive
        float g = std::pow(10.f, params[DRIVE_PARAM].getValue() * 30.f / 20.f);
        x = std::tanh(g * x) / std::tanh(g);

        // tone: two cascaded one-pole low-passes
        float fc = 300.f * std::pow(66.f, params[TONE_PARAM].getValue());
        fc = std::min(fc, 0.45f * args.sampleRate);
        float a = 1.f - std::exp(-TWO_PI * fc * dt);
        tone1 += (x - tone1) * a;
        tone2 += (tone1 - tone2) * a;
        float kick = tone2 * 5.f;

        // ---------------- rumble tail ----------------
        float rdecS = 0.15f * std::pow(10.f, params[RDEC_PARAM].getValue());
        rAtk += (1.f - rAtk) * (1.f - std::exp(-dt / 0.03f));
        rDec *= std::exp(-6.9078f * dt / rdecS);
        rPhase += tuneHz * dt; rPhase -= std::floor(rPhase);
        float r = std::tanh(6.f * std::sin(TWO_PI * rPhase)) * rAtk * rDec;
        float rfc = std::min(std::max(tuneHz * 3.f, 60.f), 400.f);
        float ra = 1.f - std::exp(-TWO_PI * rfc * dt);
        rl1 += (r - rl1) * ra;
        rl2 += (rl1 - rl2) * ra;
        float duck = 1.f - params[DUCK_PARAM].getValue() * std::min(1.f, ampE * 1.5f);
        float rumble = rl2 * params[RUMBLE_PARAM].getValue() * duck * vel * 5.f;

        float lvl = params[LEVEL_PARAM].getValue();
        auto lim = [](float v) { return std::min(10.f, std::max(-10.f, v)); };
        outputs[KICK_OUTPUT].setVoltage(lim((kick + rumble) * lvl));
        outputs[RUMBLE_OUTPUT].setVoltage(lim(rumble * lvl));
        outputs[ENV_OUTPUT].setVoltage(10.f * ampE * vel);
        lights[TRIG_LIGHT].setSmoothBrightness(ampE, dt);

        // ---- LEDs: identical behaviour and colours to the FX module ----
        // knobs: blue (low) -> yellow (mid) -> red/orange (high)
        for (int i = 0; i < 12; i++) setParamLED(KNOB_LIGHT + i * 3, paramQuantities[i]->getScaledValue());
        // jacks: orange for positive signal, blue for negative
        setSignalLED(JACK_LIGHT + 0 * 3, inputs[TRIG_INPUT].getVoltage());
        setSignalLED(JACK_LIGHT + 1 * 3, inputs[ACC_INPUT].isConnected() ? inputs[ACC_INPUT].getVoltage() * 0.5f : 0.f);
        setSignalLED(JACK_LIGHT + 2 * 3, inputs[VOCT_INPUT].isConnected() ? inputs[VOCT_INPUT].getVoltage() : 0.f);
        setSignalLED(JACK_LIGHT + 3 * 3, outputs[KICK_OUTPUT].getVoltage());
        setSignalLED(JACK_LIGHT + 4 * 3, outputs[RUMBLE_OUTPUT].getVoltage());
        setSignalLED(JACK_LIGHT + 5 * 3, outputs[ENV_OUTPUT].getVoltage() * 0.5f);
    }
};

// extra-small LED (about 60% of a TinyLight)
template <typename TBase>
struct MicroLight : TinyLight<TBase> {
    MicroLight() { this->box.size = mm2px(Vec(0.9f, 0.9f)); }
};

// ---- POLISH LOOK (Dec 16 2026, Nick's approved mock-up mocks/Kick_polish_v1, rules mocks/POLISH_STANDARD.md): one accent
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

struct SynTHBloKKickWidget : ModuleWidget {
    SynTHBloKKickWidget(SynTHBloKKick* module) {
        setModule(module);
        setPanel(APP->window->loadSvg(asset::plugin(pluginInstance, "res/SynTHBloKKick.svg")));
        using namespace rack::componentlibrary;

        // Panel polish (Nov 29 2026): VCV screw spots + NoiZee ToYz lettering on the bottom rail
        addStdScrews(this);
        addNztFooter(this);
        plOutPlate(this, 3.0f, 109.0f, 42.7f, 122.4f);   // POLISH LOOK: solid orange edge;   // output plate: everything under OUTPUTS (KICK / RUMBLE / ENV), like SNARE / HAT (Nov 28 2026)
        addLightSwap(this, "res/SynTHBloKKick.svg");   // LIGHT PANEL (shared since Dec 7 2026): the menu's light face
        addChild(PLTitle::createNarrow(KKL::PANEL_W, "KICK", "BASS DRUM"));   // POLISH LOOK: the header title (was in the panel SVG)
        addChild(plLight<PLOrangeLight>(mm2px(Vec(KKL::PANEL_W - 10.4f, 4.6f))   /* HEADER TITLE (Dec 17 2026): just left of the top-right screw, clear of the centred name */, 0.9f, module, SynTHBloKKick::TRIG_LIGHT));   // POLISH LOOK: orange (was red)

        for (int r = 0; r < 4; r++)
            for (int c = 0; c < 3; c++)
                addChild(plValueLight(Vec(KKL::KX[c], KKL::KY[r] - 4.8f), 0.9f, module, SynTHBloKKick::KNOB_LIGHT + (r * 3 + c) * 3, r * 3 + c));   // POLISH LOOK: orange = the knob's value
        for (int r = 0; r < 4; r++)
            for (int c = 0; c < 3; c++)
                addParam(createParamCentered<PLK_T>(mm2px(Vec(KKL::KX[c], KKL::KY[r])), module, r * 3 + c));

        // ALIGN (Dec 17 2026, Nick): the OUTPUTS row sits on DELAY's bottom-row line, 115.6 mm (was KKL::OUT_Y 113.2); its
        // LEDs go just above the jacks (DELAY's CV-LED spacing, 4.6 mm) so the captions under them still fit in the plate.
        const float kOutY = 115.6f;
        for (int j = 0; j < 6; j++)
            addChild(plValueLight(Vec(KKL::KX[j % 3], j < 3 ? KKL::IN_Y + 5.2f : kOutY - 4.6f), 0.9f, module, SynTHBloKKick::JACK_LIGHT + j * 3));   // POLISH LOOK: orange = the signal
        addInput(createInputCentered<BlackJack>(mm2px(Vec(KKL::KX[0], KKL::IN_Y)), module, SynTHBloKKick::TRIG_INPUT));
        addInput(createInputCentered<BlackJack>(mm2px(Vec(KKL::KX[1], KKL::IN_Y)), module, SynTHBloKKick::ACC_INPUT));
        addInput(createInputCentered<BlackJack>(mm2px(Vec(KKL::KX[2], KKL::IN_Y)), module, SynTHBloKKick::VOCT_INPUT));
        addOutput(createOutputCentered<BlackJack>(mm2px(Vec(KKL::KX[0], kOutY)), module, SynTHBloKKick::KICK_OUTPUT));
        addOutput(createOutputCentered<BlackJack>(mm2px(Vec(KKL::KX[1], kOutY)), module, SynTHBloKKick::RUMBLE_OUTPUT));
        addOutput(createOutputCentered<BlackJack>(mm2px(Vec(KKL::KX[2], kOutY)), module, SynTHBloKKick::ENV_OUTPUT));
    }

    void appendContextMenu(Menu* menu) override {
        auto* m = dynamic_cast<SynTHBloKKick*>(module);
        if (!m) return;
        menu->addChild(new MenuSeparator);
        menu->addChild(createMenuItem("Trigger kick (audition)", "", [=]() { m->manual = true; }));
        addLightMenu(menu, module);   // LIGHT PANEL (shared, Dec 7 2026)
    }
};

Model* modelSynTHBloKKick = createModel<WithLight<SynTHBloKKick>, SynTHBloKKickWidget>("Kick");
