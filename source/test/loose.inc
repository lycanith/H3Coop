// 0.48: a loose thing of the friend's, shown at the moment their hands are (loose_rules.h)
struct LooseSeen { double jerk = 0, own = 0, late = 0, under = 0, jump = 0; int n = 0; };
static LooseSeen PlayLoose(std::function<Pose(double)> way, int seed, float loss, bool old, bool soon = true, double from = 0.5, double to = 3.5) {
    std::mt19937 rng(seed); auto u = [&] { return std::uniform_real_distribution<double>(0, 1)(rng); };
    struct Pk { double due, at; Pose p; bool thing; }; std::deque<Pk> air;
    FriendTrack track; LooseTrack loose; Pose rel = way(0), target = rel, last = At(99), w1 = {}, w2 = {}, o1 = {}, o2 = {}; double moved = -9, sent = -9, next = 0, state = 0, bt = 0; LooseSeen r; bool have = false; int k = 0;
    const double clock = 7.3;  // their clock is ahead
    for (double a = 0, b = 0.004; b < to; ) {
        if (a <= b) {  // a frame of theirs
            const Pose is = way(a); const bool mv = LooseFar(is, last) > 0.001f || HrLen(HrTurn(is, last)) > 0.009f; bool say = false;
            if (mv) moved = a;
            if (mv) { if (a >= next) next = next + 1 / 30. > a - 1 / 30. ? next + 1 / 30. : a + 1 / 30., say = true; }
            else say = a - sent >= (a - moved < 0.1 && soon ? 1 / 30. : a - moved < 1.5 ? 0.1 : 1.0);
            const double due = a + 0.045 + 0.02 * u();
            if (say) { sent = a, last = is; if (u() >= loss) air.push_back({due, a + clock, is, true}); }
            if (a - state > 1 / 30. - 0.007) { state = a - state > 0.07 ? a : state + 1 / 30.; if (u() >= loss) air.push_back({due, a + clock, At(0), false}); }
            a += 1 / 72.; continue;
        }
        const double play0 = track.pace >= 0 ? track.play : -1;
        for (auto it = air.begin(); it != air.end();) if (it->due <= b) {
            if (it->thing) target = it->p, LooseHear(loose, it->at, it->p, play0), have = true;
            else { const Pose p[3] = {At(0), At(0), At(0)}; TrackHear(track, it->at, p, b); }
            it = air.erase(it); } else ++it;
        TrackPlay(track, b);
        const float dt = 1 / 90.f;
        if (old || track.pace < 0 || !have) rel = Lerp(rel, target, 1 - expf(-dt * 30));
        else rel = LooseLook(loose, track.play);
        const double t = track.play - clock; const Pose o = old ? way(b - 0.1) : way(t);
        if (b > from && k > 2) {
            auto rough = [](const Pose& x, const Pose& y, const Pose& z) { return (double)HrLen({x.px - 2 * y.px + z.px, x.py - 2 * y.py + z.py, x.pz - 2 * y.pz + z.pz}); };
            const double j = rough(rel, w1, w2); r.jerk += j, r.own += rough(o, o1, o2), r.jump = fmax(r.jump, j), r.under = fmax(r.under, -(double)rel.py), r.late += LooseFar(rel, o), r.n++;
        }
        w2 = w1, w1 = rel, o2 = o1, o1 = o, k++, bt = b, b += dt;
    }
    (void)bt; r.jerk = r.jerk / r.n * 1000, r.own = r.own / r.n * 1000, r.late = r.late / r.n * 1000, r.under *= 1000, r.jump *= 1000;
    return r;
}
static void LooseChecks() {
    auto mean = [](std::function<Pose(double)> way, float loss, bool old, bool soon = true) { LooseSeen s; for (int i = 1; i <= 12; i++) { LooseSeen x = PlayLoose(way, i, loss, old, soon);
        s.jerk += x.jerk / 12, s.own += x.own / 12, s.late += x.late / 12, s.under = fmax(s.under, x.under), s.jump = fmax(s.jump, x.jump); } return s; };
    auto say = [](const char* what, const LooseSeen& n, const LooseSeen& o) { printf("  %s: uneven %.2f mm a picture (before %.2f, the real one %.2f), %.1f mm off its way, worst jump %.1f mm (before %.1f), %.1f mm below the floor\n", what, n.jerk, o.jerk, n.own, n.late, n.jump, o.jump, n.under); };
    // pushed along the floor, and it rolls out
    auto rolls = [](double t) { const double s = t < 0.8 ? 0 : t < 2.3 ? (t - 0.8) - (t - 0.8) * (t - 0.8) / 3 : 0.75; return At((float)s, 0, (float)(-s * 8)); };
    LooseSeen n = mean(rolls, 0.02f, false), o = mean(rolls, 0.02f, true); say("rolls over the floor", n, o);
    Check(2130, n.jerk < o.jerk * 0.5 && n.jerk < 0.6 && n.jump < 25, "a thing of theirs that rolls about goes evenly here (0.48)");
    // dropped: it falls a metre and lies there, dead
    auto falls = [](double t) { const double d = t < 1 ? 0 : 4.9 * (t - 1) * (t - 1); return At(0, (float)(d < 1 ? 1 - d : 0)); };
    n = mean(falls, 0.f, false), o = mean(falls, 0.f, true); say("falls and lies", n, o); LooseSeen slow = mean(falls, 0.f, false, false);
    printf("  (told a tenth of a second later that it lies: %.1f mm below the floor)\n", slow.under);
    Check(2131, n.under < 20 && n.jerk < o.jerk, "...dropped, it doesn't sink into the floor and come up again (0.48)");
    n = mean(rolls, 0.3f, false), o = mean(rolls, 0.3f, true); say("rolls, 30 % lost", n, o);
    Check(2132, n.jerk < o.jerk, "...with bad reception still better than before (0.48)");
    // thrown: where it leaves the hand it goes on as the hand went, no wait and no jump
    LooseTrack k; const Pose f0 = At(1, 1), f1 = At(1.1f, 1); LooseHear(k, 5, f0, -1); LooseHear(k, 5 + 1 / 30., f1, -1);
    const float before = LooseLook(k, 4.95).px, long_ = LooseLook(k, 4).px;
    Check(2133, fabsf(before - 0.85f) < 0.002f && fabsf(long_ - 0.7f) < 0.002f, "thrown: just before the first word of it, it's still on its way out of the hand (0.48)");
    k = LooseTrack(); LooseHear(k, 5, At(0), -1); LooseHear(k, 6, At(0), 5); LooseHear(k, 7, At(0.05f), 5.9);
    Check(2134, LooseLook(k, 6.9).px < 0.001f && LooseLook(k, 7).px > 0.049f, "it lay still for a second, then moved: it doesn't creep there for that second (0.48)");
    k = LooseTrack(); LooseHear(k, 5, At(0), -1); LooseHear(k, 5.033, At(0.03f), -1); LooseFrom(k, At(0.2f), 5.0);
    Check(2135, fabsf(LooseLook(k, 5.0).px - 0.2f) < 1e-4f && LooseLook(k, 5.2).px < 0.075f, "it was shown somewhere else: from there it goes over to theirs, no jump (0.48)");
    LooseHear(k, 5.066, At(9), 5.0); LooseHear(k, 5.05, At(4), 5.0);
    Check(2136, k.n == 3 && LooseLook(k, 5.06, false).px < 0.07f && fabsf(LooseLook(k, 5.08, false).px - 9) < 1e-3f, "metres in one go: it's put there, not shown flying; a late word is left out (0.48)");
    LooseHear(k, 1, At(1), 5.0); const bool anew = k.n == 1; for (int i = 0; i < 30; i++) LooseHear(k, 1 + i / 30., At(1 + i * 0.01f), -1);
    Check(2137, anew && k.n == LooseTrack::kKept && fabsf(LooseLook(k, 1 + 28.5 / 30, false).px - 1.285f) < 1e-3f, "another clock: it begins anew; only the last few are kept (0.48)");
}
