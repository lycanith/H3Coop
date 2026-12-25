// fairplay.inc: what another guest's game may do to yours, for lobbies with strangers
// Every guest has a bucket per kind of thing
enum FairKind : uint8_t {
    FAIR_PACKET,  // packets, also those the host passes on
    FAIR_EVENT,   // events (sync.inc)
    FAIR_MSG,     // long messages (shareditems.inc)
    FAIR_SPAWN,   // new shared things
    FAIR_FRESH,   // "my game has restarted, tell me all again"
    FAIR_ASK,     // other questions with a long answer: the save, how a level stands
    FAIR_HARD,    // ---- up to here: a flood
    FAIR_GROUP = FAIR_HARD,  // starts a run, leaves a level, goes on: everybody follows
    FAIR_TIME,    // slow motion for all
    FAIR_SHOT,    // hits on you
    FAIR_BLOW,
    FAIR_MONEY,   // added to the host's money or resources, all four together
    FAIR_VOICE,   // voice chat, 25 packets a second
    FAIR_KINDS
};
struct FairRule { double most, perSec; const char* what; };
static const FairRule kFair[FAIR_KINDS] = {
    {12000, 3000, "packets"}, {6000, 600, "events"},      {10000, 1000, "messages"}, {4000, 100, "new things"},
    {12, 0.1, "restarts"},    {40, 0.5, "questions"},     {12, 0.2, "moves of the whole group"},
    {20, 1, "slow motions"},  {240, 120, "hits on you"},  {40, 20, "blows on you"}, {1e6, 1e6 / 600, "money"},
    {120, 40, "voice"},
};
static const int kFairTell = 5, kFairOut = 20;
struct FairPlayer {
    double used[FAIR_KINDS] = {}, at[FAIR_KINDS] = {};  // used, not left: all zero is a full bucket
    double top[FAIR_KINDS] = {}, topSaid = 0;  // the fullest each has been
    double marks = 0, markAt = -1e9, fadeAt = 0, saidAt = -1e9;
    uint32_t dropped = 0;
    uint8_t worst = 0;
    bool told = false;
};
static FairPlayer g_fair[kMaxPlayers];
static bool g_fairOn = true;  // the tests that throw nonsense on purpose switch it off
static bool FairOff() {
    static const bool off = TEST_SWITCH("FAIRPLAY_OFF");
    return off || !g_fairOn;
}
static double FairFade(FairPlayer& p, double now) {  // one mark less every three seconds
    if (now > p.fadeAt) p.marks = fmax(0, p.marks - (now - p.fadeAt) / 3);
    p.fadeAt = now;
    return p.marks;
}
// How much of `want` still fits
static double FairTake(FairPlayer& p, FairKind k, double want, double now) {
    const FairRule& r = kFair[k];
    p.used[k] = fmax(0, p.used[k] - fmax(0, now - p.at[k]) * r.perSec);
    p.at[k] = now;
    const double fits = fmin(want, r.most - p.used[k]);
    p.used[k] += fits;
    if (p.used[k] > p.top[k]) p.top[k] = p.used[k];
    if (fits >= want) return want;
    p.dropped++;
    if (k < FAIR_HARD && now - p.markAt >= 1) {
        FairFade(p, now);
        p.marks++, p.markAt = now, p.worst = k;
    }
    return fits;
}
static bool FairOkOf(int slot, FairKind k, double now) {
    if (slot < 1 || slot >= kMaxPlayers || FairOff()) return true;
    FairPlayer& p = g_fair[slot];
    if (FairTake(p, k, 1, now) >= 1) return true;
    if (now - p.saidAt > 5) {
        p.saidAt = now;
        LOG("fair play: too many %s from player %d's game: what's too much is left out (%u so far)", kFair[k].what, NumberOf(slot) + 1, p.dropped);
    }
    return false;
}
// May what g_who's game wants just now happen here?
static bool FairOk(FairKind k) { return FromHost() || FairOkOf(g_who, k, NowSec()); }
static int FairMoney(int gain) {  // host: how much of what a guest adds counts
    if (gain <= 0 || FairOff() || g_who < 1 || g_who >= kMaxPlayers) return gain;
    const int counts = (int)FairTake(g_fair[g_who], FAIR_MONEY, gain, NowSec());
    static int logs = 0;
    if (counts < gain && LogMore(logs, 20)) LOG("fair play: player %d's game wanted to add %d to your money or resources: %d counts", g_who + 1, gain, counts);
    return counts;
}
// How near honest games come to the limits, for the log: at first, and when it was more than before
static std::string FairTop(FairPlayer& p) {
    double sum = 0;
    std::string all;
    for (int k = 0; k < FAIR_KINDS; k++) {
        const double part = p.top[k] * 100 / kFair[k].most;
        sum += part;
        char one[64];
        snprintf(one, sizeof(one), "%s%s %.0f", k ? ", " : "", kFair[k].what, part);
        all += one;
    }
    if (sum < p.topSaid + 5) return "";
    p.topSaid = sum;
    return all;
}
static void FairLog(double now) {
    static double next = 0;
    if (now < next || FairOff()) return;
    next = now + 60;
    for (int s = 1; s < kMaxPlayers; s++) {
        const std::string all = FairTop(g_fair[s]);
        if (!all.empty()) LOG("fair play: the most so far from player %d's game, in percent of what's allowed: %s", NumberOf(s) + 1, all.c_str());
    }
}
static void FairNew(int slot) {  // somebody else has that place now
    if (slot >= 0 && slot < kMaxPlayers) g_fair[slot] = FairPlayer();
}
