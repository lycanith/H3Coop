// Weenies: the flying enemies (Footlong.Weenie)
// Who decides what: the HOST's game

enum {
    EV_WEENIE_SPAWN = 20,  // host: a = id, b = kind, f0..2 = where it started, pad[1] = late
    EV_WEENIE_DMG = 21,    // joiner: a = id, b = part + 1 (0: none) | player << 8, f0 = body damage, f1 = part damage
    EV_WEENIE_PART = 22,
                           // whose transform is at f0..2, 4 unlocked: part 0xff
    EV_WEENIE_DIE = 23,    // host: a = id, b = cause (0 shot, 1 blew up, 3 taken away) | killer player << 8
    EV_WEENIE_FUSE = 24,   // host: a = id: its fuse was lit
    EV_WEENIE_REF = 25,    // host: a = kind, b = chunk | chunks << 8, f0..1 = 8 bytes of its ItemDef's id
};
enum { kWeenieParts = 8, WP_LOCK = 3, WP_UNLOCK = 4 };
static const float kPartPin = 1.0e6f;  // a follower's parts are this strong (a float still counts single points here)

static struct {
    bool tried, ok;
    Il2CppClass *W, *Ex, *Sec;
    Il2CppObject* type;
    size_t offRb, offComps, offMods, offHealth, offTaken, offVision, offFlight, offDead, offLastHit, offItemDef;
    size_t offCompBehav, offCompThresh, offModWeenie, offExTriggered, offExExploded, offOccludable;
    const MethodInfo *mStart, *mDamage, *mDestruct, *mFlightGone, *mVisionGone, *mUnregister, *mRegister, *mSpawn;
    const MethodInfo *mExUpdate, *mExTrigger, *mExDetonate, *mSecUpdate;
    const MethodInfo *mSteady = nullptr, *mFxStop = nullptr;  // StabilityUpdate
    size_t offDisrupted = 0, offUnsteady = 0, offUnsteadyBy = 0, offEmp = 0, offEmpFx = 0;
    // a Sec Weenie's lock: WeenieModuleSec._lockedRoom, _lockedDoors, LockRoom, UnlockRoom, UpdateDoorBeams
    bool secOk;
    Il2CppObject* roomType;  // Footlong.PCG.RoomInstance
    size_t offSecRoom, offSecDoors;
    const MethodInfo *mSecLock, *mSecUnlock, *mSecBeams;
} WN;

struct WeenieInfo {
    Il2CppObject* w;
    GcHandle h;
    uint32_t netId, kind;
    Vec3 spawnPos;
    double seen;
    bool late, follower, deadSent, gone, made;
    float lastTaken, pendingDmg, realHealth;
    int lastBy;  // the player who hurt it last (host: 0)
    int nParts;
    uint8_t behav[kWeenieParts];  // each part's _destructBehavior when last looked at (0: gone or nothing)
    float base[kWeenieParts], pend[kWeenieParts];
    float mineBody, mineParts[kWeenieParts];  // a follower: what your own hits took off it since it was paired
    bool fuseSent;
    bool secLocked;  // host: what was told about its Sec's lock; joiner: locked here as the host's
    Vec3 secRoom;    // that room's place
    Vec3 hostPos, hostVel;
    Quat hostRot;
    double hostAt;
};
struct HostWeenie {
    uint8_t from;  // whose game says so (slot)
    uint32_t netId, kind, levelKey;
    Vec3 pos;
    double since;
    bool late, matched, dead, fuse, made, locked;
    uint8_t cause, killer, lost;  // lost: 1 flight, 2 vision (applied when paired)
    Vec3 lockAt;                  // locked: the room its Sec locked
};
struct NewWeenie {
    GcHandle h;
    Vec3 pos;
};
static std::vector<WeenieInfo> g_weenies;
static std::vector<HostWeenie> g_hostWeenies;
static std::vector<NewWeenie> g_newWeenies;
static uint32_t g_nextWeenieId = 1, g_weenieKey = 0;
static std::vector<std::pair<uint32_t, std::string>> g_weenieRefs;  // kind -> its ItemDef's id
static std::vector<uint32_t> g_refsTold;                             // kinds whose id the friend has (this stream)
static int g_weenieLogs = 0;
#define WLOG(...)                     \
    do {                              \
        if (g_weenieLogs < 120) {     \
            g_weenieLogs++;           \
            LOG(__VA_ARGS__);         \
        }                             \
    } while (0)

static WeenieInfo* WeenieByObj(Il2CppObject* w) {
    for (auto& wi : g_weenies)
        if (wi.w == w && !wi.gone) return &wi;
    return nullptr;
}
static WeenieInfo* WeenieByNet(uint32_t id) {
    if (!id) return nullptr;
    for (auto& wi : g_weenies)
        if (wi.netId == id && !wi.gone) return &wi;
    return nullptr;
}
static bool FollowerObj(Il2CppObject* w) {
    WeenieInfo* wi = w ? WeenieByObj(w) : nullptr;
    return wi && wi->follower;
}
template <class T> static T& WF(Il2CppObject* o, size_t off) { return *(T*)((char*)o + off); }

// ==== the game's methods that Unity calls (a pointer swap sees them) ====
typedef void (*WeenieVoidFn)(Il2CppObject*, const MethodInfo*);
static WeenieVoidFn orig_WeenieStart = nullptr, orig_ExUpdate = nullptr, orig_SecUpdate = nullptr;
static void hk_WeenieStart(Il2CppObject* self, const MethodInfo* mi) {
    orig_WeenieStart(self, mi);
    if (g_cfg.mode != Config::OFF && g_cfg.syncEnemies && g_newWeenies.size() < 300 && UAlive(self))
        g_newWeenies.push_back({il2cpp_gchandle_new(self, false), GetPos(CallObj0(H.mCompTransform, self))});
}
// A follower's modules decide nothing by themselves: its fuse burns and its room is locked in the host's game
static bool ModuleOfFollower(Il2CppObject* module) {
    return WN.offModWeenie && module && FollowerObj(WF<Il2CppObject*>(module, WN.offModWeenie));
}
static void hk_ExUpdate(Il2CppObject* self, const MethodInfo* mi) {
    if (!ModuleOfFollower(self)) orig_ExUpdate(self, mi);
}
static void hk_SecUpdate(Il2CppObject* self, const MethodInfo* mi) {
    if (!ModuleOfFollower(self)) orig_SecUpdate(self, mi);
}

static void ResolveWeenies() {
    WN.tried = true;
    WN.W = FindClass("Footlong", "Weenie");
    Il2CppClass* Comp = FindClass("Footlong", "WeenieComponent");
    Il2CppClass* Mod = FindClass("Footlong", "WeenieModule");
    WN.Ex = FindClass("Footlong", "WeenieModuleExploding");
    WN.Sec = FindClass("Footlong", "WeenieModuleSec");
    Il2CppClass* UM = FindClass("Footlong", "UpdateManager");
    Il2CppClass* Items = FindClass("Footlong", "Items");
    if (!WN.W || !Comp || !Mod || !UM) {
        LOG("Weenies: not found in this game; each game has its own");
        return;
    }
    WN.type = TypeObj(WN.W);
    WN.offRb = FieldOff(WN.W, "_rigidbody");
    WN.offComps = FieldOff(WN.W, "_weenieComponents");
    WN.offMods = FieldOff(WN.W, "_weenieModules");
    WN.offHealth = FieldOff(WN.W, "_health");
    WN.offTaken = FieldOff(WN.W, "_damageTaken");
    WN.offVision = FieldOff(WN.W, "_isVisionDestroyed");
    WN.offFlight = FieldOff(WN.W, "_isFlightDestroyed");
    WN.offDead = FieldOff(WN.W, "_isDestroyed");
    WN.offLastHit = FieldOff(WN.W, "lastHitSource");  // a DamageSource: its Entity first
    WN.offItemDef = FieldOff(WN.W, "_weenieItemDef");
    WN.offOccludable = FieldOff(WN.W, "_occludable");  // kept awake near the friend: sync.inc
    WN.offCompBehav = FieldOff(Comp, "_destructBehavior");
    WN.offCompThresh = FieldOff(Comp, "_destructionThreshold");
    WN.offModWeenie = FieldOff(Mod, "_weenie");
    WN.offDisrupted = FieldOff(WN.W, "_isDisrupted"), WN.offUnsteady = FieldOff(WN.W, "_isDestabilized"), WN.offUnsteadyBy = FieldOff(WN.W, "_destabilizingDamage");
    WN.offEmp = FieldOff(WN.W, "_EMPedTime"), WN.offEmpFx = FieldOff(WN.W, "_EMPVFX");
    if (WN.offDisrupted && WN.offUnsteady && WN.offUnsteadyBy && WN.offEmp) WN.mSteady = FindMethod(WN.W, "StabilityUpdate", 0);
    if (Il2CppClass* PS = FindClass("UnityEngine", "ParticleSystem")) WN.mFxStop = FindMethod(PS, "Stop", 0);
    WN.mStart = FindMethod(WN.W, "Start", 0);
    WN.mDamage = FindMethod(WN.W, "ProcessDamage", 1);
    WN.mDestruct = FindMethod(WN.W, "Destruct", 0);
    WN.mFlightGone = FindMethod(WN.W, "DestroyFlight", 0);
    WN.mVisionGone = FindMethod(WN.W, "DestroyVision", 0);
    WN.mUnregister = FindMethod(UM, "Unregister", 1);
    WN.mRegister = FindMethod(UM, "Register", 2);
    WN.mSpawn = Items ? FindMethodP(Items, "SpawnItem", 3, 1, "UnityEngine.Vector3") : nullptr;
    if (WN.Ex) {
        WN.offExTriggered = FieldOff(WN.Ex, "_isTriggered");
        WN.offExExploded = FieldOff(WN.Ex, "_isExploded");
        WN.mExUpdate = FindMethod(WN.Ex, "Update", 0);
        WN.mExTrigger = FindMethod(WN.Ex, "Trigger", 0);
        WN.mExDetonate = FindMethod(WN.Ex, "Detonate", 0);
    }
    if (WN.Sec) {
        WN.mSecUpdate = FindMethod(WN.Sec, "Update", 0);
        WN.offSecRoom = FieldOff(WN.Sec, "_lockedRoom");
        WN.offSecDoors = FieldOff(WN.Sec, "_lockedDoors");
        WN.mSecLock = FindMethod(WN.Sec, "LockRoom", 1);
        WN.mSecUnlock = FindMethod(WN.Sec, "UnlockRoom", 0);
        WN.mSecBeams = FindMethod(WN.Sec, "UpdateDoorBeams", 0);
        Il2CppClass* Room = FindClass("Footlong.PCG", "RoomInstance");
        WN.roomType = Room ? TypeObj(Room) : nullptr;
    }
    WN.ok = WN.type && WN.offRb && WN.offComps && WN.offHealth && WN.offTaken && WN.offVision && WN.offFlight &&
            WN.offDead && WN.offLastHit && WN.offCompBehav && WN.offCompThresh && WN.offModWeenie && WN.mStart &&
            MethodPtr(WN.mStart) && WN.mDamage && WN.mDestruct && WN.mFlightGone && WN.mVisionGone && WN.mUnregister &&
            WN.mRegister && H.mRbKinematic;
    if (!WN.ok) {
        LOG("Weenies: some of their parts weren't found; each game has its own");
        return;
    }
    SwapMethodPtr(WN.mStart, (void*)hk_WeenieStart, (void**)&orig_WeenieStart);
    bool fuse = WN.mExUpdate && MethodPtr(WN.mExUpdate) && WN.offExTriggered && WN.offExExploded && WN.mExTrigger && WN.mExDetonate;
    if (fuse) SwapMethodPtr(WN.mExUpdate, (void*)hk_ExUpdate, (void**)&orig_ExUpdate);
    else WN.Ex = nullptr;
    if (WN.mSecUpdate && MethodPtr(WN.mSecUpdate)) SwapMethodPtr(WN.mSecUpdate, (void*)hk_SecUpdate, (void**)&orig_SecUpdate);
    WN.secOk = orig_SecUpdate && WN.offSecRoom && WN.offSecDoors && WN.mSecLock && WN.mSecUnlock && WN.roomType && !TEST_SWITCH("SECLOCK_OFF");
    LOG("Weenies: shared (the host's game flies them; fuses %s, Sec locks %s, made here when only the host has one: %s)",
        fuse ? "shared" : "each game's own", WN.secOk ? "shared" : "each game's own", WN.mSpawn && R.mRefCreate && R.mRefGet ? "yes" : "no");
    LOG("Weenies: one that follows finds its balance again, its blade too: %s", WN.mSteady ? "available" : "missing");
}

// Is this (an item's Storable, or anything on a Weenie) part of a Weenie?
static bool IsWeenieThing(Il2CppObject* comp) {
    if (!WN.ok || !UAlive(comp)) return false;
    Il2CppObject* go = CallObj0(H.mCompGameObject, comp);
    return UAlive(go) && UAlive(GetComponent(go, WN.type));
}

// ==== reading one ====
static Il2CppObject* WeeniePart(Il2CppObject* w, int i) {
    void* arr = WF<void*>(w, WN.offComps);
    if (!arr || (uint32_t)i >= il2cpp_array_length(arr)) return nullptr;
    return (Il2CppObject*)ArrayAt(arr, (uint32_t)i);
}
static Il2CppObject* ExplodingOf(Il2CppObject* w) {
    void* arr = WN.Ex && WN.offMods ? WF<void*>(w, WN.offMods) : nullptr;
    uint32_t n = arr ? il2cpp_array_length(arr) : 0;
    for (uint32_t i = 0; i < n && i < 16; i++) {
        Il2CppObject* m = (Il2CppObject*)ArrayAt(arr, i);
        if (m && il2cpp_object_get_class(m) == WN.Ex) return m;
    }
    return nullptr;
}
static Il2CppObject* SecOf(Il2CppObject* w) {
    void* arr = WN.secOk && WN.Sec && WN.offMods ? WF<void*>(w, WN.offMods) : nullptr;
    uint32_t n = arr ? il2cpp_array_length(arr) : 0;
    for (uint32_t i = 0; i < n && i < 16; i++) {
        Il2CppObject* m = (Il2CppObject*)ArrayAt(arr, i);
        if (m && il2cpp_object_get_class(m) == WN.Sec) return m;
    }
    return nullptr;
}
// world.inc: a door a Sec Weenie keeps locked here isn't opened for the friend, nor kept open when it shuts
static bool SecHoldsDoor(Il2CppObject* door) {
    if (!WN.ok || !WN.secOk || !door) return false;
    for (auto& wi : g_weenies) {
        Il2CppObject* sec = !wi.gone && UAlive(wi.w) ? SecOf(wi.w) : nullptr;
        char* list = sec ? WF<char*>(sec, WN.offSecDoors) : nullptr;  // a List: _items at 0x10, _size at 0x18
        void* items = list ? *(void**)(list + 0x10) : nullptr;
        int size = list ? *(int*)(list + 0x18) : 0;
        for (int i = 0; items && i < size && (uint32_t)i < il2cpp_array_length(items); i++)
            if (ArrayAt(items, (uint32_t)i) == door) return true;
    }
    return false;
}
// The level's room whose place this is (both games build the same rooms from the seed)
static Il2CppObject* RoomAt(Vec3 at) {
    Il2CppObject* best = nullptr;
    float bestD = 2.25f;  // within 1.5 m
    for (Il2CppObject* r : AllOf(WN.roomType)) {
        Vec3 p = GetPos(CallObj0(H.mCompTransform, r));
        float dx = p.x - at.x, dy = p.y - at.y, dz = p.z - at.z, d = dx * dx + dy * dy + dz * dz;
        if (d < bestD) bestD = d, best = r;
    }
    return best;
}
static uint64_t WeenieHitBy(Il2CppObject* w) {
    uint64_t e;
    memcpy(&e, (char*)w + WN.offLastHit, 8);
    return e;
}
static std::string WeenieRefOf(Il2CppObject* w) { return WN.offItemDef ? RefText((char*)w + WN.offItemDef) : std::string(); }
static const char* WeenieName(uint32_t kind) {  // its ItemDef's file name: "Weenie_Basic"
    static char out[96];
    for (auto& r : g_weenieRefs)
        if (r.first == kind) {
            size_t s = r.second.find_last_of('/');
            snprintf(out, sizeof(out), "%s", r.second.c_str() + (s == std::string::npos ? 0 : s + 1));
            if (char* d = strrchr(out, '.')) *d = 0;
            return out;
        }
    return "Weenie";
}

static void ResetWeenies(const char* why) {
    int n = 0;
    for (auto& wi : g_weenies) {
        if (wi.h) il2cpp_gchandle_free(wi.h);
        n += !wi.gone;
    }
    // g_newWeenies stay: they started in the new place, just before this noticed it; old ones are gone
    if (!g_weenies.empty()) LOG("Weenies: forgot %d (%s)", n, why);
    g_weenies.clear();
    g_nextWeenieId = 1;
}

// ==== the friend learns what a kind is, once per stream (it may have to make one) ====
static void TellWeenieRef(uint32_t kind) {
    for (uint32_t k : g_refsTold)
        if (k == kind) return;
    std::string id;
    for (auto& r : g_weenieRefs)
        if (r.first == kind) id = r.second;
    if (id.empty() || id.size() > 8 * 64 || !GroupSession()) return;
    uint32_t chunks = (uint32_t)((id.size() + 7) / 8);
    for (uint32_t c = 0; c < chunks; c++) {
        char piece[8] = {};
        memcpy(piece, id.data() + c * 8, std::min<size_t>(8, id.size() - c * 8));
        QueueEvent(EV_WEENIE_REF, kind, c | chunks << 8, 0, 0, 0, 0);
        EditLast(EV_WEENIE_REF, [&](Ev& o) { memcpy(&o.f[0], piece, 8); });  // raw bytes, never through float math
    }
    g_refsTold.push_back(kind);
}
static void OnWeenieRef(const Ev& e) {
    struct Coming { uint32_t kind = 0, got = 0; std::string parts; };
    static PerFriend<Coming> coming;
    auto& [kind, got, parts] = coming[g_who];
    uint32_t c = e.b & 0xff, chunks = e.b >> 8;
    if (!chunks || chunks > 64 || c >= chunks) return;
    if (c == 0) kind = e.a, parts.assign(chunks * 8, '\0'), got = 0;
    if (kind != e.a || parts.size() != chunks * 8) return;
    memcpy(&parts[c * 8], &e.f[0], 8);
    if (++got < chunks) return;  // the stream is in order: the last one completes it
    std::string id(parts.c_str());
    for (auto& r : g_weenieRefs)
        if (r.first == kind) return;
    if (Fnv(id.c_str()) == kind) g_weenieRefs.push_back({kind, id});
}

static void AnnounceWeenie(const WeenieInfo& wi) {
    if (!GroupSession() || !wi.netId) return;
    TellWeenieRef(wi.kind);
    QueueEnemyEvent(EV_WEENIE_SPAWN, wi.netId, wi.kind, wi.spawnPos.x, wi.spawnPos.y, wi.spawnPos.z);
    EditLast(EV_WEENIE_SPAWN, [&](Ev& o) { o.pad[1] = wi.late; });
}

// ==== noticing them ====
static WeenieInfo& TrackWeenie(Il2CppObject* w, Vec3 at) {
    WeenieInfo wi = {};
    wi.w = w;
    wi.h = il2cpp_gchandle_new(w, false);
    wi.seen = NowSec();
    wi.late = g_levelSettled > 0 && wi.seen - g_levelSettled > 3.0;
    wi.spawnPos = at;
    std::string id = WeenieRefOf(w);
    if (!id.empty()) {
        wi.kind = Fnv(id.c_str());
        bool known = false;
        for (auto& r : g_weenieRefs) known |= r.first == wi.kind;
        if (!known && g_weenieRefs.size() < 200) g_weenieRefs.push_back({wi.kind, id});
    } else {
        char nm[96] = "";
        ObjName(w, nm, sizeof(nm));
        if (char* c = strstr(nm, "(Clone)")) *c = 0;
        wi.kind = Fnv(nm);
    }
    wi.lastTaken = WF<float>(w, WN.offTaken);
    for (int i = 0; i < kWeenieParts; i++) {
        Il2CppObject* p = WeeniePart(w, i);
        if (!p) break;
        wi.nParts = i + 1;
        wi.behav[i] = (uint8_t)WF<int>(p, WN.offCompBehav);
        wi.base[i] = WF<float>(p, WN.offCompThresh);
    }
    g_weenies.push_back(wi);
    return g_weenies.back();
}

static void ScanWeenies() {
    if (g_weenieKey != g_enemyLevelKey) {
        ResetWeenies("new level or scene");
        g_weenieKey = g_enemyLevelKey;
    }
    for (auto& nw : g_newWeenies) {
        Il2CppObject* w = il2cpp_gchandle_get_target(nw.h);
        il2cpp_gchandle_free(nw.h);
        if (!UAlive(w)) continue;
        if (WeenieInfo* known = WeenieByObj(w)) {  // one made here for the host's: its Start put it on the update list again
            void* a[1] = {w};
            if (known->follower) SafeCall(WN.mUnregister, nullptr, a, "taking a Weenie off the update list");
            continue;
        }
        WeenieInfo& wi = TrackWeenie(w, nw.pos);
        if (Leads()) {
            wi.netId = IdRange() | g_nextWeenieId++;
            AnnounceWeenie(wi);
        }
    }
    g_newWeenies.clear();
}

// ==== the joiner's copy follows ====
static void SetFollowing(WeenieInfo& wi, bool on) {
    Il2CppObject* w = wi.w;
    if (!UAlive(w) || wi.follower == on) return;
    wi.follower = on;
    Il2CppObject* rb = WF<Il2CppObject*>(w, WN.offRb);
    if (on) {
        void* a[1] = {w};
        SafeCall(WN.mUnregister, nullptr, a, "taking a Weenie off the update list");
        wi.realHealth = WF<float>(w, WN.offHealth);
        WF<float>(w, WN.offHealth) = 3.0e38f;  // it dies when the host's does
        for (int i = 0; i < wi.nParts; i++)
            if (Il2CppObject* p = WeeniePart(w, i)) WF<float>(p, WN.offCompThresh) = kPartPin;
        wi.mineBody = wi.pendingDmg;  // what waited for the pairing is told now
        memcpy(wi.mineParts, wi.pend, sizeof(wi.pend));
    } else {
        int type = 3;  // as Weenie.Start registers it
        void* a[2] = {w, &type};
        SafeCall(WN.mRegister, nullptr, a, "putting a Weenie back on the update list");
        WF<float>(w, WN.offHealth) = wi.realHealth;
        for (int i = 0; i < wi.nParts; i++)
            if (Il2CppObject* p = WeeniePart(w, i)) WF<float>(p, WN.offCompThresh) = wi.base[i];
    }
    if (UAlive(rb)) ((void (*)(Il2CppObject*, bool, const MethodInfo*))MethodPtr(H.mRbKinematic))(rb, on, H.mRbKinematic);
}

static void ApplyWeeniePart(WeenieInfo& wi, int i, int how);
static void ApplyWeenieDie(WeenieInfo& wi, int cause, int killer);
static void ApplyWeenieFuse(WeenieInfo& wi);
static void ApplyWeenieLock(WeenieInfo& wi, bool lock, Vec3 room);
static void CatchUpWeenie(WeenieInfo& wi, const HostWeenie& hw) {
    if (hw.fuse) ApplyWeenieFuse(wi);
    // also when the host's locks nothing
    if (!hw.dead) ApplyWeenieLock(wi, hw.locked, hw.lockAt);
    if (hw.lost & 1) ApplyWeeniePart(wi, -1, 1);
    if (hw.lost & 2) ApplyWeeniePart(wi, -1, 2);
    if (hw.dead) ApplyWeenieDie(wi, hw.cause, hw.killer);
}

static void MatchWeenies() {
    if (Leads()) return;
    const int lead = LeadSlot();
    for (auto& hw : g_hostWeenies) {
        if (hw.matched || hw.levelKey != g_enemyLevelKey || (FriendsIn() > 1 && hw.from != lead)) continue;
        WeenieInfo* best = nullptr;
        float bestD = 9.0f;  // within 3 m
        for (auto& wi : g_weenies) {
            if (wi.netId || wi.gone || wi.kind != hw.kind) continue;
            float dx = wi.spawnPos.x - hw.pos.x, dy = wi.spawnPos.y - hw.pos.y, dz = wi.spawnPos.z - hw.pos.z;
            float d = dx * dx + dy * dy + dz * dz;
            if (d < bestD) bestD = d, best = &wi;
        }
        if (!best) continue;
        hw.matched = true;
        best->netId = hw.netId;
        SetFollowing(*best, true);
        CatchUpWeenie(*best, hw);
    }
    static double lastLog = 0;
    double now = NowSec();
    if (now - lastLog > 15) {
        lastLog = now;
        int mine = 0, paired = 0, theirs = 0;
        for (auto& wi : g_weenies) mine += !wi.gone, paired += !wi.gone && wi.netId;
        for (auto& hw : g_hostWeenies) theirs += hw.levelKey == g_enemyLevelKey && !hw.matched && !hw.dead && (FriendsIn() < 2 || hw.from == lead);
        if (mine || theirs) WLOG("Weenies: %d here, %d paired with the host's, %d of the host's not here yet", mine, paired, theirs);
    }
}

// The joiner: one the host has and this game hasn't (late, or never found) is made here
static Il2CppObject* WeenieDef(uint32_t kind) {
    std::string id;
    for (auto& r : g_weenieRefs)
        if (r.first == kind) id = r.second;
    alignas(16) uint8_t ref[64] = {};
    Il2CppObject* def = nullptr;
    if (id.empty() || !R.mRefCreate || !R.mRefGet || !MakeRef(id, ref)) return nullptr;
    if (!((bool (*)(void*, Il2CppObject**, const MethodInfo*))MethodPtr(R.mRefGet))(ref, &def, R.mRefGet)) return nullptr;
    return UAlive(def) ? def : nullptr;
}
static void MakeMissingWeenies() {
    if (!WN.mSpawn || Leads()) return;
    const int lead = LeadSlot();
    static double last = 0;
    double now = NowSec();
    if (now - last < 0.3) return;
    for (auto& hw : g_hostWeenies) {
        if (hw.matched || hw.made || hw.dead || hw.levelKey != g_enemyLevelKey || (FriendsIn() > 1 && hw.from != lead)) continue;
        if (now - hw.since < (hw.late ? 1.0 : 10.0) || !g_levelSettled || now - g_levelSettled < 5.0) continue;
        last = now;
        hw.made = true;  // once, whatever happens
        Il2CppObject* def = WeenieDef(hw.kind);
        if (!def) {
            WLOG("Weenies: the host's %s (%08x) can't be made here: its kind isn't known", WeenieName(hw.kind), hw.kind);
            return;
        }
        Quat q = {0, 0, 0, 1};
        void* a[3] = {def, &hw.pos, &q};
        Il2CppObject* go;
        {
            Mirroring m;
            go = SafeInvoke(WN.mSpawn, nullptr, a, "making the host's Weenie");
        }
        Il2CppObject* w = UAlive(go) ? GetComponent(go, WN.type) : nullptr;
        if (!UAlive(w)) {
            WLOG("Weenies: the host's %s couldn't be made here", WeenieName(hw.kind));
            return;
        }
        WeenieInfo& wi = TrackWeenie(w, hw.pos);
        wi.kind = hw.kind;  // the same kind, whatever its reference reads
        wi.netId = hw.netId;
        wi.made = true;
        hw.matched = true;
        SetFollowing(wi, true);
        CatchUpWeenie(wi, hw);
        WLOG("Weenies: a %s from the host's game joins yours", WeenieName(hw.kind));
        return;  // one at a time
    }
}

// 31: "killing a weenie had a tiny delay": the friend's shot went to the host, and its end came back a whole trip later
static double g_weenieTellNow = 0;
static bool WeenieEndsHere(WeenieInfo& wi) {
    static const bool off = TEST_SWITCH("WEENIENOW_OFF");
    if (off || !wi.follower || !wi.netId || LeadGone() || !UAlive(wi.w) || WF<bool>(wi.w, WN.offDead)) return false;
    Il2CppObject* ex = ExplodingOf(wi.w);
    if (ex && (WF<bool>(ex, WN.offExTriggered) || WF<bool>(ex, WN.offExExploded))) return false;
    auto enough = [](float mine, float had) { return had > 0 && mine > had * 1.001f + 0.01f; };
    bool dies = enough(wi.mineBody, wi.realHealth);
    for (int i = 0; i < wi.nParts && !dies; i++) {
        Il2CppObject* p = enough(wi.mineParts[i], wi.base[i]) ? WeeniePart(wi.w, i) : nullptr;
        const int how = p ? WF<int>(p, WN.offCompBehav) : 0;
        dies = how == 3;
        if (how != 1 && how != 2) continue;
        ApplyWeeniePart(wi, i, how);
        g_weenieTellNow = NowSec();
        WLOG("Weenies: your hits broke the %s of a %s: here at once, the host's game is told (31)", how == 1 ? "flight" : "vision", WeenieName(wi.kind));
    }
    if (!dies) return false;
    g_weenieTellNow = NowSec();
    ApplyWeenieDie(wi, 0, MyNumber());
    WLOG("Weenies: your hits were enough for a %s: destroyed here at once, the host's game is told (31)", WeenieName(wi.kind));
    return true;
}

// ==== watching: damage of ours, and (host) what happened to it ====
static void WatchWeenies() {
    const bool lead = Leads();
    for (auto& wi : g_weenies) {
        if (wi.gone) continue;
        Il2CppObject* w = wi.w;  // pinned: its fields can be read after the game destroyed it
        bool alive = UAlive(w);
        float taken = WF<float>(w, WN.offTaken);
        float lost = taken - wi.lastTaken;
        wi.lastTaken = taken;
        bool mine = g_myEntity && WeenieHitBy(w) == g_myEntity;
        if (lost > 0 && mine) {
            if (!lead) wi.pendingDmg += lost, wi.mineBody += lost;
            wi.lastBy = MyNumber();
        }
        if (!lead && wi.follower) {
            for (int i = 0; i < wi.nParts; i++) {
                Il2CppObject* p = alive ? WeeniePart(w, i) : nullptr;
                if (!p) continue;
                float d = kPartPin - WF<float>(p, WN.offCompThresh);
                if (d > 0) wi.pend[i] += d, wi.mineParts[i] += d, WF<float>(p, WN.offCompThresh) = kPartPin;
            }
            if (alive) WeenieEndsHere(wi);
        }
        if (lead && wi.netId) {
            for (int i = 0; i < wi.nParts && alive; i++) {
                Il2CppObject* p = WeeniePart(w, i);
                uint8_t b = p ? (uint8_t)WF<int>(p, WN.offCompBehav) : 0;
                if (wi.behav[i] && !b && wi.behav[i] != 3) {
                    QueueEnemyEvent(EV_WEENIE_PART, wi.netId, (uint32_t)i | (uint32_t)wi.behav[i] << 8);
                    WLOG("Weenies: %s lost its %s", WeenieName(wi.kind), wi.behav[i] == 1 ? "flight" : "vision");
                }
                wi.behav[i] = b;
            }
            Il2CppObject* ex = alive ? ExplodingOf(w) : nullptr;
            if (ex && !wi.fuseSent && WF<bool>(ex, WN.offExTriggered)) {
                wi.fuseSent = true;
                QueueEnemyEvent(EV_WEENIE_FUSE, wi.netId);
                WLOG("Weenies: a %s lit its fuse", WeenieName(wi.kind));
            }
            // its Sec locked a room, or let it go: the joiner's game does the same with its own room
            if (Il2CppObject* sec = alive && !WF<bool>(w, WN.offDead) ? SecOf(w) : nullptr) {
                Il2CppObject* room = WF<Il2CppObject*>(sec, WN.offSecRoom);
                bool locked = UAlive(room);
                Vec3 at = locked ? GetPos(CallObj0(H.mCompTransform, room)) : wi.secRoom;
                float dx = at.x - wi.secRoom.x, dy = at.y - wi.secRoom.y, dz = at.z - wi.secRoom.z;
                if (locked != wi.secLocked || (locked && dx * dx + dy * dy + dz * dz > 0.25f)) {
                    wi.secLocked = locked, wi.secRoom = at;
                    QueueEnemyEvent(EV_WEENIE_PART, wi.netId, 0xffu | (uint32_t)(locked ? WP_LOCK : WP_UNLOCK) << 8, at.x, at.y, at.z);
                    WLOG("Weenies: a %s %s the room at (%.1f, %.1f, %.1f): your friend's game too", WeenieName(wi.kind),
                         locked ? "locked" : "unlocked", at.x, at.y, at.z);
                }
            }
            if (!wi.deadSent && (!alive || WF<bool>(w, WN.offDead))) {
                wi.deadSent = true;
                Il2CppObject* exAny = ExplodingOf(w);
                int cause = exAny && WF<bool>(exAny, WN.offExExploded) ? 1 : WF<bool>(w, WN.offDead) ? 0 : 3;
                if (cause == 3 && g_levelLeaving) continue;  // the level is going away, not this Weenie
                QueueEnemyEvent(EV_WEENIE_DIE, wi.netId, (uint32_t)cause | (uint32_t)wi.lastBy << 8);
                WLOG("Weenies: a %s %s (by %s)", WeenieName(wi.kind), cause == 1 ? "blew up" : cause == 0 ? "was destroyed" : "was taken away",
                     wi.lastBy != MyNumber() ? "your friend" : "you");
            }
        }
        if (!alive) {  // the host keeps it in the list to tell a friend who comes later that it's dead
            wi.gone = true;
            if (wi.h) il2cpp_gchandle_free(wi.h);
            wi.h = 0;
        }
    }
}

static void FlushWeenieEvents() {
    static double last = 0;
    double now = NowSec();
    if ((now - last < 0.1 && g_weenieTellNow < last) || Leads()) return;
    last = now;
    for (auto& wi : g_weenies) {
        if (!wi.netId) continue;  // kept until it's paired
        bool body = wi.pendingDmg > 0;
        for (int i = 0; i < wi.nParts; i++) {
            if (wi.pend[i] <= 0) continue;
            QueueEnemyEvent(EV_WEENIE_DMG, wi.netId, (uint32_t)(i + 1) | 1u << 8, body ? wi.pendingDmg : 0, wi.pend[i]);
            body = false;
            wi.pend[i] = 0;
        }
        if (body) QueueEnemyEvent(EV_WEENIE_DMG, wi.netId, 1u << 8, wi.pendingDmg);
        wi.pendingDmg = 0;
    }
}

// ==== applying the other game's news ====
static void ApplyWeenieDamage(WeenieInfo& wi, float body, int part, float partDmg, int player) {
    Il2CppObject* w = wi.w;
    if (!UAlive(w) || WF<bool>(w, WN.offDead) || !Leads()) return;
    wi.lastBy = player;
    Mirroring m;  // a kill this makes counts in the friend's game
    if (body > 0 && body < 1e6f) {
        alignas(16) static uint8_t dmg[0x200];
        memcpy(dmg, g_zeroDamage, sizeof(dmg));  // a DamageSummary of nobody, with just the amount
        memcpy(dmg, &body, 4);
        float before = WF<float>(w, WN.offTaken);
        void* a[1] = {dmg};
        SafeCall(WN.mDamage, w, a, "a Weenie hit by your friend");
        if (UAlive(w)) wi.lastTaken += WF<float>(w, WN.offTaken) - before;  // not news: it's theirs
    }
    if (part >= 0 && part < wi.nParts && partDmg > 0 && partDmg < 1e6f && UAlive(w)) {
        Il2CppObject* p = WeeniePart(w, part);
        int how = p ? WF<int>(p, WN.offCompBehav) : 0;
        if (!p || !how) return;
        float& t = WF<float>(p, WN.offCompThresh);
        t -= partDmg;
        if (t > 0) return;
        // as WeenieComponent.OnHit does it
        const MethodInfo* m2 = how == 1 ? WN.mFlightGone : how == 2 ? WN.mVisionGone : how == 3 ? WN.mDestruct : nullptr;
        if (m2) SafeCall(m2, w, nullptr, "breaking a Weenie's part");
        if (UAlive(p)) WF<int>(p, WN.offCompBehav) = 0;
    }
}
// i: which part, or -1 (told later: only what it did is known)
static void ApplyWeeniePart(WeenieInfo& wi, int i, int how) {
    Il2CppObject* w = wi.w;
    if (!UAlive(w) || (how != 1 && how != 2)) return;
    if (i < 0)
        for (int k = 0; k < wi.nParts && i < 0; k++)
            if (Il2CppObject* p = WeeniePart(w, k)) i = WF<int>(p, WN.offCompBehav) == how ? k : -1;
    Il2CppObject* p = i >= 0 && i < wi.nParts ? WeeniePart(w, i) : nullptr;
    if (p) WF<int>(p, WN.offCompBehav) = 0, wi.behav[i] = 0;
    if (WF<bool>(w, how == 1 ? WN.offFlight : WN.offVision)) return;  // already
    Mirroring m;
    if (how == 1) SafeCall(WN.mFlightGone, w, nullptr, "a Weenie's flight shot off in the host's game");
    else SafeCall(WN.mVisionGone, w, nullptr, "a Weenie's eye shot off in the host's game");
}
static void ApplyWeenieFuse(WeenieInfo& wi) {
    Il2CppObject* ex = UAlive(wi.w) ? ExplodingOf(wi.w) : nullptr;
    if (!ex || WF<bool>(ex, WN.offExTriggered)) return;
    Mirroring m;
    SafeCall(WN.mExTrigger, ex, nullptr, "lighting a Weenie's fuse");
}
// The joiner: the host's Sec Weenie locked a room (its doors shut and locked, the beams to them) or let it go
static void ApplyWeenieLock(WeenieInfo& wi, bool lock, Vec3 at) {
    Il2CppObject* sec = wi.follower && UAlive(wi.w) ? SecOf(wi.w) : nullptr;
    if (!sec) return;
    Mirroring m;
    if (!lock) {
        bool was = wi.secLocked || UAlive(WF<Il2CppObject*>(sec, WN.offSecRoom));
        wi.secLocked = false;
        if (!was) return;
        SafeCall(WN.mSecUnlock, sec, nullptr, "unlocking a room as the host's Sec Weenie did");
        WLOG("Weenies: the host's %s unlocked its room: its doors open here too", WeenieName(wi.kind));
        return;
    }
    Il2CppObject* room = RoomAt(at);
    if (!room) {
        WLOG("Weenies: the host's %s locked a room at (%.1f, %.1f, %.1f) that isn't found here", WeenieName(wi.kind), at.x, at.y, at.z);
        return;
    }
    if (wi.secLocked && WF<Il2CppObject*>(sec, WN.offSecRoom) == room) return;  // already
    void* a[1] = {room};
    if (!SafeCall(WN.mSecLock, sec, a, "locking a room as the host's Sec Weenie did")) return;
    wi.secLocked = true, wi.secRoom = at;
    WLOG("Weenies: the host's %s locked the room at (%.1f, %.1f, %.1f): its doors are shut and locked here too", WeenieName(wi.kind), at.x, at.y, at.z);
}
static void ApplyWeenieDie(WeenieInfo& wi, int cause, int killer) {
    Il2CppObject* w = wi.w;
    if (!UAlive(w) || WF<bool>(w, WN.offDead)) return;
    if (wi.secLocked) ApplyWeenieLock(wi, false, wi.secRoom);  // as its OnDestroy does, before anything else
    memset((char*)w + WN.offLastHit, 0, 8);  // what its explosion does here is nobody's: it happened there
    bool mineKill = killer == MyNumber() && !Leads();
    bool was = g_ecoMirror;
    g_ecoMirror = !mineKill;  // the kill counts in the game of whoever made it
    Il2CppObject* ex = cause == 1 ? ExplodingOf(w) : nullptr;
    if (ex && !WF<bool>(ex, WN.offExExploded)) SafeCall(WN.mExDetonate, ex, nullptr, "a Weenie blowing up as in the host's game");
    else if (cause == 3) DestroyObj(CallObj0(H.mCompGameObject, w));
    else SafeCall(WN.mDestruct, w, nullptr, "a Weenie destroyed in the host's game");
    g_ecoMirror = was;
}

static HostWeenie* PendingWeenie(const Ev& e) {
    uint32_t key;
    memcpy(&key, &e.f[3], 4);
    for (auto& hw : g_hostWeenies)
        if (hw.netId == e.a && hw.levelKey == key && !hw.matched) return &hw;
    return nullptr;
}

static void OnWeenieEvent(const Ev& e) {
    if (!WN.ok) return;
    if (e.type == EV_WEENIE_REF) {
        if (FriendsIn() > 1 || !IsHost()) OnWeenieRef(e);
        return;
    }
    if (Muted(e) || !isfinite(e.f[0]) || !isfinite(e.f[1]) || !isfinite(e.f[2])) return;
    if (e.type == EV_WEENIE_SPAWN) {
        if (FriendsIn() < 2 && IsHost()) return;
        HostWeenie hw = {};
        hw.from = (uint8_t)g_who;
        hw.netId = e.a;
        hw.kind = e.b;
        memcpy(&hw.levelKey, &e.f[3], 4);
        hw.pos = {e.f[0], e.f[1], e.f[2]};
        hw.since = NowSec();
        hw.late = e.pad[1] != 0;
        for (auto& o : g_hostWeenies)
            if (o.netId == hw.netId && o.levelKey == hw.levelKey) return;  // told again
        for (size_t i = g_hostWeenies.size(); i-- > 0;)
            if (g_hostWeenies[i].from == g_who && g_hostWeenies[i].levelKey != hw.levelKey) g_hostWeenies.erase(g_hostWeenies.begin() + (long)i);
        if (g_hostWeenies.size() > 1000) g_hostWeenies.erase(g_hostWeenies.begin(), g_hostWeenies.begin() + 300);
        g_hostWeenies.push_back(hw);
        MatchWeenies();
        return;
    }
    const bool host = !FromLead();  // the word of one who doesn't lead: only damage counts
    WeenieInfo* wi = SameLevel(e) ? WeenieByNet(e.a) : nullptr;
    HostWeenie* hw = wi ? nullptr : PendingWeenie(e);
    switch (e.type) {
        case EV_WEENIE_DMG:
            if (wi) ApplyWeenieDamage(*wi, e.f[0], (int)(e.b & 0xff) - 1, e.f[1], TheirNumber());
            break;
        case EV_WEENIE_PART: {
            int i = e.b & 0xff, how = (int)(e.b >> 8);
            if ((how == WP_LOCK || how == WP_UNLOCK) && !host) {
                Vec3 at = {e.f[0], e.f[1], e.f[2]};
                if (wi) ApplyWeenieLock(*wi, how == WP_LOCK, at);
                else if (hw) hw->locked = how == WP_LOCK, hw->lockAt = at;
                break;
            }
            if (host || (how != 1 && how != 2)) break;
            if (wi) ApplyWeeniePart(*wi, i < kWeenieParts ? i : -1, how);
            else if (hw) hw->lost |= (uint8_t)how;
            break;
        }
        case EV_WEENIE_FUSE:
            if (host) break;
            if (wi) ApplyWeenieFuse(*wi);
            else if (hw) hw->fuse = true;
            break;
        case EV_WEENIE_DIE:
            if (host) break;
            if (wi) ApplyWeenieDie(*wi, e.b & 0xff, (int)(e.b >> 8));
            else if (hw) hw->dead = true, hw->cause = (uint8_t)(e.b & 0xff), hw->killer = (uint8_t)(e.b >> 8);
            break;
    }
}

// ==== where they are: 20 times a second, from the host ====
static const char kWeenieMagic[4] = {'H', '3', 'V', '1'};
#pragma pack(push, 1)
struct WeeniePoseEntry {
    uint32_t id;
    float x, y, z;
    int16_t q[4];
};
struct WeeniePosePacket {
    char magic[4];
    uint32_t levelKey;
    uint8_t count;
    uint8_t pad[3];
    WeeniePoseEntry e[48];  // with encryption it fits 1200 bytes: kNetMaxPlain
};
static const int kWeenieMax = 48;
#pragma pack(pop)
static_assert(sizeof(WeeniePosePacket) <= kNetMaxPlain, "too big to send");

static void SendWeeniePoses() {
    static double last = 0;
    double now = NowSec();
    if (g_sock < 0 || !g_havePeer || now - last < 0.05 || !Leads()) return;
    last = now;
    WeeniePosePacket p = {};
    memcpy(p.magic, kWeenieMagic, 4);
    p.levelKey = g_enemyLevelKey;
    auto flush = [&]() {
        if (p.count) SendHere(&p, offsetof(WeeniePosePacket, e) + p.count * sizeof(WeeniePoseEntry));
        p.count = 0;
    };
    for (auto& wi : g_weenies) {
        if (wi.gone || !wi.netId || !UAlive(wi.w)) continue;
        Il2CppObject* t = CallObj0(H.mCompTransform, wi.w);
        Vec3 pos = GetPos(t);
        Quat q = GetRot(t);
        WeeniePoseEntry& e = p.e[p.count++];
        e.id = wi.netId;
        e.x = pos.x, e.y = pos.y, e.z = pos.z;
        float c[4] = {q.x, q.y, q.z, q.w};
        for (int i = 0; i < 4; i++) e.q[i] = (int16_t)lrintf(fmaxf(-1.f, fminf(1.f, c[i])) * 32767.f);
        if (p.count == kWeenieMax) flush();
    }
    flush();
}

static void OnWeeniePacket(const char* buf, size_t n) {
    if (!WN.ok || n < offsetof(WeeniePosePacket, e) || !FromLead() || LeadGone()) return;
    WeeniePosePacket p;
    memcpy(&p, buf, n < sizeof(p) ? n : sizeof(p));
    if (p.levelKey != g_enemyLevelKey || p.count > kWeenieMax || offsetof(WeeniePosePacket, e) + p.count * sizeof(WeeniePoseEntry) > n) return;
    double now = NowSec();
    for (int i = 0; i < p.count; i++) {
        const WeeniePoseEntry& q = p.e[i];
        WeenieInfo* wi = WeenieByNet(q.id);
        if (!wi || !SaneF(q.x) || !SaneF(q.y) || !SaneF(q.z)) continue;
        double dt = now - wi->hostAt;
        Vec3 v = wi->hostVel;
        if (wi->hostAt > 0 && dt > 0.03 && dt < 0.6) {
            v = {(float)((q.x - wi->hostPos.x) / dt), (float)((q.y - wi->hostPos.y) / dt), (float)((q.z - wi->hostPos.z) / dt)};
            if (v.x * v.x + v.y * v.y + v.z * v.z > 400) v = {0, 0, 0};  // it was put somewhere else
            v = {(v.x + wi->hostVel.x) / 2, (v.y + wi->hostVel.y) / 2, (v.z + wi->hostVel.z) / 2};
        } else if (wi->hostAt <= 0 || dt >= 0.6) {
            v = {0, 0, 0};
        }
        float l = sqrtf((float)q.q[0] * q.q[0] + (float)q.q[1] * q.q[1] + (float)q.q[2] * q.q[2] + (float)q.q[3] * q.q[3]);
        if (l < 1) continue;
        wi->hostRot = {q.q[0] / l, q.q[1] / l, q.q[2] / l, q.q[3] / l};
        wi->hostPos = {q.x, q.y, q.z};
        wi->hostVel = v;
        wi->hostAt = now;
    }
}

static void SteadyWeenie(WeenieInfo& wi, float dt);  // below
static void DriveWeenies() {
    static double last = NowSec();
    double now = NowSec();
    float dt = (float)(now - last);
    last = now;
    if (dt > 0.1f) dt = 0.1f;
    for (auto& wi : g_weenies) {  // a locked one's beams follow it to the doors, as its Update would do
        if (!wi.follower || !wi.secLocked || wi.gone || !UAlive(wi.w) || !WN.mSecBeams) continue;
        Il2CppObject* sec = SecOf(wi.w);
        if (!sec || !UAlive(WF<Il2CppObject*>(sec, WN.offSecRoom))) wi.secLocked = false;
        else SafeCall(WN.mSecBeams, sec, nullptr, "a Sec Weenie's beams");
    }
    for (auto& wi : g_weenies) if (wi.follower && !wi.gone) SteadyWeenie(wi, dt);
    for (auto& wi : g_weenies) {
        if (!wi.follower || wi.gone || !wi.hostAt || !UAlive(wi.w)) continue;
        float age = (float)fmin(now - wi.hostAt, 0.2);
        Vec3 want = {wi.hostPos.x + wi.hostVel.x * age, wi.hostPos.y + wi.hostVel.y * age, wi.hostPos.z + wi.hostVel.z * age};
        Il2CppObject* t = CallObj0(H.mCompTransform, wi.w);
        Vec3 at = GetPos(t);
        float dx = want.x - at.x, dy = want.y - at.y, dz = want.z - at.z;
        float k = dx * dx + dy * dy + dz * dz > 9.f ? 1.f : 1.f - expf(-dt * 15.f);  // far off: put there
        Vec3 to = {at.x + dx * k, at.y + dy * k, at.z + dz * k};
        SetPosRot(t, to, QNlerp(GetRot(t), wi.hostRot, k));
    }
}

// ==== the friend (re)joins, the host comes back, the host is gone ====
static void TellWeenies() {
    if (!WN.ok || !Leads()) return;
    int n = 0;
    for (auto& wi : g_weenies) {
        if (!wi.netId) continue;
        AnnounceWeenie(wi);
        n++;
        if (wi.fuseSent) QueueEnemyEvent(EV_WEENIE_FUSE, wi.netId);
        if (!wi.gone && UAlive(wi.w)) {
            if (WF<bool>(wi.w, WN.offFlight)) QueueEnemyEvent(EV_WEENIE_PART, wi.netId, 0xff | 1u << 8);
            if (WF<bool>(wi.w, WN.offVision)) QueueEnemyEvent(EV_WEENIE_PART, wi.netId, 0xff | 2u << 8);
            if (wi.secLocked && !wi.deadSent)
                QueueEnemyEvent(EV_WEENIE_PART, wi.netId, 0xffu | (uint32_t)WP_LOCK << 8, wi.secRoom.x, wi.secRoom.y, wi.secRoom.z);
        }
        if (wi.deadSent) QueueEnemyEvent(EV_WEENIE_DIE, wi.netId, 0u | (uint32_t)wi.lastBy << 8);
    }
    if (n) LOG("Weenies: told your friend about %d", n);
}
static void TellWeeniesAnew() { g_refsTold.clear(), TellWeenies(); }  // to somebody who asked
static void WeeniesOnStreamRestart() {
    for (auto& wi : g_weenies) wi.mineBody = 0, memset(wi.mineParts, 0, sizeof(wi.mineParts));  // some of it may never have arrived: 31
    g_refsTold.clear();
    TellWeenies();
}
static void ForgetHostWeenies(uint32_t key, int from) {
    static const bool off = TEST_SWITCH("WEENIEKEEP_OFF");
    for (size_t i = g_hostWeenies.size(); !off && i-- > 0;)
        if (g_hostWeenies[i].levelKey == key && (!from || g_hostWeenies[i].from == from)) g_hostWeenies.erase(g_hostWeenies.begin() + (long)i);
}
// `again`: they're about to be paired anew
static void ReleaseWeenies(const char* why, bool again) {
    static const bool off = TEST_SWITCH("WEENIEKEEP_OFF");
    int n = 0;
    for (auto& wi : g_weenies) {
        if (wi.follower && !wi.gone) SetFollowing(wi, false), n++;
        wi.netId = 0;
    }
    if (again && !off) for (auto& hw : g_hostWeenies) hw.matched = false;
    else g_hostWeenies.clear();
    if (n) LOG("Weenies: %d fly by themselves again (%s)", n, why);
}

// You lead here now (sync.inc, LeadFrame): they fly by your game; `anew`: with new numbers
static void TakeWeenies(bool anew) {
    if (!WN.ok) return;
    for (auto& wi : g_weenies) {
        if (wi.follower && !wi.gone) SetFollowing(wi, false);
        if (anew || (!wi.netId && !wi.gone)) wi.netId = wi.gone ? 0 : IdRange() | g_nextWeenieId++;
    }
    g_hostWeenies.clear();
    TellWeenies();
}

// Weenies here, and nothing heard of the leader's: asked for (up to three times a level)
static void AskWeenies() {
    static const bool off = TEST_SWITCH("WEENIEKEEP_OFF");
    static uint32_t key = 0;
    static int asked = 0;
    static double at = 0;
    const double now = NowSec();
    if (key != g_enemyLevelKey) key = g_enemyLevelKey, asked = 0, at = now;
    if (off || !key || asked >= 3 || now - at < 6.0 || !g_levelSettled || now - g_levelSettled < 6.0 || !PeerLive()) return;
    const int lead = LeadSlot();
    int lost = 0;
    for (auto& wi : g_weenies) lost += !wi.gone && !wi.netId && !wi.late;
    for (auto& hw : g_hostWeenies) if (hw.levelKey == key && !hw.matched && (FriendsIn() < 2 || hw.from == lead)) return;
    if (!lost || !lead) return;
    at = now, asked++;
    LOG("Weenies: %d here aren't the leader's: asked for theirs (18)", lost);
    To to(lead);
    QueueEnemyEvent(EV_LEVEL, LV_ASK, 1);
}
// A follower is off the game's update list
static void SteadyWeenie(WeenieInfo& wi, float dt) {
    static const bool off = TEST_SWITCH("WEENIEBLADE_OFF");
    if (off || !WN.mSteady || !UAlive(wi.w) || WF<bool>(wi.w, WN.offDead)) return;
    if (WF<bool>(wi.w, WN.offDisrupted) || WF<bool>(wi.w, WN.offUnsteady) || WF<float>(wi.w, WN.offUnsteadyBy) > 0) SafeCall(WN.mSteady, wi.w, nullptr, "a Weenie finds its balance again");
    float& emp = WF<float>(wi.w, WN.offEmp);
    if (!(emp > 0)) return;
    emp -= dt;
    if (emp > 0) return;
    emp = 0;
    Il2CppObject* fx = WN.offEmpFx && WN.mFxStop ? RefAt(wi.w, WN.offEmpFx) : nullptr;
    if (UAlive(fx)) SafeCall(WN.mFxStop, fx, nullptr, "a Weenie's sparks end");
}

static void WeeniesFrame() {
    if (!WN.tried) ResolveWeenies();
    if (!WN.ok) return;
    ScanWeenies();
    const bool lead = Leads();
    if (!lead) {
        static double lostAt = 0;
        bool any = false;
        for (auto& wi : g_weenies) any |= wi.follower && !wi.gone;
        if (FriendsIn() < 2 ? PeerLive() && !FriendDownHere() : LeadSlot() != 0) lostAt = 0;  // L1: nor from the Hub
        else if (!lostAt) lostAt = NowSec();
        const bool out = LeadGone();  // 37: they died here: at once
        if (any && lostAt && (out || NowSec() - lostAt > 5.0)) ReleaseWeenies(out ? "the host died; 37" : "the host is gone");
        if (!out) {
            MatchWeenies();
            AskWeenies();
            MakeMissingWeenies();
        }
    }
    WatchWeenies();
    FlushWeenieEvents();
    SendWeeniePoses();
    if (!lead) DriveWeenies();
}

// Weenies near the friend count as just seen here, or this game stops flying them (sync.inc)
static void WakeWeenies(float t) {
    if (!WN.ok || !WN.offOccludable || !SI.offLastVisible) return;
    for (auto& wi : g_weenies) {
        if (wi.gone || !UAlive(wi.w)) continue;
        Il2CppObject* tr = CallObj0(H.mCompTransform, wi.w);
        if (Alive(tr) && NearFriend(GetPos(tr))) Wake(RefAt(wi.w, WN.offOccludable), t);
    }
}
