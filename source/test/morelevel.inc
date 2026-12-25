// Part of "units" (ONLY=morelevel): levels for several players (crowdlevel.inc, 22; checks 3018 to 3026, 3269 to 3276)
static FClass kFoeList{"List`1"}, kGenF{"GeneratedLevel"}, kFoeF{"FacilitySosig"};
enum { F_MADE = 0x28, F_LEVEL_LIST = 0x20, F_LEFT = 0x18, F_BASE = 0x1c };
static struct { int left = 0, base = 0; } g_more;
static Il2CppObject* OwnLoot(Il2CppObject*, Il2CppObject*, Il2CppObject*, Il2CppObject* b, int32_t, const MethodInfo*) { g_more.left = FLD((FObj*)b, F_LEFT, int); g_more.base = FLD((FObj*)b, F_BASE, int); return nullptr; }
// Two or three players walk through a level of 24 enemies in a row, 20 m apart, and kill what they meet: how many does each meet?
struct Walk { double from, speed; float x, z = 0; };
static std::vector<int> WalkLevel(std::vector<Walk> who, bool refill, int* most, bool* shown) {
    std::vector<FoeHome> all(24); std::vector<bool> lives(24, true); std::vector<int> met(who.size()); *most = 0; *shown = false;
    for (size_t i = 0; i < all.size(); i++) all[i].at = {i * 20.f, 0, 0};
    for (double t = 1; t < 900; t += 0.25) {
        std::vector<FoeWalker> w;
        for (size_t k = 0; k < who.size(); k++) { if (t > who[k].from && who[k].x < 480) who[k].x += (float)(who[k].speed * 0.25); w.push_back({(int)k, {who[k].x, 0, who[k].z}}); }
        for (size_t i = 0; i < all.size(); i++) {
            const bool was = lives[i]; bool by = false;
            for (auto& p : w) by |= FoeFar(p.head, all[i].at) < 8;
            FoeLooked(all[i], lives[i], all[i].at, w, t);
            if (was && by) { lives[i] = false; for (size_t k = 0; k < w.size(); k++) met[k] += FoeFar(w[k].head, all[i].at) < kFoeMet; }
        }
        const int k = refill ? FoeDue(all, w, t, [](Vec3) { return false; }) : -1;
        if (k >= 0) { for (auto& p : w) *shown |= FoeFar(p.head, all[(size_t)k].at) < kFoeClose; lives[(size_t)k] = true; all[(size_t)k].back++; all[(size_t)k].diedAt = 0; }
        int n = 0; for (bool l : lives) n += l; *most = std::max(*most, n);
    }
    return met;
}
static void MoreLevelTest(const std::function<void(bool, const char*)>& check) {
    auto invWas = il2cpp_runtime_invoke; auto hWas = H; auto rWas = R; auto uWas = U; auto parentWas = il2cpp_class_get_parent; const auto modeWas = g_cfg.mode; const uint8_t inWas = g_inLobby; const uint32_t sesWas = g_evOf[1].peerSession; const int numWas = g_myNumber; auto forWas = g_levelFor;
    ML = {}; ML.tried = ML.foes = ML.loot = true; ML.offList = F_LEVEL_LIST; ML.offMade = F_MADE; ML.offLeft = F_LEFT; ML.offItems = 0x10; ML.offSize = 0x18;
    static FObj *run, *cfg; run = New(&kObj); cfg = New(&kObj); static bool loading = true;
    R.mGetRun = MI(+[](const MethodInfo*) { return (Il2CppObject*)run; }); R.mLoading = MI(+[](const MethodInfo*) { return loading; }); R.Facility = nullptr; R.offConfig = 0x20; R.offSeed = 0x28; R.offStage = 0x2c; R.offMulti = 0x18; R.offSingle = 0; FLD(run, 0x20, FObj*) = cfg; FLD(run, 0x28, int) = 77;
    auto orL = orig_LootSpawn; orig_LootSpawn = OwnLoot;
    auto make = [&](int players, int me) {
        g_cfg.mode = me ? Config::JOIN : Config::HOST; g_myNumber = me ? me : 0; g_inLobby = 0; for (int s = 1; s < kMaxPlayers; s++) if (s < players) g_inLobby |= 1 << s;
        g_evOf[1].peerSession = players > 1 ? 9 : 0; g_levelFor.clear(); g_ml.level = nullptr;
        FObj *level = New(&kGenF), *b = New(&kObj); FLD(b, F_LEFT, int) = 20000; FLD(b, F_BASE, int) = 3200; hk_LootSpawn(nullptr, (Il2CppObject*)level, nullptr, (Il2CppObject*)b, 5, nullptr); return g_more.left; };
    const bool noLoot = getenv("MORELOOT_OFF") || getenv("MORELEVEL_OFF"); int left[5] = {}; bool eq = true;
    for (int p = 1; p <= 4; p++) { left[p] = make(p, 0); for (int me = 1; me < p; me++) eq &= make(p, me) == left[p]; }
    check(left[1] == 20000 && eq, "3013: alone: the level is the game's own; with more, every game makes the same");
    check(noLoot ? left[4] == 20000 : left[2] == 25000 && left[3] == 30000 && left[4] == 35000 && g_more.base == 3200, "3018: more loot, not dearer loot");
    g_sideRun = true; check(make(3, 0) == 20000, "3022: a run of your own while the others play: for one"); g_sideRun = false;
    g_plainLevels = true; const int plain = make(3, 0); g_plainLevels = false; g_heardPlain = true; const int plain2 = make(3, 1); g_heardPlain = false; check(plain == 20000 && plain2 == 20000, "3023: the host has it off: as for one, in every game");
    {   // as many enemies as alone, whoever goes alone; the game's own number together
        int most = 0; bool shown = false; auto line = [&](std::vector<Walk> w, bool on) { auto m = WalkLevel(w, on, &most, &shown); printf("  met:"); for (int k : m) printf(" %d", k); printf(" of 24\n"); return m; };
        auto alone = line({{0, 2, -40}}, true); check(alone[0] == 24 && most <= 24, "3269: alone you meet each enemy of the level once, none comes back");
        auto both = line({{0, 2, -40}, {0, 2, -43}}, true); check(both[0] == 24 && both[1] == 24, "3270: together: the same 24, none comes back");
        auto late = line({{0, 2, -40}, {120, 2, -40}}, true); check(late[0] == 24 && late[1] >= 22 && most <= 24 && !shown, "3271: the second goes the same way two minutes behind: meets as many as alone, never more alive than at the start, and none appears close to anybody");
        auto old = line({{0, 2, -40}, {120, 2, -40}}, false); check(old[0] == 24 && old[1] == 0, "3272: (without it: an empty level for the second one)");
        auto three = line({{0, 2, -40}, {120, 2, -40}, {123, 2, -44}}, true); check(three[1] >= 22 && three[2] >= 22 && three[0] <= 26, "3273: one ahead, two together behind: those meet one lot between them");
        std::vector<FoeHome> one(1); one[0].diedAt = 1; std::vector<FoeWalker> w = {{0, {30, 0, 0}}, {1, {200, 0, 0}}}; one[0].met = 2;
        const bool due = FoeDue(one, w, 60, [](Vec3) { return false; }) == 0, unseen = FoeDue(one, w, 60, [](Vec3) { return true; }) < 0, rest = FoeDue(one, w, 15, [](Vec3) { return false; }) < 0; one[0].back = kMaxPlayers - 1;
        check(due && unseen && rest && FoeDue(one, w, 60, [](Vec3) { return false; }) < 0, "3274: not in anybody's sight, not at once, and not without end");
    }
    if (!getenv("MORELEVEL_OFF")) {   // whose word counts
        auto start = [&](int me, int in) { g_cfg.mode = me ? Config::JOIN : Config::HOST; g_myNumber = me; g_inLobby = in; g_evOf[1].peerSession = 9; g_levelFor.clear(); };
        const StagePos a{0, 1}; const uint32_t at = PackStage(a);
        start(1, 1 << 2); { Who w(2); LevelForHeard(5, at, 4, false); } const bool told = LevelForSay(5, a) == 4 && LevelForKnown(5, a) == 4 && !LevelForKnown(6, a);
        { Who w(SlotOf(0)); LevelForHeard(5, at, 3, false); } const bool host = LevelForSay(5, a) == 3; { Who w(2); LevelForHeard(5, at, 2, false); } check(told && host && LevelForSay(5, a) == 3, "3024: told for how many: that counts; of two words the lower player number's");
        start(0, 2); const int two = LevelForSay(5, a); g_inLobby = 6; const int still = LevelForSay(5, a), next = LevelForSay(5, {0, 2}); check(two == 2 && still == 2 && next == 3, "3025: somebody comes in the middle: this level stays, the next one is for three");
        start(1, 1); LevelForFind(5, at); LevelForSay(5, a); LevelForFind(5, at)->made = true; { Who w(SlotOf(0)); LevelForHeard(5, at, 4, false); } const bool kept = LevelForKnown(5, a) != 4; LevelForFind(5, at)->at -= 60; { Who w(SlotOf(0)); LevelForHeard(5, at, 4, true); } const bool anew = LevelForSay(5, a) == 4; LevelForNewRun(5); const bool fresh = LevelForKnown(5, a) == 4; LevelForFind(5, at)->at -= 60; LevelForNewRun(5);
        check(kept && anew && fresh && !LevelForKnown(5, a), "3026: a level that's made stays so; the same seed played again is counted anew"); }
    orig_LootSpawn = orL; ML = {}; g_ml.level = nullptr; il2cpp_runtime_invoke = invWas; H = hWas; R = rWas; U = uWas; il2cpp_class_get_parent = parentWas; g_cfg.mode = modeWas; g_inLobby = inWas; g_evOf[1].peerSession = sesWas; g_myNumber = numWas; g_levelFor = forWas;
}
