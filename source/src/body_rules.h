// The friend's hands and both players' bodies as solid things, and the hand drawn on what it holds
#pragma once
#include "held_rules.h"

// ==== where a hand is on the thing it holds ====
struct HandRing {
    static const int kKept = 12;
    double t[kKept];
    Pose at[kKept];
    int n = 0;
};
static const float kRegripFar = 0.05f, kRegripTurn = 0.7f, kRegripIn = 0.08f;  // m, rad: it took hold elsewhere; s: over there in
static void RingHear(HandRing& r, double t, const Pose& p) {
    if (r.n && fabs(t - r.t[r.n - 1]) > 1.0) r.n = 0;  // another clock, or long ago
    int i = r.n;
    while (i > 0 && r.t[i - 1] > t + 1e-4) i--;
    if (i > 0 && fabs(r.t[i - 1] - t) <= 1e-4) return;  // told already
    if (r.n == HandRing::kKept) {
        if (!i) return;
        for (int k = 1; k < r.n; k++) r.t[k - 1] = r.t[k], r.at[k - 1] = r.at[k];
        r.n--, i--;
    }
    for (int k = r.n; k > i; k--) r.t[k] = r.t[k - 1], r.at[k] = r.at[k - 1];
    r.t[i] = t, r.at[i] = p, r.n++;
}
static Pose RingLook(const HandRing& r, double t) {
    if (t <= r.t[0]) return r.at[0];
    int i = r.n - 1;
    while (r.t[i] > t) i--;
    if (i + 1 >= r.n) return r.at[i];
    const Pose &a = r.at[i], &b = r.at[i + 1];
    double way = r.t[i + 1] - r.t[i];
    const bool regrip = HrLen({b.px - a.px, b.py - a.py, b.pz - a.pz}) > kRegripFar || HrLen(HrTurn(a, b)) > kRegripTurn;
    if (regrip && way > kRegripIn) way = kRegripIn;
    const float f = (float)((t - r.t[i]) / way);
    return HrBetween(a, b, f > 1 ? 1.f : f);
}

// ==== a solid hand, a solid body ====
static const float kSolidTouch = 100.f, kSolidFar = 2.f;
static const float kPartMass = 5.f, kPartTouch = 40.f, kPartTop = 6.f;   // kg, m/s2 (200 N), m/s: nothing is flung faster than they run
struct SolidWay {
    Pose was = {};
    Vec3 told = {0, 0, 0};
    bool have = false;
    int touch = 0;               // steps it still counts as touching
};
static HeldPull SolidPull(SolidWay& s, const Pose& is, Vec3 v, const Pose& want, float touchMost, float top, float step) {
    HeldPull r = {};
    const Vec3 d = {want.px - is.px, want.py - is.py, want.pz - is.pz};
    if (!(HrLen(d) < kSolidFar)) {
        s = SolidWay(), r.put = true, r.at = want;
        return r;
    }
    if (s.have) {  // is it where the last speed should have brought it?
        const Vec3 off = {is.px - s.was.px - s.told.x * step, is.py - s.was.py - s.told.y * step, is.pz - s.was.pz - s.told.z * step};
        if (HrLen(off) > 0.001f + 0.05f * HrLen(s.told) * step) s.touch = 2;
        else if (s.touch) s.touch--;
    }
    r.v = HrMost(HrToward(v, HrAdd({0, 0, 0}, d, 1 / step), (s.touch ? touchMost : kHeldMost) * step), top);
    r.w = HrMost(HrAdd({0, 0, 0}, HrTurn(is, want), 1 / step), kHeldTop);
    s.was = is, s.told = r.v, s.have = true;
    return r;
}

// The body: three boxes, one above the other, between the floor and the neck
static const int kParts = 3;
static const float kPartHigh = 0.40f, kPartWide = 0.22f, kPartNeck = 0.25f, kPartFloor = 0.06f, kPartBack = 0.10f;
// 6 cm above the floor: a magazine at their feet is stepped over, not kicked away whenever somebody bends down for it
struct BodyWay { Vec3 back = {0, 0, 0}; bool have = false; };  // the body is a little behind the eyes: goes round slowly
static bool BodyParts(BodyWay& w, Vec3 head, Vec3 fwd, float floor, float step, Pose out[kParts]) {
    const float l = sqrtf(fwd.x * fwd.x + fwd.z * fwd.z);
    const Vec3 to = l > 0.1f ? Vec3{-fwd.x / l * kPartBack, 0, -fwd.z / l * kPartBack} : w.back;
    w.back = w.have ? HrAdd(w.back, HrAdd(to, w.back, -1.f), 1 - expf(-4.f * step)) : to, w.have = true;
    const float room = head.y - kPartNeck - floor - kPartFloor;
    if (!(room >= kPartHigh) || room > 2.6f) return false;  // lying, or no floor known
    for (int i = 0; i < kParts; i++)
        out[i] = {head.x + w.back.x, floor + kPartFloor + kPartHigh / 2 + (room - kPartHigh) * i / (kParts - 1), head.z + w.back.z, 0, 0, 0, 1};
    return true;
}
// Solid or not
static const float kStuckFar = 0.25f, kStuckFor = 0.3f, kQuietFirst = 0.5f, kQuietMost = 4.f;
struct SolidState {
    bool on = false, held = false;  // held: it was caught, and hasn't been solid since
    float stuck = 0, wait = kQuietFirst, next = kQuietFirst, good = 0;
    int caught = 0;
};
// `moved`: how far they went since then
static const float kMovedOn = 0.3f;
static bool SolidStep(SolidState& s, bool may, float far, float step, float moved = 9.f) {  // true: it was caught just now
    if (!may) { s.on = s.held = false, s.stuck = 0, s.wait = kQuietFirst; return false; }
    if (!s.on) {
        s.wait -= s.held && moved < kMovedOn ? step / 4 : step;
        if (s.wait <= 0) s.on = true, s.held = false, s.stuck = s.good = 0;
        return false;
    }
    s.good += step;
    if (s.good > 3.f) s.next = kQuietFirst;
    s.stuck = far > kStuckFar ? s.stuck + step : 0;
    if (s.stuck <= kStuckFor) return false;
    s.on = false, s.held = true, s.stuck = 0, s.wait = s.next, s.next = fminf(kQuietMost, s.next * 2), s.caught++;
    return true;
}
// What holds up a part holds back the ones above it: somebody at a table bends over it, their chest doesn't sweep it clean
static const float kLeanFree = 0.02f, kLeanWith = 0.8f;
static Pose LeanWith(Pose want, Vec3 lag) {  // lag: how far the part below is from where it should be
    const float l = sqrtf(lag.x * lag.x + lag.z * lag.z);
    if (l > kLeanFree) want.px += lag.x * kLeanWith * (l - kLeanFree) / l, want.pz += lag.z * kLeanWith * (l - kLeanFree) / l;
    return want;
}
// A friend's head, hit or pushed: a spring that gives a few centimetres, tips over a little and comes back within half a second
struct HeadGive { Vec3 off = {}, vel = {}; };
static const float kHeadMost = 0.07f, kHeadStiff = 180.f, kHeadDamp = 12.f, kHeadTip = 5.f;  // m; 1/s2; 1/s; radians a metre
static Vec3 HeadMost(Vec3 v, float most) {
    const float l = sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
    return l > most ? Vec3{v.x * most / l, v.y * most / l, v.z * most / l} : v;
}
static void HeadGiveKick(HeadGive& g, Vec3 way, float speed) {
    const float l = sqrtf(way.x * way.x + way.y * way.y + way.z * way.z);
    if (!(l > 1e-4f) || !(speed > 0)) return;
    g.vel = HeadMost({g.vel.x + way.x / l * speed, g.vel.y + way.y / l * speed * 0.5f, g.vel.z + way.z / l * speed}, 1.4f);
}
static void HeadGiveStep(HeadGive& g, Vec3 push, float dt) {  // push: where a hand leaning on it wants it
    if (!(dt > 0)) return;
    if (dt > 0.1f) dt = 0.1f;
    push = HeadMost(push, kHeadMost);
    const int n = (int)(dt * 200) + 1;
    const float h = dt / n;
    for (int i = 0; i < n; i++) {
        g.vel.x += (kHeadStiff * (push.x - g.off.x) - kHeadDamp * g.vel.x) * h, g.vel.y += (kHeadStiff * (push.y - g.off.y) - kHeadDamp * g.vel.y) * h, g.vel.z += (kHeadStiff * (push.z - g.off.z) - kHeadDamp * g.vel.z) * h;
        g.off = HeadMost({g.off.x + g.vel.x * h, g.off.y + g.vel.y * h, g.off.z + g.vel.z * h}, kHeadMost);
    }
}
static Quat HeadGiveTurn(const HeadGive& g) {  // the way it's pushed, about the level axis across that
    const float x = g.off.z * kHeadTip, z = -g.off.x * kHeadTip, a = sqrtf(x * x + z * z);
    if (a < 1e-5f) return {0, 0, 0, 1};
    const float s = sinf(a / 2) / a;
    return {x * s, 0, z * s, cosf(a / 2)};
}

// A teleport, a dash or a snap turn: nobody walks 8 m/s, turns their head by 745 degrees a second or moves a hand by 18 m/s
static const float kHopHead = 8.f, kHopTurn = 13.f, kHopHand = 18.f;
struct HopSeen { Pose head = {}; Vec3 hand[2] = {}; bool have = false; };
static int HopStep(HopSeen& s, const Pose& head, const Pose* hands, float step) {  // bit 0: everything, bit 1, 2: the left, right hand
    int r = 0;
    Vec3 by[2] = {};
    if (hands) for (int h = 0; h < 2; h++) by[h] = {hands[h].px - head.px, hands[h].py - head.py, hands[h].pz - head.pz};
    if (s.have && step > 0) {
        const float dx = head.px - s.head.px, dz = head.pz - s.head.pz;
        if (dx * dx + dz * dz > kHopHead * kHopHead * step * step || HrLen(HrTurn(s.head, head)) > kHopTurn * step) r = 7;
        for (int h = 0; hands && h < 2; h++) if (HrLen(HrAdd(by[h], s.hand[h], -1.f)) > kHopHand * step) r |= 2 << h;
    }
    s.head = head, s.hand[0] = by[0], s.hand[1] = by[1], s.have = true;
    return r;
}
