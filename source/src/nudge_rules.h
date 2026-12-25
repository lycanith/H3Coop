// The rules of nudge.inc without any game call, so a test can run them alone (test/actions_test.cpp)
#pragma once
#include <cmath>
#include <cstdint>

static const float kNudgeNear = 0.25f, kNudgeFar = 0.40f;  // m: let loose within, held still again beyond (two limits: no flicker)
static const float kNudgeSoon = 0.15f;                     // s: ...or something fast of yours will be there by then
static const float kNudgeTouch = 0.05f;                    // m: this close counts as touching when it moves (a hand resting on it bumps only once)
static const float kNudgeMoved = 0.01f, kNudgeTurned = 0.09f, kNudgeSpeed = 0.1f;  // m, rad (5 degrees), m/s: it really was moved
static const float kNudgeDrift = 0.02f, kNudgeDriftTurn = 0.17f;                  // m, rad: moved by nobody: back
static const double kNudgeRest = 0.3;                      // s: the friend's lies still for so long first
static const double kNudgeAgain = 0.4;                     // s: after it changed owner, before a touch may take it (a grab always may)
static const double kNudgeWait = 3.0;                      // s: after it moved by itself
static const double kNudgeLong = 20.0;                     // s: loose for that long untaken: held still once, on the friend's place

enum { NU_NOTHING = 0, NU_FREE, NU_HOLD, NU_TAKE };
struct Nudge {
    bool free = false;
    double since = 0, touchedAt = -1e9, farSince = 0, againAt = 0;
};
struct NudgeIn {
    double now = 0;
    bool may = false;       // nothing speaks against it (NudgeWhyNot)
    bool still = false;     // the friend's has been lying still
    float reach = 1e9f;     // m from the nearest hand, held thing or body of yours
    float soon = 1e9f;      // s until the fastest of them is there
    float pushing = 0;      // m/s: how fast the nearest one goes
    float off = 0, turn = 0, speed = 0;  // how far ours is from where the friend has it (m, rad); how fast it goes
    bool touched = false;   // something of yours bumped into it since the last look
};
static inline int NudgeStep(Nudge& s, const NudgeIn& i) {
    if (!s.free) {
        if (!i.may || !i.still || i.now < s.againAt || i.off > kNudgeMoved * 0.5f || i.turn > kNudgeTurned * 0.5f) return NU_NOTHING;
        if (!(i.reach < kNudgeNear || i.soon < kNudgeSoon)) return NU_NOTHING;
        s.free = true, s.since = i.now, s.touchedAt = i.touched ? i.now : -1e9, s.farSince = 0;
        return NU_FREE;
    }
    if (!i.may || !i.still) return s.free = false, NU_HOLD;  // the friend took it, or theirs moves
    if (i.touched || (i.reach < kNudgeTouch && i.pushing > 0.05f) || (i.now - s.touchedAt < 0.5 && i.reach < 0.15f)) s.touchedAt = i.now;
    bool byYou = i.now - s.touchedAt < 0.5;
    if (byYou && (i.off > kNudgeMoved || i.turn > kNudgeTurned || i.speed > kNudgeSpeed)) return s.free = false, NU_TAKE;
    if (!byYou && (i.off > kNudgeDrift || i.turn > kNudgeDriftTurn)) return s.free = false, s.againAt = i.now + kNudgeWait, NU_HOLD;
    bool far = i.reach > kNudgeFar && i.soon > 2 * kNudgeSoon;
    if (!far) s.farSince = 0;
    else if (!s.farSince) s.farSince = i.now;
    if ((far && i.now - s.farSince > 0.3) || i.now - s.since > kNudgeLong) return s.free = false, NU_HOLD;
    return NU_NOTHING;
}
// It changed owner (either way)
static inline void NudgeOwner(Nudge& s, double now) { s = Nudge(), s.againAt = now + kNudgeAgain; }
