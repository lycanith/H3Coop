// Part of "units": the bolt of the friend's bolt action, worked by your hand (120, src/partbolt.inc)
static FClass kBoltGun{"BoltActionFirearm"};
enum { BT_DRAW = 2101, BT_HELD, BT_GRIP, BT_SET, BT_TIMER, BT_PALM, BT_LIMIT };
static FObj* g_boltFrame = nullptr; static float g_boltClip = 0;
enum { BG_BOLT = 0x70, BA_GP = 0x20, BA_TR = 0x28, BA_TURN = 0x30, BA_USE = 0x38, BA_LEN = 0x3c, BA_MOTION = 0x40, BA_AXIS = 0x44, BA_MOVE = 0x48, BA_ROT = 0x4c, BA_RAD = 0x50, BA_ANG = 0x54, BA_PULL = 0x58, BA_PULL0 = 0x5c, BA_LIFT = 0x60, BA_LIFT0 = 0x64 };
struct BoltSim { FObj* bolt = nullptr; int chamber = 1, breech = 0, mag = 5, thrown = 0, jumps = 0; float stop = 0; bool held = false; };
static BoltSim g_bs; static int g_boltCopyRan = 0; static bool g_boltGrip = false; static decltype(il2cpp_runtime_invoke) g_boltWas = nullptr;
static void SimBoltDraw(FObj* b) {  // UpdateAnimation: only when something changed
    float p = FLD(b, BA_PULL, float), u = FLD(b, BA_LIFT, float); if (p == FLD(b, BA_PULL0, float) && u == FLD(b, BA_LIFT0, float)) return;
    FObj* t = FLD(b, BA_TR, FObj*); t->pos = {0, 1, FLD(b, BA_LEN, float) * p}; float a = u * FLD(b, BA_ROT, float) * 0.0087266f; t->rot = {0, 0, sinf(a), cosf(a)};
    FLD(b, BA_PULL0, float) = p; FLD(b, BA_LIFT0, float) = u;
}
static void SimBoltUpdate(FObj* b) {  // BoltAction.Update with nobody's hand on it: everything after the hand compares with a frame ago
    if (b != g_bs.bolt) return SimBoltDraw(b), void(0);
    BoltSim& s = g_bs; float &p = FLD(b, BA_PULL, float), &u = FLD(b, BA_LIFT, float), p0 = FLD(b, BA_PULL0, float), u0 = FLD(b, BA_LIFT0, float);
    if (p > 0.01f && u < 0.98f) s.jumps++;                                  // slid while the handle is down
    if (p0 > 0.01f && u < 0.98f) s.jumps++;                                 // the handle down from behind
    if (p0 <= 0.01f && u0 < 0.98f && p > 0.01f) s.jumps++;                  // both in one frame
    if (s.stop > 0 && p < s.stop && p < p0) p = p0 > s.stop ? s.stop : p0;  // a clip in the way
    if (p == 0) u = u < 0.1f ? 0 : u;
    if (p > 0.05f && p0 <= 0.05f && s.chamber) s.chamber = 0, s.breech = 1;
    if (p >= 0.95f && p0 < 0.95f && s.breech) s.breech = 0, s.thrown++;
    if (p < 0.7f && p0 >= 0.7f && !s.breech && s.mag > 0) s.breech = 1, s.mag--;
    if (u < 0.02f && u0 >= 0.02f && p == 0) s.chamber = s.breech, s.breech = 0;
    SimBoltDraw(b);
}
static Il2CppObject* BoltInvoke(const MethodInfo* m, void* self, void** a, Il2CppObject** exc) {
    static struct { void* k; void* mon; bool v; } box = {}; FObj* o = (FObj*)self; *exc = nullptr;
    if (m == BO.mDraw) { SimBoltDraw(o); return nullptr; }
    if (m == BO.mHeld) { box.v = g_bs.held && g_bs.bolt && o == FLD(g_bs.bolt, BA_GP, FObj*); return (Il2CppObject*)&box; }
    if (m == PT.mGrip) { box.v = g_boltGrip && o == g_hand[1]; return (Il2CppObject*)&box; }
    if (m == PT.mSetGrab || m == PT.mTimerSet) return nullptr;
    if (m == BO.mPalm) { static struct { void* k; void* mon; Vec3 v; } at = {}; at.v = InPose(ReadPose((Il2CppObject*)g_boltFrame), ((FObj*)a[0])->pos); return (Il2CppObject*)&at; }
    if (m == CN.mStop) { box.v = g_boltClip > 0; *(float*)a[0] = g_boltClip; return (Il2CppObject*)&box; }
    return g_boltWas(m, self, a, exc);
}
static FObj* MakeBoltGun(FObj** bolt, bool straight) {
    FObj *st = MakeItem("Item_BoltGun", {0, 0.9f, 0}, 0), *g = New(&kBoltGun), *b = New(&kObj), *gp = New(&kObj), *t = New(&kGO);
    g->go = st->go; st->go->comps.push_back(g); FLD(g, BG_BOLT, FObj*) = b; t->pos = {0, 1, 0}; t->rot = {0, 0, 0, 1}; gp->go = t; FLD(b, BA_GP, FObj*) = gp; FLD(b, BA_TR, FObj*) = t;
    FLD(b, BA_LEN, float) = -0.08f; FLD(b, BA_ROT, float) = 60; FLD(b, BA_RAD, float) = 0.05f; FLD(b, BA_ANG, float) = 10; FLD(b, BA_MOTION, int) = straight; FLD(b, BA_AXIS, int) = 1; FLD(b, BA_MOVE, float) = 0.03f;
    *bolt = b; return st;
}
static void PartBoltTest(const std::function<void(bool, const char*)>& check) {
    auto ptWas = PT; auto acWas = AC; auto boWas = BO; auto wasInvoke = il2cpp_runtime_invoke; g_boltWas = wasInvoke; auto origWas = orig_BoltUpdate; Il2CppObject* playerWas = g_netPlayer; size_t holdIn = IT.offHoldInteractable;
    FObj *hand = g_hand[1], *hp = New(&kTr), *an = New(&kObj), *goWas = hand->go; static FObj* frameTr; frameTr = New(&kTr); frameTr->pos = {0, 1, 0}; frameTr->rot = {0, 0, 0, 1}; g_boltFrame = frameTr; Vec3 handWas = hand->pos, htWas = g_handT[1]->pos; uint32_t levelWas = g_netLevel; auto held0 = g_held[0], held1 = g_held[1];
    PT.tried = PT.ok = true; PT.offHover = 0x30; PT.offAnimator = 0x38; PT.offOnGp = 0x20; PT.offNoGrab = 0x60; PT.mGrip = MI(BT_GRIP); PT.mTrigger = nullptr; PT.mSetGrab = MI(BT_SET); PT.mTimerSet = MI(BT_TIMER);
    IT.offHoldInteractable = O_HOLD_IN; g_netPlayer = (Il2CppObject*)g_player; hand->go = nullptr; hand->rot = {0, 0, 0, 1}; FLD(hand, 0x30, FObj*) = hp; FLD(hand, 0x38, FObj*) = an; Drop(0); Drop(1);
    AC = ActApi(); AC.tried = true; BO = {}; BO.ok = !getenv("BOLT_OFF"); BO.gunType = (Il2CppObject*)&kBoltGun; BO.gBolt = BG_BOLT; BO.grab = BA_GP; BO.tr = BA_TR; BO.trTurn = BA_TURN; BO.useTurn = BA_USE; BO.len = BA_LEN;
    BO.motion = BA_MOTION; BO.axis = BA_AXIS; BO.move = BA_MOVE; BO.rot = BA_ROT; BO.radius = BA_RAD; BO.angle = BA_ANG; BO.pull = BA_PULL; BO.pullWas = BA_PULL0; BO.lift = BA_LIFT; BO.liftWas = BA_LIFT0;
    BO.mDraw = MI(BT_DRAW); BO.mHeld = MI(BT_HELD); BO.mPalm = MI(BT_PALM); bool spin = false; BO.mLocal = MI(+[](Il2CppObject*, const MethodInfo*) { return (Il2CppObject*)frameTr; });
    il2cpp_runtime_invoke = BoltInvoke; orig_BoltUpdate = [](Il2CppObject* g, const MethodInfo*) { SimBoltUpdate(FLD((FObj*)g, BG_BOLT, FObj*)); };
    for (int straight = 0; straight < 2; straight++) {
        g_net.clear(); g_net.reserve(8); g_actItems.clear(); g_bolted.clear(); M.out.clear(); E.outbox.clear(); g_havePeer = g_haveRemote = true; g_lastRecv = NowSec(); g_mySession = 6; E.peerSession = 5; g_netLevel = g_actLevel = 7;
        for (auto& r : g_myBolt) r = MyBolt(); for (auto& t : g_theirPart) t = TheirPart(); for (auto& h : g_partHold) h = PartHold();
        FObj *b1, *b2, *his = MakeBoltGun(&b1, straight), *mine = MakeBoltGun(&b2, straight), *t1 = FLD(b1, BA_TR, FObj*), *t2 = FLD(b2, BA_TR, FObj*);
        for (int i = 0; i < 2; i++) { g_net.emplace_back(); NetItem& n = g_net.back(); n.id = 4801 + i; n.epoch = 3; n.kind = NK_RIGHT; n.mine = n.heldLocal = i; n.key = (Il2CppObject*)VrbOf(i ? mine : his); }
        { NetItem& n = g_net[0]; n.partsArr = il2cpp_gchandle_new((Il2CppObject*)MkArray({his->go, t1}), false); n.partCount = 2; n.parts.assign(2, NetItem::PartState{}); n.partHash.assign(2, 0); }
        g_bs = {}; g_bs.bolt = b2; g_boltEnds = 0; double said = -1e9; size_t evAt = 0; std::vector<std::pair<double, Ev>> late; bool noPackets = false;
        double lag = -1, lookAt = 0, toldAt = 0; Vec3 curP = {0, 1, 0}; Quat curQ = {0, 0, 0, 1}; std::vector<std::pair<double, HandEntry>> way; std::vector<std::pair<double, Pose>> wayBack;  // 2968: as in partrack.inc
        auto X = [&](FObj* b) { return BoltX((Il2CppObject*)b); };
        auto place = [&](float x) {  // your hand, for the bolt at x of its way
            float u = x < 1 ? x : 1, p = x > 1 ? x - 1 : 0, a = (10 + 60 * u) * 0.0174533f; Vec3 w = straight ? Vec3{0.05f, 1 + 0.03f * u, -0.08f * p} : Vec3{0.05f * cosf(a), 1 + 0.05f * sinf(a), -0.08f * p};
            hand->pos = hp->pos = g_handT[1]->pos = w; const float t = spin ? 60 * u * 0.00872665f : 0; hand->rot = {0, 0, sinf(t), cosf(t)}; };
        auto frame = [&](float x) {
            double now = NowSec(); g_lastRecv = now; place(x); if (lag >= 0) { const float g = 1 - expf(-(float)fmin(now - lookAt, 0.05) * 40); lookAt = now; auto& ps = g_net[0].parts[1]; while (!wayBack.empty() && wayBack[0].first <= now) { const Pose& p = wayBack[0].second; ps.lp = {p.px, p.py, p.pz}, ps.lq = {p.qx, p.qy, p.qz, p.qw}; wayBack.erase(wayBack.begin()); }
                t1->pos = curP = LerpV(curP, ps.lp, g); t1->rot = curQ = QNlerp(curQ, ps.lq, g); while (!way.empty() && way[0].first <= now) { HandEntry e = way[0].second; way.erase(way.begin()); char buf[12 + sizeof(e)]; memcpy(buf, "H3J1", 4); memcpy(buf + 4, &E.peerSession, 4); memcpy(buf + 8, &g_netLevel, 4); memcpy(buf + 12, &e, sizeof(e)); OnPartPacket(buf, sizeof(buf)); } }
            else if (g_net[0].parts[1].have) t1->pos = g_net[0].parts[1].lp, t1->rot = g_net[0].parts[1].lq;  // ApplyParts
            ActionsFrame(now); PartnerFrame(now); BoltFrame(now);
            if (g_myBolt[1].seq && g_myBolt[1].sentAt != said) { said = g_myBolt[1].sentAt; HandEntry e = g_myBolt[1].last; e.id = 4802; if (lag >= 0) way.push_back({now + lag, e}); else if (!noPackets && rand() % 100 >= 30) {
                char buf[12 + sizeof(e)]; memcpy(buf, "H3J1", 4); memcpy(buf + 4, &E.peerSession, 4); memcpy(buf + 8, &g_netLevel, 4); memcpy(buf + 12, &e, sizeof(e)); OnPartPacket(buf, sizeof(buf)); } }
            for (; evAt < E.outbox.size(); evAt++) if (E.outbox[evAt].type == EV_BOLT) late.push_back({now + (lag >= 0 ? lag : 0.12), E.outbox[evAt]});
            for (size_t i = 0; i < late.size();) if (now >= late[i].first) { Ev e = late[i].second; late.erase(late.begin() + (long)i); e.a = e.pad[0] >= 3 ? 4801 : 4802; ApplyEvent(e); } else i++;
            hk_BoltUpdate((Il2CppObject*)CompOf(his->go, &kBoltGun), nullptr); hk_BoltUpdate((Il2CppObject*)CompOf(mine->go, &kBoltGun), nullptr);
            auto& ps = g_net[0].parts[1]; ps.have = true; ps.changed = now; if (lag < 0) ps.lp = t2->pos, ps.lq = t2->rot; else if (now - toldAt >= 0.033) toldAt = now, wayBack.push_back({now + lag, {t2->pos.x, t2->pos.y, t2->pos.z, t2->rot.x, t2->rot.y, t2->rot.z, t2->rot.w}}); usleep(8000); };
        auto run = [&](double secs, float from, float to) { double t0 = NowSec(), t; while ((t = (NowSec() - t0) / secs) < 1) frame(from + (to - from) * (float)t); frame(to); };
        auto grab = [&](float x) { g_boltGrip = false; frame(x); g_boltGrip = true; frame(x); };
        auto cycle = [&](double secs) { grab(0); run(secs / 2, 0, 2.05f); run(secs / 2, 2.05f, 0); g_boltGrip = false; run(0.4, 0, 0); };
        if (!straight) {  // ---- 2968: measured only: the bolt worked and let go, with 0, 40 and 110 ms each way
            for (double l : {0.0, 0.04, 0.11}) for (double secs : {0.25, 0.5}) { lag = l; g_bs.mag = 5; grab(0); run(secs / 2, 0, 2.05f); run(secs / 2, 2.05f, 0); float again = 0, last = t1->pos.z; g_boltGrip = false; const double from = NowSec(); while (NowSec() - from < 0.9) { frame(0); again += fmaxf(0.f, last - t1->pos.z); last = t1->pos.z; }
                printf("  (bolt let go at the front, %.0f ms each way, worked in %.2f s: goes back again by %.0f mm of 80; jumps %d)\n", l * 1000, secs, again * 1000, g_bs.jumps); }
            lag = -1; way.clear(); wayBack.clear(); late.clear(); g_bs.thrown = g_bs.jumps = g_bs.breech = 0; g_bs.chamber = 1; g_bs.mag = 5; g_boltEnds = 0; run(0.3, 0, 0); }
        cycle(0.6); printf("  (bolt%s: thrown out %d, in the chamber %d, left %d, jumps %d, at %.2f)\n", straight ? ", straight handle" : "", g_bs.thrown, g_bs.chamber, g_bs.mag, g_bs.jumps, X(b2));
        const bool once = g_bs.thrown == 1 && g_bs.chamber == 1 && g_bs.mag == 4 && X(b2) == 0;
        if (straight) { check(once && !g_bs.jumps, "...a bolt with a handle that goes straight up: the same (120)"); Kill(his->go); Kill(mine->go); break; }
        check(once, "you work the bolt of the rifle in your friend's hand: one round out, the next one in, shut, in their game (120)");
        check(once && !FLD(b1, BA_PULL, float) && !FLD(b1, BA_LIFT, float) && !g_net[0].mine, "...your copy's own bolt never runs, and the rifle stays theirs (120)");
        check(once && !PartnerHolding(1) && fabsf(t1->pos.z) < 1e-3f && fabsf(t1->rot.z) < 0.02f, "...and here it's shut too, your hand is free (120)");
        int wrong = 0; for (int i = 0; i < 12; i++) { int t = g_bs.thrown, k = g_boltEnds; g_bs.mag = 5; cycle(0.12 + 0.05 * (i % 4)); if (g_bs.thrown != t + 1 || g_boltEnds != k + 2 || g_bs.chamber != 1 || X(b2) != 0) wrong++, printf("  (round %d: thrown %d, ends %d, chamber %d, at %.2f)\n", i, g_bs.thrown - t, g_boltEnds - k, g_bs.chamber, X(b2)); }
        check(!wrong, "...fast, with packets lost: every time counts, and once (120)");
        check(once && !g_bs.jumps, "...and it never slides with its handle down (120)");
        { int t = g_bs.thrown; g_bs.mag = 5; noPackets = true; cycle(0.2); noPackets = false; check(g_bs.thrown == t + 1 && g_bs.chamber == 1 && X(b2) == 0, "...nothing of your hand arrives but the two ends: it still counts (120)"); }
        {   // the last of your hand that arrives has the handle up; then only "shut" does: it stays shut
            int t = g_bs.thrown; g_bs.mag = 5; bool again = false; grab(0); run(0.3, 0, 2.05f); run(0.3, 2.05f, 2.05f); run(0.2, 2.05f, 0.9f); run(0.2, 0.9f, 0.9f); noPackets = true; frame(0);
            for (double t0 = NowSec(), shut = 0; NowSec() - t0 < 0.5;) { frame(0); if (X(b2) == 0) shut = 1; else if (shut) again = true; }
            g_boltGrip = false; run(0.3, 0, 0); noPackets = false;
            check(!again && g_bs.thrown == t + 1 && g_bs.chamber == 1 && X(b2) == 0, "...the last packet is older than its end: shut stays shut, the handle doesn't lift again (120)"); }
        { int t = g_bs.thrown; grab(0); run(0.2, 0, 1); run(0.7, 1, 1); float a1 = X(b2); run(0.2, 1, 1.5f); run(0.7, 1.5f, 1.5f); float a2 = X(b2), sh = t1->pos.z; run(0.2, 1.5f, 0); g_boltGrip = false; run(0.4, 0, 0);
          check(fabsf(a1 - 1) < 0.05f && fabsf(a2 - 1.5f) < 0.05f && X(b2) == 0 && g_bs.thrown == t && g_bs.chamber == 1, "the handle up, held there, halfway back, held there, and shut: theirs goes along, no round is lost (120)");
          check(fabsf(sh + 0.04f) < 0.003f, "...the bolt you see is where your hand is (120)"); }
        { grab(0); run(0.2, 0, 2.05f); g_boltGrip = false; run(0.8, 2.05f, 2.05f); bool open = X(b2) > 1.95f && fabsf(t1->pos.z + 0.08f) < 0.003f; int m = g_bs.mag; grab(2); run(0.2, 2, 0); g_boltGrip = false; run(0.4, 0, 0);
          check(open, "you pull it back and let go: it stays open, for both (120)"); check(open && X(b2) == 0 && g_bs.chamber == 1 && g_bs.mag == m - 1, "...you take hold of it again and shut it: the next round is in (120)"); }
        { int t = g_bs.thrown, k = g_boltEnds; g_bs.held = true; cycle(0.4); g_bs.held = false; run(0.3, 0, 0); check(BO.ok && g_bs.thrown == t && g_boltEnds == k && X(b2) == 0, "their own hand is on the bolt: it goes first, yours does nothing, now or later (120)"); }
        { int t = g_bs.thrown; grab(0); run(0.2, 0, 0); g_bs.held = true; SetBoltX((Il2CppObject*)b2, 1); frame(0); SetBoltX((Il2CppObject*)b2, 2); run(0.1, 0, 0); g_bs.held = false; run(0.3, 0, 0); bool rests = X(b2) == 2; g_boltGrip = false; run(0.4, 0, 0); SetBoltX((Il2CppObject*)b2, 1); frame(0); SetBoltX((Il2CppObject*)b2, 0); run(0.1, 0, 0);
          check(BO.ok && rests && g_bs.thrown == t + 1, "your hand only rests on it: they work it as ever (120)"); }
        {   // their hand comes while yours has it halfway back: yours is off it, theirs has it from there, and only one round goes
            g_bs.mag = 5; int t = g_bs.thrown, k = g_boltEnds; grab(0); run(0.2, 0, 1.5f); run(0.2, 1.5f, 1.5f); g_bs.held = true; run(0.4, 1.5f, 1.5f); bool off = !PartnerHolding(1); float at = X(b2);
            g_boltGrip = false; frame(1.5f); g_boltGrip = true; frame(1.5f); bool shut = !PartnerHolding(1); run(0.2, 1.5f, 0); bool still = fabsf(X(b2) - at) < 0.001f && fabsf(at - 1.5f) < 0.05f;
            SetBoltX((Il2CppObject*)b2, 2); frame(0); SetBoltX((Il2CppObject*)b2, 1); frame(0); SetBoltX((Il2CppObject*)b2, 0); frame(0); g_bs.held = false; g_boltGrip = false; run(0.4, 0, 0);
            check(off, "their own hand comes onto the bolt: yours is off it at once (120)"); check(shut, "...and can't take hold of it while theirs is there (120)");
            check(still && g_bs.thrown == t + 1 && g_boltEnds == k && g_bs.chamber == 1 && X(b2) == 0, "...they go on from where it was: no half stroke of yours comes after, one round out, one in (120)");
            g_bs.mag = 5; t = g_bs.thrown; cycle(0.3); check(g_bs.thrown == t + 1 && X(b2) == 0, "...their hand is off it: yours works it again (120)"); }
        {   // both in the same moment, again and again
            int bad = 0; for (int i = 0; i < 6; i++) { g_bs.mag = 5; int t = g_bs.thrown; g_boltGrip = false; frame(0); if (i & 1) g_bs.held = true; g_boltGrip = true; frame(0); g_bs.held = true; run(0.25, 0, 2.05f); if (g_bs.thrown != t || X(b2) != 0 || PartnerHolding(1)) bad++; g_boltGrip = false; g_bs.held = false; run(0.3, 0, 0); if (g_bs.thrown != t || X(b2) != 0) bad++; }
            check(BO.ok && !bad, "both reach for the bolt in the same moment: theirs has it, yours is off, nothing moves twice (120)"); }
        { g_bs.mag = 0; g_bs.chamber = g_bs.breech = 0; int t = g_bs.thrown, k = g_boltEnds; cycle(0.3); check(g_bs.thrown == t && !g_bs.chamber && g_boltEnds == k + 2 && X(b2) == 0, "an empty rifle: its bolt goes back and shut as well, nothing comes out (120)"); g_bs.chamber = 1; }
        { g_bs.mag = 5; int t = g_bs.thrown; grab(0); run(0.2, 0, 2.f); run(0.1, 2.f, 5.7f); bool on = PartnerHolding(1); run(0.1, 5.7f, 2.f); run(0.3, 2.f, 0); g_boltGrip = false; run(0.4, 0, 0);  // 0.3 m past the end
          check(on && g_bs.thrown == t + 1 && g_bs.chamber == 1 && X(b2) == 0, "a quick hand goes on 30 cm past the end of the bolt's way: it stays on it, and shuts it in the same go (120, 1209)"); }
        {   // they drop it while your hand has the bolt halfway
            g_bs.mag = 5; int t = g_bs.thrown; grab(0); run(0.2, 0, 1.5f); run(0.2, 1.5f, 1.5f); g_net[0].kind = NK_WORLD; g_net[1].heldLocal = false; run(0.5, 1.5f, 0); bool off = !PartnerHolding(1); float at = X(b2);
            g_net[0].kind = NK_RIGHT; g_net[1].heldLocal = true; g_boltGrip = false; run(0.2, 0, 0); g_boltGrip = false; frame(1.5f); g_boltGrip = true; frame(1.5f); run(0.2, 1.5f, 2.05f); run(0.2, 2.05f, 0); g_boltGrip = false; run(0.4, 0, 0);
            check(off && fabsf(at - 1.5f) < 0.05f, "they drop the rifle with the bolt halfway: your hand is off, the bolt stays there (120)"); check(g_bs.thrown == t + 1 && g_bs.chamber == 1 && X(b2) == 0, "...picked up again: you finish it, one round out, one in (120)"); }
        { g_bs.mag = 5; g_bs.stop = 0.5f; grab(0); run(0.2, 0, 2.05f); run(0.2, 2.05f, 0); run(1.2, 0, 0); float at = X(b2); bool shown = fabsf(t1->pos.z + 0.04f) < 0.004f, gave = !g_bolted[4802].engaged; g_boltGrip = false; run(0.4, 0, 0); float after = X(b2); g_bs.stop = 0; run(0.3, 0, 0);
          printf("  (in the way: at %.2f, after %.2f, gave up %d)\n", at, after, gave);
          check(fabsf(at - 1.5f) < 0.02f && fabsf(after - 1.5f) < 0.02f && gave, "a clip is in the way of their bolt: it stops there and isn't pushed at for ever (120)");
          check(shown, "...and yours goes back to where theirs is (120)"); check(BO.ok && fabsf(X(b2) - 1.5f) < 0.02f, "...it doesn't shut by itself when the clip is gone (120)"); }
        {   // 0.48: theirs lies there with its bolt back, you pick it up: it's open for you as well, not only to look at (BOLTTAKEN_OFF)
            g_boltGrip = false; run(0.2, 0, 0); NetItem& n = g_net[0]; ShowBolt((Il2CppObject*)b1, 2); const bool inside = X(b1) == 0; n.mine = true; const int t = g_bs.thrown; BoltFrame(NowSec()); const float x = X(b1), p0 = FLD(b1, BA_PULL0, float); const float z = t1->pos.z; n.mine = false; BoltFrame(NowSec());
            check(inside && fabsf(x - 2) < 0.06f && fabsf(p0 - 1) < 0.06f && g_bs.thrown == t && fabsf(z + 0.08f) < 0.006f, "you pick up their rifle with its bolt back: it's back inside too, so rounds go in (120, 4831)");
            ShowBolt((Il2CppObject*)b1, 0); n.mine = true; BoltFrame(NowSec()); check(X(b1) < 0.06f, "...and one that's shut is shut (120, 4832)"); n.mine = false; }
        {   // ---- 5921 to 5925
            g_boltGrip = false; run(0.2, 0, 0); SetBoltX((Il2CppObject*)b2, 1); frame(0); SetBoltX((Il2CppObject*)b2, 0); run(0.4, 0, 0); g_bs.mag = 5; g_bs.breech = 0; g_bs.chamber = 1; g_boltEnds = 0; spin = true; const int t = g_bs.thrown; auto seen = [&] { return 2 * asinf(t1->rot.z) * 57.29578f / 60; }; float worst = 0, step = 0, was = 0; int low = 0;
            grab(0); for (float x : {0.25f, 0.5f, 0.75f, 0.5f, 0.25f}) { run(0.15, x, x); worst = fmaxf(worst, fabsf(seen() - x)); }
            printf("  (the handle where the hand is, off by %.2f of its way at most)\n", worst);
            check(worst < 0.03f, "you turn the handle of their bolt: it's where your hand is all the way up, and down again (120, 5921)");
            run(0.1, 0, 0); was = seen(); for (int i = 1; i <= 60; i++) frame(i / 60.f), step = fmaxf(step, fabsf(seen() - was)), was = seen(); run(0.1, 1, 1);
            printf("  (the biggest step of the handle in one picture: %.2f of its way)\n", step);
            check(step < 0.12f && fabsf(seen() - 1) < 0.03f, "...it never jumps up or down (120, 5922)");
            run(0.1, 0, 0); frame(0); g_bs.chamber = 1; g_bs.breech = 0; g_bs.mag = 5; frame(2.0f); const float at1 = seen(), z1 = t1->pos.z; for (int i = 0; i < 12; i++) frame(2.0f), low += t1->pos.z < -0.002f && seen() < 0.95f; const float z2 = t1->pos.z;
            printf("  (a hand that's back in one picture: the handle at %.2f, pulled %.0f mm; then %.0f mm)\n", at1, z1 * -1000, z2 * -1000);
            check(at1 < 0.99f && z1 > -0.03f && !low && z2 < -0.078f, "...a very quick hand: no faster than the game moves a bolt, and first up, then back (120, 5923)");
            run(0.2, 2, 0); g_boltGrip = false; run(0.4, 0, 0); check(g_bs.thrown == t + 1 && g_bs.chamber == 1 && X(b2) == 0, "...and in their game it was worked once (120, 5924)"); spin = false; hand->rot = {0, 0, 0, 1}; }
        g_boltGrip = false; Kill(his->go); Kill(mine->go);
    }
    g_net.clear(); g_actItems.clear(); g_bolted.clear(); M.out.clear(); E.outbox.clear(); for (auto& t : g_theirPart) t = TheirPart(); for (auto& r : g_myBolt) r = MyBolt();
    il2cpp_runtime_invoke = wasInvoke; orig_BoltUpdate = origWas; PT = ptWas; AC = acWas; BO = boWas; g_netPlayer = playerWas; IT.offHoldInteractable = holdIn; g_netLevel = levelWas; hand->go = goWas; hand->pos = handWas; g_handT[1]->pos = htWas; g_held[0] = held0; g_held[1] = held1;
    FLD(hand, 0x30, FObj*) = nullptr; FLD(hand, 0x38, FObj*) = nullptr;
}
