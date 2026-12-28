// The friend's body as the game really runs it
// What hotdog_test's own PhysicsStep leaves out
struct RBody { Vec3 p, v, w, p0; Quat q, q0; };
static Vec3 RCross(Vec3 a, Vec3 c) { return {a.y * c.z - a.z * c.y, a.z * c.x - a.x * c.z, a.x * c.y - a.y * c.x}; }
static Quat RTurn(Quat q, Vec3 a) {
    float l = sqrtf(VDot(a, a)); if (l < 1e-9f) return q; float s = sinf(l / 2) / l; q = QMul({a.x * s, a.y * s, a.z * s, cosf(l / 2)}, q);
    l = sqrtf(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w); return {q.x / l, q.y / l, q.z / l, q.w / l};
}
static Vec3 g_headTo; static Quat g_headTurn; static bool g_headMoved = false;  // MovePosition/MoveRotation: done in the next step
static Vec3 g_was[4], g_is[4]; static Quat g_wasQ[4], g_isQ[4];                  // the last two steps (what's drawn is between them)
static bool g_shapes = false, g_inertiaSet = false; static const float kShapeR = 0.15f, kShapeH = 0.15f, kRub = 0.6f;
static T3* RealBone(int i) { return i == 3 ? g_clone.head : g_clone.bone[i]; }
static void RealStep(float dt) {
    const float kInvM = 1, kInvI = g_shapes || g_inertiaSet ? 37 : 20, kG = -5;  // per 20 kg; no shapes: the inertia is 1; a capsule: 0.54 about its middle
    RBody b[4]; T3* t[4];
    for (int i = 0; i < 4; i++) {
        t[i] = RealBone(i); b[i].p = b[i].p0 = t[i]->bp; b[i].q = b[i].q0 = t[i]->bq; b[i].v = t[i]->v; b[i].w = t[i]->w;
        g_was[i] = t[i]->bp, g_wasQ[i] = t[i]->bq;
        if (i == 3 || t[i]->kin) continue;
        b[i].v.y += kG * dt; for (float* x : {&b[i].v.x, &b[i].v.y, &b[i].v.z}) *x *= 1 - 0.4f * dt; for (float* x : {&b[i].w.x, &b[i].w.y, &b[i].w.z}) *x *= 1 - 0.6f * dt;
    }
    Vec3 to = g_headMoved ? g_headTo : b[3].p; Quat tq = g_headMoved ? g_headTurn : b[3].q; g_headMoved = false;
    b[3].v = {(to.x - b[3].p.x) / dt, (to.y - b[3].p.y) / dt, (to.z - b[3].p.z) / dt};
    { Quat d = QMul(tq, QInv(b[3].q)); float s = d.w < 0 ? -1 : 1, l = sqrtf(d.x * d.x + d.y * d.y + d.z * d.z), a = 2 * atan2f(l, d.w * s); s = l > 1e-7f ? s * a / l / dt : 0; b[3].w = {d.x * s, d.y * s, d.z * s}; }
    if (!t[0]->kin) {
        struct Row { int lo; Vec3 ra, rb, n; bool lin; float bias, soft, k; bool oneWay; int on; } R[3 * 8 + 18]; int nr = 0;  // v + soft * impulse = bias
        for (int i = 2; i >= 0; i--) {
            RBody &a = b[i], &u = b[i + 1]; Vec3 ra = QRot(a.q, g_joint[i].at), rb = QRot(u.q, g_joint[i].to);
            Vec3 gap = VAdd(VAdd(a.p, ra), VAdd(u.p, rb), -1);
            Vec3 ax[3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
            auto invMass = [&](Row& r) { Vec3 ca = r.lin ? RCross(r.ra, r.n) : r.n, cb = r.lin ? RCross(r.rb, r.n) : r.n; bool dyn = i + 1 < 3; return (r.lin ? kInvM * (dyn ? 2 : 1) : 0) + kInvI * (VDot(ca, ca) + (dyn ? VDot(cb, cb) : 0)); };
            Quat rel = QMul(QInv(u.q), a.q); if (rel.w < 0) rel = {-rel.x, -rel.y, -rel.z, -rel.w};
            Vec3 re = QRot(u.q, {2 * rel.x, 2 * rel.y, 2 * rel.z});  // how the lower one is turned against the upper, world
            for (Vec3 n : ax) {  // the drive: 5, 80, as acceleration, implicit
                Row r = {i, ra, rb, n}; float K = invMass(r); r.soft = K / (dt * (80 + 5 * dt)); r.k = 1 / (K + r.soft); r.bias = -5 * VDot(re, n) / (80 + 5 * dt); R[nr++] = r;
            }
            {   // swing: 10 degrees, then a soft limit
                Quat tw = {0, rel.y, 0, rel.w}; float l = sqrtf(tw.y * tw.y + tw.w * tw.w); tw = l > 1e-5f ? Quat{0, tw.y / l, 0, tw.w / l} : Quat{0, 0, 0, 1};
                Quat sw = QMul(rel, QInv(tw)); float sl = sqrtf(sw.x * sw.x + sw.z * sw.z), ang = 2 * atan2f(sl, fabsf(sw.w)), over = ang - 10 / 57.3f;
                if (over > 0 && sl > 1e-5f) { float s = sw.w < 0 ? -1 / sl : 1 / sl, kk = 250 / 20.f, c = 60 / 20.f; Row r = {i, ra, rb, QRot(u.q, {sw.x * s, 0, sw.z * s})}; r.soft = 1 / (dt * (c + dt * kk)); r.k = 1 / (invMass(r) + r.soft); r.bias = -kk * over / (c + dt * kk); r.oneWay = true; R[nr++] = r; }
            }
            { Row r = {i, ra, rb, QRot(u.q, {0, 1, 0})}; r.k = 1 / invMass(r); r.bias = -0.7f / dt * 2 * rel.y; R[nr++] = r; }  // twist: locked
            for (Vec3 n : ax) { Row r = {i, ra, rb, n, true}; r.k = 1 / invMass(r); r.bias = -0.7f / dt * VDot(gap, n); R[nr++] = r; }
        }
        if (g_shapes) for (int i = 0; i < 3; i++) for (float end : {-kShapeH, kShapeH}) {
            Vec3 c = VAdd(b[i].p, QRot(b[i].q, {0, end, 0})); float in = kShapeR - c.y; if (in < -0.02f) continue;
            Vec3 ra = VAdd(QRot(b[i].q, {0, end, 0}), {0, -kShapeR, 0}); int first = nr;
            for (Vec3 n : {Vec3{0, 1, 0}, Vec3{1, 0, 0}, Vec3{0, 0, 1}}) {
                Vec3 ca = RCross(ra, n); Row r = {i, ra, {}, n, true}; r.k = 1 / (kInvM + kInvI * VDot(ca, ca)); r.on = nr == first ? -1 : first + 1;
                r.bias = r.on > 0 ? 0 : in > 0.01f ? fminf(10, 0.7f * (in - 0.01f) / dt) : in < 0 ? in / dt : 0; R[nr++] = r;
            }
        }
        float imp[3 * 8 + 18] = {};
        auto solve = [&](bool biased) {
            for (int k = 0; k < nr; k++) {
                Row& r = R[k]; RBody &a = b[r.lo], &u = b[r.lo + 1]; bool dyn = r.lo + 1 < 3; float rel, d;
                if (r.on) {  // a shape on the floor: it pushes up, and rubs
                    rel = VDot(VAdd(a.v, RCross(a.w, r.ra)), r.n); d = r.k * ((biased || r.bias < 0 ? r.bias : 0) - rel);
                    float to = imp[k] + d, most = r.on > 0 ? kRub * imp[r.on - 1] : 1e9f; to = r.on > 0 ? fmaxf(-most, fminf(most, to)) : fmaxf(0, to); d = to - imp[k]; imp[k] = to;
                    a.v = VAdd(a.v, r.n, d * kInvM); a.w = VAdd(a.w, RCross(r.ra, r.n), d * kInvI); continue;
                }
                if (r.lin) rel = VDot(VAdd(VAdd(a.v, RCross(a.w, r.ra)), VAdd(u.v, RCross(u.w, r.rb)), -1), r.n); else rel = VDot(VAdd(a.w, u.w, -1), r.n);
                d = r.k * ((biased || r.soft > 0 ? r.bias : 0) - rel - r.soft * imp[k]); if (r.oneWay && imp[k] + d > 0) d = -imp[k];
                imp[k] += d;
                if (r.lin) { a.v = VAdd(a.v, r.n, d * kInvM); a.w = VAdd(a.w, RCross(r.ra, r.n), d * kInvI); if (dyn) u.v = VAdd(u.v, r.n, -d * kInvM), u.w = VAdd(u.w, RCross(r.rb, r.n), -d * kInvI); }
                else { a.w = VAdd(a.w, r.n, d * kInvI); if (dyn) u.w = VAdd(u.w, r.n, -d * kInvI); }
            } };
        for (int k = 0; k < 6; k++) solve(true);
        for (int i = 0; i < 3; i++) b[i].p = VAdd(b[i].p, b[i].v, dt), b[i].q = RTurn(b[i].q, {b[i].w.x * dt, b[i].w.y * dt, b[i].w.z * dt});
        solve(false);
    }
    b[3].p = to, b[3].q = tq;
    for (int i = 0; i < 4; i++) { t[i]->bp = b[i].p, t[i]->bq = b[i].q; if (i < 3) t[i]->v = b[i].v, t[i]->w = b[i].w; g_is[i] = b[i].p, g_isQ[i] = b[i].q; }
}
static void RealDraw(float part) {  // Rigidbody.interpolation: between the last two steps
    for (int i = 0; i < 4; i++) {
        Quat a = g_wasQ[i], c = g_isQ[i]; float s = a.x * c.x + a.y * c.y + a.z * c.z + a.w * c.w < 0 ? -1.f : 1.f;
        Quat q = {a.x + (s * c.x - a.x) * part, a.y + (s * c.y - a.y) * part, a.z + (s * c.z - a.z) * part, a.w + (s * c.w - a.w) * part}; float l = sqrtf(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
        SetW(RealBone(i), VAdd(g_was[i], VAdd(g_is[i], g_was[i], -1), part), {q.x / l, q.y / l, q.z / l, q.w / l});
    }
}
static void f_realMovePos(Il2CppObject* rb, Vec3 p, const MethodInfo*) { g_moves++; g_moveTarget = g_headTo = p; if (!g_headMoved) g_headTurn = ((T3*)rb)->bq; g_headMoved = true; }
static void f_realMoveRot(Il2CppObject* rb, Quat q, const MethodInfo*) { if (!g_headMoved) g_headTo = ((T3*)rb)->bp; g_headTurn = q; g_headMoved = true; }

// The friend: where they really are, as a smooth function of time (their own clock)
struct Mover { const char* what; float speed; int turn; float height; float low = 0; };  // low: down to there from 3.5 s on, up again at 6.5 (half a second each)
// turn: 0 no, 1 three quick rounds, 2 to and fro, 3 snaps of 45 degrees, 4 over the shoulder
static float Ease(float x) { return x <= 0 ? 0 : x >= 1 ? 1 : x * x * (3 - 2 * x); }
static float YawAt(const Mover& m, float t) {
    float s = t - 3;
    if (m.turn == 1) return 6 * 3.14159265f * Ease(s / 3.f);                                       // 3 rounds in 3 s (up to 540 degrees a second)
    if (m.turn == 2) return s < 0 || s > 6 ? 0 : 1.5f * sinf(s * 3.14159265f * 1.5f);              // +-86 degrees, 0.75 times a second
    if (m.turn == 3) { int k = (int)floorf(s / 0.4f) + 1; return s < 0 ? 0 : 0.785398f * (k > 16 ? 16 : k); }  // 16 snaps: two rounds
    if (m.turn == 4) return 1.4f * (Ease(s / 0.35f) - Ease((s - 1.5f) / 0.35f));
    return 0.06f * sinf(t * 5.5f);
}
// `moved`: up to when the game has moved them (their stick); `t`: up to when they've moved themselves (the headset)
static float WayAt(const Mover& m, float t) { return m.speed * (t < 1 ? 0 : t < 1.3f ? (t - 1) * (t - 1) / 0.6f : t - 1.15f); }
static void RealPose(const Mover& m, float t, Pose out[3], float moved = -1) {
    if (moved < 0) moved = t;
    float go = WayAt(m, moved), on = m.speed > 0 ? Ease((t - 1) / 0.5f) : 0.f;
    float yaw = YawAt(m, m.turn == 3 ? moved : t), pitch = 0.25f + 0.05f * on * sinf(t * 12);
    Quat q = QMul(YawQuat(yaw), {sinf(pitch / 2), 0, 0, cosf(pitch / 2)});
    Vec3 f = QRot(YawQuat(yaw), {0, 0, 1}), s = QRot(YawQuat(yaw), {1, 0, 0});
    float high = m.low > 0 ? m.height + (m.low - m.height) * (Ease((t - 3.5f) / 0.5f) - Ease((t - 6.5f) / 0.5f)) : m.height;
    Vec3 h = {0.02f * on * sinf(t * 6), high + 0.015f * on * sinf(t * 12), go};
    h = {h.x + f.x * 0.05f, h.y, h.z + f.z * 0.05f};  // the eyes are ahead of the neck
    out[0] = {h.x, h.y, h.z, q.x, q.y, q.z, q.w};
    for (int i = 0; i < 2; i++) { float k = i ? 0.2f : -0.2f; Vec3 p = {h.x + f.x * 0.3f + s.x * k, h.y - 0.4f + 0.01f * sinf(t * 3 + i), h.z + f.z * 0.3f + s.z * k}; out[1 + i] = {p.x, p.y, p.z, q.x, q.y, q.z, q.w}; }
}
struct Seen {
    float jerk[6], most[6];  // how much its speed changes from one picture to the next, cm/s (lowest, middle, upper, head, left, right hand)
    float lag[2], rough[2];  // head and left hand: behind the real one (ms), and how unevenly it follows (mm, rms)
    float lean, twist, bow;  // most, in degrees: a bone against upright, a bone's facing against the head's, a joint
    float bowAfter, twistAfter, apart, side;
    float deep, bowMid;      // how far a part's end was in the floor (cm); the most bent once it had settled (low: 4.5 to 6.5 s)
    float ahead, aside;      // how far the lowest part was ahead of the head, or to a side of it (cm, at the end)
};
static Seen Watch(const Mover& m, float jitter, float viewer = 90, float sender = 72, bool pic = false, float far = 0.02f, float lost = 0) {
    g_time = GameClock(); g_time.tried = true; g_track = FriendTrack(); setenv("GHOST54_TEST", "1", 1);
    H.mRbMovePos = MI(f_realMovePos); H.mRbMoveRot = MI(f_realMoveRot); Part(true); g_headMoved = false; srand(7);
    auto rnd = [] { return (float)rand() / RAND_MAX; };
    g_wallZ = 1e9f; g_bodyMask = 0; g_smoothInit = false; g_dog.needsPlace = true; g_dogGrinds = false; g_dogFloor = 0;
    struct Pk { float at, sent; Pose p[3]; }; std::vector<Pk> net; size_t got = 0;
    {   // the friend's game, beforehand
        // they were before the frame's last step, or in the last picture (KinematicCharacterSystem); told as SendState does
        double last = -9, fixed = 0, before = 0, ds = 1 / sender; float lastAt = 0; RigSeen seen; g_time.step = (float)ds;
        for (int k = 1; k < sender * 13; k++) {
            double now = k / sender * 1.0001 + 0.0015 * (rnd() - 0.5); bool stepped = false;
            while (fixed + ds <= now) fixed += ds, stepped = true;
            double moved = fmax(0, (stepped ? fixed : before) - ds);
            Pk p; p.sent = (float)now; RealPose(m, (float)now, p.p, (float)moved);
            Quat ry = YawQuat(m.turn == 3 ? YawAt(m, (float)moved) : 0); Vec3 o = QRot(ry, {0.3f, 0, 0.2f}); Pose rig = {-o.x, 0, WayAt(m, (float)moved) - o.z, ry.x, ry.y, ry.z, ry.w};
            if (now - before > 0 && TellDue(now, 1 / sender, last)) {
                if (!getenv("RIGAHEAD_OFF")) { Vec3 by = RigAhead(seen, rig, moved, now - ds, {p.p[0].px, p.p[0].py, p.p[0].pz}); for (Pose& x : p.p) x.px += by.x, x.py += by.y, x.pz += by.z; }
                p.at = fmaxf(lastAt, (float)now + far + jitter * rnd()); lastAt = p.at; if (!(lost > 0 && rnd() < lost)) net.push_back(p);
            }
            before = now;
        }
    }
    Pose told[3]; RealPose(m, 0, told); const Pose* tg[3] = {&told[0], &told[1], &told[2]};
    float d = 1 / viewer; double fixed = 0; Seen r = {}; int n = 0; std::vector<std::array<Vec3, 6>> drawn; std::vector<float> when; std::array<Vec3, 6> was, v; bool have = false; double before = 0;
    for (int k = 1; k < viewer * 12; k++) {
        double t = k / viewer * 1.0002 + (rnd() < 0.03f ? 0.003 : 0.0015 * (rnd() - 0.5)); /* her log: 3 frames in 100 took 3 ms longer */ float dt = (float)(t - before); before = t; int steps = 0;
        while (fixed + d <= t) { fixed += d; if (++steps > 2) continue; DogStep(fixed, d); RealStep(d); }
        g_time.frames = 100 + t; g_time.frameAt = t; g_time.count = 0;
        while (got < net.size() && net[got].at <= t) { memcpy(told, net[got].p, sizeof(told)); TrackHear(g_track, net[got].sent, told, g_time.frames); got++; }
        FollowFriend(tg, dt); DriveHotdog(g_smooth[0], g_smooth[1], g_smooth[2], nullptr, dt); RealDraw((float)((t - fixed) / d));
        std::array<Vec3, 6> c; for (int i = 0; i < 4; i++) c[i] = WPos(RealBone(i)); c[4] = WPos(g_clone.left); c[5] = WPos(g_clone.right);
        bool measured = t > 2.5 && t < 9.5;
        if (have && dt > 1e-5f) for (int i = 0; i < 6; i++) { Vec3 now = {(c[i].x - was[i].x) / dt, 0, (c[i].z - was[i].z) / dt}; if (measured) { float j = sqrtf((now.x - v[i].x) * (now.x - v[i].x) + (now.z - v[i].z) * (now.z - v[i].z)) * 100; r.jerk[i] += j; r.most[i] = fmaxf(r.most[i], j); if (!i) n++; } v[i] = now; }
        was = c; have = true; drawn.push_back(c); when.push_back((float)t);
        float lean = 0, tw = 0, bow = 0, ap = 0;
        for (int i = 0; i < 3; i++) {
            Quat q = WRot(RealBone(i)), u = WRot(RealBone(i + 1)), h = WRot(g_clone.head); lean = fmaxf(lean, acosf(fminf(1, QRot(q, {0, 1, 0}).y)) * 57.3f); bow = fmaxf(bow, acosf(fminf(1, VDot(QRot(q, {0, 1, 0}), QRot(u, {0, 1, 0})))) * 57.3f);
            Quat x = QMul(QInv(h), q); tw = fmaxf(tw, fabsf(2 * atan2f(x.y, x.w)) * 57.3f > 180 ? 360 - fabsf(2 * atan2f(x.y, x.w)) * 57.3f : fabsf(2 * atan2f(x.y, x.w)) * 57.3f);
            Vec3 e = VAdd(VAdd(WPos(RealBone(i)), QRot(q, g_joint[i].at)), VAdd(WPos(RealBone(i + 1)), QRot(u, g_joint[i].to)), -1); ap = fmaxf(ap, sqrtf(VDot(e, e)));
        }
        { float dp = 0; for (int i = 0; i < 3; i++) dp = fmaxf(dp, 0.12f - (WPos(RealBone(i)).y + QRot(WRot(RealBone(i)), {0, i ? g_joint[i - 1].to.y : -0.18f, 0}).y)); if (measured) r.deep = fmaxf(r.deep, dp * 100); }
        if (t > 4.5 && t < 6.5) r.bowMid = fmaxf(r.bowMid, bow);
        if (t > 11) { Vec3 e = QRot(QInv(YawQuat(YawAt(m, (float)t))), VAdd(c[0], c[3], -1)); r.ahead = e.z * 100, r.aside = fabsf(e.x) * 100; }
        if (measured) r.lean = fmaxf(r.lean, lean), r.twist = fmaxf(r.twist, tw), r.bow = fmaxf(r.bow, bow), r.apart = fmaxf(r.apart, ap);
        { Vec3 e = VAdd(c[0], c[3], -1); r.side = sqrtf(e.x * e.x + e.z * e.z); }
        if (t > 11) r.bowAfter = fmaxf(r.bowAfter, bow), r.twistAfter = fmaxf(r.twistAfter, tw);
        if (pic && k % 6 == 0 && t > 2.8 && t < 8) {  // seen from the head: right, ahead, up; cm
            Quat hy = YawQuat(YawAt(m, (float)t - 0.08f)); printf("    %.2f yaw %.0f:", t, YawAt(m, t) * 57.3f);
            for (int i = 2; i >= 0; i--) { Vec3 e = QRot(QInv(hy), VAdd(c[i], c[3], -1)); printf(" (%4.0f %4.0f %4.0f)", e.x * 100, e.z * 100, e.y * 100); }
            printf(" lean %.0f twist %.0f bow %.0f\n", lean, tw, bow);
        }
    }
    for (float& j : r.jerk) j /= n;
    if (m.speed > 0 && !m.turn) for (int w = 0; w < 2; w++) {  // how far behind along the way, then what's left of the difference
        // at an even speed a constant distance and a lag are the same: the lag is that distance over the speed
        double mz = 0; int c = 0; for (size_t i = 0; i < drawn.size(); i++) if (when[i] > 2.5f && when[i] < 9.5f) { Pose p[3]; RealPose(m, when[i], p, when[i] - 1 / sender); mz += p[w].pz - drawn[i][w ? 4 : 3].z; c++; }
        r.lag[w] = (float)(mz / c) / m.speed * 1000; double e = 0; for (size_t i = 0; i < drawn.size(); i++) if (when[i] > 2.5f && when[i] < 9.5f) { Pose p[3]; RealPose(m, when[i], p, when[i] - 1 / sender); double z = p[w].pz - drawn[i][w ? 4 : 3].z - mz / c; e += z * z; } r.rough[w] = (float)sqrt(e / c) * 1000;
    }
    g_time = GameClock(); g_track = FriendTrack();
    H.mRbMovePos = MI(f_movePos); H.mRbMoveRot = MI(f_moveRot); Part(false);
    return r;
}
static void Tell(const char* how, const Mover& m, const Seen& s) {
    printf("  %-26s %-9s jerk cm/s: lowest %5.1f (%3.0f) middle %5.1f (%3.0f) upper %5.1f (%3.0f) head %5.1f (%3.0f) hand %5.1f (%3.0f) | behind: head %.0f ms +-%.0f mm, hand %.0f ms +-%.0f mm | lean %.0f twist %.0f bow %.0f, after %.1f %.1f side %.2f, gap %.0f mm\n", m.what, how,
           s.jerk[0], s.most[0], s.jerk[1], s.most[1], s.jerk[2], s.most[2], s.jerk[3], s.most[3], s.jerk[4], s.most[4], s.lag[0], s.rough[0], s.lag[1], s.rough[1], s.lean, s.twist, s.bow, s.bowAfter, s.twistAfter, s.side, s.apart * 1000);
}

// Their head is low: crouching, seated, lying
static void Low54() {
    printf("their head low (54):\n");
    auto check = [](bool ok, const char* what, float a, float b) { printf("  %s (%.1f, %.1f) %s\n", what, a, b, ok ? "OK" : "FAIL"); if (!ok) g_fail++; };
    int flips = g_dogFlips;
    const char* does[] = {"still", "walking", "3 quick rounds", "to and fro", "16 snaps", "walking, rounds"};
    for (float h : {1.7f, 1.4f, 1.1f, 0.8f, 0.5f}) {
        Seen most = {}; float aside = 0, ahead = -99;
        for (int k = 0; k < 6; k++) {
            char what[64]; snprintf(what, sizeof(what), "%.1f m, %s", h, does[k]);
            Mover m = {what, k == 1 || k == 5 ? 1.4f : 0.f, k == 2 || k == 5 ? 1 : k == 3 ? 2 : k == 4 ? 3 : 0, h};
            Seen s = Watch(m, 0.015f); Tell("low", m, s); printf("      floor %.1f cm, lowest part ahead %.0f aside %.0f cm, %.0f %% long, laid %.2f\n", s.deep, s.ahead, s.aside, g_dog.close * 100, g_dog.lay);
            most.bow = fmaxf(most.bow, s.bow), most.deep = fmaxf(most.deep, s.deep), most.apart = fmaxf(most.apart, s.apart), aside = fmaxf(aside, s.aside), ahead = fmaxf(ahead, s.ahead);
            for (int i = 0; i < 5; i++) most.jerk[i] = fmaxf(most.jerk[i], k == 1 ? s.jerk[i] : 0);
        }
        char what[128];
        float bow = h > 1.f ? 15.f : h > 0.6f ? 30.f : 60.f;
        snprintf(what, sizeof(what), "54: head at %.1f m, standing, walking, turning: the most a joint is bent (degrees)", h); check(most.bow < bow, what, most.bow, bow);
        snprintf(what, sizeof(what), "54: ...head at %.1f m: walking it goes along evenly (cm/s: upper part, head)", h); check(most.jerk[2] < 1.5f && most.jerk[3] < 1.5f, what, most.jerk[2], most.jerk[3]);
        snprintf(what, sizeof(what), "54: ...head at %.1f m: not in the floor, in one piece (cm)", h); check(most.deep < 3.f && most.apart < 0.02f, what, most.deep, most.apart * 100);
        snprintf(what, sizeof(what), "54: ...head at %.1f m: the lowest part under them or behind, never to a side (cm)", h); check(aside < 8.f && ahead < 8.f, what, aside, ahead);
    }
    for (float low : {1.1f, 0.8f, 0.5f}) for (float speed : {0.f, 1.4f}) {
        char what[128]; snprintf(what, sizeof(what), "down to %.1f m and up%s", low, speed > 0 ? ", walking" : ""); Mover m = {what, speed, 0, 1.6f, low};
        Seen s = Watch(m, 0.015f, 90, 72, getenv("PIC") != nullptr); Tell("low", m, s); printf("      floor %.1f cm\n", s.deep);
        snprintf(what, sizeof(what), "54: down to %.1f m and up again%s: bent while low, and after", low, speed > 0 ? " while walking" : ""); check(s.bowMid < (low > 1 ? 15 : low > 0.6f ? 30 : 50) && s.bowAfter < 8 && g_dog.close == 1, what, s.bowMid, s.bowAfter);
        snprintf(what, sizeof(what), "54: ...no jerks (most, lowest and upper part, cm/s a frame)"); check(s.most[0] < (low > 0.6f ? 45 : 100) && s.most[2] < 20 && s.deep < 6, what, s.most[0], s.most[2]);  // to 0.5 m: 1.1 m down in half a second
    }
    { Seen s = Watch({"0.35 m, still", 0, 0, 0.35f}, 0.015f); Tell("low", {"0.35 m, still", 0, 0, 0.35f}, s); check(s.most[0] < 2 && s.deep < 3, "54: head at 0.35 m (lying): it lies still (most, cm/s a frame; in the floor)", s.most[0], s.deep); }
    check(g_dogFlips == flips, "54: ...and never upside down", g_dogFlips - flips, 0);
    {   // somebody on the other side of the world: 150 ms on the way, up to 45 more, 2 packets in 100 lost
        Mover m = {"far away, walking", 1.4f, 0, 1.6f}; const Seen n = Watch(m, 0.015f), s = Watch(m, 0.045f, 90, 72, false, 0.15f, 0.02f); Tell("near", m, n); Tell("far", m, s);
        check(s.jerk[2] < 2.f && s.jerk[3] < 2.f && s.jerk[4] < 3.f && s.rough[0] < 12.f, "3101: far away: they walk evenly all the same (cm/s a frame: head, hand)", s.jerk[3], s.jerk[4]);
        check(s.lag[0] - n.lag[0] > 100 && s.lag[0] - n.lag[0] < 230, "3102: ...only later: by the way, and little more (ms)", s.lag[0] - n.lag[0], n.lag[0]); }
}

// The game's own mirror, moved by the same head
struct Shape { float side, bend[3], lean[3], height[3], z[3], x[3]; };  // how far the lowest part is to a side; joints and parts, top first; degrees
static Shape ShapeNow() {
    Shape s = {}; Vec3 h = WPos(g_clone.head), c = WPos(g_clone.bone[0]); s.side = sqrtf((c.x - h.x) * (c.x - h.x) + (c.z - h.z) * (c.z - h.z));
    for (int k = 0; k < 3; k++) { Vec3 a = QRot(WRot(RealBone(3 - k)), {0, 1, 0}), b = QRot(WRot(RealBone(2 - k)), {0, 1, 0}); s.bend[k] = acosf(fminf(1, VDot(a, b))) * 57.3f; s.lean[k] = acosf(fminf(1, b.y)) * 57.3f; s.height[k] = WPos(RealBone(2 - k)).y; s.z[k] = WPos(RealBone(2 - k)).z - h.z; s.x[k] = WPos(RealBone(2 - k)).x - h.x; }
    return s;
}
// `where`: the head at a time; `mirror`: the game's, or the friend's body as the mod has it
template <class F> static void Mirrored(bool mirror, float secs, F where, std::vector<Shape>* out, float every = 0.5f) {
    g_time = GameClock(); g_time.tried = true; g_track = FriendTrack(); setenv("GHOST54_TEST", "1", 1);
    H.mRbMovePos = MI(f_realMovePos); H.mRbMoveRot = MI(f_realMoveRot); Part(true); g_headMoved = false; g_shapes = mirror || g_dog.shapes;
    g_wallZ = 1e9f; g_bodyMask = 0; g_smoothInit = false; g_dog.needsPlace = true; g_dogGrinds = false; g_dogFloor = 0;
    const float d = 1 / 90.f; float next = 0;
    for (int k = 0; k * d < secs; k++) {
        Pose h = where(k * d), l = h, r = h;
        if (!k) {
            Vec3 ref = g_dog.headRef; float back = g_cfg.bodyBack, down = g_cfg.bodyDown; if (mirror) g_dog.headRef = {0, -ref.y, -ref.z}, g_cfg.bodyBack = g_cfg.bodyDown = 0;
            DriveHotdog(h, l, r, nullptr, 1.f); g_dog.headRef = ref, g_cfg.bodyBack = back, g_cfg.bodyDown = down; for (int i = 0; i < 4; i++) g_was[i] = g_is[i] = RealBone(i)->bp, g_wasQ[i] = g_isQ[i] = RealBone(i)->bq;
        }
        if (mirror) { Quat q = {h.qx, h.qy, h.qz, h.qw}; f_realMovePos((Il2CppObject*)g_clone.head, VAdd({h.px, h.py, h.pz}, QRot(q, g_dog.headRef), -1), nullptr); f_realMoveRot((Il2CppObject*)g_clone.head, q, nullptr); }
        else { g_smooth[0] = h; g_smoothInit = true; DriveHotdog(h, l, r, nullptr, d); }
        RealStep(d); RealDraw(1);
        if (k * d >= next) out->push_back(ShapeNow()), next += every;
    }
    g_shapes = false; g_time = GameClock(); g_track = FriendTrack(); H.mRbMovePos = MI(f_movePos); H.mRbMoveRot = MI(f_moveRot); Part(false);
}
static void Study() {
    struct Way { const char* what; std::function<Pose(float)> at; };
    auto pose = [](float x, float y, float z, float yaw, float pitch) { Quat q = QMul(YawQuat(yaw), {sinf(pitch / 2), 0, 0, cosf(pitch / 2)}); return Pose{x, y, z, q.x, q.y, q.z, q.w}; };
    std::vector<Way> ways;
    for (float h : {1.4f, 1.1f, 0.8f, 0.5f}) ways.push_back({strdup(Fmt("down to %.1f m in a second, 10 degrees down", h).c_str()), [=](float t) { return pose(0, 1.6f + (h - 1.6f) * Ease(t - 1), 0, 0, 0.17f); }});
    ways.push_back({"0.4 m aside in 0.4 s", [=](float t) { return pose(0.4f * Ease((t - 1) / 0.4f), 1.6f, 0, 0, 0.1f); }});
    ways.push_back({"to and fro, 20 cm, 2 s", [=](float t) { return pose(0.2f * sinf(t * 3.14159f), 1.5f, 0, 0, 0.1f); }});
    ways.push_back({"low (1.0), then a full turn in 2 s", [=](float t) { return pose(0, 1.6f - 0.6f * Ease(t - 1), 0, 6.2832f * Ease((t - 3) / 2), 0.17f); }});
    ways.push_back({"stick: 1.4 m/s for 3 s", [=](float t) { return pose(0, 1.6f, t < 1 ? 0 : t < 4 ? 1.4f * (t - 1) : 4.2f, 0, 0.1f); }});
    for (const Way& w : ways) for (int m = 1; m >= 0; m--) {
        std::vector<Shape> s; Mirrored(m, 9, w.at, &s, 1);
        printf("%-44s %s\n", w.what, m ? "the mirror" : "the friend");
        for (size_t i = 0; i < s.size(); i++) printf("   %zu s: %3.0f cm aside, joints %3.0f %3.0f %3.0f, parts lean %3.0f %3.0f %3.0f, middles (side ahead up) %3.0f %3.0f %3.0f | %3.0f %3.0f %3.0f | %3.0f %3.0f %3.0f\n", i, s[i].side * 100, s[i].bend[0], s[i].bend[1], s[i].bend[2], s[i].lean[0], s[i].lean[1], s[i].lean[2], s[i].x[0] * 100, s[i].z[0] * 100, s[i].height[0] * 100, s[i].x[1] * 100, s[i].z[1] * 100, s[i].height[1] * 100, s[i].x[2] * 100, s[i].z[2] * 100, s[i].height[2] * 100);
    }
}
static void AsMirror54() {
    printf("the friend's body beside the mirror (54):\n");
    auto check = [](bool ok, const char* what, float a, float b) { printf("  %s (%.1f, %.1f) %s\n", what, a, b, ok ? "OK" : "FAIL"); if (!ok) g_fail++; };
    auto pose = [](float x, float y, float z, float yaw, float pitch) { Quat q = QMul(YawQuat(yaw), {sinf(pitch / 2), 0, 0, cosf(pitch / 2)}); return Pose{x, y, z, q.x, q.y, q.z, q.w}; };
    int n = 1700; g_dogFlips = 0;
    for (float h : {1.1f, 0.8f, 0.4f}) {
        float bend[2] = {}, side[2] = {}, deep = 0, apart = 0;
        for (int m = 1; m >= 0; m--) {
            std::vector<Shape> v; Mirrored(m, 7, [=](float t) { return pose(0.15f * sinf(t), 1.6f + (h - 1.6f) * Ease(t - 1), 0, 0, 0.17f); }, &v, 0.25f);
            int k = 0; for (size_t i = 12; i < v.size(); i++, k++) { bend[m] += v[i].bend[0] + v[i].bend[1] + v[i].bend[2], side[m] += v[i].side * 100; if (!m) for (int j = 0; j < 3; j++) deep = fmaxf(deep, 0.02f - v[i].height[j]); }
            bend[m] /= k, side[m] /= k;
        }
        char what[128]; const float full = g_dog.halfUp * g_dog.scale * 2;
        for (int i = 0; i < 3; i++) { Vec3 a = WPos(RealBone(i)), b = WPos(RealBone(i + 1)), ja = VAdd(a, QRot(WRot(RealBone(i)), {0, full / 2, 0})), jb = VAdd(b, QRot(WRot(RealBone(i + 1)), {0, full / 2, 0}), -1), d = VAdd(ja, jb, -1); apart = fmaxf(apart, sqrtf(VDot(d, d))); }
        snprintf(what, sizeof(what), "%d: head at %.1f m: it folds as the mirror's does (degrees, all joints: ours, mirror)", n++, h); check(bend[0] > bend[1] * (g_dog.shapes ? 0.7f : 0.3f) && bend[0] < bend[1] * 1.4f, what, bend[0], bend[1]);
        snprintf(what, sizeof(what), "%d: ...and swings out from under the head as far (cm: ours, mirror)", n++); check(side[0] > side[1] * 0.5f && side[0] < side[1] * 1.7f, what, side[0], side[1]);
        snprintf(what, sizeof(what), "%d: ...every part keeps its length, none in the floor (%% long, cm apart)", n++); check(g_dog.close == 1 && g_dog.lay == 0 && apart < 0.03f && deep <= 0, what, g_dog.close * 100, apart * 100);
    }
    {   // up again in a moment
        std::vector<Shape> v; Mirrored(false, 8, [=](float t) { return pose(0, t < 1 ? 1.6f : t < 4 ? 0.5f : 0.5f + 1.1f * Ease((t - 4) / 0.3f), 0, 0, 0.1f); }, &v, 0.25f);
        Shape& e = v.back(); check(e.bend[0] + e.bend[1] + e.bend[2] < 25 && e.side < 0.2f && !g_dogFlips, "1709: jumping up from the floor: straight again after it, never upside down", e.bend[0] + e.bend[1] + e.bend[2], e.side * 100);
    }
    {   // seen for the first time while they lie: it starts folded, not shot out of the floor
        std::vector<Shape> v; Mirrored(false, 3, [=](float) { return pose(0, 0.6f, 0, 0, 0.1f); }, &v, 0.1f); float up = 0; for (auto& x : v) for (float y : x.height) up = fmaxf(up, y);
        check(up < 0.75f, "1710: found lying down: nothing of it jumps up (highest part, m)", up, 0.75f);
    }
}
// 0.48: low down it goes to the back, no joint folded over, whatever they do; up again it stands as ever
static void Lean54() {
    printf("low down to the back (54, 0.48):\n");
    auto check = [](bool ok, const char* what, float a, float b) { printf("  %s (%.1f, %.1f) %s\n", what, a, b, ok ? "OK" : "FAIL"); if (!ok) g_fail++; };
    auto pose = [](float x, float y, float z, float yaw, float pitch) { Quat q = QMul(YawQuat(yaw), {sinf(pitch / 2), 0, 0, cosf(pitch / 2)}); return Pose{x, y, z, q.x, q.y, q.z, q.w}; };
    g_dogFlips = 0; char what[160];
    for (float h : {1.4f, 1.2f, 1.0f, 0.8f, 0.6f, 0.4f}) for (float pitch : {0.17f, 0.7f, -0.3f}) {
        std::vector<Shape> v; Mirrored(false, 7, [=](float t) { return pose(0.05f * sinf(t), 1.6f + (h - 1.6f) * Ease((t - 1) / 0.6f), 0, 0, pitch); }, &v, 0.1f);
        float bend = 0, x = 0, z = -9, deep = 9, moved = 0, order = 9; for (size_t i = 25; i < v.size(); i++) { for (int j = 0; j < 3; j++) { if (j) bend = fmaxf(bend, v[i].bend[j]), order = fminf(order, v[i].z[j - 1] - v[i].z[j]); x = fmaxf(x, fabsf(v[i].x[j])), deep = fminf(deep, v[i].height[j]); if (i > 35) moved = fmaxf(moved, fabsf(v[i].z[j] - v[i - 1].z[j])); } z = fmaxf(z, v[i].z[2]); }
        if (getenv("PIC")) { Shape& s = v.back(); printf("   head %.1f, %.1f down: joints %3.0f %3.0f %3.0f, parts lean %3.0f %3.0f %3.0f, behind %3.0f %3.0f %3.0f, up %3.0f %3.0f %3.0f\n", h, pitch, s.bend[0], s.bend[1], s.bend[2], s.lean[0], s.lean[1], s.lean[2], s.z[0] * 100, s.z[1] * 100, s.z[2] * 100, s.height[0] * 100, s.height[1] * 100, s.height[2] * 100); }
        if (getenv("PICLOW") && h < 0.5f && pitch < 0) for (size_t i = 8; i < v.size(); i++) { Shape& s = v[i]; printf("   L %.1f: joints %3.0f %3.0f %3.0f, lean %3.0f %3.0f %3.0f, behind %3.0f %3.0f %3.0f, aside %3.0f %3.0f %3.0f, up %3.0f %3.0f %3.0f\n", i * 0.1f, s.bend[0], s.bend[1], s.bend[2], s.lean[0], s.lean[1], s.lean[2], s.z[0] * 100, s.z[1] * 100, s.z[2] * 100, s.x[0] * 100, s.x[1] * 100, s.x[2] * 100, s.height[0] * 100, s.height[1] * 100, s.height[2] * 100); }
        snprintf(what, sizeof(what), "1750: head at %.1f m, looking %.0f degrees down: no joint of the body folded over (most, degrees), all to the back (cm)", h, pitch * 57.3f);
        check(bend < 45 && order > -0.02f && z < (h > 1.3f ? -0.02f : -0.3f), what, bend, z * 100);
        snprintf(what, sizeof(what), "1751: ...never to a side, not in the floor, and still (cm aside; cm in a tenth of a second)"); check(x < 0.1f && deep > 0.1f && moved < 0.01f, what, x * 100, moved * 100);
    }
    {   // down and up as fast as somebody can duck (2 m/s), ten times
        std::vector<Shape> v; Mirrored(false, 21, [=](float t) { float c = fmodf(t, 2); return pose(0, t > 20 ? 1.6f : 1.6f - 0.9f * (Ease(c / 0.45f) - Ease((c - 1) / 0.45f)), 0, 0, 0.1f); }, &v, 0.05f);
        if (getenv("PIC")) for (size_t i = 0; i < v.size() && i < 90; i++) { Shape& s = v[i]; printf("   T %.2f: joints %3.0f %3.0f %3.0f, lean %3.0f %3.0f %3.0f, behind %3.0f %3.0f %3.0f, aside %3.0f %3.0f %3.0f, up %3.0f %3.0f %3.0f\n", i * 0.05f, s.bend[0], s.bend[1], s.bend[2], s.lean[0], s.lean[1], s.lean[2], s.z[0] * 100, s.z[1] * 100, s.z[2] * 100, s.x[0] * 100, s.x[1] * 100, s.x[2] * 100, s.height[0] * 100, s.height[1] * 100, s.height[2] * 100); }
        float bend = 0; for (auto& s : v) bend = fmaxf(bend, fmaxf(s.bend[1], s.bend[2])); Shape& e = v.back(); check(bend < 75 && !g_dogFlips, "1752: down and up in under half a second, ten times: never a shrimp, never upside down", bend, g_dogFlips);
        std::vector<Shape> w; Mirrored(false, 8, [=](float t) { return pose(0, t < 1 ? 1.6f : t < 4 ? 0.5f : 0.5f + 1.1f * Ease((t - 4) / 0.3f), 0, 0, 0.1f); }, &w, 0.25f); e = w.back(); check(e.bend[0] + e.bend[1] + e.bend[2] < 25 && e.side < 0.2f, "1753: up again: straight under the head", e.bend[0] + e.bend[1] + e.bend[2], e.side * 100);
    }
    {   // they turn round while low: it comes along behind them
        std::vector<Shape> v; Mirrored(false, 9, [=](float t) { return pose(0, 0.9f, 0, 3.14159f * Ease((t - 2) / 0.5f), 0.1f); }, &v, 0.1f);
        float bend = 0; for (size_t i = 10; i < v.size(); i++) bend = fmaxf(bend, fmaxf(v[i].bend[1], v[i].bend[2])); Shape& e = v.back(); check(bend < 60 && e.z[2] > 0.5f && fabsf(e.x[2]) < 0.12f, "1754: turned round while low: behind them again (most bent; cm)", bend, e.z[2] * 100);
    }
    {   // seen for the first time while they crouch
        std::vector<Shape> v; Mirrored(false, 2, [=](float) { return pose(0, 0.8f, 0, 0, 0.1f); }, &v, 0.05f); float up = 0, bend = 0; for (auto& x : v) for (int j = 0; j < 3; j++) up = fmaxf(up, x.height[j]), bend = j ? fmaxf(bend, x.bend[j]) : bend;
        check(up < 0.75f && bend < 45, "1755: found crouching: lying to the back from the start (m, degrees)", up, bend);
    }
}
// 61: pressed out of a dispenser (its opening 2.6 m up, their head ends at 1.7 m a step aside)
static void PressOut61() {
    printf("out of the dispenser (61):\n");
    auto check = [](bool ok, const char* what, float a, float b) { printf("  %s (%.2f, %.2f) %s\n", what, a, b, ok ? "OK" : "FAIL"); if (!ok) g_fail++; };
    setenv("GHOST54_TEST", "1", 1); g_dogFloor = 0; g_pressMouth = {1, 2.6f, 1}; g_pressFor = 0.8; g_dogGrinds = true; g_dog.needsPlace = true;
    float waits = 9, aside = 0, back = 0, wide = 0, step = 0, gaps = 0, was[4] = {9, 9, 9, 9}, end = 0; bool order = true;
    for (float t = 0; t < 1.09f; t += 1 / 90.f) {
        Pose p[3] = {{1.3f, 1.7f, 1, 0, 0, 0, 1}, {1.1f, 1.3f, 1.4f, 0, 0, 0, 1}, {1.5f, 1.3f, 1.4f, 0, 0, 0, 1}};
        g_pressAt = NowSec() - t; if (!PressOut(p, NowSec())) break;  // as if that long had gone by
        Vec3 headPt, fwd; Quat a, b; DogHead(p[0], headPt, fwd, a, b);
        DriveHotdog(p[0], p[1], p[2], nullptr, 1 / 90.f);
        const float from[4] = {0, 0.8f / 3, 0.8f * 5 / 9, 0.8f * 7 / 9};
        for (int i = 0; i < 4; i++) { Vec3 c = WPos(RealBone(i)); const float y = c.y - 2.6f; if (t < from[i]) waits = fminf(waits, y); if (t < 0.79f) aside = fmaxf(aside, fabsf(c.x - WPos(RealBone(3)).x)), back = fmaxf(back, c.y - was[i]); if (was[i] < 8) step = fmaxf(step, fabsf(c.y - was[i])); was[i] = c.y; if (i && t < 0.79f) order &= c.y >= WPos(RealBone(i - 1)).y - 0.001f; if (i && t > 0.77f && t < 0.8f) gaps = fmaxf(gaps, fabsf(c.y - WPos(RealBone(i - 1)).y - 2 * g_dog.halfUp * g_dog.scale)); }
        for (int i = 1; i < 3; i++) if (p[i].py > 2.55f && t < 0.8f) wide = fmaxf(wide, fabsf(p[i].px - 1)); end = p[0].py;
    }
    check(waits > 0.25f, "1720: what isn't out yet waits inside the machine, 0.3 m over the opening (lowest, m)", waits, 0.3f); check(wide < 0.12f, "1721: ...their hands too: they come down through the opening (m aside)", wide, 0);
    check(order && back < 0.001f, "1722: feet first, always downwards, the head last (m up again)", back, 0);
    check(aside < 0.04f, "1723: straight, not folded sideways (m)", aside, 0); check(fabsf(end - 1.7f) < 0.08f, "1724: ...and ends where they really are (head, m)", end, 1.7f);
    check(gaps < 0.06f, "3854: ...what's out hangs from the next part, neither crushed nor stretched (m off)", gaps, 0); check(step < 0.15f, "3855: ...and nothing of it jumps, at the end neither (m a frame)", step, 0);
    {   // 0.48: as slowly as a Sosig (2 s); they can walk off after 0.8 s
        g_pressFor = 2.0; g_pressLeft = -1; const double t0 = NowSec() - 1.0; Pose p[3] = {{1.3f, 1.7f, 1, 0, 0, 0, 1}, {1.1f, 1.3f, 1.4f, 0, 0, 0, 1}, {1.5f, 1.3f, 1.4f, 0, 0, 0, 1}}, q[3];
        g_pressAt = t0; memcpy(q, p, sizeof(q)); bool in = PressOut(q, t0 + 1.0) && q[0].px < 1.05f && q[0].py > 1.9f;
        for (Pose& s : p) s.px += 1.5f;
        memcpy(q, p, sizeof(q)); PressOut(q, t0 + 1.1); const float at = q[0].px; memcpy(q, p, sizeof(q)); PressOut(q, t0 + 1.45); const float later = q[0].px;
        check(in, "1725: 2 s in all: after one they're still on their way down", q[0].py, 0); check(at < 1.2f && later > 2.3f && !Pressing(t0 + 1.6), "1726: ...they walk off meanwhile: the body goes over to them, in 0.4 s", at, later);
    }
    g_pressLeft = -1; g_pressAt = -1; g_dogGrinds = false; g_dog.needsPlace = true;
}
// 127: they die: four bursts where their parts were, from the head down, and they aren't drawn meanwhile
static int g_gibs = 0; static std::vector<Vec3> g_gibAt; static T3 g_gibObj[4]; static FakeMI kGib{nullptr}, kVfx{nullptr};
static void Burst127() {
    auto check = [](bool ok, const char* what) { printf("  %s %s\n", what, ok ? "OK" : "FAIL"); if (!ok) g_fail++; };
    auto invoke = il2cpp_runtime_invoke; auto target = il2cpp_gchandle_get_target; auto oldInst = H.mInstantiate;
    static T3 vfx = *g_clone.root; for (T3& t : g_gibObj) t = *g_clone.root, t.parent = nullptr, t.kids.clear();
    il2cpp_gchandle_get_target = [](GcHandle h) { return (Il2CppObject*)h; };
    H.mInstantiate = (const MethodInfo*)&kVfx;
    il2cpp_runtime_invoke = [](const MethodInfo* m, void*, void**, Il2CppObject**) -> Il2CppObject* { return m == (const MethodInfo*)&kGib ? (Il2CppObject*)&vfx : m == (const MethodInfo*)&kVfx ? (Il2CppObject*)&g_gibObj[g_gibs++ & 3] : nullptr; };
    g_burst = Burst(); g_burst.tried = g_burst.ok = true; g_burst.mGib = (const MethodInfo*)&kGib; g_burst.vfx = (GcHandle)&vfx; g_burst.lookAt = 1e18;
    g_dog.visible = true; Vec3 head = WPos(g_clone.head), low = WPos(RealBone(0));
    GhostBurst(); check(BurstHides(), "1730: they die: their body isn't drawn any more");
    double t0 = NowSec(); BurstFrame(); int first = g_gibs; while (NowSec() - t0 < 0.15) { BurstFrame(); usleep(2000); } GhostBurst(); BurstFrame();
    Vec3 a = VAdd(g_gibObj[0].lp, head, -1), b = VAdd(g_gibObj[3].lp, low, -1);
    check(first == 1 && g_gibs == 4 && VDot(a, a) < 1e-4f && VDot(b, b) < 1e-4f, "1731: ...it bursts part after part where each one was, once");
    {   // 0.48: told with where their head was; their body stands elsewhere by now (put back at the dispenser)
        auto keep = g_burst; g_burst.at = -1; g_burst.next = 4; const Vec3 was = {head.x + 5, head.y, head.z - 2}; GhostBurst(&was);
        Vec3 o = VAdd(g_burst.pos[0], was, -1), l = VAdd(VAdd(g_burst.pos[3], low, -1), VAdd(was, head, -1), -1);
        check(g_burst.next == 0 && VDot(o, o) < 1e-4f && VDot(l, l) < 1e-4f, "1732: ...where they died, not where they are by now"); check(BurstSeen(), "1733: ...and you see it before you die with them");
        BurstOver(); check(!BurstHides(), "1734: they come out of the dispenser: drawn again at once"); g_burst = keep;
    }
    g_burst = Burst(); il2cpp_runtime_invoke = invoke; il2cpp_gchandle_get_target = target; H.mInstantiate = oldInst;
}
static void Ghost54() {
    printf("the friend's body as the game runs it (54):\n");
    g_cfg.bodyBack = 0.1f; g_cfg.bodyDown = Config().bodyDown;
    // the mirror as it is in the game's files: 1.5 m to the head, headRefOffset 0.1 up and 0.1 forward
    auto body = [](Body& b) { *(Vec3*)(b.pmb + 0x38) = {0, 0.1f, 0.1f}; *(Vec3*)(b.pmb + 0x70) = {0, 0.3f, 0}; };
    static bool met[32]; static int asked = 0;
    p_resolve_icall = [](const char* n) -> void* { return strcmp(n, "UnityEngine.Physics::IgnoreLayerCollision") ? nullptr : (void*)+[](int a, int b, bool off) { asked++; if (a == 29) met[b] = !off; }; };
    g_bodyAsInGame = true; body(g_src); g_dog = Hotdog(); if (!BuildHotdog()) { printf("no body\n"); g_fail++; return; }
    if (getenv("STUDY")) { Study(); return; }
    { int n = 0; for (bool x : met) n += x; bool ok = g_dog.shapes && asked == 32 && n == 3 && met[3] && met[17] && met[29]; printf("  1711: its shapes meet floors, walls and itself, nothing else %s\n", ok ? "OK" : "FAIL"); if (!ok) g_fail++; }
    {   // 0.46: the layers for solid hands and bodies (the fake engine keeps the table)
        static bool off[32][32]; g_ignoreLayers = +[](int a, int b, bool o) { off[a][b] = off[b][a] = o; };
        for (int k = 0; k < 32; k++) g_ignoreLayers(kDogLayer, k, k != 3 && k != 17 && k != 29);
        g_askLayers = MI(+[](int a, int b, const MethodInfo*) { return off[a][b]; });
        SolidLayers(); auto met = [&](int l) { unsigned m = 0; for (int k = 0; k < 32; k++) if (!off[l][k]) m |= 1u << k; return m; };
        bool ok = met(28) == 1u << 26 && met(27) == (1u << 3 | 1u << 13 | 1u << 26) && met(26) == (1u << 27 | 1u << 28) && g_solidLayers && met(29) == (1u << 3 | 1u << 17 | 1u << 29);
        printf("  2044: their body, their hands, your body: they meet one another (the hands walls too), no items (0.48), no player's movement and no bullets %s\n", ok ? "OK" : "FAIL"); if (!ok) g_fail++;
    }
    PressOut61();
    Burst127();
    g_leanAllowed = false; AsMirror54(); g_leanAllowed = true;  // LEANBACK_OFF: as in 0.45 to 0.47
    if (!getenv("LEANBACK_OFF")) Lean54();
    const Mover ms[] = {{"walking", 1.4f, 0, 1.6f}, {"walking, seated height", 1.4f, 0, 1.45f}, {"running", 3.2f, 0, 1.6f}, {"standing, 3 quick rounds", 0, 1, 1.6f}, {"standing, to and fro", 0, 2, 1.6f}, {"standing, 16 snaps", 0, 3, 1.6f}, {"over the shoulder", 0, 4, 1.6f}, {"walking, 3 quick rounds", 1.4f, 1, 1.6f}, {"walking, 16 snaps", 1.4f, 3, 1.6f}, {"crouched, walking", 1.4f, 0, 1.1f}, {"crouched, 3 quick rounds", 0, 1, 1.1f}, {"crouched, to and fro", 0, 2, 1.1f}, {"crouched, 16 snaps", 0, 3, 1.1f}, {"crouched, walking, rounds", 1.4f, 1, 1.1f}};
    std::vector<Seen> r;
    for (const Mover& m : ms) r.push_back(Watch(m, 0.015f)), Tell("now", m, r.back());
    auto check = [](bool ok, const char* what) { printf("  %-66s %s\n", what, ok ? "OK" : "FAIL"); if (!ok) g_fail++; };
    check(r[0].jerk[2] < 1.2f && r[0].jerk[3] < 1.2f, "walking, the friend's body goes along evenly: upper part and head (54)");
    check(r[0].jerk[4] < 1.5f, "...their hands too (54)");
    check(r[2].jerk[3] < 1.5f, "...running too (54)");
    check(r[12].jerk[0] < 9.f && r[12].most[0] < 110.f, "...snap turns while crouched don't throw the body about (54)");
    int told = 0; { double last = 0; for (int i = 1; i <= 720; i++) told += TellDue(i / 72.0, 1 / 72.0, last); }
    check(told >= 295 && told <= 305, "with 72 frames a second, where you are is told 30 times a second (54)");
    check(r[5].bow < 12 && r[3].bow < 12, "...turning on the spot, standing, doesn't bend it (54)");
    { bool was = g_dog.shapes; g_dog.shapes = false; g_leanAllowed = false; AsMirror54(); g_leanAllowed = true; if (!getenv("LEANBACK_OFF")) Lean54(); g_dog.shapes = was; }  // the engine's call missing: the mod's own floor
    g_cfg.mirrorBody = false; g_dog.shapes = false; Low54(); g_cfg.mirrorBody = true;  // ghost_mirror=0: the way of 0.40 to 0.44 still works
    if (getenv("PIC")) Watch(ms[atoi(getenv("PIC"))], 0.015f, 90, 72, true);
}
