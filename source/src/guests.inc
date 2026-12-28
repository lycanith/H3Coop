// guests.inc: who comes into your lobby
// The id: 16 random bytes, made once, in h3coop-id.txt beside the log
static bool BanOff() {
    static const bool off = TEST_SWITCH("BAN_OFF");
    return off;
}

// ==== files beside the log ====
static std::string GuestRead(const char* name) {
    std::string t;
    FILE* f = g_dataDir[0] ? fopen(MeetPath(name).c_str(), "rb") : nullptr;
    if (!f) return t;
    char b[2048];
    size_t n;
    while (t.size() < 65536 && (n = fread(b, 1, sizeof(b), f)) > 0) t.append(b, n);
    fclose(f);
    return t;
}
static bool GuestWrite(const char* name, const std::string& text) {
    if (!g_dataDir[0]) return false;
    const std::string path = MeetPath(name), tmp = path + ".new";  // beside it first: a crash can't leave half a file
    FILE* f = fopen(tmp.c_str(), "wb");
    bool ok = f && fwrite(text.data(), 1, text.size(), f) == text.size();
    if (f) ok = fclose(f) == 0 && ok;
    ok = ok && !rename(tmp.c_str(), path.c_str());
    if (!ok) remove(tmp.c_str());
    return ok;
}
static std::string GuestHex(const std::string& id) {
    std::string s;
    char h[4];
    for (unsigned char c : id) snprintf(h, sizeof(h), "%02x", c), s += h;
    return s;
}
static std::string GuestUnhex(const std::string& s) {  // "": isn't one
    uint8_t b[16];
    if (!MeetUnhex(s, b, 16)) return "";
    const std::string id((const char*)b, 16);
    return id == std::string(16, '\0') ? "" : id;
}

// ==== a list of players the host knows: one line each, the id and the name they had ====
struct KnownList {
    struct One { std::string id, name; };  // id: 16 bytes
    const char *file, *what;               // what: for the log and the file's first line
    std::vector<One> all;                  // the newest last
    bool loaded = false;
    static const size_t kMost = 200;
    KnownList(const char* f, const char* w) : file(f), what(w) {}
    void load() {
        if (loaded || !g_dataDir[0]) return;
        loaded = true;
        const std::string t = GuestRead(file);
        size_t odd = 0;
        for (size_t p = 0; p < t.size();) {
            const size_t e = std::min(t.find('\n', p), t.size());
            const std::string line = t.substr(p, e - p), id = GuestUnhex(line.substr(0, 32));
            p = e + 1;
            if (!id.empty() && (line.size() == 32 || (unsigned char)line[32] <= ' ')) put(id, line.substr(32));
            else odd += line.find_first_not_of(" \t\r") != line.npos && line[0] != '#';
        }
        if (!all.empty() || odd) LOG("%s: %zu in the list%s", what, all.size(), odd ? "; some lines in the file can't be read" : "");
    }
    int find(const std::string& id) {
        load();
        for (size_t i = 0; i < all.size(); i++)
            if (all[i].id == id) return (int)i;
        return -1;
    }
    bool has(const uint8_t* id) { return id && find(std::string((const char*)id, 16)) >= 0; }
    void add(const uint8_t* id, const std::string& name) {  // already in it: with the newer name
        if (!id) return;
        load();
        put(std::string((const char*)id, 16), name);
        save();
    }
    void remove(size_t i) {
        load();
        if (i >= all.size()) return;
        all.erase(all.begin() + i);
        save();
    }
    void removeId(const uint8_t* id) {
        const int i = id ? find(std::string((const char*)id, 16)) : -1;
        if (i >= 0) remove((size_t)i);
    }
    void put(const std::string& id, const std::string& name) {
        for (size_t i = 0; i < all.size(); i++)
            if (all[i].id == id) { all.erase(all.begin() + i); break; }
        if (all.size() >= kMost) all.erase(all.begin());  // the one who has been in it longest
        std::string n = LobbyClean(name, 20);
        all.push_back({id, n.empty() ? "Player" : n});
    }
    void save() {
        std::string t = std::string("# H3Coop's own: ") + what + ". Whoever's line is deleted isn't in it any more.\n";
        for (auto& o : all) t += GuestHex(o.id) + " " + o.name + "\n";
        const bool ok = GuestWrite(file, t);
        LOG("%s: %zu in the list now%s", what, all.size(), ok ? "" : "; the file couldn't be written: it counts until the game is closed");
    }
};
static KnownList g_banned("h3coop-banned.txt", "players you banned");
static KnownList g_whitelist("h3coop-whitelist.txt", "players who may use your things");

// ==== the joiner: saying who you are ====
static const char kGuestIs[4] = {'H', '3', 61, '1'}, kGuestSaid[4] = {'H', '3', 62, '1'};
static struct {
    bool heard = false;   // the host has answered, on this connection
    int says = 0;
    double next = 0;
    uint8_t out = GS_IN;  // the host has sent you away: why
} g_guest;
static const std::string& GuestMine() {
    static std::string id;
    if (!id.empty() || !g_dataDir[0]) return id;
    id = GuestUnhex(MeetLine(GuestRead("h3coop-id.txt"), "id"));
    if (!id.empty()) return id;
    uint8_t b[16];
    if (!NetRandom(b, 16)) return id;
    id.assign((const char*)b, 16);
    const bool kept = GuestWrite("h3coop-id.txt", "# H3Coop's own: a random number, so that a host knows you again. Not for anybody else.\nid=" + GuestHex(id) + "\n");
    LOG("a lasting number for hosts to know you by: made%s", kept ? "" : ", but it couldn't be written: another one after the next start");
    return id;
}
static void GuestHello(NetRow& r, bool anew) {  // anew: new keys (the host may have restarted), so all from the start
    if (BanOff() || !g_meetNet || g_link.host || GuestMine().empty()) return;
    if (anew) g_guest.heard = false, g_guest.says = 0, g_guest.next = 0;
    const double now = NowSec();
    if (g_guest.heard || now < g_guest.next) return;
    g_guest.next = now + (g_guest.says++ < 40 ? 0.25 : 5);  // their game may be loading for a minute
    char p[20];
    memcpy(p, kGuestIs, 4), memcpy(p + 4, GuestMine().data(), 16);
    NetSendRow(g_link, r, p, sizeof(p));
}

// ==== the host: who may come in ====
static void GuestSay(NetRow& r, uint8_t how) {
    char p[8] = {};
    memcpy(p, kGuestSaid, 4), p[4] = (char)how;
    NetSendRow(g_link, r, p, sizeof(p));
}
static void GuestNew(int seat);  // notice.inc
static bool GuestTooMany(int seat) {  // is every place the host allows taken by the others?
    uint32_t in = 0;
    for (auto& r : g_link.rows)
        if (r.state == ROW_LIVE && r.known && r.player > 0 && r.player < kMaxPlayers && r.player != seat && NowSec() - r.lastRx < 60) in |= 1u << r.player;
    return __builtin_popcount(in) + 2 > MostMine();
}
static void GuestCame(NetRow& r, const std::string& id) {
    if (r.away || r.player < 1 || r.player >= kMaxPlayers || id == std::string(16, '\0')) return;
    std::string& sits = M_.s[r.player].id;
    if (r.known && !sits.empty()) return GuestSay(r, GS_IN);  // one for each connection; our answer was lost
    const bool sat = sits == id;  // they were in already: another connection
    static std::string last[kMaxPlayers];
    if (!last[r.player].empty() && last[r.player] != id) GuestNew(r.player);
    if (last[r.player] != id) FairNew(r.player);
    sits = last[r.player] = id;
    const bool out = std::find(g_awayId.begin(), g_awayId.end(), id) != g_awayId.end();
    r.away = g_banned.has((const uint8_t*)id.data()) ? GS_BANNED : out ? GS_AWAY : !sat && GuestTooMany(r.player) ? GS_FULL : GS_IN;  // sent away in GuestFrame, not in the middle of reading
    if (r.away) return;
    r.known = true;
    GuestSay(r, GS_IN);
}
// A packet that has verified: may the game read it?
static bool GuestMay(const uint8_t* wire, const uint8_t* p, size_t n) {
    NetRow* r = NetRowByCid(g_link, Get32(wire + 4));
    if (!r) return false;
    if (n == 20 && !memcmp(p, kGuestIs, 4)) {
        if (g_link.ids) GuestCame(*r, std::string((const char*)p + 4, 16));
        return false;
    }
    if (n == 8 && !memcmp(p, kGuestSaid, 4)) {
        if (!g_link.host && M_.role == MEET_JOIN && !BanOff()) {
            if (p[4] == GS_IN) g_guest.heard = true;
            else if (p[4] <= GS_FULL) g_guest.out = p[4];
        }
        return false;
    }
    return !g_link.ids || r->known;
}
// The lasting id of whoever has that seat now, 16 bytes
static const uint8_t* LobbyLastingId(int seat) {
    if (!LobbySits(seat) || M_.s[seat].id.size() != 16) return nullptr;
    for (auto& r : g_link.rows)
        if (r.state == ROW_LIVE && r.player == seat && r.known) return (const uint8_t*)M_.s[seat].id.data();
    return nullptr;
}

static void NoticeSay(const std::string& text, double seconds, bool always);
static void FairFrame(double now) {  // host: whose game floods is named, and sent away if it doesn't stop (fairplay.inc)
    FairLog(now);
    if (M_.role != MEET_HOST || FairOff()) return;
    for (int s = 1; s < kMaxPlayers; s++) {
        FairPlayer& p = g_fair[s];
        if (p.marks <= 0) { p.told = false; continue; }
        const double marks = FairFade(p, now);
        if (marks < kFairTell || !LobbySits(s)) continue;
        const std::string who = PlayerName(s);
        if (marks >= kFairOut) {
            LOG("fair play: player %d's game kept flooding yours with %s: sent away", s + 1, kFair[p.worst].what);
            LobbyKick(s);
            FairNew(s);
            NoticeSay(TF("{1}'s game was flooding yours, so they were removed", {who}), 10, true);
        } else if (!p.told) {
            p.told = true;
            LOG("fair play: the host is told about player %d (%s)", s + 1, kFair[p.worst].what);
            NoticeSay(TF("{1}'s game sends far too much. You can kick or ban them in Co-op", {who}), 10, true);
        }
    }
}
static void GuestFrame(double now) {
    FairFrame(now);
    static double was = 0;
    const double dt = now - was < 0.25 ? now - was : 0.25;
    was = now;
    if (g_link.ids) {
        if (M_.role != MEET_HOST) return;
        for (auto& r : g_link.rows) {
            if (r.state != ROW_LIVE || r.known || r.player < 1 || r.player >= kMaxPlayers) continue;
            if (!r.away) {
                if (now - r.lastRx < 1.5) r.without += (float)dt;  // a game that stands still says nothing
                if (r.without < 10) continue;
                r.away = GS_AWAY;
                LOG("player %d's game doesn't say who it is: sent away", r.player + 1);
            } else LOG("player %d %s: sent away before they were in", r.player + 1, r.away == GS_BANNED ? "is banned" : r.away == GS_FULL ? "is one too many, by your choice of players" : "was sent away before");
            return LobbyAway(r.player, r.away, now);
        }
        return;
    }
    if (M_.role != MEET_JOIN) return void(g_guest.out = GS_IN);
    if (g_guest.out) {
        const bool banned = g_guest.out == GS_BANNED, full = g_guest.out == GS_FULL;
        g_guest.out = GS_IN;
        g_byeHeard = 0;
        if (!full) OutNote(banned);
        g_iLeave = true;  // 143: they didn't leave, you did
        EachFriend([] { ForgetFriend(); });
        g_iLeave = false;
        for (auto& r : g_link.rows) NetWipeRow(r);
        M_.byeAt = now;
        MeetForgetRoom();
        M_.banned = banned;
        MeetStop(full ? MS_FULL : MS_AWAY);
        return;
    }
    if (g_link.rows[0].state == ROW_LIVE) GuestHello(g_link.rows[0], false);
}

// ==== for the menu ====
struct BannedOne { std::string name; };
static std::vector<BannedOne> LobbyBanned() {  // the newest last
    std::vector<BannedOne> v;
    g_banned.load();
    for (auto& o : g_banned.all) v.push_back({o.name});
    return v;
}
static void LobbyUnban(size_t i) { g_banned.remove(i); }  // i: as LobbyBanned() has them
static void LobbyBan(int seat) {
    if (!LobbySits(seat)) return;
    const std::string id = BanOff() ? "" : M_.s[seat].id;
    if (id.size() == 16) {
        g_banned.add((const uint8_t*)id.data(), PlayerName(seat));
        g_whitelist.removeId((const uint8_t*)id.data());
    }
    NoticeAway(seat, true);
    LobbyAway(seat, id.empty() ? GS_AWAY : GS_BANNED, NowSec());
    LOG("you banned player %d%s", seat + 1, id.empty() ? ": only from this lobby, their game hasn't said who it is" : "");
}
