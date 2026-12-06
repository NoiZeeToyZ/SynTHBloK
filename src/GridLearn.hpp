#pragma once
// JAM PROBE's LEARN: builds a controller profile (GridController.hpp Def) by asking the user to press things.
//   1. the four corner pads (top-left, top-right, bottom-left, bottom-right). Most grids number their pads in a
//      straight line, so the corners give all 64; if they don't fit a line, LEARN asks for every pad instead.
//   2. the buttons, one by one: PLAY, REC, CLEAR, SHIFT, the arrows, scenes 1-8, groups A-H, faders 1-8, knob.
//      Any of them can be skipped (menu), and FINISH saves whatever has been learned so far.
// Lights: the user picks the style (colour palette / red-green / one colour); the file can be edited afterwards.
// Pure C++ (tools/gridctl_test/ tests it). The caller locks around feed() / skip() and writes the file itself.
// GPL-3.0-or-later.
#include "GridProfiles.hpp"

namespace gridctl {

struct Learner {
    enum Step { OFF, CORNERS, ALLPADS, BUTTONS };
    enum Lights { L_PALETTE = 0, L_REDGREEN, L_ONECOLOUR };
    struct Ask { const char* name; int target; };
    static const std::vector<Ask>& asks() {
        static const std::vector<Ask> a = {
            {"PLAY (start / stop)", T_BTN + jam::PLAY}, {"REC", T_BTN + jam::REC}, {"CLEAR", T_BTN + jam::CLEAR},
            {"a SHIFT button (hold it for second jobs)", T_SHIFT},
            {"UP", T_BTN + jam::UP}, {"DOWN", T_BTN + jam::DOWN}, {"LEFT", T_BTN + jam::LEFT}, {"RIGHT", T_BTN + jam::RIGHT},
            {"SCENE 1 (top of a side column)", T_SCENE + 0}, {"SCENE 2", T_SCENE + 1}, {"SCENE 3", T_SCENE + 2}, {"SCENE 4", T_SCENE + 3},
            {"SCENE 5", T_SCENE + 4}, {"SCENE 6", T_SCENE + 5}, {"SCENE 7", T_SCENE + 6}, {"SCENE 8", T_SCENE + 7},
            {"GROUP A (left of a button row)", T_GROUP + 0}, {"GROUP B", T_GROUP + 1}, {"GROUP C", T_GROUP + 2}, {"GROUP D", T_GROUP + 3},
            {"GROUP E", T_GROUP + 4}, {"GROUP F", T_GROUP + 5}, {"GROUP G", T_GROUP + 6}, {"GROUP H", T_GROUP + 7},
            {"FADER 1: move it", T_STRIP + 0}, {"FADER 2: move it", T_STRIP + 1}, {"FADER 3: move it", T_STRIP + 2}, {"FADER 4: move it", T_STRIP + 3},
            {"FADER 5: move it", T_STRIP + 4}, {"FADER 6: move it", T_STRIP + 5}, {"FADER 7: move it", T_STRIP + 6}, {"FADER 8: move it", T_STRIP + 7},
            {"a KNOB or master fader: move it", T_KNOB},
            {"SOLO", T_BTN + jam::SOLO}, {"MUTE", T_BTN + jam::MUTE}, {"DUPLICATE", T_BTN + jam::DUPLICATE},
            {"PREV", T_BTN + jam::PREV}, {"NEXT", T_BTN + jam::NEXT}, {"TEMPO", T_BTN + jam::TEMPO}, {"GRID", T_BTN + jam::GRID},
            {"SONG", T_BTN + jam::SONG},
        };
        return a;
    }

    Step step = OFF;
    int corner = 0, padIdx = 0, ask = 0;
    int corners[4];
    uint8_t padType = C_NOTE;
    int padCh = 0;
    int lights = L_PALETTE;
    Def d;
    std::vector<std::string> out;   // lines for the log (the caller takes them)
    // the last control taken, so a held button / a key's release does not count twice
    int lastKey = -1;

    bool active() const { return step != OFF; }
    bool gridDone() const { return step == BUTTONS; }
    void say(const std::string& s) { out.push_back("LEARN: " + s); }

    std::string prompt() const {
        static const char* cn[4] = {"the TOP-LEFT pad", "the TOP-RIGHT pad", "the BOTTOM-LEFT pad", "the BOTTOM-RIGHT pad"};
        switch (step) {
            case CORNERS: return std::string("press ") + cn[corner];
            case ALLPADS: { char b[64]; snprintf(b, sizeof b, "press pad row %d, column %d", padIdx / 8 + 1, padIdx % 8 + 1); return b; }
            case BUTTONS: return ask < (int)asks().size() ? std::string("press ") + asks()[ask].name + " (or SKIP)" : "all done: FINISH to save";
            default: return "";
        }
    }
    void start() {
        d = Def();
        step = CORNERS; corner = 0; padIdx = 0; ask = 0; lastKey = -1;
        out.clear();
        say("started. Use only the controller you want to learn");
        say(prompt());
    }
    void cancel() { if (step != OFF) say("cancelled"); step = OFF; }

    // a control already in the profile? (pads or buttons)
    bool used(uint8_t type, int num) const {
        if (type == d.padType && (step == BUTTONS || step == ALLPADS) && d.padAt[num] >= 0) return true;
        for (const Bind& b : d.binds) if (b.type == type && b.num == num) return true;
        return false;
    }

    // a MIDI message from the controller. true = LEARN used it.
    bool feed(const uint8_t* b, int n) {
        if (step == OFF || n < 3) return false;
        int st = b[0] & 0xf0, ch = b[0] & 15, num = b[1] & 127, v = b[2] & 127;
        bool isNote = st == 0x90, isCC = st == 0xB0;
        if (!isNote && !isCC) return false;
        uint8_t type = isNote ? C_NOTE : C_CC;
        int key = type * 128 + num;
        bool fader = step == BUTTONS && ask < (int)asks().size() && Translator::isFaderTarget(asks()[ask].target);
        if (!fader && v == 0) return false;               // releases
        if (key == lastKey) return false;                 // the same control again (held, or a fader still moving)
        switch (step) {
            case CORNERS: {
                if (corner == 0) { padType = type; padCh = ch; }
                else if (type != padType) { say("that is not a pad like the first one: " + prompt()); return true; }
                for (int i = 0; i < corner; i++) if (corners[i] == num) { say("already pressed: " + prompt()); return true; }
                corners[corner++] = num;
                lastKey = key;
                if (corner < 4) { say(prompt()); return true; }
                d.padType = padType; d.ledChannel = (uint8_t)padCh;
                int tl = corners[0], tr = corners[1], bl = corners[2], br = corners[3];
                bool linear = (tr - tl) % 7 == 0 && (bl - tl) % 7 == 0;
                int rs = (tr - tl) / 7, dn = (bl - tl) / 7;
                if (linear && br == tl + 7 * rs + 7 * dn && rs != 0 && dn != 0) {
                    for (int r = 0; r < 8; r++) for (int c = 0; c < 8; c++) {
                        int x = tl + c * rs + r * dn;
                        if (x < 0 || x > 127) linear = false;
                        d.pad[r][c] = (int16_t)x;
                    }
                    if (linear && d.index()) {
                        char t[96]; snprintf(t, sizeof t, "grid found: top-left %d, %+d to the right, %+d down", tl, rs, dn);
                        say(t);
                        toButtons();
                        return true;
                    }
                }
                for (auto& r : d.pad) for (auto& x : r) x = -1;
                d.index();
                say("the corners don't fit a straight-line grid: every pad, top row first, left to right");
                step = ALLPADS; padIdx = 0;
                say(prompt());
                return true;
            }
            case ALLPADS: {
                if (type != padType) { say("that is not a pad: " + prompt()); return true; }
                if (d.padAt[num] >= 0) { say("that pad is already learned: " + prompt()); return true; }
                d.pad[padIdx / 8][padIdx % 8] = (int16_t)num;
                d.index();
                lastKey = key;
                if (++padIdx < 64) { if (padIdx % 8 == 0) say(prompt()); return true; }
                say("all 64 pads learned");
                toButtons();
                return true;
            }
            case BUTTONS: {
                if (ask >= (int)asks().size()) return false;
                if (fader && type != C_CC) { say("a fader / knob must send a CC: " + prompt()); return true; }
                if (used(type, num)) { say("that one is already used: " + prompt()); return true; }
                Bind bd;
                bd.type = type; bd.num = (uint8_t)num;
                bd.normal = bd.shifted = (int16_t)asks()[ask].target;
                d.binds.push_back(bd);
                lastKey = key;
                char t[96]; snprintf(t, sizeof t, "%s = %s %d", targetName(asks()[ask].target).c_str(), type == C_CC ? "CC" : "note", num);
                say(t);
                ask++;
                say(prompt());
                return true;
            }
            default: return false;
        }
    }
    void toButtons() {
        step = BUTTONS; ask = 0;
        say("now the buttons. SKIP any you don't have; FINISH when you're done");
        say(prompt());
    }
    void skip() {
        if (step == BUTTONS && ask < (int)asks().size()) { ask++; lastKey = -1; say(prompt()); }
        else if (step == CORNERS || step == ALLPADS) say("the grid can't be skipped: " + prompt());
    }

    // The finished profile for a device: file text, plus its id / label. false = not ready (grid not learned).
    bool finish(const std::string& deviceName, std::string* text, std::string* id, std::string* label) {
        if (step != BUTTONS) { say("learn the grid first: " + prompt()); return false; }
        // id / label / match from the device name
        std::string base;
        for (char c : deviceName) {
            char l = (char)std::tolower((unsigned char)c);
            if ((l >= 'a' && l <= 'z') || (l >= '0' && l <= '9')) base += l;
            else if (!base.empty() && base.back() != '-') base += '-';
        }
        while (!base.empty() && base.back() == '-') base.pop_back();
        if (base.size() > 40) base.resize(40);
        if (base.empty()) base = "my-grid";
        *id = base;
        std::string lab = deviceName.empty() ? std::string("My grid") : deviceName;
        if (lab.size() > 52) lab.resize(52);
        *label = lab;
        Def p = d;
        p.match.clear();
        std::string dn = detail::lower(deviceName);
        if (dn.size() >= 3 && dn.size() <= 60) p.match.push_back(dn);
        p.portHint = deviceName.empty() ? "the controller's MIDI port" : deviceName;
        p.playHint = "see the file";
        for (const Bind& b : p.binds) if (b.normal == T_BTN + jam::PLAY) p.playHint = std::string(b.type == C_CC ? "CC " : "note ") + std::to_string(b.num);
        // lights
        p.colors.clear();
        if (lights == L_REDGREEN) {   // velocity = 16 x green + red + 12 (old Launchpads and many clones)
            p.padLed = PL_LIST; p.btnLed = BL_LIST; p.offVel = 12;
            for (int g = 0; g < 4; g++) for (int r = 0; r < 4; r++)
                if (g || r) p.colors.push_back({(uint8_t)(16 * g + r + 12), (uint32_t)((r * 85) << 16 | (g * 85) << 8)});
        } else if (lights == L_ONECOLOUR) {
            p.padLed = PL_LIST; p.btnLed = BL_ONOFF; p.offVel = 0; p.btnOn = 127; p.btnOff = 0;
            p.colors.push_back({127, 0xFFFFFF});
        } else { p.padLed = PL_PALETTE; p.btnLed = BL_PALETTE; }
        *text = profileText(p, *id, *label);
        say("saving \"" + *label + "\"");
        step = OFF;
        return true;
    }
};

}  // namespace gridctl
