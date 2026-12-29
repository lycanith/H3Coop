// Part of "units": the friend's hand on your gun as a real hand of the game (120, src/puppet.inc; checks 1850-1899)
static FClass kGripS{"Grip"}, kHandCol{"HandCollider"};
// For the other parts' tests, instead of a stand-in of their own
static struct { decltype(PU) was; bool grips = false, on = false; } g_puppetStand;  // grips: PuppetOn asks for that part too
static void PuppetStandInOff() {
    if (!g_puppetStand.on) return;
    for (int h = 0; h < 2; h++) FreeHandle(g_pup[h].gp), g_pup[h] = Pup(), g_myPup[h] = MyPup();
    PU = g_puppetStand.was, GG.ok = g_puppetStand.grips, g_puppetStand.on = false;
}
static void PuppetStandIn(int hand, uint32_t yourGun, FObj* gp, uint32_t theirGun) {
    if (!g_puppetStand.on) g_puppetStand.was = PU, g_puppetStand.grips = GG.ok, g_puppetStand.on = true;
    PU.tried = PU.ok = PU.hooks = GG.ok = true;
    if (yourGun) { Pup& p = g_pup[hand]; FObj *go = New(&kGO, "puppet"), *ih = New(&kHand); ih->go = go; p.go = (Il2CppObject*)go; p.ih = (Il2CppObject*)ih; p.on = true; p.gun = yourGun; p.gp = gp ? il2cpp_gchandle_new((Il2CppObject*)gp, false) : 0; }
    if (theirGun) g_myPup[hand].want = g_myPup[hand].on = true, g_myPup[hand].gun = theirGun;
}
static void (*g_fxOff)(FObj*) = nullptr; static int g_fxStored = 0; static bool g_fxHandsThen = false;  // G2: InteractionHand.Drop over a holster, as the game does it: off the hand, then stored if nobody holds it any more
static __attribute__((noinline)) void FxDrop(FObj* hand, FObj* in) {
    g_fxOff(hand);
    if (hk_PupWho((Il2CppObject*)in, true, true, nullptr) == 0 && FLD(g_hand[0], 0x58, FObj*)) { int n = 0; ListAt((Il2CppObject*)FLD(in, 0x60, char*), 0, &n); g_fxHandsThen = n > 0; g_fxStored++; }
    __asm__ volatile("");
}
static void PuppetTest(const std::function<void(bool, const char*)>& check) {
    enum { UT_GRIP = 1951, UT_SET, UT_TIMER, UT_ROOT, UT_GRAB, UT_BTN, UT_AXIS, UT_DROP, UT_CHECK, UT_BLEND, UT_AIM, UT_MOD, UT_BUZZ, UT_MAIN, UT_ALIGN };
    enum { UH_SIDE = 0x90, UH_EASE = 0x94, UH_COL = 0x40, UI_HANDS = 0x60, UG_HANDS = 0x60, UW_WRIST = 0x20 };
    static int mode; mode = 0;  // 1: the grab does nothing, 2: it throws, 3: holding on throws, 4: the game takes the hand off at once, 5: it can't let go
    static bool btn[12], shutGp, blendSaw; static int grabs, drops, buzzes; static FObj *aimGrip, *mainGrip, *rootIs, *alignedBy; static bool slideSaw, blendThrows; static FObj* slider; mainGrip = rootIs = alignedBy = slider = nullptr; slideSaw = blendThrows = false; for (bool& b : btn) b = false; shutGp = blendSaw = false; grabs = drops = buzzes = 0;
    static decltype(il2cpp_runtime_invoke) was; was = il2cpp_runtime_invoke;
    auto ptWas = PT; auto ggWas = GG; auto puWas = PU; auto mgWas = MG; Il2CppObject* playerWas = g_netPlayer; size_t holdIn = IT.offHoldInteractable, gpWas = NA.offGrabPoint, parWas = NA.offGpParents, colWas = NU.offHandCol; uint32_t levelWas = g_netLevel; auto h0 = g_held[0], h1 = g_held[1]; auto trackWas = g_track;
    Vec3 hw[2] = {g_hand[0]->pos, g_hand[1]->pos}, tw[2] = {g_handT[0]->pos, g_handT[1]->pos}; FObj *gw[2] = {g_hand[0]->go, g_hand[1]->go}, *hp[2]; g_track = FriendTrack();
    PT.tried = PT.ok = true; PT.offHover = 0x30; PT.offAnimator = 0x38; PT.offOnGp = 0x20; PT.offNoGrab = 0x70; PT.mGrip = MI(UT_GRIP); PT.mTrigger = nullptr; PT.mSetGrab = MI(UT_SET); PT.mTimerSet = MI(UT_TIMER); PT.mAlign = nullptr;
    IT.offHoldInteractable = O_HOLD_IN; NA.offGrabPoint = 0x88; NA.offGpParents = 0x20; NU.offHandCol = UH_COL; g_netPlayer = (Il2CppObject*)g_player; Drop(0); Drop(1);
    GG = {}; GG.ok = true; GG.type = (Il2CppObject*)&kGripC; GG.mRoot = MI(UT_ROOT); GG.mGrab = MI(UT_GRAB);
    FObj* input = New(&kObj); MG.tried = true; MG.inputType = (Il2CppObject*)&kObj; MG.mButton = MI(UT_BTN); MG.input = il2cpp_gchandle_new((Il2CppObject*)input, false); MG.relType = nullptr; MG.ok = false;
    PU = {}; PU.tried = PU.ok = PU.hooks = true; PU.gripType = (Il2CppObject*)&kGripS; PU.mDrop = MI(UT_DROP); PU.mCheck = MI(UT_CHECK); PU.mBlend = MI(UT_BLEND); PU.mAimable = MI(UT_AIM); PU.mMain = MI(UT_MAIN); PU.other = 0x20; PU.mModifiers = MI(UT_MOD); PU.mAxis = MI(UT_AXIS); PU.mBuzz = MI(UT_BUZZ);
    PU.side = UH_SIDE; PU.ease = UH_EASE; PU.inHands = UI_HANDS; PU.gpHands = UG_HANDS; PU.gripGp = 0x20; PU.wrist = UW_WRIST;
    FObj* col[2];
    for (int h = 0; h < 2; h++) {
        hp[h] = New(&kTr); col[h] = New(&kHandCol); g_hand[h]->go = nullptr; g_hand[h]->rot = {0, 0, 0, 1}; FLD(g_hand[h], 0x30, FObj*) = hp[h]; FLD(g_hand[h], 0x38, FObj*) = New(&kObj); FLD(g_hand[h], 0x88, FObj*) = nullptr; FLD(g_hand[h], UH_COL, FObj*) = col[h]; FLD(g_hand[h], UH_SIDE, int) = h;
        g_partHold[h] = PartHold(); g_gripAsk[h] = {}; g_myGrip[h] = {}; g_shareOut[h] = ShareOut(); g_theirGrip[h] = {}; g_myPup[h] = MyPup();
        Pup& p = g_pup[h]; p = Pup(); FObj *go = New(&kGO, "puppet"), *ih = New(&kHand); ih->go = go; FLD(ih, UH_SIDE, int) = 2 + h; p.go = (Il2CppObject*)go; p.ih = (Il2CppObject*)ih; p.forPlayer = il2cpp_gchandle_new(g_netPlayer, false);
    }
    static auto add = [](void* list, FObj* h) { std::vector<FObj*> v; int n = 0; ListAt((Il2CppObject*)list, 0, &n); for (int i = 0; i < n; i++) v.push_back((FObj*)ListAt((Il2CppObject*)list, i, &n)); v.push_back(h); return MkList(v); };
    static auto rem = [](void* list, FObj* h) { std::vector<FObj*> v; int n = 0; ListAt((Il2CppObject*)list, 0, &n); for (int i = 0; i < n; i++) { FObj* o = (FObj*)ListAt((Il2CppObject*)list, i, &n); if (o != h) v.push_back(o); } return MkList(v); };
    static auto hold = [](FObj* h, FObj* in, FObj* gp) { FLD(h, O_HOLD_IN, FObj*) = in; FLD(h, 0x88, FObj*) = gp; FLD(in, UI_HANDS, char*) = add(FLD(in, UI_HANDS, char*), h); FLD(gp, UG_HANDS, char*) = add(FLD(gp, UG_HANDS, char*), h); };
    static auto off = [](FObj* h) { FObj *in = FLD(h, O_HOLD_IN, FObj*), *gp = FLD(h, 0x88, FObj*); if (in) FLD(in, UI_HANDS, char*) = rem(FLD(in, UI_HANDS, char*), h); if (gp) FLD(gp, UG_HANDS, char*) = rem(FLD(gp, UG_HANDS, char*), h); FLD(h, O_HOLD_IN, FObj*) = FLD(h, 0x88, FObj*) = nullptr; };
    il2cpp_runtime_invoke = [](const MethodInfo* m, void* self, void** a, Il2CppObject** exc) -> Il2CppObject* {
        static struct { void* k; void* mon; union { bool v; float f; }; } box = {}; FObj* o = (FObj*)self; *exc = nullptr; box.f = 0;
        if (m == PT.mGrip) { box.v = btn[self == g_hand[1] ? 5 : 11]; return (Il2CppObject*)&box; }
        if (m == MG.mButton) { box.v = *(int*)a[1] == 1 && btn[*(int*)a[0]]; return (Il2CppObject*)&box; }
        if (m == PU.mAxis) { box.f = *(int*)a[1] == 1 && btn[*(int*)a[0]] ? 1.f : 0.f; return (Il2CppObject*)&box; }
        if (m == PU.mAimable) { box.v = o == aimGrip; return (Il2CppObject*)&box; }
        if (m == PU.mMain) { box.v = o == mainGrip; return (Il2CppObject*)&box; }
        if (m == PT.mAlign) { alignedBy = *(FObj**)a; return nullptr; }
        if (m == PU.mModifiers) { box.v = !shutGp; return (Il2CppObject*)&box; }
        if (m == PU.mBlend) { blendSaw = hk_PupButton(nullptr, 0, *(int*)a[0], nullptr); if (slider) slideSaw = FLD(slider, 0x50, bool); if (blendThrows) *exc = (Il2CppObject*)New(&kExc); return nullptr; }
        if (m == PU.mBuzz) { buzzes++; return nullptr; }
        if (m == PU.mDrop) { drops++; if (mode != 5) off(o); return nullptr; }
        if (m == NA.mForceDrop) { int n = 0; for (int i = 0;; i++) { FObj* h = (FObj*)ListAt((Il2CppObject*)FLD(o, UI_HANDS, char*), i, &n); if (i >= n) break; off(h); } return nullptr; }  // Interactable.ForceDrop: a rising index over a list that gets shorter (G1)
        if (m == PU.mAdd) { FObj* c = New((FClass*)a[0]); c->go = o; o->comps.push_back(c); return (Il2CppObject*)c; }
        if (m == PU.mCheck && mode == 3) { *exc = (Il2CppObject*)New(&kExc); return nullptr; }
        if (m == PU.mCheck && mode == 4) { off(o); return nullptr; }
        if (m == PT.mSetGrab || m == PT.mTimerSet || m == PU.mCheck || m == PU.mCtor) return nullptr;
        if (m == GG.mGrab && mode == 1) { grabs++; return nullptr; }
        if (m == GG.mGrab && mode == 2) { grabs++; *exc = (Il2CppObject*)New(&kExc); return nullptr; }
        if (m == GG.mRoot) return (Il2CppObject*)(rootIs ? rootIs : o);
        if (m == GG.mGrab) {  // InteractionHand.Grab: does its OTHER hand have this place?
            int n = 0; FObj *main = (FObj*)ListAt((Il2CppObject*)FLD((FObj*)a[1], UG_HANDS, char*), 0, &n), *oth = FLD(o, 0x20, FObj*);
            if (!Live(oth) && !main) { grabs++; *exc = (Il2CppObject*)New(&kExc); return nullptr; }
        }
        if (m == GG.mGrab) { grabs++; off(o); hold(o, (FObj*)a[0], (FObj*)a[1]); return nullptr; }
        return was(m, self, a, exc);
    };
    PupLink(); for (int h = 0; h < 2; h++) FLD(g_hand[h], 0x20, FObj*) = g_hand[1 - h];
    auto bWas = orig_PupButton; auto dWas = orig_PupDown; auto pWas = orig_PupPose; auto wWas = orig_PupWho; static int poseSide; poseSide = -1;
    orig_PupButton = orig_PupDown = [](Il2CppObject*, int, int, const MethodInfo*) { return false; }; orig_PupPose = [](Il2CppObject*, int hand, const MethodInfo*) -> Il2CppObject* { poseSide = hand; return nullptr; }; orig_PupWho = [](Il2CppObject*, bool, bool, const MethodInfo*) { return 3; };
    g_havePeer = g_haveRemote = true; g_lastRecv = NowSec(); g_mySession = 6; E.peerSession = 5; g_netLevel = 7; M.out.clear(); g_actItems.clear(); g_peerPuppets = 0; for (auto& r : g_pupRefused) r = {};
    FObj *gun[2] = {MakeItem("Item_Pistol", {500, 1, 0}, 0), MakeItem("Item_Pistol", {540, 1, 0}, 0)}, *mag[2] = {MakeItem("Item_Mag", {500.15f, 0.8f, 0}, 0), MakeItem("Item_Mag", {539.85f, 0.8f, 0}, 0)}, *gp[2][4]; const float along[4] = {0, 0.3f, 0.6f, 0.15f};
    const char* const names[4] = {"PistolGrip", "Foregrip", "BarrelGrip", "MagGrip"}; gun[1]->go->rot = mag[1]->go->rot = {0, 1, 0, 0};
    for (int i = 0; i < 2; i++) for (int k = 0; k < 4; k++) { FObj *on = k == 3 ? mag[i] : gun[i], *g = New(&kGripC), *at = New(&kGO, names[k]); at->pos = {i ? 540 - along[k] : 500 + along[k], k == 3 ? 0.8f : 1.f, 0}; g->go = at; FLD(g, 0x20, char*) = MkList({InterOf(on)}); on->go->comps.push_back(g); gp[i][k] = g; }
    FObj* grips[2][2]; for (int i = 0; i < 2; i++) for (int k = 0; k < 2; k++) { FObj* g = grips[i][k] = New(&kGripS); g->go = gun[i]->go; FLD(g, 0x20, FObj*) = gp[i][k]; gun[i]->go->comps.push_back(g); }  // the pistol grip and the foregrip are grips; the barrel is only a place
    aimGrip = grips[1][1]; mainGrip = grips[1][0];
    for (int i = 0; i < 2; i++) JoinInto(mag[i]->go, gun[i]->go);
    g_net.clear(); g_net.reserve(16);
    for (int i = 0; i < 4; i++) { g_net.emplace_back(); NetItem& n = g_net.back(); FObj* st = i & 1 ? mag[i / 2] : gun[i / 2]; n.id = 1401 + i; n.epoch = 3; n.key = (Il2CppObject*)VrbOf(st); n.mine = n.heldLocal = i > 1; n.kind = n.mine ? i & 1 ? NK_RIGHT : NK_WORLD : i & 1 ? NK_ITEM : NK_RIGHT; if (i == 1) n.parent = 1401; }  // kind and parent are never written for one's own things: the magazine came from the friend's hand once, the gun was always theirs
    static auto swap = [](uint32_t v) { return v == 1401 ? 1403u : v == 1403 ? 1401u : v == 1402 ? 1404u : v == 1404 ? 1402u : v; };
    std::vector<std::string> said; auto count = [&](uint8_t t) { int n = 0; for (auto& s : said) n += !s.empty() && (uint8_t)s[0] == t; return n; };
    auto messages = [&]() { std::vector<std::string> l; for (auto& f : M.out) l.push_back(f.data); M.out.clear(); for (auto& s : l) { said.push_back(s); if ((uint8_t)s[0] != 59 && (uint8_t)s[0] != 58) continue; if ((uint8_t)s[0] == 59) { uint32_t v; memcpy(&v, &s[9], 4); v = swap(v); memcpy(&s[9], &v, 4); } ReadMessage(s); } };
    bool lose = false, oneWorld = false; uint32_t sentSeq[2] = {0, 0};
    auto packets = [&]() { for (int h = 0; h < 2; h++) { PupPacket k = g_myPup[h].last; if (!k.seq || k.seq == sentSeq[h] || lose) continue; sentSeq[h] = k.seq; k.session = 5; k.gun = swap(k.gun); k.item = swap(k.item); if (oneWorld) k.world[0] = 1040 - k.world[0]; OnPuppetPacket((char*)&k, sizeof(k)); } };
    auto friends = [&]() { for (auto& r : g_myGrip) r.sentAt = -1e9; g_time.frames += 0.011; g_lastRecv = NowSec(); for (auto& m : g_myPup) m.sentAt = -1e9; PartnerFrame(NowSec()); PartGripFrame(NowSec()); };
    auto frame = [&]() { friends(); packets(); PuppetFrame(NowSec()); messages(); };
    auto to = [&](float x, float y) { g_hand[1]->pos = hp[1]->pos = g_handT[1]->pos = {500 + x, y, 0}; g_hand[0]->pos = hp[0]->pos = {510, 1, 0}; };
    auto open = [&]() { btn[5] = false; frame(); frame(); frame(); frame(); };
    auto take = [&](float x, float y = 1.02f) { to(x, y); btn[5] = false; frame(); btn[5] = true; frame(); frame(); return PartnerHolding(1); };
    auto on = [&]() { return PartnerHolding(1) && g_partHold[1].gp ? (FObj*)il2cpp_gchandle_get_target(g_partHold[1].gp) : nullptr; };
    Pup& P = g_pup[1]; FObj* ih = (FObj*)(Il2CppObject*)P.ih; auto theirs = [&]() { return P.on ? FLD(ih, 0x88, FObj*) : nullptr; };
    // the owner's own right hand holds the gun by its pistol grip
    FObj* real = New(&kHand); FLD(real, UH_SIDE, int) = 1; hold(real, InterOf(gun[1]), gp[1][0]);
    g_theirGrip[1].id = 1401; g_theirGrip[1].on = true; auto told = [&]() { g_theirGrip[1].t = NowSec(); }; told();
    // ==== 1850: nothing before their game has said it can ====
    friends(); to(0.3f, 1.02f); btn[5] = false; friends(); btn[5] = true; friends();
    check(PartnerHolding(1) && !g_partHold[1].puppet && g_myGrip[1].last.id == 1401, "1850: their game hasn't said it has puppet hands: your hand holds on the old way (120)"); btn[5] = false; friends(); g_myGrip[1] = {}; said.clear();
    frame(); check(g_peerPuppets == 5, "1851: ...it says so when you meet (120)");
    // ==== 1852: the foregrip ====
    bool held = take(0.29f); told();
    check(held && g_partHold[1].puppet && theirs() == gp[1][1] && grabs == 1, "1852: your hand closes on the foregrip of your friend's gun: the game's own grab, on the same grip of the gun in their game (120)");
    check(g_myPup[1].on && MyPuppet(1, nullptr) && PuppetOnGun(1403) && PuppetHandOn((Il2CppObject*)gp[1][1]) == P.ih, "1853: ...your game hears that it's on, the others can ask for it (120)");
    to(0.31f, 1.1f); frame(); FObj* pg = (FObj*)(Il2CppObject*)P.go;
    check(theirs() && fabsf(pg->pos.x - 500.31f) < 1e-3f && fabsf(pg->pos.y - 1.1f) < 1e-3f, "1854: ...on a grip that steers the hand is where yours is in the world (120)");
    check(PuppetAims(1, 1403) && !PuppetAims(0, 1403), "1855: ...the shared force leaves that hand to the game (120)");
    check(theirs() && !g_myGrip[1].last.id == false && PuppetMutesPart(g_myGrip[1].last), "1856: ...the old packet for a hand on a grip isn't sent (120)");
    check(!PartnerAsk(1, *NetById(1401), "x") && !PartnerAsk(11, *NetById(1401), "x") && !PartnerAsk(5, *NetById(1401), "x"), "1857: ...nor the old requests: magazine out, safety, attachment off (120)");
    int li = 0; FLD(InterOf(gun[1]), UI_HANDS, char*) = MkList({ih, real}); frame();
    check(theirs() && ListAt((Il2CppObject*)FLD(InterOf(gun[1]), UI_HANDS, char*), 0, &li) == (Il2CppObject*)real && li == 2, "1858: ...the owner's own hand is the first one on the gun (120)");
    // ==== 1859: buttons ====
    bool quiet = !hk_PupButton(nullptr, 0, 3, nullptr); btn[0] = true; frame(); bool d1 = hk_PupDown(nullptr, 0, 3, nullptr), b1 = hk_PupButton(nullptr, 0, 3, nullptr), saw = blendSaw; frame(); bool d2 = hk_PupDown(nullptr, 0, 3, nullptr), b2 = hk_PupButton(nullptr, 0, 3, nullptr);
    check(quiet && d1 && b1 && !d2 && b2, "1859: you push A: in their game it goes down once and stays down (120)");
    check(d1 && !hk_PupButton(nullptr, 0, 1, nullptr) && !hk_PupButton(nullptr, 0, 2, nullptr) && !hk_PupButton(nullptr, 1, 3, nullptr), "1860: ...only for that hand: not for the owner's own right one (120)");
    check(saw, "1861: ...its fingers follow your buttons (120)"); btn[0] = false; frame();
    lose = true; btn[0] = true; friends(); btn[0] = false; friends(); lose = false; frame(); d1 = hk_PupDown(nullptr, 0, 3, nullptr); frame(); d2 = hk_PupDown(nullptr, 0, 3, nullptr);
    check(d1 && !d2, "1862: the packets with a short press were lost: it still counts, once (120)");
    check(hk_PupAxis(nullptr, 5, 3, nullptr) == 1.f && hk_PupAxis(nullptr, 4, 3, nullptr) == 0.f, "1863: the trigger is read too (120)");
    hk_PupPose(nullptr, 2, nullptr); int s2 = poseSide; hk_PupPose(nullptr, 3, nullptr); int s3 = poseSide; hk_PupPose(nullptr, 1, nullptr); check(s2 == 0 && s3 == 1 && poseSide == 1 && theirs(), "1864: a left one is posed as a left hand (120)");
    // ==== 1865: the game moves it ====
    off(ih); hold(ih, InterOf(gun[1]), gp[1][2]); frame();
    check(theirs() == gp[1][2] && on() == gp[0][2], "1865: the game itself moves the hand to another place: yours is put there too (120)");
    // ==== 1866: vibration ====
    int who = hk_PupWho((Il2CppObject*)InterOf(gun[1]), true, true, nullptr), hands = who; bool left = !PuppetBuzz(hands, 0.5f, 0.1f); messages();
    check(who == 2 && left && hands == 2 && buzzes == 1, "1866: the gun shakes: the owner's own hand, and yours by message (120)");
    hands = 8; g_pupBuzz.sent[1] = -1e9; check(PuppetBuzz(hands, 0.5f, 0.1f), "1867: ...what's only for your hand doesn't shake the owner's (120)"); messages();
    PupPalms(); check(FLD(col[1], UW_WRIST, bool), "1868: your palm and the copy let each other through (120)"); { const size_t wWas = HB.offWrist; HB.offWrist = UW_WRIST; FLD(col[1], UW_WRIST, bool) = false; PalmThrough(HandOf(g_netPlayer, 1)); check(FLD(col[1], UW_WRIST, bool), "3120: ...also when the wrist menu has written over it just before the hand's own step (PALMSTEP_OFF)"); HB.offWrist = wWas; }
    { const Vec3 was0 = g_hand[0]->pos; const bool far = PupPalmOff(0); g_hand[0]->pos = {500.2f, 0.9f, 0}; const bool near = PupPalmOff(0); PupPalms(); const bool told = FLD(col[0], UW_WRIST, bool); g_hand[0]->pos = was0; PupPalms(); check(!far && near && told && !FLD(col[0], UW_WRIST, bool), "3173: your other hand, open beside that gun, doesn't shove it either; further away it's solid as ever (FREEPALM_OFF)"); }
    int dropsWas = drops; open(); check(dropsWas == 0 && drops == 1 && !P.on && !PartnerHolding(1) && !FLD(col[1], UW_WRIST, bool), "1869: your hand opens: off, in both games, and your palm is as ever (120)");
    // ==== 1870: no ====
    hold(g_pup[0].ih ? New(&kHand) : real, InterOf(gun[1]), gp[1][1]); FObj* other = (FObj*)ListAt((Il2CppObject*)FLD(gp[1][1], UG_HANDS, char*), 0, &li); FLD(other, UH_SIDE, int) = 0; grabs = 0; to(0.4f, 1.02f); g_partnerParts[kGripPart].within = 0.25f;
    held = take(0.4f); frame(); frame(); check(held && theirs() == gp[1][2] && on() == gp[0][2] && grabs == 1, "1870: the owner's other hand is there already: no, and your closed hand goes on to the next place (120)"); open(); off(other); g_partnerParts[kGripPart].within = 0.10f; for (auto& r : g_pupRefused) r.until = 0;
    shutGp = true; for (int k = 0; k < 3; k++) { take(0.29f); btn[5] = true; } for (int k = 0; k < 4; k++) frame(); check(P.tried && !P.on && PartnerHolding(1) == (g_partHold[1].entry >= 0) && drops >= 1 && P.no > 0, "1871: the game doesn't let a hand there: none is put there (120)"); shutGp = false; open(); for (auto& r : g_pupRefused) r.until = 0;
    // ==== 1872: over ====
    held = take(0.29f) && theirs(); P.heard = NowSec() - 0.6; lose = true; dropsWas = drops; friends(); PuppetFrame(NowSec()); check(held && !P.on && drops == dropsWas + 1, "1872: nothing heard for half a second: off (120)"); lose = false; messages(); open();
    held = take(0.29f) && theirs(); M.out.clear(); NetById(1403)->heldLocal = false; dropsWas = drops; frame(); check(held && P.on && drops == dropsWas && PartnerHolding(1), "1873: the owner lets go of the gun: your hand carries it there until you have it (120, PUPALONE_OFF)");
    P.alone = NowSec() - 0.8; frame(); check(!P.on && drops == dropsWas + 1 && PartnerHolding(1) && !g_partHold[1].puppet, "6037: ...no word that you have it: that hand is off after 0.7 s, and yours goes on the old way (120)"); NetById(1403)->heldLocal = true; open();
    held = take(0.29f) && theirs(); M.out.clear(); NetById(1403)->heldLocal = false; frame(); const bool hangs = P.on && P.alone > 0; PuppetsLeave(1403); check(held && hangs && !P.on && P.alone == 0, "6038: ...you have it: straight from there into your hand (120, PUPALONE_OFF)"); NetById(1403)->heldLocal = true; messages(); open();
    held = take(0.29f) && theirs(); NetById(1403)->heldLocal = false; frame(); btn[5] = false; for (int k = 0; k < 3; k++) frame(); P.unwanted = P.unwanted > 0 ? NowSec() - 0.2 : 0; frame(); check(held && !P.on, "6039: ...you open your hand as well: it falls (120)"); NetById(1403)->heldLocal = true; open();
    PupPacket late = g_myPup[1].last; late.session = 5; late.seq = P.p.seq - 1; late.flags = PF1_WANT; late.no = (uint8_t)(P.no + 9); OnPuppetPacket((char*)&late, sizeof(late)); check(P.p.no != late.no && P.p.seq, "1874: an older packet that comes late counts for nothing (120)");
    {   PartSpot s; s.part = (Il2CppObject*)InterOf(mag[0]); s.gp = (Il2CppObject*)gp[0][3]; s.at = (Il2CppObject*)gp[0][3]->go; s.where = gp[0][3]->go->pos; bool all = true, side = true;
        for (int k : {(int)NK_WORLD, (int)NK_LEFT}) { NetById(1404)->kind = (uint8_t)k; to(0.15f, 0.8f); btn[5] = false; frame(); btn[5] = true; g_partPress[1].grip = true; BeginHold(1, kMagPart, *NetById(1401), s, false, false, NowSec()); frame(); frame(); all = all && P.on && theirs() == gp[1][3] && g_partHold[1].puppet; side = side && GpItem(*NetById(1403), (Il2CppObject*)gp[1][3]) == NetById(1404); open(); for (auto& r : g_pupRefused) r.until = 0; }
        NetById(1404)->kind = NK_RIGHT; check(all, "2300: your hand on the magazine in the owner's gun, whether the magazine was always theirs or came from your hand: a real hand there (G3)"); check(side, "2301: ...and it's known as the magazine's place, so its release is opened for a left hand too (G3)"); }
    // ==== 1875: the magazine ====
    auto within = g_partnerParts[kGripPart]; PartSpot ms; ms.part = (Il2CppObject*)InterOf(mag[0]); ms.gp = (Il2CppObject*)gp[0][3]; ms.at = (Il2CppObject*)gp[0][3]->go; ms.where = gp[0][3]->go->pos; to(0.15f, 0.8f); btn[5] = false; frame(); btn[5] = true; g_partPress[1].grip = true; BeginHold(1, kMagPart, *NetById(1401), ms, false, false, NowSec()); frame(); frame();
    check(theirs() == gp[1][3] && g_partHold[1].puppet && g_partHold[1].entry == kMagPart, "1875: your hand on the magazine of their gun: a real one there (120)"); (void)within;
    to(0.15f, 0.75f); frame(); check(P.on && fabsf(((FObj*)(Il2CppObject*)P.go)->pos.y - 0.75f) < 1e-3f && fabsf(((FObj*)(Il2CppObject*)P.go)->pos.x - 539.85f) < 1e-3f, "1876: ...where your hand is on the gun, not in the world (120)");
    {   // the copy is shoved here: the hand there stays (SEAT_OFF)
        HeldIn& k = g_heldIn[0]; const HeldIn kWas = k; k = HeldIn(); k.id = 1401; k.free = true; k.seat = k.seatWas = GoPose((Il2CppObject*)gun[0]->go); k.seatAt = NowSec(); const Vec3 at0 = gun[0]->go->pos, at1 = mag[0]->go->pos; gun[0]->go->pos.x += 0.1f; mag[0]->go->pos.x += 0.1f; frame();
        const Vec3 h = ((FObj*)(Il2CppObject*)P.go)->pos; check(P.on && fabsf(h.x - 539.85f) < 2e-3f && fabsf(h.y - 0.75f) < 2e-3f, "3174: something shoves your copy of their gun: your hand on the magazine there doesn't go along (120)"); gun[0]->go->pos = at0; mag[0]->go->pos = at1; k = kWas; frame();
        MagShow& r = g_magShow[0]; r = MagShow(); r.mag = 1402; r.gun = 1401; r.n = 1; r.s[0].d = 0.5f; r.at = NowSec(); const uint32_t which = g_partHold[1].which; g_partHold[1].which = 1402; to(0.15f, -0.1f); friends(); const bool holds = PartnerHolding(1) && g_partHold[1].entry == kMagPart; to(0.15f, 0.75f); r = MagShow(); const bool over = !MagComing(g_partHold[1]); if (PartnerHolding(1)) g_partHold[1].which = which;
        check(holds && over, "3175: their magazine is on its way out and your hand 90 cm ahead of it: it stays on it (MAGHAND_OFF)"); if (PartnerHolding(1)) frame(); }
    FObj* comp = FLD(VrbOf(mag[1]), O_VRB_PARENT, FObj*); FObj* well = New(&kWell); FLD(CompOf(mag[1]->go, &kMagazine), O_MAG_WELL, FObj*) = well; FLD(VrbOf(mag[1]), O_VRB_PARENT, FObj*) = nullptr; FLD(comp, O_COMP_CHILDREN, char*) = MkList({VrbOf(gun[1])}); said.clear(); grabs = 0;
    for (int k = 0; k < 6; k++) frame(); check(P.on && !P.gift && !NetById(1402)->mine, "1877: it's unlocked and slides: the hand there pulls it, it isn't given yet (120)");
    FLD(CompOf(mag[1]->go, &kMagazine), O_MAG_WELL, FObj*) = nullptr; for (int k = 0; k < 6; k++) frame();
    if (getenv("ONLY")) printf("mine %d epoch %u claims %d in hand %d\n", NetById(1402)->mine, NetById(1402)->epoch, count(NM_CLAIM), FLD(g_hand[1], O_HOLD_IN, FObj*) == InterOf(mag[0]));
    check(NetById(1402)->mine && NetById(1402)->epoch == 4 && count(NM_CLAIM) == 1 && FLD(g_hand[1], O_HOLD_IN, FObj*) == InterOf(mag[0]), "1878: it's out: it's in your hand and yours, once (120)");
    check(!NetById(1404)->heldLocal && !KeptHere(*NetById(1404)), "1879: ...their game lets your claim through (120)"); NetById(1404)->mine = false; frame(); check(count(59) && !P.on && !FLD(ih, O_HOLD_IN, FObj*) && !PartnerHolding(1), "1880: ...and the hand there is empty (120)");
    // ==== 1881 to 1889, 1894 to 1899: nothing twice, and the way back ====
    NetById(1402)->mine = NetById(1402)->heldLocal = false; NetById(1402)->kind = NK_ITEM; NetById(1402)->parent = 1401; NetById(1404)->mine = NetById(1404)->heldLocal = true; off(g_hand[1]);
    auto fresh = [&]() { mode = 0; lose = false; open(); for (auto& r : g_pupRefused) r.until = 0; g_pupBroken = false; g_pupFails = g_pupSilent = 0; g_peerPuppets = E.peerSession; g_myGrip[1] = {}; M.out.clear(); said.clear(); g_partPress[1].grip = false; frame(); M.out.clear(); said.clear(); grabs = drops = 0; };
    auto oldWay = [&]() { return PartnerHolding(1) && !g_partHold[1].puppet && !g_myPup[1].want && !P.on && g_myGrip[1].last.id == 1401 && g_partHold[1].entry == kGripPart; };
    fresh(); held = take(0.29f) && theirs(); int spoke = 0; for (int w : {1, 3, 5, 7, 11, 12}) spoke += PuppetMutesWhat((uint8_t)w, 1401) ? 0 : 1; for (int k : {PK_LEVER, PK_SLIDE, PK_BOLT, PK_TURN, PK_GRIP}) { HandEntry e = {}; e.kind = (uint8_t)k; e.id = 1401; e.hand = 2; spoke += !PuppetMutesPart(e); }
    HandEntry pin = {}; pin.kind = PK_PIN; pin.id = 1401; check(held && !spoke && !PuppetMutesWhat(17, 1401) && !PuppetMutesWhat(8, 1401) && !PuppetMutesPart(pin) && !PuppetMutesWhat(1, 1499), "1881: a real hand on their gun: none of the six old requests and five old packets for it; giving it over, a magazine let go of, a pin and another gun as ever (120)");
    {   // the owner's own hand goes first: not when it's the friend's
        auto wk = WK; auto ac = AC; auto rk = RK; auto heldM = NA.mIsHeld; NA.mIsHeld = MI(+[](Il2CppObject*, const MethodInfo*) -> bool { return true; });
        FObj *g = New(&kObj), *lev = New(&kObj), *in = New(&kInter), *hd = New(&kObj), *pt = New(&kObj), *hg = New(&kGripC); FLD(g, 0x20, FObj*) = lev; FLD(lev, 0x20, FObj*) = in; WK.ok = true; WK.offInter = 0x20; AC.offType = 0; AC.offFb = 0x20;
        RK.hHeld = 0x20; RK.hPoints = 0x28; RK.gpGrab = 0x20; RK.gpHands = UG_HANDS; FLD(hd, 0x20, bool) = true; FLD(hd, 0x28, void*) = MkArray({pt}); FLD(pt, 0x20, FObj*) = hg;
        FLD(in, UI_HANDS, char*) = FLD(hg, UG_HANDS, char*) = MkList({ih}); const bool a = OwnHandOnLever((Il2CppObject*)g), b = HandOnHandle((Il2CppObject*)hd);
        FLD(in, UI_HANDS, char*) = FLD(hg, UG_HANDS, char*) = MkList({ih, real}); check(P.on && !a && !b && OwnHandOnLever((Il2CppObject*)g) && HandOnHandle((Il2CppObject*)hd), "1882: your hand on their lever or slide isn't taken for their own one, which would end your hold (120)");
        WK = wk; AC = ac; RK = rk; NA.mIsHeld = heldM;
    }
    {   // the owner with both hands on it: the game aims with those
        FObj *fa = New(&kLight), *left = New(&kHand); fa->go = gun[1]->go; gun[1]->go->comps.push_back(fa); PU.aimType = (Il2CppObject*)&kLight; PU.aimTwo = 0x20; PU.aimHand[0] = 0x28; PU.aimHand[1] = 0x30; FLD(fa, 0x20, bool) = true; FLD(fa, 0x28, FObj*) = real; FLD(fa, 0x30, FObj*) = left;
        fresh(); held = take(0.29f) && theirs(); frame(); const bool no = !PuppetAims(1, 1403); uint32_t seen = 0; g_pupPlayWas = 1; const int b0 = PuppetSteers(1403, &seen); FLD(fa, 0x30, FObj*) = ih; frame(); const int b1 = PuppetSteers(1403, &seen);
        check(held && no && b0 == 0 && PuppetAims(1, 1403) && b1 == 2, "1883: they aim with both hands themselves: your third one pulls by the shared force; when it's one of the two, the game does it alone (120)"); gun[1]->go->comps.pop_back(); PU.aimType = nullptr; g_pupPlayWas = -1;
    }
    {   // 0.52: the hand is told from the main grip as its player sees it, and laid onto where that is now
        fresh(); const HeldOut outWas = g_heldOut[1]; const HeldIn inWas = g_heldIn[0]; const FriendTrack was2 = g_track; const uint32_t clockWas = g_trackWas; const double baseWas = g_trackBase, stepWas = g_time.stepAt;
        HeldIn& k = g_heldIn[0]; k = HeldIn(); k.id = 1401, k.hands = 2, k.lead = 1; const Pose there = {500, 1, 0, 0, 0, 0, 1}; for (int i = 0; i < 2; i++) k.track.at[k.track.n++] = {g_time.frames + i * 0.01, there, there, {0, 0, 0}, false};
        g_track.pace = 0, g_track.play = g_time.frames, g_trackBase = g_time.frames, g_trackWas = (uint32_t)(int64_t)(g_time.frames * 1e4);
        HeldOut& o = g_heldOut[1]; o = HeldOut(); o.id = 1403, o.hands = 2, o.have = true, o.mainSince = NowSec() - 2, o.mainAt = {540, 1, 0}, o.leadThen = HeldPos(PartnerHandPose(1)); o.last.want = o.last.is = {540, 1, 0, 0, 0, 0, 1};
        auto goes = [&](float all) { for (int h = 0; h < 2; h++) { ShareGoing& s = g_shareGoing[h]; s = ShareGoing(), s.id = 1401, s.frame = g_time.frames, s.k.var = 1, s.k.cov = s.k.s = all; } };  // the hand went along with it so far, or it stayed where it is
        held = take(0.29f); goes(1); o.leadThen = HeldPos(PartnerHandPose(1)); for (int i = 0; i < 12; i++) P.carryAt -= 0.02, g_track.play = g_time.frames, frame();
        const Vec3 at = ((FObj*)(Il2CppObject*)P.go)->pos; const bool said1 = P.p.flags & PF1_MAIN; printf("  (their made hand %.3f from the main grip it was told from, %.3f up; held %d on %d said %d carry %.2f by %.2f rel %.2f n %d grip %d)\n", at.x - 540, at.y - 1, held, P.on, said1, P.carry.on, P.carry.by.x, P.onGun.n ? P.onGun.at[P.onGun.n - 1].want.px : -9.f, P.onGun.n, P.grip);
        check(held && P.on && said1 && fabsf(at.x - 540.29f) < 2e-3f && fabsf(at.y - 1.02f) < 2e-3f, "2908: your hand on a grip is put as far from the owner's main grip as you see it from there, wherever they have gone meanwhile (3, 6)");
        goes(0); for (int i = 0; i < 12; i++) P.carryAt -= 0.02, g_track.play = g_time.frames, frame();
        const Vec3 room = ((FObj*)(Il2CppObject*)P.go)->pos; printf("  (...and a hand that stays where it is: %.3f, %.3f up)\n", room.x - 500, room.y - 1);
        check(held && P.on && fabsf(room.x - 500.29f) < 2e-3f && fabsf(room.y - 1.02f) < 2e-3f, "2911: ...but one that stays in its place in the room while they move is put just there (3, 6)");
        P.steers = P.aim = true, P.grip = true, P.place = {0.3f, 0, 0}; P.sure = PullWatch(); FObj* go = (FObj*)(Il2CppObject*)P.go; for (int i = 0; i < 90; i++) go->pos = {540.3f, 1 + (i > 40 ? 0.1f : 0.f), 0}, PupSure(1, 0.011f);
        const bool noticed = P.sure.deaf && !PupSteersNow(P); P.steers = PupSteersNow(P); const bool other = !PuppetAims(1, 1403); P.steers = true, P.sure = PullWatch(); for (int i = 0; i < 90; i++) { const float up = i > 40 ? 0.1f : 0.f; go->pos = {540.3f, 1 + up, 0}; o.last.want = {540, 1, 0, 0, 0, sinf(0.16f * up / 0.1f), cosf(0.16f * up / 0.1f)}; PupSure(1, 0.011f); }
        check(held && noticed && other && !P.sure.deaf, "2909: the game says it aims with your hand but the gun doesn't turn: the shared pull does it from then on; it turns: left to the game (3, 6)");
        const int steps = P.shakeN; open(); check(steps > 100 && !P.shakeN && !P.shakeMost && !P.offMost, "3178: how unevenly the gun went is told for each hold by itself (120)"); g_pupDeaf = 0; g_heldOut[1] = outWas, g_heldIn[0] = inWas, g_track = was2, g_trackWas = clockWas, g_trackBase = baseWas, g_time.stepAt = stepWas;
    }
    {   // your own picture doesn't wait
        fresh(); held = take(0.3f); g_shareOut[1] = ShareOut(); ShareOut& s = g_shareOut[1]; s.id = 1401; s.on = s.ahead = 1; s.a = {0.3f, 0, 0}; const Pose t = {500, 1, 0, 0, 0, 0, 1}; s.thing = PoseRel(PartnerHandPose(1), t); s.want = t; const double then = g_time.frames;
        const Pose rest = ShareTheirs(1401, t, {0, 0, 0}, 1, 2, then); for (int k = 0; k < 4; k++) to(0.3f, 1.02f + 0.02f * (k + 1)), frame(); const Pose led = ShareTheirs(1401, t, {0, 0, 0}, 1, 2, then), caught = ShareTheirs(1401, t, {0, 0, 0}, 1, 2, g_time.frames);
        const float up = HrAt(led, {0.3f, 0, 0}).y - 1; check(held && fabsf(HrAt(rest, {0.3f, 0, 0}).y - 1) < 1e-4f && up > 0.06f && up < 0.085f && fabsf(HrAt(caught, {0.3f, 0, 0}).y - 1) < 1e-4f, "1884: their gun follows your hand in your picture at once, by what their game hasn't seen yet and no more (120)"); g_shareOut[1] = ShareOut();
    }
    {   // 0.48: your hand on the main grip leads your friend's a little; checks 2110 to 2113
        fresh(); held = take(0.29f) && theirs(); frame(); HeldOut& lead = g_heldOut[1]; const HeldOut lwas = lead; lead.id = 1403; lead.hands = 2; P.steers = true; const float y0 = ((FObj*)(Il2CppObject*)P.go)->pos.y; const Pose at0 = GoPose(P.go);
        const bool alone = P.led < 0; Pose q = PupLead(P, at0); check(held && alone && P.led == 1 && (PuppetLed(1403) & 2) && LooseFar(q, at0) < 1e-4f, "2110: your friend's hand turns the gun you hold by its main grip: nothing jumps when yours begins to lead (0.48)");
        Pose up = at0; up.py += 0.1f; q = PupLead(P, up); check(fabsf(q.py - y0 - 0.07f) < 1e-3f, "2111: ...their hand goes up 10 cm: the front goes 7 of them (0.48)");
        g_hand[1]->pos.y += 0.1f; q = PupLead(P, up); const float both = q.py - y0; g_hand[1]->pos.y -= 0.1f; check(fabsf(both - 0.1f) < 1e-3f, "2112: ...both go up: all of it, as one (0.48)");
        {
            setenv("HELD_TEST", "1", 1); Pose far = at0; far.py += 0.15f; const float led = PupLead(P, far).py - y0; lead.hands = 3; const float two = PupLead(P, far).py - y0; usleep(50000); const float mid = PupLead(P, far).py - y0; usleep(70000); const float end = PupLead(P, far).py - y0;
            lead.hands = 2; PupLead(P, at0); PupLead(P, far); HeldOut& left = g_heldOut[0]; const HeldOut leftWas = left; lead.hands = 0; left.id = 1403; left.hands = 1; const float hop = PupLead(P, far).py - y0; const bool anew = P.led == 0; left = leftWas; lead.hands = 2; usleep(110000); PupLead(P, at0); usleep(110000); P.led = -1; PupLead(P, at0);
            printf("  (led %.3f, both hands %.3f, then %.3f, %.3f; the other hand %.3f)\n", led, two, mid, end, hop);
            check(fabsf(led - 0.105f) < 2e-3f && fabsf(two - led) < 0.01f && mid > two + 0.01f && mid < 0.147f && fabsf(end - 0.15f) < 1e-3f && anew && fabsf(hop - led) < 0.01f, "2302: you lay your other hand on too, or change hands: what yours led their hand off by fades, no jolt (G5)");
            ShareOut& s = g_shareOut[1]; s = ShareOut(); s.id = 1401; s.on = s.ahead = 1; s.a = {0.3f, 0, 0}; const Pose t = {500, 1, 0, 0, 0, 0, 1}; s.thing = PoseRel(PartnerHandPose(1), t); s.want = t; const double then = g_time.frames; for (int k = 0; k < 4; k++) to(0.29f, 1.02f + 0.03f * (k + 1)), frame(); s.steers = true;
            auto front = [&](uint8_t bits) { return HrAt(ShareTheirs(1401, t, {0, 0, 0}, 1, bits, then), {0.3f, 0, 0}).y; }; s.closed = true; const float free = front(2), first = front(2 | 8); ShareOutStep(g_time.stepAt, 0.05f); const float half = front(2 | 8); ShareOutStep(g_time.stepAt, 0.06f); const float all = front(2 | 8);
            printf("  (their gun's front, yours ahead: %.3f, led %.3f %.3f %.3f)\n", free - 1, first - 1, half - 1, all - 1); check(free - first < 0.002f && half < free - 0.005f && all < half - 0.005f, "2303: ...and in your picture of their gun it comes and goes as softly (G5)"); g_shareOut[1] = ShareOut(); g_shareOutWas[1] = ShareOut(); to(0.29f, 1.02f); frame(); P.steers = true; lead.id = 1403; lead.hands = 2; PupLead(P, at0); usleep(110000); P.led = -1; PupLead(P, at0);
        }
        setenv("MAINLEAD_OFF", "1", 1); setenv("HELD_TEST", "1", 1); q = PupLead(P, up); const bool off = fabsf(q.py - up.py) < 1e-5f && P.led < 0; unsetenv("MAINLEAD_OFF"); const bool wasMain = !P.grips.empty() && P.grips[0].main;
        P.grips.push_back({P.gp, true}); q = PupLead(P, up); P.grips.pop_back(); (void)wasMain; check(off && P.led < 0 && fabsf(q.py - up.py) < 1e-5f, "2113: ...switched off, or it's them who have the main grip: their hand as it is (0.48)"); lead = lwas;
    }
    // the hand can't be made to hold
    fresh(); mode = 1; held = take(0.29f); for (int k = 0; k < 4; k++) frame(); check(held && grabs == 1 && !g_pupBroken && oldWay(), "1885: the made hand holds nothing: noticed, and the same grab goes on the old way (120)");
    for (int k = 0; k < 2; k++) { open(); for (auto& r : g_pupRefused) r.until = 0; take(0.29f); for (int q = 0; q < 4; q++) frame(); } const bool third = g_pupBroken && !g_peerPuppets && oldWay() && grabs == 3; open(); for (auto& r : g_pupRefused) r.until = 0; take(0.29f); frame();
    check(third && grabs == 3 && oldWay(), "1886: ...three times: no more of them in this session, both games know, all as before (120)");
    fresh(); mode = 2; for (int k = 0; k < 3; k++) { open(); for (auto& r : g_pupRefused) r.until = 0; take(0.29f); for (int q = 0; q < 4; q++) frame(); } check(grabs == 3 && g_pupBroken && oldWay() && !FLD(ih, O_HOLD_IN, FObj*), "1887: the game's grab throws: the same (120)");
    fresh(); held = take(0.29f) && theirs(); mode = 3; for (int k = 0; k < 6; k++) frame(); check(held && g_pupBroken && !P.on && !FLD(ih, O_HOLD_IN, FObj*) && oldWay(), "1888: it throws while the hand holds on: let go there, your hold goes on the old way (120)");
    fresh(); mode = 4; for (int k = 0; k < 3; k++) { open(); for (auto& r : g_pupRefused) r.until = 0; take(0.29f); for (int q = 0; q < 4; q++) frame(); } check(g_pupBroken && oldWay(), "1889: the game takes the hand off again at once, each time: the same (120)");
    fresh(); mode = 1; take(0.29f); for (int k = 0; k < 3; k++) frame(); mode = 0; open(); for (auto& r : g_pupRefused) r.until = 0; const int one = g_pupFails; held = take(0.29f) && theirs(); P.since = NowSec() - 1; frame(); check(one == 1 && held && g_pupFails == 0 && P.on, "1894: once, and then it holds: goes on with it (120)");
    fresh(); lose = true; take(0.29f); g_myPup[1].since = NowSec() - 0.8; for (int k = 0; k < 4; k++) frame(); const bool first = oldWay() && g_peerPuppets; open(); take(0.29f); g_myPup[1].since = NowSec() - 0.8; for (int k = 0; k < 4; k++) frame(); check(first && oldWay() && !g_peerPuppets, "1895: no answer from their game: the same grab goes on the old way; twice in a row: it isn't asked any more (120)");
    // over: level, friend, co-op
    fresh(); held = take(0.29f) && theirs(); lose = true; g_netLevel = 8; PuppetFrame(NowSec()); bool gone = !P.on && !FLD(ih, O_HOLD_IN, FObj*); int hello = 0; for (auto& f : M.out) hello += (uint8_t)f.data[0] == 59 && f.data[1] == PO_HELLO; g_netLevel = 7; fresh();
    const bool h2 = take(0.29f) && theirs(); E.peerSession = 9; M.out.clear(); PuppetFrame(NowSec()); const bool gone2 = !P.on && !PuppetsThere(); for (auto& f : M.out) hello += (uint8_t)f.data[0] == 59 && f.data[1] == PO_HELLO; E.peerSession = 5; fresh();
    check(held && gone && h2 && gone2 && hello == 2, "1896: another level, or your friend's game started again: that hand is off, and it's said anew that it can (120)");
    held = take(0.29f) && theirs(); const int modeWas = g_cfg.mode; g_cfg.mode = Config::OFF; PuppetFrame(NowSec()); check(held && !P.on && !g_myPup[1].want && !FLD(ih, O_HOLD_IN, FObj*), "1897: co-op ended in the main menu: nobody's hand stays on anything (120)"); g_cfg.mode = (decltype(g_cfg.mode))modeWas; fresh();
    {   // what it had was destroyed: thrown away, a new one is made (and that one works)
        auto goWas = U.GameObject; auto parWas2 = g_mSetParent; auto keepWas = U.mDontDestroyOnLoad; auto killWas = H.mDestroyImmediate; auto goOf = H.mCompGameObject; H.mCompGameObject = MI(+[](Il2CppObject* o, const MethodInfo*) -> Il2CppObject* { FObj* x = (FObj*)o; return (Il2CppObject*)(x->k == &kGO ? x : x->go); }); U.GameObject = (Il2CppClass*)&kGO; g_mSetParent = MI(+[](Il2CppObject*, Il2CppObject*, bool, const MethodInfo*) {}); U.mDontDestroyOnLoad = MI(+[](Il2CppObject*, const MethodInfo*) {});
        H.mDestroyImmediate = MI(+[](Il2CppObject* o, const MethodInfo*) { Kill((FObj*)o); }); PU.mCtor = MI(1964); PU.mAdd = MI(1965); PU.mEnable = MI(+[](Il2CppObject*, bool, const MethodInfo*) {}); PU.handType = (Il2CppObject*)&kHand; PU.animType = PU.speedType = (Il2CppObject*)&kObj;
        PU.speed = 0x18; PU.other = 0x20; PU.player = 0x28; PU.hover = 0x30; PU.anim = 0x38; PU.tip = 0x40; PU.audio = 0x48; PU.walker = 0x60; PU.ref = 0x68; PU.heel = 0x70; PU.aPalm = 0x20; PU.aTip = 0x40; PU.aSide = 0x50;
        FLD(ih, 0x68, FObj*) = nullptr; held = take(0.29f) && theirs(); mode = 5; FObj* old = (FObj*)(Il2CppObject*)P.go; btn[5] = false; frame(); frame(); mode = 0; const bool away = held && !Live(old); off(ih); frame(); frame(); FObj *made = (FObj*)(Il2CppObject*)P.ih, *other = (FObj*)(Il2CppObject*)g_pup[0].ih; fresh(); held = take(0.29f);
        check(away && made && made != ih && FLD(made, UH_SIDE, int) == 3 && FLD(other, 0x20, FObj*) == made && FLD(made, 0x20, FObj*) == other && held && P.on && FLD(made, 0x88, FObj*) == gp[1][1], "1898: what it held is gone with its level: a new hand is made, and it holds (120)");
        // A: the owner has a gun in each hand as the friend joins
        open(); for (auto& p : g_pup) p = Pup(); hold(g_hand[0], InterOf(mag[1]), New(&kGripC)); hold(g_hand[1], InterOf(mag[1]), New(&kGripC)); PuppetFrame(NowSec()); PuppetFrame(NowSec()); const bool two = UAlive(g_pup[0].ih) && UAlive(g_pup[1].ih) && !g_pup[0].measured && !g_pup[1].measured;
        off(g_hand[0]); off(g_hand[1]); PuppetFrame(NowSec()); const bool later = g_pup[0].measured && g_pup[1].measured; fresh(); held = take(0.29f) && P.on && !g_pupFails;
        open(); if (UAlive(g_pup[0].ih)) Kill((FObj*)(Il2CppObject*)g_pup[0].go), ((FObj*)(Il2CppObject*)g_pup[0].ih)->cached = nullptr; to(0.29f, 1.02f); friends(); btn[5] = true; friends(); packets(); PupTake(1, -1); check(two && later && held && P.on && UAlive(g_pup[0].ih) && !g_pupFails, "1899a: the game's grab asks the hand beside it: both are made before one takes hold, also while the owner's hands are full, and measured again once they're empty (120)");
        messages(); open(); FLD(real, 0x20, FObj*) = nullptr; if (UAlive(P.ih)) ih = (FObj*)(Il2CppObject*)P.ih; U.GameObject = goWas; g_mSetParent = parWas2; U.mDontDestroyOnLoad = keepWas; H.mDestroyImmediate = killWas; H.mCompGameObject = goOf;
    }
    fresh(); g_cfg.puppetHands = false; held = take(0.29f); for (int k = 0; k < 3; k++) frame(); check(held && grabs == 0 && oldWay(), "1899: puppet_hands = 0 in h3coop.cfg: all as in 0.45 (120)"); g_cfg.puppetHands = true; open(); g_pupBroken = false; g_pupFails = g_pupSilent = 0;
    ih = (FObj*)(Il2CppObject*)P.ih; auto theirs2 = [&]() { return P.on ? FLD((FObj*)(Il2CppObject*)P.ih, 0x88, FObj*) : nullptr; };
    auto first1 = [&]() { int q = 0; return (FObj*)ListAt((Il2CppObject*)FLD(InterOf(gun[1]), UI_HANDS, char*), 0, &q); };
    if (!PuppetOn()) check(false, "1899b to 1899k need a puppet: not tried (120)");  // PUPPET_OFF=1: what comes after this test is what has to go on as before
    else {
    oneWorld = true;  // from here on your hand is beside their gun in their world too
    {   // C: who leads
        fresh(); g_theirGrip[1].on = false; off(real); hold(real, InterOf(gun[1]), gp[1][1]); const bool a = take(0.0f) && theirs2() == gp[1][0]; frame(); const bool lead = first1() == ih; FLD(InterOf(gun[1]), UI_HANDS, char*) = MkList({real, ih}); PuppetStep(g_time.stepAt, 0.011f); const bool same = first1() == ih; frame(); const bool still = first1() == ih; open(); g_theirGrip[1].on = true; told();
        off(real); hold(real, InterOf(gun[1]), gp[1][0]); fresh(); const bool b = take(0.29f) && theirs2(); FLD(InterOf(gun[1]), UI_HANDS, char*) = MkList({ih, real}); PuppetStep(g_time.stepAt, 0.011f); const bool own = first1() == real; frame();
        off(real); hold(real, InterOf(gun[1]), gp[1][2]); FLD(InterOf(gun[1]), UI_HANDS, char*) = MkList({real, ih}); PuppetStep(g_time.stepAt, 0.011f); const bool ongrip = first1() == ih; off(real); hold(real, InterOf(gun[1]), gp[1][0]);
        check(a && lead && same && still && b && own && first1() && ongrip, "1899b: the hand on the main grip leads, also your friend's; else the owner's; one that's on no grip never before one that is: as the game wants it, the same in every step (120)");
    }
    {   // D: recoil
        static int saw, calls; saw = -1; calls = 0; auto recWas = orig_PupRecoil; orig_PupRecoil = [](Il2CppObject*, Il2CppObject*, Il2CppObject*, const MethodInfo*) { calls++; saw = FLD((FObj*)(Il2CppObject*)g_pup[1].ih, UH_SIDE, int); };
        fresh(); held = take(0.29f) && theirs2(); hk_PupRecoil(nullptr, (Il2CppObject*)gp[1][1], nullptr, nullptr); const int right = saw; FLD(real, UH_SIDE, int) = 0; hk_PupRecoil(nullptr, (Il2CppObject*)gp[1][1], nullptr, nullptr); const int left = saw; const int back = FLD(ih, UH_SIDE, int);
        FObj* l2 = New(&kHand); FLD(real, UH_SIDE, int) = 1; hold(l2, InterOf(gun[1]), gp[1][2]); calls = 0; hk_PupRecoil(nullptr, (Il2CppObject*)gp[1][1], nullptr, nullptr); const int none = calls; hk_PupRecoil(nullptr, (Il2CppObject*)gp[1][0], nullptr, nullptr); off(l2); orig_PupRecoil = recWas;
        check(held && right == 0 && left == 1 && back == 3 && none == 0 && calls == 1, "1899c: a gun held by both kicks as one held with two hands: your friend's counts as the side the owner doesn't use (120)");
    }
    {   // E: over
        FObj* sp = New(&kObj); PU.speed = 0x18; PU.samples[0] = 0x20; PU.samples[1] = 0x28; void* v3 = MkArray({nullptr, nullptr, nullptr, nullptr}); *(uint64_t*)((char*)v3 + 0x18) = 2 /* 12 bytes each */; FLD(sp, 0x20, void*) = v3; FLD(ih, 0x18, FObj*) = sp; auto quick = [&]() { for (int q = 0; q < 4; q++) ((float*)((char*)v3 + 0x20))[q] = 5; }; auto slow = [&]() { return ((float*)((char*)v3 + 0x20))[0] == 0; };
        fresh(); bool a = take(0.29f) && theirs2(); PuppetStep(g_time.stepAt, 0.011f); a = a && P.on; quick(); P.world = HeldTrack(); ((FObj*)(Il2CppObject*)P.go)->pos = {539.7f, 1.8f, 0}; PuppetStep(g_time.stepAt, 0.011f); a = a && !P.on && slow(); messages(); a = a && !PartnerHolding(1);
        fresh(); bool b = take(0.29f) && theirs2(); PuppetStep(g_time.stepAt, 0.011f); b = b && P.on; const Vec3 rw = real->pos; real->pos.x += 3; PuppetStep(g_time.stepAt, 0.011f); b = b && !P.on; real->pos = rw; messages();
        fresh(); bool c = take(0.29f) && theirs2(); quick(); off(real); PuppetStep(g_time.stepAt, 0.011f); c = c && (P.on || TEST_SWITCH("PUPALONE_OFF")); P.alone = NowSec() - 0.8; PuppetStep(g_time.stepAt, 0.011f); c = c && !P.on && slow() && !FLD(ih, O_HOLD_IN, FObj*); hold(real, InterOf(gun[1]), gp[1][0]); messages(); PU.speed = 0;
        check(a && b && c, "1899d: too far from its place, the owner teleports, or no hand of theirs holds it any more: off before the next step, and nothing is thrown (120)");
    }
    {   // F, 6: vibration
        fresh(); held = take(0.29f) && theirs2(); rootIs = InterOf(gun[1]); FObj* alone = New(&kInter); int w1 = hk_PupWho((Il2CppObject*)alone, true, true, nullptr); const int bits = g_pupBuzz.bits; const int w2 = hk_PupWho((Il2CppObject*)alone, false, true, nullptr); rootIs = nullptr;
        check(held && w1 == 2 && bits == 2 << 2 * g_who && w2 == 3, "1899e: a gun with its magazine: the whole group's hands are asked for, your friend's is one of them (120)");
        hk_PupWho((Il2CppObject*)InterOf(gun[1]), true, true, nullptr); g_pupBuzz.sent[1] = -1e9; M.out.clear(); int hs = 2; PuppetBuzz(hs, 1, 0.1f, (void*)(g_pupBuzz.from + 0x5000)); const size_t other2 = M.out.size(); hk_PupWho((Il2CppObject*)InterOf(gun[1]), true, true, nullptr); hs = 2; PuppetBuzz(hs, 1, 0.1f, (void*)(g_pupBuzz.from + 0x18));
        check(!other2 && M.out.size() == 1, "1899f: asked, but not shaken: the next thing that shakes isn't your friend's (120)"); M.out.clear();
    }
    {   // G: a place to slide along
        fresh(); held = take(0.29f) && theirs2(); PU.slide = 0x50; PT.mAlign = MI(UT_ALIGN); P.an = (Il2CppObject*)New(&kObj); slider = gp[1][1]; FLD(slider, 0x50, bool) = true; slideSaw = true; frame(); const bool a = !slideSaw && FLD(slider, 0x50, bool) && alignedBy == (FObj*)(Il2CppObject*)P.an; blendThrows = true; slideSaw = true; frame();
        check(held && a && !slideSaw && FLD(slider, 0x50, bool) && P.on, "1899g: a place the hand may slide along is turned to your friend's hand, not to the owner's; it's as before afterwards, also when that fails (120)"); blendThrows = false; g_pupNoFingers = false; FLD(slider, 0x50, bool) = false; slider = nullptr; PU.slide = 0; PT.mAlign = nullptr;
    }
    {   // the lead's 1 and 2: pulled once
        const bool sfWas = SF2.ok; SF2.ok = true;  // SHAREFORCE_OFF=1: this check fails
        fresh(); g_shareOut[1] = ShareOut(); const bool a = take(0.6f) && theirs2() == gp[1][2] && !g_shareOut[1].closed; open(); g_shareOut[1] = ShareOut(); const bool b = take(0.29f) && theirs2() == gp[1][1] && g_shareOut[1].closed;
        if (!HostOf(*NetById(1404))) JoinInto(mag[1]->go, gun[1]->go);  // in the gun, as told by the game itself: OWNPLACE
        off(ih); hold(ih, InterOf(mag[1]), gp[1][3]); frame(); const bool c = on() == gp[0][3] && !g_shareOut[1].closed; off(ih); hold(ih, InterOf(gun[1]), gp[1][1]); frame(); frame(); const bool d = on() == gp[0][1] && g_shareOut[1].closed; open();
        if (!(a && b && c && d)) printf("  (1899h: %d %d %d %d)\n", a, b, c, d);
        check(a && b && c && d && !g_shareOut[1].closed, "1899h: only a hand on a grip pulls at the whole gun: not one on a lever or the magazine, nor when the game has moved it there (120)"); g_shareOut[1] = ShareOut(); SF2.ok = sfWas;
    }
    {   // 3: by hand
        fresh(); held = take(0.29f) && theirs2(); HandEntry e = {}; e.kind = PK_LEVER; e.id = 1401; e.hand = 1; const bool l = PuppetMutesPart(e); e.hand = 2; const bool r = PuppetMutesPart(e); g_workHand[1].id = 1401; const bool w = PuppetMutesPart(e); g_workHand[1].id = 0; const auto pw = g_palm[0]; g_palm[0].gun = 1401; const bool palm = PuppetMutesWhat(3, 1401); g_palm[0] = pw;
        check(held && !l && r && !w && !palm && PuppetMutesWhat(3, 1401), "1899i: your other hand on a lever, or open against the barrel, still counts (120)");
    }
    {   // 4: seen at once
        static int ran; static uint32_t asked; ran = 0; asked = 0; bool all = true; for (int kind : {PH_TURN + 2, PH_TURN + 3}) for (size_t i = 0; i < g_partnerParts.size(); i++) if (g_partnerParts[i].kind == kind) {
            fresh(); auto heldWas = g_partnerParts[i].held; g_partnerParts[i].held = [](NetItem& g, PartHold&, int, double) { ran++; asked = PartnerAsk(11, g, "x"); }; PartSpot s; s.part = (Il2CppObject*)InterOf(gun[0]); s.gp = (Il2CppObject*)gp[0][1]; s.at = (Il2CppObject*)gp[0][1]->go; s.where = gp[0][1]->go->pos;
            to(0.29f, 1.02f); btn[5] = true; g_partPress[1].grip = true; BeginHold(1, (int)i, *NetById(1401), s, false, false, NowSec()); const int r0 = ran; frame(); frame(); all = all && ran > r0 && asked && PartnerHolding(1) && P.on; int asks = 0; for (auto& x : said) asks += (uint8_t)x[0] == NM_PLEASE; all = all && !asks; g_partnerParts[i].held = heldWas; open(); }
        check(all && ran > 0, "1899j: a safety lever and a trapdoor go with your hand at once here too, and it isn't asked for as well (120)");
    }
    {   // 5: the bolt
        auto boWas = BO; BO.grab = 0x20; BO.mHeld = PU.mModifiers; shutGp = false; FObj* bolt = New(&kObj); FLD(bolt, 0x20, FObj*) = gp[1][1]; fresh(); held = take(0.29f) && theirs2(); Bolted r = {}; StepBolt(1403, r, (Il2CppObject*)bolt, NowSec()); const bool a = !r.mute; open(); Bolted r2 = {}; StepBolt(1403, r2, (Il2CppObject*)bolt, NowSec()); BO = boWas;
        check(held && a && r2.mute, "1899k: your friend's hand on the bolt isn't taken for the owner's own (120)");
    }
    {   // G7: a pump
        const bool sfWas = SF2.ok; SF2.ok = true; bool all = false, other = false, gone = false, same = false; float along = 9, up = 0;
        for (size_t i = 0; i < g_partnerParts.size(); i++) if (g_partnerParts[i].kind == PH_SLIDE) for (int k : {1, 2}) {
            fresh(); g_shareOut[1] = ShareOut(); auto heldWas = g_partnerParts[i].held; g_partnerParts[i].held = [](NetItem&, PartHold&, int, double) {}; PartSpot s; s.part = (Il2CppObject*)InterOf(gun[0]); s.gp = (Il2CppObject*)gp[0][k]; s.at = (Il2CppObject*)gp[0][k]->go; s.where = gp[0][k]->go->pos;
            to(0.3f * k, 1.02f); btn[5] = true; g_partPress[1].grip = true; BeginHold(1, (int)i, *NetById(1401), s, false, false, NowSec()); frame(); frame(); ShareOut& o = g_shareOut[1];
            if (k == 2) other = PartnerHolding(1) && !o.closed; else { all = PartnerHolding(1) && P.on && o.closed && o.id == 1401 && o.slides; o.on = 1; const Vec3 w = gp[0][1]->go->pos; gp[0][1]->go->pos.x -= 0.08f; to(0.22f, 1.02f); frame(); same = o.closed && o.on == 1; ShareOutStep(g_time.stepAt, 0.001f);
                const Pose t = GoPose((Il2CppObject*)gun[0]->go); Pose r = ShareTheirs(1401, t, {0, 0, 0}, 1, 0, 0); along = fabsf(r.px - t.px); to(0.22f, 1.12f); ShareOutStep(g_time.stepAt, 0.001f); r = ShareTheirs(1401, t, {0, 0, 0}, 1, 0, 0); up = HrAt(r, {0.3f, 0, 0}).y - HrAt(t, {0.3f, 0, 0}).y; gp[0][1]->go->pos = w; }
            g_partnerParts[i].held = heldWas; open(); if (k == 1) gone = !g_shareOut[1].closed; }
        printf("  (the pump 8 cm back: the gun goes %.3f along; 10 cm up: its front %.3f)\n", along, up);
        check(all && other && gone, "2304: your hand on the pump of their gun turns the gun at once in your own picture too; on a slide that's no grip it doesn't (G7)");
        check(same && along < 0.003f && up > 0.06f, "2305: ...pumping doesn't move the gun, and the pull goes on while the pump goes with your hand (G7)"); g_shareOut[1] = g_shareOutWas[1] = ShareOut(); SF2.ok = sfWas;
    }
    {   // G2: into the holster
        g_fxOff = off; g_fxStored = 0; PU.dropAt = (uintptr_t)&FxDrop; PU.store = 0x58; FObj* const storeWas = FLD(g_hand[0], 0x58, FObj*); FLD(g_hand[0], 0x58, FObj*) = nullptr; const auto whoWas = orig_PupWho; orig_PupWho = [](Il2CppObject* o, bool, bool, const MethodInfo*) { int n = 0; ListAt((Il2CppObject*)FLD((FObj*)o, UI_HANDS, char*), 0, &n); return n > 0 ? 3 : 0; };
        fresh(); held = take(0.29f) && theirs2(); const int asked = hk_PupWho((Il2CppObject*)InterOf(gun[1]), true, true, nullptr); FObj* second = New(&kHand); hold(second, InterOf(gun[1]), gp[1][2]); FxDrop(second, InterOf(gun[1])); const bool still = P.on && g_fxStored == 0;
        FxDrop(real, InterOf(gun[1])); check(held && P.on && theirs2() == gp[1][1] && !g_fxStored, "2323: the owner just lets go, no holster at hand: your hand keeps the gun, as ever (G2)"); hold(real, InterOf(gun[1]), gp[1][0]); FLD(g_hand[0], 0x58, FObj*) = real;
        FxDrop(real, InterOf(gun[1])); const bool stored = g_fxStored == 1 && !g_fxHandsThen && !P.on; NetById(1403)->heldLocal = false; check(held && asked && still && stored, "2306: the owner puts the gun into a holster while your hand is on it: it's stored, your hand is off it first; not while another hand of theirs is on it (G2)");
        NetItem& c = *NetById(1401); c.kind = NK_BODY; messages(); frame(); frame(); check(!c.mine && !PartnerHolding(1) && !count(NM_CLAIM), "2307: ...and it isn't put into your hand (G2)"); c.kind = NK_RIGHT; NetById(1403)->heldLocal = true; hold(real, InterOf(gun[1]), gp[1][0]); orig_PupWho = whoWas; PU.dropAt = 0; PU.store = 0; FLD(g_hand[0], 0x58, FObj*) = storeWas;
    }
    {   // G1: handing over
        NA.mHandDrop = PU.mDrop; const auto dropWas = NA.mForceDrop; if (!NA.mForceDrop) NA.mForceDrop = MI(1967); fresh(); off(real); g_theirGrip[1].on = false; hold(g_hand[0], InterOf(gun[1]), gp[1][1]); held = take(0.0f) && theirs2() == gp[1][0]; PuppetStep(g_time.stepAt, 0.011f); const bool first = first1() == (FObj*)(Il2CppObject*)P.ih;
        g_held[0] = {}; g_held[0].vrb = (Il2CppObject*)VrbOf(gun[1]); g_held[0].interactable = (Il2CppObject*)InterOf(gun[1]); M.out.clear(); NetItem& n = *NetById(1403); n.heldLocal = true; LoseItem(n, n.epoch + 1, "your friend took %s from you");
        const bool empty = !FLD(g_hand[0], O_HOLD_IN, FObj*); if (empty) g_held[0] = {}; TakeJoined(); int claims = 0; for (auto& f : M.out) claims += (uint8_t)f.data[0] == NM_CLAIM; const bool lost = !n.mine;
        printf("  (own hand %s, %d claims, their made hand %s)\n", empty ? "empty" : "still on it", claims, P.on ? "on" : "off"); check(held && first && empty && lost && !claims, "2308: your friend takes your gun over by its main grip: your own hand lets go of it, and it isn't claimed back in the same frame (G1)");
        check(!P.on && !FLD((FObj*)(Il2CppObject*)P.ih, O_HOLD_IN, FObj*), "2309: ...their made hand is off it as well, before it's their copy (G1)"); g_held[0] = {}; off(g_hand[0]); NA.mHandDrop = nullptr; NA.mForceDrop = dropWas; M.out.clear();
    }
    PuppetStandInOff();
    }
    // back as it was
    btn[5] = false; for (int h = 0; h < 2; h++) { off(g_hand[h]); EndHold(h, PE_GONE, NowSec()); g_pup[h] = Pup(); g_myPup[h] = MyPup(); g_myGrip[h] = {}; g_shareOut[h] = ShareOut(); g_theirGrip[h] = {}; g_theirPart[h] = TheirPart(); g_partPress[h].grip = g_partPress[h].trig = true; }
    orig_PupButton = bWas; orig_PupDown = dWas; orig_PupPose = pWas; orig_PupWho = wWas; g_peerPuppets = 0; g_net.clear(); M.out.clear(); g_partnerReqs.clear(); g_partnerDone.clear(); il2cpp_runtime_invoke = was; PT = ptWas; GG = ggWas; PU = puWas; MG = mgWas; g_track = trackWas;
    g_netPlayer = playerWas; IT.offHoldInteractable = holdIn; NA.offGrabPoint = gpWas; NA.offGpParents = parWas; NU.offHandCol = colWas; g_netLevel = levelWas; g_held[0] = h0; g_held[1] = h1;
    for (int h = 0; h < 2; h++) { g_hand[h]->pos = hw[h]; g_handT[h]->pos = tw[h]; g_hand[h]->go = gw[h]; for (int o : {0x20, 0x30, 0x38, 0x40, 0x88, 0x90}) FLD(g_hand[h], o, FObj*) = nullptr; }
    for (FObj* o : {gun[0], gun[1], mag[0], mag[1]}) Kill(o->go);
}
