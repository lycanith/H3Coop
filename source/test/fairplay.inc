// fairplay.inc: a guest's game that floods yours, and one that plays wildly but honestly
template <class C> static void FairPlayTest(C& check) {
    const auto modeWas = g_cfg.mode;
    const int whoWas = g_who;
    const bool onWas = g_fairOn;
    g_fairOn = true;
    // an honest game for half an hour, far busier than any that was measured
    {
        FairPlayer p;
        double now = 100, most = 0;
        for (int f = 0; f < 72 * 1800; f++, now += 1 / 72.0) {
            const bool join = f % (72 * 300) == 0;             // back in the lobby every five minutes: all is told at once
            FairTake(p, FAIR_PACKET, join ? 4000 : 12, now);   // 860 a second
            FairTake(p, FAIR_EVENT, join ? 2000 : f % 720 < 72 ? 24 : 1, now);  // a big fight every ten seconds
            FairTake(p, FAIR_MSG, join ? 3000 : 3, now);
            FairTake(p, FAIR_SPAWN, join ? 1500 : f % 72 ? 0 : 20, now);
            if (join) for (int i = 0; i < 3; i++) FairTake(p, FAIR_FRESH, 1, now), FairTake(p, FAIR_ASK, 4, now);
            if (f % (72 * 60) == 0) FairTake(p, FAIR_GROUP, 2, now);
            FairTake(p, FAIR_SHOT, f % 72 ? 0 : 60, now), FairTake(p, FAIR_BLOW, f % 12 ? 0 : 1, now);
            most = fmax(most, p.marks);
        }
        const std::string top = FairTop(p);
        printf("  (%s)\n", top.c_str());
        check(top.find("packets ") != std::string::npos && top.find("blows on you ") != std::string::npos && FairTop(p).empty(), "3103: the log says how near a game came to the limits, once");
        check(!p.dropped && most == 0, "3060: half an hour of wild but honest play: nothing is left out, no mark");
    }
    {
        FairPlayer p;
        double now = 100, told = 0, out = 0;
        for (int f = 0; f < 72 * 90 && !out; f++, now += 1 / 72.0) {
            FairTake(p, FAIR_PACKET, 140, now);  // 10,000 a second
            const double m = FairFade(p, now);
            if (!told && m >= kFairTell) told = now - 100;
            if (m >= kFairOut) out = now - 100;
        }
        printf("  (a flood: told after %.0f s, out after %.0f s)\n", told, out);
        check(told > 5 && told < 20 && out > 25 && out < 45, "3061: a game that floods without end: the host is told within 20 s, it's out within 45 s");
        FairPlayer q;
        FairTake(q, FAIR_PACKET, 50000, 100);
        check(q.dropped == 1 && q.marks == 1 && FairFade(q, 104) == 0, "3062: one bad moment is one mark, and it fades");
        for (int i = 0; i < 100000; i++) FairTake(q, FAIR_SHOT, 1, 200 + i * 0.001), FairTake(q, FAIR_BLOW, 1, 200 + i * 0.001), FairTake(q, FAIR_MONEY, 5000, 200 + i * 0.001), FairTake(q, FAIR_TIME, 1, 200 + i * 0.001);
        check(q.dropped > 100000 && q.marks == 0, "3063: a gun of another mod that's far too fast loses hits, and nobody is sent home for it");
    }
    // where it's asked
    g_cfg.mode = Config::HOST, g_who = 1;
    auto fresh = [] { for (auto& p : g_fair) p = FairPlayer(); };
    auto count = [](int n, const std::function<bool()>& one) { int k = 0; for (int i = 0; i < n; i++) k += one(); return k; };
    Ev e = {};
    fresh();
    e.type = EV_LEVEL_END;
    check(count(100, [&] { return FairEvent(e); }) == 12, "3064: a guest can't drag everybody around without end");
    e.type = EV_SOSIG_DMG;
    check(count(3000, [&] { return FairEvent(e); }) == 3000, "3064: ...and hits on enemies still count");
    { Who w(2); e.type = EV_LEVEL_END; check(FairEvent(e), "3065: one player's flood takes nothing from another"); }
    fresh();
    { const int a = FairMoney(2000000000), b = FairMoney(500), c = FairMoney(-700); check(a == 1000000 && b < 10 && c == -700, "3066: money out of nothing: a million counts, then next to nothing; paying always does"); }
    fresh();
    {
        const auto was = E;
        int came = 0;
        for (uint32_t s = 1; s <= 60; s++) {
            EvPacket p = {};
            memcpy(p.magic, kEvMagic, 4);
            p.session = 0x5000 + s, p.epoch = 1;
            OnEventPacket((const char*)&p, offsetof(EvPacket, ev));
            came += E.peerSession == p.session;
        }
        printf("  (%d of 60 restarts taken)\n", came);
        check(came == 12, "3067: \"I'm a new game, tell me everything\" sixty times: twelve times");
        E = was;
    }
    fresh();
    {
        const bool ok = PV.ok;
        PV.ok = true;  // each is cut short, so nothing of the game is touched
        Wr w; w.u8(kNmPvp), w.u8(PVK_SHOT);
        for (int i = 0; i < 400; i++) OnPvpMsg(w.s);
        PV.ok = ok;
        check(g_fair[1].dropped >= 100 && g_fair[1].marks == 0, "3068: four hundred hits in a moment: most do nothing");
    }
    fresh();
    g_cfg.mode = Config::JOIN;
    { Who w(g_myNumber); e.type = EV_LEVEL_END; check(count(100, [&] { return FairEvent(e); }) == 100 && !g_fair[g_myNumber].dropped, "3069: the host isn't measured: the lobby is theirs"); }
    fresh();
    g_cfg.mode = modeWas, g_who = whoWas, g_fairOn = onWas;
}
