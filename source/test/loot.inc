// Ninth scenario of net_test

static int Loot(bool host, double secs, int port) {
    NA.mIsHeld = MI(f_isHeld);
    g_sameLoot = !getenv("LOOT_OFF");
    struct timespec ts;
    auto clock = [&]() { clock_gettime(CLOCK_BOOTTIME, &ts); return (double)(ts.tv_sec - atoll(getenv("LOOT_T0") ? getenv("LOOT_T0") : "0")) + ts.tv_nsec / 1e9; };
    // what both games play, worked out from the port alone
    uint32_t seed = (uint32_t)port * 2654435761u;
    auto plan = [&](int n) { seed = seed * 1664525u + 1013904223u; return (int)((seed >> 8) % (uint32_t)n); };
    auto rnd = [](double a, double b) { return a + (b - a) * (rand() % 1000) / 1000.0; };
    struct Piece { const char* def; FObj* st[2]; int n; };
    std::vector<Piece> ps;
    float off = host ? 0.f : 0.03f;  // physics put things down a little differently
    for (const char* d : {"Item_Can", "Item_Box", "Item_Jar", "Item_Tin"})  // two alike, 20 cm apart
        ps.push_back({d, {MakeItem(d, {30.f + 5 * ps.size() + off, 0, 0}, 0), MakeItem(d, {30.2f + 5 * ps.size() + off, 0, 0}, 0)}, 2});
    for (const char* d : {"Item_Cup", "Item_Pan", "Item_Pot", "Item_Fork"}) ps.push_back({d, {MakeItem(d, {30.f + 5 * ps.size() + off, 0, 0}, 0), nullptr}, 1});
    FObj *gun = Find("Item_Pistol"), *mag = MakeItem("Item_Mag", {1, 0, 1}, 7);  // loot with a magazine in it
    JoinInto(mag->go, gun->go);
    ps.push_back({"Item_Pistol", {gun, nullptr}, 1});
    for (size_t i = ps.size() - 1; i > 0; i--) std::swap(ps[i], ps[plan((int)i + 1)]);
    ps.insert(ps.begin(), {"Item_Early", {MakeItem("Item_Early", {-20.f + off, 0, 0}, 0), nullptr}, 1});  // before they've met
    // an enemy's: the host's axe, the joiner's club
    FObj* enemys = nullptr;
    for (auto* st : g_world) if (Live(st) && fabsf(st->go->pos.x - (host ? 8.f : 12.f)) < 0.01f) enemys = st;
    ps.push_back({"the enemy's", {enemys, nullptr}, 1});

    int round = -1, grabs = 0, both = 0; FObj* want = nullptr; double at = 0, until = 0; bool done = true, holding = false, in = false, tookEnemys = false;
    double lastRecv = -1e9, gap = 0, start = NowSec();
    auto together = [&]() {  // the magazine is under the gun's object: they go together, whenever that is
        if (in && !Live(gun) && Live(mag) && FLD(VrbOf(mag), O_VRB_PARENT, FObj*)) Kill(mag->go);
        in = Live(gun) && FLD(CompOf(gun->go, &kWell), O_WELL_MAG, FObj*);
        if (in) mag->go->pos = gun->go->pos;
    };
    while (NowSec() - start < secs) {
        double t = clock();
        together();
        if (t > 0) {
            if (!host && !g_havePeer) g_havePeer = ResolvePeer();
            if (t - lastRecv > gap) lastRecv = t, gap = rnd(0, 0.08), Receive();
            if (g_havePeer) {
                static uint32_t seq = 0; StatePacket sp = {}; memcpy(sp.magic, "H3C1", 4); sp.version = kProtocol; sp.seq = ++seq; sp.sceneHash = 7;
                SendNoLoss(&sp, sizeof(sp));
            }
            SendEvents(false);
        }
        g_smooth[1] = {-0.3f, 1.2f, 0.4f, 0, 0, 0, 1}; g_smooth[2] = {0.3f, 1.2f, 0.4f, 0, 0, 0, 1};
        g_enemies[0].netId = 77;  // paired again with each new friend
        // round 0 is 1.5 s before they meet, the others a second apart from 2 s on
        int r = t < -1.0 ? -1 : t < 2.0 ? 0 : (int)(t - 2.0) + 1;
        if (r != round && r < (int)ps.size() && r >= 0) {
            round = r;
            int mine = plan(2), theirs = plan(2);
            want = ps[r].st[ps[r].n == 2 ? (host ? mine : theirs) : 0];
            if (ps[r].n == 1 || mine == theirs) both++;
            at = (r ? 2.0 + (r - 1) : -1.0) + 0.3 + rnd(0, 0.07); until = at + rnd(0.1, 0.5); done = false;
        }
        if (!done && !holding && want && Live(want)) Hover(0, want);
        if (!done && t >= at) {
            done = true;
            if (want && Live(want) && Grab(0, want)) holding = true, grabs++, tookEnemys |= want == enemys;
            else FLD(g_hand[0], O_HOVER, FObj*) = nullptr;
        }
        if (holding && t > until) {
            holding = false;
            FObj* in = FLD(g_hand[0], O_HOLD, FObj*);
            Drop(0);
            if (in && Live(in)) in->go->pos = {(float)rnd(0, 3), 0, (float)rnd(-9, -6)};
        }
        if (holding) if (FObj* st = FLD(g_hand[0], O_HOLD, FObj*)) {
            if (Live(st)) st->go->pos = {g_handT[0]->pos.x, g_handT[0]->pos.y, g_handT[0]->pos.z + 0.1f};
            else Drop(0);
        }
        together();
        ItemsFrame((Il2CppObject*)g_player, 7, true, 0.011f);
        together();
        MsgPump();
        usleep(11000);
    }
    int failures = 0;
    auto check = [&](bool ok, const char* what) { printf("  %-66s %s\n", what, ok ? "OK" : "FAIL"); if (!ok) failures++; };
    printf("%s (loot): %d things grabbed in %d rounds, %d times the same thing as the friend\n", host ? "host" : "join", grabs, (int)ps.size(), both);
    int doubled = 0, lost = 0;
    for (auto& p : ps) {
        if (p.def[0] == 't') continue;
        int n = Count(p.def);
        if (n != p.n) printf("  %s: %d instead of %d\n", p.def, n, p.n);
        doubled += n > p.n, lost += n < p.n;
    }
    check(round == (int)ps.size() - 1 && grabs >= 4, "everything was played");
    check(!doubled, "both took the same thing in the same moment: there's one");
    check(!lost, "...and nothing is lost");
    check(Count("Item_Mag") == 1, "one magazine in the gun both took");
    // each game has one more that's nobody's, of its own kind; if only the joiner got it, it's the club
    check(Count("Item_Axe") + Count("Item_Club") == 2, "an enemy's weapon both took: there's one");
    check(!host || !tookEnemys || Count("Item_Axe") == 2, "...and the host's counts");
    int look = 0; for (auto& n : g_net) look += n.lookalike || !UAlive(n.key);
    check(!look, "what's shared is really here");
    printf(failures ? "SOME FAILED\n" : "ALL OK\n");
    _exit(failures ? 1 : 0);
}
