// ==== container lids: one lid for both (W1) ====
// Included by h3coop.cpp after partturn.inc
// What the game does: with latches the lid can't be grabbed and is held still (kinematic)

static const char kLidMagic[4] = {'H', '3', 'Y', '1'};
enum { kLidLatches = 8 };
enum { LF_ROT = 1, LF_MOVES = 2 };  // LidEntry.flags: `rot` counts (the sender had it last); it's moving now
static const float kLatchTurn = 0.2f;  // (s) a latch's way
static const float kLidFar = 5.f;      // (degrees) less than this apart is the same place

static struct {
    bool tried = false, ok = false;
    Il2CppObject* type = nullptr;
    size_t joint = 0, inter = 0, hasLatches = 0, sound = 0, latches = 0, hands = 0;
    size_t lTr = 0, lInter = 0, lRest = 0, lOpen = 0, lIsOpen = 0;
    const MethodInfo *mAnchor = nullptr, *mTo = nullptr, *mBody = nullptr;
    Il2CppObject* lootType = nullptr;  // PCG.LootPoint, under the container
    size_t lootSize = 0, lootMade = 0;
} LI;

struct WordOrder { uint32_t session = 0, at = 0; };  // the newest word heard: LateWord, below
struct SyncLid {
    GcHandle h = 0;                  // the ContainerHingedLid
    GcHandle inter = 0, body = 0;    // the handle's Interactable; the Rigidbody that turns
    GcHandle base = 0;               // the transform of what it hangs on (0: the world)
    Vec3 at = {0, 0, 0};             // the hinge, in the world: what it's known by
    Vec3 hinge = {0, 0, 0}, arm = {0, 0, 0};  // the hinge as `base` sees it, and as the lid sees it
    int latches = 0;
    uint8_t open = 0, mineOpen = 0;  // latches undone here (or being undone); by your own hand
    float turn[kLidLatches];         // one the friend undid: how far it has turned here (-1: none)
    uint16_t epoch = 0;              // goes up each time a hand takes it over; the higher one counts
    bool mine = false;               // your hand had it last
    bool follows = false, still = false;  // it's being turned to where the friend has it; the mod holds it still for that
    uint8_t tries = 0;
    double heldAt = -1e9, movedAt = -1e9, sent = -1e9, got = -1e9, busy = -1e9, dropped = -1e9, ranAt = -1e9, nearAt = -1e9;
    Quat want = {0, 0, 0, 1}, shown = {0, 0, 0, 1}, last = {0, 0, 0, 1}, agreed = {0, 0, 0, 1};
    GcHandle blocked = 0;
    bool grabWas = true;
    int who = 1, handOf = 1;           // who had it last, if not you; whose hand is on it
    int hand = 0, side = 0, part = 0;  // the friend's hand on it: 1 left, 2 right (0: none), the last one; 0 the lid, 1.. a latch
    Pose rel = {0, 0, 0, 0, 0, 0, 1};
    float glue = 0;
    std::vector<GcHandle> loot;      // where its things appear (LootPoint)
    bool made = false;               // they have been made (or it was open before we looked)
    double madeAt = -1e9;
    int came = 0;
    WordOrder word;
};
static std::vector<SyncLid> g_lids;
static uint32_t g_lidLevel = 0, g_lidPeer = 0;
static double g_lidScanAt = 0;
static int g_lidScans = 0;
static uint32_t g_lidNews = 0;
static void (*g_lidOut)(const void*, size_t) = NetSend;

#pragma pack(push, 1)
struct LidEntry { float at[3]; uint16_t epoch; uint8_t flags, open, part, hand; int16_t rot[4]; float rel[3]; int16_t relRot[4]; };
#pragma pack(pop)

static bool LidsOff() { static const bool off = TEST_SWITCH("LIDS_OFF"); return off; }
static void ResolveLids() {
    LI.tried = true;
    Il2CppClass *L = FindClass("Footlong", "ContainerHingedLid"), *T = L ? NestedIn("Footlong", "ContainerHingedLid", "Latch") : nullptr,
                *I = FindClass("Footlong", "Interactable"), *J = FindClass("UnityEngine", "Joint");
    if (LidsOff() || !L || !I || !J) return;
    LI.joint = FieldOff(L, "joint"), LI.inter = FieldOff(L, "interactable");
    LI.hasLatches = FieldOff(L, "hasLatches"), LI.sound = FieldOff(L, "unlatchSound"), LI.latches = FieldOff(L, "latches");
    LI.hands = FieldOff(I, "holdingHands");
    if (T) {
        LI.lTr = FieldOff(T, "transform"), LI.lInter = FieldOff(T, "interactable"), LI.lRest = FieldOff(T, "restRot");
        LI.lOpen = FieldOff(T, "openRot"), LI.lIsOpen = FieldOff(T, "isOpen");
    }
    LI.mAnchor = FindMethod(J, "get_anchor", 0), LI.mTo = FindMethod(J, "get_connectedBody", 0), LI.mBody = FindMethod(I, "get_Rigidbody", 0);
    LI.ok = LI.joint && LI.inter && LI.hasLatches && LI.latches && LI.hands && LI.lTr && LI.lInter && LI.lRest && LI.lOpen && LI.lIsOpen &&
            LI.mAnchor && LI.mTo && LI.mBody && H.mRbKinematic && NA.mRbGetKin && H.mSetLocalRot && H.mBehaviourEnabled;
    if (LI.ok) LI.type = TypeObj(L);
    if (Il2CppClass* P = FindClass("Footlong.PCG", "LootPoint")) {
        LI.lootSize = FieldOff(P, "size"), LI.lootMade = FieldOff(P, "_hasSpawnedLoot");
        if (LI.lootSize && LI.lootMade) LI.lootType = TypeObj(P);
    }
    if (LI.ok) LOG("what's in containers: %s (19)", LI.lootType ? "the same thing for both, taken once" : "each game's own (something wasn't found)");
    LOG("container lids: %s", LI.ok ? "shared, with their latches and handles" : "each game's own (something wasn't found)");
}

// Now each says when it was true, and one from before the last heard is left out
static bool LateWord(WordOrder& w, uint32_t session, uint32_t at, const char* what) {
    static const bool off = TEST_SWITCH("LATEWORD_OFF");
    const int32_t after = (int32_t)(at - w.at);
    if (!off && w.session == session && after < 0 && after > -50000) {  // more than 5 s: that's no detour
        static int logs = 0;
        if (LogMore(logs, 20)) LOG("a word about %s came %.0f ms late: left out (W7)", what, after * -0.1);
        return true;
    }
    w.session = session, w.at = at;
    return false;
}
static const size_t kWordHead = 16;  // magic, session, level, at
static size_t PutWordHead(char* buf, const char* magic, uint32_t level) {
    const uint32_t at = (uint32_t)(int64_t)(g_time.frames * 1e4);
    memcpy(buf, magic, 4), memcpy(buf + 4, &g_mySession, 4), memcpy(buf + 8, &level, 4), memcpy(buf + 12, &at, 4);
    return kWordHead;
}

static Il2CppObject* Held(GcHandle h) {
    Il2CppObject* o = h ? il2cpp_gchandle_get_target(h) : nullptr;
    return UAlive(o) ? o : nullptr;
}
static float QAngle(Quat a, Quat b) {  // degrees between two rotations
    float d = fabsf(a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w);
    return d >= 1.f ? 0.f : 2.f * acosf(d) * 57.29578f;
}
static bool UnitQ(Quat q) { return fabsf(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w - 1.f) < 0.05f; }
static Il2CppObject* LidLatch(Il2CppObject* lid, int i) {
    void* a = RefAt(lid, LI.latches);
    return a && (uint32_t)i < il2cpp_array_length(a) ? (Il2CppObject*)ArrayAt(a, i) : nullptr;
}
static int HandsOn(Il2CppObject* inter, Il2CppObject** first = nullptr) {
    int n = 0;
    Il2CppObject* by = UAlive(inter) ? ListAt(RefAt(inter, LI.hands), 0, &n) : nullptr;
    if (first) *first = by;
    return n;
}
static void LidStill(Il2CppObject* body, bool on) { ((void (*)(Il2CppObject*, bool, const MethodInfo*))MethodPtr(H.mRbKinematic))(body, on, H.mRbKinematic); }
static void LidEnable(Il2CppObject* c, bool on) {
    if (UAlive(c)) ((void (*)(Il2CppObject*, bool, const MethodInfo*))MethodPtr(H.mBehaviourEnabled))(c, on, H.mBehaviourEnabled);
}
static bool LidFree(const SyncLid& l, Il2CppObject* lid) {  // all its latches are open (or it has none)
    for (int i = 0; i < l.latches; i++) {
        Il2CppObject* t = LidLatch(lid, i);
        if (!t || !*(bool*)((char*)t + LI.lIsOpen)) return false;
    }
    return true;
}
static Pose LidBase(const SyncLid& l) {
    Il2CppObject* b = Held(l.base);
    return b ? ReadPose(b) : kNoPose;
}
static Quat LidRot(const SyncLid& l, Il2CppObject* body) {  // how it's turned, as what it hangs on sees it
    Pose p = PoseRel(LidBase(l), ReadPose(CallObj0(H.mCompTransform, body)));
    return {p.qx, p.qy, p.qz, p.qw};
}
static void TurnLid(const SyncLid& l, Il2CppObject* body, Quat rot) {  // turned about its hinge
    Pose b = LidBase(l);
    Vec3 a = QRot(rot, l.arm);
    Pose p = PoseMul(b, {l.hinge.x - a.x, l.hinge.y - a.y, l.hinge.z - a.z, rot.x, rot.y, rot.z, rot.w});
    SetPosRot(CallObj0(H.mCompTransform, body), {p.px, p.py, p.pz}, {p.qx, p.qy, p.qz, p.qw});
}
static void LetLidGo(SyncLid& l) {  // it's physics' again
    l.follows = false;
    if (!l.still) return;
    l.still = false;
    if (Il2CppObject* b = Held(l.body)) LidStill(b, false);
}
static void BlockLid(SyncLid& l, bool block) {  // as BlockLever
    if (!NA.offGrabAllowed) return;
    Il2CppObject* in = Held(l.inter);
    if (block && !l.blocked && in) {
        bool* f = (bool*)((char*)in + NA.offGrabAllowed);
        l.grabWas = *f, *f = false;
        l.blocked = il2cpp_gchandle_new(in, false);
    } else if (!block && l.blocked) {
        if (Il2CppObject* o = Held(l.blocked)) *(bool*)((char*)o + NA.offGrabAllowed) = l.grabWas;
        il2cpp_gchandle_free(l.blocked);
        l.blocked = 0;
    }
}
static void FreeLid(SyncLid& l) {
    BlockLid(l, false);
    LetLidGo(l);
    for (GcHandle* h : {&l.h, &l.inter, &l.body, &l.base})
        if (*h) il2cpp_gchandle_free(*h), *h = 0;
    for (GcHandle h : l.loot) il2cpp_gchandle_free(h);
    l.loot.clear();
}

// ==== what a container's lid lets out ====
static bool BoxLootMade(const SyncLid& l) {
    for (GcHandle h : l.loot)
        if (Il2CppObject* p = Held(h); p && *(bool*)((char*)p + LI.lootMade)) return true;
    return false;
}
static void BoxLootLook(SyncLid& l, double now) {  // a byte or two read: also from inside Storable.Start, the frame they're made
    if (l.made || !BoxLootMade(l)) return;
    l.made = true, l.madeAt = now;
}
static bool InBox(const SyncLid& l, const Vec3& p) {
    for (GcHandle h : l.loot) {
        Il2CppObject* o = Held(h);
        if (!o) continue;
        const float* size = (const float*)((char*)o + LI.lootSize);
        const Pose r = PoseRel(ReadPose(CallObj0(H.mCompTransform, o)), {p.x, p.y, p.z, 0, 0, 0, 1});
        if (fabsf(r.px) < size[0] * 0.5f + 0.2f && fabsf(r.pz) < size[1] * 0.5f + 0.2f && r.py > -0.2f && r.py < 0.8f) return true;
    }
    return false;
}
static std::vector<GcHandle> g_boxLate;  // ours, made after the friend had taken theirs: they go next frame
static bool BoxSpawned(Il2CppObject* st) {
    static const bool off = TEST_SWITCH("BOXSPAWN_OFF");
    if (off || g_lids.empty() || g_levelSince <= 0) return false;
    const double now = NowSec();
    const Vec3 at = GetPos(CallObj0(H.mCompTransform, st));
    for (auto& l : g_lids) {
        if (l.loot.empty() || Dist2(l.at, at) > 9.f) continue;
        BoxLootLook(l, now);
        if (now - l.madeAt > 6.0 || !InBox(l, at) || GrabbedNow(st)) continue;  // they're loaded one after the other
        uint32_t def = 0, o = 0;
        char name[64] = "";
        ItemIdentity(st, &def, &o, name, sizeof(name));
        if (!def) return false;
        l.came++;
        LootHeard* gone = nullptr;
        for (auto& h : g_lootHeard)
            if (h.session == M.inSession && h.alone > 0 && h.was.homed && h.was.def == def && Dist2(h.was.home, at) < kSameHome * kSameHome &&
                (!gone || Dist2(h.was.home, at) < Dist2(gone->was.home, at))) gone = &h;
        static int logs = 0;
        if (LogMore(logs, 80)) LOG("loot: %s came out of the container at (%.1f, %.1f, %.1f)%s (19)", name, l.at.x, l.at.y, l.at.z, gone ? ": your friend has it already, so it goes" : ", for both of you");
        if (gone) gone->alone = -1e9, g_boxLate.push_back(il2cpp_gchandle_new(st, false));
        else LooseAdd(st, def, at);
        return true;
    }
    return false;
}
static void BoxLateFrame() {
    for (GcHandle h : g_boxLate) {
        Il2CppObject* st = il2cpp_gchandle_get_target(h);
        Il2CppObject* v = UAlive(st) ? StorableVrb(st) : nullptr;
        if (UAlive(v) && !NetByKey(v)) DestroyWhole(v);
        il2cpp_gchandle_free(h);
    }
    g_boxLate.clear();
}

static void ForgetLids() {
    for (auto& l : g_lids) FreeLid(l);
    g_lids.clear();
    g_lidScans = 0;
}

static void ScanLids() {
    int added = 0, latched = 0;
    for (Il2CppObject* o : AllOf(LI.type, true)) {
        bool have = false;
        for (auto& l : g_lids) have |= il2cpp_gchandle_get_target(l.h) == o;
        Il2CppObject *in = RefAt(o, LI.inter), *joint = RefAt(o, LI.joint);
        if (have || g_lids.size() >= 512 || !UAlive(in) || !UAlive(joint)) continue;
        SyncLid l;
        for (float& t : l.turn) t = -1;
        void* arr = *(bool*)((char*)o + LI.hasLatches) ? RefAt(o, LI.latches) : nullptr;
        l.latches = arr ? (int)il2cpp_array_length(arr) : 0;
        if (l.latches > kLidLatches) continue;
        bool ready = true;  // its Start has run: the latches know how they turn
        for (int i = 0; i < l.latches; i++) {
            Il2CppObject* t = LidLatch(o, i);
            ready &= t && UAlive(RefAt(t, LI.lTr)) && UnitQ(*(Quat*)((char*)t + LI.lOpen)) && UnitQ(*(Quat*)((char*)t + LI.lRest));
        }
        Il2CppObject* body = ready ? SafeInvoke(LI.mBody, in, nullptr, "finding a lid's body") : nullptr;
        if (!UAlive(body)) continue;
        Il2CppObject *jt = CallObj0(H.mCompTransform, joint), *to = CallObj0(LI.mTo, joint);
        if (UAlive(to) && CallObj0(H.mCompTransform, to) == CallObj0(H.mCompTransform, body)) to = joint;  // hung the other way round
        else if (jt != CallObj0(H.mCompTransform, body)) continue;
        Vec3 a = ((Vec3(*)(Il2CppObject*, const MethodInfo*))MethodPtr(LI.mAnchor))(joint, LI.mAnchor);
        if (H.mGetLossyScale) {
            Vec3 s = ((Vec3(*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mGetLossyScale))(jt, H.mGetLossyScale);
            a = {a.x * s.x, a.y * s.y, a.z * s.z};
        }
        const Pose jp = ReadPose(jt), bp = ReadPose(CallObj0(H.mCompTransform, body));
        const Pose at = PoseMul(jp, {a.x, a.y, a.z, 0, 0, 0, 1}), arm = PoseRel(bp, at);
        if (!SaneF(at.px) || !SaneF(at.py) || !SaneF(at.pz)) continue;
        l.at = {at.px, at.py, at.pz}, l.arm = {arm.px, arm.py, arm.pz};
        l.h = il2cpp_gchandle_new(o, false), l.inter = il2cpp_gchandle_new(in, false), l.body = il2cpp_gchandle_new(body, false);
        if (UAlive(to)) l.base = il2cpp_gchandle_new(CallObj0(H.mCompTransform, to), false);
        const Pose hp = PoseRel(LidBase(l), at);
        l.hinge = {hp.px, hp.py, hp.pz};
        l.last = l.agreed = LidRot(l, body);
        for (int i = 0; i < l.latches; i++)
            if (*(bool*)((char*)LidLatch(o, i) + LI.lIsOpen)) l.open |= 1 << i;
        if (void* pts = LI.lootType ? GetComponentsDeep(CallObj0(H.mCompGameObject, o), LI.lootType) : nullptr)
            for (uint32_t i = 0, c = il2cpp_array_length(pts); i < c && i < 8; i++)
                if (Il2CppObject* p = (Il2CppObject*)ArrayAt(pts, i); UAlive(p)) l.loot.push_back(il2cpp_gchandle_new(p, false));
        l.made = BoxLootMade(l);
        g_lids.push_back(l);
        added++, latched += l.latches > 0;
    }
    if (added) LOG("container lids here: %d (%d new, %d of them with latches)", (int)g_lids.size(), added, latched);
}

// A latch the friend undid turns here too, with its sound; the last one frees the lid
static void LidLatchesFrame(SyncLid& l, Il2CppObject* lid, float dt) {
    for (int i = 0; i < l.latches; i++) {
        if (l.turn[i] < 0) continue;
        Il2CppObject *t = LidLatch(lid, i), *tr = t ? RefAt(t, LI.lTr) : nullptr;
        if (!UAlive(tr)) { l.turn[i] = -1; continue; }
        l.turn[i] = fminf(1.f, l.turn[i] + dt / kLatchTurn);
        Quat q = QNlerp(*(Quat*)((char*)t + LI.lRest), *(Quat*)((char*)t + LI.lOpen), l.turn[i]);
        ((void (*)(Il2CppObject*, Quat, const MethodInfo*))MethodPtr(H.mSetLocalRot))(tr, q, H.mSetLocalRot);
        if (l.turn[i] < 1.f) continue;
        l.turn[i] = -1;
        *(bool*)((char*)t + LI.lIsOpen) = true;
        if (!LidFree(l, lid)) continue;
        LidEnable(Held(l.inter), true);
        if (Il2CppObject* b = Held(l.body)) LidStill(b, false);
    }
}
// Turns one lid towards where the friend has it
static void LidFollow(SyncLid& l, float dt, double now) {
    Il2CppObject *lid = Held(l.h), *body = Held(l.body);
    l.ranAt = now;
    if (!lid || !body) return;
    LidLatchesFrame(l, lid, dt);
    if (!l.follows || !LidFree(l, lid)) return;
    if (!l.still) {
        if (HandsOn(Held(l.inter))) { l.follows = false; return; }
        l.shown = LidRot(l, body);
        LidStill(body, true), l.still = true;
    }
    l.shown = QNlerp(l.shown, l.want, 1.f - expf(-dt * 25.f));
    const bool moving = now - l.got < 0.6;
    const bool there = QAngle(l.shown, l.want) < 0.3f;
    if (there && !moving) l.shown = l.want;
    TurnLid(l, body, l.shown);
    l.last = l.agreed = l.shown;
    if (there && !moving) LetLidGo(l);  // at rest: it lies there by itself, as theirs does
}
static Il2CppObject* LidPart(const SyncLid& l, int part) {  // the transform the hand sits on
    if (!part) {
        Il2CppObject* b = Held(l.body);
        return b ? CallObj0(H.mCompTransform, b) : nullptr;
    }
    Il2CppObject *lid = Held(l.h), *t = lid ? LidLatch(lid, part - 1) : nullptr, *tr = t ? RefAt(t, LI.lTr) : nullptr;
    return UAlive(tr) ? tr : nullptr;
}
// Before the friend's body is drawn: the lids they move go on smoothly, and their hand sits on the handle or the latch
static void LidHands(Pose* shown, float dt) {
    if (!LI.ok) return;
    double now = NowSec();
    for (auto& l : g_lids) {
        const bool on = l.hand && now - l.busy < 0.3;
        if ((l.follows || l.mineOpen != l.open) && l.who == g_who) LidFollow(l, dt, now);
        if (l.handOf != g_who) continue;
        if (!on && l.glue <= 0) continue;
        Il2CppObject* tr = LidPart(l, l.part);
        if (!tr) { l.glue = 0; continue; }
        l.glue = on ? fminf(1.f, l.glue + dt / (PieceOn("HANDNEARCLOCK_OFF") ? 0.04f : 0.08f)) : fmaxf(0.f, l.glue - dt / 0.1f);
        if (on) l.side = l.hand;
        if (l.glue <= 0 || l.side < 1 || l.side > 2) continue;
        Pose at = PoseMul(ReadPose(tr), l.rel), &s = shown[l.side];
        float x = at.px - s.px, y = at.py - s.py, z = at.pz - s.pz;
        if (x * x + y * y + z * z < 0.5f * 0.5f) s = GlueHand(l.side - 1, s, tr, l.rel, l.glue);
    }
}
static void LidHandOut(const SyncLid& l, Il2CppObject* by, int part, LidEntry& e) {
    Il2CppObject* tr = LidPart(l, part);
    if (!tr || !by || !UAlive(g_netPlayer)) return;
    for (int h = 0; h < 2; h++) {
        if (HandOf(g_netPlayer, h) != by) continue;
        Pose p = DrawnRel(h, tr);
        e.hand = (uint8_t)(h + 1), e.part = (uint8_t)part;
        e.rel[0] = p.px, e.rel[1] = p.py, e.rel[2] = p.pz;
        e.relRot[0] = Q16(p.qx), e.relRot[1] = Q16(p.qy), e.relRot[2] = Q16(p.qz), e.relRot[3] = Q16(p.qw);
        return;
    }
}
static bool HandNear(const SyncLid& l, Il2CppObject* body) {  // is a hand of yours at the lid (pushing it shut)?
    if (!UAlive(g_netPlayer)) return false;
    Vec3 p = GetPos(CallObj0(H.mCompTransform, body));
    for (int h = 0; h < 2; h++) {
        Pose q = ReadHandPose(g_netPlayer, h, h ? U.mPlayerRight : U.mPlayerLeft);
        if (Dist2({q.px, q.py, q.pz}, p) < 0.7f * 0.7f || Dist2({q.px, q.py, q.pz}, l.at) < 0.7f * 0.7f) return true;
    }
    return false;
}

static void LidFrame(double now, uint32_t level, bool together) {
    if (!LI.tried) ResolveLids();
    if (!LI.ok) return;
    if (level != g_lidLevel) {
        ForgetLids();
        g_lidLevel = level;
        g_lidScanAt = now + 1.5;
    }
    if (SearchDue(now, g_lidScanAt, g_lidScans, 3, g_lidNews, NEW_LIDS) && SearchTurn()) {  // rooms and their containers turn up over the first seconds
        g_lidNews = NewsOf(NEW_LIDS);
        ScanLids();
        g_lidScans++;
        g_lidScanAt = now + (g_lidScans < 4 ? 3.0 : 15.0);
    }
    if (const uint32_t with = SessionsHere(); with != g_lidPeer) {  // their game is new: it knows none of it, so whoever stayed says it
        g_lidPeer = with;
        for (auto& l : g_lids) l.mine |= l.epoch > 0 && !StillThere(l.who, l.word.session), l.mineOpen = l.open;
    }
    static double lastAt = 0;
    const float dt = fminf(0.1f, (float)(now - lastAt));
    lastAt = now;
    if (!g_boxLate.empty()) BoxLateFrame();
    char buf[kNetMaxPlain];
    size_t len = 0;
    auto flush = [&]() {
        if (len > kWordHead && g_havePeer) g_lidOut(buf, len);
        len = 0;
    };
    for (size_t i = 0; i < g_lids.size();) {
        SyncLid& l = g_lids[i];
        Il2CppObject *lid = Held(l.h), *body = Held(l.body), *in = Held(l.inter);
        if (!lid || !body || !in) {  // its room is gone
            FreeLid(l);
            g_lids.erase(g_lids.begin() + (long)i);
            continue;
        }
        i++;
        BoxLootLook(l, now);
        const bool busy = together && l.hand && now - l.busy < 0.3;
        if (now - l.ranAt > 0.05 && (l.follows || l.open != l.mineOpen)) LidFollow(l, dt, now);
        if (l.follows && (!together || now - l.got > 5.0)) LetLidGo(l);
        // latches: a hand on one undoes it, the game's own way
        Il2CppObject* by = nullptr;
        int part = 0;
        for (int k = 0; k < l.latches; k++) {
            Il2CppObject* t = LidLatch(lid, k);
            Il2CppObject* first = nullptr;
            const bool holds = t && HandsOn(RefAt(t, LI.lInter), &first) > 0;
            if (holds) by = first, part = k + 1;
            if (!t || (l.open & 1 << k) || !(holds || *(bool*)((char*)t + LI.lIsOpen))) continue;
            l.open |= 1 << k, l.mineOpen |= 1 << k;
            l.sent = -1e9;
            static int logs = 0;
            if (LogMore(logs, 40)) LOG("lids: you undid latch %d of %d at (%.1f, %.1f, %.1f)", k + 1, l.latches, l.at.x, l.at.y, l.at.z);
        }
        // the lid
        Il2CppObject* on = nullptr;
        bool held = HandsOn(in, &on) > 0;
        const bool theirs = busy && !l.part;
        BlockLid(l, theirs && !(held && MineBefore(l.handOf)));
        if (theirs && held && !MineBefore(l.handOf) && NA.mForceDrop && now - l.dropped > 0.3) {
            l.dropped = now;
            SafeInvoke(NA.mForceDrop, in, nullptr, "letting go of a lid");
            LOG("lids: you and your friend took hold of the lid at (%.1f, %.1f, %.1f) at once: the host keeps it", l.at.x, l.at.y, l.at.z);
            held = HandsOn(in, &on) > 0;
        }
        const Quat rot = LidRot(l, body);
        const bool turned = QAngle(rot, l.last) > 0.25f;  // since a frame ago
        l.last = rot;
        if (turned) l.movedAt = now;
        bool take = held && !(theirs && !MineBefore(l.handOf));
        if (!l.mine && !take && !l.follows && now - l.nearAt > 0.1) {  // pushed with a hand, not held
            l.nearAt = now;
            take = QAngle(rot, l.agreed) > 8.f && now - l.movedAt < 0.2 && now - l.got > 1.0 && HandNear(l, body);
        }
        if (take && !l.mine) {
            l.mine = true, l.epoch++;
            LetLidGo(l);
            static int logs = 0;
            if (LogMore(logs, 40)) LOG("lids: you moved the lid at (%.1f, %.1f, %.1f): your friend sees it", l.at.x, l.at.y, l.at.z);
        }
        if (held) l.heldAt = now, by = on, part = 0;
        if (!together || !(l.mine || l.mineOpen)) continue;
        const bool moving = l.mine && (held || now - l.movedAt < 0.3), hand = by != nullptr;
        const bool fresh = now - fmax(l.heldAt, l.movedAt) < 1.0;  // just at rest: said a few more times
        if (now - l.sent < (moving || hand ? 0.03 : fresh ? 0.15 : 1.0)) continue;
        l.sent = now;
        LidEntry e = {};
        e.at[0] = l.at.x, e.at[1] = l.at.y, e.at[2] = l.at.z;
        e.epoch = l.epoch, e.open = l.open;
        e.flags = (uint8_t)((l.mine ? LF_ROT : 0) | (moving ? LF_MOVES : 0));
        e.rot[0] = Q16(rot.x), e.rot[1] = Q16(rot.y), e.rot[2] = Q16(rot.z), e.rot[3] = Q16(rot.w);
        if (hand) LidHandOut(l, by, part, e);
        if (len + sizeof(e) > sizeof(buf)) flush();
        if (!len) len = PutWordHead(buf, kLidMagic, g_lidLevel);
        memcpy(buf + len, &e, sizeof(e));
        len += sizeof(e);
    }
    flush();
}

static bool UnQ16(const int16_t* r, Quat* q) {
    *q = {r[0] / 32767.f, r[1] / 32767.f, r[2] / 32767.f, r[3] / 32767.f};
    float n = sqrtf(q->x * q->x + q->y * q->y + q->z * q->z + q->w * q->w);
    if (n < 0.5f) return false;
    *q = {q->x / n, q->y / n, q->z / n, q->w / n};
    return true;
}
static void HearLid(SyncLid& l, const LidEntry& e, double now) {
    Il2CppObject *lid = Held(l.h), *body = Held(l.body);
    if (!lid || !body) return;
    for (int k = 0; k < l.latches; k++) {  // latches they undid
        Il2CppObject* t = e.open & ~l.open & 1 << k ? LidLatch(lid, k) : nullptr;
        if (!t || *(bool*)((char*)t + LI.lIsOpen)) continue;
        l.open |= 1 << k, l.turn[k] = 0;
        LidEnable(RefAt(t, LI.lInter), false);  // nobody can grab it any more, as the game does
        if (LI.sound) PlayEventAt(RefAt(t, LI.lTr), (const uint8_t*)lid + LI.sound, "a latch your friend undid");
        static int logs = 0;
        if (LogMore(logs, 40)) LOG("lids: your friend undid latch %d of %d at (%.1f, %.1f, %.1f): here too", k + 1, l.latches, l.at.x, l.at.y, l.at.z);
    }
    Quat rel;
    if (e.hand >= 1 && e.hand <= 2 && e.part <= l.latches && SaneF(e.rel[0]) && SaneF(e.rel[1]) && SaneF(e.rel[2]) && UnQ16(e.relRot, &rel)) {
        Pose p = {e.rel[0], e.rel[1], e.rel[2], rel.x, rel.y, rel.z, rel.w};
        if (l.hand && l.handOf != g_who && now - l.busy < 0.3 && !TheirsBefore(l.handOf)) return;  // two of them at once: the first one's hand
        l.rel = l.handOf == g_who && l.hand == e.hand && l.part == e.part && now - l.busy < 0.3 ? Lerp(l.rel, p, 0.3f) : p;
        l.hand = e.hand, l.part = e.part, l.busy = now;
        l.handOf = g_who;
    } else if (l.handOf == g_who) l.hand = 0;
    if (!(e.flags & LF_ROT)) return;
    const bool newer = (int16_t)(e.epoch - l.epoch) > 0;
    if (!newer && (e.epoch != l.epoch || (l.mine ? MineCounts() : !TheirsBefore(l.who)))) return;  // older; or both at once: the host's counts
    if (newer && MineCounts() && HandsOn(Held(l.inter))) {  // your hand has it now: it stays yours
        l.epoch = e.epoch + 1, l.mine = true;
        return;
    }
    Quat want;
    if (!UnQ16(e.rot, &want)) return;
    if (l.mine || newer) {
        static int logs = 0;
        if (LogMore(logs, 40)) LOG("lids: your friend moves the lid at (%.1f, %.1f, %.1f): it moves here too", l.at.x, l.at.y, l.at.z);
    }
    const bool moves = e.flags & LF_MOVES;
    if (newer || moves) l.tries = 0;
    l.epoch = e.epoch, l.mine = false, l.who = g_who, l.want = want;
    if (moves) l.got = now, l.follows = true;
    else if (l.follows) l.got = fmin(l.got, now - 0.7);  // at rest there: there, then let go
    else if (QAngle(LidRot(l, body), want) > kLidFar && l.tries < 3) {  // ours lies otherwise (missed, moved here)
        l.tries++, l.follows = true;
        l.got = now - 0.7;
        static int logs = 0;
        if (LogMore(logs, 40)) LOG("lids: the lid at (%.1f, %.1f, %.1f) was %.0f degrees off your friend's: put right", l.at.x, l.at.y, l.at.z, QAngle(LidRot(l, body), want));
    }
}
static void OnLidPacket(const char* buf, size_t n) {
    uint32_t session, level, at;
    if (n < kWordHead || !LI.ok) return;
    memcpy(&session, buf + 4, 4);
    memcpy(&level, buf + 8, 4);
    memcpy(&at, buf + 12, 4);
    if (!E.peerSession || session != E.peerSession || level != g_lidLevel) return;
    double now = NowSec();
    for (size_t o = kWordHead; o + sizeof(LidEntry) <= n; o += sizeof(LidEntry)) {
        LidEntry e;
        memcpy(&e, buf + o, sizeof(e));
        if (!SaneF(e.at[0]) || !SaneF(e.at[1]) || !SaneF(e.at[2])) continue;
        SyncLid* best = nullptr;
        float bd = 0.25f * 0.25f;
        for (auto& l : g_lids) {
            float d = Dist2(l.at, {e.at[0], e.at[1], e.at[2]});
            if (d < bd) bd = d, best = &l;
        }
        if (best && !LateWord(best->word, session, at, "a lid")) HearLid(*best, e, now);
    }
}
