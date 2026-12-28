// ==== what's on the thread of the friend's gun, turned by your hand ====
// A suppressor (Attachment on a threaded mount) and a quick-detach collar (QDMuzzleInteraction)
// Your hand lies on it and its turning about the thread's axis is counted, as the game does it

static struct {
    bool tried = false, ok = false, qdOk = false;
    size_t offPoint = 0, offRot = 0;                                      // AttachmentMount/Mount.Point; LocalPoint.localRotation
    size_t qGp = 0, qAxis = 0, qAxisTr = 0, qScale = 0, qAtt = 0;                   // QDMuzzleInteraction/ThreadedComponent
    const MethodInfo *mTotal = nullptr, *mQdTotal = nullptr, *mQdSign = nullptr, *mDead = nullptr;  // mDead: may be missing
} TU;
static void ResolveTurn() {
    TU.tried = true;
    if (!TH.tried) ResolveThreads();
    if (!AO.tried) ResolveAttachOff();
    Il2CppClass *S1 = NestedIn("Footlong", "AttachmentMount", "Mount"), *L = FindClass("Footlong", "LocalPoint"), *Q = NestedIn("Footlong", "QDMuzzleInteraction", "ThreadedComponent");
    if (S1) TU.offPoint = FieldOff(S1, "Point"), TU.mTotal = FindMethod(S1, "get_ThreadTurns", 0);
    if (L) TU.offRot = FieldOff(L, "localRotation");
    if (Il2CppClass* A = FindClass("Footlong", "Attachment")) TU.mDead = FindMethod(A, "get_ThreadingDeadzoneTurns", 0);
    TU.ok = TH.ok && AO.ok && TU.offPoint && TU.offRot && TU.mTotal;
    if (Il2CppClass* D = FindClass("Footlong", "QDMuzzleInteraction")) TU.qAtt = FieldOff(D, "attachment");  // missing: its own object counts
    if (Q) {
        TU.qGp = FieldOff(Q, "grabPoint"), TU.qAxis = FieldOff(Q, "axis"), TU.qAxisTr = FieldOff(Q, "axisTransform"), TU.qScale = FieldOff(Q, "rotationScale");
        TU.mQdTotal = FindMethod(Q, "get_TotalTurns", 0), TU.mQdSign = FindMethod(Q, "get_RotationSign", 0);
        TU.qdOk = TU.ok && TH.qdOk && TU.qGp && TU.qAxis && TU.qAxisTr && TU.qScale && TU.mQdTotal && TU.mQdSign;
    }
    LOG("turning what's on the thread of the friend's gun: %s%s (120)", !TU.ok ? "missing" : PieceOn("THREADTURN_OFF") ? "available" : "switched off", TU.qdOk ? ", quick-detach collars too" : "");
}
static float SlotTurns(Il2CppObject* mount, uint32_t slot) {  // how many turns the thread of one place on a mount has (0: none)
    void* arr = RefAt(mount, AO.offMounts);
    Il2CppObject* s = arr && slot < il2cpp_array_length(arr) ? (Il2CppObject*)ArrayAt(arr, slot) : nullptr;
    const float t = s ? BoxedFloat(SafeInvoke(TU.mTotal, s, nullptr, "looking at a thread")) : 0;
    return SaneF(t) && t > 0 && t < 100 ? t : 0;
}
static bool TurnFix() { return PieceOn("THREADFIX_OFF"); }
static bool TurnOn() {
    if (!TU.tried) ResolveTurn();
    return TU.ok && PartnerOn() && PieceOn("THREADTURN_OFF");
}

// How far a rotation turns about an axis (both as the same thing sees them), degrees, -180 to 180
static float TwistAbout(Quat q, Vec3 axis) {
    const float l = sqrtf(VDot(axis, axis));
    if (l < 1e-6f) return 0;
    float a = 2 * atan2f((q.x * axis.x + q.y * axis.y + q.z * axis.z) / l, q.w) * 57.29578f;
    return a > 180 ? a - 360 : a <= -180 ? a + 360 : a;
}
// One thread: what turns with what, how far it goes
struct TurnWay { Quat base = {0, 0, 0, 1}; Vec3 axis = {0, 0, 1}; float per = 0, total = 0; };  // per: turns left for a degree of the hand
static bool TurnWayOf(const NetItem::Thread& t, Il2CppObject* self, TurnWay& w) {
    if (!t.kind) {
        Il2CppObject *m = AttachedAt(self), *arr = m ? RefAt(m, AO.offMounts) : nullptr;
        const uint32_t i = *(uint32_t*)((char*)self + AO.offIndex);
        Il2CppObject *slot = arr && i < il2cpp_array_length(arr) ? (Il2CppObject*)ArrayAt(arr, i) : nullptr, *pt = slot ? RefAt(slot, TU.offPoint) : nullptr;
        if (!pt || *(bool*)((char*)slot + AO.offFixed)) return false;
        w.base = QMul(GetRot(CallObj0(H.mCompTransform, m)), *(Quat*)((char*)pt + TU.offRot));
        w.axis = {0, 0, 1}, w.per = -1 / 360.f;
        w.total = BoxedFloat(SafeInvoke(TU.mTotal, slot, nullptr, "looking at a thread"));
    } else {
        Il2CppObject* tr = TU.qdOk ? RefAt(self, TU.qAxisTr) : nullptr;
        if (!UAlive(tr)) return false;
        w.base = GetRot(tr), w.axis = *(Vec3*)((char*)self + TU.qAxis);
        w.per = BoxedFloat(SafeInvoke(TU.mQdSign, self, nullptr, "looking at a collar")) * *(float*)((char*)self + TU.qScale) / 360.f;
        w.total = fabsf(BoxedFloat(SafeInvoke(TU.mQdTotal, self, nullptr, "looking at a collar")));
    }
    return SaneF(w.total) && w.total > 0.01f && SaneF(w.per) && w.per != 0;
}
static uint32_t TurnName(const NetItem::Thread& t) { return (t.hash ^ t.hash >> 8 ^ t.hash >> 16 ^ t.hash >> 24) & 0xff; }
static void TurnTo(const NetItem::Thread& t, Il2CppObject* self, float turns) {
    void* a[1] = {&turns};
    SafeInvoke(t.kind ? TH.mQdSet : TH.mSet, self, a, "turning something on its thread");
}

// [V: Attachment.Update] A thread has some play: 0.05 turns whenever the hand turns the other way, 0.2 when it's on all the way
static float TurnPlay(float turns, float by, float total, float zone, float& mid) {  // returns the new turns left
    if (by == 0 || !SaneF(by)) return turns;
    if (!(zone > 0)) return turns + by;
    mid = fmaxf(-zone, fminf(total + zone, mid));
    const float to = fmaxf(-zone, fminf(total + zone, turns - (by > 0 ? zone : -zone) / 2)), off = fabsf(to - mid), all = fabsf(by);
    const float rest = all > off ? (by > 0 ? all - off : off - all) : 0;
    mid = (all >= off ? to : mid + (to > mid ? all : -all)) + rest;
    return turns + rest;
}
static const float kTightAt = 0.08f;  // turns (30 degrees): left this near the end it's on all the way
static bool TightNear(uint8_t kind, float turns) { return !kind && turns > 0 && turns < kTightAt && TightOn(); }

// ==== owner: the friend's hand on it ====

struct Turned { GcHandle on = 0; uint8_t kind = 0; PartSaid said; uint32_t hold = 256, seq = 0; float want = 0; bool last = false; };  // on: the attachment, or the QDMuzzleInteraction
static std::unordered_map<uint64_t, Turned> g_turned;  // item id << 8 | the thread's name: one hand on the brake, one on the suppressor
static bool YourHandOn(Il2CppObject* comp, uint8_t kind) {  // is a hand of yours on that body itself?
    Il2CppObject* att = kind && TU.qAtt && TurnFix() ? RefAt(comp, TU.qAtt) : nullptr;  // a collar may sit on an object below its attachment
    if (UAlive(att)) comp = att;
    Il2CppObject* go = CallObj0(H.mCompGameObject, comp);
    for (int h = 0; h < 2; h++) if (UAlive(g_held[h].vrb) && KeyGo(g_held[h].vrb) == go) return true;
    return false;
}
// ...or the friend's, as a real hand of the game (puppet.inc)?
static bool PuppetTurns(NetItem& n, Il2CppObject* comp, uint8_t kind, Il2CppObject* self) {
    Il2CppObject* att = kind ? TU.qAtt ? RefAt(comp, TU.qAtt) : nullptr : comp;
    if (kind && TU.qdOk && self && PuppetHandOn(RefAt(self, TU.qGp))) return true;
    return UAlive(att) && PuppetAlong(n, att);
}
static Il2CppObject* TurnHand(NetItem& n, const HandEntry& e, double now) {  // the part their hand is shown on
    if (!TurnOn() || !n.heldLocal || e.a[0] < 0 || e.a[0] > 100 || e.a[1] < 0 || e.a[1] >= 65536.f || e.a[2] < 1) return nullptr;
    const uint32_t code = (uint32_t)e.a[1], hold = code >> 8, name = code & 0xff, seq = (uint32_t)e.a[2];
    auto& th = ThreadsOf(n);
    size_t k = e.which;
    if (k >= th.size() || TurnName(th[k]) != name)  // one has a part more: by its name
        for (k = 0; k < th.size() && TurnName(th[k]) != name;) k++;
    Il2CppObject *comp = k < th.size() ? il2cpp_gchandle_get_target(th[k].h) : nullptr, *self = nullptr;
    float* left = UAlive(comp) ? TurnsOf(th[k], &self) : nullptr;
    if (!left || YourHandOn(comp, th[k].kind)) return nullptr;
    // 0.65 Their hand is a real one here too, that took hold 50 ms later and counts by itself
    const bool pup = PuppetTurns(n, comp, th[k].kind, self), last = pup && (e.flags & PF_END) && fabsf(e.a[0] - *left) < 0.35f && PieceOn("TURNLAST_OFF");
    if (pup && !last) return nullptr;
    Turned& r = g_turned[(uint64_t)n.id << 8 | (TurnFix() ? name : 0)];
    if (r.said.hand && now - r.said.at < 0.3 && !PartHandTakes(r.said, HandNo(e.hand), now) && (r.said.hand - 1) / 2 != g_who - 1) return CallObj0(H.mCompTransform, comp);  // another friend's
    if (r.hold != hold) {
        if (r.said.hand && now - r.said.at < 0.3 && ((hold - r.hold) & 255) > 128) return nullptr;  // an older hold
        if (!th[k].kind && !(e.flags & PF_BEAM) && ScrewedTight(comp)) return nullptr;  // locked: not by hand
        r.hold = hold, r.seq = 0;
    }
    if (seq <= r.seq || !PartHandTakes(r.said, HandNo(e.hand), now)) return CallObj0(H.mCompTransform, comp);
    r.seq = seq, r.want = e.a[0], r.last = last;
    if (!r.on || il2cpp_gchandle_get_target(r.on) != comp) FreeHandle(r.on), r.on = il2cpp_gchandle_new(comp, false), r.kind = th[k].kind;
    if (e.flags & PF_END) {
        r.said = {}, r.said.at = now;
        if (TightNear(th[k].kind, r.want)) r.want = 0;
    } else r.said.hand = HandNo(e.hand), r.said.at = now;
    return CallObj0(H.mCompTransform, comp);
}

// ==== your hand on theirs ====

struct MyTurn {
    uint32_t gun = 0;
    double since = -1;        // which hold of partner.inc it belongs to
    uint8_t which = 0, kind = 0;
    uint32_t name = 0;
    Quat was = {0, 0, 0, 1};  // the hand, as the thread sees it, a frame ago
    float turns = 0, start = 0, shown = 0;
    float mid = 0, theirs = 0;  // the middle of the thread's play; what they had said of it when the hand closed
    bool old = false;           // turned the mod's way, not by a real hand there
    double slowSince = 0;
    uint32_t hold = 0, seq = 0;
    HandEntry last = {};
    double sentAt = -1e9;
    int ends = 0;
};
static MyTurn g_myTurn[2];
static NetItem::Thread* ThreadOn(NetItem& n, Il2CppObject* comp, size_t* at = nullptr) {
    auto& th = ThreadsOf(n);
    for (size_t k = 0; k < th.size(); k++) if (il2cpp_gchandle_get_target(th[k].h) == comp && comp) return at ? *at = k, &th[k] : &th[k];
    return nullptr;
}
static bool TurnReach(NetItem& gun, Vec3 hand, PartSpot& s) {
    if (!TurnOn()) return false;
    float bd = 1e9f;
    auto& th = ThreadsOf(gun);
    for (size_t k = 0; k < th.size() && k < 255; k++) {
        Il2CppObject *comp = il2cpp_gchandle_get_target(th[k].h), *self = nullptr, *gp = nullptr;
        TurnWay w;
        if (!UAlive(comp) || !TurnsOf(th[k], &self) || !TurnWayOf(th[k], self, w)) continue;
        Vec3 p = {};
        if (th[k].kind) {
            gp = RefAt(self, TU.qGp);
            if (!UAlive(gp)) continue;
            p = GetPos(CallObj0(H.mCompTransform, gp));
        } else if (ScrewedTight(comp) || !(gp = AttachGrip(comp, hand, &p))) continue;
        const float d = Dist2(p, hand);
        if (d >= bd) continue;
        // it turns with the hand: held at its axis, or turning alone would pull the hand off it
        bd = d, s.part = comp, s.gp = gp, s.at = CallObj0(H.mCompTransform, comp), s.where = p, s.which = (uint32_t)k;
    }
    if (s.part && !th[s.which].kind) s.behind = BehindOthers(s.part);
    return s.part != nullptr;
}
static void TurnHeld(NetItem& gun, PartHold& p, int hand, double now) {
    MyTurn& r = g_myTurn[hand];
    Il2CppObject *comp = PartOf(p), *self = nullptr;
    size_t k = 0;
    NetItem::Thread* t = UAlive(comp) ? ThreadOn(gun, comp, &k) : nullptr;
    float* left = t ? TurnsOf(*t, &self) : nullptr;
    TurnWay w;
    if (!left || !TurnWayOf(*t, self, w)) return PartnerLetGo(hand);
    const Pose hp = PartnerHandPose(hand);
    const Quat in = QMul(QInv(w.base), {hp.qx, hp.qy, hp.qz, hp.qw});
    if (r.since != p.since || r.gun != gun.id) {  // the first frame
        static uint32_t holds = 0;
        r = MyTurn();
        r.since = p.since, r.gun = gun.id, r.which = (uint8_t)k, r.kind = t->kind, r.name = TurnName(*t), r.was = in, r.turns = r.start = *left, r.hold = ++holds & 255;
        r.mid = r.turns, r.theirs = t->theirsAt > 0 ? t->theirs : *left;
        t->theirs = *left;
        for (int o = 0; o < 2; o++) if (o != hand && PartnerHolding(o) && PartOf(g_partHold[o]) == comp) return PartnerLetGo(hand);  // one hand at a time
    }
    if (!p.puppet && !r.old) {
        r.old = true;
        // their game takes no hand there: it's on all the way with them, whatever it looks like here
        if (!r.kind && !p.beam && AO.mLaserGrab && TightOn() && fminf(r.theirs, t->theirs) <= w.total * 1e-4f) {
            NLOG("what you'd turn on your friend's %s is screwed on all the way with them: it's locked, only the beam gets hold of it (120)", NN(gun));
            t->want = 0, t->got = now, t->heldTill = -1e9;
            r.seq = 0, r.start = r.turns = r.shown = 0;
            return PartnerLetGo(hand);
        }
    }
    const float by = TwistAbout(QMul(in, QInv(r.was)), w.axis) * w.per;
    r.was = in;
    if (p.user) {  // asked to take it off: the answer puts it into the hand
        for (auto& q : g_partnerReqs) if (q.no == p.user) return;
        if (!TurnFix()) return;
        p.user = 0, r.turns = r.mid = fmaxf(0, w.total - 0.05f), r.slowSince = 0;  // they said no: turn on, a bit more asks again
        NLOG("it stays on your friend's %s: your hand turns it on (120)", NN(gun));
    }
    const float zone = !r.kind && TU.mDead && TightOn() ? BoxedFloat(SafeInvoke(TU.mDead, self, nullptr, "asking about a thread's play")) : 0;
    r.turns = TurnPlay(r.turns, by, w.total, SaneF(zone) && zone < 1 ? zone : 0, r.mid);
    const bool apart = TurnFix() && now - t->theirsAt < 1.0 && fabsf(t->theirs - w.total) > 0.75f;  // theirs is still well on: their own hand turned it
    const bool off = !r.kind && r.turns > w.total + 0.02f && !apart;
    r.turns = r.turns < 0 ? 0 : r.turns > w.total + 0.03f ? w.total + 0.03f : r.turns;  // a bit past the tip counts on: turned slowly it comes off too
    const float shown = r.shown = fminf(r.turns, w.total);
    if (fabsf(t->theirs - r.turns) > 0.25f && now - t->theirsAt < 1.0) {
        if (!r.slowSince) r.slowSince = now;
        if (now - r.slowSince > 0.8) {
            NLOG("what you turn on your friend's %s doesn't turn in their game: their own hand is on it (120)", NN(gun));
            return PartnerLetGo(hand);
        }
    } else r.slowSince = 0;
    if (fabsf(*left - shown) > (shown > 0 && shown < w.total ? 0.002f : 0.f)) TurnTo(*t, self, shown);
    t->want = shown, t->got = now, t->heldTill = now + 0.4;  // what they say of it waits meanwhile: OnThread
    if (now - r.sentAt >= 1.0 / 30 || off) {
        r.sentAt = now;
        HandEntry s = {};
        s.id = gun.id, s.epoch = gun.epoch, s.kind = PK_TURN, s.which = r.which, s.flags = p.beam ? PF_BEAM : 0;
        s.a[0] = shown, s.a[1] = (float)(r.hold << 8 | r.name), s.a[2] = (float)++r.seq;
        PartHand(s, CallObj0(H.mCompTransform, comp), hand);
        r.last = s;
        SendPart(s);
    }
    if (off) {
        for (Il2CppObject* b : BodiesOf(gun.key))  // a part of what's attached can't come off by itself
            if (b != gun.key && AttachmentOf(b) == comp) p.user = AskAttachOff(gun, comp, p.which = BodyName(b, gun.key), true);
    }
}
static void TurnLetGo(NetItem* gun, PartHold& p, int hand, int why, double now) {
    MyTurn& r = g_myTurn[hand];
    if (gun && !gun->mine && why == PE_THEIRS && TurnFix())  // dropped or put away meanwhile: their game turns it no further
        for (auto& t : gun->threads) {
            Il2CppObject* comp = PartOf(p);
            if (!comp || il2cpp_gchandle_get_target(t.h) != comp) continue;
            t.heldTill = -1e9;
            if (t.theirsAt > 0) t.want = t.theirs, t.got = now;
        }
    if (gun && r.since == p.since && r.seq && TightNear(r.kind, r.shown))
        for (auto& t : gun->threads) {
            Il2CppObject *comp = PartOf(p), *self = nullptr;
            if (!comp || il2cpp_gchandle_get_target(t.h) != comp || !TurnsOf(t, &self)) continue;
            r.shown = t.want = 0, t.got = now;
            TurnTo(t, self, 0);
        }
    if (r.seq) r.ends = 5, r.last.a[0] = r.shown;  // where the hand left it: that's newer than the last packet
    if (gun && fabsf(r.turns - r.start) > 0.05f) NLOG("you turned something on your friend's %s: %.2f turns left before, %.2f now (120)", NN(*gun), r.start, r.shown);
    r.since = -1;
}
static const int kTurnPart = PartnerAddPart({PH_TURN, "thread", "THREADTURN_OFF", TurnReach, nullptr, TurnHeld, TurnLetGo, 0.10f, 0.5f});

// ==== the beam (120; ATTACHBEAM_OFF) ====
struct BeamGrab { uint32_t gun = 0; GcHandle in = 0, part = 0, gp = 0; int entry = -1; double at = -1e9; };
static BeamGrab g_beam[2];
static bool BeamOn() {
    static const bool off = TEST_SWITCH("ATTACHBEAM_OFF");
    return !off && PartnerOn();
}
static void BeamForget(BeamGrab& b) {
    FreeHandle(b.in), FreeHandle(b.part), FreeHandle(b.gp);
    b = BeamGrab();
}
static bool BeamWaits(int hand) { return g_beam[hand].entry >= 0 && NowSec() - g_beam[hand].at < 0.1; }
// Which of the gun's attachments that grip belongs to, and what a hand on it does
static bool BeamPart(NetItem& gun, Il2CppObject* gp, Il2CppObject** part, int* entry) {
    if (!AO.tried) ResolveAttachOff();
    if (!AO.ok) return false;
    if (TurnOn())
        for (auto& t : ThreadsOf(gun)) {  // a quick-detach collar has a grip of its own
            Il2CppObject *comp = t.kind && TU.qdOk ? il2cpp_gchandle_get_target(t.h) : nullptr, *self = nullptr;
            if (UAlive(comp) && TurnsOf(t, &self) && RefAt(self, TU.qGp) == gp) return *part = comp, *entry = kTurnPart, true;
        }
    for (Il2CppObject* b : BodiesOf(gun.key)) {
        Il2CppObject *a = b == gun.key ? nullptr : AttachmentOf(b), *in = a && AttachedAt(a) ? RefAt(a, AO.offInter) : nullptr, *list = UAlive(in) ? RefAt(in, AO.offGps) : nullptr;
        int n = 0;
        ListAt(list, 0, &n);
        for (int i = 0; i < n && i < 32; i++) {
            if (ListAt(list, i, &n) != gp) continue;
            NetItem::Thread* t = TurnOn() ? ThreadOn(gun, a) : nullptr;
            Il2CppObject* self = nullptr;
            TurnWay w;
            if (t && !t->kind && TurnsOf(*t, &self) && TurnWayOf(*t, self, w)) return *part = a, *entry = kTurnPart, true;
            Il2CppObject* off = PieceOn("ATTACHOFF_OFF") ? ComesOff(a) : nullptr;
            return off ? (*part = off, *entry = kAttachOffPart, true) : false;
        }
    }
    return false;
}
// And whatever a hand of yours gets hold of there: the gun in their hand is never taken by it
static struct { bool tried = false; size_t offLine = 0, offOn = 0, offHover = 0; } BM;  // InteractionHand.distanceGrabLine, .distanceGrabActive, .distanceGrabHovering
static bool BeamAims(NetItem& n, Il2CppObject* ih, Il2CppObject** gp, Il2CppObject** part, int* entry) {
    if (!BM.offOn || !*(bool*)((char*)ih + BM.offOn)) return false;
    Il2CppObject* line = BM.offLine ? RefAt(ih, BM.offLine) : nullptr;
    const Pose from = ReadPose(CallObj0(H.mCompTransform, UAlive(line) ? line : ih));
    const Vec3 dir = QRot({from.qx, from.qy, from.qz, from.qw}, {0, 0, 1});
    float best = 0.08f;  // m beside it
    for (Il2CppObject* b : BodiesOf(n.key)) {
        Il2CppObject *a = b == n.key ? nullptr : AttachmentOf(b), *in = a && AttachedAt(a) ? RefAt(a, AO.offInter) : nullptr, *list = UAlive(in) ? RefAt(in, AO.offGps) : nullptr;
        int c = 0;
        ListAt(list, 0, &c);
        for (int i = 0; i < c && i < 32; i++) {
            Il2CppObject *g = ListAt(list, i, &c), *x = nullptr;
            int e = -1;
            if (!UAlive(g)) continue;
            const Vec3 p = GetPos(CallObj0(H.mCompTransform, g)), d = {p.x - from.px, p.y - from.py, p.z - from.pz};
            const float along = d.x * dir.x + d.y * dir.y + d.z * dir.z, off = sqrtf(fmaxf(0.f, d.x * d.x + d.y * d.y + d.z * d.z - along * along));
            if (along < 0 || along > 3 || off >= best || !BeamPart(n, g, &x, &e)) continue;
            best = off, *gp = g, *part = x, *entry = e;
        }
    }
    return *part != nullptr;
}
static std::string BeamName(Il2CppObject* go) {
    char nm[96] = "";
    return ObjName(go, nm, sizeof(nm)), std::string(nm);
}
static void BeamTell(NetItem& n, Il2CppObject* ih, Il2CppObject* gp, Il2CppObject* group, const char* what) {  // what took hold of the gun?
    static int logs = 0;
    if (logs++ >= 30) return;
    std::string from;
    int c = 0;
    Il2CppObject* list = UAlive(gp) && NA.offGpParents ? RefAt(gp, NA.offGpParents) : nullptr;
    ListAt(list, 0, &c);
    for (int i = 0; i < c && i < 4; i++) {
        Il2CppObject *p = ListAt(list, i, &c), *go = UAlive(p) ? CallObj0(H.mCompGameObject, p) : nullptr;
        if (UAlive(go)) from += (from.empty() ? "" : ", ") + BeamName(go);
    }
    Il2CppObject *go = UAlive(gp) ? CallObj0(H.mCompGameObject, gp) : nullptr, *thr = UAlive(group) && NA.throwType ? GetComponent(CallObj0(H.mCompGameObject, group), NA.throwType) : nullptr, *body = VrbBody(n.key),
                 *over = BM.offHover ? RefAt(ih, BM.offHover) : nullptr;
    NLOG("your hand had your friend's %s by '%s' (of %s): %s; beam %s, at %s, the group can be fetched %s, held still %s (120)", NN(n), UAlive(go) ? BeamName(go).c_str() : "?", from.empty() ? "?" : from.c_str(), what,
         BM.offOn && *(bool*)((char*)ih + BM.offOn) ? "on" : "off", over ? il2cpp_class_get_name(il2cpp_object_get_class(over)) : "nothing",
         UAlive(thr) && NA.offDistantGrabbable && *(bool*)((char*)thr + NA.offDistantGrabbable) ? "yes" : "no", UAlive(body) && GetVrbKinematic(n.key) ? "yes" : "no");
}
static bool BeamHas(Il2CppObject* in) {
    if (!in || !g_netPlayer || !BeamOn() || !NA.offGrabPoint || !NA.mForceDrop || !NetOn()) return false;
    const bool never = PieceOn("BEAMGUN_OFF");
    for (int h = 0; h < 2; h++) {
        BeamGrab& b = g_beam[h];
        Il2CppObject* ih = HandOf(g_netPlayer, h);
        if (!UAlive(ih) || RefAt(ih, IT.offHoldInteractable) != in) {
            if (b.in && NowSec() - b.at < 0.05 && il2cpp_gchandle_get_target(b.in) == in) return true;  // undone this very frame
            continue;
        }
        Il2CppObject *go = nullptr, *gp = RefAt(ih, NA.offGrabPoint), *part = nullptr;
        for (auto& n : g_net) {
            if (!GunInTheirHand(n) || (!never && !UAlive(gp))) continue;
            Il2CppObject* group = GroupLedBy(n);
            if (!group && !(never && MagJumped(h, n))) continue;
            if (!go) go = CallObj0(H.mCompGameObject, in);
            int entry = -1;
            if ((group ? CallObj0(H.mCompGameObject, group) : KeyGo(n.key)) != go) continue;
            if (!BM.tried) {
                BM.tried = true;
                if (Il2CppClass* K = FindClass("Footlong", "InteractionHand")) BM.offLine = FieldOff(K, "distanceGrabLine"), BM.offOn = FieldOff(K, "distanceGrabActive"), BM.offHover = FieldOff(K, "distanceGrabHovering");
            }
            if (PalmOutOfGun(n, h, gp)) return true;  // magpalm.inc
            if (MagJumped(h, n)) {  // from the magazine that goes into it: partmag.inc
                BeamForget(b);
                b.at = NowSec(), b.in = il2cpp_gchandle_new(in, false);
                SafeInvoke(NA.mForceDrop, in, nullptr, "letting go of the friend's gun");
                NLOG("your hand went from the magazine to your friend's %s: that's not taking it, it's back on the magazine (120)", NN(n));
                MagHandAgain(h);
                return true;
            }
            if (!UAlive(gp) || !BeamPart(n, gp, &part, &entry)) {
                if (!never || !AO.ok) continue;
                Il2CppObject* had = gp;
                part = nullptr, entry = -1;
                const bool aims = BeamAims(n, ih, &gp, &part, &entry);
                BeamTell(n, ih, had, group, aims ? "that's no attachment's; the one your beam points at instead" : "no attachment there: only let go");
                if (!aims) {
                    BeamForget(b);
                    b.at = NowSec(), b.in = il2cpp_gchandle_new(in, false);
                    SafeInvoke(NA.mForceDrop, in, nullptr, "letting go of the friend's gun");
                    return true;
                }
            }
            BeamForget(b);
            b.gun = n.id, b.entry = entry, b.at = NowSec();
            b.in = il2cpp_gchandle_new(in, false), b.part = il2cpp_gchandle_new(part, false), b.gp = il2cpp_gchandle_new(gp, false);
            SafeInvoke(NA.mForceDrop, in, nullptr, "letting go of the friend's gun");
            NLOG("your beam has the %s on your friend's %s: your hand is on that, not on the gun (120)", entry == kTurnPart ? "thread's part" : "attachment", NN(n));
            return true;
        }
    }
    return false;
}
static bool BeamSpot(int hand, uint32_t& gun, int& entry, PartSpot& s) {
    BeamGrab& b = g_beam[hand];
    Il2CppObject *part = b.part ? il2cpp_gchandle_get_target(b.part) : nullptr, *gp = b.gp ? il2cpp_gchandle_get_target(b.gp) : nullptr;
    NetItem* n = NetById(b.gun);
    const bool ok = n && GunInTheirHand(*n) && UAlive(part) && UAlive(gp);
    if (ok) {
        gun = b.gun, entry = b.entry;
        s.part = part, s.gp = gp, s.at = CallObj0(H.mCompTransform, part), s.where = GetPos(CallObj0(H.mCompTransform, gp));
        size_t k = 0;
        if (entry == kTurnPart) s.which = ThreadOn(*n, part, &k) ? (uint32_t)k : 0;
        else for (Il2CppObject* x : BodiesOf(n->key)) if (x != n->key && AttachmentOf(x) == part) s.which = BodyName(x, n->key);
    }
    b.entry = -1;  // `in` stays: asked again in this frame
    return ok;
}

// Does it turn with nobody's hand on it (a shot loosening it)?
struct TurnSelf { float from = 0, at = 0, want = 0; double moved = -1e9, seen = -1e9; };
static std::unordered_map<uint64_t, TurnSelf> g_turnSelf;
static int g_turnSelfLogs = 0;
static void TurnsAlone(double now) {
    if (g_turnSelf.size() > 200) g_turnSelf.clear();
    const bool byName = TurnFix();  // how g_turned is numbered: TurnHand
    for (auto& n : g_net) {
        if (n.lookalike || n.threads.empty() || g_turnSelfLogs >= 40 || !UAlive(n.key)) continue;
        for (auto& t : n.threads) {
            Il2CppObject *self = nullptr, *comp = il2cpp_gchandle_get_target(t.h);
            float* left = UAlive(comp) ? TurnsOf(t, &self) : nullptr;
            const uint64_t key = (uint64_t)n.id << 32 | t.hash;
            if (!left || !SaneF(*left)) { g_turnSelf.erase(key); continue; }
            TurnSelf& s = g_turnSelf[key];
            const bool hand = n.mine ? YourHandOn(comp, t.kind) || PuppetTurns(n, comp, t.kind, self) || g_turned.count((uint64_t)n.id << 8 | (byName ? TurnName(t) : 0)) : now < t.heldTill || t.want != s.want;
            if (now - s.seen > 1.0 || hand) s.from = *left, s.moved = -1e9;
            else if (n.mine ? *left != s.at : fabsf(*left - t.want) > fabsf(s.at - t.want) + 0.002f) s.moved = now;
            const float to = n.mine ? *left : s.moved == now ? *left : s.at;
            if (s.moved > 0 && (n.mine ? now - s.moved > 0.5 : s.moved == now)) {
                if (fabsf(to - s.from) >= 0.01f) {
                    g_turnSelfLogs++;
                    LOG("120: a %s turned by itself on %s%s: %.2f to %.2f turns", t.kind ? "collar" : "suppressor", n.mine ? "your " : "the copy of your friend's ", NN(n), s.from, to);
                }
                s.moved = -1e9, s.from = to;
            } else if (!n.mine) s.from = *left;
            s.at = *left, s.want = t.want, s.seen = now;
        }
    }
}

// The copy of their gun still has it until it's made anew
static struct { GcHandle go = 0; uint32_t gun = 0; double at = -1e9; } g_offSeen[2];
static void AttachTwice(double now) {
    for (int h = 0; h < 2; h++) {
        auto& o = g_offSeen[h];
        const PartHold& p = g_partHold[h];
        if (PartnerHolding(h) && (p.entry == kAttachOffPart || p.entry == kTurnPart) && MyPuppet(h, nullptr)) {
            Il2CppObject *a = PartOf(g_partHold[h]), *go = UAlive(a) ? CallObj0(H.mCompGameObject, a) : nullptr;
            if (!UAlive(go) || !UAlive(GetComponent(go, NA.vrbType))) continue;
            if (!o.go || il2cpp_gchandle_get_target(o.go) != go) FreeHandle(o.go), o.go = il2cpp_gchandle_new(go, false);
            o.gun = p.gun, o.at = now;
            continue;
        }
        if (!o.go) continue;
        Il2CppObject *go = il2cpp_gchandle_get_target(o.go), *v = UAlive(go) ? GetComponent(go, NA.vrbType) : nullptr;
        NetItem *g = NetById(o.gun), *n = UAlive(g_held[h].vrb) ? NetByKey(KeyVrb(g_held[h].vrb)) : nullptr;
        bool over = now - o.at > 1.0 || !UAlive(v) || !g || g->mine || !UAlive(g->key) || KeyVrb(v) != KeyVrb(g->key) || go == KeyGo(g->key);
        if (!over && n && n->mine && n->key != v) {
            char nm[96];
            over = true;
            if (DefHashOfKey(v, nm, sizeof(nm)) == DefHashOfKey(n->key, nm, sizeof(nm))) SetActive(go, false);
        }
        if (over) FreeHandle(o.go), o = {};
    }
}
// The friend's real hand has left something on the thread of your gun a hair before the end: on all the way, so it locks for both
static std::unordered_map<uint64_t, bool> g_pupTurned;
static bool PuppetOnGun(uint32_t gun);  // puppet.inc
#if !__has_include("puppet.inc")
static bool PuppetOnGun(uint32_t) { return false; }
#endif
static void TurnsLeft() {
    if (g_pupTurned.empty() && !PuppetsHold()) return;
    for (auto& n : g_net) {
        if (!n.mine || n.lookalike || n.threads.empty() || !UAlive(n.key)) continue;
        const bool any = PuppetOnGun(n.id);
        for (auto& t : n.threads) {
            const uint64_t key = (uint64_t)n.id << 32 | t.hash;
            auto was = g_pupTurned.find(key);
            if (t.kind || (!any && was == g_pupTurned.end())) continue;
            Il2CppObject *self = nullptr, *comp = il2cpp_gchandle_get_target(t.h);
            float* left = UAlive(comp) ? TurnsOf(t, &self) : nullptr;
            if (left && any && PuppetTurns(n, comp, t.kind, self)) { g_pupTurned[key] = true; continue; }
            if (was == g_pupTurned.end()) continue;
            g_pupTurned.erase(was);
            if (!left || YourHandOn(comp, t.kind)) continue;
            NLOG("your friend's hand left what's screwed on your %s at %.2f turns%s (120)", NN(n), *left, *left <= 0 ? ": it's locked" : TightNear(t.kind, *left) ? ", as good as the end: it's locked" : "");
            if (TightNear(t.kind, *left)) TurnTo(t, self, 0);
        }
    }
}
static void TurnFrame(double now) {  // after PartnerFrame
    if (AO.ok && PartnerOn() && NetOn()) AttachTwice(now);
    if (!TurnOn()) return;
    static uint32_t level = 0, peer = 0;
    static double last = 0;
    const float dt = (float)fmin(fmax(now - last, 0.001), 0.05);
    last = now;
    if (level != g_netLevel || peer != GroupSession()) {
        for (auto& i : g_turned) FreeHandle(i.second.on);
        g_turned.clear(), g_turnSelf.clear(), g_pupTurned.clear();
        for (auto& r : g_myTurn) r.ends = 0;
        level = g_netLevel, peer = GroupSession();
    }
    for (auto& r : g_myTurn) {
        if (r.ends <= 0 || now - r.sentAt < 1.0 / 30) continue;
        r.ends--, r.sentAt = now;
        r.last.flags = PF_END | (r.last.flags & PF_BEAM), r.last.a[2] = (float)++r.seq;
        SendPart(r.last);
    }
    for (auto i = g_turned.begin(); i != g_turned.end();) {
        Turned& r = i->second;
        NetItem* n = NetById((uint32_t)(i->first >> 8));
        Il2CppObject *comp = r.on ? il2cpp_gchandle_get_target(r.on) : nullptr, *self = nullptr;
        NetItem::Thread* t = n && n->mine && UAlive(n->key) && UAlive(comp) ? ThreadOn(*n, comp) : nullptr;
        float* left = t ? TurnsOf(*t, &self) : nullptr;
        TurnWay w;
        if (!left || now - r.said.at > 0.6 || !n->heldLocal || YourHandOn(comp, r.kind) || !TurnWayOf(*t, self, w) || (!r.last && PuppetTurns(*n, comp, r.kind, self))) {
            FreeHandle(r.on);
            i = g_turned.erase(i);
            continue;
        }
        ++i;
        const float want = fminf(r.want, w.total), was = *left;
        if (was == want) continue;
        float v = was + (want - was) * (1 - expf(-dt * 30));
        TurnTo(*t, self, fabsf(v - want) < 0.004f ? want : v);
        ThreadLog(*n, *t, was, want, now, true);
    }
    TurnsLeft();
    TurnsAlone(now);
}
