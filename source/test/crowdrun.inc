// Part "crowd" of sync_test: three or four games in one run
static int CrId() { return getenv("CROWD_ID") ? atoi(getenv("CROWD_ID")) : 0; }
static int CrMe() {  // a knock was lost: another one may have got the seat
    static int mine = 0;
    if (!mine && CrId() && FriendsIn() == (getenv("CROWD_N") ? atoi(getenv("CROWD_N")) : 3) - 1) mine = MyNumber();
    return mine ? mine : CrId();
}
static int CrN() { return getenv("CROWD_N") ? atoi(getenv("CROWD_N")) : 3; }
static double CrStart(bool host) {  // one clock for all
    const double now = NowSec() + (g_dropPct ? 4 : 0);  // with loss: everybody in before the run begins
    if (host) { if (FILE* f = fopen("../start.new", "w")) { fprintf(f, "%.6f", now); fclose(f); rename("../start.new", "../start"); } return now; }
    for (int i = 0; i < 300; i++, usleep(10000)) if (FILE* f = fopen("../start", "r")) { double at = 0; const bool ok = fscanf(f, "%lf", &at) == 1; fclose(f); if (ok) return at; }
    return now;
}
// The five that stand there from the start, by place: each game has them in an order of its own
static Enemy* CrE(size_t i) {
    static const float at[5][2] = {{0, 0}, {10, 3}, {0, 8}, {5, 0}, {-6, 2}};
    static FObj *of[5] = {}, *fac = nullptr;
    if (g_fac != fac && g_fe.size() >= 5) {
        fac = g_fac;
        for (int k = 0; k < 5; k++) { of[k] = nullptr; for (auto& e : g_fe) if (hypotf(e.sosig->pos.x - at[k][0], e.sosig->pos.z - at[k][1]) < 1) of[k] = e.sosig; }
    }
    for (auto& e : g_fe) if (e.sosig == of[i]) return &e;
    return nullptr;
}
static uint32_t CrNumber(size_t i) {
    Enemy* f = CrE(i);
    for (auto& e : g_enemies) if (f && e.sosig == (Il2CppObject*)f->sosig) return e.netId;
    return 0;
}
static bool CrDead(size_t i) { Enemy* e = CrE(i); return e && e->body->dead; }
static float CrLeft(size_t i) { Enemy* e = CrE(i); return e ? FLD(e->body, OFF_BODY_MUSTARD, float) : -1; }
static void CrSame(const char* what) {  // the enemies' numbers and what each has lost
    printf("same %s:", what);
    for (size_t i = 0; i < 5; i++) printf(" %x/%s", CrNumber(i), CrDead(i) ? "dead" : std::to_string((int)roundf(CrLeft(i))).c_str());
    printf("\n");
}
static bool CrAll() {  // every living enemy has a number
    bool all = g_fe.size() >= 5;
    for (size_t i = 0; i < 5; i++) all &= CrNumber(i) != 0 || CrDead(i);
    return all;
}
template <class A> static void CrowdStep(bool host, A at) {
    const int me = CrMe(), n = CrN(), last = n - 1;
    auto hurt = [&](size_t i, float by) { if (Enemy* e = CrE(i)) Hit(*e, by, g_ent); };
    if (host && at(0, 2.0)) { StartRun(OwnConfig()); Load(g_sceneDefs[1], 1, true); }
    if (at(1, 6.0)) {
        Check(FriendsIn() == n - 1 && ChIn(0) && RunSeed() == 5001, "2600: everybody came along into the host's run");
        Check(MoreFor() == (getenv("MORELEVEL_OFF") ? 1 : n), "3027: this level is made for all of us, in every game");
        Check(CrAll() && Leads() == host, "2601: ...every enemy is known, the host leads them"); CrSame("first level"); }
    // the same one hurt by all, in one moment; another killed by a joiner
    if (at(2, 6.5)) hurt(2, 10.f + me * 5);
    if (me == 1 && at(3, 7.0)) hurt(4, 500);
    if (at(4, 8.5)) {
        float lost = 0; for (int k = 0; k < n; k++) lost += 10 + k * 5;
        Check(fabsf(CrLeft(2) - (100 - lost)) < 0.5f, "2602: all hurt one enemy at once: it lost all of it, in every game");
        Check(CrDead(4), "2603: one killed it: dead for all"); CrSame("hurt"); }
    // the host dies: the others play on, the lowest of them leads
    if (host && at(5, 9.0)) Die();
    static bool seen = false;
    if (!host) {  // 37: the moment the guests hear of it, while the host's game is still in the level
        static double down = 0; Who w(SlotOf(0));
        if (!down && ChIn(0) && FriendDownHere()) down = NowSec();
        if (down && FriendHere() && at(29, 0)) seen = true, Check(getenv("HOSTOUT_OFF") ? !Leads() : Leads() == (me == 1) && !LeadIsHere(), "3355: the host died and is still on the way out: the lowest of the others leads at once (37)");
    }
    if (!host && at(30, 13.0)) Check(seen, "3356: ...that was looked at");
    if (at(6, 13.0)) {
        if (host) Check(ChHub() && DeadWaiting() && RunBackState() == RB_WAIT, "2604: the host died: waits in the Hub");
        else { Check(ChIn(0) && !g_board, "2605: the host died: the others play on"); Check(Leads() == (me == 1) && (me == 1 || LeadSlot() == SlotOf(1)) && CrAll(), "2606: ...and the lowest number of them leads the enemies"); CrSame("host gone"); } }
    if (!host && at(7, 13.2)) hurt(1, 10.f * me);
    if (me == last && at(8, 13.6)) hurt(3, 500);
    if (me == 1 && at(9, 14.0)) if (Enemy* e = CrE(0)) e->nav->pos.x += 2, e->core->pos.x += 2;
    if (!host && at(10, 16.5)) {
        float lost = 0; for (int k = 1; k < n; k++) lost += 10 * k;
        Check(fabsf(CrLeft(1) - (100 - lost)) < 0.5f && CrDead(3), "2607: hits and a death between joiners count for both"); CrSame("between joiners");
        if (me != 1) Check(CrE(0) && fabsf(CrE(0)->core->pos.x - 2.f) < 0.7f, "2608: ...and the enemies walk where the leading joiner has them"); }
    // on to the next level without the host, who then comes in
    if (me == last && at(11, 17.0)) Leave(false, LevelOf(0, 1));
    if (me == 1 && at(12, 19.0)) ButtonContinue();
    if (at(13, 24.0)) {
        if (host) Check(ChHub() && RunBackState() == RB_READY && RunBackGo(), "2609: they went on: the host may go in, and does");
        else { Check(ChIn(1) && CrAll(), "2610: two joiners went on together"); CrSame("second level"); } }
    if (me == 1 && at(24, 24.3)) hurt(4, 40);  // before the host is in that level
    if (me == last && at(25, 24.4)) hurt(3, 500);
    static uint32_t before = 0;
    if (me == last && at(26, 23.9)) before = CrNumber(2);
    if (me == last && at(27, 26.0)) {  // a hit that names it by the number it had before the host was in
        QueueEnemyEvent(EV_SOSIG_DMG, before, 0, 7);
        for (auto& e : g_enemies) if (CrE(2) && e.sosig == (Il2CppObject*)CrE(2)->sosig) ApplyDamage(&e, 7);
        Check(before && before != CrNumber(2), "2619: the enemies have the host's numbers now"); }
    if (at(28, 29.0)) Check(fabsf(CrLeft(2) - 93) < 0.5f, "2636: a late hit by an old number counts, once, in every game");
    if (at(14, 29.0)) { Check(CrDead(3) && fabsf(CrLeft(4) - 60) < 0.5f, "2618: what was hurt and killed before the host came in is so in every game");
        Check(MoreFor() == (getenv("MORELEVEL_OFF") ? 1 : n), "3028: ...the next one too, also for the host who came in later");
        Check(ChIn(1) && CrAll() && Leads() == host, "2611: the host is back with them, and leads again"); CrSame("host back"); }
    if (at(15, 29.5)) hurt(0, 10.f + me * 5);
    if (host && at(16, 30.0)) hurt(1, 500);
    if (at(17, 31.5)) { Check(CrDead(1), "2612: ...a kill of the host's counts for all"); CrSame("hurt again"); }
    // one after the other dies
    if (me == 1 && at(18, 32.0)) Die();
    if (at(19, 35.0)) { if (me == 1) Check(ChHub() && DeadWaiting(), "2613: the first joiner died: waits in the Hub"); else Check(ChIn(1) && Leads() == host, "2614: ...nobody else is taken along"); }
    if (host && at(20, 35.2)) Die();
    if (at(21, 38.5)) { if (host) Check(ChHub() && DeadWaiting(), "2615: the host too"); if (me > 1) Check(ChIn(1) && !g_board, "2616: ...whoever's left plays on"); }
    if (me > 1 && at(22, 38.7)) Die();
    if (at(23, 43.0)) Check(me > 1 ? g_board != nullptr || ChHub() : ChHub() && RunBackState() == RB_NONE && !DeadHoldsLever(), "2617: the last one died: the run is over for all");
}
// Part "crowdquit": three in a level, each with an enemy that turned up only there
static int CrLiving() { int n = 0; for (auto& e : g_fe) n += !e.body->dead; return n; }
static int CrNumbered() { int n = 0; for (auto& e : g_enemies) n += e.netId != 0; return n; }
static bool CrOnce() { std::set<uint32_t> s; int n = 0; for (auto& e : g_enemies) if (e.netId) s.insert(e.netId), n++; return (int)s.size() == n; }
static Enemy* CrNear(float x, float z) { for (auto& e : g_fe) if (hypotf(e.sosig->pos.x - x, e.sosig->pos.z - z) < 1.5f) return &e; return nullptr; }
template <class A> static void CrowdQuitStep(bool host, A at) {
    const int me = CrMe();
    for (int s = 1; s < kMaxPlayers; s++)  // MeetFriendOff's part: there's no meeting point here
        if (g_byeHeard >> s & 1) {
            Who who(s);
            const bool all = FromHost();
            if (all) EachFriend([] { ForgetFriend(); }); else ForgetFriend();
            if (host) for (auto& r : g_link.rows) if (r.player == s) NetWipeRow(r);
        }
    g_byeHeard = 0;
    auto hurt = [&](float x, float z, float by) { if (Enemy* e = CrNear(x, z)) Hit(*e, by, g_ent); };
    auto lost = [&](float x, float z) { Enemy* e = CrNear(x, z); return e ? 100 - FLD(e->body, OFF_BODY_MUSTARD, float) : -1; };
    if (host && at(0, 2.0)) { StartRun(OwnConfig()); Load(g_sceneDefs[1], 1, true); }
    if (at(1, 5.0 + 0.3 * me)) AddEnemy(Prof("SProfile_Scout"), {30.f + 10 * me, 0, 30}, 1);  // only here
    if (at(2, 17.0)) {
        Check(g_fe.size() == 8 && CrLiving() == 8 && CrNumbered() == 8 && CrOnce(), "2630: each one's own enemy is in all three games, once"); CrSame("three"); }
    if (at(3, 17.2)) hurt(40, 30, 10.f + me);  // the first joiner's
    if (at(4, 18.5)) Check(fabsf(lost(40, 30) - 33) < 0.5f, "2631: hurt by all three: it lost all of it");
    if (me == 1 && at(5, 19.0)) {
        for (int k = 0; k < (g_dropPct ? 4 : 1); k++) MeetGoodbye();
        NetFlush();
        printf("%s\n", g_failures ? "SOME FAILED" : "ALL OK"); fflush(stdout); _exit(g_failures ? 1 : 0); }
    if (at(6, 21.0)) Check(FriendsIn() == 1 && g_fe.size() == 8 && CrNumbered() == 8 && CrOnce() && ChIn(0), "2632: the first joiner quit: the level goes on, all enemies are still there, once");
    if (at(20, 21.1)) Check(getenv("MORELEVEL_OFF") || (LevelForSay(g_here.seed, g_here.stage) == 3 && LevelForSay(g_here.seed, {0, 1}) == 2), "3029: ...this level stays one for three, the next is for two");
    if (at(7, 21.2)) hurt(40, 30, 20.f + me), hurt(50, 30, 5.f + me);
    if (me == 2 && at(8, 21.4)) if (Enemy* e = CrE(0)) Hit(*e, 500, g_ent);
    if (at(9, 23.0)) { Check(fabsf(lost(40, 30) - 75) < 0.5f && fabsf(lost(50, 30) - 12) < 0.5f && CrDead(0), "2633: ...and hits on theirs, on the other's and a kill count for both"); CrSame("two"); }
    if (host && at(10, 24.0)) {
        for (int k = 0; k < (g_dropPct ? 4 : 1); k++) MeetGoodbye();
        NetFlush();
        printf("%s\n", g_failures ? "SOME FAILED" : "ALL OK"); fflush(stdout); _exit(g_failures ? 1 : 0); }
    if (at(11, 26.0)) { Check(!FriendsIn() && ChIn(0) && CrLiving() == 7, "2634: the host quit too: the last one's level goes on"); hurt(40, 30, 500); }
    if (at(12, 27.0)) Check(CrLiving() == 6 && !g_loadingDef, "2635: ...and their enemies die as in the game alone");
}
// Part "crowdlate": all come into the level at once, but the others hear SEEN_LATE seconds later that the host is in it too
static uint32_t CrTold(uint32_t scene) {
    static const double late = getenv("SEEN_LATE") && !CrId() ? atof(getenv("SEEN_LATE")) : 0;
    static uint32_t is = 0, told = 0; static double since = 0;
    if (scene != is) is = scene, since = NowSec();
    if (NowSec() - since >= late) told = is;
    return told;
}
template <class A> static void CrowdLateStep(bool host, A at) {
    if (host && at(0, 2.0)) { StartRun(OwnConfig()); Load(g_sceneDefs[1], 1, true); }
    if (at(1, 6.0)) Check(FriendsIn() == CrN() - 1 && ChIn(0) && CrAll() && Leads() == host, "3104: the host is seen late: all in one level, every enemy known, the host leads");
    if (at(2, 6.5)) if (Enemy* e = CrE(CrMe())) Hit(*e, 10.f + CrMe() * 5, g_ent);  // each one of their own
    if (at(3, 8.0)) CrSame(g_dropPct ? "soon" : "late");
    if (g_dropPct && at(4, 12.0)) CrSame("late");  // with a third of all packets lost a hit may take a while: it has to come
}
// Part "crowdfar" (run_far.sh): the way to the last one is long
template <class A> static void CrowdFarStep(bool host, A at, double t) {
    static const size_t mine[3] = {0, 1, 2}; static int hits = 0, saw[3] = {}; const int me = CrMe();
    if (host && at(0, 2.0)) { StartRun(OwnConfig()); Load(g_sceneDefs[1], 1, true); }
    if (at(1, 6.0)) Check(FriendsIn() == 2 && ChIn(0) && CrAll(), "3100: far away: three in one level, every enemy known");
    if (t > 7 && hits < 40 && t >= 7 + hits * 0.25) { if (Enemy* e = CrE(mine[me])) Hit(*e, 1 + (hits % 2 ? 0.001f : -0.001f) * (1 + hits % 7), g_ent); hits++; printf("hit %d %.4f\n", hits, NowSec()); }
    if (t > 12 && t < 17) for (size_t i : {3, 4}) if (Enemy* e = CrE(i)) Hit(*e, 0.05f, g_ent);
    if (t > 6.5) for (int k = 0; k < 3; k++) if (k != me) { const int now = (int)roundf(100 - CrLeft(mine[k])); if (now > saw[k]) printf("sawhit %d %d %.4f\n", k, saw[k] = now, NowSec()); }
    static size_t most[kMaxPlayers] = {}; EachFriend([&] { if (E.outbox.size() > most[NumberOf(g_who)]) most[NumberOf(g_who)] = E.outbox.size(); });
    if (at(2, 21.0)) { CrSame("far"); for (int k = 0; k < 3; k++) if (k != me) printf("waiting %d %zu\n", k, most[k]); }
}
