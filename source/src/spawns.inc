// How a Sosig was made: the same in both games
// A Sosig's clothes, weapon and the hand it's in come from the seed given to AIManager.SpawnSosig

struct SpawnSeed { GcHandle h; int32_t seed; float yaw; bool noLoot; double at; };
static std::vector<SpawnSeed> g_spawnSeeds;  // made, not yet noticed by ScanEnemies
struct SosigSetup {
    uint32_t netId, levelKey;
    uint8_t flags;  // SF_...
    int32_t seed;
    float yaw;
    Vec3 guardAt, guardDir;
    int32_t stats[7];
    double at;
};
enum { SF_SEED = 1, SF_NOLOOT = 2, SF_NEUTRAL = 4, SF_NOAI = 8, SF_INFINITE = 16, SF_GUARD = 32, SF_STATS = 64 };
static std::vector<SosigSetup> g_setups;  // told by the other game

static struct {
    bool tried, ok, statsOk, guardOk;
    size_t offNeutral, offBehaviors, offThr[3], offStart, offInteg, offStats, offStat[7], offTalk, offAt, offDir;
    Il2CppObject* guardType;
    const MethodInfo *mSetMustard, *mAdd, *mRemoveAll, *mCreate, *mIsOn;
} SU;
static bool SetupOff() {
    static const bool off = TEST_SWITCH("SOSIGSETUP_OFF");
    return off;
}
static void ResolveSetup() {
    if (SU.tried) return;
    SU.tried = true;
    Il2CppClass *Brain = FindClass("Footlong.AI", "SosigBrain"), *Guard = FindClass("Footlong.AI", "SosigBehaviorGuard"),
                *Stats = FindClass("Footlong.Content", "SosigStatsProfile"), *Scr = FindClass("UnityEngine", "ScriptableObject"),
                *Beh = FindClass("UnityEngine", "Behaviour");
    if (!Brain || !S.SosigBody || !S.SosigLink || !S.Sosig) return;
    SU.offNeutral = FieldOff(Brain, "neutralSecurity");
    SU.offBehaviors = FieldOff(Brain, "behaviors");
    SU.mAdd = FindMethod(Brain, "AddBehavior", 1);
    SU.mRemoveAll = FindMethod(Brain, "RemoveAllBehaviors", 0);
    SU.mIsOn = Beh ? FindMethod(Beh, "get_enabled", 0) : nullptr;
    static const char* const thr[3] = {"concussionThreshold", "stunThreshold", "staggerThreshold"};
    for (int i = 0; i < 3; i++) SU.offThr[i] = FieldOff(S.SosigBody, thr[i]);
    SU.offStart = FieldOff(S.SosigLink, "startIntegrity");
    SU.offInteg = FieldOff(S.SosigLink, "Integrity");
    SU.mSetMustard = FindMethod(S.SosigBody, "SetMustard", 1);
    SU.offStats = FieldOff(S.Sosig, "stats");
    static const char* const st[7] = {"_alacrity", "_brawn", "_perception", "_reflex", "_coordination", "_grit", "_nerve"};
    SU.statsOk = Stats && SU.offStats;
    for (int i = 0; i < 7 && SU.statsOk; i++) SU.statsOk = (SU.offStat[i] = FieldOff(Stats, st[i])) != 0;
    SU.mCreate = Scr ? FindMethod(Scr, "CreateInstance", 1, "System.Type") : nullptr;
    if (Guard) {
        SU.offTalk = FieldOff(Guard, "talkAmount");
        SU.offAt = FieldOff(Guard, "guardPointPosition");
        SU.offDir = FieldOff(Guard, "guardPointDirection");
        SU.guardType = TypeObj(Guard);
    }
    SU.guardOk = SU.mAdd && SU.mCreate && SU.guardType && SU.offTalk && SU.offAt && SU.offDir && SU.offBehaviors;
    SU.ok = SU.offNeutral && SU.offBehaviors && SU.mRemoveAll && SU.mIsOn && H.mBehaviourEnabled && SU.offThr[0] && SU.offThr[1] && SU.offThr[2] &&
            SU.offStart && SU.offInteg && SU.mSetMustard;
    LOG("how Sosigs are made: options %s, stats %s, guarding %s", SU.ok ? "shared" : "not shared (something wasn't found)", SU.statsOk ? "shared" : "missing",
        SU.guardOk ? "shared" : "missing");
}

typedef Il2CppObject* (*SpawnSosigFn)(Il2CppObject*, Il2CppObject*, Vec3, Quat, int32_t, bool, int32_t, const MethodInfo*);
static SpawnSosigFn orig_SpawnSosig = nullptr;
static void NoteSpawn(Il2CppObject* s, int32_t seed, bool noLoot, float yaw) {
    if (!s || SetupOff()) return;
    if (g_spawnSeeds.size() >= 512) {
        il2cpp_gchandle_free(g_spawnSeeds[0].h);
        g_spawnSeeds.erase(g_spawnSeeds.begin());
    }
    g_spawnSeeds.push_back({il2cpp_gchandle_new(s, false), seed, yaw, noLoot, NowSec()});
}

// 87: a character's clothes (bystanders, the scientists)
static struct {
    bool tried, ok;
    FieldInfo* fAll;
    size_t offStand;
    Il2CppObject* type;
    double lookedAt;
    std::vector<Vec3> at;  // where the loaded scenes' spawners put theirs
} NS;
static void ResolveNpcSpawner() {
    if (NS.tried) return;
    NS.tried = true;
    Il2CppClass* K = FindClass("Footlong", "SosigNPCSpawner");
    if (!K) return;
    NS.fAll = il2cpp_class_get_field_from_name(K, "All");
    NS.offStand = FieldOff(K, "standPos");
    NS.type = TypeObj(K);
    NS.ok = NS.offStand && NS.type && H.mFindAll;
    LOG("characters' clothes: %s", NS.ok ? "the same in both games" : "each game's own (something wasn't found)");
}
static bool StandsAt(Il2CppObject* spawner, Vec3* at) {
    Il2CppObject* t = UAlive(spawner) ? RefAt(spawner, NS.offStand) : nullptr;
    if (!UAlive(t)) return false;
    *at = GetPos(t);
    return true;
}
static bool NpcPlace(Vec3 pos) {
    ResolveNpcSpawner();
    if (!NS.ok) return false;
    Vec3 p;
    Il2CppObject* all = nullptr;
    if (NS.fAll) il2cpp_field_static_get_value(NS.fAll, &all);
    int n = 0;
    ListAt(all, 0, &n);
    for (int i = 0; i < n; i++)
        if (StandsAt(ListAt(all, i, &n), &p) && Len2(Minus(p, pos)) < 0.0004f) return true;
    // as a level starts a spawner makes its Sosig before it's in that list: they're looked up, once for all
    double now = NowSec();
    if (!g_levelLeaving && g_levelSettled > 0 && now - g_levelSettled > 3.0) return false;
    if (now - NS.lookedAt > 0.5) {
        NS.lookedAt = now;
        NS.at.clear();
        void* arr = ((void* (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mFindAll))(NS.type, H.mFindAll);
        uint32_t m = arr ? il2cpp_array_length(arr) : 0;
        for (uint32_t i = 0; i < m; i++)
            if (StandsAt((Il2CppObject*)ArrayAt(arr, i), &p)) NS.at.push_back(p);
    }
    for (auto& q : NS.at)
        if (Len2(Minus(q, pos)) < 0.0004f) return true;
    return false;
}
static int32_t NpcSeed(Il2CppObject* prof, Vec3 pos, int32_t team, bool noLoot, int32_t seed) {
    static const bool off = TEST_SWITCH("NPCSEED_OFF");
    if (off || SetupOff() || team != 0 || noLoot || g_cfg.mode == Config::OFF || !g_cfg.syncEnemies || !Alive(prof) || !SaneF(pos.x) || !SaneF(pos.y) || !SaneF(pos.z) || !NpcPlace(pos)) return seed;
    char what[160], nm[96] = "";
    ObjName(prof, nm, sizeof(nm));
    snprintf(what, sizeof(what), "%s %ld %ld %ld", nm, lroundf(pos.x * 5), lroundf(pos.y * 5), lroundf(pos.z * 5));
    int32_t ours = (int32_t)Fnv(what);
    static int logs = 0;
    if (LogMore(logs, 30)) LOG("87: a character (%s) dressed by where it stands, seed %08x: your friend's game must say the same", nm, (unsigned)ours);
    return ours;
}
static Il2CppObject* hk_SpawnSosig(Il2CppObject* self, Il2CppObject* prof, Vec3 pos, Quat rot, int32_t team, bool noLoot, int32_t seed, const MethodInfo* mi) {
    seed = NpcSeed(prof, pos, team, noLoot, seed);
    Il2CppObject* s = orig_SpawnSosig(self, prof, pos, rot, team, noLoot, seed, mi);
    NoteSpawn(s, seed, noLoot, YawOf({0, 0, 0, rot.x, rot.y, rot.z, rot.w}));
    return s;
}
// A Sosig is noticed: the seed it was made from goes with it
static void SetupOnTrack(EnemyInfo& e) {
    for (size_t i = g_spawnSeeds.size(); i-- > 0;) {
        if (il2cpp_gchandle_get_target(g_spawnSeeds[i].h) != e.sosig) continue;
        e.haveSeed = true, e.seed = g_spawnSeeds[i].seed, e.spawnYaw = g_spawnSeeds[i].yaw, e.noLoot = g_spawnSeeds[i].noLoot;
        il2cpp_gchandle_free(g_spawnSeeds[i].h);
        g_spawnSeeds.erase(g_spawnSeeds.begin() + (long)i);
        return;
    }
}

static Il2CppObject* GuardOf(Il2CppObject* brain) {
    Il2CppObject* list = Alive(brain) && SU.guardOk ? RefAt(brain, SU.offBehaviors) : nullptr;
    int n = 0;
    ListAt(list, 0, &n);
    for (int i = 0; i < n && i < 16; i++) {
        Il2CppObject* b = ListAt(list, i, &n);
        const char* cn = b ? il2cpp_class_get_name(il2cpp_object_get_class(b)) : nullptr;
        if (cn && !strcmp(cn, "SosigBehaviorGuard")) return b;
    }
    return nullptr;
}
static SosigSetup ReadSetup(const EnemyInfo& e) {
    ResolveSetup();
    SosigSetup u = {};
    u.netId = e.netId, u.levelKey = g_enemyLevelKey;
    if (e.haveSeed) u.flags |= SF_SEED | (e.noLoot ? SF_NOLOOT : 0), u.seed = e.seed, u.yaw = e.spawnYaw;
    if (!Alive(e.sosig)) return u;
    Il2CppObject *brain = RefAt(e.sosig, S.offBrain), *body = SosigBodyOf(e.sosig), *loco = RefAt(e.sosig, S.offLocomotor);
    if (SU.ok && Alive(brain) && Alive(body)) {
        if (*(bool*)((char*)brain + SU.offNeutral)) u.flags |= SF_NEUTRAL;
        int n = 0;
        ListAt(RefAt(brain, SU.offBehaviors), 0, &n);
        if (!n && Alive(loco) && !((bool (*)(Il2CppObject*, const MethodInfo*))MethodPtr(SU.mIsOn))(loco, SU.mIsOn)) u.flags |= SF_NOAI;
        if (isinf(*(float*)((char*)body + SU.offThr[0]))) u.flags |= SF_INFINITE;
    }
    if (Il2CppObject* g = GuardOf(brain))
        if (*(float*)((char*)g + SU.offTalk) == 0) {  // the spawn gun's: it sets that
            u.flags |= SF_GUARD;
            u.guardAt = *(Vec3*)((char*)g + SU.offAt), u.guardDir = *(Vec3*)((char*)g + SU.offDir);
        }
    Il2CppObject* st = SU.statsOk ? RefAt(e.sosig, SU.offStats) : nullptr;
    if (Alive(st)) {
        u.flags |= SF_STATS;
        for (int i = 0; i < 7; i++) u.stats[i] = *(int32_t*)((char*)st + SU.offStat[i]);
    }
    return u;
}

static bool HasNoAI(const EnemyInfo& e) { return ReadSetup(e).flags & SF_NOAI; }  // 112, sosigs.inc

static Wr SetupMsg(uint8_t what) {
    Wr m;
    m.u8(NM_SOSIG);
    m.u32(0);
    m.u32(0);
    m.u32(g_netLevel);
    m.u32(g_enemyLevelKey);
    m.u8(what);
    return m;
}
// One that came after the start: everything about it, before it's announced
static void SendSetup(const EnemyInfo& e) {
    if (SetupOff() || !e.late || !e.netId || !PeerLive()) return;
    SosigSetup u = ReadSetup(e);
    Wr m = SetupMsg(1);
    m.u32(u.netId);
    m.u8(u.flags);
    m.u32((uint32_t)u.seed);
    m.f(u.yaw);
    if (u.flags & SF_GUARD) m.f(u.guardAt.x), m.f(u.guardAt.y), m.f(u.guardAt.z), m.f(u.guardDir.x), m.f(u.guardDir.y), m.f(u.guardDir.z);
    if (u.flags & SF_STATS)
        for (int i = 0; i < 7; i++) m.u32((uint32_t)u.stats[i]);
    MsgSend(m.s);
}
static SosigSetup* SetupFor(uint32_t netId) {
    if (SetupOff()) return nullptr;
    for (auto& u : g_setups)
        if (u.netId == netId && u.levelKey == g_enemyLevelKey) return &u;
    return nullptr;
}
static bool SetupSpawn(uint32_t netId, int32_t* seed, bool* noLoot, float* yaw) {
    SosigSetup* u = SetupFor(netId);
    if (!u || !(u->flags & SF_SEED)) return false;
    *seed = u->seed;
    if (noLoot) *noLoot = u->flags & SF_NOLOOT;
    if (yaw) *yaw = u->yaw;
    return true;
}
// a level is left: its own go; what was told already about the one the friend is in stays
static void SetupReset() {
    for (size_t i = g_setups.size(); i-- > 0;)
        if (g_setups[i].levelKey == g_enemyLevelKey || NowSec() - g_setups[i].at > 600) g_setups.erase(g_setups.begin() + (long)i);
}
// Paired with one of its kind that was made from another seed: the right one is close by
static void PairBySeed(const SosigSetup& u) {
    if (!(u.flags & SF_SEED)) return;
    EnemyInfo* e = EnemyByNet(u.netId);
    if (!e || !e->haveSeed || e->seed == u.seed || e->late) return;
    static int logs = 0;
    for (auto& o : g_enemies) {
        if (&o == e || !o.haveSeed || o.seed != u.seed || o.profHash != e->profHash || o.late || !Alive(o.sosig) || (o.netId & kStrayBit)) continue;
        if (Len2(Minus(o.spawnPos, e->spawnPos)) > 100.f) continue;
        uint32_t id = o.netId;
        o.netId = e->netId, e->netId = id;
        for (EnemyInfo* x : {&o, e}) x->hostAt = x->bodyAt = x->gripAt = 0, x->gripLinks = x->cutLinks = 0;  // where the other one was
        if (!id)
            for (auto& hs : g_hostSpawns)
                if (hs.netId == u.netId && hs.levelKey == g_enemyLevelKey) hs.matched = true;
        if (LogMore(logs, 20)) LOG("two enemies of a kind were paired crosswise: put right by the seed they were made from (clothes and weapon match now)");
        return;
    }
    if (LogMore(logs, 20)) LOG("an enemy here was made from another seed than the host's (%s): its clothes or weapon may differ", e->sosig && IsNpc(e->sosig) ? "a character" : "no other of its kind fits");
}
static void OnSosigSetupMsg(Rd& r) {
    uint32_t key = r.u32();
    uint8_t what = r.u8();
    if (r.bad || SetupOff()) return;
    auto put = [&](const SosigSetup& u) {
        SosigSetup* was = nullptr;
        for (auto& w : g_setups)
            if (w.netId == u.netId && w.levelKey == u.levelKey) was = &w;
        if (was) *was = u;
        else if (g_setups.size() < 2000) g_setups.push_back(u);
        if (key == g_enemyLevelKey && FromLead()) PairBySeed(u);
    };
    if (what == 2) {  // the level's own: number and seed
        uint32_t n = r.u32();
        for (n = n > 2000 && !WireOff() ? 2000 : n; n && !r.bad; n--) {  // 134: no level has more
            SosigSetup u = {};
            u.netId = r.u32(), u.seed = (int32_t)r.u32(), u.levelKey = key, u.flags = SF_SEED, u.at = NowSec();
            if (!r.bad) put(u);
        }
        return;
    }
    SosigSetup u = {};
    u.levelKey = key, u.at = NowSec();
    u.netId = r.u32(), u.flags = r.u8(), u.seed = (int32_t)r.u32(), u.yaw = r.f();
    if (u.flags & SF_GUARD) {
        u.guardAt.x = r.f(), u.guardAt.y = r.f(), u.guardAt.z = r.f(), u.guardDir.x = r.f(), u.guardDir.y = r.f(), u.guardDir.z = r.f();
        if (!SaneF(u.guardAt.x) || !SaneF(u.guardAt.y) || !SaneF(u.guardAt.z) || !SaneF(u.guardDir.x) || !SaneF(u.guardDir.y) || !SaneF(u.guardDir.z)) return;
    }
    if (u.flags & SF_STATS)
        for (int i = 0; i < 7; i++) u.stats[i] = (int32_t)r.u32();
    if (!r.bad && SaneF(u.yaw)) put(u);
}

// The options the spawn gun sets, set on the copy the way it does
static void ApplySetup(EnemyInfo& e, const SosigSetup& u) {
    ResolveSetup();
    if (!Alive(e.sosig)) return;
    Mirroring m;
    Il2CppObject *brain = RefAt(e.sosig, S.offBrain), *body = SosigBodyOf(e.sosig), *loco = RefAt(e.sosig, S.offLocomotor);
    Il2CppObject* st = SU.statsOk && (u.flags & SF_STATS) ? RefAt(e.sosig, SU.offStats) : nullptr;
    if (Alive(st)) {
        bool same = true;
        for (int i = 0; i < 7; i++) same &= *(int32_t*)((char*)st + SU.offStat[i]) == u.stats[i];
        void* a[1] = {st};
        Il2CppObject* own = same ? nullptr : SafeInvoke(H.mInstantiate, nullptr, a, "copying a Sosig's stats");
        if (Alive(own)) {  // its own: the one it had is shared by all of its kind
            for (int i = 0; i < 7; i++) *(int32_t*)((char*)own + SU.offStat[i]) = u.stats[i];
            StoreRef(e.sosig, (char*)e.sosig + SU.offStats, own);
        }
    }
    if (SU.ok && Alive(brain) && Alive(body)) {
        *(bool*)((char*)brain + SU.offNeutral) = (u.flags & SF_NEUTRAL) != 0;
        if (u.flags & SF_NOAI) {
            SafeInvoke(SU.mRemoveAll, brain, nullptr, "a Sosig without AI");
            bool on = false;
            void* a[1] = {&on};
            if (Alive(loco)) SafeInvoke(H.mBehaviourEnabled, loco, a, "a Sosig that stays put");
        } else if ((u.flags & SF_GUARD) && SU.guardOk) {
            Il2CppObject* g = GuardOf(brain);
            if (!g) {
                void* a[1] = {SU.guardType};
                Il2CppObject* made = SafeInvoke(SU.mCreate, nullptr, a, "a guard's behaviour");
                void* b[1] = {made};
                if (made) SafeInvoke(SU.mAdd, brain, b, "giving a guard its behaviour");
                g = GuardOf(brain);
            }
            if (g) *(float*)((char*)g + SU.offTalk) = 0, *(Vec3*)((char*)g + SU.offAt) = u.guardAt, *(Vec3*)((char*)g + SU.offDir) = u.guardDir;
        }
        if (u.flags & SF_INFINITE) {
            float inf = INFINITY;
            void* a[1] = {&inf};
            SafeInvoke(SU.mSetMustard, body, a, "infinite health");
            for (size_t o : SU.offThr) *(float*)((char*)body + o) = inf;
            for (uint32_t i = 0; i < 64; i++) {
                Il2CppObject* l = BodyLink(body, i);
                if (!l) break;
                if (Alive(l)) *(float*)((char*)l + SU.offStart) = inf, *(float*)((char*)l + SU.offInteg) = inf;
            }
        }
        Rebase(&e, body);
    }
    static int logs = 0;
    if (LogMore(logs, 20))
        LOG("...made from the same seed and with the same options (%s%s%s%s%s)", u.flags & SF_SEED ? "seed" : "no seed", u.flags & SF_NEUTRAL ? ", neutral security" : "",
            u.flags & SF_NOAI ? ", no AI" : "", u.flags & SF_INFINITE ? ", infinite health" : "", u.flags & SF_GUARD ? ", guarding" : "");
}

// Host: the seeds of what the level started with, many in one message, once each (and again to a new friend)
static void SetupFrame() {
    double now = NowSec();
    for (size_t i = 0; i < g_spawnSeeds.size();) {
        if (now - g_spawnSeeds[i].at < 120) {
            i++;
            continue;
        }
        il2cpp_gchandle_free(g_spawnSeeds[i].h);
        g_spawnSeeds.erase(g_spawnSeeds.begin() + (long)i);
    }
    static double last = 0;
    if (!Leads() || SetupOff() || !AnyLive() || now - last < 0.5 || g_levelLeaving) return;
    last = now;
    std::vector<EnemyInfo*> tell;
    for (auto& e : g_enemies)
        if (e.haveSeed && !e.late && !e.seedTold && e.netId && tell.size() < 100) tell.push_back(&e);
    if (tell.empty()) return;
    Wr m = SetupMsg(2);
    m.u32((uint32_t)tell.size());
    for (EnemyInfo* e : tell) m.u32(e->netId), m.u32((uint32_t)e->seed), e->seedTold = true;
    MsgSend(m.s);
}
