#include "plugin.hpp"
#include "SynTHBloK.hpp"
#include "SynTHBloKPoly.hpp"
#include "SynTHBloKStereo.hpp"
#include "SynTHBloKFXModule.hpp"
#include "SynTHBloKMix24.hpp"
#include "QuadCore.hpp"
#include "BoldFont.hpp"   // POLISH LOOK: the bold header title

// ---- POLISH LOOK (Dec 16 2026, Nick's approved mock-up mocks/Quad_polish_v1, rules mocks/POLISH_STANDARD.md): one accent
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

// ---- POLISH LOOK: QUAD's parts. QuadCore.hpp (shared with MTX QUAD) stays as it is: after addQuadControls() this
// module swaps its own copies in, same place, same module / param / light ids, in the neutral look (as MTX QUAD's
// pqPolishQuad). ----
namespace {
// The CLOCK screen (ClockDisplay): near-black, light grey value, grey BPM / EXT, no frame.
struct PLClockDisplay : TransparentWidget {
    SynTHBloK* module = NULL;
    void draw(const DrawArgs& args) override {
        NVGcontext* vg = args.vg;
        float w = box.size.x, h = box.size.y;
        nvgBeginPath(vg);
        nvgRoundedRect(vg, 0.f, 0.f, w, h, 2.f);
        nvgFillColorRaw(vg, nvgRGB(0x0f, 0x0f, 0x10));
        nvgFill(vg);
        bool ext = module && module->inputs[SynTHBloK::CLOCK_IN_INPUT].isConnected();
        float bpm = 100.f;
        if (module) {
            if (ext) bpm = module->extBpm;
            else bpm = 60.f * (0.5f + module->params[SynTHBloK::CLOCK_RATE_PARAM].getValue() * 9.5f);
        }
        char text[16];
        if (ext && bpm < 1.f) snprintf(text, sizeof(text), "EXT");
        else snprintf(text, sizeof(text), "%.1f", bpm);
        nvgFontSize(vg, 7.f);
        nvgFillColorRaw(vg, nvgRGB(0xd6, 0xd6, 0xd6));
        nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
        nvgText(vg, 3.f, h * 0.5f, text, NULL);
        nvgFontSize(vg, 4.f);
        nvgFillColorRaw(vg, nvgRGB(0x9a, 0x9a, 0x9a));
        nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE);
        nvgText(vg, w - 2.5f, h * 0.5f + 0.5f, ext ? "EXT" : "BPM", NULL);
    }
};
// The voice count (MainVoiceCountDisplay): neutral, no frame.
struct PLVoiceDisplay : TransparentWidget {
    SynTHBloK* module = NULL;
    void draw(const DrawArgs& args) override {
        if (!module) return;
        NVGcontext* vg = args.vg;
        nvgBeginPath(vg);
        nvgRoundedRect(vg, 0, 0, box.size.x, box.size.y, 3.f);
        nvgFillPaint(vg, nvgLinearGradient(vg, 0, 0, 0, box.size.y, nvgRGB(10, 10, 10), nvgRGB(0, 0, 0)));
        nvgFill(vg);
        nvgFontSize(vg, 8.f);
        nvgFontFaceId(vg, 0);
        nvgFillColorRaw(vg, nvgRGB(0xd6, 0xd6, 0xd6));
        nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        char buf[16];
        snprintf(buf, sizeof(buf), "%dV", module->voiceSetting + 1);
        nvgText(vg, box.size.x * 0.5f, box.size.y * 0.5f, buf, NULL);
    }
};
template <int K>
inline bool plSwapKnob(app::ModuleWidget* mw, widget::Widget* w) {
    nztgk::GrayKnob<K>* k = dynamic_cast<nztgk::GrayKnob<K>*>(w);
    if (!k || dynamic_cast<PLKnob<K>*>(w)) return false;
    app::ParamWidget* n = k->snap ? (app::ParamWidget*) createParamCentered<PLSnapKnob<K>>(k->box.getCenter(), k->module, k->paramId)
                                  : (app::ParamWidget*) createParamCentered<PLKnob<K>>(k->box.getCenter(), k->module, k->paramId);
    mw->addChildAbove(n, k);
    mw->removeChild(k);
    delete k;
    return true;
}
inline void plPolishQuad(app::ModuleWidget* mw) {
    std::vector<widget::Widget*> kids(mw->children.begin(), mw->children.end());
    auto swap = [&](widget::Widget* old, widget::Widget* n) { mw->addChildAbove(n, old); mw->removeChild(old); delete old; };
    for (widget::Widget* w : kids) {
        if (ClockDisplay* cd = dynamic_cast<ClockDisplay*>(w)) {
            PLClockDisplay* n = new PLClockDisplay; n->module = cd->module; n->box = cd->box; swap(cd, n);
        }
        else if (MainVoiceCountDisplay* vd = dynamic_cast<MainVoiceCountDisplay*>(w)) {
            PLVoiceDisplay* n = new PLVoiceDisplay; n->module = vd->module; n->box = vd->box; swap(vd, n);
        }
        else if (SmallLight<GreenLight>* gl = dynamic_cast<SmallLight<GreenLight>*>(w)) {   // VOICE: orange (was green)
            PLOrangeLight* n = plLight<PLOrangeLight>(gl->box.getCenter(), 2.176f, gl->module, gl->firstLightId);
            swap(gl, n);
        }
        else if (MicroLight<RedGreenBlueLight>* ml = dynamic_cast<MicroLight<RedGreenBlueLight>*>(w)) {   // filter / ADSR stage LEDs
            swap(ml, plLight<PLValueLight>(ml->box.getCenter(), 0.9f, ml->module, ml->firstLightId));
        }
        else if (NztOutPlate* p = dynamic_cast<NztOutPlate*>(w)) {   // L OUT R plate: solid orange edge
            PLOutPlate* n = new PLOutPlate; n->box = p->box; n->lift = p->lift; n->light = p->light; swap(p, n);
        }
        else if (plSwapKnob<0>(mw, w) || plSwapKnob<1>(mw, w) || plSwapKnob<2>(mw, w)) {}   // value rings on a neutral track
        // (jack rings keep their audio colours: Nick, Dec 16 2026 21:44)
    }
    // JACK COLUMNS (Nick, Dec 17 2026, mock-up mocks/Quad_jacks_polish_v1): one IN column (x 118 mm) and one OUT
    // column (x 132 mm), 11 rows from the clock row (12.8 mm) to the main L/R row (116.4 mm). Same port ids; the
    // jacks are only re-centred (QuadCore.hpp, shared with MTX QUAD, stays as it is).
    static const int INS[11] = {SynTHBloK::CLOCK_IN_INPUT, SynTHBloK::RESET_INPUT, SynTHBloK::VOCT_INPUT,
        SynTHBloK::PWM_CV_INPUT, SynTHBloK::FM_CV_INPUT, SynTHBloK::CUT_CV_INPUT, SynTHBloK::MOD_CV_INPUT,
        SynTHBloK::VCA_CV_INPUT, SynTHBloK::EG_INPUT, SynTHBloK::FLT_INPUT, SynTHBloK::VCA_IN_INPUT};
    static const int OUTS[11] = {SynTHBloK::CLOCK_OUT_OUTPUT, SynTHBloK::SINE_OUT, SynTHBloK::TRI_OUTPUT,
        SynTHBloK::SAW_OUTPUT, SynTHBloK::SQR_OUTPUT, SynTHBloK::MIX_OUTPUT, SynTHBloK::LFO_TRI_OUTPUT,
        SynTHBloK::LFO_SQR_OUTPUT, SynTHBloK::EG_OUTPUT, SynTHBloK::FLT_OUTPUT, SynTHBloK::VCA_OUT_OUTPUT};
    for (widget::Widget* w : mw->children) {
        app::PortWidget* pw = dynamic_cast<app::PortWidget*>(w);
        if (!pw) continue;
        const bool isOut = pw->type == engine::Port::OUTPUT;
        const int* ids = isOut ? OUTS : INS;
        for (int r = 0; r < 11; r++) {
            if (ids[r] != pw->portId) continue;
            const float y = 12.8f + r * (116.4f - 12.8f) / 10.f;
            pw->box.pos = mm2px(Vec(isOut ? 132.f : 118.f, y)).minus(pw->box.size.div(2.f));
            break;
        }
    }
}
} // namespace


struct SynTHBloKWidget : ModuleWidget {
    SynTHBloKWidget(SynTHBloK* module) {
        setModule(module);
        setPanel(createPanel(asset::plugin(pluginInstance, "res/SynTHBloK.svg")));

        using namespace rack::componentlibrary;

        // Panel polish (Nov 29 2026): VCV screw spots + NoiZee ToYz lettering on the bottom rail
        addStdScrews(this);
        addNztFooter(this);
        addLightSwap(this, "res/SynTHBloK.svg");   // LIGHT PANEL (Dec 5 2026): the menu's light face
        addChild(PLTitle::create("QUAD", "QUAD OSCILLATOR SYNTH"));   // POLISH LOOK: the one-line header title (was in the panel SVG)

        addQuadControls(this, module, 0.f);
        plPolishQuad(this);   // POLISH LOOK: QUAD's screens, LEDs, value rings and output plate in the neutral look
    }
    void appendContextMenu(Menu* menu) override {
        addLightMenu(menu, module);   // LIGHT PANEL (Dec 5 2026)
        if (auto* m = dynamic_cast<SynTHBloK*>(module)) addQuadMenu(menu, m);
    }
};

Model* modelSynTHBloK = createModel<WithLight<SynTHBloK>, SynTHBloKWidget>("Quad");
