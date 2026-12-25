// Part of "units": 0.48, the level's things
static FClass kLootPt{"LootPoint"};
// ==== what blows up when it's shot (props.inc; PROPS_OFF) ====
static FClass kPropC{"SimpleDestructible"}, kPropIn{"Interactable"}, kPropRb{"Rigidbody"}, kPropCol{"SphereCollider"};
static std::set<std::pair<void*, void*>> g_propLets;  // Physics.IgnoreCollision
enum { PC_RB = 0x20, PC_HP = 0x28, PC_BROKEN = 0x2c, PC_SRC = 0x60, PC_HANDS = 0x60 };
struct PropSim { FObj *go, *s, *rb, *in; double broke = -1; };
struct PropGame { std::vector<PropSim> w; std::vector<SyncProp> known; std::vector<GoneProp> gone; std::vector<Ev> early; uint32_t level = 0, peer = 0; double scanAt = 0, frameAt = 0; int scans = 0, real = 0, harmless = 0, drops = 0; bool host = false; Vec3 hand = {50, 0, 0}; FObj* gun = nullptr; };
static PropGame g_propG[2]; static PropGame* g_propNow = nullptr; static std::vector<std::string> g_propWire; static decltype(il2cpp_runtime_invoke) g_propWas = nullptr;
static PropSim MakeProp(const char* name, Vec3 at) {
    PropSim p = {New(&kGO, name), New(&kPropC), New(&kPropRb), New(&kPropIn)}; p.go->pos = at; p.s->go = p.rb->go = p.in->go = p.go; FObj* col = New(&kPropCol); col->go = p.go; p.go->comps = {p.s, p.rb, p.in, col};
    FLD(p.s, PC_RB, FObj*) = p.rb; FLD(p.s, PC_HP, float) = 30; FLD(p.in, O_IN_GRAB, bool) = true; FLD(p.in, PC_HANDS, char*) = MkList({}); return p;
}
static void PropDestruct(PropSim& p) { if (!FLD(p.s, PC_BROKEN, bool)) FLD(p.s, PC_BROKEN, bool) = true, p.broke = NowSec(); }
static void PropShot(PropSim& p, float takes) {  // OnHit: health, Destruct, and the source is written last
    if (!Live(p.go)) return;
    FLD(p.s, PC_HP, float) -= takes; if (FLD(p.s, PC_HP, float) <= 0) PropDestruct(p); memset(p.s->f + PC_SRC - 0x18, 0x11, 0x30);
}
static Il2CppObject* PropInvoke(const MethodInfo* m, void* self, void** a, Il2CppObject** exc) {
    *exc = nullptr;
    if (PR.mIgnore && m == PR.mIgnore) { std::pair<void*, void*> k(a[0], a[1]); if (*(bool*)a[2]) g_propLets.insert(k); else g_propLets.erase(k); return nullptr; }
    if (m == PR.mDestruct) { for (auto& p : g_propNow->w) if (p.s == self) PropDestruct(p); return nullptr; }
    if (m == NA.mForceDrop && ((FObj*)self)->k == &kPropIn) { FLD((FObj*)self, PC_HANDS, char*) = MkList({}); g_propNow->drops++; return nullptr; }
    return g_propWas(m, self, a, exc);
}
static void Props49(const std::function<void(bool, const char*)>& check, const std::function<void()>& frame, const std::function<void(double)>& run, std::vector<std::string> (&post)[2], int& lose);  // world49.inc
static void Props48(const std::function<void(bool, const char*)>& check, bool of49 = false) {
    auto trackWas = g_track; auto framesWas = g_time.frames; auto colWas = U.colliderType; auto heldWas = g_held[1]; const double clock0 = NowSec() - 10, baseWas = g_trackBase; const uint32_t wasWas = g_trackWas; g_trackBase = 0, g_trackWas = 0; int lose = 30;
    auto prWas = PR; auto ngWas = NG; auto findWas = H.mFindByType; auto invWas = il2cpp_runtime_invoke; auto cfgWas = g_cfg.mode; auto playerWas = g_netPlayer; auto smoothWas = g_smooth[2]; auto outWas = E.outbox; uint32_t peerWas = E.peerSession, meWas = g_mySession; const int srcErr = 0; (void)srcErr;
    g_propWas = invWas; il2cpp_runtime_invoke = PropInvoke; g_netPlayer = (Il2CppObject*)g_player; g_havePeer = true;
    PR.tried = true; PR.ok = !getenv("PROPS_OFF"); PR.type = (Il2CppObject*)&kPropC; PR.interType = (Il2CppObject*)&kPropIn; PR.rb = PC_RB; PR.health = PC_HP; PR.broken = PC_BROKEN; PR.source = PC_SRC; PR.hands = PC_HANDS; PR.mDestruct = MI(2401); PR.mIgnore = MI(2402); U.colliderType = (Il2CppObject*)&kPropCol;
    NG.boomOk = true; NG.srcName = 8; NG.srcSize = 0x30;
    H.mFindByType = MI(+[](Il2CppObject* t, int, int, const MethodInfo*) -> void* { std::vector<FObj*> v; if (t == (Il2CppObject*)&kPropC) for (auto& p : g_propNow->w) if (Live(p.s)) v.push_back(p.s); return MkArray(v); });
    g_propOut = [](const void* p, size_t n) { g_propWire.push_back(std::string((const char*)p, n)); };
    g_mySession = E.peerSession = 5; E.outbox.clear(); bool cut = false, slow = false; std::vector<std::string> post[2]; std::vector<Ev> evs[2];
    PropGame &A = g_propG[0], &B = g_propG[1]; A.host = true;
    auto fresh = [&](PropGame& g) { bool h = g.host; g = PropGame(); g.host = h; for (auto& at : {Vec3{4, 1, 2}, Vec3{5, 1, 2}, Vec3{6, 1, 2}, Vec3{7, 1, 2}}) g.w.push_back(MakeProp("Dstr_JerryCan", at)); };
    fresh(A); fresh(B);
    auto enter = [&](PropGame& g) { g_props.swap(g.known); g_propsGone.swap(g.gone); g_propsEarly.swap(g.early); std::swap(g_propLevel, g.level); std::swap(g_propPeer, g.peer); std::swap(g_propScanAt, g.scanAt); std::swap(g_propScans, g.scans); std::swap(g_propFrameAt, g.frameAt); };
    auto frame = [&]() {
        for (int i = 0; i < 2; i++) {
            PropGame& g = g_propG[i]; g_propNow = &g; enter(g); g_cfg.mode = g.host ? Config::HOST : Config::JOIN; const double now = NowSec(); g_lastRecv = now; g_searchTurn = true;
            g_time.frames = now - clock0; g_track.n = 2, g_track.pace = g_time.frames, g_track.play = g_time.frames - 0.06; g_held[1] = {}; if (g.gun) g_held[1].vrb = (Il2CppObject*)VrbOf(g.gun);  // one clock for both; shown 60 ms late
            g_handT[1]->pos = g.hand; const Vec3 h = g_propG[1 - i].hand; g_smooth[2] = {h.x + 0.05f, h.y, h.z, 0, 0, 0, 1};  // their hand, as it's drawn here
            if (!slow) { for (auto& e : evs[i]) OnPropEvent(e); evs[i].clear(); }
            for (auto& p : post[i]) OnPropPacket(p.data(), p.size());
            post[i].clear(); g_propWire.clear(); PropsFrame(now, 77, !cut);
            if (!cut) for (auto& p : g_propWire) if (g_lastWord[i] = p, rand() % 100 >= lose) post[1 - i].push_back(p);
            for (auto& e : E.outbox) if (!cut) evs[1 - i].push_back(e);
            E.outbox.clear();
            for (auto& p : g.w) if (p.broke > 0 && now - p.broke > 0.15 && Live(p.go)) { const char* s = (char*)p.s->f + PC_SRC - 0x18 + 8; (*(uint16_t*)s == sizeof(kHarmless) - 1 && !memcmp(s + 2, kHarmless, sizeof(kHarmless) - 1) ? g.harmless : g.real)++; Kill(p.go); }
            enter(g);
        }
        usleep(9000); };
    auto run = [&](double s) { for (double t = NowSec(); NowSec() - t < s;) frame(); };
    auto near = [](const PropSim& a, const PropSim& b, float d) { return Dist2(a.go->pos, b.go->pos) < d * d; };
    auto hold = [&](PropSim& p, bool on) { FLD(p.in, PC_HANDS, char*) = on ? MkList({g_hand[1]}) : MkList({}); };
    run(2.0); check(A.known.size() == 4 && B.known.size() == 4, "what blows up when it's shot is found in both games (48)");
    if (of49) Props49(check, frame, run, post, lose);
    else {
    // whose doing it was goes along
    { const uint64_t meWas = g_myEntity; g_myEntity = 0x1111111111111111ull; auto one = [&](PropGame& f, PropGame& t) { fresh(A); fresh(B); run(1.6); PropShot(f.w[3], 40); run(0.08); bool h = false, q = false; for (auto& p : t.known) if (p.quiet) q = true, h = p.hurts; run(0.4); return q ? (int)h : -1; };
      const int yours = one(A, B); g_myEntity = 5; const int enemys = one(B, A); g_myEntity = meWas; check(yours == 0 && enemys == 1, "2550: you shot it: it's your doing in your friend's game too; a Sosig shot it: a Sosig's"); fresh(A); fresh(B); run(2.0); }
    // hits of both add up; broken once
    PropShot(A.w[0], 12); run(0.1); check(fabsf(FLD(B.w[0].s, PC_HP, float) - 18) < 0.01f, "you shoot one: it's worse for wear in your friend's game too (48)");
    PropShot(B.w[0], 20); check(FLD(B.w[0].s, PC_BROKEN, bool), "...their hit breaks it"); run(0.6);
    check(!Live(A.w[0].go) && !Live(B.w[0].go) && A.real == 0 && A.harmless == 1 && B.real == 1 && B.harmless == 0, "...it blows up in both games, and does its damage in one (48)");
    PropShot(A.w[1], 20); PropShot(B.w[1], 20); run(0.8);
    check(!Live(A.w[1].go) && !Live(B.w[1].go) && A.real == 1 && B.real == 1 && A.harmless == 1 && B.harmless == 1, "two hits that only break it together, in the same moment: the host's game breaks it, once (48)");
    // both break it at once: each game's own hit was enough
    PropShot(A.w[2], 40); PropShot(B.w[2], 40); run(0.05); PropShot(B.w[2], 5); run(0.7);
    check(A.real == 2 && B.real == 1 && B.harmless == 2, "both break it in the same moment: only the host's explosion does damage, also if it's hit once more meanwhile (48)");
    // carried
    PropSim &a = A.w[3], &b = B.w[3]; hold(a, true); float worst = 0;
    for (double t0 = NowSec(), t; (t = NowSec() - t0) < 1.2;) { A.hand = {7 + 2 * (float)t, 1.4f, 2}; a.go->pos = {A.hand.x, A.hand.y, A.hand.z + 0.1f}; frame(); if (t > 0.5) worst = fmaxf(worst, sqrtf(Dist2(b.go->pos, {A.hand.x + 0.05f, A.hand.y, A.hand.z + 0.1f}))); }
    printf("  (carried: at most %.3f m off their hand as it's drawn)\n", worst);
    check(worst < 0.04f && b.rb->kin, "you carry one off: it's in your hand in your friend's game, not behind it (48)"); check(!FLD(b.in, O_IN_GRAB, bool), "...and can't be taken out of it (48)");
    hold(a, false); A.hand = {50, 0, 0}; for (int i = 0; i < 30; i++) { a.go->pos.y = fmaxf(0.2f, a.go->pos.y - 0.05f); frame(); } run(1.2);
    check(near(a, b, 0.02f) && !b.rb->kin && FLD(b.in, O_IN_GRAB, bool), "...you drop it: it lies in the same place in both, and either can take it (48)");
    // the friend takes it now; both at once
    hold(b, true); B.hand = {b.go->pos.x, 1, 3}; b.go->pos = B.hand; run(0.4); check(near(a, b, 0.1f), "...your friend takes it: it goes with them in yours (48)");
    hold(b, false); B.hand = {50, 0, 0}; run(1.2); hold(a, true); hold(b, true); A.hand = {9, 1, 5}; B.hand = {9, 1, 6}; a.go->pos = A.hand; b.go->pos = B.hand; run(0.8);
    check(B.drops >= 1 && !A.drops && near(a, b, 0.1f), "both take it in the same moment: the host keeps it, it's in one place (48)"); hold(a, false); hold(b, false); A.hand = B.hand = {50, 0, 0}; run(1.2);
    // pushed in one game only; one that rolls back
    auto tries = [&]() { for (auto& p : B.known) if (p.home.x == 7) return (int)p.tries; return -1; }; printf("  (put right %d times so far)\n", tries());
    b.go->pos = {b.go->pos.x + 1, b.go->pos.y, b.go->pos.z}; run(3.6); b.go->pos.x += 1; for (double t0 = NowSec(); NowSec() - t0 < 16 && !near(a, b, 0.05f);) frame();  // just let go: it counts as still falling, so only the other game's word every 3 s puts it right, and some are lost
    run(0.3); printf("  (%.3f apart, put right %d times)\n", sqrtf(Dist2(a.go->pos, b.go->pos)), tries()); check(near(a, b, 0.05f), "something pushed it in one game only: it lies in the same place in both (48)");
    run(4.2); a.go->pos.x += 1; int hops = 0; const float back = b.go->pos.x; bool was = false;
    for (double t0 = NowSec(); NowSec() - t0 < 9;) { frame(); const bool on = b.rb->kin; if (was && !on) hops++, b.go->pos.x = back; was = on; }
    printf("  (put back %d times)\n", hops); check(hops >= 1 && hops <= 3 && !a.rb->kin, "one that won't stay where it lies in your friend's game is left alone after that (48)");
    // ...but once it has stayed for a while, it's put right again the next time (PROPAGAIN_OFF)
    { const int was = lose; lose = 0; b.go->pos = a.go->pos; for (auto& p : B.known) p.ended = NowSec(); run(0.3); for (auto& p : B.known) p.ended -= 11; run(3.5); for (auto& p : B.known) p.ended = NowSec(); b.go->pos.x += 1; run(4.2); check(near(a, b, 0.05f) && !b.rb->kin, "...it stayed where it was put for ten seconds: the next time it's put right again (48)"); lose = was; }
    // somebody comes later
    PropShot(a, 7); cut = true; run(0.3); fresh(B); evs[0].clear(), evs[1].clear(); cut = false; const int lost = lose; lose = 0; run(2.5); const double t1 = NowSec(); double took = 0; while (NowSec() - t1 < 24 && !near(a, B.w[3], 0.05f)) frame(); printf("  (as it is by then after %.1f s; epochs %d and %d, theirs %d, tries %d)\n", NowSec() - t1 + 2.5, A.known.empty() ? -1 : A.known.back().epoch, B.known.empty() ? -1 : B.known.back().epoch, A.known.empty() ? 0 : A.known.back().mine, tries()); took = NowSec() - t1; lose = lost; run(1); int left = 0; for (auto& p : B.w) left += Live(p.go); printf("  (later: %d left, %d and %d blasts, %.3f m apart, health %.2f)\n", left, B.real, B.harmless, sqrtf(Dist2(a.go->pos, B.w[3].go->pos)), FLD(B.w[3].s, PC_HP, float));
    check(left == 1 && B.real + B.harmless == 0 && near(a, B.w[3], 0.05f) && fabsf(FLD(B.w[3].s, PC_HP, float) - 23) < 0.1f, "somebody comes later: what's broken is gone, without a bang, the rest is as it is by then (48)");
    check(took < 0.3, "...and the rest is right as soon as they have looked for it (PROPLATER_OFF) (48)");
    hold(a, true); A.hand = {12, 1, 2}; a.go->pos = A.hand; run(0.4); cut = true; run(0.3); check(!B.w[3].rb->kin && FLD(B.w[3].in, O_IN_GRAB, bool), "your friend is gone in the middle of it: yours to use (48)"); hold(a, false);
    }
    {   char junk[300]; int bad = 0; enter(B); for (int i = 0; i < 3000; i++) { for (char& c : junk) c = (char)rand(); memcpy(junk, "H3Z1", 4); uint32_t s = 5, l = 77; memcpy(junk + 4, &s, 4); memcpy(junk + 8, &l, 4); if (i % 2 && !g_props.empty()) { memcpy(junk + 16, &g_props[0].kind, 4); memcpy(junk + 20, &g_props[0].home, 12); } OnPropPacket(junk, rand() % 300); for (auto& p : g_props) bad += !SaneF(p.want.px) || p.hand > 2; } enter(B);
        check(!bad, "garbage in the place of such a packet does no harm (48)"); }
    for (auto& g : g_propG) { g_propNow = &g; enter(g); ForgetProps(); enter(g); bool h = g.host; g = PropGame(); g.host = h; }
    PR = prWas; PR.tried = true; NG = ngWas; H.mFindByType = findWas; il2cpp_runtime_invoke = invWas; g_cfg.mode = cfgWas; g_netPlayer = playerWas; g_smooth[2] = smoothWas; E.outbox = outWas; E.peerSession = peerWas; g_mySession = meWas; g_propOut = NetSend; g_handT[1]->pos = {0, 0, 0};
    g_track = trackWas; g_time.frames = framesWas; g_trackBase = baseWas, g_trackWas = wasWas; U.colliderType = colWas; g_held[1] = heldWas;
}
// ==== 20: your own death (burst.inc; DEATHTELL_OFF, RESPAWNLOOK_OFF) ====
static int g_pressed48 = 0, g_cried48 = 0; static decltype(il2cpp_runtime_invoke) g_deathWas = nullptr;
static void Death48(const std::function<void(bool, const char*)>& check) {
    auto rWas = R; auto tbWas = TB; auto dwWas = DW; auto invWas = il2cpp_runtime_invoke; auto headWas = U.mPlayerHead; auto playerWas = g_netPlayer; auto dispWas = g_dispensers; auto hereWas = g_here.fac; auto outWas = E.outbox; uint32_t peerWas = E.peerSession;
    static FObj *me = New(&kObj), *mouth = New(&kObj), *far = New(&kObj); mouth->pos = {400, 2, 0}; far->pos = {410, 2, 0}; static FObj* head = New(&kObj); head->pos = {420, 1.6f, 3};
    g_deathWas = invWas; il2cpp_runtime_invoke = [](const MethodInfo* m, void* s, void** a, Il2CppObject** exc) -> Il2CppObject* { *exc = nullptr; if (m == TB.mExtrude) { g_pressed48 += s == mouth ? 1 : 100; return nullptr; } if (m == DW.mSound) { g_cried48++; return nullptr; } return g_deathWas(m, s, a, exc); };
    U.mPlayerHead = MI(+[](Il2CppObject*, const MethodInfo*) { return (Il2CppObject*)head; });
    R.offDead = 0x40; DW.tried = true; DW.offReset = 0x41; DW.mSound = MI(2411); TB.mExtrude = MI(2412); g_netPlayer = (Il2CppObject*)me; E.peerSession = 5; E.outbox.clear(); g_here.fac = nullptr; g_localPressed = false;
    g_dispensers = {il2cpp_gchandle_new((Il2CppObject*)far, false), il2cpp_gchandle_new((Il2CppObject*)mouth, false)}; g_myDeath = DeathWatch(); double t = 1000;
    auto frames = [&](int n) { for (int i = 0; i < n; i++) DeathWatchFrame(t += 0.011); };
    auto told = [&](int kind) { int n = 0; for (auto& e : E.outbox) n += e.type == EV_BURST && e.b == g_netLevel && e.f[0] == 420 && (int)e.f[3] == kind; return n; };
    frames(3); FLD(me, 0x40, bool) = true; frames(60); check(told(1) == 1, "you die in a sandbox: your friend is told where, once (20)");
    FLD(me, 0x41, bool) = true; frames(5); FLD(me, 0x40, bool) = false; head->pos = {400.5f, 1.6f, 0}; frames(2); check(g_pressed48 == 0, "...the game is still putting you back"); FLD(me, 0x41, bool) = false; frames(30);
    check(g_pressed48 == 1, "...you're back: the dispenser you stand under presses you out, once (20)");
    head->pos = {420, 1.6f, 3}; E.outbox.clear(); FLD(me, 0x41, bool) = true; frames(3); FLD(me, 0x41, bool) = false; frames(5); check(told(1) + told(2) == 0 && g_pressed48 == 1, "put back without dying (the menu): nothing of it (20)");
    g_here.fac = (decltype(g_here.fac))me; FLD(me, 0x41, bool) = true; frames(20); head->pos = {400, 1.6f, 0}; g_localPressed = true; frames(3); check(told(2) == 1 && g_cried48 == 1 && g_pressed48 == 1, "you fall out of a level: told with where that was, it sounds like dying, and the game's own dispenser does the rest (20)");
    FLD(me, 0x41, bool) = false; g_localPressed = false; frames(3); E.outbox.clear(); FLD(me, 0x40, bool) = true; frames(3); FLD(me, 0x40, bool) = false; frames(3); head->pos = {420, 1.6f, 3}; check(g_pressed48 == 1, "...a death that ends a level is the game's own (20)");
    static FObj* next = New(&kObj); E.outbox.clear(); g_here.fac = nullptr; FLD(me, 0x40, bool) = true; frames(2); g_netPlayer = (Il2CppObject*)next; frames(30); check(g_pressed48 == 1, "...and in the Hub, which is loaded anew, too (20)");
    for (GcHandle h : g_dispensers) il2cpp_gchandle_free(h);
    R = rWas; TB = tbWas; DW = dwWas; il2cpp_runtime_invoke = invWas; U.mPlayerHead = headWas; g_netPlayer = playerWas; g_dispensers = dispWas; g_here.fac = hereWas; E.outbox = outWas; E.peerSession = peerWas; g_myDeath = DeathWatch(); g_localPressed = false;
}
// New things in a level are noticed by the game's own list, so the scene is searched only for news (NewsFrame, world.inc)
static char* g_newsList = nullptr;
static void News51(const std::function<void(bool, const char*)>& check) {
    static FClass kLever{"InteractionAphysical"}, kOther{"SomethingElse"}; auto was = g_news; auto getWas = il2cpp_field_static_get_value;
    g_news = {}; g_news.list = (FieldInfo*)8; g_news.kind[0] = (Il2CppClass*)&kLever; g_news.mOn = MI(+[](FObj* o, const MethodInfo*) -> bool { return FLD(o, 0x40, bool); });
    il2cpp_field_static_get_value = [](FieldInfo*, void* out) { *(char**)out = g_newsList; };
    auto thing = [](FClass& k) { FObj* o = New(&k); FLD(o, 0x40, bool) = true; return o; }; FObj *a = thing(kLever), *b = thing(kOther), *c = thing(kLever);
    double t = NowSec(); uint32_t seen = 0; auto look = [&]() { t += 1.1; NewsFrame(t); const bool due = SearchDue(t, t - 1, 5, 2, seen, NEW_LEVERS); seen = NewsOf(NEW_LEVERS); return due; };
    g_newsList = MkList({a, b}); look(); check(!look() && !look(), "2551: nothing new in the level: it isn't searched again");
    g_newsList = MkList({a, b, nullptr, thing(kOther)}); check(!look(), "2552: ...something that's no lever: neither"); g_newsList = MkList({a, b, c}); check(look() && !look(), "2553: a lever turns up: searched for, once");
    FLD(c, 0x40, bool) = false; look(); FLD(c, 0x40, bool) = true; check(look(), "2554: one that was switched off is on: searched for");
    check(!SearchDue(t, t + 5, 0, 2, 0, NEW_LEVERS) && SearchDue(t, t - 1, 1, 2, seen, NEW_LEVERS) && SearchDue(t, t - 100, 9, 2, seen, NEW_ANY & ~NEW_ANY, 90.0), "2555: not before its time; the first looks in any case; now and then if asked for");
    g_newsList = MkList({}); look(); check(look(), "2556: the list can't be read: by the clock, as before"); g_news = was; il2cpp_field_static_get_value = getWas;
}
static void World48Test(const std::function<void(bool, const char*)>& check) {
    auto liWas = LI; auto cfgWas = g_cfg.mode; auto lidsWas = g_lids; auto seedWas = g_levelSeedNow; auto sceneWas = g_remote.sceneHash; uint32_t peerWas = E.peerSession;
    const size_t storWas = NA.offInStorage; NA.offInStorage = 0x70;
    g_lids.clear(); g_net.clear(); g_lootHeard.clear(); M.out.clear(); LooseForget(); ForgetBoxed();
    g_netLevel = 7; g_looseLevel = 7; g_levelSeedNow = 99; g_levelSince = NowSec() - 100;
    for (GcHandle h : g_dynamic) il2cpp_gchandle_free(h);
    g_dynamic.clear();
    // ==== 19: a container (two places for things in it), its lid just opened ====
    LI.lootSize = 0x34; LI.lootMade = 0x68; LI.lootType = (Il2CppObject*)&kLootPt;
    FObj* pt = New(&kLootPt); pt->go = New(&kGO); pt->go->pos = {300, 1, 0}; FLD(pt, 0x34, float) = 0.8f; FLD(pt, 0x38, float) = 0.4f;
    SyncLid l; l.at = {300, 1.2f, 0.3f}; l.loot.push_back(il2cpp_gchandle_new((Il2CppObject*)pt, false)); g_lids.push_back(l);
    auto start = [&](const char* def, Vec3 p) { FObj* st = MakeItem(def, p, 0); NetNoteStorableStart((Il2CppObject*)st); return st; };
    FObj* early = start("Item_Knife", {300.1f, 1.05f, 0});
    check(NetIsDynamic((Il2CppObject*)early), "a thing made at a container still shut isn't its loot (19)");
    Kill(early->go);
    LooseLootFrame(7, NowSec());  // the level's list is made
    FLD(pt, 0x68, bool) = true;  // LootPoint.SpawnLoot
    FObj *in1 = start("Item_Knife", {299.8f, 1.05f, 0}), *in2 = start("Item_Knife", {300.3f, 1.05f, 0}), *out = start("Item_Knife", {302, 1.05f, 0});
    check(!NetIsDynamic((Il2CppObject*)in1) && !NetIsDynamic((Il2CppObject*)in2), "what a container just opened lets out is the level's loot, however late (19)");
    check(NetIsDynamic((Il2CppObject*)out), "...what's made elsewhere in the same moment isn't (19)");
    const uint32_t kd = DefHashOfKey((Il2CppObject*)VrbOf(in1), nullptr, 0);
    check(LooseByHome(kd, {299.8f, 1.05f, 0}) && LooseByHome(kd, {300.3f, 1.05f, 0}), "...and where it's pushed to is told from then on (19)");
    uint32_t id = NetRegister((Il2CppObject*)VrbOf(in1), nullptr, "test") ? g_net.back().id : 0;
    Pose from = GoPose(in1->go); g_net.clear(); id = AddNet((Il2CppObject*)VrbOf(in1), &from, "picked up");
    check(NetById(id)->was.loot && NetById(id)->was.homed, "you take one: it's told as the level's (19)");
    Taken w = NetById(id)->was; g_net.clear(); w.home.x += 0.02f; w.at = w.home;  // in the friend's game
    float d = 0; Pose f = {w.at.x, w.at.y, w.at.z, 0, 0, 0, 1};
    check(FindTwin(kd, w, f, &d) == (Il2CppObject*)VrbOf(in1), "...your friend's own one of it goes, not the one beside it (19)");
    // the friend was quicker than our container
    g_lids[0].madeAt = NowSec(); w.at = w.home = {299.9f, 1.05f, 0.1f}; Taken w2 = w; w2.def = DefHashOfKey((Il2CppObject*)VrbOf(MakeItem("Item_Pan", {290, 0, 0}, 0)), nullptr, 0); w2.home.x = 300.2f;
    g_lootHeard.push_back({M.inSession, 0x80000901u, w2, NowSec()});
    FObj *late = start("Item_Pan", {300.21f, 1.05f, 0.1f}), *late2 = start("Item_Pan", {300.0f, 1.05f, 0.1f});
    BoxLateFrame();
    check(!Live(late) && Live(late2), "your friend had taken it before it was made here: yours goes as it appears, once, the next one stays (19)");
    g_lids[0].madeAt = NowSec() - 60; FObj* round = start("Item_Round", {300, 1.05f, 0});
    check(NetIsDynamic((Il2CppObject*)round), "a minute later: what falls into the open container isn't its loot (19)");
    for (auto& k : g_lids) FreeLid(k);
    g_lids.clear(); g_lootHeard.clear();
    // ==== 19: the starting kit ====
    LooseForget(); g_kitAt.clear(); g_levelSince = NowSec() - 7;
    FObj *k1 = start("Item_Round", {310, 1.2f, 0.1f}), *loot = start("Item_Can", {311.5f, 0.1f, 0}), *asleep = MakeItem("Item_Round", {310.1f, 1.3f, 0}, 0);
    NoteKit({310, 0, 0}); NoteKit({310, 0, 0.1f});
    FObj* k2 = start("Item_Round", {310, 1.2f, 0});
    check(NetIsDynamic((Il2CppObject*)k1) && NetIsDynamic((Il2CppObject*)k2) && g_kitAt.size() == 1, "your starting kit is yours: nobody's taking of theirs takes it from you (19)");
    check(!NetIsDynamic((Il2CppObject*)loot), "...the level's loot beside the tube is still the level's (19)");
    LooseLootFrame(7, NowSec()); bool boxed = false;
    for (auto& b : g_boxed) boxed |= il2cpp_gchandle_get_target(b.h) == (Il2CppObject*)asleep;
    check(!boxed, "...what lies in it switched off isn't taken for a closed container's (19)");
    g_levelSince = NowSec() - 100; NetNoteStorableStart((Il2CppObject*)asleep);
    check(NetIsDynamic((Il2CppObject*)asleep), "...and stays yours when you take it out (19)");
    // ==== 106: a can that rolls back each time it's put where the friend's lies ====
    for (GcHandle h : g_dynamic) il2cpp_gchandle_free(h);
    g_dynamic.clear(); ForgetBoxed(); LooseForget(); g_kitAt.clear();
    FObj *roll = start("Item_Can", {320, 0, 0}), *stays = start("Item_Can", {325, 0, 0}); for (GcHandle h : g_dynamic) il2cpp_gchandle_free(h);
    g_dynamic.clear(); E.peerSession = 5; g_remote.sceneHash = 7; g_haveRemote = true;
    const uint32_t cd = DefHashOfKey((Il2CppObject*)VrbOf(roll), nullptr, 0);
    for (Config::Mode mode : {Config::JOIN, Config::HOST}) {
        g_cfg.mode = mode; const double t0 = NowSec(); int told = 0, jumps = 0; roll->go->pos = {320, 0, 0}; LooseForget(); g_looseTold = 5; g_boxedTold = true;
        auto frame = [&](double at) { g_lastRecv = NowSec(); M.out.clear(); LooseLootFrame(7, t0 + at); for (auto& m : M.out) { Rd r(m.data); if (r.u8() == NM_LOOSE && (r.u32(), r.u32() == 0)) told++; } };
        frame(0); for (double at = 0.05; at < 1; at += 0.05) frame(at);
        for (double at = 1; at < 12; at += 0.05) {  // the friend's game says each second where theirs lies, as long as we answer (as the log had it)
            if (at < 1.01 || told > jumps) { LooseWord q = {}; q.def = cd; q.home = {320, 0, 0}; q.at = {320.78f, 0, 0, 0, 0, 0, 1}; q.since = t0 + at; g_looseWords.push_back(q); jumps = told; }
            frame(at); if (roll->go->pos.x > 320.1f) roll->go->pos.x = fmaxf(320, roll->go->pos.x - 0.08f);
        }
        check(told == 0 && roll->go->pos.x < 320.1f, mode == Config::HOST ? "...the host's neither (106)" : "a piece that rolls back from where the friend's lies is left there: no jumping to and fro (106)");
        stays->go->pos = {325, 0, 0}; LooseWord q = {}; q.def = cd; q.home = {325, 0, 0}; q.at = {326, 0, 0, 0, 0, 0, 1}; q.since = t0 + 12; g_looseWords.push_back(q);
        for (double at = 12; at < 16; at += 0.05) frame(at); bool put = stays->go->pos.x == 326 && !told;
        stays->go->pos = {327, 0, 0}; for (double at = 16; at < 18; at += 0.05) frame(at);
        check(put && told == 1, "...one that stays there stays, and when it's pushed later that's told (106)");
    }
    for (GcHandle h : g_dynamic) il2cpp_gchandle_free(h);
    g_dynamic.clear(); ForgetBoxed(); LooseForget(); g_net.clear(); M.out.clear(); LI = liWas; g_lids = lidsWas; g_cfg.mode = cfgWas; g_levelSeedNow = seedWas; g_remote.sceneHash = sceneWas; E.peerSession = peerWas; NA.offInStorage = storWas;
    Props48(check); Death48(check); News51(check);
}
