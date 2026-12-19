// GRIT (Nov 12 2026, docs/grit.md; paid NoiZee ToyZ, MTX FX + Loop set). A stereo 3-band saturator aimed at the
// 200 Hz - 2 kHz "grit" band: STYLE morphs warm tape -> drive -> hard clip, DRIVE pushes the mids, LOW / HIGH the
// outer bands (LOW 0 = the sub untouched), WOBBLE = tape wow + flutter, TONE tilts, MIX, OUTPUT, AUTO GAIN (the wet
// follows the input's loudness, so DRIVE adds grit, not level). Factory presets (src/GritPresets.hpp) are the same ones
// RANDROYD puts on a genre's drums / master.
// Engine: src/Grit_dsp.hpp (offline test tools/grit_test.sh).
#include "plugin.hpp"
#include "OledUi.hpp"
#include "Grit_dsp.hpp"
#include "GritPresets.hpp"
#include "Matrix8_ui.hpp"   // POLISH LOOK: PolishTheme.hpp builds on its parts
#include "JackLed.hpp"     // POLISH LOOK: (PolishTheme.hpp needs it; unused here)
#include "BoldFont.hpp"    // POLISH LOOK: the bold header title

namespace {

static const char* styleName(float s) {
    if (s < 0.2f) return "TAPE";
    if (s < 0.4f) return "WARM";
    if (s < 0.6f) return "DRIVE";
    if (s < 0.8f) return "CRUNCH";
    return "CLIP";
}

struct Grit : Module {
    enum ParamId {
        STYLE_PARAM, DRIVE_PARAM, LOW_PARAM, HIGH_PARAM, WOBBLE_PARAM, TONE_PARAM, XLOW_PARAM, XHIGH_PARAM, MIX_PARAM,
        OUT_PARAM, AUTOGAIN_PARAM, NUM_PARAMS
    };
    enum InputId { IN_L_INPUT, IN_R_INPUT, STYLE_INPUT, DRIVE_INPUT, MIX_INPUT, NUM_INPUTS };
    enum OutputId { OUT_L_OUTPUT, OUT_R_OUTPUT, NUM_OUTPUTS };

    grit::Engine eng;
    grit::Params P;
    float lastSr = 0.f;
    float shownStyle = 0.3f;   // for the display (STYLE + its CV)
    int preset = -1;           // the last preset picked (display only; turning a knob doesn't clear it)
    // THE FEED (Nov 17 2026, Nick: "fix up the grit module as well", after GLITCH-ECHO's): the last ~3 s of sound as peaks, in
    // and out, and how hard the bands were driven in each slice (the heat, 0..1). Audio thread writes, the screen reads.
    static const int kFeed = 150;
    float feedIn[kFeed] = {}, feedOut[kFeed] = {}, feedHeat[kFeed] = {};
    std::atomic<int> feedW{0};
    float fAccIn = 0.f, fAccOut = 0.f, fAccHeat = 0.f;
    int fN = 0;

    Grit() {
        config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, 0);
        configParam(STYLE_PARAM, 0.f, 1.f, 0.3f, "Style (tape - warm - drive - crunch - clip)", "%", 0.f, 100.f);
        configParam(DRIVE_PARAM, 0.f, 1.f, 0.5f, "Drive (the mid band, LOW X to HIGH X)", "%", 0.f, 100.f);
        configParam(LOW_PARAM, 0.f, 1.f, 0.f, "Low drive (0 = the sub untouched)", "%", 0.f, 100.f);
        configParam(HIGH_PARAM, 0.f, 1.f, 0.15f, "High drive", "%", 0.f, 100.f);
        configParam(WOBBLE_PARAM, 0.f, 1.f, 0.f, "Wobble (tape wow + flutter)", "%", 0.f, 100.f);
        configParam(TONE_PARAM, -1.f, 1.f, 0.f, "Tone (dark - bright)", "%", 0.f, 100.f);
        configParam(XLOW_PARAM, std::log2(40.f), std::log2(600.f), std::log2(200.f), "Low crossover", " Hz", 2.f);
        configParam(XHIGH_PARAM, std::log2(800.f), std::log2(8000.f), std::log2(2000.f), "High crossover", " Hz", 2.f);
        configParam(MIX_PARAM, 0.f, 1.f, 1.f, "Mix (dry - wet)", "%", 0.f, 100.f);
        configParam(OUT_PARAM, -12.f, 12.f, 0.f, "Output", " dB");
        configSwitch(AUTOGAIN_PARAM, 0.f, 1.f, 1.f, "Auto gain (the wet follows the input's loudness)", {"Off", "On"});
        configInput(IN_L_INPUT, "Left (or mono)");
        configInput(IN_R_INPUT, "Right");
        configInput(STYLE_INPUT, "Style CV (+-5 V = the whole range)");
        configInput(DRIVE_INPUT, "Drive CV (+-5 V = the whole range)");
        configInput(MIX_INPUT, "Mix CV (+-5 V = the whole range)");
        configOutput(OUT_L_OUTPUT, "Left");
        configOutput(OUT_R_OUTPUT, "Right");
        configBypass(IN_L_INPUT, OUT_L_OUTPUT);
        configBypass(IN_R_INPUT, OUT_R_OUTPUT);
    }

    float cvKnob(int param, int input) {
        float v = params[param].getValue();
        if (inputs[input].isConnected()) v += inputs[input].getVoltage() * 0.1f;
        return clamp(v, 0.f, 1.f);
    }

    void applyPreset(int i) {
#ifdef NZT_DEMO
        return;   // NZT DEMO (Nov 30 2026): factory presets are in the full version
#endif
        if (i < 0 || i >= gritp::kNumPresets) return;
        const gritp::Preset& p = gritp::kPresets[i];
        params[STYLE_PARAM].setValue(p.style);
        params[LOW_PARAM].setValue(p.low);
        params[DRIVE_PARAM].setValue(p.mid);
        params[HIGH_PARAM].setValue(p.high);
        params[XLOW_PARAM].setValue(std::log2(p.xLow));
        params[XHIGH_PARAM].setValue(std::log2(p.xHigh));
        params[WOBBLE_PARAM].setValue(p.wobble);
        params[TONE_PARAM].setValue(p.tone);
        params[MIX_PARAM].setValue(p.mix);
        preset = i;
    }

    void process(const ProcessArgs& args) override {
        if (args.sampleRate != lastSr) { eng.init(args.sampleRate); lastSr = args.sampleRate; }
        if (!inputs[IN_L_INPUT].isConnected() && !inputs[IN_R_INPUT].isConnected()) {
            outputs[OUT_L_OUTPUT].setVoltage(0.f);
            outputs[OUT_R_OUTPUT].setVoltage(0.f);
            return;
        }
        float inL = inputs[IN_L_INPUT].getVoltage();
        float inR = inputs[IN_R_INPUT].isConnected() ? inputs[IN_R_INPUT].getVoltage() : inL;
        P.style = cvKnob(STYLE_PARAM, STYLE_INPUT);
        P.mid = cvKnob(DRIVE_PARAM, DRIVE_INPUT);
        P.mix = cvKnob(MIX_PARAM, MIX_INPUT);
        P.low = params[LOW_PARAM].getValue();
        P.high = params[HIGH_PARAM].getValue();
        P.wobble = params[WOBBLE_PARAM].getValue();
        P.tone = params[TONE_PARAM].getValue();
        P.xLow = std::pow(2.f, params[XLOW_PARAM].getValue());
        P.xHigh = std::pow(2.f, params[XHIGH_PARAM].getValue());
        P.outDb = params[OUT_PARAM].getValue();
        P.autoGain = params[AUTOGAIN_PARAM].getValue() > 0.5f;
        shownStyle = P.style;
        float l, r;
        eng.process(inL, inR, P, l, r);
        outputs[OUT_L_OUTPUT].setVoltage(l);
        outputs[OUT_R_OUTPUT].setVoltage(r);
        {   // the feed: one slice every 1/48 s
            fAccIn = std::max(fAccIn, std::max(std::fabs(inL), std::fabs(inR)));
            fAccOut = std::max(fAccOut, std::max(std::fabs(l), std::fabs(r)));
            fAccHeat = std::max(fAccHeat, std::max(eng.meter[0], std::max(eng.meter[1], eng.meter[2])));
            if (++fN >= (int) (args.sampleRate / 48.f)) {
                int w = feedW.load(std::memory_order_relaxed);
                feedIn[w] = fAccIn; feedOut[w] = fAccOut; feedHeat[w] = clamp(fAccHeat, 0.f, 1.f);
                feedW.store((w + 1) % kFeed, std::memory_order_relaxed);
                fAccIn = fAccOut = fAccHeat = 0.f; fN = 0;
            }
        }
    }

    void onReset(const ResetEvent& e) override { Module::onReset(e); preset = -1; }

    json_t* dataToJson() override {
        json_t* r = json_object();
        json_object_set_new(r, "preset", json_integer(preset));
        return r;
    }
    // "preset": n also APPLIES that preset when the patch data asks for it ("apply": true; RANDROYD sends this)
    void dataFromJson(json_t* r) override {
        if (json_t* j = json_object_get(r, "preset")) preset = (int) json_integer_value(j);
        if (json_t* a = json_object_get(r, "apply")) if (json_is_true(a)) applyPreset(preset);
    }
};

inline void gText(NVGcontext* vg, float x, float y, float size, NVGcolor c, int align, const std::string& t) {
    std::shared_ptr<window::Font> font = APP->window->uiFont;
    if (!font) return;
    nvgFontFaceId(vg, font->handle);
    nvgFontSize(vg, size);
    nvgTextLetterSpacing(vg, 0.f);
    nvgTextAlign(vg, align);
    nvgFillColor(vg, c);
    nvgText(vg, x, y, t.c_str(), NULL);
}

// POLISH LOOK (Dec 17 2026, Nick's approved mock-up Grit_polish_v1, mocks/POLISH_STANDARD.md): MTX-DRUM's look, see
// PolishTheme.hpp: one orange (#ff7a00) for lit / on things, the value arcs and the strip fills; everything else neutral
// grey; no outlines or frames. Its local `oled` namespace hides ::oled for the code after it in this file only.
#include "PolishTheme.hpp"

// the display: the style (big) + preset name, three band columns (LOW / MID / HIGH: knob = outline height, how hard the
// band is driven = fill), the crossovers under them
// (POLISH LOOK: the yellow -> red heat colours are gone; heat shows as orange brightness)

struct GritDisplay : TransparentWidget {
    Grit* m = NULL;
    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer != 1) return;
        NVGcontext* vg = args.vg;
        float W = box.size.x, H = box.size.y;
        oled::box(args, W, H);
        float style = m ? m->shownStyle : 0.3f;
        gText(vg, 4.f, 10.f, 12.f, oled::amber(), NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE, styleName(style));   // the style (POLISH LOOK: light grey, was its heat colour)
        std::string pn = (m && m->preset >= 0 && m->preset < gritp::kNumPresets) ? gritp::kPresets[m->preset].name : "";
        gText(vg, 4.f, 21.f, 6.5f, oled::dim(), NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE, pn);
        // the STYLE bar: tape (left) .. clip (right)
        float bx = 4.f, bw = W * 0.42f - 4.f, by = 28.f;
        nvgBeginPath(vg); nvgRect(vg, bx, by, bw, 3.f); nvgFillColor(vg, oled::offFill()); nvgFill(vg);
        nvgBeginPath(vg); nvgRect(vg, bx, by, bw * style, 3.f);
        nztFireAlong(vg, bx, bx + bw, false, by, by + 3.f, 255);   // FIRE (Dec 17 2026): tape red .. clip pale
        gText(vg, bx, by + 8.f, 5.f, oled::dim(), NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE, "TAPE");
        gText(vg, bx + bw, by + 8.f, 5.f, oled::dim(), NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE, "CLIP");
        // band columns
        const char* bn[3] = {"LOW", "MID", "HIGH"};
        float knob[3] = {0.f, 0.5f, 0.15f}, act[3] = {0, 0, 0};
        if (m) {
            knob[0] = m->params[Grit::LOW_PARAM].getValue();
            knob[1] = m->cvKnob(Grit::DRIVE_PARAM, Grit::DRIVE_INPUT);
            knob[2] = m->params[Grit::HIGH_PARAM].getValue();
            for (int b = 0; b < 3; b++) act[b] = clamp(m->eng.meter[b], 0.f, 1.f);
        }
        float x0 = W * 0.46f, cw = (W - 4.f - x0) / 3.f, top = 4.f, bot = H - 11.f, hh = bot - top;
        for (int b = 0; b < 3; b++) {
            float x = x0 + b * cw + 2.f, w = cw - 4.f;
            nvgBeginPath(vg); nvgRect(vg, x, top, w, hh); nvgFillColor(vg, oled::offFill()); nvgFill(vg);
            float fh = knob[b] > 0.f ? hh * act[b] : 0.f;
            nvgBeginPath(vg); nvgRect(vg, x, bot - fh, w, fh); nztFireAlong(vg, bot, top, true, x, x + w, 235);   // FIRE: the drive burns up the column
            float kh = hh * knob[b];
            { NztAccentOff off; nvgBeginPath(vg); nvgRect(vg, x, bot - kh, w, 1.2f); nvgFillColor(vg, nztFire(0.3f + 0.7f * knob[b])); nvgFill(vg); }   // FIRE: the knob line
            gText(vg, x + w * 0.5f, H - 5.5f, 5.5f, knob[b] > 0.f ? oled::amber() : oled::dim(), NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, bn[b]);
        }
        {   // THE FEED: the sound scrolling by under the style bar; dim = in, bright = out, coloured by how hard it was driven
            const int N = Grit::kFeed;
            float fx = 4.f, fw = W * 0.42f - 4.f, fy0 = by + 13.f, fy1 = H - 4.f, fc = (fy0 + fy1) * 0.5f, fh2 = (fy1 - fy0) * 0.5f, cwf = fw / N;
            nvgBeginPath(vg); nvgRect(vg, fx, fc - 0.25f, fw, 0.5f); nvgFillColor(vg, oled::grey(0xb4, 50)); nvgFill(vg);
            int wp = m ? m->feedW.load() : 0;
            for (int k = 0; k < N; k++) {
                int idx = (wp + k) % N;
                float in = m ? m->feedIn[idx] : 3.f + 3.f * std::fabs(std::sin(k * 0.33f)) * (k % 16 < 10 ? 1.f : 0.3f);
                float out = m ? m->feedOut[idx] : in * 1.1f;
                float heat = m ? m->feedHeat[idx] : 0.25f + 0.6f * std::fabs(std::sin(k * 0.05f));
                float x = fx + k * cwf, ai = clamp(in / 8.f, 0.f, 1.f) * fh2, ao = clamp(out / 8.f, 0.f, 1.f) * fh2;
                if (ai > 0.3f) { nvgBeginPath(vg); nvgRect(vg, x, fc - ai, cwf + 0.2f, 2.f * ai); nvgFillColor(vg, oled::grey(0x9a, 77)); nvgFill(vg); }
                if (ao > 0.3f) { nvgBeginPath(vg); nvgRect(vg, x, fc - ao, cwf + 0.2f, 2.f * ao); nztFireWave(vg, x, x + cwf + 0.2f, fc, fh2, (int) (255.f * (0.55f + 0.45f * clamp(heat, 0.f, 1.f)))); }   // FIRE: red edges, pale core, brighter the harder it was driven
            }
        }
        if (m) {   // crossovers between the columns
            float xl = std::pow(2.f, m->params[Grit::XLOW_PARAM].getValue()), xh = std::pow(2.f, m->params[Grit::XHIGH_PARAM].getValue());
            std::string a = string::f("%d", (int) std::round(xl)), b = xh >= 1000.f ? string::f("%.1fk", xh / 1000.f) : string::f("%d", (int) std::round(xh));
            gText(vg, x0 + cw, top + 4.f, 5.f, oled::dim(), NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, a);
            gText(vg, x0 + 2.f * cw, top + 4.f, 5.f, oled::dim(), NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, b);
        }
    }
};

// the NoiZee dress (as MTX-ECHO / MORPH / GLITCH-ECHO): a lit ring round each knob, section plates
struct GritRing : TransparentWidget {
    Module* module = NULL;
    int param = 0;
    float width = 1.8f;
    bool fire = false;
    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer != 1) return;
        NVGcontext* vg = args.vg;
        float v = module ? module->paramQuantities[param]->getScaledValue() : 0.55f;
        float cx = box.size.x * 0.5f, cy = box.size.y * 0.5f, rr = box.size.x * 0.5f - width * 0.8f;
        float a0 = M_PI * 0.75f, a1 = M_PI * 2.25f;
        nvgBeginPath(vg); nvgArc(vg, cx, cy, rr, a0, a1, NVG_CW);
        nvgStrokeColor(vg, oled::grey(0xb4, 40)); nvgStrokeWidth(vg, width); nvgStroke(vg);   // POLISH LOOK: neutral track
        if (v > 0.001f) {   // POLISH LOOK: every ring (the big "fire" ones too) a plain orange value arc, no glow
            nvgBeginPath(vg); nvgArc(vg, cx, cy, rr, a0, a0 + (a1 - a0) * v, NVG_CW);
            nvgStrokeColor(vg, oled::acc(235)); nvgStrokeWidth(vg, width); nvgStroke(vg);
        }
    }
};
// POLISH LOOK: the house output plate (addOutPlate's lift) with PTOutPlate's solid orange edge
static PTOutPlate* ptLiftPlate(app::ModuleWidget* mw, float x0, float y0, float x1, float y1, int lift) {
    PTOutPlate* p = createWidget<PTOutPlate>(mm2px(Vec(x0, y0)));
    p->lift = lift;
    p->box.size = mm2px(Vec(x1 - x0, y1 - y0));
    mw->addChild(p);
    return p;
}
// POLISH LOOK: the face below follows the light panel again (PolishTheme.hpp turned the map off for the screens above)
#define nvgFillColor(vg, c) nztFillColorMapped(vg, c)
#define nvgStrokeColor(vg, c) nztStrokeColorMapped(vg, c)
static void gritPlate(NVGcontext* vg, float x, float y, float w, float h) {   // (POLISH LOOK: its warm edge dropped)
    nvgBeginPath(vg); nvgRoundedRect(vg, x, y, w, h, mm2px(1.f));
    nvgFillColor(vg, nvgRGB(0x0e, 0x0e, 0x0e)); nvgFill(vg);
}

static const float PW = 81.28f;   // 16 HP
static const float SX[4] = {12.f, 30.4f, 50.8f, 69.2f};   // small knob / jack columns
static const float IOX[4] = {12.f, 22.f, 59.2f, 69.2f};   // audio IN pair / OUT pair, 10 mm each (Nov 29 2026)

struct GritWidget : ModuleWidget {
    GritWidget(Grit* module) {
        setModule(module);
        addLightSwap(this, "");   // LIGHT PANEL (Dec 5 2026)
        box.size = Vec(mm2px(PW), RACK_GRID_HEIGHT);
        addStdScrews(this);   // polish Nov 29 2026: VCV's screw spots (were 3.5 mm in from each corner)
        addNztFooter(this);
        addChild(PTTitle::create("GRIT", "3-BAND SATURATOR"));   // POLISH LOOK: the one-line header title
        GritDisplay* d = new GritDisplay;
        d->m = module;
        d->box.pos = mm2px(Vec(5.f, 10.5f));
        d->box.size = mm2px(Vec(PW - 10.f, 22.5f));   // (taller since the feed)
        addChild(d);
        for (int i = 0; i < 2; i++) {   // the two big knobs wear fire rings
            GritRing* r = createWidget<GritRing>(mm2px(Vec((i ? PW - 21.f : 21.f) - 10.f, 48.5f - 10.f)));
            r->box.size = mm2px(Vec(20.f, 20.f)); r->module = module; r->param = i ? Grit::DRIVE_PARAM : Grit::STYLE_PARAM; r->width = 2.6f; r->fire = true;
            addChild(r);
        }
        addParam(createParamCentered<NztGK_B>(mm2px(Vec(21.f, 48.5f)), module, Grit::STYLE_PARAM));
        addParam(createParamCentered<NztGK_B>(mm2px(Vec(PW - 21.f, 48.5f)), module, Grit::DRIVE_PARAM));
        const int K1[4] = {Grit::LOW_PARAM, Grit::HIGH_PARAM, Grit::WOBBLE_PARAM, Grit::TONE_PARAM};
        const int K2[4] = {Grit::XLOW_PARAM, Grit::XHIGH_PARAM, Grit::MIX_PARAM, Grit::OUT_PARAM};
        for (int i = 0; i < 4; i++) {
            for (int row = 0; row < 2; row++) {
                GritRing* r = createWidget<GritRing>(mm2px(Vec(SX[i] - 5.5f, (row ? 84.f : 68.5f) - 5.5f)));
                r->box.size = mm2px(Vec(11.f, 11.f)); r->module = module; r->param = row ? K2[i] : K1[i];
                addChild(r);
            }
            addParam(createParamCentered<NztGK_S>(mm2px(Vec(SX[i], 68.5f)), module, K1[i]));
            addParam(createParamCentered<NztGK_S>(mm2px(Vec(SX[i], 84.f)), module, K2[i]));
        }
        oled::Cell* c = createParam<oled::Cell>(mm2px(Vec(PW * 0.5f - 8.4f, 45.6f)), module, Grit::AUTOGAIN_PARAM);   // (between the big knobs since the taller screen)
        c->box.size = mm2px(Vec(16.8f, oled::kCellH + 0.6f));
        c->module = module; c->latch = true; c->label = "AUTO GAIN"; c->fontSize = 5.5f;
        addParam(c);
        const int J1[3] = {Grit::STYLE_INPUT, Grit::DRIVE_INPUT, Grit::MIX_INPUT};
        for (int i = 0; i < 3; i++) addInput(createInputCentered<SmallJack>(mm2px(Vec(SX[i], 102.f)), module, J1[i]));
        // (Nov 29 2026, Nick) the IN pair together at the left, the OUT pair together at the right on the house output plate
        addInput(createInputCentered<SmallJack>(mm2px(Vec(IOX[0], 116.f)), module, Grit::IN_L_INPUT));
        addInput(createInputCentered<SmallJack>(mm2px(Vec(IOX[1], 116.f)), module, Grit::IN_R_INPUT));
        ptLiftPlate(this, IOX[2] - 5.02f, 108.6f, IOX[3] + 5.02f, 120.5f, 0x21 - 0x0e);   // the jack section is #0e0e0e
        addOutput(createOutputCentered<SmallJack>(mm2px(Vec(IOX[2], 116.f)), module, Grit::OUT_L_OUTPUT));
        addOutput(createOutputCentered<SmallJack>(mm2px(Vec(IOX[3], 116.f)), module, Grit::OUT_R_OUTPUT));
    }
    void appendContextMenu(Menu* menu) override {
        addLightMenu(menu, module);   // LIGHT PANEL (Dec 5 2026)
        Grit* m = dynamic_cast<Grit*>(module);
        if (!m) return;
        menu->addChild(new MenuSeparator);
        menu->addChild(createSubmenuItem("Presets", m->preset >= 0 && m->preset < gritp::kNumPresets ? gritp::kPresets[m->preset].name : "", [=](Menu* sub) {
            for (int i = 0; i < gritp::kNumPresets; i++)
                sub->addChild(createCheckMenuItem(gritp::kPresets[i].name, "", [=]() { return m->preset == i; }, [=]() { m->applyPreset(i); }));
        }));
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
        const NVGcolor lab = nvgRGB(0xb0, 0xb0, 0xb0), dim = nvgRGB(0x80, 0x80, 0x80), org = nvgRGB(0xe0, 0xe0, 0xe0);   // POLISH LOOK: STYLE / DRIVE light grey (were orange)
        // (POLISH LOOK: the title is PTTitle, a child)
        gritPlate(vg, mm2px(3.6f), mm2px(59.2f), w - mm2px(7.2f), mm2px(31.4f));    // the eight small knobs
        gritPlate(vg, mm2px(3.6f), mm2px(92.f), w - mm2px(7.2f), mm2px(29.f));      // the jacks
        // (POLISH LOOK: the warm glow under the two big knobs is dropped)
        gText(vg, mm2px(21.f), mm2px(36.2f), 7.5f, org, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, "STYLE");
        gText(vg, mm2px(PW - 21.f), mm2px(36.2f), 7.5f, org, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, "DRIVE");
        const char* N1[4] = {"LOW", "HIGH", "WOBBLE", "TONE"};
        const char* N2[4] = {"LOW X", "HIGH X", "MIX", "OUTPUT"};
        for (int i = 0; i < 4; i++) {
            gText(vg, mm2px(SX[i]), mm2px(62.1f), 6.f, lab, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, N1[i]);
            gText(vg, mm2px(SX[i]), mm2px(77.6f), 6.f, lab, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, N2[i]);
        }
        const char* J1[3] = {"STYLE CV", "DRIVE CV", "MIX CV"};
        for (int i = 0; i < 3; i++) gText(vg, mm2px(SX[i]), mm2px(96.4f), 6.6f, lab, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, J1[i]);
        const char* J2[4] = {"L", "R", "L", "R"};   // (Nov 29 2026) "L IN R" / "L OUT R"
        for (int i = 0; i < 4; i++) gText(vg, mm2px(IOX[i]), mm2px(110.4f), 6.6f, i < 2 ? lab : nvgRGB(0xff, 0xff, 0xff), NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, J2[i]);
        gText(vg, mm2px((IOX[0] + IOX[1]) * 0.5f), mm2px(110.4f), 6.6f, lab, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, "IN");
        gText(vg, mm2px((IOX[2] + IOX[3]) * 0.5f), mm2px(110.4f), 6.6f, nvgRGB(0xff, 0xff, 0xff), NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, "OUT");
        ModuleWidget::draw(args);
    }
};

}  // namespace

Model* modelSynTHBloKGrit = createModel<WithLight<Grit>, GritWidget>("Grit");
