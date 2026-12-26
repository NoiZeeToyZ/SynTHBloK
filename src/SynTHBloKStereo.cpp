#include "plugin.hpp"
#include "BoldFont.hpp"
#include "SynTHBloK.hpp"
#include "SynTHBloKStereo.hpp"
#include <atomic>
#include "OledUi.hpp"
#include "NztSoftKey.hpp"
#include "SynTHBloKMix24.hpp"

struct SynTHBloKStereo : Module {
 SynTHBloKInternalBus localBusStereo;

    static constexpr int SPEC_SIZE = 256;
    static constexpr int SPEC_BINS = 16;

    float specBuffer[SPEC_SIZE] = {};
    int   specIndex = 0;
    float specBins[SPEC_BINS] = {};

    float modPhase = 0.f;

    static constexpr int FIELD = 256;
    float fieldL[FIELD] = {}, fieldR[FIELD] = {};
    std::atomic<int> fieldPos{0};
    int fieldSkip = 0;
    float fieldStep = 0.f;
    float viewLL = 0.f, viewRR = 0.f, viewLR = 0.f;
    std::atomic<float> viewWidth{1.f}, viewTilt{0.f}, viewGlue{1.f}, viewPhase{1.f}, viewL{0.f}, viewR{0.f};

    float sLow = 0.f;
    float envM = 0.f;
    float envS = 0.f;

    float sHF = 0.f;

    float sBufSpread[256] = {};
    int   sIdxSpread = 0;
    int   sDelaySamples = 32;

    float lpL = 0.f;
    float lpR = 0.f;

    float deqL = 0.f;
    float deqR = 0.f;

    float airL = 0.f;
    float airR = 0.f;

    float compEnv = 0.f;

    float smoothL = 0.f;
    float smoothR = 0.f;

    float lowMono = 0.f;

    float ap1 = 0.f;
    float ap2 = 0.f;
    float dBuf[64] = {};
    int dIdx = 0;

    enum ParamIds {
        WIDTH_PARAM,
        TILT_PARAM,
        AIR_PARAM,
        GLUE_PARAM,
        PUNCH_PARAM,
        CLIP_PARAM,
        OUT_LEVEL_PARAM,
        MIX_PARAM,
        MIX_MODE_PARAM,
        NUM_PARAMS
    };
    enum InputIds {
        MAIN_IN_INPUT,
        SIDECHAIN_INPUT_REMOVED,
        WIDTH_CV_INPUT,
        TILT_CV_INPUT,
        AIR_CV_INPUT,
        GLUE_CV_INPUT,
        PUNCH_CV_INPUT,
        CLIP_CV_INPUT,
        NUM_INPUTS
    };
    enum OutputIds {
        L_OUT_OUTPUT,
        R_OUT_OUTPUT,
        SIDE_OUT_OUTPUT_REMOVED,
        NUM_OUTPUTS
    };
    enum LightIds {
        MAIN_IN_INPUT_LIGHT,
        WIDTH_LIGHT,
        TILT_LIGHT,
        AIR_LIGHT,
        GLUE_LIGHT,
        PUNCH_LIGHT,
        CLIP_LIGHT,
        OUT_LIGHT,
        STATUS_LIGHT,
        ENUMS(KNOB_LED, 7 * 3),
        ENUMS(IO_LED, 5 * 3),
        NUM_LIGHTS
    };

    static void ledRamp(float w, float& r, float& g, float& b) {
        static const float C[10][3] = {
            {1.00f, 0.72f, 0.00f}, {1.00f, 0.55f, 0.00f}, {1.00f, 0.38f, 0.00f},
            {1.00f, 0.20f, 0.00f}, {1.00f, 0.04f, 0.00f}, {0.70f, 0.00f, 0.00f},
            {0.28f, 0.00f, 0.00f}, {0.16f, 0.00f, 0.00f}, {0.08f, 0.00f, 0.00f}, {0.03f, 0.00f, 0.00f}};
        float p = clamp(w, 0.f, 1.f) * 9.f;
        int i = (int)p; if (i > 8) i = 8;
        float f = p - (float)i;
        r = C[i][0] + (C[i + 1][0] - C[i][0]) * f;
        g = C[i][1] + (C[i + 1][1] - C[i][1]) * f;
        b = C[i][2] + (C[i + 1][2] - C[i][2]) * f;
    }

    inline void setParamLED(int baseId, float x) {
        float w = clamp(x, 0.f, 1.f);
        float blue   = clamp(1.f - (w * 2.f), 0.f, 1.f);
        float red    = clamp((w - 0.5f) * 2.f, 0.f, 1.f);
        float yellow = clamp(1.f - fabsf(w - 0.5f) * 2.f, 0.f, 1.f);
        float rr, gg, bb; ledRamp(w, rr, gg, bb);
        lights[baseId + 0].setSmoothBrightness(rr, 1);
        lights[baseId + 1].setSmoothBrightness(gg, 1);
        lights[baseId + 2].setSmoothBrightness(bb, 1);
    }
    inline void setSignalLED(int baseId, float v) {
        float n = clamp(v / 5.f, -1.f, 1.f);
        if (n < 0.f) {
            lights[baseId + 2].setSmoothBrightness(-n, 1);
            lights[baseId + 0].setSmoothBrightness(0.f, 1);
            lights[baseId + 1].setSmoothBrightness(0.f, 1);
        } else {
            lights[baseId + 0].setSmoothBrightness(n, 1);
            lights[baseId + 1].setSmoothBrightness(n * 0.6f, 1);
            lights[baseId + 2].setSmoothBrightness(0.f, 1);
        }
    }

    SynTHBloKStereo() {
        config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, NUM_LIGHTS);
        configInput(MAIN_IN_INPUT, "Input");
        configInput(WIDTH_CV_INPUT, "Width CV");
        configInput(TILT_CV_INPUT, "Tilt CV");
        configInput(AIR_CV_INPUT, "Air CV");
        configInput(GLUE_CV_INPUT, "Glue CV");
        configInput(PUNCH_CV_INPUT, "Punch CV");
        configInput(CLIP_CV_INPUT, "Clip CV");
        configOutput(L_OUT_OUTPUT, "Left");
        configOutput(R_OUT_OUTPUT, "Right");
        configParam(WIDTH_PARAM, 0.f, 2.f, 1.f, "Width");
        configParam(TILT_PARAM, -1.f, 1.f, 0.f, "Tilt");
        configParam(AIR_PARAM, 0.f, 1.f, 0.f, "Air");
        configParam(GLUE_PARAM, 0.f, 1.f, 0.f, "Glue");
        configParam(PUNCH_PARAM, 0.f, 1.f, 0.f, "Punch");
        configParam(CLIP_PARAM, 0.f, 1.f, 0.f, "Clip");
        configParam(OUT_LEVEL_PARAM, 0.f, 2.f, 1.f, "Output level");
        configParam(MIX_PARAM, 0.f, 1.f, 1.f, "Mix");
        configSwitch(MIX_MODE_PARAM, 0.f, 1.f, 0.f, "Mix mode", {"Pre", "Post"});
    }
    void process(const ProcessArgs& args) override {

        float dt = args.sampleTime;

        float in = inputs[MAIN_IN_INPUT].isConnected() ? inputs[MAIN_IN_INPUT].getVoltage() : 0.f;

        float dryL = in;
        float dryR = in;

        float mixRaw = params[MIX_PARAM].getValue();
        float mix = powf(mixRaw, 3.f);

        int mixMode = (int)params[MIX_MODE_PARAM].getValue();

        if (mixMode == 0) {
            in = dryL * (1.f - mix) + in * mix;
        }

        float width = params[WIDTH_PARAM].getValue();
        if (inputs[WIDTH_CV_INPUT].isConnected())
            width += inputs[WIDTH_CV_INPUT].getVoltage() * 0.2f;
        width = clamp(width, 0.f, 2.f);

        float tilt = params[TILT_PARAM].getValue();
        if (inputs[TILT_CV_INPUT].isConnected())
            tilt += inputs[TILT_CV_INPUT].getVoltage() * 0.2f;
        tilt = clamp(tilt, -1.f, 1.f);

        float air = params[AIR_PARAM].getValue();
        if (inputs[AIR_CV_INPUT].isConnected())
            air += inputs[AIR_CV_INPUT].getVoltage() * 0.2f;
        air = clamp(air, 0.f, 1.f);

        float glue = params[GLUE_PARAM].getValue();
        if (inputs[GLUE_CV_INPUT].isConnected())
            glue += inputs[GLUE_CV_INPUT].getVoltage() * 0.2f;
        glue = clamp(glue, 0.f, 1.f);

        float punch = params[PUNCH_PARAM].getValue();
        if (inputs[PUNCH_CV_INPUT].isConnected())
            punch += inputs[PUNCH_CV_INPUT].getVoltage() * 0.2f;
        punch = clamp(punch, 0.f, 1.f);

        float clip = params[CLIP_PARAM].getValue();
        if (inputs[CLIP_CV_INPUT].isConnected())
            clip += inputs[CLIP_CV_INPUT].getVoltage() * 0.2f;
        clip = clamp(clip, 0.f, 1.f);

        float outLevel = params[OUT_LEVEL_PARAM].getValue();
        outLevel = clamp(outLevel, 0.f, 2.f);

        modPhase += 0.3f * dt;
        if (modPhase > 1.f) modPhase -= 1.f;
        float mod = sinf(2.f * M_PI * modPhase);

        float x = in;

        float ap1Out = x + 0.45f * ap1;
        ap1 = x - 0.45f * ap1Out;

        float ap2Out = ap1Out + 0.35f * ap2;
        ap2 = ap1Out - 0.35f * ap2Out;

        float delay = 0.0003f + 0.0002f * mod;
        dBuf[dIdx] = ap2Out;
        int tap = dIdx - (int)(delay / dt);
        tap &= 63;
        float dOut = dBuf[tap];
        dIdx = (dIdx + 1) & 63;

        float S = dOut * 0.6f;
        float M = in;

        float fcLow = 200.f;
        float cLowW = expf(-2.f * M_PI * fcLow * dt);
        sLow = (1.f - cLowW) * S + cLowW * sLow;
        float sHigh = S - sLow;

        float normW = clamp(width * 0.5f, 0.f, 1.f);
        float widthLow  = 0.1f + 0.3f * (1.f - normW);
        float widthHigh = 0.6f + 1.4f * normW;

        S = sLow * widthLow + sHigh * widthHigh;

        float atkMs = 2.0f, relMs = 80.0f;
        float atk = expf(-1.f / (0.001f * atkMs / dt));
        float rel = expf(-1.f / (0.001f * relMs / dt));

        float absM = fabsf(M);
        envM = (absM > envM) ? atk * envM + (1.f - atk) * absM
                             : rel * envM + (1.f - rel) * absM;

        float absS2 = fabsf(S);
        envS = (absS2 > envS) ? atk * envS + (1.f - atk) * absS2
                              : rel * envS + (1.f - rel) * absS2;

        float transM = M - envM * ((M >= 0.f) ? 1.f : -1.f);
        float transS = S - envS * ((S >= 0.f) ? 1.f : -1.f);

        float midTransGain  = 0.5f + punch * 1.0f;
        float sideTransGain = 0.5f + punch * 1.5f;

        M += transM * (midTransGain  - 1.f);
        S += transS * (sideTransGain - 1.f);

        float fcHF = 4000.f;
        float cHF = expf(-2.f * M_PI * fcHF * dt);
        sHF = (1.f - cHF) * S + cHF * sHF;
        float sHFband = S - sHF;

        float harmAmt = air * 0.15f;
        float sSat = tanhf(sHFband * 2.2f);
        S += sSat * harmAmt;

        float spreadMs = 0.8f + normW * 1.0f;
        int desiredSamples = (int)(spreadMs * 0.001f / dt + 0.5f);
        desiredSamples = clamp(desiredSamples, 1, 255);
        sDelaySamples = desiredSamples;

        int readIdxS = (sIdxSpread - sDelaySamples) & 255;
        float sDelayed = sBufSpread[readIdxS];
        sBufSpread[sIdxSpread] = S;
        sIdxSpread = (sIdxSpread + 1) & 255;

        float spreadMix = 0.15f + 0.35f * normW;
        S = S * (1.f - spreadMix) + sDelayed * spreadMix;

        float L = M + S;
        float R = M - S;

        float fcTilt = 1600.f;
        float cTilt = expf(-2.f * M_PI * fcTilt * dt);

        lpL = (1.f - cTilt) * L + cTilt * lpL;
        lpR = (1.f - cTilt) * R + cTilt * lpR;

        float hpL = L - lpL;
        float hpR = R - lpR;

        float tiltGain = tilt * 0.8f;
        L = lpL * (1.f - tiltGain) + hpL * (1.f + tiltGain);
        R = lpR * (1.f - tiltGain) + hpR * (1.f + tiltGain);

        float fcDeq = 4000.f;
        float cDeq = expf(-2.f * M_PI * fcDeq * dt);

        deqL = (1.f - cDeq) * L + cDeq * deqL;
        deqR = (1.f - cDeq) * R + cDeq * deqR;

        float harshL = L - deqL;
        float harshR = R - deqR;

        float deqAmt = 0.08f;
        L -= harshL * deqAmt;
        R -= harshR * deqAmt;

        float airFreq = 12000.f;
        float cAir = expf(-2.f * M_PI * airFreq * dt);

        airL = (1.f - cAir) * L + cAir * airL;
        airR = (1.f - cAir) * R + cAir * airR;

        float airAmt = air * 0.5f;
        float excite = air * 0.15f;

        L += (L - airL) * airAmt + excite * (L - airL);
        R += (R - airR) * airAmt + excite * (R - airR);

        float detector = fabsf(0.5f * (L + R));
        float atkComp = 0.001f;
        float relComp = 0.050f;

        if (detector > compEnv)
            compEnv += atkComp * (detector - compEnv);
        else
            compEnv += relComp * (detector - compEnv);

        float threshold = 0.5f;
        float ratio = 2.f + glue * 6.f;
        float gain = 1.f;

        if (compEnv > threshold) {
            float over = compEnv - threshold;
            float reduced = threshold + over / ratio;
            float gainReduction = (compEnv > 1e-6f) ? (reduced / compEnv) : 1.f;
            gain = gainReduction;
        }

        float glueGain = 1.f + glue * (gain - 1.f);
        L *= glueGain;
        R *= glueGain;

        float makeup = 1.f + glue * 0.15f;
        L *= makeup;
        R *= makeup;

        float atkPunch = 0.0005f;
        float relPunch = 0.02f;

        if (L > smoothL)
            smoothL += atkPunch * (L - smoothL);
        else
            smoothL += relPunch * (L - smoothL);

        if (R > smoothR)
            smoothR += atkPunch * (R - smoothR);
        else
            smoothR += relPunch * (R - smoothR);

        float transientL = L - smoothL;
        float transientR = R - smoothR;

        L += transientL * punch;
        R += transientR * punch;

        float drive = 1.f + clip * 3.f;
        float asym = 0.02f * clip;

        float satL = tanhf((L + asym) * drive);
        float satR = tanhf((R - asym) * drive);

        L = satL;
        R = satR;

        float lowCut = 120.f;
        float cLow = expf(-2.f * M_PI * lowCut * dt);

        lowMono = (1.f - cLow) * (0.5f * (L + R)) + cLow * lowMono;

        float highLL = L - lowMono;
        float highRR = R - lowMono;

        L = lowMono + highLL;
        R = lowMono + highRR;

        float widenHF = 1.f + width * 0.05f;
        L += highLL * (widenHF - 1.f);
        R += highRR * (widenHF - 1.f);

        float mLim = 0.5f * (L + R);
        float sLim = 0.5f * (L - R);
        float peakMS = fmaxf(fabsf(mLim), fabsf(sLim));
        float ceiling = 0.95f;

        if (peakMS > ceiling && peakMS > 0.f) {
            float g = ceiling / peakMS;
            mLim *= g;
            sLim *= g;
        }

        if (mixMode == 0) {
            L = dryL * (1.f - mix) + L * mix;
            R = dryR * (1.f - mix) + R * mix;
        }
        else {
            L = L * mix + dryL * (1.f - mix);
            R = R * mix + dryR * (1.f - mix);
        }

        if (mixMode == 1) {
            L = dryL * (1.f - mix) + L * mix;
            R = dryR * (1.f - mix) + R * mix;
        }

        L *= outLevel;
        R *= outLevel;

        outputs[L_OUT_OUTPUT].setVoltage(L);
        outputs[R_OUT_OUTPUT].setVoltage(R);

        bool hasAudioSource =
            inputs[MAIN_IN_INPUT].isConnected() &&
            fabsf(in) > 1e-6f;

        if (!hasAudioSource) {
            for (int i = 0; i < SPEC_BINS; ++i)
                specBins[i] = 0.f;
            specIndex = 0;
        }
        else {
            float mono = 0.5f * (localBusStereo.L[0] + localBusStereo.R[0]);
            specBuffer[specIndex++] = mono;

            if (specIndex >= SPEC_SIZE) {
                specIndex = 0;

                int binSize = SPEC_SIZE / SPEC_BINS;

                for (int b = 0; b < SPEC_BINS; b++) {
                    float sum = 0.f;
                    int start = b * binSize;
                    int end   = start + binSize;

                    for (int i = start; i < end; i++)
                        sum += fabsf(specBuffer[i]);

                    specBins[b] = sum / binSize;
                }
            }
        }

        float widthKnob  = params[WIDTH_PARAM].getValue();
        float tiltKnob   = params[TILT_PARAM].getValue();
        float airKnob    = params[AIR_PARAM].getValue();
        float glueKnob   = params[GLUE_PARAM].getValue();
        float punchKnob  = params[PUNCH_PARAM].getValue();
        float clipKnob   = params[CLIP_PARAM].getValue();
        float outKnob    = params[OUT_LEVEL_PARAM].getValue();

        float widthCV  = inputs[WIDTH_CV_INPUT].isConnected()  ? fabsf(inputs[WIDTH_CV_INPUT].getVoltage())  * 0.1f : 0.f;
        float tiltCV   = inputs[TILT_CV_INPUT].isConnected()   ? fabsf(inputs[TILT_CV_INPUT].getVoltage())   * 0.1f : 0.f;
        float airCV    = inputs[AIR_CV_INPUT].isConnected()    ? fabsf(inputs[AIR_CV_INPUT].getVoltage())    * 0.1f : 0.f;
        float glueCV   = inputs[GLUE_CV_INPUT].isConnected()   ? fabsf(inputs[GLUE_CV_INPUT].getVoltage())   * 0.1f : 0.f;
        float punchCV  = inputs[PUNCH_CV_INPUT].isConnected()  ? fabsf(inputs[PUNCH_CV_INPUT].getVoltage())  * 0.1f : 0.f;
        float clipCV   = inputs[CLIP_CV_INPUT].isConnected()   ? fabsf(inputs[CLIP_CV_INPUT].getVoltage())   * 0.1f : 0.f;

        float bw = clamp(widthKnob  * 0.5f + widthCV, 0.f, 1.f);
        float bt = clamp((tiltKnob + 1.f) * 0.5f + tiltCV, 0.f, 1.f);
        float ba = clamp(airKnob    + airCV, 0.f, 1.f);
        float bg = clamp(glueKnob   + glueCV, 0.f, 1.f);
        float bp = clamp(punchKnob  + punchCV, 0.f, 1.f);
        float bc = clamp(clipKnob   + clipCV, 0.f, 1.f);
        float bo = clamp(outKnob * 0.5f, 0.f, 1.f);

        lights[WIDTH_LIGHT].setBrightness(bw);
        lights[TILT_LIGHT].setBrightness(bt);
        lights[AIR_LIGHT].setBrightness(ba);
        lights[GLUE_LIGHT].setBrightness(bg);
        lights[PUNCH_LIGHT].setBrightness(bp);
        lights[CLIP_LIGHT].setBrightness(bc);
        lights[OUT_LIGHT].setBrightness(bo);
        {
            const float kv[7] = {bw, bt, ba, bg, bp, bc, bo};
            for (int i = 0; i < 7; i++) setParamLED(KNOB_LED + i * 3, kv[i]);
            setSignalLED(IO_LED + 0 * 3, in);
            setSignalLED(IO_LED + 2 * 3, L);
            setSignalLED(IO_LED + 3 * 3, R);
        }

        localBusStereo.L[0] = L;
        localBusStereo.R[0] = R;

        const float fall = dt / 0.3f, avg = std::min(1.f, dt / 0.08f);
        viewL.store(std::max(fabsf(L), viewL.load(std::memory_order_relaxed) * (1.f - std::min(1.f, fall))), std::memory_order_relaxed);
        viewR.store(std::max(fabsf(R), viewR.load(std::memory_order_relaxed) * (1.f - std::min(1.f, fall))), std::memory_order_relaxed);
        viewLL += avg * (L * L - viewLL);
        viewRR += avg * (R * R - viewRR);
        viewLR += avg * (L * R - viewLR);
        viewWidth.store(width, std::memory_order_relaxed);
        viewTilt.store(tilt, std::memory_order_relaxed);
        viewGlue.store(glueGain, std::memory_order_relaxed);
        if (++fieldSkip >= std::max(1, (int) ((0.0001f + 0.0003f * fieldStep) / dt))) {
            fieldSkip = 0;
            fieldStep += 0.618034f;
            if (fieldStep >= 1.f)
                fieldStep -= 1.f;
            const float e = sqrtf(viewLL * viewRR);
            viewPhase.store(e > 1e-8f ? clamp(viewLR / e, -1.f, 1.f) : 1.f, std::memory_order_relaxed);
            const int w = fieldPos.load(std::memory_order_relaxed);
            fieldL[w] = L;
            fieldR[w] = R;
            fieldPos.store((w + 1) % FIELD, std::memory_order_release);
        }
    }

};

struct HaloLight : app::ModuleLightWidget {
    HaloLight() {
        box.size = Vec(28.f, 28.f);
    }
    void draw(const DrawArgs& args) override {
        if (!module)
            return;

        float b = 0.f;
        if (firstLightId >= 0)
            b = module->lights[firstLightId].value;

        float t = clamp(powf(b, 0.40f), 0.f, 1.f);
        t = t * 0.90f;

        NVGcolor g[24] = {
            nvgRGBf(1.00f, 0.03f, 0.03f),
            nvgRGBf(1.00f, 0.05f, 0.03f),
            nvgRGBf(1.00f, 0.08f, 0.03f),
            nvgRGBf(1.00f, 0.12f, 0.03f),
            nvgRGBf(1.00f, 0.16f, 0.03f),
            nvgRGBf(1.00f, 0.20f, 0.03f),
            nvgRGBf(1.00f, 0.24f, 0.03f),
            nvgRGBf(1.00f, 0.28f, 0.03f),

            nvgRGBf(1.00f, 0.34f, 0.03f),
            nvgRGBf(1.00f, 0.40f, 0.03f),
            nvgRGBf(1.00f, 0.46f, 0.03f),
            nvgRGBf(1.00f, 0.52f, 0.03f),
            nvgRGBf(1.00f, 0.58f, 0.04f),
            nvgRGBf(1.00f, 0.62f, 0.05f),
            nvgRGBf(1.00f, 0.66f, 0.06f),
            nvgRGBf(1.00f, 0.70f, 0.07f),

            nvgRGBf(1.00f, 0.74f, 0.10f),
            nvgRGBf(1.00f, 0.78f, 0.13f),
            nvgRGBf(1.00f, 0.82f, 0.16f),
            nvgRGBf(1.00f, 0.86f, 0.20f),
            nvgRGBf(1.00f, 0.89f, 0.24f),
            nvgRGBf(1.00f, 0.92f, 0.28f),

            nvgRGBf(1.00f, 0.94f, 0.33f),
            nvgRGBf(1.00f, 0.97f, 0.38f)
        };

        float seg = t * 23.0f;
        int i = (int)seg;
        float k = seg - i;

        NVGcolor c;
        if (i >= 23)
            c = g[23];
        else
            c = nvgRGBf(
                g[i].r + (g[i+1].r - g[i].r) * k,
                g[i].g + (g[i+1].g - g[i].g) * k,
                g[i].b + (g[i+1].b - g[i].b) * k
            );

        float fire =
            0.90f +
            0.12f * sinf(80.f * t + 25.f * b) +
            0.06f * sinf(14.f * t + 3.f * b) +
            0.04f * sinf(200.f * b);

        float bloom = powf(b, 1.3f) * 2.0f;
        float alpha = clamp(0.55f + bloom * 0.45f, 0.f, 1.f) * fire;

        float shimmer = 0.02f * sinf(150.f * b + t * 10.f);
        float r = 13.f + shimmer + bloom * 0.30f;

        nvgSave(args.vg);

        float cx = box.size.x * 0.5f;
        float cy = box.size.y * 0.5f;

        nvgBeginPath(args.vg);
        nvgCircle(args.vg, cx, cy, r);
        nvgStrokeWidth(args.vg, 2.0f);
        nvgStrokeColor(args.vg, c);
        nvgGlobalAlpha(args.vg, alpha);
        nvgStroke(args.vg);

        nvgBeginPath(args.vg);
        nvgCircle(args.vg, cx, cy, r * 0.65f);
        nvgStrokeWidth(args.vg, 1.5f);
        nvgStrokeColor(args.vg, nvgRGBf(1.0f, 0.88f, 0.30f));
        nvgGlobalAlpha(args.vg, alpha * 0.45f);
        nvgStroke(args.vg);

        nvgRestore(args.vg);
    }
};

namespace {

template <int K>
struct PolGK : nztgk::GrayKnob<K> {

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
        nztStrokeColorMapped(args.vg, nvgRGBA(0xb4, 0xb4, 0xb4, 40));
        nvgStroke(args.vg);
        if (v > 0.001f) {
            nvgBeginPath(args.vg);
            nvgArc(args.vg, cx, cy, this->ringR, a0, a0 + (a1 - a0) * v, NVG_CW);
            nvgStrokeColorRaw(args.vg, nvgRGB(0xff, 0x7a, 0x00));
            nvgStroke(args.vg);
        }
    }
};

struct PolOutPlate : NztOutPlate {
    void draw(const DrawArgs& a) override {
        const float r = mm2px(1.f);
        nztPlateFill(a.vg, box.size, r, lift, light && !darkCard);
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

struct PolTitleN : TransparentWidget {
    const char* name = "";
    const char* desc = "";
    void draw(const DrawArgs& args) override {
        nztHeaderTitle(args.vg, this, name, desc);
    }
    static PolTitleN* create(app::ModuleWidget* mw, const char* name, const char* desc) {
        PolTitleN* t = createWidget<PolTitleN>(Vec(0.f, 0.f));
        t->box.size = Vec(mw->box.size.x, mm2px(7.f));
        t->name = name; t->desc = desc;
        mw->addChild(t);
        return t;
    }
};
}

namespace oled {
static inline NVGcolor acc(int a = 255) { return shift(nvgRGBA(0xff, 0x7a, 0x00, a)); }
}
typedef BlackJack PTJack;
struct PTRandBtn : app::ParamWidget {};
template <class M>
struct PTLoopArrow : app::ParamWidget {
    float flash = 0.f;
    int dir = 1;
};
#include "NztLook.hpp"
#include "NztWordKey.hpp"

struct StereoFieldDisplay : TransparentWidget {
    SynTHBloKStereo* module = nullptr;

    void draw(const DrawArgs& args) override {
        NztKeepDark keepDark;
        NztAccentOff none;
        fsHole(args.vg, 0.f, 0.f, box.size.x, box.size.y, 2.f);
        nztGlass(args.vg, box.size.x, box.size.y);
    }
    static void bar(NVGcontext* vg, float x, float y, float w, float h, NVGcolor c) {
        nvgBeginPath(vg);
        nvgRect(vg, x, y, w, h);
        nvgFillColorRaw(vg, c);
        nvgFill(vg);
    }
    void field(NVGcontext* vg, float cx, float cy, float rad) {
        const NVGcolor line = nvgRGB(0x3a, 0x3a, 0x3a);
        nvgStrokeWidth(vg, 0.6f);
        nvgStrokeColorRaw(vg, line);
        for (float k : {0.5f, 1.f}) {
            nvgBeginPath(vg);
            nvgArc(vg, cx, cy, rad * k, (float) M_PI, 2.f * (float) M_PI, NVG_CW);
            nvgStroke(vg);
        }
        for (float a : {-45.f, 0.f, 45.f}) {
            const float t = a * (float) M_PI / 180.f;
            nvgBeginPath(vg);
            nvgMoveTo(vg, cx, cy);
            nvgLineTo(vg, cx + sinf(t) * rad, cy - cosf(t) * rad);
            nvgStroke(vg);
        }
        nvgBeginPath(vg);
        nvgMoveTo(vg, cx - rad, cy);
        nvgLineTo(vg, cx + rad, cy);
        nvgStroke(vg);

        const int N = SynTHBloKStereo::FIELD;
        float l[SynTHBloKStereo::FIELD], r[SynTHBloKStereo::FIELD], top = 0.05f;
        const int w = module ? module->fieldPos.load(std::memory_order_acquire) : 0;
        for (int i = 0; i < N; i++) {
            if (module) {
                l[i] = module->fieldL[(w + i) % N];
                r[i] = module->fieldR[(w + i) % N];
            } else {
                const float t = i * 0.0245f, env = 0.35f + 0.65f * fabsf(sinf(i * 0.031f));
                const float m = env * sinf(t * 7.f), q = env * 0.62f * sinf(t * 11.f + 0.8f) * (0.6f + 0.4f * sinf(i * 0.7f));
                l[i] = m + q;
                r[i] = m - q;
            }
            top = std::max(top, sqrtf(l[i] * l[i] + r[i] * r[i]));
        }
        const int STEPS = 6;
        for (int b = 0; b < STEPS; b++) {
            nvgBeginPath(vg);
            int n = 0;
            for (int i = b * N / STEPS; i < (b + 1) * N / STEPS; i++) {
                float m = (l[i] + r[i]) * 0.7071f / top, q = (l[i] - r[i]) * 0.7071f / top;
                if (m * m + q * q < 1e-4f) continue;
                if (m < 0.f) { m = -m; q = -q; }
                nvgCircle(vg, cx - q * rad * 0.97f, cy - m * rad * 0.97f, 0.75f);
                n++;
            }
            if (!n) continue;
            NVGcolor c = nztFire(0.35f + 0.55f * b / (STEPS - 1), 70 + 185 * b / (STEPS - 1));
            nvgFillColorRaw(vg, c);
            nvgFill(vg);
        }
    }
    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer != 1) return;
        NztKeepDark keepDark;
        NztAccentOff none;
        NVGcontext* vg = args.vg;
        const float W = box.size.x, H = box.size.y;
        std::shared_ptr<window::Font> font = APP->window->uiFont;
        if (!font) return;
        nvgFontFaceId(vg, font->handle);
        nvgTextLetterSpacing(vg, 0.f);
        auto put = [&](float x, float y, const char* s, int align, float size, NVGcolor c) {
            nvgFontSize(vg, size);
            nvgTextAlign(vg, align | NVG_ALIGN_MIDDLE);
            nvgFillColorRaw(vg, c);
            nvgText(vg, x, y, s, NULL);
        };
        const NVGcolor org = nvgRGB(0xff, 0x7a, 0x00), dim = nvgRGB(0x26, 0x26, 0x26);
        const float width = module ? module->viewWidth.load() : 1.2f, tilt = module ? module->viewTilt.load() : 0.15f;
        const float glue = module ? module->viewGlue.load() : 0.76f, phase = module ? module->viewPhase.load() : 0.42f;
        const float lv[2] = {module ? module->viewL.load() : 0.72f, module ? module->viewR.load() : 0.6f};

        const float rad = W * 0.262f, cx = 6.f + rad, cy = H - 8.f;
        field(vg, cx, cy, rad);
        put(cx - rad * 0.7071f - 3.f, cy - rad * 0.7071f - 3.5f, "L", NVG_ALIGN_CENTER, 6.f, kNztSnow);
        put(cx + rad * 0.7071f + 3.f, cy - rad * 0.7071f - 3.5f, "R", NVG_ALIGN_CENTER, 6.f, kNztSnow);
        put(6.f, 5.f + (H - 10.f) / 12.f, "STEREO FIELD", NVG_ALIGN_LEFT, 6.f, kNztSnow);

        const float x0 = cx + rad + 7.f, x1 = W - 5.f, bx = x0 + 22.f, bw = x1 - 20.f - bx, step = (H - 10.f) / 6.f;
        char buf[16];
        auto row = [&](int i) { return 5.f + step * (i + 0.5f); };
        auto name = [&](int i, const char* s) { put(x0, row(i), s, NVG_ALIGN_LEFT, 6.f, kNztSnow); };
        auto value = [&](int i, const char* s) { put(x1, row(i), s, NVG_ALIGN_RIGHT, 7.f, kNztSnow); };
        auto from = [&](int i, float a, float b, NVGcolor c) {
            const float y = row(i) - 1.75f, lo = clamp(std::min(a, b), 0.f, 1.f), hi = clamp(std::max(a, b), 0.f, 1.f);
            bar(vg, bx, y, bw, 3.5f, dim);
            bar(vg, bx + bw * lo, y, std::max(bw * (hi - lo), 0.8f), 3.5f, c);
        };
        name(0, "WIDTH");
        from(0, 0.f, width * 0.5f, org);
        snprintf(buf, sizeof(buf), "%d%%", (int) std::round(width * 100.f));
        value(0, buf);
        name(1, "TILT");
        from(1, 0.5f, 0.5f + tilt * 0.5f, org);
        snprintf(buf, sizeof(buf), "%+d", (int) std::round(tilt * 100.f));
        value(1, std::fabs(tilt) < 0.005f ? "0" : buf);
        const float red = -20.f * std::log10(std::max(glue, 0.001f));
        name(2, "GLUE");
        from(2, 0.f, red / 12.f, nztFire(0.35f, 255));
        snprintf(buf, sizeof(buf), "-%.1f", red);
        value(2, red < 0.05f ? "0.0" : buf);
        name(3, "PHASE");
        from(3, 0.5f, 0.5f + phase * 0.5f, phase < 0.f ? nvgRGB(0xe0, 0x30, 0x20) : org);
        snprintf(buf, sizeof(buf), "%+.2f", phase);
        value(3, buf);
        for (int c = 0; c < 2; c++) {
            const float db = 20.f * std::log10(std::max(lv[c], 0.0001f)), v = clamp((db + 36.f) / 42.f, 0.f, 1.f), y = row(4 + c) - 1.75f;
            name(4 + c, c ? "OUT R" : "OUT L");
            const int cells = 18;
            const float cw = (x1 - bx) / cells;
            for (int k = 0; k < cells; k++) bar(vg, bx + k * cw, y, cw - 0.8f, 3.5f, (k + 0.5f) / cells <= v ? nztFire(0.9f - 0.65f * k / (cells - 1), 255) : dim);
        }
    }
};

struct SynTHBloKStereoWidget : ModuleWidget {
    SynTHBloKStereoWidget(SynTHBloKStereo* module) {
        setModule(module);
        setPanel(APP->window->loadSvg(asset::plugin(pluginInstance, "res/SynTHBloKStereo.svg")));

        using namespace rack::componentlibrary;

        addStdScrews(this);
        addNztFooter(this);
        addLightSwap(this, "res/SynTHBloKStereo.svg");
        PolTitleN::create(this, "STEREO PHASER", "WIDTH \xC2\xB7 TILT \xC2\xB7 GLUE \xC2\xB7 CLIP");
        polOutPlate(this, 36.4f, 108.9f, 57.6f, 122.3f);

addParam(createParamCentered<PolGK<0>>(mm2px(Vec(49.96f, 99.8f)), module, SynTHBloKStereo::MIX_PARAM));
addInput(createInputCentered<BlackJack>(mm2px(Vec(11.f, 113.6f)), module, SynTHBloKStereo::MAIN_IN_INPUT));

addParam(createParamCentered<PolGK<2>>(mm2px(Vec(30.48f, 47.8f)), module, SynTHBloKStereo::WIDTH_PARAM));
addInput(createInputCentered<BlackJack>(mm2px(Vec(30.48f, 58.1f)), module, SynTHBloKStereo::WIDTH_CV_INPUT));

addParam(createParamCentered<PolGK<2>>(mm2px(Vec(11.f, 47.8f)), module, SynTHBloKStereo::TILT_PARAM));
addInput(createInputCentered<BlackJack>(mm2px(Vec(11.f, 58.1f)), module, SynTHBloKStereo::TILT_CV_INPUT));

addParam(createParamCentered<PolGK<2>>(mm2px(Vec(49.96f, 47.8f)), module, SynTHBloKStereo::AIR_PARAM));
addInput(createInputCentered<BlackJack>(mm2px(Vec(49.96f, 58.1f)), module, SynTHBloKStereo::AIR_CV_INPUT));

addParam(createParamCentered<PolGK<2>>(mm2px(Vec(11.f, 73.8f)), module, SynTHBloKStereo::GLUE_PARAM));
addInput(createInputCentered<BlackJack>(mm2px(Vec(11.f, 84.1f)), module, SynTHBloKStereo::GLUE_CV_INPUT));

addParam(createParamCentered<PolGK<2>>(mm2px(Vec(30.48f, 73.8f)), module, SynTHBloKStereo::PUNCH_PARAM));
addInput(createInputCentered<BlackJack>(mm2px(Vec(30.48f, 84.1f)), module, SynTHBloKStereo::PUNCH_CV_INPUT));

addParam(createParamCentered<PolGK<2>>(mm2px(Vec(49.96f, 73.8f)), module, SynTHBloKStereo::CLIP_PARAM));
addInput(createInputCentered<BlackJack>(mm2px(Vec(49.96f, 84.1f)), module, SynTHBloKStereo::CLIP_CV_INPUT));

addParam(createParamCentered<PolGK<2>>(mm2px(Vec(30.48f, 99.8f)), module, SynTHBloKStereo::OUT_LEVEL_PARAM));

addOutput(createOutputCentered<BlackJack>(mm2px(Vec(42.f, 113.6f)), module, SynTHBloKStereo::L_OUT_OUTPUT));
addOutput(createOutputCentered<BlackJack>(mm2px(Vec(52.f, 113.6f)), module, SynTHBloKStereo::R_OUT_OUTPUT));

addChild(createLightCentered<TinyLight<RedGreenBlueLight>>(mm2px(Vec(11.f, 54.0f)), module, SynTHBloKStereo::KNOB_LED + 1 * 3));
addChild(createLightCentered<TinyLight<RedGreenBlueLight>>(mm2px(Vec(30.48f, 54.0f)), module, SynTHBloKStereo::KNOB_LED + 0 * 3));
addChild(createLightCentered<TinyLight<RedGreenBlueLight>>(mm2px(Vec(49.96f, 54.0f)), module, SynTHBloKStereo::KNOB_LED + 2 * 3));
addChild(createLightCentered<TinyLight<RedGreenBlueLight>>(mm2px(Vec(11.f, 80.0f)), module, SynTHBloKStereo::KNOB_LED + 3 * 3));
addChild(createLightCentered<TinyLight<RedGreenBlueLight>>(mm2px(Vec(30.48f, 80.0f)), module, SynTHBloKStereo::KNOB_LED + 4 * 3));
addChild(createLightCentered<TinyLight<RedGreenBlueLight>>(mm2px(Vec(49.96f, 80.0f)), module, SynTHBloKStereo::KNOB_LED + 5 * 3));
addChild(createLightCentered<TinyLight<RedGreenBlueLight>>(mm2px(Vec(30.48f, 106.0f)), module, SynTHBloKStereo::KNOB_LED + 6 * 3));
addChild(createLightCentered<TinyLight<RedGreenBlueLight>>(mm2px(Vec(11.f, 121.3f)), module, SynTHBloKStereo::IO_LED + 0 * 3));
addChild(createLightCentered<TinyLight<RedGreenBlueLight>>(mm2px(Vec(42.f, 121.3f)), module, SynTHBloKStereo::IO_LED + 2 * 3));
addChild(createLightCentered<TinyLight<RedGreenBlueLight>>(mm2px(Vec(52.f, 121.3f)), module, SynTHBloKStereo::IO_LED + 3 * 3));

StereoFieldDisplay* oled = new StereoFieldDisplay;
oled->module = module;
oled->box.pos = mm2px(Vec(3.5f, 9.9f));
oled->box.size = mm2px(Vec(53.96f, 25.2f));
addChild(oled);

    }
    void appendContextMenu(Menu* menu) override { addLightMenu(menu, module); }
};

Model* modelSynTHBloKStereo =
    createModel<WithLight<SynTHBloKStereo>, SynTHBloKStereoWidget>("Stereo");
