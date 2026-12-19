#pragma once

#include <cstdlib>
#include <cmath>
#include <vector>
#include <algorithm>

namespace symph {

enum Style { ADAGIO, SPICCATO, STABS, STYLE_NUM };
static const int LO[4] = {24, 36, 43, 62};
static const int HI[4] = {43, 60, 67, 88};

struct Engine {
    int note[4] = {38, 50, 57, 69};
    int prevBass = 38;
    int chords = 0;
    bool started = false;
    float spread = 0.4f;
    float motion = 0.3f;

    static int pc(int m) { return ((m % 12) + 12) % 12; }
    static bool inChord(int m, const std::vector<int>& pcs) {
        for (int p : pcs) if (pc(m) == p) return true;
        return false;
    }

    static bool parallel(int a0, int a1, int b0, int b1) {
        if (a0 == a1 || b0 == b1) return false;
        if ((a1 - a0 > 0) != (b1 - b0 > 0)) return false;
        int i0 = std::abs(a0 - b0) % 12, i1 = std::abs(a1 - b1) % 12;
        return i0 == i1 && (i1 == 0 || i1 == 7);
    }

    static int nearestPc(int p, int m, int lo, int hi) {
        int best = -1, bd = 999;
        for (int x = lo; x <= hi; x++) if (pc(x) == p && std::abs(x - m) < bd) { bd = std::abs(x - m); best = x; }
        return best < 0 ? m : best;
    }

    void chord(const std::vector<int>& pcs, float chaos, float rnd01) {
        if (pcs.empty()) return;
        int old[4] = {note[0], note[1], note[2], note[3]};

        int bassPc = pcs[0];
        if (pcs.size() >= 3 && chaos > 0.6f && chords % 4 == 2 && rnd01 < chaos) bassPc = pcs[2];
        int b = nearestPc(bassPc, started ? old[0] : 38, LO[0], HI[0]);
        int bassDelta = b - old[0];

        bool peak = chords % 4 == 3;
        int bestV = old[3]; float bv = 1e9f;
        for (int x = LO[3]; x <= HI[3]; x++) {
            if (!inChord(x, pcs)) continue;
            int d = x - old[3];
            float c = (float) std::abs(d);
            if (std::abs(d) > (peak ? 9 : 4)) c += 6.f;
            if (started && bassDelta != 0 && d != 0 && (d > 0) == (bassDelta > 0)) c += 3.f;
            if (started && d == 0 && bassDelta != 0) c += 1.f;
            if (started && parallel(old[0], b, old[3], x)) c += 10.f;
            if (peak && d > 2) c -= 2.f;
            c += 0.05f * std::abs(x - (int) std::round(72.f + 9.f * spread));
            if (c < bv) { bv = c; bestV = x; }
        }
        int v = bestV;

        int third = pcs.size() > 1 ? pcs[1] : pcs[0];
        int bc = old[1], bvio = old[2]; float best = 1e9f;
        for (int c1 = LO[1]; c1 <= HI[1]; c1++) {
            if (!inChord(c1, pcs) || c1 < b) continue;
            for (int c2 = std::max(LO[2], c1); c2 <= HI[2]; c2++) {
                if (!inChord(c2, pcs) || c2 > v || c2 == c1) continue;
                float c = (1.3f - motion) * (float) (std::abs(c1 - old[1]) + std::abs(c2 - old[2]));
                if (c2 - c1 > 12) c += 4.f;
                if (v - c2 > 12) c += 4.f;
                bool has3 = pc(c1) == third || pc(c2) == third || pc(v) == third;
                if (!has3) c += 5.f;
                if (started) {
                    int nw[4] = {b, c1, c2, v};
                    for (int i = 0; i < 4; i++) for (int j = i + 1; j < 4; j++)
                        if ((i == 1 || i == 2 || j == 1 || j == 2) && parallel(old[i], nw[i], old[j], nw[j])) c += 10.f;
                }
                if (c < best) { best = c; bc = c1; bvio = c2; }
            }
        }
        prevBass = old[0];
        note[0] = b; note[1] = bc; note[2] = bvio; note[3] = v;
        chords++;
        started = true;
    }

    static void gates(Style st, int s, bool chordStep, bool gate[4], float frac[4]) {
        for (int i = 0; i < 4; i++) { gate[i] = false; frac[i] = 0.f; }
        if (st == ADAGIO) { for (int i = 0; i < 4; i++) { gate[i] = true; frac[i] = 1.f; } return; }
        if (st == SPICCATO) {
            gate[0] = true; frac[0] = 1.f;
            gate[1] = s % 2 == 0; frac[1] = 0.25f;
            gate[2] = s % 2 == 1 || s % 4 == 0; frac[2] = 0.25f;
            gate[3] = true; frac[3] = 1.f;
            return;
        }
        bool hit = chordStep || s % 8 == 0 || s % 8 == 6;
        for (int i = 0; i < 4; i++) { gate[i] = hit; frac[i] = 0.4f; }
    }
};

}
