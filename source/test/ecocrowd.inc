// Part "crowd" of eco_test: the host's save with three games working on it at once
static int EcoCrowd(bool host, double secs, const std::string& cwd) {
    const int me = getenv("CROWD_ID") ? atoi(getenv("CROWD_ID")) : 0;
    const std::string root = cwd + "/SaveData/Profile0";
    mkdir("SaveData", 0775), mkdir(root.c_str(), 0775);
    { FILE* f = fopen((root + "/eco.json").c_str(), "w"); fputs("own", f); fclose(f); }
    void* own = Scope(root, Comps(host ? 1000 : 5 + me, 1, {host ? "host" : "mine"}));
    void* sl = Obj(&kList);
    FLD(sl, 0x10, void*) = Arr({own}), FLD(sl, 0x18, int) = 1, g_scopes = sl;
    auto ups = []() { return FindComp("VendOsSaveData"); };
    auto add = [&](const std::string& w) { auto v = Words(ups()); v.push_back(w); FLD(ups(), 0x20, void*) = List(v); };
    auto times = [&](const std::string& w) { int n = 0; for (auto& x : Words(ups())) n += x == w; return n; };
    StartSession();
    const double start = NowSec();
    std::vector<bool> done(30);
    int added = 0;
    double addAt = 9.5;
    auto at = [&](int i, double t) { if (done[i] || NowSec() - start < t) return false; done[i] = true; return true; };
    auto earn = [&](int by) { FLD(FindComp("EconomySaveData"), 0x20, int) += by; };
    while (NowSec() - start < secs) {
        const double t = NowSec() - start;
        if (!host && !g_havePeer) g_havePeer = ResolvePeer();
        Receive();
        if (g_havePeer) {
            static uint32_t q = 0;
            StatePacket sp = {};
            memcpy(sp.magic, "H3C1", 4), sp.version = kProtocol, sp.seq = ++q, sp.sceneHash = 7, sp.head = sp.left = sp.right = {0, 1, 0, 0, 0, 0, 1};
            SendNoLoss(&sp, sizeof(sp));
        }
        SendEvents(false), EconomyFrame(nullptr), MsgPump();
        if (at(0, 7.5)) Check(Money() == 1000 && (host || EC.live) && times("host") == 1 && !times("mine"), "2620: three games on the host's save: its money, its uploads");
        if (at(1, 8.0)) earn(10 * (me + 1));  // all in one moment
        if (me == 1 && at(2, 8.4)) earn(-100);
        if (me == 2 && at(3, 8.4)) earn(-200);
        if (added < 6 && t > addAt) add(std::to_string(me) + "-" + std::to_string(added++)), addAt += 0.05 + 0.3 * (rand() % 100) / 100;
        if (at(4, 16.0)) {
            Check(Money() == 760, "2621: what each earned and spent counts once, in every game");
            if (Money() != 760) printf("  (money here: %d)\n", Money());
            int bad = 0;
            for (int p = 0; p < 3; p++) for (int i = 0; i < 6; i++) bad += times(std::to_string(p) + "-" + std::to_string(i)) != 1;
            if (bad) printf("  (%d of 18 not there once; %zu in all)\n", bad, Words(ups()).size());
            Check(!bad && Words(ups()).size() == 19, "2622: what all three changed at once is there, each once, in every game");
        }
        if (me == 1 && at(5, 16.5)) {
            EconomyMenu();
            Check(Money() == 6 && times("mine") == 1 && !g_ecoGuardFiles, "2623: a joiner leaves: back on their own save, as it was");
            puts(fails ? "SOME FAILED" : "ALL OK");
            fflush(stdout), _exit(fails != 0);
        }
        if (me == 2 && at(6, 17.5)) earn(-60), add("later");
        if (me != 1 && at(7, 20.5)) Check(Money() == 700 && times("later") == 1, "2624: ...the others go on with the host's");
        NetFlush();
        usleep(5000);
    }
    puts(fails ? "SOME FAILED" : "ALL OK");
    fflush(stdout), _exit(fails != 0);
}
