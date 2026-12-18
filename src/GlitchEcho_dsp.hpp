#pragma once
// GLITCH-ECHO's sound engine (Nov 12 2026, docs/glitch_echo.md). No Rack headers: tools/glitch_echo_test.sh renders it
// offline. Stereo, tempo-locked: one GLITCH move at a time on the live input (beat repeat 1/16 / 1/32 / 1/64, reverse,
// pitch-ramp repeats, tape stop, gate chop), then CRUSH (bits + sample-rate) and SWEEP (LP / HP glide) that stack on any
// move, then the ECHO module's echo engines (Echo_dsp.hpp) with FREEZE.
//
// Timing: the caller passes the song position in 16ths (pos16, rising smoothly between clock ticks) and the length of a
// 16th in samples. A move asked for now starts on the next boundary of its own division and ends on a repeat boundary
// after it is let go. No clicks: every repeat seam blends into the audio just before the slice (which flows into the
// slice's start), a reverse seam into the audio just after it, and every start / stop is a short crossfade with the dry.
#include "Echo_dsp.hpp"
#include <cmath>
#include <cstdint>
#include <algorithm>

namespace {
namespace ge {

enum Move { MV_NONE, MV_ROLL16, MV_ROLL32, MV_ROLL64, MV_REVERSE, MV_PITCH, MV_TAPESTOP, MV_GATE, MV_NUM };
static const char* const kMoveName[MV_NUM] = {"-", "ROLL 1/16", "ROLL 1/32", "ROLL 1/64", "REVERSE", "PITCH DOWN", "TAPE STOP", "GATE"};
// the move's division in 16ths (its start grid; for repeats also the slice)
static float moveDiv(int mv, float gateDiv) {
    switch (mv) {
        case MV_ROLL16: return 1.f;
        case MV_ROLL32: return 0.5f;
        case MV_ROLL64: return 0.25f;
        case MV_REVERSE: return 2.f;    // an 8th backwards
        case MV_PITCH: return 1.f;      // 1/16 repeats falling in pitch
        case MV_TAPESTOP: return 1.f;
        case MV_GATE: return gateDiv;
        default: return 1.f;
    }
}
// ECHO TIME's steps, in beats
static const int kEchoSteps = 8;
static const float kEchoBeats[kEchoSteps] = {0.25f, 1.f / 3.f, 0.5f, 2.f / 3.f, 0.75f, 1.f, 1.5f, 2.f};
static const char* const kEchoName[kEchoSteps] = {"1/16", "1/8T", "1/8", "1/4T", "1/8D", "1/4", "1/4D", "1/2"};
// GATE's chop sizes, in 16ths
static const int kGateSteps = 4;
static const float kGateDiv[kGateSteps] = {2.f, 1.f, 0.5f, 0.25f};
static const char* const kGateName[kGateSteps] = {"1/8", "1/16", "1/32", "1/64"};

struct Params {
    int move = MV_NONE;        // the move held now (pads / AUTO / gates, highest wins)
    bool crush = false, sweep = false, freeze = false;
    float amount = 0.85f;      // glitch wet while a move plays
    float pitch = -12.f;       // PITCH DOWN's target, semitones (-24..+24)
    float bits = 0.5f;         // 0 = 16 bit .. 1 = 4 bit
    float rate = 0.4f;         // 0 = no downsampling .. 1 = 32x
    float sweepTo = 0.25f;     // < 0.5 low-pass (0 = 200 Hz), > 0.5 high-pass (1 = 7.7 kHz)
    int gateStep = 1;          // kGateDiv index
    int echoStep = 4;          // kEchoBeats index (1/8 dotted)
    int echoType = 8;          // EchoType (ping-pong)
    float fb = 0.48f, tone = 0.5f, echoMix = 0.3f;
    int scaleMask = 0xFFF;     // pitch steps snap to these pitch classes above the key (bit 0 = the key)
};

struct Svf {   // TPT state-variable filter
    float ic1 = 0.f, ic2 = 0.f;
    void run(float x, float g, float k, float& lp, float& hp) {
        float a1 = 1.f / (1.f + g * (g + k)), v3 = x - ic2;
        float v1 = a1 * ic1 + g * a1 * v3, v2 = ic2 + g * v1;
        ic1 = 2.f * v1 - ic1; ic2 = 2.f * v2 - ic2;
        lp = v2; hp = x - k * v1 - v2;
    }
};

struct Engine {
    float sr = 48000.f;
    ZeroBuf hist[2];           // the live input, always recording (a power-of-two ring)
    size_t mask = 0, w = 0;    // w = the next slot written (total samples so far, wrapped by mask)
    uint64_t now = 0;          // samples since init
    EchoEngine echo;
    float freezeSm = 0.f;

    // the playing move
    int cur = MV_NONE, pending = MV_NONE;
    bool releasing = false;    // let go: stop at the next repeat boundary
    uint64_t t0 = 0;           // the slice start (absolute sample)
    double ph = 0.0;           // read position inside the slice (source samples)
    float L = 0.f;             // slice length (source samples)
    float elapsed = 0.f;       // samples since the move started
    float fxG = 0.f, fxTarget = 0.f;   // the glitch's share (crossfades with the dry)
    float fadeIn = 0.005f, fadeOut = 0.008f;
    float lastPos16 = -1.f;
    float tsRate = 1.f;        // TAPE STOP's playback speed
    float gatePh = 0.f;
    // crush + sweep
    float crushG = 0.f, holdL = 0.f, holdR = 0.f, holdPh = 0.f;
    float sweepAmt = 0.f;      // 0 open .. 1 at the target
    Svf svf[2];
    // the last output, for the display
    float peak = 0.f;

    void init(float sampleRate) {
        sr = sampleRate;
        size_t n = 1;
        while (n < (size_t) (sr * 6.f)) n <<= 1;   // 6 s: a 1/8 at 20 BPM, with room for the seams
        for (int c = 0; c < 2; c++) hist[c].zeros(n);
        mask = n - 1; w = 0; now = 0;
        echo.init(sr);
        cur = pending = MV_NONE; fxG = fxTarget = 0.f; releasing = false;
        svf[0] = svf[1] = Svf();
    }
    float at(int c, double abs) const {   // the history at an absolute (fractional) sample, linear
        double f = std::floor(abs);
        size_t i = (size_t) (int64_t) f;
        float a = hist[c][i & mask], b = hist[c][(i + 1) & mask];
        float u = (float) (abs - f);
        return a + (b - a) * u;
    }
    // where a move reads at slice position p (may be negative or past L: the seam partners)
    double readPos(double p) const {
        if (cur == MV_REVERSE) return (double) t0 - 1.0 - p;
        return (double) t0 + p;
    }
    static float pcSnap(float semis, int mask) {   // nearest scale step at or below (a falling ramp lands in key)
        if (mask == 0xFFF || mask == 0) return std::round(semis);
        int s = (int) std::floor(semis);
        for (int k = 0; k < 12; k++, s--) if (mask >> (((s % 12) + 12) % 12) & 1) return (float) s;
        return std::round(semis);
    }

    // one stereo sample. pos16: song position in 16ths; s16: samples per 16th
    void process(float inL, float inR, const Params& P, float pos16, float s16, float& outL, float& outR) {
        const float dt = 1.f / sr;
        hist[0][w] = inL; hist[1][w] = inR;
        uint64_t nowAbs = now;
        w = (w + 1) & mask; now++;
        s16 = std::max(8.f, s16);

        // ---- move changes: a new one waits for its grid boundary; a let-go one finishes its repeat ----
        if (P.move != cur && P.move != MV_NONE) pending = P.move;
        if (P.move == MV_NONE) pending = MV_NONE;
        if (cur != MV_NONE && P.move != cur) releasing = true;
        if (cur != MV_NONE && P.move == cur) releasing = false;
        float gateDiv = kGateDiv[std::max(0, std::min(kGateSteps - 1, P.gateStep))];
        auto crossed = [&](float div) {
            if (lastPos16 < 0.f) return false;
            return std::floor(pos16 / div) != std::floor(lastPos16 / div);
        };
        bool startNow = pending != MV_NONE && (cur == MV_NONE || fxG < 0.001f) && crossed(moveDiv(pending, gateDiv));
        if (startNow) {
            cur = pending; pending = MV_NONE; releasing = false;
            t0 = nowAbs; ph = 0.0; elapsed = 0.f; tsRate = 1.f; gatePh = 0.f;
            L = std::max(16.f, moveDiv(cur, gateDiv) * s16);
            fxTarget = 1.f;
        }

        // ---- the glitch (fx) signal ----
        float fx[2] = {inL, inR};
        if (cur != MV_NONE) {
            elapsed += 1.f;
            float seam = std::min(0.004f * sr, 0.25f * L);   // 4 ms, at most a quarter of the slice
            if (cur == MV_ROLL16 || cur == MV_ROLL32 || cur == MV_ROLL64 || cur == MV_REVERSE || cur == MV_PITCH) {
                double rate = 1.0;
                if (cur == MV_PITCH) {   // the ramp reaches PITCH over a beat, in scale steps
                    float k = std::min(1.f, elapsed / (4.f * s16));
                    rate = std::pow(2.0, pcSnap(P.pitch * k, P.scaleMask) / 12.0);
                }
                // the first pass of a repeat plays the live audio as it is captured; a reverse reads back from t0
                for (int c = 0; c < 2; c++) {
                    double rp = std::min(readPos(ph), (double) nowAbs);   // (a rising pitch can't read ahead of the input)
                    float y = at(c, rp);
                    if (ph > L - seam) {   // the seam: blend into the audio that flows into the slice's start
                        float a = (float) ((ph - (L - seam)) / seam);
                        a = a * a * (3.f - 2.f * a);
                        y += (at(c, readPos(ph - L)) - y) * a;
                    }
                    fx[c] = y;
                }
                ph += rate;
                if (ph >= L) {
                    ph -= L;
                    if (releasing) fxTarget = 0.f;   // let go: back to the dry on the repeat boundary
                }
            }
            else if (cur == MV_TAPESTOP) {   // the speed falls to 0 over half a beat (squared: a motor slowing)
                float T = 2.f * s16;
                float k = std::max(0.f, 1.f - elapsed / T);
                tsRate = k * k;
                for (int c = 0; c < 2; c++) fx[c] = at(c, (double) t0 + ph) * std::sqrt(tsRate);
                ph += tsRate;
                if (releasing) fxTarget = 0.f;
            }
            else if (cur == MV_GATE) {   // chop on the grid, half on half off, 2 ms edges
                float div = gateDiv;
                float u = std::fmod(pos16 / div, 1.f);
                float edge = std::min(0.25f, 0.002f * sr / (div * s16));
                float g = u < 0.5f ? std::min(1.f, u / edge) : std::max(0.f, 1.f - (u - 0.5f) / edge);
                g = std::min(g, u > 1.f - edge ? (1.f - u) / edge : 1.f);
                fx[0] = inL * g; fx[1] = inR * g;
                if (releasing) fxTarget = 0.f;
            }
        }
        float rateIn = dt / (fxTarget > fxG ? fadeIn : fadeOut);
        fxG += (fxTarget - fxG) * std::min(1.f, rateIn * 3.f);
        if (fxTarget == 0.f && fxG < 1e-4f) { fxG = 0.f; cur = MV_NONE; releasing = false; }
        float wet = fxG * P.amount;
        float y[2] = {inL + (fx[0] - inL) * wet, inR + (fx[1] - inR) * wet};

        // ---- CRUSH: bits + sample-and-hold, faded in / out over 5 ms ----
        crushG += ((P.crush ? 1.f : 0.f) - crushG) * std::min(1.f, dt / 0.005f);
        if (crushG > 1e-4f) {
            float factor = 1.f + 31.f * P.rate * P.rate;   // 1x .. 32x
            holdPh += 1.f;
            if (holdPh >= factor) { holdPh -= factor; holdL = y[0]; holdR = y[1]; }
            float bits = 16.f - 12.f * P.bits;
            float q = std::pow(2.f, bits - 1.f);
            float cl = std::round(holdL * 0.2f * q) / q * 5.f, cr = std::round(holdR * 0.2f * q) / q * 5.f;   // +-5 V full scale
            y[0] += (cl - y[0]) * crushG; y[1] += (cr - y[1]) * crushG;
        }
        else { holdL = y[0]; holdR = y[1]; holdPh = 0.f; }

        // ---- SWEEP: glide to the target over a beat, back open over a quarter beat ----
        float tSweep = P.sweep ? 4.f * s16 * dt : s16 * dt;
        sweepAmt += ((P.sweep ? 1.f : 0.f) - sweepAmt) * std::min(1.f, dt / std::max(1e-3f, tSweep * 0.35f));
        {   // the filter always runs (so it never starts from silence) and is blended in as the sweep opens up from 0
            bool hp = P.sweepTo > 0.5f;
            float target = hp ? 20.f * std::pow(2.f, 8.6f * (P.sweepTo - 0.5f) * 2.f) : 200.f * std::pow(2.f, 6.6f * P.sweepTo * 2.f);
            float open = hp ? 20.f : 20000.f;
            float fc = open * std::pow(target / open, sweepAmt);
            fc = std::min(fc, 0.45f * sr);
            float g = std::tan(3.14159265f * fc / sr), k = 1.f / 0.85f;   // a touch of resonance
            float mix = std::min(1.f, sweepAmt * 8.f);
            mix = mix * mix * (3.f - 2.f * mix);
            for (int c = 0; c < 2; c++) {
                float lp, hpo;
                svf[c].run(y[c], g, k, lp, hpo);
                y[c] += ((hp ? hpo : lp) - y[c]) * mix;
            }
        }

        // ---- ECHO (the ECHO module's engines), FREEZE faded 15 ms in / 40 ms out ----
        freezeSm += ((P.freeze ? 1.f : 0.f) - freezeSm) * std::min(1.f, dt / (P.freeze ? 0.015f : 0.04f));
        EchoParams ep;
        ep.type = std::max(0, std::min(ET_NUM - 1, P.echoType));
        ep.time = kEchoBeats[std::max(0, std::min(kEchoSteps - 1, P.echoStep))] * 4.f * s16 * dt;
        ep.fb = std::min(0.95f, P.fb); ep.tone = P.tone; ep.freeze = freezeSm;
        float eL = 0.f, eR = 0.f;
        // the echo runs on the internal +-1 = +-5 V scale; in it goes at that scale, out it comes back to volts
        echo.process(y[0] * 0.2f, y[1] * 0.2f, ep, sr, eL, eR);
        float em = std::max(P.echoMix, 0.8f * freezeSm);   // FREEZE is heard even with ECHO MIX down
        outL = y[0] + em * eL * 5.f;
        outR = y[1] + em * eR * 5.f;
        if (!std::isfinite(outL) || !std::isfinite(outR)) { outL = outR = 0.f; init(sr); }
        peak = std::max(peak * 0.9995f, std::max(std::fabs(outL), std::fabs(outR)));
        lastPos16 = pos16;
    }
};

}  // namespace ge
}  // namespace
