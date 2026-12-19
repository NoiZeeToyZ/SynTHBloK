// BACKDROP's DREAM LAB (Nov 2026): its own 33 HP module (40 HP until Nov 9 2026; DREAM CV folded in, Nov 9 2026: the CV column on the right), the panel of the DREAM LAB expander (SynTHBloKDreamLabWidget,
// in SynTHBloKBackdrop.cpp). It works for the BACKDROP next to it (else the first one in the patch).
// Nov 9 2026, simplified round GENESIS (DreamMath.hpp): drop ONE picture (its 24 colours lead; the picture itself is never
// drawn), set the criteria (BRIGHT, BUSY, SYMMETRY, DEPTH, DIMENSION: they bend the dice), click the palette to roll it, press DREAM: one new genome in the
// viewer. All on one card: picture, colours and dice in a row, the dream below, DREAM and DROP IT side by side. DROP IT draws it full size into MY IMAGES and puts it on the rack.
// Included by SynTHBloKBackdrop.cpp (inside its namespace, after myImagesDir() and useImage()).
// Pictures are read and written with the stb_image that Rack itself carries (the SDK's dep/include).
// (its includes, DreamEngine.hpp, stb_image and <thread>, are at the top of SynTHBloKBackdrop.cpp: not inside a namespace)

// BACKDROP's own face (res/SynTHBloKBackdrop.svg), drawn in code for its expanders (DREAM LAB, DREAM CV) so they match:
// #111 with its soft top-to-bottom shade, the #080808 header strip and its orange rule, the #161616 card, the name in
// orange where BACKDROP has its own (no "SynTHBloK"), the grey footer, Rack's panel border. Joined to the module on its
// left, the seam between them is painted over and the left edge goes: one module.
static void drawBackdropFace(NVGcontext* vg, float W, float H, bool joinedLeft, const char* name, const char* desc = "") {
    float mm = mm2px(1.f), jx = joinedLeft ? -1.5f : 0.f, jw = W + (joinedLeft ? 1.5f : 0.f);
    nvgBeginPath(vg); nvgRect(vg, 0, 0, W, H); nvgFillColorRaw(vg, nztFace(nvgRGB(0x11, 0x11, 0x11), nvgRGB(0x2b, 0x2b, 0x2b))); nvgFill(vg);   // DARK FACE #2b2b2b (Dec 12 2026)
    nvgBeginPath(vg); nvgRect(vg, 0, 0, W, H);
    nvgFillPaint(vg, nvgLinearGradient(vg, 0, 0, 0, H, nvgRGBA(255, 255, 255, 9), nvgRGBA(0, 0, 0, 41))); nvgFill(vg);
    if (joinedLeft) {   // HEADER TITLE (Dec 17 2026): no black header strip, so the seam is the face up there too
        nvgBeginPath(vg); nvgRect(vg, -1.5f, 0.f, 1.5f, 7 * mm - 0.15f * mm);
        nvgFillPaint(vg, nvgLinearGradient(vg, 0, 0, 0, H, nztFace(nvgRGB(0x14, 0x14, 0x14), nvgRGB(0x2d, 0x2d, 0x2d)), nztFace(nvgRGB(0x0e, 0x0e, 0x0e), nvgRGB(0x24, 0x24, 0x24)))); nvgFill(vg);
    }
    nvgBeginPath(vg); nvgRect(vg, jx, 7 * mm - 0.15f * mm, jw, 0.3f * mm); nvgFillColor(vg, nvgRGBA(0xff, 0x7a, 0x00, 191)); nvgFill(vg);
    if (joinedLeft) {   // over the neighbour's right border line, below the header
        nvgBeginPath(vg); nvgRect(vg, -1.5f, 7 * mm + 0.15f * mm, 1.5f, H - 7 * mm - 0.15f * mm - 1.f);
        nvgFillPaint(vg, nvgLinearGradient(vg, 0, 0, 0, H, nztFace(nvgRGB(0x14, 0x14, 0x14), nvgRGB(0x2d, 0x2d, 0x2d)), nztFace(nvgRGB(0x0e, 0x0e, 0x0e), nvgRGB(0x24, 0x24, 0x24)))); nvgFill(vg);   // seam = the face (DARK FACE)
    }
    nvgBeginPath(vg); nvgRoundedRect(vg, 2.5f * mm, 9 * mm, W - 5 * mm, 113.9f * mm, 1.2f * mm);   // polish Nov 29 2026: ends 122.9 (VCV screws below)
    nvgFillColor(vg, nvgRGB(0x16, 0x16, 0x16)); nvgFill(vg);   // POLISH LOOK: the card without its edge
    // HEADER TITLE (Dec 17 2026): the one shared rule (NztTitleFont.hpp); centred, as DREAM LAB shows its "NO BACKDROP"
    // status at the header's right (like a header light)
    nztHeaderTitleAt(vg, W, name, desc, true);
    drawNztFooter(vg, W);   // polish Nov 29 2026: the NoiZee ToYz lettering (was small grey text)
    nvgBeginPath(vg);   // Rack's panel border (as on an SVG panel): top, bottom, right, and the left one only when not joined
    nvgMoveTo(vg, joinedLeft ? 0.f : 0.5f, 0.5f); nvgLineTo(vg, W - 0.5f, 0.5f); nvgLineTo(vg, W - 0.5f, H - 0.5f); nvgLineTo(vg, joinedLeft ? 0.f : 0.5f, H - 0.5f);
    if (!joinedLeft) nvgClosePath(vg);
    nvgStrokeColor(vg, nvgRGBAf(0.5f, 0.5f, 0.5f, 0.5f)); nvgStrokeWidth(vg, 1.f); nvgStroke(vg);
}

struct DreamLab;
static DreamLab* gDreamLab = NULL;   // one at a time

struct DreamLab : widget::Widget {   // not opaque: a click off the controls drags the module, as on any panel
    bool joinedLeft = false;   // a BACKDROP touches its left side: the two read as one module
    int64_t moduleId = -1;
    static constexpr float PW = 495.f, PH = 380.f;   // 33 HP, the module's height
    static constexpr float LABW = 375.f;              // the dream card's share (25 HP); the CV column takes the rest
    // THE CV COLUMN (Nov 9 2026, DREAM CV folded in): one column of jacks, one of trims. 13 rows: DREAM and DROP IT
    // (triggers, no trim), then BRIGHT, BUSY, SYMMETRY, DEPTH, DIMENSION, then PULSE, TINT, ZOOM, DIM, DRIFT X, DRIFT Y,
    // a thin rule between the groups. Positions in px, shared with the module widget that places the jacks and trims
    static float cvCardX() { return LABW - mm2px(2.f); }
    static float cvCardW() { return PW - mm2px(4.2f) - cvCardX(); }
    static float cvJackX() { return cvCardX() + cvCardW() - mm2px(12.2f); }
    static float cvTrimX() { return cvCardX() + cvCardW() - mm2px(4.6f); }
    static float cvRowY(int i) {   // the 13 rows spread evenly from under IN / TRIM to the card's foot (no empty band at the bottom)
        const float top = 20.8f, bot = 121.8f - 6.2f, st = (bot - top) / 12.7f;   // 12 steps + two group rules of 0.35 step
        return mm2px(top + i * st + (i >= 2 ? 0.35f * st : 0.f) + (i >= 7 ? 0.35f * st : 0.f));
    }
    static const char* cvName(int i) { static const char* const N[13] = {"DREAM", "DROP IT", "BRIGHT", "BUSY", "SYMMETRY", "DEPTH", "DIMENSION", "PULSE", "TINT", "ZOOM", "DIM", "DRIFT X", "DRIFT Y"}; return N[i]; }
    // what the CV adds to BRIGHT, BUSY, SYMMETRY, DEPTH, DIMENSION (through its trim; the module widget sets it each frame)
    float cvAdd[5] = {0, 0, 0, 0, 0};
    float eff(float base, int k) { return clamp(base + cvAdd[k], 0.f, 1.f); }
    struct Pic { std::string path; std::vector<uint8_t> rgb; int w = 0, h = 0; int nvg = -1; std::vector<uint8_t> thumb; int tw = 0, th = 0; };
    std::vector<Pic> pics;   // one picture at most
    dream::Reading reading;
    bool haveReading = false;
    float steer = 0.8f;      // how much the picture's colours lead (kept for DREAM CV's STEER default)
    uint32_t seedBase = 1;
    std::string status;      // what is going on (only a COULDN'T ... shows, under the dream)
    // the dream, drawn on a worker thread
    struct Job { std::atomic<bool> done{false}; int w = 640, h = 400; dream::Recipe rec; std::vector<uint8_t> rgba; bool toRack = false, sent = false; };
    std::shared_ptr<Job> job;
    int dreamImg = -1; dream::Recipe dreamRec; std::string dreamName; bool haveDream = false;
    NVGcontext* vgUsed = NULL;
    // DROP IT: drawn full size on a worker thread, saved in MY IMAGES and put on the rack
    struct Keep { std::atomic<bool> done{false}; bool ok = false; std::string path; };
    std::shared_ptr<Keep> keep;
    // where things are on the panel, for clicks
    Rect rView, rRemove, rDream, rDreamView, rDrop;
    Rect rBright, rBusy, rSym, rDepth, rDim, rPal; int dragWhich = 0;   // 1 BRIGHT, 2 BUSY, 4 SYMMETRY, 5 DEPTH, 6 DIMENSION
    bool dragging = false;
    // the criteria: BRIGHT and BUSY follow the picture until you drag them; SYMMETRY and DEPTH are yours. They bend
    // GENESIS's dice, never fix the result
    float brightSet = -1.f, busySet = -1.f, symSet = 0.65f, depthSet = 0.4f, dimSet = 0.5f;
    // THE PALETTE (Nov 9 2026): 64 colours, the picture's (k-means), or with no picture a made-up scheme. A click rolls
    // it: a new handful of them comes into play (lit; the rest dim), or with no picture a whole new scheme. Dreams draw
    // only from the ones in play
    dream::RGB made[dream::WIDE]; std::vector<int> act; uint32_t palSeed = 99u;
    const dream::RGB* allCols() { return haveReading ? reading.wide : made; }
    int allN() { return haveReading ? reading.wideN : dream::WIDE; }
    void makeUp(std::mt19937& rng) {   // 8 hues (golden angle, a triad or neighbours), each in 8 shades, darkest first
        std::uniform_real_distribution<float> U(0.f, 1.f);
        float h0 = U(rng); int kind = (int) (U(rng) * 3) % 3;
        for (int i = 0; i < 8; i++) {
            float h = kind == 0 ? h0 + i * 0.381966f : kind == 1 ? h0 + (i % 3) / 3.f + (U(rng) - 0.5f) * 0.05f : h0 + (U(rng) - 0.5f) * 0.25f;
            float sat = 0.6f + 0.4f * U(rng);
            for (int k = 0; k < 8; k++) made[i * 8 + k] = dream::hsv(h - std::floor(h), sat * (1.f - 0.25f * k / 7.f), 12.f + 243.f * k / 7.f);
        }
        std::sort(made, made + dream::WIDE, [](dream::RGB a, dream::RGB b) { return dream::luma(a) < dream::luma(b); });
    }
    void rollPalette(bool newScheme) {
        palSeed = palSeed * 1664525u + 1013904223u + (uint32_t) (system::getTime() * 1000.0);
        std::mt19937 rng(palSeed);
        std::uniform_real_distribution<float> U(0.f, 1.f);
        if (newScheme && !haveReading) makeUp(rng);
        int n = allN(); act.clear();
        if (n <= 0) return;
        std::vector<int> idx; for (int i = 1; i < n; i++) idx.push_back(i);
        std::shuffle(idx.begin(), idx.end(), rng);
        int k = std::min((int) idx.size(), 8 + (int) (U(rng) * 9));   // 8-16 in play
        act.push_back(0);   // the darkest always: the dream's base
        act.push_back(1 + (int) (U(rng) * std::max(1, n / 4 - 1)));   // and one of the dark quarter: its shadows
        for (int i = 0; i < k; i++) if (std::find(act.begin(), act.end(), idx[i]) == act.end()) act.push_back(idx[i]);
        std::sort(act.begin(), act.end());
    }
    std::vector<dream::RGB> activeCols() {
        if (act.empty()) rollPalette(!haveReading);
        std::vector<dream::RGB> v; const dream::RGB* c = allCols(); int n = allN();
        for (int i : act) if (i < n) v.push_back(c[i]);
        return v;
    }
    float brightNow() { return brightSet >= 0 ? brightSet : haveReading ? reading.bright : 0.45f; }
    float busyNow() { return busySet >= 0 ? busySet : haveReading ? reading.busy : 0.5f; }
    float ceilNow() { return 110.f + 150.f * eff(brightNow(), 0); }   // the brightest a background may get (BRIGHT, with its CV)

    DreamLab() { gDreamLab = this; std::mt19937 rng((uint32_t) (system::getTime() * 1000.0)); makeUp(rng); rollPalette(false); }
    // free the picture's thumbnail, the dream and the background image (they stayed in video memory before Nov 11 2026)
    void freeImages() {
        if (vgUsed) {
            for (Pic& p : pics) if (p.nvg >= 0) nvgDeleteImage(vgUsed, p.nvg);
            if (dreamImg >= 0) nvgDeleteImage(vgUsed, dreamImg);
        }
        if (bgVg && bgImg >= 0) nvgDeleteImage(bgVg, bgImg);
        for (Pic& p : pics) p.nvg = -1;
        dreamImg = -1; bgImg = -1; bgFor.clear();
        vgUsed = NULL; bgVg = NULL;
    }
    // CRASH ON QUIT (Dec 18 2026, Rack's log: nvgDeleteImage inside ~DreamLab while Rack closed): when Rack closes, its drawing
    // context goes before the panel, so the images are freed here, while it still exists; the destructor then has nothing to do.
    // (They are made again on the next draw if the context comes back, e.g. after a window / screen change.)
    void onContextDestroy(const ContextDestroyEvent& e) override {
        freeImages();
        widget::Widget::onContextDestroy(e);
    }
    ~DreamLab() override {
        if (gDreamLab == this) gDreamLab = NULL;
        if (APP && APP->window) freeImages();   // removed from a running Rack: free them; Rack closing: already freed (or the context is gone)
    }

    SynTHBloKBackdrop* mod() { return APP->engine ? dynamic_cast<SynTHBloKBackdrop*>(APP->engine->getModule(moduleId)) : NULL; }
    // the BACKDROP's background as a file: its art look (res/backdrops) or its picture; empty for the drawn looks
    int bgImg = -1; std::string bgFor; NVGcontext* bgVg = NULL;
    std::string rackBgPath() {
        SynTHBloKBackdrop* m = mod();
        if (!m || !m->showBg) return "";
        if (m->lookOn) return m->look >= LOOK_ART ? asset::plugin(pluginInstance, string::f("res/backdrops/%s.jpg", kArtFile[clamp(m->look - LOOK_ART, 0, kArtN - 1)])) : "";
        return bgImagePath(m);
    }

    // ---- the picture in ----
    void addPicture(const std::string& path) {
        int w = 0, h = 0, n = 0;
        unsigned char* d = stbi_load(path.c_str(), &w, &h, &n, 3);
        if (!d) { status = "COULDN'T READ " + string::uppercase(system::getFilename(path)); return; }
        Pic p; p.path = path; p.w = w; p.h = h;
        p.rgb.assign(d, d + (size_t) w * h * 3);
        stbi_image_free(d);
        float k = std::min(1.f, std::min(480.f / w, 240.f / h)); p.tw = std::max(1, (int) (w * k)); p.th = std::max(1, (int) (h * k));
        p.thumb.resize((size_t) p.tw * p.th * 4);
        for (int y = 0; y < p.th; y++) for (int x = 0; x < p.tw; x++) {
            const uint8_t* s = &p.rgb[((size_t) std::min(h - 1, (int) (y / k)) * w + std::min(w - 1, (int) (x / k))) * 3];
            uint8_t* o = &p.thumb[((size_t) y * p.tw + x) * 4];
            o[0] = s[0]; o[1] = s[1]; o[2] = s[2]; o[3] = 255;
        }
        while (!pics.empty()) removePicture(0);   // one picture: a new one takes its place
        pics.push_back(std::move(p));
        reread();
        // the colours are read once, here: the full-size pixels aren't needed again (a 12 MP photo is ~36 MB)
        for (Pic& q : pics) { std::vector<uint8_t>().swap(q.rgb); }
        status = "64 COLOURS READ";
    }
    void removePicture(int i) {
        brightSet = busySet = -1.f;   // a new picture: follow it again
        if (i < 0 || i >= (int) pics.size()) return;
        if (pics[i].nvg >= 0 && vgUsed) nvgDeleteImage(vgUsed, pics[i].nvg);
        pics.erase(pics.begin() + i);
        reread();
    }
    void reread() {
        dream::Sampler S;
        for (Pic& p : pics) S.add(p.rgb.data(), p.w, p.h);
        haveReading = !pics.empty();
        if (haveReading) reading = S.read(seedBase);
        rollPalette(false);   // a new handful from the new colours
    }
    void onPathDrop(const PathDropEvent& e) override {
        if (!e.paths.empty()) addPicture(e.paths.back());
        e.consume(this);
    }
    void browse() {
        osdialog_filters* f = osdialog_filters_parse("Images:png,jpg,jpeg,bmp,gif");
        char* path = osdialog_file(OSDIALOG_OPEN, NULL, NULL, f);
        osdialog_filters_free(f);
        if (path) { addPicture(path); std::free(path); }
    }

    // ---- DREAM: one GENESIS genome, in the picture's 24 colours (or a made-up scheme), shaped by the criteria ----
    bool dreaming() { return job && !job->done; }
    void dreamNow(bool toRack = false) {
        if (job && !job->done) return;
        std::shared_ptr<Job> j = std::make_shared<Job>(); j->toRack = toRack;
        seedBase = seedBase * 1664525u + 1013904223u + (uint32_t) (system::getTime() * 1000.0);
        std::mt19937 rng(seedBase);
        std::uniform_real_distribution<float> U(0.f, 1.f);
        dream::Recipe& r = j->rec;
        r.style = dream::GENESIS; r.seed = seedBase;
        float busyE = eff(busyNow(), 1), depthE = eff(depthSet, 3);   // the sliders, moved by their CV
        r.complexC = busyE; r.symC = eff(symSet, 2); r.depthC = depthE; r.dimC = eff(dimSet, 4); r.busy = busyE;
        r.pool = activeCols();   // the colours in play
        r.pal = dream::fromWide(r.pool.data(), (int) r.pool.size(), rng);
        if (U(rng) < 0.25f * (0.5f + depthE)) r.relief = 0.3f + 0.6f * U(rng);   // DEPTH: sometimes lit like a sculpted surface
        r.ceil = ceilNow();
        job = j;
        status = "DREAMING...";
        std::thread([j]() {
            dream::Img im = dream::render(j->rec, j->w, j->h);
            j->rgba.resize((size_t) j->w * j->h * 4);
            for (size_t p = 0, n = (size_t) j->w * j->h; p < n; p++)
                for (int c = 0; c < 4; c++) j->rgba[p * 4 + c] = c == 3 ? 255 : (uint8_t) clamp((int) std::lround(im.p[p * 3 + c]), 0, 255);
            j->done = true;
        }).detach();
    }
    // DROP IT: the dream at full size (1920 x 1200), into MY IMAGES, and onto the rack
    std::shared_ptr<std::vector<uint8_t>> shownPx; int shownW = 0, shownH = 0;   // the dream in the viewer (RGBA)
    void dropNow() {
#ifdef NZT_DEMO
        status = "DROP IT: FULL VERSION ONLY";   // NZT DEMO (Nov 30 2026): no saving, so no PNG into MY IMAGES
        return;
#endif
        if (!haveDream || (keep && !keep->done)) return;
        std::shared_ptr<Keep> k = std::make_shared<Keep>();
        dream::Recipe rec = dreamRec;
        time_t t = std::time(NULL); char stamp[32]; std::strftime(stamp, sizeof stamp, "%Y%m%d-%H%M%S", std::localtime(&t));
        k->path = system::join(myImagesDir(), string::f("dream-%s.png", stamp));
        keep = k;
        // INSTANT (Nov 9 2026): the viewer's dream goes onto the rack now (crossfading in); the sharp full-size one
        // replaces it when it is drawn
        if (shownPx) { gCv.pending = shownPx; gCv.pw = shownW; gCv.ph = shownH; }
        status = "DRAWING IT FULL SIZE...";
        std::thread([k, rec]() {
            dream::Img im = dream::render(rec, 1920, 1200);
            std::vector<uint8_t> out(im.p.size());
            for (size_t i = 0; i < out.size(); i++) out[i] = (uint8_t) clamp((int) std::lround(im.p[i]), 0, 255);
            k->ok = stbi_write_png(k->path.c_str(), 1920, 1200, 3, out.data(), 1920 * 3) != 0;   // (Rack's stb has no JPEG writer)
            k->done = true;
        }).detach();
    }

    void step() override {
        box.size = Vec(PW, PH);
        if (job && job->done && job->toRack && !job->sent) {   // a DREAM trigger: it crossfades onto the rack straight away (folded too)
            job->sent = true;
            gCv.pending = std::make_shared<std::vector<uint8_t>>(job->rgba); gCv.pw = job->w; gCv.ph = job->h;
        }
        if (keep && keep->done) {
            if (keep->ok) {
                if (SynTHBloKBackdrop* m = mod()) { useImage(m, keep->path); m->themeIdx = -1; m->lookOn = false; }
                gCv.clear = true; gCv.shown.reset();   // a dream the CV laid on the rack steps aside
                status = "DROPPED: " + string::uppercase(system::getFilename(keep->path)) + " (ON THE RACK, IN MY IMAGES)";
            }
            else status = "COULDN'T SAVE IT IN MY IMAGES";
            keep.reset();
        }
        Widget::step();
    }

    // ---- drawing ----
    void text(NVGcontext* vg, float x, float y, float size, NVGcolor c, const std::string& s, int align = NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE) {
        std::shared_ptr<window::Font> f = APP->window->uiFont;
        if (!f) return;
        nvgFontFaceId(vg, f->handle); nvgFontSize(vg, size); nvgTextAlign(vg, align);
        if (nztLightNow()) c.a = 1.f;   // LIGHT PANEL: full-strength lettering on the grey panels
        nvgFillColor(vg, c);
        nvgText(vg, x, y, s.c_str(), NULL);
    }
    void rect(NVGcontext* vg, Rect r, NVGcolor c, float rad = 3.f) {
        nvgBeginPath(vg); nvgRoundedRect(vg, r.pos.x, r.pos.y, r.size.x, r.size.y, rad); nvgFillColor(vg, c); nvgFill(vg);
    }
    void rectRaw(NVGcontext* vg, Rect r, NVGcolor c, float rad = 3.f) {   // LIGHT PANEL: exactly this colour (no light-face map)
        nvgBeginPath(vg); nvgRoundedRect(vg, r.pos.x, r.pos.y, r.size.x, r.size.y, rad); nvgFillColorRaw(vg, c); nvgFill(vg);
    }
    void frame(NVGcontext* vg, Rect r, NVGcolor c, float wdt = 1.f, float rad = 3.f) {
        nvgBeginPath(vg); nvgRoundedRect(vg, r.pos.x + 0.5f, r.pos.y + 0.5f, r.size.x - 1, r.size.y - 1, rad);
        nvgStrokeColor(vg, c); nvgStrokeWidth(vg, wdt); nvgStroke(vg);
    }
    void image(NVGcontext* vg, int img, Rect r, float rad = 3.f) {
        NVGpaint p = nvgImagePattern(vg, r.pos.x, r.pos.y, r.size.x, r.size.y, 0.f, img, 1.f);
        nvgBeginPath(vg); nvgRoundedRect(vg, r.pos.x, r.pos.y, r.size.x, r.size.y, rad); nvgFillPaint(vg, p); nvgFill(vg);
    }
    void oledBox(NVGcontext* vg, Rect r) {
        float mm = mm2px(1.f);   // BACKDROP's OLED panel: #070605, a #2c2c2c edge
        nvgBeginPath(vg); nvgRoundedRect(vg, r.pos.x, r.pos.y, r.size.x, r.size.y, 1.2f * mm);
        nvgFillColorRaw(vg, nztLightNow() ? nvgRGB(0x5a, 0x58, 0x56) : nvgRGB(0x08, 0x08, 0x08)); nvgFill(vg);   // LIGHT PANEL: grey panels, a step lighter than the header (Nick); POLISH LOOK: neutral black, no edge
    }
    NVGcolor col(dream::RGB c) { return nvgRGB((int) clamp(c.r, 0.f, 255.f), (int) clamp(c.g, 0.f, 255.f), (int) clamp(c.b, 0.f, 255.f)); }
    // BACKDROP's keys, so the two modules match: square, softly backlit amber, brighter when hovered, brightest with a
    // lit rim when on; amber text, warm white when on
    Vec hoverPos = Vec(-1, -1);
    void onHover(const HoverEvent& e) override { hoverPos = e.pos; e.consume(this); }   // ours, so onLeave comes too
    void onLeave(const LeaveEvent& e) override { hoverPos = Vec(-1, -1); }
    void keyBox(NVGcontext* vg, Rect r, bool on) {
        bool hot = r.contains(hoverPos);
        nvgBeginPath(vg); nvgRect(vg, r.pos.x, r.pos.y, r.size.x, r.size.y);
        // POLISH LOOK: filled soft grey, a step lighter when hovered, the one orange when on; no rim
        nvgFillColor(vg, on ? oled::shift(nvgRGB(0xff, 0x7a, 0x00)) : hot ? nvgRGB(0x36, 0x36, 0x3a) : nvgRGB(0x2a, 0x2a, 0x2d)); nvgFill(vg);
    }
    void keyText(NVGcontext* vg, Rect r, const std::string& t, bool on, float size) {
        std::shared_ptr<window::Font> f = APP->window->uiFont;
        if (!f) return;
        nvgFontFaceId(vg, f->handle);
        nvgFontSize(vg, size); nvgTextLetterSpacing(vg, 0.15f);
        float bw = nvgTextBounds(vg, 0, 0, t.c_str(), NULL, NULL);
        if (bw > r.size.x - 2.f) { nvgFontSize(vg, size * 0.82f); nvgTextLetterSpacing(vg, 0.f); }
        nvgSave(vg); nvgIntersectScissor(vg, r.pos.x + 0.5f, r.pos.y, r.size.x - 1.f, r.size.y);
        nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        nvgFillColor(vg, on ? nvgRGB(0x14, 0x0a, 0x02) : nvgRGB(0xd6, 0xd6, 0xd6));   // POLISH LOOK: dark ink on orange, else light grey
        nvgText(vg, r.pos.x + r.size.x * 0.5f, r.pos.y + r.size.y * 0.5f + 0.3f, t.c_str(), NULL);
        nvgRestore(vg);
        nvgTextLetterSpacing(vg, 0.f);
    }
    void key(NVGcontext* vg, Rect r, const std::string& t, bool on, float size) { keyBox(vg, r, on); keyText(vg, r, t, on, size); }
    // a CONTOURED key (Nov 9 2026: DREAM and DROP IT): rounded, lit from above and shaded at the foot like a moulded cap,
    // a soft highlight along its top edge; the same amber levels as keyBox (rest, hover, on)
    void contourKey(NVGcontext* vg, Rect r, const std::string& t, bool on, float size) {
        bool hot = r.contains(hoverPos);
        float rad = std::min(6.f, r.size.y * 0.22f);
        // POLISH LOOK: a soft grey filled key, same rounding; the one orange when on; no rim or highlight
        nvgBeginPath(vg); nvgRoundedRect(vg, r.pos.x, r.pos.y, r.size.x, r.size.y, rad);
        nvgFillColor(vg, on ? oled::shift(nvgRGB(0xff, 0x7a, 0x00)) : hot ? nvgRGB(0x36, 0x36, 0x3a) : nvgRGB(0x2a, 0x2a, 0x2d));
        nvgFill(vg);
        keyText(vg, r, t, on, size);
    }

    void draw(const DrawArgs& args) override {
        NztAccentOff accentOff;   // COLOUR THEME: the pictures keep their own colours
        NVGcontext* vg = args.vg;
        if (vgUsed && vgUsed != vg) { for (Pic& p : pics) p.nvg = -1; dreamImg = -1; }   // a new window: images go
        vgUsed = vg;
        const NVGcolor DIM = nvgRGB(0x9a, 0x9a, 0x9a), AMBER = nvgRGB(0xd6, 0xd6, 0xd6);   // POLISH LOOK: mid / light grey (were amber)
        float mm = mm2px(1.f);
        drawBackdropFace(vg, PW, PH, joinedLeft, "DREAM LAB", "BACKGROUND GENERATOR");
        if (!mod()) text(vg, PW - mm2px(11.5f), mm2px(4.f), 7.5f, DIM, "NO BACKDROP", NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE);   // POLISH LOOK: grey (no red)
        bool working = job && !job->done, dropping = keep && !keep->done;
        NztKeepDark nztKeepDark;   // (Dec 17 2026, Nick: no white screens or keys) below the face: the card, screens and keys keep the dark look

        // ONE CARD (Nov 9 2026). Top row: the picture, its 24 colours (the same size as the picture's box), and BEND THE
        // DICE beside both. The dream below them, in the middle; DREAM and DROP IT side by side at the bottom.
        Rect L(4.2f * mm, 11.2f * mm, LABW - 8.4f * mm, 110.6f * mm);
        oledBox(vg, L);
        const float M = 3.33f * mm;   // the card's edge, 3.33 mm from the dream's
        float x = L.pos.x + M, y0 = L.pos.y, iw = L.size.x - 2 * M;
        const float BW = 90.f, BH = 54.f, GAP = 9.f, by = y0 + M;   // (no section titles: Nov 9 2026)   // the two boxes, side by side, the same size
        // 1: the picture
        rView = Rect(x, by, BW, BH);
        rRemove = Rect(-100, -100, 0, 0);
        rectRaw(vg, rView, nztLightNow() ? nvgRGB(0x2e, 0x2c, 0x2a) : nvgRGB(0x03, 0x03, 0x03), 0.f);   // LIGHT PANEL: a few shades off black
        if (!pics.empty()) {
            Pic& p = pics[0];
            if (p.nvg < 0) p.nvg = nvgCreateImageRGBA(vg, p.tw, p.th, 0, p.thumb.data());
            float k = std::min(rView.size.x / p.tw, rView.size.y / p.th), w = p.tw * k, h = p.th * k;
            image(vg, p.nvg, Rect(rView.pos.x + (rView.size.x - w) / 2, rView.pos.y + (rView.size.y - h) / 2, w, h), 0.f);
            rRemove = Rect(rView.pos.x + rView.size.x - 15, rView.pos.y + 2, 13, 13);
            rect(vg, rRemove, nvgRGBA(0, 0, 0, 200), 0.f);
            key(vg, rRemove, "\xc3\x97", false, 9.f);
        }
        else {
            text(vg, rView.pos.x + BW / 2, rView.pos.y + BH / 2 - 6, 14, DIM, "+", NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
            nvgTextLetterSpacing(vg, 0.4f);
            text(vg, rView.pos.x + BW / 2, rView.pos.y + BH / 2 + 10, 6.5f, DIM, "DROP IMAGE HERE", NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
            nvgTextLetterSpacing(vg, 0.f);
        }
        // POLISH LOOK: no outline
        // 2: THE PALETTE, 64 colours 8 x 8 in a box the picture's size, darkest first; the ones in play lit, the rest dim.
        // A click rolls it
        float cx0 = x + BW + GAP;
        {
            Rect box(cx0, by, BW, BH); rPal = box;
            rectRaw(vg, box, nztLightNow() ? nvgRGB(0x2e, 0x2c, 0x2a) : nvgRGB(0x03, 0x03, 0x03), 0.f);   // LIGHT PANEL: a few shades off black
            const int AC = 8, AR = (dream::WIDE + AC - 1) / AC; float gap = 1.f, pad = 3.f;
            float sw = (BW - 2 * pad - (AC - 1) * gap) / AC, sh = (BH - 2 * pad - (AR - 1) * gap) / AR;
            const dream::RGB* cs = allCols(); int n = allN();
            for (int i = 0; i < dream::WIDE; i++) {
                Rect r(box.pos.x + pad + (i % AC) * (sw + gap), box.pos.y + pad + (i / AC) * (sh + gap), sw, sh);
                if (i >= n) { rect(vg, r, nvgRGB(0x12, 0x12, 0x12), 0.f); continue; }   // POLISH LOOK: an empty cell filled, not outlined
                bool on = std::find(act.begin(), act.end(), i) != act.end();
                dream::RGB c = cs[i]; float k = on ? 1.f : 0.22f;
                rect(vg, r, col(dream::rgb(c.r * k, c.g * k, c.b * k)), 0.f);
            }
            bool hot = rPal.contains(hoverPos);
            // POLISH LOOK: no outline (the cells keep their real colours)
            // the hint that a click rolls it: a small cycle arrow in the corner, a tag across the foot when hovered
            {
                float ax = box.pos.x + box.size.x - 6.5f, ay = box.pos.y + box.size.y - 6.5f, ar = 3.6f;
                nvgBeginPath(vg); nvgCircle(vg, ax, ay, ar + 2.2f); nvgFillColor(vg, nvgRGBA(7, 7, 7, 220)); nvgFill(vg);
                nvgBeginPath(vg); nvgArc(vg, ax, ay, ar, -2.6f, 1.9f, NVG_CW);
                nvgStrokeColor(vg, nvgRGBA(0xd6, 0xd6, 0xd6, hot ? 255 : 170)); nvgStrokeWidth(vg, 1.1f); nvgStroke(vg);
                float hx = ax + ar * std::cos(1.9f), hy = ay + ar * std::sin(1.9f);   // the arrow head, at the arc's end
                nvgBeginPath(vg); nvgMoveTo(vg, hx - 2.2f, hy - 0.4f); nvgLineTo(vg, hx + 0.6f, hy + 1.8f); nvgLineTo(vg, hx + 1.2f, hy - 1.6f); nvgClosePath(vg);
                nvgFillColor(vg, nvgRGBA(0xd6, 0xd6, 0xd6, hot ? 255 : 170)); nvgFill(vg);
            }
            if (hot) {
                nvgBeginPath(vg); nvgRect(vg, box.pos.x + 1, box.pos.y + box.size.y - 11, box.size.x - 16, 10); nvgFillColor(vg, nvgRGBA(7, 7, 7, 225)); nvgFill(vg);
                nvgTextLetterSpacing(vg, 0.4f);
                text(vg, box.pos.x + 4, box.pos.y + box.size.y - 6, 6.f, AMBER, "CLICK TO ROLL");
                nvgTextLetterSpacing(vg, 0.f);
            }
        }
        // 3: bend the dice, beside both: four sliders filling the boxes' height
        float bx0 = cx0 + BW + GAP, bw = x + iw - bx0;
        float y = by + 1;
        int mk = 0;   // which slider (for its CV tick)
        auto meter = [&](const char* name, float v, Rect* hit) {
            float ve = eff(v, mk), dv = cvAdd[mk]; mk++;
            text(vg, bx0, y + 3.5f, 6.5f, DIM, name);
            Rect track(bx0 + 48, y, bw - 48 - 26, 7);
            rect(vg, track, nvgRGB(0x14, 0x14, 0x14), 0.f);   // POLISH LOOK: a dark well with the one orange as the value fill
            nvgBeginPath(vg); nvgRect(vg, track.pos.x, track.pos.y, std::max(3.f, track.size.x * clamp(v, 0.f, 1.f)), 7); nvgFillColor(vg, oled::shift(nvgRGB(0xff, 0x7a, 0x00))); nvgFill(vg);
            if (std::fabs(dv) > 0.005f) {   // the CV moves it: a bright tick where it is now
                float tx = track.pos.x + track.size.x * ve;
                nvgBeginPath(vg); nvgRect(vg, tx - 1.f, track.pos.y - 1.5f, 2.f, track.size.y + 3.f); nvgFillColor(vg, nvgRGB(0xff, 0xff, 0xff)); nvgFill(vg);
            }
            text(vg, track.pos.x + track.size.x + 4, y + 3.5f, 7.5f, DIM, string::f("%d%%", (int) std::lround(clamp(ve, 0.f, 1.f) * 100)));
            if (hit) *hit = Rect(track.pos.x, track.pos.y - 2, track.size.x, 11);
            y += 11.4f;
        };
        meter("BRIGHT", brightNow(), &rBright);
        meter("BUSY", busyNow(), &rBusy);
        meter("SYMMETRY", symSet, &rSym);
        meter("DEPTH", depthSet, &rDepth);
        meter("DIMENSION", dimSet, &rDim);

        // 4: the dream, in the middle between the top row and the keys
        if (job && job->done) {   // a finished dream: into a texture
            if (dreamImg >= 0) nvgDeleteImage(vg, dreamImg);
            dreamImg = nvgCreateImageRGBA(vg, job->w, job->h, 0, job->rgba.data());
            shownPx = std::make_shared<std::vector<uint8_t>>(job->rgba); shownW = job->w; shownH = job->h;   // kept for an instant DROP IT
            dreamRec = job->rec;
            haveDream = true; job.reset(); working = false;
            status = "LIKE IT? DROP IT ON THE RACK (OR DREAM AGAIN)";
        }
        float vt = by + BH + M, vw = iw, vh = vw / 1.6f, vb = vt + vh;   // the rack's own shape, 16:10, the card's width
        float keyY = vb + M, keyH = y0 + L.size.y - M - keyY;   // the keys fill what is left, 3.33 mm all round
        rDreamView = Rect(x + (iw - vw) / 2, vt, vw, vh);
        rectRaw(vg, rDreamView, nztLightNow() ? nvgRGB(0x2e, 0x2c, 0x2a) : nvgRGB(0x03, 0x03, 0x03), 0.f);   // LIGHT PANEL: a few shades off black
        if (haveDream && dreamImg >= 0) image(vg, dreamImg, rDreamView, 0.f);
        else {   // no dream yet (a patch just opened): the viewer shows the BACKDROP's background (Nick, Nov 14 2026)
            std::string bp = rackBgPath();
            if (bgVg != vg) { bgImg = -1; bgFor.clear(); bgVg = vg; }
            if (bp != bgFor) {
                if (bgImg >= 0) nvgDeleteImage(vg, bgImg);
                bgImg = bp.empty() ? -1 : nvgCreateImage(vg, bp.c_str(), 0); bgFor = bp;
            }
            if (bgImg >= 0) image(vg, bgImg, rDreamView, 0.f);
        }
        if (working) {   // dreaming: a dim veil over the last one
            rect(vg, rDreamView, nvgRGBA(0, 0, 0, 120), 0.f);
            text(vg, rDreamView.pos.x + vw / 2, vt + vh / 2, 10, AMBER, "DREAMING...", NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        }
        // POLISH LOOK: no outline
        // no name, no instructions (Nov 9 2026): only an error shows, along the dream's foot
        if (status.compare(0, 8, "COULDN'T") == 0) {
            rect(vg, Rect(rDreamView.pos.x, vb - 16, vw, 16), nvgRGBA(0, 0, 0, 170), 0.f);
            text(vg, x + iw / 2, vb - 8, 8.f, oled::shift(nvgRGB(0xff, 0x7a, 0x00)), status, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        }
        // DREAM and DROP IT, side by side at the bottom
        float kw = (iw - M) / 2;
        rDream = Rect(x, keyY, kw, keyH);
        contourKey(vg, rDream, working ? "DREAMING..." : "DREAM", working, 14.f);
        rDrop = Rect(x + kw + M, keyY, kw, keyH);
        contourKey(vg, rDrop, dropping ? "DROPPING..." : "DROP IT", dropping, 14.f);
        // THE CV COLUMN: its card, IN and TRIM over the columns, the names, a rule between the groups
        {
            Rect C(cvCardX(), 11.2f * mm, cvCardW(), 110.6f * mm);
            oledBox(vg, C);
            nvgTextLetterSpacing(vg, 0.6f);
            text(vg, cvJackX(), C.pos.y + 3.2f * mm, 6.f, AMBER, "IN", NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
            text(vg, cvTrimX(), C.pos.y + 3.2f * mm, 6.f, AMBER, "TRIM", NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
            nvgTextLetterSpacing(vg, 0.3f);
            for (int i = 0; i < 13; i++) text(vg, C.pos.x + 2.4f * mm, cvRowY(i), 6.2f, nvgRGB(0xbb, 0xbb, 0xbb), cvName(i));   // POLISH LOOK: panel-label grey
            nvgTextLetterSpacing(vg, 0.f);
            for (int g : {2, 7}) {
                float ry = (cvRowY(g - 1) + cvRowY(g)) * 0.5f;
                nvgBeginPath(vg); nvgRect(vg, C.pos.x + 2.4f * mm, ry - 0.12f * mm, C.size.x - 4.8f * mm, 0.25f * mm); nvgFillColor(vg, nvgRGB(0x55, 0x55, 0x55)); nvgFill(vg);   // POLISH LOOK: grey rule
            }
        }
        if (!haveDream) { nvgBeginPath(vg); nvgRoundedRect(vg, rDrop.pos.x, rDrop.pos.y, rDrop.size.x, rDrop.size.y, std::min(6.f, rDrop.size.y * 0.22f)); nvgFillColor(vg, nvgRGBA(7, 7, 7, 140)); nvgFill(vg); }   // nothing to drop yet: dimmed
    }

    // ---- mouse ----
    int control(Vec p) {   // -1: not a control, so the click goes to the module (dragging, the menu)
        if (rView.contains(p) || rRemove.contains(p)) return 1;
        if (rBright.contains(p) || rBusy.contains(p) || rSym.contains(p) || rDepth.contains(p) || rDim.contains(p)) return 2;
        if (rPal.contains(p)) return 4;
        if (rDream.contains(p) || rDrop.contains(p)) return 3;
        return -1;
    }
    float* sliderAt(Vec p, int& which) {
        if (rBright.contains(p)) { which = 1; if (brightSet < 0) brightSet = brightNow(); return &brightSet; }
        if (rBusy.contains(p)) { which = 2; if (busySet < 0) busySet = busyNow(); return &busySet; }
        if (rSym.contains(p)) { which = 4; return &symSet; }
        if (rDepth.contains(p)) { which = 5; return &depthSet; }
        if (rDim.contains(p)) { which = 6; return &dimSet; }
        return NULL;
    }
    void onButton(const ButtonEvent& e) override {
        if (e.button != GLFW_MOUSE_BUTTON_LEFT) return;
        Vec p = e.pos;
        if (control(p) < 0) return;
        e.consume(this);
        if (e.action != GLFW_PRESS) return;
        if (rRemove.contains(p)) { removePicture(0); status = "PICTURE OUT: DROP ANOTHER, OR DREAM IN MADE-UP COLOURS"; return; }
        if (rView.contains(p)) { browse(); return; }
        int which = 0;
        if (float* v = sliderAt(p, which)) {
            Rect r = which == 1 ? rBright : which == 2 ? rBusy : which == 4 ? rSym : which == 5 ? rDepth : rDim;
            *v = clamp((p.x - r.pos.x) / r.size.x, 0.f, 1.f); dragging = true; dragWhich = which; return;
        }
        if (rPal.contains(p)) { rollPalette(true); return; }
        if (rDream.contains(p)) { dreamNow(); return; }
        if (rDrop.contains(p)) { dropNow(); return; }
    }
    void onDragStart(const DragStartEvent& e) override { if (dragging) e.consume(this); }
    void onDragMove(const DragMoveEvent& e) override {
        if (!dragging) return;
        float dv = e.mouseDelta.x / std::max(0.01f, getAbsoluteZoom()) / std::max(1.f, rBusy.size.x);
        float* v = dragWhich == 1 ? &brightSet : dragWhich == 2 ? &busySet : dragWhich == 4 ? &symSet : dragWhich == 5 ? &depthSet : &dimSet;
        *v = clamp(*v + dv, 0.f, 1.f);
    }
    void onDragEnd(const DragEndEvent& e) override { dragging = false; }
};

// DREAM: a toggle (Dec 17 2026, Nick). No DREAM LAB yet: one goes right of this BACKDROP, sliding the modules there
// right to make room. One already in the patch: it is removed and the modules to its right slide back left.
static void openDreamLab(SynTHBloKBackdrop* m) {
    if (!m || !APP->scene || !APP->scene->rack || !modelSynTHBloKDreamLab) return;
    for (app::ModuleWidget* w : APP->scene->rack->getModules()) if (w->model == modelSynTHBloKDreamLab) {
        float x = w->box.pos.x, y = w->box.pos.y, wd = w->box.size.x;
        w->removeAction();   // (undoable)
        std::vector<app::ModuleWidget*> v;
        for (app::ModuleWidget* o : APP->scene->rack->getModules())
            if (std::fabs(o->box.pos.y - y) <= 1.f && o->box.pos.x >= x + wd - 1.f) v.push_back(o);
        std::sort(v.begin(), v.end(), [](app::ModuleWidget* a, app::ModuleWidget* b) { return a->box.pos.x < b->box.pos.x; });
        for (app::ModuleWidget* o : v) APP->scene->rack->setModulePosForce(o, Vec(o->box.pos.x - wd, o->box.pos.y));
        return;
    }
    app::ModuleWidget* bw = APP->scene->rack->getModule(m->id);
    if (!bw) return;
    engine::Module* dm = modelSynTHBloKDreamLab->createModule();
    APP->engine->addModule(dm);
    app::ModuleWidget* dw = modelSynTHBloKDreamLab->createModuleWidget(dm);
    APP->scene->rack->addModule(dw);
    APP->scene->rack->setModulePosForce(dw, Vec(bw->box.pos.x + bw->box.size.x, bw->box.pos.y));   // pushes the row right
    history::ModuleAdd* h = new history::ModuleAdd;
    h->name = "add DREAM LAB";
    h->setModule(dw);
    APP->history->push(h);
}
