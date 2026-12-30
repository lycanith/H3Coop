// ==== your hand on a grip of the friend's gun ====
// A piece on partner.inc
// Foregrip, pistol grip, stock, barrel, an attached foregrip

static struct {
    bool ok = false;
    Il2CppObject* type = nullptr;
    const MethodInfo *mNearest = nullptr, *mRoot = nullptr, *mGrab = nullptr;
    const MethodInfo* mInside = nullptr;                                   // Volume.ContainsPoint
    size_t offOwnArea = 0, offArea = 0, offOutside = 0, offTwo = 0;        // GrabPoint.useGrabVolume, grabVolume, grabVolumeFilter, twoHandGrabAllowed
} GG;
static const float kSameGrip = 0.015f;
static bool GunHangsFrom(NetItem& gun, Il2CppObject* gp);  // gamegrip.inc
static void ResolvePartGrips() {  // with ResolvePartner
    Il2CppClass *P = FindClass("Footlong", "GrabPoint"), *I = FindClass("Footlong", "Interactable"), *IH = FindClass("Footlong", "InteractionHand");
    if (P) GG.type = TypeObj(P), GG.mNearest = FindMethod(P, "GetNearestPointOnShape", 1);  // may be missing: its middle
    if (P) GG.offOwnArea = FieldOff(P, "useGrabVolume"), GG.offArea = FieldOff(P, "grabVolume"), GG.offOutside = FieldOff(P, "grabVolumeFilter"), GG.offTwo = FieldOff(P, "twoHandGrabAllowed");
    if (Il2CppClass* V = FindClass("Footlong", "Volume")) GG.mInside = FindMethod(V, "ContainsPoint", 1);
    if (I) GG.mRoot = FindMethod(I, "get_Root", 0);
    if (IH) GG.mGrab = FindMethod(IH, "ForceGrab", 3);
    GG.ok = GG.type && GG.mRoot && GG.mGrab && NA.offGrabPoint && NA.offGpParents && NA.offInteractableVrb;
    LOG("holding on to the friend's gun: %s (120)", !GG.ok ? "missing" : PieceOn("GRIPS_OFF") ? "available" : "switched off");
    if (GG.ok) LOG("...from as far as on one's own: %s (120)", GG.mInside && GG.offArea && GG.offOwnArea && GG.offOutside && GG.offTwo && BL.mClosest && MM.mTrigger ? "available" : "missing, only close to a grip's middle");
}
static bool GripsOn() {
    return GG.ok && PartnerOn() && PieceOn("GRIPS_OFF");
}
static Vec3 GripPlace(const NetItem& n, Il2CppObject* gp) {  // on the gun
    return PosOf(PoseRel(GoPose(KeyGo(n.key)), ReadPose(CallObj0(H.mCompTransform, gp))));
}

static Il2CppObject* MainGrip(const NetItem& n) {  // FirearmBase.mainGrip; null: not a gun
    Il2CppObject* go = MG.offMainGrip && NA.firearmType && UAlive(n.key) ? KeyGo(n.key) : nullptr;
    void* fas = UAlive(go) ? GetComponentsDeep(go, NA.firearmType) : nullptr;
    Il2CppObject *fa = fas && il2cpp_array_length(fas) ? (Il2CppObject*)ArrayAt(fas, 0) : nullptr, *gp = UAlive(fa) ? RefAt(fa, MG.offMainGrip) : nullptr;
    return UAlive(gp) ? gp : nullptr;
}

// ==== where the owner's hands are ====

static Il2CppObject* YourGrip(const NetItem& n, int h) {  // the grab point of this item your hand is on
    Il2CppObject *ih = g_netPlayer ? HandOf(g_netPlayer, h) : nullptr, *in = UAlive(ih) && IT.offHoldInteractable ? RefAt(ih, IT.offHoldInteractable) : nullptr;
    if (!UAlive(in) || PartnerHas(in)) return nullptr;
    Il2CppObject *v = InteractableVrb(in), *gp = *(Il2CppObject**)((char*)ih + NA.offGrabPoint);
    return UAlive(v) && UAlive(gp) && UAlive(n.key) && KeyVrb(v) == KeyVrb(n.key) ? gp : nullptr;
}
struct GripSaid { uint32_t id = 0; bool on = false; Vec3 at = {}; double t = -1e9; };
static GripSaid g_gripSaid[2];
static PerFriend<GripSaid[2]> g_theirGripOf;
#define g_theirGrip g_theirGripOf[g_who]  // yours, as told; the friend's, as heard: a row per player when there are more
static void SendGrips(NetItem& n, std::vector<PartEntry>& out, double now, double again) {
    if (!n.heldLocal || !GripsOn()) return;
    for (int h = 0; h < 2; h++) {
        Il2CppObject* gp = YourGrip(n, h);
        GripSaid& s = g_gripSaid[h];
        Vec3 at = gp ? GripPlace(n, gp) : Vec3{};
        const bool on = gp != nullptr;
        if (!on && s.id != n.id) continue;  // that hand is on something else: said there
        if (s.id == n.id && s.on == on && Dist2(at, s.at) < 0.005f * 0.005f && now - s.t < again) continue;
        s.id = n.id, s.on = on, s.at = at, s.t = now;
        out.push_back(MakeEntry((uint16_t)(PE_GRIP + h), on ? PE_ON : 0, 0, {at.x, at.y, at.z, 0, 0, 0, 1}));
    }
}
static void OnGrip(NetItem& n, uint32_t h, bool on, Vec3 at, double now) {
    if (h < 2 && (on || g_theirGrip[h].id == n.id)) g_theirGrip[h].id = n.id, g_theirGrip[h].on = on, g_theirGrip[h].at = at, g_theirGrip[h].t = now;
}
// 121: a pistol's magazine sits inside the grip, so its grab point may lie right where their hand is told to be
static bool InsideMainGrip(const NetItem& gun, Il2CppObject* gp, Vec3 theirs) {
    if (!MG.ok || !MagCatchOn()) return false;
    bool mag = false;
    for (auto& c : g_net) {
        if (c.kind != NK_ITEM || c.parent != gun.id || !UAlive(c.key)) continue;
        for (Il2CppObject* m : MagScripts(c.key))
            for (uint32_t i = 0, n = RefAt(m, MG.offGps) ? il2cpp_array_length(RefAt(m, MG.offGps)) : 0; i < n && !mag; i++) {
                Il2CppObject* e = (Il2CppObject*)ArrayAt(RefAt(m, MG.offGps), i);
                mag = e && RefAt(e, MG.offGp) == gp;
            }
    }
    Il2CppObject* main = mag ? MainGrip(gun) : nullptr;
    return main && Dist2(GripPlace(gun, main), theirs) < 0.003f * 0.003f;
}
static int GripTheirs(const NetItem& gun, Il2CppObject* gp);  // gamegrip.inc
static bool UnderTheirHand(const NetItem& gun, Il2CppObject* gp) {
    Who who(gun.who);
    if (const int known = GripTheirs(gun, gp); known >= 0) return known;
    if (!UAlive(gp) || !GripsOn() || !UAlive(KeyGo(gun.key)) || !UAlive(CallObj0(H.mCompTransform, gp))) return false;
    bool told = false;
    for (auto& t : g_theirGrip) {
        if (t.id != gun.id || !t.on || NowSec() - t.t > 1.0) continue;
        told = true;
        if (Dist2(t.at, GripPlace(gun, gp)) < kSameGrip * kSameGrip && !InsideMainGrip(gun, gp, t.at)) return true;
    }
    if (told || !g_haveRemote) return false;  // known exactly
    const Vec3 p = GetPos(CallObj0(H.mCompTransform, gp));  // just picked up, nothing told yet: near their hand
    return Dist2(PosOf(g_remote.left), p) < 0.06f * 0.06f || Dist2(PosOf(g_remote.right), p) < 0.06f * 0.06f;
}

// ==== your hand on theirs ====

static bool GripOfBody(Il2CppObject* gp, Il2CppObject* body, Il2CppObject** in) {  // not a round's in the chamber
    Il2CppObject* list = RefAt(gp, NA.offGpParents);
    int n = 0;
    ListAt(list, 0, &n);
    for (int i = 0; i < n && i < 16; i++) {
        Il2CppObject* p = ListAt(list, i, &n);
        if (UAlive(p) && RefAt(p, NA.offInteractableVrb) == body) return *in = p, true;
    }
    return false;
}
// A break action's barrel is a body of its own, and the front grip is on it (coach guns, Cortari, Throwback, Contender: 9 guns)
static std::vector<Il2CppObject*> GripBodies(NetItem& gun) {
    std::vector<Il2CppObject*> l = BodiesOf(gun.key);
    Il2CppObject* v = PieceOn("BARRELGRIP_OFF") ? OpenBarrelOf(gun.id) : nullptr;
    if (v && std::find(l.begin(), l.end(), v) == l.end() && !NetByKey(v)) l.push_back(v);
    return l;
}
// How the game picks a grip of one's own gun
static const float kHoverRadius = 0.08f;  // InteractionHand.hoverRadius, in the prefab
static bool GripReachOn() { return GG.mInside && GG.offArea && GG.offOwnArea && GG.offOutside && GG.offTwo && BL.mClosest && MM.mTrigger && U.colliderType && PieceOn("GRIPREACH_OFF"); }
static float GripWeight(Il2CppObject* gp, Vec3 hand, float d) {  // how far it counts as; < 0: not from here
    if (!*(bool*)((char*)gp + GG.offOwnArea)) return d;
    Il2CppObject* area = RefAt(gp, GG.offArea);
    void* a[1] = {&hand};
    if (!UAlive(area) || BoxedBool(SafeInvoke(GG.mInside, area, a, "is a hand in a grip's area"))) return d;
    return *(int*)((char*)gp + GG.offOutside) == 1 ? 3 * d : -1.f;  // Soft; Hard, and Contextual while it's held: only inside
}
static bool HandTouches(const std::vector<Il2CppObject*>& bodies, Vec3 hand) {
    for (Il2CppObject* b : bodies) {
        void* arr = UAlive(KeyGo(b)) ? GetComponentsDeep(KeyGo(b), U.colliderType) : nullptr;
        for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c && i < 60; i++) {
            Il2CppObject* s = (Il2CppObject*)ArrayAt(arr, i);
            if (!UAlive(s) || BoxedTrue(SafeInvoke(MM.mTrigger, s, nullptr, "looking at a collider"))) continue;
            if (Vec3 at; ShapeNear(s, hand, &at, "does a hand touch a gun") && Dist2(at, hand) < kHoverRadius * kHoverRadius) return true;
        }
    }
    return false;
}
static bool GripReach(NetItem& gun, Vec3 hand, PartSpot& s) {
    if (!GripsOn()) return false;
    float bd = 1e9f, wd = 1e9f, held = 1e9f;  // the nearest; the game's choice; the held one that would be its choice
    PartSpot far;
    const bool wide = GripReachOn();
    const std::vector<Il2CppObject*> bodies = GripBodies(gun);
    bool worked = false;  // their hand works its lever: the main grip is that hand's too (actions.inc)
    LeverPlace(gun.id, nullptr, &worked);
    Il2CppObject* main = worked ? MainGrip(gun) : nullptr;
    for (Il2CppObject* b : bodies) {
        if (AttachNoGrip(gun, b)) continue;  // partattach.inc: a hand there takes that, not hold of the gun
        Il2CppObject* go = KeyGo(b);
        void* arr = UAlive(go) ? GetComponentsDeep(go, GG.type) : nullptr;
        for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c && i < 64; i++) {
            Il2CppObject *gp = (Il2CppObject*)ArrayAt(arr, i), *in = nullptr, *at = UAlive(gp) ? CallObj0(H.mCompTransform, gp) : nullptr;
            if (!UAlive(at) || !GoActive(CallObj0(H.mCompGameObject, gp)) || !GripOfBody(gp, b, &in)) continue;
            Vec3 p = GetPos(at);
            void* arg[1] = {&hand};
            if (Il2CppObject* x = GG.mNearest ? SafeInvoke(GG.mNearest, gp, arg, "looking for a grip") : nullptr) memcpy(&p, (char*)x + 0x10, sizeof(float) * 3);
            const float d = Dist2(p, hand);
            const float w = wide ? GripWeight(gp, hand, sqrtf(d)) : -1.f;
            if (d >= bd && (w < 0 || w >= wd)) continue;
            if (PuppetRefuses(gp) || LeverPlace(gun.id, gp, &worked)) continue;
            bool taken = UnderTheirHand(gun, gp) || (main && gp == main);
            for (auto& o : g_partHold) taken |= o.entry >= 0 && o.gp && il2cpp_gchandle_get_target(o.gp) == gp;  // your other hand's
            if (taken) {
                if (w >= 0) held = fminf(held, *(bool*)((char*)gp + GG.offTwo) ? w : 2 * w);
                continue;
            }
            if (w >= 0 && w < wd) wd = w, far.part = in, far.at = at, far.gp = gp, far.where = p;
            if (d >= bd) continue;
            bd = d, s.part = in, s.at = at, s.gp = gp, s.where = p;
        }
    }
    if (far.part && bd >= 0.10f * 0.10f && wd < held && HandTouches(bodies, hand)) s = far, s.reached = true;
    return s.part != nullptr;
}
static bool GripGiveOn() { return PieceOn("GRIPGIVE_OFF"); }
enum { kGripGiveWhat = 8, GI_THEIRS = 16 };  // their hand is on the main grip, or on none
enum { GU_MAIN = 1, GU_OTHER = 2 };          // PartHold.user: is it the main grip?
static struct { uint32_t no = 0; double at = -1e9; } g_gripAsk[2];
static void GripTake(uint32_t id, int hand, Il2CppObject* in, Il2CppObject* gp, const char* why);
struct MyGrip { HandEntry last = {}; double sentAt = -1e9; int ends = 0; };
static MyGrip g_myGrip[2];
static void GripHeld(NetItem& gun, PartHold& p, int hand, double now) {
    MyGrip& r = g_myGrip[hand];
    Il2CppObject* gp = p.gp ? il2cpp_gchandle_get_target(p.gp) : nullptr;
    if (!UAlive(gp)) return PartnerLetGo(hand);
    if (!p.puppet || PuppetPulls(hand)) ShareTake(hand, gun, PartnerHandPose(hand), GripPlace(gun, gp));  // shareforce.inc
    if (!p.user) p.user = gp == MainGrip(gun) ? GU_MAIN : GU_OTHER, g_gripAsk[hand] = {};
    if (p.user == GU_MAIN && GripGiveOn() && now - g_gripAsk[hand].at > 0.25) {
        g_gripAsk[hand].at = now;
        Wr w;
        w.u8((uint8_t)hand);
        g_gripAsk[hand].no = PartnerAsk(kGripGiveWhat, gun, w.s);
    }
    if (now - r.sentAt < 1.0 / 30) return;
    r.sentAt = now, r.ends = 0;
    HandEntry e = {};
    e.id = gun.id, e.epoch = gun.epoch, e.kind = PK_GRIP;
    const Vec3 at = GripPlace(gun, gp);
    e.a[0] = at.x, e.a[1] = at.y, e.a[2] = at.z;
    PartHand(e, GoTr(KeyGo(gun.key)), hand);
    r.last = e;
    SendPart(e);
}
// What became of it is said each time
static struct { uint32_t id = 0; double at = 0; const char* why = nullptr; } g_took[2];
static void TookBegin(int hand) { g_took[hand].id = 0, g_took[hand].why = nullptr; }
static bool TookNot(int hand, const char* why) { return g_took[hand].why = why, false; }
static void GripLetGo(NetItem* gun, PartHold& p, int hand, int why, double) {
    ShareLeave(hand);
    if (g_myGrip[hand].last.id) g_myGrip[hand].ends = 3;
    if (why != PE_THEIRS) return;
    if (!gun || gun->lookalike || !UAlive(gun->key)) return void(TookNot(hand, "there's no real copy of it here"));
    // they let go of it: it's in your hand, if the game lets it hang from there
    if (Il2CppObject* at = p.gp ? il2cpp_gchandle_get_target(p.gp) : nullptr; !GunHangsFrom(*gun, at)) return void(TookNot(hand, "the game doesn't let a gun hang from there"));
    Il2CppObject *ih = g_netPlayer ? HandOf(g_netPlayer, hand) : nullptr, *in = PartOf(p), *gp = p.gp ? il2cpp_gchandle_get_target(p.gp) : nullptr;
    if (!UAlive(ih) || !UAlive(in) || !UAlive(gp)) return void(TookNot(hand, "the place your hand was on is gone"));
    if (UAlive(RefAt(ih, IT.offHoldInteractable))) return void(TookNot(hand, "your hand holds something else"));
    const uint32_t id = gun->id;
    if (gun->mine) {  // your other hand has it by now: this one stays on as well
        if (!YourGrip(*gun, 1 - hand)) return void(TookNot(hand, "it's yours already, and not in your other hand"));
    } else {
        if (gun->kind != NK_WORLD) return void(TookNot(hand, "they put it away, or into something"));
    }
    GripTake(id, hand, in, gp, "your friend let go of %s while your hand was on it: it's yours, in that hand (120)");
}
static Il2CppObject* TakeWhole(NetItem& gun, Il2CppObject* gp, Il2CppObject** in);  // puppet.inc
static void GripTake(uint32_t id, int hand, Il2CppObject* in, Il2CppObject* gp, const char* why) {
    Il2CppObject* ih = g_netPlayer ? HandOf(g_netPlayer, hand) : nullptr;
    NetItem* gun = NetById(id);
    if (!gun || !UAlive(ih)) return;
    if (!gun->mine) {
        Il2CppObject* const was = gp;
        if (PieceOn("HOLDCOPY_OFF")) gp = TakeWhole(*gun, gp, &in);
        else MakeMine(id);
        gun = NetById(id);
        if (!gun || !gun->mine || !UAlive(gun->key)) return void(TookNot(hand, "it couldn't become yours"));
        if (!gp) return void(TookNot(hand, "it's yours, but there's no place on it for your hand"));
        if (gp != was) NLOG("...your hand goes to the same place of what's in %s now (120)", NN(*gun));
        if (CompoundOf(gun->key)) UnfreezeGroup(KeyVrb(gun->key));
    }
    Il2CppObject* root = SafeInvoke(GG.mRoot, in, nullptr, "looking at a gun");
    if (!UAlive(root)) return void(TookNot(hand, "the game has no whole for that place"));
    int input = 0;  // InteractionHand.GrabInput.Generic
    void* a[3] = {root, gp, &input};
    SafeInvoke(GG.mGrab, ih, a, "a gun your friend let go of into your hand");
    NLOG(why, NN(*gun));
    g_took[hand].id = id, g_took[hand].at = NowSec(), g_handSum.moved++;
}
// Only a hand on a grip got the gun
static Il2CppObject* GunByPlace(NetItem& gun, Il2CppObject* gp) {  // the Interactable of that gun (or of what's in it, or on it) this place belongs to
    const std::vector<Il2CppObject*> bodies = GripBodies(gun);
    for (Il2CppObject* b : bodies) if (Il2CppObject* in = nullptr; GripOfBody(gp, b, &in)) return in;
    for (auto& n : g_net) if (Il2CppObject* in = nullptr; n.id != gun.id && UAlive(n.key) && KeyVrb(n.key) == KeyVrb(gun.key) && GripOfBody(gp, n.key, &in)) return in;
    return nullptr;
}
static Il2CppObject* NearestOwn(NetItem& gun, Vec3 hand, Il2CppObject** in) {  // the gun's own place nearest to there: for a hand on something that's no place to hold it by
    Il2CppObject* best = nullptr;
    float bd = 0.35f * 0.35f;
    for (Il2CppObject* b : GripBodies(gun)) {
        void* arr = UAlive(KeyGo(b)) ? GetComponentsDeep(KeyGo(b), GG.type) : nullptr;
        for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c && i < 96; i++) {
            Il2CppObject *gp = (Il2CppObject*)ArrayAt(arr, i), *of = nullptr;
            if (!UAlive(gp) || !GoActive(CallObj0(H.mCompGameObject, gp)) || !GripOfBody(gp, b, &of)) continue;
            const float d = Dist2(GetPos(CallObj0(H.mCompTransform, gp)), hand);
            if (d < bd) bd = d, best = gp, *in = of;
        }
    }
    return best;
}
static bool HoldStays(NetItem* gun, const PartHold& p, int hand) {
    if (g_partnerParts[p.entry].kind == PH_FOREGRIP || p.byGame || !GG.ok || !PieceOn("HOLDSTAY_OFF") || !gun || gun->lookalike || !UAlive(gun->key)) return false;
    if (p.entry == kMagPart && g_magPull[hand].rel) return TookNot(hand, "you're taking its magazine out");  // its release is pushed: it comes out by itself
    Il2CppObject *ih = g_netPlayer ? HandOf(g_netPlayer, hand) : nullptr, *gp = p.gp ? il2cpp_gchandle_get_target(p.gp) : p.look ? il2cpp_gchandle_get_target(p.look) : nullptr;
    if (!UAlive(ih) || !UAlive(gp)) return TookNot(hand, "the place your hand was on is gone");
    if (UAlive(RefAt(ih, IT.offHoldInteractable))) return TookNot(hand, "your hand holds something else");
    if (gun->mine ? !YourGrip(*gun, 1 - hand) : gun->kind != NK_WORLD) return TookNot(hand, gun->mine ? "it's yours already, and not in your other hand" : "they put it away, or into something");  // your other hand has it by now: this one stays on as well
    if (!GunHangsFrom(*gun, gp)) return TookNot(hand, "the game doesn't let a gun hang from there");
    Il2CppObject* in = GunByPlace(*gun, gp);
    static int logs = 0;
    if (!in && LogMore(logs, 20)) {
        int parents = 0;
        ListAt(RefAt(gp, NA.offGpParents), 0, &parents);
        NLOG("...%s has no hold at its %s; that place belongs to %d thing(s), the copy was made %.2f s ago (120)", NN(*gun), g_partnerParts[p.entry].name, parents, NowSec() - gun->lastReplace);
    }
    if (!in && PieceOn("HOLDCOPY_OFF")) {  // never dropped: the nearest place it can be held by
        gp = NearestOwn(*gun, GetPos(CallObj0(H.mCompTransform, gp)), &in);
        if (in) NLOG("...it hangs from the nearest place that has one (120)");
    }
    if (!in) return TookNot(hand, "that place isn't one of the gun's own, and none is near");
    const uint32_t id = gun->id;
    NLOG("your friend let go of %s while your hand was on its %s: it hangs from that hand now (120)", NN(*gun), g_partnerParts[p.entry].name);
    GripTake(id, hand, in, gp, "%s is yours, by the place you had hold of (120)");
    gun = NetById(id);
    return gun && gun->mine;
}
static void TookSay(NetItem* gun, const PartHold& p, int hand) {  // EndHold: they let go of it with your hand on it
    static int logs = 0;
    if (g_took[hand].id || !g_took[hand].why) return;
    g_handSum.not_++;
    if (!LogMore(logs, 60)) return;
    NLOG("your friend let go of %s with your %s hand on its %s, and it did NOT go into your hand: %s (120)", gun ? NN(*gun) : "something", hand ? "right" : "left", g_partnerParts[p.entry].name, g_took[hand].why);
}
static void TookLook(int hand, double now) {
    auto& t = g_took[hand];
    if (!t.id || now - t.at < 0.4) return;
    static int logs = 0;
    NetItem* n = NetById(t.id);
    const bool there = n && n->mine && UAlive(n->key) && YourGrip(*n, hand);
    Il2CppObject* ih = g_netPlayer ? HandOf(g_netPlayer, hand) : nullptr;
    const bool open = UAlive(ih) && PT.mGrip && !BoxedBool(SafeInvoke(PT.mGrip, ih, nullptr, "reading the grip"));
    (there ? g_handSum.there : open ? g_handSum.opened : g_handSum.lost)++;
    if (LogMore(logs, 60)) NLOG("%s, taken over from your friend 0.4 s ago: %s (120)", n ? NN(*n) : "what you had", there ? "still in your hand, as it should be" : !n ? "it's GONE" : !UAlive(n->key) ? "its object is GONE" : !n->mine ? "it's theirs again" : open ? "you opened your hand" : "NOT in your hand, which is still closed");
    t.id = 0;
}
// ==== a magazine seated in their gun that lies there: the gun comes with it (SeatedInLying, shareditems.inc) ====

static bool GunInstead(int hand, NetItem& mag, NetItem& gun) {  // your hand has just closed on the magazine
    Il2CppObject *ih = g_netPlayer ? HandOf(g_netPlayer, hand) : nullptr, *in = UAlive(ih) && IT.offHoldInteractable ? RefAt(ih, IT.offHoldInteractable) : nullptr;
    Il2CppObject* gp = UAlive(in) && NA.offGrabPoint ? RefAt(ih, NA.offGrabPoint) : nullptr;
    if (!GG.ok || !NA.mHandDrop || !UAlive(gp)) return false;
    const uint32_t id = gun.id;
    NLOG("your hand is at %s, seated in %s that lies there: you take the gun, with it in (120)", NN(mag), NN(gun));
    SafeInvoke(NA.mHandDrop, ih, nullptr, "a magazine that sits in a gun");  // the well takes none that is held
    GripTake(id, hand, in, gp, "you took %s by its magazine");
    return true;
}
static void (*orig_DistanceGrab)(Il2CppObject*, Il2CppObject*, int, bool, const MethodInfo*);
static Il2CppObject* FetchInstead(Il2CppObject* target) {  // what the beam gets for this Throwable
    Il2CppObject *go = UAlive(target) ? CallObj0(H.mCompGameObject, target) : nullptr, *v = UAlive(go) && NA.vrbType ? GetComponent(go, NA.vrbType) : nullptr;
    NetItem *n = UAlive(v) ? NetByKey(v) : nullptr, *g = n ? SeatedInLying(*n) : nullptr;
    Il2CppObject* of = g && NA.throwType ? GetComponent(KeyGo(KeyVrb(g->key)), NA.throwType) : nullptr;
    if (g && !UAlive(of)) of = GetComponent(KeyGo(g->key), NA.throwType);
    if (!UAlive(of)) return target;
    NLOG("your beam is at %s, seated in %s that lies there: it fetches the gun (120)", NN(*n), NN(*g));
    return of;
}
static void hk_DistanceGrab(Il2CppObject* self, Il2CppObject* target, int input, bool multi, const MethodInfo* m) {
    orig_DistanceGrab(self, NetOn() ? FetchInstead(target) : target, input, multi, m);
}
static const int kGripPart = PartnerAddPart({PH_FOREGRIP, "grip", "GRIPS_OFF", GripReach, nullptr, GripHeld, GripLetGo, 0.10f, 0.25f});

// ==== handing over: their hand on the main grip, yours only on others ====

struct GripGiftT { uint32_t id = 0; double until = 0; bool on[2] = {}; Pin gp[2]; };  // gp: where each hand was
static PerFriend<GripGiftT> g_gripGiftOf;
#define g_gripGift g_gripGiftOf[g_who]  // owner (one friend; a row per player when there are more)
static bool GripGiveDo(NetItem& gun, Rd& in, int, Wr&, uint8_t& why) {
    in.u8();
    Il2CppObject* main = GripsOn() ? MainGrip(gun) : nullptr;
    Il2CppObject* yours[2] = {YourGrip(gun, 0), YourGrip(gun, 1)};
    why = GI_THEIRS;
    ActItem* a = LeverHandOn() ? ActFor(gun.id) : nullptr;
    if (Il2CppObject* g = a ? ActGun(*a, gun) : nullptr)
        if (OwnHandOnLever(g)) {  // you're only working its lever: that's no handing over
            static double said = -1e9;
            if (NowSec() - said > 5) NLOG("%s: your hand works its lever, so your friend's on the main grip doesn't get it (101)", NN(gun));
            said = NowSec();
            return false;
        }
    if (in.bad || !main || yours[0] == main || yours[1] == main || (!yours[0] && !yours[1])) return false;
    g_gripGift.id = gun.id, g_gripGift.until = NowSec() + 2.0;
    for (int h = 0; h < 2; h++) g_gripGift.on[h] = yours[h] != nullptr, g_gripGift.gp[h] = yours[h];
    return true;
}
static bool GripGiven(NetItem& n) {  // their claim on it, or on what's in it: let through
    if (!g_gripGift.id || NowSec() > g_gripGift.until) return false;
    NetItem* host = HostOf(n);
    return n.id == g_gripGift.id || (n.lastKind == NK_ITEM && n.lastParent == g_gripGift.id) || (host && host->id == g_gripGift.id);
}
static void GripGiveAnswer(uint32_t no, uint32_t id, int result, uint8_t, Rd&) {
    for (int h = 0; h < 2; h++) {
        if (g_gripAsk[h].no != no) continue;
        g_gripAsk[h].no = 0;
        PartHold& p = g_partHold[h];
        NetItem* gun = NetById(id);
        if (result == PA_NO || !gun || gun->mine || p.entry < 0 || p.gun != id || p.user != GU_MAIN) return;
        Il2CppObject *in = PartOf(p), *gp = p.gp ? il2cpp_gchandle_get_target(p.gp) : nullptr, *ih = g_netPlayer ? HandOf(g_netPlayer, h) : nullptr;
        if (!UAlive(in) || !UAlive(gp) || !UAlive(ih) || UAlive(RefAt(ih, IT.offHoldInteractable))) return;
        PartnerLetGo(h);
        GripTake(id, h, in, gp, "your friend handed you %s: your hand is on its main grip, theirs only on another (120)");
        return;
    }
}
static const int kGripGive = PartnerAddWhat({kGripGiveWhat, "handing it over", "GRIPGIVE_OFF", GripGiveDo, GripGiveAnswer, GI_THEIRS});
static void GripGiftFrame(double now) {  // you handed it over: your closed hand stays on it
    auto& g = g_gripGift;
    if (!g.id) return;
    NetItem* n = NetById(g.id);
    if (now > g.until || !n) return g.gp[0] = nullptr, g.gp[1] = nullptr, void(g = {});
    if (n->mine) return;  // their claim is on its way
    for (int h = 0; h < 2; h++) {
        Il2CppObject* ih = g.on[h] && g_netPlayer ? HandOf(g_netPlayer, h) : nullptr;
        if (!UAlive(ih)) continue;
        bool grip = BoxedBool(SafeInvoke(PT.mGrip, ih, nullptr, "reading the grip")), trig = PT.mTrigger && BoxedBool(SafeInvoke(PT.mTrigger, ih, nullptr, "reading the trigger"));
        if ((!grip && !trig) || PartnerHolding(h) || UAlive(RefAt(ih, IT.offHoldInteractable))) {
            if (!UAlive(RefAt(ih, IT.offHoldInteractable)) || PartnerHolding(h)) g.on[h] = false;
            continue;
        }
        if (PT.mTimerSet && PT.offNoGrab) {  // it's closed: it would pick up the next best thing meanwhile
            float t = 0.1f;
            void* a[1] = {&t};
            SafeCall(PT.mTimerSet, (char*)ih + PT.offNoGrab, a, "keeping a hand on a part");
        }
        if (!GunInTheirHand(*n)) continue;
        PartSpot s;
        g.on[h] = false;
        Il2CppObject* hp = RefAt(ih, PT.offHover);
        Vec3 at = UAlive(hp) ? GetPos(hp) : PosOf(PartnerHandPose(h));
        // 0.66: it was on the slide, the bolt...: it stays there, and doesn't look for a grip
        int part = -1;
        for (size_t k = 0; k < g_partnerParts.size() && part < 0 && UAlive(g.gp[h]) && PieceOn("HOLDSTAY_OFF"); k++) {
            PartnerPart& e = g_partnerParts[k];
            PartSpot t;
            if ((int)k != kGripPart && e.reach && PieceOn(e.off) && e.reach(*n, at, t) && UAlive(t.part) && UAlive(t.at) && g.gp[h] == t.gp) part = (int)k, s = t;
        }
        if (part >= 0) BeginHold(h, part, *n, s, false, !grip, now);
        else if (GripReach(*n, at, s) && Dist2(s.where, at) < 0.15f * 0.15f) BeginHold(h, kGripPart, *n, s, false, !grip, now);
    }
}

static Il2CppObject* GripHand(NetItem& n, const HandEntry& e, double) {  // owner; what their hand is shown on
    if (!GripsOn() || !n.heldLocal || !UAlive(n.key)) return nullptr;
    for (int h = 0; h < 2; h++) {
        Il2CppObject* gp = YourGrip(n, h);
        if (gp && Dist2(GripPlace(n, gp), {e.a[0], e.a[1], e.a[2]}) < kSameGrip * kSameGrip) return nullptr;  // yours is there: theirs lets go
    }
    return CallObj0(U.mGoGetTransform, KeyGo(n.key));
}
static void PartGripFrame(double now) {  // after PartnerFrame
    GripGiftFrame(now);
    for (auto& r : g_myGrip) {
        if (r.ends <= 0 || now - r.sentAt < 1.0 / 30) continue;
        r.ends--, r.sentAt = now;
        r.last.flags = PF_END;
        SendPart(r.last);
    }
}
