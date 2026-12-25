// Part of "units" (ONLY=morelevel): more enemies and loot with more players (crowdlevel.inc, 22; checks 3013 to 3029)
static FClass kFoeF{"FacilitySosig"}, kSpotF{"SosigSpawner"}, kFoeList{"List`1"}, kProfF{"SosigProfile"}, kGenF{"GeneratedLevel"};
enum { F_PROF = 0x18, F_SPOT = 0x20, F_MADE = 0x28, F_LEVEL_LIST = 0x20, F_ONSTART = 0x20, F_LEFT = 0x18, F_BASE = 0x1c };
static struct { std::vector<FObj*> made; int spawned = 0; bool nav = true; int left = 0, base = 0; std::map<FObj*, Vec3> at; } g_more;
static void FoeAdd(void* list, FObj* f) { int n = *(int*)((char*)list + 0x18); std::vector<FObj*> v; for (int i = 0; i < n; i++) v.push_back((FObj*)ArrayAt(*(void**)((char*)list + 0x10), i)); v.push_back(f); *(void**)((char*)list + 0x10) = MkArray(v); *(int*)((char*)list + 0x18) = n + 1; }
static void FoeSpawn(FObj* f) { FObj* s = FLD(f, F_SPOT, FObj*); FLD(f, F_MADE, FObj*) = New(&kObj); g_more.at[f] = s->go->pos; g_more.spawned++; }
static void OwnEncounter(Il2CppObject* enc, Il2CppObject* room, Il2CppObject* level, int32_t, const MethodInfo*) {  // the first `ammo` spots of the room
    FObj *r = (FObj*)room; int k = ((FObj*)enc)->ammo;
    for (FObj* c : r->comps) if (k > 0 && c->go->active && !FLD(c, F_ONSTART, bool)) { FObj* f = New(&kFoeF); FLD(f, F_PROF, FObj*) = r->slide; FLD(f, F_SPOT, FObj*) = c; FoeSpawn(f); if (level) FoeAdd(FLD((FObj*)level, F_LEVEL_LIST, void*), f); k--; } }
static Il2CppObject* OwnLoot(Il2CppObject*, Il2CppObject*, Il2CppObject*, Il2CppObject* b, int32_t, const MethodInfo*) { g_more.left = FLD((FObj*)b, F_LEFT, int); g_more.base = FLD((FObj*)b, F_BASE, int); return nullptr; }
static void MoreLevelTest(const std::function<void(bool, const char*)>& check) {
    auto invWas = il2cpp_runtime_invoke; auto hWas = H; auto rWas = R; auto uWas = U; auto parentWas = il2cpp_class_get_parent; const auto modeWas = g_cfg.mode; const uint8_t inWas = g_inLobby; const uint32_t sesWas = g_evOf[1].peerSession; const int numWas = g_myNumber; auto forWas = g_levelFor;
    static const MethodInfo* orig; (void)orig; static decltype(il2cpp_runtime_invoke) was; was = invWas;
    il2cpp_class_get_parent = [](Il2CppClass* k) { return NonUnity(k) || k == (Il2CppClass*)&kFoeF ? (Il2CppClass*)nullptr : (Il2CppClass*)&kUnityObj; };
    ML = {}; ML.tried = ML.foes = ML.loot = ML.beside = true; ML.Foe = (Il2CppClass*)&kFoeF; ML.spotType = (Il2CppObject*)&kSpotF; ML.offList = F_LEVEL_LIST; ML.offProfile = F_PROF; ML.offSpot = F_SPOT; ML.offMade = F_MADE; ML.offOnStart = F_ONSTART; ML.offLeft = F_LEFT; ML.offItems = 0x10; ML.offSize = 0x18;
    ML.ctor = MI(3101); ML.spawn = MI(3102); ML.add = MI(3103); ML.inTree = MI(+[](Il2CppObject* g, const MethodInfo*) { return ((FObj*)g)->active; });
    // the ground: rooms are 20 m apart; a wall 3 m from each room's middle, to the right
    ML.sample = MI(+[](Vec3 p, NavHit* h, float, int32_t, const MethodInfo*) { h->at = {p.x, 0, p.z}; return g_more.nav; });
    ML.ray = MI(+[](Vec3 a, Vec3 b, NavHit* h, int32_t, const MethodInfo*) { h->at = b; const float wall = roundf(a.x / 20) * 20 + 3; return a.x < wall && b.x >= wall; });
    H.mCompTransform = MI(+[](Il2CppObject* c, const MethodInfo*) { return (Il2CppObject*)((FObj*)c)->go; }); H.mCompGameObject = H.mCompTransform;
    H.mGetComponentsInternal = MI(+[](Il2CppObject* g, Il2CppObject* t, bool, bool, bool, bool, void*, const MethodInfo*) -> void* { return t == ML.spotType ? MkArray(((FObj*)g)->comps) : MkArray({}); });
    U.mGetPosition = MI(+[](Il2CppObject* t, const MethodInfo*) { return ((FObj*)t)->pos; }); U.mGetRotation = MI(+[](Il2CppObject* t, const MethodInfo*) { return ((FObj*)t)->rot; });
    U.mSetPosRot = MI(+[](Il2CppObject* t, Vec3 p, Quat q, const MethodInfo*) { ((FObj*)t)->pos = p; ((FObj*)t)->rot = q; });
    il2cpp_runtime_invoke = [](const MethodInfo* m, void* s, void** a, Il2CppObject** exc) -> Il2CppObject* {
        if (m == ML.ctor) { FLD((FObj*)s, F_PROF, void*) = a[0]; FLD((FObj*)s, F_SPOT, void*) = a[1]; return nullptr; }
        if (m == ML.spawn) { FoeSpawn((FObj*)s); return nullptr; }
        if (m == ML.add) { FoeAdd(s, (FObj*)a[0]); return nullptr; }
        return was(m, s, a, exc); };
    static FObj *run, *cfg; run = New(&kObj); cfg = New(&kObj); static bool loading = true;
    R.mGetRun = MI(+[](const MethodInfo*) { return (Il2CppObject*)run; }); R.mLoading = MI(+[](const MethodInfo*) { return loading; }); R.Facility = nullptr; R.offConfig = 0x20; R.offSeed = 0x28; R.offStage = 0x2c; R.offMulti = 0x18; R.offSingle = 0; FLD(run, 0x20, FObj*) = cfg; FLD(run, 0x28, int) = 77;
    auto orE = orig_Encounter; auto orL = orig_LootSpawn; orig_Encounter = OwnEncounter; orig_LootSpawn = OwnLoot;
    struct Made { std::vector<Vec3> at; int own = 0, left = 0, base = 0; bool tidy = true, empty = true; };
    // rooms: how many spots, how many the game uses, and one spot that's switched off or starts by itself
    auto make = [&](int players, int me, int copies) {
        g_cfg.mode = me ? Config::JOIN : Config::HOST; g_myNumber = me ? me : 0; g_inLobby = 0; for (int s = 1; s < kMaxPlayers; s++) if (s < players) g_inLobby |= 1 << s;
        g_evOf[1].peerSession = players > 1 ? 9 : 0; g_levelFor.clear(); g_ml.level = nullptr;
        FObj* level = New(&kGenF); FLD(level, F_LEVEL_LIST, void*) = MkList({}); *(FClass**)FLD(level, F_LEVEL_LIST, void*) = &kFoeList; g_more = {}; g_more.nav = true; Made m;
        static const int kRoom[][2] = {{3, 3}, {4, 2}, {1, 1}, {2, 0}, {2, 2}, {6, 4}}; int x = 0;
        for (int c = 0; c < copies; c++) for (auto& r : kRoom) {
            FObj *room = New(&kGO), *enc = New(&kObj); room->slide = New(&kProfF); enc->ammo = r[1];
            for (int i = 0; i < r[0] + 2; i++) { FObj* s = New(&kSpotF); s->go = New(&kGO); s->go->pos = {x * 20.f - 2 + i * 1.5f, 0.1f, 0}; if (i == r[0]) s->go->active = false; if (i == r[0] + 1) FLD(s, F_ONSTART, bool) = true; room->comps.push_back(s); }
            std::vector<Vec3> spots; for (FObj* s : room->comps) spots.push_back(s->go->pos);
            const size_t before = g_more.at.size(); hk_Encounter((Il2CppObject*)enc, (Il2CppObject*)room, (Il2CppObject*)level, 1000 + x, nullptr); m.own += r[1];
            if (!r[1]) m.empty &= g_more.at.size() == before;
            for (size_t i = 0; i < spots.size(); i++) m.tidy &= Dist2(spots[i], room->comps[i]->go->pos) < 1e-9f;
            x++; }
        void* l = FLD(level, F_LEVEL_LIST, void*); const int n = *(int*)((char*)l + 0x18);
        for (int i = 0; i < n; i++) m.at.push_back(g_more.at[(FObj*)ArrayAt(*(void**)((char*)l + 0x10), i)]);
        m.tidy &= n == g_more.spawned;
        for (size_t i = 0; i < m.at.size(); i++) { const float mid = roundf(m.at[i].x / 20) * 20; if (fabsf(m.at[i].z) > 0.01f) m.tidy &= m.at[i].x < mid + 3; for (size_t k = 0; k < i; k++) m.tidy &= Dist2(m.at[i], m.at[k]) > 0.98f; }
        FObj* b = New(&kObj); FLD(b, F_LEFT, int) = 20000; FLD(b, F_BASE, int) = 3200; hk_LootSpawn(nullptr, (Il2CppObject*)level, nullptr, (Il2CppObject*)b, 5, nullptr); m.left = g_more.left, m.base = g_more.base;
        return m; };
    auto same = [](const Made& a, const Made& b) { if (a.at.size() != b.at.size() || a.left != b.left) return false; for (size_t i = 0; i < a.at.size(); i++) if (Dist2(a.at[i], b.at[i]) > 1e-9f) return false; return true; };
    const bool noFoes = getenv("MOREFOES_OFF") || getenv("MORELEVEL_OFF"), noLoot = getenv("MORELOOT_OFF") || getenv("MORELEVEL_OFF");
    Made one = make(1, 0, 1); check(one.at.size() == 12 && one.own == 12 && one.left == 20000 && one.tidy, "3013: alone: the level is the game's own");
    bool eq = true, tidy = true, empty = true; size_t count[5] = {}; int left[5] = {}, base = 0;
    for (int p = 2; p <= 4; p++) { Made h = make(p, 0, 1); count[p] = h.at.size(), left[p] = h.left, base = h.base; tidy &= h.tidy, empty &= h.empty; for (int me = 1; me < p; me++) eq &= same(h, make(p, me, 1)); }
    printf("  12 enemies of the game's own: %zu for two, %zu for three, %zu for four; loot %d, %d, %d\n", count[2], count[3], count[4], left[2], left[3], left[4]);
    check(noFoes ? count[4] == 12 : count[2] == 16 && count[3] == 19 && count[4] == 24, "3014: with two, three and four: a third, two thirds and as many again");
    check(eq, "3015: every game makes the same: the same ones in the same places");
    check(tidy, "3016: nobody in another one or behind a wall; the spots are back where they were, each is in the level's list once");
    check(empty, "3017: a room the game leaves empty stays empty");
    check(noLoot ? left[4] == 20000 : left[2] == 25000 && left[3] == 30000 && left[4] == 35000 && base == 3200, "3018: more loot, not dearer loot");
    Made big = make(4, 0, 6); check(noFoes ? big.at.size() == 72 : big.at.size() == 72 + 24 && big.tidy, "3019: a large level: no more than 24 beside its own");
    {   // no map to walk on: only the free spots
        g_more.nav = false; ML.beside = false; Made m = make(4, 0, 1); ML.beside = true; bool spots = true; for (auto& a : m.at) spots &= fabsf(a.z) < 0.01f; check(m.tidy && spots && (noFoes || (m.at.size() > 12 && m.at.size() <= 16)), "3020: no way to know what's beside them: only on free spots"); }
    {   // a room without a level (a sandbox's): as it was
        FObj *room = New(&kGO), *enc = New(&kObj); room->slide = New(&kProfF); enc->ammo = 1; FObj* s = New(&kSpotF); s->go = New(&kGO); room->comps.push_back(s); g_more = {}; hk_Encounter((Il2CppObject*)enc, (Il2CppObject*)room, nullptr, 1, nullptr); check(g_more.spawned == 1, "3021: a room outside a run: the game's own"); }
    g_sideRun = true; Made side = make(3, 0, 1); g_sideRun = false; check(side.at.size() == 12 && side.left == 20000, "3022: a run of your own while the others play: for one");
    g_plainLevels = true; Made plain = make(3, 0, 1); g_plainLevels = false; g_heardPlain = true; Made plain2 = make(3, 1, 1); g_heardPlain = false; check(plain.at.size() == 12 && same(plain, plain2), "3023: the host has it off: as for one, in every game");
    if (!getenv("MORELEVEL_OFF")) {   // whose word counts
        auto start = [&](int me, int in) { g_cfg.mode = me ? Config::JOIN : Config::HOST; g_myNumber = me; g_inLobby = in; g_evOf[1].peerSession = 9; g_levelFor.clear(); };
        const StagePos a{0, 1}; const uint32_t at = PackStage(a);
        start(1, 1 << 2); { Who w(2); LevelForHeard(5, at, 4, false); } const bool told = LevelForSay(5, a) == 4 && LevelForKnown(5, a) == 4 && !LevelForKnown(6, a);
        { Who w(SlotOf(0)); LevelForHeard(5, at, 3, false); } const bool host = LevelForSay(5, a) == 3; { Who w(2); LevelForHeard(5, at, 2, false); } check(told && host && LevelForSay(5, a) == 3, "3024: told for how many: that counts; of two words the lower player number's");
        start(0, 2); const int two = LevelForSay(5, a); g_inLobby = 6; const int still = LevelForSay(5, a), next = LevelForSay(5, {0, 2}); check(two == 2 && still == 2 && next == 3, "3025: somebody comes in the middle: this level stays, the next one is for three");
        start(1, 1); LevelForFind(5, at); LevelForSay(5, a); LevelForFind(5, at)->made = true; { Who w(SlotOf(0)); LevelForHeard(5, at, 4, false); } const bool kept = LevelForKnown(5, a) != 4; LevelForFind(5, at)->at -= 60; { Who w(SlotOf(0)); LevelForHeard(5, at, 4, true); } const bool anew = LevelForSay(5, a) == 4; LevelForNewRun(5); const bool fresh = LevelForKnown(5, a) == 4; LevelForFind(5, at)->at -= 60; LevelForNewRun(5);
        check(kept && anew && fresh && !LevelForKnown(5, a), "3026: a level that's made stays so; the same seed played again is counted anew"); }
    orig_Encounter = orE; orig_LootSpawn = orL; ML = {}; g_ml.level = nullptr; il2cpp_runtime_invoke = invWas; H = hWas; R = rWas; U = uWas; il2cpp_class_get_parent = parentWas; g_cfg.mode = modeWas; g_inLobby = inWas; g_evOf[1].peerSession = sesWas; g_myNumber = numWas; g_levelFor = forWas;
}
