// ==== the wrist menu's Clear buttons in a sandbox: for everybody ====
// Items.ClearUnequipped...
typedef bool (*LooseFn)(Il2CppObject*, Il2CppObject*, Il2CppObject*, const MethodInfo*);
static const int kClears = 4;
static const char* const kClearName[kClears] = {"empty magazines", "all magazines", "weapons", "everything"};
static struct {
    bool tried = false, ok = false, theirs = false;  // theirs: a friend pressed it, nothing to tell
    const MethodInfo* run[kClears] = {};
    double asked[kClears] = {-1e9, -1e9, -1e9, -1e9}, listed = -1e9;
    int left = 0;
} CA;
static LooseFn orig_Loose[kClears] = {};
static std::unordered_map<Il2CppObject*, bool> g_clearTheirs;  // the objects of friends' things, for the length of one Clear
static bool ClearShared() { return CA.ok && PieceOn("CLEARALL_OFF") && NetOn() && AnyFriend([] { return PeerLive() && g_remote.sceneHash == g_myScene; }); }
static void ClearList(double now) {
    if (now - CA.listed < 0.05) return void(CA.listed = now);
    CA.listed = now, CA.left = 0, g_clearTheirs.clear();
    for (auto& n : g_net) {
        if (n.mine || n.lookalike || !UAlive(n.key)) continue;
        g_clearTheirs[KeyGo(n.key)] = true;
        Il2CppObject* stuck[16];
        for (int k = StuckBodies(n.key, stuck, 16); k-- > 0;) if (UAlive(stuck[k])) g_clearTheirs[KeyGo(stuck[k])] = true;
    }
}
static bool ClearAsk(int k, bool loose, Il2CppObject* go) {
    if (!ClearShared()) return loose;
    const double now = NowSec();
    // : a guest the host doesn't share with clears nothing, their own things neither: the room is the host's
    if (!CA.theirs && g_cfg.mode == Config::JOIN && !HostLetsStorage() && PieceOn("CLEARMAY_OFF")) {
        static double said = -1e9;
        if (now - said > 3) said = now, NoticeSay(TX("Only the host's friends can clear things here"), 4), LOG("the host doesn't share with you: nothing is cleared (163)");
        return false;
    }
    if (!CA.theirs && now - CA.asked[k] > 0.05) {
        QueueEvent(EV_CLEAR, (uint32_t)k, g_netLevel);
        LOG("you cleared the sandbox (%s): your friends' games clear theirs too (163)", kClearName[k]);
    }
    CA.asked[k] = now;
    ClearList(now);
    if (!loose || !g_clearTheirs.count(go)) return loose;
    CA.left++;
    return false;
}
template <int K> static bool hk_Loose(Il2CppObject* self, Il2CppObject* def, Il2CppObject* go, const MethodInfo* mi) { return ClearAsk(K, orig_Loose[K](self, def, go, mi), go); }
static void OnClearEvent(const Ev& e) {
    if (g_cfg.mode == Config::HOST && !GuestMayStore() && PieceOn("CLEARMAY_OFF")) return;
    if (!CA.ok || !PieceOn("CLEARALL_OFF") || e.a >= kClears || e.b != g_netLevel || !InSandbox(ActiveSceneHash())) return;
    int had = 0;
    for (auto& n : g_net) had += n.mine;
    CA.theirs = true, CA.listed = -1e9;
    SafeInvoke(CA.run[e.a], nullptr, nullptr, "clearing the sandbox with your friend");
    CA.theirs = false;
    LOG("your friend cleared the sandbox (%s): yours too, by the game's own rule for what's loose (you had %d shared things) (163)", kClearName[e.a], had);
}
static void InstallClear() {
    CA.tried = true;
    static const char* const run[kClears] = {"ClearUnequippedEmptyRoundContainers", "ClearUnequippedRoundContainers", "ClearUnequippedWeaponry", "ClearUnequippedItems"};
    Il2CppClass *I = FindClass("Footlong", "Items"), *L = I ? NestedIn("Footlong", "Items", "<>c") : nullptr;
    const MethodInfo* ask[kClears] = {};
    bool ok = I && L;
    for (int k = 0; k < kClears && ok; k++) {
        CA.run[k] = FindMethod(I, run[k], 0);
        const std::string name = std::string("<") + run[k] + ">b__" + std::to_string(8 + k) + "_0";
        ask[k] = FindMethod(L, name.c_str(), 1);
        ok = CA.run[k] && ask[k] && MethodPtr(ask[k]);
    }
    if (ok) {
        void* was[kClears];
        for (int k = 0; k < kClears; k++) was[k] = ((void**)ask[k])[1];
        SwapMethodPtr(ask[0], (void*)hk_Loose<0>, (void**)&orig_Loose[0]);
        SwapMethodPtr(ask[1], (void*)hk_Loose<1>, (void**)&orig_Loose[1]);
        SwapMethodPtr(ask[2], (void*)hk_Loose<2>, (void**)&orig_Loose[2]);
        SwapMethodPtr(ask[3], (void*)hk_Loose<3>, (void**)&orig_Loose[3]);
        // A delegate takes the second pointer of a MethodInfo (virtualMethodPointer), and the game makes one of each of these
        for (int k = 0; k < kClears; k++) if (was[k]) ((void**)ask[k])[1] = ((void**)ask[k])[0];
    }
    CA.ok = ok;
    LOG("the Clear buttons in a sandbox: %s (163)", ok ? "for everybody" : "each game's own (something wasn't found)");
}
