// Part of "units": L1, dying in a run: what you carry falls where you are; back in a level: your class's gear
static struct { int undone = 0, given = 0, asked = 0, seed = 0; FObj* gear = nullptr; FObj* room = nullptr; } g_fall50;
static decltype(il2cpp_runtime_invoke) g_fallWas = nullptr;
static void Fall50(const std::function<void(bool, const char*)>& check) {
    enum { SLOT_ST = 0x20, SLOT_COS = 0x28 };
    static FClass kWear{"WearableSlot"}, kSpawn{"FacilitySpawnRoom"};
    auto netWas = g_net; auto outWas = E.outbox; auto invWas = il2cpp_runtime_invoke; auto daWas = DA; auto naWas = NA; auto headWas = U.mPlayerHead; auto rWas = R; auto parentWas = il2cpp_class_get_parent; auto fieldWas = il2cpp_class_get_field_from_name; auto getWas = il2cpp_field_static_get_value;
    LocalHeld heldWas[2] = {g_held[0], g_held[1]}; auto deadWas = g_dead; const double sinceWas = g_sceneSince; auto cfgWas = g_cfg.mode; auto worldWas = g_world;
    g_net.clear(); g_net.reserve(64); g_cfg.mode = Config::HOST; g_fallWas = invWas;
    static FObj* head = New(&kObj); head->pos = {3, 1.6f, 0}; U.mPlayerHead = MI(+[](Il2CppObject*, const MethodInfo*) { return (Il2CppObject*)head; });
    // a gun in the right hand, one on the sling, a rig with a magazine in its pocket, a hat (looks only: stays on), an empty belt
    FObj *gun = MakeItem("Item_Fall_A", {3.3f, 1.2f, 0.4f}, 0), *rifle = MakeItem("Item_Fall_B", {0, -50, 0}, 0), *rig = MakeItem("Item_Fall_C", {0, -50, 0}, 0), *mag = MakeItem("Item_Fall_D", {0, -50, 0}, 0), *hat = MakeItem("Item_Fall_E", {0, -50, 0}, 0);
    auto slot = [&](FObj* st, bool cosmetic) { FObj* s = New(&kWear); FLD(s, SLOT_ST, FObj*) = st; FLD(s, SLOT_COS, bool) = cosmetic; return s; };
    auto pocket = [&](FObj* st, Vec3 at) { FObj* p = New(&kPocket); FLD(p, 0x38, FObj*) = st; FObj* pr = New(&kGO, "proxy"); pr->pos = at; FLD(p, 0x20, FObj*) = pr; FLD(p, 0x28, bool) = true; return p; };
    NA.pocketType = (Il2CppObject*)&kPocket; NA.offPocketProxy = 0x20; NA.offPocketShow = 0x28; NA.offPocketStorable = 0x38; NA.offPocketOrigin = 0; NA.mHandDrop = MI(2501);
    FObj *sling = pocket(rifle, {3.1f, 1.3f, -0.2f}), *rigPocket = pocket(mag, {2.9f, 1.1f, 0.2f}); rigPocket->go = rig->go; rig->go->comps.push_back(rigPocket);
    FObj *slots = New(&kObj), *pockets = New(&kObj), *me = New(&kObj); FLD(me, 0x40, FObj*) = slots, FLD(me, 0x48, FObj*) = pockets, FLD(pockets, 0x20, FObj*) = sling;
    FObj *chest = slot(rig, false), *hats = slot(hat, true), *belt = slot(nullptr, false); FLD(slots, 0x20, FObj*) = chest, FLD(slots, 0x28, FObj*) = hats, FLD(slots, 0x30, FObj*) = belt;
    for (FObj* o : {rifle, rig, mag, hat}) o->inStorage = true, o->go->active = false;
    DA = DeadApi(); DA.tried = DA.dropOk = DA.gearOk = true; DA.offSlots = 0x40, DA.offPockets = 0x48, DA.offSling = 0x20, DA.slots = {0x20, 0x28, 0x30};
    DA.mCosmetic = MI(2502), DA.mSlotMain = MI(2503), DA.mSlotOut = MI(2504), DA.mSlotHarness = MI(2505), DA.mPocketMain = MI(2506), DA.mPocketOut = MI(2507), DA.mPocketHarness = MI(2508), DA.mGear = MI(2509), DA.mGive = MI(2510);
    il2cpp_runtime_invoke = [](const MethodInfo* m, void* s, void** a, Il2CppObject** exc) -> Il2CppObject* {
        FObj* o = (FObj*)s; *exc = nullptr;
        if (m == NA.mHandDrop) { for (int h = 0; h < 2; h++) if (o == g_hand[h]) FLD(o, O_HOLD, FObj*) = nullptr, g_held[h] = {}; return nullptr; }
        if (m == DA.mCosmetic) { static FObj* yes = New(&kObj); FLD(yes, 0x18, bool) = true; *(bool*)((char*)yes + 0x10) = FLD(o, SLOT_COS, bool); return (Il2CppObject*)yes; }
        if (m == DA.mSlotMain) return (Il2CppObject*)FLD(o, SLOT_ST, FObj*);
        if (m == DA.mSlotHarness || m == DA.mPocketHarness) { g_fall50.undone++; return nullptr; }
        if (m == DA.mSlotOut) { FObj*& st = FLD(o, SLOT_ST, FObj*); if (st) st->inStorage = false, st->go->active = true, st->go->pos = {3, 1.2f, 0}; st = nullptr; return nullptr; }
        if (m == DA.mPocketMain) return (Il2CppObject*)FLD(o, 0x38, FObj*);
        if (m == DA.mPocketOut) { if ((FObj*)a[0] == FLD(o, 0x38, FObj*)) FLD(o, 0x38, FObj*)->inStorage = false, FLD(o, 0x38, FObj*) = nullptr; return nullptr; }
        if (m == DA.mGear) { g_fall50.asked++, g_fall50.seed = *(int32_t*)a[1]; return (Il2CppObject*)g_fall50.gear; }
        if (m == DA.mGive) { g_fall50.given += o == g_fall50.room && FLD(o, 0x70, FObj*) == g_fall50.gear; return nullptr; }
        return g_fallWas(m, s, a, exc); };
    g_held[0] = {}; g_held[1] = {}; g_held[1].vrb = (Il2CppObject*)VrbOf(gun); g_held[1].interactable = (Il2CppObject*)InterOf(gun);
    static std::map<Il2CppObject*, float> soft; static std::map<Il2CppObject*, int> stopped; auto hbWas = HB; auto hWas = H; soft.clear(), stopped.clear(), g_settling.clear();
    HB.mSoft = MI(+[](Il2CppObject* o, float v, const MethodInfo*) { soft[o] = v; }); H.mRbLinVel = MI(+[](Il2CppObject* o, Vec3 v, const MethodInfo*) { stopped[o] += VLen(v) == 0; }); H.mRbAngVel = MI(+[](Il2CppObject*, Vec3, const MethodInfo*) {});
    DropAllYouCarry((Il2CppObject*)me);
    {   // 33: dropped one inside the other: eased apart
        auto rb = [](FObj* st) { return VrbBody(KeyVrb((Il2CppObject*)VrbOf(st))); }; bool all = true, back = true;
        for (FObj* st : {gun, rifle, rig, mag}) all &= rb(st) && soft.count(rb(st)) && soft[rb(st)] < 1 && stopped[rb(st)] == (st == gun ? 0 : 1);
        SettleFrame(NowSec()); const bool again = stopped[rb(mag)] == 2 && soft[rb(mag)] < 1; SettleFrame(NowSec() + 4); for (auto& s : soft) back &= s.second == 10.f;
        check(all && again && back && g_settling.empty(), "3325: what falls off you starts still and is eased apart, not thrown; after 3 s it's as ever (L1)");
        HB = hbWas, H = hWas;
    }
    auto shared = [](FObj* st) { NetItem* n = NetByKey(KeyVrb((Il2CppObject*)VrbOf(st))); return n && n->mine && n->dirty; };
    auto by = [](FObj* st, Vec3 p) { return st->go->active && Dist2(st->go->pos, p) < 0.0001f; };
    check(!g_held[1].vrb && !FLD(sling, 0x38, FObj*) && !FLD(rigPocket, 0x38, FObj*) && !FLD(chest, SLOT_ST, FObj*), "2430: you die: hands, sling, the rig and its pockets are empty (L1)");
    check(by(rifle, {3.1f, 1.3f, -0.2f}) && by(mag, {2.9f, 1.1f, 0.2f}) && by(rig, {3, 1.2f, 0}), "2431: ...each lies where it was on you, and can be seen");
    check(shared(rifle) && shared(rig) && shared(mag), "2432: ...and is shared and told, so the friend can pick it up");
    check(FLD(hats, SLOT_ST, FObj*) == hat && !NetByKey(KeyVrb((Il2CppObject*)VrbOf(hat))) && g_fall50.undone >= 3, "2433: ...what's only looks stays on you; harnesses let go first");
    {   // twice: nothing left to drop, nothing breaks
        const size_t n = g_net.size(); DropAllYouCarry((Il2CppObject*)me); DropAllYouCarry(nullptr); check(g_net.size() == n, "2434: dying again with nothing on you: nothing more falls");
    }
    {   // 105: the host's own thing, last touched by a guest who may not use the storage, lies in the Hub as they leave
        NetItem* n = NetByKey(KeyVrb((Il2CppObject*)VrbOf(mag))); const uint32_t id = n ? n->id : 0; const bool onWas = HG.on; const double offAtWas = HG.offAt; auto setWas = g_hostSet;
        if (n) n->mine = false, n->who = (uint8_t)g_who, n->kind = n->curKind = NK_WORLD, n->lastPoseRecv = -1e9, n->unplaced = 0;
        HG.on = false, HG.offAt = -1e9; const bool made = n && MadeHere(id) && Theirs(*n); DropCarriedAway(true); n = NetById(id);
        check(made && n && n->mine && UAlive(n->key), "3326: your own thing a guest touched last lies in the Hub as they leave, and they may not use your storage: it stays, and is yours again (105)");
        HG.on = onWas, HG.offAt = offAtWas, g_hostSet = setWas;
    }
    {   // LEAVEDROP_OFF: all gone (fails)
        auto netNow = g_net; auto remWas = g_remote; auto itemsWas = g_remoteItems; auto smoothWas = g_smooth[0]; auto hereWas2 = g_here; const bool haveWas = g_haveRemote, haveItemsWas = g_haveRemoteItems; const uint32_t sceneWas = g_myScene, levelWas = g_netLevel; auto avWas = AV; auto playerWas = g_netPlayer; auto defsWas = g_defs;
        g_net.clear(); g_net.reserve(16); g_haveRemote = g_haveRemoteItems = true; g_myScene = g_netLevel = 7; g_remote.sceneHash = 7; g_smooth[0] = {8, 1.7f, 0, 0, 0, 0, 1}; g_here = Place();
        FObj *lg = MakeItem("Item_Leave_Gun", {8.3f, 1.2f, 0.4f}, 0), *lm = MakeItem("Item_Leave_Mag", {8.3f, 1.1f, 0.4f}, 0), *lp = MakeItem("Item_Leave_Pocket", {8.1f, 1.0f, 0}, 0), *lh = MakeItem("Item_Leave_Hidden", {0, -50, 0}, 0), *ls = MakeItem("Item_Leave_Store", {0, -50, 0}, 0);
        auto theirs = [](FObj* st, uint8_t kind, double hid) { NetItem* n = NetRegister((Il2CppObject*)VrbOf(st), nullptr, "test"); if (!n) return (uint32_t)0; n->mine = false, n->who = (uint8_t)g_who, n->kind = n->curKind = kind, n->hidAt = NowSec() - hid, n->lastPoseRecv = NowSec(); return n->id; };
        const uint32_t ig = theirs(lg, NK_RIGHT, 0), im = theirs(lm, NK_ITEM, 0), ip = theirs(lp, NK_BODY, 0), ih = theirs(lh, NK_HIDDEN, 9), is = 0x80000123u; theirs(ls, NK_HIDDEN, 1); if (NetItem* n = NetByKey((Il2CppObject*)VrbOf(ls))) n->id = is; if (NetItem* n = NetById(im)) n->parent = ig;
        const uint32_t eg = NetById(ig) ? NetById(ig)->epoch : 0;
        auto def = [](const char* name) { FObj* d = New(&kObj, name); g_defs.push_back({Fnv(name), 0, (Il2CppObject*)d}); return Fnv(name); };
        FObj *wear = New(&kObj), *who = New(&kObj); FLD(who, 0x40, FObj*) = wear; AV.tried = AV.readOk = true; AV.offSlots = 0x40; memset(g_remoteItems.wear, 0, sizeof(g_remoteItems.wear));
        for (int i = 0; i < WEAR_SLOTS; i++) AV.offSlot[i] = 0x20;
        AV.offSlot[0] = 0x28; FLD(wear, 0x20, FObj*) = slot(nullptr, false), FLD(wear, 0x28, FObj*) = slot(nullptr, true); g_netPlayer = (Il2CppObject*)who;
        g_remoteItems.wear[0] = def("Item_Leave_Hat"), g_remoteItems.wear[3] = def("Item_Leave_Belt"); const int hats0 = Count("Item_Leave_Hat"), belts0 = Count("Item_Leave_Belt");
        LeaverGoes(); NetFriendGone(true); LeaverForget();
        auto mineNow = [](uint32_t id) { NetItem* n = NetById(id); return n && n->mine && n->kind == NK_WORLD && UAlive(n->key); };
        check(mineNow(ig) && mineNow(ip) && Dist2(lg->go->pos, {8.3f, 1.2f, 0.4f}) < 0.001f, "3260: somebody leaves: what was in their hand and pocket stays where it was, and is yours to look after (143)");
        check(NetById(im) && NetById(im)->mine, "3261: ...the magazine in their gun too");
        check(mineNow(ih) && Dist2(lh->go->pos, {8, 1.3f, 0}) < 0.01f, "3262: ...what they wore out of sight falls where their chest was");
        check(!NetById(is), "3263: ...but not what they had just put into a storage: it's in there");
        check(Count("Item_Leave_Belt") == belts0 + 1 && Count("Item_Leave_Hat") == hats0, "3264: ...and what they wore, only what's just for looks not");
        {   // back after all, with the gun: their word is older, so they're asked for it once more
            NetItem* n = NetById(ig);
            check(n && n->leftBy && n->epoch > eg, "3265: ...marked, in case they weren't gone and come back with it");
        }
        // you're the one who leaves, or they're elsewhere, or dead: nothing falls
        bool none = true; g_haveRemote = true;
        for (int k = 0; k < 4; k++) { g_iLeave = k == 0, g_atTitle = k == 1; g_remote.sceneHash = k == 2 ? 9 : 7; g_haveRemote = k != 3; LeaverGoes(); none &= !g_leaver.on; }
        g_iLeave = g_atTitle = false; g_haveRemote = true; g_remote.sceneHash = 7; LeaverGoes(); const bool again = g_leaver.on; LeaverForget();
        check(none && again, "3266: you leave yourself, you're in the main menu, or they were elsewhere: nobody bursts, nothing falls");
        g_net = netNow; g_remote = remWas; g_remoteItems = itemsWas; g_smooth[0] = smoothWas; g_here = hereWas2; g_haveRemote = haveWas; g_haveRemoteItems = haveItemsWas; g_myScene = sceneWas; g_netLevel = levelWas; AV = avWas; g_netPlayer = playerWas; g_defs = defsWas; g_keptAsk.clear();
    }
    // the starting gear, once, only when the game gives none itself
    static FObj *room = New(&kSpawn), *fac = New(&kObj); g_fall50.room = room; g_fall50.gear = New(&kObj); DA.Room = (Il2CppClass*)&kSpawn; DA.offDone = 0x30; DA.offStart = 0x70;
    il2cpp_class_get_parent = [](Il2CppClass* k) { return k == (Il2CppClass*)&kSpawn ? (Il2CppClass*)&kObj : NonUnity(k) ? (Il2CppClass*)nullptr : (Il2CppClass*)&kUnityObj; };
    il2cpp_class_get_field_from_name = [](Il2CppClass*, const char* n) { return !strcmp(n, "_instance") ? (FieldInfo*)&kSpawn : nullptr; };
    il2cpp_field_static_get_value = [](FieldInfo*, void* v) { *(FObj**)v = room; };
    FLD(room, 0x70, FObj*) = nullptr; Place p; p.fac = (Il2CppObject*)fac, p.run = (Il2CppObject*)me, p.levelSeed = 4711, p.state = 1; g_sceneSince = NowSec() - 5; g_dead.gear = true;
    DeadGear(p); check(!g_fall50.asked && g_dead.gear, "2435: back in a level, not standing there yet: no gear so far");
    FLD(fac, 0x30, bool) = true; DeadGear(p); DeadGear(p); check(g_fall50.asked == 1 && g_fall50.given == 1 && g_fall50.seed == 4711, "2436: ...then your class's starting gear, once, the same for the level's seed");
    g_dead.gear = true; DeadGear(p); check(g_fall50.given == 1 && !g_dead.gear, "2437: the game gave it itself: not twice");
    FLD(room, 0x70, FObj*) = nullptr; g_fall50.gear = nullptr; g_dead.gear = true; DeadGear(p); DeadGear(p); check(g_fall50.asked == 2 && g_fall50.given == 1, "2438: a class without gear: asked once, nothing comes");
    il2cpp_class_get_parent = parentWas; il2cpp_class_get_field_from_name = fieldWas; il2cpp_field_static_get_value = getWas; il2cpp_runtime_invoke = invWas; U.mPlayerHead = headWas; DA = daWas; NA = naWas; R = rWas; g_held[0] = heldWas[0], g_held[1] = heldWas[1]; g_dead = deadWas; g_sceneSince = sinceWas; g_cfg.mode = cfgWas; g_world = worldWas; E.outbox = outWas; g_net = netWas;
}
// The host waits, the friend finishes the level alone: work orders and the run's line reach the host's save (2439 to 2449)
static struct { int paid = 0, lines = 0; FObj* last = nullptr; char line[32] = {}; int32_t score = 0; FObj* mode = nullptr; } g_pay50;
static void Pay50(const std::function<void(bool, const char*)>& check) {
    auto outWas = E.outbox; auto invWas = il2cpp_runtime_invoke; auto daWas = DA; auto wofWas = WOF; auto rWas = R; auto deadWas = g_dead; auto downWas = g_friendDown; auto hereWas = g_here;
    auto eaWas = EA; auto womWas = g_womSingle; auto completeWas = orig_CompleteOrder; auto cfgWas = g_cfg.mode; const uint32_t peerWas = E.peerSession; const double sinceWas = g_sceneSince; g_fallWas = invWas;
    if (!E.peerSession) E.peerSession = 5;
    enum { O_REF = 0x60, D_REF = 0x18, D_DATA = 0x38 };
    auto order = [&](const char* ref) { FObj* o = New(&kObj); FLD(o, O_REF, void*) = MkStr(ref); return o; };
    auto def = [&](const char* ref, FObj* data) { FObj* d = New(&kObj); FLD(d, D_REF, void*) = MkStr(ref); FLD(d, D_DATA, FObj*) = data; return d; };
    FObj *level = order("order-level"), *quest = order("order-quest"), *madeUp = order(""), *man = New(&kObj);
    FLD(man, 0x78, char*) = MkList({quest}); FLD(man, 0x88, char*) = MkList({def("order-other", order("order-other")), def("order-level", level)});
    WOF.looked = true, WOF.offWoRef = O_REF, WOF.offDefs = 0x88, WOF.offDefRef = D_REF, WOF.offDefData = D_DATA;
    EA.WOM = (Il2CppClass*)&kObj, EA.offRunning = 0x78; g_womSingle = CachedSingleton(); g_womSingle.h = il2cpp_gchandle_new((Il2CppObject*)man, false);
    orig_CompleteOrder = [](Il2CppObject* m, Il2CppObject* o, const MethodInfo*) { g_pay50.paid++, g_pay50.last = (FObj*)o; if (*(int*)(FLD((FObj*)m, 0x78, char*) + 0x18)) FLD((FObj*)m, 0x78, char*) = MkList({}); };  // like the game: off the list
    FObj *fac = New(&kObj), *own = New(&kObj), *run = New(&kObj), *cfg = New(&kObj), *lvl = New(&kObj), *res = New(&kObj); g_pay50.mode = New(&kObj);
    FLD(fac, 0x90, FObj*) = own; FLD(own, 0x20, void*) = MkStr("order-level");
    R.offConfig = 0x10, R.offMulti = 0x20, R.offSingle = 0x18, R.offResults = 0x60, R.offEndType = 0x10, R.offToHub = 0x14; R.mCfgMode = MI(2601);
    FLD(run, 0x10, FObj*) = cfg, FLD(run, 0x18, FObj*) = lvl, FLD(lvl, 0x60, FObj*) = res; FLD(res, 0x10, int) = 1; FLD(res, 0x14, bool) = true; FLD(g_pay50.mode, 0x45, bool) = true;
    DA = DeadApi(); DA.tried = DA.lineOk = true; DA.offFacOrder = 0x90, DA.offOwnRef = 0x20, DA.offModeProgress = 0x45; DA.mTotal = MI(2602), DA.mNow = MI(2603), DA.mLine = MI(2604);
    DA.lnDate = 0x10, DA.lnBiome = 0x18, DA.lnLevel = 0x1c, DA.lnDied = 0x20, DA.lnScore = 0x24;
    il2cpp_runtime_invoke = [](const MethodInfo* m, void* s, void** a, Il2CppObject** exc) -> Il2CppObject* {
        *exc = nullptr; static FObj* box = New(&kObj);
        if (m == R.mCfgMode) return (Il2CppObject*)g_pay50.mode;
        if (m == DA.mTotal) { *(int32_t*)((char*)box + 0x10) = g_pay50.score; return (Il2CppObject*)box; }
        if (m == DA.mNow) { *(uint64_t*)((char*)box + 0x10) = 0x1122334455667788ull; return (Il2CppObject*)box; }
        if (m == DA.mLine) { g_pay50.lines++; memcpy(g_pay50.line, a[0], 24); return nullptr; }
        return g_fallWas(m, s, a, exc); };
    const StagePos at = {1, 2}; Place p; p.fac = (Il2CppObject*)fac, p.run = (Il2CppObject*)run, p.seed = 77, p.stage = at, p.state = 1; g_here = p;
    auto sent = [&](int type) { std::vector<Ev> v; for (auto& e : E.outbox) if (e.type == type) v.push_back(e); return v; };
    // the friend's game
    g_cfg.mode = Config::JOIN; E.outbox.clear(); g_friendDown = {};
    DeadOrder((Il2CppObject*)quest); check(sent(EV_DEADORDER).empty(), "2439: the host is alive: nobody is told of an order (their game pays it itself)");
    g_friendDown.on = true, g_friendDown.seed = 77, g_friendDown.stage = PackStage(at);
    for (int i = 0; i < 3; i++) DeadOrder((Il2CppObject*)quest), DeadOrder((Il2CppObject*)level), DeadOrder((Il2CppObject*)madeUp), DeadOrder(nullptr);
    auto orders = sent(EV_DEADORDER);
    check(orders.size() == 2 && orders[0].f[0] == 0 && orders[1].f[0] == 1 && orders[1].a == Fnv("order-level"), "2440: the host waits: each order done here is told once, the level's own as such (L1)");
    g_pay50.score = 4321; TellRunLine(p); auto lines = sent(EV_RUNLINE);
    check(lines.size() == 1 && lines[0].a == 4321 && lines[0].b == PackStage(at) && lines[0].f[0] == 0, "2441: out to the Hub: the run's score and how far you got are told");
    FLD(res, 0x14, bool) = false; TellRunLine(p); FLD(res, 0x14, bool) = true; FLD(g_pay50.mode, 0x45, bool) = false; TellRunLine(p);
    check(sent(EV_RUNLINE).size() == 1, "2442: on to the next level, or a mode without progress: no line");
    FLD(res, 0x10, int) = 0; TellRunLine(p); auto died = sent(EV_RUNLINE); check(died.size() == 2 && died[1].f[0] == 1, "2443: you die there too: a line that says so, in every mode, as the game does");
    // the host's game
    g_cfg.mode = Config::HOST; g_dead = DeadState(); g_deadPay.clear(); g_here = Place(); g_sceneSince = NowSec() - 2;
    for (auto& e : orders) OnDeadEvent(e); PayDeadOrders(); check(g_deadPay.empty() && !g_pay50.paid, "2444: the host isn't waiting: nothing is paid a second time");
    g_dead.me.down = true, g_dead.me.seed = 77, g_dead.me.stage = PackStage(at); OwedAnew();
    for (int i = 0; i < 2; i++) for (auto& e : orders) OnDeadEvent(e);
    PayDeadOrders(); check(g_deadPay.size() == 2 && !g_pay50.paid, "2445: waiting, just come into the Hub: not while the game makes its list of orders");
    g_sceneSince = NowSec() - 9; PayDeadOrders(); const bool first = g_pay50.paid == 1 && g_pay50.last == quest; PayDeadOrders(); PayDeadOrders(); for (auto& e : orders) OnDeadEvent(e); PayDeadOrders();
    check(first && g_pay50.paid == 2 && g_pay50.last == level, "2446: then each is paid once, the level's own from the game's list of all");
    g_dead.orders.clear(); OnDeadEvent(orders[0]); PayDeadOrders(); check(g_pay50.paid == 2 && g_deadPay.empty(), "2447: an order the host's game has finished itself: not paid again");
    OnDeadEvent(lines[0]); OnDeadEvent(died[1]);
    check(g_pay50.lines == 1 && *(uint64_t*)g_pay50.line == 0x1122334455667788ull && *(int*)(g_pay50.line + 8) == 1 && *(int*)(g_pay50.line + 12) == 2 && !g_pay50.line[16] && *(int*)(g_pay50.line + 20) == 4321,
          "2448: the run is in the host's past runs, once: when, how far, the score");
    g_dead.lined = false; g_dead.owedSeed = 78; OnDeadEvent(lines[0]); check(g_pay50.lines == 1, "2449: ...and not for another run than the one they died in");
    {   // the host came into stage 1-2 in its middle
        const auto cfgAll = g_cfg; g_cfg.waitInHub = g_cfg.followLevels = true, R.moveOk = true, R.mSetRun = MI(2605);
        auto xpWas = orig_AwardXp; static int got; got = 0; orig_AwardXp = [](int xp, const MethodInfo*) { got += xp; };
        Ev e = {}; e.type = EV_XP, e.a = 300, e.b = PackStage(at), e.f[0] = SeedBits(77);
        g_here = p, g_here.fac = nullptr, g_dead = DeadState(), g_dead.owedSeed = 77, g_dead.late = true, g_dead.lateStage = PackStage(at);
        const int own = HostXp(120); OnDeadEvent(e); OnDeadEvent(e); const bool higher = own == 120 && got == 180;
        g_dead.xp.clear(), got = 0; OnDeadEvent(e); const int rest = HostXp(120);
        Ev o = e; o.b = PackStage({0, 0}); OnDeadEvent(o); o = e, o.f[0] = SeedBits(78); OnDeadEvent(o);
        check(higher && got == 300 && rest == 0 && HostXp(50) == 50, "2569: the host came in the middle of a level: its experience counts once, the higher of both; no other stage, no other run");
        orig_AwardXp = xpWas, g_cfg = cfgAll; }
    il2cpp_gchandle_free(g_womSingle.h); il2cpp_runtime_invoke = invWas; DA = daWas; WOF = wofWas; R = rWas; g_dead = deadWas; g_friendDown = downWas; g_here = hereWas; EA = eaWas; g_womSingle = womWas;
    orig_CompleteOrder = completeWas; g_cfg.mode = cfgWas; g_sceneSince = sinceWas; g_deadPay.clear(); E.outbox = outWas; E.peerSession = peerWas;
}
// The Hub's vendos are off for a guest who may not use the host's storage and money
static void Lock50(const std::function<void(bool, const char*)>& check) {
    const auto cfgWas = g_cfg.mode; auto vdWas = VD; auto hubWas = R.Hub; auto inWas = g_inHub; auto setWas = g_hostSet; auto sessWas = M.inSession; Vec3 headWas = g_myHeadPos; static auto invWas = il2cpp_runtime_invoke; invWas = il2cpp_runtime_invoke;
    il2cpp_runtime_invoke = [](const MethodInfo* m, void* s, void** a, Il2CppObject** exc) -> Il2CppObject* {
        *exc = nullptr; if (m == VD.mSetState) { SensorState((FObj*)s, *(bool*)a[0], (FObj*)a[1]); return nullptr; } if (m == VD.mRunSensor) { SensorCheck((FObj*)s); return nullptr; } return invWas(m, s, a, exc); };
    FObj *s = New(&kSensorC), *on = New(&kObj, "on"), *off = New(&kObj, "off"); s->go = New(&kGO); s->go->pos = {5, 0, 5}; FObj *onWas = g_evOn, *offWas = g_evOff; g_evOn = on, g_evOff = off; g_menuOn = false; const bool lookWas = g_looking; g_looking = true;
    FLD(s, 0x28, FObj*) = on; FLD(s, 0x30, FObj*) = off; FLD(s, 0x38, float) = 100; FLD(s, 0x3c, float) = 101;
    VD.menuOk = VD.askSensor = true; VD.mSetState = MI(2701), VD.mRunSensor = MI(2702); VD.offNearby = 0x20, VD.offEnter = 0x28, VD.offExit = 0x30, VD.offSqrEnter = 0x38, VD.offSqrExit = 0x3c, VD.offUseAngle = 0x40;
    VD.mActive = MI(+[](Il2CppObject* o, const MethodInfo*) { return ((FObj*)o)->active; });
    VendoHere v = {}; v.pos = {5, 0, 5}; v.sensorLooked = true; v.sensor = il2cpp_gchandle_new((Il2CppObject*)s, false); v.askedAt = -1e9; g_myHeadPos = {5, 1, 4};
    R.Hub = (Il2CppClass*)&kObj; g_inHub.of = g_runScene, g_inHub.is = true; g_cfg.mode = Config::JOIN; M.inSession = 5; g_hostSet.from = 5, g_hostSet.theirs = true;
    auto frame = [&](bool together) { for (int i = 0; i < 3; i++) SensorCheck(s), v.askedAt = -1e9, MenuFrame(v, together); };
    frame(false); const bool open = g_menuOn; g_hostSet.theirs = false; frame(false); const bool shut = !g_menuOn; frame(false);
    check(open && shut && !g_menuOn && !v.atIt, "2470: the host keeps storage and money: the Hub's vendo goes off for the guest who stands at it (134)");
    SensorCheck(s); check(!g_menuOn, "2747: ...and the game's own next look doesn't put it on again while they stand there"); v.theirs[0] = true; frame(true); check(!g_menuOn && !v.held, "2471: the host is at it: still off for the guest");
    FLD(s, 0x3c, float) = 101; s->active = false; SensorCheck(s); s->active = true; frame(true); check(!g_menuOn, "2472: the machine woke up and worked its distances out again: off again");
    g_hostSet.theirs = true; frame(true); check(g_menuOn && v.held, "2473: allowed now: on, and shared as before"); v.theirs[0] = false; frame(true); check(g_menuOn && FLD(s, 0x3c, float) == 101, "2474: ...the sensor's own distance is back");
    v.theirs[0] = true; frame(true); g_hostSet.theirs = false; frame(true); const bool held = v.held; g_hostSet.theirs = true; v.theirs[0] = false; frame(true); check(!held && FLD(s, 0x3c, float) == 101, "2475: forbidden while the host held it on, allowed later: the distance is right too");
    g_hostSet.theirs = false; g_inHub.is = false; frame(false); check(g_menuOn, "2476: in a level the guest may use a vendo"); g_inHub.is = true;
    g_cfg.mode = Config::HOST; HG.on = false; frame(false); check(g_menuOn, "2477: the host's own is never off");
    {   // VENDOGUEST_OFF: fails
        FObj *vd = New(&kObj), *os = New(&kObj); os->go = New(&kGO); const size_t osWas = VD.offOs; VD.offOs = 0x20; FLD(vd, 0x20, FObj*) = os; v.h = il2cpp_gchandle_new((Il2CppObject*)vd, false);
        g_cfg.mode = Config::JOIN; g_hostSet.theirs = false; g_inHub.is = true; frame(false); os->go->active = true; frame(false);
        check(!os->go->active && !g_menuOn, "3318: a vendo that's off for the guest: whatever switches its screen on, it goes off again (134)");
        g_hostSet.theirs = true; os->go->active = true; frame(false); check(os->go->active, "3319: ...allowed: left alone");
        {   // the game's second switch for the screen, a box before the machine
            auto allWas = H.mGetComponentsInternal; auto enWas = H.mBehaviourEnabled; static FObj *box, *other; box = New(&kObj), other = New(&kObj); box->go = New(&kGO), other->go = New(&kGO); FLD(box, 0x28, FObj*) = os; FLD(other, 0x28, FObj*) = other;
            box->active = other->active = true; VD.volumeType = (Il2CppObject*)New(&kObj), VD.offVolCanvas = 0x28; vd->go = New(&kGO); H.mBehaviourEnabled = MI(+[](Il2CppObject* c, bool on, const MethodInfo*) { ((FObj*)c)->active = on; });
            H.mGetComponentsInternal = MI(+[](Il2CppObject*, Il2CppObject*, bool, bool, bool, bool, void*, const MethodInfo*) -> void* { return MkArray({other, box}); }); g_hostSet.theirs = false; frame(false); const bool rests = !box->active && other->active; frame(false); g_hostSet.theirs = true; frame(false);
            check(rests && box->active && !v.volume, "3610: a vendo that's off: the box before it that switches its screen on rests, and only that one; allowed again it works (134)");
            VD.volumeType = nullptr, VD.offVolCanvas = 0; H.mBehaviourEnabled = enWas; H.mGetComponentsInternal = allWas; }
        g_cfg.mode = Config::HOST; auto msgWas = g_vendoMsgs; auto scrWas = g_vendoScrollMsgs; g_vendoMsgs.clear(), g_vendoScrollMsgs.clear(); const double offAtWas = HG.offAt; HG.offAt = -1e9;
        auto say = [&](bool may) { HG.on = may; Wr p; p.f(5), p.f(0), p.f(5), p.str("Spawnr"), p.u8(0), p.u8(0), p.u32(0), p.u32(0), p.str(""); Rd a(p.s); OnVendoMsg(a, NM_VENDO, 40);
            Wr q; q.f(5), q.f(0), q.f(5), q.u32(7), q.f(0), q.f(0), q.u32(1), q.u8(1), q.u16(0), q.u8(0), q.u8(VSF_PRESS); Rd b(q.s); OnVendoScroll(b); };
        say(false); const bool none = g_vendoMsgs.size() == 1 && g_vendoMsgs[0].no && g_vendoScrollMsgs.empty(); g_inHub.is = false; say(false); const bool level = !g_vendoMsgs.back().no && g_vendoScrollMsgs.size() == 1; g_inHub.is = true; say(true);
        check(none && level && !g_vendoMsgs.back().no && g_vendoScrollMsgs.size() == 2, "3320: the host: a page turned and a button pressed by a guest who may not count for nothing in the Hub; in a level, or allowed, they do (134)");
        g_vendoMsgs = msgWas, g_vendoScrollMsgs = scrWas, HG.offAt = offAtWas, VD.offOs = osWas; HG.on = false; }
    {   // the tray and the chute
        auto netWas = g_net; auto vendosWas = g_vendos; auto scaleWas = H.mGetLocalScale; auto linWas = H.mRbLinVel, angWas = H.mRbAngVel; const double offAtWas = HG.offAt; const bool onWas2 = HG.on; g_net.clear(), g_net.reserve(8); HG.offAt = -1e9;
        H.mGetLocalScale = MI(+[](Il2CppObject* o, const MethodInfo*) { return FLD((FObj*)o, 0x40, Vec3); }); H.mRbLinVel = H.mRbAngVel = nullptr;
        FObj *vd = New(&kObj), *sen[2] = {New(&kObj), New(&kObj)}, *tray = New(&kObj), *door = New(&kObj), *back = New(&kObj);
        VD.offBoxOf[0] = 0x20, VD.offBoxOf[1] = 0x28, VD.offBoxes = 0x20; FLD(vd, 0x20, FObj*) = sen[0], FLD(vd, 0x28, FObj*) = sen[1]; FLD(sen[0], 0x20, void*) = MkArray({tray}), FLD(sen[1], 0x20, void*) = MkArray({door, back});
        // the machine faces -z; the tray in the middle, the chute on its right
        tray->pos = {5, 1, 4.6f}, door->pos = {6, 0.6f, 4.7f}, back->pos = {6, 0.6f, 5.1f}; FLD(tray, 0x40, Vec3) = {1.78f, 0.5f, 0.55f}, FLD(door, 0x40, Vec3) = {0.49f, 0.3f, 0.43f}, FLD(back, 0x40, Vec3) = {0.49f, 0.67f, 0.58f};
        VendoHere w = {}; w.pos = {5, 0, 5}; w.h = il2cpp_gchandle_new((Il2CppObject*)vd, false); g_vendos.assign(1, w);
        FObj *gun = MakeItem("Item_Gun3367", {5.5f, 0.95f, 4.5f}, 0), *mineIt = MakeItem("Item_Can3367", {6, 0.6f, 5.0f}, 0);
        auto add = [&](uint32_t id, FObj* st, bool mine) -> NetItem& { g_net.emplace_back(); NetItem& x = g_net.back(); x.id = id, x.mine = mine, x.who = SlotOf(0), x.key = (Il2CppObject*)VrbOf(st), x.init = true, x.kind = x.curKind = x.lastKind = NK_WORLD; const Vec3 p = st->go->pos; x.target = x.rel = x.cur = {p.x, p.y, p.z, 0, 0, 0, 1}; return x; };
        NetItem &g = add(3367, gun, false), &c = add(3368, mineIt, true); (void)c;
        g_cfg.mode = Config::JOIN; g_inHub.is = true; g_hostSet.theirs = false; const bool tak = VendoKeeps(g); g_hostSet.theirs = true; const bool may = !VendoKeeps(g); g_hostSet.theirs = false; g_inHub.is = false; const bool lvl = !VendoKeeps(g); g_inHub.is = true;
        g.cur.pz = 3.9f; const bool floor = !VendoKeeps(g); g.cur.pz = 4.5f; g.who = SlotOf(0) + 1; const bool other = !VendoKeeps(g); g.who = SlotOf(0);
        check(tak && may && lvl && floor && other, "3367: what the host's vendo put out can't be taken off its tray by a guest who may not use it; allowed, in a level, beside it, or another guest's: it can (134)");
        g_hostSet.theirs = true; VendoSpitsOut(); const bool stays = mineIt->go->pos.z > 4.99f; g_hostSet.theirs = false; g_net[1].heldLocal = true; VendoSpitsOut(); const bool hand = mineIt->go->pos.z > 4.99f; g_net[1].heldLocal = false; VendoSpitsOut(); const Vec3 to = mineIt->go->pos; int k;
        printf("  (it comes out at %.2f, %.2f, %.2f)\n", to.x, to.y, to.z);
        check(stays && hand && to.z < 4.4f && fabsf(to.x - 6) < 0.05f && !VendoHolds(to, &k), "3368: ...what they let go of in its chute comes out again in front of it (134)");
        g_cfg.mode = Config::HOST; g.mine = true; HG.on = false; const bool no = VendoKeepsMine(g); HG.on = true; const bool yes = !VendoKeepsMine(g); HG.on = false; g_inHub.is = false; const bool lv = !VendoKeepsMine(g); g_inHub.is = true;
        g_vendoMsgs.clear(); Wr q; q.f(5), q.f(0), q.f(5), q.f(3), q.f(3), q.u8(1), q.u8(0x80); Rd r(q.s); OnVendoMsg(r, NM_VENDO_OPEN, 0);
        check(no && yes && lv && g_vendoMsgs.size() == 1 && g_vendoMsgs[0].no, "3369: the host's game says no if it's asked for what lies there, and opens neither tray nor chute for them (134)");
        g_vendoMsgs.clear(); il2cpp_gchandle_free(w.h); g_net = netWas, g_vendos = vendosWas; H.mGetLocalScale = scaleWas, H.mRbLinVel = linWas, H.mRbAngVel = angWas, HG.offAt = offAtWas, HG.on = onWas2; }
    il2cpp_gchandle_free(v.sensor); il2cpp_runtime_invoke = invWas; g_cfg.mode = cfgWas; VD = vdWas; R.Hub = hubWas; g_inHub = inWas; g_hostSet = setWas; M.inSession = sessWas; g_myHeadPos = headWas; g_evOn = onWas, g_evOff = offWas; g_looking = lookWas; g_menuOn = false; E.outbox.clear();
}
static void World50Test(const std::function<void(bool, const char*)>& check) { Fall50(check); Pay50(check); Lock50(check); }
