// ==== the level itself ====
// Doors, alarms, things that break, and reinforcements
// Both games build the same level from the same seed, so a door is known by where it is

enum { WK_DOOR = 1, WK_PROP = 2, WK_ALARM = 3, WK_ASK = 4, WK_NODE = 5, WK_BAR = 6 };  // WK_NODE: a Sec box, chips.inc; WK_BAR: a bar in front of a vent
static_assert(WK_ASK == 4, "FairEvent (sync.inc) counts these");
enum { DF_OPEN = 1, DF_COIN = 2, DF_CARD0 = 4, DF_CARDS = 0x3c, DF_KNOWN = 0x80 };  // up to four card slots

// Lasers that wander (LaserEmitterRandomLinear): each game starts them anywhere and turns them around when it likes

struct WorldApi {
    bool tried = false, doorOk = false, propOk = false, alarmOk = false, extrudeOk = false, recycleOk = false;
    Il2CppClass *Security = nullptr;
    Il2CppObject *doorType = nullptr, *propType = nullptr, *extruderType = nullptr, *recyclerType = nullptr;
    size_t offShould = 0, offCoin = 0, offLocks = 0, offUnlocked = 0, offSlots = 0, offAccepted = 0, offLight = 0, offBroken = 0;
    size_t offActive = 0, offStart = 0, offWhere = 0, offDispatch = 0, offCanSpawn = 0, offBodies = 0;
    const MethodInfo *mSetOpen = nullptr, *mCoinUnlock = nullptr, *mUnlocked = nullptr, *mBreak = nullptr, *mAlert = nullptr,
                     *mCancel = nullptr;
    bool nodeOk = false;
    Il2CppObject* nodeType = nullptr;
    size_t offPowered = 0, offPullDist = 0;
    const MethodInfo *mSetPower = nullptr, *mRemoveFuse = nullptr;
    // Hits add up in _damageTaken; past _health it's _dead: loose, a sound, gone after 10 s
    size_t offPress = 0, offPressOn = 0, offPressSosig = 0, offPressDone = 0, offPressLasts = 0, offMouth = 0, offMade = 0;
    size_t ordProf = 0, ordTeam = 0, ordNoLoot = 0, ordSeed = 0;
    const MethodInfo *mPress = nullptr, *mPressing = nullptr;
    bool barOk = false;
    Il2CppObject* barType = nullptr;
    size_t offBarDead = 0, offBarHealth = 0, offBarLeast = 0;
    const MethodInfo* mBarHit = nullptr;
    bool laserOk = false;
    Il2CppObject* laserType = nullptr;
    size_t offLasPos = 0, offLasDir = 0, offLasTurn = 0, offLasLen = 0;
    const MethodInfo* mLevelTime = nullptr;  // Time.timeSinceLevelLoad (what the turning times are in)
} W;

static void ResolveNews();  // which things have come into the level since (below)
static void ResolveWorld() {
    if (!H.mFindByType) return;
    W.tried = true;
    ResolveNews();
    if (Il2CppClass* D = FindClass("Footlong", "Door")) {
        W.doorType = TypeObj(D);
        W.offShould = FieldOff(D, "shouldOpen");
        W.mSetOpen = FindMethod(D, "SetOpen", 1);
        W.offCoin = FieldOff(D, "coinLock");
        W.offLocks = FieldOff(D, "secLocks");
        if (Il2CppClass* C = FindClass("Footlong", "CoinLock")) {
            W.offUnlocked = FieldOff(C, "unlocked");
            W.mCoinUnlock = FindMethod(C, "Unlock", 0);
        }
        Il2CppClass *G = FindClass("Footlong", "SecLockGroup"), *L = FindClass("Footlong", "SecCardSlot");
        if (G && L) {
            W.offSlots = FieldOff(G, "locks");
            W.mUnlocked = FindMethod(G, "WasUnlocked", 0);
            W.offAccepted = FieldOff(L, "accepted");
            W.offLight = FieldOff(L, "acceptLight");
        }
        W.doorOk = W.offShould && W.mSetOpen;
    }
    if (Il2CppClass* P = FindClass("Footlong", "BreakableProp")) {
        W.propType = TypeObj(P);
        W.offBroken = FieldOff(P, "<Broken>k__BackingField");
        W.mBreak = FindMethod(P, "Break", 0);
        W.propOk = W.offBroken && W.mBreak;
    }
    if (Il2CppClass* K = TEST_SWITCH("VENTBARS_OFF") ? nullptr : FindClass("Footlong", "KnockOutBar")) {
        W.barType = TypeObj(K);
        W.offBarDead = FieldOff(K, "_dead");
        W.offBarHealth = FieldOff(K, "_health");
        W.offBarLeast = FieldOff(K, "_damageThreshold");
        W.mBarHit = FindMethod(K, "TakeDamage", 1);
        W.barOk = W.offBarDead && W.offBarHealth && W.offBarLeast && W.mBarHit;
    }
    LOG("bars in front of vents: %s (W1)", W.barOk ? "shared" : "each their own");
    if ((W.Security = FindClass("Footlong", "SecuritySystem"))) {
        W.offActive = FieldOff(W.Security, "alertActive");
        W.offStart = FieldOff(W.Security, "lastAlertStartTime");
        W.offWhere = FieldOff(W.Security, "alertPosition");
        W.offDispatch = FieldOff(W.Security, "dispatchSosigsOnAlert");
        W.mAlert = FindMethod(W.Security, "Alert", 1);
        W.mCancel = FindMethod(W.Security, "CancelAlert", 0);
        W.alarmOk = W.offActive && W.offStart && W.offWhere && W.mAlert && W.mCancel;
    }
    Il2CppClass *SN = FindClass("Footlong", "SecurityNode"), *SB = FindClass("Footlong", "SecurityNodeBase");
    if (SN && SB) {
        W.nodeType = TypeObj(SN);
        W.offPowered = FieldOff(SB, "localPowered");
        W.offPullDist = FieldOff(SN, "fusePullDist");
        W.mSetPower = FindMethod(SB, "set_LocalPowered", 1);
        W.mRemoveFuse = FindMethod(SN, "RemoveFuse", 3);
        W.nodeOk = W.offPowered && W.offPullDist && W.mSetPower;
    }
    LOG("Sec chips: %s", !W.nodeOk ? "not shared" : W.mRemoveFuse ? "shared" : "shared (shot ones stay in their box)");
    if (Il2CppClass* X = FindClass("Footlong", "SosigExtruder")) {
        W.extruderType = TypeObj(X);
        W.offCanSpawn = FieldOff(X, "canSpawnEnemies");
        W.extrudeOk = W.offCanSpawn != 0;
        Il2CppClass *St = NestedIn("Footlong", "SosigExtruder", "SosigExtrudeState"), *Or = NestedIn("Footlong", "SosigExtruder", "SosigOrder");
        if (St && Or && !TEST_SWITCH("PRESSOUT_OFF")) {
            W.offPress = FieldOff(X, "sosigState"), W.offPressLasts = FieldOff(X, "sosigExtrudeDuration"), W.offMouth = FieldOff(X, "extruderPosition"), W.offMade = FieldOff(X, "spawnPosition");
            W.offPressOn = FieldOff(St, "active"), W.offPressSosig = FieldOff(St, "sosig"), W.offPressDone = FieldOff(St, "progress");
            W.ordProf = FieldOff(Or, "profile"), W.ordTeam = FieldOff(Or, "team"), W.ordNoLoot = FieldOff(Or, "noLoot"), W.ordSeed = FieldOff(Or, "seed");
            W.mPressing = FindMethod(X, "get_Extruding", 0);
            if (W.offPress && W.offPressLasts && W.offMouth && W.offMade && W.offPressOn >= 0x10 && W.offPressSosig >= 0x10 && W.offPressDone >= 0x10 && W.ordProf >= 0x10 && W.ordTeam >= 0x10 &&
                W.ordNoLoot >= 0x10 && W.ordSeed >= 0x10 && W.ordSeed < 0x70 && W.mPressing)
                W.mPress = FindMethod(X, "StartExtrudingSosig", 1);
        }
        LOG("reinforcements out of a dispenser: %s (155)", W.mPress ? "pressed out by your own too" : "just made there");
    }
    if (Il2CppClass* Y = FindClass("Footlong.VendOS.RecyclR", "RecyclR")) {
        W.recyclerType = TypeObj(Y);
        W.offBodies = FieldOff(Y, "_bodiesToDestroy");
        W.recycleOk = W.offBodies != 0;
    }
    if (Il2CppClass* L = FindClass("Footlong", "LaserEmitterRandomLinear")) {
        W.laserType = TypeObj(L);
        W.offLasPos = FieldOff(L, "laserPositions");
        W.offLasDir = FieldOff(L, "laserDirections");
        W.offLasTurn = FieldOff(L, "changeDirectionTimes");
        W.offLasLen = FieldOff(L, "lineLength");
        if (Il2CppClass* T = FindClass("UnityEngine", "Time")) W.mLevelTime = FindMethod(T, "get_timeSinceLevelLoad", 0);
        W.laserOk = W.offLasPos && W.offLasDir && W.offLasTurn && W.offLasLen && W.mLevelTime;
    }
    LOG("wandering lasers: %s", W.laserOk ? "the host's" : "each their own");
    LOG("doors: %s, things that break: %s, alarms: %s, reinforcements: %s, recycler: %s", W.doorOk ? "shared" : "not shared",
        W.propOk ? "shared" : "not shared", W.alarmOk ? "shared" : "not shared", W.extrudeOk ? "the host's" : "each their own",
        W.recycleOk ? "shared" : "not shared");
}

struct WorldThing {
    GcHandle h;
    uint8_t kind, flags;
    Vec3 pos;  // where the level put it
    // a door the friend opened
    double friendOpenAt = -1e9;
    int flips = 0;          // changes within the last few seconds, for the log
    double flipsSince = -1e9;
    bool flapLogged = false;
    // a Sec box: its chip, where that sat, and when ours has to be gone (the friend has it)
    GcHandle chip = 0;
    Vec3 chipAt = {};
    double chipGoes = 0;
};
static const double kFriendOpenHolds = 2.0;
// A player's hand or body bumping a door's button toggles it
static const double kFriendNearHolds = 10.0;
static const float kFriendNearDoor = 2.2f;    // m, sideways from the door; 3 m up or down
static std::vector<WorldThing> g_things;
static std::vector<GcHandle> g_recyclers;
struct LaserEmitter {
    GcHandle h;
    Vec3 pos;
    Quat rot;
    float last[16];         // where they were at the last look (they move: the game runs this emitter)
    uint16_t dirs;
    double moved, sent, got;  // last time it moved by itself here, was sent, was received
};
static std::vector<LaserEmitter> g_lasers;
static std::vector<std::pair<GcHandle, bool>> g_extruders;  // ... and whether it may make enemies by itself
static struct {
    uint32_t level = 0;
    double since = 0;      // when the level was up
    int scans = 0, scanStep = 0;
    double scanWorst = 0;  // the longest step of the first look
    double lastRecyclers = 0;
    bool alarmKnown = false, alarm = false;
    float alarmStart = 0;
    uint32_t asked = 0;    // the friend's session that was asked for this level's state
    bool dispatch = false, held = false;  // joiner: reinforcements are held back (and what the switch was)
    std::vector<Ev> early;  // about this level, before its things were found
} g_w;

static std::vector<Il2CppObject*> AllOf(Il2CppObject* type, bool inactive = false) {
    std::vector<Il2CppObject*> out;
    if (!type) return out;
    void* arr = ((void* (*)(Il2CppObject*, int, int, const MethodInfo*))MethodPtr(H.mFindByType))(type, inactive ? 1 : 0, 0, H.mFindByType);
    for (uint32_t i = 0, n = arr ? il2cpp_array_length(arr) : 0; i < n; i++) {
        Il2CppObject* o = (Il2CppObject*)ArrayAt(arr, i);
        if (Alive(o)) out.push_back(o);
    }
    return out;
}

// Searching the scene costs 2 to 4 ms for each kind of thing
static bool g_searchTurn = true;  // this frame's search is still free (WorldFrame, the first of them, sets it)
static bool SpreadScans() {
    static const bool off = TEST_SWITCH("SPREADSCAN_OFF");
    return !off;
}
static bool SearchTurn() {
    bool mine = g_searchTurn || !SpreadScans();
    g_searchTurn = false;
    return mine;
}

// Is there anything new since the last search?
enum { NEW_LEVERS = 1, NEW_LIDS = 2, NEW_ALARMS = 4, NEW_DOORS = 8, NEW_ANY = 15 };
static struct {
    bool ok = false;  // the list could be read the last time (else: searches by the clock)
    FieldInfo* list = nullptr;
    Il2CppClass* kind[5] = {};
    const MethodInfo* mOn = nullptr;  // Behaviour.isActiveAndEnabled: a search only finds what's switched on
    double at = -1e9;
    uint64_t sum[4] = {};             // of the addresses of those running, for each NEW_ kind (only compared)
    uint32_t changes[4] = {};         // goes up each time that sum is another one
} g_news;
static void ResolveNews() {
    static const char* kNames[5] = {"InteractionAphysical", "LeverAphysical", "ContainerHingedLid", "SecurityAlarmButton", "Door"};
    bool all = true;
    for (int i = 0; i < 5; i++) all &= (g_news.kind[i] = FindClass("Footlong", kNames[i])) != nullptr;
    Il2CppClass *U1 = all ? FindClass("Footlong", "UpdateManager") : nullptr, *B = all ? FindClass("UnityEngine", "Behaviour") : nullptr;
    g_news.mOn = B ? FindMethod(B, "get_isActiveAndEnabled", 0) : nullptr;
    if (U1 && g_news.mOn) il2cpp_runtime_class_init(U1), g_news.list = il2cpp_class_get_field_from_name(U1, "behaviours");
    LOG("new things in a level: %s", g_news.list ? "searched for when some turn up" : "searched for every 15 to 30 s (the game's list wasn't found)");
}
static void NewsFrame(double now) {
    static const uint8_t kSlot[5] = {0, 0, 1, 2, 3};
    if (!g_news.list || now - g_news.at < 1.0) return;
    g_news.at = now;
    Il2CppObject* list = nullptr;
    il2cpp_field_static_get_value(g_news.list, &list);
    int n = 0;
    ListAt(list, 0, &n);
    g_news.ok = n > 0;
    uint64_t sum[4] = {};
    for (int i = 0; i < n; i++) {
        Il2CppObject* o = ListAt(list, i, &n);
        if (!o) continue;  // taken out, its place not filled yet
        Il2CppClass* k = *(Il2CppClass**)o;
        for (int j = 0; j < 5; j++)
            if (k == g_news.kind[j]) {
                if (UAlive(o) && CallBool0(g_news.mOn, o)) sum[kSlot[j]] += (uint64_t)(uintptr_t)o * 0x9E3779B97F4A7C15ull;
                break;
            }
    }
    for (int s = 0; s < 4; s++)
        if (sum[s] != g_news.sum[s]) g_news.sum[s] = sum[s], g_news.changes[s]++;
}
static uint32_t NewsOf(int kinds) {
    uint32_t c = 0;
    for (int s = 0; s < 4; s++)
        if (kinds & 1 << s) c += g_news.changes[s];
    return c;
}
// Whether to search again
static bool SearchDue(double now, double at, int done, int first, uint32_t seen, int kinds, double rarely = 0) {
    if (now < at) return false;
    return done < first || !g_news.ok || NewsOf(kinds) != seen || (rarely > 0 && now >= at + rarely);
}

// 155: a Sosig the host's dispenser made comes out of yours in the same place, by the game's own way: with the seed it had there
static Il2CppObject* DispenserAt(Vec3 at) {
    Il2CppObject* best = nullptr;
    float bd = 0.8f * 0.8f;
    for (auto& x : g_extruders) {
        Il2CppObject* o = W.mPress ? il2cpp_gchandle_get_target(x.first) : nullptr;
        if (!UAlive(o)) continue;
        for (size_t off : {W.offMade, W.offMouth}) {
            Il2CppObject* t = RefAt(o, off);
            if (!UAlive(t)) continue;
            Vec3 p = GetPos(t);
            float d = (p.x - at.x) * (p.x - at.x) + (p.z - at.z) * (p.z - at.z);
            if (d < bd && fabsf(p.y - at.y) < 2.5f) bd = d, best = o;
        }
    }
    return best;
}
static bool DispenserBusy(Vec3 at) {
    Il2CppObject* o = DispenserAt(at);
    return o && CallBool0(W.mPressing, o);
}
static Il2CppObject* PressOut(Vec3 at, Il2CppObject* prof, int32_t team, bool noLoot, int32_t seed, double* lasts) {
    Il2CppObject* o = DispenserAt(at);
    // one that's switched off would never finish it
    if (!o || !g_news.mOn || !CallBool0(g_news.mOn, o) || CallBool0(W.mPressing, o)) return nullptr;
    alignas(16) uint8_t order[0x80] = {};  // SosigOrder: nothing loaded ahead, nothing done to it afterwards
    memcpy(order + W.ordProf - 0x10, &prof, sizeof(prof));
    memcpy(order + W.ordTeam - 0x10, &team, 4);
    order[W.ordNoLoot - 0x10] = noLoot;
    order[W.ordSeed - 0x10] = 1;  // int?: has one, and which
    memcpy(order + W.ordSeed - 0x10 + 4, &seed, 4);
    void* a[1] = {order};
    Mirroring m;
    if (!SafeCall(W.mPress, o, a, "a Sosig out of the dispenser")) return nullptr;
    char* st = (char*)o + W.offPress - 0x10;
    Il2CppObject* s = *(Il2CppObject**)(st + W.offPressSosig);
    if (!*(bool*)(st + W.offPressOn) || !UAlive(s)) return nullptr;
    const float whole = *(float*)((char*)o + W.offPressLasts);
    *(float*)(st + W.offPressDone) = 0.1f;  // the host's is a trip ahead; what it holds is put right in the first quarter
    *lasts = whole > 0.1f && whole < 10.f ? whole * 0.9 + 0.1 : 2.0;
    static int logs = 0;
    if (LogMore(logs, 20)) LOG("155: your friend's dispenser at (%.1f, %.1f, %.1f) makes a Sosig: yours presses it out too, %.1f s", at.x, at.y, at.z, *lasts);
    return s;
}

#include "vendo.inc"
#include "tubes.inc"
#include "weather.inc"
#include "levers.inc"
static void LidFrame(double now, uint32_t level, bool together);  // lids.inc (W1)
static void PropsFrame(double now, uint32_t level, bool together);  // props.inc

static uint8_t DoorFlags(Il2CppObject* d) {
    uint8_t f = *(bool*)((char*)d + W.offShould) ? DF_OPEN : 0;
    Il2CppObject* c = W.mCoinUnlock && W.offUnlocked ? RefAt(d, W.offCoin) : nullptr;
    if (Alive(c) && *(bool*)((char*)c + W.offUnlocked)) f |= DF_COIN;
    Il2CppObject* g = W.mUnlocked && W.offAccepted ? RefAt(d, W.offLocks) : nullptr;
    void* slots = Alive(g) ? RefAt(g, W.offSlots) : nullptr;
    for (uint32_t i = 0, n = slots ? il2cpp_array_length(slots) : 0; i < n && i < 4; i++) {
        Il2CppObject* s = (Il2CppObject*)ArrayAt(slots, i);
        if (Alive(s) && *(bool*)((char*)s + W.offAccepted)) f |= DF_CARD0 << i;
    }
    return f;
}

static void SendThing(const WorldThing& t) {
    QueueEvent(EV_WORLD, t.kind, t.flags, t.pos.x, t.pos.y, t.pos.z, 0);
    EditLast(EV_WORLD, [](Ev& e) { memcpy(&e.f[3], &g_w.level, 4); });
}

#include "chips.inc"

static bool SecHoldsDoor(Il2CppObject* door);  // weenies.inc: a Sec Weenie keeps it locked here

static uint8_t FlagsOf(const WorldThing& t, Il2CppObject* o) {
    return t.kind == WK_DOOR ? DoorFlags(o) : t.kind == WK_NODE ? NodeFlags(t, o) : (uint8_t)*(bool*)((char*)o + (t.kind == WK_BAR ? W.offBarDead : W.offBroken));
}

static void ApplyThing(WorldThing& t, uint8_t to) {
    Il2CppObject* o = il2cpp_gchandle_get_target(t.h);
    if (!Alive(o)) return;
    Mirroring m;
    if (t.kind == WK_PROP) {
        if (to && !*(bool*)((char*)o + W.offBroken)) SafeInvoke(W.mBreak, o, nullptr, "breaking something");
        t.flags |= to;
        return;
    }
    if (t.kind == WK_BAR) {
        if (to && !*(bool*)((char*)o + W.offBarDead)) {
            float hit = *(float*)((char*)o + W.offBarHealth) + *(float*)((char*)o + W.offBarLeast) + 1.f;
            void* a[1] = {&hit};
            SafeInvoke(W.mBarHit, o, a, "knocking out a vent's bar");
            LOG("your friend knocked out a vent's bar at (%.1f, %.1f, %.1f): %s (W1)", t.pos.x, t.pos.y, t.pos.z, *(bool*)((char*)o + W.offBarDead) ? "out here too" : "still in here");
        }
        t.flags |= to;
        return;
    }
    if (t.kind == WK_NODE) {
        ApplyNode(t, o, to);
        return;
    }
    uint8_t now = DoorFlags(o);
    if ((to & DF_COIN) && !(now & DF_COIN) && Alive(RefAt(o, W.offCoin))) SafeInvoke(W.mCoinUnlock, RefAt(o, W.offCoin), nullptr, "unlocking a door");
    if (to & ~now & DF_CARDS) {
        Il2CppObject* g = RefAt(o, W.offLocks);
        void* slots = Alive(g) && W.mUnlocked ? RefAt(g, W.offSlots) : nullptr;
        bool all = slots != nullptr;
        for (uint32_t i = 0, n = slots ? il2cpp_array_length(slots) : 0; i < n; i++) {
            Il2CppObject* s = (Il2CppObject*)ArrayAt(slots, i);
            if (!Alive(s)) continue;
            bool& in = *(bool*)((char*)s + W.offAccepted);
            if (i < 4 && !in && (to & DF_CARD0 << i)) {
                in = true;
                if (Il2CppObject* light = RefAt(s, W.offLight))
                    if (Alive(light)) SetActive(light, true);
            }
            all &= in;
        }
        if (all) SafeInvoke(W.mUnlocked, g, nullptr, "unlocking a door");
    }
    bool held = (to & ~now & DF_OPEN) && SecHoldsDoor(o);  // a Sec Weenie keeps it shut here: it opens when that lets go
    if (held) {
        static int logs = 0;
        if (LogMore(logs, 10)) LOG("your friend opened a door at (%.1f, %.1f, %.1f) that a Sec Weenie keeps locked here: it stays shut", t.pos.x, t.pos.y, t.pos.z);
    } else if ((to ^ now) & DF_OPEN) {
        bool open = to & DF_OPEN;
        void* a[1] = {&open};
        SafeInvoke(W.mSetOpen, o, a, "opening a door");
    }
    if ((to & DF_OPEN) && !held) t.friendOpenAt = NowSec();
    t.flags = DoorFlags(o);
    // the host's lock counts: the joiner's door shuts too
    if (held && Leads()) SendThing(t);
}

// A door changed in this game
static bool g_doorsTogether = false;  // 25: the friend's head only counts in the same scene
static bool EndGateDoor(Il2CppObject* door);  // leaks.inc
static void LeaksFrame(double now, uint32_t level, bool together);
static bool DoorChangeIsNews(WorldThing& t, Il2CppObject* o, uint8_t was, uint8_t f, double now) {
    if (now - t.flipsSince > 3.0) t.flipsSince = now, t.flips = 0;
    if (++t.flips >= 4 && !t.flapLogged) {
        t.flapLogged = true;
        LOG("a door at (%.1f, %.1f, %.1f) keeps opening and closing (%d times in %.1f s)", t.pos.x, t.pos.y, t.pos.z, t.flips,
            now - t.flipsSince);
    }
    bool shut = (was & DF_OPEN) && !(f & DF_OPEN);
    bool fresh = now - t.friendOpenAt < kFriendOpenHolds, near = false;
    if (shut && !fresh && now - t.friendOpenAt < kFriendNearHolds && PeerLive() && g_doorsTogether && !TEST_SWITCH("DOOR25_OFF")) {
        near = AnyFriend([&] {
            float x = g_remote.head.px - t.pos.x, y = g_remote.head.py - t.pos.y, z = g_remote.head.pz - t.pos.z;
            return FriendHere() && x * x + z * z < kFriendNearDoor * kFriendNearDoor && fabsf(y) < 3.f;
        });
    }
    if (!(shut && (fresh || near))) return true;
    if (EndGateDoor(o)) return true;  // 176: the gate at the end shuts on whoever is in it
    if (SecHoldsDoor(o)) return true;  // a Sec Weenie shut and locked it: that's news, not to be undone
    static int logs = 0;
    if (LogMore(logs, 10)) LOG(near ? "your game shut the door your friend opened at (%.1f, %.1f, %.1f) while they are in it; it stays open (25)"
                              : "your game shut the door your friend just opened at (%.1f, %.1f, %.1f); it stays open", t.pos.x, t.pos.y, t.pos.z);
    Mirroring m;
    bool open = true;
    void* a[1] = {&open};
    SafeInvoke(W.mSetOpen, o, a, "keeping a door open");
    t.flags = DoorFlags(o);
    return false;
}

static void OnWorldEvent(const Ev& e) {
    uint32_t level;
    memcpy(&level, &e.f[3], 4);
    if (level != g_w.level || !g_w.scans) {  // they're a little ahead: kept until this game is there
        // Arriving together, the friend's question came before this game had looked at its level
        if (e.a == WK_ASK && TEST_SWITCH("ASKLATE_OFF")) return;
        if (e.a == WK_ASK)
            for (auto& o : g_w.early)
                if (o.a == WK_ASK) return;  // once is enough
        if (g_w.early.size() > 4000) g_w.early.clear();
        g_w.early.push_back(e);
        return;
    }
    if (e.a == WK_ASK) {  // they came in after us, or at the same time
        To to(g_who);
        int n = 0;
        for (auto& t : g_things) {
            ChipLater(t);
            if (t.flags) SendThing(t), n++;
        }
        static int logs = 0;
        if (LogMore(logs, 10)) LOG("your friend asked what's different in this level: %d doors, Sec boxes and broken things told", n);
        return;
    }
    if (e.a == WK_ALARM) {
        Il2CppObject* s = W.alarmOk ? SingletonOf(W.Security) : nullptr;
        if (!s) return;
        bool on = *(bool*)((char*)s + W.offActive);
        const bool sane = SaneF(e.f[0]) && SaneF(e.f[1]) && SaneF(e.f[2]);
        struct { bool has; Vec3 at; } where = {(e.b & 2) && sane, {e.f[0], e.f[1], e.f[2]}};  // Nullable<Vector3>
        void* a[1] = {&where};
        Mirroring m;
        if (e.b & 1) {
            LOG("your friend set off the alarm");
            SafeInvoke(W.mAlert, s, a, "sounding the alarm");
        } else if (on) {
            SafeInvoke(W.mCancel, s, nullptr, "ending the alarm");
        }
        g_w.alarm = *(bool*)((char*)s + W.offActive);
        g_w.alarmStart = *(float*)((char*)s + W.offStart);
        return;
    }
    if (!SaneF(e.f[0]) || !SaneF(e.f[1]) || !SaneF(e.f[2])) return;
    WorldThing* best = nullptr;
    float bd = 0.5f * 0.5f;
    for (auto& t : g_things) {
        float x = t.pos.x - e.f[0], y = t.pos.y - e.f[1], z = t.pos.z - e.f[2], d = x * x + y * y + z * z;
        if (t.kind == e.a && d < bd) bd = d, best = &t;
    }
    if (best) {
        ApplyThing(*best, (uint8_t)e.b);
        return;
    }
    static int logs = 0;
    if (LogMore(logs, 10))
        LOG("your friend's %s at (%.1f, %.1f, %.1f) isn't here", e.a == WK_DOOR ? "door" : e.a == WK_NODE ? "Sec box" : e.a == WK_BAR ? "vent bar" : "broken thing", e.f[0], e.f[1], e.f[2]);
}

// What the friend sent about this level before this game had looked at it
static void ReplayEarlyWorld() {
    std::vector<Ev> q;
    q.swap(g_w.early);
    for (auto& e : q) OnWorldEvent(e);
}

// Find this level's doors and breakable things (a level may still be adding some at first)
enum { kScanSteps = 12 };
static void ScanWorld(int step = -1) {
    auto now = [&](int s) { return step < 0 || step == s; };
    if (now(0)) ScanVendos();
    if (now(1)) ScanTubes(step < 0 ? -1 : 0);
    if (step == 8) ScanTubes(1);
    if (step == 9) ScanTubes(2);
    if (now(2)) ScanWeather(step < 0 ? -1 : 0);
    if (step == 10) ScanWeather(1);
    auto add = [&](Il2CppObject* o, uint8_t kind) {
        for (auto& t : g_things)
            if (il2cpp_gchandle_get_target(t.h) == o) return;
        Il2CppObject* tr = CallObj0(H.mCompTransform, o);
        if (!Alive(tr) || g_things.size() >= 6000) return;
        g_things.push_back({il2cpp_gchandle_new(o, false), kind, 0, GetPos(tr)});
        WorldThing& t = g_things.back();
        if (kind == WK_NODE) FindChip(t, o);
        t.flags = FlagsOf(t, o);
    };
    if (W.doorOk && now(3))
        for (auto* o : AllOf(W.doorType)) add(o, WK_DOOR);
    if (W.propOk && now(4))
        for (auto* o : AllOf(W.propType)) add(o, WK_PROP);
    if (W.barOk && now(11))  // switched off ones too: their room may be out of sight
        for (auto* o : AllOf(W.barType, true)) add(o, WK_BAR);
    if (W.nodeOk && now(7)) {
        for (auto& t : g_things)  // the chips come a little after the level
            if (Il2CppObject* o = t.kind == WK_NODE && !t.chip ? il2cpp_gchandle_get_target(t.h) : nullptr)
                if (Alive(o)) FindChip(t, o);
        for (auto* o : AllOf(W.nodeType)) add(o, WK_NODE);
    }
    if (W.laserOk && now(5))
        for (auto* o : AllOf(W.laserType)) {
            bool have = false;
            for (auto& l : g_lasers) have |= il2cpp_gchandle_get_target(l.h) == o;
            Il2CppObject* tr = have ? nullptr : CallObj0(H.mCompTransform, o);
            if (!Alive(tr) || g_lasers.size() >= 1000) continue;
            LaserEmitter l = {il2cpp_gchandle_new(o, false), GetPos(tr), GetRot(tr), {}, 0, -1e9, -1e9, -1e9};
            for (float& f : l.last) f = -1;
            g_lasers.push_back(l);
        }
    if (W.extrudeOk && now(6))
        for (auto* o : AllOf(W.extruderType)) {
            bool have = false;
            for (auto& x : g_extruders) have |= il2cpp_gchandle_get_target(x.first) == o;
            if (!have) g_extruders.push_back({il2cpp_gchandle_new(o, false), *(bool*)((char*)o + W.offCanSpawn)});
        }
}

static void ForgetWorld() {
    ForgetVendos();
    ForgetTubes();
    ForgetLevers();
    ForgetTippies();
    ForgetAtms();
    ForgetWeather();
    for (auto& t : g_things) {
        il2cpp_gchandle_free(t.h);
        if (t.chip) il2cpp_gchandle_free(t.chip);
    }
    for (auto& x : g_extruders) il2cpp_gchandle_free(x.first);
    for (auto h : g_recyclers) il2cpp_gchandle_free(h);
    for (auto& l : g_lasers) il2cpp_gchandle_free(l.h);
    g_lasers.clear();
    g_things.clear();
    g_extruders.clear();
    g_recyclers.clear();
    g_usedHere.clear();
}

// Joiner: no reinforcements of our own while the host's count
static void HoldReinforcements(bool hold) {
    Il2CppObject* s = W.Security && W.offDispatch ? SingletonOf(W.Security) : nullptr;
    if (hold == g_w.held && !hold) return;
    if (s) {
        bool& sw = *(bool*)((char*)s + W.offDispatch);
        if (hold && !g_w.held) g_w.dispatch = sw;
        sw = hold ? false : g_w.dispatch;
    }
    for (auto& x : g_extruders) {
        Il2CppObject* o = il2cpp_gchandle_get_target(x.first);
        if (Alive(o)) *(bool*)((char*)o + W.offCanSpawn) = hold ? false : x.second;
    }
    if (hold != g_w.held) LOG(hold ? "reinforcements come from the host's game now" : "reinforcements come from your own game again");
    g_w.held = hold;
}

// Which shared items lie in a recycler, as of now: if they vanish, they were recycled
static void WatchRecyclers(double now) {
    if (!W.recycleOk || !NetOn() || g_net.empty()) return;
    // the vendo's app is made when it's opened
    bool any = false, known = false;
    for (auto& it : g_net) any |= !it.mine && !it.lookalike && UAlive(it.key);
    for (auto h : g_recyclers) known |= Alive(il2cpp_gchandle_get_target(h));
    if (!any) return;
    if (now - g_w.lastRecyclers > (VD.ok ? 2.0 : known ? 12.0 : 4.0)) {
        g_w.lastRecyclers = now;
        // only where an item of the friend's is: the app belongs to a vending machine
        std::vector<Il2CppObject*> found;
        for (auto& v : g_vendos) {
            Il2CppObject* o = il2cpp_gchandle_get_target(v.h);
            bool near = false;
            for (auto& it : g_net) {
                if (it.mine || it.lookalike) continue;
                float x = it.cur.px - v.pos.x, y = it.cur.py - v.pos.y, z = it.cur.pz - v.pos.z;
                near |= x * x + y * y + z * z < 3.f * 3.f;
            }
            Il2CppObject* go = near && UAlive(o) ? CallObj0(H.mCompGameObject, o) : nullptr;
            void* arr = UAlive(go) ? GetComponentsDeep(go, W.recyclerType) : nullptr;
            for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c; i++) found.push_back((Il2CppObject*)ArrayAt(arr, i));
        }
        if (!VD.ok) found = AllOf(W.recyclerType);
        if (!found.empty()) {
            for (auto h : g_recyclers) il2cpp_gchandle_free(h);
            g_recyclers.clear();
            for (auto* o : found) g_recyclers.push_back(il2cpp_gchandle_new(o, false));
        }
    }
    for (auto h : g_recyclers) {
        Il2CppObject* app = il2cpp_gchandle_get_target(h);
        Il2CppObject* list = Alive(app) ? RefAt(app, W.offBodies) : nullptr;
        int n = 0;
        ListAt(list, 0, &n);
        for (int i = 0; i < n && i < 500; i++) {
            Il2CppObject* v = ListAt(list, i, &n);
            if (!UAlive(v)) continue;
            for (auto& it : g_net)
                if (!it.mine && !it.lookalike && UAlive(it.key) && (it.key == v || KeyVrb(it.key) == KeyVrb(v))) g_usedHere[it.id] = now;
        }
    }
}

#pragma pack(push, 1)
struct LaserEntry {
    float pos[3];      // the emitter: where the level put it, and how it's turned
    int8_t rot[4];
    uint8_t n;
    uint16_t dirs;     // a bit for each laser: which way it goes
    uint16_t at[16];   // where each is on its line, 0 to 65535 (only n are sent)
};
#pragma pack(pop)
static int8_t Q8(float v) { return (int8_t)lrintf((v > 1 ? 1 : v < -1 ? -1 : v) * 127.f); }
static const size_t kLaserEntryHead = offsetof(LaserEntry, at);

static int LaserArrays(Il2CppObject* o, float** pos, uint8_t** dir, float** turn) {
    void *p = RefAt(o, W.offLasPos), *d = RefAt(o, W.offLasDir), *t = RefAt(o, W.offLasTurn);
    if (!p || !d || !t) return 0;  // not started yet
    uint32_t n = il2cpp_array_length(p);
    if (n > il2cpp_array_length(d)) n = il2cpp_array_length(d);
    if (n > il2cpp_array_length(t)) n = il2cpp_array_length(t);
    *pos = (float*)((char*)p + 0x20), *dir = (uint8_t*)d + 0x20, *turn = (float*)((char*)t + 0x20);
    return n > 16 ? 16 : (int)n;
}

static void LaserFrame(double now, bool together) {
    char buf[kNetMaxPlain];
    size_t len = 0;
    auto flush = [&]() {
        if (len > 12 && g_havePeer) NetSend(buf, len);
        len = 0;
    };
    for (auto& l : g_lasers) {
        Il2CppObject* o = il2cpp_gchandle_get_target(l.h);
        float *pos, *turn;
        uint8_t* dir;
        int n = Alive(o) ? LaserArrays(o, &pos, &dir, &turn) : 0;
        if (!n) continue;
        uint16_t dirs = 0;
        bool moved = false;
        for (int i = 0; i < n; i++) {
            if (dir[i]) dirs |= 1 << i;
            moved |= pos[i] != l.last[i];
            l.last[i] = pos[i];
        }
        if (moved) l.moved = now;
        bool turned = dirs != l.dirs;
        l.dirs = dirs;
        if (!together || now - l.moved > 0.3 || now - l.sent < (turned ? 0.03 : 0.2)) continue;
        if (!Leads() && now - l.got < 2.0) continue;
        l.sent = now;
        LaserEntry e = {{l.pos.x, l.pos.y, l.pos.z}, {Q8(l.rot.x), Q8(l.rot.y), Q8(l.rot.z), Q8(l.rot.w)}, (uint8_t)n, dirs, {}};
        for (int i = 0; i < n; i++) e.at[i] = (uint16_t)((pos[i] < 0 ? 0 : pos[i] > 1 ? 1 : pos[i]) * 65535.f + 0.5f);
        size_t el = kLaserEntryHead + 2 * n;
        if (len + el > sizeof(buf)) flush();
        if (!len) {
            memcpy(buf, kLaserMagic, 4);
            memcpy(buf + 4, &g_mySession, 4);
            memcpy(buf + 8, &g_w.level, 4);
            len = 12;
        }
        memcpy(buf + len, &e, el);
        len += el;
    }
    flush();
}

static void OnLaserPacket(const char* buf, size_t n) {
    uint32_t session, level;
    if (n < 12 || !W.laserOk) return;
    memcpy(&session, buf + 4, 4);
    memcpy(&level, buf + 8, 4);
    if (!E.peerSession || session != E.peerSession || level != g_w.level) return;
    double now = NowSec();
    float levelTime = ((float (*)(const MethodInfo*))MethodPtr(W.mLevelTime))(W.mLevelTime);
    for (size_t o = 12; o + kLaserEntryHead <= n;) {
        LaserEntry e = {};
        memcpy(&e, buf + o, kLaserEntryHead);
        if (!e.n || e.n > 16 || o + kLaserEntryHead + 2 * e.n > n) return;
        memcpy(e.at, buf + o + kLaserEntryHead, 2 * e.n);
        o += kLaserEntryHead + 2 * e.n;
        if (!SaneF(e.pos[0]) || !SaneF(e.pos[1]) || !SaneF(e.pos[2])) continue;
        LaserEmitter* best = nullptr;
        float bd = 0.3f * 0.3f;
        for (auto& l : g_lasers) {
            float x = l.pos.x - e.pos[0], y = l.pos.y - e.pos[1], z = l.pos.z - e.pos[2], d = x * x + y * y + z * z;
            float dot = fabsf(l.rot.x * e.rot[0] + l.rot.y * e.rot[1] + l.rot.z * e.rot[2] + l.rot.w * e.rot[3]) / 127.f;
            if (dot < 0.98f) continue;  // several can hang in one place, each its own way
            if (d < bd) bd = d, best = &l;
        }
        Il2CppObject* obj = best ? il2cpp_gchandle_get_target(best->h) : nullptr;
        float *pos, *turn;
        uint8_t* dir;
        if (!Alive(obj) || LaserArrays(obj, &pos, &dir, &turn) != e.n) continue;
        if (!FromLead() && now - best->moved < 0.5) continue;  // it runs here: ours counts
        best->got = now;
        float length = fabsf(*(float*)((char*)obj + W.offLasLen));
        for (int i = 0; i < e.n; i++) {
            float want = e.at[i] / 65535.f, off = want - pos[i];
            pos[i] = fabsf(off) * length > 0.5f ? want : pos[i] + off * 0.5f;
            dir[i] = e.dirs >> i & 1;
            turn[i] = levelTime + 1.5f;  // ours doesn't turn by itself (unless nothing comes any more)
            best->last[i] = pos[i];
        }
        best->dirs = e.dirs;
    }
}

// Doors, breakable things and Sec boxes: what changed here is told, once
static void ThingsFrame(double now) {
    for (auto& t : g_things) {
        Il2CppObject* o = il2cpp_gchandle_get_target(t.h);
        if (!Alive(o)) continue;
        uint8_t f = FlagsOf(t, o);
        if (f == t.flags) continue;
        uint8_t was = t.flags;
        t.flags = f;
        if (t.kind == WK_DOOR && !DoorChangeIsNews(t, o, was, f, now)) continue;
        if (t.kind == WK_BAR) LOG("a vent's bar at (%.1f, %.1f, %.1f) was knocked out: %s (W1)", t.pos.x, t.pos.y, t.pos.z, GroupSession() ? "your friend is told" : "nobody to tell");
        if (t.kind == WK_NODE) LOG("a Sec box at (%.1f, %.1f, %.1f) %s", t.pos.x, t.pos.y, t.pos.z, !f ? "has power again" : f & NF_TAKEN ? "is off: its chip was pulled out" : "is off: its chip was shot out");
        if (GroupSession()) SendThing(t);
    }
    NodesFrame(now);
}

static void WorldFrame(uint32_t scene) {
    g_searchTurn = true;
    if (!g_cfg.syncEnemies || g_cfg.mode == Config::OFF) return;  // sync_enemies: the level and who's in it
    if (!W.tried) ResolveWorld();
    if (!VD.tried && W.tried && g_cfg.syncVendo) ResolveVendo();
    if (!TB.tried && W.tried && NA.ok) ResolveTubes();
    if (!WE.tried && W.tried && g_cfg.syncWeather) ResolveWeather();
    double now = NowSec();
    uint32_t level = scene * 31u + (uint32_t)g_levelSeedNow;
    bool ready = !(R.ok && g_here.loading) && (!g_here.fac || g_here.state == 1);
    if (level != g_w.level) {
        ForgetWorld();
        std::vector<Ev> keep;
        for (auto& e : g_w.early) {
            uint32_t k;
            memcpy(&k, &e.f[3], 4);
            if (k == level) keep.push_back(e);
        }
        g_w = {};
        g_w.level = level;
        g_w.early.swap(keep);
    }
    if (!ready) return;
    if (!g_w.since) g_w.since = now;
    static const double kScanAt[4] = {0, 2, 6, 15};
    if (g_w.scans < 4 && now - g_w.since >= kScanAt[g_w.scans]) {
        bool first = !g_w.scans, all = true;
        if (first && !SpreadScans()) {
            TIMED_D("level: first scan");
            ScanWorld();
        } else {  // one kind of thing a frame
            SearchTurn();
            double t0 = NowSec();
            if (first) { TIMED_D("level: first scan"); ScanWorld(g_w.scanStep); }
            else { TIMED_D("level: scan"); ScanWorld(g_w.scanStep); }
            g_w.scanWorst = fmax(g_w.scanWorst, NowSec() - t0);
            all = ++g_w.scanStep >= kScanSteps;
            // Later ones only add: the frame goes on
            if (!all && (first || !SpreadScans())) return;
        }
        if (all) {
            g_w.scanStep = 0;
            if (!g_w.scans++ && !g_things.empty()) LOG("level: %d doors and breakable things, %d machines for enemies", (int)g_things.size(), (int)g_extruders.size());
            if (first && SpreadScans()) LOG("level: looked for its things over %d frames (%.2f s), at most %.1f ms in one (7)", (int)kScanSteps, NowSec() - g_w.since, g_w.scanWorst * 1000);
            ReplayEarlyWorld();
        }
    }
    NewsFrame(now);
    bool together = PeerLive() && GroupSession() && g_remote.sceneHash == scene;
    if (together && g_w.asked != SessionsHere()) {
        g_w.asked = SessionsHere();
        SendThing({0, WK_ASK, 0, {0, 0, 0}});
    }
    HoldReinforcements(!Leads() && together && S.enemyOk && g_here.fac && !LeadGone());
    g_doorsTogether = together;
    { TIMED_D("level: doors and things"); ThingsFrame(now); }
    if (Il2CppObject* s = W.alarmOk ? SingletonOf(W.Security) : nullptr) {
        bool on = *(bool*)((char*)s + W.offActive);
        float start = *(float*)((char*)s + W.offStart);
        if (g_w.alarmKnown && GroupSession() && (on != g_w.alarm || (on && start != g_w.alarmStart))) {
            const char* where = (char*)s + W.offWhere;
            WorldThing t = {0, WK_ALARM, (uint8_t)(on ? 1 : 0), {0, 0, 0}};
            if (on && *(bool*)where) t.flags |= 2, memcpy(&t.pos, where + 4, 12);
            SendThing(t);
        }
        g_w.alarmKnown = true;
        g_w.alarm = on;
        g_w.alarmStart = start;
    }
    if (W.laserOk) { TIMED_D("level: lasers"); LaserFrame(now, together); }
    { TIMED_D("level: vendos"); VendoFrame(now, together); }
    { TIMED_D("level: loot tubes"); TubeFrame(now, together); }
    { TIMED_D("level: grinder"); GrinderFrame(together); }
    { TIMED_D("level: levers"); LeverSyncFrame(now, g_w.level, together); }
    { TIMED_D("level: lids"); LidFrame(now, g_w.level, together); }
    { TIMED_D("level: what blows up"); PropsFrame(now, g_w.level, together); }
    { TIMED_D("level: tippy"); TippyFrame(now, g_w.level, together); }
    { TIMED_D("level: ATM"); AtmFrame(now, g_w.level, together); }
    { TIMED_D("level: nanites"); LeaksFrame(now, g_w.level, together); }
    { TIMED_D("level: alarm buttons"); AlarmBtnFrame(now, g_w.level, together); }
    { TIMED_D("level: weather"); WeatherFrame(now, together); }
    { TIMED_D("level: recyclers"); WatchRecyclers(now); }
}
