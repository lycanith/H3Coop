// The round on a slide or bolt that YOUR hand moves on a friend's gun: where it is, when it's thrown, when the next one comes
#pragma once
enum { RR_NONE, RR_SHUT, RR_ON, RR_FEED, RR_LIES };  // no round; in the chamber; on the slide; the next one, on its way out of the magazine
// in the chamber of an open gun (put in by hand, or left there): the slide doesn't have it
struct RackGun {
    bool spring = false, bolt = false;  // the ejector pushes all the time, and it goes once it's clear of the port; a bolt action
    float ejectAt = 0.8f;               // fixed: where it's hit out; spring: where the port begins...
    float longer = 0;                   // ...and how much of the way the round is long
    float feedAt = 0.6f;                // going forward, here the next one is taken
    Vec3 dir = {1, 0.5f, 0}, spin = {0, 0, 0};
    float by = 1, least = 1;            // fixed: how hard for each m/s of the slide, and what it counts as at least
    float len = 0.05f;
};
struct RackRound { int st = RR_NONE; bool held = false; float was = 0; };
struct RackDid { bool threw = false, fed = false, shut = false; float at = 0; };
static inline float RackEject(const RackGun& g) { return fminf(g.spring ? g.ejectAt + g.longer : g.ejectAt, 0.98f); }
static inline RackDid RackRoundStep(RackRound& r, const RackGun& g, float p, bool next) {
    RackDid d;
    const float was = r.was, eject = RackEject(g);
    r.was = p;
    if (r.st == RR_SHUT && p > 0.03f) r.st = RR_ON, r.held = true;
    if (r.st == RR_LIES) {
        if (p < 0.02f) r.st = RR_SHUT, d.shut = true;
        return d;
    }
    if (r.st == RR_FEED && p < 0.5f * g.feedAt) r.held = true;
    if ((r.st == RR_ON || (r.st == RR_FEED && r.held)) && p >= eject && (g.spring || was < eject)) return r.st = RR_NONE, r.held = false, d.threw = true, d.at = eject, d;
    if (r.st == RR_NONE && next && was > g.feedAt && p <= g.feedAt) r.st = RR_FEED, r.held = p < 0.5f * g.feedAt, d.fed = true;
    if (r.st != RR_NONE && r.st != RR_SHUT && p < 0.02f) r.st = RR_SHUT, r.held = false, d.shut = true;
    return d;
}
// Thrown at once as YOUR hand passes the place is right for a quick pull: theirs passes it too, a moment later
static inline float RackSeen(const RackGun& g, const RackRound& r, float p, float theirs, float speed) {
    const float eject = RackEject(g);
    const bool waits = theirs >= 0 && speed < 0.12f && theirs < eject && p >= eject && (r.st == RR_ON || r.st == RR_FEED || r.st == RR_SHUT);
    return waits ? eject - 0.002f : p;
}
// How it's thrown, as the gun sees it (a bolt action's: as the round does): m/s and radians/s
static inline void RackThrow(const RackGun& g, float speed, Vec3* v, Vec3* turn) {
    const float s = std::isfinite(speed) ? fmaxf(0.f, fminf(speed, 8.f)) : 0.f;
    if (g.bolt) *v = g.dir, *turn = g.spin;
    else if (g.spring) *v = {g.dir.x, g.dir.y, g.dir.z - s * g.by}, *turn = {g.spin.x * 6.2832f, g.spin.y * 6.2832f, g.spin.z * 6.2832f};
    else {
        const float k = fmaxf(s, g.least);
        *v = {g.dir.x * k * g.by, g.dir.y * k * g.by, g.dir.z * k * g.by}, *turn = {g.spin.x * k * 6.2832f, g.spin.y * k * 6.2832f, g.spin.z * k * 6.2832f};
    }
    const float l = sqrtf(v->x * v->x + v->y * v->y + v->z * v->z), t = sqrtf(turn->x * turn->x + turn->y * turn->y + turn->z * turn->z);
    if (!std::isfinite(l) || l > 15) { const float k = std::isfinite(l) ? 15 / l : 0; *v = k > 0 ? Vec3{v->x * k, v->y * k, v->z * k} : Vec3{0, 0, 0}; }
    if (!std::isfinite(t) || t > 200) *turn = {0, 0, 0};
}
// How far the slide has carried it (of the whole way), and for the next one how much it's still where the magazine had it
static inline float RackAway(const RackRound& r, const RackGun& g, float p) {
    if (r.st != RR_FEED) return 0;
    const float f = g.feedAt > 0.05f ? fmaxf(0.f, fminf(1.f, p / g.feedAt)) : 0.f;
    return f * f * (3 - 2 * f);
}
