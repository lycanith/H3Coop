// Part of "units": the magazine of the gun the other one holds, pulled out and pushed in (120, src/partmag.inc)
#if __has_include("../src/puppet.inc")
static void TestPuppet(int h, FObj* gp) { Pup& p = g_pup[h]; p.on = gp; p.ih = (Il2CppObject*)(gp ? g_hand[h] : nullptr); FreeHandle(p.gp); p.gp = gp ? il2cpp_gchandle_new((Il2CppObject*)gp, false) : 0; }
static void TestMyPuppet(int h, uint32_t gun) { g_myPup[h].want = gun != 0; g_myPup[h].gun = gun; g_myPup[h].offAt = -1e9; }
#else
static void TestPuppet(int h, FObj* gp) { g_noPuppet[h] = (Il2CppObject*)gp; }
static void TestMyPuppet(int h, uint32_t gun) { g_noMyPuppet[h] = gun; }
#endif
static FClass kMagRel{"MagazineRelease"}, kMagRelTrig{"MagazineReleaseTrigger"};
static void MagTest(const std::function<void(bool, const char*)>& check) {
    enum { GRIP = 1931, SETG, TIMER, POSE, FITS, TYPE, COMPOUND, ROOT, GRAB, PRESSED, BUTTON, HASINT = 1961, BLEND = 1962 }; static int wellSides; wellSides = 3; static FObj* pressId; pressId = nullptr; static float press; press = 0;
    static bool grip, fits, taped; static bool pushed, button; pushed = button = false; static int sideGrabs; grip = false; fits = true; taped = false; sideGrabs = 0;
    static decltype(il2cpp_runtime_invoke) was; was = il2cpp_runtime_invoke;
    auto ptWas = PT; auto mgWas = MG; auto holdIn = IT.offHoldInteractable; Vec3 hand0Was = g_hand[0]->pos; FObj *hand = g_hand[1], *goWas = hand->go; Vec3 handWas = hand->pos, htWas = g_handT[1]->pos; auto playerWas = g_netPlayer; auto h0 = g_held[0], h1 = g_held[1]; auto levelWas = g_netLevel; double sinceWas = g_playerSince;
    FObj *hp = New(&kTr); FLD(hand, 0x30, FObj*) = hp; hand->go = nullptr; hand->rot = {0, 0, 0, 1}; Drop(0); Drop(1);
    PT.tried = PT.ok = true; PT.offHover = 0x30; PT.offAnimator = 0; PT.offNoGrab = 0; PT.mGrip = MI(GRIP); PT.mTrigger = nullptr; PT.mSetGrab = nullptr; PT.mTimerSet = nullptr;
    IT.offHoldInteractable = O_HOLD_IN; g_netPlayer = (Il2CppObject*)g_player; g_held[0] = {}; g_held[1] = {};
    MG = {}; MG.tried = MG.ok = true; MG.offInternal = 0x68; MG.offGps = 0x70; MG.offGp = 0x20;
    MG.mPose = MI(POSE); MG.mFits = MI(FITS); MG.mType = MI(TYPE); MG.mCompound = MI(COMPOUND); MG.mRoot = MI(ROOT); MG.mGrab = MI(GRAB);
    FObj* input = New(&kObj); MG.relOk = true; MG.relType = (Il2CppObject*)&kMagRel; MG.trigType = (Il2CppObject*)&kMagRelTrig; MG.inputType = (Il2CppObject*)&kObj; MG.offRelWell = 0x28; MG.offRelGrab = 0x38; MG.offRelSides = 0x3c; MG.offTrigWell = 0x20; MG.offWellHeld = 0x29; MG.offFirearm = 0x30; MG.offMainGrip = 0x20;
    MG.mPressed = MI(PRESSED); MG.mButton = MI(BUTTON); MG.input = il2cpp_gchandle_new((Il2CppObject*)input, false);
    il2cpp_runtime_invoke = [](const MethodInfo* m, void* self, void** a, Il2CppObject** exc) -> Il2CppObject* {
        static struct { void* k; void* mon; union { bool v; float p[7]; }; } box = {};
        auto yes = [&](bool v) { *exc = nullptr; box.v = v; return (Il2CppObject*)&box; };
        if (m == PT.mGrip) return yes(grip && self == g_hand[1]);
        if (m == MG.mPressed) return yes(pushed);
        if (m == MG.mButton) return yes(button && *(int*)a[0] == 0 && *(int*)a[1] == 1);
        if (MG.mHasInt && m == MG.mHasInt) { *(int*)a[1] = 0; *(int*)a[2] = wellSides; return yes(true); }
        if (MG.mBlend && m == MG.mBlend) { *exc = nullptr; if ((FObj*)a[0] == pressId) press = *(float*)a[1]; return nullptr; }
        if (m == MG.mFits) return yes(fits);
        if (m == MG.mCompound) return yes(taped);
        if (m == MG.mType) { *exc = nullptr; return (Il2CppObject*)self; }
        if (m == MG.mRoot) { *exc = nullptr; FObj* g = ((FObj*)self)->go; return (Il2CppObject*)CompOf(CompOf(g, &kInter) ? g : g->go, &kInter); }
        if (m == MG.mPose) { *exc = nullptr; float t = *(float*)a[0], p[7] = {0, -0.1f - 0.08f * (1 - t), 0, 0, 0, 0, 1}; memcpy(box.p, p, sizeof(p)); return (Il2CppObject*)&box; }
        if (m == MG.mGrab) { *exc = nullptr; sideGrabs++; Grab(self == g_hand[1], CompOf(((FObj*)a[0])->go, &kStorable), true); return nullptr; }
        return was(m, self, a, exc);
    };
    g_havePeer = g_haveRemote = true; g_lastRecv = NowSec(); g_mySession = 6; E.peerSession = 5; g_netLevel = 7;
    FObj *gun, *mag, *gun2, *mag2, *mine, *copy;
    auto kill = [&]() { for (FObj* o : {gun, mag, gun2, mag2, mine, copy}) if (Live(o)) Kill(o->go); };
    auto setup = [&]() {
        Drop(0); Drop(1); grip = pushed = button = false; g_magTheir[0] = {}; g_magTheir[1] = {}; g_held[0] = {}; g_held[1] = {}; g_magIn[0] = {}; g_magIn[1] = {}; g_magSlide[0] = {}; g_magSlide[1] = {}; g_magSlideTheir[0] = {}; g_magSlideTheir[1] = {}; g_magGifts.clear(); g_magOut[0] = {}; g_magOut[1] = {}; g_magOff[0] = {}; g_magOff[1] = {}; g_partnerReqs.clear(); EndHold(1, PE_GONE, NowSec());
        gun = MakeItem("Item_Pistol", {500, 1, 0}, 0); mag = MakeItem("Item_Mag", {500, 0.9f, 0}, 0); gun2 = MakeItem("Item_Pistol", {520, 1, 0}, 0); mag2 = MakeItem("Item_Mag", {520, 0.9f, 0}, 0);
        mine = MakeItem("Item_Mag", {500, 0.5f, 0}, 0); copy = MakeItem("Item_Mag", {520, 0.5f, 0}, 0);
        for (FObj* o : {mag, mag2, mine, copy}) { FObj *e = New(&kObj), *gp = New(&kObj); gp->go = o->go; FLD(e, 0x20, FObj*) = gp; FLD(CompOf(o->go, &kMagazine), 0x70, void*) = MkArray({e}); }
        JoinInto(mag2->go, gun2->go); FLD(CompOf(gun2->go, &kWell), O_WELL_LOCKED, bool) = true;
        SetMagRounds(mag->go, 7); SetMagRounds(mag2->go, 5); SetMagRounds(mine->go, 4); SetMagRounds(copy->go, 6);  // the copies are a moment behind
        g_net.clear(); g_net.reserve(16); M.out.clear();
        auto add = [&](uint32_t id, FObj* o, bool my, uint8_t kind, uint32_t parent) { g_net.emplace_back(); NetItem& n = g_net.back(); n.id = id; n.epoch = 3; n.mine = my; n.kind = kind; n.parent = parent; n.key = (Il2CppObject*)VrbOf(o); n.cur = GoPose(KeyGo(n.key)); n.init = true; };
        add(1301, gun, false, NK_RIGHT, 0); add(1302, mag, false, NK_ITEM, 1301); add(1303, gun2, true, 0, 0); add(1304, mag2, true, 0, 0); add(1306, mine, true, 0, 0); add(1305, copy, false, NK_LEFT, 0);
        NetById(1303)->heldLocal = NetById(1304)->heldLocal = true; /* the item frame says so for all of a joined body */ NetById(1304)->lastKind = NK_ITEM; NetById(1304)->lastParent = 1303; VrbOf(copy)->kin = true;
    };
    auto carry = [&]() {  // what's said goes to the other game, with its numbers
        auto swap = [](uint32_t v) { return v == 1301 ? 1303u : v == 1303 ? 1301u : v == 1302 ? 1304u : v == 1304 ? 1302u : v == 1305 ? 1306u : v == 1306 ? 1305u : v; };
        std::vector<std::string> l; for (auto& f : M.out) l.push_back(f.data); M.out.clear();
        for (auto& s : l) {
            uint8_t t = s[0]; if (t != NM_PLEASE && t != NM_ANSWER && t != NM_CLAIM && t != NM_KEEP && t != NM_ROUNDS) continue;
            auto put = [&](size_t o) { uint32_t v; if (s.size() < o + 4) return; memcpy(&v, &s[o], 4); v = swap(v); memcpy(&s[o], &v, 4); };
            put(1); if (t == NM_PLEASE) put(19); if (t == NM_ANSWER) put(20); ReadMessage(s);
        } };
    auto at = [&](Vec3 p) { hand->pos = hp->pos = g_handT[1]->pos = p; };
    auto frame = [&]() { g_lastRecv = NowSec(); if (Live(mag) && !NetById(1302)->mine) mag->go->pos = {500, 0.9f, 0}; PartnerFrame(NowSec()); MagFrame(NowSec()); };
    auto pullIt = [&]() { at({500, 0.92f, 0}); frame(); grip = true; frame(); bool on = PartnerHolding(1); at({500, 0.86f, 0}); frame(); return on; };
    auto claims = [&]() { int n = 0; for (auto& f : M.out) n += f.data[0] == NM_CLAIM; return n; };
    auto asks = [&]() { int n = 0; for (auto& f : M.out) n += f.data[0] == NM_PLEASE; return n; };
    auto inGun2 = [&](FObj* m) { return FLD(CompOf(gun2->go, &kWell), O_WELL_MAG, FObj*) == CompOf(m->go, &kMagazine); };
    // ==== out ====
    setup(); bool on = pullIt();
    check(on && !claims() && asks() == 1 && fabsf(mag->go->pos.y - 0.84f) < 1e-3f, "your hand pulls at the magazine of your friend's gun: it slides along, and their game is asked, once (120)");
    int drops = g_forceDrops; carry();
    check(!inGun2(mag2) && NetById(1303)->heldLocal && g_forceDrops == drops && KeyVrb((Il2CppObject*)VrbOf(mag2)) == (Il2CppObject*)VrbOf(mag2), "...their game takes it out; the gun stays in their hand (120)");
    carry(); NetItem* c = NetById(1302);
    check(c->mine && FLD(hand, O_HOLD, FObj*) == mag && sideGrabs == 1 && MagRounds(mag->go) == 5, "...it's yours and in your hand, with exactly the rounds it had (120)");
    carry(); check(!NetById(1304)->mine && NetById(1303)->mine && NetById(1303)->heldLocal && g_forceDrops == drops, "...and not theirs any more, the gun still is (120)"); kill();
    setup(); pullIt(); grip = false; frame(); carry(); carry(); check(!inGun2(mag2) && !NetById(1302)->mine && NetById(1304)->mine && !FLD(hand, O_HOLD, FObj*), "...your hand let go before the yes: it falls out, still theirs (120)"); kill();
    setup(); pullIt(); Unjoin(CompOf(gun2->go, &kWell)); carry(); carry(); check(NetById(1304)->mine && !NetById(1302)->mine && !claims(), "...they drop it out in the same moment: theirs (120)"); kill();
    setup(); pullIt(); g_held[0].vrb = (Il2CppObject*)VrbOf(mag2); carry(); carry(); check(inGun2(mag2) && !NetById(1302)->mine, "...their own hand is on it: it stays in (120)"); kill();
    setup(); pullIt(); std::vector<OutFrag> late(M.out.begin(), M.out.end()); M.out.clear(); for (auto& q : g_partnerReqs) q.at -= 1.5; frame(); M.out.assign(late.begin(), late.end()); carry(); carry();
    check(NetById(1302)->mine && FLD(hand, O_HOLD, FObj*) == mag, "...the yes comes late and your hand is still on it: in your hand all the same (120)"); kill();
    setup(); FLD(CompOf(mag->go, &kMagazine), 0x68, bool) = true; on = pullIt(); check(!on, "...a magazine that's built in can't be pulled at (120)"); kill();
    // ==== the release comes first (rule 1): grabType 0: under the firing hand, 1: worked by the hand on the magazine ====
    auto release = [&](int type, int sides) { for (FObj* g : {gun, gun2}) { FObj* r = New(&kMagRel); r->go = g->go; FLD(r, 0x28, FObj*) = CompOf(g->go, &kWell); FLD(r, 0x38, int) = type; FLD(r, 0x3c, int) = sides; g->go->comps.push_back(r); } };
    auto mineNow = [&]() { return NetById(1302)->mine && FLD(hand, O_HOLD, FObj*) == mag; };
    auto still = [&]() { return inGun2(mag2) && !NetById(1302)->mine && NetById(1304)->mine && PartnerHolding(1); };
    setup(); release(0, 3); on = pullIt(); carry(); carry(); frame(); carry(); carry();
    check(on && still() && fabsf(mag->go->pos.y - 0.897f) < 1e-3f, "their gun has a magazine release: pulling moves the magazine a hair and it stays in (120)");
    button = true; frame(); carry(); carry(); check(still(), "...your own button does nothing when the release is under their firing hand (120)");
    for (auto& q : g_partnerReqs) q.at -= 30; g_partnerReqs.clear(); frame(); drops = g_forceDrops; pushed = true; frame(); carry(); carry();
    check(mineNow() && MagRounds(mag->go) == 5 && !inGun2(mag2), "...they push it, long after: into your hand, with exactly the rounds it had (120)");
    carry(); check(!NetById(1304)->mine && NetById(1303)->heldLocal && g_forceDrops == drops && !FLD(g_hand[0], O_HOLD, FObj*), "...not into theirs, and their gun stays in their hand (120)"); kill();
    setup(); release(0, 3); pullIt(); carry(); carry(); grip = false; frame(); carry(); carry(); pushed = true; frame(); carry(); carry(); check(!g_magTheir[1].no && inGun2(mag2) && NetById(1304)->mine && !NetById(1302)->mine, "...your hand is off it when they push: their own game does what it always does (120)"); kill();
    setup(); release(1, 3); pullIt(); carry(); carry(); check(still(), "a paddle at the magazine: just pulling does nothing either (120)");
    button = true; frame(); carry(); carry(); check(mineNow() && MagRounds(mag->go) == 5, "...your button with your hand on the magazine pushes it: in your hand (120)"); kill();
    setup(); release(1, 1); pullIt(); carry(); carry(); button = true; frame(); carry(); carry(); check(still(), "...one only for the left hand: not with the right (120)"); kill();
    setup(); release(1, 3); g_held[0].vrb = (Il2CppObject*)VrbOf(mag2); pullIt(); carry(); carry(); pushed = true; frame(); carry(); carry(); check(still(), "...it is in their hand: not into yours (120)"); g_held[0] = {}; frame(); carry(); carry(); check(mineNow(), "...they let go of it with the release pushed: yours (120)"); kill();
    setup(); release(1, 3); FLD(CompOf(gun2->go, &kWell), 0x29, bool) = true; pullIt(); button = true; carry(); carry(); frame(); button = false; frame(); button = true; frame(); carry(); carry(); pushed = true; frame(); carry(); carry(); check(still(), "...their own hand is on the magazine: not into yours (120)"); kill();
    setup(); release(0, 3); pullIt(); carry(); carry(); Unjoin(CompOf(gun2->go, &kWell)); frame(); carry(); carry(); check(mineNow() && MagRounds(mag->go) == 5, "...it dropped out of their gun before the mod looked: still into your hand (120)"); kill();
    setup(); release(0, 3); pullIt(); carry(); carry(); Unjoin(CompOf(gun2->go, &kWell)); g_held[0].vrb = (Il2CppObject*)VrbOf(mag2); frame(); carry(); carry(); check(NetById(1304)->mine && !NetById(1302)->mine, "...they pulled it out themselves: theirs (120)"); kill();
    auto gripAt = [&](float z) { for (FObj* g : {gun, gun2}) { FObj *f = New(&kObj), *gp = New(&kObj), *t = New(&kGO); gp->go = t; t->pos = {g->go->pos.x, g->go->pos.y - 0.12f, z}; FLD(f, 0x20, FObj*) = gp; FLD(CompOf(g->go, &kWell), 0x30, FObj*) = f; } };
    setup(); release(0, 3); gripAt(-0.03f); on = pullIt(); check(!on && !asks(), "a pistol: its magazine is inside the grip they hold, your hand can't take hold of it (120)");
    { Wr w; w.u32(1304), w.u8(MB_PULL | MB_RIGHT), w.u32(1); Rd r(w.s); Wr o; uint8_t why = 0; check(!MagOutDo(*NetById(1303), r, 1, o, why) && inGun2(mag2), "...their game says no too (120)"); } kill();
    auto foot = [&]() { at({500, 0.84f, 0}); frame(); grip = true; frame(); bool on = PartnerHolding(1) && g_partHold[1].entry == kMagPart; at({500, 0.80f, 0}); frame(); return on; };
    setup(); release(1, 3); gripAt(-0.03f); on = foot(); carry(); carry(); button = true; frame(); carry(); carry(); check(on && still(), "a pistol: a hand under the grip, on the magazine's foot, holds on; pulling and its own button do nothing (121)");
    button = false; drops = g_forceDrops; pushed = true; frame(); carry(); carry(); check(on && mineNow() && MagRounds(mag->go) == 5 && !inGun2(mag2), "...they push the release: the magazine stays in your hand (121)");
    carry(); check(NetById(1303)->heldLocal && g_forceDrops == drops && !NetById(1304)->mine, "...and the pistol in theirs (121)"); kill();
    { auto ggWas = GG; auto faWas = NA.firearmType; auto t0 = g_theirGrip[0]; NA.firearmType = (Il2CppObject*)&kFirearm; setup(); release(0, 3); gripAt(0); FObj* mainGp = FLD(FLD(CompOf(gun->go, &kWell), 0x30, FObj*), 0x20, FObj*); mainGp->go->pos = {500, 0.9f, 0}; FLD(CompOf(gun->go, &kFirearm), 0x20, FObj*) = mainGp;
      GG.ok = true; g_theirGrip[0].id = 1301; g_theirGrip[0].on = true; g_theirGrip[0].at = GripPlace(*NetById(1301), (Il2CppObject*)mainGp); g_theirGrip[0].t = NowSec(); on = foot();
      check(on, "...also when the magazine is gripped at the very place their hand is on the pistol (121)"); g_theirGrip[0] = t0; GG = ggWas; NA.firearmType = faWas; kill(); }
    setup(); release(0, 3); gripAt(-0.09f); on = pullIt(); carry(); carry(); pushed = true; frame(); carry(); carry(); check(on && mineNow(), "...a rifle, the grip 9 cm behind it: your hand on it, their button, yours (120)"); kill();
    // ==== in ====
    // since 121 it slides: the hand pushes it from the mouth, 0.82, to the seat, 0.9; it's asked for from 0.892 on
    auto push = [&](float y) { g_hand[0]->pos = {500, y, 0}; if (!g_magSlide[0].mag) mine->go->pos = {500, y, 0}; frame(); };
    auto hold = [&](Vec3 p) { Grab(0, mine, true); mine->go->pos = p; NetItem* n = NetById(1306); n->heldLocal = true; n->heldHand = 0; g_held[0].vrb = (Il2CppObject*)VrbOf(mine); g_held[0].interactable = (Il2CppObject*)InterOf(mine); };
    auto empty = [&]() { setup(); Unjoin(CompOf(gun2->go, &kWell)); NetById(1302)->kind = NetById(1304)->lastKind = NK_WORLD; NetById(1302)->parent = 0; };
    empty(); hold({500, 0.82f, 0}); frame(); check(!asks(), "a magazine just pulled out isn't put back in by itself (120)");
    push(0.5f); mine->go->rot = {1, 0, 0, 0}; g_magIn[0].gripped = false; push(0.82f); check(!asks() && !g_magSlide[0].mag, "...nor one held upside down (120)");
    mine->go->rot = {0, 0, 0, 1}; push(0.5f); g_magIn[0].gripped = false; push(0.5f); push(0.82f); push(0.86f); push(0.9f); push(0.9f); check(asks() == 1 && NetById(1306)->mine, "your magazine pushed into the empty well of your friend's gun: their game is asked, once (120)");
    drops = g_forceDrops; carry(); NetItem* t = NetById(1305);
    check(inGun2(copy) && t->mine && MagRounds(copy->go) == 4 && !VrbOf(copy)->kin && !VrbOf(gun2)->kin && FLD(CompOf(gun2->go, &kWell), O_WELL_LOCKED, bool), "...it's seated in their gun with your rounds in it, theirs now (120)");
    check(NetById(1303)->heldLocal && g_forceDrops == drops, "...and the gun stays in their hand (120)");
    carry(); check(!NetById(1306)->mine && !FLD(g_hand[0], O_HOLD, FObj*) && g_forceDrops == drops + 1, "...your hand gives it (120)"); check(g_magGifts.empty(), "...and that is over: it can not be claimed out of your hand later (120)"); kill();
    empty(); hold({500, 0.5f, 0}); { Wr w; w.u8(NM_CLAIM), w.u32(1306), w.u32(5), w.u32(7); ReadMessage(w.s); } check(NetById(1306)->mine && FLD(g_hand[0], O_HOLD, FObj*) == mine, "...one that wasn't asked for isn't given (120)"); kill();
    setup(); hold({500, 0.5f, 0}); push(0.5f); push(0.82f); push(0.9f); check(!asks() && !g_magSlide[0].mag, "a gun with a magazine in it isn't asked (120)"); NetById(1302)->kind = NK_WORLD; push(0.5f); push(0.82f); push(0.9f); carry(); carry();
    check(inGun2(mag2) && NetById(1306)->mine && FLD(g_hand[0], O_HOLD, FObj*) == mine, "...they had put one in this moment: yours stays in your hand (120)"); kill();
    empty(); hold({500, 0.5f, 0}); g_magGifts.push_back({77, 1306, NowSec()}); { static const std::string none; Rd r(none); MagInAnswer(77, 1301, PA_YES, 0, r); } check(g_magGifts.empty(), "...a yes closes the gift (120)"); kill();
    empty(); fits = false; hold({500, 0.5f, 0}); push(0.5f); push(0.82f); push(0.9f); check(!asks() && !g_magSlide[0].mag, "a magazine of another kind: not asked (120)"); kill();
    fits = true;  // ---- sliding
    empty(); hold({500, 0.5f, 0}); push(0.5f); push(0.82f); bool began = g_magSlide[0].mag == 1306; g_magSlideSaid[0].sentAt = -1e9; push(0.86f);
    check(began && !asks() && fabsf(mine->go->pos.y - 0.86f) < 1e-3f && fabsf(g_magSlideSaid[0].last.a[0] - 0.5f) < 0.02f, "your magazine at the mouth of their gun doesn't jump in: half way for your hand is half way in (121)");
    g_hand[0]->pos = {500.03f, 0.86f, 0}; frame(); check(g_magSlide[0].mag && fabsf(mine->go->pos.x - 500) < 1e-3f, "...your hand 3 cm beside it: it stays in the well (121)");
    { HandEntry e = g_magSlideSaid[0].last; e.id = 1303; e.a[1] = 1305; e.a[2] = 0; FObj* shown = (FObj*)MagSlideHand(*NetById(1303), e, NowSec()); copy->go->pos = {520.05f, 0.84f, 0.02f}; for (int i = 0; i < 12; i++) MagSlideTheirFrame(NowSec());
      check(shown == copy->go && fabsf(copy->go->pos.y - 0.86f) < 2e-3f && fabsf(copy->go->pos.x - 520) < 1e-3f && !NetById(1305)->mine && !inGun2(copy), "...their game shows it just as deep in theirs, with your hand on it (121)");
      e.flags = PF_END; MagSlideHand(*NetById(1303), e, NowSec()); check(!g_magSlideTheir[0].mag, "...and not any more when it's over (121)"); }
    push(0.79f); check(!g_magSlide[0].mag && !asks() && NetById(1306)->mine, "...pulled out again: nothing was asked (121)");
    push(0.7f); push(0.82f); push(0.9f); check(asks() == 1, "...pushed in after all: asked (121)"); push(0.9f); push(0.89f); push(0.9f); check(asks() == 1, "...once (121)");
    { uint32_t no = g_magIn[0].no; static const std::string none; Rd r(none); MagInAnswer(no, 1301, PA_NO, MW_FIT, r); g_magIn[0].wait = 0; } push(0.9f); push(0.9f); check(asks() == 1 && g_magSlide[0].mag, "...a no: not asked again and again (121)"); push(0.85f); push(0.9f); check(asks() == 2, "...pushed anew: asked anew (121)"); kill();
    empty(); hold({500, 0.5f, 0}); push(0.5f); push(0.82f); push(0.86f); Drop(0); NetById(1306)->heldLocal = false; g_held[0] = {}; frame(); check(!g_magSlide[0].mag && !asks() && NetById(1306)->mine, "...your hand opens half way: it's just a magazine you dropped (121)"); kill();
    {   // 2313: P1 (MAGONEPULL_OFF): in the well nothing pulls it to their hand besides
        empty(); const bool hfWas = HF.ok; HF.ok = true; NetItem& c = *NetById(1305); HeldIn k; k.id = 1305; HandEntry e = {}; e.id = 1303; e.kind = PK_MAG; e.hand = 1; e.a[0] = 0.5f; e.a[1] = 1305;
        auto well = [&]() { const char* w = HeldWhyNot(c, k, NowSec()); return w && !strcmp(w, "it's in the well of your gun"); }; const bool before2 = well(); MagSlideHand(*NetById(1303), e, NowSec()); const bool in = well(); copy->go->pos = {520.05f, 0.84f, 0.02f}; for (int i = 0; i < 12; i++) MagSlideTheirFrame(NowSec());
        const bool on = fabsf(c.cur.py - 0.86f) < 2e-3f && fabsf(c.cur.px - 520) < 1e-3f; e.flags = PF_END; MagSlideHand(*NetById(1303), e, NowSec()); const bool after = well(); HF.ok = hfWas;
        check(!before2 && in && on && !after, "2313: your friend slides a magazine into your gun: only the well has it, their hand doesn't pull at it besides, and from there it goes on (P1)"); kill(); }
    {   // 2934 to 2937: the latch of an AK, knocked by what you hold (MAGKNOCK_OFF)
        static decltype(il2cpp_runtime_invoke) inv; inv = il2cpp_runtime_invoke; static bool down; down = false; static FObj* latch; MG.mKnocked = MI(2941);
        il2cpp_runtime_invoke = [](const MethodInfo* m, void* self, void** a, Il2CppObject** exc) -> Il2CppObject* { static struct { void* k; void* mon; bool v; } box = {}; if (m == MG.mKnocked) { *exc = nullptr; box.v = down && self == latch; return (Il2CppObject*)&box; } return inv(m, self, a, exc); };
        const double skewWas = g_skew;
        auto begin = [&]() {
            setup(); down = false; g_magKnock = {}; FreeHandle(g_magLatch.latch); g_magLatch = {}; for (auto& x : g_magShow) x = MagShow();
            for (FObj* g : {gun, gun2}) { FObj* t = New(&kMagRelTrig); t->go = g->go; g->go->comps.push_back(t); FLD(t, 0x20, FObj*) = CompOf(g->go, &kWell); if (g == gun) latch = t; }
            NetById(1303)->heldLocal = true; hold({500, 0.85f, 0}); g_hand[0]->pos = {500, 0.85f, 0}; at({503, 1, 0}); for (int i = 0; i < 40; i++) g_skew += 0.008, frame(); M.out.clear(); };
        struct Seen { double loose = -1, theirs = -1; float worst = 0, least = 1; int asked = 0; };
        auto run = [&](double oneWay, double secs, bool no) {
            Seen q; std::vector<std::pair<double, std::string>> way; float was = 0.9f; const double t0 = NowSec();
            for (double t = 0; t < secs; t += 0.008) {
                g_skew += 0.008; frame();
                for (auto& f : M.out) { q.asked += f.data[0] == NM_PLEASE && f.data.size() > 17 && f.data[13] == 1; way.push_back({NowSec() + oneWay, f.data}); } M.out.clear();
                while (!way.empty() && way.front().first <= NowSec()) { M.out.clear(); M.out.emplace_back(); M.out.back().data = way.front().second; way.erase(way.begin()); if (no) NetById(1303)->heldLocal = false; carry(); for (auto& f : M.out) way.push_back({NowSec() + oneWay, f.data}); M.out.clear(); }
                const float y = mag->go->pos.y; q.worst = fmaxf(q.worst, fabsf(y - was)), q.least = fminf(q.least, y), was = y;
                if (q.loose < 0 && y < 0.89f) q.loose = NowSec() - t0;
                if (q.theirs < 0 && !inGun2(mag2)) q.theirs = NowSec() - t0;
            }
            return q; };
        for (double way : {0.0, 0.04, 0.11}) {
            begin(); down = true; const Seen q = run(way, 0.5, false); const bool falls = !inGun2(mag2) && !VrbOf(mag2)->kin && NetById(1304)->mine;
            printf("  (the latch knocked, %.0f ms each way: loose here after %.0f ms, out there after %.0f; largest step %.1f mm; asked %d)\n", way * 1000, q.loose * 1000, q.theirs * 1000, q.worst * 1000, q.asked);
            check(q.loose >= 0 && q.loose < 0.08 && q.theirs >= 0 && q.theirs < way + 0.05 && q.worst < 0.012f && q.asked == 1 && falls && NetById(1306)->mine, way == 0 ? "2934: your magazine knocks the latch of your friend's AK: loose here at once, and it falls out in their game (0 ms)" : way < 0.1 ? "2934: ...40 ms each way" : "2934: ...110 ms each way"); Drop(0); g_held[0] = {}; kill(); }
        begin(); down = true; const Seen q = run(0.11, 0.7, true); check(q.asked == 1 && q.least < 0.89f && q.worst < 0.012f && inGun2(mag2) && fabsf(mag->go->pos.y - 0.9f) < 1e-3f && !g_magKnock.mag, "2935: ...they say no: it goes back in evenly, theirs never moved"); Drop(0); g_held[0] = {}; kill();
        begin(); g_hand[0]->pos = g_handT[0]->pos = {503, 1, 0}; down = true; const Seen far = run(0, 0.2, false); check(!far.asked && inGun2(mag2) && fabsf(mag->go->pos.y - 0.9f) < 1e-3f, "2936: ...knocked by what they hold themselves, your hands far off: nothing is asked"); Drop(0); g_held[0] = {}; kill();
        begin(); down = true; run(0, 0.1, false); down = false; const int again = run(0, 0.1, false).asked; check(!again && !g_magTheir[0].no && !g_magTheir[1].no, "2937: ...asked once, and no hand of yours is taken to be on it"); Drop(0); g_held[0] = {}; kill();
        {   // what presses it is the magazine that sits in there: nobody knocked it; then what you hold does as well
            static FClass box{"BoxCollider"}; auto colWas = U.colliderType; const size_t touchWas = MG.offTouch; U.colliderType = (Il2CppObject*)&box; MG.offTouch = 0x38;
            begin(); FObj *own = New(&box), *other = New(&box); own->go = mag->go, other->go = New(&box); mag->go->comps.push_back(own); FLD(latch, 0x38, char*) = MkList({own}); down = true; const Seen self = run(0, 0.3, false); const bool in = inGun2(mag2);
            FLD(latch, 0x38, char*) = MkList({own, other}); const Seen both = run(0, 0.3, false);
            check(!self.asked && in && both.asked == 1, "2941: ...the gun's own magazine at the latch isn't a knock, but doesn't hide yours either"); mag->go->comps.pop_back(); Drop(0); g_held[0] = {}; kill(); U.colliderType = colWas; MG.offTouch = touchWas;
        }
        {   // 5985: two palmed at an AK: one went in just now, the other one, still in your hand, lies on the latch (LATCHREST_OFF)
            begin(); g_latchRest.gun = 1301, g_latchRest.freeAt = 0; down = true; const int on = run(0, 0.7, false).asked; const bool in = inGun2(mag2); down = false; run(0, 0.5, false); down = true; const int later = run(0, 0.2, false).asked; printf("  (the other one on the latch: asked %d, still in %d; let go of and knocked later: asked %d)\n", on, in, later);
            check(!on && in && later == 1, "5985: the magazine that stays in your hand touches the latch right after the other one went in: that isn't a knock; a real one later is (121)"); g_latchRest.gun = 0; Drop(0); g_held[0] = {}; kill();
        }
        {   // 5986: what the friend holds touches the latch: of your own gun, and of the copy of theirs (TOUCHTHEIRS_OFF)
            static FClass box{"BoxCollider"}; auto colWas = U.colliderType; const size_t touchWas = MG.offTouch; auto* childWas = IT.mIsChildOf; auto* trWas = H.mCompTransform; IT.mIsChildOf = MI(+[](Il2CppObject* t, Il2CppObject* root, const MethodInfo*) { return t == root; });
            H.mCompTransform = MI(+[](Il2CppObject* c, const MethodInfo*) -> Il2CppObject* { FObj* o = (FObj*)c; return (Il2CppObject*)(o->go ? o->go : o); }); static int hits; hits = 0; const auto latchWas = orig_LatchTouch; orig_LatchTouch = [](Il2CppObject*, Il2CppObject*, const MethodInfo*) { hits++; };
            begin(); FObj *theirs = New(&box), *own = New(&box), *wall = New(&box), *t2 = New(&kMagRelTrig); theirs->go = copy->go; own->go = mine->go; wall->go = New(&kGO); t2->go = gun2->go;
            auto touch = [&](FObj* t, FObj* by) { const int was = hits; hk_LatchTouch((Il2CppObject*)t, (Il2CppObject*)by, nullptr); return hits - was; };
            const bool a = !touch(t2, theirs) && touch(t2, own) && touch(t2, wall) && touch(latch, own);
            U.colliderType = (Il2CppObject*)&box; MG.offTouch = 0x38; FLD(latch, 0x38, char*) = MkList({theirs}); down = true; const int no = run(0, 0.3, false).asked; FLD(latch, 0x38, char*) = MkList({theirs, own}); const int yes = run(0, 0.3, false).asked;
            check(a && !no && yes == 1, "5986: the magazine your friend holds works no latch by touching it in your game, not on your gun nor on the copy of theirs; yours and a wall do (120)");
            Drop(0); g_held[0] = {}; kill(); U.colliderType = colWas; MG.offTouch = touchWas; IT.mIsChildOf = childWas; H.mCompTransform = trWas; orig_LatchTouch = latchWas;
        }
        {   // 3461: hit hard (MAGFLING_OFF)
            begin(); g_magLatch.latch = il2cpp_gchandle_new((Il2CppObject*)latch, false), g_magLatch.gun = 1301; g_magKnock = {1301, 1302, 99, NowSec(), 1, false, {0, -2, 0}, -1}; float was = mag->go->pos.y, step = 0; const float from = was; float early = 0;
            for (int i = 0; i < 14; i++) { g_skew += 0.011; MagKnockShow(NowSec()); step = fmaxf(step, was - mag->go->pos.y), was = mag->go->pos.y; if (i == 2) early = from - was; }
            printf("  (knocked at 2 m/s, no word yet: %.0f mm after 33 ms, %.0f after 154 ms, largest step %.0f)\n", early * 1000, (from - was) * 1000, step * 1000);
            check(early > 0.04f && from - was > 0.25f && step < 0.05f, "3461: a magazine knocked out by a hard swing leaves your friend's gun at once, at that speed"); g_magKnock = {}; Drop(0); g_held[0] = {}; kill();
        }
        MG.mKnocked = nullptr; g_magKnock = {}; FreeHandle(g_magLatch.latch); g_magLatch = {}; g_skew = skewWas; il2cpp_runtime_invoke = inv;
    }
    {   // 3218 to 3220: palming (magpalm.inc, MAGPALM_OFF)
        static FClass kPalm{"MagazinePalming"}; static decltype(il2cpp_runtime_invoke) inv; inv = il2cpp_runtime_invoke; const auto mpWas = PLM; static FObj *pMine, *pMag; static bool drops; drops = false;
        PLM = {}; PLM.tried = PLM.ok = true; PLM.type = (Il2CppObject*)&kPalm; PLM.offMag = 0x20; PLM.offIndex = 0x38; PLM.offOther = 0x40; PLM.mStop = MI(3218);
        il2cpp_runtime_invoke = [](const MethodInfo* m, void* self, void** a, Il2CppObject** exc) -> Il2CppObject* {
            if (m != PLM.mStop) return inv(m, self, a, exc);
            *exc = nullptr;  // apart, and the game leaves the one it thinks is the main one in the hand: here theirs
            for (FObj* p : {pMine, pMag}) FLD(p, 0x38, int) = -1, FLD(p, 0x40, FObj*) = nullptr, FLD(CompOf(p->go, &kVrb), O_VRB_PARENT, FObj*) = nullptr;
            Grab(0, CompOf(pMag->go, &kStorable), true); return nullptr; };
        auto palmed = [&](FObj* a, FObj* b) {
            FObj** to[2] = {&pMine, &pMag}; FObj* on[2] = {a, b};
            for (int i = 0; i < 2; i++) { FObj* p = New(&kPalm); p->go = on[i]->go; on[i]->go->comps.push_back(p); FLD(p, 0x20, FObj*) = CompOf(on[i]->go, &kMagazine); *to[i] = p; }
            FLD(pMine, 0x40, FObj*) = pMag; FLD(pMag, 0x40, FObj*) = pMine; FLD(pMine, 0x38, int) = FLD(pMag, 0x38, int) = 0; NewGroup({VrbOf(a), VrbOf(b)}); };
        auto inHand = [&](FObj* m) { return FLD(g_hand[0], O_HOLD, FObj*) == m; };
        setup(); hold({500, 0.85f, 0}); palmed(mine, mag); M.out.clear(); TakeJoined();
        const bool said = asks() == 1 && claims() == 1 && NetById(1302)->mine; FLD(CompOf(gun2->go, &kWell), O_WELL_LOCKED, bool) = true; carry(); const bool given = !inGun2(mag2) && !NetById(1304)->mine && NetById(1303)->mine; carry();
        check(said && given && NetById(1302)->mine && NetById(1306)->mine && inHand(mine), "3218: the magazine in your friend's gun, palmed with one you hold: their gun gives it, both are yours and in your hand (121)"); Drop(0); g_held[0] = {}; kill();
        setup(); hold({500, 0.85f, 0}); palmed(mine, mag); TakeJoined(); M.out.clear(); LoseItem(*NetById(1302), NetById(1302)->epoch + 1, "your friend had %s already: it stays with them");
        check(!NetById(1302)->mine && NetById(1306)->mine && inHand(mine) && KeyVrb((Il2CppObject*)VrbOf(mine)) == (Il2CppObject*)VrbOf(mine), "3219: ...they keep it after all: your own magazine stays in your hand"); Drop(0); g_held[0] = {}; kill();
        setup(); hold({500, 0.4f, 0}); palmed(mine, copy); NetById(1305)->mine = true; copy->go->pos = {500, 0.3f, 0}; FObj* w = CompOf(gun->go, &kWell); FLD(w, O_WELL_MAG, FObj*) = nullptr; Kill(mag->go); NetById(1302)->kind = NK_WORLD; NetById(1302)->parent = 0; g_palmAway[0] = false; PalmAtWell(0); const bool waits = PalmMateItem(*NetById(1306)) != nullptr;
        mine->go->pos = {500, 0.82f, 0}; copy->go->pos = {500, 0.7f, 0}; PalmAtWell(0);
        check(waits && !PalmMateItem(*NetById(1306)) && inHand(mine) && g_magIn[0].mag == 1306 && g_magIn[0].away, "3220: two in your hand at the empty well of your friend's gun: the one at its mouth stays in your hand to go in");
        { const bool wait1 = g_palmKeep[0].mag == 1305 && KeyVrb((Il2CppObject*)VrbOf(copy)) == (Il2CppObject*)VrbOf(copy); const Vec3 from = copy->go->pos; (void)from; PalmKeepFrame(0, NowSec()); const float moved = copy->go->pos.y - 0.7f; const auto gripWas = PT.mGrip; PT.mGrip = nullptr; const bool still = VrbOf(copy)->kin;
          const ItemPlace told = PlaceOf(*NetById(1305)); NetById(1305)->lastKind = NK_WORLD; check(told.kind == NK_LEFT && KeptHere(*NetById(1305)) && !NetById(1305)->heldLocal && PalmKeepHand(1306) < 0, "3810: ...it's told as in your hand, and your friend's game can't take it off you (PALMTOLD_OFF)");
          NetById(1306)->mine = false; Drop(0); PalmKeepFrame(0, NowSec()); printf("  (the other one: waits %d, %.0f mm from where it was in the hand, still %d; then in the hand %d, loose %d)\n", wait1, moved * 1000, still, inHand(copy), !VrbOf(copy)->kin);
          PT.mGrip = gripWas; check(wait1 && still && fabsf(moved) < 0.01f && inHand(copy) && !VrbOf(copy)->kin && !g_palmKeep[0].mag, "5420: ...the other one waits beside your hand, and is in it once the first is theirs (PALMKEEP_OFF)"); }
        Drop(0); g_held[0] = {}; g_magIn[0] = {}; kill();
        { setup(); hold({500, 0.4f, 0}); palmed(mine, copy); NetById(1305)->mine = true; copy->go->pos = {500, 0.3f, 0}; FObj* w2 = CompOf(gun->go, &kWell); FLD(w2, O_WELL_MAG, FObj*) = nullptr; Kill(mag->go); NetById(1302)->kind = NK_WORLD; NetById(1302)->parent = 0; g_palmKeep[0] = {}; g_palmAway[0] = false; PalmAtWell(0);
          mine->go->pos = {500, 0.82f, 0}; copy->go->pos = {500.045f, 0.82f, 0}; PalmAtWell(0); check(g_magIn[0].mag == 1306 && g_palmKeep[0].mag == 1305, "3811: both near the mouth of their gun: the one that's straight at it goes in");
          { const auto natWas = g_magNat[0]; const auto slideWas = g_magSlide[0]; g_magNat[0].mag = g_magSlide[0].mag = 0; const double t0 = g_palmKeep[0].at; const bool soon = PalmBusy(0, t0 + 0.3), out = PalmBusy(0, t0 + 2); g_magNat[0].mag = 1306; const bool in = PalmBusy(0, t0 + 2); g_magNat[0].mag = 0, g_magSlide[0].mag = 1306; const bool slides = PalmBusy(0, t0 + 2); g_magNat[0] = natWas, g_magSlide[0] = slideWas;
            check(soon && !out && in && slides, "3821: ...pulled out of the well again, the game may palm the two again, so that you can offer the other one"); }
          g_palmKeep[0] = {}; Drop(0); g_held[0] = {}; g_magIn[0] = {}; kill(); }
        { // 3822 to 3824: PALMWELL_OFF
          static float deep; static bool recent; deep = -0.5f, recent = false; static decltype(il2cpp_runtime_invoke) inv2; inv2 = il2cpp_runtime_invoke; PLM.mNearest = MI(3822), PLM.mRecent = MI(3823);
          il2cpp_runtime_invoke = [](const MethodInfo* m, void* self, void** a, Il2CppObject** exc) -> Il2CppObject* {
              static struct { void* k; void* mon; union { bool v; float f; }; } box = {};
              if (m == PLM.mNearest) return *exc = nullptr, box.f = deep, (Il2CppObject*)&box;
              if (m == PLM.mRecent) return *exc = nullptr, box.v = recent, (Il2CppObject*)&box;
              return inv2(m, self, a, exc); };
          auto two = [&]() { setup(); hold({500, 0.4f, 0}); palmed(mine, copy); NetById(1305)->mine = true; copy->go->pos = {500, 0.3f, 0}; FLD(CompOf(gun->go, &kWell), O_WELL_MAG, FObj*) = nullptr; Kill(mag->go); NetById(1302)->kind = NK_WORLD; NetById(1302)->parent = 0; g_palmKeep[0] = {}; g_palmAway[0] = false; g_palmOut[0] = 0; PalmAtWell(0);
              mine->go->pos = {500, 0.82f, 0}; copy->go->pos = {500, 0.7f, 0}; };
          two(); int apart = 0; for (int i = 0; i < 200; i++) PalmAtWell(0), apart += !PalmMateItem(*NetById(1306)); const bool notYet = !apart && !g_palmKeep[0].mag; deep = 0; recent = true; PalmAtWell(0); const bool notJust = PalmMateItem(*NetById(1306)) != nullptr; recent = false; PalmAtWell(0);
          check(notYet && notJust && !PalmMateItem(*NetById(1306)) && inHand(mine) && g_palmKeep[0].mag == 1305, "3822: two palmed magazines near the well of your friend's gun stay as they are until the game's own well would take one (121)");
          g_palmKeep[0] = {}; Drop(0); g_held[0] = {}; g_magIn[0] = {}; g_magNat[0] = {}; kill();
          two(); g_palmAway[0] = false, g_palmOut[0] = 1306; PalmAtWell(0); const bool waits = PalmMateItem(*NetById(1306)) != nullptr; g_palmOut[0] = 1305; PalmAtWell(0); check(waits && !PalmMateItem(*NetById(1306)), "3823: ...the one just palmed out of there doesn't go straight back in, the other one may at once"); g_palmKeep[0] = {}; g_palmOut[0] = 0; Drop(0); g_held[0] = {}; g_magIn[0] = {}; g_magNat[0] = {}; kill();
          setup(); hold({500, 0.4f, 0}); NetById(1305)->mine = true; SetVrbFlagOnly((Il2CppObject*)VrbOf(copy), true); g_palmKeep[0] = {}; g_palmKeep[0].mag = 1305, g_palmKeep[0].in = 1306, g_palmKeep[0].at = NowSec(); palmed(mine, copy); PalmKeepFrame(0, NowSec());
          check(!g_palmKeep[0].mag && !VrbOf(copy)->kin && !VrbOf(mine)->kin, "3824: palmed again by the game, the one that waited isn't held still any more: your hand opens and it falls (121)"); g_palmKeep[0] = {}; Drop(0); g_held[0] = {}; kill();
          PLM.mNearest = PLM.mRecent = nullptr; il2cpp_runtime_invoke = inv2; }
        { // 3825: LASTROUNDS_OFF
          setup(); M.out.clear(); NetById(1302)->kind = NetById(1304)->lastKind = NK_WORLD; NetById(1302)->parent = 0; Unjoin(CompOf(gun2->go, &kWell)); NetById(1304)->heldLocal = false; SetMagRounds(mag->go, 6); SetMagRounds(mag2->go, 5); MakeMine(1302); carry(); carry();
          const int got = MagRounds(mag->go); setup(); M.out.clear(); NetById(1302)->kind = NetById(1304)->lastKind = NK_WORLD; NetById(1302)->parent = 0; Unjoin(CompOf(gun2->go, &kWell)); NetById(1304)->heldLocal = false; SetMagRounds(mag->go, 6); SetMagRounds(mag2->go, 5); MakeMine(1302); SetMagRounds(mag->go, 4); carry(); carry(); const int used = MagRounds(mag->go);
          printf("  (taken with 6 in the copy, 5 in theirs: %d; two out of it before their word came: %d)\n", got, used); check(got == 5 && used == 4, "3825: a shot in the moment you take the magazine counts, and what you did with it since does too (120)"); Drop(0); g_held[0] = {}; kill(); }
        { // 3812, 3813: MAGNEAR_OFF
          auto mmWas = MM; auto ctWas = U.colliderType; auto meetWas = g_magMeet; g_magMeet.clear(); MM.tried = true; MM.mIgnore = MI(963); MM.mTrigger = MI(964); U.colliderType = (Il2CppObject*)&kObj;
          setup(); hold({500, 0.70f, 0.1f}); MagInFrame(0, NowSec()); const size_t near = g_magMeet.size(); const uint32_t whose = near ? g_magMeet[0].id : 0; g_magMeet.clear(); mine->go->pos = {500, 0.3f, 0.3f}; MagInFrame(0, NowSec()); const size_t far = g_magMeet.size();
          check(near == 1 && whose == 1306 && !far, "3812: your magazine on its way to the well of your friend's gun goes through that gun instead of knocking against it; further off it's solid");
          g_magNatWas[0].gun = 1301, g_magNatWas[0].at = NowSec(); const uint32_t pass = PupPassGun(0); g_magNatWas[0].at -= 2; check(pass == 1301 && !PupPassGun(0), "3813: ...and so does the hand that has just put it in, for a moment"); g_magNatWas[0].gun = 0;
          MM = mmWas; U.colliderType = ctWas; g_magMeet = meetWas; Drop(0); g_held[0] = {}; g_magIn[0] = {}; kill(); }
        { // 5421: with a STANAG magazine the game puts your hand onto the one in their gun: known by the grip it's on (PALMGRIP_OFF)
          setup(); hold({500, 0.85f, 0}); JoinInto(mag->go, gun->go); NewGroup({VrbOf(gun), VrbOf(mag)}); const auto gpWas = NA.offGpParents; NA.offGpParents = 0x50; FObj *grip1 = New(&kObj), *lst = New(&kObj); grip1->go = mag->go;
          FLD(lst, 0x10, void*) = MkArray({CompOf(mag->go, &kStorable)}); FLD(lst, 0x18, int) = 1; FLD(grip1, 0x50, FObj*) = lst; M.out.clear(); const bool host = HostOf(*NetById(1302)) == NetById(1301), took = PalmOutOfGun(*NetById(1301), 0, (Il2CppObject*)grip1);
          const bool kept = g_palmKeep[0].mag == 1302 && g_palmKeep[0].in == 1306; printf("  (by its grip: in the gun %d, took %d, theirs mine %d, own in hand %d, beside it %d, asked %d)\n", host, took, NetById(1302)->mine, inHand(mine), kept, asks());
          check(host && took && NetById(1302)->mine && NetById(1306)->mine && inHand(mine) && kept && asks() == 1, "5421: the game puts your hand onto the magazine in their gun (STANAG): that's palming it, and both stay with you (121)");
          NA.offGpParents = gpWas; g_palmKeep[0] = {}; Drop(0); g_held[0] = {}; kill(); }
        {
          const auto gpWas = NA.offGpParents; NA.offGpParents = 0x50; FObj* left = nullptr; FObj* gw;
          auto came = [&]() { setup(); hold({500, 0.85f, 0}); gw = CompOf(gun->go, &kWell); left = MakeItem("Item_Mag", {500, 0.9f, 0}, 0); JoinInto(left->go, gun->go); FLD(gw, O_WELL_LOCKED, bool) = true; left->go->active = false; NetById(1301)->hidden.push_back({il2cpp_gchandle_new((Il2CppObject*)left->go, false), 1302}); M.out.clear(); };
          auto gone = [&]() { return NetById(1301)->hidden.empty() && !FLD(gw, O_WELL_MAG, FObj*); };
          auto stays = [&]() { return inHand(mine) && NetById(1306)->mine && KeyVrb((Il2CppObject*)VrbOf(mine)) == (Il2CppObject*)VrbOf(mine) && !NetById(1301)->mine && !NetById(1302)->mine; };
          came(); palmed(mine, left); NewGroup({VrbOf(gun), VrbOf(mine), VrbOf(left)}); bool had = PalmOutOfGun(*NetById(1301), 0); printf("  (palmed the one nobody sees: known %d, gone %d, yours stays %d)\n", had, gone(), stays());
          check(had && gone() && stays() && !asks(), "5981: a pistol's: your hand palmed the magazine nobody sees in your friend's gun: it's gone, and yours is still in your hand (121)");
          palmed(mine, mag); M.out.clear(); TakeJoined(); check(asks() == 1 && claims() == 1 && NetById(1302)->mine && inHand(mine), "5982: ...and the real one is palmed right after it (121)"); Drop(0); g_held[0] = {}; kill();
          came(); FObj *grip1 = New(&kObj), *lst = New(&kObj); grip1->go = left->go; FLD(lst, 0x10, void*) = MkArray({CompOf(left->go, &kStorable)}); FLD(lst, 0x18, int) = 1; FLD(grip1, 0x50, FObj*) = lst; NewGroup({VrbOf(gun), VrbOf(left)}); had = PalmOutOfGun(*NetById(1301), 0, (Il2CppObject*)grip1);
          check(had && gone() && stays(), "5983: ...a STANAG's, known by the grip your hand is on (121)"); Drop(0); g_held[0] = {}; kill();
          came(); FObj* p = New(&kPalm); p->go = mine->go; mine->go->comps.push_back(p); FLD(p, 0x20, FObj*) = CompOf(mine->go, &kMagazine); FLD(p, 0x38, int) = -1; mine->go->pos = {500, 0.1f, 0}; PalmLeftovers(0, NowSec() + 10); const bool far = !gone(); mine->go->pos = {500, 0.6f, 0}; PalmLeftovers(0, NowSec() + 20);
          check(far && gone() && stays(), "5984: ...and as you come near their gun with a magazine in your hand, it's gone before you palm (121)"); Drop(0); g_held[0] = {}; g_magIn[0] = {}; kill(); NA.offGpParents = gpWas; }
        // 3462, 3463: palming out of their gun leaves your hand on it; a gun in their hand counts as held (PALMHAND_OFF, PALMPISTOL_OFF)
        setup(); hold({500, 0.85f, 0}); palmed(mine, mag); JoinInto(mag->go, gun->go); NewGroup({VrbOf(gun), VrbOf(mine), VrbOf(mag)}); M.out.clear(); const bool took = PalmOutOfGun(*NetById(1301), 0), out = !FLD(CompOf(mag->go, &kMagazine), O_MAG_WELL, FObj*);
        printf("  (palmed out of the copy: took %d out %d theirs %d mine %d hand %d well %d host %d)\n", took, out, NetById(1302)->mine, NetById(1306)->mine, inHand(mine), NA.mWellRemove != nullptr, HostOf(*NetById(1302)) != nullptr);
        check(took && out && NetById(1302)->mine && NetById(1306)->mine && inHand(mine) && !PalmOutOfGun(*NetById(1301), 0), "3462: the magazine you palm leaves the copy of their gun at once, and both stay in your hand (121)"); Drop(0); g_held[0] = {}; kill();
        { setup(); auto* childWas = IT.mIsChildOf; IT.mIsChildOf = MI(+[](Il2CppObject* t, Il2CppObject* root, const MethodInfo*) { return t == root; }); auto oWas = orig_GunHeld; orig_GunHeld = [](Il2CppObject*, const MethodInfo*) { return false; }; const bool theirs = hk_GunHeld((Il2CppObject*)CompOf(gun->go, &kVrb), nullptr), mineIs = hk_GunHeld((Il2CppObject*)CompOf(gun2->go, &kVrb), nullptr); orig_GunHeld = oWas; IT.mIsChildOf = childWas;
          check(theirs && !mineIs, "3463: a pistol in your friend's hand counts as held: its magazine can be palmed (121)"); kill(); }
        PLM = mpWas; il2cpp_runtime_invoke = inv;
    }
    {   // 3221: knocked out by a swing, it flies (MAGFLY_OFF)
        static Vec3 flew; flew = {0, 0, 0}; auto linWas = H.mRbLinVel; auto angWas = H.mRbAngVel; auto getWas = H.mRbGetLin; H.mRbAngVel = nullptr; H.mRbGetLin = MI(+[](Il2CppObject*, const MethodInfo*) { return Vec3{0, 0, 1}; });
        H.mRbLinVel = MI(+[](Il2CppObject*, Vec3 v, const MethodInfo*) { flew = v; }); setup(); auto fly = [&](Vec3 v) { flew = {0, 0, 0}; MagFlies(*NetById(1303), *NetById(1304), v); return flew; };
        const Vec3 a = fly({0, 0, 3}), b = fly({0, 0, 30}), c = fly({0, 0.1f, 0}), d = fly({NAN, 0, 0}); const Quat was = gun2->go->rot; gun2->go->rot = {0, 0.70710678f, 0, 0.70710678f}; const Vec3 e = fly({0, 0, 3}); gun2->go->rot = was;
        check(fabsf(a.z - 4) < 1e-3f && fabsf(b.z - 7) < 1e-3f && c.z == 0 && d.z == 0 && fabsf(e.x - 3) < 1e-3f && fabsf(e.z - 1) < 1e-3f, "3221: a magazine knocked out by a swing flies the way the swing went, with the gun's own speed, never faster than 6 m/s"); kill(); H.mRbLinVel = linWas; H.mRbAngVel = angWas; H.mRbGetLin = getWas;
    }
    {   // 3222: given into their gun, it moves with that gun at once (MAGSEAT_OFF)
        setup(); hold({500, 0.9f, 0}); g_magSeat.mag = 1306, g_magSeat.gun = 1301, g_magSeat.at = NowSec(); LoseItem(*NetById(1306), 9, "your friend took %s from you"); const NetItem& n = *NetById(1306);
        check(n.kind == NK_ITEM && n.parent == 1301 && n.curKind == NK_ITEM && fabsf(n.rel.py + 0.1f) < 1e-3f, "3222: your magazine goes into your friend's gun: from that moment it moves with the gun, not where your hand left it"); Drop(0); g_held[0] = {}; kill();
    }
    {   // 3223: the hold waits for their word (MAGWAIT_OFF)
        setup(); pullIt(); const bool on = PartnerHolding(1); g_magPast[1].mag = 1302, g_magPast[1].at = NowSec(); FreeHandle(g_partHold[1].at); frame(); const bool waits = PartnerHolding(1); g_magPast[1].at = -1e9; frame();
        check(on && waits && !PartnerHolding(1), "3223: their magazine is out in your hand and its copy is made anew: the hold waits for their word, and is over without it"); kill();
    }
    {   // 3705: the same with a real hand of yours in their game (MAGGIVE_OFF)
        auto real = [&](double past) { setup(); pullIt(); PartHold& p = g_partHold[1]; const bool on = PartnerHolding(1); g_myPup[1].want = g_myPup[1].on = true; g_myPup[1].gun = 1301; g_myPup[1].since = NowSec(); p.puppet = true; for (auto& x : g_magShow) x = MagShow(); for (auto& c : g_magCame) c.at = -1e9; g_magPast[1].mag = 1302, g_magPast[1].at = past; FreeHandle(p.gp); p.gp = 0; PuppetHeld(*NetById(1301), p, 1, NowSec());
            const int r = on ? PartnerHolding(1) && g_myPup[1].want : -1; g_myPup[1] = MyPup(); g_magPast[1].at = -1e9; kill(); return r; };
        const int waits = real(NowSec()), over = real(-1e9); printf("  (its copy is made anew before their word: the hold goes on %d, long after: %d)\n", waits, over);
        check(waits == 1 && over == 0, "3705: ...with a real hand of yours in their game as well: their \"it's in your hand now\" still finds it holding on (121)");
    }
    {   // 5423: an attachment that comes off in your hand: its copy is made anew before their word (ATTACHGIVE_OFF)
        auto off = [&](int entry, bool yes, double wait) { setup(); PartHold& p = g_partHold[1]; p = PartHold(); p.entry = entry, p.gun = 1301; const bool on = PartnerHolding(1); g_myPup[1].want = true; g_myPup[1].on = yes; g_myPup[1].no = 900 + (uint32_t)(wait * 10) + yes; g_myPup[1].gun = 1301; g_myPup[1].since = NowSec(); p.puppet = true; FreeHandle(p.gp); p.gp = 0;
            PuppetHeld(*NetById(1301), p, 1, NowSec()); if (wait > 0 && PartnerHolding(1)) { usleep((useconds_t)(wait * 1e6)); PuppetHeld(*NetById(1301), p, 1, NowSec()); }
            const int r = on ? PartnerHolding(1) && g_myPup[1].want : -1; g_myPup[1] = MyPup(); kill(); return r; };
        const int waits = off(kAttachOffPart, true, 0), over = off(kAttachOffPart, true, 0.9); printf("  (a laser comes off, its place is gone from the copy: the hold goes on %d, 0.9 s later %d)\n", waits, over);
        check(waits == 1 && over == 0, "5423: a laser pulled off your friend's gun: your hand waits for it, as for a magazine, and not for ever (120)");
    }
    {   // 3224, 3225: the rounds in a magazine go with the magazine (ROUNDSINMAG_OFF)
        const bool mirWas = NA.mirrorOk; NA.mirrorOk = true; setup(); NetItem *g = NetById(1301), *own = NetById(1303); JoinInto(mag2->go, gun2->go); gun2->go->comps.push_back(CompOf(mag2->go, &kMagazine)); FObj* mg = CompOf(mag2->go, &kMagazine); FObj* rd = ((FObj**)((char*)FLD(mg, O_MAG_DISPLAYS, void*) + 0x20))[0];
        FreeHandle(own->magsArr); own->magsArr = il2cpp_gchandle_new((Il2CppObject*)MkArray({mg}), false); FLD(rd, O_DISPLAY_DATA, FObj*) = MkRound(false); DisplayGoOf(rd)->pos = {520, 0.95f, 0}; std::vector<PartEntry> out; own->mirror.clear(); ReadMirror(*own, out, NowSec(), 0.3);
        bool told = false; for (auto& e : out) if (e.flags & PE_ONMAG && e.flags & PE_ON) told |= fabsf(e.lp[1] - 0.05f) < 1e-3f; check(told, "3224: the rounds in the magazine of a gun are told as they sit in the magazine");
        FObj* disp = NewDisplay(nullptr, "Round"); g->mirror.assign(1, NetItem::Mirror{}); auto& m = g->mirror[0]; m.on = m.shown = m.onMag = true; m.def = m.shownDef = 77; m.at = NowSec(); m.rel = {0, 0.05f, 0, 0, 0, 0, 1}; m.disp = il2cpp_gchandle_new((Il2CppObject*)disp, false);
        mag->go->pos = {500, 0.86f, 0}; MoveMirror(*g, NowSec(), 0.011f); const float first = DisplayGoOf(disp)->pos.y; mag->go->pos = {500, 0.83f, 0}; MirrorLate(); const float then = DisplayGoOf(disp)->pos.y;
        check(fabsf(first - 0.91f) < 1e-3f && fabsf(then - 0.88f) < 1e-3f, "3225: ...and drawn there: they go along while it slides, also when it's moved later in the same picture"); FreeHandle(m.disp); g->mirror.clear(); own->mirror.clear(); g->ownHidden = false; FreeHandle(own->magsArr); NA.mirrorOk = mirWas; kill();
    }
    {   // 2317: P8 (MAGGRIPEVEN_OFF)
        auto lag = [&](int hz) { empty(); hold({500, 0.3f, 0}); g_magIn[0] = {}; double t = NowSec(); MagInFrame(0, t); MagInFrame(0, t); const float y = g_magIn[0].grip.py; mine->go->pos.y += 0.02f; for (int i = 0; i < hz / 9; i++) MagInFrame(0, t += 1.0 / hz); const float w = g_magIn[0].grip.py - y; kill(); return w; };
        const float a = lag(72), b = lag(144), c = lag(90); printf("  (how it sits in your hand, 0.11 s after a move of 20 mm: %.2f mm at 72, %.2f at 90, %.2f at 144)\n", a * 1000, c * 1000, b * 1000); check(a > 0.01f && fabsf(a - b) < 0.0005f && fabsf(a - c) < 0.0005f, "2317: how a magazine sits in your hand is evened out alike at 72, 90 and 144 pictures a second (P8)"); }
    {   // 2318: P7 (MAGLATENO_OFF)
        empty(); hold({500, 0.5f, 0}); g_partnerReqs.push_back({77, 1301, 2, NowSec(), true}); g_magGifts.push_back({77, 1306, NowSec()}); Wr a = PartnerMsg(NM_ANSWER, 1301, 3, 2, 77); a.u8(0), a.u8(MW_FULL); ReadMessage(a.s); const bool heard = g_partnerReqs.empty();
        Wr w; w.u8(NM_CLAIM), w.u32(1306), w.u32(5), w.u32(7); ReadMessage(w.s); check(heard && NetById(1306)->mine && FLD(g_hand[0], O_HOLD, FObj*) == mine, "2318: their no came after more than a second: the magazine stays in your hand when they grab at it (P7)"); kill(); }
    // ==== two clipped together: one item, a CompoundMagazine on it, a Magazine on each of two children; the second upside down 4 cm beside ====
    auto pairNow = [&](FObj* st) { for (int k = 0; k < 2; k++) { Pose p = PoseMul(GoPose((Il2CppObject*)st->go), k ? Pose{0.04f, 0, 0, 1, 0, 0, 0} : kNoPose); FObj* g = st->go->kids[k]; g->pos = PosOf(p); g->rot = {p.qx, p.qy, p.qz, p.qw}; } };
    auto makePair = [&](FObj* st, int a, int b) { FObj* go = st->go; FObj* one = CompOf(go, &kMagazine); go->comps.erase(std::find(go->comps.begin(), go->comps.end(), one)); FObj* pr = New(&kPair); pr->go = go; go->comps.push_back(pr);
        for (int k = 0; k < 2; k++) { FObj *g = New(&kGO, "half"), *m = k ? New(&kMagazine) : one; if (k) { memcpy(m->f, one->f, sizeof(m->f)); FObj* h = New(&kHolder); FLD(h, O_HOLDER_ROUNDS, char*) = MkList({}); FLD(m, O_MAG_HOLDER, FObj*) = h; FLD(m, O_MAG_WELL, FObj*) = nullptr; } m->go = g; g->go = go; g->comps = {m}; go->kids.push_back(g); SetMagRounds(g, k ? b : a); }
        pairNow(st); };
    auto half = [&](FObj* st, int k) { return CompOf(st->go->kids[k], &kMagazine); };
    NA.coupledType = getenv("COUPLED_OFF") ? nullptr : (Il2CppObject*)&kPair;
    empty(); makePair(copy, 3, 9); GuardCopy(*NetById(1305)); check(FLD(half(copy, 0), O_MAG_RECENT, float) > 1e8f && FLD(half(copy, 1), O_MAG_RECENT, float) > 1e8f, "two magazines clipped together in the friend's hand: no gun of yours takes in either of them by itself (121)"); kill();
    empty(); makePair(copy, 3, 9); Grab(0, gun2, true); g_held[0].vrb = (Il2CppObject*)VrbOf(gun2); g_held[0].interactable = (Il2CppObject*)InterOf(gun2); JoinInto(copy->go->kids[0], gun2->go); drops = g_forceDrops; TakeJoined();
    check(!claims() && !NetById(1305)->mine && KeyVrb((Il2CppObject*)VrbOf(copy)) == (Il2CppObject*)VrbOf(copy) && g_forceDrops == drops && FLD(g_hand[0], O_HOLD, FObj*) == gun2, "...one that did go in comes out again and stays theirs; the gun stays in your hand (121)");
    NetById(1305)->mine = NetById(1305)->heldLocal = true; NetById(1305)->kind = NK_WORLD; if (KeyVrb((Il2CppObject*)VrbOf(copy)) == (Il2CppObject*)VrbOf(copy)) JoinInto(copy->go->kids[0], gun2->go); drops = g_forceDrops; LoseItem(*NetById(1305), 9, "your friend had %s already: it stays with them");
    check(!NetById(1305)->mine && UAlive(NetById(1305)->key) && KeyVrb((Il2CppObject*)VrbOf(copy)) == (Il2CppObject*)VrbOf(copy) && FLD(g_hand[0], O_HOLD, FObj*) == gun2, "...they had it already: out of your gun, and your hand doesn't drop the gun (121)"); Drop(0); g_held[0] = {}; kill();
    // pulled out of their gun
    setup(); Unjoin(CompOf(gun2->go, &kWell)); makePair(mag, 5, 8); makePair(mag2, 5, 8); JoinInto(mag2->go->kids[0], gun2->go); FLD(CompOf(gun2->go, &kWell), O_WELL_LOCKED, bool) = true; mag->go->pos = {500, 0.9f, 0}; pairNow(mag); mag2->go->pos = {520, 0.9f, 0}; pairNow(mag2);
    on = pullIt(); drops = g_forceDrops; carry(); carry(); check(on && NetById(1302)->mine && FLD(hand, O_HOLD, FObj*) == mag && MagRounds(mag->go->kids[0]) == 5 && MagRounds(mag->go->kids[1]) == 8, "two clipped together pulled out of their gun: into your hand, both with their rounds (121)");
    carry(); check(!FLD(CompOf(gun2->go, &kWell), O_WELL_MAG, FObj*) && NetById(1303)->heldLocal && g_forceDrops == drops, "...and the gun stays in theirs (121)"); kill();
    // pushed into their gun, the second one: the item is upside down then
    empty(); makePair(mine, 2, 9); makePair(copy, 0, 0); hold({500, 0.5f, 0}); g_hand[0]->rot = mine->go->rot = {1, 0, 0, 0};
    auto pushPair = [&](float y) { g_hand[0]->pos = {499.96f, y, 0}; if (!g_magSlide[0].mag) mine->go->pos = {499.96f, y, 0}; pairNow(mine); frame(); pairNow(mine); };
    pushPair(0.5f); pushPair(0.5f); pushPair(0.82f); pushPair(0.86f); check(g_magSlide[0].mag && g_magSlide[0].which == 1 && !asks() && fabsf(mine->go->kids[1]->pos.x - 500) < 2e-3f && fabsf(mine->go->kids[1]->pos.y - 0.86f) < 2e-3f, "the second of two clipped together slides into their gun (121)");
    pushPair(0.9f); drops = g_forceDrops; carry(); check(FLD(CompOf(gun2->go, &kWell), O_WELL_MAG, FObj*) == half(copy, 1) && NetById(1305)->mine && MagRounds(copy->go->kids[0]) == 2 && MagRounds(copy->go->kids[1]) == 9, "...that one is seated there, and both have their rounds (121)");
    carry(); check(!NetById(1306)->mine && NetById(1303)->heldLocal && g_forceDrops == drops + 1 && !FLD(g_hand[0], O_HOLD, FObj*), "...your hand gives it, theirs keeps the gun (121)"); g_hand[0]->rot = {0, 0, 0, 1}; kill();
    {   // the two kinds of release that sit on the magazine itself (MAGKINDS_OFF: 3 cm of pulling took it out)
        MG.mHasInt = MI(HASINT); MG.offInts = 0x78; MG.offIntId = 0x20; MG.offIntSides = 0x28; MG.offPalm = 0x80; MG.offCount = 0x20;
        setup(); for (FObj* o : {mag, mag2}) { FObj *e = New(&kObj), *id = New(&kObj); FLD(e, 0x20, FObj*) = id; FLD(e, 0x28, int) = 2; FLD(CompOf(o->go, &kMagazine), 0x78, void*) = MkArray({e}); }
        on = pullIt(); carry(); carry(); check(on && inGun2(mag2) && !NetById(1302)->mine, "1950: a lever on the magazine itself: pulling alone doesn't take it out (120)");
        frame(); button = true; frame(); carry(); carry(); check(!inGun2(mag2) && NetById(1302)->mine && FLD(hand, O_HOLD, FObj*) == mag, "1951: ...A or X with your hand on it does (120)"); kill();
        setup(); for (FObj* o : {mag, mag2}) { FObj* set = New(&kObj); FLD(set, 0x20, int) = 1; FLD(CompOf(o->go, &kMagazine), 0x80, FObj*) = set; }
        on = pullIt(); carry(); carry(); check(on && inGun2(mag2) && !NetById(1302)->mine, "1952: only a second magazine lets it go: pulling doesn't either (120)"); kill();
        {   // that lever: only from certain grips of the magazine, only for a hand that both sides allow, and your thumb goes to it
            MG.offIntGps = 0x30; MG.offReachR = 0x38; MG.offReachL = 0x3c; MG.offPressR = 0x40; MG.offPressL = 0x44; MG.offUseReach = 0x48; MG.offReachAt = 0x4c; MG.offReachId = 0x50; MG.offTouchId = 0x58; MG.offPressId = 0x60; MG.mBlend = MI(BLEND); pressId = New(&kObj); const double skewWas = g_skew;
            auto lever = [&](int place, int sides) { setup(); wellSides = sides; for (FObj* o : {mag, mag2}) { FObj *e = New(&kObj), *id = New(&kObj); char* l = (char*)MkArray({nullptr}); *(int32_t*)(l + 0x20) = place; FLD(e, 0x20, FObj*) = id; FLD(e, 0x28, int) = 3; FLD(e, 0x30, void*) = l; FLD(e, 0x38, float) = FLD(e, 0x40, float) = 0.1f; FLD(e, 0x60, FObj*) = pressId; FLD(CompOf(o->go, &kMagazine), 0x78, void*) = MkArray({e}); }
                press = 0; pullIt(); carry(); carry(); frame(); button = true; for (int i = 0; i < 9; i++) g_skew += 0.03, frame(); };
            lever(1, 3); const bool other = asks() == 0 && press == 0; carry(); carry(); const bool in1 = inGun2(mag2); kill();
            lever(0, 1); const bool left = asks() == 0 && press == 0; carry(); carry(); const bool in2 = inGun2(mag2); kill();
            lever(0, 3); const bool thumb = press == 1 && asks() == 1; const std::string names = MagReleaseNames(*NetById(1303), (Il2CppObject*)CompOf(gun2->go, &kWell), (Il2CppObject*)CompOf(mag2->go, &kMagazine)); carry(); carry(); frame(); const bool out = NetById(1302)->mine && !inGun2(mag2) && press == 0; kill();
            check(other && in1 && left && in2, "1959: that lever does nothing for a hand at another grip of the magazine, or on the side the gun doesn't allow (120)");
            check(thumb && out, "1967: ...at the right one your thumb goes to it and pushes, it's out, and the thumb is back (120)");
            check(names.find("a lever for the hand on the magazine (1 of its grips, hands 3 and 3)") != std::string::npos, "1968: ...and the log says which kind of release a gun has (120)");
            wellSides = 3; g_skew = skewWas; MG.mBlend = nullptr; MG.offIntGps = MG.offReachR = 0;
        }
        MG.mHasInt = nullptr; MG.offInts = MG.offPalm = MG.offCount = 0;
    }
    {   // the friend's hand is a real one of the game over there (puppet.inc): that one takes it out, nothing here besides
        auto gpOf = [&](FObj* o) { return FLD((FObj*)ArrayAt(FLD(CompOf(o->go, &kMagazine), 0x70, void*), 0), 0x20, FObj*); };
        setup(); release(1, 3); pullIt(); carry(); carry(); TestPuppet(1, gpOf(mag2)); pushed = true; frame(); frame(); const bool stays = inGun2(mag2) && asks() == 0; int yes = 0; for (auto& f : M.out) yes += f.data[0] == NM_ANSWER;
        Wr w; w.u32(1304), w.u8(MB_BUTTON | MB_RIGHT), w.u32(9); Rd r(w.s); Wr o; uint8_t why = 0; const bool no = !MagOutDo(*NetById(1303), r, 1, o, why) && why == MW_HAND && inGun2(mag2);
        check(stays && !yes && no, "1969: their hand is a real one on your magazine: neither your release nor their button takes it out a second way (120)");
        g_magTheir[1].no = g_partHold[1].entry == kMagPart ? g_magPull[1].no : 0; TestPuppet(1, nullptr); frame(); carry(); carry(); check(mineNow() && MagRounds(mag->go) == 5, "1973: ...that hand is gone again: the way without it goes on (120)"); kill();
        setup(); pullIt(); { Il2CppObject *cw = (Il2CppObject*)CompOf(gun->go, &kWell), *cm = (Il2CppObject*)CompOf(mag->go, &kMagazine); NetItem& c = *NetById(1302); const float a = MagOwnPull(c, cw, cm, 0.9f, 0.4f, -1, 0.01f, false, nullptr); TestMyPuppet(1, 1301); const float b = MagOwnPull(c, cw, cm, 0.9f, 0.4f, -1, 0.01f, false, nullptr), far = MagOwnPull(c, cw, cm, 0.9f, 1.f, -1, 0.01f, false, nullptr); TestMyPuppet(1, 0);
          printf("  (your own pull: %.2f, %.2f, %.2f)\n", a, b, far); check(a == 0.9f && fabsf(b - 0.25f) < 0.02f && fabsf(far - 0.5f) < 0.001f, "1974: ...and here it follows your hand at once, never far from what they say (120)"); } kill();
        {   // MAGHAND_OFF: past the mouth it stays in your hand until it's yours
            setup(); pullIt(); TestMyPuppet(1, 1301); g_partHold[1].puppet = true; for (auto& r : g_magShow) r = MagShow(); for (auto& c : g_magCame) c = {}; MagShow& r = g_magShow[0]; r.mag = 1302, r.gun = 1301, r.n = 1, r.s[0].t = NowSec(), r.s[0].d = 0.7f, r.since = NowSec(); const double skewWas = g_skew; float step = 0, was = 0.9f;
            auto go = [&](int n) { for (int i = 0; i < n; i++) { g_skew += 0.011; mag->go->pos = {500, 0.9f, 0}; MagShowFrame(NowSec()); step = fmaxf(step, fabsf(mag->go->pos.y - was)); was = mag->go->pos.y; } };
            for (int i = 0; i < 30; i++) { at({500, 0.92f - 0.007f * i, 0}); r.at = NowSec(); go(1); } for (int i = 0; i < 20; i++) r.at = NowSec(), go(1); const float y = mag->go->pos.y, hy = hand->pos.y; r.end = true; r.at = NowSec(); NetById(1302)->kind = NK_WORLD; NetById(1302)->parent = 0; at({500.1f, 0.6f, 0}); go(15); const Vec3 later = mag->go->pos; go(60); const bool over = !r.mag && NowSec() - MagCameAt(1302) < 1;
            printf("  (past the mouth: %.3f with the hand at %.3f, then %.3f %.3f; largest step %.1f mm)\n", y, hy, later.x - 500, later.y, step * 1000); check(fabsf(y - (hy - 0.02f)) < 3e-3f && fabsf(later.x - 500.1f) < 3e-3f && fabsf(later.y - 0.58f) < 3e-3f && over, "3176: you pull their magazine out faster than their game says: it stays in your hand all the way, also once it's out there (120)"); TestMyPuppet(1, 0); g_partHold[1].puppet = false; g_skew = skewWas; for (auto& c : g_magCame) c = {}; kill();
        }
        setup(); release(0, 3); pullIt(); carry(); carry(); const bool known = g_magTheir[1].no != 0; NetById(1301)->kind = NK_WORLD; frame(); const bool mute = !PartnerHolding(1) && asks() == 0; NetById(1301)->kind = NK_RIGHT; grip = false; const double skewWas = g_skew; g_skew += 0.2; frame(); carry(); check(known && mute && !g_magTheir[1].no, "1975: your hand is off it, but it couldn't be said just then: it's said a moment later (120)"); g_skew = skewWas; kill();
    }
    // ==== the game's own well (0.45) ====
    if (!getenv("MAGNATIVE_OFF")) {
        enum { TICK = 1945, UNAFFIX }; enum { W_INT = 0x40, W_OFS = 0x48, W_LOCKAT = 0x4c, W_HAD = 0x54 }; static int ticks, unaffixed, joinedFrames; static bool refuse, release2, jump; jump = false; ticks = unaffixed = joinedFrames = 0; refuse = release2 = false;
        static FObj *h0; h0 = g_hand[0]; static decltype(il2cpp_runtime_invoke) inv; inv = il2cpp_runtime_invoke;
        MG.mTick = MI(TICK); MG.mUnaffix = MI(UNAFFIX); MG.offInteg = W_INT; MG.offPos = 0x20; MG.offLockAt = W_LOCKAT;
        static auto handOf = [](FObj* mg) { FObj* go = CompOf(mg->go, &kVrb) ? mg->go : mg->go->go; for (FObj* h : g_hand) if (FObj* o = FLD(h, O_HOLD, FObj*)) if (o->go == go) return h; return (FObj*)nullptr; };
        il2cpp_runtime_invoke = [](const MethodInfo* m, void* self, void** a, Il2CppObject** exc) -> Il2CppObject* {
            static struct { void* k; void* mon; bool v; } box = {}; auto yes = [&](bool v) { *exc = nullptr; box.v = v; return (Il2CppObject*)&box; }; FObj* w = (FObj*)self;
            const float seat = w && w->go ? w->go->pos.y - 0.1f : 0;
            if (jump && m == NA.mForceDrop) { *exc = nullptr; FLD(h0, O_HOLD_IN, FObj*) = FLD(h0, O_HOLD, FObj*) = nullptr; return nullptr; }
            if (jump && m == MG.mGrab) { *exc = nullptr; Grab(self == g_hand[1], CompOf(((FObj*)a[0])->go, &kStorable), true); return nullptr; }
            if (m == NA.mWellInsert) { FObj *mg = (FObj*)a[0]; float at = *(float*)a[1]; if (FLD(w, O_WELL_MAG, FObj*) || refuse || FLD(mg, O_MAG_RECENT, float) > 1e8f) return yes(false);
                if (at < 0) { at = (mg->go->pos.y - (seat - 0.08f)) / 0.08f; if (at < -0.15f || at > 0.4f || fabsf(mg->go->pos.x - w->go->pos.x) > 0.03f) return yes(false); at = at < 0 ? 0 : at; }
                JoinInto(mg->go, w->go); FObj* in = New(&kObj); FLD(in, 0x20, float) = at; FLD(w, W_INT, FObj*) = in; FLD(w, W_HAD, bool) = false; return yes(true); }
            if (m == MG.mUnaffix) { *exc = nullptr; unaffixed++; FObj *gv = w, *mv = (FObj*)a[0], *c = FLD(mv, O_VRB_PARENT, FObj*); if (c && FLD(gv, O_VRB_PARENT, FObj*) == c) { FLD(mv, O_VRB_PARENT, FObj*) = nullptr; FLD(c, O_COMP_CHILDREN, char*) = MkList({gv}); } return nullptr; }
            if (m == NA.mWellRemove) { *exc = nullptr; if (FObj* mg = FLD(w, O_WELL_MAG, FObj*)) { FObj* mv = CompOf(CompOf(mg->go, &kVrb) ? mg->go : mg->go->go, &kVrb); if (FLD(mv, O_VRB_PARENT, FObj*)) Unjoin(w); else FLD(w, O_WELL_MAG, FObj*) = nullptr, FLD(mg, O_MAG_WELL, FObj*) = nullptr, FLD(w, O_WELL_LOCKED, bool) = false; } return nullptr; }
            if (m == MG.mTick) { *exc = nullptr; ticks++; FObj *mg = FLD(w, O_WELL_MAG, FObj*), *in = FLD(w, W_INT, FObj*); if (!mg) return nullptr; if (FLD(CompOf(CompOf(mg->go, &kVrb) ? mg->go : mg->go->go, &kVrb), O_VRB_PARENT, FObj*)) joinedFrames++;
                float &pos = FLD(in, 0x20, float), &ofs = FLD(w, W_OFS, float); bool &had = FLD(w, W_HAD, bool), &lock = FLD(w, O_WELL_LOCKED, bool); const float was = pos; FObj* h = handOf(mg);
                if (h && !had) ofs = pos * 0.08f - h->pos.y; had = h != nullptr;
                if (lock && release2) lock = false;
                if (lock) { pos = 1; return nullptr; }
                float want = h ? (h->pos.y + ofs) / 0.08f : pos - 0.3f; pos += (want - pos) * (h ? 0.7f : 1); if (was < 0.8f && pos >= 0.8f && want < 1.05f) pos = 0.799f;  // the catch: wants more
                if (pos >= 1 || (was >= 0.8f && pos > was)) { pos = 1; lock = true; } else if (pos <= -0.1f) { if (h) mg->go->pos = h->pos; FLD(w, O_WELL_MAG, FObj*) = nullptr; FLD(mg, O_MAG_WELL, FObj*) = nullptr; }
                return nullptr; }
            return inv(m, self, a, exc); };
        auto cw = [&]() { return CompOf(gun->go, &kWell); }; auto depth = [&]() { return FLD(FLD(cw(), W_INT, FObj*), 0x20, float); };
        auto mv = [&](float y) { g_hand[0]->pos = {500, y, 0}; if (!g_magNat[0].mag) mine->go->pos = {500, y, 0}; for (int i = 0; i < 6; i++) { g_partnerReqs.empty(); frame(); if (g_magNat[0].mag) g_magNat[0].since -= 1; } };
        auto start = [&]() { empty(); GuardCopy(*NetById(1301)); ticks = unaffixed = joinedFrames = 0; refuse = release2 = false; hold({500, 0.5f, 0}); mv(0.5f); mv(0.815f); };
        start(); check(g_magNat[0].mag == 1306 && FLD(cw(), O_WELL_MAG, FObj*) == CompOf(mine->go, &kMagazine) && !g_magSlide[0].mag && ticks > 0, "your magazine at the mouth of your friend's gun: the well of its copy takes it in, the game's own way (1660)");
        check(unaffixed == 1 && !joinedFrames && KeyVrb((Il2CppObject*)VrbOf(mine)) == (Il2CppObject*)VrbOf(mine) && NetById(1306)->mine && !NetById(1301)->mine && !claims() && FLD(g_hand[0], O_HOLD, FObj*) == mine, "...it's never part of their gun: nothing claimed, still in your hand (1661)");
        mv(0.86f); usleep(35000); mv(0.86f); check(fabsf(depth() - 0.56f) < 0.03f && fabsf(mine->go->pos.y - (0.82f + 0.08f * depth())) < 1e-3f && !asks() && VrbOf(mine)->kin && fabsf(g_magSlideSaid[0].last.a[0] - depth()) < 0.2f, "...it slides as the well has it, and their game is told how deep (1662)");
        mv(0.888f); check(depth() < 0.8f && !asks(), "...the catch holds it: not in yet (1663)");
        { hk_WellUpdate((Il2CppObject*)cw(), nullptr); } int t0 = ticks; hk_WellUpdate((Il2CppObject*)cw(), nullptr); check(ticks == t0, "...and the copy's well doesn't run by itself besides (1664)");
        mv(0.79f); check(!g_magNat[0].mag && !FLD(cw(), O_WELL_MAG, FObj*) && !VrbOf(mine)->kin && !asks() && NetById(1306)->mine, "...pulled out again: loose in your hand, nothing was asked (1665)");
        mv(0.7f); mv(0.815f); mv(0.905f); check(asks() == 1 && FLD(cw(), O_WELL_LOCKED, bool) && NetById(1306)->mine, "...pushed past the catch: it clicks, and their game is asked, once (1666)");
        drops = g_forceDrops; int ins = g_inserts; (void)ins; carry(); check(inGun2(copy) && NetById(1305)->mine && MagRounds(copy->go) == 4 && FLD(CompOf(gun2->go, &kWell), O_WELL_LOCKED, bool), "...it's in their gun for real, with your rounds (1667)");
        carry(); check(!NetById(1306)->mine && !g_magNat[0].mag && !FLD(cw(), O_WELL_MAG, FObj*) && !FLD(g_hand[0], O_HOLD, FObj*) && NetById(1303)->heldLocal && !NetById(1301)->mine && g_forceDrops == drops + 1, "...your hand gives it, the well of the copy is empty, the gun stays theirs (1668)"); kill();
        start(); mv(0.905f); { uint32_t no = g_magIn[0].no; static const std::string none; Rd r(none); MagInAnswer(no, 1301, PA_NO, MW_FIT, r); } frame(); check(g_magNat[0].mag && !g_magNat[0].asked && NetById(1306)->mine, "...they say no: it's loose in the well, and yours (1669)"); mv(0.7f); check(!g_magNat[0].mag && NetById(1306)->mine, "...and comes out (1670)"); kill();
        start(); mv(0.86f); Drop(0); NetById(1306)->heldLocal = false; g_held[0] = {}; for (int i = 0; i < 6; i++) frame(); check(!g_magNat[0].mag && !VrbOf(mine)->kin && NetById(1306)->mine && !asks(), "...let go half way: it slides out by its weight and falls (1671)"); kill();
        start(); mv(0.86f); NetById(1301)->kind = NK_WORLD; frame(); check(!g_magNat[0].mag && !FLD(cw(), O_WELL_MAG, FObj*) && !VrbOf(mine)->kin && NetById(1306)->mine && FLD(g_hand[0], O_HOLD, FObj*) == mine, "...they let go of the gun meanwhile: the magazine stays in your hand (1672)"); kill();
        start(); mv(0.86f); MakeMine(1301); check(!g_magNat[0].mag && NetById(1306)->mine && !VrbOf(mine)->kin, "...the gun becomes yours meanwhile: the same (1673)"); kill();
        start(); check(MagNatSounds() == nullptr, "...a sound outside of it is nobody's (1674)"); kill();
        // out: still in the well, in your hand
        for (int late = 0; late < 2; late++) { setup(); release(0, 3); GuardCopy(*NetById(1301)); FLD(cw(), W_LOCKAT, float) = 0.8f; FLD(CompOf(gun2->go, &kWell), W_LOCKAT, float) = 0.8f; pullIt(); carry(); carry(); pushed = true; drops = g_forceDrops; frame(); check(!inGun2(mag2) && VrbOf(mag2)->kin && fabsf(mag2->go->pos.y - 0.9f) < 2e-3f, "their release with your hand on the magazine: in their game it stays where it is until it's yours (1675)");
            pushed = false; carry(); check(NetById(1302)->mine && g_magNat[1].mag == 1302 && FLD(hand, O_HOLD, FObj*) == mag && fabsf(depth() - 0.77f) < 0.02f && MagRounds(mag->go) == 5 && !NetById(1301)->mine, "...it's yours, just short of the catch, with your hand on it (1676)");
            frame(); const float y = hand->pos.y; auto go = [&](float d) { hand->pos.y = hp->pos.y = y + d; for (int i = 0; i < 6; i++) { frame(); if (g_magNat[1].mag) g_magNat[1].since -= 1; } };
            go(-0.03f); check(fabsf(depth() - 0.395f) < 0.03f && fabsf(mag->go->pos.y - (0.82f + 0.08f * depth())) < 1e-3f, "...your hand pulls it out along the well (1677)");
            carry(); if (!late) { go(-0.08f); check(!g_magNat[1].mag && NetById(1302)->mine && !VrbOf(mag)->kin && FLD(hand, O_HOLD, FObj*) == mag, "...and it's free, in your hand (1678)"); }
            else { M.out.clear(); NetById(1302)->claimed = false; go(0.03f); check(asks() == 1 && FLD(cw(), O_WELL_LOCKED, bool), "...or pushes it in again: it clicks, their game is asked (1679)"); }
            kill(); }
        {   // 2314: P2 (MAGFULL_OFF)
            auto no = [&](uint8_t why) { static const std::string none; Rd r(none); if (g_magIn[0].no) MagInAnswer(g_magIn[0].no, 1301, PA_NO, why, r); }; const double skewWas = g_skew;
            start(); mv(0.905f); const bool one = asks() == 1; NetById(1302)->kind = NK_ITEM; NetById(1302)->parent = 1301; NetById(1302)->cur = {500, 0.9f, 0, 0, 0, 0, 1}; for (int i = 0; i < 30; i++) { no(MW_FULL); g_skew += 0.05; frame(); } const int full = asks(); const bool out = !g_magNat[0].mag && !FLD(cw(), O_WELL_MAG, FObj*) && !VrbOf(mine)->kin && NetById(1306)->mine && FLD(g_hand[0], O_HOLD, FObj*) == mine;
            NetById(1302)->kind = NK_WORLD; NetById(1302)->parent = 0; mv(0.7f); mv(0.815f); const bool again = g_magNat[0].mag == 1306; kill();
            start(); mv(0.905f); for (int i = 0; i < 80; i++) { no(MW_FIT); g_skew += 0.05; frame(); } const int fit = asks(); const bool out2 = !g_magNat[0].mag && NetById(1306)->mine && !VrbOf(mine)->kin; kill(); g_skew = skewWas;
            printf("  (asked %d times for a full gun, %d for one that never takes it)\n", full, fit); check(one && full == 1 && out && again && fit <= 4 && out2, "2314: their gun got another magazine first: yours comes out of it again, asked once, no row of clicks; and one it won't have isn't asked for for ever (P2)");
        }
        {   // 2315: P3 (MAGHANG_OFF)
            setup(); release(0, 3); GuardCopy(*NetById(1301)); FLD(cw(), W_LOCKAT, float) = FLD(CompOf(gun2->go, &kWell), W_LOCKAT, float) = 0.8f; pullIt(); carry(); carry(); pushed = true; frame(); const bool hangs = !inGun2(mag2) && VrbOf(mag2)->kin; grip = false; frame(); carry(); const bool falls = !VrbOf(mag2)->kin && NetById(1304)->mine && !NetById(1302)->mine; pushed = false; kill();
            setup(); GuardCopy(*NetById(1301)); FLD(cw(), W_LOCKAT, float) = FLD(CompOf(gun2->go, &kWell), W_LOCKAT, float) = 0.8f; pullIt(); carry(); const bool hangs2 = !inGun2(mag2) && VrbOf(mag2)->kin; grip = false; frame(); carry(); frame(); carry(); const bool falls2 = !VrbOf(mag2)->kin && NetById(1304)->mine && !NetById(1302)->mine; kill();
            printf("  (hangs %d, falls %d; without a release %d, %d)\n", hangs, falls, hangs2, falls2); check(hangs && falls && hangs2 && falls2, "2315: they let the magazine out for your hand, and it had just let go: it falls at once, it doesn't hang in the air (P3)");
        }
        {   // 2316: P4 (MAGGONE_OFF)
            start(); mv(0.86f); const bool in = g_magNat[0].mag == 1306 && VrbOf(mine)->kin; const double skewWas = g_skew; g_skew += 11; const bool live = PeerLive(); PartnerFrame(NowSec()); MagFrame(NowSec());
            check(in && !live && !g_magNat[0].mag && !VrbOf(mine)->kin && !FLD(cw(), O_WELL_MAG, FObj*) && NetById(1306)->mine && FLD(g_hand[0], O_HOLD, FObj*) == mine, "2316: nothing is heard of your friend any more with your magazine half in their gun: it's loose in your hand (P4)"); g_skew = skewWas; kill();
        }
        start(); refuse = true; mv(0.7f); mv(0.815f); check(!g_magSlide[0].mag && !g_magNat[0].mag, "...a well that says no (turned wrong, another kind): nothing, as on your own gun (1680)"); kill();
        {   // 0.46: the hand on it isn't given to the copy's main grip (MAGGRAB_OFF)
            auto entry = [&](FObj* o) { return (FObj*)ArrayAt(FLD(CompOf(o->go, &kMagazine), 0x70, void*), 0); }; MG.offOwnHold = 0x30; MG.offGive = 0x31;
            empty(); GuardCopy(*NetById(1301)); refuse = false; FLD(entry(mine), 0x30, bool) = false; FLD(entry(mine), 0x31, bool) = true; hold({500, 0.5f, 0}); mv(0.5f); mv(0.815f); const bool in = g_magNat[0].mag == 1306, stays = FLD(entry(mine), 0x30, bool) && !FLD(entry(mine), 0x31, bool);
            // ...and if it jumps there all the same
            const size_t gpWas = NA.offGrabPoint; NA.offGrabPoint = 0x40; FObj *group = FLD(VrbOf(gun), O_VRB_PARENT, FObj*), *gin = group ? CompOf(group->go, &kInter) : InterOf(gun), *main = New(&kObj); main->go = gun->go; Drop(0); FLD(h0, O_HOLD_IN, FObj*) = gin; FLD(h0, 0x40, FObj*) = main; jump = true; BM.tried = true;
            const bool has = PartnerHas((Il2CppObject*)gin); jump = false; FLD(h0, 0x40, FObj*) = nullptr; NA.offGrabPoint = gpWas;
            check(in && has && FLD(h0, O_HOLD, FObj*) == mine && !NetById(1301)->mine && !claims() && g_magNat[0].mag == 1306, "1954: a hand that jumps from the magazine to their gun: back on the magazine, the gun isn't claimed (120)");
            Drop(0); g_held[0] = {}; hold({500, 0.815f, 0}); mv(0.7f); mv(0.6f); check(in && stays && !g_magNat[0].mag && !FLD(entry(mine), 0x30, bool) && FLD(entry(mine), 0x31, bool), "1953: in the well of their gun your hand stays on the magazine; out of it all is as it was (120)"); MG.offOwnHold = MG.offGive = 0; kill();
        }
        {   // the copy came with a magazine in its well, switched off (MAGWELLCLEAR_OFF)
            FObj* left = nullptr; auto came = [&]() { left = MakeItem("Item_Mag", {500, 0.9f, 0}, 0); JoinInto(left->go, gun->go); FLD(cw(), O_WELL_LOCKED, bool) = true; left->go->active = false; NetById(1301)->hidden.push_back({il2cpp_gchandle_new((Il2CppObject*)left->go, false), 1302}); };
            empty(); came(); GuardCopy(*NetById(1301)); hold({500, 0.5f, 0}); mv(0.5f); mv(0.82f); check(g_magNat[0].mag == 1306 && !g_magSlide[0].mag && NetById(1301)->hidden.empty() && FLD(cw(), O_WELL_MAG, FObj*) == CompOf(mine->go, &kMagazine), "1955: a leftover in the well of the copy makes room for your magazine: the game's own way in (120)"); kill(); if (Live(left)) Kill(left->go);
            setup(); release(0, 3); came(); GuardCopy(*NetById(1301)); FLD(cw(), W_LOCKAT, float) = 0.8f; pullIt(); carry(); carry(); pushed = true; frame(); pushed = false; carry();
            check(NetById(1302)->mine && g_magNat[1].mag == 1302 && fabsf(depth() - 0.77f) < 0.02f && FLD(hand, O_HOLD, FObj*) == mag, "1956: ...and for the one that comes out: it slides out along the well under your hand (120)"); Drop(1); kill(); if (Live(left)) Kill(left->go);
        }
        {   // one that came out of a gun a moment ago, by whichever way (MAGCLEAR_OFF)
            empty(); GuardCopy(*NetById(1301)); refuse = release2 = false; const double skewWas = g_skew; hold({500, 0.5f, 0}); MagCame(1306); mv(0.5f); mv(0.815f); const bool waits = !g_magNat[0].mag; mv(0.5f); g_skew += 0.25; mv(0.5f); mv(0.815f); const bool then = g_magNat[0].mag == 1306; for (auto& c : g_magCame) c = {}; g_skew = skewWas; kill();
            check(waits && then, "3177: a magazine that just came out of their gun has to be away from the well for a moment before it takes it in again (120)");
        }
        {   // two given at the same time, out of two guns; and a level change in the middle
            setup(); refuse = false; JoinInto(mine->go, gun->go); NetById(1301)->mine = true; Wr o; uint8_t why = 0; auto give = [&](uint32_t id, FObj* m, FObj* g) { return MagGive(NetById(id), (Il2CppObject*)CompOf(m->go, &kMagazine), (Il2CppObject*)CompOf(g->go, &kWell), o, why); };
            const bool both = give(1304, mag2, gun2) && give(1306, mine, gun) && VrbOf(mag2)->kin && VrbOf(mine)->kin; const double skewWas = g_skew; g_skew += 1.6; frame(); check(both && !VrbOf(mag2)->kin && !VrbOf(mine)->kin && !g_magOut[0].id && !g_magOut[1].id && FLD(CompOf(mag2->go, &kMagazine), O_MAG_RECENT, float) < 0, "1976: two magazines given at once and nobody takes them: neither stays hanging in the air (120)"); g_skew = skewWas; kill();
            start(); mv(0.86f); const bool half = g_magNat[0].mag == 1306; g_netLevel = 8; frame(); const bool off = !g_magNat[0].mag && !FLD(cw(), O_WELL_MAG, FObj*) && !VrbOf(mine)->kin; kill(); g_net.clear(); for (int i = 0; i < 5; i++) frame(); bool left = PartnerHolding(0) || PartnerHolding(1) || g_magOut[0].id || g_magOut[1].id || !g_magGifts.empty() || !g_magTell.empty(); g_netLevel = 7; M.out.clear();
            setup(); release(0, 3); pullIt(); carry(); carry(); g_netLevel = 8; kill(); g_net.clear(); for (int i = 0; i < 5; i++) frame(); left |= PartnerHolding(1) || g_magTheir[1].no || g_magOff[1].mag; check(half && off && !left, "1977: the level changes with a magazine half in, or your hand on theirs: nothing of it is left (120)"); g_netLevel = 7; M.out.clear();
        }
        {   // the magazine in the owner's gun, shown as deep as it is (MAGDEPTH_OFF)
            setup(); GuardCopy(*NetById(1301)); FObj *w2 = CompOf(gun2->go, &kWell), *in = New(&kObj); FLD(w2, W_INT, FObj*) = in; FLD(in, 0x20, float) = 1; for (auto& r : g_magShow) r = MagShow(); g_magTell.clear(); g_magShown.mag = 0;
            std::vector<std::pair<double, HandEntry>> way; double said = -1e9; HandEntry old = {}; float was = 0.9f, step = 0, low = 1; int steps = 0; const double skewWas = g_skew;
            auto hear = [&](HandEntry e) { e.id = 1301; e.a[1] = 1302; char buf[12 + sizeof(e)]; memcpy(buf, "H3J1", 4); memcpy(buf + 4, &E.peerSession, 4); memcpy(buf + 8, &g_netLevel, 4); memcpy(buf + 12, &e, sizeof(e)); OnPartPacket(buf, sizeof(buf)); };
            auto play = [&](double secs, float from, float to, bool lock) { for (int k = 0, c = (int)(secs / 0.008); k < c; k++) {
                g_skew += 0.008; FLD(w2, O_WELL_LOCKED, bool) = lock; FLD(in, 0x20, float) = lock ? 1 : from + (to - from) * (k + 1) / c; frame(); const double now = NowSec();
                for (auto& s : g_magTell) if (s.mag == 1304 && s.sent != said) { said = s.sent; if (!old.id) old = s.last; if (rand() % 100 >= 15) way.push_back({now + (rand() % 20) * 0.001, s.last}); }
                for (size_t i = 0; i < way.size();) if (way[i].first <= now) { hear(way[i].second); way.erase(way.begin() + (long)i); } else i++;
                const float y = mag->go->pos.y; step = fmaxf(step, fabsf(y - was)); steps += fabsf(y - was) > 1e-5f; was = y; low = fminf(low, y); } };
            play(0.1, 1, 1, true); const bool quiet = said < 0; play(0.4, 1, 0, false); play(0.1, 0, 0, false); const float out = low, most = step; const int moved = steps; play(0.3, 0, 1, false); play(0.2, 1, 1, true); printf("  (a magazine sliding out in their gun: to %.3f, largest step %.1f mm in a frame, moving in %d frames)\n", out, most * 1000, moved);
            check(quiet && fabsf(out - 0.82f) < 2e-3f && moved > 40 && most < 0.0055f, "1957: a magazine that slides in the owner's gun is shown sliding here, as deep as it is and evenly, with packets lost and late (120)");
            bool over = true; for (auto& r : g_magShow) over &= !r.mag; hear(old); for (auto& r : g_magShow) over &= !r.mag; check(moved > 0 && over && fabsf(mag->go->pos.y - 0.9f) < 1e-3f, "1958: ...seated again it's left alone, also by an old packet (120)");
            g_skew = skewWas; g_magTell.clear(); kill();
        }
        {   // 5901 to 5905: a friend's gun shakes in your game; two palmed magazines go in as one; one your friend holds isn't palmed
            enum { W_MOVE = 0x80, W_OUT = 0x84, W_WAY = 0x88, W_LEN = 0x8c, W_Z = 0x90, STOP = 5901, TIMER, TRIG }; static FClass kPalm2{"MagazinePalming"}; static decltype(il2cpp_runtime_invoke) inv5; inv5 = il2cpp_runtime_invoke; static FObj *sMine, *sCopy, *sMag, *sGun, *pa, *pb; static bool pair, shut; static float rest; pair = shut = false; rest = 0;
            sMine = mine; const auto mgWas5 = MG; const auto plmWas = PLM; const auto ptWas5 = PT; MG.offHingeMove = W_MOVE; MG.offExtract = W_OUT; MG.offWay = W_WAY; MG.offLen = W_LEN;
            il2cpp_runtime_invoke = [](const MethodInfo* m, void* self, void** a, Il2CppObject** exc) -> Il2CppObject* {
                static struct { void* k; void* mon; bool v; } box = {}; FObj* w = (FObj*)self;
                if (m == PLM.mStop) { *exc = nullptr; for (FObj* p : {pa, pb}) FLD(p, 0x38, int) = -1, FLD(p, 0x40, FObj*) = nullptr, FLD(CompOf(p->go, &kVrb), O_VRB_PARENT, FObj*) = nullptr; pair = false; return nullptr; }
                if (m == PT.mTimerSet) { *exc = nullptr; rest = *(float*)a[0]; return nullptr; }
                if (m == PT.mTrigger || (m == PT.mGrip && shut)) { *exc = nullptr; box.v = shut; return (Il2CppObject*)&box; }
                if (m == NA.mWellInsert && pair) {  // one of a pair: the other one comes along into the group
                    Il2CppObject* r = inv5(m, self, a, exc); if (r && *(bool*)((char*)r + 0x10)) NewGroup({VrbOf(sGun), CompOf(pa->go, &kVrb), CompOf(pb->go, &kVrb)}); return r; }
                if (m == MG.mUnaffix && pair) { *exc = nullptr; FLD(w, O_VRB_PARENT, FObj*) = nullptr; NewGroup({CompOf(pb->go, &kVrb), CompOf(pa->go, &kVrb)}); return nullptr; }  // only from the gun: the two stay one
                if (m == NA.mWellRemove && pair) { *exc = nullptr; if (FObj* mg = FLD(w, O_WELL_MAG, FObj*)) FLD(w, O_WELL_MAG, FObj*) = nullptr, FLD(mg, O_MAG_WELL, FObj*) = nullptr, FLD(w, O_WELL_LOCKED, bool) = false;
                    if (FLD(VrbOf(sGun), O_VRB_PARENT, FObj*) == FLD(CompOf(pa->go, &kVrb), O_VRB_PARENT, FObj*)) FLD(VrbOf(sGun), O_VRB_PARENT, FObj*) = nullptr, NewGroup({CompOf(pb->go, &kVrb), CompOf(pa->go, &kVrb)}); return nullptr; }
                if (m == MG.mTick) { FObj* mg = FLD(w, O_WELL_MAG, FObj*); FObj* h = mg ? handOf(mg) : nullptr; if (!h && pair) h = h0;  // the AK's rule: so far forward against the gun, and it's out
                    if (h && !FLD(w, W_HAD, bool)) FLD(w, W_Z, float) = h->pos.z - w->go->pos.z;
                    if (h && mg && !FLD(w, O_WELL_LOCKED, bool) && fabsf(h->pos.z - w->go->pos.z - FLD(w, W_Z, float)) > FLD(w, W_MOVE, float)) { *exc = nullptr; FLD(w, O_WELL_MAG, FObj*) = nullptr; FLD(mg, O_MAG_WELL, FObj*) = nullptr; return nullptr; } }
                return inv5(m, self, a, exc); };
            auto game = [&]() { FObj* w = cw(); FLD(w, W_MOVE, float) = 0.004f; FLD(w, W_OUT, float) = 0; FLD(w, W_WAY, int) = 2; FLD(w, W_LEN, float) = 0.1f; sGun = gun, sMine = mine, sCopy = copy, sMag = mag; };
            auto shake = [&](float mm) { int in = 0; for (int i = 0; i < 40; i++) { gun->go->pos.z = (i & 1 ? mm : -mm) * 0.001f; frame(); if (g_magNat[0].mag) g_magNat[0].since -= 1, in++; } gun->go->pos.z = 0; return in; };
            start(); game(); mv(0.86f); const int in = shake(8); const float left = FLD(cw(), W_MOVE, float); const bool still = g_magNat[0].mag == 1306; shake(50); printf("  (their gun shakes by 8 mm: in the well for %d of 40 pictures; the game's own number is %.3f again)\n", in, left);
            check(in == 40 && still && left == 0.004f && !g_magNat[0].mag, "5901: your friend's gun shakes by a few millimetres in your game: your magazine stays on its way into it, and a real pull still takes it out (121)"); kill();
            PLM = {}; PLM.tried = PLM.ok = true; PLM.type = (Il2CppObject*)&kPalm2; PLM.offMag = 0x20; PLM.offIndex = 0x38; PLM.offOther = 0x40; PLM.offTimer = 0x74; PLM.mStop = MI(STOP); PT.mTimerSet = MI(TIMER); PT.mTrigger = MI(TRIG);
            auto palmed = [&](FObj* a, FObj* b) { FObj** to[2] = {&pa, &pb}; FObj* on[2] = {a, b}; for (int i = 0; i < 2; i++) { FObj* p = New(&kPalm2); p->go = on[i]->go; on[i]->go->comps.push_back(p); FLD(p, 0x20, FObj*) = CompOf(on[i]->go, &kMagazine); *to[i] = p; }
                FLD(pa, 0x40, FObj*) = pb; FLD(pb, 0x40, FObj*) = pa; FLD(pa, 0x38, int) = FLD(pb, 0x38, int) = 0; NewGroup({VrbOf(b), VrbOf(a)}); pair = true; };  // the other one leads the body: the one going in isn't the group's root
            auto inHand = [&](FObj* m) { return FLD(h0, O_HOLD, FObj*) == m; };
            auto move = [&](float y) { g_hand[0]->pos = {500, y, 0}; for (int i = 0; i < 6; i++) { if (!g_magNat[0].mag) { mine->go->pos = {500, y, 0}; mag->go->pos = {500, y - 0.15f, 0}; if (pair) FLD(VrbOf(mine), O_VRB_PARENT, FObj*)->go->pos = mag->go->pos; } frame(); if (g_magNat[0].mag) g_magNat[0].since -= 1; } };
            empty(); GuardCopy(*NetById(1301)); refuse = release2 = false; hold({500, 0.5f, 0}); NetById(1302)->mine = true; NetById(1302)->heldLocal = false; game(); FLD(cw(), W_MOVE, float) = 1; g_palmKeep[0] = {}; g_palmAway[0] = false; g_palmOut[0] = 0; palmed(mine, mag); move(0.5f); move(0.815f);
            const bool went = g_magNat[0].mag == 1306 && PalmMateItem(*NetById(1306)) == NetById(1302) && !g_palmKeep[0].mag && inHand(mine); move(0.86f); const bool slides = g_magNat[0].mag == 1306 && fabsf(depth() - 0.56f) < 0.05f && !asks();
            check(went && slides && !claims() && !NetById(1301)->mine, "5902: two palmed magazines at your friend's gun: one goes in with the other still on it, as on your own gun (121)");
            move(0.905f); const bool asked = asks() == 1 && NetById(1306)->mine; M.out.empty(); carry(); carry(); const bool given = !NetById(1306)->mine && NetById(1302)->mine && inHand(mag) && !g_magNat[0].mag && !VrbOf(mag)->kin && !NetById(1301)->mine && !FLD(cw(), O_WELL_MAG, FObj*);
            printf("  (asked %d; then theirs %d, the other one in the hand %d, still %d, in the well %d)\n", asked, !NetById(1306)->mine, inHand(mag), VrbOf(mag)->kin, FLD(cw(), O_WELL_MAG, FObj*) != nullptr);
            check(asked && given, "5903: ...it clicks, their game takes it, and the other one is in your hand, loose (121)");
            shut = true; g_palmShut[0] = true; rest = 0; NetById(1302)->heldLocal = true; NetById(1302)->heldHand = 0; PalmTheirsFrame(0); const bool waits = rest > 0; shut = false; PalmTheirsFrame(0); rest = 0; PalmTheirsFrame(0); check(waits && rest == 0, "5904: ...and a hand that stays closed doesn't palm the first one out of their gun again (121)");
            Drop(0); g_held[0] = {}; g_magIn[0] = {}; g_palmShut[0] = false; kill();
            setup(); game(); hold({500, 0.85f, 0}); NetById(1302)->kind = NK_RIGHT; NetById(1302)->parent = 0; palmed(mine, mag); M.out.clear(); TakeJoined(); const bool theirs = !NetById(1302)->mine && !claims() && !asks() && inHand(mine) && NetById(1306)->mine && KeyVrb((Il2CppObject*)VrbOf(mine)) == (Il2CppObject*)VrbOf(mine) && VrbOf(mag)->kin;
            mag->go->pos = {500, 0.80f, 0}; rest = 0; PalmTheirsFrame(0); const bool near = rest > 0; mag->go->pos = {500, 0.4f, 0}; rest = 0; PalmTheirsFrame(0); check(theirs && near && rest == 0, "5905: a magazine your friend holds isn't palmed out of their hand: nothing is claimed, yours stays in your hand (121)");
            {
                Drop(0); g_held[0] = {}; g_magIn[0] = {}; kill(); setup(); game(); const auto gpWas = NA.offGrabPoint; NA.offGrabPoint = 0; hold({500, 0.85f, 0}); PollGrabs((Il2CppObject*)g_player); NetById(1302)->kind = NK_ITEM; NetById(1302)->parent = 1301; palmed(mine, mag); g_palmOut[0] = 0; g_palmAway[0] = true;
                FLD(h0, O_HOLD, FObj*) = mag; FLD(h0, O_HOLD_IN, FObj*) = InterOf(mag); M.out.clear(); PollGrabs((Il2CppObject*)g_player); int ask = -1, claim = -1, k = 0; for (auto& f : M.out) { const uint8_t t = (uint8_t)f.data[0]; if (t == NM_CLAIM && claim < 0) claim = k; else if (t == NM_PLEASE && ask < 0) ask = k; k++; }
                printf("  (asked %d, claimed %d, mine %d, out of there %u)\n", asks(), claims(), NetById(1302)->mine, g_palmOut[0]);
                check(asks() == 1 && claims() == 1 && ask < claim && NetById(1302)->mine && NetById(1306)->mine && !NetById(1301)->mine && g_palmOut[0] == 1302 && !g_palmAway[0], "5942: the game palms and your hand is on the one in their pistol: their gun is asked for it before it's claimed, and it doesn't go straight back in (121, PALMPOLL_OFF)");
                NA.offGrabPoint = gpWas; NetById(1302)->kind = NK_ITEM;
            }
            Drop(0); g_held[0] = {}; g_magIn[0] = {}; kill(); pair = false; PLM = plmWas; PT = ptWas5; MG = mgWas5; il2cpp_runtime_invoke = inv5;
        }
        const bool clearOff = getenv("MAGWELLCLEAR_OFF") != nullptr; setenv("MAGWELLCLEAR_OFF", "1", 1);
        empty(); FLD(cw(), O_WELL_MAG, FObj*) = CompOf(mag->go, &kMagazine); hold({500, 0.5f, 0}); mv(0.5f); mv(0.82f); check(g_magSlide[0].mag == 1306 && !g_magNat[0].mag, "...the copy's own well is taken by what came with it: the mod slides it as before (1681)"); FLD(cw(), O_WELL_MAG, FObj*) = nullptr; if (!clearOff) unsetenv("MAGWELLCLEAR_OFF"); kill();
        il2cpp_runtime_invoke = inv; MG.mTick = MG.mUnaffix = nullptr; for (auto& s : g_magNat) s = {};
    } else { empty(); hold({500, 0.5f, 0}); push(0.5f); push(0.82f); check(false && g_magNat[0].mag, "your magazine at the mouth of your friend's gun: the well of its copy takes it in, the game's own way (1660)"); kill(); }
    NA.coupledType = nullptr; for (auto& s : g_magSoft) FreeHandle(s.well), FreeHandle(s.mag); g_magSoft.clear(); g_magSlide[0] = {}; g_magSlideSaid[0].ends = 0;
    g_net.clear(); M.out.clear(); g_partnerReqs.clear(); g_partnerDone.clear(); g_magGifts.clear(); g_magIn[0] = {}; g_magOut[0] = {}; g_magOut[1] = {}; g_magOff[0] = {}; g_magOff[1] = {}; Drop(0); Drop(1); il2cpp_runtime_invoke = was; PT = ptWas; MG = mgWas; IT.offHoldInteractable = holdIn;
    g_hand[0]->pos = hand0Was; hand->pos = handWas; hand->go = goWas; g_handT[1]->pos = htWas; g_netPlayer = playerWas; g_held[0] = h0; g_held[1] = h1; g_netLevel = levelWas; g_playerSince = sinceWas; FLD(hand, 0x30, FObj*) = nullptr;
}
