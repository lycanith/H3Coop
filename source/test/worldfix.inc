// ==== sounds that go on for good (fx.inc: LOOPS) ====
// Each part names the switch that puts back how it was before: LOOPEND_OFF, WOUNDPACK_OFF
static void LoopsTest(const std::function<void(bool, const char*)>& check, const std::function<FObj*(bool)>& play, int& stops, FObj*& stopped) {
    g_cfg.mode = Config::HOST; g_cfg.shareSounds = true; g_haveRemote = true; g_lastRecv = NowSec(); E.peerSession = 5; FX.tried = true;
    g_keptSounds.clear(); g_fxOut.clear(); g_grinders.clear(); g_here.loading = false;
    FObj* gr = New(&kObj, "grinder"); TB.offGrindSound = 0x30; TB.offGrindPlaying = 0x50;
    g_grindGuid[0] = 0xb72, g_grindGuid[1] = 6;
    g_grinders.push_back(il2cpp_gchandle_new((Il2CppObject*)gr, false));
    double t = NowSec();
    auto run = [&](double secs) { for (double e = t + secs; t < e; t += 0.05) { g_lastRecv = NowSec(); KeptSoundsFrame(t); } };
    auto ends = [&]() { std::vector<std::string> v; for (auto& f : g_fxOut) if ((uint8_t)f.data[0] == FE_SOUND_GOES) v.push_back(f.data); return v; };
    g_net.clear(); FObj* can = MakeItem("Item_Can", {400, 0, 0}, 0);  // something in your hand, right at the grinder
    g_net.emplace_back(); NetItem& mine = g_net.back(); mine.id = 1801, mine.key = (Il2CppObject*)VrbOf(can), mine.mine = mine.init = mine.heldLocal = true;
    FX.spWorld = 0x28;
    auto begin = [&]() { FObj* s = play(true); FLD(gr, 0x50, FObj*) = s; if (!g_keptSounds.empty()) g_keptSounds.back().end = t + 1.5; return s; };
    stops = 0; FObj* s = begin();
    run(6); check(!stops, "you go through the grinder: its sound plays as long as the grinder has it (1800)");
    check(g_fxOut.empty(), "...and doesn't go to your friend as a sound of its own, that nobody would end (1801)");
    FLD(gr, 0x50, FObj*) = nullptr; run(2.5);
    check(stops == 1 && stopped == s, "...the grinder let go of it while it still played: it ends (1802)");
    stops = 0; FObj* s1 = begin(); run(1); FObj* s2 = begin(); run(3);
    check(stops == 1 && stopped == s1, "...started twice: the first one ends, the second goes on (1803)");
    gr->cached = nullptr; run(3); check(stops == 2 && stopped == s2, "...you're somewhere else, the grinder is gone: it ends (1804)");
    auto snd = [&](uint8_t kind, double secs, uint32_t item) {
        g_fxReplay = true; FObj* x = play(false); g_fxReplay = false; KeepSound((Il2CppObject*)x, kind, secs, 0x77, item, "a test's");
        if (!g_keptSounds.empty()) { auto& k = g_keptSounds.back(); k.at = k.toldAt = t, k.end = t + secs; }
        return x; };
    stops = 0; FObj* l = snd(SND_LOOP, 8, 0); run(7); bool early = stops; run(2);
    check(!early && stops == 1 && stopped == l, "a loop the mod plays ends after its time, whatever else happens (1805)");
    stops = 0; l = snd(SND_LOOP, 8, 0); if (!g_keptSounds.empty()) g_keptSounds.back().place = 12345; run(0.5);
    check(stops == 1 && stopped == l, "...and at once when you leave the place it was in (1806)");
    g_fxOut.clear(); FObj* x = snd(SND_MINE, 0, 1801); run(9); size_t on = ends().size(); FLD(x, 0x38, int) = 3; run(1); auto v = ends();
    check(on == 1 && v.size() == 2, "a sound of a thing you hold goes on: your friend is told so now and then, and when it's over (1807)");
    v.resize(2, std::string(14, 0)); stops = 0; g_keptSounds.clear(); FObj* th = snd(SND_FRIEND, 20, 1801); run(15);
    Rd r0(v[0]); r0.u8(); FriendSoundGoes(r0); if (!g_keptSounds.empty()) g_keptSounds.back().end += t - NowSec(); run(8); bool cut = stops;
    Rd r1(v[1]); r1.u8(); FriendSoundGoes(r1); check(!cut && stops == 1 && stopped == th, "...there it plays on as long, and ends with yours (1808)");
    stops = 0; g_keptSounds.clear(); l = snd(SND_FRIEND, 20, 1801); run(22); check(stops == 1 && g_keptSounds.empty(), "...nothing heard of it any more: it ends by itself (1809)");
    for (GcHandle h : g_grinders) il2cpp_gchandle_free(h);
    g_grinders.clear(); g_keptSounds.clear(); g_fxOut.clear(); g_net.clear(); g_grindGuid[0] = 0; TB.offGrindPlaying = 0;
}
// ==== many bullets at once, also into one that's dead by then (wounds.inc: message 57) ====
static void WoundPackTest(const std::function<void(bool, const char*)>& check) {
    g_enemies.clear(); g_woundLate.clear(); g_wc = {}; M.out.clear(); g_haveRemote = true; g_lastRecv = NowSec(); E.peerSession = 5; g_cfg.syncEnemies = true;
    const bool ok = WD.ok; WD.ok = true; WoundLevel();
    EnemyInfo e = {}; e.netId = 1820; e.hitMine = -1e9;  // dead: nobody's hit is noted any more
    memset(g_shotLines, 0, sizeof(g_shotLines));
    NoteShotLine({0, 1, 0}, {0, 0, 300}, true); NoteShotLine({3, 1, 0}, {0, 0, 300}, false);
    WoundOut w; w.at = NowSec() - 0.5; w.at = NowSec(); w.link = 1; w.ra = 0.02f; w.world = {0.05f, 1, 9};
    const double late = NowSec() + 0.5;
    check(WoundYours(w, &e, late) == 1, "your bullet goes into an enemy that's dead by then: the hole is yours, your friend is told (1810)");
    w.world = {3.02f, 1, 9}; check(WoundYours(w, &e, late) == -1, "...one of your friend's isn't told back (1811)");
    w.world = {0, 1, -5}; check(WoundYours(w, &e, late) == -1, "...nor one behind you (1812)");
    {   // 26: a bullet that comes out again is drawn as a line, as a cut is
        const bool was = getenv("WOUNDTHROUGH_OFF") != nullptr; WoundOut c; c.line = true, c.dmg = c.deform = 3.f, c.at = NowSec(), c.world = {0.05f, 1, 9}; const Vec3 in = c.world, out = {0.05f, 1, 9.3f};
        c.through = ShotThrough(c, in, out, c.at, true); e.bladeAt = c.at; check(was || (c.through && WoundYours(c, &e, late) == 1 && c.kind == 1), "your bullet goes through a dead enemy: yours too, and a shot (1840)");
        WoundOut f = c; f.world = {3, 1, 9}, f.through = ShotThrough(f, {3, 1, 9}, {3, 1, 9.3f}, f.at, true) || ShotThrough(f, {3, 1, 9}, {3, 1, 9.3f}, f.at, false); e.bladeAt = -1e9; check(was || (f.through && WoundYours(f, &e, late) == -1), "...your friend's isn't told back (1841)");
        WoundOut k = c; k.dmg = 0.2f, k.deform = 0.1f; const bool cut = !ShotThrough(k, in, out, k.at, true); WoundOut s = c; check(cut && !ShotThrough(s, in, {0.05f, 2, 9}, s.at, true), "...a blade's cut on that line is still a cut (1842)");
    }
    for (int i = 0; i < 200; i++) { w.a = {0.001f * i, 0, 0}; w.line = i % 10 == 0; SendMyWound(w, e, NowSec()); }
    FlushWoundPack(false);
    std::vector<std::string> v; for (auto& f : M.out) v.push_back(f.data);
    for (auto& m : v) ReadMessage(m);
    printf("  (200 at once: %zu messages, %d arrived)\n", v.size(), g_wc.got);
    check(g_wc.got == 200 && v.size() <= 12, "two hundred holes in one frame: all arrive, in a few messages (1813)");
    bool right = g_woundLate.size() == 200; for (size_t i = 0; right && i < 200; i++) right = g_woundLate[i].w.net == 1820 && fabsf(g_woundLate[i].w.a.x - 0.001f * i) < 1e-6f && g_woundLate[i].w.line == (i % 10 == 0);
    check(right, "...each where it was (1814)");
    std::string bad = v.empty() ? "" : v[0].substr(0, v[0].size() - 7); g_wc.got = 0; ReadMessage(bad); check(!v.empty(), "...a cut-off one breaks nothing (1815)");
    g_woundLate.clear(); g_wc = {}; M.out.clear(); WD.ok = ok; memset(g_shotLines, 0, sizeof(g_shotLines));
}
// ==== who was here first (vendo.inc: KeeperFrame): the host decides, the joiner hears it ====
static void KeeperTest(const std::function<void(bool, const char*)>& check) {
    const auto wasMode = g_cfg.mode; const double wasSince = g_sceneSince;
    g_haveRemote = true; g_lastRecv = NowSec(); E.peerSession = 5; g_remote.sceneHash = g_myScene = 77;
    auto sent = [&](int what) { std::vector<std::string> v; for (auto& f : M.out) if (f.data.size() > 1 && (uint8_t)f.data[0] == 56 && f.data[1] == what) v.push_back(f.data); return v; };
    auto ask = [&](double joinerHere, double hostHere) {  // both sides in turn: who keeps the place? 1 the joiner, 0 the host, -1 they don't agree
        double now = NowSec(); M.out.clear(); g_lastRecv = now;
        g_keeper = {}; g_cfg.mode = Config::JOIN; g_sceneSince = now - joinerHere; KeeperFrame(now, true); auto q = sent(4); auto j = g_keeper;
        g_keeper = {}; g_cfg.mode = Config::HOST; g_sceneSince = now - hostHere; for (auto& m : q) ReadMessage(m); KeeperFrame(now, true); auto a = sent(5);
        const bool known = KeeperKnown(), hostKeeps = KeepsPlace();
        g_keeper = j; g_cfg.mode = Config::JOIN; g_sceneSince = now - joinerHere; for (auto& m : a) ReadMessage(m); KeeperFrame(now, true);
        return known && KeeperKnown() && hostKeeps != KeepsPlace() ? (int)KeepsPlace() : -1; };
    check(ask(20, 0.5) == 1, "the friend was in the Hub before the host came back: their shops stay, both know it (1830)");
    check(ask(0.5, 20) == 0, "...the host was first: the host's (1831)");
    check(ask(6, 5) == 0, "...both came together: the host's (1832)");
    KeeperFrame(NowSec(), false); check(!g_keeper.known, "...one of you goes elsewhere: asked anew when you meet again (1833)");
    g_keeper = {}; g_cfg.mode = wasMode; g_sceneSince = wasSince; M.out.clear();
}
