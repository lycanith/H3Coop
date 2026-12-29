// ==== the bolt of the friend's bolt action, worked by your hand ====
// On partner.inc, like the slide (partrack.inc)
// BoltAction.Update does everything in one method

enum { BE_NONE = 0, BE_BACK = 1, BE_SHUT = 2,   // an end of its way
       BE_THEIRS = 3, BE_FREE = 4 };           // from the owner: "my own hand is on the bolt" (that hold is over), "it's off again"
static bool BoltTells() {  // BOLTHAND_OFF: your hand stays on it, and moves a bolt that doesn't come along
    static const bool off = TEST_SWITCH("BOLTHAND_OFF");
    return !off;
}
static struct {
    bool ok = false;
    Il2CppObject* gunType = nullptr;                                                // BoltActionFirearm
    size_t gBolt = 0;                                                               // its boltAction (no Unity object)
    size_t grab = 0, tr = 0, trTurn = 0, useTurn = 0, len = 0;           // BoltAction
    size_t motion = 0, axis = 0, move = 0, rot = 0, radius = 0, angle = 0;
    size_t pull = 0, pullWas = 0, lift = 0, liftWas = 0;
    size_t locked = 0, unlocked = 0, back = 0, backAt = 0;  // as the last frame left it (may be missing)
    const MethodInfo *mDraw = nullptr, *mLocal = nullptr, *mHeld = nullptr, *mUpdate = nullptr, *mPalm = nullptr;
} BO;
typedef void (*BoltUpdateFn)(Il2CppObject*, const MethodInfo*);
static BoltUpdateFn orig_BoltUpdate = nullptr;
static void hk_BoltUpdate(Il2CppObject* gun, const MethodInfo* m);
static void ResolveBolt() {
    Il2CppClass *G = FindClass("Footlong", "BoltActionFirearm"), *B = FindClass("Footlong.FirearmModules", "BoltAction"), *P = FindClass("Footlong", "GrabPoint");
    if (G && B && P) {
        BO.gunType = TypeObj(G), BO.gBolt = FieldOff(G, "boltAction"), BO.grab = FieldOff(B, "boltGrabPoint"), BO.tr = FieldOff(B, "boltTransform");
        BO.trTurn = FieldOff(B, "boltTransformRotating"), BO.useTurn = FieldOff(B, "useRotatingTransform"), BO.len = FieldOff(B, "boltMovementTotal");
        BO.motion = FieldOff(B, "unlockMotion"), BO.axis = FieldOff(B, "unlockAxis"), BO.move = FieldOff(B, "unlockMovement"), BO.rot = FieldOff(B, "unlockRotation");
        BO.radius = FieldOff(B, "rotationalUnlockRadius"), BO.angle = FieldOff(B, "rotationalUnlockHandleAngle");
        BO.pull = FieldOff(B, "<boltPullNrm>k__BackingField"), BO.pullWas = FieldOff(B, "<boltPullNrmPrev>k__BackingField");
        BO.lift = FieldOff(B, "<boltUnlockNrm>k__BackingField"), BO.liftWas = FieldOff(B, "<boltUnlockNrmPrev>k__BackingField");
        BO.locked = FieldOff(B, "<lockedPrev>k__BackingField"), BO.unlocked = FieldOff(B, "<unlockedPrev>k__BackingField"), BO.back = FieldOff(B, "<fullyOpenPrev>k__BackingField"), BO.backAt = FieldOff(B, "fullyOpenThreshold");
        BO.mDraw = FindMethod(B, "UpdateAnimation", 0), BO.mLocal = FindMethod(B, "get_BoltLocalTransform", 0), BO.mHeld = FindMethod(P, "get_IsBeingHeld", 0);
        BO.mUpdate = FindMethod(G, "Update", 0), BO.mPalm = FindMethod(B, "GetHandGrabPositionLocal", 1);
        BO.ok = BO.gunType && BO.gBolt && BO.grab && BO.tr && BO.trTurn && BO.useTurn && BO.len && BO.motion && BO.axis && BO.move && BO.rot && BO.radius && BO.angle && BO.pull &&
                BO.pullWas && BO.lift && BO.liftWas && BO.mDraw && BO.mLocal && BO.mHeld && H.mGetLocalPos && H.mSetLocalPos && H.mGetLocalRot && H.mSetLocalRot && BO.mUpdate && MethodPtr(BO.mUpdate) &&
                !TEST_SWITCH("BOLT_OFF");
        if (BO.ok) SwapMethodPtr(BO.mUpdate, (void*)hk_BoltUpdate, (void**)&orig_BoltUpdate);
        BO.ok = BO.ok && orig_BoltUpdate;
    }
    LOG("the bolt of the friend's bolt action: %s; it follows your palm as your own does: %s (120)", BO.ok ? "you can work it" : "only they can work it", !BO.mPalm ? "missing" : PieceOn("BOLTPALM_OFF") ? "yes" : "switched off");
}
static Il2CppObject* BoltGunOf(NetItem& n) { return FirstIn(n, BO.gunType); }
static Il2CppObject* BoltOfGun(Il2CppObject* gun) { return UAlive(gun) ? RefAt(gun, BO.gBolt) : nullptr; }
static float BoltX(Il2CppObject* b) {
    const float p = FloatAt(b, BO.pull), u = FloatAt(b, BO.lift);
    return p > 0.001f ? 1 + p : u;
}
static void SetBoltX(Il2CppObject* b, float x) { FloatAt(b, BO.lift) = x < 1 ? x : 1.f, FloatAt(b, BO.pull) = x > 1 ? x - 1 : 0.f; }

// ==== owner: the friend's hand on your bolt ====

struct Bolted {
    GcHandle gun = 0;
    PartSaid said;
    int who = 1;  // whose holds are counted
    uint32_t hold = 0, seq = 0, done = 0;
    uint32_t off = 0;                 // the last hold that ended because your own hand came: nothing more of it counts
    bool told = false;                // they know that your hand is on it
    int due = 0;                      // ends that are still to be got to; the last one is `end`, before it they take turns
    uint8_t end = BE_NONE;
    float x = 0;                      // where their hand has it
    bool live = false, over = false;  // x counts; the hand has let go (the last x still does)
    bool engaged = false;             // it's off its place because of them
    bool mute = false;                // your own hand took over, or something holds the bolt: theirs counts again when it's where the bolt is
    double last = -1e9, stillSince = 0;
};
static std::unordered_map<uint32_t, Bolted> g_bolted;
static int g_boltEnds = 0;  // the tests count them

static void SayBoltHand(uint32_t id, Bolted& r, bool on) {
    NetItem* n = NetById(id);
    r.told = on;
    if (!n || !n->mine) return;
    Ev e = {};
    e.type = EV_BOLT, e.a = id, e.b = r.hold << 8, e.pad[0] = on ? BE_THEIRS : BE_FREE;
    memcpy(&e.f[0], &n->epoch, 4);
    PushEvent(e);
    if (on) NLOG("%s: your own hand is on its bolt: your friend's lets go (120)", NN(*n));
}
static void BoltRest(Bolted& r) { r.due = 0, r.live = r.over = r.engaged = false, r.stillSince = 0; }
// Before the gun's own Update
static void StepBolt(uint32_t id, Bolted& r, Il2CppObject* b, double now) {
    const float dt = (float)fmin(fmax(now - r.last, 0.002), 0.03);
    r.last = now;
    Il2CppObject* gp = RefAt(b, BO.grab);
    if (UAlive(gp) && BoxedBool(SafeInvoke(BO.mHeld, gp, nullptr, "looking at a bolt")) && !PuppetHandOn(gp)) {  // your own hand goes first (your friend's as a real one isn't yours)
        if (BoltTells() && r.hold > r.off && (r.live || r.due > 0)) r.off = r.hold, SayBoltHand(id, r, true);
        r.mute = true, BoltRest(r);
        return;
    }
    if (r.told) SayBoltHand(id, r, false);
    if (r.live && !r.over && now - r.said.at > 0.3) r.over = true;                                          // nothing more from it
    const float cur = BoltX(b);
    if (r.mute && r.live && fabsf(r.x - cur) < 0.1f) r.mute = false;
    if (r.mute) {
        if (r.over || !r.live) BoltRest(r);
        return;
    }
    float to = r.due > 0 ? ((r.due & 1) == (r.end == BE_BACK) ? 2.f : 0.f) : r.x;
    if (r.due <= 0 && (!r.live || (!r.engaged && fabsf(to - cur) < 0.03f))) {  // only resting on it: the gun works as ever
        if (r.over || !r.live) BoltRest(r);
        return;
    }
    r.engaged = true;
    // as fast as the game lets a hand move it: 2.5 m a second
    const float len = fabsf(FloatAt(b, BO.len)), most = dt * (cur > 1 || (cur == 1 && to > 1) ? 2.5f / (len > 0.02f ? len : 0.02f) : 18.f);
    float step = r.due > 0 ? to - cur : (to - cur) * (1 - expf(-dt * 60));
    if (fabsf(to - cur) < 0.01f) step = to - cur;
    step = step > most ? most : step < -most ? -most : step;
    float x = cur + step;
    if ((cur < 1 && x > 1) || (cur > 1 && x < 1)) x = 1;  // the handle is up, the bolt forward: seen so for a frame
    SetBoltX(b, x);
    const bool there = fabsf(x - to) < 0.001f;
    if (there && r.due > 0) {
        r.due--, g_boltEnds++;
        NetItem* n = NetById(id);
        NLOG("%s: your friend %s (120)", n ? NN(*n) : "gun", to > 1 ? "pulled its bolt all the way back" : "shut its bolt");
    }
    if (there && r.due <= 0 && r.over) BoltRest(r);
    // something holds it (a clip in it): not pushed at for ever
    if (there || fabsf(step) < 1e-4f) r.stillSince = 0;
    else if (!r.stillSince) r.stillSince = now;
}
static void BoltHeldUp(uint32_t id, Bolted& r, Il2CppObject* b, float before, double now) {  // after it: did it go anywhere?
    if (!r.engaged || !r.stillSince) return;
    if (fabsf(BoltX(b) - before) > 1e-4f) r.stillSince = now;
    else if (now - r.stillSince > 0.4) {
        NetItem* n = NetById(id);
        NLOG("%s: something holds its bolt at %.2f, your friend's hand can't move it (120)", n ? NN(*n) : "gun", before);
        r.mute = true, BoltRest(r);
    }
}
// How a bolt went with a hand, your own gun's and the friend's beside each other in the log
struct BoltFelt { float x = 0, step = 0; int lift = 0, pull = 0; double at = 0; char name[40] = ""; };
static void BoltFeel(BoltFelt& f, const char* name, float x, bool theirs, double now) {
    const float d = fabsf(x - f.x);
    if (d > 1e-4f) {
        if (f.at) f.step = fmaxf(f.step, d);
        if (x > 0.02f && x < 0.98f) f.lift++;
        else if (x > 1.02f && x < 1.98f) f.pull++;
        f.x = x, f.at = now;
        snprintf(f.name, sizeof(f.name), "%s", name);
    } else if (f.at && now - f.at > 1) {
        static int logs = 0;
        if ((f.lift || f.step > 0.3f) && LogMore(logs, 30)) NLOG("the bolt of %s %s: %d picture(s) with the handle on its way, %d with the bolt on its way, at most %.2f in one (120)", theirs ? "your friend's" : "your own", f.name, f.lift, f.pull, f.step);
        f = BoltFelt(), f.x = x;
    }
}
static void BoltOwnFeel(Il2CppObject* gun, Il2CppObject* b, float before) {  // only what moved
    static BoltFelt f;
    static Il2CppObject* of = nullptr;  // only compared
    const float x = BoltX(b);
    if (x == before && of != gun) return;
    if (of != gun) f = BoltFelt(), f.x = before, of = gun;
    BoltFeel(f, "gun", x, false, NowSec());
}
static void hk_BoltUpdate(Il2CppObject* gun, const MethodInfo* m) {
    for (auto& i : g_bolted) {
        Bolted& r = i.second;
        if (!r.gun || il2cpp_gchandle_get_target(r.gun) != gun) continue;
        Il2CppObject* b = BoltOfGun(gun);
        if (!b) break;
        const uint32_t id = i.first;
        const double now = NowSec();
        const float before = BoltX(b);
        StepBolt(id, r, b, now);
        orig_BoltUpdate(gun, m);
        auto again = g_bolted.find(id);  // a round that's thrown out may be noticed meanwhile
        if (again != g_bolted.end()) BoltHeldUp(id, again->second, b, before, now);
        return;
    }
    Il2CppObject* own = BoltOfGun(gun);
    const float before = own ? BoltX(own) : 0;
    orig_BoltUpdate(gun, m);
    if (own) BoltOwnFeel(gun, own, before);
}
static void ForgetBolted(Bolted& r) { FreeHandle(r.gun), r.gun = 0, r.told = false, BoltRest(r); }
// So many ends in this hold, the last one `end`: those not done yet are due
static bool BoltDue(NetItem& n, uint32_t hold, uint32_t times, uint8_t end) {
    if (end > BE_SHUT || (times && !end)) return false;
    Bolted& r = g_bolted[n.id];
    if (r.who != g_who) {
        if (r.said.hand && NowSec() - r.said.at < 0.3) return false;  // another friend's hand is on it
        r.who = g_who, r.hold = r.seq = r.done = r.off = 0, r.said = {}, r.told = false;
    }
    if (hold < r.hold || hold <= r.off) return false;
    if (!r.gun || !UAlive(il2cpp_gchandle_get_target(r.gun))) {
        Il2CppObject* g = BoltGunOf(n);
        if (!g || !BoltOfGun(g)) return false;
        ForgetBolted(r);
        r.gun = il2cpp_gchandle_new(g, false), r.last = NowSec();
    }
    if (hold > r.hold) r.hold = hold, r.done = r.seq = 0, r.live = r.over = r.mute = false;
    if (r.mute) r.done = times > r.done ? times : r.done;
    if (times > r.done) {
        r.due += (int)(times - r.done), r.done = times, r.end = end;
        r.x = end == BE_BACK ? 2.f : 0.f;  // the hand was there: newer than the last packet, or a shut bolt would lift its handle again
        if (r.due > 6) r.due = 6 - (r.due & 1);  // they take turns: an even number may go
    }
    return true;
}
static Il2CppObject* BoltHand(NetItem& n, const HandEntry& e, double now) {  // owner; the part their hand is shown on
    if (!BO.ok || !PartnerOn() || !n.heldLocal || e.a[0] < 0 || e.a[1] < 1 || e.a[2] < 1) return nullptr;
    const uint32_t hold = (uint32_t)e.a[1], seq = (uint32_t)e.a[2], times = (uint32_t)(e.a[0] / 4);
    if (!BoltDue(n, hold, times, e.which)) return nullptr;
    Bolted& r = g_bolted[n.id];
    Il2CppObject *b = BoltOfGun(il2cpp_gchandle_get_target(r.gun)), *gp = b ? RefAt(b, BO.grab) : nullptr, *tr = UAlive(gp) ? CallObj0(H.mCompTransform, gp) : nullptr;
    if (seq <= r.seq || !PartHandTakes(r.said, HandNo(e.hand), now)) return tr;  // overtaken by a newer one
    r.seq = seq;
    if (times >= r.done) r.x = fminf((e.a[0] - 4 * times) / 0.999f, 2.f);  // or sent before the end we know of
    if (e.flags & PF_END) {
        if (r.live) r.over = true;
        r.said = {};
    } else r.said.hand = HandNo(e.hand), r.said.at = now, r.live = true, r.over = false;
    return tr;
}
static void BoltTheirs(NetItem& n, uint32_t hold, bool on);
static void OnBoltEvent(const Ev& e) {
    NetItem* n = NetById(e.a);
    uint32_t epoch;
    memcpy(&epoch, &e.f[0], 4);
    if (e.pad[0] == BE_THEIRS || e.pad[0] == BE_FREE) {  // the owner says so
        if (BO.ok && PartnerOn() && BoltTells() && n && !n->mine && n->epoch == epoch) BoltTheirs(*n, e.b >> 8, e.pad[0] == BE_THEIRS);
        return;
    }
    if (!BO.ok || !PartnerOn() || !n || !n->mine || n->lookalike || !n->heldLocal || n->epoch != epoch) return;
    BoltDue(*n, e.b >> 8, e.b & 255, e.pad[0]);
}

// ==== your hand on theirs ====

struct BoltLook { Vec3 lp; Quat lq; };           // the two transforms at one place of its way
enum { kBoltLooks = 41 };                        // every 0.05 of it
struct BoltHeard { bool begun = false, up = false, down = false, back = false, fore = false; };  // which clicks it's ready to make
static void BoltClicks(NetItem& gun, Il2CppObject* b, BoltHeard& s, float lift, float pull, int hand);  // partsound.inc
struct MyBolt {
    BoltHeard heard;
    uint32_t gun = 0;
    GcHandle fw = 0;
    Vec3 spot = {};                              // where it was taken hold of, as BoltLocalTransform sees it
    float base = 0, x = 0;                       // where the bolt was then; where your hand has it
    float lift = 0, pull = 0;                    // the same as the game's two numbers (BoltByPalm)
    double at = 0;
    BoltFelt felt;
    int posAt = 0, rotAt = 0;                    // which of the item's moving parts show where it is
    BoltLook look[kBoltLooks];
    uint8_t end = BE_NONE;
    double slowSince = 0, until = -1e9;          // until: let go of, and shown where you left it till theirs is there too
    bool stuck = false;
    uint32_t hold = 0, seq = 0, times = 0;
    HandEntry last = {};
    double sentAt = -1e9;
    int ends = 0;
};
static MyBolt g_myBolt[2];

// Does the friend's own hand work a part of this gun of theirs just now?
static bool StateByHand(uint32_t gun);  // partstate.inc
static bool OwnerHandOn(NetItem& n) {
    if (n.mine) return false;
    if (StateByHand(n.id)) {
        static int logs = 0;
        static uint32_t last = 0;
        if (last != n.id && LogMore(logs, 20)) NLOG("your friend works the stock or a sight of their %s: shown at the same moment as their hand (120)", NN(n));
        return last = n.id, true;
    }
    if (RK.ok) {
        auto t = g_theirRack.find(n.id);
        const double now = NowSec();
        if (t != g_theirRack.end() && t->second.epoch == n.epoch && (t->second.on ? now - t->second.at < 0.6 : now - t->second.at < 0.2)) {
            static bool said = false;
            if (!said) NLOG("your friend's hand on the slide of their %s: shown at the same moment as the slide (120)", NN(n));
            said = true;
            return true;
        }
    }
    static std::unordered_map<uint32_t, std::pair<Il2CppObject*, bool>> bolts;  // looked at once for each object; only compared
    if (!BO.ok) return false;
    static uint32_t mine = 0;  // your own hand is on that bolt, or was just now: what you did is compared with the newest word
    static double mineAt = -1e9;
    for (auto& r : g_myBolt) if (r.fw && r.gun == n.id) mine = n.id, mineAt = NowSec();
    if (mine == n.id && NowSec() - mineAt < 0.3) return false;
    if (bolts.size() > 500) bolts.clear();
    auto f = bolts.find(n.id);
    if (f == bolts.end() || f->second.first != n.key) f = bolts.insert_or_assign(n.id, std::make_pair(n.key, BoltGunOf(n) != nullptr)).first;
    return f->second.second;
}
static void InsidesByBolt(Il2CppObject* b, float lift, double now);  // insides.inc: the striker
static Il2CppObject* BoltTurnTr(Il2CppObject* b) { return RefAt(b, BoolAt(b, BO.useTurn) ? BO.trTurn : BO.tr); }
static Quat LocalRot(Il2CppObject* t) { return ((Quat(*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mGetLocalRot))(t, H.mGetLocalRot); }
static void ShowBolt(Il2CppObject* b, float x, float lift = -1) {
    const float p = FloatAt(b, BO.pull), pw = FloatAt(b, BO.pullWas), u = FloatAt(b, BO.lift), uw = FloatAt(b, BO.liftWas);
    SetBoltX(b, x);
    if (lift >= 0) FloatAt(b, BO.lift) = lift;
    FloatAt(b, BO.liftWas) = -1;  // it turns the handle only when that changed
    SafeCall(BO.mDraw, b, nullptr, "showing a bolt");
    FloatAt(b, BO.pull) = p, FloatAt(b, BO.pullWas) = pw, FloatAt(b, BO.lift) = u, FloatAt(b, BO.liftWas) = uw;
}
// The place of its way that looks most like this
static float BoltLooksLike(const MyBolt& r, Il2CppObject* b, Vec3 lp, Quat lq) {
    const float len = fmaxf(fabsf(FloatAt(b, BO.len)), 0.01f), turn = fmaxf(fabsf(FloatAt(b, BO.rot)), 5.f);
    int best = 0;
    float bd = 1e9f;
    for (int i = 0; i < kBoltLooks; i++) {
        const Quat q = r.look[i].lq;
        const float c = fminf(fabsf(q.x * lq.x + q.y * lq.y + q.z * lq.z + q.w * lq.w), 1.f);
        const float d = sqrtf(Dist2(r.look[i].lp, lp)) / len + 2 * acosf(c) * 57.29578f / turn;
        if (d < bd - 1e-3f) bd = d, best = i;
    }
    return best * 0.05f;
}
static float TheirBolt(NetItem& n, const MyBolt& r, Il2CppObject* b, double now) {  // where it is in their game, as last heard
    const size_t c = n.parts.size();
    const NetItem::PartState *p = r.posAt > 0 && (size_t)r.posAt < c ? &n.parts[r.posAt] : nullptr, *q = r.rotAt > 0 && (size_t)r.rotAt < c ? &n.parts[r.rotAt] : nullptr;
    if (!p || !p->have || now - p->changed > 30.0) return r.base;
    return BoltLooksLike(r, b, p->lp, q && q->have ? q->lq : p->lq);
}
// Where the hand has it: from where the bolt was and how far the hand has moved since
static float BoltFromHand(Il2CppObject* b, float base, float cur, Vec3 d) {
    const float u0 = fminf(base, 1.f), p0 = fmaxf(base - 1, 0.f), len = FloatAt(b, BO.len);
    float u = u0;
    if (*(int*)((char*)b + BO.motion) == 1) {
        const int ax = *(int*)((char*)b + BO.axis);
        const float way = FloatAt(b, BO.move);
        if (fabsf(way) > 1e-4f) u = u0 + (ax == 0 ? d.x : ax == 1 ? d.y : d.z) / way;
    } else if (fabsf(FloatAt(b, BO.rot)) > 1) {
        const float rot = FloatAt(b, BO.rot), r = fmaxf(FloatAt(b, BO.radius), 0.02f), a = (u0 * rot + FloatAt(b, BO.angle)) * 0.0174533f;
        const float x = r * cosf(a) + d.x, y = r * sinf(a) + d.y;
        if (x * x + y * y < r * r / 16) u = fminf(cur, 1.f);  // too near the middle to say
        else {
            float by = (atan2f(y, x) - a) * 57.29578f;
            by -= 360 * floorf((by + 180) / 360);
            u = u0 + by / rot;
        }
    }
    const float p = fabsf(len) > 1e-3f ? p0 + d.z / len : p0;
    if (!SaneF(u) || !SaneF(p)) return cur;
    if (cur > 1.01f || u > 0.98f) return p > 0.01f ? 1 + fminf(p, 1.f) : u > 0.98f ? 1.f : fmaxf(u, 0.f);
    return u < 0.03f ? 0.f : u;
}

// The game's own way, word for word (BoltAction.OnBoltGrab, the first half of Update)
static bool BoltPalm(Il2CppObject* b, int hand, Vec3* at) {
    Il2CppObject* ih = BO.mPalm && g_netPlayer && PieceOn("BOLTPALM_OFF") ? HandOf(g_netPlayer, hand) : nullptr;
    void* a[1] = {ih};
    Il2CppObject* v = UAlive(ih) ? SafeInvoke(BO.mPalm, b, a, "where your palm is at a bolt") : nullptr;
    if (!v) return false;
    *at = *(Vec3*)((char*)v + 0x10);
    return SaneF(at->x) && SaneF(at->y) && SaneF(at->z);
}
static float BoltTo(float x, float to, float most) { return fabsf(to - x) <= most ? to : x + (to > x ? most : -most); }
static float Clamp1(float v) { return v > 1 ? 1.f : v > 0 ? v : 0.f; }
static float ClipBoltStop(NetItem& gun);  // below
static void BoltByPalm(Il2CppObject* b, MyBolt& r, Vec3 hand, float stop, double now) {
    const float u0 = fminf(r.base, 1.f), p0 = fmaxf(r.base - 1, 0.f), len = FloatAt(b, BO.len), dt = (float)fmin(fmax(now - r.at, 0.0), 0.05);
    r.at = now;
    const Vec3 d = VAdd(hand, r.spot, -1.f);
    float to = 0, way = FloatAt(b, BO.move);
    bool can = true;
    if (*(int*)((char*)b + BO.motion) == 1) {
        const int ax = *(int*)((char*)b + BO.axis);
        if (way != 0) to = u0 + (ax == 0 ? d.x : ax == 1 ? d.y : d.z) / way;
    } else {
        const float rot = FloatAt(b, BO.rot), rad = FloatAt(b, BO.radius), from = FloatAt(b, BO.angle), a = (u0 * rot + from) * 0.0174533f;
        way = rot * 0.0174533f * rad;
        can = hand.x * hand.x + hand.y * hand.y > rad * rad / 16;  // too near the middle to say
        if (rot != 0) to = (atan2f(d.y + rad * sinf(a), d.x + rad * cosf(a)) * 57.2958f - from) / rot;
    }
    if (r.pull >= 0.01f) to = fmaxf(r.lift, Clamp1((r.pull - 0.01f) / 0.01f)), can = true;
    if (can && SaneF(to)) r.lift = BoltTo(r.lift, Clamp1(to), 2.5f * dt / fmaxf(fabsf(way), 1e-3f));
    const float back = len == 0 ? 0.f : r.lift > 0.98f ? Clamp1(p0 + d.z / len) : fminf(r.pull, Clamp1((1 - r.lift - 0.02f) / 0.02f));
    r.pull = BoltTo(r.pull, back, 2.5f * dt / fmaxf(fabsf(len), 1e-3f));
    if (stop > 0) r.lift = 1, r.pull = fmaxf(r.pull, stop);
    r.x = r.pull > 0.01f ? 1 + r.pull : r.lift;
}
struct BoltTheirsT { uint32_t gun = 0, epoch = 0; };
static PerFriend<BoltTheirsT> g_boltTheirsOf;
#define g_boltTheirs g_boltTheirsOf[g_who]  // the gun whose owner has a hand on its bolt
static bool BoltReach(NetItem& gun, Vec3, PartSpot& s) {
    if (g_boltTheirs.gun == gun.id && g_boltTheirs.epoch == gun.epoch) return false;  // one works it at a time
    Il2CppObject *b = BO.ok ? BoltOfGun(BoltGunOf(gun)) : nullptr, *gp = b ? RefAt(b, BO.grab) : nullptr;
    if (!UAlive(gp) || !UAlive(RefAt(b, BO.tr)) || !UAlive(BoltTurnTr(b)) || !GoActive(CallObj0(H.mCompGameObject, gp))) return false;
    s.part = s.gp = gp, s.at = CallObj0(H.mCompTransform, gp), s.where = GetPos(s.at);
    return true;
}
static void SayBolt(MyBolt& r, NetItem& gun, Il2CppObject* at, int hand, double now) {
    r.sentAt = now;
    HandEntry s = {};
    s.id = gun.id, s.epoch = gun.epoch, s.kind = PK_BOLT, s.which = r.end;
    s.a[0] = r.x * 0.999f + 4.f * r.times, s.a[1] = (float)r.hold, s.a[2] = (float)++r.seq;
    PartHand(s, at, hand);
    r.last = s;
    SendPart(s);
}
static void BoltHeld(NetItem& gun, PartHold& p, int hand, double now) {
    MyBolt& r = g_myBolt[hand];
    if (!p.user) {  // the first frame
        FreeHandle(r.fw);
        r = MyBolt();
        Il2CppObject* g = BoltGunOf(gun);
        if (!g) return PartnerLetGo(hand);
        p.user = 1, r.gun = gun.id, r.fw = il2cpp_gchandle_new(g, false), r.hold = ++g_holdNo;
    }
    Il2CppObject *g = il2cpp_gchandle_get_target(r.fw), *b = BoltOfGun(g), *at = p.at ? il2cpp_gchandle_get_target(p.at) : nullptr;
    Il2CppObject *local = b ? CallObj0(BO.mLocal, b) : nullptr, *tr = b ? RefAt(b, BO.tr) : nullptr, *tt = b ? BoltTurnTr(b) : nullptr;
    Vec3 to, from;
    if (!UAlive(at) || !UAlive(local) || !UAlive(tr) || !UAlive(tt) || !PartnerPull(p, hand, &to, &from)) return PartnerLetGo(hand);
    if (g_myBolt[!hand].gun == gun.id && PartnerHolding(!hand)) return PartnerLetGo(hand);  // one hand at a time
    Vec3 in;
    const bool palm = BoltPalm(b, hand, &in);
    if (!palm) in = InPose(ReadPose(local), to);
    if (p.user == 1) {
        p.user = 2, r.spot = in;
        const Vec3 lp = LocalPos(tr);
        const Quat lq = LocalRot(tt);
        for (int i = 0; i < kBoltLooks; i++) ShowBolt(b, i * 0.05f), r.look[i] = {LocalPos(tr), LocalRot(tt)};
        r.base = r.x = BoltLooksLike(r, b, lp, lq), r.at = now;
        r.lift = fminf(r.base, 1.f), r.pull = fmaxf(r.base - 1, 0.f), r.felt.x = r.base;
        r.end = r.base > 1.9f ? BE_BACK : r.base < 0.03f ? BE_SHUT : BE_NONE;
        void* arr = PartsOf(gun);
        for (uint32_t i = 1; arr && i < gun.partCount; i++) {
            if ((Il2CppObject*)ArrayAt(arr, i) == tr) r.posAt = (int)i;
            if ((Il2CppObject*)ArrayAt(arr, i) == tt) r.rotAt = (int)i;
        }
    }
    if (palm) BoltByPalm(b, r, in, ClipBoltStop(gun), now);
    else r.x = BoltFromHand(b, r.base, r.x, VAdd(in, r.spot, -1.f));
    BoltFeel(r.felt, NN(gun), r.x, true, now);
    const uint8_t end = r.x > 1.95f ? BE_BACK : r.x < 0.03f ? BE_SHUT : BE_NONE;
    const bool reached = end && end != r.end;
    if (reached) {
        r.end = end;
        if (r.times < 255) r.times++;
        Ev e = {};
        e.type = EV_BOLT, e.a = gun.id, e.b = r.hold << 8 | r.times, e.pad[0] = end;
        memcpy(&e.f[0], &gun.epoch, 4);
        if (g_pupHeld != 1) PushEvent(e);  // puppet.inc: the game there does it
        NLOG("you %s your friend's %s (120)", end == BE_BACK ? "pulled back the bolt of" : "shut the bolt of", NN(gun));
    }
    // shown at once where your hand has it, unless it stays behind in their game (a clip holds it, their own hand is on it)
    const float theirs = TheirBolt(gun, r, b, now);
    if (r.posAt && fabsf(r.x - theirs) > 0.5f) {
        if (!r.slowSince) r.slowSince = now;
        if (!r.stuck && now - r.slowSince > 0.6) {
            r.stuck = true;
            NLOG("the bolt of your friend's %s doesn't come along in their game: your hand has it at %.2f, theirs is at %.2f (0 shut, 1 the handle up, 2 all the way back), begun at %.2f (120)", NN(gun), r.x, theirs, r.base);
        }
    } else r.slowSince = 0, r.stuck = false;
    ShowBolt(b, r.stuck ? theirs : r.x, palm && !r.stuck ? r.lift : -1);
    InsidesByBolt(b, r.stuck ? fminf(theirs, 1.f) : palm ? r.lift : fminf(r.x, 1.f), now);
    LeadAt(hand, gun, b, g, true, fmaxf(0.f, r.x - 1), QRot(GetRot(local), {0, 0, FloatAt(b, BO.len)}), r.stuck, now, fmaxf(0.f, theirs - 1));  // rackrounds.inc: the rounds on it
    if (!r.stuck) BoltClicks(gun, b, r.heard, palm ? r.lift : fminf(r.x, 1.f), palm ? r.pull : fmaxf(r.x - 1, 0.f), hand);
    if (now - r.sentAt >= 1.0 / 30 || reached) SayBolt(r, gun, at, hand, now);
}
static void BoltLetGo(NetItem* gun, PartHold&, int hand, int, double now) {
    MyBolt& r = g_myBolt[hand];
    if (r.seq) {
        r.ends = 5;
        r.last.which = r.end, r.last.a[0] = r.x * 0.999f + 4.f * r.times;  // where the hand left it
    }
    r.until = gun && !gun->mine && !r.stuck ? now + 0.6 : -1e9;
}
static const int kBoltPart = PartnerAddPart({PH_BOLT, "bolt", "BOLT_OFF", BoltReach, nullptr, BoltHeld, BoltLetGo, 0.12f, 0.5f});  // a quick hand goes on past the end of its way: at 0.25 it came off there

static void BoltTheirs(NetItem& n, uint32_t hold, bool on) {  // their own hand came onto it, or went
    if (!on) {
        if (g_boltTheirs.gun == n.id) g_boltTheirs.gun = 0;
        return;
    }
    g_boltTheirs.gun = n.id, g_boltTheirs.epoch = n.epoch;
    for (int h = 0; h < 2; h++) {
        MyBolt& r = g_myBolt[h];
        if (r.gun != n.id || r.hold != hold) continue;
        if (PartnerHolding(h) && g_partHold[h].entry == kBoltPart) {
            NLOG("your friend has their own hand on the bolt of their %s: yours is off it (120)", NN(n));
            PartnerLetGo(h);
        }
        r.until = -1e9;  // theirs is what's seen from here on
    }
}

// It's yours now, with its bolt as it stood with them
static std::unordered_set<uint32_t> g_boltTheirsYet;  // theirs until now
static void BoltInside(Il2CppObject* b, float x) {
    SetBoltX(b, x);
    FloatAt(b, BO.pullWas) = FloatAt(b, BO.pull), FloatAt(b, BO.liftWas) = FloatAt(b, BO.lift);
    if (BO.locked) *(bool*)((char*)b + BO.locked) = x < 0.02f;
    if (BO.unlocked) *(bool*)((char*)b + BO.unlocked) = x > 0.98f;
    if (BO.back && BO.backAt) *(bool*)((char*)b + BO.back) = x - 1 >= FloatAt(b, BO.backAt);
}
//  A clip only goes into an open rifle, and pushes no round into a shut one: the copy's bolt is open inside while a clip sits in it
static void BoltForClip(NetItem& gun, bool open) {
    Il2CppObject* b = BO.ok && !gun.mine && UAlive(gun.key) ? BoltOfGun(BoltGunOf(gun)) : nullptr;
    if (b) BoltInside(b, open ? 2.f : 0.f);
}
// How far back a clip in their rifle keeps the bolt: the game's own answer. 0: nothing does
static float ClipBoltStop(NetItem& gun) {
    float at = 0;
    for (auto& s : g_clipNats) {
        NetItem* n = s.gun == gun.id && CN.mStop ? NetById(s.clip) : nullptr;
        Il2CppObject* o = n ? ClipNatSocket(*n) : nullptr;
        float f = 0;
        void* a[1] = {&f};
        if (o && BoxedBool(SafeInvoke(CN.mStop, o, a, "what a clip does to a bolt")) && SaneF(f)) at = fmaxf(at, f);
    }
    return at;
}
static void BoltTaken(NetItem& n) {
    Il2CppObject *b = BoltOfGun(BoltGunOf(n)), *tr = b ? RefAt(b, BO.tr) : nullptr, *tt = b ? BoltTurnTr(b) : nullptr;
    if (!UAlive(tr) || !UAlive(tt)) return;
    const Vec3 lp = LocalPos(tr);
    const Quat lq = LocalRot(tt);
    MyBolt r;
    for (int i = 0; i < kBoltLooks; i++) ShowBolt(b, i * 0.05f), r.look[i] = {LocalPos(tr), LocalRot(tt)};
    const float x = BoltLooksLike(r, b, lp, lq), was = BoltX(b);
    if (fabsf(x - was) < 0.06f) return ShowBolt(b, was);
    SetBoltX(b, x);
    FloatAt(b, BO.liftWas) = -1;
    SafeCall(BO.mDraw, b, nullptr, "a bolt as it stood");
    BoltInside(b, x);
    NLOG("%s is yours now, with its bolt as it stood in your friend's game: %.2f, it was %.2f inside (0 shut, 1 the handle up, 2 all the way back) (120)", NN(n), x, was);
}
static void BoltOwners() {
    if (!PieceOn("BOLTTAKEN_OFF")) return;
    if (g_boltTheirsYet.size() > 2000) g_boltTheirsYet.clear();
    for (auto& n : g_net) {
        if (n.lookalike || !UAlive(n.key)) continue;
        if (!n.mine) g_boltTheirsYet.insert(n.id);
        else if (g_boltTheirsYet.erase(n.id)) BoltTaken(n);
    }
}
static void BoltFrame(double now) {  // after PartnerFrame
    if (!BO.ok) return;
    BoltOwners();
    static uint32_t level = 0, peer = 0;
    if (level != g_netLevel || peer != GroupSession()) {  // their holds are numbered anew when their game starts again
        for (auto& i : g_bolted) ForgetBolted(i.second);
        g_bolted.clear(), g_boltTheirsYet.clear();
        for (auto& r : g_myBolt) r.until = -1e9, r.ends = 0;
        g_boltTheirs.gun = 0;
        level = g_netLevel, peer = GroupSession();
    }
    for (int h = 0; h < 2; h++) {
        MyBolt& r = g_myBolt[h];
        if (r.ends > 0 && now - r.sentAt >= 1.0 / 30) {
            r.ends--, r.sentAt = now;
            r.last.flags = PF_END, r.last.a[2] = (float)++r.seq;
            SendPart(r.last);
        }
        if (!r.fw || (PartnerHolding(h) && g_partHold[h].entry == kBoltPart)) continue;
        NetItem* n = NetById(r.gun);
        Il2CppObject* b = n && !n->mine ? BoltOfGun(il2cpp_gchandle_get_target(r.fw)) : nullptr;
        if (b && now < r.until && UAlive(RefAt(b, BO.tr)) && fabsf(TheirBolt(*n, r, b, now) - r.x) > 0.06f) ShowBolt(b, r.x), InsidesByBolt(b, fminf(r.x, 1.f), now);
        else FreeHandle(r.fw), r.fw = 0, r.gun = 0;
    }
    for (auto& i : g_bolted) {  // nobody's hand on it any more: the numbers are kept, the gun isn't
        Bolted& r = i.second;
        NetItem* n = r.gun ? NetById(i.first) : nullptr;
        if (r.gun && (!n || !n->mine || (!r.due && !r.engaged && !r.live && !r.told) || !UAlive(il2cpp_gchandle_get_target(r.gun)))) ForgetBolted(r);
    }
}
