// ==== the shove a gun gets when its slide is racked ====
// The game: whatever stops the slide gives the gun the slide's weight times its speed
// Your hand on a friend's slide: their game does all that, but you saw it only when it came back from there
#pragma once

struct KickGun {
    float own = 1;               // kg, the gun
    int hands = 1;               // on it
    bool stock = false;          // at the shoulder
    float turns = 0.005f;        // how hard it is to turn, by weight (m2)
    Vec3 pivot = {0, 0, 0};      // what it turns about, as the gun sees it
};
struct KickState { Vec3 x = {0, 0, 0}, v = {0, 0, 0}, r = {0, 0, 0}, w = {0, 0, 0}; };  // moved (m), turned (rad), as the gun sees it
static const float kKickHandKg = 0.6f, kKickStockKg = 2.f;       // Recoil.HandMassKg, ShoulderMassKg
static const float kKickPosture = 0.8f;                          // how well they stand to it: 0.4 to 1 in the game, not known here
static const float kKickMost = 0.04f, kKickTurnMost = 0.35f;     // never more than this
static float KickBody(const KickGun& g) { return g.hands * kKickHandKg + (g.stock ? kKickStockKg : 0); }
static bool KickOk(Vec3 a) { return std::isfinite(a.x + a.y + a.z); }
static Vec3 HrCross(Vec3 a, Vec3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }

// Recoil.AddRecoilImpulseAtPosition: what turns it doesn't push it as well
static void KickPush(KickState& s, const KickGun& g, Vec3 at, Vec3 push) {  // push: kg m/s
    const float kg = g.own + KickBody(g), l = HrLen(push);
    if (!KickOk(at) || !KickOk(push) || !(kg > 0.05f) || !(l > 1e-7f)) return;
    const Vec3 arm = HrAdd(at, g.pivot, -1.f), w = HrAdd({0, 0, 0}, HrCross(arm, push), 1 / (fmaxf(g.turns, 1e-4f) * kg));
    const float goes = fmaxf(0.f, 1 - HrLen(arm) * HrLen(w) * kg / l);
    s.v = HrAdd(s.v, push, goes / kg), s.w = HrAdd(s.w, w);
}
static Vec3 KickSoft(Vec3 a) { const float l = HrLen(a); return l < 1e-7f ? a : HrAdd({0, 0, 0}, a, (sqrtf(1 + l) - 1) / l); }  // Recoil.SqrtPlusOne
static void KickSpring(Vec3& x, Vec3& v, float force, float springy, float kg, float dt) {
    const float d = 2 * (1 - springy), k = force * (kKickPosture * 0.6f + 0.4f) / (1 - springy), b = k + 0.5f * d * d * kg - 0.5f * d * sqrtf(kg * (4 * k + d * d * kg)), c = d * sqrtf(b * kg);
    const Vec3 a = HrAdd(HrAdd({0, 0, 0}, KickSoft(HrAdd(x, v, dt)), -b / kg), KickSoft(v), -c / kg);
    v = HrAdd(v, a, dt), x = HrAdd(x, v, dt);
}
static bool KickRests(const KickState& s) { return HrLen(s.x) < 1e-5f && HrLen(s.r) < 1e-4f && HrLen(s.v) < 1e-3f && HrLen(s.w) < 1e-2f; }
static void KickStep(KickState& s, const KickGun& g, float dt) {
    if (KickRests(s)) return void(s = KickState());
    if (!(dt > 0)) return;
    const float kg = g.own + KickBody(g), turns = 0.0258f * powf(fmaxf(g.turns, 1e-4f), 0.33f) * kg, h = fminf(dt, 0.05f) / 8;
    for (int i = 0; i < 8; i++) {
        KickSpring(s.x, s.v, g.stock ? 3600 : g.hands > 1 ? 2600 : 1800, g.stock ? 0.24f : 0.1f, kg, h);
        KickSpring(s.r, s.w, g.stock ? 53 : g.hands > 1 ? 33 : 16, g.stock ? 0.11f : g.hands > 1 ? 0.15f : 0.16f, turns, h);
    }
    if (!KickOk(HrAdd(s.x, s.r)) || !KickOk(HrAdd(s.v, s.w))) s = KickState();
}
// The gun moved by it: `x`, `r` as the gun sees them
static Pose KickedBy(const Pose& t, const KickGun& g, Vec3 x, Vec3 r) {
    const Quat q = {t.qx, t.qy, t.qz, t.qw};
    Pose p = t;
    HrTurnAbout(p, HrAt(t, g.pivot), QRot(q, HrMost(r, kKickTurnMost)));
    const Vec3 by = QRot(q, HrMost(x, kKickMost));
    p.px += by.x, p.py += by.y, p.pz += by.z;
    return p;
}

// One gun you're racking: yours at once, instead of theirs
static const double kKickFor = 1.2;  // s after the last shove: theirs has come by then
static const float kKickFade = 0.05f;
struct RackKick {
    KickState now;
    float on = 0;                // 1: theirs is taken out
    double last = -1e9;
    float most = 0, turned = 0;  // the most there was of it
    int count = 0;
};
static void KickAdd(RackKick& k, const KickGun& g, double t, Vec3 at, Vec3 push) {
    if (!KickOk(at) || !KickOk(push) || HrLen(push) < 1e-5f || HrLen(push) > 20.f) return;
    KickPush(k.now, g, at, push), k.last = t, k.count++;
}
static void KickRun(RackKick& k, const KickGun& g, double t, float dt) {
    KickStep(k.now, g, dt);
    k.most = fmaxf(k.most, HrLen(k.now.x)), k.turned = fmaxf(k.turned, HrLen(k.now.r));
    k.on = fmaxf(0.f, fminf(1.f, k.on + (t - k.last < kKickFor ? dt : -dt) / kKickFade));
}
static bool KickOver(const RackKick& k) { return !(k.on > 0) && KickRests(k.now); }
// `kick`, `turn`: theirs
static Pose KickSwap(Pose t, Vec3 kick, Vec3 turn, const RackKick& k, const KickGun& g) {
    const float l = HrLen(kick), a = HrLen(turn), wide = 1.6f * k.turned + 0.005f, far = 1.6f * k.most + HrLen(g.pivot) * wide + 0.001f;
    float f = KickOk(HrAdd(kick, turn)) ? k.on : 0;
    if (l > far) f *= far / l;
    if (a * f > wide) f = wide / a;
    if (f > 0 && l + a > 0) {
        const Quat q = QMul({t.qx, t.qy, t.qz, t.qw}, QInv(HrQuat(HrAdd({0, 0, 0}, turn, f))));
        const Vec3 p = QRot(q, HrAdd({0, 0, 0}, kick, f));
        t = {t.px - p.x, t.py - p.y, t.pz - p.z, q.x, q.y, q.z, q.w};
    }
    return KickedBy(t, g, k.now.x, k.now.r);
}
