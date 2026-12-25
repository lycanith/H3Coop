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
        at(1.075f); frame(true); check(onRound(), "...pushed without the button: the same (1656)");
        MG = wasMG; il2cpp_runtime_invoke = inv; CP.offPushGp = 0; setup(0, 0); take(); asked = 3; at(1.02f); frame(true); }
    // ==== taken out ====
    at(1.21f); frame(true); frame(true); check(asked == 4 && removed == 1 && !UAlive(FLD(cT, C_IN, Il2CppObject*)), "...pulled up: the empty clip comes out of their rifle (120)");
    if (NetItem* c = NetById(1212)) c->kind = NK_WORLD; frame(true); check(asked == 4 && on && !PartnerHolding(1), "...and your hand is free again (120)");
    check(grabs == 1 && g_net[1].mine && !g_net[0].mine, "...into your hand, and it's yours; the rifle stays theirs (120)");
    setup(3, 0); on = take(); asked = 0; at(1.21f); frame(true); frame(true); check(on && !asked && !removed && PartnerHolding(1), "3244: 6 cm up with rounds left in it: the clip stays in, that's only the way up for the next push (116)");
    setup(3, 0); on = take(); asked = 0; slow = true; at(1.25f); frame(true); frame(true); bool waited = PartnerHolding(1) && asked == 1; grip = false; frame(true); slow = false; frame(true);
    check(on && removed == 1 && waited && !grabs && !g_net[1].mine && ClipHandOn(), "...your hand let go before their answer: it falls, theirs (120)");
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
