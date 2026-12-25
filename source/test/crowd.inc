// Player k's hands are 3 k metres along x, so it shows whose hand a thing is in

static int Crowd(bool host, double secs) {
    NA.mIsHeld = MI(f_isHeld);
    const int players = getenv("CROWD_N") ? atoi(getenv("CROWD_N")) : 3;
    int me = getenv("CROWD_ID") ? atoi(getenv("CROWD_ID")) : 0;
    const bool lateOne = players > 3 && me == players - 1;
    const double late = g_dropPct ? 2.8 : 0;  // packets lost on both legs through the host: the word takes longer
    double start = SameStart(host, 0);
    auto rnd = [](double a, double b) { return a + (b - a) * (rand() % 1000) / 1000.0; };
    auto ownerOf = [](FObj* st) { NetItem* n = st ? NetByKey((Il2CppObject*)VrbOf(st)) : nullptr; return !n ? -1 : n->mine ? MyNumber() : NumberOf(n->who); };
    auto handOf = [](int number) { return Vec3{number * 3 - 0.3f, 1.2f, 0.4f}; };
    auto inHandOf = [&](FObj* st, int number) {
        if (!st) return false;
        Vec3 h = handOf(number), p = st->go->pos;
        return fabsf(p.x - h.x) < 0.06f && fabsf(p.y - h.y) < 0.06f && fabsf(p.z - h.z) < 0.2f;
    };
    int failures = 0;
    uint32_t streams[kMaxPlayers] = {};
    std::vector<bool> done(40);
    double t = 0;
    auto check = [&](bool ok, const char* what) { printf("  %-78s %s\n", what, ok ? "OK" : "FAIL"); if (!ok) failures++; };
    auto at = [&](int i, double when) { if (done[i] || t < when) return false; done[i] = true; return true; };
    MakeItem("Item_Cup", {40, 0, 0}, 0);
    double grabbedAt = 0, holdFor = 0, nextTry = 0, mineFrom = 1e9;
    bool holding = false, wasMine = false;
    int grabs = 0, ownPulled = 0, latePulls = 0, pulled = 0, from[kMaxPlayers] = {}, lastOwner = -1;
    const int last = players - 1;  // who has the pistol at the end of the scramble
    while ((t = NowSec() - start) < secs) {
        if (!host && !g_havePeer) g_havePeer = ResolvePeer();
        Receive();
        const Vec3 mine = handOf(MyNumber());
        g_handT[0]->pos = mine;
        g_handT[1]->pos = {mine.x + 0.6f, mine.y, mine.z};
        if (host || g_havePeer) {
            static uint32_t seq = 0;
            StatePacket sp = {};
            memcpy(sp.magic, "H3C1", 4);
            sp.version = kProtocol; sp.seq = ++seq; sp.sceneHash = 7; sp.head = {mine.x + 0.3f, 1.7f, 0, 0, 0, 0, 1};
            sp.left = {mine.x, mine.y, mine.z, 0, 0, 0, 1}; sp.right = {mine.x + 0.6f, mine.y, mine.z, 0, 0, 0, 1};
            SendNoLoss(&sp, sizeof(sp));
        }
        SendEvents(false);
        for (int s = 1; s < kMaxPlayers; s++)  // as MeetFriendOff does it: there's no meeting point here
            if (g_byeHeard >> s & 1) {
                Who who(s);
                ForgetFriend();
                if (host) for (auto& r : g_link.rows) if (r.player == s) NetWipeRow(r);
            }
        g_byeHeard = 0;
        for (int s = 1; s < kMaxPlayers; s++) {
            Who who(s);
            const Vec3 h = handOf(TheirNumber());
            g_smooth[1] = {h.x, h.y, h.z, 0, 0, 0, 1}; g_smooth[2] = {h.x + 0.6f, h.y, h.z, 0, 0, 0, 1};
        }
        // who's here
        const int early = players > 3 ? players - 1 : players;
        if (!lateOne && at(0, 3.0)) {
            check(FriendsIn() == early - 1, "3 s: everybody has everybody");
            int right = 0;
            for (int s = 1; s < kMaxPlayers; s++) {
                Who who(s);
                if (FriendIn(s) && PeerLive() && fabsf(g_remote.left.px - handOf(TheirNumber()).x) < 0.01f) right++;
            }
            check(right == early - 1, "...and each one's hands are their own");
            if (!g_dropPct) check(MyNumber() == me, "...and their number is where they sit");
            me = MyNumber();  // a lost knock: they came in the other way round
        }
        // the same untouched cup, all in one moment
        if (!lateOne && at(1, 3.2)) Hover(0, Find("Item_Cup"));
        if (!lateOne && at(2, 3.5)) Grab(0, Find("Item_Cup"));
        if (!lateOne && at(3, 4.6)) if (FLD(g_hand[0], O_HOLD, FObj*)) Drop(0);
        if (!lateOne && at(4, 6.3 + late)) {
            check(Count("Item_Cup") == 1, "all took the same loot at once: there's one of it");
            printf("cup %d\n", ownerOf(Find("Item_Cup")));  // the same in every game: run_crowd.sh; the lowest number's, unless it came a moment later
        }
        // everybody at one pistol
        FObj *gun = Find("Item_Pistol"), *in = FLD(g_hand[0], O_HOLD, FObj*);
        const int o = ownerOf(gun);
        if (o != lastOwner && o >= 0) lastOwner = o, from[o]++;
        if (o != MyNumber()) mineFrom = 1e9; else if (mineFrom > t) mineFrom = t;
        const bool scramble = t > (lateOne ? 9.0 : host ? 5.0 : 5.3) && t < 13.0;
        if (holding && (!in || !Live(in))) {
            const double had = t - grabbedAt;
            pulled++; ownPulled += wasMine; latePulls += had > 1.5;
            holding = false;
            if (in) Drop(0);
            nextTry = t;
        }
        if (holding && t < 13.4 && (t - grabbedAt > holdFor || !scramble)) {
            Drop(0); holding = false;
            gun->go->pos = {(float)rnd(0, 3), 0, (float)rnd(0, 3)};
            nextTry = t + rnd(0.05, 0.7);
        }
        if (!holding && gun && t > 4.8 && t < 13.4) Hover(0, gun);
        if (!holding && gun && scramble && t >= nextTry && (host || o >= 0)) {
            const bool was = t - mineFrom > 1.5;
            if (Grab(0, gun)) { holding = true; wasMine = was; grabbedAt = t; holdFor = rand() % 4 ? rnd(0.03, 0.6) : rnd(1.5, 2.2); grabs++; }
        }
        if (at(5, 14.0)) {
            printf("player %d of %d: %d grabs, %d let go for somebody; it was", me, players, grabs, pulled);
            for (int k = 0; k < players; k++) printf(" %d's %d times%s", k, from[k], k < players - 1 ? "," : "\n");
            check(grabs > 0 && ownPulled + latePulls <= (g_dropPct ? 1 : 0), "nothing that's yours, or that you've held a while, is pulled out of your hand");
            check(Count("Item_Pistol") == 1, "one pistol after it all");
            check(Count("Item_Knife") == 1 && Count("Item_Cup") == 1, "...one knife, one cup");
        }
        // the last one takes it; the first joiner a knife
        if (me == last && at(6, 14.2)) Hover(0, gun);
        if (me == last && at(7, 14.4)) holding = Grab(0, gun);
        if (me == 1 && at(8, 14.2)) Hover(1, Find("Item_Knife"));
        if (me == 1 && at(9, 14.4)) Grab(1, Find("Item_Knife"));
        if (at(10, 16.0)) {
            for (int s = 1; s < kMaxPlayers; s++) streams[s] = g_evOf[s].restarts;
            check(FriendsIn() == players - 1, "16 s: everybody's here, the late one too");
            if (!g_dropPct) check(ownerOf(gun) == last && (me == last ? holding : inHandOf(gun, last)), "the pistol is in the last one's hand, in every game");
            FObj* k = Find("Item_Knife");
            if (!g_dropPct) check(ownerOf(k) == 1 && (me == 1 || (k && fabsf(k->go->pos.x - handOf(1).x - 0.6f) < 0.06f)), "...and the knife in the first joiner's other hand");
        }
        VS.tried = true;  // no sound engine here
        if (me == last && t > 14.5 && t < 15.5) {  // 157: the last one speaks into the radio for a second
            static VoiceOut voice;
            static double next = 14.5;
            auto send = [](const VoicePacket& p, size_t n) { NetSend(&p, n); };
            for (; next < t; next += 0.02) {
                int16_t s[kVoBlock];
                for (int k = 0; k < kVoBlock; k++) s[k] = (int16_t)(4000 * sin(k * 0.3));
                voice.block(s, true, true, send);
            }
        }
        if (at(19, 16.2) && !VoiceOff()) {
            int theirs = 0, others = 0;
            EachFriend([&] { (TheirNumber() == last ? theirs : others) += (int)g_mouth.in.came; });
            printf("  (%d packets of a voice from player %d, %d from others)\n", theirs, last, others);
            check(!others && (me == last ? !theirs : theirs > (g_dropPct ? 10 : 22)), "3408: one speaks into the radio: every other game gets it, as that player's, also through the host");
        }
        if (me == 1 && at(11, 16.5)) {  // quits to the title
            for (int k = 0; k < (g_dropPct ? 4 : 1); k++) MeetGoodbye();  // all three lost: they'd be waited for
            NetFlush();
            printf(failures ? "SOME FAILED\n" : "ALL OK\n");
            _exit(failures ? 1 : 0);
        }
        if (at(12, 18.5)) {
            check(FriendsIn() == players - 2, "18.5 s: the first joiner has left, the others are still here");
            FObj* k = Find("Item_Knife");
            if (!g_dropPct) check(k && Count("Item_Knife") == 1 && ownerOf(k) == 0, "3267: ...what they held fell there, once, the same one's in every game (143)");
            check(Count("Item_Cup") == 1, "...what they had put down is still there, once");
            printf("cup later %d\n", ownerOf(Find("Item_Cup")));  // somebody who's still here
            printf("gun later %d\n", ownerOf(gun));  // the same in every game
            if (!g_dropPct) check(ownerOf(gun) == last && (me == last ? holding : inHandOf(gun, last)), "...and the pistol still in the last one's hand");
        }
        if (me == last && at(13, 18.8)) if (FLD(g_hand[0], O_HOLD, FObj*)) Drop(0), holding = false, gun->go->pos = {1, 0, 1};
        if (host && at(14, 19.2)) Hover(0, gun);
        if (host && at(15, 19.6)) holding = Grab(0, gun);
        if (host && at(16, 19.2)) Hover(1, Find("Item_Cup"));
        if (host && at(17, 19.7)) Grab(1, Find("Item_Cup"));
        if (at(18, 21.5)) {
            check(Count("Item_Knife") == 1 && (g_dropPct || ownerOf(Find("Item_Knife")) == 0), "3268: ...what the first joiner held is still there, once (143)");
            if (FObj* k = Find("Item_Knife")) {
                NetItem* n = NetByKey((Il2CppObject*)VrbOf(k));
                printf("  (the knife here: %s", n ? "shared" : "nobody's");
                if (n) printf(", number %x, %s, player %d's, kind %d, epoch %u", n->id, n->mine ? "mine" : "theirs", NumberOf(n->who), n->kind, n->epoch);
                printf("; %.2f %.2f %.2f, %d of them)\n", k->go->pos.x, k->go->pos.y, k->go->pos.z, Count("Item_Knife"));
            }
            check(ownerOf(gun) == 0 && Count("Item_Pistol") == 1 && (host ? holding : inHandOf(gun, 0)), "21.5 s: the host has the pistol now, in every game");
            check(ownerOf(Find("Item_Cup")) == 0 && Count("Item_Cup") == 1, "...and the cup");
            bool same = true;
            for (int s = 1; s < kMaxPlayers; s++) same &= !FriendIn(s) || g_evOf[s].restarts == streams[s];
            check(same, "...and nobody took the others for a new game because one left");
        }
        for (int h = 0; h < 2; h++)
            if (FObj* st = FLD(g_hand[h], O_HOLD, FObj*)) st->go->pos = {g_handT[h]->pos.x, g_handT[h]->pos.y, g_handT[h]->pos.z + 0.1f};
        ItemsFrame((Il2CppObject*)g_player, 7, true, 0.011f);
        MsgPump();
        NetFlush();
        usleep(11000);
    }
    printf(failures ? "SOME FAILED\n" : "ALL OK\n");
    _exit(failures ? 1 : 0);
}
