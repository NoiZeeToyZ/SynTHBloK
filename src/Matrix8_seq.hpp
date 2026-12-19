#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

namespace m8seq {

static const int kScaleCount = 12;
static const int kChromatic = kScaleCount;
static const char* const kKeyName[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static const char* const kScaleName[kScaleCount + 1] = {"MINOR", "MAJOR", "DORIAN", "PHRYGIAN", "MIXOLYD", "HARM MIN",
    "MIN PENT", "MAJ PENT", "PHRYG DOM", "HIRAJOSHI", "PELOG", "BHAIRAV", "CHROMATIC"};
static const int kScaleLen[kScaleCount] = {7, 7, 7, 7, 7, 7, 5, 5, 7, 5, 5, 7};
static const int kScale[kScaleCount][7] = {
    {0, 2, 3, 5, 7, 8, 10}, {0, 2, 4, 5, 7, 9, 11}, {0, 2, 3, 5, 7, 9, 10}, {0, 1, 3, 5, 7, 8, 10},
    {0, 2, 4, 5, 7, 9, 10}, {0, 2, 3, 5, 7, 8, 11}, {0, 3, 5, 7, 10}, {0, 2, 4, 7, 9},
    {0, 1, 4, 5, 7, 8, 10}, {0, 2, 3, 7, 8}, {0, 1, 3, 7, 8}, {0, 1, 4, 5, 7, 8, 11}};

inline int snap(int n, int scale) {
    if (scale < 0 || scale >= kScaleCount) return n;
    int oct = n / 12, pc = n % 12, best = 0, bestD = 99;
    for (int i = 0; i <= kScaleLen[scale]; i++) {
        int t = i < kScaleLen[scale] ? kScale[scale][i] : 12;
        int d = std::abs(t - pc);
        if (d < bestD) { bestD = d; best = t; }
    }
    return oct * 12 + best;
}

inline int voiceNote(float v, int key, int scale) {
    return snap((int) std::round(v * 36.f), scale) + key;
}

struct IntClock {
    double timer = 0.0;
    bool process(float dt, float bpm) {
        double step = 15.0 / std::max(1.f, bpm);
        timer += dt;
        if (timer >= step) { timer = std::min(timer - step, step); return true; }
        return false;
    }
};

template <class Rnd>
void randomize(Rnd rnd, int scale, bool pat[8][8][8], float val[8][8]) {
    auto pick = [&](int n) { return std::min((int) (rnd() * n), n - 1); };
    auto spread = [&](int k, int rot) {
        int m = 0;
        for (int i = 0; i < 8; i++) if ((i * k) % 8 < k) m |= 1 << ((i + rot) % 8);
        return m;
    };
    int s = scale >= 0 && scale < kScaleCount ? scale : 0;
    const int* sc = kScale[s];
    int n = kScaleLen[s];
    auto tone = [&](int deg, int i) { return sc[(deg + 2 * i) % n]; };
    auto inScale = [&](int pc) { for (int i = 0; i < n; i++) if (sc[i] == pc % 12) return true; return false; };

    static const int kProg[6][4] = {{0, 5, 3, 4}, {0, 4, 5, 3}, {0, 3, 4, 0}, {0, 3, 0, 4}, {0, 5, 3, 0}, {0, 2, 3, 4}};
    auto ok = [&](int d) { return d < n && (n < 7 || (tone(d, 2) - tone(d, 0) + 12) % 12 == 7); };
    std::vector<int> fit;
    for (int i = 0; i < 6; i++) if (ok(kProg[i][0]) && ok(kProg[i][1]) && ok(kProg[i][2]) && ok(kProg[i][3])) fit.push_back(i);
    int prog[4] = {0, 0, 0, 0};
    if (!fit.empty()) { const int* kp = kProg[fit[pick((int) fit.size())]]; for (int k = 0; k < 4; k++) prog[k] = kp[k]; }
    int cpc[4][3];
    for (int k = 0; k < 4; k++) for (int i = 0; i < 3; i++) cpc[k][i] = tone(prog[k], i);
    auto inChord = [&](int pc, int k) { for (int i = 0; i < 3; i++) if (cpc[k][i] == pc % 12) return true; return false; };

    std::vector<int> bass;
    for (int k = 0; k < 4; k++) if (std::find(bass.begin(), bass.end(), tone(prog[k], 0)) == bass.end()) bass.push_back(tone(prog[k], 0));
    for (int x : {7, 12, 3, 4, 5, 10, 9, 2})
        if ((int) bass.size() < 4 && inScale(x) && std::find(bass.begin(), bass.end(), x) == bass.end()) bass.push_back(x);
    for (int x = 0; (int) bass.size() < 4; x++) bass.push_back(sc[x % n] + 12);
    std::sort(bass.begin(), bass.end());

    std::vector<int> cand;
    for (int k = 0; k < 4; k++) for (int i = 0; i < 3; i++)
        if (std::find(cand.begin(), cand.end(), cpc[k][i]) == cand.end()) cand.push_back(cpc[k][i]);
    for (int i = 0; i < n && (int) cand.size() < 4; i++)
        if (std::find(cand.begin(), cand.end(), sc[i]) == cand.end()) cand.push_back(sc[i]);
    std::vector<int> best;
    float bestScore = -1.f;
    int nc = (int) cand.size();
    for (int a = 0; a < nc; a++) for (int b = a + 1; b < nc; b++) for (int c = b + 1; c < nc; c++) for (int d = c + 1; d < nc; d++) {
        int lo = 9, sum = 0;
        for (int k = 0; k < 4; k++) {
            int h = inChord(cand[a], k) + inChord(cand[b], k) + inChord(cand[c], k) + inChord(cand[d], k);
            lo = std::min(lo, h); sum += h;
        }
        float score = lo * 100.f + sum + rnd();
        if (score > bestScore) { bestScore = score; best = {cand[a], cand[b], cand[c], cand[d]}; }
    }
    std::vector<int> upper;
    for (int pc : best) upper.push_back(pc + (pc + 12 <= 14 ? 24 : 12));
    std::sort(upper.begin(), upper.end());
    int pitch[8];
    for (int i = 0; i < 4; i++) { pitch[7 - i] = bass[i]; pitch[3 - i] = upper[i]; }
    for (int r = 0; r < 8; r++) val[0][r] = pitch[r] / 36.f;

    static const int kBass[4] = {0x11, 0x01, 0x91, 0x21};
    static const int kStab[3] = {0x11, 0x01, 0x05};
    static const int kOff[4] = {0x44, 0x22, 0x4C, 0xA0};
    int theme[8];
    int bassR = kBass[pick(4)];
    for (int r = 4; r < 8; r++) theme[r] = bassR;
    theme[3] = kStab[pick(3)];
    theme[2] = spread(2 + pick(2), 0);
    theme[1] = kOff[pick(4)];
    theme[0] = spread(3 + pick(3), pick(8));
    for (int p = 0; p < 8; p++) {
        int k = p % 4;
        for (int r = 0; r < 8; r++) {
            bool on = r >= 4 ? pitch[r] % 12 == tone(prog[k], 0) : inChord(pitch[r], k);
            int m = on ? theme[r] : 0;
            if (p > 0 && r < 4 && m && rnd() < 0.35f) m ^= 1 << (1 + 2 * pick(4));
            if ((p == 3 || p == 7) && r < 2 && m) m |= 0xC0;
            for (int c = 0; c < 8; c++) pat[p][r][c] = m >> c & 1;
        }
    }

    for (int r = 0; r < 8; r++) {
        bool low = r >= 4;
        val[1][r] = 0.4f + rnd() * 0.4f;
        val[2][r] = rnd() * 0.4f;
        val[3][r] = low ? 0.3f + rnd() * 0.35f : 0.12f + rnd() * 0.4f;
        val[4][r] = rnd();
        val[5][r] = low ? 0.7f + rnd() * 0.15f : 0.55f + rnd() * 0.2f;
        val[6][r] = low ? 0.5f : 0.3f + rnd() * 0.4f;
        val[7][r] = rnd() * 0.3f;
    }
}

}
