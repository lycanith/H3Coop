// ==== actions: break actions and falling blocks ====
// Included by h3coop.cpp after grenades.inc
// The moving parts sent so far are only the transforms

#include "actions_rules.h"

static const char kActMagic[4] = {'H', '3', 'O', '1'};

// partstate.inc: how every part of a gun stands, told by its owner; the friend's hand on the safety lever and the barrel
static bool StateOpen(Il2CppObject* gun, bool* full);            // a copy whose trapdoor or rolling block is shown open; full: a round goes in and out
static bool BarrelPushed(uint32_t id, double now);               // owner: their hand is on that barrel right now
static bool BarrelDriven();                                      // ...it can be turned by speed (BARRELPUSH_OFF: no)
static void OwnBarrelRest(uint32_t id, const Pose& rest);        // owner: where the barrel is when shut
static bool StateOpens(Il2CppObject* gun);                       // it opens by a trapdoor or a rolling block, and that's shared

struct ActApi {
    bool tried = false, hingeOk = false, fbOk = false;
    Il2CppObject* gunType = nullptr;
    size_t offHinge = 0, offFb = 0, offFbOpen = 0, offFbPos = 0, offEject = 0, offPassed = 0, offBarrel = 0, offMost = 0;
    const MethodInfo *mLocked = nullptr, *mGetAngle = nullptr, *mSetAngle = nullptr, *mLock = nullptr, *mUnlock = nullptr,
                     *mFbTransforms = nullptr;
    // shells taken by hand out of the friend's open one (OpenBreech, below)
    size_t offBarrels = 0, offOne = 0, offMany = 0, offShared = 0, offChamber = 0, offExtract = 0;
    const MethodInfo *mGunUpdate = nullptr, *mSetOpen = nullptr, *mBarrels = nullptr;
    bool breechOk = false;
    size_t offType = 0, offFbReset = 0;
} AC;
static void ResolveBreech(Il2CppClass* gun);
static void ResolveWork(Il2CppClass* block);

static void ResolveActions() {
    AC.tried = true;
    Il2CppClass *G = FindClass("Footlong", "BreachLoadingFirearm"), *B = FindClass("Footlong.FirearmModules", "BreakActionHingePhysical"),
                *F = FindClass("Footlong.FirearmModules", "FallingBlock");
    if (!G) {
        LOG("break actions and falling blocks: each game's own (something wasn't found)");
        return;
    }
    AC.gunType = TypeObj(G);
    AC.offHinge = FieldOff(G, "breakActionHinge");
    AC.offFb = FieldOff(G, "fallingBlock");
    AC.offType = TEST_SWITCH("LEVERTYPE_OFF") ? 0 : FieldOff(G, "breachLoadingType");
    if (B) {
        AC.mLocked = FindMethod(B, "get_Locked", 0);
        AC.mGetAngle = FindMethod(B, "GetHingeAngle", 0);
        AC.mSetAngle = FindMethod(B, "SetHingeAngle", 1), AC.offMost = FieldOff(B, "_maxAngle");
        AC.mLock = FindMethod(B, "Lock", 0);
        AC.mUnlock = FindMethod(B, "Unlock", 0);
        AC.offEject = FieldOff(B, "_ejectorOpening");
        AC.offPassed = FieldOff(B, "_passedOpenThreshold");
        AC.offBarrel = FieldOff(B, "_barrelBody");
    }
    if (F) {
        AC.offFbOpen = FieldOff(F, "open");
        AC.offFbPos = FieldOff(F, "<PositionNrm>k__BackingField");
        AC.offFbReset = FieldOff(F, "ejectorReset");
        AC.mFbTransforms = FindMethod(F, "UpdateTransforms", 0);
    }
    AC.hingeOk = AC.gunType && AC.offHinge && AC.mLocked && AC.mGetAngle && AC.mSetAngle && AC.mLock && AC.mUnlock && AC.offBarrel && !TEST_SWITCH("BREAK68_OFF");
    ResolveBreech(G);
    ResolveWork(F);
    AC.fbOk = AC.gunType && AC.offFb && AC.offFbOpen && AC.offFbPos && AC.mFbTransforms && !TEST_SWITCH("LEVER101_OFF");
    LOG("break actions: %s; falling blocks (lever actions): %s", AC.hingeOk ? "open or shut for both" : "each game's own",
        AC.fbOk ? "the lever for both" : "each game's own");
}

struct ActItem {
    GcHandle gun = 0;     // its BreachLoadingFirearm
    bool none = false;    // it has neither (looked once)
    Pose barrel = {0, 0, 0, 0, 0, 0, 1};  // follower: where theirs is on the gun
    ActState sent, want;  // owner: what was said last; follower: what the friend's is like
    double sentAt = -1e9, changedAt = -1e9, gotAt = -1e9;
    bool logged = false;
    bool haveRest = false;  // ...`rest` came from the friend (sent with every "shut")
    bool shown = false;   // follower: the barrel is shown away from its shut place now
    Pose rest = {}, cur = {};  // ...its place on the gun when shut; where it's shown (both as the gun sees it)
    double shutTry = -1e9;
    Pose pushTo = {};         // 120, follower: your hand pushes it shut: shown there (partrack.inc)...
    double pushUntil = -1e9;  // ...this long
    double closeAt = -1e9;    // 120, owner: your friend pushes yours shut, since when
    double driveAt = -1e9;    // ...and since when the game turns it by itself
    Pose barrelWas = {}, seat[4] = {};      // follower: theirs a moment ago; where a round sits on it (RoundsWithBarrel)...
    bool seated[4] = {};                    // ...known?
    double barrelSince = -1e9;              // ...how long theirs has stood still
    struct Then { double t; Pose at; bool shut; } then[8] = {};  // follower: theirs, by their clock (BarrelThen)
    int thens = 0;
    // the lever of one of your guns, worked by the friend's hand; of theirs, by yours
    PartSaid theirHand;            // which hand of theirs is on it, last heard when
    Vec3 pull = {};                // ...where it pulls the lever's end to, as the gun sees it
    double workedAt = -1e9;        // your hand was on it (yours counts here until they've said what came of it)
    bool workLogged = false;
};
// Every shared item looked at, by its number: most are no guns and only say so (none)
static std::unordered_map<uint32_t, ActItem> g_actItems;
static const size_t kActItems = 4096;
static uint32_t g_actLevel = 0;

static void ForgetActions() {
    for (auto& a : g_actItems)
        if (a.second.gun) il2cpp_gchandle_free(a.second.gun);
    g_actItems.clear();
}

static ActItem* ActFor(uint32_t id) {  // made if it isn't there yet; null: too many
    auto a = g_actItems.find(id);
    if (a != g_actItems.end()) return &a->second;
    return g_actItems.size() < kActItems ? &g_actItems[id] : nullptr;
}

// The gun's break action, its falling block: null when it isn't what it opens by
static Il2CppObject* HingePart(Il2CppObject* gun) {
    return UAlive(gun) && (!AC.offType || OpensByHinge(*(int*)((char*)gun + AC.offType))) ? RefAt(gun, AC.offHinge) : nullptr;
}
static Il2CppObject* LeverPart(Il2CppObject* gun) {
    return UAlive(gun) && (!AC.offType || OpensByLever(*(int*)((char*)gun + AC.offType))) ? RefAt(gun, AC.offFb) : nullptr;
}

// A round has no other parts: nothing in it has to be looked for
static bool IsRoundGo(Il2CppObject* go) { return NA.roundType && UAlive(GetComponent(go, NA.roundType)); }
static Il2CppObject* ActGun(ActItem& a, NetItem& n) {
    if (a.none) return nullptr;
    Il2CppObject* g = a.gun ? il2cpp_gchandle_get_target(a.gun) : nullptr;
    if (UAlive(g)) return g;
    if (a.gun) il2cpp_gchandle_free(a.gun), a.gun = 0;
    Il2CppObject* go = KeyGo(n.key);
    if (!UAlive(go)) return nullptr;
    g = GetComponent(go, AC.gunType);
    if (!UAlive(g) && !IsRoundGo(go)) {  // on a child of the item's own body?
        void* arr = GetComponentsDeep(go, AC.gunType);
        g = arr && il2cpp_array_length(arr) ? (Il2CppObject*)ArrayAt(arr, 0) : nullptr;
    }
    if (UAlive(g) && !HingePart(g) && !LeverPart(g)) g = nullptr;  // a bolt or a rolling block: not here
    if (UAlive(g)) {
        static int logs = 0;
        if (LogMore(logs, 20))
            LOG("%s: a gun that opens (%s): open or shut is the same for both", NN(n), HingePart(g) ? "break action" : "lever");
    }
    if (!UAlive(g)) {
        a.none = true;  // not a gun that opens: never looked at again
        return nullptr;
    }
    a.gun = il2cpp_gchandle_new(g, false);
    return g;
}

static bool BoxedBool(Il2CppObject* r) { return r && *(bool*)((char*)r + 0x10); }  // a boxed value: after the 16-byte header
static float BoxedFloat(Il2CppObject* r) { return r ? *(float*)((char*)r + 0x10) : 0.f; }

static ActState ReadAct(Il2CppObject* gun) {
    ActState s;
    Il2CppObject* h = AC.hingeOk ? HingePart(gun) : nullptr;
    if (h) {
        s.hinge = true;
        s.locked = BoxedBool(SafeInvoke(AC.mLocked, h, nullptr, "reading a break action"));
        s.angle = s.locked ? 0.f : BoxedFloat(SafeInvoke(AC.mGetAngle, h, nullptr, "reading a break action's hinge"));
        if (!SaneF(s.angle)) s.angle = 0;
    }
    Il2CppObject* f = AC.fbOk ? LeverPart(gun) : nullptr;
    if (f) {
        s.fb = true;
        s.fbOpen = *(bool*)((char*)f + AC.offFbOpen);
        s.fbPos = *(float*)((char*)f + AC.offFbPos);
        if (!SaneF(s.fbPos)) s.fbPos = 0;
        s.fbReset = AC.offFbReset && *(bool*)((char*)f + AC.offFbReset);
    }
    return s;
}

static Il2CppObject* HingeOf(Il2CppObject* gun) { return AC.hingeOk ? HingePart(gun) : nullptr; }
static Il2CppObject* BarrelTr(Il2CppObject* hinge) {
    Il2CppObject* v = hinge ? RefAt(hinge, AC.offBarrel) : nullptr;
    return UAlive(v) ? CallObj0(H.mCompTransform, v) : nullptr;
}
static bool IsBarrelOf(uint32_t id, Il2CppObject* vrb) {
    if (!AC.hingeOk || !vrb) return false;
    auto a = g_actItems.find(id);
    Il2CppObject* gun = a != g_actItems.end() && a->second.gun ? il2cpp_gchandle_get_target(a->second.gun) : nullptr;
    Il2CppObject* h = HingeOf(gun);
    return h && RefAt(h, AC.offBarrel) == vrb;
}
static Il2CppObject* OpenBarrelOf(uint32_t id) {
    auto a = g_actItems.find(id);
    Il2CppObject* gun = AC.hingeOk && a != g_actItems.end() && a->second.gun ? il2cpp_gchandle_get_target(a->second.gun) : nullptr;
    Il2CppObject* h = HingeOf(gun);
    Il2CppObject* v = h ? RefAt(h, AC.offBarrel) : nullptr;
    return UAlive(v) ? v : nullptr;
}
static NetItem* ItemOfOpenBarrel(Il2CppObject* t) {
    static const bool off = TEST_SWITCH("BREAKSOUND_OFF");
    if (off || !AC.hingeOk || !NetOn() || !UAlive(t)) return nullptr;
    for (auto& a : g_actItems) {
        if (a.second.none || !a.second.gun) continue;
        Il2CppObject* v = OpenBarrelOf(a.first);
        Il2CppObject* b = v ? CallObj0(H.mCompTransform, v) : nullptr;
        if (!UAlive(b)) continue;
        if (t == b || (IT.mIsChildOf && ((bool (*)(Il2CppObject*, Il2CppObject*, const MethodInfo*))MethodPtr(IT.mIsChildOf))(t, b, IT.mIsChildOf)))
            return NetById(a.first);
    }
    return nullptr;
}
static Pose GunPose(Il2CppObject* gun) { return ReadPose(CallObj0(H.mCompTransform, gun)); }

// 68: the friend's break action here
static bool SamePlace(const Pose& p, const Pose& q) {
    float x = p.px - q.px, y = p.py - q.py, z = p.pz - q.pz;
    return x * x + y * y + z * z < 1e-6f && fabsf(p.qx * q.qx + p.qy * q.qy + p.qz * q.qz + p.qw * q.qw) > 0.99999f;
}
// Now it goes by the hands' clock, as slides and bolts do (PartThen)
static bool PieceOn(const char* off);  // partner.inc
static bool BarrelClock(const NetItem& n) { return PieceOn("BREAKCLOCK_OFF") && g_track.pace >= 0 && g_track.n && (n.kind == NK_LEFT || n.kind == NK_RIGHT); }
static void BarrelWas(ActItem& a, double t, const Pose& at, bool shut) {
    auto put = [&](double when, const Pose& p, bool is) {
        if (a.thens == 8) memmove(a.then, a.then + 1, sizeof(a.then[0]) * (size_t)--a.thens);
        a.then[a.thens++] = {when, p, is};
    };
    if (a.thens && fabs(t - a.then[a.thens - 1].t) > 60) a.thens = 0;
    if (a.thens) {
        const auto l = a.then[a.thens - 1];
        if (t <= l.t) return;
        if (t - l.t > 0.12) put(t - 0.034, l.at, l.shut);  // nothing is said while nothing moves
    }
    put(t, at, shut);
}
static bool BarrelThen(const ActItem& a, double t, Pose* at) {  // true: it's shut by then
    int i = a.thens - 1;
    while (i > 0 && a.then[i].t > t) i--;
    *at = a.then[i].at;
    if (i + 1 >= a.thens || t <= a.then[i].t) return a.then[i].shut;
    *at = Lerp(*at, a.then[i + 1].at, (float)((t - a.then[i].t) / (a.then[i + 1].t - a.then[i].t)));
    return false;
}
static void ShowBarrel(ActItem& a, const NetItem& n, Il2CppObject* gun, Il2CppObject* h, double now, float dt) {
    if (AC.offEject) *(bool*)((char*)h + AC.offEject) = false;
    bool locked = BoxedBool(SafeInvoke(AC.mLocked, h, nullptr, "reading a break action"));
    if (!locked) {  // a copy made from an open one is open
        if (AC.offPassed) *(bool*)((char*)h + AC.offPassed) = true;  // or it would throw its rounds out
        if (now - a.shutTry < 1.0) return;
        a.shutTry = now;
        a.shown = false;
        if (!UAlive(RefAt(h, AC.offBarrel)) || !SafeCall(AC.mLock, h, nullptr, "shutting a break action")) return;
    }
    Il2CppObject* b = BarrelTr(h);
    if (!Alive(b)) return;
    Pose g = GunPose(gun);
    Who who(n.who);
    Pose there = a.barrel;
    const bool clock = a.thens && now >= a.pushUntil && BarrelClock(n), shut = clock ? BarrelThen(a, g_track.play, &there) : a.want.locked;
    if (!a.shown) {
        a.cur = PoseRel(g, ReadPose(b));
        // shut, but it hangs open here: a copy made while theirs was open, or the parts packets moved it
        if (shut && (!a.haveRest || SamePlace(a.cur, a.rest))) return;
        if (!a.haveRest) a.rest = a.cur;
        a.shown = true;
        static int logs = 0;
        if (LogMore(logs, 20)) LOG("your friend's break action is open: its barrel is shown so here (68)");
    }
    a.cur = Lerp(a.cur, shut ? a.rest : now < a.pushUntil ? a.pushTo : there, 1.0f - expf(-dt * (clock ? 200.f : 40.f)));
    if (shut) {
        if (SamePlace(a.cur, a.rest)) a.cur = a.rest, a.shown = false;
    }
    Pose w = PoseMul(g, a.cur);
    SetPosRot(b, {w.px, w.py, w.pz}, {w.qx, w.qy, w.qz, w.qw});
}
// The rounds in it
static void RoundsWithBarrel(ActItem& a, NetItem& n, Il2CppObject* gun, double now) {
    if (!SamePlace(a.barrel, a.barrelWas)) a.barrelWas = a.barrel, a.barrelSince = now;
    if (!a.shown || !NA.mirrorOk || n.mirror.empty() || TEST_SWITCH("BARRELROUNDS_OFF")) return;
    void* barrels = BarrelsOf(n);
    const size_t c = std::min<size_t>(barrels ? il2cpp_array_length(barrels) : 0, std::min<size_t>(4, n.mirror.size()));  // the chambers' come first
    const Pose b = PoseMul(GunPose(gun), a.cur);
    for (size_t i = 0; i < c; i++) {
        NetItem::Mirror& m = n.mirror[i];
        Il2CppObject *disp = m.disp ? il2cpp_gchandle_get_target(m.disp) : nullptr, *go = disp && m.shown ? DisplayGo0(disp) : nullptr;
        if (!go) continue;
        Pose at = PoseRel(a.barrel, m.rel);
        const float dx = at.px - a.seat[i].px, dy = at.py - a.seat[i].py, dz = at.pz - a.seat[i].pz;
        if (now - a.barrelSince > 0.4) a.seat[i] = at, a.seated[i] = true;
        else if (a.seated[i] && dx * dx + dy * dy + dz * dz < 0.02f * 0.02f) at = a.seat[i];  // the two were told a moment apart: that's no way it went
        const Pose w = PoseMul(b, at);
        SetPosRot(CallObj0(U.mGoGetTransform, go), {w.px, w.py, w.pz}, {w.qx, w.qy, w.qz, w.qw});
    }
}
// 120, owner: your friend pushes your open break action shut
static void CloseBarrel(ActItem& a, NetItem& n, Il2CppObject* gun, double now, float dt) {
    if (a.closeAt < 0) return;
    Il2CppObject* h = HingeOf(gun);
    if (!h || BoxedBool(SafeInvoke(AC.mLocked, h, nullptr, "reading a break action"))) {
        if (h) NLOG("%s: your friend pushed it shut (120)", NN(n));
        a.closeAt = -1e9;
        return;
    }
    // It's turned by speed, in the physics (BarrelStep, partstate.inc)
    if (BarrelDriven()) {
        if (now - a.closeAt < 0.5 && BarrelPushed(n.id, now)) return;
        if (a.driveAt < a.closeAt) a.driveAt = now;
        if (now - a.driveAt < 0.8) return;
    } else if (now - a.closeAt <= 0.7) {
        float g = BoxedFloat(SafeInvoke(AC.mGetAngle, h, nullptr, "reading a break action's hinge")), step = 450.f * dt;
        if (!SaneF(g)) g = 0;
        g = fabsf(g) <= step ? 0.f : g > 0 ? g - step : g + step;
        void* v[1] = {&g};
        SafeCall(AC.mSetAngle, h, v, "turning a break action shut");
        return;
    }
    {  // your own thumb on its lever, or it swings too much
        a.closeAt = -1e9;
        SafeCall(AC.mLock, h, nullptr, "shutting a break action");
        NLOG("%s: your friend pushed it shut, it didn't latch by itself: latched (120)", NN(n));
    }
}
// 68: taking a shell by hand out of the friend's open break action
typedef void (*GunUpdateFn)(Il2CppObject*, const MethodInfo*);
static GunUpdateFn orig_GunUpdate = nullptr;
static int g_shownOpen = 0;  // how many of the friend's are shown open right now
static bool ShownOpen(Il2CppObject* gun) {
    if (!g_shownOpen) return false;
    for (auto& i : g_actItems)
        if (i.second.gun && i.second.shown && !i.second.want.locked && il2cpp_gchandle_get_target(i.second.gun) == gun) return true;
    return false;
}
static bool LinearHeld(Il2CppObject* gun, bool* full);  // partstate.inc
static void hk_GunUpdate(Il2CppObject* gun, const MethodInfo* m) {
    bool open = true;
    const bool slides = LinearHeld(gun, &open);
    Il2CppObject* barrels = AC.breechOk && (ShownOpen(gun) || slides || StateOpen(gun, &open)) ? RefAt(gun, AC.offBarrels) : nullptr;  // a trapdoor's own Update would swing it and throw the case out here too
    if (!barrels) return orig_GunUpdate(gun, m);
    void* a[1] = {&open};
    SafeCall(AC.mSetOpen, barrels, a, "opening the chambers of your friend's gun");
    SafeCall(AC.mBarrels, barrels, nullptr, "showing the shells in your friend's gun");
    static int logs = 0;
    if (LogMore(logs, 1)) LOG("your friend's open break action: its shells can be taken by hand here (68)");
}
static void ResolveBreech(Il2CppClass* gun) {
    Il2CppClass *C = FindClass("Footlong.FirearmModules", "BarrelCollection"), *B = FindClass("Footlong.FirearmModules", "Barrel"),
                *Ch = FindClass("Footlong.FirearmModules", "Chamber");
    if (!C || !B || !Ch || TEST_SWITCH("SHELLGRAB_OFF")) return;
    AC.offBarrels = FieldOff(gun, "barrels");
    AC.offOne = FieldOff(C, "singleBarrel"), AC.offMany = FieldOff(C, "multiBarrels"), AC.offShared = FieldOff(C, "sharedExtractInteractable");
    AC.offChamber = FieldOff(B, "chamber"), AC.offExtract = FieldOff(Ch, "extractInteractable");
    AC.mGunUpdate = FindMethod(gun, "Update", 0), AC.mSetOpen = FindMethod(C, "SetChambersOpen", 1), AC.mBarrels = FindMethod(C, "Update", 0);
    AC.breechOk = AC.hingeOk && AC.offBarrels && AC.offOne && AC.offMany && AC.offShared && AC.offChamber && AC.offExtract && AC.mGunUpdate &&
                  MethodPtr(AC.mGunUpdate) && AC.mSetOpen && AC.mBarrels;
    if (AC.breechOk) SwapMethodPtr(AC.mGunUpdate, (void*)hk_GunUpdate, (void**)&orig_GunUpdate);
    AC.breechOk = AC.breechOk && orig_GunUpdate;
    LOG("shells out of the friend's open break action: %s", AC.breechOk ? "can be taken by hand" : "can't be taken (something wasn't found)");
}
// The places a hand takes shells by, on a break action. 68b: and on a falling block
static void BreechHandles(NetItem& n, std::vector<Il2CppObject*>& keep) {
    Il2CppObject* go = AC.breechOk ? KeyGo(n.key) : nullptr;
    void* guns = UAlive(go) ? GetComponentsDeep(go, AC.gunType) : nullptr;
    Il2CppObject* gun = guns && il2cpp_array_length(guns) ? (Il2CppObject*)ArrayAt(guns, 0) : nullptr;
    static const bool leverOff = TEST_SWITCH("LEVERGRAB_OFF");
    const bool lever = !leverOff && AC.fbOk && LeverPart(gun);
    Il2CppObject* c = HingeOf(gun) || lever || StateOpens(gun) ? RefAt(gun, AC.offBarrels) : nullptr;
    if (!c) return;
    static int logs = 0;
    if (lever && LogMore(logs, 1)) LOG("%s in your friend's hand: while its lever is open the round can be taken by hand here (68b)", NN(n));
    auto add = [&](Il2CppObject* in) { if (UAlive(in)) keep.push_back(in); };
    auto barrel = [&](Il2CppObject* b) {
        Il2CppObject* ch = UAlive(b) ? RefAt(b, AC.offChamber) : nullptr;
        if (ch) add(RefAt(ch, AC.offExtract));
    };
    add(RefAt(c, AC.offShared));
    barrel(RefAt(c, AC.offOne));
    void* many = RefAt(c, AC.offMany);
    for (uint32_t i = 0, k = many ? il2cpp_array_length(many) : 0; i < k && i < 16; i++) barrel((Il2CppObject*)ArrayAt(many, i));
}
// It's yours now: open for real if theirs was, with the barrel where it's shown
static void ActTaken(ActItem& a, Il2CppObject* gun) {
    Il2CppObject* h = HingeOf(gun);
    Il2CppObject* b = BarrelTr(h);
    if (!a.shown || !Alive(b)) { a.shown = false; return; }
    a.shown = false;
    Pose g = GunPose(gun), r = PoseMul(g, a.rest), w = PoseMul(g, a.cur);
    SetPosRot(b, {r.px, r.py, r.pz}, {r.qx, r.qy, r.qz, r.qw});
    if (a.want.locked) return;
    if (AC.offPassed) *(bool*)((char*)h + AC.offPassed) = true;  // open already: nothing is thrown out again
    if (AC.offEject) *(bool*)((char*)h + AC.offEject) = false;
    if (SafeCall(AC.mUnlock, h, nullptr, "opening a break action")) SetPosRot(b, {w.px, w.py, w.pz}, {w.qx, w.qy, w.qz, w.qw});
    static int logs = 0;
    if (LogMore(logs, 20)) LOG("you took an open break action from your friend: it's open for real here now");
}

static void SetLever(Il2CppObject* f, const ActState& s) {
    *(bool*)((char*)f + AC.offFbOpen) = s.fbOpen;
    *(float*)((char*)f + AC.offFbPos) = s.fbPos;
    if (AC.offFbReset) *(bool*)((char*)f + AC.offFbReset) = s.fbReset;
    SafeCall(AC.mFbTransforms, f, nullptr, "moving a falling block's lever");
}
static void ApplyAct(ActItem& a, NetItem& n, Il2CppObject* gun, double now, float dt) {
    if (Il2CppObject* h = HingeOf(gun)) {
        if (a.want.hinge) ShowBarrel(a, n, gun, h, now, dt), RoundsWithBarrel(a, n, gun, now);
        return;
    }
    if (now - a.workedAt < 0.3) return;  // your hand moves it: what they said is older
    ActState have = ReadAct(gun);
    ActPlan p = ActPlanFor(have, a.want);
    Il2CppObject* f = have.fb ? LeverPart(gun) : nullptr;
    if (f && p.fb) SetLever(f, a.want);
    if (p.fb && !a.logged) {
        a.logged = true;
        static int logs = 0;
        if (LogMore(logs, 20)) NLOG("%s: your friend's lever is %s: yours is set so, the gun's own state too (101)", NN(n), ActAtRest(a.want) ? "shut" : "open");
    }
    if (ActAtRest(a.want) && !p.fb) a.logged = false;  // logged again the next time it opens
}

#pragma pack(push, 1)
struct ActEntry { uint32_t id, epoch; uint8_t flags; float angle, fbPos; Pose barrel; };  // barrel: on the gun
#pragma pack(pop)
enum { AE_HINGE = 1, AE_LOCKED = 2, AE_FB = 4, AE_FBOPEN = 8, AE_FBRESET = 16, AE_FBHAND = 32 };

// ==== a hand on a part of your friend's gun ====
struct WorkApi {
    bool ok = false;
    size_t offInter = 0, offGpOpen = 0, offGpShut = 0, offTr = 0, offEnd = 0, offAxis = 0, offResist = 0, offEjectAt = 0, offEjectResist = 0, offRange = 0,
           offAnim = 0, offAudio = 0, offSndOpen = 0, offSndShut = 0;
    size_t offHover = 0, offAnimator = 0, offOnGp = 0, offNoGrab = 0;  // InteractionHand, HandAnimator
    const MethodInfo *mEject = nullptr, *mLoaded = nullptr, *mPlay = nullptr, *mGrip = nullptr, *mTrigger = nullptr, *mSetGrab = nullptr, *mTimerSet = nullptr;
} WK;
static const char kPartMagic[4] = {'H', '3', 'J', '1'};
static void ResolveWork(Il2CppClass* F) {
    Il2CppClass *H1 = FindClass("Footlong", "InteractionHand"), *A = FindClass("Footlong", "HandAnimator"), *C = FindClass("Footlong.FirearmModules", "Chamber"),
                *P = FindClass("Footlong.Content", "AudioProfileGunBreach"), *T = FindClass("Footlong", "BoolTimer");
    if (!F || !H1 || !A || TEST_SWITCH("LEVERWORK_OFF")) {
        LOG("a lever on the friend's gun: only they can work it");
        return;
    }
    WK.offInter = FieldOff(F, "interactable"), WK.offGpOpen = FieldOff(F, "grabPoint_openLever"), WK.offGpShut = FieldOff(F, "grabPoint_closeLever");
    WK.offTr = FieldOff(F, "leverTransform"), WK.offEnd = FieldOff(F, "leverEnd"), WK.offAxis = FieldOff(F, "leverMotionAxis");
    WK.offResist = FieldOff(F, "leverOpenResistance"), WK.offEjectAt = FieldOff(F, "ejectThreshold"), WK.offEjectResist = FieldOff(F, "ejectResistance");
    WK.offRange = FieldOff(F, "leverAngleRange"), WK.offAnim = FieldOff(F, "leverAnimating"), WK.offAudio = FieldOff(F, "audio");
    WK.mEject = FindMethod(F, "Eject", 2), WK.mPlay = nullptr;
    if (Il2CppClass* M1 = FindClass("Footlong.FirearmModules", "FirearmModule")) WK.mPlay = FindMethod(M1, "PlaySound", 2);  // what a FallingBlock is made from: looked for in itself it was never found, and a friend's lever made no sound
    if (C) WK.mLoaded = FindMethod(C, "Loaded", 0);
    if (P) WK.offSndOpen = FieldOff(P, "_open"), WK.offSndShut = FieldOff(P, "_close");
    WK.offHover = FieldOff(H1, "hoverPos"), WK.offAnimator = FieldOff(H1, "animator"), WK.offNoGrab = FieldOff(H1, "doNotGrab");
    WK.mGrip = FindMethod(H1, "get_GripInput", 0), WK.mTrigger = FindMethod(H1, "get_TriggerInputRaw", 0);
    WK.offOnGp = FieldOff(A, "grabbingPoint"), WK.mSetGrab = FindMethod(A, "SetGrab", 1);
    if (T) WK.mTimerSet = FindMethod(T, "Set", 1);
    if (!AC.offBarrels) {  // the chamber: found there as well, unless SHELLGRAB_OFF
        if (Il2CppClass* G = FindClass("Footlong", "BreachLoadingFirearm")) AC.offBarrels = FieldOff(G, "barrels");
        if (Il2CppClass* B = FindClass("Footlong.FirearmModules", "BarrelCollection")) AC.offOne = FieldOff(B, "singleBarrel");
        if (Il2CppClass* B = FindClass("Footlong.FirearmModules", "Barrel")) AC.offChamber = FieldOff(B, "chamber");
    }
    WK.ok = AC.offType && WK.offInter && WK.offTr && WK.offEnd && WK.offAxis && WK.offResist && WK.offEjectAt && WK.offEjectResist && WK.offRange && WK.offAnim &&
            WK.mEject && WK.mLoaded && WK.offHover && WK.mGrip && IT.offHoldInteractable && NA.mIsHeld && AC.offBarrels && AC.offOne && AC.offChamber;
    LOG("a lever on the friend's gun: %s", WK.ok ? "you can work it too while they hold it (101)" : "only they can work it (something wasn't found)");
}
static Il2CppObject* LeverChamber(Il2CppObject* gun) {
    Il2CppObject *all = RefAt(gun, AC.offBarrels), *one = all ? RefAt(all, AC.offOne) : nullptr;
    return one ? RefAt(one, AC.offChamber) : nullptr;
}
static bool PuppetsHold();                   // puppet.inc: is any friend's hand a real one on something of yours?
static bool PuppetIs(Il2CppObject* hand);    // ...is it this one?
static Il2CppObject* PuppetHandOn(Il2CppObject* gp);  // ...the one on this grab point
static bool PuppetOnly(Il2CppObject* in);    // ...nobody else's hand is on this Interactable
static bool OwnHandOnLever(Il2CppObject* gun) {
    Il2CppObject *f = WK.ok ? LeverPart(gun) : nullptr, *in = f ? RefAt(f, WK.offInter) : nullptr;
    return UAlive(in) && CallBool0(NA.mIsHeld, in) && !PuppetOnly(in);
}
static void LeverSound(Il2CppObject* f, size_t which, size_t at) {
    Il2CppObject *a = nullptr, *t = RefAt(f, at);
    if (!WK.mPlay || !R.mRefGet || !WK.offAudio || !which || !UAlive(t)) return;
    if (!((bool (*)(void*, Il2CppObject**, const MethodInfo*))MethodPtr(R.mRefGet))((char*)f + WK.offAudio, &a, R.mRefGet) || !UAlive(a)) return;
    void* args[2] = {(char*)a + which, t};
    SafeCall(WK.mPlay, f, args, "a lever's sound");
}
static int g_leverShuts = 0;
static void LeverShutSound(Il2CppObject* f) {
    g_leverShuts++;
    LeverSound(f, WK.offSndShut, WK.offTr);
}
// The friend's hand pushed it shut (they say so), but here it isn't quite
static bool LeverShutOn() {
    static const bool off = TEST_SWITCH("LEVERSHUT_OFF");
    return !off;
}
static void ShutLever(ActItem& a, NetItem& n, Il2CppObject* gun, Il2CppObject* f) {
    if (!LeverShutOn() || !*(bool*)((char*)f + AC.offFbOpen) || OwnHandOnLever(gun) || *(bool*)((char*)f + WK.offAnim)) return;
    ActState s;
    s.fb = true;  // shut, all the way up
    const float was = *(float*)((char*)f + AC.offFbPos);
    SetLever(f, s);
    LeverShutSound(f);
    a.pull = {};
    static int logs = 0;
    if (LogMore(logs, 40)) NLOG("%s: your friend shut its lever, it was %.0f %% open here: shut, with its sound (101)", NN(n), was * 100);
}
// A hand pulls the lever's end to `to`: a frame of it
static LeverMove MoveLever(Il2CppObject* gun, Il2CppObject* f, Vec3 to, bool real) {
    Il2CppObject *t = RefAt(f, WK.offTr), *end = RefAt(f, WK.offEnd), *ch = LeverChamber(gun);
    if (!UAlive(t) || !UAlive(end)) return {};
    // So it's put where it is first
    if (!real && PieceOn("LEVERTWICE_OFF")) SafeCall(AC.mFbTransforms, f, nullptr, "a lever where it is");
    Pose at = ReadPose(t);
    Vec3 e = GetPos(end), ax = {0, 0, 0};
    int axis = *(int*)((char*)f + WK.offAxis);
    (axis == 0 ? ax.x : axis == 1 ? ax.y : ax.z) = 1;
    ax = QRot({at.qx, at.qy, at.qz, at.qw}, ax);  // it turns about it: the same as before the turn
    float axv[3] = {ax.x, ax.y, ax.z}, from[3] = {e.x - at.px, e.y - at.py, e.z - at.pz}, want[3] = {to.x - at.px, to.y - at.py, to.z - at.pz};
    LeverCfg c;
    c.range = *(float*)((char*)f + WK.offRange), c.resist = *(float*)((char*)f + WK.offResist);
    c.ejectAt = *(float*)((char*)f + WK.offEjectAt), c.ejectResist = *(float*)((char*)f + WK.offEjectResist);
    c.loaded = ch && BoxedBool(SafeInvoke(WK.mLoaded, ch, nullptr, "looking into a chamber"));
    ActState s;
    s.fb = true, s.fbOpen = *(bool*)((char*)f + AC.offFbOpen), s.fbPos = *(float*)((char*)f + AC.offFbPos);
    s.fbReset = AC.offFbReset && *(bool*)((char*)f + AC.offFbReset);
    LeverMove m = LeverStep(s, TurnAbout(axv, from, want), c);
    SetLever(f, s);
    if (!real) return m;
    if (m.eject) {
        void* a[2] = {ch, &m.speed};
        SafeCall(WK.mEject, f, a, "throwing out a round");
    }
    if (m.opened) LeverSound(f, WK.offSndOpen, WK.offEnd);
    if (m.shut) LeverShutSound(f);
    return m;
}
// Owner: the friend's hand is on the lever of your gun
static void FriendWorksLever(ActItem& a, NetItem& n, Il2CppObject* gun, double now) {
    Il2CppObject* f = LeverPart(gun);
    if (!f || !WK.ok || now - a.theirHand.at > 0.3) {
        a.theirHand = {}, a.workLogged = false;
        return;
    }
    if (OwnHandOnLever(gun) || *(bool*)((char*)f + WK.offAnim)) return;  // your own hand goes first; so does the game's own swing
    Pose g = GunPose(gun), to = PoseMul(g, {a.pull.x, a.pull.y, a.pull.z, 0, 0, 0, 1});
    LeverMove m = MoveLever(gun, f, {to.px, to.py, to.pz}, true);
    static int logs = 0;
    if (!a.workLogged && LogMore(logs, 20)) NLOG("%s: your friend took hold of its lever in your hand (101)", NN(n));
    a.workLogged = true;
    if ((m.opened || m.shut || m.eject) && LogMore(logs, 60))
        NLOG("%s: your friend %s (101)", NN(n), m.shut ? "shut it with its lever" : m.eject ? "opened it all the way: the round came out" : "pulled its lever open");
}

struct TheirLever { uint32_t id, epoch; Il2CppObject* gun; ActItem* a; };
static std::vector<TheirLever> g_theirLevers;  // this frame's: guns in the friend's hands with a lever
struct WorkHand {             // a hand of yours on a part of the friend's gun
    uint32_t id = 0;
    bool trigger = false;     // held by the trigger, not the grip
    Vec3 grab = {};           // the lever's end in the hand, as it was taken hold of
    HandEntry last = {};
    bool shut = false;        // ...pushed the lever shut, and it still is
    int ends = 0;             // how often "let go" is still to be said
    double sentAt = -1e9;
    bool grip = true, trig = true;  // pressed the frame before
};
static WorkHand g_workHand[2];

static bool PuppetMutesPart(const HandEntry& e);  // puppet.inc
static bool PuppetTakes(int hand, Il2CppObject* gp1, Il2CppObject* gp2);
static bool PieceOn(const char* off);            // partner.inc
static Il2CppObject* MainGrip(const NetItem& n);  // partgrip.inc
static bool UnderTheirHand(const NetItem& gun, Il2CppObject* gp);
// The Martini-Henry's lever
static bool LeverHandOn() { return PieceOn("LEVERHAND_OFF"); }
static bool LeverPlace(uint32_t id, Il2CppObject* gp, bool* theirs) {  // a place of a lever?
    auto a = WK.ok && LeverHandOn() ? g_actItems.find(id) : g_actItems.end();
    Il2CppObject* f = a != g_actItems.end() && a->second.gun ? LeverPart(il2cpp_gchandle_get_target(a->second.gun)) : nullptr;
    *theirs = f && a->second.want.fbHand && NowSec() - a->second.gotAt < 30.0;
    return f && gp && (gp == RefAt(f, WK.offGpOpen) || gp == RefAt(f, WK.offGpShut));
}
static bool MainGripFirst(uint32_t id, Vec3 hand, float lever) {  // a free main grip nearer than the lever: that one's meant
    NetItem* n = NetById(id);
    Il2CppObject* m = n ? MainGrip(*n) : nullptr;
    return m && Dist2(GetPos(CallObj0(H.mCompTransform, m)), hand) < lever * lever && !UnderTheirHand(*n, m);
}
static void SendPart(const HandEntry& e) {
    if (PuppetMutesPart(e)) return;
    char buf[12 + sizeof(HandEntry)];
    memcpy(buf, kPartMagic, 4);
    memcpy(buf + 4, &g_mySession, 4);
    memcpy(buf + 8, &g_netLevel, 4);
    memcpy(buf + 12, &e, sizeof(e));
    if (g_mySession) NetSend(buf, sizeof(buf));
}
static void PartHand(HandEntry& e, Il2CppObject* part, int h) {  // how your hand sits on the part (a transform)
    Pose t, g;
    if (!DrawnBoth(h, part, &t, &g)) t = DrawnThen(e.id, ReadPose(part)), g = ReadHandPose(g_netPlayer, h, h ? U.mPlayerRight : U.mPlayerLeft);
    const Pose p = PoseRel(t, g);
    e.hand = (uint8_t)(h + 1);
    e.at[0] = p.px, e.at[1] = p.py, e.at[2] = p.pz;
    e.rot[0] = Q16(p.qx), e.rot[1] = Q16(p.qy), e.rot[2] = Q16(p.qz), e.rot[3] = Q16(p.qw);
}
static void AlignGrab(Il2CppObject* gp, Il2CppObject* animator);  // partner.inc
static void PoseHandOn(Il2CppObject* ih, Il2CppObject* gp, Il2CppObject* onlyFrom1, Il2CppObject* onlyFrom2, bool any) {
    Il2CppObject* an = WK.mSetGrab && WK.offAnimator ? RefAt(ih, WK.offAnimator) : nullptr;
    if (!UAlive(an)) return;
    Il2CppObject* on = WK.offOnGp ? RefAt(an, WK.offOnGp) : nullptr;
    if (on == gp || (!any && on != onlyFrom1 && on != onlyFrom2)) return;
    if (gp) AlignGrab(gp, an);
    void* a[1] = {gp};
    SafeCall(WK.mSetGrab, an, a, "putting your hand on a lever");
}
static void LetGoPart(int h, Il2CppObject* ih, Il2CppObject* gun, const char* why) {
    WorkHand& w = g_workHand[h];
    if (!w.id) return;
    Il2CppObject* f = UAlive(gun) ? LeverPart(gun) : nullptr;
    // only if nothing else has taken the hand's pose over meanwhile; a gun that's gone took its places with it
    if (UAlive(ih) && f) PoseHandOn(ih, nullptr, RefAt(f, WK.offGpOpen), RefAt(f, WK.offGpShut), false);
    else if (UAlive(ih)) {
        Il2CppObject *an = WK.offAnimator ? RefAt(ih, WK.offAnimator) : nullptr, *on = UAlive(an) && WK.offOnGp ? RefAt(an, WK.offOnGp) : nullptr;
        if (on && !UAlive(on)) PoseHandOn(ih, nullptr, nullptr, nullptr, true);
    }
    static int logs = 0;
    if (LogMore(logs, 20)) NLOG("your hand is off the lever of your friend's gun (%s) (101)", why);
    w.id = 0, w.ends = w.shut ? 7 : 3;  // that it is shut has to arrive
}
static void WorkFrame(double now) {
    if (!WK.ok) return;
    for (int h = 0; h < 2; h++) {
        WorkHand& w = g_workHand[h];
        if (!w.id && w.ends > 0 && now - w.sentAt >= 1.0 / 30) {
            w.last.flags = PF_END | (w.shut ? PF_SHUT : 0), w.ends--, w.sentAt = now;
            SendPart(w.last);
        }
        if (g_theirLevers.empty() && !w.id) {
            w.grip = w.trig = true;  // a hand that was closed already doesn't take hold
            continue;
        }
        Il2CppObject* ih = g_netPlayer ? HandOf(g_netPlayer, h) : nullptr;
        if (!UAlive(ih)) {
            LetGoPart(h, nullptr, nullptr, "no hand");
            continue;
        }
        bool grip = BoxedBool(SafeInvoke(WK.mGrip, ih, nullptr, "reading the grip")), trig = WK.mTrigger && BoxedBool(SafeInvoke(WK.mTrigger, ih, nullptr, "reading the trigger"));
        bool pressed = grip && !w.grip, pressedTrig = trig && !w.trig;
        w.grip = grip, w.trig = trig;
        bool full = UAlive(RefAt(ih, IT.offHoldInteractable));
        Il2CppObject* hp = RefAt(ih, WK.offHover);
        if (!UAlive(hp)) continue;
        Vec3 at = GetPos(hp);
        Pose hand = ReadPose(CallObj0(H.mCompTransform, ih));
        if (!w.id && !full && (pressed || pressedTrig)) {
            TheirLever* best = nullptr;
            float bd = 0.12f;
            for (auto& l : g_theirLevers) {
                if (g_workHand[!h].id == l.id) continue;  // one hand at a time
                Il2CppObject *f = LeverPart(l.gun), *end = f ? RefAt(f, WK.offEnd) : nullptr;
                if (!UAlive(end)) continue;
                Vec3 e = GetPos(end), d = {e.x - at.x, e.y - at.y, e.z - at.z};
                float m = sqrtf(d.x * d.x + d.y * d.y + d.z * d.z);
                if (m < bd) bd = m, best = &l;
            }
            if (!best || (LeverHandOn() ? MainGripFirst(best->id, at, bd) : PuppetTakes(h, RefAt(LeverPart(best->gun), WK.offGpOpen), RefAt(LeverPart(best->gun), WK.offGpShut)))) continue;  // then PartnerFrame has it
            Vec3 e = GetPos(RefAt(LeverPart(best->gun), WK.offEnd));
            Pose g = PoseRel(hand, {e.x, e.y, e.z, 0, 0, 0, 1});
            w.shut = false, w.id = best->id, w.trigger = !pressed, w.grab = {g.px, g.py, g.pz}, w.sentAt = -1e9;
            static int logs = 0;
            if (LogMore(logs, 20)) NLOG("you took hold of the lever of your friend's gun, %.0f cm from your hand (101)", bd * 100);
        }
        if (!w.id) continue;
        TheirLever* l = nullptr;
        for (auto& t : g_theirLevers) if (t.id == w.id) l = &t;
        if (!l) {
            NetItem* n = NetById(w.id);
            ActItem* a = n && g_actItems.count(w.id) ? &g_actItems[w.id] : nullptr;
            LetGoPart(h, ih, a && a->gun ? il2cpp_gchandle_get_target(a->gun) : nullptr, a && !n->mine && a->want.fbHand ? "their own hand is on it" : "they don't hold it any more");
            continue;
        }
        Il2CppObject *f = LeverPart(l->gun), *end = RefAt(f, WK.offEnd), *tr = RefAt(f, WK.offTr);
        if (full || !(w.trigger ? trig : grip) || !UAlive(end) || !UAlive(tr)) {
            LetGoPart(h, ih, l->gun, full ? "something else is in it" : "let go");
            continue;
        }
        Pose to = PoseMul(hand, {w.grab.x, w.grab.y, w.grab.z, 0, 0, 0, 1});
        Vec3 e = GetPos(end), d = {e.x - to.px, e.y - to.py, e.z - to.pz};
        if (d.x * d.x + d.y * d.y + d.z * d.z > 0.25f * 0.25f) {
            LetGoPart(h, ih, l->gun, "too far away");
            continue;
        }
        bool was = *(float*)((char*)f + AC.offFbPos) < 0.5f;
        LeverMove m = MoveLever(l->gun, f, {to.px, to.py, to.pz}, false);
        w.shut = m.shut || (w.shut && !*(bool*)((char*)f + AC.offFbOpen));
        l->a->workedAt = now;
        PoseHandOn(ih, RefAt(f, was ? WK.offGpOpen : WK.offGpShut), nullptr, nullptr, true);
        if (WK.mTimerSet && WK.offNoGrab) {  // a closed hand would pick up the next best thing
            float t = 0.1f;
            void* a[1] = {&t};
            SafeCall(WK.mTimerSet, (char*)ih + WK.offNoGrab, a, "keeping a hand on a lever");
        }
        if (now - w.sentAt < 1.0 / 30) continue;
        w.sentAt = now;
        Pose p = PoseRel(GunPose(l->gun), to);
        HandEntry s = {};
        s.id = l->id, s.epoch = l->epoch, s.kind = PK_LEVER, s.flags = w.shut ? PF_SHUT : 0;
        s.a[0] = p.px, s.a[1] = p.py, s.a[2] = p.pz;
        PartHand(s, tr, h);
        w.last = s;
        SendPart(s);
    }
}

// The friend's hand on a part, for the ghost: it sits on it exactly, not a little beside it
struct TheirPart { GcHandle part = 0; Pose rel = kNoPose; double at = -1e9; float glue = 0; Pose even = kNoPose; Il2CppObject* evenOf = nullptr; };  // evenOf: only compared
static PerFriend<TheirPart[2]> g_theirPartOf;
#define g_theirPart g_theirPartOf[g_who]  // left, right; a row per player when there are more
static int HandNo(int hand) { return hand ? hand + 2 * (g_who - 1) : 0; }  // PartSaid: 1 left, 2 right; the next friend's 3 and 4
static bool PartHandOn(int h) { return NowSec() - g_theirPart[h].at < 0.25; }
static void PartHands(Pose* shown, float dt) {
    double now = NowSec();
    for (int h = 0; h < 2; h++) {
        TheirPart& t = g_theirPart[h];
        if (!t.part) continue;
        Il2CppObject* tr = il2cpp_gchandle_get_target(t.part);
        bool on = UAlive(tr) && now - t.at < 0.25;
        t.glue = on ? fminf(1.f, t.glue + dt / (PieceOn("HANDNEARCLOCK_OFF") ? 0.04f : 0.08f)) : fmaxf(0.f, t.glue - dt / 0.1f);
        if (!UAlive(tr) || t.glue <= 0) {
            il2cpp_gchandle_free(t.part);
            t = TheirPart();
            continue;
        }
        if (t.evenOf != tr || !PartEvenOn()) t.even = t.rel, t.evenOf = tr;  // it's told 30 times a second only: evened out in between
        else t.even = HrBetween(t.even, t.rel, 1 - expf(-dt / 0.05f));
        Pose at = PoseMul(ReadPose(tr), t.even), &s = shown[1 + h];
        float x = at.px - s.px, y = at.py - s.py, z = at.pz - s.pz;
        if (x * x + y * y + z * z < 0.5f * 0.5f) s = GlueHand(h, s, tr, t.even, t.glue);
    }
}
static Il2CppObject* SlideHand(NetItem& n, const HandEntry& e, double now);  // partrack.inc
static void ResolveRack();
static void RackFrame(double now);
static void OwnerSays(NetItem& n, const HandEntry& e, double now);
static Il2CppObject* BoltHand(NetItem& n, const HandEntry& e, double now);  // partbolt.inc
static void ResolveBolt();
static Il2CppObject* TurnHand(NetItem& n, const HandEntry& e, double now);  // partturn.inc
static Il2CppObject* GripHand(NetItem& n, const HandEntry& e, double now);  // partgrip.inc
static Il2CppObject* MagSlideHand(NetItem& n, const HandEntry& e, double now);  // partmag.inc
static int g_partGot = 0;
static void MagDepthHear(NetItem& gun, const HandEntry& e, double now);    // partmag.inc
static void AttachRailHear(NetItem& gun, const HandEntry& e, double now);  // partattach.inc
static void OnPartPacket(const char* buf, size_t n) {
    if (n < 12 + sizeof(HandEntry)) return;
    uint32_t session, level;
    memcpy(&session, buf + 4, 4);
    memcpy(&level, buf + 8, 4);
    if (!E.peerSession || session != E.peerSession || level != g_netLevel) return;
    HandEntry e;
    memcpy(&e, buf + 12, sizeof(e));
    for (int i = 0; i < 3; i++) if (!SaneF(e.a[i]) || !SaneF(e.at[i])) return;
    if (e.hand < 1 || e.hand > (e.kind == PK_MAG ? 3 : 2)) return;
    NetItem* it = NetById(e.id);
    if (!it || it->lookalike) return;
    double now = NowSec();
    bool end = e.flags & PF_END;
    Il2CppObject* part = nullptr;  // what the hand is shown on
    if (e.kind == PK_LEVER) {      // the friend's hand, your gun
        if (!WK.ok || !it->mine || e.epoch != it->epoch) return;
        ActItem* a = ActFor(e.id);
        Il2CppObject *gun = a ? ActGun(*a, *it) : nullptr, *f = gun ? LeverPart(gun) : nullptr;
        if (!f || !PartHandTakes(a->theirHand, HandNo(e.hand), now)) return;
        if (e.flags & PF_SHUT) ShutLever(*a, *it, gun, f);
        if (end) a->theirHand = {}, a->workLogged = false;
        else a->theirHand.hand = HandNo(e.hand), a->theirHand.at = now, a->pull = {e.a[0], e.a[1], e.a[2]};
        part = RefAt(f, WK.offTr);
    } else if (e.kind == PK_PIN) {  // the friend's hand, their grenade
        if (it->mine || e.epoch < it->epoch) return;
        part = PinPulling(*it, e, now);
    } else if (e.kind == PK_SLIDE) {  // the friend's hand, your gun
        if (!it->mine) return OwnerSays(*it, e, now);  // their own hand, their gun
        if (e.epoch != it->epoch) return;
        part = SlideHand(*it, e, now);
    } else if (e.kind == PK_BOLT || e.kind == PK_TURN) {  // the friend's hand, your gun
        if (!it->mine || e.epoch != it->epoch) return;
        part = e.kind == PK_BOLT ? BoltHand(*it, e, now) : TurnHand(*it, e, now);
    } else if (e.kind == PK_GRIP) {  // the friend's hand, your gun
        if (!it->mine || e.epoch != it->epoch) return;
        part = GripHand(*it, e, now);
    } else if (e.kind == PK_MAG) {  // their magazine, in their hand, your gun
        if (!it->mine || e.epoch != it->epoch) return;
        part = MagSlideHand(*it, e, now);
    } else if (e.kind == PK_DEPTH) return MagDepthHear(*it, e, now);  // the magazine in their own gun: partmag.inc
    else if (e.kind == PK_RAIL) return AttachRailHear(*it, e, now);   // their attachment at your gun: partattach.inc
    else return;
    g_partGot++;
    if (e.hand > 2) return;  // a magazine no hand is on: magknock.inc
    TheirPart& t = g_theirPart[e.hand - 1];
    if (end || !UAlive(part)) {
        t.at = -1e9;
        return;
    }
    if (!t.part || il2cpp_gchandle_get_target(t.part) != part) {
        if (t.part) il2cpp_gchandle_free(t.part);
        t.part = il2cpp_gchandle_new(part, false);
    }
    t.rel = {e.at[0], e.at[1], e.at[2], e.rot[0] / 32767.f, e.rot[1] / 32767.f, e.rot[2] / 32767.f, e.rot[3] / 32767.f};
    if (!SanePose(&t.rel)) t.rel = kNoPose;
    t.at = now;
}

static void ActionsFrame(double now) {
    if (!AC.tried) ResolveActions(), ResolveRack(), ResolveBolt();
    RackFrame(now);  // partrack.inc: 120
    if (!AC.hingeOk && !AC.fbOk) return;
    if (g_netLevel != g_actLevel) {
        ForgetActions();
        g_actLevel = g_netLevel;
    }
    // items no longer shared: forgotten, looked for once a second
    static double pruned = -1e9;
    if (now - pruned > 1.0) {
        pruned = now;
        for (auto i = g_actItems.begin(); i != g_actItems.end();) {
            if (NetById(i->first)) {
                ++i;
                continue;
            }
            if (i->second.gun) il2cpp_gchandle_free(i->second.gun);
            i = g_actItems.erase(i);
        }
    }
    bool together = g_havePeer && PeerLive();
    static double last = 0;
    float dt = (float)fmin(fmax(now - last, 0.001), 0.05);
    last = now;
    char buf[kNetMaxPlain];
    size_t len = 0;
    auto flush = [&]() {
        if (len > 12) NetSend(buf, len);
        len = 0;
    };
    g_shownOpen = 0;
    g_theirLevers.clear();
    for (auto& n : g_net) {
        if (n.lookalike || !n.id) continue;
        ActItem* a = ActFor(n.id);
        if (!a) continue;
        Il2CppObject* gun = ActGun(*a, n);
        if (!gun) continue;
        if (!n.mine) {  // follower: ours like theirs (for 30 s after the last word; then it's left alone)
            if (now - a->gotAt < 30.0 || a->shown) ApplyAct(*a, n, gun, now, dt);
            g_shownOpen += a->shown && !a->want.locked;
            a->theirHand = {}, a->closeAt = -1e9;
            if (WK.ok && together && !a->want.fbHand && LeverPart(gun) && HeldByPeer(n)) g_theirLevers.push_back({n.id, n.epoch, gun, a});
            continue;
        }
        if (a->shown) ActTaken(*a, gun);
        a->gotAt = -1e9;  // ours now: what the friend said before doesn't count any more
        if (!together) continue;
        if (a->theirHand.hand) FriendWorksLever(*a, n, gun, now);
        CloseBarrel(*a, n, gun, now, dt);
        ActState s = ReadAct(gun);
        if (!s.hinge && !s.fb) continue;
        s.fbHand = s.fb && OwnHandOnLever(gun);
        bool differs = ActDiffers(s, a->sent);
        if (differs) a->changedAt = now;
        if (!ActDue(now, a->sentAt, a->changedAt, differs, ActAtRest(s))) continue;
        if (differs && ActAtRest(s) != ActAtRest(a->sent)) {
            static int logs = 0;
            if (LogMore(logs, 20)) NLOG("%s: your %s is %s: your friend's is set so", NN(n), s.hinge ? "break action" : "lever", ActAtRest(s) ? "shut" : "open");
        }
        a->sent = s, a->sentAt = now;
        ActEntry e = {n.id, n.epoch,
                      (uint8_t)((s.hinge ? AE_HINGE : 0) | (s.locked ? AE_LOCKED : 0) | (s.fb ? AE_FB : 0) | (s.fbOpen ? AE_FBOPEN : 0) | (s.fbReset ? AE_FBRESET : 0) |
                                (s.fbHand ? AE_FBHAND : 0)),
                      s.angle, s.fbPos, kNoPose};
        if (Il2CppObject* b = s.hinge ? BarrelTr(HingeOf(gun)) : nullptr) e.barrel = PoseRel(GunPose(gun), ReadPose(b));
        if (s.hinge && s.locked) { const Pose rest = e.barrel; OwnBarrelRest(n.id, rest); }  // e is packed
        if (len + sizeof(e) > sizeof(buf)) flush();
        if (!len) {
            memcpy(buf, kActMagic, 4);
            memcpy(buf + 4, &g_mySession, 4);
            memcpy(buf + 8, &g_netLevel, 4);
            len = 12;
        }
        memcpy(buf + len, &e, sizeof(e));
        len += sizeof(e);
    }
    flush();
    WorkFrame(now);
}

static int g_actGot = 0;
static void OnActPacket(const char* buf, size_t n) {
    if (n < 12 || (!AC.hingeOk && !AC.fbOk)) return;
    uint32_t session, level;
    memcpy(&session, buf + 4, 4);
    memcpy(&level, buf + 8, 4);
    if (!E.peerSession || session != E.peerSession || level != g_netLevel) return;
    double now = NowSec();
    for (size_t o = 12; o + sizeof(ActEntry) <= n; o += sizeof(ActEntry)) {
        ActEntry e;
        memcpy(&e, buf + o, sizeof(e));
        if (!SaneF(e.angle) || !SaneF(e.fbPos) || fabsf(e.angle) > 360.f) continue;
        NetItem* it = NetById(e.id);
        if (!it || it->mine || e.epoch < it->epoch) continue;
        ActItem* a = ActFor(e.id);
        if (!a) continue;
        a->want.hinge = e.flags & AE_HINGE;
        a->want.locked = e.flags & AE_LOCKED;
        a->want.angle = e.angle;
        a->want.fb = e.flags & AE_FB;
        a->want.fbOpen = e.flags & AE_FBOPEN;
        a->want.fbReset = e.flags & AE_FBRESET;
        a->want.fbHand = e.flags & AE_FBHAND;
        a->want.fbPos = e.fbPos < 0 ? 0 : e.fbPos > 1 ? 1 : e.fbPos;
        Pose barrel = e.barrel;  // it's packed: a copy lies where it should
        if ((e.flags & AE_HINGE) && SanePose(&barrel)) {
            a->barrel = barrel;
            BarrelWas(*a, g_track.play + g_track.delay, barrel, e.flags & AE_LOCKED);
            if (e.flags & AE_LOCKED) a->rest = barrel, a->haveRest = true;
        }
        a->gotAt = now;
        g_actGot++;
    }
}
