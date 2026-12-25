// menu_lobby.inc: for meet_test's menus: what lobby.inc and hostset.inc answer, given by hand (g_fl.on)
static struct {
    bool on = false, pub = false, wants = false, storage = true;
    int kicked = 0, publics = 0, asks = 0, page = -1, seat = 1;
    std::string find, joined, names[8];
} g_fl;
static bool FakeIsPublic() { return g_fl.on ? g_fl.pub : LobbyIsPublic(); }
static bool FakeWantsPublic() { return g_fl.on ? g_fl.wants : LobbyWantsPublic(); }
static void FakePublic(bool on) { if (!g_fl.on) return LobbyPublic(on); g_fl.publics++, g_fl.wants = on, g_fl.pub = false; }
static void FakeAsk(const std::string& find, int page) { if (!g_fl.on) return LobbyAsk(find, page); g_fl.asks++, g_fl.find = find, g_fl.page = page, g_lobbySay = LS_ASKING, g_lobbyRows.clear(), g_lobbyMore = false; }
static void FakeJoin(const std::string& id) { if (!g_fl.on) return LobbyJoin(id); g_fl.joined = id; MeetGo(MEET_JOIN, "", false); M_.nextAsk = NowSec() + 999; }
static void FakeKick(int seat) { if (!g_fl.on) return LobbyKick(seat); g_fl.kicked = seat; }
static std::string FakeName(int seat) { return g_fl.on && !g_fl.names[seat & 7].empty() ? g_fl.names[seat & 7] : PlayerName(seat); }
static int FakeSeat() { return g_fl.on ? M_.role == MEET_JOIN ? g_fl.seat : 0 : MySeat(); }
static bool FakeStorage() { return g_fl.on ? g_fl.storage : HostLetsStorage(); }
static void FakeSetStorage(bool on) { if (!g_fl.on) return HostSetStorage(on); g_fl.storage = on; }
// Waiting in the Hub (deadwait.inc): how it stands, by hand
static int g_rbState = -1, g_rbWent = 0; static bool g_rbAsk = false, g_rbDied = true;
static int FakeBackState() { return g_rbState < 0 ? RunBackState() : g_rbState; }
static bool FakeBackGo() { if (g_rbState < 0) return RunBackGo(); g_rbWent++; g_rbState = RB_NONE; return true; }
static void FakeBackAsk(bool want) { g_rbAsk = want; }
static bool FakeBackAsked() { return g_rbState < 0 ? RunBackAsked() : g_rbAsk; }
static bool FakeBackJoins() { return g_rbState < 0 ? RunBackJoins() : !g_rbDied; }
#define RunBackState FakeBackState
#define RunBackGo FakeBackGo
#define RunBackAsk FakeBackAsk
#define RunBackAsked FakeBackAsked
#define RunBackJoins FakeBackJoins
#define LobbyIsPublic FakeIsPublic
#define LobbyWantsPublic FakeWantsPublic
#define LobbyPublic FakePublic
#define LobbyAsk FakeAsk
#define LobbyJoin FakeJoin
#define LobbyKick FakeKick
#define PlayerName FakeName
#define MySeat FakeSeat
#define HostLetsStorage FakeStorage
#define HostEveryone FakeStorage
#define HostSetStorage FakeSetStorage
