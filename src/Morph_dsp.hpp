// MORPH engine (Nov 12 2026, docs/morph.md): no Rack headers, C++11. Classifies a knob from its name / unit / range
// (curve, when a stepped knob jumps, locked or not, how far RAND B may move it), blends two values, makes a bounded
// RAND B value, and drives a set of knobs from FROM to TO with touch override (a knob moved by hand drops out).
// Offline test: tools/morph_test.sh (dev/morph_test.cpp).
#pragma once
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>
#include <algorithm>
#include <functional>

namespace mph {

enum Curve { C_LIN, C_LOG };
enum Jump { J_CONT, J_HALF, J_END };
enum Cls { K_OTHER, K_CUT, K_RES, K_TIME, K_LEVEL, K_WET, K_DRIVE, K_FDBK };
static const int kSlots = 8;
static const char* const kSlotName[kSlots] = {"A", "B", "C", "D", "E", "F", "G", "H"};
// (Dec 6 2026, Nick: "make it go to 16 bars") 16 BARS added at the end, so saved patches keep their TIME setting
static const int kTimes = 8;
static const char* const kTimeName[kTimes] = {"INSTANT", "1/4 BEAT", "1 BEAT", "1 BAR", "2 BARS", "4 BARS", "8 BARS", "16 BARS"};
static const float kTimeBeats[kTimes] = {0.f, 0.25f, 1.f, 4.f, 8.f, 16.f, 32.f, 64.f};

struct PInfo {
    float lo = 0.f, hi = 1.f;
    Curve curve = C_LIN;
    Jump jump = J_CONT;
    Cls cls = K_OTHER;
    bool lock = false;
};

inline std::string lower(const std::string& s) {
    std::string r(s);
    for (size_t i = 0; i < r.size(); i++) if (r[i] >= 'A' && r[i] <= 'Z') r[i] = (char) (r[i] - 'A' + 'a');
    return r;
}
inline bool has(const std::string& s, const char* w) { return s.find(w) != std::string::npos; }
inline bool hasAny(const std::string& s, const char* const* ws) { for (; *ws; ws++) if (has(s, *ws)) return true; return false; }

// name: the param's display name; unit: its unit string; snap: snapEnabled; randomizable: the module allows randomize
inline PInfo classify(const std::string& name, const std::string& unit, float lo, float hi, bool snap, bool randomizable) {
    PInfo p;
    p.lo = std::min(lo, hi); p.hi = std::max(lo, hi);
    std::string n = lower(name), u = lower(unit);
    static const char* const LOCKW[] = {"master", "main level", "main out", "limiter", "limit", "mute", "solo", "bypass", "tempo",
        "bpm", "clock", "run", "reset", "key", "scale", "root", "tuning", "length", "steps", "section", "genre", "seed",
        "midi", "jam", "poly", "voices", "quality", "route", "routing", "save", "load", "undo", "morph", "song", "arrange",
        "transpose", "channel", "record", "rec ", "play", "trigger", "gate in", NULL};
    p.lock = !randomizable || p.hi <= p.lo || hasAny(n, LOCKW);
    static const char* const ENDW[] = {"pattern", "octave", "oct", "division", "div", "ratio", "multiplier", "bank", "preset", NULL};
    if (snap) p.jump = hasAny(n, ENDW) ? J_END : J_HALF;
    static const char* const CUTW[] = {"cutoff", "cut off", "freq", "frequency", "sweep", "tone", "filter", "hp", "lp", NULL};
    static const char* const RESW[] = {"res", "resonance", "q ", "emphasis", "peak", NULL};
    static const char* const TIMEW[] = {"attack", "decay", "release", "time", "delay", "hold", "glide", "portamento", "rate", "speed", NULL};
    static const char* const LEVW[] = {"level", "volume", "gain", "vol", "amp", "out", NULL};
    static const char* const WETW[] = {"mix", "wet", "dry/wet", "amount", "depth", "send", "width", "spread", NULL};
    static const char* const DRVW[] = {"drive", "dist", "saturat", "fold", "crush", "bits", "grit", NULL};
    static const char* const FBW[] = {"feedback", "fdbk", "regen", NULL};
    if (hasAny(n, FBW)) p.cls = K_FDBK;
    else if (hasAny(n, CUTW)) p.cls = K_CUT;
    else if (hasAny(n, RESW)) p.cls = K_RES;
    else if (hasAny(n, TIMEW)) p.cls = K_TIME;
    else if (hasAny(n, DRVW)) p.cls = K_DRIVE;
    else if (hasAny(n, WETW)) p.cls = K_WET;
    else if (hasAny(n, LEVW)) p.cls = K_LEVEL;
    bool hzOrTime = has(u, "hz") || u == " s" || u == "s" || has(u, "ms") || u == " sec";
    if (!snap && p.lo > 0.f && p.hi / p.lo > 4.f && (hzOrTime || p.cls == K_CUT || p.cls == K_TIME)) p.curve = C_LOG;
    return p;
}

inline float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }

// a -> b at t (0..1)
inline float blend(const PInfo& p, float a, float b, float t) {
    t = clampf(t, 0.f, 1.f);
    if (p.jump == J_HALF) return t < 0.5f ? a : b;
    if (p.jump == J_END) return t < 1.f ? a : b;
    if (t <= 0.f) return a;
    if (t >= 1.f) return b;
    if (p.curve == C_LOG && a > 0.f && b > 0.f) return a * std::pow(b / a, t);
    return a + (b - a) * t;
}

inline float rnd01(uint32_t& s) { s = s * 1664525u + 1013904223u; return (s >> 8) * (1.f / 16777216.f); }
inline float rndBi(uint32_t& s) { return rnd01(s) * 2.f - 1.f; }

// RAND B: a variation of a within the research limits (docs/morph.md); stepped / locked knobs keep a
inline float randB(const PInfo& p, float a, uint32_t& s) {
    if (p.lock || p.jump != J_CONT) return a;
    float r = p.hi - p.lo, v = a;
    switch (p.cls) {
        case K_CUT:  v = p.curve == C_LOG ? a * std::pow(2.f, 1.5f * rndBi(s)) : a + 0.15f * r * rndBi(s); break;
        case K_TIME: v = p.curve == C_LOG ? a * std::pow(2.f, rndBi(s)) : a + 0.10f * r * rndBi(s); break;
        case K_RES:  v = a + 0.15f * r * rndBi(s); break;
        case K_LEVEL: v = a + 0.08f * r * rndBi(s); break;
        case K_WET:
        case K_DRIVE: v = a + 0.20f * r * rndBi(s); break;
        case K_FDBK: v = std::min(a + 0.12f * r * rndBi(s), p.lo + 0.9f * r); break;
        default:     v = a + 0.12f * r * rndBi(s); break;
    }
    return clampf(v, p.lo, p.hi);
}

struct Entry { int64_t mod; int par; float v; };

struct Snap {
    bool used = false;
    std::vector<Entry> e;
    bool find(int64_t mod, int par, float& v) const {
        for (size_t i = 0; i < e.size(); i++) if (e[i].mod == mod && e[i].par == par) { v = e[i].v; return true; }
        return false;
    }
};

// one knob being driven
struct Track {
    int64_t mod = -1;
    int par = 0;
    PInfo info;
    float from = 0.f, to = 0.f;
    float last = 0.f;        // what MORPH last wrote
    bool wrote = false, touched = false;
};

// drives knobs between two value sets; read(mod, par, ok) gives a knob's value, write(mod, par, v) sets it
struct Driver {
    std::vector<Track> t;
    float lastPos = -1.f;
    void clear() { t.clear(); lastPos = -1.f; }
    // a knob not where MORPH left it was moved by hand: it drops out until the next setup
    static bool movedByHand(const Track& k, float cur) {
        float eps = std::max(1e-4f, 2e-3f * (k.info.hi - k.info.lo));
        return k.wrote && std::fabs(cur - k.last) > eps;
    }
    // pos 0..1; force = write even if pos didn't change. Returns how many knobs were written.
    int apply(float pos, bool force,
              const std::function<float(int64_t, int, bool&)>& read,
              const std::function<void(int64_t, int, float)>& write) {
        if (!force && std::fabs(pos - lastPos) < 1e-5f) return 0;
        lastPos = pos;
        int n = 0;
        for (size_t i = 0; i < t.size(); i++) {
            Track& k = t[i];
            if (k.touched || k.info.lock) continue;
            bool ok = false;
            float cur = read(k.mod, k.par, ok);
            if (!ok) continue;                      // the module is gone
            if (movedByHand(k, cur)) { k.touched = true; continue; }
            float v = blend(k.info, k.from, k.to, pos);
            if (!k.wrote || std::fabs(v - cur) > 1e-7f) { write(k.mod, k.par, v); n++; }
            k.last = v; k.wrote = true;
        }
        return n;
    }
    int touchedCount() const { int n = 0; for (size_t i = 0; i < t.size(); i++) n += t[i].touched; return n; }
};

// a timed glide: progress 0 -> 1 over beats at a given seconds-per-beat
struct Glide {
    bool on = false;
    float beats = 4.f, done = 0.f;
    void start(float b) { beats = b; done = 0.f; on = true; }
    // returns true the step it lands
    bool step(float dt, float secPerBeat) {
        if (!on) return false;
        if (beats <= 0.f) { done = 1.f; on = false; return true; }
        done += dt / std::max(1e-3f, secPerBeat * beats);
        if (done >= 1.f) { done = 1.f; on = false; return true; }
        return false;
    }
    float pos() const { return on ? done : 1.f; }
};

}  // namespace mph
