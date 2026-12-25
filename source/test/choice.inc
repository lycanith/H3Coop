// L1, going back in by choice: rules (2560 to 2569, held_test) and two games (2570 to 2599, parts "choice" and "mid" of sync_test)
#ifdef CHOICE_RULES
// 2 to 4 players in a run, each knows of the others what arrives (in order, late by up to 6 steps)
static void ChoiceChecks() {
    int went = 0, missed = 0, over = 0, wrongStage = 0, alone = 0, wrongEnd = 0, waitEnd = 0, readyEnd = 0, never = 0;
    enum { IN, BOARD, GOING, OUT };
    for (int round = 0; round < 4000; round++) {
        srand(round + 77);
        const int n = 2 + round % 3, seed = 300 + round;
        struct Msg { int at; bool died, live, over; uint32_t stage; };
        struct P { int st = IN, until = 0, deciding = 0, last = 0; uint32_t stage = 0, to = 0; bool ended = false, chooses = true; FallenMe me; FallenPeer of[4]; std::deque<Msg> in[4]; } p[4];
        int there[4][16]; for (auto& a : there) for (int& x : a) x = -100;
        for (int i = 0; i < n; i++) { p[i].chooses = rand() % 4; for (int j = 0; j < n; j++) p[i].of[j].here = p[i].of[j].live = i != j, p[i].of[j].seed = seed, p[i].of[j].stage = 0; }
        auto tell = [&](int who, int t, bool died) { p[who].last = std::max(p[who].last, t + rand() % 7); for (int j = 0; j < n; j++) if (j != who) p[j].in[who].push_back({p[who].last, died, p[who].st <= BOARD && !p[who].ended, p[who].st == BOARD, p[who].stage}); };
        for (int t = 0; t < 500; t++) {
            const bool quiet = t > 380;
            for (int i = 0; i < n; i++) for (int j = 0; j < n; j++) while (!p[i].in[j].empty() && p[i].in[j].front().at <= t) {
                Msg m = p[i].in[j].front(); p[i].in[j].pop_front(); FallenPeer& o = p[i].of[j];
                if (m.died) { o.down = true, o.downSeed = seed, o.downStage = m.stage; continue; }
                o.live = m.live, o.over = m.over, o.stage = m.stage; if (m.live) o.down = false; }
            for (int i = 0; i < n; i++) if (p[i].st == IN && !p[i].ended) there[i][p[i].stage & 15] = t;
            for (int i = 0; i < n; i++) {
                P& a = p[i];
                if (a.ended) continue;
                if (a.st == IN && !quiet && rand() % 90 == 0) {
                    if (!FallenAnyAlive(a.of, n, seed)) { a.ended = true, a.st = OUT, tell(i, t, false); continue; }
                    a.me = {true, seed, a.stage}, a.st = OUT, a.deciding = 3, tell(i, t, true), tell(i, t, false); continue; }
                if (a.deciding) { uint32_t to; if (--a.deciding == 0 && FallenNext(a.me, a.of, n, &to) == FALL_FREE) a.ended = true, a.me.down = false; continue; }
                if (a.st == IN) {
                    bool go = !quiet && rand() % 70 == 0;
                    for (int j = 0; j < n; j++) go |= a.of[j].live && (a.of[j].stage > a.stage || (a.of[j].stage == a.stage && a.of[j].over));
                    if (go) { a.st = BOARD; if (a.stage >= 9) a.ended = true; tell(i, t, false); } continue; }
                if (a.st == BOARD) {
                    bool go = rand() % 12 == 0; for (int j = 0; j < n; j++) go |= a.of[j].live && a.of[j].stage > a.stage;
                    if (go) a.stage++, a.st = IN, tell(i, t, false); continue; }
                if (a.st == GOING) {
                    if (t < a.until) continue;
                    const int how = FallenArrive(a.of, n, seed, a.to);
                    if (how != ARR_STAY) { a.st = OUT, (how == ARR_AGAIN ? missed : over)++; continue; }
                    bool somebody = false; for (int j = 0; j < n; j++) somebody |= j != i && t - there[j][a.to & 15] < 9;
                    alone += !somebody, went++, a.st = IN, a.stage = a.to, a.me.down = false, tell(i, t, false); continue; }
                uint32_t to = 0; const int s = FallenMay(FallenNext(a.me, a.of, n, &to), false);
                if (s == RB_READY && a.chooses && !quiet && rand() % 15 == 0) wrongStage += to == a.me.stage, a.st = GOING, a.to = to, a.until = t + 5 + rand() % 26;
            }
        }
        for (int i = 0; i < n; i++) if (p[i].st == OUT && !p[i].ended && p[i].me.down) {
            bool any = false, other = false; for (int j = 0; j < n; j++) if (!p[j].ended && p[j].st == IN) any = true, other |= p[j].stage != p[i].me.stage;
            uint32_t to = 0; const int s = FallenMay(FallenNext(p[i].me, p[i].of, n, &to), false);
            wrongEnd += s != (other ? RB_READY : any ? RB_WAIT : RB_NONE), readyEnd += s == RB_READY, waitEnd += s == RB_WAIT, never += !p[i].chooses; }
    }
    printf("  by choice, 4000 runs: went in %d times, %d too late for that level, %d for the run; at the end %d may, %d wait, %d never wanted\n", went, missed, over, readyEnd, waitEnd, never);
    Check(2560, went > 1000 && missed > 50 && over > 50, "whoever's out goes in when they want, some come too late for a level or the run");
    Check(2561, !wrongStage, "...never into the stage they died in");
    Check(2562, !alone, "...and nobody stays in a level nobody else was in any more");
    Check(2563, !wrongEnd && readyEnd > 20 && never > 100, "in the end each knows rightly: may go in, has to wait, or the run is over");
    FallenPeer f = {true, true, 5, 1}; f.over = true; uint32_t to = 7; const bool board = FallenNext({true, 5, 0}, &f, 1, &to) == FALL_WAIT && FallenArrive(&f, 1, 5, 1) == ARR_AGAIN;
    f.over = false; const bool level = FallenNext({true, 5, 0}, &f, 1, &to) == FALL_FETCH && to == 1 && FallenArrive(&f, 1, 5, 1) == ARR_STAY && FallenArrive(&f, 1, 5, 2) == ARR_AGAIN && FallenArrive(&f, 1, 6, 1) == ARR_OVER;
    Check(2564, board && level, "at the scoreboard: not into the level they've left; in the next one: yes");
    Check(2565, FallenMay(FALL_FREE, true) == RB_NONE && FallenMay(FALL_WAIT, true) == RB_WAIT && FallenMay(FALL_FETCH, true) == RB_CLASS && FallenMay(FALL_FETCH, false) == RB_READY, "what the menu is told");
    int bad = 0; for (int r = 0; r < 2000; r++) {  // the experience of 5 stages, from both sides, told or own first, now and then twice
        srand(r); std::vector<FallenXp> rows; int got = 0, want = 0;
        for (int s = 0; s < 5; s++) { const int o = rand() % 3 ? rand() % 500 : -1, q = rand() % 3 ? rand() % 500 : -1; const bool first = rand() % 2; want += std::max(0, std::max(o, q));
            for (int k = 0; k < 2; k++) { const bool own = (k == 0) == first; const int x = own ? o : q; if (x >= 0) got += FallenXpDue(rows, s, x, own); if (q >= 0 && !own && rand() % 2) got += FallenXpDue(rows, s, q, false); } }
        bad += got != want; }
    Check(2566, !bad, "each stage's experience counts once, the higher of the two when the host came in its middle");
}
#else
static auto ChIn = [](int stage) { return g_fac && FLD(g_fac, OFF_FAC_STATE, int) == 1 && !g_loadingDef && g_levelSeedNow == (uint32_t)RunSeed() * 10 + stage && FLD(g_run, 0x34, int) == stage; };
static auto ChHub = []() { return g_scene == 1 && !g_fac && !g_loadingDef; };
template <class A> static void ChoiceStep(bool host, A at) {
    auto again = [&]() { StartRun(FLD(g_run, 0x10, void*)); Load(g_sceneDefs[1], 0, false); };
    auto award = [&](int xp) { EC.swapped = EC.live = true; hk_AwardXp(xp, nullptr); EC.swapped = EC.live = false; };
    static int first = 0;
    if (host) {
        if (at(0, 1.5)) { StartRun(OwnConfig()); Load(g_sceneDefs[1], 1, true); }
        if (at(1, 7.0)) Leave(false, LevelOf(0, 1));
        if (at(2, 9.0)) ButtonContinue();
        if (at(3, 17.4)) { Check(ChIn(1) && !FriendDownHere(), "2570: the friend chose to come: they're here"); Die(); }
        if (at(4, 24.6)) Check(ChHub() && RunBackState() == RB_READY && DeadHoldsLever() && g_xpGot == 120, "2571: the host waits and may go in; the level they died in has paid");
        if (at(5, 29.4)) Check(ChHub() && g_xpGot == 250 && RunBackState() == RB_NONE && !DeadHoldsLever() && !DeadWaiting(), "2572: they never went back: each level's experience came once, the run is over, the lever is free");
        if (at(6, 30.0)) { StartRun(OwnConfig()); Load(g_sceneDefs[1], 1, true); }
        if (at(7, 35.4)) Leave(false, LevelOf(0, 1));
        if (at(8, 37.4)) ButtonContinue();
        if (at(9, 43.4)) Leave(false, LevelOf(0, 2));
        if (at(10, 45.4)) ButtonContinue();
        if (at(11, 47.35)) Die();  // as the friend comes in
        if (at(12, 51.0)) Check(g_board && !DeadWaiting(), "2573: the last one alive died as the friend came in: the run is over");
        if (at(13, 52.0)) again();
        if (at(14, 58.0)) Check(ChIn(0) && !FriendDownHere(), "2574: started over: the friend joined it from the Hub");
        if (at(15, 60.4)) Leave(false, LevelOf(0, 1));
        if (at(16, 62.4)) ButtonContinue();
        if (at(17, 64.45)) Leave(false, LevelOf(0, 2));  // as the friend comes in
        if (at(18, 68.4)) ButtonContinue();
        if (at(19, 77.6)) Check(ChIn(2) && !FriendDownHere(), "2575: ...and is here at the next level");
    } else {
        if (at(0, 4.7)) { Check(ChIn(0), "2580: in the host's run"); Die(); }
        if (at(1, 8.0)) Check(ChHub() && RunBackState() == RB_WAIT && !RunBackGo(), "2581: dead: waiting; the host at the scoreboard: not into the level they've left");
        if (at(2, 12.0)) { Check(ChHub() && RunBackState() == RB_READY && DeadHoldsLever() && g_runsSet == 0, "2582: the host is in the next level: nobody is fetched, they may go in");
            Check(g_dead.saidFor == PackStage({0, 1}) && g_dead.saidWhat == RB_READY, "2583: ...and it was said"); Check(!RunBackAsked() && RunBackGo() && RunBackAsked(), "2584: they choose to"); }
        if (at(3, 16.6)) Check(ChIn(1) && g_runsSet == 1 && g_keepState == 0 && g_keepHealth == 0 && RunBackState() == RB_NONE && !RunBackAsked(), "2585: in it: full health, nothing carried");
        if (at(4, 19.7)) Leave(false, LevelOf(0, 2));
        if (at(5, 21.4)) { award(120); ButtonContinue(); }
        if (at(6, 24.8)) { Check(ChIn(2) && FriendDownHere(), "2586: two levels on, the host still waits"); Leave(true, nullptr); }
        if (at(7, 26.4)) { award(130); ButtonContinue(); }
        if (at(8, 33.0)) { Check(ChIn(0) && RunBackState() == RB_NONE, "2587: a new run from the Hub takes both along, as before"); Die(); }
        if (at(9, 34.7)) { RunBackAsk(true); Check(ChHub() && RunBackAsked() && RunBackState() == RB_WAIT, "2588: asked in advance"); }
        if (at(10, 41.0)) { Check(ChIn(1), "2589: ...so they go in by themselves as soon as it's possible"); Die(); }
        if (at(11, 46.7)) Check(RunBackGo(), "2590: on their way in as the host dies");
        if (at(12, 51.6)) { Check(ChHub() && RunBackState() == RB_NONE && !DeadHoldsLever(), "2591: nobody was there any more: back in the Hub, the lever is free"); first = g_startedRuns; }
        if (at(13, 55.0)) Check(ChHub() && RunBackState() == RB_READY && g_startedRuns == first && RunBackGo(), "2592: the host started over: nobody is pulled out of the Hub, but may come at once");
        if (at(14, 58.0)) { Check(ChIn(0) && g_startedRuns == first + 1 && g_keepState == 0, "2593: in the new run"); Die(); }
        if (at(15, 63.75)) Check(RunBackGo(), "2594: on their way in as the host leaves that level");
        if (at(16, 67.0)) Check(ChHub() && RunBackAsked() && RunBackState() == RB_WAIT, "2595: too late for it: back in the Hub, still wanting in");
        if (at(17, 77.2)) Check(ChIn(2), "2596: ...and in at the next one, by themselves");
    }
}
// The joiner's game crashes in the host's level (6 s) and is started again (9 s): they were alive in it, so straight back in
template <class A> static void ReturnStep(bool host, bool again, A at) {
    if (host) {
        if (at(0, 1.5)) { StartRun(OwnConfig()); Load(g_sceneDefs[1], 1, true); }
        if (at(1, 14.0)) Check(ChIn(0) && !FriendDownHere() && g_peerAt.live, "2579b: the friend's game was started again: they're back in this level");
    } else if (at(0, 5.0)) Check(ChIn(0) && !DeadWaiting() && RunBackState() == RB_NONE, again ? "2579c: alive in that level before: straight back into it, nothing to choose" : "2579a: in the host's run");
}
// The joiner comes 5 s later, while the host is in a level
template <class A> static void MidStep(bool host, A at) {
    if (host) {
        if (at(0, 1.5)) { StartRun(OwnConfig()); Load(g_sceneDefs[1], 1, true); }
        if (at(1, 8.4)) Check(ChIn(0) && FriendDownHere(), "2576: somebody joined the lobby: they aren't in this level");
        if (at(2, 9.0)) Leave(false, LevelOf(0, 1));
        if (at(3, 11.0)) ButtonContinue();
        if (at(4, 17.8)) Check(ChIn(1) && !FriendDownHere(), "2577: they came in once they chose to");
        if (at(5, 22.6)) Leave(false, LevelOf(0, 2));
        if (at(6, 24.6)) ButtonContinue();
        if (at(7, 32.0)) Check(ChIn(2) && !FriendDownHere(), "2578: ...and again after they had died");
        return;
    }
    static bool shown = false;
    if (!shown) shown = true, PanelOn(g_panel);
    MenusFrame(g_scene, nullptr);
    if (InFakeHub()) ((void (*)(Il2CppObject*, const MethodInfo*))MethodPtr(MN.mPanelUpdate))((Il2CppObject*)g_panel, MN.mPanelUpdate);
    if (at(0, 3.0)) { Check(ChHub() && RunBackState() == RB_WAIT && DeadHoldsLever() && !g_startedRuns, "2597: joining while the host is in a level: they wait in the Hub, the lever stays in"); ToScreen(1); }
    if (at(1, 8.6)) Check(ChHub() && RunBackState() == RB_CLASS && !RunBackGo() && g_dead.saidWhat == RB_CLASS && !PanelLeverOut(), "2598: the host's next level: possible once a class is picked");
    if (at(2, 9.0)) FLD(g_cOver, 0x28, bool) = true;
    if (at(3, 9.5)) PickClass(g_cList, g_lo[1]);
    if (at(4, 10.4)) Check(RunBackState() == RB_READY && g_dead.saidWhat == RB_READY && !PanelLeverOut() && RunBackGo(), "2599: a class picked: ready, and they go");
    if (at(5, 14.6)) { Check(ChIn(1) && RunSeed() == 5001 && RunClass() == kLoIds[1] && g_keepState == 0 && g_keepHealth == 0, "2579: in the host's run with their own class, out of the tube"); Die(); }
    if (at(6, 22.4)) Check(ChHub() && RunBackState() == RB_READY && RunBackGo(), "2567: died: the class is kept, nothing to pick");
    if (at(7, 26.6)) Check(ChIn(2) && RunClass() == kLoIds[1], "2568: ...back in with it");
}
#endif
