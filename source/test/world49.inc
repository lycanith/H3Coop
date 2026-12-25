// Part of "units": 0.49, what the two of you see of loose things, bodies and the level
struct Loose49 {  // one game, the friend's packets made by hand
    double t; int seq = 0;
    std::vector<std::function<void()>> back;
    template <class T> void keep(T& v) { T was = v; back.push_back([&v, was] { v = was; }); }
    Loose49() {
        keep(H.mRbGetLin), keep(H.mRbGetAng), keep(H.mRbLinVel), keep(H.mRbAngVel), keep(H.mRbDetect), keep(U.mPlayerHead), keep(NU), keep(g_cfg), keep(g_remote), keep(g_netPlayer), keep(E.peerSession), keep(g_mySession), keep(g_netLevel), keep(g_track), keep(NA.ok);
        for (int i = 0; i < 3; i++) keep(g_smooth[i]);
        for (int i = 0; i < 2; i++) keep(g_handT[i]->pos), keep(g_held[i]);
        H.mRbGetLin = H.mRbGetAng = MI(+[](Il2CppObject*, const MethodInfo*) { return Vec3{0, 0, 0}; });
        H.mRbLinVel = H.mRbAngVel = MI(+[](Il2CppObject*, Vec3, const MethodInfo*) {});
        H.mRbDetect = MI(+[](Il2CppObject*, bool, const MethodInfo*) {});
        U.mPlayerHead = MI(+[](Il2CppObject*, const MethodInfo*) { static FObj* h = New(&kObj); h->pos = {77, 1.6f, 0}; return (Il2CppObject*)h; });
        NU.tried = NU.ok = true; NA.ok = true; g_cfg.mode = Config::HOST; g_haveRemote = g_havePeer = true; g_lastRecv = NowSec(); E.peerSession = g_mySession = 5; g_netLevel = 7;
        g_net.clear(); g_net.reserve(32); g_netPlayer = (Il2CppObject*)g_player; g_held[0] = g_held[1] = {}; g_handT[0]->pos = {90, 1, 0}, g_handT[1]->pos = {90, 1, 1};
        t = NowSec(); g_track = FriendTrack(); g_trackBase = g_trackWas = 0; g_time.frames = 100; tick(0.0);
    }
    ~Loose49() { g_net.clear(); for (auto& f : back) f(); }
    void tick(double dt) { g_time.frames += dt, t += dt, g_netFrameNo++; g_lastRecv = NowSec(); g_track.n = 2, g_track.play = g_time.frames - 0.06, g_track.pace = g_time.frames; }
    void frame(int k = 1) { for (; k > 0; k--) tick(1 / 90.0), NudgeFrame(t), FriendItems(t, 1 / 90.f); }
    NetItem& item(uint32_t id, FObj* st, bool mine, uint8_t kind = NK_WORLD) {
        g_net.emplace_back(); NetItem& x = g_net.back(); x.id = id, x.mine = mine, x.key = (Il2CppObject*)VrbOf(st), x.init = true, x.kind = x.curKind = kind, x.fromSession = 5;
        const Vec3 p = st->go->pos; x.target = x.rel = x.cur = {p.x, p.y, p.z, 0, 0, 0, 1}; snprintf(x.name, sizeof(x.name), "%s", st->go->name.c_str()); return x; }
    void says(NetItem& n, uint8_t kind, Pose p, uint8_t flags = 0, uint32_t parent = 0) {
        NetPosePacket k = {}; memcpy(k.magic, kNetPoseMagic, 4); k.session = 5, k.level = g_netLevel, k.seq = ++seq, k.count = 1, k.at = (uint32_t)(int64_t)(g_time.frames * 1e4);
        NetPoseEntry& e = k.e[0]; e.id = n.id, e.epoch = n.epoch, e.parent = parent, e.kind = kind, e.flags = flags; e.p[0] = p.px, e.p[1] = p.py, e.p[2] = p.pz; e.q[3] = Q16(1); OnNetPosePacket((char*)&k, offsetof(NetPosePacket, e) + sizeof(NetPoseEntry)); }
};
static Pose P49(float x, float y = 1, float z = 0) { return {x, y, z, 0, 0, 0, 1}; }
static float Far49(const FObj* st, const Pose& p) { return sqrtf(Dist2(st->go->pos, {p.px, p.py, p.pz})); }
// ==== W1: a thing of theirs, yours for a while, theirs again (TRACKNEW_OFF) ====
static void TrackNew49(const std::function<void(bool, const char*)>& check) {
    Loose49 w; FObj *can = MakeItem("Item_Can", {200, 1, 0}, 0), *near = MakeItem("Item_Can", {210, 1, 0}, 0), *tray = MakeItem("Item_Sword49", {220, 1, 0}, 0), *shell = MakeItem("Item_Can", {220, 1.1f, 0}, 0);
    NetItem &c = w.item(2350, can, false), &d = w.item(2351, near, false);
    for (int i = 0; i < 5; i++) w.says(c, NK_WORLD, P49(200)), w.says(d, NK_WORLD, P49(210)), w.frame(3);
    MakeMine(2350), MakeMine(2351); can->go->pos = {205, 1, 0}, near->go->pos = {211, 1, 0}; w.frame(5);
    LoseItem(c, c.epoch + 1, "your friend took %s from you"), LoseItem(d, d.epoch + 1, "your friend took %s from you"); w.frame();
    float a = Far49(can, P49(205)), b = Far49(near, P49(211)); w.frame(3); a = fmaxf(a, Far49(can, P49(205))), b = fmaxf(b, Far49(near, P49(211)));
    printf("  (theirs again, nothing heard yet: %.3f and %.3f m off)\n", a, b);
    check(a < 0.01f && b < 0.01f, "2350: a thing that was yours meanwhile is taken by your friend: it stays where it is until they say more (W1)");
    float least = 999; for (int i = 0; i < 12; i++) { w.says(d, NK_WORLD, P49(211.3f + i * 0.02f)); for (int k = 0; k < 3; k++) w.frame(), least = fminf(least, near->go->pos.x); }
    printf("  (then: nearest %.3f, in the end %.3f)\n", least, near->go->pos.x);
    check(least > 210.99f && Far49(near, P49(211.5f)) < 0.06f, "2351: ...and goes on from there with them, never back towards where they had it before (W1)");
    NetItem& y = w.item(2352, tray, false); w.item(2353, shell, false); NetItem& s = *NetById(2353); (void)y;
    w.says(s, NK_WORLD, {0, 0.1f, 0, 0, 0, 0, 1}, NF_RIDES, 2352); w.frame(20); const float on = Far49(shell, P49(220, 1.1f));
    MakeMine(2353); shell->go->pos = {223, 1, 0}; w.frame(3); LoseItem(s, s.epoch + 1, "your friend took %s from you"); w.frame(3);
    check(on < 0.01f && Far49(shell, P49(223)) < 0.01f, "2352: ...one you took off their tray doesn't lie on it again for a moment (W1)");
}
// ==== W2: they burst: what they hold and wear goes with them (GEARHIDE_OFF) ====
static void Hidden49(const std::function<void(bool, const char*)>& check) {
    Loose49 w; w.keep(g_burst), w.keep(g_haveRemote); for (auto& p : g_ghost) w.keep(p); w.keep(g_ghostVisible);
    for (auto& p : g_ghost) p.go = (Il2CppObject*)New(&kGO), p.tr = p.go;
    g_cfg.hotdog = false; g_remote.sceneHash = 9; g_remote.flags = 0; g_burst.at = -1;
    FObj *gun = MakeItem("Item_Can", {230, 1, 0}, 0), *hat = MakeItem("Item_Can", {230, 2, 0}, 0), *mag = MakeItem("Item_Can", {230, 1, 0}, 0), *lies = MakeItem("Item_Can", {232, 0, 0}, 0);
    NetItem &g = w.item(2355, gun, false, NK_RIGHT), &h = w.item(2356, hat, false, NK_BODY), &m = w.item(2357, mag, false, NK_ITEM); w.item(2358, lies, false);
    g.target = g.rel = {0, 0, 0.1f, 0, 0, 0, 1}, h.target = h.rel = {0, 0, 0, 0, 0, 0, 1}, m.parent = 2355, m.target = m.rel = kNoPose;
    auto frames = [&](int k, float x) { for (int i = 0; i < k; i++) { w.tick(1 / 90.0), g_remote.head = P49(x, 1.6f), g_remote.left = g_remote.right = P49(x), g_track.n = 0, UpdateGhost(9, 1 / 90.f), g_track.pace = g_time.frames, NudgeFrame(w.t), FriendItems(w.t, 1 / 90.f); } };
    frames(30, 230); const bool shown = gun->go->active && hat->go->active && mag->go->active && fabsf(gun->go->pos.x - 230) < 0.05f;
    g_burst.at = NowSec(), g_burst.hide = 4; frames(3, 230); const bool gone = !gun->go->active && !hat->go->active && !mag->go->active, still = lies->go->active;
    check(shown && gone, "2355: your friend bursts: what's in their hand, in that and on their body goes with them, nothing hangs in the air (W2)");
    check(still, "2356: ...what they had put down stays (W2)");
    BurstOver(); frames(2, 240); check(gun->go->active && hat->go->active && mag->go->active && fabsf(gun->go->pos.x - 240) < 0.05f && fabsf(hat->go->pos.x - 240) < 0.05f, "2357: ...they're back: it's on them at once, where they are now (W2)");
}
// ==== W10: a speedloader changes hands (CARRIEDNEW_OFF) ====
static void Carried49(const std::function<void(bool, const char*)>& check) {
    Loose49 w; NetItem& n = w.item(2376, MakeItem("Item_Can", {234, 1, 0}, 0), true); n.carried.assign(1, NetItem::RoundList(6, {7u, false})); n.rounds.assign(1, NetItem::RoundList(3, {7u, false}));
    LoseItem(n, n.epoch + 1, "%s is theirs"); check(!n.mine && n.rounds.empty() && n.carried.empty(), "2376: your friend takes back a speedloader you emptied: the six it had when it was theirs don't come back (W10)");
}
// ==== W6: it lies on something that isn't here yet (RIDEWAIT_OFF) ====
static void Ride49(const std::function<void(bool, const char*)>& check) {
    Loose49 w; FObj *shell = MakeItem("Item_Can", {240, 1, 0}, 0), *tray = MakeItem("Item_Sword49", {241, 1, 0}, 0); g_smooth[1] = P49(240); NetItem& s = w.item(2360, shell, false, NK_LEFT); s.target = s.rel = {0.02f, 0, 0.05f, 0, 0, 0, 1};
    w.frame(20); const Pose was = GoPose((Il2CppObject*)shell->go); float far = 0; for (int i = 0; i < 10; i++) { w.says(s, NK_WORLD, {0, 0.05f, 0, 0, 0, 0, 1}, NF_RIDES, 2361); w.frame(2); far = fmaxf(far, Far49(shell, was)); }
    printf("  (on something that isn't here: %.3f m off)\n", far); check(far < 0.01f, "2360: a thing lies on something of theirs that isn't here yet: it waits where it is (W6)");
    w.item(2361, tray, false); w.says(s, NK_WORLD, {0, 0.05f, 0, 0, 0, 0, 1}, NF_RIDES, 2361); w.frame(40); check(Far49(shell, P49(241, 1.05f)) < 0.01f, "2361: ...and lies on it once that's there (W6)");
}
// ==== W8: your body pushes nothing (NUDGEBODY_OFF) ====
static void Body49(const std::function<void(bool, const char*)>& check) {
    Loose49 w; static float x; x = 249.5f; U.mPlayerHead = MI(+[](Il2CppObject*, const MethodInfo*) { static FObj* h = New(&kObj); h->pos = {x, 1.6f, 0.1f}; return (Il2CppObject*)h; });
    FObj* can = MakeItem("Item_Can", {250, 0.1f, 0}, 0); NetItem& c = w.item(2363, can, false); c.nudgeSeen = c.target; w.t += 5; bool loose = false;
    for (int i = 0; i < 90; i++) x += 1 / 90.f, w.frame(), loose |= c.nudge.free; check(!loose && !c.mine, "2363: you walk past what your friend put down, your hands far off: it stays as it is, theirs (W8)");
    g_handT[1]->pos = {250, 0.1f, -0.2f}; w.t += 1; w.frame(3); check(c.nudge.free, "2364: ...your hand comes near: it can be pushed (W8)");
}
// ==== W5: the level's loot, pushed before anybody took it (LOOTPUSH_OFF) ====
static void Loot49(const std::function<void(bool, const char*)>& check) {
    Loose49 w; w.keep(g_levelSeedNow), w.keep(g_levelSince), w.keep(NA.offInStorage), w.keep(orig_ThrowableCollide), w.keep(NU.offHandCol), w.keep(NU.offHandBody); static FObj* hand = nullptr; hand = New(&kObj, "hand");
    NU.mOther = MI(+[](Il2CppObject* c, const MethodInfo*) { return c; }); orig_ThrowableCollide = [](Il2CppObject*, Il2CppObject*, const MethodInfo*) {}; NA.offInStorage = 0x70; g_levelSeedNow = 99; g_remote.sceneHash = 7;
    LooseForget(); ForgetBoxed(); for (GcHandle h : g_dynamic) il2cpp_gchandle_free(h); g_dynamic.clear(); g_storables.clear(); g_looseLevel = 7;
    FObj *box = MakeItem("Item_Can", {260, 0, 0}, 0), *by = MakeItem("Item_Can", {262, 0, 0}, 0), *mob = MakeItem("Item_Can", {264, 0, 0}, 0); for (FObj* s : {box, by, mob}) NoteStorable((Il2CppObject*)s); g_levelSince = NowSec() - 20;
    FObj* hc = New(&kObj); FLD(hc, 0x20, FObj*) = hand; FObj* was = FLD(g_hand[1], 0x30, FObj*); FLD(g_hand[1], 0x30, FObj*) = hc; NU.offHandCol = 0x30, NU.offHandBody = 0x20;
    auto frame = [&](int k) { for (; k > 0; k--) LooseLootFrame(7, w.t), w.frame(); }; auto bump = [&](FObj* st, FObj* with) { g_collideLooks = 0; hk_ThrowableCollide((Il2CppObject*)CompOf(st->go, &kReachT), (Il2CppObject*)with, nullptr); };
    auto net = [&](FObj* st) { return NetByKey((Il2CppObject*)VrbOf(st)); };
    frame(3); bump(box, hand), bump(by, hand), bump(mob, New(&kObj, "leg")); frame(2); check(!net(box) && !net(by), "2365: your hand only touches loot nobody has taken: nothing is shared for that (W5)");
    box->go->pos.x += 0.05f, mob->go->pos.x += 0.05f; frame(2); NetItem* n = net(box);
    check(n && n->mine && n->was.loot && fabsf(n->was.at.x - 260) < 0.01f && fabsf(n->was.home.x - 260) < 0.01f, "2366: you push a piece: it's shared at once, known by where it lay, so your friend sees it slide (W5)");
    check(!net(by) && !net(mob), "2367: ...the one beside it isn't, nor one that something else pushed (W5)");
    FLD(g_hand[1], 0x30, FObj*) = was; LooseForget(); ForgetBoxed();
}
// ==== W3, W4, W7: what blows up when it's shot (called by Props48, world48.inc: two games in turn) ====
static void Props49(const std::function<void(bool, const char*)>& check, const std::function<void()>& frame, const std::function<void(double)>& run, std::vector<std::string> (&post)[2], int& lose) {
    PropGame &A = g_propG[0], &B = g_propG[1]; PropSim &a = A.w[3], &b = B.w[3]; lose = 0; auto hold = [&](PropSim& p, bool on) { FLD(p.in, PC_HANDS, char*) = on ? MkList({g_hand[1]}) : MkList({}); };
    auto known = [&]() -> SyncProp& { for (auto& p : B.known) if (fabsf(p.home.x - 7) < 0.1f) return p; return B.known[0]; };
    // W4: thrown at 5 m/s; how even it goes in the other game
    hold(a, true); A.hand = {7, 1, 0}; a.go->pos = {7, 1, 0.1f}; run(0.3); hold(a, false); A.hand = {50, 0, 0}; float lo = 99, hi = 0, off = 0; double t0 = NowSec(), bt = t0; float bz = b.go->pos.z;
    for (double t; (t = NowSec() - t0) < 1.0;) { a.go->pos = {7, 1, 0.1f + 5 * (float)t}; const float z = b.go->pos.z; const double at = NowSec(); frame(); (void)z; const float v = (b.go->pos.z - bz) / (float)(at - bt); if (t > 0.3 && at - bt > 0.002) lo = fminf(lo, v), hi = fmaxf(hi, v), off = fmaxf(off, fabsf(b.go->pos.z - (0.1f + 5 * (float)(t - 0.06)))); bz = b.go->pos.z, bt = at; }
    printf("  (thrown at 5 m/s: here between %.1f and %.1f m/s, at most %.2f m from where it was at the moment shown)\n", lo, hi, off);
    check(lo > 3.8f && hi < 6.2f && off < 0.15f, "2370: your friend throws a gas bottle: it flies evenly here, at the moment their hands are shown (W4)");
    run(1.5); check(!b.rb->kin && sqrtf(Dist2(a.go->pos, b.go->pos)) < 0.02f, "2371: ...it comes to rest: in the same place in both, and loose again (W4)");
    { const float z0 = a.go->pos.z; for (double s = NowSec(), t; (t = NowSec() - s) < 1.2;) a.go->pos.z = z0 + 0.12f * (float)t, frame(); const float lag = a.go->pos.z - b.go->pos.z; run(0.8); printf("  (rolls slowly: %.3f m behind)\n", lag); (void)lag;
      a.go->pos.z += 0; check(fabsf(a.go->pos.z - b.go->pos.z) < 0.02f, "2372: ...one that rolls slowly ends in the same place too (W4)"); }
    // W7: a word from before they let go comes late
    hold(a, true); A.hand = {7, 1.5f, 3}; a.go->pos = {7, 1.5f, 3.1f}; run(0.3); const std::string kept = g_lastWord[0];
    hold(a, false); A.hand = {50, 0, 0}; for (int i = 0; i < 12; i++) a.go->pos.z += 0.05f, frame(); const float before = b.go->pos.z; const int free = known().hand; if (!kept.empty()) post[1].push_back(kept); frame();
    printf("  (a late word of the hand: %zu bytes, hand %d, then %d)\n", kept.size(), free, known().hand); check(!kept.empty() && free == 0 && known().hand == 0 && b.go->pos.z > before - 0.01f, "2369: your friend threw it, and a word from before that comes late: it isn't back in their hand (W7)"); run(1.5);
    // W3: carried close to what you hold
    B.gun = MakeItem("Item_Can", {7, 1.5f, 5.3f}, 0); FObj* gc = New(&kPropCol); gc->go = B.gun->go; B.gun->go->comps.push_back(gc); g_propLets.clear(); hold(a, true); A.hand = {7, 1.5f, 5}; a.go->pos = {7, 1.5f, 5.1f}; run(0.5);
    FObj* pc = CompOf(b.go, &kPropCol); const bool lets = g_propLets.count({pc, gc}); check(lets && g_propLets.size() == 1, "2373: your friend's gas bottle comes close to your gun: it goes through it, it doesn't shove it (W3)");
    B.gun->go->pos = {7, 1.5f, 9}; run(0.2); const bool far = g_propLets.empty(); B.gun->go->pos = {7, 1.5f, 5.3f}; run(0.2); const bool again = !g_propLets.empty(); hold(a, false); A.hand = {50, 0, 0}; run(1.6);
    check(far && again && g_propLets.empty() && !b.rb->kin, "2374: ...further off, or lying still, it's solid to it as ever (W3)"); B.gun = nullptr;
}
static void World49Test(const std::function<void(bool, const char*)>& check) {
    TrackNew49(check); Hidden49(check); Carried49(check); Ride49(check); Body49(check); Loot49(check); Props48(check, true);
}
