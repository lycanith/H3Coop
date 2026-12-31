// slots.inc: putting things into each other's pockets, and who may
// What's spawnlocked or strapped down stays its wearer's, as before (belts.inc)
enum : uint8_t { kNmSlot = 66, kNmLeaks = 67 };
struct SlotWant { int who; uint8_t slot, pocket; uint32_t hash, id; double till; };
static std::vector<SlotWant> g_slotWants;
static struct { bool tried = false, ok = false; const MethodInfo *mStore = nullptr, *mCan = nullptr; uint32_t had[2] = {}; bool near[2] = {}; } SO;
static bool SlotOpenTo() {  // g_who and you: may you reach into each other's pockets?
    return PieceOn("SLOTSHARE_OFF") && g_cfg.mode != Config::OFF && (HostLetsStorage() || FriendIs(TheirNumber()));
}
static bool SlotsAny() { return AnyFriend([] { return PeerLive() && SlotOpenTo(); }); }
// The free bubble of g_who's that's nearest to there
static bool SlotNear(Vec3 at, float* best, SlotWant* w) {
    bool found = false;
    for (auto& b : g_bubblesOf[g_who]) {
        if (!b.on || !b.root) continue;
        for (auto& o : b.all) {
            if (!(b.is.shown >> o.pocket & 1) || (b.is.locked >> o.pocket & 1)) continue;
            Il2CppObject* go = il2cpp_gchandle_get_target(o.go);
            if (!UAlive(go)) continue;
            const float d = sqrtf(Dist2(GetPos(CallObj0(U.mGoGetTransform, go)), at));
            if (d < *best) *best = d, *w = {g_who, b.is.slot, (uint8_t)o.pocket, b.is.hash, 0, 0}, found = true;
        }
    }
    return found;
}
static bool SlotFor(NetItem& n, int h, SlotWant* w) {
    const Pose p = ReadHandPose(g_netPlayer, h, h ? U.mPlayerRight : U.mPlayerLeft);
    const Vec3 hand = {p.px, p.py, p.pz}, at = GetPos(KeyTransform(n.key));
    float best = 0.13f;
    bool found = false;
    EachFriend([&] {
        if (!PeerLive() || !FriendHere() || !SlotOpenTo()) return;
        found |= SlotNear(hand, &best, w);
        if (Dist2(at, hand) < 0.25f) found |= SlotNear(at, &best, w);
    });
    return found;
}
// ==== set on a friend's open hand ====
static struct { uint32_t id = 0; double till = 0; } g_handGift;
// How far the drawn hand's palm looks up: 1 straight up, 0 sideways, -1 down
static float PalmUp(int h) {
    auto* b = g_dog.bones[h];
    if (!b || g_dog.boneCount[h] < 23) return -1;
    Il2CppObject *w = (Il2CppObject*)ArrayAt(b, 1), *i = (Il2CppObject*)ArrayAt(b, 7), *l = (Il2CppObject*)ArrayAt(b, 22);
    if (!UAlive(w) || !UAlive(i) || !UAlive(l)) return -1;
    const Vec3 o = GetPos(w), f = Minus(GetPos(i), o), g = Minus(GetPos(l), o);
    const Vec3 c = HrCross(f, g);
    const float len = VLen(c);
    return len < 1e-5f ? -1 : (h ? -c.y : c.y) / len;
}
static void HandGiftTry(NetItem& n, int from, double now) {
    if (!PieceOn("HANDGIFT_OFF")) return;
    const Vec3 at = GetPos(KeyTransform(n.key));
    const Pose mine = ReadHandPose(g_netPlayer, from, from ? U.mPlayerRight : U.mPlayerLeft);
    bool done = false;
    EachFriend([&] {
        if (done || !PeerLive() || !FriendHere() || !g_dog.visible) return;
        for (int h = 0; h < 2 && !done; h++) {
            Il2CppObject* tr = h ? g_dog.right : g_dog.left;
            bool full = false;
            for (auto& o : g_net) full |= !o.mine && o.who == g_who && o.kind == (h ? NK_RIGHT : NK_LEFT);
            if (full || !Alive(tr)) continue;
            const Pose hand = ReadPose(tr);
            const Vec3 p = {hand.px, hand.py, hand.pz}, e = NU.mEdge && UAlive(VrbBody(n.key)) ? EdgeOf(VrbBody(n.key), at, p) : at;
            if (Dist2(e, p) > 0.17f * 0.17f || mine.py < p.y + 0.02f || PalmUp(h) < 0.6f) continue;  // their wrist: the palm is a hand's breadth on
            Wr m;
            const Pose rel = PoseRel(hand, GoPose(KeyGo(n.key)));
            m.u8(kNmSlot), m.u8(2), m.u8((uint8_t)h), m.u32(n.id);
            for (float f : {rel.px, rel.py, rel.pz, rel.qx, rel.qy, rel.qz, rel.qw}) m.f(f);
            To to(g_who);
            MsgSend(m.s);
            SetVrbKinematic(n.key, true), g_handGift = {n.id, now + 0.35};  // it waits there for them
            done = true;
            static int logs = 0;
            if (LogMore(logs, 20)) NLOG("you set %s on your friend's %s hand: it's theirs to hold up now (its palm looks up by %.2f) (120)", NN(n), h ? "right" : "left", PalmUp(h));
        }
    });
}
// [R] The game's own hand holds nothing up: what's laid on it slid off in half a second, by the game's own physics
struct HandCarry { uint32_t id = 0; Pose rel = {}; Vec3 up = {0, 1, 0}, was = {}, v = {}; double at = 0; };
static HandCarry g_carry[2];
static void CarryEnd(int h) {
    HandCarry c = g_carry[h];
    g_carry[h] = {};
    NetItem* n = NetById(c.id);
    if (!n || !n->mine || !UAlive(n->key)) return;
    SetVrbKinematic(n->key, false);
    if (Il2CppObject* rb = n->heldLocal ? nullptr : VrbBody(n->key); UAlive(rb)) RbSetVec(H.mRbLinVel, rb, HrMost(c.v, 6.f));
}
static void HandCarryLate(int h) {  // latehand.inc: your hand stands where this picture shows it
    HandCarry& c = g_carry[h];
    if (!c.id) return;
    NetItem* n = NetById(c.id);
    Il2CppObject *ih = HandOf(g_netPlayer, h), *in, *by;
    if (!n || !n->mine || n->heldLocal || !UAlive(n->key) || !UAlive(ih) || UAlive(g_held[h].vrb) || TouchClosed(ih) || HostOf(*n) || StoredIn(n->key, &in, &by)) return CarryEnd(h);
    const Pose hand = ReadHandPose(g_netPlayer, h, h ? U.mPlayerRight : U.mPlayerLeft);
    if (QRot({hand.qx, hand.qy, hand.qz, hand.qw}, c.up).y < 0.64f) return CarryEnd(h);
    const double now = NowSec();
    const Vec3 p = {hand.px, hand.py, hand.pz};
    if (const float dt = (float)(now - c.at); c.at > 0 && dt > 0.002f && dt < 0.2f) c.v = LerpV(c.v, {(p.x - c.was.x) / dt, (p.y - c.was.y) / dt, (p.z - c.was.z) / dt}, 0.4f);
    c.was = p, c.at = now;
    const Pose at = PoseMul(hand, c.rel);
    SetVrbKinematic(n->key, true);
    SetPosRot(KeyTransform(n->key), {at.px, at.py, at.pz}, {at.qx, at.qy, at.qz, at.qw});
    n->dirty = true;
}
// A friend's thing, right at that friend's own empty hand: it lies there
static bool OnTheirPalm(const NetItem& n) {
    if (n.mine || n.kind != NK_WORLD || !UAlive(n.key) || !NU.mEdge || !PieceOn("HANDGIFT_OFF")) return false;
    Il2CppObject* rb = VrbBody(n.key);
    if (!UAlive(rb)) return false;
    bool on = false;
    EachFriend([&] {
        if (on || g_who != n.who || !g_dog.visible) return;
        for (int h = 0; h < 2; h++) {
            Il2CppObject* tr = h ? g_dog.right : g_dog.left;
            if (!Alive(tr) || PalmUp(h) < 0.4f) continue;
            const Vec3 p = GetPos(tr);
            on |= Dist2(EdgeOf(rb, GetPos(KeyTransform(n.key)), p), p) < 0.1f * 0.1f;
        }
    });
    return on;
}
static void OnHandGift(Rd& r) {
    const int h = r.u8() & 1;
    const uint32_t id = r.u32();
    Pose rel;
    for (float* f : {&rel.px, &rel.py, &rel.pz, &rel.qx, &rel.qy, &rel.qz, &rel.qw}) *f = r.f();
    NetItem* n = NetById(id);
    if (r.bad || !SanePose(&rel) || !PieceOn("HANDGIFT_OFF") || !n || n->mine || n->lookalike || !UAlive(n->key) || !UAlive(g_netPlayer) || UAlive(g_held[h].vrb)) return;
    Il2CppObject* ih = HandOf(g_netPlayer, h);
    if (!UAlive(ih) || TouchClosed(ih)) return;
    const Pose hand = ReadHandPose(g_netPlayer, h, h ? U.mPlayerRight : U.mPlayerLeft);
    Pose at = PoseMul(hand, rel);
    if (g_carry[h].id) return;
    MakeMine(id);
    if (n = NetById(id); !n || !n->mine) return;
    if (CompoundOf(n->key)) UnfreezeGroup(KeyVrb(n->key));
    SetPosRot(KeyTransform(n->key), {at.px, at.py, at.pz}, {at.qx, at.qy, at.qz, at.qw});
    if (Il2CppObject* rb = VrbBody(n->key); UAlive(rb) && NU.mEdge) {  // let go of a little above the palm: down onto it
        const Vec3 e = EdgeOf(rb, {at.px, at.py, at.pz}, {hand.px, hand.py, hand.pz});
        if (const float gap = e.y - hand.py - 0.025f; gap > 0 && gap < 0.2f) at.py -= gap;
    }
    HandCarry c;
    c.id = id, c.rel = PoseRel(hand, at), c.up = QRot(QInv({hand.qx, hand.qy, hand.qz, hand.qw}), {0, 1, 0}), c.was = {hand.px, hand.py, hand.pz};
    g_carry[h] = c;
    n->dirty = true;
    static int logs = 0;
    if (LogMore(logs, 20)) NLOG("your friend set %s on your %s hand: yours now, it lies there until you tip or close it (120)", NN(*n), h ? "right" : "left");
}
static void OnSlotMsg(const std::string& msg) {
    Rd r(msg);
    r.u8();
    const uint8_t kind = r.u8();
    if (kind == 2) return OnHandGift(r);
    SlotWant w = {};
    w.who = g_who, w.slot = r.u8(), w.hash = r.u32(), w.pocket = r.u8(), w.id = r.u32(), w.till = NowSec() + 0.8;
    if (r.bad || kind != 1 || w.slot > 8 || w.pocket >= 32 || g_slotWants.size() > 8 || !PieceOn("SLOTPUT_OFF") || !SlotOpenTo()) return;
    g_slotWants.push_back(w);
}
static bool SlotPut(const SlotWant& w, NetItem& it) {  // into yours. it: a friend's, that nobody holds
    Il2CppObject *s = SlotOf(g_netPlayer, w.slot), *st = s ? *(Il2CppObject**)((char*)s + AV.offStorable) : nullptr, *def = UAlive(st) ? StorableItemDef(st) : nullptr;
    char nm[96];
    if (!UAlive(def) || ObjNameHash(def, nm, sizeof(nm)) != w.hash) return false;
    Il2CppObject *form = *(Il2CppObject**)((char*)s + AV.offWornInst), *go = UAlive(form) ? form : CallObj0(H.mCompGameObject, st);
    void* arr = UAlive(go) ? GetComponentsDeep(go, NA.pocketType) : nullptr;
    Il2CppObject* p = arr && w.pocket < il2cpp_array_length(arr) ? (Il2CppObject*)ArrayAt(arr, w.pocket) : nullptr;
    auto what = [](NetItem& n) {
        Il2CppObject *c = CompoundOf(n.key), *x = c && NA.offCompStorable ? RefAt(c, NA.offCompStorable) : nullptr;
        return UAlive(x) ? x : KeyStorable(n.key);
    };
    Il2CppObject* thing = what(it);
    bool yes = true, may = false;
    void* ca[2] = {thing, &yes};
    if (UAlive(p) && UAlive(thing)) may = BoxedTrue(SafeInvoke(SO.mCan, p, ca, "may that go into your pocket"));
    static int logs = 0;
    if (!may) {
        if (LogMore(logs, 30)) NLOG("134: your friend held %s at a pocket of your %s: the game doesn't let it in", NN(it), nm);
        return false;
    }
    const uint32_t id = it.id;
    MakeMine(id);
    NetItem* n = NetById(id);
    if (!n || !n->mine || !UAlive(n->key)) return false;
    if (CompoundOf(n->key)) UnfreezeGroup(KeyVrb(n->key));
    thing = what(*n);
    void* a[4] = {thing, &yes, &yes, &yes};
    SafeInvoke(SO.mStore, p, a, "a friend's thing into your pocket");
    Il2CppObject *in, *by;
    n = NetById(id);
    const bool ok = n && UAlive(n->key) && StoredIn(n->key, &in, &by);
    if (n) n->dirty = true;
    if (n && LogMore(logs, 30)) NLOG("134: your friend put %s into your %s%s", NN(*n), nm, ok ? "" : ": NOT, it's loose and yours now");
    return ok;
}
static void SlotsFrame(double now) {
    if (!SO.tried) {
        if (!BU.tried) return;
        SO.tried = true;
        if (Il2CppClass* P = FindClass("Footlong", "Pocket")) SO.mStore = FindMethod(P, "Store", 4), SO.mCan = FindMethod(P, "CanStore", 2);
        SO.ok = SO.mStore && SO.mCan && BU.ok && AV.offStorable && AV.offWornInst && NA.pocketType;
        LOG("things into each other's pockets: %s (134)", SO.ok ? "available" : "missing");
    }
    if (!SO.ok || !UAlive(g_netPlayer)) return;
    for (size_t i = g_slotWants.size(); i-- > 0;) {
        const SlotWant w = g_slotWants[i];
        Who who(w.who);
        NetItem* n = NetById(w.id);
        const bool ready = n && !n->mine && !n->lookalike && UAlive(n->key) && n->kind == NK_WORLD && !HostOf(*n);
        if (!ready && now < w.till) continue;
        g_slotWants.erase(g_slotWants.begin() + (long)i);
        if (ready) SlotPut(w, *n);
    }
    if (g_handGift.id && now > g_handGift.till) {  // they didn't take it: it falls
        if (NetItem* n = NetById(g_handGift.id); n && n->mine && !n->heldLocal && UAlive(n->key)) SetVrbKinematic(n->key, false);
        g_handGift = {};
    }
    if (!PieceOn("SLOTPUT_OFF")) return;
    for (int h = 0; h < 2; h++) {
        NetItem* n = UAlive(g_held[h].vrb) ? NetByKey(KeyVrb(g_held[h].vrb)) : nullptr;
        if (n && n->mine) {
            SO.had[h] = n->id;
            SlotWant w;
            const bool near = SlotsAny() && SlotFor(*n, h, &w);
            if (near && !SO.near[h]) BuzzHand(h, 0.25f, 0.04f);  // there's a place for it
            SO.near[h] = near;
            continue;
        }
        const uint32_t id = SO.had[h];
        SO.had[h] = 0, SO.near[h] = false;
        n = id ? NetById(id) : nullptr;
        Il2CppObject *in, *by;
        SlotWant w;
        if (!n || !n->mine || n->heldLocal || !UAlive(n->key) || HostOf(*n) || StoredIn(n->key, &in, &by)) continue;
        if (!SlotsAny() || !SlotFor(*n, h, &w)) { HandGiftTry(*n, h, now); continue; }
        Wr m;
        m.u8(kNmSlot), m.u8(1), m.u8(w.slot), m.u32(w.hash), m.u8(w.pocket), m.u32(id);
        To to(w.who);
        MsgSend(m.s);
        static int logs = 0;
        if (LogMore(logs, 30)) NLOG("134: you let go of %s at a pocket of your friend's: their game is asked to put it in", NN(*n));
    }
}
