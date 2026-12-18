#pragma once
// GRIT engine (Nov 12 2026, docs/grit.md; paid NoiZee ToyZ, MTX FX + Loop set). No Rack headers, so
// tools/grit_test.sh can check it offline.
//
// A 3-band saturator aimed at the 200 Hz - 2 kHz "grit" band (measured: RANDROYD's industrial / hardcore / chill rolls
// lacked it next to real records). The signal splits into LOW / MID / HIGH with Linkwitz-Riley 4th-order crossovers
// (LOW X 40-600 Hz, HIGH X 0.8-8 kHz; the low band gets the matching allpass, so with every drive at 0 the three bands
// add back to the input's exact level at every frequency). The filters are state-variable (TPT) ones, so the crossovers
// can move while sound plays without clicks. Each band has its own drive into one shaper whose STYLE morphs
//   0    TAPE   a soft sigmoid with a little asymmetry (even harmonics), head bump + top-end softening
//   0.5  DRIVE  the most asymmetry, the knee firmer
//   1    CLIP   hard clipping (odd harmonics, hardcore / gabber)
// The shaper is antiderivative anti-aliased (ADAA, first order) and MID + HIGH run at 2x (halfband up / down), so a
// hard-clipped top doesn't fold back into the mids. LOW at 0 leaves the sub untouched (the band passes dry).
// WOBBLE = tape wow + flutter (a gently modulated short delay), TONE = tilt round 800 Hz, MIX = dry / wet,
// AUTO GAIN = the wet follows the input's loudness (300 ms; -12..+6 dB), so DRIVE adds grit, not level. A soft safety
// limit keeps the output under 11 V. Levels are Rack volts (+-5 V = full scale for the shaper).
// Latency: 19 samples (the halfbands; dry is delayed to match) + WOBBLE's delay line (0.25 ms at WOBBLE 0).
#include <cmath>
#include <cstdint>
#include <algorithm>
#include <vector>

namespace grit {

static const float kPi = 3.14159265358979f;

struct Params {
    float style = 0.3f;    // 0 tape .. 0.5 drive .. 1 clip
    float low = 0.f;       // band drives 0..1 (0 = that band passes dry)
    float mid = 0.5f;
    float high = 0.15f;
    float xLow = 200.f;    // crossovers, Hz
    float xHigh = 2000.f;
    float wobble = 0.f;    // 0..1 tape wow / flutter
    float tone = 0.f;      // -1 dark .. +1 bright
    float mix = 1.f;       // 0 dry .. 1 wet
    float outDb = 0.f;     // output trim
    bool autoGain = true;
};

// TPT state-variable filter (Zavalishin / Cytomic): safe to retune every sample
struct Svf {
    float ic1 = 0.f, ic2 = 0.f;
    float lp = 0.f, bp = 0.f, hp = 0.f;
    void process(float x, float a1, float a2, float a3, float k) {
        float v3 = x - ic2;
        float v1 = a1 * ic1 + a2 * v3;
        float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.f * v1 - ic1;
        ic2 = 2.f * v2 - ic2;
        lp = v2; bp = v1; hp = x - k * v1 - v2;
    }
};
struct SvfCoef {
    float a1 = 1, a2 = 0, a3 = 0, k = 1.41421356f;
    void set(float f, float sr, float kk) {
        float g = std::tan(kPi * std::min(f, 0.45f * sr) / sr);
        k = kk; a1 = 1.f / (1.f + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
};

// The shaper: (1-c) * soft(x + b) + c * clip(x + b), minus its value at b. ADAA1 over its antiderivative.
struct Shaper {
    float xPrev = 0.f, Fprev = 0.f, cPrev = -1.f, bPrev = 0.f;
    bool primed = false;              // Fprev = F at the last input (reused: one antiderivative per sample, not two)
    // soft part: the algebraic sigmoid x / sqrt(1 + x^2) (tape-like, rounder than tanh), antiderivative sqrt(1 + x^2) - 1
    // written x^2 / (sqrt(1 + x^2) + 1) so small inputs keep their precision. One sqrt, no exp / log: cheap.
    static float softF(float x) { float x2 = x * x; return x2 / (std::sqrt(1.f + x2) + 1.f); }
    static float soft(float x) { return x / std::sqrt(1.f + x * x); }
    static float clipF(float x) { float a = std::fabs(x); return a <= 1.f ? 0.5f * x * x : a - 0.5f; }
    static float clip(float x) { return std::max(-1.f, std::min(1.f, x)); }
    static float F(float x, float c) { return (1.f - c) * softF(x) + c * clipF(x); }
    static float f(float x, float c) { return (1.f - c) * soft(x) + c * clip(x); }
    // x already scaled (1 = full scale), c clip share, b bias, f0 = f(b, c)
    float process(float x, float c, float b, float f0) {
        float u = x + b, up = xPrev + b, d = u - up, y;
        // the shape moved (STYLE): F at the last input must be worked out again with today's shape, or the ADAA jumps
        if (!primed || c != cPrev || b != bPrev) { Fprev = F(up, c); primed = true; cPrev = c; bPrev = b; }
        float Fu = F(u, c);
        if (std::fabs(d) > 1e-4f) y = (Fu - Fprev) / d;
        else y = f(0.5f * (u + up), c);
        xPrev = x; Fprev = Fu;
        return y - f0;
    }
};

// 2x oversampling for the MID and HIGH shapers: a 39-tap linear-phase halfband (Blackman-windowed sinc). Up then down
// = 38 samples at 2x = 19 samples at the base rate; the low band and the dry are delayed to match.
static const int kHbTaps = 39, kHbLat = 19;
struct Halfband {
    float h[kHbTaps];
    Halfband() {
        const double PI = 3.14159265358979;
        int M = kHbTaps - 1;
        double s = 0;
        for (int i = 0; i < kHbTaps; i++) {
            double n = i - M / 2.0;
            double sinc = n == 0 ? 0.5 : std::sin(PI * n * 0.5) / (PI * n);
            double w = 0.42 - 0.5 * std::cos(2 * PI * i / M) + 0.08 * std::cos(4 * PI * i / M);
            h[i] = (float) (sinc * w); s += h[i];
        }
        for (int i = 0; i < kHbTaps; i++) h[i] = (float) (h[i] / s);
    }
};
static const Halfband& hb() { static Halfband H; return H; }
struct FirLine {   // the last kHbTaps samples at 2x (doubled buffer: one straight run for the dot product)
    float z[kHbTaps * 2];
    int p = 0;
    FirLine() { for (int i = 0; i < kHbTaps * 2; i++) z[i] = 0.f; }
    void push(float x) { p = (p + kHbTaps - 1) % kHbTaps; z[p] = x; z[p + kHbTaps] = x; }
    float dot() const { const float* h = hb().h; const float* q = z + p; float s = 0.f; for (int i = 0; i < kHbTaps; i++) s += h[i] * q[i]; return s; }
};
struct Delay {     // kHbLat samples at the base rate
    float z[kHbLat + 1];
    int p = 0;
    Delay() { for (int i = 0; i <= kHbLat; i++) z[i] = 0.f; }
    float process(float x) { z[p] = x; p = (p + 1) % (kHbLat + 1); return z[p]; }
};

struct Engine {
    float sr = 48000.f;
    // per channel: low = LP.LP at LOW X then AP at HIGH X; rest = HP.HP at LOW X; mid = LP.LP of rest, high = HP.HP of rest
    Svf lo1[2], lo2[2], re1[2], re2[2], md1[2], md2[2], hi1[2], hi2[2], ap[2], bump[2];
    SvfCoef cL, cH, cB;
    Shaper sh[2];                    // LOW at the base rate
    Shaper sh2[2][2];                // MID, HIGH at 2x
    FirLine upM[2], upH[2], dn[2];
    Delay loDly[2], dryDly[2];
    float soft[2] = {0, 0};          // tape top-end softening (one pole)
    float tlo[2] = {0, 0};           // tone tilt split
    float dcX[2] = {0, 0}, dcY[2] = {0, 0};
    // smoothed controls
    bool fresh = true;
    float sStyle = 0, sLow = 0, sMid = 0, sHigh = 0, sWob = 0, sWobBase = 0, sTone = 0, sMix = 0, sOut = 0, sXL = 0, sXH = 0;
    int coefCount = 0;
    bool primedV = false;
    float kA = 0, kAx = 0, kAw = 0, kAg = 0, kAgS = 0, kT = 0, kDc = 0;   // per-sample smoothing / filter constants
    // block-rate values (worked out every 8 samples) glide sample by sample to their new targets: no zipper steps
    enum { V_G0, V_G1, V_G2, V_MK0, V_MK1, V_MK2, V_W0, V_W1, V_W2, V_C, V_BIAS, V_F0, V_TAPE, V_BUMP, V_SOFT, V_OG, V_N };
    float cur[V_N] = {}, stp[V_N] = {};
    // auto gain
    float msIn = 0.f, msOut = 0.f, ag = 1.f;
    // wobble
    std::vector<float> buf[2];
    int wpos = 0;
    double wowPh = 0, flutPh = 0;
    float drift = 0.f, driftT = 0.f, driftTimer = 0.f;
    uint32_t rng = 0x51f15eedu;
    // meters (display): how hard each band is driven, 0..1
    float meter[3] = {0, 0, 0};

    float rnd01() { rng = rng * 1664525u + 1013904223u; return (rng >> 8) * (1.f / 16777216.f); }

    void init(float sampleRate) {
        sr = sampleRate;
        for (int c = 0; c < 2; c++) {
            lo1[c] = lo2[c] = re1[c] = re2[c] = md1[c] = md2[c] = hi1[c] = hi2[c] = ap[c] = bump[c] = Svf();
            sh[c] = Shaper(); sh2[c][0] = sh2[c][1] = Shaper();
            upM[c] = FirLine(); upH[c] = FirLine(); dn[c] = FirLine(); loDly[c] = Delay(); dryDly[c] = Delay();
            soft[c] = tlo[c] = dcX[c] = dcY[c] = 0.f;
            buf[c].assign((size_t) (sr * 0.02f) + 8, 0.f);   // 20 ms
        }
        wpos = 0; fresh = true; msIn = msOut = 0.f; ag = 1.f; coefCount = 0; primedV = false;
        kA = 1.f - std::exp(-1.f / (0.025f * sr));     // sound knobs 25 ms
        kAx = 1.f - std::exp(-8.f / (0.04f * sr));     // crossovers 40 ms (updated every 8 samples)
        kAw = 1.f - std::exp(-1.f / (0.25f * sr));     // WOBBLE's delay 250 ms
        kAg = 1.f - std::exp(-1.f / (0.3f * sr));      // auto gain loudness 300 ms
        kAgS = 1.f - std::exp(-1.f / (0.08f * sr));    // auto gain glide 80 ms
        kT = 1.f - std::exp(-2.f * kPi * 800.f / sr);  // tone split 800 Hz
        kDc = 1.f - 2.f * kPi * 4.f / sr;              // DC block 4 Hz
    }

    // band drive 0..1 -> input gain for the shaper (1 = full scale): +0..+30 dB on top of a -6 dB start
    static float bandGain(float k) { return 0.5f * std::pow(10.f, 1.5f * k); }

    void process(float inL, float inR, const Params& p, float& outL, float& outR) {
        float xl = std::max(40.f, std::min(p.xLow, 600.f));
        float xh = std::max(std::max(xl * 2.5f, 800.f), std::min(p.xHigh, 8000.f));
        if (fresh) {
            sStyle = p.style; sLow = p.low; sMid = p.mid; sHigh = p.high; sWob = sWobBase = p.wobble; sTone = p.tone; sMix = p.mix;
            sOut = p.outDb; sXL = xl; sXH = xh; fresh = false; coefCount = 0;
        }
        // smoothing (constants from init): 25 ms for the sound knobs, 40 ms for the crossovers, 250 ms for WOBBLE's delay
        const float a = kA;
        sStyle += (p.style - sStyle) * a; sLow += (p.low - sLow) * a; sMid += (p.mid - sMid) * a; sHigh += (p.high - sHigh) * a;
        sWob += (p.wobble - sWob) * a; sWobBase += (p.wobble - sWobBase) * kAw; sTone += (p.tone - sTone) * a;
        sMix += (p.mix - sMix) * a; sOut += (p.outDb - sOut) * a;
        float drives[3] = {sLow, sMid, sHigh};
        if ((coefCount++ & 7) == 0) {   // everything slow, every 8 samples (the SVFs take retuning without clicks)
            sXL *= std::pow(xl / sXL, kAx); sXH *= std::pow(xh / sXH, kAx);
            cL.set(sXL, sr, 1.41421356f);
            cH.set(sXH, sr, 1.41421356f);
            cB.set(90.f, sr, 1.2f);
            // style -> clip share, bias, tape character
            float st = std::max(0.f, std::min(1.f, sStyle));
            float cc = st <= 0.45f ? 0.f : std::min(1.f, (st - 0.45f) / 0.55f);
            cc = cc * cc * (3.f - 2.f * cc);
            float tg[V_N];
            tg[V_C] = cc;
            tg[V_BIAS] = 0.06f + 0.22f * std::sin(kPi * std::min(1.f, st / 0.9f)) * (1.f - 0.6f * cc);   // most asymmetric mid-style
            tg[V_F0] = Shaper::f(tg[V_BIAS], cc);
            tg[V_TAPE] = std::max(0.f, 1.f - st / 0.45f);
            for (int b = 0; b < 3; b++) {
                tg[V_G0 + b] = bandGain(drives[b]);
                tg[V_W0 + b] = drives[b] < 1e-4f ? 0.f : std::min(1.f, drives[b] * 12.f);   // ~0 -> the band passes dry; fully shaped by 0.083
                tg[V_MK0 + b] = std::pow(tg[V_G0 + b] / 0.5f, b == 1 ? 0.3f : 0.15f);   // the mid keeps more of its drive: it comes forward
            }
            tg[V_BUMP] = std::pow(10.f, 2.5f * tg[V_TAPE] * std::max(sMid, sLow) / 20.f) - 1.f;   // head bump: up to +2.5 dB at 90 Hz
            tg[V_SOFT] = 1.f - std::exp(-2.f * kPi * (16000.f - 7000.f * tg[V_TAPE] * sMid) / sr);
            tg[V_OG] = std::pow(10.f, sOut / 20.f);
            for (int i = 0; i < V_N; i++) {
                if (primedV) stp[i] = (tg[i] - cur[i]) * 0.125f;
                else { cur[i] = tg[i]; stp[i] = 0.f; }
            }
            primedV = true;
        }
        for (int i = 0; i < V_N; i++) cur[i] += stp[i];
        const float* g = cur + V_G0; const float* mk = cur + V_MK0; const float* wet = cur + V_W0;
        const float cClip = cur[V_C], bias = cur[V_BIAS], f0 = cur[V_F0], tape = cur[V_TAPE], bumpG = cur[V_BUMP], softA = cur[V_SOFT], og = cur[V_OG];
        const float c = cClip, tA = kT, dcA = kDc;

        float in[2] = {inL, inR}, out[2], wetS[2];
        float sat[3] = {0, 0, 0};
        for (int ch = 0; ch < 2; ch++) {
            float x = in[ch];
            lo1[ch].process(x, cL.a1, cL.a2, cL.a3, cL.k);
            lo2[ch].process(lo1[ch].lp, cL.a1, cL.a2, cL.a3, cL.k);
            re1[ch].process(x, cL.a1, cL.a2, cL.a3, cL.k);
            re2[ch].process(re1[ch].hp, cL.a1, cL.a2, cL.a3, cL.k);
            ap[ch].process(lo2[ch].lp, cH.a1, cH.a2, cH.a3, cH.k);
            float lo = lo2[ch].lp - 2.f * cH.k * ap[ch].bp;           // allpass at HIGH X (keeps the bands in phase)
            float rest = re2[ch].hp;
            md1[ch].process(rest, cH.a1, cH.a2, cH.a3, cH.k);
            md2[ch].process(md1[ch].lp, cH.a1, cH.a2, cH.a3, cH.k);
            hi1[ch].process(rest, cH.a1, cH.a2, cH.a3, cH.k);
            hi2[ch].process(hi1[ch].hp, cH.a1, cH.a2, cH.a3, cH.k);
            float md = md2[ch].lp, hi = hi2[ch].hp;
            float bands[3] = {lo, md, hi};
            for (int b = 0; b < 3; b++) { float xs = std::fabs(bands[b] * 0.2f * g[b]); sat[b] += xs > 0.6f ? 1.f : xs / 0.6f; }
            // LOW at the base rate (its harmonics stay low), delayed to line up with the oversampled bands
            float y = loDly[ch].process(shapeBand(sh[ch], lo, g[0], mk[0], wet[0], c, bias, f0));
            // MID + HIGH at 2x: zero-stuff + halfband up, shape, sum, halfband down
            float mh = 0.f;
            for (int k = 0; k < 2; k++) {
                upM[ch].push(k == 0 ? 2.f * md : 0.f);
                upH[ch].push(k == 0 ? 2.f * hi : 0.f);
                float m2 = upM[ch].dot(), h2 = upH[ch].dot();
                dn[ch].push(shapeBand(sh2[ch][0], m2, g[1], mk[1], wet[1], c, bias, f0) + shapeBand(sh2[ch][1], h2, g[2], mk[2], wet[2], c, bias, f0));
                if (k == 1) mh = dn[ch].dot();
            }
            y += mh;
            // DC block (the asymmetry leaves some)
            float d = y - dcX[ch] + dcA * dcY[ch];
            dcX[ch] = y; dcY[ch] = d; y = d;
            // tape: head bump (low shelf as y + gain x low-pass) + softer top, faded in with the tape share
            bump[ch].process(y, cB.a1, cB.a2, cB.a3, cB.k);
            y += bumpG * bump[ch].lp;
            soft[ch] += (y - soft[ch]) * softA;
            y += (soft[ch] - y) * tape;
            // tone tilt
            tlo[ch] += (y - tlo[ch]) * tA;
            float hiP = y - tlo[ch];
            y = y + sTone * 0.5f * (hiP - tlo[ch]);
            wetS[ch] = y;
        }
        for (int b = 0; b < 3; b++) meter[b] += (sat[b] * 0.5f * (drives[b] > 0.f ? 1.f : 0.f) - meter[b]) * 0.0005f;

        // auto gain: the wet's loudness follows the input's (300 ms), -12..+6 dB
        float agA = kAg;
        msIn += ((inL * inL + inR * inR) * 0.5f - msIn) * agA;
        msOut += ((wetS[0] * wetS[0] + wetS[1] * wetS[1]) * 0.5f - msOut) * agA;
        float target = 1.f;
        if (p.autoGain && msIn > 1e-6f && msOut > 1e-6f) target = std::max(0.25f, std::min(2.f, std::sqrt(msIn / msOut)));
        ag += (target - ag) * kAgS;
        for (int ch = 0; ch < 2; ch++) {
            float dry = dryDly[ch].process(in[ch]);   // lined up with the oversampled wet
            out[ch] = (dry + (wetS[ch] * ag - dry) * sMix) * og;
        }

        // wobble: wow 0.6 Hz + flutter 6.5 Hz + a slow random drift, on a short modulated delay (channels a little apart)
        float base = 0.25f + 2.5f * sWobBase;   // ms, glides slowly with the knob
        wowPh += 0.6 / sr; if (wowPh >= 1.0) wowPh -= 1.0;
        flutPh += 6.5 / sr; if (flutPh >= 1.0) flutPh -= 1.0;
        driftTimer -= 1.f / sr;
        if (driftTimer <= 0.f) { driftT = rnd01() * 2.f - 1.f; driftTimer = 0.4f + rnd01(); }
        drift += (driftT - drift) * (2.f / sr);
        int n = (int) buf[0].size();
        for (int ch = 0; ch < 2; ch++) {
            buf[ch][wpos] = out[ch];
            float off = ch ? 0.08f : 0.f;
            float ms = base;
            if (sWob > 1e-4f) ms += sWob * (1.1f * std::sin(2.f * kPi * (float) (wowPh + off)) + 0.12f * std::sin(2.f * kPi * (float) (flutPh + 3 * off)) + 0.5f * drift);
            float dS = std::max(1.f, ms * 0.001f * sr);
            if (sWobBase < 1e-4f && sWob < 1e-4f) dS = std::floor(dS + 0.5f);   // no wobble: a whole-sample delay, nothing smeared
            float rp = (float) wpos - dS;
            while (rp < 0.f) rp += n;
            int i0 = (int) rp; float fr = rp - i0;
            int im = (i0 - 1 + n) % n, i1 = (i0 + 1) % n, i2 = (i0 + 2) % n;
            float ym = buf[ch][im], y0 = buf[ch][i0], y1 = buf[ch][i1], y2 = buf[ch][i2];   // 4-point cubic
            float v = y0 + 0.5f * fr * (y1 - ym + fr * (2.f * ym - 5.f * y0 + 4.f * y1 - y2 + fr * (3.f * (y0 - y1) + y2 - ym)));
            float av = std::fabs(v);   // safety, last: soft above 8 V, never past 11 V
            if (av > 8.f) v = (v > 0.f ? 1.f : -1.f) * (8.f + 3.f * std::tanh((av - 8.f) / 3.f));
            out[ch] = v;
        }
        wpos = (wpos + 1) % n;
        outL = out[0]; outR = out[1];
    }

    // a band back in volts at its dry level for small signals, times what it keeps of its gain; wet 0 = dry
    static float shapeBand(Shaper& s, float v, float g, float mk, float wet, float c, float bias, float f0) {
        if (wet <= 1e-6f) { s.xPrev = v * 0.2f * g; s.primed = false; return v; }
        float shaped = s.process(v * 0.2f * g, c, bias, f0) / (0.2f * g) * mk;
        return v + (shaped - v) * wet;
    }
};

}  // namespace grit
