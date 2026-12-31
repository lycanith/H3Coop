// ==== what a hand holds, as a force in both games ====
// What the friend held was held still here and put from place to place
// The owner says, 30 times a second, where their hand wants it

static struct {
    bool tried = false, ok = false;
    const MethodInfo *mMass = nullptr, *mSetMass = nullptr, *mCom = nullptr, *mSetCom = nullptr, *mResetCom = nullptr, *mOwnCom = nullptr, *mGrav = nullptr, *mSetGrav = nullptr,
                     *mInter = nullptr, *mSetInter = nullptr, *mEnabled = nullptr, *mSetEnabled = nullptr;
    Il2CppObject* meleeType = nullptr;
    size_t offBuf = 0, offTurnBuf = 0, offPtr = 0, offWalk = 0, offResp = 0;
} HF;
static bool HeldForceOn() {
    static int off = -1;
    if (off < 0 || TEST_SWITCH("HELD_TEST")) off = TEST_SWITCH("HELDFORCE_OFF");
    return !off && g_cfg.heldForce && TrackOn();
}
// Problem 4 (0.46): the hand drawn on what it holds was 5 times as uneven as on its own track
static bool HandEvenOn() {
    static int off = -1;
    if (off < 0 || TEST_SWITCH("HELD_TEST")) off = TEST_SWITCH("HANDEVEN_OFF");
    return !off;
}
static bool CarryOn() {
    static int off = -1;
    if (off < 0 || TEST_SWITCH("HELD_TEST")) off = TEST_SWITCH("CARRY_OFF");
    return !off && g_cfg.heldForce;
}
static void ResolveHeld() {
    if (HF.tried) return;
    HF.tried = true;
    if (Il2CppClass* R = H.Rigidbody) {
        HF.mMass = FindMethod(R, "get_mass", 0), HF.mSetMass = FindMethod(R, "set_mass", 1);
        HF.mCom = FindMethod(R, "get_centerOfMass", 0), HF.mSetCom = FindMethod(R, "set_centerOfMass", 1), HF.mResetCom = FindMethod(R, "ResetCenterOfMass", 0);
        if (Il2CppClass* V = FindClass("Footlong", "VirtualRigidbody")) HF.mOwnCom = FindMethod(V, "ResetCenterOfMass", 1);
        HF.mGrav = FindMethod(R, "get_useGravity", 0), HF.mSetGrav = FindMethod(R, "set_useGravity", 1);
        HF.mInter = FindMethod(R, "get_interpolation", 0), HF.mSetInter = FindMethod(R, "set_interpolation", 1);
    }
    if (Il2CppClass* T = FindClass("Footlong", "Throwable")) {
        HF.offBuf = FieldOff(T, "velocityBuffer"), HF.offTurnBuf = FieldOff(T, "angularVelocityBuffer"), HF.offPtr = FieldOff(T, "velocityBufferPointer");
        HF.offWalk = FieldOff(T, "appliedCharacterVelocity"), HF.offResp = FieldOff(T, "responsiveness");
    }
    if (Il2CppClass* Melee = FindClass("Footlong", "MeleeWeapon")) HF.meleeType = TypeObj(Melee);
    if (Il2CppClass* B = FindClass("UnityEngine", "Behaviour")) HF.mEnabled = FindMethod(B, "get_enabled", 0), HF.mSetEnabled = FindMethod(B, "set_enabled", 1);
    HF.ok = NA.ok && NA.throwableType && H.mRbGetLin && H.mRbGetAng && H.mRbLinVel && H.mRbAngVel && HF.mMass && HF.mSetMass && HF.mCom && HF.mSetCom && HF.mResetCom && HF.mGrav &&
            HF.mSetGrav && HF.mInter && HF.mSetInter && HF.offBuf && HF.offTurnBuf && HF.offPtr && HF.offWalk && HF.offResp && HF.meleeType && HF.mEnabled && HF.mSetEnabled;
    // called straight, not through the game's invoke: there must be code
    if (HF.ok) for (const MethodInfo* m : {H.mRbGetLin, H.mRbGetAng, H.mRbLinVel, H.mRbAngVel, HF.mMass, HF.mSetMass, HF.mCom, HF.mSetCom, HF.mGrav, HF.mSetGrav, HF.mInter, HF.mSetInter, HF.mEnabled, HF.mSetEnabled}) HF.ok &= MethodPtr(m) != nullptr;
    LOG("what your friend holds is a loose thing pulled by their hand: %s (120, 122)", !HF.ok ? "something missing, held still as before" : HeldForceOn() ? "available" : "switched off, held still as before");
}
static Vec3 HeldPos(const Pose& p) { return {p.px, p.py, p.pz}; }
static void RbSetFloat(const MethodInfo* m, Il2CppObject* rb, float v) { ((void (*)(Il2CppObject*, float, const MethodInfo*))MethodPtr(m))(rb, v, m); }
static void RbSetInt(const MethodInfo* m, Il2CppObject* rb, int v) { ((void (*)(Il2CppObject*, int, const MethodInfo*))MethodPtr(m))(rb, v, m); }
static int RbInt(const MethodInfo* m, Il2CppObject* rb) { return ((int (*)(Il2CppObject*, const MethodInfo*))MethodPtr(m))(rb, m); }
static void SetOn(const MethodInfo* m, Il2CppObject* o, bool on) { ((void (*)(Il2CppObject*, bool, const MethodInfo*))MethodPtr(m))(o, on, m); }

#pragma pack(push, 1)
struct HeldSay {        // one of the places
    uint32_t t;         // 1e-4 s, as StatePacket.at
    float want[3];
    int16_t turn[4];
    int16_t off[3], offTurn[3];  // where it really is, from there: 0.1 mm, and 1/10000 rad
    int16_t hand[3];             // ...and the owner's leading hand, from there, 0.1 mm; 32767: not told
};
struct HeldPacket {
    char magic[4];
    uint32_t session, level, id, epoch;
    uint8_t count, hands;        // bit 0 left, bit 1 right
    int16_t walk[3];             // cm/s
    float resp, step, mass, grip[3];
    uint32_t seen;               // ...from where that hand was at this moment of YOUR clock, for the newest place below
    float hand[2][3];            // where the hands are on it (as wanted)
    int16_t handTurn[2][4];
    HeldSay say[kHeldSaid];      // as many as `count` says; with 128 in it, after them: how much of each is recoil, 0.1 mm and 1/10000 rad
    int16_t kick[kHeldSaid][6];
};
#pragma pack(pop)
static_assert(sizeof(HeldPacket) <= 512, "it goes 30 times a second");
static const char kHeldMagic[4] = {'H', '3', 'T', '1'};

// ==== two players on one thing (shareforce.inc) ====
static Pose ShareTheirs(uint32_t id, Pose t, Vec3 m, float aim, uint8_t steers, double seen, bool from = false, bool before = false);
static struct { Vec3 at = {}; bool ok = false; } g_shareHand;  // ...for ShareTheirs: the owner's hand at that moment (HeldAt::hand)
static bool AheadCalmOn() { static const bool off = TEST_SWITCH("AHEADCALM_OFF"); return !off; }
static float ShareQuiet(uint32_t id, double at);
static float g_shareCalm = 1;  // ShareCalmStep, for ShareMine
static void ShareMine(uint32_t id, const Pose& t, const Pose& rel, Vec3 m, bool both, float resp, Il2CppObject* rb, double at, float step);
static void ShareOutStep(double at, float step);
static void ShareOutFrame(double now, float dt);
static void ResolveShare();
static uint8_t PuppetSteers(uint32_t gun, uint32_t* seen);  // puppet.inc
static uint8_t PuppetLed(uint32_t gun);
static bool PuppetFrom(uint32_t gun);
static Pose PartnerHandPose(int hand);                      // partner.inc
struct HeldOut;
static void KickFind(HeldOut& o, Il2CppObject* go);         // rackkick.inc
static void KickTold(HeldOut& o, HeldAt& a);

// ==== what you hold: told to the friend ====

struct HeldOut {
    uint32_t id = 0, epoch = 0;
    Pin in, thr, rb, tr, recoil; // the Interactable in the hand, its Throwable, body and the transform the game moves
    uint8_t hands = 0;
    Pose rel = {};               // the item in that transform's space
    float resp = 1, mass = 1;
    Vec3 grip = {}, walk = {};
    Pose handAt[2] = {}, handNow[2] = {};
    Pose drawn = {};             // the thing as it was drawn in the last picture
    uint8_t handSeen = 0;        // handAt was measured that way (bits)
    bool drawnHave = false, stock = false;
    bool have = false;           // `was` is of the last step
    Pose was = {};
    std::vector<HeldAt> said;    // newest last, a 60th of a second apart
    HeldAt last = {};
    double sent = 0;
    Vec3 mainAt = {}, leadThen = {}, leadNow = {};  // where its main grip was wanted in the last step, and the hand that wanted it there
    double mainSince = 0;
    ShareCalm calm;
    // 120: how it followed your hand, for one line when you let go
    struct { std::string name; double since = 0; int steps = 0, helped = 0; float far = 0, most = 0, turn = 0, mostTurn = 0, least = 9; } felt;
};
static HeldOut g_heldOut[2];     // by the hand that leads
static void HeldFelt(const HeldOut& o) {
    const auto& f = o.felt;
    static int logs = 0;
    if (f.steps < 100 || NowSec() - f.since < 4.0 || !LogMore(logs, 60)) return;
    LOG("held: your %s for %.0f s: behind your hand by %.1f mm and %.1f degrees on average, %.0f mm and %.0f degrees at most; answers %.2f at the least, weighs %.2f; your friend's hand steered it %d %% of that (120)",
        f.name.c_str(), NowSec() - f.since, f.far / f.steps * 1000, f.turn / f.steps, f.most * 1000, f.mostTurn, f.least, o.mass, f.helped * 100 / f.steps);
}
static double FrameClock(double at) {  // the game's time of a step, on the clock the packets are stamped with
    float scale = g_time.mScale && MethodPtr(g_time.mScale) ? CallF(g_time.mScale) : 1.f;
    double d = scale > 0.01f ? (at - g_time.frameAt) / scale : 0;
    return g_time.frames + (d < -0.05 ? -0.05 : d > 0.1 ? 0.1 : d);
}
// The main grip of what you hold, where your hand wants it now (PullOnto)
static bool PullHandOn() { return PieceOn("PULLHAND_OFF"); }
static bool HeldMainOk(const HeldOut& o) { return o.have && o.mainSince > 0 && NowSec() - o.mainSince > 0.7; }
static bool HeldMainNow(uint32_t id, Vec3* at) {
    for (int h = 0; h < 2; h++) {
        const HeldOut& o = g_heldOut[h];
        if (!id || o.id != id || !HeldMainOk(o)) continue;
        const Vec3 d = HrAdd(HeldPos(PartnerHandPose(h)), o.leadThen, -1.f);
        if (!(HrLen(d) < 0.5f)) return false;  // you went somewhere else at once
        return *at = PullHandOn() ? HeldPos(PartnerHandPose(h)) : HrAdd(o.mainAt, d), true;
    }
    return false;
}
static void HeldOutStep(HeldOut& o, double at, float step) {  // before the game pulls: what came of the last pull
    if (!o.id || !UAlive(o.thr) || !UAlive(o.rb) || !UAlive(o.tr)) return;
    char* thr = (char*)(Il2CppObject*)o.thr;
    Pose is = ReadPose(o.tr);
    Il2CppObject *vb = RefAt(o.thr, HF.offBuf), *wb = RefAt(o.thr, HF.offTurnBuf);
    uint32_t p = *(uint32_t*)(thr + HF.offPtr);
    o.resp = *(float*)(thr + HF.offResp);
    if (!(o.resp > 0.05f && o.resp <= 4.f)) o.resp = 1;
    if (o.have && vb && wb && p < il2cpp_array_length(vb) && p < il2cpp_array_length(wb)) {
        Vec3 v = ((Vec3*)((char*)vb + 0x20))[p], w = ((Vec3*)((char*)wb + 0x20))[p], walk = *(Vec3*)(thr + HF.offWalk);
        Pose want = HeldWant(o.was, v, w, walk, step, o.resp);
        if (!SanePose(&want) || HrLen({want.px - o.was.px, want.py - o.was.py, want.pz - o.was.pz}) > 5.f) want = is;
        HeldAt a = {FrameClock(at), PoseMul(want, o.rel), PoseMul(is, o.rel), walk, false};
        a.hand = o.leadNow, a.handHave = PullHandOn();  // the hand this pull was for
        KickTold(o, a);
        o.last = a, o.walk = walk;
        uint32_t seen = 0;
        const float far = HrLen({want.px - is.px, want.py - is.py, want.pz - is.pz}), turn = HrLen(HrTurn(is, want)) * 57.29578f;
        auto& f = o.felt;
        f.steps++, f.helped += PuppetSteers(o.id, &seen) != 0, f.far += far, f.turn += turn, f.most = fmaxf(f.most, far), f.mostTurn = fmaxf(f.mostTurn, turn), f.least = fminf(f.least, o.resp);
        for (int h = 0; h < 2; h++) if ((o.hands >> h & 1) && !(HandEvenOn() && (o.handSeen >> h & 1))) o.handAt[h] = PoseRel(a.want, o.handNow[h]);
        if (o.said.empty() || a.t - o.said.back().t > 0.0155 || a.t < o.said.back().t) {
            if (o.said.size() >= kHeldSaid - 1) o.said.erase(o.said.begin());
            o.said.push_back(a);
        }
        const int lead = (int)(&o - g_heldOut);
        o.mainAt = HrAt(a.want, HeldPos(o.handAt[lead])), o.leadThen = o.leadNow;
        if (!(o.mainSince > 0)) o.mainSince = NowSec();
        const float calm = PieceOn("SHARECALM_OFF") ? ShareCalmStep(o.calm, HrAdd(HeldPos(a.is), QRot({a.is.qx, a.is.qy, a.is.qz, a.is.qw}, {0, 0, 0.3f}), 1.f), step) : 1;
        g_shareCalm = calm;
        ShareMine(o.id, a.want, o.rel, HeldPos(o.handAt[lead]), o.hands == 3, o.resp, o.rb, at, step);
    }
    for (int h = 0; h < 2; h++) if (o.hands >> h & 1) o.handNow[h] = ReadHandPose(g_netPlayer, h, h ? U.mPlayerRight : U.mPlayerLeft);
    o.leadNow = HeldPos(PartnerHandPose((int)(&o - g_heldOut)));
    o.was = is, o.have = true;
}
static size_t HeldFill(const HeldOut& o, HeldPacket& p) {  // for g_who, if a hand of theirs steers it
    p = {};
    memcpy(p.magic, kHeldMagic, 4);
    p.session = g_mySession, p.level = g_netLevel, p.id = o.id, p.epoch = o.epoch, p.hands = o.hands;
    uint32_t seen = 0;
    p.hands |= PuppetSteers(o.id, &seen) << 2 | PuppetLed(o.id) << 4 | (PuppetFrom(o.id) ? 64 : 0) | (o.stock ? 128 : 0), p.seen = seen;
    const float w[3] = {o.walk.x, o.walk.y, o.walk.z};
    for (int i = 0; i < 3; i++) p.walk[i] = (int16_t)(fmaxf(-300, fminf(300, w[i])) * 100);
    p.resp = o.resp, p.step = g_time.step, p.mass = o.mass, p.grip[0] = o.grip.x, p.grip[1] = o.grip.y, p.grip[2] = o.grip.z;
    for (int h = 0; h < 2; h++) {
        const Pose& q = o.handAt[h];
        p.hand[h][0] = q.px, p.hand[h][1] = q.py, p.hand[h][2] = q.pz;
        p.handTurn[h][0] = Q16(q.qx), p.handTurn[h][1] = Q16(q.qy), p.handTurn[h][2] = Q16(q.qz), p.handTurn[h][3] = Q16(q.qw);
    }
    int16_t kick[kHeldSaid][6];
    bool kicks = false;
    auto add = [&](const HeldAt& a) {
        const Vec3 c[2] = {a.kick, a.kickTurn};
        for (int i = 0; i < 6; i++) kick[p.count][i] = (int16_t)fmaxf(-32000.f, fminf(32000.f, (&c[i / 3].x)[i % 3] * 1e4f)), kicks |= abs(kick[p.count][i]) > (i < 3 ? 3 : 20);  // less than that is their arm's own trembling
        HeldSay& s = p.say[p.count++];
        auto small = [](float v) { return (int16_t)fmaxf(-32000.f, fminf(32000.f, v * 1e4f)); };
        s.t = (uint32_t)(int64_t)(a.t * 1e4);
        s.want[0] = a.want.px, s.want[1] = a.want.py, s.want[2] = a.want.pz;
        s.turn[0] = Q16(a.want.qx), s.turn[1] = Q16(a.want.qy), s.turn[2] = Q16(a.want.qz), s.turn[3] = Q16(a.want.qw);
        s.off[0] = small(a.is.px - a.want.px), s.off[1] = small(a.is.py - a.want.py), s.off[2] = small(a.is.pz - a.want.pz);
        Vec3 t = HrTurn(a.want, a.is);
        s.offTurn[0] = small(t.x), s.offTurn[1] = small(t.y), s.offTurn[2] = small(t.z);
        const Vec3 hand = HrAdd(a.hand, HeldPos(a.want), -1.f);
        s.hand[0] = s.hand[1] = s.hand[2] = 32767;
        if (a.handHave && HrLen(hand) < 3) s.hand[0] = small(hand.x), s.hand[1] = small(hand.y), s.hand[2] = small(hand.z);
    };
    for (auto& a : o.said) add(a);
    if (o.last.t > o.said.back().t) add(o.last);
    size_t n = offsetof(HeldPacket, say) + p.count * sizeof(HeldSay);
    if (!kicks) return n;
    memcpy((char*)&p + n, kick, p.count * sizeof(kick[0])), n += p.count * sizeof(kick[0]), p.count |= 128;
    return n;
}
static void HeldOutFrame(double now, float dt) {
    for (int h = 0; h < 2; h++) {
        HeldOut& o = g_heldOut[h];
        NetItem* n = nullptr;
        Il2CppObject* lead = UAlive(g_held[h].vrb) ? KeyVrb(g_held[h].vrb) : nullptr;
        for (auto& x : g_net) if (x.mine && x.heldLocal && x.heldHand == h && !x.lookalike && UAlive(x.key) && !HostOf(x)) { if (!n || x.key == lead) n = &x; if (x.key == lead) break; }
        Il2CppObject *ih = n && g_netPlayer ? HandOf(g_netPlayer, h) : nullptr, *in = UAlive(ih) ? RefAt(ih, IT.offHoldInteractable) : nullptr;
        if (n && (BunchOf(n->key) || !UAlive(in))) n = nullptr;
        if (!n) { if (o.id) HeldFelt(o), o = HeldOut(); continue; }
        Il2CppObject *rb = VrbBody(n->key), *tr = KeyTransform(n->key);
        if (o.id != n->id || !(o.in == in) || !(o.rb == rb) || !(o.tr == tr)) {
            if (o.id && o.id != n->id) HeldFelt(o);
            o = HeldOut();
            Il2CppObject *go = CallObj0(H.mCompGameObject, in), *thr = UAlive(go) ? GetComponent(go, NA.throwableType) : nullptr;
            if (!UAlive(thr) || !UAlive(rb) || !UAlive(tr)) continue;
            o.id = n->id, o.in = in, o.thr = thr, o.rb = rb, o.tr = tr;
            o.felt.name = NN(*n), o.felt.since = NowSec();
            KickFind(o, go);
        }
        o.epoch = n->epoch, o.hands = (uint8_t)(1 << h);
        if (UAlive(g_held[1 - h].vrb) && KeyVrb(g_held[1 - h].vrb) == KeyVrb(n->key)) o.hands = 3;
        o.rel = PoseRel(ReadPose(tr), GoPose(KeyGo(n->key)));
        // Your glove still stands where the last picture put it, on the thing as it was drawn then: the two are of one moment
        for (int g = 0; g < 2; g++) {
            if (!(o.hands >> g & 1)) { o.handSeen &= ~(1 << g); continue; }
            Pose t, glove;  // at the end of the last picture: latehand.inc; else worked out
            const bool both = DrawnBoth(g, GoTr(KeyGo(n->key)), &t, &glove);
            if (!both && !o.drawnHave) continue;
            if (!both) t = o.drawn, glove = ReadHandPose(g_netPlayer, g, g ? U.mPlayerRight : U.mPlayerLeft);
            Pose at = PoseRel(t, glove);
            if (SanePose(&at)) o.handAt[g] = at, o.handSeen |= 1 << g;
        }
        o.drawn = GoPose(KeyGo(n->key)), o.drawnHave = true;
        o.mass = RbFloat(HF.mMass, rb);
        Vec3 c = RbVec(HF.mCom, rb);  // the game put it at the grip
        o.grip = HeldPos(PoseRel(o.rel, {c.x, c.y, c.z, 0, 0, 0, 1}));
        if (o.said.empty() || !g_mySession || !TellDue(now, dt, o.sent)) continue;
        HeldPacket p;
        if (AnyFriend([&] { uint32_t seen; return PuppetSteers(o.id, &seen) || PuppetLed(o.id) || PuppetFrom(o.id); })) {
            EachFriend([&] {
                To to(g_who);
                const size_t size = HeldFill(o, p);
                NetSend(&p, size);
            });
        } else {
            const size_t size = HeldFill(o, p);
            NetSend(&p, size);
        }
    }
}

// ==== what they hold: pulled here ====

struct HeldIn {
    uint32_t id = 0, epoch = 0;
    double heard = -1e9;
    HeldTrack track;
    HeldBody body;
    uint8_t hands = 0, lead = 0;   // lead: the hand that carries it
    uint8_t steers = 0;            // your hands that are real ones there and steer it (bit 0 left, 1 right; 2, 3: led by the main hand)...
    bool from = false;             // ...told from the main grip
    double seenOff = -1e9;
    double seen = 0, seenOf = 0;   // ...where they were at `seen` (your clock) made what's wanted at `seenOf` (theirs)
    Pose hand[2] = {};
    HandRing ring[2];              // the same, the last few
    double goneAt = -1e9;          // its copy went away while it was loose, to be made anew
    Vec3 goneV = {}, goneW = {};
    float resp = 1, step = 0.011f, mass = 1;
    Vec3 grip = {};
    // while it's loose here
    bool free = false;
    Pin rb, tr;
    Pose rel = {};                 // the body, in the item's space
    float hadMass = 1;
    Vec3 middle = {};              // its own, in the body's space; and how hard it is to turn by weight (rackkick.inc)
    float turns = 0.005f;
    bool stock = false;
    int hadInter = 0;
    bool hadGrav = true;
    Vec3 v = {}, w = {};           // as it was last pulled: goes over to another body (HeldRebody)
    std::vector<GcHandle> blades;  // switched off meanwhile
    double since = 0;
    float worst = 0, turned = 0, off = 0;   // m off where theirs is, rad turned away from it (for the log)
    Pose seat = {}, seatWas = {};  // where it belongs after the last step, whatever shoved it here, and after the one before (HeldSeat)
    double seatAt = -1e9;
    Pose now = {}, drawn = {};     // the thing in this frame; as the last picture showed it (DrawnThen)
    uint32_t seenFrame = 0, drawnFrame = 0;
    int puts = 0;
    float near = 1;                // is something of yours near it (HeldTheirs)
    HeldFling fling;
};
static PerFriend<HeldIn[4]> g_heldInOf;
#define g_heldIn g_heldInOf[g_who]  // two hands, and what comes next
static void KickWeigh(HeldIn& k, Il2CppObject* rb);  // rackkick.inc
static void KickHeld(HeldIn& k, HeldAt& want, HeldAt& then, double at, float step);
static bool HeldAloneOn() { static const bool off = TEST_SWITCH("HELDALONE_OFF"); return !off; }
static bool HeldFlungNow(const NetItem& n);
static HeldIn* HeldOf(uint32_t id) {  // whoever has it
    for (int s = 0; id && s < kMaxPlayers; s++) for (auto& k : g_heldInOf[s]) if (k.id == id) return &k;
    return nullptr;
}
static Pose HandOn(const HeldIn& k, int h, double t) {  // where the hand is on it, at a moment of their clock
    return HandEvenOn() && k.ring[h].n && t > 0 ? RingLook(k.ring[h], t) : k.hand[h];
}
// 0.48, "hands were pretty stuttery for all of these"
static bool PartEvenOn() {
    static int off = -1;
    if (off < 0 || TEST_SWITCH("HELD_TEST")) off = TEST_SWITCH("PARTEVEN_OFF");
    return !off;
}
static Pose DrawnThen(uint32_t gun, const Pose& part) {
    HeldIn* k = PartEvenOn() ? HeldOf(gun) : nullptr;
    NetItem* n = k && k->drawnFrame == g_netFrameNo ? NetById(gun) : nullptr;
    return n && UAlive(n->key) ? PoseMul(k->drawn, PoseRel(GoPose(KeyGo(n->key)), part)) : part;
}
static Pose DrawnOnGun(uint32_t gun, Il2CppObject* part, int h) {  // your hand on a part of their gun
    Pose t, g;
    if (!DrawnBoth(h, part, &t, &g)) t = DrawnThen(gun, ReadPose(part)), g = ReadHandPose(g_netPlayer, h, h ? U.mPlayerRight : U.mPlayerLeft);
    return PoseRel(t, g);
}
static void HeldSeen(HeldIn& k, const Pose& now) {  // once a frame, before the copies are placed
    // a loose body is where this picture will show it, one that's held still where the last one did
    if (!k.free || k.seenFrame + 1 == g_netFrameNo) k.drawn = k.free ? k.now : now, k.drawnFrame = g_netFrameNo;
    k.now = now, k.seenFrame = g_netFrameNo;
}
// What was told of the friend's gun and turned down here, by reason
struct HeldNoT { int size = 0, place = 0, numbers = 0, unknown = 0, mine = 0, old = 0, full = 0; };
static PerFriend<HeldNoT> g_heldNoOf;
#define g_heldNo g_heldNoOf[g_who]
static bool HeldIsFree(const NetItem& n) { HeldIn* k = HeldOf(n.id); return k && k->free; }
static void OnHeldPacket(const char* buf, size_t n) {
    HeldPacket p;
    if (n < offsetof(HeldPacket, say) || n > sizeof(p)) return;
    memcpy(&p, buf, n);
    const bool kicks = p.count & 128;
    p.count &= 127;
    if (!HF.ok || p.count < 1 || p.count > kHeldSaid || n != offsetof(HeldPacket, say) + p.count * (sizeof(HeldSay) + (kicks ? sizeof(p.kick[0]) : 0))) return void(g_heldNo.size++);
    if (!E.peerSession || p.session != E.peerSession || p.level != g_netLevel || !g_haveRemote) return void(g_heldNo.place++);
    if (!(p.resp > 0.05f && p.resp <= 4.f) || !(p.step > 0.003f && p.step < 0.1f) || !(p.mass > 0.001f && p.mass < 1000.f)) return void(g_heldNo.numbers++);
    for (float g : p.grip) if (!(fabsf(g) < 5.f)) return void(g_heldNo.numbers++);
    NetItem* it = NetById(p.id);
    if (!it) return void(g_heldNo.unknown++);
    if (it->mine) return void(g_heldNo.mine++);
    if (p.epoch < it->epoch) return void(g_heldNo.old++);
    HeldAt a[kHeldSaid];
    for (int i = 0; i < p.count; i++) {
        const HeldSay& s = p.say[i];
        Pose w = {s.want[0], s.want[1], s.want[2], FromQ16(s.turn[0]), FromQ16(s.turn[1]), FromQ16(s.turn[2]), FromQ16(s.turn[3])};
        if (!SanePose(&w)) return;
        Pose is = {w.px + s.off[0] * 1e-4f, w.py + s.off[1] * 1e-4f, w.pz + s.off[2] * 1e-4f, w.qx, w.qy, w.qz, w.qw};
        HrTurnBy(is, {s.offTurn[0] * 1e-4f, s.offTurn[1] * 1e-4f, s.offTurn[2] * 1e-4f});
        a[i] = {g_trackBase + (int32_t)(s.t - g_trackWas) * 1e-4, w, is, {p.walk[0] * 0.01f, p.walk[1] * 0.01f, p.walk[2] * 0.01f}, false};
        a[i].handHave = s.hand[0] != 32767, a[i].hand = {w.px + s.hand[0] * 1e-4f, w.py + s.hand[1] * 1e-4f, w.pz + s.hand[2] * 1e-4f};
        if (!kicks) continue;
        int16_t c[6];
        memcpy(c, buf + offsetof(HeldPacket, say) + p.count * sizeof(HeldSay) + i * sizeof(c), sizeof(c));
        a[i].kick = {c[0] * 1e-4f, c[1] * 1e-4f, c[2] * 1e-4f}, a[i].kickTurn = {c[3] * 1e-4f, c[4] * 1e-4f, c[5] * 1e-4f};
    }
    HeldIn* k = HeldOf(p.id);
    if (!k) {
        for (auto& x : g_heldIn) if (!x.free && (!k || x.heard < k->heard)) k = &x;
        if (!k) return void(g_heldNo.full++);
        *k = HeldIn(), k->id = p.id;
    }
    for (int h = 0; h < 2; h++) if (!(k->hands >> h & 1)) k->ring[h].n = 0;  // a hand that's new on it
    k->epoch = p.epoch, k->heard = NowSec(), k->hands = p.hands & 3, k->steers = p.hands >> 2 & 15, k->from = p.hands >> 6 & 1, k->stock = p.hands >> 7, k->resp = p.resp, k->step = p.step, k->mass = p.mass, k->grip = {p.grip[0], p.grip[1], p.grip[2]};
    k->seen = g_time.frames + (int32_t)(p.seen - (uint32_t)(int64_t)(g_time.frames * 1e4)) * 1e-4, k->seenOf = a[p.count - 1].t;
    if (AheadCalmOn()) k->seen = k->seenOf + SeenEven(&k->seenOff, k->seen - k->seenOf);
    for (int h = 0; h < 2; h++) {
        k->hand[h] = {p.hand[h][0], p.hand[h][1], p.hand[h][2], FromQ16(p.handTurn[h][0]), FromQ16(p.handTurn[h][1]), FromQ16(p.handTurn[h][2]), FromQ16(p.handTurn[h][3])};
        if (!SanePose(&k->hand[h]) || !(HrLen({p.hand[h][0], p.hand[h][1], p.hand[h][2]}) < 2.f)) k->hands &= ~(1 << h);
        if (k->hands >> h & 1) RingHear(k->ring[h], a[p.count - 1].t, k->hand[h]);
    }
    HeldHear(k->track, a, p.count, g_track.pace >= 0 ? g_track.play : -1);
}
static bool AtRailHere(uint32_t id, double now);  // partattach.inc
static bool MagAtWellHere(uint32_t id);           // partmag.inc
static const char* HeldWhyNot(NetItem& n, HeldIn& k, double now) {
    if (!HeldForceOn() || !HF.ok) return "switched off";
    if (n.mine || n.lookalike || !UAlive(n.key)) return "no real copy";
    if (n.kind != NK_LEFT && n.kind != NK_RIGHT) return "it left their hand";
    if (AtRailHere(n.id, now)) return "it's at a rail";  // it's shown there: pulled at their hand as well it would shake between the two
    if (MagAtWellHere(n.id)) return "it's in the well of your gun";  // 0.49: the same
    if (now - k.heard > 0.3 || k.track.n < 2 || g_track.pace < 0 || !PeerLive()) return "nothing heard of it";
    if (now - g_time.stepped > 0.2) return "no physics steps";
    if (!n.init || n.stored || n.unplaced > 0 || now - n.eatenAt < 1.0 || (now - n.madeAt < 0.3 && now - k.goneAt > 0.5)) return "it's just coming";
    if (n.nadeKind >= 0 || n.setOffSent) return "a grenade";
    if (KeyVrb(n.key) != n.key || HostOf(n) || !n.companions.empty() || JoinedToHeld(n) || BunchOf(n.key)) return "it's joined to something";
    if (RideOf(n.id) || ChipInSlot(n.id)) return "it's in something";
    if (AtScoreboard()) return "the scoreboard";
    if (g_friendHidden) return "they aren't to be seen";
    return nullptr;
}
static int g_heldBegun = 0;  // for the log of HeldHands
// 0.46: "you took G17Gen3" from a metre away, nine times in a row
static void HeldNotFar(NetItem& n) {
    static const bool off = TEST_SWITCH("GUNFAR_OFF");
    if (off || !n.noGrab) return;
    for (auto& g : n.grabOff) {
        Il2CppObject* o = g.off == NA.offDistantGrabbable ? il2cpp_gchandle_get_target(g.h) : nullptr;
        if (!UAlive(o) || !*(bool*)((char*)o + g.off)) continue;
        *(bool*)((char*)o + g.off) = false;
        static int logs = 0;
        if (LogMore(logs, 20)) LOG("your friend's %s could be fetched out of their hand with your beam (its group was worked out anew): not any more (120)", NN(n));
    }
}
static void HeldLoosen(NetItem& n) {
    if (CompoundOf(n.key)) UnfreezeGroup(n.key);
    else SetVrbKinematic(n.key, false);
    HeldNotFar(n);
}
static bool HeldBodyChanged(NetItem& n, HeldIn& k) { return !UAlive(k.rb) || !(k.rb == VrbBody(n.key)) || !UAlive(k.tr) || !(k.tr == KeyTransform(n.key)); }
// A magazine or a scope goes in or comes out: the game makes the group's body anew
static bool HeldRebody(NetItem& n, HeldIn& k) {
    Who who(n.who);
    static const bool off = TEST_SWITCH("HELDKEEP_OFF");
    if (off || !k.free || KeyVrb(n.key) != n.key) return false;
    HeldLoosen(n);
    Il2CppObject *rb = VrbBody(n.key), *tr = KeyTransform(n.key);
    if (!UAlive(rb) || !UAlive(tr)) return false;
    if (!(k.rb == rb)) {
        if (UAlive(k.rb)) {  // the old one is something else's now, or its own: as it was
            RbSetFloat(HF.mSetMass, k.rb, k.hadMass), SetOn(HF.mSetGrav, k.rb, k.hadGrav), RbSetInt(HF.mSetInter, k.rb, k.hadInter);
            SafeInvoke(HF.mResetCom, k.rb, nullptr, "putting a thing's middle back");
        }
        k.hadMass = RbFloat(HF.mMass, rb), k.hadInter = RbInt(HF.mInter, rb), k.hadGrav = CallBool0(HF.mGrav, rb);
        KickWeigh(k, rb);
    }
    k.rb = rb, k.tr = tr;
    k.rel = PoseRel(GoPose(KeyGo(n.key)), ReadPose(tr));
    RbSetInt(HF.mSetInter, rb, 1);
    RbSetFloat(HF.mSetMass, rb, k.mass), SetOn(HF.mSetGrav, rb, false);
    RbSetVec(HF.mSetCom, rb, HeldPos(PoseRel(k.rel, {k.grip.x, k.grip.y, k.grip.z, 0, 0, 0, 1})));  // first: the speed is the middle's
    RbSetVec(H.mRbLinVel, rb, k.v), RbSetVec(H.mRbAngVel, rb, k.w);
    static int logs = 0;
    if (LogMore(logs, 40)) NLOG("your friend's %s has another body now (something went in or came off): it stays loose, %.1f m/s (120)", NN(n), HrLen(k.v));
    return true;
}
static void HeldSwap(NetItem& n) {  // called where the mod itself puts something in or takes it out: before the next step
    HeldIn* k = HeldOf(n.id);
    if (k && k->free && HF.ok && UAlive(n.key) && HeldBodyChanged(n, *k)) HeldRebody(n, *k);
}
static void HeldBegin(NetItem& n, HeldIn& k, double now) {
    HeldLoosen(n);
    Il2CppObject *rb = VrbBody(n.key), *tr = KeyTransform(n.key);
    if (!UAlive(rb) || !UAlive(tr)) return;
    k.free = true, k.rb = rb, k.tr = tr, k.since = now, k.worst = k.turned = k.off = 0, k.puts = 0, k.seatAt = -1e9, k.body = HeldBody();
    k.hadMass = RbFloat(HF.mMass, rb), k.hadInter = RbInt(HF.mInter, rb), k.hadGrav = CallBool0(HF.mGrav, rb);
    KickWeigh(k, rb);
    RbSetInt(HF.mSetInter, rb, 1);
    const bool again = now - k.goneAt < 0.5;  // made anew in their hand: it goes on as fast as the one before
    k.v = again ? k.goneV : Vec3{0, 0, 0}, k.w = again ? k.goneW : Vec3{0, 0, 0};
    RbSetVec(H.mRbLinVel, rb, k.v), RbSetVec(H.mRbAngVel, rb, k.w);
    g_heldBegun++;
    void* arr = MeleeOf(n.key, HF.meleeType);
    for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c && i < 8; i++) {
        Il2CppObject* m = (Il2CppObject*)ArrayAt(arr, i);
        if (UAlive(m) && CallBool0(HF.mEnabled, m)) SetOn(HF.mSetEnabled, m, false), k.blades.push_back(il2cpp_gchandle_new(m, false));
    }
    static int logs = 0;
    if (LogMore(logs, 60)) NLOG("your friend's %s is a loose thing in their hand here: weighs %.2f (%.2f lying), follows %.2f, their steps %.1f ms (120)", NN(n), k.mass, k.hadMass, k.resp, k.step * 1000);
}
//  [R] What a friend had held never lay as it does in the original
static void MiddleBack(Il2CppObject* key) {
    Il2CppObject* v = HF.mOwnCom && UAlive(key) && PieceOn("OWNMIDDLE_OFF") ? KeyVrb(key) : nullptr;
    bool all = true;
    void* a[1] = {&all};
    if (UAlive(v)) SafeCall(HF.mOwnCom, v, a, "giving a thing its own balance back");
}
static void HeldEnd(NetItem* n, HeldIn& k, const char* why) {
    if (!k.free) return;
    k.free = false;
    for (GcHandle h : k.blades) {
        Il2CppObject* m = il2cpp_gchandle_get_target(h);
        if (UAlive(m)) SetOn(HF.mSetEnabled, m, true);
        il2cpp_gchandle_free(h);
    }
    k.blades.clear();
    if (UAlive(k.rb)) {
        RbSetFloat(HF.mSetMass, k.rb, k.hadMass);
        SafeInvoke(HF.mResetCom, k.rb, nullptr, "putting a thing's middle back");
        SetOn(HF.mSetGrav, k.rb, k.hadGrav);
        RbSetInt(HF.mSetInter, k.rb, k.hadInter);
    }
    k.rb = nullptr, k.tr = nullptr;
    if (n && UAlive(n->key)) MiddleBack(n->key);
    static int logs = 0;
    if (n && UAlive(n->key)) n->cur = CopyPose(*n);
    if (n && LogMore(logs, 60)) NLOG("your friend's %s is held still here again: %s (loose for %.1f s, at most %.0f mm from theirs, put right %d times) (120)", NN(*n), why, NowSec() - k.since, k.worst * 1000, k.puts);
    static int turns = 0;
    if (n && k.turned > 0.5f && LogMore(turns, 40)) NLOG("...and turned away from how they held it by up to %.0f degrees; %.1f s in all more than 15 degrees or 5 cm off (120)", k.turned * 57.3f, k.off);
}
// It's yours from now on, or goes away: its own weight again
static void HeldGone(NetItem& n, const char* why) {
    Who who(n.who);
    HeldIn* k = HeldOf(n.id);
    if (!k) return;
    // A copy that's made anew while they hold it (a new snapshot): the next one is loose at once, and their hand stays on it
    const bool anew = HandEvenOn() && k->free && !n.mine && !strcmp(why, "it goes") && UAlive(k->rb);
    const Vec3 v = anew ? RbVec(H.mRbGetLin, k->rb) : Vec3{0, 0, 0}, w = anew ? RbVec(H.mRbGetAng, k->rb) : Vec3{0, 0, 0};
    HeldEnd(&n, *k, why);
    if (anew && HrLen(v) < 30.f && HrLen(w) < 100.f) k->goneAt = NowSec(), k->goneV = v, k->goneW = w;
    else *k = HeldIn();
}
static Vec3 HeldInMain(const HeldIn& k, double t) { return HeldPos(HandOn(k, k.hands >> k.lead & 1 ? k.lead : 1 - k.lead, t)); }  // on the thing
// ...and where you see it in this picture: your hand's place is told from there (PullFrom)
static bool HeldMainSeen(uint32_t id, Vec3* at) {
    HeldIn* k = HeldOf(id);
    NetItem* n = NetById(id);
    Who who(n ? n->who : 0);
    if (!k || k->track.n < 2 || !k->hands || g_track.pace < 0) return false;
    const HeldAt a = HeldLook(k->track, g_track.play);
    *at = a.handHave ? a.hand : HrAt(a.want, HeldInMain(*k, g_track.play));
    return std::isfinite(HrLen(*at));
}
// Where their gun belongs in this picture: where they really have it, with what your own hand on a grip adds
static Pose HeldSeat(NetItem& gun) {
    static const bool off = TEST_SWITCH("SEAT_OFF");
    HeldIn* k = off ? nullptr : HeldOf(gun.id);
    if (!k || !k->free || NowSec() - k->seatAt > 0.1) return GoPose(KeyGo(gun.key));
    const double part = g_time.step > 0 ? (g_time.frameAt - g_time.stepAt) / g_time.step : 1;  // between two steps, as Unity shows the copy itself
    return Lerp(k->seatWas, k->seat, (float)fmin(1, fmax(0, part)));
}
static std::string PalmsSay(const NetItem& gun);  // puppet.inc
static void HeldInStep(HeldIn& k, double at, float step) {
    if (k.free)
        if (NetItem* n = NetById(k.id)) if (!n->mine && UAlive(n->key)) HeldSwap(*n);
    if (!k.free || !UAlive(k.rb) || !UAlive(k.tr) || g_track.pace < 0) return;
    const double t = g_track.play + (FrameClock(at) - g_time.frames);
    static const bool even = !TEST_SWITCH("HELDSMOOTH_OFF");
    HeldAt want = even ? HeldEven(k.track, t + step) : HeldLook(k.track, t + step);
    HeldAt then = even ? HeldEven(k.track, t) : HeldLook(k.track, t);
    if (HeldAloneOn()) want = HeldTheirs(want, k.near), then = HeldTheirs(then, k.near);
    const Pose off = PoseRel(want.want, want.is);
    // your hand on it pulls at it too, at once
    const Vec3 m = HeldInMain(k, t);
    const float aim = k.hands == 3 ? 0.5f : 1.f, quiet = ShareQuiet(k.id, FrameClock(at));
    const HeldAt hand[2] = {HeldLook(k.track, t + step), HeldLook(k.track, t)};
    g_shareHand = {hand[0].hand, hand[0].handHave}, want.want = ShareTheirs(k.id, want.want, m, aim, k.steers, k.seen + (t + step - k.seenOf), k.from);
    g_shareHand = {hand[1].hand, hand[1].handHave}, then.want = ShareTheirs(k.id, then.want, m, aim, k.steers, k.seen + (t - k.seenOf), k.from, true);
    const Pose seat = PoseMul(want.want, off);
    k.seatWas = NowSec() - k.seatAt < 0.1 ? k.seat : seat, k.seat = seat, k.seatAt = NowSec();
    KickHeld(k, want, then, FrameClock(at), step);  // after the seat: your hand on it is measured without the jerk
    then.is = PoseMul(then.is, k.rel), then.want = PoseMul(then.want, k.rel);
    const Pose is = ReadPose(k.tr), &theirs = then.is;
    want.want = PoseMul(want.want, k.rel);
    if (RbFloat(HF.mMass, k.rb) != k.mass) RbSetFloat(HF.mSetMass, k.rb, k.mass);  // the game works a group's out again
    if (CallBool0(HF.mGrav, k.rb)) SetOn(HF.mSetGrav, k.rb, false);
    Vec3 g = HeldPos(PoseRel(k.rel, {k.grip.x, k.grip.y, k.grip.z, 0, 0, 0, 1})), c = RbVec(HF.mCom, k.rb);
    if (HrLen(HrAdd(g, c, -1.f)) > 0.001f) RbSetVec(HF.mSetCom, k.rb, g);
    // One that something here turns round and round is put right (HeldForce)
    static const bool spins = TEST_SWITCH("HELDSPIN_OFF");
    const float turned = HrLen(HrTurn(is, theirs)), far = HrLen({theirs.px - is.px, theirs.py - is.py, theirs.pz - is.pz});
    HeldPull p = HeldForce(k.body, is, RbVec(H.mRbGetLin, k.rb), RbVec(H.mRbGetAng, k.rb), want, then, k.resp, k.step, kHeldMost, step, quiet, !spins);
    if (quiet > 0.5f) k.turned = fmaxf(k.turned, turned), k.off += turned > 0.26f || far > 0.05f ? step : 0;
    if (p.put && turned > kHeldSpun && far < 1.f) {
        if (HeldAloneOn()) HeldFlung(k.fling, NowSec());
        static int logs = 0;
        NetItem* n = NetById(k.id);
        if (n && LogMore(logs, 40)) NLOG("your friend's %s was turned %.0f degrees away from how they hold it: put right, it goes through everything for %.1f s; something of yours near: %.1f; %s (120)", NN(*n), turned * 57.3f, fmax(0, k.fling.until - NowSec()), k.near, PalmsSay(*n).c_str());
    }
    if (p.put) SetPosRot(k.tr, {p.at.px, p.at.py, p.at.pz}, {p.at.qx, p.at.qy, p.at.qz, p.at.qw}), k.puts++;
    else k.worst = fmaxf(k.worst, HrLen({theirs.px - is.px, theirs.py - is.py, theirs.pz - is.pz}));
    RbSetVec(H.mRbLinVel, k.rb, k.v = p.v), RbSetVec(H.mRbAngVel, k.rb, k.w = p.w);
}
static void HeldStep(double at, float step) {  // hk_LocoFixed: before the game's own pulls and the physics of this step
    if (!HF.ok || !HeldForceOn() || !(step > 0)) return;
    g_handGlide = PieceOn("HANDGLIDE_OFF");
    ShareOutStep(at, step);
    for (auto& o : g_heldOut) HeldOutStep(o, at, step);
    EachFriend([&] { for (auto& k : g_heldIn) HeldInStep(k, at, step); });
}
// Is something of yours near it: a hand, what's in it, what you just threw, or your body?
static bool ShareHas(uint32_t id);  // shareforce.inc: your hand pulls or presses on it
static bool HeldNearYou(NetItem& n) {
    if (g_pushers.empty() || ShareHas(n.id)) return true;
    Il2CppObject* rb = VrbBody(n.key);
    if (!UAlive(rb)) return true;
    const Vec3 at = GetPos(KeyTransform(n.key)), head = GetPos(CallObj0(U.mPlayerHead, g_netPlayer)), e = EdgeOf(rb, at, {head.x, at.y, head.z});
    if (e.y < head.y + 0.3f && e.y > head.y - 2.2f && (e.x - head.x) * (e.x - head.x) + (e.z - head.z) * (e.z - head.z) < 0.45f * 0.45f) return true;
    NudgeIn in = {};
    Vec3 v = {};
    in.reach = in.soon = 9;
    ReachOf(rb, at, &in, &v);
    return in.reach < 0.15f || in.soon < 0.15f;
}
static bool HeldFlungNow(const NetItem& n) {  // NudgeKids
    HeldIn* k = HeldAloneOn() ? HeldOf(n.id) : nullptr;
    return k && k->free && NowSec() < k->fling.until;
}
static void HeldInFrame(double now);
static void HeldFrame(double now, float dt) {  // before the copies are placed
    ResolveHeld(), ResolveShare();
    if (!HF.ok) return;
    if (HeldForceOn() && g_havePeer && PeerLive()) HeldOutFrame(now, dt), ShareOutFrame(now, dt);
    EachFriend([&] { HeldInFrame(now); });
}
static void HeldInFrame(double now) {
    PER_FRIEND(double, last, 0);
    const float dt = (float)fmax(0, fmin(0.1, now - last));
    last = now;
    for (auto& k : g_heldIn) {
        if (!k.id) continue;
        NetItem* n = NetById(k.id);
        if (n && UAlive(n->key)) HeldSeen(k, GoPose(KeyGo(n->key)));
        const char* why = n ? HeldWhyNot(*n, k, now) : "it's gone";
        if (k.free && why && !strcmp(why, "nothing heard of it")) {
            static int logs = 0;
            const auto& r = g_heldNo;
            if (LogMore(logs, 20)) LOG("...%.2f s since the last word of their hand, %d places known, their clock %s; turned down so far: size %d, place %d, numbers %d, not known here %d, mine %d, out of date %d, no room %d; their hands on %d other things (120)",
                now - k.heard, k.track.n, g_track.pace < 0 ? "stands" : "runs", r.size, r.place, r.numbers, r.unknown, r.mine, r.old, r.full, (int)std::count_if(g_heldIn, g_heldIn + 4, [&](const HeldIn& x) { return x.id && &x != &k && now - x.heard < 0.3; }));
        }
        if (!why && k.free && HeldBodyChanged(*n, k) && !HeldRebody(*n, k)) why = "its body changed";
        if (why) {
            HeldEnd(n, k, why);
            if (!n || n->mine || now - k.heard > 2.0) k = HeldIn();
            continue;
        }
        if (!k.free) HeldBegin(*n, k, now);
        k.lead = n->kind == NK_RIGHT;
        if (k.free) k.rel = PoseRel(GoPose(KeyGo(n->key)), ReadPose(k.tr)), HeldNotFar(*n);
        if (k.free && HeldAloneOn() && g_netPlayer && U.mPlayerHead) k.near = HeldNear(k.near, HeldNearYou(*n), dt);
    }
}
static bool HeldLoose(NetItem& n) {  // PlaceCopy: the physics has it
    Pose base;
    bool shown;
    if (!HeldIsFree(n) || !BaseOf(n, &base, &shown)) return false;
    n.cur = CopyPose(n), n.rel = PoseRel(base, n.cur), n.curKind = n.kind, n.curParent = n.parent, n.gliding = false;
    return true;
}
// The log: how even the friend's hand is on what it holds, beside its own track
struct HandEvenLog { Pose is[2], own[2]; int n = 0; double sum = 0, track = 0; float secs = 0; int count = 0, begun = 0, logs = 0; uint32_t id = 0; };
static PerFriend<HandEvenLog[2]> g_handEvenOf;
#define g_handEven g_handEvenOf[g_who]
static void HandEvenSay(int h, uint32_t id, const Pose& own, const Pose& is, float dt) {
    HandEvenLog& g = g_handEven[h];
    if (!id || g.id != id || !(dt > 0) || dt > 0.05f) {
        if (id && id != g.id) g.sum = g.track = g.secs = g.count = 0, g.begun = g_heldBegun, g.id = id;  // let go for a moment: it goes on counting
        g.n = 0;
    }
    if (!id || g.logs >= 400) return;
    const Vec3 tip = {0, 0, 0.1f};  // about where the fingertips are
    auto rough = [&](const Pose* was, const Pose& now) {
        const Vec3 a = HrAt(now, tip), b = HrAt(was[0], tip), c = HrAt(was[1], tip);
        return HrLen({a.x - 2 * b.x + c.x, a.y - 2 * b.y + c.y, a.z - 2 * b.z + c.z}) * 1000.0;
    };
    if (g.n >= 2) g.sum += rough(g.is, is), g.track += rough(g.own, own), g.count++, g.secs += dt;
    g.is[1] = g.is[0], g.is[0] = is, g.own[1] = g.own[0], g.own[0] = own, g.n++;
    if (g.secs < 10.f) return;
    NetItem* n = NetById(id);
    g.logs++;
    if (n) NLOG("your friend's %s hand on %s, as drawn: uneven %.2f mm a picture (its own track: %.2f), changed between loose and still %d times in 10 s (120)", h ? "right" : "left", NN(*n), g.sum / g.count, g.track / g.count, g_heldBegun - g.begun);
    g.sum = g.track = g.secs = g.count = 0, g.begun = g_heldBegun;
}
// The friend's drawn hands sit on what they hold, wherever it was pushed to
static void HeldHands(Pose* shown, float dt) {
    PER_FRIEND_N(float, 2, glue);
    PER_FRIEND_N(Pose, 2, last);
    const double play = g_track.pace >= 0 ? g_track.play : -1;
    for (int h = 0; h < 2; h++) {
        Pose& s = shown[1 + h];
        const Pose own = s;
        bool on = false;
        uint32_t id = 0;
        Il2CppObject* thing = nullptr;
        Pose there = {};
        for (auto& k : g_heldIn) {
            if (!k.free && k.id && glue[h] > 0 && (k.hands >> h & 1) && NowSec() - k.goneAt < 0.5) on = true;  // made anew just now: it stays as it was
            NetItem* n = k.free && (k.hands >> h & 1) ? NetById(k.id) : nullptr;
            if (!n || !UAlive(n->key)) continue;
            const Pose rel = HandOn(k, h, play);
            Pose p = PoseMul(GoPose(KeyGo(n->key)), rel);
            if (HrLen({p.px - s.px, p.py - s.py, p.pz - s.pz}) < 0.6f) on = true, last[h] = PoseRel(s, p), id = k.id, thing = GoTr(KeyGo(n->key)), there = rel;
        }
        glue[h] = on ? fminf(1.f, glue[h] + dt / 0.06f) : fmaxf(0.f, glue[h] - dt / 0.1f);
        if (glue[h] > 0) s = GlueHand(h, s, thing, thing ? there : last[h], glue[h]);
        HandEvenSay(h, glue[h] >= 1 ? id : 0, own, s, dt);
    }
}

// ==== 122: what lies on it ====

struct Touched { uint32_t id; int slot; };
static std::vector<Touched> g_touched;  // from the physics: seen to in the next frame
static void HeldTouch(NetItem& n, int slot) {  // your thing in hand `slot` touches this one
    if (CarryOn() && !n.heldLocal && g_touched.size() < 32) g_touched.push_back({n.id, slot});
}
struct Riding { uint32_t id, on; };
static std::vector<Riding> g_riding;  // yours, on what you hold
static NetItem* InHand(int h) {
    for (auto& n : g_net) if (n.mine && n.heldLocal && n.heldHand == h && !n.lookalike && UAlive(n.key) && KeyVrb(n.key) == n.key) return &n;
    return nullptr;
}
static bool TouchTakes(NetItem& n, double now) {  // what speaks against taking something from a place always does; these three don't on a sword
    if (!n.init || n.unplaced > 0 || now - n.eatenAt < 1.0 || !n.pending.empty() || now < n.nudge.againAt || !PeerLive()) return false;
    const char* why = NudgeWhyNot(n, now);
    return !why || !strcmp(why, "a round near what you hold") || !strcmp(why, "it's just coming");
}
// A round your friend loads into the gun you hold: for a moment the rest of the handful is loose in their game, beside your gun
static std::vector<Touched> g_touchLater;
static bool JustLeftThem(NetItem& n, double now) {
    static const bool off = TEST_SWITCH("BUNCHKEEP_OFF");
    return !off && now - n.handAt < 0.4 && IsRoundKind(StorableItemDef(KeyStorable(n.key)));
}
static float TouchGap(NetItem& n, NetItem& on) {
    const Vec3 at = GetPos(KeyTransform(n.key)), e = EdgeOf(VrbBody(on.key), GetPos(KeyTransform(on.key)), at), m = EdgeOf(VrbBody(n.key), at, e);
    return VLen(VAdd(e, m, -1.f));
}
static void TouchLater(std::vector<Touched>& list, double now) {
    for (size_t i = 0; i < g_touchLater.size();) {
        const Touched t = g_touchLater[i];
        NetItem *n = NetById(t.id), *on = InHand(t.slot);
        const bool gone = !n || !on || n->mine || !UAlive(n->key), back = !gone && n->kind != NK_WORLD;
        if (!gone && !back && JustLeftThem(*n, now)) { i++; continue; }
        static int logs = 0;
        if (back && LogMore(logs, 20)) NLOG("your friend's %s was out of their hand for a moment beside your %s, and is back in it: left alone (99, 122)", NN(*n), NN(*on));
        if (!gone && !back && TouchGap(*n, *on) < 0.04f) list.push_back(t);
        g_touchLater.erase(g_touchLater.begin() + (long)i);
    }
}
static double MagCameAt(uint32_t id);  // partmag.inc
static void CarryFrame(double now) {
    std::vector<Touched> list;
    list.swap(g_touched);
    if (!CarryOn()) return void(g_riding.clear());
    TouchLater(list, now);
    for (auto& t : list) {
        NetItem *n = NetById(t.id), *on = InHand(t.slot);
        if (!n || !on || n->lookalike || !UAlive(n->key) || KeyVrb(n->key) != n->key) continue;
        if (!n->mine) {
            if (!TouchTakes(*n, now)) continue;
            if (now - MagCameAt(t.id) < 2) continue;
            if (JustLeftThem(*n, now)) {
                bool have = false;
                for (auto& l : g_touchLater) have |= l.id == t.id;
                if (!have && g_touchLater.size() < 32) g_touchLater.push_back(t);
                continue;
            }
            const uint32_t onId = on->id;
            static int logs = 0;
            if (LogMore(logs, 80)) NLOG("your friend's %s lies on %s in your hand: it's yours now, it goes with it (122)", NN(*n), NN(*on));
            MakeMine(t.id);
            n = NetById(t.id), on = NetById(onId);
            if (!n || !on || !n->mine || !UAlive(n->key)) continue;
            if (CompoundOf(n->key)) UnfreezeGroup(n->key);
            RbSetVec(H.mRbLinVel, VrbBody(n->key), RbVec(H.mRbGetLin, VrbBody(on->key)));
        }
        bool have = false;
        for (auto& r : g_riding) if (r.id == n->id) have = true, r.on = on->id;
        if (!have && g_riding.size() < 32) g_riding.push_back({n->id, on->id});
    }
    for (size_t i = 0; i < g_riding.size();) {  // still on it: near, and going the same way
        NetItem *n = NetById(g_riding[i].id), *on = NetById(g_riding[i].on);
        bool yes = n && on && n->mine && on->mine && on->heldLocal && !n->heldLocal && UAlive(n->key) && UAlive(on->key) && KeyVrb(n->key) == n->key;
        if (yes) {
            Il2CppObject *a = VrbBody(n->key), *b = VrbBody(on->key);
            Vec3 at = GetPos(KeyTransform(n->key)), e = EdgeOf(b, GetPos(KeyTransform(on->key)), at), m = EdgeOf(a, at, e), arm = VAdd(at, GetPos(KeyTransform(on->key)), -1.f);
            Vec3 w = RbVec(H.mRbGetAng, b), v = VAdd(RbVec(H.mRbGetLin, b), {w.y * arm.z - w.z * arm.y, w.z * arm.x - w.x * arm.z, w.x * arm.y - w.y * arm.x});
            yes = VLen(VAdd(e, m, -1.f)) < 0.04f && VLen(VAdd(RbVec(H.mRbGetLin, a), v, -1.f)) < 1.2f;
        }
        if (yes) i++;
        else g_riding.erase(g_riding.begin() + i);
    }
}
static void RideSay(const NetItem& n, ItemPlace& at) {  // SendNetPoses: its place on the thing in your hand
    if (at.kind != NK_WORLD) return;
    for (auto& r : g_riding) {
        NetItem* on = r.id == n.id ? NetById(r.on) : nullptr;
        if (!on || !UAlive(on->key)) continue;
        at.flags |= NF_RIDES, at.parent = on->id, at.rel = PoseRel(GoPose(KeyGo(on->key)), at.rel);
        return;
    }
}
static void RidePlace(NetItem& n, float dt) {  // PlaceCopy: with the thing it lies on, as that is shown here
    NetItem* on = n.ride ? NetById(n.ride) : nullptr;
    if (!on || !CopyAlive(*on)) return void(n.rideWas = 0);
    Pose b = CopyPose(*on);
    if (n.rideWas != n.ride) n.rideNow = n.init && !n.stored ? PoseRel(b, n.cur) : n.rideRel, n.rideWas = n.ride;
    n.rideNow = Lerp(n.rideNow, n.rideRel, 1 - expf(-dt * 30));
    n.target = n.rel = PoseMul(b, n.rideNow);
}
