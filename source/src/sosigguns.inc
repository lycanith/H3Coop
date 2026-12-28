// What Sosigs shoot and hold, the same for both (S1, S2, S3)
// SHOTS

static bool SosigShotsOn() {
    static const bool off = TEST_SWITCH("SOSIGSHOTS_OFF");
    return !off;
}
static bool SosigArmsOn() {
    static const bool off = TEST_SWITCH("SOSIGARMS_OFF");
    return !off && NA.ok && g_cfg.shareItems;
}

static struct {
    bool tried = false, shots = false, arms = false;
    Il2CppObject* holdType = nullptr;                                             // SosigHoldable
    size_t offGun = 0, offHeldBy = 0;                                             // SosigHoldable
    size_t offGunHold = 0, offMuzzle = 0, offRounds = 0, offState = 0, offKind = 0;  // SosigGun
    size_t offHandsOf = 0, offKnock = 0;                                          // SosigHands.Hand
    size_t offSosig = 0, offReload = 0;                                           // SosigHands
    const MethodInfo *mFire = nullptr, *mGrab = nullptr, *mTakeOut = nullptr, *mTryStore = nullptr, *mStun = nullptr;
    const MethodInfo* mUndress = nullptr;  // SosigBody.RemoveWearable, looked up when first needed (the tests set it)
} SQ;
typedef void (*SosigFireFn)(Il2CppObject*, const MethodInfo*);
static SosigFireFn orig_SosigFire = nullptr;  // SosigGun.TryToFire; null: not hooked, hooks.inc
static void ResolveSosigGuns() {
    if (SQ.tried || !S.ok) return;
    SQ.tried = true;
    Il2CppClass *Gun = FindClass("Footlong", "SosigGun"), *Hold = FindClass("Footlong", "SosigHoldable"), *Hands = FindClass("Footlong", "SosigHands");
    FieldInfo* f = Hands ? il2cpp_class_get_field_from_name(Hands, "leftHand") : nullptr;
    Il2CppClass* Hand = f ? il2cpp_class_from_type(il2cpp_field_get_type(f)) : nullptr;
    if (Gun && Hold && Hand) {
        SQ.holdType = TypeObj(Hold);
        SQ.offGun = FieldOff(Hold, "<Gun>k__BackingField"), SQ.offHeldBy = FieldOff(Hold, "heldBy");
        SQ.offGunHold = FieldOff(Gun, "<Holdable>k__BackingField"), SQ.offMuzzle = FieldOff(Gun, "Muzzle");
        SQ.offRounds = FieldOff(Gun, "<RoundsLeft>k__BackingField"), SQ.offState = FieldOff(Gun, "RState"), SQ.offKind = FieldOff(Gun, "projectileType");
        SQ.offHandsOf = FieldOff(Hand, "hands"), SQ.offKnock = FieldOff(Hand, "knockoutHealth");
        SQ.offSosig = FieldOff(Hands, "sosig"), SQ.offReload = FieldOff(Hands, "reloadState");
        SQ.mFire = FindMethod(Gun, "TryToFire", 0);
        SQ.mGrab = FindMethod(Hand, "Grab", 1), SQ.mTakeOut = FindMethod(Hand, "TakeOutOfInventory", 1);
        SQ.mTryStore = FindMethod(Hand, "TryStore", 0), SQ.mStun = FindMethod(Hands, "Stun", 0);
    }
    bool chain = S.lootOk && SQ.offHeldBy && SQ.offHandsOf && SQ.offSosig;
    SQ.shots = chain && orig_SosigFire && SQ.offGun && SQ.offGunHold && SQ.offMuzzle && SQ.offRounds && SQ.offState && SQ.offKind && SQ.mFire && S.offThreat;
    SQ.arms = chain && SQ.holdType && S.mSosigDrop && SQ.mGrab && SQ.offKnock && H.mRbLinVel;
    LOG("enemies' shots shown for both: %s; guns out of their hands: %s", !SQ.shots ? "NO" : SosigShotsOn() ? "yes" : "switched off",
        !SQ.arms ? "NO" : SosigArmsOn() ? "yes" : "switched off");
}

static bool SosigsTogether() { return g_enemyLevelKey && g_cfg.syncEnemies && GroupSession() && FriendsHere(); }
static Il2CppObject* SosigHandOf(Il2CppObject* sosig, int h) {
    Il2CppObject* hands = Alive(sosig) ? RefAt(sosig, S.offHands) : nullptr;
    return Alive(hands) ? RefAt(hands, h ? S.offHandR : S.offHandL) : nullptr;
}
static Il2CppObject* InSosigHand(Il2CppObject* sosig, int h) {  // the SosigHoldable
    Il2CppObject* o = RefAt(SosigHandOf(sosig, h), S.offHolding);
    return Alive(o) ? o : nullptr;
}
static uint64_t SosigTarget(Il2CppObject* sosig) {
    Il2CppObject* brain = RefAt(sosig, S.offBrain);
    uint64_t who = 0;
    if (Alive(brain)) memcpy(&who, (char*)brain + S.offThreat, 8);
    return who;
}

// ==== shots ====
static const float kShotFar = 120.f;   // nothing from farther away than this from the other player
static const int kShotTimes = 3;
struct SosigShot {
    uint16_t seq = 0;
    uint32_t net = 0;
    uint8_t hand = 0, n = 0, rounds = 0;   // rounds: left in the gun after it
    int16_t dir[kMaxPellets][2] = {};      // yaw and pitch
    double at = 0, next = 0;
    int sent = 0;
};
struct ShooterSeen { uint32_t net; Il2CppObject* sosig; double mineAt, theirsAt; };  // sosig: only compared
static std::vector<ShooterSeen> g_shooters;
static std::vector<SosigShot> g_shotsOut, g_shotsIn;
static PerFriend<std::deque<uint16_t>> g_shotsHadOf;
#define g_shotsHad g_shotsHadOf[g_who]
static PerFriend<uint32_t> g_shotsFromOf;
#define g_shotsFrom g_shotsFromOf[g_who]
static uint16_t g_shotSeq = 0;
static bool g_sosigReplay = false;
static struct { bool on; int n; int16_t dir[kMaxPellets][2]; const SosigShot* play; int at; } g_sosigShot;
static struct { int fired, held, told, far, heard, shown, noGun, own, late; double since; } g_shotCount;

static void DirOut(const Vec3& v, int16_t* o) {
    float l = sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
    if (!(l > 1e-6f)) { o[0] = o[1] = 0; return; }
    o[0] = (int16_t)lrintf(atan2f(v.x, v.z) / 3.14159265f * 32767.f);
    o[1] = (int16_t)lrintf(asinf(fmaxf(-1.f, fminf(1.f, v.y / l))) / 1.57079633f * 32767.f);
}
static Vec3 DirIn(const int16_t* o, float len) {
    float yaw = o[0] / 32767.f * 3.14159265f, pitch = o[1] / 32767.f * 1.57079633f, c = cosf(pitch) * len;
    return {sinf(yaw) * c, sinf(pitch) * len, cosf(yaw) * c};
}
// (fx.inc: Ballistics.Spawn, each projectile) A Sosig's: which way it goes, noted or as the other game's went
static void SosigPellet(Vec3* vel) {
    if (g_sosigShot.play) {
        if (g_sosigShot.at < g_sosigShot.play->n)
            *vel = DirIn(g_sosigShot.play->dir[g_sosigShot.at++], sqrtf(vel->x * vel->x + vel->y * vel->y + vel->z * vel->z));
    } else if (g_sosigShot.on && g_sosigShot.n < kMaxPellets) {
        DirOut(*vel, g_sosigShot.dir[g_sosigShot.n++]);
    }
}
static ShooterSeen& Shooter(uint32_t net, Il2CppObject* sosig) {
    for (auto& s : g_shooters)
        if (s.net == net) {
            if (s.sosig != sosig) s = {net, sosig, -1e9, -1e9};  // another level's
            return s;
        }
    if (g_shooters.size() > 400) g_shooters.clear();
    g_shooters.push_back({net, sosig, -1e9, -1e9});
    return g_shooters.back();
}

// Whose gun it is, and in which hand
static EnemyInfo* GunsSosig(Il2CppObject* gun, int* hand) {
    Il2CppObject* hold = RefAt(gun, SQ.offGunHold);
    Il2CppObject* h = Alive(hold) ? RefAt(hold, SQ.offHeldBy) : nullptr;
    Il2CppObject* hands = RefAt(h, SQ.offHandsOf);
    Il2CppObject* sosig = Alive(hands) ? RefAt(hands, SQ.offSosig) : nullptr;
    EnemyInfo* e = Alive(sosig) ? EnemyBySosig(sosig) : nullptr;
    if (e) *hand = SosigHandOf(sosig, 1) == h;
    return e;
}
static void hk_SosigFire(Il2CppObject* self, const MethodInfo* mi) {
    if (g_sosigReplay || !SQ.shots || !SosigShotsOn() || !SosigsTogether()) return orig_SosigFire(self, mi);
    int hand = 0;
    EnemyInfo* e = GunsSosig(self, &hand);
    if (!e || !e->netId) return orig_SosigFire(self, mi);
    double now = NowSec();
    const uint64_t who = SosigTarget(e->sosig);
    ShooterSeen& s = Shooter(e->netId, e->sosig);
    const bool fires = Leads() ? !(EntitySlot(who) && now - s.theirsAt < 3.0) : who && who == g_myEntity;
    int32_t& rounds = *(int32_t*)((char*)self + SQ.offRounds);
    if (!fires) {
        g_shotCount.held += rounds > 0;
        return;
    }
    const int32_t before = rounds;
    Il2CppObject* mt = RefAt(self, SQ.offMuzzle);
    const bool solid = *(int32_t*)((char*)self + SQ.offKind) == 1 && Alive(mt);  // a grenade launcher: no projectile of the ballistics'
    int16_t ahead[2] = {0, 0};
    if (solid) DirOut(QRot(GetRot(mt), {0, 0, 1}), ahead);
    g_sosigShot = {};
    g_sosigShot.on = true;
    orig_SosigFire(self, mi);
    g_sosigShot.on = false;
    if (rounds >= before) return;  // empty, or the slide wasn't back yet
    s.mineAt = now;
    g_shotCount.fired++;
    Vec3 at = GetPos(CallObj0(H.mCompTransform, self));
    if (NearestHead2(at) > kShotFar * kShotFar) {
        g_shotCount.far++;
        return;
    }
    SosigShot o;
    o.seq = ++g_shotSeq, o.net = e->netId, o.hand = (uint8_t)hand;
    o.rounds = (uint8_t)std::max(0, std::min(255, (int)rounds));
    o.n = (uint8_t)g_sosigShot.n;
    memcpy(o.dir, g_sosigShot.dir, sizeof(o.dir));
    if (solid) o.n = 1, memcpy(o.dir[0], ahead, sizeof(ahead));
    o.at = o.next = now;
    if (g_shotsOut.size() < 256) g_shotsOut.push_back(o), g_shotCount.told++;
}

// H3Q1: level u32, session u32, count u8, then each: seq u16, enemy u32, hand and pellets u8, rounds left u8, age u8, pellets *
static std::string SosigShotPacket(double now) {
    std::string b("H3Q1");
    auto put = [&](const void* p, size_t n) { b.append((const char*)p, n); };
    put(&g_enemyLevelKey, 4), put(&g_mySession, 4);
    b += '\0';
    uint8_t count = 0;
    for (auto& s : g_shotsOut) {
        if (s.next > now || b.size() + 9 + 4u * s.n > 1000 || count == 255) continue;
        uint8_t fl = (uint8_t)((s.hand & 1) | s.n << 1), age = (uint8_t)std::min(255.0, (now - s.at) * 250);
        put(&s.seq, 2), put(&s.net, 4), put(&fl, 1), put(&s.rounds, 1), put(&age, 1), put(s.dir, 4u * s.n);
        s.next = now + (s.sent ? 0.05 : 0.035);
        s.sent++;
        count++;
    }
    b[12] = (char)count;
    g_shotsOut.erase(std::remove_if(g_shotsOut.begin(), g_shotsOut.end(), [](const SosigShot& s) { return s.sent >= kShotTimes; }), g_shotsOut.end());
    return count ? b : std::string();
}
static void OnSosigShots(const char* buf, size_t len) {
    if (!SQ.shots || !SosigShotsOn() || len < 13) return;
    uint32_t level, session;
    memcpy(&level, buf + 4, 4), memcpy(&session, buf + 8, 4);
    if (level != g_enemyLevelKey || !E.peerSession || session != E.peerSession) return;
    if (session != g_shotsFrom) g_shotsFrom = session, g_shotsHad.clear();
    double now = NowSec();
    size_t o = 13;
    for (int i = (uint8_t)buf[12]; i > 0 && o + 9 <= len; i--) {
        SosigShot s;
        memcpy(&s.seq, buf + o, 2), memcpy(&s.net, buf + o + 2, 4);
        uint8_t fl = (uint8_t)buf[o + 6], age = (uint8_t)buf[o + 8];
        s.rounds = (uint8_t)buf[o + 7], s.hand = fl & 1, s.n = fl >> 1;
        o += 9;
        if (s.n > kMaxPellets || o + 4u * s.n > len) return;
        memcpy(s.dir, buf + o, 4u * s.n);
        o += 4u * s.n;
        if (std::find(g_shotsHad.begin(), g_shotsHad.end(), s.seq) != g_shotsHad.end()) continue;
        g_shotsHad.push_back(s.seq);
        if (g_shotsHad.size() > 256) g_shotsHad.pop_front();
        if (EnemyInfo* e = EnemyByNet(s.net)) Shooter(s.net, e->sosig).theirsAt = now;
        // a burst keeps its rhythm: each shot 50 ms after it was fired, whichever of its three packets came
        s.at = now - age * 0.004 + 0.05;
        g_shotCount.heard++;
        if (g_shotsIn.size() < 256) g_shotsIn.push_back(s);
    }
}
static Il2CppObject* SharedInSosigHand(uint32_t net, int hand);  // below
static void PlaySosigShot(const SosigShot& s, double now) {
    EnemyInfo* e = EnemyByNet(s.net);
    if (!e || EnemyIsDead(*e)) return;
    if (now - Shooter(s.net, e->sosig).mineAt < 1.0) { g_shotCount.own++; return; }  // ours shoots by itself just now
    Il2CppObject* gun = nullptr;
    for (int k = 0; k < 2 && !gun; k++) {
        Il2CppObject* hold = InSosigHand(e->sosig, k ? !s.hand : s.hand);
        gun = hold ? RefAt(hold, SQ.offGun) : nullptr;
        if (!Alive(gun)) gun = nullptr;
    }
    if (!gun) gun = SharedInSosigHand(s.net, s.hand);  // the one it picked up, held for both by its owner
    Il2CppObject* hold = gun ? RefAt(gun, SQ.offGunHold) : nullptr;
    if (!Alive(hold)) { g_shotCount.noGun++; return; }
    Il2CppObject* mt = RefAt(gun, SQ.offMuzzle);
    if (!Alive(mt)) return;
    int32_t& rounds = *(int32_t*)((char*)gun + SQ.offRounds);
    rounds = s.rounds + 1;
    *(int32_t*)((char*)gun + SQ.offState) = 0;  // a pistol whose slide is still on its way wouldn't fire
    // TryToFire asks who holds it and throws if nobody does
    Il2CppObject** by = (Il2CppObject**)((char*)hold + SQ.offHeldBy);
    Il2CppObject* was = *by;
    if (!was) *by = SosigHandOf(e->sosig, s.hand);
    if (!*by) return;
    const bool solid = *(int32_t*)((char*)gun + SQ.offKind) == 1 && s.n;
    Vec3 mp = GetPos(mt);
    Quat mq = GetRot(mt);
    if (solid) {
        float y = s.dir[0][0] / 32767.f * 1.57079633f, p = -s.dir[0][1] / 32767.f * 0.78539816f;  // half angles
        SetPosRot(mt, mp, {cosf(y) * sinf(p), sinf(y) * cosf(p), -sinf(y) * sinf(p), cosf(y) * cosf(p)});
    }
    g_sosigShot = {};
    if (!solid) g_sosigShot.play = &s;
    const bool fx = g_fxReplay;
    g_sosigReplay = g_fxReplay = true;
    SafeInvoke(SQ.mFire, gun, nullptr, "an enemy's shot");
    g_sosigReplay = false, g_fxReplay = fx;
    g_sosigShot.play = nullptr;
    if (solid && Alive(mt)) SetPosRot(mt, mp, mq);
    if (!was) *by = nullptr;
    rounds = s.rounds;
    g_shotCount.shown++;
}
static void SosigShotsFrame(double now) {
    static double sent = 0;
    if (!SQ.shots || !SosigShotsOn()) return;
    if (!SosigsTogether()) {
        g_shotsOut.clear(), g_shotsIn.clear();
        return;
    }
    if (!g_shotsOut.empty() && now - sent >= 0.033) {
        std::string b = SosigShotPacket(now);
        if (!b.empty()) NetSend(b.data(), b.size()), sent = now;
    }
    for (size_t i = 0; i < g_shotsIn.size();) {
        if (g_shotsIn[i].at > now) { i++; continue; }
        SosigShot s = g_shotsIn[i];
        g_shotsIn.erase(g_shotsIn.begin() + (long)i);
        if (now - s.at > 0.5) g_shotCount.late++;
        else PlaySosigShot(s, now);
    }
    auto& c = g_shotCount;
    if (!c.since) c.since = now;
    if (now - c.since < 15.0) return;
    static int logs = 0;
    if ((c.fired || c.held || c.heard) && LogMore(logs, 200))
        LOG("S3: enemies' shots, %.0f s: %d fired here (%d told, %d too far away), %d left to your friend's game; %d of theirs: %d shown, %d had no gun here, %d fired by ours itself, %d too late",
            now - c.since, c.fired, c.told, c.far, c.held, c.heard, c.shown, c.noGun, c.own, c.late);
    c = {};
    c.since = now;
}

// ==== guns in hand ====
enum { AM_DROP = 1, AM_REST = 2, AM_HANDS = 3 };
enum { AH_EMPTY = 0, AH_THING = 1, AH_SHARED = 2, AH_UNTOLD = 255 };
struct ArmId { uint32_t enemy = 0; uint8_t slot = 0; uint32_t def = 0; };
struct ArmHand {
    GcHandle h = 0;          // the Storable in it
    ArmId id;
    uint32_t shared = 0;
    double since = 0;        // it has been so since then
    uint8_t told = AH_UNTOLD;  // host: what the friend was told...
    ArmId toldId;
    uint32_t toldShared = 0;
    uint8_t want = AH_UNTOLD;  // joiner: what the host's holds...
    ArmId wantId;
    uint32_t wantShared = 0;
    Vec3 wantAt = {0, 0, 0};
    double wrongSince = 0, triedAt = 0;
    int tries = 0;
};
struct ArmedSosig { uint32_t net = 0; Il2CppObject* sosig = nullptr; ArmHand hand[2]; double droppedAt = -1e9, noAt = -1e9; };  // sosig: only compared
struct Fallen {              // a weapon out of a Sosig's hand, lying about
    GcHandle h;
    ArmId id;
    bool mine;               // ours to say where it lies first
    bool heard;              // the other one said where it lies
    Vec3 last, rest;
    double since, movedAt, toldAt;
    double tellAt;           // still to be told that it fell (0: told, or not ours to tell)
    int told = 0;            // joiner: how often we said where it lies, one soon after the other
    double placedAt = -1e9;  // when we put it where theirs lies
};
static std::vector<ArmedSosig> g_armed;
static std::vector<Fallen> g_fallen;
struct ArmWord { std::string msg; double since; int who = g_who; };
static std::vector<ArmWord> g_armWords;  // for Sosigs that aren't paired yet
static uint32_t g_armLevel = 0;
static double g_armLevelAt = 0;
static const size_t kFallenMax = 300;

static void ForgetArms() {
    for (auto& a : g_armed)
        for (auto& h : a.hand)
            if (h.h) il2cpp_gchandle_free(h.h);
    for (auto& f : g_fallen) il2cpp_gchandle_free(f.h);
    g_armed.clear(), g_fallen.clear();
}
static ArmedSosig& ArmsOf(const EnemyInfo& e) {
    static size_t next = 0;  // asked in about the order they're in: from behind the last one found, as in NextEnemy
    if (next >= g_armed.size()) next = 0;
    for (size_t k = 0, i = next; k < g_armed.size(); k++, i = i + 1 < g_armed.size() ? i + 1 : 0)
        if (g_armed[i].sosig == e.sosig) {
            next = i + 1;
            g_armed[i].net = e.netId;
            return g_armed[i];
        }
    g_armed.push_back({});
    g_armed.back().net = e.netId, g_armed.back().sosig = e.sosig; g_armed.back().hand[0].since = g_armed.back().hand[1].since = NowSec();
    return g_armed.back();
}
static Il2CppObject* HoldOf(Il2CppObject* st) {  // an item's SosigHoldable
    Il2CppObject* go = UAlive(st) ? CallObj0(H.mCompGameObject, st) : nullptr;
    Il2CppObject* h = UAlive(go) && SQ.holdType ? GetComponent(go, SQ.holdType) : nullptr;
    return UAlive(h) ? h : nullptr;
}
static bool SosigHasIt(Il2CppObject* st) {
    Il2CppObject* h = HoldOf(st);
    return h && RefAt(h, SQ.offHeldBy);
}
// (shareditems.inc: EnemysTwin too) Out of whichever Sosig's hand it's in
static bool SosigLetsGo(Il2CppObject* hold) {
    if (!SQ.offHeldBy || !SosigArmsOn() || !UAlive(hold) || !RefAt(hold, SQ.offHeldBy)) return false;
    SafeInvoke(S.mSosigDrop, hold, nullptr, "disarming an enemy");
    return true;
}
static bool IsNadeThing(Il2CppObject* st) {  // thrown on purpose, and lit: each game's own
    Il2CppObject* go = CallObj0(H.mCompGameObject, st);
    for (int k = 0; k < ND_KINDS && UAlive(go); k++) {
        void* a = NG.k[k].type ? GetComponentsDeep(go, NG.k[k].type) : nullptr;
        if (a && il2cpp_array_length(a)) return true;
    }
    return false;
}
static bool ArmIdOf(Il2CppObject* st, ArmId* id) {
    for (auto& b : g_belongings) {
        if (il2cpp_gchandle_get_target(b.item) != st) continue;
        for (auto& e : g_enemies)
            if (e.handle == b.enemy && e.netId) {
                uint32_t o = 0;
                id->enemy = e.netId, id->slot = b.slot;
                ItemIdentity(st, &id->def, &o, nullptr, 0);
                return id->def != 0;
            }
        return false;
    }
    return false;
}
static EnemyInfo* ArmsOwner(uint32_t net) {  // its body may be gone by now
    for (auto& e : g_enemies)
        if (net && e.netId == net) return &e;
    return nullptr;
}
static bool SameArm(const ArmId& a, const ArmId& b) { return a.enemy == b.enemy && a.def == b.def && (a.slot == b.slot || a.slot > BL_HAND_R || b.slot > BL_HAND_R); }
static Vec3 ThingAt(Il2CppObject* st) { return GetPos(KeyTransform(StorableVrb(st))); }
// Ours of what the other game named
static Il2CppObject* FindArm(const ArmId& id, const Vec3& at) {
    EnemyInfo* e = ArmsOwner(id.enemy);
    Il2CppObject* best = nullptr;
    float bestD = 1e18f;
    for (auto& b : g_belongings) {
        if (!e || b.enemy != e->handle || (b.slot == BL_WORN) != (id.slot == BL_WORN)) continue;
        Il2CppObject* st = il2cpp_gchandle_get_target(b.item);
        if (!UAlive(st) || !UAlive(StorableVrb(st)) || NetSharedAlready(st) || GrabbedNow(st)) continue;
        ArmId is = {id.enemy, b.slot, 0};
        uint32_t o = 0;
        ItemIdentity(st, &is.def, &o, nullptr, 0);
        if (!SameArm(is, id)) continue;
        float d = Dist2(ThingAt(st), at) + (SosigHasIt(st) ? 0 : 1e6f) + (is.slot == id.slot ? 0 : 1e8f);
        if (d < bestD) bestD = d, best = st;
    }
    return best;
}
static void NoteFallen(Il2CppObject* st, const ArmId& id, bool mine, double tellAt, double now) {
    Vec3 p = ThingAt(st);
    for (auto& f : g_fallen)
        if (il2cpp_gchandle_get_target(f.h) == st) {
            f.id = id, f.mine = mine, f.heard = false, f.last = p, f.rest = {0, -1e6f, 0}, f.since = f.movedAt = now, f.tellAt = tellAt, f.toldAt = -1e9;
            return;
        }
    if (g_fallen.size() >= kFallenMax) il2cpp_gchandle_free(g_fallen[0].h), g_fallen.erase(g_fallen.begin());
    g_fallen.push_back({il2cpp_gchandle_new(st, false), id, mine, false, p, {0, -1e6f, 0}, now, now, -1e9, tellAt});
}
static Wr ArmMsg(uint8_t what) {
    Wr w;
    w.u8(45), w.u8(what), w.u32(g_enemyLevelKey);
    return w;
}
static void PutArm(Wr& w, const ArmId& id) { w.u32(id.enemy), w.u8(id.slot), w.u32(id.def); }
static ArmId GetArm(Rd& r) {
    ArmId id;
    id.enemy = r.u32(), id.slot = r.u8(), id.def = r.u32();
    return id;
}
static void PlaceThing(Il2CppObject* st, const Pose& at, const Vec3& speed) {
    Il2CppObject* vrb = StorableVrb(st);
    Il2CppObject* tr = KeyTransform(vrb);
    if (!Alive(tr)) return;
    SetPosRot(tr, {at.px, at.py, at.pz}, {at.qx, at.qy, at.qz, at.qw});
    Il2CppObject* rb = VrbBody(vrb);
    if (Alive(rb) && !(NA.mRbGetKin && CallBool0(NA.mRbGetKin, rb))) {
        Vec3 none = {0, 0, 0};
        ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(H.mRbLinVel))(rb, speed, H.mRbLinVel);
        if (H.mRbAngVel) ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(H.mRbAngVel))(rb, none, H.mRbAngVel);
    }
    if (SI.ok) KeepInSight(GetComponent(CallObj0(H.mCompGameObject, st), SI.type));
}

// ==== 110: hats, glasses and all else that falls off a Sosig, by the same rules as its weapons ====
static bool HatsOn() {
    static const bool off = TEST_SWITCH("HATS_OFF");
    return !off && S.offWearing;
}
// Telling each other where two separate hats lie doesn't work
static bool g_hatReal = true;  // the tests turn it off half way
static bool HasPockets(Il2CppObject* st) {
    Il2CppObject *go = UAlive(st) && S.wearType ? CallObj0(H.mCompGameObject, st) : nullptr, *w = go ? GetComponent(go, S.wearType) : nullptr;
    void* in = UAlive(w) && S.offWearStorages ? RefAt(w, S.offWearStorages) : nullptr;
    return in && il2cpp_array_length(in) > 0;
}
static bool HatReal(Il2CppObject* st) {  // HATREAL_OFF is read here: h3coop.cfg isn't known yet when statics are made
    static const bool off = TEST_SWITCH("HATREAL_OFF");
    return !off && g_hatReal && NetOn() && !HasPockets(st);
}
// Theirs is here, but ours wasn't known yet (its enemy not paired, or not looked at): ours goes when it is
static void LateTwinsFrame(double now) {
    for (size_t i = 0; i < g_lateTwins.size();) {
        LateTwin& t = g_lateTwins[i];
        Il2CppObject* twin = now - t.since < 60.0 ? EnemysTwin(t.enemy, BL_WORN, t.def, &t.at) : nullptr;
        if (!twin && now - t.since < 60.0) { i++; continue; }
        if (twin) {
            DestroyWhole(twin);
            static int logs = 0;
            if (LogMore(logs, 20)) LOG("110: our own of a piece of clothing (%08x) that fell off an enemy (%08x) is gone now: your friend's is the one", t.def, t.enemy);
        }
        g_lateTwins.erase(g_lateTwins.begin() + (long)i);
    }
}
static const float kHatFar = 0.05f;  // less than this apart is the same place (weapons: kLooseFar)
static float RestFar(const ArmId& id) { return id.slot == BL_WORN ? kHatFar : kLooseFar; }
static Il2CppObject* WearableOn(Il2CppObject* body, Il2CppObject* st) {  // the garment this thing is, while that body wears it
    Il2CppObject *list = Alive(body) ? RefAt(body, S.offWearing) : nullptr, *go = UAlive(st) ? CallObj0(H.mCompGameObject, st) : nullptr;
    int n = 0;
    ListAt(list, 0, &n);
    for (int i = 0; go && i < n && i < 32; i++) {
        Il2CppObject* w = ListAt(list, i, &n);
        if (UAlive(w) && CallObj0(H.mCompGameObject, w) == go) return w;
    }
    return nullptr;
}
static void WatchClothes(EnemyInfo& e, double now) {
    if (!HatsOn() || !e.netId) return;
    Il2CppObject* body = SosigBodyOf(e.sosig);
    if (!Alive(body)) return;
    int n = 0;
    ListAt(RefAt(body, S.offWearing), 0, &n);
    const int was = e.worn - 1;
    e.worn = n + 1;
    if (was < 0 || n >= was) return;
    for (auto& b : g_belongings) {  // it wears less than a moment ago: which?
        if (b.enemy != e.handle || b.slot != BL_WORN) continue;
        Il2CppObject* st = il2cpp_gchandle_get_target(b.item);
        if (!UAlive(st) || !UAlive(StorableVrb(st)) || InStorage(st) || GrabbedNow(st) || NetSharedAlready(st) || WearableOn(body, st)) continue;
        bool known = false;
        for (auto& f : g_fallen) known |= il2cpp_gchandle_get_target(f.h) == st;
        ArmId id;
        if (known || !ArmIdOf(st, &id)) continue;
        // joiner: the host's falls in the same moment and takes ours away
        const bool lead = Leads();
        NoteFallen(st, id, lead, lead ? now + 0.03 : HatReal(st) ? now + 1.5 : 0, now);
        static int logs = 0;
        if (lead && !HatReal(st) && LogMore(logs, 40)) LOG("110: a piece of clothing (%08x) fell off an enemy (%08x): your friend is told where", id.def, e.netId);
    }
}
// The host's lost it, ours still wears it: off, as the game does it
static void Undress(Il2CppObject* body, Il2CppObject* st) {
    Il2CppObject* w = WearableOn(body, st);
    if (!w) return;
    static const MethodInfo* found = nullptr;
    if (!SQ.mUndress && !found) found = FindMethod(S.SosigBody, "RemoveWearable", 1);
    const MethodInfo* m = SQ.mUndress ? SQ.mUndress : found;
    if (!m) return;
    void* a[1] = {w};
    SafeInvoke(m, body, a, "a piece of clothing off an enemy");
}

static bool SosigReloads(Il2CppObject* sosig) {
    Il2CppObject* hands = RefAt(sosig, S.offHands);
    return SQ.offReload && Alive(hands) && *(bool*)((char*)hands + SQ.offReload);
}
// It left a hand here
static void SosigDropped(EnemyInfo& e, ArmedSosig& a, int h, Il2CppObject* st, const ArmId& id, double now) {
    a.droppedAt = now;
    if (!id.enemy || IsNadeThing(st)) return;
    Il2CppObject* hand = SosigHandOf(e.sosig, h);
    const bool loose = hand && *(float*)((char*)hand + SQ.offKnock) <= 0;  // knocked out of it
    double mine = std::max(e.hitMine, loose ? g_myShotAt : -1e9), theirs = std::max(e.hitTheirs, loose ? g_friendShotAt : -1e9);
    const bool byMe = mine >= theirs && now - mine < 1.0, byThem = theirs > mine && now - theirs < 1.0;
    double tell = 0;
    if (Leads()) tell = now + (byThem ? 0.5 : 0.03);  // theirs is on its way, if it fell there too
    else if (byMe) tell = now + 0.03;                  // a moment later: the push of the hit is in its speed by then
    NoteFallen(st, id, tell > 0, tell, now);
    static int logs = 0;
    if (tell > 0 && LogMore(logs, 40))
        LOG("S1: a weapon left an enemy's hand (%08x): %s", e.netId, byMe ? "by you, your friend is told" : byThem ? "by your friend, unless they say so you do" : "your friend is told");
}
static void WatchSosigHands(EnemyInfo& e, double now) {
    static double asked = 0;  // whose it is, for one that wasn't paired when it was first seen: asked now and then
    const bool ask = now - asked > 0.5 || now == asked;
    if (ask) asked = now;
    ArmedSosig& a = ArmsOf(e);
    for (int h = 0; h < 2; h++) {
        ArmHand& s = a.hand[h];
        Il2CppObject* hold = InSosigHand(e.sosig, h);
        Il2CppObject* st = hold ? RefAt(hold, S.offHoldableStorable) : nullptr;
        if (!UAlive(st)) st = nullptr;
        Il2CppObject* was = s.h ? il2cpp_gchandle_get_target(s.h) : nullptr;
        if (st == was) {
            if (st && ask && !s.id.enemy && !s.shared && e.netId) ArmIdOf(st, &s.id);
            continue;
        }
        ArmId id = s.id;
        const bool shared = s.shared != 0;
        if (s.h) il2cpp_gchandle_free(s.h);
        s.h = 0, s.id = {}, s.shared = 0, s.since = now, s.wrongSince = 0;
        if (st) {
            s.h = il2cpp_gchandle_new(st, false);
            if (NetItem* n = NetByKey(KeyVrb(StorableVrb(st)))) s.shared = n->id;
            else NoteBelonging(e, st, h ? BL_HAND_R : BL_HAND_L), ArmIdOf(st, &s.id);
        }
        if (was && !shared && UAlive(was) && !SosigHasIt(was) && !InStorage(was) && !GrabbedNow(was) && !NetSharedAlready(was))
            SosigDropped(e, a, h, was, id, now);
    }
}

// The other one says that a weapon left a Sosig's hand
static void ApplyDrop(const ArmId& id, const Pose& at, const Vec3& speed, double now) {
    if (MineCounts())
        for (auto& f : g_fallen)
            if (SameArm(f.id, id) && now - f.toldAt < 1.0) return;  // both at once: the host's counts, and they hear it
    EnemyInfo* e = EnemyByNet(id.enemy);
    Vec3 p = {at.px, at.py, at.pz};
    Il2CppObject* st = FindArm(id, p);
    static int logs = 0;
    if (id.slot == BL_WORN) {
        if (!HatsOn() || !st || InStorage(st)) return;
        Il2CppObject* body = e && Alive(e->sosig) ? SosigBodyOf(e->sosig) : nullptr;
        Undress(body, st);
        if (WearableOn(body, st)) return;
        const float off = sqrtf(Dist2(ThingAt(st), p));
        PlaceThing(st, at, speed);
        const bool lead = Leads(), real = lead && HatReal(st);  // only the friend's had lost it: here too, and it's shared from here
        NoteFallen(st, id, real, real ? now + 0.03 : 0, now);
        static int hats = 0;
        if (lead) { if (LogMore(hats, 40)) LOG("110: a piece of clothing (%08x) fell off your friend's enemy (%08x) alone: off here too", id.def, id.enemy); }
        else if (LogMore(hats, 40)) LOG("110: a piece of clothing (%08x) fell off the host's enemy (%08x): ours falls from there too (%.2f m apart)", id.def, id.enemy, off);
        return;
    }
    if (!st) {
        if (LogMore(logs, 40)) LOG("S1: your friend's enemy (%08x) lost its weapon; ours has none like it", id.enemy);
        return;
    }
    Il2CppObject* hold = HoldOf(st);
    Il2CppObject* by = hold ? RefAt(hold, SQ.offHeldBy) : nullptr;
    const bool stored = InStorage(st), held = by != nullptr;
    if (stored && e && Alive(e->sosig) && SQ.mTakeOut && hold) {  // theirs had drawn it, ours hadn't yet
        void* a[1] = {hold};
        SafeInvoke(SQ.mTakeOut, SosigHandOf(e->sosig, id.slot == BL_HAND_R), a, "an enemy's weapon out of its pocket");
        by = RefAt(hold, SQ.offHeldBy);
    }
    if (InStorage(st)) return;
    SosigLetsGo(hold);
    Il2CppObject* hands = RefAt(by, SQ.offHandsOf);
    if (SQ.mStun && Alive(hands)) SafeInvoke(SQ.mStun, hands, nullptr, "an enemy's empty hand");  // it doesn't snatch it right back; only the hands
    for (auto& a : g_armed)  // not news
        for (auto& s : a.hand)
            if (s.h && il2cpp_gchandle_get_target(s.h) == st) il2cpp_gchandle_free(s.h), s.h = 0, s.id = {}, s.since = now, a.droppedAt = now;
    PlaceThing(st, at, speed);
    NoteFallen(st, id, false, 0, now);
    if (LogMore(logs, 40)) LOG("S1: your friend's game says an enemy (%08x) lost its weapon: here too%s", id.enemy, held ? "" : ", it lay about already");
}
static void ApplyRest(const ArmId& id, const Pose& at, double now) {
    Vec3 p = {at.px, at.py, at.pz};
    Il2CppObject* st = FindArm(id, p);
    if (!st) return;
    if (id.slot == BL_WORN) {
        EnemyInfo* e = EnemyByNet(id.enemy);
        Il2CppObject* body = e && Alive(e->sosig) ? SosigBodyOf(e->sosig) : nullptr;
        if (!HatsOn() || InStorage(st) || (WearableOn(body, st) && !FromLead())) return;
        Undress(body, st);
        if (WearableOn(body, st)) return;
        static int logs = 0;
        const float off = sqrtf(Dist2(ThingAt(st), p));
        if (off > kHatFar && LogMore(logs, 40)) LOG("110: a piece of clothing (%08x) lay %.2f m from where your friend's lies: put there", id.def, off);
    }
    if (SosigHasIt(st) || InStorage(st)) {  // it fell long before we came: the host's word
        if (!FromLead()) return;
        ApplyDrop(id, at, {0, 0, 0}, now);
        if (SosigHasIt(st) || InStorage(st)) return;
    }
    Fallen* f = nullptr;
    for (auto& x : g_fallen)
        if (il2cpp_gchandle_get_target(x.h) == st) f = &x;
    if (!f) NoteFallen(st, id, false, 0, now), f = &g_fallen.back();
    f->heard = true;
    f->rest = p;
    if (MineCounts() && ((f->mine && now - f->movedAt < 1.0) || now - f->toldAt < 1.0)) return;  // both moved it: the host's place counts, and they hear it: `rest` is theirs
    f->tellAt = 0;
    if (Dist2(ThingAt(st), p) < RestFar(id) * RestFar(id)) return;
    PlaceThing(st, at, {0, 0, 0});
    f->last = p, f->movedAt = -1e9, f->placedAt = now;
}
static void FallenFrame(double now, bool together) {
    static double looked = 0;
    const bool look = now - looked > 0.25;
    if (look) looked = now, LateTwinsFrame(now);
    const bool lead = Leads();
    bool one = false;  // saving a thing for the friend takes a moment: one a frame
    for (size_t i = 0; i < g_fallen.size();) {
        Fallen& f = g_fallen[i];
        const bool due = f.tellAt > 0 && now >= f.tellAt;
        if (!due && !look) { i++; continue; }
        Il2CppObject* st = il2cpp_gchandle_get_target(f.h);
        if (!UAlive(st) || !UAlive(StorableVrb(st)) || SosigHasIt(st) || InStorage(st) || NetSharedAlready(st)) {  // somebody has it: told elsewhere
            il2cpp_gchandle_free(f.h);
            g_fallen.erase(g_fallen.begin() + (long)i);
            continue;
        }
        i++;
        Il2CppObject* tr = KeyTransform(StorableVrb(st));
        if (!Alive(tr) || GrabbedNow(st)) continue;
        Pose at = ReadPose(tr);
        Vec3 p = {at.px, at.py, at.pz};
        if (due) {
            // It waits
            static const bool late = !TEST_SWITCH("HATLATE_OFF");
            if (late && !together && lead && f.id.slot == BL_WORN && HatReal(st)) { f.tellAt = now + 0.5; continue; }
            if (together && lead && f.id.slot == BL_WORN && HatReal(st)) {
                if (one) continue;
                one = true;
                const ArmId id = f.id;
                ShareItem(st, "fell off an enemy");
                if (NetSharedAlready(st)) {  // from now on it's an item like any other; g_fallen lets go of it
                    static int logs = 0;
                    if (LogMore(logs, 40)) LOG("110: a piece of clothing (%08x) that fell off an enemy (%08x) is one shared thing now", id.def, id.enemy);
                    continue;
                }
            }
            f.tellAt = 0, f.toldAt = now;
            if (!together) continue;
            Il2CppObject* rb = VrbBody(StorableVrb(st));
            Vec3 v = Alive(rb) && H.mRbGetLin ? SpeedOf(rb) : Vec3{0, 0, 0};
            Wr w = ArmMsg(AM_DROP);
            PutArm(w, f.id), w.pose(at), w.f(v.x), w.f(v.y), w.f(v.z);
            MsgSend(w.s);
            continue;
        }
        if (!look) continue;
        if (Dist2(p, f.last) > 0.02f * 0.02f) f.movedAt = now;
        f.last = p;
        if (!together || f.tellAt > 0 || now - f.movedAt < 0.5 || Dist2(p, f.rest) < RestFar(f.id) * RestFar(f.id)) continue;
        if (!f.mine && !f.heard && !(lead && now - f.since > 5.0)) continue;  // whoever told of it says where it lies first
        // weapons and what has pockets: put where theirs lies, ours may roll off again, and so on for ever
        static const bool loop = TEST_SWITCH("RESTLOOP_OFF");
        if (!loop && f.movedAt >= f.placedAt && f.movedAt - f.placedAt < 1.5) {
            static int logs = 0;
            if (LogMore(logs, 20)) LOG("110: a thing off an enemy (%08x) didn't stay where your friend's lies, it's %.2f m off: left there, nobody is told", f.id.def, sqrtf(Dist2(p, f.rest)));
            f.rest = p;
            continue;
        }
        if (now - f.toldAt > 8.0) f.told = 0;
        f.rest = p;
        if (!lead && !loop && ++f.told > 3) continue;
        f.toldAt = now;
        Wr w = ArmMsg(AM_REST);
        PutArm(w, f.id), w.pose(at);
        MsgSend(w.s);
    }
}

// Host: what each hand holds, once it has been so for a moment
static void TellHands(double now) {
    Wr list;
    int n = 0;
    for (auto& e : g_enemies) {
        if (n >= 8) break;
        if (!e.netId || EnemyIsDead(e) || SosigReloads(e.sosig)) continue;
        ArmedSosig& a = ArmsOf(e);
        bool news = false, settled = true;
        uint8_t kind[2];
        for (int h = 0; h < 2; h++) {
            ArmHand& s = a.hand[h];
            kind[h] = !s.h ? AH_EMPTY : s.shared ? AH_SHARED : s.id.enemy ? AH_THING : AH_EMPTY;
            if (s.h && kind[h] == AH_EMPTY) settled = false;  // not known yet what it is
            settled &= now - s.since > 0.4;
            news |= kind[h] != s.told || (kind[h] == AH_SHARED && s.shared != s.toldShared) ||
                    (kind[h] == AH_THING && (!SameArm(s.id, s.toldId) || s.id.slot != s.toldId.slot));
        }
        if (!news || !settled) continue;
        list.u32(e.netId);
        for (int h = 0; h < 2; h++) {
            ArmHand& s = a.hand[h];
            list.u8(kind[h]);
            if (kind[h] == AH_SHARED) list.u32(s.shared);
            if (kind[h] == AH_THING) {
                Il2CppObject* st = il2cpp_gchandle_get_target(s.h);
                Vec3 p = UAlive(st) ? ThingAt(st) : Vec3{0, 0, 0};
                PutArm(list, s.id), list.f(p.x), list.f(p.y), list.f(p.z);
            }
            s.told = kind[h], s.toldId = s.id, s.toldShared = s.shared;
        }
        n++;
    }
    if (!n) return;
    Wr w = ArmMsg(AM_HANDS);
    w.u8((uint8_t)n);
    w.s += list.s;
    MsgSend(w.s);
}
// (sync.inc: TellEnemies) The friend's game doesn't know (any more) what they hold, and where what they lost lies
static void SosigArmsAgain(const EnemyInfo& e, bool details) {
    if (!SosigArmsOn() || !Leads()) return;
    for (auto& a : g_armed)
        if (a.sosig == e.sosig)
            for (auto& h : a.hand) h.told = AH_UNTOLD;
    for (auto& f : g_fallen)
        if (details && f.id.enemy == e.netId) f.mine = true, f.rest = {0, -1e6f, 0};
}

// Joiner: ours hold what the host's do
static uint32_t DefOf(Il2CppObject* st) {
    uint32_t d = 0, o = 0;
    ItemIdentity(st, &d, &o, nullptr, 0);
    return d;
}
static Il2CppObject* LooseOneNear(uint32_t def, const Vec3& at) {  // the level's own, which the host's picked up
    Il2CppObject* best = nullptr;
    float bestD = 3.f * 3.f;
    for (auto& r : g_storables) {
        if (r.def != def) continue;
        Il2CppObject* st = il2cpp_gchandle_get_target(r.h);
        if (!UAlive(st) || !NetFreeStanding(st) || GrabbedNow(st) || !HoldOf(st)) continue;
        float d = Dist2(ThingAt(st), at);
        if (d < bestD) bestD = d, best = st;
    }
    return best;
}
static void ArmLikeHost(EnemyInfo& e, ArmedSosig& a, double now) {
    if (now - a.droppedAt < 1.5 || SosigReloads(e.sosig)) return;
    uint32_t has[2] = {0, 0}, want[2] = {0, 0};
    for (int h = 0; h < 2; h++) {
        ArmHand& s = a.hand[h];
        Il2CppObject* st = s.h ? il2cpp_gchandle_get_target(s.h) : nullptr;
        if (UAlive(st)) has[h] = s.id.def ? s.id.def : DefOf(st);
        want[h] = s.want == AH_THING ? s.wantId.def : 0;
    }
    if (has[0] == want[1] && has[1] == want[0]) {  // the same things, the other way round: fine
        a.hand[0].wrongSince = a.hand[1].wrongSince = 0;
        return;
    }
    for (int h = 0; h < 2; h++) {
        ArmHand& s = a.hand[h];
        if (s.want == AH_UNTOLD || has[h] == want[h]) { s.wrongSince = 0; continue; }
        if (!s.wrongSince) s.wrongSince = now;
        if (now - s.wrongSince < 0.8 || now - s.triedAt < 1.0 || s.tries >= 3) continue;
        s.triedAt = now, s.tries++;
        Il2CppObject* hand = SosigHandOf(e.sosig, h);
        if (!hand) continue;
        const char* did = "put it away";
        if (!want[h]) {
            Il2CppObject* kept = SQ.mTryStore ? SafeInvoke(SQ.mTryStore, hand, nullptr, "an enemy puts its weapon away") : nullptr;
            if (!(kept && *(bool*)((char*)kept + 0x10))) SosigLetsGo(InSosigHand(e.sosig, h)), did = "dropped it";
        } else {
            Il2CppObject* st = FindArm(s.wantId, s.wantAt);
            if (st && SosigHasIt(st)) st = nullptr;  // another one's, or the other hand's
            if (!st) st = LooseOneNear(s.wantId.def, s.wantAt);
            Il2CppObject* hold = HoldOf(st);
            if (!hold) {
                static int logs = 0;
                if (s.tries == 1 && LogMore(logs, 20)) LOG("S1: the host's enemy (%08x) holds a weapon that isn't here", e.netId);
                continue;
            }
            void* arg[1] = {hold};
            const bool stored = InStorage(st);
            SafeInvoke(stored && SQ.mTakeOut ? SQ.mTakeOut : SQ.mGrab, hand, arg, "an enemy takes the weapon the host's has");
            did = stored ? "drew it" : "picked it up";
        }
        if (s.h) il2cpp_gchandle_free(s.h), s.h = 0, s.id = {}, s.shared = 0;  // what left the hand by this isn't told as knocked out
        WatchSosigHands(e, now);
        static int logs = 0;
        if (LogMore(logs, 40)) LOG("S1: an enemy (%08x) held something else than the host's: it %s", e.netId, did);
    }
}
// The gun the host's Sosig picked up that belongs to one of you (it stays a shared item)
static Il2CppObject* SharedInSosigHand(uint32_t net, int hand) {
    for (auto& a : g_armed)
        for (int k = 0; a.net == net && k < 2; k++) {
            ArmHand& s = a.hand[k ? !hand : hand];
            NetItem* n = s.want == AH_SHARED ? NetById(s.wantShared) : nullptr;
            Il2CppObject* hold = n && UAlive(n->key) ? HoldOf(KeyStorable(n->key)) : nullptr;
            Il2CppObject* gun = hold ? RefAt(hold, SQ.offGun) : nullptr;
            if (Alive(gun)) return gun;
        }
    return nullptr;
}
// A shared item in a Sosig's hand: the host's Sosig carries it; the joiner's never does
static void SharedInHands(EnemyInfo& e, ArmedSosig& a, double now) {
    for (int h = 0; h < 2; h++) {
        ArmHand& s = a.hand[h];
        Il2CppObject* st = s.h ? il2cpp_gchandle_get_target(s.h) : nullptr;
        if (!UAlive(st)) continue;
        NetItem* n = NetByKey(KeyVrb(StorableVrb(st)));  // it may have been shared since it was picked up
        s.shared = n ? n->id : 0;
        if (!n || now - a.noAt < 1.0) continue;
        const bool lead = Leads();
        if (lead && n->mine) continue;
        a.noAt = now;
        if (lead && !KeptByPeer(*n)) MakeMine(n->id);
        else SosigLetsGo(InSosigHand(e.sosig, h));
    }
}

static void ReadArms(const std::string& msg, double now) {
    Rd r(msg);
    r.u8();
    const uint8_t what = r.u8();
    r.u32();
    if (what == AM_DROP || what == AM_REST) {
        ArmId id = GetArm(r);
        Pose at = r.pose();
        Vec3 v = {0, 0, 0};
        if (what == AM_DROP) v.x = r.f(), v.y = r.f(), v.z = r.f();
        if (r.bad || !SaneF(v.x) || !SaneF(v.y) || !SaneF(v.z)) return;
        if (what == AM_DROP) ApplyDrop(id, at, v, now);
        else ApplyRest(id, at, now);
        return;
    }
    if (what != AM_HANDS || !FromLead()) return;
    for (int n = r.u8(); n > 0 && !r.bad; n--) {
        EnemyInfo* e = EnemyByNet(r.u32());
        ArmHand got[2];
        for (auto& s : got) {
            s.want = r.u8();
            if (s.want == AH_SHARED) s.wantShared = r.u32();
            if (s.want == AH_THING) s.wantId = GetArm(r), s.wantAt.x = r.f(), s.wantAt.y = r.f(), s.wantAt.z = r.f();
        }
        if (r.bad || !e) continue;
        ArmedSosig& a = ArmsOf(*e);
        for (int h = 0; h < 2; h++) {
            ArmHand& s = a.hand[h];
            s.want = got[h].want, s.wantId = got[h].wantId, s.wantShared = got[h].wantShared, s.wantAt = got[h].wantAt;
            s.tries = 0, s.wrongSince = 0;
        }
    }
}
static bool ArmsReady(const std::string& msg) {  // is what it speaks of here yet?
    Rd r(msg);
    r.u8();
    const uint8_t what = r.u8();
    if (r.u32() != g_enemyLevelKey || !g_enemyLevelKey) return false;
    if (what != AM_HANDS) return ArmsOwner(r.u32()) != nullptr;
    for (int n = r.u8(); n > 0 && !r.bad; n--) {
        if (!ArmsOwner(r.u32())) return false;
        for (int h = 0; h < 2; h++) {
            uint8_t k = r.u8();
            if (k == AH_SHARED) r.u32();
            if (k == AH_THING) GetArm(r), r.f(), r.f(), r.f();
        }
    }
    return true;
}
static void OnSosigArms(const std::string& msg) {
    if (msg.size() < 6 || !SosigArmsOn() || g_armWords.size() > 1000) return;
    g_armWords.push_back({msg, NowSec()});
}

// sync.inc: SyncFrame, after the enemies were looked at
static void SosigGunsFrame() {
    ResolveSosigGuns();
    double now = NowSec();
    SosigShotsFrame(now);
    if (!SQ.arms || !SosigArmsOn()) return;
    if (g_armLevel != g_enemyLevelKey) g_armLevel = g_enemyLevelKey, g_armLevelAt = now, ForgetArms();
    const bool together = SosigsTogether(), lead = Leads();
    for (size_t i = 0; i < g_armed.size();) {  // gone: despawned
        if (EnemyBySosig(g_armed[i].sosig)) {
            i++;
            continue;
        }
        for (auto& h : g_armed[i].hand)
            if (h.h) il2cpp_gchandle_free(h.h);
        g_armed.erase(g_armed.begin() + (long)i);
    }
    // one about a Sosig that isn't paired yet waits: 3 s, and until 10 s after this level began here; then whoever is here is told
    for (size_t i = 0; i < g_armWords.size();) {
        const bool ready = ArmsReady(g_armWords[i].msg);
        const double old = now - g_armWords[i].since;
        uint32_t key = 0;
        memcpy(&key, g_armWords[i].msg.data() + 2, 4);
        if (!ready && (key != g_enemyLevelKey ? old < 60.0 : old < 3.0 || now - g_armLevelAt < 10.0)) { i++; continue; }
        Who w(g_armWords[i].who);
        const std::string m = std::move(g_armWords[i].msg);
        g_armWords.erase(g_armWords.begin() + (long)i);
        if (key == g_enemyLevelKey) ReadArms(m, now);
    }
    static double last = 0;
    const bool look = now - last > 0.25;
    if (look) last = now;
    for (auto& e : g_enemies) {
        if (!Alive(e.sosig)) continue;
        WatchSosigHands(e, now);
        WatchClothes(e, now);
        if (!look || !together || !e.netId || EnemyIsDead(e)) continue;
        ArmedSosig& a = ArmsOf(e);
        SharedInHands(e, a, now);
        if (!lead) ArmLikeHost(e, a, now);
    }
    FallenFrame(now, together);
    if (lead && together) TellHands(now);
}
