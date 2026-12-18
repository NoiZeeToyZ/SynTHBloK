#pragma once
// GRIT factory presets (Nov 12 2026). Shared by the module's Presets menu and RANDROYD (which picks one per genre), so
// a track's GRIT is always a setting a user can pick by hand too. No Rack headers. New presets go at the END (RANDROYD
// and genres.json store the number).
namespace gritp {

struct Preset {
    const char* name;
    float style, low, mid, high, xLow, xHigh, wobble, tone, mix;
};

static const Preset kPresets[] = {
    //  name           style low   mid   high  xLow  xHigh wobble tone   mix
    {"WARM TAPE",      0.12f, 0.10f, 0.40f, 0.05f, 180.f, 2500.f, 0.35f, -0.25f, 0.80f},   // lo-fi, chill: round mids, a little wow
    {"DUB TAPE",       0.08f, 0.15f, 0.45f, 0.00f, 150.f, 2000.f, 0.50f, -0.40f, 0.90f},   // dub, dub techno: dark, wobbly, thick
    {"GLUE",           0.30f, 0.00f, 0.25f, 0.10f, 200.f, 2000.f, 0.05f,  0.00f, 0.60f},   // a light sheen on anything
    {"MID CRUNCH",     0.55f, 0.00f, 0.60f, 0.20f, 200.f, 2000.f, 0.00f,  0.10f, 1.00f},   // industrial techno, EBM: drive in the mids
    {"INDUSTRIAL",     0.70f, 0.05f, 0.70f, 0.30f, 220.f, 2200.f, 0.00f,  0.00f, 1.00f},   // industrial: dense, grinding mids
    {"HARDCORE",       0.85f, 0.10f, 0.80f, 0.35f, 180.f, 2500.f, 0.00f,  0.10f, 1.00f},   // hardcore, frenchcore: hard clip, sub kept
    {"GABBER",         1.00f, 0.20f, 0.90f, 0.40f, 150.f, 3000.f, 0.00f,  0.15f, 1.00f},   // gabber, uptempo, terror: everything clipped
};
static const int kNumPresets = (int) (sizeof(kPresets) / sizeof(kPresets[0]));

}  // namespace gritp
