static void drawBackdropFace(NVGcontext* vg, float W, float H, bool joinedLeft, const char* name, const char* desc = "") {
    float mm = mm2px(1.f), jx = joinedLeft ? -1.5f : 0.f, jw = W + (joinedLeft ? 1.5f : 0.f);
    nvgBeginPath(vg); nvgRect(vg, 0, 0, W, H); nvgFillColorRaw(vg, nztFace(nvgRGB(0x11, 0x11, 0x11), nvgRGB(0x2b, 0x2b, 0x2b))); nvgFill(vg);
    nvgBeginPath(vg); nvgRect(vg, 0, 0, W, H);
    if (!nztLightNow()) { nvgFillPaint(vg, nvgLinearGradient(vg, 0, 0, 0, H, nvgRGBA(255, 255, 255, 9), nvgRGBA(0, 0, 0, 41))); nvgFill(vg); }
    if (joinedLeft) {
        nvgBeginPath(vg); nvgRect(vg, -1.5f, 0.f, 1.5f, 7 * mm - 0.15f * mm);
        nvgFillPaint(vg, nvgLinearGradient(vg, 0, 0, 0, H, nztFace(nvgRGB(0x14, 0x14, 0x14), nvgRGB(0x2d, 0x2d, 0x2d)), nztFace(nvgRGB(0x0e, 0x0e, 0x0e), nvgRGB(0x24, 0x24, 0x24)))); nvgFill(vg);
    }
    nvgBeginPath(vg); nvgRect(vg, jx, 7 * mm - 0.15f * mm, jw, 0.3f * mm); nvgFillColor(vg, nvgRGBA(0xff, 0x7a, 0x00, 191)); nvgFill(vg);
    if (joinedLeft) {
        nvgBeginPath(vg); nvgRect(vg, -1.5f, 7 * mm + 0.15f * mm, 1.5f, H - 7 * mm - 0.15f * mm - 1.f);
        nvgFillPaint(vg, nvgLinearGradient(vg, 0, 0, 0, H, nztFace(nvgRGB(0x14, 0x14, 0x14), nvgRGB(0x2d, 0x2d, 0x2d)), nztFace(nvgRGB(0x0e, 0x0e, 0x0e), nvgRGB(0x24, 0x24, 0x24)))); nvgFill(vg);
    }

    nztHeaderTitleAt(vg, W, name, desc, true);
    drawNztFooter(vg, W);
    nvgBeginPath(vg);
    nvgMoveTo(vg, joinedLeft ? 0.f : 0.5f, 0.5f); nvgLineTo(vg, W - 0.5f, 0.5f); nvgLineTo(vg, W - 0.5f, H - 0.5f); nvgLineTo(vg, joinedLeft ? 0.f : 0.5f, H - 0.5f);
    if (!joinedLeft) nvgClosePath(vg);
    nvgStrokeColor(vg, nvgRGBAf(0.5f, 0.5f, 0.5f, 0.5f)); nvgStrokeWidth(vg, 1.f); nvgStroke(vg);
}

struct DreamLab;
static DreamLab* gDreamLab = NULL;

struct DreamLab : widget::Widget {
    bool joinedLeft = false;
    int64_t moduleId = -1;
    static constexpr float PW = 495.f, PH = 380.f;
    static constexpr float LABW = 375.f;

    static float cvCardX() { return LABW - mm2px(2.f); }
    static float cvCardW() { return PW - mm2px(4.2f) - cvCardX(); }
    static float cvJackX() { return cvCardX() + cvCardW() - mm2px(12.2f); }
    static float cvTrimX() { return cvCardX() + cvCardW() - mm2px(4.6f); }
    static float cvRowY(int i) {
        const float top = 20.8f, bot = 121.8f - 6.2f, st = (bot - top) / 12.7f;
        return mm2px(top + i * st + (i >= 2 ? 0.35f * st : 0.f) + (i >= 7 ? 0.35f * st : 0.f));
    }
    static const char* cvName(int i) { static const char* const N[13] = {"DREAM", "DROP IT", "BRIGHT", "BUSY", "SYMMETRY", "DEPTH", "DIMENSION", "PULSE", "TINT", "ZOOM", "DIM", "DRIFT X", "DRIFT Y"}; return N[i]; }

    float cvAdd[5] = {0, 0, 0, 0, 0};
    float eff(float base, int k) { return clamp(base + cvAdd[k], 0.f, 1.f); }
    struct Pic { std::string path; std::vector<uint8_t> rgb; int w = 0, h = 0; int nvg = -1; std::vector<uint8_t> thumb; int tw = 0, th = 0; };
    std::vector<Pic> pics;
    dream::Reading reading;
    bool haveReading = false;
    float steer = 0.8f;
    uint32_t seedBase = 1;
    std::string status;

    struct Job { std::atomic<bool> done{false}; int w = 640, h = 400; dream::Recipe rec; std::vector<uint8_t> rgba; bool toRack = false, sent = false; };
    std::shared_ptr<Job> job;
    int dreamImg = -1; dream::Recipe dreamRec; std::string dreamName; bool haveDream = false;
    NVGcontext* vgUsed = NULL;

    struct Keep { std::atomic<bool> done{false}; bool ok = false; std::string path; };
    std::shared_ptr<Keep> keep;

    Rect rView, rRemove, rDream, rDreamView, rDrop;
    Rect rBright, rBusy, rSym, rDepth, rDim, rPal; int dragWhich = 0;
    bool dragging = false;

    float brightSet = -1.f, busySet = -1.f, symSet = 0.65f, depthSet = 0.4f, dimSet = 0.5f;

    dream::RGB made[dream::WIDE]; std::vector<int> act; uint32_t palSeed = 99u;
    const dream::RGB* allCols() { return haveReading ? reading.wide : made; }
    int allN() { return haveReading ? reading.wideN : dream::WIDE; }
    void makeUp(std::mt19937& rng) {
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
        int k = std::min((int) idx.size(), 8 + (int) (U(rng) * 9));
        act.push_back(0);
        act.push_back(1 + (int) (U(rng) * std::max(1, n / 4 - 1)));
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
    float ceilNow() { return 110.f + 150.f * eff(brightNow(), 0); }

    DreamLab() { gDreamLab = this; std::mt19937 rng((uint32_t) (system::getTime() * 1000.0)); makeUp(rng); rollPalette(false); }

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

    void onContextDestroy(const ContextDestroyEvent& e) override {
        freeImages();
        widget::Widget::onContextDestroy(e);
    }
    ~DreamLab() override {
        if (gDreamLab == this) gDreamLab = NULL;
        if (APP && APP->window) freeImages();
    }

    SynTHBloKBackdrop* mod() { return APP->engine ? dynamic_cast<SynTHBloKBackdrop*>(APP->engine->getModule(moduleId)) : NULL; }

    int bgImg = -1; std::string bgFor; NVGcontext* bgVg = NULL;
    std::string rackBgPath() {
        SynTHBloKBackdrop* m = mod();
        if (!m || !m->showBg) return "";
        if (m->lookOn) return m->look >= LOOK_ART ? asset::plugin(pluginInstance, string::f("res/backdrops/%s.jpg", kArtFile[clamp(m->look - LOOK_ART, 0, kArtN - 1)])) : "";
        return bgImagePath(m);
    }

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
        while (!pics.empty()) removePicture(0);
        pics.push_back(std::move(p));
        reread();

        for (Pic& q : pics) { std::vector<uint8_t>().swap(q.rgb); }
        status = "64 COLOURS READ";
    }
    void removePicture(int i) {
        brightSet = busySet = -1.f;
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
        rollPalette(false);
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

    bool dreaming() { return job && !job->done; }
    void dreamNow(bool toRack = false) {
        if (job && !job->done) return;
        std::shared_ptr<Job> j = std::make_shared<Job>(); j->toRack = toRack;
        seedBase = seedBase * 1664525u + 1013904223u + (uint32_t) (system::getTime() * 1000.0);
        std::mt19937 rng(seedBase);
        std::uniform_real_distribution<float> U(0.f, 1.f);
        dream::Recipe& r = j->rec;
        r.style = dream::GENESIS; r.seed = seedBase;
        float busyE = eff(busyNow(), 1), depthE = eff(depthSet, 3);
        r.complexC = busyE; r.symC = eff(symSet, 2); r.depthC = depthE; r.dimC = eff(dimSet, 4); r.busy = busyE;
        r.pool = activeCols();
        r.pal = dream::fromWide(r.pool.data(), (int) r.pool.size(), rng);
        if (U(rng) < 0.25f * (0.5f + depthE)) r.relief = 0.3f + 0.6f * U(rng);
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

    std::shared_ptr<std::vector<uint8_t>> shownPx; int shownW = 0, shownH = 0;
    void dropNow() {
#ifdef NZT_DEMO
        status = "DROP IT: FULL VERSION ONLY";
        return;
#endif
        if (!haveDream || (keep && !keep->done)) return;
        std::shared_ptr<Keep> k = std::make_shared<Keep>();
        dream::Recipe rec = dreamRec;
        time_t t = std::time(NULL); char stamp[32]; std::strftime(stamp, sizeof stamp, "%Y%m%d-%H%M%S", std::localtime(&t));
        k->path = system::join(myImagesDir(), string::f("dream-%s.png", stamp));
        keep = k;

        if (shownPx) { gCv.pending = shownPx; gCv.pw = shownW; gCv.ph = shownH; }
        status = "DRAWING IT FULL SIZE...";
        std::thread([k, rec]() {
            dream::Img im = dream::render(rec, 1920, 1200);
            std::vector<uint8_t> out(im.p.size());
            for (size_t i = 0; i < out.size(); i++) out[i] = (uint8_t) clamp((int) std::lround(im.p[i]), 0, 255);
            k->ok = stbi_write_png(k->path.c_str(), 1920, 1200, 3, out.data(), 1920 * 3) != 0;
            k->done = true;
        }).detach();
    }

    void step() override {
        box.size = Vec(PW, PH);
        if (job && job->done && job->toRack && !job->sent) {
            job->sent = true;
            gCv.pending = std::make_shared<std::vector<uint8_t>>(job->rgba); gCv.pw = job->w; gCv.ph = job->h;
        }
        if (keep && keep->done) {
            if (keep->ok) {
                if (SynTHBloKBackdrop* m = mod()) { useImage(m, keep->path); m->themeIdx = -1; m->lookOn = false; }
                gCv.clear = true; gCv.shown.reset();
                status = "DROPPED: " + string::uppercase(system::getFilename(keep->path)) + " (ON THE RACK, IN MY IMAGES)";
            }
            else status = "COULDN'T SAVE IT IN MY IMAGES";
            keep.reset();
        }
        Widget::step();
    }

    void text(NVGcontext* vg, float x, float y, float size, NVGcolor c, const std::string& s, int align = NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE) {
        std::shared_ptr<window::Font> f = APP->window->uiFont;
        if (!f) return;
        nvgFontFaceId(vg, f->handle); nvgFontSize(vg, size); nvgTextAlign(vg, align);
        if (nztLightNow()) c.a = 1.f;
        nvgFillColor(vg, c);
        nvgText(vg, x, y, s.c_str(), NULL);
    }
    void rect(NVGcontext* vg, Rect r, NVGcolor c, float rad = 3.f) {
        nvgBeginPath(vg); nvgRoundedRect(vg, r.pos.x, r.pos.y, r.size.x, r.size.y, rad); nvgFillColor(vg, c); nvgFill(vg);
    }
    void rectRaw(NVGcontext* vg, Rect r, NVGcolor c, float rad = 3.f) {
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
    bool litFace = false;
    NVGcolor face(NVGcolor c) const { return litFace ? nztLightColor(c) : c; }
    void section(NVGcontext* vg, float x, float w) {
        const float mm = mm2px(1.f), y = 8.4f * mm, h = 114.5f * mm;
        nvgBeginPath(vg);
        nvgRoundedRect(vg, x, y, w, h, 1.2f * mm);
        if (litFace) nvgFillColorRaw(vg, nvgRGB(0xe0, 0xdd, 0xd8));
        else nvgFillPaint(vg, nvgLinearGradient(vg, 0.f, y, 0.f, y + h, nvgRGBA(0x1d, 0x1d, 0x1d, 230), nvgRGBA(0x15, 0x15, 0x15, 230)));
        nvgFill(vg);
    }
    void glass(NVGcontext* vg, Rect r) {
        fsHole(vg, r.pos.x, r.pos.y, r.size.x, r.size.y, 2.f);
        nvgBeginPath(vg);
        nvgRoundedRect(vg, r.pos.x, r.pos.y, r.size.x, r.size.y, 2.f);
        nvgFillColorRaw(vg, nvgRGB(0x08, 0x08, 0x08));
        nvgFill(vg);
    }
    void sunk(NVGcontext* vg, Rect r) {
        nvgBeginPath(vg);
        nvgRoundedRect(vg, r.pos.x, r.pos.y, r.size.x, r.size.y, 2.f);
        nvgFillPaint(vg, nvgBoxGradient(vg, r.pos.x + 0.5f, r.pos.y + 1.8f, r.size.x - 1.f, r.size.y + 2.f, 2.f, 3.f, nvgRGBAf(0.f, 0.f, 0.f, 0.f), nvgRGBAf(0.f, 0.f, 0.f, 0.8f)));
        nvgFill(vg);
    }
    NVGcolor col(dream::RGB c) { return nvgRGB((int) clamp(c.r, 0.f, 255.f), (int) clamp(c.g, 0.f, 255.f), (int) clamp(c.b, 0.f, 255.f)); }

    Vec hoverPos = Vec(-1, -1);
    void onHover(const HoverEvent& e) override { hoverPos = e.pos; e.consume(this); }
    void onLeave(const LeaveEvent& e) override { hoverPos = Vec(-1, -1); }
    void keyBox(NVGcontext* vg, Rect r, bool on) {
        bool hot = r.contains(hoverPos);
        nvgBeginPath(vg); nvgRect(vg, r.pos.x, r.pos.y, r.size.x, r.size.y);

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
        nvgFillColor(vg, on ? nvgRGB(0x14, 0x0a, 0x02) : nvgRGB(0xd6, 0xd6, 0xd6));
        nvgText(vg, r.pos.x + r.size.x * 0.5f, r.pos.y + r.size.y * 0.5f + 0.3f, t.c_str(), NULL);
        nvgRestore(vg);
        nvgTextLetterSpacing(vg, 0.f);
    }
    void key(NVGcontext* vg, Rect r, const std::string& t, bool on, float size) { keyBox(vg, r, on); keyText(vg, r, t, on, size); }

    FsKey softDream, softDrop;
    void contourKey(NVGcontext* vg, Rect r, const std::string& t, bool on, float size, FsKey& k) {
        bool over = r.contains(hoverPos);
        k.run(NULL, on ? 1.f : 0.f, over && nztsoft::Key::held(this));
        nvgSave(vg);
        nvgTranslate(vg, r.pos.x, r.pos.y);
        k.paint(vg, r.size, FsKey::off(kFsGrey), oled::shift(nvgRGB(0xff, 0x7a, 0x00)), 2.4f);
        nvgRestore(vg);
        keyText(vg, Rect(r.pos.plus(Vec(0.f, k.dip())), r.size), t, on, size);
    }

    void draw(const DrawArgs& args) override {
        NztAccentOff accentOff;
        NVGcontext* vg = args.vg;
        if (vgUsed && vgUsed != vg) { for (Pic& p : pics) p.nvg = -1; dreamImg = -1; }
        vgUsed = vg;
        const NVGcolor DIM = nvgRGB(0x9a, 0x9a, 0x9a), AMBER = nvgRGB(0xd6, 0xd6, 0xd6), INK = nvgRGB(0xe6, 0xe6, 0xe6);
        float mm = mm2px(1.f);
        drawBackdropFace(vg, PW, PH, joinedLeft, "DREAM LAB", "BACKGROUND GENERATOR");
        if (!mod()) text(vg, PW - mm2px(11.5f), mm2px(4.f), 7.5f, DIM, "NO BACKDROP", NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE);
        bool working = job && !job->done, dropping = keep && !keep->done;
        litFace = nztLightNow();
        NztKeepDark nztKeepDark;

        Rect L(4.2f * mm, 11.2f * mm, LABW - 8.4f * mm, 110.6f * mm);
        section(vg, 2.5f * mm, LABW - 2.5f * mm - 2.7f * mm);
        const float M = 3.33f * mm;
        float x = L.pos.x + M, y0 = L.pos.y, iw = L.size.x - 2 * M;
        const float BW = 90.f, BH = 54.f, GAP = 9.f, by = y0 + M;

        rView = Rect(x, by, BW, BH);
        rRemove = Rect(-100, -100, 0, 0);
        glass(vg, rView);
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
            text(vg, rView.pos.x + BW / 2, rView.pos.y + BH / 2 - 6, 14, INK, "+", NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
            nvgTextLetterSpacing(vg, 0.4f);
            text(vg, rView.pos.x + BW / 2, rView.pos.y + BH / 2 + 10, 6.5f, INK, "DROP IMAGE HERE", NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
            nvgTextLetterSpacing(vg, 0.f);
        }
        sunk(vg, rView);

        float cx0 = x + BW + GAP;
        {
            Rect box(cx0, by, BW, BH); rPal = box;
            glass(vg, box);
            const int AC = 8, AR = (dream::WIDE + AC - 1) / AC; float gap = 1.f, pad = 3.f;
            float sw = (BW - 2 * pad - (AC - 1) * gap) / AC, sh = (BH - 2 * pad - (AR - 1) * gap) / AR;
            const dream::RGB* cs = allCols(); int n = allN();
            for (int i = 0; i < dream::WIDE; i++) {
                Rect r(box.pos.x + pad + (i % AC) * (sw + gap), box.pos.y + pad + (i / AC) * (sh + gap), sw, sh);
                if (i >= n) { rect(vg, r, nvgRGB(0x12, 0x12, 0x12), 0.f); continue; }
                bool on = std::find(act.begin(), act.end(), i) != act.end();
                dream::RGB c = cs[i]; float k = on ? 1.f : 0.22f;
                rect(vg, r, col(dream::rgb(c.r * k, c.g * k, c.b * k)), 0.f);
            }
            sunk(vg, box);
            bool hot = rPal.contains(hoverPos);

            {
                float ax = box.pos.x + box.size.x - 6.5f, ay = box.pos.y + box.size.y - 6.5f, ar = 3.6f;
                nvgBeginPath(vg); nvgCircle(vg, ax, ay, ar + 2.2f); nvgFillColor(vg, nvgRGBA(7, 7, 7, 220)); nvgFill(vg);
                nvgBeginPath(vg); nvgArc(vg, ax, ay, ar, -2.6f, 1.9f, NVG_CW);
                nvgStrokeColor(vg, nvgRGBA(0xd6, 0xd6, 0xd6, hot ? 255 : 170)); nvgStrokeWidth(vg, 1.1f); nvgStroke(vg);
                float hx = ax + ar * std::cos(1.9f), hy = ay + ar * std::sin(1.9f);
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

        float bx0 = cx0 + BW + GAP, bw = x + iw - bx0;
        float y = by + 1;
        int mk = 0;
        auto meter = [&](const char* name, float v, Rect* hit) {
            float ve = eff(v, mk), dv = cvAdd[mk]; mk++;
            text(vg, bx0, y + 3.5f, 6.5f, face(DIM), name);
            Rect track(bx0 + 48, y, bw - 48 - 26, 7);
            fsHole(vg, track.pos.x, track.pos.y, track.size.x, track.size.y, 1.4f);
            rect(vg, track, nvgRGB(0x15, 0x15, 0x15), 1.4f);
            nvgBeginPath(vg); nvgRoundedRect(vg, track.pos.x + 1.f, track.pos.y + 1.f, std::max(3.f, (track.size.x - 2.f) * clamp(v, 0.f, 1.f)), 5.f, 0.7f); nvgFillColor(vg, oled::shift(nvgRGB(0xff, 0x7a, 0x00))); nvgFill(vg);
            if (std::fabs(dv) > 0.005f) {
                float tx = track.pos.x + track.size.x * ve;
                nvgBeginPath(vg); nvgRect(vg, tx - 1.f, track.pos.y - 1.5f, 2.f, track.size.y + 3.f); nvgFillColor(vg, nvgRGB(0xff, 0xff, 0xff)); nvgFill(vg);
            }
            text(vg, track.pos.x + track.size.x + 4, y + 3.5f, 7.5f, face(DIM), string::f("%d%%", (int) std::lround(clamp(ve, 0.f, 1.f) * 100)));
            if (hit) *hit = Rect(track.pos.x, track.pos.y - 2, track.size.x, 11);
            y += 11.4f;
        };
        meter("BRIGHT", brightNow(), &rBright);
        meter("BUSY", busyNow(), &rBusy);
        meter("SYMMETRY", symSet, &rSym);
        meter("DEPTH", depthSet, &rDepth);
        meter("DIMENSION", dimSet, &rDim);

        if (job && job->done) {
            if (dreamImg >= 0) nvgDeleteImage(vg, dreamImg);
            dreamImg = nvgCreateImageRGBA(vg, job->w, job->h, 0, job->rgba.data());
            shownPx = std::make_shared<std::vector<uint8_t>>(job->rgba); shownW = job->w; shownH = job->h;
            dreamRec = job->rec;
            haveDream = true; job.reset(); working = false;
            status = "LIKE IT? DROP IT ON THE RACK (OR DREAM AGAIN)";
        }
        float vt = by + BH + M, vw = iw, vh = vw / 1.6f, vb = vt + vh;
        float keyY = vb + M, keyH = y0 + L.size.y - M - keyY;
        rDreamView = Rect(x + (iw - vw) / 2, vt, vw, vh);
        glass(vg, rDreamView);
        if (haveDream && dreamImg >= 0) image(vg, dreamImg, rDreamView, 0.f);
        else {
            std::string bp = rackBgPath();
            if (bgVg != vg) { bgImg = -1; bgFor.clear(); bgVg = vg; }
            if (bp != bgFor) {
                if (bgImg >= 0) nvgDeleteImage(vg, bgImg);
                bgImg = bp.empty() ? -1 : nvgCreateImage(vg, bp.c_str(), 0); bgFor = bp;
            }
            if (bgImg >= 0) image(vg, bgImg, rDreamView, 0.f);
        }
        sunk(vg, rDreamView);
        if (working) {
            rect(vg, rDreamView, nvgRGBA(0, 0, 0, 120), 0.f);
            text(vg, rDreamView.pos.x + vw / 2, vt + vh / 2, 10, AMBER, "DREAMING...", NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        }

        if (status.compare(0, 8, "COULDN'T") == 0) {
            rect(vg, Rect(rDreamView.pos.x, vb - 16, vw, 16), nvgRGBA(0, 0, 0, 170), 0.f);
            text(vg, x + iw / 2, vb - 8, 8.f, oled::shift(nvgRGB(0xff, 0x7a, 0x00)), status, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        }

        float kw = (iw - M) / 2;
        rDream = Rect(x, keyY, kw, keyH);
        contourKey(vg, rDream, working ? "DREAMING..." : "DREAM", working, 14.f, softDream);
        rDrop = Rect(x + kw + M, keyY, kw, keyH);
        contourKey(vg, rDrop, dropping ? "DROPPING..." : "DROP IT", dropping, 14.f, softDrop);

        {
            Rect C(cvCardX(), 11.2f * mm, cvCardW(), 110.6f * mm);
            section(vg, LABW - 1.3f * mm, PW - LABW - 1.2f * mm);
            nvgTextLetterSpacing(vg, 0.6f);
            text(vg, cvJackX(), C.pos.y + 3.2f * mm, 6.f, face(AMBER), "IN", NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
            text(vg, cvTrimX(), C.pos.y + 3.2f * mm, 6.f, face(AMBER), "TRIM", NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
            nvgTextLetterSpacing(vg, 0.3f);
            for (int i = 0; i < 13; i++) text(vg, C.pos.x + 2.4f * mm, cvRowY(i), 6.2f, face(nvgRGB(0xbb, 0xbb, 0xbb)), cvName(i));
            nvgTextLetterSpacing(vg, 0.f);
            for (int g : {2, 7}) {
                float ry = (cvRowY(g - 1) + cvRowY(g)) * 0.5f;
                nvgBeginPath(vg); nvgRect(vg, C.pos.x + 2.4f * mm, ry - 0.12f * mm, C.size.x - 4.8f * mm, 0.25f * mm); nvgFillColor(vg, face(nvgRGB(0x55, 0x55, 0x55))); nvgFill(vg);
            }
        }
        if (!haveDream) { nvgBeginPath(vg); nvgRoundedRect(vg, rDrop.pos.x, rDrop.pos.y, rDrop.size.x, rDrop.size.y, 2.4f); nvgFillColor(vg, nvgRGBA(7, 7, 7, 140)); nvgFill(vg); }
    }

    int control(Vec p) {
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

static void openDreamLab(SynTHBloKBackdrop* m) {
    if (!m || !APP->scene || !APP->scene->rack || !modelSynTHBloKDreamLab) return;
    for (app::ModuleWidget* w : APP->scene->rack->getModules()) if (w->model == modelSynTHBloKDreamLab) {
        float x = w->box.pos.x, y = w->box.pos.y, wd = w->box.size.x;
        w->removeAction();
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
    APP->scene->rack->setModulePosForce(dw, Vec(bw->box.pos.x + bw->box.size.x, bw->box.pos.y));
    history::ModuleAdd* h = new history::ModuleAdd;
    h->name = "add DREAM LAB";
    h->setModule(dw);
    APP->history->push(h);
}
