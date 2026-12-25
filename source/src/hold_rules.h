// How the friend's gun sits in the friend's hand, without the game: hold_rules, tested in actions_test.cpp
// Their game says where the gun is in their hand 30 times a second
#pragma once
#include <cmath>
struct HoldSteady { float err[6] = {0, 0, 0, 0, 0, 0}; };  // where the gun should go: m, and turned by (radians), averaged over a tenth of a second
// The rate (a second) to follow with; `off`: from where it's shown to where they say
static inline float HoldRate(HoldSteady& s, const float* off, float dt) {
    const float a = 1 - expf(-dt / 0.1f);
    float m = 0, t = 0;
    for (int i = 0; i < 6; i++) {
        s.err[i] += (off[i] - s.err[i]) * a;
        if (!std::isfinite(s.err[i])) s.err[i] = 0;
        (i < 3 ? m : t) += s.err[i] * s.err[i];
    }
    float d = sqrtf(m) + 0.15f * sqrtf(t);  // turned by: as seen at the hand's width from it
    float k = (d - 0.005f) / 0.015f;
    k = k < 0 ? 0 : k > 1 ? 1 : k;
    return 3 + 37 * k;
}
