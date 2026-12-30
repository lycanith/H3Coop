// ==== rounds on a friend's slide or bolt that your hand moves, at once ====
// Here YOUR game shows them meanwhile

#include "rackround_rules.h"

struct Lead {
    uint32_t gun = 0;
    bool on = false, holding = false;
    RackGun g;
    RackRound r;
    float p = 0, speed = 0;           // where the slide is; how fast backwards, m/s
    float theirs = 0;                 // where theirs is, as last heard
    double at = 0, said = 0;          // the last look; when it last changed something
    uint32_t def = 0;
    bool fired = false;
    bool restKnown = false;
    Pose rest = {};                   // in the chamber, as the gun's item sees it
    Pose from = {};                   // the next one: where it was in the magazine, against where the slide would have it
    Vec3 axis = {};                   // the slide's whole way, as the item sees it
    float lag = 0;                    // so much of it before the bolt itself goes back (a carrier)
    Quat turn = {0, 0, 0, 1};         // the firearm, as the item sees it
    int fed = 0, ahead = 0;           // rounds it took out of the magazine; so many of them are still in it in the friend's game: hidden
    uint8_t shift = 0;                // NetItem::magShift at the start
    bool gives = false;               // theirs is drawn again from the next picture on, and then this one goes
    bool gap = false;                 // it was empty in theirs as well since the last one flew
    bool lifts = false;               // it comes by a lifter (pump guns): from below
    double agrees = 0, differs = 0;   // since when theirs shows the same; something else
    GcHandle disp = 0;
    uint32_t dispDef = 0;
    bool dispFired = false, shown = false;
    Pose is = {};                     // as the item sees it
    Vec3 gunAt = {}, gunV = {}, gunW = {};  // how the gun moves and turns, in the world
    Quat gunQ = {0, 0, 0, 1};
};
static Lead g_lead[2];
struct Fly {
    uint32_t gun = 0, def = 0, item = 0;
    bool fired = false, lies = false;
    GcHandle disp = 0;
    Pose at = {};
    Vec3 v = {}, turn = {};
    double since = 0, met = 0, over = -1;  // over: since when it goes over to theirs
};
static std::vector<Fly> g_fly;
static const double kFlyWaits = 1.6;
static struct {
    bool tried = false, ok = false;
    size_t type = 0, unlock = 0;                                                              // CyclicBolt
    size_t frame = 0;                                                                         // its Breech: whose axes it throws along
    size_t kind = 0, fixAt = 0, dir = 0, by = 0, least = 0, spin = 0, port = 0, push = 0, rear = 0, pushSpin = 0, feed = 0, lifter = 0;  // its Breech
    size_t bKind = 0, bV = 0, bW = 0, bFeed = 0, bFixAt = 0, bPort = 0;                       // BoltActionBreech; BoltAction
    const MethodInfo* mLength = nullptr;                                                      // RoundData.GetLength, mm
} RD;
static void ResolveRounds() {
    if (RD.tried) return;
    RD.tried = true;
    if (Il2CppClass* C = FindClass("Footlong.FirearmModules", "CyclicBolt")) {
        RD.type = FieldOff(C, "type"), RD.unlock = FieldOff(C, "boltUnlockDistance");
        if (Il2CppClass* B = FieldClass(FieldClass(C, "breeches"), "singleBreech")) {
            RD.kind = FieldOff(B, "ejectorType"), RD.fixAt = FieldOff(B, "fixedEjectorPosition"), RD.dir = FieldOff(B, "fixedEjectionDirection"), RD.by = FieldOff(B, "fixedEjectionMagnitude");
            RD.least = FieldOff(B, "fixedEjectionMinimumMagnitude"), RD.spin = FieldOff(B, "fixedEjectionTorque"), RD.port = FieldOff(B, "ejectionPortStart"), RD.push = FieldOff(B, "springEjectionVector");
            RD.rear = FieldOff(B, "springEjectionRearMagnitude"), RD.pushSpin = FieldOff(B, "springEjectionTorque"), RD.frame = FieldOff(B, "boltBreechParent");
            const size_t h = FieldOff(B, "connectedRoundHolder");
            Il2CppClass* H2 = FieldClass(B, "connectedRoundHolder");
            const size_t t = H2 ? FieldOff(H2, "thresholdPickUpRound") : 0, c = H2 ? FieldOff(H2, "roundCarrier") : 0;
            if (h && t >= 0x10 && c >= 0x10) RD.feed = h + t - 0x10, RD.lifter = h + c - 0x10;  // a struct inside: its offsets count a header that isn't there
        }
    }
    if (Il2CppClass* A = FindClass("Footlong.FirearmModules", "BoltAction")) {
        RD.bFixAt = FieldOff(A, "fixedEjectorPosition"), RD.bPort = FieldOff(A, "ejectionPortStart");
        if (Il2CppClass* B = ElementClass(FieldClass(A, "breeches"))) RD.bKind = FieldOff(B, "ejectorType"), RD.bV = FieldOff(B, "ejectVelocityLinear"), RD.bW = FieldOff(B, "ejectVelocityAngular"), RD.bFeed = FieldOff(B, "<MagazineLoadThreshold>k__BackingField");
    }
    if (NA.RoundData) RD.mLength = FindMethod(NA.RoundData, "GetLength", 0);
    RD.ok = RD.kind && RD.fixAt && RD.dir && RD.by && RD.least && RD.spin && RD.port && RD.push && RD.rear && RD.pushSpin && RD.feed && RD.lifter;
    LOG("rounds on a friend's slide go with your hand at once: %s; bolt actions: %s (120)", !RD.ok ? "something missing" : PieceOn("RACKROUNDS_OFF") ? "yes" : "switched off",
        RD.bKind && RD.bV && RD.bW && RD.bFeed && RD.bFixAt && RD.bPort ? "too" : "not");
}
static bool RoundsOn() { return ResolveRounds(), NA.mirrorOk && PieceOn("RACKROUNDS_OFF"); }

static void DropDisplay(GcHandle& h) {
    if (Il2CppObject* d = h ? il2cpp_gchandle_get_target(h) : nullptr) {
        Il2CppObject* go = DisplayGo0(d);
        if (!(NA.mDisplayDispose && SafeCall(NA.mDisplayDispose, d, nullptr, "removing a round model")) && go) DestroyLater(go);
    }
    FreeHandle(h);
    h = 0;
}
static GcHandle NewRoundDisplay(uint32_t def, bool fired) {
    Il2CppObject *rd = MakeRound(def, fired), *d = rd ? il2cpp_object_new(NA.RoundDisplay) : nullptr;
    void* a[1] = {rd};
    if (!d || !SafeCall(NA.mDisplayCtor, d, a, "making a round model")) return 0;
    GcHandle h = il2cpp_gchandle_new(d, false);
    SafeCall(NA.mDisplayUpdate, d, nullptr, "drawing a round model");
    return h;
}
static void PutDisplay(GcHandle h, const Pose& w) {
    Il2CppObject *d = h ? il2cpp_gchandle_get_target(h) : nullptr, *go = d ? DisplayGo0(d) : nullptr;
    if (!go) return;
    if (!GoActive(go)) SetActive(go, true);
    SetPosRot(CallObj0(U.mGoGetTransform, go), {w.px, w.py, w.pz}, {w.qx, w.qy, w.qz, w.qw});
}
static float RoundLength(uint32_t def) {
    static std::unordered_map<uint32_t, float> known;
    auto k = known.find(def);
    if (k != known.end()) return k->second;
    Il2CppObject* rd = RD.mLength ? MakeRound(def, false) : nullptr;
    const float mm = rd ? BoxedFloat(SafeInvoke(RD.mLength, rd, nullptr, "how long a round is")) : 0.f;
    return known[def] = mm > 1 && mm < 200 ? mm * 0.001f : 0.03f;
}

static void LeadEnd(Lead& l) {
    DropDisplay(l.disp);
    l = Lead();
}
static void ShowItem(uint32_t id, bool show) {
    NetItem* n = NetById(id);
    void* arr = n && UAlive(n->key) ? GetComponentsDeep(KeyGo(n->key), U.rendererType) : nullptr;
    for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c && i < 32; i++) SetForceOff((Il2CppObject*)ArrayAt(arr, i), !show);
}
static void FlyEnd(size_t i) {
    if (g_fly[i].item) ShowItem(g_fly[i].item, true);
    DropDisplay(g_fly[i].disp);
    g_fly.erase(g_fly.begin() + (long)i);
}
static bool FliesOf(uint32_t gun) {
    for (auto& f : g_fly) if (f.gun == gun && !f.item) return true;
    return false;
}
// What of the friend's drawings of a gun isn't shown, because yours are (MoveMirror)
static bool RoundLed(const NetItem& n, size_t i) {
    for (auto& l : g_lead) if (l.on && !l.gives && l.gun == n.id) return i < 2 || (int)i < 2 + l.fed - (int8_t)(n.magShift - l.shift);  // as of now: their word may just have come
    return false;
}
static Pose MirrorIn(NetItem& n, const NetItem::Mirror& m) {  // as the item sees it, also one that sits in its magazine
    Pose inMag;
    if (!m.onMag || !MirrorMag(n, &inMag)) return m.rel;
    return PoseRel(GoPose(KeyGo(n.key)), PoseMul(inMag, m.rel));
}
static Pose Moved(Pose p, Vec3 by, float k) { return p.px += by.x * k, p.py += by.y * k, p.pz += by.z * k, p; }
static float LeadWay(const Lead& l, float p) { return fmaxf(0.f, p - l.lag); }
// The next round out of its one magazine
static bool NextRound(NetItem& n, const Lead& l, uint32_t* def, int* drawn) {
    void* mags = MagsOf(n);
    if (!mags || il2cpp_array_length(mags) != 1) return false;
    const size_t i = 2 + (size_t)l.ahead;
    *drawn = -1;
    if (i < n.mirror.size() && n.mirror[i].on && n.mirror[i].def) return *def = n.mirror[i].def, *drawn = (int)i, true;
    if (n.rounds.size() != 1 || (size_t)l.ahead >= n.rounds[0].size()) return false;  // a tube: none of them can be seen
    return (*def = n.rounds[0][(size_t)l.ahead].first) != 0;
}
static void CountAhead(NetItem& n, Lead& l) {
    const int gone = (int8_t)(n.magShift - l.shift);
    if (gone > l.fed) l.fed = gone;
    l.ahead = l.fed - gone;
}
// 0.67, "pulling back the slide also made up an imaginary bullet that came out"
static bool LiesOpen(const Lead& l) { return l.theirs > 0.03f && PieceOn("CHAMBERLIES_OFF"); }
static bool LeadReads(Lead& l, NetItem& n, float p) {  // what the friend's game says is in there
    const auto &ch = n.mirror[0], &br = n.mirror[1];
    l.r = RackRound(), l.r.was = p, l.fed = l.ahead = 0, l.shift = n.magShift, l.def = 0;
    if (br.on && br.def) {
        l.r.st = RR_ON, l.r.held = true, l.def = br.def, l.fired = br.fired;
        l.rest = Moved(br.curInit ? br.cur : br.rel, l.axis, -LeadWay(l, p)), l.restKnown = true;
    } else if (ch.on && ch.def) l.r.st = LiesOpen(l) && p > 0.03f ? RR_LIES : RR_SHUT, l.def = ch.def, l.fired = ch.fired, l.rest = ch.curInit ? ch.cur : ch.rel, l.restKnown = true;
    if (!l.restKnown) {  // nothing in it: where one would be
        Il2CppObject *c = ChamberOf(BarrelsOf(n), 0), *t = UAlive(c) ? CallObj0(H.mCompTransform, c) : nullptr;
        if (!UAlive(t)) return false;
        l.rest = PoseRel(GoPose(KeyGo(n.key)), ReadPose(t)), l.restKnown = true;
    }
    if (l.def) l.g.longer = l.g.bolt ? -RoundLength(l.def) / l.g.len : RoundLength(l.def) / fabsf(l.g.len);
    return true;
}
static bool LeadGun(Lead& l, NetItem& n, Il2CppObject* bolt, bool action) {  // how this gun throws and feeds
    if (action) {
        void* all = NA.offBaBreeches ? RefAt(bolt, NA.offBaBreeches) : nullptr;
        Il2CppObject* b = all && il2cpp_array_length(all) == 1 ? (Il2CppObject*)ArrayAt(all, 0) : nullptr;
        if (!b || !(RD.bKind && RD.bV && RD.bW && RD.bFeed && RD.bFixAt && RD.bPort)) return false;
        l.g.bolt = true, l.g.spring = *(int*)((char*)b + RD.bKind) == 1, l.g.ejectAt = FloatAt(bolt, l.g.spring ? RD.bPort : RD.bFixAt), l.g.feedAt = FloatAt(b, RD.bFeed);
        l.g.dir = *(Vec3*)((char*)b + RD.bV), l.g.spin = *(Vec3*)((char*)b + RD.bW), l.g.len = FloatAt(bolt, BO.len);
    } else {
        Il2CppObject *all = NA.offCbBreeches ? RefAt(bolt, NA.offCbBreeches) : nullptr, *b = all && NA.offSingleBreech ? RefAt(all, NA.offSingleBreech) : nullptr;
        if (!b || !RD.ok) return false;
        auto v3 = [&](size_t off) { return *(Vec3*)((char*)b + off); };
        l.g.spring = *(uint8_t*)((char*)b + RD.kind) == 1, l.g.ejectAt = FloatAt(b, l.g.spring ? RD.port : RD.fixAt), l.g.feedAt = FloatAt(b, RD.feed), l.g.len = FloatAt(bolt, RK.bLen);
        l.g.dir = v3(l.g.spring ? RD.push : RD.dir), l.g.spin = v3(l.g.spring ? RD.pushSpin : RD.spin), l.g.by = FloatAt(b, l.g.spring ? RD.rear : RD.by), l.g.least = FloatAt(b, RD.least);
        l.lifts = RefAt(b, RD.lifter) != nullptr;
        if (Il2CppObject* t = RD.frame && PieceOn("THROWAS_OFF") ? RefAt(b, RD.frame) : nullptr; UAlive(t)) {
            const Pose f = PoseRel(GoPose(KeyGo(n.key)), ReadPose(t));
            l.turn = {f.qx, f.qy, f.qz, f.qw};
        }
        if (RD.type && RD.unlock && *(int*)((char*)bolt + RD.type) < 0) {  // a bolt in a carrier: that goes back a little by itself first
            float d = FloatAt(bolt, RD.unlock);
            if (d > 0.5f) d *= 0.001f;
            if (d > 0 && d < 0.3f * l.g.len) l.lag = d / l.g.len;
        }
    }
    if (!SaneF(l.g.feedAt) || l.g.feedAt < 0.05f || l.g.feedAt > 1) l.g.feedAt = 0.6f;
    return SaneF(l.g.ejectAt) && SaneF(l.g.len) && fabsf(l.g.len) > 0.001f && SaneF(l.g.by) && SaneF(l.g.least) && SaneF(VDot(l.g.dir, l.g.dir)) && SaneF(VDot(l.g.spin, l.g.spin));
}

static void ThrowRound(Lead& l, NetItem& n, float p, double now) {
    Fly f;
    const Pose gun = GoPose(KeyGo(n.key)), at = Moved(l.rest, l.axis, LeadWay(l, p));
    f.gun = n.id, f.def = l.def, f.fired = l.fired, f.since = now, f.at = PoseMul(gun, at);
    Vec3 v, w;
    RackThrow(l.g, l.speed, &v, &w);
    const Quat q = l.g.bolt ? Quat{f.at.qx, f.at.qy, f.at.qz, f.at.qw} : QMul({gun.qx, gun.qy, gun.qz, gun.qw}, l.turn);
    f.v = QRot(q, v), f.turn = QRot(q, w);
    // the gun's own movement comes on top, its turning too, as at the round [V
    if (!PieceOn("THROWAS_OFF")) f.v = VAdd(f.v, l.gunV, 1.f);
    else if (!l.g.bolt) f.v = VAdd(f.v, VAdd(l.gunV, VCross(l.gunW, VAdd(PosOf(f.at), {gun.px, gun.py, gun.pz}, -1.f)), 1.f), 1.f), f.turn = VAdd(f.turn, l.gunW, 1.f);
    if (PieceOn("EJECTNOW_OFF")) f.disp = l.disp && l.dispDef == l.def && l.dispFired == l.fired ? l.disp : NewRoundDisplay(l.def, l.fired);
    if (f.disp && f.disp == l.disp) l.disp = 0, l.dispDef = 0, l.shown = false;
    if (g_fly.size() > 11) FlyEnd(0);
    g_fly.push_back(f);
    static int logs = 0;
    if (LogMore(logs, 60)) NLOG("your hand threw a %s round out of your friend's %s: seen at once, %.1f m/s, the slide at %.1f (120)", f.fired ? "spent" : "live", NN(n), sqrtf(VDot(v, v)), l.speed);
}
// Every picture in which your hand has the slide (or it runs shut after your hand)
static void LeadAt(int hand, NetItem& n, Il2CppObject* bolt, Il2CppObject* firearm, bool action, float p, Vec3 axis, bool stuck, double now, float theirs) {
    Lead& l = g_lead[hand];
    if (l.on && l.gun != n.id) LeadEnd(l);
    if (!RoundsOn() || stuck || n.mine || n.stored) {
        if (l.on) LeadEnd(l);
        return;
    }
    Lead& o = g_lead[!hand];
    if (!l.on && o.on && o.gun == n.id) l = o, o = Lead();  // your other hand went on with it
    if (!l.on) {
        if (n.mirror.size() < 2 || n.lookalike || !UAlive(n.key) || !UAlive(firearm) || !SaneF(p)) return;
        void* barrels = BarrelsOf(n);
        std::vector<Il2CppObject*> ds;
        if (!barrels || il2cpp_array_length(barrels) != 1) return;  // more than one: as before
        RoundDisplaysOf(n, ds);
        if (g_magDisplaysFrom != 2) return;
        l = Lead(), l.gun = n.id, l.theirs = theirs;
        const Pose gun = GoPose(KeyGo(n.key)), f = PoseRel(gun, ReadPose(CallObj0(H.mCompTransform, firearm)));
        l.turn = {f.qx, f.qy, f.qz, f.qw}, l.axis = QRot({-gun.qx, -gun.qy, -gun.qz, gun.qw}, axis);
        if (!LeadGun(l, n, bolt, action) || !LeadReads(l, n, p)) return void(l = Lead());
        l.on = true, l.p = p, l.at = l.said = now, l.gunAt = {gun.px, gun.py, gun.pz}, l.gunQ = {gun.qx, gun.qy, gun.qz, gun.qw};
    }
    l.holding = true, l.theirs = theirs;
    const float dt = (float)(now - l.at);
    if (dt > 1e-4f) {
        const Pose gun = GoPose(KeyGo(n.key));
        const float s = (p - l.p) * fabsf(l.g.len) / dt;
        l.speed = s > l.speed ? s : l.speed + (s - l.speed) * fminf(1.f, dt * 40);
        if (dt < 0.2f) {
            const Vec3 v = VAdd({0, 0, 0}, VAdd({gun.px, gun.py, gun.pz}, l.gunAt, -1.f), 1 / dt);
            l.gunV = VDot(v, v) < 36 ? VAdd(VAdd({0, 0, 0}, l.gunV, 0.7f), v, 0.3f) : Vec3{0, 0, 0};
            Quat d = QMul({gun.qx, gun.qy, gun.qz, gun.qw}, QInv(l.gunQ));
            if (d.w < 0) d = {-d.x, -d.y, -d.z, -d.w};
            const Vec3 w = VAdd({0, 0, 0}, {d.x, d.y, d.z}, 2 / dt);
            l.gunW = VDot(w, w) < 400 ? VAdd(VAdd({0, 0, 0}, l.gunW, 0.7f), w, 0.3f) : Vec3{0, 0, 0};
        }
        l.gunAt = {gun.px, gun.py, gun.pz}, l.gunQ = {gun.qx, gun.qy, gun.qz, gun.qw}, l.at = now;
    }
    l.p = p;
    uint32_t def = 0;
    int drawn = -1;
    CountAhead(n, l);
    const bool next = l.r.st == RR_NONE && NextRound(n, l, &def, &drawn);
    const RackDid d = RackRoundStep(l.r, l.g, PieceOn("SLOWRACK_OFF") ? RackSeen(l.g, l.r, p, theirs, l.speed) : p, next);
    if (d.threw) ThrowRound(l, n, d.at, now), l.def = 0, l.gap = false, l.said = now;
    if (d.fed) {
        l.def = def, l.fired = false, l.said = now;
        l.g.longer = l.g.bolt ? -RoundLength(l.def) / l.g.len : RoundLength(l.def) / fabsf(l.g.len);
        const Pose with = Moved(l.rest, l.axis, LeadWay(l, l.g.feedAt)), at = drawn >= 0 ? MirrorIn(n, n.mirror[drawn]) : with;
        l.from = l.lifts || drawn < 0 ? Moved(with, QRot(l.turn, {0, -0.02f, 0}), 1.f) : at;
        l.from.px -= with.px, l.from.py -= with.py, l.from.pz -= with.pz;
        l.fed++, l.ahead++;
    }
    if (d.shut) l.said = now;
}
static void LeadDraw(Lead& l, NetItem& n) {
    const bool has = l.r.st != RR_NONE && l.def;
    if (!has) {
        Il2CppObject *d = l.disp ? il2cpp_gchandle_get_target(l.disp) : nullptr, *go = d ? DisplayGo0(d) : nullptr;
        if (go && l.shown) SetActive(go, false);
        l.shown = false;
        return;
    }
    if (l.disp && (l.dispDef != l.def || l.dispFired != l.fired)) DropDisplay(l.disp);
    if (!l.disp) l.disp = NewRoundDisplay(l.def, l.fired), l.dispDef = l.def, l.dispFired = l.fired;
    l.is = l.r.st == RR_SHUT || l.r.st == RR_LIES ? l.rest : Moved(l.rest, l.axis, LeadWay(l, l.p));
    if (const float k = RackAway(l.r, l.g, l.p)) {
        l.is.px += l.from.px * k, l.is.py += l.from.py * k, l.is.pz += l.from.pz * k;
        Pose b = l.is;
        b.qx = l.from.qx, b.qy = l.from.qy, b.qz = l.from.qz, b.qw = l.from.qw;
        l.is = Lerp(l.is, b, k);
    }
    l.shown = true;
    PutDisplay(l.disp, PoseMul(GoPose(KeyGo(n.key)), l.is));
}
static void LeadsLate() {  // the gun was put somewhere else since (MirrorLate)
    for (auto& l : g_lead) {
        NetItem* n = l.on && l.shown ? NetById(l.gun) : nullptr;
        if (n && UAlive(n->key)) PutDisplay(l.disp, PoseMul(GoPose(KeyGo(n->key)), l.is));
    }
}
// Theirs takes over once your hand and the slide are done, nothing you threw is still waited for, and both say the same
static void LeadStep(Lead& l, double now) {
    NetItem* n = NetById(l.gun);
    if (!n || n->mine || n->stored || !UAlive(n->key) || n->mirror.size() < 2) return LeadEnd(l);
    const auto &ch = n->mirror[0], &br = n->mirror[1];
    CountAhead(*n, l);
    const bool theirs = ch.on || br.on;
    if (!theirs) l.gap = true;
    if (l.r.st == RR_NONE && (l.p < 0.03f || LiesOpen(l)) && l.gap && ch.on && ch.def && !br.on) l.r.st = l.p < 0.03f ? RR_SHUT : RR_LIES, l.def = ch.def, l.fired = ch.fired, l.rest = ch.rel, l.said = now;  // one came there that couldn't be known here
    const bool has = l.r.st != RR_NONE;
    const auto& t = br.on ? br : ch;
    const bool same = has == theirs && (!has || (t.def == l.def && t.fired == l.fired)) && (l.r.st != RR_SHUT || (ch.on && !br.on)), waits = FliesOf(l.gun);
    if (same) l.differs = 0, l.agrees = l.agrees ? l.agrees : now;
    else l.agrees = 0, l.differs = l.differs ? l.differs : now;
    const bool holding = l.holding;
    l.holding = false;  // LeadAt says so anew in every picture
    if (l.gives && !holding) return LeadEnd(l);
    l.gives = !holding && !waits && same && now - l.agrees > 0.1;
    if (!same && !waits && now - l.differs > 0.9 && now - l.said > 0.9) {
        static int logs = 0;
        if (LogMore(logs, 20)) NLOG("the rounds in your friend's %s are others than your pull made of them: theirs are shown (120)", NN(*n));
        return LeadEnd(l);
    }
    LeadDraw(l, *n);
}

// ==== in the air ====

static bool FlyHits(Vec3 a, Vec3 b, Vec3* at, bool clear) {  // clear: off the gun already, so tables and things that lie about stop it too
    const Vec3 way = VAdd(b, a, -1.f);
    const float len = sqrtf(VDot(way, way));
    if (!g_mSphereCast || !g_bodyMask || len < 1e-4f) return false;
    alignas(8) char hit[96] = {};  // RaycastHit
    if (!((bool (*)(Vec3, float, Vec3, void*, float, int, int, const MethodInfo*))MethodPtr(g_mSphereCast))(a, 0.005f, VNorm(way), hit, len, g_bodyMask | (clear ? 1 : 0), 1 /* ignore triggers */, g_mSphereCast)) return false;
    return *at = a, true;
}
// Has something small gone through a floor or wall on its way?
static bool CasingThrough(Vec3 a, Vec3 b, Vec3* at, Vec3* out) {
    const Vec3 way = VAdd(b, a, -1.f);
    const float len = sqrtf(VDot(way, way));
    if (!g_mSphereCast || !g_bodyMask || !(len > 0.01f) || len > 3) return false;
    alignas(8) float hit[24] = {};  // RaycastHit: the point, the normal, the face, the distance
    const Vec3 to = VNorm(way);
    if (!((bool (*)(Vec3, float, Vec3, void*, float, int, int, const MethodInfo*))MethodPtr(g_mSphereCast))(a, 0.003f, to, hit, len, g_bodyMask, 1 /* ignore triggers */, g_mSphereCast)) return false;
    if (hit[7] > len - 0.01f) return false;  // only touching it: the physics' own business
    *out = {hit[3], hit[4], hit[5]}, *at = VAdd(VAdd(a, to, hit[7]), *out, 0.004f);
    return SaneF(at->x) && SaneF(at->y) && SaneF(at->z) && VDot(*out, *out) > 0.5f;
}
static void FlyFrame(double now, float dt) {
    dt = fmaxf(0.f, fminf(dt, 0.05f));
    for (size_t i = 0; i < g_fly.size();) {
        Fly& f = g_fly[i];
        if (!f.lies) {
            f.v.y -= 9.81f * dt;
            const Vec3 a = {f.at.px, f.at.py, f.at.pz}, b = VAdd(a, f.v, dt);
            Vec3 stop;
            NetItem* g = NetById(f.gun);
            const bool clear = PieceOn("THROWAS_OFF") && (!g || !UAlive(g->key) || Dist2(a, PosOf(GoPose(KeyGo(g->key)))) > 0.36f);
            if (f.disp && FlyHits(a, b, &stop, clear)) f.v = {f.v.x * 0.3f, fabsf(f.v.y) > 1 ? -f.v.y * 0.25f : 0.f, f.v.z * 0.3f}, f.turn = VAdd({0, 0, 0}, f.turn, 0.3f), f.lies = f.v.y == 0;
            else f.at.px = b.x, f.at.py = b.y, f.at.pz = b.z;
            const float w = sqrtf(VDot(f.turn, f.turn));
            if (w > 0.01f) {
                const float s = sinf(w * dt / 2) / w;
                const Quat q = QMul({f.turn.x * s, f.turn.y * s, f.turn.z * s, cosf(w * dt / 2)}, {f.at.qx, f.at.qy, f.at.qz, f.at.qw});
                const float l = sqrtf(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
                f.at.qx = q.x / l, f.at.qy = q.y / l, f.at.qz = q.z / l, f.at.qw = q.w / l;
            }
        }
        if (!f.item && !f.fired) for (auto& n : g_net) {  // a live one is an item of theirs: has it come?
            if (n.mine || n.lookalike || n.defHash != f.def || n.madeAt < f.since || n.kind != NK_WORLD || !UAlive(n.key)) continue;
            bool taken = false;
            for (auto& o : g_fly) taken |= o.item == n.id;
            NetItem* g = NetById(f.gun);
            if (taken || (g && UAlive(g->key) && Dist2(GetPos(KeyTransform(n.key)), GetPos(KeyTransform(g->key))) > 9)) continue;
            f.item = n.id, f.met = now;
            static int logs = 0;
            if (LogMore(logs, 40)) NLOG("the live round your hand threw out: theirs came %.0f ms after it, and takes over (120)", (now - f.since) * 1000);
            if (f.disp) ShowItem(n.id, false);
            break;
        }
        bool over = !f.item && now - f.since > kFlyWaits;
        if (over) {
            static int logs = 0;
            if (LogMore(logs, 20)) NLOG("the round your hand threw out of your friend's gun: theirs gave none, it's gone again (120)");
        }
        Pose at = f.at;
        if (f.item) {
            NetItem* n = NetById(f.item);
            // 0.59, "stutter for a slight second when launched out of their gun". theirs came 0.1 s after yours
            const bool on = PieceOn("FLYON_OFF"), theirs = n && UAlive(n->key);
            if (f.over < 0 && (!on || f.lies || !theirs || now - f.met > 0.9)) f.over = on ? now : f.met;
            const float far = theirs ? sqrtf(Dist2(PosOf(f.at), PosOf(GoPose(KeyGo(n->key))))) : 0, k = f.over < 0 ? 0 : (float)((now - f.over) / (on ? 0.3 + fminf(far, 1.f) * 0.3 : 0.2));
            over = !n || n->mine || n->kind != NK_WORLD || !UAlive(n->key) || k >= 1 || !f.disp;
            if (!over && k > 0) at = Lerp(f.at, GoPose(KeyGo(n->key)), on ? k * k * (3 - 2 * k) : k);
        }
        if (over) {
            FlyEnd(i);
            continue;
        }
        PutDisplay(f.disp, at);
        i++;
    }
}
// Their game threw a spent case out of that gun
static void FlyBecomes(uint32_t gun, uint32_t def, Pose* at, Vec3* v, Vec3* turn) {
    for (size_t i = 0; i < g_fly.size(); i++) {
        Fly& f = g_fly[i];
        if (!f.fired || f.def != def || f.gun != gun) continue;
        static int logs = 0;
        if (LogMore(logs, 40)) NLOG("the spent case your hand threw out: theirs came %.0f ms after it, and takes over (120)", (NowSec() - f.since) * 1000);
        if (f.disp) *at = f.at, *v = f.v, *turn = f.turn;
        return FlyEnd(i);
    }
}
static void RoundsForget() {
    for (auto& l : g_lead) if (l.on) LeadEnd(l);
    while (!g_fly.empty()) FlyEnd(0);
}
static void LeadsFrame(double now, float dt) {  // after the friend's drawings were moved
    static uint32_t level = 0;
    if (level != g_netLevel) RoundsForget(), level = g_netLevel;
    for (auto& l : g_lead) if (l.on) LeadStep(l, now);
    if (!g_fly.empty()) FlyFrame(now, dt);
}
