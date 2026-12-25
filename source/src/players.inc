// ==== who is who ====
// Up to four play
// Player numbers: the host 0, joiners 1 to 3 (their seat)
enum { kMaxPlayers = 4 };
static int g_who = 1, g_myNumber = 1;  // g_myNumber: a joiner's, once the host has said it
static bool IsHost() { return g_cfg.mode == Config::HOST; }
static int MyNumber() { return IsHost() ? 0 : g_myNumber; }
static int NumberOf(int slot) { return !IsHost() && slot == g_myNumber ? 0 : slot; }
static int SlotOf(int number) { return number == 0 ? g_myNumber : number; }
static int TheirNumber() { return NumberOf(g_who); }
static bool FromHost() { return !IsHost() && g_who == g_myNumber; }
// Both did the same in the same moment: the lower number's counts, in every game
static bool MineCounts() { return MyNumber() < TheirNumber(); }

// ...with that friend; and does the one whose word is just read (g_who) go before `have`, another friend?
static bool MineBefore(int slot) { return MyNumber() < NumberOf(slot); }
static bool TheirsBefore(int have) { return have == g_who || TheirNumber() < NumberOf(have); }

template <class T> struct PerFriend {
    struct alignas(8) Cell { T x; };  // a packed one of an odd size too
    Cell v[kMaxPlayers];
    PerFriend() : v{} {}
    PerFriend(const T& x) { for (Cell& o : v) o.x = x; }
    T& operator[](int i) { return v[i & (kMaxPlayers - 1)].x; }
};
template <class T, size_t N> struct PerFriend<T[N]> {
    T v[kMaxPlayers][N];
    PerFriend() : v{} {}
    T (&operator[](int i))[N] { return v[i & (kMaxPlayers - 1)]; }
};
// A variable inside a function that's about the friend: one for each
#define PER_FRIEND(T, name, init) static PerFriend<T> name##Of(init); T& name = name##Of[g_who]
#define PER_FRIEND_N(T, N, name) static PerFriend<T[N]> name##Of; auto& name = name##Of[g_who]

struct Who {
    const int was;
    explicit Who(int slot) : was(g_who) { if (slot > 0 && slot < kMaxPlayers) g_who = slot; }
    ~Who() { g_who = was; }
    Who(const Who&) = delete;
};
// What's sent goes to everybody; inside this, to one of them
static int g_to = 0;  // their slot; 0: everybody
struct To {
    const int was;
    explicit To(int slot) : was(g_to) { g_to = slot; }
    ~To() { g_to = was; }
    To(const To&) = delete;
};

struct FromFriend {  // something of a friend's that's read later
    std::string s;
    int who;
    FromFriend(const std::string& s) : s(s), who(g_who) {}
    FromFriend(const char* s) : s(s), who(g_who) {}
};

static uint8_t g_inLobby = 0, g_slotsUsed = 0;  // a bit per slot: who's here (the host knows it, and tells the joiners); who ever was
static bool FriendIn(int slot) { return g_inLobby >> slot & 1; }
static int FriendsIn() { return __builtin_popcount(g_inLobby); }
// To everybody but g_who
template <class F> static void ToTheOthers(F f) {
    for (int s = 1; s < kMaxPlayers; s++)
        if (s != g_who && FriendIn(s)) {
            To to(s);
            f();
        }
}

// Everybody who's here or was (what's left of those is put away), and always the main one: with nobody here it runs once
template <class F> static void EachFriend(F f) {
    const int mask = g_inLobby | g_slotsUsed | 1 << g_who;
    for (int s = 1; s < kMaxPlayers; s++)
        if (mask >> s & 1) {
            Who who(s);
            f();
        }
}
template <class F> static bool AnyFriend(F f) {
    bool any = false;
    EachFriend([&] { any = any || f(); });
    return any;
}
template <class F> static bool AllFriends(F f) {  // of those who are here; the main one if nobody is
    bool all = true;
    const int mask = g_inLobby ? g_inLobby : 1 << g_who;
    for (int s = 1; s < kMaxPlayers; s++)
        if (mask >> s & 1) {
            Who who(s);
            all = all && f();
        }
    return all;
}
