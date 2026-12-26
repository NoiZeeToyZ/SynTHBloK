#pragma once

#include "plugin.hpp"
#include <cmath>
#include <vector>
#include <algorithm>
#include <cstdlib>
#include <cstddef>
#include <utility>

#ifdef _WIN32

extern "C" __declspec(dllimport) void* __stdcall VirtualAlloc(void* addr, size_t size, unsigned long type, unsigned long protect);
extern "C" __declspec(dllimport) int __stdcall VirtualFree(void* addr, size_t size, unsigned long type);
#endif

namespace {

struct ZeroBuf {
    float* p = nullptr;
    size_t n = 0;
    ZeroBuf() {}
    ~ZeroBuf() { release(); }
    ZeroBuf(const ZeroBuf&) = delete;
    ZeroBuf& operator=(const ZeroBuf&) = delete;
    ZeroBuf(ZeroBuf&& o) noexcept : p(o.p), n(o.n) { o.p = nullptr; o.n = 0; }
    ZeroBuf& operator=(ZeroBuf&& o) noexcept { if (this != &o) { release(); p = o.p; n = o.n; o.p = nullptr; o.n = 0; } return *this; }
    void swap(ZeroBuf& o) noexcept { std::swap(p, o.p); std::swap(n, o.n); }

    void zeros(size_t count) {
        release();
        if (count == 0) return;
#ifdef _WIN32
        p = (float*)VirtualAlloc(nullptr, count * sizeof(float), 0x1000 | 0x2000  , 0x04  );
#else
        p = (float*)std::calloc(count, sizeof(float));
#endif
        if (p) n = count;
    }
    void release() {
        if (!p) return;
#ifdef _WIN32
        VirtualFree(p, 0, 0x8000  );
#else
        std::free(p);
#endif
        p = nullptr; n = 0;
    }
    size_t size() const { return n; }
    float* data() { return p; }
    const float* data() const { return p; }
    float& operator[](size_t i) { return p[i]; }
    const float& operator[](size_t i) const { return p[i]; }
};
inline void swap(ZeroBuf& a, ZeroBuf& b) noexcept { a.swap(b); }

struct M8Delay {
    std::vector<float> bl, br;
    int pos = 0;
    float lpL = 0.f, lpR = 0.f, time = 0.375f, initSr = 0.f;
    void init(float sr) { bl.assign((size_t)(sr * 2.1f), 0.f); br.assign(bl.size(), 0.f); pos = 0; initSr = sr; }
    void process(float inL, float inR, float sr, float targetTime, float& outL, float& outR) {
        if (bl.empty() || sr != initSr) init(sr);
        time += (clamp(targetTime, 0.02f, 2.f) - time) * 0.0002f;
        int n = (int)bl.size();
        float d = std::min(time * sr, (float)(n - 2));
        int i0 = (int)d; float f = d - i0;
        auto tap = [&](std::vector<float>& b) {
            int a = (pos - i0 + n) % n, c = (pos - i0 - 1 + n) % n;
            return b[a] + (b[c] - b[a]) * f;
        };
        float dl = tap(bl), dr = tap(br);
        lpL += (dl - lpL) * 0.35f;
        lpR += (dr - lpR) * 0.35f;
        bl[pos] = inL + lpR * 0.5f;
        br[pos] = inR + lpL * 0.5f;
        pos = (pos + 1) % n;
        outL = dl; outR = dr;
    }
};

struct M8Reverb {
    struct Comb { std::vector<float> b; int i = 0; float lp = 0.f;
        float process(float x, float fb, float damp) { float y = b[i]; lp = y + (lp - y) * damp; b[i] = x + lp * fb; i = (i + 1) % (int)b.size(); return y; } };
    struct AllPass { std::vector<float> b; int i = 0;
        float process(float x) { float y = b[i]; b[i] = x + y * 0.5f; i = (i + 1) % (int)b.size(); return y - x; } };
    Comb cl[4], cr[4];
    AllPass al[2], ar[2];
    bool ready = false;
    void init(float sr) {
        static const int combs[4] = {1116, 1188, 1277, 1356}, aps[2] = {556, 441};
        float s = sr / 44100.f;
        for (int k = 0; k < 4; k++) { cl[k].b.assign((size_t)(combs[k] * s), 0.f); cr[k].b.assign((size_t)((combs[k] + 23) * s), 0.f); }
        for (int k = 0; k < 2; k++) { al[k].b.assign((size_t)(aps[k] * s), 0.f); ar[k].b.assign((size_t)((aps[k] + 23) * s), 0.f); }
        ready = true;
    }
    void process(float inL, float inR, float sr, float& outL, float& outR) {
        if (!ready) init(sr);
        float in = (inL + inR) * 0.15f, l = 0.f, r = 0.f;
        for (int k = 0; k < 4; k++) { l += cl[k].process(in, 0.84f, 0.3f); r += cr[k].process(in, 0.84f, 0.3f); }
        for (int k = 0; k < 2; k++) { l = al[k].process(l); r = ar[k].process(r); }
        outL = l; outR = r;
    }
};

enum EchoType { ET_CLASSIC, ET_2290, ET_2290MOD, ET_ANALOG, ET_TAPE, ET_LOFI, ET_DYNAMIC, ET_REVERSE,
                ET_PINGPONG, ET_SLAP, ET_CRYSTAL, ET_SPACE, ET_NUM };

struct EchoBuf {
    std::vector<float> b;
    int mask = 0, pos = 0;
    void init(float sec, float sr) {
        int n = 1;
        while (n < sec * sr) n <<= 1;
        b.assign((size_t)n, 0.f); mask = n - 1; pos = 0;
    }
    float read(float d) const {
        d = clamp(d, 3.f, (float)(mask - 4));
        float fp = (float)pos - d;
        int i = (int)std::floor(fp);
        float f = fp - (float)i;
        float xm = b[(i - 1) & mask], x0 = b[i & mask], x1 = b[(i + 1) & mask], x2 = b[(i + 2) & mask];
        float c1 = 0.5f * (x1 - xm), c2 = xm - 2.5f * x0 + 2.f * x1 - 0.5f * x2, c3 = 0.5f * (x2 - xm) + 1.5f * (x0 - x1);
        return ((c3 * f + c2) * f + c1) * f + x0;
    }
    void write(float x) { b[pos] = x; pos = (pos + 1) & mask; }
};

struct EchoParams {
    int type = ET_CLASSIC;
    float time = 0.375f;
    float time2 = 0.f;
    float fb = 0.5f, tone = 0.5f, mod = 0.f;
    float freeze = 0.f;
};

struct EchoEngine {
    EchoBuf buf[2], oct[2];
    float lp[2] = {}, hp[2] = {}, cls[2] = {}, hold[2] = {};
    float sr = 0.f, time = 0.375f, time2 = 0.f;
    float lfo = 0.f, flut = 0.f, holdPh = 0.f, octPh = 0.f, revPh = 0.f;
    float drift = 0.f, driftT = 0.f, driftTimer = 0.f, env = 0.f;
    uint32_t rng = 0x9e3779b9u;
    M8Reverb rev;

    void init(float sampleRate) {
        sr = sampleRate;
        for (int c = 0; c < 2; c++) {
            buf[c].init(15.f, sr);
            oct[c].init(0.1f, sr);
            lp[c] = hp[c] = cls[c] = hold[c] = 0.f;
        }
        rev.ready = false;
    }
    float rand01() { rng = rng * 1664525u + 1013904223u; return (rng >> 8) * (1.f / 16777216.f); }
    static float safe(float x) {
        float a = std::fabs(x);
        return a < 1.f ? x : std::copysign(1.f + std::tanh(a - 1.f), x);
    }
    float coef(float hz) const { return 1.f - std::exp(-2.f * float(M_PI) * std::min(hz, 0.45f * sr) / sr); }

    void process(float inL, float inR, const EchoParams& p, float sampleRate, float& oL, float& oR) {
        if (sampleRate != sr) init(sampleRate);
        const int t = p.type;
        const float dt = 1.f / sr;
        bool tapeLike = t == ET_TAPE || t == ET_SPACE;

        float gl = t == ET_CLASSIC ? 0.0002f : 1.f - std::exp(-dt / (tapeLike ? 0.35f : 0.06f));
        time += (clamp(p.time, 0.02f, 7.f) - time) * gl;
        if (p.time2 > 0.f) time2 = time2 > 0.f ? time2 + (clamp(p.time2, 0.02f, 7.f) - time2) * gl : p.time2;
        else time2 = 0.f;

        float depth = p.mod * 0.004f, rate = 0.7f;
        if (t == ET_2290MOD) { depth = (0.3f + 0.7f * p.mod) * 0.005f; rate = 0.8f + 2.f * p.mod; }
        else if (t == ET_ANALOG) { depth = 0.0002f + p.mod * 0.002f; rate = 0.35f + p.mod; }
        else if (tapeLike) { depth = (0.15f + p.mod) * 0.003f; rate = 0.55f; }
        else if (t == ET_REVERSE) depth = 0.f;
        lfo += rate * dt; if (lfo >= 1.f) lfo -= 1.f;
        flut += 6.3f * dt; if (flut >= 1.f) flut -= 1.f;
        driftTimer -= dt;
        if (driftTimer <= 0.f) { driftT = rand01() * 2.f - 1.f; driftTimer = 0.2f + 0.6f * rand01(); }
        drift += (driftT - drift) * (3.f * dt);
        float mod[2];
        for (int c = 0; c < 2; c++) {
            float ph = 2.f * float(M_PI) * (lfo + 0.25f * c);
            mod[c] = depth * (0.5f + 0.5f * std::sin(ph));
            if (tapeLike) mod[c] += 0.00012f * (1.f + std::sin(2.f * float(M_PI) * flut)) + 0.0006f * (0.5f + p.mod) * (1.f + drift);
            if (t == ET_ANALOG) mod[c] += 0.0002f * (1.f + drift);
        }

        float wet[2], raw[2];
        float T = time * sr;
        revPh += 1.f / std::max(T, 64.f);
        if (revPh >= 1.f) revPh -= 1.f;
        for (int c = 0; c < 2; c++) {
            float d = T + mod[c] * sr;
            if (t == ET_SLAP && c == 1) d += 0.007f * sr;
            if (t == ET_REVERSE) {

                float w = 0.f;
                for (int h = 0; h < 2; h++) {
                    float ph = revPh + 0.5f * h; if (ph >= 1.f) ph -= 1.f;
                    float s = std::sin(float(M_PI) * ph);
                    w += s * s * buf[c].read(3.f + 2.f * ph * T);
                }
                wet[c] = w;
                raw[c] = buf[c].read(d);
            } else if (t == ET_SPACE) {

                wet[c] = 0.3f * buf[c].read(d / 3.f) + 0.3f * buf[c].read(d * 2.f / 3.f) + 0.4f * buf[c].read(d);
                raw[c] = buf[c].read(d);
            } else {
                wet[c] = raw[c] = buf[c].read(d);
            }
        }

        static const float kLp[ET_NUM] = {0.f, 14000.f, 14000.f, 0.f, 5500.f, 3200.f, 12000.f, 10000.f, 12000.f, 5000.f, 11000.f, 4500.f};
        static const float kHp[ET_NUM] = {0.f, 40.f, 40.f, 60.f, 90.f, 350.f, 40.f, 40.f, 40.f, 80.f, 120.f, 100.f};
        static const float kDrive[ET_NUM] = {0.f, 0.f, 0.f, 1.4f, 1.8f, 2.2f, 0.f, 0.f, 0.f, 1.3f, 0.f, 1.5f};
        float tf = 2.f * p.tone - 1.f;
        float lpHz = t == ET_ANALOG ? 1200.f + 4500.f / (1.f + 2.f * time) : kLp[t];
        float aLp = coef(clamp(lpHz * std::pow(4.f, tf), 150.f, 18000.f));
        float aHp = coef(kHp[t] * (tf > 0.f ? std::pow(8.f, tf) : 1.f));
        float drive = kDrive[t];
        bool sh = false;
        if (t == ET_LOFI) {
            holdPh += 6000.f * std::pow(2.f, tf) * dt;
            if (holdPh >= 1.f) { holdPh -= 1.f; sh = true; }
        }
        float y[2], fbs[2];
        for (int c = 0; c < 2; c++) {
            if (t == ET_CLASSIC) {
                cls[c] += (wet[c] - cls[c]) * clamp(0.35f * std::pow(2.5f, tf), 0.02f, 1.f);
                y[c] = wet[c]; fbs[c] = cls[c];
                continue;
            }
            float x = wet[c];
            lp[c] += (x - lp[c]) * aLp; x = lp[c];
            hp[c] += (x - hp[c]) * aHp; x -= hp[c];
            if (drive > 0.f) x = std::tanh(drive * x) / drive;
            if (t == ET_LOFI) { if (sh) hold[c] = std::round(x * 32.f) / 32.f; x = hold[c]; }
            y[c] = x; fbs[c] = x;
            if (t == ET_CRYSTAL) {

                oct[c].write(x);
                float W = 0.05f * sr, s = 0.f;
                for (int h = 0; h < 2; h++) {
                    float ph = octPh + 0.5f * h; if (ph >= 1.f) ph -= 1.f;
                    float w = std::sin(float(M_PI) * ph);
                    s += w * w * oct[c].read(3.f + W * (1.f - ph));
                }
                fbs[c] = 0.5f * x + 0.6f * s;
                y[c] = x + 0.4f * s;
            }
        }
        if (t == ET_CRYSTAL) { octPh += 1.f / (0.05f * sr); if (octPh >= 1.f) octPh -= 1.f; }

        float g = p.fb * (drive > 0.f ? 1.08f : 1.f) * (t == ET_SLAP ? 0.7f : 1.f);
        float fz = p.freeze, ig = 1.f - fz;
        float in[2] = {inL * ig, inR * ig};
        float fbv[2];
        for (int c = 0; c < 2; c++) fbv[c] = (1.f - fz) * g * fbs[c] + fz * raw[c];
        if (t == ET_CLASSIC) {
            buf[0].write(in[0] + (1.f - fz) * g * fbs[1] + fz * raw[1]);
            buf[1].write(in[1] + (1.f - fz) * g * fbs[0] + fz * raw[0]);
        } else if (t == ET_PINGPONG) {
            buf[0].write(safe(0.5f * (in[0] + in[1]) + (1.f - fz) * g * fbs[1] + fz * raw[1]));
            buf[1].write(safe((1.f - fz) * g * fbs[0] + fz * raw[0]));
        } else {
            for (int c = 0; c < 2; c++) buf[c].write(safe(in[c] + fbv[c]));
        }

        if (time2 > 0.f && t != ET_REVERSE && t != ET_SPACE)
            for (int c = 0; c < 2; c++) y[c] += 0.7f * buf[c].read((time2 + mod[c]) * sr + 1.f);
        if (t == ET_DYNAMIC) {

            float lvl = std::max(std::fabs(inL), std::fabs(inR));
            env += (lvl - env) * (1.f - std::exp(-dt / (lvl > env ? 0.005f : 0.3f)));
            float duck = 1.f / (1.f + 12.f * env);
            y[0] *= duck; y[1] *= duck;
        }
        if (t == ET_SPACE) {
            float rl, rr;
            rev.process(y[0], y[1], sr, rl, rr);
            y[0] += rl; y[1] += rr;
        }
        oL = y[0]; oR = y[1];
    }
};

struct EchoLooper {
    enum State { EMPTY, REC, PLAY, DUB, STOP, ONCE };
    enum Arm { A_NONE, A_REC, A_CLOSE, A_CLOSE_ONCE, A_PLAY, A_ONCE, A_STOP, A_DUB };
    enum Button { B_REC, B_PLAY, B_ONCE };
    static const int kPeaks = 96;
    static const int kXf = 96;
    ZeroBuf l, r, ul, ur;
    int cap = 0, len = 0, pos = 0, recTarget = 0, layers = 0;
    State st = EMPTY;
    bool undoOk = false, undone = false;
    float gain = 0.f, sr = 44100.f;
    float peak[kPeaks] = {};

    bool locked = false;
    int arm = A_NONE;
    int beats = 0, loopBeats = 0, playLen = 0, beatIdx = 0, sinceGrid = 0, takes = 0;
    int recBeats = 0, recCount = 0;
    int loopSub = 0;
    bool replace = false;
    float dubMix = 0.f;
    float tempoBeat = 0.f;
    int seamF = 0, seamAt = 0;
    bool closeOnce = false;
    int closeBeatsN = 0;

    int countIn = 0, gridBeats = 1;
    int recWait = 0;
    int sinceBeat = 1 << 30, gIdx = 0;
    std::vector<float> pl, pr;
    int preCap = 1, preW = 0;
    double beatLen = 0.0;
    float curBeat = 0.f;
    int xf = 0, xfPos = 0;
    bool uTake = false, resumeOld = false, uResume = false;
    int uLen = 0, uBeats = 0, uLoopBeats = 0, uPlayLen = 0, uLayers = 0, swaps = 0;
    double uBeatLen = 0.0;

    void init(float sampleRate, float sec) {
        sr = sampleRate;
        cap = (int)(sec * sr);
        l.zeros((size_t)cap); r.zeros((size_t)cap); ul.zeros((size_t)cap); ur.zeros((size_t)cap);
        if (!l.data() || !r.data() || !ul.data() || !ur.data()) cap = 0;
        preCap = std::max(1, (int)(0.1f * sr));
        pl.assign((size_t)preCap, 0.f); pr.assign(pl.size(), 0.f); preW = 0;
        clear();
    }
    void clear() {
        st = EMPTY; len = pos = recTarget = layers = 0; undoOk = undone = false; std::fill(peak, peak + kPeaks, 0.f);
        arm = A_NONE; beats = loopBeats = playLen = beatIdx = xf = 0; beatLen = 0.0; dubMix = 0.f;
        seamF = seamAt = 0; closeOnce = false; loopSub = 0; recWait = 0; closeBeatsN = 0;
        uTake = uResume = false; uLen = 0;
    }
    void swapTake() {
        l.swap(ul); r.swap(ur);
        std::swap(len, uLen); std::swap(beats, uBeats); std::swap(loopBeats, uLoopBeats); std::swap(playLen, uPlayLen);
        std::swap(layers, uLayers); std::swap(beatLen, uBeatLen);
        seamF = seamAt = 0; xf = 0; loopSub = 0; gain = 0.f; dubMix = 0.f; swaps++;
    }
    void cancelTake() {
        if (!uTake) { clear(); return; }
        const bool resume = uResume;
        swapTake();
        uTake = uResume = undoOk = undone = false; uLen = 0;
        st = STOP; pos = beatIdx = recTarget = recWait = closeBeatsN = 0; closeOnce = false;
        arm = resume ? A_PLAY : A_NONE;
        rebuildPeaks();
    }

    int counting() const { return arm == A_REC && recWait > 0 ? recWait : 0; }
    bool playing() const { return st == PLAY || st == DUB || st == ONCE; }
    void rebuildPeaks() {
        std::fill(peak, peak + kPeaks, 0.f);
        for (int i = 0; i < len; i++) {
            int k = (int)((int64_t)i * kPeaks / len);
            peak[k] = std::max(peak[k], std::max(std::fabs(l[i]), std::fabs(r[i])));
        }
    }

    void closeAt(int n) {
        int run = pos - n;
        len = n; pos = 0; recTarget = 0;
        seamF = std::min(len / 4, (int)(0.003f * sr));
        seamAt = clamp(run, 0, seamF);
        for (int i = 0; i < seamAt; i++) {
            float g = (float)i / seamF;
            l[i] = l[i] * g + l[n + i] * (1.f - g); r[i] = r[i] * g + r[n + i] * (1.f - g);
        }
        rebuildPeaks();
        st = closeOnce ? ONCE : PLAY; closeOnce = false;
        playLen = len; beats = loopBeats = beatIdx = xf = loopSub = 0; beatLen = 0.0;
        if (closeBeatsN > 0) { beats = loopBeats = closeBeatsN; beatLen = (double)n / closeBeatsN; }
        closeBeatsN = 0;
    }

    void closeBeats(int n) {
        int b = std::max(1, (int)std::lround(n / curBeat));
        closeAt(n);
        beats = loopBeats = b; beatLen = (double)n / b; takes++;
    }

    void close(float beat, State then) {
        if (pos < (int)(0.05f * sr)) { cancelTake(); return; }
        int n = pos;
        if (beat > 0.f) {
            int b = std::max(1, (int)std::round(pos / beat));
            while (b > 1 && b * beat > cap) b--;
            n = std::min(cap, (int)std::round(b * beat));
            if (tempoBeat > 0.f) closeBeatsN = b;
            if (n > pos) { recTarget = n; closeOnce = then == ONCE; return; }
        }
        closeOnce = then == ONCE;
        closeAt(n);
    }
    void startDub() {
        std::copy(l.data(), l.data() + len, ul.data());
        std::copy(r.data(), r.data() + len, ur.data());
        undoOk = true; undone = false; layers++; uTake = false;
        st = DUB;
    }
    void rec(float beat) {
        switch (st) {
            case EMPTY: st = REC; pos = 0; len = 0; recTarget = 0; layers = 1; undoOk = undone = false;
                        std::fill(peak, peak + kPeaks, 0.f); break;
            case REC: if (!recTarget) close(beat, PLAY); break;
            case PLAY: case ONCE: startDub(); break;
            case DUB: st = PLAY; break;
            case STOP: pos = 0; startDub(); break;
        }
    }
    void play(float beat) {
        if (st == REC) { if (!recTarget) close(beat, PLAY); }
        else if (st == PLAY || st == DUB) st = STOP;
        else if (st == STOP || st == ONCE) { pos = 0; st = PLAY; }
    }
    void once(float beat) {
        if (st == REC) { if (!recTarget) close(beat, ONCE); }
        else if (st != EMPTY) { pos = 0; st = ONCE; }
    }
    void undo() {
        if (st == REC) { cancelTake(); return; }
        if (!undoOk) return;
        if (uTake) {
            swapTake();
            undone = !undone;
            if (!playing() || len <= 0) pos = beatIdx = 0;
            else if (locked && beats > 0 && beatLen > 0.0) {
                beatIdx %= std::max(1, loopBeats);
                pos = std::min(len - 1, (int)std::llround(beatIdx * beatLen) + std::min(sinceBeat, std::max(0, (int)beatLen - 1)));
            } else pos %= len;
            rebuildPeaks();
            return;
        }
        if (st == DUB) st = PLAY;
        std::swap(l, ul); std::swap(r, ur);
        undone = !undone;
        layers += undone ? -1 : 1;
        rebuildPeaks();
    }

    void jump(int to) { xfPos = pos; xf = kXf; pos = to; }

    void sync(bool beatEdge, bool gridEdge, float beatSamples, bool restart = false) {
        locked = beatSamples > 0.f;
        curBeat = beatSamples;
        if (beatEdge) { sinceBeat = 0; gIdx = gridEdge || gridBeats <= 1 ? 0 : gIdx + 1; }
        else if (sinceBeat < (1 << 30)) sinceBeat++;
        if (counting()) {
            if (locked) { if (gridEdge) sinceGrid = 0; else if (sinceGrid < (1 << 30)) sinceGrid++; }
            if (tempoBeat <= 0.f || (beatEdge && --recWait == 0)) fire(0);
            return;
        }
        bool dubWait = arm == A_DUB && playing();
        if (!locked) { if (arm != A_NONE && !dubWait) fire(0); return; }
        if (gridEdge) sinceGrid = 0;
        else if (sinceGrid < (1 << 30)) sinceGrid++;
        if (gridEdge && arm != A_NONE && !dubWait) { fire(0); return; }
        if (beatEdge && st == REC && recBeats > 0 && ++recCount >= recBeats) {
            arm = arm == A_CLOSE_ONCE ? A_CLOSE_ONCE : A_CLOSE;
            fire(0);
            return;
        }
        if (beatEdge && beats > 0 && playing()) {
            if (restart || ++beatIdx >= loopBeats) {
                beatIdx = 0;
                if (arm == A_DUB) { arm = A_NONE; startDub(); }
                else if (st == ONCE) { st = STOP; return; }
            }
            int want = (int)std::llround(beatIdx * beatLen);
            if (want != pos) jump(want);
        }
    }

    void press(int b) {
        int a = A_NONE;
        switch (st) {
            case EMPTY: if (b == B_REC) a = A_REC; break;
            case REC: a = b == B_ONCE ? A_CLOSE_ONCE : A_CLOSE; break;
            case PLAY: case ONCE:
                if (b == B_REC) {
                    if (arm == A_DUB) { arm = A_NONE; return; }
                    int late = (int)(locked ? std::min(0.08f * sr, 0.125f * curBeat) : 0.08f * sr);
                    if (pos <= late) { arm = A_NONE; startDub(); }
                    else arm = A_DUB;
                    return;
                }
                if (b == B_PLAY && st == ONCE) { st = PLAY; return; }
                a = b == B_PLAY ? A_STOP : A_ONCE; break;
            case DUB:
                if (b == B_REC) { st = PLAY; return; }
                a = b == B_PLAY ? A_STOP : A_ONCE; break;
            case STOP: a = b == B_REC ? A_REC : b == B_PLAY ? A_PLAY : A_ONCE; break;
        }
        if (a == A_NONE) return;
        if (a == arm) { arm = A_NONE; recWait = 0; return; }
        arm = a;
        if (a == A_REC && tempoBeat > 0.f) {
            int late = (int)std::min(0.08f * sr, 0.125f * tempoBeat);
            int k = sinceBeat <= late ? countIn : countIn + 1;
            int g = locked ? std::max(1, gridBeats) : 1;
            while ((gIdx + k) % g) k++;
            if (k == 0) fire(sinceBeat); else recWait = k;
            return;
        }
        if (!locked) { fire(0); return; }
        int late = (int)std::min(0.08f * sr, 0.125f * curBeat);
        if (sinceGrid <= late) fire(sinceGrid);
    }

    void fire(int off) {
        int a = arm;
        arm = A_NONE; recWait = 0;
        switch (a) {
            case A_REC: {
                const bool keep = len > 0;
                if (keep) {
                    uResume = resumeOld;
                    uLen = 0; uBeats = uLoopBeats = uPlayLen = uLayers = 0; uBeatLen = 0.0;
                    const int n = swaps;
                    swapTake(); swaps = n;
                }
                resumeOld = false; uTake = keep;
                st = REC; len = recTarget = 0; layers = 1; undoOk = keep; undone = false;
                std::fill(peak, peak + kPeaks, 0.f);
                pos = std::min(off, cap);

                int got = std::min(pos, preCap);
                for (int i = 0; i < pos; i++) {
                    int back = pos - i;
                    if (back > got) { l[i] = r[i] = 0.f; continue; }
                    int j = ((preW - back) % preCap + preCap) % preCap;
                    l[i] = pl[j]; r[i] = pr[j];
                }
                beats = loopBeats = playLen = recCount = 0; beatLen = 0.0; closeOnce = false;

                closeBeatsN = 0;
                if (!locked && recBeats > 0 && tempoBeat > 0.f) {
                    recTarget = std::min(cap, (int)std::lround(recBeats * tempoBeat));
                    closeBeatsN = recBeats;
                }
                break;
            }
            case A_CLOSE: case A_CLOSE_ONCE: {
                if (st != REC) break;

                if (!locked) { close(tempoBeat, a == A_CLOSE_ONCE ? ONCE : PLAY); break; }
                int n = pos - off;
                if (n < 0.5f * curBeat) { arm = a; break; }
                closeBeats(n);
                pos = off;
                if (a == A_CLOSE_ONCE) st = ONCE;
                break;
            }
            case A_PLAY: case A_ONCE: case A_DUB:
                if (len <= 0) break;
                pos = off; beatIdx = 0; xf = 0;
                if (a == A_DUB) startDub();
                else st = a == A_PLAY ? PLAY : ONCE;
                break;
            case A_STOP: if (playing()) st = STOP; break;
        }
    }

    void setLoopBeats(int n, int sub = 0) {
        if (beats <= 0 || st == REC) return;
        int b = sub > 0 ? 1 : n <= 0 ? beats : std::min(n, beats);
        if (b == loopBeats && sub == loopSub) return;
        loopBeats = b; loopSub = sub;
        playLen = std::max(1, std::min(len, (int)std::llround(b * beatLen / (1 << sub))));
        if (beatIdx >= b) {
            int nb = beatIdx % b;
            int np = pos - (int)std::llround((beatIdx - nb) * beatLen);
            beatIdx = nb;
            jump(((np % playLen) + playLen) % playLen);
        } else if (pos >= playLen) jump(pos % playLen);
    }

    void process(float inL, float inR, float& oL, float& oR) {
        oL = oR = 0.f;
        if (st != REC) { pl[preW] = inL; pr[preW] = inR; if (++preW >= preCap) preW = 0; }
        if (st == REC) {
            if (pos < cap) { l[pos] = inL; r[pos] = inR; pos++; }
            if (recTarget && pos >= recTarget) closeAt(recTarget);
            else if (pos >= cap) {
                int n = locked ? (int)(std::floor(cap / curBeat) * curBeat) : 0;
                arm = A_NONE;
                if (n > 0) closeBeats(n); else closeAt(cap);
            }
            return;
        }
        gain += ((playing() ? 1.f : 0.f) - gain) * (1.f - std::exp(-1.f / (0.004f * sr)));
        int L = playLen > 0 ? std::min(playLen, len) : len;
        if (L <= 0 || (!playing() && gain < 1e-4f)) return;
        if (pos >= L) pos = 0;
        if (seamAt < seamF) {
            if (pos == seamAt && playing()) {
                float g = (float)pos / seamF;
                l[pos] = l[pos] * g + inL * (1.f - g); r[pos] = r[pos] * g + inR * (1.f - g);
                seamAt++;
            } else seamAt = seamF;
        }
        float a = l[pos], b = r[pos];
        if (xf > 0) {
            if (xfPos >= len) xfPos = 0;
            float g = (float)xf / kXf;
            a += (l[xfPos] - a) * g; b += (r[xfPos] - b) * g;
            xfPos++; xf--;
        }
        if (replace) {
            dubMix = st == DUB ? std::min(1.f, dubMix + 1.f / (0.003f * sr)) : std::max(0.f, dubMix - 1.f / (0.003f * sr));
            a *= 1.f - dubMix; b *= 1.f - dubMix;
        }
        oL = a * gain; oR = b * gain;
        if (replace && dubMix > 0.f) {
            l[pos] += (inL - l[pos]) * dubMix; r[pos] += (inR - r[pos]) * dubMix;
            int k = (int)((int64_t)pos * kPeaks / len);

            if (st == DUB && (pos == 0 || (int)((int64_t)(pos - 1) * kPeaks / len) != k)) peak[k] = 0.f;
            peak[k] = std::max(peak[k], std::max(std::fabs(l[pos]), std::fabs(r[pos])));
        } else if (st == DUB) {
            l[pos] += inL; r[pos] += inR;
            int k = (int)((int64_t)pos * kPeaks / len);
            peak[k] = std::max(peak[k], std::max(std::fabs(l[pos]), std::fabs(r[pos])));
        }
        if (++pos >= L) {
            if (L < len && xf == 0) jump(0);
            else pos = 0;
            if (arm == A_DUB && (st == ONCE || !(locked && beats > 0))) { arm = A_NONE; startDub(); }
            else if (st == ONCE) st = STOP;
        }
        if (!locked && beatLen > 0.0) beatIdx = (int)(pos / beatLen);
    }
};

}
