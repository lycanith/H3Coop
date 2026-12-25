// Scenario of net_test ("far", 22): three games, and the way to one of them is long (lagproxy.py, run_far.sh)
static int Far(bool host, double secs) {
    NA.mIsHeld = MI(f_isHeld);
    const double start = SameStart(host, 0);
    auto handOf = [](int n) { return Vec3{n * 3 - 0.3f, 1.2f, 0.4f}; };
    auto ownerOf = [](FObj* st) { NetItem* n = st ? NetByKey((Il2CppObject*)VrbOf(st)) : nullptr; return !n ? -1 : n->mine ? MyNumber() : NumberOf(n->who); };
    int failures = 0, turn = 0, made = 0, was = -1; double t = 0, nextBusy = 5; bool open = false;
    auto check = [&](bool ok, const char* what) { printf("  %-78s %s\n", what, ok ? "OK" : "FAIL"); if (!ok) failures++; };
    while ((t = NowSec() - start) < secs) {
        if (!host && !g_havePeer) g_havePeer = ResolvePeer();
        Receive();
        const int me = MyNumber(); const Vec3 mine = handOf(me);
        g_handT[0]->pos = mine; g_handT[1]->pos = {mine.x + 0.6f, mine.y, mine.z};
        if (host || g_havePeer) {
            static uint32_t seq = 0; StatePacket sp = {}; memcpy(sp.magic, "H3C1", 4);
            sp.version = kProtocol; sp.seq = ++seq; sp.sceneHash = 7; sp.head = {mine.x + 0.3f, 1.7f, 0, 0, 0, 0, 1};
            sp.left = {mine.x, mine.y, mine.z, 0, 0, 0, 1}; sp.right = {mine.x + 0.6f, mine.y, mine.z, 0, 0, 0, 1};
            NetSend(&sp, sizeof(sp));
        }
        SendEvents(false);
        for (int s = 1; s < kMaxPlayers; s++) { Who who(s); const Vec3 h = handOf(TheirNumber()); g_smooth[1] = {h.x, h.y, h.z, 0, 0, 0, 1}; g_smooth[2] = {h.x + 0.6f, h.y, h.z, 0, 0, 0, 1}; }
        FObj* gun = Find("Item_Pistol");
        if (t > 4 && !open) open = true, check(FriendsIn() == 2, "everybody has everybody");
        // to and fro: whoever has it lets go 0.15 s before the other one's turn
        const double due = 5 + turn * 0.4;
        if (me < 2 && t < 16) Hover(0, gun);
        if (turn < 25 && t >= due - 0.15 && (turn + 1) % 2 == me && FLD(g_hand[0], O_HOLD, FObj*)) Drop(0);
        if (turn < 25 && t >= due) { if (turn % 2 == me) printf("%s %d %.4f\n", Grab(0, gun) ? "did" : "missed", turn, NowSec()); turn++; }
        const int o = ownerOf(gun);
        if (o != was) { if (o >= 0 && o != me) printf("saw %d %.4f\n", o, NowSec()); was = o; }
        if (me == 2 && t > 4) Hover(1, Find("Item_Knife"));
        // the far one keeps everybody busy
        if (me == 2 && t >= nextBusy && t < 15.5) {
            nextBusy = t + 0.1; static int k = 0; if (FLD(g_hand[1], O_HOLD, FObj*)) Drop(1); else Grab(1, Find("Item_Knife"));
            if (++k % 4 == 0 && made < 20) { FObj* c = MakeItem("Item_Cup", {40.f + made * 2, 0, 5}, 0); Hover(0, c); Grab(0, c); made++; } else if (FLD(g_hand[0], O_HOLD, FObj*)) Drop(0);
        }
        for (int h = 0; h < 2; h++) if (FObj* st = FLD(g_hand[h], O_HOLD, FObj*)) st->go->pos = {g_handT[h]->pos.x, g_handT[h]->pos.y, g_handT[h]->pos.z + 0.1f};
        ItemsFrame((Il2CppObject*)g_player, 7, true, 0.011f);
        MsgPump(); NetFlush(); usleep(11000);
    }
    check(Count("Item_Pistol") == 1 && Count("Item_Knife") == 1 && Count("Item_Cup") == 20, "one pistol, one knife and the far one's 20 cups, in every game");
    EachFriend([&] { printf("way to %d: %.0f ms\n", NumberOf(g_who), M.way * 1000); });
    printf("owner %d, made %d, cups %d, pistols %d, knives %d\n", ownerOf(Find("Item_Pistol")), made, Count("Item_Cup"), Count("Item_Pistol"), Count("Item_Knife"));
    printf(failures ? "SOME FAILED\n" : "ALL OK\n");
    _exit(failures ? 1 : 0);
}
