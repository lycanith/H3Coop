// Where a loose thing of the friend's is, moment by moment
// Its places came 30 times a second and each was run after as soon as it was there
#pragma once
#include "held_rules.h"

struct LooseTrack {
    static const int kKept = 8;
    double t[kKept];
    Pose at[kKept];
    int n = 0;
    Pose off = {0, 0, 0, 0, 0, 0, 1};  // what was corrected, fading away: place, and turn as axis x angle
    double offAt = -1;
};
static const float kLooseHop = 2.f;        // m in between two places: it's put there
static const double kLooseRest = 0.09;     // s without a word: it lay still until just before the next one
static const double kLooseSaid = 1 / 30.0;
static const double kLooseOn = 0.03;       // s: so long it goes on as it went, when nothing comes
static const double kLooseBefore = 0.10;   // s: ...and so long before the first word (it left their hand going like that already)

static float LooseFar(const Pose& a, const Pose& b) { return HrLen({a.px - b.px, a.py - b.py, a.pz - b.pz}); }
static bool LooseSame(const Pose& a, const Pose& b) { return LooseFar(a, b) < 0.002f && HrLen(HrTurn(a, b)) < 0.01f; }

static Pose LooseLook(const LooseTrack& k, double t, bool fade = true) {
    int i = k.n - 1;
    while (i > 0 && k.t[i] > t) i--;
    Pose r = k.at[i];
    if (k.n > 1 && (t < k.t[i] || (i + 1 == k.n && t > k.t[i]))) {
        // before the first one, or after the newest: as it goes there
        const int a = t < k.t[i] ? 0 : k.n - 2;
        const double way = k.t[a + 1] - k.t[a], most = t < k.t[i] ? kLooseBefore : kLooseOn;
        double over = t < k.t[i] ? k.t[i] - t : t - k.t[i];
        if (over > most) over = most;
        const float f = way < 0.12 && LooseFar(k.at[a], k.at[a + 1]) < kLooseHop ? (float)(over / way) : 0;
        r = t < k.t[i] ? HrBetween(k.at[a], k.at[a + 1], -f) : HrBetween(k.at[a], k.at[a + 1], 1 + f);
    } else if (i + 1 < k.n && t > k.t[i]) {
        const float f = LooseFar(k.at[i], k.at[i + 1]) > kLooseHop ? 0 : (float)((t - k.t[i]) / (k.t[i + 1] - k.t[i]));
        r = HrBetween(k.at[i], k.at[i + 1], f);
    }
    const float left = fade && k.offAt >= 0 ? (t < k.offAt ? 1.f : expf(-(float)(t - k.offAt) / kHeldFade)) : 0;
    if (left > 0.01f) {
        r.px += k.off.px * left, r.py += k.off.py * left, r.pz += k.off.pz * left;
        HrTurnBy(r, {k.off.qx * left, k.off.qy * left, k.off.qz * left});
    }
    return r;
}
// From `shown`, where it's seen at `play`, it goes over to the track without a jump
static void LooseFrom(LooseTrack& k, const Pose& shown, double play) {
    if (!k.n) return;
    const Pose is = LooseLook(k, play, false);
    const Vec3 r = HrTurn(is, shown);
    k.off = {shown.px - is.px, shown.py - is.py, shown.pz - is.pz, r.x, r.y, r.z, 1};
    k.offAt = play;
    if (LooseFar(is, shown) > kLooseHop) k.off = {0, 0, 0, 0, 0, 0, 1};
}
// `play`: the moment shown just now (below 0: none yet)
static void LooseHear(LooseTrack& k, double t, const Pose& p, double play) {
    if (k.n) {
        const double d = t - k.t[k.n - 1];
        if (d <= 1e-4 && d > -1.0) return;
        if (d < 0 || d > 5.0) k.n = 0, k.offAt = -1;  // another clock, or long ago
    }
    const bool shown = k.n > 0 && play >= 0;
    Pose was = p;
    if (shown) was = LooseLook(k, play);
    auto add = [&](double at, const Pose& q) {
        if (k.n == LooseTrack::kKept) {
            for (int i = 1; i < k.n; i++) k.t[i - 1] = k.t[i], k.at[i - 1] = k.at[i];
            k.n--;
        }
        k.t[k.n] = at, k.at[k.n++] = q;
    };
    if (k.n && t - k.t[k.n - 1] > kLooseRest && !LooseSame(k.at[k.n - 1], p)) {
        const bool lay = k.n < 2 || LooseSame(k.at[k.n - 1], k.at[k.n - 2]) || t - k.t[k.n - 1] > 0.3;  // else: words were lost on its way
        const Pose last = k.at[k.n - 1];
        if (lay) add(t - kLooseSaid, last);
    }
    add(t, p);
    if (shown) LooseFrom(k, was, play);
}
