// ============================================================================
// SynTHBloK GRAIN-FORGE  (shuffle / glitch / robot voice / pulse / warp delay FX chain)
//  IN -> SHUFFLE -> GLITCH -> ROBOT -> PULSE -> WARP DELAY -> OUT, each stage with ON and its own mix.
//  SHUFFLE rearranges the clean beat first, GLITCH breaks it up, ROBOT voices it, PULSE gates and
//  filters it in time, and WARP DELAY echoes it. The delay's feedback can loop back through ROBOT and
//  PULSE (ROUTE), so repeats get "sung" and filtered as they cycle. Clock-locked (120 BPM internal).
// ============================================================================
#include "SynTHBloKGrainForge.hpp"

namespace {

// ---- POLISH LOOK (Dec 16 2026, Nick's approved mock-up mocks/GrainForge_polish_v1.png, mocks/POLISH_STANDARD.md) ----
// Local copy of PolishTheme.hpp's `oled` override (that header needs the MTX parts, so the pieces this module uses are
// copied here): one accent #ff7a00 for lit / on things, neutral greys, screens near-black, no outlines. Like PolishTheme,
// the code below draws its colours as given (no light-panel remap); panel-level greys use nztFillColorMapped explicitly.
#undef nvgFillColor
#undef nvgStrokeColor
namespace oled {
using namespace ::oled;
inline NVGcolor grey(int v, int a = 255) { return nvgRGBA(v, v, v, a); }
inline NVGcolor acc(int a = 255) { return ::oled::shift(nvgRGBA(0xff, 0x7a, 0x00, a)); }   // the one accent (BACKDROP themes still turn it)
inline NVGcolor tRGBA(unsigned char r, unsigned char g, unsigned char b, unsigned char a) {
    switch ((r << 16) | (g << 8) | b) {
        case 0x0e0903: return nvgRGBA(0x0f, 0x0f, 0x10, a);   // screen body: near-black neutral
        case 0xffbe5a: return grey(0xd6, a);                   // screen values: light grey
        case 0xffb45a: return grey(0xb4, a);                   // tracks, dividers, ticks
        case 0xff700f: case 0xff7814: case 0xffaa46: case 0x78e65a: case 0xff281e: case 0xffb03c: case 0xff3228: return acc(a);
        case 0x281908: return nvgRGBA(0x2c, 0x2c, 0x2e, a);   // unlit cell
        case 0x2e1d0a: return nvgRGBA(0x3a, 0x3a, 0x3d, a);   // unlit meter segment
        case 0xfff0c8: return grey(0xff, a);                   // playhead
    }
    return nvgRGBA(r, g, b, a);
}
inline NVGcolor tRGB(unsigned char r, unsigned char g, unsigned char b) { return tRGBA(r, g, b, 255); }
inline NVGcolor amber(int a = 255) { return grey(0xd6, a); }
inline NVGcolor dim() { return grey(0x9a); }
inline NVGcolor green() { return acc(); }
inline NVGcolor outline(int a = 80) { return grey(0, 0); }   // no outlines
inline NVGcolor litFill() { return acc(); }
inline NVGcolor offFill() { return nvgRGB(0x2c, 0x2c, 0x2e); }
inline NVGcolor ink() { return nvgRGBA(20, 10, 2, 255); }
inline void box(const widget::Widget::DrawArgs& args, float W, float H, NVGcolor stroke = outline(), float strokeW = 0.8f) {
    nvgBeginPath(args.vg);
    nvgRoundedRect(args.vg, 0.f, 0.f, W, H, 2.f);
    nvgFillColor(args.vg, nvgRGB(0x0f, 0x0f, 0x10));
    nvgFill(args.vg);
    nvgBeginPath(args.vg);   // (no outline) start a fresh path, so dividers stroked next don't trace the body's edge
}
inline void dividerStroke(const widget::Widget::DrawArgs& args) {
    nvgStrokeColor(args.vg, grey(0xb4, 40));
    nvgStrokeWidth(args.vg, 0.6f);
    nvgStroke(args.vg);
}
// the display button cell, filled (lit: orange, dark ink; unlit: grey, light text), no outline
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
// a bare display for Cells to sit on: near-black, no outline
struct Box : TransparentWidget {
    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer == 1) oled::box(args, box.size.x, box.size.y);
        Widget::drawLayer(args, layer);
    }
};
} // namespace oled

// ---- POLISH LOOK parts (local copies of PolishTheme.hpp's PTOutPlate / PTTitle and the knob value ring) ----
// Knob value ring (NztGrayKnob's ring: same radius, width and panel-ring lookup), grey track, orange value.
template <int K>
struct PolGK : nztgk::GrayKnob<K> {
    // tick-only panels (nztgk::ringTickOnly): GrayKnob's scan runs in onAdd, before the widget knows its model, so a knob
    // without a panel ring (MORPH FILTER's MIX trimpot) never got its ring; look again once the model is known.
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
        nztStrokeColorMapped(args.vg, nvgRGBA(0xb4, 0xb4, 0xb4, 40));   // neutral track
        nvgStroke(args.vg);
        if (v > 0.001f) {
            nvgBeginPath(args.vg);
            nvgArc(args.vg, cx, cy, this->ringR, a0, a0 + (a1 - a0) * v, NVG_CW);
            (nvgStrokeColor)(args.vg, nvgRGB(0xff, 0x7a, 0x00));   // the value
            nvgStroke(args.vg);
        }
    }
};
// The house output plate: tonal lift + a SOLID orange edge (JACK RINGS + OUT PLATE rule, Dec 16 2026 21:44).
struct PolOutPlate : NztOutPlate {
    void draw(const DrawArgs& a) override {
        const float r = mm2px(1.f);
        nztPlateFill(a.vg, box.size, r, lift, light && !darkCard);   // (Dec 17 2026) light face: the dark plate of mock A
        nvgBeginPath(a.vg);
        const float sw = mm2px(0.3f);
        nvgRoundedRect(a.vg, sw * 0.5f, sw * 0.5f, box.size.x - sw, box.size.y - sw, r);
        (nvgStrokeColor)(a.vg, nvgRGB(0xff, 0x7a, 0x00));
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

// The header title, one line (PolishTheme.hpp's PTTitle, approved 21:17): the name in white bold, then a small grey spaced
// description on the same baseline. Place it at mm (11.5, 0). The light face keeps its header rules.
struct PolTitle : TransparentWidget {
    const char* name = "";
    const char* desc = "";
    void draw(const DrawArgs& args) override {   // HEADER TITLE (Dec 17 2026): the one shared rule (NztTitleFont.hpp)
        nztHeaderTitle(args.vg, this, name, desc);
    }
    static PolTitle* create(const char* name, const char* desc) {
        PolTitle* t = createWidget<PolTitle>(mm2px(Vec(11.5f, 0.f)));
        t->box.size = mm2px(Vec(190.f, 7.f));
        t->name = name; t->desc = desc;
        return t;
    }
};

// ---- POLISH LOOK (Dec 16 2026, Nick's approved mock-up mocks/GrainForge_polish_v1.png, mocks/POLISH_STANDARD.md) ----
// GRAIN-FORGE's panel parts (SynTHBloKGrainForge.hpp, shared with the FORGE FX modules, so it stays as it is) are
// subclassed here with the polish drawing: same positions, sizes, params, clicks and menus. One accent #ff7a00 for lit /
// on things and the knob value arcs, neutral greys, screens near-black, no outlines or frames. The white panel labels and
// the THROW STEPS head stay (Nick's Nov 26 GRAIN-FORGE choice). Output meters: lit segments orange, unlit grey.

// Knob scale dashes (as KnobTicks), neutral: grey end ticks, dark grey in between.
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

// Value arc around a knob (GFRing: same size and value), grey track, orange value.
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

// Stage screen: near-black, no outline; name + status light grey, the ON flag orange (was green).
struct PolStageDisplay : GFStageDisplay {
    void drawLayer(const DrawArgs& args, int layer) override {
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

// RND / throw-step / BYP buttons: soft grey, orange when on, no outline; the step that plays shows lighter (was a white frame).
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

// THROW STEPS' RND (same roll), filled, no outline.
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

// Three-way picker (same clicks): filled segments, the active one orange, no outline.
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

// BPM / step screen and the output meters (same click: peak reset). Meters: the 24 dBFS segments lit orange (the
// light-amber / orange / red zones become the one accent), unlit grey, the peak-hold segment orange at half strength.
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

// RANDOM screen (same clicks / scroll): FREEZE a filled segment (orange while frozen), faint grey dividers, no frames.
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
        for (int i = 1; i < 3; i++) {   // dividers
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

// PRESET screen (same clicks and list): the colour ramp goes, unlit cells grey, the current preset orange, the name light grey.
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

// Filter SEQ screen (same clicks, painting and menu): on bars orange, off bars faint grey, beat ticks faint grey.
struct PolSeqScreen : GFSeqScreen {
    void drawLayer(const DrawArgs& args, int layer) override {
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
            int a = i >= len ? 40 : seqMode ? 255 : 110;   // dim when SEQ isn't the trigger, dimmer past LENGTH
            nvgBeginPath(args.vg);
            nvgRect(args.vg, bx, H - 1.5f - bh, bw - 1.2f, bh);
            if (on) nvgFillColor(args.vg, i == pos && seqMode ? nvgRGBA(255, 255, 255, a) : oled::acc(a * 9 / 10));
            else nvgFillColor(args.vg, oled::grey(0xb4, a / 5));
            nvgFill(args.vg);
            if (i % 4 == 0) {   // beat ticks
                nvgBeginPath(args.vg);
                nvgRect(args.vg, bx, H - 1.2f, bw - 1.2f, 0.6f);
                nvgFillColor(args.vg, oled::grey(0xb4, 90));
                nvgFill(args.vg);
            }
        }
    }
};

// gfAddPanel() (SynTHBloKGrainForge.hpp) with the parts above: the same positions, sizes, params, lights and jacks.
static void polAddPanel(ModuleWidget* mw, SynTHBloKGrainForge* module) {
    using namespace rack::componentlibrary;
    auto at = [&](float x, float y) { return mm2px(Vec(x, y)); };
    auto label = [&](float cx, float cy, const std::string& text) {
        GFLabel* l = createWidget<GFLabel>(at(cx - 10.f, cy - 2.f));
        l->box.size = mm2px(Vec(20.f, 4.f)); l->text = text; l->white = true;   // white labels (Nov 26)
        mw->addChild(l);
    };
    auto knob = [&](float x, float y, int param, const char* name) {
        mw->addChild(PolTicks::create(Vec(x, y)));
        PolRing* r = createWidget<PolRing>(at(x - 5.5f, y - 5.5f));
        r->box.size = mm2px(Vec(11.f, 11.f)); r->module = module; r->param = param;
        mw->addChild(r);
        mw->addParam(createParamCentered<NztGK_S>(at(x, y), module, param));
        label(x, y + 7.f, name);
    };
    SynTHBloKGrainForge* m = module;
    typedef SynTHBloKGrainForge G;
    auto stage = [&](int i, int onParam, const char* name, std::function<std::string()> status) {
        float x0 = 2.f + i * 39.75f;
        PolStageDisplay* d = createWidget<PolStageDisplay>(at(x0 + 1.5f, 10.5f));
        d->box.size = mm2px(Vec(29.3f, 10.f)); d->mod = module; d->onParam = onParam; d->title = name; d->status = status;
        d->module = module; d->paramId = onParam; d->initParamQuantity();   // MIDI-MAP can learn the stage switch (Dec 3 2026)
        mw->addParam(d);
        PolButton* r = createParam<PolButton>(at(x0 + 31.4f, 10.5f), module, G::RND_PARAM + i);
        r->box.size = mm2px(Vec(5.9f, 10.f)); r->label = "RND";
        mw->addParam(r);
        return x0 + 19.4f;   // section centre
    };

    // ---- five stages, left to right in signal order ----
    float c = stage(0, G::SH_ON_PARAM, "SHUFFLE", [m]() -> std::string {
        int p = m ? clamp(m->slot(G::SH_PATTERN_PARAM), 0, kShufCount - 1) : 0;
        int s = m ? m->shuffle.src : -1;
        char b[24];
        if (s < 0) snprintf(b, sizeof b, "%s  LIVE", kShufName[p]); else snprintf(b, sizeof b, "%s  >%02d", kShufName[p], s + 1);
        return b;
    });
    knob(c - 9.f, 29.f, G::SH_PATTERN_PARAM, "PATTERN"); knob(c + 9.f, 29.f, G::SH_AMOUNT_PARAM, "AMOUNT");
    knob(c - 9.f, 44.f, G::SH_REV_PARAM, "REVERSE");     knob(c + 9.f, 44.f, G::SH_PITCH_PARAM, "OCTAVE");
    knob(c - 9.f, 59.f, G::SH_LEN_PARAM, "LENGTH");      knob(c + 9.f, 59.f, G::SH_MIX_PARAM, "MIX");

    c = stage(1, G::GL_ON_PARAM, "GLITCH", [m]() -> std::string { return m ? m->glitchEvent : "ROLL 1/16"; });
    knob(c - 9.f, 29.f, G::GL_CHANCE_PARAM, "CHANCE"); knob(c + 9.f, 29.f, G::GL_ROLL_PARAM, "ROLL");
    knob(c - 9.f, 44.f, G::GL_REV_PARAM, "REVERSE");   knob(c + 9.f, 44.f, G::GL_STOP_PARAM, "STOP");
    knob(c - 9.f, 59.f, G::GL_CRUSH_PARAM, "CRUSH");   knob(c + 9.f, 59.f, G::GL_MIX_PARAM, "MIX");

    c = stage(2, G::RB_ON_PARAM, "ROBOT", [m]() -> std::string {
        int root = m ? m->slot(G::RB_ROOT_PARAM) : 12, ch = m ? clamp(m->slot(G::RB_CHORD_PARAM), 0, 7) : 3;
        return std::string(kNote[root % 12]) + std::to_string(1 + (root + 9) / 12) + " " + kChordName[ch];
    });
    knob(c - 9.f, 29.f, G::RB_ROOT_PARAM, "ROOT");   knob(c + 9.f, 29.f, G::RB_CHORD_PARAM, "CHORD");
    knob(c - 9.f, 44.f, G::RB_VOWEL_PARAM, "VOWEL"); knob(c + 9.f, 44.f, G::RB_RING_PARAM, "RING");
    knob(c - 9.f, 59.f, G::RB_Q_PARAM, "RES");       knob(c + 9.f, 59.f, G::RB_MIX_PARAM, "MIX");

    c = stage(3, G::PU_ON_PARAM, "PULSE", [m]() -> std::string {
        if (m && m->inputs[G::OPEN_INPUT].getVoltage() > 1.f) return "OPEN";
        int p = m ? clamp(m->slot(G::PU_PATTERN_PARAM), 0, kPulseCount - 1) : 3;
        int md = m ? clamp(m->slot(G::PU_MODE_PARAM), 0, 2) : 0;
        return std::string(kPulseName[p]) + "  " + kModeName[md];
    });
    knob(c - 13.f, 29.f, G::PU_CUTOFF_PARAM, "CUTOFF");   knob(c, 29.f, G::PU_RES_PARAM, "RES");     knob(c + 13.f, 29.f, G::PU_DEPTH_PARAM, "DEPTH");
    knob(c - 13.f, 44.f, G::PU_PATTERN_PARAM, "PATTERN"); knob(c, 44.f, G::PU_DECAY_PARAM, "DECAY"); knob(c + 13.f, 44.f, G::PU_MIX_PARAM, "MIX");
    PolModeButton* mode = createParam<PolModeButton>(at(c - 8.f, 58.f), module, G::PU_MODE_PARAM);
    mode->box.size = mm2px(Vec(16.f, 6.5f));
    mw->addParam(mode);

    c = stage(4, G::DL_ON_PARAM, "WARP DELAY", [m]() -> std::string {
        int t = m ? clamp(m->slot(G::DL_TIME_PARAM), 0, kDelayCount - 1) : 8;
        float w = m ? m->params[G::DL_WARP_PARAM].getValue() : 0.f;
        char b[24]; snprintf(b, sizeof b, "%s  %+.0f st", kDelayName[t], w);
        return b;
    });
    knob(c - 13.f, 29.f, G::DL_TIME_PARAM, "TIME");  knob(c, 29.f, G::DL_FDBK_PARAM, "FDBK");   knob(c + 13.f, 29.f, G::DL_WARP_PARAM, "WARP");
    knob(c - 13.f, 44.f, G::DL_ROUTE_PARAM, "ROUTE"); knob(c, 44.f, G::DL_TONE_PARAM, "TONE");  knob(c + 13.f, 44.f, G::DL_MIX_PARAM, "ECHO");
    {   // section header 1.22x bold #ececec (unchanged)
        GFLabel* l = createWidget<GFLabel>(at(c - 10.f, 56.f - 2.f));
        l->box.size = mm2px(Vec(20.f, 4.f)); l->text = "THROW STEPS"; l->header = true;
        mw->addChild(l);
    }
    PolThrowRoll* roll = createWidget<PolThrowRoll>(at(c + 12.f, 54.4f));   // right edge = throw grid's
    roll->box.size = mm2px(Vec(5.8f, 3.2f)); roll->module = module;
    mw->addChild(roll);
    float bx0 = c - 17.4f;
    for (int i = 0; i < G::kThrowSteps; i++) {   // two rows: 1-8, 9-16
        PolButton* b = createParam<PolButton>(at(bx0 + (i % 8) * 4.4f, 58.5f + (i / 8) * 6.5f), module, G::throwParam(i));
        b->box.size = mm2px(Vec(4.f, 5.5f)); b->playIdx = i; b->gf = module;
        mw->addParam(b);
    }

    // ---- bottom: status + meter, gains, jacks ----
    PolStatus* st = createWidget<PolStatus>(at(5.f, 79.5f));
    st->box.size = mm2px(Vec(20.f, 14.f)); st->module = module;
    mw->addChild(st);
    PolStatus* mt = createWidget<PolStatus>(at(27.f, 79.5f));
    mt->box.size = mm2px(Vec(30.f, 14.f)); mt->module = module; mt->part = 1;
    mw->addChild(mt);
    PolRndPanel* rp = createWidget<PolRndPanel>(at(59.f, 79.5f));
    rp->box.size = mm2px(Vec(36.f, 14.f)); rp->module = module;
    mw->addChild(rp);
    PolPresetBar* pb = createWidget<PolPresetBar>(at(5.f, 95.5f));   // under BPM, same width
    pb->box.size = mm2px(Vec(20.f, 8.f)); pb->module = module;
    mw->addChild(pb);
    PolSeqScreen* sq = createWidget<PolSeqScreen>(at(27.f, 95.5f));   // filter env TRIG + SEQ, under METER .. RANDOM
    sq->box.size = mm2px(Vec(68.f, 8.f)); sq->module = module;
    PolButton* byb = createParam<PolButton>(at(97.f, 97.5f), module, G::FLT_BYPASS_PARAM);   // lit = filter bypassed
    byb->box.size = mm2px(Vec(5.f, 4.f)); byb->label = "BYP";
    mw->addParam(byb);
    mw->addChild(sq);
    knob(104.f, 86.5f, G::IN_GAIN_PARAM, "INPUT");
    auto midKnob = [&](float x, float y, int param, const char* name) {
        mw->addChild(PolTicks::create(Vec(x, y), 13.5f / 11.f));   // scaled with the ring
        PolRing* r = createWidget<PolRing>(at(x - 6.75f, y - 6.75f));
        r->box.size = mm2px(Vec(13.5f, 13.5f)); r->module = module; r->param = param;
        mw->addChild(r);
        mw->addParam(createParamCentered<NztGK_M>(at(x, y), module, param));
        label(x, y + 8.5f, name);
    };
    midKnob(118.f, 84.f, G::FILTER_PARAM, "FILTER");
    knob(132.f, 84.f, G::FLT_RES_PARAM, "RES");
    knob(145.f, 84.f, G::FLT_ENV_PARAM, "ENV");
    static const char* const stageNames[3] = {"1", "2", "3"};
    PolModeButton* stg = createParam<PolModeButton>(at(151.5f, 77.5f), module, G::FLT_STAGES_PARAM);
    stg->box.size = mm2px(Vec(5.5f, 13.5f)); stg->names = stageNames; stg->vertical = true;
    mw->addParam(stg);
    label(154.25f, 93.f, "STG");
    PolModeButton* typ = createParam<PolModeButton>(at(158.f, 77.5f), module, G::FLT_MODE_PARAM);
    typ->box.size = mm2px(Vec(7.f, 13.5f)); typ->vertical = true;   // LP / BP / HP
    mw->addParam(typ);
    label(161.5f, 93.f, "TYPE");
    const int adsr[4] = {G::FLT_ATK_PARAM, G::FLT_DEC_PARAM, G::FLT_SUS_PARAM, G::FLT_REL_PARAM};
    const char* an[4] = {"A", "D", "S", "R"};
    for (int i = 0; i < 4; i++) {
        float x = 120.f + i * 10.f;
        mw->addParam(createParamCentered<NztGK_T>(at(x, 98.5f), module, adsr[i]));
        label(x - 4.6f, 98.5f, an[i]);
    }
    for (int i = 0; i < 4; i++)   // stage LEDs under the trimpots
        mw->addChild(createLightCentered<GFMicroLight<RedGreenBlueLight>>(at(120.f + i * 10.f, 103.2f), module, G::ADSR_LED + i * 3));
    mw->addParam(createParamCentered<NztGK_T>(at(161.f, 98.5f), module, G::FLT_AMP_PARAM));   // env -> level
    label(156.2f, 98.5f, "V");
    midKnob(174.f, 86.5f, G::DRYWET_PARAM, "DRY / WET");
    knob(191.f, 86.5f, G::OUT_GAIN_PARAM, "OUTPUT");

    const char* jn[9] = {"IN L", "IN R", "CLOCK", "RESET", "OPEN", "GLITCH", "GATE", "L", "R"};
    const float jx[9] = {12.f, 24.f, 46.f, 73.75f, 101.5f, 129.25f, 157.f, 181.2f, 191.2f};
    polOutPlate(mw, 176.18f, 103.8f, 176.18f + 20.04f, 103.8f + 13.9f);   // house output plate, solid orange edge
    label(186.2f, 106.f, "OUT");
    for (int i = 0; i < 9; i++) {
        float x = jx[i];
        label(x, 106.f, jn[i]);
        Vec p = at(x, 113.f);
        if (i < 7) mw->addInput(createInputCentered<BlackJack>(p, module, i));
        else mw->addOutput(createOutputCentered<BlackJack>(p, module, i - 7));
    }
}

struct SynTHBloKGrainForgeWidget : ModuleWidget {
    SynTHBloKGrainForgeWidget(SynTHBloKGrainForge* module) {
        setModule(module);
        setPanel(APP->window->loadSvg(asset::plugin(pluginInstance, "res/SynTHBloKGrainForge.svg")));
        using namespace rack::componentlibrary;
        addStdScrews(this);   // polish Nov 29 2026: VCV's screw spots (were 3.5 mm in from each corner)
        addNztFooter(this);
        addLightSwap(this, "res/SynTHBloKGrainForge.svg");   // LIGHT PANEL (Dec 5 2026)
        // POLISH LOOK: the one-line header title (was GFTitle: "SynTHBloK" over an orange "GRAIN-FORGE")
        addChild(PolTitle::create("GRAIN-FORGE", "5-STAGE FX CHAIN \xC2\xB7 SHUFFLE \xC2\xB7 GLITCH \xC2\xB7 ROBOT \xC2\xB7 PULSE \xC2\xB7 WARP DELAY"));
        polAddPanel(this, module);
        (void) &gfAddPanel;   // the shared header's own panel builder (FORGE FX uses it), not used here
    }
    void appendContextMenu(Menu* menu) override { addLightMenu(menu, module); }   // LIGHT PANEL (Dec 5 2026)
};

} // namespace

Model* modelSynTHBloKGrainForge = createModel<WithLight<SynTHBloKGrainForge>, SynTHBloKGrainForgeWidget>("GrainForge");
