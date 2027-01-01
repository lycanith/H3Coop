// meet.inc: finding each other through the meeting point, so that nobody has to know anybody's address
// "The detour" is Cloudflare's TURN server, for when there's no direct way
#include <juice/juice.h>
#include <sys/stat.h>

// The one server the mod talks to
static const char kMeetUrl[] = "https://h3coop-meet.lycanitha.workers.dev/v1/";
static bool MeetOffSwitch() {
    static const bool off = TEST_SWITCH("MEET_OFF");
    return off;
}

// ==== small things ====
static std::string MeetQuote(const std::string& s) {
    std::string r = "\"";
    for (unsigned char c : s) {
        char t[8];
        if (c == '"' || c == '\\') r += '\\', r += (char)c;
        else if (c < 32) snprintf(t, sizeof(t), "\\u%04x", c), r += t;
        else r += (char)c;
    }
    return r + '"';
}
static std::string MeetStr(const J& o, const char* key) {  // a JSON text without its quotes; not a text: ""
    const J* j = o.get(key);
    std::string r;
    if (!j || j->t != 'v' || j->v.size() < 2 || j->v[0] != '"') return r;
    for (size_t i = 1; i + 1 < j->v.size(); i++) {
        char c = j->v[i];
        if (c != '\\') {
            r += c;
            continue;
        }
        if (++i + 1 >= j->v.size()) break;
        switch (j->v[i]) {
            case 'n': r += '\n'; break;
            case 'r': r += '\r'; break;
            case 't': r += '\t'; break;
            case 'u':
                if (i + 5 < j->v.size()) r += (char)strtol(j->v.substr(i + 1, 4).c_str(), nullptr, 16);
                i += 4;
                break;
            default: r += j->v[i];
        }
    }
    return r;
}
static double MeetNum(const J& o, const char* key, double none) {
    const J* j = o.get(key);
    if (!j || j->t != 'v' || j->v.empty() || !(isdigit((unsigned char)j->v[0]) || j->v[0] == '-')) return none;
    double d = atof(j->v.c_str());
    return isfinite(d) ? d : none;
}
static int MeetInt(const J& o, const char* key, int none) {  // kept to what an int holds, whatever the server says
    return (int)fmax(-1e9, fmin(1e9, MeetNum(o, key, none)));
}
static bool MeetUnhex(const std::string& s, uint8_t* out, size_t n) {
    if (s.size() != n * 2) return false;
    for (size_t i = 0; i < n; i++) {
        unsigned v;
        if (!isxdigit((unsigned char)s[2 * i]) || !isxdigit((unsigned char)s[2 * i + 1]) || sscanf(s.c_str() + 2 * i, "%2x", &v) != 1) return false;
        out[i] = (uint8_t)v;
    }
    return true;
}
static std::string MeetRandomText(size_t n) {  // letters and digits; "" without good random numbers
    static const char k[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    uint8_t b[64];
    if (n > sizeof(b) || !NetRandom(b, n)) return "";
    std::string s;
    for (size_t i = 0; i < n; i++) s += k[b[i] & 63];
    return s;
}

// ==== one question at a time, over HTTPS, through the game's own UnityWebRequest ====
static struct {
    bool tried = false, ok = false;
    Il2CppClass *Req = nullptr, *Up = nullptr, *Down = nullptr, *Byte = nullptr;
    const MethodInfo *ctor = nullptr, *upCtor = nullptr, *downCtor = nullptr, *header = nullptr, *timeout = nullptr, *send = nullptr,
                     *done = nullptr, *result = nullptr, *handler = nullptr, *text = nullptr, *dispose = nullptr;
} MA;
static bool MeetApi() {
    if (MA.tried) return MA.ok;
    MA.tried = true;
    MA.Req = FindClass("UnityEngine.Networking", "UnityWebRequest");
    MA.Up = FindClass("UnityEngine.Networking", "UploadHandlerRaw");
    MA.Down = FindClass("UnityEngine.Networking", "DownloadHandlerBuffer");
    MA.Byte = FindClass("System", "Byte");
    Il2CppClass* Handler = FindClass("UnityEngine.Networking", "DownloadHandler");
    MA.ctor = FindMethod(MA.Req, ".ctor", 4);
    MA.upCtor = FindMethod(MA.Up, ".ctor", 1);
    MA.downCtor = FindMethod(MA.Down, ".ctor", 0);
    MA.header = FindMethod(MA.Req, "SetRequestHeader", 2);
    MA.timeout = FindMethod(MA.Req, "set_timeout", 1);
    MA.send = FindMethod(MA.Req, "SendWebRequest", 0);
    MA.done = FindMethod(MA.Req, "get_isDone", 0);
    MA.result = FindMethod(MA.Req, "get_result", 0);
    MA.handler = FindMethod(MA.Req, "get_downloadHandler", 0);
    MA.text = FindMethod(Handler, "get_text", 0);
    MA.dispose = FindMethod(MA.Req, "Dispose", 0);
    MA.ok = MA.Byte && MA.ctor && MA.upCtor && MA.downCtor && MA.header && MA.timeout && MA.send && MA.done && MA.result && MA.handler &&
            MA.text && MA.dispose && il2cpp_array_new && il2cpp_object_new;
    LOG("joining by code: asking the meeting point %s", MA.ok ? "available" : "missing");
    return MA.ok;
}
static Pin g_meetReq;
static bool MeetAskStart(const char* what, const std::string& body) {
    if (!MeetApi()) return false;
    Il2CppObject* down = il2cpp_object_new(MA.Down);
    if (!down || !SafeCall(MA.downCtor, down, nullptr, "making a question for the meeting point")) return false;
    void* bytes = il2cpp_array_new(MA.Byte, body.size());
    if (!bytes) return false;
    memcpy((char*)bytes + 0x20, body.data(), body.size());
    void* ua[1] = {bytes};
    Il2CppObject* up = il2cpp_object_new(MA.Up);
    if (!up || !SafeCall(MA.upCtor, up, ua, "making a question for the meeting point")) return false;
    Il2CppObject* req = il2cpp_object_new(MA.Req);
    void* ca[4] = {il2cpp_string_new((std::string(kMeetUrl) + what).c_str()), il2cpp_string_new("POST"), down, up};
    if (!req || !SafeCall(MA.ctor, req, ca, "making a question for the meeting point")) return false;
    g_meetReq = req;
    int secs = 10;
    void *h1[2] = {il2cpp_string_new("Content-Type"), il2cpp_string_new("application/json")},
         *h2[2] = {il2cpp_string_new("User-Agent"), il2cpp_string_new("H3Coop/" H3COOP_VERSION)}, *ta[1] = {&secs};
    SafeCall(MA.header, req, h2, "saying who asks the meeting point");  // refused: Unity's own name goes with it
    bool ok = SafeCall(MA.header, req, h1, "asking the meeting point") &&
              SafeCall(MA.timeout, req, ta, "asking the meeting point") && SafeCall(MA.send, req, nullptr, "asking the meeting point");
    if (!ok) {
        SafeCall(MA.dispose, req, nullptr, "ending a question");
        g_meetReq = nullptr;
    }
    return ok;
}
// 0: no answer yet; 1: answered (*text); -1: nobody reached
static int MeetAskPoll(std::string* text) {
    Il2CppObject* req = g_meetReq;
    if (!req) return -1;
    Il2CppObject* d = SafeInvoke(MA.done, req, nullptr, "asking the meeting point");
    if (d && !BoxedTrue(d)) return 0;
    int how = -1;
    if (d)
        if (Il2CppObject* r = SafeInvoke(MA.result, req, nullptr, "asking the meeting point")) {
            int res = *(int*)((char*)r + 0x10);  // 1 all right, 2 no connection, 3 an answer that says no, 4 unreadable
            Il2CppObject* h = res == 1 || res == 3 ? SafeInvoke(MA.handler, req, nullptr, "reading the answer") : nullptr;
            if (Il2CppObject* s = h ? SafeInvoke(MA.text, h, nullptr, "reading the answer") : nullptr) *text = ManagedToUtf8((Il2CppString*)s), how = 1;
        }
    SafeCall(MA.dispose, req, nullptr, "ending a question");
    g_meetReq = nullptr;
    return how;
}

// ==== libjuice: one agent for each friend ====
struct MeetTurn {  // the detour's login, for when there's no direct way
    std::string host, user, pass;
    std::vector<int> ports;
};
struct MeetLink {
    juice_agent_t* agent = nullptr;
    uint32_t serial = 0;
    int seat = 0, port = 0;
    bool detour = false;                     // nothing goes to them, or comes from them, but by the detour
    int step = 0, err = 0;                   // couldn't be started: where, and what the system said
    int ready = 0, state = 0, gathered = 0;  // atomic: written on libjuice's threads; ready 1 started, -1 couldn't
    std::string remote, ufrag, pwd;
    MeetTurn turn;
};
struct MeetPacket {
    uint32_t serial;
    uint16_t len;
    uint8_t seat, d[kNetWire];
};
static const uint32_t kMeetQueue = 2048;  // the oldest go first. a level load of 14 s with two friends is 1,800
static MeetPacket g_meetQ[kMeetQueue];
static uint32_t g_meetQHead = 0, g_meetQTail = 0, g_meetQLost = 0;
static pthread_mutex_t g_meetQLock = PTHREAD_MUTEX_INITIALIZER;

// these three run on libjuice's thread, with its lock held: only write something down
static void MeetOnState(juice_agent_t*, juice_state_t s, void* p) { __atomic_store_n(&((MeetLink*)p)->state, (int)s, __ATOMIC_RELEASE); }
static void MeetOnGathered(juice_agent_t*, void* p) { __atomic_store_n(&((MeetLink*)p)->gathered, 1, __ATOMIC_RELEASE); }
static void MeetOnRecv(juice_agent_t*, const char* d, size_t n, void* p) {
    if (n < 1 || n > kNetWire) return;
    MeetLink* l = (MeetLink*)p;
    pthread_mutex_lock(&g_meetQLock);
    if (g_meetQHead - g_meetQTail >= kMeetQueue) g_meetQTail++, g_meetQLost++;
    MeetPacket& q = g_meetQ[g_meetQHead++ % kMeetQueue];
    q.serial = l->serial;
    q.seat = (uint8_t)l->seat;
    q.len = (uint16_t)n;
    memcpy(q.d, d, n);
    pthread_mutex_unlock(&g_meetQLock);
}
static void* MeetStartThread(void* p) {
    MeetLink* l = (MeetLink*)p;
    juice_set_log_level(JUICE_LOG_LEVEL_NONE);  // it would print addresses
    juice_config_t c;
    memset(&c, 0, sizeof(c));
    c.concurrency_mode = JUICE_CONCURRENCY_MODE_POLL;
    c.relay_only = l->detour && !TEST_SWITCH("DETOURONLY_OFF");
    if (!TEST_SWITCH("MEET_NOSTUN") && !l->detour) c.stun_server_host = "stun.cloudflare.com", c.stun_server_port = 3478;
    juice_turn_server_t t;
    memset(&t, 0, sizeof(t));
    if (!l->turn.host.empty() && !l->turn.ports.empty()) {
        t.host = l->turn.host.c_str(), t.username = l->turn.user.c_str(), t.password = l->turn.pass.c_str();
        t.port = (uint16_t)l->turn.ports[l->port % l->turn.ports.size()];
        c.turn_servers = &t, c.turn_servers_count = 1;
    }
    c.cb_state_changed = MeetOnState;
    c.cb_gathering_done = MeetOnGathered;
    c.cb_recv = MeetOnRecv;
    c.user_ptr = l;
    errno = 0;
    l->step = 1;
    juice_agent_t* a = juice_create(&c);
    bool ok = a && !juice_set_local_ice_attributes(a, l->ufrag.c_str(), l->pwd.c_str());
    if (ok && !l->remote.empty()) {  // the host: the friend spoke first
        l->step = 2;
        ok = !juice_set_remote_description(a, l->remote.c_str());
        if (ok) juice_set_remote_gathering_done(a);
    }
    l->agent = a;
    if (ok) l->step = 3, ok = !juice_gather_candidates(a);
    l->err = errno;
    __atomic_store_n(&l->ready, ok ? 1 : -1, __ATOMIC_RELEASE);
    return nullptr;
}
static void* MeetEndThread(void* p) {  // waits for libjuice's threads, so never on the game's
    MeetLink* l = (MeetLink*)p;
    while (!__atomic_load_n(&l->ready, __ATOMIC_ACQUIRE)) usleep(2000);
    if (l->agent) juice_destroy(l->agent);
    delete l;
    return nullptr;
}
static bool MeetThread(void* (*run)(void*), MeetLink* l) {
    pthread_t t;
    if (pthread_create(&t, nullptr, run, l)) return false;
    pthread_detach(t);
    return true;
}
static MeetLink* MeetLinkNew(int seat, const std::string& remote, const MeetTurn& turn, int port, bool detour) {
    static uint32_t serial = 0;
    MeetLink* l = new MeetLink();
    l->serial = ++serial;
    l->seat = seat;
    l->port = port;
    l->detour = detour;
    l->remote = remote;
    l->turn = turn;
    l->ufrag = MeetRandomText(8);
    l->pwd = MeetRandomText(28);
    if (l->ufrag.empty() || l->pwd.empty() || !MeetThread(MeetStartThread, l)) l->ready = -1;
    return l;
}
static void MeetLinkEnd(MeetLink*& l) {
    if (l && !MeetThread(MeetEndThread, l)) LOG("a connection couldn't be ended; left as it is");
    l = nullptr;
}
static bool MeetLinkUp(const MeetLink* l) {
    if (!l || __atomic_load_n(&l->ready, __ATOMIC_ACQUIRE) != 1) return false;
    int s = __atomic_load_n(&l->state, __ATOMIC_ACQUIRE);
    return s == JUICE_STATE_CONNECTED || s == JUICE_STATE_COMPLETED;
}
static bool MeetLinkDead(const MeetLink* l) {
    return l && (__atomic_load_n(&l->ready, __ATOMIC_ACQUIRE) < 0 || __atomic_load_n(&l->state, __ATOMIC_ACQUIRE) == JUICE_STATE_FAILED);
}

// ==== where it stands ====
enum : uint8_t { MEET_NOBODY, MEET_HOST, MEET_JOIN };
enum MeetSay : uint8_t {
    MS_NONE, MS_ASKING, MS_WAITING, MS_CONNECTING, MS_HARD, MS_CONNECTED, MS_LOST,  // under way
    MS_BADCODE, MS_FULL, MS_VERSION, MS_TRIES, MS_GONE, MS_OLDCODE, MS_NOTHERE,      // over: the player has to do something
    MS_NONET, MS_SERVER,                                                            // goes on trying
    MS_AWAY, MS_NODETOUR,                                                           // over: the host sent you away; a public lobby, and no detour left
    MS_COUNT
};
static const char* const kMeetLog[MS_COUNT] = {"nothing", "asking for a room", "waiting for the friend", "connecting", "no direct way yet, still trying",
    "connected", "the connection was lost, trying again", "wrong or old code", "the room is full", "the friend has another version", "too many tries",
    "the friend's game is gone", "nobody came", "not possible in this game", "the meeting point can't be reached", "the meeting point has a problem",
    "the host sent you away", "no detour for a public lobby"};
struct MeetSeat {
    MeetLink* link = nullptr;
    std::string secret, ice;  // ice: how to reach us, for the friend
    std::string id;           // the host: who sits there, 16 bytes (guests.inc, LobbyLastingId)
    MeetTurn turn;
    int n = 0, tries = 0;     // n: which of the friend's tries this link answers (host)
    int missed = 0;           // tries in a row that led nowhere: the next one waits longer
    int closed = 0;           // of them, how many couldn't even be started here: that's this PC, not the way
    bool sent = false, told = false, wasUp = false;
    bool detour = false;      // they came from the list of public lobbies (or we did): by the detour only
    double lonely = 0;        // since when there's no way to them (LobbySeats)
    uint8_t way = 0;          // how the friend is reached: 1 directly, 2 in the same home, 3 by the detour
    double since = 0, sentAt = 0, toldAt = 0, upAt = 0, again = 0;
};
struct Meet {
    uint8_t role = MEET_NOBODY, say = MS_NONE;
    bool wayGone[kMaxPlayers] = {};  // there was a way to them, and it's dead: 30 s without an answer (libjuice)
    bool returned = false;  // you were in this lobby before (your game was closed meanwhile)
    bool banned = false;      // with MS_AWAY: for good
    bool stopped = false, back = false, rejoin = false, everUp = false, busy = false;
    std::string code, token, theirs;  // theirs: the version the host has
    std::string room, lobby;  // joined from the list: the room's own name, in the place of a code we're never told; the id we join by
    std::string listId;       // ...kept: going back works by it when our seat is gone
    bool listTried = false;
    bool shown = false;       // the host: in the list, says the meeting point
    double shownAt = 0, wait = 12;  // ...when it said so, and how often to ask while nobody is in
    std::string away[kMaxPlayers];  // a seat's secret: sent away or given up here, the meeting point may not know yet
    int seat = 0, fails = 0, renews = 0, askWhat = 0, askN[kMaxPlayers] = {};
    double byeAt = -1e9;  // when the friend said they're off (MeetGoodbye)
    double open = 600;  // how long the code is good, in seconds, by what the meeting point said last
    double heard = 0, quiet = 0;  // the host: when the meeting point last answered; the joiner: how long ago the host asked it, when it answered last
    double nextAsk = 0, lastAsk = 0, begun = 0, apart = 0, asking = 0, waitUntil = 0, groupAt = 0, savedAt = 0;
    MeetSeat s[kMaxPlayers];
};
static Meet M_;
enum { MQ_HOST = 1, MQ_JOIN, MQ_SYNC, MQ_LEAVE, MQ_SEAT, MQ_PUBLIC, MQ_LOBBIES, MQ_FRIENDS };  // from MQ_SEAT on: lobby.inc's
static const char* const kMeetPaths[] = {"", "host", "join", "sync", "leave", "leave", "public", "lobbies", "friends"};
static std::string g_meetMe, g_meetGroup, g_meetLeaveCode, g_meetLeaveToken;
static bool g_meetGroupBad = false;
static uint32_t g_meetSerial = 0, g_meetAskSerial = 0;  // an answer that comes after you chose something else
static int g_meetAskWhat = 0;                           // what is being asked, and about which room, whatever was chosen since
static std::string g_meetAskCode;
static bool MeetSeatsTaken();
static bool LobbyQuestion(double now, int* what, std::string* body);  // lobby.inc: something of its own to ask?
static void LobbyAnswered(int what, int how, const std::string& text, double now);
static bool FriendsQuestion(double now, std::string* body);  // friends.inc: notes to and from friends
static void FriendsAnswered(int how, const std::string& text, double now);
// Which room: its code, or its own name (64 letters) for who came from the list
static const std::string& MeetRoom() { return M_.room.empty() ? M_.code : M_.room; }
static std::string MeetWhere(const std::string& room) { return (room.size() == 64 ? "\"room\":" : "\"code\":") + MeetQuote(room); }
static bool MeetFree() {  // the host: is there a place left?
    int n = 0;
    for (auto& s : M_.s) n += !s.secret.empty();
    return n < PlayJoiners();
}

// How many new codes a host gets with nobody coming
static int MeetRenews() {
    static const int n = TEST_SWITCH("MEET_NOSTUN") ? 3 : 18;
    return n;
}
static void MeetSays(uint8_t s) {
    if (M_.say == s) return;
    M_.say = s;
    LOG("joining by code: %s", kMeetLog[s]);
}

// ==== what is kept: h3coop-room.txt beside the log ====
// into it after a crash
static struct { uint8_t role = 0; std::string code, token, lobby; long long at = 0; } g_meetOld;  // lobby: its number in the list, if we came by that
static bool LobbyBackOn() { static const bool off = TEST_SWITCH("LOBBYBACK_OFF"); return !off; }
static std::string MeetPath(const char* name) { return std::string(g_dataDir) + "/" + name; }
static std::string MeetFile(const char* name) {
    std::string t;
    if (!g_dataDir[0]) return t;
    if (FILE* f = fopen(MeetPath(name).c_str(), "rb")) {
        char b[2048];
        t.assign(b, fread(b, 1, sizeof(b), f));
        fclose(f);
    }
    return t;
}
static std::string MeetLine(const std::string& all, const char* key) {
    std::string k = std::string("\n") + key + "=", t = "\n" + all;
    size_t at = t.find(k);
    if (at == std::string::npos) return "";
    at += k.size();
    size_t end = t.find_first_of("\r\n", at);
    return t.substr(at, end == std::string::npos ? end : end - at);
}
static void MeetSave() {
    if (!g_dataDir[0]) return;
    std::string path = MeetPath("h3coop-room.txt"), tmp = path + ".new";
    FILE* f = fopen(tmp.c_str(), "wb");
    if (!f) return;
    chmod(tmp.c_str(), 0600);
    fprintf(f, "# H3Coop's own: to get back to your friend after a crash. Not for anybody else.\nme=%s\nrole=%d\ncode=%s\ntoken=%s\nlobby=%s\nat=%lld\nproto=%d\n",
            g_meetMe.c_str(), g_meetOld.role, g_meetOld.code.c_str(), g_meetOld.token.c_str(), g_meetOld.lobby.c_str(), g_meetOld.at, kProtocol);
    bool ok = !ferror(f);
    ok = !fclose(f) && ok;
    if (ok) rename(tmp.c_str(), path.c_str());
    else remove(tmp.c_str());
}
static bool ClassFile(int32_t seed, std::string* cls, bool write) {  // run.inc: which class you had in that run, for after a crash
    if (!write) {
        const std::string t = MeetFile("h3coop-class.txt");
        *cls = MeetLine(t, "class");
        return !cls->empty() && atoll(MeetLine(t, "run").c_str()) == seed;
    }
    FILE* f = g_dataDir[0] && cls->size() < 1000 && cls->find_first_of("\r\n") == std::string::npos ? fopen(MeetPath("h3coop-class.txt").c_str(), "wb") : nullptr;
    if (!f) return false;
    fprintf(f, "# H3Coop's own: the class you had, for coming back after a crash.\nrun=%d\nclass=%s\n", seed, cls->c_str());
    return !fclose(f);
}
static void MeetRemember(double now) {
    g_meetOld.role = M_.role;
    g_meetOld.code = MeetRoom();
    g_meetOld.token = M_.role == MEET_HOST ? M_.token : "";
    g_meetOld.lobby = M_.role == MEET_JOIN ? M_.listId : "";
    g_meetOld.at = (long long)time(nullptr);
    M_.savedAt = now;
    MeetSave();
}
static void MeetForgetRoom() {
    g_meetOld.role = 0;
    g_meetOld.code.clear();
    g_meetOld.token.clear();
    g_meetOld.lobby.clear();
    g_meetOld.at = 0;
    MeetSave();
}
// again at every Host or Join: typed in anew while the game runs, it counts at once
static void MeetReadGroup() {
    std::string g = MeetFile("h3coop-group.txt");
    while (!g.empty() && (unsigned char)g.back() <= 32) g.pop_back();
    if (g == g_meetGroup) return;
    g_meetGroup = g;
    g_meetGroupBad = false;
}
static void MeetLoad() {
    static bool done = false;
    if (done) return;
    done = true;
    std::string t = MeetFile("h3coop-room.txt");
    g_meetMe = MeetLine(t, "me");
    uint8_t b[16];
    if (!MeetUnhex(g_meetMe, b, 16)) {
        g_meetMe.clear();
        if (NetRandom(b, 16))
            for (uint8_t x : b) {
                char h[4];
                snprintf(h, sizeof(h), "%02x", x);
                g_meetMe += h;
            }
    }
    g_meetOld.role = (uint8_t)atoi(MeetLine(t, "role").c_str());
    g_meetOld.code = MeetLine(t, "code");
    g_meetOld.token = MeetLine(t, "token");
    g_meetOld.lobby = MeetLine(t, "lobby");
    g_meetOld.at = atoll(MeetLine(t, "at").c_str());
    if (atoi(MeetLine(t, "proto").c_str()) != kProtocol) g_meetOld.at = 0;  // updated since: the room is of the old version
    // the group's password for the detour
    MeetReadGroup();
    LOG("joining by code: %s, the group's password for the detour is %s", MeetOffSwitch() ? "off (MEET_OFF)" : "on",
        g_meetGroup.empty() ? "not set (not needed: the detour is there for everybody while the meeting point allows it)" : "set");
}
// Whether there's a game to go back to: 0 no, or the role you had
static uint8_t MeetCanReturn() {
    long long age = (long long)time(nullptr) - g_meetOld.at;
    if ((g_meetOld.code.size() != 6 && g_meetOld.code.size() != 64) || age < 0 || age > 6 * 3600 - 300) return MEET_NOBODY;
    if (g_meetOld.role == MEET_HOST) return g_meetOld.token.empty() ? MEET_NOBODY : MEET_HOST;
    return g_meetOld.role == MEET_JOIN ? MEET_JOIN : MEET_NOBODY;
}

// ==== the game's side: packets ====
static bool CameBack() { return M_.returned || M_.role == MEET_NOBODY; }  // run.inc
static bool MeetReady() { return M_.role == MEET_JOIN && M_.seat && MeetLinkUp(M_.s[M_.seat].link); }
static bool MeetPeer(sockaddr_in* to) {  // the joiner: where the host is, once there's a way
    if (!MeetReady()) return false;
    *to = SeatAddr(M_.seat);
    return true;
}
static void MeetTx(int seat, const uint8_t* p, size_t n) {
    if (seat < 1 || seat >= kMaxPlayers || !MeetLinkUp(M_.s[seat].link)) return;
    juice_send(M_.s[seat].link->agent, (const char*)p, n);  // refused, when the system's buffer is full: as a packet lost on the way
}
static bool MeetRx(uint8_t* out, size_t* n, sockaddr_in* from) {
    for (;;) {
        pthread_mutex_lock(&g_meetQLock);
        bool any = g_meetQHead != g_meetQTail;
        uint32_t serial = 0;
        int seat = 0;
        if (any) {
            MeetPacket& q = g_meetQ[g_meetQTail++ % kMeetQueue];
            serial = q.serial, seat = q.seat, *n = q.len;
            memcpy(out, q.d, q.len);
        }
        pthread_mutex_unlock(&g_meetQLock);
        if (!any) return false;
        if (seat < 1 || seat >= kMaxPlayers || !M_.s[seat].link || M_.s[seat].link->serial != serial) continue;  // from an earlier try
        *from = SeatAddr(seat);
        return true;
    }
}

// ==== starting and ending ====
static void MeetDropLink(MeetSeat& s) {
    MeetLinkEnd(s.link);
    s.ice.clear();
    s.sent = s.told = false;
    s.since = s.sentAt = s.toldAt = s.upAt = 0;
    s.way = 0;
}
// keep: a guest by code who only quits keeps their seat there for a while: the code may be too old by now, the seat isn't
static std::string g_keptRoom, g_keptToken;  // that seat: given up when they press Stop or go elsewhere
static void MeetGiveUpKept() {
    if (!g_keptToken.empty() && g_meetLeaveToken.empty()) g_meetLeaveCode = g_keptRoom, g_meetLeaveToken = g_keptToken;
    g_keptRoom.clear(), g_keptToken.clear();
}
enum : uint8_t { OUT_NONE, OUT_KICKED, OUT_BANNED, OUT_LOST, OUT_CLOSED };
static struct { uint8_t why = OUT_NONE; std::string who; bool said = false; double next = 0; } g_out;
static void OutNote(bool banned);  // pausemenu.inc
static void MeetClear(bool keep = false) {
    for (auto& s : M_.s) MeetDropLink(s);
    g_hostBye = 0;
    if (keep && M_.role == MEET_JOIN && M_.room.empty() && !M_.token.empty() && LobbyBackOn()) g_keptRoom = MeetRoom(), g_keptToken = M_.token;
    else if (!M_.token.empty()) g_meetLeaveCode = MeetRoom(), g_meetLeaveToken = M_.token;  // told when the way is free
    M_ = Meet();
    g_meetSerial++;
}
// Off, and the friend hears it at once instead of noticing a silence
struct ByePacket { char magic[4]; uint32_t session; uint8_t host, pad[3]; };
static ByePacket MeetBye() { return {{'H', '3', 'D', '1'}, g_mySession, (uint8_t)IsHost(), {}}; }
static void MeetGoodbye() {
    if (!NetLive(g_link)) return;
    ByePacket p = MeetBye();
    NetFlush();
    for (int i = 0; i < 3; i++) NetSendNow(&p, sizeof(p), false);
}
static uint8_t g_byeHeard = 0;  // a bit per slot
static void NoteSessionGone(uint32_t id);  // sync.inc
static bool OnGoodbye(const char* buf, size_t n) {  // acted on in MeetFrame, not in the middle of reading packets
    if (n != sizeof(ByePacket) || memcmp(buf, "H3D1", 4)) return false;
    g_byeHeard |= 1 << g_who;
    uint32_t session;
    memcpy(&session, buf + 4, 4);
    NoteSessionGone(session);  // a packet of theirs may still be on its way round by the host
    return true;
}
static void ForgetFriend();  // h3coop.cpp: the one of g_who
static void MeetFriendOff(double now) {  // g_who's game said goodbye
    if (M_.role == MEET_NOBODY || M_.stopped) return;
    const int was = g_who;
    const bool all = FromHost();  // a joiner whose host is gone has nobody left
    LOG("player %d has left: they quit to the title, or closed the lobby", TheirNumber() + 1);
    NoticeLeft(TheirNumber());
    if (!IsHost() && !all) return ForgetFriend();  // another guest: the host has the connection
    for (int k = 0; k < kMaxPlayers; k++) {
        MeetSeat& s = M_.s[k];
        if (!s.link || (!all && k != g_who)) continue;
        MeetDropLink(s);
        s.again = now + 1;
    }
    EachFriend([&] { if (all || g_who == was) ForgetFriend(); });
    for (auto& r : g_link.rows)
        if (all || r.player == was) NetWipeRow(r);  // a host keeps the row of a friend who may only be out for a moment: this one isn't
    M_.byeAt = M_.apart = now;
    if (M_.role == MEET_JOIN) g_hostBye = now;
    if (M_.role == MEET_JOIN) MeetSays(MS_GONE);  // a host sees the seat go free, and their code again
}
static void CoopRole(int mode);  // h3coop.cpp: who hosts, from now on
// The player chose in the menu. code: what they typed (joining). back: the game they were in before
static void MeetGo(uint8_t role, const std::string& code, bool back) {
    std::string oldCode = g_meetOld.code, oldToken = g_meetOld.token, oldList = g_meetOld.lobby;
    g_out = {};
    MeetClear();
    MeetReadGroup();
    if (!back && g_meetOld.role == MEET_HOST && !oldToken.empty() && g_meetLeaveToken.empty())
        g_meetLeaveCode = oldCode, g_meetLeaveToken = oldToken;  // quit to the title before: that room closes now
    if (back) g_keptRoom.clear(), g_keptToken.clear();
    else MeetGiveUpKept();
    if (back && g_meetLeaveCode == oldCode) g_meetLeaveCode.clear(), g_meetLeaveToken.clear();
    M_.role = role;
    M_.back = M_.returned = back;
    M_.begun = M_.apart = NowSec();
    if (back) M_.listId = oldList;
    if (back && oldCode.size() == 64) M_.room = oldCode;
    else M_.code = back ? oldCode : code;
    if (back && role == MEET_HOST) M_.token = oldToken;
    CoopRole(role == MEET_HOST ? Config::HOST : Config::JOIN);
    if (MeetOffSwitch() || g_meetMe.empty() || !MeetApi()) {
        M_.stopped = true;
        MeetSays(MS_NOTHERE);
        return;
    }
    MeetSays(role == MEET_HOST ? MS_ASKING : MS_CONNECTING);
}
static void MeetLeave() {  // off, and forgotten: nobody can join
    MeetClear();
    MeetGiveUpKept();
    MeetForgetRoom();
    CoopRole(Config::OFF);
}
static void MeetDismiss() {  // it had ended by itself, and the player has read why
    MeetClear();
    CoopRole(Config::OFF);
}
// 0.65 Being sent away only stopped the links and waited for an OK on the main menu's page
static void MeetStop(uint8_t why) {  // it can't go on by itself
    for (auto& s : M_.s) MeetDropLink(s);
    M_.stopped = true;
    M_.token.clear();
    MeetSays(why);
}

// ==== answers ====
static void MeetReadTurn(const J& o, MeetTurn& t) {
    const J* j = o.get("turn");
    if (!j) return;
    if (j->t != 'o') {  // run out, or never had one: a new one is asked for with the group's password
        t = MeetTurn();
        return;
    }
    MeetTurn r;
    r.host = MeetStr(*j, "host"), r.user = MeetStr(*j, "user"), r.pass = MeetStr(*j, "pass");
    if (const J* p = j->get("ports"))
        for (auto& x : p->a) {
            int v = atoi(x.v.c_str());
            if (v > 0 && v < 65536 && r.ports.size() < 8) r.ports.push_back(v);
        }
    if (!r.host.empty() && !r.user.empty() && !r.ports.empty()) t = r;
}
static bool MeetSecret(int seat, const std::string& secret) {  // true: it's a new one
    MeetSeat& s = M_.s[seat];
    uint8_t key[32];
    if (secret == s.secret || !MeetUnhex(secret, key, 32)) return false;
    MeetDropLink(s);
    s.secret = secret;
    s.id.clear();
    s.n = 0;
    s.detour = false;
    s.lonely = 0;
    NetSetSeatKey(g_link, seat, key);
    crypto_wipe(key, 32);
    return true;
}
static void MeetOnHostSync(const J& a, double now) {
    const J* seats = a.get("seats");
    if (!seats || seats->t != 'a') return;
    bool here[kMaxPlayers] = {};
    for (auto& o : seats->a) {
        int k = MeetInt(o, "seat", 0), n = MeetInt(o, "n", 0);
        if (k < 1 || k >= kMaxPlayers) continue;
        if (!M_.away[k].empty() && MeetStr(o, "secret") == M_.away[k]) continue;  // sent away a moment ago
        here[k] = true;
        MeetSeat& s = M_.s[k];
        if (MeetSecret(k, MeetStr(o, "secret"))) {
            LOG("joining by code: a friend has the code (player %d); asked for that %.0f s before this", k, M_.heard ? now - M_.heard : 0);
            M_.apart = now;
        }
        if (const J* d = o.get("detour"); d && d->v == "true" && !s.detour) {
            s.detour = true;
            LOG("joining by code: player %d came from the list: by the detour only", k);
        }
        MeetReadTurn(o, s.turn);
        std::string ice = MeetStr(o, "ice");
        if (s.link && M_.askN[k] == s.n && M_.askN[k]) s.sent = true, s.sentAt = now;  // our answer got there
        if (ice.empty() || n == s.n || s.secret.empty() || (s.detour && s.turn.host.empty())) continue;
        MeetDropLink(s);  // a new try of theirs
        s.n = n;
        s.since = now;
        s.link = MeetLinkNew(k, ice, s.turn, s.tries++, s.detour);
    }
    for (int k = 1; k < kMaxPlayers; k++)
        if (!here[k] && !M_.s[k].secret.empty()) {
            LOG("joining by code: player %d left the room", k);
            MeetDropLink(M_.s[k]);
            M_.s[k] = MeetSeat();
        }
    M_.heard = now;
    const J* shown = a.get("public");
    M_.shown = shown && shown->v == "true";
    M_.shownAt = now;
    if (M_.shown) M_.wait = fmax(4, fmin(20, MeetNum(a, "wait", 12)));  // over 20: a joiner's game would give up first
    // The code is too old and nobody has it: another one
    if (MeetNum(a, "open", 1) <= 0 && !MeetSeatsTaken() && !M_.token.empty()) {
        g_meetLeaveCode = M_.code, g_meetLeaveToken = M_.token;
        M_.token.clear();
        if (++M_.renews > MeetRenews()) MeetStop(MS_OLDCODE);
        else MeetSays(MS_ASKING);
    }
}
static void MeetOnJoinSync(const J& a, double now) {
    MeetSeat& s = M_.s[M_.seat];
    MeetReadTurn(a, s.turn);
    if (M_.askN[M_.seat]) {
        if (s.link && s.link->serial == (uint32_t)M_.askN[M_.seat]) s.sent = true, s.sentAt = now;
    }
    if (!s.link || !s.sent) return;
    std::string ice = MeetStr(a, "ice");
    const J* mine = a.get("mine");
    if (!s.told && !ice.empty()) {
        s.told = true;
        s.toldAt = now;
        if (juice_set_remote_description(s.link->agent, ice.c_str())) {
            MeetDropLink(s);
            s.again = now + 2;
        } else juice_set_remote_gathering_done(s.link->agent);
    } else if (!s.told && mine && mine->v == "false") {  // 10 minutes old, or the meeting point started anew
        MeetDropLink(s);
        s.again = now;
    }
    double quiet = M_.quiet = MeetNum(a, "host", 0);
    if (!s.told && quiet > 60 && now - M_.asking > 60) {
        // their game may have crashed, or their internet is out for a moment
        MeetSays(MS_GONE);
        M_.nextAsk = now + 15;
    } else if (M_.say == MS_GONE && quiet <= 60 && now - M_.byeAt > 75) MeetSays(M_.everUp ? MS_LOST : MS_CONNECTING);
}
static void MeetAnswered(int how, const std::string& text, double now) {
    J a;
    bool json = how == 1 && JParse(text, &a) && a.t == 'o';
    std::string err = json ? MeetStr(a, "error") : "";
    bool up = NetSilent(g_link, now) < 10;
    if (!json || err == "server") {  // no internet, a hotel's login page, a bad moment there
        M_.fails++;
        M_.nextAsk = now + fmin(15.0, 1 << (M_.fails < 4 ? M_.fails : 4));
        if (M_.fails >= 2 && !up) MeetSays(json ? MS_SERVER : MS_NONET);
        M_.asking = 0;
        return;
    }
    if (M_.fails >= 2 && !up && (M_.say == MS_NONET || M_.say == MS_SERVER)) MeetSays(M_.everUp ? MS_LOST : M_.role == MEET_HOST ? MS_ASKING : MS_CONNECTING);
    M_.fails = 0;
    if (!M_.asking) M_.asking = now;
    if (MeetStr(a, "group") == "wrong" && !g_meetGroupBad) {
        g_meetGroupBad = true;
        LOG("joining by code: the group's password (h3coop-group.txt) isn't the right one: as if there were none");
    }
    double wait = fmax(0.5, fmin(60, MeetNum(a, "wait", 1)));
    M_.nextAsk = now + 0.2;
    if (err == "wait") {
        double secs = fmax(1, fmin(3600, MeetNum(a, "seconds", 60)));
        M_.waitUntil = M_.nextAsk = now + secs;
        if (M_.askWhat == MQ_JOIN && !M_.rejoin) MeetStop(MS_TRIES);
        else if (M_.askWhat != MQ_SYNC) MeetSays(MS_TRIES);
        return;
    }
    if (M_.askWhat == MQ_HOST) {
        std::string code = MeetStr(a, "code"), token = MeetStr(a, "token");
        if (!err.empty() || code.size() != 6 || token.empty()) return MeetStop(MS_SERVER);
        M_.code = code;
        M_.token = token;
        M_.open = MeetNum(a, "open", 600);
        M_.apart = now;
        MeetSays(MS_WAITING);
        MeetRemember(now);
        return;
    }
    if (M_.askWhat == MQ_JOIN) {
        int seat = MeetInt(a, "seat", 0);
        if (err == "version") {
            M_.theirs = MeetStr(a, "theirs").substr(0, 16);
            return MeetStop(MS_VERSION);
        }
        // Once more, as from the list
        if (err == "gone" && (M_.back || M_.rejoin) && !M_.listId.empty() && M_.lobby.empty() && !M_.listTried && LobbyBackOn()) {
            M_.listTried = true, M_.lobby = M_.listId, M_.nextAsk = now + 0.2;
            LOG("joining by code: your seat there is gone; asking for one again, as from the list (129)");
            return;
        }
        if (((err == "code" || err == "gone") && (M_.back || M_.rejoin)) || err == "away") {
            MeetForgetRoom();
            if (err == "away") OutNote(M_.banned);
            return MeetStop(err == "away" ? MS_AWAY : MS_GONE);
        }
        if (err == "gone") return MeetStop(MS_GONE);  // from the list: it was closed, or made private, since we looked
        if (err == "detour") return MeetStop(MS_NODETOUR);
        if (!err.empty() || seat < 1 || seat >= kMaxPlayers) return MeetStop(err == "code" ? MS_BADCODE : err == "full" ? MS_FULL : MS_SERVER);
        const J* d = a.get("detour");
        bool listed = !M_.lobby.empty() || !M_.room.empty() || (d && d->v == "true");
        std::string room = MeetStr(a, "room");
        if (listed && room.size() != 64) return MeetStop(MS_SERVER);
        if (!M_.lobby.empty()) M_.listId = M_.lobby;
        if (listed) M_.room = room, M_.code.clear(), M_.lobby.clear();
        M_.listTried = false;
        M_.seat = seat;
        M_.token = MeetStr(a, "token");
        if (!M_.rejoin) MeetSays(MS_CONNECTING);
        MeetSecret(seat, MeetStr(a, "secret"));
        M_.s[seat].detour = listed;
        MeetReadTurn(a, M_.s[seat].turn);
        MeetRemember(now);
        return;
    }
    if (err == "gone") {  // the room isn't there any more
        if (M_.role == MEET_JOIN) {
            M_.token.clear();
            if (up) return;
            if (M_.rejoin) return MeetStop(MS_GONE);
            M_.rejoin = true;  // our seat may still be ours: asked once with the code
            return;
        }
        M_.token.clear();
        if (up) return;  // what works goes on without a room; a new code once it's lost
        for (auto& s : M_.s) MeetDropLink(s), s = MeetSeat();
        if (++M_.renews > MeetRenews()) return MeetStop(MS_OLDCODE);
        MeetSays(MS_ASKING);  // a new code: nobody came in ten minutes, or it was yesterday's
        return;
    }
    if (!err.empty()) return MeetStop(MS_SERVER);
    M_.nextAsk = now + (M_.role == MEET_HOST ? 0.2 : fmin(wait, 1.0) * 0.2);
    if (M_.role == MEET_HOST) MeetOnHostSync(a, now);
    else MeetOnJoinSync(a, now);
}

// ==== questions ====
static bool MeetSeatsTaken() {
    for (auto& s : M_.s)
        if (!s.secret.empty()) return true;
    return false;
}
// The host, with somebody already playing along
static double MeetWaiting(double now) {
    double w = -1;
    for (int k = 1; k < kMaxPlayers; k++) {
        const MeetSeat& s = M_.s[k];
        if (s.secret.empty()) continue;
        double t = s.lonely ? now - s.lonely : -1;           // LobbySeats, lobby.inc
        for (auto& r : g_link.rows)
            if (r.player == k && r.state == ROW_LIVE && now - r.lastRx > 8) t = fmax(t, now - r.lastRx);  // their game may have been closed and started again: the old way still looks good for 30 s
        if (t >= 0) w = w < 0 ? t : fmin(w, t);
    }
    return w;
}
static bool MeetAskNow(double now) {  // whether the usual question is due
    bool up = NetSilent(g_link, now) < 8, taken = MeetSeatsTaken();
    double since = now - M_.lastAsk, apart = now - M_.apart;
    for (auto& s : M_.s)
        if (s.link && !s.ice.empty() && !s.sent) return since >= 0.3;
    if (M_.role == MEET_HOST) {
        // 22: with one guest in, this asked every 100 s, and every 30 minutes in a private lobby
        if (up && !TEST_SWITCH("THIRDASK_OFF")) {
            const double w = MeetWaiting(now);
            if (w >= 0 && w < 600) return since >= (w < 120 ? 1.0 : 5.0);
            return since >= (MeetFree() ? M_.wait : 1800);  // full, and all of them there: only so that the room stays
        }
        if (up) return since >= (M_.shown && MeetFree() ? 100 : 1800);  // so the room stays, and the entry in the list
        if (!taken && M_.shown) return since >= (apart < 60 ? 2.0 : M_.wait);  // anybody could come at any time: nobody sits there waiting
        if (!taken) return since >= (apart < 60 ? 1.0 : apart < 900 ? 2.0 : 4.0);  // the friend waits that long at most
        return since >= (apart < 120 ? 1.0 : apart < 600 ? 5.0 : 15.0);  // 100,000 questions a day are free, for everybody together
    }
    MeetSeat& s = M_.s[M_.seat];
    // what the host sends can arrive before we know their way: a link that isn't up still needs their answer
    if (up && (!s.link || MeetLinkUp(s.link))) return false;
    if (!s.link && s.detour && s.turn.host.empty()) return since >= 10;  // the login ran out: without another one there's no way
    if (s.link && s.sent && !s.told) return since >= (now - s.sentAt < 10 ? 1.0 : 3.0);
    return false;  // their answer is here: now it's up to the two games
}
static void MeetAsk(double now) {
    if (M_.busy) return;
    std::string b;
    int what = 0;
    memset(M_.askN, 0, sizeof(M_.askN));
    if (!g_meetLeaveToken.empty()) {
        what = MQ_LEAVE;
        b = "{" + MeetWhere(g_meetLeaveCode) + ",\"token\":" + MeetQuote(g_meetLeaveToken) + "}";
        g_meetLeaveCode.clear(), g_meetLeaveToken.clear();
    } else if (LobbyQuestion(now, &what, &b)) {
        g_meetAskWhat = what;
        g_meetAskSerial = g_meetSerial;
        if (MeetAskStart(kMeetPaths[what], b)) M_.busy = true;
        else LobbyAnswered(what, -1, "", now);
        return;
    } else if (FriendsQuestion(now, &b)) {
        g_meetAskWhat = MQ_FRIENDS;
        g_meetAskSerial = g_meetSerial;
        if (MeetAskStart(kMeetPaths[MQ_FRIENDS], b)) M_.busy = true;
        else FriendsAnswered(-1, "", now);
        return;
    } else {
        if (M_.role == MEET_NOBODY || M_.stopped || now < M_.nextAsk) return;
        char num[64];
        auto group = [] { return g_meetGroup.empty() || g_meetGroupBad ? std::string() : ",\"group\":" + MeetQuote(g_meetGroup); };
        if (M_.token.empty()) {
            if (NetSilent(g_link, now) < 8) return;  // connected: no hurry
            for (auto& s : M_.s)
                if (MeetLinkUp(s.link)) return;  // a long level load: the way is still there
            if (M_.role == MEET_HOST) {
                what = MQ_HOST;
                snprintf(num, sizeof(num), "{\"proto\":%d,\"players\":%d,\"version\":", kProtocol, PlayJoiners() + 1);
                b = num + MeetQuote(H3COOP_VERSION) + "}";
            } else {
                what = MQ_JOIN;
                snprintf(num, sizeof(num), ",\"proto\":%d", kProtocol);
                b = "{" + (M_.lobby.empty() ? MeetWhere(MeetRoom()) : "\"lobby\":" + MeetQuote(M_.lobby)) + ",\"me\":" + MeetQuote(g_meetMe) + num + group() + "}";
            }
        } else {
            if (!MeetAskNow(now)) return;
            what = MQ_SYNC;
            b = "{" + MeetWhere(MeetRoom()) + ",\"token\":" + MeetQuote(M_.token);
            std::string ice;
            for (int k = 1; k < kMaxPlayers; k++) {
                MeetSeat& s = M_.s[k];
                if (!s.link || s.ice.empty() || s.sent) continue;
                if (M_.role == MEET_JOIN) {
                    ice = MeetQuote(s.ice);
                    M_.askN[k] = (int)s.link->serial;
                } else {
                    snprintf(num, sizeof(num), "%s\"%d\":{\"n\":%d,\"ice\":", ice.empty() ? "{" : ",", k, s.n);
                    ice += num + MeetQuote(s.ice) + "}";
                    M_.askN[k] = s.n;
                }
            }
            if (!ice.empty()) b += ",\"ice\":" + ice + (M_.role == MEET_HOST ? "}" : "");
            bool noTurn = false;
            for (auto& s : M_.s) noTurn |= !s.secret.empty() && s.turn.host.empty() && !MeetLinkUp(s.link);
            if (noTurn && now - M_.groupAt > 60) M_.groupAt = now, b += group();
            b += "}";
        }
    }
    M_.askWhat = g_meetAskWhat = what;
    if (what != MQ_LEAVE) g_meetAskCode = MeetRoom();
    M_.lastAsk = now;
    g_meetAskSerial = g_meetSerial;
    if (MeetAskStart(kMeetPaths[what], b)) M_.busy = true;
    else if (what != MQ_LEAVE) MeetAnswered(-1, "", now);
}

// ==== the friends' links, once a frame ====
static void MeetSeatFrame(int k, double now) {
    MeetSeat& s = M_.s[k];
    if (M_.role == MEET_JOIN && k == M_.seat && !s.link && !M_.token.empty() && !s.secret.empty() && now >= s.again &&
        !(s.detour && s.turn.host.empty())) {
        s.since = now;
        s.link = MeetLinkNew(k, "", s.turn, s.tries++, s.detour);
    }
    if (!s.link) return;
    if (s.ice.empty() && __atomic_load_n(&s.link->ready, __ATOMIC_ACQUIRE) == 1 &&
        (__atomic_load_n(&s.link->gathered, __ATOMIC_ACQUIRE) || now - s.since > 6)) {  // 6 s: with what it has found
        char sdp[JUICE_MAX_SDP_STRING_LEN] = "";  // stays empty if libjuice can't say
        if (juice_get_local_description(s.link->agent, sdp, sizeof(sdp)) == 0) s.ice = sdp;
        if (s.link->detour && (strstr(sdp, " typ host") || strstr(sdp, " typ srflx"))) s.ice.clear(), sdp[0] = 0;  // can't be: relay_only
        int host = 0, out = 0, detour = 0;
        for (const char* p = sdp; !s.ice.empty() && (p = strstr(p, " typ ")); p += 5) host += !strncmp(p + 5, "host", 4), out += !strncmp(p + 5, "srflx", 5), detour += !strncmp(p + 5, "relay", 5);
        LOG("joining by code: ways to this game after %.1f s: %d at home, %d from outside, %d by the detour", now - s.since, host, out, detour);
    }
    bool up = MeetLinkUp(s.link);
    if (up && !s.upAt) {
        s.upAt = now;
        s.wasUp = true;
        M_.wayGone[k] = false;
        s.missed = 0;
        char l[JUICE_MAX_CANDIDATE_SDP_STRING_LEN] = "", r[JUICE_MAX_CANDIDATE_SDP_STRING_LEN] = "";
        juice_get_selected_candidates(s.link->agent, l, sizeof(l), r, sizeof(r));
        bool detour = strstr(l, "typ relay") || strstr(r, "typ relay"), home = strstr(l, "typ host") && strstr(r, "typ host");
        s.way = detour ? 3 : home ? 2 : 1;
        LOG("joining by code: there's a way to player %d after %.1f s (%s)", M_.role == MEET_HOST ? k : 0, now - s.since, detour ? "detour" : home ? "same home" : "direct");
    }
    bool dead = MeetLinkDead(s.link);
    if (dead && s.upAt) M_.wayGone[k] = true;
    if (M_.role == MEET_JOIN) {
        // no answer from the host in 25 s; a way that doesn't come about; a way, but the game behind it is silent
        dead |= !s.told && s.sent && now - s.sentAt > 25;
        dead |= !s.sent && now - s.since > 60;
        dead |= s.told && !up && now - s.toldAt > 45;
        // apart, not NetSilent: that one is endless in the frame after a friend was forgotten, with the way still good
        dead |= up && now - s.upAt > 20 && M_.apart && now - M_.apart > 60;  // 60: a long level load at the other end is no lost way
    }
    if (dead && __atomic_load_n(&s.link->ready, __ATOMIC_ACQUIRE) < 0) {
        // Not the internet's fault, and trying for ever wouldn't help
        LOG("joining by code: this game couldn't open a connection (step %d, error %d)", s.link->step, s.link->err);
        if (++s.closed >= 4 && M_.role == MEET_JOIN && !M_.everUp) return MeetStop(MS_NOTHERE);
    } else if (up) s.closed = 0;
    if (dead) {
        LOG("joining by code: no way to player %d with this try; %s", M_.role == MEET_HOST ? k : 0, M_.role == MEET_HOST ? "waiting for their next" : "another one");
        if (M_.role == MEET_JOIN) LOG("...after %.0f s: %s; the host's game last asked the meeting point %.0f s ago (22)", now - s.since, up ? "a way, but their game is silent" : s.told ? "their answer came, but no way" : s.sent ? "NO ANSWER from the host's game" : "the meeting point never had our side", M_.quiet);
        MeetDropLink(s);
        s.again = now + fmin(60, 1 << (s.missed < 6 ? s.missed : 6));
        s.missed++;
    }
}
static bool MeetWayGone(int seat) { return M_.role == MEET_HOST && seat > 0 && seat < kMaxPlayers && M_.wayGone[seat]; }
static void MeetFrame(double now) {
    if (MeetOffSwitch()) return;
    MeetLoad();
    if (M_.busy || g_meetReq) {
        std::string text;
        int how = MeetAskPoll(&text);
        if (how) {
            M_.busy = false;
            if (g_meetAskWhat >= MQ_SEAT) {
                if (g_meetAskWhat == MQ_FRIENDS) FriendsAnswered(how, text, now);
                else LobbyAnswered(g_meetAskWhat, how, text, now);
                g_meetAskWhat = 0;
            }
            J a;  // you pressed Stop while it was being asked: the seat it gave us is given back, or nobody else gets in
            if (g_meetAskSerial != g_meetSerial && g_meetAskWhat == MQ_JOIN && how == 1 && JParse(text, &a) && !MeetStr(a, "token").empty())
                g_meetLeaveCode = MeetStr(a, "room").empty() ? g_meetAskCode : MeetStr(a, "room"), g_meetLeaveToken = MeetStr(a, "token");
            if (g_meetAskWhat && g_meetAskSerial == g_meetSerial && M_.askWhat != MQ_LEAVE && M_.role != MEET_NOBODY && !M_.stopped) MeetAnswered(how, text, now);
        }
    }
    for (int s = 1; s < kMaxPlayers; s++)
        if (g_byeHeard >> s & 1) {
            g_byeHeard &= ~(1 << s);
            Who who(s);
            MeetFriendOff(now);
        }
    if (M_.role != MEET_NOBODY && !M_.stopped) {
        for (int k = 1; k < kMaxPlayers; k++) MeetSeatFrame(k, now);
        bool up = NetSilent(g_link, now) < (PieceOn("LOADWAIT_OFF") ? kStoodWait : 10.0);
        if (up) {
            M_.apart = 0;
            M_.everUp = true;
            M_.rejoin = M_.back = false;
            M_.renews = 0;
            M_.asking = 0;
            MeetSays(MS_CONNECTED);
            if (now - M_.savedAt > 600) MeetRemember(now);
        } else {
            if (!M_.apart) M_.apart = now;
            bool taken = MeetSeatsTaken(), trouble = M_.say == MS_NONET || M_.say == MS_SERVER || M_.say == MS_TRIES;
            if (M_.say == MS_CONNECTED) MeetSays(MS_LOST);
            else if (!trouble && (M_.say != MS_LOST || (M_.role == MEET_HOST && !taken))) {  // they left for good: the code again
                if (M_.role == MEET_HOST) {
                    bool trying = false;
                    double since = now;
                    for (auto& s : M_.s)
                        if (s.link) trying = true, since = fmin(since, s.since);
                    MeetSays(M_.token.empty() ? MS_ASKING : !taken ? MS_WAITING : trying && now - since > 15 ? MS_HARD : MS_CONNECTING);
                } else {
                    MeetSeat& s = M_.s[M_.seat];
                    if (M_.seat && s.told && !MeetLinkUp(s.link) && now - s.toldAt > 12) MeetSays(MS_HARD);
                }
            }
            if (now - M_.apart > (M_.role == MEET_HOST ? 12 : 3) * 3600) MeetStop(M_.role == MEET_HOST ? MS_OLDCODE : MS_GONE);  // forgotten, and left on
        }
    }
    if (g_meetQLost) {
        static double said = 0;
        if (now - said > 60) {
            said = now;
            pthread_mutex_lock(&g_meetQLock);
            uint32_t n = g_meetQLost;
            g_meetQLost = 0;
            pthread_mutex_unlock(&g_meetQLock);
            LOG("joining by code: %u packet(s) came faster than they could be read", n);
        }
    }
    if (!g_meetReq) MeetAsk(now);
}
