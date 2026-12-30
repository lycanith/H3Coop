// What a hand does to the thing it holds, in both games alike (120, 122: heldforce.inc)
// The game's own way, every step of the physics
#pragma once
#include <math.h>
#include <string.h>

static const float kHeldMost = 10000.f;   // m/s2 and rad/s2, the game's
static const float kHeldTop = 100.f;      // m/s, the game's
static const double kHeldOn = 0.05;       // s: this long it goes on as it went, when nothing comes
static const float kHeldFade = 0.06f;     // s: what a late packet corrects fades away
static const float kHeldFixRate = 6.f, kHeldFixLeak = 1.f, kHeldFixMost = 0.10f, kHeldFixTurn = 0.5f;  // see HeldFix
static const float kHeldLost = 0.25f;     // m off for...
static const float kHeldLostFor = 0.4f;   // ...s: put where they have it
static const float kHeldSpun = 1.2f, kHeldSpunFor = 0.15f, kHeldSpunMost = 2.4f;  // rad turned away from theirs, for so many s; at once

static Vec3 HrAdd(Vec3 a, Vec3 b, float k = 1.f) { return {a.x + b.x * k, a.y + b.y * k, a.z + b.z * k}; }
static float HrLen(Vec3 v) { return sqrtf(v.x * v.x + v.y * v.y + v.z * v.z); }
static Vec3 HrMost(Vec3 v, float most) { float l = HrLen(v); return l > most && l > 0 ? HrAdd({0, 0, 0}, v, most / l) : v; }
static Vec3 HrToward(Vec3 a, Vec3 b, float most) { return HrAdd(a, HrMost(HrAdd(b, a, -1.f), most)); }  // Vector3.MoveTowards
static Vec3 HrTurn(const Pose& from, const Pose& to) {  // the turn from one to the other: axis x angle (rad)
    Quat q = QMul({to.qx, to.qy, to.qz, to.qw}, QInv({from.qx, from.qy, from.qz, from.qw}));
    if (q.w < 0) q = {-q.x, -q.y, -q.z, -q.w};
    float s = sqrtf(q.x * q.x + q.y * q.y + q.z * q.z), k = s < 1e-6f ? 2.f : 2.f * atan2f(s, q.w) / s;
    return {q.x * k, q.y * k, q.z * k};
}
static Quat HrQuat(Vec3 r) {
    float a = HrLen(r), s = a < 1e-6f ? 0.5f : sinf(a / 2) / a;
    return {r.x * s, r.y * s, r.z * s, cosf(a / 2)};
}
static void HrTurnBy(Pose& p, Vec3 r) {
    Quat q = QMul(HrQuat(r), {p.qx, p.qy, p.qz, p.qw});
    float l = sqrtf(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    p.qx = q.x / l, p.qy = q.y / l, p.qz = q.z / l, p.qw = q.w / l;
}
static Pose HrBetween(const Pose& a, const Pose& b, float f) {
    Pose r = a;
    r.px += (b.px - a.px) * f, r.py += (b.py - a.py) * f, r.pz += (b.pz - a.pz) * f;
    HrTurnBy(r, HrAdd({0, 0, 0}, HrTurn(a, b), f));
    return r;
}

// Where the hand wanted it, worked out from what the game told the body in the last step
static Pose HeldWant(const Pose& is, Vec3 v, Vec3 w, Vec3 walk, float step, float resp) {
    Pose t = is;
    if (!(resp > 0.05f)) resp = 1;
    float k = step / resp;
    t.px += (v.x - walk.x) * k, t.py += (v.y - walk.y) * k, t.pz += (v.z - walk.z) * k;
    float s = step / (resp * resp), deg = HrLen(w) * s * 57.29578f;
    if (deg > 1e-5f && deg < 0.5f) s *= sqrtf(deg / 2) / deg;  // under half a degree the game pulls softer
    HrTurnBy(t, HrAdd({0, 0, 0}, w, s));
    return t;
}

// ==== what was heard of it ====

static const int kHeldSaid = 6;    // so many places in every packet, a 60th of a second apart: two lost ones in a row are made up for
// hand: the owner's own leading hand at that moment, as the controller has it (0.71)
struct HeldAt { double t; Pose want, is; Vec3 walk; bool hop; Vec3 kick, kickTurn; Vec3 hand; bool handHave; };
struct HeldTrack {
    static const int kKept = 24;
    HeldAt at[kKept];
    int n = 0;
    Pose off = {0, 0, 0, 0, 0, 0, 1};  // place, and the turn as axis x angle in qx..qz
    double offAt = -1;
};
// When a word comes and says otherwise than what was shown, the thing glides over to it (`off`)
static bool g_handGlide = true;
static HeldAt HeldLook(const HeldTrack& k, double t, bool fade = true) {
    int i = k.n - 1;
    while (i > 0 && k.at[i].t > t) i--;
    HeldAt r = k.at[i];
    if (i + 1 < k.n && t > r.t) {
        const HeldAt& b = k.at[i + 1];
        const float g = (float)((t - r.t) / (b.t - r.t));
        r.kick = HrAdd(r.kick, HrAdd(b.kick, r.kick, -1.f), g), r.kickTurn = HrAdd(r.kickTurn, HrAdd(b.kickTurn, r.kickTurn, -1.f), g);
        r.handHave = r.handHave && b.handHave, r.hand = HrLen(HrAdd(b.hand, r.hand, -1.f)) > 0.75f ? r.hand : HrAdd(r.hand, HrAdd(b.hand, r.hand, -1.f), g);
        float f = b.hop ? 0 : (float)((t - r.t) / (b.t - r.t));
        r.want = HrBetween(r.want, b.want, f), r.is = HrLen({b.is.px - r.is.px, b.is.py - r.is.py, b.is.pz - r.is.pz}) > 0.75f ? r.is : HrBetween(r.is, b.is, f), r.walk = HrAdd(r.walk, HrAdd(b.walk, r.walk, -1.f), f);
    } else if (i > 0 && t > r.t && !r.hop) {  // nothing newer yet
        int j = i - 1;
        while (j > 0 && r.t - k.at[j].t < 0.02) j--;  // from two that lie well apart
        const HeldAt& b = k.at[j];
        double over = t - r.t < kHeldOn ? t - r.t : kHeldOn;
        float f = (float)(over / (r.t - b.t));
        if (f > 1.5f) f = 1.5f;
        r.want = HrBetween(b.want, r.want, 1 + f), r.is = HrBetween(b.is, r.is, 1 + f);
        if (b.handHave) r.hand = HrAdd(r.hand, HrAdd(r.hand, b.hand, -1.f), f);
    }
    r.t = t;
    float left = fade && k.offAt >= 0 && t >= k.offAt ? expf(-(float)(t - k.offAt) / kHeldFade) : 0;
    if (left > 0.01f && r.handHave && g_handGlide) {
        const Vec3 d = QRot(QInv({r.want.qx, r.want.qy, r.want.qz, r.want.qw}), HrAdd(r.hand, {r.want.px, r.want.py, r.want.pz}, -1.f));
        Pose w = r.want;
        w.px += k.off.px * left, w.py += k.off.py * left, w.pz += k.off.pz * left;
        HrTurnBy(w, {k.off.qx * left, k.off.qy * left, k.off.qz * left}), r.hand = HrAdd({w.px, w.py, w.pz}, QRot({w.qx, w.qy, w.qz, w.qw}, d));
    }
    if (left > 0.01f)
        for (Pose* p : {&r.want, &r.is}) {
            p->px += k.off.px * left, p->py += k.off.py * left, p->pz += k.off.pz * left;
            HrTurnBy(*p, {k.off.qx * left, k.off.qy * left, k.off.qz * left});
        }
    return r;
}
// Held still, a friend's gun changed its speed by half a millimetre and more in every picture
static const double kHeldEven = 0.0125;  // s to each side
static HeldAt HeldEven(const HeldTrack& k, double t) {
    HeldAt r = HeldLook(k, t);
    if (k.n < 3) return r;
    const double side = fmin(kHeldEven, fmin(k.at[k.n - 1].t - t, t - k.at[0].t));  // less where nothing is known yet: never all at once
    if (side < 1e-4) return r;
    const HeldAt a = HeldLook(k, t - side), b = HeldLook(k, t + side);
    const float far = 0.15f;  // 12 m/s, or a hop: as it comes
    for (const HeldAt* o : {&a, &b}) if (HrLen({o->want.px - r.want.px, o->want.py - r.want.py, o->want.pz - r.want.pz}) > far || HrLen({o->is.px - r.is.px, o->is.py - r.is.py, o->is.pz - r.is.pz}) > far) return r;
    r.want = HrBetween(r.want, HrBetween(a.want, b.want, 0.5f), 0.5f), r.is = HrBetween(r.is, HrBetween(a.is, b.is, 0.5f), 0.5f);
    r.kick = HrAdd(HrAdd({0, 0, 0}, r.kick, 0.5f), HrAdd(a.kick, b.kick), 0.25f), r.kickTurn = HrAdd(HrAdd({0, 0, 0}, r.kickTurn, 0.5f), HrAdd(a.kickTurn, b.kickTurn), 0.25f);
    return r;
}
// `play`: the moment shown just now (below 0: none yet)
static void HeldHear(HeldTrack& k, const HeldAt* a, int count, double play) {
    bool shown = k.n > 1 && play >= 0;
    if (count > 0 && k.n && fabs(a[count - 1].t - k.at[k.n - 1].t) > 1.0) k.n = 0, k.offAt = -1, shown = false;
    HeldAt was = {}, is;
    if (shown) was = HeldLook(k, play);
    bool any = false, hop = false;
    for (int i = 0; i < count; i++) {
        if (k.n && a[i].t <= k.at[k.n - 1].t + 1e-4) continue;
        if (k.n == HeldTrack::kKept) memmove(k.at, k.at + 1, sizeof(HeldAt) * --k.n);
        HeldAt& h = k.at[k.n++] = a[i];
        h.hop = false;
        if (k.n > 1) {
            const Pose &x = k.at[k.n - 2].want, &y = h.want;
            h.hop = HrLen({y.px - x.px, y.py - x.py, y.pz - x.pz}) > 0.75f;
        }
        any = true, hop |= h.hop;
    }
    if (!any || !shown) return;
    is = HeldLook(k, play, false);
    Vec3 r = HrTurn(is.want, was.want);
    k.off = {was.want.px - is.want.px, was.want.py - is.want.py, was.want.pz - is.want.pz, r.x, r.y, r.z, 1};
    if (hop) k.off = {0, 0, 0, 0, 0, 0, 1};
    k.offAt = play;
}

// ==== two players on one thing (0.46: "the force applied by ones hand on an object, should apply to the others as well") ====
static const float kShareAlong = 0.5f, kShareRoll = 0.5f, kShareFar = 0.35f, kShareTurn = 1.6f, kShareArm = 0.06f;  // m, rad, m
static Vec3 HrAt(const Pose& p, Vec3 v) { return HrAdd({p.px, p.py, p.pz}, QRot({p.qx, p.qy, p.qz, p.qw}, v)); }
static void HrTurnAbout(Pose& p, Vec3 at, Vec3 r) {  // turned by r about a place in the world
    Vec3 d = QRot(HrQuat(r), {p.px - at.x, p.py - at.y, p.pz - at.z});
    p.px = at.x + d.x, p.py = at.y + d.y, p.pz = at.z + d.z;
    HrTurnBy(p, r);
}
// 0.57: the line between the two hands says which way the gun points
static bool g_handsPast = true;
static float HrFade(float v, float none, float all) { const float k = fminf(1.f, fmaxf(0.f, (v - none) / (all - none))); return k * k * (3 - 2 * k); }
static float HrPast(float la, float lp, float angle) { return g_handsPast ? HrFade(lp, la * 0.15f, la * 0.6f) * HrFade(angle, 2.1f, 1.2f) : 1.f; }
static Pose HeldShare(const Pose& t, const Pose& w, Vec3 m, Vec3 a, float aim, float on) {
    if (!(on > 0)) return t;
    Pose r = t;
    const Vec3 pm = HrAt(t, m), pa = HrAt(t, a), to = HrAt(w, a);
    Vec3 arm = HrAdd(pa, pm, -1.f), pull = HrAdd(to, pm, -1.f);
    const float la = HrLen(arm), lp = HrLen(pull);
    float lever = la <= kShareArm ? 0 : fminf(1.f, (la - kShareArm) / kShareArm);  // hands nearly on one another: no lever
    const float near = g_handsPast || lp >= 0.02f ? lever : 0;
    if (lp < 0.02f) lever = 0;
    float past = g_handsPast && near > 0 && !(lever > 0) ? 0.f : 1.f;  // 0: the main grip has the gun alone
    if (lever > 0) {
        arm = HrAdd({0, 0, 0}, arm, 1 / la), pull = HrAdd({0, 0, 0}, pull, 1 / lp);
        Vec3 x = {arm.y * pull.z - arm.z * pull.y, arm.z * pull.x - arm.x * pull.z, arm.x * pull.y - arm.y * pull.x};
        const float s = HrLen(x), c = arm.x * pull.x + arm.y * pull.y + arm.z * pull.z, ang = atan2f(s, c);
        lever *= past = HrPast(la, lp, ang);
        if (s > 1e-5f) HrTurnAbout(r, pm, HrMost(HrAdd({0, 0, 0}, x, ang * aim * lever * on / s), kShareTurn));
    }
    // their wrist: about the line between the hands it's shared; without a lever all of its turn is
    Vec3 left = HrTurn(r, w);
    if (near > 0) {
        const float roll = left.x * pull.x + left.y * pull.y + left.z * pull.z;
        left = HrAdd(HrAdd({0, 0, 0}, left, 1 - near), pull, roll * lever);  // lever 0: nothing of it
    }
    HrTurnAbout(r, HrAt(r, m), HrMost(HrAdd({0, 0, 0}, left, kShareRoll * (aim < 1 ? aim : 1.f) * on), kShareTurn));
    Vec3 rest = HrMost(HrAdd(to, HrAt(r, a), -1.f), kShareFar);
    rest = HrAdd({0, 0, 0}, rest, 0.25f + 0.75f * past);
    r.px += rest.x * kShareAlong * on, r.py += rest.y * kShareAlong * on, r.pz += rest.z * kShareAlong * on;
    return r;
}
// An open hand that presses on what the other one holds
static const float kPalmDeep = 0.25f;  // m: further in it has slipped past
struct PalmWay { float by = 0, raw = 0, side = 0; };
static PalmWay HeldPalm(const Pose& t, Vec3 met, Vec3 dir, Vec3 palm) {
    const Vec3 d = QRot(QInv({t.qx, t.qy, t.qz, t.qw}), HrAdd(palm, HrAt(t, met), -1.f));
    PalmWay w;
    w.raw = d.x * dir.x + d.y * dir.y + d.z * dir.z;
    w.side = HrLen(HrAdd(d, dir, -w.raw));
    w.by = fminf(kPalmDeep, fmaxf(0.f, w.raw));
    return w;
}
static Pose HeldPushed(Pose t, Vec3 by) {
    const Vec3 d = QRot({t.qx, t.qy, t.qz, t.qw}, by);
    t.px += d.x, t.py += d.y, t.pz += d.z;
    return t;
}
// A pump goes along the gun with the hand, and that moves only the pump
static Pose HeldAcross(const Pose& t, Pose w, Vec3 m, Vec3 a) {
    const Vec3 pm = HrAt(t, m), to = HrAt(w, a), pull = HrAdd(to, pm, -1.f);
    const float l = HrLen(pull), la = HrLen(HrAdd(HrAt(t, a), pm, -1.f));
    if (l < 0.02f) return w;
    const Vec3 at = HrAdd(pm, pull, la / l);
    w.px += at.x - to.x, w.py += at.y - to.y, w.pz += at.z - to.z;
    return w;
}
// The other player's hand is a real one in the owner's game
static const float kAheadMost = 0.9f;  // rad (0.52: was 0.52, but at 220 ms ping what the hand has moved since is a third of a second old)
static const float kMainLead = 0.3f;
static Vec3 HeldAheadTurn(const Pose& t, Vec3 used, Vec3 now, Vec3 m, float on) {  // rad, about the main grip
    if (!(on > 0)) return {0, 0, 0};
    const Vec3 pm = HrAt(t, m);
    Vec3 u = HrAdd(used, pm, -1.f), n = HrAdd(now, pm, -1.f);
    const float lu = HrLen(u), ln = HrLen(n), least = lu < ln ? lu : ln;
    if (!(least > kShareArm)) return {0, 0, 0};
    const Vec3 x = {u.y * n.z - u.z * n.y, u.z * n.x - u.x * n.z, u.x * n.y - u.y * n.x};
    const float s = HrLen(x), c = u.x * n.x + u.y * n.y + u.z * n.z, lever = fminf(1.f, (least - kShareArm) / kShareArm);
    return s > 1e-7f ? HrMost(HrAdd({0, 0, 0}, x, atan2f(s, c) * lever * on / s), kAheadMost) : Vec3{0, 0, 0};
}
static Pose HeldAhead(const Pose& t, Vec3 used, Vec3 now, Vec3 m, float on) {
    Pose r = t;
    if (const Vec3 by = HeldAheadTurn(t, used, now, m, on); HrLen(by) > 0) HrTurnAbout(r, HrAt(t, m), by);
    return r;
}
// What's added ahead is where your hand is now, less where it was as their game used it
static const float kAheadEven = 0.03f;
struct AheadCalm { Vec3 turn = {}, was = {}; double at = -1e9; };
static Vec3 AheadEven(AheadCalm& c, Vec3 raw, double t, bool before) {
    if (before) return t > c.at - 0.1 ? c.was : raw;
    if (t <= c.at + 1e-4 && t > c.at - 0.1) return raw;
    const double dt = t - c.at;
    if (dt > 0.1) return c.at = t, c.was = c.turn = raw;
    c.at = t, c.was = c.turn, c.turn = HrAdd(c.turn, HrAdd(raw, c.turn, -1.f), 1 - expf(-(float)dt / kAheadEven));
    return c.turn;
}
static double SeenEven(double* off, double raw) { return *off = fabs(raw - *off) < 0.06 ? *off + 0.1 * (raw - *off) : raw; }  // their clock against yours
// 0.52, "high ping should still LOOK good"
static Pose PullFrom(Pose w, Vec3 main) { w.px -= main.x, w.py -= main.y, w.pz -= main.z; return w; }
static Pose PullOnto(Pose w, Vec3 main) { w.px += main.x, w.py += main.y, w.pz += main.z; return w; }
// What that adds comes and goes softly (another hand of the owner's leads from now on: nothing to go by for a moment)
struct PullCarry { float on = 0; Vec3 by = {0, 0, 0}; };
static void PullStep(PullCarry& c, bool can, Vec3 by, float step, bool anew) {
    if (can) c.by = by;
    c.on = anew ? (can ? 1.f : 0.f) : fmaxf(0.f, fminf(1.f, c.on + (can ? step : -step) / 0.1f));
}
// But a hand that stays where it is in the room while the owner moves is a place in the world
struct PullGoes { float cov = 0, var = 0, s = 0.5f; Vec3 hand = {0, 0, 0}, main = {0, 0, 0}; bool have = false; };
// A hand that isn't tracked for a moment jumps
static const float kPullJump = 6;
static float PullShare(PullGoes& k, Vec3 hand, Vec3 main, float step, bool jumps = true) {
    const Vec3 dh = HrAdd(hand, k.hand, -1.f), dm = HrAdd(main, k.main, -1.f);
    const bool on = k.have && step > 1e-4f && HrLen(dh) < 0.2f && HrLen(dm) < 0.2f && !(jumps && fmaxf(HrLen(dh), HrLen(dm)) > fmaxf(0.03f, kPullJump * step));  // more in one picture: another grip, a turn by the stick
    k.hand = hand, k.main = main, k.have = true;
    if (!on) return k.s;
    const float v2 = (dm.x * dm.x + dm.y * dm.y + dm.z * dm.z) / (step * step), hv = (dh.x * dm.x + dh.y * dm.y + dh.z * dm.z) / (step * step);
    const float f = expf(-step / 1.2f * fminf(1.f, sqrtf(v2) / 0.1f));  // standing still nothing is forgotten
    k.cov = k.cov * f + hv * step, k.var = k.var * f + v2 * step;
    const float raw = (k.cov + 0.5f * 4e-4f) / (k.var + 4e-4f), to = fmaxf(0.f, fminf(1.f, (raw - 0.35f) / 0.3f));
    k.s += fmaxf(-3 * step, fminf(3 * step, to - k.s));
    return k.s;
}
static Pose PullLay(Pose w, Vec3 main, float share, Vec3 now) { return PullOnto(w, HrAdd({0, 0, 0}, HrAdd(now, main, -1.f), share)); }
// As it's kept between two words
static Pose PullTold(Pose w, Vec3 main, float share) { w = PullFrom(w, main), w.qx = sinf(share / 2), w.qy = w.qz = 0, w.qw = cosf(share / 2); return w; }
static float PullToldShare(const Pose& p) { return fmaxf(0.f, fminf(1.f, 2 * atan2f(p.qx, p.qw))); }
// Does the game really turn the owner's gun after the other player's hand (a real one there)?
struct PullWatch {
    float age = 0, bad = 0, hand = 0, gun = 0;  // s, s; the most each has turned (rad, for the log)
    Vec3 hand0 = {0, 0, 0}, gun0 = {0, 0, 0};
    bool deaf = false;
};
static void PullLook(PullWatch& k, Vec3 hand, Vec3 gun, float step) {  // both as long as they are, from the main grip
    const float a = HrLen(hand), b = HrLen(gun);
    if (a < kShareArm || b < kShareArm) return;
    hand = HrAdd({0, 0, 0}, hand, 1 / a), gun = HrAdd({0, 0, 0}, gun, 1 / b);
    if ((k.age += step) < 0.35f || HrLen(k.hand0) < 0.5f) return void((k.hand0 = hand, k.gun0 = gun));
    const Vec3 h = HrAdd(hand, k.hand0, -1.f), g = HrAdd(gun, k.gun0, -1.f);
    const float went = HrLen(h), came = went > 1e-4f ? (g.x * h.x + g.y * h.y + g.z * h.z) / went : 0;
    k.hand = fmaxf(k.hand, went), k.gun = fmaxf(k.gun, came);
    k.bad = went > 0.07f && came < 0.25f * went ? k.bad + step : 0;
    if (k.bad > 0.2f) k.deaf = true;
}
// The owner's game: its own pull goes to t

// ==== one step here ====

struct HeldBody {              // the copy's own memory
    Vec3 walk = {0, 0, 0};     // the walking speed it was given in the last step (taken off again, as the game does)
    Vec3 fix = {0, 0, 0}, fixTurn = {0, 0, 0};
    float lost = 0;            // s it has been far off
    float spun = 0;            // s it has been turned far away from theirs
};
struct HeldPull { Vec3 v, w; bool put; Pose at; };
// The two games differ a little in what lies in the way
static bool g_turnSoon = true;
static void HeldFix(HeldBody& b, const Pose& is, const Pose& theirs, const Pose& wanted, const Pose& soon, float step) {
    const float far = HrLen({theirs.px - wanted.px, theirs.py - wanted.py, theirs.pz - wanted.pz}), turned = HrLen(HrTurn(wanted, theirs));
    Vec3 d = {theirs.px - is.px, theirs.py - is.py, theirs.pz - is.pz}, r = HrTurn(is, theirs);
    float keep = 1 - kHeldFixLeak * step;
    b.fix = HrMost(HrAdd(HrAdd({0, 0, 0}, b.fix, keep), HrMost(d, 0.1f), kHeldFixRate * step), far < kHeldFixMost ? far : kHeldFixMost);
    b.fixTurn = HrMost(HrAdd(HrAdd({0, 0, 0}, b.fixTurn, keep), HrMost(r, 0.5f), kHeldFixRate * step), turned < kHeldFixTurn ? turned : kHeldFixTurn);
    b.lost = HrLen(d) > kHeldLost ? b.lost + step : 0;
    const float away = g_turnSoon ? fminf(HrLen(r), HrLen(HrTurn(is, soon))) : HrLen(r);  // counted down slowly: one that spins comes past the right way round at every turn
    b.spun = away > kHeldSpunMost ? kHeldSpunFor * 2 : away > kHeldSpun ? b.spun + step : fmaxf(0.f, b.spun - step / 2);
}
static float HeldPart(float resp, float step, float theirStep) {  // the same share of the way in the same time at another refresh rate
    if (resp >= 1 || !(resp > 0) || !(theirStep > 0.001f)) return resp > 0 && resp < 1 ? resp : 1;
    return 1 - powf(1 - resp, step / theirStep);
}
// 0.59 (120, "guns are jittering around more"): theirs has met its walls and what's in their other hand already, in their game
static HeldAt HeldTheirs(HeldAt a, float near) {
    if (near < 1) a.want = HrBetween(a.is, a.want, near > 0 ? near : 0);
    return a;
}
static float HeldNear(float was, bool near, float dt) { return near ? fminf(1.f, was + dt / 0.1f) : fmaxf(0.f, was - dt / 0.3f); }
// Flung round all the same: it goes through everything for a while, longer each time it happens again
struct HeldFling { double until = -1e9; float next = 1; };
static void HeldFlung(HeldFling& f, double now) {
    if (now < f.until) return;
    if (now - f.until > 5) f.next = 1;
    f.until = now + f.next, f.next = fminf(4.f, f.next * 2);
}
// What sets that off hasn't happened in the lab yet
struct ShareCalm { Vec3 at[2] = {}, bent = {}; int n = 0; float k = 1; };
static float ShareCalmStep(ShareCalm& c, Vec3 front, float step) {
    if (c.n && HrLen(HrAdd(front, c.at[0], -1.f)) > 1.5f) c.n = 0;  // somewhere else at once
    c.k = fminf(1.f, c.k + step / 0.5f);
    if (c.n > 1) {
        const Vec3 b = {front.x - 2 * c.at[0].x + c.at[1].x, front.y - 2 * c.at[0].y + c.at[1].y, front.z - 2 * c.at[0].z + c.at[1].z};
        const float a = HrLen(b), w = HrLen(c.bent);
        if (a > 0.012f && w > 0.012f && b.x * c.bent.x + b.y * c.bent.y + b.z * c.bent.z < -0.5f * a * w) c.k *= 0.5f;
        c.bent = b;
    } else c.bent = {0, 0, 0};
    c.at[1] = c.at[0], c.at[0] = front, c.n = c.n < 2 ? c.n + 1 : 2;
    return c.k;
}
static HeldPull HeldSharePull(const Pose& t, const Pose& shared, float resp, float step) {
    HeldPull r = {};
    r.v = HrMost(HrAdd({0, 0, 0}, {shared.px - t.px, shared.py - t.py, shared.pz - t.pz}, resp / step), kHeldTop);
    r.w = HrMost(HrAdd({0, 0, 0}, HrTurn(t, shared), resp * resp / step), kHeldTop);
    return r;
}
// `t`: what their hand wants for the end of this step; `now`: theirs just now, and where it was wanted then
static HeldPull HeldForce(HeldBody& b, const Pose& is, Vec3 v, Vec3 w, const HeldAt& t, const HeldAt& now, float resp, float theirStep, float most, float step, float quiet = 1, bool turns = true) {
    HeldPull r = {};
    if (quiet > 0.5f) HeldFix(b, is, now.is, now.want, t.want, step);
    else b.fix = HrAdd({0, 0, 0}, b.fix, 1 - 4 * step), b.fixTurn = HrAdd({0, 0, 0}, b.fixTurn, 1 - 4 * step), b.lost = 0, b.spun = 0;
    Vec3 d = {t.want.px - is.px, t.want.py - is.py, t.want.pz - is.pz};
    const bool hop = HrLen(d) > 2.f;  // the game's own rule too
    if (hop || b.lost > kHeldLostFor || (turns && b.spun > kHeldSpunFor)) {
        b = HeldBody();
        r.put = true, r.at = hop ? t.want : now.is;
        return r;
    }
    Vec3 turn = HrAdd(HrTurn(is, t.want), b.fixTurn);
    float deg = HrLen(turn) * 57.29578f, soft = deg < 0.5f ? 2 * deg : 1;
    v = HrAdd(v, b.walk, -1.f);
    r.v = HrMost(HrToward(v, HrAdd({0, 0, 0}, HrAdd(d, b.fix), HeldPart(resp, step, theirStep) / step), most * step), kHeldTop);
    r.w = HrMost(HrToward(w, HrAdd({0, 0, 0}, turn, soft * HeldPart(resp * resp, step, theirStep) / step), most * step), kHeldTop);
    r.v = HrAdd(r.v, t.walk);
    b.walk = t.walk;
    return r;
}
