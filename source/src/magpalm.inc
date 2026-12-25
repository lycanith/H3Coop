// ==== palming: two magazines in one hand ====
// MagazinePalming, one on each magazine

static struct { bool tried = false, ok = false; Il2CppObject* type = nullptr; size_t offMag = 0, offIndex = 0, offOther = 0, offTimer = 0; const MethodInfo* mStop = nullptr; } PLM;
static bool g_palmAway[2] = {};       // the two in your hand were away from their wells since you took the second one
static void ResolvePalm() {
    PLM.tried = true;
    if (Il2CppClass* C = FindClass("Footlong", "MagazinePalming")) {
        PLM.type = TypeObj(C), PLM.offMag = FieldOff(C, "_magazine"), PLM.offIndex = FieldOff(C, "ActiveMagPalmIndex");
        PLM.offOther = FieldOff(C, "OtherMagazinePalming"), PLM.offTimer = FieldOff(C, "_disabledTimer"), PLM.mStop = FindMethod(C, "StopMagPalming", 0);
    }
    PLM.ok = PLM.type && PLM.offMag && PLM.offIndex && PLM.offOther && PLM.mStop;
    LOG("a magazine palmed out of your friend's gun: %s (121)", !PLM.ok ? "missing" : PieceOn("MAGPALM_OFF") ? "on" : "off");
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
// Apart, and `keep` stays in the hand
static bool PalmApart(NetItem& keep, NetItem& drop) {
    Il2CppObject *a = MagOf(keep.key), *b = MagOf(drop.key), *pa = PalmOf(a), *pb = PalmOf(b);
    if (!UAlive(pa) || !UAlive(pb)) return false;
    const int h = PalmHand(keep.key);
    SafeInvoke(PLM.mStop, pa, nullptr, "taking palmed magazines apart");
    for (Il2CppObject* p : {pa, pb}) if (PT.mTimerSet && PLM.offTimer) {  // the hand is still closed, and would take it again
        float t = 0.6f;
        void* s[1] = {&t};
        SafeCall(PT.mTimerSet, (char*)p + PLM.offTimer, s, "palming again");
    }
    if (KeyVrb(keep.key) == KeyVrb(drop.key)) return false;
    Il2CppObject* ih = h >= 0 ? HandOf(g_netPlayer, h) : nullptr;
    if (!UAlive(ih) || PalmHand(keep.key) == h) return true;
    if (UAlive(RefAt(ih, IT.offHoldInteractable)) && NA.mHandDrop) SafeInvoke(NA.mHandDrop, ih, nullptr, "letting go of a palmed magazine");
    Vec3 where;
    Il2CppObject *in = SafeInvoke(MG.mRoot, a, nullptr, "looking at a magazine"), *gp = UAlive(in) ? MagGrip(keep, GetPos(CallObj0(H.mCompTransform, ih)), h, &where) : nullptr;
    int input = 0;
    void* g[3] = {in, gp, &input};
    if (UAlive(in)) SafeInvoke(MG.mGrab, ih, g, "a magazine stays in your hand");
    return true;
}
// TakeJoined: this one of theirs was just palmed
static void PalmTakes(NetItem& n) {
    NetItem* mine = n.mine ? nullptr : PalmMateItem(n);
    if (!mine) return;
    const int h = PalmHand(n.key);
    if (h >= 0) g_palmAway[h] = false;
    NetItem* gun = n.kind == NK_ITEM ? NetById(n.parent) : nullptr;
    if (h < 0 || !gun || !GunInTheirHand(*gun)) return;
    Wr w;
    w.u32(n.id), w.u8((uint8_t)(MB_PALM | (h ? MB_RIGHT : 0))), w.u32(g_partnerNo + 1);
    const uint32_t no = PartnerAsk(1, *gun, w.s);
    if (!no || no == 0xFFFFFFFFu) return;
    g_palmNo[no & 3] = no;
    NLOG("you palmed %s out of your friend's %s: their game is asked (121)", NN(n), NN(*gun));
}
// LoseItem: theirs after all
static void PalmLost(NetItem& n) {
    NetItem* mine = PalmMateItem(n);
    if (!mine || !mine->mine) return;
    const bool apart = PalmApart(*mine, n);
    NLOG("%s stays with your friend: %s (121)", NN(n), apart ? "your own magazine stays in your hand" : "it couldn't be taken off yours");
}
// Both in your hand at a free well of their gun: only the one at its mouth stays, and MagInFrame goes on with it
static void PalmAtWell(int h) {
    if (!MagPalmOn()) return;
    NetItem *best = nullptr, *other = nullptr;
    bool near = false;
    for (auto& n : g_net) {
        if (!n.mine || !UAlive(n.key) || !MagOf(n.key) || PalmHand(n.key) != h) continue;
        NetItem* mate = PalmMateItem(n);
        if (!mate || !mate->mine) continue;
        Il2CppObject* m = MagOf(n.key);
        const Pose at = GoPose(CallObj0(H.mCompGameObject, m));
        for (auto& g : g_net) {
            if (!GunInTheirHand(g) || Dist2(GetPos(KeyTransform(g.key)), PosOf(at)) > 0.8f * 0.8f) continue;
            for (Il2CppObject* w : WellsOf(g)) {
                if (!MagAtWell(w, at)) continue;
                near = true;
                if (!best && WellTakes(w, m) && !WellSeemsFull(g, w) && MagWellFree(g, w, false, false)) best = &n, other = mate;
            }
        }
    }
    if (!near) g_palmAway[h] = true;
    if (!best || !g_palmAway[h]) return;
    const uint32_t id = best->id;
    if (!PalmApart(*best, *other)) return void(g_palmAway[h] = false);
    g_magIn[h] = {}, g_magIn[h].mag = id, g_magIn[h].away = true;
    if ((best = NetById(id))) NLOG("two magazines in your hand at their gun's well: %s goes in, the other one falls (121)", NN(*best));
}
