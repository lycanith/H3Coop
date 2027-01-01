// Co-op sync: the enemies ("Sosigs"), the reliable events, and SyncFrame, which calls every other part once a frame
// Both games run the full simulation (same seed -> same level and enemies)

#include <vector>
#include <string>
#include "stand_rules.h"

static Il2CppObject* SafeInvoke(const MethodInfo* m, void* self, void** args, const char* what);  // netitems.inc
static bool SafeCall(const MethodInfo* m, void* self, void** args, const char* what);
static Il2CppObject* TypeObj(Il2CppClass* k);  // items.inc

enum EvType : uint8_t {
    EV_SOSIG_SPAWN = 1,  // a = net id, b = profile hash, f0..2 = spawn position, f3 = level key (bits), pad[0] = team + 1
    EV_SOSIG_DMG = 2,    // a = net id, f0 = mustard lost, f1 = how fast it bleeds there (0: not)
    EV_SOSIG_DIE = 3,    // a = net id
    EV_SOSIG_LINK = 4,   // a = net id, b = link index | (kind << 8): kind 1 explode, 2 sever
    // the next four: a = stage the sender was on, b = stage they go to (biome << 16 | stage), f0 = run seed (raw)
    EV_LEVEL_END = 5,    // left the level through an exit; pad[0] = to the Hub
    EV_STAGE = 6,        // went on from the scoreboard to stage b
    EV_HUB = 7,          // went from the scoreboard to the Hub
    EV_RUN_START = 8,    // started (or is in) a run; preceded by its EV_RUN_FIELDs
    EV_RUN_FIELD = 9,    // one setting of the run: a = field name hash, b = kind | chunk << 8 | chunks << 20, f0..1 = 8 bytes
    EV_WHERE = 10,       // where the sender is now
    EV_ASK_RUN = 11,     // "let me join your run" (answered with an EV_RUN_START); b = 1: "I can't, join mine"
    EV_LEVEL = 12,       // about the enemies of one level (f3): a = LV_, see "entering a level"
    EV_SOSIG_GONE = 13,  // a = net id: it was taken away without dying
    EV_DIED = 16,        // the sender died in this level: f0 = run seed (raw), b = stage, pad[0] = 1: you play on (L1)
    EV_TIME = 17,        // time runs slower or faster: a = TF_, b = level; scale, seconds left, ease in, ease out
    EV_GRAVITY = 18,     // a gravity storm begins or ends: a = GF_, b = level; weight, strength, how far it is (weather.inc)
    EV_SOSIG_PUSH = 19,  //  // a = net id, b = body link | knocked down << 8 | a shot's << 9; f0..2 = how much faster that made it
    EV_WORLD = 15,       // a door, an alarm...
    EV_SOSIG_HIT = 14,   // a = net id, f0..2 = where, from its middle (or in body part - 1's space)
    EV_PAGE = 26,        // the storage shows page a: b = which storage | how many there are << 8 (grids.inc)
    EV_TIPPY = 27,       // a tippy machine: b = TPF_; a = the item filled or the round picked; f0..2 = where it stands; f3 = the round's kind or the knob
    EV_ATM = 28,         // an ATM's withdraw menu: a = open; f0..2 = where it stands (levers.inc)
    EV_SOSIG_STATE = 29, // a = net id; f0 = head trauma (dizzy above the threshold), f1 = stagger, f2 = seconds stunned
    EV_ALARMBTN = 30,    // an alarm button on a wall: a = how far in (float); b = its ring * 1000 | pressed << 16; f0..2 = where (levers.inc)
    EV_SOSIG_PART = 31,  // one body part of an enemy: a = net id, b = its linkIndex | absolute << 8; f0 = Integrity lost, f1 = cut deeper by (severedness)
                         // absolute (how it stands, for a game that doesn't know): f0 = Integrity left, f1 = severedness
};
enum { EV_RACK = 32, EV_BOLT = 33, EV_BURST = 34, EV_PARTEND = 46 };  // 46: their hand has left a part of your gun, and where: a, b, f0 as above, partstate.inc
enum {
    EV_LOOTHAD = 36,   // L1, host who waits to the joiner: the first f0 things of that level's tubes are in their storage already. a = run seed, b = stage
    EV_XP = 39,        // L1, joiner to the host who waits: a = a level's experience, b = stage, f0 = run seed (raw)
    EV_LOOTDONE = 40,  // L1: ...and its extracted things are all told. a = run seed (raw), b = stage
    EV_DEADORDER = 41, // L1: ...a work order done there: a = Fnv, b = stage, f0 = 1: the level's own, f1 = run seed
    EV_CLEAR = 43,     // 163: a Clear button in a sandbox: a = which of the four, b = the level (clearall.inc)
    EV_RUNLINE = 42,   // L1: ...the run ended there: a = its score, b = stage, f0 = 1: by dying (the line in the host's past runs), f1 = run seed (raw)
};
enum { LV_ASK = 0, LV_STATE = 1, LV_FRESH = 2 };

#pragma pack(push, 1)
struct Ev {
    uint32_t seq;
    uint8_t type;
    uint8_t pad[3];
    uint32_t a, b;
    float f[4];
};
struct EvPacket {
    char magic[4];
    uint32_t session;     // sender's game session (new every launch)
    uint32_t epoch;       // sender's event stream; a new one restarts numbering at 1
    uint32_t ackSession;  // the stream being acknowledged (receiver's session + epoch)
    uint32_t ackEpoch;
    uint32_t ack;         // highest in-order seq applied from that stream
    uint8_t count;
    uint8_t pad[3];
    Ev ev[24];
};
enum { PF_DOWN = 1, PF_THREAT_HOST = 2, PF_THREAT_JOINER = 4, PF_LINK = 8, PF_CROUCH = 16, PF_PRONE = 32, PF_DIZZY = 64, PF_SEES = 128 };  // SEES: 107, it sees that player now
struct PosEntry {
    uint32_t id;
    float x, y, z;  // where it stands (its feet)
    int16_t yaw;    // which way it looks, 1/100 degree
    uint8_t flags;  // PF_
    uint8_t who;    // the number of the player it's after (PF_THREAT_...)
    int16_t vx, vz;  // 73: how fast it walks in the host's game (its NavMeshAgent), cm/s
};
struct PosPacket {
    char magic[4];
    uint32_t levelKey;
    uint8_t count;
    uint8_t pad[3];
    PosEntry e[48];
};
// How a body lies that fell (it falls by itself in each game, and would end up elsewhere)
enum { kBodyLinks = 4 };
// 97: what each part of an enemy has left (by linkIndex, "the damage to one part" below)
struct PartsHurt {
    uint8_t known;               // seen before: `left` and `cut` are set
    uint8_t owedAt;              // the friend's that couldn't be put on yet: owedLeft holds an absolute value
    float left[kBodyLinks], cut[kBodyLinks];           // as last seen here
    float tellLeft[kBodyLinks], tellCut[kBodyLinks];   // your doing, not told yet
    float owed[kBodyLinks], owedCut[kBodyLinks], owedLeft[kBodyLinks], owedDeep[kBodyLinks];
};
struct BodyEntry {
    uint32_t id;
    float at[3];                 // its first part
    uint8_t have;                // a bit for each part
    int16_t pos[kBodyLinks][3];  // the parts, from there, mm
    int16_t rot[kBodyLinks][4];
};
struct BodyPacket {
    char magic[4];
    uint32_t levelKey;
    uint8_t count;
    uint8_t pad[3];
    BodyEntry e[15];  // with encryption it fits 1200 bytes: kNetMaxPlain
};
static const int kBodyMax = 15;
#pragma pack(pop)
static_assert(sizeof(BodyPacket) <= kNetMaxPlain, "too big to send");
static_assert(sizeof(EvPacket) <= kNetMaxPlain, "too big to send");
static_assert(sizeof(PosPacket) <= kNetMaxPlain, "too big to send");

// ==== reliable events -- ====

struct EvState {
    uint32_t epoch = 1, nextSeq = 1;
    std::vector<Ev> outbox;                        // sent, not yet acknowledged
    uint32_t peerSession = 0;                      // the friend's game instance
    uint32_t inSession = 0, inEpoch = 0, peerApplied = 0;  // the stream we're receiving
    double lastSend = 0, lastAgain = 0;            // ...and when what isn't confirmed went out again
    uint32_t told = 0;                             // the newest one that went out at least once
    size_t further = 0;                            // which of those behind the first 24 is next to go again
    bool needAck = false;
    uint32_t restarts = 0;
    uint8_t salt = 0, peerSalt = 0;  // goes up when this friend alone was forgotten: to them it's as if this game had restarted
};
static PerFriend<EvState> g_evOf;  // one stream with each
#define E g_evOf[g_who]
static uint32_t g_mySession = 0;
static int g_newestSlot = 1;  // whoever came last
// Changes whenever somebody comes
static uint32_t GroupSession() {
    if (uint32_t s = g_evOf[g_newestSlot].peerSession) return s;
    for (int i = 1; i < kMaxPlayers; i++)
        if (g_evOf[i].peerSession) return g_evOf[i].peerSession;
    return 0;
}
static uint32_t SessionsHere();                           // h3coop.cpp: ...of those in the same place; it changes when one of them comes or goes (0: nobody)
static bool SlotHere(int slot);
static bool StillThere(int slot, uint32_t session);      // ...is it the same game as then, and here?
// To whom something goes: f() for each friend whose game we've talked to, or for the one of To
template <class F> static bool EachTold(F f) {
    bool any = false;
    for (int s = 1; s < kMaxPlayers; s++)
        if (g_to ? s == g_to : g_evOf[s].peerSession != 0) {
            Who who(s);
            any |= f();
        }
    return any;
}

static void OnStreamRestart(bool newPeer);  // below: re-announce what the friend needs to know

// Start our event stream over (new friend, or they missed too much)
static void RestartStream(const char* why, bool newPeer) {
    E.epoch++;
    E.nextSeq = 1;
    E.told = 0;
    E.outbox.clear();
    E.restarts++;
    LOG("event stream restarted (%s)", why);
    OnStreamRestart(newPeer);
}

// An event built by the caller (raw payload bits kept exactly)
static bool PushEvent(Ev e) {
    return EachTold([&] {
        if (!E.peerSession) return false;  // nobody to tell yet; everything is re-announced on contact
        if (E.outbox.size() >= 4000) {  // friend unreachable for a long time
            To to(g_who);
            RestartStream("too many unacknowledged events", false);
            if (E.outbox.size() >= 4000) return false;
        }
        e.seq = E.nextSeq++;
        E.outbox.push_back(e);
        return true;
    });
}
static bool QueueEvent(uint8_t type, uint32_t a, uint32_t b = 0, float f0 = 0, float f1 = 0, float f2 = 0,
                       float f3 = 0) {
    Ev e = {};
    e.type = type;
    e.a = a;
    e.b = b;
    e.f[0] = f0;
    e.f[1] = f1;
    e.f[2] = f2;
    e.f[3] = f3;
    return PushEvent(e);
}

// Something more for the event that was just queued, in each friend's stream
template <class F> static void EditLast(uint8_t type, F f) {
    EachTold([&] {
        if (E.outbox.empty() || E.outbox.back().type != type) return false;
        return f(E.outbox.back()), true;
    });
}

static void ApplyEvent(const Ev& e);  // below
static void OnClearEvent(const Ev& e);  // clearall.inc
static bool g_evDies = false;         // the event being applied is followed by "it died"
// Weenies (weenies.inc)
static void OnWeenieEvent(const Ev& e);
static void WeeniesFrame();
static void TellWeenies();
static void TellWeeniesAnew();
static void WeeniesOnStreamRestart();
static void ReleaseWeenies(const char* why, bool again = false);
static void ForgetHostWeenies(uint32_t key, int from);  // weenies.inc

// 155: a new event, and a new hit, go out in the frame they happen (QUICKHIT_OFF: only ten times a second, as before)
static bool QuickOn() {
    static const bool on = !TEST_SWITCH("QUICKHIT_OFF");
    return on;
}
static void SendEventPart(size_t from, double now) {  // up to 24 of g_who's, from that one on
    EvPacket p = {};
    memcpy(p.magic, kEvMagic, 4);
    p.session = g_mySession;
    p.epoch = E.epoch;
    p.ackSession = E.inSession;
    p.ackEpoch = E.inEpoch;
    p.ack = E.peerApplied;
    p.pad[0] = E.salt;
    size_t n = from < E.outbox.size() ? E.outbox.size() - from : 0;
    if (n > 24) n = 24;
    p.count = (uint8_t)n;
    for (size_t i = 0; i < n; i++) p.ev[i] = E.outbox[from + i];
    if (n && p.ev[n - 1].seq > E.told) E.told = p.ev[n - 1].seq;
    size_t len = offsetof(EvPacket, ev) + n * sizeof(Ev);
    E.lastSend = now;
    E.needAck = false;
    NetSend(&p, len);
}
// What isn't confirmed goes out again ten times a second, and a keepalive otherwise
static void SendEventsOne(bool force, double now) {  // to g_who
    To to(g_who);
    const bool quick = QuickOn();
    const double gap = now - (quick ? E.lastAgain : E.lastSend);
    if (force || (gap >= 0.1 && (!E.outbox.empty() || E.needAck || now - E.lastSend >= 1.0))) {
        E.lastAgain = now;
        SendEventPart(0, now);
        if (quick && E.outbox.size() > 24) {
            E.further = E.further + 24 < E.outbox.size() ? E.further + 24 : 24;
            if (E.outbox[E.further].seq <= E.told) SendEventPart(E.further, now);
        }
    }
    for (int k = 0; quick && k < 4 && !E.outbox.empty() && E.outbox.back().seq > E.told; k++)
        SendEventPart(E.told >= E.outbox.front().seq ? E.told + 1 - E.outbox.front().seq : 0, now);
}
static void SendEvents(bool force) {
    if (g_sock < 0 || !g_havePeer) return;
    const double now = NowSec();
    EachFriend([&] { SendEventsOne(force, now); });
}

static void OnPeerInstance(bool first);  // below

// Streams of reliable messages start over now and then (a new number, "epoch"), and a restarted game is a new session
struct GoneSession { uint32_t id; double at; };
static GoneSession g_goneSessions[16] = {};
static bool SessionGone(uint32_t id) {
    for (auto& g : g_goneSessions)
        if (g.id == id && NowSec() - g.at < 10.0) return true;
    return false;
}
static void NoteSessionGone(uint32_t id) {
    static int next = 0;
    if (!id || SessionGone(id)) return;
    g_goneSessions[next] = {id, NowSec()};
    next = (next + 1) & 15;
}
// Whether (session, epoch) is a newer stream than the one being received
static bool NewerStream(uint32_t curSession, uint32_t curEpoch, uint32_t session, uint32_t epoch) {
    if (!curSession) return !SessionGone(session);
    if (session == curSession) return (int32_t)(epoch - curEpoch) > 0;
    if (SessionGone(session)) return false;
    NoteSessionGone(curSession);
    return true;
}

static bool FairEvent(const Ev& e) {  // fairplay.inc
    if (!FairOk(FAIR_EVENT)) return false;
    switch (e.type) {
        case EV_RUN_START: case EV_LEVEL_END: case EV_STAGE: case EV_HUB: return FairOk(FAIR_GROUP);
        case EV_ASK_RUN: return FairOk(FAIR_ASK);
        case EV_LEVEL: return e.a != LV_ASK || FairOk(FAIR_ASK);
        case EV_WORLD: return e.a != 4 /* WK_ASK */ || FairOk(FAIR_ASK);
        case EV_TIME: return FairOk(FAIR_TIME);
    }
    return true;
}
static void OnEventPacket(const char* buf, size_t n) {
    if (n < offsetof(EvPacket, ev)) return;
    EvPacket p;
    memcpy(&p, buf, n < sizeof(p) ? n : sizeof(p));
    size_t cnt = p.count;
    if (cnt > 24 || offsetof(EvPacket, ev) + cnt * sizeof(Ev) > n || !p.session) return;
    if (p.session != E.peerSession || p.pad[0] != E.peerSalt) {
        if (p.session != E.peerSession) {
            if (SessionGone(p.session)) return;  // a late packet of their last game
            NoteSessionGone(E.peerSession);
        } else if (p.session == E.inSession && (int32_t)(p.epoch - E.inEpoch) <= 0) return;  // from before they forgot us
        if (!FairOk(FAIR_FRESH)) return;  // all of it is told again each time
        // A friend's game we haven't talked to: start our stream fresh for it
        bool first = E.peerSession == 0;
        LOG(first ? "event sync connected" : "friend's game restarted; resyncing");
        E.peerSession = p.session, E.peerSalt = p.pad[0];
        g_newestSlot = g_who;
        To to(g_who);  // all of it for them alone
        OnPeerInstance(first);
        RestartStream(first ? "friend connected" : "friend restarted", true);
    }
    if (p.session != E.inSession || p.epoch != E.inEpoch) {
        if (!NewerStream(E.inSession, E.inEpoch, p.session, p.epoch)) return;
        E.inSession = p.session;
        E.inEpoch = p.epoch;
        E.peerApplied = 0;
    }
    // Acknowledged (only counts for our current stream)
    if (p.ackSession == g_mySession && p.ackEpoch == E.epoch) {
        size_t k = 0;
        while (k < E.outbox.size() && E.outbox[k].seq <= p.ack) k++;
        if (k) E.outbox.erase(E.outbox.begin(), E.outbox.begin() + k);
    }
    for (size_t i = 0; i < cnt; i++) {
        const Ev& e = p.ev[i];
        if (e.seq != E.peerApplied + 1) continue;  // duplicate, or a gap (it will be resent)
        E.peerApplied = e.seq;
        // N6: does the friend's game say in the same breath that it died of this?
        g_evDies = i + 1 < cnt ? p.ev[i + 1].type == EV_SOSIG_DIE && p.ev[i + 1].a == e.a : cnt == 24;
        if (FairEvent(e)) ApplyEvent(e);
    }
    E.needAck = true;
}

// ==== game pieces -- ====

struct SyncApi {
    bool ok = false;
    // AI target for the ghost
    Il2CppClass *AISystem = nullptr;
    FieldInfo* aiInstance = nullptr;
    const MethodInfo *mSpawn = nullptr, *mWithShape = nullptr, *mWithTeam = nullptr, *mWithVisual = nullptr,
                     *mSphere = nullptr, *mUpdateTransform = nullptr, *mMarkDestroy = nullptr,
                     *mTargetCtor = nullptr, *mWithArmed = nullptr, *mWithTarget = nullptr,
                     *mWithThreat = nullptr;
    bool aiOk = false;
    // enemies
    Il2CppClass *AIManager = nullptr, *Sosig = nullptr, *SosigBody = nullptr, *SosigLink = nullptr;
    size_t offIntegrity = 0, offStartInteg = 0, offSevered = 0;  // 97: SosigLink's own
    const MethodInfo *mPartHurt = nullptr, *mPartCut = nullptr;  // DamageIntegrity, PartiallySever
    bool partOk = false;
    size_t offMgrSosigs = 0, offSosigBody = 0, offSosigProfile = 0, offBodySosig = 0, offBodyLinks = 0,
           offLinkBody = 0, offLinkIndex = 0, offMustard = 0, offLastHit = 0, offSosigTeam = 0,
           offBleedRate = 0;  // how fast it bleeds: its mustard spray and sound
    const MethodInfo *mDeplete = nullptr, *mDie = nullptr, *mBodyDead = nullptr, *mCoreLink = nullptr,
                     *mTeleport = nullptr, *mExplode = nullptr, *mSever = nullptr, *mIsExploded = nullptr,
                     *mIsSevered = nullptr, *mSpawnSosig = nullptr;
    // 75: SosigBody.OnLinkConnectionsChanged (a System.Action the skinner subscribes to) and its Invoke
    size_t offLinkLook = 0, offDespawning = 0;  // despawning: a corpse that takes itself away
    const MethodInfo* mActionInvoke = nullptr;
    const MethodInfo *mPartClothes = nullptr, *mStartCo = nullptr;  // 111: looked up when first needed
    Il2CppObject* profileType = nullptr;
    bool enemyOk = false;
    // where they walk and look, and what they're after
    size_t offBodyPose = 0, offLinkVrb = 0;
    size_t offLocomotor = 0, offNav = 0, offOnLink = 0, offBrain = 0, offThreat = 0, offMemory = 0, offBodyState = 0,
           offIdentity = 0, offHitPos = 0, offHitNormal = 0;
    size_t offLocoSosig = 0, offRecoverTick = 0, offRecovering = 0, offSeverSound = 0;
    const MethodInfo* mGetVel = nullptr;
    // sosigs.inc: where one was going; its lying timer; its target's sight, counted from offThreat
    size_t offHasDest = 0, offDest = 0, offLying = 0, offSeenPos = 0, offSeenAt = 0, offSees = 0;
    const MethodInfo* mSetDest = nullptr;
    void (*resetPath)(void*) = nullptr;
    bool mindOk = false;
    const MethodInfo *mVelocity = nullptr, *mWarp = nullptr, *mOnMesh = nullptr, *mEnabled = nullptr, *mFace = nullptr, *mNoGlance = nullptr,
                     *mSetPose = nullptr, *mBallistic = nullptr, *mHeard = nullptr, *mHitVfx = nullptr, *mDestroySosig = nullptr;
    bool moveOk = false;
    // what they carry (the belongings part of shareditems.inc)
    size_t offHands = 0, offHandL = 0, offHandR = 0, offHolding = 0, offHoldableStorable = 0, offWearing = 0, offWearStorages = 0;
    Il2CppObject *wearType = nullptr, *holdType = nullptr;  // SosigWearable, SosigHoldable
    const MethodInfo *mSosigDrop = nullptr, *mStopWearing = nullptr;
    // what its brain knows (sosigs.inc): how long it remembers a target, neutral guards, who hit it
    size_t offMemTime = 0, offNeutralSec = 0, offNeutralized = 0;
    const MethodInfo *mNeutralLevel = nullptr, *mBrainHit = nullptr, *mHush = nullptr, *mDropAll = nullptr;
    bool lootOk = false;
} S;

static Il2CppObject* SingletonOf(Il2CppClass* k) {
    // Footlong.Singleton<T>._instance (static) on the parent class
    for (Il2CppClass* p = k ? il2cpp_class_get_parent(k) : nullptr; p; p = il2cpp_class_get_parent(p)) {
        if (FieldInfo* f = il2cpp_class_get_field_from_name(p, "_instance")) {
            Il2CppObject* v = nullptr;
            il2cpp_field_static_get_value(f, &v);
            return Alive(v) ? v : nullptr;
        }
    }
    return nullptr;
}

static Il2CppObject* FirstObjectOf(Il2CppClass* k) {
    if (!k || !H.mFindByType) return nullptr;
    Il2CppObject* type = il2cpp_type_get_object(il2cpp_class_get_type(k));
    void* arr = ((void* (*)(Il2CppObject*, int, int, const MethodInfo*))MethodPtr(H.mFindByType))(type, 0, 0,
                                                                                                 H.mFindByType);
    uint32_t n = arr ? il2cpp_array_length(arr) : 0;
    for (uint32_t i = 0; i < n; i++)
        if (Il2CppObject* o = (Il2CppObject*)ArrayAt(arr, i))
            if (Alive(o)) return o;
    return nullptr;
}

// AIBuild.WithComponent<T> for a given component class, via reflection (no hard-coded addresses)
static const MethodInfo* InflateMethod(Il2CppClass* owner, const MethodInfo* def, Il2CppClass* arg) {
    Il2CppClass* RMI = FindClass("System.Reflection", "RuntimeMethodInfo");
    const MethodInfo* make = RMI ? FindMethod(RMI, "MakeGenericMethod", 1) : nullptr;
    Il2CppClass* SysType = FindClass("System", "Type");
    if (!def || !make || !SysType || !arg) return nullptr;
    Il2CppObject* refl = il2cpp_method_get_object(def, owner);
    void* types = il2cpp_array_new(SysType, 1);
    StoreRef(types, (char*)types + 0x20, il2cpp_type_get_object(il2cpp_class_get_type(arg)));
    void* args[1] = {types};
    Il2CppObject* exc = nullptr;
    Il2CppObject* res = il2cpp_runtime_invoke(make, refl, args, &exc);
    if (exc || !res) {
        LOG("MakeGenericMethod(%s) failed", il2cpp_class_get_name(arg));
        return nullptr;
    }
    const MethodInfo* m = il2cpp_method_get_from_reflection(res);
    if (!m || !MethodPtr(m)) {
        LOG("%s<%s> has no compiled code", il2cpp_method_get_name(def), il2cpp_class_get_name(arg));
        return nullptr;
    }
    return m;
}
static const MethodInfo* InflateWithComponent(Il2CppClass* aiBuild, Il2CppClass* comp) {
    return InflateMethod(aiBuild, FindMethod(aiBuild, "WithComponent", 1), comp);
}

static size_t FieldOff(Il2CppClass* k, const char* name) {
    FieldInfo* f = k ? il2cpp_class_get_field_from_name(k, name) : nullptr;
    if (!f) LOG("field not found: %s.%s", k ? il2cpp_class_get_name(k) : "?", name);
    return f ? il2cpp_field_get_offset(f) : 0;
}

static void ResolveSync() {
    // --- AI target
    S.AISystem = FindClass("Footlong.AI", "AISystem");
    Il2CppClass* AIBuild = FindClass("Footlong.AI", "AIBuild");
    Il2CppClass* AIShape = FindClass("Footlong.AI", "AIShape");
    if (S.AISystem && AIBuild && AIShape) {
        S.aiInstance = il2cpp_class_get_field_from_name(S.AISystem, "Instance");
        S.mSpawn = FindMethod(S.AISystem, "Spawn", 0);
        S.mUpdateTransform = FindMethod(S.AISystem, "UpdateTransform", 2);
        S.mMarkDestroy = FindMethod(S.AISystem, "MarkDestroy", 1);
        S.mWithShape = FindMethod(AIBuild, "WithShape", 1);
        S.mWithTeam = FindMethod(AIBuild, "WithTeam", 1);
        S.mWithVisual = FindMethod(AIBuild, "WithVisual", 1);
        S.mSphere = FindMethod(AIShape, "Sphere", 1);
        Il2CppClass* Target = FindClass("Footlong.AI", "CombatTargetableComp");
        Il2CppClass* Armed = FindClass("Footlong.AI", "ArmedComp");
        Il2CppClass* Threat = FindClass("Footlong.AI", "AddThreatComp");
        S.mTargetCtor = Target ? FindMethod(Target, ".ctor", 1) : nullptr;
        S.mWithArmed = InflateWithComponent(AIBuild, Armed);
        S.mWithTarget = InflateWithComponent(AIBuild, Target);
        S.mWithThreat = InflateWithComponent(AIBuild, Threat);
        S.aiOk = S.aiInstance && S.mSpawn && S.mUpdateTransform && S.mWithShape && S.mWithTeam && S.mWithVisual &&
                 S.mSphere && S.mTargetCtor && S.mWithArmed && S.mWithTarget && S.mWithThreat;
    }
    LOG("ghost as AI target: %s", S.aiOk ? "available" : "unavailable");

    // --- enemies
    S.AIManager = FindClass("Footlong", "AIManager");
    S.Sosig = FindClass("Footlong", "Sosig");
    S.SosigBody = FindClass("Footlong.AI", "SosigBody");
    S.SosigLink = FindClass("Footlong.AI", "SosigLink");
    if (S.AIManager && S.Sosig && S.SosigBody && S.SosigLink) {
        S.offMgrSosigs = FieldOff(S.AIManager, "sosigs");
        S.offSosigBody = FieldOff(S.Sosig, "body");
        S.offSosigProfile = FieldOff(S.Sosig, "profile");
        S.offBodySosig = FieldOff(S.SosigBody, "sosig");
        S.offBodyLinks = FieldOff(S.SosigBody, "links");
        S.offLinkBody = FieldOff(S.SosigLink, "body");
        S.offLinkIndex = FieldOff(S.SosigLink, "linkIndex");
        S.mDeplete = FindMethod(S.SosigBody, "DepleteMustard", 2);
        S.mDie = FindMethod(S.SosigBody, "Die", 1);
        S.mBodyDead = FindMethod(S.SosigBody, "get_Dead", 0);
        S.mCoreLink = FindMethod(S.SosigBody, "get_CoreLink", 0);
        S.mTeleport = FindMethod(S.SosigBody, "Teleport", 2);
        S.mExplode = FindMethod(S.SosigLink, "Explode", 1);
        S.mSever = FindMethod(S.SosigLink, "SeverJoint", 0);
        S.mIsExploded = FindMethod(S.SosigLink, "get_IsExploded", 0);
        S.mIsSevered = FindMethod(S.SosigLink, "get_IsJointSevered", 0);
        S.offLinkLook = FieldOff(S.SosigBody, "OnLinkConnectionsChanged");
        S.offDespawning = FieldOff(S.SosigBody, "despawning");
        S.offIntegrity = FieldOff(S.SosigLink, "Integrity");
        S.offStartInteg = FieldOff(S.SosigLink, "startIntegrity");
        S.offSevered = FieldOff(S.SosigLink, "severedness");
        S.mPartHurt = FindMethod(S.SosigLink, "DamageIntegrity", 3);
        S.mPartCut = FindMethod(S.SosigLink, "PartiallySever", 2);
        S.partOk = S.offIntegrity && S.offStartInteg && S.offSevered && S.offLinkIndex && S.mPartHurt && S.mPartCut && S.mIsExploded && S.mIsSevered;
        LOG("damage to one part of an enemy: %s", S.partOk ? "adds up for both" : "not shared (something wasn't found)");
        S.offMustard = FieldOff(S.SosigBody, "mustard");
        S.offBleedRate = FieldOff(S.SosigBody, "bleedRate");
        S.offLastHit = FieldOff(S.SosigBody, "lastBleedHit");
        S.offSosigTeam = FieldOff(S.Sosig, "team");
        S.mSpawnSosig = FindMethod(S.AIManager, "SpawnSosig", 6);
        if (S.mSpawnSosig) {
            S.profileType = il2cpp_type_get_object(il2cpp_method_get_param(S.mSpawnSosig, 0));
            if (S.profileType) il2cpp_gchandle_new(S.profileType, false);
        }
        S.enemyOk = S.offMgrSosigs && S.offSosigBody && S.offSosigProfile && S.offBodySosig && S.offLinkBody &&
                    S.offMustard && S.mDeplete && S.mDie && S.mBodyDead && S.mCoreLink && H.mCompTransform;
    }
    LOG("enemy sync: %s", S.enemyOk ? "available" : "unavailable");
    Il2CppClass* Loco = FindClass("Footlong.AI", "SosigLocomotor");
    Il2CppClass* Brain = FindClass("Footlong.AI", "SosigBrain");
    Il2CppClass* Nav = FindClass("UnityEngine.AI", "NavMeshAgent");
    Il2CppClass* Beh = FindClass("UnityEngine", "Behaviour");
    if (S.enemyOk && Loco && Brain && Nav && Beh) {
        S.offLocomotor = FieldOff(S.Sosig, "locomotor");
        S.offBrain = FieldOff(S.Sosig, "brain");
        S.offIdentity = FieldOff(S.Sosig, "identity");
        S.offNav = FieldOff(Loco, "nav");
        S.offOnLink = FieldOff(Loco, "<IsOnNavMeshLink>k__BackingField");
        S.offThreat = FieldOff(Brain, "_mainThreat");
        S.offMemory = FieldOff(Brain, "memory");
        S.offBodyState = FieldOff(S.SosigBody, "<BodyState>k__BackingField");
        S.offBodyPose = FieldOff(S.SosigBody, "<BodyPose>k__BackingField");
        S.mSetPose = FindMethod(S.SosigBody, "SetBodyPose", 1);
        if (Il2CppClass* L = FindClass("Footlong.AI", "SosigLink")) S.offLinkVrb = FieldOff(L, "virtualRigidbody");
        S.mVelocity = FindMethod(Nav, "set_velocity", 1);
        S.mGetVel = FindMethod(Nav, "get_velocity", 0);
        S.offLocoSosig = FieldOff(Loco, "sosig");
        S.offRecoverTick = FieldOff(S.SosigBody, "ballisticRecoveryAttemptTick");
        S.offSeverSound = FieldOff(S.SosigBody, "severSound");
        S.offRecovering = FieldOff(S.SosigBody, "isRecoveringFromBallisticState");
        S.offLying = FieldOff(S.SosigBody, "recoveringFromBallisticTick");
        S.offHasDest = FieldOff(Loco, "hasDestination");
        S.offDest = FieldOff(Loco, "destination");
        S.mSetDest = FindMethod(Nav, "SetDestination", 1);
        if (p_resolve_icall) S.resetPath = (void (*)(void*))p_resolve_icall("UnityEngine.AI.NavMeshAgent::ResetPath_Injected");
        S.mWarp = FindMethod(Nav, "Warp", 1);
        S.mOnMesh = FindMethod(Nav, "get_isOnNavMesh", 0);
        S.mEnabled = FindMethod(Beh, "get_enabled", 0);
        S.mFace = FindMethod(Loco, "FaceDirection", 3);
        S.mNoGlance = FindMethod(Loco, "ClearFaceAngleOffset", 0);
        S.mBallistic = FindMethod(S.SosigBody, "GoBallistic", 1);
        S.mHitVfx = FindMethod(S.SosigLink, "StabVFX", 3);
        S.mDestroySosig = FindMethod(S.AIManager, "DestroySosig", 1);
        auto typeOf = [](Il2CppClass* k, const char* f) {
            FieldInfo* fi = il2cpp_class_get_field_from_name(k, f);
            return fi ? il2cpp_class_from_type(il2cpp_field_get_type(fi)) : nullptr;
        };
        S.mHeard = FindMethod(typeOf(Brain, "memory"), "RecordSound", 3);
        S.mNeutralLevel = FindMethod(typeOf(Brain, "memory"), "AddNeutralThreatLevel", 2);
        S.mBrainHit = FindMethod(Brain, "TookDamage", 1);
        S.mHush = FindMethod(Brain, "StopSpeaking", 0);
        S.offMemTime = FieldOff(Brain, "threatMemoryTime");
        S.offNeutralSec = FieldOff(Brain, "neutralSecurity");
        if (Il2CppClass* Th = S.offThreat ? typeOf(Brain, "_mainThreat") : nullptr) {  // a struct: as below
            size_t p = FieldOff(Th, "lastSeenPosition"), a = FieldOff(Th, "lastSeenTime"), c = FieldOff(Th, "canSee");
            if (p > 16 && a > 16 && c > 16) S.offSeenPos = p - 16, S.offSeenAt = a - 16, S.offSees = c - 16;
            size_t n = FieldOff(Th, "neutralized");
            if (n > 16) S.offNeutralized = n - 16;
        }
        Il2CppClass* Dmg = typeOf(S.SosigBody, "lastBleedHit");
        if (Dmg) {  // a struct's field offsets count its 16-byte box
            size_t p = FieldOff(Dmg, "position"), n = FieldOff(Dmg, "normal");
            if (p > 16 && n > 16) S.offHitPos = p - 16, S.offHitNormal = n - 16;
        }
        S.moveOk = S.offLocomotor && S.offNav && S.offBodyState && S.mVelocity && S.mWarp && S.mOnMesh && S.mEnabled && S.mTeleport;
        S.mindOk = S.moveOk && S.mGetVel && S.offLocoSosig && S.offHasDest && S.offDest && S.mSetDest && S.offRecoverTick && S.offLying && S.offSees;
        LOG("enemies stumble, get up and choose whom to fight as in the host's game: %s; a path is let go by %s", S.mindOk ? "yes" : "no, something wasn't found",
            S.resetPath ? "the engine's own ResetPath" : "a warp on the spot");
    }
    if (S.enemyOk) {
        S.offHands = FieldOff(S.Sosig, "hands");
        if (Il2CppClass* Hands = FindClass("Footlong", "SosigHands")) {
            S.offHandL = FieldOff(Hands, "leftHand");
            S.offHandR = FieldOff(Hands, "rightHand");
            S.mDropAll = FindMethod(Hands, "DropAll", 0);
            FieldInfo* f = il2cpp_class_get_field_from_name(Hands, "leftHand");
            Il2CppClass* Hand = f ? il2cpp_class_from_type(il2cpp_field_get_type(f)) : nullptr;
            if (Hand) S.offHolding = FieldOff(Hand, "<Holding>k__BackingField");
        }
        if (Il2CppClass* Hold = FindClass("Footlong", "SosigHoldable")) {
            S.offHoldableStorable = FieldOff(Hold, "<storable>k__BackingField");
            S.mSosigDrop = FindMethod(Hold, "ForceDrop", 0);
            S.holdType = TypeObj(Hold);
        }
        S.offWearing = FieldOff(S.SosigBody, "wearing");
        if (Il2CppClass* Wear = FindClass("Footlong", "SosigWearable")) {
            S.offWearStorages = FieldOff(Wear, "storages");
            S.wearType = TypeObj(Wear);
            S.mStopWearing = FindMethod(Wear, "StopWearing", 0);
        }
        S.lootOk = S.offHands && S.offHandL && S.offHandR && S.offHolding && S.offHoldableStorable;
    }
    LOG("enemies' loot is shared: %s", S.lootOk ? "yes" : "no");
    LOG("enemies walk where the host's do: %s; look where they do: %s; notice what they notice: %s; hits shown: %s",
        S.moveOk ? "yes" : "no", S.mFace ? "yes" : "no", S.mHeard && S.offThreat && S.offMemory ? "yes" : "no",
        S.mHitVfx && S.offHitPos ? "yes" : "no");

    S.ok = true;
}

// ==== ghost AI target -- ====

struct AIBuildV {
    uint64_t a, b;  // { Entity Entity; EntityManager Em }
};
struct AIShapeV {
    int type;
    float f0, f1, f2;
};

struct GhostAI {
    uint64_t entity = 0;
    Pin system;                      // AISystem it was made in
    Pin target;                      // transform it follows
    bool alive = false;
    uint64_t manager = 0;            // its EntityManager...
    double armedAt = 0;              // ...and when its weapons were last told
    int arms = 0;                    // what it holds for them: 1 a gun, 2 a blade
};
static PerFriend<GhostAI> g_aiOf;
#define g_ai g_aiOf[g_who]
static bool GhostThere() { return AnyFriend([] { return g_ai.alive; }); }
// Whose body that is for the enemies (their slot; 0: nobody's here)
static int EntitySlot(uint64_t who) {
    for (int s = 1; who && s < kMaxPlayers; s++) if (g_aiOf[s].alive && g_aiOf[s].entity == who) return s;
    return 0;
}
static bool GhostArms(uint8_t* out, size_t size);  // sosigs.inc: what the friend holds

static Il2CppObject* AISystemNow() {
    Il2CppObject* v = nullptr;
    if (S.aiInstance) il2cpp_field_static_get_value(S.aiInstance, &v);
    return v;
}

static void DestroyGhostAI() {
    if (!g_ai.alive) return;
    Il2CppObject* sys = AISystemNow();
    if (sys && sys == g_ai.system && S.mMarkDestroy)
        ((void (*)(Il2CppObject*, uint64_t, const MethodInfo*))MethodPtr(S.mMarkDestroy))(sys, g_ai.entity,
                                                                                         S.mMarkDestroy);
    g_ai.alive = false;
    LOG("ghost AI target removed");
}

// Same recipe as Player.Start: Spawn -> shape -> team 0 -> visual -> Armed -> CombatTargetable(head) -> AddThreat
static float g_aiRadius = 0.15f, g_aiVisual = 1.0f, g_aiThreat = 1.0f;

static void ReadPlayerAIValues(Il2CppObject* player) {
    static bool done = false;
    if (done || !player) return;
    done = true;
    Il2CppClass* P = il2cpp_object_get_class(player);
    size_t r = FieldOff(P, "_aiHeadShapeRadius"), v = FieldOff(P, "_aiVisual"), t = FieldOff(P, "_aiThreatBias");
    if (r) g_aiRadius = *(float*)((char*)player + r);
    if (v) g_aiVisual = *(float*)((char*)player + v);
    if (t) g_aiThreat = *(float*)((char*)player + t);
    LOG("player AI values: head radius %.2f, visual %.2f, threat %.2f", g_aiRadius, g_aiVisual, g_aiThreat);
}

static void BuildGhostAI(Il2CppObject* headTransform) {
    Il2CppObject* sys = AISystemNow();
    if (!sys) return;
    AIBuildV b = ((AIBuildV(*)(Il2CppObject*, const MethodInfo*))MethodPtr(S.mSpawn))(sys, S.mSpawn);
    AIShapeV shape = ((AIShapeV(*)(float, const MethodInfo*))MethodPtr(S.mSphere))(g_aiRadius, S.mSphere);
    b = ((AIBuildV(*)(AIBuildV*, AIShapeV, const MethodInfo*))MethodPtr(S.mWithShape))(&b, shape, S.mWithShape);
    b = ((AIBuildV(*)(AIBuildV*, int, const MethodInfo*))MethodPtr(S.mWithTeam))(&b, 0, S.mWithTeam);
    b = ((AIBuildV(*)(AIBuildV*, float, const MethodInfo*))MethodPtr(S.mWithVisual))(&b, g_aiVisual, S.mWithVisual);
    alignas(16) uint8_t armed[0x60] = {};  // ArmedComp, unarmed
    b = ((AIBuildV(*)(AIBuildV*, void*, const MethodInfo*))MethodPtr(S.mWithArmed))(&b, armed, S.mWithArmed);
    uint64_t target = 0;
    ((void (*)(uint64_t*, Il2CppObject*, const MethodInfo*))MethodPtr(S.mTargetCtor))(&target, headTransform,
                                                                                    S.mTargetCtor);
    b = ((AIBuildV(*)(AIBuildV*, uint64_t, const MethodInfo*))MethodPtr(S.mWithTarget))(&b, target, S.mWithTarget);
    b = ((AIBuildV(*)(AIBuildV*, float, const MethodInfo*))MethodPtr(S.mWithThreat))(&b, g_aiThreat, S.mWithThreat);
    g_ai.entity = b.a;
    g_ai.manager = b.b;
    g_ai.armedAt = 0;
    g_ai.system = sys;
    g_ai.target = headTransform;
    g_ai.alive = true;
    LOG("ghost is now an AI target (entity %08x:%08x)", (unsigned)(b.a & 0xffffffff), (unsigned)(b.a >> 32));
}

// Called every frame: keep the friend's ghost registered with this scene's AI
static void UpdateGhostAI(bool ghostVisible, Il2CppObject* headTransform) {
    if (!g_cfg.syncAI || !S.aiOk) return;
    Il2CppObject* sys = AISystemNow();
    if (g_ai.alive && (sys != g_ai.system || !ghostVisible || headTransform != g_ai.target)) {
        if (sys == g_ai.system) DestroyGhostAI();
        else g_ai.alive = false;  // the old AI world is gone with its scene
    }
    if (!ghostVisible || !Alive(headTransform) || !sys) return;
    if (!g_ai.alive) BuildGhostAI(headTransform);
    if (g_ai.alive)
        ((void (*)(Il2CppObject*, uint64_t, Il2CppObject*, const MethodInfo*))MethodPtr(S.mUpdateTransform))(
            sys, g_ai.entity, headTransform, S.mUpdateTransform);
    // 107: the friend's weapons, ten times a second
    double now = NowSec();
    if (!g_ai.alive || now - g_ai.armedAt < 0.1) return;
    g_ai.armedAt = now;
    alignas(16) uint8_t armed[0x60] = {};
    if (!GhostArms(armed, sizeof(armed))) return;
    AIBuildV b = {g_ai.entity, g_ai.manager};
    ((AIBuildV(*)(AIBuildV*, void*, const MethodInfo*))MethodPtr(S.mWithArmed))(&b, armed, S.mWithArmed);
}

// ==== enemies -- ====

// A wound drawn on an enemy (wounds.inc)
struct WoundOut {
    GcHandle of = 0;                          // whose (EnemyInfo::handle): its number can change
    uint32_t net = 0;                         // a friend's: the number it came with
    int8_t to = 0;                            // told again: to whom; 0 everybody
    uint8_t idx = 0, link = 255, linkB = 255; // which renderer; the body part each end is on (its linkIndex; 255: in the renderer's space)
    uint8_t kind = 0;                         // 0 other, 1 a shot, 2 blunt, 3 a blade
    bool line = false, mirror = false, byHand = false;  // mirror: the mod drew it, for something of the friend's
    bool through = false;                     // a bullet went in and out again: the game draws that as a line
    Vec3 world = {};                          // where it was made
    Vec3 a = {}, b = {}, bInA = {};           // both ends, each in its part's space; the second in the first's too
    float ra = 0, rb = 0, dmg = 0, deform = 0, charred = 0;
    double at = 0;
};
// What was done to it here and by the friend, for the log (fight.inc)
struct Fight {
    float took[3], theirs, other;  // yours: shots, blows, cuts
    int hits[3], none, heard;
    uint8_t kind;
    bool said, died, moves;
    int wasDown;
    double first, deadAt, atWhen;
    Vec3 at, v;
};
struct EnemyInfo {
    Il2CppObject* sosig;
    GcHandle handle;
    uint32_t netId;     // shared id (host's numbering); 0 = not matched yet
    uint32_t profHash;
    Vec3 spawnPos;
    float pendingDmg;
    bool hitNew;                 // ...a hit of yours is in it that nobody has heard of
    double lastTeleport;
    bool deadSent;
    bool despawns;               // 124: dead and about to take itself away (its body said so when last looked at)
    float sharedDmg;             // all shared damage so far (ours + friend's), for a rejoining friend
    uint64_t exploded, severed;  // link index bit masks (shared)
    bool based;                  // lastMustard is set
    float lastMustard;           // its health as of the last look
    double seen;                 // when it showed up here
    bool late;                   // came after the level had started
    uint32_t netWas;             // 22: its number before the last leader numbered them anew
    double netWasAt;
    bool resend;                 // joiner: the host's copy is new and doesn't know what happened to it yet
    Vec3 hostPos, hostVel;       // joiner: where the host has it
    float hostYaw;
    uint8_t hostFlags;
    double hostAt, farSince, lastNudge, lastFace, lastDown, lastHitSent;
    uintptr_t loco;              // 73, joiner: its locomotor as last seen (only ever compared, never used)...
    Vec3 steerVel;               // ...the speed DriveEnemies gave it...
    double steerAt;              // ...and when
    double dizzyOnSince, dizzyOffSince, dizzyLogAt;  // 73: the host's says dizzy / not dizzy since
    double upThereSince, upAt;   // 98: the host's is up again since; ours was got up then
    double stuckSince, pathCutAt;  // 73: it should move and doesn't since; its path was let go then (sosigs.inc)
    bool pathCut;                // ...host: it's to go back to where it was going once it isn't dizzy
    double hostSawAt;            // 107, joiner: the host's last saw a player
    uint64_t turnedTo;           // ...whom ours was last turned to
    double fellAt;               // 98, joiner: ours fell then; it lay at the last look; the host's was seen lying since; said so
    bool downHere, fellHeard, fellLogged;
    double bentSince;            // 112: a new one stands bent since then; said so
    bool bentSaid;
    double outUntil;  // 155: a copy your own dispenser presses out, as long as that takes
    int mends;                             // 155: how often in a row it was torn again soon after
    double apartSince, mendAt, apartLogAt;  // 98: parts that belong together are far apart since; put together again then
    uint8_t clothesLooks;        // 75: how often its clothes were looked at (WholeClothes)
    bool diedHere;               // seen dead before it was paired
    bool copy;                   // made here because only the friend's game had it
    double downLogAt, whoHitAt, neutralAt;  // 98: said that it finds no ground; its brain was last told who hit it, whom to distrust
    double hitMine, hitTheirs;   // when each of you last hurt it
    double copyShotAt;  // 60: the friend's harmless shot hit it here (its own splash showed)
    float trauma, stagger, stunEnd;  // 73: dizzy, staggered, stunned as last seen (Time.time for the stun's end)
    double stateSent;
    double diedAt;               // when it was seen dead
    bool fallen;                 // 167: a player's body, not one of the level's (corpse.inc): nobody announces, pairs or numbers it
    bool npc, gone;              // a character (a shopkeeper...); it was taken away, nobody saw it die
    double bodyAt;               // joiner: how the host's lies, and when that was heard
    uint8_t bodyHave;
    bool bodyMine;               // joiner: you touched it since it fell: it moves freely here
    double bleedUntil;           // the friend's says it bleeds: ours bleeds too, until then
    float bleedOwed;             // what ours lost to that bleeding, taken off the friend's next damage
    float bleedTold, bleedSent;  // 60: how fast it bled as the friend last said; the most you said in the last second, at bleedMostAt
    double bleedSentAt, bleedMostAt;  // the first: you last said anything
    Pose bodyPose[kBodyLinks];
    Vec3 bodyVel[kBodyLinks];    // joiner: how fast the host's parts move (from its last two), for leading
    double bodyMineAt, snapAt;   // joiner: your hand was last near it; it was last put where the host's lies
    double corpseLookAt, corpseMoveUntil;  // host: a dead one is looked at now and then, sent again while it moves
    Vec3 corpseLook;
    Vec3 partLook[kBodyLinks];   // 124: the same for each part, for one that was torn apart
    double corpseSentAt, offSince;  // ...a lying one's parts were last sent; ours lies elsewhere than the host's since
    int worn;                    // 110: how much it wore at the last look (sosigguns.inc), 1 more than that; 0: not looked
    bool haveSeed, noLoot, seedTold;  // 88: what it was made from (spawns.inc)
    int32_t seed;
    float spawnYaw;
    double pushTail;             // the rest of a blow that was told at once may still follow until then
    uint32_t hitSeen;            // the last hit its body remembered at the last look
    // pushes ("being pushed", below)
    Vec3 lastVel[kBodyLinks], jump[kBodyLinks];  // each part's speed at the last look; the last sudden change of it
    double jumpAt[kBodyLinks], velAt, pushAt, pushSent, pushedAt;
    uint8_t velHave;
    // held by a hand ("holding an enemy", below)
    double driveAt;              // its parts were last pulled to the host's (the pull goes by time, 97)
    uint32_t bodyMeets = ~0u;    // which players' bodies its parts were told to meet (handbody.inc); ~0: none yet
    double gripAt, gripMineAt, handNearAt;  // the friend's hold last heard; your own hold last seen
    double cutLogAt[kBodyLinks];
    uint8_t gripLinks;          // which parts the friend holds
    uint8_t cutLinks;           // ...with a blade in them
    uint8_t mineLinks;          // which parts your hands or blades hold
    uint8_t gripBy[kBodyLinks]; // which friend holds each (slot)
    uint8_t handledBy;
    uint8_t hostWho;            // the player it's after there (their number)
    Vec3 mineVel[kBodyLinks];   // 75: how fast each was moving as last sent
    Pose gripPose[kBodyLinks];  // where their hand has each
    double gripHeard[kBodyLinks];  // ...and when each was last heard
    double layAt, fellMineAt;      // 155: it lies (or is dead) since; your hit felled it then
    double leftAt;                 // ...joiner: it's the host's to lead again since; how far off it lay, and where (for the log)
    float leftGap;
    double offMeshAt;            // 155, joiner: it has nothing to walk on here since
    double bothAt, bothSince;    // 59, joiner: the host is at this fallen one too, last seen; since when both are...
    float bothGap, bothMost;     // ...and how far it lay from the host's then, and at most
    Vec3 leftPos;
    double handledSince;           // ...since; how far its parts were from theirs (for the log)
    float handledSum, handledWorst;
    int handledN;
    double farSaidSince;           // joiner: over 0.7 m from the host's since; the most; said so
    float farMost;
    bool farSaid;
    double handledAt;              // host: the friend is at this fallen one: where its parts are in their game, last heard
    uint8_t handled;
    Pose handledPose[kBodyLinks];
    Vec3 handledVel[kBodyLinks];
    uint32_t cutItem[kBodyLinks];  // 59: the friend's shared item whose blade is in that part (0: not known)...
    Pose cutRel[kBodyLinks];       // ...and where the part sits on it in their game
    Pose cutIs[kBodyLinks];        // ...and in ours: it glides to theirs (EaseRel)
    double cutIsAt[kBodyLinks];
    uint8_t cutType[kBodyLinks];   // ...and how it is in it (Cut.type + 1)
    bool wasDown, pushShot;
    int pushLink;
    Vec3 push;                   // yours, about to be sent
    // wounds (60, 90, wounds.inc)
    PartsHurt parts;
    Fight fight;
    double bladeAt, splashAt;    // a blade of yours was in it; the friend's hit last splashed on it
    double cutHeard[kBodyLinks];  // 60, 90: the friend's blade last cut that part...
    Vec3 cutSplash[kBodyLinks];   // ...and where on it that last splashed
    GcHandle rends;              // its wound renderers, looked up at rendsAt while it had lost rendsLost
    uint64_t rendsLost;
    double rendsAt;
    std::vector<WoundOut> wounds;  // all drawn on it here, for a friend whose copy is new
    // 123, joiner (sosigs.inc): a standing one is held as the host's is, in every physics step
    uintptr_t bodyIs;            // its body as last seen (only compared, never used)
    Stand stand;                 // where its core is told to be
    StandOwn own;                // 29: while it walks or stumbles its own game's sway, near there
    Pose ownWants, ownTold;      // ...where that game wanted the core, and what we wrote over it
    double ownLogAt;
    double noticeAt, noticeSince, noticeSaid;  // 34, host: looked last whether it has an armed friend in front of it; it has since; said so
    int8_t noticeWho;            // ...which friend; and what was done about it: 1 its distrust raised, 2 set on them
    uint8_t noticeDid;
    Vec3 ownWas;                 // ...how much it swayed, for the log
    float ownSum;
    int ownN;
    double standAt;              // DriveBody last said so, and how quickly the core and how much the rest comes along
    float standQuick, standHelp;
    Vec3 calmAt[2][2];           // its feet and head in the last two steps (how much it shakes, for the log)
    int calmSteps;
    float spun, spinYaw;         // 112: how far it has turned one way since spinAt
    double spinAt;
    bool spinSaid;
};
struct HostSpawn {
    uint32_t netId, profHash, levelKey;
    uint8_t from;  // whose game says so (slot)
    Vec3 pos;
    bool matched;
    // what the host told us about this enemy before we found it here
    float dmg;
    bool dead, gone;             // gone: taken away, not killed
    uint64_t exploded, severed;  // link index bit masks
    PartsHurt parts;             // only what's owed
    double since;
    int team;
    bool tried;                  // a copy was asked for already
    bool late;                   // came after the level had started: nothing of ours will match it
    bool npc;
};
static std::vector<EnemyInfo> g_enemies;
static std::vector<HostSpawn> g_hostSpawns;  // the other game's announcements
static uint32_t g_nextStrayId = 1;           // joiner: ids for enemies only its own game has
static float g_coreHeight = 0.9f;            // an enemy's middle above its feet
static int g_copiesMade = 0;                 // enemies made here because only the other game had them
static uint32_t g_enemyLevelKey = 0, g_nextNetId = 1;
static uint64_t g_levelSeedNow = 0;  // the loaded level's seed, 0 outside a level (run.inc)
static double g_lastEnemyFlush = 0, g_lastPosSend = 0, g_lastMatchLog = 0;
static Il2CppObject* g_aiManager = nullptr;
static uintptr_t g_aiManagerPin = 0;  // kept alive while cached: a freed one's address could hold something else
static uint32_t g_aiManagerScene = 0;
alignas(16) static uint8_t g_zeroDamage[0x200];  // an empty DamageSummary ("no attacker")

static uint32_t Fnv(const char* s) {
    uint32_t h = 2166136261u;
    for (; *s; s++) h = (h ^ (uint8_t)*s) * 16777619u;
    return h;
}

static Il2CppObject* SosigBodyOf(Il2CppObject* sosig) { return *(Il2CppObject**)((char*)sosig + S.offSosigBody); }

static bool BodyDead(Il2CppObject* body) {
    return ((bool (*)(Il2CppObject*, const MethodInfo*))MethodPtr(S.mBodyDead))(body, S.mBodyDead);
}

static bool EnemyCorePos(Il2CppObject* sosig, Vec3* out) {
    Il2CppObject* body = SosigBodyOf(sosig);
    if (!Alive(body)) return false;
    Il2CppObject* core = CallObj0(S.mCoreLink, body);
    if (!Alive(core)) return false;
    Il2CppObject* t = CallObj0(H.mCompTransform, core);
    if (!Alive(t)) return false;
    *out = GetPos(t);
    return true;
}

// The one enemy for which `is` holds
template <class F> static EnemyInfo* NextEnemy(size_t& next, F is) {
    const size_t n = g_enemies.size();
    if (next >= n) next = 0;
    for (size_t k = 0, i = next; k < n; k++, i = i + 1 < n ? i + 1 : 0)
        if (is(g_enemies[i])) {
            next = i + 1;
            return &g_enemies[i];
        }
    return nullptr;
}
static EnemyInfo* EnemyBySosig(Il2CppObject* sosig) {
    static size_t next = 0;
    return NextEnemy(next, [&](const EnemyInfo& e) { return e.sosig == sosig; });
}
static EnemyInfo* EnemyByNet(uint32_t id) {
    static size_t next = 0;
    return id ? NextEnemy(next, [&](const EnemyInfo& e) { return e.netId == id && Alive(e.sosig); }) : nullptr;
}

static void ReleaseOffRends(bool all);  // below
static void OnPageEvent(const Ev& e);   // grids.inc
static void OnTippyEvent(const Ev& e);  // levers.inc
static void OnAtmEvent(const Ev& e);    // levers.inc
static void OnAlarmBtnEvent(const Ev& e);
static void OnRackEvent(const Ev& e);  // partrack.inc
static void OnBoltEvent(const Ev& e);  // partbolt.inc
static void OnBurstEvent(const Ev& e);  // burst.inc
static void OnPropEvent(const Ev& e);  // props.inc
static void OnPartEnd(const Ev& e);  // partstate.inc
static void SetupReset();  // spawns.inc
static void ForgetProfiles();  // below
static void ForgetPushes();
static float g_handSpeed[2];                                                             // (wounds.inc) how fast your hands went just now
static void FightMine(EnemyInfo& e, Il2CppObject* body, float lost, bool fresh);  // fight.inc
static void FightTheirs(EnemyInfo& e, float amount);
static void FightSay(EnemyInfo& e, double now, bool ends);
static void FightMove(EnemyInfo& e, Il2CppObject* body, double now);
static void ResetEnemies(const char* why) {
    for (auto& e : g_enemies) FightSay(e, NowSec(), true);
    ReleaseOffRends(true);
    ForgetProfiles();
    ForgetPushes();
    for (auto& e : g_enemies) {
        if (e.handle) il2cpp_gchandle_free(e.handle);
        if (e.rends) il2cpp_gchandle_free(e.rends);
    }
    if (!g_enemies.empty()) LOG("enemy sync reset (%s), %d tracked", why, (int)g_enemies.size());
    g_enemies.clear();
    g_nextNetId = 1;
    g_copiesMade = 0;
    SetupReset();
}

static PerFriend<uint32_t> g_muteKeyOf;         // asked them how this level stands, waiting for the answer
#define g_muteKey g_muteKeyOf[g_who]
struct FreshWord { uint32_t early; double earlyAt, at; };  // early: said before this game was in that level; at: when g_freshOf came
static PerFriend<FreshWord> g_freshWordOf;
static PerFriend<uint32_t> g_freshOf;           // the level they numbered anew, before it counted here
static const uint32_t kStrayBit = 0x80000000u;
static uint32_t IdRange() { return FriendsIn() < 2 ? 0 : (uint32_t)MyNumber() << 28; }
static bool MyStray(uint32_t id) { return (id & kStrayBit) && (FriendsIn() < 2 || (id >> 28 & 7) == (uint32_t)MyNumber()); }

// Every enemy event carries the level it belongs to
static void QueueEnemyEvent(uint8_t type, uint32_t a, uint32_t b = 0, float f0 = 0, float f1 = 0, float f2 = 0) {
    if (QueueEvent(type, a, b, f0, f1, f2, 0))
        EditLast(type, [](Ev& o) { memcpy(&o.f[3], &g_enemyLevelKey, 4); });  // raw bits, never through float math
}
static bool SameLevel(const Ev& e) {
    uint32_t k;
    memcpy(&k, &e.f[3], 4);
    return k == g_enemyLevelKey;
}

static bool IsNpc(Il2CppObject* sosig) { return S.offIdentity && *(Il2CppObject**)((char*)sosig + S.offIdentity); }

// 88 (spawns.inc)
struct SosigSetup;
static void SetupOnTrack(EnemyInfo& e);
static void SendSetup(const EnemyInfo& e);
static SosigSetup* SetupFor(uint32_t netId);
static void ApplySetup(EnemyInfo& e, const SosigSetup& u);
static bool SetupSpawn(uint32_t netId, int32_t* seed, bool* noLoot, float* yaw);
static void SetupFrame();
static void AnnounceEnemy(const EnemyInfo& e) {
    if (!GroupSession()) return;
    SendSetup(e);
    QueueEnemyEvent(EV_SOSIG_SPAWN, e.netId, e.profHash, e.spawnPos.x, e.spawnPos.y, e.spawnPos.z);
    if (!S.offSosigTeam || !Alive(e.sosig)) return;
    const uint8_t team = (uint8_t)(*(int*)((char*)e.sosig + S.offSosigTeam) + 1), npc = IsNpc(e.sosig);
    EditLast(EV_SOSIG_SPAWN, [&](Ev& o) { o.pad[0] = team, o.pad[1] = e.late, o.pad[2] = npc; });
}

static bool EnemyIsDead(const EnemyInfo& e) {
    if (!Alive(e.sosig)) return true;
    Il2CppObject* body = SosigBodyOf(e.sosig);
    return !Alive(body) || BodyDead(body);
}

// Our event stream started over: the host tells the friend about every enemy again, so a friend whojoins mid-level catches up
static void RunOnNewPeer();  // run.inc
static void OnWorldEvent(const Ev& e);  // world.inc
static void OnTimeEvent(const Ev& e);   // weather.inc
static void OnGravityEvent(const Ev& e);
static void WorldFrame(uint32_t scene);
static void RunOnStreamRestart();

static void TellEnemies(bool details);
static void TakeWeenies(bool anew);  // weenies.inc
static void OnStreamRestart(bool newPeer) {
    if (newPeer) RunOnNewPeer();
    RunOnStreamRestart();
    if (!S.enemyOk) return;
    if (g_muteKey) QueueEnemyEvent(EV_LEVEL, LV_ASK);  // the question may have been lost
    TellEnemies(newPeer);
    WeeniesOnStreamRestart();
}

static void QueueWoundHistory(const EnemyInfo& e);  // wounds.inc
// What happened to an enemy so far, for a game that doesn't know
static bool PartsOn();                       // 97, below
static void TellParts(EnemyInfo& e, bool whole);
static void TellState(EnemyInfo& e) {
    // sharedDmg has what's in pendingDmg already
    static const bool once = !TEST_SWITCH("TELLONCE_OFF");
    if (once) e.pendingDmg = 0;
    if (!(e.deadSent || EnemyIsDead(e)) && e.sharedDmg > 0) QueueEnemyEvent(EV_SOSIG_DMG, e.netId, 0, e.sharedDmg);
    for (uint32_t i = 0; i < 64; i++) {
        if (e.exploded >> i & 1) QueueEnemyEvent(EV_SOSIG_LINK, e.netId, i | (1u << 8));
        else if (e.severed >> i & 1) QueueEnemyEvent(EV_SOSIG_LINK, e.netId, i | (2u << 8));
    }
    if (e.deadSent || EnemyIsDead(e)) QueueEnemyEvent(e.gone ? EV_SOSIG_GONE : EV_SOSIG_DIE, e.netId, 0);
    TellParts(e, true);
    QueueWoundHistory(e);
}

static void SosigArmsAgain(const EnemyInfo& e, bool details);  // sosigguns.inc (S1)
// A Sosig that isn't there any more isn't a dead one
static bool KeepersOn() {
    static const bool off = TEST_SWITCH("KEEPERS_OFF");
    return !off;
}
static void TellEnemies(bool details) {
    int n = 0, dead = 0;
    const bool lead = Leads();
    for (auto& e : g_enemies) {
        e.seedTold = false;
        if (e.fallen) continue;
        if (!e.netId || (!lead && !MyStray(e.netId))) continue;  // whoever doesn't lead here: only its own
        if (KeepersOn() && !Alive(e.sosig) && !e.deadSent && !e.diedAt) continue;  // gone with its scene, or about to be told: WatchEnemies
        AnnounceEnemy(e);
        SosigArmsAgain(e, details);
        n++;
        bool isDead = e.deadSent || EnemyIsDead(e);
        if (details) TellState(e);
        else if (isDead) QueueEnemyEvent(e.gone ? EV_SOSIG_GONE : EV_SOSIG_DIE, e.netId, 0);
        dead += isDead;
    }
    if (n) LOG("re-announced %d enemies (%d dead) to your friend", n, dead);
}

// ==== entering a level ====
static void ForgetSpawns(uint32_t key, int from = 0) {  // 0: everybody's
    for (size_t i = g_hostSpawns.size(); i-- > 0;)
        if (g_hostSpawns[i].levelKey == key && (!from || g_hostSpawns[i].from == from)) g_hostSpawns.erase(g_hostSpawns.begin() + i);
    ForgetHostWeenies(key, from);
}
static int g_ledBy = -1;  // who led here at the last look (0: you)
static void EnterLevel() {
    g_ledBy = Leads() ? 0 : LeadSlot();
    if (!GroupSession()) return;
    if (Leads()) {
        ForgetSpawns(g_enemyLevelKey);
        for (int s = 1; s < kMaxPlayers; s++) g_muteKeyOf[s] = 0;
        QueueEnemyEvent(EV_LEVEL, LV_FRESH);
    } else {
        ForgetSpawns(g_enemyLevelKey);
        for (int s = 1; s < kMaxPlayers; s++) g_muteKeyOf[s] = g_evOf[s].peerSession ? g_enemyLevelKey : 0;
        QueueEnemyEvent(EV_LEVEL, LV_ASK);
        if (g_ledBy > 0) g_freshWordOf[g_ledBy].early = 0;  // they've just been asked
    }
}
// They numbered the enemies here anew: ours are paired again
static void PairAgain(bool news) {
    int n = 0;
    for (auto& en : g_enemies) {
        if (!en.netId || en.fallen) continue;
        en.netWas = en.netId, en.netWasAt = NowSec();
        en.netId = 0;
        en.resend = news;
        n++;
    }
    if (n) LOG("%s came into this level; pairing %d enemies again", FromHost() ? "the host" : "whoever leads here now", n);
    ReleaseWeenies("the host came into this level; pairing them again", true);
}
// More than two: whoever leads can leave, or somebody with a lower number come
static void LeadFrame() {
    if (FriendsIn() < 2) {
        g_ledBy = IsHost() ? 0 : g_who;
        return;
    }
    const int lead = Leads() ? 0 : LeadSlot();
    static const bool early = !TEST_SWITCH("FRESHEARLY_OFF");
    // 155: somebody took themselves for the leader for a moment, and it never counted: their numbers may not count later either
    for (int s = 1; early && s < kMaxPlayers; s++) {
        if (s == lead || !g_freshOf[s] || g_freshOf[s] != g_enemyLevelKey || NowSec() - g_freshWordOf[s].at < 3.0) continue;
        g_freshOf[s] = 0;
        for (size_t i = g_hostSpawns.size(); i-- > 0;)
            if (g_hostSpawns[i].levelKey == g_enemyLevelKey && g_hostSpawns[i].from == s && !(g_hostSpawns[i].netId & kStrayBit)) g_hostSpawns.erase(g_hostSpawns.begin() + i);
    }
    if (lead && g_enemyLevelKey && g_freshOf[lead] == g_enemyLevelKey) {
        g_freshOf[lead] = 0;
        Who w(lead);
        PairAgain(true);
    }
    if (lead == g_ledBy) return;
    const int was = g_ledBy;
    g_ledBy = lead;
    // 155: all came into the level at once
    static const bool twice = !TEST_SWITCH("LEADTWICE_OFF");
    if (early && lead && was >= 0 && (twice || !was) && g_enemyLevelKey && g_freshWordOf[lead].early == g_enemyLevelKey && NowSec() - g_freshWordOf[lead].earlyAt < 5.0) {
        g_freshWordOf[lead].early = 0;
        Who w(lead);
        PairAgain(true);
        ForgetSpawns(g_enemyLevelKey, lead);
        g_muteKeyOf[lead] = g_evOf[lead].peerSession ? g_enemyLevelKey : 0;
        To to(lead);
        QueueEnemyEvent(EV_LEVEL, LV_ASK);
        LOG("%s was in this level first: their numbers for the enemies count (155)", FromHost() ? "the host" : "whoever leads here");
        return;
    }
    if (lead || was < 0 || !g_enemyLevelKey) return;
    for (int s = 1; s < kMaxPlayers; s++) g_muteKeyOf[s] = 0;
    bool all = true;
    for (auto& e : g_enemies) all = all && (e.netId || EnemyIsDead(e));
    LOG("you lead here now: the enemies follow your game (%d, %s)", (int)g_enemies.size(), all ? "with the numbers they have" : "numbered anew");
    if (all) return TakeWeenies(false);
    ForgetSpawns(g_enemyLevelKey);
    for (auto& e : g_enemies) if (!e.fallen) e.netId = IdRange() | g_nextNetId++, e.resend = false, e.hostAt = e.bodyAt = 0;
    QueueEnemyEvent(EV_LEVEL, LV_FRESH, 1);
    TellEnemies(false);
    TakeWeenies(true);
}
static void OnLevelEvent(const Ev& e) {
    uint32_t key;
    memcpy(&key, &e.f[3], 4);
    if (e.a == LV_ASK && e.b == 1) {  // 18: only the Weenies: they've heard of none
        To to(g_who);
        if (key == g_enemyLevelKey && Leads()) TellWeeniesAnew();
        return;
    }
    const bool two = FriendsIn() < 2;
    if (two ? IsHost() : e.a == LV_ASK) {
        if (e.a != LV_ASK) return;
        bool here = key == g_enemyLevelKey;
        To to(g_who);
        QueueEnemyEvent(EV_LEVEL, LV_STATE);
        EditLast(EV_LEVEL, [&](Ev& o) { memcpy(&o.f[3], &key, 4); });
        if (here) TellEnemies(true), TellWeenies();
        return;
    }
    if (e.a == LV_STATE) {
        if (key == g_muteKey) g_muteKey = 0;
        return;
    }
    if (e.a != LV_FRESH) return;
    ForgetSpawns(key, two ? 0 : g_who);
    if (key != g_enemyLevelKey) {
        g_freshWordOf[g_who].early = key, g_freshWordOf[g_who].earlyAt = NowSec();  // this game may be on its way there: LeadFrame
        return;
    }
    if (!FromLead()) {  // they don't count here, or not yet: LeadFrame
        g_freshOf[g_who] = key, g_freshWordOf[g_who].at = NowSec();
        return;
    }
    g_muteKey = 0;  // everything from here on is about the new numbers
    PairAgain(!e.b);
}

// A different friend's game is on the other end: their enemy numbering is new
static void NetOnPeerInstance(bool first);  // netitems.inc

static void OnPeerInstance(bool first) {
    NetOnPeerInstance(first);
    g_muteKey = g_freshOf[g_who] = 0;
    if (FriendsIn() > 1 && !FromHost() && !LeadIsHere()) return;  // another guest: not whose numbers count here
    g_hostSpawns.clear();
    if (Leads()) return;
    for (auto& e : g_enemies) if (!e.fallen) e.netId = 0;
    ReleaseWeenies("the host's game is new");
    if (!first) LOG("host's game restarted; re-matching enemies");
}

static bool g_levelLeaving = false;  // a scene change is under way
static double g_levelSettled = 0;  // when this level (or scene) was up and running, 0 = not yet

// Start tracking an enemy of this game
static EnemyInfo& TrackEnemy(Il2CppObject* s) {
    EnemyInfo e = {};
    e.sosig = s;
    e.handle = il2cpp_gchandle_new(s, false);
    e.seen = NowSec();
    e.late = g_levelSettled > 0 && e.seen - g_levelSettled > 3.0;
    char pn[96] = "";
    ObjName(*(Il2CppObject**)((char*)s + S.offSosigProfile), pn, sizeof(pn));
    e.profHash = Fnv(pn);
    Vec3 feet = GetPos(CallObj0(H.mCompTransform, s));
    if (!EnemyCorePos(s, &e.spawnPos)) e.spawnPos = feet;
    else if (e.spawnPos.y - feet.y > 0.3f && e.spawnPos.y - feet.y < 2.f) g_coreHeight = e.spawnPos.y - feet.y;
    e.npc = IsNpc(s);
    SetupOnTrack(e);
    g_enemies.push_back(e);
    return g_enemies.back();
}

// Track new enemies; the host numbers and announces them, the joiner matches them
static void ScanEnemies(uint32_t scene) {
    uint32_t key = scene * 31u + (uint32_t)g_levelSeedNow;
    if (key != g_enemyLevelKey) {
        ResetEnemies("new level or scene");
        g_enemyLevelKey = key;
        g_levelSettled = 0;
        EnterLevel();
    }
    // while a scene loads, the old one's enemies are still there
    if (g_levelLeaving) return;
    static double lastLook = -1e9;
    static int looks = 0;
    if (g_aiManagerScene != scene || !Alive(g_aiManager)) {
        if (g_aiManagerScene != scene) lastLook = -1e9, looks = 0;
        g_aiManagerScene = scene;
        Il2CppObject* was = g_aiManager;
        g_aiManager = SingletonOf(S.AIManager);
        // Searching the scene takes milliseconds
        if (!g_aiManager && NowSec() - lastLook > (looks < 4 ? 2.0 : 20.0)) {
            looks++;
            lastLook = NowSec();
            g_aiManager = FirstObjectOf(S.AIManager);
        }
        if (g_aiManager != was) {
            if (g_aiManagerPin) il2cpp_gchandle_free(g_aiManagerPin);
            g_aiManagerPin = g_aiManager ? il2cpp_gchandle_new(g_aiManager, false) : 0;
        }
    }
    if (!g_aiManager) return;
    Il2CppObject* list = *(Il2CppObject**)((char*)g_aiManager + S.offMgrSosigs);
    if (!list) return;
    void* items = *(void**)((char*)list + 0x10);  // List<T>._items
    int size = *(int*)((char*)list + 0x18);       // List<T>._size
    if (!items || size <= 0) return;
    if ((uint32_t)size > il2cpp_array_length(items)) return;
    for (int i = 0; i < size; i++) {
        Il2CppObject* s = (Il2CppObject*)ArrayAt(items, (uint32_t)i);
        if (!Alive(s) || EnemyBySosig(s)) continue;
        EnemyInfo& e = TrackEnemy(s);
        if (Leads()) {
            e.netId = IdRange() | g_nextNetId++;
            AnnounceEnemy(e);
        }
    }
}

static void ApplyDamage(EnemyInfo* en, float amount, float bleed = 0);
static void ApplyDeath(EnemyInfo* en);
static void ApplyGone(EnemyInfo* en);
static bool LinkSpace(Il2CppObject* link, Vec3* p, bool toWorld);  // wounds.inc
static uint32_t HitKind(const EnemyInfo& e, Vec3 at);  // wounds.inc
static void WatchStates(EnemyInfo& e, Il2CppObject* body, double now);  // 73, below
static bool NoteHits(EnemyInfo& e, Il2CppObject* body);  // below
static void ApplyLink(EnemyInfo* en, uint32_t idx, uint32_t kind);
static bool PlayEventAt(Il2CppObject* comp, const uint8_t* guid, const char* what);  // fx.inc

// Joiner: pair host announcements with our own enemies (same type, nearest spawn point)
static void CatchUp(EnemyInfo* en, const HostSpawn& hs);
// Does what they told of this one count here?
static bool SpawnCounts(const HostSpawn& hs, int lead) {
    return hs.levelKey == g_enemyLevelKey && (FriendsIn() < 2 || (hs.netId & kStrayBit) || hs.from == lead);
}
// What happened to each here, for a leader who has just come: from one of those who were here
static bool TellsNewLead() {
    bool lower = false;
    const int lead = g_who;
    EachFriend([&] { lower |= g_who != lead && FriendHere() && !MineCounts(); });
    return !lower;
}
// So all of its parts burst at once
static bool PieceOn(const char* off);  // partner.inc
static bool PairsWith(const EnemyInfo& e, const HostSpawn& hs) {
    if (!e.late || !PieceOn("PAIRLATE_OFF")) return true;
    return !hs.dead && !hs.gone && !hs.exploded && !hs.severed && fabs(e.seen - hs.since) < 20;
}
static void MatchEnemies() {
    if (Leads()) return;
    const int lead = LeadSlot();
    // One that's gone without dying went with its scene: the host's enemy is free again for the one that's really here
    for (size_t i = g_enemies.size(); i-- > 0;) {
        EnemyInfo& e = g_enemies[i];
        if (!e.netId || Alive(e.sosig) || e.deadSent || e.diedAt) continue;
        for (auto& hs : g_hostSpawns)
            if (hs.netId == e.netId && hs.levelKey == g_enemyLevelKey) hs.matched = hs.tried = false;
        static int logs = 0;
        if (LogMore(logs, 5)) LOG("an enemy paired with the host's went away with its scene; pairing again");
        if (e.handle) il2cpp_gchandle_free(e.handle);
        if (e.rends) il2cpp_gchandle_free(e.rends);
        g_enemies.erase(g_enemies.begin() + (long)i);
    }
    int pending = 0;
    static const bool goneToo = TEST_SWITCH("PAIRGONE_OFF");
    for (auto& hs : g_hostSpawns) {
        if (hs.matched || !SpawnCounts(hs, lead)) continue;
        EnemyInfo* best = nullptr;
        float bestD = 9.0f;  // within 3 m
        for (auto& e : g_enemies) {
            if (e.netId || e.profHash != hs.profHash || !PairsWith(e, hs)) continue;
            // one that vanished from here before it was paired: paired now, the host was told that it's gone, and lost its own
            if (!goneToo && !Alive(e.sosig) && !e.diedHere) continue;
            float dx = e.spawnPos.x - hs.pos.x, dy = e.spawnPos.y - hs.pos.y, dz = e.spawnPos.z - hs.pos.z;
            float d = dx * dx + dy * dy + dz * dz;
            int32_t seed;  // made from the same seed: it's that one, whichever stands nearest
            if (e.haveSeed && SetupSpawn(hs.netId, &seed, nullptr, nullptr) && seed == e.seed) d = d < 100.f ? d - 100.f : d;
            if (d < bestD) {
                bestD = d;
                best = &e;
            }
        }
        if (best) {
            best->netId = hs.netId;
            hs.matched = true;
            if (best->resend) {
                Who w(lead);
                To to(FriendsIn() < 2 ? 0 : lead);
                if (TellsNewLead()) TellState(*best);
            }
            best->resend = false;
            CatchUp(best, hs);
        } else {
            pending++;
        }
    }
    double now = NowSec();
    if (now - g_lastMatchLog > 15) {
        g_lastMatchLog = now;
        int matched = 0, mine = 0;
        for (auto& e : g_enemies) {
            mine++;
            matched += e.netId != 0;
        }
        if (mine || pending)
            LOG("enemies: %d here, %d matched with the host's, %d of the host's not found here yet", mine, matched,
                pending);
    }
}

// What happened to an enemy in the other game before we had it here
static void CatchUp(EnemyInfo* en, const HostSpawn& hs) {
    if (hs.dmg > 0) ApplyDamage(en, hs.dmg);
    for (uint32_t i = 0; i < 64; i++) {
        if (hs.exploded >> i & 1) ApplyLink(en, i, 1);
        if (hs.severed >> i & 1) ApplyLink(en, i, 2);
    }
    if (hs.dead) ApplyDeath(en);
    else if (hs.gone) ApplyGone(en);
    const PartsHurt& p = hs.parts;
    for (int i = 0; i < kBodyLinks; i++) {
        en->parts.owed[i] += p.owed[i], en->parts.owedCut[i] += p.owedCut[i];
        if (p.owedAt >> i & 1) en->parts.owedAt |= 1 << i, en->parts.owedLeft[i] = p.owedLeft[i], en->parts.owedDeep[i] = p.owedDeep[i];
    }
}

// How fast an enemy bleeds in this game (0: not, or not known)
static float BleedRateOf(const EnemyInfo& e) {
    Il2CppObject* body = S.offBleedRate && Alive(e.sosig) ? SosigBodyOf(e.sosig) : nullptr;
    float r = Alive(body) ? *(float*)((char*)body + S.offBleedRate) : 0;
    return isfinite(r) && r > 0 && r < 1000 ? r : 0;
}

static void BleedSaid(EnemyInfo& e, float bleed, double now) {  // BleedCounts, below
    if (bleed >= e.bleedSent || now - e.bleedMostAt > 1.0) e.bleedSent = bleed, e.bleedMostAt = now;
    e.bleedSentAt = now;
}

// Damage made in this game is added up per enemy and sent ten times a second (bleeding); a hit at once
static void FlushEnemyEvents() {
    double now = NowSec();
    const bool all = now - g_lastEnemyFlush >= 0.1;
    if (all) g_lastEnemyFlush = now;
    for (auto& e : g_enemies) {
        if (!all && !(e.hitNew && e.netId && QuickOn())) continue;
        e.hitNew = false;
        if (e.pendingDmg > 0 && e.netId) {
            float bleeds = BleedRateOf(e);
            BleedSaid(e, bleeds, now);
            QueueEnemyEvent(EV_SOSIG_DMG, e.netId, 0, e.pendingDmg, bleeds);
        }
        if (e.netId || Leads()) e.pendingDmg = 0;  // whoever doesn't lead keeps it until matched
        if (e.netId) TellParts(e, false);
    }
}

// The local player's AI entity: Player.GetDamageSource stamps it on every hit the player makes
static uint64_t g_myEntity = 0;

static size_t g_offPlayerEntity = 0;

// ==== where enemies are, where they look and who they're after: the host's say ====

static Il2CppObject* RefAt(Il2CppObject* o, size_t off) { return o && off ? *(Il2CppObject**)((char*)o + off) : nullptr; }

// What carries an enemy through the level; its body hangs on to it
static Il2CppObject* EnemyFeet(Il2CppObject* sosig, Il2CppObject** nav) {
    Il2CppObject* loco = S.moveOk ? RefAt(sosig, S.offLocomotor) : nullptr;
    Il2CppObject* agent = Alive(loco) ? RefAt(loco, S.offNav) : nullptr;
    if (nav) *nav = Alive(agent) ? agent : nullptr;
    Il2CppObject* t = CallObj0(H.mCompTransform, Alive(agent) ? agent : sosig);
    return Alive(t) ? t : nullptr;
}
static int BodyState(Il2CppObject* body) { return S.offBodyState ? *(int*)((char*)body + S.offBodyState) : 0; }
static float YawOf(const Pose& p) {
    float fx = 2 * (p.qx * p.qz + p.qw * p.qy), fz = 1 - 2 * (p.qx * p.qx + p.qy * p.qy);
    return atan2f(fx, fz) * 57.29578f;
}

static bool Dizzy(Il2CppObject* body);  // 73, below
static void DizzyFollow(struct EnemyInfo& e, Il2CppObject* body, double now);
// The one here that counts is after whom? -1: nobody, 0: you, else a friend's slot
static int AfterWhom(const EnemyInfo& e) {
    if (!(e.hostFlags & (PF_THREAT_HOST | PF_THREAT_JOINER))) return -1;
    const int n = e.hostFlags & PF_THREAT_HOST ? 0 : e.hostWho ? e.hostWho : MyNumber();
    return n == MyNumber() ? 0 : SlotOf(n);
}
static uint64_t PlayerEntity(int slot) { return slot < 0 ? 0 : !slot ? g_myEntity : g_aiOf[slot].alive ? g_aiOf[slot].entity : 0; }
static Vec3 PlayerHead(int slot) {
    if (slot <= 0) return g_myHeadPos;
    Who w(slot);
    return {g_remote.head.px, g_remote.head.py, g_remote.head.pz};
}
static uint8_t EnemyFlags(Il2CppObject* sosig, Il2CppObject* body, uint8_t* after = nullptr) {
    uint8_t f = BodyState(body) == 1 ? PF_DOWN : 0;
    if (S.offBodyPose) {
        int p = *(int*)((char*)body + S.offBodyPose);  // EBodyPose: standing, crouching, prone
        f |= p == 1 ? PF_CROUCH : p == 2 ? PF_PRONE : 0;
    }
    Il2CppObject* loco = S.moveOk ? RefAt(sosig, S.offLocomotor) : nullptr;
    if (Alive(loco) && S.offOnLink && *(bool*)((char*)loco + S.offOnLink)) f |= PF_LINK;
    if (Dizzy(body)) f |= PF_DIZZY;
    Il2CppObject* brain = RefAt(sosig, S.offBrain);
    if (Alive(brain) && S.offThreat) {
        uint64_t who;
        memcpy(&who, (char*)brain + S.offThreat, 8);
        const int slot = EntitySlot(who), n = who && who == g_myEntity ? MyNumber() : slot ? NumberOf(slot) : -1;
        if (n >= 0) f |= n ? PF_THREAT_JOINER : PF_THREAT_HOST;
        if (after) *after = n > 0 ? (uint8_t)n : 0;
        if (f & (PF_THREAT_HOST | PF_THREAT_JOINER) && S.offSees && *(bool*)((char*)brain + S.offThreat + S.offSees)) f |= PF_SEES;
    }
    return f;
}

static Il2CppObject* BodyLink(Il2CppObject* body, uint32_t idx);  // below
static bool EnemyCorePos(Il2CppObject* sosig, Vec3* out);
// Within 20 m of the host or the friend: its parts are worth sending
static bool NearAPlayer(Il2CppObject* sosig) {
    Vec3 p;
    if (!EnemyCorePos(sosig, &p)) return false;
    auto in = [&](float x, float y, float z) { x -= p.x, y -= p.y, z -= p.z; return x * x + y * y + z * z < 20.f * 20.f; };
    return in(g_myHeadPos.x, g_myHeadPos.y, g_myHeadPos.z) || NearestHead2(p) < 20.f * 20.f;
}
static Il2CppObject* VrbBody(Il2CppObject* vrb);                  // netitems.inc
static bool ReadBody(Il2CppObject* body, uint32_t id, BodyEntry* out) {
    *out = {};
    out->id = id;
    Vec3 base = {0, 0, 0};
    for (uint32_t i = 0; i < kBodyLinks; i++) {
        Il2CppObject* l = BodyLink(body, i);
        Il2CppObject* tr = UAlive(l) ? CallObj0(H.mCompTransform, l) : nullptr;
        if (!Alive(tr)) continue;
        Pose p = ReadPose(tr);
        if (!SaneF(p.px) || !SaneF(p.py) || !SaneF(p.pz)) continue;
        if (!out->have) base = {p.px, p.py, p.pz}, out->at[0] = base.x, out->at[1] = base.y, out->at[2] = base.z;
        float d[3] = {p.px - base.x, p.py - base.y, p.pz - base.z};
        if (fabsf(d[0]) > 30 || fabsf(d[1]) > 30 || fabsf(d[2]) > 30) continue;
        for (int k = 0; k < 3; k++) out->pos[i][k] = (int16_t)(d[k] * 1000);
        const float q[4] = {p.qx, p.qy, p.qz, p.qw};
        for (int k = 0; k < 4; k++) out->rot[i][k] = (int16_t)(fmaxf(-1.f, fminf(1.f, q[k])) * 32767);
        out->have |= 1 << i;
    }
    return out->have != 0;
}
static void OnBodyPacket(const char* buf, size_t n) {
    if (!g_cfg.syncEnemies || n < offsetof(BodyPacket, e) || !FromLead() || LeadGone()) return;
    BodyPacket p;
    memcpy(&p, buf, n < sizeof(p) ? n : sizeof(p));
    if (p.levelKey != g_enemyLevelKey || p.count > kBodyMax || offsetof(BodyPacket, e) + p.count * sizeof(BodyEntry) > n) return;
    for (int i = 0; i < p.count; i++) {
        const BodyEntry& b = p.e[i];
        EnemyInfo* e = EnemyByNet(b.id);
        if (!e || !SaneF(b.at[0]) || !SaneF(b.at[1]) || !SaneF(b.at[2])) continue;
        double now = NowSec(), dt = now - e->bodyAt;
        for (int k = 0; k < kBodyLinks; k++) {
            Vec3 was = {e->bodyPose[k].px, e->bodyPose[k].py, e->bodyPose[k].pz};
            Vec3 is = {b.at[0] + b.pos[k][0] / 1000.f, b.at[1] + b.pos[k][1] / 1000.f, b.at[2] + b.pos[k][2] / 1000.f};
            Vec3 v = {0, 0, 0};
            if ((e->bodyHave & b.have) >> k & 1 && dt > 0.02 && dt < 0.4) {
                v = {(float)((is.x - was.x) / dt), (float)((is.y - was.y) / dt), (float)((is.z - was.z) / dt)};
                float sp2 = v.x * v.x + v.y * v.y + v.z * v.z;
                if (!(sp2 < 40.f * 40.f)) v = {0, 0, 0};  // put somewhere else, not flying
                v = {(v.x + e->bodyVel[k].x) / 2, (v.y + e->bodyVel[k].y) / 2, (v.z + e->bodyVel[k].z) / 2};  // packets come unevenly
            }
            e->bodyVel[k] = v;
        }
        for (int k = 0; k < kBodyLinks; k++)
            e->bodyPose[k] = {b.at[0] + b.pos[k][0] / 1000.f, b.at[1] + b.pos[k][1] / 1000.f, b.at[2] + b.pos[k][2] / 1000.f,
                              b.rot[k][0] / 32767.f, b.rot[k][1] / 32767.f, b.rot[k][2] / 32767.f, b.rot[k][3] / 32767.f};
        e->bodyHave = b.have;
        e->bodyAt = NowSec();
    }
}
// Joiner: a body that fell is pulled to how the host's lies, by its parts' speed
static bool HandFull(int h);  // fx.inc
static bool GetUpTimerOff();  // sosigs.inc
static void HeldDown(EnemyInfo& e, Il2CppObject* body, double now);
static bool TossOff();
static void BendWatch(EnemyInfo& e, Il2CppObject* body, double now);
static bool PartsAgree(EnemyInfo& e, Il2CppObject* body, bool standing, double now);  // 98: stretched ones
static bool HoldStretches(Il2CppObject* body, uint32_t part);
static bool StandOn();  // 123, sosigs.inc
static void LeanMend(Il2CppObject* body);
static void SpinWatch(EnemyInfo& e, Il2CppObject* body, double now);
static void KeepTogether(EnemyInfo& e, Il2CppObject* body, double now);
static void PlacePart(EnemyInfo& e, Il2CppObject* body, uint32_t i, Vec3 pos, Quat rot, Vec3 v);
static bool WholeClothes(Il2CppObject* body);
static void FellHere(EnemyInfo& e, Il2CppObject* body, bool downHere, bool downThere, bool held, double now);
static bool GettingUp(EnemyInfo& e, Il2CppObject* body, double now) {
    static const bool off = TEST_SWITCH("GETUP_OFF");
    if (off || !S.offRecoverTick || now - e.hostAt > 0.5 || BodyDead(body)) return false;
    bool downHere = BodyState(body) == 1, downThere = e.hostFlags & PF_DOWN;
    float& tick = *(float*)((char*)body + S.offRecoverTick);
    if (!downThere) e.upThereSince = e.upThereSince ? e.upThereSince : now;
    else e.upThereSince = 0;
    bool held = now - e.gripMineAt < 0.5 || now - e.gripAt < 0.5;
    FellHere(e, body, downHere, downThere, held, now);
    if (downHere && downThere && !e.bodyMine && tick < 0.3f) tick = 0.3f;  // not before the host's
    if (downHere && !downThere && now - e.upThereSince > 0.15 && !held && now - e.upAt > 1.0) {
        e.upAt = now;
        tick = 0;  // the game tries at once
        // ...but only once its lying timer has run out: SosigBody.BodyUpdate doesn't try before that
        float left = S.offLying ? *(float*)((char*)body + S.offLying) : 0;
        if (!GetUpTimerOff()) *(float*)((char*)body + S.offLying) = -1.f;
        static int logs = 0;
        if (LogMore(logs, 10)) LOG("an enemy gets up here as the host's did (98: by its own clock it would have lain %.1f s more)", left > 0 ? left : 0.f);
    }
    bool rising = S.offRecovering && *(bool*)((char*)body + S.offRecovering);
    // the game says so as soon as it tries, before it has found ground to stand on
    static const bool lying = TEST_SWITCH("RISINGDOWN_OFF");
    if (rising && downHere && !lying) {
        rising = false;
        static int logs = 0;
        if (!downThere && !held && now - e.upThereSince >= 2.0 && now - e.downLogAt > 5 && LogMore(logs, 10)) {
            e.downLogAt = now;
            LOG("98: an enemy (%08x) finds no ground to get up on here: pulled to where the host's is", e.netId);
        }
    }
    // the game moves it now: not pulled meanwhile; one that doesn't get up within 2 s is pulled again
    return rising || (downHere && !downThere && !held && now - e.upThereSince < 2.0);
}
static bool TornOff();  // 124, below
static bool BladeEven();  // 29, below
// 155, "Sosig positions are a little strange"
static bool LyingPushOff() {
    static const bool off = TEST_SWITCH("LYINGPUSH_OFF");
    return off;
}
static bool YourFallOff() {
    static const bool off = TEST_SWITCH("YOURFALL_OFF");
    return off;
}
static double g_swungAt[2] = {-1e9, -1e9};  // each hand of yours last went faster than 1 m/s past your head (walking isn't a swing; PushFrame)
static float Dist2(const Vec3& a, const Vec3& b);  // shareditems.inc
static bool PartPos(Il2CppObject* body, uint32_t i, Vec3* at);
static float LiesOff(const EnemyInfo& e, Il2CppObject* body);  // sosigs.inc: its part furthest from the host's
// One leads at a time
static bool LeadAtIt(EnemyInfo& e, double now) {
    static const bool off = TEST_SWITCH("BOTHLEAD_OFF");
    if (off || Leads()) return false;
    const int lead = LeadSlot();
    if (lead <= 0) return false;
    bool at = false;
    for (int i = 0; i < kBodyLinks && now - e.gripAt < 0.25; i++) at |= (e.gripLinks >> i & 1) && (!e.gripBy[i] || e.gripBy[i] == lead);
    Who w(lead);
    for (int i = 0; i < kBodyLinks && !at; i++) {  // their hands beside it as it lies in their game: ours may be somewhere else by now
        const Pose& p = e.bodyPose[i];
        if (e.bodyHave >> i & 1) for (const Pose* h : {&g_remote.left, &g_remote.right}) at |= Dist2({p.px, p.py, p.pz}, {h->px, h->py, h->pz}) < 0.35f * 0.35f;
    }
    if (at) e.bothAt = now;
    return now - e.bothAt < 0.5;
}
static void BothNote(EnemyInfo& e, Il2CppObject* body, bool both, double now) {
    static int logs = 0;
    if (both) {
        const float gap = LiesOff(e, body);
        if (!e.bothSince) e.bothSince = now, e.bothGap = e.bothMost = gap;
        e.bothMost = fmaxf(e.bothMost, gap);
    } else if (e.bothSince && now - e.bothAt > 0.5) {
        if (now - e.bothSince > 1.0 && LogMore(logs, 20)) LOG("59: you and the host were both at a fallen enemy (%08x) for %.1f s, the host's led: %.2f m from the host's at first, %.2f at most, %.2f now", e.netId, now - e.bothSince, e.bothGap, e.bothMost, LiesOff(e, body));
        e.bothSince = 0;
    }
}
static void LeftNote(EnemyInfo& e, Il2CppObject* body, double now);
static void DriveBody(EnemyInfo& e, Il2CppObject* body, double now, bool standing = false) {
    e.standAt = 0;
    if (standing) e.bodyIs = (uintptr_t)body;
    else LeftNote(e, body, now);
    // felled by you just now, or shot again as it lies: yours, also while the word of the host's is missing
    const bool felled = !standing && !YourFallOff() && now - e.gripAt > 0.3 && (now - e.fellMineAt < 1.0 || now - e.pushSent < 0.4);
    if (felled) e.bodyMineAt = now;
    if (now - e.bodyAt > 0.3 || !S.offLinkVrb || !H.mRbLinVel || !H.mRbAngVel) return;
    if (GettingUp(e, body, now)) return;
    // 97: a standing one you fight
    static const bool soft = !TEST_SWITCH("MELEEPULL_OFF"), gentle = soft && !TEST_SWITCH("FIGHTPULL_OFF");
    float ease = 1, rate = 1e9f;  // rate: how quickly, a second, its own speed gives way to the pull
    float dt = (float)(now - e.driveAt);
    if (!(dt > 0.001f)) dt = 0.001f;
    if (dt > 0.03f) dt = 0.03f;
    e.driveAt = now;
    if (standing) {
        if (now - e.gripMineAt < 0.5 || now - e.gripAt < 0.5) return;  // held: the hand says where
        // just pushed (here, or the friend's push repeated here): let it fly; the host's pose follows
        double own = now - e.pushSent, since = now - e.pushedAt;
        for (uint32_t i = 0; i < kBodyLinks; i++) own = fmin(own, now - e.jumpAt[i]);
        const double wait = soft ? 0.15 : 0.4;
        if (e.pushAt || since < wait || own < (gentle ? 0.4 : wait)) {
            if (StandOn()) e.standAt = now, e.standQuick = e.standHelp = 0;  // 123: its core stays where it was told to be
            return;
        }
        since = fmin(since, own);
        if (gentle) {
            if (own < 1.0) rate = 4.f + 60.f * (float)(own - 0.4);
            else if (since < 0.4) rate = 20.f;
        } else if (soft && since < 0.4) ease = 0.1f + 0.9f * (float)((since - 0.15) / 0.25);
        const float reach[2] = {gentle && HandFull(0) ? 1.0f : 0.35f, gentle && HandFull(1) ? 1.0f : 0.35f};
        for (uint32_t i = 0; i < kBodyLinks; i++) {
            Il2CppObject* l = BodyLink(body, i);
            Il2CppObject* tr = UAlive(l) ? CallObj0(H.mCompTransform, l) : nullptr;
            if (!Alive(tr)) continue;
            Vec3 p = GetPos(tr);
            for (int k = 0; k < 2; k++) {
                const Vec3& h = g_myHandPos[k];
                if ((p.x - h.x) * (p.x - h.x) + (p.y - h.y) * (p.y - h.y) + (p.z - h.z) * (p.z - h.z) < reach[k] * reach[k]) e.handNearAt = now;
            }
        }
        if (StandOn()) {  // 123: how much; it's done in every physics step (StandHold)
            if (!PartsAgree(e, body, true, now)) return;
            const bool close = now - e.handNearAt < 0.4;
            e.standAt = now;
            e.standQuick = close || own < 1.0 || since < 0.4 ? kStandGentle : kStandQuick;
            e.standHelp = fminf(close ? 0.25f : 1.f, own < 1.0 ? (float)(own - 0.4) / 0.6f : since < 0.4 ? 0.5f : 1.f);
            return;
        }
        if (now - e.handNearAt < 0.4) {
            if (!soft) return;
            if (gentle) rate = fminf(rate, 5.f);
            else ease = fminf(ease, 0.35f);
        }
        if (rate < 1e8f) ease = 1 - expf(-dt * rate);
    }
    // a pull that gives way slowly must also be a weaker one, or it swings past the place and back
    float gain = fminf(8.f, rate * 0.5f);
    // your hand at a fallen one: not pulled meanwhile, it's yours to punch or grab; the push or the hold goes to the host's game
    static const bool latch = TEST_SWITCH("BODYTOUCH_OFF");
    bool near = felled;
    // 155: swung at; not in the first second of a fall that's the host's
    const bool swing = !YourFallOff() && !standing && e.layAt && now - e.layAt > 1.0 && now - e.gripAt > 0.3;
    float reach[2] = {0, 0};
    for (int h = 0; h < 2 && swing; h++)
        if (now - g_swungAt[h] < 0.1) reach[h] = HandFull(h) ? 1.3f * 1.3f : 0.4f * 0.4f;
    for (uint32_t i = 0; i < kBodyLinks && !standing && !(latch && e.bodyMine); i++) {
        Il2CppObject* l = BodyLink(body, i);
        Il2CppObject* tr = UAlive(l) ? CallObj0(H.mCompTransform, l) : nullptr;
        if (!Alive(tr)) continue;
        Vec3 p = GetPos(tr);
        for (int h = 0; h < 2; h++) near |= Dist2(p, g_myHandPos[h]) < fmaxf(reach[h], 0.35f * 0.35f);
    }
    // BLADEEVEN_OFF
    near |= !standing && BladeEven() && e.mineLinks && now - e.gripMineAt < 0.25;
    const bool both = !standing && !latch && (near || now - e.bodyMineAt < 0.5) && now - e.pushSent > 0.15 && LeadAtIt(e, now);
    if (!standing) BothNote(e, body, both, now);
    if (both) rate = 6.f, gain = 3.f, ease = 1 - expf(-dt * rate);
    if (latch) e.bodyMine |= near;
    else {
        if (near) e.bodyMineAt = now;
        const bool was = e.bodyMine;
        e.bodyMine = !standing && !both && now - e.bodyMineAt < 0.5;
        if (was && !e.bodyMine && !standing) {
            Vec3 at;
            e.leftAt = PartPos(body, 0, &at) ? now : 0, e.leftGap = LiesOff(e, body), e.leftPos = at;
        }
    }
    if (e.bodyMine) return;
    // 98: just thrown by you: the host's pose still has it in your hand, it was pulled back there out of its flight
    if (!standing && !TossOff() && !e.mineLinks && now - e.gripMineAt < 0.4) return;
    if (!PartsAgree(e, body, standing, now)) return;
    // far from the host's and lying still there, or more than 5 m off
    static const bool snapOff = TEST_SWITCH("BODYSNAP_OFF");
    if (!standing && !snapOff && now - e.snapAt > 1.0 && (TossOff() || now - e.gripMineAt > 1.0)) {
        float worst = 0, fast = 0;
        for (uint32_t i = 0; i < kBodyLinks; i++) {
            Il2CppObject* l = e.bodyHave & (1 << i) ? BodyLink(body, i) : nullptr;
            Il2CppObject* tr = UAlive(l) ? CallObj0(H.mCompTransform, l) : nullptr;
            if (!Alive(tr)) continue;
            Vec3 p = GetPos(tr);
            const Pose& w = e.bodyPose[i];
            float d2 = (w.px - p.x) * (w.px - p.x) + (w.py - p.y) * (w.py - p.y) + (w.pz - p.z) * (w.pz - p.z);
            const Vec3& v = e.bodyVel[i];
            worst = fmaxf(worst, d2), fast = fmaxf(fast, v.x * v.x + v.y * v.y + v.z * v.z);
        }
        // 124: a dead one's part that can't be pulled to its place, behind something here: after 2.5 s it's put there
        const bool stuck = !TornOff() && BodyDead(body) && worst > 0.25f * 0.25f && fast < 0.3f * 0.3f;
        if (!stuck) e.offSince = 0;
        else if (!e.offSince) e.offSince = now;
        if (worst > 25.f || (worst > 1.5f * 1.5f && fast < 1.f) || (stuck && now - e.offSince > 2.5)) {
            e.offSince = 0;
            for (uint32_t i = 0; i < kBodyLinks; i++) {
                Il2CppObject* l = e.bodyHave & (1 << i) ? BodyLink(body, i) : nullptr;
                Il2CppObject* tr = UAlive(l) ? CallObj0(H.mCompTransform, l) : nullptr;
                if (!Alive(tr)) continue;
                const Pose& w = e.bodyPose[i];
                PlacePart(e, body, i, {w.px, w.py, w.pz}, {w.qx, w.qy, w.qz, w.qw}, e.bodyVel[i]);
            }
            e.snapAt = now;
            static int logs = 0;
            if (LogMore(logs, 20)) LOG("a fallen enemy lay %.1f m from the host's: put where the host's lies", sqrtf(worst));
            return;
        }
    }
    static const bool lead = !TEST_SWITCH("BODYLEAD_OFF");
    static const bool follow = !TEST_SWITCH("BLADEFOLLOW_OFF");
    // 98: all of them or none: looked at first (n < kBodyLinks), then pulled
    static const bool some = TEST_SWITCH("PARTSTAY_OFF");
    for (uint32_t n = some ? kBodyLinks : 0; n < 2 * kBodyLinks; n++) {
        const uint32_t i = n % kBodyLinks;
        // 59: a part a hand or blade holds isn't also pulled to the host's place: two pulls would fight
        if (follow && (((e.gripLinks >> i & 1) && now - e.gripAt < 0.25) || ((e.mineLinks >> i & 1) && now - e.gripMineAt < 0.5))) continue;
        Il2CppObject* l = e.bodyHave & (1 << i) ? BodyLink(body, i) : nullptr;
        Il2CppObject* tr = UAlive(l) ? CallObj0(H.mCompTransform, l) : nullptr;
        Il2CppObject* rb = Alive(tr) ? VrbBody(RefAt(l, S.offLinkVrb)) : nullptr;
        if (!UAlive(rb)) continue;
        Pose at = ReadPose(tr), want = e.bodyPose[i];
        Vec3 ahead = {0, 0, 0};
        if (standing && now - e.hostAt < 0.5) {
            float lead = (float)fmin(now - e.bodyAt, 0.25);
            ahead = e.hostVel;
            want.px += ahead.x * lead, want.py += ahead.y * lead, want.pz += ahead.z * lead;
        } else if (!standing && lead) {
            // a fallen or flying one
            float t = (float)fmin(now - e.bodyAt + 0.05, 0.25);
            ahead = e.bodyVel[i];
            want.px += ahead.x * t, want.py += ahead.y * t, want.pz += ahead.z * t;
        }
        Vec3 d = {want.px - at.px, want.py - at.py, want.pz - at.pz};
        float d2 = d.x * d.x + d.y * d.y + d.z * d.z;
        if (!(d2 <= 25.f)) return;  // somewhere else altogether
        if (n < kBodyLinks || d2 < 0.0009f) continue;
        float f = gain, sp = sqrtf(d2) * f;
        if (sp > 8.f) f *= 8.f / sp;
        Vec3 v = {d.x * f + ahead.x, d.y * f + ahead.y, d.z * f + ahead.z};
        if (ease < 1 && H.mRbGetLin) {
            Vec3 is = ((Vec3(*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mRbGetLin))(rb, H.mRbGetLin);
            v = {is.x + (v.x - is.x) * ease, is.y + (v.y - is.y) * ease, is.z + (v.z - is.z) * ease};
        }
        ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(H.mRbLinVel))(rb, v, H.mRbLinVel);
        e.lastVel[i] = v;  // our doing, nobody's push
        // the turn that's missing: want * inverse(at); twice its vector part is about the angle
        float x = -at.qx, y = -at.qy, z = -at.qz, w = at.qw;
        float rx = want.qw * x + want.qx * w + want.qy * z - want.qz * y, ry = want.qw * y - want.qx * z + want.qy * w + want.qz * x,
              rz = want.qw * z + want.qx * y - want.qy * x + want.qz * w, rw = want.qw * w - want.qx * x - want.qy * y - want.qz * z;
        float k = (rw < 0 ? -16.f : 16.f) * ease;
        Vec3 turn = {rx * k, ry * k, rz * k};
        if (gentle && ease < 1 && H.mRbGetAng) {  // its own spin stays, as its own speed does
            Vec3 is = ((Vec3(*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mRbGetAng))(rb, H.mRbGetAng);
            float full = rw < 0 ? -2.f * gain : 2.f * gain;
            turn = {is.x + (rx * full - is.x) * ease, is.y + (ry * full - is.y) * ease, is.z + (rz * full - is.z) * ease};
        }
        ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(H.mRbAngVel))(rb, turn, H.mRbAngVel);
    }
}

// Host: a dead one's parts are sent for 8 s after it died
static bool TornOff() {
    static const bool off = TEST_SWITCH("TORNPARTS_OFF");
    return off;
}
static bool CorpseMoving(EnemyInfo& e, Il2CppObject* body, double now) {
    static const bool off = TEST_SWITCH("CORPSE_OFF");
    if (off) return false;
    if (now - e.gripAt < 0.3 || now - e.gripMineAt < 0.3) e.corpseMoveUntil = now + 2;
    if (now - e.corpseLookAt >= 0.5) {
        e.corpseLookAt = now;
        Il2CppObject* l = BodyLink(body, 0);
        Il2CppObject* tr = UAlive(l) ? CallObj0(H.mCompTransform, l) : nullptr;
        if (Alive(tr)) {
            Vec3 p = GetPos(tr), w = e.corpseLook;
            if ((p.x - w.x) * (p.x - w.x) + (p.y - w.y) * (p.y - w.y) + (p.z - w.z) * (p.z - w.z) > 0.05f * 0.05f && now - e.diedAt >= 8.0) {
                if (now >= e.corpseMoveUntil) {
                    static int logs = 0;
                    if (LogMore(logs, 10)) LOG("a dead enemy moves again (thrown, pushed or blown): its parts go to your friend again");
                }
                e.corpseMoveUntil = now + 2;
            }
            e.corpseLook = p;
        }
        for (uint32_t i = 1; i < kBodyLinks && e.severed && !TornOff(); i++) {
            Il2CppObject* li = BodyLink(body, i);
            Il2CppObject* ti = UAlive(li) ? CallObj0(H.mCompTransform, li) : nullptr;
            if (!Alive(ti)) continue;
            Vec3 p = GetPos(ti), w = e.partLook[i];
            if ((p.x - w.x) * (p.x - w.x) + (p.y - w.y) * (p.y - w.y) + (p.z - w.z) * (p.z - w.z) > 0.05f * 0.05f && now - e.diedAt >= 8.0) {
                static int logs = 0;
                if (now >= e.corpseMoveUntil && LogMore(logs, 20)) LOG("124: part %u of a torn enemy (%08x) moves by itself: where it goes is told to your friend", i, e.netId);
                e.corpseMoveUntil = now + 2;
            }
            e.partLook[i] = p;
        }
    }
    if (now < e.corpseMoveUntil) return true;
    if (TornOff() || now - e.corpseSentAt < 1.0) return false;
    e.corpseSentAt = now;
    return true;
}
static void SendEnemyPositions() {
    if (g_sock < 0 || !g_havePeer || !Leads()) return;
    double now = NowSec();
    if (now - g_lastPosSend < 0.05) return;
    g_lastPosSend = now;
    static int turn = 0;
    turn++;
    auto close = [&](const Pose& p) {  // near one of you: twice as often
        auto d = [&](float qx, float qy, float qz) { float x = p.px - qx, y = p.py - qy, z = p.pz - qz; return x * x + y * y + z * z < 20.f * 20.f; };
        return d(g_myHeadPos.x, g_myHeadPos.y, g_myHeadPos.z) || NearestHead2({p.px, p.py, p.pz}) < 20.f * 20.f;
    };
    BodyPacket b = {};
    memcpy(b.magic, kBodyMagic, 4);
    b.levelKey = g_enemyLevelKey;
    auto flushB = [&]() {
        if (b.count) SendHere(&b, offsetof(BodyPacket, e) + b.count * sizeof(BodyEntry));
        b.count = 0;
    };
    PosPacket p = {};
    memcpy(p.magic, kPosMagic, 4);
    p.levelKey = g_enemyLevelKey;
    auto flush = [&]() {
        if (p.count)
            SendHere(&p, offsetof(PosPacket, e) + p.count * sizeof(PosEntry));
        p.count = 0;
    };
    for (auto& e : g_enemies) {
        if (!Alive(e.sosig) || !e.netId) continue;
        Il2CppObject* body = SosigBodyOf(e.sosig);
        if (!Alive(body)) continue;
        bool dead = BodyDead(body);
        if (!dead) e.diedAt = 0;
        else if (!e.diedAt) e.diedAt = now;
        BodyEntry be;
        // how its four parts are: while it falls and lies, and while it stands near one of you
        bool parts = dead ? now - e.diedAt < 8.0 || CorpseMoving(e, body, now) : BodyState(body) == 1 || (g_cfg.syncLimbs && NearAPlayer(e.sosig));
        if (parts && ReadBody(body, e.netId, &be)) {
            b.e[b.count++] = be;
            if (b.count == kBodyMax) flushB();
        }
        if (dead) continue;
        HeldDown(e, body, now);
        Il2CppObject* nav = nullptr;
        Il2CppObject* t = EnemyFeet(e.sosig, &nav);
        if (!t) continue;
        Pose at = ReadPose(t);
        if (!SaneF(at.px) || !SaneF(at.py) || !SaneF(at.pz)) continue;
        if (turn % 2 && !close(at)) continue;
        Vec3 v = {0, 0, 0};  // 73: its real speed, not a guess from two places at the other end
        if (nav && S.mGetVel && Alive(nav)) v = ((Vec3(*)(Il2CppObject*, const MethodInfo*))MethodPtr(S.mGetVel))(nav, S.mGetVel);
        auto cm = [](float x) { return (int16_t)(SaneF(x) ? fmaxf(-300.f, fminf(300.f, x)) * 100 : 0); };
        uint8_t after = 0;
        const uint8_t flags = EnemyFlags(e.sosig, body, &after);
        p.e[p.count++] = {e.netId, at.px, at.py, at.pz, (int16_t)(YawOf(at) * 100), flags, after, cm(v.x), cm(v.z)};
        if (p.count == 48) flush();
    }
    flush();
    flushB();
}

static void OnPosPacket(const char* buf, size_t n) {
    if (!g_cfg.syncEnemies || n < offsetof(PosPacket, e) || !FromLead() || LeadGone()) return;  // 37: their game's last seconds here
    PosPacket p;
    memcpy(&p, buf, n < sizeof(p) ? n : sizeof(p));
    if (p.levelKey != g_enemyLevelKey || p.count > 48 || offsetof(PosPacket, e) + p.count * sizeof(PosEntry) > n) return;
    double now = NowSec();
    for (int i = 0; i < p.count; i++) {
        const PosEntry& q = p.e[i];
        EnemyInfo* e = EnemyByNet(q.id);
        if (!e || !SaneF(q.x) || !SaneF(q.y) || !SaneF(q.z)) continue;
        double dt = now - e->hostAt;
        Vec3 v = {0, 0, 0};
        if (e->hostAt > 0 && dt > 0.03 && dt < 0.6) {
            v = {(float)((q.x - e->hostPos.x) / dt), (float)((q.y - e->hostPos.y) / dt), (float)((q.z - e->hostPos.z) / dt)};
            if (v.x * v.x + v.y * v.y + v.z * v.z > 100) v = {0, 0, 0};  // it was put somewhere else
            v = {(v.x + e->hostVel.x) / 2, (v.y + e->hostVel.y) / 2, (v.z + e->hostVel.z) / 2};
        }
        if (e->hostAt > 0 && dt <= 0.03) v = e->hostVel;  // two packets at once
        static const bool guess = TEST_SWITCH("ENEMYVEL_OFF");
        if (!guess) v.x = q.vx / 100.f, v.z = q.vz / 100.f;  // 73: the host's own; a dizzy one's stumble too
        e->hostPos = {q.x, q.y, q.z};
        e->hostVel = v;
        e->hostYaw = q.yaw / 100.0f;
        e->hostFlags = q.flags, e->hostWho = q.who;
        if (q.flags & PF_SEES) e->hostSawAt = now;
        e->hostAt = now;
    }
}

// Let an enemy know of something at a place: it looks there or goes and sees for itself
static void AlertEnemy(EnemyInfo* e, Vec3 at) {
    double now = NowSec();
    Il2CppObject* brain = RefAt(e->sosig, S.offBrain);
    if (now - e->lastNudge < 1.0 || !S.mHeard || !Alive(brain) || !S.offMemory) return;
    e->lastNudge = now;
    Il2CppObject* mem = RefAt(brain, S.offMemory);
    float loud = 1.0f;
    int kind = 0;  // a shot
    void* a[3] = {&loud, &at, &kind};
    if (mem) SafeInvoke(S.mHeard, mem, a, "alerting an enemy");
}
static bool ThreatFresh(Il2CppObject* brain);  // sosigs.inc
static void KnowsWhoHit(EnemyInfo& e, Vec3 at, float strength);
static void NeutralToo(EnemyInfo& e, double now);
static void DisarmStunned(Il2CppObject* sosig);
static bool HasThreat(Il2CppObject* sosig) {
    Il2CppObject* brain = RefAt(sosig, S.offBrain);
    uint64_t who = 0;
    if (Alive(brain) && S.offThreat) memcpy(&who, (char*)brain + S.offThreat, 8);
    return who != 0 && ThreatFresh(brain);
}

// ==== holding an enemy ====
struct GripEntry {
    uint32_t id;
    uint8_t link, pad[3];  // pad[0]: 1 a blade is in it, 2 `item` and `r…` say whose and where, 4 let go: `v`
    float px, py, pz, qx, qy, qz, qw;
    uint32_t item;                       // the shared item whose blade it is
    float rx, ry, rz, rqx, rqy, rqz, rqw;  // the part's pose on that item
    float vx, vy, vz;                    // 75: how fast the part flew when the hand let go of it
};
struct GripPacket {
    char magic[4];
    uint32_t levelKey;
    uint8_t count, pad[3];
    GripEntry e[8];
};
static_assert(sizeof(GripPacket) <= kNetMaxPlain, "a grip packet fits");
static struct {
    bool tried, ok;
    size_t offInter;
    const MethodInfo *mRoot, *mHeld;
} GR;
static void ResolveGrips() {
    GR.tried = true;
    Il2CppClass* I = FindClass("Footlong", "Interactable");
    GR.offInter = S.SosigLink ? FieldOff(S.SosigLink, "_interactable") : 0;
    GR.mRoot = I ? FindMethod(I, "get_Root", 0) : nullptr;
    GR.mHeld = I ? FindMethod(I, "get_IsBeingHeld", 0) : nullptr;
    GR.ok = GR.offInter && GR.mRoot && GR.mHeld && S.offLinkVrb && H.mRbLinVel && H.mRbAngVel;
    LOG("holding enemies: %s", GR.ok ? "shared (each part a hand holds)" : "not shared (something wasn't found)");
}
// Filled 30 times a second by `CutFrame` (shareditems.inc) from the blades of what's in your hands
static std::vector<Il2CppObject*> g_cutBodies;
// 59: for each of those, the shared item of yours the blade belongs to, 0 if none, and its pose
struct CutItem {
    uint32_t item;
    Pose pose;
    uint8_t type = 0;  // Cut.type + 1: a stab or a slice
};
static std::vector<CutItem> g_cutItems;
static bool LinkCut(Il2CppObject* link, uint32_t* item = nullptr, Pose* itemPose = nullptr, uint8_t* type = nullptr) {
    Il2CppObject* v = S.offLinkVrb ? RefAt(link, S.offLinkVrb) : nullptr;
    for (size_t i = 0; i < g_cutBodies.size(); i++)
        if (v && g_cutBodies[i] == v) {
            if (item) *item = i < g_cutItems.size() ? g_cutItems[i].item : 0;
            if (itemPose && i < g_cutItems.size()) *itemPose = g_cutItems[i].pose;
            if (type && i < g_cutItems.size()) *type = g_cutItems[i].type;
            return true;
        }
    return false;
}
static bool BladeHold(uint32_t item, const Pose& rel, Pose* want);  // shareditems.inc
// 59: a blade of yours that nobody holds any more and that's still in a part: it rides on that part
static std::vector<std::pair<Il2CppObject*, CutItem>> g_rideBodies;  // filled by CutFrame
struct BladeRide { uint32_t item, enemy; uint8_t link; Pose rel; double at; uint8_t type; };  // the friend's; rel: the part as the knife sees it
static std::vector<BladeRide> g_rides;
static const double kRideHold = 0.5;
static BladeRide* RideOf(uint32_t item) {
    for (auto& r : g_rides)
        if (r.item == item && NowSec() - r.at < kRideHold) return &r;
    return nullptr;
}
static void NoteRide(uint32_t item, uint32_t enemy, uint8_t link, const Pose& rel, uint8_t type = 0) {
    double now = NowSec();
    for (size_t i = 0; i < g_rides.size();)
        if (now - g_rides[i].at > 5.0) g_rides.erase(g_rides.begin() + i);
        else i++;
    for (auto& r : g_rides)
        if (r.item == item) {
            // in two parts at once: the one it was in first carries it
            if ((r.enemy != enemy || r.link != link) && now - r.at < kRideHold) return;
            r = {item, enemy, link, rel, now, type};
            return;
        }
    if (g_rides.size() >= 64) return;
    g_rides.push_back({item, enemy, link, rel, now, type});
    static int logs = 0;
    if (LogMore(logs, 20)) LOG("your friend left a blade in an enemy (part %d): it stays in that part here too", link);
}
static Pose PoseMul(const Pose& a, const Pose& b);
static Pose PoseRel(const Pose& a, const Pose& b);
static void CutFrame(double now);  // shareditems.inc
static void FriendBladesFrame(double now);
static bool LinkHeld(Il2CppObject* link) {
    Il2CppObject* in = RefAt(link, GR.offInter);
    if (!UAlive(in)) return false;
    Il2CppObject* root = ((Il2CppObject * (*)(Il2CppObject*, const MethodInfo*))MethodPtr(GR.mRoot))(in, GR.mRoot);
    return UAlive(root) && ((bool (*)(Il2CppObject*, const MethodInfo*))MethodPtr(GR.mHeld))(root, GR.mHeld);
}
// 75: a part (and the Sosig on it) thrown in the friend's game: as fast here
static void ThrowLink(EnemyInfo& e, const GripEntry& g) {
    static const bool off = TEST_SWITCH("THROW_OFF");
    Vec3 v = {g.vx, g.vy, g.vz};
    float sp2 = v.x * v.x + v.y * v.y + v.z * v.z;
    if (off || !SaneF(v.x) || !SaneF(v.y) || !SaneF(v.z) || sp2 < 1.f || !Alive(e.sosig) || !H.mRbLinVel) return;
    if (sp2 > 30.f * 30.f) v = {v.x * 30 / sqrtf(sp2), v.y * 30 / sqrtf(sp2), v.z * 30 / sqrtf(sp2)};
    Il2CppObject* body = SosigBodyOf(e.sosig);
    Il2CppObject* l = Alive(body) ? BodyLink(body, g.link) : nullptr;
    Il2CppObject* rb = UAlive(l) ? VrbBody(RefAt(l, S.offLinkVrb)) : nullptr;
    if (!UAlive(rb)) return;
    ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(H.mRbLinVel))(rb, v, H.mRbLinVel);
    e.lastVel[g.link] = v;  // our doing, nobody's push
    static int logs = 0;
    if (LogMore(logs, 20)) LOG("your friend threw an enemy (part %d, %.1f m/s): it flies here too", g.link, sqrtf(v.x * v.x + v.y * v.y + v.z * v.z));
}
static void OnGripPacket(const char* buf, size_t n) {
    if (!g_cfg.syncEnemies || n < offsetof(GripPacket, e)) return;
    GripPacket p;
    memcpy(&p, buf, n < sizeof(p) ? n : sizeof(p));
    if (p.levelKey != g_enemyLevelKey || p.count > 8 || offsetof(GripPacket, e) + p.count * sizeof(GripEntry) > n) return;
    double now = NowSec();
    // A packet says all they hold
    static const bool linkOff = TEST_SWITCH("GRIPLINK_OFF");
    if (!linkOff && p.count < 8)
        for (auto& e : g_enemies) {
            if (!e.netId || !e.gripLinks) continue;
            uint8_t still = 0;
            bool named = false;
            for (int i = 0; i < p.count; i++)
                if (p.e[i].id == e.netId && p.e[i].link < kBodyLinks && !(p.e[i].pad[0] & 24)) named = true, still |= (uint8_t)(1 << p.e[i].link);
            uint8_t theirs = 0;
            for (int i = 0; i < kBodyLinks; i++) theirs |= (uint8_t)((!e.gripBy[i] || e.gripBy[i] == g_who) << i);
            const uint8_t free = named ? e.gripLinks & theirs & ~still : 0;
            if (!free) continue;
            e.gripLinks &= ~free, e.cutLinks &= ~free;
            static int logs = 0;
            if (LogMore(logs, 20)) LOG("your friend holds an enemy by fewer parts now (%d free): they aren't pulled any more", __builtin_popcount(free));
        }
    for (int i = 0; i < p.count; i++) {
        const GripEntry& g = p.e[i];
        EnemyInfo* e = EnemyByNet(g.id);
        if (!e || g.link >= kBodyLinks || !SaneF(g.px) || !SaneF(g.py) || !SaneF(g.pz)) continue;
        Pose held = {g.px, g.py, g.pz, g.qx, g.qy, g.qz, g.qw}, in = {g.rx, g.ry, g.rz, g.rqx, g.rqy, g.rqz, g.rqw};
        const bool sane = SanePose(&held), inSane = SanePose(&in);
        if (WireOff()) held = {g.px, g.py, g.pz, g.qx, g.qy, g.qz, g.qw}, in = {g.rx, g.ry, g.rz, g.rqx, g.rqy, g.rqz, g.rqw};
        else if (!sane) continue;
        if (g.pad[0] & 8) {  // 59: a blade left in it, held by nobody
            if (g.item && n >= offsetof(GripPacket, e) + (i + 1) * sizeof(GripEntry) && SaneF(g.rx) && SaneF(g.ry) && SaneF(g.rz) &&
                g.rx * g.rx + g.ry * g.ry + g.rz * g.rz < 4.f)
                if (inSane || WireOff()) NoteRide(g.item, g.id, g.link, in, g.pad[1]);
            continue;
        }
        if (g.pad[0] & 16) {
            if (!SaneF(g.vx) || !SaneF(g.vy) || !SaneF(g.vz) || g.vx * g.vx + g.vy * g.vy + g.vz * g.vz > 40.f * 40.f) continue;
            if (now - e->handledAt > 0.25) e->handled = 0;
            else if (e->handled && e->handledBy != g_who && FriendIn(e->handledBy)) continue;  // two at one: whoever was first
            e->handled |= (uint8_t)(1 << g.link), e->handledAt = now, e->handledBy = (uint8_t)g_who;
            e->handledPose[g.link] = held, e->handledVel[g.link] = {g.vx, g.vy, g.vz};
            continue;
        }
        // one part in two friends' hands: the lower number's
        const uint8_t by = e->gripBy[g.link];
        if ((e->gripLinks >> g.link & 1) && by && by != g_who && now - e->gripHeard[g.link] < 0.25 && !TheirsBefore(by)) continue;
        if (g.pad[0] & 4) {  // 75: let go, flying: it flies here too, as fast
            e->gripLinks &= (uint8_t)~(1 << g.link), e->cutLinks &= (uint8_t)~(1 << g.link);
            ThrowLink(*e, g);
            continue;
        }
        if (now - e->gripAt > 0.25) {  // a new hold
            e->gripLinks = 0, e->cutLinks = 0;
            for (auto& x : e->cutItem) x = 0;
        }
        if (!e->gripLinks) {
            static int logs = 0;
            if (LogMore(logs, 20)) LOG("your friend grabbed an enemy (part %d)", g.link);
        }
        e->gripLinks |= (uint8_t)(1 << g.link), e->gripBy[g.link] = (uint8_t)g_who;
        if (g.pad[0] & 1) e->cutLinks |= (uint8_t)(1 << g.link);
        e->gripPose[g.link] = held, e->gripHeard[g.link] = now;
        bool rel = (g.pad[0] & 3) == 3 && g.item && (inSane || WireOff()) && n >= offsetof(GripPacket, e) + (i + 1) * sizeof(GripEntry) && SaneF(g.rx) && SaneF(g.ry) &&
                   SaneF(g.rz) && g.rx * g.rx + g.ry * g.ry + g.rz * g.rz < 4.f;  // a bayonet is over a metre from a long rifle's middle
        e->cutItem[g.link] = rel ? g.item : 0;
        if (rel) e->cutRel[g.link] = in, e->cutType[g.link] = g.pad[1];
        e->gripAt = now;
    }
}
// 29: a blade sliding through a Sosig evenly
static bool BladeEven() {
    static const bool off = TEST_SWITCH("BLADEEVEN_OFF");
    return !off;
}
static Pose EaseRel(const Pose& is, const Pose& to, float dt) {
    const float k = 1.f - expf(-dt * 14.f), s = is.qx * to.qx + is.qy * to.qy + is.qz * to.qz + is.qw * to.qw < 0 ? -1.f : 1.f;
    Pose r = {is.px + (to.px - is.px) * k, is.py + (to.py - is.py) * k, is.pz + (to.pz - is.pz) * k,
              is.qx + (to.qx * s - is.qx) * k, is.qy + (to.qy * s - is.qy) * k, is.qz + (to.qz * s - is.qz) * k, is.qw + (to.qw * s - is.qw) * k};
    const float l = sqrtf(r.qx * r.qx + r.qy * r.qy + r.qz * r.qz + r.qw * r.qw);
    if (!(l > 0.1f)) return to;
    r.qx /= l, r.qy /= l, r.qz /= l, r.qw /= l;
    return r;
}
static float g_gripStep = 0.011f;  // how long the last frame was, for PullLink
// Pull a part to where the friend's hand has it. firm
static void PullLink(EnemyInfo& e, Il2CppObject* l, const Pose& want, bool firm = false, Vec3 as = {0, 0, 0}) {
    Il2CppObject* tr = UAlive(l) ? CallObj0(H.mCompTransform, l) : nullptr;
    Il2CppObject* rb = Alive(tr) ? VrbBody(RefAt(l, S.offLinkVrb)) : nullptr;
    if (!UAlive(rb)) return;
    Pose at = ReadPose(tr);
    Vec3 d = {want.px - at.px, want.py - at.py, want.pz - at.pz};
    float d2 = d.x * d.x + d.y * d.y + d.z * d.z;
    if (!(d2 <= 25.f)) return;  // somewhere else altogether: the positions bring it
    const float once = BladeEven() ? 0.6f / g_gripStep : 1e9f;
    float f = fminf(firm ? 40.f : 12.f, once), sp = sqrtf(d2) * f, cap = firm ? 15.f : 10.f;
    if (sp > cap) f *= cap / sp;
    Vec3 v = {d.x * f + as.x, d.y * f + as.y, d.z * f + as.z};
    ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(H.mRbLinVel))(rb, v, H.mRbLinVel);
    float x = -at.qx, y = -at.qy, z = -at.qz, w = at.qw;
    float rx = want.qw * x + want.qx * w + want.qy * z - want.qz * y, ry = want.qw * y - want.qx * z + want.qy * w + want.qz * x,
          rz = want.qw * z + want.qx * y - want.qy * x + want.qz * w, rw = want.qw * w - want.qx * x - want.qy * y - want.qz * z;
    float k = (rw < 0 ? -1.f : 1.f) * fminf(firm ? 30.f : 16.f, 2 * once);
    ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(H.mRbAngVel))(rb, {rx * k, ry * k, rz * k}, H.mRbAngVel);
    for (int i = 0; i < kBodyLinks; i++) e.lastVel[i] = {0, 0, 0};  // our doing, nobody's push
    e.velHave = 0;
}
// A fallen or dead one belongs to whoever is at it
static bool HandledOff() {
    static const bool off = TEST_SWITCH("HANDLED_OFF");
    return off;
}
static float Dist2(const Vec3& a, const Vec3& b);  // shareditems.inc
static bool BodyLies(Il2CppObject* body) { return BodyDead(body) || BodyState(body) == 1; }
static void FollowHandled(EnemyInfo& e, double now) {
    if (HandledOff() || !e.handled || !Leads()) return;
    if (now - e.handledAt > 0.25) {
        e.handled = 0;
        static int logs = 0;
        if (e.handledN && LogMore(logs, 40)) LOG("your friend was at a fallen enemy (%08x) for %.1f s: its parts lay %.2f m from theirs on average, %.2f m at most (59)", e.netId, now - e.handledSince, e.handledSum / e.handledN, e.handledWorst);
        e.handledN = 0;
        return;
    }
    Il2CppObject* body = SosigBodyOf(e.sosig);
    if (!Alive(body) || !BodyLies(body) || now - e.gripMineAt < 0.5) return;
    if (LyingPushOff() && now - e.pushedAt < 0.4) return;  // a push of theirs just came: it flies
    float worst = 0;
    for (int i = 0; i < kBodyLinks; i++) {
        Il2CppObject* l = BodyLink(body, i);
        Il2CppObject* tr = UAlive(l) ? CallObj0(H.mCompTransform, l) : nullptr;
        if (!Alive(tr)) continue;
        const Vec3 p = GetPos(tr);
        for (const Vec3& h : g_myHandPos)
            if (Dist2(p, h) < 0.35f * 0.35f) return;  // yours are at it too
        if (e.handled >> i & 1) worst = fmaxf(worst, Dist2(p, {e.handledPose[i].px, e.handledPose[i].py, e.handledPose[i].pz}));
    }
    if (!e.handledN) e.handledSince = now, e.handledSum = e.handledWorst = 0;
    e.handledN++, e.handledSum += sqrtf(worst), e.handledWorst = fmaxf(e.handledWorst, sqrtf(worst));
    const bool put = worst > 1.f && now - e.snapAt > 1.0;  // too far to be pulled through whatever is between
    static int logs = 0;
    if (put) e.snapAt = now;
    if (put && LogMore(logs, 20)) LOG("a fallen enemy your friend is at lay %.1f m from theirs: put there", sqrtf(worst));
    e.corpseMoveUntil = now + 2;
    const float ahead = (float)fmin(now - e.handledAt + 0.03, 0.15);
    for (int i = 0; i < kBodyLinks; i++) {
        if (!(e.handled >> i & 1) || (e.gripLinks >> i & 1)) continue;
        Pose w = e.handledPose[i];
        const Vec3 v = e.handledVel[i];
        if (put) PlacePart(e, body, i, {w.px, w.py, w.pz}, {w.qx, w.qy, w.qz, w.qw}, v);
        else w.px += v.x * ahead, w.py += v.y * ahead, w.pz += v.z * ahead, PullLink(e, BodyLink(body, i), w, false, v);
    }
}
static bool HandledTold(const EnemyInfo& e, double now) { return !(e.bothSince && now - e.bothAt < 0.5) && (e.bodyMine || now - e.bodyMineAt < 0.5); }
static void SendHandled(double now) {
    if (HandledOff() || Leads()) return;
    GripPacket p = {};
    memcpy(p.magic, "H3G1", 4);
    p.levelKey = g_enemyLevelKey;
    int told = 0;
    for (auto& e : g_enemies) {
        if (!e.netId || !Alive(e.sosig) || !HandledTold(e, now)) continue;
        Il2CppObject* body = SosigBodyOf(e.sosig);
        if (!Alive(body) || !BodyLies(body)) continue;
        if (++told > 6 && !YourFallOff()) break;  // a grenade among many
        if (p.count + kBodyLinks > 8) NetSend(&p, offsetof(GripPacket, e) + p.count * sizeof(GripEntry)), p.count = 0;
        for (int i = 0; i < kBodyLinks; i++) {
            Il2CppObject* l = BodyLink(body, i);
            Il2CppObject* tr = UAlive(l) ? CallObj0(H.mCompTransform, l) : nullptr;
            Il2CppObject* rb = Alive(tr) ? VrbBody(RefAt(l, S.offLinkVrb)) : nullptr;
            if (!UAlive(rb)) continue;
            const Pose at = ReadPose(tr);
            GripEntry& g = p.e[p.count++];
            g = {e.netId, (uint8_t)i, {16, 0, 0}, at.px, at.py, at.pz, at.qx, at.qy, at.qz, at.qw};
            const Vec3 v = H.mRbGetLin ? ((Vec3(*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mRbGetLin))(rb, H.mRbGetLin) : Vec3{0, 0, 0};
            g.vx = v.x, g.vy = v.y, g.vz = v.z;
        }
    }
    if (p.count) NetSend(&p, offsetof(GripPacket, e) + p.count * sizeof(GripEntry));
}
static void GripFrame() {
    if (!GR.tried) ResolveGrips();
    if (!GR.ok || !PeerLive()) return;
    double now = NowSec();
    static double frameAt = 0;
    const float dt = (float)(now - frameAt);
    g_gripStep = dt > 0.005f ? fminf(dt, 0.05f) : 0.005f, frameAt = now;
    // the friend's holds: pulled here every frame
    for (auto& e : g_enemies) {
        if (e.netId && e.handled && Alive(e.sosig)) FollowHandled(e, now);
        if (!e.netId || !e.gripLinks || !Alive(e.sosig)) continue;
        if (now - e.gripAt > 0.25) {
            e.gripLinks = 0, e.cutLinks = 0;
            continue;
        }
        Il2CppObject* body = SosigBodyOf(e.sosig);
        if (!Alive(body)) continue;
        // BOTHSTAB_OFF: any hold of the host's wins
        static const bool both = !TEST_SWITCH("BOTHSTAB_OFF"), follow = !TEST_SWITCH("BLADEFOLLOW_OFF");
        for (int i = 0; i < kBodyLinks; i++) {
            if (!(e.gripLinks & (1 << i))) continue;
            if (now - e.gripHeard[i] > 0.25 && !TEST_SWITCH("GRIPLINK_OFF")) {
                e.gripLinks &= (uint8_t)~(1 << i), e.cutLinks &= (uint8_t)~(1 << i);
                continue;
            }
            if (now - e.gripMineAt < 0.25 && (e.gripBy[i] ? MineBefore(e.gripBy[i]) : IsHost()) && (!both || (e.mineLinks >> i & 1))) continue;
            if (HoldStretches(body, i)) continue;
            Pose want;
            if (follow && (e.cutLinks >> i & 1) && e.cutItem[i] && BladeHold(e.cutItem[i], e.cutRel[i], &want)) {
                Pose knife;
                Il2CppObject *part = BodyLink(body, i), *ptr = UAlive(part) ? CallObj0(H.mCompTransform, part) : nullptr;
                if (BladeEven() && UAlive(ptr) && BladeHold(e.cutItem[i], {0, 0, 0, 0, 0, 0, 1}, &knife)) {
                    if (now - e.cutIsAt[i] > 0.1) e.cutIs[i] = PoseRel(knife, ReadPose(ptr));
                    e.cutIs[i] = EaseRel(e.cutIs[i], e.cutRel[i], g_gripStep), e.cutIsAt[i] = now;
                    want = PoseMul(knife, e.cutIs[i]);
                }
                static int logs = 0;
                if (now - e.cutLogAt[i] > 2 && LogMore(logs, 20)) {
                    float dx = want.px - e.gripPose[i].px, dy = want.py - e.gripPose[i].py, dz = want.pz - e.gripPose[i].pz;
                    LOG("your friend's blade is in an enemy (part %d): the part moves with their knife here (%.0f cm from where their game has it)", i,
                        sqrtf(dx * dx + dy * dy + dz * dz) * 100);
                }
                e.cutLogAt[i] = now;
                PullLink(e, BodyLink(body, i), want, true);
            } else
                PullLink(e, BodyLink(body, i), e.gripPose[i]);
        }
    }
    FriendBladesFrame(now);
    // your own: told 30 times a second
    static double last = 0;
    if (now - last < 1.0 / 30) return;
    last = now;
    CutFrame(now);
    GripPacket p = {};
    memcpy(p.magic, "H3G1", 4);
    p.levelKey = g_enemyLevelKey;
    for (auto& e : g_enemies) {
        Vec3 c;
        if (!e.netId || !Alive(e.sosig) || !EnemyCorePos(e.sosig, &c)) continue;
        float x = c.x - g_myHeadPos.x, y = c.y - g_myHeadPos.y, z = c.z - g_myHeadPos.z;
        bool reach = x * x + y * y + z * z <= 4.f * 4.f;
        if (!reach && g_rideBodies.empty()) continue;
        Il2CppObject* body = SosigBodyOf(e.sosig);
        if (!Alive(body)) continue;
        for (int i = 0; i < kBodyLinks && p.count < 7 && !g_rideBodies.empty(); i++) {  // 59: blades left in it
            Il2CppObject* l = BodyLink(body, i);
            Il2CppObject* v = UAlive(l) ? RefAt(l, S.offLinkVrb) : nullptr;
            for (auto& rb : g_rideBodies) {
                if (!v || rb.first != v || p.count >= 7) continue;
                Pose at = ReadPose(CallObj0(H.mCompTransform, l)), r = PoseRel(rb.second.pose, at);
                GripEntry& g = p.e[p.count++];
                g = {e.netId, (uint8_t)i, {8, rb.second.type, 0}, at.px, at.py, at.pz, at.qx, at.qy, at.qz, at.qw};
                g.item = rb.second.item;
                g.rx = r.px, g.ry = r.py, g.rz = r.pz, g.rqx = r.qx, g.rqy = r.qy, g.rqz = r.qz, g.rqw = r.qw;
            }
        }
        if (!reach) continue;  // out of reach
        bool any = false;
        uint8_t mine = 0;
        for (int i = 0; i < kBodyLinks && p.count < 8; i++) {
            Il2CppObject* l = BodyLink(body, i);
            uint32_t item = 0;
            Pose itemPose = {};
            uint8_t how = 0;
            bool cut = UAlive(l) && LinkCut(l, &item, &itemPose, &how);
            if (!UAlive(l) || !(cut || LinkHeld(l))) continue;
            if (cut && now - e.gripMineAt > 0.5) {
                static int logs = 0;
                if (LogMore(logs, 20)) LOG("your blade is in an enemy (part %d): it stays on it in your friend's game", i);
            }
            Il2CppObject* tr = CallObj0(H.mCompTransform, l);
            if (!Alive(tr)) continue;
            Pose at = ReadPose(tr);
            GripEntry& g = p.e[p.count++];
            g = {e.netId, (uint8_t)i, {(uint8_t)(cut ? 1 : 0), how, 0}, at.px, at.py, at.pz, at.qx, at.qy, at.qz, at.qw};
            if (cut && item) {  // 59: where the part sits on the knife: the friend's game holds it there on their copy
                Pose r = PoseRel(itemPose, at);
                g.pad[0] |= 2, g.item = item;
                g.rx = r.px, g.ry = r.py, g.rz = r.pz, g.rqx = r.qx, g.rqy = r.qy, g.rqz = r.qz, g.rqw = r.qw;
            }
            mine |= (uint8_t)(1 << i);
            if (H.mRbGetLin) {
                Il2CppObject* rb = VrbBody(RefAt(l, S.offLinkVrb));
                if (UAlive(rb)) e.mineVel[i] = ((Vec3(*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mRbGetLin))(rb, H.mRbGetLin);
            }
            any = true;
        }
        // 75: what your hand just let go of: told once, with how fast it went
        for (int i = 0; i < kBodyLinks && p.count < 8 && !TEST_SWITCH("THROW_OFF"); i++) {
            if (!(e.mineLinks >> i & 1) || (mine >> i & 1) || now - e.gripMineAt > 0.2) continue;
            Il2CppObject* l = BodyLink(body, i);
            Il2CppObject* tr = UAlive(l) ? CallObj0(H.mCompTransform, l) : nullptr;
            if (!Alive(tr)) continue;
            Pose at = ReadPose(tr);
            GripEntry& g = p.e[p.count++];
            g = {e.netId, (uint8_t)i, {4, 0, 0}, at.px, at.py, at.pz, at.qx, at.qy, at.qz, at.qw};
            g.vx = e.mineVel[i].x, g.vy = e.mineVel[i].y, g.vz = e.mineVel[i].z;
        }
        e.mineLinks = mine;
        if (any && now - e.gripMineAt > 0.5) {
            static int logs = 0;
            if (LogMore(logs, 20)) LOG("you grabbed an enemy; your friend's game is told where you hold it");
        }
        if (any) e.gripMineAt = now;
    }
    if (p.count) NetSend(&p, offsetof(GripPacket, e) + p.count * sizeof(GripEntry));
    SendHandled(now);
}

// 80: how far the copies are from the host's, near you (once a minute in the log)
static struct {
    double since = 0, sum = 0, worst = 0;
    int n = 0, teleports = 0, over = 0, logs = 0;
} g_drift;
static void DriftNote(EnemyInfo& e, float d, double now) {
    Vec3 c;
    if (!EnemyCorePos(e.sosig, &c)) return;
    float x = c.x - g_myHeadPos.x, z = c.z - g_myHeadPos.z;
    if (x * x + z * z > 20.f * 20.f) return;
    if (!g_drift.since) g_drift.since = now;
    // one that stays away from the host's: what's going on with it, once, and how it ended
    if (d < 0.5f) {
        static int logs = 0;
        if (e.farSaid && LogMore(logs, 40)) LOG("...that enemy (%08x) is back at the host's after %.1f s, %.1f m at most (59)", e.netId, now - e.farSaidSince, e.farMost);
        e.farSaid = false, e.farSaidSince = 0, e.farMost = 0;
    } else if (d > 0.7f || e.farSaidSince) {
        if (!e.farSaidSince) e.farSaidSince = now;
        e.farMost = fmaxf(e.farMost, d);
        if (!e.farSaid && now - e.farSaidSince > 1.5) {
            e.farSaid = true;
            Il2CppObject* body = SosigBodyOf(e.sosig);
            static int logs = 0;
            if (LogMore(logs, 40)) LOG("an enemy (%08x) is %.1f m from the host's for 1.5 s: state %d here, flags %02x there, word of it %.1f s ago; your hands on parts %02x, theirs %02x, blades %02x; you pushed it %.1f s ago, dizzy there %s, stuck %s (59)",
                e.netId, d, Alive(body) ? BodyState(body) : -1, e.hostFlags, now - e.hostAt, now - e.gripMineAt < 0.5 ? e.mineLinks : 0, e.gripLinks, e.cutLinks,
                e.pushSent ? now - e.pushSent : -1.0, e.dizzyOnSince ? "yes" : "no", e.stuckSince ? "yes" : "no");
        }
    }
    g_drift.sum += d, g_drift.n++;
    if (d > g_drift.worst) g_drift.worst = d;
    if (d > 0.5f) g_drift.over++;
    if (now - g_drift.since < 60 || g_drift.logs >= 600) return;
    g_drift.logs++;
    LOG("enemies near you vs the host's: %.2f m off on average, worst %.2f m, %.0f %% of the time over half a metre, %d put back by a jump in the last minute",
        g_drift.sum / g_drift.n, g_drift.worst, 100.0 * g_drift.over / g_drift.n, g_drift.teleports);
    g_drift.since = now, g_drift.sum = g_drift.worst = 0, g_drift.n = g_drift.teleports = g_drift.over = 0;
}

// Joiner, every frame. 80, 97: how fast a copy's feet go: as the host's, and toward where the host's is
static Vec3 SteerVel(Vec3 d, Vec3 hostVel, bool near) {
    static const bool off = TEST_SWITCH("ENEMYNEAR_OFF");
    near = near && !off;
    float hd = sqrtf(d.x * d.x + d.z * d.z), hs = sqrtf(hostVel.x * hostVel.x + hostVel.z * hostVel.z), dead = near ? 0.03f : 0.1f;
    float k = hd < dead ? 0 : (near ? 4.f : 2.5f) * (hd - dead) / hd;
    Vec3 v = {hostVel.x + d.x * k, 0, hostVel.z + d.z * k};
    float sp = sqrtf(v.x * v.x + v.z * v.z), cap = near ? fminf(10.f, hs * 1.5f + 2.5f) : fminf(8.f, hs * 1.5f + 1.5f);
    if (sp > cap) v = {v.x * cap / sp, 0, v.z * cap / sp};
    return v;
}
static bool NearHeads(Vec3 p, float r) {
    float x = p.x - g_myHeadPos.x, z = p.z - g_myHeadPos.z;
    return x * x + z * z < r * r || AnyFriend([&] {
        const float a = p.x - g_remote.head.px, b = p.z - g_remote.head.pz;
        return (FriendsIn() < 2 || FriendHere()) && a * a + b * b < r * r;
    });
}
static bool LetPathGo(EnemyInfo& e, Il2CppObject* nav, float want, double now);  // sosigs.inc
static void HostStumble(Il2CppObject* loco);
static void SameTarget(EnemyInfo& e, double now);
static bool OldThreat();
static bool OwnFacing(EnemyInfo& e, Vec3 mine, double now, Vec3* dir);
// 155: the ground a Sosig can walk on, at most `within` metres from there: the engine's own map of it
static struct { bool tried; const MethodInfo* sample; } WKF;
static bool WalkFloor(Vec3 p, float within, Vec3* at) {
    static const bool off = TEST_SWITCH("NAVFLOOR_OFF");
    if (!WKF.tried) {
        WKF.tried = true;
        Il2CppClass* k = FindClass("UnityEngine.AI", "NavMesh");
        WKF.sample = k ? FindMethod(k, "SamplePosition", 4) : nullptr;
        LOG("155: the ground enemies walk on: %s", WKF.sample ? "available" : "missing");
    }
    if (off || !WKF.sample) return false;
    struct { Vec3 at, normal; float dist; int32_t mask, hit; } h = {};  // NavMeshHit
    if (!((bool (*)(Vec3, void*, float, int32_t, const MethodInfo*))MethodPtr(WKF.sample))(p, &h, within, -1, WKF.sample) || !SaneF(h.at.x) || !SaneF(h.at.y) || !SaneF(h.at.z)) return false;
    *at = h.at;
    return true;
}
// Off that map for 2 s while the host's walks: put on it, where the host's is
static void BackOnFloor(EnemyInfo& e, Il2CppObject* body, Il2CppObject* nav, Vec3 mine, bool on, double now) {
    if (on || !S.mTeleport) {
        e.offMeshAt = 0;
        return;
    }
    if (!e.offMeshAt) e.offMeshAt = now;
    if (now - e.offMeshAt < 2.0) return;
    e.offMeshAt = now;
    Vec3 to;
    const bool found = WalkFloor(e.hostPos, 2.5f, &to);
    static int logs = 0;
    if (LogMore(logs, 20)) LOG("155: an enemy (%08x) had nothing to walk on here for 2 s, %.1f m above where the host's walks: %s", e.netId, mine.y - e.hostPos.y, found ? "put on the ground there" : "no ground near the host's place either");
    if (!found) return;
    ((void (*)(Il2CppObject*, Vec3, Vec3, const MethodInfo*))MethodPtr(S.mTeleport))(body, mine, to, S.mTeleport);
    ((bool (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(S.mWarp))(nav, to, S.mWarp);
}
static void DriveEnemies() {
    if (!PeerLive() || Leads()) return;
    double now = NowSec();
    for (auto& e : g_enemies) {
        if (!e.netId || !Alive(e.sosig)) continue;
        Il2CppObject* body = SosigBodyOf(e.sosig);
        if (!Alive(body) || now < e.outUntil) continue;
        if (BodyDead(body) || BodyState(body) == 1) DriveBody(e, body, now);
        else e.bodyMine = false, DriveBody(e, body, now, true);
        if (now - e.hostAt > 1.0 || BodyDead(body)) continue;
        e.loco = (uintptr_t)RefAt(e.sosig, S.offLocomotor);  // LocoAfter knows it by this
        DizzyFollow(e, body, now);
        if (now - e.gripMineAt < 0.5) continue;  // in your hand: the host's place doesn't take it out of it
        Il2CppObject* nav = nullptr;
        Il2CppObject* t = EnemyFeet(e.sosig, &nav);
        if (!t) continue;
        if ((e.hostFlags & (PF_THREAT_HOST | PF_THREAT_JOINER)) && !HasThreat(e.sosig) && (OldThreat() || now - e.hostSawAt < 3.0)) {
            AlertEnemy(&e, PlayerHead(AfterWhom(e)));
            NeutralToo(e, now);
        }
        bool down = BodyState(body) == 1;
        if ((e.hostFlags & PF_DOWN) && !down && S.mBallistic && now - e.lastDown > 1.5) {
            e.lastDown = now;
            ((void (*)(Il2CppObject*, float, const MethodInfo*))MethodPtr(S.mBallistic))(body, 0.5f, S.mBallistic);
            continue;
        }
        if (S.mSetPose && S.offBodyPose && !down) {  // it stands, crouches or lies like the host's
            int pose = e.hostFlags & PF_PRONE ? 2 : e.hostFlags & PF_CROUCH ? 1 : 0;
            if (*(int*)((char*)body + S.offBodyPose) != pose)
                ((void (*)(Il2CppObject*, int, const MethodInfo*))MethodPtr(S.mSetPose))(body, pose, S.mSetPose);
        }
        Vec3 mine = GetPos(t);
        float lead = (float)(now - e.hostAt);
        if (lead > 0.25f) lead = 0.25f;
        Vec3 want = {e.hostPos.x + e.hostVel.x * lead, e.hostPos.y + e.hostVel.y * lead, e.hostPos.z + e.hostVel.z * lead};
        Vec3 d = {want.x - mine.x, want.y - mine.y, want.z - mine.z};
        float d2 = d.x * d.x + d.y * d.y + d.z * d.z;
        // a long way off (and not just for a moment): put it there
        if (d2 > g_cfg.enemyDrift * g_cfg.enemyDrift) {
            if (!e.farSince) e.farSince = now;
            if (now - e.farSince > (d2 > 64 ? 0.2 : 0.8) && now - e.lastTeleport > 1.0 && !down && !(e.hostFlags & PF_DOWN)) {
                e.lastTeleport = now;
                g_drift.teleports++;
                e.farSince = 0;
                if (S.mTeleport)  // the body...
                    ((void (*)(Il2CppObject*, Vec3, Vec3, const MethodInfo*))MethodPtr(S.mTeleport))(body, mine, e.hostPos, S.mTeleport);
                if (nav && S.moveOk)  // ...and what it follows, or it would come straight back
                    ((bool (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(S.mWarp))(nav, e.hostPos, S.mWarp);
                continue;
            }
        } else {
            e.farSince = 0;
        }
        if (!S.moveOk || !nav || down || (e.hostFlags & PF_DOWN)) continue;
        Il2CppObject* loco = RefAt(e.sosig, S.offLocomotor);
        if (S.offOnLink && *(bool*)((char*)loco + S.offOnLink)) continue;  // climbing, or going through a door
        auto is = [&](const MethodInfo* m) { return ((bool (*)(Il2CppObject*, const MethodInfo*))MethodPtr(m))(nav, m); };
        if (!is(S.mEnabled)) continue;
        const bool on = is(S.mOnMesh);
        BackOnFloor(e, body, nav, mine, on, now);
        if (!on) continue;
        Vec3 v = {e.hostVel.x + d.x * 4, 0, e.hostVel.z + d.z * 4};
        float sp = sqrtf(v.x * v.x + v.z * v.z), cap = 8;
        if (!TEST_SWITCH("ENEMYGLIDE_OFF")) {
            // 97: while you fight it, its feet aren't hurried back under it: the blow would be undone
            static const bool gentle = !TEST_SWITCH("FIGHTPULL_OFF");
            bool fighting = gentle && (now - e.pushSent < 1.0 || now - e.handNearAt < 0.4);
            v = SteerVel(d, e.hostVel, !fighting && NearHeads(mine, 8.f));
            sp = 0;  // capped already
        }
        if (sp > cap) v = {v.x * cap / sp, 0, v.z * cap / sp};
        DriftNote(e, sqrtf(d.x * d.x + d.z * d.z), now);
        if (LetPathGo(e, nav, sqrtf(v.x * v.x + v.z * v.z), now)) {
            static int logs = 0;
            if (LogMore(logs, 10)) LOG("73: an enemy (%08x) stood at the end of its own way here and couldn't follow the host's: it does now", e.netId);
        }
        ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(S.mVelocity))(nav, v, S.mVelocity);
        e.steerVel = v, e.steerAt = now;  // 73: LocoAfter sets it again after a dizzy one's stumble
        if (S.mFace && now - e.lastFace > 0.1) {
            e.lastFace = now;
            float r = e.hostYaw / 57.29578f;
            Vec3 to = {sinf(r), 0, cosf(r)};
            OwnFacing(e, mine, now, &to);
            ((void (*)(Il2CppObject*, Vec3, bool, float, const MethodInfo*))MethodPtr(S.mFace))(loco, to, true, 0.3f, S.mFace);
        }
    }
}

static Il2CppObject* BodyLink(Il2CppObject* body, uint32_t idx) {
    if (!S.offBodyLinks) return nullptr;
    Il2CppObject* links = *(Il2CppObject**)((char*)body + S.offBodyLinks);
    if (!links) return nullptr;
    static Il2CppClass* kind = nullptr;  // asked once: this runs hundreds of times a frame
    static bool isArray = false;
    Il2CppClass* k = il2cpp_object_get_class(links);
    if (k != kind) {
        const char* cn = il2cpp_class_get_name(k);
        kind = k, isArray = cn && strchr(cn, '[');
    }
    if (isArray) {  // SosigLink[]
        return idx < il2cpp_array_length(links) ? (Il2CppObject*)ArrayAt(links, idx) : nullptr;
    }
    void* items = *(void**)((char*)links + 0x10);  // List<SosigLink>
    int size = *(int*)((char*)links + 0x18);
    return (items && (int)idx < size) ? (Il2CppObject*)ArrayAt(items, idx) : nullptr;
}

// --- what happened to the enemies in this game since the last look

static void ReadLinks(Il2CppObject* body, uint64_t* exploded, uint64_t* severed) {
    *exploded = *severed = 0;
    if (!S.mIsExploded || !S.mIsSevered) return;
    for (uint32_t i = 0; i < 64; i++) {
        Il2CppObject* l = BodyLink(body, i);
        if (!l) break;
        if (!Alive(l)) continue;
        uint32_t idx = S.offLinkIndex ? *(uint32_t*)((char*)l + S.offLinkIndex) & 63 : i;
        if (((bool (*)(Il2CppObject*, const MethodInfo*))MethodPtr(S.mIsExploded))(l, S.mIsExploded)) *exploded |= 1ull << idx;
        if (((bool (*)(Il2CppObject*, const MethodInfo*))MethodPtr(S.mIsSevered))(l, S.mIsSevered)) *severed |= 1ull << idx;
    }
}

// After something of the friend's was applied: what it changed isn't news to send back
static bool g_ecoMirror = false;  // the friend's doing is being repeated here: it counts in their game (economy.inc)
struct Mirroring {
    bool was = g_ecoMirror;
    Mirroring() { g_ecoMirror = true; }
    ~Mirroring() { g_ecoMirror = was; }
};
static uint32_t LastHitHash(Il2CppObject* body) {
    uint32_t h = 2166136261u;
    for (size_t i = 0; S.offLastHit && i < 32; i += 4) h = (h ^ *(uint32_t*)((char*)body + S.offLastHit + i)) * 16777619u;
    return h;
}
// Whose kill it is, asked the moment an enemy dies: a fresh hit of yours, or it bled to death and you were the last to hurt it
static Il2CppObject* g_killOurs = nullptr;  // N6; only within ApplyDamage
static bool KillIsMine(Il2CppObject* body) {
    EnemyInfo* en = nullptr;
    for (auto& e : g_enemies)
        if (SosigBodyOf(e.sosig) == body) en = &e;
    if (!en) return true;
    if (body == g_killOurs) return true;
    uint64_t src = 0;
    if (S.offLastHit) memcpy(&src, (char*)body + S.offLastHit + 4, 8);
    bool byMe = g_myEntity && src == g_myEntity;
    if (byMe && LastHitHash(body) != en->hitSeen) return true;
    if (en->hitMine > 0 || en->hitTheirs > 0) return en->hitMine >= en->hitTheirs;
    return byMe || Leads() || !AnyFriend([] { return g_remote.sceneHash == g_myScene; });  // L1: the host waits in the Hub: yours, or nobody's
}

static void Rebase(EnemyInfo* en, Il2CppObject* body) {
    if (!Alive(body)) return;
    en->hitSeen = LastHitHash(body);
    en->lastMustard = *(float*)((char*)body + S.offMustard);
    en->based = true;
    uint64_t ex, sv;
    ReadLinks(body, &ex, &sv);
    en->exploded |= ex;
    en->severed |= sv;
}

// A hit of yours, for the friend to see: where, and whether it knocked the enemy down
static void TellHit(EnemyInfo& e, Il2CppObject* body, float lost) {
    double now = NowSec();
    Vec3 core, at, nrm;
    if (!S.offHitPos || !S.offLastHit || now - e.lastHitSent < 0.08 || !EnemyCorePos(e.sosig, &core)) return;
    memcpy(&at, (char*)body + S.offLastHit + S.offHitPos, 12);
    memcpy(&nrm, (char*)body + S.offLastHit + S.offHitNormal, 12);
    Vec3 d = {at.x - core.x, at.y - core.y, at.z - core.z};
    if (!(d.x * d.x + d.y * d.y + d.z * d.z < 9) || !(nrm.x * nrm.x + nrm.y * nrm.y + nrm.z * nrm.z < 1.5f)) return;
    e.lastHitSent = now;
    float s = lost / 20.f;
    uint32_t part = 0;  // 60: on the body part it hit, so it's the same spot however each game has it bent
    float bd = 1e9f;
    Il2CppObject* best = nullptr;
    for (uint32_t i = 0; i < 64 && S.offLinkIndex && !TEST_SWITCH("HITLINK_OFF"); i++) {
        Il2CppObject* l = BodyLink(body, i);
        if (!l) break;
        Il2CppObject* t = Alive(l) ? CallObj0(H.mCompTransform, l) : nullptr;
        if (!Alive(t)) continue;
        Vec3 p = GetPos(t);
        float q = (p.x - at.x) * (p.x - at.x) + (p.y - at.y) * (p.y - at.y) + (p.z - at.z) * (p.z - at.z);
        if (q < bd) bd = q, best = l;
    }
    Vec3 local = at;
    uint32_t kind = HitKind(e, at);
    if (best && bd < 1.5f * 1.5f && LinkSpace(best, &local, false) && SaneF(local.x) && SaneF(local.y) && SaneF(local.z))
        part = 1 + (*(uint32_t*)((char*)best + S.offLinkIndex) & 63), d = local;
    QueueEnemyEvent(EV_SOSIG_HIT, e.netId, (uint32_t)(s > 1 ? 255 : s * 255) | (BodyState(body) == 1 ? 256u : 0) | part << 16 | kind << 24, d.x, d.y, d.z);
    const float* n = &nrm.x;
    EditLast(EV_SOSIG_HIT, [&](Ev& o) { for (int i = 0; i < 3; i++) o.pad[i] = (uint8_t)(int8_t)(n[i] * 127); });
}

struct HitSplash {  // a hit of the friend's that waits to see whether the game shows its own splash (ApplyHit)
    uint32_t key;   // the level it belongs to: numbers are used again in the next
    uint32_t net;
    uint32_t part;  // its linkIndex
    Vec3 local, n;  // local: in that body part's space
    float s;
    double at, due;
};
static std::vector<HitSplash> g_hitSplashes;
static int g_splashesTheirs = 0;
static Il2CppObject* LinkByIndex(Il2CppObject* body, uint32_t idx) {
    for (uint32_t k = 0; k < 64 && S.offLinkIndex && Alive(body); k++) {
        Il2CppObject* l = BodyLink(body, k);
        if (!l) break;
        if (Alive(l) && (*(uint32_t*)((char*)l + S.offLinkIndex) & 63) == idx) return l;
    }
    return nullptr;
}
static void SplashesFrame(double now) {
    for (size_t i = 0; i < g_hitSplashes.size();) {
        HitSplash h = g_hitSplashes[i];
        if (now < h.due) {
            i++;
            continue;
        }
        g_hitSplashes.erase(g_hitSplashes.begin() + i);
        if (h.key != g_enemyLevelKey || g_levelLeaving) continue;
        EnemyInfo* en = EnemyByNet(h.net);
        if (!en || !Alive(en->sosig)) continue;
        if (en->copyShotAt > h.at - 0.4) {
            if (LogMore(g_splashesTheirs, 5)) LOG("your friend's shot hit an enemy here too: the game's own splash showed, no second one");
            continue;
        }
        static int fills = 0;
        if (LogMore(fills, 10)) LOG("your friend's shot hit an enemy, and the game's own splash didn't show here: the mod's does (100)");
        Il2CppObject* l = LinkByIndex(SosigBodyOf(en->sosig), h.part);
        Vec3 at = h.local;
        if (!l || !LinkSpace(l, &at, true)) continue;
        Mirroring m;
        void* a[3] = {&at, &h.n, &h.s};
        SafeInvoke(S.mHitVfx, l, a, "showing a hit");
    }
}

static void ApplyHit(EnemyInfo* en, const Ev& e) {
    Il2CppObject* body = SosigBodyOf(en->sosig);
    Vec3 core, n = {(int8_t)e.pad[0] / 127.f, (int8_t)e.pad[1] / 127.f, (int8_t)e.pad[2] / 127.f};
    if (!Alive(body) || !EnemyCorePos(en->sosig, &core) || !SaneF(e.f[1]) || !SaneF(e.f[2]) || !SaneF(e.f[0])) return;
    Vec3 at = {core.x + e.f[0], core.y + e.f[1], core.z + e.f[2]};
    if (n.x * n.x + n.y * n.y + n.z * n.z < 0.25f) n = {0, 1, 0};
    Il2CppObject* best = nullptr;
    float bd = 1e9f;
    if (uint32_t part = e.b >> 16 & 127) {  // on that body part
        best = LinkByIndex(body, part - 1);
        Vec3 p = {e.f[0], e.f[1], e.f[2]};
        if (!best || !LinkSpace(best, &p, true)) return;  // that part's gone here
        at = p, bd = 0;
    }
    for (uint32_t i = 0; i < 64 && !best; i++) {
        Il2CppObject* l = BodyLink(body, i);
        if (!l) break;
        Il2CppObject* t = Alive(l) ? CallObj0(H.mCompTransform, l) : nullptr;
        if (!Alive(t)) continue;
        Vec3 p = GetPos(t);
        float q = (p.x - at.x) * (p.x - at.x) + (p.y - at.y) * (p.y - at.y) + (p.z - at.z) * (p.z - at.z);
        if (q < bd) bd = q, best = l;
    }
    float s = 0.3f + 0.7f * (e.b & 255) / 255.f;
    // 60, 90: a shot of theirs flies here too, harmless, and the game shows its own splash where it hits ours
    if (best && S.mHitVfx) {
        static const bool always = TEST_SWITCH("HITSPLASH_OFF"), queue = TEST_SWITCH("SHOTSPLASH_OFF");  // a splash for every hit; every hit's waits
        static const char* const kinds[4] = {"a shot", "by hand", "a blade", "?"};
        double now = NowSec();
        uint32_t kind = e.b >> 24 & 3, part = S.offLinkIndex ? *(uint32_t*)((char*)best + S.offLinkIndex) & 63 : 0;
        Vec3 local = at;
        // 100: a shot of theirs: the game's own copy of it usually splashes here, but a shotgun's pellets don't always hit our copy
        static const bool shotGore = !TEST_SWITCH("SHOTGORE_OFF");
        static const double shotWait = TEST_SWITCH("SHOTNOW_OFF") ? 0.2 : 0.04;
        if ((queue || (!kind && shotGore)) && !always && S.offLinkIndex && LinkSpace(best, &local, false))
            g_hitSplashes.push_back({g_enemyLevelKey, en->netId, part, local, n, s, now, now + (queue ? 0.15 : shotWait)});
        else if (always || queue || (kind && now - en->splashAt >= 0.25)) {
            Mirroring m;
            en->splashAt = now;
            void* a[3] = {&at, &n, &s};
            SafeInvoke(S.mHitVfx, best, a, "showing a hit");
            static int logs = 0;
            if (LogMore(logs, 10)) LOG("your friend's hit (%s) splashes here: part %u, %.1f m from you", kinds[kind], part,
                                 sqrtf((at.x - g_myHeadPos.x) * (at.x - g_myHeadPos.x) + (at.y - g_myHeadPos.y) * (at.y - g_myHeadPos.y) + (at.z - g_myHeadPos.z) * (at.z - g_myHeadPos.z)));
        } else if (!kind) {
            static bool told = false;
            if (!told) LOG("your friend's shots: no extra splash here (the game's own shows where their shot hits)");
            told = true;
        }
    }
    Mirroring m;
    if (BodyDead(body)) return;
    if ((e.b & 256) && BodyState(body) == 0 && S.mBallistic)
        ((void (*)(Il2CppObject*, float, const MethodInfo*))MethodPtr(S.mBallistic))(body, 0.8f, S.mBallistic);
    if (PeerLive()) AlertEnemy(en, {g_remote.head.px, g_remote.head.py, g_remote.head.pz});  // it was shot from there
    KnowsWhoHit(*en, at, s);
}

static void NoteParts(EnemyInfo& e, Il2CppObject* body, bool yours);  // below
// What it lost since the last look and whose doing that was: yours is kept to be told
static bool NoteHits(EnemyInfo& e, Il2CppObject* body) {
    float m = *(float*)((char*)body + S.offMustard);
    if (!e.based) {
        e.based = true;
        e.lastMustard = m;
    }
    uint32_t hit = LastHitHash(body);
    bool fresh = hit != e.hitSeen;
    e.hitSeen = hit;
    bool yours = false;
    float lost = e.lastMustard - m;
    e.lastMustard = m;
    if (e.bleedUntil > 0 && NowSec() > e.bleedUntil) {  // the friend's stopped bleeding: so does ours
        e.bleedUntil = 0;
        e.bleedOwed = 0;
        if (S.offBleedRate) *(float*)((char*)body + S.offBleedRate) = 0;
    }
    if (lost > 0 && e.bleedUntil > 0 && !fresh) {  // bleeding the friend's game reports too
        e.bleedOwed += lost;
        lost = 0;
    }
    if (fresh && !(lost > 0.001f) && S.offLastHit && g_myEntity) {  // a hit of yours that took nothing: a dent, a scratch: 60
        uint64_t src = 0;
        memcpy(&src, (char*)body + S.offLastHit + 4, 8);
        if (src == g_myEntity) e.hitMine = NowSec(), yours = true, FightMine(e, body, 0, true);
        if (!src) e.copyShotAt = NowSec();  // nobody's: the friend's harmless shot, fx.inc
    }
    if (lost > 0.001f && lost < 1e6f) {
        // who did it: the last hit the body remembers { float amount; DamageSource { Entity; ... } }
        uint64_t src = 0;
        if (S.offLastHit) memcpy(&src, (char*)body + S.offLastHit + 4, 8);
        bool mine = g_myEntity && src == g_myEntity;
        if (mine) e.hitMine = NowSec(), FightMine(e, body, lost, fresh);
        else e.fight.other += lost;
        yours = mine;
        if (mine && fresh && e.netId) TellHit(e, body, lost);
        if (mine || g_cfg.damageAll) {
            e.pendingDmg += lost;
            e.sharedDmg += lost;
        }
    }
    if (yours && (fresh || lost >= 0.5f)) e.hitNew = true;  // not what it bleeds in a frame
    if (fresh || lost > 0) NoteParts(e, body, yours || g_cfg.damageAll);
    return fresh || lost > 0;
}

// ==== 97: the damage to one part of an enemy ====
static bool PartsOn() {
    static const bool off = TEST_SWITCH("PARTDMG_OFF");
    return !off && S.partOk;
}
static float& PartF(Il2CppObject* l, size_t off) { return *(float*)((char*)l + off); }
static uint32_t PartIdx(Il2CppObject* l) { return *(uint32_t*)((char*)l + S.offLinkIndex) & 63; }
static bool PartFlag(Il2CppObject* l, const MethodInfo* m) { return ((bool (*)(Il2CppObject*, const MethodInfo*))MethodPtr(m))(l, m); }
static bool LooseBladeIn(const EnemyInfo& e);  // wounds.inc
static void NoteParts(EnemyInfo& e, Il2CppObject* body, bool yours) {
    if (!PartsOn()) return;
    PartsHurt& p = e.parts;
    int blade = -1;  // asked only when something was lost
    for (uint32_t k = 0; k < 64; k++) {
        Il2CppObject* l = BodyLink(body, k);
        if (!l) break;
        uint32_t i = Alive(l) ? PartIdx(l) : 64;
        if (i >= (uint32_t)kBodyLinks) continue;
        float left = PartF(l, S.offIntegrity), cut = PartF(l, S.offSevered);
        float lost = p.left[i] - left, deeper = cut - p.cut[i];
        bool known = p.known >> i & 1;
        p.known |= 1 << i, p.left[i] = left, p.cut[i] = cut;
        if (!known) continue;
        lost = isfinite(lost) && lost > 1e-4f && lost < 1e5f && left > 0 ? lost : 0;  // burst: that's told by itself
        deeper = isfinite(deeper) && deeper > 1e-4f && cut < 1 ? deeper : 0;
        if (lost <= 0 && deeper <= 0) continue;
        if (blade < 0) blade = NowSec() - e.bladeAt < 0.3 || LooseBladeIn(e);
        Il2CppObject* t = nullptr;
        if (!yours && !blade && e.deadSent) t = CallObj0(H.mCompTransform, l);  // a dead one may not say whose hit it was
        if (!yours && !blade && !(Alive(t) && HitKind(e, GetPos(t)))) continue;
        p.tellLeft[i] += lost, p.tellCut[i] += deeper;
    }
}
// Yours, told: what was lost since last time; or (whole) how it stands, for a game that doesn't know
static void TellParts(EnemyInfo& e, bool whole) {
    if (!PartsOn()) return;
    PartsHurt& p = e.parts;
    if (whole) {
        Il2CppObject* body = Alive(e.sosig) ? SosigBodyOf(e.sosig) : nullptr;
        for (uint32_t k = 0; k < 64 && Alive(body); k++) {
            Il2CppObject* l = BodyLink(body, k);
            if (!l) break;
            uint32_t i = Alive(l) ? PartIdx(l) : 64;
            if (i >= (uint32_t)kBodyLinks || (e.exploded >> i & 1)) continue;  // cut off, it can still burst
            float left = PartF(l, S.offIntegrity), cut = PartF(l, S.offSevered), full = PartF(l, S.offStartInteg);
            p.tellLeft[i] = p.tellCut[i] = 0;
            if (isfinite(left) && isfinite(cut) && isfinite(full) && left > 0 && (left < full - 1e-3f || cut > 1e-3f))
                QueueEnemyEvent(EV_SOSIG_PART, e.netId, i | 256u, left, cut);
        }
        return;
    }
    for (int i = 0; i < kBodyLinks; i++) {
        if (p.tellLeft[i] > 1e-3f || p.tellCut[i] > 1e-3f) {
            if (!(e.exploded >> i & 1)) QueueEnemyEvent(EV_SOSIG_PART, e.netId, (uint32_t)i, p.tellLeft[i], p.tellCut[i]);
            p.tellLeft[i] = p.tellCut[i] = 0;
        }
    }
}
// The friend's, put on ours
static void OwedParts(EnemyInfo& e, Il2CppObject* body) {
    PartsHurt& p = e.parts;
    if (!PartsOn() || NowSec() - e.seen < 0.25) return;
    static int logs = 0;
    for (int i = 0; i < kBodyLinks; i++) {
        bool at = p.owedAt >> i & 1;
        if (!at && !(p.owed[i] > 0) && !(p.owedCut[i] > 0)) continue;
        Il2CppObject* l = LinkByIndex(body, (uint32_t)i);
        float hurt = p.owed[i], deep = p.owedCut[i];
        if (l && at) {
            float a = PartF(l, S.offIntegrity) - p.owedLeft[i], b = p.owedDeep[i] - PartF(l, S.offSevered);
            hurt += a > 0 ? a : 0, deep += b > 0 ? b : 0;
        }
        p.owedAt &= ~(1 << i), p.owed[i] = p.owedCut[i] = 0;
        if (!l || PartFlag(l, S.mIsExploded)) continue;
        float left = PartF(l, S.offIntegrity), cut = PartF(l, S.offSevered);
        if (hurt > 0 && isfinite(left) && left > 0) {
            if (left - hurt > 0) PartF(l, S.offIntegrity) = left - hurt;
            else if (!Leads()) PartF(l, S.offIntegrity) = fminf(left, 0.01f);  // the host's game says when
            else {
                e.hitMine = NowSec();  // it finishes here and only here: the kill, if it is one, is counted here
                bool wave = false;
                void* a[3] = {&hurt, g_zeroDamage, &wave};
                SafeInvoke(S.mPartHurt, l, a, "bursting a part you both hit");
            }
        }
        if (deep > 0 && !PartFlag(l, S.mIsSevered) && !PartFlag(l, S.mIsExploded)) {
            if (cut + deep < 1) PartF(l, S.offSevered) = cut + deep;
            else if (!Leads()) PartF(l, S.offSevered) = fmaxf(cut, 0.999f);
            else {
                e.hitMine = NowSec();
                void* a[2] = {&deep, g_zeroDamage};
                SafeInvoke(S.mPartCut, l, a, "cutting off a part you both cut");
            }
        }
        float is = PartF(l, S.offIntegrity), in = PartF(l, S.offSevered);
        p.known |= 1 << i, p.left[i] = is, p.cut[i] = in;  // not news to send back
        if (LogMore(logs, 30))
            LOG("your friend's hits on an enemy's part %d count here too: %.0f taken, %.0f left, cut %.0f %% through%s", i, hurt, is > 0 ? is : 0.f, fminf(in, 1) * 100,
                PartFlag(l, S.mIsExploded) ? ": it burst" : PartFlag(l, S.mIsSevered) ? ": it came off" : "");
    }
}
// b's absolute flag: it replaces what came before; what comes later adds up again
static void OweParts(PartsHurt& p, const Ev& ev) {
    uint32_t i = ev.b & 255;
    float a = ev.f[0], b = ev.f[1];
    if (i >= (uint32_t)kBodyLinks || !(a >= 0) || !(b >= 0) || a > 1e5f || b > 1e3f) return;
    if (ev.b & 256) p.owedAt |= 1 << i, p.owedLeft[i] = a, p.owedDeep[i] = b, p.owed[i] = p.owedCut[i] = 0;
    else p.owed[i] += a, p.owedCut[i] += b;
}
// A dead one loses no mustard to be told, but its parts still come off
static void DeadParts(EnemyInfo& e, Il2CppObject* body) {
    if (!PartsOn()) return;
    uint32_t hit = LastHitHash(body);
    uint64_t src = 0;
    if (S.offLastHit) memcpy(&src, (char*)body + S.offLastHit + 4, 8);
    NoteParts(e, body, hit != e.hitSeen && (g_cfg.damageAll || (g_myEntity && src == g_myEntity)));
    e.hitSeen = hit;
}
static void ApplyPart(EnemyInfo* en, const Ev& e) {
    Il2CppObject* body = SosigBodyOf(en->sosig);
    if (!PartsOn() || !Alive(body)) return;
    // yours since the last look first: a dead one's are looked at every few frames only
    if (en->deadSent) DeadParts(*en, body);
    else NoteHits(*en, body), NoteParts(*en, body, false), en->hitTheirs = NowSec();
    OweParts(en->parts, e);
    OwedParts(*en, body);
}

// Its parts blown or cut off since the last look: told to the friend's game
static bool RedrawLinks(Il2CppObject* body);  // below
static void TornLook(Il2CppObject* body);      // 114, sosigs.inc
static void SendNewLinks(EnemyInfo& e, Il2CppObject* body, double now) {
    uint64_t ex = e.exploded, sv = e.severed;
    ReadLinks(body, &ex, &sv);
    uint64_t newEx = ex & ~e.exploded, newSv = sv & ~e.severed & ~ex;
    for (uint32_t i = 0; (newEx | newSv) && i < 64; i++) {
        if (newEx >> i & 1) QueueEnemyEvent(EV_SOSIG_LINK, e.netId, i | (1u << 8));
        if (newSv >> i & 1) QueueEnemyEvent(EV_SOSIG_LINK, e.netId, i | (2u << 8));
        static int logs = 0;  // 75: whose it was, and whether it was torn by hand
        char gone[64] = "";   // 90: a body that takes itself away pops, part by part, 15 to 25 s after it died: the game's own
        if (S.offDespawning && *(bool*)((char*)body + S.offDespawning)) {
            if (e.diedAt) snprintf(gone, sizeof(gone), " (its own despawn, %.0f s after it died)", now - e.diedAt);
            else snprintf(gone, sizeof(gone), " (its own despawn)");
        }
        if ((newEx | newSv) >> i & 1 && LogMore(logs, 30))
            LOG("an enemy's part %u was %s here (%s%s%s)%s: your friend's game is told", i, newEx >> i & 1 ? "blown off" : "cut off",
                e.deadSent ? "it was dead already, " : "",
                now - e.hitMine < 0.5 ? "your hit" : now - e.hitTheirs < 0.5 ? "your friend's doing" : "nobody's hit just then",
                now - e.gripMineAt < 0.5 ? ", while you held it: torn?" : "", gone);
    }
    e.exploded |= ex;
    e.severed |= sv;
    if ((newEx | newSv) && WholeClothes(body)) RedrawLinks(body);  // 75: put on since the last look
    if (newEx | newSv) TornLook(body);
}

static void DespawnedWhole(EnemyInfo& e, double now);  // below
// Two characters or more that weren't dead, gone from one look to the next: that was their scene
static void WithTheirScene() {
    if (!KeepersOn()) return;
    auto gone = [](const EnemyInfo& e) { return e.npc && !e.deadSent && !e.diedAt && !Alive(e.sosig); };
    int n = 0;
    for (auto& e : g_enemies) n += gone(e);
    if (n < 2) return;
    for (size_t i = g_enemies.size(); i-- > 0;) {
        EnemyInfo& e = g_enemies[i];
        if (!gone(e)) continue;
        if (e.handle) il2cpp_gchandle_free(e.handle);
        if (e.rends) il2cpp_gchandle_free(e.rends);
        g_enemies.erase(g_enemies.begin() + (long)i);
    }
    static int logs = 0;
    if (LogMore(logs, 20)) LOG("125: %d characters went with their place: nobody is told that they're gone, no shop loses its keeper", n);
}
static void WatchEnemies() {
    double now = NowSec();
    WithTheirScene();
    static uint32_t turn = 0;
    turn++;
    uint32_t nth = 0;
    for (auto& e : g_enemies) {
        nth++;
        FightSay(e, now, false);
        if (e.deadSent) {
            // 75: a dead one can still be torn apart (muscle meat) or sliced apart (a blade)
            if (Alive(e.sosig))
                if (Il2CppObject* lying = SosigBodyOf(e.sosig); Alive(lying)) FightMove(e, lying, now);
            if (TEST_SWITCH("DEADLINKS_OFF") || !e.netId || (turn + nth) % 6) continue;
            if (!Alive(e.sosig)) {
                DespawnedWhole(e, now);
                continue;
            }
            Il2CppObject* body = SosigBodyOf(e.sosig);
            if (!Alive(body)) continue;
            e.despawns = S.offDespawning && *(bool*)((char*)body + S.offDespawning);
            KeepTogether(e, body, now);
            DeadParts(e, body);
            OwedParts(e, body);
            SendNewLinks(e, body, now);
            continue;
        }
        if (!Alive(e.sosig)) {  // taken away (a despawner, a grinder), not killed
            if (e.netId && e.based && g_levelSettled > 0 && !g_levelLeaving) {
                e.gone = KeepersOn();
                e.deadSent = true;
                QueueEnemyEvent(EV_SOSIG_GONE, e.netId);
            }
            continue;
        }
        Il2CppObject* body = SosigBodyOf(e.sosig);
        if (!Alive(body)) continue;
        FightMove(e, body, now);
        bool hurt = NoteHits(e, body);
        if (!hurt && (turn + nth) % 6 == 0) NoteParts(e, body, false);
        OwedParts(e, body);
        WatchStates(e, body, NowSec());
        if ((turn + nth) % 6 == 0) {
            KeepTogether(e, body, now);
            if (now - e.seen < 60.0 && !e.bentSaid) BendWatch(e, body, now);
            LeanMend(body);
            SpinWatch(e, body, now);
            static const double looks[3] = {0.5, 3, 12};  // its clothes come a moment after it
            if (e.clothesLooks < 3 && now - e.seen > looks[e.clothesLooks]) e.clothesLooks++, WholeClothes(body);
        }
        if (!e.netId) {  // joiner: the rest waits until it's paired
            e.diedHere = BodyDead(body);
            continue;
        }
        // its limbs: right after a hit, else each enemy every few frames
        if (hurt || (turn + nth) % 6 == 0 || BodyDead(body)) SendNewLinks(e, body, now);
        if (BodyDead(body)) {
            if (e.pendingDmg > 0) QueueEnemyEvent(EV_SOSIG_DMG, e.netId, 0, e.pendingDmg);
            e.pendingDmg = 0;
            QueueEnemyEvent(EV_SOSIG_DIE, e.netId, 0);
            e.deadSent = true;
        }
    }
}

// The last of them were never seen going, so the friend's copy kept those parts until its own time was up
static void DespawnedWhole(EnemyInfo& e, double now) {
    static const bool off = TEST_SWITCH("DESPAWNALL_OFF");
    if (off || !e.despawns || !e.netId) return;
    e.despawns = false;
    if (!(g_levelSettled > 0) || g_levelLeaving) return;
    int n = 0;
    for (uint32_t i = 0; i < (uint32_t)kBodyLinks; i++)
        if (!(e.exploded >> i & 1)) QueueEnemyEvent(EV_SOSIG_LINK, e.netId, i | (1u << 8)), e.exploded |= 1ull << i, n++;
    static int logs = 0;
    if (n && LogMore(logs, 20)) LOG("124: a dead enemy (%08x) took itself away here, %.0f s after it died, %d of its parts unsaid: told, so they go in your friend's game too", e.netId, e.diedAt ? now - e.diedAt : -1, n);
}

// ==== being pushed ====

static bool HandFull(int h);  // fx.inc
struct PushMsg { uint32_t netId; uint32_t link; Vec3 v; double at; };
static std::vector<PushMsg> g_pushWait;  // shots: did the friend's harmless bullet push it already?
static void ForgetPushes() { g_pushWait.clear(); }  // the next level uses the same numbers again

static Il2CppObject* LinkBody(Il2CppObject* body, uint32_t i) {
    Il2CppObject* l = BodyLink(body, i);
    Il2CppObject* rb = UAlive(l) ? VrbBody(RefAt(l, S.offLinkVrb)) : nullptr;
    return UAlive(rb) ? rb : nullptr;
}
static Vec3 SpeedOf(Il2CppObject* rb) { return ((Vec3(*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mRbGetLin))(rb, H.mRbGetLin); }
static float Len2(Vec3 v) { return v.x * v.x + v.y * v.y + v.z * v.z; }
static Vec3 Minus(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }

static void PushLink(EnemyInfo& e, uint32_t i, Vec3 v) {
    Il2CppObject* body = SosigBodyOf(e.sosig);
    Il2CppObject* rb = Alive(body) ? LinkBody(body, i) : nullptr;
    if (!rb) return;
    if (!LyingPushOff() && Leads() && e.handled && NowSec() - e.handledAt < 0.25 && BodyLies(body)) return;  // 155: whoever is at it tells its places: it's in them
    Vec3 is = SpeedOf(rb), to = {is.x + v.x, is.y + v.y, is.z + v.z};
    ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(H.mRbLinVel))(rb, to, H.mRbLinVel);
    if (i < (uint32_t)kBodyLinks) e.lastVel[i] = to;
    e.pushedAt = NowSec();
    static int logs = 0;
    if (LogMore(logs, 40)) LOG("your friend pushed an enemy (part %u, %.1f m/s)", i, sqrtf(Len2(v)));
}
static void ApplyPush(EnemyInfo* en, const Ev& e) {
    Il2CppObject* body = SosigBodyOf(en->sosig);
    Vec3 v = {e.f[0], e.f[1], e.f[2]};
    if (!Alive(body) || !S.offLinkVrb || !H.mRbGetLin || !H.mRbLinVel || !SaneF(v.x) || !SaneF(v.y) || !SaneF(v.z)) return;
    float l = sqrtf(Len2(v));
    if (l > 12.f) v = {v.x * 12 / l, v.y * 12 / l, v.z * 12 / l};
    if ((e.b & 256) && !BodyDead(body) && BodyState(body) == 0 && S.mBallistic) {
        Mirroring m;
        ((void (*)(Il2CppObject*, float, const MethodInfo*))MethodPtr(S.mBallistic))(body, 0.8f, S.mBallistic);
        en->wasDown = true;
    }
    if (l < 0.1f) return;
    if (!(e.b & 512)) PushLink(*en, e.b & 255, v);
    else if (g_pushWait.size() < 64) g_pushWait.push_back({en->netId, e.b & 255, v, NowSec() + 0.15});
}

static bool LimpInHand(EnemyInfo& e, Il2CppObject* body);  // sosigs.inc
static void PushFrame() {
    if (!S.offLinkVrb || !H.mRbGetLin || !H.mRbLinVel || !PeerLive()) return;
    double now = NowSec();
    static Vec3 handWas[2] = {}, handSpeed[2] = {}, headWas = {};
    static double handAt = 0, fastAt[2] = {-1e9, -1e9};
    if (now - handAt > 0.03) {
        for (int h = 0; h < 2; h++) {
            float s = 1.f / (float)(now - handAt);
            handSpeed[h] = {(g_myHandPos[h].x - handWas[h].x) * s, (g_myHandPos[h].y - handWas[h].y) * s, (g_myHandPos[h].z - handWas[h].z) * s};
            handWas[h] = g_myHandPos[h];
            if (Len2(handSpeed[h]) > 1.f) fastAt[h] = now;
            const Vec3 head = {(g_myHeadPos.x - headWas.x) * s, (g_myHeadPos.y - headWas.y) * s, (g_myHeadPos.z - headWas.z) * s};
            if (Len2(Minus(handSpeed[h], head)) > 1.f) g_swungAt[h] = now;
        }
        handAt = now, headWas = g_myHeadPos;
    }
    bool full[2] = {HandFull(0), HandFull(1)};
    for (auto& e : g_enemies) {
        if (!e.netId || !Alive(e.sosig)) continue;
        Il2CppObject* body = SosigBodyOf(e.sosig);
        if (!Alive(body) || (e.diedAt && now - e.diedAt > 30)) continue;
        Il2CppObject* t0 = CallObj0(H.mCompTransform, UAlive(BodyLink(body, 0)) ? BodyLink(body, 0) : e.sosig);
        Vec3 c = GetPos(t0);
        if (Len2(Minus(c, g_myHeadPos)) > 900.f && NearestHead2(c) > 900.f) {
            e.velHave = 0;
            continue;
        }
        bool hitNow = now - e.hitMine < 0.15 && e.hitMine > 0, old = now - e.velAt > 0.1;
        if (!BodyLies(body)) e.layAt = 0;
        else if (!e.layAt) {
            e.layAt = now;
            if ((now - e.hitMine < 0.5 && e.hitMine > 0) || now - e.pushSent < 0.5) e.fellMineAt = now;
        }
        // 155: what lies for more than a moment is told by its places, by whoever leads it
        const bool places = !LyingPushOff() && !HandledOff() && e.layAt && now - e.layAt > 0.1 && (Leads() ? now - e.handledAt > 0.25 : now - e.bodyMineAt < 0.5);
        for (uint32_t i = 0; i < (uint32_t)kBodyLinks; i++) {
            Il2CppObject* rb = LinkBody(body, i);
            if (!rb) {
                e.velHave &= ~(1 << i);
                continue;
            }
            Vec3 v = SpeedOf(rb), d = Minus(v, e.lastVel[i]);
            bool known = (e.velHave >> i & 1) && !old;
            e.lastVel[i] = v;
            e.velHave |= 1 << i;
            float d2 = Len2(d);
            if (!known || !(d2 > 1.2f * 1.2f) || d2 > 1e4f) continue;
            if (now - e.jumpAt[i] > 0.3 || Len2(e.jump[i]) < d2) e.jump[i] = d;
            e.jumpAt[i] = now;
            Vec3 at = GetPos(CallObj0(H.mCompTransform, BodyLink(body, i)));
            bool byHand = false;
            for (int h = 0; h < 2; h++) byHand |= now - fastAt[h] < 0.1 && Len2(Minus(at, g_myHandPos[h])) < (full[h] ? 1.3f * 1.3f : 0.4f * 0.4f);
            if (places && byHand) {
                static int logs = 0;
                if (LogMore(logs, 20)) LOG("155: part %u of a fallen enemy (%08x) went %.1f m/s faster or slower at once: not told as a push, only where it lies is", i, e.netId, sqrtf(d2));
                if (Leads()) e.corpseMoveUntil = now + 2;
                continue;
            }
            if ((!byHand && !hitNow) || (now - e.pushSent < 0.15 && now > e.pushTail) || (now - e.pushedAt < 0.25 && !hitNow)) continue;
            if (!e.pushAt) e.pushAt = now, e.push = {0, 0, 0}, e.pushLink = -1, e.pushShot = !byHand;
            if (e.pushLink == (int)i) e.push = {e.push.x + d.x, e.push.y + d.y, e.push.z + d.z};
            else if (e.pushLink < 0 || Len2(e.push) < d2) e.pushLink = (int)i, e.push = d;
        }
        e.velAt = now;
        bool down = !BodyDead(body) && BodyState(body) == 1, fell = down && !e.wasDown && (hitNow || now - e.pushSent < 0.5);
        if (down && !e.wasDown && !fell && LimpInHand(e, body)) fell = true;  // 98: the muscle meat's grab
        e.wasDown = down;
        // told after 15 ms, so that it doesn't come late, and what the next physics steps add is told once more
        static const bool fast = !TEST_SWITCH("PUSHFAST_OFF");
        if ((e.pushAt && now - e.pushAt > (fast ? 0.015 : 0.04)) || fell) {  // a hit takes a few physics steps
            if (!e.pushAt) e.push = {0, 0, 0}, e.pushLink = 0;
            QueueEnemyEvent(EV_SOSIG_PUSH, e.netId, (uint32_t)e.pushLink | (down ? 256u : 0) | (e.pushShot ? 512u : 0), e.push.x, e.push.y, e.push.z);
            static int logs = 0;
            if (LogMore(logs, 40)) LOG("you pushed an enemy (%s, part %d, %.1f m/s%s)", e.pushShot ? "shot" : "by hand", e.pushLink, sqrtf(Len2(e.push)), down ? ", it fell" : "");
            e.pushAt = 0;
            e.pushTail = fast && now > e.pushTail ? now + 0.045 : 0;
            e.pushSent = now;
        }
    }
    for (size_t i = 0; i < g_pushWait.size();) {
        PushMsg m = g_pushWait[i];
        if (now < m.at) {
            i++;
            continue;
        }
        g_pushWait.erase(g_pushWait.begin() + i);
        EnemyInfo* e = EnemyByNet(m.netId);
        if (!e || !Alive(e->sosig)) continue;
        bool had = false;  // their bullet hit it here too
        for (int k = 0; k < kBodyLinks; k++) {
            const Vec3& j = e->jump[k];
            had |= now - e->jumpAt[k] < 0.5 && j.x * m.v.x + j.y * m.v.y + j.z * m.v.z > 0.4f * Len2(m.v);
        }
        if (!had) PushLink(*e, m.link, m.v);
    }
}

#include "run.inc"

// ==== keeping what's shared in sight ====

struct SightApi {
    bool tried = false, ok = false;
    size_t offSosig = 0, offVisible = 0, offDynamic = 0, offSuper = 0, offRooms = 0, offLastVisible = 0, offRenderers = 0;
    const MethodInfo *mRooms = nullptr, *mRestore = nullptr, *mEnable = nullptr, *mIsEnabled = nullptr, *mTime = nullptr;
    const MethodInfo *mGetOff = nullptr, *mSetOff = nullptr;  // Renderer.forceRenderingOff
    Il2CppObject* type = nullptr;
} SI;

static void ResolveSight() {
    SI.tried = true;
    Il2CppClass* Occ = FindClass("Footlong.PROcclusion", "PROccludable");
    Il2CppClass* Beh = FindClass("UnityEngine", "Behaviour");
    if (!Occ || !Beh || !S.Sosig) return;
    SI.offSosig = FieldOff(S.Sosig, "occludable");
    SI.offVisible = FieldOff(Occ, "appliedVisible");
    SI.offDynamic = FieldOff(Occ, "dynamic");
    SI.offSuper = FieldOff(Occ, "superOccluded");
    SI.offRooms = FieldOff(Occ, "inRooms");
    SI.mRooms = FindMethod(Occ, "CalculateInRooms", 0);
    SI.mRestore = FindMethod(Occ, "RestoreRendererStates", 0);
    SI.mEnable = FindMethod(Beh, "set_enabled", 1);
    SI.mIsEnabled = FindMethod(Beh, "get_enabled", 0);
    SI.type = TypeObj(Occ);
    SI.offLastVisible = FieldOff(Occ, "lastVisibleTime");
    SI.offRenderers = FieldOff(Occ, "renderers");
    if (Il2CppClass* R = FindClass("UnityEngine", "Renderer")) SI.mGetOff = FindMethod(R, "get_forceRenderingOff", 0), SI.mSetOff = FindMethod(R, "set_forceRenderingOff", 1);
    LOG("enemies' clothes hidden and shown with them: %s", SI.offRenderers && SI.mGetOff && SI.mSetOff ? "yes" : "no");
    if (Il2CppClass* T = FindClass("UnityEngine", "Time")) SI.mTime = FindMethod(T, "get_timeSinceLevelLoad", 0);
    LOG("enemies near your friend keep moving here: %s", SI.offLastVisible && SI.mTime ? "yes" : "no");
    SI.ok = SI.offSosig && SI.offVisible && SI.offDynamic && SI.offSuper && SI.offRooms && SI.mRooms && SI.mRestore &&
            SI.mEnable && SI.mIsEnabled;
    LOG("far-away things stay in sight: %s", SI.ok ? "yes" : "no");
}

static int g_outOfRooms = 0;
static void KeepInSight(Il2CppObject* occ) {
    if (!UAlive(occ)) return;
    *(bool*)((char*)occ + SI.offDynamic) = true;
    if (!SafeCall(SI.mRooms, occ, nullptr, "finding a thing's rooms")) return;
    Il2CppObject* list = RefAt(occ, SI.offRooms);
    int rooms = list ? *(int*)((char*)list + 0x18) : 0;
    const uint8_t* vis = (uint8_t*)occ + SI.offVisible;  // bool?: { has, value }
    bool on = ((bool (*)(Il2CppObject*, const MethodInfo*))MethodPtr(SI.mIsEnabled))(occ, SI.mIsEnabled);
    if (on && !rooms && vis[0] && !vis[1]) {  // hidden, and no room would ever show it
        bool no = false;
        void* a[1] = {&no};
        SafeCall(SI.mEnable, occ, a, "showing a hidden thing");
        *(bool*)((char*)occ + SI.offSuper) = false;  // a body that's out of sight doesn't move either
        SafeCall(SI.mRestore, occ, nullptr, "showing a hidden thing");
        if (LogMore(g_outOfRooms, 10)) LOG("something shared was hidden because it's in no room; shown now");
    } else if (!on && rooms) {
        bool yes = true;
        void* a[1] = {&yes};
        SafeCall(SI.mEnable, occ, a, "back to the game's own hiding");
    }
}

// ==== clothes hidden and shown with their Sosig ====
struct OffRend { GcHandle rend, occ; Il2CppObject* is; };  // is: what `rend` holds, only compared; it can't be reused while held
static std::vector<OffRend> g_offRends;
static int g_rendFixes = 0;
static bool RendOff(Il2CppObject* r) { return ((bool (*)(Il2CppObject*, const MethodInfo*))MethodPtr(SI.mGetOff))(r, SI.mGetOff); }
static void SetRendOff(Il2CppObject* r, bool off) { ((void (*)(Il2CppObject*, bool, const MethodInfo*))MethodPtr(SI.mSetOff))(r, off, SI.mSetOff); }
static bool InRendList(Il2CppObject* occ, Il2CppObject* r) {
    Il2CppObject* list = RefAt(occ, SI.offRenderers);
    void* items = list ? *(void**)((char*)list + 0x10) : nullptr;
    int n = list ? *(int*)((char*)list + 0x18) : 0;
    if (!items || n < 0 || (uint32_t)n > il2cpp_array_length(items)) return false;
    for (int i = 0; i < n; i++)
        if ((Il2CppObject*)ArrayAt(items, (uint32_t)i) == r) return true;
    return false;
}
static void FitRenderers(Il2CppObject* occ) {
    if (!SI.offRenderers || !SI.mGetOff || !SI.mSetOff || !UAlive(occ)) return;
    const uint8_t* vis = (uint8_t*)occ + SI.offVisible;  // bool?: { has, value }
    if (!vis[0]) return;  // not decided yet: the game hasn't touched them
    bool hidden = !vis[1];
    Il2CppObject* list = RefAt(occ, SI.offRenderers);
    void* items = list ? *(void**)((char*)list + 0x10) : nullptr;
    int n = list ? *(int*)((char*)list + 0x18) : 0;
    if (!items || n <= 0 || (uint32_t)n > il2cpp_array_length(items)) return;
    for (int i = 0; i < n; i++) {
        Il2CppObject* r = (Il2CppObject*)ArrayAt(items, (uint32_t)i);
        if (!UAlive(r)) continue;
        if (RendOff(r) != hidden) {
            SetRendOff(r, hidden);
            if (LogMore(g_rendFixes, 10)) LOG("a Sosig's clothes didn't fit how it's shown (%s); now they do", hidden ? "shown while it's hidden" : "hidden while it's shown");
        }
        if (hidden) {  // to switch it on again if it leaves the list while off
            bool known = false;
            for (auto& o : g_offRends) known |= o.is == r;
            if (!known && g_offRends.size() < 512) g_offRends.push_back({il2cpp_gchandle_new(r, false), il2cpp_gchandle_new(occ, false), r});
        }
    }
}
static void ReleaseOffRends(bool all) {
    for (size_t i = g_offRends.size(); i-- > 0;) {
        OffRend& o = g_offRends[i];
        Il2CppObject *r = il2cpp_gchandle_get_target(o.rend), *occ = il2cpp_gchandle_get_target(o.occ);
        bool keep = !all && UAlive(r) && UAlive(occ) && ((uint8_t*)occ + SI.offVisible)[0] && !((uint8_t*)occ + SI.offVisible)[1] && InRendList(occ, r);
        if (keep) continue;
        if (!all && UAlive(r) && !(UAlive(occ) && InRendList(occ, r)) && RendOff(r)) {
            SetRendOff(r, false);  // taken off while hidden: nothing would ever show it again
            if (LogMore(g_rendFixes, 10)) LOG("something a Sosig took off while hidden stayed invisible; shown now");
        }
        il2cpp_gchandle_free(o.rend);
        il2cpp_gchandle_free(o.occ);
        g_offRends.erase(g_offRends.begin() + (long)i);
    }
}

// ==== awake near the friend ====
static const float kAwakeDist = 40.f;
static void Wake(Il2CppObject* occ, float t) {
    if (UAlive(occ)) *(float*)((char*)occ + SI.offLastVisible) = t;
}
static bool NearFriend(Vec3 p) {
    return NearestHead2(p) < kAwakeDist * kAwakeDist;
}
static void WakeWeenies(float t);  // weenies.inc
static void KeepAwakeNearFriend() {
    if (!SI.offLastVisible || !SI.mTime || !FriendsHere()) return;
    float t = ((float (*)(const MethodInfo*))MethodPtr(SI.mTime))(SI.mTime);
    int n = 0;
    for (auto& e : g_enemies) {
        Vec3 at;
        if (!e.netId || !Alive(e.sosig) || !EnemyCorePos(e.sosig, &at) || !NearFriend(at)) continue;
        Wake(RefAt(e.sosig, SI.offSosig), t);
        n++;
    }
    WakeWeenies(t);
    static int logged = -1;
    if ((n > 0) != (logged > 0) && n != logged) {
        if (n) LOG("%d enem%s near your friend kept moving here (out of your sight)", n, n == 1 ? "y" : "ies");
        logged = n;
    }
}

static void NearNote(double now) {
    static double last = 0;
    static int logs = 0;
    static const MethodInfo* inTree = U.GameObject ? FindMethod(U.GameObject, "get_activeInHierarchy", 0) : nullptr;
    if (now - last < 15.0) return;
    last = now;
    struct { int near, hidden, noRoom, off, alone; float first; } n[kMaxPlayers] = {};
    Vec3 at[kMaxPlayers];
    bool here[kMaxPlayers] = {true};
    int alive = 0;
    EachFriend([&] { here[g_who] = FriendHere(); });
    for (int s = 0; s < kMaxPlayers; s++) at[s] = here[s] ? PlayerHead(s) : Vec3{0, 0, 0}, n[s].first = 1e9f;
    for (auto& e : g_enemies) {
        Vec3 p;
        if (!Alive(e.sosig) || EnemyIsDead(e) || !EnemyCorePos(e.sosig, &p)) continue;
        alive++;
        Il2CppObject *occ = RefAt(e.sosig, SI.offSosig), *go = CallObj0(H.mCompGameObject, e.sosig), *list = Alive(occ) ? RefAt(occ, SI.offRooms) : nullptr;
        const uint8_t* vis = Alive(occ) ? (uint8_t*)occ + SI.offVisible : nullptr;
        const bool off = inTree && Alive(go) && !((bool (*)(Il2CppObject*, const MethodInfo*))MethodPtr(inTree))(go, inTree);
        for (int s = 0; s < kMaxPlayers; s++) {
            const float far = here[s] ? sqrtf(Dist2(p, at[s])) : 1e9f;
            n[s].first = fminf(n[s].first, far);
            if (!(far < 30.f)) continue;
            n[s].near++, n[s].off += off, n[s].alone += !e.netId, n[s].hidden += vis && vis[0] && !vis[1], n[s].noRoom += list && *(int*)((char*)list + 0x18) <= 0;
        }
    }
    for (int s = 0; alive && s < kMaxPlayers; s++)
        if (here[s] && LogMore(logs, 200))
            LOG("155: %d living enemies here; %d within 30 m of %s: %d of those not drawn here now, %d in no room, %d switched off, %d not paired; the nearest %.0f m away", alive, n[s].near, s ? "your friend" : "you", n[s].hidden, n[s].noRoom, n[s].off,
                n[s].alone, n[s].first);
}

static void KeepItemsInSight();  // shareditems.inc
static void SightFrame() {
    if (!SI.tried) ResolveSight();
    static double last = 0;
    static size_t next = 0;
    double now = NowSec();
    if (!SI.ok || !PeerLive() || now - last < 0.05) return;
    last = now;
    KeepAwakeNearFriend();
    NearNote(now);
    static int tick = 0;
    if (++tick % 20 == 0) KeepItemsInSight();
    if (tick % 5 == 0) ReleaseOffRends(false);
    // a few at a time: each about twice a second
    for (size_t k = 0, n = g_enemies.size(), few = n / 10 + 1; k < few && k < n; k++) {
        EnemyInfo& e = g_enemies[next++ % n];
        if (e.netId && Alive(e.sosig)) KeepInSight(RefAt(e.sosig, SI.offSosig)), FitRenderers(RefAt(e.sosig, SI.offSosig));
    }
}

// --- enemies only one of the games has (reinforcements come at their own time in each)

// The kind of enemy (its SosigProfile) with that name hash
static std::vector<std::pair<uint32_t, GcHandle>> g_profiles;
static void ForgetProfiles() {
    for (auto& p : g_profiles) il2cpp_gchandle_free(p.second);
    g_profiles.clear();
}
static Il2CppObject* ProfileOf(uint32_t hash) {
    for (size_t i = 0; i < g_profiles.size(); i++) {
        if (g_profiles[i].first != hash) continue;
        Il2CppObject* p = il2cpp_gchandle_get_target(g_profiles[i].second);
        if (Alive(p)) return p;
        il2cpp_gchandle_free(g_profiles[i].second);
        g_profiles.erase(g_profiles.begin() + (long)i);
        break;
    }
    void* arr = ((void* (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mFindAll))(S.profileType, H.mFindAll);
    for (uint32_t i = 0, n = arr ? il2cpp_array_length(arr) : 0; i < n; i++) {
        Il2CppObject* p = (Il2CppObject*)ArrayAt(arr, i);
        char nm[96] = "";
        if (!Alive(p)) continue;
        ObjName(p, nm, sizeof(nm));
        if (Fnv(nm) != hash) continue;
        g_profiles.push_back({hash, il2cpp_gchandle_new(p, false)});
        return p;
    }
    return nullptr;
}
static Il2CppObject* PressOut(Vec3 at, Il2CppObject* prof, int32_t team, bool noLoot, int32_t seed, double* lasts);  // world.inc
static bool DispenserBusy(Vec3 at);
// Make the other game's enemy here too, under its id
static bool MakeEnemy(const HostSpawn& hs) {
    if (!S.mSpawnSosig || !S.profileType || !H.mFindAll || !Alive(g_aiManager)) return false;
    Il2CppObject* prof = ProfileOf(hs.profHash);
    if (!prof) return false;
    char nm[96] = "";
    ObjName(prof, nm, sizeof(nm));
    Vec3 pos = {hs.pos.x, hs.pos.y - g_coreHeight, hs.pos.z};
    Quat rot = {0, 0, 0, 1};
    Vec3 floor;  // 155: told is where its middle was, in the air perhaps, or a crouching one's: its feet go on the ground below
    if (const bool found = WalkFloor(pos, 2.5f, &floor); !found || fabsf(floor.y - pos.y) > 0.15f) {
        static int logs = 0;
        if (LogMore(logs, 20)) LOG("155: your friend's enemy (%08x) is made here with its feet %s", hs.netId, found ? "on the ground, not where its height said" : "where its height says: no ground to walk on within 2.5 m");
        if (found && LogMore(logs, 20)) LOG("155: ...%.2f m %s, %.2f m aside", fabsf(floor.y - pos.y), floor.y < pos.y ? "lower" : "higher", sqrtf((floor.x - pos.x) * (floor.x - pos.x) + (floor.z - pos.z) * (floor.z - pos.z)));
        if (found) pos = floor;
    }
    int32_t team = hs.team, seed = (int32_t)(hs.netId * 7919u);
    bool noLoot = false;
    float yaw = 0;
    if (SetupSpawn(hs.netId, &seed, &noLoot, &yaw)) rot = {0, sinf(yaw / 114.59156f), 0, cosf(yaw / 114.59156f)};
    void* a[6] = {prof, &pos, &rot, &team, &noLoot, &seed};
    double lasts = 0;
    Il2CppObject* s = hs.late ? PressOut(hs.pos, prof, team, noLoot, seed, &lasts) : nullptr;
    if (!s) s = SafeInvoke(S.mSpawnSosig, g_aiManager, a, "making an enemy");
    if (!Alive(s)) return false;
    EnemyInfo* e = EnemyBySosig(s);
    if (!e) e = &TrackEnemy(s);
    e->netId = hs.netId;
    e->spawnPos = hs.pos;
    e->copy = true;
    if (lasts > 0) e->outUntil = NowSec() + lasts;
    g_copiesMade++;
    LOG("%s from your friend's game joins yours", nm);
    if (SosigSetup* u = SetupFor(hs.netId)) ApplySetup(*e, *u);
    CatchUp(e, hs);
    return true;
}

// How long a Sosig only the joiner's game has is there before the host is told
static double StrayWait(bool late, bool facility) {
    static const bool fast = !TEST_SWITCH("STRAYFAST_OFF");
    return !late ? 8.0 : fast && !facility ? 0.1 : 0.8;
}
// No more than 60 at once are made here; only those still here count
static int CopiesHere() {
    static const bool off = TEST_SWITCH("COPYCAP_OFF");
    if (off) return g_copiesMade;
    int n = 0;
    for (auto& e : g_enemies) n += e.copy && Alive(e.sosig);
    return n;
}
static void ShareStrays(uint32_t scene) {
    static double last = 0, playingSince = 0;
    static uint32_t key = 0;
    double now = NowSec();
    // 88: the friend's come without a noticeable delay
    static const bool fast = StrayWait(true, false) < 0.5;
    // Three made in one frame: 41 ms here, some 100 on a headset
    static const bool ease = !TEST_SWITCH("SPAWNEASE_OFF");
    static double cost = 0;
    if (now - last < (fast ? ease ? fmin(0.4, fmax(0.05, 4 * cost)) : 0.05 : 0.3)) return;
    last = now, cost = 0;
    int made = 0;
    bool playing = g_levelSettled > 0 && !g_levelLeaving;
    if (!playing || key != g_enemyLevelKey) {
        key = g_enemyLevelKey;
        playingSince = now;
        return;
    }
    if (!AnyFriend([&] { return PeerLive() && g_remote.sceneHash == scene; })) return;
    const bool leads = Leads();
    const int lead = leads ? 0 : LeadSlot();
    // what a level starts with is there in both games and gets paired; give that time
    bool paired = now - playingSince >= 10.0;
    for (auto& hs : g_hostSpawns) {
        if (hs.matched || hs.tried || hs.dead || !SpawnCounts(hs, lead)) continue;
        if (!hs.late && (!paired || (!leads && !(hs.netId & kStrayBit) && now - hs.since < 6.0))) continue;  // ours may still come (22: one only another guest has: no, it would be here)
        if (hs.team <= 0 && (!hs.late || hs.npc)) continue;  // friendly characters belong to the level itself
        if (CopiesHere() >= 60) {
            static double told = -1e9;
            if (now - told > 30) LOG("60 of your friend's enemies stand here already: the next come as those go");
            told = now;
            continue;
        }
        if (hs.late && !SetupFor(hs.netId) && now - hs.since < 1.0 && !TEST_SWITCH("SOSIGSETUP_OFF")) continue;  // how it was made is on its way
        if (hs.late && now - hs.since < 5.0 && DispenserBusy(hs.pos)) continue;  // 155: one after the other, as there
        hs.tried = true;
        const double from = NowSec();
        hs.matched = MakeEnemy(hs);
        cost = NowSec() - from;
        if (!hs.matched) LOG("an enemy of your friend's (%08x) can't be made here", hs.profHash);
        if (!fast || ease || ++made >= 3) return;  // each costs a few ms: the rest in the next 0.05 s
    }
    if (leads) return;
    for (auto& e : g_enemies) {
        if (e.netId || e.deadSent || EnemyIsDead(e) || now - e.seen < StrayWait(e.late, g_here.fac) || (!e.late && !paired)) continue;
        if (!S.offSosigTeam || (*(int*)((char*)e.sosig + S.offSosigTeam) <= 0 && (!e.late || IsNpc(e.sosig)))) continue;
        e.netId = kStrayBit | IdRange() | g_nextStrayId++;
        AnnounceEnemy(e);
        e.resend = false;
        TellState(e);
    }
}

// ==== apply events -- ====

// 60, 90: does the friend's bleeding speed count for ours?
static bool BleedCounts(EnemyInfo& e, float bleed, double now) {
    static const bool off = TEST_SWITCH("BLEEDHOLD_OFF");
    float before = e.bleedUntil > now ? e.bleedTold : 0;
    e.bleedTold = bleed;
    return off || now - e.bleedSentAt > 2.0 || (bleed > before + 0.05f && bleed > e.bleedSent + 0.05f);
}
// N6: both hurt one within the tenth of a second the news takes, and it only dies of both together
static bool KillFallsToUs(EnemyInfo& e, Il2CppObject* body, float amount, bool friendsDied) {
    static const bool off = TEST_SWITCH("SHAREDKILL_OFF");
    if (off || friendsDied || !e.netId || !(e.hitMine > 0 && NowSec() - e.hitMine < 1.0)) return false;
    if (*(float*)((char*)body + S.offMustard) - amount > 0) return false;  // it lives on
    if (e.pendingDmg > 0) return true;
    if (MineCounts()) return false;
    for (auto& q : E.outbox)
        if (q.type == EV_SOSIG_DMG && q.a == e.netId) return true;
    return false;
}
static void ApplyDamage(EnemyInfo* en, float amount, float bleed) {
    Il2CppObject* body = SosigBodyOf(en->sosig);
    if (amount > 0 && amount <= 1e6f) FightTheirs(*en, amount);  // also what comes after it died: the same sum as in their log
    if (!(amount > 0) || amount > 1e6f || !Alive(body) || BodyDead(body)) return;
    // 60: it bleeds in the friend's game: ours bleeds too, so the game sprays mustard and plays its sound
    if (bleed > 0 && bleed < 1000 && S.offBleedRate && !TEST_SWITCH("BLEED_OFF")) {
        float& r = *(float*)((char*)body + S.offBleedRate);
        if (BleedCounts(*en, bleed, NowSec()) && !(r >= bleed)) r = bleed;
        if (!(en->bleedUntil > NowSec())) {
            static int logs = 0;
            if (LogMore(logs, 8)) LOG("an enemy bleeds in your friend's game: it bleeds here too");
        }
        en->bleedUntil = NowSec() + 1.0;
    }
    float owed = en->bleedOwed < amount ? en->bleedOwed : amount;
    en->bleedOwed -= owed;
    amount -= owed;
    if (!(amount > 0.0001f)) return;
    // So yours is noted first
    static const bool keep = !TEST_SWITCH("GOREKEEP_OFF");
    if (keep && en->based && en->netId) NoteHits(*en, body);
    bool ours = KillFallsToUs(*en, body, amount, g_evDies);
    Mirroring m;
    if (ours) {
        g_ecoMirror = false, g_killOurs = body;
        static int logs = 0;
        if (LogMore(logs, 20)) LOG("N6: you both hurt an enemy (%08x) at once and it died of both: the kill counts in your game", en->netId);
    }
    en->hitTheirs = NowSec();
    en->sharedDmg += amount;
    ((void (*)(Il2CppObject*, float, void*, const MethodInfo*))MethodPtr(S.mDeplete))(body, amount, g_zeroDamage,
                                                                                    S.mDeplete);
    g_killOurs = nullptr;
    Rebase(en, body);
}

// ==== 73: dizzy, staggered, stunned ====
static struct {
    bool tried, ok;
    size_t offTrauma, offTraumaAt, offStagger, offStaggerAt, offStun, offStunEnd, offConcThr;
    const MethodInfo *mTime, *mStunSet, *mLevelTime;
} ST;
static void ResolveStates() {
    ST.tried = true;
    Il2CppClass* B = S.SosigBody;
    Il2CppClass* T = FindClass("Footlong", "BoolTimer");
    ST.offTrauma = B ? FieldOff(B, "headTraumaAmount") : 0;
    ST.offTraumaAt = B ? FieldOff(B, "lastHeadTraumaDamageTime") : 0;
    ST.offStagger = B ? FieldOff(B, "staggerAmount") : 0;
    ST.offStaggerAt = B ? FieldOff(B, "lastStaggerDamageTime") : 0;
    ST.offStun = B ? FieldOff(B, "_stunned") : 0;
    size_t reset = T ? FieldOff(T, "resetTime") : 0;
    ST.offStunEnd = ST.offStun && reset >= 0x10 ? ST.offStun + reset - 0x10 : 0;  // a struct's fields count from after the object header
    ST.mStunSet = T ? FindMethod(T, "Set", 1) : nullptr;
    ST.offConcThr = B ? FieldOff(B, "concussionThreshold") : 0;
    if (Il2CppClass* Tm = FindClass("UnityEngine", "Time")) {
        ST.mTime = FindMethod(Tm, "get_time", 0);
        ST.mLevelTime = FindMethod(Tm, "get_timeSinceLevelLoad", 0);
    }
    ST.ok = ST.offTrauma && ST.offTraumaAt && ST.offStagger && ST.offStaggerAt && ST.mTime;
    LOG("enemies dizzy, staggered, stunned: %s%s", ST.ok ? "shared" : "not shared (something wasn't found)",
        ST.ok && !(ST.offStunEnd && ST.mStunSet) ? " (stunned: not found)" : "");
}
static float GameTime() { return ((float (*)(const MethodInfo*))MethodPtr(ST.mTime))(ST.mTime); }
// 73: the game stamps a blow's dizziness and stagger with Time.timeSinceLevelLoad and wears them off against that
static float LevelTime() {
    static const bool old = TEST_SWITCH("DIZZYTIME_OFF");
    if (old || !ST.mLevelTime) return GameTime();
    return ((float (*)(const MethodInfo*))MethodPtr(ST.mLevelTime))(ST.mLevelTime);
}
static void ReadStates(Il2CppObject* body, float* trauma, float* stagger, float* stunEnd) {
    *trauma = *(float*)((char*)body + ST.offTrauma);
    *stagger = *(float*)((char*)body + ST.offStagger);
    *stunEnd = ST.offStunEnd ? *(float*)((char*)body + ST.offStunEnd) : 0;
}
// WatchEnemies, each enemy: did your hit make it dizzier, stagger it or stun it?
static void WatchStates(EnemyInfo& e, Il2CppObject* body, double now) {
    if (!ST.tried) ResolveStates();
    if (!ST.ok || TEST_SWITCH("STATES_OFF")) return;
    float tr, sg, se;
    ReadStates(body, &tr, &sg, &se);
    bool up = tr > e.trauma + 0.01f || sg > e.stagger + 0.01f || se > e.stunEnd + 0.05f;
    bool mine = e.hitMine > 0 && now - e.hitMine < 0.3;
    if (up && mine && e.netId && now - e.stateSent > 0.1 && !BodyDead(body)) {
        e.stateSent = now;
        float left = se - GameTime();
        QueueEnemyEvent(EV_SOSIG_STATE, e.netId, 0, tr, sg, left > 0 ? left : 0);
        static int logs = 0;
        if (LogMore(logs, 12)) LOG("your hit left an enemy %s%s%s: so is your friend's", tr > e.trauma + 0.01f ? "dizzier " : "",
                             sg > e.stagger + 0.01f ? "staggered " : "", left > 0 ? "stunned" : "");
    }
    e.trauma = tr, e.stagger = sg, e.stunEnd = se;
}
static void ApplyState(EnemyInfo* en, const Ev& ev) {
    if (!ST.tried) ResolveStates();
    Il2CppObject* body = SosigBodyOf(en->sosig);
    if (!ST.ok || TEST_SWITCH("STATES_OFF") || !Alive(body) || BodyDead(body)) return;
    float tr = ev.f[0], sg = ev.f[1], left = ev.f[2], now = GameTime();
    if (!(tr >= 0 && tr < 1e5f && sg >= 0 && sg < 1e5f && left >= 0 && left < 600)) return;
    Mirroring m;
    float& t = *(float*)((char*)body + ST.offTrauma);
    float stamp = LevelTime();
    if (tr > t) t = tr, *(float*)((char*)body + ST.offTraumaAt) = stamp;
    float& g = *(float*)((char*)body + ST.offStagger);
    if (sg > g) g = sg, *(float*)((char*)body + ST.offStaggerAt) = stamp;
    if (left > 0 && ST.offStunEnd && ST.mStunSet && *(float*)((char*)body + ST.offStunEnd) < now + left - 0.05f) {
        static const bool keep = TEST_SWITCH("STUNDIZZY_OFF");
        if (tr < t && !keep) t = tr;  // 73: the game's stun ends the dizziness; ours stayed dizzy on top of it
        ((void (*)(void*, float, const MethodInfo*))MethodPtr(ST.mStunSet))((char*)body + ST.offStun, left, ST.mStunSet);
        DisarmStunned(en->sosig);
    }
    ReadStates(body, &en->trauma, &en->stagger, &en->stunEnd);  // what we wrote isn't a hit of ours: not sent back
    static int logs = 0;
    if (LogMore(logs, 12)) LOG("your friend's hit left an enemy dizzy %.0f, staggered %.0f, stunned %.1f s: the same here", tr, sg, left);
}

// 73: dizzy is the game's "Concussed": head trauma over the body's threshold
static bool Dizzy(Il2CppObject* body) {
    if (!ST.tried) ResolveStates();
    if (!ST.ok || !ST.offConcThr || !Alive(body)) return false;
    float thr = *(float*)((char*)body + ST.offConcThr), tr = *(float*)((char*)body + ST.offTrauma);
    return thr > 0 && tr > thr;
}
// 73, joiner: the host's word on who is dizzy, all along
static void DizzyFollow(EnemyInfo& e, Il2CppObject* body, double now) {
    static const bool off = TEST_SWITCH("DIZZYFLAG_OFF");
    if (off || !ST.tried) {
        if (!ST.tried) ResolveStates();
        return;
    }
    if (!ST.ok || !ST.offConcThr || TEST_SWITCH("STATES_OFF")) return;
    bool there = e.hostFlags & PF_DIZZY;
    if (there) e.dizzyOffSince = 0, e.dizzyOnSince = e.dizzyOnSince ? e.dizzyOnSince : now;
    else e.dizzyOnSince = 0, e.dizzyOffSince = e.dizzyOffSince ? e.dizzyOffSince : now;
    float thr = *(float*)((char*)body + ST.offConcThr);
    float& tr = *(float*)((char*)body + ST.offTrauma);
    if (!(thr > 0)) return;
    bool here = tr > thr;
    static int logs = 0;
    // at once: in a gap the two would stumble apart
    static const bool slow = TEST_SWITCH("DIZZYNOW_OFF");
    if (there && !here && now - e.dizzyOnSince >= (slow ? 0.3 : 0.0) && (slow || now - e.hitMine > 0.1)) {
        tr = thr + 1, *(float*)((char*)body + ST.offTraumaAt) = LevelTime();
        if (LogMore(logs, 20)) LOG("an enemy is dizzy in the host's game and wasn't here: now it is");
    } else if (!there && here && now - e.dizzyOffSince > (slow ? 0.5 : 0.1) && now - e.hitMine > 1.0) {
        tr = thr;
        if (LogMore(logs, 20)) LOG("an enemy isn't dizzy in the host's game any more: here neither");
    } else
        return;
    ReadStates(body, &e.trauma, &e.stagger, &e.stunEnd);  // our doing: not a blow to send
}
// Right after the game's, the host's speed is set again (the host's real speed, which already holds the host's stumble)
static void (*orig_LocoUpdate)(Il2CppObject*, const MethodInfo*) = nullptr;
// The same method also turns a dizzy one by noise, so its copy faced and swayed its own way however right its place was
static void DizzyTurn(Il2CppObject* t, float hostYaw) {
    static const bool off = TEST_SWITCH("DIZZYTURN_OFF");
    if (off || !Alive(t) || !SaneF(hostYaw)) return;
    Pose p = ReadPose(t);
    float is = YawOf(p), d = fmodf(hostYaw - is, 360.f);
    if (d > 180) d -= 360;
    if (d < -180) d += 360;
    float r = (is + d * 0.35f) / 57.29578f / 2;
    SetPosRot(t, {p.px, p.py, p.pz}, {0, sinf(r), 0, cosf(r)});
}
static void LocoAfter(Il2CppObject* loco) {
    static const bool off = TEST_SWITCH("DIZZYPATH_OFF");
    const bool lead = Leads();
    if (lead && loco) HostStumble(loco);
    if (lead || !loco || !S.moveOk || !PeerLive()) return;
    static size_t next = 0;
    EnemyInfo* en = NextEnemy(next, [&](const EnemyInfo& x) { return x.loco == (uintptr_t)loco; });
    if (!en) return;
    EnemyInfo& e = *en;
    double now = NowSec();
    if (!Alive(e.sosig) || (S.offLocoSosig && RefAt(loco, S.offLocoSosig) != e.sosig)) return;
    SameTarget(e, now);
    if (off || now - e.steerAt > 0.1) return;
    Il2CppObject* body = SosigBodyOf(e.sosig);
    Il2CppObject* nav = RefAt(loco, S.offNav);
    if (!Dizzy(body) || !Alive(nav)) return;
    // get_velocity is how fast it really went in the last step, not what was just set
    Vec3 was = S.mGetVel ? ((Vec3(*)(Il2CppObject*, const MethodInfo*))MethodPtr(S.mGetVel))(nav, S.mGetVel) : Vec3{0, 0, 0};
    ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(S.mVelocity))(nav, e.steerVel, S.mVelocity);
    if (now - e.hostAt < 0.5) DizzyTurn(EnemyFeet(e.sosig, nullptr), e.hostYaw);
    static int logs = 0;
    if (now - e.dizzyLogAt > 5 && LogMore(logs, 10)) {
        e.dizzyLogAt = now;
        LOG("a dizzy enemy stumbles along the host's path here (asked for %.1f m/s, it goes %.1f)", sqrtf(e.steerVel.x * e.steerVel.x + e.steerVel.z * e.steerVel.z),
            sqrtf(was.x * was.x + was.z * was.z));
    }
}
// Which way it looks, right before the game turns it
static void FaceBefore(Il2CppObject* loco) {
    static const bool off = TEST_SWITCH("FACESAME_OFF");
    if (off || !loco || !S.mFace || !S.moveOk || Leads() || !PeerLive()) return;
    static size_t next = 0;
    EnemyInfo* e = NextEnemy(next, [&](const EnemyInfo& x) { return x.loco == (uintptr_t)loco; });
    const double now = NowSec();
    if (!e || !e->netId || !Alive(e->sosig) || (S.offLocoSosig && RefAt(loco, S.offLocoSosig) != e->sosig) || now - e->hostAt > 0.5 || now - e->gripMineAt < 0.5 || now < e->outUntil) return;
    Il2CppObject* t = EnemyFeet(e->sosig, nullptr);
    if (!t) return;
    const float r = e->hostYaw / 57.29578f;
    Vec3 to = {sinf(r), 0, cosf(r)};
    OwnFacing(*e, GetPos(t), now, &to);
    ((void (*)(Il2CppObject*, Vec3, bool, float, const MethodInfo*))MethodPtr(S.mFace))(loco, to, true, 0.3f, S.mFace);
    if (S.mNoGlance) ((void (*)(Il2CppObject*, const MethodInfo*))MethodPtr(S.mNoGlance))(loco, S.mNoGlance);
}
static void hk_LocoUpdate(Il2CppObject* self, const MethodInfo* m) {
    FaceBefore(self);
    if (orig_LocoUpdate) orig_LocoUpdate(self, m);
    LocoAfter(self);
}

static void ApplyDeath(EnemyInfo* en) {
    Il2CppObject* body = SosigBodyOf(en->sosig);
    en->deadSent = true;
    if (!Alive(body) || BodyDead(body)) return;
    Mirroring m;
    ((void (*)(Il2CppObject*, void*, const MethodInfo*))MethodPtr(S.mDie))(body, g_zeroDamage, S.mDie);
}

// The mod frees the part with SosigLink's own methods
static bool RedrawLinks(Il2CppObject* body) {
    if (TEST_SWITCH("LINKLOOK_OFF") || !S.offLinkLook || !UAlive(body)) return false;
    Il2CppObject* act = RefAt(body, S.offLinkLook);
    if (!Alive(act)) return false;  // a skinner that subscribes later reads the flags itself
    if (!S.mActionInvoke) S.mActionInvoke = FindMethod(il2cpp_object_get_class(act), "Invoke", 0);
    if (!S.mActionInvoke) return false;
    Mirroring mirroring;
    SafeInvoke(S.mActionInvoke, act, nullptr, "redrawing an enemy that lost a part");
    return true;
}
// 111: when a part bursts the game also takes off what it wore, and a corpse goes by its parts bursting one after another
static void PartClothes(Il2CppObject* body, Il2CppObject* link, uint32_t idx) {
    static const bool off = TEST_SWITCH("LINKCLOTHES_OFF");
    static bool looked = false;
    if (off || !UAlive(body) || !UAlive(link)) return;
    if (!looked) {
        looked = true;
        if (!S.mPartClothes) S.mPartClothes = FindMethod(S.SosigBody, "RemoveLinkClothingCoroutine", 1);
        if (!S.mStartCo) S.mStartCo = FindMethod(FindClass("UnityEngine", "MonoBehaviour"), "StartCoroutine", 1, "System.Collections.IEnumerator");
        if (!S.mPartClothes || !S.mStartCo) LOG("111: a burst part's clothes stay (something wasn't found)");
    }
    if (!S.mPartClothes || !S.mStartCo) return;
    void* a[1] = {link};
    Il2CppObject* co = SafeInvoke(S.mPartClothes, body, a, "a burst part's clothes");
    if (!Alive(co)) return;
    void* c[1] = {co};
    SafeInvoke(S.mStartCo, body, c, "taking off a burst part's clothes");
    static int logs = 0;
    if (LogMore(logs, 20)) LOG("111: part %u burst as in your friend's game: what it wore goes with it", idx);
}
static void ApplyLink(EnemyInfo* en, uint32_t idx, uint32_t kind) {
    Il2CppObject* body = SosigBodyOf(en->sosig);
    // limbs are named by their linkIndex, as ReadLinks does, which needn't be their place in the list
    Il2CppObject* link = nullptr;
    for (uint32_t i = 0; i < 64 && Alive(body) && S.offLinkIndex && !link; i++) {
        Il2CppObject* l = BodyLink(body, i);
        if (l && (*(uint32_t*)((char*)l + S.offLinkIndex) & 63) == idx) link = l;
    }
    if (!link && Alive(body)) link = BodyLink(body, idx);
    static int logs = 0;
    if (!Alive(link)) {
        if (LogMore(logs, 30)) LOG("your friend's enemy lost part %u, which this one doesn't have here", idx);
        return;
    }
    Mirroring mirroring;
    auto flag = [&](const MethodInfo* m) {
        return m && ((bool (*)(Il2CppObject*, const MethodInfo*))MethodPtr(m))(link, m);
    };
    bool burst = flag(S.mIsExploded), wasApart = burst || flag(S.mIsSevered);
    if (kind == 1 && S.mExplode && !flag(S.mIsExploded))
        ((void (*)(Il2CppObject*, float, const MethodInfo*))MethodPtr(S.mExplode))(link, 1.0f, S.mExplode);
    else if (kind == 2 && S.mSever && !flag(S.mIsSevered) && !flag(S.mIsExploded))
        ((void (*)(Il2CppObject*, const MethodInfo*))MethodPtr(S.mSever))(link, S.mSever);
    bool apart = flag(kind == 1 ? S.mIsExploded : S.mIsSevered);
    if (kind == 1 && apart && !burst) PartClothes(body, link, idx);
    WholeClothes(body);  // 75: before they're drawn again
    // 75: the game's own sever plays the body's severSound; the part freed here made none
    if (kind == 2 && apart && !wasApart && S.offSeverSound && !TEST_SWITCH("SEVERFX_OFF")) {
        const uint8_t* g = (const uint8_t*)body + S.offSeverSound;
        bool any = false;
        for (int i = 0; i < 16; i++) any |= g[i] != 0;
        if (any) PlayEventAt(link, g, "a torn-off part's sound");
    }
    bool drawn = apart && (!wasApart || !(((kind == 1 ? en->exploded : en->severed) >> (idx & 63)) & 1)) && RedrawLinks(body);
    if (apart && !wasApart) TornLook(body);
    if (LogMore(logs, 30))
        LOG("your friend's enemy lost part %u (%s): %s here", idx, kind == 1 ? "blown off" : "cut off",
            apart ? drawn ? "so did ours, drawn apart" : "so did ours" : "ours still has it (the game didn't let go of it)");
    if (idx < 64) (kind == 1 ? en->exploded : en->severed) |= 1ull << idx;
    Rebase(en, body);
}

// Joiner: an event for an enemy we haven't paired yet is kept with the host's announcement and applied the moment the pair is made
static HostSpawn* PendingSpawn(const Ev& e) {
    uint32_t key;
    memcpy(&key, &e.f[3], 4);
    for (auto& hs : g_hostSpawns)
        if (hs.netId == e.a && hs.levelKey == key && !hs.matched) return &hs;
    return nullptr;
}

// news of this level from before the host's answer to "how does it stand?"
static bool Muted(const Ev& e) {
    uint32_t key;
    memcpy(&key, &e.f[3], 4);
    return g_muteKey && key == g_muteKey;
}

static void ApplyGone(EnemyInfo* en) {
    en->gone = KeepersOn() && (en->gone || !en->deadSent);  // told twice before it's really away: still gone, not dead
    en->deadSent = true;
    if (!Alive(en->sosig) || !S.mDestroySosig || !Alive(g_aiManager)) return;
    void* a[1] = {en->sosig};
    Mirroring m;
    SafeInvoke(S.mDestroySosig, g_aiManager, a, "taking an enemy away");
}

static void ApplyEvent(const Ev& e);
// 22: another guest's hit was still on its way when the enemies got the new leader's numbers
static bool OldNumber(const Ev& e) {
    if (FriendsIn() < 2 || !e.a || !SameLevel(e) || TEST_SWITCH("OLDNUMBER_OFF")) return false;
    const double now = NowSec();
    for (auto& en : g_enemies) {
        if (en.netWas != e.a || !en.netId || en.netId == e.a || now - en.netWasAt > 15 || !Alive(en.sosig)) continue;
        Ev n = e;
        n.a = en.netId;
        const int lead = Leads() ? 0 : LeadSlot();
        if (lead && lead != g_who) {
            bool tells;
            { Who w(lead); tells = TellsNewLead(); }
            if (tells) {
                To to(lead);
                QueueEnemyEvent(n.type, n.a, n.b, n.f[0], n.f[1], n.f[2]);
                EditLast(n.type, [&](Ev& o) { memcpy(o.pad, n.pad, sizeof(o.pad)); });
            }
        }
        static int logs = 0;
        if (LogMore(logs, 10)) LOG("a friend's hit named an enemy by its old number: it counts (22)");
        ApplyEvent(n);
        return true;
    }
    return false;
}
static void ApplyEvent(const Ev& e) {
    switch (e.type) {
        case EV_SOSIG_SPAWN: {
            if (FriendsIn() < 2 && IsHost() != ((e.a & kStrayBit) != 0)) break;  // the host numbers its own
            if (Muted(e) || !isfinite(e.f[0]) || !isfinite(e.f[1]) || !isfinite(e.f[2])) break;
            HostSpawn hs = {};
            hs.netId = e.a;
            hs.profHash = e.b;
            hs.from = (uint8_t)g_who;
            memcpy(&hs.levelKey, &e.f[3], 4);
            hs.pos = {e.f[0], e.f[1], e.f[2]};
            hs.since = NowSec();
            hs.team = (int)e.pad[0] - 1;
            hs.late = e.pad[1] != 0;
            hs.npc = e.pad[2] != 0;
            bool known = false;
            for (auto& o : g_hostSpawns)
                if (o.netId == hs.netId && o.levelKey == hs.levelKey) known = true;  // re-announcement
            if (known || (FriendsIn() > 1 && SameLevel(e) && EnemyByNet(hs.netId))) break;
            // the host is on a new level: forget the old one's announcements
            for (size_t i = g_hostSpawns.size(); i-- > 0;)
                if (g_hostSpawns[i].from == g_who && g_hostSpawns[i].levelKey != hs.levelKey) g_hostSpawns.erase(g_hostSpawns.begin() + (long)i);
            if (g_hostSpawns.size() > 3000) g_hostSpawns.erase(g_hostSpawns.begin(), g_hostSpawns.begin() + 1000);
            g_hostSpawns.push_back(hs);
            if (g_cfg.syncEnemies && S.enemyOk) MatchEnemies();
            break;
        }
        case EV_SOSIG_DMG:
        case EV_SOSIG_DIE:
        case EV_SOSIG_GONE:
        case EV_SOSIG_HIT:
        case EV_SOSIG_PUSH:
        case EV_SOSIG_STATE:
        case EV_SOSIG_PART:
        case EV_SOSIG_LINK: {
            if (!g_cfg.syncEnemies || !S.enemyOk || !isfinite(e.f[0]) || Muted(e)) break;
            if (EnemyInfo* en = SameLevel(e) ? EnemyByNet(e.a) : nullptr) {
                if (e.type == EV_SOSIG_DMG) ApplyDamage(en, e.f[0], e.f[1]);
                else if (e.type == EV_SOSIG_DIE) ApplyDeath(en);
                else if (e.type == EV_SOSIG_GONE) ApplyGone(en);
                else if (e.type == EV_SOSIG_HIT) ApplyHit(en, e);
                else if (e.type == EV_SOSIG_PUSH) ApplyPush(en, e);
                else if (e.type == EV_SOSIG_STATE) ApplyState(en, e);
                else if (e.type == EV_SOSIG_PART) ApplyPart(en, e);
                else ApplyLink(en, e.b & 0xff, e.b >> 8);
            } else if (HostSpawn* hs = PendingSpawn(e)) {
                uint32_t idx = e.b & 0xff;
                if (e.type == EV_SOSIG_DMG) hs->dmg += e.f[0];
                else if (e.type == EV_SOSIG_PART) OweParts(hs->parts, e);
                else if (e.type == EV_SOSIG_DIE || e.type == EV_SOSIG_GONE) (KeepersOn() && e.type == EV_SOSIG_GONE ? hs->gone : hs->dead) = true;
                else if (e.type == EV_SOSIG_LINK && idx < 64) ((e.b >> 8) == 1 ? hs->exploded : hs->severed) |= 1ull << idx;
            } else OldNumber(e);
            break;
        }
        case 20: case 21: case 22: case 23: case 24: case 25:  // EV_WEENIE_...
            if (g_cfg.syncEnemies && S.enemyOk) OnWeenieEvent(e);
            break;
        case EV_WORLD:
            OnWorldEvent(e);
            break;
        case EV_PAGE:
            OnPageEvent(e);
            break;
        case EV_TIPPY:
            OnTippyEvent(e);
            break;
        case EV_ATM:
            OnAtmEvent(e);
            break;
        case EV_ALARMBTN:
            OnAlarmBtnEvent(e);
            break;
        case EV_RACK:
            OnRackEvent(e);
            break;
        case EV_BOLT:
            OnBoltEvent(e);
            break;
        case EV_PARTEND:
            OnPartEnd(e);
            break;
        case EV_CLEAR:
            OnClearEvent(e);
            break;
        case EV_XP:
        case EV_LOOTDONE:
        case EV_DEADORDER:
        case EV_RUNLINE:
        case EV_LOOTHAD:
            OnDeadEvent(e);
            break;
        case EV_BURST:
            OnBurstEvent(e);
            break;
        case 35:  // EV_PROP
            OnPropEvent(e);
            break;
        case EV_TIME:
            OnTimeEvent(e);
            break;
        case EV_GRAVITY:
            OnGravityEvent(e);
            break;
        case EV_LEVEL:
            if (g_cfg.syncEnemies && S.enemyOk) OnLevelEvent(e);
            break;
        case EV_WHERE:
        case EV_ASK_RUN:
        case EV_DIED:
        case EV_RUN_FIELD:
        case EV_RUN_START:
        case EV_LEVEL_END:
        case EV_STAGE:
        case EV_HUB:
            OnRunEvent(e);
            break;
    }
}

// ==== per frame -- ====

static void ItemsFrame(Il2CppObject* player, uint32_t scene, int shown, float dt);  // items.inc

static void FxFrame();                            // fx.inc
static void BurstFrame();                         // burst.inc
static void CapsulesFrame(double now);            // capsules.inc
static void BurstFind();
static void EconomyFrame(Il2CppObject* player);  // economy.inc
static void GridsFrame();                         // grids.inc
static void StoresFrame(Il2CppObject* player, uint32_t scene);  // stores.inc
static void MsgPump();                            // netitems.inc
static void SosigGunsFrame();                    // sosigguns.inc
static void SosigActsFrame();                    // sosigacts.inc
// CoopRole starts it
static int g_roleStage = 99;
static bool Staged(int k) { return g_roleStage >= k; }
static void SyncFrame(uint32_t scene, Il2CppObject* player) {
    g_myScene = scene;
    if (!S.ok) ResolveSync();
    if (S.aiOk) ReadPlayerAIValues(player);
    if (player && S.enemyOk) {
        static bool tried = false;
        if (!tried) {
            tried = true;
            g_offPlayerEntity = FieldOff(il2cpp_object_get_class(player), "<AIEntity>k__BackingField");
        }
        if (g_offPlayerEntity) memcpy(&g_myEntity, (char*)player + g_offPlayerEntity, 8);
    }
    if (g_cfg.mode == Config::OFF) return;
    {
        Timed t(T_RUN);
        RunFrame(scene, player);
    }
    if (!Staged(1)) return;
    EachFriend([] { UpdateGhostAI(BodyShown(), BodyHead()); });
    {   // what the ghost's body doesn't go through: what blocks the enemies' view (ghostbody.inc)
        static double at = -1e9;
        static size_t off = 0;
        if (NowSec() - at > 2.0 && S.AIManager && g_cfg.bodyCollide) {
            if (at < 0) {
                off = FieldOff(S.AIManager, "environmentLayerMask");
                if (Il2CppClass* P = FindClass("UnityEngine", "Physics")) g_mSphereCast = FindMethod(P, "SphereCast", 7);
                LOG("the friend's body and walls: %s", off && g_mSphereCast ? "available" : "unavailable");
            }
            at = NowSec();
            Il2CppObject* m = off ? SingletonOf(S.AIManager) : nullptr;
            g_bodyMask = m ? *(int*)((char*)m + off) : 0;
        }
    }
    if (Staged(2)) {
        static double last = NowSec();
        double now = NowSec();
        float dt = (float)(now - last);
        last = now;
        Timed t(T_ITEMS);
        ItemsFrame(player, scene, -1, dt > 0.25f ? 0.25f : dt);
    }
    if (Staged(6)) { Timed t(T_WORLD); WorldFrame(scene); }
    if (Staged(7)) { Timed t(T_FX); FxFrame(); BurstFrame(); CapsulesFrame(NowSec()); }
    if (Staged(8)) {
        Timed t(T_SAVE);
        EconomyFrame(player);
        if (Staged(9)) GridsFrame();
        if (Staged(10)) StoresFrame(player, scene);
    }
    { Timed t(T_NET); MsgPump(); }
    Timed enemies(T_ENEMIES);
    // alone, a few looks a second are enough to know where each enemy started and what it took
    static double lastEnemies = 0;
    double now = NowSec();
    if (Staged(11) && g_cfg.syncEnemies && S.enemyOk && (PeerLive() || now - lastEnemies > 0.25 || scene != g_aiManagerScene)) {
        lastEnemies = now;
        // the frame that sets off for the friend's level is still in the old one: its enemies were taken for the new one's
        g_levelLeaving = R.ok && (g_here.loading || now - g_loadAskedAt < 0.25);
        LeadFrame();
        ScanEnemies(scene);
        if (!g_levelSettled && !g_levelLeaving && (!g_here.fac || g_here.state == 1)) g_levelSettled = now;
        WatchEnemies();
        if (!Staged(12)) return SendEvents(false);
        PushFrame();
        GripFrame();
        SplashesFrame(now);
        MatchEnemies();
        FlushEnemyEvents();
        SendEnemyPositions();
        DriveEnemies();
        if (!Staged(13)) return SendEvents(false);
        WeeniesFrame();
        ShareStrays(scene);
        SetupFrame();
        SightFrame();
        SosigGunsFrame();
        SosigActsFrame();
    }
    SendEvents(false);
}
