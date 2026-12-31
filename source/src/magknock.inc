// ==== the latch of an AK, tapped: the game's own well does the rest (0.71, 121) ====
// Until now the mod had a rule of its own (MagKnockLook): the latch gives, the magazine is gone, at the speed of the hand
static struct {
    bool tried = false, ok = false;
    const MethodInfo *mAdd = nullptr, *mWell = nullptr, *mGone = nullptr;  // MagazineWellCollisionSensor.AddSensor, AddMagazineWell, RemoveMagazineWell
} KN;
static struct Loosed {
    uint32_t mag = 0, gun = 0;
    int well_i = 0, which = 0, hand = 0;
    GcHandle w = 0, m = 0, sens = 0;
    bool mine = false;
    float t = 1, least = 1;
    bool flies = false;
    Vec3 lin = {}, ang = {};
    double at = 0, asked = 0, solidAt = -1e9;
} g_loosed;
static bool LoosedHas(uint32_t id) { return id && g_loosed.mag == id; }
static bool LoosedOn() {
    if (!KN.tried) {
        KN.tried = true;
        Il2CppClass* C = FindClass("Footlong", "MagazineWellCollisionSensor");
        if (C) KN.mAdd = FindMethod(C, "AddSensor", 1), KN.mWell = FindMethod(C, "AddMagazineWell", 1), KN.mGone = FindMethod(C, "RemoveMagazineWell", 1);
        KN.ok = KN.mAdd && KN.mWell && KN.mGone;
        LOG("a tapped magazine latch: %s (121)", !KN.ok ? "a piece is missing, the mod's own rule" : PieceOn("KNOCKREAL_OFF") ? "the game's own well does the rest" : "the mod's own rule (switched off)");
    }
    return KN.ok && PieceOn("KNOCKREAL_OFF") && MagNatOn() && SeatedOn();
}
// (Held still, it can't shove their gun.)
static bool KnockSolid(const NetItem& n, Il2CppObject* held) {
    if (n.mine || n.kind != NK_ITEM || !LoosedOn() || !UAlive(held) || !MagOf(held) || KeyVrb(held) == KeyVrb(n.key)) return false;
    for (auto& s : g_seats) if (s.mag == n.id) return true;
    return false;
}
static void LoosedSolid(NetItem& n, double now) {  // a pair let through while the two bodies were still one is said again and again: undone just as often
    auto& s = g_loosed;
    if (now - s.solidAt < 0.1 || !MM.mIgnore || !MM.mTrigger) return;
    s.solidAt = now;
    for (int h = 0; h < 2; h++) {
        Il2CppObject* k = UAlive(g_held[h].vrb) && MagOf(g_held[h].vrb) ? g_held[h].vrb : nullptr;
        if (!k || KeyVrb(k) == KeyVrb(n.key)) continue;
        bool pass = false;
        for (Il2CppObject* a : SolidsOf(n.key, 12)) for (Il2CppObject* b : SolidsOf(k, 12)) {
            void* v[3] = {a, b, &pass};
            SafeInvoke(MM.mIgnore, nullptr, v, "a loose magazine and the one in your hand");
        }
    }
}
static void LoosedEnd(bool out, const char* why) {  // out: take it out of the copy's well here
    Loosed s = g_loosed;
    if (!s.mag) return;
    g_loosed = {};
    Il2CppObject *w = il2cpp_gchandle_get_target(s.w), *m = il2cpp_gchandle_get_target(s.m), *sens = s.sens ? il2cpp_gchandle_get_target(s.sens) : nullptr;
    NetItem* n = NetById(s.mag);
    if (UAlive(sens) && UAlive(w)) {
        void* a[1] = {w};
        SafeInvoke(KN.mGone, sens, a, "a magazine isn't loose any more");
    }
    if (!s.mine) PalmSeatJoin(s.mag, false);
    else if (UAlive(w)) {
        if (out && UAlive(m) && RefAt(w, NA.offWellMag) == m) {
            if (*(bool*)((char*)w + NA.offWellLocked)) SafeInvoke(NA.mWellUnlock, w, nullptr, "unlocking a magazine");
            bool no = false;
            void* a[3] = {&no, &no, &no};
            WellRemove(w, a, "a loose magazine out of the copy of a gun");
        }
        if (g_copyWells.count(w)) WellTriggers(w, false);
    }
    if (s.mine) {
        g_magSlideSaid[2].ends = 3;
        if (n && n->mine && UAlive(n->key)) {
            SetVrbKinematic(n->key, false);
            Il2CppObject* rb = VrbBody(n->key);
            if (s.flies && !n->heldLocal && UAlive(rb)) {  // the speed the game gave it as it left
                RbSetVec(H.mRbLinVel, rb, s.lin), RbSetVec(H.mRbAngVel, rb, s.ang);
                NLOG("...it leaves at %.1f m/s, turning %.0f degrees a second (121)", VLen(s.lin), VLen(s.ang) * 57.3f);
            }
        }
        if (NetItem* g = NetById(s.gun)) HeldSwap(*g);
        MagMeetAgain(s.mag, s.gun);
    }
    FreeHandle(s.w), FreeHandle(s.m), FreeHandle(s.sens);
    if (n) NLOG("the loose %s: %s, %.0f ms after the latch gave, at most %.0f %% out (121)", NN(*n), why, (NowSec() - s.at) * 1000, 100 - s.least * 100);
}
// MagKnockLook: something of yours pressed the latch of the gun in their hand
static bool LoosenMag(NetItem& gun, NetItem& c, Il2CppObject* well, int hand, const char* by, double now) {
    if (!LoosedOn() || MagWellSnaps(well) || c.mine || PalmSeatHas(c.id) || PalmMateItem(c)) return false;
    if (g_loosed.mag) return true;
    Il2CppObject* m = nullptr;
    for (auto& s : g_seats) if (s.mag == c.id && il2cpp_gchandle_get_target(s.well) == well) m = il2cpp_gchandle_get_target(s.m);
    if (!UAlive(m) || RefAt(well, NA.offWellMag) != m) return false;
    auto& s = g_loosed;
    s = {}, s.mag = c.id, s.gun = gun.id, s.hand = hand, s.at = now;
    s.w = il2cpp_gchandle_new(well, false), s.m = il2cpp_gchandle_new(m, false);
    const std::vector<Il2CppObject*> wells = WellsOf(gun), parts = MagScripts(c.key);
    for (size_t i = 0; i < wells.size(); i++) if (wells[i] == well) s.well_i = (int)i;
    for (size_t i = 0; i < parts.size(); i++) if (parts[i] == m) s.which = (int)i;
    PalmSeatJoin(c.id, true);
    void* a[1] = {c.key};
    Il2CppObject* sens = SafeInvoke(KN.mAdd, nullptr, a, "what touches a loose magazine");
    if (UAlive(sens)) {
        void* b[1] = {well};
        SafeInvoke(KN.mWell, sens, b, "what touches a loose magazine");
        s.sens = il2cpp_gchandle_new(sens, false);
    }
    NLOG("you tapped the magazine latch of your friend's %s (by %s): %s is loose in its well, by the game's own code (121)", NN(gun), by[0] ? by : "?", NN(c));
    return true;
}
static bool LoosedTake() {  // it's past the catch: their game is asked, and it's yours at once
    auto& s = g_loosed;
    NetItem *n = NetById(s.mag), *g = NetById(s.gun);
    Wr r;
    r.u32(s.mag), r.u8((uint8_t)(MB_BUTTON | MB_KNOCK | MB_LOOSE | (s.hand ? MB_RIGHT : 0))), r.u32(g_partnerNo + 1);
    const uint32_t no = n && g ? PartnerAsk(1, *g, r.s) : 0;
    if (!no || no == 0xFFFFFFFFu) return false;
    g_palmNo[no & 3] = no;
    for (size_t i = g_seats.size(); i-- > 0;) if (g_seats[i].mag == s.mag) FreeHandle(g_seats[i].well), FreeHandle(g_seats[i].m), g_seats.erase(g_seats.begin() + (long)i);
    MakeMine(s.mag);
    MagMeetAgain(s.mag, s.gun);
    MagCame(s.mag);
    n = NetById(s.mag), g = NetById(s.gun);
    if (!n || !n->mine || !g || !UAlive(n->key)) return false;
    s.mine = true;
    UnfreezeGroup(KeyVrb(n->key));
    SetVrbKinematic(n->key, true);
    HeldSwap(*g);
    NLOG("...%s is past the catch: their game is asked for it (121)", NN(*n));
    return true;
}
static void LoosedFrame(double now) {
    auto& s = g_loosed;
    if (!s.mag) return;
    NetItem *n = NetById(s.mag), *g = NetById(s.gun);
    Il2CppObject *w = il2cpp_gchandle_get_target(s.w), *m = il2cpp_gchandle_get_target(s.m);
    if (!n || !g || !UAlive(n->key) || !UAlive(w) || !UAlive(m)) return LoosedEnd(true, "it's gone");
    if (n->mine != s.mine) return LoosedEnd(true, s.mine ? "it's theirs after all" : "it's yours");
    if (!GunInTheirHand(*g)) return LoosedEnd(true, "their gun isn't in their hand any more");
    if (RefAt(w, NA.offWellMag) != m) return LoosedEnd(false, "it's out of the well");
    if (s.mine && n->heldLocal) {  // your hand has it: on in the same well, as one your hand pulls
        const int h = n->heldHand;
        if (h < 0 || h > 1 || g_magNat[h].mag || !MagFreeOf(*n, *g)) return LoosedEnd(true, "it's in your hand");
        MagNat x;
        x.mag = s.mag, x.gun = s.gun, x.well_i = s.well_i, x.which = s.which, x.well = il2cpp_gchandle_new(w, false), x.t = MagDepth(w), x.from = PoseRel(GoPose(KeyGo(g->key)), GoPose(KeyGo(n->key))), x.since = now, x.out = true;
        MagHandStays(h, *n);
        g_magNat[h] = x;
        const GcHandle a = s.w, b = s.m, c = s.sens;
        if (Il2CppObject* q = c ? il2cpp_gchandle_get_target(c) : nullptr; UAlive(q)) { void* v[1] = {w}; SafeInvoke(KN.mGone, q, v, "your hand has the loose magazine"); }
        s = {};
        g_magSlideSaid[2].ends = 3;
        GcHandle all[3] = {a, b, c};
        for (GcHandle& q : all) FreeHandle(q);
        NLOG("your hand catches the loose %s in the well (121)", NN(*n));
        return;
    }
    const float lock = MG.offLockAt ? *(float*)((char*)w + MG.offLockAt) : 0.9f;
    if (!s.mine && MagDepth(w) < lock - 0.005f && !LoosedTake()) return LoosedEnd(true, "their game can't be asked now");
    LoosedSolid(*NetById(s.mag), now);
    // RemoveMagazine gives it its speed as it leaves: held still it would take none
    const float left = MagDepth(w), least = MG.offSpeed ? FloatAt(RefAt(w, MG.offInteg), MG.offSpeed) * 0.04f : 0;
    const bool leaves = !PieceOn("LOOSETOUCH_OFF") || left + fminf(least, 0) < 0.08f;
    if (leaves) SetVrbKinematic(NetById(s.mag)->key, false);
    Pose here;  // along with the gun first, so that it's seen to move as the gun does: SeatMoves, gamegrip.inc
    if (PieceOn("SEATWEIGHT_OFF") && MagPoseAt(w, Unit01(MagDepth(w)), &here)) MagPut(*NetById(s.mag), PoseMul(here, MagWhole(m, *NetById(s.mag))));
    g_wellRuns = w, g_magNatNow = s.mag;
    SafeInvoke(MG.mTick, w, nullptr, "a loose magazine in the well of your friend's gun");
    g_wellRuns = nullptr, g_magNatNow = 0;
    // : the copy of their gun follows theirs in small jerks, and to its well a jerk is a throw: the loose magazine swung out by itself
    if (!s.mine && UAlive(w) && RefAt(w, NA.offWellMag) == m && MagDepth(w) < left && MG.offSpeed && PieceOn("LOOSESHAKE_OFF")) {
        bool pushed = false;
        const Vec3 at = PosOf(PoseRel(GoPose(KeyGo(g->key)), GoPose(KeyGo(n->key))));
        for (auto& x : g_latchWay) pushed |= x.gun == s.gun && now - x.at < 0.1 && Len2(x.v) > 0.25f * 0.25f && Dist2(x.was, at) < 0.3f * 0.3f;
        if (Il2CppObject* in = pushed ? nullptr : RefAt(w, MG.offInteg)) *(float*)((char*)in + MG.offPos) = left, *(float*)((char*)in + MG.offSpeed) = 0;
    }
    if (!(n = NetById(s.mag)) || !(g = NetById(s.gun)) || !UAlive(w)) return LoosedEnd(false, "it's gone");
    if (RefAt(w, NA.offWellMag) != m) {
        if (Il2CppObject* rb = VrbBody(n->key); UAlive(rb) && H.mRbGetLin && H.mRbGetAng) s.lin = RbVec(H.mRbGetLin, rb), s.ang = RbVec(H.mRbGetAng, rb), s.flies = true;
        if (!s.mine && !LoosedTake()) return LoosedEnd(false, "their game can't be asked now");
        return LoosedEnd(false, "out of the well");
    }
    if (leaves || !GetVrbKinematic(n->key)) SetVrbKinematic(n->key, true);
    s.t = MagDepth(w), s.least = fminf(s.least, s.t);
    Pose p;
    if (MagPoseAt(w, s.t < 0 ? 0 : s.t > 1 ? 1 : s.t, &p)) {
        p = PoseMul(p, MagWhole(m, *n));
        MagPut(*n, p);
        SeatStands(w, m);
    }
    MagMeetWant(*n, KeyVrb(g->key), true, now);
    const bool locked = *(bool*)((char*)w + NA.offWellLocked);
    if (!s.mine) {
        if (locked && !BoxedTrue(SafeInvoke(MG.mPressed, w, nullptr, "looking at the magazine release"))) LoosedEnd(false, "locked again");
        return;
    }
    if (locked && !s.asked && !Unanswered(*n)) {  // pushed in again: as any magazine that clicks into their gun
        Pose rel = PoseRel(GoPose(KeyGo(g->key)), WellPose(w));
        Wr r;
        r.u32(n->id), r.u32(n->epoch), r.f(rel.px), r.f(rel.py), r.f(rel.pz), r.u8((uint8_t)s.which);
        PutMagRounds(r, *n);
        r.u8(1);
        if (const uint32_t no = PartnerAsk(2, *g, r.s)) {
            g_magGifts.push_back({no, n->id, now}), s.asked = now;
            NLOG("the loose %s clicks into your friend's %s again: their game puts it in (121)", NN(*n), NN(*g));
        }
    } else if (locked && s.asked && now - s.asked > 3) return LoosedEnd(true, "their game didn't take it");
    MagSay(2, *n, *g, s.well_i, s.which, s.t, now);
}
static void LoosedGiven(uint32_t id) {  // MagGiven: their game has it in its gun again
    if (!LoosedHas(id)) return;
    g_magSeat.mag = id, g_magSeat.gun = g_loosed.gun, g_magSeat.at = NowSec();
    LoosedEnd(true, "it's in, theirs again");
}
