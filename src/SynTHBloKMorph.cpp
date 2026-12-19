// MORPH (Nov 12 2026, docs/morph.md; paid NoiZee ToyZ, MTX Brains set). One knob for the whole rig: 8 snapshots of every
// NoiZee knob in the rack (A-H). The MORPH knob (+ CV) blends FROM -> TO; a RECALL (slot click, GO / NEXT jack, or a
// COMPOSER / MATRIX-SONG section over SongLink) glides the rack from where it is to a slot over TIME (beats from CLOCK
// IN, a CLOKWORX lane or the BPM knob). SNAP A / SNAP B capture the rack into FROM / TO; RAND B makes TO a bounded
// variation of FROM. Locked knobs (master, tempo, key, buttons ...) and knobs you grab are left alone. After RANDROYD
// rolls / mutates, MORPH re-captures the slot it last recalled (MorphLink.hpp). Knobs only, never cables.
// EASIER PANEL (Dec 6 2026, Nick: "we may need to make an easier to use interface", mock-up approved step by step): 17 HP;
// a data OLED; SNAPSHOTS 1-8 (click = glide there, shift-click = save here, right-click = save / make START / make END /
// clear); MORPH knob = START (FROM) -> END (TO); SAVE START / SAVE END / MUTATE (was SNAP A / SNAP B / RAND B); GLIDE (was
// GO), NEXT, BACK (glide back to snapshot 1, + a BACK jack); TIME goes to 16 BARS; BPM moved to the right-click menu; an
// LED on every jack. Param / port order and names RANDROYD uses ("Morph", "Recall glide time", "Morph CV") are kept.
// Engine: src/Morph_dsp.hpp (offline test tools/morph_test.sh). The audio thread keeps time; the panel's step() (UI
// thread, the thread Rack's own knob drags use) reads and writes the other modules' knobs.
#include "plugin.hpp"
#include "UserHold.hpp"
#include "SongLink.hpp"
#include "OledUi.hpp"
#include "MorphLink.hpp"
#include "Morph_dsp.hpp"
#include "JackLed.hpp"
#include "BoldFont.hpp"
#include "Matrix8_ui.hpp"   // POLISH LOOK: PolishTheme.hpp builds on its parts
#include <atomic>
#include <mutex>
#include <set>
#include <map>

namespace {

struct Morph : Module, songlink::Member {
    enum ParamId { MORPH_PARAM, FROM_PARAM, TO_PARAM, TIME_PARAM, BPM_PARAM, SNAPA_PARAM, SNAPB_PARAM, RANDB_PARAM, GO_PARAM, NEXT_PARAM, BACK_PARAM, NUM_PARAMS };
    enum InputId { CLOCK_INPUT, RESET_INPUT, CV_INPUT, GO_INPUT, NEXT_INPUT, BACK_INPUT, NUM_INPUTS };
    enum OutputId { END_OUTPUT, NUM_OUTPUTS };
    enum { R_SNAPA = 1, R_SNAPB = 2, R_RANDB = 4 };

    // ---- audio thread ----
    dsp::SchmittTrigger clkTrig, rstTrig, goTrig, nextTrig, backTrig;
    dsp::BooleanTrigger btn[6];
    dsp::PulseGenerator endPulse;
    float since = 0.f, period = 0.125f, clockAge = 10.f;   // seconds since the last 16th, seconds per 16th
    bool clockSeen = false;
    bool runWas = false;
    std::atomic<bool> rstReq{false};
    std::atomic<bool> running{false};   // the song plays (glides move only then)
    std::atomic<double> beatNow{0.0};                       // beats since load (glides are timed on it)
    std::atomic<float> pos{0.f};                            // MORPH knob + CV, 0..1
    std::atomic<float> secPerBeat{0.5f};
    std::atomic<int> req{0}, reqRecall{-1};
    std::atomic<bool> reqNext{false}, reqBack{false}, landed{false};
    std::atomic<int> clkSrc{0};   // for the OLED: 0 = own BPM, 1 = CLOCK jack, 2 = a CLOKWORX lane

    // ---- UI thread (guarded by mx: dataToJson can come from a save) ----
    std::recursive_mutex mx;
    mph::Snap slots[mph::kSlots];
    std::set<int64_t> lockedMods;
    int lastRecall = -1;
    // CV PICKS THE SNAPSHOT (Nov 13 2026, menu / RANDROYD's filter rides): the CV jack's 0-7 V (COMPOSER's SECTION out:
    // A = 0 V .. H = 7 V) recalls that snapshot when it changes, instead of adding to the MORPH knob
    std::atomic<bool> cvSlots{false};
    int cvSlotNow = -1;   // audio thread
    mph::Driver manual, recall;
    int manFrom = -1, manTo = -1;
    bool manDirty = true, gliding = false;
    double glideStart = 0.0;
    float glideBeats = 4.f, glidePos = 1.f;
    int seenGen = 0;
    uint32_t rng = 0x5eedu;

    Morph() {
        config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, 0);
        songlink::join(this, this, "MORPH", mph::kSlots, false);
        // (Dec 6 2026, Nick: "make sure MORPH only starts when the rack starts, not run all the time: it throws the mix out
        // of sync") SONG CLOCK: with CLOCK unpatched, the COMPOSER's 16ths, tempo, RUN and RESET drive MORPH (no RUN switch)
        songFollowSetup(CLOCK_INPUT, -1, BPM_PARAM);
        configParam(MORPH_PARAM, 0.f, 1.f, 0.f, "Morph (START -> END)", "%", 0.f, 100.f);
        std::vector<std::string> sl = {"1", "2", "3", "4", "5", "6", "7", "8"};
        configSwitch(FROM_PARAM, 0.f, mph::kSlots - 1.f, 0.f, "START snapshot", sl);
        configSwitch(TO_PARAM, 0.f, mph::kSlots - 1.f, 1.f, "END snapshot", sl);
        std::vector<std::string> tn(mph::kTimeName, mph::kTimeName + mph::kTimes);
        configSwitch(TIME_PARAM, 0.f, mph::kTimes - 1.f, 3.f, "Recall glide time", tn);
        configParam(BPM_PARAM, 40.f, 240.f, 128.f, "Tempo (when nothing clocks it)", " BPM");
        configButton(SNAPA_PARAM, "SAVE START: save the rack's knobs as the START sound");
        configButton(SNAPB_PARAM, "SAVE END: save the rack's knobs as the END sound");
        configButton(RANDB_PARAM, "MUTATE: make the END sound a small random variation of START");
        configButton(GO_PARAM, "GLIDE: glide the rack to the END sound over TIME");
        configButton(NEXT_PARAM, "NEXT: glide to the next saved snapshot");
        configButton(BACK_PARAM, "BACK: glide back to snapshot 1");
        paramQuantities[FROM_PARAM]->snapEnabled = true;
        paramQuantities[TO_PARAM]->snapEnabled = true;
        paramQuantities[TIME_PARAM]->snapEnabled = true;
        configInput(CLOCK_INPUT, "Clock (16th notes)");
        configInput(RESET_INPUT, "Reset");
        configInput(CV_INPUT, "Morph CV (0-10 V, adds to the knob)");
        configInput(GO_INPUT, "GLIDE trigger (glide to the END sound)");
        configInput(NEXT_INPUT, "NEXT trigger (glide to the next saved snapshot)");
        configInput(BACK_INPUT, "BACK trigger (glide back to snapshot 1)");
        configOutput(END_OUTPUT, "END: a pulse when a glide finishes (patch into NEXT to keep moving through your snapshots)");
        seenGen = morphlink::gen().load();
    }
    ~Morph() { songlink::leave(this); }

    // SongLink: a section asking for "pattern" n recalls snapshot n
    void songSetPattern(int p) override { if (p >= 0 && p < mph::kSlots) reqRecall.store(p); }
    int songPatternNow() override { return lastRecall; }

    void process(const ProcessArgs& args) override {
        const float dt = args.sampleTime;
        songPoll(dt);
        int rollN = 1;
        bool tick = cwClock(clkTrig.process(inputs[CLOCK_INPUT].getVoltage()), rollN);
        clockAge += dt;
        since += dt;
        if (rstTrig.process(inputs[RESET_INPUT].getVoltage()) | cwReset()) { since = 0.f; rstReq.store(true); }
        if (tick) { if (since < 4.f && clockSeen) period = since; clockSeen = true; clockAge = 0.f; since = 0.f; }
        if (cwOwned()) period = cwPeriod.load();
        if (clockAge > 2.f && !cwOwned()) period = 15.f / params[BPM_PARAM].getValue();
        clkSrc.store(cwOwned() ? 2 : clockAge <= 2.f ? 1 : 0);
        float spb = std::max(0.05f, 4.f * period);
        secPerBeat.store(spb);
        // RUNNING (Dec 6 2026): glide time moves only while the song plays. Fed by a COMPOSER: its RUN; by CLOCK or a
        // CLOKWORX lane: while 16ths arrive; nothing clocking it at all (MORPH on its own): its own tempo, always.
        bool run = scOn ? scRunWas : (cwOwned() || inputs[CLOCK_INPUT].isConnected()) ? clockAge < 1.f : true;
        if (run && !runWas) since = 0.f;
        runWas = run;
        running.store(run);
        if (run) beatNow.store(beatNow.load() + dt / spb);
        bool cvs = cvSlots.load() && inputs[CV_INPUT].isConnected();
        if (cvs) {
            int sl = clamp((int) std::round(inputs[CV_INPUT].getVoltage()), 0, mph::kSlots - 1);
            if (sl != cvSlotNow) { cvSlotNow = sl; reqRecall.store(sl); }
        } else cvSlotNow = -1;
        pos.store(clamp(params[MORPH_PARAM].getValue() + (cvs ? 0.f : inputs[CV_INPUT].getVoltage() * 0.1f), 0.f, 1.f));
        if (btn[0].process(params[SNAPA_PARAM].getValue() > 0.5f)) req.fetch_or(R_SNAPA);
        if (btn[1].process(params[SNAPB_PARAM].getValue() > 0.5f)) req.fetch_or(R_SNAPB);
        if (btn[2].process(params[RANDB_PARAM].getValue() > 0.5f)) req.fetch_or(R_RANDB);
        bool go = btn[3].process(params[GO_PARAM].getValue() > 0.5f);
        if (goTrig.process(inputs[GO_INPUT].getVoltage(), 0.1f, 1.f)) go = true;
        if (go) reqRecall.store((int) std::round(params[TO_PARAM].getValue()));
        if (nextTrig.process(inputs[NEXT_INPUT].getVoltage(), 0.1f, 1.f) | btn[4].process(params[NEXT_PARAM].getValue() > 0.5f)) reqNext.store(true);
        if (backTrig.process(inputs[BACK_INPUT].getVoltage(), 0.1f, 1.f) | btn[5].process(params[BACK_PARAM].getValue() > 0.5f)) reqBack.store(true);
        if (landed.exchange(false)) endPulse.trigger(1e-3f);
        outputs[END_OUTPUT].setVoltage(endPulse.process(dt) ? 10.f : 0.f);
    }

    // ---- the rack's knobs (UI thread) ----
    static bool eligible(Module* mod) {
        if (!mod || !mod->model || !mod->model->plugin) return false;
        const std::string& s = mod->model->plugin->slug;
        if (mod->model->slug == "Morph") return false;
        return s.rfind("NoiZeeToyZ", 0) == 0 || s.rfind("SynTHBloK", 0) == 0;
    }
    std::map<int64_t, Module*> cache;   // filled per frame
    Module* mod(int64_t mid) {
        auto it = cache.find(mid);
        if (it != cache.end()) return it->second;
        Module* m = APP->engine->getModule(mid);
        if (m && (!eligible(m) || m == this)) m = NULL;
        cache[mid] = m;
        return m;
    }
    ParamQuantity* pq(int64_t mid, int par) {
        Module* m = mod(mid);
        if (!m || par < 0 || par >= (int) m->paramQuantities.size()) return NULL;
        return m->paramQuantities[par];
    }
    static mph::PInfo info(ParamQuantity* q) {
        // TOYBOX turns Randomize off on every knob (its Randomize = a new pattern), which made MORPH lock all of them
        // (Nov 13 2026: found by RANDROYD's filter rides). Its continuous knobs count; its buttons / switches stay locked.
        bool rnd = q->randomizeEnabled || (!q->snapEnabled && q->module && q->module->model && q->module->model->slug == "ToyBox");
        return mph::classify(q->name, q->unit, q->getMinValue(), q->getMaxValue(), q->snapEnabled, rnd);
    }
    float readKnob(int64_t mid, int par, bool& ok) {
        ParamQuantity* q = lockedMods.count(mid) ? NULL : pq(mid, par);
        ok = q != NULL;
        return ok ? q->getValue() : 0.f;
    }
    // a module the user touched since the last NEW TRACK is left alone (UserHold.hpp)
    void writeKnob(int64_t mid, int par, float v) { if (userhold::held(mid)) return; if (ParamQuantity* q = pq(mid, par)) q->setValue(v); }

    void capture(int slot) {
        mph::Snap& s = slots[slot];
        s.e.clear();
        for (int64_t mid : APP->engine->getModuleIds()) {
            if (lockedMods.count(mid)) continue;
            Module* m = mod(mid);
            if (!m) continue;
            for (int p = 0; p < (int) m->paramQuantities.size(); p++) {
                ParamQuantity* q = m->paramQuantities[p];
                if (!q || info(q).lock) continue;
                s.e.push_back({mid, p, q->getValue()});
            }
        }
        s.used = true;
        manDirty = true;
    }
    // after RANDROYD rolls: the slot takes the rack's knobs as they are now
    void recapture(int slot) {
        if (slot < 0 || !slots[slot].used) return;
        gliding = false;
        for (mph::Entry& e : slots[slot].e) { bool ok; float v = readKnob(e.mod, e.par, ok); if (ok) e.v = v; }
        manDirty = true;
    }
    void makeRandB(int from, int to) {
        if (!slots[from].used) capture(from);
        mph::Snap& s = slots[to];
        s.e = slots[from].e;
        for (mph::Entry& e : s.e) if (ParamQuantity* q = pq(e.mod, e.par)) e.v = mph::randB(info(q), e.v, rng);
        s.used = true;
        manDirty = true;
    }
    mph::Track track(int64_t mid, int par, float a, float b) {
        mph::Track t; t.mod = mid; t.par = par; t.from = a; t.to = b;
        if (ParamQuantity* q = pq(mid, par)) t.info = info(q); else t.info.lock = true;
        return t;
    }
    void startRecall(int n) {
        recall.clear();
        for (const mph::Entry& e : slots[n].e) { bool ok; float cur = readKnob(e.mod, e.par, ok); if (ok) recall.t.push_back(track(e.mod, e.par, cur, e.v)); }
        lastRecall = n;
        glideStart = beatNow.load();
        glideBeats = mph::kTimeBeats[clamp((int) std::round(params[TIME_PARAM].getValue()), 0, mph::kTimes - 1)];
        gliding = true;
        glidePos = 0.f;
    }
    void rebuildManual(int from, int to) {
        manual.clear();
        manFrom = from; manTo = to; manDirty = false;
        if (!slots[from].used || !slots[to].used) return;
        for (const mph::Entry& e : slots[from].e) {
            float b;
            if (slots[to].find(e.mod, e.par, b)) manual.t.push_back(track(e.mod, e.par, e.v, b));
        }
        manual.lastPos = pos.load();   // nothing moves until the knob / CV does
    }
    void pushUndo(json_t* oldJ, const char* name) {
        history::ModuleChange* h = new history::ModuleChange;
        h->name = name;
        h->moduleId = id;
        h->oldModuleJ = oldJ;
        h->newModuleJ = toJson();
        APP->history->push(h);
    }

    // called every frame from the panel
    void uiStep() {
        std::lock_guard<std::recursive_mutex> lock(mx);
        cache.clear();
        auto rd = [this](int64_t m, int p, bool& ok) { return readKnob(m, p, ok); };
        auto wr = [this](int64_t m, int p, float v) { writeKnob(m, p, v); };
        int from = clamp((int) std::round(params[FROM_PARAM].getValue()), 0, mph::kSlots - 1);
        int to = clamp((int) std::round(params[TO_PARAM].getValue()), 0, mph::kSlots - 1);
        int g = morphlink::gen().load();
        if (g != seenGen) { seenGen = g; recapture(lastRecall >= 0 ? lastRecall : from); }
        int r = req.exchange(0);
        if (r & R_SNAPA) { json_t* o = toJson(); capture(from); pushUndo(o, "MORPH snap A"); }
        if (r & R_SNAPB) { json_t* o = toJson(); capture(to); pushUndo(o, "MORPH snap B"); }
        if (r & R_RANDB) { json_t* o = toJson(); makeRandB(from, to); pushUndo(o, "MORPH rand B"); }
        int rc = reqRecall.exchange(-1);
        if (reqNext.exchange(false))
            for (int i = 1; i <= mph::kSlots; i++) { int n = ((lastRecall < 0 ? -1 : lastRecall) + i + mph::kSlots) % mph::kSlots; if (slots[n].used) { rc = n; break; } }
        if (reqBack.exchange(false))   // BACK: snapshot 1, or the first saved one if 1 is empty
            for (int n = 0; n < mph::kSlots; n++) if (slots[n].used) { rc = n; break; }
        if (rc >= 0 && slots[rc].used) startRecall(rc);
        if (rstReq.exchange(false) && gliding) glideStart = beatNow.load();   // RESET / song from the top: the glide restarts on the beat
        if (gliding) {
            float t = glideBeats > 0.f ? (float) ((beatNow.load() - glideStart) / glideBeats) : 1.f;
            glidePos = clamp(t, 0.f, 1.f);
            recall.apply(glidePos, glidePos >= 1.f, rd, wr);
            if (glidePos >= 1.f) { gliding = false; landed.store(true); manDirty = true; }
            return;
        }
        if (manDirty || from != manFrom || to != manTo) rebuildManual(from, to);
        manual.apply(pos.load(), false, rd, wr);
    }

    int held() { return manual.touchedCount() + recall.touchedCount(); }
    // the panel's actions on one snapshot (UI thread)
    void saveHere(int n) { std::lock_guard<std::recursive_mutex> lock(mx); json_t* o = toJson(); capture(n); pushUndo(o, "MORPH save snapshot"); }
    void clearHere(int n) {
        std::lock_guard<std::recursive_mutex> lock(mx);
        json_t* o = toJson();
        slots[n] = mph::Snap(); manDirty = true;
        if (lastRecall == n) lastRecall = -1;
        pushUndo(o, "MORPH clear snapshot");
    }

    json_t* dataToJson() override {
        std::lock_guard<std::recursive_mutex> lock(mx);
        json_t* r = json_object();
        json_t* a = json_array();
        for (int i = 0; i < mph::kSlots; i++) {
            json_t* s = json_array();
            if (slots[i].used)
                for (const mph::Entry& e : slots[i].e) {
                    json_t* t = json_array();
                    json_array_append_new(t, json_integer(e.mod));
                    json_array_append_new(t, json_integer(e.par));
                    json_array_append_new(t, json_real(e.v));
                    json_array_append_new(s, t);
                }
            json_array_append_new(a, slots[i].used ? s : (json_decref(s), json_null()));
        }
        json_object_set_new(r, "slots", a);
        json_t* l = json_array();
        for (int64_t m : lockedMods) json_array_append_new(l, json_integer(m));
        json_object_set_new(r, "locked", l);
        json_object_set_new(r, "last", json_integer(lastRecall));
        json_object_set_new(r, "cvSlots", json_boolean(cvSlots.load()));
        return r;
    }
    void dataFromJson(json_t* r) override {
        std::lock_guard<std::recursive_mutex> lock(mx);
        if (json_t* a = json_object_get(r, "slots"))
            for (int i = 0; i < mph::kSlots; i++) {
                json_t* s = json_array_get(a, i);
                slots[i].e.clear();
                slots[i].used = s && json_is_array(s);
                if (!slots[i].used) continue;
                size_t k; json_t* t;
                json_array_foreach(s, k, t)
                    slots[i].e.push_back({(int64_t) json_integer_value(json_array_get(t, 0)), (int) json_integer_value(json_array_get(t, 1)),
                                          (float) json_number_value(json_array_get(t, 2))});
            }
        lockedMods.clear();
        if (json_t* l = json_object_get(r, "locked")) { size_t k; json_t* v; json_array_foreach(l, k, v) lockedMods.insert(json_integer_value(v)); }
        if (json_t* v = json_object_get(r, "last")) lastRecall = clamp((int) json_integer_value(v), -1, mph::kSlots - 1);
        cvSlots.store(json_is_true(json_object_get(r, "cvSlots")));
        cvSlotNow = -1;
        gliding = false;
        manDirty = true;
    }
};

inline void mText(NVGcontext* vg, float x, float y, float size, NVGcolor c, int align, const std::string& t) {
    std::shared_ptr<window::Font> font = APP->window->uiFont;
    if (!font) return;
    nvgFontFaceId(vg, font->handle);
    nvgFontSize(vg, size);
    nvgTextLetterSpacing(vg, 0.f);
    nvgTextAlign(vg, align);
    nvgFillColor(vg, c);
    nvgText(vg, x, y, t.c_str(), NULL);
}

// POLISH LOOK (Dec 17 2026, Nick's approved mock-up Morph_polish_v1, mocks/POLISH_STANDARD.md): MTX-DRUM's look, see
// PolishTheme.hpp: one orange (#ff7a00) for lit / on things, the value arcs and the strip fills; everything else neutral
// grey; no outlines or frames. Its local `oled` namespace hides ::oled for the code after it in this file only.
#include "PolishTheme.hpp"

// (POLISH LOOK: the snapshots' yellow -> red row colours are gone: START / END orange, saved a lighter grey, empty soft grey)
static std::string slotNum(int i) { return string::f("%d", i + 1); }

static const float PW = 86.36f;   // 17 HP (Dec 6 2026 easier panel; was 14 HP)
static const float GX = (45.2f + PW - 6.f) * 0.5f;   // the GLIDE column's centre, mm
static const float KY = 69.f;                        // both knobs' row, mm

// THE DATA OLED (Dec 6 2026, Nick: "lets put more module data in the OLED"): what it's doing + a progress bar, then
// TIME / TEMPO / KNOBS / MODULES and SAVED / CLOCK / HELD / LOCKED. No letters (Nick: "A > B" was confusing).
struct MorphDisplay : TransparentWidget {
    Morph* m = NULL;
    void drawLayer(const DrawArgs& args, int layer) override {
        NztKeepDark nztKeepDark;   // (Dec 17 2026, Nick: no white screens or keys) dark-face look on a light face too
        if (layer != 1) return;
        NVGcontext* vg = args.vg;
        float W = box.size.x, H = box.size.y, px = mm2px(2.8f);
        oled::box(args, W, H);
        std::string st, pct;
        float bar = 0.f;
        int from = 0, to = 1;
        std::string v[8];
        if (!m) {   // module browser preview
            st = "GLIDING TO SNAPSHOT 3"; pct = "62%"; bar = 0.62f; to = 2;
            const char* p[8] = {"4 BARS", "124 BPM", "48", "9", "3 OF 8", "EXT", "0", "1"};
            for (int i = 0; i < 8; i++) v[i] = p[i];
        } else {
            std::lock_guard<std::recursive_mutex> lock(m->mx);
            from = clamp((int) std::round(m->params[Morph::FROM_PARAM].getValue()), 0, mph::kSlots - 1);
            to = clamp((int) std::round(m->params[Morph::TO_PARAM].getValue()), 0, mph::kSlots - 1);
            int saved = 0;
            for (int i = 0; i < mph::kSlots; i++) saved += m->slots[i].used ? 1 : 0;
            if (m->gliding) { st = "GLIDING TO SNAPSHOT " + slotNum(m->lastRecall); bar = m->glidePos; }
            else if (!saved) st = "PRESS SAVE START";
            else { st = "MORPH"; bar = m->pos.load(); }
            if (saved) pct = string::f("%d%%", (int) std::round(bar * 100.f));
            std::set<int64_t> mods;
            size_t knobs = 0;
            if (m->slots[from].used) { knobs = m->slots[from].e.size(); for (const mph::Entry& e : m->slots[from].e) mods.insert(e.mod); }
            static const char* const kClk[3] = {"INT", "EXT", "CLOKWORX"};
            v[0] = mph::kTimeName[clamp((int) std::round(m->params[Morph::TIME_PARAM].getValue()), 0, mph::kTimes - 1)];
            v[1] = string::f("%d BPM", (int) std::round(60.f / std::max(0.05f, m->secPerBeat.load())));
            v[2] = m->slots[from].used ? string::f("%d", (int) knobs) : "-";
            v[3] = m->slots[from].used ? string::f("%d", (int) mods.size()) : "-";
            v[4] = string::f("%d OF 8", saved);
            v[5] = kClk[clamp(m->clkSrc.load(), 0, 2)];
            v[6] = string::f("%d", m->held());
            v[7] = string::f("%d", (int) m->lockedMods.size());
        }
        mText(vg, px, mm2px(4.1f), 8.f, oled::amber(), NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE, st);
        mText(vg, W - px, mm2px(4.1f), 8.f, oled::amber(), NVG_ALIGN_RIGHT | NVG_ALIGN_BASELINE, pct);
        float bx = px, bw = W - 2.f * px, by = mm2px(5.7f), bh = mm2px(1.3f);
        // POLISH LOOK: a grey track (was an outline) and an orange fill (was the START -> END colour gradient)
        nvgBeginPath(vg); nvgRect(vg, bx, by, bw, bh); nvgFillColor(vg, oled::offFill()); nvgFill(vg);
        if (bar > 0.f) {
            nvgBeginPath(vg); nvgRect(vg, bx, by, bw * clamp(bar, 0.f, 1.f), bh);
            nvgFillColor(vg, oled::acc()); nvgFill(vg);
        }
        (void) from; (void) to;
        nvgBeginPath(vg); oled::divider(args, px, mm2px(8.8f), W - px, mm2px(8.8f)); oled::dividerStroke(args);
        static const char* const kName[8] = {"TIME", "TEMPO", "KNOBS", "MODULES", "SAVED", "CLOCK", "HELD", "LOCKED"};
        for (int i = 0; i < 8; i++) {
            float x = px + (i % 4) * (W - 2.f * px) / 4.f, y = mm2px(11.1f + (i / 4) * 4.7f);
            mText(vg, x, y, 5.5f, oled::dim(), NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE, kName[i]);
            mText(vg, x, y + mm2px(2.6f), 7.f, oled::amber(), NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE, v[i]);
        }
    }
};

// SNAPSHOTS 1-8 (Dec 6 2026): a light over each (bright = where the rack is now, dim = saved, off = empty), the cell
// filled when saved (POLISH LOOK: START and END filled orange, saved a lighter grey, empty soft grey, no edges; the light
// over the last-recalled one orange with its glow, saved grey, empty faint). Click = glide there, shift-click = save
// the rack here, right-click = a menu (glide / save / make START / make END / clear).
struct SnapRow : OpaqueWidget {
    Morph* m = NULL;
    float gap() { return mm2px(1.9f); }
    float cellW() { return (box.size.x - 7.f * gap()) / mph::kSlots; }
    int at(float x) { int i = (int) (x / (cellW() + gap())); return (i >= 0 && i < mph::kSlots && x - i * (cellW() + gap()) <= cellW()) ? i : -1; }
    void drawLayer(const DrawArgs& args, int layer) override {
        NztKeepDark nztKeepDark;   // (Dec 17 2026, Nick: no white screens or keys) dark-face look on a light face too
        if (layer != 1) return;
        NVGcontext* vg = args.vg;
        float cw = cellW(), ly = mm2px(1.f), cy = mm2px(2.4f), ch = box.size.y - cy;
        bool used[mph::kSlots];
        int from = 0, to = 2, last = 0;
        if (m) {
            std::lock_guard<std::recursive_mutex> lock(m->mx);
            for (int i = 0; i < mph::kSlots; i++) used[i] = m->slots[i].used;
            from = clamp((int) std::round(m->params[Morph::FROM_PARAM].getValue()), 0, mph::kSlots - 1);
            to = clamp((int) std::round(m->params[Morph::TO_PARAM].getValue()), 0, mph::kSlots - 1);
            last = m->lastRecall;
        } else for (int i = 0; i < mph::kSlots; i++) used[i] = i < 3;
        for (int i = 0; i < mph::kSlots; i++) {
            float x = i * (cw + gap()), lx = x + cw * 0.5f, lr = mm2px(0.45f);
            bool now = i == last;
            if (now) {   // the light: a soft glow round the bright one
                nvgBeginPath(vg); nvgRect(vg, lx - lr * 4.f, ly - lr * 4.f, lr * 8.f, lr * 8.f);
                nvgFillPaint(vg, nvgRadialGradient(vg, lx, ly, lr * 0.5f, lr * 3.5f, oled::acc(110), oled::acc(0))); nvgFill(vg);
            }
            nvgBeginPath(vg); nvgCircle(vg, lx, ly, lr);
            nvgFillColor(vg, now ? oled::acc() : oled::grey(0x8c, used[i] ? 110 : 30)); nvgFill(vg);
            bool sel = i == from || i == to;
            {   // BANK COLOURS (Dec 18 2026, Nick: "only buttons on morph"): each snapshot key softly lit in its bank colour
                // (an empty one fainter), START / END bright with a glow
                NztAccentOff bankOff;
                NVGcolor col = nztBankCol(i);
                if (sel) { nvgSave(vg); nvgTranslate(vg, x, cy); nztPadGlow(vg, Vec(cw, ch), col); nvgRestore(vg); }
                nvgBeginPath(vg); nvgRoundedRect(vg, x, cy, cw, ch, 1.5f);
                nvgFillColorRaw(vg, sel ? nvgLerpRGBA(col, nvgRGB(0xff, 0xff, 0xff), 0.18f) : nvgLerpRGBA(oled::offFill(), col, used[i] ? 0.28f : 0.12f)); nvgFill(vg);
                mText(vg, x + cw * 0.5f, cy + ch * 0.5f, 8.f, sel ? (i < 5 ? nvgRGB(0x10, 0x10, 0x10) : nvgRGB(0xff, 0xf4, 0xe8)) : used[i] ? nztBankInk(i) : nvgTransRGBA(nztBankInk(i), 120), NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, slotNum(i));
            }
        }
    }
    void onButton(const ButtonEvent& e) override {
        if (!m || e.action != GLFW_PRESS) { OpaqueWidget::onButton(e); return; }
        int i = e.pos.y >= mm2px(2.4f) ? at(e.pos.x) : -1;
        if (i < 0) { OpaqueWidget::onButton(e); return; }
        if (e.button == GLFW_MOUSE_BUTTON_LEFT) {
            if ((e.mods & RACK_MOD_MASK) == GLFW_MOD_SHIFT) m->saveHere(i);
            else m->reqRecall.store(i);
            e.consume(this);
        } else if (e.button == GLFW_MOUSE_BUTTON_RIGHT) {
            Morph* mm = m;
            bool used; { std::lock_guard<std::recursive_mutex> lock(mm->mx); used = mm->slots[i].used; }
            ui::Menu* menu = createMenu();
            menu->addChild(createMenuLabel("SNAPSHOT " + slotNum(i) + (used ? "" : " (empty)")));
            if (used) menu->addChild(createMenuItem("Glide here", "click", [=]() { mm->reqRecall.store(i); }));
            menu->addChild(createMenuItem("Save the rack here", "shift-click", [=]() { mm->saveHere(i); }));
            menu->addChild(createMenuItem("Make this START (MORPH knob left)", CHECKMARK((int) std::round(mm->params[Morph::FROM_PARAM].getValue()) == i),
                                          [=]() { mm->paramQuantities[Morph::FROM_PARAM]->setValue((float) i); }));
            menu->addChild(createMenuItem("Make this END (MORPH knob right)", CHECKMARK((int) std::round(mm->params[Morph::TO_PARAM].getValue()) == i),
                                          [=]() { mm->paramQuantities[Morph::TO_PARAM]->setValue((float) i); }));
            if (used) menu->addChild(createMenuItem("Clear", "", [=]() { mm->clearHere(i); }));
            e.consume(this);
        }
    }
};

// GLIDE TIME's own small OLED (Dec 6 2026, top right of the GLIDE section)
struct TimeDisplay : TransparentWidget {
    Morph* m = NULL;
    void drawLayer(const DrawArgs& args, int layer) override {
        NztKeepDark nztKeepDark;   // (Dec 17 2026, Nick: no white screens or keys) dark-face look on a light face too
        if (layer != 1) return;
        oled::box(args, box.size.x, box.size.y);
        int t = m ? clamp((int) std::round(m->params[Morph::TIME_PARAM].getValue()), 0, mph::kTimes - 1) : 5;
        mText(args.vg, box.size.x * 0.5f, box.size.y * 0.5f, 7.f, oled::amber(), NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, mph::kTimeName[t]);
    }
};

// THE NOIZEE DRESS (Nov 17 2026, Nick: "needs to stand out a bit more, staying in theme" / "isn't really in theme"): the lit
// knob ring the MTX modules wear (MTX-ECHO's EchoRing): a dim track, an orange arc up to the knob's value.
struct MorphRing : TransparentWidget {
    Module* module = NULL;
    int param = 0;
    float width = 1.8f;
    bool fire = false;   // (POLISH LOOK: unused; the big knob's ring is the plain orange value arc too)
    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer != 1) return;
        NVGcontext* vg = args.vg;
        float v = module ? module->paramQuantities[param]->getScaledValue() : 0.55f;
        float cx = box.size.x * 0.5f, cy = box.size.y * 0.5f, rr = box.size.x * 0.5f - width * 0.8f;
        float a0 = M_PI * 0.75f, a1 = M_PI * 2.25f;
        nvgBeginPath(vg); nvgArc(vg, cx, cy, rr, a0, a1, NVG_CW);
        nvgStrokeColor(vg, oled::grey(0xb4, 40)); nvgStrokeWidth(vg, width); nvgStroke(vg);   // POLISH LOOK: neutral track
        if (v > 0.001f) {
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
// the jack signal LED with a neutral dark lens (POLISH LOOK: was brown)
struct MorphJackLed : JackLed {
    static MorphJackLed* make(Vec posMm, Module* m, int id, bool out) {
        MorphJackLed* l = new MorphJackLed;
        l->box.size = mm2px(Vec(0.9f, 0.9f));
        l->box.pos = mm2px(posMm).minus(l->box.size.div(2.f));
        l->module = m; l->id = id; l->out = out;
        return l;
    }
    void draw(const DrawArgs& args) override {
        float R = box.size.x * 0.5f;
        nvgBeginPath(args.vg);
        nvgCircle(args.vg, R, R, R);
        nvgFillColor(args.vg, nvgRGB(0x22, 0x22, 0x22));
        nvgFill(args.vg);
    }
};
// a section plate, as on MTX-ECHO: a darker inset (POLISH LOOK: its warm edge dropped)
static void morphPlate(NVGcontext* vg, float x, float y, float w, float h) {
    nvgBeginPath(vg); nvgRoundedRect(vg, x, y, w, h, mm2px(1.f));
    nvgFillColor(vg, nvgRGB(0x0e, 0x0e, 0x0e)); nvgFill(vg);
}


// BPM in the right-click menu (Dec 6 2026: no BPM knob on the easier panel)
struct BpmSlider : ui::Slider {
    explicit BpmSlider(Quantity* q) { quantity = q; box.size.x = 220.f; }
};

struct MorphWidget : ModuleWidget {
    // a row of three OLED buttons, x0..x0+w mm, at y mm
    void cells(float x0, float w, float y, const int* par, const char* const* lab, const int* jack) {
        float g = 1.f, bw = (w - 2.f * g) / 3.f;
        for (int i = 0; i < 3; i++) {
            oled::Cell* c = createParam<oled::Cell>(mm2px(Vec(x0 + i * (bw + g), y)), module, par[i]);
            c->box.size = mm2px(Vec(bw, oled::kCellH));
            c->module = module; c->label = lab[i]; c->fontSize = 5.5f; c->jack = jack[i];
            addParam(c);
        }
    }
    MorphWidget(Morph* module) {
        setModule(module);
        addLightSwap(this, "");   // LIGHT PANEL (Dec 5 2026)
        box.size = Vec(mm2px(PW), RACK_GRID_HEIGHT);
        addStdScrews(this);
        addNztFooter(this);
        addChild(PTTitle::create("MORPH", "SNAPSHOT MORPH"));   // POLISH LOOK: the one-line header title
        // the END output's plate (before the jacks). POLISH LOOK (Nick's approved mock): solid orange edge, and pulled in 0.5 mm
        // on the right and bottom (was to PW - 2.5 / 122, on the card's edge) so it sits fully inside the card
        ptLiftPlate(this, PW - 23.2f, 98.4f, PW - 3.f, 121.5f, 13);
        MorphDisplay* d = createWidget<MorphDisplay>(mm2px(Vec(6.f, 10.5f)));
        d->box.size = mm2px(Vec(PW - 12.f, 20.f)); d->m = module;
        addChild(d);
        SnapRow* sr = createWidget<SnapRow>(mm2px(Vec(6.f, 37.4f)));
        sr->box.size = mm2px(Vec(PW - 12.f, 8.2f)); sr->m = module;
        addChild(sr);
        {   // MORPH: the big knob in its wide fire ring
            MorphRing* r = new MorphRing;
            r->width = 3.2f; r->fire = true; r->module = module; r->param = Morph::MORPH_PARAM;
            float s = 2.f * (mm2px(11.f) + r->width * 0.8f);
            r->box.size = Vec(s, s); r->box.pos = mm2px(Vec(24.f, KY)).minus(r->box.size.div(2.f));
            addChild(r);
        }
        addParam(createParamCentered<NztGK_H>(mm2px(Vec(24.f, KY)), module, Morph::MORPH_PARAM));
        // GLIDE: a small knob dressed like QUAD's (orange ring + ticks, drawn in draw()) and its time OLED
        addParam(createParamCentered<NztGK_M>(mm2px(Vec(GX, KY - 1.5f)), module, Morph::TIME_PARAM));
        TimeDisplay* td = createWidget<TimeDisplay>(mm2px(Vec(PW - 16.6f, 53.3f)));
        td->box.size = mm2px(Vec(10.6f, 4.7f)); td->m = module;
        addChild(td);
        static const int P1[3] = {Morph::SNAPA_PARAM, Morph::SNAPB_PARAM, Morph::RANDB_PARAM}, J1[3] = {-1, -1, -1};
        static const char* const L1[3] = {"SAVE START", "SAVE END", "MUTATE"};
        cells(6.f, 34.f, 86.2f, P1, L1, J1);
        static const int P2[3] = {Morph::GO_PARAM, Morph::NEXT_PARAM, Morph::BACK_PARAM}, J2[3] = {Morph::GO_INPUT, Morph::NEXT_INPUT, Morph::BACK_INPUT};
        static const char* const L2[3] = {"GLIDE", "NEXT", "BACK"};
        cells(45.2f, PW - 6.f - 45.2f, 86.2f, P2, L2, J2);
        // jacks: six inputs in one row, END on its plate; a micro LED over each
        static const int IN[6] = {Morph::CLOCK_INPUT, Morph::RESET_INPUT, Morph::CV_INPUT, Morph::GO_INPUT, Morph::NEXT_INPUT, Morph::BACK_INPUT};
        for (int i = 0; i < 6; i++) {
            float x = 7.8f + i * 9.85f;
            addInput(createInputCentered<SmallJack>(mm2px(Vec(x, 108.6f)), module, IN[i]));
            addChild(MorphJackLed::make(Vec(x, 103.9f), module, IN[i], false));
        }
        addOutput(createOutputCentered<SmallJack>(mm2px(Vec(PW - 12.85f, 108.4f)), module, Morph::END_OUTPUT));
        addChild(MorphJackLed::make(Vec(PW - 12.85f, 103.7f), module, Morph::END_OUTPUT, true));
        if (module) addChild(songlink::RowBadge::create(box.size, module));
    }
    void step() override {
        if (Morph* m = dynamic_cast<Morph*>(module)) m->uiStep();
        ModuleWidget::step();
    }
    void appendContextMenu(Menu* menu) override {
        addLightMenu(menu, module);   // LIGHT PANEL (Dec 5 2026)
        Morph* m = dynamic_cast<Morph*>(module);
        if (!m) return;
        menu->addChild(new MenuSeparator);
        menu->addChild(createMenuLabel("MORPH"));
        menu->addChild(createMenuLabel("Tempo when nothing is patched to CLOCK:"));
        menu->addChild(new BpmSlider(m->paramQuantities[Morph::BPM_PARAM]));
        menu->addChild(createMenuItem("CV picks the snapshot (0-7 V = 1-8, e.g. COMPOSER SECTION)", CHECKMARK(m->cvSlots.load()),
                                      [=]() { m->cvSlots.store(!m->cvSlots.load()); }));
        menu->addChild(createMenuItem("Re-capture the last recalled snapshot now", "", [=]() {
            std::lock_guard<std::recursive_mutex> lock(m->mx);
            m->cache.clear();
            m->recapture(m->lastRecall >= 0 ? m->lastRecall : (int) std::round(m->params[Morph::FROM_PARAM].getValue()));
        }));
        menu->addChild(createSubmenuItem("Clear a snapshot", "", [=](Menu* sub) {
            for (int i = 0; i < mph::kSlots; i++)
                sub->addChild(createMenuItem("Snapshot " + slotNum(i), m->slots[i].used ? "" : "empty", [=]() { m->clearHere(i); }));
        }));
        menu->addChild(createSubmenuItem("Leave a module alone (LOCK)", "", [=](Menu* sub) {
            for (int64_t mid : APP->engine->getModuleIds()) {
                Module* o = APP->engine->getModule(mid);
                if (!Morph::eligible(o) || o == m) continue;
                std::string nm = o->model->name;
                sub->addChild(createCheckMenuItem(nm, "", [=]() { return m->lockedMods.count(mid) > 0; }, [=]() {
                    std::lock_guard<std::recursive_mutex> lock(m->mx);
                    if (m->lockedMods.count(mid)) m->lockedMods.erase(mid); else m->lockedMods.insert(mid);
                    m->manDirty = true;
                }));
            }
        }));
    }
    static void head(NVGcontext* vg, float x, float y, float w, const char* t) {   // a section header + its rule (POLISH LOOK: grey, was orange)
        nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE);
        drawSectionHeader(vg, mm2px(x), mm2px(y), t, 7.5f);
        nvgBeginPath(vg); nvgRect(vg, mm2px(x), mm2px(y + 1.0f), mm2px(w), mm2px(0.35f));
        nvgFillColor(vg, nvgRGB(0x55, 0x55, 0x55)); nvgFill(vg);
    }
    void draw(const DrawArgs& args) override {
        NztLightScope nztScope(this);   // LIGHT PANEL: this face's grey / white parts follow the light face
        NVGcontext* vg = args.vg;
        float w = box.size.x, h = box.size.y;
        nvgBeginPath(vg); nvgRect(vg, 0, 0, w, h); nvgFillColorRaw(vg, nztFace(nvgRGB(0x11, 0x11, 0x11), nvgRGB(0x2b, 0x2b, 0x2b))); nvgFill(vg);   // DARK FACE #2b2b2b (Dec 12 2026)
        nvgFillPaint(vg, nvgLinearGradient(vg, 0, 0, 0, h, nvgRGBA(255, 255, 255, 9), nvgRGBA(0, 0, 0, 41))); nvgFill(vg);
        nvgBeginPath(vg); nvgRect(vg, 0, mm2px(7.f) - 0.45f, w, 0.9f); nvgFillColor(vg, nvgRGBA(255, 122, 0, 190)); nvgFill(vg);
        float ci = mm2px(2.5f);
        nvgBeginPath(vg); nvgRoundedRect(vg, ci, mm2px(9.f), w - 2.f * ci, mm2px(113.f), mm2px(1.2f));
        nvgFillColor(vg, nvgRGB(0x16, 0x16, 0x16)); nvgFill(vg);   // POLISH LOOK: the card's frame dropped
        const NVGcolor lab = nvgRGB(0xb0, 0xb0, 0xb0), dim = nvgRGB(0x80, 0x80, 0x80);
        // (POLISH LOOK: the title is PTTitle, a child)
        std::shared_ptr<window::Font> font = APP->window->uiFont;
        if (font) nvgFontFaceId(vg, font->handle);
        head(vg, 6.f, 35.f, PW - 12.f, "SNAPSHOTS");
        head(vg, 6.f, 51.f, 34.f, "MORPH");
        head(vg, 45.2f, 51.f, PW - 6.f - 45.2f, "GLIDE");
        Morph* mm = dynamic_cast<Morph*>(module);
        int from = mm ? (int) std::round(mm->params[Morph::FROM_PARAM].getValue()) : 0, to = mm ? (int) std::round(mm->params[Morph::TO_PARAM].getValue()) : 2;
        {   // MORPH: the 8 snapshot dots round the ring (POLISH LOOK: grey, START / END orange; the warm glow dropped),
            // START / END in the label grey (were their snapshots' colours)
            float kx = mm2px(24.f), ky = mm2px(KY);
            for (int i = 0; i < 8; i++) {
                float a = M_PI * 0.75f + (M_PI * 1.5f) * i / 7.f;
                nvgBeginPath(vg); nvgCircle(vg, kx + mm2px(13.3f) * std::cos(a), ky + mm2px(13.3f) * std::sin(a), mm2px(0.5f));
                nvgFillColor(vg, i == from || i == to ? nvgRGB(0xff, 0x7a, 0x00) : nvgRGB(0x8c, 0x8c, 0x8c)); nvgFill(vg);
            }
            mText(vg, kx - mm2px(12.2f), mm2px(81.f), 6.5f, lab, NVG_ALIGN_CENTER | NVG_ALIGN_BASELINE, "START");
            mText(vg, kx + mm2px(12.2f), mm2px(81.f), 6.5f, lab, NVG_ALIGN_CENTER | NVG_ALIGN_BASELINE, "END");
        }
        {   // GLIDE TIME: one tick per time step (8: INSTANT .. 16 BARS). POLISH LOOK (Nick's approved mock): the fixed orange
            // ring is a value ring now (grey track, orange up to the TIME step); ticks neutral grey (ends longer grey, middles dark)
            float gx = mm2px(GX), gy = mm2px(KY - 1.5f), rr = mm2px(5.55f);
            float vt = mm ? clamp(mm->params[Morph::TIME_PARAM].getValue() / (mph::kTimes - 1.f), 0.f, 1.f) : 5.f / 7.f;
            const float a0 = M_PI * 0.75f, a1 = M_PI * 2.25f;
            nvgLineCap(vg, NVG_ROUND);
            nvgBeginPath(vg); nvgArc(vg, gx, gy, rr, a0, a1, NVG_CW);
            nvgStrokeColor(vg, nvgRGBA(0xb4, 0xb4, 0xb4, 40)); nvgStrokeWidth(vg, mm2px(0.85f)); nvgStroke(vg);
            if (vt > 0.001f) {
                nvgBeginPath(vg); nvgArc(vg, gx, gy, rr, a0, a0 + (a1 - a0) * vt, NVG_CW);
                nvgStrokeColor(vg, nvgRGB(0xff, 0x7a, 0x00)); nvgStrokeWidth(vg, mm2px(0.85f)); nvgStroke(vg);
            }
            for (int i = 0; i < mph::kTimes; i++) {
                float a = M_PI * 0.75f + (M_PI * 1.5f) * i / (mph::kTimes - 1.f);
                bool end = i == 0 || i == mph::kTimes - 1;
                nvgBeginPath(vg);
                nvgMoveTo(vg, gx + mm2px(6.6f) * std::cos(a), gy + mm2px(6.6f) * std::sin(a));
                nvgLineTo(vg, gx + mm2px(8.0f) * std::cos(a), gy + mm2px(8.0f) * std::sin(a));
                nvgStrokeColor(vg, end ? nvgRGB(0x8c, 0x8c, 0x8c) : nvgRGB(0x4a, 0x4a, 0x4a)); nvgStrokeWidth(vg, mm2px(0.4f)); nvgStroke(vg);
            }
            nvgLineCap(vg, NVG_BUTT);
            mText(vg, gx - mm2px(8.6f), mm2px(81.f), 6.f, lab, NVG_ALIGN_CENTER | NVG_ALIGN_BASELINE, "INSTANT");
            mText(vg, gx + mm2px(8.6f), mm2px(81.f), 6.f, lab, NVG_ALIGN_CENTER | NVG_ALIGN_BASELINE, "16 BARS");
        }
        // the jack area: IN plate (the END plate is the PTOutPlate child). POLISH LOOK (Nick's approved mock): pulled in to sit
        // fully inside the card (was x 2.4 .. , y 98.4 .. 122: 0.1 mm outside the card on the left)
        morphPlate(vg, mm2px(2.9f), mm2px(98.4f), mm2px(2.4f + (PW - 26.6f) - 2.9f), mm2px(121.5f - 98.4f));
        mText(vg, mm2px(2.4f + (PW - 26.6f) * 0.5f), mm2px(101.6f), 5.5f, dim, NVG_ALIGN_CENTER | NVG_ALIGN_BASELINE, "IN");
        mText(vg, mm2px(PW - 12.85f), mm2px(101.4f), 5.5f, nvgRGB(0xff, 0xff, 0xff), NVG_ALIGN_CENTER | NVG_ALIGN_BASELINE, "OUT");
        static const char* const JN[6] = {"CLOCK", "RESET", "MORPH CV", "GLIDE", "NEXT", "BACK"};
        for (int i = 0; i < 6; i++) mText(vg, mm2px(7.8f + i * 9.85f), mm2px(115.8f), 5.f, lab, NVG_ALIGN_CENTER | NVG_ALIGN_BASELINE, JN[i]);
        {   // END: a pulse symbol + its name (Nick: a name alone didn't say what it does)
            float ox = mm2px(PW - 12.85f);
            nvgBeginPath(vg);
            nvgMoveTo(vg, ox - mm2px(4.2f), mm2px(115.f)); nvgLineTo(vg, ox - mm2px(1.6f), mm2px(115.f)); nvgLineTo(vg, ox - mm2px(1.6f), mm2px(113.2f));
            nvgLineTo(vg, ox + mm2px(1.6f), mm2px(113.2f)); nvgLineTo(vg, ox + mm2px(1.6f), mm2px(115.f)); nvgLineTo(vg, ox + mm2px(4.2f), mm2px(115.f));
            nvgStrokeColor(vg, nvgRGB(0xd6, 0xd6, 0xd6)); nvgStrokeWidth(vg, mm2px(0.3f)); nvgStroke(vg);   // POLISH LOOK: light grey (was orange)
            mText(vg, ox, mm2px(118.4f), 6.5f, nvgRGB(0xff, 0xff, 0xff), NVG_ALIGN_CENTER | NVG_ALIGN_BASELINE, "END");   // POLISH LOOK: white
        }
        ModuleWidget::draw(args);
    }
};

}  // namespace

Model* modelSynTHBloKMorph = createModel<WithLight<Morph>, MorphWidget>("Morph");
