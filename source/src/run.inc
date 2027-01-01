// ==== playing a run together ====
// The game's own code calls Facility.StartRun, the grinder methods and so on directly
// How a run goes: Hub: the grinder makes a FacilityRun (its campaign is baked from one seed), then loads the Facility scene

#include "fallen_rules.h"

struct RunApi {
    bool tried = false, ok = false, startOk = false, moveOk = false;
    Il2CppClass *Facility = nullptr, *Config = nullptr, *Scoreboard = nullptr, *Grinder = nullptr, *Hub = nullptr;
    const MethodInfo *mGetRun = nullptr, *mStartRun = nullptr, *mToLevel = nullptr, *mToHub = nullptr,
                     *mLoading = nullptr, *mTransition = nullptr, *mPaused = nullptr, *mUnpause = nullptr, *mContinue = nullptr, *mExitToHub = nullptr,
                     *mCfgMode = nullptr, *mSetRun = nullptr, *mConfigCtor = nullptr, *mRefCreate = nullptr, *mRefGet = nullptr;
    FieldInfo *fLoading = nullptr, *fCurrent = nullptr, *fBoardTask = nullptr;
    size_t offFacState = 0, offFacHub = 0;
    size_t offConfig = 0, offSeed = 0, offSingle = 0, offBaked = 0, offStage = 0;
    size_t offMulti = 0, offRandomSeed = 0, offCfgSeed = 0;
    size_t offLevelSeed = 0, offResults = 0, offEndType = 0, offToHub = 0, offNext = 0, offBiomeLevels = 0;
    size_t offBoardFacility = 0, offBoardHub = 0, offAssetRef = 0, offDead = 0;
    const MethodInfo* mSetHealth = nullptr;
    size_t offGrScene = 0, offGrState = 0, offGrHealth = 0, offModeBring = 0;
} R;

static Il2CppObject* SafeInvoke(const MethodInfo* m, void* self, void** args, const char* what);  // netitems.inc
static bool PeerLive();                                                                         // h3coop.cpp

static FieldInfo* FieldOf(Il2CppClass* k, const char* name) {
    FieldInfo* f = k ? il2cpp_class_get_field_from_name(k, name) : nullptr;
    if (!f) LOG("field not found: %s.%s", k ? il2cpp_class_get_name(k) : "?", name);
    return f;
}

static const MethodInfo* FindMethodArg(Il2CppClass* k, const char* name, int argc, uint32_t idx, const char* part) {
    void* it = nullptr;
    while (const MethodInfo* m = k ? il2cpp_class_get_methods(k, &it) : nullptr) {
        if (strcmp(il2cpp_method_get_name(m), name) || (int)il2cpp_method_get_param_count(m) != argc) continue;
        const char* tn = il2cpp_type_get_name(il2cpp_method_get_param(m, idx));
        if (tn && strstr(tn, part) && MethodPtr(m)) return m;
    }
    LOG("method not found: %s(%d) with a %s", name, argc, part);
    return nullptr;
}

static void ResolveRun() {
    R.tried = true;
    R.Facility = FindClass("Footlong", "Facility");
    Il2CppClass* Run = FindClass("Footlong", "FacilityRun");
    if (!R.Facility || !Run) return;
    R.mGetRun = FindMethod(R.Facility, "get_Run", 0);
    R.mSetRun = FindMethod(R.Facility, "set_Run", 1);
    R.offFacState = FieldOff(R.Facility, "<State>k__BackingField");
    R.offFacHub = FieldOff(R.Facility, "hubScene");
    R.offConfig = FieldOff(Run, "config");
    R.offSeed = FieldOff(Run, "seed");
    R.offSingle = FieldOff(Run, "singleLevel");
    R.offBaked = FieldOff(Run, "bakedCampaign");
    R.offStage = FieldOff(Run, "currentStage");
    R.mStartRun = FindMethod(R.Facility, "StartRun", 1);
    R.mToLevel = FindMethod(R.Facility, "PlayerEnteredGrinderToLevel", 1);
    R.mToHub = FindMethod(R.Facility, "PlayerEnteredGrinderToHub", 0);
    if (R.mStartRun) R.Config = il2cpp_class_from_type(il2cpp_method_get_param(R.mStartRun, 0));
    if (R.Config) {
        R.offMulti = FieldOff(R.Config, "isMultiLevelRun");
        R.offRandomSeed = FieldOff(R.Config, "randomizeSeed");
        R.offCfgSeed = FieldOff(R.Config, "seed");
        R.mConfigCtor = FindMethod(R.Config, ".ctor", 0);
        R.mCfgMode = FindMethod(R.Config, "GetMode", 0);
        if (Il2CppClass* GM = FindClass("Footlong", "FacilityGameMode")) R.offModeBring = FieldOff(GM, "canBringEquipment");
    }
    if (R.mToLevel) {
        Il2CppClass* Level = il2cpp_class_from_type(il2cpp_method_get_param(R.mToLevel, 0));
        R.offLevelSeed = FieldOff(Level, "seed");
        FieldInfo* rf = FieldOf(Level, "results");
        R.offResults = rf ? il2cpp_field_get_offset(rf) : 0;
        if (Il2CppClass* Res = rf ? il2cpp_class_from_type(il2cpp_field_get_type(rf)) : nullptr) {
            R.offEndType = FieldOff(Res, "endType");
            R.offToHub = FieldOff(Res, "returningToHub");
            R.offNext = FieldOff(Res, "nextStage");
        }
    }
    if (Il2CppClass* SM = FindClass("Footlong", "FLSceneManager")) {
        R.mLoading = FindMethod(SM, "get_IsLoadingNewScene", 0);
        R.fLoading = FieldOf(SM, "_loadingScene");
        R.fCurrent = FieldOf(SM, "_currentScene");
        if (Il2CppClass* P = FindClass("Footlong", "Pause")) R.mPaused = FindMethod(P, "get_IsPaused", 0), R.mUnpause = FindMethod(P, "ForceUnpauseGame", 0);
        R.mTransition = FindMethodArg(SM, "SceneTransitionAsync", 3, 1, "SceneTransitionPlayerState");
    }
    if (Il2CppClass* A = FindClass("Footlong.Content", "ReferencableAsset")) R.offAssetRef = FieldOff(A, "RefId");
    if (Il2CppClass* Ref = FindClass("Footlong.Content", "ExternalReference")) {
        R.mRefCreate = FindMethod(Ref, "TryCreate", 2);
        R.mRefGet = FindMethodArg(Ref, "TryGetAsset", 1, 0, "ReferencableAsset");
    }
    R.Scoreboard = FindClass("Footlong", "FacilityScoreboard");
    if (R.Scoreboard) {
        R.offBoardFacility = FieldOff(R.Scoreboard, "facilityScene");
        R.offBoardHub = FieldOff(R.Scoreboard, "hubScene");
        R.fBoardTask = FieldOf(R.Scoreboard, "_sceneLoadTask");
        R.mContinue = FindMethod(R.Scoreboard, "ButtonContinue", 0);
        R.mExitToHub = FindMethod(R.Scoreboard, "ButtonExitToHub", 0);
    }
    R.Grinder = FindClass("Footlong", "SosigGrinder");
    R.Hub = FindClass("Footlong", "HubManager");
    if (R.Grinder) {
        R.offGrScene = FieldOff(R.Grinder, "sceneToLoad");
        R.offGrState = FieldOff(R.Grinder, "keepPlayerStateOnSceneLoad");
        R.offGrHealth = FieldOff(R.Grinder, "keepPlayerHealthOnSceneLoad");
    }
    if (Il2CppClass* P = FindClass("Footlong", "Player")) {
        R.offDead = FieldOff(P, "_isDead");
        R.mSetHealth = FindMethod(P, "SetHealth", 1);
    }

    R.ok = R.mGetRun && R.offFacState && R.offConfig && R.offSeed && R.offBaked && R.offStage && R.offMulti &&
           R.offLevelSeed && R.mLoading;
    R.startOk = R.ok && R.mStartRun && R.mConfigCtor && R.offRandomSeed && R.offCfgSeed && R.mTransition &&
                R.mRefCreate && R.mRefGet && R.offAssetRef && R.fLoading && R.fCurrent;
    R.moveOk = R.startOk && R.mToLevel && R.mToHub && R.offResults && R.offEndType && R.offToHub && R.offNext &&
               R.Scoreboard && R.mContinue && R.mExitToHub && R.offBoardFacility && R.offBoardHub;
    LOG("run state: %s; following a run start: %s; following between levels: %s", R.ok ? "readable" : "unavailable",
        R.startOk ? "available" : "unavailable", R.moveOk ? "available" : "unavailable");
}

// ==== reading where this game is ====

struct StagePos {
    int32_t biome, stage;
    bool operator==(const StagePos& o) const { return biome == o.biome && stage == o.stage; }
    bool operator!=(const StagePos& o) const { return !(*this == o); }
};
static uint32_t PackStage(StagePos s) { return ((uint32_t)(s.biome & 0xffff) << 16) | (uint32_t)(s.stage & 0xffff); }
static StagePos UnpackStage(uint32_t v) { return {(int16_t)(v >> 16), (int16_t)(v & 0xffff)}; }

struct Place {
    Il2CppObject* run = nullptr;
    int32_t seed = 0;
    StagePos stage = {-1, -1};
    uint32_t levelSeed = 0;
    Il2CppObject* fac = nullptr;    // the Facility, when a level is loaded
    int state = -1;                 // its state: 0 loading, 1 playing, 2 finished
    bool loading = false;           // a scene change is under way
    Il2CppObject* board = nullptr;  // the scoreboard between levels
    bool Live() const { return fac && state < 2; }
};

template <class T>
static T At(const void* o, size_t off) {
    T v;
    memcpy(&v, (const char*)o + off, sizeof(T));
    return v;
}

// A level of a run, or null
static Il2CppObject* LevelAt(Il2CppObject* run, StagePos at) {
    Il2CppObject* cfg = run ? At<Il2CppObject*>(run, R.offConfig) : nullptr;
    if (!cfg) return nullptr;
    if (!At<uint8_t>(cfg, R.offMulti)) return R.offSingle ? At<Il2CppObject*>(run, R.offSingle) : nullptr;
    void* baked = At<void*>(run, R.offBaked);
    if (!baked || at.biome < 0 || (uint32_t)at.biome >= il2cpp_array_length(baked)) return nullptr;
    Il2CppObject* biome = (Il2CppObject*)ArrayAt(baked, (uint32_t)at.biome);
    if (!biome) return nullptr;
    if (!R.offBiomeLevels) R.offBiomeLevels = FieldOff(il2cpp_object_get_class(biome), "levels");
    void* levels = R.offBiomeLevels ? At<void*>(biome, R.offBiomeLevels) : nullptr;
    if (!levels || at.stage < 0 || (uint32_t)at.stage >= il2cpp_array_length(levels)) return nullptr;
    return (Il2CppObject*)ArrayAt(levels, (uint32_t)at.stage);
}

static Place ReadPlace() {
    Place p;
    // the call also makes sure the class is set up before its statics are read
    p.run = ((Il2CppObject * (*)(const MethodInfo*))MethodPtr(R.mGetRun))(R.mGetRun);
    p.loading = ((bool (*)(const MethodInfo*))MethodPtr(R.mLoading))(R.mLoading);
    p.fac = SingletonOf(R.Facility);
    if (p.fac) p.state = At<int32_t>(p.fac, R.offFacState);
    if (!p.run) return p;
    p.seed = At<int32_t>(p.run, R.offSeed);
    p.stage = At<StagePos>(p.run, R.offStage);
    // the same value as FacilityRun.GetCurrentLevelSeed
    Il2CppObject* cfg = At<Il2CppObject*>(p.run, R.offConfig);
    Il2CppObject* lvl = cfg && At<uint8_t>(cfg, R.offMulti) ? LevelAt(p.run, p.stage) : nullptr;
    p.levelSeed = (uint32_t)(lvl ? At<int32_t>(lvl, R.offLevelSeed) : p.seed);
    return p;
}

// A content reference's id ("module:path"); a reference starts with that string
static std::string RefText(const void* ref) {
    char id[512] = "";
    if (ref) Utf16ToUtf8(At<Il2CppString*>(ref, 0), id, sizeof(id));
    return id;
}
static std::string SceneText(FieldInfo* f) {
    Il2CppObject* def = nullptr;
    if (f) il2cpp_field_static_get_value(f, &def);
    return Alive(def) ? RefText((char*)def + R.offAssetRef) : std::string();
}

// ==== the run's settings, one event per field ====
// Content references travel as 8-character pieces of their id string

enum { RF_RAW = 1, RF_REF = 2 };
struct RunField {
    uint32_t nameHash, kind;
    uint8_t raw[8];
    std::string ref;
};
static PerFriend<std::vector<RunField>> g_runFieldsOf;  // arriving
#define g_runFields g_runFieldsOf[g_who]
static const uint32_t kSceneField = 0x53434e45u;  // not a setting: the scene the run is played in
static const uint32_t kKeepField = 0x4b454550u;   // nor this: what the grinder lets whoever started it take along

static bool IsContentRef(FieldInfo* f) {
    const char* tn = il2cpp_type_get_name(il2cpp_field_get_type(f));
    return tn && strstr(tn, "ExternalReference");
}
static int RawSize(FieldInfo* f) {
    switch (il2cpp_type_get_type(il2cpp_field_get_type(f))) {
        case 0x02: case 0x04: case 0x05: return 1;  // bool, i1, u1
        case 0x03: case 0x06: case 0x07: return 2;  // char, i2, u2
        case 0x08: case 0x09: case 0x0c: return 4;
        case 0x0a: case 0x0b: case 0x0d: return 8;
        default: return 0;                          // anything else isn't copied
    }
}

static void SendRefField(uint32_t nameHash, const std::string& id) {
    uint32_t chunks = (uint32_t)((id.size() + 7) / 8);
    if (!chunks) chunks = 1;  // empty: one empty piece
    for (uint32_t c = 0; c < chunks; c++) {
        Ev e = {};
        e.type = EV_RUN_FIELD;
        e.a = nameHash;
        e.b = RF_REF | (c << 8) | (chunks << 20);
        size_t at = c * 8, left = id.size() > at ? id.size() - at : 0;
        if (left) memcpy(e.f, id.data() + at, left < 8 ? left : 8);
        PushEvent(e);
    }
}

static int SendRunFields(Il2CppObject* config) {
    int n = 0;
    void* it = nullptr;
    while (FieldInfo* f = il2cpp_class_get_fields(R.Config, &it)) {
        if (il2cpp_field_get_flags(f) & 0x10) continue;  // static
        const char* p = (const char*)config + il2cpp_field_get_offset(f);
        uint32_t name = Fnv(il2cpp_field_get_name(f));
        if (IsContentRef(f)) {
            SendRefField(name, RefText(p));
        } else if (int sz = RawSize(f)) {
            Ev e = {};
            e.type = EV_RUN_FIELD;
            e.a = name;
            e.b = RF_RAW;
            memcpy(e.f, p, sz);
            PushEvent(e);
        } else {
            continue;
        }
        n++;
    }
    return n;
}

static void OnRunField(const Ev& e) {
    uint32_t kind = e.b & 0xff, chunk = (e.b >> 8) & 0xfff;
    if (kind == RF_REF && chunk > 0) {  // next piece of a reference string
        if (!g_runFields.empty() && g_runFields.back().nameHash == e.a && g_runFields.back().ref.size() < 4096)
            g_runFields.back().ref.append((const char*)e.f, strnlen((const char*)e.f, 8));
        return;
    }
    RunField rf;
    rf.nameHash = e.a;
    rf.kind = kind;
    memcpy(rf.raw, e.f, 8);
    if (kind == RF_REF) rf.ref.assign((const char*)e.f, strnlen((const char*)e.f, 8));
    if (g_runFields.size() < 256) g_runFields.push_back(rf);
}

// A content reference from its id; false when this game doesn't have it
static bool MakeRef(const std::string& id, void* out64) {
    if (id.empty()) return false;
    Il2CppString* s = il2cpp_string_new(id.c_str());
    return ((bool (*)(Il2CppString*, void*, const MethodInfo*))MethodPtr(R.mRefCreate))(s, out64, R.mRefCreate);
}

// The friend's run settings in a fresh Config
static Il2CppObject* BuildRunConfig(const std::vector<RunField>& fields) {
    Il2CppObject* cfg = il2cpp_object_new(R.Config);
    if (!cfg) return nullptr;
    ((void (*)(Il2CppObject*, const MethodInfo*))MethodPtr(R.mConfigCtor))(cfg, R.mConfigCtor);
    int set = 0, missing = 0;
    for (const RunField& rf : fields) {
        if (rf.nameHash == kSceneField || rf.nameHash == kKeepField) continue;
        FieldInfo* match = nullptr;
        void* it = nullptr;
        while (FieldInfo* f = il2cpp_class_get_fields(R.Config, &it))
            if (!(il2cpp_field_get_flags(f) & 0x10) && Fnv(il2cpp_field_get_name(f)) == rf.nameHash) match = f;
        if (!match) {
            missing++;
        } else if (rf.kind == RF_RAW && RawSize(match) > 0) {
            uint8_t buf[8];
            memcpy(buf, rf.raw, 8);
            il2cpp_field_set_value(cfg, match, buf);
            set++;
        } else if (rf.kind == RF_REF && IsContentRef(match)) {
            if (rf.ref.empty()) continue;  // not set in their run either
            alignas(16) uint8_t ref[64] = {};
            if (!MakeRef(rf.ref, ref)) {
                LOG("run setting %s: your game doesn't have %s", il2cpp_field_get_name(match), rf.ref.c_str());
                missing++;
                continue;
            }
            il2cpp_field_set_value(cfg, match, ref);
            set++;
        }
    }
    LOG("friend's run settings: %d copied, %d not found", set, missing);
    return cfg;
}

// ==== watching this game, and telling the friend ====

static Place g_here;                // as of the last frame
static GcHandle g_runHandle = 0;    // keeps the run we compare with alive (its address can't be reused)
static bool g_announceRun = false;  // a new run to tell the friend about, once its scene loads
static bool g_quietEnd = false, g_quietHub = false;  // the next such change is us following, not news
static uint32_t g_runScene = 0;
static double g_boardLook = 0, g_boardSince = 0, g_sceneSince = 0, g_lastOwnRun = -1e9, g_ranOwnAt = -1e9;
static std::string g_hubScene;      // its reference id, learned from the Facility or the scoreboard

static void SetRunSeen(const Place& p) {
    if (g_runHandle) il2cpp_gchandle_free(g_runHandle);
    g_runHandle = p.run ? il2cpp_gchandle_new(p.run, false) : 0;
    g_here.run = p.run;
    g_here.seed = p.seed;
    g_here.stage = p.stage;
}

// ==== for how many a level is made (22, crowdlevel.inc) ====
struct LevelFor {
    int32_t seed;
    uint32_t stage;
    uint8_t n;
    int by;  // whose word (player number)
    double at;
    bool made;
};
static std::vector<LevelFor> g_levelFor;
static bool MorePlain() { return IsHost() ? g_plainLevels : g_heardPlain; }  // the host wants levels as they are
static LevelFor* LevelForFind(int32_t seed, uint32_t stage) {
    for (auto& l : g_levelFor)
        if (l.seed == seed && l.stage == stage) return &l;
    return nullptr;
}
static uint8_t LevelForSay(int32_t seed, StagePos at) {
    static const bool off = TEST_SWITCH("MORELEVEL_OFF");
    if (off || at.stage < 0) return 0;
    if (LevelFor* l = LevelForFind(seed, PackStage(at))) return l->n;
    const int n = !GroupSession() || MorePlain() ? 1 : 1 + FriendsIn();
    if (g_levelFor.size() >= 64) g_levelFor.erase(g_levelFor.begin());
    g_levelFor.push_back({seed, PackStage(at), (uint8_t)(n > kMaxPlayers ? kMaxPlayers : n), MyNumber(), NowSec(), false});
    LOG("22: the level at stage %d-%d is for %d", at.biome, at.stage, n);
    return g_levelFor.back().n;
}
static uint8_t LevelForKnown(int32_t seed, StagePos at) {
    const LevelFor* l = LevelForFind(seed, PackStage(at));
    return l ? l->n : 0;
}
static void LevelForHeard(int32_t seed, uint32_t stage, uint8_t n, bool anew) {
    if (!n || n > kMaxPlayers) return;
    LevelFor* l = LevelForFind(seed, stage);
    if (l && l->n == n) return;
    if (l && anew && NowSec() - l->at > 30) l->made = false, l->by = kMaxPlayers;  // the same seed, played again
    if (l && l->made) return LOG("22: a friend's game made this level for %d, this one for %d: enemies and loot differ until they're shared", n, l->n);
    if (l && l->by <= TheirNumber()) return;
    if (!l) g_levelFor.push_back({seed, stage, 0, 0, 0, false}), l = &g_levelFor.back();
    l->n = n, l->by = TheirNumber(), l->at = NowSec();
    LOG("22: the level at stage %d-%d is for %d, says player %d", UnpackStage(stage).biome, UnpackStage(stage).stage, n, l->by + 1);
}
static void LevelForNewRun(int32_t seed) {
    g_levelFor.erase(std::remove_if(g_levelFor.begin(), g_levelFor.end(), [&](const LevelFor& l) { return l.seed == seed && NowSec() - l.at > 30; }), g_levelFor.end());
}

static void SendMove(uint8_t type, StagePos from, StagePos to, int32_t seed, uint8_t toHub) {
    Ev e = {};
    if (type == EV_RUN_START || type == EV_STAGE || (type == EV_LEVEL_END && !toHub)) e.pad[1] = LevelForSay(seed, to);
    else if (type == EV_WHERE) e.pad[1] = LevelForKnown(seed, to);
    e.type = type;
    e.a = PackStage(from);
    e.b = PackStage(to);
    e.pad[0] = toHub;
    memcpy(e.f, &seed, 4);  // raw bits
    PushEvent(e);
    SendEvents(true);
}

// Where the friend is, as they last said (EV_WHERE)
struct PeerPlace {
    bool live = false;  // playing: alive in a level, or between two of them
    int32_t seed = 0;
    StagePos stage = {-1, -1};
    bool waits = false;  // their game has L1 on
    bool over = false;   // ...that stage's level is over for them
    bool starting = false;  // on the way into a run they've just started
};
static PerFriend<PeerPlace> g_peerAtOf;
#define g_peerAt g_peerAtOf[g_who]
static PerFriend<PeerPlace> g_peerWasOf;
#define g_peerWas g_peerWasOf[g_who]        // ...before their game was new to us
static PerFriend<bool> g_peerFreshOf;
#define g_peerFresh g_peerFreshOf[g_who]   // it is, and hasn't said yet where it is
static uint64_t g_whereSent = ~0ull;
static const uint8_t kJoinMe = 2;  // EV_RUN_START.pad[0]: you asked for it, come here
static const uint8_t kFresh = 3;   // ...: started over from the scoreboard, both go to the first level
static const uint8_t kThere = 4;   // ...: you've just come, and this run is going on: it isn't starting
static const uint8_t kBack = 5;    // ...: the same, but whoever was here before you was alive in this very level
static uint8_t g_announceHow = 0;  // one of these two, for the run to announce
static bool g_freshRun = false;    // the run to announce is such a one
// ...to one of them only: who has just come or asked; `next`: at the next level (died in this one, and started their game again)
struct TellRun { bool on = false, next = false; uint8_t how = 0; };
static PerFriend<TellRun> g_tellRunOf;
#define g_tellRun g_tellRunOf[g_who]
static void TellRunNobody() {
    g_announceRun = false;
    for (int i = 0; i < kMaxPlayers; i++) g_tellRunOf[i].on = false;
}

static bool g_inRun = false;  // the same of this game
static bool DeadWaiting();    // L1, below
static bool DeadwaitOn() {  // L1, in this game
    static const bool off = TEST_SWITCH("DEADWAIT_OFF");
    return !off && g_cfg.waitInHub && g_cfg.followLevels && R.moveOk && R.mSetRun;
}

// Whoever is out of a run goes back in only when they choose to (RUNCHOICE_OFF: by themselves, at once)
static bool ChoiceOn() {
    static const bool off = TEST_SWITCH("RUNCHOICE_OFF");
    return !off && DeadwaitOn();
}
static bool OutOf(int32_t seed);         // below
static bool g_sideRun = false;           // the run here is something of your own, done while you wait
static bool g_startingRun = false;       // you're on the way into a run that has just started
static struct { bool on = false; int32_t seed = 0; StagePos stage = {-1, -1}; } g_levelOver;  // the level that's finished here

static void SendWhere(const Place& p, bool dead) {
    if (p.Live() && p.state == 1 && !p.loading) g_inRun = p.run && !dead;
    if (!p.run || (ChoiceOn() && OutOf(p.seed))) g_inRun = false;  // a level you've only just come into may be empty: BackArrives
    if (g_inRun || !p.run) g_startingRun = false;
    if (!GroupSession()) {
        g_whereSent = ~0ull;
        return;
    }
    bool live = g_inRun;
    const bool over = live && g_levelOver.on && g_levelOver.seed == p.seed && g_levelOver.stage == p.stage;
    const uint8_t bits = (live ? 1 : 0) | (over ? 4 : 0) | (g_startingRun && ChoiceOn() ? 8 : 0);
    uint64_t now = ((uint64_t)(uint32_t)p.seed << 32 | PackStage(p.stage)) ^ bits * 0x5a5a000000000000ull;
    if (now == g_whereSent) return;
    g_whereSent = now;
    SendMove(EV_WHERE, p.stage, p.stage, p.seed, bits | (DeadwaitOn() ? 2 : 0));
}

static bool LeaderKeeps(const std::string& scene, int32_t* state, bool* health);
// What the run you're in lets one take along, as its start said: a friend who joins later, from the Hub, is told the same
static struct { int32_t seed = 0, state = 0; bool health = false, known = false; } g_runKeep;
static bool ModeKeeps(Il2CppObject* cfg) {
    bool multi = R.offMulti && At<uint8_t>(cfg, R.offMulti);
    Il2CppObject* mode = R.mCfgMode ? SafeInvoke(R.mCfgMode, cfg, nullptr, "reading a run's mode") : nullptr;
    bool may = Alive(mode) && R.offModeBring && At<uint8_t>(mode, R.offModeBring);
    LOG("this run's mode lets you take along %s%s", may ? "what you carry" : "nothing", multi ? " (a campaign: all of it anyway)" : "");
    return may || multi;
}
static void AnnounceRun(const Place& p, uint8_t how = 0) {
    if (!g_to) TellRunNobody(), g_announceHow = 0;
    if (g_freshRun && !how) how = kFresh;
    g_freshRun = false;
    if (!GroupSession() || !R.startOk || !p.run) return;
    Il2CppObject* cfg = At<Il2CppObject*>(p.run, R.offConfig);
    std::string scene = p.board && !p.loading && R.offBoardFacility ? RefText((char*)p.board + R.offBoardFacility)
                                                                    : SceneText(p.loading ? R.fLoading : R.fCurrent);
    if (!cfg || scene.empty()) {
        LOG("you're in a run, but its settings can't be read; your friend can't follow automatically");
        return;
    }
    int n = SendRunFields(cfg);
    SendRefField(kSceneField, scene);
    if (!TEST_SWITCH("RUNKEEP_OFF")) {
        int32_t keep = 0;
        bool health = false;
        if (p.board || !LeaderKeeps(scene, &keep, &health)) {
            if (g_runKeep.known && g_runKeep.seed == p.seed) keep = g_runKeep.state, health = g_runKeep.health;
            else keep = ModeKeeps(cfg), health = false;
        }
        g_runKeep.seed = p.seed, g_runKeep.state = keep, g_runKeep.health = health, g_runKeep.known = true;
        SendRefField(kKeepField, std::string(keep ? "1" : "0") + (health ? "1" : "0"));
    }
    SendMove(EV_RUN_START, p.stage, p.stage, p.seed, how);
    LOG("told your friend about your run (seed %d, %d settings, stage %d-%d)", p.seed, n, p.stage.biome, p.stage.stage);
}

// Make a run from a config with a given seed
static void EcoRunStarting();  // economy.inc
static bool StartRunWithSeed(Il2CppObject* config, int32_t seed) {
    uint8_t* rnd = (uint8_t*)config + R.offRandomSeed;
    uint8_t was = *rnd;
    *rnd = 0;
    memcpy((char*)config + R.offCfgSeed, &seed, 4);
    void* a[1] = {config};
    EcoRunStarting();
    SafeInvoke(R.mStartRun, nullptr, a, "starting a run");
    *rnd = was;
    Place p = ReadPlace();
    bool ok = p.run && At<Il2CppObject*>(p.run, R.offConfig) == config && p.seed == seed;
    SetRunSeen(p);
    return ok;
}

// A run started from the Hub while the friend is alive in a level of theirs: go there instead
static bool JoinFriendInstead(const Place& p) {
    if (DeadWaiting()) return false;  // L1: from the next level on, not into this one
    if (p.board || !g_cfg.followLevels || !R.startOk || p.Live()) return false;
    int who = 0;
    EachFriend([&] { if (!who && PeerLive() && g_peerAt.live) who = g_who; });
    if (!who) return false;
    To to(who);
    TellRunNobody();
    g_lastOwnRun = -1e9;  // it isn't a run of our own after all
    g_ranOwnAt = NowSec();  // ...but your class was paid for it: menus.inc
    LOG("your friend is in a level already; asking to join them");
    QueueEvent(EV_ASK_RUN, 0);
    return true;
}

// ==== dying (L1): who fell where ====

// You, and what's kept of the run you died in; the friend (one row per player once there are more)
static struct DeadState {
    FallenMe me;
    GcHandle run = 0;          // the run, with your own class in it
    std::string scene;         // where it's played
    double at = -1e9;          // when you died
    bool deciding = false, gear = false, saidFree = false;
    double fetchedAt = -1e9;
    bool join = false;              // you came while the run was going: it has to be made here first...
    std::vector<RunField> fields;   // ...from these
    bool asked = false;             // you want to go in, as soon as it's possible
    int going = 0;                  // 1: a load into the run was asked for; 2: it's loading
    uint32_t saidFor = ~0u;         // the stage and
    int saidWhat = RB_NONE;         // what was said about it on the screen
    // host: what the friend's game does for your save while you're out of that run
    bool owed = false;
    int32_t owedSeed = 0;
    std::vector<FallenXp> xp;       // the experience of its stages
    std::vector<std::string> loot;  // what was up the tubes when you died
    int banked = 0;                 // ...this many of them went into your storage without the friend's word
    uint32_t lootStage = ~0u;       // ...in that stage
    std::vector<uint32_t> orders;   // work orders the friend finished since, each once
    bool lined = false;             // this run has its line in your past runs
    bool late = false;              // you came into this stage in its middle
    uint32_t lateStage = ~0u;
} g_dead;
static bool OutOf(int32_t seed) { return g_dead.me.down && g_dead.me.seed == seed; }
struct FriendDownT { bool on = false; int32_t seed = 0; uint32_t stage = ~0u; bool leaving = false; double at = -1e9; };
static PerFriend<FriendDownT> g_friendDownOf;
#define g_friendDown g_friendDownOf[g_who]
struct FriendLateT { bool on = false; int32_t seed = 0; uint32_t stage = ~0u; };
static PerFriend<FriendLateT> g_friendLateOf;
#define g_friendLate g_friendLateOf[g_who]  // they came into this level in its middle
// Whoever fell stays out until they say they're alive in that run: also for the levels after that one
static bool FriendDown(int32_t seed, StagePos stage) { return g_friendDown.on && g_friendDown.seed == seed && (g_friendDown.stage == PackStage(stage) || ChoiceOn()); }
static bool FriendDownHere() { return g_here.run && g_here.fac && FriendDown(g_here.seed, g_here.stage); }
// 37: the host died, and "things froze for a bit, at least the weenie"
static bool HostOutOff() {
    static const bool off = TEST_SWITCH("HOSTOUT_OFF");
    return off;
}
static bool FriendLeaving() {  // died here, not seen elsewhere yet (once they were, and come back into this level, they count as ever)
    FriendDownT& f = g_friendDown;
    if (f.leaving && (!f.on || g_remote.sceneHash != g_myScene || NowSec() - f.at > 12.0)) f.leaving = false;
    return f.leaving && !HostOutOff();
}
static bool LeadGone() { return FriendsIn() < 2 && !IsHost() && FriendDownHere() && FriendLeaving(); }  // with one friend: the host
static FallenPeer FallenFriend() {
    FallenPeer f;
    f.here = PeerLive() && E.peerSession && g_peerAt.waits;
    f.live = g_peerAt.live || g_peerAt.starting, f.seed = g_peerAt.seed, f.stage = PackStage(g_peerAt.stage), f.over = g_peerAt.over;
    f.down = g_friendDown.on, f.downSeed = g_friendDown.seed, f.downStage = g_friendDown.stage;
    // still being built for them: they say they're in it only once they stand there
    if (!f.live && (g_remote.flags & 1) && g_here.fac && (int32_t)g_remote.runSeed == g_here.seed && g_remote.sceneHash == g_runScene)
        f.live = true, f.seed = g_here.seed, f.stage = PackStage(g_here.stage), f.over = false;
    return f;
}
struct FallenAll { FallenPeer v[kMaxPlayers]; int n = 0; };
static FallenAll FallenFriends() {
    FallenAll a;
    EachFriend([&] { a.v[a.n++] = FallenFriend(); });
    return a;
}
static bool DeadWaiting() {
    if (!g_dead.me.down || !DeadwaitOn()) return false;
    FallenAll f = FallenFriends();
    uint32_t to = 0;
    return FallenNext(g_dead.me, f.v, f.n, &to) != FALL_FREE;
}
static void DeadForget() {
    g_dead.me = FallenMe();
    g_dead.deciding = g_dead.join = g_dead.asked = false;
    g_dead.going = 0, g_dead.saidFor = ~0u, g_dead.saidWhat = RB_NONE;
    g_dead.fields.clear();
    if (g_dead.run) il2cpp_gchandle_free(g_dead.run), g_dead.run = 0;
}
static void DeadFind();                             // deadwait.inc, all of these
static void DropAllYouCarry(Il2CppObject* player);
static void HostLeavesLevel(const Place& p);
static void DeadLevelEnds(const Place& p);
static void DeadGear(const Place& p);
static void DeadGone();
static void OnDeadEvent(const Ev& e);
static void TellLoot(const Place& p);
static void TellBanked();
static void OwedAnew();
static void RunAnew(int32_t seed);
static int RunBackState();
static bool BackWait(const Place& p);
static void BackChoice(const Place& p, const FallenAll& f, int what, uint32_t to);
static bool BackBuild(StagePos at);
static void BackArrives(const Place& p, const FallenAll& f);
static bool CameBack();                             // meet.inc

// ==== dying together ====

struct PeerDeath {
    bool pending = false;
    int32_t seed = 0;
    StagePos stage = {-1, -1};
    double since = 0;
} g_peerDied;
static const void* g_diedIn = nullptr;  // the level (Facility) our death is settled in; only compared

static void GhostBurst(const Vec3* head = nullptr);  // burst.inc
static bool BurstSeen();
static void RememberClass(const Place& p);  // below
static bool PlayerDead(Il2CppObject* player) { return player && R.offDead && At<uint8_t>(player, R.offDead); }

// Say once per level that we died in it
static void TellDeath(const Place& p) {
    if (!p.fac || g_diedIn == p.fac) return;
    g_diedIn = p.fac;
    g_inRun = g_startingRun = false;
    if (!g_cfg.followLevels || !GroupSession()) return;
    const bool own = DeadwaitOn() && AnyFriend([] { return g_peerAt.waits; });
    LOG(own ? "you died in stage %d-%d; your friend goes on" : "you died in stage %d-%d; your friend goes with you", p.stage.biome, p.stage.stage);
    if (FriendsIn() < 2) SendMove(EV_DIED, p.stage, p.stage, p.seed, own);
    else EachFriend([&] {
        if (!FriendIn(g_who)) return;
        To to(g_who);
        SendMove(EV_DIED, p.stage, p.stage, p.seed, DeadwaitOn() && g_peerAt.waits);
    });
}

static void DeadStart(const Place& p, Il2CppObject* player);  // below, after following
static void DeadwaitFrame(const Place& p, Il2CppObject* player);
static void DeathFrame(const Place& p, Il2CppObject* player) {
    if (!p.fac) g_diedIn = nullptr;
    bool dead = PlayerDead(player);
    if (p.fac && p.state == 1 && dead && !p.loading) {
        const bool first = g_diedIn != p.fac;
        if (first) DeadStart(p, player);  // before it's told: who's alive is asked without us
        TellDeath(p);
    }
    DeadwaitFrame(p, player);
    if (!g_peerDied.pending) return;
    auto done = [&]() { g_peerDied = PeerDeath(); };
    if (NowSec() - g_peerDied.since > 60) return done();
    if (!p.run || p.seed != g_peerDied.seed || p.stage != g_peerDied.stage) return;  // perhaps still on the way there
    if (p.board || p.state >= 2 || dead) return done();  // it's over for us too
    if (!p.fac || p.state != 1 || p.loading || !player) return;  // still loading: in a moment
    if (BurstSeen()) return;  // 20: you see them burst first; dying with them at once, your screen was black by then
    done();
    g_diedIn = p.fac;  // they know
    g_inRun = false;
    if (!R.mSetHealth) return;
    LOG("your friend died; so do you");
    float none = 0;
    void* a[1] = {&none};  // what the game itself does when health runs out: the fade, then the scoreboard
    SafeInvoke(R.mSetHealth, player, a, "dying with your friend");
}

static void OwnRunStarted();  // below: it may meet a run of the friend's we were about to follow
static void RememberKeeps();  // below
static void NoteGrinderAgain();
static bool InHub();
static double g_ranFromHub = -1e9;  // you went into a run from there: what you brought is on you in its level
static bool g_backToFollowed = false;  // going back into the friend's run from our own one's level (OwnRunAfterFollowing)
static void OwnRunAfterFollowing();  // below: ...or come after we had followed the friend's already
static void WatchRun(Place& p, uint32_t scene) {
    double now = NowSec();
    if (scene != g_runScene) {
        g_runScene = scene;
        g_sceneSince = now;
        g_boardLook = 0;
    }
    if (p.fac && g_hubScene.empty() && R.offFacHub) g_hubScene = RefText((char*)p.fac + R.offFacHub);
    // the scoreboard has a scene of its own; look for it while a scene without a level starts up
    if (Alive(g_here.board)) p.board = g_here.board;
    if (!p.board && !p.fac && p.run && R.Scoreboard && now - g_sceneSince < 10 && now - g_boardLook > 0.5) {
        g_boardLook = now;
        p.board = FirstObjectOf(R.Scoreboard);
        if (p.board) {
            g_boardSince = now;
            if (R.offBoardHub) g_hubScene = RefText((char*)p.board + R.offBoardHub);
        }
    }

    if (p.run != g_here.run) {
        SetRunSeen(p);
        if (p.run && !p.fac) {
            NoteGrinderAgain();
            g_runKeep.known = !p.board && LeaderKeeps(SceneText(R.fLoading), &g_runKeep.state, &g_runKeep.health);
            g_runKeep.seed = p.seed;
            if (!p.board && InHub()) g_ranFromHub = now;
        }
        if (p.run && !p.fac) RememberKeeps();  // a run that starts in the Hub: what its grinders let you keep
        if (p.run) LevelForNewRun(p.seed);
        if (p.run && DeadWaiting()) {  // a challenge while you wait: nobody is told, and you're fetched out of it
            LOG("a run of your own while you wait (seed %d): your friend isn't told (L1)", p.seed);
            TellRunNobody(), g_inRun = false;
            g_sideRun = true;
        } else if (p.run) {
            if (ChoiceOn()) DeadForget(), RunAnew(p.seed);  // nobody was in the other one any more
            g_sideRun = false, g_startingRun = true;
            g_announceRun = true, g_announceHow = 0;
            g_lastOwnRun = now;
            LOG("new run: seed %d, stage %d-%d", p.seed, p.stage.biome, p.stage.stage);
            g_inRun = false;
            g_freshRun = p.board != nullptr;
            g_peerDied = PeerDeath();
            // sync_seed without follow_levels: joining, your own run gets the seed of the run the host is in
            bool joining = JoinFriendInstead(p);
            if (!joining) OwnRunStarted();
            if (!joining) OwnRunAfterFollowing();
            Who host(SlotOf(0));
            if (!joining && !g_cfg.followLevels && g_cfg.mode == Config::JOIN && g_cfg.syncSeed && R.startOk && PeerLive() && (g_remote.flags & 1) &&
                !p.Live() && (int32_t)g_remote.runSeed != p.seed) {
                Il2CppObject* cfg = At<Il2CppObject*>(p.run, R.offConfig);
                bool ok = cfg && StartRunWithSeed(cfg, (int32_t)g_remote.runSeed);
                LOG(ok ? "your run now uses the host's seed %d" : "couldn't give your run the host's seed %d",
                    (int32_t)g_remote.runSeed);
                Place q = ReadPlace();
                q.board = p.board;
                p = q;
            }
        }
    } else if (p.run && p.stage != g_here.stage) {
        LOG("moving on: stage %d-%d to %d-%d", g_here.stage.biome, g_here.stage.stage, p.stage.biome, p.stage.stage);
        g_sideRun = false;
        int now = 0;  // L1: who died and restarted their game comes in now
        EachFriend([&] {
            if (g_tellRun.next) g_tellRun.on = true, g_tellRun.next = false, g_tellRun.how = 0;
            now |= g_tellRun.on << g_who;
        });
        if (g_cfg.followLevels && !g_announceRun) {
            if (!now) SendMove(EV_STAGE, g_here.stage, p.stage, p.seed, false);
            else for (int s = 1; s < kMaxPlayers; s++)
                if (FriendIn(s) && !(now >> s & 1)) {
                    To to(s);
                    SendMove(EV_STAGE, g_here.stage, p.stage, p.seed, false);
                }
        }
    }

    if (p.Live()) g_levelOver.on = false, RememberClass(p);
    // Left a level: it's finished, and its results say where to
    if (p.fac && p.fac == g_here.fac && g_here.state < 2 && p.state >= 2) {
        g_levelOver.on = true, g_levelOver.seed = p.seed, g_levelOver.stage = p.stage;
        DeadLevelEnds(p);
        Il2CppObject* lvl = LevelAt(p.run, p.stage);
        Il2CppObject* res = lvl && R.offResults ? At<Il2CppObject*>(lvl, R.offResults) : nullptr;
        bool left = res && R.offEndType && At<int32_t>(res, R.offEndType) == 1;
        g_lastOwnRun = -1e9;
        g_inRun = left && !(R.offToHub && At<uint8_t>(res, R.offToHub));
        if (g_quietEnd) {
            g_quietEnd = false;
        } else if (!left) {
            TellDeath(p);  // known already, unless it ended without the player dying
        } else if (g_cfg.followLevels && R.moveOk) {
            bool hub = At<uint8_t>(res, R.offToHub);
            StagePos next = At<StagePos>(res, R.offNext);
            LOG("you left the level (%s); your friend will follow", hub ? "to the Hub" : "to the next one");
            SendMove(EV_LEVEL_END, p.stage, next, p.seed, hub);
        }
    }

    if (p.loading && !g_here.loading) {
        bool hub = !g_hubScene.empty() && SceneText(R.fLoading) == g_hubScene;
        if (hub && p.board && !g_quietHub && g_cfg.followLevels && p.run) SendMove(EV_HUB, p.stage, p.stage, p.seed, true);
        if (hub) TellRunNobody(), g_inRun = g_startingRun = false;
        g_quietHub = false;
    }
    auto may = [&](uint8_t how) {  // kThere: told at the scoreboard too: they wait from now on
        return how >= kThere ? !(p.fac && p.state >= 2) && (p.board || p.loading || p.Live()) : p.loading || p.Live();
    };
    if (g_announceRun && may(g_announceHow)) {
        if (g_cfg.followLevels) AnnounceRun(p, g_announceHow);
        else g_announceRun = false;
    }
    EachFriend([&] {
        if (!g_tellRun.on || !may(g_tellRun.how)) return;
        g_tellRun.on = false;
        To to(g_who);
        if (g_cfg.followLevels) AnnounceRun(p, g_tellRun.how);
    });
}

static void RunOnStreamRestart() { g_whereSent = ~0ull; }  // say where we are once more

// The friend's game is new to us: tell it about the run we're in
static void RunOnNewPeer() {
    g_peerWas = g_peerAt;
    g_peerAt = PeerPlace();
    g_peerFresh = true;
    TellBanked();
    if (ChoiceOn() && g_here.run && !g_sideRun && (g_here.fac ? g_here.state < 2 || g_inRun : g_startingRun || (Alive(g_here.board) && g_inRun))) {
        const bool back = g_here.fac && g_here.state < 2 && g_peerWas.live && !g_peerWas.over && g_peerWas.seed == g_here.seed && g_peerWas.stage == g_here.stage && !FriendDownHere();
        g_tellRun.on = true, g_tellRun.next = false, g_tellRun.how = back ? kBack : kThere;
        LOG(back ? "whoever was here before was alive in this level: if it's them, they come straight in" : "your friend comes while you're in a run: they may join it from the next level on");
        return;
    }
    if (ChoiceOn() && g_sideRun) return;
    if (g_here.fac && FriendDownHere()) {  // L1: back after a restart: they still wait for the next level
        LOG("your friend is back, but they died in this level: they come in at the next one (L1)");
        g_tellRun.next = true;
        return;
    }
    if (g_cfg.followLevels && g_here.run && (g_here.fac || Alive(g_here.board)))
        g_tellRun.on = true, g_tellRun.how = 0;  // from the scoreboard: when the next level loads
}

// ==== following the friend ====

struct Follow {
    uint8_t type = 0;  // the EV_ being followed, 0 = nothing
    int32_t seed = 0;
    StagePos from = {-1, -1}, to = {-1, -1};
    bool toHub = false, forced = false, waitLogged = false, thenHub = false;
    uint8_t how = 0;  // EV_RUN_START: kFresh, kThere...
    bool returned = false;  // your game was closed in the middle of this level: straight back in
    int who = 0;      // whom
    std::vector<RunField> fields;
} g_follow;
static double g_followHold = 0;  // our own last step needs a moment to show in the game's state
// The friend's run we last went into
static Follow g_followed;
static double g_followedAt = -1e9;

// We started a run while the friend's was waiting to be followed: it came in the same moment, before ours was noticed
static void OwnRunStarted() {
    if (g_follow.type != EV_RUN_START) return;
    Who w(g_follow.who);
    if (MineCounts()) {
        LOG("you started a run just as your friend did; they'll follow yours");
        g_follow = Follow();
    } else {
        g_follow.forced = true;
    }
}
// The joiner's own run came after it had already followed the host's into a new one: the host's counts, so go back into it
static void OwnRunAfterFollowing() {
    Who w(g_followed.who);
    if (MineCounts() || g_freshRun || g_follow.type || NowSec() - g_followedAt > 15 || g_followed.seed == g_here.seed) return;  // from the scoreboard: a new run for both
    LOG("your own run started just after you followed your friend into theirs; going back to theirs (seed %d)", g_followed.seed);
    g_follow = g_followed;
    g_follow.forced = true;
    g_followedAt = -1e9;  // once
    g_backToFollowed = true;
}

static void OnRunEvent(const Ev& e) {
    if (e.type == EV_RUN_FIELD) {
        OnRunField(e);
        return;
    }
    Follow f;
    f.type = e.type, f.who = g_who;
    memcpy(&f.seed, e.f, 4);
    f.from = UnpackStage(e.a);
    f.to = UnpackStage(e.b);
    f.toHub = e.pad[0] != 0;
    if (e.pad[1]) LevelForHeard(f.seed, e.b, e.pad[1], e.type == EV_RUN_START && e.pad[0] != kThere && e.pad[0] != kBack);
    if (e.type == EV_WHERE) {
        g_peerAt.live = e.pad[0] & 1, g_peerAt.waits = e.pad[0] & 2, g_peerAt.over = e.pad[0] & 4, g_peerAt.starting = e.pad[0] & 8;
        if (ChoiceOn()) g_peerAt.seed = f.seed, g_peerAt.stage = f.to;
        if (g_peerAt.live && g_peerAt.seed == g_friendDown.seed) {  // they said they died, then that they're alive in that run: back
            if (g_friendDown.on && ChoiceOn() && g_here.fac && g_here.state < 2 && g_here.seed == f.seed && g_here.stage == f.to) {
                g_friendLate.on = true, g_friendLate.seed = f.seed, g_friendLate.stage = PackStage(f.to);
                if (FromHost()) TellLoot(g_here);  // what comes from now on, the host's own game counts
            }
            g_friendDown.on = false;
        }
        g_peerAt.seed = f.seed;
        g_peerAt.stage = f.to;
        // Somebody new, and not in the run you're in: they're out of it like one who died
        if (g_peerFresh && !g_peerAt.live && ChoiceOn() && g_peerAt.waits && g_here.run && !g_sideRun && !OutOf(g_here.seed) && (g_here.fac || Alive(g_here.board)) && !FriendDown(g_here.seed, g_here.stage))
            g_friendDown.on = true, g_friendDown.seed = g_here.seed, g_friendDown.stage = PackStage(g_here.stage);
        g_peerFresh = false;
        return;
    }
    if (e.type == EV_DIED) {
        GhostBurst();
        if (!g_cfg.followLevels) return;
        if (DeadwaitOn() && e.pad[0]) {  // L1: each on their own
            if (g_here.run && f.seed == g_here.seed) {
                g_friendDown.on = true, g_friendDown.seed = f.seed, g_friendDown.stage = PackStage(f.to);
                g_friendDown.leaving = g_remote.sceneHash == g_myScene, g_friendDown.at = NowSec();
                LOG(ChoiceOn() ? "your friend died; you play on, from the next level on they may come back (L1)" : "your friend died; you play on, they're back at the next level (L1)");
            }
            return;
        }
        g_peerDied.pending = true;
        g_peerDied.seed = f.seed;
        g_peerDied.stage = f.to;
        g_peerDied.since = NowSec();
        return;
    }
    if (e.type == EV_ASK_RUN) {
        if (g_here.fac && FriendDownHere() && g_inRun) {  // L1: not into the level they died in
            if (ChoiceOn()) g_tellRun.on = true, g_tellRun.how = kThere;
            else g_tellRun.next = true;
            return;
        }
        To to(g_who);
        if (e.b || !g_inRun) g_tellRun.on = g_here.run != nullptr, g_tellRun.how = 0;  // they can't have us: they come here
        else AnnounceRun(g_here, kJoinMe);
        if (!e.b && !g_inRun) QueueEvent(EV_ASK_RUN, 0, 1);
        return;
    }
    if (e.type == EV_RUN_START) f.fields.swap(g_runFields), f.how = e.pad[0];
    g_runFields.clear();
    if (f.how == kBack && CameBack()) f.how = 0, f.returned = true;
    if (f.how >= kThere && ChoiceOn() && OutOf(f.seed)) {  // you're waiting for that run already
        if (g_dead.join) g_dead.fields.swap(f.fields);
        return;
    }
    if (e.type == EV_RUN_START && e.pad[0] != kFresh && g_dead.me.down && f.seed == g_dead.me.seed && PackStage(f.to) == g_dead.me.stage && DeadWaiting()) return;
    if (!g_cfg.followLevels || !(e.type == EV_RUN_START ? R.startOk : R.moveOk)) return;
    // 22: two others started one in the same moment: the lower number's counts here too
    if (const Follow& had = g_follow.type == EV_RUN_START ? g_follow : g_followed;
        e.type == EV_RUN_START && FriendsIn() > 1 && had.who && had.who != g_who && had.seed != f.seed && NumberOf(had.who) < TheirNumber() &&
        (g_follow.type == EV_RUN_START || NowSec() - g_followedAt < 15)) {
        LOG("two of your friends started a run at once: the one with the lower number counts (22)");
        return;
    }
    if (g_follow.type == EV_RUN_START && e.type != EV_RUN_START && g_follow.seed == f.seed) {
        // still waiting to join that run: just keep track of where they are in it
        if (e.type == EV_STAGE) g_follow.to = f.to;
        else if (e.type == EV_HUB) g_follow = Follow();
        return;
    }
    if (g_follow.type == EV_LEVEL_END && e.type == EV_HUB && g_follow.seed == f.seed) {
        g_follow.thenHub = true;
        return;
    }
    if (e.type == EV_RUN_START && e.pad[0] == kJoinMe) {
        f.forced = true;
    } else if (e.type == EV_RUN_START && NowSec() - g_lastOwnRun < 15 && g_here.seed != f.seed) {
        // both started one at the same time: the host's counts (of two guests: the lower number's)
        if (MineCounts()) {
            LOG("your friend started a run while you did; they'll follow yours");
            return;
        }
        f.forced = true;
    } else if (e.type == EV_RUN_START && e.pad[0] == kFresh) {
        f.forced = true;
    }
    g_follow = f;
}

static double g_loadAskedAt = -1e9;  // g_here says so only from the next frame on
// A load that begins while the game is paused never ends: its fade to black runs on the game's own time
static void EndPause() {
    static const bool off = TEST_SWITCH("LOADPAUSED_OFF");
    if (off || !R.mPaused || !R.mUnpause || !((bool (*)(const MethodInfo*))MethodPtr(R.mPaused))(R.mPaused)) return;
    SafeInvoke(R.mUnpause, nullptr, nullptr, "ending the pause");
    LOG("another place is loaded while you're paused: the pause ends first");
}
static bool LoadScene(const std::string& id, int32_t keepState, bool keepHealth) {
    g_loadAskedAt = NowSec();
    alignas(16) uint8_t ref[64] = {};
    Il2CppObject* def = nullptr;
    if (!MakeRef(id, ref) ||
        !((bool (*)(void*, Il2CppObject**, const MethodInfo*))MethodPtr(R.mRefGet))(ref, &def, R.mRefGet) || !Alive(def)) {
        LOG("your game doesn't have the scene %s", id.c_str());
        return false;
    }
    EndPause();
    void* a[3] = {def, &keepState, &keepHealth};
    Il2CppObject* task = SafeInvoke(R.mTransition, nullptr, a, "changing scene");
    // The scoreboard's buttons only look at the load they started themselves
    if (task && R.fBoardTask && Alive(g_here.board)) il2cpp_field_set_value(g_here.board, R.fBoardTask, task);
    return true;
}

// You just died in a level, and somebody is still alive in the run: everything onto the floor, and in a moment the Hub
static void DeadStart(const Place& p, Il2CppObject* player) {
    FallenAll f = FallenFriends();
    if (!DeadwaitOn() || !FallenAnyAlive(f.v, f.n, p.seed)) return;
    DeadForget();
    g_dead.me.down = true, g_dead.me.seed = p.seed, g_dead.me.stage = PackStage(p.stage);
    g_dead.run = il2cpp_gchandle_new(p.run, false);
    g_dead.scene = SceneText(R.fCurrent);
    g_dead.at = NowSec(), g_dead.deciding = true, g_dead.gear = g_dead.saidFree = false;
    OwedAnew();
    DropAllYouCarry(player);
}
static void DeadwaitFrame(const Place& p, Il2CppObject* player) {
    DeadFind();
    DeadGone();
    DeadGear(p);
    if (!g_dead.me.down) return;
    const double now = NowSec();
    const bool dead = PlayerDead(player);
    FallenAll f = FallenFriends();
    uint32_t to = 0;
    int what = DeadwaitOn() ? FallenNext(g_dead.me, f.v, f.n, &to) : FALL_FREE;
    if (g_dead.deciding) {
        if (p.loading || p.state >= 2 || !p.fac) { g_dead.deciding = false, g_dead.lined = p.state >= 2; return; }
        if (now - g_dead.at < 0.15) return;  // the game acts at 0.5
        g_dead.deciding = false;
        if (what == FALL_FREE || g_hubScene.empty()) {
            LOG(what == FALL_FREE ? "nobody is left in this run: it's over for both (L1)" : "the Hub isn't known: the run is over for you (L1)");
            g_dead.owed = false;  // your own scoreboard counts
            return DeadForget();
        }
        HostLeavesLevel(p);
        LOG(ChoiceOn() ? "your friend plays on: you wait in the Hub until the next level, then it's your choice (L1)" : "your friend plays on: you wait in the Hub until the next level (L1)");
        TellRunNobody(), g_quietHub = true;
        LoadScene(g_hubScene, 0, false);
        g_followHold = now + 1.0;
        return;
    }
    if (g_dead.going) return BackArrives(p, f);
    // back in it
    if (p.Live() && p.state == 1 && p.seed == g_dead.me.seed && PackStage(p.stage) != g_dead.me.stage && !(ChoiceOn() && (p.loading || now < g_followHold))) return DeadForget();
    if (p.loading || dead || now < g_followHold) return;
    if (what == FALL_FREE) {
        if (!g_dead.saidFree && !p.Live()) LOG("nobody is in that run any more: you can start one of your own (L1)");
        g_dead.saidFree = true, g_dead.asked = false;
        return;
    }
    g_dead.saidFree = false;
    if (p.board && p.seed == g_dead.me.seed && now - g_boardSince > 1.0) {  // the game was quicker than we were
        LOG("from the scoreboard to the Hub: your friend is still in the run (L1)");
        g_quietHub = true, g_followHold = now + 1.0;
        LoadScene(g_hubScene, 0, false);
        return;
    }
    if (ChoiceOn()) {
        BackChoice(p, f, what, to);
        if (!g_dead.asked || RunBackState() != RB_READY || g_localGrinding) return;
    }
    if (what != FALL_FETCH || now - g_sceneSince < 1.5 || (g_dead.fetchedAt > 0 && now - g_dead.fetchedAt < 8)) return;
    if (g_dead.join && !BackBuild(UnpackStage(to))) return DeadForget();
    Il2CppObject* run = g_dead.run ? il2cpp_gchandle_get_target(g_dead.run) : nullptr;
    const StagePos at = UnpackStage(to);
    if (!run || At<int32_t>(run, R.offSeed) != g_dead.me.seed || !LevelAt(run, at) || g_dead.scene.empty()) {
        LOG("your friend is in stage %d-%d, but your run doesn't have it (L1)", at.biome, at.stage);
        return DeadForget();
    }
    void* a[1] = {run};
    SafeInvoke(R.mSetRun, nullptr, a, "back into the run");
    memcpy((char*)run + R.offStage, &at, sizeof(StagePos));
    Place q = ReadPlace();
    if (q.run != run) return DeadForget();
    SetRunSeen(q);
    LOG(ChoiceOn() ? "you go in: stage %d-%d (L1)" : "your friend reached stage %d-%d: you're fetched (L1)", at.biome, at.stage);
    TellRunNobody(), g_inRun = g_quietEnd = g_sideRun = false;
    g_dead.going = ChoiceOn();
    g_follow = Follow();
    g_dead.fetchedAt = now, g_dead.gear = true;
    g_followHold = now + 1.0;
    LoadScene(g_dead.scene, 0, false);
}

// What the Hub's grinder would let you take along into that scene
struct KeepSeen { std::string scene; int32_t state; bool health; };
static bool g_grinderFound = false;
static std::vector<KeepSeen> g_keepSeen;
static double g_keepSeenAt = -1e9;
static void ReadGrinderKeeps(const std::string& scene, int32_t* state, bool* health);
static void RememberKeeps() {
    if (!R.Grinder || !R.offGrScene || !H.mFindByType) return;
    Il2CppObject* type = il2cpp_type_get_object(il2cpp_class_get_type(R.Grinder));
    void* arr = ((void* (*)(Il2CppObject*, int, int, const MethodInfo*))MethodPtr(H.mFindByType))(type, 0, 0, H.mFindByType);
    uint32_t n = arr ? il2cpp_array_length(arr) : 0;
    std::vector<KeepSeen> seen;
    for (uint32_t i = 0; i < n; i++) {
        Il2CppObject* g = (Il2CppObject*)ArrayAt(arr, i);
        if (!Alive(g)) continue;
        KeepSeen k{RefText((char*)g + R.offGrScene), 0, false};
        ReadGrinderKeeps(k.scene, &k.state, &k.health);
        seen.push_back(k);
    }
    if (seen.empty()) return;
    g_keepSeen.swap(seen);
    g_keepSeenAt = NowSec();
}
// The Hub: the only place things may be taken along into a run from
static bool SearchTurn();  // world.inc
static struct { double at = -1e9; bool is = false; } g_hubLook;
static bool HubLook() {
    static const bool off = TEST_SWITCH("SPREADSCAN_OFF");
    if (off || NowSec() - g_hubLook.at >= 0.5 || g_hubLook.at < g_sceneSince) g_hubLook.is = FirstObjectOf(R.Hub) != nullptr, g_hubLook.at = NowSec();
    return g_hubLook.is;
}
static struct { uint32_t of = ~0u; bool is = false; } g_inHub;  // the answer for this scene, once it counts
static bool InHub() {
    uint32_t& of = g_inHub.of;
    bool& is = g_inHub.is;
    if (!R.Hub) return true;  // not found: as the game does
    if (of != g_runScene) {
        if (NowSec() - g_sceneSince <= 0.5 && !TEST_SWITCH("HUBWAIT_OFF")) return FirstObjectOf(R.Hub) != nullptr;
        if (NowSec() - g_sceneSince > 0.5) of = g_runScene, is = HubLook();
    }
    return is;
}
// The grinder that was used, by you or, when you didn't, by your friend
static struct { std::string scene; int32_t state = 0; bool health = false; double at = -1e9; bool mine = false; } g_usedGrinder;
static Pin g_usedGrinderObj;
static void NoteGrinderUsed(Il2CppObject* g, bool mine) {
    if (!Alive(g) || !R.offGrScene || !R.offGrState || !R.offGrHealth) return;
    if (!mine && g_usedGrinder.mine && NowSec() - g_usedGrinder.at < 10) return;  // yours counts
    g_usedGrinder.scene = RefText((char*)g + R.offGrScene);
    g_usedGrinder.state = At<uint8_t>(g, R.offGrState) ? 1 : 0;
    g_usedGrinder.health = At<uint8_t>(g, R.offGrHealth) != 0;
    if (!InHub()) g_usedGrinder.state = 0;
    g_usedGrinder.at = NowSec();
    g_usedGrinder.mine = mine;
    g_usedGrinderObj = g;
}
// So it's read again then
static void NoteGrinderAgain() {
    if (TEST_SWITCH("RUNKEEP_OFF")) return;
    if (g_usedGrinder.mine && NowSec() - g_usedGrinder.at < 60 && UAlive(g_usedGrinderObj)) NoteGrinderUsed(g_usedGrinderObj, true);
}
// Outside the Hub no grinder lets you take things along (the game's own grinders too)
static void GrindersKeepNothingOutsideHub(Il2CppObject* g) {
    if (!Alive(g) || !R.offGrState || !At<uint8_t>(g, R.offGrState) || (g_inHub.of == g_runScene && g_inHub.is)) return;
    if (R.Hub && (NowSec() - g_hubLook.at >= 0.5 || g_hubLook.at < g_sceneSince) && !SearchTurn()) return;  // another search was made this frame: next one
    if (InHub()) return;
    if (!TEST_SWITCH("HUBWAIT_OFF") && R.Hub && HubLook()) return;  // the Hub after all: never wipe its own
    *(uint8_t*)((char*)g + R.offGrState) = 0;
    static int logs = 0;
    if (LogMore(logs, 40)) LOG("a grinder outside the Hub, %.1f s into the scene: what you carry stays here (only the Hub's let you take things into a run)", NowSec() - g_sceneSince);
}
static void GrinderKeeps(const std::string& scene, int32_t* state, bool* health) {
    if (g_usedGrinder.scene == scene && NowSec() - g_usedGrinder.at < 60) {
        *state = g_usedGrinder.state, *health = g_usedGrinder.health;
        g_backToFollowed = false;
        static int logs = 0;
        if (LogMore(logs, 5)) LOG("you keep what the grinder %s went down lets you take along (%s%s)", g_usedGrinder.mine ? "you" : "your friend", *state ? "what you carry" : "nothing", *health ? ", health" : "");
        return;
    }
    g_grinderFound = false;
    ReadGrinderKeeps(scene, state, health);
    if (g_grinderFound) {  // remembered for later, when it isn't there
        bool had = false;
        for (auto& k : g_keepSeen)
            if (k.scene == scene) k.state = *state, k.health = *health, had = true;
        if (!had) g_keepSeen.push_back({scene, *state, *health});
        g_keepSeenAt = NowSec();
        return;
    }
    bool back = g_backToFollowed;
    g_backToFollowed = false;
    if (!back) return;  // anywhere else: what the scene's own grinder says, or nothing, as the game does
    for (auto& k : g_keepSeen)
        if (k.scene == scene && NowSec() - g_keepSeenAt < 300) {
            *state = k.state, *health = k.health;
            static int logs = 0;
            if (LogMore(logs, 5)) LOG("no grinder here: you keep what the Hub's let you take along when the run started (%s%s)", k.state ? "what you carry" : "nothing", k.health ? ", health" : "");
        }
}
// 69: the game fills in the Hub's grinder only for whoever starts the run
static bool LeaderKeeps(const std::string& scene, int32_t* state, bool* health) {
    if (!R.Hub || !InHub()) return false;
    if (g_usedGrinder.mine && g_usedGrinder.scene == scene && NowSec() - g_usedGrinder.at < 60) {
        *state = g_usedGrinder.state, *health = g_usedGrinder.health;
        return true;
    }
    g_grinderFound = false;
    ReadGrinderKeeps(scene, state, health);
    return g_grinderFound;
}
static void DropFriendsThings();  // shareditems.inc
static void ReadGrinderKeeps(const std::string& scene, int32_t* state, bool* health) {
    *state = 0;
    *health = false;
    if (!R.Grinder || !R.offGrScene || !R.offGrState || !R.offGrHealth || !H.mFindByType) return;
    Il2CppObject* type = il2cpp_type_get_object(il2cpp_class_get_type(R.Grinder));
    void* arr = ((void* (*)(Il2CppObject*, int, int, const MethodInfo*))MethodPtr(H.mFindByType))(type, 0, 0, H.mFindByType);
    uint32_t n = arr ? il2cpp_array_length(arr) : 0;
    for (uint32_t i = 0; i < n; i++) {
        Il2CppObject* g = (Il2CppObject*)ArrayAt(arr, i);
        if (!Alive(g) || RefText((char*)g + R.offGrScene) != scene) continue;
        // several lead there, e.g. a challenge's that keeps nothing: the one that lets you keep counts, 69
        g_grinderFound = true;
        if (At<uint8_t>(g, R.offGrState) && InHub()) *state = 1;
        if (At<uint8_t>(g, R.offGrHealth)) *health = true;
    }
    // the Hub's game mode, _keepPlayerStateFromHub, overrules only grinders that lead TO the Hub
}

static void MenusOwnClass(std::vector<RunField>& fields);  // menus.inc (94: your own class, not the friend's)
static void MenusFollowStarted();                         // menus.inc (...a paid one charged to the host's money)
// Now it comes down the tube, of the class he had: it's kept beside the log, h3coop-class.txt (the run's number, the class's id)
static bool ClassFile(int32_t seed, std::string* cls, bool write);  // meet.inc
static bool BackGearOn() { static const bool off = TEST_SWITCH("BACKGEAR_OFF"); return !off; }
static size_t LoadoutOff();  // menus.inc
static Il2CppObject* AssetById(const std::string& id);
static void RememberClass(const Place& p) {
    static int32_t seed = 0;
    static const void* cfg = nullptr;
    const size_t off = LoadoutOff();
    Il2CppObject* c = p.run && off && R.offConfig && !g_sideRun && BackGearOn() ? At<Il2CppObject*>(p.run, R.offConfig) : nullptr;
    if (!c || (seed == p.seed && cfg == c)) return;
    seed = p.seed, cfg = c;
    std::string cls = RefText((char*)c + off);
    if (!cls.empty()) ClassFile(p.seed, &cls, true);
}
static void ClassAsBefore(std::vector<RunField>& fields, int32_t seed) {
    std::string cls;
    if (!BackGearOn() || !ClassFile(seed, &cls, false) || !Alive(AssetById(cls))) return;
    for (auto& rf : fields) if (rf.nameHash == Fnv("loadout") && rf.kind == RF_REF) {
        if (rf.ref != cls) LOG("you're back in this run with the class you had (L1)");
        rf.ref = cls;
    }
}
static void FollowRunStart() {
    std::string scene;
    for (auto& rf : g_follow.fields)
        if (rf.nameHash == kSceneField) scene = rf.ref;
    if (g_follow.returned) ClassAsBefore(g_follow.fields, g_follow.seed);
    else MenusOwnClass(g_follow.fields);
    Il2CppObject* config = BuildRunConfig(g_follow.fields);
    if (!config || scene.empty()) {
        LOG("your friend's run can't be copied here; start it yourself");
        return;
    }
    int32_t keepState;
    bool keepHealth;
    GrinderKeeps(scene, &keepState, &keepHealth);
    for (auto& rf : g_follow.fields)
        if (rf.nameHash == kKeepField && rf.ref.size() == 2 && !TEST_SWITCH("RUNKEEP_OFF")) {
            g_runKeep.seed = g_follow.seed, g_runKeep.state = rf.ref[0] == '1', g_runKeep.health = rf.ref[1] == '1', g_runKeep.known = true;
            // from the Hub, or right out of a run of your own that you started there: both pulled the lever
            if (!R.Hub || !(InHub() || (g_here.fac && NowSec() - g_ranFromHub < 120))) continue;
            keepState = rf.ref[0] == '1', keepHealth = rf.ref[1] == '1';
            LOG("this run lets you take along %s%s, like your friend", keepState ? "what you carry" : "nothing", keepHealth ? ", and your health" : "");
            if (keepState) DropFriendsThings();
        }
    if (InHub()) g_ranFromHub = NowSec();
    GcHandle keep = il2cpp_gchandle_new(config, false);
    if (!StartRunWithSeed(config, g_follow.seed)) {
        LOG("your friend's run (seed %d) couldn't be made here; start it yourself", g_follow.seed);
    } else {
        if (LevelAt(g_here.run, g_follow.to)) {
            memcpy((char*)g_here.run + R.offStage, &g_follow.to, sizeof(StagePos));
            g_here.stage = g_follow.to;
        }
        LOG("following your friend into their run (seed %d, stage %d-%d)", g_follow.seed, g_follow.to.biome, g_follow.to.stage);
        MenusFollowStarted();
        DeadForget();
        RunAnew(g_follow.seed);
        if (g_follow.returned && BackGearOn()) g_dead.gear = true;
        g_announceRun = g_sideRun = false, g_startingRun = true;
        g_followed = g_follow;
        g_followedAt = NowSec();
        LoadScene(scene, keepState, keepHealth);
    }
    il2cpp_gchandle_free(keep);
}

// On the scoreboard: go on to the stage the friend went to
static void FollowStage(const Place& p) {
    Il2CppObject* lvl = LevelAt(p.run, p.stage);
    Il2CppObject* res = lvl ? At<Il2CppObject*>(lvl, R.offResults) : nullptr;
    LOG("following your friend to stage %d-%d", g_follow.to.biome, g_follow.to.stage);
    if (res && !At<uint8_t>(res, R.offToHub) && At<int32_t>(res, R.offEndType) == 1 && At<StagePos>(res, R.offNext) == g_follow.to) {
        SafeInvoke(R.mContinue, p.board, nullptr, "continuing the run");
        return;
    }
    // your own results lead elsewhere (you died, or took another exit): go there anyway
    memcpy((char*)p.run + R.offStage, &g_follow.to, sizeof(StagePos));
    LoadScene(RefText((char*)p.board + R.offBoardFacility), 2, true);
}

static void TubesLevelEnds();  // tubes.inc
static void FollowLevelEnd(const Place& p) {
    if (g_follow.toHub) {
        LOG("your friend went back to the Hub; following");
        g_quietEnd = true;
        TubesLevelEnds();
        SafeInvoke(R.mToHub, p.fac, nullptr, "leaving for the Hub");
        return;
    }
    Il2CppObject* lvl = LevelAt(p.run, g_follow.to);
    if (!lvl) {
        LOG("your friend went to stage %d-%d, which your run doesn't have", g_follow.to.biome, g_follow.to.stage);
        return;
    }
    LOG("your friend left the level; following to stage %d-%d", g_follow.to.biome, g_follow.to.stage);
    g_quietEnd = true;
    TubesLevelEnds();
    void* a[1] = {lvl};
    SafeInvoke(R.mToLevel, p.fac, a, "leaving the level");
}

static void FollowFrame(const Place& p, Il2CppObject* player) {
    if (!g_follow.type) return;
    Who w(g_follow.who);
    double now = NowSec();
    if (p.loading || now < g_followHold) return;                     // busy: in a moment
    if (!p.fac && !p.board && p.run && now - g_sceneSince < 3) return;  // a new scene: the scoreboard may still show up
    auto done = [&]() {
        g_follow = Follow();
        g_followHold = now + 1.0;
    };
    bool sameRun = p.run && p.seed == g_follow.seed;
    bool dead = PlayerDead(player);
    if (dead && p.Live() && g_follow.type != EV_LEVEL_END) return;  // dying: the scoreboard comes first
    bool boardReady = p.board && now - g_boardSince > 2.0;
    bool between = !p.Live() && (p.fac || (p.board && !boardReady));  // on the way to the scoreboard
    switch (g_follow.type) {
        case EV_RUN_START:
            if (p.Live() && sameRun && p.stage == g_follow.to) return done();  // there already
            // 69: still being built: the game gives you what you brought only at its end
            if (p.Live() && p.state == 0 && !TEST_SWITCH("RUNKEEP_OFF")) return;
            if (p.Live() && !g_follow.forced) {
                if (IsHost()) {
                    LOG("your friend started a run of their own; they can join yours from the Hub");
                    return done();
                }
                if (!g_follow.waitLogged) LOG("your friend is in another level or run; you'll join them when you leave this one");
                g_follow.waitLogged = true;
                return;
            }
            if (between) return;
            // 69: the friend came back on the scoreboard and went on: the run starts over for nobody
            if (boardReady && sameRun && !g_follow.forced && p.stage != g_follow.to && R.moveOk && LevelAt(p.run, g_follow.to) && !TEST_SWITCH("RUNKEEP_OFF")) {
                FollowStage(p);
                return done();
            }
            if (boardReady && !sameRun && !g_follow.forced && R.moveOk && !TEST_SWITCH("RUNKEEP_OFF")) {
                LOG("to the Hub first, so what you carried out stays yours; then into your friend's run");
                g_quietHub = true;
                SafeInvoke(R.mExitToHub, p.board, nullptr, "going to the Hub");
                g_followHold = now + 1.0;
                return;
            }
            // 69: in your own grinder: its run comes first, else two loads met and the wrong one's answer counted
            if (g_localGrinding && R.Hub && InHub() && !TEST_SWITCH("RUNKEEP_OFF")) return;
            if (sameRun && p.board && g_follow.how == kThere && p.stage == g_follow.to) return done();  // at its scoreboard, as they are
            if (BackWait(p)) return done();
            FollowRunStart();
            return done();
        case EV_LEVEL_END:
            if (!p.Live() || dead) return done();  // left it yourself, or on the way out
            if (p.state == 0) return;              // still being built
            if (!sameRun || p.stage != g_follow.from) {
                LOG("your friend left stage %d-%d, but you're somewhere else; not following", g_follow.from.biome, g_follow.from.stage);
                return done();
            }
            FollowLevelEnd(p);
            if (!g_follow.thenHub) return done();
            g_follow.type = EV_HUB;  // they're past the scoreboard already
            g_followHold = now + 1.0;
            return;
        case EV_STAGE:
            if (!sameRun) return done();
            if (p.Live()) {
                if (p.stage == g_follow.to) return done();
                if (p.state == 1 && p.stage == g_follow.from && !dead) {  // missed them leaving: leave now
                    FollowLevelEnd(p);
                    g_followHold = now + 1.0;
                }
                return;  // go on from the scoreboard
            }
            if (between) return;
            if (boardReady && LevelAt(p.run, g_follow.to)) FollowStage(p);
            return done();
        case EV_HUB:
            if (between && sameRun) return;
            if (boardReady && sameRun) {
                LOG("your friend went back to the Hub; following");
                g_quietHub = true;
                SafeInvoke(R.mExitToHub, p.board, nullptr, "going to the Hub");
            }
            return done();
        default:
            return done();
    }
}

// ==== pausing ====
// The pause menu works as always

struct PauseApi {
    bool tried = false;
    const MethodInfo* mIsPaused = nullptr;
    FieldInfo* fStopped = nullptr;
} PZ;

// The scoreboard between levels: the friend isn't shown there
static uint32_t g_boardScene = 0;
static bool AtScoreboard() {
    uint32_t scene = ActiveSceneHash();
    if (Alive(g_here.board)) {
        g_boardScene = scene;
        return true;
    }
    return g_boardScene && scene == g_boardScene;
}

static void PauseFrame() {
    static bool held = false;
    if (!PZ.tried) {
        PZ.tried = true;
        PZ.mIsPaused = FindMethod(FindClass("Footlong", "Pause"), "get_IsPaused", 0);
        PZ.fStopped = FieldOf(FindClass("Footlong", "TimeManager"), "Paused");
        LOG("pausing: %s", PZ.mIsPaused && PZ.fStopped ? "only when you both do" : "can't be shared");
    }
    if (!PZ.mIsPaused || !PZ.fStopped) return;
    bool me = ((bool (*)(const MethodInfo*))MethodPtr(PZ.mIsPaused))(PZ.mIsPaused);
    g_localPaused = me;
    if (!me) {  // the game let time go on itself
        held = false;
        return;
    }
    bool want = !AnyFriend([] { return PeerLive() && !(g_remote.flags & 2); }), is = false;
    il2cpp_field_static_get_value(PZ.fStopped, &is);
    if (is == want) return;
    il2cpp_field_static_set_value(PZ.fStopped, &want);
    if (held != !want) LOG(want ? "both paused: time stands still" : "you paused; your friend plays on, so time goes on");
    held = !want;
}

static void RunFrame(uint32_t scene, Il2CppObject* player) {
    PauseFrame();
    if (!R.tried) ResolveRun();
    if (!R.ok) return;
    Place p = ReadPlace();
    WatchRun(p, scene);
    DeathFrame(p, player);
    FollowFrame(p, player);
    SendWhere(p, PlayerDead(player));
    Place q = ReadPlace();  // following may have changed the run or its stage: that isn't news
    q.board = p.board;
    q.loading = p.loading;  // but a scene change or a finished level it caused is still seen next frame
    if (q.fac == p.fac) q.state = p.state;
    if (q.run != g_here.run) SetRunSeen(q);
    g_here = q;
    static Pin fac, board;  // compared with next frame's
    fac = q.fac, board = q.board;
    g_levelSeedNow = q.fac ? q.levelSeed : 0;  // outside a level the last run's doesn't count
    g_localRunSeed = q.seed;
    g_localHasRun = q.run && (q.fac || Alive(q.board));
}
