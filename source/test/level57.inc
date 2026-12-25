// ==== the bars in front of a vent (KnockOutBar, W1; VENTBARS_OFF) ====
// Part "level57" of units: what 0.57 repaired in the level (checks 3357 to 3369)
static struct { int hits = 0; float last = 0; } g_bar57;
static void BarsTest(const std::function<void(bool, const char*)>& check) {
    static FClass kBar{"KnockOutBar"}, kBarT{"KnockOutBar"}; static decltype(il2cpp_runtime_invoke) was; was = il2cpp_runtime_invoke;
    auto wWas = W; auto worldWas = g_w; auto thingsWas = g_things; auto findWas = H.mFindByType; const auto modeWas = g_cfg.mode; const bool haveWas = g_haveRemote; const auto sessWas = E.peerSession; const auto recvWas = g_lastRecv;
    static std::vector<FObj*> bars; bars.clear(); static bool asleep; asleep = false;
    for (int i = 0; i < 4; i++) { FObj* b = New(&kBar); b->go = New(&kGO); b->go->pos = {5 + i * 0.15f, 1, 5}; FLD(b, 0x30, float) = 25, FLD(b, 0x34, float) = 1; bars.push_back(b); }
    il2cpp_runtime_invoke = [](const MethodInfo* m, void* s, void** a, Il2CppObject** exc) -> Il2CppObject* {
        if (m != W.mBarHit) return was(m, s, a, exc);
        FObj* b = (FObj*)s; g_bar57.hits++, g_bar57.last = *(float*)a[0];  // KnockOutBar.TakeDamage
        if (FLD(b, 0x98, bool)) return nullptr;
        FLD(b, 0x94, float) += fmaxf(0, *(float*)a[0] - FLD(b, 0x34, float));
        if (FLD(b, 0x94, float) >= FLD(b, 0x30, float)) FLD(b, 0x98, bool) = true;
        return nullptr; };
    H.mFindByType = MI(+[](Il2CppObject* t, int inactive, int, const MethodInfo*) -> void* { return t == (Il2CppObject*)&kBarT && (inactive || !asleep) ? MkArray(bars) : MkArray({}); });
    const size_t at = offsetof(FObj, f) - 0x18;
    W.doorOk = W.propOk = W.nodeOk = W.laserOk = W.extrudeOk = false; W.barOk = true; W.barType = (Il2CppObject*)&kBarT; W.offBarDead = at + 0x98, W.offBarHealth = at + 0x30, W.offBarLeast = at + 0x34; W.mBarHit = MI(3357);
    g_things.clear(); g_w = {}; g_w.level = 57; g_w.scans = 1; g_cfg.mode = Config::HOST; E.peerSession = 5; g_haveRemote = true; g_lastRecv = NowSec(); E.outbox.clear();
    asleep = true; ScanWorld(11);
    check(g_things.size() == 4 && g_things[0].kind == WK_BAR && !g_things[0].flags, "3357: a vent's four bars are found, also while their room is out of sight (W1)");
    auto told = [&] { std::vector<Ev> v; for (auto& e : E.outbox) if (e.type == EV_WORLD && e.a == WK_BAR) v.push_back(e); return v; };
    ThingsFrame(NowSec()); const bool quiet = told().empty();
    FLD(bars[2], 0x98, bool) = true; ThingsFrame(NowSec()); ThingsFrame(NowSec());
    auto v = told();
    check(quiet && v.size() == 1 && v[0].b == 1 && fabsf(v[0].f[0] - 5.3f) < 0.01f, "3358: you knock one out: your friend is told which, once (W1)");
    // the same news in a game where all four are still in: that one falls, by the game's own way
    if (!v.empty()) { FLD(bars[2], 0x98, bool) = false; g_things[2].flags = 0; E.outbox.clear(); g_bar57.hits = 0; OnWorldEvent(v[0]); OnWorldEvent(v[0]); }
    ThingsFrame(NowSec());
    check(g_bar57.hits == 1 && FLD(bars[2], 0x98, bool) && !FLD(bars[1], 0x98, bool) && !FLD(bars[3], 0x98, bool), "3359: your friend knocked one out: that one is out here too, once, not the ones beside it (W1)");
    check(told().empty(), "3360: ...and isn't told back");
    // ten seconds later the game has taken it away; then somebody comes and asks
    bars[2]->cached = nullptr; ThingsFrame(NowSec()); E.outbox.clear();
    Ev ask = {}; ask.type = EV_WORLD; ask.a = WK_ASK; memcpy(&ask.f[3], &g_w.level, 4); OnWorldEvent(ask); v = told();
    check(v.size() == 1 && v[0].b == 1 && fabsf(v[0].f[0] - 5.3f) < 0.01f, "3361: whoever comes later is told of a bar that's gone already (W1)");
    E.outbox.clear(); il2cpp_runtime_invoke = was; H.mFindByType = findWas; W = wWas; g_w = worldWas; g_things = thingsWas; g_cfg.mode = modeWas; g_haveRemote = haveWas; E.peerSession = sessWas; g_lastRecv = recvWas;
}
static void Level57Test(const std::function<void(bool, const char*)>& check) { BarsTest(check); }
