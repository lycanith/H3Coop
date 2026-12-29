// Part of "units": your hand on a part of the friend's gun claims nothing, and "please do this to your gun" gets its answer
static struct { int held = 0, ended = 0, why = 0, done = 0, answers = 0, result = -1, reason = 0; uint32_t gun = 0, bytes = 0, no = 0; bool opens = false, refuse = false; Vec3 spot = {}; FObj *part = nullptr, *gp = nullptr; } g_pt;
static void PartnerStub() {  // kind 99 and request 99: nobody else's
    static bool once = false; if (once) return; once = true;
    PartnerAddPart({99, "test part", "PARTTEST_OFF",
        [](NetItem&, Vec3, PartSpot& s) { if (!g_pt.part) return false; s.part = s.at = (Il2CppObject*)g_pt.part; s.gp = (Il2CppObject*)g_pt.gp; s.where = g_pt.part->pos; return true; },
        [](NetItem&, NetItem& in, Il2CppObject* i) { return g_pt.opens && in.kind == NK_ITEM && i == (Il2CppObject*)CompOf(((FObj*)in.key)->go, &kInter); },
        [](NetItem& gun, PartHold&, int, double) { g_pt.held++; g_pt.gun = gun.id; },
        [](NetItem*, PartHold&, int, int why, double) { g_pt.ended++; g_pt.why = why; }});
    PartnerAddWhat({99, "test request", "PARTTEST_OFF",
        [](NetItem&, Rd& in, int player, Wr& out, uint8_t& why) { uint32_t v = in.u32(); if (g_pt.refuse || in.bad) { why = 17; return false; } g_pt.done++; out.u32(v + 1 + (uint32_t)player * 0); return true; },
        [](uint32_t no, uint32_t, int result, uint8_t why, Rd& in) { g_pt.answers++; g_pt.no = no; g_pt.result = result; g_pt.reason = why; g_pt.bytes = in.u32(); }});
}
// "parts", over the lossy line: the joiner asks (send), and both look at what came of it
static uint32_t PartnerStubAsk(int* done, int* result, uint32_t* bytes, bool send) {
    if (done) *done = g_pt.done, *result = g_pt.result, *bytes = g_pt.bytes;
    if (!send) return 0;
    for (auto& n : g_net) if (!n.mine && n.kind == NK_RIGHT && Live((FObj*)n.key) && ((FObj*)n.key)->go->name == "Item_Pistol") { Wr w; w.u32(41); return PartnerAsk(99, n, w.s); }
    return 0;
}
// Rule 2: only grips their hands aren't on; it only holds on (src/partgrip.inc)
static FClass kGripC{"GrabPoint"};
static void GripsTest(const std::function<void(bool, const char*)>& check) {
    enum { GT_GRIP = 1921, GT_SET, GT_TIMER, GT_ROOT, GT_GRAB };
    static bool closed[2]; closed[0] = closed[1] = false; static int grabs = 0; grabs = 0; int drops = 0; static decltype(il2cpp_runtime_invoke) was; was = il2cpp_runtime_invoke;
    auto ptWas = PT; auto ggWas = GG; Il2CppObject* playerWas = g_netPlayer; size_t holdIn = IT.offHoldInteractable, gpWas = NA.offGrabPoint, parWas = NA.offGpParents; uint32_t levelWas = g_netLevel; auto h0 = g_held[0], h1 = g_held[1];
    Vec3 hw[2] = {g_hand[0]->pos, g_hand[1]->pos}, tw[2] = {g_handT[0]->pos, g_handT[1]->pos}; FObj* gw[2] = {g_hand[0]->go, g_hand[1]->go}; FObj* hp[2];
    PT.tried = PT.ok = true; PT.offHover = 0x30; PT.offAnimator = 0x38; PT.offOnGp = 0x20; PT.offNoGrab = 0x60; PT.mGrip = MI(GT_GRIP); PT.mTrigger = nullptr; PT.mSetGrab = MI(GT_SET); PT.mTimerSet = MI(GT_TIMER);
    IT.offHoldInteractable = O_HOLD_IN; NA.offGrabPoint = 0x88; NA.offGpParents = 0x20; g_netPlayer = (Il2CppObject*)g_player; Drop(0); Drop(1);
    GG = {}; GG.ok = true; GG.type = (Il2CppObject*)&kGripC; GG.mRoot = MI(GT_ROOT); GG.mGrab = MI(GT_GRAB);
    for (int h = 0; h < 2; h++) { hp[h] = New(&kTr); g_hand[h]->go = nullptr; g_hand[h]->rot = {0, 0, 0, 1}; FLD(g_hand[h], 0x30, FObj*) = hp[h]; FLD(g_hand[h], 0x38, FObj*) = New(&kObj); FLD(g_hand[h], 0x88, FObj*) = nullptr; g_partHold[h] = PartHold(); g_gripSaid[h] = g_theirGrip[h] = GripSaid(); g_myGrip[h] = MyGrip(); g_theirPart[h] = TheirPart(); }
    il2cpp_runtime_invoke = [](const MethodInfo* m, void* self, void** a, Il2CppObject** exc) -> Il2CppObject* {
        static struct { void* k; void* mon; bool v; } box = {};
        if (m == PT.mGrip) { *exc = nullptr; box.v = closed[self == g_hand[1]]; return (Il2CppObject*)&box; }
        if (m == PT.mSetGrab || m == PT.mTimerSet) { *exc = nullptr; return nullptr; }
        if (m == GG.mRoot) { *exc = nullptr; return (Il2CppObject*)self; }
        if (m == GG.mGrab) { *exc = nullptr; grabs++; FObj* h = (FObj*)self; for (auto* st : g_world) if (Live(st) && InterOf(st) == a[0]) FLD(h, O_HOLD, FObj*) = st, InterOf(st)->held = true; FLD(h, O_HOLD_IN, void*) = a[0]; FLD(h, 0x88, void*) = a[1]; return nullptr; }
        return was(m, self, a, exc);
    };
    g_havePeer = g_haveRemote = true; g_lastRecv = NowSec(); g_mySession = 6; E.peerSession = 5; g_netLevel = 7; M.out.clear(); g_turned.clear(); g_actItems.clear();
    FObj *gun[2] = {MakeItem("Item_Rifle", {500, 1, 0}, 0), MakeItem("Item_Rifle", {540, 1, 0}, 0)}, *gp[2][3]; const float along[3] = {0, 0.3f, 0.6f};  // pistol grip, foregrip, barrel
    gun[1]->go->rot = {0, 1, 0, 0};
    for (int i = 0; i < 2; i++) for (int k = 0; k < 3; k++) { FObj *g = New(&kGripC), *at = New(&kGO); at->pos = {i ? 540 - along[k] : 500 + along[k], 1, 0}; g->go = at; FLD(g, 0x20, char*) = MkList({InterOf(gun[i])}); gun[i]->go->comps.push_back(g); gp[i][k] = g; }
    auto setup = [&]() { g_net.clear(); g_net.reserve(8);
        g_net.emplace_back(); NetItem& a = g_net.back(); a.id = 1301; a.epoch = 3; a.kind = NK_RIGHT; a.key = (Il2CppObject*)VrbOf(gun[0]);
        g_net.emplace_back(); NetItem& c = g_net.back(); c.id = 1303; c.epoch = 3; c.mine = c.heldLocal = true; c.key = (Il2CppObject*)VrbOf(gun[1]); };
    auto frame = [&]() { g_lastRecv = NowSec(); PartnerFrame(NowSec()); PartGripFrame(NowSec()); };
    auto to = [&](int h, float x) { g_hand[h]->pos = hp[h]->pos = g_handT[h]->pos = {500 + x, 1.02f, 0}; };
    auto take = [&](int h, float x) { to(h, x); closed[h] = false; frame(); closed[h] = true; frame(); return PartnerHolding(h) && g_partHold[h].entry == kGripPart; };
    auto open = [&](int h) { closed[h] = false; frame(); };
    auto on = [&](int h) { return PartnerHolding(h) && g_partHold[h].gp ? (FObj*)il2cpp_gchandle_get_target(g_partHold[h].gp) : nullptr; };
    // the owner's hand h on grip k of its gun (-1: off), told and heard
    auto own = [&](int h, int k) { FLD(g_hand[h], O_HOLD_IN, FObj*) = k < 0 ? nullptr : InterOf(gun[1]); FLD(g_hand[h], 0x88, FObj*) = k < 0 ? nullptr : gp[1][k];
        std::vector<PartEntry> out; SendGrips(*NetById(1303), out, NowSec(), 0.3); for (auto& e : out) if (e.idx >= PE_GRIP) OnGrip(*NetById(1301), e.idx - PE_GRIP, e.flags & PE_ON, {e.lp[0], e.lp[1], e.lp[2]}, NowSec());
        FLD(g_hand[h], O_HOLD_IN, FObj*) = nullptr; FLD(g_hand[h], 0x88, FObj*) = nullptr; return (int)out.size(); };
    auto claims = [&]() { int n = 0; for (auto& f : M.out) n += !f.data.empty() && f.data[0] == NM_CLAIM; return n; };
    setup(); frame();
    StatePacket remWas = g_remote; g_remote.right = {500.02f, 1, 0, 0, 0, 0, 1};
    check(!take(1, 0.01f), "nothing told yet: what's near the friend's shown hand can't be taken (120)"); open(1); g_remote = remWas;
    int said = own(1, 0);
    check(said == 1 && !take(1, 0.01f), "the friend's hand is on the pistol grip: yours can't take that one (120)"); open(1);
    check(take(1, 0.29f) && on(1) == gp[0][1], "...the foregrip is free: your hand holds on (120)");
    check(!NetById(1301)->mine && !claims() && !grabs && !g_held[1].storable, "...the gun stays theirs, nothing is claimed or grabbed (120)");
    HandEntry e = g_myGrip[1].last; e.id = 1303; bool shown = GripHand(*NetById(1303), e, NowSec()) != nullptr;
    check(e.kind == PK_GRIP && fabsf(e.a[0] - 0.3f) < 0.01f && shown, "...and the owner's game shows it there (120)");
    check(!take(0, 0.3f), "your other hand can't take the same grip (120)"); open(0);
    check(take(0, 0.6f) && on(0) == gp[0][2] && on(1) == gp[0][1], "...the barrel it can: two hands of yours (120)"); open(0);
    own(0, 1); FLD(g_hand[0], O_HOLD_IN, FObj*) = InterOf(gun[1]); FLD(g_hand[0], 0x88, FObj*) = gp[1][1]; shown = GripHand(*NetById(1303), e, NowSec()) != nullptr; FLD(g_hand[0], O_HOLD_IN, FObj*) = nullptr;
    frame(); check(!PartnerHolding(1) && !shown, "the owner takes hold of the grip your hand is on: yours is off, in both games (120)"); open(1);
    check(!take(1, 0.3f), "...both their hands count: neither grip can be taken (120)"); open(1);
    g_pt.part = New(&kTr); g_pt.part->pos = {500.3f, 1, 0}; g_pt.gp = gp[0][1]; to(1, 0.3f); closed[1] = true; frame(); check(!PartnerHolding(1), "...nor anything else that's gripped there, whatever kind it is (120)"); open(1);
    own(0, -1); FLD(g_hand[0], O_HOLD_IN, FObj*) = nullptr; g_theirGrip[0].on = false;
    to(1, 0.3f); closed[1] = true; frame(); check(PartnerHolding(1) && g_partHold[1].entry != kGripPart, "their hand is off it; a part that does something goes before only holding on (120)"); g_pt.part = g_pt.gp = nullptr; open(1);
    // ==== they let go of the whole gun ====
    bool two = take(1, 0.3f) && take(0, 0.6f); NetById(1301)->kind = NK_BODY; frame();
    check(two && !NetById(1301)->mine && !grabs && !PartnerHolding(0) && !PartnerHolding(1), "they put the gun on their body with your hands on it: it stays theirs (120)"); NetById(1301)->kind = NK_RIGHT; open(0); open(1);
    two = take(1, 0.3f) && take(0, 0.6f); M.out.clear(); NetById(1301)->kind = NK_WORLD; frame();
    check(two && NetById(1301)->mine && claims() == 1 && grabs == 2 && FLD(g_hand[1], 0x88, FObj*) == gp[0][1] && FLD(g_hand[0], 0x88, FObj*) == gp[0][2], "they let go of the gun: it's yours once, in both your hands, where they were (120)");
    check(NetById(1301)->epoch == 4, "...claimed once (120)");
    {   // 5945 to 5948: your hand is on its slide, its bolt...
        auto fresh = [&]() { for (int h = 0; h < 2; h++) { Drop(h); FLD(g_hand[h], 0x88, FObj*) = nullptr; FLD(g_hand[h], O_HOLD_IN, FObj*) = nullptr; open(h); } setup(); M.out.clear(); grabs = 0; };
        FObj *slide = New(&kGripC), *sat = New(&kGO); sat->pos = {500.15f, 1, 0}; slide->go = sat; FLD(slide, 0x20, char*) = MkList({InterOf(gun[0])}); g_pt.part = New(&kTr); g_pt.part->pos = sat->pos; g_pt.gp = slide; g_pt.ended = 0;
        auto grab = [&]() { to(1, 0.15f); closed[1] = false; frame(); closed[1] = true; frame(); return PartnerHolding(1) && g_partHold[1].entry != kGripPart; };
        fresh(); bool had = grab(); NetById(1301)->kind = NK_WORLD; frame();
        check(had && NetById(1301)->mine && claims() == 1 && grabs == 1 && FLD(g_hand[1], 0x88, FObj*) == slide && !PartnerHolding(1) && g_pt.ended == 1 && g_pt.why == PE_THEIRS, "5945: they let go of the grip with your hand on the slide: the gun hangs from your hand, by the slide (120, HOLDSTAY_OFF)");
        fresh(); had = grab(); NetById(1301)->kind = NK_BODY; frame(); check(had && !NetById(1301)->mine && !grabs && !claims() && !PartnerHolding(1), "5946: ...they put it in its holster: it stays theirs (120)");
        fresh(); had = grab(); closed[1] = false; frame(); NetById(1301)->kind = NK_WORLD; frame(); check(had && !NetById(1301)->mine && !grabs, "5947: ...your hand is open by then: it falls (120)");
        fresh(); had = grab() && take(0, 0.6f); NetById(1301)->kind = NK_WORLD; frame(); check(had && NetById(1301)->mine && claims() == 1 && grabs == 2 && FLD(g_hand[1], 0x88, FObj*) == slide && FLD(g_hand[0], 0x88, FObj*) == gp[0][2], "5948: ...one hand on the slide and one on the barrel: yours in both, claimed once (120, HOLDSTAY_OFF)");
        fresh(); FLD(slide, 0x20, char*) = MkList({InterOf(gun[1])}); had = grab(); NetById(1301)->kind = NK_WORLD; frame(); check(had && NetById(1301)->mine && grabs == 1 && (FLD(g_hand[1], 0x88, FObj*) == gp[0][0] || FLD(g_hand[1], 0x88, FObj*) == gp[0][1]), "5949: ...a place that isn't the gun's own: it hangs from the nearest one that is, it never falls (120, HOLDCOPY_OFF)");
        {
            FLD(slide, 0x20, char*) = MkList({InterOf(gun[0])}); std::string js; Pose jr = {}; const bool can = SaveItem((Il2CppObject*)VrbOf(gun[0]), &js, &jr, false);
            auto waits = [&](int entry) { fresh(); bool h = entry ? grab() : take(1, 0.29f); NetItem& n = *NetById(1301); n.init = true; n.lastReplace = -1e9; n.lastJsonHash = 1; n.pending = js + " "; n.pendingRoot = jr; n.pendingNow = false; n.lastPoseRecv = NowSec(); n.target = {500, 1, 0, 0, 0, 0, 1};
                Il2CppObject* const k = n.key; FriendItems(NowSec(), 0.011f); frame(); const bool still = PartnerHolding(1) && NetById(1301)->key == k; n.kind = NK_WORLD; FriendItems(NowSec(), 0.011f); frame();
                NetItem& m = *NetById(1301); const bool ok = h && still && m.mine && m.key == k && m.pending.empty() && claims() == 1 && grabs == 1 && FLD(g_hand[1], 0x88, FObj*) == (entry ? slide : gp[0][1]);
                printf("  (a change waits, your hand on its %s: %s, yours %d, the same object %d, grabs %d)\n", entry ? "slide" : "foregrip", ok ? "in your hand" : "it falls", (int)m.mine, (int)(m.key == k), grabs); return ok; };
            const bool a = waits(0); check(can && a, "6033: a round or the safety changed while they had it, they let go with your hand on the foregrip: it's in your hand (120, HOLDCOPY_OFF)");
            const bool b = waits(1); check(can && b, "6034: ...or on the slide, the bolt, the safety, the magazine (120, HOLDCOPY_OFF)");
            // the copy is made anew under your hand (a scope came on): the same places on another object
            fresh(); FObj* anew = MakeItem("Item_Rifle", {500, 1, 0}, 0); FObj* ngp[3]; for (int k = 0; k < 3; k++) { FObj *g = New(&kGripC), *at = New(&kGO); at->pos = {500 + along[k], 1, 0}; g->go = at; FLD(g, 0x20, char*) = MkList({InterOf(anew)}); anew->go->comps.push_back(g); ngp[k] = g; }
            had = take(1, 0.29f); HandsNote(*NetById(1301)); NetById(1301)->key = (Il2CppObject*)VrbOf(anew); HandsBack(*NetById(1301)); const bool there = PartnerHolding(1) && on(1) == ngp[1]; NetById(1301)->kind = NK_WORLD; frame();
            check(had && there && NetById(1301)->mine && FLD(g_hand[1], 0x88, FObj*) == ngp[1], "6035: the copy is made anew with your hand on it: your hand is on the same place of the new one, and gets it (120, HOLDCOPY_OFF)");
            // what became of it is looked at once more
            const bool looks = g_took[1].id == 1301; g_took[1].at = NowSec() - 0.5; frame(); check(looks && !g_took[1].id, "6036: ...and 0.4 s later the log says whether it's really there (120)");
            {   // your hand is on the magazine in it: the one that came with the copy stays, the shared one your hand was on goes
                fresh(); FObj *m[2] = {MakeItem("Item_Mag", {500, 0.9f, 0}, 0), MakeItem("Item_Mag", {500, 0.9f, 0}, 0)}, *mg[2]; for (int i = 0; i < 2; i++) { FObj *g = New(&kGripC), *at = New(&kGO); at->pos = {500, 0.85f, 0}; g->go = at; FLD(g, 0x20, char*) = MkList({InterOf(m[i])}); m[i]->go->comps.push_back(g); mg[i] = g; }
                FObj *gv = CompOf(gun[0]->go, &kVrb), *mv = CompOf(m[1]->go, &kVrb); NewGroup({gv, mv}); g_net.emplace_back(); NetItem& c = g_net.back(); c.id = 1302; c.epoch = 3; c.kind = NK_ITEM; c.parent = 1301; c.key = (Il2CppObject*)VrbOf(m[0]); NetById(1301)->hidden.push_back({il2cpp_gchandle_new((Il2CppObject*)m[1]->go, false), 1302});
                Il2CppObject* in = nullptr; NetById(1301)->kind = NK_WORLD; Il2CppObject* const now = TakeWhole(*NetById(1301), (Il2CppObject*)mg[0], &in);
                check(NetById(1301)->mine && now == (Il2CppObject*)mg[1] && in == (Il2CppObject*)InterOf(m[1]), "6040: your hand was on the magazine in it: on the same place of the one that stays in the gun (120, HOLDCOPY_OFF)");
                FLD(gv, O_VRB_PARENT, FObj*) = FLD(mv, O_VRB_PARENT, FObj*) = nullptr; Kill(m[0]->go); Kill(m[1]->go);
            }
            for (int h = 0; h < 2; h++) { Drop(h); FLD(g_hand[h], 0x88, FObj*) = nullptr; FLD(g_hand[h], O_HOLD_IN, FObj*) = nullptr; open(h); } setup(); Kill(anew->go);
        }
        // the other way round: you hold yours by the slide only, and they take the main grip: it's theirs, and your hand stays on the slide
        fresh(); FLD(slide, 0x20, char*) = MkList({InterOf(gun[0])}); closed[1] = true; to(1, 0.15f); g_gripGift = {}; g_gripGift.id = 1301; g_gripGift.until = NowSec() + 2; g_gripGift.on[1] = true; g_gripGift.gp[1] = (Il2CppObject*)slide; PartGripFrame(NowSec());
        check(PartnerHolding(1) && on(1) == slide && g_partHold[1].entry != kGripPart, "5950: your friend takes the main grip while you have the gun by its slide: it's theirs, and your hand stays on the slide (120, HOLDSTAY_OFF)");
        g_gripGift = {}; g_pt.part = g_pt.gp = nullptr; EndHold(1, PE_GONE, NowSec());
        { fresh(); const auto dWas = R.offDead; auto pWas = g_netPlayer; g_netPlayer = (Il2CppObject*)g_player; R.offDead = 0x97; const auto bWas = FLD(g_player, 0x97, uint8_t); FLD(g_player, 0x97, uint8_t) = 0; const bool held = take(1, 0.29f); FLD(g_player, 0x97, uint8_t) = 1; frame();
          check(held && !PartnerHolding(1), "6030: you die with your hand on their gun: it lets go at once (120, DEADHOLD_OFF)"); FLD(g_player, 0x97, uint8_t) = bWas; R.offDead = dWas; g_netPlayer = pWas; open(1); EndHold(1, PE_GONE, NowSec()); }
    }
    // ==== handed over: your hand on the main grip, theirs only on the foregrip (what 8) ====
    Drop(0); Drop(1); FLD(g_hand[0], 0x88, FObj*) = FLD(g_hand[1], 0x88, FObj*) = nullptr; FLD(g_hand[0], O_HOLD_IN, FObj*) = FLD(g_hand[1], O_HOLD_IN, FObj*) = nullptr; open(0); open(1); setup(); M.out.clear(); g_partnerReqs.clear(); g_partnerDone.clear(); grabs = 0;
    auto mgWas = MG; auto faWas = NA.firearmType; MG.offMainGrip = 0x70; NA.firearmType = (Il2CppObject*)&kFirearm; for (int i = 0; i < 2; i++) FLD(CompOf(gun[i]->go, &kFirearm), 0x70, FObj*) = gp[i][0];
    auto carry = [&]() { auto swap = [](uint32_t v) { return v == 1301 ? 1303u : v == 1303 ? 1301u : v; }; std::vector<std::string> l; for (auto& f : M.out) l.push_back(f.data); M.out.clear();
        for (auto& s : l) { uint8_t t = s[0]; if (t != NM_PLEASE && t != NM_ANSWER && t != NM_CLAIM && t != NM_KEEP) continue; uint32_t v; memcpy(&v, &s[1], 4); v = swap(v); memcpy(&s[1], &v, 4); ReadMessage(s); } };
    auto theirs = [&](int k) { FLD(g_hand[0], O_HOLD_IN, FObj*) = k < 0 ? nullptr : InterOf(gun[1]); FLD(g_hand[0], 0x88, FObj*) = k < 0 ? nullptr : gp[1][k]; };  // the owner's hand 0, in their game
    own(0, 1); own(1, -1); bool main = take(1, 0.01f); theirs(0); carry(); theirs(-1); carry(); check(main && !NetById(1301)->mine && NetById(1303)->mine && !grabs, "their hand is back on the main grip in their game: they keep the gun (120)");
    for (auto& a : g_gripAsk) a.at = -1e9; M.out.clear(); frame(); theirs(1); g_held[0].vrb = (Il2CppObject*)VrbOf(gun[1]); g_held[0].interactable = (Il2CppObject*)InterOf(gun[1]); carry(); theirs(-1); carry();
    check(main && NetById(1301)->mine && grabs == 1 && FLD(g_hand[1], 0x88, FObj*) == gp[0][0], "your hand on the main grip, theirs only on the foregrip: the gun is handed over, into that hand (120)");
    drops = g_forceDrops; carry(); check(!NetById(1303)->mine && g_forceDrops == drops + 1, "...they don't keep it: their hand gives it (120)"); g_held[0] = {};
    NetById(1303)->kind = NK_RIGHT; NetById(1303)->unplaced = 0; g_hand[0]->pos = hp[0]->pos = {539.7f, 1.02f, 0}; closed[0] = true; g_partHold[0] = PartHold(); for (auto& t : g_theirGrip) t = GripSaid(); StatePacket r2 = g_remote; g_remote.left = g_remote.right = {0, 0, 0, 0, 0, 0, 1}; frame(); g_remote = r2;
    check(PartnerHolding(0) && g_partHold[0].gun == 1303 && on(0) == gp[1][1], "...and stays on the foregrip, now of your gun, until it opens (120)"); g_gripGift = {}; MG = mgWas; NA.firearmType = faWas; EndHold(0, PE_GONE, NowSec()); EndHold(1, PE_GONE, NowSec());
    Drop(0); Drop(1); closed[0] = closed[1] = false; for (auto& x : g_net) x.key = nullptr; g_net.clear(); M.out.clear(); il2cpp_runtime_invoke = was; PT = ptWas; GG = ggWas; g_netPlayer = playerWas; IT.offHoldInteractable = holdIn; NA.offGrabPoint = gpWas; NA.offGpParents = parWas; g_netLevel = levelWas; g_held[0] = h0; g_held[1] = h1;
    for (int h = 0; h < 2; h++) { g_hand[h]->pos = hw[h]; g_handT[h]->pos = tw[h]; g_hand[h]->go = gw[h]; FLD(g_hand[h], 0x30, FObj*) = FLD(g_hand[h], 0x38, FObj*) = FLD(g_hand[h], 0x88, FObj*) = nullptr; g_partHold[h] = PartHold(); g_gripSaid[h] = g_theirGrip[h] = GripSaid(); g_myGrip[h] = MyGrip(); Kill(gun[h]->go); }
}
static void PartnerTest(const std::function<void(bool, const char*)>& check) {
    PartnerStub();
    enum { PM_GRIP = 1901, PM_SET, PM_TIMER };
    static bool grip = false; static int timers = 0; static decltype(il2cpp_runtime_invoke) was; was = il2cpp_runtime_invoke;
    auto ptWas = PT; Vec3 handWas = g_hand[1]->pos, htWas = g_handT[1]->pos; FObj* goWas = g_hand[1]->go; Il2CppObject* playerWas = g_netPlayer; auto heldWas0 = g_held[0], heldWas1 = g_held[1];
    static FObj* an; an = New(&kObj); FObj *hand = g_hand[1], *hp = New(&kTr); size_t holdIn = IT.offHoldInteractable; uint32_t levelWas = g_netLevel; double sinceWas = g_playerSince;
    PT.tried = PT.ok = true; PT.offHover = 0x30; PT.offAnimator = 0x38; PT.offOnGp = 0x20; PT.offNoGrab = 0x60; PT.mGrip = MI(PM_GRIP); PT.mSetGrab = MI(PM_SET); PT.mTimerSet = MI(PM_TIMER);
    IT.offHoldInteractable = O_HOLD_IN; g_netPlayer = (Il2CppObject*)g_player; hand->go = nullptr; hand->rot = {0, 0, 0, 1}; FLD(hand, 0x30, FObj*) = hp; FLD(hand, 0x38, FObj*) = an; Drop(0); Drop(1);
    il2cpp_runtime_invoke = [](const MethodInfo* m, void* self, void** a, Il2CppObject** exc) -> Il2CppObject* {
        static struct { void* k; void* mon; bool v; } box = {};
        if (m == PT.mGrip) { *exc = nullptr; box.v = grip && self == g_hand[1]; return (Il2CppObject*)&box; }
        if (m == PT.mSetGrab) { *exc = nullptr; FLD((FObj*)self, 0x20, void*) = a[0]; return nullptr; }
        if (m == PT.mTimerSet) { *exc = nullptr; timers++; return nullptr; }
        return was(m, self, a, exc);
    };
    g_havePeer = g_haveRemote = true; g_lastRecv = NowSec(); g_mySession = 6; E.peerSession = 5; g_netLevel = 7; M.out.clear();
    FObj *gun = MakeItem("Item_Pistol", {400, 1, 0}, 0), *mag = MakeItem("Item_Mag", {400, 0.9f, 0}, 0), *mine = MakeItem("Item_Pistol", {420, 1, 0}, 0);
    auto setup = [&]() {
        g_net.clear(); g_net.reserve(8);
        g_net.emplace_back(); NetItem& a = g_net.back(); a.id = 1201; a.epoch = 3; a.kind = NK_RIGHT; a.key = (Il2CppObject*)VrbOf(gun);
        g_net.emplace_back(); NetItem& b = g_net.back(); b.id = 1202; b.epoch = 3; b.kind = NK_ITEM; b.parent = 1201; b.key = (Il2CppObject*)VrbOf(mag);
        g_net.emplace_back(); NetItem& c = g_net.back(); c.id = 1203; c.epoch = 3; c.mine = c.heldLocal = true; c.key = (Il2CppObject*)VrbOf(mine);
    };
    auto claims = [&]() { int n = 0; for (auto& f : M.out) n += !f.data.empty() && f.data[0] == NM_CLAIM; return n; };
    setup(); PartnerFrame(NowSec());
    // ==== the game's own grab on the magazine of the gun they hold ====
    g_pt.opens = false; SetGrabbable(g_net[0], false); SetGrabbable(g_net[1], false);
    check(!GrabAllowed(gun) && !GrabAllowed(mag), "nothing asks for it: the friend's gun and its magazine stay shut (120)");
    g_pt.opens = true; SetGrabbable(g_net[0], false); SetGrabbable(g_net[1], false);
    check(!GrabAllowed(gun) && GrabAllowed(mag), "one part of the gun your friend holds is opened, the gun itself isn't (120)");
    PollGrabs((Il2CppObject*)g_player); Grab(0, mag, true); PollGrabs((Il2CppObject*)g_player); ReadHeld((Il2CppObject*)g_player); PartnerFrame(NowSec());
    check(!g_net[0].mine && !g_net[1].mine && !claims() && !g_held[0].storable, "your hand on their magazine takes neither it nor the gun (120)");
    check(g_pt.held == 1 && g_pt.gun == 1201 && g_partHold[0].byGame, "...the piece hears whose gun it's on (120)");
    g_net[0].kind = NK_BODY; bool stale = PartnerStale(g_net[1]); SetGrabbable(g_net[1], false); bool shut = !GrabAllowed(mag); g_net[0].kind = NK_RIGHT;
    check(stale && shut && PartnerStale(g_net[1]), "...in their holster it's shut again, back in the hand it's opened anew (120)"); SetGrabbable(g_net[1], false);
    g_net[0].kind = NK_WORLD; PollGrabs((Il2CppObject*)g_player); PartnerFrame(NowSec());
    check(g_net[1].mine && claims() && g_pt.ended == 1 && g_pt.why == PE_THEIRS, "they let go of the gun with your hand still on it: now it's yours (120)");
    Drop(0); PollGrabs((Il2CppObject*)g_player); ReadHeld((Il2CppObject*)g_player); M.out.clear(); setup(); g_pt.opens = false; for (auto& x : g_net) if (!x.mine) SetGrabbable(x, false);
    // ==== the mod's own hold ====
    FObj *spot = New(&kTr), *gp = New(&kObj); spot->pos = {400, 0.9f, 0}; g_pt.part = spot; g_pt.gp = gp; g_pt.held = g_pt.ended = 0;
    auto at = [&](Vec3 p) { hand->pos = hp->pos = p; }; auto frame = [&]() { g_lastRecv = NowSec(); PartnerFrame(NowSec()); };
    at({400, 0.95f, 0}); grip = true; frame(); check(!PartnerHolding(1), "a hand that was closed already takes hold of nothing (120)");
    grip = false; frame(); grip = true; frame();
    check(PartnerHolding(1) && g_pt.held == 1 && !g_net[0].mine && !claims() && FLD(an, 0x20, FObj*) == gp && timers > 0, "your hand closes at a part: it lies on it, takes nothing else, nothing is claimed (120)");
    at({400, 0.85f, 0}); frame(); Vec3 to = {}, from = {}; bool pull = PartnerPull(g_partHold[1], 1, &to, &from);
    check(pull && fabsf(to.y - 0.8f) < 1e-3f && fabsf(from.y - 0.9f) < 1e-3f, "...how far you pull it is known (120)");
    at({400, 0.5f, 0}); frame(); check(!PartnerHolding(1) && g_pt.why == PE_FAR && !FLD(an, 0x20, FObj*), "...pulled too far away: your hand is free again (120)");
    auto take = [&]() { at({400, 0.95f, 0}); grip = false; frame(); grip = true; frame(); return PartnerHolding(1); };
    bool had = take(); grip = false; frame(); check(had && !PartnerHolding(1) && g_pt.why == PE_OPENED, "...opened: off (120)");
    had = take(); g_net[0].kind = NK_WORLD; frame(); check(had && !PartnerHolding(1) && g_pt.why == PE_THEIRS, "...they put the gun down: off (120)"); g_net[0].kind = NK_RIGHT;
    had = take(); g_netLevel = 8; frame(); check(had && !PartnerHolding(1) && g_pt.why == PE_GONE, "...another level: off (120)"); g_netLevel = 7; frame();
    g_pt.part = nullptr; grip = false; frame();
    // ==== a request and its answer ====
    std::string req, ans;
    auto carry = [&](std::string* keep) {  // everything said goes to the other game, with its number for the gun
        std::vector<std::string> l; for (auto& f : M.out) l.push_back(f.data); M.out.clear();
        for (auto& s : l) { if (s[0] != NM_PLEASE && s[0] != NM_ANSWER) continue; uint32_t id = s[0] == NM_PLEASE ? 1203 : 1201; memcpy(&s[1], &id, 4); if (keep) *keep = s; ReadMessage(s); } };
    auto ask = [&](uint32_t v) { Wr w; w.u32(v); g_pt.answers = 0; g_pt.result = -1; g_pt.reason = 0; return PartnerAsk(99, *NetById(1201), w.s); };
    M.out.clear(); uint32_t no = ask(41); carry(&req); ans = M.out.empty() ? "" : M.out.back().data; carry(nullptr);
    check(no && g_pt.done == 1 && g_pt.answers == 1 && g_pt.result == PA_YES && g_pt.bytes == 42 && g_pt.no == no, "\"please do this to your gun\": done there once, and the answer comes back (120)");
    if (!req.empty()) ReadMessage(req);
    check(no && g_pt.done == 1 && M.out.size() == 1 && M.out.back().data == ans, "...asked twice: answered the same, not done twice (120)"); carry(nullptr); check(no && g_pt.answers == 1, "...and heard once (120)");
    g_pt.refuse = true; ask(1); carry(nullptr); carry(nullptr); check(g_pt.answers == 1 && g_pt.result == PA_NO && g_pt.reason == 17, "...it can't be done: no, and why (120)"); g_pt.refuse = false;
    NetById(1203)->heldLocal = false; ask(1); carry(nullptr); carry(nullptr); check(g_pt.result == PA_NO && g_pt.reason == PW_NOTHELD, "...they've let go of the gun: no (120)"); NetById(1203)->heldLocal = true;
    NetById(1203)->epoch++; ask(1); carry(nullptr); carry(nullptr); check(g_pt.result == PA_NO && g_pt.reason == PW_EPOCH, "...it changed hands meanwhile: no (120)"); NetById(1203)->epoch--;
    ask(5); PartnerFrame(NowSec() + 1.1); check(g_pt.answers == 1 && g_pt.result == PA_NO && g_pt.reason == PW_TIMEOUT, "...no answer for a second: no (120)");
    carry(nullptr); carry(nullptr); check(g_pt.answers == 2 && g_pt.result == PA_LATE && g_pt.bytes == 6, "...a yes that comes after all is told as a late one (120)");
    ask(5); M.out.clear(); g_netLevel = 9; frame(); check(g_pt.answers == 1 && g_pt.reason == PW_GONE && g_partnerReqs.empty(), "...another level: nothing is waited for any more (120)"); g_netLevel = 7; frame();
    ask(5); M.out.clear(); g_lastRecv = NowSec() - 60; PartnerFrame(NowSec()); bool gone = g_pt.answers == 1 && g_pt.reason == PW_GONE; check(gone && !ask(5), "...the friend is gone: the same, and nobody is asked (120)");
    g_lastRecv = NowSec(); PartnerFrame(NowSec()); check(g_partnerTrip.n > 0, "...how long the answers took is counted (120)");
    for (auto& x : g_net) if (!x.mine) SetGrabbable(x, true);
    g_net.clear(); M.out.clear(); g_partnerReqs.clear(); g_partnerDone.clear(); il2cpp_runtime_invoke = was; PT = ptWas; hand->pos = handWas; hand->go = goWas; g_handT[1]->pos = htWas; g_netPlayer = playerWas; IT.offHoldInteractable = holdIn; g_netLevel = levelWas; g_playerSince = sinceWas;
    FLD(hand, 0x30, FObj*) = nullptr; FLD(hand, 0x38, FObj*) = nullptr; g_held[0] = heldWas0; g_held[1] = heldWas1; g_pt = {}; for (FObj* o : {gun, mag, mine}) Kill(o->go);
    GripsTest(check);
}
