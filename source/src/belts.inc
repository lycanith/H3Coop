// belts.inc: taking things from each other's belts and vests
// The host switches it, for everybody in the lobby and for this lobby only
static const float kBeltReach = 0.3f;
static struct {
    bool choice = false;    // host
    uint32_t from = 0;      // guest: which game of the host's said so
    bool theirs = false;    // ...and what
    bool looked = false, open = false;  // open: a lobby is there
    const MethodInfo *mLocked = nullptr, *mStrapped = nullptr;
} g_belt;
struct BeltTold { uint32_t session = 0, epoch = 0; int told = 0; };  // nothing said is "off"
static PerFriend<BeltTold> g_beltToldOf;
static bool BeltThere() {
    static const bool off = TEST_SWITCH("BELTTAKE_OFF");
    return !off;
}
static bool SlotOpenTo();  // slots.inc: g_who and you
static bool SlotsAny();
static bool BeltMay() {  // both: may things be taken off each other in this lobby?
    if (!BeltThere() || g_cfg.mode == Config::OFF) return false;
    if (g_cfg.mode == Config::HOST) return g_belt.choice;
    Who who(SlotOf(0));
    return g_belt.theirs && g_belt.from && g_belt.from == M.inSession;
}
static void BeltSet(bool on) {
    if (g_cfg.mode != Config::HOST || !BeltThere() || g_belt.choice == on) return;
    g_belt.choice = on;
    LOG("134: you chose: things on belts and vests %s", on ? "may be taken by the others, unless they're spawnlocked" : "are only for whoever wears them");
}
static void BeltFrame() {  // HostSetFrame
    if (g_cfg.mode == Config::OFF) g_belt.choice = false, g_belt.from = 0;  // a choice is for one lobby
    if (g_cfg.mode != Config::HOST || !BeltThere()) return;
    if (g_belt.open && M_.role == MEET_NOBODY) g_belt.choice = false;
    g_belt.open = M_.role != MEET_NOBODY;
    EachFriend([&] {
        BeltTold& t = g_beltToldOf[g_who];
        if (!PeerLive() || !E.peerSession) return;
        if (t.session != E.peerSession || t.epoch != M.epoch) t = {E.peerSession, M.epoch, 0};
        if (t.told == (int)g_belt.choice) return;
        t.told = g_belt.choice;
        To to(g_who);
        Wr w;
        w.u8(kNmHostSet), w.u8(2), w.u8(g_belt.choice);
        MsgSend(w.s);
    });
}
static void OnBeltMsg(const std::string& msg) {
    if ((uint8_t)msg[2] > 1 || g_cfg.mode != Config::JOIN || !FromHost() || !BeltThere()) return;
    const bool on = msg[2] != 0;
    if (on != BeltMay()) LOG("134: the host says: things on belts and vests %s", on ? "may be taken by the others, unless they're spawnlocked" : "are only for whoever wears them");
    g_belt.from = M.inSession, g_belt.theirs = on;
}

// ==== whoever wears it ====
static bool BeltPocket(Il2CppObject* storage, bool fresh) {  // may others take what's in this pocket of yours?
    if (!(BeltMay() || SlotsAny()) || !UAlive(storage) || !DA.mPocketOut || !DA.mPocketHarness) return false;
    if (!g_belt.looked) {
        g_belt.looked = true;
        Il2CppClass* P = FindClass("Footlong", "Pocket");
        g_belt.mLocked = P ? FindMethod(P, "get_SpawnLocked", 0) : nullptr;
        g_belt.mStrapped = P ? FindMethod(P, "get_Harnessed", 0) : nullptr;
        if (!g_belt.mLocked) LOG("134: a pocket's spawnlock can't be read: nothing on you can be taken");
    }
    if (!g_belt.mLocked) return false;
    struct Known { Pin storage; double at; bool open; };
    static Known known[64];
    Known& k = known[HintSlot((uint64_t)(uintptr_t)storage) & 63];
    const double now = NowSec();
    if (!fresh && k.storage == storage && now - k.at < 0.5) return k.open;
    const char* c = il2cpp_class_get_name(il2cpp_object_get_class(storage));
    Il2CppObject* locked = c && !strcmp(c, "Pocket") ? SafeInvoke(g_belt.mLocked, storage, nullptr, "is a pocket spawnlocked") : nullptr;
    // A gun has no spawnlock: Pocket.Update straps it to its pocket with the very same button
    const bool strapped = locked && g_belt.mStrapped && PieceOn("BELTSTRAP_OFF") && UAlive(SafeInvoke(g_belt.mStrapped, storage, nullptr, "is a pocket's thing strapped down"));
    k.storage = storage, k.at = now;
    return k.open = locked && !BoxedTrue(locked) && !strapped && OnThePlayer(storage);  // no answer: locked
}
static bool BeltGiven(NetItem& n) {  // somebody (g_who) reaches for it
    if (!(BeltMay() || SlotOpenTo()) || !n.mine || n.heldLocal || !UAlive(n.key) || HostOf(n) || NadeGoingOff(n) || VendoKeepsMine(n)) return false;
    Il2CppObject *storage, *by;
    Pose at;
    if (!StoredIn(n.key, &storage, &by) || !BeltPocket(storage, true) || !(SlingPose(storage, by, &at) || PocketPose(storage, by, &at))) return false;
    void *none[1] = {nullptr}, *a[1] = {by};
    SafeInvoke(DA.mPocketHarness, storage, none, "undoing a harness");
    SafeInvoke(DA.mPocketOut, storage, a, "giving what's in a pocket");
    Il2CppObject *still, *what;
    if (StoredIn(n.key, &still, &what)) {
        LOG("134: your %s doesn't come out of its pocket: it stays yours", NN(n));
        return false;
    }
    Il2CppObject* go = CallObj0(H.mCompGameObject, by);
    if (UAlive(go)) {
        if (!GoActive(go)) SetActive(go, true);
        if (SanePose(&at)) SetPosRot(CallObj0(U.mGoGetTransform, go), {at.px, at.py, at.pz}, {at.qx, at.qy, at.qz, at.qw});
    }
    static int logs = 0;
    if (LogMore(logs, 40)) NLOG("134: your friend took %s from your belt or vest", NN(n));
    return true;
}

// ==== whoever reaches for it ====
static bool BeltOpen(const NetItem& n) {
    if (n.mine || n.kind != NK_BODY || !(n.flags & NF_TAKE) || StuckOn(n.kind, n.parent)) return false;
    if (BeltMay()) return true;
    Who who(n.who);
    return SlotOpenTo();
}
static std::vector<Il2CppObject*> GripsIn(Il2CppObject* key);  // gamegrip.inc
static bool HandNearIt(const NetItem& n);
static bool BeltNear(const NetItem& n) { return BeltOpen(n) && HandNearIt(n); }  // is an empty hand of yours close to it?
// 0.71 A blade left in a player is told as a place on their body
static bool StuckNear(const NetItem& n) {
    const NetItem* p = &n;
    for (int i = 0; i < 4 && p && !p->mine && p->kind == NK_ITEM; i++) p = NetById(p->parent);
    return p && !p->mine && StuckOn(p->kind, p->parent) && PieceOn("STUCKGRAB_OFF") && HandNearIt(n);
}
static bool HandNearIt(const NetItem& n) {
    if (!UAlive(n.key) || !UAlive(g_netPlayer)) return false;
    const Vec3 at = GetPos(KeyTransform(n.key));
    for (int h = 0; h < 2; h++) {
        if (UAlive(g_held[h].vrb)) continue;
        const Pose p = ReadHandPose(g_netPlayer, h, h ? U.mPlayerRight : U.mPlayerLeft);
        const Vec3 d = Minus(at, {p.px, p.py, p.pz});
        if (n.kind == NK_BODY && (n.flags & NF_SLUNG)) {  // A gun's own middle is at its grip
            // [R] an AKM's middle is 23 cm from its grip: so where its main grip is, looked up once
            static std::unordered_map<uint32_t, Vec3> grips;
            auto g = grips.find(n.id);
            if (g == grips.end()) {
                Vec3 local = {0, 0, 0};
                for (Il2CppObject* gp : GripsIn(n.key)) {
                    char nm[64];
                    if (UAlive(gp)) ObjName(gp, nm, sizeof(nm)); else continue;
                    if (strstr(nm, "MainGr")) { local = InPose(ReadPose(KeyTransform(n.key)), GetPos(CallObj0(H.mCompTransform, gp))); break; }
                }
                if (grips.size() > 200) grips.clear();
                g = grips.emplace(n.id, local).first;
            }
            if (Dist2(OutOfPose(ReadPose(KeyTransform(n.key)), g->second), {p.px, p.py, p.pz}) < 0.17f * 0.17f) return true;
            continue;
        }
        if (Len2(d) < kBeltReach * kBeltReach) return true;
        // a long gun's middle is far from where it's held: as near as its nearest edge
        if (Len2(d) < 1.f && NU.mEdge) if (const Vec3 e = EdgeOf(VrbBody(n.key), at, {p.px, p.py, p.pz}); Len2(Minus(e, {p.px, p.py, p.pz})) < 0.15f * 0.15f) return true;
    }
    return false;
}
