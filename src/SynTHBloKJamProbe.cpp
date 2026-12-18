// ============================================================================
// SynTHBloK-J  JAM PROBE
//  MIDI monitor + test transmitter for learning a controller's note/CC map
//  (built for the Maschine JAM). Shows every incoming message, keeps per-control
//  statistics, can send test notes/CCs back (to find which values light which
//  pads) and can sweep through all 128 numbers automatically.
//  Right-click: copy map summary to clipboard / save it to a text file.
//  Right-click LEARN: builds a controller profile for any 8x8 grid (GridLearn.hpp, docs/CONTROLLER_PROFILES.md);
//  the JAM modules then list it in their Controller menu.
// ============================================================================
#include "plugin.hpp"
#include "GridPort.hpp"
#include "GridLearn.hpp"
#include "BoldFont.hpp"   // POLISH LOOK: the bold header title
#include <deque>
#include <map>
#include <mutex>
#include <cstdio>
#include <algorithm>

// LEARN prompts are longer than the log is wide: wrap them (continuation lines start with two spaces)
static void pushWrapped(std::deque<std::string>& log, const std::string& text, size_t width = 26) {
    std::string line, word;
    bool first = true;
    auto flush = [&]() { if (!line.empty()) { log.push_back(first ? line : "  " + line); first = false; line.clear(); } };
    for (size_t i = 0; i <= text.size(); i++) {
        char c = i < text.size() ? text[i] : ' ';
        if (c != ' ') { word += c; continue; }
        if (word.empty()) continue;
        size_t limit = first ? width : width - 2;
        if (!line.empty() && line.size() + 1 + word.size() > limit) flush();
        while (word.size() > (first ? width : width - 2)) { size_t cut = first ? width : width - 2; line = word.substr(0, cut); word = word.substr(cut); flush(); }
        line += (line.empty() ? "" : " ") + word;
        word.clear();
    }
    flush();
}

struct ProbeStat { int count = 0; int last = 0; int mn = 127; int mx = 0; int ch = 0; };

struct ProbeInput : midi::Input {
    std::mutex* mtx = NULL;
    std::deque<std::string>* log = NULL;
    std::map<int, ProbeStat>* stats = NULL;
    int* total = NULL;
    std::string* last = NULL;
    const int* decode = NULL;   // decode as a grid controller profile (GridController.hpp), -1 = off
    gridctl::Learner* learn = NULL;   // LEARN: builds a controller profile from what comes in

    void onMessage(const midi::Message& m) override {
        if (!mtx || m.bytes.empty()) return;
        uint8_t st = m.bytes[0];
        char buf[96];
        int type = st & 0xf0, ch = (st & 0x0f) + 1;
        int a = m.bytes.size() > 1 ? m.bytes[1] : 0;
        int b = m.bytes.size() > 2 ? m.bytes[2] : 0;
        int key = 0, val = 0;
        if (type == 0x90 && b == 0) type = 0x80;
        switch (type) {
            case 0x90: snprintf(buf, sizeof buf, "RX N+ ch%-2d #%-3d v%d", ch, a, b); key = (0x90 << 8) | a; val = b; break;
            case 0x80: snprintf(buf, sizeof buf, "RX N- ch%-2d #%-3d", ch, a); key = (0x90 << 8) | a; val = 0; break;
            case 0xB0: snprintf(buf, sizeof buf, "RX CC ch%-2d #%-3d v%d", ch, a, b); key = (0xB0 << 8) | a; val = b; break;
            case 0xA0: snprintf(buf, sizeof buf, "RX PA ch%-2d #%-3d v%d", ch, a, b); key = (0xA0 << 8) | a; val = b; break;
            case 0xD0: snprintf(buf, sizeof buf, "RX CP ch%-2d v%d", ch, a); key = (0xD0 << 8); val = a; break;
            case 0xE0: snprintf(buf, sizeof buf, "RX PB ch%-2d %d", ch, a | (b << 7)); key = (0xE0 << 8); val = b; break;
            case 0xC0: snprintf(buf, sizeof buf, "RX PC ch%-2d #%d", ch, a); key = (0xC0 << 8) | a; val = a; break;
            default:   snprintf(buf, sizeof buf, "RX %02X len%d %02X %02X", st, (int)m.bytes.size(), a, b); key = (0xF0 << 8) | (st & 0x0f); val = a; break;
        }
        std::string line = buf;
        // e.g. the lights a module sends to an APC / Launchpad profile, read back over a MIDI loopback
        if (decode && *decode >= 0) {
            std::string d = gridctl::describe(*decode, m.bytes.data(), (int)m.bytes.size());
            if (!d.empty()) line += "  " + d;
        }
        std::lock_guard<std::mutex> lk(*mtx);
        ProbeStat& s = (*stats)[key];
        s.count++; s.last = val; s.mn = std::min(s.mn, val); s.mx = std::max(s.mx, val); s.ch = ch;
        (*total)++;
        if (last) *last = std::string(buf + 3);
        log->push_back(line);
        if (learn && learn->active()) {
            learn->feed(m.bytes.data(), (int)m.bytes.size());
            for (const std::string& l : learn->out) pushWrapped(*log, l);
            learn->out.clear();
        }
        while (log->size() > 64) log->pop_front();
    }
};

struct SynTHBloKJamProbe : Module {
    enum ParamIds { NUM_PARAM, VAL_PARAM, TYPE_PARAM, SWEEP_PARAM, SEND_PARAM, OFF_PARAM, CLEAR_PARAM, SAVE_PARAM, COPY_PARAM, AUTO_PARAM, SPEED_PARAM, CCTOO_PARAM, LOOP_PARAM, CH_PARAM, LIT_PARAM, NUM_PARAMS };
    enum InputIds { NUM_INPUTS };
    enum OutputIds { NUM_OUTPUTS };
    enum LightIds { NUM_LIGHTS };

    ProbeInput midiIn;
    midi::Output midiOut;
    std::mutex mtx;
    std::deque<std::string> log;
    std::map<int, ProbeStat> stats;
    int total = 0;
    std::string lastMsg;
    int decodeKind = -1;   // "Decode as controller" (menu)
    gridctl::Learner learner;   // LEARN (menu); guarded by mtx

    dsp::SchmittTrigger sendTrig, offTrig, clearTrig, saveTrig, copyTrig, litTrig;
    struct LitInfo { int ch = 1, val = 0; };
    std::map<int, LitInfo> lit;
    int lastTxKey = -1, lastTxCh = 1, lastTxVal = 0;
    float sweepTimer = 0.f, noteOffTimer = -1.f;
    int pendingOffNum = -1;
    bool doSave = false, copyReq = false;
    bool autoWas = false;
    int autoIdx = 0, autoPhase = 2, autoPrev = -1;   // phase 0 notes, 1 CC, 2 idle/done
    float autoClock = 0.f;
    int lastSavedTotal = -1;
    float autoTimer = 0.f;

    SynTHBloKJamProbe() {
        config(NUM_PARAMS, 0, 0, 0);
        configParam(NUM_PARAM, 0.f, 127.f, 36.f, "Note / CC number");
        configParam(VAL_PARAM, 0.f, 127.f, 127.f, "Velocity / value");
        configSwitch(TYPE_PARAM, 0.f, 1.f, 0.f, "Message type", {"Note", "CC"});
        configSwitch(SWEEP_PARAM, 0.f, 1.f, 0.f, "Sweep all 128 numbers", {"Off", "On"});
        configButton(SEND_PARAM, "Send test message");
        configButton(OFF_PARAM, "All notes off");
        configButton(CLEAR_PARAM, "Clear log and statistics");
        configButton(SAVE_PARAM, "Save map summary to text file");
        configButton(COPY_PARAM, "Copy map summary to clipboard");
        configSwitch(AUTO_PARAM, 0.f, 1.f, 0.f, "Auto probe (sweeps notes, then CCs)", {"Off", "On"});
        configParam(SPEED_PARAM, 0.04f, 0.4f, 0.12f, "Auto probe step time", " s");
        configSwitch(CCTOO_PARAM, 0.f, 1.f, 1.f, "Auto probe also sweeps CCs", {"Notes only", "Notes + CCs"});
        configParam(CH_PARAM, 1.f, 16.f, 1.f, "MIDI channel for test / auto messages");
        paramQuantities[CH_PARAM]->snapEnabled = true;
        configButton(LIT_PARAM, "Mark: the last sent number made something light up");
        configSwitch(LOOP_PARAM, 0.f, 1.f, 0.f, "Auto probe loops", {"Once", "Loop"});
        paramQuantities[NUM_PARAM]->snapEnabled = true;
        paramQuantities[VAL_PARAM]->snapEnabled = true;
        midiIn.mtx = &mtx; midiIn.log = &log; midiIn.stats = &stats; midiIn.total = &total; midiIn.last = &lastMsg; midiIn.decode = &decodeKind;
        midiIn.learn = &learner;
        gridctl::ensureUserProfilesLoaded();
    }

    // LEARN (UI thread): menu actions; the prompts go to the log
    void learnDo(int what) {   // 0 start, 1 skip, 2 cancel
        std::lock_guard<std::mutex> lk(mtx);
        if (what == 0) learner.start(); else if (what == 1) learner.skip(); else learner.cancel();
        for (const std::string& l : learner.out) pushWrapped(log, l);
        learner.out.clear();
        while (log.size() > 64) log.pop_front();
    }
    // FINISH: write <Rack user folder>/NoiZeeToyZ/controllers/<device>.json and load it, so every JAM module can pick it
    void learnFinish() {
        std::string dev;
        if (midiIn.getDeviceId() >= 0) dev = midiIn.getDeviceName(midiIn.getDeviceId());
        std::string text, id, label;
        bool ok;
        {
            std::lock_guard<std::mutex> lk(mtx);
            ok = learner.finish(dev, &text, &id, &label);
            for (const std::string& l : learner.out) pushWrapped(log, l);
            learner.out.clear();
        }
        if (!ok) return;
        std::string dir = gridctl::userFolder();
        system::createDirectories(dir);
        std::string path = system::join(dir, id + ".json");
        for (int n = 2; system::exists(path) && n < 100; n++) path = system::join(dir, id + "-" + std::to_string(n) + ".json");
        bool wrote = false;
        if (FILE* f = fopen(path.c_str(), "wb")) { wrote = fwrite(text.data(), 1, text.size(), f) == text.size(); fclose(f); }
        if (!wrote) { addLog("LEARN: could not write " + path); return; }
        gridctl::loadUserProfiles();
        addLog("LEARN: saved " + system::getFilename(path));
        addLog("LEARN: pick \"" + label + " (your file)\" in a JAM module's Controller menu");
        for (const std::string& r : gridctl::loadReport()) addLog("LEARN: " + r);
    }

    void addLog(const std::string& s) {
        std::lock_guard<std::mutex> lk(mtx);
        if (s.compare(0, 5, "LEARN") == 0) pushWrapped(log, s); else log.push_back(s);
        while (log.size() > 64) log.pop_front();
    }

    void tx(int status, int a, int b) {
        int ch = (int)params[CH_PARAM].getValue() - 1;
        if (ch < 0) ch = 0; if (ch > 15) ch = 15;
        status = (status & 0xf0) | ch;
        if (((status & 0xf0) == 0x90 && b > 0) || ((status & 0xf0) == 0xB0 && b > 0)) {
            lastTxKey = ((status & 0xf0) << 8) | a; lastTxCh = ch + 1; lastTxVal = b;
        }
        midi::Message m;
        m.bytes = {(uint8_t)status, (uint8_t)a, (uint8_t)b};
        midiOut.sendMessage(m);
    }

    void sendTest(bool on) {
        int num = (int)params[NUM_PARAM].getValue();
        int val = (int)params[VAL_PARAM].getValue();
        char buf[64];
        if (params[TYPE_PARAM].getValue() < 0.5f) {
            tx(on ? 0x90 : 0x80, num, on ? val : 0);
            snprintf(buf, sizeof buf, "TX N%c  #%-3d v%d", on ? '+' : '-', num, on ? val : 0);
        } else {
            tx(0xB0, num, val);
            snprintf(buf, sizeof buf, "TX CC  #%-3d v%d", num, val);
        }
        addLog(buf);
    }

    std::string summary() {
        std::lock_guard<std::mutex> lk(mtx);
        std::string out = "JAM PROBE map summary  (messages: " + std::to_string(total) + ")\n";
        char buf[128];
        if (!lit.empty()) {
            out += "\nLIT (something lit up when this was sent):\n";
            for (auto& kv : lit) {
                int type = kv.first >> 8, num = kv.first & 0xff;
                snprintf(buf, sizeof buf, "%-5s #%-3d ch%-2d vel/val=%d\n", type == 0x90 ? "NOTE" : "CC", num, kv.second.ch, kv.second.val);
                out += buf;
            }
            out += "\nRECEIVED:\n";
        }
        for (auto& kv : stats) {
            int type = kv.first >> 8, num = kv.first & 0xff;
            const char* t = type == 0x90 ? "NOTE" : type == 0xB0 ? "CC" : type == 0xA0 ? "POLYAT" : type == 0xD0 ? "CHANAT" : type == 0xE0 ? "PITCHBEND" : type == 0xC0 ? "PROGCHG" : "OTHER";
            snprintf(buf, sizeof buf, "%-9s #%-3d ch%-2d count=%-4d last=%-3d min=%-3d max=%d\n", t, num, kv.second.ch, kv.second.count, kv.second.last, kv.second.mn, kv.second.mx);
            out += buf;
        }
        return out;
    }

    void saveFile(bool quiet) {
        std::string s = summary();
        // only into Rack's user folder: a plugin's own folder is replaced on updates and may be read-only
        const std::string path = asset::user("SynTHBloK_JamProbe.txt");
        bool ok = false;
        FILE* f = fopen(path.c_str(), "wb");
        if (f) { ok = fwrite(s.data(), 1, s.size(), f) == s.size(); fclose(f); }
        if (!quiet) addLog(ok ? "SAVED map file" : "SAVE FAILED");
        lastSavedTotal = total + (int)lit.size() * 100003;
    }

    void autoRelease() {
        if (autoPrev >= 0) {
            if (autoPhase == 0) tx(0x80, autoPrev, 0); else tx(0xB0, autoPrev, 0);
            autoPrev = -1;
        }
    }

    void autoStep() {
        int val = (int)params[VAL_PARAM].getValue();
        char buf[64];
        autoRelease();
        if (autoPhase == 0 && autoIdx >= 128) {
            if (params[CCTOO_PARAM].getValue() > 0.5f) { autoPhase = 1; autoIdx = 0; }
            else autoIdx = 999;
        }
        if (autoPhase == 1 && autoIdx >= 128) autoIdx = 999;
        if (autoIdx >= 999) {
            if (params[LOOP_PARAM].getValue() > 0.5f) { autoPhase = 0; autoIdx = 0; }
            else { autoPhase = 2; params[AUTO_PARAM].setValue(0.f); addLog("AUTO PROBE DONE"); return; }
        }
        if (autoPhase == 0) {
            tx(0x90, autoIdx, val);
            snprintf(buf, sizeof buf, "TX N+  #%-3d v%d", autoIdx, val);
        } else {
            tx(0xB0, autoIdx, val);
            snprintf(buf, sizeof buf, "TX CC  #%-3d v%d", autoIdx, val);
        }
        addLog(buf);
        autoPrev = autoIdx;
        params[NUM_PARAM].setValue((float)autoIdx);
        autoIdx++;
    }

    void clearAll() {
        std::lock_guard<std::mutex> lk(mtx);
        log.clear(); stats.clear(); total = 0; lastMsg.clear();
    }

    void process(const ProcessArgs& args) override {
        if (sendTrig.process(params[SEND_PARAM].getValue())) {
            sendTest(true);
            noteOffTimer = 0.25f;
            pendingOffNum = (int)params[NUM_PARAM].getValue();
        }
        if (noteOffTimer >= 0.f) {
            noteOffTimer -= args.sampleTime;
            if (noteOffTimer < 0.f && params[TYPE_PARAM].getValue() < 0.5f && pendingOffNum >= 0) {
                tx(0x80, pendingOffNum, 0);
                pendingOffNum = -1;
            }
        }
        if (offTrig.process(params[OFF_PARAM].getValue())) {
            for (int n = 0; n < 128; n++) tx(0x80, n, 0);
            addLog("TX ALL NOTES OFF");
        }
        if (clearTrig.process(params[CLEAR_PARAM].getValue())) { clearAll(); std::lock_guard<std::mutex> lk(mtx); lit.clear(); }
        if (litTrig.process(params[LIT_PARAM].getValue()) && lastTxKey >= 0) {
            char lb[64];
            { std::lock_guard<std::mutex> lk(mtx); LitInfo li; li.ch = lastTxCh; li.val = lastTxVal; lit[lastTxKey] = li; }
            snprintf(lb, sizeof lb, "LIT %s #%d ch%d", (lastTxKey >> 8) == 0x90 ? "N" : "CC", lastTxKey & 0xff, lastTxCh);
            addLog(lb);
        }
        if (saveTrig.process(params[SAVE_PARAM].getValue())) doSave = true;
        if (copyTrig.process(params[COPY_PARAM].getValue())) copyReq = true;
        if (doSave) { doSave = false; saveFile(false); }
        autoTimer += args.sampleTime;
        if (autoTimer >= 3.f) { autoTimer = 0.f; if (total + (int)lit.size() * 100003 != lastSavedTotal && (total > 0 || !lit.empty())) saveFile(true); }

        bool autoOn = params[AUTO_PARAM].getValue() > 0.5f;
        if (autoOn && !autoWas) { autoIdx = 0; autoPhase = 0; autoClock = 1e9f; addLog("AUTO PROBE START"); }
        if (!autoOn && autoWas) { autoRelease(); if (autoPhase != 2) { autoPhase = 2; addLog("AUTO PROBE STOP"); } }
        autoWas = autoOn;
        if (autoOn) {
            autoClock += args.sampleTime;
            if (autoClock >= params[SPEED_PARAM].getValue()) { autoClock = 0.f; autoStep(); }
        }

        if (params[SWEEP_PARAM].getValue() > 0.5f && !autoOn) {
            sweepTimer += args.sampleTime;
            if (sweepTimer >= 0.15f) {
                sweepTimer = 0.f;
                int num = (int)params[NUM_PARAM].getValue();
                if (params[TYPE_PARAM].getValue() < 0.5f && pendingOffNum >= 0) tx(0x80, pendingOffNum, 0);
                sendTest(true);
                pendingOffNum = num;
                params[NUM_PARAM].setValue((float)((num + 1) % 128));
            }
        }
    }

    json_t* dataToJson() override {
        json_t* r = json_object();
        json_object_set_new(r, "in", midiIn.toJson());
        json_object_set_new(r, "out", midiOut.toJson());
        json_object_set_new(r, "decode", json_integer(decodeKind < gridctl::NUM_BUILTIN ? decodeKind : -1));
        if (gridctl::validKind(decodeKind)) json_object_set_new(r, "decodeId", json_string(gridctl::kindId(decodeKind)));
        return r;
    }
    void dataFromJson(json_t* r) override {
        if (json_t* j = json_object_get(r, "in")) midiIn.fromJson(j);
        if (json_t* j = json_object_get(r, "out")) midiOut.fromJson(j);
        if (json_t* j = json_object_get(r, "decode")) decodeKind = clamp((int)json_integer_value(j), -1, gridctl::NUM_BUILTIN - 1);
        if (json_t* j = json_object_get(r, "decodeId")) {   // a user profile is saved by id (its slot number can change)
            int k = gridctl::kindFromId(json_string_value(j));
            if (k >= 0) decodeKind = k;
        }
    }
};

// ---- POLISH LOOK (Dec 16 2026, Nick's approved mock-up mocks/JamProbe_polish_v1, rules mocks/POLISH_STANDARD.md): one accent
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

// POLISH LOOK: the screens below draw their colours as given (nvgFillColorRaw: the light face keeps them, as the
// dark wells stay dark there): near-black, no frame; names mid grey, values light grey, sent (TX) lines white.
struct ProbeLogDisplay : TransparentWidget {
    SynTHBloKJamProbe* module = NULL;
    void draw(const DrawArgs& args) override {
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, 0, 0, box.size.x, box.size.y, 3.f);
        nvgFillColorRaw(args.vg, nvgRGB(0x0f, 0x0f, 0x10));   // POLISH LOOK: the well's colour, no outline (one screen)
        nvgFill(args.vg);
        std::shared_ptr<window::Font> font = APP->window->uiFont;
        if (!font) return;
        std::vector<std::string> lines;
        int total = 0, keys = 0;
        if (module) {
            std::lock_guard<std::mutex> lk(module->mtx);
            total = module->total; keys = (int)module->stats.size();
            int n = (int)module->log.size(), maxL = std::max(1, (int)((box.size.y - 18.f) / 10.5f));
            for (int i = std::max(0, n - maxL); i < n; i++) lines.push_back(module->log[i]);
        } else {
            lines = {"RX N+ ch1  #36  v127", "RX N-  ch1  #36", "RX CC ch1  #20  v64", "TX N+  #12  v127"};
        }
        nvgFontFaceId(args.vg, font->handle);
        nvgFontSize(args.vg, 8.5f);
        nvgTextAlign(args.vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
        char hdr[64];
        snprintf(hdr, sizeof hdr, "msgs %d   controls %d", total, keys);
        nvgFillColorRaw(args.vg, nvgRGB(0x9a, 0x9a, 0x9a));   // POLISH LOOK: names grey (was orange)
        nvgText(args.vg, 4.f, 3.f, hdr, NULL);
        float y = 15.f;
        for (auto& s : lines) {
            bool isTx = s.compare(0, 2, "TX") == 0;
            bool isLearn = s.compare(0, 5, "LEARN") == 0 || s.compare(0, 2, "  ") == 0;   // LEARN prompts (wrapped)
            nvgFillColorRaw(args.vg, isLearn ? nvgRGB(0xf0, 0xf0, 0xf0) : isTx ? nvgRGB(0xff, 0xff, 0xff) : nvgRGB(0xd6, 0xd6, 0xd6));   // POLISH LOOK: RX light grey, TX white (were gold / red)
            nvgText(args.vg, 4.f, y, s.c_str(), NULL);
            y += 10.5f;
        }
    }
};

template <bool LATCH>
struct TinyBtn : app::ParamWidget {
    TinyBtn() { box.size = mm2px(Vec(4.4f, 4.4f)); }
    void draw(const DrawArgs& args) override {
        ParamQuantity* pq = getParamQuantity();
        bool on = pq && pq->getValue() > 0.5f;
        float cx = box.size.x * 0.5f, cy = box.size.y * 0.5f;
        nvgBeginPath(args.vg);   // POLISH LOOK: soft filled grey, orange-filled when on, no ring
        nvgCircle(args.vg, cx, cy, mm2px(1.9f));
        nvgFillColorRaw(args.vg, on ? nvgRGB(0xff, 0x7a, 0x00) : nvgRGB(0x2a, 0x2a, 0x2d));
        nvgFill(args.vg);
    }
    void onButton(const ButtonEvent& e) override {
        if (e.button == GLFW_MOUSE_BUTTON_LEFT && e.action == GLFW_PRESS) {
            if (module && getParamQuantity() && e.button == GLFW_MOUSE_BUTTON_LEFT) APP->scene->rack->setTouchedParam(this);   // MIDI-MAP learn (Dec 3 2026)
            if (ParamQuantity* pq = getParamQuantity()) {
                if (LATCH) pq->setValue(pq->getValue() > 0.5f ? 0.f : 1.f);
                else pq->setValue(1.f);
            }
            e.consume(this);
            return;
        }
        ParamWidget::onButton(e);
    }
    void onDragStart(const DragStartEvent& e) override {}
    void onDragEnd(const DragEndEvent& e) override {
        if (!LATCH && e.button == GLFW_MOUSE_BUTTON_LEFT)
            if (ParamQuantity* pq = getParamQuantity()) pq->setValue(0.f);
    }
};

struct ProbePortDisplay : TransparentWidget {
    midi::Port* port = NULL;
    void draw(const DrawArgs& args) override {
        std::shared_ptr<window::Font> font = APP->window->uiFont;
        if (!font) return;
        std::string drv = "Driver", dev = "(no device)";
        if (port) {
            if (midi::Driver* d = port->getDriver()) drv = d->getName();
            if (port->getDeviceId() >= 0) dev = port->getDeviceName(port->getDeviceId());
        }
        nvgScissor(args.vg, 0, 0, box.size.x, box.size.y);
        nvgFontFaceId(args.vg, font->handle);
        nvgFontSize(args.vg, 8.5f);
        nvgTextAlign(args.vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
        nvgFillColorRaw(args.vg, nvgRGB(0x9a, 0x9a, 0x9a));   // POLISH LOOK: name grey (was orange)
        nvgText(args.vg, 5.f, box.size.y * 0.28f, drv.c_str(), NULL);
        nvgFillColorRaw(args.vg, nvgRGB(0xd6, 0xd6, 0xd6));   // POLISH LOOK: value light grey (was yellow)
        nvgText(args.vg, 5.f, box.size.y * 0.74f, dev.c_str(), NULL);
        nvgResetScissor(args.vg);
    }
    void onButton(const ButtonEvent& e) override {
        if (e.button == GLFW_MOUSE_BUTTON_LEFT && e.action == GLFW_PRESS && port) {
            ui::Menu* menu = createMenu();
            menu->addChild(createMenuLabel("MIDI port"));
            appendMidiMenu(menu, port);
            e.consume(this);
        }
    }
};

struct ProbeLastDisplay : TransparentWidget {
    SynTHBloKJamProbe* module = NULL;
    void draw(const DrawArgs& args) override {
        std::shared_ptr<window::Font> font = APP->window->uiFont;
        if (!font) return;
        std::string t = "N+ ch1  #36  v127";
        if (module) {
            std::lock_guard<std::mutex> lk(module->mtx);
            t = module->lastMsg.empty() ? "waiting for MIDI..." : module->lastMsg;
        }
        nvgScissor(args.vg, 0, 0, box.size.x, box.size.y);
        nvgFontFaceId(args.vg, font->handle);
        nvgFontSize(args.vg, 12.5f);
        nvgTextAlign(args.vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
        nvgFillColorRaw(args.vg, nvgRGB(0xd6, 0xd6, 0xd6));   // POLISH LOOK: light grey (was yellow)
        nvgText(args.vg, 5.f, box.size.y * 0.5f, t.c_str(), NULL);
        nvgResetScissor(args.vg);
    }
};

struct ProbeAutoDisplay : TransparentWidget {
    SynTHBloKJamProbe* module = NULL;
    void draw(const DrawArgs& args) override {
        std::shared_ptr<window::Font> font = APP->window->uiFont;
        bool on = module && module->params[SynTHBloKJamProbe::AUTO_PARAM].getValue() > 0.5f;
        int ph = module ? module->autoPhase : 0, idx = module ? module->autoIdx : 0;
        float frac = 0.f;
        char t[64];
        if (!on) snprintf(t, sizeof t, "AUTO  OFF");
        else {
            snprintf(t, sizeof t, "%s  %03d / 128", ph == 1 ? "CC  " : "NOTE", std::min(idx, 128));
            frac = (float)std::min(idx, 128) / 128.f;
        }
        nvgBeginPath(args.vg);
        nvgRect(args.vg, 4.f, box.size.y - 5.f, (box.size.x - 8.f) * frac, 2.f);
        nvgFillColorRaw(args.vg, nvgRGB(0xff, 0x7a, 0x00));
        nvgFill(args.vg);
        if (!font) return;
        nvgFontFaceId(args.vg, font->handle);
        nvgFontSize(args.vg, 8.5f);
        nvgTextAlign(args.vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
        nvgFillColorRaw(args.vg, on ? nvgRGB(0xff, 0x7a, 0x00) : nvgRGB(0x90, 0x90, 0x90));
        nvgText(args.vg, 5.f, box.size.y * 0.5f - 2.f, t, NULL);
    }
};

struct SynTHBloKJamProbeWidget : ModuleWidget {
    SynTHBloKJamProbeWidget(SynTHBloKJamProbe* module) {
        setModule(module);
        setPanel(APP->window->loadSvg(asset::plugin(pluginInstance, "res/SynTHBloKJamProbe.svg")));
        using namespace rack::componentlibrary;

        // Panel polish (Nov 29 2026): VCV screw spots + NoiZee ToYz lettering on the bottom rail
        addStdScrews(this);
        addNztFooter(this);
        addLightSwap(this, "res/SynTHBloKJamProbe.svg");   // LIGHT PANEL (Dec 5 2026): the menu's light face
        addChild(PLTitle::create("JAM PROBE", "MIDI MONITOR"));   // POLISH LOOK: the one-line header title (was in the panel SVG)

        ProbePortDisplay* di = createWidget<ProbePortDisplay>(mm2px(Vec(4.f, 14.f)));
        di->box.size = mm2px(Vec(43.52f, 8.f)); di->port = module ? &module->midiIn : NULL;
        addChild(di);
        ProbePortDisplay* dout = createWidget<ProbePortDisplay>(mm2px(Vec(4.f, 29.f)));
        dout->box.size = mm2px(Vec(43.52f, 8.f)); dout->port = module ? &module->midiOut : NULL;
        addChild(dout);

        ProbeAutoDisplay* ad = createWidget<ProbeAutoDisplay>(mm2px(Vec(4.f, 44.2f)));
        ad->box.size = mm2px(Vec(43.52f, 8.f));
        ad->module = module;
        addChild(ad);

        ProbeLogDisplay* ld = createWidget<ProbeLogDisplay>(mm2px(Vec(53.f, 14.f)));
        ld->box.size = mm2px(Vec(39.5f, 107.4f));   // polish Nov 29 2026: inside the shorter frame
        ld->module = module;
        addChild(ld);

        ProbeLastDisplay* ls = createWidget<ProbeLastDisplay>(mm2px(Vec(4.f, 108.f)));
        ls->box.size = mm2px(Vec(43.52f, 12.f));
        ls->module = module;
        addChild(ls);

        const float KX[4] = {9.5f, 20.5f, 31.5f, 42.5f};
        const float BX[5] = {6.5f, 16.f, 25.5f, 35.f, 44.5f};
        addParam(createParamCentered<TinyBtn<true>>(mm2px(Vec(KX[0], 60.5f)), module, SynTHBloKJamProbe::AUTO_PARAM));
        addParam(createParamCentered<PLK_T>(mm2px(Vec(KX[1], 60.5f)), module, SynTHBloKJamProbe::SPEED_PARAM));
        addParam(createParamCentered<TinyBtn<true>>(mm2px(Vec(KX[2], 60.5f)), module, SynTHBloKJamProbe::CCTOO_PARAM));
        addParam(createParamCentered<TinyBtn<false>>(mm2px(Vec(KX[3], 60.5f)), module, SynTHBloKJamProbe::LIT_PARAM));
        addParam(createParamCentered<PLK_T>(mm2px(Vec(KX[0], 80.f)), module, SynTHBloKJamProbe::NUM_PARAM));
        addParam(createParamCentered<PLK_T>(mm2px(Vec(KX[1], 80.f)), module, SynTHBloKJamProbe::VAL_PARAM));
        addParam(createParamCentered<PLK_T>(mm2px(Vec(KX[2], 80.f)), module, SynTHBloKJamProbe::CH_PARAM));
        addParam(createParamCentered<TinyBtn<true>>(mm2px(Vec(KX[3], 80.f)), module, SynTHBloKJamProbe::TYPE_PARAM));
        addParam(createParamCentered<TinyBtn<false>>(mm2px(Vec(BX[0], 93.5f)), module, SynTHBloKJamProbe::SEND_PARAM));
        addParam(createParamCentered<TinyBtn<false>>(mm2px(Vec(BX[1], 93.5f)), module, SynTHBloKJamProbe::OFF_PARAM));
        addParam(createParamCentered<TinyBtn<false>>(mm2px(Vec(BX[2], 93.5f)), module, SynTHBloKJamProbe::CLEAR_PARAM));
        addParam(createParamCentered<TinyBtn<false>>(mm2px(Vec(BX[3], 93.5f)), module, SynTHBloKJamProbe::SAVE_PARAM));
        addParam(createParamCentered<TinyBtn<false>>(mm2px(Vec(BX[4], 93.5f)), module, SynTHBloKJamProbe::COPY_PARAM));
    }

    void step() override {
        ModuleWidget::step();
        SynTHBloKJamProbe* m = dynamic_cast<SynTHBloKJamProbe*>(module);
        if (m && m->copyReq) { m->copyReq = false; glfwSetClipboardString(APP->window->win, m->summary().c_str()); }
    }

    void appendContextMenu(Menu* menu) override {
        addLightMenu(menu, module);   // LIGHT PANEL (Dec 5 2026)
        SynTHBloKJamProbe* m = dynamic_cast<SynTHBloKJamProbe*>(module);
        if (!m) return;
        menu->addChild(new MenuSeparator);
        menu->addChild(createMenuItem("Copy map summary to clipboard", "", [=]() {
            glfwSetClipboardString(APP->window->win, m->summary().c_str());
        }));
        menu->addChild(createMenuItem("Save map summary to Rack user folder", "", [=]() { m->doSave = true; }));
        // Testing a controller profile without the controller: point a module's MIDI IN / OUT at Rack's loopback,
        // send the device's numbers from here (TX) and read the module's lights decoded in the log
        menu->addChild(createSubmenuItem("Decode as controller", m->decodeKind < 0 ? "Off" : gridctl::kindLabel(m->decodeKind), [=](Menu* sub) {
            sub->addChild(createCheckMenuItem("Off", "", [=]() { return m->decodeKind < 0; }, [=]() { m->decodeKind = -1; }));
            for (int k = 0; k < gridctl::NUM_BUILTIN; k++)
                sub->addChild(createCheckMenuItem(gridctl::kindLabel(k), "", [=]() { return m->decodeKind == k; }, [=]() { m->decodeKind = k; }));
            for (int k : gridctl::userKindsForMenu())
                sub->addChild(createCheckMenuItem(gridctl::kindLabel(k), "", [=]() { return m->decodeKind == k; }, [=]() { m->decodeKind = k; }));
        }));
        // LEARN: make a controller profile for any 8x8 grid (docs/CONTROLLER_PROFILES.md)
        menu->addChild(new MenuSeparator);
        menu->addChild(createMenuLabel("LEARN a controller (set MIDI IN to it first)"));
        bool on;
        {
            std::lock_guard<std::mutex> lk(m->mtx);
            on = m->learner.active();
        }
        if (!on) menu->addChild(createMenuItem("LEARN: start", "", [=]() { m->learnDo(0); }));
        else {
            menu->addChild(createMenuItem("LEARN: skip this button", "", [=]() { m->learnDo(1); }));
            menu->addChild(createMenuItem("LEARN: finish and save", "", [=]() { m->learnFinish(); }));
            menu->addChild(createMenuItem("LEARN: cancel", "", [=]() { m->learnDo(2); }));
        }
        menu->addChild(createSubmenuItem("LEARN: lights", "", [=](Menu* sub) {
            static const char* names[3] = {"Colour palette (most RGB grids: APC mk2, Launchpads)", "Red / green (old Launchpads and clones)", "One colour, on / off"};
            for (int i = 0; i < 3; i++)
                sub->addChild(createCheckMenuItem(names[i], "", [=]() { return m->learner.lights == i; }, [=]() { m->learner.lights = i; }));
        }));
        menu->addChild(createMenuItem("Open controller files folder", "", []() {
            std::string dir = gridctl::userFolder();
            system::createDirectories(dir);
            system::openDirectory(dir);
        }));
    }
};

Model* modelSynTHBloKJamProbe = createModel<WithLight<SynTHBloKJamProbe>, SynTHBloKJamProbeWidget>("JamProbe");
