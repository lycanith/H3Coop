// Seventh scenario of net_test ("grabs"): both reach for the same pistol at random, for 8 s, with lost packets

static int Grabs(bool host, double secs) {
    NA.mIsHeld = MI(f_isHeld);
    double start = NowSec(), grabbedAt = 0, holdFor = 0, nextTry = 0, mineFrom = 1e9;
    bool wasMine = false, holding = false, finalGrab = false;
    int grabs = 0, pulled = 0, ownPulled = 0, latePulls = 0, finalPulls = 0; double longestPull = 0;
    auto rnd = [](double a, double b) { return a + (b - a) * (rand() % 1000) / 1000.0; };
    auto mineNow = [](FObj* st) { NetItem* n = NetByKey((Il2CppObject*)VrbOf(st)); return n && n->mine; };
    // GRABS_MAG: the pistol has a magazine in it, and half the grabs take it by the magazine
    bool withMag = getenv("GRABS_MAG") != nullptr;
    if (withMag && host) { FObj* m = MakeItem("Item_Mag", {1, 0, 1}, 7); JoinInto(m->go, Find("Item_Pistol")->go); }
    while (NowSec() - start < secs) {
        double t = NowSec() - start;
        if (!host && !g_havePeer) g_havePeer = ResolvePeer();
        Receive();
        if (g_havePeer) {
            static uint32_t seq = 0; StatePacket sp = {}; memcpy(sp.magic, "H3C1", 4); sp.version = kProtocol; sp.seq = ++seq; sp.sceneHash = 7;
            SendNoLoss(&sp, sizeof(sp));
        }
        SendEvents(false);
        g_smooth[1] = {-0.3f, 1.2f, 0.4f, 0, 0, 0, 1}; g_smooth[2] = {0.3f, 1.2f, 0.4f, 0, 0, 0, 1};
        FObj *gun = Find("Item_Pistol"), *in = FLD(g_hand[0], O_HOLD, FObj*);
        if (!gun || !mineNow(gun)) mineFrom = 1e9; else if (mineFrom > t) mineFrom = t;
        if (holding && (!in || !Live(in))) {  // let go of for us: the friend has it
            double had = t - grabbedAt;
            pulled++; ownPulled += wasMine; latePulls += had > 1.5; finalPulls += finalGrab; if (had > longestPull) longestPull = had;
            holding = finalGrab = false;
            if (in) Drop(0);
            nextTry = t;  // the grip is still closed
        }
        bool playing = t < 8.0 && (host ? t > 0.5 : gun && NetByKey((Il2CppObject*)VrbOf(gun))), last = !host && t > 9.5;  // the host picks it up first; the friend waits until it's shared: both taking unshared loot at once is another matter
        if (holding && !last && (t - grabbedAt > holdFor || !playing)) {
            Drop(0); holding = false; gun->go->pos = {(float)rnd(0, 3), 0, (float)rnd(0, 3)}; nextTry = t + rnd(0, 0.5);
        }
        if (!holding && gun) Hover(0, gun);  // a while before it's grabbed: that's how the mod knows where it lay
        if (!holding && gun && (playing || last) && t >= nextTry) {
            bool mine = t - mineFrom > 1.5;
            FObj* by = gun; if (withMag && !last && rand() % 2) if (FObj* m = Find("Item_Mag")) if (KeyVrb((Il2CppObject*)VrbOf(m)) == (Il2CppObject*)VrbOf(gun)) by = m;
            if (Grab(0, by)) { holding = true; wasMine = mine; finalGrab = last; grabbedAt = t; holdFor = rand() % 4 ? rnd(0.03, 0.7) : rnd(1.5, 2.5); grabs++; }
        }
        if (holding) if (FObj* st = FLD(g_hand[0], O_HOLD, FObj*)) st->go->pos = {g_handT[0]->pos.x, g_handT[0]->pos.y, g_handT[0]->pos.z + 0.1f};
        ItemsFrame((Il2CppObject*)g_player, 7, true, 0.011f);
        MsgPump();
        usleep(11000);
    }
    int failures = 0;
    auto check = [&](bool ok, const char* what) { printf("  %-66s %s\n", what, ok ? "OK" : "FAIL"); if (!ok) failures++; };
    FObj* gun = Find("Item_Pistol");
    printf("%s (grabs): %d grabs, %d pulled out of the hand (the longest held %.2f s)\n", host ? "host" : "join", grabs, pulled, longestPull);
    check(grabs > 1, "both got it several times");
    check(ownPulled == 0, "what was yours already is never pulled out of your hand");
    check(latePulls == 0, "nor what you've held for a while");
    check(Count("Item_Pistol") == 1, "one pistol");
    if (withMag) check(Count("Item_Mag") == 1, "one magazine: no ghost double of it or the pistol (63)");  // ran.py: only in grabmag.sh
    if (host) check(gun && !mineNow(gun) && VrbOf(gun)->kin && fabsf(gun->go->pos.x + 0.3f) < 0.05f && fabsf(gun->go->pos.y - 1.2f) < 0.05f, "in the end: it's in the friend's hand");
    else check(gun && holding && mineNow(gun) && !VrbOf(gun)->kin && finalPulls == 0, "in the end: it's in your hand, and yours");
    printf(failures ? "SOME FAILED\n" : "ALL OK\n");
    _exit(failures ? 1 : 0);
}
