// The rules by which the joiner's copy of a standing Sosig stands as the host's, without any game call
// The game holds only a Sosig's core, very firmly, in every physics step; the other three parts hang on it by their joints
#pragma once
#include <cmath>

static const float kStandQuick = 22.f;   // 1/s: how quickly the core comes along (even: no steps from the packets)
static const float kStandGentle = 7.f;   // ...while you fight it
static const float kStandHelp = 0.04f, kStandFull = 0.14f;        // m: a part further off than this is helped, fully beyond that
static const float kStandTurn = 0.14f, kStandTurnFull = 0.6f;     // rad: the same for its turn (8 and 34 degrees)
static const float kStandSoft = 6.f;                              // 1/s: the weak pull that's always there
static const float kStandApart = 1.0f;   // m: further than this it stands somewhere else; its feet go there first

struct Stand {  // all zeros: off
    bool on;
    Vec3 p, v, w;  // where the core is told to be, how fast that goes and turns
    Quat q;
};
static inline Vec3 StTurn(Quat to, Quat from) {  // the turn from one to the other: its axis times its angle (rad)
    Quat d = QMul(to, QInv(from));
    if (d.w < 0) d = {-d.x, -d.y, -d.z, -d.w};
    float s = sqrtf(d.x * d.x + d.y * d.y + d.z * d.z), k = s > 1e-5f ? 2 * atan2f(s, d.w) / s : 2.f;
    return {d.x * k, d.y * k, d.z * k};
}
static inline Quat StNorm(Quat q) {
    float n = sqrtf(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    if (!(n > 1e-6f) || !std::isfinite(n)) return {0, 0, 0, 1};
    return {q.x / n, q.y / n, q.z / n, q.w / n};
}
static inline Quat StSpin(Quat q, Vec3 by) {  // turned by axis times angle
    float a = sqrtf(by.x * by.x + by.y * by.y + by.z * by.z);
    if (a < 1e-7f) return q;
    float s = sinf(a / 2) / a;
    return StNorm(QMul({by.x * s, by.y * s, by.z * s, cosf(a / 2)}, q));
}
static inline float StLen(Vec3 v) { return sqrtf(v.x * v.x + v.y * v.y + v.z * v.z); }
static inline Vec3 StPlace(const Stand& s, Vec3 local) {
    Vec3 r = QRot(s.q, local);
    return {s.p.x + r.x, s.p.y + r.y, s.p.z + r.z};
}

// One physics step. goal: where the core should be; along: how fast that moves on. quick 0: left where it is, only walked along
static inline void StandStep(Stand& s, const Pose& at, const Pose& goal, Vec3 along, float quick, float dt) {
    Quat gq = StNorm({goal.qx, goal.qy, goal.qz, goal.qw});
    if (!s.on) s.on = true, s.p = {at.px, at.py, at.pz}, s.q = StNorm({at.qx, at.qy, at.qz, at.qw}), s.v = along, s.w = {0, 0, 0};
    Vec3 d = {goal.px - s.p.x, goal.py - s.p.y, goal.pz - s.p.z};
    if (quick <= 0) s.v = along, s.w = {0, 0, 0};
    else {  // a spring that doesn't swing past, worked out so that it holds for any step
        const float a = quick * quick * dt, b = 2 * quick * dt, n = 1 / (1 + b + a * dt);
        s.v = {(s.v.x + a * d.x + b * along.x) * n, (s.v.y + a * d.y + b * along.y) * n, (s.v.z + a * d.z + b * along.z) * n};
        Vec3 t = StTurn(gq, s.q);
        s.w = {(s.w.x + a * t.x) * n, (s.w.y + a * t.y) * n, (s.w.z + a * t.z) * n};
    }
    s.p = {s.p.x + s.v.x * dt, s.p.y + s.v.y * dt, s.p.z + s.v.z * dt};
    s.q = StSpin(s.q, {s.w.x * dt, s.w.y * dt, s.w.z * dt});
}
// What to ask the game for
static inline Vec3 StandAsk(const Stand& s, float dt) {
    const float k = 1 / (4500.f * dt);
    return {s.p.x + s.v.x * k, s.p.y + s.v.y * k, s.p.z + s.v.z * k};
}
static inline float StFade(float x, float from, float to) {
    x = (x - from) / (to - from);
    x = x < 0 ? 0 : x > 1 ? 1 : x;
    return x * x * (3 - 2 * x);
}
// 29, one that walks or stumbles: its game makes the sway itself
struct StandOwn {  // all zeros: off
    float share;   // how much of it is its own
    Vec3 off, turn;
};
static const float kOwnFar = 0.45f;  // m: further off than this it isn't the same walk; the host's place counts
static inline float StPull(float quick) { return quick <= 0 ? 0.f : quick < kStandQuick ? 1.f : 2.f; }
// own: where its own game wants the core; goal: the host's
static inline bool StandSway(StandOwn& o, const Stand& s, const Pose& own, const Pose& goal, bool moves, float quick, float dt, Pose* out) {
    Quat q = StNorm({own.qx, own.qy, own.qz, own.qw});
    Vec3 d = {goal.px - own.px, goal.py - own.py, goal.pz - own.pz}, t = StTurn(StNorm({goal.qx, goal.qy, goal.qz, goal.qw}), q);
    if (StLen(d) > kOwnFar) moves = false;
    if (!(o.share > 0)) {
        if (!moves) return false;
        o.off = d, o.turn = t;
    }
    const float a = 1 - expf(-StPull(quick) * dt);
    o.off = {o.off.x + (d.x - o.off.x) * a, o.off.y + (d.y - o.off.y) * a, o.off.z + (d.z - o.off.z) * a};
    o.turn = {o.turn.x + (t.x - o.turn.x) * a, o.turn.y + (t.y - o.turn.y) * a, o.turn.z + (t.z - o.turn.z) * a};
    o.share += moves ? 5 * dt : -5 * dt;
    if (!(o.share > 0)) {
        o.share = 0;
        return false;
    }
    if (o.share > 1) o.share = 1;
    const float k = o.share * o.share * (3 - 2 * o.share);
    Quat mine = StSpin(q, o.turn);
    Vec3 by = StTurn(mine, s.q);
    q = StSpin(s.q, {by.x * k, by.y * k, by.z * k});
    *out = {s.p.x + (own.px + o.off.x - s.p.x) * k, s.p.y + (own.py + o.off.y - s.p.y) * k, s.p.z + (own.pz + o.off.z - s.p.z) * k, q.x, q.y, q.z, q.w};
    return true;
}
// Another part: `want` is where it hangs on the core as the host's does
static inline bool StandPart(const Pose& at, const Pose& want, Vec3 along, float help, float dt, Vec3* v, Vec3* w) {
    if (!(help > 0)) return false;
    Vec3 d = {want.px - at.px, want.py - at.py, want.pz - at.pz}, t = StTurn({want.qx, want.qy, want.qz, want.qw}, {at.qx, at.qy, at.qz, at.qw});
    const float far = StLen(d), k = far > 1 ? 8 / far : 8.f, soft = help * kStandSoft * dt;
    *v = {v->x + (d.x * kStandSoft + 2 * (along.x - v->x)) * soft, v->y + (d.y * kStandSoft + 2 * (along.y - v->y)) * soft, v->z + (d.z * kStandSoft + 2 * (along.z - v->z)) * soft};
    *w = {w->x + (t.x * kStandSoft - 2 * w->x) * soft, w->y + (t.y * kStandSoft - 2 * w->y) * soft, w->z + (t.z * kStandSoft - 2 * w->z) * soft};
    const float most = help * (1 - expf(-60.f * dt)), a = most * StFade(far, kStandHelp, kStandFull), b = most * StFade(StLen(t), kStandTurn, kStandTurnFull);
    *v = {v->x + (d.x * k + along.x - v->x) * a, v->y + (d.y * k + along.y - v->y) * a, v->z + (d.z * k + along.z - v->z) * a};
    *w = {w->x + (t.x * 8 - w->x) * b, w->y + (t.y * 8 - w->y) * b, w->z + (t.z * 8 - w->z) * b};
    return true;
}
