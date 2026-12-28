// hostset.inc: what the host lets others do
// Storage, money and resources, and the rest of the host's save ("documents": uploads, upgrades, work orders...)
enum : uint8_t { kNmHostSet = 72 };
static struct {
    int choice = -1;            // host: what they chose themselves for this lobby (-1: nothing)
    bool everyone = true;       // host: no whitelist needed
    std::string lobby;          // ...and which lobby that was
    uint32_t from = 0;          // guest: which game of the host's said so
    bool theirs = true;         // ...and what
} g_hostSet;
struct HostFor {                // host: per guest
    bool on = true, was = true; // they may; as last looked at
    double cameAt = 0;          // since when they're in
    uint32_t session = 0, epoch = 0;  // which game of theirs was told...
    int told = -1;              // ...what
    double offAt = -1e9;        // just switched off, and they haven't said yet that they know
};
static PerFriend<HostFor> g_hostForOf;
#define HG g_hostForOf[g_who]
static bool HostSetOff() {
    static const bool off = TEST_SWITCH("HOSTSET_OFF");
    return off;
}
static int HostGuest() {  // host: g_who's seat, if it's taken
    for (auto& r : g_link.rows)
        if (r.state && r.player == g_who) return r.player;
    return 0;
}
static bool HostWhite(int seat) {
    static const bool off = TEST_SWITCH("WHITELIST_OFF");
    const uint8_t* id = off || seat <= 0 ? nullptr : LobbyLastingId(seat);
    return id && g_whitelist.has(id);
}
static void HostSetWhite(int seat, bool on) {
    const uint8_t* id = g_cfg.mode == Config::HOST ? LobbyLastingId(seat) : nullptr;
    if (!id) return;
    if (on) g_whitelist.add(id, PlayerName(seat));
    else g_whitelist.removeId(id);
    LOG("134: player %d is %s your whitelist", seat + 1, on ? "on" : "off");
}
static bool HostSetThere() { return !HostSetOff() && g_cfg.shareEconomy; }
static bool HostEveryone() { return HostSetOff() || g_hostSet.everyone; }
static bool HostLetsStorage() {                              // both games: may guests use the host's storage, money and resources?
    if (HostSetOff()) return true;
    Who who(g_cfg.mode == Config::JOIN ? SlotOf(0) : g_who);
    if (g_cfg.mode == Config::JOIN) return !g_hostSet.from || g_hostSet.from != M.inSession || g_hostSet.theirs;
    return HG.on;
}
// Host: does what the guest's game asks for count?
static bool GuestMayStore() { return HostLetsStorage() || NowSec() - HG.offAt < 2.0; }
static void HostSetStorage(bool on) {                        // the host, at any time
    if (g_cfg.mode != Config::HOST) return;
    g_hostSet.choice = on;
    LOG("134: you chose: %s may use your resources", on ? "everyone" : "only the whitelist");
}
static void HostSetOne(double now);
static void BeltFrame();  // belts.inc: may things be taken from each other's belts and vests?
static void OnBeltMsg(const std::string& msg);
static void HostSetFrame(double now) {
    BeltFrame();
    if (HostSetOff()) return;
    if (g_cfg.mode != Config::HOST) {  // a choice is for one lobby
        g_hostSet.choice = -1;
        g_hostSet.lobby.clear();
        g_hostSet.everyone = true;
        g_hostForOf = PerFriend<HostFor>(HostFor());
        return;
    }
    if (M_.role == MEET_NOBODY && !g_hostSet.lobby.empty()) g_hostSet.lobby.clear(), g_hostSet.choice = -1;
    if (M_.role == MEET_HOST && g_hostSet.lobby.empty()) g_hostSet.lobby = "open";
    g_hostSet.everyone = g_hostSet.choice >= 0 ? g_hostSet.choice != 0 : !(LobbyIsPublic() || LobbyWantsPublic());
    for (int s = 1; s < kMaxPlayers; s++) {
        Who who(s);
        HostSetOne(now);
    }
}
static void HostSetOne(double now) {
    const int guest = HostGuest();
    if (!guest) HG.cameAt = 0;
    else if (!HG.cameAt) HG.cameAt = now;
    HG.on = g_hostSet.everyone || HostWhite(guest);
    if (HG.on != HG.was) {
        HG.was = HG.on;
        HG.offAt = !HG.on && HG.told == 1 && PeerLive() ? now : -1e9;
        if (guest || g_who == 1) LOG("134: player %d %s use your resources now", g_who + 1, HG.on ? "may" : "may not");
    }
    if (!PeerLive() || !E.peerSession) return;
    if (HG.session == E.peerSession && HG.epoch == M.epoch && HG.told == (int)HG.on) return;
    if (!HG.on && guest && !LobbyLastingId(guest) && now - HG.cameAt < 3) return;  // who they are comes in a moment
    HG.session = E.peerSession, HG.epoch = M.epoch, HG.told = HG.on;
    To to(g_who);
    Wr w;
    w.u8(kNmHostSet), w.u8(HG.on);
    MsgSend(w.s);
}
static void OnHostSetMsg(const std::string& msg) {           // shareditems.inc: ReadMessage
    if (msg.size() == 3 && msg[1] == 2) return OnBeltMsg(msg);
    if (msg.size() != 2 || (uint8_t)msg[1] > 1 || HostSetOff()) return;
    const bool on = msg[1] != 0;
    if (g_cfg.mode == Config::HOST) {
        if (!on) HG.offAt = -1e9;  // they know
        return;
    }
    if (g_cfg.mode != Config::JOIN || !FromHost()) return;
    To to(g_who);
    const bool was = HostLetsStorage();
    EcoPurse(!on);                   // first: what was paid until now is told by the old rule
    g_hostSet.from = M.inSession, g_hostSet.theirs = on;
    if (was != on || !on) LOG("134: the host %s", on ? "lets you use their resources" : "doesn't let you use their resources: what you earn is your own here");
    MsgSend(msg);
}
