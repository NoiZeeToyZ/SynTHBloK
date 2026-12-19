#pragma once

namespace gritp {

struct Preset {
    const char* name;
    float style, low, mid, high, xLow, xHigh, wobble, tone, mix;
};

static const Preset kPresets[] = {

    {"WARM TAPE",      0.12f, 0.10f, 0.40f, 0.05f, 180.f, 2500.f, 0.35f, -0.25f, 0.80f},
    {"DUB TAPE",       0.08f, 0.15f, 0.45f, 0.00f, 150.f, 2000.f, 0.50f, -0.40f, 0.90f},
    {"GLUE",           0.30f, 0.00f, 0.25f, 0.10f, 200.f, 2000.f, 0.05f,  0.00f, 0.60f},
    {"MID CRUNCH",     0.55f, 0.00f, 0.60f, 0.20f, 200.f, 2000.f, 0.00f,  0.10f, 1.00f},
    {"INDUSTRIAL",     0.70f, 0.05f, 0.70f, 0.30f, 220.f, 2200.f, 0.00f,  0.00f, 1.00f},
    {"HARDCORE",       0.85f, 0.10f, 0.80f, 0.35f, 180.f, 2500.f, 0.00f,  0.10f, 1.00f},
    {"GABBER",         1.00f, 0.20f, 0.90f, 0.40f, 150.f, 3000.f, 0.00f,  0.15f, 1.00f},
};
static const int kNumPresets = (int) (sizeof(kPresets) / sizeof(kPresets[0]));

}
