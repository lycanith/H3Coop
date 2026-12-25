// ==== your hand on the friend's rolling block ====
// Remington's rolling block and the Nagant M1877

enum { kRollWhat = 20, RW_HAND = 16, RW_KIND, RW_HAMMER };
static struct {
    bool tried = false, ok = false;
    size_t inter = 0, tr = 0, axis = 0, range = 0, open = 0, pos = 0, moves = 0, dir = 0, lerp = 0, from = 0, can = 0, audio = 0;
} RO;
static bool RollOn() {
    if (RO.tried) return RO.ok;
    if (!StateOn()) return false;
    RO.tried = true;
    if (Il2CppClass* B = FindClass("Footlong.FirearmModules", "RollingBlock")) {
        RO.inter = FieldOff(B, "interactable"), RO.tr = FieldOff(B, "transform"), RO.axis = FieldOff(B, "motionAxis"), RO.range = FieldOff(B, "angleRange"), RO.open = FieldOff(B, "open");
        RO.pos = FieldOff(B, "<PositionNrm>k__BackingField"), RO.moves = FieldOff(B, "<animating>k__BackingField"), RO.dir = FieldOff(B, "animDir"), RO.lerp = FieldOff(B, "animatingLerp"), RO.from = FieldOff(B, "animStartPos");
        RO.can = FieldOff(B, "<canMove>k__BackingField"), RO.audio = FieldOff(B, "audio");
        RO.ok = DoorOn() && PST.k[SK_ROLLING].ok && RO.inter && RO.tr && RO.axis && RO.range && RO.open && RO.pos && RO.moves && RO.dir && RO.lerp && RO.from && RO.can;
    }
    LOG("the rolling block of the friend's rifle: %s (120)", RO.ok ? "your hand can open and shut it" : "only they can");
    return RO.ok;
}
static Il2CppObject* RollOf(NetItem& n, Il2CppObject** gun) {  // no Unity object
    Il2CppObject *g = RollOn() ? FirstIn(n, TD.gun) : nullptr, *d = g && AC.offType && *(int*)((char*)g + AC.offType) == BT_ROLLING ? RefAt(g, PST.gRolling) : nullptr;
    *gun = g;
    return d && UAlive(RefAt(d, RO.tr)) ? d : nullptr;
}

// ==== owner ====
static bool RollDo(NetItem& gun, Rd& in, int, Wr& out, uint8_t& why) {
    Il2CppObject *g = nullptr, *d = RollOf(gun, &g), *i = d ? RefAt(d, RO.inter) : nullptr;
    if (!d) return why = RW_KIND, false;
    if (BoolAt(d, RO.moves) || (UAlive(i) && CallBool0(NA.mIsHeld, i))) return why = RW_HAND, false;
    const int seen = GetSeen(in), is = BoolAt(d, RO.open) ? 1 : 0;
    if (seen < 0 || seen == is) {  // else you both did the same in that moment: it stays
        if (!BoolAt(d, RO.can)) return why = RW_HAMMER, false;
        FloatAt(d, RO.from) = FloatAt(d, RO.pos), FloatAt(d, RO.lerp) = 0, BoolAt(d, RO.dir) = !is, BoolAt(d, RO.moves) = true;
        if (!is) BoolAt(d, RO.open) = true, BreechSound(d, RO.audio, RefAt(d, RO.tr));
        NLOG("%s: your friend %s its rolling block (120)", NN(gun), is ? "shuts" : "opens");
        out.u8((uint8_t)!is);
    } else out.u8((uint8_t)is);
    return true;
}

// ==== your hand on theirs ====
struct MyRoll { bool ok = false; Vec3 pivot = {}, spot = {}, axis = {}; float from = 0, last = 0; };
static MyRoll g_myRoll[2];
static bool RollReach(NetItem& gun, Vec3 hand, PartSpot& s) {
    Il2CppObject *g = nullptr, *d = RollOf(gun, &g), *i = d ? RefAt(d, RO.inter) : nullptr, *go = UAlive(i) ? CallObj0(H.mCompGameObject, i) : nullptr;
    if (!UAlive(go) || (StateTheirs(gun.id, SK_ROLLING, 0) <= 0.001f && !HammerBack(g))) return false;  // shut, the hammer down: it can't move
    void* gps = GG.type ? GetComponentsDeep(go, GG.type) : nullptr;
    Il2CppObject *gp = gps && il2cpp_array_length(gps) ? (Il2CppObject*)ArrayAt(gps, 0) : nullptr, *at = CallObj0(H.mCompTransform, UAlive(gp) ? gp : i);
    if (!UAlive(at)) return false;
    s.part = s.at = at, s.where = GetPos(at);
    if (UAlive(gp)) s.gp = gp;
    return true;
}
static float RollLead(int hand, NetItem& n, Vec3 to, bool first, double now) {  // where your hand has it
    MyRoll& m = g_myRoll[hand];
    Il2CppObject *g = nullptr, *d = RollOf(n, &g), *t = d ? RefAt(d, RO.tr) : nullptr, *up = UAlive(t) && H.mGetParent ? CallObj0(H.mGetParent, t) : nullptr;
    if (!UAlive(t)) return m.from;
    const Pose gun = ReadPose(KeyTransform(n.key));
    const float theirs = StateTheirs(n.id, SK_ROLLING, 0), range = FloatAt(d, RO.range);
    if (first) {
        const Pose w = ReadPose(UAlive(up) ? up : t);
        const int axis = *(int*)((char*)d + RO.axis);
        const Vec3 ax = QRot({w.qx, w.qy, w.qz, w.qw}, {axis == 0 ? 1.f : 0.f, axis == 1 ? 1.f : 0.f, axis == 2 ? 1.f : 0.f});
        m = MyRoll();
        m.axis = QRot(QInv({gun.qx, gun.qy, gun.qz, gun.qw}), ax), m.pivot = InPose(gun, GetPos(t)), m.spot = InPose(gun, to), m.from = theirs, m.ok = true;
    }
    if (!m.ok || !(fabsf(range) >= 1)) return m.from;
    const Vec3 a = VAdd(m.spot, m.pivot, -1.f), b = VAdd(InPose(gun, to), m.pivot, -1.f);
    float deg = TurnAbout(&m.axis.x, &a.x, &b.x);
    if (TurnsOn()) deg = m.last = TurnOn(deg, m.last);
    float x = m.from + deg / range;
    if (m.from <= 0.001f && theirs <= 0.001f && (!HammerBack(g) || deg / range * fabsf(range) < 10)) x = 0;
    x = !std::isfinite(x) || x < 0 ? 0 : x > 1 ? 1 : x;
    LeadSet(hand, n.id, SK_ROLLING, 0, x, theirs, 1, now);
    return x;
}
static void RollHeldBy(NetItem& gun, PartHold& p, int hand, double now) {
    Vec3 to, from;
    if (!PartnerPull(p, hand, &to, &from)) return PartnerLetGo(hand);
    const float x = RollLead(hand, gun, to, !p.user, now), was = g_myRoll[hand].from;
    if (!p.user) return p.user = 1, void(0);
    if (PuppetHere(hand, gun.id)) return;  // that hand does it in their game
    if (p.user == 2 || (was < 0.5f ? x < 0.35f : x > 0.65f)) return;  // once a hold
    p.user = 2;
    Wr w;
    PutSeen(w, gun.id, StateSeen(gun.id, SK_ROLLING, 0));
    if (!PartnerAsk(kRollWhat, gun, w.s)) PartnerLetGo(hand);
}
static void RollLeft(NetItem*, PartHold&, int hand, int, double now) { HandOut(hand, now); }
static void RollAnswer(uint32_t, uint32_t gun, int result, uint8_t why, Rd& in) {
    NetItem* n = NetById(gun);
    const bool open = result == PA_YES && in.u8();
    NLOG("the rolling block of your friend's %s: %s (120)", n ? NN(*n) : "rifle", result == PA_YES ? open ? "it opens" : "it shuts" : why == RW_HAMMER ? "its hammer has to be back first, as on your own" : why == RW_HAND ? "a hand of theirs is on it" : "not now");
}
static const int kRollPart = PartnerAddPart({PH_ROLL, "rolling block", "ROLLHAND_OFF", RollReach, nullptr, RollHeldBy, RollLeft, 0.07f, 0.4f});
static const int kRollDo = PartnerAddWhat({kRollWhat, "rolling block", "ROLLHAND_OFF", RollDo, RollAnswer});
