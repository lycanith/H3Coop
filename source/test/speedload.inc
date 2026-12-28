// Part of "units": a speedloader into the revolver the friend holds (120, src/speedload.inc)
static FClass kSpRev{"Revolver"}, kSpLoader{"RevolverSpeedloader"}, kSpSlot{"RoundSlot"};
static void SpeedloadTest(const std::function<void(bool, const char*)>& check) {
    auto cyWas = CY; auto splWas = SPL; auto hlWas = HL; auto mWas = M; auto inWas = g_spdIn; const bool chWas = NA.chambersOk; const uint32_t levelWas = g_netLevel; auto ldWas = LD; auto wasInvoke = il2cpp_runtime_invoke; auto childWas = IT.mIsChildOf;
    static decltype(il2cpp_runtime_invoke) was; was = wasInvoke; static int reset; reset = -1; const MethodInfo* visWas = NA.mChamberVisuals; NA.mChamberVisuals = nullptr;
    CY.tried = CY.ok = true; CY.gunType = (Il2CppObject*)&kSpRev; CY.gCyl = 0x20; CY.type = 0x18; CY.tr = 0x20; CY.crane = 0x28; CY.rot = 0x3c; CY.open = 0x40; CY.pos = 0x50; CY.unlocked = 0x60; CY.start = 0x70;
    HL.tried = HL.loaderOk = true; HL.clipOk = false; HL.loaderType = (Il2CppObject*)&kSpLoader; HL.offSlots = 0x20; HL.offLoaderVrb = 0x28; HL.offLock = 0x30; HL.offLockTo = 0x34; HL.offSlotHolder = 0x20;
    SPL = {}; SPL.ok = true; SPL.gun = 0x20; SPL.in = 0x38; SPL.mReset = MI(3440); LD.ok = NA.chambersOk = true;
    il2cpp_runtime_invoke = [](const MethodInfo* m, void* self, void** a, Il2CppObject** exc) -> Il2CppObject* { if (m == SPL.mReset) return *exc = nullptr, reset = *(int*)a[0], nullptr; return was(m, self, a, exc); };
    IT.mIsChildOf = MI(+[](Il2CppObject* t, Il2CppObject* root, const MethodInfo*) { return t == root; });
    static FObj *loader, *cyl; static bool sawOpen;
    SPL.orig = [](Il2CppObject* s, const MethodInfo*) {  // the game's: only into an open one
        const bool open = FLD(cyl, 0x50, float) >= FLD(cyl, 0x40, float) && FLD(cyl, 0x60, bool); sawOpen |= open; FLD((FObj*)s, 0x38, FObj*) = open ? loader : nullptr; };
    g_net.clear(); g_net.reserve(16); M.out.clear(); g_spdPuts.clear(); g_spdIn = {}; g_havePeer = g_haveRemote = true; g_lastRecv = NowSec(); g_netLevel = 7; const uint32_t peerWas = E.peerSession; E.peerSession = 5;
    FObj *gun[2], *ch[2][3], *sock = New(&kObj), *crane = nullptr;
    auto holds = [](FObj* h) { return *(int*)(FLD(h, O_HOLDER_ROUNDS, char*) + 0x18); };
    auto holder = [](int n) { FObj* h = New(&kHolder); std::vector<FObj*> v; for (int i = 0; i < n; i++) v.push_back(MkRound(false)); FLD(h, O_HOLDER_ROUNDS, char*) = MkList(v); return h; };
    for (int i = 0; i < 2; i++) {
        FObj *st = MakeItem("Item_Rev", {720, 1, 40.f * i}, 0), *r = New(&kSpRev), *c = New(&kObj), *t = New(&kGO), *cr = New(&kGO); r->go = st->go; st->go->comps.push_back(r); FLD(r, 0x20, FObj*) = c;
        FLD(c, 0x20, FObj*) = t; FLD(c, 0x28, FObj*) = cr; FLD(c, 0x3c, float) = 90; FLD(c, 0x40, float) = 0.8f; FLD(c, 0x70, Quat) = LocalRot((Il2CppObject*)cr); if (!i) cyl = c, crane = cr, FLD(sock, 0x20, FObj*) = r;
        g_net.emplace_back(); NetItem& n = g_net.back(); n.id = 5101 + i; n.epoch = 3; n.kind = NK_RIGHT; n.mine = n.heldLocal = i; n.key = (Il2CppObject*)VrbOf(st); gun[i] = st;
        std::vector<FObj*> cs; for (int k = 0; k < 3; k++) { FObj* x = New(&kChamber); ch[i][k] = holder(0); FLD(x, NA.offChamberHolder, FObj*) = ch[i][k]; cs.push_back(x); }
        n.barrelsArr = il2cpp_gchandle_new((Il2CppObject*)MkArray(cs), false);
        n.chambers.assign(3, NetItem::ChamberState{0, false, false, NowSec()}); n.takes.resize(3);
    }
    FObj *ls = MakeItem("Item_Loader", {720, 1, 0.05f}, 0), *lo = New(&kSpLoader); lo->go = ls->go; ls->go->comps.push_back(lo); loader = lo; std::vector<FObj*> ss; FObj* sh[3];
    for (int k = 0; k < 3; k++) { FObj* s = New(&kSpSlot); FLD(s, 0x20, FObj*) = sh[k] = holder(1); ss.push_back(s); }
    FLD(lo, 0x20, void*) = MkArray(ss); FLD(lo, 0x28, FObj*) = VrbOf(ls); g_net.emplace_back(); { NetItem& l = g_net.back(); l.id = 5103; l.mine = l.heldLocal = true; l.kind = NK_LEFT; l.key = (Il2CppObject*)VrbOf(ls); }
    auto turn = [&](float deg) { const float a = deg * 0.0087266f; crane->rot = QMul(FLD(cyl, 0x70, Quat), {0, 0, sinf(a), cosf(a)}); };
    auto tick = [&] { if (SpeedOn()) hk_SpeedSocket((Il2CppObject*)sock, nullptr); else SPL.orig((Il2CppObject*)sock, nullptr); };
    auto over = [&](int k) { WriteHolder((Il2CppObject*)sh[k], {}); WriteHolder((Il2CppObject*)ch[0][k], {{DefHashCached((Il2CppObject*)FLD(MkRound(false), NA.offRoundDef, FObj*)), false}}); };  // the game's: a round slides over
    auto carry = [&] { std::vector<std::string> l; for (auto& f : M.out) l.push_back(f.data); M.out.clear(); int puts = 0;
        for (auto& m : l) { if (m[0] != NM_LOAD) continue; const bool put = m[13] == LOAD_PUT; puts += put; const uint32_t id = put ? 5102 : 5101; memcpy(&m[1], &id, 4); ReadMessage(m); } return puts; };
    tick(); check(!FLD(sock, 0x38, FObj*) && !sawOpen, "3440: their cylinder is shut: your speedloader doesn't go in");
    turn(90); tick(); check(FLD(sock, 0x38, FObj*) == loader && FLD(cyl, 0x50, float) == 0 && !FLD(cyl, 0x60, bool) && g_spdIn.gun == 5101, "3441: it's seen open: your speedloader goes in, and nothing else of the copy changes (120)");
    over(0); ApplyChambers(g_net[0], NowSec(), true); const bool stays = holds(ch[0][0]) == 1; const int asked = carry(); const bool there = holds(ch[1][0]) == 1; carry(); ApplyChambers(g_net[0], NowSec(), true);
    printf("  (stays %d asked %d there %d now %d loader %d reset %d)\n", stays, asked, there, holds(ch[0][0]), holds(sh[0]), reset); check(stays && asked == 1 && there && holds(ch[0][0]) == 1 && holds(sh[0]) == 0 && reset == 0, "3442: its round slides into your copy, and into the same chamber of their gun (120)");
    WriteHolder((Il2CppObject*)ch[1][1], {{DefHashCached((Il2CppObject*)FLD(MkRound(false), NA.offRoundDef, FObj*)), true}}); over(1); ApplyChambers(g_net[0], NowSec(), true); carry(); carry();
    printf("  (here %d loader %d there %d)\n", holds(ch[0][1]), holds(sh[1]), holds(ch[1][1])); check(holds(ch[0][1]) == 0 && holds(sh[0]) + holds(sh[1]) == 1 && holds(ch[1][1]) == 1, "3443: something is in that chamber already: your round goes back into the speedloader (120)");
    g_spdIn = {}; over(2); ApplyChambers(g_net[0], NowSec(), true); check(holds(ch[0][2]) == 0 && !carry(), "3444: a round in a copy that came from nowhere is taken out, as before");
    for (auto& n : g_net) FreeHandle(n.barrelsArr), FreeParts(n); g_net.clear(); g_spdPuts.clear(); Kill(gun[0]->go); Kill(gun[1]->go); Kill(ls->go);
    il2cpp_runtime_invoke = wasInvoke; IT.mIsChildOf = childWas; CY = cyWas; SPL = splWas; HL = hlWas; M = mWas; g_spdIn = inWas; NA.chambersOk = chWas; NA.mChamberVisuals = visWas; g_netLevel = levelWas; LD = ldWas; E.peerSession = peerWas;
}
