// lobby.inc: public lobbies and who's who
// The questions go out through meet.inc, one at a time, between its own
#include <array>
struct LobbyRow {
    std::string id, name, place, version;  // id: only good for LobbyJoin. name: the host's, cleaned. place: what they play
    int in = 1, most = 4;
    bool storage = false, fits = true;     // storage: guests may use the host's. fits: the same protocol as ours
};
enum LobbySay : uint8_t { LS_NONE, LS_ASKING, LS_HERE, LS_NOTYET, LS_NONET, LS_WAIT, LS_FULLUP };  // NOTYET: the server has no list; FULLUP: no detour left
static LobbySay g_lobbySay = LS_NONE;                        // the list's page; after LobbyPublic(true) that came to nothing: why
static std::vector<LobbyRow> g_lobbyRows;                    // the page asked for last
static bool g_lobbyMore = false;                             // there's another page after it
static bool HostEveryone();
static bool InMainMenu(uint32_t scene);  // h3coop.cpp
static bool LobbyOff() {
    static const bool off = TEST_SWITCH("LOBBY_OFF");
    return off || MeetOffSwitch();
}
static const char* const kLobbyLog[] = {"nothing", "asking", "here", "the meeting point has no list yet", "nobody answers", "too often, a short break", "no detour left"};

// ==== names and places, as they may be shown: plain letters, digits, few signs, nothing TextMeshPro takes for a tag ====
static std::string LobbyClean(const std::string& s, size_t most) {
    static const char* const kPlain[64] = {"A", "A", "A", "A", "A", "A", "AE", "C", "E", "E", "E", "E", "I", "I", "I", "I", "D", "N", "O", "O", "O", "O", "O", "", "O", "U", "U", "U", "U", "Y", "", "ss",
        "a", "a", "a", "a", "a", "a", "ae", "c", "e", "e", "e", "e", "i", "i", "i", "i", "d", "n", "o", "o", "o", "o", "o", "", "o", "u", "u", "u", "u", "y", "", "y"};  // U+00C0 to U+00FF
    std::string r;
    bool word = false;
    for (size_t i = 0; i < s.size() && r.size() < most + 4; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c == 0xC3 && i + 1 < s.size() && ((unsigned char)s[i + 1] & 0xC0) == 0x80) {
            const char* p = kPlain[(unsigned char)s[++i] & 63];
            r += p, word |= *p != 0;
        } else if (isalnum(c) && c < 128) r += (char)c, word = true;
        else if (c == ' ' ? !r.empty() && r.back() != ' ' : c && c < 128 && strchr("_.'!?&()+-", c)) r += (char)c;
    }
    if (r.size() > most) r.resize(most);
    while (!r.empty() && r.back() == ' ') r.pop_back();
    return word && r.find_first_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789") != std::string::npos ? r : "";
}

#include "special.inc"  // 140: a name of one's own, by a key on the PC
#include "nick.inc"  // 140: one for whoever has none

// ==== 128: who's who ====
static const uint8_t kNmName = 70;
static struct {
    bool tried = false, ok = false;
    FieldInfo* fPlatform = nullptr;                          // Footlong.Platform.Current (static)
    size_t offUser = 0, offDisplay = 0, offOculus = 0;
    FieldInfo* fScene = nullptr;                             // Footlong.SceneSettings._current (static)
    FieldInfo* fLoaded = nullptr;                            // Footlong.FLSceneManager._currentScene (static), a SceneDef
    size_t offSceneDef = 0, offSceneName = 0, offLevelName = 0, offMode = 0;
    const MethodInfo *mLevel = nullptr, *mLevelDef = nullptr;
} LB;
static struct {
    std::string mine, theirs[kMaxPlayers];
    double look = 0;
    int looks = 0;
    bool nick = false;                                       // a made-up one (nick.inc), until the account's turns up
    uint32_t session[kMaxPlayers] = {};                      // whose name that is: another session is another player, or their game anew
    std::string claims[kMaxPlayers];                         // 140: another guest's name of the mod's own list, until the host vouches for it
    struct Told {
        uint32_t to = 0;                                     // the friend's session that has been told
        std::string name;
        uint8_t bind[32] = {};                               // 140: the connection it was signed for
    } told[kMaxPlayers];
} g_names;
static FieldInfo* LobbyStatic(Il2CppClass* k, const char* name) { return k && il2cpp_class_get_field_from_name ? il2cpp_class_get_field_from_name(k, name) : nullptr; }
static void LobbyResolve() {
    if (LB.tried) return;
    LB.tried = true;
    Il2CppClass *P = FindClass("Footlong", "Platform"), *Meta = FindClass("Footlong.Platforms.Meta", "MetaPlatform"), *User = FindClass("Oculus.Platform.Models", "User");
    LB.fPlatform = LobbyStatic(P, "<Current>k__BackingField");
    if (LB.fPlatform && Meta && User) LB.offUser = FieldOff(Meta, "_user"), LB.offDisplay = FieldOff(User, "DisplayName"), LB.offOculus = FieldOff(User, "OculusID");
    LB.ok = LB.offUser && (LB.offDisplay || LB.offOculus) && il2cpp_field_static_get_value;
    Il2CppClass *Scene = FindClass("Footlong", "SceneSettings"), *Def = FindClass("Footlong.Content", "SceneDef"), *Run = FindClass("Footlong", "FacilityRun"), *Lv = FindClass("Footlong", "FacilityLevel");
    LB.fScene = LobbyStatic(Scene, "_current"), LB.fLoaded = LobbyStatic(FindClass("Footlong", "FLSceneManager"), "_currentScene");
    if (Scene) LB.offSceneDef = FieldOff(Scene, "<SceneDef>k__BackingField");
    if (Def) LB.offSceneName = FieldOff(Def, "_name"), LB.offMode = FieldOff(Def, "_gameMode");
    if (Run && Lv) LB.mLevel = FindMethod(Run, "GetCurrentLevel", 0), LB.mLevelDef = FindMethod(NestedIn("Footlong", "FacilityRun", "Level"), "GetLevel", 0), LB.offLevelName = FieldOff(Lv, "displayName");
    LOG("players' names: %s; where a lobby plays: %s, a level's name %s", LB.ok ? "available" : "missing (Player 1, Player 2)", LB.offSceneDef && LB.offSceneName ? "available" : "missing",
        LB.mLevel && LB.mLevelDef && LB.offLevelName ? "available" : "missing");
}
static std::string LobbyText(Il2CppObject* o, size_t off) { return o && off ? ManagedToUtf8(*(Il2CppString**)((char*)o + off)) : ""; }
static std::string LobbyAccount() {
    Il2CppObject* p = nullptr;
    if (!LB.ok) return "";
    il2cpp_field_static_get_value(LB.fPlatform, &p);
    if (!p || !UAlive(p)) return "";
    const char* k = il2cpp_class_get_name(il2cpp_object_get_class(p));
    if (!k || strcmp(k, "MetaPlatform")) return "";          // another shop's: no _user in it
    Il2CppObject* u = *(Il2CppObject**)((char*)p + LB.offUser);
    std::string n = LobbyClean(LobbyText(u, LB.offDisplay), 20);
    return n.empty() ? LobbyClean(LobbyText(u, LB.offOculus), 20) : n;
}
static int MySeat() { return M_.role == MEET_JOIN && M_.seat > 0 ? M_.seat : 0; }
static int NameMine() { return IsHost() ? 0 : MySeat() ? MySeat() : 1; }
static std::string PlayerName(int seat) {  // 0: the host
    if (seat < 0 || seat >= kMaxPlayers) seat = 1;
    const std::string& n = seat == NameMine() && g_cfg.mode != Config::OFF ? g_names.mine : g_names.theirs[seat];
    return n.empty() ? "Player " + std::to_string(seat + 1) : n;
}
static bool NamesOff();
static void OnNameMsg(const std::string& msg) {
    if (NamesOff()) return;
    Rd r(msg);
    r.u8(), r.u32(), r.u32(), r.u32();
    std::string n = r.str();
    if (r.bad) return;
    std::string sig = r.o < r.s.size() ? r.str() : "";       // 140: only with a name of the mod's own list
    if (r.bad) sig.clear();
    const int from = TheirNumber();                          // which seat they really have, not what they say
    n = LobbyClean(n, 20);
    g_names.claims[from].clear();
    if (IsHost()) g_vouch &= ~(1 << from);
    if (int which = SpecialOf(n); which >= 0) {
        if (!FromHost() && !IsHost()) g_names.claims[from] = g_special[which].name, n.clear();
        else if (SpecialProven(which, sig, from)) {
            n = g_special[which].name;
            if (IsHost()) g_vouch |= 1 << from;
        } else {                                               // signed for a connection that's gone: the next one is on its way
            if (g_names.session[from] == M.inSession && SpecialOf(g_names.theirs[from]) == which) return;
            n.clear();
            static int logs = 0;
            if (LogMore(logs, 5)) LOG("player %d has told a name that belongs to somebody else: not shown (140)", from + 1);
        }
    }
    g_names.session[from] = M.inSession;                     // their first event may come a moment later: E.peerSession isn't known then, and the name was lost
    if (g_names.theirs[from] == n || !g_names.claims[from].empty()) return;
    g_names.theirs[from] = n;
    LOG("player %d has told their name: %s", from + 1, n.empty() ? "none" : "yes");
}
static bool NamesOff() {
    static const bool off = TEST_SWITCH("LOBBY_OFF");
    return off;
}
static void NameTell();
static void BuildTell();
static struct { std::string mine; bool tried = false; uint32_t told[kMaxPlayers] = {}; } g_builds;  // told: the session
static void NameFrame(double now) {
    if (NamesOff()) return;
    if ((g_names.mine.empty() || g_names.nick) && now >= g_names.look && g_names.looks < 40) {  // the account comes some seconds after the start
        g_names.look = now + (g_names.looks++ < 10 ? 3 : 30);
        LobbyResolve();
        const int special = SpecialMine();
        std::string name = special >= 0 ? g_special[special].name : LobbyAccount();
        if (special < 0 && SpecialOf(name) >= 0) {
            LOG("your account's name is one of the mod's own list, and this PC doesn't have its key (140)");
            name.clear(), g_names.looks = 99;
        }
        if (special < 0 && NickNeeded(name)) name.clear();
        if (!name.empty()) {
            LOG("your account's name: found");
            g_names.mine = name, g_names.nick = false;
        } else if (g_names.looks >= 5 && !g_names.nick) {     // some 12 s: long enough for an account
            g_names.mine = NickOf(g_meetMe), g_names.nick = !g_names.mine.empty();
            if (g_names.nick || g_names.looks >= 40) LOG("your account's name: not found, %s (140)", g_names.nick ? "you have a made-up one" : "you're Player 1 or 2");
        }
    }
    EachFriend(NameTell);
    if (g_builds.mine.empty() && !g_builds.tried) {
        g_builds.tried = true;
        const MethodInfo* m = U.Application ? FindMethod(U.Application, "get_version", 0) : nullptr;
        Il2CppObject* v = m ? SafeInvoke(m, nullptr, nullptr, "looking which game this is") : nullptr;
        if (v) g_builds.mine = LobbyClean(ManagedToUtf8((Il2CppString*)v), 24);
        LOG("this is the game's version %s", g_builds.mine.empty() ? "(not found)" : g_builds.mine.c_str());
    }
    EachFriend(BuildTell);
}
// Two versions of the game itself: other levels from the same seed, things one of them doesn't know
static void BuildTell() {                                    // to g_who
    if (g_builds.mine.empty() || !E.peerSession || g_builds.told[g_who] == E.peerSession || TEST_SWITCH("BUILDS_OFF")) return;
    To to(g_who);
    g_builds.told[g_who] = E.peerSession;
    Wr w;
    w.u8(61), w.str(g_builds.mine);
    MsgSend(w.s);
}
static void OnBuildMsg(const std::string& msg) {
    Rd r(msg);
    r.u8();
    const std::string theirs = LobbyClean(r.str(), 24);
    if (r.bad || theirs.empty() || g_builds.mine.empty() || theirs == g_builds.mine) return;
    LOG("DIFFERENT GAMES: yours is version %s, player %d's is %s", g_builds.mine.c_str(), TheirNumber() + 1, theirs.c_str());
    // they're dates: the later one is the newer
    const std::string who = PlayerName(TheirNumber());
    NoticeSay(theirs > g_builds.mine ? TF("Your H3VR2 is older than {1}'s. Update it", {who}) : TF("{1}'s H3VR2 is older than yours", {who}), 12);
}
static void NameTell() {                                     // to g_who
    auto& t = g_names.told[g_who];
    if (!E.peerSession) {
        t.to = 0;
        return;
    }
    To to(g_who);
    const int k = TheirNumber();
    if (g_names.session[k] != E.peerSession) g_names.theirs[k].clear(), g_names.claims[k].clear();
    if (!g_names.claims[k].empty()) {
        const bool good = g_heardVouch >> k & 1;
        if (good != !g_names.theirs[k].empty()) g_names.theirs[k] = good ? g_names.claims[k] : "";
    }
    uint8_t bind[32] = {};
    const bool mark = SpecialMine() >= 0 && SpecialOf(g_names.mine) == SpecialMine();
    if (mark) {                                              // told again on every new connection: it's signed for that one
        const NetRow* row = SpecialRow(g_who);
        if (!row) return;
        SpecialBind(*row, IsHost(), IsHost(), bind);
    }
    if (t.to == E.peerSession && t.name == g_names.mine && !memcmp(bind, t.bind, 32)) return;  // a new connection keeps the session, and what was sent for sure
    t.to = E.peerSession;
    t.name = g_names.mine;
    memcpy(t.bind, bind, 32);
    Wr w;
    w.u8(kNmName), w.u32(0), w.u32(0), w.u32(0), w.str(g_names.mine);
    if (mark) w.str(SpecialSign(bind));
    MsgSend(w.s);
}

// ==== where the host plays, as a player knows it ====
static std::string LobbyPlace(bool going = false) {  // going: where you're on your way to, while it loads
    if (going && g_here.loading && R.fLoading && LB.offSceneName && il2cpp_field_static_get_value) {
        Il2CppObject* to = nullptr;
        il2cpp_field_static_get_value(R.fLoading, &to);
        const std::string n = UAlive(to) ? LobbyText(to, LB.offSceneName) : "";
        if (!n.empty()) return n == "FacilityScoreboard" ? "Between two levels" : LobbyClean(n, 32);
    }
    if (InMainMenu(ActiveSceneHash())) return "In the menu";
    Il2CppObject* s = nullptr;
    // The scene the game loaded
    std::string n;
    if (LB.fLoaded && LB.offSceneName && il2cpp_field_static_get_value) il2cpp_field_static_get_value(LB.fLoaded, &s);
    if (UAlive(s)) n = LobbyText(s, LB.offSceneName);
    s = nullptr;
    if (n.empty() && LB.fScene && LB.offSceneDef && LB.offSceneName && il2cpp_field_static_get_value) {
        il2cpp_field_static_get_value(LB.fScene, &s);
        if (UAlive(s)) n = LobbyText(*(Il2CppObject**)((char*)s + LB.offSceneDef), LB.offSceneName);
    }
    if (n == "FacilityScoreboard") return "Between two levels";
    if (n == "Facility" && LB.mLevel && LB.mLevelDef && LB.offLevelName && R.mGetRun) {
        Il2CppObject* run = SafeInvoke(R.mGetRun, nullptr, nullptr, "looking which level it is");
        Il2CppObject* lv = run ? SafeInvoke(LB.mLevel, run, nullptr, "looking which level it is") : nullptr;
        Il2CppObject* def = lv ? SafeInvoke(LB.mLevelDef, lv, nullptr, "looking which level it is") : nullptr;
        std::string l = LobbyClean(LobbyText(def, LB.offLevelName), 21);
        if (!l.empty()) return "Facility - " + l;
    }
    return LobbyClean(n, 32);
}

// The same with what kind of place it is, for friends: "Sandbox - Hangar"
static std::string LobbyKindPlace() {
    const std::string p = LobbyPlace();
    Il2CppObject* s = nullptr;
    if (LB.fLoaded && LB.offMode && il2cpp_field_static_get_value) il2cpp_field_static_get_value(LB.fLoaded, &s);
    if (p.empty() || p == "In the menu" || !p.compare(0, 8, "Facility") || !UAlive(s)) return p;
    const std::string mode = RefText((char*)s + LB.offMode);
    return LobbyClean((mode.find("Sandbox") != mode.npos ? "Sandbox - " : mode.find("Challenge") != mode.npos ? "Challenge - " : "") + p, 32);
}

// ==== 149: how many may play, two to four: the host's choice, kept in h3coop.cfg ====
// four, as it can't be made larger later on
static int SwitchNumber(const char* key, int other);  // names.inc
static void SwitchWrite(const char* key, const char* says, const char* what, int value);
static int g_most = 0;                                       // 0: not read yet
static bool MostThere() { return !TEST_SWITCH("MAXPLAYERS_OFF") && PlayJoiners() > 1; }
static int MostMine() {
    const int room = 1 + PlayJoiners();
    if (!MostThere()) return room;
    if (!g_most && g_dataDir[0]) g_most = std::max(2, std::min((int)kMaxPlayers, SwitchNumber("max_players", kMaxPlayers)));
    return g_most ? std::min(g_most, room) : room;
}
static int MostPlayers() { return M_.role != MEET_JOIN ? MostMine() : g_heardMost ? g_heardMost : 1 + PlayJoiners(); }
static void MostNext() {                                     // 4, 2, 3, and 4 again
    const int n = MostMine();
    g_most = n >= 1 + PlayJoiners() ? 2 : n + 1;
    LOG("your lobby is for %d players from now on", g_most);
    SwitchWrite("max_players", "# max_players: how many can be in a lobby of yours, you included, 2 to 4 (also in the main menu under Host, and on your wrist)\n", "how many can play", g_most);
}

// ==== the host: public or private, and who has to go ====
static struct {
    uint32_t serial = 0;                                     // for which lobby (g_meetSerial) all of this is
    bool want = false, on = false;
    std::string token, room, name, place;                    // on: in the list with these
    bool storage = false;
    int most = 0;
    double next = 0, toldAt = 0, looked = 0;
    std::string placeNow;
} g_pub;
static struct { bool on = false; std::string room, token; } g_pubAsk;  // what the question under way says, whatever was chosen since
struct LobbySeat { std::string room, token; int seat; bool may; double at; };
static std::vector<LobbySeat> g_seatQ;                       // seats to be freed there; asked until it's answered
struct LobbyOffQ { std::string room, token; double at; int tries; };
static LobbyOffQ g_offQ = {};                                // a lobby you've left open behind you (quit to the title): off the list
static std::vector<std::array<uint8_t, 16>> g_awayWho;       // sent away: their game, for a meeting point that doesn't keep them out itself
static std::vector<std::string> g_awayId;                    // ...and who they are: another start of their game, or a new connection, is another g_awayWho

static bool LobbyIsPublic() { return M_.role == MEET_HOST && g_pub.on && g_pub.serial == g_meetSerial && !M_.token.empty() && g_pub.token == M_.token; }
static bool LobbyWantsPublic() { return M_.role == MEET_HOST && g_pub.want && g_pub.serial == g_meetSerial && !LobbyIsPublic(); }
static void LobbyForLobby() {  // another lobby than before: private, as every one starts
    if (g_pub.serial == g_meetSerial) return;
    if (g_pub.on && !(g_pub.token == g_meetLeaveToken)) g_offQ = {g_pub.room, g_pub.token, 0, 0};
    g_pub = {};
    g_pub.serial = g_meetSerial;
    g_heardMost = 0;
    g_awayWho.clear();
    g_awayId.clear();
    for (auto& t : g_names.theirs) t.clear();
}
static void LobbyPublic(bool on) {  // the host, at any time (once MeetGo was called)
    if (M_.role != MEET_HOST) return;
    LobbyForLobby();
    if (g_pub.want == on) return;
    if (on && (LobbyOff() || !MeetApi())) {
        g_lobbySay = LS_NOTYET;
        return;
    }
    g_pub.want = on;
    g_pub.next = 0;
    if (on) g_lobbySay = LS_ASKING;
    LOG("your lobby: %s from now on", on ? "public" : "private");
}
static void LobbyFreeSeat(int k, bool may, double now) {
    MeetSeat& s = M_.s[k];
    if (!M_.token.empty()) g_seatQ.push_back({MeetRoom(), M_.token, k, may, 0});
    M_.away[k] = s.secret;
    MeetDropLink(s);
    M_.s[k] = MeetSeat();
    M_.apart = now;
}
static void LobbyGone(int seat, double now) {  // the friend's things here, as when they leave by themselves
    { Who who(seat); ForgetFriend(); }
    for (auto& r : g_link.rows)
        if (r.state && r.player == seat) NetWipeRow(r);
    M_.byeAt = now;
}
enum : uint8_t { GS_IN, GS_BANNED, GS_AWAY, GS_FULL };                // what somebody who came is told: guests.inc
static void GuestSay(NetRow& r, uint8_t how);
static void LobbyAway(int seat, uint8_t how, double now, bool back = false) {   // told why, their seat free, and not let in again (GS_FULL, back: they may try)
    const bool again = how == GS_FULL || back;
    NetFlush();
    for (auto& r : g_link.rows) {
        if (!r.state || r.player != seat) continue;
        std::array<uint8_t, 16> w;
        memcpy(w.data(), r.who, 16);
        if (!again && g_awayWho.size() < 50 && std::find(g_awayWho.begin(), g_awayWho.end(), w) == g_awayWho.end()) g_awayWho.push_back(w);
        const ByePacket bye = MeetBye();
        for (int i = 0; i < 3; i++) {                        // three times: nothing is asked again
            if (g_link.ids) GuestSay(r, how);
            NetSendRow(g_link, r, &bye, sizeof(bye));
        }
    }
    const std::string& id = M_.s[seat].id;
    if (!again && !id.empty() && g_awayId.size() < 50 && std::find(g_awayId.begin(), g_awayId.end(), id) == g_awayId.end()) g_awayId.push_back(id);
    LobbyFreeSeat(seat, again, now);
    LobbyGone(seat, now);
    g_names.theirs[seat].clear();
}
static bool LobbySits(int seat) { return M_.role == MEET_HOST && seat >= 1 && seat < kMaxPlayers && !M_.s[seat].secret.empty(); }
// Sent away, and may come back: for good is what Ban is for
static void LobbyKick(int seat) {
    if (!LobbySits(seat)) return;
    NoticeAway(seat, false);
    LobbyAway(seat, GS_AWAY, NowSec(), PieceOn("KICKBACK_OFF"));
    LOG("you sent player %d away%s", seat + 1, PieceOn("KICKBACK_OFF") ? ": they may come back" : "");
}
static void LobbySeats(double now) {
    if (M_.role != MEET_HOST || M_.stopped) return;
    for (auto& r : g_link.rows)                              // an older meeting point lets them in again: out, as often as they come
        for (auto& w : g_awayWho)
            if (r.state && r.player && r.player < kMaxPlayers && !memcmp(w.data(), r.who, 16)) {
                LOG("player %d was sent away before: out again", r.player + 1);
                return LobbyAway(r.player, GS_AWAY, now);
            }
    int taken = 1;
    for (int k = 1; k < kMaxPlayers; k++) taken += !M_.s[k].secret.empty();
    const bool full = taken >= MostMine();                   // then a seat kept for somebody who quit keeps somebody else out
    for (int k = 1; k < kMaxPlayers; k++) {                  // somebody from the list who isn't there: their seat is for the next one
        MeetSeat& s = M_.s[k];
        if (s.secret.empty() || (!s.detour && !LobbyBackOn()) || MeetLinkUp(s.link)) {
            s.lonely = 0;
            continue;
        }
        if (!s.lonely) s.lonely = now;
        if (now - s.lonely < (s.detour || full ? 120 : 600)) continue;
        if (s.detour) LOG("player %d came from the list and hasn't been here for two minutes: their seat is free again", k + 1);
        else LOG("player %d hasn't been here for %s minutes: their seat is free again (129)", k + 1, full ? "two" : "ten");
        LobbyFreeSeat(k, true, now);
    }
}
static void LobbyPublicFrame(double now) {
    LobbyForLobby();
    if (M_.role != MEET_HOST) return;
    if (g_pub.on && g_pub.token != M_.token) g_pub.on = false, g_pub.next = 0;  // a new code: another room there
    if (g_pub.on && !M_.shown && M_.shownAt > g_pub.toldAt) {
        LOG("your lobby isn't in the list any more, says the meeting point");
        g_pub.on = false, g_pub.next = now + 5;
    }
    if (!g_pub.want && !g_pub.on && M_.shown && M_.shownAt > g_pub.toldAt && !M_.token.empty())  // public from before a crash: private is what it starts with
        g_pub.on = true, g_pub.token = M_.token, g_pub.room = MeetRoom(), g_pub.next = 0;
    if (g_pub.want && now - g_pub.looked > 3) {
        g_pub.looked = now;
        LobbyResolve();
        std::string p = LobbyPlace();
        if (!p.empty()) g_pub.placeNow = p;                  // between two scenes there's none
    }
}

// ==== the list ====
static struct {
    bool want = false;
    std::string find;
    int page = 0;
    uint32_t serial = 0, asked = 0;                          // an answer to an earlier page is left out
    double waitUntil = 0;
} g_look;
static void LobbyAsk(const std::string& find, int page) {    // find: "" or part of a name
    g_look.find = LobbyClean(find, 20);
    g_look.page = page < 0 ? 0 : page > 999 ? 999 : page;
    g_look.serial++;
    g_look.want = true;
    g_lobbySay = LS_ASKING;
    if (LobbyOff()) g_look.want = false, g_lobbyRows.clear(), g_lobbyMore = false, g_lobbySay = LS_NOTYET;
    else if (NowSec() < g_look.waitUntil) g_look.want = false, g_lobbySay = LS_WAIT;
}
static void LobbyJoin(const std::string& id) {               // from then on as after typing a code: M_.say
    if (LobbyOff() || id.empty()) return;
    MeetGo(MEET_JOIN, "", false);
    M_.lobby = id;
    LOG("joining a public lobby from the list, by the detour only");
}

// What is asked next, if anything
static bool LobbyQuestion(double now, int* what, std::string* b) {
    if (LobbyOff()) return false;
    char t[96];
    if (g_offQ.token.size() && now >= g_offQ.at) {
        *what = MQ_PUBLIC;
        *b = "{" + MeetWhere(g_offQ.room) + ",\"token\":" + MeetQuote(g_offQ.token) + ",\"on\":false}";
        g_offQ.at = 1e18;                                    // under way
        return true;
    }
    if (!g_seatQ.empty() && now >= g_seatQ[0].at) {
        const LobbySeat& q = g_seatQ[0];
        *what = MQ_SEAT;
        snprintf(t, sizeof(t), ",\"seat\":%d%s}", q.seat, q.may ? ",\"may\":true" : "");
        *b = "{" + MeetWhere(q.room) + ",\"token\":" + MeetQuote(q.token) + t;
        return true;
    }
    if ((g_pub.want || g_pub.on) && M_.role == MEET_HOST && !M_.stopped && !M_.token.empty() && g_pub.serial == g_meetSerial && now >= g_pub.next) {
        std::string name = PlayerName(0);
        bool off = !g_pub.want && g_pub.on, storage = HostEveryone();
        bool tell = g_pub.want && !g_pub.placeNow.empty() && (!g_pub.on || name != g_pub.name || g_pub.placeNow != g_pub.place || storage != g_pub.storage || MostMine() != g_pub.most);
        if (off || tell) {
            *what = MQ_PUBLIC;
            *b = "{" + MeetWhere(MeetRoom()) + ",\"token\":" + MeetQuote(M_.token);
            if (off) *b += ",\"on\":false}";
            else {
                snprintf(t, sizeof(t), ",\"players\":%d,\"storage\":%s}", MostMine(), storage ? "true" : "false");
                *b += ",\"on\":true,\"name\":" + MeetQuote(name) + ",\"place\":" + MeetQuote(g_pub.placeNow) + t;
                g_pub.name = name, g_pub.place = g_pub.placeNow, g_pub.storage = storage, g_pub.most = MostMine();
            }
            g_pub.token = M_.token, g_pub.room = MeetRoom();
            g_pubAsk = {tell, g_pub.room, g_pub.token};
            g_pub.next = now + 5;                            // not at every flick of a switch
            return true;
        }
    }
    if (g_look.want) {
        g_look.want = false;
        g_look.asked = g_look.serial;
        *what = MQ_LOBBIES;
        snprintf(t, sizeof(t), "{\"proto\":%d,\"page\":%d,\"find\":", kProtocol, g_look.page);
        *b = t + MeetQuote(g_look.find) + "}";
        return true;
    }
    return false;
}
static void LobbySays(LobbySay s, const char* of) {
    if (g_lobbySay == s) return;
    g_lobbySay = s;
    LOG("%s: %s", of, kLobbyLog[s]);
}
static void LobbyAnswered(int what, int how, const std::string& text, double now) {
    J a;
    bool json = how == 1 && JParse(text, &a) && a.t == 'o';
    std::string err = json ? MeetStr(a, "error") : "server";
    double secs = fmax(5, fmin(3600, MeetNum(a, "seconds", 60)));
    if (what == MQ_SEAT) {
        if (g_seatQ.empty()) return;
        if (err == "server" || err == "wait") g_seatQ[0].at = now + (err == "wait" ? secs : 5);
        else g_seatQ.erase(g_seatQ.begin());                 // done, or the room is gone
        return;
    }
    if (what == MQ_PUBLIC && !g_offQ.token.empty() && g_offQ.at > 1e17) {
        if ((err == "server" || err == "wait") && ++g_offQ.tries < 20) g_offQ.at = now + 10;
        else g_offQ = {};                                    // else it's off there by itself after five minutes
        return;
    }
    if (what == MQ_PUBLIC) {
        if (g_meetAskSerial != g_meetSerial || g_pub.serial != g_meetSerial) {
            if (g_pubAsk.on && err.empty()) g_offQ = {g_pubAsk.room, g_pubAsk.token, 0, 0};  // you left while it was being asked
            return;
        }
        if (err.empty()) {
            if (g_pubAsk.on != g_pub.on) LOG("your lobby is %s", g_pubAsk.on ? "in the list now" : "off the list");
            g_pub.on = g_pubAsk.on;
            g_pub.toldAt = now;
            if (g_pub.want && g_pub.on) LobbySays(LS_HERE, "your lobby");
            if (g_pub.want != g_pub.on) g_pub.next = 0;      // changed again meanwhile
            return;
        }
        if (err == "gone") return void(g_pub.next = now + 5);  // meet.inc finds out too, and gets a new code
        if (err == "server" || err == "wait") {
            g_pub.next = now + (err == "wait" ? secs : 5);
            if (g_pub.want) LobbySays(err == "wait" ? LS_WAIT : LS_NONET, "your lobby");
            return;
        }
        if (g_pubAsk.on) g_pub.want = g_pub.on = false, LobbySays(err == "detour" ? LS_FULLUP : LS_NOTYET, "your lobby stays private");
        else g_pub.on = false;                               // it doesn't know the question, so there's no list to be on
        return;
    }
    if (g_look.asked != g_look.serial) return;
    if (!err.empty()) {
        if (err == "wait") g_look.waitUntil = now + fmin(60, secs);
        if (err == "bad" || err == "detour") g_lobbyRows.clear(), g_lobbyMore = false;
        return LobbySays(err == "wait" ? LS_WAIT : err == "detour" ? LS_FULLUP : err == "server" ? LS_NONET : LS_NOTYET, "public lobbies");
    }
    g_lobbyRows.clear();
    if (const J* l = a.get("lobbies"))
        for (auto& o : l->a) {
            LobbyRow r;
            r.id = MeetStr(o, "id");
            if (o.t != 'o' || r.id.empty() || r.id.size() > 64 || g_lobbyRows.size() >= 20) continue;
            auto yes = [&](const char* k) { const J* j = o.get(k); return j && j->v == "true"; };
            r.name = LobbyClean(MeetStr(o, "name"), 20), r.place = LobbyClean(MeetStr(o, "place"), 32), r.version = LobbyClean(MeetStr(o, "version"), 16);
            if (r.name.empty()) r.name = "Player";
            r.in = (int)fmax(1, fmin(8, MeetNum(o, "in", 1))), r.most = (int)fmax(2, fmin(8, MeetNum(o, "most", 2)));
            r.storage = yes("storage"), r.fits = yes("fits");
            g_lobbyRows.push_back(r);
        }
    const J* m = a.get("more");
    g_lobbyMore = m && m->v == "true";
    LobbySays(LS_HERE, "public lobbies");
    LOG("public lobbies: page %d, %zu on it%s", g_look.page + 1, g_lobbyRows.size(), g_lobbyMore ? ", more after it" : "");
}

static void LobbyFrame(double now) {
    NameFrame(now);
    LobbySeats(now);
    if (LobbyOff()) return;
    LobbyPublicFrame(now);
}
