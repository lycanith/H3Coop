// ==== a scope, a grip, a suppressor onto the gun the friend holds, and off it ====
// 120, on partner.inc
// ON

static bool TurnOn();  // partturn.inc
static bool BeamOn();
static float SlotTurns(Il2CppObject* mount, uint32_t slot);
static bool AttachOn() {
    static const bool off = TEST_SWITCH("ATTACHON_OFF");
    return !off && PartnerOn();
}
static struct {
    bool tried = false, ok = false;
    Il2CppObject *att = nullptr, *mount = nullptr;  // types
    size_t offFits = 0, offAt = 0, offNear = 0;     // Attachment._hovering: CanFit, Mount, NearLerp
    size_t offWait = 0, offOn = 0, offOnTurns = 0;  // _attachWaitBuffer; _mountState: Mount, ThreadedTurns
    size_t offVrb = 0;                              // AttachmentMount.virtualRigidbody
    const MethodInfo *mTryFit = nullptr, *mCanFit = nullptr, *mAttach = nullptr, *mDetach = nullptr, *mClick = nullptr, *mColl = nullptr;
} AA;
static void ResolveAttach() {
    AA.tried = true;
    Il2CppClass *A = FindClass("Footlong", "Attachment"), *M1 = FindClass("Footlong", "AttachmentMount");
    if (A && M1) {
        FieldInfo *hov = FieldOf(A, "_hovering"), *on = FieldOf(A, "_mountState");
        Il2CppClass *HV = hov ? il2cpp_class_from_type(il2cpp_field_get_type(hov)) : nullptr, *ON = on ? il2cpp_class_from_type(il2cpp_field_get_type(on)) : nullptr;
        // a struct's fields are counted from its boxed form: 0x10 less inside the object
        auto in = [](FieldInfo* f, size_t o) { return o >= 0x10 ? il2cpp_field_get_offset(f) + o - 0x10 : (size_t)0; };
        if (HV) AA.offFits = in(hov, FieldOff(HV, "CanFit")), AA.offAt = in(hov, FieldOff(HV, "Mount")), AA.offNear = in(hov, FieldOff(HV, "NearLerp"));
        if (ON) AA.offOn = in(on, FieldOff(ON, "Mount")), AA.offOnTurns = in(on, FieldOff(ON, "ThreadedTurns"));
        AA.offWait = FieldOff(A, "_attachWaitBuffer"), AA.offVrb = FieldOff(M1, "virtualRigidbody");
        AA.mTryFit = FindMethod(M1, "TryFit", 9), AA.mCanFit = FindMethod(M1, "CanFit", 6);
        AA.mAttach = FindMethod(A, "DirectAttach", 6), AA.mDetach = FindMethod(A, "Detach", 1);
        AA.mClick = FindMethod(A, "PlayIndexClickSound", 0), AA.mColl = FindMethod(A, "SetOwnCollision", 1);  // may be missing: no sound; it pushes
        AA.att = TypeObj(A), AA.mount = TypeObj(M1);
        AA.ok = AA.att && AA.mount && AA.offFits && AA.offAt && AA.offNear && AA.offOn && AA.offOnTurns && AA.offWait && AA.offVrb && AA.mTryFit && AA.mCanFit && AA.mAttach && AA.mDetach;
    }
    LOG("attachments onto the friend's gun: %s (120)", !AA.ok ? "missing" : AttachOn() ? "available" : "switched off");
}

// An item, and what's fixed to it that isn't an item of its own
static std::vector<Il2CppObject*> BodiesOf(Il2CppObject* key) {
    std::vector<Il2CppObject*> out = {key};
    Il2CppObject* stuck[16];
    int ns = KeyVrb(key) == key ? StuckBodies(key, stuck, 16) : 0;
    for (int k = 0; k < ns; k++)
        if (!NetByKey(stuck[k])) out.push_back(stuck[k]);
    return out;
}
static uint32_t BodyName(Il2CppObject* v, Il2CppObject* key) { return v == key ? 0 : ObjNameHash(KeyGo(v)); }
static Il2CppObject* AttachmentOf(Il2CppObject* body) {
    Il2CppObject *go = AA.ok ? KeyGo(body) : nullptr, *a = UAlive(go) ? GetComponent(go, AA.att) : nullptr;
    return UAlive(a) ? a : nullptr;
}
static Il2CppObject* AttachedAt(Il2CppObject* a) {  // the mount it's on (null: on none)
    Il2CppObject* m = a ? RefAt(a, AA.offOn) : nullptr;
    return UAlive(m) ? m : nullptr;
}

struct AtMount {
    uint32_t part = 0, gun = 0, partBody = 0, mountBody = 0;
    uint8_t mount = 0;
    int32_t slot = 0, point = 0;
    float rail = 0, turns = 0;
    bool flip = false;
    Vec3 where = {};  // the mount, as the gun sees it
    double at = -1e9;
};
static AtMount g_atMount[2];  // per hand: the friend's mount yours is at
struct AttachAsk { uint32_t no, part, gun; Pose rel; double at; bool holding; };
static std::vector<AttachAsk> g_attachAsks;  // asked for, not answered yet

static NetItem* MountsItem(Il2CppObject* mount) {
    Il2CppObject* v = UAlive(mount) ? RefAt(mount, AA.offVrb) : nullptr;
    NetItem* n = UAlive(v) ? NetByKey(v) : nullptr;
    return n || !UAlive(v) ? n : NetByKey(KeyVrb(v));
}
// Is one of yours at a mount of the gun they have?
static bool AtTheirs(NetItem& n, AtMount& m) {
    for (Il2CppObject* body : BodiesOf(n.key)) {
        Il2CppObject* a = AttachmentOf(body);
        Il2CppObject* mount = a && *(bool*)((char*)a + AA.offFits) ? RefAt(a, AA.offAt) : nullptr;
        NetItem* gun = MountsItem(mount);
        if (!gun || gun->mine || gun->lookalike || !KeptByPeer(*gun)) continue;
        *(int32_t*)((char*)a + AA.offWait) = 3;  // frames; it counts down by itself
        if (*(float*)((char*)a + AA.offNear) < 0.1f || !GunInTheirHand(*gun)) return false;
        Pose p = kNoPose;
        int32_t rung = 0;
        float d = 0, d2 = 0;
        void* arg[9] = {a, &p, &m.slot, &m.point, &rung, &m.rail, &m.flip, &d, &d2};
        if (!BoxedTrue(SafeInvoke(AA.mTryFit, mount, arg, "looking where an attachment goes"))) return false;
        Il2CppObject* on = nullptr;
        for (Il2CppObject* b : BodiesOf(gun->key)) {
            void* arr = UAlive(KeyGo(b)) ? GetComponentsDeep(KeyGo(b), AA.mount) : nullptr;
            for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c && i < 255 && !on; i++)
                if (ArrayAt(arr, i) == (void*)mount) on = b, m.mount = (uint8_t)i;
        }
        if (!on) return false;
        m.part = n.id, m.gun = gun->id, m.partBody = BodyName(body, n.key), m.mountBody = BodyName(on, gun->key);
        m.turns = *(float*)((char*)a + AA.offOnTurns);
        Pose g = PoseRel(GoPose(KeyGo(gun->key)), ReadPose(CallObj0(H.mCompTransform, mount)));
        m.where = {g.px, g.py, g.pz};
        return true;
    }
    return false;
}

static void AttachRelease(AttachAsk& k) {  // it falls (or is in your hand again)
    NetItem* n = NetById(k.part);
    if (k.holding && n && n->mine && UAlive(n->key)) SetVrbKinematic(n->key, false);
    k.holding = false;
}
static void AskAttach(const AtMount& m, double now) {
    NetItem *n = NetById(m.part), *gun = NetById(m.gun);
    Il2CppObject *storage, *by;
    if (!n || !gun || !n->mine || !UAlive(n->key) || KeyVrb(n->key) != n->key || !GunInTheirHand(*gun) || StoredIn(n->key, &storage, &by)) return;
    Wr w;
    w.u32(m.part), w.u32(n->epoch), w.u32(m.partBody), w.u32(m.mountBody), w.u8(m.mount), w.f(m.where.x), w.f(m.where.y), w.f(m.where.z);
    w.u8((uint8_t)m.slot), w.u8((uint8_t)m.point), w.f(m.rail), w.u8(m.flip), w.f(TurnOn() ? 1.f : 0.f);
    uint32_t no = PartnerAsk(4, *gun, w.s);
    if (!no) return;
    NLOG("you let go of %s at your friend's %s: their game puts it on (120)", NN(*n), NN(*gun));
    SetVrbKinematic(n->key, true);
    g_attachAsks.push_back({no, m.part, m.gun, PoseRel(GoPose(KeyGo(gun->key)), ReadPose(KeyTransform(n->key))), now, true});
}

// The friend's game asks for one you let go of at their gun: it gets it, also when your hand has it again meanwhile
static bool AttachGiven(NetItem& n) {
    for (auto& k : g_attachAsks) {
        if (k.part != n.id) continue;
        for (Il2CppObject* body : BodiesOf(n.key)) {  // on something here by now: off that first, or that would go along
            Il2CppObject *a = AttachmentOf(body), *on = AttachedAt(a);
            if (!on || KeyVrb(RefAt(on, AA.offVrb)) == n.key) continue;
            bool quiet = false;
            void* arg[1] = {&quiet};
            SafeInvoke(AA.mDetach, a, arg, "taking an attachment off");
        }
        return true;
    }
    return false;
}

// OWNER: put it on
static Il2CppObject* MountNamed(NetItem& gun, uint32_t body, uint8_t idx, Vec3 where) {  // two alike: the nearer one
    Il2CppObject* best = nullptr;
    float bd = 0.15f * 0.15f;
    const Pose g = GoPose(KeyGo(gun.key));
    for (Il2CppObject* b : BodiesOf(gun.key)) {
        if (BodyName(b, gun.key) != body || !UAlive(KeyGo(b))) continue;
        void* arr = GetComponentsDeep(KeyGo(b), AA.mount);
        if (!arr || idx >= il2cpp_array_length(arr)) continue;
        Il2CppObject* m = (Il2CppObject*)ArrayAt(arr, idx);
        if (!UAlive(m)) continue;
        Pose p = PoseRel(g, ReadPose(CallObj0(H.mCompTransform, m)));
        float d = Dist2({p.px, p.py, p.pz}, where);
        if (d < bd) bd = d, best = m;
    }
    return best;
}
static bool AttachOnDo(NetItem& gun, Rd& in, int, Wr& out, uint8_t& why) {
    const uint32_t id = in.u32(), epoch = in.u32(), partBody = in.u32(), mountBody = in.u32();
    const uint8_t idx = in.u8();
    Vec3 where = {in.f(), in.f(), in.f()};
    int32_t slot = in.u8(), point = in.u8();
    float rail = in.f();
    bool flip = in.u8() != 0;
    const bool byHand = in.f() > 0.5f;
    NetItem* n = NetById(id);
    why = 16;
    if (in.bad || !AA.ok || !n || n->mine || n->lookalike || n->epoch != epoch || !UAlive(n->key) || !SaneF(rail)) return false;
    Il2CppObject *a = nullptr, *mount = MountNamed(gun, mountBody, idx, where);
    for (Il2CppObject* b : BodiesOf(n->key))
        if (!a && BodyName(b, n->key) == partBody) a = AttachmentOf(b);
    why = 17;
    if (!a || !mount || AttachedAt(a)) return false;
    float fit = rail;
    void* arg[6] = {a, &slot, &point, &rail, &flip, &fit};
    why = 18;  // no room: something of yours sits there by now
    if (!BoxedTrue(SafeInvoke(AA.mCanFit, mount, arg, "looking for room for an attachment"))) return false;
    float turns = byHand && TurnOn() ? SlotTurns(mount, (uint32_t)slot) : 0;  // 0 too: it has no thread
    const uint32_t gid = gun.id;
    MakeMine(id);  // first yours, then on the gun: there's one of it all the time
    void* arg2[6] = {mount, &slot, &point, &fit, &flip, &turns};
    SafeInvoke(AA.mAttach, a, arg2, "putting an attachment on");
    n = NetById(id);
    NetItem* g = NetById(gid);
    why = 19;
    if (AttachedAt(a) != mount) return false;  // it's yours now and falls
    if (AA.mClick) SafeInvoke(AA.mClick, a, nullptr, "the click of an attachment");
    // 0.65 It's part of the gun for the one who put it on only when the new gun has come from here
    if (n && PieceOn("ATTACHNOW_OFF")) n->joinedAt = NowSec() - kSettle;
    if (n && g) out.pose(PoseRel(GoPose(KeyGo(g->key)), GoPose(KeyGo(n->key))));
    return true;
}
static void AttachOnAnswer(uint32_t no, uint32_t gun, int result, uint8_t why, Rd& in) {
    for (size_t i = 0; i < g_attachAsks.size(); i++) {
        AttachAsk& k = g_attachAsks[i];
        if (k.no != no) continue;
        if (result == PA_NO) {
            AttachRelease(k);
            if (why == PW_TIMEOUT) return;  // they may still do it: then it's theirs
        }
        const uint32_t part = k.part;
        g_attachAsks.erase(g_attachAsks.begin() + (long)i);
        NetItem *n = NetById(part), *g = NetById(gun);
        Pose at = in.pose();
        if (result != PA_NO && n && !n->mine && g && !in.bad) {  // on the gun at once, not in the air until they say where it is
            n->kind = NK_ITEM, n->parent = gun, n->target = at;
            n->curKind = 255;
        }
        return;
    }
}
static const int kAttachOn = PartnerAddWhat({4, "attachment on", "ATTACHON_OFF", AttachOnDo, AttachOnAnswer});

// Yours joined to a gun that's theirs: put on one that lies there, or the gun changed hands just then
static void AttachStray(double now) {
    static struct { uint32_t id = 0; double since = 0; } odd;
    uint32_t id = 0;
    for (auto& n : g_net) {
        NetItem* g = n.mine && !n.lookalike && !n.heldLocal && UAlive(n.key) && KeyVrb(n.key) != n.key ? HostOf(n) : nullptr;
        if (g && !g->mine && !g->lookalike && AttachedAt(AttachmentOf(n.key))) id = n.id;
    }
    if (!id) { odd.id = 0; return; }
    NetItem *n = NetById(id), *g = HostOf(*n);
    if (!KeptByPeer(*g)) {
        NLOG("you put %s on your friend's %s that lay there: the gun is yours now (120)", NN(*n), NN(*g));
        MakeMine(g->id);
        UnfreezeGroup(KeyVrb(NetById(id)->key));
        return;
    }
    if (odd.id != id) odd.id = id, odd.since = now;
    if (now - odd.since < 0.2) return;
    NLOG("%s of yours was on the copy of your friend's %s only: it's off again (120)", NN(*n), NN(*g));
    bool quiet = false;
    void* arg[1] = {&quiet};
    SafeInvoke(AA.mDetach, AttachmentOf(n->key), arg, "taking an attachment off");
    odd.id = 0;
}

// The friend's scope at your gun: held still by us, its body would push your gun away
static std::vector<uint32_t> g_attachSoft;
static void AttachSoft() {
    auto set = [](NetItem* n, bool on) {
        void* arg[1] = {&on};
        if (n && !n->lookalike && UAlive(n->key))
            if (Il2CppObject* a = AttachmentOf(n->key)) SafeInvoke(AA.mColl, a, arg, "letting an attachment through");
    };
    std::vector<Vec3> mounts;
    bool looked = false;
    for (auto& n : g_net) {
        auto was = std::find(g_attachSoft.begin(), g_attachSoft.end(), n.id);
        const bool soft = was != g_attachSoft.end();
        if (!soft && (n.mine || n.lookalike || (n.kind != NK_LEFT && n.kind != NK_RIGHT) || !AttachmentOf(n.key))) continue;
        bool near = false;
        if (!n.lookalike && UAlive(n.key)) {
            if (!looked) {
                looked = true;
                for (int h = 0; h < 2; h++)
                    if (UAlive(g_held[h].vrb))
                        for (Il2CppObject* b : BodiesOf(KeyVrb(g_held[h].vrb))) {
                            void* arr = UAlive(KeyGo(b)) ? GetComponentsDeep(KeyGo(b), AA.mount) : nullptr;
                            for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c && mounts.size() < 64; i++)
                                if (UAlive((Il2CppObject*)ArrayAt(arr, i))) mounts.push_back(GetPos(CallObj0(H.mCompTransform, (Il2CppObject*)ArrayAt(arr, i))));
                        }
            }
            const Vec3 p = GetPos(KeyTransform(n.key));
            const float r = soft ? 0.4f : 0.3f;
            for (auto& m : mounts) near |= Dist2(m, p) < r * r;
        }
        if (soft && n.mine && (n.heldLocal || AttachedAt(AttachmentOf(n.key)))) {  // in your hand, or on: the game does it by itself
            Il2CppObject* a = AttachmentOf(n.key);
            if (a && !*(bool*)((char*)a + AA.offFits)) set(&n, true);
            g_attachSoft.erase(was);
            continue;
        }
        if (near || soft) set(&n, !near);  // again and again: after Detach the game's own Update switches them on
        if (near == soft) continue;
        if (near) g_attachSoft.push_back(n.id);
        else g_attachSoft.erase(was);
    }
    for (size_t i = g_attachSoft.size(); i-- > 0;)
        if (!NetById(g_attachSoft[i])) g_attachSoft.erase(g_attachSoft.begin() + (long)i);
}

// ==== off (what 5; ATTACHOFF_OFF) ====

static struct {
    bool tried = false, ok = false;
    size_t offScrewed = 0, offIndex = 0, offMounts = 0, offFixed = 0, offInter = 0, offGps = 0;
    size_t offSubOf = 0, offXr = 0;  // AttachmentMount.submountOf, InteractionHand.xrHand (may be missing)
    const MethodInfo *mRoot = nullptr, *mGrab = nullptr, *mNearest = nullptr, *mButton = nullptr, *mLaserGrab = nullptr;
    Il2CppObject* input = nullptr;   // type of Footlong.Input
} AO;
static bool ButtonOff() {
    static const bool off = TEST_SWITCH("ATTACHBTN_OFF");
    return !off && AO.mButton && AO.input && AO.offXr;
}
static void ResolveAttachOff() {
    AO.tried = true;
    if (!AA.tried) ResolveAttach();
    Il2CppClass *A = FindClass("Footlong", "Attachment"), *M1 = FindClass("Footlong", "AttachmentMount"), *I = FindClass("Footlong", "Interactable"), *IH = FindClass("Footlong", "InteractionHand"),
                *G1 = FindClass("Footlong", "GrabPoint"), *S1 = NestedIn("Footlong", "AttachmentMount", "Mount");
    FieldInfo* on = A ? FieldOf(A, "_mountState") : nullptr;
    Il2CppClass* ON = on ? il2cpp_class_from_type(il2cpp_field_get_type(on)) : nullptr;
    size_t screwed = ON ? FieldOff(ON, "MountAndSelfIsThreaded") : 0, index = ON ? FieldOff(ON, "MountIndex") : 0;
    if (screwed > 0x10 && index > 0x10) AO.offScrewed = il2cpp_field_get_offset(on) + screwed - 0x10, AO.offIndex = il2cpp_field_get_offset(on) + index - 0x10;
    if (M1) AO.offMounts = FieldOff(M1, "mounts"), AO.offSubOf = FieldOff(M1, "submountOf");
    if (Il2CppClass* IN = FindClass("Footlong", "Input")) AO.mButton = FindMethod(IN, "GetButton", 2), AO.input = TypeObj(IN);
    if (IH) AO.offXr = FieldOff(IH, "xrHand");
    if (S1) AO.offFixed = FieldOff(S1, "_semiPermanent");
    if (A) AO.offInter = FieldOff(A, "_interactable"), AO.mLaserGrab = FindMethod(A, "UseLaserGrabWhenAttached", 0);  // may be missing
    if (I) AO.offGps = FieldOff(I, "grabPoints"), AO.mRoot = FindMethod(I, "get_Root", 0);
    if (IH) AO.mGrab = FindMethod(IH, "ForceGrab", 3);
    if (G1) AO.mNearest = FindMethod(G1, "GetNearestPointOnShape", 1);  // may be missing: the grab point's middle
    AO.ok = AA.ok && AO.offScrewed && AO.offIndex && AO.offMounts && AO.offFixed && AO.offInter && AO.offGps && AO.mRoot && AO.mGrab;
    LOG("attachments off the friend's gun: %s (120)", !AO.ok ? "missing" : PieceOn("ATTACHOFF_OFF") ? ButtonOff() ? "available, with the button" : "available, by pulling" : "switched off");
}
static bool PullsOff(Il2CppObject* a, bool turned = false) {  // on a mount, not screwed on (turned: also that), not there for good
    Il2CppObject* m = AttachedAt(a);
    if (!m || (!turned && *(bool*)((char*)a + AO.offScrewed))) return false;
    Il2CppObject* arr = RefAt(m, AO.offMounts);
    const uint32_t i = *(uint32_t*)((char*)a + AO.offIndex);
    Il2CppObject* slot = arr && i < il2cpp_array_length(arr) ? (Il2CppObject*)ArrayAt(arr, i) : nullptr;
    return slot && !*(bool*)((char*)slot + AO.offFixed);
}
static Il2CppObject* AttachUnder(Il2CppObject* a) {  // the attachment it's mounted on (null: on the gun itself)
    static const bool off = TEST_SWITCH("ATTACHSUB_OFF");
    Il2CppObject *m = off || !AO.offSubOf ? nullptr : AttachedAt(a), *u = m ? RefAt(m, AO.offSubOf) : nullptr;
    return UAlive(u) && u != a && AttachedAt(u) ? u : nullptr;
}
// What comes off with your hand on `a`
static Il2CppObject* ComesOff(Il2CppObject* a) {
    for (int i = 0; i < 4 && a; i++, a = AttachUnder(a)) {
        if (PullsOff(a)) return a;
        if (!AttachedAt(a) || *(bool*)((char*)a + AO.offScrewed)) return nullptr;
    }
    return nullptr;
}
// Is a hand of yours on it, or on something mounted on it (that would come off with it)?
static bool HandAlong(Il2CppObject* a) {
    for (int h = 0; h < 2; h++) {
        Il2CppObject* x = UAlive(g_held[h].vrb) ? AttachmentOf(g_held[h].vrb) : nullptr;
        for (int i = 0; i < 6 && x; i++, x = AttachUnder(x)) if (x == a) return true;
    }
    return false;
}
// The friend's hand as a real hand of the game (puppet.inc) on it, or on something mounted on it: the game takes it off then
static bool PuppetAlong(NetItem& gun, Il2CppObject* a) {
    for (Il2CppObject* b : BodiesOf(gun.key)) {
        Il2CppObject *top = b == gun.key ? nullptr : AttachmentOf(b), *x = top;
        for (int i = 0; i < 6 && x && x != a; i++) x = AttachUnder(x);
        Il2CppObject *in = x == a && top ? RefAt(top, AO.offInter) : nullptr, *list = UAlive(in) ? RefAt(in, AO.offGps) : nullptr;
        int n = 0;
        ListAt(list, 0, &n);
        for (int i = 0; i < n && i < 32; i++) if (PuppetHandOn(ListAt(list, i, &n))) return true;
    }
    return false;
}
static Il2CppObject* AttachGrip(Il2CppObject* a, Vec3 hand, Vec3* where) {  // the nearest of its grab points
    Il2CppObject *in = RefAt(a, AO.offInter), *best = nullptr;
    int n = 0;
    float bd = 1e9f;
    Il2CppObject* list = UAlive(in) ? RefAt(in, AO.offGps) : nullptr;
    ListAt(list, 0, &n);
    for (int i = 0; i < n && i < 16; i++) {
        Il2CppObject *g = ListAt(list, i, &n), *go = UAlive(g) ? CallObj0(H.mCompGameObject, g) : nullptr;
        if (!UAlive(go) || ReachSkips(g) || !GoActive(go)) continue;
        Vec3 p = GetPos(CallObj0(H.mCompTransform, g));
        void* arg[1] = {&hand};
        if (Il2CppObject* b = AO.mNearest ? SafeInvoke(AO.mNearest, g, arg, "looking for a grip") : nullptr) memcpy(&p, (char*)b + 0x10, sizeof(float) * 3);
        float d = Dist2(p, hand);
        if (d < bd) bd = d, best = g, *where = p;
    }
    return best;
}
// In the game a hand can't close on a scope, a laser or a thing screwed on all the way
static float BehindOthers(Il2CppObject* a) {
    return AO.mLaserGrab && BeamOn() && BoxedBool(SafeInvoke(AO.mLaserGrab, a, nullptr, "asking about an attachment")) ? 0.06f : 0.f;
}
// Its own grip is also "a free grip of the gun"
static bool TightOn() { return PieceOn("THREADTIGHT_OFF") && BeamOn(); }
static bool ScrewedTight(Il2CppObject* a) {
    return a && AO.offScrewed && AO.mLaserGrab && TightOn() && AttachedAt(a) && *(bool*)((char*)a + AO.offScrewed) && BoxedBool(SafeInvoke(AO.mLaserGrab, a, nullptr, "asking about a thread"));
}
static bool AttachNoGrip(NetItem& gun, Il2CppObject* body) {
    if (body != gun.key && AO.ok && ScrewedTight(AttachmentOf(body))) return true;
    Il2CppObject* a = body != gun.key && AO.ok && PieceOn("ATTACHGRIP_OFF") && PieceOn("ATTACHOFF_OFF") ? AttachmentOf(body) : nullptr;
    return a && ComesOff(a) && BehindOthers(a) > 0;
}
static bool AttachReach(NetItem& gun, Vec3 hand, PartSpot& s) {
    if (!AO.tried) ResolveAttachOff();
    float bd = 1e9f;
    if (AO.ok)
        for (Il2CppObject* b : BodiesOf(gun.key)) {
            Il2CppObject *a = b == gun.key ? nullptr : AttachmentOf(b), *off = a && GoActive(KeyGo(b)) ? ComesOff(a) : nullptr;
            Vec3 p;
            Il2CppObject* g = off ? AttachGrip(a, hand, &p) : nullptr;
            float d = g ? Dist2(p, hand) : 1e9f;
            if (d >= bd) continue;
            Il2CppObject* body = off == a ? b : nullptr;
            if (!body) for (Il2CppObject* x : BodiesOf(gun.key)) if (x != gun.key && AttachmentOf(x) == off) body = x;
            if (body) bd = d, s.part = off, s.at = CallObj0(H.mCompTransform, off), s.gp = g, s.where = p, s.which = BodyName(body, gun.key);
        }
    if (s.part) s.behind = BehindOthers(s.part);
    return s.part != nullptr;
}
static uint32_t AskAttachOff(NetItem& gun, Il2CppObject* a, uint32_t which, bool turned) {
    Pose at = PoseRel(GoPose(KeyGo(gun.key)), ReadPose(CallObj0(H.mCompTransform, a)));
    Wr w;
    w.u32(which), w.f(at.px), w.f(at.py), w.f(at.pz), w.u8(turned);
    return PartnerAsk(5, gun, w.s);
}
// The button the game asks for, pressed by the hand that's on it
static bool AttachButton(PartHold& p, int hand, double now) {
    static GcHandle input = 0;
    static bool was[2];
    Il2CppObject *in = input ? il2cpp_gchandle_get_target(input) : nullptr, *ih = g_netPlayer ? HandOf(g_netPlayer, hand) : nullptr;
    if (!UAlive(in)) {
        static double next = 0;
        if (now < next) return false;
        next = now + 1.0;
        std::vector<Il2CppObject*> all = AllOf(AO.input);
        if (all.empty()) return false;
        FreeHandle(input);
        input = il2cpp_gchandle_new(in = all[0], false);
    }
    if (!UAlive(ih)) return false;
    int key = 0, xr = *(int*)((char*)ih + AO.offXr);  // 0: XRKeyCode.Primary
    void* arg[2] = {&key, &xr};
    const bool down = BoxedBool(SafeInvoke(AO.mButton, in, arg, "reading a button")), pressed = down && !was[hand] && p.since < now;
    was[hand] = down;
    return pressed;
}
static void AttachPulled(NetItem& gun, PartHold& p, int hand, double now) {  // p.user: asked
    if (ButtonOff()) {
        const bool pressed = AttachButton(p, hand, now);
        Il2CppObject* a = PartOf(p);
        if (pressed && !p.user && UAlive(a)) p.user = AskAttachOff(gun, a, p.which, false);
        return;
    }
    Vec3 to, from;
    Il2CppObject* a = PartOf(p);
    if (p.user || !UAlive(a) || !PartnerPull(p, hand, &to, &from) || Dist2(to, from) < 0.07f * 0.07f) return;
    p.user = AskAttachOff(gun, a, p.which, false);
}
static bool AttachOffDo(NetItem& gun, Rd& in, int, Wr& out, uint8_t& why) {
    const uint32_t name = in.u32();
    Vec3 where = {in.f(), in.f(), in.f()};
    const bool turned = in.u8() != 0;
    why = 16;
    if (!AO.tried) ResolveAttachOff();
    if (in.bad || !AO.ok) return false;
    Il2CppObject *a = nullptr, *body = nullptr;
    float bd = 0.15f * 0.15f;
    const Pose g = GoPose(KeyGo(gun.key));
    for (Il2CppObject* b : BodiesOf(gun.key)) {
        Il2CppObject* x = b != gun.key && BodyName(b, gun.key) == name ? AttachmentOf(b) : nullptr;
        if (!x || !PullsOff(x, turned)) continue;
        Pose p = PoseRel(g, ReadPose(CallObj0(H.mCompTransform, x)));
        float d = Dist2({p.px, p.py, p.pz}, where);
        if (d < bd) bd = d, a = x, body = b;
    }
    why = 17;
    if (!a) return false;
    why = 18;  // your own hand is on it
    for (int h = 0; h < 2; h++) if (g_held[h].vrb == body) return false;
    if (HandAlong(a) || PuppetAlong(gun, a)) return false;
    bool yes = true, no = false;
    void* arg[1] = {&yes};
    SafeInvoke(AA.mDetach, a, arg, "taking an attachment off");
    why = 19;  // the game says no: something holds it
    if (AttachedAt(a) || !UAlive(body)) return false;
    void* soft[1] = {&no};  // still in the gun's body: it would throw both apart
    if (AA.mColl) SafeInvoke(AA.mColl, a, soft, "letting an attachment through");
    NetItem* n = NetRegister(body, nullptr, "your friend pulled it off yours");  // `gun` isn't good any more
    if (!n) return false;
    g_attachSoft.push_back(n->id);
    out.u32(n->id), out.u32(n->epoch);
    return true;
}
static void AttachOffAnswer(uint32_t no, uint32_t gun, int result, uint8_t why, Rd& in) {
    if (result == PA_NO) {  // not asked again by the same pull; the button may be pressed again
        for (int h = 0; h < 2; h++) if (why != PW_TIMEOUT && ButtonOff() && PartnerHolding(h) && g_partHold[h].user == no) g_partHold[h].user = 0;
        return;
    }
    const uint32_t id = in.u32(), epoch = in.u32();
    int h = PartnerHolding(0) && g_partHold[0].user == no ? 0 : PartnerHolding(1) && g_partHold[1].user == no ? 1 : -1;
    NetItem *n = NetById(id), *g = NetById(gun);
    if (in.bad || !n) return;
    Il2CppObject* shown = h >= 0 ? PartOf(g_partHold[h]) : nullptr;
    if (g && !g->mine && UAlive(shown)) {  // the gun's copy has it still
        Il2CppObject* go = CallObj0(H.mCompGameObject, shown);
        if (UAlive(go) && go != KeyGo(g->key) && go != KeyGo(n->key)) SetActive(go, false);
    }
    if (h < 0) {
        NLOG("%s is off your friend's gun; your hand had let go, so it falls (120)", NN(*n));
        return;
    }
    PartnerLetGo(h);
    Il2CppObject* ih = HandOf(g_netPlayer, h);
    if (n->mine || n->lookalike || !UAlive(n->key) || HeldByPeer(*n) || !UAlive(ih) || UAlive(RefAt(ih, IT.offHoldInteractable))) return;
    if (epoch > n->epoch) n->epoch = epoch;
    MakeMine(id);
    n = NetById(id);
    Il2CppObject* a = n && UAlive(n->key) ? AttachmentOf(n->key) : nullptr;
    if (!a) return;
    if (CompoundOf(n->key)) UnfreezeGroup(KeyVrb(n->key));
    Vec3 where;
    Il2CppObject *own = RefAt(a, AO.offInter), *root = UAlive(own) ? SafeInvoke(AO.mRoot, own, nullptr, "looking at an attachment") : nullptr;
    Il2CppObject* gp = AttachGrip(a, GetPos(CallObj0(H.mCompTransform, ih)), &where);
    if (!UAlive(root)) return;
    int input = 0;  // InteractionHand.GrabInput.Generic
    void* arg[3] = {root, gp, &input};
    SafeInvoke(AO.mGrab, ih, arg, "an attachment into your hand");
    NLOG("%s is off your friend's gun and in your hand: yours now (120)", NN(*n));
}
static const int kAttachOffPart = PartnerAddPart({PH_ATTACH, "attachment", "ATTACHOFF_OFF", AttachReach, nullptr, AttachPulled, nullptr, 0.10f, 0.8f});
static const int kAttachOff = PartnerAddWhat({5, "attachment off", "ATTACHOFF_OFF", AttachOffDo, AttachOffAnswer});

// ==== it slides along the rail for the one who holds the gun too (ATTACHRAIL_OFF turns this off) ====
struct RailSaid { HandEntry last = {}; double sent = -1e9; int ends = 0; };
static RailSaid g_railSaid[2];
struct RailSeen { uint32_t part = 0, gun = 0; Pose want = kNoPose, now = kNoPose; double at = -1e9, since = 0; };
static RailSeen g_railSeen[2 * kMaxPlayers];  // by HandNo
static bool AtRailHere(uint32_t id, double now) {  // theirs, shown at a rail of your gun this moment (heldforce.inc doesn't pull at it then)
    for (auto& r : g_railSeen) if (r.part == id && id && now - r.at < 0.2) return true;
    return false;
}
static bool RailOn() { return PieceOn("ATTACHRAIL_OFF") && AttachOn(); }
static void RailSay(int h, const AtMount& m, double now) {  // m.part 0: it isn't at one (any more)
    RailSaid& s = g_railSaid[h];
    NetItem *n = NetById(m.part), *g = NetById(m.gun);
    const bool at = n && g && UAlive(n->key) && UAlive(g->key);
    if (!at && !s.ends) return;
    if (now - s.sent < 1.0 / 31) return;
    s.sent = now;
    if (at) {
        const Pose p = PoseRel(GoPose(KeyGo(g->key)), GoPose(KeyGo(n->key)));
        HandEntry e = {};
        e.id = g->id, e.epoch = g->epoch, e.kind = PK_RAIL, e.hand = (uint8_t)(h + 1);
        e.a[1] = (float)(n->id & 0xffff), e.a[2] = (float)(n->id >> 16);
        e.at[0] = p.px, e.at[1] = p.py, e.at[2] = p.pz, e.rot[0] = Q16(p.qx), e.rot[1] = Q16(p.qy), e.rot[2] = Q16(p.qz), e.rot[3] = Q16(p.qw);
        s.last = e, s.ends = 3;
    } else s.ends--, s.last.flags = PF_END;
    SendPart(s.last);
}
static void AttachRailHear(NetItem& gun, const HandEntry& e, double now) {
    RailSeen& r = g_railSeen[HandNo(e.hand)];
    if (e.flags & PF_END) return void(r = RailSeen());
    if (!gun.mine || e.epoch != gun.epoch || !gun.heldLocal || !RailOn() || !(e.a[1] >= 0 && e.a[1] <= 65535) || !(e.a[2] >= 0 && e.a[2] <= 65535)) return;
    const uint32_t id = (uint32_t)e.a[1] | (uint32_t)e.a[2] << 16;
    Pose p = {e.at[0], e.at[1], e.at[2], FromQ16(e.rot[0]), FromQ16(e.rot[1]), FromQ16(e.rot[2]), FromQ16(e.rot[3])};
    if (!SanePose(&p) || Dist2({p.px, p.py, p.pz}, {0, 0, 0}) > 1.5f * 1.5f) return;
    if (r.part != id || r.gun != gun.id) {
        r = RailSeen(), r.part = id, r.gun = gun.id, r.since = now;
        NetItem* n = NetById(id);
        if (n && UAlive(n->key)) {
            r.now = PoseRel(GoPose(KeyGo(gun.key)), CopyPose(*n));
            NLOG("your friend has %s at a rail of your %s: it slides along it here too (120)", NN(*n), NN(gun));
        }
    }
    r.want = p, r.at = now;
}
static void RailShow(double now) {
    static double before = 0;
    const float dt = (float)fmin(fmax(now - before, 0.0), 0.1);
    before = now;
    for (auto& r : g_railSeen) {
        if (!r.part) continue;
        NetItem *n = NetById(r.part), *g = NetById(r.gun);
        if (now - r.at > 0.2 || !n || !g || n->mine || n->lookalike || !g->mine || !UAlive(n->key) || !UAlive(g->key) || KeyVrb(n->key) != n->key || (n->kind != NK_LEFT && n->kind != NK_RIGHT)) {
            if (now - r.at > 0.2 || !n || !g) r = RailSeen();
            continue;
        }
        r.now = Lerp(r.now, r.want, 1 - expf(-dt / 0.035f));
        const Pose p = PoseMul(GoPose(KeyGo(g->key)), r.now);
        SetPosRot(KeyTransform(n->key), {p.px, p.py, p.pz}, {p.qx, p.qy, p.qz, p.qw});
        Pose base;
        bool shown;
        n->cur = p;
        if (BaseOf(*n, &base, &shown)) n->rel = PoseRel(base, p), n->curKind = n->kind, n->curParent = n->parent, n->gliding = false;
    }
}

static void AttachFrame(double now) {  // after PartnerFrame
    if (!NetOn() || !PartnerOn()) return;
    if (!AA.tried) ResolveAttach();
    if (!AO.tried) ResolveAttachOff();
    if (!AA.ok) return;
    static uint32_t level = 0, peer = 0;
    if (level != g_netLevel || peer != GroupSession() || !PartnerTogether()) {
        for (auto& k : g_attachAsks) AttachRelease(k);
        g_attachAsks.clear();
        g_atMount[0] = g_atMount[1] = AtMount();
        for (int h = 0; h < 2; h++) g_railSaid[h] = RailSaid();
        for (auto& r : g_railSeen) r = RailSeen();
        level = g_netLevel, peer = GroupSession();
        return;
    }
    for (int h = 0; h < 2; h++) {
        Il2CppObject* v = UAlive(g_held[h].vrb) ? KeyVrb(g_held[h].vrb) : nullptr;
        NetItem* n = v ? NetByKey(v) : nullptr;
        AtMount& last = g_atMount[h];
        if (v) {
            AtMount m;
            if (AttachOn() && n && n->mine && AtTheirs(*n, m)) m.at = now, last = m;
            else last = AtMount();
            if (RailOn()) RailSay(h, last, now);
            continue;
        }
        if (RailOn()) RailSay(h, AtMount(), now);
        if (!last.part) continue;
        AtMount m = last;
        last = AtMount();
        NetItem* was = NetById(m.part);
        if (now - m.at < 0.15 && was && !InAHand(was->key)) AskAttach(m, now);
    }
    for (size_t i = 0; i < g_attachAsks.size();) {  // waiting for the answer: it stays at the mount
        AttachAsk& k = g_attachAsks[i];
        if (now - k.at > 15.0) {
            AttachRelease(k);
            g_attachAsks.erase(g_attachAsks.begin() + (long)i);
            continue;
        }
        i++;
        NetItem *n = NetById(k.part), *g = NetById(k.gun);
        if (!k.holding) continue;
        Il2CppObject *storage, *by;
        if (!n || !n->mine || !UAlive(n->key)) { k.holding = false; continue; }
        if (!g || !UAlive(g->key) || InAHand(n->key) || StoredIn(n->key, &storage, &by)) { AttachRelease(k); continue; }
        Pose w = PoseMul(GoPose(KeyGo(g->key)), k.rel);
        SetPosRot(KeyTransform(n->key), {w.px, w.py, w.pz}, {w.qx, w.qy, w.qz, w.qw});
    }
    if (RailOn()) RailShow(now);
    if (g_netFrameNo % 4 == 0 && AttachOn()) AttachStray(now);
    if ((g_netFrameNo % 4 == 2 || !g_attachSoft.empty()) && AA.mColl) AttachSoft();
}
