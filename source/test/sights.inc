// Checks 3060 to 3075
static FClass kSiDot{"ReflexSight"}, kSiScope{"Scope"}, kSiPump{"SPASPumpHandle"}, kSiStock{"ARStockFrictionLock"}, kSiProp{"PhysicsLockableProp"}, kSiToggle{"Toggle"};
enum { SI_RET = 2601, SI_COL, SI_BRI, SI_SHOW, SI_ISON };
static decltype(il2cpp_runtime_invoke) g_siWas = nullptr;
static int g_siCalls = 0;
static Il2CppObject* SiInvoke(const MethodInfo* m, void* self, void** a, Il2CppObject** exc) {
    FObj* o = (FObj*)self;
    for (int i = 0; i < NA.swCount; i++) {
        if (m != NA.sw[i].apply) continue;
        g_siCalls++, *exc = nullptr;
        if (NA.sw[i].what == SW_INT) FLD(o, NA.sw[i].off, int) = *(int*)a[0];
        if (NA.sw[i].what == SW_TOGGLE) { FLD(o, 0x40, bool) = *(bool*)a[0]; if (FObj* v = FLD(o, 0x48, FObj*)) v->kin = *(bool*)a[0]; }  // its script: the body is held while it's locked, let go when it isn't
        return nullptr;
    }
    return g_siWas(m, self, a, exc);
}
static void SightsTest(const std::function<void(bool, const char*)>& check) {
    auto naWas = NA; auto itWas = IT; auto pstWas = PST; auto trackWas = g_track; auto timeWas = g_time; auto headWas = g_myHeadPos; auto levelWas = g_netLevel; auto peerWas = E.peerSession; auto mineWas = g_mySession; auto baseWas = g_trackBase; auto tWas = g_trackWas;
    const bool sights = !getenv("SIGHTSET_OFF"), locks = !getenv("PROPLOCK_OFF"), parts = !getenv("NEWPARTS_OFF");
    IT.mIsChildOf = MI(+[](Il2CppObject* t, Il2CppObject* root, const MethodInfo*) { return t == root; });  // every part is on the item itself here
    NA.swCount = 0; NA.swLocks = locks; NA.offIsOn = 0x40; NA.ok = NA.tried = true;
    auto add = [](FClass* k, size_t off, uint8_t what, int m, const char* name) { NA.sw[NA.swCount++] = {(Il2CppObject*)k, off, what, MI(m), name}; };
    if (sights) for (FClass* k : {&kSiDot, &kSiScope}) { add(k, 0x40, SW_INT, SI_RET, "reticle"); add(k, 0x44, SW_INT, SI_COL, "colour"); add(k, 0x48, SW_INT, SI_BRI, "brightness"); add(k, 0x50, SW_ANGLE, SI_SHOW, "sideways"); add(k, 0x54, SW_ANGLE, SI_SHOW, "up"); }
    if (locks) add(&kSiProp, 0x20, SW_TOGGLE, SI_ISON, "lock");
    g_siWas = il2cpp_runtime_invoke; il2cpp_runtime_invoke = SiInvoke; StateForget(); g_net.clear(); g_net.reserve(16); M.out.clear(); E.outbox.clear();
    g_havePeer = g_haveRemote = true; g_mySession = 6; E.peerSession = 5; g_netLevel = g_stateLevel = 7; g_lastRecv = NowSec(); g_netFrameNo = 0; g_myHeadPos = {0, 1, 0};
    PST = {}; PST.tried = PST.ok = true;
    if (parts) { StateKind& p = PST.k[SK_PUMP]; p.name = "pump switch"; p.type = (Il2CppObject*)&kSiPump; p.off[0] = 0x40; p.off[1] = 0x44; p.most = 1; p.ok = true; StateKind& l = PST.k[SK_STOCKLOCK]; l.name = "stock's lock"; l.type = (Il2CppObject*)&kSiStock; l.off[0] = 0x40; l.off[1] = 0x44; l.ok = true; }
    FObj *dot[2], *scope[2], *pump[2], *stock[2], *prop[2], *tog[2], *stand[2];
    auto give = [&](FObj* st, FClass* k) { FObj* c = New(k); c->go = st->go; st->go->comps.push_back(c); return c; };
    for (int i = 0; i < 2; i++) {  // 0: the friend's copy, 1: yours
        FObj *a = MakeItem("Item_Sighted", {0, 1, 0.5f}, 0), *g = MakeItem("Item_Spas", {1, 1, 0}, 0), *s = stand[i] = MakeItem("Item_Stand", {0, 0, 1}, 0);
        dot[i] = give(a, &kSiDot), scope[i] = give(a, &kSiScope), pump[i] = give(g, &kSiPump), stock[i] = give(g, &kSiStock), prop[i] = give(s, &kSiProp);
        tog[i] = New(&kSiToggle); tog[i]->go = s->go; FLD(tog[i], 0x48, FObj*) = VrbOf(s); FLD(prop[i], 0x20, FObj*) = tog[i];
        int id = 5301; for (FObj* st : {a, g, s}) { g_net.emplace_back(); NetItem& n = g_net.back(); n.id = (uint32_t)(id + i); n.epoch = 3; n.mine = i; n.heldLocal = i && st != s; n.kind = st == s ? NK_WORLD : NK_RIGHT; n.key = (Il2CppObject*)VrbOf(st); VrbOf(st)->kin = !i; id += 2; }
    }
    g_psOut.clear(); g_stateTap = [](const char* b, size_t n) { g_psOut.emplace_back(b, n); };
    g_time.frames = NowSec(); g_trackBase = g_time.frames; g_trackWas = StateClock(); g_track = FriendTrack();
    int sent = 0;
    auto other = [](std::string& m, size_t at) { uint32_t id; memcpy(&id, &m[at], 4); id = id & 1 ? id + 1 : id - 1; memcpy(&m[at], &id, 4); };
    auto frame = [&] {
        const double now = NowSec(); g_lastRecv = now; g_time.frames = now; g_track.play = now - 0.06; g_track.pace = now; g_netFrameNo++;
        for (auto& n : g_net) if (n.mine) SendSwitches(n); else ApplySwitches(n);
        StateFrame(now);
        std::vector<std::string> l; for (auto& f : M.out) l.push_back(f.data); M.out.clear();
        for (auto& m : l) if (m[0] == NM_SWITCH) { sent++; other(m, 1); ReadMessage(m); }
        std::vector<std::string> s; s.swap(g_psOut); for (auto& m : s) { const uint32_t from = 5; other(m, 13); memcpy(&m[4], &from, 4); OnStatePacket(m.data(), m.size()); }
        usleep(4000); };
    auto run = [&](int frames) { while (frames--) frame(); };
    run(40); check(!sent && !g_siCalls, "nothing changed: nothing is said, and nothing set (3060)");
    // ==== 150: the sights ====
    FLD(dot[1], 0x40, int) = 2; FLD(dot[1], 0x44, int) = 1; FLD(scope[1], 0x48, int) = 7; run(3);
    check(FLD(dot[0], 0x40, int) == 2 && FLD(dot[0], 0x44, int) == 1 && FLD(scope[0], 0x48, int) == 7 && !FLD(scope[0], 0x40, int), "another reticle, colour and brightness on the sight in your hand: your friend's copy has them at once (150, 3061)");
    const int calls = g_siCalls; run(10); check(sights && g_siCalls == calls && calls == 3, "...each set once (150, 3062)");
    FLD(dot[1], 0x54, float) = -0.0417f; FLD(scope[1], 0x50, float) = 1.25f; run(3);
    check(fabsf(FLD(dot[0], 0x54, float) + 0.0417f) < 0.0003f && fabsf(FLD(scope[0], 0x50, float) - 1.25f) < 0.0003f && FLD(scope[0], 0x54, float) == 0, "you zero it: theirs is zeroed the same, to a third of a thousandth of a degree (150, 3063)");
    FLD(scope[1], 0x50, float) = 80; run(3); check(sights && fabsf(FLD(scope[0], 0x50, float) - 1.25f) < 0.0003f, "...a number no scope can have isn't taken over (150, 3064)"); FLD(scope[1], 0x50, float) = 1.25f; run(2);
    // ==== 147: the new gun parts ====
    FLD(pump[1], 0x40, float) = 1.6f; FLD(pump[1], 0x44, float) = 1; FLD(stock[1], 0x40, float) = FLD(stock[1], 0x44, float) = 1; run(170);
    check(FLD(pump[0], 0x40, float) == 1 && FLD(pump[0], 0x44, float) == 1, "your SPAS is switched to pumping and pumped: your friend's copy is switched too (147, 3065)");
    check(FLD(stock[0], 0x40, float) == 1 && FLD(stock[0], 0x44, float) == 1, "the lock of your AR's stock is open: theirs too (147, 3066)");
    FLD(stock[1], 0x40, float) = FLD(stock[1], 0x44, float) = 0; run(5); g_net[1].mine = true; g_net[4].mine = g_net[4].heldLocal = false; frame();
    check(parts && FLD(stock[0], 0x40, float) == 0 && FLD(pump[0], 0x40, float) == 1, "...taken out of your hand a moment after you shut it: as it stood (147, 3067)"); g_net[1].mine = false; g_net[4].mine = true;
    // ==== 151: the lock on a stand ====
    auto on = [&](int i) { return FLD(tog[i], 0x40, bool); };
    auto press = [&](int i) { FLD(tog[i], 0x40, bool) ^= 1; VrbOf(stand[i])->kin = on(i); };
    g_myHeadPos = {40, 1, 0}; run(20); press(0); run(40); check(!on(1), "far away nothing is looked at (151, 3068)"); press(0); g_myHeadPos = {0, 1, 0}; run(20);
    press(1); run(24); check(on(0) && VrbOf(stand[0])->kin, "you lock a target stand: it's locked for your friend (151, 3069)");
    press(1); run(24); check(locks && !on(0) && VrbOf(stand[0])->kin, "...unlocked again: there too, and the copy is still held still (151, 3070)");
    press(0); run(24); check(on(0) && on(1) && VrbOf(stand[1])->kin, "your friend locks it on their copy: yours is locked (151, 3071)");
    press(0); run(24); check(locks && !on(0) && !on(1) && VrbOf(stand[0])->kin && !VrbOf(stand[1])->kin, "...and unlocks it: yours can move again, theirs is still held still (151, 3072)");
    const int before = sent; run(60); check(locks && sent == before, "...and neither says it again and again (151, 3073)");
    NetItem &mine = g_net[5], &copy = g_net[2]; copy.mine = true; mine.mine = false; run(20); press(0); run(24); copy.mine = false; mine.mine = true; const bool was = on(1); const int then = sent; run(40);
    check(locks && was == on(0) && on(1) == was && sent == then, "it changed hands and back: no press is made up from what it was long ago (151, 3074)");
    { Wr w; w.u8(NM_SWITCH), w.u32(5302), w.u32(3), w.u32(7), w.u8(200); ReadMessage(w.s); Wr x; x.u8(NM_SWITCH), x.u32(5306), x.u32(3), x.u32(7), x.u8(1), x.u16(900); const bool is = on(1); ReadMessage(x.s);
      check(on(1) == is && FLD(dot[1], 0x40, int) == 2, "a cut-off message or a senseless number: nothing happens (3075)"); }
    il2cpp_runtime_invoke = g_siWas; g_stateTap = nullptr; g_psOut.clear(); StateForget(); g_net.clear(); M.out.clear(); NA = naWas; IT = itWas; PST = pstWas; g_track = trackWas; g_time = timeWas; g_myHeadPos = headWas; g_netLevel = levelWas; E.peerSession = peerWas; g_mySession = mineWas; g_trackBase = baseWas; g_trackWas = tWas;
}
