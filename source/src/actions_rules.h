// The rules of actions.inc without any game call, so a test can run them alone (test/actions_test.cpp)
#pragma once
#include <cmath>
#include <cstdint>

struct ActState {
    bool hinge = false, locked = true;  // a break action (BreakActionHingePhysical): shut and latched?
    float angle = 0;                    // ...its hinge's angle (GetHingeAngle, what SaveState keeps)
    bool fb = false, fbOpen = false;    // a falling block (FallingBlock: the Martini-Henry's lever)
    float fbPos = 0;                    // ...its lever, 0 shut to 1 open (PositionNrm)
    bool fbReset = false;               // ...the round that's in was put in while it stood open: it isn't thrown out (ejectorReset)
    bool fbHand = false;                // ...its owner's own hand is on the lever (told, never set)
};
// What a BreachLoadingFirearm opens by (its breachLoadingType)
enum { BT_BREAK = 0, BT_DERRINGER = 1, BT_FALLING = 2, BT_TRAPDOOR = 3, BT_ROLLING = 4, BT_AIRGUN = 5, BT_LINEAR = 6 };
static inline bool OpensByHinge(int type) { return type == BT_BREAK || type == BT_DERRINGER; }
static inline bool OpensByLever(int type) { return type == BT_FALLING; }

static inline bool ActAtRest(const ActState& s) {
    return (!s.hinge || s.locked) && (!s.fb || (!s.fbOpen && s.fbPos < 0.01f));
}
static inline bool ActDiffers(const ActState& a, const ActState& b) {
    if (a.hinge != b.hinge || a.fb != b.fb) return true;
    if (a.hinge && (a.locked != b.locked || fabsf(a.angle - b.angle) > 0.5f)) return true;
    if (a.fb && (a.fbOpen != b.fbOpen || fabsf(a.fbPos - b.fbPos) > 0.01f || a.fbReset != b.fbReset || a.fbHand != b.fbHand)) return true;
    return false;
}
// Owner: whether to say it now
static inline bool ActDue(double now, double sent, double changed, bool differs, bool atRest) {
    double since = now - sent;
    if (differs) return since >= 1.0 / 30;
    if (!atRest) return since >= 0.25;
    if (now - changed < 1.5) return since >= 0.2;
    return since >= 3.0;
}
// Follower: what its copy has to do to be like the owner's
struct ActPlan { bool lock = false, unlock = false, angle = false, fb = false; };
static inline ActPlan ActPlanFor(const ActState& have, const ActState& want) {
    ActPlan p;
    if (have.hinge && want.hinge) {
        if (want.locked && !have.locked) p.lock = true;
        if (!want.locked && have.locked) p.unlock = true;
        if (!want.locked && fabsf(have.angle - want.angle) > 0.5f) p.angle = true;
    }
    if (have.fb && want.fb && (have.fbOpen != want.fbOpen || fabsf(have.fbPos - want.fbPos) > 0.005f || have.fbReset != want.fbReset)) p.fb = true;
    return p;
}

// ==== a part of the other one's gun worked by hand, and a pin on its way out ====
// One entry a hand, about 30 a second while it goes on, then a few times "let go" (H3J1)
enum { PK_LEVER = 1, PK_PIN = 2, PK_SLIDE = 3, PK_BOLT = 4, PK_TURN = 5, PK_GRIP = 6, PK_MAG = 7, PK_DEPTH = 8, PK_RAIL = 9 };  // what the hand is on
enum { PF_END = 1, PF_OUT = 2, PF_SHUT = 4, PF_SEATED = 8, PF_BEAM = 16 };  // (beam: taken with it, partturn.inc) let go; (a pin) it has begun to come out; (a lever) your hand has pushed it shut
#pragma pack(push, 1)
struct HandEntry {
    uint32_t id, epoch;   // the item it's on
    uint8_t kind, which;  // PK_..., and which one of them (a grenade's two pins)
    uint8_t hand, flags;  // 1 left, 2 right; PF_...
    float a[3];           // a lever: where the hand pulls it to, as the gun sees it
    float at[3];          // the hand on the part, as the part sees it
    int16_t rot[4];
};
#pragma pack(pop)

// The falling block's lever moved by a hand, a frame of it: as the game does it (FallingBlock.Update)
struct LeverCfg { float range = 90, resist = 0, ejectAt = 1, ejectResist = 0; bool loaded = false; };
struct LeverMove { bool opened = false, shut = false, eject = false; float speed = 0; };
// `off`: how many degrees the hand is ahead of the lever's end, about the lever's axis
static inline LeverMove LeverStep(ActState& s, float off, const LeverCfg& c) {
    LeverMove m;
    if (!std::isfinite(off) || fabsf(c.range) < 1.f) return m;
    float pull = c.range > 0 ? off : -off;  // more than 0: towards open
    if (!s.fbOpen) {
        if (pull > c.resist) s.fbOpen = m.opened = true;
        return m;
    }
    s.fbPos += off * 0.5f / c.range;
    if (c.loaded && !s.fbReset && s.fbPos > c.ejectAt) {
        if (pull >= c.ejectResist) {
            float k = pull * 0.0174533f - 0.2f;
            m.eject = s.fbReset = true, m.speed = (k < 0 ? 0 : k > 1 ? 1 : k) * 3.55f + 0.45f;
        } else s.fbPos = c.ejectAt;
    }
    if (s.fbPos < 0.5f * c.ejectAt) s.fbReset = false;
    if (pull < 0 && s.fbPos < 0.01f) s.fbPos = 0, s.fbOpen = false, m.shut = true;
    s.fbPos = s.fbPos < 0 ? 0 : s.fbPos > 1 ? 1 : s.fbPos;
    return m;
}
// The slide of the friend's gun in your hand, a frame of it
struct SlideSpring { float full = 0, idle = 0, k = 0; };  // metres, N/m
static inline float SpringForce(const SlideSpring& s, float in) {
    float c = in + s.full - s.idle;
    return s.k * (c < 0 ? 0 : c > s.full ? s.full : c);
}
struct SlideCfg {
    float len = 0.05f, kg = 0, scale = 1, end = 1;       // its way (m), its weight, the grab point's grabForceScale, where the handle ends
    bool main = false, buffer = false, pullsOnly = false;  // pullsOnly: a charging handle takes the bolt back, never forward
    float bufferLen = 0, friction = 0, stiction = 0;     // friction as the game has it: m/s2
    bool rubs = false;                                   // friction counts (a pump; or alwaysApplyFriction)
    SlideSpring mainSpring, bufferSpring;
};
struct SlideMove { float pos = 0, vel = 0; };  // 0 forward, 1 all the way back; a second
static inline bool SlideCfgOk(const SlideCfg& c) {
    return std::isfinite(c.len + c.kg + c.scale + c.end + c.bufferLen + c.friction + c.stiction + c.mainSpring.full + c.mainSpring.idle + c.mainSpring.k + c.bufferSpring.full + c.bufferSpring.idle + c.bufferSpring.k) &&
           c.len > 0.001f && c.kg > 0.001f && c.kg < 50 && c.scale > 0.01f && c.end > 0;
}
struct SlideHits { float run = 0, hit = 0; };  // what the gun gets of it (kick_rules.h): speed gained on the way; at a stop, less than 0 at the back
static inline void SlideStep(SlideMove& s, float want, float dt, const SlideCfg& c, SlideHits* hits = nullptr) {  // `want`: where the hand would have it
    if (!std::isfinite(want) || !(dt > 0)) return;
    if (dt > 0.05f) dt = 0.05f;
    int n = (int)(dt / 0.001f) + 1;  // the game steps finely too
    const float h = dt / n;
    for (int i = 0; i < n; i++) {
        const float was = s.vel, from = s.pos;
        float a = 0;
        if (!c.pullsOnly || want > s.pos) {
            float v = c.len * s.vel, damp = -25.f * v * c.scale, most = fabsf(v / h), f = 1800.f * (want - s.pos) * c.len * c.scale;
            f = c.kg * (f + (damp > most ? most : damp < -most ? -most : damp));
            const float cap = c.kg * 1000 < 250 ? c.kg * 1000 : 250;
            a = (f > cap ? cap : f < -cap ? -cap : f) / c.kg;
        }
        if (c.main) a -= SpringForce(c.mainSpring, s.pos * c.len) / c.kg;
        const float in = s.pos * c.len - (c.len - c.bufferLen);
        if (c.buffer && c.bufferLen > 0 && in > 0) a -= SpringForce(c.bufferSpring, in) / c.kg;
        if (c.rubs && fabsf(s.vel) * c.len < 1e-3f && fabsf(a) < c.stiction) a = 0;
        s.vel += a / c.len * h;
        if (c.rubs) {
            const float r = c.friction / c.len * h;
            s.vel = fabsf(s.vel) <= r ? 0 : s.vel - (s.vel > 0 ? r : -r);
        }
        s.pos += s.vel * h;
        if (hits) {
            const bool stops = (s.pos <= 0 && s.vel < 0) || (s.pos >= 1 && s.vel > 0);
            if (!stops) hits->run += s.vel - was;
            else if (from > 0 && from < 1) hits->hit -= s.vel;  // one that lies against it already doesn't hit it
        }
        if (s.pos <= 0) s.pos = 0, s.vel = s.vel < 0 ? 0 : s.vel;
        if (s.pos >= 1) s.pos = 1, s.vel = s.vel > 0 ? 0 : s.vel;
    }
}

// No hand on it: its springs alone
static inline bool SlideRuns(const SlideCfg& c) { return c.main && SlideCfgOk(c) && SpringForce(c.mainSpring, 0) / c.kg > 20; }
static inline void SlideFree(SlideMove& s, float dt, SlideCfg c, SlideHits* hits) { c.pullsOnly = true, SlideStep(s, -1, dt, c, hits); }

// The angle from `from` to `to` about `axis`, in degrees (Vector3.SignedAngle of what's across the axis)
static inline float TurnAbout(const float* axis, const float* from, const float* to) {
    float n = axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2], a[3], b[3];
    if (n < 1e-9f) return 0;
    float da = (from[0] * axis[0] + from[1] * axis[1] + from[2] * axis[2]) / n, db = (to[0] * axis[0] + to[1] * axis[1] + to[2] * axis[2]) / n;
    for (int i = 0; i < 3; i++) a[i] = from[i] - axis[i] * da, b[i] = to[i] - axis[i] * db;
    float c[3] = {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
    float y = (c[0] * axis[0] + c[1] * axis[1] + c[2] * axis[2]) / sqrtf(n), x = a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
    return fabsf(x) + fabsf(y) < 1e-9f ? 0 : atan2f(y, x) * 57.29578f;
}
// ...the same angle told in whole turns nearest to the last one
static inline float TurnOn(float angle, float last) { return angle + 360 * roundf((last - angle) / 360); }
// The friend works a part only while nobody else's hand is on it, and one hand of theirs at a time
struct PartSaid { int hand = 0; double at = -1e9; };
static inline bool PartHandTakes(const PartSaid& p, int hand, double now) { return !p.hand || p.hand == hand || now - p.at > 0.3; }
