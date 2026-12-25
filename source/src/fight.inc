// What a fight did to each Sosig, for the log only: the same lines in every game, so that two logs can be laid side by side
static bool FightOn() {
    static const bool off = TEST_SWITCH("FIGHTLOG_OFF");
    return !off;
}
static void FightMine(EnemyInfo& e, Il2CppObject* body, float lost, bool fresh) {  // a hit of yours (fresh), or what it goes on losing by it
    if (!FightOn()) return;
    Fight& f = e.fight;
    if (!f.first) f.first = NowSec();
    if (fresh) {
        Vec3 at = {};
        if (S.offLastHit && S.offHitPos) memcpy(&at, (char*)body + S.offLastHit + S.offHitPos, 12);
        f.kind = (uint8_t)std::min(HitKind(e, at), 2u), f.hits[f.kind]++;
        if (!(lost > 0)) f.none++;
    }
    f.took[f.kind] += lost;
    if (!fresh) return;
    static int melee = 0, shots = 0;
    static const char* const what[3] = {"shot", "blow", "blade"};
    if (f.kind ? !LogMore(melee, 150) : !LogMore(shots, 60)) return;
    LOG("fight: your %s took %.1f off %08x/%08x, %.1f left; your fastest hand goes %.1f m/s", what[f.kind], lost, e.netId, g_enemyLevelKey, *(float*)((char*)body + S.offMustard), fmaxf(g_handSpeed[0], g_handSpeed[1]));
}
static void FightTheirs(EnemyInfo& e, float amount) {
    Fight& f = e.fight;
    if (!f.first) f.first = NowSec();
    f.theirs += amount, f.heard++;
}
static void FightSay(EnemyInfo& e, double now, bool ends) {  // 2 s after its death: what the friend's game says of it is here by then
    Fight& f = e.fight;
    if (f.said || !e.netId || !FightOn()) return;
    if (e.deadSent && !f.deadAt) {
        Il2CppObject* body = Alive(e.sosig) ? SosigBodyOf(e.sosig) : nullptr;
        f.deadAt = now, f.died = Alive(body) && BodyDead(body);
    }
    const bool touched = f.first > 0;
    if (!(f.deadAt ? ends || now - f.deadAt > 2 : ends && touched)) return;
    f.said = true;
    static int logs = 0;
    if ((!f.died && !touched) || !LogMore(logs, 200)) return;
    LOG("fight: %08x/%08x %s at %.1f s: yours %.1f (%d shots %.1f, %d blows %.1f, %d cuts %.1f, %d took nothing), your friend's %.1f in %d, other %.1f; parts burst %x, cut %x; %.1f s of fighting", e.netId, g_enemyLevelKey,
        f.died ? "died" : f.deadAt ? "went away" : "was alive", f.deadAt ? f.deadAt : now, f.took[0] + f.took[1] + f.took[2], f.hits[0], f.took[0], f.hits[1], f.took[1], f.hits[2], f.took[2], f.none, f.theirs, f.heard, f.other,
        (unsigned)e.exploded, (unsigned)e.severed, touched ? (f.deadAt ? f.deadAt : now) - f.first : 0.0);
}

// How they move, as drawn, and where the fallen ones' parts lie beside the host's
static struct { double since, sum[2], lie, frame; int n[2], lies, wide, looked; float most; } g_fightMove;
static void FightMove(EnemyInfo& e, Il2CppObject* body, double now) {
    auto& g = g_fightMove;
    static int logs = 0;
    if (!FightOn()) return;
    if (!g.since) g.since = now;
    if (now - g.since >= 60) {
        if ((g.n[0] + g.n[1] + g.lies) && LogMore(logs, 10))
            LOG("fight: enemies near you as drawn, from picture to picture: walking, the speed changes by %.1f cm/s (%d pictures), falling by %.1f (%d); fallen ones' parts %.0f mm from the host's, %.0f at most (%d looks), %.0f %% of them over 10 cm; %s", g.n[0] ? g.sum[0] / g.n[0] * 100 : 0.0,
                g.n[0], g.n[1] ? g.sum[1] / g.n[1] * 100 : 0.0, g.n[1], g.lies ? g.lie / g.lies * 1000 : 0.0, g.most * 1000, g.lies, g.lies ? 100.0 * g.wide / g.lies : 0.0, Leads() ? "your game leads them" : "the host's leads them");
        g = {}, g.since = now;
    }
    Fight& f = e.fight;
    // one `now` for all of a frame
    if (g.frame != now) g.frame = now, g.looked = 0;
    Vec3 at;
    if (g.looked >= 6 || Len2(Minus(f.at, g_myHeadPos)) > 100.f + (f.atWhen ? 0 : 1e9f) || !EnemyCorePos(e.sosig, &at)) {
        if (now - f.atWhen > 0.5 && EnemyCorePos(e.sosig, &at)) f.at = at, f.atWhen = now, f.moves = 0;  // far away: where it is, now and then
        return;
    }
    g.looked++;
    const double dt = now - f.atWhen;
    const int down = BodyLies(body);
    if (dt > 0.002 && dt < 0.05) {
        const Vec3 v = {(float)((at.x - f.at.x) / dt), (float)((at.y - f.at.y) / dt), (float)((at.z - f.at.z) / dt)};
        const float goes = Len2(v);
        if (f.moves && f.wasDown == down && goes > 0.09f && goes < 64.f) g.sum[down] += fminf(sqrtf(Len2(Minus(v, f.v))), 5.f), g.n[down]++;
        f.v = v, f.moves = true;
    } else f.moves = false;
    f.at = at, f.atWhen = now, f.wasDown = down;
    if (Leads() || !down || now - e.bodyAt > 0.3) return;
    for (uint32_t i = 0; i < (uint32_t)kBodyLinks; i++) {
        Pose p;
        if (!(e.bodyHave >> i & 1) || !PartAt(body, i, &p)) continue;
        const float far = PoseGap(p, e.bodyPose[i]);
        g.lie += far, g.lies++, g.wide += far > 0.1f, g.most = fmaxf(g.most, far);
    }
}
