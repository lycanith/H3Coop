// 120, 122: two games, two players, a thing in a hand of each
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <deque>
#include <functional>
#include <random>
struct Vec3 { float x, y, z; };
struct Quat { float x, y, z, w; };
struct Pose { float px, py, pz, qx, qy, qz, qw; };
#include <cmath>
static Quat QMul(Quat a, Quat b) {
    return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
            a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}
static Quat QInv(Quat q) { return {-q.x, -q.y, -q.z, q.w}; }
static Vec3 QRot(Quat q, Vec3 v) {
    Vec3 u = {q.x, q.y, q.z}, t = {2.f * (u.y * v.z - u.z * v.y), 2.f * (u.z * v.x - u.x * v.z), 2.f * (u.x * v.y - u.y * v.x)};
    return {v.x + q.w * t.x + (u.y * t.z - u.z * t.y), v.y + q.w * t.y + (u.z * t.x - u.x * t.z), v.z + q.w * t.z + (u.x * t.y - u.y * t.x)};
}
#define TEST_SWITCH(name) (getenv(name) != nullptr)  // as in h3coop.cpp, which isn't part of this one
#include "../src/held_rules.h"
#include "../src/hold_rules.h"
#include "../src/body_rules.h"
#include "../src/loose_rules.h"
#include "../src/kick_rules.h"
#include "../src/actions_rules.h"
static Pose Lerp(const Pose& a, const Pose& b, float t) { return HrBetween(a, b, t); }
static Pose PoseMul(const Pose& a, const Pose& b) { Vec3 p = HrAt(a, {b.px, b.py, b.pz}); Quat q = QMul({a.qx, a.qy, a.qz, a.qw}, {b.qx, b.qy, b.qz, b.qw}); return {p.x, p.y, p.z, q.x, q.y, q.z, q.w}; }
static Pose PoseRel(const Pose& a, const Pose& b) { Quat i = QInv({a.qx, a.qy, a.qz, a.qw}); Vec3 p = QRot(i, {b.px - a.px, b.py - a.py, b.pz - a.pz}); Quat q = QMul(i, {b.qx, b.qy, b.qz, b.qw}); return {p.x, p.y, p.z, q.x, q.y, q.z, q.w}; }
struct MethodInfo {}; struct Il2CppClass {};
static Il2CppClass* FindClass(const char*, const char*) { return nullptr; }
static const MethodInfo* FindMethod(Il2CppClass*, const char*, int) { return nullptr; }
static void* MethodPtr(const MethodInfo*) { return nullptr; }
struct Config { enum { OFF, HOST, JOIN } mode = HOST; };
static Config g_cfg;
#include "../src/players.inc"
#include "../src/ghosttrack.inc"

static int g_fails = 0;
static void Check(int nr, bool ok, const char* what) { printf("  %d: %-88s %s\n", nr, what, ok ? "OK" : "FAIL"); g_fails += !ok; }
static Pose At(float x, float y = 0, float a = 0) { return {x, y, 0, 0, 0, sinf(a / 2), cosf(a / 2)}; }
static float Far(const Pose& a, const Pose& b) { return HrLen({a.px - b.px, a.py - b.py, a.pz - b.pz}); }

struct Thing {
    Pose p = At(0), before = At(0), drawn = At(0);
    Vec3 v = {0, 0, 0}, w = {0, 0, 0};
    float mass = 1, r = 0.05f;
    bool still = false;  // held still, put from place to place (before)
};
struct Packet { double due, at; Pose hand, second, main; HeldAt s[kHeldSaid]; int n; Pose glove[2], on[2]; double seen; bool from, steers; };
static const bool kEven = !getenv("HANDEVEN_OFF");
typedef std::function<Pose(double)> Hand;
struct Game {
    float hz, step; double frameAt = 0, stepAt = 0, clock0;
    Thing mine, theirs;
    Hand hand;                    // where this player's hand wants their thing
    float resp = 1, wall = 1e9f;  // their own thing stops at x = wall, here only
    HeldBody body; HeldTrack held; FriendTrack track;
    std::deque<Packet> in;
    std::vector<HeldAt> said; HeldAt latest = {}; Pose lastWant = At(0); double lastSent = 0; float theirStep = 1 / 90.f;
    Pose oldRel = At(0); HoldSteady steady; Pose ghost = At(0);
    int puts = 0;
    Pose ghost2 = At(0); struct Was { double first; Pose second; Vec3 main; float share; }; std::deque<Was> mineWas; double onNow = 0;
    Pose glove[2], gloveStep[2], on[2], heard[2]; HandRing ring[2]; FriendTrack gloves; bool drawnOnce = false;  // the hands on it
    PullWatch watch; bool steers = true; PullGoes goes; float share = 0; Pose toldMain = At(0);
    double seenNow = -1, seenLast = -1, seen = -1, seenOf = 0;  // B's hand as a real one there: 1890
};
static const Vec3 kMain = {0, 0, 0}, kFront = {0.4f, 0, 0};
struct Result { std::vector<double> t[2]; std::vector<Pose> own[2], copy[2], ghost[2]; int puts = 0; std::vector<Pose> onIt[2], track[2]; std::vector<double> play; };  // [game]: as drawn in its own pictures

static float g_ease = 10;  // m/s: how fast two things that are in one another are parted (Rigidbody.maxDepenetrationVelocity)
static void Contact(Thing& a, Thing& b, float dt) {
    Vec3 d = {b.p.px - a.p.px, b.p.py - a.p.py, b.p.pz - a.p.pz};
    float l = HrLen(d), gap = l - a.r - b.r;
    if (l < 1e-5f) return;
    Vec3 n = HrAdd({0, 0, 0}, d, 1 / l), rel = HrAdd(b.v, a.v, -1.f);
    float vn = rel.x * n.x + rel.y * n.y + rel.z * n.z, need = -gap / dt;  // what would part them in this step
    if (need > g_ease) need = g_ease;
    if (vn >= need) return;
    float ia = a.still ? 0 : 1 / a.mass, ib = b.still ? 0 : 1 / b.mass, j = (need - vn) / (ia + ib);
    a.v = HrAdd(a.v, n, -j * ia), b.v = HrAdd(b.v, n, j * ib);
}
static void Move(Thing& t, float dt) {
    t.before = t.p;
    if (t.still) return;
    t.p.px += t.v.x * dt, t.p.py += t.v.y * dt, t.p.pz += t.v.z * dt;
    HrTurnBy(t.p, HrAdd({0, 0, 0}, t.w, dt));
}
struct Setup { bool before = false; float loss = 0.02f; Hand hand[2]; float mass[2] = {1, 1}, resp[2] = {1, 1}, wall = 1e9f; double hitch = -1, secs = 6; bool apart = false;
    Hand second; double on = 1e9, offAt = 1e9; float aim = 1; bool old2 = false; bool puppet = false, ahead = true;
    double way = 0.06, uneven = 0.03; bool follow = false, from = !getenv("PULLFROM_OFF"), deaf = false, sure = !getenv("PULLSURE_OFF"), goes = !getenv("PULLGOES_OFF"); };
// Where the hands really are on the thing: the fingers slip a little, a few mm
static Pose Grip(int h, double t) { return {h ? 0.4f : 0.05f, 0.03f + 0.003f * sinf(4.f * (float)t + h), 0, 0, 0, sinf(0.02f * sinf(3.f * (float)t)), cosf(0.02f * sinf(3.f * (float)t))}; }
// The game's own two hands on a gun, in short: the line from the main grip to the front goes to where the second hand is
static Pose GameAims(const Pose& t, const Pose& w, float on) {
    const Vec3 m = HrAt(t, kMain), u = HrAdd(HrAt(t, kFront), m, -1.f), n = HrAdd(HrAt(w, kFront), m, -1.f);
    const Vec3 x = {u.y * n.z - u.z * n.y, u.z * n.x - u.x * n.z, u.x * n.y - u.y * n.x}; const float l = HrLen(x);
    Pose r = t; if (l > 1e-7f) HrTurnAbout(r, m, HrAdd({0, 0, 0}, x, atan2f(l, u.x * n.x + u.y * n.y + u.z * n.z) * on / l));
    return r;
}
static Result Play(const Setup& s, int seed) {
    std::mt19937 rnd(seed);
    auto u = [&] { return rnd() % 10000 / 10000.0; };
    Game g[2];
    g[0].hz = 90, g[1].hz = 144;
    for (int i = 0; i < 2; i++) {
        g[i].step = 1 / g[i].hz, g[i].clock0 = 100 * i + 3, g[i].hand = s.hand[i], g[i].resp = s.resp[i];
        g[i].mine.mass = s.mass[i], g[i].theirs.mass = s.mass[1 - i], g[i].theirs.still = s.before;
        g[i].mine.p = g[i].mine.before = s.hand[i](0), g[i].theirs.p = g[i].theirs.before = s.hand[1 - i](0);
        g[i].theirStep = 1 / g[1 - i].hz, g[i].lastWant = s.hand[i](0);
    }
    g[0].wall = s.wall;
    // where B sees A's main grip in this picture; and B's hand: `follow`: it goes along with the gun it sees, as a hand does
    auto shownMain = [&](Game& b) { return b.held.n && b.track.pace >= 0 ? HrAt(HeldLook(b.held, b.track.play).want, kMain) : Vec3{0, 0, 0}; };
    auto second = [&](Game& b, double t) { return s.follow ? PullOnto(s.second(t), shownMain(b)) : s.second(t); };
    Result r;
    double next[2] = {0.001, 0.004};
    while (true) {
        int i = next[0] <= next[1] ? 0 : 1;
        double now = next[i];
        if (now > s.secs) break;
        Game &me = g[i], &him = g[1 - i];
        next[i] = now + me.step * (1 + (u() - 0.5) * 0.06);
        if (i == 0 && s.hitch > 0 && now < s.hitch && next[i] >= s.hitch) next[i] += 0.1;
        double wasFrame = me.frameAt;
        me.frameAt = now;
        // the steps of this frame (Unity: before Update)
        for (; me.stepAt + me.step <= now; me.stepAt += me.step) {
            if (now - me.stepAt > 0.12) me.stepAt = now - 0.1;
            Pose hand = me.hand(wasFrame);
            if (i == 0 && s.puppet && me.track.n > 1) {  // B's hand is a real one here: A's game turns the gun after it, itself
                double ahead = me.stepAt - wasFrame; ahead = ahead < -0.05 ? -0.05 : ahead > 0.1 ? 0.1 : ahead;
                Pose g[3]; TrackLook(me.track, me.track.play + ahead + me.step, g);
                const double th = me.track.play - him.clock0;
                me.onNow += (th > s.on && th < s.offAt ? 1 : -1) * me.step / 0.1, me.onNow = me.onNow < 0 ? 0 : me.onNow > 1 ? 1 : me.onNow;
                if (s.from) g[1] = PullLay(g[1], HrAt(g[2], {0, 0, 0}), PullToldShare(g[2]), HrAt(hand, kMain));  // told from the main grip as B saw it: laid onto where that is now
                const Pose alone = hand;
                if (!s.deaf) hand = GameAims(hand, g[1], (float)me.onNow);
                if (me.onNow > 0) PullLook(me.watch, HrAdd(HrAt(g[1], kFront), HrAt(alone, kMain), -1.f), HrAdd(HrAt(hand, kFront), HrAt(hand, kMain), -1.f), me.step);
                me.seenLast = me.seenNow, me.seenNow = me.track.play + ahead + me.step - him.clock0;
            }
            Thing& m = me.mine;
            HeldAt t = {0, hand, hand, {0, 0, 0}, false};
            // what the other game is told: worked out from the step before, as heldforce.inc does
            HeldBody none;
            Pose x0 = m.p;
            HeldPull own = HeldForce(none, m.p, m.v, m.w, t, t, me.resp, me.step, kHeldMost, me.step);
            if (own.put) m.p = own.at, own.v = own.w = {0, 0, 0};
            m.v = own.v, m.w = own.w;
            if (i == 0 && s.second && !s.old2 && (!s.puppet || (s.sure && me.watch.deaf)) && me.track.n > 1) {  // B's hand, as heard here, pulls at it too
                const double th = me.track.play - him.clock0;
                if (!s.puppet) me.onNow += (th > s.on && th < s.offAt ? 1 : -1) * me.step / 0.1;
                me.onNow = me.onNow < 0 ? 0 : me.onNow > 1 ? 1 : me.onNow;
                HeldPull add = HeldSharePull(hand, HeldShare(hand, s.from ? PullLay(me.ghost2, HrAt(me.toldMain, {0, 0, 0}), PullToldShare(me.toldMain), HrAt(hand, kMain)) : me.ghost2, kMain, kFront, s.aim, (float)me.onNow), me.resp, me.step);
                m.v = HrAdd(m.v, add.v), m.w = HrAdd(m.w, add.w);
            }
            me.latest = {me.clock0 + me.stepAt, me.lastWant, x0, {0, 0, 0}, false};
            if (me.said.empty() || me.latest.t - me.said.back().t > 0.0155) me.said.push_back(me.latest);
            if (me.drawnOnce) for (int h = 0; h < 2; h++) {  // 0.45: the wish of this step, and the glove as it was read in the last one
                if (!kEven) me.on[h] = PoseRel(me.latest.want, me.gloveStep[h]);
                me.gloveStep[h] = me.glove[h];
            }
            me.lastWant = own.put ? hand : HeldWant(x0, own.v, own.w, {0, 0, 0}, me.step, me.resp);
            Thing& c = me.theirs;
            if (!s.before && me.held.n > 1 && me.track.pace >= 0) {
                double ahead = me.stepAt - wasFrame, at = me.track.play + (ahead < -0.05 ? -0.05 : ahead > 0.1 ? 0.1 : ahead);
                static const bool smooth = !getenv("HELDSMOOTH_OFF"); HeldAt want = smooth ? HeldEven(me.held, at + me.step) : HeldLook(me.held, at + me.step), then = smooth ? HeldEven(me.held, at) : HeldLook(me.held, at);
                float quiet = 1;
                if (i == 1 && s.second && !s.old2) {  // your own hand on their thing: at once
                    me.onNow += (now > s.on && now < s.offAt ? 1 : -1) * me.step / 0.1;
                    me.onNow = me.onNow < 0 ? 0 : me.onNow > 1 ? 1 : me.onNow;
                    const Pose w = second(me, wasFrame); const Vec3 sm = shownMain(me); const float sh = s.from ? me.share : 0;
                    me.mineWas.push_back({now, w, sm, sh}); const Pose rel = PullLay(w, sm, sh, {0, 0, 0});
                    while (me.mineWas.front().first < now - 0.7) me.mineWas.pop_front();
                    float gone = 0;
                    for (auto& q : me.mineWas) if (q.first >= now - 0.3) { const Pose z = PullLay(q.second, q.main, q.share, {0, 0, 0}); gone = fmaxf(gone, fmaxf(Far(z, rel), 0.3f * HrLen(HrTurn(z, rel)))); }
                    if (me.onNow > 0) quiet = gone < 0.01f && me.onNow >= 1 ? 1 : 0;
                    auto was = [&](double t, Vec3 pm) { auto L = [&](const Game::Was& a) { return PullLay(a.second, a.main, a.share, pm); }; size_t q = me.mineWas.size() - 1; while (q > 0 && me.mineWas[q].first > t) q--; return q + 1 < me.mineWas.size() ? HrBetween(L(me.mineWas[q]), L(me.mineWas[q + 1]), (float)fmax(0, (t - me.mineWas[q].first) / (me.mineWas[q + 1].first - me.mineWas[q].first))) : L(me.mineWas[q]); };
                    if (s.puppet && me.steers) { if (s.ahead && me.seen >= 0) for (auto* q : {&want, &then}) { const Vec3 pm = HrAt(q->want, kMain); const Pose u = was(me.seen + (at + (q == &want ? me.step : 0) - me.seenOf), pm); q->want = HeldAhead(q->want, HrAt(u, kFront), HrAt(PullLay(w, sm, sh, pm), kFront), kMain, (float)me.onNow); } }
                    else want.want = HeldShare(want.want, PullLay(w, sm, sh, HrAt(want.want, kMain)), kMain, kFront, s.aim, (float)me.onNow), then.want = HeldShare(then.want, PullLay(w, sm, sh, HrAt(then.want, kMain)), kMain, kFront, s.aim, (float)me.onNow);
                }
                HeldPull p = HeldForce(me.body, c.p, c.v, c.w, want, then, him.resp, me.theirStep, kHeldMost, me.step, quiet);
                if (p.put) c.p = p.at, me.puts++;
                c.v = p.v, c.w = p.w;
            }
            if (!s.apart) Contact(m, c, me.step);
            if (m.p.px + m.v.x * me.step > me.wall) m.v.x = (me.wall - m.p.px) / me.step;
            Move(m, me.step), Move(c, me.step);
        }
        // Update: packets, clocks
        while (!me.in.empty() && me.in.front().due <= now) {
            Packet k = me.in.front(); me.in.pop_front();
            const Pose p[3] = {k.hand, k.second, k.main};
            TrackHear(me.track, k.at, p, now + me.clock0 * 7);
            HeldHear(me.held, k.s, k.n, me.track.pace >= 0 ? me.track.play : -1);
            const Pose gl[3] = {k.glove[0], k.glove[0], k.glove[1]};
            TrackHear(me.gloves, k.at, gl, now + me.clock0 * 7);
            for (int h = 0; h < 2; h++) me.heard[h] = k.on[h], RingHear(me.ring[h], k.s[k.n - 1].t, k.on[h]);
            me.steers = k.steers, me.seen = k.seen, me.seenOf = k.s[k.n - 1].t;
        }
        TrackPlay(me.track, now + me.clock0 * 7), TrackPlay(me.gloves, now + me.clock0 * 7);
        if (kEven && me.drawnOnce) for (int h = 0; h < 2; h++) me.on[h] = PoseRel(me.mine.drawn, me.glove[h]);  // both still as in the last picture
        if (me.track.n > 1) { Pose p[3]; TrackLook(me.track, me.track.play, p); me.ghost = p[0], me.ghost2 = p[1], me.toldMain = p[2]; }
        if (i == 1 && s.second && now > s.on) me.share = !s.goes ? 1 : PullShare(me.goes, HrAt(second(me, now), kFront), shownMain(me), (float)(now - wasFrame));
        if (s.before && me.track.n > 1) {
            me.theirs.before = me.theirs.p, me.theirs.p = me.ghost;
        }
        if (TellDue(now, me.step, me.lastSent)) {
            Packet k; k.due = now + fmax(0, s.way + (u() - 0.5) * s.uneven), k.from = s.from, k.steers = !(s.sure && me.watch.deaf), k.seen = me.seenLast, k.at = me.clock0 + now, k.hand = me.hand(now), k.second = i != 1 || !s.second ? k.hand : second(me, now), k.main = k.hand, k.n = 0; if (i == 1 && s.second && s.from) { const Vec3 sm = shownMain(me); k.main = PullTold(At(0), {0, 0, 0}, me.share), k.main.px = sm.x, k.main.py = sm.y, k.main.pz = sm.z; } for (int h = 0; h < 2; h++) k.glove[h] = me.glove[h], k.on[h] = me.on[h];
            const size_t old = kHeldSaid - 1;
            for (size_t q = me.said.size() > old ? me.said.size() - old : 0; q < me.said.size(); q++) k.s[k.n++] = me.said[q];
            if (me.latest.t > k.s[k.n - 1].t) k.s[k.n++] = me.latest;
            if (u() >= s.loss) { auto at = him.in.end(); while (at != him.in.begin() && (at - 1)->due > k.due) --at; him.in.insert(at, k); }
        }
        // what's drawn: between the last two steps
        for (Thing* t : {&me.mine, &me.theirs}) t->drawn = t->still ? t->p : HrBetween(t->before, t->p, (float)((now - me.stepAt) / me.step));
        for (int h = 0; h < 2; h++) me.glove[h] = PoseMul(me.mine.drawn, Grip(h, now));  // LateUpdate: the glove on the thing as drawn
        if (!me.drawnOnce) for (int h = 0; h < 2; h++) me.gloveStep[h] = me.glove[h], me.on[h] = Grip(h, now);
        me.drawnOnce = true;
        if (i == 1) {
            Pose g3[3] = {At(0), At(0), At(0)}; if (me.gloves.n > 1) TrackLook(me.gloves, me.gloves.play, g3);
            for (int h = 0; h < 2; h++) r.onIt[h].push_back(PoseMul(me.theirs.drawn, !me.ring[h].n ? Grip(h, 0) : kEven ? RingLook(me.ring[h], me.track.play) : me.heard[h])), r.track[h].push_back(g3[1 + h]);
            r.play.push_back(me.track.play - him.clock0);
        }
        r.t[i].push_back(now), r.own[i].push_back(me.mine.drawn), r.copy[i].push_back(me.theirs.drawn), r.ghost[i].push_back(me.ghost);
    }
    r.puts = g[0].puts + g[1].puts;
    return r;
}
// How a copy goes along with the real one: the lag that fits best, how far off then, and its shaking
struct Seen { double lag, off, worst, shake, hand; };
static Pose Then(const Result& r, int game, double t) {  // the real one, as its own player saw it at that moment
    const auto& at = r.t[game];
    size_t i = std::lower_bound(at.begin(), at.end(), t) - at.begin();
    if (i < 1) i = 1;
    if (i >= at.size()) i = at.size() - 1;
    return HrBetween(r.own[game][i - 1], r.own[game][i], (float)((t - at[i - 1]) / (at[i] - at[i - 1])));
}
static Seen Look(const Result& r, int game, double from, double to) {
    const auto &c = r.copy[game], &h = r.ghost[game]; const auto& t = r.t[game];
    Seen best = {0, 1e9, 0, 0, 0};
    for (int lag = 0; lag < 100; lag++) {
        double sum = 0, worst = 0; int n = 0;
        for (size_t i = 0; i < c.size(); i++) if (t[i] > from && t[i] < to) { double d = Far(c[i], Then(r, 1 - game, t[i] - lag * 0.002)) * 1000; sum += d * d, n++; if (d > worst) worst = d; }
        double off = sqrt(sum / n);
        if (off < best.off) best.off = off, best.lag = lag * 2, best.worst = worst;
    }
    double a = 0, g = 0; int n = 0;
    for (size_t i = 2; i < c.size(); i++) if (t[i] > from && t[i] < to) {
        Vec3 e[3];
        for (int q = 0; q < 3; q++) { Pose o = Then(r, 1 - game, t[i - q] - best.lag / 1000); e[q] = {c[i - q].px - o.px, c[i - q].py - o.py, 0}; }
        a += HrLen({e[0].x - 2 * e[1].x + e[2].x, e[0].y - 2 * e[1].y + e[2].y, 0}) * 1000, n++, g += Far(c[i], h[i]) * 1000;
    }
    best.shake = a / n, best.hand = g / n;
    return best;
}
// How much more the fingertips' speed changes from picture to picture than the real ones' (mm)
static double Uneven(const Result& r, const std::vector<Pose>& seen, int h, double from, double to) {
    auto real = [&](double t) { return HrAt(PoseMul(Then(r, 0, t), Grip(h, t)), {0.1f, 0, 0}); };
    double sum = 0; int n = 0;
    for (size_t i = 2; i < seen.size(); i++) if (r.t[1][i] > from && r.t[1][i] < to) {
        Vec3 e[3];
        for (int q = 0; q < 3; q++) e[q] = HrAdd(HrAt(seen[i - q], {0.1f, 0, 0}), real(r.play[i - q]), -1.f);
        sum += HrLen({e[0].x - 2 * e[1].x + e[2].x, e[0].y - 2 * e[1].y + e[2].y, 0}) * 1000, n++;
    }
    return sum / n;
}
static double Mean(const Result& r, int game, bool own, double from, double to) { const auto& p = own ? r.own[game] : r.copy[game]; double s = 0; int n = 0; for (size_t i = 0; i < p.size(); i++) if (r.t[game][i] > from && r.t[game][i] < to) s += p[i].px, n++; return s / n * 1000; }
static double Spread(const Result& r, int game, bool own, double from, double to) { const auto& p = own ? r.own[game] : r.copy[game]; double a = 1e9, b = -1e9; for (size_t i = 0; i < p.size(); i++) if (r.t[game][i] > from && r.t[game][i] < to) a = fmin(a, p[i].px), b = fmax(b, p[i].px); return (b - a) * 1000; }

#include "loose.inc"
#include "fallen.inc"
#define CHOICE_RULES
#include "choice.inc"  // L1, by choice
// ==== 3285 to 3292: the shove of a racked slide (kick_rules.h) ====
// game does the same with your hand `way` s later, in its own steps, a little differently
struct Racking { float peak = 0, path = 0, first = -1, after = 0, rest = 0, turned = 0, shot = 0; };
static Racking Rack(float quick, double way, bool here, bool told, int stays = 0) {  // stays 1: it's locked there; 2: caught at the back there; 3: they fire a moment later
    SlideCfg c; c.kg = 0.3f, c.len = 0.05f, c.main = true, c.mainSpring.full = 0.06f, c.mainSpring.idle = 0.052f, c.mainSpring.k = 700;
    KickGun mine, his; mine.own = his.own = 1.1f, mine.pivot = his.pivot = {0, 0.02f, 0.02f}, mine.turns = 0.004f, his.turns = 0.005f;
    const Vec3 at = {0, 0.05f, 0.03f};
    auto hand = [&](double t) { return t < 0.5 ? 0.f : fminf(1.4f, (float)(t - 0.5) / quick); };
    const double off = 0.5 + quick * 1.4 + 0.05;
    SlideMove a, b; KickState there; RackKick k; std::deque<std::pair<double, KickState>> coming; KickState theirs; Racking r; float last = 0; double tb = 0;
    bool caught = false, fired = false;
    for (double t = 0; t < 3; t += 1 / 90.0) {
        // their game, 72 pictures a second, with your hand of a while ago
        for (; tb < t; tb += 1 / 72.0) {
            const double then = tb - way - 0.012; SlideHits h;
            if (stays == 1) {} else if (then < off) SlideStep(b, hand(then), 1 / 72.f, c, &h);
            else if (stays == 2 && b.pos > 0.9f) caught = true;
            else if (!caught) SlideFree(b, 1 / 72.f, c, &h);
            if (stays == 3 && !fired && tb > 1.0) fired = true, KickPush(there, his, {0, 0.05f, 0.1f}, {0, 0, -4});
            KickPush(there, his, at, {0, 0, c.kg * c.len * (h.run + h.hit)}), KickStep(there, his, 1 / 72.f);
            coming.push_back({tb + way, there});
        }
        while (!coming.empty() && coming.front().first <= t) theirs = coming.front().second, coming.pop_front();
        // yours
        SlideHits h;
        if (t < off) SlideStep(a, hand(t), 1 / 90.f, c, &h); else SlideFree(a, 1 / 90.f, c, &h);
        if (here && h.run) KickAdd(k, mine, t, at, {0, 0, c.kg * c.len * h.run});
        if (here && h.hit) KickAdd(k, mine, t, at, {0, 0, c.kg * c.len * h.hit});
        KickRun(k, mine, t, 1 / 90.f);
        // their gun stands at 0 but for the recoil: what's told of it is that, on the gun itself
        const Pose base = At(0), sent = KickedBy(base, his, theirs.x, theirs.r);
        const Pose p = KickSwap(sent, told ? HrAdd({0, 0, 0}, {sent.px, sent.py, sent.pz}, 1.f) : Vec3{0, 0, 0}, told ? HrTurn(base, sent) : Vec3{0, 0, 0}, k, mine);
        const float x = HrAt(p, {0, 0.05f, 0}).z;  // the back sight
        if (t > 1.0 + way) r.shot = fmaxf(r.shot, HrLen(HrTurn(base, p)));
        if (r.first < 0 && fabsf(x) > 0.0003f) r.first = (float)(t - 0.5);
        if (t < off + way) r.peak = fmaxf(r.peak, fabsf(x)); else r.after = fmaxf(r.after, fabsf(x));
        r.path += fabsf(x - last), last = x, r.rest = fabsf(x), r.turned = fmaxf(r.turned, HrLen(k.now.r));
    }
    return r;
}
static void RackTests() {
    const double way = 0.106;
    const Racking slow = Rack(0.8f, way, true, true), mid = Rack(0.15f, way, true, true), hard = Rack(0.05f, way, true, true), old = Rack(0.05f, way, false, false), twice = Rack(0.05f, way, true, false), near = Rack(0.05f, 0.02, true, true),
        caught = Rack(0.05f, way, true, true, 2), locked = Rack(0.05f, way, true, true, 1), shot = Rack(0.05f, way, true, true, 3), shotOnly = Rack(0.05f, way, false, true, 3);
    for (auto& q : {std::make_pair("pulled slowly", slow), {"briskly", mid}, {"ripped back", hard}, {"...only as it comes from there", old}, {"...without taking theirs off", twice}, {"...a friend nearby", near}, {"...caught at the back there", caught}, {"...locked there", locked}, {"...they fire just after", shot}})
        printf("  %-32s %.1f mm and %.1f degrees at most, seen after %.0f ms, moves %.1f mm in all, %.1f mm when theirs comes, %.2f mm left\n", q.first, q.second.peak * 1000, q.second.turned * 57.3f, q.second.first * 1000, q.second.path * 1000, q.second.after * 1000, q.second.rest * 1000);
    Check(3285, hard.peak > 1.3f * mid.peak && mid.peak > 1.3f * Rack(0.4f, way, true, true).peak * 0.8f && hard.peak > 0.002f && hard.peak < 0.03f, "a friend's gun jerks as you rack it, the harder the quicker you pull");
    Check(3286, hard.first < 0.06f && old.first > 0.2f, "...at once, 212 ms before word of it comes");
    Check(3287, hard.path < 1.35f * old.path && twice.path > 1.8f * old.path, "...once: theirs doesn't do it a second time when it comes");
    Check(3288, hard.after < 0.45f * hard.peak, "...what's left to see of theirs is small, though their game does it a little differently");
    Check(3289, near.path < 1.1f * hard.path && near.first < 0.06f, "...the same with a friend nearby");
    Check(3290, caught.after < 0.45f * caught.peak && locked.after < 0.45f * locked.peak && caught.path < 1.35f * old.path && locked.path < 1.35f * old.path, "...their slide stays back or doesn't move: no jerk the other way comes after it");
    Check(3291, hard.rest < 1e-4f && caught.rest < 1e-4f && locked.rest < 2e-4f, "...and the gun is where they hold it again");
    printf("  (their shot just after: %.1f degrees seen, %.1f without your racking)\n", shot.shot * 57.3f, shotOnly.shot * 57.3f);
    Check(3293, shot.shot > 0.7f * shotOnly.shot, "...a shot of theirs in the same moment still throws the gun up");
    KickGun g; RackKick k; bool ok = true;
    for (int i = 0; i < 2000; i++) { const float x = i % 7 ? 19.f : NAN; KickAdd(k, g, i * 0.01, {0.1f, 0.2f, i % 5 ? 0.f : 1e9f}, {x, -x, x}); KickRun(k, g, i * 0.01, 0.011f); const Pose p = KickSwap(At(1), {x, 0, i % 3 ? 0 : 1e9f}, {0, x, 0}, k, g); ok &= std::isfinite(p.px + p.py + p.pz + p.qx + p.qw) && Far(p, At(1)) < 0.2f; }
    Check(3292, ok, "nothing mad comes of mad numbers");
}
int main() {
    RackTests();
    const float kPi2 = 6.2831853f;
    // 1. waving it about, nobody near
    double first[2][2] = {};
    for (int lossy = 0; lossy < 2; lossy++) for (int old = 0; old < 2; old++) {
        Setup s; s.before = old, s.apart = true, s.loss = lossy ? 0.3f : 0.02f;
        s.hand[0] = [=](double t) { return At(0.3f * sinf(kPi2 * 1.5f * (float)t), 0.2f * sinf(kPi2 * 0.9f * (float)t), 0.8f * sinf(kPi2 * (float)t)); };
        s.hand[1] = [](double) { return At(5); };
        Seen w = {}; int puts = 0;
        for (int k = 1; k <= 8; k++) { Result r = Play(s, k); Seen x = Look(r, 1, 1.5, 6); w.lag += x.lag / 8, w.off += x.off / 8, w.shake += x.shake / 8, w.hand += x.hand / 8; w.worst = fmax(w.worst, x.worst); puts += r.puts; }
        printf("  waved about, %d %% lost (%s): %.0f ms late, %.1f mm off the real one's way (worst %.0f), shakes %.2f mm per picture, %.1f mm beside the drawn hand, put right %d times\n", lossy ? 30 : 2, old ? "before" : "now", w.lag, w.off, w.worst, w.shake, w.hand, puts);
        first[lossy][old] = w.off;
        if (!old && !lossy) Check(1600, w.off < 9 && w.lag < 120 && w.shake < 1.2 && puts == 0, "their thing goes after their hand here as evenly as in their own game");
        if (old && lossy) Check(1612, first[1][0] < 1.5 * first[1][1], "...and with 30 % lost (no line is that bad) about as far off as before");
    }
    // 2. two things pushed into one another: each wants 10 cm into the other
    auto push = [&](bool old, float ma, float mb, double* sum, bool print) {
        Setup s; s.before = old, s.mass[0] = ma, s.mass[1] = mb;
        s.hand[0] = [](double t) { return At(t < 1.5 ? -0.3f : t < 1.9 ? -0.3f + 0.3f * (float)((t - 1.5) / 0.4) : 0.f); };
        s.hand[1] = [](double) { return At(0.0f + 0.05f); };
        double a0 = 0, b0 = 0, a1 = 0, b1 = 0, sh = 0;
        for (int k = 1; k <= 8; k++) { Result r = Play(s, k); a0 += Mean(r, 0, true, 4, 6) / 8, b0 += Mean(r, 0, false, 4, 6) / 8, b1 += Mean(r, 1, true, 4, 6) / 8, a1 += Mean(r, 1, false, 4, 6) / 8; for (int q = 0; q < 2; q++) sh = fmax(sh, fmax(Spread(r, q, true, 4, 6), Spread(r, q, false, 4, 6))); }
        if (print) printf("  pushed together, weights %.0f and %.0f (%s): in A's game A's at %.0f, B's at %.0f mm; in B's game %.0f and %.0f mm; still moving %.1f mm\n", ma, mb, old ? "before" : "now", a0, b0, a1, b1, sh);
        sum[0] = a0, sum[1] = b0, sum[2] = a1, sum[3] = b1, sum[4] = sh;
    };
    double p[5], q[5];
    push(false, 1, 1, p, true), push(true, 1, 1, q, true);
    Check(1601, fabs(p[0] - p[2]) < 6 && fabs(p[1] - p[3]) < 6, "both games show both things in the same places");
    Check(1602, fabs(q[0] - q[2]) > 20, "...which they didn't before (each player's own gave way in their own game)");
    Check(1603, fabs(p[0] + 25) < 8 && fabs(p[1] - 75) < 8, "equally strong: both give way by half");
    Check(1604, p[4] < 2, "and it's quiet: nothing swings up");
    push(false, 4, 1, p, true);
    Check(1605, fabs(p[0] - p[2]) < 8 && p[0] > -14 && p[1] > 82, "the heavy one hardly gives way, the light one does, the same in both games");
    // 3. a sudden stop
    {
        Setup s; s.apart = true;
        s.hand[0] = [](double t) { return At(t < 2 ? 0 : t < 2.2 ? 3.f * (float)(t - 2) : 0.6f); };
        s.hand[1] = [](double) { return At(5); };
        double over = 0, late = 0;
        for (int k = 1; k <= 20; k++) { Result r = Play(s, k); for (size_t i = 0; i < r.t[1].size(); i++) if (r.t[1][i] > 2.1) { over = fmax(over, (r.copy[1][i].px - 0.6) * 1000); if (fabs(r.copy[1][i].px - 0.6) > 0.005) late = fmax(late, r.t[1][i] - 2.2); } }
        printf("  a sudden stop from 3 m/s, 20 times: at worst %.0f mm too far, quiet after %.0f ms (90 ms of it: the way)\n", over, late * 1000);
        Check(1606, over < 90 && late < 0.4, "a sudden stop: hardly past it, and quiet soon");
    }
    // 4. a hop of 3 m (a snap turn, a grapple), and a hitch of 100 ms in A's game
    {
        Setup s; s.apart = true;
        s.hand[0] = [](double t) { return At(t < 3 ? 0 : 3.f); };
        s.hand[1] = [](double) { return At(9); };
        double worst = 0; bool between = false;
        for (int k = 1; k <= 8; k++) { Result r = Play(s, k); for (size_t i = 0; i < r.t[1].size(); i++) if (r.t[1][i] > 3.4) worst = fmax(worst, fabs(r.copy[1][i].px - 3) * 1000); int n = 0; for (auto& c : r.copy[1]) n += c.px > 0.1f && c.px < 2.9f; between |= n > 3; }
        Check(1607, worst < 3 && !between, "a hop: there in one go, not drawn on the way");
        s.hand[0] = [=](double t) { return At(0.2f * sinf(kPi2 * (float)t)); }, s.hitch = 3;
        double w = 0; int puts = 0;
        for (int k = 1; k <= 8; k++) { Result r = Play(s, k); w = fmax(w, Look(r, 1, 3.6, 6).worst); puts += r.puts; }
        printf("  after a hitch of 100 ms: worst %.0f mm off\n", w);
        Check(1608, w < 60 && puts == 0, "a hitch of 100 ms: goes on without a jump of the whole thing");
    }
    // 5. something stops it in their game only
    {
        Setup s; s.apart = true, s.wall = 0.06f;
        s.hand[0] = [](double t) { return At(t < 1.5 ? 0 : 0.14f); };
        s.hand[1] = [](double) { return At(5); };
        double off = 0, sh = 0;
        for (int k = 1; k <= 8; k++) { Result r = Play(s, k); off = fmax(off, fabs(Mean(r, 1, false, 4, 6) - 60)); sh = fmax(sh, Spread(r, 1, false, 4, 6)); }
        printf("  stopped by something in their game only: %.0f mm off theirs, moving %.1f mm\n", off, sh);
        Check(1609, off < 16 && sh < 2, "what stops it only in their game: ours goes there too, quietly");
    }
    // 6. a gun in one hand (responsiveness a half) at two refresh rates
    {
        Setup s; s.apart = true, s.resp[0] = s.resp[1] = 0.5f;
        s.hand[0] = [=](double t) { return At(0.3f * sinf(kPi2 * 1.5f * (float)t)); };
        s.hand[1] = [=](double t) { return At(5 + 0.3f * sinf(kPi2 * 1.5f * (float)t)); };
        double w = 0;
        for (int k = 1; k <= 8; k++) { Result r = Play(s, k); w = fmax(w, fmax(Look(r, 0, 1.5, 6).off, Look(r, 1, 1.5, 6).off)); }
        printf("  a gun in one hand: %.1f mm off the real one's way\n", w);
        Check(1610, w < 16, "a gun in one hand hangs back as much as in their game");
    }
    // 7. two players on one gun (0.46): A holds it at the main grip, B's hand closes on the front (40 cm ahead) and pulls
    {
        auto front = [](const Pose& p) { return HrAt(p, kFront); };
        auto far3 = [](Vec3 a, Vec3 b) { return HrLen(HrAdd(a, b, -1.f)); };
        Setup s; s.apart = true, s.secs = 8, s.on = 1.5, s.offAt = 6;
        s.hand[0] = [](double) { return At(0, 0, 0); };
        s.hand[1] = [](double) { return At(5); };
        // up by 20 cm at the front within a quarter of a second, held there
        s.second = [](double t) { float f = t < 2 ? 0 : t < 2.25 ? (float)((t - 2) / 0.25) : 1.f; return At(0, 0.2f * f, 0); };
        double a = 0, b = 0, apart = 0, worst = 0, back = 0, main = 0, sh = 0, wait = 0, was = 0; int puts = 0;
        for (int k = 1; k <= 8; k++) {
            Result r = Play(s, k); puts += r.puts;
            s.old2 = true; Result o = Play(s, k); s.old2 = false;
            for (size_t i = 0; i < r.t[0].size(); i++) if (r.t[0][i] > 4 && r.t[0][i] < 5.8) a = fmax(a, fabs(front(r.own[0][i]).y - 0.179f)), main = fmax(main, HrLen(HrAt(r.own[0][i], kMain)));
            for (size_t i = 0; i < r.t[1].size(); i++) if (r.t[1][i] > 4 && r.t[1][i] < 5.8) b = fmax(b, far3(front(r.copy[1][i]), front(Then(r, 0, r.t[1][i])))), was = fmax(was, HrAt(o.copy[1][i < o.copy[1].size() ? i : 0], kFront).y);
            for (size_t i = 1; i < r.t[1].size(); i++) if (r.t[1][i] > 4 && r.t[1][i] < 5.8) sh = fmax(sh, far3(front(r.copy[1][i]), front(r.copy[1][i - 1])));
            double got = 9; for (size_t i = 0; i < r.t[1].size(); i++) if (r.t[1][i] > 2 && front(r.copy[1][i]).y > 0.09f) { got = r.t[1][i] - 2; break; } wait = fmax(wait, got);
            for (int g = 0; g < 2; g++) { auto& p = g ? r.copy[1] : r.own[0]; for (size_t i = 0; i < p.size(); i++) { if (r.t[g][i] > 6.6) back = fmax(back, HrLen(front(p[i])) - 0.4 + fabs(front(p[i]).y)); if (r.t[g][i] > 2) worst = fmax(worst, front(p[i]).y); } }
        }
        printf("  B lifts the front of A's gun by 20 cm: up %.0f mm off the wish in A's game, the two games %.1f mm apart, main grip moved %.0f mm, at most %.0f mm high, moving %.2f mm; in B's own game half way after %.0f ms; before: %.0f mm high\n",
               a * 1000, b * 1000, main * 1000, worst * 1000, sh * 1000, wait * 1000, was * 1000);
        Check(1613, a < 0.02 && b < 0.006, "the front goes up where B's hand pulls it, in A's game too, and both see the same");
        Check(1614, wait < 0.2 && sh < 0.001 && worst < 0.215 && puts == 0, "in B's game at once, no swinging, never put back");
        Check(1615, was < 0.01, "...which did nothing at all before");
        Check(1616, main < 0.03, "A's hand still carries it at the main grip");
        Check(1617, back < 0.01, "B lets go: it goes back to where A's hand wants it, in both games");
        // B swings it about while A holds still, then A walks off with it: both games go along
        s.second = [=](double t) { return At(0, 0.12f * sinf(kPi2 * 0.8f * (float)t), 0); }, s.offAt = 1e9;
        double off = 0, late = 0; int n = 0; puts = 0;
        for (int k = 1; k <= 8; k++) {
            Result r = Play(s, k); puts += r.puts;
            double best = 1e9, at = 0;
            for (int lag = 0; lag < 150; lag += 2) { double sum = 0; int c = 0; for (size_t i = 0; i < r.t[0].size(); i++) if (r.t[0][i] > 3 && r.t[0][i] < 7.5) {
                double tt = r.t[0][i] - lag * 0.002; size_t j = std::lower_bound(r.t[1].begin(), r.t[1].end(), tt) - r.t[1].begin(); sum += far3(front(r.own[0][i]), front(r.copy[1][j])), c++; } if (sum / c < best) best = sum / c, at = lag * 2; }
            off += best, late += at, n++;
        }
        printf("  B swings the front about: A's game goes the same way %.0f ms later, %.1f mm off, put right %d times\n", late / n, off / n * 1000, puts);
        Check(1618, off / n < 0.012 && late / n < 160 && puts == 0, "swung about by B: A's gun goes the same way, a moment later");
        s.aim = 0.5f; s.second = [](double t) { return At(0, t < 2 ? 0 : 0.2f, 0); };
        double half = 0; { Result r = Play(s, 1); half = front(r.own[0].back()).y; }
        Check(1619, half > 0.09 && half < 0.19, "A holds it with both hands: they share it");
        // no lever: B's hand right on A's
        Pose j = HeldShare(At(0), At(0.1f, 0, 0.5f), kMain, {0.02f, 0, 0}, 1, 1), z = HeldShare(At(1, 2, 0.3f), At(1, 2, 0.3f), kMain, kFront, 1, 1), y = HeldShare(At(0), At(3, 3, 3), kMain, kFront, 1, 1);
        Check(1598, HrLen({j.px, j.py, j.pz}) < 0.12f && HrLen(HrTurn(At(0), j)) < 0.4f && Far(z, At(1, 2)) < 1e-4f && HrLen({y.px, y.py, y.pz}) < 1.f, "hands side by side, hands that agree, and a hand far off: nothing wild");
    }
    // 8. the hand drawn on what it holds
    {
        Setup s; s.apart = true;
        s.hand[0] = [=](double t) { return At(0.3f * sinf(kPi2 * 1.5f * (float)t), 0.2f * sinf(kPi2 * 0.9f * (float)t), 0.8f * sinf(kPi2 * (float)t)); };
        s.hand[1] = [](double) { return At(5); };
        double on[2] = {}, own[2] = {};
        for (int k = 1; k <= 8; k++) { Result r = Play(s, k); for (int h = 0; h < 2; h++) on[h] += Uneven(r, r.onIt[h], h, 1.5, 6) / 8, own[h] += Uneven(r, r.track[h], h, 1.5, 6) / 8; }
        printf("  the hand on what it holds: uneven %.2f mm a picture, its own track %.2f; the second hand on it %.2f and %.2f\n", on[0], own[0], on[1], own[1]);
        Check(2000, on[0] < 1.5 * own[0], "the friend's hand on what it holds goes as evenly as it would alone");
        Check(2001, on[1] < 1.5 * own[1], "...the second hand on it, 40 cm ahead, too");
        HandRing r; Pose a = At(0), b = At(0.2f), m = At(0.01f);
        RingHear(r, 1.0, a), RingHear(r, 1.1, m), RingHear(r, 1.05, At(0.005f)), RingHear(r, 1.1, b), RingHear(r, 1.4, b);
        const bool order = r.n == 4 && fabs(RingLook(r, 1.025).px - 0.0025) < 1e-4 && fabs(RingLook(r, 1.1).px - 0.01) < 1e-4 && RingLook(r, 0.5).px == 0;
        const bool grip = fabs(RingLook(r, 1.14).px - 0.105) < 2e-3 && fabs(RingLook(r, 1.2).px - 0.2) < 1e-4 && fabs(RingLook(r, 2).px - 0.2) < 1e-4;
        for (int i = 0; i < 40; i++) RingHear(r, 1.5 + i * 0.03, a);
        Check(2002, order && grip && r.n == HandRing::kKept, "late and double packets are put right; it takes hold elsewhere: over there in 0.08 s");
    }
    // 9. solid hands and bodies
    struct Solid { double thing[2], part[2], stir, apart, fast; };
    auto solid = [&](float massT, bool heldT, float massP, float touch, float top, std::function<double(double)> wantP, double from, double to) {
        Solid o = {}; std::vector<double> at[2][2];
        const float hz[2] = {90, 144}; const double late = 0.09;
        std::vector<Pose> aWas;  // A's thing as it was in A's game, a 90th of a second apart
        for (int g = 0; g < 2; g++) {
            Thing t, p; t.mass = massT, p.mass = massP, t.r = 0.05f, p.r = 0.05f; t.p = At(0), p.p = At((float)wantP(0));
            SolidWay way; HeldBody body; const float st = 1 / hz[g];
            for (double now = 0; now < to; now += st) {
                if (heldT) {
                    const size_t w = (size_t)fmax(0, (now - late) * 90); const Pose is = g && !aWas.empty() ? aWas[w < aWas.size() ? w : aWas.size() - 1] : t.p;
                    HeldAt want = {0, At(0), At(0), {0, 0, 0}, false}, then = {0, At(0), g ? is : At(0), {0, 0, 0}, false};
                    HeldPull f = HeldForce(body, t.p, t.v, t.w, want, then, 1, 1 / 90.f, kHeldMost, st);
                    if (f.put) t.p = f.at; t.v = f.v, t.w = f.w;
                } else t.v = HrAdd({0, 0, 0}, t.v, 1 - st);  // lying loose: a little drag
                HeldPull f = SolidPull(way, p.p, p.v, At((float)wantP(now - (g ? 0 : late))), touch, top, st);
                if (f.put) p.p = f.at; p.v = f.v;
                for (int q = 0; q < 4; q++) Contact(t, p, st);
                Move(t, st), Move(p, st);
                if (!g) aWas.push_back(t.p);
                if (now > from) at[g][0].push_back(t.p.px), at[g][1].push_back(p.p.px);
                o.fast = fmax(o.fast, fabs(t.v.x));
            }
        }
        for (int g = 0; g < 2; g++) for (int k = 0; k < 2; k++) {
            double sum = 0, a = 1e9, b = -1e9; for (double x : at[g][k]) sum += x, a = fmin(a, x), b = fmax(b, x);
            (k ? o.part : o.thing)[g] = sum / at[g][k].size() * 1000, o.stir = fmax(o.stir, (b - a) * 1000);
        }
        o.apart = fmax(fabs(o.thing[0] - o.thing[1]), fabs(o.part[0] - o.part[1]));
        return o;
    };
    auto press = [](double t) { return t < 1 ? 0.3 : t < 1.3 ? 0.3 - 0.3 * (t - 1) / 0.3 : 0.0; };  // 10 cm into it
    {
        Solid h = solid(1.5f, true, 2, kSolidTouch, kHeldTop, press, 3, 6), b = solid(1.5f, true, kPartMass, kPartTouch, kPartTop, press, 3, 6);
        printf("  a hand pressed 10 cm into a held gun: the gun at %.0f and %.0f mm, the hand at %.0f and %.0f, stirring %.1f mm; a body: %.0f and %.0f, %.0f and %.0f, %.1f mm\n", h.thing[0], h.thing[1], h.part[0], h.part[1], h.stir, b.thing[0], b.thing[1], b.part[0], b.part[1], b.stir);
        Check(2003, h.apart < 10 && h.stir < 2, "the friend's hand pressed against what you hold: the same in both games, and quiet");
        Check(2004, h.part[0] > 80 && h.part[1] > 80 && fabs(h.thing[0]) < 20, "...it's stopped by it, and leans on it no harder than the game's own hand");
        Check(2005, b.apart < 10 && b.stir < 2 && b.part[0] > 80 && fabs(b.thing[0]) < 20, "what you hold against the friend's body: the body gives way, the same in both games");
        Solid w = solid(0.5f, false, kPartMass, kPartTouch, kPartTop, [](double t) { return 0.3 - (t < 1 ? 0 : t < 2 ? 1.4 * (t - 1) : 1.4); }, 3, 3.1);
        printf("  a body walks into a loose thing at 1.4 m/s: it goes %.0f mm, at most %.1f m/s\n", -w.thing[0], w.fast);
        Check(2006, w.thing[0] < -900 && w.thing[1] < -900 && w.fast < 2.2, "a body walking into a loose thing pushes it along, and doesn't fling it");
        Solid r = solid(0.5f, false, kPartMass, kPartTouch, kPartTop, [](double t) { return t < 1 ? 0.3 : -0.4; }, 3, 3.1);
        Check(2007, r.fast < 2 * kPartTop, "...jumped into (a hop): no faster than anybody runs, twice at most");
    }
    {   // stopped by a wall, then free again: nothing winds up
        SolidWay w; Pose p = At(0); Vec3 v = {0, 0, 0}; float most = 0, over = 0, hit = 0; const float st = 1 / 90.f;
        for (int i = 0; i < 270; i++) {
            const Pose want = At(i < 20 ? 0 : 0.2f); HeldPull f = SolidPull(w, p, v, want, kSolidTouch, kHeldTop, st); v = f.v;
            if (i > 30 && i < 180) hit = fmaxf(hit, v.x);
            if (i < 180 && p.px + v.x * st > 0.05f) v.x = (0.05f - p.px) / st;
            p.px += v.x * st, over = fmaxf(over, p.px); if (i >= 180) most = fmaxf(most, fabsf(v.x));
        }
        printf("  a hand against a wall: pushes with %.0f N, freed it's there within %.0f mm, %.1f m/s at most\n", hit / st * 2, (over - 0.2f) * 1000, most);
        Check(2008, hit <= kSolidTouch * st * 1.01f && fabsf(p.px - 0.2f) < 0.002f && over < 0.23f, "held up by a wall: 200 N, no more however long; free again it's at the hand, not past it");
    }
    {   // the body's shape
        {   // 3459: a friend's head gives (HEADGIVE_OFF)
            HeadGive g; HeadGiveKick(g, {0, 0, 5}, 0.8f); float most = 0, late = 0; for (int i = 0; i < 90; i++) { HeadGiveStep(g, {}, 0.011f); most = fmaxf(most, g.off.z); if (i > 60) late = fmaxf(late, fabsf(g.off.z)); }
            const Vec3 top = QRot(HeadGiveTurn(HeadGive{{0, 0, 0.05f}, {}}), {0, 1, 0}); HeadGive h; for (int i = 0; i < 90; i++) HeadGiveStep(h, {0.04f, 0, 0}, i % 9 ? 0.011f : 0.09f); HeadGive k; for (int i = 0; i < 20; i++) HeadGiveKick(k, {1, 0, 0}, 3), HeadGiveStep(k, {1, 1, 1}, 0.011f);
            printf("  (a blow: the head gives %.0f mm, %.1f mm left after 0.7 s; leaned on by 40 mm: %.0f; at most %.0f)\n", most * 1000, late * 1000, h.off.x * 1000, HrLen(k.off) * 1000);
            Check(3459, most > 0.02f && most < 0.07f && late < 0.003f && top.z > 0.1f && fabsf(h.off.x - 0.04f) < 0.003f && HrLen(k.off) <= kHeadMost + 1e-4f, "a friend's head gives a few centimetres to a blow or a hand and comes back"); }
        BodyWay w; Pose q[kParts]; const bool up = BodyParts(w, {0, 1.7f, 0}, {0, 0, 1}, 0, 0.011f, q); const float low = q[0].py - kPartHigh / 2, top = q[2].py + kPartHigh / 2, z = q[0].pz;
        float fast = 0; for (int i = 0; i < 90; i++) { Pose was = q[0]; BodyParts(w, {0, 1.7f, 0}, {1, 0, 0}, 0, 0.011f, q); fast = fmaxf(fast, HrLen({q[0].px - was.px, 0, q[0].pz - was.pz}) / 0.011f); }
        BodyWay w2; Pose c[kParts]; const bool crouch = BodyParts(w2, {0, 0.9f, 0}, {0, 0, 1}, 0, 0.011f, c), lying = BodyParts(w2, {0, 0.4f, 0}, {0, 0, 1}, 0, 0.011f, c), none = BodyParts(w2, {0, 1.7f, 0}, {0, 0, 1}, NAN, 0.011f, c);
        Check(2009, up && low > 0.03f && low < 0.1f && top < 1.5f && top > 1.4f && fabsf(z + kPartBack) < 1e-4f && crouch && !lying && !none, "a body stands from just above the floor to the neck, crouches; lying it isn't solid");
        Check(2010, fast < 0.7f && fabsf(q[0].px + kPartBack) < 0.01f, "...a snap turn doesn't fling what it touches");
        SolidState k; int caught = 0; float quiet[4] = {}; const float st = 0.011f;
        for (int i = 0; i < 1500 && caught < 4; i++) { caught += SolidStep(k, true, 0.4f, st); if (!k.on && caught) quiet[caught - 1] += st; }
        SolidState f; bool ever = false; for (int i = 0; i < 300; i++) ever |= SolidStep(f, true, 0.1f, st); const bool on = f.on; SolidStep(f, false, 0, st);
        Check(2011, caught == 4 && quiet[0] < 0.6f && quiet[1] > 0.9f && quiet[2] > 1.8f && !ever && on && !f.on, "caught on furniture: let go, for longer each time; pushed a little: it stays");
    }
    {   // leaning over a table: the legs are stopped by it, the head goes on by 40 cm
        const Pose w = At(0.4f); Pose a = LeanWith(w, {-0.4f, 0, 0}), b = LeanWith(w, {a.px - w.px, 0, 0}), same = LeanWith(w, {0.015f, 0, 0});
        printf("  leaning 40 cm over a table: the belly goes %.0f mm, the chest %.0f\n", a.px * 1000, b.px * 1000);
        Check(2013, a.px < 0.12f && b.px < 0.2f && same.px == w.px, "somebody leans over a table: their chest stays back with their legs, it doesn't sweep it clean");
        auto waits = [](float moved) { SolidState s; const float st = 0.011f; while (!SolidStep(s, true, 0.4f, st)) {} float t = 0; while (!s.on && t < 60) SolidStep(s, true, 0, st, moved), t += st; return t; };
        Check(2014, waits(0.1f) > 1.9f && waits(0.5f) < 0.6f, "...caught there: let go for four times as long as when they walk on");
        auto turned = [](float deg, float x, float y) { Pose p = At(x); p.py = y; p.qy = sinf(deg / 114.59f), p.qw = cosf(deg / 114.59f); return p; };
        auto hop = [&](float mps, float dps, float hand, float fall) { HopSeen s; const float st = 0.011f; int r = 0; for (int i = 0; i < 6; i++) { Pose p = turned(dps * st * i, mps * st * i, 2 - fall * st * i), h[2] = {p, p}; h[1].pz += hand * st * i; r |= HopStep(s, p, h, st); } return r; };
        Check(2015, !hop(6, 300, 10, 12) && hop(12, 0, 0, 0) == 7 && hop(0, 1300, 0, 0) == 7 && hop(0, 0, 25, 0) == 4 && !hop(0, 0, 0, 20), "a teleport, a snap turn, a hand that jumps: not solid for a moment; running, punching, falling: it stays");
    }
    {   // your hand against the friend's: both have the same limit
        double end[2], stir = 0, far = 0; g_ease = 2;
        for (int g = 0; g < 2; g++) {
            Thing a, b; a.mass = b.mass = 2, a.p = At(-0.2f), b.p = At(0.2f); SolidWay wa, wb; const float st = 1 / (g ? 144.f : 90.f); double sum = 0, lo = 1e9, hi = -1e9; int n = 0;
            auto way = [](double t, double from) { return (float)(t < from ? 0 : t < from + 0.3 ? (t - from) / 0.3 : 1); };
            for (double t = 0; t < 7; t += st) {
                const float back = way(t, 5);  // then both go away again
                HeldPull f = SolidPull(wa, a.p, a.v, At(-0.2f + 0.225f * way(t, 1) - 0.225f * back), kSolidTouch, kHeldTop, st), h = SolidPull(wb, b.p, b.v, At(0.2f - 0.225f * way(t, g ? 1.09 : 1.18) + 0.225f * back), kSolidTouch, kHeldTop, st);
                if (f.put) a.p = f.at; if (h.put) b.p = h.at;
                a.v = f.v, b.v = h.v;
                for (int q = 0; q < 4; q++) Contact(a, b, st);
                Move(a, st), Move(b, st), far = fmax(far, fmax(fabs(a.p.px), fabs(b.p.px)));
                if (t > 3 && t < 5) sum += a.p.px, n++, lo = fmin(lo, a.p.px), hi = fmax(hi, a.p.px);
            }
            end[g] = sum / n * 1000, stir = fmax(stir, (hi - lo) * 1000), far = fmax(far, fmax(fabs(a.p.px + 0.2f), fabs(b.p.px - 0.2f)));
        }
        printf("  hand against hand: yours at %.0f and %.0f mm, stirring %.1f mm, never further than %.0f mm\n", end[0], end[1], stir, far * 1000);
        Check(2012, fabs(end[0] - end[1]) < 30 && far < 0.25 && stir < 80, "hand against hand: they stop each other on the way and part again (evenly strong: they may drift slowly, as the game has it)");
        g_ease = 10;
    }
    // 10. the same with B's hand as a real one in A's game (0.46, puppet.inc): A's game aims with both; B's own picture doesn't wait
    {
        auto front = [](const Pose& p) { return HrAt(p, kFront); };
        auto far3 = [](Vec3 a, Vec3 b) { return HrLen(HrAdd(a, b, -1.f)); };
        Setup s; s.apart = true, s.secs = 8, s.on = 1, s.puppet = true;
        s.hand[0] = [](double) { return At(0, 0, 0); }, s.hand[1] = [](double) { return At(5); };
        auto lift = [&](double t) { return 0.12f * sinf(kPi2 * 0.8f * (float)t); };
        s.second = [&](double t) { return At(0, lift(t), 0); };
        double off[2] = {0, 0}, theirs = 0, sh = 0, real = 0, own = 0; int puts = 0;
        {   // for comparison: a thing in B's OWN hand swung the same way
            Setup o; o.apart = true, o.secs = 8, o.hand[0] = [](double) { return At(0); }, o.hand[1] = [&](double t) { return At(5, lift(t)); };
            for (int k = 1; k <= 8; k++) { Result r = Play(o, k); auto& p = r.own[1]; for (size_t i = 2; i < p.size(); i++) if (r.t[1][i] > 3) own = fmax(own, fabs(p[i].py - 2 * p[i - 1].py + p[i - 2].py) * 1000); }
        }
        for (int k = 1; k <= 8; k++) for (int a = 0; a < 2; a++) {
            s.ahead = a; Result r = Play(s, k); puts += r.puts; double sum = 0; int n = 0;
            for (size_t i = 0; i < r.t[1].size(); i++) if (r.t[1][i] > 3) { const Vec3 f = front(r.copy[1][i]); const float y = lift(r.t[1][i]), to = 0.4f * y / sqrtf(0.16f + y * y); sum += (f.y - to) * (f.y - to), n++; }
            off[a] = fmax(off[a], sqrt(sum / n) * 1000);
            if (a) for (size_t i = 0; i < r.t[0].size(); i++) if (r.t[0][i] > 3) theirs = fmax(theirs, fabs(front(r.own[0][i]).y));
            if (a) for (int g = 0; g < 2; g++) { auto& p = g ? r.copy[1] : r.own[0]; double w = 0; for (size_t i = 2; i < p.size(); i++) if (r.t[g][i] > 3) w = fmax(w, fabs(front(p[i]).y - 2 * front(p[i - 1]).y + front(p[i - 2]).y)); (g ? sh : real) = fmax(g ? sh : real, w * 1000); }
        }
        printf("  B's hand is a real one in A's game, B swings the front about: in B's own picture it's %.1f mm off B's hand (without looking ahead %.1f), A's swings %.0f mm; jerks %.2f mm (A's %.2f, a thing in B's own hand %.2f)\n", off[1], off[0], theirs * 1000, sh, real, own);
        Check(1890, off[1] < 12 && off[0] > 30 && puts == 0, "your hand is a real one there: their gun follows it in your picture at once, not a round trip late");
        Check(1891, theirs > 0.09 && sh < own * 1.3, "...and really moves in their game; as even as a thing in your own hand");
        s.ahead = true, s.second = [](double t) { return At(0, t < 2 ? 0 : t < 2.2 ? (float)(t - 2) * 0.75f : 0.15f, 0); };
        double apart = 0, over = 0, move = 0;
        for (int k = 1; k <= 8; k++) { Result r = Play(s, k);
            for (size_t i = 1; i < r.t[1].size(); i++) { const Vec3 f = front(r.copy[1][i]); if (r.t[1][i] > 2) over = fmax(over, f.y); if (r.t[1][i] > 3.5) apart = fmax(apart, far3(f, front(Then(r, 0, r.t[1][i])))), move = fmax(move, far3(f, front(r.copy[1][i - 1]))); } }
        printf("  held still after 15 cm: the two games %.2f mm apart, it never went over %.0f mm, moving %.3f mm\n", apart * 1000, over * 1000, move * 1000);
        Check(1892, apart < 0.002 && move < 0.0005 && over < 0.155, "your hand still: both see the very same, nothing swings up");
        {   // 0.63: AHEADCALM_OFF
            AheadCalm c; Vec3 raw[3] = {}, out[3] = {}; double shakeRaw = 0, shake = 0, off = -1e9, worst = 0, lag = 0; bool before = true; unsigned r = 7; auto rnd = [&] { r = r * 1103515245u + 12345u; return ((r >> 16) % 2001) / 1000.0 - 1; };
            for (int i = 0; i < 900; i++) { const double t = 10 + i * 0.0111; const float slow = (float)(0.3 * (t - 10)), v = slow + (float)(0.01 * rnd()); const Vec3 had = c.turn, o = AheadEven(c, {v, 0, 0}, t + 0.0111, false), w = AheadEven(c, {v, 0, 0}, t, true); if (i) before &= w.x == had.x;
                raw[2] = raw[1], raw[1] = raw[0], raw[0] = {v, 0, 0}, out[2] = out[1], out[1] = out[0], out[0] = o; if (i > 50) shakeRaw += fabs(raw[0].x - 2 * raw[1].x + raw[2].x), shake += fabs(out[0].x - 2 * out[1].x + out[2].x), lag += (slow - o.x) / 0.3 / 849;
                const double e = SeenEven(&off, 0.11 + 0.011 * (rnd() > 0.6 ? 1 : 0)); if (i > 50) worst = fmax(worst, fabs(e - 0.1122)); }
            const double jumped = SeenEven(&off, 0.3); printf("  the turn ahead: uneven by %.1f mrad a step, %.1f evened out, %.0f ms behind; the moment it's from within %.1f ms\n", shakeRaw / 849 * 1000, shake / 849 * 1000, lag * 1000, worst * 1000);
            Check(5429, before && shake < shakeRaw * 0.4 && lag < 0.035 && worst < 0.007 && jumped == 0.3, "your hand on their gun: what's added ahead no longer trembles along with it, and is hardly later (120, AHEADCALM_OFF)");
        }
        Pose a = At(1, 2, 0.4f); const Vec3 q = HrAt(a, kFront), m = HrAt(a, kMain);
        Check(1893, Far(HeldAhead(a, q, q, kMain, 1), a) < 1e-6f && HrLen(HrTurn(a, HeldAhead(a, q, {m.x - 1, m.y, m.z}, kMain, 1))) <= kAheadMost + 1e-3f && Far(HeldAhead(a, q, m, kMain, 1), a) < 1e-6f, "...no move, a wild one and one right at the main grip: nothing wild");
    }
    // 11. at any ping: A moves about with the gun, B's hand goes along with it as B sees it, and pulls at the front
    {
        auto turn = [](const Pose& p) { const Vec3 m = HrAt(p, kMain), f = HrAt(p, kFront); return 400.0 * atan2f(f.y - m.y, f.x - m.x); };  // mm at the front
        auto lift = [&](double t) { return t < 2 ? 0.f : 0.1f * sinf(kPi2 * 0.5f * (float)(t - 2)); };
        struct Pull { double owner = 0, friends = 0, apart = 0, room = 0, roomB = 0, jerk[2] = {0, 0}, late = 0, wait = 0; int puts = 0; };
        auto pull = [&](bool puppet, double way, bool walks, bool still, bool follow = true, bool deaf = false) {
            Setup s; s.apart = true, s.secs = 8, s.on = 1, s.puppet = puppet, s.way = way, s.follow = follow, s.deaf = deaf;
            s.hand[0] = [=](double t) { return At(0, walks ? 0.15f * sinf(kPi2 * 0.7f * (float)t) : 0); }, s.hand[1] = [](double) { return At(5); };
            auto up = [&](double t) { return !still ? lift(t) : t < 2 ? 0.f : t < 2.2 ? (float)(t - 2) * 0.5f : 0.1f; };
            s.second = [&](double t) { return At(0, up(t), 0); };
            Pull o; const int kSeeds = 4;
            for (int k = 1; k <= kSeeds; k++) {
                Result r = Play(s, k); o.puts += r.puts;
                auto wish = [&](double t) { return 400.0 * atan2(up(t), 0.4); };
                auto rms = [&](int g, const std::vector<Pose>& p, std::function<double(double)> to, double& at) {
                    double best = 1e9; for (int lag = 0; lag < 200; lag++) { double sum = 0; int n = 0; for (size_t i = 0; i < p.size(); i++) if (r.t[g][i] > (deaf ? 3.2 : still ? 2.3 : 3) && r.t[g][i] < 7.5) { const double d = turn(p[i]) - to(r.t[g][i] - lag * 0.002); sum += d * d, n++; } if (sqrt(sum / n) < best) best = sqrt(sum / n), at = lag * 0.002; if (!n) break; } return best; };
                double at = 0, no = 0, now = 0; int n = 0;
                o.owner = fmax(o.owner, rms(0, r.own[0], wish, at)), o.late = fmax(o.late, at);
                {   // a hand that stays in the room: how far A's gun points past it, as of the word that's in
                    double best = 1e9; for (int lag = 0; lag < 200; lag++) { double sum = 0; int n = 0; for (size_t i = 0; i < r.own[0].size(); i++) if (r.t[0][i] > 3 && r.t[0][i] < 7.5) { const double d = turn(r.own[0][i]) - 400.0 * atan2(up(r.t[0][i] - lag * 0.002) - HrAt(r.own[0][i], kMain).y, 0.4); sum += d * d, n++; } best = fmin(best, sqrt(sum / n)); }
                    o.room = fmax(o.room, best);
                    double sum = 0; int m = 0; for (size_t i = 0; i < r.copy[1].size(); i++) if (r.t[1][i] > 3 && r.t[1][i] < 7.5) { const double d = turn(r.copy[1][i]) - 400.0 * atan2(up(r.t[1][i]) - HrAt(r.copy[1][i], kMain).y, 0.4); sum += d * d, m++; }
                    o.roomB = fmax(o.roomB, sqrt(sum / m));
                }
                for (size_t i = 0; i < r.t[1].size(); i++) if (r.t[1][i] > (deaf ? 3.2 : still ? 2.3 : 3) && r.t[1][i] < 7.5) { const double d = turn(r.copy[1][i]) - wish(r.t[1][i]); now += d * d, n++; }
                o.friends = fmax(o.friends, sqrt(now / n));
                auto theirs = [&](double t) { size_t j = std::lower_bound(r.t[1].begin(), r.t[1].end(), t) - r.t[1].begin(); return turn(r.copy[1][j < r.t[1].size() ? j : r.t[1].size() - 1]); };
                o.apart = fmax(o.apart, rms(0, r.own[0], theirs, no));
                for (int g = 0; g < 2; g++) { auto& p = g ? r.copy[1] : r.own[0]; double sum = 0; int c = 0; for (size_t i = 2; i < p.size(); i++) if (r.t[g][i] > 3 && r.t[g][i] < 7.5) sum += fabs(turn(p[i]) - 2 * turn(p[i - 1]) + turn(p[i - 2])), c++; o.jerk[g] = fmax(o.jerk[g], sum / c); }
            }
            printf("    %s, %3.0f ms each way, A %s, B %s%s%s: off B's wish: A's gun %5.1f mm (%.0f ms late), B's picture %4.1f; the two %5.1f apart; jerks %.3f and %.3f mm a picture; put %d\n", puppet ? "real hand  " : "shared pull", way * 1000, walks ? "moves" : "still", still ? "pulls once" : "swings", follow ? "" : ", in one place", deaf ? ", THE GAME DOESN'T TURN IT" : "", o.owner, o.late * 1000, o.friends, o.apart, o.jerk[0], o.jerk[1], o.puts);
            return o;
        };
        double off = 0, pic = 0, two = 0, more = 0, late = 0; int puts = 0;
        for (int still = 0; still < 2; still++) for (int pup = 1; pup >= 0; pup--) for (double way : {0.0, 0.04, 0.11}) {
            const Pull a = pull(pup, way, true, still), rest = pull(pup, way, false, still);
            off = fmax(off, a.owner), pic = fmax(pic, a.friends), two = fmax(two, a.apart), late = fmax(late, a.late - way), puts += a.puts;
            for (int g = 0; g < 2; g++) more = fmax(more, a.jerk[g] - 1.15 * rest.jerk[g]);
        }
        Check(2900, off < 4 && two < 4, "A moves about with the gun while B's hand pulls, 0, 80 and 220 ms there and back: A's gun goes only where B pulls it, and B sees the same");
        Check(2901, more < 0.02 && puts == 0 && late < 0.115, "...neither shakes more than with A standing still, never put back, no later than their word");
        Check(2902, pic < 6, "...in B's own picture it goes with B's hand at once");
        const Pull one = pull(true, 0.11, true, false, false), two1 = pull(false, 0.11, true, false, false);
        Check(2903, one.room < 8 && two1.room < 8 && one.roomB < 8 && two1.roomB < 8 && one.jerk[0] < 0.75 && two1.jerk[0] < 0.9 && one.puts + two1.puts == 0, "B's hand stays in one place while A moves: in both games the gun points at it, evenly");
        double room = 0; int putStill = 0;
        for (int pup = 1; pup >= 0; pup--) for (double way : {0.0, 0.04, 0.11}) { const Pull a = pull(pup, way, true, false, false); printf("      (A's gun points %.1f mm past B's hand, B's picture of it %.1f)\n", a.room, a.roomB); room = fmax(room, fmax(a.room, a.roomB)), putStill += a.puts; }
        Check(2910, room < 12 && putStill == 0, "...and A's gun keeps pointing at that hand while A moves, at any ping: it isn't swung by A's own way");
        const Pull not_ = pull(true, 0.11, true, true, true, true);
        Check(2904, not_.owner < 12 && not_.friends < 12, "the game wouldn't turn A's gun after B's hand: it's noticed and done the other way, and B's picture doesn't spring back");
        PullWatch fine, bad; bool early = false; float t = 0;
        for (int i = 0; i < 900; i++, t += 1 / 90.f) { auto dir = [](float a) { return Vec3{0.4f * cosf(a), 0.4f * sinf(a), 0}; }; const float a = 0.3f * sinf(3 * t), b = 0.21f * sinf(3 * (t - 0.05f)); PullLook(fine, dir(a), dir(b), 1 / 90.f), PullLook(bad, dir(a), dir(0.03f * sinf(9 * t)), 1 / 90.f); early |= bad.deaf && t < 0.35f; }
        PullCarry c; float jump = 0, was = 0; PullStep(c, true, {0.2f, 0, 0}, 0.011f, true); const bool whole = c.on == 1; was = c.by.x * c.on;
        for (int i = 0; i < 60; i++) { PullStep(c, i > 30, {0.1f, 0, 0}, 0.011f, false); const float x = c.by.x * c.on; jump = fmaxf(jump, fabsf(x - was)), was = x; }
        Check(2905, !fine.deaf && bad.deaf && !early && whole && jump < 0.03f && fabsf(was - 0.1f) < 1e-4f, "a gun that goes along by 70 %, a bit later, counts as turned, one that stirs doesn't; the way from their word to here comes and goes softly");
    }
    {   // what's worked out from the speeds is where the hand wanted it
        double w = 0, a = 0;
        for (float resp : {1.f, 0.5f}) for (float deg : {0.1f, 0.4f, 3.f, 40.f}) {
            Pose x = At(0.1f, 0.2f, 0.3f), h = At(0.13f, 0.18f, 0.3f + deg / 57.29578f); HeldBody b;
            HeldPull f = HeldForce(b, x, {0, 0, 0}, {0, 0, 0}, {0, h, x, {1, 0, 2}, false}, {0, x, x, {0, 0, 0}, false}, resp, 1 / 90.f, kHeldMost, 1 / 90.f);
            Pose t = HeldWant(x, f.v, f.w, {1, 0, 2}, 1 / 90.f, resp);
            w = fmax(w, Far(t, h)), a = fmax(a, HrLen(HrTurn(t, h)));
        }
        Check(1611, w < 0.0005 && a < 0.002, "where their hand wants it can be read back exactly from the speeds the game set");
    }
    {   // 3226: a hand on the front goes past the main grip to behind it, and back, trembling by a few mm (HANDSPAST_OFF)
        auto pass = [&](bool on, float side, float* round) {
            g_handsPast = on; float worst = 0; Vec3 was = {}; *round = 0;
            for (int i = 0; i <= 400; i++) {
                const float d = i <= 200 ? i * 0.003f : (400 - i) * 0.003f, wob = 0.004f * sinf(i * 2.4f);  // 0.6 m there and back, 3 mm a step
                Pose w = At(0); const float l = HrLen(kFront); w.px += -kFront.x / l * d + side * kFront.z / l + wob, w.py += side * 0.5f - wob, w.pz += -kFront.z / l * d - side * kFront.x / l;
                const Pose r = HeldShare(At(0), w, kMain, kFront, 1, 1); const Vec3 f = HrAt(r, kFront); if (i) worst = fmaxf(worst, HrLen(HrAdd(f, was, -1.f))); was = f; *round = fmaxf(*round, HrLen(HrTurn(At(0), r)));
            }
            return worst; };
        g_handsPast = !getenv("HANDSPAST_OFF"); const bool on = g_handsPast; float turn[3], a = pass(on, 0.01f, turn), b = pass(on, 0.05f, turn + 1), c = pass(on, 0.002f, turn + 2), t2, old = pass(false, 0.01f, &t2); g_handsPast = on;
        Pose aimed = At(0), w = At(0); w.py += 0.12f; const Pose now = HeldShare(aimed, w, kMain, kFront, 1, 1); g_handsPast = false; const Pose then = HeldShare(aimed, w, kMain, kFront, 1, 1); g_handsPast = on;
        printf("  (the hands pass each other: the front moves by %.0f, %.0f, %.0f mm at most in a 3 mm step, turned by %.0f, %.0f, %.0f degrees at most; before: %.0f mm, %.0f)\n", a * 1000, b * 1000, c * 1000, turn[0] * 57.3f, turn[1] * 57.3f, turn[2] * 57.3f, old * 1000, t2 * 57.3f);
        Check(3226, a < 0.045f && b < 0.045f && c < 0.045f && Far(now, then) < 0.002, "one player's hand goes past the other's on one gun: it doesn't fly round, and aiming with both is as before");
    }
    {   // 3241: the friend turns their gun right round in one go: the copy goes there ahead of theirs, and isn't put back (TURNSOON_OFF)
        g_turnSoon = !getenv("TURNSOON_OFF"); const float st = 1 / 90.f; const Pose old = At(0, 0, 0), wants = At(0, 0, 3.0f); HeldBody b; Pose x = old; int puts = 0;
        for (int i = 0; i < 30; i++) { const HeldAt t = {0, wants, wants, {0, 0, 0}, false}, now = {0, i < 20 ? old : wants, i < 20 ? old : wants, {0, 0, 0}, false};
            HeldPull f = HeldForce(b, x, {0, 0, 0}, {0, 0, 0}, t, now, 1, st, kHeldMost, st); if (f.put) puts++, x = f.at; else x = HeldWant(x, f.v, f.w, {0, 0, 0}, st, 1); }
        printf("  (turned round in one go: put back %d times, %.0f degrees off at the end)\n", puts, HrLen(HrTurn(x, wants)) * 57.3f);
        Check(3241, puts == 0 && HrLen(HrTurn(x, wants)) < 0.1f, "the friend turns their gun right round: the copy goes with it once, and isn't put back again and again");
    }
    {   // something turns it round and round: the pull alone takes the shortest way each time, and never gets it back (HELDSPIN_OFF)
        const bool on = !getenv("HELDSPIN_OFF"); const float st = 1 / 90.f; const Pose there = At(0, 0, 0); const HeldAt t = {0, there, there, {0, 0, 0}, false};
        auto shoved = [&](float rate, float upTo, int* puts) { HeldBody b; Pose x = there; float away = 0; for (int i = 0; i < 90; i++) { HeldPull f = HeldForce(b, x, {0, 0, 0}, {0, 0, 0}, t, t, 1, st, kHeldMost, st, 1, on); if (f.put) x = f.at, ++*puts; else if (HrLen(HrTurn(there, x)) < upTo) HrTurnBy(x, {0, 0, rate * st}); away += HrLen(HrTurn(there, x)) > 1.2f ? st : 0; } return away; };
        int spun = 0, held = 0; const float away = shoved(20, 9, &spun); shoved(20, 0.9f, &held); printf("  (spun at 20 rad/s: put right %d times, %.2f s of 1 far round; pushed aside by 50 degrees: %d)\n", spun, away, held);
        Check(3170, spun > 0 && away < 0.7f && !held, "what the friend holds is turned round and round by something here: put right each time; only pushed aside: left to the pull");
    }
    {   // 3445-3447: theirs is stopped by a wall in their game, their hand 4 cm further in
        const bool on = !getenv("HELDALONE_OFF"); const float st = 1 / 90.f; const Pose is = At(0, 0, 0), wants = At(0.04f, 0, 0.3f); const HeldAt t = {0, wants, is, {0, 0, 0}, false};
        auto run = [&](float near) { HeldBody b; Pose x = is; int puts = 0; for (int i = 0; i < 180; i++) { const HeldAt a = on ? HeldTheirs(t, near) : t;
            HeldPull f = HeldForce(b, x, {0, 0, 0}, {0, 0, 0}, a, a, 1, st, kHeldMost, st); if (f.put) { x = f.at, puts++; continue; }
            x = HeldWant(x, f.v, f.w, {0, 0, 0}, st, 1); if (x.px > 0.002f) HrTurnBy(x, {0, x.px * 40, 0}), x.px = 0; } return puts; };
        const int alone = run(0), near = run(1); printf("  (at a wall for 2 s: put right %d times with nothing of yours near, %d with)\n", alone, near);
        Check(3445, alone == 0 && near > 0, "what a friend presses against a wall isn't flung round in your game while nothing of yours is near it");
        float n = 1; for (int i = 0; i < 45; i++) n = HeldNear(n, false, st); const float far = n; for (int i = 0; i < 12; i++) n = HeldNear(n, true, st);
        Check(3446, far == 0 && n == 1, "something of yours comes near: their hand's pull counts again within a tenth of a second or so");
        HeldFling f; HeldFlung(f, 10); const double a = f.until; HeldFlung(f, 11.1); const double b = f.until; HeldFlung(f, 30); Check(3447, a == 11 && fabs(b - 13.1) < 1e-6 && f.until == 31, "flung round: it goes through everything for a second, longer if it happens again");
    }
    {   // 3710, 3711: the tremble of their hand and the corners between the places told (HELDSMOOTH_OFF)
        const bool on = !getenv("HELDSMOOTH_OFF"); std::mt19937 r(7); std::uniform_real_distribution<float> u(-0.0004f, 0.0004f);
        auto look = [&](const HeldTrack& k, double t) { return (on ? HeldEven(k, t) : HeldLook(k, t)).is; };
        HeldTrack q; auto put = [&](HeldTrack& k, double t, float x, float y) { HeldAt a = {t, At(x, y), At(x, y), {0, 0, 0}, false}; HeldHear(k, &a, 1, -1); };
        double sum = 0, raw = 0; int n = 0; Pose w[2], o[2]; for (int i = 0; i < 24; i++) put(q, i / 60.0, u(r), u(r));
        for (double t = 0.03; t < 0.36; t += 1 / 90.0) { const Pose p = look(q, t), l = HeldLook(q, t).is; if (n >= 2) sum += hypot(p.px - 2 * w[0].px + w[1].px, p.py - 2 * w[0].py + w[1].py), raw += hypot(l.px - 2 * o[0].px + o[1].px, l.py - 2 * o[0].py + o[1].py); w[1] = w[0], w[0] = p, o[1] = o[0], o[0] = l, n++; }
        HeldTrack s; auto way = [](double t) { return 0.3 * sin(t * 14); }; for (int i = 0; i < 24; i++) put(s, i / 60.0, (float)way(i / 60.0), 0); double late = 0, most = 0; int m = 0;
        for (double t = 0.03; t < 0.36; t += 0.002, m++) { const double e = look(s, t).px - way(t), v = cos(t * 14); late += e * v, most = fmax(most, fabs(e)); }
        printf("  (a hand that holds still: uneven %.2f mm a picture, %.2f without; one that swings: %.1f mm off at most, %.2f ahead or behind)\n", sum / (n - 2) * 1000, raw / (n - 2) * 1000, most * 1000, late / m * 1000);
        Check(3710, sum < raw * 0.6, "a friend's gun held still trembles by less than their controller does"); Check(3711, most < 0.006 && fabs(late / m) < 0.0005, "...and one that swings is where they have it, not behind it");
        double jump = 0; Pose was = look(q, 0.30); for (double t = 0.3005; t < 0.40; t += 0.0005) { const Pose p = look(q, t); jump = fmax(jump, fabs(p.px - was.px)), was = p; } Check(3712, jump < 0.0002, "...also where the newest word ends: no jump there");
    }
    LooseChecks();
    FallenChecks();
    ChoiceChecks();
    printf("%s\n", g_fails ? "held: something is wrong" : "held: all well");
    return g_fails != 0;
}
