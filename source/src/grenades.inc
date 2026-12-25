// ==== grenades ====
// What was done to a grenade is only in the scripts of the game that has it: the snapshot of an item doesn't have it

#include "actions_rules.h"  // HandEntry

enum { FZ_SAFETY = 1, FZ_SPOONPIN = 2, FZ_CAP = 4, FZ_RIBBON = 8, FZ_SPOON = 16, FZ_LIT = 32 };
enum { ND_HAND = 0, ND_TECH = 1, ND_NANITE = 2, ND_KINDS = 3 };
enum { BK_FRAG = 0, BK_FORCE = 1, BK_KINDS = 2 };

struct NadeApi {
    bool ok = false, boomOk = false;
    struct Kind {
        Il2CppObject* type = nullptr;
        size_t done = 0, source = 0, active = 0, countdown = 0;
        const MethodInfo *mExplode = nullptr, *mActivate = nullptr;
    } k[ND_KINDS];
    // HandGrenade, its Pin and its ThreadedCap
    size_t safetyPin = 0, spoonPin = 0, cap = 0, spoonT = 0, ribbonOn = 0, ribbonOff = 0;
    size_t lit = 0, timer = 0, impact = 0, spoonGone = 0, spoonRot = 0, ribbonGone = 0;
    size_t pinPulled = 0, pinIn = 0, pinOut = 0, capGone = 0, capOn = 0, capOff = 0;
    size_t pinBody = 0;  // Pin.transform: the pin itself, when it isn't inside objectUnpulled (82: a flashbang's)
    int pinBodyLogs = 0;
    // the pin on its way out, and its ring that swings
    size_t pinGrab = 0, pinWiggle = 0, pinFilter = 0, pinMesh = 0, pinPos = 0, gpHands = 0, wigLimits = 0, limJoint = 0, limRight = 0, limLeft = 0;
    Il2CppObject *wigType = nullptr, *limType = nullptr, *jointType = nullptr;
    const MethodInfo *mGetMesh = nullptr, *mSetMesh = nullptr, *mAxis = nullptr, *mCenter = nullptr;  // Joint.axis, CapsuleCollider.center
    Il2CppObject *capType = nullptr, *gpType = nullptr;
    size_t handSide = 0;  // InteractionHand.xrHand
    // DamageSource: where its name is, and how big it is
    size_t srcName = 0, srcSize = 0;
    struct Blast { Il2CppObject* type = nullptr; size_t source = 0, zero[3] = {0, 0, 0}; } b[BK_KINDS];
    const MethodInfo* mStopAll = nullptr;
    // ForceExplosion: what it touches, its sound, the blast itself (to hurt only the player here)
    size_t forceMask = 0, forceSound = 0;
    const MethodInfo* mForceExplode = nullptr;
    int hurtYou = 0;
} NG;

template <class T> static T& NF(Il2CppObject* o, size_t off) { return *(T*)((char*)o + off); }

// The item's grenade script (looked for once per copy)
static Il2CppObject* NadeOf(NetItem& n) {
    if (!NG.ok || n.lookalike || !UAlive(n.key)) return nullptr;
    if (n.nadeKey != n.key) {
        FreeHandle(n.nade);
        n.nadeKey = n.key;
        n.nadeKind = -1;
        n.nadeShown = false;
        Il2CppObject* go = KeyGo(n.key);
        for (int k = 0; k < ND_KINDS && n.nadeKind < 0 && UAlive(go); k++) {
            void* arr = NG.k[k].type ? GetComponentsDeep(go, NG.k[k].type) : nullptr;
            Il2CppObject* o = arr && il2cpp_array_length(arr) ? (Il2CppObject*)ArrayAt(arr, 0) : nullptr;
            if (!UAlive(o)) continue;
            n.nade = il2cpp_gchandle_new(o, false);
            n.nadeKind = (int8_t)k;
        }
    }
    Il2CppObject* o = n.nade ? il2cpp_gchandle_get_target(n.nade) : nullptr;
    return UAlive(o) ? o : nullptr;
}

static void ReadFuze(NetItem& n, Il2CppObject* o, double now) {
    NetItem::Fuze& f = n.fuze;
    f.bits = 0;
    f.at = now;
    if (n.nadeKind == ND_HAND) {
        Il2CppObject *a = NF<Il2CppObject*>(o, NG.safetyPin), *b = NF<Il2CppObject*>(o, NG.spoonPin), *c = NF<Il2CppObject*>(o, NG.cap);
        if (a && NF<bool>(a, NG.pinPulled)) f.bits |= FZ_SAFETY;
        if (b && NF<bool>(b, NG.pinPulled)) f.bits |= FZ_SPOONPIN;
        if (c && NF<bool>(c, NG.capGone)) f.bits |= FZ_CAP;
        if (NF<bool>(o, NG.ribbonGone)) f.bits |= FZ_RIBBON;
        if (NF<bool>(o, NG.spoonGone)) f.bits |= FZ_SPOON;
        if (NF<bool>(o, NG.lit)) f.bits |= FZ_LIT;
        f.timer = NF<float>(o, NG.timer);
        f.impact = NF<float>(o, NG.impact);
        f.spoon = NF<float>(o, NG.spoonRot);
    } else if (n.nadeKind == ND_TECH) {  // it doesn't say how long it has been counting
        if (!NF<bool>(o, NG.k[ND_TECH].active)) {
            n.litAt = 0;
        } else {
            if (n.litAt <= 0) n.litAt = now;
            f.bits = FZ_LIT;
            f.timer = NF<float>(o, NG.k[ND_TECH].countdown) - (float)(now - n.litAt);
        }
    }
}

static std::string FuzeText(const NetItem::Fuze& f) {
    std::string s;
    auto add = [&](int bit, const char* t) { if (f.bits & bit) s += s.empty() ? t : std::string(", ") + t; };
    add(FZ_SAFETY, "safety pin out"), add(FZ_SPOONPIN, "pin out"), add(FZ_CAP, "cap off"), add(FZ_RIBBON, "ribbon off");
    add(FZ_SPOON, "lever off"), add(FZ_LIT, "lit");
    return s.empty() ? "untouched" : s;
}

static void SendFuze(NetItem& n) {
    Wr w;
    w.u8(NM_FUZE);
    w.u32(n.id);
    w.u32(n.epoch);
    w.u32(g_netLevel);
    w.u8(n.fuze.bits);
    w.f(n.fuze.timer);
    w.f(n.fuze.impact);
    w.f(n.fuze.spoon);
    MsgSend(w.s);
}
// ==== the pin in the hand ====
struct Turn2 { float lo = 0, hi = 0; };  // how far a ring may swing, in degrees: WiggleJoint.angleLimits
struct PinSwing { GcHandle joint = 0; Turn2 base, held[2]; };  // held: in a left, a right hand
struct HeldPin { uint32_t id; uint8_t which; GcHandle go; int hand; Pose rel; double sentAt, since; };  // mine
struct PinHang { GcHandle t = 0; Quat rest = {0, 0, 0, 1}; Vec3 axis = {}, dir = {}, p = {}, v = {}, at = {}; float len = 0; bool have = false; };  // HangPins
struct ShownPin {                                                                                       // the friend's
    uint32_t id; uint8_t which; GcHandle go; int hand; Pose rel; double at;
    Pose cur;              // where it is
    Vec3 vel = {0, 0, 0};
    double looseAt = 0;    // let go then (0: in the hand)
    bool placed = false, lies = false;
    std::vector<PinSwing> swing = {};
    std::vector<PinHang> hang = {};
    bool yours = false;    // you pulled it out of the friend's grenade: it's in YOUR hand (PINTAKE_OFF)
    bool given = false;    // they pulled it out of yours: they say when they let go
    int who = g_who;       // whose hand
};
static const double kPinLies = 20;  // seconds from letting go
static std::vector<HeldPin> g_heldPins;
static std::vector<ShownPin> g_shownPins;
static uint32_t g_pinsLevel = 0;
static bool PinsOn() {
    static const bool off = TEST_SWITCH("PINHAND_OFF");
    return !off && IT.offHoldInteractable;
}
static Il2CppObject* PinOut(NetItem& n, Il2CppObject* o, int which) {
    Il2CppObject* p = n.nadeKind == ND_HAND ? NF<Il2CppObject*>(o, which ? NG.spoonPin : NG.safetyPin) : nullptr;
    Il2CppObject* go = p ? NF<Il2CppObject*>(p, NG.pinOut) : nullptr;
    return UAlive(go) ? go : nullptr;
}
static bool PinTaken(NetItem& n, Il2CppObject* o, int which, Il2CppObject* go);
static void NotePins(NetItem& n, Il2CppObject* o) {  // owner: a pin just came out
    if (n.nadeKind != ND_HAND || n.fuze.bits == n.fuzeSent || !PinsOn()) return;
    for (int w = 0; w < 2; w++) {
        if (!(n.fuze.bits & (w ? FZ_SPOONPIN : FZ_SAFETY))) continue;
        bool known = false;
        for (auto& p : g_heldPins) known |= p.id == n.id && p.which == w;
        Il2CppObject* go = known ? nullptr : PinOut(n, o, w);
        for (auto& p : g_shownPins) known |= p.given && p.id == n.id && p.which == w;
        if (known || (go && PinTaken(n, o, w, go))) continue;
        if (go && g_heldPins.size() < 32) g_heldPins.push_back({n.id, (uint8_t)w, il2cpp_gchandle_new(go, false), -1, kNoPose, -1e9, 0});
    }
}
static void SendPin(const HeldPin& p) {
    Wr w;
    w.u8(NM_PIN);
    w.u32(p.id);
    w.u32(0);
    w.u32(g_netLevel);
    w.u8(p.which);
    w.u8(p.hand < 0 ? 255 : (uint8_t)p.hand);
    w.pose(p.rel);
    MsgSend(w.s);
}
static void DropShownPin(size_t i) {
    Il2CppObject* go = il2cpp_gchandle_get_target(g_shownPins[i].go);
    if (UAlive(go)) DestroyObj(go);
    il2cpp_gchandle_free(g_shownPins[i].go);
    for (auto& w : g_shownPins[i].swing) il2cpp_gchandle_free(w.joint);
    for (auto& w : g_shownPins[i].hang) il2cpp_gchandle_free(w.t);
    g_shownPins.erase(g_shownPins.begin() + i);
}
// A copy stands under no parent: what the original's parents made of its size is lost
static void PinLooks(NetItem& n, Il2CppObject* src, Il2CppObject* go, int hand, bool yours = false) {
    static const bool off = TEST_SWITCH("PINSIZE_OFF");
    Vec3 want = {1, 1, 1}, is = {1, 1, 1};
    bool sized = false;
    if (H.mGetLossyScale && U.mSetLocalScale) {
        Il2CppObject *a = CallObj0(U.mGoGetTransform, src), *b = CallObj0(U.mGoGetTransform, go);
        auto size = [](Il2CppObject* t) { return ((Vec3(*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mGetLossyScale))(t, H.mGetLossyScale); };
        if (UAlive(a) && UAlive(b)) {
            want = size(a), is = size(b);
            bool sane = fabsf(want.x) > 1e-5f && fabsf(want.y) > 1e-5f && fabsf(want.z) > 1e-5f && SaneF(want.x) && SaneF(want.y) && SaneF(want.z);
            sized = !off && sane && (fabsf(want.x - is.x) > fabsf(want.x) * 0.01f || fabsf(want.y - is.y) > fabsf(want.y) * 0.01f || fabsf(want.z - is.z) > fabsf(want.z) * 0.01f);
            if (sized) ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(U.mSetLocalScale))(b, want, U.mSetLocalScale);
        }
    }
    int parts = 0, dark = 0;
    void* arr = U.rendererType ? GetComponentsDeep(go, U.rendererType) : nullptr;
    for (uint32_t i = 0, m = arr ? il2cpp_array_length(arr) : 0; i < m; i++) {
        Il2CppObject* r = (Il2CppObject*)ArrayAt(arr, i);
        if (!UAlive(r)) continue;
        parts++;
        if (!H.mForceOff || !H.mGetForceOff || !((bool (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mGetForceOff))(r, H.mGetForceOff)) continue;
        dark++;
        if (!off) ((void (*)(Il2CppObject*, bool, const MethodInfo*))MethodPtr(H.mForceOff))(r, false, H.mForceOff);
    }
    static int logs = 0;
    if (LogMore(logs, 20))
        LOG("%s pulled a pin out of %s: it's shown in %s %s hand (82) (%d part(s) to draw, %d of them had been switched off; its size %.3g, the copy's was %.3g%s)", yours ? "you" : "your friend", NN(n), yours ? "your" : "their",
            hand ? "right" : "left", parts, dark, want.y, is.y, sized ? ": put right" : "");
}
// The ring on the pin swings: that's a small script of the game's
static bool PinSwingOn() {
    static const bool off = TEST_SWITCH("PINSWING_OFF");
    return !off && NG.wigType && NG.wigLimits;
}
static void Swings(Il2CppObject* src, Il2CppObject* go, std::vector<PinSwing>& out) {
    void *a = GetComponentsDeep(src, NG.wigType), *b = GetComponentsDeep(go, NG.wigType);
    void* lim = NG.limType && NG.limJoint && NG.limRight && NG.limLeft ? GetComponentsDeep(src, NG.limType) : nullptr;
    uint32_t na = a ? il2cpp_array_length(a) : 0, nb = b ? il2cpp_array_length(b) : 0, nl = lim ? il2cpp_array_length(lim) : 0, root = 0;
    for (uint32_t i = 0; i < nb && i < 8; i++) {
        Il2CppObject* j = (Il2CppObject*)ArrayAt(b, i);
        if (!UAlive(j)) continue;
        if (CallObj0(H.mCompGameObject, j) == go) {  // it needs something to hang from; the copy itself hangs from nothing
            DestroyObj(j), root++;
            continue;
        }
        PinSwing s;
        s.base = NF<Turn2>(j, NG.wigLimits), s.held[0] = s.held[1] = s.base;
        Il2CppObject* was = na == nb ? (Il2CppObject*)ArrayAt(a, i) : nullptr;  // the same one in the original
        for (uint32_t k = 0; was && k < nl; k++) {
            Il2CppObject* l = (Il2CppObject*)ArrayAt(lim, k);
            if (UAlive(l) && RefAt(l, NG.limJoint) == was) s.held[0] = NF<Turn2>(l, NG.limLeft), s.held[1] = NF<Turn2>(l, NG.limRight);
        }
        s.joint = il2cpp_gchandle_new(j, false);
        out.push_back(s);
    }
    void* js = NG.jointType ? GetComponentsDeep(src, NG.jointType) : nullptr;
    static int logs = 0;
    if (LogMore(logs, 20))
        LOG("the pin's ring: %zu part(s) of it swing here (82)%s (%u limits for the hand, %u physical joint(s) on the original)", out.size(), root ? ", one on the pin itself left out" : "", nl,
            js ? il2cpp_array_length(js) : 0);
}
// The hand holds the ring, and the pin itself hangs from it by a hinge without limits
static bool PieceOn(const char* off);  // partner.inc
static void HangPins(Il2CppObject* src, Il2CppObject* go, std::vector<PinHang>& out) {
    if (!NG.jointType || !NG.capType || !NG.mAxis || !NG.mCenter || !H.transformType || !PieceOn("PINHANG_OFF")) return;
    void *js = GetComponentsDeep(src, NG.jointType), *cs = GetComponentsDeep(src, NG.capType), *a = GetComponentsDeep(src, H.transformType), *b = GetComponentsDeep(go, H.transformType);
    const uint32_t nj = js ? il2cpp_array_length(js) : 0, nc = cs ? il2cpp_array_length(cs) : 0, na = a ? il2cpp_array_length(a) : 0;
    if (!b || il2cpp_array_length(b) != na) return;
    for (uint32_t i = 0; i < nj && i < 4; i++) {
        Il2CppObject *j = (Il2CppObject*)ArrayAt(js, i), *t = UAlive(j) ? CallObj0(H.mCompTransform, j) : nullptr, *mine = nullptr, *cap = nullptr;
        for (uint32_t k = 1; k < na && !mine; k++) if ((Il2CppObject*)ArrayAt(a, k) == t) mine = (Il2CppObject*)ArrayAt(b, k);  // 0: the pin's root, that hangs from nothing
        for (uint32_t k = 0; k < nc && !cap; k++) if (Il2CppObject* c = (Il2CppObject*)ArrayAt(cs, k)) if (UAlive(c) && CallObj0(H.mCompTransform, c) == t) cap = c;
        Il2CppObject *x = UAlive(mine) && cap ? SafeInvoke(NG.mAxis, j, nullptr, "looking at a pin's hinge") : nullptr;
        if (!x) continue;
        PinHang h;
        memcpy(&h.axis, (char*)x + 0x10, sizeof(float) * 3);
        if (!(x = SafeInvoke(NG.mCenter, cap, nullptr, "looking at a pin"))) continue;
        memcpy(&h.dir, (char*)x + 0x10, sizeof(float) * 3);
        const float l = sqrtf(VDot(h.axis, h.axis));
        if (!(l > 0.5f && l < 2.f)) continue;
        h.axis = {h.axis.x / l, h.axis.y / l, h.axis.z / l};
        h.dir = VAdd(h.dir, h.axis, -VDot(h.dir, h.axis));
        const float d = sqrtf(VDot(h.dir, h.dir));
        if (!(d > 0.002f && d < 0.2f)) continue;
        h.dir = {h.dir.x / d, h.dir.y / d, h.dir.z / d}, h.len = 1.45f * d;  // a rod turns more slowly than a weight at its middle
        const Pose rel = PoseRel(GoPose(go), ReadPose(mine));
        h.rest = {rel.qx, rel.qy, rel.qz, rel.qw}, h.t = il2cpp_gchandle_new(mine, false);
        out.push_back(h);
    }
}
static void HangStep(PinHang& h, const Pose& root, float dt) {
    Il2CppObject* t = il2cpp_gchandle_get_target(h.t);
    if (!UAlive(t)) return;
    const Vec3 to = GetPos(t);
    const Quat base = QMul({root.qx, root.qy, root.qz, root.qw}, h.rest);
    const Vec3 axis = QRot(base, h.axis), u0 = QRot(base, h.dir);
    if (!h.have || Dist2(to, h.at) > 1.f) h.have = true, h.at = to, h.p = VAdd(to, u0, h.len), h.v = {};
    const int steps = 1 + (int)(dt / 0.003f);
    const float s = dt / steps;
    const Vec3 from = h.at, way = VAdd(to, from, -1.f), vh = dt > 0 ? Vec3{way.x / dt, way.y / dt, way.z / dt} : Vec3{};
    for (int i = 1; i <= steps && dt > 0; i++) {
        const Vec3 hinge = VAdd(from, way, (float)i / steps);
        h.v.y -= 9.81f * s;
        Vec3 d = VAdd(VAdd(h.p, h.v, s), hinge, -1.f);
        d = VAdd(d, axis, -VDot(d, axis));
        const float l = sqrtf(VDot(d, d));
        if (!(l > 1e-5f)) d = VAdd({0, 0, 0}, u0, h.len);
        else d = VAdd({0, 0, 0}, d, h.len / l);
        const Vec3 p = VAdd(hinge, d);
        const Vec3 off = VAdd(VAdd(p, h.p, -1.f), vh, -s);  // how it moves as its hinge sees it: that's what rubs
        h.v = VAdd(vh, off, expf(-s * 4.f) / s), h.p = p;
        if (!(VDot(h.v, h.v) < 900.f)) h.v = vh;
    }
    h.at = to;
    const Vec3 u = VAdd(h.p, to, -1.f), c = {u0.y * u.z - u0.z * u.y, u0.z * u.x - u0.x * u.z, u0.x * u.y - u0.y * u.x};
    const float turn = atan2f(VDot(axis, c), VDot(u0, u)) * 0.5f, k = sinf(turn);
    SetPosRot(t, to, QMul({axis.x * k, axis.y * k, axis.z * k, cosf(turn)}, base));
}
static void EaseTurn(Turn2& t, const Turn2& want, float dt) {
    float k = 1.f - expf(-dt * 20.f);
    t.lo += (want.lo - t.lo) * k, t.hi += (want.hi - t.hi) * k;
}

// ==== a pin while it's being pulled ====
static void SendPart(const HandEntry& e);                       // actions.inc
static void PartHand(HandEntry& e, Il2CppObject* part, int h);
struct MyPull { uint32_t id = 0; uint8_t which = 0; HandEntry last = {}; int ends = 0; double sentAt = -1e9, seen = -1e9; };
static MyPull g_myPull[2];  // left hand, right hand
struct TheirPull { uint32_t id; uint8_t which; double at; Turn2 want, base; GcHandle joint, filter, mesh; bool shaped; };
static std::vector<TheirPull> g_theirPulls;
static bool PinPullOn() {
    static const bool off = TEST_SWITCH("PINPULL_OFF");
    return !off && NG.pinGrab && NG.gpHands && NG.pinPos && NG.pinBody;
}
static Il2CppObject* PinPart(Il2CppObject* o, int which) { return NF<Il2CppObject*>(o, which ? NG.spoonPin : NG.safetyPin); }
static void NotePulls(NetItem& n, Il2CppObject* o, double now) {  // owner
    if (n.nadeKind != ND_HAND || !PinPullOn() || !UAlive(g_netPlayer) || !GroupSession()) return;
    for (int w = 0; w < 2; w++) {
        Il2CppObject* p = PinPart(o, w);
        if (!p || NF<bool>(p, NG.pinPulled)) continue;
        Il2CppObject *gp = RefAt(p, NG.pinGrab), *t = RefAt(p, NG.pinBody);
        int c = 0;
        Il2CppObject* by = UAlive(gp) && UAlive(t) ? ListAt(RefAt(gp, NG.gpHands), 0, &c) : nullptr;
        for (int h = 0; by && h < 2; h++) {
            if (HandOf(g_netPlayer, h) != by) continue;
            MyPull& m = g_myPull[h];
            m.seen = now;
            if (m.id == n.id && m.which == w && now - m.sentAt < 1.0 / 30) break;
            if (m.id != n.id || m.which != w) {
                static int logs = 0;
                if (LogMore(logs, 20)) NLOG("%s: you pull a pin of it with your %s hand: your friend sees the ring on your finger (82)", NN(n), h ? "right" : "left");
            }
            m.id = n.id, m.which = (uint8_t)w, m.sentAt = now, m.ends = 3;
            HandEntry e = {};
            float out = NF<float>(p, NG.pinPos);
            Il2CppObject* wig = NG.wigLimits ? RefAt(p, NG.pinWiggle) : nullptr;
            Turn2 lim = UAlive(wig) ? NF<Turn2>(wig, NG.wigLimits) : Turn2();
            e.id = n.id, e.epoch = n.epoch, e.kind = PK_PIN, e.which = (uint8_t)w, e.flags = out > 0.001f ? PF_OUT : 0;
            e.a[0] = lim.lo, e.a[1] = lim.hi, e.a[2] = out;
            PartHand(e, t, h);
            m.last = e;
            SendPart(e);
        }
    }
}
static void EndPull(TheirPull& p, bool back) {  // back: it's still in; everything as it was
    Il2CppObject *j = p.joint ? il2cpp_gchandle_get_target(p.joint) : nullptr, *f = p.filter ? il2cpp_gchandle_get_target(p.filter) : nullptr,
                 *m = p.mesh ? il2cpp_gchandle_get_target(p.mesh) : nullptr;
    if (UAlive(j)) NF<Turn2>(j, NG.wigLimits) = p.base;
    if (back && p.shaped && UAlive(f) && UAlive(m)) ((void (*)(Il2CppObject*, Il2CppObject*, const MethodInfo*))MethodPtr(NG.mSetMesh))(f, m, NG.mSetMesh);
    for (GcHandle h : {p.joint, p.filter, p.mesh}) if (h) il2cpp_gchandle_free(h);
}
// The friend pulls a pin of their grenade: gives what their hand is on, here
static Il2CppObject* PinPulling(NetItem& n, const HandEntry& e, double now) {
    Il2CppObject* o = PinPullOn() && e.which < 2 ? NadeOf(n) : nullptr;
    Il2CppObject* p = o && n.nadeKind == ND_HAND ? PinPart(o, e.which) : nullptr;
    if (!p) return nullptr;
    size_t i = 0;
    while (i < g_theirPulls.size() && !(g_theirPulls[i].id == n.id && g_theirPulls[i].which == e.which)) i++;
    if (e.flags & PF_END) {
        if (i < g_theirPulls.size()) g_theirPulls[i].at = -1e9;
        return nullptr;
    }
    if (i == g_theirPulls.size()) {
        if (i >= 4) return nullptr;
        TheirPull t = {n.id, e.which, now, {}, {}, 0, 0, 0, false};
        Il2CppObject* j = NG.wigLimits ? RefAt(p, NG.pinWiggle) : nullptr;
        if (UAlive(j)) t.joint = il2cpp_gchandle_new(j, false), t.base = NF<Turn2>(j, NG.wigLimits);
        g_theirPulls.push_back(t);
        static int logs = 0;
        if (LogMore(logs, 20)) NLOG("%s: your friend pulls a pin of it with their %s hand: %s (82)", NN(n), e.hand == 2 ? "right" : "left", t.joint ? "its ring turns to their finger here" : "it has no ring that turns");
    }
    TheirPull& t = g_theirPulls[i];
    t.at = now, t.want = {e.a[0], e.a[1]};
    if (e.flags & PF_OUT && !t.shaped && NG.pinMesh && NG.pinFilter && NG.mGetMesh && NG.mSetMesh) {
        Il2CppObject *f = RefAt(p, NG.pinFilter), *m = RefAt(p, NG.pinMesh), *was = UAlive(f) ? CallObj0(NG.mGetMesh, f) : nullptr;
        if (UAlive(m) && UAlive(was)) {
            t.shaped = true, t.filter = il2cpp_gchandle_new(f, false), t.mesh = il2cpp_gchandle_new(was, false);
            ((void (*)(Il2CppObject*, Il2CppObject*, const MethodInfo*))MethodPtr(NG.mSetMesh))(f, m, NG.mSetMesh);
        }
    }
    return RefAt(p, NG.pinBody);
}
static void HideGo(Il2CppObject* go);  // below
static void PullsFrame(double now, float dt) {
    for (auto& m : g_myPull) {
        if (!m.id || now - m.seen < 0.05) continue;
        if (now - m.sentAt < 1.0 / 30) continue;
        m.last.flags = PF_END, m.sentAt = now;
        SendPart(m.last);
        if (--m.ends <= 0) m.id = 0;
    }
    for (size_t i = 0; i < g_theirPulls.size();) {
        TheirPull& p = g_theirPulls[i];
        NetItem* n = NetById(p.id);
        if (!n || n->mine || now - p.at > 0.3) {
            EndPull(p, n && !(n->fuze.bits & (p.which ? FZ_SPOONPIN : FZ_SAFETY)));
            g_theirPulls.erase(g_theirPulls.begin() + i);
            continue;
        }
        Il2CppObject* j = p.joint ? il2cpp_gchandle_get_target(p.joint) : nullptr;
        if (UAlive(j)) EaseTurn(NF<Turn2>(j, NG.wigLimits), p.want, dt);
        i++;
    }
}
// Falling: what it meets is what the friend's body doesn't go through
static bool PinFalls(ShownPin& s, double now, float dt) {
    if (s.lies) return true;
    s.vel.y -= 9.81f * dt;
    float speed = sqrtf(VDot(s.vel, s.vel)), left = speed * dt;
    if (speed < 1e-4f) return true;
    Vec3 pos = {s.cur.px, s.cur.py, s.cur.pz}, dir = {s.vel.x / speed, s.vel.y / speed, s.vel.z / speed};
    const float size = 0.01f;
    if (g_mSphereCast && g_bodyMask) {
        alignas(8) char hit[96] = {};  // RaycastHit: point, normal, face, distance
        if (((bool (*)(Vec3, float, Vec3, void*, float, int, int, const MethodInfo*))MethodPtr(g_mSphereCast))(pos, size, dir, hit, left + 0.005f, g_bodyMask, 1 /* no triggers */, g_mSphereCast)) {
            Vec3 n;
            float dist;
            memcpy(&n, hit + 12, 12);
            memcpy(&dist, hit + 28, 4);
            if (dist >= 0 && dist <= left + 0.005f && fabsf(VDot(n, n) - 1.f) < 0.1f) {
                left = dist > 0.002f ? dist - 0.002f : 0;
                float in = VDot(s.vel, n);
                if (in < 0) s.vel = VAdd(s.vel, n, -1.3f * in);  // it hardly bounces, and rubs
                Vec3 along = VAdd(s.vel, n, -VDot(s.vel, n));
                s.vel = VAdd(s.vel, along, -0.5f);
                s.lies = n.y > 0.6f && VDot(s.vel, s.vel) < 0.16f;
            }
        }
    }
    pos = VAdd(pos, dir, left);
    if (g_dogFloor == g_dogFloor && !g_bodyMask && pos.y < g_dogFloor + size) pos.y = g_dogFloor + size, s.lies = true;  // no walls known: the floor they stand on
    s.cur.px = pos.x, s.cur.py = pos.y, s.cur.pz = pos.z;
    return s.lies || now - s.looseAt < 5.0;
}
// The look-alike of a pin that's out (src: the pulled pin itself, or the one inside the copy)
static ShownPin* ShowPin(NetItem& n, int which, Il2CppObject* src, int hand, const Pose& rel, bool yours) {
    for (size_t k = 0; k < g_shownPins.size() && g_shownPins.size() >= 8; k++)  // the one lying longest makes room
        if (g_shownPins[k].looseAt > 0) DropShownPin(k), k = g_shownPins.size();
    if (!src || g_shownPins.size() >= 8) return nullptr;
    g_keepSwing = PinSwingOn();
    Il2CppObject* go = MakeVisualCopyOf(src);
    g_keepSwing = false;
    if (!UAlive(go)) return nullptr;
    g_shownPins.push_back({n.id, (uint8_t)which, il2cpp_gchandle_new(go, false), hand, rel, 0, rel});
    ShownPin& s = g_shownPins.back();
    PinLooks(n, src, go, hand, yours);
    if (PinSwingOn()) Swings(src, go, s.swing);
    HangPins(src, go, s.hang);
    s.yours = yours, s.at = NowSec();
    static int logs = 0;
    if (!s.hang.empty() && LogMore(logs, 20)) LOG("the pin hangs from its ring by a hinge and swings here (82)");
    return &s;
}
// 0.48: the friend's hand can be on a pin of the grenade YOU hold, and the game's own Pin.Update pulls it out for that hand
static bool TheirDrawnHand(int h, Il2CppObject* on, Pose* at);  // partner.inc
static bool HandButton(int h, int key, double now);
static int PupWhose(Il2CppObject* hand);  // puppet.inc
static bool PinTaken(NetItem& n, Il2CppObject* o, int which, Il2CppObject* go) {
    void* gps = NG.gpType && NG.gpHands && NG.handSide && PieceOn("PINTAKE_OFF") ? GetComponentsDeep(go, NG.gpType) : nullptr;
    int side = -1, whose = 0;
    for (uint32_t i = 0, c = gps ? il2cpp_array_length(gps) : 0; i < c && i < 4 && side < 0; i++) {
        int k = 0;
        Il2CppObject *gp = (Il2CppObject*)ArrayAt(gps, i), *by = UAlive(gp) ? ListAt(RefAt(gp, NG.gpHands), 0, &k) : nullptr;
        if (UAlive(by)) side = NF<int>(by, NG.handSide) - 2, whose = PupWhose(by);  // a made hand's: 2 + left or right
    }
    if (side != 0 && side != 1) return false;
    Who who(whose);
    Il2CppObject *p = PinPart(o, which), *gp = RefAt(p, NG.pinGrab), *t = RefAt(p, NG.pinBody);
    Pose hand;
    if (!UAlive(gp) || !UAlive(t) || !TheirDrawnHand(side, CallObj0(H.mCompTransform, gp), &hand)) hand = g_smooth[1 + side];
    const Pose rel = PoseRel(hand, ReadPose(t));
    ShownPin* s = ShowPin(n, which, go, side, rel, false);
    if (!s) return false;
    s->given = true;
    DestroyObj(go);
    HeldPin say = {n.id, (uint8_t)which, 0, 2 + side, rel, 0, 0};
    To to(g_who);
    SendPin(say);
    NLOG("your friend pulled a pin out of your %s with their %s hand: it's in it till they open it (82)", NN(n), side ? "right" : "left");
    return true;
}
static void OnPin(Rd& r, NetItem* n, uint32_t id) {
    uint8_t which = r.u8(), hand = r.u8();
    Pose rel = r.pose();
    if (r.bad || which > 1 || !SanePose(&rel) || !PinsOn()) return;
    size_t i = 0;
    while (i < g_shownPins.size() && !(g_shownPins[i].id == id && g_shownPins[i].which == which)) i++;
    if (hand == 2 || hand == 3) {  // you pulled it out of the grenade they hold
        Il2CppObject* o = n && !n->mine && i == g_shownPins.size() ? NadeOf(*n) : nullptr;
        if (!o || !ShowPin(*n, which, PinOut(*n, o, which), hand - 2, rel, true)) return;
        NLOG("you pulled a pin out of your friend's %s: it's in your %s hand till you open it (82)", NN(*n), hand == 3 ? "right" : "left");
        return;
    }
    if (hand > 1) {
        static const bool off = TEST_SWITCH("PINFALL_OFF");
        if (i == g_shownPins.size() || g_shownPins[i].looseAt > 0) return;
        ShownPin& s = g_shownPins[i];
        if (off) {
            DropShownPin(i);
            return;
        }
        if (!s.placed) s.cur = PoseMul(g_smooth[1 + s.hand], s.rel), s.vel = {0, 0, 0}, s.placed = true;  // both came at once
        s.looseAt = NowSec(), s.lies = false;
        float v = sqrtf(VDot(s.vel, s.vel));
        if (v > 8.f) s.vel = {s.vel.x * 8 / v, s.vel.y * 8 / v, s.vel.z * 8 / v};
        static int logs = 0;
        if (LogMore(logs, 20)) LOG("your friend let go of the pin: it falls (%.1f m/s) and lies there for %.0f s (82)", v, kPinLies);
        return;
    }
    if (i == g_shownPins.size()) {
        Il2CppObject* o = n ? NadeOf(*n) : nullptr;
        if (!o || !ShowPin(*n, which, PinOut(*n, o, which), hand, rel, false)) return;
        i = g_shownPins.size() - 1;
    }
    ShownPin& s = g_shownPins[i];
    if (s.looseAt > 0) s.placed = false;  // picked up again
    s.hand = hand, s.rel = rel, s.at = NowSec(), s.looseAt = 0;
}
static void PinsFrame(double now) {
    if (g_pinsLevel != g_netLevel) {
        g_pinsLevel = g_netLevel;
        for (auto& p : g_heldPins) il2cpp_gchandle_free(p.go);
        g_heldPins.clear();
        while (!g_shownPins.empty()) DropShownPin(0);
    }
    for (size_t i = 0; i < g_heldPins.size();) {
        HeldPin& p = g_heldPins[i];
        Il2CppObject* go = il2cpp_gchandle_get_target(p.go);
        int hand = -1;
        for (int h = 0; h < 2 && hand < 0 && UAlive(go) && g_netPlayer; h++) {
            Il2CppObject* ih = HandOf(g_netPlayer, h);
            Il2CppObject* in = UAlive(ih) ? *(Il2CppObject**)((char*)ih + IT.offHoldInteractable) : nullptr;
            if (UAlive(in) && CallObj0(H.mCompGameObject, in) == go) hand = h;
        }
        Pose rel = hand < 0 ? p.rel : DrawnInHand(hand, GoTr(go));
        const Pose& o = p.rel;  // more than 4 mm or 5 degrees: a held thing always trembles a little
        bool moved = (rel.px - o.px) * (rel.px - o.px) + (rel.py - o.py) * (rel.py - o.py) + (rel.pz - o.pz) * (rel.pz - o.pz) > 1.6e-5f ||
                     fabsf(rel.qx * o.qx + rel.qy * o.qy + rel.qz * o.qz + rel.qw * o.qw) < 0.999f;
        // it slides into place in the hand first; and said again now and then, for a friend who just came
        if (hand != p.hand || (hand >= 0 && now - p.sentAt > (moved ? 0.1 : 2.0))) {
            if (hand >= 0 && p.hand < 0) p.since = now;
            if (hand != p.hand && p.hand < 0) NLOG("the pin you pulled is in your %s hand: your friend sees it there (82)", hand ? "right" : "left");
            else if (hand < 0) NLOG("you let go of the pin after %.1f s: your friend sees it fall (82)", now - p.since);
            p.hand = hand, p.rel = rel, p.sentAt = now;
            if (GroupSession()) SendPin(p);
        }
        if (UAlive(go)) { i++; continue; }
        il2cpp_gchandle_free(p.go);
        g_heldPins.erase(g_heldPins.begin() + i);
    }
    static double last = 0;
    float dt = (float)(now - last);
    last = now;
    if (!(dt > 0)) dt = 0;
    if (dt > 0.05f) dt = 0.05f;
    PullsFrame(now, dt);
    for (size_t i = 0; i < g_shownPins.size();) {
        ShownPin& s = g_shownPins[i];
        Who who(s.who);
        Il2CppObject* go = il2cpp_gchandle_get_target(s.go);
        if (s.yours && !(s.looseAt > 0) && !HandButton(s.hand, 4, now) && !HandButton(s.hand, 5, now)) {  // your hand is open
            s.looseAt = now, s.lies = false;
            HeldPin say = {s.id, s.which, 0, -1, s.rel, 0, 0};
            if (GroupSession()) SendPin(say);
            NLOG("you let go of the pin of your friend's grenade after %.1f s: they see it fall (82)", now - s.at);
        }
        const bool loose = s.looseAt > 0;
        if (!UAlive(go) || !PeerLive() || (loose ? now - s.looseAt > kPinLies || !PinFalls(s, now, dt) : !s.yours && !s.given && now - s.at > 6.0)) {
            DropShownPin(i);
            continue;
        }
        // 0.49 (W9): in the hand of a friend who isn't drawn just now (burst, in the grinder): not seen either
        static const bool pinOff = TEST_SWITCH("PINHIDE_OFF");
        if (!pinOff && !loose && !s.yours && g_friendHidden) {
            static int logs = 0;
            if (GoActive(go) && LogMore(logs, 20)) LOG("the pin in your friend's hand goes out of sight with them (W9)");
            HideGo(go), s.placed = false, i++;
            continue;
        }
        if (!loose) {
            Pose at = PoseMul(s.yours && UAlive(g_netPlayer) ? ReadHandPose(g_netPlayer, s.hand, s.hand ? U.mPlayerRight : U.mPlayerLeft) : g_smooth[1 + s.hand], s.rel);
            if (!s.placed) s.vel = {0, 0, 0};
            else if (dt > 0) {  // how fast the hand moves, over about a twentieth of a second
                Vec3 v = {(at.px - s.cur.px) / dt, (at.py - s.cur.py) / dt, (at.pz - s.cur.pz) / dt};
                s.vel = VAdd(s.vel, VAdd(v, s.vel, -1.f), 1.f - expf(-dt * 20.f));
            }
            s.cur = at, s.placed = true;
        }
        for (auto& w : s.swing) {
            Il2CppObject* j = il2cpp_gchandle_get_target(w.joint);
            if (UAlive(j)) EaseTurn(NF<Turn2>(j, NG.wigLimits), loose ? w.base : w.held[s.hand & 1], dt);
        }
        const Pose& w = s.cur;
        SetPosRot(CallObj0(U.mGoGetTransform, go), {w.px, w.py, w.pz}, {w.qx, w.qy, w.qz, w.qw});
        if (!s.lies) for (auto& k : s.hang) HangStep(k, w, dt);
        if (!GoActive(go)) SetActive(go, true);
        i++;
    }
}

// Owner, every frame: what was done to it, told when it changes
static void WatchNade(NetItem& n, double now) {
    Il2CppObject* o = NadeOf(n);
    if (!o) return;
    n.nadePos = GoPose(KeyGo(n.key));
    ReadFuze(n, o, now);
    NotePins(n, o);
    NotePulls(n, o, now);
    if (n.fuze.bits == n.fuzeSent || (!n.fuze.bits && n.fuzeSent == 0xFFFF)) return;
    n.fuzeSent = n.fuze.bits;
    SendFuze(n);
    NLOG("your %s: %s", NN(n), FuzeText(n.fuze).c_str());
}
static void HideGo(Il2CppObject* go) {
    if (UAlive(go) && GoActive(go)) SetActive(go, false);
}
// What isn't on it any more, taken off here as well
static bool UnderT(Il2CppObject* t, Il2CppObject* parent) {
    return UAlive(t) && UAlive(parent) && ((bool (*)(Il2CppObject*, Il2CppObject*, const MethodInfo*))MethodPtr(IT.mIsChildOf))(t, parent, IT.mIsChildOf);
}
static void HidePinBody(NetItem& n, Il2CppObject* o, Il2CppObject* p, Il2CppObject* otherPin, bool otherOut) {
    static const bool off = TEST_SWITCH("NADEPIN_OFF");
    if (off || !NG.pinBody || !IT.mIsChildOf) return;
    Il2CppObject* t = NF<Il2CppObject*>(p, NG.pinBody);
    Il2CppObject* me = UAlive(t) ? CallObj0(H.mCompTransform, o) : nullptr;
    if (!UAlive(me) || t == me || UnderT(me, t) || UnderT(NF<Il2CppObject*>(o, NG.spoonT), t)) return;
    if (otherPin && !otherOut && UnderT(NF<Il2CppObject*>(otherPin, NG.pinBody), t)) return;
    Il2CppObject* go = CallObj0(H.mCompGameObject, t);
    if (!UAlive(go) || !GoActive(go)) return;
    SetActive(go, false);
    if (LogMore(NG.pinBodyLogs, 20)) NLOG("your friend's %s: its pin is out of it here too (82)", NN(n));
}
static void ShowFuze(NetItem& n, Il2CppObject* o) {
    if (n.nadeKind != ND_HAND) return;
    auto pin = [&](int bit, size_t at, int otherBit, size_t other) {
        Il2CppObject* p = n.fuze.bits & bit ? NF<Il2CppObject*>(o, at) : nullptr;
        if (!p) return;
        HideGo(NF<Il2CppObject*>(p, NG.pinIn)), HideGo(NF<Il2CppObject*>(p, NG.pinOut));
        HidePinBody(n, o, p, NF<Il2CppObject*>(o, other), (n.fuze.bits & otherBit) != 0);
    };
    pin(FZ_SAFETY, NG.safetyPin, FZ_SPOONPIN, NG.spoonPin);
    pin(FZ_SPOONPIN, NG.spoonPin, FZ_SAFETY, NG.safetyPin);
    Il2CppObject* c = n.fuze.bits & FZ_CAP ? NF<Il2CppObject*>(o, NG.cap) : nullptr;
    if (c) HideGo(NF<Il2CppObject*>(c, NG.capOn)), HideGo(NF<Il2CppObject*>(c, NG.capOff));
    if (n.fuze.bits & FZ_RIBBON) HideGo(NF<Il2CppObject*>(o, NG.ribbonOn)), HideGo(NF<Il2CppObject*>(o, NG.ribbonOff));
    Il2CppObject* t = n.fuze.bits & FZ_SPOON ? NF<Il2CppObject*>(o, NG.spoonT) : nullptr;
    // the one whose lever flew off here has it lying somewhere by now: not part of this any more
    if (UAlive(t) && IT.mIsChildOf && ((bool (*)(Il2CppObject*, Il2CppObject*, const MethodInfo*))MethodPtr(IT.mIsChildOf))(
                                          t, CallObj0(H.mCompTransform, o), IT.mIsChildOf)) HideGo(CallObj0(H.mCompGameObject, t));
}

static void MarkHarmless(Il2CppObject* o, size_t source, bool hurts = false);  // below
// Follower: it looks like theirs and does nothing by itself
static void FollowNade(NetItem& n) {
    // A nanite grenade goes off when it's shot (its OnHit; called through an interface, so it can't be swapped): ours did, here
    if (n.nadeKind == ND_NANITE && n.nade && !n.setOffSent) {
        Il2CppObject* s = il2cpp_gchandle_get_target(n.nade);
        if (s && NF<bool>(s, NG.k[ND_NANITE].done)) {
            n.setOffSent = true;
            SendSmall(NM_SETOFF, n.id, n.epoch);
            NLOG("you set off your friend's %s: theirs goes off", NN(n));
        }
    }
    Il2CppObject* o = NadeOf(n);
    if (!o || n.nadeShown) return;
    n.nadeShown = true;
    if (n.nadeKind == ND_NANITE) {  // going off here, it does nothing: what it does comes from theirs
        if (NG.srcSize && n.nadeSrc.empty()) n.nadeSrc.assign((char*)o + NG.k[ND_NANITE].source, NG.srcSize);
        if (NG.boomOk) MarkHarmless(o, NG.k[ND_NANITE].source);
        return;
    }
    if (n.nadeKind == ND_HAND) NF<bool>(o, NG.lit) = false;  // so that an impact doesn't set it off either
    else {
        if (NG.mStopAll) SafeInvoke(NG.mStopAll, o, nullptr, "stopping a grenade's countdown");
        NF<bool>(o, NG.k[ND_TECH].active) = false;
    }
    ShowFuze(n, o);
}
// It's the friend's from now on: they carry on from where it is now
static void LoseNade(NetItem& n) {
    Il2CppObject* o = NadeOf(n);
    if (!o) return;
    ReadFuze(n, o, NowSec());
    if (n.fuze.bits && GroupSession()) SendFuze(n);  // they may have grabbed it before they heard: OnFuze
    n.nadeShown = false;
    FollowNade(n);
}
// Going off this very moment: nobody can take it any more
static bool NadeGoingOff(NetItem& n) {
    Il2CppObject* o = NadeOf(n);
    return o && n.nadeKind == ND_HAND && NF<bool>(o, NG.k[ND_HAND].done);
}

// The friend's grenade becomes yours, as it is
static void TakeNade(NetItem& n) {
    Il2CppObject* o = NadeOf(n);
    if (!o) return;
    const NetItem::Fuze& f = n.fuze;
    n.fuzeSent = f.bits;
    n.nadeShown = false;
    if (n.nadeKind == ND_NANITE) {  // yours now: its own damage again
        if (n.nadeSrc.size() == NG.srcSize && NG.srcSize) memcpy((char*)o + NG.k[ND_NANITE].source, n.nadeSrc.data(), NG.srcSize);
        n.nadeSrc.clear();
        return;
    }
    // a quarter of a second at least: if it went off in their game just now, that gets here first
    float gone = (float)(NowSec() - f.at), left = f.timer - gone;
    if (left < 0.25f) left = 0.25f;
    if (n.nadeKind == ND_HAND) {
        Il2CppObject *a = NF<Il2CppObject*>(o, NG.safetyPin), *b = NF<Il2CppObject*>(o, NG.spoonPin), *c = NF<Il2CppObject*>(o, NG.cap);
        if (a && f.bits & FZ_SAFETY) NF<bool>(a, NG.pinPulled) = true;
        if (b && f.bits & FZ_SPOONPIN) NF<bool>(b, NG.pinPulled) = true;
        if (c && f.bits & FZ_CAP) NF<bool>(c, NG.capGone) = true;
        if (f.bits & FZ_RIBBON) NF<bool>(o, NG.ribbonGone) = true;
        if (f.bits & FZ_SPOON) NF<bool>(o, NG.spoonGone) = true;
        NF<float>(o, NG.spoonRot) = f.spoon;
        if (f.bits & FZ_LIT) {
            NF<float>(o, NG.timer) = left;
            NF<float>(o, NG.impact) = f.impact > gone ? f.impact - gone : 0.f;
            NF<bool>(o, NG.lit) = true;
        }
        ShowFuze(n, o);
    } else {
        if (f.bits & FZ_LIT && NG.k[ND_TECH].mActivate && !NF<bool>(o, NG.k[ND_TECH].active)) {  // it reads how long once, when it starts counting
            float& cd = NF<float>(o, NG.k[ND_TECH].countdown);
            float whole = cd;
            cd = left;
            SafeCall(NG.k[ND_TECH].mActivate, o, nullptr, "a grenade that's counting already");
            cd = whole;
            n.litAt = NowSec() - (whole - left);
        }
    }
    if (f.bits) NLOG("you have %s as it was: %s%s", NN(n), FuzeText(f).c_str(), f.bits & FZ_LIT ? " and counting" : "");
}

static void OnFuze(Rd& r, NetItem& n) {
    NetItem::Fuze f;
    f.bits = r.u8();
    f.timer = r.f(), f.impact = r.f(), f.spoon = r.f();
    if (r.bad || !isfinite(f.timer) || !isfinite(f.impact) || !isfinite(f.spoon)) return;
    f.at = NowSec();
    if (!n.mine) {
        n.fuze = f;
        n.nadeShown = false;
        NLOG("your friend's %s: %s", NN(n), FuzeText(f).c_str());
        return;
    }
    // You grabbed it before you heard what they had done to it
    Il2CppObject* o = NadeOf(n);
    if (!o) return;
    ReadFuze(n, o, f.at);
    NetItem::Fuze was = n.fuze;
    // the news that it was lit can be a second on its way; counting from when it came is too long
    const bool late = f.bits & was.bits & FZ_LIT && f.timer < was.timer - 0.1f;
    if (!(f.bits & ~was.bits) && !late) return;
    if (late && n.nadeKind == ND_TECH) {  // its countdown reads the time once: started anew
        if (NG.mStopAll) SafeInvoke(NG.mStopAll, o, nullptr, "stopping a grenade's countdown");
        NF<bool>(o, NG.k[ND_TECH].active) = false;
    }
    n.fuze = f;
    n.fuze.bits |= was.bits;
    if (was.bits & FZ_LIT && (!(f.bits & FZ_LIT) || was.timer < f.timer)) n.fuze.timer = was.timer, n.fuze.impact = was.impact;
    if (!(f.bits & FZ_SPOON)) n.fuze.spoon = was.spoon;
    TakeNade(n);
}

typedef void (*NadeUpdateFn)(Il2CppObject*, const MethodInfo*);
static NadeUpdateFn orig_NadeUpdate = nullptr;
static void hk_NadeUpdate(Il2CppObject* self, const MethodInfo* mi) {
    for (auto& n : g_net)
        if (!n.mine && n.nadeKind == ND_HAND && n.nade && il2cpp_gchandle_get_target(n.nade) == self) return;
    orig_NadeUpdate(self, mi);
}

// ==== it goes off ====

// Was it an enemy's doing?
static bool EnemysDoing(Il2CppObject* o, size_t source) {
    uint64_t who = 0;
    if (source) memcpy(&who, (char*)o + source, 8);
    return who && g_myEntity && who != g_myEntity && !EntitySlot(who);
}

// Owner: your item is gone
static void TellBoom(NetItem& n) {
    Il2CppObject* o = NG.ok && n.nade ? il2cpp_gchandle_get_target(n.nade) : nullptr;
    if (!o || n.nadeKind < 0 || !NF<bool>(o, NG.k[n.nadeKind].done)) return;
    Wr w;
    w.u8(NM_BOOM);
    w.u32(n.id);
    w.u32(n.epoch);
    w.u32(g_netLevel);
    w.pose(n.nadePos);
    w.u8(EnemysDoing(o, NG.k[n.nadeKind].source));
    MsgSend(w.s);
    NLOG("your %s went off", NN(n));
}

static const char kHarmless[] = "H3COOP-HARMLESS";
static uint8_t g_boomSource[0x200];  // the last friend's grenade's damage source (its blast starts a frame later)
static bool g_boomSourceSet = false;
static int g_boomWho = 1;  // whose it was
// hurts: the player here is hurt by it, PvP or not (an enemy's doing)
static const size_t kHurtsAt = 2 + sizeof(kHarmless);
static void MarkHarmless(Il2CppObject* o, size_t source, bool hurts) {  // nobody's, under a name of ours (a FixedString: length, then text)
    char* s = (char*)o + source;
    memset(s, 0, NG.srcSize);
    *(uint16_t*)(s + NG.srcName) = (uint16_t)(sizeof(kHarmless) - 1);
    memcpy(s + NG.srcName + 2, kHarmless, sizeof(kHarmless) - 1);
    s[NG.srcName + kHurtsAt] = hurts;
}
// The explosion hands its source on to everything in it, then each part goes off in its Start
static bool MakeBlastHarmless(Il2CppObject* self, int k) {
    const char* s = (const char*)self + NG.b[k].source + NG.srcName;
    if (!NG.boomOk || *(const uint16_t*)s != sizeof(kHarmless) - 1 || memcmp(s + 2, kHarmless, sizeof(kHarmless) - 1)) return false;
    if (k == BK_FRAG) {
        NF<int>(self, NG.b[k].zero[0]) = 0;       // fragments
        NF<float>(self, NG.b[k].zero[1]) = 0.f;   // what's hit without a fragment of its own
        NF<float>(self, NG.b[k].zero[2]) = 0.f;   // none, and nowhere
    } else {
        NF<bool>(self, NG.b[k].zero[0]) = false;  // the pressure wave pushes, but hurts nobody
    }
    return true;
}
// The friend's blast once more
static bool PvpOn();                // pvp.inc: do both want it?
static bool PvpSafe();              // ...just back on your feet?
static float PvpHealth();
static void PvpBlast(float before);  // ...their blast hurt you
static void BlastHurtsYou(Il2CppObject* self) {
    Who who(g_boomWho);
    if (!NG.mForceExplode || !NG.forceMask || !NG.forceSound) return;
    static const bool always = TEST_SWITCH("BLASTPVP_OFF");
    const bool enemys = ((const char*)self + NG.b[BK_FORCE].source + NG.srcName)[kHurtsAt] != 0;
    static int spared = 0;
    if (!enemys && !always && !PvpOn()) {
        if (LogMore(spared, 20)) LOG("your friend's explosion: it doesn't hurt you, PvP is off (17)");
        return;
    }
    if (!enemys && PvpSafe()) return;
    const float health = PvpHealth();
    int mask = NF<int>(self, NG.forceMask);
    uint8_t sound[16];
    memcpy(sound, (char*)self + NG.forceSound, 16);
    NF<int>(self, NG.forceMask) = 0;
    memset((char*)self + NG.forceSound, 0, 16);
    NF<bool>(self, NG.b[BK_FORCE].zero[0]) = true;
    char* src = (char*)self + NG.b[BK_FORCE].source;
    if (g_boomSourceSet) memcpy(src, g_boomSource, NG.srcSize);  // what the game says hurt you: the friend's grenade
    bool ok = SafeCall(NG.mForceExplode, self, nullptr, "your friend's explosion reaching you");
    if (!enemys) PvpBlast(health);
    NF<bool>(self, NG.b[BK_FORCE].zero[0]) = false;
    if (g_boomSourceSet) MarkHarmless(self, NG.b[BK_FORCE].source, enemys);
    NF<int>(self, NG.forceMask) = mask;
    memcpy((char*)self + NG.forceSound, sound, 16);
    if (ok && LogMore(NG.hurtYou, 20)) LOG("your friend's explosion: if you were near it, it hurt you (only you)");
}

static void OnBoom(Rd& r, NetItem& n) {
    Pose at = r.pose();
    const bool enemys = r.u8() != 0;
    if (r.bad) return;
    uint32_t id = n.id;
    bool mine = n.mine, shown = false;
    Il2CppObject *o = NadeOf(n), *go = UAlive(n.key) ? KeyGo(n.key) : nullptr;
    if (o && NG.boomOk && NG.k[n.nadeKind].mExplode && !n.setOffSent) {  // set off here: it was shown already
        Il2CppObject* tr = KeyTransform(n.key);
        if (UAlive(tr) && !mine) SetPosRot(tr, {at.px, at.py, at.pz}, {at.qx, at.qy, at.qz, at.qw});
        g_boomSourceSet = NG.srcSize <= sizeof(g_boomSource), g_boomWho = g_who;
        if (g_boomSourceSet) {
            if (n.nadeSrc.size() == NG.srcSize) memcpy(g_boomSource, n.nadeSrc.data(), NG.srcSize);  // the copy carries a harmless one
            else memcpy(g_boomSource, (char*)o + NG.k[n.nadeKind].source, NG.srcSize);
        }
        MarkHarmless(o, NG.k[n.nadeKind].source, enemys);
        NF<bool>(o, NG.k[n.nadeKind].done) = n.nadeKind == ND_HAND;  // the others ask it themselves whether they did already
        shown = SafeCall(NG.k[n.nadeKind].mExplode, o, nullptr, "your friend's grenade going off");
    }
    NLOG("your friend's %s went off%s", NN(n), shown ? "" : " (it only disappears here)");
    if (mine && UAlive(go)) DestroyLater(go);  // you had just reached for it
    RemoveNet(id, true);
}

// Owner: the friend shot the copy of your nanite grenade
static void OnSetOff(NetItem& n) {
    Il2CppObject* o = NadeOf(n);
    if (!o || n.nadeKind != ND_NANITE || NF<bool>(o, NG.k[ND_NANITE].done) || !NG.k[ND_NANITE].mExplode) return;
    n.nadePos = GoPose(KeyGo(n.key));
    bool ok = SafeCall(NG.k[ND_NANITE].mExplode, o, nullptr, "setting off your grenade");
    NLOG("your friend set off your %s%s", NN(n), ok ? "" : " (it didn't go off)");
}

typedef void (*BlastStartFn)(Il2CppObject*, const MethodInfo*);
static BlastStartFn orig_BlastStart[BK_KINDS] = {nullptr, nullptr};
template <int K> static void hk_BlastStart(Il2CppObject* self, const MethodInfo* mi) {
    if (self) BlastForget(self, K == BK_FRAG);  // handbody.inc
    bool shown = self && MakeBlastHarmless(self, K);
    orig_BlastStart[K](self, mi);
    if (shown && K == BK_FORCE) BlastHurtsYou(self);
}

static void InstallNades() {
    Il2CppClass *G = FindClass("Footlong", "HandGrenade"), *T = FindClass("Footlong", "TechGrenade"), *N = FindClass("Footlong", "NaniteGrenade"),
                *DS = FindClass("Footlong.Content", "DamageSource");
    if (G) {
        NG.safetyPin = FieldOff(G, "safetyPin"), NG.spoonPin = FieldOff(G, "spoonPin"), NG.cap = FieldOff(G, "cap");
        NG.spoonT = FieldOff(G, "spoonTransform"), NG.ribbonOn = FieldOff(G, "ribbonPinObjectAttached"), NG.ribbonOff = FieldOff(G, "ribbonPinObjectDetached");
        NG.lit = FieldOff(G, "fuzeEngaged"), NG.timer = FieldOff(G, "timerFuzeTimer"), NG.impact = FieldOff(G, "impactFuzeTimer");
        NG.spoonGone = FieldOff(G, "spoonDetached"), NG.spoonRot = FieldOff(G, "spoonRotation"), NG.ribbonGone = FieldOff(G, "ribbonPinDetached");
        if (Il2CppClass* P = FieldClass(G, "safetyPin")) NG.pinPulled = FieldOff(P, "_pulled"), NG.pinIn = FieldOff(P, "objectUnpulled"), NG.pinOut = FieldOff(P, "objectPulled"), NG.pinBody = FieldOff(P, "transform");
        if (Il2CppClass* P = FieldClass(G, "safetyPin")) {
            NG.pinGrab = FieldOff(P, "grabPoint"), NG.pinWiggle = FieldOff(P, "ringWiggleJoint"), NG.pinFilter = FieldOff(P, "meshFilter"), NG.pinMesh = FieldOff(P, "meshWhenPulled");
            NG.pinPos = FieldOff(P, "_posNrm");
        }
        if (Il2CppClass* W = FindClass("Footlong", "WiggleJoint")) NG.wigType = TypeObj(W), NG.wigLimits = FieldOff(W, "angleLimits");
        if (Il2CppClass* L = FindClass("Footlong", "GrabPointWiggleJointLimit"))
            NG.limType = TypeObj(L), NG.limJoint = FieldOff(L, "_wiggleJoint"), NG.limRight = FieldOff(L, "_limitWhenHeldRight"), NG.limLeft = FieldOff(L, "_limitWhenHeldLeft");
        if (Il2CppClass* GP = FindClass("Footlong", "GrabPoint")) NG.gpHands = FieldOff(GP, "holdingHands"), NG.gpType = TypeObj(GP);
        if (Il2CppClass* IH = FindClass("Footlong", "InteractionHand")) NG.handSide = FieldOff(IH, "xrHand");
        if (Il2CppClass* MF = FindClass("UnityEngine", "MeshFilter")) NG.mGetMesh = FindMethod(MF, "get_sharedMesh", 0), NG.mSetMesh = FindMethod(MF, "set_sharedMesh", 1);
        if (Il2CppClass* J = FindClass("UnityEngine", "Joint")) NG.jointType = TypeObj(J), NG.mAxis = FindMethod(J, "get_axis", 0);
        if (Il2CppClass* CC = FindClass("UnityEngine", "CapsuleCollider")) NG.capType = TypeObj(CC), NG.mCenter = FindMethod(CC, "get_center", 0);
        LOG("a grenade's pin: %s, its ring %s (82)", PinPullOn() ? "seen while it's pulled" : "seen only once it's out", PinSwingOn() ? "swings" : "doesn't swing");
        if (Il2CppClass* C = FieldClass(G, "cap")) NG.capGone = FieldOff(C, "detached"), NG.capOn = FieldOff(C, "objectAttached"), NG.capOff = FieldOff(C, "objectDetached");
        bool all = NG.safetyPin && NG.spoonPin && NG.cap && NG.spoonT && NG.ribbonOn && NG.ribbonOff && NG.lit && NG.timer && NG.impact && NG.spoonGone &&
                   NG.spoonRot && NG.ribbonGone && NG.pinPulled && NG.pinIn && NG.pinOut && NG.capGone && NG.capOn && NG.capOff;
        size_t done = FieldOff(G, "detonated"), src = FieldOff(G, "damageSource");
        const MethodInfo* up = FindMethod(G, "Update", 0);
        if (all && done && src && up && MethodPtr(up)) SwapMethodPtr(up, (void*)hk_NadeUpdate, (void**)&orig_NadeUpdate);
        if (orig_NadeUpdate) NG.k[ND_HAND] = {TypeObj(G), done, src, 0, 0, FindMethod(G, "Explode", 0), nullptr};
    }
    if (T) {
        size_t done = FieldOff(T, "exploded"), src = FieldOff(T, "damageSource"), act = FieldOff(T, "<Activated>k__BackingField"), cd = FieldOff(T, "countdownDuration");
        if (done && src && act && cd) NG.k[ND_TECH] = {TypeObj(T), done, src, act, cd, FindMethod(T, "Explode", 0), FindMethod(T, "Activate", 0)};
    }
    if (N) {
        size_t done = FieldOff(N, "exploded"), src = FieldOff(N, "damageSource");
        if (done && src) NG.k[ND_NANITE] = {TypeObj(N), done, src, 0, 0, FindMethod(N, "Explode", 0), nullptr};
    }
    if (Il2CppClass* MB = FindClass("UnityEngine", "MonoBehaviour")) NG.mStopAll = FindMethod(MB, "StopAllCoroutines", 0);
    if (!NG.mStopAll) NG.k[ND_TECH].type = nullptr;  // its countdown couldn't be stopped here: each game's own, as before
    NG.ok = NG.k[ND_HAND].type || NG.k[ND_TECH].type || NG.k[ND_NANITE].type;
    // going off without doing damage: only if both kinds of damage can be taken away
    size_t nm = DS ? FieldOff(DS, "name") : 0, wn = DS ? FieldOff(DS, "weaponName") : 0;
    Il2CppClass *Fr = FindClass("Footlong", "FragExplosion"), *Fo = FindClass("Footlong", "ForceExplosion");
    const MethodInfo *m1 = Fr ? FindMethod(Fr, "Start", 0) : nullptr, *m2 = Fo ? FindMethod(Fo, "Start", 0) : nullptr;
    if (nm >= 0x10 && wn == nm + 0x80 && m1 && m2 && MethodPtr(m1) && MethodPtr(m2)) {  // a FixedString128 is 0x80 long; a struct's fields count from 0x10
        NG.srcName = nm - 0x10, NG.srcSize = wn - 0x10 + 0x80;
        NG.b[BK_FRAG] = {TypeObj(Fr), FieldOff(Fr, "damageSource"), {FieldOff(Fr, "projectileCount"), FieldOff(Fr, "virtualFragmentAmount"), FieldOff(Fr, "virtualFragmentRadius")}};
        NG.b[BK_FORCE] = {TypeObj(Fo), FieldOff(Fo, "damageSource"), {FieldOff(Fo, "DoesOverpressureDamage"), 1, 1}};
        NG.forceMask = FieldOff(Fo, "forceLayerMask"), NG.forceSound = FieldOff(Fo, "sound"), NG.mForceExplode = FindMethod(Fo, "Explode", 0);
        if (!NG.forceMask || !NG.forceSound || !NG.mForceExplode) LOG("grenades: the friend's explosions can't hurt you (ForceExplosion changed)");
        bool all = true;
        for (auto& b : NG.b) all = all && b.source && b.zero[0] && b.zero[1] && b.zero[2];
        if (NG.ok && all) {
            SwapMethodPtr(m1, (void*)hk_BlastStart<BK_FRAG>, (void**)&orig_BlastStart[BK_FRAG]);
            SwapMethodPtr(m2, (void*)hk_BlastStart<BK_FORCE>, (void**)&orig_BlastStart[BK_FORCE]);
            NG.boomOk = orig_BlastStart[BK_FRAG] && orig_BlastStart[BK_FORCE];
        }
    }
    LOG("grenades: pins, caps and fuses %s (%s%s%s), explosions %s", NG.ok ? "shared" : "not shared (something wasn't found)", NG.k[ND_HAND].type ? "hand " : "",
        NG.k[ND_TECH].type ? "tech " : "", NG.k[ND_NANITE].type ? "nanite" : "", NG.boomOk ? (NG.mForceExplode ? "shown to both, hurting once, each player by their own game" : "shown to both, hurting once") : "seen only by whose it is");
}
