// ==== palming: two magazines in one hand ====
// MagazinePalming, one on each magazine

static struct {
    bool tried = false, ok = false;
    Il2CppObject* type = nullptr;
    size_t offMag = 0, offIndex = 0, offOther = 0, offTimer = 0, offInts = 0, offRegrab = 0, offLimits = 0, offMargin = 0, offMain = 0, offGrip = 0;
    size_t offKind = 0, offTurn = 0, offPast = 0;
    const MethodInfo *mStop = nullptr, *mRecent = nullptr, *mNearest = nullptr, *mFits = nullptr, *mBusy = nullptr;
} PLM;
// 0.66 Why the fixes before didn't hold: they took the two apart at the well and imitated the rest
static struct { uint32_t mag = 0, in = 0; Pose rel = {}; double at = 0, emptyAt = 0; } g_palmKeep[2];  // one that waits beside your hand (PalmKeepFrame)
// So their game had it "lie on" that gun and took it, five times out of five, before the first one was in
static int PalmOwnHand(uint32_t id);  // below: yours, one with the magazine that's in their gun
static int PalmKeepHand(uint32_t id) {
    if (const int h = PalmOwnHand(id); h >= 0) return h;
    if (!id || (g_palmKeep[0].mag != id && g_palmKeep[1].mag != id) || !PieceOn("PALMTOLD_OFF")) return -1;
    return g_palmKeep[0].mag == id ? 0 : 1;
}
static bool g_palmAway[2] = {};       // the two in your hand were away from their wells since you took the second one
static void ResolvePalm() {
    PLM.tried = true;
    if (Il2CppClass* C = FindClass("Footlong", "MagazinePalming")) {
        PLM.type = TypeObj(C), PLM.offMag = FieldOff(C, "_magazine"), PLM.offIndex = FieldOff(C, "ActiveMagPalmIndex");
        PLM.offOther = FieldOff(C, "OtherMagazinePalming"), PLM.offTimer = FieldOff(C, "_disabledTimer"), PLM.mStop = FindMethod(C, "StopMagPalming", 0);
    }
    if (Il2CppClass* C = FindClass("Footlong", "MagazinePalming")) PLM.offInts = FieldOff(C, "_magPalmingInteractions"), PLM.offMain = FieldOff(C, "IsPrimary");
    if (Il2CppClass* C = FindClass("Footlong", "MagazinePalming/MagPalmInteraction")) PLM.offRegrab = FieldOff(C, "_regrabAfter"), PLM.offGrip = FieldOff(C, "_magazinePalmGrabPoint");
    if (Il2CppClass* C = FindClass("Footlong", "Magazine")) PLM.mRecent = FindMethod(C, "get_RecentlyRemoved", 0);
    if (Il2CppClass* C = FindClass("Footlong", "MagazineWell")) PLM.mNearest = FindMethod(C, "GetNearestNormalizedPosition", 2), PLM.offLimits = FieldOff(C, "_magazineRotationLimits"), PLM.offMargin = FieldOff(C, "_insertionMargin"),
        PLM.offKind = FieldOff(C, "_insertionType"), PLM.offTurn = FieldOff(C, "_hingeRotationDegrees"), PLM.offPast = FieldOff(C, "_hingeExtractionThresholdDegrees");
    if (Il2CppClass* C = FindClass("Footlong", "Magazine")) PLM.mFits = FindMethod(C, "get_Insertable", 0), PLM.mBusy = FindMethod(C, "UninsertableGrabPointHeld", 0);
    LOG("two palmed magazines at your friend's gun, by the well's own rule: recently out %d, how deep %d, how turned %d, the grip after it %d (121)", PLM.mRecent != nullptr, PLM.mNearest != nullptr, PLM.offLimits != 0, PLM.offInts && PLM.offRegrab);
    PLM.ok = PLM.type && PLM.offMag && PLM.offIndex && PLM.offOther && PLM.mStop;
    LOG("a magazine palmed out of your friend's gun: %s (121)", !PLM.ok ? "missing" : PieceOn("MAGPALM_OFF") ? "on" : "off");
}
// 0.65 Would the game's own well take it, as it's held now?
static bool PalmWellOn() { return PieceOn("PALMWELL_OFF"); }
static const char* WellWhyNot(Il2CppObject* w, Il2CppObject* m) {
    if (PLM.mRecent && BoxedTrue(SafeInvoke(PLM.mRecent, m, nullptr, "was a magazine just taken out"))) return "it just came out";
    if (PLM.mFits && !BoxedTrue(SafeInvoke(PLM.mFits, m, nullptr, "does a magazine go in at all"))) return "a round is being taken out of it, or the other one of the two is in a gun";
    if (PLM.mBusy && BoxedTrue(SafeInvoke(PLM.mBusy, m, nullptr, "how a magazine is held"))) return "your hand has it by a grip it can't go in with";
    const Pose a = WellPose(w), b = GoPose(CallObj0(H.mCompGameObject, m));
    Il2CppObject* lim = PLM.offLimits ? RefAt(w, PLM.offLimits) : nullptr;
    for (uint32_t i = 0, c = lim ? il2cpp_array_length(lim) : 0; i < c && i < 16; i++) {
        float v[7];  // RotationCheck: wellDirection, magazineDirection, minimumDot
        memcpy(v, (char*)lim + 0x20 + i * sizeof(v), sizeof(v));
        const Pose x = PoseMul({0, 0, 0, a.qx, a.qy, a.qz, a.qw}, {v[0], v[1], v[2], 0, 0, 0, 1}), y = PoseMul({0, 0, 0, b.qx, b.qy, b.qz, b.qw}, {v[3], v[4], v[5], 0, 0, 0, 1});
        if (x.px * y.px + x.py * y.py + x.pz * y.pz < v[6]) return "it's turned too far";
    }
    if (PLM.mNearest) {
        Vec3 p = PosOf(b);
        float q[4] = {b.qx, b.qy, b.qz, b.qw};
        void* in[2] = {&p, q};
        Il2CppObject* r = SafeInvoke(PLM.mNearest, w, in, "how deep a magazine is");
        const float deep = r ? *(float*)((char*)r + 0x10) : 0;
        if (deep < -(PLM.offMargin ? fabsf(*(float*)((char*)w + PLM.offMargin)) : 0.f)) return "it isn't at the mouth yet";
        const float turn = PLM.offKind && PLM.offTurn && PLM.offPast && *(int*)((char*)w + PLM.offKind) == 2 ? *(float*)((char*)w + PLM.offTurn) : 0;
        if (turn > 0 && deep > 1 - *(float*)((char*)w + PLM.offPast) / turn) return "it's turned in too far already: its front edge goes in first";
    }
    return nullptr;
}
static bool MagPalmOn() { return PLM.ok && PieceOn("MAGPALM_OFF"); }
static Il2CppObject* PalmOf(Il2CppObject* mag) {
    Il2CppObject* go = UAlive(mag) ? CallObj0(H.mCompGameObject, mag) : nullptr;
    return UAlive(go) ? GetComponent(go, PLM.type) : nullptr;
}
static Il2CppObject* PalmMate(Il2CppObject* mag) {  // the magazine it's palmed with
    Il2CppObject* p = PalmOf(mag);
    if (!UAlive(p) || *(int*)((char*)p + PLM.offIndex) < 0) return nullptr;
    Il2CppObject *o = RefAt(p, PLM.offOther), *m = UAlive(o) ? RefAt(o, PLM.offMag) : nullptr;
    return UAlive(m) ? m : nullptr;
}
static NetItem* PalmMateItem(NetItem& n) {
    Il2CppObject *m = MagPalmOn() && UAlive(n.key) ? MagOf(n.key) : nullptr, *mate = m ? PalmMate(m) : nullptr;
    if (mate) for (auto& x : g_net) if (x.id != n.id && UAlive(x.key) && MagOf(x.key) == mate) return &x;
    return nullptr;
}
static int PalmHand(Il2CppObject* key) {  // whose hand of yours holds the body it's in
    for (int h = 0; h < 2; h++) {
        Il2CppObject *ih = g_netPlayer && IT.offHoldInteractable ? HandOf(g_netPlayer, h) : nullptr, *in = UAlive(ih) ? RefAt(ih, IT.offHoldInteractable) : nullptr;
        Il2CppObject* v = UAlive(in) ? InteractableVrb(in) : nullptr;
        if (UAlive(v) && KeyVrb(v) == KeyVrb(key)) return h;
    }
    return -1;
}
// Your hand is closed round one magazine, right at the one in their gun, and nothing comes of it: why
static void PalmWhyNot(int h, double now) {
    static double since[2] = {}, said[2] = {};
    Il2CppObject* ih = g_netPlayer && MagPalmOn() ? HandOf(g_netPlayer, h) : nullptr;
    NetItem *mine = nullptr, *theirs = nullptr;
    if (UAlive(ih) && now - said[h] > 5) for (auto& n : g_net) if (n.mine && n.heldLocal && n.heldHand == h && UAlive(n.key) && MagOf(n.key)) mine = &n;
    if (mine && (!PT.mTrigger || !PT.mGrip || !BoxedBool(SafeInvoke(PT.mTrigger, ih, nullptr, "reading the trigger")) || !BoxedBool(SafeInvoke(PT.mGrip, ih, nullptr, "reading the grip")))) mine = nullptr;
    float d = 0.15f;
    if (mine) for (auto& n : g_net) {
        if (n.mine || !UAlive(n.key) || !MagOf(n.key)) continue;
        NetItem* g = HostOf(n);
        if (!g || !GunInTheirHand(*g)) continue;
        const float x = sqrtf(Dist2(GetPos(KeyTransform(n.key)), GetPos(KeyTransform(mine->key))));
        if (x < d) d = x, theirs = &n;
    }
    if (!theirs) return void(since[h] = 0);
    if (!since[h]) since[h] = now;
    if (now - since[h] < 0.25) return;
    said[h] = now, since[h] = 0;
    Il2CppObject *a = PalmOf(MagOf(mine->key)), *b = PalmOf(MagOf(theirs->key));
    const Pose p = GoPose(KeyGo(mine->key)), q = GoPose(KeyGo(theirs->key));
    NLOG("your hand is closed round %s, %.0f cm from %s in their gun and %.0f degrees turned to it, and doesn't palm it: %s%s (121)", NN(*mine), d * 100, NN(*theirs), 2 * acosf(fminf(1.f, fabsf(p.qx * q.qx + p.qy * q.qy + p.qz * q.qz + p.qw * q.qw))) * 57.2958f,
         UAlive(a) ? "" : "yours can't, ", UAlive(b) ? "theirs could" : "theirs can't");
}
typedef bool (*GunHeldFn)(Il2CppObject*, const MethodInfo*);
static GunHeldFn orig_GunHeld = nullptr;
static bool hk_GunHeld(Il2CppObject* gun, const MethodInfo* mi) {
    if (orig_GunHeld(gun, mi)) return true;
    if (!NetOn() || !UAlive(gun) || !MagPalmOn() || !PieceOn("PALMPISTOL_OFF")) return false;
    const NetItem* n = NetItemAt(CallObj0(H.mCompTransform, gun));
    return n && GunInTheirHand(*n);
}
static Il2CppObject* PalmRegrab(Il2CppObject* p) {  // the grip the game goes on with after palming (from it, it can palm again)
    Il2CppObject* list = PLM.offInts && PLM.offRegrab && UAlive(p) ? RefAt(p, PLM.offInts) : nullptr;
    const int i = list ? *(int*)((char*)p + PLM.offIndex) : -1;
    Il2CppObject *e = i >= 0 && i < (int)il2cpp_array_length(list) ? (Il2CppObject*)ArrayAt(list, i) : nullptr, *gp = e ? RefAt(e, PLM.offRegrab) : nullptr;
    return UAlive(gp) ? gp : nullptr;
}
static void PalmHandOn(NetItem& keep, int h, Il2CppObject* grip = nullptr) {  // your hand (back) on this one
    Il2CppObject *ih = h >= 0 ? HandOf(g_netPlayer, h) : nullptr, *a = MagOf(keep.key);
    if (!UAlive(ih) || !a || PalmHand(keep.key) == h) return;
    if (UAlive(RefAt(ih, IT.offHoldInteractable)) && NA.mHandDrop) SafeInvoke(NA.mHandDrop, ih, nullptr, "letting go of a palmed magazine");
    Vec3 where;
    Il2CppObject *in = SafeInvoke(MG.mRoot, a, nullptr, "looking at a magazine"), *gp = !UAlive(in) ? nullptr : grip ? grip : MagGrip(keep, GetPos(CallObj0(H.mCompTransform, ih)), h, &where);
    int input = 0;
    void* g[3] = {in, gp, &input};
    if (UAlive(in)) SafeInvoke(MG.mGrab, ih, g, "a magazine stays in your hand");
}
// Apart, and `keep` stays in the hand
static bool PalmApart(NetItem& keep, NetItem& drop) {
    Il2CppObject *a = MagOf(keep.key), *b = MagOf(drop.key), *pa = PalmOf(a), *pb = PalmOf(b);
    if (!UAlive(pa) || !UAlive(pb)) return false;
    const int h = PalmHand(keep.key);
    Il2CppObject* grip = PalmWellOn() ? PalmRegrab(pa) : nullptr;
    SafeInvoke(PLM.mStop, pa, nullptr, "taking palmed magazines apart");
    for (Il2CppObject* p : {pa, pb}) if (PT.mTimerSet && PLM.offTimer) {  // the hand is still closed, and would take it again
        float t = 0.6f;
        void* s[1] = {&t};
        SafeCall(PT.mTimerSet, (char*)p + PLM.offTimer, s, "palming again");
    }
    if (KeyVrb(keep.key) == KeyVrb(drop.key)) return false;
    PalmHandOn(keep, h, grip);
    return true;
}
static void PalmRest(NetItem& n, float t) {  // the game doesn't palm with this one for so long
    Il2CppObject* q = UAlive(n.key) && PT.mTimerSet && PLM.offTimer ? PalmOf(MagOf(n.key)) : nullptr;
    void* s[1] = {&t};
    if (UAlive(q)) SafeCall(PT.mTimerSet, (char*)q + PLM.offTimer, s, "palming again");
}
// Your hand went from the two to their gun as one of them went in: back onto the grip that holds both
static void PalmHandAgain(int h, NetItem& n) {
    Il2CppObject *ih = HandOf(g_netPlayer, h), *p = PalmOf(MagOf(n.key));
    if (UAlive(p) && PLM.offMain && !*(bool*)((char*)p + PLM.offMain)) p = RefAt(p, PLM.offOther);
    Il2CppObject *list = UAlive(p) && PLM.offInts && PLM.offGrip ? RefAt(p, PLM.offInts) : nullptr, *mag = UAlive(p) ? RefAt(p, PLM.offMag) : nullptr;
    const int i = list ? *(int*)((char*)p + PLM.offIndex) : -1;
    Il2CppObject *e = i >= 0 && i < (int)il2cpp_array_length(list) ? (Il2CppObject*)ArrayAt(list, i) : nullptr, *gp = e ? RefAt(e, PLM.offGrip) : nullptr;
    Il2CppObject* in = UAlive(mag) ? SafeInvoke(MG.mRoot, mag, nullptr, "looking at a magazine") : nullptr;
    if (!UAlive(ih) || !UAlive(gp) || !UAlive(in) || UAlive(RefAt(ih, IT.offHoldInteractable))) return;
    int input = 0;
    void* a[3] = {in, gp, &input};
    SafeInvoke(MG.mGrab, ih, a, "your hand back onto two magazines");
}
// The game palmed one your friend holds (in a hand, on their body): that isn't for you to take
static bool PalmTheirs(NetItem& n) {
    if (n.mine || !PieceOn("PALMTHEIRS_OFF")) return false;
    NetItem *mine = PalmMateItem(n), *gun = n.kind == NK_ITEM ? NetById(n.parent) : nullptr;
    if (!mine || !mine->mine || (gun && GunInTheirHand(*gun)) || !KeptByPeer(n)) return false;
    const uint32_t id = n.id, own = mine->id;
    if (!PalmApart(*mine, n)) return false;
    static int logs = 0;
    NetItem *t = NetById(id), *me = NetById(own);
    if (t) MakeFollower(*t), HeldSwap(*t);
    if (t && me && LogMore(logs, 20)) NLOG("your hand would have palmed %s, which your friend holds: it's theirs, yours stays in your hand (121)", NN(*t));
    return true;
}
static bool g_palmShut[2] = {};  // the two are apart, and that hand hasn't opened since: closed on, it would palm the one just put in right out of their gun again
static bool PalmPressed(int h) {
    Il2CppObject* ih = g_netPlayer ? HandOf(g_netPlayer, h) : nullptr;
    return UAlive(ih) && PT.mTrigger && PT.mGrip && BoxedBool(SafeInvoke(PT.mTrigger, ih, nullptr, "reading the trigger")) && BoxedBool(SafeInvoke(PT.mGrip, ih, nullptr, "reading the grip"));
}
static void PalmTheirsFrame(int h) {  // ...and it isn't tried again while the two are beside each other
    if (!MagPalmOn() || !PieceOn("PALMTHEIRS_OFF")) return;
    if (g_palmShut[h]) g_palmShut[h] = PalmPressed(h);
    NetItem* mine = nullptr;
    for (auto& n : g_net) if (n.mine && n.heldLocal && n.heldHand == h && UAlive(n.key) && MagOf(n.key)) mine = &n;
    if (!mine || PalmMateItem(*mine)) return;
    const Vec3 at = GetPos(KeyTransform(mine->key));
    float held = 0.15f * 0.15f, other = held;
    for (auto& n : g_net) {
        if (n.id == mine->id || n.lookalike || !UAlive(n.key) || !MagOf(n.key)) continue;
        const float d = Dist2(GetPos(KeyTransform(n.key)), at);
        float& least = !n.mine && (n.kind == NK_LEFT || n.kind == NK_RIGHT) ? held : other;
        if (d < least) least = d;
    }
    if (held < other || g_palmShut[h]) PalmRest(*mine, 0.2f);
}
static uint32_t g_palmOut[2] = {};  // the one you palmed out of their gun last: only that one has to be away from the well before it goes in
// TakeJoined: this one of theirs was just palmed
static void PalmTakes(NetItem& n, int h) {
    NetItem* mine = n.mine ? nullptr : PalmMateItem(n);
    if (!mine) return;
    if (h < 0) h = PalmHand(n.key);
    if (h >= 0) g_palmAway[h] = false, g_palmOut[h] = n.id;
    NetItem* gun = n.kind == NK_ITEM ? NetById(n.parent) : nullptr;
    if (h < 0 || !gun || !GunInTheirHand(*gun)) return;
    Wr w;
    w.u32(n.id), w.u8((uint8_t)(MB_PALM | (h ? MB_RIGHT : 0))), w.u32(g_partnerNo + 1);
    const uint32_t no = PartnerAsk(1, *gun, w.s);
    if (!no || no == 0xFFFFFFFFu) return;
    g_palmNo[no & 3] = no;
    NLOG("you palmed %s out of your friend's %s: their game is asked (121)", NN(n), NN(*gun));
}
// BeamHas: your hand seems to have their gun
static bool PalmByGrip(NetItem& gun, int h, Il2CppObject* gp) {
    if (!PieceOn("PALMGRIP_OFF") || !PieceOn("PALMKEEP_OFF") || !UAlive(gp) || !NA.offGpParents || !NA.mWellRemove || g_palmKeep[h].mag) return false;
    NetItem *mine = nullptr, *t = nullptr;
    for (auto& n : g_net) if (n.mine && n.heldLocal && n.heldHand == h && UAlive(n.key) && MagOf(n.key)) mine = &n;
    int c = 0;
    Il2CppObject* list = RefAt(gp, NA.offGpParents);
    ListAt(list, 0, &c);
    for (int i = 0; i < c && i < 4 && mine; i++) {
        Il2CppObject *p = ListAt(list, i, &c), *go = UAlive(p) ? CallObj0(H.mCompGameObject, p) : nullptr;
        for (auto& n : g_net) if (UAlive(go) && !n.mine && UAlive(n.key) && MagOf(n.key) && HostOf(n) == &gun && KeyGo(n.key) == go) t = &n;
    }
    Il2CppObject *m = t ? MagOf(t->key) : nullptr, *w = m ? RefAt(m, NA.offMagWell) : nullptr;
    if (!UAlive(w)) return false;
    const uint32_t id = t->id, own = mine->id, of = gun.id;
    const Pose rel = PoseRel(PartnerHandPose(h), GoPose(KeyGo(t->key)));
    if (Il2CppObject* p = PalmOf(m); UAlive(p) && *(int*)((char*)p + PLM.offIndex) >= 0) SafeInvoke(PLM.mStop, p, nullptr, "palming a magazine out of their gun");
    bool no = false;
    void* a[3] = {&no, &no, &no};
    if (NA.mWellUnlock) SafeInvoke(NA.mWellUnlock, w, nullptr, "unlocking a palmed magazine");
    WellRemove(w, a, "palming a magazine out of their gun");
    if (g_copyWells.count(w)) WellTriggers(w, false);
    NetItem* g = NetById(of);
    if (!(t = NetById(id)) || !g || KeyVrb(t->key) == KeyVrb(g->key)) return false;
    Wr q;
    q.u32(id), q.u8((uint8_t)(MB_PALM | (h ? MB_RIGHT : 0))), q.u32(g_partnerNo + 1);
    const uint32_t no1 = PartnerAsk(1, *g, q.s);
    if (no1 && no1 != 0xFFFFFFFFu) g_palmNo[no1 & 3] = no1;
    MakeMine(id);
    MagMeetAgain(id, of);
    g_palmAway[h] = false, g_palmOut[h] = id;
    if (NetItem* me = NetById(own)) PalmHandOn(*me, h);
    g_palmKeep[h].mag = id, g_palmKeep[h].in = own, g_palmKeep[h].rel = rel, g_palmKeep[h].at = NowSec(), g_palmKeep[h].emptyAt = 0;
    NetItem *me = NetById(own), *it = NetById(id);
    g = NetById(of);
    NLOG("you palmed %s out of your friend's %s by its own grip: yours %s, that one goes along beside it; their game is asked (121)", it ? NN(*it) : "a magazine", g ? NN(*g) : "gun", me && PalmHand(me->key) == h ? "is in your hand" : "ISN'T in your hand");
    return true;
}
// A gun with anything on it comes with the magazine that was in it
static Il2CppObject* PalmLeftIn(NetItem& gun, Il2CppObject* mag) {  // the well this leftover sits in
    if (!UAlive(mag)) return nullptr;
    for (auto& x : g_net) if (UAlive(x.key) && !x.lookalike && MagOf(x.key)) for (Il2CppObject* m : MagScripts(x.key)) if (m == mag) return nullptr;  // one of the shared ones
    for (Il2CppObject* w : WellsOf(gun)) if (RefAt(w, NA.offWellMag) == mag) return w;
    return nullptr;
}
static bool PalmHadLeftover(NetItem& gun, int h, Il2CppObject* gp) {
    if (!PieceOn("PALMLEFT_OFF") || !NA.offGpParents) return false;
    NetItem* mine = nullptr;
    for (auto& n : g_net) if (n.mine && UAlive(n.key) && MagOf(n.key) && ((n.heldLocal && n.heldHand == h) || PalmMate(MagOf(n.key)))) if (!mine || (n.heldLocal && n.heldHand == h)) mine = &n;
    if (!mine) return false;
    Il2CppObject *left = PalmMate(MagOf(mine->key)), *w = PalmLeftIn(gun, left);
    if (!w && UAlive(gp)) {
        int c = 0;
        Il2CppObject* list = RefAt(gp, NA.offGpParents);
        ListAt(list, 0, &c);
        for (Il2CppObject* x : WellsOf(gun)) for (int i = 0; i < c && i < 4 && !w; i++) {
            Il2CppObject *p = ListAt(list, i, &c), *m = RefAt(x, NA.offWellMag);
            if (UAlive(p) && UAlive(m) && CallObj0(H.mCompGameObject, p) == CallObj0(H.mCompGameObject, m) && PalmLeftIn(gun, m) == x) left = m, w = x;
        }
    }
    if (!w) return false;
    const uint32_t own = mine->id, of = gun.id;
    if (Il2CppObject* p = PalmOf(left); UAlive(p) && *(int*)((char*)p + PLM.offIndex) >= 0) SafeInvoke(PLM.mStop, p, nullptr, "letting go of a magazine that isn't there");
    NetItem* g = NetById(of);
    const bool out = g && MagWellFree(*g, w, true, true);
    if ((mine = NetById(own))) PalmHandOn(*mine, h);
    mine = NetById(own), g = NetById(of);
    if (mine && g) NLOG("your hand palmed a magazine of your friend's %s that isn't seen (it came with the gun): it's %s, %s %s in your hand, and the real one can be palmed (121)", NN(*g), out ? "gone" : "STILL there", NN(*mine), PalmHand(mine->key) == h ? "stays" : "ISN'T");
    return true;
}
static void PalmLeftovers(int h, double now) {
    static double next[2] = {};
    if (now < next[h] || !MagPalmOn() || !PieceOn("PALMLEFT_OFF")) return;
    next[h] = now + 0.1;
    const NetItem* mine = nullptr;
    for (auto& n : g_net) if (n.mine && n.heldLocal && n.heldHand == h && UAlive(n.key) && MagOf(n.key)) mine = &n;
    if (!mine || !UAlive(PalmOf(MagOf(mine->key)))) return;
    const Vec3 at = GetPos(KeyTransform(mine->key));
    for (size_t i = 0; i < g_net.size(); i++) {
        if (!GunInTheirHand(g_net[i]) || g_net[i].hidden.empty() || Dist2(GetPos(KeyTransform(g_net[i].key)), at) > 0.6f * 0.6f) continue;
        for (Il2CppObject* w : WellsOf(g_net[i])) if (PalmLeftIn(g_net[i], RefAt(w, NA.offWellMag)) == w) MagWellFree(g_net[i], w, false, true);
    }
}
static bool PalmOutOfGun(NetItem& gun, int h, Il2CppObject* gp = nullptr) {
    if (!MagPalmOn() || !PieceOn("PALMHAND_OFF")) return false;
    if (PalmHadLeftover(gun, h, gp)) return true;
    for (auto& n : g_net) {
        if (!n.mine || !UAlive(n.key) || !MagOf(n.key)) continue;
        NetItem* t = PalmMateItem(n);
        if (!t || t->mine || HostOf(*t) != &gun) continue;
        const uint32_t id = t->id, own = n.id, of = gun.id;
        Il2CppObject *m = MagOf(t->key), *w = RefAt(m, NA.offMagWell);
        bool no = false;
        void* a[3] = {&no, &no, &no};
        if (!UAlive(w) || !NA.mWellRemove) continue;
        if (NA.mWellUnlock) SafeInvoke(NA.mWellUnlock, w, nullptr, "unlocking a palmed magazine");
        WellRemove(w, a, "palming a magazine out of their gun");
        if (g_copyWells.count(w)) WellTriggers(w, false);
        if (!(t = NetById(id)) || KeyVrb(t->key) == KeyVrb(gun.key)) return false;
        PalmTakes(*t, h);  // their gun is asked first, then it's claimed
        MakeMine(id);
        MagMeetAgain(id, of);
        // along the well, as on your own gun: just short of its catch, and your hand pulls it out from there
        if (PieceOn("PALMPAIR_OFF")) if (NetItem* it = NetById(id); it && it->mine && PalmMateItem(*it) && MagNatOut(h, *it, of)) NLOG("...the two slide out of their gun together, as far as you pull (121)");
        NetItem *me = NetById(own), *g = NetById(of);
        if (!me) return true;
        const bool kept = PalmHand(me->key) == h;
        PalmHandOn(*me, h);
        t = NetById(id);
        NLOG("...it's out of the copy of their %s, both in your hand: %s; %s (121)", g ? NN(*g) : "gun", PalmHand(me->key) == h ? "yes" : "no", !kept ? "your hand was put back on yours" : t && PalmMateItem(*t) ? "still palmed" : "apart");
        return true;
    }
    return PalmByGrip(gun, h, gp);
}
// ==== the one that sits in their gun stays there until its release is pushed ====
static struct { uint32_t mag = 0, own = 0, gun = 0, no = 0, no2 = 0; bool given = false, known = false, pressed = true; double at = 0; std::vector<NetItem::RoundList> rounds; } g_palmSeat[2];
static void PalmLoose(NetItem& n);
static bool SeatedOn();                   // gamegrip.inc
static void SeatWeighs(Il2CppObject* w, Il2CppObject* m);
static void SeatStands(Il2CppObject* w, Il2CppObject* m);
static float MagShownDepth(uint32_t mag);
static bool PalmLockOn() { return MagPalmOn() && SeatedOn() && PieceOn("PALMLOCK_OFF"); }
static bool PalmSeatHas(uint32_t id) { return id && (g_palmSeat[0].mag == id || g_palmSeat[1].mag == id); }
static uint32_t PalmSeatAsk(int h, NetItem& n, NetItem& gun, int how) {
    Wr w;
    w.u32(n.id), w.u8((uint8_t)(how | MB_PALM | (h ? MB_RIGHT : 0))), w.u32(g_partnerNo + 1);
    const uint32_t no = PartnerAsk(1, gun, w.s);
    return no == 0xFFFFFFFFu ? 0 : no;
}
// LockMagazine tells the gun that this is its magazine
static void PalmSeatJoin(uint32_t mag, bool on) {
    for (auto& x : g_seats) if (x.mag == mag) {
        Il2CppObject *w = il2cpp_gchandle_get_target(x.well), *m = il2cpp_gchandle_get_target(x.m);
        if (!UAlive(w) || !UAlive(m) || RefAt(w, NA.offWellMag) != m) continue;
        bool& locked = *(bool*)((char*)w + NA.offWellLocked);
        if (on) {
            bool quiet = true;
            void* a[1] = {&quiet};
            locked = false;
            SeatWeighs(w, m);
            SafeInvoke(NA.mWellLock, w, a, "the copy of their gun hears of its magazine");
            static int logs = 0;
            if (!locked && LogMore(logs, 10)) NLOG("...the copy of their gun doesn't take the magazine for its own (121)");
        } else if (locked) SafeInvoke(NA.mWellUnlock, w, nullptr, "the copy of their gun forgets its magazine"), locked = true;
    }
}
static struct { uint32_t mag = 0; double at = -1e9; } g_palmSeatWas;
static void PalmSeatEnd(int h, bool tell) {
    if (tell) g_palmSeatWas.mag = g_palmSeat[h].mag, g_palmSeatWas.at = NowSec();
    if (tell) PalmSeatJoin(g_palmSeat[h].mag, false);
    auto s = g_palmSeat[h];
    g_palmSeat[h] = {};
    if (tell && s.no) g_magOff[h].mag = s.mag, g_magOff[h].gun = s.gun, g_magOff[h].till = NowSec() + 2, g_magOff[h].next = 0;
    if (NetItem* own = NetById(s.own)) if (own->mine && UAlive(own->key)) PalmLoose(*own);
}
static bool PalmSeatAnswer(uint32_t no, bool yes, bool known, const std::vector<NetItem::RoundList>& rounds) {  // MagOutAnswer
    for (auto& s : g_palmSeat) if (s.mag && no && (s.no == no || s.no2 == no)) {
        if (yes) s.given = true, s.known = known, s.rounds = rounds;
        else if (s.no2 == no) s.no2 = 0;
        return true;
    }
    return false;
}
// (Put in anew at that moment it clicked back in at once: only UnlockMagazine sets _unlockedAndInLockArea.)
static void PalmSeatFree(int h, NetItem& n) {
    const auto s = g_palmSeat[h];
    Seat seat;
    for (size_t i = 0; i < g_seats.size(); i++) if (g_seats[i].mag == s.mag) { seat = g_seats[i]; g_seats.erase(g_seats.begin() + (long)i); break; }
    PalmSeatEnd(h, false);
    //  Both questions, the button's and your waiting hand's, get a yes
    if (PieceOn("PALMTWICE_OFF")) for (uint32_t q : {s.no, s.no2}) if (q) g_palmNo[q & 3] = q;
    if (s.known) n.rounds = s.rounds;
    g_palmAway[h] = false, g_palmOut[h] = s.mag;
    MakeMine(s.mag);
    MagMeetAgain(s.mag, s.gun);
    NetItem* it = NetById(s.mag);
    if (!it || !it->mine || !UAlive(it->key)) return;
    UnfreezeGroup(KeyVrb(it->key));
    Il2CppObject *w = seat.well ? il2cpp_gchandle_get_target(seat.well) : nullptr, *m = seat.m ? il2cpp_gchandle_get_target(seat.m) : nullptr;
    NetItem* g = NetById(s.gun);
    bool slides = false;
    if (UAlive(w) && UAlive(m) && g && GunInTheirHand(*g) && RefAt(w, NA.offWellMag) == m && !g_magNat[h].mag && MagNatOn()) {
        const std::vector<Il2CppObject*> wells = WellsOf(*g), parts = MagScripts(it->key);
        MagNat x;
        x.mag = s.mag, x.gun = s.gun, x.well = il2cpp_gchandle_new(w, false), x.t = MagDepth(w), x.from = PoseRel(GoPose(KeyGo(g->key)), GoPose(KeyGo(it->key))), x.since = NowSec(), x.out = true, x.freeTill = NowSec() + 0.5;
        for (size_t i = 0; i < wells.size(); i++) if (wells[i] == w) x.well_i = (int)i;
        for (size_t i = 0; i < parts.size(); i++) if (parts[i] == m) x.which = (int)i;
        MagInsertable(it->key, true);
        MagHandStays(h, *it);
        g_magNat[h] = x, slides = true;
        g_magNatNow = s.mag;
        if (*(bool*)((char*)w + NA.offWellLocked)) SafeInvoke(NA.mWellUnlock, w, nullptr, "their release, for your two magazines");
        g_magNatNow = 0;
        SetVrbKinematic(it->key, true);
        HeldSwap(*g);
    } else NLOG("...the well doesn't go on with it: well %d, magazine %d, gun %d in their hand %d, in it %d, another in the way %d (121)", UAlive(w), UAlive(m), g != nullptr, g && GunInTheirHand(*g), UAlive(w) && RefAt(w, NA.offWellMag) == m, g_magNat[h].mag != 0);
    if (!slides && UAlive(w) && UAlive(m) && RefAt(w, NA.offWellMag) == m) g_seats.push_back(seat), seat = {}, SeatLeave(*it);
    FreeHandle(seat.well), FreeHandle(seat.m);
    if (!slides) slides = PalmMateItem(*it) && MagNatOut(h, *it, s.gun);
    if (NetItem* own = NetById(s.own)) {
        PalmHandOn(*own, h);
        it = NetById(s.mag);
        NLOG("the release of your friend's gun lets %s go: yours, with the other one in your hand: %s; %s (121)", it ? NN(*it) : "it", PalmHand(own->key) == h ? "yes" : "NO", slides ? "the two slide out as far as you pull" : "out at once");
    }
}
// 0.74: your trigger opened, the game's palming was over, and the two were still one body for that picture
static bool PalmSeatApart(NetItem& n) {
    if (!PieceOn("PALMSEATAPART_OFF")) return false;
    const uint32_t id = n.id;
    DetachBody(n.key);
    if (NetItem* it = NetById(id); it && !it->mine && UAlive(it->key)) {
        MakeFollower(*it);
        static int logs = 0;
        if (LogMore(logs, 20)) NLOG("%s stays in their gun: taken off the one in your hand, not claimed (121)", NN(*it));
    }
    return true;
}
// Your hand is on this one of theirs because the game palmed it with yours
static bool PalmSeated(NetItem& n, int h) {
    int k = g_palmSeat[0].mag == n.id ? 0 : g_palmSeat[1].mag == n.id ? 1 : -1;
    if (n.mine || (k < 0 && !PalmLockOn())) return false;
    NetItem *own = PalmMateItem(n), *gun = n.kind == NK_ITEM ? NetById(n.parent) : nullptr;
    const bool in = gun && GunInTheirHand(*gun);
    if (k >= 0) {
        if (!own || !own->mine) return PalmSeatEnd(k, true), PalmSeatApart(n);
        if (g_palmSeat[k].given || (!in && !KeptByPeer(n))) return PalmSeatFree(k, n), true;
        if (!in && NowSec() - g_palmSeat[k].at < 1) return true;  // it clicked in just now: their game says so in a moment
        if (!in) return PalmSeatEnd(k, true), PalmSeatApart(n);
        return true;
    }
    if (!own && g_palmSeatWas.mag == n.id && NowSec() - g_palmSeatWas.at < 0.5) return PalmSeatApart(n);
    if (!own || !own->mine || !in || !(n.flags & NF_LOCKED) || MagShownDepth(n.id) < 0.995f) return false;
    if (h < 0) h = PalmHand(n.key);
    if (h < 0 || g_palmSeat[h].mag) return false;
    auto& s = g_palmSeat[h];
    s = {}, s.mag = n.id, s.own = own->id, s.gun = gun->id, s.at = NowSec();
    s.no = PalmSeatAsk(h, n, *gun, MB_WAIT);
    PalmSeatJoin(n.id, true);
    MagMeetAgain(n.id, gun->id), MagMeetAgain(own->id, gun->id);  // [R] the two became one body just now, and Unity forgot what they're let through: 20 pairs deep in each other shook both guns
    NLOG("you palmed %s, locked in your friend's %s: it stays in until the release goes, your hand has both (121)", NN(n), NN(*gun));
    return true;
}
// Both shook that gun by up to 5 cm
static int PalmOwnHand(uint32_t id) {
    if (!id || !PieceOn("PALMTOLD2_OFF")) return -1;
    for (int h = 0; h < 2; h++) {
        if (g_palmSeat[h].own == id) return h;
        if (!g_magNat[h].mag || g_magNat[h].mag == id) continue;
        NetItem *m = NetById(g_magNat[h].mag), *mate = m ? PalmMateItem(*m) : nullptr;
        if (mate && mate->id == id) return h;
    }
    return -1;
}
static uint32_t MagHandGun(int h) {  // handbody.inc: the gun of theirs your hand has a magazine in
    return !PieceOn("MAGHANDPASS_OFF") ? 0 : g_palmSeat[h].mag ? g_palmSeat[h].gun : g_magNat[h].mag ? g_magNat[h].gun : 0;
}
static bool PalmStays(NetItem& n) {  // LoseItem, MagGiven: one of the two clicked into their gun: theirs now, and still in your hand with the other one
    if (PalmSeatHas(n.id)) return true;
    uint32_t gun = PalmLockOn() ? MagSeatedIn(n.id) : 0;
    NetItem *own = gun ? PalmMateItem(n) : nullptr, *g = NetById(gun);
    const int h = own && own->mine && g && GunInTheirHand(*g) ? PalmHand(n.key) : -1;
    if (h < 0 || g_palmSeat[h].mag) return false;
    if (g_magNat[h].mag == n.id) {  // the well of the copy has it: it goes on there, as theirs
        MagNat x = g_magNat[h];
        Il2CppObject *w = il2cpp_gchandle_get_target(x.well), *m = UAlive(w) ? RefAt(w, NA.offWellMag) : nullptr;
        if (UAlive(m)) g_seats.push_back({n.id, gun, x.well, il2cpp_gchandle_new(m, false), 1});
        else FreeHandle(x.well);
        MagHandBack(h);
        g_magNat[h] = {}, g_magNatWas[h].mag = n.id, g_magNatWas[h].gun = gun, g_magNatWas[h].at = NowSec();
        g_magSlideSaid[h].ends = 3;
    }
    auto& s = g_palmSeat[h];
    s = {}, s.mag = n.id, s.own = own->id, s.gun = gun, s.at = NowSec();
    MagMeetAgain(n.id, gun), MagMeetAgain(own->id, gun);
    NLOG("%s is in your friend's %s, and still one with %s in your hand until you open it (121)", NN(n), NN(*g), NN(*own));
    return true;
}
static void PalmSeatFrame(double now) {
    for (int h = 0; h < 2; h++) {
        auto& s = g_palmSeat[h];
        if (!s.mag) continue;
        NetItem *n = NetById(s.mag), *own = NetById(s.own), *g = NetById(s.gun);
        if (!n || n->mine || !own || !own->mine || !g || !UAlive(n->key) || !UAlive(own->key) || KeyVrb(n->key) != KeyVrb(own->key)) {  // the trigger opened: two again
            const bool two = n && !n->mine && own;
            if (two) NLOG("...%s stays in your friend's gun, your own one in your hand (121)", NN(*n));
            PalmSeatEnd(h, true);
            if (n && !n->mine && UAlive(n->key)) MakeFollower(*n);
            continue;
        }
        SetVrbFlagOnly(KeyVrb(n->key), true);  // both are where the gun is: PlaceCopy
        MagMeetWant(*own, KeyVrb(g->key), false, now), MagMeetWant(*n, KeyVrb(g->key), true, now);
        if (n->kind != NK_ITEM || n->parent != g->id) continue;
        if (!s.no) s.no = PalmSeatAsk(h, *n, *g, MB_WAIT);
        PartnerReq* q = nullptr;  // the yes may come much later: the question stays open
        for (auto& r : g_partnerReqs) if (r.no == s.no) q = &r;
        if (!q && s.no) g_partnerReqs.push_back({s.no, g->id, 1, now, true});
        else if (q && q->late) q->at = now;
        Il2CppObject* w = nullptr;  // a lever your palming hand reaches, or the latch that yours knocks: the copy's own well says so
        for (auto& x : g_seats) if (x.mag == s.mag) w = il2cpp_gchandle_get_target(x.well);
        Il2CppObject* m = MagOf(n->key);
        for (auto& x : g_seats) if (x.mag == s.mag) m = il2cpp_gchandle_get_target(x.m);
        if (UAlive(w) && UAlive(m) && RefAt(w, NA.offWellMag) == m) {
            g_wellRuns = w, g_magNatNow = n->id;
            Pose here;  // along with the gun first, so that it's seen to move as the gun does: SeatMoves
            if (PieceOn("SEATWEIGHT_OFF") && MagPoseAt(w, fmaxf(0, MagDepth(w)), &here)) MagPut(*n, PoseMul(here, MagWhole(m, *n)));
            MagTick(w);  // the game's own: how your hand pulls, the lever, the catch
            g_wellRuns = nullptr, g_magNatNow = 0;
            if (!(n = NetById(s.mag)) || !(g = NetById(s.gun)) || !s.mag) continue;
            const float d = MagDepth(w);
            Pose p;
            if (d < 0.999f && RefAt(w, NA.offWellMag) == m && MagPoseAt(w, fmaxf(0, d), &p)) MagPut(*n, PoseMul(p, MagWhole(m, *n)));
            if (RefAt(w, NA.offWellMag) == m) SeatStands(w, m);
        }
        const bool down = UAlive(w) && (!*(bool*)((char*)w + NA.offWellLocked) || BoxedTrue(SafeInvoke(MG.mPressed, w, nullptr, "looking at the magazine release")));
        if (down && !s.pressed && !s.no2) {
            s.no2 = PalmSeatAsk(h, *n, *g, MB_BUTTON);
            NLOG("...your hand pushes the release of your friend's %s with the two in it (121)", NN(*g));
        }
        s.pressed = down;
    }
}

// LoseItem: theirs after all
static void PalmLost(NetItem& n) {
    if (PalmStays(n)) return;
    NetItem* mine = PalmMateItem(n);
    if (!mine || !mine->mine) return;
    const int h = PalmHand(mine->key);
    const bool apart = PalmApart(*mine, n);
    if (h >= 0) g_palmShut[h] = true;
    NLOG("%s stays with your friend: %s (121)", NN(n), apart ? "your own magazine stays in your hand" : "it couldn't be taken off yours");
}
// Your hand opens: it falls

// So your hand opened and it hung in the air, and your friend's gun "had it lying on it"
static void PalmLoose(NetItem& n) {
    SetVrbFlagOnly(KeyVrb(n.key), false);
    if (KeyVrb(n.key) != n.key && PalmWellOn()) SetVrbFlagOnly(n.key, false);
}
static void PalmKeepEnd(int h, bool toHand) {
    auto k = g_palmKeep[h];
    g_palmKeep[h] = {};
    NetItem* n = NetById(k.mag);
    if (!n || !n->mine || !UAlive(n->key)) return;
    PalmLoose(*n);
    if (toHand) PalmHandOn(*n, h);
    NLOG("...the other one (%s): %s (121)", NN(*n), !toHand ? "your hand let go, it falls" : PalmHand(n->key) == h ? "in your hand again" : "it couldn't be taken into your hand");
}
static bool PalmBusy(int h, double now) {  // the first one is at their well or in it, or the two were just taken apart
    const auto& k = g_palmKeep[h];
    return now - k.at < 0.6 || g_magNat[h].mag == k.in || g_magSlide[h].mag == k.in;
}
static bool PalmKeepFrame(int h, double now) {  // true: there's one waiting beside your hand
    auto& k = g_palmKeep[h];
    if (!k.mag) return false;
    NetItem* n = NetById(k.mag);
    Il2CppObject* ih = g_netPlayer ? HandOf(g_netPlayer, h) : nullptr;
    if (!n || !n->mine || !UAlive(n->key) || !UAlive(ih) || PalmHand(n->key) >= 0) {  // gone, or taken by your other hand
        if (n && n->mine && UAlive(n->key)) PalmLoose(*n);
        static int logs = 0;
        if (LogMore(logs, 20)) NLOG("...the one waiting beside your hand (%s): %s (121)", n ? NN(*n) : "a magazine", !n ? "it's gone" : !n->mine ? "your friend has it now" : UAlive(n->key) && PalmHand(n->key) >= 0 ? "it's in a hand of yours already" : "it can't be moved");
        k = {};
        return false;
    }
    const bool full = UAlive(RefAt(ih, IT.offHoldInteractable)), grip = !PT.mGrip || BoxedBool(SafeInvoke(PT.mGrip, ih, nullptr, "reading the grip"));
    if (!full && !k.emptyAt) k.emptyAt = now;
    if (full) k.emptyAt = 0;
    NetItem* in = NetById(k.in);
    const bool went = !in || !in->mine || KeyVrb(in->key) != in->key;
    if (!full && !grip) return PalmKeepEnd(h, false), false;
    if (!full && (went || now - k.emptyAt > 0.3)) return PalmKeepEnd(h, true), false;
    if (full && in && PalmHand(in->key) != h && now - k.at > 0.2) return PalmKeepEnd(h, false), false;  // something else in it by now
    const Pose p = PoseMul(PartnerHandPose(h), k.rel);
    if (PieceOn("PALMTOLD_OFF")) {
        // the hand is still closed: the game would palm the two again, half a second later, with one of them in the well
        if (went || PalmBusy(h, now)) for (NetItem* x : {n, in}) if (Il2CppObject* q = x && UAlive(x->key) && PT.mTimerSet && PLM.offTimer ? PalmOf(MagOf(x->key)) : nullptr; UAlive(q)) {
            float t = 0.3f;
            void* s[1] = {&t};
            SafeCall(PT.mTimerSet, (char*)q + PLM.offTimer, s, "palming again");
        }
        if (MagMeetOn()) for (auto& g : g_net)  // held still beside your hand, it shoved their gun
            if (GunInTheirHand(g) && Dist2(GetPos(KeyTransform(g.key)), PosOf(p)) < 0.45f * 0.45f) MagMeetWant(*n, KeyVrb(g.key), false, now);
    }
    SetVrbFlagOnly(KeyVrb(n->key), true);
    SetPosRot(KeyTransform(n->key), PosOf(p), {p.qx, p.qy, p.qz, p.qw});
    return true;
}
// Both in your hand at a free well of their gun: only the one at its mouth goes on into it, the other one waits
static void PalmAtWell(int h) {
    if (!MagPalmOn() || g_palmKeep[h].mag) return;
    NetItem *best = nullptr, *other = nullptr, *into = nullptr;
    Il2CppObject *well = nullptr, *part = nullptr;
    int wellNo = 0;
    const char* why = nullptr;
    bool near = false;
    float least = 1e9f;  // both can be near enough: the one straight at the mouth goes in, not the first one looked at
    for (auto& n : g_net) {
        if (!n.mine || !UAlive(n.key) || !MagOf(n.key) || PalmHand(n.key) != h) continue;
        NetItem* mate = PalmMateItem(n);
        if (!mate || !mate->mine) continue;
        Il2CppObject* m = MagOf(n.key);
        const Pose at = GoPose(CallObj0(H.mCompGameObject, m));
        for (auto& g : g_net) {
            if (!GunInTheirHand(g) || Dist2(GetPos(KeyTransform(g.key)), PosOf(at)) > 0.8f * 0.8f) continue;
            int wi = -1;
            for (Il2CppObject* w : WellsOf(g)) {
                wi++;
                if (!MagAtWell(w, at)) continue;
                near = true;
                MagWay way;
                const float off = MagAlong(w, at, &way) ? way.off + way.turn * 0.0005f : 1.f;
                if ((best && !(PieceOn("PALMTOLD_OFF") && off < least)) || !WellTakes(w, m) || WellSeemsFull(g, w) || !MagWellFree(g, w, false, false)) continue;
                if (PalmWellOn()) {
                    if (!g_palmAway[h] && n.id == g_palmOut[h]) continue;  // it just came out of there
                    if (const char* no = WellWhyNot(w, m)) { why = no; continue; }
                }
                best = &n, other = mate, least = off, into = &g, well = w, part = m, wellNo = wi;
            }
        }
    }
    if (!near) g_palmAway[h] = true;
    static double nearAt[2] = {};
    if (!near || best) nearAt[h] = 0;
    else if (!nearAt[h]) nearAt[h] = NowSec();
    else if (NowSec() - nearAt[h] > 1.0) {
        static int logs = 0;
        nearAt[h] = 0;
        if (why && LogMore(logs, 20)) NLOG("two magazines in your hand near their gun's well for a second, both stay in it: %s (121)", why);
    }
    if (!best || (!g_palmAway[h] && !PalmWellOn())) return;
    if (PieceOn("PALMPAIR_OFF") && MagNatOn() && g_magNatBad != into->id) {
        if (Unanswered(*best) || g_magNat[1 - h].gun == into->id || !MagWellFree(*into, well, false, true)) return;
        const uint32_t mag = best->id, to = into->id;
        std::vector<Il2CppObject*> all = MagScripts(best->key);
        int which = 0;
        for (size_t i = 0; i < all.size() && i < 16; i++) if (all[i] == part) which = (int)i;
        const bool in = MagNatPut(h, *best, *into, well, wellNo, part, which, -1, NowSec());
        NetItem *n = NetById(mag), *g = NetById(to);
        static int logs = 0;
        if (in && n && g) {
            const bool two = PalmMateItem(*n) != nullptr;
            NLOG("two magazines in your hand: %s goes into the well of your friend's %s, the other one %s it; your hand %s (121)", NN(*n), NN(*g), two ? "still on" : "ISN'T on", PalmHand(n->key) == h ? "has both" : "LOST them");
        } else if (n && LogMore(logs, 20)) {
            const char* no = PalmWellOn() && UAlive(well) && UAlive(part) ? WellWhyNot(well, part) : nullptr;
            NLOG("two magazines in your hand at their gun's well: it doesn't take %s: %s (121)", NN(*n), no ? no : "the game didn't say why");
        }
        return;
    }
    const uint32_t id = best->id, second = other->id;
    const Pose rel = PoseRel(PartnerHandPose(h), GoPose(KeyGo(other->key))), held = GoPose(CallObj0(H.mCompGameObject, part));
    const uint32_t gun = into->id;
    if (!PalmApart(*best, *other)) return void(g_palmAway[h] = false);
    g_magIn[h] = {}, g_magIn[h].mag = id, g_magIn[h].away = true;
    const bool keep = PieceOn("PALMKEEP_OFF");
    if (keep) g_palmKeep[h].mag = second, g_palmKeep[h].in = id, g_palmKeep[h].rel = rel, g_palmKeep[h].at = NowSec(), g_palmKeep[h].emptyAt = 0;
    if ((best = NetById(id))) NLOG("two magazines in your hand at their gun's well: %s goes in, the other one %s (121)", NN(*best), keep ? "waits beside your hand" : "falls");
    // Into the well in the same moment, from where it was (your hand has it by another grip now, and it would swing over to that first)
    NetItem *n = NetById(id), *g = NetById(gun);
    if (!PalmWellOn() || !n || !g || !MagNatOn() || g_magNatBad == gun || KeyVrb(n->key) != n->key || MagOf(n->key) != part || Unanswered(*n) || g_magNat[1 - h].gun == gun || !MagWellFree(*g, well, false, true)) return;
    const Pose whole = PoseMul(held, MagWhole(part, *n));
    SetPosRot(KeyTransform(n->key), PosOf(whole), {whole.qx, whole.qy, whole.qz, whole.qw});
    if (MagNatPut(h, *n, *g, well, wellNo, part, 0, -1, NowSec())) NLOG("your %s goes into the well of your friend's %s, as it would into yours (121)", NN(*n), NN(*g));
    else {
        const char* no = WellWhyNot(well, part);
        NLOG("...the well didn't take it: %s (121)", no ? no : "your hand has it by a grip it can't go in with");
    }
}
