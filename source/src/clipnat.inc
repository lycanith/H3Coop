// ==== the game's own clip code on a friend's rifle, with your real hand ====
// None of it ever ran for a friend's rifle
typedef void (*ClipSocketFn)(Il2CppObject*, const MethodInfo*);
static ClipSocketFn orig_ClipSocket = nullptr;
static struct {
    bool ok = false;
    size_t clip = 0, loading = 0, thr = 0, dist = 0, margin = 0, gpHands = 0, inHands = 0;
    const MethodInfo* mStop = nullptr;
} CN;
struct ClipNat { uint32_t clip = 0, gun = 0; GcHandle socket = 0; double at = 0; int rounds = 0; };
static std::vector<ClipNat> g_clipNats;
static std::unordered_map<uint32_t, double> g_clipNatTry;  // not in: the copy's bolt was in the way
static const float kClipShake = 0.015f;  // m: so much further up than on your own rifle, theirs is never quite still here
static bool ClipNatOn() { return CN.ok && orig_ClipSocket && ClipPushOn() && PieceOn("CLIPNAT_OFF"); }
static void BoltForClip(NetItem& gun, bool open);            // partbolt.inc
static bool ListAdd(Il2CppObject* list, Il2CppObject* o);   // grids.inc
static bool ListRemoveAt(Il2CppObject* list, int i);
static Il2CppObject* ClipNatSocket(NetItem& n) {  // the socket of their rifle's copy it sits in
    if (n.mine || n.lookalike || !UAlive(n.key)) return nullptr;
    for (auto& s : g_clipNats) {
        Il2CppObject *o = s.clip == n.id ? il2cpp_gchandle_get_target(s.socket) : nullptr, *c = UAlive(o) ? ClipOf(n) : nullptr;
        if (c && RefAt(c, CD.offInserted) == o && RefAt(o, CN.clip) == c) return o;
    }
    return nullptr;
}
static int ClipNatHand(uint32_t clip) {
    for (int h = 0; h < 2; h++) if (PartnerHolding(h) && g_partHold[h].which == clip && g_partnerParts[g_partHold[h].entry].kind == PH_CLIP) return h;
    return -1;
}
static bool ClipNatHeld(NetItem& n) { return !g_clipNats.empty() && n.kind == NK_ITEM && ClipNatHand(n.id) >= 0 && ClipNatSocket(n); }  // PlaceCopy: your hand slides it
static void hk_ClipSocket(Il2CppObject* self, const MethodInfo* mi) {
    const ClipNat* s = nullptr;
    for (auto& x : g_clipNats) if (il2cpp_gchandle_get_target(x.socket) == self) s = &x;
    NetItem* n = s && ClipNatOn() ? NetById(s->clip) : nullptr;
    if (!n || ClipNatSocket(*n) != self) return orig_ClipSocket(self, mi);
    const int h = ClipNatHand(n->id);
    Il2CppObject *ih = h >= 0 && g_netPlayer ? HandOf(g_netPlayer, h) : nullptr, *lists[2] = {};
    if (UAlive(ih)) {
        Il2CppObject *c = ClipOf(*n), *gp = RefAt(c, CP.offGrip), *in = SafeInvoke(CP.mInter, c, nullptr, "looking at a clip"), *root = UAlive(in) ? SafeInvoke(CP.mRoot, in, nullptr, "looking at a clip") : nullptr;
        // 0.68 Never on the rifle's own list
        if (UAlive(gp) && UAlive(root)) lists[0] = RefAt(gp, CN.gpHands), lists[1] = PieceOn("CLIPHANG_OFF") ? nullptr : RefAt(root, CN.inHands);
        for (auto*& l : lists) if (!l || !ListAdd(l, ih)) l = nullptr;
    }
    float &pos = *(float*)((char*)self + CP.offPos), &thr = *(float*)((char*)self + CN.thr);
    // Update sets it to where the clip was, less the margin
    float& margin = *(float*)((char*)self + CN.margin);
    const float was = margin;
    thr = -1e9f, margin = 1000;
    orig_ClipSocket(self, mi);
    margin = was;
    for (auto* l : lists) {
        int k = 0;
        if (l) for (ListAt(l, 0, &k); k-- > 0;) if (int all; ListAt(l, k, &all) == ih) { ListRemoveAt(l, k); break; }
    }
    if (h < 0) pos = 1, *(float*)((char*)self + CP.offVel) = 0;  // how far in it is, is theirs to say
}
static bool ClipNatUp(Il2CppObject* socket) {  // your hand has it so far up that it's out
    const float len = *(float*)((char*)socket + CN.dist), out = *(float*)((char*)socket + CN.margin);
    return *(float*)((char*)socket + CP.offPos) * (len > 0.001f ? len : 0.016f) < -(out + kClipShake);
}
static bool ClipNatPushing(Il2CppObject* socket) { return *(bool*)((char*)socket + CN.loading); }
// The shapes of the clips in that rifle: your palm goes through the rifle, not through them
static bool ClipNatShape(uint32_t gun, Il2CppObject* shape) {
    for (auto& s : g_clipNats) {
        NetItem* n = s.gun == gun ? NetById(s.clip) : nullptr;
        if (!n || !ClipNatSocket(*n)) continue;
        void* arr = GetComponentsDeep(KeyGo(n->key), U.colliderType);
        for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c; i++) if ((Il2CppObject*)ArrayAt(arr, i) == shape) return true;
    }
    return false;
}
static void ClipNatEnd(size_t i) {
    NetItem *gun = NetById(g_clipNats[i].gun), *n = NetById(g_clipNats[i].clip);
    static int logs = 0;
    if (LogMore(logs, 30)) {
        const bool theirs = n && !n->mine && gun && !gun->mine && n->kind == NK_ITEM && n->parent == gun->id;  // their game still has it in
        const int left = n && UAlive(n->key) ? ClipRounds(ClipOf(*n)) : -1;
        NLOG("the clip is out of the copy of your friend's %s after %.2f s, %d round(s) before and %d now: %s (116)", gun ? NN(*gun) : "rifle", NowSec() - g_clipNats[i].at, g_clipNats[i].rounds, left,
             !n ? "it's gone" : n->mine ? "you have it" : !theirs ? "out in their game too" : "out BY ITSELF, their game still has it in");
    }
    FreeHandle(g_clipNats[i].socket);
    g_clipNats.erase(g_clipNats.begin() + (long)i);
    if (gun && !gun->mine && UAlive(gun->key)) BoltForClip(*gun, false), HeldSwap(*gun);
}
static void ClipNatPut(NetItem& n, NetItem& gun, double now) {
    double& tried = g_clipNatTry[n.id];
    if (now - tried < 0.4) return;
    tried = now;
    if (g_clipNatTry.size() > 100) g_clipNatTry.clear();
    if (n.passBy) PassBy(n, false);
    const bool still = GetVrbKinematic(n.key);
    if (still) SetVrbKinematic(n.key, false);  // one that's held still would hold all of the rifle still
    BoltForClip(gun, true);  // theirs is open: the clip is in it
    Il2CppObject* s = PutClipIn(gun.key, n.key) ? RefAt(ClipOf(n), CD.offInserted) : nullptr;
    if (!UAlive(s) || KeyVrb(n.key) != KeyVrb(gun.key)) {
        BoltForClip(gun, false);
        if (KeyVrb(n.key) == n.key && still) SetVrbKinematic(n.key, true);
        static int logs = 0;
        if (LogMore(logs, 10)) NLOG("the clip in your friend's %s doesn't go into its copy: the mod's own rules for it, tried again (116)", NN(gun));
        return;
    }
    if (g_clipAhead.id != n.id && !n.roundsDirty) n.carried.assign(1, ReadHolder(RefAt(ClipOf(n), HL.offClipHolder)));
    g_clipNats.push_back({n.id, gun.id, il2cpp_gchandle_new(s, false), now, ClipRounds(ClipOf(n))});
    for (auto& p : g_handPass) p.at = -1e9;  // what your palm goes through is looked at again now
    HeldSwap(gun);
    static int logs = 0;
    if (LogMore(logs, 30)) NLOG("the clip sits in the copy of your friend's %s as in your own rifle: %d round(s); sliding, pushing and your palm are the game's own (116)", NN(gun), ClipRounds(ClipOf(n)));
}
// Fewer in it than their game has told: you pushed them, by the button or by your palm
static void ClipNatWatch(NetItem& n, NetItem& gun, double now) {
    if (n.roundsDirty || n.carried.size() != 1) return;
    const int has = ClipRounds(ClipOf(n)), told = (int)ClipShown(n, n.carried[0]).size();
    if (has >= told) return;
    const int h = ClipNatHand(n.id);
    bool palm = false;
    for (auto& p : g_clipPalm) if (p.clip == n.id && now - p.seen < 0.4) palm = true, p.in += told - has;
    if (h < 0 && !palm) return ApplyCarrier(n);
    auto& a = g_clipAhead;
    if (a.id != n.id) ClipAheadOver(nullptr), a.id = n.id, a.gone = 0, a.told = n.carried[0].size();
    a.gone += told - has, a.at = now;
    ClipAsk(gun, n.id, CLIP_PUSH, told - has);
    static int logs = 0;
    if (LogMore(logs, 40)) NLOG("%d round(s) out of the clip into your friend's %s by the game's own code, %s: their game is asked (116)", told - has, NN(gun), h >= 0 ? "with your hand on it and the button" : "by your palm");
}
static void ClipNatFrame(double now) {
    const bool on = ClipNatOn();
    for (size_t i = g_clipNats.size(); i-- > 0;) {
        NetItem *n = NetById(g_clipNats[i].clip), *gun = NetById(g_clipNats[i].gun);
        if (!on || !n || !gun || gun->mine || n->kind != NK_ITEM || n->parent != gun->id || !ClipNatSocket(*n)) ClipNatEnd(i);
        else ClipNatWatch(*n, *gun, now);
    }
    if (!on) return;
    for (auto& n : g_net) {
        NetItem* gun = !n.mine && !n.lookalike && n.kind == NK_ITEM && UAlive(n.key) && KeyVrb(n.key) == n.key ? NetById(n.parent) : nullptr;
        if (gun && GunInTheirHand(*gun) && ClipOf(n)) ClipNatPut(n, *gun, now);
    }
}
static void InstallClipNat(Il2CppClass* S1, Il2CppClass* Hs, Il2CppClass* G) {
    Il2CppClass* I = FindClass("Footlong", "Interactable");
    const MethodInfo* up = S1 ? FindMethod(S1, "Update", 0) : nullptr;
    const size_t hold = S1 ? FieldOff(S1, "_clipHoldingState") : 0, load = Hs ? FieldOff(Hs, "IsLoading") : 0;
    if (S1 && G && I && up && MethodPtr(up)) {
        CN.clip = FieldOff(S1, "_insertedClip"), CN.thr = FieldOff(S1, "_currentExtractThreshold"), CN.dist = FieldOff(S1, "_insertMovementDistance"), CN.margin = FieldOff(S1, "_extractionMargin");
        CN.mStop = FindMethod(S1, "BoltActionLimitPosition", 1);
        CN.loading = hold && load >= 0x10 ? hold + load - 0x10 : 0;
        CN.gpHands = FieldOff(G, "holdingHands"), CN.inHands = FieldOff(I, "holdingHands");
        CN.ok = CP.ok && CN.clip && CN.thr && CN.dist && CN.margin && CN.loading && CN.gpHands && CN.inHands && CP.mInter && CP.mRoot && CP.offGrip && CP.offPushGp && CD.mInsert;
        if (CN.ok) SwapMethodPtr(up, (void*)hk_ClipSocket, (void**)&orig_ClipSocket);
    }
    LOG("a clip in your friend's rifle by the game's own code, with your hand: %s (116)", !CN.ok ? "missing" : PieceOn("CLIPNAT_OFF") ? "on" : "switched off");
}
