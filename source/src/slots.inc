// slots.inc: putting things into each other's pockets, and who may
// What's spawnlocked or strapped down stays its wearer's, as before (belts.inc)
enum : uint8_t { kNmSlot = 66, kNmLeaks = 67 };
struct SlotWant { int who; uint8_t slot, pocket; uint32_t hash, id; double till; };
static std::vector<SlotWant> g_slotWants;
static struct { bool tried = false, ok = false; const MethodInfo *mStore = nullptr, *mCan = nullptr, *mMiddle = nullptr; uint32_t had[2] = {}; bool near[2] = {}; } SO;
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
// ==== laid on a friend's hand ====
static struct { uint32_t id = 0; double till = 0; } g_letGo[4];
static struct { uint32_t id = 0; double till = 0; int who = 0, h = 0; Pose rel = {}; Vec3 v = {}; } g_handGift;  // on its way to them
static uint32_t g_justLaid[2] = {};  // by you: your hand lets it be until it was clear of it once, as after any letting go ( HandCollider.WaitForClear)
static bool TheirPalm(int h, Pose* box) {  // of g_who's hand, where it's drawn here
    if (HB.noHands || !g_dog.visible || !UAlive(g_handBody[h].rb)) return false;
    *box = PoseMul(g_smooth[1 + h], HB.rel[h]);
    box->py += GhostLift();
    return SanePose(box);
}
static bool PalmHalf(Vec3* half) {  // yours is as big as theirs
    Pose mine;
    return PalmBox(0, &mine, half) || PalmBox(1, &mine, half);
}
static float PalmGap(const Pose& box, const Vec3& half, Vec3 e) {  // m between a place and that box; below 0: it's in it
    const Pose in = PoseRel(box, {e.x, e.y, e.z, 0, 0, 0, 1});
    const Vec3 d = {fmaxf(fabsf(in.px) - half.x, 0), fmaxf(fabsf(in.py) - half.y, 0), fmaxf(fabsf(in.pz) - half.z, 0)};
    return VLen(d) > 0 ? VLen(d) : -fminf(half.x - fabsf(in.px), fminf(half.y - fabsf(in.py), half.z - fabsf(in.pz)));
}
static float OffPalm(const Pose& box, const Vec3& half, Il2CppObject* rb, Vec3 middle) { return PalmGap(box, half, EdgeOf(rb, middle, {box.px, box.py, box.pz})); }  // of a thing: its point nearest to it
static bool HandGiftTry(NetItem& n, double now) {
    Vec3 half;
    Il2CppObject* rb = VrbBody(n.key);
    if (!PieceOn("HANDGIFT_OFF") || !UAlive(rb) || !NU.mEdge || !SO.mMiddle || !PalmHalf(&half)) return false;
    const Vec3 at = GetPos(KeyTransform(n.key)), mid = RbVec(SO.mMiddle, rb), v = RbVec(H.mRbGetLin, rb);
    bool done = false;
    EachFriend([&] {
        if (done || !PeerLive() || !FriendHere()) return;
        for (int h = 0; h < 2 && !done; h++) {
            Pose box;
            if (HandBusy(h) || !TheirPalm(h, &box) || Dist2(mid, {box.px, box.py, box.pz}) > 1.f || mid.y < box.py) continue;
            const float off = OffPalm(box, half, rb, at);
            if (off > 0.02f) continue;
            Pose is = GoPose(KeyGo(n.key));
            if (off < 0) is.py += fminf(-off, 0.025f);  // out of the hand it came into since the last picture
            Wr m;
            const Pose rel = PoseRel(box, is);
            m.u8(kNmSlot), m.u8(2), m.u8((uint8_t)h), m.u32(n.id);
            for (float f : {rel.px, rel.py, rel.pz, rel.qx, rel.qy, rel.qz, rel.qw, v.x, v.y, v.z}) m.f(f);
            To to(g_who);
            MsgSend(m.s);
            SetVrbKinematic(n.key, true), g_handGift = {n.id, now + 0.35, g_who, h, rel, v};  // it waits on their hand for their word: HandGiftWaits
            done = true, g_justLaid[0] = g_justLaid[1] = n.id;
            static int logs = 0;
            if (LogMore(logs, 20)) NLOG("you laid %s on your friend's %s hand (%.0f mm from it, %.1f m/s): it's theirs to hold up now (120)", NN(n), h ? "right" : "left", off * 1000, VLen(v));
        }
    });
    return done;
}
// A friend's thing, lying on that friend's own hand
static bool OnTheirPalm(const NetItem& n) {
    if (n.mine || n.kind != NK_WORLD || !UAlive(n.key) || !NU.mEdge || !PieceOn("HANDGIFT_OFF")) return false;
    Il2CppObject* rb = VrbBody(n.key);
    Vec3 half;
    if (!UAlive(rb) || !PalmHalf(&half)) return false;
    bool on = false;
    const Vec3 at = GetPos(KeyTransform(n.key));
    EachFriend([&] {
        if (on || g_who != n.who) return;
        for (int h = 0; h < 2; h++) {
            Pose box;
            if (!HandBusy(h) && TheirPalm(h, &box) && Dist2(at, {box.px, box.py, box.pz}) < 1.f) on |= OffPalm(box, half, rb, at) < 0.03f;
        }
    });
    return on;
}
// How fast your hand goes
static struct { Vec3 at = {}, v = {}; double t = 0; } g_handGoes[2];
static void HandsGo(double now) {
    for (int h = 0; h < 2; h++) {
        auto& g = g_handGoes[h];
        const Pose p = ReadHandPose(g_netPlayer, h, h ? U.mPlayerRight : U.mPlayerLeft);
        const Vec3 at = {p.px, p.py, p.pz};
        const float dt = (float)(now - g.t);
        if (dt < 0.004f) continue;
        const Vec3 d = Minus(at, g.at);
        g.v = dt > 0.1f || Len2(d) > 0.25f ? Vec3{} : LerpV(g.v, {d.x / dt, d.y / dt, d.z / dt}, 0.3f);
        g.at = at, g.t = now;
    }
}
static void OnHandGift(Rd& r) {
    const int h = r.u8() & 1;
    const uint32_t id = r.u32();
    Pose rel;
    Vec3 v;
    for (float* f : {&rel.px, &rel.py, &rel.pz, &rel.qx, &rel.qy, &rel.qz, &rel.qw, &v.x, &v.y, &v.z}) *f = r.f();
    NetItem* n = NetById(id);
    if (r.bad || !SanePose(&rel) || !SaneF(v.x) || !SaneF(v.y) || !SaneF(v.z) || !PieceOn("HANDGIFT_OFF") || !n || n->mine || n->lookalike || !UAlive(n->key) || !UAlive(g_netPlayer) || UAlive(g_held[h].vrb)) return;
    Il2CppObject *ih = HandOf(g_netPlayer, h), *hc = UAlive(ih) ? RefAt(ih, NU.offHandCol) : nullptr, *palm = UAlive(hc) ? RefAt(hc, HB.offPalm) : nullptr;
    if (!UAlive(palm)) return;
    Il2CppObject* pt = CallObj0(H.mCompTransform, palm);
    const Vec3 mid = RbVec(HB.mCenter, palm), sc = RbVec(HB.mScale, pt);
    const Pose at = PoseMul(PoseMul(ReadPose(pt), {mid.x * sc.x, mid.y * sc.y, mid.z * sc.z, 0, 0, 0, 1}), rel);
    MakeMine(id);
    if (n = NetById(id); !n || !n->mine) return;
    if (CompoundOf(n->key)) UnfreezeGroup(KeyVrb(n->key));
    SetVrbKinematic(n->key, false);
    PassBy(*n, false);  // [R] in their hand it went through what you hold, and for 0.08 s more: it sank into your hand and was thrown out of it
    HandPassEnd(g_handPass[h]), g_liesOn[h] = id;  // your hand went through it while theirs had it, and until it was out of there: [R] that's why it fell
    SetPosRot(KeyTransform(n->key), {at.px, at.py, at.pz}, {at.qx, at.qy, at.qz, at.qw});
    if (Il2CppObject* rb = VrbBody(n->key); UAlive(rb)) RbSetVec(H.mRbLinVel, rb, VAdd(HrMost(g_handGoes[h].v, 4.f), HrMost(v, 6.f), 1.f)), RbSetVec(H.mRbAngVel, rb, {0, 0, 0});
    n->dirty = true;
    static int logs = 0;
    if (LogMore(logs, 20)) NLOG("your friend laid %s on your %s hand: yours now, your hand holds it up (120)", NN(*n), h ? "right" : "left");
}
// What came down on their hand goes along with that hand until their game has it
static void HandGiftWaits(double now) {
    auto& g = g_handGift;
    if (!g.id) return;
    NetItem* n = NetById(g.id);
    if (!n || !n->mine || n->heldLocal || !UAlive(n->key)) return void(g = {});
    if (now > g.till) {
        SetVrbKinematic(n->key, false);
        if (Il2CppObject* rb = VrbBody(n->key); UAlive(rb)) RbSetVec(H.mRbLinVel, rb, HrMost(g.v, 6.f));
        return void(g = {});
    }
    Who who(g.who);
    Pose box;
    if (!TheirPalm(g.h, &box)) return;
    const Pose at = PoseMul(box, g.rel);
    SetPosRot(KeyTransform(n->key), {at.px, at.py, at.pz}, {at.qx, at.qy, at.qz, at.qw});
}
// Your hand (or what it holds) knocks against what lies on a friend's hand
static const float kKnockFrom = 0.5f;
static bool HandKnock(int h, const Vec3& half, const NetItem& n, Il2CppObject* rb, Vec3 at, Vec3* where) {
    Il2CppObject* held = UAlive(g_held[h].vrb) ? VrbBody(g_held[h].vrb) : nullptr;
    if (UAlive(held)) {
        const Vec3 mid = GetPos(CallObj0(H.mCompTransform, held));
        if (Dist2(mid, at) > 2.25f) return false;
        *where = EdgeOf(rb, at, mid);
        *where = EdgeOf(rb, at, EdgeOf(held, mid, *where));
        return Dist2(EdgeOf(held, mid, *where), *where) < 0.012f * 0.012f;
    }
    Pose box;
    Vec3 mine;
    if (!PalmBox(h, &box, &mine) || Dist2({box.px, box.py, box.pz}, at) > 1.f) return false;
    *where = EdgeOf(rb, at, {box.px, box.py, box.pz});
    return PalmGap(box, half, *where) < 0.012f;
}
static void HandKnocks(double now) {
    static double at = 0;
    Vec3 half;
    for (int h = 0; h < 2; h++) if (g_justLaid[h]) {
        NetItem* n = NetById(g_justLaid[h]);
        Il2CppObject* rb = n && !n->heldLocal && UAlive(n->key) ? VrbBody(n->key) : nullptr;
        Pose box;
        if (!UAlive(rb) || (PalmBox(h, &box, &half) && OffPalm(box, half, rb, GetPos(KeyTransform(n->key))) > 0.05f)) g_justLaid[h] = 0;
    }
    const bool quick = Len2(g_handGoes[0].v) > kKnockFrom * kKnockFrom || Len2(g_handGoes[1].v) > kKnockFrom * kKnockFrom;
    if (!quick || now - at < 0.05 || !PieceOn("HANDKNOCK_OFF") || !NU.mEdge || !SO.mMiddle || !PalmHalf(&half)) return;
    for (auto& n : g_net) {
        if (n.mine || n.kind != NK_WORLD || n.lookalike || !UAlive(n.key)) continue;
        const Vec3 is = GetPos(KeyTransform(n.key));
        if (Dist2(is, g_handGoes[0].at) > 2.25f && Dist2(is, g_handGoes[1].at) > 2.25f) continue;
        if (!OnTheirPalm(n)) continue;
        Il2CppObject* rb = VrbBody(n.key);
        for (int h = 0; h < 2; h++) {
            const Vec3 v = HrMost(g_handGoes[h].v, 5.f);
            Vec3 p;
            if (g_justLaid[h] == n.id || Len2(v) < kKnockFrom * kKnockFrom || !HandKnock(h, half, n, rb, is, &p) || VDot(v, Minus(RbVec(SO.mMiddle, rb), g_handGoes[h].at)) <= 0) continue;  // away from it: it isn't pushed
            at = now;
            const Pose rel = PoseRel(GoPose(KeyGo(n.key)), {p.x, p.y, p.z, 0, 0, 0, 1});
            Wr m;
            m.u8(kNmSlot), m.u8(3), m.u32(n.id);
            for (float f : {rel.px, rel.py, rel.pz, v.x, v.y, v.z}) m.f(f);
            To to(n.who);
            MsgSend(m.s);
            static int logs = 0;
            if (LogMore(logs, 20)) NLOG("you knock against %s on your friend's hand at %.1f m/s: their game pushes it (120)", NN(n), VLen(v));
            return;
        }
    }
}
static void OnHandKnock(Rd& r) {
    const uint32_t id = r.u32();
    Vec3 p, v;
    for (float* f : {&p.x, &p.y, &p.z, &v.x, &v.y, &v.z}) *f = r.f();
    NetItem* n = NetById(id);
    if (r.bad || !PvSane(p, 2.f) || !PvSane(v, 6.f) || Len2(v) < 0.01f || !PieceOn("HANDKNOCK_OFF") || !n || !n->mine || n->heldLocal || n->kind != NK_WORLD || !UAlive(n->key) || HostOf(*n)) return;
    Il2CppObject* rb = VrbBody(n->key);
    const Vec3 is = GetPos(KeyTransform(n->key));
    if (!UAlive(rb) || !CO.mPush || !SO.mMiddle || GetVrbKinematic(n->key) || fminf(Dist2(is, g_handGoes[0].at), Dist2(is, g_handGoes[1].at)) > 0.36f) return;  // it's off your hand by now
    const Pose w = PoseMul(GoPose(KeyGo(n->key)), {p.x, p.y, p.z, 0, 0, 0, 1});
    Vec3 at = {w.px, w.py, w.pz};
    const Vec3 dir = VNorm(v), arm = Minus(at, RbVec(SO.mMiddle, rb)), has = VAdd(RbVec(H.mRbGetLin, rb), HrCross(RbVec(H.mRbGetAng, rb), arm), 1.f);
    const float need = VLen(v) - VDot(has, dir), kg = fminf(RbFloat(NU.mMass, rb), 5.f);
    if (!(need > 0) || !(kg > 0)) return;  // it goes that fast already
    Vec3 j = {dir.x * need * kg, dir.y * need * kg, dir.z * need * kg};
    int impulse = 1;
    void* a[3] = {&j, &at, &impulse};
    SafeCall(CO.mPush, rb, a, "a friend knocks against what lies on your hand");
    static int logs = 0;
    if (LogMore(logs, 20)) NLOG("your friend knocked against %s on your hand at %.1f m/s (120)", NN(*n), VLen(v));
}
static void OnSlotMsg(const std::string& msg) {
    Rd r(msg);
    r.u8();
    const uint8_t kind = r.u8();
    if (kind == 2) return OnHandGift(r);
    if (kind == 3) return OnHandKnock(r);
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
        if (H.Rigidbody) SO.mMiddle = FindMethod(H.Rigidbody, "get_worldCenterOfMass", 0);
        SO.ok = SO.mStore && SO.mCan && BU.ok && AV.offStorable && AV.offWornInst && NA.pocketType;
        LOG("things into each other's pockets: %s (134)", SO.ok ? "available" : "missing");
    }
    if (!SO.ok || !UAlive(g_netPlayer)) return;
    HandsGo(now);
    for (size_t i = g_slotWants.size(); i-- > 0;) {
        const SlotWant w = g_slotWants[i];
        Who who(w.who);
        NetItem* n = NetById(w.id);
        const bool ready = n && !n->mine && !n->lookalike && UAlive(n->key) && n->kind == NK_WORLD && !HostOf(*n);
        if (!ready && now < w.till) continue;
        g_slotWants.erase(g_slotWants.begin() + (long)i);
        if (ready) SlotPut(w, *n);
    }
    HandGiftWaits(now), HandKnocks(now);
    for (auto& l : g_letGo) {
        NetItem* n = l.id && now < l.till ? NetById(l.id) : nullptr;
        Il2CppObject *in, *by;
        if (!n || !n->mine || n->heldLocal || !UAlive(n->key) || HostOf(*n) || StoredIn(n->key, &in, &by) || HandGiftTry(*n, now)) l = {};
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
        if (!SlotsAny() || !SlotFor(*n, h, &w)) {
            for (auto& l : g_letGo) if (l.till < now || l.id == id) { l = {id, now + 2}; break; }
            continue;
        }
        Wr m;
        m.u8(kNmSlot), m.u8(1), m.u8(w.slot), m.u32(w.hash), m.u8(w.pocket), m.u32(id);
        To to(w.who);
        MsgSend(m.s);
        static int logs = 0;
        if (LogMore(logs, 30)) NLOG("134: you let go of %s at a pocket of your friend's: their game is asked to put it in", NN(*n));
    }
}
