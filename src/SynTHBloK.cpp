#include "plugin.hpp"
#include "SynTHBloK.hpp"
#include "SynTHBloKPoly.hpp"
#include "SynTHBloKStereo.hpp"
#include "SynTHBloKFXModule.hpp"
#include "SynTHBloKMix24.hpp"
#include "QuadCore.hpp"
#include "BoldFont.hpp"
#include "NztSoftKey.hpp"
#include "MixLook.hpp"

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

namespace {

struct PLClockDisplay : TransparentWidget {
    SynTHBloK* module = NULL;
    void draw(const DrawArgs& args) override {
        NztKeepDark keepDark;
        NVGcontext* vg = args.vg;
        float w = box.size.x, h = box.size.y;
        nvgBeginPath(vg);
        nvgRoundedRect(vg, 0.f, 0.f, w, h, 2.f);
        nvgFillColorRaw(vg, nvgRGB(0x08, 0x08, 0x08));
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
        nvgFillColorRaw(vg, nvgRGB(0xe6, 0xe6, 0xe6));
        nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
        nvgText(vg, 3.f, h * 0.5f, text, NULL);
        nvgFontSize(vg, 4.f);
        nvgFillColorRaw(vg, nvgRGB(0xe6, 0xe6, 0xe6));
        nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE);
        nvgText(vg, w - 2.5f, h * 0.5f + 0.5f, ext ? "EXT" : "BPM", NULL);
    }
};

struct PLVoiceDisplay : TransparentWidget {
    SynTHBloK* module = NULL;
    void draw(const DrawArgs& args) override {
        NztKeepDark keepDark;
        if (!module) return;
        NVGcontext* vg = args.vg;
        mixlook::fsHole(vg, 0.f, 0.f, box.size.x, box.size.y, 2.f);
        nvgBeginPath(vg);
        nvgRoundedRect(vg, 0, 0, box.size.x, box.size.y, 2.f);
        nvgFillColorRaw(vg, nvgRGB(0x08, 0x08, 0x08));
        nvgFill(vg);
        nvgFontSize(vg, 8.f);
        nvgFontFaceId(vg, 0);
        nvgFillColorRaw(vg, nvgRGB(0xe6, 0xe6, 0xe6));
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
            for (int i = 0; i < 2; i++) {
                mixlook::FsWell* well = new mixlook::FsWell;
                well->box = n->box; well->over = i == 1;
                if (i == 0) mw->addChildBelow(well, n);
                else mw->addChildAbove(well, n);
            }
        }
        else if (MainVoiceCountDisplay* vd = dynamic_cast<MainVoiceCountDisplay*>(w)) {
            PLVoiceDisplay* n = new PLVoiceDisplay; n->module = vd->module; n->box = vd->box; swap(vd, n);
        }
        else if (SmallLight<GreenLight>* gl = dynamic_cast<SmallLight<GreenLight>*>(w)) {
            PLOrangeLight* n = plLight<PLOrangeLight>(gl->box.getCenter(), 2.176f, gl->module, gl->firstLightId);
            swap(gl, n);
        }
        else if (MicroLight<RedGreenBlueLight>* ml = dynamic_cast<MicroLight<RedGreenBlueLight>*>(w)) {
            swap(ml, plLight<PLValueLight>(ml->box.getCenter(), 0.9f, ml->module, ml->firstLightId));
        }
        else if (NztOutPlate* p = dynamic_cast<NztOutPlate*>(w)) {
            PLOutPlate* n = new PLOutPlate; n->box = p->box; n->lift = p->lift; n->light = p->light; swap(p, n);
        }
        else if (plSwapKnob<0>(mw, w) || plSwapKnob<1>(mw, w) || plSwapKnob<2>(mw, w)) {}

    }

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
}

struct SynTHBloKWidget : ModuleWidget {
    SynTHBloKWidget(SynTHBloK* module) {
        setModule(module);
        setPanel(createPanel(asset::plugin(pluginInstance, "res/SynTHBloK.svg")));

        using namespace rack::componentlibrary;

        addStdScrews(this);
        addNztFooter(this);
        addLightSwap(this, "res/SynTHBloK.svg");
        addChild(PLTitle::create("QUAD", "QUAD OSCILLATOR SYNTH"));

        addQuadControls(this, module, 0.f);
        plPolishQuad(this);
    }
    void appendContextMenu(Menu* menu) override {
        addLightMenu(menu, module);
        if (auto* m = dynamic_cast<SynTHBloK*>(module)) addQuadMenu(menu, m);
    }
};

Model* modelSynTHBloK = createModel<WithLight<SynTHBloK>, SynTHBloKWidget>("Quad");
