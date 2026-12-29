// Part of "units": the cylinder of the friend's revolver, swung open and shut by your hand (120, src/partmore.inc)
static FClass kRevC{"Revolver"}, kRevInputC{"Input"};
enum { MC_HELD = 2201, MC_GRIP, MC_POSE, MC_TIMER, MC_PARENT, MC_BUTTON, MC_BLEND, MC_ROD };
static float g_rod = -1;
static float g_revBlend = -1;
enum { MR_CYL = 0x20, MR_HAMMER = 0x28, MK_TYPE = 0x18, MK_TR = 0x20, MK_CRANE = 0x28, MK_AXIS = 0x30, MK_ROT = 0x3c, MK_OPEN = 0x40, MK_GP = 0x48, MK_POS = 0x50, MK_VEL = 0x54, MK_STOP = 0x58, MK_STOPAT = 0x5c, MK_FREE = 0x60, MK_LATCH = 0x64, MK_LATCHAT = 0x68 };
static void PartMoreTest(const std::function<void(bool, const char*)>& check) {
    auto ptWas = PT; auto cyWas = CY; auto acWas = AC; auto mWas = M; auto wasInvoke = il2cpp_runtime_invoke; static decltype(il2cpp_runtime_invoke) was; was = wasInvoke; auto parentWas = H.mGetParent; Il2CppObject* playerWas = g_netPlayer; size_t holdIn = IT.offHoldInteractable;
    FObj *hand = g_hand[1], *hp = New(&kTr), *an = New(&kObj), *goWas = hand->go; Vec3 handWas = hand->pos, htWas = g_handT[1]->pos; uint32_t levelWas = g_netLevel; auto held0 = g_held[0], held1 = g_held[1]; static bool grip, theirs; static FObj* his; grip = theirs = false; static bool button; button = false;
    PT.tried = PT.ok = true; PT.offHover = 0x30; PT.offAnimator = 0x38; PT.offOnGp = 0x20; PT.offNoGrab = 0x60; PT.mGrip = MI(MC_GRIP); PT.mTrigger = nullptr; PT.mSetGrab = MI(MC_POSE); PT.mTimerSet = MI(MC_TIMER);
    IT.offHoldInteractable = O_HOLD_IN; g_netPlayer = (Il2CppObject*)g_player; hand->go = nullptr; hand->rot = g_handT[1]->rot = {0, 0, 0, 1}; FLD(hand, 0x30, FObj*) = hp; FLD(hand, 0x38, FObj*) = an; Drop(0); Drop(1); AC = ActApi(); AC.tried = true;
    CYR.tried = true; CY.tried = CY.ok = true; CY.gunType = (Il2CppObject*)&kRevC; CY.gCyl = MR_CYL; CY.hammer = MR_HAMMER; CY.type = MK_TYPE; CY.tr = MK_TR; CY.crane = MK_CRANE; CY.axis = MK_AXIS; CY.rot = MK_ROT; CY.open = MK_OPEN; CY.gp = MK_GP; CY.pos = MK_POS; CY.vel = MK_VEL; CY.latchStop = MK_STOP; CY.latchStopAt = MK_STOPAT; CY.unlocked = MK_FREE; CY.latch = MK_LATCH; CY.latchAt = MK_LATCHAT; CY.mHeld = MI(MC_HELD); CY.mButton = MI(MC_BUTTON); CY.input = (Il2CppObject*)&kRevInputC; CY.xr = 0x40; FLD(hand, 0x40, int) = 1;
    H.mGetParent = MI(+[](Il2CppObject* t, const MethodInfo*) { return (Il2CppObject*)((FObj*)t)->go; });  // a crane's: the gun
    il2cpp_runtime_invoke = [](const MethodInfo* m, void* self, void** a, Il2CppObject** exc) -> Il2CppObject* {
        static struct { void* k; void* mon; bool v; } box = {}; FObj* o = (FObj*)self; *exc = nullptr;
        if (m == CY.mHeld) { box.v = theirs && o == his; return (Il2CppObject*)&box; }
        if (m == CY.mButton) { box.v = button && *(int*)a[0] == 1 && *(int*)a[1] == 1; return (Il2CppObject*)&box; }
        if (m == PT.mGrip) { box.v = grip && o == g_hand[1]; return (Il2CppObject*)&box; }
        if (m == PT.mSetGrab || m == PT.mTimerSet) return nullptr;
        if (CYR.mSet && m == CYR.mSet) return g_rod = *(float*)a[0], nullptr;
        if (CY.mBlend && m == CY.mBlend) return g_revBlend = *(float*)a[1], nullptr;
        return was(m, self, a, exc);
    };
    g_net.clear(); g_net.reserve(16); g_swings.clear(); g_actItems.clear(); g_partnerReqs.clear(); g_partnerDone.clear(); M.out.clear(); E.outbox.clear(); g_havePeer = g_haveRemote = true; g_lastRecv = NowSec(); g_mySession = 6; E.peerSession = 5; g_netLevel = g_actLevel = 7;
    for (auto& h : g_partHold) h = PartHold(); for (auto& c : g_myCyl) c = MyCyl();
    struct Side { FObj *gun, *cyl; } s[2]; const Vec3 at = {700, 1, 0};
    for (int i = 0; i < 2; i++) {  // theirs lies turned a quarter: the way of your hand counts as the gun sees it
        const Vec3 p = {at.x, at.y, at.z + 40.f * i}; const Quat q = i ? Quat{0, 0.7071068f, 0, 0.7071068f} : Quat{0, 0, 0, 1};
        FObj *st = MakeItem("Item_Rev", p, 0), *r = New(&kRevC), *c = New(&kObj), *t = New(&kGO), *cr = New(&kGO), *gp = New(&kObj); st->go->rot = q; r->go = st->go; st->go->comps.push_back(r);
        t->pos = {p.x, p.y + 0.02f, p.z}; t->rot = q; cr->pos = p; cr->rot = q; cr->go = st->go; gp->go = cr; FLD(r, MR_CYL, FObj*) = c;
        FLD(c, MK_TR, FObj*) = t; FLD(c, MK_CRANE, FObj*) = cr; FLD(c, MK_AXIS, Vec3) = {0, 0, 1}; FLD(c, MK_ROT, float) = 90; FLD(c, MK_OPEN, float) = 0.8f; FLD(c, MK_GP, FObj*) = gp; FLD(c, MK_STOP, bool) = true; FLD(c, MK_STOPAT, float) = 0.1f; FLD(c, MK_LATCHAT, float) = 0.5f; if (i) his = gp;
        s[i] = {st, c}; g_net.emplace_back(); NetItem& n = g_net.back(); n.id = 5001 + i; n.epoch = 3; n.kind = NK_RIGHT; n.mine = n.heldLocal = i; n.key = (Il2CppObject*)VrbOf(st);
    }
    FObj* c2 = s[1].cyl; float& pos = FLD(c2, MK_POS, float); bool sticks = false, latch = false; int asked = 0, back = 0; float was0 = 0;
    auto frame = [&](Vec3 d) {
        double now = NowSec(); g_lastRecv = now; hand->pos = hp->pos = g_handT[1]->pos = {at.x + d.x, at.y + 0.02f + d.y, at.z + d.z};
        PartnerFrame(now); PartMoreFrame(now);
        std::vector<std::string> l; for (auto& f : M.out) l.push_back(f.data); M.out.clear();
        for (auto& m : l) { if (m[0] != NM_PLEASE && m[0] != NM_ANSWER) continue; uint32_t id = m[0] == NM_PLEASE ? 5002 : 5001; asked += m[0] == NM_PLEASE; memcpy(&m[1], &id, 4); ReadMessage(m); }
        FLD(c2, MK_LATCH, float) = latch; bool open = FLD(c2, MK_FREE, bool) = pos > 0.01f || latch;
        if (!open) pos = 0;                                        // the game's: locked, pulled shut
        else if (sticks && pos < 0.8f) pos = 0.8f;                 // a round sticks out
        back += pos < was0; was0 = pos; usleep(8000); };
    auto run = [&](double secs, Vec3 a, Vec3 b) { double t0 = NowSec(), t; while ((t = (NowSec() - t0) / secs) < 1) frame(VAdd(a, VAdd(b, a, -1.f), (float)t)); frame(b); };
    auto grab = [&](Vec3 d) { grip = false; frame(d); grip = true; frame(d); };
    const Vec3 O = {}, L = {-0.05f, 0, 0}, F = {0, 0, 0.05f};
    grab(O); bool on = PartnerHolding(1); run(0.3, O, L); run(0.7, L, L); check(on && PartnerHolding(1) && pos == 0 && asked >= 3, "you pull at the cylinder of your friend's revolver, its latch isn't pushed: it stays shut, and goes on being asked for (120)");
    latch = true; run(0.05, L, L); latch = false; run(0.5, L, L); check(on && pos == 1, "...they push the latch, only for a moment, while you still pull: it opens (120)"); run(0.3, L, O); run(0.4, O, O); check(on && pos == 0, "...pushing it shut needs no latch (120)"); grip = false; frame(O);
    grab(O); run(0.2, O, L); run(0.2, L, L); grip = false; run(0.6, L, L); latch = true; run(0.4, L, L); check(on && pos == 0 && g_swings.empty(), "...you let go before they push it: it stays shut (120)");
    asked = back = 0; frame(O); grab(O); run(0.3, O, L); run(0.4, L, L); printf("  (cylinder: hold %d, asked %d, at %.2f)\n", on, asked, pos);
    check(on && pos == 1, "you take hold of the cylinder of your friend's revolver and pull it out: it opens in their game (120)");
    check(on && !g_net[0].mine && !FLD(s[0].cyl, MK_POS, float), "...the revolver stays theirs, and only their game swings it (120)");
    check(on && !back, "...in one go (120)");
    run(0.3, L, O); run(0.4, O, O); check(on && pos == 0, "...push it back: it's shut (120)"); grip = false; frame(O);
    { grab(O); run(0.3, O, F); run(0.3, F, F); grip = false; frame(O); check(on && pos == 0, "pulled along the barrel: it doesn't open (120)"); }
    { latch = true; grab(O); run(0.3, O, L); run(0.3, L, L); latch = false; run(0.1, L, L); bool open = pos == 1; button = true; run(0.05, L, L); button = false; run(0.6, L, L); check(open && pos == 0 && PartnerHolding(1), "their cylinder is open, your hand on it: the game's button for it shuts it, your hand stays where it is (120)"); grip = false; frame(O);
      latch = true; grab(O); run(0.3, O, L); run(0.3, L, L); latch = false; grip = false; frame(L); button = true; run(0.2, L, L); check(pos == 1, "...the button without your hand on it does nothing (120)"); grab(L); run(0.4, L, L); check(open && pos == 0, "...your hand closes on it with the button down: shut (120)"); button = grip = false; run(0.1, O, O); latch = true; }
    // 0.48: your hand has the pose of the cylinder as it's seen, not always the shut one's (CYLPOSE_OFF)
    { CY.start = 0x70; CY.mBlend = MI(MC_BLEND); CY.origLate = [](Il2CppObject*, const MethodInfo*) { g_revBlend = 1; }; FObj *c1 = s[0].cyl, *cr = FLD(c1, MK_CRANE, FObj*), *gun = CompOf(s[0].gun->go, &kRevC); FLD(c1, 0x70, Quat) = LocalRot((Il2CppObject*)cr); const Quat wasQ = cr->rot;
      auto late = [&]() { g_revBlend = -1; if (getenv("CYLPOSE_OFF")) CY.origLate((Il2CppObject*)gun, nullptr); else hk_RevolverLate((Il2CppObject*)gun, nullptr); return g_revBlend; };
      grip = false; frame(O); const float none = late(); grab(O); const float shut = late(); auto turn = [&](float deg) { const float a = deg * 0.0087266f; cr->rot = QMul(wasQ, {0, 0, sinf(a), cosf(a)}); }; turn(90); const float open = late(); turn(45); const float half = late(); cr->rot = wasQ; grip = false; frame(O);
      printf("  (the shut one's pose: %.2f no hand, %.2f shut, %.2f half, %.2f open)\n", none, shut, half, open);
      check(none == 1 && shut > 0.99f && open < 0.01f && fabsf(half - 0.5f) < 0.02f, "your hand on their revolver's cylinder goes out to the side with it (120, 4830)"); }
    { // 5422: your finger on the ejector of their revolver: seen at once, and the rod with it (CYLPRESS_OFF)
      const auto cpWas = CYR; const auto mgWas = MG; CYR = {}; CYR.tried = CYR.ok = true; CYR.arr[0] = 0x100; CYR.arr[1] = 0x108; CYR.tr[0] = 0x110; CYR.tr[1] = 0x118; CYR.gp = 0x10; CYR.keys = 0x20; CYR.all = 0x28; CYR.grips = 0x29; CYR.lock = 0x2a; CYR.pressId = 0x30; CYR.pressTime = 0x38; CYR.reach = 0x3c; CYR.reachId = 0x40; CYR.reachR = 0x48; CYR.reachL = 0x4c; CYR.mid = 0x50; CYR.midId = 0x58; CYR.midAt = 0x60; CYR.mSet = MI(MC_ROD);
      MG.tried = true; MG.inputType = (Il2CppObject*)&kRevInputC; MG.mButton = CY.mButton; FObj* input = New(&kRevInputC); MG.input = il2cpp_gchandle_new((Il2CppObject*)input, false); (void)0;
      FObj *c1 = s[0].cyl, *gun = CompOf(s[0].gun->go, &kRevC), *o = New(&kObj), *id = New(&kObj), *rod = New(&kObj), *keys = (FObj*)MkArray({nullptr}); ((int*)((char*)keys + 0x20))[0] = 1;
      FLD(c1, 0x100, FObj*) = (FObj*)MkArray({o}); FLD(c1, 0x110, FObj*) = (FObj*)MkArray({rod}); FLD(o, 0x20, FObj*) = keys; FLD(o, 0x2a, bool) = true; FLD(o, 0x30, FObj*) = id; FLD(o, 0x38, float) = 0.05f;
      grip = false; frame(O); grab(O); FObj* at1 = (FObj*)il2cpp_gchandle_get_target(g_partHold[1].gp); FLD(o, 0x10, FObj*) = at1; g_rod = -1;
      auto look = [&](bool b, double secs) { button = b; const double t0 = NowSec(); float v = 0; do { g_revBlend = -1; CylPress((Il2CppObject*)gun, (Il2CppObject*)c1); v = g_revBlend; usleep(4000); } while (NowSec() - t0 < secs); return v; };
      const float held = look(true, 0.1), up = look(false, 0.03), down = look(true, 0.12), rodIn = g_rod, off = look(false, 0.12), rodOut = g_rod; const int hand1 = CylHandAt((Il2CppObject*)gun, (Il2CppObject*)at1);
      printf("  (the ejector, hand %d: the button was down already %.2f, up %.2f, pressed %.2f with the rod at %.2f, let go %.2f, rod %.2f)\n", hand1, held, up, down, rodIn, off, rodOut);
      check(at1 && hand1 == 1 && held == 0 && up == 0 && down == 1 && rodIn == 1 && off == 0 && rodOut == 0, "5422: you press the ejector of your friend's revolver: your finger and the rod go down in your own game, and up again (120)");
      button = false; grip = false; frame(O); FreeHandle(MG.input); MG = mgWas; CYR = cpWas; g_cylFinger[0] = g_cylFinger[1] = CylFinger(); }
    { theirs = true; grab(O); run(0.3, O, L); run(0.3, L, L); check(on && pos == 0, "their own hand is on it: yours can't swing it (120)"); theirs = false; run(0.3, L, L); check(on && pos == 0, "...nor afterwards by itself (120)"); grip = false; frame(O); }
    { FLD(CompOf(s[1].gun->go, &kRevC), MR_HAMMER, float) = 1; grab(O); run(0.3, O, L); run(0.3, L, L); check(on && pos == 0, "the hammer is cocked and holds the latch: it stays shut, as for them (120)"); FLD(CompOf(s[1].gun->go, &kRevC), MR_HAMMER, float) = 0; grip = false; frame(O); }
    { grab(O); run(0.2, O, L); run(0.4, L, L); bool open = pos == 1; sticks = true; run(0.2, L, O); run(1.4, O, O); check(open && pos >= 0.8f && g_swings.empty(), "a round sticks out: it doesn't shut over it, and isn't pushed at for ever (120)"); sticks = false; grip = false; run(0.2, O, O); check(open && pos >= 0.8f, "...nor by itself later (120)");
      grab(L); run(0.2, L, O); run(0.4, O, O); check(open && pos == 0, "...the round is gone: it shuts (120)"); grip = false; frame(O); }
    { FLD(c2, MK_TYPE, int) = 1; FLD(s[0].cyl, MK_TYPE, int) = 1; asked = 0; grab(O); check(on && !PartnerHolding(1) && !asked, "a revolver without a crane has nothing to take hold of there (120)"); }
    grip = false; frame({0, 0, 5});
    { // ---- 1204: the safety (SAFETYHAND_OFF): a selector with three places on the self-loader's thumb switch; then a bolt action's
      auto sfWas = SF; static FClass kLever{"FCGLeverSelectorInteraction"}, kThumb{"FCGSelectorInteraction"}, kBoltG{"BoltActionFirearm"}; static FObj* sel[2]; static int nexts; static bool wont; wont = false; nexts = 0; CY.ok = false; static decltype(il2cpp_runtime_invoke) before; before = il2cpp_runtime_invoke;
      SF = {}; SF.tried = SF.ok = true; SF.thumb = (Il2CppObject*)&kThumb; SF.tGun = 0x20; SF.tIndex = 0x28; SF.gFcg = 0x20; SF.fSet = 0x20; SF.setAll = 0x20; SF.trs = 0x20; SF.places = 0x28; SF.target = 0x34; SF.last = 0x3c; SF.tr = 0x20; SF.mNext = MI(2207);
      il2cpp_runtime_invoke = [](const MethodInfo* m, void* self, void** a, Il2CppObject** exc) -> Il2CppObject* {
          static struct { void* k; void* mon; bool v; } box = {}; if (m != SF.mNext) return before(m, self, a, exc);
          *exc = nullptr; box.v = !wont && self == sel[1]; if (box.v) { nexts++; float& t = FLD((FObj*)self, 0x34, float); t = t >= 2 ? 0 : t + 1; } return (Il2CppObject*)&box; };
      FObj* bolt[2]; FObj* lever[2];
      for (int i = 0; i < 2; i++) { FObj *go = s[i].gun->go, *th = New(&kThumb), *g = New(&kObj), *f = New(&kObj), *set = New(&kObj), *l = New(&kObj), *t = New(&kGO), *no = New(&kObj); sel[i] = New(&kObj); th->go = go; go->comps.push_back(th); t->pos = VAdd(go->pos, {0, 0.05f, -0.1f}); lever[i] = t;
          FLD(th, 0x20, FObj*) = g; FLD(g, 0x20, FObj*) = f; FLD(f, 0x20, FObj*) = set; FLD(set, 0x20, void*) = MkArray({sel[i]}); FLD(l, 0x20, FObj*) = t; FLD(sel[i], 0x20, void*) = MkArray({l}); FLD(sel[i], 0x28, void*) = MkArray({no, no, no}); }
      const Vec3 Q = {0.02f, 0.03f, -0.1f}, P = {0, 0.03f, 0.05f}; auto press = [&](Vec3 d) { grip = false; run(0.1, d, d); grip = true; frame(d); run(0.2, d, d); }; asked = 0; float& t1 = FLD(sel[1], 0x34, float);
      press(Q); const bool one = PartnerHolding(1) && t1 == 1 && asked == 1; press(Q); const float two = t1; press(Q); printf("  (safety: %d, then %.0f, then %.0f, asked %d)\n", one, two, t1, asked);
      check(one && two == 2 && t1 == 0 && nexts == 3 && !g_net[0].mine && !FLD(sel[0], 0x34, float), "your hand closes on the safety of your friend's gun: it goes one on in their game, each time (120, 1204)");
      wont = true; asked = 0; press(Q); check(asked == 1 && t1 == 0, "...their gun won't be made safe now: it stays, asked once (120, 1205)"); wont = false; asked = 0; press(P); check(!asked, "...a hand elsewhere on the gun doesn't move it (120, 1206)");
      asked = 0; t1 = 0; press({Q.x, Q.y - 0.06f, Q.z}); check(!asked && t1 == 0, "5410: ...nor one that takes the grip 6 cm below it (120)"); asked = 0; press({Q.x, Q.y - 0.02f, Q.z}); check(asked == 1 && t1 == 1, "5411: ...a hand 2 cm from it does (120)"); t1 = 0;
      {   // 3251, 3252: SAFETYNOW_OFF
          static auto inner = il2cpp_runtime_invoke; inner = il2cpp_runtime_invoke; SF.mPeek = MI(2208); g_myLead[0] = g_myLead[1] = MyLead(); t1 = 0; wont = false;
          il2cpp_runtime_invoke = [](const MethodInfo* m, void* self, void** a, Il2CppObject** exc) -> Il2CppObject* { static struct { void* k; void* mon; float v; } f = {}; if (m != SF.mPeek) return inner(m, self, a, exc); *exc = nullptr; const float v = *(float*)a[0]; f.v = v >= 2 ? 0 : v + 1; return (Il2CppObject*)&f; };
          grip = false; run(0.1, Q, Q); grip = true; frame(Q); const bool begun = g_thumbStep[1].gun == g_net[0].id && g_myLead[1].gun == g_net[0].id; run(0.15, Q, Q); const float shown = g_myLead[1].v; const bool led = g_myLead[1].gun == g_net[0].id && !g_myLead[1].gave;
          SafetyBack(g_net[0].id); printf("  (the safety: begun %d, shown at %.2f, led %d, after a no gives way %d)\n", begun, shown, led, g_myLead[1].gave);
          check(begun && led && shown == 1, "3251: your hand closes on the thumb safety of their gun: it's shown on its way at once, not when their game has answered"); check(g_myLead[1].gave, "3252: ...their game says no: it goes back");
          { // 6022-6025: a friend's bolt and slide click under your hand at once (partsound.inc, PARTSOUND_OFF)
              static std::vector<int> plays, buzz; static decltype(il2cpp_runtime_invoke) inv; inv = il2cpp_runtime_invoke; plays.clear(), buzz.clear(); const auto psW = PS; const auto boW = BO; const auto refW = R.mRefGet; const auto stW = H.mCompTransform;
              static FObj *prof, *bz, *clips[6]; prof = New(&kObj), bz = New(&kObj); for (int i = 0; i < 6; i++) FLD(bz, 0x20 + 8 * i, FObj*) = clips[i] = New(&kObj); for (int i = 0; i < 11; i++) FLD(prof, 0x20 + 4 * i, int) = 100 + i;
              R.mRefGet = MI(+[](void* at, Il2CppObject** out, const MethodInfo*) { *out = *(Il2CppObject**)at; return *out != nullptr; });
              PS = decltype(PS)(); PS.tried = PS.bolt = PS.slide = true; PS.mPlay = MI(6022), PS.mBuzz = MI(6023), PS.mLoaded = MI(6024), PS.mBack = MI(6025), PS.mFore = MI(6026); BO.mLocal = MI(+[](Il2CppObject* s, const MethodInfo*) { return s; }), BO.backAt = 0x20;
              PS.bAudio = 0x28, PS.bBuzz = 0x30; PS.hUp = 0x20, PS.hUpL = 0x24, PS.hUpC = 0x28, PS.hBack = 0x2c, PS.hBackL = 0x30, PS.hFore = 0x34, PS.hForeL = 0x38, PS.hDown = 0x3c, PS.hDownL = 0x40; PS.zUp = 0x20, PS.zDown = 0x28, PS.zRear = 0x30, PS.zFore = 0x38;
              PS.sAudio = 0x28, PS.sFore = 0x40, PS.sBack = 0x41, PS.sHit = 0x42, PS.sExtr = 0x43, PS.sCatch = 0x44;
              il2cpp_runtime_invoke = [](const MethodInfo* m, void* s, void** a, Il2CppObject** e) -> Il2CppObject* { *e = nullptr; static struct { void* k; void* mon; bool v; } no = {};
                  if (m == PS.mPlay) { plays.push_back(*(int*)a[0]); g_ownClicks.push_back({g_ownClickNow, {(uint64_t)*(int*)a[0], 0}, NowSec() + 1}); return nullptr; }
                  if (m == PS.mBuzz) { for (int i = 0; i < 6; i++) if (a[0] == clips[i]) buzz.push_back(i * 10 + *(int*)a[1]); return nullptr; }
                  if (m == PS.mBack || m == PS.mFore) { plays.push_back(m == PS.mBack ? (FLD((FObj*)s, 0x41, bool) ? 1 : -1) : (FLD((FObj*)s, 0x40, bool) ? 2 : -2)); return nullptr; }
                  if (m == PS.mLoaded) return (Il2CppObject*)&no; return inv(m, s, a, e); };
              FObj* bo = New(&kObj); FLD(bo, 0x20, float) = 0.9f; FLD(bo, 0x28, FObj*) = prof; FLD(bo, 0x30, FObj*) = bz; NetItem gn; gn.id = 6022; g_ownClicks.clear(); BoltHeard bh; auto at = [&](float l, float p) { BoltClicks(gn, (Il2CppObject*)bo, bh, l, p, 1); };
              for (float l : {0.f, 0.3f, 0.9f, 0.99f, 1.f, 1.f}) at(l, 0); const bool up = plays == std::vector<int>{100} && buzz == std::vector<int>{2}; for (float p : {0.3f, 0.7f, 0.95f, 1.f, 0.6f, 0.2f, 0.f}) at(1, p); at(0.5f, 0), at(0, 0);
              check(up && plays == std::vector<int>({100, 103, 105, 107}) && buzz == std::vector<int>({2, 22, 32, 12}), "6022: a friend's bolt clicks and buzzes under your hand once each: up, back, forward, down (120, PARTSOUND_OFF)");
              uint64_t late[2] = {101, 0}; g_ownClicks.resize(fmin((double)g_ownClicks.size(), 1.0)); FLD(prof, 0x24, int) = 101; if (!g_ownClicks.empty()) g_ownClicks[0].kin.push_back({101, 0}); const bool left = OwnClickTheirs(6022, (uint8_t*)late), twice = OwnClickTheirs(6022, (uint8_t*)late);
              check(left && !twice, "6023: ...theirs is left out once when it comes, also the one with a round in it (120)");
              plays.clear(); SlideHeard sh; for (float p : {0.f, 0.4f, 0.8f, 1.f, 1.f, 0.7f, 0.3f, 0.f, 0.f}) SlideClicks(gn, (Il2CppObject*)bo, sh, p); check(plays == std::vector<int>({1, 2}) && !FLD(bo, 0x40, bool) && !FLD(bo, 0x41, bool), "6024: a friend's slide sounds at its end and at the front, by the gun's own method, whose own marks stay (120, PARTSOUND_OFF)");
              plays.clear(); SlideHeard s2; for (float p : {1.f, 0.9f, 1.f, 0.9f}) SlideClicks(gn, (Il2CppObject*)bo, s2, p); check(plays.empty(), "6025: ...a slide that was back already, and shakes there, makes no sound (120)");
              il2cpp_runtime_invoke = inv; PS = psW; BO = boW; R.mRefGet = refW; (void)stW; g_ownBuzz[0] = g_ownBuzz[1] = -1e9; }
          g_ownClicks.clear(); const uint8_t guid[16] = {7, 1, 2, 3}, other[16] = {9}; OwnClick c = {41, {0, 0}, NowSec() + 1}; memcpy(c.g, guid, 16); g_ownClicks.push_back(c); const bool no1 = OwnClickTheirs(41, other), no2 = OwnClickTheirs(42, guid), yes = OwnClickTheirs(41, guid), again = OwnClickTheirs(41, guid);
          check(!no1 && !no2 && yes && !again, "3253: a click you've heard already is left out once when theirs comes, and only that one");
          il2cpp_runtime_invoke = inner; SF.mPeek = nullptr; g_myLead[1] = MyLead(); g_thumbStep[1].gun = 0; t1 = 0; }
      if (!getenv("SAFETYLEVER_OFF")) { SF.lever = (Il2CppObject*)&kLever; SF.lGun = 0x20; SF.lIndex = 0x28; SF.lGp = 0x30; SF.lTr = 0; SF.lEnd = 0; }  // a big lever, moved by a hand on its own grab point
      for (int i = 0; i < 2; i++) { FObj *go = s[i].gun->go, *th = CompOf(go, &kThumb), *lv = New(&kLever), *gp = New(&kObj), *t = New(&kGO); th->go = nullptr; go->comps.erase(std::find(go->comps.begin(), go->comps.end(), th)); lv->go = gp->go = go; gp->go = t; t->pos = VAdd(go->pos, P); FLD(lv, 0x20, FObj*) = FLD(th, 0x20, FObj*); FLD(lv, 0x30, FObj*) = gp; go->comps.push_back(lv); }
      asked = 0; t1 = 0; press(P); check(asked == 1 && t1 == 1 && g_partHold[1].gp, "a big safety lever (AK): your hand on its grab point moves it one on, though its hinge is 15 cm away (1690)"); t1 = 0;
      SF.ok = false; SF.simple = true; SF.gun[0] = (Il2CppObject*)&kBoltG; SF.gHas[0] = 0x20; SF.gSafety[0] = 0x28; SF.anims = 0x20; SF.aTr = 0x20; SF.sTarget = 0x5c;
      for (int i = 0; i < 2; i++) { FObj *go = s[i].gun->go, *b = New(&kBoltG), *sa = New(&kObj), *l = New(&kObj); b->go = go; go->comps.push_back(b); FLD(b, 0x20, bool) = true; FLD(b, 0x28, FObj*) = sa; FLD(l, 0x20, FObj*) = lever[i]; FLD(sa, 0x20, void*) = MkArray({l}); bolt[i] = sa; }
      press(Q); const float on1 = FLD(bolt[1], 0x5c, float); press(Q); check(on1 == 1 && FLD(bolt[1], 0x5c, float) == 0 && !FLD(bolt[0], 0x5c, float), "...a bolt action's: on, and off again (120, 1207)");
      grip = false; frame({0, 0, 5}); il2cpp_runtime_invoke = before; SF = sfWas; }
    { // ---- 3863-3866: the bolt catch (CATCHHAND_OFF)
      const auto bcWas = BC; static FClass kSelfG{"SelfLoadingFirearm"}; static FObj* cat[2]; static int freed; freed = 0; CY.ok = false; static decltype(il2cpp_runtime_invoke) before; before = il2cpp_runtime_invoke; FObj* piece[2];
      BC = {}; BC.tried = BC.ok = true; BC.gun = (Il2CppObject*)&kSelfG; BC.all = 0x20; BC.anims = 0x20; BC.done = 0x50; BC.tr = 0x20; BC.pos = 0x28; BC.rot = 0x34; BC.mFree = MI(3863);
      il2cpp_runtime_invoke = [](const MethodInfo* m, void* self, void** a, Il2CppObject** exc) -> Il2CppObject* { if (m != BC.mFree) return before(m, self, a, exc); *exc = nullptr; if (FLD((FObj*)self, 0x36, bool)) FLD((FObj*)self, 0x50, bool) = true, freed += self == cat[1] ? 1 : 100; return nullptr; };
      for (int i = 0; i < 2; i++) { FObj *go = s[i].gun->go, *g = New(&kSelfG), *an = New(&kObj), *t = New(&kGO); cat[i] = New(&kObj); g->go = go; go->comps.push_back(g); t->pos = VAdd(go->pos, {0, 0.05f, -0.1f}); piece[i] = t; FLD(g, 0x20, void*) = MkArray({cat[i]}); FLD(cat[i], 0x20, void*) = MkArray({an}); FLD(an, 0x20, FObj*) = t; }
      auto stands = [&](bool up) { FObj* an = (FObj*)ArrayAt(FLD(cat[0], 0x20, void*), 0); Quat q = LocalRot((Il2CppObject*)piece[0]); Vec3 p = LocalPos((Il2CppObject*)piece[0]); if (up) p.y -= 0.002f; FLD(an, 0x28, Vec3) = p; FLD(an, 0x34, Quat) = q; };
      const Vec3 Q = {0.02f, 0.04f, -0.1f}; auto press = [&](Vec3 d) { grip = false; run(0.1, d, d); grip = true; frame(d); run(0.2, d, d); };
      asked = 0; stands(true); FLD(cat[1], 0x36, bool) = true; press(Q); check(asked == 1 && freed == 1, "3863: your hand closes on the bolt catch of your friend's gun, its bolt held back: their game lets it go, once (120)");
      FLD(cat[1], 0x36, bool) = FLD(cat[1], 0x50, bool) = false; press(Q); check(asked == 2 && freed == 1, "3864: ...it holds nothing there: nothing happens (120)");
      stands(false); press(Q); check(asked == 2, "3865: ...a catch that's down isn't in the way of your grip (120)"); stands(true); press({Q.x, Q.y - 0.06f, Q.z}); check(asked == 2, "3866: ...nor is one 5 cm from your hand (120)");
      { // ---- 5931-5935 (CATCHSLAP_OFF): slapped
        const auto csWas = CS; const auto slapWas = orig_CatchSlap; static float speed; FObj *hold[2], *tr[2];
        CS.ok = true; CS.gun = 0x20; CS.index = 0x28; CS.hold = 0x58; CS.hangs = 0x36;
        orig_CatchSlap = [](Il2CppObject* self, Il2CppObject*, const MethodInfo*) { FObj *g = FLD((FObj*)self, 0x20, FObj*), *c = (FObj*)ArrayAt(FLD(g, 0x20, void*), 0); if (FLD(FLD(c, 0x58, FObj*), 0x36, bool) && speed > 1) FLD(c, 0x50, bool) = true; };
        for (int i = 0; i < 2; i++) { hold[i] = New(&kObj); tr[i] = New(&kObj); FLD(cat[i], 0x58, FObj*) = hold[i]; FLD(tr[i], 0x20, FObj*) = CompOf(s[i].gun->go, &kSelfG); FLD(cat[i], 0x50, bool) = false; FLD(cat[i], 0x36, bool) = true; }
        grip = false; frame({0, 0, 5}); asked = 0; freed = 0; auto slap = [&](int i, float v) { speed = v; hk_CatchSlap((Il2CppObject*)tr[i], (Il2CppObject*)tr[i], nullptr); run(0.2, {0, 0, 5}, {0, 0, 5}); };
        slap(0, 2); check(asked == 1 && freed == 1, "5931: you slap the bolt catch of your friend's M4: their game lets the bolt go, once (120)");
        check(!FLD(cat[0], 0x50, bool) && !FLD(hold[0], 0x36, bool), "5932: ...and nothing stays behind in your copy of it (120)");
        slap(0, 0.3f); check(freed == 1 && asked <= 1, "5933: ...only laid a hand on, it does nothing, as on your own (120)");
        stands(true); press(Q); check(freed == 1 && asked <= 1, "5934: ...a hand that closes there does nothing either (120)"); grip = false; frame({0, 0, 5});
        speed = 2; FLD(hold[1], 0x36, bool) = true; slap(1, 2); check(FLD(cat[1], 0x50, bool) && FLD(hold[1], 0x36, bool), "5935: your own gun's: the game's own, untouched (120)");
        { // 5987 to 5989: the copy of their M4 is pulled after their hand, and its own speed made every touch a slap (SLAPHAND_OFF)
          CS.least = 0x34; FObj* go = s[0].gun->go; const Vec3 home = go->pos; speed = 2; grip = false; for (int i = 0; i < 2; i++) FLD(tr[i], 0x34, Vec3) = {0.6f, 0, 0}, tr[i]->go = s[i].gun->go; FLD(cat[1], 0x36, bool) = FLD(hold[1], 0x36, bool) = true; double t = NowSec() + 100;
          auto come = [&](float v, float shake) { g_touchWay = {}; asked = 0; freed = 0; FLD(cat[1], 0x50, bool) = false; for (int i = 0; i < 12; i++) { t += 0.011; go->pos = {home.x + (i & 1 ? shake : -shake), home.y, home.z}; hand->pos = g_handT[1]->pos = VAdd(home, {-0.2f + v * 0.011f * i, 0, 0}); TouchWayFrame(t); }
              hk_CatchSlap((Il2CppObject*)tr[0], (Il2CppObject*)tr[0], nullptr); hand->pos = g_handT[1]->pos = {0, 0, 5}; go->pos = home; run(0.2, {0, 0, 5}, {0, 0, 5}); return asked; };
          const int shaken = come(0, 0.004f), slow = come(0.15f, 0), fast = come(1.2f, 0.002f), away = come(-1.2f, 0); printf("  (their gun shakes by 8 mm: asked %d; a hand at 0.15 m/s: %d, at 1.2: %d, going away: %d)\n", shaken, slow, fast, away);
          check(!shaken && !slow, "5987: your hand rests at the bolt catch of your friend's M4 while their gun shakes: nothing is slapped (120)"); check(fast == 1 && !away, "5988: ...your hand comes at it as fast as the game wants: a slap, and only that way (120)");
          CS.least = 0; go->pos = home; }
        CS = csWas; orig_CatchSlap = slapWas; }
      { // ---- 5953-5961 (CARRIERSLAP_OFF, HANDLESLAP_OFF, EJECTSLAP_OFF): the same for a shell release, a cocking handle and an ejector rod
        static float speed; static int pressed; pressed = 0; const auto was = SLO; SlapKind kinds[3]; for (int k = 0; k < 3; k++) kinds[k] = g_slaps[k];
        static FClass kT[3] = {{"MagazineCarrierHoldOpenReleaseTrigger"}, {"CyclicBoltHandleSlapInteraction"}, {"RevolverEjectorTrigger"}}; static decltype(il2cpp_runtime_invoke) inner; inner = il2cpp_runtime_invoke;
        SLO.carrier = 0x20; SLO.press = 0x48; SLO.mPress = MI(5953); SLO.handle = 0x20; SLO.lock = 0x28; SLO.locks = 0x30; SLO.pos = 0x7c; SLO.past = 0x1c; SLO.going = 0x44; SLO.speed = 0x40; SLO.takes = 0x48;
        il2cpp_runtime_invoke = [](const MethodInfo* m, void* self, void** a, Il2CppObject** exc) -> Il2CppObject* { if (m != SLO.mPress) return inner(m, self, a, exc); *exc = nullptr; pressed++; FLD((FObj*)self, 0x48, float) = 9; return nullptr; };
        FObj *tr[3][2], *on[2][2];
        for (int k = 0; k < 3; k++) { g_slaps[k].ok = true; g_slaps[k].type = (Il2CppObject*)&kT[k]; g_slaps[k].at = -1e9; for (int i = 0; i < 2; i++) { FObj* go = s[i].gun->go; tr[k][i] = New(&kT[k]); tr[k][i]->go = go; go->comps.push_back(tr[k][i]); if (k < 2) { on[k][i] = New(&kObj); FLD(tr[k][i], 0x20, FObj*) = on[k][i]; } } }
        for (int i = 0; i < 2; i++) { FObj* l = New(&kObj); FLD(l, 0x1c, float) = 0.9f; FLD(on[1][i], 0x30, void*) = MkArray({l}); }
        g_slaps[0].orig = [](Il2CppObject* t, Il2CppObject*, const MethodInfo*) { if (speed > 1) FLD(FLD((FObj*)t, 0x20, FObj*), 0x48, float) = 7; };
        g_slaps[1].orig = [](Il2CppObject* t, Il2CppObject*, const MethodInfo*) { FObj* h = FLD((FObj*)t, 0x20, FObj*); if (fabsf(FLD(h, 0x7c, float)) >= 0.9f && speed > 1) FLD(h, 0x7c, float) = 0; };
        g_slaps[2].orig = [](Il2CppObject* t, Il2CppObject*, const MethodInfo*) { FObj* o = (FObj*)t; if (!FLD(o, 0x44, bool) && speed > 1) FLD(o, 0x44, bool) = true, FLD(o, 0x40, float) = speed, FLD(o, 0x48, float) = 0.05f; };
        void (*const hit[3])(Il2CppObject*, Il2CppObject*, const MethodInfo*) = {hk_Slap<0>, hk_Slap<1>, hk_Slap<2>};
        auto slap = [&](int k, int i, float v) { speed = v; asked = 0; hit[k]((Il2CppObject*)tr[k][i], (Il2CppObject*)tr[k][i], nullptr); run(0.25, {0, 0, 5}, {0, 0, 5}); return asked; };
        int a = slap(0, 0, 2); check(a == 1 && pressed == 1 && FLD(on[0][0], 0x48, float) == 0, "5953: you slap the shell release of your friend's SPAS-12: their game presses it, once, and your copy stays as it was (120)");
        a = slap(0, 0, 0.3f); check(!a && pressed == 1, "5954: ...only touched: nothing (120)");
        FLD(on[1][1], 0x7c, float) = 1; a = slap(1, 0, 2); check(a == 1 && FLD(on[1][1], 0x7c, float) == 0 && FLD(on[1][0], 0x7c, float) == 0, "5955: you slap the locked cocking handle of your friend's MP5: it's out of its notch in their game (120)");
        FLD(on[1][1], 0x7c, float) = 0.4f; FLD(on[1][0], 0x7c, float) = 0.2f; a = slap(1, 0, 2); check(a == 1 && FLD(on[1][1], 0x7c, float) == 0.4f && FLD(on[1][0], 0x7c, float) == 0.2f, "5956: ...one that isn't locked stays where it is (120)");
        a = slap(1, 0, 0.3f); check(!a, "5957: ...nor does a hand laid on it do anything (120)");
        a = slap(2, 0, 3); check(a == 1 && FLD(tr[2][1], 0x44, bool) && FLD(tr[2][1], 0x40, float) == 3 && FLD(tr[2][1], 0x48, float) == 0.05f && !FLD(tr[2][0], 0x44, bool), "5958: you slap the ejector rod of your friend's revolver: it goes in their game, as fast as yours was hit (120)");
        FLD(tr[2][1], 0x40, float) = 1; a = slap(2, 0, 4); check(a == 1 && FLD(tr[2][1], 0x40, float) == 1, "5959: ...one that's on its way isn't hit again (120)");
        FLD(tr[2][1], 0x44, bool) = false; a = slap(2, 1, 5); check(!a && FLD(tr[2][1], 0x44, bool) && FLD(tr[2][1], 0x40, float) == 5, "5960: your own gun's: the game's own, untouched (120)");
        for (int i = 0; i < 2; i++) { auto& cs = s[i].gun->go->comps; for (size_t k = cs.size(); k--;) for (auto& c : kT) if (k < cs.size() && cs[k]->k == &c) { cs.erase(cs.begin() + k); break; } }
        il2cpp_runtime_invoke = inner; SLO = was; for (int k = 0; k < 3; k++) g_slaps[k] = kinds[k]; }
      grip = false; frame({0, 0, 5}); il2cpp_runtime_invoke = before; BC = bcWas;
      for (int i = 0; i < 2; i++) { auto& cs = s[i].gun->go->comps; for (size_t k = cs.size(); k--;) if (cs[k]->k == &kSelfG) cs.erase(cs.begin() + k); } }
    { // ---- 1220: a trapdoor (TRAPDOORHAND_OFF)
      auto tdWas = TD; auto heldWas = NA.mIsHeld; static FClass kTrapG{"BreachLoadingFirearm"}; static bool cocked, own; cocked = own = false; CY.ok = false; static decltype(il2cpp_runtime_invoke) before; before = il2cpp_runtime_invoke;
      TD = {}; TD.tried = TD.ok = true; TD.gun = (Il2CppObject*)&kTrapG; TD.gDoor = 0x20; TD.gHammers = 0x28; TD.one = 0x20; TD.inter = 0x20; TD.tr = 0x28; TD.end = 0x30; TD.open = 0x38; TD.lever = 0x3c; TD.spin = 0x40; TD.range = 0x48; TD.eject = 0x4c; TD.latch = 0x50; TD.pos = 0x20; TD.vel = 0x24; TD.mHalf = MI(2208); TD.mCocked = MI(2209);
      NA.mIsHeld = MI(+[](Il2CppObject*, const MethodInfo*) { return own; });
      il2cpp_runtime_invoke = [](const MethodInfo* m, void* self, void** a, Il2CppObject** exc) -> Il2CppObject* {
          static struct { void* k; void* mon; bool v; } box = {}; if (m != TD.mHalf && m != TD.mCocked) return before(m, self, a, exc);
          *exc = nullptr; box.v = m == TD.mHalf && cocked; return (Il2CppObject*)&box; };
      FObj *door[2], *spin[2];
      for (int i = 0; i < 2; i++) { FObj *go = s[i].gun->go, *g = New(&kTrapG), *d = New(&kObj), *hs = New(&kObj), *h = New(&kObj), *in = New(&kObj), *t = New(&kGO), *e = New(&kGO), *v = New(&kObj); g->go = go; go->comps.push_back(g); t->pos = VAdd(go->pos, {0, 0.06f, 0.1f}); e->pos = VAdd(go->pos, {0, 0.06f, 0.05f});
          FLD(g, 0x20, FObj*) = d; FLD(g, 0x28, FObj*) = hs; FLD(hs, 0x20, FObj*) = h; FLD(d, 0x20, FObj*) = in; FLD(d, 0x28, FObj*) = t; FLD(d, 0x30, FObj*) = e; FLD(d, 0x40, FObj*) = v; FLD(d, 0x48, float) = 130; FLD(d, 0x4c, float) = 400; FLD(d, 0x50, float) = 300; door[i] = d; spin[i] = v; }
      FObj* d = door[1]; float &x = FLD(spin[1], 0x20, float), &vel = FLD(spin[1], 0x24, float); bool& isOpen = FLD(d, 0x38, bool); int thrown = 0;
      auto dframe = [&](Vec3 q) { frame(q); if (!isOpen) { x = vel = 0; return; } const float was = x; x += vel * 0.011f;
          if (was <= 0.8f && x > 0.8f) { if (vel * 130 >= 400) thrown++; else x = 0.8f, vel = 0; }
          if (was >= 0.1f && x < 0.1f && !(-vel * 130 >= 300 && cocked)) x = 0.1f, vel = 0;
          if (x > 1) x = 1, vel = 0; if (x < 0) x = vel = 0, isOpen = false; vel *= 0.8f; };
      auto pull = [&](Vec3 a, Vec3 b) { grip = false; for (int i = 0; i < 5; i++) dframe(a); grip = true; for (int i = 0; i <= 10; i++) dframe(VAdd(a, VAdd(b, a, -1.f), i / 10.f)); for (int i = 0; i < 40; i++) dframe(b); grip = false; dframe(b); };
      const Vec3 A = {0, 0.05f, 0.05f}, U = {0, 0.11f, 0.05f}; asked = 0; pull(A, U); check(asked == 1 && !isOpen, "the hammer of their trapdoor rifle is down: your hand can't open it, as on your own (120, 1220)");
      cocked = true; asked = 0; pull(A, U); const bool o1 = isOpen && x > 0.95f; const int t1 = thrown; pull(A, U); printf("  (trapdoor: open %d, thrown %d, then open %d at %.2f, asked %d)\n", o1, t1, isOpen, x, asked);
      check(o1 && t1 == 1 && asked == 2 && !g_net[0].mine && !FLD(door[0], 0x38, bool), "...it's back: you pull it open, in their game, over the ejector (120, 1221)"); check(o1 && !isOpen && x == 0 && g_doors.empty(), "...and shut, over the latch (120, 1222)");
      own = true; pull(A, U); check(!isOpen, "...not while their own hand is on it (120, 1223)"); own = false;
      grip = false; frame({0, 0, 5}); il2cpp_runtime_invoke = before; NA.mIsHeld = heldWas; TD = tdWas; g_doors.clear(); }
    g_net.clear(); g_swings.clear(); g_actItems.clear(); g_partnerReqs.clear(); g_partnerDone.clear(); E.outbox.clear();
    il2cpp_runtime_invoke = wasInvoke; H.mGetParent = parentWas; PT = ptWas; CY = cyWas; AC = acWas; M = mWas; g_netPlayer = playerWas; IT.offHoldInteractable = holdIn; g_netLevel = levelWas; hand->go = goWas; hand->pos = handWas; g_handT[1]->pos = htWas; g_held[0] = held0; g_held[1] = held1;
    FLD(hand, 0x30, FObj*) = nullptr; FLD(hand, 0x38, FObj*) = nullptr; for (auto& d : s) Kill(d.gun->go);
}
