// ==== whoever leaves the lobby ====
// Until then all of it went with them, also what was the host's
// It's done by those who stay, not by whoever leaves
static bool g_iLeave = false;   // it's you who's leaving
static bool g_atTitle = false;  // the main menu (pausemenu.inc)

static void LeaverForget() { g_leaver.on = false, g_leaver.wear.clear(); }
static void LeaverGoes() {  // g_who, before anything of theirs is forgotten
    LeaverForget();
    if (TEST_SWITCH("LEAVEDROP_OFF") || g_iLeave || g_atTitle || !g_haveRemote || !g_netLevel || g_remote.sceneHash != g_myScene) return;
    if (g_here.loading || AtScoreboard() || FriendDownHere()) return;  // the dead have dropped theirs
    g_leaver.on = true;
    g_leaver.at = g_smooth[0];
    if (!SanePose(&g_leaver.at)) g_leaver.at = g_remote.head;
    for (int i = 0; i < WEAR_SLOTS; i++) {
        const uint32_t h = g_haveRemoteItems ? g_remoteItems.wear[i] : 0;
        Il2CppObject* s = h > 1 && DA.mCosmetic ? SlotOf(g_netPlayer, i) : nullptr;
        if (UAlive(s) && !BoxedTrue(SafeInvoke(DA.mCosmetic, s, nullptr, "what kind of clothes"))) g_leaver.wear.push_back(h);  // as a death does
    }
    GhostBurst(nullptr);
    LOG("player %d left where you are: they burst, and what they carried falls there (143)", TheirNumber() + 1);
}
// What they had on them, not in a hand or pocket that's shared: made new. had: what's been kept already
static void LeaverClothes(const std::vector<uint32_t>& had) {
    if (!NA.mSpawnItem || !NA.vrbType) return;
    int made = 0;
    for (size_t i = 0; i < g_leaver.wear.size(); i++) {
        const uint32_t h = g_leaver.wear[i];
        Il2CppObject* def = std::find(had.begin(), had.end(), h) == had.end() ? FindItemDefQuiet(h) : nullptr;
        if (!UAlive(def)) continue;
        Vec3 p = {g_leaver.at.px, g_leaver.at.py - 0.15f - 0.2f * (float)i, g_leaver.at.pz};
        Quat q = {0, 0, 0, 1};
        void* a[3] = {def, &p, &q};
        Il2CppObject* go = SafeInvoke(NA.mSpawnItem, nullptr, a, "what somebody who left wore");
        Il2CppObject* v = UAlive(go) ? GetComponent(go, NA.vrbType) : nullptr;
        if (!UAlive(v)) continue;
        NetRegister(v, nullptr, "worn by somebody who left");
        SettleSoft(v, true);
        made++;
    }
    if (made) LOG("...and %d thing(s) they wore (143)", made);
}
