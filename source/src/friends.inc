// FRIENDS_OFF: none, and no Linked on the wrist while you play alone
// Becoming friends, in a lobby: both press "Add Friend" on the other's page (wristcoop.inc)
enum : uint8_t { FF_PUBLIC = 1, FF_HOST = 2, FF_GUEST = 4, FF_MENU = 8 };
enum : uint8_t { FW_NONE, FW_CLOSED, FW_GUEST, FW_FULL, FW_CANT, FW_SILENT, FW_GONE };  // why it came to nothing
struct FrNote {
    uint8_t flags = 0, in = 1, most = 4, why = 0;
    uint16_t proto = 0;
    uint64_t stamp = 0;                                      // milliseconds: an older one than the last is no news (whoever keeps the notes can't play them again)
    uint32_t ask = 0, answer = 0, invite = 0, want = 0;
    std::string code, name, place;
};
struct Friend {
    std::string id, name;                                    // id: 16 bytes, theirs among friends
    uint8_t key[32] = {};
    bool low = false;                                        // which of the two ways is ours
    double at = -1e9, saidAt = -1e9;                         // when they wrote their last note; when ours went out
    FrNote is;
    std::string said;                                        // ...and what stood in it
    uint32_t answered = 0, invite = 0, want = 0;             // ours to them
    uint32_t heard = 0, heardWant = 0;                       // theirs, already said here
    double inviteAt = 0, wantAt = -1e9, wantedAt = -1e9;     // wantedAt: when they last asked
    uint8_t why = 0;
};
static const double kFrInvite = 300, kFrWant = 90;           // an invitation is good for so long; asking for one again takes so long
static const size_t kFriendsMost = 32;
static const int kFrPlain = 96;
static const double kFrAgain = 30, kFrThere = 75;           // our note is said again that often; without one of theirs for so long they're off
static struct {
    bool loaded = false, bad = false;
    std::vector<Friend> all;
    std::string me;                                          // our id among friends: 16 bytes, and nothing else
    uint32_t serial = 1;                                     // the list has changed
    bool have = false;
    uint8_t secret[32] = {}, open[32] = {};                  // this start's key pair
    double next = 0, fastTill = 0, lookedAt = 0, fails = 0;
    int pace = 8, idle = 40;
    bool notYet = false;                                     // the meeting point doesn't know friends (an older one)
    std::string place;
    double settled = 0, autoAt = 0;                          // since when no level has been loading; when a friend made us host
    uint64_t stamp = 0;
    std::vector<std::string> sent;                           // the notes in the question under way, by friend
} g_fr;
struct FrSeat {                                              // the one in that seat
    uint32_t session = 0, told = 0;                          // told: the list's number they know
    bool asked = false, wants = false;
    std::string key, id;                                     // theirs, with their wish
    std::string is;                                          // which of our friends they are: that one's id
};
static PerFriend<FrSeat> g_frSeat;
#define FS_ g_frSeat[g_who]
enum : uint8_t { FJ_NONE, FJ_ASK, FJ_LEAVE, FJ_MENU };
static struct {
    uint8_t state = FJ_NONE, why = FW_NONE;
    std::string id, who, code;
    uint32_t ask = 0;
    double at = 0, saidAt = 0;
    bool played = false;                                     // you come from a level: standing or seated is chosen already
} g_frJoin;

// Is another place being loaded?
static bool FriendsLoading() { return g_cfg.mode != Config::OFF ? g_here.loading : R.ok && ReadPlace().loading; }
static bool FriendsOff() {
    static const bool off = TEST_SWITCH("FRIENDS_OFF");
    return off || LobbyOff();
}
static bool FriendsThere() { return !FriendsOff() && !g_fr.bad; }

// ==== kept beside the log ====
static void FriendsSave() {
    std::string t = "# H3-Linked's own: your friends. Private, like a password: don't give it to anybody. Whoever's line is deleted isn't your friend any more.\nme=" + GuestHex(g_fr.me) + "\n";
    for (auto& f : g_fr.all) t += GuestHex(f.id) + " " + GuestHex(std::string((const char*)f.key, 32)) + (f.low ? " 1 " : " 0 ") + f.name + "\n";
    const bool ok = GuestWrite("h3coop-friends.txt", t);
    if (ok) chmod(MeetPath("h3coop-friends.txt").c_str(), 0600);
    crypto_wipe(&t[0], t.size());
    LOG("friends: %zu in the list now%s", g_fr.all.size(), ok ? "" : "; the file couldn't be written: they count until the game is closed");
}
static void FriendsLoad() {
    if (g_fr.loaded || !g_dataDir[0]) return;
    g_fr.loaded = true;
    std::string t = GuestRead("h3coop-friends.txt");
    g_fr.me = GuestUnhex(MeetLine(t, "me"));
    size_t odd = 0;
    for (size_t p = 0; p < t.size();) {
        const size_t e = std::min(t.find('\n', p), t.size());
        const std::string l = t.substr(p, e - p);
        p = e + 1;
        if (l.empty() || l[0] == '#' || l.compare(0, 3, "me=") == 0 || l.find_first_not_of(" \t\r") == l.npos) continue;
        Friend f;
        f.id = GuestUnhex(l.substr(0, 32));
        if (f.id.empty() || l.size() < 100 || l[32] != ' ' || !MeetUnhex(l.substr(33, 64), f.key, 32) || l[97] != ' ' || (l[98] != '0' && l[98] != '1') || g_fr.all.size() >= kFriendsMost) {
            odd++;
            continue;
        }
        f.low = l[98] == '1', f.name = LobbyClean(l.substr(99), 20);
        if (f.name.empty()) f.name = "Player";
        g_fr.all.push_back(f);
    }
    if (!t.empty()) crypto_wipe(&t[0], t.size());
    uint8_t b[16];
    if (g_fr.me.empty() && NetRandom(b, 16)) g_fr.me.assign((const char*)b, 16);
    LOG("friends: %zu in the list%s", g_fr.all.size(), odd ? "; some lines in the file can't be read" : "");
}
static int FriendOf(const std::string& id) {
    if (!id.empty())
        for (size_t i = 0; i < g_fr.all.size(); i++)
            if (g_fr.all[i].id == id) return (int)i;
    return -1;
}
// ==== the notes ====
static void FrName(const Friend& f, bool mine, uint8_t out[16]) {
    const uint8_t way = mine == f.low;
    NetKdf(out, 16, f.key, "H3Linked friends, name", &way, 1);
}
static void FrKey(const Friend& f, bool mine, uint8_t out[32]) {
    const uint8_t way = mine == f.low;
    NetKdf(out, 32, f.key, "H3Linked friends, note", &way, 1);
}
static std::string FrPlain(const FrNote& n) {                // without the time, so that two can be compared
    std::string p(kFrPlain, '\0');
    auto put = [&](size_t at, const std::string& s, size_t most) { memcpy(&p[at], s.data(), std::min(s.size(), most)); };
    p[0] = 1, p[1] = (char)n.flags;
    memcpy(&p[2], &n.proto, 2), memcpy(&p[12], &n.ask, 4), memcpy(&p[16], &n.answer, 4);
    p[20] = (char)n.in, p[21] = (char)n.most, p[22] = (char)n.why;
    put(24, n.code, 6), put(32, n.name, 20), put(52, n.place, 32), memcpy(&p[84], &n.invite, 4), memcpy(&p[88], &n.want, 4);
    return p;
}
static bool FrRead(const std::string& p, FrNote* n) {
    if (p.size() != kFrPlain || p[0] != 1) return false;
    auto get = [&](size_t at, size_t most) { return std::string(p.data() + at, strnlen(p.data() + at, most)); };
    n->flags = (uint8_t)p[1], n->in = (uint8_t)p[20], n->most = (uint8_t)p[21], n->why = (uint8_t)p[22];
    memcpy(&n->proto, &p[2], 2), memcpy(&n->stamp, &p[4], 8), memcpy(&n->ask, &p[12], 4), memcpy(&n->answer, &p[16], 4), memcpy(&n->invite, &p[84], 4), memcpy(&n->want, &p[88], 4);
    n->code = get(24, 6), n->name = LobbyClean(get(32, 20), 20), n->place = LobbyClean(get(52, 32), 32);
    for (char c : n->code)
        if (!isalnum((unsigned char)c)) n->code.clear();
    if (n->code.size() != 6) n->code.clear();
    if (n->most < 2 || n->most > 8) n->most = 4;
    if (n->in < 1 || n->in > 8) n->in = 1;
    return true;
}
static std::string FrSeal(const Friend& f, std::string p) {  // "": no random numbers
    uint8_t key[32], name[16], nonce[24];
    if (!NetRandom(nonce, 24)) return "";
    struct timespec t;
    clock_gettime(CLOCK_REALTIME, &t);
    g_fr.stamp = std::max(g_fr.stamp + 1, (uint64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000);
    memcpy(&p[4], &g_fr.stamp, 8);
    FrKey(f, true, key), FrName(f, true, name);
    std::string box(40 + p.size(), '\0');
    memcpy(&box[0], nonce, 24);
    crypto_aead_lock((uint8_t*)&box[40], (uint8_t*)&box[24], key, nonce, name, 16, (const uint8_t*)p.data(), p.size());
    crypto_wipe(key, 32);
    return GuestHex(box);
}
static bool FrOpen(const Friend& f, const std::string& hex, FrNote* n) {
    uint8_t box[40 + kFrPlain], key[32], name[16];
    if (hex.size() != sizeof(box) * 2 || !MeetUnhex(hex, box, sizeof(box))) return false;
    std::string p(kFrPlain, '\0');
    FrKey(f, false, key), FrName(f, false, name);
    const bool ok = crypto_aead_unlock((uint8_t*)&p[0], box + 24, key, box, name, 16, box + 40, kFrPlain) == 0;
    crypto_wipe(key, 32);
    return ok && FrRead(p, n);
}

// ==== how a friend stands ====
static bool FriendOn(const Friend& f) { return NowSec() - f.at < kFrThere; }
static bool FriendHere(const Friend& f) {                    // in the same lobby
    for (int s = 1; s < kMaxPlayers; s++) {
        Who who(s);
        if (E.peerSession && FS_.session == E.peerSession && FS_.is == f.id) return true;
    }
    return false;
}
static bool FriendUp(const Friend& f) { return FriendOn(f) && !FriendHere(f) && f.is.proto == kProtocol; }
static bool FriendInvites(const Friend& f) { return f.is.invite && FriendUp(f); }
static bool FriendWants(const Friend& f) { return f.is.want && f.is.want == f.heardWant && !f.invite && FriendUp(f) && NowSec() - f.wantedAt < kFrInvite; }
static bool FriendFull(const Friend& f) { return (f.is.flags & FF_HOST) && f.is.in >= f.is.most; }
static bool FriendCan(const Friend& f) { return FriendUp(f) && !FriendFull(f) && (FriendInvites(f) || (f.is.flags & FF_PUBLIC)); }  // can you go to them now?
static bool FriendAskable(const Friend& f) {                 // can they be invited?
    return FriendUp(f) && !g_frJoin.state && !(M_.role == MEET_JOIN && (g_lm.byList || M_.code.size() != 6)) && !(M_.role != MEET_NOBODY && LobbyHere() >= LobbyMost());
}
static int FriendWaits(const Friend& f) { return (int)ceil(fmax(0, f.wantAt + kFrWant - NowSec())); }  // seconds until they can be asked again
static void FriendWant(int i) {                              // "may I come?"
    if (i < 0 || i >= (int)g_fr.all.size() || !FriendUp(g_fr.all[i]) || FriendCan(g_fr.all[i]) || FriendWaits(g_fr.all[i]) || g_frJoin.state) return;
    uint32_t n = 0;
    if (!NetRandom(&n, 4)) return;
    g_fr.all[i].want = n ? n : 1, g_fr.all[i].wantAt = NowSec();
    g_fr.next = 0, g_fr.fastTill = NowSec() + 60;
    LOG("friends: you asked one for an invitation (170)");
}
static void FriendInvite(int i) {
    if (i < 0 || i >= (int)g_fr.all.size() || !FriendAskable(g_fr.all[i])) return;
    uint32_t n = 0;
    if (!NetRandom(&n, 4)) return;
    g_fr.all[i].invite = n ? n : 1, g_fr.all[i].inviteAt = NowSec();
    g_fr.next = 0, g_fr.fastTill = NowSec() + 30;
    LOG("friends: you invited one (170)");
}
static std::string FriendSays(const Friend& f) {             // beside their name
    if (FriendHere(f)) return TX("In your lobby");
    if (!FriendOn(f)) return TX("Offline");
    if (f.is.proto != kProtocol) return TX("Other version");
    if (FriendInvites(f)) return TX("Invites you");
    if (FriendWants(f)) return TX("Asks for an invite");
    std::string p = f.is.flags & FF_MENU ? TX("Main menu") : TextPlace(f.is.place);
    if (p.empty()) p = TX("Online");
    if (f.is.flags & FF_HOST) p += "  " + std::to_string(f.is.in) + "/" + std::to_string(f.is.most);
    return p;
}
static std::string FriendWhyNot(const Friend& f) {           // why nothing can be done with them now; "": something can
    if (FriendHere(f)) return TX("You're in the same lobby");
    if (!FriendOn(f)) return TX("They aren't playing right now");
    if (f.is.proto != kProtocol) return TX("Everybody needs the newest version");
    if (FriendFull(f)) return TX("Their lobby is full");
    return "";
}
static std::vector<int> FriendsSorted() {                    // who wants something of you, who is here, who can be joined, online, off; the same order as long as nothing changes
    std::vector<int> v;
    auto rank = [](const Friend& f) { return FriendInvites(f) || FriendWants(f) ? 0 : FriendHere(f) ? 1 : FriendCan(f) ? 2 : FriendOn(f) ? 3 : 4; };
    for (size_t i = 0; i < g_fr.all.size(); i++) v.push_back((int)i);
    std::stable_sort(v.begin(), v.end(), [&](int a, int b) { return rank(g_fr.all[a]) < rank(g_fr.all[b]); });
    return v;
}
static int FriendsOnline() {
    int n = 0;
    for (auto& f : g_fr.all) n += FriendOn(f);
    return n;
}
static bool FriendsInvited() {
    for (auto& f : g_fr.all) if (FriendInvites(f) || FriendWants(f)) return true;
    return false;
}
static void FriendsLook() {                                  // a list of them is open: a little quicker
    const double now = NowSec();
    if (g_fr.fastTill < now + 1 && g_fr.next > now + 1.5) g_fr.next = now + 1.5;
    g_fr.fastTill = std::max(g_fr.fastTill, now + 3);
}

// ==== making friends ====
static bool FrKeys() {
    if (g_fr.have) return true;
    if (!NetRandom(g_fr.secret, 32)) return false;
    crypto_x25519_public_key(g_fr.open, g_fr.secret);
    return g_fr.have = true;
}
static void FrTag(const Friend& f, bool mine, uint32_t number, uint8_t out[8]) {
    uint8_t a[5] = {(uint8_t)(mine == f.low)};
    memcpy(a + 1, &number, 4);
    NetKdf(out, 8, f.key, "H3Linked friends, sign", a, 5);
}
static void FriendsChanged() { g_fr.serial++, g_fr.next = 0; }
static void FrMake() {                                       // both want it: g_who
    FrSeat& s = FS_;
    uint8_t ss[32], none[32] = {};
    if (!FrKeys() || s.key.size() != 32 || s.id.size() != 16 || s.id == g_fr.me) return;
    const uint8_t* theirs = (const uint8_t*)s.key.data();
    crypto_x25519(ss, g_fr.secret, theirs);
    const int way = memcmp(g_fr.open, theirs, 32);
    if (!way || !crypto_verify32(ss, none)) return;
    Friend f;
    f.id = s.id, f.low = way < 0, f.name = LobbyClean(PlayerName(TheirNumber()), 20);
    NetKdf(f.key, 32, ss, "H3Linked friends, both", f.low ? g_fr.open : theirs, 32, f.low ? theirs : g_fr.open, 32);
    crypto_wipe(ss, 32);
    if (const int old = FriendOf(f.id); old >= 0) g_fr.all.erase(g_fr.all.begin() + old);  // again: their side had forgotten
    if (g_fr.all.size() >= kFriendsMost) return NoticeSay(TX("Your friends list is full"), 6);
    g_fr.all.push_back(f);
    s.asked = s.wants = false, s.is = f.id;
    FriendsSave(), FriendsChanged();
    NoticeSay(TF("You and {1} are friends now", {f.name}), 6);
    LOG("friends: you and player %d are friends now (170)", TheirNumber() + 1);
}
enum : uint8_t { FA_NO, FA_NONE, FA_ASKED, FA_WANTS, FA_FRIEND };
static uint8_t FriendSeat(int seat) {                        // how it stands with whoever sits there
    if (!FriendsThere() || seat < 0 || seat >= kMaxPlayers || seat == NameMine()) return FA_NO;
    Who who(SlotOf(seat));
    if (!E.peerSession || FS_.session != E.peerSession) return FA_NO;
    return !FS_.is.empty() ? FA_FRIEND : FS_.asked ? FA_ASKED : FS_.wants ? FA_WANTS : FA_NONE;
}
static void FriendAdd(int seat) {
    const uint8_t how = FriendSeat(seat);
    if ((how != FA_NONE && how != FA_WANTS) || !FrKeys() || g_fr.me.empty()) return;
    Who who(SlotOf(seat));
    To to(g_who);
    FS_.asked = true;
    Wr w;
    w.u8(64), w.u8(1), w.str(std::string((const char*)g_fr.open, 32)), w.str(g_fr.me);
    MsgSend(w.s);
    LOG("friends: you asked player %d", seat + 1);
    if (FS_.wants) FrMake();
}
static void FriendRemove(int i) {
    if (i < 0 || i >= (int)g_fr.all.size()) return;
    const Friend f = g_fr.all[i];
    for (int s = 1; s < kMaxPlayers; s++)
        if (g_frSeat[s].session && g_frSeat[s].is == f.id) { // they're here: their list too
            Who who(s);
            To to(s);
            uint32_t n = 0;
            uint8_t tag[8];
            if (NetRandom(&n, 4)) {
                FrTag(f, true, n, tag);
                Wr w;
                w.u8(64), w.u8(3), w.u32(n), w.str(std::string((const char*)tag, 8));
                MsgSend(w.s);
            }
            FS_.is.clear();
        }
    g_fr.all.erase(g_fr.all.begin() + i);
    if (g_frJoin.id == f.id) g_frJoin = {};
    LOG("friends: you removed one");
    FriendsSave(), FriendsChanged();
}
static bool FriendIs(int seat) { return FriendSeat(seat) == FA_FRIEND; }
static void FriendBanned(int seat) {
    if (!FriendIs(seat)) return;
    Who who(SlotOf(seat));
    FriendRemove(FriendOf(FS_.is));
}
static void FriendTell() {                                   // to g_who: which of our friends they might be
    // nobody's session yet: what they said may be here already, before their first event
    if (E.peerSession && FS_.session != E.peerSession) FS_ = FrSeat(), FS_.session = E.peerSession;
    if (!E.peerSession || FS_.told == g_fr.serial) return;
    uint32_t n = 0;
    if (!NetRandom(&n, 4)) return;
    FS_.told = g_fr.serial;
    To to(g_who);
    std::string tags;
    for (auto& f : g_fr.all) {
        uint8_t tag[8];
        FrTag(f, true, n, tag);
        tags.append((const char*)tag, 8);
    }
    Wr w;
    w.u8(64), w.u8(2), w.u32(n), w.str(tags);
    MsgSend(w.s);
}
static void OnFriendMsg(const std::string& msg) {            // shareditems.inc: ReadMessage
    if (!FriendsThere()) return;
    FriendsLoad();
    Rd r(msg);
    r.u8();
    const uint8_t kind = r.u8();
    if (FS_.session != M.inSession) FS_ = FrSeat(), FS_.session = M.inSession;  // it can be here before their first event
    if (kind == 1) {
        const std::string key = r.str(), id = r.str();
        if (r.bad || key.size() != 32 || id.size() != 16) return;
        const bool news = !FS_.wants;
        FS_.key = key, FS_.id = id, FS_.wants = true;
        if (FS_.asked) return FrMake();
        if (!FS_.is.empty()) return;                         // they've lost their list, and we have ours: both press again, once ours is gone from here
        if (news) NoticeSay(TF("{1} wants to be friends. Press their name on your wrist, under Linked", {PlayerName(TheirNumber())}), 10);
        return;
    }
    const uint32_t n = r.u32();
    const std::string tags = r.str();
    if (r.bad || tags.size() % 8 || tags.size() > 8 * kFriendsMost) return;
    for (size_t i = 0; i < g_fr.all.size(); i++) {
        uint8_t tag[8];
        FrTag(g_fr.all[i], false, n, tag);
        bool in = false;
        for (size_t t = 0; t < tags.size(); t += 8) in |= !memcmp(tags.data() + t, tag, 8);
        if (kind == 2 && FS_.is == g_fr.all[i].id && !in) FS_.is.clear();
        if (!in) continue;
        if (kind == 3) {
            if (FS_.is == g_fr.all[i].id) FS_.is.clear();
            g_fr.all.erase(g_fr.all.begin() + i);
            LOG("friends: player %d isn't your friend any more", TheirNumber() + 1);
            return FriendsSave(), FriendsChanged();
        }
        if (kind == 2) FS_.is = g_fr.all[i].id;
        return;
    }
}

// ==== asking the meeting point ====
static FrNote FriendNote(const Friend& f) {                  // what this one is told now
    FrNote n;
    const bool host = M_.role == MEET_HOST && !M_.stopped;
    n.proto = kProtocol, n.name = g_names.mine, n.place = g_fr.place;
    n.flags = (host && LobbyIsPublic() ? FF_PUBLIC : 0) | (M_.role == MEET_JOIN && !M_.stopped ? FF_GUEST : 0) | (g_atTitle ? FF_MENU : 0);
    const bool come = LobbyIsPublic() || f.invite || (f.answered && f.answered == f.is.ask && !f.why);
    if (host && come && M_.code.size() == 6 && !M_.token.empty()) n.flags |= FF_HOST, n.code = M_.code;
    if (f.invite && M_.role == MEET_JOIN && M_.say == MS_CONNECTED && !g_lm.byList && M_.code.size() == 6) n.flags |= FF_HOST, n.code = M_.code;  // a guest invites into the lobby they're in
    n.invite = f.invite, n.want = f.want;
    if (n.flags & FF_HOST) n.in = (uint8_t)LobbyHere(), n.most = (uint8_t)LobbyMost();
    if (g_frJoin.state == FJ_ASK && g_frJoin.id == f.id) n.ask = g_frJoin.ask;
    n.answer = f.answered, n.why = f.why;
    return n;
}
static bool FriendsQuestion(double now, std::string* b) {    // meet.inc asks one question at a time
    if (!FriendsThere() || !g_fr.loaded || g_fr.all.empty() || now < g_fr.next) return false;
    std::string put, get;
    g_fr.sent.assign(g_fr.all.size(), "");
    for (size_t i = 0; i < g_fr.all.size(); i++) {
        Friend& f = g_fr.all[i];
        uint8_t name[16];
        const std::string p = FrPlain(FriendNote(f));
        if (p != f.said || now - f.saidAt >= kFrAgain) {
            const std::string box = FrSeal(f, p);
            FrName(f, true, name);
            if (!box.empty()) put += (put.empty() ? "" : ",") + ("{\"to\":\"" + GuestHex(std::string((const char*)name, 16)) + "\",\"box\":\"" + box + "\"}"), g_fr.sent[i] = p;
        }
        FrName(f, false, name);
        get += (get.empty() ? "\"" : ",\"") + GuestHex(std::string((const char*)name, 16)) + "\"";
    }
    *b = "{\"put\":[" + put + "],\"get\":[" + get + "]}";
    g_fr.next = now + 15;
    return true;
}
static void FriendsAnswered(int how, const std::string& text, double now) {
    J a;
    const bool json = how == 1 && JParse(text, &a) && a.t == 'o';
    const std::string err = json ? MeetStr(a, "error") : "server";
    if (!err.empty()) {
        if (err == "bad" && !g_fr.notYet) g_fr.notYet = true, LOG("friends: the meeting point doesn't know friends yet");
        g_fr.fails = std::min(g_fr.fails + 1, 6.0);
        g_fr.next = now + (err == "bad" ? 600 : err == "wait" ? 60 : 5 * g_fr.fails);
        return;
    }
    g_fr.notYet = false, g_fr.fails = 0;
    g_fr.pace = (int)fmax(3, fmin(120, MeetNum(a, "wait", 8))), g_fr.idle = (int)fmax(10, fmin(300, MeetNum(a, "idle", 40)));
    if (g_fr.sent.size() == g_fr.all.size())                 // else the list has changed meanwhile: said again
        for (size_t i = 0; i < g_fr.all.size(); i++)
            if (!g_fr.sent[i].empty()) g_fr.all[i].said = g_fr.sent[i], g_fr.all[i].saidAt = now;
    if (const J* l = a.get("got"))
        for (auto& o : l->a) {
            const std::string from = MeetStr(o, "from");
            for (auto& f : g_fr.all) {
                uint8_t name[16];
                FrName(f, false, name);
                if (from != GuestHex(std::string((const char*)name, 16))) continue;
                FrNote n;
                if (!FrOpen(f, MeetStr(o, "box"), &n) || n.stamp < f.is.stamp) break;
                const double age = fmax(0, fmin(600, MeetNum(o, "age", 0)));
                if (n.stamp > f.is.stamp) f.at = now - age;  // the same one: they haven't said anything since
                f.is = n;
                // a name of the mod's own list only counts when it was shown to be theirs, as they became friends
                if (!n.name.empty() && n.name != f.name && SpecialOf(n.name) < 0 && SpecialOf(f.name) < 0) f.name = n.name, FriendsSave();
                break;
            }
        }
    int about = 0;
    for (auto& f : g_fr.all) about += FriendOn(f) && !FriendHere(f);
    g_fr.next = now + (now < g_fr.fastTill || g_frJoin.state == FJ_ASK ? 1.5 : about ? g_fr.pace : g_fr.idle);
}

// ==== a friend wants to come to you ====
static void FriendsAsked(double now) {
    for (auto& f : g_fr.all) {                               // invitations and those who'd like one: ours run out, theirs are said once
        if (f.invite && (now - f.inviteAt > kFrInvite || FriendHere(f))) f.invite = 0, g_fr.next = 0;
        if (f.want && (now - f.wantAt > kFrInvite || FriendHere(f) || FriendInvites(f))) f.want = 0;
        if (f.is.want && f.is.want != f.heardWant && FriendUp(f) && now - f.wantedAt > kFrWant - 30) {
            f.heardWant = f.is.want, f.wantedAt = now;
            LOG("friends: one of them asks for an invitation (170)");
            NoticeSay(g_atTitle ? TF("{1} asks for an invite. Press Linked, then Friends", {f.name}) : TF("{1} asks for an invite. Press Linked on your wrist", {f.name}), 12);
            NoticeSound();
        }
        if (!FriendInvites(f) || f.is.invite == f.heard) continue;
        f.heard = f.is.invite;
        LOG("friends: one of them invites you (170)");
        NoticeSay(g_atTitle ? TF("{1} invites you. Press Linked, then Friends", {f.name}) : TF("{1} invites you. Press Linked on your wrist", {f.name}), 12);
        NoticeSound();
    }
    for (auto& f : g_fr.all) {
        if (!f.is.ask || f.is.ask == f.answered || now - f.at > 75) continue;
        auto answer = [&](uint8_t why) { f.answered = f.is.ask, f.why = why, g_fr.next = 0, g_fr.fastTill = now + 30; };
        if (!f.invite && !LobbyIsPublic()) return answer(FW_CLOSED);
        if (M_.role == MEET_JOIN && !M_.stopped) return answer(f.invite && !g_lm.byList ? FW_NONE : FW_GUEST);  // invited: the code of the lobby you're in
        if (M_.role == MEET_HOST && !M_.stopped) {
            if (M_.code.size() != 6 || M_.token.empty()) return;  // it's on its way
            if (LobbyHere() >= LobbyMost()) return answer(FW_FULL);
            LOG("friends: one of them is joining you (170)");
            NoticeSay(TF("{1} is joining you", {f.name}), 6);
            return answer(FW_NONE);
        }
        if (FriendsLoading() || now - g_fr.settled < 2 || g_pp.left || g_frJoin.state) return;  // not while a level comes: a moment later
        LOG("friends: one of them wants to join you, so your game is a lobby from now on (170)");
        g_out = {}, g_lm.byList = g_lm.open = g_lm.showCode = false;
        MeetGo(MEET_HOST, "", false);
        if (M_.stopped) return MeetDismiss(), answer(FW_CANT);
        g_fr.autoAt = now;
        return;
    }
}

// ==== you want to go to a friend ====
static void FriendJoinEnd(uint8_t why) {
    const std::string who = g_frJoin.who;
    g_frJoin = {};
    g_frJoin.why = why, g_frJoin.who = who, g_frJoin.saidAt = NowSec();
    if (why == FW_NONE) return;
    LOG("friends: joining one came to nothing (%d)", why);
    NoticeSay(why == FW_CLOSED ? TF("{1}'s invite ran out. Ask for another one", {who}) : why == FW_GUEST ? TF("{1} is in somebody else's lobby", {who}) : why == FW_FULL ? TF("{1}'s lobby is full", {who}) :
              why == FW_SILENT ? TF("{1}'s game didn't answer", {who}) : why == FW_GONE ? TX("That didn't work. Go to the main menu and join them there") : TF("That didn't work in {1}'s game", {who}), 8);
}
static void FriendJoin(const std::string& id) {
    const int i = FriendOf(id);
    if (i < 0 || !FriendCan(g_fr.all[i]) || g_frJoin.state) return;
    uint32_t ask = 0;
    if (!NetRandom(&ask, 4)) return;
    g_frJoin = {};
    g_frJoin.id = id, g_frJoin.who = g_fr.all[i].name, g_frJoin.ask = ask ? ask : 1, g_frJoin.at = NowSec(), g_frJoin.state = FJ_ASK;
    g_fr.next = 0;
    LOG("friends: you want to join one, who %s (170)", g_fr.all[i].is.flags & FF_HOST ? "hosts" : "plays alone");
}
static bool FriendsLeave(double now) {                       // out of the level, to the main menu. false: the game wouldn't
    const uint8_t role = M_.role;
    if (role != MEET_NOBODY) PauseLeave(now);
    if (role == MEET_JOIN) return !g_pp.stuck;
    return R.startOk && !FriendsLoading() && LoadScene(kTitleScene, 0, false);  // as the pause menu's own Return To Title does
}
static void FriendsJoining(double now) {
    if (g_frJoin.state == FJ_ASK) {
        const int i = FriendOf(g_frJoin.id);
        if (i < 0) return FriendJoinEnd(FW_NONE);
        const Friend& f = g_fr.all[i];
        const bool answered = f.is.answer == g_frJoin.ask;
        if (answered && f.is.why) return FriendJoinEnd(f.is.why);
        if (answered && (f.is.flags & FF_HOST) && !f.is.code.empty()) {
            g_frJoin.code = f.is.code, g_frJoin.state = FJ_LEAVE, g_frJoin.at = now;
            LOG("friends: their lobby is there");
        } else if (now - g_frJoin.at > 60) return FriendJoinEnd(FW_SILENT);
    }
    if (g_frJoin.state == FJ_LEAVE) {
        if (g_atTitle) {
            // JOINLEAVES_OFF
            if (M_.role != MEET_NOBODY && PieceOn("JOINLEAVES_OFF")) LOG("friends: your own lobby closes, you're going to a friend's (170)"), MeetLeave();
            return void((g_frJoin.state = FJ_MENU, g_frJoin.at = now));
        }
        if (FriendsLoading()) return void(now - g_frJoin.at > 60 ? FriendJoinEnd(FW_GONE) : (void)0);
        NoticeSay(TF("On the way to {1}", {g_frJoin.who}), 6);
        if (!FriendsLeave(now)) return FriendJoinEnd(FW_GONE);
        g_frJoin.played = true;
        g_frJoin.state = FJ_MENU, g_frJoin.at = now;
    } else if (g_frJoin.state == FJ_MENU && now - g_frJoin.at > 90) FriendJoinEnd(FW_GONE);
}
// The main menu is there with everything on it (coopmenu.inc): from here on as after typing the code
static bool FriendJoinGo() {
    if (g_frJoin.state != FJ_MENU || g_pp.left || M_.role != MEET_NOBODY) return false;
    const std::string code = g_frJoin.code;
    g_cm.quick = g_frJoin.played;
    g_frJoin = {};
    g_out = {}, g_lm.byList = g_lm.open = g_lm.showCode = false;
    MeetGo(MEET_JOIN, code, false);
    return true;
}

// How many are in, for the PC's Discord (presence/presence.cs reads the log for it: these words are its)
static void LobbyCountSays() {
    static int was = 0;
    const int is = M_.role == MEET_NOBODY || M_.stopped || (M_.role == MEET_JOIN && M_.say != MS_CONNECTED) ? 0 : LobbyHere() * 100 + LobbyMost();
    if (is == was) return;
    was = is;
    if (is) LOG("in the lobby: %d of %d", is / 100, is % 100);
    else LOG("in the lobby: nobody any more");
}
static void FriendsFrame(double now) {                       // after PauseMenuFrame, which knows whether this is the main menu
    if (!FriendsThere()) return;
    FriendsLoad();
    if (!g_fr.loaded) return;
    EachFriend(FriendTell);
    if (!R.tried) ResolveRun();
    if (FriendsLoading() || !g_fr.settled) g_fr.settled = now;
    if (g_fr.all.empty()) return;
    if (now - g_fr.lookedAt > 3) {
        g_fr.lookedAt = now;
        LobbyResolve();
        const std::string p = LobbyKindPlace();
        if (!p.empty()) g_fr.place = p;                      // between two scenes there's none
    }
    FriendsAsked(now);
    FriendsJoining(now);
    // A lobby that's only there for a friend who never came: gone again, without a word
    if (g_fr.autoAt && (M_.role != MEET_HOST || M_.everUp)) g_fr.autoAt = 0;
    if (g_fr.autoAt && now - g_fr.autoAt > 300 && !MeetSeatsTaken()) {
        g_fr.autoAt = 0;
        LOG("friends: nobody came in five minutes: you play alone again");
        MeetLeave();
    }
}

// ==== the page of friends in the main menu (coopmenu.inc) ====
static int FriendsCount() { return (int)g_fr.all.size(); }
static std::string FriendsHead() {
    if (g_frJoin.state == FJ_ASK) return TF("Joining {1}...", {g_frJoin.who});
    if (g_frJoin.why && NowSec() - g_frJoin.saidAt < 8) return TF("{1} can't be joined right now", {g_frJoin.who});
    return g_fr.all.empty() ? TX("Friends") : TF("Friends ({1} online)", {std::to_string(FriendsOnline())});
}
static bool FriendRow(int k, std::string* name, std::string* says) {
    const std::vector<int> v = FriendsSorted();
    if (k < 0 || k >= (int)v.size()) return false;
    const Friend& f = g_fr.all[v[k]];
    const std::string why = FriendWhyNot(f);
    *name = f.name, *says = FriendSays(f);
    if (g_frJoin.state) return false;
    if (FriendCan(f)) return *says += "     " + std::string(TX("Join")), true;
    if (FriendOn(f) && !why.empty()) return *says = why, false;
    if (FriendWants(f)) return *says += "     " + std::string(f.invite ? TX("Invited") : TX("Invite")), !f.invite;
    if (!FriendUp(f)) return false;
    return *says += "     " + (FriendWaits(f) ? TF("Asked ({1} s)", {std::to_string(FriendWaits(f))}) : std::string(TX("Ask for an Invite"))), !FriendWaits(f);
}
static void FriendRowGo(int k) {
    const std::vector<int> v = FriendsSorted();
    if (k < 0 || k >= (int)v.size()) return;
    const Friend& f = g_fr.all[v[k]];
    if (FriendCan(f)) FriendJoin(std::string(f.id));
    else if (FriendWants(f)) FriendInvite(v[k]);
    else FriendWant(v[k]);
}
