// crowdlevel.inc: more enemies and more loot, the more of you play
// Every game makes the level itself, from the same seed
static const float kMoreFoes[kMaxPlayers + 1] = {1, 1, 1.3f, 1.6f, 2};
static const float kMoreLoot[kMaxPlayers + 1] = {1, 1, 1.25f, 1.5f, 1.75f};
static const int kMoreFoesMost = 24;       // a level: each one costs time in every picture
static const float kFoeApart = 1.0f;       // m, between two of them
struct NavHit { Vec3 at, normal; float dist; int32_t mask, hit; };
static struct {
    bool tried = false, foes = false, loot = false, beside = false;
    Il2CppClass* Foe = nullptr;
    Il2CppObject* spotType = nullptr;
    size_t offList = 0, offProfile = 0, offSpot = 0, offMade = 0, offOnStart = 0, offLeft = 0, offItems = 0, offSize = 0;
    const MethodInfo *ctor = nullptr, *spawn = nullptr, *sample = nullptr, *ray = nullptr, *inTree = nullptr, *add = nullptr;
} ML;
static struct {
    Pin level;           // the one that's being made
    float owed = 0;      // enemies still to come: what a room had no place for, a later one gets
    int n = 1, own = 0, more = 0, free = 0;
} g_ml;

static void SwitchRead(const char* key, bool* read, bool* on);  // names.inc
static void SwitchKeep(const char* key, const char* says, const char* what, bool on);

static void ResolveMore() {
    if (ML.tried) return;
    ML.tried = true;
    Il2CppClass *Level = FindClass("Footlong.PCG", "GeneratedLevel"), *Spot = FindClass("Footlong", "SosigSpawner"), *Budget = FindClass("Footlong.ProcGen", "LootBudget"),
                *Nav = FindClass("UnityEngine.AI", "NavMesh");
    ML.Foe = FindClass("Footlong.ProcGen", "FacilitySosig");
    ML.spotType = TypeObj(Spot);
    if (Level) ML.offList = FieldOff(Level, "sosigs");
    if (Spot) ML.offOnStart = FieldOff(Spot, "spawnOnStart");
    if (Budget) ML.offLeft = FieldOff(Budget, "RemainingBudget");
    if (ML.Foe) {
        ML.offProfile = FieldOff(ML.Foe, "profile"), ML.offSpot = FieldOff(ML.Foe, "spawner"), ML.offMade = FieldOff(ML.Foe, "activeSosig");
        ML.ctor = FindMethod(ML.Foe, ".ctor", 2), ML.spawn = FindMethod(ML.Foe, "Spawn", 0);
    }
    ML.sample = FindMethod(Nav, "SamplePosition", 4), ML.ray = FindMethod(Nav, "Raycast", 4);
    ML.inTree = FindMethod(U.GameObject, "get_activeInHierarchy", 0);
    ML.loot = ML.offLeft;
    ML.foes = ML.spotType && ML.offList && ML.offOnStart && ML.offProfile && ML.offSpot && ML.offMade && ML.ctor && ML.spawn && ML.inTree;
    ML.beside = ML.sample && ML.ray;
    LOG("levels for more players: enemies %s%s, loot %s", ML.foes ? "available" : "missing", ML.foes && !ML.beside ? " (only on free spots)" : "", ML.loot ? "available" : "missing");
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
static bool NavSample(Vec3 p, float within, Vec3* at) {
    NavHit h = {};
    if (!((bool (*)(Vec3, NavHit*, float, int32_t, const MethodInfo*))MethodPtr(ML.sample))(p, &h, within, -1, ML.sample)) return false;
    *at = h.at;
    return true;
}
static bool NavStraight(Vec3 a, Vec3 b, Vec3* at) {  // no wall and no edge between, and ground there
    NavHit h = {};
    if (((bool (*)(Vec3, Vec3, NavHit*, int32_t, const MethodInfo*))MethodPtr(ML.ray))(a, b, &h, -1, ML.ray)) return false;
    return NavSample(b, 0.6f, at) && hypotf(at->x - b.x, at->z - b.z) < 0.1f;
}
static float FoeGap(Vec3 a, Vec3 b) { return fabsf(a.y - b.y) > 1.5f ? 1e9f : hypotf(a.x - b.x, a.z - b.z); }
// A place beside `by` where nobody of the room stands
static bool FoeBeside(Vec3 by, uint32_t turn, const std::vector<Vec3>& taken, Vec3* at) {
    Vec3 from;
    if (!ML.beside || !NavSample(by, 1.0f, &from)) return false;
    for (float r : {1.3f, 1.9f, 2.5f})
        for (int k = 0; k < 8; k++) {
            const float w = ((turn + k * 3) % 8) * (float)M_PI / 4;
            Vec3 p;
            if (!NavStraight(from, {from.x + r * cosf(w), from.y, from.z + r * sinf(w)}, &p) || fabsf(p.y - from.y) > 0.6f) continue;
            bool free = true;
            for (const Vec3& t : taken) free &= FoeGap(t, p) >= kFoeApart;
            if (free) return *at = {p.x, p.y + by.y - from.y, p.z}, true;
        }
    return false;
}
static bool MoreFoe(Il2CppObject* list, Il2CppObject* profile, Il2CppObject* spot) {  // as the game makes one
    if (!ML.add) ML.add = FindMethod(il2cpp_object_get_class(list), "Add", 1);
    Il2CppObject* f = il2cpp_object_new(ML.Foe);
    void *a[2] = {profile, spot}, *b[1] = {f};
    if (!ML.add || !f || !SafeCall(ML.ctor, f, a, "one more enemy")) return false;
    SafeInvoke(ML.spawn, f, nullptr, "one more enemy");
    return UAlive(At<Il2CppObject*>(f, ML.offMade)) && SafeCall(ML.add, list, b, "one more enemy");
}
static void MoreFoes(Il2CppObject* room, Il2CppObject* level, int before, int32_t seed) {
    Il2CppObject* list = At<Il2CppObject*>(level, ML.offList);
    int n = 0;
    void* all = ManagedList(list, &n);
    if (n <= before) return;
    struct Own { Il2CppObject *profile, *spot; Vec3 at; };
    std::vector<Own> own;  // all of this happens within one call: nothing is kept
    std::vector<Vec3> taken;
    for (int i = before; i < n; i++) {
        Il2CppObject* f = (Il2CppObject*)ArrayAt(all, i);
        Il2CppObject *p = f ? At<Il2CppObject*>(f, ML.offProfile) : nullptr, *s = f ? At<Il2CppObject*>(f, ML.offSpot) : nullptr;
        if (!UAlive(p) || !UAlive(s)) continue;
        const Pose at = ReadPose(CallObj0(H.mCompTransform, s));
        own.push_back({p, s, {at.px, at.py, at.pz}});
        taken.push_back(own.back().at);
    }
    g_ml.own += n - before;
    g_ml.owed += (n - before) * (kMoreFoes[g_ml.n] - 1);
    if (own.empty()) return;
    std::vector<Il2CppObject*> spots;
    void* arr = GetComponentsDeep(room, ML.spotType);
    for (size_t i = 0; arr && i < il2cpp_array_length(arr); i++) {
        Il2CppObject* s = (Il2CppObject*)ArrayAt(arr, i);
        if (!UAlive(s) || At<uint8_t>(s, ML.offOnStart)) continue;
        Il2CppObject* go = CallObj0(H.mCompGameObject, s);
        if (!UAlive(go) || !((bool (*)(Il2CppObject*, const MethodInfo*))MethodPtr(ML.inTree))(go, ML.inTree)) continue;
        bool used = false;
        for (auto& o : own) used |= o.spot == s;
        if (!used) spots.push_back(s);
    }
    uint32_t dice = (uint32_t)seed * 2654435761u ^ 0x9e3779b9u;
    auto roll = [&](size_t of) { dice ^= dice << 13, dice ^= dice >> 17, dice ^= dice << 5; return (size_t)(dice % of); };
    const size_t most = own.size() * 2;  // never a crowd in one room because others had no place
    for (size_t made = 0; g_ml.owed >= 1 && g_ml.more < kMoreFoesMost && made < most; made++) {
        const Own who = own[roll(own.size())];
        if (!spots.empty()) {
            const size_t k = roll(spots.size());
            Il2CppObject* s = spots[k];
            spots.erase(spots.begin() + (long)k);
            const Pose at = ReadPose(CallObj0(H.mCompTransform, s));
            bool near = false;
            for (const Vec3& t : taken) near |= FoeGap(t, {at.px, at.py, at.pz}) < 0.5f;
            if (near || !MoreFoe(list, who.profile, s)) continue;
            taken.push_back({at.px, at.py, at.pz});
            g_ml.free++;
        } else {
            Vec3 to;
            bool ok = false;
            const Own* by = nullptr;
            const size_t first = roll(own.size()), turn = roll(8);
            for (size_t k = 0; k < own.size() && !ok; k++) by = &own[(first + k) % own.size()], ok = FoeBeside(by->at, (uint32_t)turn, taken, &to);
            if (!ok) return;  // no room here: what's owed comes in a later one
            Il2CppObject* tr = CallObj0(H.mCompTransform, by->spot);
            const Pose was = ReadPose(tr);
            const Quat q = {was.qx, was.qy, was.qz, was.qw};
            SetPosRot(tr, to, q);
            ok = MoreFoe(list, who.profile, by->spot);
            SetPosRot(tr, {was.px, was.py, was.pz}, q);
            if (!ok) return;
            taken.push_back(to);
        }
        g_ml.owed -= 1, g_ml.more++;
    }
}

using EncounterFn = void (*)(Il2CppObject*, Il2CppObject*, Il2CppObject*, int32_t, const MethodInfo*);
static EncounterFn orig_Encounter = nullptr;
static void MoreLevel(Il2CppObject* level) {
    if (g_ml.level == level) return;
    ResolveMore();
    g_ml.level = level;
    g_ml.owed = 0.5f, g_ml.own = g_ml.more = g_ml.free = 0;  // rounded, not cut off
    g_ml.n = MoreFor();
}
static void hk_Encounter(Il2CppObject* encounter, Il2CppObject* room, Il2CppObject* level, int32_t seed, const MethodInfo* mi) {
    static const bool off = TEST_SWITCH("MOREFOES_OFF") || TEST_SWITCH("MORELEVEL_OFF");
    if (off || !level) return orig_Encounter(encounter, room, level, seed, mi);
    MoreLevel(level);
    int before = 0;
    if (ML.foes) ManagedList(At<Il2CppObject*>(level, ML.offList), &before);
    orig_Encounter(encounter, room, level, seed, mi);
    if (ML.foes && g_ml.n > 1 && UAlive(room)) MoreFoes(room, level, before, seed);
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
        if (g_ml.n > 1) LOG("22: this level is for %d: %d more enemies beside the %d in its rooms (%d on free spots), loot for %d instead of %d", g_ml.n, g_ml.more, g_ml.own, g_ml.free, is, was);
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
    SwitchKeep("more_with_more", "# more_with_more: 1 = levels have more enemies and loot the more of you play (the host's counts), 0 = always as for one\n", "more enemies and loot with more players", on);
}
