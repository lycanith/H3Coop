// Fourth scenario of net_test ("parts"): the host has a pistol with a scope on it
// A fixed part is another body of the gun's group (VirtualRigidbody.Affix)

static void FixTo(FObj* part, FObj* gun) {
    FObj *gv = VrbOf(gun), *pv = VrbOf(part);
    NewGroup({gv, pv});
}
static void TakeOff(FObj* part) {
    FObj* comp = FLD(VrbOf(part), O_VRB_PARENT, FObj*); if (!comp) return;
    FLD(comp, O_COMP_CHILDREN, char*) = MkList({FLD(comp, O_COMP_ROOT, FObj*)}); FLD(VrbOf(part), O_VRB_PARENT, FObj*) = nullptr;
}
static bool HasPart(FObj* vrb) {
    FObj* c = FLD(vrb, O_VRB_PARENT, FObj*); char* l = c ? FLD(c, O_COMP_CHILDREN, char*) : nullptr;
    for (int i = 0; l && i < *(int*)(l + 0x18); i++) if (FObj* ch = ((FObj**)(*(char**)(l + 0x10) + 0x20))[i]) if (ch->go && ch->go->name == "Item_Scope" && ch != vrb) return true;
    return false;
}

static std::vector<FObj*> g_touchFirst;  // what else is in the bunch that touches, before the one touching
static Vec3 g_madeRoundAt = {};
static int g_ownLoads = 0;  // the game's own RoundLoadTrigger.OnTriggerEnter ran
static bool PartsInvoke(const MethodInfo* m, void* self, void** a, Il2CppObject** out) {
    if (!LD.ok) return false;
    if (m == LD.mGetRounds) { FObj* r = CompOf(((FObj*)a[0])->go, &kRoundC); std::vector<FObj*> v = g_touchFirst; if (r) v.push_back(r); *out = (Il2CppObject*)MkList(v); return true; }
    if (m == LD.mMakeRound) {
        g_madeRoundAt = *(Vec3*)a[1]; FObj* st = MakeItem("Item_Round", *(Vec3*)a[1], 0); FObj* r = CompOf(st->go, &kRoundC);
        FLD(r, O_ROUND_DATA, FObj*) = (FObj*)a[0]; *out = (Il2CppObject*)r; return true;
    }
    if (m == LD.mTryLoad) {  // one round in the chamber; the round object is destroyed
        static struct { uint8_t h[0x10]; bool v; } res; FObj *go = ((FObj*)self)->go, *r = (FObj*)a[0];
        if (FObj* mg = CompOf(go, &kMagazine)) {  // Magazine.TryLoad: not while the one before it slides in
            FObj* sl = FLD(mg, O_MAG_SLIDE, FObj*); res.v = !FLD(sl, O_SLIDE_ON, bool) && MagRounds(go) < 7 && !FLD(r, O_ROUND_LOADED, bool);
            if (res.v) { SetMagRounds(go, MagRounds(go) + 1); FLD(sl, O_SLIDE_ON, bool) = true; FLD(sl, O_SLIDE_AT, double) = NowSec(); FLD(r, O_ROUND_LOADED, bool) = true; Kill(r->go); }
            *out = (Il2CppObject*)&res; return true;
        }
        res.v = ChamberCount(go) == 0 && !FLD(r, O_ROUND_LOADED, bool);
        if (res.v) { SetChamber(go, FLD(r, O_ROUND_DATA, FObj*)); FLD(r, O_ROUND_LOADED, bool) = true; Kill(r->go); }
        *out = (Il2CppObject*)&res; return true;
    }
    return false;
}

static int Seen(const char* def) { int n = 0; for (auto* st : g_world) if (Live(st) && st->go->active && FLD(st, O_ST_DEF, FObj*)->name == def) n++; return n; }

static int Parts(bool host, double secs) {
    NA.roundType = (Il2CppObject*)&kRoundC; NA.offRoundLoaded = O_ROUND_LOADED; NA.offAssetRef = O_DEF_REF;
    FLD(Def("Item_Scope"), O_DEF_REF, Il2CppString*) = MkStr("scope");
    LD.type = (Il2CppObject*)&kTrig; LD.offMulti = 0x20; LD.offData = O_ROUND_DATA; LD.mGetRounds = MI(50); LD.mTryLoad = MI(51); LD.mMakeRound = MI(52); LD.ok = true;
    LD.Mag = (Il2CppClass*)&kMagazine; LD.offTarget = O_TRIG_TARGET; LD.offUnder = O_REF_UNDER; LD.offMagSlide = O_MAG_SLIDE; LD.offSlidePlaying = O_SLIDE_ON; g_magTrig = true;
    FObj *mag = host ? MakeItem("Item_Mag", {3, 0.5f, 3}, 0) : nullptr, *m[3] = {}; int magAsked = 0, magOwn = -1;
    orig_LoadTrigger = [](Il2CppObject*, Il2CppObject*, const MethodInfo*) { g_ownLoads++; };
    IT.mIsChildOf = MI(+[](Il2CppObject*, Il2CppObject*, const MethodInfo*) { return false; });
    auto touch = [&](FObj* gun, FObj* round) { hk_LoadTrigger((Il2CppObject*)CompOf(gun->go, &kTrig), (Il2CppObject*)CompOf(round->go, &kInter), nullptr); };
    auto scopesShared = [&]() { int n = 0; for (auto& x : g_net) n += Live((FObj*)x.key) && ((FObj*)x.key)->go->name == "Item_Scope"; return n; };
    FObj *gun = Find("Item_Pistol"), *scope = nullptr, *r1 = nullptr, *r2 = nullptr;
    if (host) { scope = MakeItem("Item_Scope", {1, 0.1f, 1}, 0); FixTo(scope, gun); }
    double start = NowSec(); int phase = 0;
    double doubled = 0, longest = 0, last = NowSec(); bool flicker2 = false, sharedAtFlicker = false, sawOne = false, offSeen = false, loneSeen = false, folded = false;
    FObj* r3 = nullptr; bool full3 = false, refilled3 = false; bool heldBlocked = false, lyingFree = false, in1 = false, kept2 = false, chamber = false, hostAgain = false, orphanOk = true; int madeUp = 0, ownAt = -1;
    bool mixedOwn = false, atPlace = false; Vec3 r1At = {};
    PartnerStub(); PT.tried = true; bool asked120 = false; int done120 = 0, result120 = -1; uint32_t bytes120 = 0;  // 120: a request to the friend's gun, over the lossy line
    while (NowSec() - start < secs) {
        double t = NowSec() - start;
        if (!host && !g_havePeer) g_havePeer = ResolvePeer();
        Receive();
        if (g_havePeer) {
            static uint32_t seq = 0; StatePacket sp = {}; memcpy(sp.magic, "H3C1", 4); sp.version = kProtocol; sp.seq = ++seq; sp.sceneHash = 7;
            SendNoLoss(&sp, sizeof(sp));
        }
        SendEvents(false);
        g_smooth[1] = {-0.3f, 1.2f, 0.4f, 0, 0, 0, 1}; g_smooth[2] = {0.3f, 1.2f, 0.4f, 0, 0, 0, 1};
        if (host) {
            if (mag) { FObj* sl = FLD(CompOf(mag->go, &kMagazine), O_MAG_SLIDE, FObj*); if (FLD(sl, O_SLIDE_ON, bool) && NowSec() - FLD(sl, O_SLIDE_AT, double) > 0.4) FLD(sl, O_SLIDE_ON, bool) = false; }
            if (phase == 6 && t > 7.6 && !FLD(g_hand[1], O_HOLD, FObj*)) Grab(1, mag);
            if (phase == 0 && t > 0.3) Hover(1, gun);
            if (phase == 0 && t > 0.5) { phase = 1; Grab(1, gun); }
            if (phase == 1 && t > 2.0) { phase = 2; Drop(1); TakeOff(scope); }        // dropped: apart for a frame...
            else if (phase == 2) { phase = 3; FixTo(scope, gun); }                     // ...and together again
            if (phase == 3 && t > 3.0) { phase = 4; TakeOff(scope); Grab(0, scope); }  // taken off by hand
            if (phase == 4 && t > 4.0) { phase = 5; Drop(0); FixTo(scope, gun); }      // and put on again
            if (phase == 5 && t > 5.2) { phase = 6; folded = scopesShared() == 0; gun->go->pos = {1, 0, 1.5f}; NetMarkActive(gun); VrbOf(gun)->ammo = 3; }  // a new snapshot: the friend's copy is made anew
            if (phase == 6 && t > 9.2) { phase = 7; chamber = ChamberCount(gun->go) == 1; hostAgain = Seen("Item_Scope") == 1 && Live(scope) && Seen("Item_Pistol") == 1; }
            if (phase == 6 && t > 7.2 && ownAt < 0) if (FObj* c = Find("Item_Round")) if (NetItem* n = NetByKey((Il2CppObject*)VrbOf(c))) if (!n->mine) { touch(gun, c); ownAt = g_ownLoads; Vec3 g = gun->go->pos; atPlace = fabsf(g_madeRoundAt.x - g.x - 0.1f) < 0.02f && fabsf(g_madeRoundAt.y - g.y - 0.05f) < 0.02f;
                // a round of ours in one bunch with a copy of theirs, into a gun of ours
                FObj *g2 = MakeItem("Item_Pistol", {5, 1, 5}, 0), *own = MakeItem("Item_Round", {5, 1, 5.1f}, 0); g_touchFirst = {CompOf(own->go, &kRoundC)}; touch(g2, c); g_touchFirst.clear(); mixedOwn = ChamberCount(g2->go) == 1 && !Live(own) && Live(c); Kill(g2->go); if (Live(own)) Kill(own->go); }
        } else {
            for (FObj* o : g_orphans) { hk_StorableStart((Il2CppObject*)o, nullptr); g_newItems.clear(); }
            if (!g_orphans.empty()) { madeUp = (int)g_orphans.size(); g_orphans.clear(); for (auto& n : g_net) if (n.mine && ((FObj*)n.key)->go->name == "Item_Scope") orphanOk = false; }
            if (phase == 0 && t > 4.6) { phase = 1; Grab(0, Find("Item_Knife")); g_handT[0]->pos = {1, 0, 1.2f}; g_orphan = true; }
            if (phase == 1 && t > 6.2) { phase = 2; Drop(0); g_handT[0]->pos = {-0.3f, 1.2f, 0.4f}; r1 = MakeItem("Item_Round", {0, 1, 0}, 0); r2 = MakeItem("Item_Round", {0, 1, 0.1f}, 0); Grab(1, r1); }
            if (phase == 2 && t > 6.6) { phase = 3; FObj *p = Find("Item_Pistol"), *spent = MakeItem("Item_Round", {0, 1, 0.3f}, 0); r1At = {p->go->pos.x + 0.1f, p->go->pos.y + 0.05f, p->go->pos.z}; r1->go->pos = r1At;
                FLD(CompOf(spent->go, &kRoundC), O_ROUND_DATA, FObj*) = MkRound(true); g_touchFirst = {CompOf(spent->go, &kRoundC)}; touch(p, r1); touch(p, r1); g_touchFirst.clear(); Kill(spent->go); }
            if (phase == 3 && t > 7.6) { phase = 4; in1 = !Live(r1) && !FLD(g_hand[1], O_HOLD, FObj*); Drop(1); Grab(1, r2); }
            if (phase == 4 && t > 8.0) { phase = 5; touch(Find("Item_Pistol"), r2); }
            if (phase == 6 && t > 10.0) {  // 68/99: the pistol lies there: your hand takes the round out of its copy's chamber, as the game does
                phase = 7; Drop(1); FObj* p = Find("Item_Pistol"); full3 = p && ChamberCount(p->go) == 1;
                SetChamber(p->go, nullptr); r3 = MakeItem("Item_Round", p->go->pos, 0); FLD(CompOf(r3->go, &kRoundC), O_ROUND_DATA, FObj*) = MkRound(false);
                hk_StorableStart((Il2CppObject*)r3, nullptr); g_newItems.clear(); Grab(1, r3, true);
            }
            if (phase == 7 && t > 10.1) if (FObj* p = Find("Item_Pistol")) refilled3 |= ChamberCount(p->go) != 0;
            if (phase == 5 && t > 9.0) { phase = 6; kept2 = Live(r2) && FLD(g_hand[1], O_HOLD, FObj*) == r2; }
            if (!magAsked && t > 9.2) if (FObj* c = Find("Item_Mag")) {  // 66/67: three rounds one right after another into the magazine the friend holds
                for (int i = 0; i < 3; i++) { m[i] = MakeItem("Item_Round", {0, 1, 0.5f + 0.1f * i}, 0); InterOf(m[i])->held = true; touch(c, m[i]); }
                magAsked = (int)g_loadAsks.size(); FObj* own = MakeItem("Item_Pistol", {6, 1, 6}, 0); int was = g_ownLoads; touch(own, m[2]); magOwn = g_ownLoads - was; g_ownLoads = was; Kill(own->go);
            }
            if (!asked120 && t > 1.0) asked120 = PartnerStubAsk(nullptr, nullptr, nullptr, true) != 0;
            int s = Seen("Item_Scope"); double now = NowSec();
            doubled = s > 1 ? doubled + now - last : 0; last = now; if (doubled > longest) longest = doubled;
            if (t > 1.0 && t < 2.6) { sawOne |= s == 1; flicker2 |= s > 1; sharedAtFlicker |= scopesShared() > 0; }
            if (FObj* p = Find("Item_Pistol")) {  // with its scope on, the hand finds the group, not the pistol
                if (t > 1.5 && t < 1.6) heldBlocked = HasPart(VrbOf(p)) && !GrabAllowed(p) && !CanReach(p);
                if (t > 2.5 && t < 2.6) lyingFree = HasPart(VrbOf(p)) && GrabAllowed(p) && CanReach(p);
            }
            if (t > 3.2 && t < 3.7) { loneSeen |= s == 1 && scopesShared() == 1; }
        }
        for (int h = 0; h < 2; h++) if (FObj* st = FLD(g_hand[h], O_HOLD, FObj*)) if (Live(st)) st->go->pos = {g_handT[h]->pos.x, g_handT[h]->pos.y, g_handT[h]->pos.z + 0.1f};
        if (scope && HasPart(VrbOf(gun))) scope->go->pos = {gun->go->pos.x, gun->go->pos.y + 0.1f, gun->go->pos.z};
        ItemsFrame((Il2CppObject*)g_player, 7, true, 0.011f);
        PartnerFrame(NowSec());
        MsgPump();
        usleep(11000);
    }
    int failures = 0;
    auto check = [&](bool ok, const char* what) { printf("  %-66s %s\n", what, ok ? "OK" : "FAIL"); if (!ok) failures++; };
    printf("%s (parts): restores %d, shared items %d, scopes %d, longest doubled %.2f s\n", host ? "host" : "join", g_restores, (int)g_net.size(), Seen("Item_Scope"), longest);
    PartnerStubAsk(&done120, &result120, &bytes120, false);
    if (host) {
        check(done120 == 1, "the friend asks for something to be done to the pistol in your hand: done once (120)");
        check(folded, "a scope put on again: part of the gun, no item of its own any more");
        check(hostAgain, "one pistol, one scope");
        check(chamber, "the friend's round is in the pistol's chamber, once");
        check(ChamberCount(gun->go) == 0, "the friend takes that round out by hand: this pistol's chamber is empty (68/99)");
        check(atPlace, "...made where the friend had it, not in the middle of the trigger (66)");
        check(mixedOwn, "a round of yours among the friend's goes into your own gun, theirs doesn't (66)");
        check(MagRounds(mag->go) == 3, "three rounds one right after another into the magazine you hold: all three go in (66/67)");
        check(ownAt == 0, "a copy of the friend's round isn't loaded by this game itself");
    } else {
        check(asked120 && result120 >= PA_YES && bytes120 == 42, "you ask for it: the yes comes back with what it says (120)");
        check(heldBlocked, "a pistol with a scope on it, in the host's hand: can't be grabbed");
        check(lyingFree, "...put down, it can, from a distance too");
        check(sawOne && !flicker2, "dropped, the scope off for a moment: never two scopes here");
        check(!sharedAtFlicker, "...and it didn't become an item of its own");
        check(loneSeen, "the host takes the scope off: one here too, on its own");
        check(longest < 0.6 && Seen("Item_Scope") == 1, "scope back on, the gun's copy made anew: one scope");
        check(madeUp && orphanOk, "a scope that belongs to the friend's gun isn't shared as yours");
        check(in1, "your round into the friend's gun, behind a spent one: used up, out of your hand");
        check(kept2, "...a second one doesn't go in: you keep it");
        check(magAsked == 3 && !Live(m[0]) && !Live(m[1]) && !Live(m[2]), "three rounds right after another into the friend's magazine: each used up (66/67)");
        check(magOwn == 0, "...and one that's on its way there doesn't go into your own gun too (66/67)");
        check(full3 && !refilled3 && Live(r3), "you take the round out of the friend's pistol: yours, and the copy isn't filled again (68/99)");
        check(g_ownLoads == 0, "...and this game never loads the copy by itself");
    }
    printf(failures ? "SOME FAILED\n" : "ALL OK\n");
    _exit(failures ? 1 : 0);
}