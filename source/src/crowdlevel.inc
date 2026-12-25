// crowdlevel.inc: levels for several players
// Each has a place it came from, and it's kept who has met it (been near it while it lived)
static const float kMoreLoot[kMaxPlayers + 1] = {1, 1, 1.25f, 1.5f, 1.75f};
static struct {
    bool tried = false, foes = false, loot = false;
    size_t offList = 0, offMade = 0, offLeft = 0, offItems = 0, offSize = 0;
    const MethodInfo* spawn = nullptr;
} ML;
static struct {
    Pin level;  // the one that was made last
    int n = 1;
} g_ml;

static void SwitchRead(const char* key, bool* read, bool* on);  // names.inc
static void SwitchKeep(const char* key, const char* says, const char* what, bool on);

static void ResolveMore() {
    if (ML.tried) return;
    ML.tried = true;
    Il2CppClass *Level = FindClass("Footlong.PCG", "GeneratedLevel"), *Budget = FindClass("Footlong.ProcGen", "LootBudget"), *Foe = FindClass("Footlong.ProcGen", "FacilitySosig");
    if (Level) ML.offList = FieldOff(Level, "sosigs");
    if (Budget) ML.offLeft = FieldOff(Budget, "RemainingBudget");
    if (Foe) ML.offMade = FieldOff(Foe, "activeSosig"), ML.spawn = FindMethod(Foe, "Spawn", 0);
    ML.loot = ML.offLeft;
    ML.foes = ML.offList && ML.offMade && ML.spawn;
    LOG("levels for more players: enemies for whoever goes alone %s, loot %s", ML.foes ? "available" : "missing", ML.loot ? "available" : "missing");
}

// For how many is the level that's being made here? 1: the game's own
static int MoreFor() {
    if (!R.mGetRun || !R.mLoading || g_sideRun) return 1;
    const Place p = ReadPlace();
    if (!p.run) return 1;
    const int n = LevelForSay(p.seed, p.stage);
    if (LevelFor* l = LevelForFind(p.seed, PackStage(p.stage))) l->made = true;
    return std::max(1, n);
}
static void* ManagedList(Il2CppObject* list, int* n) {
    if (list && !ML.offItems) ML.offItems = FieldOff(il2cpp_object_get_class(list), "_items"), ML.offSize = FieldOff(il2cpp_object_get_class(list), "_size");
    void* a = list && ML.offItems && ML.offSize ? (void*)RefAt(list, ML.offItems) : nullptr;
    *n = a ? std::min(At<int32_t>(list, ML.offSize), (int32_t)il2cpp_array_length(a)) : 0;
    return a;
}

// ==== the enemies: the rules, without the game ====
struct FoeHome {
    Pin entry;            // the level's own FacilitySosig
    Vec3 at = {};         // where it came from
    uint8_t met = 0;      // who has been near one of it while it lived (a bit per player)
    uint8_t back = 0;     // how often it came back
    double diedAt = 0;    // 0: it lives
};
struct FoeWalker { int number; Vec3 head; };
static const float kFoeMet = 18, kFoeAhead = 40, kFoeAround = 45, kFoeClose = 16;
static const double kFoeRest = 20;  // s, it stays dead at least
static float FoeFar(Vec3 a, Vec3 b) { return sqrtf(Dist2(a, b)); }
static void FoeLooked(FoeHome& h, bool lives, Vec3 now_, const std::vector<FoeWalker>& who, double now) {
    if (!lives) return void(h.diedAt = h.diedAt > 0 ? h.diedAt : now);
    h.diedAt = 0;
    for (const FoeWalker& w : who)
        if (FoeFar(w.head, now_) < kFoeMet) h.met |= (uint8_t)(1 << w.number);
}
// The one that's to come back now, or -1. seen(place): could any of them see it appear?
template <class Seen> static int FoeDue(const std::vector<FoeHome>& all, const std::vector<FoeWalker>& who, double now, Seen seen) {
    for (size_t i = 0; i < all.size(); i++) {
        const FoeHome& h = all[i];
        if (!(h.diedAt > 0) || now - h.diedAt < kFoeRest || h.back >= kMaxPlayers - 1) continue;
        bool wanted = false, no = false;
        for (const FoeWalker& w : who) {
            const float far = FoeFar(w.head, h.at);
            const bool met = h.met >> w.number & 1;
            no |= far < kFoeClose || (met && far < kFoeAround);
            wanted |= !met && far < kFoeAhead;
        }
        if (wanted && !no && !seen(h.at)) return (int)i;
    }
    return -1;
}

// ==== and the game's side ====
static std::vector<FoeHome> g_homes;
static Pin g_homesOf;
static void HomesForget() {
    for (FoeHome& h : g_homes) h.entry = nullptr;
    g_homes.clear();
    g_homesOf = nullptr;
}
static void HomesRead() {  // once a level, when it's up and running (the patrols come after the loot in some)
    HomesForget();
    g_homesOf = g_ml.level;
    int n = 0;
    void* all = ManagedList(At<Il2CppObject*>(g_ml.level, ML.offList), &n);
    for (int i = 0; i < n && g_homes.size() < 200; i++) {
        Il2CppObject* f = (Il2CppObject*)ArrayAt(all, i);
        Il2CppObject* s = f ? At<Il2CppObject*>(f, ML.offMade) : nullptr;
        FoeHome h;
        if (!UAlive(s) || !EnemyCorePos(s, &h.at)) continue;
        h.entry = f;
        g_homes.push_back(h);
    }
    LOG("22: this level began with %d enemies of its own that can come back for whoever never met them (%d in its list)", (int)g_homes.size(), n);
}
static bool FoeInSight(const std::vector<FoeWalker>& who, Vec3 at) {
    if (!g_mSphereCast || !g_bodyMask) return true;  // can't be told: rather none
    for (const FoeWalker& w : who) {
        const Vec3 to = VAdd(at, w.head, -1.f);
        const float len = sqrtf(VDot(to, to));
        alignas(8) char hit[96] = {};  // RaycastHit
        if (len < 70 && !((bool (*)(Vec3, float, Vec3, void*, float, int, int, const MethodInfo*))MethodPtr(g_mSphereCast))(w.head, 0.03f, VNorm(to), hit, len, g_bodyMask, 1 /* ignore triggers */, g_mSphereCast)) return true;
    }
    return false;
}
static void RefillFrame(double now) {
    static double last = 0, made = 0;
    if (now - last < 0.25) return;
    last = now;
    const bool here = ML.foes && g_ml.level && g_here.fac && g_here.state == 1 && g_levelSettled > 0 && !g_levelLeaving;
    if (!here) return g_homes.empty() ? void() : HomesForget();
    if (g_homesOf != g_ml.level) {
        if (now - g_levelSettled > 2) HomesRead();
        return;
    }
    if (TEST_SWITCH("REFILL_OFF") || TEST_SWITCH("MORELEVEL_OFF") || g_homes.empty()) return;
    std::vector<FoeWalker> who;
    if (UAlive(g_netPlayer) && !PlayerDead(g_netPlayer)) who.push_back({MyNumber(), g_myHeadPos});
    EachFriend([&] {
        if (PeerLive() && g_remote.sceneHash == g_myScene && !FriendDownHere()) who.push_back({TheirNumber(), {g_remote.head.px, g_remote.head.py, g_remote.head.pz}});
    });
    for (FoeHome& h : g_homes) {
        Il2CppObject* s = At<Il2CppObject*>(h.entry, ML.offMade);
        EnemyInfo* e = UAlive(s) ? EnemyBySosig(s) : nullptr;
        Vec3 at;
        const bool lives = e && !EnemyIsDead(*e) && EnemyCorePos(s, &at);
        if (!lives && UAlive(s) && !e) continue;  // made a moment ago: not known here yet
        FoeLooked(h, lives, at, who, now);
    }
    if (!Leads() || MorePlain() || who.size() < 2 || now - made < 1.5) return;  // one at a time: each costs a few ms
    const int i = FoeDue(g_homes, who, now, [&](Vec3 at) { return FoeInSight(who, at); });
    if (i < 0) return;
    FoeHome& h = g_homes[(size_t)i];
    made = now;
    h.back++;
    const double dead = now - h.diedAt;
    SafeInvoke(ML.spawn, h.entry, nullptr, "an enemy for whoever never met it");
    const bool ok = UAlive(At<Il2CppObject*>(h.entry, ML.offMade));
    if (ok) h.diedAt = 0;
    static int logs = 0;
    if (LogMore(logs, 40)) LOG("22: enemy %d of the level %s: somebody comes along who never met it (met by %x, dead before for %.0f s)", i, ok ? "is back at its place" : "can't be made again", h.met, dead);
}

static void MoreLevel(Il2CppObject* level) {
    if (g_ml.level == level) return;
    ResolveMore();
    g_ml.level = level;
    g_ml.n = MoreFor();
}
using LootFn = Il2CppObject* (*)(Il2CppObject*, Il2CppObject*, Il2CppObject*, Il2CppObject*, int32_t, const MethodInfo*);
static LootFn orig_LootSpawn = nullptr;
static Il2CppObject* hk_LootSpawn(Il2CppObject* self, Il2CppObject* level, Il2CppObject* table, Il2CppObject* budget, int32_t seed, const MethodInfo* mi) {
    static const bool off = TEST_SWITCH("MORELOOT_OFF") || TEST_SWITCH("MORELEVEL_OFF");
    if (level && budget && !TEST_SWITCH("MORELEVEL_OFF")) {
        MoreLevel(level);
        int was = 0, is = 0;
        if (ML.loot && !off && g_ml.n > 1) {
            int32_t* left = (int32_t*)((char*)budget + ML.offLeft);
            was = *left;
            if (was > 0 && was < 10000000) *left = (int32_t)(was * kMoreLoot[g_ml.n]);
            is = *left;
        }
        if (g_ml.n > 1) LOG("22: this level is for %d: loot for %d instead of %d", g_ml.n, is, was);
    }
    return orig_LootSpawn(self, level, table, budget, seed, mi);
}
static void MoreFrame() {  // the host's switch, remembered (names.inc)
    if (IsHost()) SwitchRead("more_with_more", &g_moreRead, &g_moreShown), g_plainLevels = !g_moreShown;
}
static bool MoreThere() { return !TEST_SWITCH("MORELEVEL_OFF"); }
static void MoreShow(bool on) {
    MoreFrame();
    if (g_moreShown == on) return;
    g_moreShown = on, g_plainLevels = !on;
    SwitchKeep("more_with_more", "# more_with_more: 1 = more loot the more of you play, and enemies come back for whoever goes alone and never met them (the host's counts), 0 = always as for one\n", "more enemies and loot with more players", on);
}
