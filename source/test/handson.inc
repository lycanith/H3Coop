// Part of "units": your hand on a part of the friend's gun, a pin while it's pulled and its ring
static FClass kMartini{"BreachLoadingFirearm"}, kWiggle{"WiggleJoint"}, kWigLimit{"GrabPointWiggleJointLimit"};
enum { BA_LOCKED = 901, BA_LOCK, BA_UNLOCK, BA_GETANG, BA_SETANG, BA_OPEN, BA_BARRELS };  // units.inc
enum { MB_OPEN = 0x20, MB_POS = 0x24, MB_RESET = 0x28, MB_ANIM = 0x29, MB_AXIS = 0x2c, MB_RANGE = 0x30, MB_RESIST = 0x34, MB_EJAT = 0x38, MB_EJRES = 0x3c,
       MB_IN = 0x40, MB_GPO = 0x48, MB_GPS = 0x50, MB_TR = 0x58, MB_END = 0x60, MB_GUN = 0x68, HA_GP = 0x20 };
enum { MW_TRANS = 951, MW_EJECT, MW_LOADED, MW_GRIP, MW_TRIG, MW_SETGRAB, MW_TIMER };
static int g_thrown = 0, g_noGrab = 0; static bool g_gripOn[2] = {false, false};
static decltype(il2cpp_runtime_invoke) g_handsWas = nullptr;
static void PlaceLever(FObj* b) {
    FObj *gun = FLD(b, MB_GUN, FObj*), *t = FLD(b, MB_TR, FObj*); Vec3 p = gun->pos;
    float a = FLD(b, MB_POS, float) * FLD(b, MB_RANGE, float) * 0.0174533f / 2; Quat q = {sinf(a), 0, 0, cosf(a)};
    t->pos = {p.x, p.y - 0.02f, p.z}; t->rot = q; Vec3 e = QRot(q, {0, 0, -0.1f}); FLD(b, MB_END, FObj*)->pos = {t->pos.x + e.x, t->pos.y + e.y, t->pos.z + e.z};
}
static Il2CppObject* HandsInvoke(const MethodInfo* m, void* self, void** a, Il2CppObject** exc) {
    static struct { void* k; void* mon; bool v; } box = {}; FObj* o = (FObj*)self;
    if (m == AC.mFbTransforms) { PlaceLever(o); return nullptr; }
    if (m == WK.mEject) { g_thrown++; FLD((FObj*)a[0], 0x20, bool) = false; return nullptr; }
    if (m == WK.mLoaded) { box.v = FLD(o, 0x20, bool); return (Il2CppObject*)&box; }
    if (m == WK.mGrip) { box.v = g_gripOn[o == g_hand[1]]; return (Il2CppObject*)&box; }
    if (m == WK.mTrigger) { box.v = false; return (Il2CppObject*)&box; }
    if (m == WK.mSetGrab) { FLD(o, HA_GP, void*) = a[0]; return nullptr; }
    if (m == WK.mTimerSet) { g_noGrab++; return nullptr; }
    return g_handsWas(m, self, a, exc);
}
static FObj* MakeMartini(Vec3 p, FObj** block) {
    FObj *st = MakeItem("Item_Martini", p, 0), *s = New(&kMartini), *b = New(&kObj), *bs = New(&kObj), *one = New(&kObj), *ch = New(&kObj); s->go = st->go; st->go->comps.push_back(s);
    FLD(s, 0x30, FObj*) = New(&kObj);   // breakActionHinge: there too, as on every one of them, though this gun has none
    FLD(s, 0x40, FObj*) = b; FLD(s, 0x48, int) = BT_FALLING; FLD(s, 0x38, FObj*) = bs; FLD(bs, 0x28, FObj*) = one; FLD(one, 0x58, FObj*) = ch; FLD(ch, 0x20, bool) = true;
    FLD(b, MB_GUN, FObj*) = st->go; FLD(b, MB_RANGE, float) = 60; FLD(b, MB_RESIST, float) = 15; FLD(b, MB_EJAT, float) = 0.7f; FLD(b, MB_EJRES, float) = 10;
    FObj* in = New(&kInter); in->go = st->go; FLD(b, MB_IN, FObj*) = in; FLD(b, MB_GPO, FObj*) = New(&kObj, "open"); FLD(b, MB_GPS, FObj*) = New(&kObj, "shut");
    FLD(b, MB_TR, FObj*) = New(&kTr); FLD(b, MB_END, FObj*) = New(&kTr); *block = b; PlaceLever(b);
    return st;
}
template <class F> static void HandsOn(F& check) {
    // ==== 101: the Martini-Henry's lever ====
    ActApi acWas = AC; auto wasInvoke = il2cpp_runtime_invoke; g_handsWas = wasInvoke; il2cpp_runtime_invoke = HandsInvoke;
    g_net.clear(); g_actItems.clear(); g_havePeer = g_haveRemote = true; g_mySession = 6; E.peerSession = 5; g_netLevel = g_actLevel = 7;
    AC = ActApi(); AC.tried = AC.fbOk = AC.hingeOk = true; AC.gunType = (Il2CppObject*)&kMartini; AC.offHinge = 0x30; AC.offFb = 0x40; AC.offType = getenv("LEVERTYPE_OFF") ? 0 : 0x48;
    AC.offBarrel = 0x20; AC.mLocked = MI(BA_LOCKED); AC.mLock = MI(BA_LOCK); AC.mUnlock = MI(BA_UNLOCK); AC.mGetAngle = MI(BA_GETANG); AC.mSetAngle = MI(BA_SETANG);
    AC.offBarrels = 0x38; AC.offOne = 0x28; AC.offChamber = 0x58; AC.offFbOpen = MB_OPEN; AC.offFbPos = MB_POS; AC.offFbReset = MB_RESET; AC.mFbTransforms = MI(MW_TRANS);
    WK.offInter = MB_IN; WK.offGpOpen = MB_GPO; WK.offGpShut = MB_GPS; WK.offTr = MB_TR; WK.offEnd = MB_END; WK.offAxis = MB_AXIS; WK.offResist = MB_RESIST; WK.offEjectAt = MB_EJAT;
    WK.offEjectResist = MB_EJRES; WK.offRange = MB_RANGE; WK.offAnim = MB_ANIM; WK.offHover = 0x30; WK.offAnimator = 0x38; WK.offOnGp = HA_GP; WK.offNoGrab = 0x60;
    WK.mEject = MI(MW_EJECT); WK.mLoaded = MI(MW_LOADED); WK.mGrip = MI(MW_GRIP); WK.mTrigger = MI(MW_TRIG); WK.mSetGrab = MI(MW_SETGRAB); WK.mTimerSet = MI(MW_TIMER); NA.mIsHeld = MI(f_isHeld);
    WK.ok = !getenv("LEVERWORK_OFF") && AC.offType; g_netPlayer = (Il2CppObject*)g_player; IT.offHoldInteractable = O_HOLD_IN;
    FObj *b1, *b2, *his = MakeMartini({200, 1, 0}, &b1), *mine = MakeMartini({300, 1, 0}, &b2), *an = New(&kObj), *hand = g_hand[1], *hp = New(&kTr);
    FLD(hand, 0x30, FObj*) = hp; FLD(hand, 0x38, FObj*) = an; FLD(hand, O_HOLD_IN, FObj*) = nullptr; hand->go = nullptr; hand->rot = {0, 0, 0, 1};
    g_net.emplace_back(); g_net.back().id = 4401; g_net.back().epoch = 3; g_net.back().kind = NK_RIGHT; g_net.back().key = (Il2CppObject*)VrbOf(his);
    g_net.emplace_back(); g_net.back().id = 4402; g_net.back().epoch = 3; g_net.back().kind = NK_RIGHT; g_net.back().mine = true; g_net.back().key = (Il2CppObject*)VrbOf(mine);
    double said = 0, heard = 0; int ends = 0; bool lost = false;
    auto tell = [&]() {  // the owner's word on the gun, as it goes to the other game
        ActState s = g_actItems[4402].sent; char buf[12 + sizeof(ActEntry)]; memcpy(buf, "H3O1", 4); memcpy(buf + 4, &E.peerSession, 4); memcpy(buf + 8, &g_netLevel, 4);
        ActEntry e = {4401, 3, (uint8_t)((s.hinge ? AE_HINGE : 0) | (s.locked ? AE_LOCKED : 0) | (s.fb ? AE_FB : 0) | (s.fbOpen ? AE_FBOPEN : 0) | (s.fbReset ? AE_FBRESET : 0) | (s.fbHand ? AE_FBHAND : 0)), s.angle, s.fbPos, kNoPose};
        memcpy(buf + 12, &e, sizeof(e)); OnActPacket(buf, sizeof(buf)); };
    auto frames = [&](double secs, float to) {  // your hand goes round to `to` degrees of the lever's way
        FObj* t = FLD(b1, MB_TR, FObj*); Vec3 h0 = hand->pos, from = {h0.x - t->pos.x, h0.y - t->pos.y, h0.z - t->pos.z}; float a0 = atan2f(from.y, -from.z) * 57.29578f; double start = NowSec(), now;
        while ((now = NowSec()) < start + secs) {
            g_lastRecv = now; float k = fminf(1.f, (float)((now - start) / (secs * 0.6))), a = (a0 + (to - a0) * k) * 0.0174533f;
            if (to > -900) hand->pos = {t->pos.x, t->pos.y + 0.1f * sinf(a), t->pos.z - 0.1f * cosf(a)};
            hp->pos = hand->pos; g_handT[1]->pos = hand->pos;
            ActionsFrame(now);
            if (g_workHand[1].sentAt != said) { said = g_workHand[1].sentAt; HandEntry e = g_workHand[1].last; ends += e.flags & PF_END; e.id = 4402; if (rand() % 100 >= 30 && !lost) {
                char buf[12 + sizeof(e)]; memcpy(buf, "H3J1", 4); memcpy(buf + 4, &E.peerSession, 4); memcpy(buf + 8, &g_netLevel, 4); memcpy(buf + 12, &e, sizeof(e)); OnPartPacket(buf, sizeof(buf)); } }
            if (g_actItems.count(4402) && g_actItems[4402].sentAt != heard) { heard = g_actItems[4402].sentAt; if (rand() % 100 >= 30) tell(); }
            usleep(8000);
        } };
    auto pos = [](FObj* b) { return FLD(b, MB_POS, float); }; auto open = [](FObj* b) { return FLD(b, MB_OPEN, bool); };
    // what the owner does with it, on the copy
    hand->pos = {200, 1.5f, 0}; g_thrown = 0;
    FLD(b2, MB_OPEN, bool) = true; FLD(b2, MB_POS, float) = 0.9f; FLD(b2, MB_RESET, bool) = true; PlaceLever(b2); frames(0.5, -999);
    check(open(b1) && fabsf(pos(b1) - 0.9f) < 0.01f && FLD(b1, MB_RESET, bool), "the friend's Martini-Henry is open: the copy's own lever is open, so whoever takes it can pull it shut (101)");
    FLD(b2, MB_OPEN, bool) = false; FLD(b2, MB_POS, float) = 0; FLD(b2, MB_RESET, bool) = false; PlaceLever(b2); frames(0.5, -999);
    check(!open(b1) && pos(b1) == 0, "...shut: shut (101)");
    // your hand on the lever of the gun they hold
    hand->pos = FLD(b1, MB_END, FObj*)->pos; g_gripOn[1] = false; frames(0.05, -999); g_gripOn[1] = true; frames(0.9, 75);
    printf("  (theirs: open %d at %.2f; here: open %d at %.2f; thrown out %d)\n", open(b2), pos(b2), open(b1), pos(b1), g_thrown);
    check(open(b2) && pos(b2) > 0.95f && open(b1) && pos(b1) > 0.95f, "you pull down the lever of the gun in your friend's hand: it opens in both games (101)");
    check(g_thrown == 1 && !FLD(LeverChamber((Il2CppObject*)CompOf(mine->go, &kMartini)) ? (FObj*)LeverChamber((Il2CppObject*)CompOf(mine->go, &kMartini)) : hp, 0x20, bool), "...the hull comes out once, in their game only (101)");
    check(FLD(an, HA_GP, FObj*) == FLD(b1, MB_GPS, FObj*) && g_noGrab > 0 && !g_net.front().mine, "...your hand lies on it, takes nothing else, and the gun stays theirs (101)");
    check(g_theirPart[1].part && g_theirPart[1].glue == 0, "...and they see your hand on the lever (101)");
    { Pose sh[3] = {}; Pose w = ReadPose((Il2CppObject*)FLD(b2, MB_TR, FObj*)); for (int i = 0; i < 3; i++) sh[i] = {w.px, w.py + 0.12f, w.pz, 0, 0, 0, 1}; float was = sh[2].py; for (int i = 0; i < 20; i++) PartHands(sh, 0.02f);
      Vec3 e = FLD(b2, MB_END, FObj*)->pos; float d = fabsf(sh[2].px - e.x) + fabsf(sh[2].py - e.y) + fabsf(sh[2].pz - e.z); check(d < 0.05f && sh[1].py == was, "...right on it, not beside it; the other hand is left alone (101)"); }
    g_gripOn[1] = false; frames(0.6, -999);
    check(!FLD(an, HA_GP, FObj*) && !g_workHand[1].id && ends >= 3 && open(b1) && open(b2) && !g_actItems[4402].theirHand.hand, "you let go: it stays open for both, and nobody's hand is on it (101)");
    FLD((FObj*)LeverChamber((Il2CppObject*)CompOf(mine->go, &kMartini)), 0x20, bool) = true;  // they put a new round in
    hand->pos = FLD(b1, MB_END, FObj*)->pos; g_gripOn[1] = true; frames(0.9, -25);
    check(!open(b2) && pos(b2) == 0 && !open(b1) && pos(b1) == 0, "you pull it up again: shut in both games (101)");
    check(g_thrown == 1, "...the round they put in meanwhile stays in (101)");
    g_gripOn[1] = false; frames(0.4, -999);
    // 1208: pushed shut quickly, and let go of in the same moment (LEVERSHUT_OFF); 30 % of the packets are lost
    { int left = 0, silent = 0, twice = 0;
      for (int i = 0; i < 12; i++) {
          FLD(b1, MB_OPEN, bool) = FLD(b2, MB_OPEN, bool) = true; FLD(b1, MB_POS, float) = FLD(b2, MB_POS, float) = 0.9f; FLD(b1, MB_RESET, bool) = FLD(b2, MB_RESET, bool) = true; PlaceLever(b1); PlaceLever(b2); g_gripOn[1] = false; frames(0.35, -999); for (int k = 0; k < 40 && !(open(b1) && pos(b1) > 0.85f); k++) frames(0.05, -999);  // till the lost packets have told it

          const int was = g_leverShuts; hand->pos = FLD(b1, MB_END, FObj*)->pos; g_gripOn[1] = true; frames(0.03, -999); for (int k = 0; k < 40 && open(b1); k++) frames(0.012, 60 - 8.f * k < -12 ? -12.f : 60 - 8.f * k);
          g_gripOn[1] = false; frames(0.5, -999); for (int k = 0; k < 30 && open(b1); k++) frames(0.05, -999); left += open(b2) || open(b1); silent += g_leverShuts == was; twice += g_leverShuts > was + 1; }
      printf("  (12 times shut and let go: %d stayed open, %d without a sound, %d with two)\n", left, silent, twice);
      check(!left && !silent && !twice, "you push it shut and let go at once: it's shut in both games, and sounds once (101, 1208)"); }
    // both hands on it: whose gun it is
    hand->pos = FLD(b1, MB_END, FObj*)->pos; g_gripOn[1] = true; FLD(b2, MB_IN, FObj*)->held = true; frames(0.6, 75);
    // theirs never moves; with 30 % of the packets lost their word can take a moment, and until then yours does
    { bool never = !open(b2); for (int k = 0; k < 40 && (open(b1) || g_workHand[1].id); k++) { frames(0.05, -999); never &= !open(b2); }
      check(never && !open(b1) && !g_workHand[1].id, "their own hand is on it: yours doesn't move it (101)"); }
    FLD(b2, MB_IN, FObj*)->held = false; g_gripOn[1] = false; frames(0.4, -999);
    // the connection drops in the middle: no hand stays on it
    hand->pos = FLD(b1, MB_END, FObj*)->pos; g_gripOn[1] = true; frames(0.3, 30); bool had = g_actItems[4402].theirHand.hand || !WK.ok; lost = true; frames(0.5, -999);
    check(had && !g_actItems[4402].theirHand.hand, "nothing heard for a while: your friend's lever isn't held any more (101)"); lost = false; g_gripOn[1] = false;
    {   // 0.48: their game takes real hands (LEVERHAND_OFF: the lever was left to those, and nothing was found)
        auto ggWas = GG; auto mgWas = MG; auto typeWas = NA.firearmType; const bool puWas = PU.ok, cfgWas = g_cfg.puppetHands; const uint32_t ppWas = g_peerPuppets; auto gripWas = g_theirGrip[0];
        frames(0.4, -999); g_theirGrip[0] = GripSaid(); GG.ok = PU.ok = g_cfg.puppetHands = true; g_peerPuppets = E.peerSession; MG.offMainGrip = 0x70; NA.firearmType = (Il2CppObject*)&kMartini;
        FObj* main[2]; for (int i = 0; i < 2; i++) { FObj* t = New(&kGO); const Vec3 p = (i ? mine : his)->go->pos; t->pos = {p.x, p.y - 0.02f, p.z - 0.06f}; main[i] = New(&kObj); main[i]->go = t; FLD(CompOf((i ? mine : his)->go, &kMartini), 0x70, FObj*) = main[i]; }
        for (FObj* b : {b1, b2}) FLD(b, MB_OPEN, bool) = FLD(b, MB_RESET, bool) = false, FLD(b, MB_POS, float) = 0, PlaceLever(b);
        auto theirs = [&](bool on) { g_theirGrip[0].id = 4401; g_theirGrip[0].on = on; g_theirGrip[0].at = GripPlace(g_net.front(), (Il2CppObject*)main[0]); g_theirGrip[0].t = NowSec() + 100; };
        theirs(true); hand->pos = FLD(b1, MB_END, FObj*)->pos; frames(0.05, -999); g_gripOn[1] = true; frames(0.9, 75);
        check(open(b1) && open(b2) && pos(b2) > 0.9f, "4810: their hand on the main grip: yours takes the lever all the same, and opens it in both games (101)"); g_gripOn[1] = false; frames(0.4, -999);
        for (FObj* b : {b1, b2}) FLD(b, MB_OPEN, bool) = FLD(b, MB_RESET, bool) = false, FLD(b, MB_POS, float) = 0, PlaceLever(b);
        theirs(false); frames(0.3, -999); hand->pos = main[0]->go->pos; frames(0.05, -999); g_gripOn[1] = true; frames(0.1, -999); check(!g_workHand[1].id, "4811: a free main grip under your hand: that's meant, not the lever (101)"); g_gripOn[1] = false; frames(0.2, -999);
        bool worked = false; LeverPlace(4401, (Il2CppObject*)main[0], &worked); const bool not0 = !worked; FLD(b2, MB_IN, FObj*)->held = true; frames(0.6, -999); for (int k = 0; k < 40 && !worked; k++) frames(0.05, -999), LeverPlace(4401, nullptr, &worked);
        Wr w; w.u8(1); Rd r(w.s); Wr o; uint8_t why = 0; const bool gave = GripGiveDo(g_net.back(), r, 1, o, why); bool dummy = false;
        check(not0 && worked && !gave && why == GI_THEIRS, "4812: their hand works the lever: the main grip isn't free for yours, and the gun isn't handed over (101)");
        check(LeverPlace(4401, (Il2CppObject*)FLD(b1, MB_GPO, FObj*), &dummy) && LeverPlace(4401, (Il2CppObject*)FLD(b1, MB_GPS, FObj*), &dummy) && !LeverPlace(4401, (Il2CppObject*)main[0], &dummy), "4813: the lever's own places are no grips to hold the gun by (101)");
        FLD(b2, MB_IN, FObj*)->held = false; frames(0.4, -999); GG = ggWas; MG = mgWas; NA.firearmType = typeWas; PU.ok = puWas; g_cfg.puppetHands = cfgWas; g_peerPuppets = ppWas; g_theirGrip[0] = gripWas; }
    g_net.clear(); g_actItems.clear(); g_theirLevers.clear(); il2cpp_runtime_invoke = wasInvoke; AC = acWas; WK = WorkApi(); g_workHand[0] = g_workHand[1] = WorkHand();
    for (auto& t : g_theirPart) t = TheirPart();
}
// 82: `own` and `copy` are one grenade in the two games
enum { P_GRAB = 0x40, P_WIG = 0x48, P_MF = 0x50, P_MESH = 0x58, P_POS = 0x60, WG_LIM = 0x20, LM_J = 0x20, LM_R = 0x28, LM_L = 0x30 };
template <class F> static void PullCheck(F& check, FObj* own, FObj* copy) {
    NG.pinGrab = P_GRAB; NG.pinWiggle = P_WIG; NG.pinFilter = P_MF; NG.pinMesh = P_MESH; NG.pinPos = P_POS; NG.gpHands = 0x20; NG.wigLimits = WG_LIM; NG.wigType = (Il2CppObject*)&kWiggle; NG.pinBody = P_T;
    NG.mGetMesh = MI(+[](Il2CppObject* f, const MethodInfo*) { return FLD((FObj*)f, 0x20, Il2CppObject*); }); NG.mSetMesh = MI(+[](Il2CppObject* f, Il2CppObject* m, const MethodInfo*) { FLD((FObj*)f, 0x20, Il2CppObject*) = m; });
    FObj* pins[2]; int k = 0;
    for (FObj* st : {own, copy}) {
        FObj *p = FLD(CompOf(st->go, &kNade), N_SAFETY, FObj*), *gp = New(&kObj), *w = New(&kWiggle), *mf = New(&kObj); pins[k++] = p;
        FLD(p, P_GRAB, FObj*) = gp; FLD(p, P_WIG, FObj*) = w; FLD(w, WG_LIM, Turn2) = {-90, 90}; FLD(p, P_MF, FObj*) = mf; FLD(mf, 0x20, FObj*) = New(&kObj, "straight"); FLD(p, P_MESH, FObj*) = New(&kObj, "bent");
        FLD(p, P_T, FObj*)->pos = st->go->pos;
    }
    auto id = [](uint32_t i, FObj* st, bool mine) { g_net.clear(); g_net.emplace_back(); NetItem& x = g_net.back(); x.id = i; x.mine = mine; x.kind = NK_RIGHT; x.epoch = 2; x.key = (Il2CppObject*)VrbOf(st); };
    g_mySession = 6; E.peerSession = 5; g_haveRemote = true; g_lastRecv = NowSec(); g_netPlayer = (Il2CppObject*)g_player;
    FLD(FLD(pins[0], P_GRAB, FObj*), 0x20, char*) = MkList({g_hand[0]});  // your left hand pulls
    FLD(FLD(pins[0], P_WIG, FObj*), WG_LIM, Turn2) = {40, 45}; FLD(pins[0], P_POS, float) = 0.5f; g_handT[0]->pos = {own->go->pos.x, own->go->pos.y + 0.03f, own->go->pos.z};
    id(911, own, true); WatchNade(g_net.back(), NowSec()); HandEntry e = g_myPull[0].last; bool sent = g_myPull[0].id == 911;
    FLD(FLD(pins[0], P_GRAB, FObj*), 0x20, char*) = MkList({}); int ended = 0;
    for (int i = 0; i < 40; i++) { usleep(5000); double was = g_myPull[0].sentAt; PinsFrame(NowSec()); ended += g_myPull[0].sentAt != was && g_myPull[0].last.flags & PF_END; }
    check(sent && e.kind == PK_PIN && e.hand == 1 && ended == 3 && !g_myPull[0].id, "you pull a pin: said while you pull, and a few times that you let go (82)");
    // ...the friend's game
    auto give = [&](HandEntry x) { char buf[12 + sizeof(x)]; memcpy(buf, "H3J1", 4); memcpy(buf + 4, &E.peerSession, 4); memcpy(buf + 8, &g_netLevel, 4); memcpy(buf + 12, &x, sizeof(x)); OnPartPacket(buf, sizeof(buf)); };
    id(911, copy, false); Turn2& ring = FLD(FLD(pins[1], P_WIG, FObj*), WG_LIM, Turn2); FObj* mf = FLD(pins[1], P_MF, FObj*);
    double t0 = NowSec(); if (sent) for (int i = 0; i < 60; i++) { give(e); PinsFrame(NowSec()); usleep(5000); }
    check(fabsf(ring.lo - 40) < 1 && fabsf(ring.hi - 45) < 1, "your friend sees its ring turned to your finger (82)");
    check(FLD(mf, 0x20, FObj*)->name == "bent", "...and the pin bent as it comes out (82)");
    Pose sh[3] = {}; for (Pose& s : sh) s = {copy->go->pos.x, copy->go->pos.y + 0.2f, copy->go->pos.z, 0, 0, 0, 1}; for (int i = 0; i < 20; i++) PartHands(sh, 0.02f);
    check(fabsf(sh[1].py - copy->go->pos.y - 0.03f) < 0.005f && fabsf(sh[2].py - copy->go->pos.y - 0.2f) < 1e-4f, "...with your hand right on it (82)");
    e.flags = PF_END; if (sent) give(e); usleep(5000); PinsFrame(NowSec());
    check(g_theirPulls.empty() && ring.lo == -90 && ring.hi == 90 && FLD(mf, 0x20, FObj*)->name == "straight", "you let go of it halfway: its ring hangs free again, the pin is as it was (82)");
    for (auto& t : g_theirPart) t = TheirPart(); g_net.clear(); g_myPull[0] = MyPull(); (void)t0;
}
// 0.48: the pin the friend pulled out of the grenade YOU hold, for both; and a pin that hangs from its ring
static FClass kPinJoint{"HingeJoint"}, kPinCap{"CapsuleCollider"}, kPinGp{"GrabPoint"};
static decltype(il2cpp_runtime_invoke) g_ptInvoke = nullptr;
static bool g_ptClosed = false;
static FObj* g_ptMade = nullptr;
static Il2CppObject* PinTakeInvoke(const MethodInfo* m, void* self, void** a, Il2CppObject** exc) {
    static struct { void* k; void* mon; union { bool b; Vec3 v; }; } box; *exc = nullptr;
    if (m && m == NG.mAxis) { box.v = {1, 0, 0}; return (Il2CppObject*)&box; }            // Joint.axis
    if (m && m == NG.mCenter) { box.v = {0, 0, -0.0105f}; return (Il2CppObject*)&box; }     // CapsuleCollider.center
    if (m && m == MG.mButton) { box.v = {}; box.b = g_ptClosed && *(int*)a[0] == 5 && *(int*)a[1] == 1; return (Il2CppObject*)&box; }  // the right hand's grip
    return g_ptInvoke(m, self, a, exc);
}
static FObj* PulledPin() {  // its root with the ring; the pin itself, on a hinge; a grab point
    FObj *root = New(&kGO, "PinOut"), *pin = New(&kGO, "Pin"), *j = New(&kPinJoint), *c = New(&kPinCap), *gp = New(&kPinGp);
    pin->pos = {0, 0, 0.009f}; j->go = c->go = pin; pin->comps = {j, c}; root->kids = {pin}; root->slide = pin; gp->go = root; root->comps = {gp}; FLD(gp, 0x20, char*) = MkList({}); return root;
}
template <class F> static void PinTakeTest(F& check) {
    auto ngWas = NG; auto mgWas = MG; auto hWas = H; auto smWas = g_smooth[2]; auto netWas = g_netLevel; auto pWas = g_netPlayer; auto htWas = g_handT[1]->pos; g_ptInvoke = il2cpp_runtime_invoke; il2cpp_runtime_invoke = PinTakeInvoke;
    NG = {}; NG.k[ND_HAND] = {(Il2CppObject*)&kNade, N_DONE, N_SOURCE, 0, 0, MI(90), nullptr}; NG.ok = true;
    NG.safetyPin = N_SAFETY; NG.spoonPin = N_SPOONPIN; NG.cap = N_CAP; NG.spoonT = N_SPOON; NG.ribbonOn = N_RIBBON; NG.ribbonOff = N_RIBBON2; NG.lit = N_LIT; NG.timer = N_TIMER; NG.impact = N_IMPACT; NG.spoonGone = N_SPOONGONE; NG.spoonRot = N_SPOONROT; NG.ribbonGone = N_RIBBONGONE;
    NG.pinPulled = NG.capGone = P_PULLED; NG.pinIn = NG.capOn = P_IN; NG.pinOut = NG.capOff = P_OUT; NG.pinGrab = P_GRAB; NG.pinBody = P_T; NG.gpHands = 0x20; NG.gpType = (Il2CppObject*)&kPinGp; NG.handSide = 0x20; NG.jointType = (Il2CppObject*)&kPinJoint; NG.capType = (Il2CppObject*)&kPinCap; NG.mAxis = MI(2501); NG.mCenter = MI(2502);
    MG.tried = true; MG.inputType = (Il2CppObject*)&kObj; { static FObj* in = New(&kObj); MG.input = il2cpp_gchandle_new((Il2CppObject*)in, false); } MG.mButton = MI(2503);
    H.componentType = (Il2CppObject*)&kObj; H.mInstantiate = MI(+[](Il2CppObject* o, const MethodInfo*) -> Il2CppObject* { FObj *r = New(&kGO, ((FObj*)o)->name.c_str()); r->active = false; if (FObj* s = ((FObj*)o)->slide) { FObj* k = New(&kGO, s->name.c_str()); k->pos = s->pos; r->slide = k; r->kids = {k}; } g_ptMade = r; return (Il2CppObject*)r; });
    H.mDestroyImmediate = MI(+[](Il2CppObject* o, const MethodInfo*) { FObj* x = (FObj*)o; if (x->k == &kGO) Kill(x); else x->cached = nullptr; });
    g_mySession = 6; E.peerSession = 5; g_havePeer = g_haveRemote = true; g_lastRecv = NowSec(); g_netPlayer = (Il2CppObject*)g_player; g_netLevel = g_pinsLevel = 7; g_net.clear(); g_heldPins.clear(); g_shownPins.clear(); M.out.clear();
    FObj *own = MakeItem("Item_Nade", {25, 0, 1}, 0), *copy = MakeItem("Item_Nade", {26, 0, 1}, 0), *outs[2]; int k = 0;
    for (FObj* st : {own, copy}) { FObj *p = FLD(CompOf(st->go, &kNade), N_SPOONPIN, FObj*), *gp = New(&kPinGp); gp->go = New(&kGO); gp->go->pos = VAdd(st->go->pos, {0.03f, 0.1f, 0}); FLD(p, P_GRAB, FObj*) = gp; outs[k] = FLD(p, P_OUT, FObj*) = PulledPin(); outs[k++]->active = false; FLD(p, P_T, FObj*)->pos = VAdd(st->go->pos, {0, 0.1f, 0}); }
    auto id = [](FObj* st, bool mine) { g_net.clear(); g_net.emplace_back(); NetItem& x = g_net.back(); x.id = 912; x.mine = x.heldLocal = mine; x.kind = NK_RIGHT; x.epoch = 2; x.key = (Il2CppObject*)VrbOf(st); };
    auto said = [&]() { std::string s; for (auto& m : M.out) if ((uint8_t)m.data[0] == NM_PIN) s = m.data; M.out.clear(); return s; };
    // your game: the friend's right hand (a made one, side 3) has the pin out of the grenade in your hand
    id(own, true); WatchNade(g_net.back(), NowSec()); g_smooth[2] = {25, 0.1f, 1, 0, 0, 0, 1};
    FObj *pin = FLD(CompOf(own->go, &kNade), N_SPOONPIN, FObj*), *made = New(&kObj); FLD(made, 0x20, int) = 3; FLD(CompOf(outs[0], &kPinGp), 0x20, char*) = MkList({made}); outs[0]->active = true; FLD(pin, P_PULLED, bool) = true; g_ptMade = nullptr;
    WatchNade(g_net.back(), NowSec()); PinsFrame(NowSec()); std::string say = said(); FObj* here = g_ptMade;
    check(here && !Live(outs[0]) && g_shownPins.size() == 1 && g_shownPins[0].given && g_heldPins.empty() && say.size() > 20 && (uint8_t)say[14] == 3, "your friend pulls the pin of the grenade you hold: it's in their hand, not falling out of it, and they're told so (82, 4850)");
    // it hangs from its ring and swings
    auto tip = [&]() { FObj* p = here ? here->slide : nullptr; return p ? QRot(p->rot, {0, 0, -1}) : Vec3{}; };
    double t = NowSec(); for (int i = 0; i < 260; i++) { t += 0.011; g_lastRecv = NowSec(); PinsFrame(t); } const Vec3 still = tip(); float far = 0;
    for (int i = 0; i < 20; i++) { t += 0.011; g_smooth[2].pz += 0.02f; if (here) here->slide->pos = VAdd(here->pos, {0, 0, 0.009f}); PinsFrame(t); far = fmaxf(far, fabsf(tip().z)); }
    printf("  (the pin on its ring: at rest %.2f %.2f %.2f, swung %.2f)\n", still.x, still.y, still.z, far); check(here && still.y < -0.97f && far > 0.3f && far < 1.01f, "a pin that's out hangs down from its ring, and swings when the hand moves (82, 4851)");
    { const bool seen = here && here->active; g_friendHidden = true; PinsFrame(t += 0.011); const bool hid = here && !here->active; g_friendHidden = false; g_smooth[2].px += 2; PinsFrame(t += 0.011);
      check(seen && hid && Live(here) && here->active && fabsf(here->pos.x - g_smooth[2].px) < 0.1f, "2375: your friend bursts with a pin in their hand: it goes with them, and is in their hand when they're back (W9)"); g_smooth[2].px -= 2; PinsFrame(t += 0.011); }
    // the friend's game: theirs is a copy; the hand is their own
    const auto keep = g_shownPins; g_shownPins.clear(); id(copy, false); g_ptMade = nullptr; g_ptClosed = true; g_handT[1]->pos = {3, 1, 3};
    if (!say.empty()) ReadMessage(say); PinsFrame(NowSec()); g_handT[1]->pos = {4, 1, 3}; for (int i = 0; i < 5; i++) PinsFrame(NowSec() + i * 0.011); FObj* mine = g_ptMade; const std::string none = said();
    check(mine && Live(mine) && mine->active && fabsf(mine->pos.x - 4) < 0.1f && none.empty(), "...in the friend's own game it's in the hand they pulled it with (82, 4852)");
    g_ptClosed = false; PinsFrame(NowSec() + 0.06); const std::string gone = said(); const bool falls = !g_shownPins.empty() && g_shownPins[0].looseAt > 0;
    while (!g_shownPins.empty()) DropShownPin(0); g_shownPins = keep; if (!gone.empty()) ReadMessage(gone);
    check(falls && !gone.empty() && !g_shownPins.empty() && g_shownPins[0].looseAt > 0, "...they open it: it falls, for both (82, 4853)");
    while (!g_shownPins.empty()) DropShownPin(0);
    {   // ---- 4861, 4862: HOVERBUZZ_OFF
        auto itWas = IT; auto bWas = orig_HapticBuzz; static int shakes; shakes = 0; orig_HapticBuzz = [](Il2CppObject*, float, float, int, const MethodInfo*) { shakes++; };
        IT.offHover = O_HOVER; IT.offHoverWas = 0x88; IT.offHoldInteractable = O_HOLD_IN; FObj *hand = g_hand[1], *thing = New(&kInter), *in0 = FLD(hand, O_HOLD_IN, FObj*); thing->go = New(&kGO, "Thing"); FLD(hand, O_HOLD_IN, FObj*) = nullptr; g_held[1].vrb = nullptr; g_lastRecv = NowSec();
        auto flip = [&](bool on) { FLD(hand, O_HOVER, FObj*) = on ? thing : nullptr; FLD(hand, 0x88, FObj*) = on ? nullptr : thing; hk_HapticBuzz(nullptr, on ? 0.2f : 0.1f, 0.05f, 2, nullptr); };
        for (int i = 0; i < 20; i++) { flip(!(i & 1)); usleep(50000); } const int flaps = shakes; shakes = 0; FLD(hand, O_HOVER, FObj*) = FLD(hand, 0x88, FObj*) = nullptr; for (int i = 0; i < 5; i++) hk_HapticBuzz(nullptr, 0.2f, 0.05f, 2, nullptr); const int others = shakes; usleep(200000); shakes = 0; flip(true); usleep(200000); flip(false);
        printf("  (on and off ten times: it shook %d times)\n", flaps); check(flaps >= 1 && flaps <= 3, "your hand trembles on and off a thing: that shakes the controller once, not each time (29, 4861)"); check(others == 5 && shakes == 2, "...what else shakes it still does, and a thing you reach for as ever (29, 4862)");
        FLD(hand, O_HOLD_IN, FObj*) = in0; IT = itWas; orig_HapticBuzz = bWas; }
    g_net.clear(); M.out.clear(); NG = ngWas; MG = mgWas; H = hWas; g_smooth[2] = smWas; g_netLevel = netWas; g_netPlayer = pWas; g_handT[1]->pos = htWas; il2cpp_runtime_invoke = g_ptInvoke; Kill(own->go); Kill(copy->go);
}
