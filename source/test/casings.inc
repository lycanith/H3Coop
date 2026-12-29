// 3842-3847: CASINGSYNC_OFF
static void CasingTest(const std::function<void(bool, const char*)>& check) {
    static Vec3 lin, ang; static std::vector<std::pair<int, float>> touch; static std::vector<Vec3> set; static FObj* made; static float clock; static decltype(il2cpp_runtime_invoke) was; was = il2cpp_runtime_invoke;
    const auto fxWas = FX; const auto stWas = ST; const auto detWas = H.mRbDetect; const auto linWas = H.mRbLinVel, angWas = H.mRbAngVel; const auto modeWas = g_cfg.mode; g_net.clear(); g_net.reserve(8); g_casings.clear(); g_fxOut.clear(); g_fly.clear(); touch.clear(); set.clear(); made = nullptr; clock = 100;
    FX.casingOk = true; FX.roundType = (Il2CppObject*)&kRoundC; FX.offRoundData = O_ROUND_DATA; NA.roundType = (Il2CppObject*)&kRoundC; FX.mInstantiateRound = MI(3842); g_cfg.mode = Config::HOST; g_haveRemote = true; E.peerSession = 5;
    FX.mGetLin = MI(+[](Il2CppObject*, const MethodInfo*) { return lin; }); FX.mGetAng = MI(+[](Il2CppObject*, const MethodInfo*) { return ang; }); ST.mTime = MI(+[](const MethodInfo*) { return clock; });
    H.mRbDetect = MI(+[](Il2CppObject*, bool on, const MethodInfo*) { touch.push_back({on, clock}); }); H.mRbLinVel = MI(+[](Il2CppObject*, Vec3 v, const MethodInfo*) { set.push_back(v); }); H.mRbAngVel = MI(+[](Il2CppObject*, Vec3, const MethodInfo*) {});
    static auto hull = [](Vec3 p) { FObj* h = MakeItem("Item_Hull", p, 0); FObj* r = New(&kRoundC); r->go = h->go; FLD(r, O_ROUND_DATA, FObj*) = MkRound(true); h->go->comps.push_back(r); return r; };
    il2cpp_runtime_invoke = [](const MethodInfo* m, void* self, void** a, Il2CppObject** exc) -> Il2CppObject* {
        if (m == FX.mInstantiateRound) { *exc = nullptr; made = hull(*(Vec3*)a[1]); made->go->rot = *(Quat*)a[2]; return (Il2CppObject*)made; }
        return was(m, self, a, exc); };
    auto step = [&](float dt) { clock += dt; g_skew += dt; g_lastRecv = NowSec(); SendCasings(); };
    // your gun throws one out to its right
    FObj* gun = MakeItem("Item_Pistol", {800, 1, 0}, 0); g_net.emplace_back(); { NetItem& n = g_net.back(); n.id = 3842; n.mine = true; n.heldLocal = true; n.key = (Il2CppObject*)VrbOf(gun); n.init = true; }
    FObj* mine = hull({800.05f, 1.02f, 0.1f}); lin = {2, 1, 0}; ang = {0, 0, 30};
    DefEntry de = {}; de.defHash = DefHashCached((Il2CppObject*)FLD(FLD(mine, O_ROUND_DATA, FObj*), O_RD_DEF, FObj*)); de.def = (Il2CppObject*)FLD(FLD(mine, O_ROUND_DATA, FObj*), O_RD_DEF, FObj*); g_defs.push_back(de);
    g_casings.push_back({il2cpp_gchandle_new((Il2CppObject*)mine, false), 3842, 0, NowSec(), false}); if (CasingSync()) CasingMeasure(g_casings[0], (Il2CppObject*)mine);
    mine->go->pos = {800.1f, 1.04f, 0.1f}; gun->go->pos.y += 0.02f; for (int i = 0; i < 4; i++) step(0.011f);
    const size_t bytes = g_fxOut.empty() ? 0 : g_fxOut[0].data.size(); const std::string told = g_fxOut.empty() ? "" : g_fxOut[0].data; check(g_fxOut.size() == 1 && bytes <= 45, "3842: a casing out of your gun is told once, in fewer bytes than before (68)");
    // the same gun as the friend's copy: 5 cm further and turned by 90 degrees
    auto mineWas = g_casings; g_casings.clear(); g_net[0].mine = false; g_net[0].heldLocal = false; const Vec3 gunWas = gun->go->pos; const Quat rotWas = gun->go->rot; gun->go->pos = {800.05f, 1, 0}; gun->go->rot = {0, 0.70710678f, 0, 0.70710678f};
    { Rd r(told); r.u8(); DropFriendCasing(r); } const Vec3 p = made ? made->go->pos : Vec3{}, v = set.empty() ? Vec3{} : set.back();
    printf("  (%d bytes; at %.3f %.3f %.3f from the gun shown, off at %.2f %.2f %.2f)\n", (int)bytes, p.x - 800.05f, p.y - 1, p.z, v.x, v.y, v.z);
    check(made && fabsf(p.x - 800.05f - 0.1f) < 0.03f && fabsf(p.z + 0.05f) < 0.09f && fabsf(v.x) < 0.02f && fabsf(v.z + 2) < 0.02f && fabsf(v.y - 1) < 0.5f, "3843: your friend's casing comes out of their gun as it's shown here, the way it's turned here (68)");
    const bool off = touch.size() == 1 && !touch[0].first; for (int i = 0; i < 8; i++) step(0.011f * 0.25f); const bool still = touch.size() == 1; for (int i = 0; i < 16; i++) step(0.011f * 0.25f); const bool on = touch.size() == 2 && touch[1].first && touch[1].second - touch[0].second > 0.033f;
    check(off && still && on, "3844: ...it touches nothing for its first steps, by the game's clock, in slow motion too, then everything (68)");
    // it lies still over there, 30 cm from where it lies here
    auto theirs = g_casings; g_casings = mineWas; g_fxOut.clear(); mine->go->pos = {801, 0, 0.5f}; lin = {1, 0, 0}; for (int i = 0; i < 40; i++) step(0.02f); const bool flies = g_fxOut.empty(); lin = ang = {0, 0, 0}; for (int i = 0; i < 80; i++) step(0.02f);
    const std::string lies = g_fxOut.empty() ? "" : g_fxOut[0].data; check(flies && g_fxOut.size() == 1 && lies.size() == 23, "3845: once your casing lies still it's told where, once (68)");
    g_casings = theirs; if (made) made->go->pos = {801.3f, 0, 0.5f}; if (!lies.empty()) { Rd r(lies); r.u8(); FriendCasingLies(r); } float most = 0; Vec3 last = made ? made->go->pos : Vec3{}; for (int i = 0; i < 30; i++) { step(0.011f); if (made) most = fmaxf(most, fabsf(made->go->pos.x - last.x)), last = made->go->pos; }
    printf("  (it slid to %.3f %.3f, at most %.3f m a frame)\n", last.x, last.z, most); check(fabsf(last.x - 801) < 0.005f && fabsf(last.z - 0.5f) < 0.005f && most < 0.05f, "3846: ...and theirs slides there here: it lies in the same place for both of you (68)");
    if (made) made->go->pos = {801.3f, 0, 0.5f}; if (!lies.empty()) { std::string other = lies; other[1] ^= 0x40; Rd r(other); r.u8(); FriendCasingLies(r); } step(0.3f); check(made && fabsf(made->go->pos.x - 801.3f) < 0.001f, "3847: ...another casing's place moves nothing (68)");
    if (made) {   // 6020, 6021: it falls through the floor here (CASINGFLOOR_OFF)
        auto castWas = g_mSphereCast; auto maskWas = g_bodyMask; auto posWas = H.mRbSetPos; H.mRbSetPos = nullptr; g_bodyMask = 1; g_mSphereCast = MI(+[](Vec3 a, float, Vec3 d, void* h, float len, int, int, const MethodInfo*) { const float t = d.y < 0 ? a.y / -d.y : 1e9f; if (a.y < 0 || t > len) return false; float* f = (float*)h; f[3] = 0, f[4] = 1, f[5] = 0, f[7] = t; return true; });
        g_casings.clear(); FObj* h = hull({820, 1, 0}); g_casings.push_back({il2cpp_gchandle_new((Il2CppObject*)h, false), 0, 0, NowSec(), true, true}); Casing& c = g_casings[0]; float low = 1; lin = {0, -4, 0};
        for (int i = 0; i < 16; i++) { h->go->pos.y -= 0.09f; CasingLives(c, (Il2CppObject*)h, NowSec()); low = fminf(low, h->go->pos.y); }
        check(low > 0 && c.saved > 0, "6020: a friend's casing that goes through the floor here is held by it (68, CASINGFLOOR_OFF)");
        const int n = c.saved; h->go->pos = {820, 0.004f, 0}; c.last = h->go->pos; for (int i = 0; i < 20; i++) h->go->pos.x += 0.02f, CasingLives(c, (Il2CppObject*)h, NowSec()); check(c.saved == n && fabsf(h->go->pos.x - 820.4f) < 0.001f, "6021: ...one that rolls along it isn't touched (68)");
        g_casings.clear(); g_mSphereCast = castWas, g_bodyMask = maskWas, H.mRbSetPos = posWas; lin = {0, 0, 0}; }
    if (made) {   // 3860-3862: CASINGPICK_OFF
        g_casings.clear(); FObj *a = hull({810, 0, 0}), *b = hull({811, 0, 0}); const uint32_t def = DefHashCached((Il2CppObject*)FLD(FLD(a, O_ROUND_DATA, FObj*), O_RD_DEF, FObj*));
        for (FObj* h : {a, b}) { g_casings.push_back({il2cpp_gchandle_new((Il2CppObject*)h, false), 0, 0, NowSec(), true, true}); g_casings.back().no = h == a ? 7 : 8; g_casings.back().who = (uint8_t)g_who; }
        int by = -1; const uint16_t no = CasingNoOf((Il2CppObject*)b, &by); check(no == 8 && by == TheirNumber(), "3860: a casing you pick up is told by its thrower's number for it (68)");
        TakeCasing(def, {810.1f, 0, 0}, MyNumber(), 8); const bool kept = g_casings.size() == 2; TakeCasing(def, {810.1f, 0, 0}, by, 8);
        check(kept && g_casings.size() == 1 && il2cpp_gchandle_get_target(g_casings[0].h) == (Il2CppObject*)a, "3861: your friend picks up the further one of two alike: that one goes, not the one nearest to them (68)");
        TakeCasing(def, {810, 0, 0}, by, 99); check(g_casings.size() == 1, "3862: ...one that isn't here: none goes (68)");
    }
    il2cpp_runtime_invoke = was; FX = fxWas; ST = stWas; H.mRbDetect = detWas; H.mRbLinVel = linWas; H.mRbAngVel = angWas; g_cfg.mode = modeWas; g_casings.clear(); g_fxOut.clear(); g_net.clear(); g_defs.pop_back(); gun->go->pos = gunWas; gun->go->rot = rotWas; Kill(gun->go); Kill(mine->go); if (made) Kill(made->go);
}
