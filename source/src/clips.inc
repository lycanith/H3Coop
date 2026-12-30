// A stripper clip into the rifle the other one holds
// Left to the game, both games would put it in
typedef void (*ClipTriggerFn)(Il2CppObject*, Il2CppObject*, const MethodInfo*);
static ClipTriggerFn orig_ClipTrigger = nullptr;
static struct {
    Il2CppObject* socketType = nullptr;
    size_t offSocket = 0, offInserted = 0;  // StripperClipSocketTrigger._stripperClipSocket, StripperClip.InsertedSocket
    const MethodInfo *mVrb = nullptr, *mRemove = nullptr, *mInsert = nullptr;  // mInsert may be missing
    bool ok = false;
} CD;
static bool ClipDockOn() {
    static const bool on = !TEST_SWITCH("CLIPDOCK_OFF");
    return on && CD.ok;
}
static Il2CppObject* ClipOf(NetItem& n) {
    bool loader = false;
    Il2CppObject* c = RoundCarrierOf(n, &loader);
    return loader ? nullptr : c;
}
static bool ClipInHand(NetItem& n) { return n.mine && !n.lookalike && UAlive(n.key) && InAHand(KeyVrb(n.key)) && ClipOf(n); }
static NetItem* SocketsGun(Il2CppObject* socket) {
    Il2CppObject* v = UAlive(socket) ? CallObj0(CD.mVrb, socket) : nullptr;
    NetItem* n = UAlive(v) ? NetByKey(v) : nullptr;
    return n || !UAlive(v) ? n : NetByKey(KeyVrb(v));
}
// For a moment it stays out
static struct { uint32_t id = 0; double at = -1e9; } g_clipOuted;
static const double kClipOutFor = 0.8;
static bool ClipStays() { return PieceOn("CLIPSTAY_OFF"); }
static void ClipInAsk(NetItem& gun, NetItem& clip);  // below
static void hk_ClipTrigger(Il2CppObject* self, Il2CppObject* other, const MethodInfo* mi) {
    if (ClipDockOn() && NetOn() && self) {
        NetItem* outed = NowSec() - g_clipOuted.at < kClipOutFor && ClipStays() ? NetById(g_clipOuted.id) : nullptr;
        Il2CppObject* sock = outed && UAlive(outed->key) ? RefAt(self, CD.offSocket) : nullptr;
        if (UAlive(sock) && Dist2(GetPos(KeyTransform(outed->key)), GetPos(CallObj0(H.mCompTransform, sock))) < 0.35f * 0.35f) {
            NLOG("%s was just taken out of your rifle: it doesn't go back in yet (116)", NN(*outed));
            return;
        }
        bool bring = false;
        NetItem* mine = nullptr;
        for (auto& n : g_net) if (n.heldLocal && ClipInHand(n)) bring = true, mine = &n;
        NetItem* gun = bring ? SocketsGun(RefAt(self, CD.offSocket)) : nullptr;
        if (gun && !gun->mine && KeptByPeer(*gun)) {
            NLOG("your clip touches your friend's %s: their game puts it in (116)", NN(*gun));
            ClipInAsk(*gun, *mine);
            return;
        }
    }
    orig_ClipTrigger(self, other, mi);
}
static void ClipGiven(NetItem& n);  // below
// The other one asks for the clip in your hand: it's at the rifle they hold, so it went in there
static bool ClipForTheirGun(NetItem& n) {
    if (!ClipDockOn() || !ClipInHand(n)) return false;
    const Vec3 at = GetPos(KeyTransform(n.key));
    for (auto& g : g_net) {
        if (g.mine || g.lookalike || !UAlive(g.key) || !KeptByPeer(g)) continue;
        if (Dist2(GetPos(KeyTransform(g.key)), at) > 1.5f * 1.5f) continue;
        void* arr = GetComponentsDeep(KeyGo(g.key), CD.socketType);
        for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c; i++) {
            Il2CppObject* s = (Il2CppObject*)ArrayAt(arr, i);
            Il2CppObject* t = UAlive(s) ? CallObj0(H.mCompTransform, s) : nullptr;
            if (!UAlive(t) || Dist2(GetPos(t), at) > 0.35f * 0.35f) continue;  // what's shown of them is a moment old
            LOG("your clip goes into your friend's %s: your hand gives it (116)", NN(g));
            ClipGiven(n);
            return true;
        }
    }
    return false;
}
// The item is a clip itself (not a rifle with one in it): it stays an item of its own while it's in a rifle (ComesAndGoes)
static bool IsClipItem(Il2CppObject* v) {
    static const bool on = !TEST_SWITCH("CLIPSTAYS_OFF");
    if (!on || !ClipDockOn()) return false;
    if (!HL.tried) ResolveHolders();
    Il2CppObject* go = HL.clipOk ? KeyGo(v) : nullptr;
    Il2CppObject* c = UAlive(go) ? GetComponent(go, HL.clipType) : nullptr;
    return UAlive(c) && CarrierIsItem(c, HL.offClipVrb, v);
}
static bool TakeClipOut(Il2CppObject* key) {
    Il2CppObject *c = GetComponent(KeyGo(key), HL.clipType), *s = UAlive(c) ? RefAt(c, CD.offInserted) : nullptr;
    if (UAlive(s)) SafeInvoke(CD.mRemove, s, nullptr, "a clip out of a rifle");
    return KeyVrb(key) == key;
}
// the rifle became yours with a clip in it
static bool PutClipIn(Il2CppObject* gun, Il2CppObject* key) {
    void* arr = CD.mInsert && UAlive(KeyGo(gun)) ? GetComponentsDeep(KeyGo(gun), CD.socketType) : nullptr;
    for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c; i++) {
        float pos = 1;
        void* a[2] = {GetComponent(KeyGo(key), HL.clipType), &pos};
        if (BoxedTrue(SafeInvoke(CD.mInsert, (Il2CppObject*)ArrayAt(arr, i), a, "a clip into a rifle"))) return true;
    }
    return false;
}
// It stops being yours: out of your rifle first, so that the rifle stays in your hand
static void ClipOut(NetItem& n) {
    if (!ClipDockOn() || !n.mine || n.lookalike || !UAlive(n.key)) return;
    Il2CppObject* c = ClipOf(n);
    Il2CppObject* s = c ? RefAt(c, CD.offInserted) : nullptr;
    if (!UAlive(s)) return;
    SafeInvoke(CD.mRemove, s, nullptr, "a clip out of a rifle");
    LOG("the clip in your rifle is your friend's after all: it's out, the rifle stays yours (116)");
}
static void ResolveClipPush();  // below
static void InstallClipNat(Il2CppClass* S1, Il2CppClass* Hs, Il2CppClass* G);  // clipnat.inc
static void InstallClear();  // clearall.inc
static void InstallClips() {
    Il2CppClass *T = FindClass("Footlong", "StripperClipSocketTrigger"), *S1 = FindClass("Footlong", "StripperClipSocket"), *C = FindClass("Footlong", "StripperClip");
    const MethodInfo* enter = T ? FindMethod(T, "OnTriggerEnter", 1) : nullptr;
    if (S1 && C && enter && MethodPtr(enter)) {
        CD.socketType = TypeObj(S1);
        CD.offSocket = FieldOff(T, "_stripperClipSocket"), CD.offInserted = FieldOff(C, "InsertedSocket");
        CD.mVrb = FindMethod(S1, "get_VirtualRigidbody", 0), CD.mRemove = FindMethod(S1, "RemoveClip", 0);
        CD.mInsert = FindMethod(S1, "TryInsertClip", 2);
        CD.ok = CD.socketType && CD.offSocket && CD.offInserted && CD.mVrb && CD.mRemove;
        if (CD.ok) SwapMethodPtr(enter, (void*)hk_ClipTrigger, (void**)&orig_ClipTrigger);
    }
    LOG("a clip into your friend's rifle: %s", !CD.ok ? "missing" : ClipDockOn() ? "handed over" : "switched off");
    ResolveClipPush();
}

// ==== the friend pushes the rounds down ====
static struct {
    bool ok = false;
    size_t offPos = 0, offVel = 0, offHand = 0, offDir = 0;  // StripperClipSocket
    size_t offGrip = 0, offShown = 0;                        // StripperClip
    const MethodInfo *mLoad = nullptr, *mMag = nullptr;
    // into the hand; may be missing
    const MethodInfo *mInter = nullptr, *mRoot = nullptr, *mGrab = nullptr;
    // the pushing hand; may be missing
    size_t offPushGp = 0, offTilt = 0, offOwnPose = 0, offAnimGp = 0, offPose = 0;  // StripperClip, StripperClipSocket, RoundInsertAnimator, GrabPoint
    const MethodInfo* mPose = nullptr;
    size_t offUpside = 0, offSlide = 0;  // StripperClip.InsertedUpsideDown, _loadInsertTime
    const MethodInfo* mRemove = nullptr;  // StripperClip.RemoveRound(int)
} CP;
enum { CLIP_PUSH = 1, CLIP_OUT = 2 };
enum { CW_BAD = PW_PIECE, CW_NOTIN, CW_YOURHAND, CW_EMPTY, CW_FULL, CW_STUCK };
static double LeadWait();  // partstate.inc: how long their game may take to answer
static const float kClipStep = 0.02f, kClipPull = 0.05f, kClipPullFull = 0.09f;
static const double kClipFeed = 3.0;                      // s: a round that hasn't gone in by then doesn't any more
static const uint8_t kClipWhat = 6;

static void ResolveClipPush() {
    Il2CppClass *S1 = FindClass("Footlong", "StripperClipSocket"), *C = FindClass("Footlong", "StripperClip"),
                *Hs = S1 ? NestedIn("Footlong", "StripperClipSocket", "ClipHoldingState") : nullptr;
    if (S1 && C && Hs) {
        const size_t hold = FieldOff(S1, "_clipHoldingState"), hand = FieldOff(Hs, "Hand");
        CP.offPos = FieldOff(S1, "_clipPosNrm"), CP.offVel = FieldOff(S1, "_clipVelNrm"), CP.offDir = FieldOff(S1, "_insertMovementDir");
        CP.offHand = hold && hand >= 0x10 ? hold + hand - 0x10 : 0;  // a struct's fields count from its boxed form
        CP.offGrip = FieldOff(C, "_mainGrabPoint"), CP.offShown = FieldOff(C, "_roundDisplays");
        CP.mLoad = FindMethod(S1, "TryLoadRoundIntoMagazine", 0), CP.mMag = FindMethod(S1, "get_CurrentMagazine", 0);
        CP.ok = CD.ok && CP.offPos && CP.offVel && CP.offHand && CP.offDir && CP.mLoad && CP.mMag;
    }
    Il2CppClass *A = FindClass("Footlong", "RoundInsertAnimator"), *G = FindClass("Footlong", "GrabPoint");
    if (C && S1 && A && G) {
        CP.offPushGp = FieldOff(C, "_loadInsertGrabPoint"), CP.offTilt = FieldOff(C, "_loadHandRotateWithRound"), CP.mPose = FindMethod(C, "SetLoadInsertPoseOverride", 1);
        CP.offOwnPose = FieldOff(S1, "_useMagazineInsertionPose"), CP.offAnimGp = FieldOff(A, "grabPoint"), CP.offPose = FieldOff(G, "mainPose");
    }
    if (C) CP.offUpside = FieldOff(C, "InsertedUpsideDown"), CP.mRemove = FindMethod(C, "RemoveRound", 1), CP.offSlide = FieldOff(C, "_loadInsertTime");
    if (C) CP.mInter = FindMethod(C, "get_interactable", 0);
    if (Il2CppClass* I = FindClass("Footlong", "Interactable")) CP.mRoot = FindMethod(I, "get_Root", 0);
    if (Il2CppClass* IH = FindClass("Footlong", "InteractionHand")) CP.mGrab = FindMethod(IH, "ForceGrab", 3);
    InstallClipNat(S1, Hs, G);
    InstallClear();
    LOG("pushing the rounds of a clip into your friend's rifle: %s (120)", !CP.ok ? "missing" : PieceOn("CLIPPUSH_OFF") ? "available" : "switched off");
}
static bool ClipLists(Il2CppObject* shown, Il2CppObject* go);
static bool ClipPushOn() {
    if (!CP.ok || !ClipDockOn()) return false;
    if (!HL.tried) ResolveHolders();
    return HL.offClipHolder && LD.offMagSlide && LD.offSlidePlaying;
}
static bool ClipHandOn() { return CP.mInter && CP.offGrip && CP.mRoot && CP.mGrab && PieceOn("CLIPHAND_OFF"); }
static int ClipRounds(Il2CppObject* clip) { return (int)ReadHolder(RefAt(clip, HL.offClipHolder)).size(); }
static Vec3 ClipWayOut(Il2CppObject* socket) {  // the way a clip comes out of it, in the world
    const Pose p = ReadPose(CallObj0(H.mCompTransform, socket));
    return QRot({p.qx, p.qy, p.qz, p.qw}, *(Vec3*)((char*)socket + CP.offDir));
}

// ==== whose hand it is ====

static struct { float from = 0; bool out = false, carriedOn = false; uint32_t no = 0; bool pushing = false; } g_clipHand[2];  // from: how far down it was at the last round
static struct { uint32_t clip = 0; int hand = -1; double at = -1e9; } g_clipGiven;
static bool ClipSitsIn(const NetItem& n, const NetItem& gun) { return !n.mine && !n.lookalike && UAlive(n.key) && n.kind == NK_ITEM && n.parent == gun.id; }
// The round furthest out (its look)
static Il2CppObject* ClipTopRound(Il2CppObject* clip, const Vec3& out, Vec3* at) {
    Il2CppObject *shown = RefAt(clip, CP.offShown), *best = nullptr;
    const int left = ClipRounds(clip), k = shown ? (int)il2cpp_array_length(shown) : 0;
    for (int i : {0, left - 1}) {
        Il2CppObject* go = i >= 0 && i < left && i < k ? DisplayGo0((Il2CppObject*)ArrayAt(shown, i)) : nullptr;
        if (!go) continue;
        const Vec3 p = GetPos(CallObj0(U.mGoGetTransform, go));
        if (!best || VDot(out, VAdd(p, *at, -1.f)) > 0) *at = p, best = go;
    }
    return best;
}
static bool ClipPoseOn() {
    return CP.offPushGp && PieceOn("CLIPPOSE_OFF");
}
// Your hand goes from the clip onto its top round, thumb down, or back
static void ClipPushPose(NetItem& gun, PartHold& p, int hand, Il2CppObject* clip, Il2CppObject* socket, bool on) {
    auto& me = g_clipHand[hand];
    Il2CppObject* gp = ClipPoseOn() ? RefAt(clip, CP.offPushGp) : nullptr;
    if (!UAlive(gp)) return;
    Vec3 at = {};
    Il2CppObject* round = on ? ClipTopRound(clip, ClipWayOut(socket), &at) : nullptr;
    if (round) {
        Pose w = ReadPose(CallObj0(H.mCompTransform, socket));
        if (CP.offTilt && *(bool*)((char*)clip + CP.offTilt)) w = GoPose(round);
        SetPosRot(CallObj0(H.mCompTransform, gp), at, {w.qx, w.qy, w.qz, w.qw});
    }
    if (me.pushing == (round != nullptr)) return;
    me.pushing = round != nullptr;
    if (round && CP.mPose && CP.offOwnPose && *(bool*)((char*)socket + CP.offOwnPose)) {
        Il2CppObject *mag = CallObj0(CP.mMag, socket), *an = UAlive(mag) ? RefAt(mag, LD.offMagSlide) : nullptr, *agp = an ? RefAt(an, CP.offAnimGp) : nullptr;
        void* a[1] = {UAlive(agp) ? RefAt(agp, CP.offPose) : nullptr};
        if (a[0]) SafeInvoke(CP.mPose, clip, a, "the pushing hand");
    }
    Il2CppObject *to = round ? gp : RefAt(clip, CP.offGrip), *was = p.gp ? il2cpp_gchandle_get_target(p.gp) : nullptr;
    PartnerPose(g_netPlayer ? HandOf(g_netPlayer, hand) : nullptr, UAlive(to) ? to : nullptr, was);
    FreeHandle(p.gp);
    if (UAlive(to)) p.gp = il2cpp_gchandle_new(to, false);
    if (round) NLOG("your thumb is on the top round of the clip in your friend's %s: 2 cm down is one more in (116)", NN(gun));
}
static bool ClipReach(NetItem& gun, Vec3, PartSpot& s) {
    if (!ClipPushOn() || !UAlive(gun.key)) return false;
    for (auto& n : g_net) {
        Il2CppObject* c = ClipSitsIn(n, gun) ? ClipOf(n) : nullptr;
        if (!c) continue;
        void* arr = GetComponentsDeep(KeyGo(gun.key), CD.socketType);
        Il2CppObject* socket = arr && il2cpp_array_length(arr) ? (Il2CppObject*)ArrayAt(arr, 0) : nullptr;
        if (!UAlive(socket)) return false;
        // the round furthest out; an empty clip: the clip itself
        const Vec3 out = ClipWayOut(socket);
        s.where = GetPos(CallObj0(H.mCompTransform, c));
        ClipTopRound(c, out, &s.where);
        s.part = socket, s.at = CallObj0(H.mCompTransform, socket);  // the clip's copy may be made anew meanwhile
        s.gp = RefAt(c, CP.offGrip), s.which = n.id;
        return true;
    }
    return false;
}
// What your hand pushes in is gone from the clip you see at once
static struct { uint32_t id = 0; int gone = 0; size_t told = 0; double at = -1e9; } g_clipAhead;
static NetItem::RoundList ClipShown(NetItem& n, const NetItem::RoundList& told) {
    auto& a = g_clipAhead;
    if (!a.id || a.id != n.id) return told;
    if (told.size() < a.told) a.gone -= (int)(a.told - told.size()), a.at = NowSec();
    a.told = told.size();
    if (a.gone <= 0) return a.id = 0, told;
    NetItem::RoundList l = told;
    Il2CppObject* c = ClipOf(n);
    const bool last = c && CP.offUpside && *(bool*)((char*)c + CP.offUpside);  // TryLoadRoundIntoMagazine: the first one, of a clip put in upside down the last
    for (int i = 0; i < a.gone && !l.empty(); i++) l.erase(last ? l.end() - 1 : l.begin());
    return l;
}
static void ClipAheadOver(const char* why) {  // what they've told is shown again
    NetItem* n = g_clipAhead.id ? NetById(g_clipAhead.id) : nullptr;
    const int gone = g_clipAhead.gone;
    g_clipAhead.id = 0;
    if (!n || n->mine) return;
    ApplyCarrier(*n);
    if (NetItem* g = NetById(n->parent)) if (!g->mine && !g->rounds.empty()) ApplyRounds(*g);  // and out of the rifle's magazine
    if (why) NLOG("%d round(s) you pushed into your friend's rifle are back in the clip: %s (116)", gone, why);
}
// 0.65 On your own rifle the clip's rounds are solid
static bool ClipSolid() { return PieceOn("CLIPSOLID_OFF"); }
static void ClipAheadBy(NetItem& n, Il2CppObject* clip, int more) {
    if (!PieceOn("CLIPAHEAD_OFF") || n.mine) return;
    if (n.carried.size() != 1) n.carried.assign(1, ReadHolder(RefAt(clip, HL.offClipHolder)));
    auto& a = g_clipAhead;
    if (a.id != n.id) ClipAheadOver(nullptr), a.id = n.id, a.gone = 0, a.told = n.carried[0].size();
    a.gone += more, a.at = NowSec();
    if (ClipSolid() && CP.mRemove)  // by the game's own: the rest slides after it, and their shape gets shorter
        for (int i = 0, c = ClipRounds(clip); i < more && c > 0; i++, c--) {
            int at = CP.offUpside && *(bool*)((char*)clip + CP.offUpside) ? c - 1 : 0;
            void* v[1] = {&at};
            SafeInvoke(CP.mRemove, clip, v, "a round your hand pushes out of a clip");
        }
    ApplyCarrier(n);
}
static uint32_t ClipAsk(NetItem& gun, uint32_t clip, uint8_t what, int rounds) {
    Wr w;
    w.u8(what), w.u32(clip), w.u8((uint8_t)rounds);
    return PartnerAsk(kClipWhat, gun, w.s);
}
struct ClipPalm { uint32_t gun = 0, clip = 0; bool above = false; double at = -1e9, seen = -1e9; int in = 0; double since = 0; bool said = false; };
static ClipPalm g_clipPalm[2];
#include "clipnat.inc"
// On your own rifle nothing is pushed without B or Y
static bool ClipWantsButton() { return MG.inputType && MG.mButton && PieceOn("CLIPBTN_OFF"); }
static void ClipHeld(NetItem& gun, PartHold& p, int hand, double) {
    auto& me = g_clipHand[hand];
    if (!p.user) p.user = 1, me.from = 0, me.out = false, me.carriedOn = false, me.no = 0, me.pushing = false;
    NetItem* n = NetById(p.which);
    Il2CppObject *c = n && ClipSitsIn(*n, gun) ? ClipOf(*n) : nullptr, *socket = PartOf(p);
    Vec3 to, from;
    if (me.no && UAlive(socket)) return;  // it comes out: the answer puts it into the hand
    if (!c || !UAlive(socket)) return PartnerLetGo(hand);  // it's out
    if (ClipNatSocket(*n) == socket) {  // the game slides it, pushes and has the fingers: only what it did is looked at
        const bool pushing = ClipNatPushing(socket);
        if (pushing != me.pushing) {
            me.pushing = pushing;
            Il2CppObject* gp = RefAt(c, pushing ? CP.offPushGp : CP.offGrip);
            FreeHandle(p.gp);
            if (UAlive(gp)) p.gp = il2cpp_gchandle_new(gp, false);
            NLOG("your hand on the clip in your friend's %s %s (116)", NN(gun), pushing ? "has the button down: it pushes rounds, by the game's own code" : "doesn't push any more");
        }
        if (!ClipNatUp(socket)) me.out = false;
        else if (!me.out) {
            me.out = true;
            const uint32_t no = ClipAsk(gun, p.which, CLIP_OUT, 0);
            if (ClipHandOn()) me.no = no;
        }
        return;
    }
    if (!PartnerPull(p, hand, &to, &from)) return;
    const float down = -VDot(ClipWayOut(socket), VAdd(to, from, -1.f));
    const int left = ClipRounds(c);
    const bool button = ClipPoseOn() && left && HandButton(hand, 1, NowSec());
    if (button && !me.pushing) me.from = down;  // counted from where the button went down, as the game does
    if (down < me.from) me.from = down;  // up again, for the next push
    ClipPushPose(gun, p, hand, c, socket, left && (button || (!ClipWantsButton() && (me.pushing ? down > me.from : down > me.from + 0.008f))));
    if (down < -(left && ClipStays() ? kClipPullFull : kClipPull) && !me.out && !button && (!me.carriedOn || !left)) {
        me.out = true;
        const uint32_t no = ClipAsk(gun, p.which, CLIP_OUT, 0);
        if (ClipHandOn()) me.no = no;
        return;
    }
    const int more = (int)((down - me.from) / kClipStep + 1e-3f);
    if (more < 1 || (ClipWantsButton() && !button)) return;
    me.from += more * kClipStep;
    const int in = more < left ? more : left;
    if (left) ClipAsk(gun, p.which, CLIP_PUSH, in), ClipAheadBy(*n, c, in);
}
static bool ClipHoverOn();  // below
static void ClipDoAnswer(uint32_t no, uint32_t, int result, uint8_t, Rd& in) {
    int h = -1;
    for (int i = 0; i < 2 && no; i++) if (g_clipHand[i].no == no) h = i;
    if (h < 0) return void(result == PA_NO && g_clipAhead.id ? ClipAheadOver("their game says no") : (void)0);  // a push
    g_clipHand[h].no = 0;
    if (result == PA_NO) return;
    const int has = in.u8();  // how many are in it, as their game has it; 0 from 0.56 too
    const uint32_t id = in.u32(), epoch = in.u32();
    NetItem* n = NetById(id);
    if (in.bad || !n) return;
    if (!PartnerHolding(h) || g_partHold[h].which != id || g_partnerParts[g_partHold[h].entry].kind != PH_CLIP) {
        NLOG("%s is out of your friend's rifle; your hand had let go, so it falls (120)", NN(*n));
        return;
    }
    PartnerLetGo(h);
    Il2CppObject *ih = HandOf(g_netPlayer, h), *c = !n->mine && !n->lookalike && UAlive(n->key) ? ClipOf(*n) : nullptr;
    if (!c || !UAlive(ih) || n->kind == NK_LEFT || n->kind == NK_RIGHT || UAlive(RefAt(ih, IT.offHoldInteractable))) return;  // they caught it
    if (Il2CppObject* s = RefAt(c, CD.offInserted)) if (UAlive(s)) SafeInvoke(CD.mRemove, s, nullptr, "a clip out of the copy of a rifle");
    if (HostOf(*n)) DetachBody(n->key);  // or the hand would have the rifle
    if (NetItem* g = NetById(n->parent)) if (!g->mine && UAlive(g->key)) HeldSwap(*g);
    if (epoch > n->epoch) n->epoch = epoch;
    if (g_clipAhead.id == id) ClipAheadOver(nullptr);
    if (ClipHoverOn()) g_clipOuted.id = id, g_clipOuted.at = NowSec();  // pulled out by you: it doesn't go straight back in, as in the game
    if (has && ClipRounds(c) > has) {  // the last ones that went in weren't told yet
        NetItem::RoundList l = ReadHolder(RefAt(c, HL.offClipHolder));
        while ((int)l.size() > has) l.erase(l.begin());
        WriteHolder(RefAt(c, HL.offClipHolder), l);
    }
    MakeMine(id);
    n = NetById(id);
    c = n && UAlive(n->key) ? ClipOf(*n) : nullptr;
    Il2CppObject *in1 = c ? SafeInvoke(CP.mInter, c, nullptr, "looking at a clip") : nullptr, *root = UAlive(in1) ? SafeInvoke(CP.mRoot, in1, nullptr, "looking at a clip") : nullptr, *gp = c ? RefAt(c, CP.offGrip) : nullptr;
    if (!UAlive(root)) return;
    int input = 0;  // InteractionHand.GrabInput.Generic
    void* a[3] = {root, UAlive(gp) ? gp : nullptr, &input};
    SafeInvoke(CP.mGrab, ih, a, "a clip into your hand");
    NLOG("%s of your friend's rifle is in your hand, with %d round(s): yours now (120)", NN(*n), ClipRounds(c));
}
static const int kClipPart = PartnerAddPart({PH_CLIP, "clip", "CLIPPUSH_OFF", ClipReach, nullptr, ClipHeld, nullptr});

// Your hand gives the clip to the rifle (ClipForTheirGun): as long as it stays closed it's on the clip from there on
static void ClipGiven(NetItem& n) {
    for (int h = 0; h < 2; h++)
        if (g_held[h].vrb == n.key) g_clipGiven = {n.id, h, NowSec()};
}
static void ClipCarryOn(double now) {
    if (g_clipGiven.hand < 0) return;
    const int h = g_clipGiven.hand;
    NetItem* n = NetById(g_clipGiven.clip);
    Il2CppObject *ih = g_netPlayer ? HandOf(g_netPlayer, h) : nullptr, *hover = UAlive(ih) ? RefAt(ih, PT.offHover) : nullptr;
    if (now - g_clipGiven.at > 1.5 || !n || !PartnerOn() || !PT.ok || !PieceOn("CLIPPUSH_OFF") || !UAlive(hover) || PartnerHolding(h) || g_workHand[h].id ||
        !BoxedBool(SafeInvoke(PT.mGrip, ih, nullptr, "reading the grip"))) {
        g_clipGiven.hand = -1;
        return;
    }
    if (UAlive(RefAt(ih, IT.offHoldInteractable))) return;  // not out of it yet
    NetItem* gun = !n->mine && n->kind == NK_ITEM ? NetById(n->parent) : nullptr;
    PartSpot s;
    if (!gun || !GunInTheirHand(*gun) || !ClipReach(*gun, GetPos(hover), s) || s.which != n->id) return;  // not told yet
    g_clipGiven.hand = -1;
    if (Dist2(s.where, GetPos(hover)) > 0.2f * 0.2f) return;
    BeginHold(h, kClipPart, *gun, s, false, false, now);
    g_partHold[h].user = 1;
    g_clipHand[h] = {0, false, true, 0, false};
}

// ==== the open palm (0.59: "mosin still broken when loading with palm") ====
static bool PushPalm(int hand, Vec3* wants, Vec3* is);  // palmpush.inc
static const float kPalmThick = 0.025f, kPalmDips = 0.010f;
static uint32_t ClipPalmGun(int h) { return NowSec() - g_clipPalm[h].seen < 0.15 ? g_clipPalm[h].gun : 0; }
static bool PalmBox(int h, Pose* box, Vec3* half) {
    if (!PieceOn("PALMBOX_OFF") || !HB.ok || HB.noHands || !UAlive(g_handBody[h].rb)) return false;  // HB.rel is measured then
    Il2CppObject *ih = HandOf(g_netPlayer, h), *hc = UAlive(ih) ? RefAt(ih, NU.offHandCol) : nullptr, *palm = UAlive(hc) ? RefAt(hc, HB.offPalm) : nullptr;
    if (!UAlive(palm)) return false;
    const Vec3 size = RbVec(HB.mSize, palm), sc = RbVec(HB.mScale, CallObj0(H.mCompTransform, palm));
    *half = {fabsf(size.x * sc.x) / 2, fabsf(size.y * sc.y) / 2, fabsf(size.z * sc.z) / 2};
    *box = PoseMul(ReadHandPose(g_netPlayer, h, h ? U.mPlayerRight : U.mPlayerLeft), HB.rel[h]);
    return SanePose(box) && VLen(*half) > 0.01f && VLen(*half) < 0.3f;
}
// How high over the round (along `out`) the underside of that box is, straight above it or up to 3.5 cm beside
static bool PalmUnder(const Pose& box, const Vec3& half, const Vec3& top, const Vec3& out, float* under) {
    for (float k = -0.08f; k < 0.15f; k += 0.003f) {
        const Vec3 at = VAdd(top, out, k);
        const Pose in = PoseRel(box, {at.x, at.y, at.z, 0, 0, 0, 1});
        const Vec3 l = {in.px, in.py, in.pz}, n = {fmaxf(-half.x, fminf(half.x, l.x)), fmaxf(-half.y, fminf(half.y, l.y)), fmaxf(-half.z, fminf(half.z, l.z))};
        const Vec3 d = QRot({box.qx, box.qy, box.qz, box.qw}, VAdd(n, l, -1.f));
        const float along = VDot(d, out);
        if (fabsf(along) <= 0.004f && VLen(VAdd(d, out, -along)) <= 0.035f) return *under = k, true;
    }
    return false;
}
static bool PalmPresses(ClipPalm& me, bool over, float under, float middle, float deep = 0.004f) {  // does it push one in now?
    if (!over) return me.above = me.above && middle > 0, false;
    if (under > 0.010f) me.above = true;
    return me.above && under < deep;
}
static void ClipPalms(double now) {
    static const bool off = TEST_SWITCH("CLIPPALM_OFF");
    if (off || !ClipPushOn() || !PT.ok || !PartnerOn() || !PeerLive()) return;
    for (auto& n : g_net) {
        NetItem* gun = !n.mine && n.kind == NK_ITEM && UAlive(n.key) ? NetById(n.parent) : nullptr;
        if (!gun || !GunInTheirHand(*gun) || !ClipOf(n)) continue;
        for (int h = 0; h < 2; h++) {
            auto& me = g_clipPalm[h];
            Il2CppObject *c = ClipOf(n), *ih = g_netPlayer ? HandOf(g_netPlayer, h) : nullptr;
            Vec3 palm;
            PartSpot s;
            if (!c || !ClipRounds(c) || PartnerHolding(h) || g_workHand[h].id || !UAlive(ih) || UAlive(RefAt(ih, IT.offHoldInteractable)) || BoxedBool(SafeInvoke(PT.mGrip, ih, nullptr, "reading the grip")) ||
                !PushPalm(h, &palm, nullptr) || Dist2(palm, GetPos(KeyTransform(n.key))) > 0.35f * 0.35f || !ClipReach(*gun, palm, s) || s.which != n.id) continue;
            Pose box;
            Vec3 half;
            const Vec3 out = ClipWayOut(s.part);
            const bool boxed = PalmBox(h, &box, &half);
            const Vec3 d = VAdd(boxed ? Vec3{box.px, box.py, box.pz} : palm, s.where, -1.f);
            const float up = VDot(d, out), side = VLen(VAdd(d, out, -up));
            if (side > (boxed ? 0.16f : 0.12f) || up > 0.2f || up < -0.1f) continue;
            if (me.clip != n.id || now - me.seen > 0.3) {
                if (me.in) NLOG("your palm pushed %d round(s) into your friend's %s (116)", me.in, NN(*gun));
                me = {};
            }
            if (!me.since) me.since = now;
            me.gun = gun->id, me.clip = n.id, me.seen = now;
            if (ClipNatSocket(n)) continue;  // your palm's body on the clip's: the game pushes, ClipNatWatch counts
            float under = 1;
            const bool over = boxed && PalmUnder(box, half, s.where, out, &under);
            if (boxed && !me.said && !me.in && now - me.since > 1.0) {
                static int logs = 0;
                me.said = true;
                if (LogMore(logs, 20)) NLOG("your open palm is at the clip in your friend's %s for a second and pushed nothing: %.0f mm beside the round, %.0f over it, its underside %.0f; from above: %s (116)", NN(*gun), side * 1000, up * 1000, over ? under * 1000 : 999.f, me.above ? "yes" : "no");
            }
            bool goes;
            if (boxed) goes = PalmPresses(me, over, under, up, ClipSolid() ? -0.004f : 0.004f);  // it lies on them: only a hand that wants deeper pushes
            else {
                if (side > 0.06f) me.above = false;
                else if (up > kPalmThick) me.above = true;
                goes = me.above && up <= kPalmThick - kPalmDips;
            }
            const float slide = ClipSolid() ? fminf(0.3f, fmaxf(0.1f, CP.offSlide ? *(float*)((char*)c + CP.offSlide) : 0.1f)) : 0.05f;
            if (!goes || now - me.at < slide) continue;
            me.at = now, me.in++;
            ClipAsk(*gun, n.id, CLIP_PUSH, 1), ClipAheadBy(n, c, 1);
        }
    }
    for (auto& me : g_clipPalm)
        if (me.in && now - me.seen > 0.3) {
            NetItem* g = NetById(me.gun);
            NLOG("your palm pushed %d round(s) into your friend's %s (116)", me.in, g ? NN(*g) : "rifle");
            me = {};
        }
}
static bool ClipMeets(NetItem& n, double now) {  // NudgeKids: this one would have gone through everything
    if (n.mine || n.lookalike || n.kind != NK_ITEM || !UAlive(n.key) || !ClipSolid() || !MagMeetOn()) return false;
    bool at = false;
    for (auto& me : g_clipPalm) at |= me.clip == n.id && me.above && now - me.seen < 0.15;
    NetItem* gun = at && ClipOf(n) ? NetById(n.parent) : nullptr;
    if (!gun || !UAlive(gun->key)) return false;
    MagMeetWant(n, KeyVrb(gun->key), true, now);
    for (int h = 0; h < 2; h++) if (UAlive(g_held[h].vrb)) MagMeetWant(n, KeyVrb(g_held[h].vrb), false, now);
    static int logs = 0;
    if (n.passBy && LogMore(logs, 20)) NLOG("your palm is over the rounds in your friend's %s: they are solid to it (116)", NN(*gun));
    return true;
}
// What of a clip's rounds is drawn is decided by what's in it, not by what's told of its parts
static bool ClipRoundPart(NetItem& n, Il2CppObject* go) {
    if (!CP.offShown || !ClipDockOn() || !PieceOn("CLIPSEEN_OFF")) return false;
    Il2CppObject *c = ClipOf(n), *shown = c ? RefAt(c, CP.offShown) : nullptr;
    return shown && ClipLists(shown, go);
}

// ==== whose rifle it is ====

struct ClipFeed { uint32_t gun, clip; int left; double at; };
static std::vector<ClipFeed> g_clipFeeds;
enum { FEED_IN, FEED_WAITS, FEED_NO };
static Il2CppObject* ClipSocketOf(NetItem* gun, NetItem* clip, Il2CppObject** script) {  // null: that clip isn't in that rifle of yours
    if (!gun || !clip || !gun->mine || !clip->mine || !UAlive(gun->key) || clip->lookalike || !UAlive(clip->key)) return nullptr;
    *script = ClipOf(*clip);
    Il2CppObject* s = *script ? RefAt(*script, CD.offInserted) : nullptr;
    return UAlive(s) && SocketsGun(s) == gun ? s : nullptr;
}
static bool YourHandOnClip(Il2CppObject* socket) { return UAlive(RefAt(socket, CP.offHand)); }
static int FeedOne(NetItem& gun, NetItem& clip, Il2CppObject* socket, Il2CppObject* script) {
    Il2CppObject* mag = CallObj0(CP.mMag, socket);
    if (!UAlive(mag)) return FEED_NO;
    Il2CppObject* slide = RefAt(mag, LD.offMagSlide);
    if (slide && *(bool*)((char*)slide + LD.offSlidePlaying)) return FEED_WAITS;
    const int before = ClipRounds(script);
    if (before < 1) return FEED_NO;
    SafeInvoke(CP.mLoad, socket, nullptr, "a round from the clip into the magazine");
    const int left = ClipRounds(script);
    if (left >= before) return FEED_NO;
    clip.lastRoundsLook = gun.lastRoundsLook = -1e9;  // both are told at once
    NLOG("your friend pushed a round from the clip into your %s: %d left in the clip (120)", NN(gun), left);
    return FEED_IN;
}
static bool ClipDo(NetItem& gun, Rd& in, int, Wr& out, uint8_t& why) {
    const uint8_t what = in.u8();
    const uint32_t id = in.u32();
    const int n = in.u8();
    why = CW_BAD;
    if (in.bad || !ClipPushOn() || (what != CLIP_PUSH && what != CLIP_OUT) || (what == CLIP_PUSH && !n)) return false;
    NetItem* clip = NetById(id);
    Il2CppObject *script = nullptr, *socket = ClipSocketOf(&gun, clip, &script);
    if (!socket) return why = CW_NOTIN, false;
    if (YourHandOnClip(socket)) return why = CW_YOURHAND, false;
    size_t f = 0;
    while (f < g_clipFeeds.size() && g_clipFeeds[f].clip != id) f++;
    if (what == CLIP_OUT) {
        if (f < g_clipFeeds.size()) g_clipFeeds.erase(g_clipFeeds.begin() + (long)f);
        SafeInvoke(CD.mRemove, socket, nullptr, "your friend takes the clip out");
        if (UAlive(RefAt(script, CD.offInserted))) return why = CW_STUCK, false;
        g_clipOuted.id = clip->id, g_clipOuted.at = NowSec();
        out.u8((uint8_t)ClipRounds(script)), out.u32(clip->id), out.u32(clip->epoch);
        return true;
    }
    const int left = ClipRounds(script);
    if (!left) return why = CW_EMPTY, false;
    float& pos = *(float*)((char*)socket + CP.offPos);
    if (pos < 1) pos = 1, *(float*)((char*)socket + CP.offVel) = 0;  // pushed all the way down first, as by a hand
    ClipFeed d = f < g_clipFeeds.size() ? g_clipFeeds[f] : ClipFeed{gun.id, id, 0, 0};
    const int had = d.left;
    d.left = had + n < left ? had + n : left;
    d.at = NowSec();
    const int took = d.left - had;
    if (f == g_clipFeeds.size()) {
        const int r = FeedOne(gun, *clip, socket, script);
        if (r == FEED_NO) return why = CW_FULL, false;
        d.left -= r == FEED_IN;
        if (d.left) g_clipFeeds.push_back(d);
    } else g_clipFeeds[f] = d;
    out.u8((uint8_t)(took > 0 ? took : 0));
    return true;
}
static const int kClipDo = PartnerAddWhat({kClipWhat, "a clip's rounds", "CLIPPUSH_OFF", ClipDo, ClipDoAnswer});

// Their clip touched the rifle ten times in 5 s before it went in
enum { kClipInWhat = 21 };
// 0.68: 6 of 21 were refused, up to twice in a row, though the clip was at the rifle
static struct { uint32_t gun = 0, clip = 0; float far = 0; double at = -1e9, asked = -1e9; } g_clipHover;
static bool ClipHoverOn() { return PieceOn("CLIPHOVER_OFF"); }
static void ClipInAsk(NetItem& gun, NetItem& clip) {
    const double now = NowSec();
    const float far = sqrtf(Dist2(GetPos(KeyTransform(gun.key)), GetPos(KeyTransform(clip.key))));
    if (g_clipHover.gun != gun.id || g_clipHover.clip != clip.id || now - g_clipHover.at > 10) g_clipHover.gun = gun.id, g_clipHover.clip = clip.id, g_clipHover.far = far, g_clipHover.at = now;
    if (now - g_clipHover.asked < 0.3) return;
    g_clipHover.asked = now;
    Wr w;
    w.u32(clip.id);
    if (ClipHoverOn()) w.pose(PoseRel(GoPose(KeyGo(gun.key)), GoPose(KeyGo(clip.key))));
    PartnerAsk(kClipInWhat, gun, w.s);
}
static void ClipHovers(double now) {
    if (!g_clipHover.clip) return;
    NetItem *gun = NetById(g_clipHover.gun), *clip = NetById(g_clipHover.clip);
    const bool there = ClipHoverOn() && gun && clip && !gun->mine && UAlive(gun->key) && KeptByPeer(*gun) && ClipInHand(*clip) && now - g_clipHover.at < 10 && now - g_clipOuted.at > kClipOutFor &&
                       fabsf(sqrtf(Dist2(GetPos(KeyTransform(gun->key)), GetPos(KeyTransform(clip->key)))) - g_clipHover.far) < 0.03f;
    if (!there) return void(g_clipHover.clip = 0);
    if (now - g_clipHover.asked > 0.35) ClipInAsk(*gun, *clip);
}
static bool ClipInDo(NetItem& gun, Rd& in, int, Wr&, uint8_t& why) {
    const uint32_t id = in.u32();
    NetItem* clip = NetById(id);
    why = CW_BAD;
    if (in.bad || !ClipDockOn() || !clip || clip->lookalike || !UAlive(clip->key)) return false;
    Il2CppObject* c = ClipOf(*clip);
    if (!c) return false;
    if (UAlive(RefAt(c, CD.offInserted))) return true;  // its own touch was quicker
    if (Dist2(GetPos(KeyTransform(clip->key)), GetPos(KeyTransform(gun.key))) > 1.5f * 1.5f || clip->mine) return false;
    const bool told = in.o < in.s.size() && ClipHoverOn();
    const Pose rel = told ? in.pose() : Pose{};
    if (in.bad) return false;
    if (told && rel.px * rel.px + rel.py * rel.py + rel.pz * rel.pz > 1.f) return false;
    const Pose was = GoPose(KeyGo(clip->key)), to = PoseMul(GoPose(KeyGo(gun.key)), rel);
    if (told) SetPosRot(KeyTransform(clip->key), {to.px, to.py, to.pz}, {to.qx, to.qy, to.qz, to.qw});
    if (!PutClipIn(gun.key, clip->key)) {
        if (told) SetPosRot(KeyTransform(clip->key), {was.px, was.py, was.pz}, {was.qx, was.qy, was.qz, was.qw});
        return why = CW_STUCK, false;
    }
    NLOG("your friend's clip touched your %s: put in (116)", NN(gun));
    return true;
}
static const int kClipInDo = PartnerAddWhat({kClipInWhat, "a clip into the rifle (not while its bolt is shut)", "CLIPIN_OFF", ClipInDo, nullptr});

// Rounds left behind in a copy of a clip have been seen by players; why isn't known
struct ClipSeen { int has = -1; double since = 0; bool done = false; };
static std::unordered_map<uint32_t, ClipSeen> g_clipSeen;
static uint32_t g_roundPicture = 0;  // the name of a round's picture (learned from the first one seen)
static bool ClipLists(Il2CppObject* shown, Il2CppObject* go) {  // is it one of the list's pictures, or a part of one?
    for (uint32_t i = 0, k = shown ? il2cpp_array_length(shown) : 0; i < k && i < 32; i++) {
        Il2CppObject* d = (Il2CppObject*)ArrayAt(shown, i);
        int c = 1;
        for (int j = 0; d && j < c && j < 8; j++) if (ListAt(*(Il2CppObject**)((char*)d + NA.offDisplayGos), j, &c) == go) return true;
    }
    return false;
}
static int ClipStray(NetItem& n, Il2CppObject* clip, Il2CppObject* shown, int has) {
    void* arr = U.rendererType ? GetComponentsDeep(CallObj0(H.mCompGameObject, clip), U.rendererType) : nullptr;
    int gone = 0;
    std::string drawn;
    for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c && i < 64; i++) {
        Il2CppObject *r = (Il2CppObject*)ArrayAt(arr, i), *go = UAlive(r) ? CallObj0(H.mCompGameObject, r) : nullptr;
        if (!UAlive(go) || !GoActive(go)) continue;
        char name[64] = "";
        const uint32_t hash = ObjNameHash(go, name, sizeof(name));
        if (ClipLists(shown, go)) continue;
        if (g_roundPicture && hash == g_roundPicture) SetActive(go, false), gone++;
        else if (drawn.size() < 160) drawn += (drawn.empty() ? "" : ", ") + std::string(name);
    }
    static int logs = 0;
    if (!has && LogMore(logs, 6)) NLOG("the empty %s: still drawn in it: %s (13)", NN(n), drawn.empty() ? "nothing" : drawn.c_str());
    return gone;
}
static void ClipLeftOver(double now) {
    static double next = 0;
    if (now < next || !CP.offShown || !ClipDockOn() || !HL.offClipHolder || !PieceOn("CLIPLEFT_OFF")) return;
    const bool quick = PieceOn("CLIPQUICK_OFF");
    next = now + (quick ? 0.1 : 0.5);
    const bool all = PieceOn("CLIPALL_OFF");
    if (g_clipSeen.size() > 200) g_clipSeen.clear();
    for (auto& n : g_net) {
        if (n.lookalike || !UAlive(n.key) || (n.mine && !all)) continue;
        // a second was seen: "casings left behind"
        if (!n.mine && (n.carried.size() != 1 || n.roundsDirty || now - n.roundsAt < (quick ? 0.1 : 1.0))) continue;
        Il2CppObject *c = ClipOf(n), *shown = c ? RefAt(c, CP.offShown) : nullptr;
        if (!c) continue;
        const int has = ClipRounds(c), k = shown ? (int)il2cpp_array_length(shown) : 0;
        Il2CppObject* first = has > 0 && k > 0 && !g_roundPicture ? DisplayGo0((Il2CppObject*)ArrayAt(shown, 0)) : nullptr;
        if (first) g_roundPicture = ObjNameHash(first);
        ClipSeen* s = all ? &g_clipSeen[n.id] : nullptr;
        if (s && s->has != has) *s = {has, now, false};
        const bool rest = s && now - s->since >= 1.0;
        if (n.mine && !rest) continue;  // one of yours: only when nothing was put in or taken out for a second
        int left = 0, stray = 0;
        for (int i = has; i < k && i < 32; i++) {
            Il2CppObject* go = DisplayGo0((Il2CppObject*)ArrayAt(shown, i));
            if (go && GoActive(go)) SetActive(go, false), left++;
        }
        if (rest && !s->done) s->done = true, stray = ClipStray(n, c, shown, has);
        if (left + stray) NLOG("%s %s has %d round(s) and %d more were still seen in it: gone now%s (120)", n.mine ? "your" : "your friend's", NN(n), has, left + stray, stray ? ", they had fallen out of its list" : "");
    }
}
// With the clip in one player's hand at the rifle in the other's, the two shoved each other in both games, a fifth of a second apart
static void ClipPasses(double now) {
    if (!ClipDockOn() || !MagMeetOn() || !PieceOn("CLIPPASS_OFF")) return;
    static std::unordered_map<uint32_t, bool> takes;  // has that gun a place for a clip?
    if (takes.size() > 200) takes.clear();
    for (auto& n : g_net) {
        if (n.lookalike || !UAlive(n.key) || !(n.mine ? n.heldLocal : n.kind == NK_LEFT || n.kind == NK_RIGHT) || !ClipOf(n)) continue;
        const Vec3 at = GetPos(KeyTransform(n.key));
        for (auto& g : g_net) {
            if (&g == &n || g.lookalike || !UAlive(g.key) || (g.mine && n.mine) || !(g.mine ? g.heldLocal : KeptByPeer(g))) continue;
            if (Dist2(GetPos(KeyTransform(g.key)), at) > 0.8f * 0.8f) continue;
            auto t = takes.find(g.id);
            if (t == takes.end()) {
                void* arr = GetComponentsDeep(KeyGo(g.key), CD.socketType);
                t = takes.emplace(g.id, arr && il2cpp_array_length(arr)).first;
            }
            if (t->second) MagMeetWant(n, KeyVrb(g.key), false, now);
        }
    }
}
static void ClipPushFrame(double now) {  // after PartnerFrame
    static uint32_t level = 0;
    if (level != g_netLevel) level = g_netLevel, g_clipFeeds.clear(), g_clipGiven.hand = -1;
    if (!NetOn()) return;
    if (g_clipAhead.id && now - g_clipAhead.at > 0.4 + LeadWait()) ClipAheadOver("nothing heard of them");
    ClipHovers(now);
    ClipPasses(now);
    ClipLeftOver(now);
    ClipCarryOn(now);
    ClipPalms(now);
    ClipNatFrame(now);
    for (size_t i = 0; i < g_clipFeeds.size();) {
        ClipFeed& d = g_clipFeeds[i];
        NetItem *gun = NetById(d.gun), *clip = NetById(d.clip);
        Il2CppObject *script = nullptr, *socket = ClipSocketOf(gun, clip, &script);
        const char* why = !socket ? "the clip isn't in it any more" : !gun->heldLocal ? "you let go of it" : YourHandOnClip(socket) ? "your own hand is on the clip" : now - d.at > kClipFeed ? "it took too long" : nullptr;
        const int r = why ? FEED_NO : FeedOne(*gun, *clip, socket, script);
        if (r == FEED_IN) d.left--, d.at = now;
        if (r == FEED_NO && !why && ClipRounds(script)) why = "no room, or the bolt is in the way";
        if (why) NLOG("the rest of your friend's push into your %s is dropped, %d round(s): %s (120)", gun ? NN(*gun) : "rifle", d.left, why);
        if (r == FEED_NO || d.left < 1) g_clipFeeds.erase(g_clipFeeds.begin() + (long)i);
        else i++;
    }
}
