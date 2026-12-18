#pragma once
// GENESIS (Nov 9 2026): DREAM LAB's mathematical generator. Every roll builds a GENOME from weighted dice, and the
// criteria (COMPLEX, SYMMETRY, DEPTH, BUSY) only bend the odds, so each roll is new but stays in the trippy world:
//   1. SYMMETRY, applied to the plane BEFORE anything is drawn (so the maths itself becomes the mandala):
//      n-fold mirror or rotation, square / hex wallpaper tilings, hyperbolic Poincare-disk {p,q} tilings (Escher's
//      Circle Limit), a Droste log-polar spiral.
//   2. A FIELD: escape-time fractals (Mandelbrot / multibrot z^2..z^7, Julia with c on the Mandelbrot edge, Burning
//      Ship, Tricorn, Phoenix) coloured by smooth count or ORBIT TRAPS (petals, crosses, rings), Newton basins of
//      z^n - 1, quasicrystals (n-fold plane-wave interference, never repeating), sacred geometry (seed / flower of
//      life, Metatron's cube, star polygons, nested triangles), 3D / 4D wireframes (platonic solids, a hypercube).
//   3. COLOUR: a smooth cyclic ramp through the palette (the picture's 24 colours when there is one), glowing lines.
//   4. LAYERS: one to three of these, blended (screen / add / difference).
// Plain C++ (no Rack): included by DreamEngine.hpp's users after it; tested on its own in tools/dream_test.cpp.
#include <array>
#include <set>
#include <thread>
#include <atomic>
#include <string>

namespace dream {
namespace gen {

static const float PI = 3.14159265358979f, TAU = 6.28318530717959f;
struct V2 { float x, y; };
inline V2 v2(float x, float y) { V2 p; p.x = x; p.y = y; return p; }

// ---- colour: a ramp through the colours, cyclic ----
struct Ramp {
    std::vector<RGB> c;
    RGB at(float t) const {
        if (c.empty()) return rgb(t * 255, t * 255, t * 255);
        float n = (float) c.size();
        t = t - std::floor(t);
        float f = t * n; int i = (int) f % (int) c.size(); float k = f - std::floor(f);
        k = k * k * (3.f - 2.f * k);   // smooth between neighbours
        return mix(c[i], c[(i + 1) % c.size()], k);
    }
};

// ---- the genome ----
enum Family { F_MANDEL, F_JULIA, F_NEWTON, F_QUASI, F_SACRED, F_POLY, F_HYPERB, F_SUPER, F_TUNNEL,
              F_E8, F_CALABI, F_GOLDEN, F_IFS, F_ATTRACT, F_PENTA, NUM_FAMILY };
static const char* const kFamilyName[NUM_FAMILY] = {"MANDELBROT", "JULIA", "NEWTON", "QUASICRYSTAL", "SACRED", "POLYHEDRA", "HYPERBOLIC", "SUPERFORMULA", "TUNNEL",
    "E8", "CALABI-YAU", "GOLDEN", "IFS", "ATTRACTOR", "5D"};
// the PLOTTED families (Nov 9 2026): drawn whole as points and lines (see plotLead), so they only ever lead a genome
inline bool plotted(int f) { return f == F_TUNNEL || f == F_E8 || f == F_CALABI || f == F_GOLDEN || f == F_IFS || f == F_ATTRACT || f == F_PENTA; }
// TUNNEL: DreamEngine's 3D tunnel style (n-gon walls, wormhole bend, grid / lattice / Truchet / ribs / quasicrystal walls)
// as the lead of a genome; others can be laid over it (BLEND) or seen through it (MASK)
enum Sym { S_NONE, S_DIHEDRAL, S_ROTATE, S_SQUARE, S_HEX, S_HYPER, S_DROSTE, S_GOLDEN, S_TRI };   // S_TRI: p3m1 (Nov 18 2026)
static const char* const kSymName[] = {"", "MIRROR", "SPIN", "TILE", "HEX", "DISK", "DROSTE", "GOLDEN", "TRI"};
static const float PHI = 1.6180340f;

struct Criteria { float complex = 0.5f, symmetry = 0.6f, depth = 0.4f, busy = 0.5f, dimension = 0.5f; int family = -1; };
// DIMENSION (Nov 9 2026): 0 keeps to the flat plane (fractals, quasicrystals, sacred line sets, superformula, golden,
// IFS); 1 leans to shapes seen out of higher dimensions (polyhedra and the 4D cube, tunnels, the 3D attractors,
// Calabi-Yau, E8's 8D roots, the 5D shapes)
inline bool deepFamily(int f);   // family: -1 any (DREAM CV's STYLE jack picks one)

struct Layer {
    int family = F_MANDEL;
    // view
    float cx = 0, cy = 0, zoom = 1, rot = 0;
    // symmetry
    int sym = S_NONE, n = 6; float cell = 0.5f; int hp = 5, hq = 4; float drosteK = 0.5f;
    // fractals
    int ftype = 0, power = 2, maxIt = 120, trap = 0; float jr = 0, ji = 0, trapR = 0.5f, trapA = 0;
    // newton / quasi
    int waves = 7; float freq = 6.f; int bands = 0;
    // sacred / poly: lines (x0 y0 x1 y1) and circles (x y r)
    std::vector<std::array<float, 4>> segs; std::vector<std::array<float, 3>> circs;
    // colour
    float cycles = 1.f, phase = 0.f, glow = 1.f, lineW = 0.006f; float bright = 1.f;
    int blend = 0;   // 0 screen, 1 add, 2 difference (for layers after the first)
    float amount = 1.f;
    // HYBRID (Nov 9 2026): how this layer works with the one before it. 0 BLEND (laid over), 1 WARP (this field bends
    // the first's plane), 2 MASK (the first shows only where this one is lit). TRAP is set on the fractal itself
    // (trap 5: its orbits caught on a sacred / polyhedra line set, held in segs / circs)
    int hybrid = 0; float warpAmt = 0.1f;
    uint32_t seed = 1;   // for a TUNNEL or other plotted lead
    bool overlay = false;   // a CONSTELLATION (Nov 9 2026): a plotted family drawn whole and screened over the picture
    // SUPERFORMULA (Gielis): r(phi) = (|cos(m phi / 4) / a|^n2 + |sin(m phi / 4) / b|^n3)^(-1 / n1), nested rings that turn
    struct Super { float m, n1, n2, n3, R, rot; };
    std::vector<Super> supers;
};
struct Genome {
    std::vector<Layer> layers;
    Ramp ramp; RGB base;
    std::string name, hybrid;
    int tier = 2;   // MODERATE (Nov 9 2026): 0 PURE (one family alone), 1 DUO (two), 2 RICH (the full mix)
    // MASTER SYMMETRY (Nov 18 2026, Nick: "refine the math for more super symmetry"; Gemini + Copilot): when the lead is
    // folded, the plane is folded ONCE for the whole picture (the lead's group, centred) and every layer, warp included,
    // works inside that fold, so the finished picture keeps the symmetry exactly (before, each layer had its own group
    // and the warp pushed along unfolded directions: Copilot measured +63% symmetry from this alone)
    bool master = false;
};

// ---- symmetry folds ----
inline V2 rotp(V2 p, float a) { float c = std::cos(a), s = std::sin(a); return v2(p.x * c - p.y * s, p.x * s + p.y * c); }
inline V2 foldDihedral(V2 p, int n) {
    float r = std::sqrt(p.x * p.x + p.y * p.y), a = std::atan2(p.y, p.x), seg = TAU / n;
    a = std::fmod(a + 100.f * seg, seg); if (a > seg * 0.5f) a = seg - a;
    return v2(r * std::cos(a), r * std::sin(a));
}
inline V2 foldRotate(V2 p, int n) {
    float r = std::sqrt(p.x * p.x + p.y * p.y), a = std::atan2(p.y, p.x), seg = TAU / n;
    a = std::fmod(a + 100.f * seg, seg);
    return v2(r * std::cos(a), r * std::sin(a));
}
inline V2 foldSquare(V2 p, float cell) {   // p4m: into the fundamental triangle of a square cell
    float x = p.x / cell, y = p.y / cell;
    x -= std::floor(x + 0.5f); y -= std::floor(y + 0.5f);
    x = std::fabs(x); y = std::fabs(y); if (y > x) std::swap(x, y);
    return v2(x * cell, y * cell);
}
inline V2 foldHex(V2 p, float cell) {   // p6m: the nearest hex centre, then a 6-fold mirror
    const float s3 = 1.7320508f;
    float q = (p.x * s3 / 3.f - p.y / 3.f) / cell, r = (p.y * 2.f / 3.f) / cell;
    float x = q, z = r, y = -x - z;
    float rx = std::round(x), ry = std::round(y), rz = std::round(z);
    float dx = std::fabs(rx - x), dy = std::fabs(ry - y), dz = std::fabs(rz - z);
    if (dx > dy && dx > dz) rx = -ry - rz; else if (dy > dz) ry = -rx - rz; else rz = -rx - ry;
    float hx = cell * (s3 * rx + s3 / 2.f * rz), hy = cell * (1.5f * rz);
    return foldDihedral(v2(p.x - hx, p.y - hy), 6);
}
// the Poincare disk {p,q}: reflect into the fundamental triangle (angles pi/p at the centre, pi/q, pi/2); returns the
// point there and how many reflections it took (its parity makes the checkerboard)
inline V2 foldHyper(V2 p, int P, int Q, int& flips) {
    float sp = std::sin(PI / P), cq = std::cos(PI / Q), den = std::sqrt(std::max(1e-6f, cq * cq - sp * sp));
    float r = sp / den, d = cq / den;   // the third side: a circle centred (d, 0), radius r, orthogonal to the rim
    float m2 = p.x * p.x + p.y * p.y;
    flips = 0;
    if (m2 > 1.f) { p.x /= m2; p.y /= m2; flips++; }   // outside the disk: its mirror image inside, so the frame fills
    for (int it = 0; it < 60; it++) {
        bool moved = false;
        if (p.y < 0) { p.y = -p.y; flips++; moved = true; }
        float a = std::atan2(p.y, p.x);
        if (a > PI / P) { V2 q = rotp(p, -2.f * PI / P); q.y = -q.y; p = q; flips++; moved = true; }   // mirror in the line at pi/p
        float dx = p.x - d, dy = p.y, dd = dx * dx + dy * dy;
        if (dd < r * r) { float k = r * r / dd; p.x = d + dx * k; p.y = dy * k; flips++; moved = true; }
        if (!moved) break;
    }
    return p;
}
inline V2 foldDroste(V2 p, float k, int arms) {   // log-polar: an endless spiral of zooms
    float r = std::sqrt(p.x * p.x + p.y * p.y) + 1e-6f, a = std::atan2(p.y, p.x);
    float period = 1.2f;
    // one turn climbs a whole number of zoom steps, so the spiral closes up with no seam
    float j = std::max(1.f, std::round(k * arms / period));
    float l = std::log(r) - a / TAU * j * period;
    l = std::fmod(l, period); if (l < 0) l += period;
    float rr = std::exp(l - period * 0.6f);
    return v2(rr * std::cos(a * arms), rr * std::sin(a * arms));
}
// GOLDEN: the golden log spiral r = a e^(b theta), b = 2 ln(PHI) / pi: each quarter turn grows by PHI. Folding the plane
// along it repeats the picture in an endless golden zoom
inline V2 foldGolden(V2 p) {
    float r = std::sqrt(p.x * p.x + p.y * p.y) + 1e-6f, a = std::atan2(p.y, p.x);
    float period = 4.f * std::log(PHI);            // one full turn: PHI^4
    float l = std::log(r) - a / TAU * period;       // on the spiral, l stays put
    l = std::fmod(l, period); if (l < 0) l += period;
    float rr = std::exp(l - period * 0.55f);
    return v2(rr * std::cos(a), rr * std::sin(a));
}
// TRI (p3m1, Nov 18 2026): the kaleidoscope of three mirrors round an equilateral triangle (side = cell). Seamless:
// every edge is a mirror. Into one lattice cell first (so a few reflections always reach the triangle), then reflect.
inline V2 foldTri(V2 p, float cell, int& flips) {
    const float s3 = 1.7320508f, c = std::max(1e-4f, cell);
    float v = p.y / (c * s3 * 0.5f), u = p.x / c - 0.5f * v;   // lattice coordinates: a = (c, 0), b = (c / 2, c s3 / 2)
    u -= std::floor(u); v -= std::floor(v);
    p = v2(c * (u + 0.5f * v), c * s3 * 0.5f * v);
    for (int it = 0; it < 12; it++) {
        bool moved = false;
        if (p.y < 0.f) { p.y = -p.y; flips++; moved = true; }
        float d1 = p.x * 0.8660254f - p.y * 0.5f;   // the side from the origin at 60 degrees: stay below it
        if (d1 < 0.f) { p.x -= 2.f * d1 * 0.8660254f; p.y += 2.f * d1 * 0.5f; flips++; moved = true; }
        float d2 = p.x * 0.8660254f + p.y * 0.5f - c * 0.8660254f;   // the far side
        if (d2 > 0.f) { p.x -= 2.f * d2 * 0.8660254f; p.y -= 2.f * d2 * 0.5f; flips++; moved = true; }
        if (!moved) break;
    }
    return p;
}
inline V2 applySym(const Layer& L, V2 p, int& flips) {
    flips = 0;
    switch (L.sym) {
        case S_DIHEDRAL: return foldDihedral(p, L.n);
        case S_ROTATE: return foldRotate(p, L.n);
        case S_SQUARE: return foldSquare(p, L.cell);
        case S_HEX: return foldHex(p, L.cell);
        case S_HYPER: return foldHyper(p, L.hp, L.hq, flips);
        case S_DROSTE: return foldDroste(p, L.drosteK, std::max(1, L.n / 3));
        case S_GOLDEN: return foldGolden(p);
        case S_TRI: return foldTri(p, L.cell, flips);
        default: return p;
    }
}

// ---- fields: each returns a colour position t (cyclic) and how lit it is (0 dark .. 1+) ----
struct Hit { float t = 0, lit = 0; };

inline Hit escape(const Layer& L, V2 p) {
    float zr, zi, cr, ci;
    if (L.family == F_JULIA) { zr = p.x; zi = p.y; cr = L.jr; ci = L.ji; }
    else { cr = p.x; ci = p.y; zr = 0; zi = 0; }
    float pr = 0, pi = 0;   // Phoenix: the previous z
    float trap = 1e9f; int it = 0; float m2 = 0;
    float cyR = 1e9f, cyI = 1e9f; int cyAt = 32;   // the cycle check's saved point, and when it next moves on
    const float B = L.trap ? 64.f : 256.f;
    for (; it < L.maxIt; it++) {
        float xr = zr, xi = zi;
        if (L.ftype == 1) { xr = std::fabs(xr); xi = std::fabs(xi); }   // Burning Ship
        if (L.ftype == 2) xi = -xi;                                      // Tricorn
        // x^power
        float ar = xr, ai = xi;
        for (int k = 1; k < L.power; k++) { float t = ar * xr - ai * xi; ai = ar * xi + ai * xr; ar = t; }
        float nr = ar + cr, ni = ai + ci;
        if (L.ftype == 3) { nr += L.jr * 0.f + (-0.5f) * pr; ni += (-0.5f) * pi; }   // Phoenix
        pr = zr; pi = zi; zr = nr; zi = ni;
        m2 = zr * zr + zi * zi;
        if (L.trap == 1) trap = std::min(trap, std::fabs(std::sqrt(m2) - L.trapR));                       // ring
        else if (L.trap == 2) trap = std::min(trap, std::min(std::fabs(zr), std::fabs(zi)));                 // cross
        else if (L.trap == 3) { float dx = zr - L.trapR * std::cos(L.trapA), dy = zi - L.trapR * std::sin(L.trapA); trap = std::min(trap, std::sqrt(dx * dx + dy * dy)); }   // point
        else if (L.trap == 4) trap = std::min(trap, std::fabs(zr * std::cos(L.trapA) + zi * std::sin(L.trapA)));   // line
        else if (L.trap == 5 && it < 14) {   // HYBRID TRAP: the orbit caught on sacred geometry (first 14 steps: fast)
            float lx = zr * L.trapR, ly = zi * L.trapR, d = 1e9f;
            for (const auto& sg : L.segs) { float vx = sg[2] - sg[0], vy = sg[3] - sg[1], wx = lx - sg[0], wy = ly - sg[1];
                float t = clamp01((wx * vx + wy * vy) / std::max(1e-9f, vx * vx + vy * vy)); float dx = wx - vx * t, dy = wy - vy * t; d = std::min(d, dx * dx + dy * dy); }
            for (const auto& c : L.circs) { float dx = lx - c[0], dy = ly - c[1]; float e = std::sqrt(dx * dx + dy * dy) - c[2]; d = std::min(d, e * e); }
            trap = std::min(trap, std::sqrt(d) * 2.5f);
        }
        if (m2 > B) break;
        // SPEED (Nov 9 2026): the orbit came back to where it was: it is caught for good (inside the set), so stop. A
        // repeating orbit adds nothing new to the trap either, so the picture is the same (Brent's cycle check)
        if (it > 16) {
            float dr = zr - cyR, di = zi - cyI;
            if (dr * dr + di * di < 1e-10f) { it = L.maxIt; break; }
            if (it == cyAt) { cyR = zr; cyI = zi; cyAt *= 2; }
        }
    }
    Hit h;
    if (L.trap) {
        float g = std::exp(-trap * 7.f / std::max(0.2f, L.glow));
        h.t = trap * 1.6f * L.cycles + L.phase; h.lit = std::pow(g, 0.6f) * L.bright * (it >= L.maxIt ? 0.85f : 1.f);
        return h;
    }
    if (it >= L.maxIt) { h.t = L.phase; h.lit = 0.04f; return h; }   // inside: near black
    float mu = it + 1.f - std::log(std::log(std::max(1.0001f, std::sqrt(m2)))) / std::log((float) L.power);
    h.t = std::log(std::max(1.f, mu)) * 0.45f * L.cycles + L.phase;
    // the far outside stays dark; the light gathers at the edge of the set (log of the smooth count)
    float e = clamp01((std::log(std::max(1.f, mu)) - std::log(3.f)) / (std::log((float) L.maxIt * 0.5f) - std::log(3.f)));
    h.lit = std::pow(e, 1.35f) * 1.15f * L.bright;
    return h;
}
inline Hit newton(const Layer& L, V2 p) {
    float zr = p.x, zi = p.y; int it = 0; const int N = L.n;
    for (; it < 40; it++) {
        // z^(n-1)
        float ar = 1, ai = 0;
        for (int k = 0; k < N - 1; k++) { float t = ar * zr - ai * zi; ai = ar * zi + ai * zr; ar = t; }
        float fr = ar * zr - ai * zi - 1.f, fi = ar * zi + ai * zr;          // z^n - 1
        float dr = N * ar, di = N * ai, dd = dr * dr + di * di + 1e-12f;     // n z^(n-1)
        float qr = (fr * dr + fi * di) / dd, qi = (fi * dr - fr * di) / dd;
        zr -= qr; zi -= qi;
        if (qr * qr + qi * qi < 1e-7f) break;
    }
    float a = std::atan2(zi, zr); int root = ((int) std::lround(a / TAU * N) % N + N) % N;
    Hit h; h.t = (float) root / N * L.cycles + L.phase + it * 0.012f;
    h.lit = (0.12f + 0.9f * (1.f - std::exp(-it * 0.12f))) * L.bright;   // the basin edges (slow to settle) light up
    return h;
}
inline Hit quasi(const Layer& L, V2 p) {
    float s = 0;
    for (int k = 0; k < L.waves; k++) { float a = PI * k / L.waves; s += std::cos(L.freq * (p.x * std::cos(a) + p.y * std::sin(a)) + L.phase * k); }
    s /= L.waves;   // -1..1
    Hit h; h.t = s * 0.5f * L.cycles + L.phase;
    float v = 0.5f + 0.5f * s;
    if (L.bands > 0) v = 0.5f + 0.5f * std::cos(s * L.bands * PI);   // contour bands
    h.lit = (0.15f + 0.85f * v) * L.bright;
    return h;
}
inline float segDist(V2 p, const std::array<float, 4>& s) {
    float vx = s[2] - s[0], vy = s[3] - s[1], wx = p.x - s[0], wy = p.y - s[1];
    float t = clamp01((wx * vx + wy * vy) / std::max(1e-9f, vx * vx + vy * vy));
    float dx = wx - vx * t, dy = wy - vy * t; return std::sqrt(dx * dx + dy * dy);
}
inline Hit lines(const Layer& L, V2 p) {
    float d = 1e9f;
    for (const auto& s : L.segs) d = std::min(d, segDist(p, s));
    for (const auto& c : L.circs) { float dx = p.x - c[0], dy = p.y - c[1]; d = std::min(d, std::fabs(std::sqrt(dx * dx + dy * dy) - c[2])); }
    Hit h;
    float core = std::exp(-d / L.lineW), halo = std::exp(-d / (L.lineW * 7.f)) * 0.45f * L.glow;
    h.lit = std::min(1.4f, core + halo) * L.bright;
    h.t = std::sqrt(p.x * p.x + p.y * p.y) * 0.8f * L.cycles + L.phase;
    return h;
}

// SUPERFORMULA: the nearest of the nested supershape rings, as glowing lines
inline float superR(const Layer::Super& S, float phi) {
    float t = S.m * phi * 0.25f;
    float v = std::pow(std::fabs(std::cos(t)), S.n2) + std::pow(std::fabs(std::sin(t)), S.n3);
    return S.R * std::pow(std::max(1e-6f, v), -1.f / S.n1);
}
inline Hit superHit(const Layer& L, V2 p) {
    float r = std::sqrt(p.x * p.x + p.y * p.y), a = std::atan2(p.y, p.x), d = 1e9f; int best = 0;
    for (size_t i = 0; i < L.supers.size(); i++) {
        const Layer::Super& S = L.supers[i];
        float R0 = superR(S, a - S.rot), R1 = superR(S, a - S.rot + 0.002f);
        float slope = (R1 - R0) / 0.002f;   // the curve's steepness: turns |r - R| into a true distance
        float di = std::fabs(r - R0) / std::sqrt(1.f + slope * slope / std::max(1e-4f, r * r));
        if (di < d) { d = di; best = (int) i; }
    }
    Hit h;
    float core = std::exp(-d / L.lineW), halo = std::exp(-d / (L.lineW * 7.f)) * 0.45f * L.glow;
    h.lit = std::min(1.4f, core + halo) * L.bright;
    h.t = best * 0.13f * L.cycles + r * 0.5f + L.phase;
    return h;
}
inline void superRings(Layer& L, std::mt19937& rng, const Criteria& cr) {
    std::uniform_real_distribution<float> U(0.f, 1.f);
    static const float M[] = {3, 4, 5, 6, 7, 8, 10, 12, 16, 2.5f, 3.5f};   // the fractional ones never close: spirograph-like
    int rings = 3 + (int) (U(rng) * (4 + 10 * cr.complex));
    float m = M[(int) (U(rng) * 11) % 11];
    float n1 = 0.3f + 6.f * U(rng) * U(rng), n2 = 0.5f + 8.f * U(rng), n3 = U(rng) < 0.6f ? n2 : 0.5f + 8.f * U(rng);
    float twist = (U(rng) - 0.5f) * 0.5f, R0 = 0.9f, shrink = 0.72f + 0.2f * U(rng);
    bool morph = U(rng) < 0.5f;   // the shape changes as the rings shrink
    for (int i = 0; i < rings; i++) {
        Layer::Super S; S.m = m; S.n1 = n1 * (morph ? 1.f + 0.25f * i : 1.f); S.n2 = n2; S.n3 = n3;
        S.R = R0 * std::pow(shrink, (float) i); S.rot = twist * i;
        float scale = superR(S, 0.3f) / S.R; if (scale > 1.5f) S.R /= scale;   // keep spiky ones on the canvas
        L.supers.push_back(S);
    }
}

// ---- building the line sets ----
inline void addPolygon(Layer& L, float cx, float cy, float R, int n, int step, float a0) {   // a star polygon {n/step}
    for (int i = 0; i < n; i++) {
        float a = a0 + TAU * i / n, b = a0 + TAU * ((i + step) % n) / n;
        L.segs.push_back({cx + R * std::cos(a), cy + R * std::sin(a), cx + R * std::cos(b), cy + R * std::sin(b)});
    }
}
inline void sacred(Layer& L, std::mt19937& rng, const Criteria& cr) {
    std::uniform_real_distribution<float> U(0.f, 1.f);
    int kinds = 1 + (int) (U(rng) * (1.f + 2.5f * cr.complex));
    for (int k = 0; k < kinds; k++) {
        float pick = U(rng), R = (k == 0 ? 0.55f : 0.3f) + 0.35f * U(rng);   // the first set fills the frame
        if (pick < 0.25f) {   // seed / flower of life: circles on a hex lattice
            int rings = 1 + (int) (U(rng) * (1.f + 3.f * cr.complex)); float r = R / (rings + 0.5f);
            for (int q = -rings; q <= rings; q++) for (int s = -rings; s <= rings; s++) {
                if (std::abs(q + s) > rings) continue;
                L.circs.push_back({r * (q + s * 0.5f), r * s * 0.8660254f, r});
            }
            L.circs.push_back({0, 0, r * (rings + 1)});
        }
        else if (pick < 0.45f) {   // Metatron's cube: 13 centres, every pair joined, a circle on each
            float r = R / 3.f; std::vector<V2> c = {v2(0, 0)};
            for (int i = 0; i < 6; i++) { float a = TAU * i / 6 + PI / 6; c.push_back(v2(r * std::cos(a), r * std::sin(a))); c.push_back(v2(2 * r * std::cos(a), 2 * r * std::sin(a))); }
            for (size_t i = 0; i < c.size(); i++) { L.circs.push_back({c[i].x, c[i].y, r * 0.5f}); for (size_t j = i + 1; j < c.size(); j++) L.segs.push_back({c[i].x, c[i].y, c[j].x, c[j].y}); }
        }
        else if (pick < 0.75f) {   // nested star polygons, turning as they shrink
            int n = 5 + (int) (U(rng) * 8), step = 1 + (int) (U(rng) * (n / 2 - 1)), nest = 2 + (int) (U(rng) * (2 + 5 * cr.complex));
            float tw = (U(rng) - 0.5f) * 0.6f;
            for (int i = 0; i < nest; i++) addPolygon(L, 0, 0, R * std::pow(0.72f, (float) i), n, step, tw * i - PI / 2);
        }
        else {   // yantra: triangles up and down, nested, inside a circle and a lotus of arcs
            int t = 3 + (int) (U(rng) * 4);
            for (int i = 0; i < t; i++) { float s = R * (1.f - 0.18f * i); addPolygon(L, 0, s * 0.1f * (i % 2 ? 1 : -1), s, 3, 1, (i % 2 ? PI / 2 : -PI / 2)); }
            L.circs.push_back({0, 0, R * 1.05f});
            int pet = 8 + 4 * (int) (U(rng) * 3);
            for (int i = 0; i < pet; i++) { float a = TAU * i / pet; L.circs.push_back({R * 1.2f * std::cos(a), R * 1.2f * std::sin(a), R * 0.26f}); }
        }
    }
}
// platonic solids and a hypercube, turned in 3D (4D), seen in perspective
inline void poly3d(Layer& L, std::mt19937& rng, const Criteria& cr) {
    std::uniform_real_distribution<float> U(0.f, 1.f);
    std::vector<std::array<float, 4>> V; std::vector<std::pair<int, int>> E;
    const float g = 1.618034f;
    int kind = (int) (U(rng) * 5);
    if (kind == 0) {   // icosahedron
        float P[12][3] = {{0, 1, g}, {0, -1, g}, {0, 1, -g}, {0, -1, -g}, {1, g, 0}, {-1, g, 0}, {1, -g, 0}, {-1, -g, 0}, {g, 0, 1}, {-g, 0, 1}, {g, 0, -1}, {-g, 0, -1}};
        for (auto& p : P) V.push_back({p[0], p[1], p[2], 0});
    }
    else if (kind == 1) {   // dodecahedron
        float a = 1.f / g;
        for (int i = 0; i < 8; i++) V.push_back({(i & 1) ? 1.f : -1.f, (i & 2) ? 1.f : -1.f, (i & 4) ? 1.f : -1.f, 0});
        for (int i = 0; i < 4; i++) { float s1 = (i & 1) ? 1 : -1, s2 = (i & 2) ? 1 : -1; V.push_back({0, s1 * a, s2 * g, 0}); V.push_back({s1 * a, s2 * g, 0, 0}); V.push_back({s1 * g, 0, s2 * a, 0}); }
    }
    else if (kind == 2) {   // octahedron + cube (a compound)
        for (int i = 0; i < 3; i++) for (int s = -1; s <= 1; s += 2) { std::array<float, 4> p = {0, 0, 0, 0}; p[i] = s * 1.5f; V.push_back(p); }
        for (int i = 0; i < 8; i++) V.push_back({(i & 1) ? 1.f : -1.f, (i & 2) ? 1.f : -1.f, (i & 4) ? 1.f : -1.f, 0});
    }
    else {   // hypercube (4D)
        for (int i = 0; i < 16; i++) V.push_back({(i & 1) ? 1.f : -1.f, (i & 2) ? 1.f : -1.f, (i & 4) ? 1.f : -1.f, (i & 8) ? 1.f : -1.f});
        for (int i = 0; i < 16; i++) for (int b = 0; b < 4; b++) { int j = i ^ (1 << b); if (j > i) E.push_back({i, j}); }
    }
    if (E.empty()) {   // edges: the pairs at the shortest distance
        float best = 1e9f;
        for (size_t i = 0; i < V.size(); i++) for (size_t j = i + 1; j < V.size(); j++) {
            float d = 0; for (int c = 0; c < 4; c++) d += (V[i][c] - V[j][c]) * (V[i][c] - V[j][c]);
            best = std::min(best, d);
        }
        for (size_t i = 0; i < V.size(); i++) for (size_t j = i + 1; j < V.size(); j++) {
            float d = 0; for (int c = 0; c < 4; c++) d += (V[i][c] - V[j][c]) * (V[i][c] - V[j][c]);
            if (d < best * 1.05f || (kind == 2 && d < best * 1.6f)) E.push_back({(int) i, (int) j});
        }
    }
    int copies = 1 + (int) (U(rng) * (1.f + 2.f * cr.complex));
    for (int cp = 0; cp < copies; cp++) {
        float a1 = U(rng) * TAU, a2 = U(rng) * TAU, a3 = U(rng) * TAU, a4 = U(rng) * TAU, sc = 0.52f * std::pow(0.7f, (float) cp) * (kind == 3 ? 0.85f : 1.f);
        std::vector<V2> P2;
        for (auto v : V) {
            float x = v[0], y = v[1], z = v[2], w = v[3];
            float t; t = x * std::cos(a4) - w * std::sin(a4); w = x * std::sin(a4) + w * std::cos(a4); x = t;   // 4D: x-w
            float k4 = 2.5f / (3.5f - w); x *= k4; y *= k4; z *= k4;
            t = x * std::cos(a1) - y * std::sin(a1); y = x * std::sin(a1) + y * std::cos(a1); x = t;
            t = y * std::cos(a2) - z * std::sin(a2); z = y * std::sin(a2) + z * std::cos(a2); y = t;
            t = x * std::cos(a3) - z * std::sin(a3); z = x * std::sin(a3) + z * std::cos(a3); x = t;
            float k3 = 3.2f / (4.5f + z * (0.5f + cr.depth));   // perspective (DEPTH: stronger)
            P2.push_back(v2(x * k3 * sc, y * k3 * sc));
        }
        for (auto& e : E) L.segs.push_back({P2[e.first].x, P2[e.first].y, P2[e.second].x, P2[e.second].y});
    }
}

// ---- rolling a genome ----
inline int weighted(std::mt19937& rng, const std::vector<float>& w) {
    float tot = 0; for (float x : w) tot += x;
    float t = std::uniform_real_distribution<float>(0.f, tot)(rng);
    for (size_t i = 0; i < w.size(); i++) { if (t < w[i]) return (int) i; t -= w[i]; }
    return (int) w.size() - 1;
}
// the colours: the given ones (the picture's 24, or a palette), a run of 5-10 of them in a random order and direction
inline Ramp makeRamp(const std::vector<RGB>& pool, std::mt19937& rng) {
    std::uniform_real_distribution<float> U(0.f, 1.f);
    Ramp r;
    std::vector<RGB> bright;
    for (const RGB& c : pool) if (luma(c) > 40.f) bright.push_back(c);
    if (bright.size() < 3) bright = pool;
    std::shuffle(bright.begin(), bright.end(), rng);
    int n = std::min<int>((int) bright.size(), 5 + (int) (U(rng) * 6));
    for (int i = 0; i < n; i++) r.c.push_back(bright[i]);
    if (U(rng) < 0.5f) std::sort(r.c.begin(), r.c.end(), [](RGB a, RGB b) { return luma(a) < luma(b); });   // sometimes a dark-to-light ramp
    return r;
}
// a made-up scheme when there is no picture: hues by the golden angle, a triad or close neighbours, neon or deep
inline std::vector<RGB> schemeColours(std::mt19937& rng) {
    std::uniform_real_distribution<float> U(0.f, 1.f);
    std::vector<RGB> out; float h0 = U(rng); int kind = (int) (U(rng) * 3);
    for (int i = 0; i < 8; i++) {
        float h = kind == 0 ? h0 + i * 0.381966f : kind == 1 ? h0 + (i % 3) / 3.f + (U(rng) - 0.5f) * 0.05f : h0 + (U(rng) - 0.5f) * 0.25f;
        out.push_back(hsv(h, 0.65f + 0.35f * U(rng), 140.f + 115.f * U(rng)));
    }
    return out;
}
inline bool deepFamily(int f) { return f == F_POLY || f == F_TUNNEL || f == F_E8 || f == F_CALABI || f == F_ATTRACT || f == F_PENTA; }
// a family by weight, the weights bent by DIMENSION: flat ones x (1.6 - 1.2 d), deep ones x (0.3 + 1.7 d)
inline int weightedDim(std::mt19937& rng, float d, std::vector<float> w) {
    for (size_t f = 0; f < w.size(); f++) w[f] *= deepFamily((int) f) ? 0.3f + 1.7f * d : 1.6f - 1.2f * d;
    return weighted(rng, w);
}
inline Layer rollLayer(std::mt19937& rng, const Criteria& cr, int depthIdx) {
    std::uniform_real_distribution<float> U(0.f, 1.f);
    Layer L;
    // the family: fractals and mandalas lead
    L.family = depthIdx == 0 && cr.family >= 0 && cr.family < NUM_FAMILY ? cr.family
             : weightedDim(rng, cr.dimension, {3.f, 2.6f, 1.2f, 1.4f, 2.2f, 1.0f + cr.depth, 0.4f + 0.5f * cr.symmetry, 2.0f,
                              depthIdx == 0 ? 1.0f + 1.2f * cr.depth : 0.f,                       // TUNNEL
                              depthIdx == 0 ? 1.3f + 0.6f * cr.symmetry : 0.f,                    // E8
                              depthIdx == 0 ? 1.2f + 0.8f * cr.depth : 0.f,                       // CALABI-YAU
                              depthIdx == 0 ? 1.6f : 0.f,                                         // GOLDEN
                              depthIdx == 0 ? 2.0f + cr.complex : 0.f,                            // IFS
                              depthIdx == 0 ? 1.5f + cr.complex : 0.f,                            // ATTRACTOR
                              depthIdx == 0 ? 1.4f + 0.8f * cr.depth : 0.f});                     // 5D
    if (plotted(L.family) && depthIdx > 0) L.family = F_QUASI;   // the plotted ones only ever lead
    L.seed = (uint32_t) rng();
    if (plotted(L.family)) { L.sym = S_NONE; return L; }   // they bring their own geometry
    if (L.family == F_HYPERB) { L.family = weighted(rng, {0.5f, 2.f, 1.f, 1.2f, 1.5f, 0, 0, 1.2f, 0, 0, 0, 0, 0, 0, 0}); L.sym = S_HYPER; }   // hyperbolic is a symmetry over another field
    // symmetry (SYMMETRY: more often, more folds)
    else if (U(rng) < 0.35f + 0.6f * cr.symmetry) {
        L.sym = weighted(rng, {0, 3.4f, 1.2f, 0.8f, 0.9f, 0.35f + 0.5f * cr.depth, 0.5f + 0.8f * cr.depth, 0.7f, 0.8f});
    }
    // (Nov 18 2026: 7 and 9 dropped, they clash with the tilings and each other; SYMMETRY reaches the higher orders)
    static const int N[] = {3, 4, 5, 6, 8, 10, 12, 16};
    L.n = N[(int) (U(rng) * (4 + 4 * cr.symmetry)) % 8];
    L.cell = 0.18f + 0.35f * U(rng);
    static const int HP[][2] = {{5, 4}, {4, 5}, {6, 4}, {7, 3}, {8, 3}, {3, 7}, {5, 5}, {4, 6}, {3, 8}, {6, 5}};
    int hi = (int) (U(rng) * 10); L.hp = HP[hi][0]; L.hq = HP[hi][1];
    L.drosteK = 0.3f + 0.8f * U(rng);
    L.rot = U(rng) * TAU;
    L.cycles = 0.6f + 2.4f * U(rng) * (0.5f + cr.busy); L.phase = U(rng);
    L.glow = 0.6f + 1.2f * U(rng); L.bright = 1.f;
    L.maxIt = 60 + (int) (220 * cr.complex * U(rng)) + 40;
    switch (L.family) {
        case F_MANDEL: {
            L.ftype = weighted(rng, {4.f, 1.2f, 1.f, 0.6f});
            L.power = L.ftype == 0 ? weighted(rng, {0, 0, 4, 2, 1.6f, 1.2f, 1, 0.8f}) : 2;
            if (L.power < 2) L.power = 2;
            // where to look: the whole set (its (power-1)-fold symmetry is a mandala already), or into its edge
            static const float SPOT[][3] = {{-0.743644f, 0.131826f, 0.004f}, {-0.1011f, 0.9563f, 0.01f}, {0.2849f, 0.0122f, 0.006f},
                {-1.25066f, 0.02012f, 0.002f}, {-0.7453f, 0.1127f, 0.003f}, {0.3245f, 0.04855f, 0.005f}, {-0.16070f, 1.03758f, 0.008f},
                {-1.7685f, 0.0017f, 0.003f}, {0.42884f, -0.231345f, 0.004f}, {-0.8f, 0.156f, 0.04f}};
            if (L.ftype == 0 && L.power == 2 && L.sym == S_NONE && U(rng) < 0.6f) {   // deep zooms only unfolded (folded, they go flat)
                const float* s = SPOT[(int) (U(rng) * 10) % 10];
                L.cx = s[0]; L.cy = s[1]; L.zoom = s[2] * (0.4f + 1.6f * U(rng));
            }
            else if (L.ftype == 1 && L.sym == S_NONE) { L.cx = -1.762f; L.cy = -0.028f; L.zoom = 0.04f + 0.06f * U(rng); }
            else { L.cx = L.ftype == 0 && L.power == 2 ? -0.5f : 0.f; L.cy = 0; L.zoom = 1.25f + 0.3f * U(rng); }
            if (L.sym != S_NONE && L.sym != S_HYPER) { L.zoom *= 1.f; }
            L.trap = U(rng) < 0.45f ? 1 + (int) (U(rng) * 4) : 0;
            break;
        }
        case F_JULIA: {
            L.power = weighted(rng, {0, 0, 5, 2, 1.5f, 1.f, 0.8f, 0.6f});
            if (L.power < 2) L.power = 2;
            L.ftype = U(rng) < 0.85f ? 0 : 2;
            if (L.power == 2) {   // c on the main cardioid's edge (just outside): the most intricate Julias
                float t = U(rng) * TAU, k = 1.0f + (U(rng) - 0.3f) * 0.04f;
                L.jr = (0.5f * std::cos(t) - 0.25f * std::cos(2 * t)) * k; L.ji = (0.5f * std::sin(t) - 0.25f * std::sin(2 * t)) * k;
            }
            else { float a = U(rng) * TAU, r = 0.55f + 0.35f * U(rng); L.jr = r * std::cos(a); L.ji = r * std::sin(a); }
            L.zoom = 1.3f + 0.4f * U(rng);
            L.trap = U(rng) < 0.55f ? 1 + (int) (U(rng) * 4) : 0;
            break;
        }
        case F_NEWTON: L.n = 3 + (int) (U(rng) * 6); L.zoom = 1.2f + 1.0f * U(rng); break;
        case F_QUASI: { static const int WV[7] = {5, 7, 8, 9, 11, 12, 13}; L.waves = WV[(int) (U(rng) * 7) % 7]; } L.freq = 10.f + 40.f * cr.busy * U(rng) + 8.f; L.bands = U(rng) < 0.5f ? 2 + (int) (U(rng) * 6) : 0; L.zoom = 1.f; break;
        case F_SACRED: sacred(L, rng, cr); L.zoom = 1.f; break;
        case F_SUPER: superRings(L, rng, cr); L.zoom = 1.f; break;
        default: poly3d(L, rng, cr); L.zoom = 1.f; break;
    }
    L.trapR = 0.3f + 0.9f * U(rng); L.trapA = U(rng) * TAU;
    L.lineW = (0.0025f + 0.006f * U(rng)) * (depthIdx ? 0.8f : 1.f);
    if (L.sym == S_HYPER) { L.zoom = L.family == F_SACRED || L.family == F_POLY || L.family == F_SUPER ? 2.5f : 2.2f; if (L.family == F_MANDEL) { L.cx = -0.5f; L.cy = 0; } }
    return L;
}
inline Genome rollRaw(uint32_t seed, const Criteria& cr, const std::vector<RGB>& pool) {
    std::mt19937 rng(seed);
    std::uniform_real_distribution<float> U(0.f, 1.f);
    Genome g;
    std::vector<RGB> cols = pool.size() >= 3 ? pool : schemeColours(rng);
    g.ramp = makeRamp(cols, rng);
    RGB dk = cols[0]; for (const RGB& c : cols) if (luma(c) < luma(dk)) dk = c;
    float mxc = std::max(dk.r, std::max(dk.g, dk.b));   // darken by the strongest channel (a deep blue is "dark" by luma only)
    float k = std::min(1.f, 16.f / std::max(1.f, mxc)); g.base = rgb(dk.r * k, dk.g * k, dk.b * k);
    // HYBRID: most genomes are two families working inside each other (TRAP, WARP, MASK) or laid over (BLEND)
    g.layers.reserve(8);   // (L0 below stays valid: at most 5 layers are added)
    g.layers.push_back(rollLayer(rng, cr, 0));
    Layer& L0 = g.layers[0];
    bool fractal = L0.family == F_MANDEL || L0.family == F_JULIA, tunnelLead = plotted(L0.family);
    g.hybrid = ""; int extra = 0;
    // one more layer working with what is there: BLEND (laid over), WARP (bends the lead's plane), MASK (shows the picture
    // so far only where it is lit). Nov 9 2026: every genome gets at least one, busy ones up to four
    auto addLayer = [&](int depthIdx, bool first) {
        int mode = weighted(rng, {1.f, tunnelLead ? 0.f : 1.3f, first && fractal ? 1.6f : 0.f, 0.9f});   // BLEND, WARP, TRAP, MASK
        if (mode == 2) {   // TRAP: the fractal's orbits caught on sacred geometry or a polyhedron
            Layer tmp; Criteria c2 = cr; c2.complex = std::min(cr.complex, 0.35f);
            if (U(rng) < 0.7f) sacred(tmp, rng, c2); else poly3d(tmp, rng, c2);
            while (tmp.segs.size() > 30) tmp.segs.pop_back();
            while (tmp.circs.size() > 24) tmp.circs.pop_back();
            L0.segs = tmp.segs; L0.circs = tmp.circs; L0.trap = 5; L0.trapR = 0.35f + 0.3f * U(rng);
            g.hybrid = U(rng) < 0.7f && !tmp.circs.empty() ? "SACRED TRAP" : "GEOMETRY TRAP";
            return;
        }
        Layer L = rollLayer(rng, cr, depthIdx);
        std::string what;
        if (mode == 1) {   // WARP: a smooth field (quasicrystal, Newton, a Julia) bends the first one's plane
            if (L.family == F_SACRED || L.family == F_POLY || L.family == F_SUPER) L.family = U(rng) < 0.6f ? F_QUASI : F_NEWTON;
            if (L.family == F_QUASI && L.waves == 0) L.waves = 7;
            L.hybrid = 1; L.warpAmt = (0.03f + 0.12f * U(rng)) * (0.6f + cr.complex);
            what = std::string(kFamilyName[L.family]) + " WARP";
        }
        else if (mode == 3 && first) { L.hybrid = 2; what = std::string(kFamilyName[L.family]) + " MASK"; }
        else {
            L.blend = weighted(rng, {3.f, 1.2f, 1.f}); L.amount = (first ? 0.35f : 0.25f) + 0.4f * U(rng);
            what = std::string("+ ") + kFamilyName[L.family];
        }
        if (L0.sym != S_NONE) {   // MASTER SYMMETRY: every layer inside the lead's fold (same group, order, cell, disk)
            L.sym = L0.sym; L.n = L0.n; L.cell = L0.cell; L.hp = L0.hp; L.hq = L0.hq; L.drosteK = L0.drosteK;
            if (L.family == F_MANDEL && L.sym != S_HYPER) { L.cx = L.ftype == 0 && L.power == 2 ? -0.5f : 0.f; L.cy = 0; L.zoom = 1.25f; }   // (folded, a deep zoom goes flat)
        }
        else if (U(rng) < 0.5f) { L.sym = L0.sym; L.n = L0.n; }   // often folded the same way: they lock together
        L.phase += 0.17f * depthIdx;   // each its own stretch of the colours
        g.layers.push_back(L);
        if (first) g.hybrid = what; else extra++;
    };
    // MODERATE (Nov 9 2026): not every dream is the full mix. Some are one family alone (a pure sacred geometry, a
    // pure quasicrystal, a lone attractor), some two, the rest the rich blend; BUSY moves the odds toward rich
    float tr = U(rng), pPure = 0.34f * (1.25f - cr.complex), pDuo = 0.30f;
    g.tier = tr < pPure ? 0 : tr < pPure + pDuo ? 1 : 2;
    g.master = L0.sym != S_NONE && L0.sym != S_HYPER && !tunnelLead;   // (the disk folds per layer: its rim fade needs the unfolded point)
    if (g.tier >= 1) addLayer(1, true);
    if (g.tier == 2) {
        if (U(rng) < 0.55f + 0.35f * cr.complex) addLayer(2, false);
        if (U(rng) < 0.25f + 0.45f * cr.complex) addLayer(3, false);
        if (U(rng) < 0.1f + 0.3f * cr.complex) addLayer(3, false);
    }
    // a CONSTELLATION: one of the plotted maths families (E8, Calabi-Yau, golden, IFS, attractor, 5D) glowing over the lot
    std::string over;
    if (!g.master && (g.tier == 2 ? U(rng) < (tunnelLead ? 0.3f : 0.45f) + 0.3f * cr.complex : g.tier == 1 && !tunnelLead && U(rng) < 0.15f)) {
        Layer L; L.seed = (uint32_t) rng();
        do L.family = weightedDim(rng, cr.dimension, {0, 0, 0, 0, 0, 0, 0, 0, 0, 1.2f, 1.f, 1.2f, 1.4f, 1.3f, 1.2f}); while (L.family == L0.family);
        L.sym = S_NONE; L.overlay = true; L.amount = 0.55f + 0.4f * U(rng);
        L.cycles = U(rng) < 0.5f ? 1.f : 2.f; L.phase = U(rng);
        g.layers.push_back(L); over = kFamilyName[L.family];
    }
    // a name: what it is
    g.name = kFamilyName[L0.family];
    if (L0.family == F_MANDEL && L0.power > 2) g.name = "MULTIBROT";
    if (L0.family == F_MANDEL && L0.ftype == 1) g.name = "BURNING SHIP";
    if (L0.family == F_MANDEL && L0.ftype == 2) g.name = "TRICORN";
    if (L0.family == F_MANDEL && L0.ftype == 3) g.name = "PHOENIX";
    if (L0.sym != S_NONE) g.name += std::string(" \xc2\xb7 ") + kSymName[L0.sym] + (L0.sym <= S_ROTATE ? std::to_string(L0.n) : "");
    if (!g.hybrid.empty()) g.name += (g.hybrid[0] == '+' ? " " : " \xc3\x97 ") + g.hybrid;
    if (!over.empty()) g.name += " \xe2\x8a\x95 " + over;   // (+) in a circle: the constellation
    if (extra) g.name += " \xc2\xb7 " + std::to_string((int) g.layers.size()) + " LAYERS";
    return g;
}

// ---- PLOTTED families: points and lines into a density canvas, then a log tone-map (as fractal flames do) ----
struct Canvas {
    int w, h; float s; std::vector<float> d, t;   // density and the summed colour position
    Canvas(int w_, int h_) : w(w_), h(h_), s(h_ * 0.5f), d((size_t) w_ * h_, 0.f), t((size_t) w_ * h_, 0.f) {}
    // a point in the -1..1 (short side) frame, spread over 4 pixels
    void splat(float x, float y, float wt, float c) {
        float fx = x * s + w * 0.5f - 0.5f, fy = y * s + h * 0.5f - 0.5f;
        int ix = (int) std::floor(fx), iy = (int) std::floor(fy); float ax = fx - ix, ay = fy - iy;
        if (ix < 0 || iy < 0 || ix + 1 >= w || iy + 1 >= h) return;
        float k[4] = {(1 - ax) * (1 - ay) * wt, ax * (1 - ay) * wt, (1 - ax) * ay * wt, ax * ay * wt};
        size_t i0 = (size_t) iy * w + ix;
        size_t idx[4] = {i0, i0 + 1, i0 + w, i0 + w + 1};
        for (int q = 0; q < 4; q++) { d[idx[q]] += k[q]; t[idx[q]] += k[q] * c; }
    }
    void line(float x0, float y0, float x1, float y1, float wt, float c) {
        float len = std::sqrt((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0)) * s;
        int n = std::max(1, (int) (len * 1.4f));
        for (int i = 0; i <= n; i++) { float u = (float) i / n; splat(x0 + (x1 - x0) * u, y0 + (y1 - y0) * u, wt / 1.4f, c); }
    }
};
// the frame a cloud of points needs: its middle and a scale that fits its 1st..99th percentile into the canvas
struct Fit { float cx = 0, cy = 0, k = 1; V2 operator()(float x, float y) const { return v2((x - cx) * k, (y - cy) * k); } };
inline Fit fitPoints(std::vector<float>& xs, std::vector<float>& ys, float aspect, float margin = 0.9f) {
    Fit f; if (xs.size() < 10) return f;
    std::vector<float> a = xs, b = ys; size_t lo = a.size() / 100, hi = a.size() - 1 - lo;
    std::nth_element(a.begin(), a.begin() + lo, a.end()); float x0 = a[lo]; std::nth_element(a.begin(), a.begin() + hi, a.end()); float x1 = a[hi];
    std::nth_element(b.begin(), b.begin() + lo, b.end()); float y0 = b[lo]; std::nth_element(b.begin(), b.begin() + hi, b.end()); float y1 = b[hi];
    f.cx = (x0 + x1) * 0.5f; f.cy = (y0 + y1) * 0.5f;
    f.k = margin * std::min(2.f * aspect / std::max(1e-6f, x1 - x0), 2.f / std::max(1e-6f, y1 - y0));
    return f;
}
struct Rot3 { float m[9]; };
inline Rot3 randomRot(std::mt19937& rng) {
    std::uniform_real_distribution<float> U(0.f, TAU);
    float a = U(rng), b = U(rng), c = U(rng), ca = std::cos(a), sa = std::sin(a), cb = std::cos(b), sb = std::sin(b), cc = std::cos(c), sc = std::sin(c);
    Rot3 r = {{cb * cc, -cb * sc, sb, sa * sb * cc + ca * sc, -sa * sb * sc + ca * cc, -sa * cb, -ca * sb * cc + sa * sc, ca * sb * sc + sa * cc, ca * cb}};
    return r;
}
inline V2 project(const Rot3& R, float x, float y, float z, float persp) {
    float X = R.m[0] * x + R.m[1] * y + R.m[2] * z, Y = R.m[3] * x + R.m[4] * y + R.m[5] * z, Z = R.m[6] * x + R.m[7] * y + R.m[8] * z;
    float k = 1.f / (1.f + Z * persp); return v2(X * k, Y * k);
}

// E8: the 240 roots: (+-1, +-1, 0 x6) in every position (112) and (+-1/2 x8) with an even number of minus signs (128).
// Two roots are joined when their dot product is 1 (6720 edges). Projected to the plane by eight complex weights
// e^(i(2 pi m k / 16 + jitter)): a mandala of the exceptional Lie group
inline void plotE8(Canvas& C, std::mt19937& rng, const Criteria& cr) {
    std::uniform_real_distribution<float> U(0.f, 1.f);
    std::vector<std::array<float, 8>> r;
    for (int i = 0; i < 8; i++) for (int j = i + 1; j < 8; j++) for (int sgn = 0; sgn < 4; sgn++) {
        std::array<float, 8> v{}; v[i] = sgn & 1 ? -1.f : 1.f; v[j] = sgn & 2 ? -1.f : 1.f; r.push_back(v);
    }
    for (int m = 0; m < 256; m++) { if (__builtin_popcount(m) % 2) continue; std::array<float, 8> v; for (int k = 0; k < 8; k++) v[k] = (m >> k) & 1 ? -0.5f : 0.5f; r.push_back(v); }
    static const int MS[] = {1, 3, 5, 7};
    int mm = MS[(int) (U(rng) * 4) % 4]; float jit = 0.25f * (1.f - cr.symmetry) * U(rng), ph = U(rng) * TAU;
    float cx[8], cy[8];
    for (int k = 0; k < 8; k++) { float a = TAU * mm * k / 16.f + ph + jit * (U(rng) - 0.5f) * 2.f; cx[k] = std::cos(a); cy[k] = std::sin(a); }
    std::vector<V2> P; float rmax = 0;
    for (auto& v : r) { float x = 0, y = 0; for (int k = 0; k < 8; k++) { x += v[k] * cx[k]; y += v[k] * cy[k]; } P.push_back(v2(x, y)); rmax = std::max(rmax, std::sqrt(x * x + y * y)); }
    float k = 0.95f / std::max(1e-3f, rmax);
    float ew = 0.05f + 0.1f * cr.busy;
    for (size_t i = 0; i < r.size(); i++) for (size_t j = i + 1; j < r.size(); j++) {
        float dot = 0; for (int q = 0; q < 8; q++) dot += r[i][q] * r[j][q];
        if (std::fabs(dot - 1.f) < 1e-3f) C.line(P[i].x * k, P[i].y * k, P[j].x * k, P[j].y * k, ew, std::sqrt(P[i].x * P[i].x + P[i].y * P[i].y) * k);
    }
    for (auto& q : P) for (int a = 0; a < 12; a++) { float ang = TAU * a / 12; C.splat(q.x * k + 0.006f * std::cos(ang), q.y * k + 0.006f * std::sin(ang), 1.2f, std::sqrt(q.x * q.x + q.y * q.y) * k); }
}
// CALABI-YAU: a 2D slice of the quintic z0^5 + ... + z4^5 - 5 PHI z0..z4 = 0 (the Fermat case, as Hanson drew it):
// z1^n + z2^n = 1 is covered by n x n patches z1 = e^(2 pi i k1 / n) cosh(w)^(2/n), z2 = e^(2 pi i k2 / n) (-i sinh(w))^(2/n),
// w = xi + i theta. Each patch is a mesh, seen in 3D as (Re z1, Re z2, cos(a) Im z1 + sin(a) Im z2), turned, in perspective
inline void plotCalabi(Canvas& C, std::mt19937& rng, const Criteria& cr) {
    std::uniform_real_distribution<float> U(0.f, 1.f);
    static const int NS[] = {3, 4, 6};
    int n = U(rng) < 0.6f ? 5 : NS[(int) (U(rng) * 3) % 3];
    float al = PI * 0.25f + (U(rng) - 0.5f) * 0.6f;
    Rot3 R = randomRot(rng); float persp = 0.15f + 0.25f * cr.depth;
    int G = 8 + (int) (8 * cr.busy), S = 22;
    auto cpow = [](float re, float im, float e, float& orr, float& oi) { float r = std::pow(std::sqrt(re * re + im * im), e), a = std::atan2(im, re) * e; orr = r * std::cos(a); oi = r * std::sin(a); };
    auto pt = [&](int k1, int k2, float xi, float th) {
        float chr = std::cosh(xi) * std::cos(th), chi = std::sinh(xi) * std::sin(th), shr = std::sinh(xi) * std::cos(th), shi = std::cosh(xi) * std::sin(th);
        float ar, ai, br, bi; cpow(chr, chi, 2.f / n, ar, ai); cpow(shi, -shr, 2.f / n, br, bi);   // -i sinh(w) = shi - i shr
        float p1 = TAU * k1 / n, p2 = TAU * k2 / n;
        float z1r = ar * std::cos(p1) - ai * std::sin(p1), z1i = ar * std::sin(p1) + ai * std::cos(p1);
        float z2r = br * std::cos(p2) - bi * std::sin(p2), z2i = br * std::sin(p2) + bi * std::cos(p2);
        return project(R, z1r, z2r, std::cos(al) * z1i + std::sin(al) * z2i, persp);
    };
    for (int k1 = 0; k1 < n; k1++) for (int k2 = 0; k2 < n; k2++) {
        float c = (float) (k1 * n + k2) / (n * n);
        for (int g = 0; g <= G; g++) {
            float u = (float) g / G;
            V2 a = pt(k1, k2, -1.f + 2.f * u, 0.f), b = pt(k1, k2, -1.f, PI * 0.5f * u);
            for (int q = 1; q <= S; q++) {
                float v = (float) q / S;
                V2 a2 = pt(k1, k2, -1.f + 2.f * u, PI * 0.5f * v), b2 = pt(k1, k2, -1.f + 2.f * v, PI * 0.5f * u);
                C.line(a.x * 0.55f, a.y * 0.55f, a2.x * 0.55f, a2.y * 0.55f, 0.35f, c); C.line(b.x * 0.55f, b.y * 0.55f, b2.x * 0.55f, b2.y * 0.55f, 0.35f, c);
                a = a2; b = b2;
            }
        }
    }
}
// GOLDEN: phyllotaxis (point n at angle n x 137.508 deg, radius c sqrt(n)) with the Fibonacci spirals joining n to n+F
// and n+F' (the sunflower's parastichies); or woven golden log spirals r = a e^(+-b theta), b = 2 ln(PHI) / pi
inline void plotGolden(Canvas& C, std::mt19937& rng, const Criteria& cr) {
    std::uniform_real_distribution<float> U(0.f, 1.f);
    const float GA = PI * (3.f - std::sqrt(5.f));   // the golden angle
    if (U(rng) < 0.6f) {
        static const int F[] = {5, 8, 13, 21, 34, 55, 89};
        int fi = 1 + (int) (U(rng) * 4); int fa = F[fi], fb = F[fi + 1];
        int N = 400 + (int) (1600 * cr.busy * U(rng)) + 300; float c = 0.95f / std::sqrt((float) N);
        std::vector<V2> P; for (int k = 0; k < N; k++) { float r = c * std::sqrt((float) k), a = k * GA; P.push_back(v2(r * std::cos(a), r * std::sin(a))); }
        bool lines = U(rng) < 0.8f;
        for (int k = 0; k < N; k++) {
            float t = std::sqrt((float) k / N);
            if (lines) { if (k + fa < N) C.line(P[k].x, P[k].y, P[k + fa].x, P[k + fa].y, 0.4f, t); if (k + fb < N) C.line(P[k].x, P[k].y, P[k + fb].x, P[k + fb].y, 0.4f, t + 0.5f); }
            float dot = c * 0.25f; for (int a = 0; a < 16; a++) { float ang = TAU * a / 16; C.splat(P[k].x + dot * std::cos(ang), P[k].y + dot * std::sin(ang), 0.5f, t); }
        }
    }
    else {
        const float b = 2.f * std::log(PHI) / PI;
        static const int AS[] = {3, 5, 8, 13};
        int arms = AS[(int) (U(rng) * 4) % 4];
        for (int dir = -1; dir <= 1; dir += 2) for (int a = 0; a < arms; a++) {
            float ph = TAU * a / arms; V2 prev = v2(0, 0); bool first = true;
            for (float th = -14.f; th < 16.f; th += 0.02f) {
                float r = 0.012f * std::exp(b * th); if (r > 1.6f) break;
                V2 q = v2(r * std::cos(dir * th + ph), r * std::sin(dir * th + ph));
                if (!first) C.line(prev.x, prev.y, q.x, q.y, 0.6f, (dir > 0 ? 0.f : 0.5f) + 0.1f * a / arms);
                prev = q; first = false;
            }
        }
    }
}
// IFS: the chaos game with w_i(x) = r R(theta) x + (e, f): a golden pentaflake (s = 1/PHI^2), an n-fold rotational IFS
// mandala, or a fractal flame (random affine maps, a nonlinear twist, and an n-fold turn)
inline void plotIFS(Canvas& C, std::mt19937& rng, const Criteria& cr, int pts) {
    std::uniform_real_distribution<float> U(0.f, 1.f);
    struct M { float a, b, c, d, e, f; int var; };
    std::vector<M> ms; int sym = 1; int kind = (int) (U(rng) * 3);
    if (kind == 0) {   // golden pentaflake: 5 copies at a pentagon's corners and one in the middle, each 1 / PHI^2
        float s = 1.f / (PHI * PHI), tw = U(rng) < 0.5f ? 0.f : PI / 5.f;
        for (int k = 0; k < 6; k++) { float a = TAU * k / 5 - PI / 2, ca = std::cos(tw), sa = std::sin(tw), r = k < 5 ? 1.f - s : 0.f;
            ms.push_back({s * ca, -s * sa, s * sa, s * ca, r * std::cos(a), r * std::sin(a), 0}); }
    }
    else if (kind == 1) {   // an n-fold rotational IFS: n copies round a ring, each scaled and turned the same way
        int n = 3 + (int) (U(rng) * 6); float s = 0.3f + 0.25f * U(rng), th = (U(rng) - 0.5f) * PI, R0 = 0.5f + 0.4f * U(rng);
        for (int k = 0; k < n; k++) { float a = TAU * k / n, c = std::cos(th + a), si = std::sin(th + a);
            ms.push_back({s * c, -s * si, s * si, s * c, R0 * std::cos(a), R0 * std::sin(a), 0}); }
        if (U(rng) < 0.5f) ms.push_back({0.35f * std::cos(th), -0.35f * std::sin(th), 0.35f * std::sin(th), 0.35f * std::cos(th), 0, 0, 0});
    }
    else {   // a fractal flame
        int n = 2 + (int) (U(rng) * 3); sym = U(rng) < 0.7f ? 2 + (int) (U(rng) * 7) : 1;
        for (int k = 0; k < n; k++) { float sc = 0.4f + 0.45f * U(rng), th = U(rng) * TAU, sh = (U(rng) - 0.5f) * 0.6f;
            ms.push_back({sc * std::cos(th), -sc * std::sin(th) + sh, sc * std::sin(th), sc * std::cos(th), (U(rng) - 0.5f) * 1.6f, (U(rng) - 0.5f) * 1.6f, (int) (U(rng) * 6)}); }
    }
    auto step = [&](float& x, float& y, int& mi) {
        mi = (int) (U(rng) * ms.size()) % ms.size(); const M& m = ms[mi];
        float nx = m.a * x + m.b * y + m.e, ny = m.c * x + m.d * y + m.f;
        float r2 = nx * nx + ny * ny + 1e-6f, r = std::sqrt(r2), th = std::atan2(ny, nx);
        switch (m.var) {   // the flame's nonlinear twists
            case 1: nx = std::sin(nx); ny = std::sin(ny); break;                               // sinusoidal
            case 2: nx /= r2; ny /= r2; break;                                                 // spherical
            case 3: { float s2 = std::sin(r2), c2 = std::cos(r2); float tx = nx * s2 - ny * c2; ny = nx * c2 + ny * s2; nx = tx; break; }   // swirl
            case 4: { float tx = (nx - ny) * (nx + ny) / r; ny = 2 * nx * ny / r; nx = tx; break; }   // horseshoe
            case 5: nx = th / PI; ny = r - 1.f; break;                                          // polar
            default: break;
        }
        if (sym > 1) { float a = TAU * (int) (U(rng) * sym) / sym, c = std::cos(a), s = std::sin(a); float tx = nx * c - ny * s; ny = nx * s + ny * c; nx = tx; }
        x = nx; y = ny;
    };
    float x = 0.1f, y = 0.1f, col = 0.5f; int mi = 0;
    std::vector<float> xs, ys;
    for (int i = 0; i < 20000; i++) { step(x, y, mi); if (i > 50 && std::isfinite(x) && std::isfinite(y)) { xs.push_back(x); ys.push_back(y); } }
    Fit F = fitPoints(xs, ys, (float) C.w / C.h);
    for (int i = 0; i < pts; i++) {
        step(x, y, mi);
        if (!std::isfinite(x) || !std::isfinite(y)) { x = U(rng) - 0.5f; y = U(rng) - 0.5f; continue; }
        col = (col + (float) mi / ms.size()) * 0.5f;   // the colour remembers the last few maps (as fractal flames do)
        V2 q = F(x, y); C.splat(q.x, q.y, 1.f, col);
    }
}
// ATTRACTOR: Lorenz (dx = s(y - x), dy = x(r - z) - y, dz = xy - bz; s 10, r 28, b 8/3) turned in 3D, or the 2D Clifford
// (x' = sin(a y) + c cos(a x), y' = sin(b x) + d cos(b y)) and De Jong (x' = sin(a y) - cos(b x), y' = sin(c x) - cos(d y))
inline void plotAttractor(Canvas& C, std::mt19937& rng, const Criteria& cr, int pts) {
    std::uniform_real_distribution<float> U(0.f, 1.f);
    int kind = (int) (U(rng) * 3);
    std::vector<float> xs, ys; std::vector<V2> path;
    if (kind == 0) {
        Rot3 R = randomRot(rng); float x = 0.1f, y = 0, z = 0, dt = 0.004f; const float S = 10, Rr = 28, B = 8.f / 3.f;
        int N = std::min(pts / 3, 600000);
        for (int i = 0; i < N + 500; i++) {
            float dx = S * (y - x), dy = x * (Rr - z) - y, dz = x * y - B * z; x += dx * dt; y += dy * dt; z += dz * dt;
            if (i < 500) continue;
            V2 q = project(R, x / 25.f, y / 25.f, (z - 25.f) / 25.f, 0.2f * cr.depth); path.push_back(q); if (i % 8 == 0) { xs.push_back(q.x); ys.push_back(q.y); }
        }
        Fit F = fitPoints(xs, ys, (float) C.w / C.h, 0.85f);
        for (size_t i = 1; i < path.size(); i++) { V2 a = F(path[i - 1].x, path[i - 1].y), b = F(path[i].x, path[i].y); C.line(a.x, a.y, b.x, b.y, 0.25f, (float) i / path.size() * 3.f); }
        return;
    }
    float a = 0, b = 0, c = 0, d = 0;
    for (int tries = 0; tries < 30; tries++) {   // dice until the attractor spreads out (many settle on a point or a loop)
        a = (U(rng) - 0.5f) * 4.f; b = (U(rng) - 0.5f) * 4.f; c = (U(rng) - 0.5f) * 4.f; d = (U(rng) - 0.5f) * 4.f;
        float x = 0.1f, y = 0.1f; xs.clear(); ys.clear();
        for (int i = 0; i < 6000; i++) { float nx = kind == 1 ? std::sin(a * y) + c * std::cos(a * x) : std::sin(a * y) - std::cos(b * x);
            float ny = kind == 1 ? std::sin(b * x) + d * std::cos(b * y) : std::sin(c * x) - std::cos(d * y); x = nx; y = ny; if (i > 100) { xs.push_back(x); ys.push_back(y); } }
        std::set<long> cells; for (size_t i = 0; i < xs.size(); i++) cells.insert((long) std::floor(xs[i] * 20) * 1000 + (long) std::floor(ys[i] * 20));
        if (cells.size() > 600) break;
    }
    Fit F = fitPoints(xs, ys, (float) C.w / C.h);
    float x = 0.1f, y = 0.1f, px = 0, py = 0;
    for (int i = 0; i < pts; i++) {
        float nx = kind == 1 ? std::sin(a * y) + c * std::cos(a * x) : std::sin(a * y) - std::cos(b * x);
        float ny = kind == 1 ? std::sin(b * x) + d * std::cos(b * y) : std::sin(c * x) - std::cos(d * y);
        float sp = std::sqrt((nx - px) * (nx - px) + (ny - py) * (ny - py)); px = x; py = y; x = nx; y = ny;
        V2 q = F(x, y); C.splat(q.x, q.y, 1.f, sp * 0.35f);   // colour by how far it jumped
    }
}
// 5D: a point is x = (x, y, z, w, v). A 5D shape (the penteract: 32 corners, 80 edges; the 5-orthoplex: +-e1..+-e5;
// the 5-simplex; the demipenteract: the penteract's even corners) is turned by a 5D rotation matrix (Givens turns in
// all 10 planes), then crushed to 3D in one of two ways:
//   - the projection matrix P = [I3 | 0]: drop w and v (with a little perspective along them, so the inner shells nest)
//   - a TILTED 3D space: two constraint equations a.x = 0, b.x = 0 with small whole coefficients (5 - 3 = 2 constraints);
//     its 3D basis is what is left of e1..e5 once a and b are projected out (Gram-Schmidt), and a point's 3D
//     coordinates are its dot products with that basis
// then turned again in 3D and drawn in perspective. Ghost copies along one turning plane leave a trail, sometimes repeated round the middle like a kaleidoscope
inline void plotPenta(Canvas& C, std::mt19937& rng, const Criteria& cr) {
    std::uniform_real_distribution<float> U(0.f, 1.f);
    typedef std::array<float, 5> V5;
    std::vector<V5> P; std::vector<std::pair<int, int>> E;
    float kr = U(rng); int kind = kr < 0.35f ? 0 : kr < 0.6f ? 3 : kr < 0.85f ? 1 : 2;
    if (kind == 0 || kind == 3) {   // penteract / demipenteract
        for (int m = 0; m < 32; m++) { if (kind == 3 && __builtin_popcount(m) % 2) continue; V5 v; for (int k = 0; k < 5; k++) v[k] = (m >> k) & 1 ? 0.5f : -0.5f; P.push_back(v); }
        float want = kind == 0 ? 1.f : 2.f;   // squared edge length: one coordinate apart, or (demi) two
        for (size_t i = 0; i < P.size(); i++) for (size_t j = i + 1; j < P.size(); j++) {
            float d = 0; for (int k = 0; k < 5; k++) d += (P[i][k] - P[j][k]) * (P[i][k] - P[j][k]);
            if (std::fabs(d - want) < 1e-3f) E.push_back({(int) i, (int) j});
        }
    }
    else if (kind == 1) {   // 5-orthoplex: every corner joins every other but its opposite
        for (int k = 0; k < 10; k++) { V5 v{}; v[k / 2] = k % 2 ? -0.8f : 0.8f; P.push_back(v); }
        for (int i = 0; i < 10; i++) for (int j = i + 1; j < 10; j++) if (i / 2 != j / 2) E.push_back({i, j});
    }
    else {   // 5-simplex: six corners, all joined
        float t = (1.f - std::sqrt(6.f)) / 5.f, mid = (1.f + 5.f * t) / 6.f;   // e1..e5 and t(1,1,1,1,1), centred
        for (int k = 0; k < 6; k++) { V5 v; for (int q = 0; q < 5; q++) v[q] = (k < 5 ? (q == k ? 1.f : 0.f) : t) - mid; P.push_back(v); }
        for (int i = 0; i < 6; i++) for (int j = i + 1; j < 6; j++) E.push_back({i, j});
        for (auto& v : P) for (auto& x : v) x *= 0.9f;
    }
    // the 5D rotation: one Givens turn per plane (x,y), (x,z) .. (w,v)
    float M[5][5]; for (int i = 0; i < 5; i++) for (int j = 0; j < 5; j++) M[i][j] = i == j;
    auto givens = [&](int a, int b, float ang) {
        float c = std::cos(ang), s2 = std::sin(ang);
        for (int i = 0; i < 5; i++) { float x = M[i][a], y = M[i][b]; M[i][a] = c * x - s2 * y; M[i][b] = s2 * x + c * y; }
    };
    for (int a = 0; a < 5; a++) for (int b = a + 1; b < 5; b++) givens(a, b, (U(rng) - 0.5f) * PI * (0.4f + cr.complex));
    // the 3D space to crush onto
    float B[3][5]; float N[2][5]; bool tilted = U(rng) < 0.6f;
    if (!tilted) { for (int i = 0; i < 3; i++) for (int k = 0; k < 5; k++) B[i][k] = i == k; for (int i = 0; i < 2; i++) for (int k = 0; k < 5; k++) N[i][k] = i + 3 == k; }
    else {
        for (int i = 0; i < 2; i++) for (int k = 0; k < 5; k++) N[i][k] = (float) ((int) (U(rng) * 7) - 3);   // whole coefficients -3..3
        if (N[0][0] == 0 && N[0][1] == 0) N[0][0] = 1; if (N[1][2] == 0 && N[1][4] == 0) N[1][4] = -2;
        auto orth = [](float* v, const float* u) { float d = 0, n = 0; for (int k = 0; k < 5; k++) { d += v[k] * u[k]; n += u[k] * u[k]; } if (n > 1e-9f) for (int k = 0; k < 5; k++) v[k] -= d / n * u[k]; };
        auto norm = [](float* v) { float n = 0; for (int k = 0; k < 5; k++) n += v[k] * v[k]; n = std::sqrt(n); if (n > 1e-6f) for (int k = 0; k < 5; k++) v[k] /= n; return n; };
        orth(N[1], N[0]); norm(N[0]); norm(N[1]);
        int got = 0;
        for (int e = 0; e < 5 && got < 3; e++) {
            float v[5]; for (int k = 0; k < 5; k++) v[k] = k == e;
            orth(v, N[0]); orth(v, N[1]); for (int q = 0; q < got; q++) orth(v, B[q]);
            if (norm(v) > 0.1f) { for (int k = 0; k < 5; k++) B[got][k] = v[k]; got++; }
        }
    }
    Rot3 R3 = randomRot(rng); float persp = 0.15f + 0.3f * cr.depth, depth5 = 0.35f + 0.4f * U(rng);
    int ghosts = 1 + (int) (U(rng) * (4 + 20 * cr.busy)); int ga = (int) (U(rng) * 5), gb = (ga + 1 + (int) (U(rng) * 4)) % 5;
    float gstep = (0.03f + 0.08f * U(rng)) * (U(rng) < 0.5f ? 1.f : -1.f);
    static const int KS[] = {1, 1, 1, 3, 5, 6, 8};
    int kal = KS[(int) (U(rng) * 7) % 7];   // a kaleidoscope: the whole shadow repeated round the middle
    std::vector<std::vector<V2>> SS; std::vector<std::vector<float>> DD;
    for (int gh = 0; gh < ghosts; gh++) {
        if (gh) givens(ga, gb, gstep);
        std::vector<V2> S; std::vector<float> D;
        for (auto& v : P) {
            float x[5]; for (int i = 0; i < 5; i++) { x[i] = 0; for (int k = 0; k < 5; k++) x[i] += M[i][k] * v[k]; }
            float p3[3]; for (int i = 0; i < 3; i++) { p3[i] = 0; for (int k = 0; k < 5; k++) p3[i] += B[i][k] * x[k]; }
            float off = 0; for (int i = 0; i < 2; i++) { float d = 0; for (int k = 0; k < 5; k++) d += N[i][k] * x[k]; off += d; }
            float k5 = 1.f / std::max(0.3f, 1.f + depth5 * off * 0.5f);   // the crushed directions, as perspective: inner shells nest
            S.push_back(project(R3, p3[0] * k5, p3[1] * k5, p3[2] * k5, persp)); D.push_back(off);
        }
        SS.push_back(S); DD.push_back(D);
    }
    // centre on the first shadow and fill the frame
    V2 cen = v2(0, 0); for (auto& q : SS[0]) { cen.x += q.x; cen.y += q.y; } cen.x /= SS[0].size(); cen.y /= SS[0].size();
    float rmax = 1e-3f; for (auto& S : SS) for (auto& q : S) rmax = std::max(rmax, std::sqrt((q.x - cen.x) * (q.x - cen.x) + (q.y - cen.y) * (q.y - cen.y)));
    float sc = (kal > 1 ? 0.55f : 0.92f) / rmax, push = kal > 1 ? 0.4f : 0.f;
    for (int kk = 0; kk < kal; kk++) {
        float a = TAU * kk / kal, ca = std::cos(a), sa = std::sin(a);
        auto T = [&](V2 q) { float x = (q.x - cen.x) * sc + push, y = (q.y - cen.y) * sc; return v2(x * ca - y * sa, x * sa + y * ca); };
        for (int gh = 0; gh < ghosts; gh++) {
            float fade = 1.f - 0.8f * gh / std::max(1, ghosts);
            const std::vector<V2>& S = SS[gh]; const std::vector<float>& D = DD[gh];
            for (auto& e : E) { V2 p0 = T(S[e.first]), p1 = T(S[e.second]); C.line(p0.x, p0.y, p1.x, p1.y, 0.9f * fade, 0.5f + 0.25f * (D[e.first] + D[e.second]) + 0.6f * gh / ghosts); }
            if (gh == 0) for (size_t i = 0; i < S.size(); i++) { V2 q = T(S[i]); for (int a2 = 0; a2 < 12; a2++) { float an = TAU * a2 / 12; C.splat(q.x + 0.008f * std::cos(an), q.y + 0.008f * std::sin(an), 1.5f, 0.5f + 0.5f * D[i]); } }
        }
    }
}
// a plotted lead, whole, in colour: the density tone-mapped (log, as fractal flames), coloured by its mean colour position,
// with a soft glow
inline Img plotLead(const Genome& g, const Layer& L, int w, int h) {
    Canvas C(w, h);
    std::mt19937 rng(L.seed);
    Criteria cr; cr.busy = L.cycles > 1.5f ? 0.8f : 0.5f; cr.depth = 0.5f; cr.symmetry = 0.6f; cr.complex = 0.6f;
    int pts = (int) std::min(L.overlay ? 4e6f : 9e6f, (float) w * h * (L.overlay ? 3.f : 6.f));
    switch (L.family) {
        case F_E8: plotE8(C, rng, cr); break;
        case F_CALABI: plotCalabi(C, rng, cr); break;
        case F_GOLDEN: plotGolden(C, rng, cr); break;
        case F_IFS: plotIFS(C, rng, cr, pts); break;
        case F_PENTA: plotPenta(C, rng, cr); break;
        default: plotAttractor(C, rng, cr, pts); break;
    }
    // tone-map: log density, scaled by a high percentile so the result never just blows out
    std::vector<float> nz; nz.reserve(C.d.size() / 8);
    for (size_t i = 0; i < C.d.size(); i += 7) if (C.d[i] > 0) nz.push_back(C.d[i]);
    float ref = 1.f;
    if (!nz.empty()) { size_t k = nz.size() * 99 / 100; std::nth_element(nz.begin(), nz.begin() + k, nz.end()); ref = std::max(1e-3f, nz[k]); }
    Img im(w, h);
    float lr = std::log(1.f + ref);
    for (size_t i = 0; i < C.d.size(); i++) {
        float dd = C.d[i]; RGB c = g.base;
        if (dd > 0) {
            float lit = std::pow(clamp01(std::log(1.f + dd) / lr), 0.8f);
            RGB lc = g.ramp.at(C.t[i] / dd * L.cycles + L.phase);
            c = rgb(g.base.r + lc.r * lit, g.base.g + lc.g * lit, g.base.b + lc.b * lit);
        }
        im.p[i * 3] = c.r; im.p[i * 3 + 1] = c.g; im.p[i * 3 + 2] = c.b;
    }
    glowAdd(im, 3.f * w / 1920.f + 0.6f, 0.55f);
    return im;
}

// ---- drawing a genome ----
inline Hit evalLayer(const Layer& L, V2 p, int preFlips = -1) {   // preFlips >= 0: p is already folded (MASTER SYMMETRY)
    int flips = preFlips >= 0 ? preFlips : 0;
    if (L.hybrid == 1) {}   // (a warp layer is evaluated by render(), never drawn itself)
    V2 q = preFlips >= 0 ? p : applySym(L, p, flips), q0 = q;
    // view: the folded plane into the field's coordinates
    q = rotp(q, L.sym == S_NONE ? L.rot : 0.f);
    V2 f = v2(L.cx + q.x * L.zoom, L.cy + q.y * L.zoom);
    Hit h;
    switch (L.family) {
        case F_MANDEL: case F_JULIA: h = escape(L, f); break;
        case F_NEWTON: h = newton(L, f); break;
        case F_QUASI: h = quasi(L, f); break;
        case F_SUPER: h = superHit(L, f); break;
        default: h = lines(L, f); break;
    }
    if (L.sym == S_HYPER) {   // the tiling itself: its edges glow, alternate tiles a step round the colours
        float sp = std::sin(PI / L.hp), cp = std::cos(PI / L.hp), cq = std::cos(PI / L.hq), den = std::sqrt(std::max(1e-6f, cq * cq - sp * sp));
        float r = sp / den, d = cq / den;
        float e1 = std::fabs(q0.y), e2 = std::fabs(q0.x * sp - q0.y * cp), e3 = std::fabs(std::sqrt((q0.x - d) * (q0.x - d) + q0.y * q0.y) - r);
        float de = std::min(e1, std::min(e2, e3));
        float rim = 1.f - clamp01(p.x * p.x + p.y * p.y);   // tiles shrink toward the rim: thinner lines there
        float w = 0.004f + 0.01f * clamp01(rim + 0.2f);
        h.lit = std::max(h.lit * 0.75f, std::exp(-de / w) * 1.1f) + std::exp(-de / (w * 6.f)) * 0.25f;
        if (flips & 1) h.t += 0.33f;
        h.lit *= 0.3f + 0.7f * std::sqrt(clamp01(rim * 1.4f));   // fade toward the rim, where the tiles get too small to see
    }
    return h;
}
// a worker thread of ours steps back for Rack's audio and UI threads (Windows; elsewhere the OS shares fairly)
#ifdef _WIN32
extern "C" __declspec(dllimport) int __stdcall SetThreadPriority(void* hThread, int nPriority);
extern "C" __declspec(dllimport) void* __stdcall GetCurrentThread();
inline void lowPriority() { SetThreadPriority(GetCurrentThread(), -2); }   // THREAD_PRIORITY_LOWEST
#else
inline void lowPriority() {}
#endif
inline Img render(const Genome& g, int w, int h, int aa = 1) {
    Img im(w, h);
    Img tun;
    if (plotted(g.layers[0].family) && g.layers[0].family != F_TUNNEL) tun = plotLead(g, g.layers[0], w, h);
    else if (g.layers[0].family == F_TUNNEL) {   // the tunnel, drawn whole in five of the ramp's colours
        Palette P; P.c[0] = g.base;
        for (int i = 1; i < 5; i++) P.c[i] = g.ramp.c.empty() ? rgb(200, 200, 200) : g.ramp.c[(i - 1) % g.ramp.c.size()];
        std::sort(P.c + 1, P.c + 5, [](RGB a, RGB b) { return luma(a) < luma(b); });
        tun = dream::tunnel(w, h, P, g.layers[0].seed, 0.5f);
    }
    std::vector<Img> ovl(g.layers.size());   // constellations: drawn whole, then screened over the picture
    for (size_t i = 1; i < g.layers.size(); i++) if (g.layers[i].overlay) ovl[i] = plotLead(g, g.layers[i], w, h);
    float s = 2.f / h;   // the short side runs -1..1
    // rows shared out across the CPU's cores (Nov 9 2026: 4-6 layers at 1920 x 1200 x 4 samples is a lot of maths)
    // SPEED (Nov 9 2026): with anti-aliasing asked for (aa > 1), every pixel is drawn once first, then only the pixels on
    // a hard edge are drawn again aa x aa times (about a tenth of them): the same look for a quarter of the work
    int aaN = aa > 1 ? 1 : aa; const std::vector<uint8_t>* mask = NULL;
    auto rows = [&](int y0, int y1) {
    for (int y = y0; y < y1; y++) for (int x = 0; x < w; x++) {
        if (mask && !(*mask)[(size_t) y * w + x]) continue;
        float acc[3] = {0, 0, 0};
        for (int sy = 0; sy < aaN; sy++) for (int sx = 0; sx < aaN; sx++) {
            V2 p = v2((x + (sx + 0.5f) / aaN - w * 0.5f) * s, (y + (sy + 0.5f) / aaN - h * 0.5f) * s);
            RGB c = g.base;
            // WARP layers bend the plane first: each adds a push along its own colour angle
            V2 pw = p; int mf = -1;
            if (g.master) { int fl = 0; p = applySym(g.layers[0], p, fl); pw = p; mf = fl; }   // MASTER SYMMETRY: folded once
            for (size_t i = 1; i < g.layers.size(); i++) if (g.layers[i].hybrid == 1) {
                Hit wh = evalLayer(g.layers[i], p, mf);
                pw.x += g.layers[i].warpAmt * std::cos(wh.t * TAU) * (0.4f + 0.6f * clamp01(wh.lit));
                pw.y += g.layers[i].warpAmt * std::sin(wh.t * TAU) * (0.4f + 0.6f * clamp01(wh.lit));
            }
            for (size_t i = 0; i < g.layers.size(); i++) {
                const Layer& L = g.layers[i];
                if (i > 0 && L.hybrid == 1) continue;   // a warp: already used
                if (L.overlay) {   // a constellation: its light (less the base it was drawn on), screened on
                    const float* q = &ovl[i].p[((size_t) y * w + x) * 3]; float a = L.amount;
                    RGB add = rgb(std::max(0.f, q[0] - g.base.r) * a, std::max(0.f, q[1] - g.base.g) * a, std::max(0.f, q[2] - g.base.b) * a);
                    c = rgb(255 - (255 - c.r) * (255 - add.r) / 255.f, 255 - (255 - c.g) * (255 - add.g) / 255.f, 255 - (255 - c.b) * (255 - add.b) / 255.f);
                    continue;
                }
                if (i == 0 && plotted(L.family)) { const float* q = &tun.p[((size_t) y * w + x) * 3]; c = rgb(q[0], q[1], q[2]); continue; }
                Hit hh = evalLayer(L, i == 0 ? pw : p, mf);
                RGB lc = g.ramp.at(hh.t); float k = clamp01(hh.lit);
                RGB add = rgb(lc.r * k, lc.g * k, lc.b * k);
                if (i == 0) c = rgb(g.base.r + add.r, g.base.g + add.g, g.base.b + add.b);
                else if (L.hybrid == 2) {   // MASK: the picture so far shows only where this one is lit; elsewhere this one, dim
                    float m = 0.3f + 0.7f * std::pow(k, 0.6f);   // never fully dark: the first shows faintly everywhere
                    c = rgb(c.r * m + add.r * 0.3f, c.g * m + add.g * 0.3f, c.b * m + add.b * 0.3f);
                }
                else {
                    float a = L.amount;
                    if (L.blend == 0) c = rgb(255 - (255 - c.r) * (255 - add.r * a) / 255.f, 255 - (255 - c.g) * (255 - add.g * a) / 255.f, 255 - (255 - c.b) * (255 - add.b * a) / 255.f);
                    else if (L.blend == 1) c = rgb(c.r + add.r * a, c.g + add.g * a, c.b + add.b * a);
                    else c = rgb(std::fabs(c.r - add.r * a), std::fabs(c.g - add.g * a), std::fabs(c.b - add.b * a));
                }
            }
            acc[0] += c.r; acc[1] += c.g; acc[2] += c.b;
        }
        float* o = im.at(x, y); float n = (float) (aaN * aaN);
        o[0] = acc[0] / n; o[1] = acc[1] / n; o[2] = acc[2] / n;
    }
    };
    // shared out over HALF the CPU's cores, at low priority, so Rack's audio threads always come first
    auto run = [&]() {
        int nt = (long) w * h < 150000 ? 1 : std::max(1, std::min(16, (int) std::thread::hardware_concurrency() / 2));
        if (nt == 1) { rows(0, h); return; }
        std::vector<std::thread> th;
        std::atomic<int> next(0); const int band = 16;
        for (int t = 0; t < nt; t++) th.emplace_back([&]() { lowPriority(); for (int y0; (y0 = next.fetch_add(band)) < h;) rows(y0, std::min(h, y0 + band)); });
        for (auto& t : th) t.join();
    };
    run();
    if (aa > 1) {   // the edges: where a pixel differs from a neighbour by more than a little, it and the neighbour
        std::vector<uint8_t> edge((size_t) w * h, 0);
        auto L = [&](int x, int y) { const float* q = im.at(x, y); return 0.3f * q[0] + 0.59f * q[1] + 0.11f * q[2]; };
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
            float l = L(x, y);
            if (x + 1 < w && std::fabs(l - L(x + 1, y)) > 12.f) edge[(size_t) y * w + x] = edge[(size_t) y * w + x + 1] = 1;
            if (y + 1 < h && std::fabs(l - L(x, y + 1)) > 12.f) edge[(size_t) y * w + x] = edge[(size_t) (y + 1) * w + x] = 1;
        }
        aaN = aa; mask = &edge;
        run();
    }
    return im;
}

// NOT BORING (Nov 9 2026): every genome is tried first at 96 x 60. One that lights too little of the frame, or is too
// flat (little contrast), is thrown away and rolled again from a seed made from the first (so the same seed always gives
// the same picture, and its name and its render agree); after 6 tries the liveliest one so far is kept
inline float liveliness(const Genome& g) {
    Img im = render(g, 96, 60, 1);
    float bl = luma(g.base); int lit = 0; double sum = 0, sum2 = 0; size_t n = (size_t) 96 * 60;
    for (size_t i = 0; i < n; i++) {
        float l = 0.299f * im.p[i * 3] + 0.587f * im.p[i * 3 + 1] + 0.114f * im.p[i * 3 + 2];
        if (l > bl + 28.f) lit++; sum += l; sum2 += l * l;
    }
    float cover = (float) lit / n, mean = (float) (sum / n), sd = std::sqrt(std::max(0.0, sum2 / n - (double) mean * mean));
    float want = g.tier == 0 ? 0.12f : g.tier == 1 ? 0.2f : 0.3f;   // a lone sacred geometry may be mostly dark: that is its look
    return std::min(1.f, cover / want) * std::min(1.f, sd / 22.f);   // 1: lights enough of the frame with real contrast
}
// QUALITY (Nov 18 2026, Copilot's test: liveliness alone passed nearly every roll, so the "best of 6" kept the first, and
// about 4 in 10 came out muddy: the whole frame lit with flat, mid contrast, or a fine hash of noise). On top of
// liveliness it asks for: room to breathe (not the whole frame lit), real contrast, detail that isn't noise (edge energy
// against contrast), and something in the middle of the frame (a mandala's centre, not only its rim).
inline float quality(const Genome& g, float symmetry = 0.f) {
    const int W = 96, H = 60;
    Img im = render(g, W, H, 1);
    std::vector<float> L((size_t) W * H);
    for (size_t i = 0; i < L.size(); i++) L[i] = 0.299f * im.p[i * 3] + 0.587f * im.p[i * 3 + 1] + 0.114f * im.p[i * 3 + 2];
    float bl = luma(g.base); int lit = 0; double sum = 0, sum2 = 0, grad = 0, cSum = 0; int cN = 0;
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        float l = L[(size_t) y * W + x];
        if (l > bl + 28.f) lit++; sum += l; sum2 += l * l;
        if (x + 1 < W) grad += std::fabs(L[(size_t) y * W + x + 1] - l);
        if (y + 1 < H) grad += std::fabs(L[(size_t) (y + 1) * W + x] - l);
        if (std::abs(x - W / 2) < W / 5 && std::abs(y - H / 2) < H / 5) { cSum += l; cN++; }
    }
    float n = (float) L.size(), cover = lit / n, mean = (float) (sum / n);
    float sd = std::sqrt(std::max(0.0, sum2 / n - (double) mean * mean));
    float gr = (float) (grad / (2.0 * n));   // mean edge step (luma) between neighbours
    float want = g.tier == 0 ? 0.12f : g.tier == 1 ? 0.2f : 0.3f;
    float live = std::min(1.f, cover / want) * std::min(1.f, sd / 22.f);
    float room = cover <= 0.85f ? 1.f : std::max(0.35f, 1.f - (cover - 0.85f) * 4.f);
    float contrast = std::min(1.f, sd / 45.f);
    float clean = gr <= 26.f ? 1.f : std::max(0.4f, 1.f - (gr - 26.f) / 40.f);
    float centre = std::min(1.f, 0.4f + 0.6f * (float) (cSum / std::max(1, cN)) / std::max(1.f, mean));
    // SYMMETRY asked for: a folded lead counts for more (else the picker would wander off to the unfolded rolls)
    float sym = g.layers[0].sym != S_NONE || plotted(g.layers[0].family) ? 1.f : 1.f - 0.5f * symmetry;
    return live * room * contrast * clean * centre * sym;
}
inline Genome roll(uint32_t seed, const Criteria& cr, const std::vector<RGB>& pool) {
    Genome best; float bestScore = -1.f; int folded = -1, tried = 0;
    // (Nov 18 2026: judged by quality(); a retry only counts if it is folded like the first roll, so the picker never
    // trades a mandala for an unfolded picture or back: SYMMETRY keeps deciding how often the picture is symmetric.
    // Same seed, same picture as ever.)
    for (int t = 0; t < 16 && tried < 8; t++) {
        Genome g = rollRaw(t == 0 ? seed : seed * 2654435761u + 0x9e3779b9u * t, cr, pool);
        int f = g.layers[0].sym != S_NONE;
        if (folded < 0) folded = f; else if (f != folded) continue;
        tried++;
        float sc = quality(g, cr.symmetry);
        if (sc > bestScore) { best = g; bestScore = sc; }
        if (sc >= 0.8f) break;
    }
    return best;
}

}  // namespace gen
}  // namespace dream
