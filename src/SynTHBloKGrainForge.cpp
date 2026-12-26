#include "SynTHBloKGrainForge.hpp"
#include "NztSoftKey.hpp"
#define NZT_SOFT_KEYS

namespace {

#undef nvgFillColor
#undef nvgStrokeColor
namespace oled {
using namespace ::oled;
inline NVGcolor grey(int v, int a = 255) { return nvgRGBA(v, v, v, a); }
inline NVGcolor acc(int a = 255) { return ::oled::shift(nvgRGBA(0xff, 0x7a, 0x00, a)); }
inline NVGcolor tRGBA(unsigned char r, unsigned char g, unsigned char b, unsigned char a) {
    switch ((r << 16) | (g << 8) | b) {
        case 0x0e0903: return nvgRGBA(0x0f, 0x0f, 0x10, a);
        case 0xffbe5a: return grey(0xd6, a);
        case 0xffb45a: return grey(0xb4, a);
        case 0xff700f: case 0xff7814: case 0xffaa46: case 0x78e65a: case 0xff281e: case 0xffb03c: case 0xff3228: return acc(a);
        case 0x281908: return nvgRGBA(0x2c, 0x2c, 0x2e, a);
        case 0x2e1d0a: return nvgRGBA(0x3a, 0x3a, 0x3d, a);
        case 0xfff0c8: return grey(0xff, a);
    }
    return nvgRGBA(r, g, b, a);
}
inline NVGcolor tRGB(unsigned char r, unsigned char g, unsigned char b) { return tRGBA(r, g, b, 255); }
inline NVGcolor amber(int a = 255) { return grey(0xd6, a); }
inline NVGcolor dim() { return grey(0x9a); }
inline NVGcolor green() { return acc(); }
inline NVGcolor outline(int a = 80) { return grey(0, 0); }
inline NVGcolor litFill() { return acc(); }
inline NVGcolor offFill() { return nvgRGB(0x2c, 0x2c, 0x2e); }
inline NVGcolor ink() { return nvgRGBA(20, 10, 2, 255); }
inline void box(const widget::Widget::DrawArgs& args, float W, float H, NVGcolor stroke = outline(), float strokeW = 0.8f) {
    nvgBeginPath(args.vg);
    nvgRoundedRect(args.vg, 0.f, 0.f, W, H, 2.f);
    nvgFillColor(args.vg, nvgRGB(0x0f, 0x0f, 0x10));
    nvgFill(args.vg);
    nvgBeginPath(args.vg);
}
inline void dividerStroke(const widget::Widget::DrawArgs& args) {
    nvgStrokeColor(args.vg, grey(0xb4, 40));
    nvgStrokeWidth(args.vg, 0.6f);
    nvgStroke(args.vg);
}

struct Cell : ::oled::Cell {
    void drawLayer(const DrawArgs& args, int layer) override {
        app::ParamWidget::drawLayer(args, layer);
        if (layer != 1) return;
        bool on = lit();
        float W = box.size.x, H = box.size.y;
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 0.f, 0.f, W, H, 1.2f);
        nvgFillColor(args.vg, on ? litFill() : offFill());
        nvgFill(args.vg);
        if (module && jack >= 0 && module->inputs[jack].isConnected()) {
            nvgBeginPath(args.vg);
            nvgCircle(args.vg, W - 2.4f, 2.4f, 1.1f);
            nvgFillColor(args.vg, on ? ink() : amber());
            nvgFill(args.vg);
        }
        std::shared_ptr<window::Font> font = APP->window->uiFont;
        if (!font) return;
        nvgFontFaceId(args.vg, font->handle);
        nvgFontSize(args.vg, fontSize);
        nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        nvgFillColor(args.vg, on ? ink() : amber());
        nvgText(args.vg, W * 0.5f, H * 0.5f, label, NULL);
    }
};

struct Box : TransparentWidget {
    void drawLayer(const DrawArgs& args, int layer) override {
        NztKeepDark keepDark;
        if (layer == 1) oled::box(args, box.size.x, box.size.y);
        Widget::drawLayer(args, layer);
    }
};
}

template <int K>
struct PolGK : nztgk::GrayKnob<K> {

    bool polTickChecked = false;
    void draw(const widget::Widget::DrawArgs& args) override {
        nztgk::GrayKnob<K>::draw(args);
        if (polTickChecked || this->ringR > 0.f) return;
        rack::app::ModuleWidget* mw = this->template getAncestorOfType<rack::app::ModuleWidget>();
        if (!mw || !mw->model) return;
        polTickChecked = true;
        if (this->parent == mw && nztgk::ringTickOnly(mw->model->slug)) {
            this->ringR = 0.5f * this->box.size.x + rack::mm2px(0.48f);
            this->ringW = rack::mm2px(0.5f);
        }
    }
    void drawLayer(const widget::Widget::DrawArgs& args, int layer) override {
        rack::app::SvgKnob::drawLayer(args, layer);
        if (layer != 1 || this->ringR <= 0.f) return;
        rack::engine::ParamQuantity* pq = this->getParamQuantity();
        float v = pq ? rack::math::clamp(pq->getScaledValue(), 0.f, 1.f) : 0.5f;
        float cx = 0.5f * this->box.size.x, cy = 0.5f * this->box.size.y;
        float a0 = (float) M_PI * 0.75f, a1 = (float) M_PI * 2.25f;
        nvgLineCap(args.vg, NVG_ROUND);
        nvgStrokeWidth(args.vg, this->ringW);
        nvgBeginPath(args.vg);
        nvgArc(args.vg, cx, cy, this->ringR, a0, a1, NVG_CW);
        nztStrokeColorMapped(args.vg, nvgRGBA(0xb4, 0xb4, 0xb4, 40));
        nvgStroke(args.vg);
        if (v > 0.001f) {
            nvgBeginPath(args.vg);
            nvgArc(args.vg, cx, cy, this->ringR, a0, a0 + (a1 - a0) * v, NVG_CW);
            nvgStrokeColorRaw(args.vg, nvgRGB(0xff, 0x7a, 0x00));
            nvgStroke(args.vg);
        }
    }
};

struct PolOutPlate : NztOutPlate {
    void draw(const DrawArgs& a) override {
        const float r = mm2px(1.f);
        nztPlateFill(a.vg, box.size, r, lift, light && !darkCard);
        nvgBeginPath(a.vg);
        const float sw = mm2px(0.3f);
        nvgRoundedRect(a.vg, sw * 0.5f, sw * 0.5f, box.size.x - sw, box.size.y - sw, r);
        nvgStrokeColorRaw(a.vg, nvgRGB(0xff, 0x7a, 0x00));
        nvgStrokeWidth(a.vg, sw);
        nvgStroke(a.vg);
    }
};
inline NztOutPlate* polOutPlate(app::ModuleWidget* mw, float x0, float y0, float x1, float y1, int lift = 13) {
    PolOutPlate* p = createWidget<PolOutPlate>(mm2px(Vec(x0, y0)));
    p->lift = lift;
    p->box.size = mm2px(Vec(x1 - x0, y1 - y0));
    mw->addChild(p);
    return p;
}

struct PolTitle : TransparentWidget {
    const char* name = "";
    const char* desc = "";
    void draw(const DrawArgs& args) override {
        nztHeaderTitle(args.vg, this, name, desc);
    }
    static PolTitle* create(const char* name, const char* desc) {
        PolTitle* t = createWidget<PolTitle>(mm2px(Vec(11.5f, 0.f)));
        t->box.size = mm2px(Vec(190.f, 7.f));
        t->name = name; t->desc = desc;
        return t;
    }
};

struct PolTicks : TransparentWidget {
    float scale = 1.f;
    static PolTicks* create(Vec centreMm, float scale = 1.f) {
        PolTicks* t = new PolTicks;
        t->scale = scale;
        t->box.size = mm2px(Vec(13.f, 13.f).mult(scale));
        t->box.pos = mm2px(centreMm).minus(t->box.size.div(2.f));
        return t;
    }
    void draw(const DrawArgs& args) override {
        float cx = box.size.x * 0.5f, cy = box.size.y * 0.5f;
        float r0 = mm2px(5.7f * scale), rLong = mm2px(6.4f * scale), rShort = mm2px(6.1f * scale);
        nvgStrokeWidth(args.vg, mm2px(0.28f));
        nvgLineCap(args.vg, NVG_ROUND);
        for (int i = 0; i <= 10; i++) {
            float a = (-135.f + 27.f * i) * (float) M_PI / 180.f;
            float s = std::sin(a), c = -std::cos(a);
            bool end = i == 0 || i == 10;
            float r1 = (end || i == 5) ? rLong : rShort;
            nvgBeginPath(args.vg);
            nvgMoveTo(args.vg, cx + s * r0, cy + c * r0);
            nvgLineTo(args.vg, cx + s * r1, cy + c * r1);
            nztStrokeColorMapped(args.vg, end ? nvgRGB(0x8c, 0x8c, 0x8c) : nvgRGB(0x4a, 0x4a, 0x4a));
            nvgStroke(args.vg);
        }
    }
};

struct PolRing : GFRing {
    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer != 1) return;
        float v = module ? module->paramQuantities[param]->getScaledValue() : 0.5f;
        float cx = box.size.x * 0.5f, cy = box.size.y * 0.5f, rr = box.size.x * 0.5f - 1.5f;
        float a0 = M_PI * 0.75f, a1 = M_PI * 2.25f;
        nvgBeginPath(args.vg);
        nvgArc(args.vg, cx, cy, rr, a0, a1, NVG_CW);
        nztStrokeColorMapped(args.vg, oled::grey(0xb4, 40));
        nvgStrokeWidth(args.vg, 1.8f);
        nvgStroke(args.vg);
        if (v > 0.001f) {
            nvgBeginPath(args.vg);
            nvgArc(args.vg, cx, cy, rr, a0, a0 + (a1 - a0) * v, NVG_CW);
            nvgStrokeColor(args.vg, oled::acc(235));
            nvgStrokeWidth(args.vg, 1.8f);
            nvgStroke(args.vg);
        }
    }
};

struct PolStageDisplay : GFStageDisplay {
    void drawLayer(const DrawArgs& args, int layer) override {
        NztKeepDark keepDark;
        if (layer != 1) return;
        float W = box.size.x, H = box.size.y;
        bool lit = !mod || mod->on(onParam);
        oled::box(args, W, H);
        auto font = uiFont(); if (!font) return;
        nvgFontFaceId(args.vg, font->handle);
        nvgTextAlign(args.vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
        nvgFontSize(args.vg, 7.5f);
        nvgFillColor(args.vg, oled::amber(lit ? 220 : 90));
        nvgText(args.vg, 5.f, H * 0.3f, title, NULL);
        nvgTextAlign(args.vg, NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE);
        nvgFillColor(args.vg, lit ? oled::acc() : oled::amber(90));
        nvgText(args.vg, W - 5.f, H * 0.3f, lit ? "ON" : "OFF", NULL);
        nvgTextAlign(args.vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
        nvgFontSize(args.vg, 9.5f);
        nvgFillColor(args.vg, oled::amber(lit ? 255 : 90));
        std::string s = status ? status() : "";
        nvgText(args.vg, 5.f, H * 0.7f, s.c_str(), NULL);
    }
};

struct PolButton : GFButton {
    void draw(const DrawArgs& args) override {
        ParamQuantity* pq = getParamQuantity();
        bool lit = pq && pq->getValue() > 0.5f;
        bool now = gf && playIdx >= 0 && gf->step == playIdx;
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 0.f, 0.f, box.size.x, box.size.y, 1.2f);
        nvgFillColor(args.vg, lit ? oled::litFill() : oled::offFill());
        nvgFill(args.vg);
        if (now) {
            nvgFillColor(args.vg, nvgRGBA(255, 255, 255, 70));
            nvgFill(args.vg);
        }
        auto font = uiFont(); if (!font || !label[0]) return;
        nvgFontFaceId(args.vg, font->handle);
        nvgFontSize(args.vg, 7.f);
        nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        nvgFillColor(args.vg, lit ? oled::ink() : oled::amber());
        nvgText(args.vg, box.size.x * 0.5f, box.size.y * 0.5f, label, NULL);
    }
};

struct PolThrowRoll : GFThrowRoll {
    void draw(const DrawArgs& args) override {
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 0.f, 0.f, box.size.x, box.size.y, 1.f);
        nvgFillColor(args.vg, flash > 0.f ? oled::acc((int)(235 * flash)) : oled::offFill());
        nvgFill(args.vg);
        auto font = uiFont();
        if (font) {
            nvgFontFaceId(args.vg, font->handle);
            nvgFontSize(args.vg, 5.5f);
            nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
            nvgFillColor(args.vg, flash > 0.5f ? oled::ink() : oled::amber());
            nvgText(args.vg, box.size.x * 0.5f, box.size.y * 0.5f, "RND", NULL);
        }
        flash = std::max(0.f, flash - 0.08f);
    }
};

struct PolModeButton : GFModeButton {
    void draw(const DrawArgs& args) override {
        ParamQuantity* pq = getParamQuantity();
        int sel = pq ? clamp((int)std::round(pq->getValue()), 0, 2) : 0;
        float w = vertical ? box.size.x : box.size.x / 3.f, h = vertical ? box.size.y / 3.f : box.size.y;
        auto font = uiFont();
        for (int i = 0; i < 3; i++) {
            bool lit = i == sel;
            float x0 = vertical ? 0.f : i * w, y0 = vertical ? i * h : 0.f;
            nvgBeginPath(args.vg);
            if (vertical) nvgRoundedRect(args.vg, 0.f, y0 + 0.5f, w, h - 1.f, 1.2f);
            else nvgRoundedRect(args.vg, x0 + 0.5f, 0.f, w - 1.f, h, 1.2f);
            nvgFillColor(args.vg, lit ? oled::litFill() : oled::offFill());
            nvgFill(args.vg);
            if (!font) continue;
            nvgFontFaceId(args.vg, font->handle);
            nvgFontSize(args.vg, 7.f);
            nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
            nvgFillColor(args.vg, lit ? oled::ink() : oled::amber());
            nvgText(args.vg, x0 + w * 0.5f, y0 + h * 0.5f, names[i], NULL);
        }
    }
};

struct PolStatus : GFStatus {
    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer != 1) return;
        float W = box.size.x, H = box.size.y;
        oled::box(args, W, H);
        auto font = uiFont(); if (!font) return;
        nvgFontFaceId(args.vg, font->handle);
        if (part == 1) { polMeters(args, W, H); return; }
        char bpm[32] = "120.0 BPM", sub[48] = "INTERNAL";
        if (module && module->inputs[SynTHBloKGrainForge::CLOCK_INPUT].isConnected()) {
            if (module->clockPeriod > 0.f && module->sinceClock < 2.f) snprintf(bpm, sizeof bpm, "%.1f BPM", 60.f / (module->clockPeriod * 4.f));
            else snprintf(bpm, sizeof bpm, "--- BPM");
            snprintf(sub, sizeof sub, "STEP %d/%d", module->step + 1, SynTHBloKGrainForge::kThrowSteps);
        }
        nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        nvgFontSize(args.vg, 9.f);
        nvgFillColor(args.vg, oled::amber());
        nvgText(args.vg, W * 0.5f, H * 0.34f, bpm, NULL);
        nvgFontSize(args.vg, 7.5f);
        nvgFillColor(args.vg, oled::dim());
        nvgText(args.vg, W * 0.5f, H * 0.7f, sub, NULL);
    }
    void polMeters(const DrawArgs& args, float W, float H) {
        float lv[2] = {module ? module->meterL : 0.6f, module ? module->meterR : 0.5f};
        static const char* nm[2] = {"L", "R"};
        float lx = 4.f, bx = 12.f, bw = W - 40.f, vx = W - 3.f, bh = H * 0.24f;
        char buf[16];
        nvgFontSize(args.vg, 8.f);
        for (int i = 0; i < 2; i++) {
            float y = H * (i ? 0.56f : 0.2f);
            nvgTextAlign(args.vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
            nvgFillColor(args.vg, oled::amber());
            nvgText(args.vg, lx, y + bh * 0.5f, nm[i], NULL);
            polBar(args, bx, y, bw, bh, lv[i], peak[i]);
            float db = toDb(lv[i]);
            if (db < -60.f) snprintf(buf, sizeof buf, "-inf"); else snprintf(buf, sizeof buf, "%.1f", db);
            nvgTextAlign(args.vg, NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE);
            nvgFillColor(args.vg, db > -1.f ? oled::acc() : oled::amber());
            nvgText(args.vg, vx, y + bh * 0.5f, buf, NULL);
        }
    }
    void polBar(const DrawArgs& a, float x, float y, float w, float h, float lvl, float& pk) {
        const int N = 24;
        const float DB_LO = -48.f, DB_HI = 6.f;
        float pos = clamp((toDb(lvl) - DB_LO) / (DB_HI - DB_LO), 0.f, 1.f);
        pk = std::max(lvl, pk * 0.9975f);
        float ppos = clamp((toDb(pk) - DB_LO) / (DB_HI - DB_LO), 0.f, 1.f);
        float sw = w / N;
        for (int i = 0; i < N; i++) {
            float segPos = (i + 1.f) / N;
            bool lit = segPos <= pos + 1e-4f;
            bool pkSeg = (int)std::ceil(ppos * N) == i + 1;
            NVGcolor c = oled::acc();
            if (!lit && !(pkSeg && ppos > 0.02f)) c = nvgRGB(0x3a, 0x3a, 0x3d);
            else if (!lit) c.a = 0.5f;
            nvgBeginPath(a.vg);
            nvgRect(a.vg, x + i * sw + 0.4f, y, sw - 0.8f, h);
            nvgFillColor(a.vg, c);
            nvgFill(a.vg);
        }
    }
};

struct PolRndPanel : GFRndPanel {
    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer != 1) return;
        float W = box.size.x, H = box.size.y, w = W / 3.f;
        oled::box(args, W, H);
        int dv = module ? clamp(module->slot(G::RND_DIV_PARAM), 0, kRndDivCount - 1) : 2;
        int gl = module ? clamp(module->slot(G::RND_GLIDE_PARAM), 0, kRndGlideCount - 1) : 2;
        bool fz = module && module->on(G::RND_FREEZE_PARAM);
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 2.f * w + 2.f, 3.f, w - 4.f, H - 6.f, 1.5f);
        nvgFillColor(args.vg, fz ? oled::litFill() : oled::offFill());
        nvgFill(args.vg);
        for (int i = 1; i < 3; i++) {
            nvgBeginPath(args.vg);
            nvgMoveTo(args.vg, i * w, 4.f); nvgLineTo(args.vg, i * w, H - 4.f);
            nvgStrokeColor(args.vg, oled::grey(0xb4, 50));
            nvgStrokeWidth(args.vg, 0.6f);
            nvgStroke(args.vg);
        }
        auto font = uiFont(); if (!font) return;
        nvgFontFaceId(args.vg, font->handle);
        nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        const char* top[2] = {"CYCLE", "GLIDE"};
        const char* val[2] = {kRndDivName[dv], kRndGlideName[gl]};
        for (int i = 0; i < 2; i++) {
            nvgFontSize(args.vg, 7.f);
            nvgFillColor(args.vg, oled::dim());
            nvgText(args.vg, i * w + w * 0.5f, H * 0.3f, top[i], NULL);
            nvgFontSize(args.vg, 9.f);
            nvgFillColor(args.vg, oled::amber());
            nvgText(args.vg, i * w + w * 0.5f, H * 0.68f, val[i], NULL);
        }
        nvgFontSize(args.vg, 8.f);
        nvgFillColor(args.vg, fz ? oled::ink() : oled::amber());
        nvgText(args.vg, 2.5f * w, H * 0.5f, "FREEZE", NULL);
    }
};

struct PolPresetBar : GFPresetBar {
    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer != 1) return;
        float W = box.size.x, H = box.size.y;
        oled::box(args, W, H);
        int sel = cur();
        for (int i = 0; i < kCells; i++) {
            Rect r = cellRect(i);
            nvgBeginPath(args.vg);
            nvgRoundedRect(args.vg, r.pos.x + 0.5f, r.pos.y + 0.5f, r.size.x - 1.f, r.size.y - 1.f, 0.8f);
            nvgFillColor(args.vg, i == sel ? oled::acc() : oled::offFill());
            nvgFill(args.vg);
        }
        auto font = uiFont(); if (!font) return;
        nvgFontFaceId(args.vg, font->handle);
        nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        nvgFontSize(args.vg, 7.f);
        nvgFillColor(args.vg, oled::amber());
        nvgText(args.vg, W * 0.5f, H * (kMatH + 1.f) * 0.5f + 0.5f, nameOf(sel), NULL);
    }
};

struct PolSeqScreen : GFSeqScreen {
    void drawLayer(const DrawArgs& args, int layer) override {
        NztKeepDark keepDark;
        if (layer != 1) return;
        float W = box.size.x, H = box.size.y, x0 = barX0();
        oled::box(args, W, H);
        int trig = module ? clamp(module->slot(G::FLT_TRIG_PARAM), 0, kTrigCount - 1) : TRIG_SEQ;
        bool seqMode = trig == TRIG_SEQ;
        float ev = module ? clamp(module->fltEnvOut, 0.f, 1.f) : 0.f;
        nvgBeginPath(args.vg);
        nvgRect(args.vg, 2.f, H - 3.f, (x0 - 4.f) * ev, 1.5f);
        nvgFillColor(args.vg, oled::acc(220));
        nvgFill(args.vg);
        auto font = uiFont();
        if (font) {
            nvgFontFaceId(args.vg, font->handle);
            nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
            nvgFontSize(args.vg, 6.f);
            nvgFillColor(args.vg, oled::dim());
            nvgText(args.vg, x0 * 0.5f, H * 0.28f, "TRIG", NULL);
            nvgFontSize(args.vg, 7.5f);
            nvgFillColor(args.vg, oled::amber());
            nvgText(args.vg, x0 * 0.5f, H * 0.62f, kTrigName[trig], NULL);
        }
        float bw = (W - x0 - 2.f) / G::kSeqMax;
        int len = module ? module->seqLen : 16, pos = module ? module->seqPos : -1;
        for (int i = 0; i < G::kSeqMax; i++) {
            bool on = module ? module->seqOn[i] : i % 2 == 0;
            float lv = module ? module->seqLvl[i] : 0.5f;
            float bx = x0 + i * bw + 0.6f, bh = 1.5f + lv * (H - 4.5f);
            int a = i >= len ? 40 : seqMode ? 255 : 110;
            nvgBeginPath(args.vg);
            nvgRect(args.vg, bx, H - 1.5f - bh, bw - 1.2f, bh);
            if (on) nvgFillColor(args.vg, i == pos && seqMode ? nvgRGBA(255, 255, 255, a) : oled::acc(a * 9 / 10));
            else nvgFillColor(args.vg, oled::grey(0xb4, a / 5));
            nvgFill(args.vg);
            if (i % 4 == 0) {
                nvgBeginPath(args.vg);
                nvgRect(args.vg, bx, H - 1.2f, bw - 1.2f, 0.6f);
                nvgFillColor(args.vg, oled::grey(0xb4, 90));
                nvgFill(args.vg);
            }
        }
    }
};

static NVGcolor gfKeyCol() { return nztBankCol(1); }
static NVGcolor gfStepCol() { return nztBankCol(3); }

typedef BlackJack PTJack;
struct PTRandBtn : app::ParamWidget {};
template <class M>
struct PTLoopArrow : app::ParamWidget {
    float flash = 0.f;
    int dir = 1;
};
#include "NztLook.hpp"
#include "NztKnobLook.hpp"

static void gfFace(NVGcontext* vg, widget::Widget* w, FsKey& k, Vec size, NVGcolor col, bool on, const char* label, float fs, bool down) {
    NztAccentOff none;
    k.run(w, on ? 1.f : 0.f, down);
    k.paint(vg, size, FsKey::off(col), nztsoft::hot(col, 0.1f));
    if (label[0]) nztsoft::text(vg, size.x * 0.5f, size.y * 0.5f + k.dip(), fs, on ? nztsoft::inkOn(col) : nztsoft::hot(col, 0.15f), label);
}
struct GfKey : app::ParamWidget {
    const char* label = "";
    bool previewOn = false;
    float fs = 7.f;
    FsKey cap;
    void draw(const DrawArgs& args) override {
        ParamQuantity* pq = getParamQuantity();
        gfFace(args.vg, this, cap, box.size, gfKeyCol(), pq ? pq->getValue() > 0.5f : previewOn, label, fs, false);
    }
    void onButton(const ButtonEvent& e) override {
        if (e.button == GLFW_MOUSE_BUTTON_LEFT && e.action == GLFW_PRESS) {
            if (module && getParamQuantity()) APP->scene->rack->setTouchedParam(this);
            if (ParamQuantity* pq = getParamQuantity()) pq->setValue(pq->getValue() > 0.5f ? 0.f : 1.f);
            e.consume(this);
            return;
        }
        ParamWidget::onButton(e);
    }
    void onDoubleClick(const DoubleClickEvent& e) override {}
};
struct GfStep : GFButton {
    FsKey soft;
    void draw(const DrawArgs& args) override {
        ParamQuantity* pq = getParamQuantity();
        const bool lit = pq ? pq->getValue() > 0.5f : playIdx == 3 || playIdx == 14;
        gfFace(args.vg, this, soft, box.size, gfStepCol(), lit, "", 6.f, false);
        if (gf && playIdx >= 0 && gf->step == playIdx) {
            nvgBeginPath(args.vg);
            nvgRoundedRect(args.vg, 0.f, soft.dip(), box.size.x, box.size.y, 1.7f);
            nvgFillColor(args.vg, nvgRGBA(255, 255, 255, 70));
            nvgFill(args.vg);
        }
    }
};
struct GfThrowRoll : GFThrowRoll {
    FsKey soft;
    void draw(const DrawArgs& args) override {
        gfFace(args.vg, this, soft, box.size, gfKeyCol(), flash > 0.3f, "RND", 5.5f, false);
        flash = std::max(0.f, flash - 0.08f);
    }
};
struct GfPick : GFModeButton {
    bool ramp = false;
    float fs = 7.f, gap = 1.2f;
    FsKey caps[3];
    void draw(const DrawArgs& args) override {
        ParamQuantity* pq = getParamQuantity();
        const int sel = pq ? clamp((int) std::round(pq->getValue()), 0, 2) : 0;
        const float w = box.size.x / 3.f;
        for (int i = 0; i < 3; i++) {
            nvgSave(args.vg);
            nvgTranslate(args.vg, i * w + gap * 0.5f, 0.f);
            gfFace(args.vg, NULL, caps[i], Vec(w - gap, box.size.y), ramp ? nztRampCol(i / 2.f) : gfKeyCol(), i == sel, names[i], fs, i == sel && nztsoft::Key::held(this));
            nvgRestore(args.vg);
        }
    }
};
static NVGcolor gfHeat(float k) {
    const NVGcolor lo = nvgRGB(0xff, 0xd9, 0x33), mid = nvgRGB(0xff, 0x7a, 0x00), hi = nvgRGB(0xff, 0x33, 0x26);
    return k < 0.6f ? nvgLerpRGBA(lo, mid, k / 0.6f) : nvgLerpRGBA(mid, hi, (k - 0.6f) / 0.4f);
}
static void gfScreenBody(const widget::Widget::DrawArgs& args, Vec size) {
    nvgBeginPath(args.vg);
    nvgRoundedRect(args.vg, 0.f, 0.f, size.x, size.y, 2.f);
    nvgFillColorRaw(args.vg, nvgRGB(0x08, 0x08, 0x08));
    nvgFill(args.vg);
}
static const NVGcolor kGfInk = nvgRGB(0xe6, 0xe6, 0xe6), kGfOrange = nvgRGB(0xff, 0x7a, 0x00), kGfOff = nvgRGB(0x2a, 0x2a, 0x2c);
struct GfSeqScreen : GFSeqScreen {
    void drawLayer(const DrawArgs& args, int layer) override {
        NztKeepDark keepDark;
        if (layer != 1) return;
        NztAccentOff none;
        const float W = box.size.x, H = box.size.y, x0 = barX0();
        gfScreenBody(args, box.size);
        const int trig = module ? clamp(module->slot(G::FLT_TRIG_PARAM), 0, kTrigCount - 1) : TRIG_SEQ;
        const bool seqMode = trig == TRIG_SEQ;
        const float ev = module ? clamp(module->fltEnvOut, 0.f, 1.f) : 0.f;
        nvgBeginPath(args.vg);
        nvgRect(args.vg, 4.f, H - 5.f, (x0 - 8.f) * ev, 1.5f);
        nvgFillColorRaw(args.vg, kGfOrange);
        nvgFill(args.vg);
        std::shared_ptr<window::Font> font = uiFont();
        if (font) {
            nvgFontFaceId(args.vg, font->handle);
            nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
            nvgFillColorRaw(args.vg, kGfInk);
            nvgFontSize(args.vg, 6.f);
            nvgText(args.vg, x0 * 0.5f, H * 0.22f, "TRIG", NULL);
            nvgFontSize(args.vg, 7.2f);
            nvgText(args.vg, x0 * 0.5f, H * 0.47f, kTrigName[trig], NULL);
        }
        static const float demo[16] = {0.7f, 0.4f, 0.9f, 0.3f, 0.6f, 0.5f, 0.8f, 0.35f, 0.7f, 0.45f, 1.f, 0.3f, 0.55f, 0.5f, 0.85f, 0.6f};
        const float bw = (W - x0 - 2.f) / G::kSeqMax;
        const int len = module ? module->seqLen : 16, pos = module ? module->seqPos : -1;
        for (int i = 0; i < G::kSeqMax; i++) {
            const bool on = module ? module->seqOn[i] : i % 2 == 0;
            const float lv = module ? module->seqLvl[i] : demo[i % 16], bh = 1.5f + lv * (H - 4.5f);
            NVGcolor c = !on ? kGfOff : i == pos && seqMode ? nvgRGB(0xff, 0xf0, 0xc8) : kGfOrange;
            c.a = i >= len ? 0.3f : seqMode ? 1.f : 0.5f;
            nvgBeginPath(args.vg);
            nvgRect(args.vg, x0 + i * bw + 1.2f, H - 1.5f - bh, bw - 2.4f, bh);
            nvgFillColorRaw(args.vg, c);
            nvgFill(args.vg);
        }
    }
};

struct GfScreen : GFStatus {
    std::function<std::string()> pick[5];
    static constexpr float kX0 = 4.f;
    struct Stepper { float x, w; const char* name; };
    static const Stepper* steppers() {
        static const Stepper s[4] = {{35.f - kX0, 28.5f, "CYCLE"}, {69.4f - kX0, 28.5f, "GLIDE"}, {103.8f - kX0, 28.5f, "PRESET"}, {138.2f - kX0, 32.f, "TRIG"}};
        return s;
    }
    int value(int k) {
        typedef SynTHBloKGrainForge G;
        if (!module) return k == 0 ? 2 : k == 1 ? 2 : k == 2 ? 0 : TRIG_SEQ;
        if (k == 0) return clamp(module->slot(G::RND_DIV_PARAM), 0, kRndDivCount - 1);
        if (k == 1) return clamp(module->slot(G::RND_GLIDE_PARAM), 0, kRndGlideCount - 1);
        if (k == 2) return clamp(module->slot(G::PRESET_PARAM), 0, kPresetCount);
        return clamp(module->slot(G::FLT_TRIG_PARAM), 0, kTrigCount - 1);
    }
    const char* valueName(int k) {
        int v = value(k);
        if (k == 0) return kRndDivName[v];
        if (k == 1) return kRndGlideName[v];
        if (k == 2) return GFPresetBar::nameOf(v);
        return kTrigName[v];
    }
    void step(int k, int d) {
        typedef SynTHBloKGrainForge G;
        if (!module) return;
        int id = k == 0 ? G::RND_DIV_PARAM : k == 1 ? G::RND_GLIDE_PARAM : k == 2 ? G::PRESET_PARAM : G::FLT_TRIG_PARAM;
        int n = k == 0 ? kRndDivCount : k == 1 ? kRndGlideCount : k == 2 ? kPresetCount + 1 : kTrigCount;
        module->params[id].setValue((float) ((value(k) + d + n) % n));
    }
    int stepperAt(Vec p) {
        float xm = p.x / mm2px(1.f), ym = p.y / mm2px(1.f);
        if (ym < 6.6f) return -1;
        for (int k = 0; k < 4; k++) if (xm >= steppers()[k].x && xm < steppers()[k].x + steppers()[k].w) return k;
        return -1;
    }
    void drawLayer(const DrawArgs& args, int layer) override {
        NztKeepDark keepDark;
        if (layer != 1) return;
        NztAccentOff none;
        typedef SynTHBloKGrainForge G;
        gfScreenBody(args, box.size);
        std::shared_ptr<window::Font> font = uiFont();
        if (!font) return;
        NVGcontext* vg = args.vg;
        nvgFontFaceId(vg, font->handle);
        auto mm = [](float v) { return mm2px(v); };
        const int L = NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE, R = NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE, C = NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE;
        auto put = [&](float x, float y, float size, NVGcolor c, int align, const char* t) {
            nvgFontSize(vg, size);
            nvgFillColorRaw(vg, c);
            nvgTextAlign(vg, align);
            nvgText(vg, x, y, t, NULL);
        };
        static const char* const SN[5] = {"SHUFFLE", "GLITCH", "ROBOT", "PULSE", "WARP DELAY"};
        static const int ON[5] = {G::SH_ON_PARAM, G::GL_ON_PARAM, G::RB_ON_PARAM, G::PU_ON_PARAM, G::DL_ON_PARAM};
        for (int i = 0; i < 5; i++) {
            const float c0 = 2.f + i * 39.75f - kX0;
            const bool lit = !module || module->on(ON[i]);
            NVGcolor a = kGfOrange, b = kGfInk;
            a.a = b.a = lit ? 1.f : 0.45f;
            put(mm(c0 + 3.6f), mm(2.f), 6.f, a, L, SN[i]);
            put(mm(c0 + 35.8f), mm(2.f), 6.f, b, R, lit ? "ON" : "OFF");
            const std::string t = pick[i] ? pick[i]() : "";
            put(mm(c0 + 3.6f), mm(4.8f), 7.4f, b, L, t.c_str());
        }
        char bpm[32] = "120.0 BPM", sub[48] = "INTERNAL";
        if (module && module->inputs[G::CLOCK_INPUT].isConnected()) {
            if (module->clockPeriod > 0.f && module->sinceClock < 2.f) snprintf(bpm, sizeof bpm, "%.1f BPM", 60.f / (module->clockPeriod * 4.f));
            else snprintf(bpm, sizeof bpm, "--- BPM");
            snprintf(sub, sizeof sub, "STEP %d/%d", module->step + 1, G::kThrowSteps);
        }
        const float yr = mm(8.6f);
        put(mm(1.6f), yr, 6.4f, kGfInk, L, bpm);
        put(mm(15.f), yr, 5.4f, kGfInk, L, sub);
        const float lv[2] = {module ? module->meterL : 0.6f, module ? module->meterR : 0.5f};
        for (int i = 0; i < 2; i++) {
            const float y = mm(7.87f + i * 1.45f), sw = mm(22.f) / 24.f;
            peak[i] = std::max(lv[i], peak[i] * 0.9975f);
            put(mm(169.6f), y, 4.4f, kGfInk, L, i ? "R" : "L");
            const int n = (int) std::floor(clamp((toDb(lv[i]) + 48.f) / 54.f, 0.f, 1.f) * 24.f + 1e-3f), pk = (int) std::ceil(clamp((toDb(peak[i]) + 48.f) / 54.f, 0.f, 1.f) * 24.f);
            for (int k = 0; k < 24; k++) {
                NVGcolor c = gfHeat(k / 23.f);
                if (k >= n) { if (pk > 1 && k + 1 == pk) c.a = 0.5f; else c = nvgRGB(0x1a, 0x1a, 0x1c); }
                nvgBeginPath(vg);
                nvgRect(vg, mm(171.6f) + k * sw + 0.5f, y - mm(0.52f), sw - 1.f, mm(1.05f));
                nvgFillColorRaw(vg, c);
                nvgFill(vg);
            }
        }
        for (int k = 0; k < 4; k++) {
            const Stepper& st = steppers()[k];
            put(mm(st.x), yr, 5.4f, kGfInk, L, st.name);
            put(mm(st.x + st.w - 9.1f), yr, 6.2f, kGfInk, C, valueName(k));
            put(mm(st.x + st.w - 16.f), yr, 5.f, kGfOrange, C, "\xe2\x97\x80");
            put(mm(st.x + st.w - 2.2f), yr, 5.f, kGfOrange, C, "\xe2\x96\xb6");
        }
    }
    void onButton(const ButtonEvent& e) override {
        if (e.action != GLFW_PRESS) return;
        int k = stepperAt(e.pos);
        if (k < 0) { GFStatus::onButton(e); return; }
        const Stepper& s = steppers()[k];
        float xm = e.pos.x / mm2px(1.f);
        if (e.button == GLFW_MOUSE_BUTTON_RIGHT) step(k, -1);
        else if (e.button == GLFW_MOUSE_BUTTON_LEFT) step(k, xm < s.x + s.w - 10.f ? -1 : 1);
        e.consume(this);
    }
    void onHoverScroll(const HoverScrollEvent& e) override {
        int k = stepperAt(e.pos);
        if (k < 0 || e.scrollDelta.y == 0.f) return;
        step(k, e.scrollDelta.y > 0.f ? 1 : -1);
        e.consume(this);
    }
};

static void polAddPanel(ModuleWidget* mw, SynTHBloKGrainForge* module) {
    using namespace rack::componentlibrary;
    auto at = [&](float x, float y) { return mm2px(Vec(x, y)); };
    auto label = [&](float cx, float cy, const std::string& text) {
        GFLabel* l = createWidget<GFLabel>(at(cx - 10.f, cy - 2.f));
        l->box.size = mm2px(Vec(20.f, 4.f)); l->text = text; l->white = true;
        mw->addChild(l);
    };
    auto head = [&](float x, float y, const char* text) {
        FsTitle* t = createWidget<FsTitle>(at(x, y - 2.f));
        t->box.size = mm2px(Vec(34.f, 4.f)); t->text = text;
        mw->addChild(t);
    };
    auto knob = [&](float x, float y, int param, const char* name) {
        dlTurn(mw, module, at(x, y), param, false, 1.214f, 0.5f);
        label(x, y + 7.f, name);
    };
    auto tiny = [&](float x, float y, int param, const char* name, float shown) {
        dlTurn(mw, module, at(x, y), param, false, 1.f, shown);
        label(x, y + 6.1f, name);
    };
    auto big = [&](float x, float y, int param, const char* name, float shown) {
        dlTurn(mw, module, at(x, y), param, true, 1.f, shown);
        label(x, y + 8.7f, name);
    };
    SynTHBloKGrainForge* m = module;
    typedef SynTHBloKGrainForge G;
    const float DY = 7.86f;
    auto key = [&](float x, float y, float w, float h, int param, const char* lab, float fs) {
        GfKey* k = createParam<GfKey>(at(x, y), module, param);
        k->box.size = mm2px(Vec(w, h)); k->label = lab; k->fs = fs;
        mw->addParam(k);
    };

    GfScreen* scr = createWidget<GfScreen>(at(GfScreen::kX0, 9.9f));
    scr->box.size = mm2px(Vec(195.6f, 10.4f)); scr->module = module;
    scr->pick[0] = [m]() -> std::string {
        int p = m ? clamp(m->slot(G::SH_PATTERN_PARAM), 0, kShufCount - 1) : 0;
        int s = m ? m->shuffle.src : -1;
        char b[24];
        if (s < 0) snprintf(b, sizeof b, "%s  LIVE", kShufName[p]); else snprintf(b, sizeof b, "%s  >%02d", kShufName[p], s + 1);
        return b;
    };
    scr->pick[1] = [m]() -> std::string { return m ? m->glitchEvent : "ROLL 1/16"; };
    scr->pick[2] = [m]() -> std::string {
        int root = m ? m->slot(G::RB_ROOT_PARAM) : 12, ch = m ? clamp(m->slot(G::RB_CHORD_PARAM), 0, 7) : 3;
        return std::string(kNote[root % 12]) + std::to_string(1 + (root + 9) / 12) + " " + kChordName[ch];
    };
    scr->pick[3] = [m]() -> std::string {
        if (m && m->inputs[G::OPEN_INPUT].getVoltage() > 1.f) return "OPEN";
        int p = m ? clamp(m->slot(G::PU_PATTERN_PARAM), 0, kPulseCount - 1) : 3;
        int md = m ? clamp(m->slot(G::PU_MODE_PARAM), 0, 2) : 0;
        return std::string(kPulseName[p]) + "  " + kModeName[md];
    };
    scr->pick[4] = [m]() -> std::string {
        int t = m ? clamp(m->slot(G::DL_TIME_PARAM), 0, kDelayCount - 1) : 8;
        float w = m ? m->params[G::DL_WARP_PARAM].getValue() : 0.f;
        char b[24]; snprintf(b, sizeof b, "%s  %+.0f st", kDelayName[t], w);
        return b;
    };
    fsAddScreen(mw, scr);

    static const char* const SN[5] = {"SHUFFLE", "GLITCH", "ROBOT", "PULSE", "WARP DELAY"};
    static const int ONP[5] = {G::SH_ON_PARAM, G::GL_ON_PARAM, G::RB_ON_PARAM, G::PU_ON_PARAM, G::DL_ON_PARAM};
    auto stage = [&](int i) {
        float x0 = 2.f + i * 39.75f;
        key(x0 + 2.17f, 24.4f, 22.5f, 4.9f, ONP[i], SN[i], 7.f);
        if (GfKey* k = dynamic_cast<GfKey*>(mw->getParam(ONP[i]))) k->previewOn = true;
        key(x0 + 38.8f - 13.f, 24.4f, 10.8f, 4.9f, G::RND_PARAM + i, "RND", 6.5f);
        return x0 + 19.4f;
    };
    float c = stage(0);
    knob(c - 9.f, 29.f + DY, G::SH_PATTERN_PARAM, "PATTERN"); knob(c + 9.f, 29.f + DY, G::SH_AMOUNT_PARAM, "AMOUNT");
    knob(c - 9.f, 44.f + DY, G::SH_REV_PARAM, "REVERSE");     knob(c + 9.f, 44.f + DY, G::SH_PITCH_PARAM, "OCTAVE");
    knob(c - 9.f, 59.f + DY, G::SH_LEN_PARAM, "LENGTH");      knob(c + 9.f, 59.f + DY, G::SH_MIX_PARAM, "MIX");
    c = stage(1);
    knob(c - 9.f, 29.f + DY, G::GL_CHANCE_PARAM, "CHANCE"); knob(c + 9.f, 29.f + DY, G::GL_ROLL_PARAM, "ROLL");
    knob(c - 9.f, 44.f + DY, G::GL_REV_PARAM, "REVERSE");   knob(c + 9.f, 44.f + DY, G::GL_STOP_PARAM, "STOP");
    knob(c - 9.f, 59.f + DY, G::GL_CRUSH_PARAM, "CRUSH");   knob(c + 9.f, 59.f + DY, G::GL_MIX_PARAM, "MIX");
    c = stage(2);
    knob(c - 9.f, 29.f + DY, G::RB_ROOT_PARAM, "ROOT");   knob(c + 9.f, 29.f + DY, G::RB_CHORD_PARAM, "CHORD");
    knob(c - 9.f, 44.f + DY, G::RB_VOWEL_PARAM, "VOWEL"); knob(c + 9.f, 44.f + DY, G::RB_RING_PARAM, "RING");
    knob(c - 9.f, 59.f + DY, G::RB_Q_PARAM, "RES");       knob(c + 9.f, 59.f + DY, G::RB_MIX_PARAM, "MIX");
    c = stage(3);
    knob(c - 13.f, 29.f + DY, G::PU_CUTOFF_PARAM, "CUTOFF");   knob(c, 29.f + DY, G::PU_RES_PARAM, "RES");     knob(c + 13.f, 29.f + DY, G::PU_DEPTH_PARAM, "DEPTH");
    knob(c - 13.f, 44.f + DY, G::PU_PATTERN_PARAM, "PATTERN"); knob(c, 44.f + DY, G::PU_DECAY_PARAM, "DECAY"); knob(c + 13.f, 44.f + DY, G::PU_MIX_PARAM, "MIX");
    GfPick* mode = createParam<GfPick>(at(c - 8.f, 58.f + DY), module, G::PU_MODE_PARAM);
    mode->box.size = mm2px(Vec(16.f, 6.5f));
    mw->addParam(mode);
    c = stage(4);
    knob(c - 13.f, 29.f + DY, G::DL_TIME_PARAM, "TIME");  knob(c, 29.f + DY, G::DL_FDBK_PARAM, "FDBK");   knob(c + 13.f, 29.f + DY, G::DL_WARP_PARAM, "WARP");
    knob(c - 13.f, 44.f + DY, G::DL_ROUTE_PARAM, "ROUTE"); knob(c, 44.f + DY, G::DL_TONE_PARAM, "TONE");  knob(c + 13.f, 44.f + DY, G::DL_MIX_PARAM, "ECHO");
    {
        head(c - 17.4f, 56.f + DY, "THROW STEPS");
    }
    GfThrowRoll* roll = createWidget<GfThrowRoll>(at(c + 11.8f, 54.4f + DY));
    roll->box.size = mm2px(Vec(5.8f, 3.2f)); roll->module = module;
    mw->addChild(roll);
    float bx0 = c - 17.4f;
    for (int i = 0; i < G::kThrowSteps; i++) {
        GfStep* b = createParam<GfStep>(at(bx0 + (i % 8) * 4.4f, 58.5f + DY + (i / 8) * 6.5f), module, G::throwParam(i));
        b->box.size = mm2px(Vec(4.f, 5.5f)); b->playIdx = i; b->gf = module;
        mw->addParam(b);
    }

    auto grey = [&](float x, float y, int param, const char* name) {
        FsCap* k = createParam<FsCap>(at(x, y), module, param);
        k->box.size = mm2px(Vec(9.82f, 3.8f)); k->module = module; k->label = name; k->keyCol = kFsGrey; k->latch = true;
        mw->addParam(k);
        label(x + 4.91f, y + 5.9f, name);
    };
    auto pick3 = [&](float y, int param, const char* const* names, const char* name) {
        GfPick* p = createParam<GfPick>(at(144.3f, y), module, param);
        p->box.size = mm2px(Vec(14.7f, 4.2f)); p->ramp = true; p->fs = 6.f;
        if (names) p->names = names;
        mw->addParam(p);
        label(140.3f, y + 2.1f, name);
    };
    grey(5.6f, 88.4f, G::RND_FREEZE_PARAM, "FREEZE");
    GfSeqScreen* sq = createWidget<GfSeqScreen>(at(20.4f, 86.4f));
    sq->box.size = mm2px(Vec(57.4f, 14.4f)); sq->module = module;
    fsAddScreen(mw, sq);
    static const char* const jn[7] = {"IN L", "IN R", "CLOCK", "RESET", "OPEN", "GLITCH", "GATE"};
    for (int k = 0; k < 7; k++) {
        const float x = 8.8f + 10.85f * k;
        label(x, 109.8f, jn[k]);
        mw->addInput(createInputCentered<FsJack>(at(x, 115.4f), module, k < 2 ? G::IN_L_INPUT + k : G::CLOCK_INPUT + k - 2));
    }
    head(84.4f, 87.4f, "FILTER");
    big(94.3f, 102.f, G::FILTER_PARAM, "FILTER", 0.5f);
    tiny(110.5f, 95.6f, G::FLT_RES_PARAM, "RES", 0.2f);
    tiny(121.6f, 95.6f, G::FLT_ENV_PARAM, "ENV", 0.7f);
    tiny(132.7f, 95.6f, G::FLT_AMP_PARAM, "AMP", 0.1f);
    static const char* const stageNames[3] = {"1", "2", "3"};
    pick3(89.6f, G::FLT_STAGES_PARAM, stageNames, "STG");
    pick3(96.8f, G::FLT_MODE_PARAM, NULL, "TYPE");
    static const int adsr[4] = {G::FLT_ATK_PARAM, G::FLT_DEC_PARAM, G::FLT_SUS_PARAM, G::FLT_REL_PARAM};
    static const char* const an[4] = {"ATK", "DEC", "SUS", "REL"};
    static const float av[4] = {0.1f, 0.45f, 0.3f, 0.4f};
    for (int i = 0; i < 4; i++) tiny(110.5f + 11.1f * i, 111.4f, adsr[i], an[i], av[i]);
    grey(149.3f, 107.9f, G::FLT_BYPASS_PARAM, "BYPASS");
    head(163.9f, 87.4f, "OUTPUT");
    tiny(168.2f, 99.4f, G::IN_GAIN_PARAM, "INPUT", 0.5f);
    big(181.1f, 97.6f, G::DRYWET_PARAM, "DRY / WET", 0.8f);
    tiny(194.f, 99.4f, G::OUT_GAIN_PARAM, "OUTPUT", 0.5f);
    dlPlate(mw, at(179.6f, 109.2f), at(199.6f, 121.4f));
    label(184.6f, 111.4f, "L");
    label(189.6f, 111.4f, "OUT");
    label(194.6f, 111.4f, "R");
    mw->addOutput(createOutputCentered<FsJack>(at(184.6f, 116.4f), module, G::OUT_L_OUTPUT));
    mw->addOutput(createOutputCentered<FsJack>(at(194.6f, 116.4f), module, G::OUT_R_OUTPUT));
}

struct SynTHBloKGrainForgeWidget : ModuleWidget {
    SynTHBloKGrainForgeWidget(SynTHBloKGrainForge* module) {
        setModule(module);
        setPanel(APP->window->loadSvg(asset::plugin(pluginInstance, "res/NztGrainLook.svg")));
        using namespace rack::componentlibrary;
        addStdScrews(this);
        addNztFooter(this);
        addLightSwap(this, "res/NztGrainLook.svg");

        addChild(PolTitle::create("GRAIN-FORGE", "5-STAGE FX CHAIN \xC2\xB7 SHUFFLE \xC2\xB7 GLITCH \xC2\xB7 ROBOT \xC2\xB7 PULSE \xC2\xB7 WARP DELAY"));
        polAddPanel(this, module);
        (void) &gfAddPanel;
    }
    void appendContextMenu(Menu* menu) override { addLightMenu(menu, module); }
};

}

Model* modelSynTHBloKGrainForge = createModel<WithLight<SynTHBloKGrainForge>, SynTHBloKGrainForgeWidget>("GrainForge");
