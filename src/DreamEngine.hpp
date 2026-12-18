#pragma once
// BACKDROP's DREAM LAB engine: the styles of tools/make_backdrop_art.py (the art BACKDROP ships), ported to C++ so
// they can draw new backgrounds inside Rack, in colours read from the user's own pictures. No Rack code in here:
// it draws into a float RGB buffer (0..255) and can be tested on its own (tools/dream_test.cpp).
// Every style is laid out for 1920 x 1200 and scales to any size (the 4 previews are drawn small, KEEP draws full size).
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
#include <vector>
#include <array>
#include <memory>

namespace dream {

struct RGB { float r = 0, g = 0, b = 0; };
inline RGB rgb(float r, float g, float b) { RGB c; c.r = r; c.g = g; c.b = b; return c; }
inline RGB mix(RGB a, RGB b, float t) { return rgb(a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t); }
inline float luma(RGB c) { return 0.2126f * c.r + 0.7152f * c.g + 0.0722f * c.b; }

// five colours, darkest first (what the user's pictures gave, mixed with the style's own by STEER)
struct Palette { RGB c[5]; };

struct Img {
    int w = 0, h = 0;
    std::vector<float> p;   // r g b per pixel, 0..255 (may run over while drawing; clamped on save)
    Img() {}
    Img(int w_, int h_) : w(w_), h(h_), p((size_t) w_ * h_ * 3, 0.f) {}
    float* at(int x, int y) { return &p[((size_t) y * w + x) * 3]; }
};
typedef std::vector<float> Field;   // one float per pixel

// ---- helpers ----
inline float clamp01(float v) { return v < 0.f ? 0.f : v > 1.f ? 1.f : v; }

// Catmull-Rom weights
inline void cubicW(float t, float w[4]) {
    float t2 = t * t, t3 = t2 * t;
    w[0] = -0.5f * t3 + t2 - 0.5f * t;
    w[1] = 1.5f * t3 - 2.5f * t2 + 1.f;
    w[2] = -1.5f * t3 + 2.f * t2 + 0.5f * t;
    w[3] = 0.5f * t3 - 0.5f * t2;
}
// grid (gw x gh) zoomed smoothly to (w x h), corners on corners (like scipy's zoom)
inline Field zoom(const std::vector<float>& g, int gw, int gh, int w, int h) {
    std::vector<float> rows((size_t) gh * w);
    for (int x = 0; x < w; x++) {
        float u = w > 1 ? x * (gw - 1) / (float) (w - 1) : 0.f;
        int i = std::min((int) u, gw - 2); float wt[4]; cubicW(u - i, wt);
        for (int j = 0; j < gh; j++) {
            float s = 0;
            for (int k = 0; k < 4; k++) s += wt[k] * g[(size_t) j * gw + std::max(0, std::min(gw - 1, i - 1 + k))];
            rows[(size_t) j * w + x] = s;
        }
    }
    Field out((size_t) w * h);
    for (int y = 0; y < h; y++) {
        float v = h > 1 ? y * (gh - 1) / (float) (h - 1) : 0.f;
        int j = std::min((int) v, gh - 2); float wt[4]; cubicW(v - j, wt);
        const float* r[4];
        for (int k = 0; k < 4; k++) r[k] = &rows[(size_t) std::max(0, std::min(gh - 1, j - 1 + k)) * w];
        float* o = &out[(size_t) y * w];
        for (int x = 0; x < w; x++) o[x] = wt[0] * r[0][x] + wt[1] * r[1][x] + wt[2] * r[2][x] + wt[3] * r[3][x];
    }
    return out;
}
inline void normalize(Field& f) {
    float lo = 1e9f, hi = -1e9f;
    for (float v : f) { lo = std::min(lo, v); hi = std::max(hi, v); }
    float k = hi > lo ? 1.f / (hi - lo) : 0.f;
    for (float& v : f) v = (v - lo) * k;
}
// fractal value noise 0..1 (make_backdrop_art.py's noise(); base and grids keep the 1920 x 1200 look at any size)
inline Field noise(uint32_t seed, int octaves, int base, float persistence, int w, int h) {
    std::mt19937 rng(seed);
    std::uniform_real_distribution<float> U(0.f, 1.f);
    Field out((size_t) w * h, 0.f);
    float amp = 1.f, total = 0.f;
    for (int o = 0; o < octaves; o++) {
        int gh = base * (1 << o) + 1, gw = (int) (base * (1 << o) * (float) w / h) + 1;
        if (gh > h || gw > w) break;   // finer than the picture: nothing left to add
        std::vector<float> g((size_t) gw * gh);
        for (float& v : g) v = U(rng);
        Field z = zoom(g, gw, gh, w, h);
        for (size_t i = 0; i < out.size(); i++) out[i] += z[i] * amp;
        total += amp; amp *= persistence;
    }
    normalize(out);
    return out;
}
// gaussian blur, close enough: three box blurs (sigma in pixels)
inline void boxPass(float* d, int n, int stride, int r, std::vector<float>& tmp) {
    if (r < 1) return;
    tmp.resize(n);
    for (int i = 0; i < n; i++) tmp[i] = d[(size_t) i * stride];
    float acc = 0; int cnt = 0;
    for (int i = -r; i <= r; i++) { acc += tmp[std::max(0, std::min(n - 1, i))]; cnt++; }
    for (int i = 0; i < n; i++) {
        d[(size_t) i * stride] = acc / cnt;
        acc += tmp[std::min(n - 1, i + r + 1)] - tmp[std::max(0, i - r)];
    }
}
inline void blurField(Field& f, int w, int h, float sigma) {
    if (sigma < 0.3f) return;
    int r = std::max(1, (int) std::lround(std::sqrt(12.f * sigma * sigma / 3.f + 1.f) / 2.f - 0.5f));
    std::vector<float> tmp;
    for (int pass = 0; pass < 3; pass++) {
        for (int y = 0; y < h; y++) boxPass(&f[(size_t) y * w], w, 1, r, tmp);
        for (int x = 0; x < w; x++) boxPass(&f[x], h, w, r, tmp);
    }
}
inline void blurImg(Img& im, float sigma) {
    Field c((size_t) im.w * im.h);
    for (int ch = 0; ch < 3; ch++) {
        for (size_t i = 0; i < c.size(); i++) c[i] = im.p[i * 3 + ch];
        blurField(c, im.w, im.h, sigma);
        for (size_t i = 0; i < c.size(); i++) im.p[i * 3 + ch] = c[i];
    }
}
// colour ramp through (pos, colour) stops
struct Stop { float t; RGB c; };
inline RGB ramp(float t, const Stop* s, int n) {
    t = clamp01(t);
    for (int i = 0; i + 1 < n; i++)
        if (t <= s[i + 1].t) { float k = (t - s[i].t) / std::max(1e-6f, s[i + 1].t - s[i].t); return mix(s[i].c, s[i + 1].c, clamp01(k)); }
    return s[n - 1].c;
}
inline void vignette(Img& im, float strength) {
    for (int y = 0; y < im.h; y++) for (int x = 0; x < im.w; x++) {
        float dx = (x - im.w / 2.f) / (im.w / 2.f), dy = (y - im.h / 2.f) / (im.h / 2.f);
        float d = std::sqrt(dx * dx + dy * dy);
        float k = 1.f - strength * std::pow(clamp01(d - 0.35f), 1.4f);
        float* p = im.at(x, y); p[0] *= k; p[1] *= k; p[2] *= k;
    }
}
// darken an oval in the middle so the rack stays readable; the edges keep their colour
inline void calmCentre(Img& im, float kk) {
    for (int y = 0; y < im.h; y++) for (int x = 0; x < im.w; x++) {
        float dx = (x - im.w / 2.f) / (im.w * 0.46f), dy = (y - im.h / 2.f) / (im.h * 0.44f);
        float d = std::sqrt(dx * dx + dy * dy);
        float k = 1.f - kk * std::pow(clamp01(1.15f - d), 1.2f);
        float* p = im.at(x, y); p[0] *= k; p[1] *= k; p[2] *= k;
    }
}
inline void stars(Img& im, uint32_t seed, int n) {
    std::mt19937 rng(seed);
    std::uniform_real_distribution<float> U(0.f, 1.f);
    Field layer((size_t) im.w * im.h, 0.f);
    for (int i = 0; i < n; i++) {
        int x = (int) (U(rng) * im.w) % im.w, y = (int) (U(rng) * im.h) % im.h;
        float b = U(rng); layer[(size_t) y * im.w + x] = b * b * b;
    }
    Field g = layer;
    blurField(g, im.w, im.h, 1.2f * im.w / 1920.f + 0.4f);
    for (size_t i = 0; i < layer.size(); i++) {
        float v = g[i] * 6.f + layer[i];
        im.p[i * 3] += v * 255.f; im.p[i * 3 + 1] += v * 242.f; im.p[i * 3 + 2] += v * 230.f;
    }
}
// a glowing polyline layer: lines drawn sharp, plus soft blurred copies (make_backdrop_art.py's glow_layer)
struct Lines {
    Img im;
    explicit Lines(int w, int h) : im(w, h) {}
    void dot(float x, float y, RGB c) {
        int xi = (int) x, yi = (int) y;
        if (xi < 0 || yi < 0 || xi >= im.w || yi >= im.h) return;
        float* p = im.at(xi, yi);
        p[0] = std::max(p[0], c.r); p[1] = std::max(p[1], c.g); p[2] = std::max(p[2], c.b);
    }
    void seg(float x0, float y0, float x1, float y1, RGB c) {
        int n = (int) std::ceil(std::max(std::fabs(x1 - x0), std::fabs(y1 - y0))) + 1;
        for (int i = 0; i <= n; i++) { float t = (float) i / n; dot(x0 + (x1 - x0) * t, y0 + (y1 - y0) * t, c); }
    }
    Img glow(std::initializer_list<float> blurs, float scale) {
        Img out = im;
        for (float b : blurs) {
            Img g = im; blurImg(g, b * scale);
            for (size_t i = 0; i < out.p.size(); i++) out.p[i] += g.p[i] * 1.4f;
        }
        return out;
    }
};

// ---- the styles: each draws w x h from a palette (darkest first) and a seed ----
// (new styles go at the END: nothing saves their numbers yet, but keep the habit)
enum Style { NEBULA, AURORA, MARBLE, LIQUID, FLOW, CLOUDS, FIBRES, INK,
             KALEIDO, MANDALA, FLOWER, JULIA, MANDEL, TUNNEL, PRISM, TOPO, CRYSTAL, LAVA, TESSEL, EYES, HYPER, STICKER, BUBBLES,
             MOUNTAINS, WAVES, TREES, FERN, RIPPLES, PICTURE, GENESIS, NUM_STYLES };
// GENESIS (Nov 9 2026): the mathematical generator (DreamMath.hpp): every roll a new genome of symmetry, field, colour
// and layers, shaped by the criteria; drawn by render(), like PICTURE
// PICTURE: not drawn: one of the art pieces / bank pictures BACKDROP ships (or a dropped one), warped and graded
static const int NUM_DRAWN = PICTURE;   // the styles drawn from nothing
static const char* const kStyleName[NUM_STYLES] = {"NEBULA", "AURORA", "MARBLE", "LIQUID", "FLOW", "CLOUDS", "FIBRES", "INK",
    "KALEIDO", "MANDALA", "FLOWER", "JULIA", "MANDEL", "TUNNEL", "PRISM", "TOPO", "CRYSTAL", "LAVA", "TESSEL", "EYES", "HYPER", "STICKER", "BUBBLES",
    "MOUNTAINS", "WAVES", "TREES", "FERN", "RIPPLES", "PICTURE", "GENESIS"};

// TRIPPY (Nick, Nov 9 2026): DREAM LAB and DREAM CV only draw psychedelic patterns, sacred geometry, 3D geometry and
// fractals. The nature styles, the soft ones and PICTURE stay in the code (their numbers never move) but are never picked.
static const int kTrippy[] = {GENESIS, KALEIDO, MANDALA, FLOWER, TESSEL, JULIA, MANDEL, HYPER, TUNNEL, PRISM, CRYSTAL,
                              EYES, LIQUID, MARBLE, FLOW, LAVA};
static const int NUM_TRIPPY = (int) (sizeof(kTrippy) / sizeof(kTrippy[0]));
inline bool isTrippy(int s) { for (int t : kTrippy) if (t == s) return true; return false; }
inline int anyTrippy(float u01) { return kTrippy[std::min(NUM_TRIPPY - 1, std::max(0, (int) (u01 * NUM_TRIPPY)))]; }
// the classic trippy styles: all but GENESIS (kTrippy[0]); DREAM LAB gives GENESIS one preview of four (Nov 9 2026)
inline int anyClassic(float u01) { return kTrippy[1 + std::min(NUM_TRIPPY - 2, std::max(0, (int) (u01 * (NUM_TRIPPY - 1))))]; }

// the style's own colours (as make_backdrop_art.py drew it), for STEER 0
inline Palette stylePalette(int s) {
    static const float P[NUM_STYLES][5][3] = {
        {{3, 3, 9}, {40, 10, 70}, {10, 80, 110}, {150, 60, 120}, {255, 150, 60}},          // NEBULA
        {{1, 2, 6}, {4, 10, 26}, {180, 90, 255}, {40, 200, 255}, {60, 255, 170}},          // AURORA
        {{6, 6, 8}, {26, 24, 28}, {120, 80, 40}, {230, 170, 70}, {255, 220, 160}},          // MARBLE
        {{10, 6, 12}, {16, 130, 150}, {220, 40, 110}, {250, 110, 30}, {240, 196, 110}},     // LIQUID
        {{4, 4, 7}, {20, 30, 50}, {40, 210, 255}, {255, 120, 20}, {255, 200, 120}},         // FLOW
        {{6, 4, 16}, {70, 30, 150}, {40, 170, 120}, {60, 110, 230}, {240, 220, 255}},       // CLOUDS
        {{6, 4, 2}, {80, 50, 20}, {255, 150, 40}, {255, 196, 90}, {255, 236, 180}},         // FIBRES
        {{4, 4, 4}, {40, 90, 240}, {230, 40, 150}, {40, 210, 200}, {250, 190, 60}},         // INK
        {{6, 4, 12}, {138, 60, 255}, {25, 227, 255}, {255, 47, 168}, {255, 210, 58}},       // KALEIDO (the NEON set)
        {{8, 6, 4}, {40, 120, 110}, {150, 90, 40}, {220, 150, 70}, {255, 220, 150}},        // MANDALA (bronze, verdigris)
        {{4, 4, 10}, {25, 227, 255}, {138, 60, 255}, {255, 47, 168}, {255, 210, 58}},       // FLOWER
        {{3, 2, 8}, {25, 227, 255}, {255, 47, 168}, {138, 60, 255}, {255, 210, 58}},        // JULIA
        {{2, 2, 6}, {138, 60, 255}, {255, 47, 168}, {255, 122, 26}, {25, 227, 255}},        // MANDEL
        {{6, 4, 10}, {138, 60, 255}, {255, 47, 168}, {255, 122, 26}, {25, 227, 255}},       // TUNNEL
        {{4, 4, 8}, {138, 60, 255}, {25, 227, 255}, {182, 255, 42}, {255, 47, 168}},        // PRISM
        {{6, 5, 4}, {26, 16, 6}, {120, 60, 15}, {255, 130, 30}, {255, 200, 120}},           // TOPO
        {{4, 8, 14}, {20, 40, 64}, {60, 110, 150}, {90, 200, 255}, {200, 240, 255}},        // CRYSTAL
        {{8, 4, 10}, {255, 47, 168}, {255, 122, 26}, {138, 60, 255}, {25, 227, 255}},       // LAVA
        {{8, 6, 14}, {40, 30, 90}, {120, 30, 80}, {40, 200, 220}, {240, 120, 40}},          // TESSEL
        {{8, 4, 12}, {138, 60, 255}, {25, 227, 255}, {255, 47, 168}, {182, 255, 42}},       // EYES
        {{6, 4, 12}, {255, 47, 168}, {25, 227, 255}, {182, 255, 42}, {255, 210, 58}},       // HYPER
        {{10, 10, 10}, {232, 48, 42}, {26, 122, 208}, {42, 176, 74}, {255, 210, 58}},       // STICKER (cartoon primaries)
        {{4, 4, 10}, {138, 60, 255}, {255, 47, 168}, {25, 227, 255}, {255, 210, 58}},       // BUBBLES
        {{6, 6, 14}, {40, 30, 70}, {90, 60, 110}, {230, 110, 80}, {255, 200, 140}},         // MOUNTAINS (dusk)
        {{2, 6, 12}, {10, 40, 70}, {20, 110, 140}, {120, 200, 220}, {255, 220, 170}},       // WAVES
        {{4, 8, 6}, {20, 50, 30}, {60, 130, 60}, {170, 210, 90}, {255, 230, 140}},          // TREES
        {{2, 6, 4}, {20, 60, 30}, {50, 160, 70}, {140, 230, 110}, {220, 255, 190}},         // FERN
        {{2, 8, 14}, {10, 50, 80}, {30, 120, 150}, {110, 200, 210}, {220, 250, 255}},       // RIPPLES
        {{0, 0, 0}, {60, 60, 60}, {120, 120, 120}, {180, 180, 180}, {240, 240, 240}},       // PICTURE (its own colours)
        {{4, 2, 10}, {40, 8, 60}, {255, 40, 160}, {40, 220, 255}, {255, 230, 80}},          // GENESIS (its own made-up schemes when there is no picture)
    };
    Palette p;
    for (int i = 0; i < 5; i++) p.c[i] = rgb(P[s][i][0], P[s][i][1], P[s][i][2]);
    return p;
}

inline void addFill(Img& im, RGB c) { for (size_t i = 0; i < im.p.size(); i += 3) { im.p[i] += c.r; im.p[i + 1] += c.g; im.p[i + 2] += c.b; } }

inline Img nebula(int w, int h, const Palette& P, uint32_t seed, float busy) {
    Field n1 = noise(seed + 1, 8, 2, 0.62f, w, h), n2 = noise(seed + 2, 8, 3, 0.6f, w, h), n3 = noise(seed + 3, 6, 2, 0.55f, w, h);
    Field rf = noise(seed + 5, 8, 3, 0.6f, w, h);
    Stop s[4] = {{0, P.c[1]}, {0.45f, P.c[2]}, {0.7f, P.c[3]}, {1, P.c[4]}};
    Img im(w, h);
    for (size_t i = 0; i < n1.size(); i++) {
        float ridged = 1.f - std::fabs(rf[i] * 2.f - 1.f);
        float dens = clamp01(std::pow(n1[i] * 0.6f + n2[i] * 0.4f, 3.2f) * 2.6f + std::pow(ridged, 6.f) * 0.5f * n1[i]);
        RGB c = ramp(n3[i], s, 4);
        im.p[i * 3] = c.r * dens * 0.95f + P.c[0].r; im.p[i * 3 + 1] = c.g * dens * 0.95f + P.c[0].g; im.p[i * 3 + 2] = c.b * dens * 0.95f + P.c[0].b;
    }
    stars(im, seed + 4, (int) ((800 + 1600 * busy) * w * h / (1920.f * 1200.f)));
    vignette(im, 0.55f);
    return im;
}

inline Img aurora(int w, int h, const Palette& P, uint32_t seed, float busy) {
    float s = w / 1920.f;
    Field n = noise(seed + 1, 6, 3, 0.55f, w, h);
    Img im(w, h);
    RGB band[3] = {P.c[4], P.c[3], P.c[2]};
    float yy[3] = {0.33f, 0.45f, 0.27f}, amp[3] = {90, 70, 60};
    std::mt19937 rng(seed); float ph = std::uniform_real_distribution<float>(0.f, 6.28f)(rng);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        size_t i = (size_t) y * w + x;
        RGB c = mix(P.c[1], P.c[0], (float) y / h);
        float r = c.r, g = c.g, b = c.b;
        for (int k = 0; k < 3; k++) {
            float centre = h * yy[k] + amp[k] * s * std::sin(x / (260.f * s) + k * 1.7f + ph) + 120.f * s * (n[i] - 0.5f);
            float d = (y - centre) / s;
            float bd = std::exp(-(d / 22.f) * (d / 22.f)) + (d < 0 ? 0.55f * std::exp(-((d + 60.f) / 110.f) * ((d + 60.f) / 110.f)) : 0.f);
            float streak = 0.6f + 0.4f * std::sin(x / (9.f * s) + n[i] * 30.f);
            float a = bd * streak * 0.55f;
            r += band[k].r * a; g += band[k].g * a; b += band[k].b * a;
        }
        float* p = im.at(x, y); p[0] = r; p[1] = g; p[2] = b;
    }
    stars(im, seed + 2, (int) ((400 + 900 * busy) * w * h / (1920.f * 1200.f)));
    vignette(im, 0.55f);
    return im;
}

inline Img marble(int w, int h, const Palette& P, uint32_t seed, float busy) {
    float s = w / 1920.f;
    Field n = noise(seed + 1, 6, 2, 0.55f, w, h); blurField(n, w, h, 3 * s);
    Field n2 = noise(seed + 2, 6, 3, 0.55f, w, h); blurField(n2, w, h, 2 * s);
    Field st = noise(seed + 3, 6, 4, 0.55f, w, h);
    Field vein((size_t) w * h), fine((size_t) w * h);
    float freq = 0.8f + busy * 0.6f;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        size_t i = (size_t) y * w + x;
        float v = std::fabs(std::sin((x * 0.6f + y * 0.9f) / (260.f * s) * freq + n[i] * 9.f));
        vein[i] = std::pow(clamp01(1.f - v / 0.06f), 1.3f);
        fine[i] = clamp01(1.f - std::fabs(std::sin((x - y * 0.4f) / (110.f * s) + n2[i] * 14.f)) / 0.025f) * 0.3f * busy * 1.6f;
    }
    Field vb = vein; blurField(vb, w, h, 2 * s);
    Img im(w, h);
    RGB vc = P.c[3];
    for (size_t i = 0; i < vein.size(); i++) {
        RGB c = mix(P.c[0], P.c[1], st[i]);
        float a = vein[i] * 0.9f + vb[i] * 0.5f + fine[i] * 0.6f;
        im.p[i * 3] = c.r + vc.r * a; im.p[i * 3 + 1] = c.g + vc.g * a; im.p[i * 3 + 2] = c.b + vc.b * a;
    }
    vignette(im, 0.4f);
    return im;
}

inline Img liquid(int w, int h, const Palette& P, uint32_t seed, float busy) {
    float s = w / 1920.f;
    Field n1 = noise(seed + 1, 5, 2, 0.55f, w, h); blurField(n1, w, h, 6 * s);
    Field n2 = noise(seed + 2, 5, 3, 0.5f, w, h); blurField(n2, w, h, 6 * s);
    Stop st[6] = {{0, P.c[0]}, {0.22f, P.c[1]}, {0.45f, P.c[2]}, {0.62f, P.c[3]}, {0.8f, P.c[4]}, {1, P.c[0]}};
    float bands = 5.f + busy * 4.f;
    Img im(w, h);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        size_t i = (size_t) y * w + x;
        float wx = (float) x / w * 5.f + n1[i] * 6.f, wy = (float) y / h * 3.4f + n2[i] * 6.f;
        float t = (std::sin(wx + std::sin(wy * 1.3f) * 2.2f) + std::sin(wy * 1.7f + std::cos(wx * 0.9f) * 2.f)) * 0.25f + 0.5f;
        float band = std::pow(std::fabs(std::sin(t * 3.14159f * bands)), 1.6f);
        RGB c = ramp(t, st, 6);
        float k = 0.12f + 0.6f * band, hi = clamp01(1.f - band / 0.03f) * 0.18f;
        float* p = im.at(x, y);
        p[0] = c.r * k + 255 * hi; p[1] = c.g * k + 236 * hi; p[2] = c.b * k + 210 * hi;
    }
    calmCentre(im, 0.7f);
    vignette(im, 0.5f);
    return im;
}

// streamlines through a noise angle field (FLOW: two colours, FIBRES: fine golden strands)
inline Img streams(int w, int h, const Palette& P, uint32_t seed, int count, int steps, float stepLen, float field,
                   float jitter, std::initializer_list<float> blurs, float gain, bool fibres) {
    float s = w / 1920.f;
    int fw = std::max(8, w / 4), fh = std::max(5, h / 4);
    Field ang = noise(seed + 1, fibres ? 3 : 4, 2, 0.5f, fw, fh);
    if (fibres) blurField(ang, fw, fh, 2);
    for (float& a : ang) a *= 3.14159f * field;
    std::mt19937 rng(seed + 2);
    std::uniform_real_distribution<float> U(0.f, 1.f);
    std::normal_distribution<float> N(0.f, 1.f);
    Lines L(w, h);
    RGB cols[3] = {P.c[4], P.c[3], P.c[2]};
    int n = count;   // the same strands at any size, so KEEP draws exactly the preview
    for (int i = 0; i < n; i++) {
        float px = U(rng) * w, py = U(rng) * h;
        RGB c = fibres ? cols[i % 3] : (U(rng) < 0.55f ? P.c[3] : P.c[2]);
        float k = fibres ? 0.3f + 0.7f * U(rng) : 0.18f + 0.5f * U(rng) * U(rng);
        c = rgb(c.r * k, c.g * k, c.b * k);
        for (int st = 0; st < steps; st++) {
            int gx = std::min((int) (px / w * fw), fw - 1), gy = std::min((int) (py / h * fh), fh - 1);
            float a = ang[(size_t) gy * fw + gx] + (jitter > 0 ? N(rng) * jitter : 0.f);
            float nx = px + std::cos(a) * stepLen * s, ny = py + std::sin(a) * stepLen * s;
            if (nx < 0 || ny < 0 || nx >= w || ny >= h) break;
            L.seg(px, py, nx, ny, c);
            px = nx; py = ny;
        }
    }
    Img im = L.glow(blurs, s);
    for (float& v : im.p) v *= gain;
    addFill(im, P.c[0]);
    if (fibres) calmCentre(im, 0.7f);
    vignette(im, fibres ? 0.45f : 0.55f);
    return im;
}

inline Img clouds(int w, int h, const Palette& P, uint32_t seed, float busy) {
    float s = w / 1920.f;
    Field n1 = noise(seed + 1, 8, 3, 0.6f, w, h), n2 = noise(seed + 2, 8, 2, 0.6f, w, h);
    Stop st[5] = {{0, P.c[0]}, {0.35f, P.c[1]}, {0.55f, P.c[2]}, {0.75f, P.c[3]}, {1, P.c[4]}};
    float curls = 20.f + busy * 20.f;
    Img im(w, h);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        size_t i = (size_t) y * w + x;
        float sy = std::max(0.f, std::min((float) h - 1, y + (n2[i] - 0.5f) * 260.f * s));
        float sx = std::max(0.f, std::min((float) w - 1, x + (n1[i] - 0.5f) * 260.f * s));
        int x0 = (int) sx, y0 = (int) sy, x1 = std::min(w - 1, x0 + 1), y1 = std::min(h - 1, y0 + 1);
        float fx = sx - x0, fy = sy - y0;
        float wv = (n1[(size_t) y0 * w + x0] * (1 - fx) + n1[(size_t) y0 * w + x1] * fx) * (1 - fy) +
                   (n1[(size_t) y1 * w + x0] * (1 - fx) + n1[(size_t) y1 * w + x1] * fx) * fy;
        RGB c = ramp(wv, st, 5);
        float g = (c.r + c.g + c.b) / 3.f;
        c = rgb(g + (c.r - g) * 1.5f, g + (c.g - g) * 1.5f, g + (c.b - g) * 1.5f);
        float curl = clamp01(1.f - std::fabs(std::sin(wv * curls)) / 0.05f) * 0.2f;
        float k = (0.6f + curl) * 0.85f;
        float* p = im.at(x, y); p[0] = c.r * k; p[1] = c.g * k; p[2] = c.b * k;
    }
    calmCentre(im, 0.6f);
    vignette(im, 0.45f);
    return im;
}

inline Img ink(int w, int h, const Palette& P, uint32_t seed, float busy) {
    float s = w / 1920.f;
    std::mt19937 rng(seed);
    std::uniform_real_distribution<float> U(0.f, 1.f);
    Img im(w, h);
    addFill(im, P.c[0]);
    int plumes = 10 + (int) (busy * 8);
    RGB cols[4] = {P.c[2], P.c[1], P.c[4], P.c[3]};
    for (int i = 0; i < plumes; i++) {
        float cx = U(rng) < 0.5f ? U(rng) * w * 0.25f : w - U(rng) * w * 0.25f, cy = U(rng) * h;
        float rad = (260.f + U(rng) * 260.f) * s;
        Field n = noise(seed + 10 + i, 6, 3, 0.6f, w, h);
        RGB c = cols[i % 4];
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
            size_t k = (size_t) y * w + x;
            float d = std::hypot(x - cx, y - cy) / rad + (n[k] - 0.5f) * 1.4f;
            if (d >= 1.f) continue;
            float plume = std::pow(1.f - d, 1.6f);
            float fil = clamp01(1.f - std::fabs(std::sin(n[k] * 40.f)) / 0.1f) * plume;
            float a = plume * 0.45f + fil * 0.5f;
            im.p[k * 3] += c.r * a; im.p[k * 3 + 1] += c.g * a; im.p[k * 3 + 2] += c.b * a;
        }
    }
    calmCentre(im, 0.6f);
    vignette(im, 0.45f);
    return im;
}


// ---- sacred geometry, fractals, op art and psychedelics (make_backdrop_art.py's rounds 3-6), every shape rolled
// from the seed: fold counts, scales, centres, the fractal's constant, how many of each ----
// a looping ramp through the palette's 4 colours (for hue cycles)
inline RGB cyc(float t, const Palette& P) {
    t = t - std::floor(t);
    float f = t * 4.f; int i = (int) f % 4; float k = f - std::floor(f);
    return mix(P.c[1 + i], P.c[1 + (i + 1) % 4], k);
}
inline float line01(float v, float width) { return clamp01(1.f - std::fabs(v) / width); }
struct Ctx {   // per-style random numbers
    std::mt19937 rng;
    explicit Ctx(uint32_t s) : rng(s) {}
    float u(float a = 0.f, float b = 1.f) { return std::uniform_real_distribution<float>(a, b)(rng); }
    int i(int a, int b) { return std::uniform_int_distribution<int>(a, b)(rng); }
};
inline void glowAdd(Img& im, float sigma, float amount) { Img g = im; blurImg(g, sigma); for (size_t i = 0; i < im.p.size(); i++) im.p[i] += g.p[i] * amount; }

inline Img kaleido(int w, int h, const Palette& P, uint32_t seed, float busy, bool mandala) {
    float s = w / 1920.f; Ctx R(seed);
    int folds = mandala ? R.i(5, 16) : R.i(4, 12); float seg = 3.14159f / folds;
    float cx = w * R.u(0.42f, 0.58f), cy = h * R.u(0.42f, 0.58f);
    float a1 = R.u(26, 52), a2 = R.u(16, 34), a3 = R.u(40, 80), rr = R.u(34, 64), pet = R.u(4, 9), hueK = R.u(500, 1300);
    Field n = noise(seed + 1, 4, 2, 0.5f, w, h); blurField(n, w, h, 2 * s);
    Img im(w, h);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        size_t i = (size_t) y * w + x;
        float dx = (x - cx) / s, dy = (y - cy) / s, r = std::sqrt(dx * dx + dy * dy), a = std::atan2(dy, dx);
        float am = std::fabs(std::fmod(a + 100.f * seg, 2 * seg) - seg);
        float uu = r * std::cos(am), vv = r * std::sin(am);
        float k;
        if (mandala) {
            k = line01(std::sin(uu / 46 + std::cos(vv / 30) + n[i] * 2), 0.06f) + line01(std::sin(r / 38), 0.03f) * 0.6f
              + line01(std::sin(am * folds + r / 120), 0.04f) * 0.7f;
        }
        else {
            float pat = (std::sin(uu / a1 + n[i] * 3) * std::cos(vv / a2) + std::sin((uu + vv) / a3) + std::cos(r / 47 - am * 4)) / 3;
            k = line01(std::sin(pat * 3.14159f * (2.f + busy * 2.f)), 0.09f) + line01(std::sin(r / rr), 0.04f) * 0.6f
              + line01(std::sin(am * pet + r / 90), 0.05f) * 0.5f;
        }
        RGB c = cyc(r / hueK + am / seg * 0.15f + n[i] * 0.3f, P);
        float quiet = std::max(0.08f, std::min(1.f, (r - 140.f) / 420.f));
        float* p = im.at(x, y); p[0] = c.r * k * 0.75f * quiet; p[1] = c.g * k * 0.75f * quiet; p[2] = c.b * k * 0.75f * quiet;
    }
    glowAdd(im, 4 * s, 1.2f);
    addFill(im, P.c[0]);
    vignette(im, 0.35f);
    return im;
}

inline Img flower(int w, int h, const Palette& P, uint32_t seed, float busy) {
    float s = w / 1920.f; Ctx R(seed);
    float Rr = R.u(70, 150) * s * (1.2f - busy * 0.4f), ox = R.u(0, Rr), oy = R.u(0, Rr);
    Field k((size_t) w * h, 0.f);
    float lw = 2.2f * s + 0.6f;
    for (int j = -2; j < (int) (h / (Rr * 0.866f)) + 3; j++) for (int i2 = -2; i2 < (int) (w / Rr) + 3; i2++) {
        float cx = i2 * Rr + (j & 1 ? Rr / 2 : 0) - ox, cy = j * Rr * 0.866f - oy;
        int x0 = std::max(0, (int) (cx - Rr - 3)), x1 = std::min(w - 1, (int) (cx + Rr + 3));
        int y0 = std::max(0, (int) (cy - Rr - 3)), y1 = std::min(h - 1, (int) (cy + Rr + 3));
        for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++)
            k[(size_t) y * w + x] += line01(std::hypot(x - cx, y - cy) - Rr, lw);
    }
    Field n = noise(seed + 1, 3, 2, 0.5f, w, h); blurField(n, w, h, 4 * s);
    Field g = k; blurField(g, w, h, 5 * s);
    Img im(w, h);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        size_t i = (size_t) y * w + x;
        RGB c = cyc(n[i] * 0.8f + (float) y / h * 0.3f, P);
        float a = (std::min(k[i], 2.f) * 0.45f + g[i] * 0.45f) * (0.3f + n[i]);
        float* p = im.at(x, y); p[0] = c.r * a; p[1] = c.g * a; p[2] = c.b * a;
    }
    addFill(im, P.c[0]);
    calmCentre(im, 0.75f); vignette(im, 0.45f);
    return im;
}

// smooth escape-time count for z -> z^2 + c (0 inside)
inline float escapeN(float zx, float zy, float cx, float cy, int it) {
    for (int i = 0; i < it; i++) {
        float x2 = zx * zx, y2 = zy * zy;
        if (x2 + y2 > 16.f) { float m = std::sqrt(x2 + y2); return i + 1 - std::log2(std::log2(m + 1e-9f) + 1e-9f); }
        zy = 2 * zx * zy + cy; zx = x2 - y2 + cx;
    }
    return 0.f;
}
inline Img fractal(int w, int h, const Palette& P, uint32_t seed, float busy, bool julia) {
    Ctx R(seed);
    Img im(w, h);
    if (julia) {
        // c on (near) the edge of the main cardioid: always an interesting Julia set
        float th = R.u(0, 6.2832f), rad = R.u(0.96f, 1.02f);
        float mx = 0.5f * std::cos(th) - 0.25f * std::cos(2 * th), my = 0.5f * std::sin(th) - 0.25f * std::sin(2 * th);
        float cx = mx * rad, cy = my * rad, zoom = R.u(2.0f, 2.8f), rot = R.u(0, 6.2832f), co = std::cos(rot), si = std::sin(rot);
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
            float ax = (x - w / 2.f) / h * zoom, ay = (y - h / 2.f) / h * zoom;
            float n = escapeN(ax * co - ay * si, ax * si + ay * co, cx, cy, 220);
            float t = std::log1p(std::max(n, 0.f)) * 0.22f;
            RGB c = cyc(t, P); float k = n > 0 ? std::pow(clamp01(t * 1.4f), 1.8f) : 0.f;   // far outside stays dark
            float* p = im.at(x, y); p[0] = c.r * k; p[1] = c.g * k; p[2] = c.b * k;
        }
        glowAdd(im, 6.f * w / 1920.f, 0.5f);
        for (float& v : im.p) v *= 0.85f;
        calmCentre(im, 0.6f);
    }
    else {
        // a spot on the Mandelbrot set's edge, zoomed in a little or a lot
        static const float spots[6][2] = {{-0.745f, 0.113f}, {-0.1528f, 1.0397f}, {-1.25066f, 0.02012f}, {0.2549f, 0.0005f}, {-0.7453f, 0.1127f}, {-0.62f, 0.f}};
        int k0 = R.i(0, 5); float scale = k0 == 5 ? 3.6f : R.u(0.02f, 0.4f) * (1.5f - busy);
        float cx0 = spots[k0][0], cy0 = spots[k0][1], sc = scale / w;
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
            float n = escapeN(0, 0, cx0 + (x - w / 2.f) * sc, cy0 + (y - h / 2.f) * sc, 400);
            float t = std::log1p(std::max(n, 0.f));
            float band = std::pow(clamp01(std::sin(t * 6) * 0.5f + 0.5f), 2.f);
            RGB c = cyc(t * 0.3f, P); float k = n > 0 ? (0.1f + 0.9f * band) * clamp01((t - 0.6f) / 1.8f) * 0.8f : 0.f;
            float* p = im.at(x, y); p[0] = c.r * k; p[1] = c.g * k; p[2] = c.b * k;
        }
    }
    addFill(im, P.c[0]);
    vignette(im, 0.4f);
    return im;
}

// TUNNEL (rewritten Nov 9 2026: "more math"): a real 3D tunnel. Each pixel is a point on the tunnel wall: depth z = k / r
// (r the distance from the vanishing point, measured in an n-gon norm so the cross-section is a triangle .. octagon or a
// circle) and the angle round the wall. The walls twist with depth, the vanishing point drifts like a wormhole, and a
// mathematical pattern is wrapped on the wall (a glowing grid, a 3-way hex lattice, Truchet arcs, spiral ribs, or a
// quasicrystal); fog by depth, light at the far end.
inline Img tunnel(int w, int h, const Palette& P, uint32_t seed, float busy) {
    Ctx R(seed);
    const float PI_ = 3.14159265f, TAU_ = 6.2831853f;
    int sides = R.i(0, 7); if (sides < 3) sides = sides == 0 ? 0 : 6;   // 0: round; else 3..7 sides (6 more often)
    int pattern = R.i(0, 4);
    float k = R.u(0.35f, 0.7f);                          // how fast it runs away
    float twist = R.u(-0.9f, 0.9f) * (R.u() < 0.75f ? 1.f : 0.f);
    float bendA = R.u() < 0.6f ? R.u(0.08f, 0.22f) : 0.f, bendF = R.u(0.25f, 0.7f);
    int segs = sides ? sides * R.i(1, 3) : R.i(6, 16);  // tiles round the wall
    if (pattern == 1 && segs % 2) segs *= 2;
    float zRate = R.u(1.5f, 3.f) * (0.7f + 0.8f * busy); // tiles along the depth
    float fog = R.u(0.06f, 0.16f), lineW = R.u(0.05f, 0.11f), phase = R.u();
    float hue = R.u(0.04f, 0.12f);                       // colour runs along the depth
    uint32_t hseed = seed * 2654435761u;
    auto hash = [&](int a, int b) { uint32_t x = (uint32_t) a * 73856093u ^ (uint32_t) b * 19349663u ^ hseed; x ^= x >> 13; x *= 0x5bd1e995u; x ^= x >> 15; return (x & 0xffff) / 65535.f; };
    Img im(w, h);
    float sc = 2.f / h;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        float px = (x - w * 0.5f) * sc, py = (y - h * 0.5f) * sc;
        // a first guess at the depth, so the wormhole can bend the centre by depth
        float r0 = std::sqrt(px * px + py * py) + 1e-4f, z0 = k / r0;
        float cx = bendA * std::sin(z0 * bendF + phase * TAU_), cy = bendA * 0.7f * std::cos(z0 * bendF * 0.8f + phase * 5.f);
        float qx = px - cx * (1.f - std::exp(-z0 * 0.15f)), qy = py - cy * (1.f - std::exp(-z0 * 0.15f));
        float a = std::atan2(qy, qx), r = std::sqrt(qx * qx + qy * qy) + 1e-4f;
        if (sides) {   // the n-gon norm: r at angle a, scaled so the polygon's edge is r = 1
            float seg = TAU_ / sides, am = std::fmod(a + 100.f * seg, seg) - seg * 0.5f;
            r *= std::cos(am) / std::cos(PI_ / sides);
        }
        float z = k / r;                                 // depth along the tunnel
        float v = a / TAU_ + twist * z * 0.15f;          // round the wall (0..1), twisting
        float U = z * zRate, V = v * segs;
        float lit = 0.f;
        switch (pattern) {
            case 0: {   // a glowing grid: ribs and seams
                float fu = std::fabs(U - std::round(U)), fv = std::fabs(V - std::round(V));
                lit = std::max(line01(fu, lineW), line01(fv, lineW * 0.8f));
                break;
            }
            case 1: {   // a 3-way lattice: hex / triangle mesh on the wall
                float t1 = V, t2 = U + V * 0.5f, t3 = U - V * 0.5f;   // whole steps round the wall: no seam (segs is even here)
                lit = std::max(line01(std::fabs(t1 - std::round(t1)), lineW), std::max(line01(std::fabs(t2 - std::round(t2)), lineW), line01(std::fabs(t3 - std::round(t3)), lineW)));
                break;
            }
            case 2: {   // Truchet: quarter arcs in each tile, turned by a hash: a maze of curves
                int iu = (int) std::floor(U), iv = (int) std::floor(V);
                float fu = U - iu, fv = V - iv;
                if (hash(iu, ((iv % segs) + segs) % segs) < 0.5f) fu = 1.f - fu;
                float d1 = std::fabs(std::sqrt(fu * fu + fv * fv) - 0.5f), d2 = std::fabs(std::sqrt((1 - fu) * (1 - fu) + (1 - fv) * (1 - fv)) - 0.5f);
                lit = line01(std::min(d1, d2), lineW * 1.1f);
                break;
            }
            case 3: {   // spiral ribs: rings and arms crossing, a beat between them
                float arms = (float) (2 * std::max(1, segs / 4));   // even, so the half-speed arms close up too
                float s1 = std::sin((U + v * arms) * TAU_), s2 = std::sin((U * 0.5f - v * arms * 0.5f) * TAU_);
                lit = std::max(line01(s1, lineW * 2.f), 0.6f * line01(s2, lineW * 2.f));
                break;
            }
            default: {   // a quasicrystal wrapped on the wall (5- or 7-fold), contoured
                int n = seed % 2 ? 5 : 7; float q = 0.f;
                for (int d = 0; d < n; d++) {   // round the wall each wave turns a whole number of times: no seam
                    float ang = PI_ * d / n, turns = std::round(segs * 0.5f * std::sin(ang));
                    q += std::cos(U * std::cos(ang) * TAU_ * 0.5f + v * turns * TAU_);
                }
                q /= n;
                lit = line01(std::cos(q * PI_ * 4.f), 0.35f) * 0.9f + 0.1f * (0.5f + 0.5f * q);
                break;
            }
        }
        float f = std::exp(-z * fog);                    // fog: the far end fades
        float near = clamp01(r * 1.4f);                  // nothing right at the vanishing point
        RGB c = cyc(z * hue + (pattern == 3 ? 0.12f * std::sin(v * TAU_) : 0.f) + phase, P);   // round the wall: a wave, so it closes up
        float wall = 0.10f + 0.20f * (0.5f + 0.5f * std::sin(V * TAU_) * std::sin(U * PI_));   // whole turns round the wall: no seam   // the wall between the lines, faintly
        float L = (lit * 1.1f + wall * 0.5f) * f * (0.25f + 0.75f * near);
        float end = std::exp(-r * r * 40.f) * 0.9f;      // the light at the end
        float* o = im.at(x, y);
        o[0] = c.r * L + P.c[4].r * end; o[1] = c.g * L + P.c[4].g * end; o[2] = c.b * L + P.c[4].b * end;
    }
    glowAdd(im, 4.f * w / 1920.f + 0.5f, 0.6f);
    addFill(im, P.c[0]);
    vignette(im, 0.3f);
    return im;
}

// cells: jittered-grid Voronoi (nearest and second-nearest point, fast at any size)
struct Cells {
    int gw, gh; float cs; std::vector<float> px, py, val, val2;
    Cells(int w, int h, float cellSize, Ctx& R) : cs(cellSize) {
        gw = (int) (w / cs) + 2; gh = (int) (h / cs) + 2;
        for (int j = 0; j < gh; j++) for (int i = 0; i < gw; i++) {
            px.push_back((i + R.u(0.1f, 0.9f)) * cs); py.push_back((j + R.u(0.1f, 0.9f)) * cs);
            val.push_back(R.u()); val2.push_back(R.u());
        }
    }
    void near2(float x, float y, int& id, float& d0, float& d1) const {
        int ci = (int) (x / cs), cj = (int) (y / cs); d0 = d1 = 1e30f; id = 0;
        for (int j = cj - 1; j <= cj + 1; j++) for (int i = ci - 1; i <= ci + 1; i++) {
            if (i < 0 || j < 0 || i >= gw || j >= gh) continue;
            int k = j * gw + i; float dx = x - px[k], dy = y - py[k], d = dx * dx + dy * dy;
            if (d < d0) { d1 = d0; d0 = d; id = k; } else if (d < d1) d1 = d;
        }
        d0 = std::sqrt(d0); d1 = std::sqrt(d1);
    }
};
inline Img cells(int w, int h, const Palette& P, uint32_t seed, float busy, bool prism) {
    float s = w / 1920.f; Ctx R(seed);
    float size = (prism ? R.u(70, 150) : R.u(50, 110)) * s * (1.3f - busy * 0.5f);
    Cells C(w, h, size, R);
    Img im(w, h); Field seam((size_t) w * h);
    float gx = R.u(-1, 1), gy = R.u(-1, 1);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        int id; float d0, d1; C.near2((float) x, (float) y, id, d0, d1);
        size_t i = (size_t) y * w + x;
        float* p = im.at(x, y);
        if (prism) {
            float grad = (gx * x / w + gy * y / h) * 0.6f;
            RGB c = cyc(C.val[id] + grad * 0.3f, P);
            float lit = (0.25f + 0.75f * C.val2[id]) * (0.35f + 0.65f * clamp01(0.5f + grad));
            float edge = line01(d1 - d0, 3.f * s + 0.5f);
            p[0] = c.r * lit + 255 * edge * 0.7f; p[1] = c.g * lit + 255 * edge * 0.7f; p[2] = c.b * lit + 255 * edge * 0.7f;
        }
        else {
            float base = clamp01(0.12f + 0.18f * C.val[id] + 0.08f * ((x - C.px[id]) * (C.val2[id] - 0.5f) + (y - C.py[id]) * (C.val[id] - 0.5f)) / (300.f * s));
            Stop st[3] = {{0, P.c[0]}, {0.5f, P.c[1]}, {1, P.c[2]}};
            RGB c = ramp(base, st, 3);
            seam[i] = std::exp(-(d1 - d0) / (1.6f * s + 0.3f));
            p[0] = c.r; p[1] = c.g; p[2] = c.b;
        }
    }
    if (prism) { Img g = im; blurImg(g, 8 * s); for (size_t i = 0; i < im.p.size(); i++) im.p[i] = (im.p[i] * 0.8f + g.p[i] * 0.4f) * 0.75f; calmCentre(im, 0.75f); vignette(im, 0.45f); }
    else {
        Field g = seam; blurField(g, w, h, 3 * s);
        RGB sc = P.c[3];
        for (size_t i = 0; i < seam.size(); i++) { float a = seam[i] * 0.55f + g[i] * 0.6f; im.p[i * 3] = (im.p[i * 3] + sc.r * a) * 0.85f; im.p[i * 3 + 1] = (im.p[i * 3 + 1] + sc.g * a) * 0.85f; im.p[i * 3 + 2] = (im.p[i * 3 + 2] + sc.b * a) * 0.85f; }
        vignette(im, 0.55f);
    }
    return im;
}

inline Img topo(int w, int h, const Palette& P, uint32_t seed, float busy) {
    float s = w / 1920.f; Ctx R(seed);
    Field hf = noise(seed + 1, 5, 2, 0.5f, w, h); blurField(hf, w, h, 10 * s); normalize(hf);
    float levelsN = R.u(16, 30) * (0.7f + busy * 0.6f); int major = R.i(4, 6);
    Field b((size_t) w * h);
    for (size_t i = 0; i < b.size(); i++) {
        float lv = hf[i] * levelsN, fr = std::fabs(lv - std::round(lv));
        b[i] = line01(fr, 0.045f) * (((int) std::round(lv)) % major == 0 ? 1.f : 0.45f);
    }
    Field g = b; blurField(g, w, h, 2.2f * s);
    Img im(w, h); RGB lc = P.c[3];
    for (size_t i = 0; i < b.size(); i++) {
        float a = b[i] * 0.8f + g[i] * 0.9f; RGB base = mix(P.c[0], P.c[1], hf[i]);
        im.p[i * 3] = base.r + lc.r * a; im.p[i * 3 + 1] = base.g + lc.g * a; im.p[i * 3 + 2] = base.b + lc.b * a;
    }
    vignette(im, 0.45f);
    return im;
}

inline Img lava(int w, int h, const Palette& P, uint32_t seed, float busy) {
    float s = w / 1920.f; Ctx R(seed);
    int n = 20 + (int) (busy * 24);
    std::vector<float> bx, by, br; std::vector<int> bc;
    for (int i = 0; i < n; i++) {
        bx.push_back(R.u() < 0.5f ? R.u(0, w * 0.28f) : R.u(w * 0.72f, (float) w)); by.push_back(R.u(0, (float) h));
        br.push_back(R.u(50, 150) * s); bc.push_back(i % 4);
    }
    Field f((size_t) w * h, 0.f); std::vector<float> hue((size_t) w * h * 4, 0.f);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        size_t i = (size_t) y * w + x;
        for (int k = 0; k < n; k++) { float dx = x - bx[k], dy = y - by[k]; float g = br[k] * br[k] / (dx * dx + dy * dy + 1); f[i] += g; hue[i * 4 + bc[k]] += g; }
    }
    Field m(f.size()); for (size_t i = 0; i < f.size(); i++) m[i] = clamp01((f[i] - 1.f) / 0.6f);
    Field mb = m; blurField(mb, w, h, 20 * s);
    Img im(w, h);
    for (size_t i = 0; i < f.size(); i++) {
        int best = 0; for (int k = 1; k < 4; k++) if (hue[i * 4 + k] > hue[i * 4 + best]) best = k;
        RGB c = P.c[1 + best];
        float a = (m[i] * (0.25f + 0.4f * clamp01(f[i] / 4)) + mb[i] * 0.25f) * (0.55f + 0.45f * line01(std::sin(f[i] * 2.5f), 0.15f));
        im.p[i * 3] = c.r * a + P.c[0].r; im.p[i * 3 + 1] = c.g * a + P.c[0].g; im.p[i * 3 + 2] = c.b * a + P.c[0].b;
    }
    vignette(im, 0.45f);
    return im;
}

inline Img tessel(int w, int h, const Palette& P, uint32_t seed, float busy) {
    float s = w / 1920.f; Ctx R(seed);
    float sz = R.u(60, 130) * s * (1.2f - busy * 0.4f), a1 = R.u(0.2f, 0.5f), f1 = R.u(0.6f, 1.6f), f2 = R.u(1.2f, 2.6f);
    Img im(w, h);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        float m = (float) x / w;
        float wx = x / sz + a1 * std::sin(y / sz * 3.14159f * (f1 + m)), wy = y / sz + a1 * std::sin(x / sz * 3.14159f * (f2 - m));
        int cell = ((int) std::floor(wx) + (int) std::floor(wy)) & 1;
        float edge = line01(std::min(std::fabs(wx - std::round(wx)), std::fabs(wy - std::round(wy))), 0.05f);
        RGB c = cell ? mix(P.c[4], P.c[3], m) : mix(P.c[1], P.c[2], m);
        float k = (cell ? 0.55f : 0.7f) * (1 - edge * 0.85f);
        float* p = im.at(x, y); p[0] = c.r * k; p[1] = c.g * k; p[2] = c.b * k;
    }
    calmCentre(im, 0.65f); vignette(im, 0.45f);
    return im;
}

inline Img eyes(int w, int h, const Palette& P, uint32_t seed, float busy) {
    float s = w / 1920.f; Ctx R(seed);
    Img im(w, h); addFill(im, P.c[0]);
    int n = 24 + (int) (busy * 30);
    for (int e = 0; e < n; e++) {
        float cx = R.u(0, (float) w), cy = R.u(0, (float) h), Rr = R.u(26, 90) * s;
        float qx = (cx - w / 2.f) / (w * 0.3f), qy = (cy - h / 2.f) / (h * 0.3f);
        if (qx * qx + qy * qy < 1) continue;
        RGB c = P.c[1 + e % 4];
        int x0 = std::max(0, (int) (cx - Rr * 1.8f)), x1 = std::min(w - 1, (int) (cx + Rr * 1.8f)), y0 = std::max(0, (int) (cy - Rr * 1.2f)), y1 = std::min(h - 1, (int) (cy + Rr * 1.2f));
        for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
            float r = std::hypot((x - cx) / 1.6f, y - cy) / Rr, rd = std::hypot(x - cx, y - cy) / Rr;
            float lid = line01(r - 1, 0.08f), iris = r < 1 ? line01(rd - 0.45f, 0.25f) : 0.f;
            float* p = im.at(x, y);
            float a = lid * 0.8f + iris * 0.5f;
            p[0] += c.r * a; p[1] += c.g * a; p[2] += c.b * a;
            if (rd < 0.15f) { p[0] *= 0.1f; p[1] *= 0.1f; p[2] *= 0.1f; }
        }
    }
    glowAdd(im, 8 * s, 0.5f);
    vignette(im, 0.4f);
    return im;
}

inline Img hyper(int w, int h, const Palette& P, uint32_t seed, float busy) {
    float s = w / 1920.f; Ctx R(seed);
    float v[16][4];
    for (int i = 0; i < 16; i++) for (int k = 0; k < 4; k++) v[i][k] = ((i >> k) & 1) ? 1.f : -1.f;
    Lines L(w, h);
    int n = 4 + (int) (busy * 5);
    for (int j = 0; j < n; j++) {
        float cx = R.u(0.1f, 0.9f) * w, cy = R.u(0.12f, 0.88f) * h;
        if (std::fabs(cx - w / 2.f) < w * 0.2f && std::fabs(cy - h / 2.f) < h * 0.22f) cx = cx < w / 2.f ? cx - w * 0.22f : cx + w * 0.22f;
        float sz = R.u(90, 200) * s, t1 = R.u(0, 6.28f), t2 = R.u(0, 6.28f), t3 = R.u(0, 6.28f);
        float px[16], py[16];
        for (int i = 0; i < 16; i++) {
            float a = v[i][0], b = v[i][1], c = v[i][2], d = v[i][3];
            float a2 = a * std::cos(t1) - d * std::sin(t1), d2 = a * std::sin(t1) + d * std::cos(t1);
            float b2 = b * std::cos(t2) - c * std::sin(t2), c2 = b * std::sin(t2) + c * std::cos(t2);
            float a3 = a2 * std::cos(t3) - c2 * std::sin(t3);
            float k = 2.6f / (3.2f - d2);
            px[i] = cx + a3 * k * sz; py[i] = cy + b2 * k * sz;
        }
        RGB col = P.c[1 + j % 4];
        for (int a = 0; a < 16; a++) for (int b = a + 1; b < 16; b++) {
            int diff = 0; for (int k = 0; k < 4; k++) diff += v[a][k] != v[b][k];
            if (diff == 1) for (int o = -1; o <= 1; o++) L.seg(px[a] + o * 0.6f, py[a], px[b] + o * 0.6f, py[b], col);
        }
    }
    Img im = L.glow({2, 8, 18}, s);
    for (float& x : im.p) x *= 0.55f;
    Field bg = noise(seed + 3, 4, 2, 0.5f, w, h);
    for (size_t i = 0; i < bg.size(); i++) { RGB c = mix(P.c[0], P.c[1], bg[i] * 0.25f); im.p[i * 3] += c.r; im.p[i * 3 + 1] += c.g; im.p[i * 3 + 2] += c.b; }
    vignette(im, 0.4f);
    return im;
}

// ---- cartoons: flat colours with fat black outlines (stickers), and glossy bubbles ----
inline void paint(Img& im, int x, int y, RGB c, float a = 1.f) {
    if (x < 0 || y < 0 || x >= im.w || y >= im.h) return;
    float* p = im.at(x, y); p[0] += (c.r - p[0]) * a; p[1] += (c.g - p[1]) * a; p[2] += (c.b - p[2]) * a;
}
// a shape given by a signed distance (negative inside): fill, then a black outline of width ow
template <class F> inline void shape(Img& im, float x0, float y0, float x1, float y1, F sd, RGB fill, float ow, RGB ink) {
    for (int y = std::max(0, (int) y0); y <= std::min(im.h - 1, (int) y1); y++)
        for (int x = std::max(0, (int) x0); x <= std::min(im.w - 1, (int) x1); x++) {
            float d = sd(x + 0.5f, y + 0.5f);
            if (d < -ow) paint(im, x, y, fill, clamp01(-ow - d + 0.5f));
            if (d < 0.5f && d > -ow - 0.5f) paint(im, x, y, ink, clamp01(std::min(0.5f - d, d + ow + 0.5f)));
        }
}
inline float sdSeg(float px, float py, float ax, float ay, float bx, float by, float r) {
    float vx = bx - ax, vy = by - ay, wx = px - ax, wy = py - ay, t = clamp01((wx * vx + wy * vy) / (vx * vx + vy * vy + 1e-6f));
    return std::hypot(wx - vx * t, wy - vy * t) - r;
}
inline Img sticker(int w, int h, const Palette& P, uint32_t seed, float busy) {
    float s = w / 1920.f; Ctx R(seed);
    Img im(w, h); addFill(im, P.c[0]);
    RGB ink = rgb(P.c[0].r * 0.3f, P.c[0].g * 0.3f, P.c[0].b * 0.3f), cream = rgb(240, 232, 214);
    int n = (int) (110 + busy * 140);   // the same at any size, so KEEP draws exactly the preview
    float ow = std::max(1.f, 4.f * s);
    for (int i = 0; i < n; i++) {
        float x = R.u(0, (float) w), y = R.u(0, (float) h);
        float qx = (x - w / 2.f) / (w * 0.36f), qy = (y - h / 2.f) / (h * 0.34f);
        if (qx * qx + qy * qy < 1) continue;   // the middle stays clear
        float z = R.u(36, 110) * s; int kind = R.i(0, 4); RGB c = P.c[1 + R.i(0, 3)];
        if (kind == 0) {   // a sun, sometimes smiling
            for (int k = 0; k < 12; k++) {
                float a = k * 3.14159f / 6, ex = x + std::cos(a) * z * 1.1f, ey = y + std::sin(a) * z * 1.1f;
                shape(im, std::min(x, ex) - 6, std::min(y, ey) - 6, std::max(x, ex) + 6, std::max(y, ey) + 6,
                      [&](float px, float py) { return sdSeg(px, py, x, y, ex, ey, 3.5f * s + 1); }, k % 2 ? P.c[3] : P.c[4], ow * 0.6f, ink);
            }
            shape(im, x - z, y - z, x + z, y + z, [&](float px, float py) { return std::hypot(px - x, py - y) - z * 0.6f; }, P.c[4], ow, ink);
            if (R.u() < 0.5f) {
                for (int e = -1; e <= 1; e += 2) shape(im, x + e * z * 0.17f - z * 0.1f, y - z * 0.2f, x + e * z * 0.17f + z * 0.1f, y, [&](float px, float py) { return std::hypot(px - (x + e * z * 0.17f), py - (y - z * 0.08f)) - z * 0.07f; }, ink, 0.f, ink);
                shape(im, x - z * 0.4f, y, x + z * 0.4f, y + z * 0.4f, [&](float px, float py) { float d = std::fabs(std::hypot(px - x, py - (y + z * 0.02f)) - z * 0.26f) - std::max(1.f, 2.f * s); return py < y + z * 0.08f ? 1e3f : d; }, ink, 0.f, ink);
            }
        }
        else if (kind == 1) {   // a crescent moon
            float ox = z * 0.25f, oy = -z * 0.1f;
            shape(im, x - z, y - z, x + z, y + z, [&](float px, float py) { return std::max(std::hypot(px - x, py - y) - z * 0.6f, -(std::hypot(px - x - ox, py - y - oy) - z * 0.5f)); }, cream, ow, ink);
        }
        else if (kind == 2) {   // a rainbow
            for (int k = 0; k < 4; k++) {
                float rr = z - k * z * 0.18f, bw = z * 0.08f;
                shape(im, x - z - 4, y - z - 4, x + z + 4, y + 2, [&](float px, float py) { return py > y ? 1e3f : std::fabs(std::hypot(px - x, py - y) - rr) - bw; }, P.c[4 - k], ow * 0.6f, ink);
            }
        }
        else if (kind == 3) {   // a mushroom
            shape(im, x - z * 0.3f, y - 2, x + z * 0.3f, y + z * 0.7f, [&](float px, float py) { return std::max(std::fabs(px - x) - z * 0.16f, std::fabs(py - (y + z * 0.3f)) - z * 0.3f); }, cream, ow * 0.8f, ink);
            shape(im, x - z * 0.7f, y - z * 0.6f, x + z * 0.7f, y + 2, [&](float px, float py) { return py > y ? 1e3f : std::hypot((px - x) / 1.2f, py - y) - z * 0.5f; }, c, ow, ink);
            for (int k = -1; k <= 1; k++) shape(im, x + k * z * 0.3f - 8, y - z * 0.36f, x + k * z * 0.3f + 8, y - z * 0.2f, [&](float px, float py) { return std::hypot(px - (x + k * z * 0.3f), py - (y - z * 0.28f)) - z * 0.07f; }, cream, 0.f, ink);
        }
        else {   // a star
            shape(im, x - z, y - z, x + z, y + z, [&](float px, float py) {
                float a = std::atan2(py - y, px - x), r = std::hypot(px - x, py - y);
                float k = std::fabs(std::fmod(a * 5.f / 6.2832f + 10.f, 1.f) - 0.5f) * 2.f;
                return r - z * (0.32f + 0.32f * k);
            }, c, ow, ink);
        }
    }
    for (float& v : im.p) v *= 0.86f;
    vignette(im, 0.35f);
    return im;
}
inline Img bubbles(int w, int h, const Palette& P, uint32_t seed, float busy) {
    float s = w / 1920.f; Ctx R(seed);
    Field bg = noise(seed + 1, 5, 2, 0.55f, w, h);
    Img im(w, h);
    for (size_t i = 0; i < bg.size(); i++) { RGB c = mix(P.c[0], rgb(P.c[1].r * 0.12f, P.c[1].g * 0.12f, P.c[1].b * 0.12f), bg[i]); im.p[i * 3] = c.r; im.p[i * 3 + 1] = c.g; im.p[i * 3 + 2] = c.b; }
    int n = 20 + (int) (busy * 30);
    std::vector<std::array<float, 3>> orbs;
    for (int i = 0; i < n; i++) orbs.push_back({R.u(0, (float) w), R.u(0, (float) h), R.u(30, 170) * s});
    std::sort(orbs.begin(), orbs.end(), [](const std::array<float, 3>& a, const std::array<float, 3>& b) { return a[2] < b[2]; });
    for (size_t i = 0; i < orbs.size(); i++) {
        float cx = orbs[i][0], cy = orbs[i][1], r = orbs[i][2];
        float qx = (cx - w / 2.f) / (w * 0.33f), qy = (cy - h / 2.f) / (h * 0.3f);
        if (qx * qx + qy * qy < 1 && r > 60 * s) r *= 0.45f;
        RGB c1 = P.c[1 + i % 4], c2 = P.c[1 + (i + 2) % 4];
        for (int y = std::max(0, (int) (cy - r)); y <= std::min(h - 1, (int) (cy + r)); y++)
            for (int x = std::max(0, (int) (cx - r)); x <= std::min(w - 1, (int) (cx + r)); x++) {
                float d = std::hypot(x - cx, y - cy) / r;
                if (d >= 1) continue;
                float fres = d * d * d, t = clamp01((y - cy) / (2 * r) + 0.5f);
                RGB inner = mix(rgb(c2.r * 0.25f, c2.g * 0.25f, c2.b * 0.25f), rgb(c1.r * 0.5f, c1.g * 0.5f, c1.b * 0.5f), t);
                float sx = x - cx + r * 0.38f, sy = y - cy + r * 0.42f, spec = std::exp(-(sx * sx + sy * sy) / ((r * 0.16f) * (r * 0.16f)));
                RGB orb = rgb(inner.r * 0.6f + c1.r * fres * 0.8f + 255 * spec * 0.9f, inner.g * 0.6f + c1.g * fres * 0.8f + 255 * spec * 0.9f, inner.b * 0.6f + c1.b * fres * 0.8f + 255 * spec * 0.9f);
                paint(im, x, y, orb, 0.55f + 0.45f * fres);
            }
    }
    for (float& v : im.p) v *= 0.95f;
    vignette(im, 0.5f);
    return im;
}

inline void relief(Img& im, float amount, float scale);   // (below)
// ---- nature: mountains in fading layers, the sea, trees, a fern, ripples on water ----
inline float noise1(std::mt19937& rng, int n, std::vector<float>& g, float x) {   // 1D value noise over n cells
    if ((int) g.size() != n + 4) { std::uniform_real_distribution<float> U(0.f, 1.f); g.resize(n + 4); for (float& v : g) v = U(rng); }
    float f = x * n; int i = (int) std::floor(f); float t = f - i, wt[4]; cubicW(t, wt);
    float s = 0; for (int k = 0; k < 4; k++) s += wt[k] * g[std::max(0, std::min(n + 3, i + k))];
    return s;
}
inline Img mountains(int w, int h, const Palette& P, uint32_t seed, float busy) {
    Ctx R(seed); Img im(w, h);
    float sunx = R.u(0.2f, 0.8f) * w, suny = R.u(0.18f, 0.4f) * h, sunr = R.u(0.04f, 0.09f) * w;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {   // sky: dark top to the glow at the horizon, and a sun
        float t = (float) y / h; RGB c = mix(P.c[0], P.c[2], std::pow(t, 1.6f));
        float d = std::hypot(x - sunx, y - suny) / sunr;
        float sun = d < 1 ? 1.f : std::exp(-(d - 1) * 1.6f) * 0.45f;
        float* p = im.at(x, y); p[0] = c.r + P.c[4].r * sun * 0.8f; p[1] = c.g + P.c[4].g * sun * 0.8f; p[2] = c.b + P.c[4].b * sun * 0.8f;
    }
    if (R.u() < 0.5f) stars(im, seed + 9, 500);
    int layers = 4 + (int) (busy * 3);
    for (int L = 0; L < layers; L++) {
        float near = (float) (L + 1) / layers;   // 0 far .. 1 near
        std::vector<float> g; std::mt19937 rr(seed + 100 + L);
        int cells = 4 + L * 3 + (int) (busy * 6);
        float base = h * (0.42f + 0.45f * near), amp = h * (0.22f - 0.1f * near);
        RGB c = mix(mix(P.c[2], P.c[1], 0.4f), rgb(P.c[0].r * 0.6f, P.c[0].g * 0.6f, P.c[0].b * 0.6f), near);   // far: hazy, near: dark
        for (int x = 0; x < w; x++) {
            float u = (float) x / w, top = base - amp * (noise1(rr, cells, g, u) * 0.7f + 0.3f * std::fabs(std::sin(u * cells * 2.1f)));
            for (int y = std::max(0, (int) top); y < h; y++) {
                float fog = clamp01((y - top) / (h * 0.25f)) * (1.f - near) * 0.5f;   // mist settles in the valleys
                RGB cc = mix(c, P.c[2], fog);
                float* p = im.at(x, y); p[0] = cc.r; p[1] = cc.g; p[2] = cc.b;
            }
        }
    }
    vignette(im, 0.4f);
    return im;
}
inline Img waves(int w, int h, const Palette& P, uint32_t seed, float busy) {
    Ctx R(seed); Img im(w, h);
    float hor = h * R.u(0.3f, 0.5f), ph = R.u(0, 6.28f), wind = R.u(-0.6f, 0.6f);
    Field cl = noise(seed + 1, 6, 2, 0.55f, w, h);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        float* p = im.at(x, y);
        if (y < hor) {   // sky with soft cloud
            RGB c = mix(P.c[1], P.c[3], std::pow((float) y / hor, 2.f) * 0.7f);
            float cloud = clamp01((cl[(size_t) y * w + x] - 0.5f) * 3.f) * 0.5f;
            c = mix(c, P.c[4], cloud * 0.5f);
            p[0] = c.r; p[1] = c.g; p[2] = c.b;
        }
        else {   // the sea: waves get closer together toward the horizon
            float z = (y - hor) / (h - hor) + 0.02f;   // 0 far .. 1 near
            float fx = (x - w / 2.f) / (z * w);
            float wv = std::sin(fx * (3.f + busy * 4.f) + 1.f / z * 6.f + ph) * 0.5f + std::sin(fx * 7.3f + wind * 1.f / z * 9.f + ph * 2) * 0.25f;
            float crest = clamp01((wv - 0.45f) * 4.f) * (0.3f + 0.7f * z);
            RGB c = mix(P.c[2], P.c[1], z);
            c = mix(c, P.c[3], (wv * 0.5f + 0.5f) * 0.35f);
            p[0] = c.r + P.c[4].r * crest * 0.6f; p[1] = c.g + P.c[4].g * crest * 0.6f; p[2] = c.b + P.c[4].b * crest * 0.6f;
        }
    }
    vignette(im, 0.45f);
    return im;
}
inline void branch(Lines& L, float x, float y, float a, float len, int depth, RGB c, RGB leaf, Ctx& R, float s) {
    if (depth <= 0 || len < 2 * s) { L.dot(x, y, leaf); L.dot(x + 1, y, leaf); return; }
    float ex = x + std::cos(a) * len, ey = y + std::sin(a) * len;
    for (int o = -(depth / 3); o <= depth / 3; o++) L.seg(x + o, y, ex + o, ey, c);
    int kids = R.u() < 0.3f ? 3 : 2;
    for (int k = 0; k < kids; k++) branch(L, ex, ey, a + R.u(-0.55f, 0.55f) + (k - (kids - 1) * 0.5f) * 0.35f, len * R.u(0.66f, 0.8f), depth - 1, c, leaf, R, s);
}
inline Img trees(int w, int h, const Palette& P, uint32_t seed, float busy) {
    float s = w / 1920.f; Ctx R(seed); Lines L(w, h);
    int n = 5 + (int) (busy * 7);
    for (int i = 0; i < n; i++) {
        float x = R.u() < 0.5f ? R.u(0.f, w * 0.3f) : R.u(w * 0.7f, (float) w);
        branch(L, x, (float) h, -1.5708f + R.u(-0.15f, 0.15f), R.u(90, 190) * s, 9 + (int) (busy * 2), P.c[2], P.c[3 + i % 2], R, s);
    }
    Img im = L.glow({2, 7, 16}, s);
    for (float& v : im.p) v *= 0.6f;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { RGB c = mix(P.c[0], P.c[1], std::pow((float) y / h, 2.f) * 0.5f); float* p = im.at(x, y); p[0] += c.r; p[1] += c.g; p[2] += c.b; }
    vignette(im, 0.4f);
    return im;
}
inline Img fern(int w, int h, const Palette& P, uint32_t seed, float busy) {
    float s = w / 1920.f; Ctx R(seed); Lines L(w, h);
    int n = 2 + (int) (busy * 3);
    for (int f = 0; f < n; f++) {   // Barnsley's fern, a few of them, leaning in from the edges
        float ox = R.u() < 0.5f ? R.u(0.05f, 0.3f) * w : R.u(0.7f, 0.95f) * w, sc = R.u(45, 85) * s, rot = R.u(-0.5f, 0.5f) + (ox < w / 2 ? 0.25f : -0.25f);
        float co = std::cos(rot), si = std::sin(rot), x = 0, y = 0;
        RGB c = P.c[2 + f % 3];
        for (int i = 0; i < 60000; i++) {
            float r = R.u(), nx, ny;
            if (r < 0.01f) { nx = 0; ny = 0.16f * y; }
            else if (r < 0.86f) { nx = 0.85f * x + 0.04f * y; ny = -0.04f * x + 0.85f * y + 1.6f; }
            else if (r < 0.93f) { nx = 0.2f * x - 0.26f * y; ny = 0.23f * x + 0.22f * y + 1.6f; }
            else { nx = -0.15f * x + 0.28f * y; ny = 0.26f * x + 0.24f * y + 0.44f; }
            x = nx; y = ny;
            float px = x * co - y * si, py = x * si + y * co;
            L.dot(ox + px * sc, h - py * sc, mix(P.c[1], c, clamp01(y / 10.f)));
        }
    }
    Img im = L.glow({1.5f, 6, 14}, s);
    for (float& v : im.p) v *= 0.7f;
    addFill(im, P.c[0]);
    vignette(im, 0.45f);
    return im;
}
inline Img ripples(int w, int h, const Palette& P, uint32_t seed, float busy) {
    float s = w / 1920.f; Ctx R(seed);
    int n = 3 + (int) (busy * 6);
    std::vector<float> cx, cy, lam, ph, dec;
    for (int i = 0; i < n; i++) { cx.push_back(R.u(0, (float) w)); cy.push_back(R.u(0, (float) h)); lam.push_back(R.u(18, 40) * s); ph.push_back(R.u(0, 6.28f)); dec.push_back(R.u(250, 600) * s); }
    Img im(w, h);
    Stop st[5] = {{0, P.c[0]}, {0.3f, P.c[1]}, {0.55f, P.c[2]}, {0.8f, P.c[3]}, {1, P.c[4]}};
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        float hgt = 0;
        for (int i = 0; i < n; i++) { float r = std::hypot(x - cx[i], y - cy[i]); hgt += std::sin(r / lam[i] - ph[i]) * std::exp(-r / dec[i]); }
        RGB c = ramp(0.45f + hgt * 0.3f, st, 5);
        float* p = im.at(x, y); p[0] = c.r * 0.8f; p[1] = c.g * 0.8f; p[2] = c.b * 0.8f;
    }
    relief(im, 0.8f, s);
    calmCentre(im, 0.5f); vignette(im, 0.4f);
    return im;
}
// PICTURE: a picture (8-bit RGB, pw x ph) covering the frame, a little zoomed and turned, graded toward the palette
inline Img picture(int w, int h, const Palette& P, uint32_t seed, const std::vector<uint8_t>& px, int pw, int ph, float grade) {
    Ctx R(seed); Img im(w, h);
    if (px.empty() || pw < 2 || ph < 2) { addFill(im, P.c[0]); return im; }
    float k = std::max((float) w / pw, (float) h / ph) * R.u(1.0f, 1.6f), rot = R.u(-0.3f, 0.3f), co = std::cos(rot), si = std::sin(rot);
    float ox = R.u(-0.15f, 0.15f) * pw, oy = R.u(-0.15f, 0.15f) * ph;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        float dx = (x - w / 2.f) / k, dy = (y - h / 2.f) / k;
        int sx = (int) (pw / 2.f + ox + dx * co - dy * si), sy = (int) (ph / 2.f + oy + dx * si + dy * co);
        sx = ((sx % (2 * pw)) + 2 * pw) % (2 * pw); if (sx >= pw) sx = 2 * pw - 1 - sx;
        sy = ((sy % (2 * ph)) + 2 * ph) % (2 * ph); if (sy >= ph) sy = 2 * ph - 1 - sy;
        const uint8_t* q = &px[((size_t) sy * pw + sx) * 3];
        RGB c = rgb(q[0], q[1], q[2]);
        if (grade > 0) {   // map its brightness onto the palette, by `grade`
            Stop st[5] = {{0, P.c[0]}, {0.25f, P.c[1]}, {0.5f, P.c[2]}, {0.75f, P.c[3]}, {1, P.c[4]}};
            c = mix(c, ramp(luma(c) / 255.f, st, 5), grade);
        }
        float* p = im.at(x, y); p[0] = c.r; p[1] = c.g; p[2] = c.b;
    }
    calmCentre(im, 0.4f); vignette(im, 0.4f);
    return im;
}

inline Img draw(int style, int w, int h, const Palette& P, uint32_t seed, float busy) {
    switch (style) {
        case NEBULA: return nebula(w, h, P, seed, busy);
        case AURORA: return aurora(w, h, P, seed, busy);
        case MARBLE: return marble(w, h, P, seed, busy);
        case LIQUID: return liquid(w, h, P, seed, busy);
        case FLOW: return streams(w, h, P, seed, (int) (3200 + 4000 * busy), 90, 3.2f, 4.f, 0.f, {2, 8}, 0.75f, false);
        case CLOUDS: return clouds(w, h, P, seed, busy);
        case FIBRES: return streams(w, h, P, seed, (int) (200 + 260 * busy), 180, 4.f, 4.f, 0.15f, {2, 8, 20}, 0.55f, true);
        case INK: return ink(w, h, P, seed, busy);
        case KALEIDO: return kaleido(w, h, P, seed, busy, false);
        case MANDALA: return kaleido(w, h, P, seed, busy, true);
        case FLOWER: return flower(w, h, P, seed, busy);
        case JULIA: return fractal(w, h, P, seed, busy, true);
        case MANDEL: return fractal(w, h, P, seed, busy, false);
        case TUNNEL: return tunnel(w, h, P, seed, busy);
        case PRISM: return cells(w, h, P, seed, busy, true);
        case TOPO: return topo(w, h, P, seed, busy);
        case CRYSTAL: return cells(w, h, P, seed, busy, false);
        case LAVA: return lava(w, h, P, seed, busy);
        case TESSEL: return tessel(w, h, P, seed, busy);
        case EYES: return eyes(w, h, P, seed, busy);
        case HYPER: return hyper(w, h, P, seed, busy);
        case STICKER: return sticker(w, h, P, seed, busy);
        case BUBBLES: return bubbles(w, h, P, seed, busy);
        case MOUNTAINS: return mountains(w, h, P, seed, busy);
        case WAVES: return waves(w, h, P, seed, busy);
        case TREES: return trees(w, h, P, seed, busy);
        case FERN: return fern(w, h, P, seed, busy);
        default: return ripples(w, h, P, seed, busy);   // (PICTURE is drawn by render(), with its picture)
    }
}

// the palette a picture gives, mixed with the style's own: steer 0 = the style's colours, 1 = only the picture's
inline Palette steerPalette(const Palette& mine, int style, float steer) {
    Palette s = stylePalette(style), out;
    for (int i = 0; i < 5; i++) out.c[i] = mix(s.c[i], mine.c[i], clamp01(steer));
    return out;
}

// keep it a BACKGROUND: the brightest part stays under `ceil` (0..255), so the modules stay the star
inline void tame(Img& im, float ceil, bool lift = false) {
    std::vector<float> l; l.reserve(im.p.size() / 3 / 16 + 1);
    for (size_t i = 0; i < im.p.size(); i += 3 * 16) l.push_back(0.2126f * im.p[i] + 0.7152f * im.p[i + 1] + 0.0722f * im.p[i + 2]);
    if (l.empty()) return;
    size_t k = l.size() * 98 / 100; std::nth_element(l.begin(), l.begin() + k, l.end());
    float p98 = l[k];
    if (p98 > ceil) { float g = ceil / p98; for (float& v : im.p) v *= g; }
    else if (lift && p98 > 1.f && p98 < ceil * 0.6f) { float g = std::min(3.f, ceil * 0.8f / p98); for (float& v : im.p) v *= g; }   // too dark: bring it up
}

// RANDOM: a made-up scheme (a near-black base, a dark tone, three accents around a random hue)
inline RGB hsv(float h, float s, float v) {
    h = std::fmod(h, 1.f); if (h < 0) h += 1.f;
    float i = std::floor(h * 6.f), f = h * 6.f - i, p = v * (1 - s), q = v * (1 - f * s), t = v * (1 - (1 - f) * s);
    switch ((int) i % 6) { case 0: return rgb(v, t, p); case 1: return rgb(q, v, p); case 2: return rgb(p, v, t);
        case 3: return rgb(p, q, v); case 4: return rgb(t, p, v); default: return rgb(v, p, q); }
}
inline Palette randomPalette(std::mt19937& rng) {
    std::uniform_real_distribution<float> U(0.f, 1.f);
    if (U(rng) < 0.4f) {   // PSYCHEDELIC: four neon hues spaced round the wheel, full saturation
        float h = U(rng), step = 0.18f + U(rng) * 0.12f;
        Palette p; p.c[0] = hsv(h + 0.5f, 0.7f, 10.f + U(rng) * 8.f);
        for (int i = 1; i < 5; i++) p.c[i] = hsv(h + step * i, 0.85f + 0.15f * U(rng), 200.f + U(rng) * 55.f);
        return p;
    }
    float h = U(rng), spread = 0.08f + U(rng) * 0.4f;   // close hues, or far apart
    Palette p;
    p.c[0] = hsv(h, 0.6f, 12.f + U(rng) * 8.f);
    p.c[1] = hsv(h + spread * 0.5f, 0.7f, 50.f + U(rng) * 30.f);
    for (int i = 2; i < 5; i++) p.c[i] = hsv(h + spread * (i - 1) * (U(rng) < 0.5f ? 1.f : -1.f), 0.55f + U(rng) * 0.4f, 150.f + U(rng) * 105.f);
    std::sort(p.c + 2, p.c + 5, [](RGB a, RGB b) { return luma(a) < luma(b); });
    return p;
}
// RANDOM with pictures: their colours, accents shuffled
inline Palette shuffled(Palette p, std::mt19937& rng) { std::shuffle(p.c + 2, p.c + 5, rng); return p; }
inline float satOf(RGB c) { float mx = std::max(c.r, std::max(c.g, c.b)), mn = std::min(c.r, std::min(c.g, c.b)); return mx > 1.f ? (mx - mn) / mx : 0.f; }
// a dream's five colours, picked from the picture's 24: a near-black base from its darkest, a dark tone from its darker
// third, and three accents from the rest (the vivid ones more likely), so every dream wears a different set of the
// picture's colours
inline Palette fromWide(const RGB* wide, int n, std::mt19937& rng) {
    Palette p;
    if (n < 5) { for (int i = 0; i < 5; i++) p.c[i] = wide[std::min(i, std::max(0, n - 1))]; return p; }
    std::uniform_real_distribution<float> U(0.f, 1.f);
    int third = std::max(2, n / 3);
    RGB d = wide[0]; float l = std::max(1.f, luma(d)), k0 = std::min(1.f, 14.f / l);
    p.c[0] = rgb(d.r * k0, d.g * k0, d.b * k0);
    RGB d1 = wide[1 + (int) (U(rng) * (third - 1)) % (third - 1)]; float l1 = std::max(1.f, luma(d1)), k1 = std::min(1.f, 70.f / l1);
    p.c[1] = rgb(d1.r * k1, d1.g * k1, d1.b * k1);
    std::vector<int> pool; std::vector<float> wgt;
    for (int i = third; i < n; i++) { pool.push_back(i); wgt.push_back(0.25f + satOf(wide[i]) + luma(wide[i]) / 255.f * 0.5f); }
    for (int a = 2; a < 5; a++) {
        float tot = 0; for (float x : wgt) tot += x;
        float t = U(rng) * tot; size_t k = 0;
        for (; k + 1 < pool.size() && t > wgt[k]; k++) t -= wgt[k];
        p.c[a] = wide[pool[k]];
        if (pool.size() > 1) { pool.erase(pool.begin() + k); wgt.erase(wgt.begin() + k); }
    }
    std::sort(p.c + 2, p.c + 5, [](RGB a, RGB b) { return luma(a) < luma(b); });
    return p;
}

// ---- reading the user's pictures ----
// what DREAM LAB takes from them: five colours (darkest first), how bright and how busy they are (0..1)
static const int WIDE = 64;   // the picture's colours DREAM LAB shows and draws from (Nov 9 2026: 64 from one picture)
struct Reading { Palette pal; RGB wide[WIDE]; int wideN = 0; float bright = 0.3f, busy = 0.5f; int pictures = 0; };

struct Sampler {
    std::vector<RGB> px;   // a thin grid of each picture's pixels (about 4000 per picture)
    float lumSum = 0, gradSum = 0; int lumN = 0, gradN = 0, pictures = 0;
    // rgb: 8-bit RGB (3 bytes a pixel), w x h
    void add(const uint8_t* rgbData, int w, int h) {
        if (!rgbData || w < 4 || h < 4) return;
        pictures++;
        int step = std::max(1, (int) std::sqrt((float) w * h / 4000.f));
        auto P = [&](int x, int y) { const uint8_t* q = rgbData + ((size_t) y * w + x) * 3; return rgb(q[0], q[1], q[2]); };
        for (int y = 0; y < h; y += step) for (int x = 0; x < w; x += step) {
            RGB c = P(x, y); px.push_back(c);
            lumSum += luma(c); lumN++;
            if (x + step < w && y + step < h) {   // busyness: how much neighbouring samples differ
                float gx = luma(P(x + step, y)) - luma(c), gy = luma(P(x, y + step)) - luma(c);
                gradSum += std::sqrt(gx * gx + gy * gy) / std::sqrt((float) step); gradN++;
            }
        }
    }
    // k colours (k-means, starting from spread-out samples, k-means++ style); fewer if the picture has fewer pixels
    std::vector<RGB> kmeans(int k, uint32_t seed) const {
        std::mt19937 rng(seed);
        k = std::min<int>(k, (int) px.size());
        auto d2 = [](RGB a, RGB b) { float x = a.r - b.r, y = a.g - b.g, z = a.b - b.b; return x * x + y * y + z * z; };
        std::vector<RGB> c; c.push_back(px[rng() % px.size()]);
        std::vector<float> d(px.size(), 1e30f);
        while ((int) c.size() < k) {
            float tot = 0;
            for (size_t i = 0; i < px.size(); i++) { d[i] = std::min(d[i], d2(px[i], c.back())); tot += d[i]; }
            if (tot <= 0.f) break;   // fewer distinct colours than k
            float t = std::uniform_real_distribution<float>(0.f, tot)(rng); size_t pick = 0;
            for (; pick + 1 < px.size() && t > d[pick]; pick++) t -= d[pick];
            c.push_back(px[pick]);
        }
        int K = (int) c.size();
        std::vector<int> n(K);
        for (int it = 0; it < 12; it++) {
            std::vector<RGB> sum(K); std::fill(n.begin(), n.end(), 0);
            for (const RGB& p : px) {
                int best = 0; float bd = 1e30f;
                for (int q = 0; q < K; q++) { float dd = d2(p, c[q]); if (dd < bd) { bd = dd; best = q; } }
                sum[best].r += p.r; sum[best].g += p.g; sum[best].b += p.b; n[best]++;
            }
            for (int q = 0; q < K; q++) if (n[q]) c[q] = rgb(sum[q].r / n[q], sum[q].g / n[q], sum[q].b / n[q]);
        }
        return c;
    }
    Reading read(uint32_t seed = 7) const {
        Reading r;
        r.pictures = pictures;
        if (px.size() < 5) { r.pal = stylePalette(NEBULA); return r; }
        r.bright = clamp01(lumSum / std::max(1, lumN) / 255.f);
        r.busy = clamp01(gradSum / std::max(1, gradN) / 24.f);
        // k-means, 5 colours (what the styles draw with), and 24 (what the picture holds: DREAM LAB's swatches, and
        // the pool each dream picks its five from)
        std::vector<RGB> c = kmeans(5, seed);
        std::vector<RGB> w = kmeans(WIDE, seed + 101u);
        std::sort(w.begin(), w.end(), [](RGB a, RGB b) { return luma(a) < luma(b); });
        r.wideN = (int) w.size();
        for (int i = 0; i < r.wideN; i++) r.wide[i] = w[i];
        while (c.size() < 5) c.push_back(c.empty() ? rgb(0, 0, 0) : c.back());
        std::vector<int> idx = {0, 1, 2, 3, 4};
        std::sort(idx.begin(), idx.end(), [&](int a, int b) { return luma(c[a]) < luma(c[b]); });
        for (int i = 0; i < 5; i++) r.pal.c[i] = c[idx[i]];
        // a background: the darkest colour goes near black (keeping its tint), the next stays dark
        RGB d = r.pal.c[0]; float l = std::max(1.f, luma(d)), k0 = std::min(1.f, 14.f / l);
        r.pal.c[0] = rgb(d.r * k0, d.g * k0, d.b * k0);
        RGB d1 = r.pal.c[1]; float l1 = std::max(1.f, luma(d1)), k1 = std::min(1.f, 70.f / l1);
        r.pal.c[1] = rgb(d1.r * k1, d1.g * k1, d1.b * k1);
        return r;
    }
};

// AUTO: the (trippy) styles that suit the picture, best first (busy pictures -> lines and veins, calm ones -> clouds)
inline std::vector<int> autoStyles(const Reading& r) {
    float sat = 0;
    for (int i = 1; i < 5; i++) { RGB c = r.pal.c[i]; float mx = std::max(c.r, std::max(c.g, c.b)), mn = std::min(c.r, std::min(c.g, c.b)); sat += mx > 1 ? (mx - mn) / mx : 0; }
    sat /= 4.f;
    float b = r.busy;
    float score[NUM_STYLES] = {
        1.f - std::fabs(b - 0.35f),          // NEBULA
        0.8f - std::fabs(b - 0.3f) + sat * 0.3f,   // AURORA
        b * 0.9f + 0.1f,                     // MARBLE
        sat * 0.9f + 0.2f,                   // LIQUID
        b * 1.1f,                            // FLOW
        1.f - b,                             // CLOUDS
        b * 0.8f + 0.2f,                     // FIBRES
        sat * 0.6f + (1.f - b) * 0.4f,       // INK
        sat * 0.7f + b * 0.3f,               // KALEIDO
        b * 0.5f + 0.25f,                    // MANDALA
        sat * 0.5f + 0.2f,                   // FLOWER
        sat * 0.6f + 0.15f,                  // JULIA
        b * 0.4f + sat * 0.3f,               // MANDEL
        sat * 0.5f + b * 0.2f,               // TUNNEL
        sat * 0.6f + b * 0.3f,               // PRISM
        (1.f - sat) * 0.6f + b * 0.2f,       // TOPO
        (1.f - sat) * 0.5f + b * 0.3f,       // CRYSTAL
        sat * 0.6f + (1.f - b) * 0.3f,       // LAVA
        b * 0.6f + 0.1f,                     // TESSEL
        sat * 0.5f + b * 0.2f,               // EYES
        sat * 0.4f + b * 0.3f,               // HYPER
        sat * 0.8f + b * 0.2f,               // STICKER
        sat * 0.5f + (1.f - b) * 0.3f,       // BUBBLES
        (1.f - b) * 0.6f + 0.2f,             // MOUNTAINS
        (1.f - b) * 0.5f + (1.f - sat) * 0.2f,   // WAVES
        b * 0.5f + 0.2f,                     // TREES
        b * 0.4f + 0.2f,                     // FERN
        (1.f - b) * 0.5f + 0.15f,            // RIPPLES
        0.f,                                 // PICTURE (never AUTO)
        0.95f + b * 0.2f,                    // GENESIS (near the top: the mathematical one)
    };
    std::vector<int> order;
    for (int t : kTrippy) order.push_back(t);   // the trippy styles only (Nov 9 2026)
    std::sort(order.begin(), order.end(), [&](int a, int c) { return score[a] > score[c]; });
    return order;
}

// ---- RANDOM's extra complexity: a second style laid over the first (screen blend), and a kaleidoscope mirror over the
// whole picture (any style turns into sacred geometry) ----
struct Recipe {
    int style = 0, style2 = -1, folds = 0; uint32_t seed = 1; float busy = 0.5f, mixAmt = 0.6f; Palette pal, pal2;
    // DEPTH AND DIMENSION: persp 1 a floor and ceiling running to a vanishing point, 2 a lens bulge; relief lights the
    // picture like a sculpted surface; dof keeps a band in focus and softens the rest
    int persp = 0; float relief = 0.f; bool dof = false;
    float ceil = 200.f;   // BRIGHT: the brightest the picture may get (0..255)
    // PICTURE (as the style or the layer): the picture itself (shared, read once), and how much it takes the palette
    std::shared_ptr<const std::vector<uint8_t>> pic; int picW = 0, picH = 0; float grade = 0.f;
    // GENESIS: the colours it ramps through (the picture's 24; empty: it makes up a scheme) and its criteria
    std::vector<RGB> pool; float complexC = 0.5f, symC = 0.6f, depthC = 0.4f, dimC = 0.5f; int familyC = -1;
};
inline float lumAt(const Img& im, int x, int y) {
    x = std::max(0, std::min(im.w - 1, x)); y = std::max(0, std::min(im.h - 1, y));
    const float* p = &im.p[((size_t) y * im.w + x) * 3]; return 0.2126f * p[0] + 0.7152f * p[1] + 0.0722f * p[2];
}
inline void sampleReflect(const Img& src, float fx, float fy, float* out) {
    int w = src.w, h = src.h;
    int x = (int) std::floor(fx), y = (int) std::floor(fy);
    x = ((x % (2 * w)) + 2 * w) % (2 * w); if (x >= w) x = 2 * w - 1 - x;
    y = ((y % (2 * h)) + 2 * h) % (2 * h); if (y >= h) y = 2 * h - 1 - y;
    const float* q = &src.p[((size_t) y * w + x) * 3]; out[0] = q[0]; out[1] = q[1]; out[2] = q[2];
}
// the picture as a floor and a ceiling running off to a vanishing point, fading into the distance
inline void corridor(Img& im, uint32_t seed) {
    Img src = im; std::mt19937 rng(seed); std::uniform_real_distribution<float> U(0.f, 1.f);
    float cx = im.w * (0.4f + 0.2f * U(rng)), cy = im.h * (0.42f + 0.16f * U(rng)), cam = im.h * (0.35f + 0.3f * U(rng)), tile = 0.8f + 1.2f * U(rng);
    for (int y = 0; y < im.h; y++) {
        float dy = std::fabs(y - cy) + 1.f, z = cam / dy;   // distance into the picture
        float fog = clamp01(1.f / (0.15f + z * 0.55f));
        for (int x = 0; x < im.w; x++) {
            float u = (x - cx) * z * tile + im.w * 0.5f, v = z * im.h * 0.25f * tile + (y < cy ? im.h * 0.5f : 0.f);
            float c[3]; sampleReflect(src, u, v, c);
            float* o = im.at(x, y); o[0] = c[0] * fog; o[1] = c[1] * fog; o[2] = c[2] * fog;
        }
    }
}
// a lens: the middle swells toward you, the edges curve away and darken
inline void bulge(Img& im, uint32_t seed) {
    Img src = im; std::mt19937 rng(seed); std::uniform_real_distribution<float> U(0.f, 1.f);
    float cx = im.w * (0.4f + 0.2f * U(rng)), cy = im.h * (0.4f + 0.2f * U(rng)), k = 0.45f + 0.5f * U(rng), R = std::hypot((float) im.w, (float) im.h) * 0.5f;
    for (int y = 0; y < im.h; y++) for (int x = 0; x < im.w; x++) {
        float dx = (x - cx) / R, dy = (y - cy) / R, r = std::sqrt(dx * dx + dy * dy) + 1e-6f;
        float rr = std::pow(r, 1.f + k) / std::pow(1.f, k);   // pulls the middle out
        float c[3]; sampleReflect(src, cx + dx / r * rr * R, cy + dy / r * rr * R, c);
        float shade = 1.f - 0.55f * clamp01(r * r);
        float* o = im.at(x, y); o[0] = c[0] * shade; o[1] = c[1] * shade; o[2] = c[2] * shade;
    }
}
// lit from the top left as if the brightness were height: ridges catch the light, valleys fall into shadow
inline void relief(Img& im, float amount, float scale) {
    Img hsrc = im; blurImg(hsrc, 1.5f * scale + 0.3f);
    float lx = -0.55f, ly = -0.6f, lz = 0.58f;
    for (int y = 0; y < im.h; y++) for (int x = 0; x < im.w; x++) {
        float gx = (lumAt(hsrc, x + 1, y) - lumAt(hsrc, x - 1, y)) / 255.f * 6.f * amount;
        float gy = (lumAt(hsrc, x, y + 1) - lumAt(hsrc, x, y - 1)) / 255.f * 6.f * amount;
        float nl = 1.f / std::sqrt(gx * gx + gy * gy + 1.f);
        float d = (-gx * lx - gy * ly + lz) * nl;   // n = (-gx, -gy, 1)
        float shade = 0.45f + 0.9f * clamp01(d), spec = std::pow(clamp01(d), 24.f) * 120.f * amount;
        float* o = im.at(x, y); o[0] = o[0] * shade + spec; o[1] = o[1] * shade + spec; o[2] = o[2] * shade + spec;
    }
}
// depth of field: a band in focus, the rest softer and a touch darker, as if far away
inline void depthOfField(Img& im, uint32_t seed, float scale) {
    std::mt19937 rng(seed); std::uniform_real_distribution<float> U(0.f, 1.f);
    Img b = im; blurImg(b, 6.f * scale + 1.f);
    bool rows = U(rng) < 0.6f; float f = 0.3f + 0.4f * U(rng), width = 0.12f + 0.15f * U(rng);
    for (int y = 0; y < im.h; y++) for (int x = 0; x < im.w; x++) {
        float t = rows ? (float) y / im.h : std::hypot((x - im.w * f) / im.w, (y - im.h * 0.5f) / im.h);
        float a = clamp01((std::fabs(t - (rows ? f : 0.f)) - width) * 3.f);
        float* o = im.at(x, y); const float* q = &b.p[((size_t) y * im.w + x) * 3];
        for (int c = 0; c < 3; c++) o[c] = (o[c] + (q[c] - o[c]) * a) * (1.f - 0.25f * a);
    }
}
inline void mirror(Img& im, int folds, float cxf, float cyf) {
    Img src = im; float seg = 3.14159265f / folds, cx = im.w * cxf, cy = im.h * cyf;
    for (int y = 0; y < im.h; y++) for (int x = 0; x < im.w; x++) {
        float dx = x - cx, dy = y - cy, r = std::sqrt(dx * dx + dy * dy), a = std::atan2(dy, dx);
        float am = std::fabs(std::fmod(a + 100.f * seg, 2 * seg) - seg);
        int sx = (int) (cx + r * std::cos(am)), sy = (int) (cy + r * std::sin(am));
        sx = std::abs(sx) % (2 * im.w); if (sx >= im.w) sx = 2 * im.w - 1 - sx;   // reflect at the edges
        sy = std::abs(sy) % (2 * im.h); if (sy >= im.h) sy = 2 * im.h - 1 - sy;
        float* o = im.at(x, y); const float* q = &src.p[((size_t) sy * im.w + sx) * 3];
        o[0] = q[0]; o[1] = q[1]; o[2] = q[2];
    }
}
}  // namespace dream
#include "DreamMath.hpp"
namespace dream {
inline gen::Criteria criteriaOf(const Recipe& r) { gen::Criteria c; c.complex = r.complexC; c.symmetry = r.symC; c.depth = r.depthC; c.busy = r.busy; c.dimension = r.dimC; c.family = r.familyC; return c; }
inline std::string genesisName(const Recipe& r, int style, uint32_t seed) { return style == GENESIS ? gen::roll(seed, criteriaOf(r), r.pool).name : std::string(kStyleName[style]); }
inline Img drawAny(const Recipe& r, int style, int w, int h, const Palette& P, uint32_t seed) {
    if (style == PICTURE) return picture(w, h, P, seed, r.pic ? *r.pic : std::vector<uint8_t>(), r.picW, r.picH, r.grade);
    if (style == GENESIS) {   // big ones (KEEP) get 2 x 2 samples a pixel: the fine detail stays clean
        std::vector<RGB> pool = r.pool;
        if (pool.empty() && P.c[2].r + P.c[2].g + P.c[2].b > 0 && seed % 3 == 0) pool.assign(P.c, P.c + 5);
        return gen::render(gen::roll(seed, criteriaOf(r), pool), w, h, w >= 1200 ? 2 : 1);
    }
    return draw(style, w, h, P, seed, r.busy);
}
inline Img render(const Recipe& r, int w, int h) {
    Img im = drawAny(r, r.style, w, h, r.pal, r.seed);
    if (r.style2 >= 0) {
        Img b = drawAny(r, r.style2, w, h, r.pal2, r.seed + 977u);
        for (size_t i = 0; i < im.p.size(); i++) {   // screen: both show, the brighter wins
            float a = clamp01(im.p[i] / 255.f), c = clamp01(b.p[i] / 255.f * r.mixAmt);
            im.p[i] = (1.f - (1.f - a) * (1.f - c)) * 255.f;
        }
    }
    if (r.folds > 1) { std::mt19937 rng(r.seed + 31u); std::uniform_real_distribution<float> U(0.42f, 0.58f); float a = U(rng), b = U(rng); mirror(im, r.folds, a, b); }
    float sc = w / 1920.f;
    if (r.persp == 1) corridor(im, r.seed + 41u);
    if (r.persp == 2) bulge(im, r.seed + 43u);
    if (r.relief > 0.f) relief(im, r.relief, sc);
    if (r.dof) depthOfField(im, r.seed + 47u, sc);
    tame(im, r.ceil, r.style2 >= 0 || r.folds > 1 || r.persp > 0 || r.relief > 0.f);   // a layered or mirrored one may come out too dark: lift it
    return im;
}

}  // namespace dream
