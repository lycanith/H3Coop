// L1: whoever dies in a facility run drops what they carry and waits in the Hub
// Whoever joins the lobby while a run is going waits in the same way

struct DeadApi {
    bool tried = false, dropOk = false, gearOk = false;
    size_t offSlots = 0, offPockets = 0, offSling = 0, offModeLoot = 0, offDone = 0, offStart = 0;
    std::vector<size_t> slots;
    const MethodInfo *mCosmetic = nullptr, *mSlotMain = nullptr, *mSlotOut = nullptr, *mSlotHarness = nullptr, *mPocketMain = nullptr,
                     *mPocketOut = nullptr, *mPocketHarness = nullptr, *mGear = nullptr, *mGive = nullptr;
    Il2CppClass* Room = nullptr;
    bool orderOk = false, lineOk = false;
    size_t offFacOrder = 0, offOwnRef = 0, offModeProgress = 0, lnDate = 0, lnBiome = 0, lnLevel = 0, lnDied = 0, lnScore = 0;
    const MethodInfo *mTotal = nullptr, *mLine = nullptr, *mNow = nullptr;
};
static DeadApi DA;

static void DeadFind() {
    if (DA.tried) return;
    DA.tried = true;
    Il2CppClass *P = FindClass("Footlong", "Player"), *WS = FindClass("Footlong", "WearableSlot"), *Pk = FindClass("Footlong", "Pocket");
    Il2CppClass *Slots = nullptr, *Pockets = nullptr;
    FieldInfo *fs = FieldOf(P, "wearableSlots"), *fp = FieldOf(P, "pockets");
    if (fs) DA.offSlots = il2cpp_field_get_offset(fs), Slots = il2cpp_class_from_type(il2cpp_field_get_type(fs));
    if (fp) DA.offPockets = il2cpp_field_get_offset(fp), Pockets = il2cpp_class_from_type(il2cpp_field_get_type(fp));
    if (Slots)
        for (const char* n : {"head", "face", "chest", "belt", "backpack", "ears"})
            if (size_t o = FieldOff(Slots, n)) DA.slots.push_back(o);
    if (Pockets) DA.offSling = FieldOff(Pockets, "rifleSling");
    if (WS) {
        DA.mCosmetic = FindMethod(WS, "get_IsCosmetic", 0), DA.mSlotMain = FindMethod(WS, "GetMainStored", 0);
        DA.mSlotOut = FindMethod(WS, "RemoveFromSlot", 2), DA.mSlotHarness = FindMethod(WS, "SetHarnessed", 1);
    }
    if (Pk) DA.mPocketMain = FindMethod(Pk, "GetMainStored", 0), DA.mPocketOut = FindMethod(Pk, "Remove", 1), DA.mPocketHarness = FindMethod(Pk, "SetHarnessed", 1);
    DA.dropOk = DA.offSlots && DA.slots.size() && DA.mCosmetic && DA.mSlotMain && DA.mSlotOut && DA.mSlotHarness && DA.mPocketMain && DA.mPocketOut && DA.mPocketHarness;
    if (Il2CppClass* GM = FindClass("Footlong", "FacilityGameMode")) DA.offModeLoot = FieldOff(GM, "keepExtractedLoot");
    DA.Room = FindClass("Footlong", "FacilitySpawnRoom");
    if (R.Facility) DA.offDone = FieldOff(R.Facility, "doneSpawningPlayer"), DA.mGear = FindMethod(R.Facility, "GetStartingEquipment", 2);
    if (DA.Room) DA.offStart = FieldOff(DA.Room, "startingEquipment"), DA.mGive = FindMethod(DA.Room, "WaitAndGiveEquipment", 0);
    DA.gearOk = DA.Room && DA.offDone && DA.offStart && DA.mGear && DA.mGive;
    if (Il2CppClass* GM = FindClass("Footlong", "FacilityGameMode")) DA.offModeProgress = FieldOff(GM, "campaignProgress");
    if (R.Facility) DA.offFacOrder = FieldOff(R.Facility, "facilityWorkOrder"), DA.mLine = FindMethod(R.Facility, "SaveRunHistory", 1);
    if (Il2CppClass* FO = FindClass("Footlong", "FacilityWorkOrder")) DA.offOwnRef = FieldOff(FO, "fixMachinesWorkOrder");
    if (Il2CppClass* Run = FindClass("Footlong", "FacilityRun")) DA.mTotal = FindMethod(Run, "GetTotalScore", 0);
    if (Il2CppClass* DT = FindClass("System", "DateTime")) DA.mNow = FindMethod(DT, "get_Now", 0);
    if (Il2CppClass* Ln = DA.mLine ? il2cpp_class_from_type(il2cpp_method_get_param(DA.mLine, 0)) : nullptr) {
        DA.lnDate = FieldOff(Ln, "date"), DA.lnBiome = FieldOff(Ln, "depthBiome"), DA.lnLevel = FieldOff(Ln, "depthLevel");
        DA.lnDied = FieldOff(Ln, "died"), DA.lnScore = FieldOff(Ln, "score");
    }
    LookUpFastOrders();
    DA.orderOk = EA.WOM && EA.offRunning && orig_CompleteOrder;
    DA.lineOk = DA.mLine && DA.mTotal && DA.mNow && DA.lnDate && DA.lnBiome && DA.lnLevel && DA.lnDied && DA.lnScore;
    LOG("the host waits: work orders done by the friend: %s; the run's line in their past runs: %s (L1)", DA.orderOk ? "available" : "missing",
        DA.lineOk ? "available" : "missing");
    LOG("whoever dies waits in the Hub: %s; dropping what you carry: %s; starting gear when you're back: %s (L1)", DeadwaitOn() ? "on" : "off",
        DA.dropOk ? "available" : "missing", DA.gearOk ? "available" : "missing");
}

// ==== everything you carry onto the floor, where it was on you ====

static int DropOne(Il2CppObject* st, const Pose* at) {
    if (!UAlive(st)) return 0;
    Il2CppObject* go = CallObj0(H.mCompGameObject, st);
    if (!UAlive(go)) return 0;
    if (!GoActive(go)) SetActive(go, true);
    if (at) SetPosRot(CallObj0(U.mGoGetTransform, go), {at->px, at->py, at->pz}, {at->qx, at->qy, at->qz, at->qw});
    ShareItem(st, "dropped as you died");
    Il2CppObject* v = StorableVrb(st);
    if (NetItem* n = UAlive(v) ? NetByKey(KeyVrb(v)) : nullptr)
        if (n->mine) n->dirty = true;
    if (UAlive(v)) SettleSoft(KeyVrb(v), true);
    return 1;
}
static int EmptyPocket(Il2CppObject* pocket, const Pose& near) {
    Il2CppObject* st = UAlive(pocket) ? SafeInvoke(DA.mPocketMain, pocket, nullptr, "looking into a pocket") : nullptr;
    if (!UAlive(st)) return 0;
    Pose at;
    if (!PocketPose(pocket, st, &at) || !SanePose(&at)) at = near;
    void *none[1] = {nullptr}, *a[1] = {st};
    SafeInvoke(DA.mPocketHarness, pocket, none, "undoing a harness");
    SafeInvoke(DA.mPocketOut, pocket, a, "emptying a pocket");
    return DropOne(st, &at);
}
static void DropAllYouCarry(Il2CppObject* player) {
    if (!DA.dropOk || !UAlive(player) || !U.mPlayerHead) return;
    int hands = 0, pockets = 0, worn = 0;
    Pose near = ReadPose(CallObj0(U.mPlayerHead, player));
    near.py -= 0.5f;
    for (int h = 0; h < 2; h++) {
        Il2CppObject *v = g_held[h].vrb, *ih = HandOf(player, h);
        if (!UAlive(v)) continue;
        SettleSoft(KeyVrb(v), false);  // it falls as you held it
        if (NA.mHandDrop && UAlive(ih)) SafeInvoke(NA.mHandDrop, ih, nullptr, "dropping what you held");
        else if (NA.mForceDrop && UAlive(g_held[h].interactable)) SafeInvoke(NA.mForceDrop, g_held[h].interactable, nullptr, "dropping what you held");
        hands++;
    }
    std::vector<GcHandle> slots;
    if (Il2CppObject* all = RefAt(player, DA.offSlots))
        for (size_t o : DA.slots)
            if (Il2CppObject* s = RefAt(all, o); UAlive(s) && !BoxedTrue(SafeInvoke(DA.mCosmetic, s, nullptr, "what kind of clothes"))) slots.push_back(il2cpp_gchandle_new(s, false));
    // First what's in the pockets of a rig or belt: the friend's game takes what's still in a pocket of yours for gone with you
    for (GcHandle h : slots) {
        Il2CppObject *s = il2cpp_gchandle_get_target(h), *w = UAlive(s) ? SafeInvoke(DA.mSlotMain, s, nullptr, "what you wear") : nullptr;
        Il2CppObject* go = UAlive(w) ? CallObj0(H.mCompGameObject, w) : nullptr;
        void* arr = UAlive(go) && NA.pocketType ? GetComponentsDeep(go, NA.pocketType) : nullptr;
        for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c && i < 60; i++) pockets += EmptyPocket((Il2CppObject*)ArrayAt(arr, i), near);
    }
    if (Il2CppObject* own = DA.offPockets && DA.offSling ? RefAt(player, DA.offPockets) : nullptr) pockets += EmptyPocket(RefAt(own, DA.offSling), near);
    for (GcHandle h : slots) {
        Il2CppObject *s = il2cpp_gchandle_get_target(h), *w = UAlive(s) ? SafeInvoke(DA.mSlotMain, s, nullptr, "what you wear") : nullptr;
        if (!UAlive(w)) continue;
        void *none[2] = {nullptr, nullptr};
        SafeInvoke(DA.mSlotHarness, s, none, "undoing a harness");
        SafeInvoke(DA.mSlotOut, s, none, "taking off what you wear");
        worn += DropOne(w, nullptr);
    }
    for (GcHandle h : slots) il2cpp_gchandle_free(h);
    if (!g_settling.empty()) LOG("33: what you dropped starts still and is eased apart, not thrown: %d thing(s) (L1)", (int)g_settling.size());
    LOG("you died: %d thing(s) out of your hands, %d out of pockets and %d you wore lie where you fell (L1)", hands, pockets, worn);
}

// ==== the host's save while the host waits ====

// A guest's: is the host out of the level you're in?
static bool HostDownHere() { Who w(SlotOf(0)); return !IsHost() && FriendDownHere(); }
static bool FirstGuest() {
    return !IsHost() && !AnyFriend([] { return FriendHere() && TheirNumber() && TheirNumber() < MyNumber() && !FriendDownHere(); });
}

// What went up the tubes in the level you're in, as text
static bool LevelLoot(const Place& p, std::vector<std::string>& out) {
    Il2CppObject* cfg = p.run ? At<Il2CppObject*>(p.run, R.offConfig) : nullptr;
    Il2CppObject* mode = cfg && R.mCfgMode ? SafeInvoke(R.mCfgMode, cfg, nullptr, "reading a run's mode") : nullptr;
    if (!Alive(mode) || !DA.offModeLoot || !At<uint8_t>(mode, DA.offModeLoot) || !TB.offLoot || !p.fac || !SG.ok || !NA.compoundStateType) return false;
    Il2CppObject* list = RefAt(p.fac, TB.offLoot);
    int n = 0;
    for (int i = 0; i == 0 || i < n; i++) {
        Il2CppObject* o = ListAt(list, i, &n);
        if (i >= n) break;
        std::string js = o ? ToText(o, NA.compoundStateType) : std::string();
        if (!js.empty()) out.push_back(js);
    }
    return true;
}
static void TellBanked() {
    if (IsHost() && ChoiceOn() && g_dead.banked && GroupSession()) QueueEvent(EV_LOOTHAD, (uint32_t)g_dead.owedSeed, g_dead.lootStage, (float)g_dead.banked);
}
static void BankLoot(std::vector<std::string>& loot, const char* why) {
    if (&loot == &g_dead.loot && !loot.empty()) g_dead.banked = (int)loot.size(), TellBanked();  // or they'd send them too, once they're back
    int n = 0;
    for (auto& js : loot) n += RealElsewhere(g_store, js);
    if (!loot.empty()) LOG("%d of %d extracted thing(s) of that level go into your storage: %s (L1)", n, (int)loot.size(), why);
    loot.clear();
}
// Host, dying: what's up the tubes so far
static void HostLeavesLevel(const Place& p) {
    g_dead.loot.clear();
    g_dead.banked = 0, g_dead.lootStage = PackStage(p.stage);
    if (!IsHost()) return;
    LevelLoot(p, g_dead.loot);
    if (!HostLetsStorage()) BankLoot(g_dead.loot, "others may not use it, so the friend's list won't come");
}
// You're out of a run from now on: what the friend's game does for your save starts anew
static void OwedAnew() {
    if (g_dead.owedSeed != g_dead.me.seed) g_dead.xp.clear();  // you went back in and died again: its stages are known
    g_dead.owed = true, g_dead.late = false, g_dead.owedSeed = g_dead.me.seed;
    g_dead.orders.clear(), g_dead.lined = false;
}
// Joiner: how many of a level's extracted things the host has already
static struct { int32_t seed = 0; uint32_t stage = ~0u; int n = 0; } g_lootTold;
static int& LootTold(int32_t seed, uint32_t stage) {
    if (g_lootTold.seed != seed || g_lootTold.stage != stage) g_lootTold.seed = seed, g_lootTold.stage = stage, g_lootTold.n = 0;
    return g_lootTold.n;
}
// A run starts
static void RunAnew(int32_t seed) {
    if (g_dead.owedSeed == seed) g_dead.owed = g_dead.late = false, g_dead.xp.clear();
    EachFriend([&] {
        if (g_friendDown.seed == seed) g_friendDown.on = false;
        if (g_friendLate.seed == seed) g_friendLate.on = false;
    });
    if (g_lootTold.seed == seed) g_lootTold.n = 0;
}
static bool DeadPayOn() { static const bool on = !TEST_SWITCH("DEADPAY_OFF"); return on; }
// An order's reference as a number (0: a made-up one, it has none and only counts things)
static uint32_t OrderHash(Il2CppObject* order) {
    if (!order) return 0;
    if (!WOF.offWoRef) WOF.offWoRef = FieldOff(il2cpp_object_get_class(order), "woRef");
    const std::string ref = RefOf(order, WOF.offWoRef);
    return ref.empty() ? 0 : Fnv(ref.c_str());
}
static float SeedBits(int32_t seed) {
    float f;
    memcpy(&f, &seed, 4);
    return f;
}
static int32_t SeedOf(float f) {
    int32_t seed;
    memcpy(&seed, &f, 4);
    return seed;
}
// Joiner: an order is done in your game
static void DeadOrder(Il2CppObject* order) {
    static std::vector<uint32_t> told;  // the game may try again and again: once each in a level
    static uint32_t toldIn = 0;
    if (!DeadPayOn() || !HostDownHere()) return;
    const uint32_t in = (uint32_t)g_here.seed * 31u ^ PackStage(g_here.stage), ref = OrderHash(order);
    if (toldIn != in) told.clear(), toldIn = in;
    if (!ref || std::find(told.begin(), told.end(), ref) != told.end()) return;
    Il2CppObject* fo = DA.offFacOrder && DA.offOwnRef ? RefAt(g_here.fac, DA.offFacOrder) : nullptr;
    const std::string own = fo ? RefOf(fo, DA.offOwnRef) : std::string();
    const bool level = !own.empty() && Fnv(own.c_str()) == ref;
    if (!QueueEvent(EV_DEADORDER, ref, PackStage(g_here.stage), level, SeedBits(g_here.seed))) return;
    told.push_back(ref);
    LOG("the host waits in the Hub: a work order done here goes to them%s (L1)", level ? ", the level's own" : "");
}
// Host: pay what the friend finished
struct DeadPay { uint32_t ref; bool level; double since; };
static std::vector<DeadPay> g_deadPay;
static void PayDeadOrders() {
    if (g_deadPay.empty() || !IsHost()) return;
    const double now = NowSec();
    if (g_here.loading || now - g_sceneSince < 5.0) return;
    Il2CppObject* m = DA.orderOk ? WorkOrderMgr() : nullptr;
    if (!UAlive(m)) {
        if (now - g_deadPay.front().since > 60) { LOG("%d work order(s) of your friend's can't be paid here (L1)", (int)g_deadPay.size()); g_deadPay.clear(); }
        return;
    }
    const DeadPay d = g_deadPay.front();
    g_deadPay.erase(g_deadPay.begin());  // one a frame; first out, so nothing can pay it twice
    Il2CppObject* order = nullptr;
    // The level's own isn't on the list of what runs
    if (d.level && WOF.offDefs && WOF.offDefRef && WOF.offDefData)
        for (Il2CppObject* def : OrderListItems(*(char**)((char*)m + WOF.offDefs)))
            if (Fnv(RefOf(def, WOF.offDefRef).c_str()) == d.ref) order = RefAt(def, WOF.offDefData);
    if (!order)
        for (Il2CppObject* o : OrderListItems(*(char**)((char*)m + EA.offRunning)))
            if (OrderHash(o) == d.ref) order = o;
    if (!order) { LOG("a work order your friend finished doesn't run in your game (done already?): not paid (L1)"); return; }
    orig_CompleteOrder(m, order, nullptr);
    LOG("your friend finished a work order while you were out of the run: paid to you (L1)");
}
// Joiner: the run ends where the host died, by getting out to the Hub (only modes with progress keep a list) or by dying too
static void TellRunLine(const Place& p) {
    if (!DeadPayOn() || !DA.lineOk || !p.run) return;
    Il2CppObject* lvl = LevelAt(p.run, p.stage);
    Il2CppObject* res = lvl && R.offResults ? At<Il2CppObject*>(lvl, R.offResults) : nullptr;
    if (!res || !R.offEndType || !R.offToHub) return;
    const bool died = At<int32_t>(res, R.offEndType) != 1;
    if (!died) {
        Il2CppObject* cfg = At<Il2CppObject*>(p.run, R.offConfig);
        Il2CppObject* mode = cfg && R.mCfgMode ? SafeInvoke(R.mCfgMode, cfg, nullptr, "reading a run's mode") : nullptr;
        if (!At<uint8_t>(res, R.offToHub) || !Alive(mode) || !DA.offModeProgress || !At<uint8_t>(mode, DA.offModeProgress)) return;
    }
    Il2CppObject* total = SafeInvoke(DA.mTotal, p.run, nullptr, "the run's score");
    const int32_t score = total ? *(int32_t*)((char*)total + 0x10) : 0;
    if (QueueEvent(EV_RUNLINE, (uint32_t)score, PackStage(p.stage), died, SeedBits(p.seed)))
        LOG("the host waits in the Hub: this run (score %d%s) goes into their past runs (L1)", score, died ? ", died" : "");
}
static void WriteRunLine(StagePos at, int32_t score, bool died) {
    Il2CppObject* t = DA.lineOk ? SafeInvoke(DA.mNow, nullptr, nullptr, "the time") : nullptr;
    if (!t) return;
    alignas(16) char line[64] = {};  // a struct: its fields' places count from 0x10
    auto at0 = [&](size_t off, const void* v, size_t n) { if (off >= 0x10 && off - 0x10 + n <= sizeof(line)) memcpy(line + off - 0x10, v, n); };
    const int32_t biome = at.biome, level = at.stage;
    at0(DA.lnDate, (char*)t + 0x10, 8), at0(DA.lnBiome, &biome, 4), at0(DA.lnLevel, &level, 4), at0(DA.lnDied, &died, 1), at0(DA.lnScore, &score, 4);
    void* a[1] = {line};
    SafeInvoke(DA.mLine, nullptr, a, "writing down a past run");
    LOG("the run your friend finished is in your past runs: stage %d-%d, score %d%s (L1)", biome, level, score, died ? ", died" : "");
}
// Joiner: what went up the tubes here while the host wasn't, and that they don't know of yet
static void TellLoot(const Place& p) {
    if (!EcoJoined() || !HostLetsStorage() || !FirstGuest()) return;
    std::vector<std::string> loot;
    if (!LevelLoot(p, loot)) return;
    int& told = LootTold(p.seed, PackStage(p.stage));
    int n = 0;
    for (size_t i = told; i < loot.size(); i++, n++) {
        Wr w = GridMsg(g_store, GO_DUMP);
        w.str(loot[i]);
        g_gridOps.send(g_store, w.s);
    }
    told = std::max(told, (int)loot.size());
    if (FriendsIn() > 1) QueueEvent(EV_LOOTHAD, (uint32_t)p.seed, PackStage(p.stage), (float)told);  // the other guests: not again
    LOG("the host wasn't in this level: %d extracted thing(s) told for their storage (L1)", n);
}
// Joiner: a level the host isn't in is over
static void DeadLevelEnds(const Place& p) {
    Who w(SlotOf(0));
    if (IsHost() || !FriendDown(p.seed, p.stage) || !EcoJoined()) return;
    TellRunLine(p);
    TellLoot(p);
    if (FirstGuest()) QueueEvent(EV_LOOTDONE, (uint32_t)p.seed, PackStage(p.stage));
}
// Joiner: the scoreboard's experience
static bool DeadXp(int xp) {
    if (IsHost() || xp <= 0 || !g_here.run || (g_here.fac && g_here.state < 2)) return false;  // the board's own Start says so, before we saw the board
    Who w(SlotOf(0));
    const bool late = g_friendLate.on && g_friendLate.seed == g_here.seed && g_friendLate.stage == PackStage(g_here.stage);
    if (!late && !FriendDown(g_here.seed, g_here.stage)) return false;
    if (!QueueEvent(EV_XP, (uint32_t)xp, PackStage(g_here.stage), SeedBits(g_here.seed))) return false;
    LOG("the host %s: this level's experience (%d) goes to them (L1)", late ? "came in the middle of this level" : "wasn't in this level", xp);
    return true;
}
// Host, at your own scoreboard: not what the friend's game told already
static int HostXp(int xp) {
    if (!IsHost() || xp <= 0 || !(g_dead.owed || g_dead.late) || !ChoiceOn() || !g_here.run || g_here.seed != g_dead.owedSeed || (g_here.fac && g_here.state < 2)) return xp;
    return FallenXpDue(g_dead.xp, PackStage(g_here.stage), xp, true);
}
static void OnDeadEvent(const Ev& e) {
    if (e.type == EV_LOOTHAD) {
        if (IsHost() || !(e.f[0] > 0 && e.f[0] < 10000)) return;
        int& told = LootTold((int32_t)e.a, e.b);
        told = std::max(told, (int)e.f[0]);
        return;
    }
    if (!IsHost()) return;
    if (e.type == EV_LOOTDONE) {
        if (g_dead.owed && (int32_t)e.a == g_dead.owedSeed && e.b == g_dead.lootStage && HostLetsStorage()) g_dead.loot.clear();
        return;
    }
    if (SeedOf(e.type == EV_XP ? e.f[0] : e.f[1]) != g_dead.owedSeed) return;
    if (!g_dead.owed && !(e.type == EV_XP && g_dead.late && g_dead.lateStage == e.b)) return;
    if (e.type == EV_DEADORDER) {
        // the level's own order is there in every level, the others once
        const bool level = e.f[0] > 0.5f;
        const uint32_t key = level ? e.a ^ (e.b + 1) * 2654435761u : e.a;
        if (!DeadPayOn() || !e.a || g_dead.orders.size() > 100 || std::find(g_dead.orders.begin(), g_dead.orders.end(), key) != g_dead.orders.end()) return;
        g_dead.orders.push_back(key);
        g_deadPay.push_back({e.a, level, NowSec()});
        return;
    }
    if (e.type == EV_RUNLINE) {
        if (DeadPayOn() && !g_dead.lined) g_dead.lined = true, WriteRunLine(UnpackStage(e.b), (int32_t)e.a, e.f[0] > 0.5f);
        return;
    }
    if (e.a == 0 || e.a > 1000000u || g_dead.xp.size() > 200) return;
    const int due = FallenXpDue(g_dead.xp, e.b, (int)e.a, false);  // once a level
    if (!due) return;
    LOG("your friend finished stage %d-%d without you: %d experience (L1)", UnpackStage(e.b).biome, UnpackStage(e.b).stage, due);
    if (orig_AwardXp) orig_AwardXp(due, nullptr);
}

// ==== back in a level: your class's gear ====

static void DeadGear(const Place& p) {
    if (!g_dead.gear || !p.fac || p.state != 1 || p.loading) return;
    if (!DA.gearOk) { g_dead.gear = false; return; }
    if (!At<uint8_t>(p.fac, DA.offDone) || NowSec() - g_sceneSince < 1.0) return;
    g_dead.gear = false;
    Il2CppObject* room = SingletonOf(DA.Room);
    if (!UAlive(room)) { LOG("you're back, but there's no first room here: no starting gear (L1)"); return; }
    if (RefAt(room, DA.offStart)) { LOG("you're back; the game gives you your gear itself (L1)"); return; }
    int32_t seed = (int32_t)p.levelSeed;
    void* a[2] = {p.run, &seed};
    Il2CppObject* gear = SafeInvoke(DA.mGear, nullptr, a, "your class's starting gear");
    if (!Alive(gear)) { LOG("you're back, but your class has no starting gear (L1)"); return; }
    StoreRef(room, (char*)room + DA.offStart, gear);
    SafeInvoke(DA.mGive, room, nullptr, "sending your starting gear");
    LOG("you're back: your class's starting gear comes down the tube (L1)");
}
static bool DeadHoldsLever() {
    if (!DeadWaiting()) return false;
    static double said = -1e9;
    if (NowSec() - said > 60) LOG("menus: the lever stays in: your friend is in a run you may go into (L1)");
    said = NowSec();
    return true;
}
// ==== going back in, or in for the first time, when you choose to ====

// The class picked in the Hub's list since you came, for each of its screens (their mode, by its reference)
static struct {
    std::string mode[3];  // campaign, free play, the daily run (which brings its own class)
    struct { std::string ref, name; int32_t cost = 0; } pick[2];
    double lookedAt = -1e9;
    std::string poorFor;
} g_backClass;
static void BackClassLook() {
    if (NowSec() - g_backClass.lookedAt < 0.2) return;
    g_backClass.lookedAt = NowSec();
    if (!MenusOn() || !MN.ok || !UAlive(g_mn.panel)) return;
    Il2CppObject* p = g_mn.panel;
    const size_t off[3] = {MN.offCamp, MN.offFree, MN.offDaily};
    for (int i = 0; i < 3; i++)
        if (g_backClass.mode[i].empty())
            if (Il2CppObject* scr = MRef(p, off[i])) g_backClass.mode[i] = RefText((char*)scr + MN.offScrMode);
    const int32_t st = PanelState(p);
    if (!g_mn.picked || g_mn.classState != st || (st != MS_CAMPAIGN && st != MS_FREE)) return;
    Il2CppObject* lo = ClassOf(p, st);
    if (!lo) return;
    auto& k = g_backClass.pick[st == MS_FREE];
    std::string ref = AssetId(lo);
    if (ref == k.ref) return;
    k.ref = ref, k.name = ClassName(lo), k.cost = ClassCost(p, st, lo);
}
// Which screen's class the run you came upon needs: -1 none (a daily run, or the Hub's menus aren't known at all)
static int BackScreen() {
    if (!MenusOn() || !MN.ok) return -1;
    std::string mode;
    for (auto& rf : g_dead.fields)
        if (rf.nameHash == Fnv("mode") && rf.kind == RF_REF) mode = rf.ref;
    for (int i = 0; i < 2; i++)
        if (!g_backClass.mode[i].empty() && mode == g_backClass.mode[i]) return i;
    return g_backClass.mode[0].empty() ? 0 : -1;  // the menu hasn't been found yet
}
static bool BackPoor(int32_t cost) {
    int v[9];
    return cost > 0 && EA.ok && ReadNumbers(v) && v[0] < cost;
}
static bool BackNeedsClass() {
    if (!g_dead.join) return false;  // your own, from the run you died in
    BackClassLook();
    const int i = BackScreen();
    return i >= 0 && (g_backClass.pick[i].ref.empty() || BackPoor(g_backClass.pick[i].cost));
}

// For the menu
static int RunBackState() {
    if (!ChoiceOn() || !g_dead.me.down || g_dead.deciding || g_dead.going) return RB_NONE;
    FallenAll f = FallenFriends();
    uint32_t to = 0;
    const int next = FallenNext(g_dead.me, f.v, f.n, &to);
    return FallenMay(next, next == FALL_FETCH && BackNeedsClass());
}
static void RunBackAsk(bool want) {
    const bool may = want && RunBackState() != RB_NONE;
    if (may != g_dead.asked) LOG(may ? "you want into the run as soon as it's possible (L1)" : "you'd rather wait in the Hub (L1)");
    g_dead.asked = may;
}
static bool RunBackAsked() { return g_dead.asked; }
static bool RunBackJoins() { return g_dead.join; }  // you came while it was going; else you died in it
static bool RunBackGo() {  // the next frame does it, or the first one that can: a scene may be loading
    if (RunBackState() != RB_READY) return false;
    RunBackAsk(true);
    return true;
}

// Each frame you wait: says once for each level that you may go in
static void BackChoice(const Place& p, const FallenAll& f, int what, uint32_t to) {
    (void)p, (void)f;
    if (g_dead.join) BackClassLook();
    if (what != FALL_FETCH || NowSec() - g_sceneSince < 1.5) return;
    const int state = RunBackState();
    const int i = state == RB_CLASS ? BackScreen() : -1;
    if (i >= 0 && !g_backClass.pick[i].ref.empty() && g_backClass.poorFor != g_backClass.pick[i].ref) {
        g_backClass.poorFor = g_backClass.pick[i].ref;
        LOG("the class you picked costs %d: there isn't that much money (L1)", g_backClass.pick[i].cost);
        NoticeSay(TX("Not enough money for that class. Pick another one."), 5, true);
    }
    if (g_dead.saidFor == to && g_dead.saidWhat == state) return;
    g_dead.saidFor = to, g_dead.saidWhat = state;
    if (state == RB_CLASS) NoticeSay(TX("Pick a class in the Hub to join the run."), 5, true);
    else if (state == RB_READY && !g_dead.asked) NoticeSay(g_dead.join ? TX("You can join the run. Check your wrist menu.") : TX("You can go back in. Check your wrist menu."), 5, true);
    const StagePos at = UnpackStage(to);
    LOG("somebody is in stage %d-%d: you may go in%s (L1)", at.biome, at.stage, state == RB_CLASS ? " once you've picked a class" : g_dead.asked ? ", as you asked" : "");
}

// The friend's run would be followed now (FollowFrame)
static bool BackWait(const Place& p) {
    const bool fresh = g_follow.how == kFresh && g_peerAt.waits && !p.board && (!p.fac || g_sideRun);
    if (!ChoiceOn() || !(g_follow.how >= kThere || fresh)) return false;
    DeadForget();
    RunAnew(g_follow.seed);
    // the level they were in when you came isn't for you: from the next one on
    g_dead.me.down = true, g_dead.me.seed = g_follow.seed, g_dead.me.stage = fresh ? ~0u : PackStage(g_follow.from);
    g_dead.join = true, g_dead.fields = g_follow.fields;
    g_dead.saidFree = true, g_dead.at = NowSec();
    g_dead.loot.clear(), g_dead.banked = 0, g_dead.lootStage = ~0u;
    OwedAnew();
    LOG("your friend is in a run (seed %d, stage %d-%d): %s (L1)", g_follow.seed, g_follow.from.biome, g_follow.from.stage,
        fresh ? "it has just started, you may join it" : "you may join it from the next level on");
    return true;
}

// The run you came upon, made here
static bool BackBuild(StagePos at) {
    std::vector<RunField> fields = g_dead.fields;
    std::string scene;
    const int need = BackScreen();
    int32_t cost = 0;
    for (auto& rf : fields) {
        if (rf.nameHash == kSceneField) scene = rf.ref;
        if (need >= 0 && rf.nameHash == Fnv("loadout") && rf.kind == RF_REF) rf.ref = g_backClass.pick[need].ref, cost = g_backClass.pick[need].cost;
        if (rf.nameHash == kKeepField && rf.ref.size() == 2) g_runKeep.seed = g_dead.me.seed, g_runKeep.state = rf.ref[0] == '1', g_runKeep.health = rf.ref[1] == '1', g_runKeep.known = true;
    }
    Il2CppObject* config = scene.empty() ? nullptr : BuildRunConfig(fields);
    GcHandle keep = config ? il2cpp_gchandle_new(config, false) : 0;
    const bool ok = config && StartRunWithSeed(config, g_dead.me.seed) && LevelAt(g_here.run, at);
    if (keep) il2cpp_gchandle_free(keep);
    if (!ok) {
        LOG("your friend's run (seed %d, stage %d-%d) couldn't be made here (L1)", g_dead.me.seed, at.biome, at.stage);
        return false;
    }
    if (cost > 0) EcoChargeClass(cost, g_backClass.pick[need].name.c_str());
    if (need >= 0) LOG("you join the run with the class %s (L1)", g_backClass.pick[need].name.c_str());
    if (g_dead.run) il2cpp_gchandle_free(g_dead.run);
    g_dead.run = il2cpp_gchandle_new(g_here.run, false);
    g_dead.scene = scene, g_dead.join = false;
    return true;
}

// On the way in, until you stand there
static void BackArrives(const Place& p, const FallenAll& f) {
    if (p.loading) { g_dead.going = 2; return; }
    if (g_dead.going == 1 || !p.fac || p.seed != g_dead.me.seed) {
        if (NowSec() - g_dead.fetchedAt < 3.0) return;
        if (g_dead.going == 2 && p.board) return;
        LOG("the way into the run didn't work: you wait again (L1)");
        g_dead.going = 0, g_dead.gear = g_dead.asked = false;
        return;
    }
    const int how = FallenArrive(f.v, f.n, p.seed, PackStage(p.stage));
    if (how == ARR_STAY || g_hubScene.empty()) {
        LOG("you're in the run again, stage %d-%d, and not alone (L1)", p.stage.biome, p.stage.stage);
        g_dead.owed = false;
        g_dead.late = IsHost(), g_dead.lateStage = PackStage(p.stage);
        g_startingRun = false;
        return DeadForget();
    }
    if (p.state == 0) return;  // still being built: never out of that
    LOG(how == ARR_AGAIN ? "your friend left this level as you came: back to the Hub, you go in at the next one (L1)" : "nobody is left in this run: back to the Hub (L1)");
    g_dead.going = 0, g_dead.gear = false;
    g_dead.asked = how == ARR_AGAIN;
    g_follow = Follow();
    g_quietHub = true, g_followHold = NowSec() + 1.0;
    LoadScene(g_hubScene, 0, false);
}

// Another role, or none: nothing of the lobby before counts
static bool InMainMenu(uint32_t scene);
static void RunNewRole() {
    if (IsHost() && !g_dead.loot.empty() && !InMainMenu(ActiveSceneHash())) BankLoot(g_dead.loot, "the lobby is closed");
    DeadForget();
    g_dead = DeadState();
    g_deadPay.clear();
    g_backClass.pick[0] = g_backClass.pick[1] = {};
    g_lootTold = {};
    for (int i = 0; i < kMaxPlayers; i++) {
        g_friendDownOf[i] = {}, g_friendLateOf[i] = {}, g_tellRunOf[i] = {};
        g_peerAtOf[i] = g_peerWasOf[i] = PeerPlace();
        g_peerFreshOf[i] = false;
    }
    g_sideRun = false;
}

static void DeadGone() {  // each frame: what's to be paid; the friend is gone for good, and their list never came
    PayDeadOrders();
    if (!g_dead.loot.empty() && (!PeerLive() || !GroupSession() || !g_dead.me.down)) BankLoot(g_dead.loot, "your friend can't tell what came after");
}
