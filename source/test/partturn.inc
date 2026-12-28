// Part of "units": what's on the thread of the friend's gun, turned by your hand (120, src/partturn.inc)
enum { TT_SET = 2151, TT_TOTAL, TT_GRIP, TT_POSE, TT_TIMER, TT_DETACH, TT_QSET, TT_QTOTAL, TT_QSIGN, TT_LASER, TT_TIGHT, TT_DEAD };
static FClass kLineC{"LineRenderer"}; static const MethodInfo *g_laserGrab = nullptr, *g_laserTight = nullptr, *g_threadDead = nullptr;
static FClass kQdC{"QDMuzzleInteraction"};
static int beamDrops = 0;
static void PartTurnTest(const std::function<void(bool, const char*)>& check) {
    auto ptWas = PT; auto thWas = TH; auto aaWas = AA; auto aoWas = AO; auto tuWas = TU; auto acWas = AC; auto mWas = M; auto wasInvoke = il2cpp_runtime_invoke; static decltype(il2cpp_runtime_invoke) was; was = wasInvoke; Il2CppObject* playerWas = g_netPlayer; size_t holdIn = IT.offHoldInteractable;
    FObj *hand = g_hand[1], *hp = New(&kTr), *an = New(&kObj), *goWas = hand->go; Vec3 handWas = hand->pos, htWas = g_handT[1]->pos; Quat hrWas = g_handT[1]->rot; uint32_t levelWas = g_netLevel; auto held0 = g_held[0], held1 = g_held[1]; static bool grip; grip = false; static int offs; offs = 0; static bool stuckOn; stuckOn = false;
    PT.tried = PT.ok = true; PT.offHover = 0x30; PT.offAnimator = 0x38; PT.offOnGp = 0x20; PT.offNoGrab = 0x60; PT.mGrip = MI(TT_GRIP); PT.mTrigger = nullptr; PT.mSetGrab = MI(TT_POSE); PT.mTimerSet = MI(TT_TIMER);
    IT.offHoldInteractable = O_HOLD_IN; g_netPlayer = (Il2CppObject*)g_player; hand->go = nullptr; FLD(hand, 0x30, FObj*) = hp; FLD(hand, 0x38, FObj*) = an; Drop(0); Drop(1); AC = ActApi(); AC.tried = true;
    TH = {}; TH.tried = TH.ok = TH.qdOk = true; TH.att = (Il2CppObject*)&kAttC; TH.qd = (Il2CppObject*)&kQdC; TH.offTurns = AT_TURNS; TH.offIs = AT_SCREWED; TH.mSet = MI(TT_SET); TH.mQdSet = MI(TT_QSET); TH.offQdHas = 0x38; TH.offQdPart = 0x40; TH.offQdTurns = 0x7c;
    AA.tried = AA.ok = true; AA.att = (Il2CppObject*)&kAttC; AA.mount = (Il2CppObject*)&kMountC; AA.offOn = AT_ON; AA.offOnTurns = AT_TURNS; AA.offVrb = 0x20; AA.mDetach = MI(TT_DETACH); AA.mColl = nullptr;
    AO.tried = AO.ok = true; AO.offScrewed = AT_SCREWED; AO.offIndex = AT_INDEX; AO.offMounts = 0x30; AO.offFixed = 0x24; AO.offInter = AT_INTER; AO.offGps = 0x60; AO.mNearest = nullptr;
    TU = {}; TU.tried = TU.ok = TU.qdOk = true; TU.offPoint = 0x28; TU.offRot = 0x20; TU.mTotal = MI(TT_TOTAL); TU.qGp = 0x18; TU.qAxis = 0x20; TU.qAxisTr = 0x30; TU.qScale = 0x48; TU.qAtt = 0x20; TU.mQdTotal = MI(TT_QTOTAL); TU.mQdSign = MI(TT_QSIGN);
    il2cpp_runtime_invoke = [](const MethodInfo* m, void* self, void** a, Il2CppObject** exc) -> Il2CppObject* {
        static struct { void* k; void* mon; union { bool v; float f; }; } box = {}; FObj* o = (FObj*)self; *exc = nullptr; box.f = 0;
        auto cl = [](float v, float top) { return v < 0 ? 0 : v > top ? top : v; };
        if (g_laserGrab && m == g_laserGrab) { box.v = true; return (Il2CppObject*)&box; }
        if (g_laserTight && m == g_laserTight) { box.v = FLD(o, AT_SCREWED, bool) && FLD(o, AT_TURNS, float) <= 0.0005f; return (Il2CppObject*)&box; }
        if (g_threadDead && m == g_threadDead) { box.f = FLD(o, AT_TURNS, float) == 0 ? 0.2f : 0.05f; return (Il2CppObject*)&box; }
        if (m == TH.mSet) { FLD(o, AT_TURNS, float) = cl(*(float*)a[0], 5); return nullptr; }
        if (m == TH.mQdSet) { FLD(o, 0x7c, float) = cl(*(float*)a[0], 2); return nullptr; }
        if (m == TU.mTotal) { box.f = 5; return (Il2CppObject*)&box; }
        if (m == TU.mQdTotal) { box.f = -2; return (Il2CppObject*)&box; }
        if (m == TU.mQdSign) { box.f = 1; return (Il2CppObject*)&box; }
        if (m == PT.mGrip) { box.v = grip && o == g_hand[1]; return (Il2CppObject*)&box; }
        if (m == PT.mSetGrab || m == PT.mTimerSet) return nullptr;
        if (m == NA.mForceDrop) { beamDrops++; FLD(g_hand[1], O_HOLD_IN, FObj*) = nullptr; return nullptr; }
        if (m == AA.mDetach) { if (stuckOn) return nullptr; offs++; FLD(o, AT_ON, FObj*) = nullptr; for (auto* st : g_world) if (st->go == o->go) TakeOff(st); return nullptr; }
        return was(m, self, a, exc);
    };
    g_net.clear(); g_net.reserve(16); g_turned.clear(); g_turnSelf.clear(); g_turnSelfLogs = 0; g_actItems.clear(); g_partnerReqs.clear(); g_partnerDone.clear(); M.out.clear(); E.outbox.clear(); g_havePeer = g_haveRemote = true; g_lastRecv = NowSec(); g_mySession = 6; E.peerSession = 5; g_netLevel = g_actLevel = 7;
    for (auto& r : g_myTurn) r = MyTurn(); for (auto& t : g_theirPart) t = TheirPart(); for (auto& h : g_partHold) h = PartHold();
    const Vec3 at = {600, 1, 0}; const Quat gunRot = {0, 0.7071068f, 0, 0.7071068f};  // the gun points along x: the mount's own forward counts
    struct Side { FObj *gun, *can, *att, *qd, *ring; } s[2];
    for (int i = 0; i < 2; i++) {
        Side& d = s[i]; d.gun = MakeItem("Item_Pistol", {at.x, at.y, at.z + 40.f * i}, 0); d.can = MakeItem("Item_Scope", {at.x + 0.3f, at.y, at.z + 40.f * i}, 0); d.gun->go->rot = gunRot;
        FObj *m = CompOf(d.gun->go, &kMountC); if (!m) m = New(&kMountC), m->go = d.gun->go, d.gun->go->comps.push_back(m); FObj *slot = New(&kObj), *pt = New(&kObj), *g = New(&kObj);
        FLD(m, 0x20, FObj*) = VrbOf(d.gun); FLD(pt, 0x20, Quat) = {0, 0, 0, 1}; FLD(slot, 0x28, FObj*) = pt; FLD(m, 0x30, void*) = MkArray({slot});
        d.att = AttOf(d.can); if (!d.att) d.att = New(&kAttC), d.att->go = d.can->go, d.can->go->comps.push_back(d.att); g->go = d.can->go; FObj* in = InterOf(d.can); FLD(d.att, AT_INTER, FObj*) = in; FLD(in, 0x60, char*) = MkList({g});
        d.qd = New(&kQdC); FLD(d.qd, 0x20, FObj*) = d.att; d.qd->go = d.can->go; d.can->go->comps.push_back(d.qd); d.ring = New(&kCollarPart); FLD(d.qd, 0x38, bool) = true; FLD(d.qd, 0x40, FObj*) = d.ring; FObj *rg = New(&kObj), *rt = New(&kGO); rt->pos = {at.x + 0.1f, at.y, at.z + 40.f * i}; rt->rot = gunRot; rg->go = rt;
        FLD(d.ring, 0x18, FObj*) = rg; FLD(d.ring, 0x20, Vec3) = {0, 0, 1}; FLD(d.ring, 0x30, FObj*) = rt; FLD(d.ring, 0x48, float) = 1;
        JoinPart(d.att, m); FLD(d.att, AT_SCREWED, bool) = true; FLD(d.att, AT_TURNS, float) = 5;
        g_net.emplace_back(); NetItem& n = g_net.back(); n.id = 4901 + i; n.epoch = 3; n.kind = NK_RIGHT; n.mine = n.heldLocal = i; n.key = (Il2CppObject*)VrbOf(d.gun);
    }
    double said = -1e9, told = -1e9; int asked = 0; float ang = 0; bool lose = true; std::vector<PartEntry> out;
    auto L = [&](int i) { return FLD(s[i].att, AT_TURNS, float); }; auto R = [&](int i) { return FLD(s[i].ring, 0x7c, float); };
    auto frame = [&](float deg, float x) {  // your hand at `x` m along the barrel, turned by deg about it
        double now = NowSec(); g_lastRecv = now; hand->pos = hp->pos = g_handT[1]->pos = {at.x + x, at.y, at.z}; float a = deg * 0.0087266f; hand->rot = g_handT[1]->rot = {sinf(a), 0, 0, cosf(a)}; ang = deg;
        ActionsFrame(now); PartnerFrame(now); TurnFrame(now);
        if (g_myTurn[1].seq && g_myTurn[1].sentAt != said) { said = g_myTurn[1].sentAt; HandEntry e = g_myTurn[1].last; e.id = 4902; if (!lose || rand() % 100 >= 30) {
            char buf[12 + sizeof(e)]; memcpy(buf, "H3J1", 4); memcpy(buf + 4, &E.peerSession, 4); memcpy(buf + 8, &g_netLevel, 4); memcpy(buf + 12, &e, sizeof(e)); OnPartPacket(buf, sizeof(buf)); } }
        if (now - told > 0.033) { told = now; out.clear(); SendThreads(g_net[1], out, now, 0.3); for (auto& e : out) if (rand() % 100 >= 30) OnThread(g_net[0], e.nameHash, e.idx - PE_THREAD, e.lp[0], now); }  // they tell its turns, as always
        ApplyThreads(g_net[0], now, 0.008f);
        std::vector<std::string> l; for (auto& f : M.out) l.push_back(f.data); M.out.clear();
        for (auto& m : l) { if (m[0] != NM_PLEASE && m[0] != NM_ANSWER) continue; uint32_t id = m[0] == NM_PLEASE ? 4902 : 4901; asked += m[0] == NM_PLEASE; memcpy(&m[1], &id, 4); ReadMessage(m); }
        usleep(8000); };
    auto run = [&](double secs, float from, float to, float x) { double t0 = NowSec(), t; while ((t = (NowSec() - t0) / secs) < 1) frame(from + (to - from) * (float)t, x); frame(to, x); };
    auto grab = [&](float deg, float x) { grip = false; frame(deg, x); grip = true; frame(deg, x); };
    const float C = 0.3f, Q = 0.1f, F0 = 5; ThreadsOf(g_net[0]); ThreadsOf(g_net[1]);
    grab(-90, C); bool on = PartnerHolding(1) && !g_net[0].mine; run(0.4, -90, 90, C); float here = L(0); run(0.25, 90, 90, C); printf("  (half a turn: %.2f left here, %.2f in their game)\n", here, L(1));
    check(on && fabsf(here - 4.5f) < 0.02f, "your hand turns the suppressor on your friend's gun: it turns here at once, half a turn for half a turn (120)");
    check(on && fabsf(L(1) - 4.5f) < 0.02f, "...and in their game, with packets lost (120)");
    grip = false; run(0.7, 90, -90, C); check(on && fabsf(L(0) - 4.5f) < 0.02f && fabsf(L(1) - 4.5f) < 0.02f, "...let go of: it stays there, for both, and your hand turns back free (120)");
    for (int i = 0; i < 10; i++) { grab(-90, C); run(0.12, -90, 90, C); grip = false; run(0.05, 90, -90, C); } run(0.7, -90, -90, C); printf("  (on: %.3f here, %.3f in their game)\n", L(0), L(1)); check(L(0) == 0 && L(1) < 0.01f, "...ten more half turns: all the way on, for both, and no further (120)");
    { g_held[0].vrb = (Il2CppObject*)VrbOf(s[1].can); grab(90, C); run(0.4, 90, -90, C); for (int i = 0; i < 8 && PartnerHolding(1); i++) run(0.4, -90, -90, C); bool off = !PartnerHolding(1);  /* three packets lost in a row and the 0.8 s begin anew: 1.2 s were too short now and then */ grip = false; run(1.6, -90, -90, C); check(off && L(1) < 0.01f && L(0) < 0.01f, "their own hand is on it: theirs goes first, yours lets go and it's as in their game (120)"); g_held[0].vrb = nullptr; }
    float r0 = R(1); grab(-90, Q); run(0.3, -90, 90, Q); run(0.3, 90, 90, Q); check(fabsf(R(1) - r0 - 0.5f) < 0.02f && fabsf(R(0) - R(1)) < 0.02f && L(1) < 0.01f, "a quick-detach collar turns the same way, by itself (120)"); check(!g_plainAsked, "4814: ...its turning part is a plain object, never asked for its GameObject (the game crashed, 27 Dec)");
    { auto goWas = g_mCompGo; g_mCompGo = H.mCompGameObject; const int a0 = g_plainAsked; Il2CppObject* none = CallObj0(H.mCompGameObject, (Il2CppObject*)s[0].ring); const bool still = CallObj0(H.mCompGameObject, (Il2CppObject*)s[0].qd) == (Il2CppObject*)s[0].qd->go; g_mCompGo = goWas; check(!none && g_plainAsked == a0 && still, "4815: ...and if anything ever does, the engine never sees it"); } grip = false; run(0.7, 90, 90, Q);
    asked = 0; for (int i = 0; i < 9; i++) { grab(90, C); run(0.12, 90, -90, C); grip = false; run(0.05, -90, 90, C); } run(0.6, 90, 90, C); check(!asked && fabsf(L(1) - 4.5f) < 0.06f && fabsf(L(0) - L(1)) < 0.02f && AttachedAt((Il2CppObject*)s[1].att), "turned back nearly to the tip: it's still on (120)");
    { NetItem& n = g_net[1]; Wr w; Pose p = PoseRel(GoPose((Il2CppObject*)s[1].gun->go), GoPose((Il2CppObject*)s[1].can->go)); w.u32(BodyName((Il2CppObject*)VrbOf(s[1].can), n.key)), w.f(p.px), w.f(p.py), w.f(p.pz), w.u8(0); Rd r(w.s); Wr o; uint8_t why = 0; bool no = !AttachOffDo(n, r, 1, o, why); check(no && !offs && why == 17, "...it can't be pulled off its thread (120)"); }
    // --- THREADFIX_OFF
    { auto send = [&](int hd, int k, float want, int hold, int seq) { HandEntry e = {}; e.id = 4902; e.epoch = 3; e.kind = PK_TURN; e.hand = (uint8_t)hd; e.which = (uint8_t)k; e.a[0] = want; e.a[1] = (float)(hold << 8 | TurnName(g_net[1].threads[k])); e.a[2] = (float)seq; e.rot[3] = 32767;
        char b[12 + sizeof(e)]; memcpy(b, "H3J1", 4); memcpy(b + 4, &E.peerSession, 4); memcpy(b + 8, &g_netLevel, 4); memcpy(b + 12, &e, sizeof(e)); OnPartPacket(b, sizeof(b)); };
      int kc = 0, kq = 0; for (size_t k = 0; k < g_net[1].threads.size(); k++) (g_net[1].threads[k].kind ? kq : kc) = (int)k;
      const float l0 = L(1), q0 = R(1); for (int i = 1; i <= 50; i++) { send(1, kc, 3.f, 101, i); send(2, kq, 1.5f, 102, i); frame(90, C); } printf("  (two hands: %.2f and %.2f)\n", L(1), R(1));
      check(fabsf(L(1) - 3) < 0.02f && fabsf(R(1) - 1.5f) < 0.02f, "one hand on the suppressor, the other on the collar: both turn in their game (120)");
      run(0.7, 90, 90, C);
      { FObj* child = New(&kGO); FObj* go = s[1].qd->go; s[1].qd->go = child; g_held[0].vrb = (Il2CppObject*)VrbOf(s[1].can); for (int i = 1; i <= 20; i++) { send(2, kq, 0.2f, 103, i); frame(90, C); } g_held[0].vrb = nullptr; s[1].qd->go = go; }
      check(fabsf(R(1) - 1.5f) < 0.02f, "...their own hand on the suppressor's body: the collar is theirs too (120)"); run(0.7, 90, 90, C);
      { int n0 = g_turnSelfLogs; FLD(s[1].att, AT_TURNS, float) = 2.7f; run(0.8, 90, 90, C); check(g_turnSelfLogs == n0 + 1, "a shot loosens it, nobody's hand on it: one line (120)"); run(0.8, 90, 90, C); check(g_turnSelfLogs == n0 + 1, "...only one, and none for the copy that follows (120)"); }
      grab(-90, C); run(0.2, -90, 0, C); g_net[1].heldLocal = false; double hush = told; told = 1e18; g_net[0].kind = NK_WORLD; frame(20, C); run(0.3, 20, 20, C); printf("  (dropped: %.2f here, %.2f in their game)\n", L(0), L(1));
      check(!PartnerHolding(1) && fabsf(L(0) - g_net[0].threads[kc].theirs) < 0.02f, "they drop the gun while you turn: yours lets go and shows theirs at once (120)");
      told = hush; g_net[1].heldLocal = true; g_net[0].kind = NK_RIGHT; grip = false; frame(20, C); const double t0 = NowSec(); while (NowSec() - t0 < 3 && fabsf(L(0) - L(1)) >= 0.02f) frame(20, C); printf("  (the same again after %.2f s: %.3f here, %.3f in their game)\n", NowSec() - t0, L(0), L(1));
      check(fabsf(L(0) - L(1)) < 0.02f, "...and it's the same for both (120)");
      FLD(s[1].att, AT_TURNS, float) = 4.5f; run(0.7, 90, 90, C); for (double t1 = NowSec(); NowSec() - t1 < 3 && fabsf(L(0) - 4.5f) > 0.02f;) frame(90, C); (void)l0; (void)q0; }
    { asked = 0; g_held[0].vrb = nullptr; grab(90, C); stuckOn = true; run(0.4, 90, -100, C); run(0.3, -100, -110, C); bool no = asked == 1 && !offs && PartnerHolding(1); stuckOn = false; run(0.2, -110, -20, C); run(0.4, -20, -20, C); bool back = g_partHold[1].user == 0 && fabsf(L(1) - L(0)) < 0.1f && L(0) < 4.9f; printf("  (a no: asked %d, %.2f here, %.2f there)\n", asked, L(0), L(1));
      check(no && back, "past the tip but they say no: your hand turns it on, it isn't stuck (120)"); grip = false; run(0.7, -20, 90, C); FLD(s[1].att, AT_TURNS, float) = 4.5f; run(0.7, 90, 90, C); asked = 0; }
    { // --- the beam (ATTACHBEAM_OFF): the game takes the whole group by the attachment's grip, from afar
      BM.tried = true;  // or ONLY=thread looks for classes there are none of here
      const size_t gpWas = NA.offGrabPoint; NA.offGrabPoint = 0x40; const float F = 1.4f; auto beam = [&]() {
          grip = false; run(0.2, 0, 0, F); grip = true; FObj* c = FLD(VrbOf(s[0].gun), O_VRB_PARENT, FObj*); FLD(hand, O_HOLD_IN, FObj*) = c->go->comps[1]; FLD(hand, 0x40, FObj*) = ((FObj**)(*(char**)(FLD(FLD(s[0].att, AT_INTER, FObj*), 0x60, char*) + 0x10) + 0x20))[0];
          Il2CppObject* in = nullptr; Il2CppObject* v = HandPart((Il2CppObject*)hand, 1, &in); Il2CppObject* again = HandPart((Il2CppObject*)hand, 1, &in); bool none = !v && !again && !FLD(hand, O_HOLD_IN, FObj*); FLD(hand, O_HOLD_IN, FObj*) = nullptr; return none; };
      beamDrops = 0; const bool none = beam(); const float l0 = L(0); run(0.4, 0, -40, F); run(0.3, -40, -40, F); const bool turns = PartnerHolding(1) && g_partHold[1].entry == kTurnPart; printf("  (beam: %.2f before, %.2f here, %.2f there, let go of the gun %d time(s))\n", l0, L(0), L(1), beamDrops);
      check(none && beamDrops == 1 && !g_net[0].mine, "the beam on what's on their gun: your hand gets that, the gun isn't taken (120)");
      check(turns && fabsf(L(0) - l0 - 0.111f) < 0.02f && fabsf(L(1) - L(0)) < 0.02f, "...a suppressor: your hand turns it from there, off as well (120)");
      for (auto& d : s) FLD(d.att, AT_SCREWED, bool) = false;
      asked = 0; stuckOn = true; const bool none2 = beam(); run(0.1, 0, 0, F); const bool on2 = PartnerHolding(1) && g_partHold[1].entry == kAttachOffPart && !asked; run(0.1, 0, 0, F + 0.1f); run(0.2, 0, 0, F + 0.1f); check(none2 && on2 && asked == 1, "...a scope: your hand is on it and asks them to take it off (120)");
      // 0.46: a hand that has the gun itself, by whatever grip: never (BEAMGUN_OFF)
      auto bmWas = BM; BM.tried = true; BM.offLine = 0x68; BM.offOn = 0x60; BM.offHover = 0; FObj *line = New(&kLineC), *main = New(&kObj); line->go = New(&kGO); main->go = s[0].gun->go; FLD(hand, 0x68, FObj*) = line;
      auto whole = [&](bool aim) { grip = false; run(0.2, 0, 0, F); grip = true; line->go->pos = {at.x + 0.3f, 1, aim ? -0.5f : 5.f}; line->go->rot = {0, 0, 0, 1}; FLD(hand, 0x60, bool) = true; FObj* c = FLD(VrbOf(s[0].gun), O_VRB_PARENT, FObj*); FLD(hand, O_HOLD_IN, FObj*) = c->go->comps[1]; FLD(hand, 0x40, FObj*) = main;
          Il2CppObject* in = nullptr; const bool none = !HandPart((Il2CppObject*)hand, 1, &in) && !FLD(hand, O_HOLD_IN, FObj*); FLD(hand, O_HOLD_IN, FObj*) = nullptr; FLD(hand, 0x60, bool) = false; return none; };
      beamDrops = 0; const bool let = whole(false); run(0.1, 0, 0, F); check(let && beamDrops == 1 && !PartnerHolding(1) && !g_net[0].mine, "1970: your hand gets hold of their whole gun, no attachment there: it's only let go of (120)");
      const bool aimed = whole(true); run(0.1, 0, 0, F); check(aimed && PartnerHolding(1) && g_partHold[1].entry == kAttachOffPart && !g_net[0].mine, "1971: ...your beam points at the scope on it: your hand has that (120)");
      {   // your hand is a real one there: it comes off by the game's own code, into your hand; not shown a second time on their gun
          FObj* p = MakeItem("Item_Scope", {at.x + 0.1f, at.y + 0.05f, at.z}, 0); TestMyPuppet(1, 4901); run(0.05, 0, 0, F); const bool seen = g_offSeen[1].go != 0, was = s[0].can->go->active; auto heldWas = g_held[1]; grip = false; TestMyPuppet(1, 0); run(0.05, 0, 0, F); const bool still = s[0].can->go->active;
          g_net.emplace_back(); NetItem& n = g_net.back(); n.id = 4903; n.mine = true; n.init = true; n.key = (Il2CppObject*)VrbOf(p); n.cur = GoPose(KeyGo(n.key)); g_held[1].vrb = n.key; run(0.05, 0, 0, F); check(seen && was && still && !s[0].can->go->active, "1978: a scope that comes off by your real hand there: in your hand, and not on their gun any more (120)");
          s[0].can->go->active = true; g_net.pop_back(); g_held[1] = heldWas; Kill(p->go);
          FObj* sgp = ((FObj**)(*(char**)(FLD(FLD(s[1].att, AT_INTER, FObj*), 0x60, char*) + 0x10) + 0x20))[0]; auto ask = [&]() { NetItem& g = g_net[1]; Wr w; Pose q = PoseRel(GoPose((Il2CppObject*)s[1].gun->go), GoPose((Il2CppObject*)s[1].can->go)); w.u32(BodyName((Il2CppObject*)VrbOf(s[1].can), g.key)), w.f(q.px), w.f(q.py), w.f(q.pz), w.u8(0); Rd r(w.s); Wr o; uint8_t why = 0; AttachOffDo(g, r, 1, o, why); return (int)why; };
          const int free = ask(); TestPuppet(1, sgp); const int no = ask(); const bool turns = PuppetTurns(g_net[1], (Il2CppObject*)s[1].att, 0, nullptr); TestPuppet(1, nullptr); check(free == 19 && no == 18 && turns && !PuppetTurns(g_net[1], (Il2CppObject*)s[1].att, 0, nullptr), "1979: their real hand on your scope: it isn't taken off, or turned, the other way as well (120)"); }
      {   // 3829: TURNLAST_OFF
          Il2CppObject* selfOf = nullptr; NetItem& g = g_net[1]; auto& th = ThreadsOf(g); size_t k = 0; while (k < th.size() && il2cpp_gchandle_get_target(th[k].h) != (Il2CppObject*)s[1].att) k++; FObj* sgp = ((FObj**)(*(char**)(FLD(FLD(s[1].att, AT_INTER, FObj*), 0x60, char*) + 0x10) + 0x20))[0]; bool heldWas = g.heldLocal; g.heldLocal = true; g_turned.clear();
          const bool screwWas = FLD(s[1].att, AT_SCREWED, bool); FLD(s[1].att, AT_SCREWED, bool) = true; auto grabWas = AO.mLaserGrab; AO.mLaserGrab = nullptr;
          float* left = k < th.size() ? TurnsOf(th[k], &selfOf) : nullptr; const float was = left ? *left : 0; if (left) *left = 1.36f; HandEntry e = {}; e.hand = 1; e.which = (uint8_t)k; e.a[0] = 1.19f; e.a[1] = k < th.size() ? (float)(7 << 8 | TurnName(th[k])) : 0; e.a[2] = 3; TestPuppet(1, sgp);
          const bool on = TurnHand(g, e, NowSec()) != nullptr; e.a[2] = 4; e.flags = PF_END; TurnHand(g, e, NowSec()); const auto it = g_turned.find((uint64_t)g.id << 8 | (TurnFix() && k < th.size() ? TurnName(th[k]) : 0)); const float want = it == g_turned.end() ? -1 : it->second.want; TestPuppet(1, nullptr);
          printf("  (thread %d, by their real hand %d, asked at the end %.2f)\n", (int)k, on, want); check(left && !on && fabsf(want - 1.19f) < 1e-4f, "3829: their real hand turns your suppressor, and how far it got for them when they let go counts (120)"); if (left) *left = was; FLD(s[1].att, AT_SCREWED, bool) = screwWas; AO.mLaserGrab = grabWas; g_turned.clear(); g.heldLocal = heldWas; }
      grip = false; run(0.1, 0, 0, F);
      BM = bmWas; FLD(hand, 0x68, FObj*) = nullptr; g_laserGrab = MI(TT_LASER); AO.mLaserGrab = g_laserGrab; check(AttachNoGrip(g_net[0], (Il2CppObject*)VrbOf(s[0].can)) && !AttachNoGrip(g_net[0], g_net[0].key), "1972: a scope's own grip is none to hold the gun by (120)"); AO.mLaserGrab = nullptr; g_laserGrab = nullptr;
      {   // yours at a rail of their gun: there it's shown on the gun (ATTACHRAIL_OFF)
          FObj *p = MakeItem("Item_Scope", {at.x + 0.1f, at.y + 0.05f, at.z}, 0), *q = MakeItem("Item_Scope", {at.x, at.y + 0.4f, at.z + 40.3f}, 0); p->go->rot = gunRot; const double skewWas = g_skew;
          for (int i = 0; i < 2; i++) { g_net.emplace_back(); NetItem& n = g_net.back(); n.id = 4903 + i; n.epoch = 1; n.mine = !i; n.kind = n.curKind = i ? NK_RIGHT : 0; n.init = true; n.key = (Il2CppObject*)VrbOf(i ? q : p); n.cur = GoPose(KeyGo(n.key)); }
          AtMount m; m.part = 4903, m.gun = 4901; const Vec3 gunWas = s[1].gun->go->pos; float off = 0;
          for (int k = 0; k < 60; k++) { g_skew += 0.011; const double now = NowSec(); p->go->pos.x = at.x + 0.1f + 0.0005f * k; const double before = g_railSaid[1].sent; RailSay(1, m, now); s[1].gun->go->pos.y = gunWas.y + 0.01f * k;
              if (g_railSaid[1].sent != before) { HandEntry e = g_railSaid[1].last; e.id = 4902; e.a[1] = 4904; char buf[12 + sizeof(e)]; memcpy(buf, "H3J1", 4); memcpy(buf + 4, &E.peerSession, 4); memcpy(buf + 8, &g_netLevel, 4); memcpy(buf + 12, &e, sizeof(e)); OnPartPacket(buf, sizeof(buf)); }
              RailShow(now); const Pose a = PoseRel(GoPose((Il2CppObject*)s[0].gun->go), GoPose((Il2CppObject*)p->go)), b = PoseRel(GoPose((Il2CppObject*)s[1].gun->go), GoPose((Il2CppObject*)q->go)); if (k > 30) off = fmaxf(off, sqrtf(Dist2({a.px, a.py, a.pz}, {b.px, b.py, b.pz}))); }
          check(off < 0.005f, "1980: your scope at the rail of their gun slides along it in their game too, also while they swing it (120)");
          s[1].gun->go->pos = gunWas; g_net.pop_back(); g_net.pop_back(); Kill(p->go); Kill(q->go); for (int h = 0; h < 2; h++) g_railSaid[h] = RailSaid(), g_railSeen[h] = RailSeen(); g_skew = skewWas; }
      stuckOn = false; for (auto& d : s) FLD(d.att, AT_SCREWED, bool) = true;
      grip = false; run(0.7, 90, 90, C); FLD(s[1].att, AT_TURNS, float) = 4.5f; run(0.7, 90, 90, C); asked = 0; NA.offGrabPoint = gpWas; }
    {   // --- 0.48: on all the way it's locked (THREADTIGHT_OFF)
        g_laserTight = MI(TT_TIGHT); g_threadDead = MI(TT_DEAD); AO.mLaserGrab = g_laserTight; TU.mDead = g_threadDead; g_held[0].vrb = nullptr;
        auto both = [&](float v) { grip = false; run(1.0, 0, 0, F0);  /* their game goes on for 0.6 s after the last word of a hand */ FLD(s[1].att, AT_TURNS, float) = v; for (int i = 0; i < 6 && (!i || fabsf(L(0) - L(1)) > 0.002f); i++) run(0.7, 0, 0, F0);  /* several packets in a row may be lost */ };
        both(0.4f); grab(-90, C); const bool on = PartnerHolding(1); run(0.4, -90, 90, C); run(0.1, 90, 90, C); const float t0 = L(0), t1 = L(1); run(0.2, 90, 60, C); const float play = L(0); run(0.4, 60, -60, C); const float loose = L(0); run(0.2, -60, -60, C); printf("  (tight: %.3f and %.3f; back 30 degrees: %.3f, 150: %.3f, theirs %.3f)\n", t0, t1, play, loose, L(1));
        check(on && t0 == 0 && t1 < 0.004f && play == 0 && loose > 0.15f && loose < 0.4f && fabsf(L(1) - loose) < 0.02f, "4801: screwed on all the way it holds a little, as on your own gun, then it turns off again in the same hold (120)");
        both(0); grab(90, C); const bool held = PartnerHolding(1); run(0.4, 90, -90, C); check(!held && L(0) == 0 && L(1) == 0 && AttachNoGrip(g_net[0], (Il2CppObject*)VrbOf(s[0].can)), "4802: on all the way: a new hand gets no hold of it, and it's no grip of the gun (120)");
        both(0.06f); { check(!AttachNoGrip(g_net[1], (Il2CppObject*)VrbOf(s[1].can)), "4803: a bit loose: it can be taken (120)"); }
        both(1); double hush = told; told = 1e18; FLD(s[1].att, AT_TURNS, float) = 0; ThreadOn(g_net[0], (Il2CppObject*)s[0].att)->theirs = 0; grab(90, C); const bool no = !PartnerHolding(1); run(0.4, 90, -90, C); told = hush; run(0.6, -90, -90, C); check(no && L(1) == 0 && L(0) == 0, "4804: still loose in your picture, locked with them: your hand is off it and it's shown as theirs (120)");
        {   HandEntry e = {}; e.id = 4902; e.epoch = 3; e.kind = PK_TURN; e.hand = 2; size_t kc = 0; ThreadOn(g_net[1], (Il2CppObject*)s[1].att, &kc); e.which = (uint8_t)kc; e.a[0] = 0.5f; e.a[1] = (float)(111 << 8 | TurnName(g_net[1].threads[kc])); e.rot[3] = 32767; auto put = [&](uint8_t fl) { for (int i = 0; i < 40; i++) { e.a[2] += 1; e.flags = fl; TurnHand(g_net[1], e, NowSec()); frame(0, F0); } return L(1); };
            const float hand0 = put(0), beam0 = put(PF_BEAM); check(hand0 == 0 && fabsf(beam0 - 0.5f) < 0.02f, "4805: their game doesn't let a hand turn it either, only one with the beam (120)"); }
        both(0.3f); grab(-45, C); run(0.3, -45, 45, C); const float near = L(0); grip = false; run(0.6, 45, 45, C); printf("  (left at %.3f: %.3f and %.3f)\n", near, L(0), L(1)); check(near > 0.01f && near < 0.08f && L(0) == 0 && L(1) == 0, "4806: left a hair before the end: it's on all the way for both (120)");
        {   FObj* sgp = ((FObj**)(*(char**)(FLD(FLD(s[1].att, AT_INTER, FObj*), 0x60, char*) + 0x10) + 0x20))[0]; both(0.05f); auto idWas = g_net[1].id; TestPuppet(1, sgp); g_pupTurned[(uint64_t)idWas << 32 | ThreadOn(g_net[1], (Il2CppObject*)s[1].att)->hash] = true; TestPuppet(1, nullptr); frame(0, F0); check(L(1) == 0, "4807: ...and when it was a real hand of theirs on your gun (120)"); }
        AO.mLaserGrab = nullptr; TU.mDead = nullptr; g_laserTight = g_threadDead = nullptr; both(4.5f); asked = 0; }
    grab(90, C); run(0.4, 90, -90, C); run(0.6, -90, -120, C); run(0.4, -120, -120, C); check(asked == 1 && offs == 1 && !AttachedAt((Il2CppObject*)s[1].att), "...past the tip: it comes off in their game, asked once (120)");
    check(asked == 1 && !PartnerHolding(1) && !g_net[0].mine, "...your hand is free for it, the gun is theirs (120)");
    grip = false; frame(0, 5);
    g_net.clear(); g_turned.clear(); g_actItems.clear(); g_partnerReqs.clear(); g_partnerDone.clear(); g_attachSoft.clear(); E.outbox.clear(); for (auto& t : g_theirPart) t = TheirPart(); for (auto& r : g_myTurn) r = MyTurn();
    il2cpp_runtime_invoke = wasInvoke; PT = ptWas; TH = thWas; AA = aaWas; AO = aoWas; TU = tuWas; AC = acWas; M = mWas; g_netPlayer = playerWas; IT.offHoldInteractable = holdIn; g_netLevel = levelWas; hand->go = goWas; hand->pos = handWas; hand->rot = {0, 0, 0, 1}; g_handT[1]->pos = htWas; g_handT[1]->rot = hrWas; g_held[0] = held0; g_held[1] = held1;
    FLD(hand, 0x30, FObj*) = nullptr; FLD(hand, 0x38, FObj*) = nullptr; for (auto& d : s) Kill(d.gun->go), Kill(d.can->go);
}
