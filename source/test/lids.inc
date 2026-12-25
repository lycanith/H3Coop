// Part of "units": container lids, their latches and handles (W1, src/lids.inc)
static FClass kLidC{"ContainerHingedLid"}, kLidJ{"HingeJoint"}, kLidIn{"Interactable"}, kLidRb{"Rigidbody"};
enum { LD_JOINT = 0x20, LD_IN = 0x28, LD_HAS = 0x30, LD_LATCHES = 0x48, LD_HANDS = 0x60, LD_ON = 0x70, LL_TR = 0x20, LL_IN = 0x28, LL_REST = 0x30, LL_OPEN = 0x40, LL_ISOPEN = 0x50 };
struct LidSim { FObj *lid, *joint, *in, *body, *rb, *latch[2]; int latches; Vec3 hinge; bool open = false; int opened = 0, shut = 0; float turn[2] = {0, 0}; };
struct LidGame { std::vector<LidSim> lids; std::vector<SyncLid> known; uint32_t level = 0, peer = 0; double scanAt = 0; int scans = 0; bool host = false; int drops = 0; };
static LidGame g_lidG[2]; static LidGame* g_lidNow = nullptr; static std::vector<std::string> g_lidWire; static decltype(il2cpp_runtime_invoke) g_lidWas = nullptr;
static const Quat kLidTilt = {0, 0.3826834f, 0, 0.9238795f};  // the container stands turned by 45 degrees
static Quat LidTurn(float deg) { float a = deg * 0.0087266f; return QMul(kLidTilt, {sinf(a), 0, 0, cosf(a)}); }
static void SetLid(LidSim& s, float deg) { Quat q = LidTurn(deg); Vec3 a = QRot(q, {0, 0, 0.3f}); s.body->rot = q; s.body->pos = {s.hinge.x + a.x, s.hinge.y + a.y, s.hinge.z + a.z}; }
static float LidDeg(const LidSim& s) { Quat q = QMul(QInv(kLidTilt), s.body->rot); return 2 * atan2f(q.x, q.w) * 57.29578f; }
static void HoldThing(FObj* in, bool on) { FLD(in, LD_HANDS, char*) = on ? MkList({g_hand[1]}) : MkList({}); }
static LidSim MakeLid(Vec3 at, int latches) {
    LidSim s = {}; s.hinge = at; s.latches = latches; s.lid = New(&kLidC); s.joint = New(&kLidJ); s.in = New(&kLidIn); s.body = New(&kGO); s.rb = New(&kLidRb); s.rb->go = s.body;
    s.lid->go = s.joint->go = s.in->go = s.body; FLD(s.lid, LD_JOINT, FObj*) = s.joint; FLD(s.lid, LD_IN, FObj*) = s.in; FLD(s.lid, LD_HAS, bool) = latches > 0;
    FLD(s.in, O_IN_GRAB, bool) = true; FLD(s.in, LD_ON, bool) = !latches; HoldThing(s.in, false); s.rb->kin = latches > 0; std::vector<FObj*> all;
    for (int i = 0; i < latches; i++) { FObj *t = New(&kObj), *tr = New(&kGO), *in = New(&kLidIn); s.latch[i] = t; tr->pos = {at.x + 0.2f * i, at.y, at.z + 0.6f}; FLD(in, LD_ON, bool) = true; HoldThing(in, false);
        FLD(t, LL_TR, FObj*) = tr; FLD(t, LL_IN, FObj*) = in; FLD(t, LL_REST, Quat) = {0, 0, 0, 1}; FLD(t, LL_OPEN, Quat) = {0.7071068f, 0, 0, 0.7071068f}; all.push_back(t); }
    FLD(s.lid, LD_LATCHES, void*) = MkArray(all); SetLid(s, 0); return s;
}
static void LidPhysics(LidGame& g, float dt) {  // what the game does by itself
    for (auto& s : g.lids) {
        for (int i = 0; i < s.latches; i++) {  // LatchGrabbed, UnlatchCoroutine
            FObj *t = s.latch[i], *in = FLD(t, LL_IN, FObj*); const bool held = *(int*)(FLD(in, LD_HANDS, char*) + 0x18) > 0 && FLD(in, LD_ON, bool);
            if (FLD(t, LL_ISOPEN, bool) || !(held || s.turn[i] > 0)) continue;
            s.turn[i] += dt / 0.2f; FLD(t, LL_TR, FObj*)->rot = QNlerp({0, 0, 0, 1}, {0.7071068f, 0, 0, 0.7071068f}, fminf(1, s.turn[i]));
            if (s.turn[i] < 1) continue;
            FLD(t, LL_ISOPEN, bool) = true; FLD(in, LD_ON, bool) = false; bool all = true; for (int k = 0; k < s.latches; k++) all &= FLD(s.latch[k], LL_ISOPEN, bool);
            if (all) FLD(s.in, LD_ON, bool) = true, s.rb->kin = false;
        }
        const bool held = *(int*)(FLD(s.in, LD_HANDS, char*) + 0x18) > 0; float a = LidDeg(s);
        if (!s.rb->kin && !held && a > 0 && a < 110) a = a < 85 ? fmaxf(0, a - 200 * dt) : fminf(110, a + 200 * dt), SetLid(s, a);  // falls shut, or open against its stop
        if (a > 6 && !s.open) s.open = true, s.opened++; else if (a < 2 && s.open) s.open = false, s.shut++;  // OnUpdate: from the angle alone
    }
}
static Il2CppObject* LidInvoke(const MethodInfo* m, void* self, void** a, Il2CppObject** exc) {
    *exc = nullptr;
    if (m == LI.mBody) { for (auto& s : g_lidNow->lids) if (s.in == self) return (Il2CppObject*)s.rb; return nullptr; }
    if (m == NA.mForceDrop && ((FObj*)self)->k == &kLidIn) { HoldThing((FObj*)self, false); g_lidNow->drops++; return nullptr; }
    return g_lidWas(m, self, a, exc);
}
static std::string g_lastWord[2];  // what each game sent last: for one that comes late
static void LidsTest(const std::function<void(bool, const char*)>& check) {
    auto liWas = LI; auto invWas = il2cpp_runtime_invoke; auto findWas = H.mFindByType; auto onWas = H.mBehaviourEnabled; auto playerWas = g_netPlayer; auto scaleWas = H.mGetLossyScale; auto cfgWas = g_cfg.mode; uint32_t peerWas = E.peerSession, meWas = g_mySession;
    g_lidWas = invWas; il2cpp_runtime_invoke = LidInvoke; g_netPlayer = (Il2CppObject*)g_player; H.mGetLossyScale = nullptr; g_havePeer = true;
    LI = {}; LI.tried = true; LI.ok = !getenv("LIDS_OFF"); LI.type = (Il2CppObject*)&kLidC; LI.joint = LD_JOINT; LI.inter = LD_IN; LI.hasLatches = LD_HAS; LI.latches = LD_LATCHES; LI.hands = LD_HANDS;
    LI.lTr = LL_TR; LI.lInter = LL_IN; LI.lRest = LL_REST; LI.lOpen = LL_OPEN; LI.lIsOpen = LL_ISOPEN; LI.mBody = MI(2301);
    LI.mAnchor = MI(+[](Il2CppObject*, const MethodInfo*) { return Vec3{0, 0, -0.3f}; }); LI.mTo = MI(+[](Il2CppObject*, const MethodInfo*) { return (Il2CppObject*)nullptr; });
    H.mBehaviourEnabled = MI(+[](Il2CppObject* o, bool on, const MethodInfo*) { FLD((FObj*)o, LD_ON, bool) = on; });
    H.mFindByType = MI(+[](Il2CppObject* t, int, int, const MethodInfo*) -> void* { std::vector<FObj*> v; if (t == (Il2CppObject*)&kLidC) for (auto& s : g_lidNow->lids) v.push_back(s.lid); return MkArray(v); });
    g_lidOut = [](const void* p, size_t n) { g_lidWire.push_back(std::string((const char*)p, n)); };
    g_mySession = E.peerSession = 5; int lose = 30; bool cut = false; Pose handShown[2][3]; std::vector<std::string> post[2]; double latest[2] = {0, 0};
    auto fresh = [&](LidGame& g) { g.lids.clear(); g.lids.push_back(MakeLid({4, 1, 2}, 2)); g.lids.push_back(MakeLid({4.6f, 1, 2}, 0)); g.lids.push_back(MakeLid({20, 1, 2}, 1)); g.known.clear(); g.level = g.peer = 0; g.scanAt = 0; g.scans = g.drops = 0; };
    fresh(g_lidG[0]); fresh(g_lidG[1]); g_lidG[0].host = true;
    auto enter = [&](LidGame& g) { g_lids.swap(g.known); std::swap(g_lidLevel, g.level); std::swap(g_lidPeer, g.peer); std::swap(g_lidScanAt, g.scanAt); std::swap(g_lidScans, g.scans); };
    auto frame = [&]() {
        for (int i = 0; i < 2; i++) {
            LidGame& g = g_lidG[i]; g_lidNow = &g; enter(g); g_cfg.mode = g.host ? Config::HOST : Config::JOIN; const float dt = 0.011f; double now = NowSec(); g_lastRecv = now; g_searchTurn = true;
            for (auto& p : post[i]) OnLidPacket(p.data(), p.size());
            post[i].clear(); LidPhysics(g, dt); for (auto& p : handShown[i]) p = {g_handT[1]->pos.x, g_handT[1]->pos.y, g_handT[1]->pos.z, 0, 0, 0, 1};
            LidHands(handShown[i], dt); g_lidWire.clear(); LidFrame(now, 77, !cut); for (auto& p : g_lidWire) if (g_lastWord[i] = p, rand() % 100 >= lose) post[1 - i].push_back(p);
            latest[i] = now; enter(g);
        }
        usleep(9000); };
    auto run = [&](double s) { for (double t = NowSec(); NowSec() - t < s;) frame(); };
    LidGame &A = g_lidG[0], &B = g_lidG[1]; LidSim *a = &A.lids[0], *b = &B.lids[0];
    run(1.8); check(A.known.size() == 3 && B.known.size() == 3, "the lids of a level's containers are found (W1)");
    // latches
    HoldThing(FLD(a->latch[0], LL_IN, FObj*), true); g_handT[1]->pos = {4, 1.1f, 2.6f}; run(0.35); HoldThing(FLD(a->latch[0], LL_IN, FObj*), false); run(0.3);
    check(FLD(b->latch[0], LL_ISOPEN, bool) && !FLD(FLD(b->latch[0], LL_IN, FObj*), LD_ON, bool) && fabsf(FLD(b->latch[0], LL_TR, FObj*)->rot.x - 0.707f) < 0.01f, "you undo one latch: it's undone in your friend's game, too (W1)");
    check(b->rb->kin && a->rb->kin && !FLD(b->in, LD_ON, bool), "...the lid stays shut while another latch is done up (W1)");
    HoldThing(FLD(b->latch[1], LL_IN, FObj*), true); run(0.35); HoldThing(FLD(b->latch[1], LL_IN, FObj*), false); run(0.4);
    check(!a->rb->kin && !b->rb->kin && FLD(a->in, LD_ON, bool) && FLD(b->in, LD_ON, bool), "...your friend undoes the other one: the lid is free for both (W1)");
    // the lid, held
    float worst = 0, hand = 0; HoldThing(a->in, true);
    for (double t0 = NowSec(), t; (t = NowSec() - t0) < 1.0;) { SetLid(*a, 95 * fminf(1, (float)t / 0.8f)); Pose h = PoseMul(ReadPose((Il2CppObject*)a->body), {0, 0.05f, 0.3f, 0, 0, 0, 1}); g_handT[1]->pos = {h.px, h.py, h.pz}; frame();
        if (t > 0.3) { worst = fmaxf(worst, fabsf(LidDeg(*a) - LidDeg(*b))); Pose on = PoseMul(ReadPose((Il2CppObject*)b->body), {0, 0.05f, 0.3f, 0, 0, 0, 1}), s = handShown[1][2]; hand = fmaxf(hand, sqrtf(Dist2({on.px, on.py, on.pz}, {s.px, s.py, s.pz}))); } }
    printf("  (lid: at most %.1f degrees behind, the hand %.3f m off its handle)\n", worst, hand);
    check(worst < 25 && fabsf(LidDeg(*b) - 95) < 3, "you lift the lid: it goes up with it in your friend's game (W1)");
    check(hand < 0.03f, "...and your hand is on its handle there (W1)");
    check(!FLD(b->in, O_IN_GRAB, bool) && FLD(a->in, O_IN_GRAB, bool), "...they can't take it out of your hand meanwhile (W1)");
    check(a->opened == 1 && b->opened == 1, "...it opens in both, once: what's inside comes to life in both (W1)");
    HoldThing(a->in, false); run(1.6);
    check(fabsf(LidDeg(*a) - 110) < 1 && fabsf(LidDeg(*b) - 110) < 1.5f && !b->rb->kin && !a->rb->kin && FLD(b->in, O_IN_GRAB, bool), "...let go of: it falls open in both and both can grab it again (W1)");
    // the friend shuts it
    HoldThing(b->in, true); for (double t0 = NowSec(), t; (t = NowSec() - t0) < 0.5;) SetLid(*b, 110 - 60 * fminf(1, (float)t / 0.4f)), frame(); HoldThing(b->in, false); run(1.4);
    check(LidDeg(*a) < 1 && LidDeg(*b) < 1 && a->shut == 1 && b->shut == 1 && a->opened == 1, "your friend shuts it: shut in both (W1)");
    check(LidDeg(A.lids[1]) < 1 && LidDeg(B.lids[1]) < 1 && LidDeg(A.lids[2]) < 1 && !FLD(A.lids[2].latch[0], LL_ISOPEN, bool), "...no other lid moved, the one beside it neither (W1)");
    // both at once
    HoldThing(a->in, true); HoldThing(b->in, true); float apart = 0, left = 0; double apartAt = 0;
    for (double t0 = NowSec(), t; (t = NowSec() - t0) < 0.8;) { SetLid(*a, 90 * fminf(1, (float)t / 0.6f)); if (*(int*)(FLD(b->in, LD_HANDS, char*) + 0x18)) SetLid(*b, 20 * (float)t); frame(); if (t > 0.6) { float d = fabsf(LidDeg(*a) - LidDeg(*b)); if (d > apart) apart = d, apartAt = t; left = d; } }
    printf("  (both at one lid: %d and %d hands taken off, at most %.1f degrees apart %.2f s in, %.1f at the end)\n", A.drops, B.drops, apart, apartAt, left);
    check(B.drops >= 1 && !A.drops && apart < 25 && left < 2, "both take hold of it at once: the host keeps it, and it's in one place (W1)"); HoldThing(a->in, false); run(1.2);
    // moved in one game only (an explosion), no hand near
    g_handT[1]->pos = {50, 0, 0}; SetLid(*b, 30); B.lids[0].rb->kin = true; run(0.05); B.lids[0].rb->kin = false; run(5.0);
    check(fabsf(LidDeg(*a) - LidDeg(*b)) < 2, "something moved it in one game only: put right (W1)");
    // pushed with a hand, not held
    float before = LidDeg(*a); for (double t0 = NowSec(), t; (t = NowSec() - t0) < 0.4;) { SetLid(*b, before - 80 * fminf(1, (float)t / 0.35f)); g_handT[1]->pos = b->body->pos; frame(); } g_handT[1]->pos = {50, 0, 0}; run(1.4);
    check(LidDeg(*a) < 1 && LidDeg(*b) < 1, "pushed shut with a hand that doesn't hold it: shut in both (W1)");
    // they leave while they hold it; somebody comes later
    HoldThing(A.lids[1].in, true); for (double t0 = NowSec(), t; (t = NowSec() - t0) < 0.5;) SetLid(A.lids[1], 100 * fminf(1, (float)t / 0.4f)), frame();
    cut = true; HoldThing(A.lids[1].in, false); run(0.5); check(!B.lids[1].rb->kin && FLD(B.lids[1].in, O_IN_GRAB, bool), "your friend is gone in the middle of it: the lid is yours to use (W1)");
    fresh(B); b = &B.lids[0]; cut = false; run(7.0);
    check(FLD(b->latch[0], LL_ISOPEN, bool) && FLD(b->latch[1], LL_ISOPEN, bool) && FLD(b->in, LD_ON, bool) && fabsf(LidDeg(B.lids[1]) - 110) < 2 && B.lids[1].opened == 1, "somebody comes later: latches undone and lids open as they are by then (W1)");
    check(!FLD(B.lids[2].latch[0], LL_ISOPEN, bool) && LidDeg(*b) < 1, "...and what nobody touched is still shut (W1)");
    {   // 0.49, W7: a word from before they let go comes late (LATEWORD_OFF)
        auto framesWas = g_time.frames; const double t0 = NowSec(); LidSim& c = A.lids[1]; auto go = [&](double s) { for (double t = NowSec(); NowSec() - t < s;) g_time.frames = framesWas + NowSec() - t0, frame(); };
        lose = 0; HoldThing(c.in, true); for (int i = 0; i < 30; i++) SetLid(c, 100 - i), go(0.01); const std::string kept = g_lastWord[0];
        for (int i = 0; i < 40; i++) { SetLid(c, 70 - i); go(0.01); } HoldThing(c.in, false); SetLid(c, 1); go(0.12);
        const float want = LidDeg(B.lids[1]); post[1].push_back(kept); go(0.03); enter(B); int hand = -1; for (auto& k : g_lids) if (fabsf(k.at.x - 4.6f) < 0.1f) hand = k.hand; enter(B);
        printf("  (a late word of a lid: %zu bytes; %.1f degrees before, %.1f after, hand %d)\n", kept.size(), want, LidDeg(B.lids[1]), hand);
        check(!kept.empty() && hand == 0 && LidDeg(B.lids[1]) < want + 1, "2368: your friend let go of a lid, and a word from before that comes late: their hand isn't on it again, it doesn't go back (W7)"); g_time.frames = framesWas; lose = 30; go(1.2); g_time.frames = framesWas; }
    {   char junk[300]; int bad = 0; enter(B); for (int i = 0; i < 3000; i++) { for (char& c : junk) c = (char)rand(); memcpy(junk, "H3Y1", 4); uint32_t s = 5, l = 77; memcpy(junk + 4, &s, 4); memcpy(junk + 8, &l, 4); size_t n = rand() % 300; if (i % 2) { float at[3] = {4.6f, 1, 2}; memcpy(junk + 16, at, 12); } OnLidPacket(junk, n); for (auto& k : g_lids) bad += !UnitQ(k.want); } enter(B);
        check(!bad, "garbage in the place of a lid's packet does no harm (W1)"); }
    for (auto& g : g_lidG) { g_lidNow = &g; enter(g); ForgetLids(); enter(g); g.lids.clear(); g.known.clear(); }
    LI = liWas; LI.tried = true; il2cpp_runtime_invoke = invWas; H.mFindByType = findWas; H.mBehaviourEnabled = onWas; g_netPlayer = playerWas; H.mGetLossyScale = scaleWas; g_cfg.mode = cfgWas; E.peerSession = peerWas; g_mySession = meWas; g_lidOut = NetSend; g_handT[1]->pos = {0, 0, 0};
}
