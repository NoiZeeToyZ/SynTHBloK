#pragma once

namespace {

struct M8Memo {
    float in = -1e30f, sr = 0.f, out = 0.f;
    template <class F> float get(float x, float sampleRate, F f) {
        if (x != in || sampleRate != sr) { in = x; sr = sampleRate; out = f(x); }
        return out;
    }
};

}
