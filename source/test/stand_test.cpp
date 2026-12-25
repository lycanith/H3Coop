// 123: why the joiner's copy of a standing Sosig shook, and that it doesn't any more
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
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
#include "../src/stand_rules.h"

static int g_fails = 0;
static void Check(int nr, bool ok, const char* what) { printf("  %d: %-74s %s\n", nr, what, ok ? "OK" : "FAIL"); g_fails += !ok; }

static const float kHalf = 0.2f, kMass = 20.f, kInertia = kMass * 0.16f / 12 + kMass * 0.0121f / 4;
struct Rod { float x = 0, y = 0, a = 0, vx = 0, vy = 0, w = 0; };  // seen from the side: place, lean, speeds
static Pose Of(const Rod& r) { return {r.x, r.y, 0, 0, 0, sinf(r.a / 2), cosf(r.a / 2)}; }
struct Body {
    Rod r[4];            // 0 the foot end, 2 the core, 3 the head
    float feet = 0, lean = 0, leanTo = 0, stiff = 25, damp = 0.5f;
    double leanAt = 0;
    float cx = 0, cy = 0, ca = 0;  // coreTarget
    void Start(float at) { feet = at; for (int i = 0; i < 4; i++) r[i].x = at, r[i].y = 0.3f + 0.4f * i; Target(0, 0, nullptr); }
    void Target(double now, float dt, std::mt19937* rnd) {  // SosigBody.BodyUpdate, each frame
        if (rnd && now > leanAt) leanTo = ((*rnd)() % 2001 / 1000.f - 1) * 0.1f, leanAt = now + 2 + (*rnd)() % 3000 / 1000.0;
        lean += (leanTo - lean) * fminf(1, 4 * dt);
        cx = feet, cy = 1.1f, ca = lean;
    }
    void Hold(float dt) {  // SosigBody.BodyPhysics, each step: numbers from the game's code
        Rod& c = r[2];
        float wx = (cx - c.x) * dt * 4500, wy = (cy - c.y) * dt * 4500, dx = wx - c.vx, dy = wy - c.vy, l = sqrtf(dx * dx + dy * dy), most = 500 * dt;
        if (l > most) dx *= most / l, dy *= most / l;
        c.vx += dx, c.vy += dy;
        float ww = (ca - c.a) * 57.29578f * dt * 30, dw = ww - c.w;
        c.w += fmaxf(-most, fminf(most, dw));
    }
    void Step(float dt) {
        const float k = stiff * stiff * (kInertia + kMass * kHalf * kHalf), cd = 2 * damp * stiff * (kInertia + kMass * kHalf * kHalf);
        for (int i = 0; i < 4; i++) r[i].vy -= 9.81f * dt * (i != 2);
        float held[3] = {};
        for (int it = 0; it < 12; it++)
            for (int i = 0; i < 3; i++) {
                Rod &a = r[i], &b = r[i + 1];
                // the spring that straightens it (implicit, as PhysX does)
                float g = dt * (cd + dt * k), soft = 1 / g, rel = b.w - a.w, off = b.a - a.a;
                float j = -(rel + off * dt * k * soft + held[i] * soft) / (2 / kInertia + soft);
                held[i] += j, a.w -= j / kInertia, b.w += j / kInertia;
                // held together at the joint
                float ax = -sinf(a.a) * kHalf, ay = cosf(a.a) * kHalf, bx = sinf(b.a) * kHalf, by = -cosf(b.a) * kHalf;
                float ex = b.x + bx - a.x - ax, ey = b.y + by - a.y - ay;
                float vx = b.vx - b.w * by - a.vx + a.w * ay + ex * 0.2f / dt, vy = b.vy + b.w * bx - a.vy - a.w * ax + ey * 0.2f / dt;
                float m = 2 / kMass, xx = m + (ay * ay + by * by) / kInertia, yy = m + (ax * ax + bx * bx) / kInertia, xy = -(ax * ay + bx * by) / kInertia;
                float det = xx * yy - xy * xy, px = -(yy * vx - xy * vy) / det, py = -(xx * vy - xy * vx) / det;
                a.vx -= px / kMass, a.vy -= py / kMass, a.w -= (ax * py - ay * px) / kInertia;
                b.vx += px / kMass, b.vy += py / kMass, b.w += (bx * py - by * px) / kInertia;
            }
        for (Rod& q : r) q.x += q.vx * dt, q.y += q.vy * dt, q.a += q.w * dt;
    }
};
struct Sent { double at; Pose p[4]; };
struct Result { float shake, bend, off, core; };  // mm from step to step beyond an even motion; degrees; mm from the host's
enum { ALONE, BEFORE, NOW };
// What pulls against what: each taken away by itself from the way it was (the table: stand_test x)
struct Without { bool steps, lean, feet, core, gate; };  // the network's steps; its own slouch; its feet 3 cm off; the mod's pull on the core; the 3 cm
static Without g_no = {};
// walk: the host's walks (m/s); hit: the joiner hits the head at 6 s
static Result Run(int how, float stiff, float damp, int hz, unsigned seed, float walk = 0, bool shaky = false, float* hitKept = nullptr) {
    std::mt19937 rnd(seed), rndH(seed * 7 + 1);
    Body h, j;
    h.stiff = j.stiff = stiff, h.damp = j.damp = damp;
    h.Start(0), j.Start(g_no.feet ? 0 : 0.031f);  // the feet: as in the log, just outside the 3 cm the steering leaves
    std::deque<Sent> air;
    Pose have[4], was[4];
    double haveAt = -1, sendAt = 0, now = 0, frame = 0, hostStep = 0, hitAt = hitKept ? 6 : 1e9;
    const float dt = 1.f / hz, hd = 1.f / 90;
    Stand s = {};
    double shake = 0, n = 0, bend = 0, off = 0, core = 0, calm = 0;
    float before = 0;
    float px[4][3] = {};
    int steps = 0;
    while (now < 14) {
        now += dt;
        for (; hostStep < now; hostStep += hd) {
            h.feet += walk * hd;
            h.Target(hostStep, hd, &rndH), h.Hold(hd), h.Step(hd);
            if (hostStep >= sendAt) {
                Sent p = {hostStep + 0.028 + rnd() % 9 / 1000.0, {}};
                for (int i = 0; i < 4; i++) {
                    p.p[i] = Of(h.r[i]);
                    p.p[i].px = h.r[0].x + (int)((h.r[i].x - h.r[0].x) * 1000) / 1000.f, p.p[i].py = h.r[0].y + (int)((h.r[i].y - h.r[0].y) * 1000) / 1000.f;
                    p.p[i].qz = (int)(p.p[i].qz * 32767) / 32767.f, p.p[i].qw = (int)(p.p[i].qw * 32767) / 32767.f;
                }
                air.push_back(p), sendAt = hostStep + 0.05;
            }
        }
        while (!air.empty() && air.front().at <= now) memcpy(was, have, sizeof(was)), memcpy(have, air.front().p, sizeof(have)), haveAt = now, air.pop_front();
        bool stopped = now - hitAt >= 0 && now - hitAt < 0.4;
        const Vec3 along = {walk, 0, 0};
        const float lead = haveAt < 0 ? 0 : (float)fmin(now - haveAt, 0.25);
        // a frame: none, one or two for a step
        if (now >= frame) {
            frame = now + dt * (0.6 + rnd() % 80 / 100.0) - dt * 0.5;
            float to = h.feet;
            if (g_no.feet) j.feet = to;
            j.feet += walk * dt + (fabsf(to - j.feet) > 0.03f ? (to - j.feet) * 4 * dt * (fabsf(to - j.feet) - 0.03f) / fabsf(to - j.feet) : 0);
            j.Target(now, dt, &rnd);
            if (g_no.lean) j.ca = h.ca;
            if (how == BEFORE && haveAt > 0 && !stopped)
                for (int i = 0; i < 4; i++) {  // DriveBody as it was
                    Rod& r = j.r[i];
                    if (g_no.core && i == 2) continue;
                    if (g_no.steps) have[i] = Of(h.r[i]);
                    float dx = have[i].px + walk * lead * !g_no.steps - r.x, dy = have[i].py - r.y, d = sqrtf(dx * dx + dy * dy);
                    if (d < 0.03f && !g_no.gate) continue;
                    r.vx = dx * 8 + walk, r.vy = dy * 8;
                    r.w = 16 * sinf((2 * atan2f(have[i].qz, have[i].qw) - r.a) / 2);
                }
        }
        if (how == NOW && haveAt > 0) {  // hk_BodyPhysics
            Pose goal = have[2];
            goal.px += walk * lead;
            StandStep(s, Of(j.r[2]), goal, along, stopped ? 0 : now - hitAt >= 0 && now - hitAt < 1 ? kStandGentle : kStandQuick, dt);
            float cx = j.cx, cy = j.cy, ca = j.ca;
            Vec3 ask = StandAsk(s, dt);
            j.cx = ask.x, j.cy = ask.y, j.ca = 2 * atan2f(s.q.z, s.q.w);
            j.Hold(dt);
            j.cx = cx, j.cy = cy, j.ca = ca;
            for (int i = 0; i < 4 && !stopped; i++) {
                if (i == 2) continue;
                Quat in = QInv({have[2].qx, have[2].qy, have[2].qz, have[2].qw});
                Vec3 at = StPlace(s, QRot(in, {have[i].px - have[2].px, have[i].py - have[2].py, 0}));
                Quat q = QMul(s.q, QMul(in, {have[i].qx, have[i].qy, have[i].qz, have[i].qw}));
                Vec3 v = {j.r[i].vx, j.r[i].vy, 0}, w = {0, 0, j.r[i].w};
                if (StandPart(Of(j.r[i]), {at.x, at.y, at.z, q.x, q.y, q.z, q.w}, along, 1, dt, &v, &w)) j.r[i].vx = v.x, j.r[i].vy = v.y, j.r[i].w = w.z;
            }
        } else j.Hold(dt);
        if (hitKept && now >= hitAt && now < hitAt + dt) j.r[3].vx += 3, before = j.r[3].x - j.r[2].x;
        j.Step(dt);
        if (shaky && now > 5 && now < 5 + 0.2 && steps % 4 == 0) printf("   %.3f: %.1f %.1f\n", now, j.r[0].x * 1000, j.r[0].a * 57.3);
        steps++;
        if (hitKept && now > hitAt && now < hitAt + 0.25) *hitKept = fmaxf(*hitKept, (j.r[3].x - j.r[2].x - before) * 1000);
        if (fabsf(h.leanTo - h.lean) > 0.002f) calm = now + 1;  // while it changes how it slouches, the copy is a moment behind
        for (int i = 0; i < 4; i++) {
            float a2 = j.r[i].x - 2 * px[i][0] + px[i][1];
            px[i][1] = px[i][0], px[i][0] = j.r[i].x;
            if (now > 4 && now < 13.9 && i != 2) shake += a2 * a2 * 1e6, n++;
            if (now > 4 && now > calm) off = fmax(off, fabs(j.r[i].x - h.r[i].x + walk * 0.03) * 1000);
        }
        if (now > 4 && now > calm) bend = fmax(bend, fabs(j.r[2].a - j.r[0].a - (h.r[2].a - h.r[0].a)) * 57.3), core = fmax(core, fabs(j.r[2].a - h.r[2].a) * 57.3);
    }
    return {(float)sqrt(shake / n) * (hz / 90.f) * (hz / 90.f), (float)bend, (float)off, (float)core};
}
// 29: a dizzy one, seen from the side
struct Reel { float host, copy, bobHost, bobCopy, off, jerk; };
struct Reeler {
    Body b;
    float v = 0, lean = 0, tick = 0;
    void Feet(float speed, float dt) {
        float was = v;
        v = speed, b.feet += v * dt;
        float a = (v - was) / dt, to = 0.7f * v + 0.3f * fmaxf(-8, fminf(8, a));
        lean += (to - lean) * fminf(1, 5 * dt), tick += dt * (0.8f + fabsf(v)) * 2.5f;
        b.cx = b.feet, b.cy = 1.1f + 0.06f * sinf(tick * 3.1416f) * fminf(1, fabsf(v));
        b.ca = -fmaxf(-20, fminf(20, 6 * lean)) / 57.3f;
    }
};
static Reel RunDizzy(bool own, float quick, unsigned seed) {
    std::mt19937 rnd(seed);
    Reeler h, j;
    h.b.Start(0), j.b.Start(0.05f);
    j.tick = 0.7f;
    std::deque<Sent> air;
    std::deque<float> vel;
    Pose have[4] = {};
    double haveAt = -1, sendAt = 0;
    const float dt = 1 / 90.f;
    Stand s = {};
    StandOwn o = {};
    Reel r = {};
    float evenH = 0, evenJ = 0, upH = 0, upJ = 0, noise = 0, to = 0, hostV = 0, last[2] = {};
    int n = 0;
    for (double now = 0; now < 30; now += dt) {
        if (fmod(now, 0.45) < dt) to = ((int)(rnd() % 2001) - 1000) / 1000.f * 2.2f;
        noise += (to - noise) * fminf(1, 6 * dt);
        h.Feet(noise, dt), h.b.Hold(dt), h.b.Step(dt);
        vel.push_back(noise);
        if (vel.size() > 12) hostV = vel.front(), vel.pop_front();
        if (now >= sendAt) {
            Sent p = {now + 0.12 + rnd() % 9 / 1000.0, {}};
            for (int i = 0; i < 4; i++) p.p[i] = Of(h.b.r[i]);
            air.push_back(p), sendAt = now + 0.05;
        }
        while (!air.empty() && air.front().at <= now) memcpy(have, air.front().p, sizeof(have)), haveAt = now, air.pop_front();
        if (haveAt < 0) continue;
        const float lead = (float)fmin(now - haveAt, 0.25);
        Pose goal = have[2], out;
        goal.px += hostV * lead;
        j.Feet(hostV + (have[2].px + hostV * lead - j.b.feet) * 3, dt);
        StandStep(s, Of(j.b.r[2]), goal, {hostV, 0, 0}, quick, dt);
        Pose mine = {j.b.cx, j.b.cy, 0, 0, 0, sinf(j.b.ca / 2), cosf(j.b.ca / 2)};
        Vec3 ask = StandAsk(s, dt);
        Stand on = s;
        float help = quick > 0 ? 1 : 0;
        if (own && StandSway(o, s, mine, goal, true, quick, dt, &out)) {
            on.p = {out.px, out.py, 0}, on.q = {0, 0, out.qz, out.qw}, help *= 1 - o.share;
            ask = {on.p.x + (ask.x - s.p.x) * (1 - o.share), on.p.y + (ask.y - s.p.y) * (1 - o.share), 0};
        }
        j.b.cx = ask.x, j.b.cy = ask.y, j.b.ca = 2 * atan2f(on.q.z, on.q.w);
        j.b.Hold(dt);
        for (int i = 0; i < 4 && help > 0; i++) {
            if (i == 2) continue;
            Quat in = QInv({have[2].qx, have[2].qy, have[2].qz, have[2].qw});
            Vec3 at = StPlace(on, QRot(in, {have[i].px - have[2].px, have[i].py - have[2].py, 0}));
            Quat q = QMul(on.q, QMul(in, {have[i].qx, have[i].qy, have[i].qz, have[i].qw}));
            Vec3 v = {j.b.r[i].vx, j.b.r[i].vy, 0}, w = {0, 0, j.b.r[i].w};
            if (StandPart(Of(j.b.r[i]), {at.x, at.y, 0, q.x, q.y, q.z, q.w}, {hostV, 0, 0}, help, dt, &v, &w)) j.b.r[i].vx = v.x, j.b.r[i].vy = v.y, j.b.r[i].w = w.z;
        }
        j.b.Step(dt);
        // the lean: head against core; the bob: the core up and down
        const float a = h.b.r[3].x - h.b.r[2].x, b = j.b.r[3].x - j.b.r[2].x;
        evenH += (a - evenH) * dt * 2, evenJ += (b - evenJ) * dt * 2, upH += (h.b.r[2].y - upH) * dt * 2, upJ += (j.b.r[2].y - upJ) * dt * 2;
        if (now > 3) {
            r.host += (a - evenH) * (a - evenH), r.copy += (b - evenJ) * (b - evenJ), n++;
            r.bobHost += (h.b.r[2].y - upH) * (h.b.r[2].y - upH), r.bobCopy += (j.b.r[2].y - upJ) * (j.b.r[2].y - upJ);
            r.off += fabsf(j.b.r[2].x - goal.px);
            r.jerk = fmaxf(r.jerk, fabsf(j.b.r[2].x - 2 * last[0] + last[1]) * 1000);
        }
        last[1] = last[0], last[0] = j.b.r[2].x;
    }
    return {sqrtf(r.host / n) * 1000, sqrtf(r.copy / n) * 1000, sqrtf(r.bobHost / n) * 1000, sqrtf(r.bobCopy / n) * 1000, r.off / n * 1000, r.jerk};
}
int main(int argc, char** argv) {
    bool show = argc > 1;
    if (show) {
        const struct { const char* what; Without no; } tries[] = {{"as it was", {}}, {"no steps from the network", {true}}, {"the host's slouch", {false, true}}, {"its feet exactly right", {false, false, true}},
            {"feet and slouch right", {false, true, true}}, {"the mod leaves the core alone", {false, false, false, true}}, {"pulled always, not only beyond 3 cm", {false, false, false, false, true}},
            {"feet, slouch, steps right", {true, true, true}}};
        for (auto& t : tries) {
            g_no = t.no;
            Result a = Run(BEFORE, 15, 0.5f, 120, 5), b = Run(BEFORE, 25, 0.5f, 120, 5);
            printf("before, %-36s shakes %.3f / %.3f mm, bent %.1f / %.1f deg, off %.0f / %.0f mm\n", t.what, a.shake, b.shake, a.bend, b.bend, a.off, b.off);
        }
        g_no = {};
    }
    float worstNow = 0, leastBefore = 1e9, worstAlone = 0, bendNow = 0, bendBefore = 0, offNow = 0, walkNow = 0, ratio = 1e9;
    for (int hz : {72, 90, 120})
        for (float stiff : {8.f, 15.f, 25.f, 40.f})
            for (float damp : {0.3f, 0.8f}) {
                Result a = Run(ALONE, stiff, damp, hz, 5), b = Run(BEFORE, stiff, damp, hz, 5), c = Run(NOW, stiff, damp, hz, 5), w = Run(NOW, stiff, damp, hz, 5, 1.2f), wb = Run(BEFORE, stiff, damp, hz, 5, 1.2f);
                if (show) printf("%3d Hz, joints %2.0f/%.1f: shakes alone %.3f before %.3f now %.3f mm; bent before %.1f now %.1f deg; off before %.0f now %.0f mm; walking: shakes before %.3f now %.3f, off %.0f %.0f\n",
                                 hz, stiff, damp, a.shake, b.shake, c.shake, b.bend, c.bend, b.off, c.off, wb.shake, w.shake, wb.off, w.off);
                worstNow = fmaxf(worstNow, c.shake), leastBefore = fminf(leastBefore, b.shake), worstAlone = fmaxf(worstAlone, a.shake);
                bendNow = fmaxf(bendNow, c.bend), bendBefore = fmaxf(bendBefore, b.bend), offNow = fmaxf(offNow, c.off), walkNow = fmaxf(walkNow, w.shake), ratio = fminf(ratio, b.shake / c.shake);
            }
    printf("shaking, mm from one step to the next: before at least %.3f, now at most %.3f (a Sosig left alone: %.3f), at least %.0f times less, walking %.3f\n", leastBefore, worstNow, worstAlone, ratio, walkNow);
    Check(1350, leastBefore > 0.2f, "123: pulled as before, a standing one shakes whatever its joints are like");
    Check(1351, worstNow < 0.07f && ratio > 7, "123: told where the host's core is, it doesn't");
    Check(1352, bendNow < 3 && bendBefore > 5, "123: it isn't bent more than the host's, as it was before");
    Check(1353, offNow < 25, "123: all its parts within 2.5 cm of the host's");
    float kept = 0, alone = 0;
    Run(NOW, 15, 0.5f, 90, 5, 0, false, &kept), Run(ALONE, 15, 0.5f, 90, 5, 0, false, &alone);
    if (show) printf("a blow moves the head by %.0f mm, by %.0f without the mod\n", kept, alone);
    Check(1354, kept > alone * 0.9f && alone > 50, "123: a blow of yours moves its head as far as without the mod");
    {   // turned about: the host's looks 170 degrees away from where ours does
        Stand s = {};
        auto yaw = [](float a) { return Pose{0, 1, 0, 0, sinf(a / 2), 0, cosf(a / 2)}; };
        float turned = 0, most = 0, last = 0;
        for (int i = 0; i < 270; i++) {
            StandStep(s, yaw(0), yaw(2.967f), {0, 0, 0}, kStandQuick, 1 / 90.f);
            float a = 2 * atan2f(s.q.y, s.q.w);
            turned += fabsf(a - last), last = a, most = fmaxf(most, StLen(s.w));
        }
        if (show) printf("turned about by %.0f degrees on the way to 170, at most %.1f rad/s\n", turned * 57.3f, most);
        Check(1355, fabsf(last - 2.967f) < 0.01f && turned < 3.0f, "112: the host's looks the other way: ours turns there once, without spinning on");
    }
    {
        float least = 1e9, glide = 0, bob = 1e9, flat = 0, off = 0, jerk = 0;
        for (unsigned seed : {5u, 9u, 21u})
            for (float quick : {kStandQuick, kStandGentle, 0.f}) {
                Reel a = RunDizzy(false, quick, seed), b = RunDizzy(true, quick, seed);
                if (show) printf("dizzy, quick %2.0f: leans about by %.0f mm at the host's, held %.0f, its own %.0f; bobs %.1f, %.1f, %.1f; off %.0f, %.0f; jerk %.1f, %.1f\n", quick, a.host, a.copy, b.copy, a.bobHost, a.bobCopy, b.bobCopy, a.off, b.off, a.jerk, b.jerk);
                least = fminf(least, b.copy / b.host), bob = fminf(bob, b.bobCopy / b.bobHost), jerk = fmaxf(jerk, b.jerk);
                if (quick < kStandQuick) glide = fmaxf(glide, a.copy / a.host), flat = fmaxf(flat, a.bobCopy / a.bobHost);
                if (quick > 0) off = fmaxf(off, b.off);
            }
        printf("29: a dizzy copy sways by at least %.2f of the host's, bobs by %.2f; while fought before: at most %.2f and %.2f; %.0f mm off on average, jerk %.1f mm\n", least, bob, glide, flat, off, jerk);
        Check(3300, glide < 0.8f && flat < 0.3f, "29: held as the host's, a dizzy one glides while you fight it");
        Check(3301, least > 0.6f && bob > 0.8f, "29: by its own game's sway it leans and bobs about as much as the host's");
        Check(3302, off < 120, "29: and stays within 12 cm of the host's place on average");
        Stand s = {};
        StandOwn o = {};
        Pose out, at = {0, 1, 0, 0, 0, 0, 1}, own = {0.1f, 1, 0, 0, 0, 0, 1}, prev = at;
        float step = 0;
        bool back = false;
        for (int i = 0; i < 270; i++) {  // it walks for a second, then stands: nothing jumps when its own sway comes in and goes
            StandStep(s, at, at, {0, 0, 0}, kStandQuick, 1 / 90.f);
            Pose is = StandSway(o, s, own, at, i < 90, kStandQuick, 1 / 90.f, &out) ? out : at;
            step = fmaxf(step, fabsf(is.px - prev.px)), prev = is, back = i > 150 && is.px == at.px;
        }
        Check(3303, step < 0.003f && back, "29: its own sway comes in and goes without a jump, and a standing one is held as before");
    }
    printf(g_fails ? "SOME FAILED\n" : "ALL OK\n");
    return g_fails != 0;
}
