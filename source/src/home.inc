// home.inc: what a guest wears from home goes home with them
//  A guest's own save is never written, so what they came with is still in it, whatever becomes of it here
static PerFriend<std::vector<int32_t>> g_homeOf;   // theirs
static struct { std::vector<int32_t> mine; uint32_t host = 0, told = 0; double at = 0; } g_home;
static bool HomeOn() { return PieceOn("HOMETHINGS_OFF") && !SeedsOff(); }
static bool HomeSeed(int32_t s) {
    for (int k = 1; s && k < kMaxPlayers; k++) for (int32_t x : g_homeOf[k]) if (x == s) return true;
    return false;
}
static bool HomeThing(const std::string& json) {  // is something of a guest's from home in it?
    if (!HomeOn() || g_cfg.mode != Config::HOST) return false;
    bool any = false;
    for (int k = 1; k < kMaxPlayers; k++) any |= !g_homeOf[k].empty();
    if (!any) return false;
    for (int32_t s : SeedsIn(json)) if (HomeSeed(s)) return true;
    return false;
}
static void HomeSay(const std::string& name) {
    static int logs = 0;
    if (LogMore(logs, 20)) LOG("177: %s is a guest's from home: it goes home with them, your storage doesn't take it", name.c_str());
    static double said = -1e9;
    if (NowSec() - said > 4) said = NowSec(), NoticeSay(TX("That belongs to a guest. It goes home with them"), 4);
}
static void HomeWorn() {  // host: g_who is gone
    if (!HomeOn() || g_cfg.mode != Config::HOST || g_homeOf[g_who].empty() || !UAlive(g_netPlayer) || !DA.mSlotOut) return;
    for (int i = 0; i < WEAR_SLOTS; i++) {
        Il2CppObject *s = SlotOf(g_netPlayer, i), *st = s ? *(Il2CppObject**)((char*)s + AV.offStorable) : nullptr, *v = UAlive(st) ? StorableVrb(st) : nullptr;
        const int32_t seed = UAlive(v) ? SeedOfKey(v) : 0;
        bool is = false;
        for (int32_t x : g_homeOf[g_who]) is |= x == seed && seed;
        if (!is) continue;
        void* none[2] = {nullptr, nullptr};
        SafeInvoke(DA.mSlotHarness, s, none, "undoing a harness");
        SafeInvoke(DA.mSlotOut, s, none, "a guest's things go home with them");
        if (Il2CppObject* go = CallObj0(H.mCompGameObject, st); UAlive(go)) DestroyObj(go);
        LOG("177: what you wore of a guest's went home with them");
    }
    g_homeOf[g_who].clear();
}
static void OnHomeMsg(Rd& r) {
    std::vector<int32_t> l;
    for (int n = r.u8(); n > 0 && !r.bad && l.size() < 16; n--) l.push_back((int32_t)r.u32());
    if (r.bad || g_cfg.mode != Config::HOST) return;
    g_homeOf[g_who] = l;
    LOG("177: a guest came with %d thing(s) of their own from home", (int)l.size());
}
static void HomeFrame(double now) {  // the guest's side
    if (!HomeOn() || g_cfg.mode != Config::JOIN || now < g_home.at || !UAlive(g_netPlayer) || !AV.offStorable) return;
    g_home.at = now + 0.5;
    Who who(SlotOf(0));
    if (!PeerLive() || !E.peerSession || !(g_levelSettled > 0) || now - g_levelSettled < 1.0) return;
    if (g_home.host != E.peerSession) {
        g_home.host = E.peerSession, g_home.told = 0, g_home.mine.clear();
        for (int i = 0; i < WEAR_SLOTS; i++) {
            Il2CppObject *s = SlotOf(g_netPlayer, i), *st = s ? *(Il2CppObject**)((char*)s + AV.offStorable) : nullptr, *v = UAlive(st) ? StorableVrb(st) : nullptr;
            if (const int32_t seed = UAlive(v) ? SeedOfKey(v) : 0; seed) g_home.mine.push_back(seed);
        }
    }
    if (g_home.told == E.peerSession) return;
    g_home.told = E.peerSession;
    Wr w;
    w.u8(kNmLeaks), w.u8(4), w.u8((uint8_t)g_home.mine.size());
    for (int32_t s : g_home.mine) w.u32((uint32_t)s);
    To to(g_who);
    MsgSend(w.s);
    LOG("177: you came with %d thing(s) of your own: they go home with you", (int)g_home.mine.size());
}
