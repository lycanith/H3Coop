// ==== your hand on the friend's gun, and "please do this to it" ====
// 120, the base for: magazine out and in, break action shut, racking, attachments, a clip's rounds
// HOW A PIECE PLUGS IN (own file, included in h3coop.cpp anywhere after partner.inc; no other file to touch)

enum { PH_MAG = 1, PH_SLIDE, PH_BARREL, PH_FOREGRIP, PH_ATTACH, PH_CLIP, PH_BOLT, PH_TURN, PH_ROLL = PH_TURN + 6 };
enum { PE_OPENED = 1, PE_FAR, PE_THEIRS, PE_FULL, PE_GONE, PE_PIECE, PE_HAND, PE_DEAD };      // why a hold ended
enum { PA_NO = 0, PA_YES = 1, PA_LATE = 2 };
enum { PW_OK = 0, PW_OFF, PW_NOTOWNER, PW_NOTHELD, PW_EPOCH, PW_TIMEOUT, PW_GONE, PW_PIECE = 16 };

struct PartSpot {
    Il2CppObject *part = nullptr, *at = nullptr, *gp = nullptr;  // the thing; the Transform the spot moves with; its GrabPoint
    Vec3 where = {};                                             // the spot (world)
    uint32_t which = 0;
    float behind = 0;                                            // m: anything else this much further away goes first
    bool reached = false;                                        // the game would take it from here, however far off the spot is (GripReach)
    Il2CppObject* look = nullptr;                                // no gp: your fingers are only shown on this one
};
struct PartHold {
    int entry = -1;        // which PartnerPart (-1: no hold)
    uint32_t gun = 0;      // the shared item it's on
    int who = 1;           // whose
    uint32_t which = 0, user = 0;
    bool byGame = false;   // through `open`: the hand's HoldingInteractable is the part
    bool trigger = false;  // held by the trigger, not the grip
    bool beam = false;     // taken with the beam (partturn.inc): from anywhere
    bool puppet = false;   // a hand of the game holds it in THEIR game (puppet.inc)
    GcHandle part = 0, at = 0, gp = 0, look = 0;
    Vec3 inHand = {}, onPart = {};  // the spot as the hand saw it when it closed; and as `at` sees it
    double since = 0;
};
struct PartnerPart {
    int kind;
    const char *name, *off;  // for the log; the environment switch that turns it off
    bool (*reach)(NetItem& gun, Vec3 hand, PartSpot& s);
    bool (*open)(NetItem& gun, NetItem& in, Il2CppObject* interactable);
    void (*held)(NetItem& gun, PartHold& p, int hand, double now);
    void (*letGo)(NetItem* gun, PartHold& p, int hand, int why, double now);
    float within = 0.12f, far = 0.25f;
    bool told = false;
};
struct PartnerWhat {
    uint8_t what;
    const char *name, *off;
    bool (*doIt)(NetItem& gun, Rd& in, int player, Wr& out, uint8_t& why);
    void (*answered)(uint32_t no, uint32_t gun, int result, uint8_t why, Rd& in);
    uint8_t quiet = 0;  // this no (your own `why`) isn't logged here: it's asked again and again
};
static std::vector<PartnerPart> g_partnerParts;
// Which part does this grip belong to? 0.71 Of 26 hands on the slide of a friend's Glock the holder's game said "slide" each time
static Il2CppObject* g_reachOnly = nullptr;
static bool ReachSkips(Il2CppObject* gp) { return g_reachOnly && gp != g_reachOnly; }
static std::vector<PartnerWhat> g_partnerWhats;
static int PartnerAddPart(const PartnerPart& p) { g_partnerParts.push_back(p); return (int)g_partnerParts.size() - 1; }
static int PartnerAddWhat(const PartnerWhat& w) { g_partnerWhats.push_back(w); return (int)g_partnerWhats.size() - 1; }

static bool PartnerOn() {
    static const bool off = TEST_SWITCH("PARTNER_OFF");
    return !off;
}
static bool PieceOn(const char* off) { return !off || !TEST_SWITCH(off); }
// The first component of that type in an item, its own object or one below it
static Il2CppObject* FirstIn(NetItem& n, Il2CppObject* type) {
    Il2CppObject* go = type && UAlive(n.key) ? KeyGo(n.key) : nullptr;
    void* arr = UAlive(go) ? GetComponentsDeep(go, type) : nullptr;
    Il2CppObject* o = arr && il2cpp_array_length(arr) ? (Il2CppObject*)ArrayAt(arr, 0) : nullptr;
    return UAlive(o) ? o : nullptr;
}
static bool PartnerTogether() { return g_havePeer && GroupSession() && PeerLive(); }
static int PartnerMe() { return MyNumber(); }  // this game's player number

static struct {
    bool tried = false, ok = false;
    size_t offHover = 0, offAnimator = 0, offOnGp = 0, offNoGrab = 0;  // InteractionHand, HandAnimator
    const MethodInfo *mGrip = nullptr, *mTrigger = nullptr, *mSetGrab = nullptr, *mTimerSet = nullptr;
    const MethodInfo* mAlign = nullptr;  // GrabPoint.AlignShapeOffset (may be missing: the hand sits as the part has it)
} PT;
// The game's own grab turns a grab point's hand shape to the hand that comes, then puts the hand on it
static void AlignGrab(Il2CppObject* gp, Il2CppObject* animator) {
    void* a[1] = {animator};
    if (PT.mAlign && UAlive(gp) && UAlive(animator)) SafeCall(PT.mAlign, gp, a, "turning your hand to a part");
}
static void ResolvePartGrips();  // partgrip.inc
static void ResolvePartner() {
    PT.tried = true;
    Il2CppClass *H1 = FindClass("Footlong", "InteractionHand"), *A = FindClass("Footlong", "HandAnimator"), *T = FindClass("Footlong", "BoolTimer");
    if (H1) {
        PT.offHover = FieldOff(H1, "hoverPos"), PT.offAnimator = FieldOff(H1, "animator"), PT.offNoGrab = FieldOff(H1, "doNotGrab");
        PT.mGrip = FindMethod(H1, "get_GripInput", 0), PT.mTrigger = FindMethod(H1, "get_TriggerInputRaw", 0);
    }
    if (A) PT.offOnGp = FieldOff(A, "grabbingPoint"), PT.mSetGrab = FindMethod(A, "SetGrab", 1);
    if (T) PT.mTimerSet = FindMethod(T, "Set", 1);
    Il2CppClass* G = TEST_SWITCH("HANDALIGN_OFF") ? nullptr : FindClass("Footlong", "GrabPoint");
    if (G) PT.mAlign = FindMethod(G, "AlignShapeOffset", 1);
    LOG("your hand on a part of the friend's gun: %s (120)", PT.mAlign ? "turned to it as on your own" : "as the part has it");
    PT.ok = PT.offHover && PT.mGrip && IT.offHoldInteractable;
    LOG("your hand on parts of the friend's gun: %s; %d kinds, %d things to ask for (120)", PT.ok ? "available" : "missing", (int)g_partnerParts.size(), (int)g_partnerWhats.size());
    ResolvePartGrips();
}

// ==== the game's own grab on a part (`open`) ====

struct OpenPart { uint32_t item, gun; int entry; GcHandle in; };
static std::vector<OpenPart> g_openParts;
static std::unordered_map<uint32_t, uint32_t> g_openFor;  // per item: the gun in their hand its parts were last opened for
static NetItem* PartnerGun(NetItem& n) {                  // the item itself, or the one it's in
    // kind and parent are only written for what is NOT yours
    if (n.mine && PieceOn("OWNPLACE_OFF")) {
        NetItem* host = HostOf(n);
        return host ? host : &n;
    }
    NetItem* p = &n;
    for (int i = 0; i < 4 && p && p->kind == NK_ITEM; i++) p = NetById(p->parent);
    return p;
}
static bool AnyOpens() {
    for (auto& p : g_partnerParts) if (p.open) return true;
    return false;
}
static uint32_t OpenForNow(const NetItem& n) {
    if (n.mine || !HeldByPeer(n)) return 0;
    NetItem* g = PartnerGun(const_cast<NetItem&>(n));
    return g && !g->mine ? g->id : 0;
}
// SetGrabbable shuts everything on a copy the friend keeps; what's put into `keep` stays as it is
static void PartnerGrabs(NetItem& n, bool on, std::vector<Il2CppObject*>& keep) {
    for (size_t i = g_openParts.size(); i-- > 0;)
        if (g_openParts[i].item == n.id) FreeHandle(g_openParts[i].in), g_openParts.erase(g_openParts.begin() + (long)i);
    if (!PartnerOn() || !AnyOpens() || !n.id) return;
    uint32_t gid = on ? 0 : OpenForNow(n);
    g_openFor[n.id] = gid;
    NetItem* gun = gid ? NetById(gid) : nullptr;
    Il2CppObject* go = gun ? KeyGo(n.key) : nullptr;
    void* arr = UAlive(go) ? GetComponentsDeep(go, NA.interactableType) : nullptr;
    for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c; i++) {
        Il2CppObject* in = (Il2CppObject*)ArrayAt(arr, i);
        for (size_t k = 0; k < g_partnerParts.size() && UAlive(in); k++) {
            PartnerPart& p = g_partnerParts[k];
            if (!p.open || !PieceOn(p.off) || !p.open(*gun, n, in)) continue;
            keep.push_back(in);
            g_openParts.push_back({n.id, gid, (int)k, il2cpp_gchandle_new(in, false)});
            if (!p.told) {
                p.told = true;
                NLOG("%s in your friend's hand: yours can be laid on its %s (120)", NN(*gun), p.name);
            }
            break;
        }
    }
}
// They took it in the hand, or put it on their body, since: the parts are opened or shut anew
static bool PartnerStale(const NetItem& n) {
    if (!n.noGrab || !PartnerOn() || !AnyOpens()) return false;
    auto f = g_openFor.find(n.id);
    return (f == g_openFor.end() ? 0 : f->second) != OpenForNow(n);
}
static OpenPart* OpenedPart(Il2CppObject* in) {
    if (!in) return nullptr;
    for (auto& o : g_openParts) {
        if (il2cpp_gchandle_get_target(o.in) != in) continue;
        NetItem *n = NetById(o.item), *g = NetById(o.gun);
        return n && g && !n->mine && !g->mine && KeptByPeer(*g) ? &o : nullptr;
    }
    return nullptr;
}
// What this hand holds is a part of the gun in the friend's hand: it counts as holding nothing, so nothing is claimed
static bool BeamHas(Il2CppObject* in);  // partturn.inc
static bool PartnerHas(Il2CppObject* in) { return (!g_openParts.empty() && OpenedPart(in)) || BeamHas(in); }

// ==== the holds ====

static bool PuppetBegin(int hand, NetItem& gun, int kind, const PartSpot& s, double now);  // puppet.inc
static void PuppetHeld(NetItem& gun, PartHold& p, int hand, double now);
static void PuppetEnd(int hand, double now);
static bool PuppetRefuses(Il2CppObject* gp);
static bool PuppetMutesWhat(uint8_t what, uint32_t gun);
static bool MagComing(const PartHold& p);  // partmag.inc
static bool MagAwaits(const PartHold& p, int h);
static bool OffAwaits(const PartHold& p, int h, bool gone);  // puppet.inc
static int g_pupHeld = -1;  // while a piece's `held` runs: 1 for a puppet's hold, 0 for one of the old way
static const float kPuppetFar = 0.6f;  // m (the game itself takes it off sooner, where it does on your own)

static PartHold g_partHold[2];
static struct { bool grip = true, trig = true; } g_partPress[2];  // a hand that was closed already takes hold of nothing
static bool PartnerHolding(int hand) { return g_partHold[hand].entry >= 0; }
static Il2CppObject* PartOf(const PartHold& p) { return p.part ? il2cpp_gchandle_get_target(p.part) : nullptr; }

static Pose PartnerHandPose(int hand) {
    Il2CppObject* ih = g_netPlayer ? HandOf(g_netPlayer, hand) : nullptr;
    return UAlive(ih) ? ReadPose(CallObj0(H.mCompTransform, ih)) : kNoPose;
}
// Where the hand has pulled the spot to, and where the spot is
static bool PartnerPull(const PartHold& p, int hand, Vec3* to, Vec3* from) {
    Il2CppObject *at = p.at ? il2cpp_gchandle_get_target(p.at) : nullptr, *ih = g_netPlayer ? HandOf(g_netPlayer, hand) : nullptr;
    if (!UAlive(at) || !UAlive(ih)) return false;
    Pose a = PoseMul(PartnerHandPose(hand), {p.inHand.x, p.inHand.y, p.inHand.z, 0, 0, 0, 1}), b = PoseMul(ReadPose(at), {p.onPart.x, p.onPart.y, p.onPart.z, 0, 0, 0, 1});
    *to = {a.px, a.py, a.pz}, *from = {b.px, b.py, b.pz};
    return true;
}
// (grenades.inc) Where the friend's drawn hand is, if it sits on this Transform
static bool TheirDrawnHand(int h, Il2CppObject* on, Pose* at) {
    const TheirPart& t = g_theirPart[h];
    if (!t.part || NowSec() - t.at > 0.5 || !UAlive(on) || il2cpp_gchandle_get_target(t.part) != on) return false;
    *at = PoseMul(ReadPose(on), t.rel);
    return true;
}
static void PartnerPose(Il2CppObject* ih, Il2CppObject* gp, Il2CppObject* was) {  // the fingers onto the part, or off `was`
    Il2CppObject* an = PT.mSetGrab && PT.offAnimator && UAlive(ih) ? RefAt(ih, PT.offAnimator) : nullptr;
    if (!UAlive(an)) return;
    Il2CppObject* on = PT.offOnGp ? RefAt(an, PT.offOnGp) : nullptr;
    if (on == gp || (!gp && on != was)) return;  // something else has the hand's pose by now
    if (gp) AlignGrab(gp, an);
    void* a[1] = {gp};
    SafeCall(PT.mSetGrab, an, a, "putting your hand on a part");
}
static bool HoldStays(NetItem* gun, const PartHold& p, int hand);  // partgrip.inc
static void TookSay(NetItem* gun, const PartHold& p, int hand);
static void TookLook(int hand, double now);
static void TookBegin(int hand);
static void GrabHeard(NetItem& gun, Il2CppObject* gp, int hand, bool on);  // partsound.inc
static void EndHold(int hand, int why, double now) {
    if (!PartnerHolding(hand)) return;
    PartHold p = g_partHold[hand];
    Who who(p.who);
    g_partHold[hand] = PartHold();
    PartnerPart& e = g_partnerParts[p.entry];
    if (GcHandle on = p.byGame ? 0 : p.gp ? p.gp : p.look) PartnerPose(g_netPlayer ? HandOf(g_netPlayer, hand) : nullptr, nullptr, il2cpp_gchandle_get_target(on));
    static const char* const kWhy[] = {"", "let go", "too far away", "it isn't in their hand any more", "something else is in it", "you're not together any more", "done", "their own hand is on it", "you died"};
    NetItem* gun = NetById(p.gun);
    g_handSum.ended[why < 10 ? why : 9]++;
    NLOG("your hand is off the %s of your friend's %s: %s (120)", e.name, gun ? NN(*gun) : "gun", kWhy[why]);
    if (gun && !gun->mine && why == PE_OPENED && !p.byGame && p.gp) GrabHeard(*gun, il2cpp_gchandle_get_target(p.gp), hand, false);
    if (p.puppet) PuppetEnd(hand, now);
    if (why == PE_THEIRS) TookBegin(hand);
    if (why == PE_THEIRS && HoldStays(gun, p, hand)) gun = NetById(p.gun);  // first: a piece shows nothing on a gun that's yours by now
    if (e.letGo) e.letGo(gun, p, hand, why, now);
    if (why == PE_THEIRS) TookSay(NetById(p.gun), p, hand);
    FreeHandle(p.part), FreeHandle(p.at), FreeHandle(p.gp), FreeHandle(p.look);
}
static void PartnerLetGo(int hand) { EndHold(hand, PE_PIECE, NowSec()); }  // for the pieces: the hand is free from here on

static void BeginHold(int hand, int entry, NetItem& gun, const PartSpot& s, bool byGame, bool trigger, double now) {
    PartHold& p = g_partHold[hand];
    p = PartHold();
    Who who(gun.who);
    p.who = g_who, p.entry = entry, p.gun = gun.id, p.which = s.which, p.byGame = byGame, p.trigger = trigger, p.since = now;
    p.part = il2cpp_gchandle_new(s.part, false), p.at = il2cpp_gchandle_new(s.at, false);
    if (UAlive(s.gp)) p.gp = il2cpp_gchandle_new(s.gp, false);
    else if (UAlive(s.look)) p.look = il2cpp_gchandle_new(s.look, false);
    Pose w = {s.where.x, s.where.y, s.where.z, 0, 0, 0, 1}, h = PoseRel(PartnerHandPose(hand), w), a = PoseRel(ReadPose(s.at), w);
    p.inHand = {h.px, h.py, h.pz}, p.onPart = {a.px, a.py, a.pz};
    p.puppet = !byGame && PuppetBegin(hand, gun, g_partnerParts[entry].kind, s, now);
    const int kind = g_partnerParts[entry].kind;
    g_handSum.held[kind == PH_FOREGRIP ? 0 : kind == PH_SLIDE ? 1 : kind == PH_BOLT ? 2 : kind == PH_MAG ? 3 : 4]++;
    NLOG("your hand is on the %s of your friend's %s; it stays theirs (120)", g_partnerParts[entry].name, NN(gun));
    if (!byGame && p.gp) GrabHeard(gun, s.gp, hand, true);
}
static bool GunInTheirHand(const NetItem& n) { return !n.mine && !n.lookalike && (n.kind == NK_LEFT || n.kind == NK_RIGHT) && UAlive(n.key); }

static bool UnderTheirHand(const NetItem& gun, Il2CppObject* gp);  // is a hand of theirs on that grab point?
static bool BothMay(NetItem& gun, Il2CppObject* gp);  // ...and may yours be there too?
static bool BeamWaits(int hand);                                   // partturn.inc
static bool BeamSpot(int hand, uint32_t& gun, int& entry, PartSpot& s);
static bool GameGripOn();                                          // gamegrip.inc: the game's own choice
static bool GameGripPick(int hand, NetItem& gun, PartSpot& s, float* far);
static int GameGripPiece(NetItem& gun, PartSpot& s);

// 0.70 [R] A round in their hand counted as a gun with a grip
static bool RoundInTheirHand(const NetItem& n) { return IsRoundGo(KeyGo(n.key)) && PieceOn("ROUNDHOLD_OFF"); }
static bool MagGoesOn(int hand, double now, uint32_t* gun, int* entry, PartSpot* s);  // partmag.inc
static void PartnerHand(int h, double now) {
    Il2CppObject* ih = g_netPlayer ? HandOf(g_netPlayer, h) : nullptr;
    if (!UAlive(ih)) return EndHold(h, PE_GONE, now);
    if (PlayerDead(g_netPlayer) && PieceOn("DEADHOLD_OFF")) return EndHold(h, PE_DEAD, now);  // 0.67: shot dead, the hand stayed on the friend's gun for a second
    PartHold& p = g_partHold[h];
    Who who(PartnerHolding(h) ? p.who : 0);
    Il2CppObject* in = RefAt(ih, IT.offHoldInteractable);
    bool full = UAlive(in);
    // the game's own grab
    OpenPart* o = full ? OpenedPart(in) : nullptr;
    if (p.byGame && (!o || PartOf(p) != in)) {
        NetItem* g = NetById(p.gun);
        EndHold(h, !g || !KeptByPeer(*g) ? PE_THEIRS : full ? PE_FULL : PE_OPENED, now);
    }
    if (o && !PartnerHolding(h)) {
        NetItem* g = NetById(o->gun);
        PartSpot s;
        s.part = in, s.at = CallObj0(H.mCompTransform, in), s.where = GetPos(s.at);
        BeginHold(h, o->entry, *g, s, true, false, now);
    }
    // the mod's
    if (!p.byGame) {
        Vec3 at = {};
        Il2CppObject* hp = PT.ok ? RefAt(ih, PT.offHover) : nullptr;
        const bool beam = !PartnerHolding(h) && BeamWaits(h);
        bool near = PartnerHolding(h) || beam;
        if (!near && !full && UAlive(hp)) {
            at = GetPos(hp);
            bool any = false;
            for (auto& e : g_partnerParts) any |= e.reach != nullptr;
            for (auto& n : g_net) near |= any && GunInTheirHand(n) && Dist2(GetPos(KeyTransform(n.key)), at) < 1.0f;
        }
        auto& was = g_partPress[h];
        if (!near) {
            was.grip = was.trig = true;
            return;
        }
        bool grip = BoxedBool(SafeInvoke(PT.mGrip, ih, nullptr, "reading the grip")), trig = PT.mTrigger && BoxedBool(SafeInvoke(PT.mTrigger, ih, nullptr, "reading the trigger"));
        bool pressed = grip && !was.grip, pressedTrig = trig && !was.trig;
        was.grip = grip, was.trig = trig;
        if (beam) {
            PartSpot s;
            uint32_t gid = 0;
            int entry = -1;
            const bool there = BeamSpot(h, gid, entry, s);
            NetItem* g = there ? NetById(gid) : nullptr;
            if (!g || full || g_workHand[h].id || !(grip || trig) || (s.gp && UnderTheirHand(*g, s.gp) && !BothMay(*g, s.gp))) return;
            BeginHold(h, entry, *g, s, false, !grip, now);
            p.beam = true;
        } else if (!PartnerHolding(h)) {
            if (g_workHand[h].id) return;  // 101: the lever has it
            PartSpot best;
            uint32_t gid = 0;
            int entry = -1;
            if ((grip || trig) && !full && MagGoesOn(h, now, &gid, &entry, &best)) {  // your magazine clicked into their gun: your hand is still on it
                if (NetItem* g = NetById(gid)) BeginHold(h, entry, *g, best, false, !grip, now);
                return;
            }
            if (!pressed && !pressedTrig) return;
            float bd = 1e9f;
            for (size_t i = 0; i < g_net.size(); i++) {
                if (!GunInTheirHand(g_net[i]) || Dist2(GetPos(KeyTransform(g_net[i].key)), at) >= 1.0f || RoundInTheirHand(g_net[i])) continue;
                if (GameGripOn()) {
                    PartSpot s;
                    float far = 1e9f;
                    if (GameGripPick(h, g_net[i], s, &far) && far < bd) {
                        const int k = GameGripPiece(g_net[i], s);
                        bd = far, best = s, gid = g_net[i].id, entry = k;
                    }
                }
                for (size_t k = 0; k < g_partnerParts.size(); k++) {
                    PartnerPart& e = g_partnerParts[k];
                    PartSpot s;
                    if (!e.reach || !PieceOn(e.off) || !e.reach(g_net[i], at, s) || !UAlive(s.part) || !UAlive(s.at)) continue;
                    if (s.gp && GameGripOn()) continue;  // the game has chosen among those
                    if (s.gp && PuppetRefuses(s.gp) && e.kind == PH_FOREGRIP) continue;
                    if (s.gp && UnderTheirHand(g_net[i], s.gp)) continue;  // whatever it is: only what their hands aren't on
                    float d = sqrtf(Dist2(s.where, at));
                    if (d >= e.within && !s.reached) continue;
                    d = fminf(d, e.within);
                    if (e.kind == PH_FOREGRIP) d += 0.04f;  // what does something goes before only holding on
                    d += s.behind;
                    if (d < bd) bd = d, best = s, gid = g_net[i].id, entry = (int)k;
                }
            }
            NetItem* g = NetById(gid);
            if (!g) return;
            BeginHold(h, entry, *g, best, false, !pressed, now);
            static int logs = 0;
            if (best.reached && LogMore(logs, 40)) NLOG("...%.0f mm from its middle, as the game takes one's own (120)", sqrtf(Dist2(best.where, at)) * 1000);
        } else {
            NetItem* g = NetById(p.gun);
            Vec3 to, from;
            if (!g || !GunInTheirHand(*g)) return EndHold(h, PE_THEIRS, now);
            if (full || g_workHand[h].id) return EndHold(h, PE_FULL, now);
            if (Il2CppObject* on = p.gp ? il2cpp_gchandle_get_target(p.gp) : nullptr; on && UnderTheirHand(*g, on) && !BothMay(*g, on)) return EndHold(h, PE_HAND, now);
            if (!(p.trigger ? trig : grip)) return EndHold(h, PE_OPENED, now);
            const float far = p.beam ? 2.f : MagComing(p) ? 1.5f : p.puppet ? fmaxf(kPuppetFar, g_partnerParts[p.entry].far) : g_partnerParts[p.entry].far;
            const bool found = PartnerPull(p, h, &to, &from);
            if ((!found || Dist2(to, from) > far * far) && !MagAwaits(p, h) && !(!found && p.puppet && MagComing(p) && PieceOn("MAGGIVE_OFF")) && !OffAwaits(p, h, !found)) {
                NLOG("...%s (120)", found ? "its place there is too far from your hand" : "its place there is gone");
                return EndHold(h, PE_FAR, now);
            }
        }
        Il2CppObject* on = p.gp ? il2cpp_gchandle_get_target(p.gp) : p.look ? il2cpp_gchandle_get_target(p.look) : nullptr;
        if (UAlive(on)) PartnerPose(ih, on, nullptr);
        if (PT.mTimerSet && PT.offNoGrab) {  // a closed hand would pick up the next best thing
            float t = 0.1f;
            void* a[1] = {&t};
            SafeCall(PT.mTimerSet, (char*)ih + PT.offNoGrab, a, "keeping a hand on a part");
        }
    }
    if (!PartnerHolding(h)) return;
    NetItem* g = NetById(p.gun);
    Who its(p.who);
    if (g && p.puppet) PuppetHeld(*g, p, h, now);
    else if (g && g_partnerParts[p.entry].held) {
        g_pupHeld = 0;
        g_partnerParts[p.entry].held(*g, p, h, now);
        g_pupHeld = -1;
    }
}

// ==== asking the owner's game ====

struct PartnerReq { uint32_t no, gun; uint8_t what; double at; bool late; };
static std::vector<PartnerReq> g_partnerReqs;
struct PartnerDone { uint32_t session, no; std::string answer; };
static PerFriend<std::deque<PartnerDone>> g_partnerDoneOf;
#define g_partnerDone g_partnerDoneOf[g_who]  // owner: answered already (one joiner; a row per player when there are more)
static uint32_t g_partnerNo = 0;
static struct { int n = 0; double sum = 0, worst = 0; } g_partnerTrip;

static PartnerWhat* WhatOf(uint8_t what) {
    for (auto& w : g_partnerWhats) if (w.what == what) return PieceOn(w.off) ? &w : nullptr;
    return nullptr;
}
static Wr PartnerMsg(uint8_t type, uint32_t gun, uint32_t epoch, uint8_t what, uint32_t no) {
    Wr w;
    w.u8(type), w.u32(gun), w.u32(epoch), w.u32(g_netLevel), w.u8(what), w.u32(no);
    return w;
}
static uint32_t PartnerAsk(uint8_t what, NetItem& gun, const std::string& bytes) {
    Who who(gun.who);
    To to(g_who);
    if (!PartnerOn() || !WhatOf(what) || gun.mine || !HeldByPeer(gun) || !PartnerTogether()) return 0;
    if (PuppetMutesWhat(what, gun.id)) return g_pupHeld == 1 ? 0xFFFFFFFFu : 0;  // your hand is a real one there: the game does it
    Wr w = PartnerMsg(NM_PLEASE, gun.id, gun.epoch, what, ++g_partnerNo);
    w.u8((uint8_t)PartnerMe());
    w.s += bytes;
    g_partnerReqs.push_back({g_partnerNo, gun.id, what, NowSec(), false});
    MsgSend(w.s);
    return g_partnerNo;
}
static const char* PartnerWhy(uint8_t why) {
    static const char* const k[] = {"", "switched off there", "it isn't theirs any more", "it isn't in their hand any more", "it changed hands meanwhile", "no answer for 1 s", "you're not together any more"};
    return why < sizeof(k) / sizeof(k[0]) ? k[why] : "it can't be done now";
}
static void OnPartnerAsk(Rd& r, NetItem* n, uint32_t id, uint32_t epoch) {
    uint8_t what = r.u8();
    uint32_t no = r.u32();
    int player = r.u8();
    if (r.bad || !PartnerOn()) return;
    player = TheirNumber();
    To to(g_who);
    for (auto& d : g_partnerDone)
        if (d.no == no && d.session == M.inSession) return MsgSend(d.answer);  // said again, not done again
    PartnerWhat* w = WhatOf(what);
    uint8_t why = PW_OK;
    if (!w || !w->doIt) why = PW_OFF;
    else if (!n || !n->mine || n->lookalike || !UAlive(n->key)) why = PW_NOTOWNER;
    else if (epoch != n->epoch) why = PW_EPOCH;
    else if (!n->heldLocal) why = PW_NOTHELD;
    std::string name = n ? NN(*n) : "gun";
    Wr out;
    bool yes = false;
    if (!why) {
        yes = w->doIt(*n, r, player, out, why);
        if (yes) why = PW_OK;
        else if (why < PW_PIECE) why = PW_PIECE, out.s.clear();
    }
    Wr a = PartnerMsg(NM_ANSWER, id, epoch, what, no);
    a.u8(yes), a.u8(why);
    a.s += out.s;
    g_partnerDone.push_back({M.inSession, no, a.s});
    if (g_partnerDone.size() > 64) g_partnerDone.pop_front();
    MsgSend(a.s);
    if (!yes && w && w->quiet && why == w->quiet) return;
    NLOG("your friend asked for this on your %s: %s: %s%s%s (120)", name.c_str(), w ? w->name : "something unknown", yes ? "done" : "no", yes ? "" : ", ",
         yes ? "" : why >= PW_PIECE ? "it can't be done now" : why == PW_NOTHELD || why == PW_NOTOWNER ? "it isn't in your hand" : why == PW_EPOCH ? "it changed hands meanwhile" : "switched off");
}
static void OnPartnerAnswer(Rd& r) {
    r.u8();
    uint32_t no = r.u32();
    bool yes = r.u8() != 0;
    uint8_t why = r.u8();
    if (r.bad || !PartnerOn()) return;
    for (size_t i = 0; i < g_partnerReqs.size(); i++) {
        if (g_partnerReqs[i].no != no) continue;
        PartnerReq q = g_partnerReqs[i];
        g_partnerReqs.erase(g_partnerReqs.begin() + (long)i);
        double ms = (NowSec() - q.at) * 1000;
        PartnerWhat* w = WhatOf(q.what);
        if (!yes && w && w->quiet && why == w->quiet) {
            if (w->answered && !q.late) w->answered(q.no, q.gun, PA_NO, why, r);
            return;
        }
        auto& t = g_partnerTrip;
        t.n++, t.sum += ms, t.worst = fmax(t.worst, ms), TripSeen(ms / 1000);
        NetItem* gun = NetById(q.gun);
        NLOG("you asked for this on your friend's %s: %s: %s%s%s, answered after %.0f ms (120)", gun ? NN(*gun) : "gun", w ? w->name : "?", yes ? "done" : "no", yes ? "" : ", ", yes ? "" : PartnerWhy(why), ms);
        if (t.n % 20 == 0) LOG("asking the friend's game: %d times, %.0f ms there and back on average, worst %.0f (120)", t.n, t.sum / t.n, t.worst);
        // A no that came late counts for a magazine too: it's yours for good, and isn't given to the next one who grabs at it
        const bool lateNo = !yes && q.late && q.what == 2 && PieceOn("MAGLATENO_OFF");
        if (lateNo) NLOG("...it came late, but it counts: your magazine stays yours (120)");
        if (w && w->answered && (yes || !q.late || lateNo)) w->answered(q.no, q.gun, !yes ? PA_NO : q.late ? PA_LATE : PA_YES, why, r);
        return;
    }
}
static void PartnerNo(const PartnerReq& q, uint8_t why) {  // no answer: a no
    static const std::string none;
    Rd r(none);
    PartnerWhat* w = WhatOf(q.what);
    NetItem* gun = NetById(q.gun);
    NLOG("you asked for this on your friend's %s: %s: %s (120)", gun ? NN(*gun) : "gun", w ? w->name : "?", PartnerWhy(why));
    if (w && w->answered) w->answered(q.no, q.gun, PA_NO, why, r);
}

// ==== per frame (after ActionsFrame) ====

static void HandSumSay(double now) {
    static double last = 0;
    if (now - last < 60) return;
    last = now;
    const HandSum s = g_handSum;
    g_handSum = HandSum();
    int holds = 0;
    for (int n : s.held) holds += n;
    if (holds + s.moved + s.not_ + s.clicks == 0) return;
    LOG("hands on your friends' things, the last minute: %d holds (%d grip, %d slide, %d bolt, %d magazine, %d else); ended: %d let go, %d too far, %d it left their hand, %d the game took it off (120)", holds, s.held[0], s.held[1], s.held[2], s.held[3], s.held[4],
        s.ended[PE_OPENED], s.ended[PE_FAR], s.ended[PE_THEIRS], s.ended[PE_PIECE]);
    if (s.moved + s.not_ + s.anew) LOG("...they let go with your hand on it: %d into your hand (%d still there, %d you opened it, %d LOST), %d not; copies made anew under your hand: %d (120)", s.moved, s.there, s.opened, s.lost, s.not_, s.anew);
    if (s.clicks + s.inside) LOG("...clicks at once under your hand: %d; theirs came and was left out: %d, never came or was another: %d; guns whose inside moved at once: %d (120)", s.clicks, s.left, s.late, s.inside);
}
static void PartnerFrame(double now) {
    HandSumSay(now);
    if (!PartnerOn() || !NetOn()) return;
    if (!PT.tried) ResolvePartner();
    static uint32_t level = 0, peer = 0;
    bool together = PartnerTogether(), moved = level != g_netLevel;
    if (moved || peer != GroupSession() || !together) {  // nothing of before counts any more
        for (int h = 0; h < 2; h++) EndHold(h, PE_GONE, now), g_partPress[h].grip = g_partPress[h].trig = true;
        std::vector<PartnerReq> open;
        open.swap(g_partnerReqs);
        for (auto& q : open) if (!q.late) PartnerNo(q, PW_GONE);
        if (moved) {
            for (auto& o : g_openParts) FreeHandle(o.in);
            g_openParts.clear(), g_openFor.clear();
        }
        level = g_netLevel, peer = GroupSession();
    }
    if (!together) return;
    for (int h = 0; h < 2; h++) TookLook(h, now);
    std::vector<PartnerReq> waited;  // an answer may ask for the next thing: not while going through them
    for (size_t i = 0; i < g_partnerReqs.size();) {
        PartnerReq& q = g_partnerReqs[i];
        if (!q.late && now - q.at > 1.0) q.late = true, waited.push_back(q);
        if (now - q.at > 15.0) g_partnerReqs.erase(g_partnerReqs.begin() + (long)i);
        else i++;
    }
    for (auto& q : waited) PartnerNo(q, PW_TIMEOUT);
    if (g_partnerParts.empty()) return;
    for (int h = 0; h < 2; h++) PartnerHand(h, now);
}
