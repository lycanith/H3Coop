// Part of "units": the friend pushes the rounds of a clip into the rifle you hold (120, src/clips.inc)
static void ClipPushTest(const std::function<void(bool, const char*)>& check) {
    static FClass kClip{"StripperClip"}, kSock{"StripperClipSocket"};
    enum { CM_GRIP = 1921, CM_SET, CM_TIMER, CM_REMOVE, CM_ROOT, CM_GRAB, CM_INTER };
    enum { P_POS = 0x40, P_VEL = 0x44, P_DIR = 0x48, P_HAND = 0x58, P_SLIDE = 0x70, P_ON = 0x28, P_SHOWN = 0x60, C_HOLDER = 0x20, C_VRB = 0x28, C_IN = 0x30, C_INTER = 0x68, C_GP = 0x78, ROOM = 5 };
    static bool grip; grip = false; static int removed, grabs; removed = grabs = 0; bool slow = false; std::vector<std::string> waits; static bool blocked; blocked = false; static FObj* theirMag;
    static decltype(il2cpp_runtime_invoke) was; was = il2cpp_runtime_invoke;
    auto wasPT = PT; auto wasHL = HL; auto wasCD = CD; auto wasCP = CP; auto wasLD = LD; auto wasNA = NA; auto wasM = M;
    FObj *hand = g_hand[1], *hp = New(&kTr), *goWas = hand->go; Vec3 handWas = hand->pos, htWas = g_handT[1]->pos; Il2CppObject* playerWas = g_netPlayer; auto held0 = g_held[0], held1 = g_held[1]; const size_t holdIn = IT.offHoldInteractable; const uint32_t levelWas = g_netLevel;
    PT.tried = PT.ok = true; PT.offHover = 0x30; PT.offAnimator = 0; PT.offNoGrab = 0; PT.mTimerSet = nullptr; PT.mTrigger = nullptr; PT.mGrip = MI(CM_GRIP);
    IT.offHoldInteractable = O_HOLD_IN; g_netPlayer = (Il2CppObject*)g_player; hand->go = nullptr; hand->rot = {0, 0, 0, 1}; FLD(hand, 0x30, FObj*) = hp; Drop(0); Drop(1);
    HL = {}; HL.tried = HL.clipOk = true; HL.clipType = (Il2CppObject*)&kClip; HL.offClipHolder = C_HOLDER; HL.offClipVrb = C_VRB;
    CD.ok = true; CD.socketType = (Il2CppObject*)&kSock; CD.offInserted = C_IN; CD.mRemove = MI(CM_REMOVE); CD.mVrb = MI(+[](Il2CppObject* s, const MethodInfo*) { return (Il2CppObject*)VrbOf(CompOf(((FObj*)s)->go, &kStorable)); });
    CP = {}; CP.ok = true; CP.offPos = P_POS; CP.offVel = P_VEL; CP.offDir = P_DIR; CP.offHand = P_HAND; CP.offShown = P_SHOWN; CP.mInter = MI(CM_INTER); CP.offGrip = C_GP; CP.mRoot = MI(CM_ROOT); CP.mGrab = MI(CM_GRAB); CP.mLoad = MI(1931); CP.mMag = MI(+[](Il2CppObject*, const MethodInfo*) { return (Il2CppObject*)theirMag; });
    LD.offMagSlide = P_SLIDE; LD.offSlidePlaying = P_ON; NA.chambersOk = true; NA.offHolderRounds = O_HOLDER_ROUNDS;
    static auto cnt = [](FObj* h) { return *(int*)(FLD(h, O_HOLDER_ROUNDS, char*) + 0x18); };
    il2cpp_runtime_invoke = [](const MethodInfo* m, void* self, void** a, Il2CppObject** exc) -> Il2CppObject* {
        static struct { void* k; void* mon; bool v; } box = {};
        if (m == PT.mGrip) { *exc = nullptr; box.v = grip && self == g_hand[1]; return (Il2CppObject*)&box; }
        if (m == CP.mInter) { *exc = nullptr; return (Il2CppObject*)FLD((FObj*)self, C_INTER, FObj*); }
        if (m == CP.mRoot) { *exc = nullptr; return (Il2CppObject*)self; }
        if (m == CP.mGrab) { *exc = nullptr; for (auto& n : g_net) if (n.id == 1212 && InterOf((FObj*)CompOf(((FObj*)n.key)->go, &kStorable)) == a[0]) grabs += self == g_hand[1] ? 1 : 100; return nullptr; }
        if (m == CD.mRemove) { *exc = nullptr; removed++; for (auto& n : g_net) if (n.id == 1214) FLD(CompOf(((FObj*)n.key)->go, &kClip), C_IN, FObj*) = nullptr; return nullptr; }
        if (m == CP.mLoad) {  // Magazine.TryLoadFromClip: one round moves, unless one still slides in, the bolt is in the way or it's full
            *exc = nullptr; FObj *slide = FLD(theirMag, P_SLIDE, FObj*), *mh = FLD(theirMag, O_MAG_HOLDER, FObj*), *ch = nullptr;
            for (auto& n : g_net) if (n.id == 1214) ch = FLD(CompOf(((FObj*)n.key)->go, &kClip), C_HOLDER, FObj*);
            if (blocked || FLD(slide, P_ON, bool) || cnt(mh) >= ROOM || cnt(ch) < 1) return nullptr;
            std::vector<FObj*> l, r; for (int i = 0; i < cnt(ch) - 1; i++) l.push_back(MkRound(false)); for (int i = 0; i < cnt(mh) + 1; i++) r.push_back(MkRound(false));
            FLD(ch, O_HOLDER_ROUNDS, char*) = MkList(l); FLD(mh, O_HOLDER_ROUNDS, char*) = MkList(r); FLD(slide, P_ON, bool) = true; return nullptr;
        }
        return was(m, self, a, exc);
    };
    g_havePeer = g_haveRemote = true; g_lastRecv = NowSec(); g_mySession = 6; E.peerSession = 5; g_netLevel = 7;
    FObj *rifleC = MakeItem("Item_Pistol", {400, 1, 0}, 0), *clipC = MakeItem("Item_Knife", {400, 1.1f, 0}, 0), *rifle = MakeItem("Item_Pistol", {430, 1, 0}, 0), *clip = MakeItem("Item_Knife", {430, 1.1f, 0}, 0);
    auto holder = [](int n) { FObj* h = New(&kHolder); std::vector<FObj*> v; for (int i = 0; i < n; i++) v.push_back(MkRound(false)); FLD(h, O_HOLDER_ROUNDS, char*) = MkList(v); return h; };
    auto sock = [&](FObj* r) { FObj* s = New(&kSock); s->go = r->go; r->go->comps.push_back(s); FLD(s, P_DIR, Vec3) = {0, 1, 0}; FLD(s, P_POS, float) = 0.8f; return s; };
    auto script = [&](FObj* st) { FObj* c = New(&kClip); c->go = st->go; st->go->comps.push_back(c); FLD(c, C_VRB, FObj*) = VrbOf(st); FLD(c, C_INTER, FObj*) = InterOf(st); FLD(c, C_GP, FObj*) = New(&kObj); return c; };
    FObj *sockC = sock(rifleC), *sockT = sock(rifle), *cC = script(clipC), *cT = script(clip), *slide = New(&kObj); (void)sockC;
    std::vector<FObj*> shown; for (int i = 0; i < 5; i++) { shown.push_back(NewDisplay(nullptr, "ClipRound")); DisplayGoOf(shown.back())->pos = {400, 1.1f + 0.01f * i, 0}; } FLD(cC, P_SHOWN, void*) = MkArray(shown);
    theirMag = New(&kMagazine); FLD(theirMag, P_SLIDE, FObj*) = slide;
    auto left = [&]() { return cnt(FLD(cT, C_HOLDER, FObj*)); }; auto in = [&]() { return cnt(FLD(theirMag, O_MAG_HOLDER, FObj*)); }; auto seen = [&]() { return cnt(FLD(cC, C_HOLDER, FObj*)); };
    auto setup = [&](int rounds, int inMag) {
        if (PartnerHolding(1)) PartnerLetGo(1);
        g_net.clear(); g_net.reserve(8); g_clipFeeds.clear(); g_clipAhead.id = 0; g_partnerReqs.clear(); M.out.clear(); blocked = false; removed = grabs = 0; slow = false; waits.clear(); FLD(slide, P_ON, bool) = false; FLD(sockT, P_HAND, FObj*) = nullptr; FLD(sockT, P_POS, float) = 0.8f;
        FLD(cC, C_HOLDER, FObj*) = holder(rounds); FLD(cT, C_HOLDER, FObj*) = holder(rounds); FLD(theirMag, O_MAG_HOLDER, FObj*) = holder(inMag); FLD(cT, C_IN, FObj*) = sockT;
        auto add = [&](uint32_t id, FObj* st, bool mine, uint8_t kind, uint32_t parent) { g_net.emplace_back(); NetItem& n = g_net.back(); n.id = id; n.epoch = 3; n.key = (Il2CppObject*)VrbOf(st); n.mine = mine; n.kind = kind; n.parent = parent; };
        add(1211, rifleC, false, NK_RIGHT, 0); add(1212, clipC, false, NK_ITEM, 1211); add(1213, rifle, true, NK_WORLD, 0); add(1214, clip, true, NK_WORLD, 0); g_net[2].heldLocal = true;
    };
    int asked = 0, no = 0;
    auto carry = [&]() {  // everything said goes to the other game, with its numbers for the rifle and the clip
        std::vector<std::string> l; for (auto& f : M.out) l.push_back(f.data); M.out.clear(); if (!slow) l.insert(l.end(), waits.begin(), waits.end()), waits.clear();
        for (auto& s : l) {
            if (slow && s[0] == NM_ANSWER) { waits.push_back(s); continue; }
            uint32_t id = 0;
            if (s[0] == NM_PLEASE) { asked++; id = 1213; memcpy(&s[1], &id, 4); id = 1214; memcpy(&s[20], &id, 4); ReadMessage(s); }
            else if (s[0] == NM_ANSWER) { no += !s[18]; id = 1211; memcpy(&s[1], &id, 4); if (s.size() == 29) id = 1212, memcpy(&s[21], &id, 4); ReadMessage(s); }
            else if (s[0] == NM_ROUNDS) { memcpy(&id, &s[1], 4); if (id != 1214) continue; std::string b = s.substr(13); Rd r(b); OnRounds(r, *NetById(1212)); ApplyRounds(*NetById(1212)); }
        } };
    auto frame = [&](bool sit) {  // both games' next frame; sit: the round that slid in is there
        g_lastRecv = NowSec(); if (sit) FLD(slide, P_ON, bool) = false; PartnerFrame(NowSec()); ClipPushFrame(NowSec()); carry(); if (NetItem* c = NetById(1214)) if (c->lastRoundsLook < 0) WatchRounds(*c, NowSec()); carry(); };
    auto at = [&](float y) { hand->pos = hp->pos = {400, y, 0}; };
    auto take = [&]() { at(1.15f); grip = false; frame(true); grip = true; frame(true); return PartnerHolding(1); };
    g_partPress[1].grip = true;
    // ==== a hand on the clip ====
    setup(5, 0); bool on = take();
    check(on && g_partHold[1].which == 1212 && fabsf(g_partHold[1].onPart.y - 0.14f) < 1e-3f && !g_net[0].mine && !g_net[1].mine, "your hand closes at the clip in your friend's rifle: it's on its top round, both stay theirs (120)");
    at(1.135f); frame(true); check(on && !asked && left() == 5, "...a bit down isn't a round yet (120)");
    at(1.125f); frame(true); check(asked == 1 && left() == 4 && in() == 1 && FLD(sockT, P_POS, float) == 1, "...2 cm down: one round goes from the clip into their rifle, by their game (120)");
    check(seen() == 4, "...and your copy of the clip shows what's left (120)");
    at(1.065f); frame(false); check(asked == 2 && left() == 4 && in() == 1, "...three more at once: the one before still slides in, they wait (120)");
    bool one = true; for (int i = 0; i < 3; i++) { frame(true); one &= left() == 3 - i && in() == 2 + i; }
    check(one && g_clipFeeds.empty(), "...then one after the other, none lost, none doubled (120)");
    frame(true); frame(true); check(asked == 2 && left() == 1 && in() == 4 && seen() == 1, "...and no more than were pushed (120)");
    at(1.10f); frame(true); at(1.02f); frame(true); for (int i = 0; i < 4; i++) frame(true);
    check(asked == 3 && left() == 0 && in() == 5, "...up and down again: the last one, an empty clip gives nothing (120)");
    // ==== the hand (0.45): with B or Y it's on the top round, as on your own rifle ====
    {   auto wasMG = MG; static bool button; button = false; MG = {}; MG.tried = true; MG.inputType = (Il2CppObject*)&kObj; MG.mButton = MI(1939); FObj* input = New(&kObj); MG.input = il2cpp_gchandle_new((Il2CppObject*)input, false);
        static decltype(il2cpp_runtime_invoke) inv; inv = il2cpp_runtime_invoke;
        il2cpp_runtime_invoke = [](const MethodInfo* m, void* self, void** a, Il2CppObject** exc) -> Il2CppObject* { static struct { void* k; void* mon; bool v; } box = {}; if (m == MG.mButton) { *exc = nullptr; box.v = button && *(int*)a[0] == 1 && *(int*)a[1] == 1; return (Il2CppObject*)&box; } return inv(m, self, a, exc); };
        FObj* push = New(&kObj); push->go = New(&kGO); FLD(cC, 0x80, FObj*) = push; CP.offPushGp = 0x80; const int before = asked;
        auto onRound = [&]() { return PartnerHolding(1) && il2cpp_gchandle_get_target(g_partHold[1].gp) == (Il2CppObject*)push; };
        setup(5, 0); take(); const bool first = onRound(); at(1.10f); button = true; frame(true); check(!first && onRound() && fabsf(push->go->pos.y - 1.14f) < 1e-3f && asked - before == 0, "your hand on the clip and B or Y down: it goes onto the top round, thumb down; how far it was before doesn't count (1653)");
        at(1.079f); frame(true); frame(true); check(asked - before == 1 && left() == 4 && onRound() && fabsf(push->go->pos.y - 1.13f) < 1e-3f, "...2 cm down from there: a round is in, and the thumb is on the next one (1654)");
        button = false; at(1.10f); frame(true); check(PartnerHolding(1) && !onRound(), "...the button let go and the hand up: at the clip again (1655)");
        const int without = asked; at(1.05f); frame(true); check(!onRound() && asked == without, "...pushed down without the button: nothing goes in, as on your own rifle (1656, CLIPBTN_OFF)");
        MG = wasMG; il2cpp_runtime_invoke = inv; CP.offPushGp = 0; setup(0, 0); take(); asked = 3; at(1.02f); frame(true); }
    // ==== taken out ====
    at(1.21f); frame(true); frame(true); check(asked == 4 && removed == 1 && !UAlive(FLD(cT, C_IN, Il2CppObject*)), "...pulled up: the empty clip comes out of their rifle (120)");
    if (NetItem* c = NetById(1212)) c->kind = NK_WORLD; frame(true); check(asked == 4 && on && !PartnerHolding(1), "...and your hand is free again (120)");
    check(grabs == 1 && g_net[1].mine && !g_net[0].mine, "...into your hand, and it's yours; the rifle stays theirs (120)");
    setup(3, 0); on = take(); asked = 0; at(1.21f); frame(true); frame(true); check(on && !asked && !removed && PartnerHolding(1), "3244: 6 cm up with rounds left in it: the clip stays in, that's only the way up for the next push (116)");
    setup(3, 0); on = take(); asked = 0; slow = true; at(1.25f); frame(true); frame(true); bool waited = PartnerHolding(1) && asked == 1; grip = false; frame(true); slow = false; frame(true);
    check(on && removed == 1 && waited && !grabs && !g_net[1].mine && ClipHandOn(), "...your hand let go before their answer: it falls, theirs (120)");
    // ==== 3449-3452: the open palm (CLIPPALM_OFF), and who says what of a clip's rounds is drawn (CLIPSEEN_OFF) ====
    {   auto tchWas = TCH; const size_t hcWas = NU.offHandCol; FObj* fWas = FLD(hand, 0x40, FObj*); static Vec3 palm; TCH.mWant = MI(+[](Il2CppObject*, const MethodInfo*) { return palm; }); NU.offHandCol = 0x40; FLD(hand, 0x40, FObj*) = New(&kObj); at(1.5f);
        auto down = [&](float x, float from, float to) { for (float y = from; y > to; y -= 0.004f) palm = {400 + x, y, 0}, g_clipPalm[1].at -= 1, frame(true); };
        setup(5, 0); grip = false; asked = no = 0; down(0, 1.20f, 1.16f); const bool none = !asked && ClipPalmGun(1) == 1211 && PupPassGun(1) == 1211 && !ClipPalmGun(0); down(0, 1.16f, 1.149f); const int one1 = asked, l1 = seen(); down(0, 1.149f, 1.085f); for (int i = 0; i < 3; i++) frame(true);
        printf("  (your palm on the clip: %d asked after 1 cm, %d seen; at the bottom %d asked, %d left, %d in their rifle, %d said no)\n", one1, l1, asked, left(), in(), no);
        check(none && one1 == 1 && l1 == 4 && left() == 0 && in() == 5 && !no, "3449: your open palm on the clip in your friend's rifle presses the rounds in, one after the other, and goes through the rifle meanwhile (116)");
        setup(5, 0); asked = 0; down(0.09f, 1.20f, 1.06f); const int beside = asked; palm = {400, 1.09f, 0}; frame(true); palm.y = 1.13f; frame(true); check(!beside && !asked, "3450: ...a palm beside it, or that comes from below, presses nothing");
        setup(5, 0); grip = true; asked = 0; down(0, 1.20f, 1.06f); check(!asked, "3451: ...a closed hand neither"); grip = false; if (PartnerHolding(1)) PartnerLetGo(1); g_clipPalm[1] = {};
        check(ClipRoundPart(g_net[1], (Il2CppObject*)DisplayGoOf(shown[4])) && !ClipRoundPart(g_net[0], (Il2CppObject*)DisplayGoOf(shown[4])) && !ClipRoundPart(g_net[1], (Il2CppObject*)clipC->go), "3452: a round's picture in a clip isn't switched on again by what's told of the clip's parts (it flickered)");
        {   // 3809: laid flat on the clip, your palm's middle is 7 cm beside the round, and the place the game wants your hand at further still
            const auto hbWas = HB; const auto rightWas = U.mPlayerRight; static Il2CppObject* real; real = (Il2CppObject*)hand; U.mPlayerRight = MI(+[](Il2CppObject*, const MethodInfo*) { return real; }); const HandBody bodyWas = g_handBody[1]; static FClass kBox{"BoxCollider"}; FObj *pc = New(&kBox); pc->go = hand; HB.ok = true, HB.noHands = false, HB.offPalm = 0x48, HB.rel[1] = {0.07f, 0, 0, 0, 0, 0, 1}, g_handBody[1].rb = (Il2CppObject*)New(&kObj);
            HB.mSize = MI(+[](Il2CppObject*, const MethodInfo*) { return Vec3{0.09f, 0.03f, 0.1f}; }), HB.mScale = MI(+[](Il2CppObject*, const MethodInfo*) { return Vec3{1, 1, 1}; }); FLD(FLD(hand, 0x40, FObj*), 0x48, FObj*) = pc;
            setup(5, 0); grip = false; asked = 0; g_clipPalm[1] = {}; for (float y = 1.25f; y > 1.05f; y -= 0.004f) at(y), palm = {400.1f, y, 0}, g_clipPalm[1].at -= 1, frame(true);
            for (int i = 0; i < 3; i++) frame(true); printf("  (your palm laid flat on it, 7 cm beside its middle: %d asked, %d left)\n", asked, left()); check(asked == 5 && !left(), "3809: a palm laid flat on the clip presses the rounds in, also when its middle is beside them (PALMBOX_OFF)");
            {   // 3839-3841: CLIPSOLID_OFF
                static int taken; taken = 0; static decltype(il2cpp_runtime_invoke) inv; inv = il2cpp_runtime_invoke; const auto cpWas = CP; const auto mmWas = MM; const auto colWas = U.colliderType; static FClass kCol{"Collider"}; CP.mRemove = MI(3839); MM.tried = true; MM.mIgnore = MI(3840); MM.mTrigger = MI(3841); U.colliderType = (Il2CppObject*)&kCol; g_magMeet.clear();
                il2cpp_runtime_invoke = [](const MethodInfo* m, void* self, void** a, Il2CppObject** exc) -> Il2CppObject* { static struct { void* k; void* mon; bool v; } b = {};
                    if (m == CP.mRemove) { *exc = nullptr; taken++; FObj* h = FLD((FObj*)self, C_HOLDER, FObj*); std::vector<FObj*> v; for (int i = 0; i < cnt(h) - 1; i++) v.push_back(MkRound(false)); FLD(h, O_HOLDER_ROUNDS, char*) = MkList(v); return nullptr; }
                    if (m == MM.mIgnore) { *exc = nullptr; return nullptr; } if (m == MM.mTrigger) { *exc = nullptr; b.v = false; return (Il2CppObject*)&b; } return inv(m, self, a, exc); };
                setup(5, 0); asked = 0; g_clipPalm[1] = {}; at(1.25f); palm = {400.1f, 1.25f, 0}; const bool before = ClipMeets(g_net[1], NowSec()); frame(true); at(1.19f); frame(true); const bool over = ClipMeets(g_net[1], NowSec()) && g_magMeet.size() == 1 && g_magMeet[0].seated;
                std::vector<double> when; int was = 0; at(1.09f); for (int i = 0; i < 70; i++) { g_skew += 0.011; frame(true); if (asked > was) was = asked, when.push_back(NowSec()); } double least = 9; for (size_t i = 1; i < when.size(); i++) least = fmin(least, when[i] - when[i - 1]);
                printf("  (6 cm in at once: %d asked, at least %.0f ms apart, %d by the game's own code)\n", asked, least * 1000, taken);
                check(!before && over && !ClipMeets(g_net[0], NowSec()), "3839: your palm over the clip in their rifle: the rounds are solid to it, not to the rifle (116)");
                check(when.size() >= 3 && least > 0.095, "3840: ...they go in one after the other, each when the one before has slid down, as on your own rifle (116)"); check(taken == asked, "3841: ...taken out by the game's own code, so the rest slides after them (116)");
                il2cpp_runtime_invoke = inv; CP = cpWas; MM = mmWas; U.colliderType = colWas; g_magMeet.clear(); }
            HB = hbWas, U.mPlayerRight = rightWas, g_handBody[1] = bodyWas, g_clipPalm[1] = {}, at(1.5f); }
        // 3806-3808: PALMBOX_OFF
        const Vec3 half = {0.045f, 0.015f, 0.05f}, top = {0, 1, 0}, up = {0, 1, 0}; float u = 9; ClipPalm m; int in_ = 0; auto box = [&](float x, float y, float z) { return Pose{x, y, z, 0, 0, 0, 1}; };
        check(PalmUnder(box(0, 1.10f, 0), half, top, up, &u) && fabsf(u - 0.085f) < 0.006f && PalmUnder(box(0.07f, 1.02f, 0), half, top, up, &u) && fabsf(u - 0.005f) < 0.006f && !PalmUnder(box(0.09f, 1.02f, 0), half, top, up, &u), "3806: how high your palm's underside is over the round, also when its middle is 7 cm beside it");
        for (float y = 1.12f; y > 0.99f; y -= 0.004f) { const Pose p = box(0.07f, y, 0.02f); const bool o = PalmUnder(p, half, {0, 1 - 0.011f * in_, 0}, up, &u); in_ += in_ < 5 && PalmPresses(m, o, u, y - 1); } check(in_ >= 2 && in_ <= 5, "3807: ...pressed down on them they go in, one after the other");
        m = {}; in_ = 0; for (float y = 0.90f; y < 1.2f; y += 0.004f) { const bool o = PalmUnder(box(0, y, 0), half, top, up, &u); in_ += PalmPresses(m, o, u, y - 1); } const int below = in_; m = {}; for (float x = 0.3f; x > -0.3f; x -= 0.004f) { const bool o = PalmUnder(box(x, 1.0f, 0), half, top, up, &u); in_ += PalmPresses(m, o, u, 0); } check(!below && !in_, "3808: ...a hand that comes from below or from the side pushes nothing");
        TCH = tchWas; NU.offHandCol = hcWas; FLD(hand, 0x40, FObj*) = fWas; }
    // ==== 5911 to 5918 (CLIPNAT_OFF): the clip sits in the socket of the rifle's copy, and the game's own code has your hand ====
    {   enum { S_LOAD = 0x60, S_THR = 0x64, S_LEN = 0x68, S_OUT = 0x6c, S_CLIP = 0x78, S_AT = 0x80, S_Y = 0x84, S_LY = 0x88, L_GP = 0x20, L_IN = 0x90, IN_ = 5911 }; const auto cnWas = CN; const auto cpWas = CP; const auto cdWas = CD; const auto mgWas = MG; const auto mmWas = MM; const auto colWas = U.colliderType; const auto origWas = orig_ClipSocket;
        static bool button, tight; button = tight = false; static int byGame; byGame = 0; static FObj *sR, *sC, *sG, *sB; sR = rifleC, sC = clipC, sG = cC, sB = nullptr; static FClass kL{"List"}, kCol{"Collider"}; static FakeMI mA{(void*)5912, "Add", 1}, mR{(void*)5913, "RemoveAt", 1}; const auto methodsWas = il2cpp_class_get_methods; static decltype(il2cpp_class_get_methods) meth; meth = methodsWas;
        il2cpp_class_get_methods = [](Il2CppClass* k, void** it) -> const MethodInfo* { if (k != (Il2CppClass*)&kL) return meth(k, it); const intptr_t i = (intptr_t)*it; if (i > 1) return nullptr; *it = (void*)(i + 1); return (const MethodInfo*)(i ? &mR : &mA); };
        auto list = []() { char* l = MkList({}); *(FClass**)l = &kL; return l; }; FLD(FLD(cC, C_GP, FObj*), L_GP, char*) = list(); FLD(InterOf(clipC), L_IN, char*) = list(); FObj* push = New(&kObj); push->go = New(&kGO); FLD(cC, 0x80, FObj*) = push; CP.offPushGp = 0x80;
        MG = {}; MG.tried = true; MG.inputType = (Il2CppObject*)&kObj; MG.mButton = MI(1939); FObj* input = New(&kObj); MG.input = il2cpp_gchandle_new((Il2CppObject*)input, false); MM.tried = true; MM.mIgnore = MI(3840); MM.mTrigger = MI(3841); U.colliderType = (Il2CppObject*)&kCol; FObj *shR = New(&kCol), *shC = New(&kCol), *palmCol = New(&kCol); shR->go = rifleC->go, shC->go = clipC->go, palmCol->go = New(&kGO); rifleC->go->comps.push_back(shR), clipC->go->comps.push_back(shC);
        static decltype(il2cpp_runtime_invoke) inv; inv = il2cpp_runtime_invoke;
        il2cpp_runtime_invoke = [](const MethodInfo* m, void* self, void** a, Il2CppObject** exc) -> Il2CppObject* { static struct { void* k; void* mon; bool v; } box = {}; *exc = nullptr;
            if (m == MG.mButton) { box.v = button && *(int*)a[0] == 1 && *(int*)a[1] == 1; return (Il2CppObject*)&box; } if (m == MM.mIgnore) return nullptr; if (m == MM.mTrigger) { box.v = false; return (Il2CppObject*)&box; }
            if (m == (const MethodInfo*)&mA || m == (const MethodInfo*)&mR) { char* l = (char*)self; std::vector<FObj*> v; const int k = *(int*)(l + 0x18); for (int i = 0; i < k; i++) v.push_back(((FObj**)(*(char**)(l + 0x10) + 0x20))[i]); if (m == (const MethodInfo*)&mA) v.push_back((FObj*)a[0]); else v.erase(v.begin() + *(int*)a[0]); *(void**)(l + 0x10) = MkArray(v); *(int*)(l + 0x18) = (int)v.size(); return nullptr; }
            if (m == CD.mInsert) { FObj* s = (FObj*)self; box.v = !tight && !(sB && FLD(sB, 0x30, float) < 0.9f) && s->go == sR->go && !FLD(s, S_CLIP, FObj*); if (box.v) FLD(s, S_CLIP, FObj*) = (FObj*)a[0], FLD((FObj*)a[0], C_IN, FObj*) = s, FLD(s, P_POS, float) = 1, FLD(s, S_THR, float) = -0.6f, NewGroup({VrbOf(sR), VrbOf(sC)})->go->kids = {sR->go, sC->go}; return (Il2CppObject*)&box; }
            if (m == CD.mRemove && ((FObj*)self)->go == sR->go) { FLD((FObj*)self, S_CLIP, FObj*) = nullptr; FLD(sG, C_IN, FObj*) = nullptr; FLD(VrbOf(sR), O_VRB_PARENT, FObj*) = FLD(VrbOf(sC), O_VRB_PARENT, FObj*) = nullptr; return nullptr; }
            return inv(m, self, a, exc); };
        static auto less = []() { FObj* h = FLD(sG, C_HOLDER, FObj*); std::vector<FObj*> v; for (int i = 0; i < cnt(h) - 1; i++) v.push_back(MkRound(false)); FLD(h, O_HOLDER_ROUNDS, char*) = MkList(v); };
        orig_ClipSocket = [](Il2CppObject* o, const MethodInfo*) {  // Update and UpdateHoldingAndMovement
            FObj *s = (FObj*)o, *c = FLD(s, S_CLIP, FObj*); if (!c) return; auto first = [](char* l) { return *(int*)(l + 0x18) ? *(FObj**)(*(char**)(l + 0x10) + 0x20) : nullptr; }; FObj *h = first(FLD(FLD(c, C_GP, FObj*), L_GP, char*)), *root = first(FLD(InterOf(sC), L_IN, char*)); float &pos = FLD(s, P_POS, float), &thr = FLD(s, S_THR, float); bool& load = FLD(s, S_LOAD, bool); const int n = cnt(FLD(c, C_HOLDER, FObj*));
            thr = fmaxf(thr, fminf(pos, 0) - FLD(s, S_OUT, float) / FLD(s, S_LEN, float));
            if (h != FLD(s, P_HAND, FObj*)) FLD(s, S_AT, float) = pos, FLD(s, S_Y, float) = h ? h->pos.y : 0, load = false;
            else if (!h || root == h) { float& v = FLD(s, 0x8c, float); load = false; v += (h ? -1 : 1) * 3.55f * 0.011f; pos = fminf(1, pos + v * 0.011f / FLD(s, S_LEN, float)); if (pos >= 1) v = 0; }  // nobody but this hand has the rifle: it hangs from the clip, and slides off
            else if (button && pos > 0.9f && (load || n)) { pos = 1; if (!load || (n && FLD(s, S_LY, float) - h->pos.y > 0.02f)) { if (load) less(); FLD(s, S_LY, float) = h->pos.y; } load = true; }
            else load = false, pos = fminf(1, FLD(s, S_AT, float) + (FLD(s, S_Y, float) - h->pos.y) / FLD(s, S_LEN, float));
            FLD(s, P_HAND, FObj*) = h; if (pos < thr) byGame++; };
        CN.ok = true; CN.clip = S_CLIP; CN.loading = S_LOAD; CN.thr = S_THR; CN.dist = S_LEN; CN.margin = S_OUT; CN.gpHands = L_GP; CN.inHands = L_IN; CD.mInsert = MI(IN_); FLD(sockC, S_LEN, float) = 0.016f; FLD(sockC, S_OUT, float) = 0.01f; sockC->cached = (void*)1;
        auto fresh = [&](int k) { if (FLD(sockC, S_CLIP, FObj*)) { if (PartnerHolding(1)) PartnerLetGo(1); void* e = nullptr; Il2CppObject* x; (void)e; il2cpp_runtime_invoke(CD.mRemove, sockC, nullptr, &x); } setup(k, 0); g_clipNatTry.clear(); button = false; byGame = asked = no = 0; g_clipPalm[1] = {}; VrbOf(clipC)->kin = true; VrbOf(rifleC)->kin = false; };
        auto pic = [&]() { hk_ClipSocket((Il2CppObject*)sockC, nullptr); frame(true); }; auto go = [&](float y) { at(y); pic(); pic(); }; auto lists = [&]() { return *(int*)(FLD(FLD(cC, C_GP, FObj*), L_GP, char*) + 0x18) + *(int*)(FLD(InterOf(clipC), L_IN, char*) + 0x18); };
        fresh(5); on = take(); const bool sits = ClipNatSocket(g_net[1]) == (Il2CppObject*)sockC && KeyVrb(g_net[1].key) == KeyVrb(g_net[0].key) && !VrbOf(clipC)->kin && !VrbOf(rifleC)->kin && !g_net[1].mine; check(on && sits, "5911: the clip in your friend's rifle sits in the socket of its copy, as in your own, and holds nothing still (116)");
        go(1.14f); go(1.05f); check(PartnerHolding(1) && !asked && left() == 5 && seen() == 5 && !g_clipHand[1].pushing, "5912: your hand on it goes down without the button: no round goes in, also right after you put it in (116)");
        button = true; pic(); go(1.029f); pic(); const int one2 = asked, l2 = left(), s2 = seen(); go(1.008f); pic(); pic(); check(one2 == 1 && l2 == 4 && s2 == 4 && asked == 2 && left() == 3 && in() == 2 && seen() == 3 && g_clipHand[1].pushing && !lists(), "5913: ...with the button each 2 cm is one round, by the game's own code; their game has as many, and your hand is in none of its lists afterwards (116)");
        button = false; go(1.18f); const bool stays = !asked || (asked == 2 && !removed); go(1.24f); pic(); printf("  (up: %d asked, %d out in their game, %d in your hand; by the copy's own code out %d times)\n", asked, removed, grabs, byGame);
        check(stays && asked == 3 && removed >= 1 && grabs == 1 && !byGame && g_net[1].mine && !g_net[0].mine && KeyVrb(g_net[1].key) == g_net[1].key && g_clipNats.empty(), "5914: ...a few cm up it stays, further up it's out, once, in your hand; the rifle stays theirs (116)");
        fresh(5); on = take(); for (int i = 0; i < 40; i++) pic();
        check(on && PartnerHolding(1) && !asked && !removed && left() == 5, "5990: you put a clip into your friend's rifle and keep your hand still on it: it stays in (0.152 s later it slid out by itself, and in, and out: CLIPHANG_OFF) (116)");
        fresh(5); grip = false; pic(); pic(); g_clipPalm[1].clip = 1212, g_clipPalm[1].gun = 1211, g_clipPalm[1].seen = NowSec(); less(); pic(); pic(); const bool byPalm = asked == 1 && left() == 4 && seen() == 4; g_clipPalm[1] = {}; less(); pic(); check(byPalm && asked == 1 && seen() == 4 && left() == 4, "5915: your palm pushes one in, by the game's own collision: their game is asked once. Taken by anything else, it's put back (116)");
        { HandPass m; HandPassFrame(m, 1211, (Il2CppObject*)palmCol, nullptr, NowSec(), "your"); bool r = false, c = false; for (GcHandle g : m.its) r |= il2cpp_gchandle_get_target(g) == (Il2CppObject*)shR, c |= il2cpp_gchandle_get_target(g) == (Il2CppObject*)shC; check(r && !c, "5916: your palm goes through your friend's rifle, but not through the clip in it: the rounds stop it (116)"); HandPassEnd(m); }
        fresh(5); on = take(); blocked = true; pic(); button = true; pic(); go(1.12f); pic(); check(on && no == 1 && seen() == 5 && left() == 5, "5917: their game says no: the round is back in the clip (116)"); blocked = false;
        fresh(5); tight = true; on = take(); at(1.12f); pic(); const int noButton = asked; at(1.15f); button = true; pic(); at(1.12f); pic(); check(on && !ClipNatSocket(g_net[1]) && !noButton && asked == 1 && left() == 4, "5918: it doesn't go into the copy: the button is asked for all the same (116, CLIPBTN_OFF)"); tight = false;
        {   // the copy of their rifle has its bolt back only for the eye: inside it's shut, and the game puts no clip into a shut rifle
            static FClass kBoltF{"BoltActionFirearm"}; const auto boWas = BO; FObj *bf = New(&kBoltF), *b = New(&kObj); bf->go = rifleC->go; rifleC->go->comps.push_back(bf); FLD(bf, 0x70, FObj*) = b; BO = {}; BO.ok = true; BO.gunType = (Il2CppObject*)&kBoltF; BO.gBolt = 0x70; BO.grab = BO.tr = BO.trTurn = 0x20; BO.pull = 0x30; BO.pullWas = 0x34; BO.lift = 0x38; BO.liftWas = 0x3c;
            sB = b; fresh(5); on = take(); const bool sits2 = ClipNatSocket(g_net[1]) == (Il2CppObject*)sockC && FLD(b, 0x30, float) == 1 && FLD(b, 0x34, float) == 1 && FLD(b, 0x38, float) == 1;
            grip = false; pic(); { Il2CppObject* x; il2cpp_runtime_invoke(CD.mRemove, sockC, nullptr, &x); } g_clipNatTry[1212] = NowSec() + 9; pic(); const bool shut2 = !FLD(b, 0x30, float) && !FLD(b, 0x38, float);
            check(on && sits2 && shut2, "5919: their rifle's copy is shut inside: it's opened for the clip, nothing thrown out, and shut again when the clip is out (116)"); sB = nullptr; BO = boWas; rifleC->go->comps.pop_back(); }
        fresh(0); PartnerHolding(1) ? PartnerLetGo(1) : (void)0; grip = false; button = false; for (auto& s : g_clipNats) FreeHandle(s.socket); g_clipNats.clear(); FLD(sockC, S_CLIP, FObj*) = nullptr; FLD(cC, C_IN, FObj*) = nullptr; FLD(VrbOf(rifleC), O_VRB_PARENT, FObj*) = FLD(VrbOf(clipC), O_VRB_PARENT, FObj*) = nullptr; rifleC->go->comps.pop_back(), clipC->go->comps.pop_back();
        il2cpp_runtime_invoke = inv; il2cpp_class_get_methods = methodsWas; orig_ClipSocket = origWas; CN = cnWas; CP = cpWas; CD = cdWas; MG = mgWas; MM = mmWas; U.colliderType = colWas; g_clipPalm[1] = {}; }
    // ==== it can't be done ====
    setup(5, 3); on = take(); asked = no = 0; at(1.05f); for (int i = 0; i < 6; i++) frame(true);
    check(on && asked == 1 && left() == 3 && in() == 5 && g_clipFeeds.empty(), "no more than there's room for: the rest stays in the clip (120)");
    g_clipAhead.at -= 2; frame(true); check(seen() == 3, "3254: ...and what didn't go in is seen in it again"); at(1.02f); frame(true); check(no == 1 && left() == 3 && in() == 5, "...it's full: no (120)");
    setup(5, 0); on = take(); asked = no = 0; blocked = true; at(1.12f); frame(true); check(on && asked == 1 && no == 1 && left() == 5 && in() == 0, "the bolt is in the way: no, nothing moves (120)");
    setup(5, 0); on = take(); asked = no = 0; FLD(sockT, P_HAND, FObj*) = New(&kObj); at(1.12f); frame(true); check(on && no == 1 && left() == 5, "their own hand is on the clip: theirs counts (120)");
    setup(5, 0); on = take(); asked = no = 0; at(1.05f); frame(false); FLD(sockT, P_HAND, FObj*) = New(&kObj); frame(true); frame(true); check(on && left() == 4 && in() == 1 && g_clipFeeds.empty(), "...also in the middle of your push: the rest is dropped (120)");
    setup(2, 0); on = take(); asked = no = 0; at(1.05f); frame(false); { FObj* h = FLD(cT, C_HOLDER, FObj*); FLD(h, O_HOLDER_ROUNDS, char*) = MkList({}); } frame(true); frame(true); check(on && left() == 0 && in() == 1 && g_clipFeeds.empty(), "...they pushed the last one themselves: never below nothing (120)");
    // ==== CLIPAHEAD_OFF: what's pushed in is gone here at once ====
    setup(5, 0); on = take(); asked = no = 0; slow = true; at(1.125f); frame(true); const int atOnce = seen(); at(1.105f); frame(true); const int two = seen(); slow = false; frame(true); frame(true); frame(true);
    printf("  (pushed in, before a word of theirs: %d then %d of 5 seen; after: %d seen, %d left)\n", atOnce, two, seen(), left()); check(atOnce == 4 && two == 3 && seen() == 3 && left() == 3 && !g_clipAhead.id, "3243: a round your thumb pushes in is gone from the clip at once, and counted once");
    setup(5, 0); on = take(); asked = no = 0; blocked = true; at(1.125f); frame(true); frame(true); check(on && no == 1 && seen() == 5 && !g_clipAhead.id, "3246: ...their game says no: it's back in the clip"); blocked = false;
    // ==== the hand that brought it ====
    setup(5, 0); at(1.15f); grip = true; frame(true); on = PartnerHolding(1); g_held[1].vrb = g_net[1].key; ClipGiven(g_net[1]); g_held[1].vrb = nullptr; g_net[1].kind = NK_WORLD; frame(true); bool early = PartnerHolding(1); g_net[1].kind = NK_ITEM; frame(true);
    bool then = PartnerHolding(1); frame(true); asked = 0; at(1.12f); frame(true); check(!on && !early && then && asked == 1 && left() == 4, "the hand that brought the clip pushes on without opening (120)");
    at(1.22f); frame(true); check(then && !removed && left() == 4, "...it doesn't pull it out again while there are rounds in it (120)");
    grip = false; frame(true); check(then && !PartnerHolding(1), "...opened: off (120)");
    // ==== 4854: CLIPLEFT_OFF ====
    setup(3, 0); { NetItem* c = NetById(1212); c->roundsAt = 0; c->roundsDirty = false; c->carried.resize(1); } auto lit = [&]() { int k = 0; for (FObj* d : shown) k += DisplayGoOf(d)->active; return k; };
    for (FObj* d : shown) DisplayGoOf(d)->active = true; const int wereLit = lit(); usleep(520000); frame(true); check(wereLit == 5 && lit() == 3 && DisplayGoOf(shown[2])->active, "your friend's clip shows no more rounds than it has (120, 4854)"); for (FObj* d : shown) DisplayGoOf(d)->active = true;
    // ==== 2938, 2939: CLIPALL_OFF ====
    {   auto rWas = U.rendererType; const double skewWas = g_skew; U.rendererType = (Il2CppObject*)&kRend; setup(3, 0); g_clipSeen.clear(); g_roundPicture = 0;
        std::vector<FObj*> own; for (int i = 0; i < 5; i++) own.push_back(NewDisplay(nullptr, "ClipRound")), DisplayGoOf(own.back())->active = true; FLD(cT, P_SHOWN, void*) = MkArray(own);
        FObj *stray = DisplayGoOf(NewDisplay(nullptr, "ClipRound")), *body = DisplayGoOf(NewDisplay(nullptr, "ClipBody")); stray->active = body->active = true; for (FObj* g : {stray, body}) g->go = clip->go, clip->go->kids.push_back(g);
        auto litOwn = [&]() { int k = 0; for (FObj* d : own) k += DisplayGoOf(d)->active; return k; };
        frame(true); const int first = litOwn(); for (int i = 0; i < 4; i++) g_skew += 0.6, g_lastRecv = NowSec(), frame(true);
        check(first == 5 && litOwn() == 3, "2938: the clip in your own rifle shows no more rounds than it has"); check(!stray->active && body->active, "2939: ...also a round's picture that is in no list goes, the clip itself stays");
        clip->go->kids.clear(); FLD(cT, P_SHOWN, void*) = nullptr; g_skew = skewWas; U.rendererType = rWas; }
    g_net.clear(); g_clipFeeds.clear(); g_partnerReqs.clear(); g_partnerDone.clear(); il2cpp_runtime_invoke = was; PT = wasPT; HL = wasHL; CD = wasCD; CP = wasCP; LD = wasLD; NA = wasNA; M = wasM;
    hand->pos = handWas; hand->go = goWas; g_handT[1]->pos = htWas; FLD(hand, 0x30, FObj*) = nullptr; g_netPlayer = playerWas; IT.offHoldInteractable = holdIn; g_netLevel = levelWas; g_held[0] = held0; g_held[1] = held1;
    for (FObj* o : {rifleC, clipC, rifle, clip}) Kill(o->go);
}
