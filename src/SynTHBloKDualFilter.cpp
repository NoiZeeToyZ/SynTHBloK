// SynTHBloK DUAL FILTER (44 HP): two stereo multimode filters, A and B.
// Each has CUTOFF, RES, DRIVE, MODE (a continuous sweep LP -> BP -> NOTCH -> HP) and a SLOPE of 12, 24 or 48 dB/oct.
// ROUTING runs them in SERIES (A into B), PARALLEL (both on the input, mixed) or STEREO (A on the left, B on the
// right). LINK makes B's cutoff follow A's, OFFSET octaves away. MIX blends the filtered signal with the dry one.
// LFO: TRI / SAW / SQR / RND, on A, B or both, to the cutoff (TO CUT) and the resonance (TO RES); SYNC locks it to
// a clock on the SYNC jack (RATE then picks the clock division).
// ENVELOPE: FOLLOW (follows the input level) or ADSR (played by the GATE jack or the TRIG cell); AMOUNT sends it
// to both cutoffs, up or down.
// After the mix: a stereo phaser (6 all-pass stages, its own LFO, the right side a quarter cycle on) and a
// three-band EQ (low shelf 120 Hz, peak 1 kHz, high shelf 8 kHz, +-12 dB).
#include "plugin.hpp"
#include "OledUi.hpp"
#include "BoldFont.hpp"   // POLISH LOOK: the bold header title

// Zavalishin TPT state-variable filter, run at 2x the sample rate (see DFFilter::process)
struct DFSvf {
    float s1 = 0.f, s2 = 0.f, lp = 0.f, bp = 0.f, hp = 0.f;
    void process(float x, float g, float k) {
        hp = (x - (k + g) * s1 - s2) / (1.f + g * (k + g));
        float v1 = g * hp;
        bp = v1 + s1;
        s1 = bp + v1;
        float v2 = g * bp;
        lp = v2 + s2;
        s2 = lp + v2;
        // a resonant peak driven hard is held soft, and a NaN or inf can't stick in the state
        s1 = 20.f * std::tanh(s1 * 0.05f);
        if (!std::isfinite(s1) || !std::isfinite(s2)) s1 = s2 = 0.f;
    }
    // the output morphed LP -> BP -> NOTCH -> HP over m = 0..3
    float out(float m) const {
        float nt = lp + hp;
        if (m < 1.f) return lp + (bp - lp) * m;
        if (m < 2.f) return bp + (nt - bp) * (m - 1.f);
        return nt + (hp - nt) * (m - 2.f);
    }
};

// SLOPE: 1, 2 or 4 SVF stages with Butterworth Qs, so 24 and 48 dB/oct keep the -3 dB point at the cutoff.
// RES lifts the Q of the last (highest-Q) stage, by the same amount at every slope.
static const int kStages[3] = {1, 2, 4};
static const float kBwQ[3][4] = {{0.7071f}, {0.5412f, 1.3066f}, {0.5098f, 0.6013f, 0.9000f, 2.5629f}};

// One filter channel: drive, then the stage cascade at 2x
struct DFFilter {
    DFSvf svf[4];
    float last = 0.f;
    // x: input (V), g: tan(pi f / 2sr), k[]: damping per stage, n: stages, drive 0..1, m: mode 0..3
    float process(float x, float g, const float* k, int n, float drive, float m) {
        // drive: tanh with 5 V in -> 5 V out, so turning it up thickens the sound more than it gets louder;
        // faded in over the first quarter of the knob so 0 is the clean signal
        if (drive > 0.f) {
            float pre = 1.f + drive * 9.f;
            float sat = 5.f * std::tanh(0.2f * pre * x) / std::tanh(pre);
            x += (sat - x) * std::min(1.f, drive * 4.f);
        }
        // 2x, so high cutoffs and high resonance stay stable: the midpoint first, then the sample itself
        float y = 0.f;
        for (int sub = 0; sub < 2; sub++) {
            y = sub ? x : 0.5f * (x + last);
            for (int i = 0; i < n; i++) { svf[i].process(y, g, k[i]); y = svf[i].out(m); }
        }
        last = x;
        return y;
    }
};

// Stereo phaser: 6 first-order all-passes per side, swept between 150 Hz and up to 4.8 kHz
struct DFPhaser {
    float z[2][6] = {}, fb[2] = {};
    float process(int c, float x, float a, float feedback, float mix) {
        float y = x + feedback * fb[c];
        for (int i = 0; i < 6; i++) {
            float o = a * y + z[c][i];
            z[c][i] = y - a * o;
            y = o;
        }
        if (!std::isfinite(y)) { y = 0.f; std::fill(z[c], z[c] + 6, 0.f); }
        fb[c] = y;
        return x + (0.5f * (x + y) - x) * mix;
    }
};

// RBJ biquad (transposed direct form II)
struct DFBiquad {
    float b0 = 1.f, b1 = 0.f, b2 = 0.f, a1 = 0.f, a2 = 0.f, z1[2] = {}, z2[2] = {};
    // type 0 low shelf, 1 peak, 2 high shelf
    void set(int type, float hz, float db, float sr) {
        float A = std::pow(10.f, db / 40.f), w = 2.f * float(M_PI) * hz / sr, cw = std::cos(w), sw = std::sin(w);
        float a0, q = type == 1 ? 0.7f : 0.7071f, al = sw / (2.f * q);
        if (type == 1) {
            b0 = 1 + al * A; b1 = -2 * cw; b2 = 1 - al * A; a0 = 1 + al / A; a1 = -2 * cw; a2 = 1 - al / A;
        } else {
            float sA = 2.f * std::sqrt(A) * al, s = type == 0 ? -1.f : 1.f;
            b0 = A * ((A + 1) + s * (A - 1) * cw + sA);
            b1 = -2 * s * A * ((A - 1) + s * (A + 1) * cw);
            b2 = A * ((A + 1) + s * (A - 1) * cw - sA);
            a0 = (A + 1) - s * (A - 1) * cw + sA;
            a1 = 2 * s * ((A - 1) - s * (A + 1) * cw);
            a2 = (A + 1) - s * (A - 1) * cw - sA;
        }
        b0 /= a0; b1 /= a0; b2 /= a0; a1 /= a0; a2 /= a0;
    }
    float process(int c, float x) {
        float y = b0 * x + z1[c];
        z1[c] = b1 * x - a1 * y + z2[c];
        z2[c] = b2 * x - a2 * y;
        return y;
    }
};

struct SynTHBloKDualFilter : Module {
    enum ParamId {
        A_CUT_PARAM, A_RES_PARAM, A_DRIVE_PARAM, A_MODE_PARAM,
        B_CUT_PARAM, B_RES_PARAM, B_DRIVE_PARAM, B_MODE_PARAM,
        ROUTE_PARAM, LINK_PARAM, OFFSET_PARAM,
        LFO_RATE_PARAM, LFO_AMT_PARAM, ENV_AMT_PARAM, SYNC_PARAM, MIX_PARAM,
        A_SLOPE_PARAM, B_SLOPE_PARAM,
        LFO_SHAPE_PARAM, LFO_DEST_PARAM, LFO_RES_PARAM,
        ENV_SRC_PARAM, ENV_A_PARAM, ENV_D_PARAM, ENV_S_PARAM, ENV_R_PARAM, ENV_TRIG_PARAM,
        PH_RATE_PARAM, PH_DEPTH_PARAM, PH_FDBK_PARAM, PH_MIX_PARAM,
        EQ_LO_PARAM, EQ_MID_PARAM, EQ_HI_PARAM,
        PARAMS_LEN
    };
    enum InputId { IN_L_INPUT, IN_R_INPUT, VOCT_INPUT, CUT_A_INPUT, CUT_B_INPUT, SYNC_INPUT, GATE_INPUT, INPUTS_LEN };
    enum OutputId { OUT_A_OUTPUT, OUT_B_OUTPUT, OUT_L_OUTPUT, OUT_R_OUTPUT, OUTPUTS_LEN };
    enum RouteId { SERIES, PARALLEL, STEREO };
    enum ShapeId { TRI, SAW, SQR, RND };
    enum DestId { DEST_AB, DEST_A, DEST_B };
    enum EnvSrcId { FOLLOW, ADSR };

    DFFilter fa[2], fb[2];                 // [channel]
    DFPhaser phaser;
    DFBiquad eq[3];
    float eqSet[3] = {99.f, 99.f, 99.f}, eqSr = 0.f;
    float lfoPhase = 0.f, lfoOut = 0.f, rnd = 0.f, phPhase = 0.f;
    float follow = 0.f, adsr = 0.f, env = 0.f;
    bool attacking = false, gate = false;
    float gateLit = 0.f;                   // the TRIG cell lights while the envelope is gated
    dsp::SchmittTrigger syncTrig, gateTrig;
    float sinceClock = 0.f, clockPeriod = 0.5f;
    int clockCount = 0;
    float cutAHz = 1000.f, cutBHz = 1000.f;   // for the displays

    // SYNC on: the RATE knob picks how many clock pulses one LFO cycle takes
    static constexpr int kDivs = 7;
    static constexpr float kDiv[kDivs] = {32.f, 16.f, 8.f, 4.f, 2.f, 1.f, 0.5f};

    SynTHBloKDualFilter() {
        config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, 0);
        const char* nm[2] = {"A", "B"};
        for (int f = 0; f < 2; f++) {
            int o = f * 4;
            configParam(A_CUT_PARAM + o, 0.f, 1.f, f ? 0.6f : 0.5f, std::string("Filter ") + nm[f] + " cutoff", " Hz", 1024.f, 20.f);
            configParam(A_RES_PARAM + o, 0.f, 1.f, 0.2f, std::string("Filter ") + nm[f] + " resonance", "%", 0.f, 100.f);
            configParam(A_DRIVE_PARAM + o, 0.f, 1.f, 0.f, std::string("Filter ") + nm[f] + " drive", "%", 0.f, 100.f);
            configParam(A_MODE_PARAM + o, 0.f, 3.f, 0.f, std::string("Filter ") + nm[f] + " mode (0 LP, 1 BP, 2 notch, 3 HP)");
            configSwitch(A_SLOPE_PARAM + f, 0.f, 2.f, 0.f, std::string("Filter ") + nm[f] + " slope", {"12 dB/oct", "24 dB/oct", "48 dB/oct"});
        }
        configSwitch(ROUTE_PARAM, 0.f, 2.f, 0.f, "Routing", {"Series (A into B)", "Parallel", "Stereo (A left, B right)"});
        configSwitch(LINK_PARAM, 0.f, 1.f, 0.f, "Link B's cutoff to A", {"Off", "On"});
        configParam(OFFSET_PARAM, -4.f, 4.f, 1.f, "Link offset (B above A)", " oct");
        configParam(LFO_RATE_PARAM, 0.f, 1.f, 0.4f, "LFO rate", " Hz", 512.f, 0.04f);
        configParam(LFO_AMT_PARAM, 0.f, 1.f, 0.f, "LFO to cutoff", " oct", 0.f, 4.f);
        configParam(LFO_RES_PARAM, 0.f, 1.f, 0.f, "LFO to resonance", "%", 0.f, 50.f);
        configSwitch(LFO_SHAPE_PARAM, 0.f, 3.f, 0.f, "LFO shape", {"Triangle", "Saw", "Square", "Random"});
        configSwitch(LFO_DEST_PARAM, 0.f, 2.f, 0.f, "LFO moves", {"Both filters", "Filter A", "Filter B"});
        configSwitch(SYNC_PARAM, 0.f, 1.f, 0.f, "Sync the LFO to the SYNC jack", {"Off", "On"});
        configSwitch(ENV_SRC_PARAM, 0.f, 1.f, 1.f, "Envelope", {"Follow the input level", "ADSR (GATE jack / TRIG)"});
        configParam(ENV_A_PARAM, 0.f, 1.f, 0.1f, "Attack", " ms", 5000.f, 1.f);
        configParam(ENV_D_PARAM, 0.f, 1.f, 0.5f, "Decay", " ms", 5000.f, 1.f);
        configParam(ENV_S_PARAM, 0.f, 1.f, 0.5f, "Sustain", "%", 0.f, 100.f);
        configParam(ENV_R_PARAM, 0.f, 1.f, 0.5f, "Release", " ms", 5000.f, 1.f);
        configButton(ENV_TRIG_PARAM, "Trigger the envelope (held = gate)");
        configParam(ENV_AMT_PARAM, -1.f, 1.f, 0.f, "Envelope to cutoffs", " oct", 0.f, 5.f);
        configParam(MIX_PARAM, 0.f, 1.f, 1.f, "Dry/wet", "%", 0.f, 100.f);
        configParam(PH_RATE_PARAM, 0.f, 1.f, 0.35f, "Phaser rate", " Hz", 500.f, 0.02f);
        configParam(PH_DEPTH_PARAM, 0.f, 1.f, 0.6f, "Phaser depth", "%", 0.f, 100.f);
        configParam(PH_FDBK_PARAM, 0.f, 1.f, 0.3f, "Phaser feedback", "%", 0.f, 100.f);
        configParam(PH_MIX_PARAM, 0.f, 1.f, 0.f, "Phaser mix", "%", 0.f, 100.f);
        configParam(EQ_LO_PARAM, -1.f, 1.f, 0.f, "EQ low (120 Hz)", " dB", 0.f, 12.f);
        configParam(EQ_MID_PARAM, -1.f, 1.f, 0.f, "EQ mid (1 kHz)", " dB", 0.f, 12.f);
        configParam(EQ_HI_PARAM, -1.f, 1.f, 0.f, "EQ high (8 kHz)", " dB", 0.f, 12.f);
        configInput(IN_L_INPUT, "Left (or mono)");
        configInput(IN_R_INPUT, "Right (normalled to left)");
        configInput(VOCT_INPUT, "Cutoff V/oct (both filters)");
        configInput(CUT_A_INPUT, "Filter A cutoff CV (1 V/oct)");
        configInput(CUT_B_INPUT, "Filter B cutoff CV (1 V/oct)");
        configInput(SYNC_INPUT, "LFO sync clock");
        configInput(GATE_INPUT, "Envelope gate (ADSR)");
        configOutput(OUT_A_OUTPUT, "Filter A (mono)");
        configOutput(OUT_B_OUTPUT, "Filter B (mono)");
        configOutput(OUT_L_OUTPUT, "Left");
        configOutput(OUT_R_OUTPUT, "Right");
        configBypass(IN_L_INPUT, OUT_L_OUTPUT);
        configBypass(IN_R_INPUT, OUT_R_OUTPUT);
    }

    void onReset() override {
        for (int c = 0; c < 2; c++) fa[c] = DFFilter(), fb[c] = DFFilter();
        phaser = DFPhaser();
        for (int i = 0; i < 3; i++) eq[i] = DFBiquad(), eqSet[i] = 99.f;
        lfoPhase = lfoOut = rnd = phPhase = 0.f;
        follow = adsr = env = 0.f;
        attacking = gate = false;
    }

    // segment time (s) of an ADSR knob: 1 ms .. 5 s
    static float segTime(float k) { return 0.001f * std::pow(5000.f, k); }

    void process(const ProcessArgs& args) override {
        float inL = inputs[IN_L_INPUT].getVoltage();
        float inR = inputs[IN_R_INPUT].isConnected() ? inputs[IN_R_INPUT].getVoltage() : inL;
        float dt = args.sampleTime;

        // envelope follower: 5 ms attack, 150 ms release, 0..1 for 0..5 V
        float lvl = std::min(1.f, 0.5f * (std::fabs(inL) + std::fabs(inR)) * 0.2f);
        follow += (lvl - follow) * (1.f - std::exp(-dt / (lvl > follow ? 0.005f : 0.15f)));

        // ADSR: gated by the GATE jack or a held TRIG; a new gate restarts the attack from where it is
        bool g = inputs[GATE_INPUT].getVoltage() >= 1.f || params[ENV_TRIG_PARAM].getValue() > 0.5f;
        if (g && !gate) attacking = true;
        gate = g;
        if (!gate) attacking = false;
        if (attacking) {
            // aims past 1 so the attack lands in its set time instead of creeping up on 1
            adsr += (1.2f - adsr) * (1.f - std::exp(-dt / (segTime(params[ENV_A_PARAM].getValue()) * 0.56f)));
            if (adsr >= 1.f) { adsr = 1.f; attacking = false; }
        } else {
            float target = gate ? params[ENV_S_PARAM].getValue() : 0.f;
            float t = segTime(params[gate ? ENV_D_PARAM : ENV_R_PARAM].getValue()) * 0.25f;
            adsr += (target - adsr) * (1.f - std::exp(-dt / t));
        }
        gateLit = gate ? 1.f : 0.f;
        env = params[ENV_SRC_PARAM].getValue() > 0.5f ? adsr : follow;

        // LFO: free (0.04..20 Hz) or locked to SYNC
        float rateK = params[LFO_RATE_PARAM].getValue(), lfoHz;
        bool synced = params[SYNC_PARAM].getValue() > 0.5f && inputs[SYNC_INPUT].isConnected();
        sinceClock += dt;
        bool tick = syncTrig.process(inputs[SYNC_INPUT].getVoltage(), 0.1f, 1.f);
        if (tick) { if (sinceClock > 0.002f && sinceClock < 8.f) clockPeriod = sinceClock; sinceClock = 0.f; clockCount++; }
        float prev = lfoPhase;
        if (synced) {
            float div = kDiv[clamp((int)(rateK * kDivs), 0, kDivs - 1)];
            lfoHz = 1.f / (clockPeriod * div);
            if (tick && div >= 1.f && clockCount % (int)div == 0) lfoPhase = 0.f;   // the cycle starts on the clock
        } else {
            lfoHz = 0.04f * std::pow(512.f, rateK);
        }
        lfoPhase += lfoHz * dt;
        lfoPhase -= std::floor(lfoPhase);
        if (lfoPhase < prev) rnd = random::uniform() * 2.f - 1.f;   // a new random step each cycle
        int shape = (int)std::round(params[LFO_SHAPE_PARAM].getValue());
        float raw;
        switch (shape) {
            case SAW: raw = 2.f * lfoPhase - 1.f; break;
            case SQR: raw = lfoPhase < 0.5f ? 1.f : -1.f; break;
            case RND: raw = rnd; break;
            default: { float p = lfoPhase + 0.25f; p -= std::floor(p); raw = 1.f - 4.f * std::fabs(p - 0.5f); }
        }
        // the jumps of SAW / SQR / RND are rounded off over about 1 ms so the cutoff doesn't click
        lfoOut += (raw - lfoOut) * (1.f - std::exp(-dt / 0.001f));
        int dest = (int)std::round(params[LFO_DEST_PARAM].getValue());
        float lfoA = dest == DEST_B ? 0.f : lfoOut, lfoB = dest == DEST_A ? 0.f : lfoOut;

        // cutoffs, in octaves above 20 Hz
        float common = inputs[VOCT_INPUT].getVoltage() + env * params[ENV_AMT_PARAM].getValue() * 5.f;
        float lfoCut = params[LFO_AMT_PARAM].getValue() * 4.f;
        float octA = params[A_CUT_PARAM].getValue() * 10.f + common + lfoA * lfoCut + inputs[CUT_A_INPUT].getVoltage();
        float octB = (params[LINK_PARAM].getValue() > 0.5f ? params[A_CUT_PARAM].getValue() * 10.f + params[OFFSET_PARAM].getValue()
                                                         : params[B_CUT_PARAM].getValue() * 10.f)
                   + common + lfoB * lfoCut + inputs[CUT_B_INPUT].getVoltage();
        float sr2 = args.sampleRate * 2.f;
        auto coef = [&](float oct, float& hz) {
            hz = clamp(20.f * std::pow(2.f, oct), 10.f, sr2 * 0.24f);
            return std::tan(float(M_PI) * hz / sr2);
        };
        float gA = coef(octA, cutAHz), gB = coef(octB, cutBHz);
        // RES 0 is Butterworth. RES sets the gain at the cutoff, the same at every slope: Q = 1/(sqrt2 (1 - 0.99 res))
        // (about 70 at full RES), reached by the last stage's Q over the product of the other stages' Qs
        float lfoRes = params[LFO_RES_PARAM].getValue() * 0.5f;
        float kA[4], kB[4];
        int nA = 0, nB = 0;
        auto damp = [&](int f, float lfo, float* k, int& n) {
            int sl = clamp((int)std::round(params[A_SLOPE_PARAM + f].getValue()), 0, 2);
            n = kStages[sl];
            float res = clamp(params[A_RES_PARAM + f * 4].getValue() + lfo * lfoRes, 0.f, 1.f);
            float q = 1.f / (float(M_SQRT2) * (1.f - 0.99f * res)), others = 1.f;
            for (int i = 0; i < n - 1; i++) { k[i] = 1.f / kBwQ[sl][i]; others *= kBwQ[sl][i]; }
            k[n - 1] = others / q;
        };
        damp(0, lfoA, kA, nA);
        damp(1, lfoB, kB, nB);
        float dA = params[A_DRIVE_PARAM].getValue(), dB = params[B_DRIVE_PARAM].getValue();
        float mA = params[A_MODE_PARAM].getValue(), mB = params[B_MODE_PARAM].getValue();

        int route = (int)std::round(params[ROUTE_PARAM].getValue());
        float in[2] = {inL, inR}, a[2], b[2], wet[2];
        for (int c = 0; c < 2; c++) {
            if (route == STEREO) {
                // A on the left, B on the right; the other filter of each pair stays quiet
                a[c] = c == 0 ? fa[0].process(in[0], gA, kA, nA, dA, mA) : 0.f;
                b[c] = c == 1 ? fb[1].process(in[1], gB, kB, nB, dB, mB) : 0.f;
                wet[c] = c == 0 ? a[0] : b[1];
            } else {
                a[c] = fa[c].process(in[c], gA, kA, nA, dA, mA);
                b[c] = fb[c].process(route == SERIES ? a[c] : in[c], gB, kB, nB, dB, mB);
                wet[c] = route == SERIES ? b[c] : 0.5f * (a[c] + b[c]);
            }
        }

        // phaser: its own sine LFO sweeps the all-passes exponentially; the right side runs a quarter cycle on
        float phMix = params[PH_MIX_PARAM].getValue();
        phPhase += 0.02f * std::pow(500.f, params[PH_RATE_PARAM].getValue()) * dt;
        phPhase -= std::floor(phPhase);
        float depth = params[PH_DEPTH_PARAM].getValue() * 5.f, fbk = params[PH_FDBK_PARAM].getValue() * 0.85f;

        // EQ coefficients follow the knobs (and the sample rate) only when they move
        if (eqSr != args.sampleRate) { eqSr = args.sampleRate; for (float& s : eqSet) s = 99.f; }
        static const float eqHz[3] = {120.f, 1000.f, 8000.f};
        bool eqOn = false;
        for (int i = 0; i < 3; i++) {
            float db = params[EQ_LO_PARAM + i].getValue() * 12.f;
            if (db != eqSet[i]) { eqSet[i] = db; eq[i].set(i, eqHz[i], db, args.sampleRate); }
            eqOn |= db != 0.f;
        }

        float mix = params[MIX_PARAM].getValue(), outv[2];
        for (int c = 0; c < 2; c++) {
            float y = in[c] + (wet[c] - in[c]) * mix;
            if (phMix > 0.f) {
                float p = phPhase + c * 0.25f;
                float hz = 150.f * std::pow(2.f, depth * (0.5f + 0.5f * std::sin(2.f * float(M_PI) * p)));
                float t = std::tan(float(M_PI) * std::min(hz, args.sampleRate * 0.45f) / args.sampleRate);
                y = phaser.process(c, y, (t - 1.f) / (t + 1.f), fbk, phMix);
            }
            if (eqOn) for (int i = 0; i < 3; i++) y = eq[i].process(c, y);
            outv[c] = y;
        }
        outputs[OUT_L_OUTPUT].setVoltage(clamp(outv[0], -12.f, 12.f));
        outputs[OUT_R_OUTPUT].setVoltage(clamp(outv[1], -12.f, 12.f));
        outputs[OUT_A_OUTPUT].setVoltage(clamp(route == STEREO ? a[0] : 0.5f * (a[0] + a[1]), -12.f, 12.f));
        outputs[OUT_B_OUTPUT].setVoltage(clamp(route == STEREO ? b[1] : 0.5f * (b[0] + b[1]), -12.f, 12.f));
    }
};
constexpr float SynTHBloKDualFilter::kDiv[];

// ---------------- widgets ----------------
namespace {   // POLISH LOOK: the panel code below sees the local `oled` colours

// ---- POLISH LOOK (Dec 16 2026, Nick's approved mock-up mocks/DualFilter_polish_v1.png, mocks/POLISH_STANDARD.md) ----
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
            nvgStrokeColorRaw(args.vg, nvgRGB(0xff, 0x7a, 0x00));   // the value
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
        nvgStrokeColorRaw(a.vg, nvgRGB(0xff, 0x7a, 0x00));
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

using DF = SynTHBloKDualFilter;

// A filter's display: LP | BP | NT | HP (the nearest type to the MODE knob is lit; a sweep between two lights
// both, dimmer; a click sets the knob to that type), SLOPE 12 / 24 / 48 dB, then the cutoff in Hz.
struct DFFilterDisplay : TransparentWidget {
    DF* module = NULL;
    int filter = 0;
    // cell rows, mm from the top of the display
    static constexpr float kModeY = 1.5f, kSlopeY = 10.9f, kPad = 1.4f, kGap = 0.8f;
    float mode() { return module ? module->params[DF::A_MODE_PARAM + filter * 4].getValue() : (filter ? 0.f : 2.f); }
    int slope() { return module ? (int)std::round(module->params[DF::A_SLOPE_PARAM + filter].getValue()) : 1; }
    void cell(const DrawArgs& args, float x, float y, float w, const char* s, float lit, std::shared_ptr<window::Font>& font) {
        float ch = mm2px(oled::kCellH);
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, x, y, w, ch, 1.2f);
        nvgFillColor(args.vg, lit > 0.f ? nvgLerpRGBA(oled::offFill(), oled::litFill(), lit) : oled::offFill());
        nvgFill(args.vg);   // POLISH LOOK: filled, no outline
        if (!font) return;
        nvgFontSize(args.vg, 6.5f);
        nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        nvgFillColor(args.vg, lit > 0.5f ? oled::ink() : oled::amber());
        nvgText(args.vg, x + w / 2, y + ch / 2, s, NULL);
    }
    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer != 1) return;
        float W = box.size.x, H = box.size.y;
        oled::box(args, W, H);
        std::shared_ptr<window::Font> font = APP->window->uiFont;
        if (font) nvgFontFaceId(args.vg, font->handle);
        static const char* modes[4] = {"LP", "BP", "NT", "HP"};
        static const char* slopes[3] = {"12dB", "24dB", "48dB"};
        float pad = mm2px(kPad), gap = mm2px(kGap), inner = W - 2 * pad;
        float m = mode();
        float cw = (inner - 3 * gap) / 4.f;
        for (int i = 0; i < 4; i++)
            cell(args, pad + i * (cw + gap), mm2px(kModeY), cw, modes[i], 1.f - std::min(1.f, std::fabs(m - i)), font);
        int sl = slope();
        cw = (inner - 2 * gap) / 3.f;
        for (int i = 0; i < 3; i++) cell(args, pad + i * (cw + gap), mm2px(kSlopeY), cw, slopes[i], i == sl ? 1.f : 0.f, font);
        if (!font) return;
        nvgFontSize(args.vg, 5.f);
        nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        nvgFillColor(args.vg, oled::dim());
        nvgText(args.vg, W / 2, mm2px((kModeY + oled::kCellH + kSlopeY) / 2.f), "SLOPE", NULL);
        float hz = module ? (filter ? module->cutBHz : module->cutAHz) : 1000.f;
        char buf[32];
        if (hz >= 1000.f) snprintf(buf, sizeof buf, "%.2f kHz", hz / 1000.f); else snprintf(buf, sizeof buf, "%.0f Hz", hz);
        nvgFontSize(args.vg, 9.f);
        nvgFillColor(args.vg, oled::amber());
        float top = mm2px(kSlopeY + oled::kCellH);
        nvgText(args.vg, W / 2, top + (H - top) / 2, buf, NULL);
    }
    void onButton(const ButtonEvent& e) override {
        if (e.button != GLFW_MOUSE_BUTTON_LEFT || e.action != GLFW_PRESS || !module) return;
        float pad = mm2px(kPad), gap = mm2px(kGap), inner = box.size.x - 2 * pad, y = e.pos.y;
        if (y >= mm2px(kModeY) && y <= mm2px(kModeY + oled::kCellH)) {
            int i = clamp((int)((e.pos.x - pad) / ((inner + gap) / 4.f)), 0, 3);
            module->params[DF::A_MODE_PARAM + filter * 4].setValue((float)i);
            e.consume(this);
        } else if (y >= mm2px(kSlopeY) && y <= mm2px(kSlopeY + oled::kCellH)) {
            int i = clamp((int)((e.pos.x - pad) / ((inner + gap) / 3.f)), 0, 2);
            module->params[DF::A_SLOPE_PARAM + filter].setValue((float)i);
            e.consume(this);
        }
    }
};

// The envelope display: a bar of the envelope's level under its cells
struct DFEnvDisplay : oled::Box {
    DF* module = NULL;
    void drawLayer(const DrawArgs& args, int layer) override {
        oled::Box::drawLayer(args, layer);
        if (layer != 1) return;
        float x = mm2px(1.4f), y = mm2px(19.0f), w = box.size.x - 2 * x, h = mm2px(2.2f);
        float v = module ? clamp(module->env, 0.f, 1.f) : 0.4f;
        nvgBeginPath(args.vg);
        nvgRoundedRect(args.vg, x, y, w, h, 1.f);
        nvgFillColor(args.vg, oled::offFill());
        nvgFill(args.vg);
        if (v > 0.002f) {
            nvgBeginPath(args.vg);
            nvgRoundedRect(args.vg, x, y, w * v, h, 1.f);
            nvgFillColor(args.vg, oled::litFill());
            nvgFill(args.vg);
        }
    }
};

// ===== HYBRID (Dec 18 2026, Nick): 30 HP; one screen with tabs for every setting, the main knobs kept, the jacks as before =====
struct DFLabel : TransparentWidget {
    std::string text;
    float fs = 6.5f;
    void draw(const DrawArgs& args) override {
        std::shared_ptr<window::Font> font = APP->window->uiFont;
        if (!font) return;
        nvgFontFaceId(args.vg, font->handle);
        nvgFontSize(args.vg, fs);
        nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        nztFillColorMapped(args.vg, nvgRGB(0xff, 0xff, 0xff));   // white; dark on the light face
        nvgText(args.vg, box.size.x * 0.5f, box.size.y * 0.5f, text.c_str(), NULL);
    }
};

// a filter's LP / BP / NT / HP keys (yellow -> red): the nearest type to MODE is lit; a click sets MODE to that type
struct DFTypeKeys : app::ParamWidget {
    void draw(const DrawArgs& args) override {
        static const char* const N[4] = {"LP", "BP", "NT", "HP"};
        ParamQuantity* pq = getParamQuantity();
        float m = pq ? pq->getValue() : 0.f;
        float gap = mm2px(1.08f), w = (box.size.x - 3.f * gap) / 4.f;
        for (int i = 0; i < 4; i++) {
            nvgSave(args.vg);
            nvgTranslate(args.vg, i * (w + gap), 0.f);
            nztColourKey(args, Vec(w, box.size.y), nztRampCol(i / 3.f), std::fabs(m - i) < 0.5f, N[i], 7.f);
            nvgRestore(args.vg);
        }
    }
    void onButton(const ButtonEvent& e) override {
        if (e.button == GLFW_MOUSE_BUTTON_LEFT && e.action == GLFW_PRESS) {
            if (module && getParamQuantity()) APP->scene->rack->setTouchedParam(this);
            float gap = mm2px(1.08f), w = (box.size.x - 3.f * gap) / 4.f;
            if (ParamQuantity* pq = getParamQuantity()) pq->setValue((float) clamp((int) (e.pos.x / (w + gap)), 0, 3));
            e.consume(this);
            return;
        }
        ParamWidget::onButton(e);
    }
};

// SERIES / PARALLEL / STEREO (yellow -> red), one key each
struct DFRouteKey : app::ParamWidget {
    int setTo = 0;
    const char* label = "";
    void draw(const DrawArgs& args) override {
        ParamQuantity* pq = getParamQuantity();
        nztColourKey(args, box.size, nztRampCol(setTo / 2.f), pq ? (int) std::round(pq->getValue()) == setTo : setTo == 0, label, 7.f);
    }
    void onButton(const ButtonEvent& e) override {
        if (e.button == GLFW_MOUSE_BUTTON_LEFT && e.action == GLFW_PRESS) {
            if (module && getParamQuantity()) APP->scene->rack->setTouchedParam(this);
            if (ParamQuantity* pq = getParamQuantity()) pq->setValue((float) setTo);
            e.consume(this);
            return;
        }
        ParamWidget::onButton(e);
    }
};

// THE SCREEN: both filters' curves, then tabs (FILTER A | FILTER B | LFO | ENVELOPE | PHASER | EQ) with every setting as
// a < value > line, two columns. Click the arrows (or scroll) to step a line; right-click a line for the exact value.
struct DFScreen : OpaqueWidget {
    DF* module = NULL;
    int tab = 0;
    struct Row { const char* name; int param; };
    static const std::vector<Row>& rows(int t) {
        static const std::vector<Row> R[6] = {
            {{"CUTOFF", DF::A_CUT_PARAM}, {"RES", DF::A_RES_PARAM}, {"DRIVE", DF::A_DRIVE_PARAM}, {"MODE", DF::A_MODE_PARAM}, {"SLOPE", DF::A_SLOPE_PARAM}},
            {{"CUTOFF", DF::B_CUT_PARAM}, {"RES", DF::B_RES_PARAM}, {"DRIVE", DF::B_DRIVE_PARAM}, {"MODE", DF::B_MODE_PARAM}, {"SLOPE", DF::B_SLOPE_PARAM}, {"LINK", DF::LINK_PARAM}},
            {{"SHAPE", DF::LFO_SHAPE_PARAM}, {"MOVES", DF::LFO_DEST_PARAM}, {"RATE", DF::LFO_RATE_PARAM}, {"TO CUTOFF", DF::LFO_AMT_PARAM}, {"TO RES", DF::LFO_RES_PARAM}, {"SYNC", DF::SYNC_PARAM}},
            {{"SOURCE", DF::ENV_SRC_PARAM}, {"ATTACK", DF::ENV_A_PARAM}, {"DECAY", DF::ENV_D_PARAM}, {"SUSTAIN", DF::ENV_S_PARAM}, {"RELEASE", DF::ENV_R_PARAM}, {"AMOUNT", DF::ENV_AMT_PARAM}},
            {{"RATE", DF::PH_RATE_PARAM}, {"DEPTH", DF::PH_DEPTH_PARAM}, {"FEEDBACK", DF::PH_FDBK_PARAM}, {"MIX", DF::PH_MIX_PARAM}},
            {{"LOW", DF::EQ_LO_PARAM}, {"MID", DF::EQ_MID_PARAM}, {"HIGH", DF::EQ_HI_PARAM}, {"ROUTING", DF::ROUTE_PARAM}, {"OFFSET", DF::OFFSET_PARAM}, {"MIX", DF::MIX_PARAM}}};
        return R[clamp(t, 0, 5)];
    }
    static constexpr float kCurveY = 4.4f, kCurveH = 7.8f, kTabY = 13.6f, kTabH = 3.5f, kRowY = 18.0f, kRowH = 4.75f;
    static std::string up(std::string s) { for (char& c : s) c = (char) std::toupper((unsigned char) c); return s; }
    static const char* modeName(float m) {
        static const char* const N[4] = {"LP", "BP", "NT", "HP"};
        static const char* const X[3] = {"LP > BP", "BP > NT", "NT > HP"};
        int i = (int) std::round(m);
        if (std::fabs(m - i) < 0.15f) return N[clamp(i, 0, 3)];
        return X[clamp((int) m, 0, 2)];
    }
    std::string show(int p) {
        if (!module) {   // the module browser's picture
            switch (p) {
                case DF::A_CUT_PARAM: case DF::B_CUT_PARAM: return "1.00 kHz";
                case DF::A_RES_PARAM: case DF::B_RES_PARAM: return "20 %";
                case DF::A_DRIVE_PARAM: case DF::B_DRIVE_PARAM: return "0 %";
                case DF::A_MODE_PARAM: case DF::B_MODE_PARAM: return "LP";
                case DF::A_SLOPE_PARAM: case DF::B_SLOPE_PARAM: return "12 dB";
                case DF::LFO_SHAPE_PARAM: return "TRIANGLE";
                case DF::LFO_DEST_PARAM: return "BOTH";
                case DF::SYNC_PARAM: case DF::LINK_PARAM: return "OFF";
                case DF::ENV_SRC_PARAM: return "ADSR";
                case DF::ROUTE_PARAM: return "SERIES";
                default: return "50 %";
            }
        }
        ParamQuantity* q = module->paramQuantities[p];
        float v = q->getValue();
        switch (p) {
            case DF::A_MODE_PARAM: case DF::B_MODE_PARAM: return modeName(v);
            case DF::A_SLOPE_PARAM: case DF::B_SLOPE_PARAM: { static const char* const S[3] = {"12 dB", "24 dB", "48 dB"}; return S[clamp((int) std::round(v), 0, 2)]; }
            case DF::ROUTE_PARAM: { static const char* const S[3] = {"SERIES", "PARALLEL", "STEREO"}; return S[clamp((int) std::round(v), 0, 2)]; }
            case DF::LFO_SHAPE_PARAM: { static const char* const S[4] = {"TRIANGLE", "SAW", "SQUARE", "RANDOM"}; return S[clamp((int) std::round(v), 0, 3)]; }
            case DF::LFO_DEST_PARAM: { static const char* const S[3] = {"BOTH", "FILTER A", "FILTER B"}; return S[clamp((int) std::round(v), 0, 2)]; }
            case DF::ENV_SRC_PARAM: return v > 0.5f ? "ADSR" : "FOLLOW";
            case DF::SYNC_PARAM: case DF::LINK_PARAM: return v > 0.5f ? "ON" : "OFF";
            default: break;
        }
        float dv = q->getDisplayValue();
        std::string u = q->getUnit();
        if (u == " Hz") return dv >= 1000.f ? string::f("%.2f kHz", dv / 1000.f) : dv >= 10.f ? string::f("%.0f Hz", dv) : string::f("%.2f Hz", dv);
        if (u == "%") return string::f("%.0f %%", dv);
        if (u == " ms") return dv >= 1000.f ? string::f("%.2f s", dv / 1000.f) : string::f("%.0f ms", dv);
        if (u == " oct") return string::f("%+.1f oct", dv);
        if (u == " dB") return string::f("%+.1f dB", dv);
        return up(q->getDisplayValueString() + u);
    }
    void step(int p, int dir) {
        if (!module) return;
        ParamQuantity* q = module->paramQuantities[p];
        float v = q->getValue(), lo = q->getMinValue(), hi = q->getMaxValue();
        bool sw = q->snapEnabled || p == DF::A_MODE_PARAM || p == DF::B_MODE_PARAM;
        float nv = sw ? std::round(v) + dir : v + dir * (hi - lo) / 40.f;
        q->setValue(clamp(nv, lo, hi));
    }
    // a filter's magnitude (dB) at frequency f, for the curve: the 2-pole SVF responses blended by MODE, the slope's stages
    float magDb(int f, float hz) {
        float fc = module ? (f ? module->cutBHz : module->cutAHz) : (f ? 1400.f : 1000.f);
        float res = module ? module->params[DF::A_RES_PARAM + f * 4].getValue() : 0.3f;
        float m = module ? module->params[DF::A_MODE_PARAM + f * 4].getValue() : 0.f;
        int st = module ? clamp((int) std::round(module->params[DF::A_SLOPE_PARAM + f].getValue()), 0, 2) : 1;
        float q = 0.707f + res * 6.f, w = hz / std::max(fc, 1.f), w2 = w * w;
        float den = std::sqrt((1.f - w2) * (1.f - w2) + (w / q) * (w / q));
        float lp = 1.f / den, bp = (w / q) / den, nt = std::fabs(1.f - w2) / den, hp = w2 / den;
        float g[4] = {lp, bp, nt, hp};
        int i = clamp((int) m, 0, 2);
        float t = clamp(m - i, 0.f, 1.f);
        float mag = g[i] * (1.f - t) + g[i + 1] * t;
        static const int pw[3] = {1, 2, 4};
        return 20.f * std::log10(std::max(1e-5f, std::pow(mag, (float) pw[st] * 0.5f + 0.5f)));
    }
    void drawLayer(const DrawArgs& args, int layer) override {
        OpaqueWidget::drawLayer(args, layer);
        if (layer != 1) return;
        NVGcontext* vg = args.vg;
        float W = box.size.x, H = box.size.y;
        oled::box(args, W, H);
        std::shared_ptr<window::Font> font = APP->window->uiFont;
        if (!font) return;
        nvgFontFaceId(vg, font->handle);
        auto mm = [](float v) { return mm2px(v); };
        // header: A and B, the routing / LFO / envelope
        for (int f = 0; f < 2; f++) {
            float x = mm(2.f + f * 48.f);
            int o = f * 4;
            float hz = module ? (f ? module->cutBHz : module->cutAHz) : 1000.f;
            int st = module ? clamp((int) std::round(module->params[DF::A_SLOPE_PARAM + f].getValue()), 0, 2) : 1;
            static const char* const S[3] = {"12 dB", "24 dB", "48 dB"};
            std::string s = std::string(modeName(module ? module->params[DF::A_MODE_PARAM + o].getValue() : 0.f)) + "  " + S[st] + "  " +
                            (hz >= 1000.f ? string::f("%.2f kHz", hz / 1000.f) : string::f("%.0f Hz", hz));
            nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
            nvgFontSize(vg, 7.f); nvgFillColor(vg, nztBankCol(f ? 3 : 0)); nvgText(vg, x, mm(2.3f), f ? "B" : "A", NULL);
            nvgFontSize(vg, 6.2f); nvgFillColor(vg, oled::grey(0xe1)); nvgText(vg, x + mm(3.f), mm(2.3f), s.c_str(), NULL);
        }
        {
            static const char* const RT[3] = {"SERIES", "PARALLEL", "STEREO"};
            static const char* const LS[4] = {"TRI", "SAW", "SQR", "RND"};
            int rt = module ? clamp((int) std::round(module->params[DF::ROUTE_PARAM].getValue()), 0, 2) : 0;
            int ls = module ? clamp((int) std::round(module->params[DF::LFO_SHAPE_PARAM].getValue()), 0, 3) : 0;
            bool adsr = module ? module->params[DF::ENV_SRC_PARAM].getValue() > 0.5f : false;
            std::string s = std::string(RT[rt]) + " \xc2\xb7 LFO " + LS[ls] + " \xc2\xb7 ENV " + (adsr ? "ADSR" : "FOLLOW");
            nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE);
            nvgFontSize(vg, 5.4f); nvgFillColor(vg, oled::amber()); nvgText(vg, W - mm(2.f), mm(2.3f), s.c_str(), NULL);
        }
        // the curves, 20 Hz .. 20 kHz, -30 .. +18 dB
        float cx = mm(2.f), cy = mm(kCurveY), cw = W - mm(4.f), ch = mm(kCurveH);
        nvgBeginPath(vg); nvgRect(vg, cx, cy, cw, ch); nvgFillColor(vg, nvgRGB(0x16, 0x16, 0x18)); nvgFill(vg);
        for (int k = 1; k < 6; k++) { nvgBeginPath(vg); nvgRect(vg, cx + cw * k / 6.f, cy, 0.5f, ch); nvgFillColor(vg, oled::grey(0xb4, 14)); nvgFill(vg); }
        nvgSave(vg);
        nvgScissor(vg, cx, cy, cw, ch);
        for (int f = 1; f >= 0; f--) {
            nvgBeginPath(vg);
            for (int i = 0; i <= 120; i++) {
                float u = i / 120.f, hz = 20.f * std::pow(1000.f, u);
                float db = clamp(magDb(f, hz), -30.f, 18.f);
                float x = cx + u * cw, y = cy + ch * (1.f - (db + 30.f) / 48.f);
                if (i == 0) nvgMoveTo(vg, x, y); else nvgLineTo(vg, x, y);
            }
            nvgStrokeColor(vg, nztBankCol(f ? 3 : 0)); nvgStrokeWidth(vg, 1.3f); nvgStroke(vg);
        }
        nvgRestore(vg);
        // tabs
        static const char* const T[6] = {"FILTER A", "FILTER B", "LFO", "ENVELOPE", "PHASER", "EQ \xc2\xb7 MIX"};
        float tw = (W - mm(4.f)) / 6.f;
        for (int i = 0; i < 6; i++) {
            float x = mm(2.f) + i * tw;
            bool on = i == tab;
            nvgBeginPath(vg); nvgRoundedRect(vg, x + 1.f, mm(kTabY), tw - 2.f, mm(kTabH), 1.5f);
            nvgFillColor(vg, on ? oled::acc() : nvgRGB(0x22, 0x22, 0x24)); nvgFill(vg);
            nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
            nvgFontSize(vg, 5.4f); nvgFillColor(vg, on ? oled::ink() : oled::grey(0x96));
            nvgText(vg, x + tw * 0.5f, mm(kTabY + kTabH * 0.5f), T[i], NULL);
        }
        // the lines: two columns of three
        const std::vector<Row>& R = rows(tab);
        float colW = (W - mm(4.f)) / 2.f;
        for (int i = 0; i < (int) R.size(); i++) {
            float x = mm(2.f) + (i / 3) * colW, y = mm(kRowY + (i % 3) * kRowH), h = mm(kRowH);
            nvgBeginPath(vg); nvgRect(vg, x + mm(0.6f), y + h - 0.5f, colW - mm(1.2f), 0.5f); nvgFillColor(vg, oled::grey(0xb4, 16)); nvgFill(vg);
            nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
            nvgFontSize(vg, 5.6f); nvgFillColor(vg, oled::grey(0x9a)); nvgText(vg, x + mm(1.4f), y + h * 0.5f, R[i].name, NULL);
            std::string v = show(R[i].param);
            nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE);
            nvgFontSize(vg, 6.4f); nvgFillColor(vg, oled::amber()); nvgText(vg, x + colW - mm(6.f), y + h * 0.5f, v.c_str(), NULL);
            nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
            nvgFontSize(vg, 5.f); nvgFillColor(vg, oled::acc());
            nvgText(vg, x + colW - mm(28.f), y + h * 0.5f, "\xe2\x97\x80", NULL);
            nvgText(vg, x + colW - mm(3.f), y + h * 0.5f, "\xe2\x96\xb6", NULL);
        }
    }
    int rowAt(Vec p, float* xInCol = NULL) {
        float ym = p.y / mm2px(1.f) - kRowY, xm = p.x / mm2px(1.f) - 2.f, colW = (box.size.x / mm2px(1.f) - 4.f) / 2.f;
        if (ym < 0.f || xm < 0.f) return -1;
        int r = (int) (ym / kRowH), c = (int) (xm / colW);
        if (r > 2 || c > 1) return -1;
        int i = c * 3 + r;
        if (i >= (int) rows(tab).size()) return -1;
        if (xInCol) *xInCol = xm - c * colW;
        return i;
    }
    void onButton(const ButtonEvent& e) override {
        if (e.action != GLFW_PRESS) return;
        float ym = e.pos.y / mm2px(1.f);
        if (ym >= kTabY && ym < kTabY + kTabH) {   // a tab
            if (e.button == GLFW_MOUSE_BUTTON_LEFT) tab = clamp((int) ((e.pos.x - mm2px(2.f)) / ((box.size.x - mm2px(4.f)) / 6.f)), 0, 5);
            e.consume(this);
            return;
        }
        float xc = 0.f;
        int i = rowAt(e.pos, &xc);
        if (i < 0) return;
        const Row& r = rows(tab)[i];
        float colW = (box.size.x / mm2px(1.f) - 4.f) / 2.f;
        if (e.button == GLFW_MOUSE_BUTTON_LEFT) step(r.param, xc < colW - 15.f ? -1 : 1);
        else if (e.button == GLFW_MOUSE_BUTTON_RIGHT && module) {
            ui::Menu* menu = createMenu();
            menu->addChild(createMenuLabel(r.name));
            ui::Slider* sl = new ui::Slider;
            sl->quantity = module->paramQuantities[r.param];
            sl->box.size.x = 220.f;
            menu->addChild(sl);
        }
        e.consume(this);
    }
    void onHoverScroll(const HoverScrollEvent& e) override {
        int i = rowAt(e.pos);
        if (i < 0 || e.scrollDelta.y == 0.f) { OpaqueWidget::onHoverScroll(e); return; }
        step(rows(tab)[i].param, e.scrollDelta.y > 0.f ? 1 : -1);
        e.consume(this);
    }
};

struct SynTHBloKDualFilterWidget : ModuleWidget {
    void label(float cx, float cy, const char* text) {
        DFLabel* l = createWidget<DFLabel>(mm2px(Vec(cx - 10.f, cy - 2.f)));
        l->box.size = mm2px(Vec(20.f, 4.f)); l->text = text;
        addChild(l);
    }
    SynTHBloKDualFilterWidget(DF* module) {
        setModule(module);
        setPanel(createPanel(asset::plugin(pluginInstance, "res/SynTHBloKDualFilter.svg")));
        addStdScrews(this);
        addNztFooter(this);
        addLightSwap(this, "res/SynTHBloKDualFilter.svg");   // LIGHT PANEL (Dec 5 2026): the menu's light face
        addChild(PolTitle::create("DUAL FILTER", "2 FILTERS \xC2\xB7 LFO \xC2\xB7 ENV \xC2\xB7 PHASER \xC2\xB7 EQ"));

        // THE SCREEN
        DFScreen* scr = createWidget<DFScreen>(mm2px(Vec(4.3f, 10.0f)));
        scr->box.size = mm2px(Vec(143.8f, 33.1f)); scr->module = module;
        addChild(scr);

        // the two filters: CUTOFF, RES, DRIVE, MODE + the type keys
        for (int f = 0; f < 2; f++) {
            float dx = f * 75.2f;
            int o = f * 4;
            addParam(createParamCentered<PolGK<4>>(mm2px(Vec(16.3f + dx, 63.7f)), module, DF::A_CUT_PARAM + o));
            addParam(createParamCentered<PolGK<2>>(mm2px(Vec(35.9f + dx, 60.3f)), module, DF::A_RES_PARAM + o));
            addParam(createParamCentered<PolGK<2>>(mm2px(Vec(51.1f + dx, 60.3f)), module, DF::A_DRIVE_PARAM + o));
            addParam(createParamCentered<PolGK<2>>(mm2px(Vec(66.3f + dx, 60.3f)), module, DF::A_MODE_PARAM + o));
            label(16.3f + dx, 77.0f, "CUTOFF");
            label(35.9f + dx, 69.0f, "RES"); label(51.1f + dx, 69.0f, "DRIVE"); label(66.3f + dx, 69.0f, "MODE");
            DFTypeKeys* tk = createParam<DFTypeKeys>(mm2px(Vec(29.1f + dx, 73.2f)), module, DF::A_MODE_PARAM + o);
            tk->box.size = mm2px(Vec(44.1f, 4.6f));
            addParam(tk);
        }

        // movement + mix: fixed knobs
        const int MP[6] = {DF::LFO_RATE_PARAM, DF::LFO_AMT_PARAM, DF::ENV_AMT_PARAM, DF::PH_MIX_PARAM, DF::OFFSET_PARAM, DF::MIX_PARAM};
        const char* MN[6] = {"LFO RATE", "LFO \xe2\x86\x92 CUT", "ENV AMT", "PHASER", "OFFSET", "MIX"};
        const float MX[6] = {11.5f, 28.0f, 44.6f, 61.1f, 77.6f, 94.1f};
        for (int i = 0; i < 6; i++) {
            addParam(createParamCentered<PolGK<2>>(mm2px(Vec(MX[i], 91.9f)), module, MP[i]));
            label(MX[i], 100.5f, MN[i]);
        }
        // routing keys, LINK / TRIG / SYNC
        const char* RN[3] = {"SERIES", "PARALLEL", "STEREO"};
        for (int i = 0; i < 3; i++) {
            DFRouteKey* k = createParam<DFRouteKey>(mm2px(Vec(111.8f, 84.8f + i * 6.5f)), module, DF::ROUTE_PARAM);
            k->box.size = mm2px(Vec(19.0f, 5.15f)); k->setTo = i; k->label = RN[i];
            addParam(k);
        }
        auto cell = [&](float y, int param, const char* lab) {
            oled::Cell* c = createParam<oled::Cell>(mm2px(Vec(132.4f, y)), module, param);
            c->box.size = mm2px(Vec(15.6f, 5.15f));
            c->module = module; c->label = lab; c->setTo = -1;
            addParam(c);
            return c;
        };
        cell(84.8f, DF::LINK_PARAM, "LINK")->latch = true;
        oled::Cell* trig = cell(91.3f, DF::ENV_TRIG_PARAM, "TRIG");
        trig->jack = DF::GATE_INPUT;
        if (module) trig->flash = &module->gateLit;
        oled::Cell* sync = cell(97.8f, DF::SYNC_PARAM, "SYNC");
        sync->latch = true; sync->jack = DF::SYNC_INPUT;

        // jacks: the inputs as before; the OUT plate as before, moved left with the narrower panel
        const int ins[7] = {DF::IN_L_INPUT, DF::IN_R_INPUT, DF::VOCT_INPUT, DF::CUT_A_INPUT, DF::CUT_B_INPUT, DF::SYNC_INPUT, DF::GATE_INPUT};
        for (int i = 0; i < 7; i++) addInput(createInputCentered<BlackJack>(mm2px(Vec(10.f + i * 12.8f, 113.f)), module, ins[i]));
        const int outs[4] = {DF::OUT_A_OUTPUT, DF::OUT_B_OUTPUT, DF::OUT_L_OUTPUT, DF::OUT_R_OUTPUT};
        const float SX = -65.4f;
        polOutPlate(this, 172.68f + SX, 107.95f, 212.72f + SX, 120.75f, 22)->darkCard = true;
        const float OX[4] = {177.7f + SX, 187.7f + SX, 197.7f + SX, 207.7f + SX};
        for (int i = 0; i < 4; i++) addOutput(createOutputCentered<BlackJack>(mm2px(Vec(OX[i], 113.f)), module, outs[i]));
    }
    void appendContextMenu(Menu* menu) override { addLightMenu(menu, module); }   // LIGHT PANEL (Dec 5 2026)
};

} // namespace (POLISH LOOK)

Model* modelSynTHBloKDualFilter = createModel<WithLight<SynTHBloKDualFilter>, SynTHBloKDualFilterWidget>("DualFilter");
