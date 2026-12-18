#pragma once
// SYMPHONICS engine (Nov 12 2026, step 1 of docs/symphonics.md): 4-part orchestral voice leading, no Rack code, so it
// builds in the offline test (tools/symphonics_test) and later in the module. C++11.
//
// Voices (MIDI ranges from Nick's reference): 0 contrabass 24-43, 1 cello 36-60, 2 viola 43-67, 3 violin 62-88.
// On each chord change:
//   - the contrabass takes the chord's root (its 5th now and then on CHAOS) nearest its last note
//   - cello + viola: every pair of chord tones in their ranges is scored: how far they move (common tones held),
//     no crossing (bass <= cello <= viola <= violin), no parallel fifths / octaves against any other voice, the chord's
//     3rd covered, no gap over an octave between the upper voices
//   - the violin: the melody. Chord tones in its range, scored for a small step, CONTRARY to the bass's motion, no
//     parallels; at a phrase peak (every 4th chord) a leap up to a 6th is allowed
// Between chord changes the voices hold; the STYLE decides the gates (ADAGIO legato, SPICCATO 8th pulses on cello +
// viola over a held bass and a slow violin, STABS marcato hits on the beats) and the expression swells.
#include <cstdlib>
#include <cmath>
#include <vector>
#include <algorithm>

namespace symph {

enum Style { ADAGIO, SPICCATO, STABS, STYLE_NUM };
static const int LO[4] = {24, 36, 43, 62};
static const int HI[4] = {43, 60, 67, 88};

struct Engine {
    int note[4] = {38, 50, 57, 69};   // D2 D3 A3 A4: a D minor start
    int prevBass = 38;
    int chords = 0;                   // chord changes so far (phrase position)
    bool started = false;
    float spread = 0.4f;              // SPREAD: the violin's home register (C5 .. A5)
    float motion = 0.3f;              // MOTION: how freely the inner voices move (0 = they hold common tones hard)

    static int pc(int m) { return ((m % 12) + 12) % 12; }
    static bool inChord(int m, const std::vector<int>& pcs) {
        for (int p : pcs) if (pc(m) == p) return true;
        return false;
    }
    // a parallel fifth or octave between voice notes a0->a1 and b0->b1 (both moving, same direction, same perfect interval)
    static bool parallel(int a0, int a1, int b0, int b1) {
        if (a0 == a1 || b0 == b1) return false;
        if ((a1 - a0 > 0) != (b1 - b0 > 0)) return false;
        int i0 = std::abs(a0 - b0) % 12, i1 = std::abs(a1 - b1) % 12;
        return i0 == i1 && (i1 == 0 || i1 == 7);
    }
    // the nearest note of pitch class p to m, inside [lo, hi]
    static int nearestPc(int p, int m, int lo, int hi) {
        int best = -1, bd = 999;
        for (int x = lo; x <= hi; x++) if (pc(x) == p && std::abs(x - m) < bd) { bd = std::abs(x - m); best = x; }
        return best < 0 ? m : best;
    }

    // pcs: the chord's pitch classes (root first, then 3rd, 5th, extensions). rnd01: 0..1 random. chaos 0..1.
    void chord(const std::vector<int>& pcs, float chaos, float rnd01) {
        if (pcs.empty()) return;
        int old[4] = {note[0], note[1], note[2], note[3]};
        // 1. contrabass: the root (the 5th on chaos, in the middle of a phrase)
        int bassPc = pcs[0];
        if (pcs.size() >= 3 && chaos > 0.6f && chords % 4 == 2 && rnd01 < chaos) bassPc = pcs[2];
        int b = nearestPc(bassPc, started ? old[0] : 38, LO[0], HI[0]);
        int bassDelta = b - old[0];
        // 2. violin first (the melody leads), then the inner voices fit between
        bool peak = chords % 4 == 3;
        int bestV = old[3]; float bv = 1e9f;
        for (int x = LO[3]; x <= HI[3]; x++) {
            if (!inChord(x, pcs)) continue;
            int d = x - old[3];
            float c = (float) std::abs(d);
            if (std::abs(d) > (peak ? 9 : 4)) c += 6.f;                           // a leap only at a phrase peak
            if (started && bassDelta != 0 && d != 0 && (d > 0) == (bassDelta > 0)) c += 3.f;   // contrary to the bass
            if (started && d == 0 && bassDelta != 0) c += 1.f;                    // oblique is fine, contrary is better
            if (started && parallel(old[0], b, old[3], x)) c += 10.f;
            if (peak && d > 2) c -= 2.f;                                          // reach up at the peak
            c += 0.05f * std::abs(x - (int) std::round(72.f + 9.f * spread));     // stay around the SPREAD register
            if (c < bv) { bv = c; bestV = x; }
        }
        int v = bestV;
        // 3. cello + viola: the best pair
        int third = pcs.size() > 1 ? pcs[1] : pcs[0];
        int bc = old[1], bvio = old[2]; float best = 1e9f;
        for (int c1 = LO[1]; c1 <= HI[1]; c1++) {
            if (!inChord(c1, pcs) || c1 < b) continue;
            for (int c2 = std::max(LO[2], c1); c2 <= HI[2]; c2++) {
                if (!inChord(c2, pcs) || c2 > v || c2 == c1) continue;
                float c = (1.3f - motion) * (float) (std::abs(c1 - old[1]) + std::abs(c2 - old[2]));   // smooth: common tones stay
                if (c2 - c1 > 12) c += 4.f;
                if (v - c2 > 12) c += 4.f;
                bool has3 = pc(c1) == third || pc(c2) == third || pc(v) == third;
                if (!has3) c += 5.f;                                              // the chord needs its 3rd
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

    // gates for 16th step s (0-15 in the bar) in a style: whether each voice sounds, and its gate fraction
    static void gates(Style st, int s, bool chordStep, bool gate[4], float frac[4]) {
        for (int i = 0; i < 4; i++) { gate[i] = false; frac[i] = 0.f; }
        if (st == ADAGIO) { for (int i = 0; i < 4; i++) { gate[i] = true; frac[i] = 1.f; } return; }   // legato, held
        if (st == SPICCATO) {
            gate[0] = true; frac[0] = 1.f;                         // the contrabass holds a pedal
            gate[1] = s % 2 == 0; frac[1] = 0.25f;                 // cello: 8th pulses
            gate[2] = s % 2 == 1 || s % 4 == 0; frac[2] = 0.25f;   // viola: the off 16ths and the beats
            gate[3] = true; frac[3] = 1.f;                         // violin: the slow line
            return;
        }
        bool hit = chordStep || s % 8 == 0 || s % 8 == 6;          // STABS: marcato on the structure
        for (int i = 0; i < 4; i++) { gate[i] = hit; frac[i] = 0.4f; }
    }
};

}  // namespace symph
