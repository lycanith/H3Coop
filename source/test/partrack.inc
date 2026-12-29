// Part of "units": the friend's break action pushed shut, their slide racked (120, src/partrack.inc)
static FClass kRackH{"CyclicBoltHandle"}, kCoach2{"BreachLoadingFirearm"};
enum { RT_MOVE = 1951, RT_DRAW, RT_ANIM, RT_GRIP, RT_SET, RT_TIMER, RT_LOCKED, RT_LOCK, RT_GETANG, RT_SETANG };
enum { RH_GUN = 0x20, RH_BOLT = 0x28, RH_REF = 0x30, RH_MAX = 0x38, RH_DIR = 0x3c, RH_SCALE = 0x48, RH_TYPE = 0x4c, RH_POINTS = 0x50, RH_ANIM = 0x58, RH_POS = 0x60, RH_VEL = 0x64, RH_HELD = 0x68,
       RH_ADIR = 0x6c, RB_LEN = 0x20, RB_POS = 0x24, RB_VEL = 0x28, RB_ACC = 0x2c, RB_MAIN = 0x34, RB_BUF = 0x35, RB_ANIM = 0x38, RA_TR = 0x20, RA_CUSTOM = 0x28, RA_START = 0x2c, RG_BOLTS = 0x70, RG_HANDS = 0x38 };
struct RackSim { FObj* bolt = nullptr; int chamber = 1, breech = 0, mag = 5, thrown = 0; bool locked = false; };  // a bolt as the game's: moving it takes rounds out and feeds them
static RackSim g_rs; static int g_copyMoved = 0; static bool g_rackGrip = false; static float g_coachAng = 0; static int g_latched = 0;
static void SimMove(float to) {
    RackSim& s = g_rs; float &p = FLD(s.bolt, RB_POS, float), was = p; to = to < 0 ? 0 : to > 1 ? 1 : to;
    if (s.locked && to > was) return;                                           // a pump's lock
    if (to < was && s.mag == 0 && !s.breech && was >= 0.9f && to < 0.9f) to = 0.9f;  // the catch over an empty magazine
    if (to > was) { if (was <= 0 && s.chamber) s.chamber = 0, s.breech = 1; if (s.breech && was < 0.85f && to >= 0.85f) s.breech = 0, s.thrown++; }
    else { if (was > 0.7f && to <= 0.7f && !s.breech && s.mag > 0) s.breech = 1, s.mag--; if (to <= 0 && was > 0) s.chamber = s.breech, s.breech = 0; }
    p = to;
}
#include <algorithm>
#include <set>
static FClass kBarCol{"BoxCollider"}; static std::set<std::pair<void*, void*>> g_barLets;
static FClass kBarrelPoint{"GrabPoint"}; static bool g_barrelHeld = false, g_shellIn = false; static FObj* g_rackLook = nullptr;  // what your fingers are shown on
static decltype(il2cpp_runtime_invoke) g_rackWas = nullptr;
static bool g_pcButton = false; static void* g_pcId[2] = {}; static float g_pcPose[2] = {-1, -1};  // looking into the chamber: B, the pose of the press and of the touch
static Il2CppObject* RackInvoke(const MethodInfo* m, void* self, void** a, Il2CppObject** exc) {
    static struct { void* k; void* mon; union { bool v; float f; }; } box = {}; FObj* o = (FObj*)self; *exc = nullptr;
    if (m == RK.mMove) { if (o == g_rs.bolt) SimMove(*(float*)a[0]); else g_copyMoved++; return nullptr; }
    if (m == RK.mDraw) { FObj* an = FLD(o, RB_ANIM, FObj*); Vec3 s = FLD(an, RA_START, Vec3); FLD(an, RA_TR, FObj*)->pos = {s.x, s.y, s.z - FLD(o, RB_LEN, float) * FLD(o, RB_POS, float)}; return nullptr; }
    if (m == PT.mGrip) { box.f = 0; box.v = g_rackGrip && o == g_hand[1]; return (Il2CppObject*)&box; }
    if (m == PT.mSetGrab) { g_rackLook = (FObj*)a[0]; return nullptr; }
    if (m == PT.mTimerSet) return nullptr;
    if (PC2.mBlend && m == PC2.mBlend) { (a[0] == g_pcId[0] ? g_pcPose[0] : g_pcPose[1]) = *(float*)a[1]; return nullptr; }
    if (PC2.mBlend && m == MG.mButton) { box.f = 0; box.v = g_pcButton && *(int*)a[0] == 1 && *(int*)a[1] == 1; return (Il2CppObject*)&box; }
    if (BX.mIsTrigger && m == BX.mIsTrigger) { box.f = 0; box.v = FLD(o, 0x20, bool); return (Il2CppObject*)&box; }
    if (BX.mIsTrigger && m == BL.mIgnore) { std::pair<void*, void*> k(a[0], a[1]); if (*(bool*)a[2]) g_barLets.insert(k); else g_barLets.erase(k); return nullptr; }
    if (m == BX.mHeld) { box.f = 0; box.v = g_barrelHeld; return (Il2CppObject*)&box; }
    if (m == BX.mInserting) { box.f = 0; box.v = g_shellIn; return (Il2CppObject*)&box; }
    if (m == AC.mLocked) { box.f = 0; box.v = !FLD(o, 0x40, bool); return (Il2CppObject*)&box; }
    if (m == AC.mLock) { FLD(o, 0x40, bool) = false; return nullptr; }
    if (m == AC.mGetAngle) { box.f = g_coachAng; return (Il2CppObject*)&box; }
    if (m == AC.mSetAngle) { g_coachAng = *(float*)a[0]; return nullptr; }
    return g_rackWas(m, self, a, exc);
}
static FObj* MakeSlideGun(FObj** bolt, FObj** handle, FObj** slide) {
    FObj *st = MakeItem("Item_SlideGun", {0, 0.9f, 0}, 0), *g = CompOf(st->go, &kFirearm), *c = New(&kObj), *b = New(&kObj), *an = New(&kObj), *t = New(&kGO), *gp = New(&kObj), *h = New(&kRackH), *p = New(&kObj), *none = New(&kObj);
    t->pos = {0, 1, 0}; FLD(g, RG_BOLTS, FObj*) = c; FLD(c, 0x20, FObj*) = b; FLD(b, RB_LEN, float) = 0.05f; FLD(b, RB_MAIN, bool) = true; FLD(b, RB_ANIM, FObj*) = an;
    FLD(an, RA_TR, FObj*) = t; FLD(an, RA_START, Vec3) = t->pos; h->go = st->go; st->go->comps.push_back(h); FLD(h, RH_GUN, FObj*) = g; FLD(h, RH_REF, FObj*) = st->go;
    FLD(h, RH_DIR, Vec3) = FLD(h, RH_ADIR, Vec3) = {0, 0, -1}; FLD(h, RH_SCALE, float) = 1; gp->go = t; FLD(p, 0x20, FObj*) = gp; FLD(h, RH_POINTS, void*) = MkArray({p}); FLD(h, RH_ANIM, FObj*) = none;
    *bolt = b; *handle = h; *slide = t; return st;
}
static void RrSetup(); static void RrBreech(FObj* b);  // rackrounds.inc
static void PartRackTest(const std::function<void(bool, const char*)>& check) {
    auto ptWas = PT; auto acWas = AC; auto rkWas = RK; auto wasInvoke = il2cpp_runtime_invoke; g_rackWas = wasInvoke; auto selfWas = NA.SelfLoading; Il2CppObject* playerWas = g_netPlayer; size_t holdIn = IT.offHoldInteractable;
    FObj *hand = g_hand[1], *hp = New(&kTr), *an = New(&kObj), *goWas = hand->go; Vec3 handWas = hand->pos, htWas = g_handT[1]->pos; uint32_t levelWas = g_netLevel; auto held0 = g_held[0], held1 = g_held[1];
    PT.tried = PT.ok = true; PT.offHover = 0x30; PT.offAnimator = 0x38; PT.offOnGp = 0x20; PT.offNoGrab = 0x60; PT.mGrip = MI(RT_GRIP); PT.mTrigger = nullptr; PT.mSetGrab = MI(RT_SET); PT.mTimerSet = MI(RT_TIMER);
    IT.offHoldInteractable = O_HOLD_IN; g_netPlayer = (Il2CppObject*)g_player; hand->go = nullptr; hand->rot = {0, 0, 0, 1}; FLD(hand, 0x30, FObj*) = hp; FLD(hand, 0x38, FObj*) = an; Drop(0); Drop(1);
    NA.SelfLoading = (Il2CppClass*)&kFirearm; AC = ActApi(); AC.tried = AC.hingeOk = true; AC.gunType = (Il2CppObject*)&kCoach2; AC.offHinge = 0x30; AC.offBarrel = 0x20; AC.offBarrels = 0x38; AC.offOne = 0x28; AC.offMany = 0x30;
    AC.mLocked = MI(RT_LOCKED); AC.mLock = MI(RT_LOCK); AC.mGetAngle = MI(RT_GETANG); AC.mSetAngle = MI(RT_SETANG); AC.mUnlock = MI(RT_LOCK + 100);
    PC2.tried = true; RK = RackApi(); RK.offMuzzle = 0x20; RK.barrelOk = !getenv("BARRELSHUT_OFF"); RK.ok = !getenv("RACK_OFF"); RK.handleType = (Il2CppObject*)&kRackH;
    RK.hGun = RH_GUN; RK.hBolt = RH_BOLT; RK.hRef = RH_REF; RK.hMax = RH_MAX; RK.hDir = RH_DIR; RK.hScale = RH_SCALE; RK.hType = RH_TYPE; RK.hPoints = RH_POINTS; RK.hAnim = RH_ANIM; RK.hPos = RH_POS; RK.hVel = RH_VEL; RK.hHeld = RH_HELD; RK.hAnimDir = RH_ADIR;
    RK.gpGrab = 0x20; RK.gpHands = RG_HANDS; RK.gBolts = RG_BOLTS; RK.cOne = 0x20; RK.cMany = 0x28; RK.bLen = RB_LEN; RK.bPos = RB_POS; RK.bVel = RB_VEL; RK.bAcc = RB_ACC; RK.bMain = RB_MAIN; RK.bBuffer = RB_BUF; RK.bAnim = RB_ANIM;
    RK.aTr = RA_TR; RK.aCustom = RA_CUSTOM; RK.aStart = RA_START; RK.mMove = MI(RT_MOVE); RK.mDraw = MI(RT_DRAW); RK.mAnim = MI(RT_ANIM);
    il2cpp_runtime_invoke = RackInvoke; auto origWas = orig_SelfUpdate;
    orig_SelfUpdate = [](Il2CppObject* g, const MethodInfo*) { FObj* b = FLD(FLD((FObj*)g, RG_BOLTS, FObj*), 0x20, FObj*); if (b == g_rs.bolt && FLD(b, RB_MAIN, bool)) { float p = FLD(b, RB_POS, float); if (p > 0) SimMove(p - 0.3f); } };
    g_net.clear(); g_net.reserve(8); g_actItems.clear(); g_racked.clear(); M.out.clear(); E.outbox.clear(); g_havePeer = g_haveRemote = true; g_lastRecv = NowSec(); g_mySession = 6; E.peerSession = 5; g_netLevel = g_actLevel = 7;
    for (auto& r : g_myRack) r = MyRack(); for (auto& t : g_theirPart) t = TheirPart(); for (auto& h : g_partHold) h = PartHold();
    auto two = [&](uint32_t id, FObj* his, FObj* mine) { g_net.clear(); g_net.emplace_back(); NetItem& a = g_net.back(); a.id = id; a.epoch = 3; a.kind = NK_RIGHT; a.key = (Il2CppObject*)VrbOf(his);
        g_net.emplace_back(); NetItem& c = g_net.back(); c.id = id + 1; c.epoch = 3; c.kind = NK_RIGHT; c.mine = c.heldLocal = true; c.key = (Il2CppObject*)VrbOf(mine); };
    // ==== the slide ====
    FObj *b1, *h1, *s1, *b2, *h2, *s2, *his = MakeSlideGun(&b1, &h1, &s1), *mine = MakeSlideGun(&b2, &h2, &s2); two(4601, his, mine); g_rs = {}; g_rs.bolt = b2; g_racks = 0; g_copyMoved = 0;
    { NetItem& n = g_net[0]; n.partsArr = il2cpp_gchandle_new((Il2CppObject*)MkArray({his->go, s1}), false); n.partCount = 2; n.parts.assign(2, NetItem::PartState{}); n.partHash.assign(2, 0); }
    { FObj *ms = New(&kObj), *bs = New(&kObj); FLD(ms, 0x20, float) = 0.1f; FLD(ms, 0x24, float) = 0.09f; FLD(ms, 0x28, float) = 600; RK.sFull = 0x20; RK.sIdle = 0x24; RK.sK = 0x28; RK.gpForce = 0x30;  // a pistol's: 300 g, 6 N shut, 36 N at the back
      RK.bKg = 0x40; RK.bMainS = 0x48; RK.bBufS = 0x50; RK.bBufLen = 0x58; RK.bRubs = 0x5c; RK.bFric = 0x60; RK.bStic = 0x64; FLD(b1, 0x40, float) = 300; FLD(b1, 0x48, FObj*) = ms; FLD(b1, 0x50, FObj*) = bs; FLD(((FObj**)((char*)FLD(h1, RH_POINTS, void*) + 0x20))[0], 0x30, float) = 1; }
    double said = -1e9, ownSaid = -1e9; int loss = 30; bool ownLost = false; size_t evAt = 0; std::vector<std::pair<double, Ev>> late; bool noPackets = false;
    double lag = -1, lookAt = 0, toldAt = 0; Vec3 cur = {0, 1, 0}; std::vector<std::pair<double, HandEntry>> way; std::vector<std::pair<double, Vec3>> wayBack;  // 2965: s, each way; below 0: as the checks before it want it
    auto frame = [&](float back) {  // your hand `back` m behind the slide's place
        double now = NowSec(); g_lastRecv = now; hand->pos = hp->pos = g_handT[1]->pos = {0, 1.02f, -back};
        if (lag >= 0) { const float g = 1 - expf(-(float)fmin(now - lookAt, 0.05) * 40); lookAt = now; while (!wayBack.empty() && wayBack[0].first <= now) g_net[0].parts[1].lp = wayBack[0].second, wayBack.erase(wayBack.begin()); cur = LerpV(cur, g_net[0].parts[1].lp, g); s1->pos = cur;
            while (!way.empty() && way[0].first <= now) { HandEntry e = way[0].second; way.erase(way.begin()); char buf[12 + sizeof(e)]; memcpy(buf, "H3J1", 4); memcpy(buf + 4, &E.peerSession, 4); memcpy(buf + 8, &g_netLevel, 4); memcpy(buf + 12, &e, sizeof(e)); OnPartPacket(buf, sizeof(buf)); } }
        else if (g_net[0].parts.size() > 1 && g_net[0].parts[1].have) s1->pos = g_net[0].parts[1].lp;  // ApplyParts: before them in every frame
        ActionsFrame(now); PartnerFrame(now);
        for (int h = 0; h < 2; h++) if (g_myRack[h].seq && g_myRack[h].sentAt != said && h == 1) { said = g_myRack[h].sentAt; HandEntry e = g_myRack[h].last; e.id = 4602; if (lag >= 0) way.push_back({now + lag, e}); else if (!noPackets && rand() % 100 >= loss) {
            char buf[12 + sizeof(e)]; memcpy(buf, "H3J1", 4); memcpy(buf + 4, &E.peerSession, 4); memcpy(buf + 8, &g_netLevel, 4); memcpy(buf + 12, &e, sizeof(e)); OnPartPacket(buf, sizeof(buf)); } }
        if (auto o = g_ownSaid.find(4602); o != g_ownSaid.end() && o->second.sentAt != ownSaid) { ownSaid = o->second.sentAt; HandEntry e = o->second.last; e.id = 4601; if (!ownLost && rand() % 100 >= loss) {
            char buf[12 + sizeof(e)]; memcpy(buf, "H3J1", 4); memcpy(buf + 4, &E.peerSession, 4); memcpy(buf + 8, &g_netLevel, 4); memcpy(buf + 12, &e, sizeof(e)); OnPartPacket(buf, sizeof(buf)); } }
        for (; evAt < E.outbox.size(); evAt++) if (E.outbox[evAt].type == EV_RACK) late.push_back({now + (lag >= 0 ? lag : 0.12), E.outbox[evAt]});
        for (size_t i = 0; i < late.size();) if (now >= late[i].first) { Ev e = late[i].second; late.erase(late.begin() + (long)i); e.a = 4602; ApplyEvent(e); } else i++;
        hk_SelfUpdate((Il2CppObject*)CompOf(his->go, &kFirearm), nullptr); hk_SelfUpdate((Il2CppObject*)CompOf(mine->go, &kFirearm), nullptr);
        if (lag >= 0) { g_net[0].parts[1].changed = now; if (now - toldAt >= 0.033) toldAt = now, wayBack.push_back({now + lag, {0, 1, -0.05f * FLD(b2, RB_POS, float)}}); }
        else if (g_net[0].parts.size() > 1) { auto& ps = g_net[0].parts[1]; ps.have = true; ps.changed = now; ps.lp = {0, 1, -0.05f * FLD(b2, RB_POS, float)}; }  // their game says where it is
        usleep(8000); };
    auto run = [&](double secs, float from, float to) { double t0 = NowSec(), t; while ((t = (NowSec() - t0) / secs) < 1) frame(from + (to - from) * (float)t); frame(to); };
    auto rack = [&](double secs) { g_rackGrip = false; frame(0); g_rackGrip = true; frame(0); run(secs / 2, 0, 0.055f); run(secs / 2, 0.055f, 0); g_rackGrip = false; run(0.45, 0, 0); };
    rack(0.5); printf("  (racked: thrown out %d, in the chamber %d, left %d)\n", g_rs.thrown, g_rs.chamber, g_rs.mag);
    check(g_rs.thrown == 1 && g_rs.chamber == 1 && g_rs.mag == 4 && FLD(b2, RB_POS, float) == 0, "you rack the slide of the gun in your friend's hand: one round out, the next one in, in their game (120)");
    check(!g_copyMoved && FLD(b1, RB_POS, float) == 0 && !g_net[0].mine, "...your copy's own bolt never runs, and the gun stays theirs (120)");
    check(FLD(b2, RB_MAIN, bool), "...its spring works again (120)");
    int wrong = 0; for (int i = 0; i < 12; i++) { int t = g_rs.thrown, k = g_racks; g_rs.mag = 5; rack(0.06 + 0.03 * (i % 4)); wrong += g_rs.thrown != t + 1 || g_racks != k + 1 || g_rs.chamber != 1; }
    check(wrong == 0 && g_racks > 0, "...fast, with packets lost: every rack counts, and once (120)");
    { int t = g_rs.thrown; g_rs.mag = 5; noPackets = true; rack(0.1); noPackets = false; check(g_rs.thrown == t + 1 && g_rs.chamber == 1, "...nothing of your hand arrives but \"all the way back\": it still counts (120)"); }
    { int t = g_rs.thrown; g_rackGrip = false; frame(0); g_rackGrip = true; frame(0); run(0.2, 0, 0.02f); run(0.15, 0.02f, 0.02f); float at = FLD(b2, RB_POS, float), sh = s1->pos.z; run(0.1, 0.02f, 0); g_rackGrip = false; run(0.4, 0, 0);
      check(fabsf(at - 0.4f) < 0.06f && g_rs.thrown == t && g_rs.chamber == 1, "you pull it a little and hold it there: theirs stands there too, no round is lost (120)");
      check(fabsf(sh + 0.02f) < 0.003f && fabsf(s1->pos.z) < 1e-4f, "...the slide you see follows your hand at once, and is back in its place after (120)"); }
    {   // 5424, 5425: B behind the slide: the game's own look into the chamber, seen by the one who does it as well (PRESSCHECK_OFF)
      const auto pcWas = PC2; const auto mgWas = MG; FObj *pt = ((FObj**)((char*)FLD(h1, RH_POINTS, void*) + 0x20))[0], *id1 = New(&kObj), *id2 = New(&kObj), *in = New(&kObj); PC2 = {}; PC2.tried = PC2.ok = true; PC2.can = 0x40; PC2.mm = 0x44; PC2.reach = 0x48; PC2.press = 0x4c; PC2.hasMid = 0x50; PC2.midAt = 0x54; PC2.midId = 0x58; PC2.touchId = 0x60; PC2.pressId = 0x68; PC2.mBlend = MI(RT_LOCK + 200);
      MG.tried = true; MG.inputType = (Il2CppObject*)&kObj; MG.mButton = MI(RT_LOCK + 201); MG.input = il2cpp_gchandle_new((Il2CppObject*)in, false); FLD(pt, 0x40, bool) = true; FLD(pt, 0x44, float) = 10; FLD(pt, 0x48, float) = FLD(pt, 0x4c, float) = 0.05f; FLD(pt, 0x60, FObj*) = id2; FLD(pt, 0x68, FObj*) = id1; g_pcId[0] = id1; g_pcId[1] = id2;
      const int t = g_rs.thrown; g_rackGrip = false; frame(0); g_rackGrip = true; frame(0); run(0.1, 0, 0); const float before = -s1->pos.z; g_pcButton = true; run(0.3, 0, 0); const float in1 = -s1->pos.z, p1 = g_pcPose[0], q1 = g_pcPose[1]; g_pcButton = false; run(0.4, 0, 0); const float out = -s1->pos.z;
      g_pcButton = true; run(0.2, 0, 0); g_rackGrip = false; run(0.4, 0, 0); g_pcButton = false; const float gone = -s1->pos.z, p2 = g_pcPose[0], q2 = g_pcPose[1];
      printf("  (a look into the chamber: the slide %.1f mm back, B held %.1f with the finger at %.2f and %.2f, let go %.1f; your hand off it with B down %.1f, the finger %.2f and %.2f)\n", before * 1000, in1 * 1000, p1, q1, out * 1000, gone * 1000, p2, q2);
      check(fabsf(before) < 5e-4f && fabsf(in1 - 0.01f) < 5e-4f && p1 > 0.95f && q1 > 0.95f && fabsf(out) < 5e-4f, "5424: B behind your friend's slide: you see it go back by a centimetre too, and your finger press (120)");
      check(fabsf(gone) < 5e-4f && p2 == 0 && q2 == 0 && g_rs.thrown == t, "5425: ...your hand off it: shut, the finger is as before, no round is lost (120)");
      FreeHandle(MG.input); MG = mgWas; PC2 = pcWas; }
    { int t = g_rs.thrown, k = g_racks; FLD(h2, RH_HELD, bool) = true; rack(0.4); FLD(h2, RH_HELD, bool) = false; run(0.3, 0, 0); check(RK.ok && g_rs.thrown == t && g_racks == k, "their own hand is on the slide: it goes first, yours does nothing, now or later (120)"); }
    { int t = g_rs.thrown; g_rackGrip = false; frame(0); g_rackGrip = true; frame(0); run(0.2, 0, 0); FLD(b2, RB_POS, float) = 0; SimMove(1.f); run(0.2, 0, 0); g_rackGrip = false; run(0.4, 0, 0); check(g_rs.thrown == t + 1 && g_rs.chamber == 1 && RK.ok, "your hand only lies on it and they fire: it cycles as ever (120)"); }
    { g_rs.locked = true; g_rs.mag = 5; int t = g_rs.thrown; g_rackGrip = false; frame(0); g_rackGrip = true; frame(0); run(0.2, 0, 0.05f); run(1.0, 0.05f, 0.05f); bool still = fabsf(s1->pos.z) < 1e-3f && g_myRack[1].stuck; g_rackGrip = false; run(0.4, 0, 0); g_rs.locked = false;
      check(still && g_rs.thrown == t, "a pump that's locked: it doesn't move for them, and yours goes back too (120)"); }
    { g_rs.mag = 0; int t = g_rs.thrown; rack(0.3); float at = FLD(b2, RB_POS, float); check(g_rs.thrown == t + 1 && fabsf(at - 0.9f) < 0.01f, "the last round is racked out: the slide stays caught at the back (120)");
      int k = g_racks; g_rs.mag = 3; hand->pos.z = -0.045f; g_rackGrip = false; frame(0.045f); g_rackGrip = true; frame(0.045f); run(0.2, 0.045f, 0.045f); bool calm = g_racks == k; run(0.1, 0.045f, 0.052f); g_rackGrip = false; run(0.4, 0.052f, 0.052f);
      check(RK.ok && calm && FLD(b2, RB_POS, float) == 0 && g_rs.chamber == 1 && g_rs.mag == 2, "...a new magazine, you pull it back a bit and let go: it runs forward with a round (120)"); }
    // ==== 1200: the force of it (RACKSPRING_OFF): the slide stays behind the hand, and the hand may go on past the end ====
    { RK.feel = !getenv("RACKSPRING_OFF"); g_rs.mag = 5; g_rs.chamber = 1; g_rs.breech = 0; FLD(b2, RB_POS, float) = 0; int t = g_rs.thrown, k = g_racks; g_rackGrip = false; run(0.3, 0, 0); g_rackGrip = true; frame(0);
      run(0.3, 0, 0.03f); run(0.25, 0.03f, 0.03f); const float mid = -s1->pos.z; run(0.08, 0.03f, 0.3f); run(0.1, 0.3f, 0.3f); const bool on = PartnerHolding(1); const float end = -s1->pos.z; run(0.15, 0.3f, 0); run(0.2, 0, 0); g_rackGrip = false; run(0.4, 0, 0);
      printf("  (the hand 30 mm back: the slide %.0f mm; the hand 300 mm back: %.0f mm, still on it %d)\n", mid * 1000, end * 1000, on);
      check(mid > 0.005f && mid < 0.022f, "their slide pulls back at your hand: it stays behind it, as on your own gun (120, 1200)");
      check(on && fabsf(end - 0.05f) < 0.002f && g_rs.thrown == t + 1 && g_racks == k + 1 && g_rs.chamber == 1, "...your hand goes on 25 cm past the end: it stays on the slide, and that counts once (120, 1201)");
      // ==== 2965-2967: SLIDELEFT_OFF ====
      { const double lags[3] = {0, 0.04, 0.11}; bool once = true, quick = true, caught = true;
        for (double l : lags) for (int empty = 0; empty < 2; empty++) {
            lag = l; g_rs.mag = empty ? 0 : 5; g_rs.chamber = 1; g_rs.breech = 0; FLD(b2, RB_POS, float) = 0; g_rackGrip = false; run(0.9, 0, 0); g_rackGrip = true; frame(0); run(0.2, 0, 0.12f); run(0.05, 0.12f, 0.12f); g_rackGrip = false;
            float last = -s1->pos.z, again = 0, step = 0; double from = NowSec(), front = -1; while (NowSec() - from < 1.0) { frame(0.12f); const float x = -s1->pos.z; again += fmaxf(0.f, x - last); step = fmaxf(step, x - last); last = x; if (front < 0 && x < 0.003f) front = NowSec() - from; }
            printf("  (slide let go at the back, %.0f ms each way%s: goes back again by %.0f mm, %.0f mm in a picture at most; in front after %.0f ms; ends at %.0f mm, theirs %.0f)\n", l * 1000, empty ? ", no round left" : "", again * 1000, step * 1000, front * 1000, last * 1000, FLD(b2, RB_POS, float) * 50);
            if (!empty) once &= again < 0.004f && fabsf(last) < 0.001f, quick &= front >= 0 && front < 0.09; else caught &= fabsf(last - 0.045f) < 0.002f && step < 0.02f; }
        lag = -1; way.clear(); wayBack.clear(); late.clear(); g_rs.mag = 5; g_rs.chamber = 1; g_rs.breech = 0; FLD(b2, RB_POS, float) = 0; g_rackGrip = false; run(0.5, 0, 0);
        check(once, "2965: you rack your friend's slide and let go: you see it go back once, not a second time when word of theirs comes"); check(quick, "2966: ...it runs forward at once, however far away they are"); check(caught, "2967: ...theirs is caught at the back: yours goes there too, evenly"); }
      RK.feel = false; }
    {   // 3439: a real pull at it feeds the rounds seen on it (RACKROUNDS_OFF)
        auto naWas = NA; auto rdWas = RD; auto boWas = BO; auto uWas = U.rendererType; auto castWas = g_mSphereCast; RrSetup(); RD.mLength = nullptr; RrBreech(b1); NetItem& n = g_net[0]; auto mirWas = n.mirror; n.mirror.assign(2, NetItem::Mirror{});
        auto& m = n.mirror[0]; m.on = true; m.def = DefHashCached((Il2CppObject*)g_roundDef); m.at = NowSec(); m.rel = {0, 0, 0.1f, 0, 0, 0, 1}; g_rs.mag = 5; g_rs.chamber = 1; g_rs.breech = 0; FLD(b2, RB_POS, float) = 0; RoundsForget(); g_rackGrip = false; run(0.2, 0, 0); g_rackGrip = true; frame(0);
        run(0.15, 0, 0.025f); const bool rides = g_lead[1].on && g_lead[1].r.st == RR_ON; run(0.15, 0.025f, 0.055f); const bool flies = g_fly.size() == 1; run(0.2, 0.055f, 0); g_rackGrip = false; run(0.4, 0, 0);
        check(rides && flies && g_fly.size() == 1, "3439: your hand on their slide: the round on it goes along, and is thrown once at the back (120, RACKROUNDS_OFF)"); RoundsForget(); n.mirror = mirWas; NA = naWas; RD = rdWas; BO = boWas; U.rendererType = uWas; g_mSphereCast = castWas; }
    // ==== one racks at a time: their gun gets a second handle (a charging handle, 0.3 m further back) on the same bolt ====
    { auto second = [](FObj* st, FObj* h1) { FObj *h = New(&kRackH), *gp = New(&kObj), *p = New(&kObj), *t = New(&kGO), *none = New(&kObj); memcpy((char*)h + RH_GUN, (char*)h1 + RH_GUN, RH_POS - RH_GUN); h->go = st->go; st->go->comps.push_back(h);
          t->pos = {0, 1, -0.3f}; gp->go = t; FLD(p, 0x20, FObj*) = gp; FLD(h, RH_POINTS, void*) = MkArray({p}); FLD(h, RH_ANIM, FObj*) = none; return gp; };
      FObj *far2 = second(mine, h2); second(his, h1); for (auto& o : g_ownHandles) ForgetHandles(o.second); g_ownHandles.clear(); g_rs.mag = 5; g_rs.chamber = 1; g_rs.breech = 0; FLD(b2, RB_POS, float) = 0;
      auto grab = [&](bool on) { FLD(far2, RG_HANDS, void*) = on ? MkList({hand}) : nullptr; };  // their hand, on the other handle; `isHeld` of the first stays false
      int t = g_rs.thrown, k = g_racks; grab(true); g_rackGrip = false; run(0.4, 0, 0); g_rackGrip = true; frame(0); bool none = !PartnerHolding(1); run(0.2, 0, 0.055f); none &= !PartnerHolding(1) && g_myRack[1].gun == 0; run(0.2, 0.055f, 0); g_rackGrip = false; grab(false); run(0.5, 0, 0);
      check(none && g_rs.thrown == t && g_racks == k, "their hand is on another handle of it: yours doesn't even take hold of the slide (120, RACKONE_OFF)");
      rack(0.4); check(g_rs.thrown == t + 1 && g_rs.chamber == 1 && g_racks == k + 1, "...they let go of it: you can rack it again (120)");
      t = g_rs.thrown, k = g_racks; g_rackGrip = false; frame(0); g_rackGrip = true; frame(0); bool had = PartnerHolding(1); run(0.2, 0, 0.02f); grab(true); SimMove(0); run(0.4, 0.02f, 0.03f); bool off = !PartnerHolding(1); float at = FLD(b2, RB_POS, float); grab(false); run(0.3, 0.03f, 0.055f); g_rackGrip = false; run(0.5, 0, 0);
      check(had && off && at == 0 && g_rs.thrown == t && g_racks == k && g_rs.chamber == 1, "you're halfway, they take the other handle: your hand comes off and no half stroke counts, also after they let go (120, RACKONE_OFF)");
      // the same with nothing of their hand told: their game alone decides, and what comes late does nothing
      ownLost = true; t = g_rs.thrown, k = g_racks; g_rackGrip = false; run(0.7, 0, 0); g_rackGrip = true; frame(0); run(0.1, 0, 0.01f); grab(true); SimMove(0); run(0.1, 0.01f, 0.055f); grab(false); run(0.4, 0.055f, 0.055f); g_rackGrip = false; run(0.5, 0, 0); ownLost = false;
      check(g_rs.thrown == t && g_racks == k && g_rs.chamber == 1 && FLD(b2, RB_POS, float) == 0, "...their game never got to tell it: your pull of that hold still does nothing there, now or later (120, RACKONE_OFF)");
      t = g_rs.thrown; rack(0.4); check(g_rs.thrown == t + 1 && g_rs.chamber == 1, "...your next one counts (120)");
      g_rs.locked = true; k = g_racks; rack(0.2); g_rs.locked = false; run(0.3, 0, 0); check(g_racks == k && FLD(b2, RB_POS, float) == 0 && g_rs.chamber == 1, "a quick pull at a locked pump isn't counted as a rack (120)"); }
    // ==== the break action ====
    g_rackGrip = false; frame(0.5f); g_net.clear(); g_racked.clear(); g_actItems.clear(); M.out.clear();
    auto coach = [&](FObj** hinge, FObj** barrel, FObj** muzzle) { FObj *st = MakeItem("Item_Coach", {0, 1, 0}, 0), *b = MakeItem("Item_CoachBarrel", {0, 1, 0.1f}, 0), *s = New(&kCoach2), *bs = New(&kObj), *one = New(&kObj);
        s->go = st->go; st->go->comps.push_back(s); *hinge = New(&kObj); *barrel = b->go; *muzzle = New(&kTr); FLD(s, 0x30, FObj*) = *hinge; FLD(*hinge, 0x20, FObj*) = VrbOf(b); FLD(s, 0x38, FObj*) = bs; FLD(bs, 0x28, FObj*) = one; FLD(one, 0x20, FObj*) = *muzzle; return st; };
    FObj *g1, *r1, *m1, *g2, *r2, *m2, *c1 = coach(&g1, &r1, &m1), *c2 = coach(&g2, &r2, &m2); two(4701, c1, c2); FLD(g2, 0x40, bool) = true; g_coachAng = 40; int asks = 0, answered = 0; float shownMin = 90; bool refuse = false;
    auto shownAng = [&]() { Vec3 d = VAdd(r1->pos, {0, 1, 0}, -1.f); return atan2f(-d.y, d.z) * 57.29578f; };
    float along = 0.45f;
    auto cframe = [&](float deg, float out) {  // your hand (`along` m from the hinge) at the muzzle of a barrel that's `deg` open, `out` m below it
        double now = NowSec(); g_lastRecv = now; float a = deg * 0.0174533f; hand->pos = hp->pos = g_handT[1]->pos = {0, 1 - along * sinf(a) - out * cosf(a), along * cosf(a) - out * sinf(a)};
        if (FLD(g2, 0x40, bool)) { if (g_coachAng < 2) FLD(g2, 0x40, bool) = false, g_latched++, g_coachAng = 0; else g_coachAng = fminf(40.f, g_coachAng + 1); }  // its own Update, and it falls open
        ActItem& i = g_actItems[4701]; float t = g_coachAng * 0.0087266f; Quat q = {sinf(t), 0, 0, cosf(t)}; Vec3 p = QRot(q, {0, 0, 0.1f}); bool open = FLD(g2, 0x40, bool); i.want.hinge = true; i.want.locked = !open; i.gotAt = now;
        i.barrel = {p.x, p.y, p.z, q.x, q.y, q.z, q.w}; if (!open) i.rest = i.barrel, i.haveRest = true;
        ActionsFrame(now); PartnerFrame(now); Vec3 mz = VAdd(r1->pos, QRot(r1->rot, {0, 0, 0.4f})); m1->pos = mz; shownMin = fminf(shownMin, shownAng());
        std::vector<std::string> l; for (auto& f : M.out) l.push_back(f.data); M.out.clear();
        for (auto& s : l) { if (s[0] != NM_PLEASE && s[0] != NM_ANSWER) continue; asks += s[0] == NM_PLEASE; answered += s[0] == NM_ANSWER; uint32_t id = s[0] == NM_PLEASE ? 4702 : 4701; memcpy(&s[1], &id, 4); if (refuse && s[0] == NM_PLEASE) FLD(CompOf(c2->go, &kCoach2), 0x30, FObj*) = nullptr; ReadMessage(s); FLD(CompOf(c2->go, &kCoach2), 0x30, FObj*) = g2; }
        usleep(8000); };
    auto crun = [&](double secs, float a, float b, float out) { double t0 = NowSec(), t; while ((t = (NowSec() - t0) / secs) < 1) cframe(a + (b - a) * (float)t, out); };
    g_rackGrip = false; crun(0.4, 60, 60, 0.4f); check(fabsf(shownAng() - 40) < 2, "your friend's break action hangs open here (120)");
    crun(0.05, 40, 40, 0.02f); g_rackGrip = true; crun(0.3, 40, 25, 0.02f); float half = shownAng();
    check(!asks && fabsf(half - 25) < 5 && FLD(g2, 0x40, bool), "your hand takes hold of the open barrel and pushes it halfway: it comes along here, theirs stays open (120)");
    g_rackGrip = false; crun(0.3, 60, 60, 0.4f); check(fabsf(shownAng() - 40) < 2, "...you let go halfway: it hangs open again (120)");
    crun(0.05, 40, 40, 0.02f); g_rackGrip = true; shownMin = 90; g_latched = 0; crun(0.3, 40, 2, 0.02f); crun(0.4, 2, 2, 0.02f);
    check(asks == 1 && answered == 1 && !FLD(g2, 0x40, bool) && g_latched == 1, "...pushed most of the way: it's shut in their game, latched the game's own way, asked once (120)");
    check(fabsf(shownAng()) < 1 && !PartnerHolding(1) && !g_net[0].mine && !g_actItems[4701].shown, "...and here, your hand is free, the gun is theirs (120)");
    // 1202: by the forend, 11 cm from the hinge, where the copy still has a grip (BARRELFOREND_OFF)
    { static FObj* foreGun; static FObj* foreHand; foreGun = r1; foreHand = hp; auto partsWas = g_partnerParts;
      g_partnerParts.push_back({PH_FOREGRIP, "grip", "GRIPS_OFF", [](NetItem&, Vec3 at, PartSpot& s) { s.part = s.at = (Il2CppObject*)foreGun; s.where = at; return true; }, nullptr, nullptr, nullptr});
      g_rackGrip = false; crun(0.6, 60, 60, 0.4f); FLD(g2, 0x40, bool) = true; g_coachAng = 40; asks = 0; along = 0.11f; crun(0.4, 60, 60, 0.4f); crun(0.05, 40, 40, 0.02f); g_rackGrip = true; crun(0.05, 40, 38, 0.02f); const bool it = PartnerHolding(1) && g_partHold[1].entry == kBarrelPart;
      crun(0.3, 38, 2, 0.02f); crun(0.4, 2, 2, 0.02f); check(it && asks == 1 && !FLD(g2, 0x40, bool) && fabsf(shownAng()) < 1, "your hand at the forend of the open gun has the barrel, not the grip, and shuts it (120, 1202)");
      g_rackGrip = false; crun(0.2, 60, 60, 0.4f); FLD(g2, 0x40, bool) = true; g_coachAng = 40; crun(0.4, 60, 60, 0.4f); along = -0.04f; crun(0.05, 40, 40, 0); g_rackGrip = true; crun(0.1, 40, 40, 0); check(!PartnerHolding(1) || g_partHold[1].entry != kBarrelPart, "...a hand at the shells hasn't got it (68, 1203)");
      along = 0.45f; g_rackGrip = false; crun(0.3, 60, 60, 0.4f); g_partnerParts = partsWas; asks = 0; }
    // 3216, 3217: the new shotgun and the small pistol
    { auto bx = BX; const size_t par = NA.offGpParents; auto ld = LD; NA.offGpParents = 0x20; BX.pointType = (Il2CppObject*)&kBarrelPoint; FObj *in = New(&kInter), *gp = New(&kBarrelPoint); FLD(in, NA.offInteractableVrb, FObj*) = FLD(g1, 0x20, FObj*); FLD(gp, 0x20, void*) = MkList({in}); gp->go = r1; r1->comps.push_back(gp);
      g_rackGrip = false; crun(0.6, 60, 60, 0.4f); FLD(g2, 0x40, bool) = true; g_coachAng = 40; crun(0.4, 60, 60, 0.4f); g_rackLook = nullptr; crun(0.05, 40, 40, 0.02f); g_rackGrip = true; crun(0.1, 40, 40, 0.02f); const bool on = PartnerHolding(1) && g_rackLook == gp && !g_partHold[1].puppet; g_rackGrip = false; crun(0.1, 40, 40, 0.4f);
      check(on && !PartnerHolding(1), "3216: your hand on the open barrel of your friend's shotgun is shown closed around it (120, BARRELHAND_OFF)");
      static FClass kLoadT{"RoundLoadTrigger"}; FObj* trig = New(&kLoadT); trig->go = r2; r2->comps.push_back(trig); LD.type = (Il2CppObject*)&kLoadT; ActFor(4702); g_pup[0] = Pup(); g_pup[0].gun = 4702; Il2CppObject* bar = (Il2CppObject*)FLD(g2, 0x20, FObj*); bool stays = OpenBarrelOf(4702) == bar;
      for (int i = 0; i < 4; i++) stays &= PupGive(0, bar, NowSec()); size_t own = 0; NetItem* gun = NetById(4702); const bool loads = gun && LoadTriggers(gun->key, &own).size() == 1;
      check(stays && !g_pup[0].gift && !NetByKey(bar) && loads, "3217: your friend's hand on your open barrel: it isn't taken for a thing that came off, and rounds still go in (66, BARRELISGUN_OFF)");
      g_pup[0] = Pup(); r2->comps.pop_back(); r1->comps.pop_back(); BX = bx; LD = ld; NA.offGpParents = par; crun(0.3, 60, 60, 0.4f); }
    // an open hand, from below; and one from above
    g_rackGrip = false; crun(0.3, 60, 60, 0.4f); FLD(g2, 0x40, bool) = true; g_coachAng = 40; asks = 0; crun(0.4, 60, 60, 0.4f); crun(0.15, 40, 40, -0.05f); crun(0.3, 40, 0, -0.05f);
    check(!asks && fabsf(shownAng() - 40) < 3, "an open hand that goes away above the barrel doesn't take it along (120)");
    crun(0.6, 60, 60, 0.4f); crun(0.3, 50, 45, 0.02f); crun(0.4, 45, 2, 0.02f); crun(0.3, 2, 2, 0.02f);
    check(asks == 1 && !FLD(g2, 0x40, bool) && fabsf(shownAng()) < 1, "an open hand pushes it up from below: shut as well (120)");
    // no
    crun(0.6, 60, 60, 0.4f); FLD(g2, 0x40, bool) = true; g_coachAng = 40; asks = 0; refuse = true; crun(0.4, 60, 60, 0.4f); crun(0.05, 40, 40, 0.02f); g_rackGrip = true; crun(0.3, 40, 2, 0.02f); crun(0.4, 2, 2, 0.02f); refuse = false;
    check(asks == 1 && FLD(g2, 0x40, bool) && fabsf(shownAng() - 40) < 2 && !PartnerHolding(1), "...their game says no: it hangs open here again, your hand is free (120)");
    // their hand on the barrel, or a shell halfway in: not now
    auto bxWas = BX; BX.on = !getenv("BARRELBUSY_OFF"); BX.pointType = (Il2CppObject*)&kBarrelPoint; BX.offChamber = 0x48; BX.offAnim = 0x20; BX.mHeld = MI(1990); BX.mInserting = MI(1991);
    { FObj* p = New(&kBarrelPoint); p->go = r2; r2->comps.push_back(p); FObj* one = FLD(FLD(CompOf(c2->go, &kCoach2), 0x38, FObj*), 0x28, FObj*); FObj* ch = New(&kObj); FLD(one, 0x48, FObj*) = ch; FLD(ch, 0x20, FObj*) = New(&kObj); }
    for (int k = 0; k < 2; k++) {
        (k ? g_shellIn : g_barrelHeld) = true; g_rackGrip = false; crun(0.6, 60, 60, 0.4f); FLD(g2, 0x40, bool) = true; g_coachAng = 40; asks = 0; crun(0.05, 40, 40, 0.02f); g_rackGrip = true; crun(0.3, 40, 2, 0.02f); crun(0.4, 2, 2, 0.02f);
        check(asks == 1 && FLD(g2, 0x40, bool) && fabsf(shownAng() - 40) < 2 && !PartnerHolding(1), k ? "a shell is halfway into it: it can't be pushed shut (120)" : "their own hand is on the barrel: it can't be pushed shut (120)"); g_shellIn = g_barrelHeld = false; }
    g_rackGrip = false; crun(0.6, 60, 60, 0.4f); asks = 0; crun(0.05, 40, 40, 0.02f); g_rackGrip = true; crun(0.3, 40, 2, 0.02f); crun(0.4, 2, 2, 0.02f); check(asks == 1 && !FLD(g2, 0x40, bool), "...neither any more: it shuts (120)");
    {   // 2321: P5 (BARRELNOTSHUT_OFF): they say yes, and then a shell comes between
        for (int k = 0; k < 2; k++) { g_rackGrip = false; crun(0.7, 60, 60, 0.4f); FLD(g2, 0x40, bool) = true; g_coachAng = 40; asks = answered = 0; crun(0.4, 60, 60, 0.4f); crun(0.2, k ? 50 : 40, k ? 45 : 40, 0.02f); g_rackGrip = !k; for (int i = 0; i < 60 && !answered; i++) cframe(45 - i * 1.1f < 2 ? 2 : 45 - i * 1.1f, 0.02f);
            g_shellIn = true; crun(0.6, 2, 2, 0.02f); const float first = shownAng(); crun(1.7, 2, 2, 0.02f); const float then = shownAng(); printf("  (they said yes %d, it stays open: shown at %.0f, then at %.0f)\n", answered, first, then);
            check(asks == 1 && answered == 1 && FLD(g2, 0x40, bool) && fabsf(first) < 3 && fabsf(then - 40) < 3, k ? "2322: ...an open hand the same (P5)" : "2321: they said yes to shutting it, but a shell came between: a moment later you see it open too, with your hand still there (P5)"); g_shellIn = false; }
    }
    BX = bxWas;
    // 0.48: where an open hand pushes it, and when not (BARRELAREA_OFF)
    { auto openAgain = [&]() { g_rackGrip = false; crun(0.7, 60, 60, 0.4f); FLD(g2, 0x40, bool) = true; g_coachAng = 40; asks = 0; crun(0.4, 60, 60, 0.4f); };
      openAgain(); along = 0.165f; crun(0.2, 50, 45, 0.02f); crun(0.4, 45, 2, 0.02f); crun(0.2, 2, 2, 0.02f); along = 0.45f;
      check(!asks && FLD(g2, 0x40, bool) && fabsf(shownAng() - 40) < 3, "an open hand near the hinge, where the shells go in, doesn't take the barrel along (120, 4820)");
      openAgain(); along = 0.3f; shownMin = 90; crun(0.15, 40, 40, 0.068f); crun(0.2, 40, 40, 0.05f); crun(0.1, 40, 40, 0.1f); along = 0.45f;
      check(!asks && FLD(g2, 0x40, bool) && shownMin > 38.5f, "...nor one that comes within 5 cm below it (120, 4821)");
      openAgain(); FObj* shell = New(&kObj); shell->go = New(&kGO); FLD(hand, O_HOLD_IN, FObj*) = shell; crun(0.2, 45, 45, 0.02f); FLD(hand, O_HOLD_IN, FObj*) = nullptr; crun(0.35, 45, 2, 0.02f);
      check(!asks && FLD(g2, 0x40, bool) && fabsf(shownAng() - 40) < 3, "...nor one that just put a shell in (120, 4822)");
      crun(0.5, 60, 60, 0.4f); crun(0.2, 50, 45, 0.02f); crun(0.4, 45, 2, 0.02f); crun(0.3, 2, 2, 0.02f); check(asks == 1 && !FLD(g2, 0x40, bool), "...a moment later it shuts it, as before (120, 4823)"); }
    // ...the round in it goes with the barrel here, not a moment behind it (BARRELROUNDS_OFF)
    { g_rackGrip = false; crun(0.7, 60, 60, 0.4f); FLD(g2, 0x40, bool) = true; g_coachAng = 40; crun(0.6, 60, 60, 0.4f); NetItem& n = g_net[0]; FObj* disp = NewDisplay(nullptr, "Shell"); n.barrelsArr = il2cpp_gchandle_new((Il2CppObject*)MkArray({New(&kObj)}), false); n.mirror.assign(1, NetItem::Mirror{});
      auto& m = n.mirror[0]; m.on = m.shown = true; m.disp = il2cpp_gchandle_new((Il2CppObject*)disp, false); const Pose seat = {0, 0.01f, -0.05f, 0, 0, 0, 1};
      auto tell = [&]() { m.rel = PoseMul(g_actItems[4701].barrel, seat); }; float worst = 0;
      auto look = [&]() { const Pose b = {r1->pos.x, r1->pos.y, r1->pos.z, r1->rot.x, r1->rot.y, r1->rot.z, r1->rot.w}; const Pose w = PoseMul(b, seat); FObj* g = DisplayGoOf(disp); worst = fmaxf(worst, sqrtf(Dist2({w.px, w.py, w.pz}, g->pos))); };
      for (int i = 0; i < 70; i++) cframe(60, 0.4f), tell(); cframe(60, 0.4f); look(); const float still = worst; worst = 0;
      crun(0.05, 40, 40, 0.02f); g_rackGrip = true; for (int i = 0; i < 40; i++) cframe(40 - i * 0.6f, 0.02f), look(); printf("  (the round off its place in the barrel: %.1f mm at rest, %.1f mm while you push it)\n", still * 1000, worst * 1000);
      check(still < 0.001f && worst < 0.001f, "the rounds in the open barrel go with it while you push it shut (120, 4824)");
      g_rackGrip = false; FreeHandle(m.disp); n.mirror.clear(); FreeHandle(n.barrelsArr); }
    // ...what you hold goes through your copy of the barrel while theirs hangs open; in their game it pushes the real one
    { Il2CppObject* colWas = U.colliderType; auto igWas = BL.mIgnore; U.colliderType = (Il2CppObject*)&kBarCol; BX.mIsTrigger = MI(1992); BL.mIgnore = MI(1993); g_barLets.clear();
      auto col = [&](FObj* go, bool trig) { FObj* c = New(&kBarCol); c->go = go; go->comps.push_back(c); FLD(c, 0x20, bool) = trig; return c; }; FObj *solid = col(r1, false), *trig = col(r1, true), *mag = MakeItem("Item_InHand", {0, 1, 0}, 0), *mine2 = col(mag->go, false);
      crun(0.7, 60, 60, 0.4f); FLD(g2, 0x40, bool) = true; g_coachAng = 40; crun(0.5, 60, 60, 0.4f); const bool before = g_barLets.empty(); g_held[0].vrb = (Il2CppObject*)VrbOf(mag); crun(0.2, 60, 60, 0.4f);
      check(before && g_barLets.count({solid, mine2}) && !g_barLets.count({trig, mine2}), "your friend's barrel hangs open: what you hold goes through your copy of it, but not past what a round loads by (120, 4825)");
      g_held[0].vrb = nullptr; crun(0.2, 60, 60, 0.4f); check(g_barLets.empty(), "...let go of, it's solid for it again (120, 4826)");
      g_held[0].vrb = (Il2CppObject*)VrbOf(mag); crun(0.2, 60, 60, 0.4f); FLD(g2, 0x40, bool) = false; g_coachAng = 0; crun(0.6, 60, 60, 0.4f); check(g_barLets.empty(), "...and shut, for everything (120, 4827)");
      g_held[0].vrb = nullptr; BX.mIsTrigger = nullptr; BL.mIgnore = igWas; U.colliderType = colWas; r1->comps.erase(std::remove_if(r1->comps.begin(), r1->comps.end(), [](FObj* c) { return c->k == &kBarCol; }), r1->comps.end()); Kill(mag->go); }
    // ==== 6000 to 6005: what the slide moves inside the gun goes along at once (insides.inc, INSIDES_OFF) ====
    { auto insW = INS; auto sfW = SF; auto hW = H; auto scW = U.mSetLocalScale; auto rkW2 = RK; static decltype(il2cpp_runtime_invoke) inv2; inv2 = il2cpp_runtime_invoke; static FObj *tr, *lt; static float least, lifted; static FObj *gB, *gH; least = 0, lifted = -1;
      INS = decltype(insW)(); INS.tried = INS.hammer = INS.lifter = INS.striker = true; INS.bBarrel = 0x60, INS.bCycles = 0x64, INS.bType = 0x68, INS.bRecoil = 0x6c, INS.bLifters = 0x70; INS.hSpring = 0x78, INS.hPulled = 0x80; INS.fHammer = 0x20, INS.mTrs = 0x20, INS.mRel = 0x28;
      INS.mHas = MI(6001), INS.mMin = MI(6002), INS.mSet = MI(6003), INS.mLift = MI(6004); INS.aTr = 0x20, INS.aAt = 0x28; INS.lTr = 0x20, INS.lSplit = 0x28, INS.lToF = 0x2c, INS.lToR = 0x34, INS.lRear = 0x40, INS.lFore = 0x48, INS.lAnim = 0x50, INS.lDone = 0x54;
      INS.sHammers = 0x20, INS.sType = 0x28, INS.sFrom = 0x2c, INS.sTo = 0x30, INS.cOne = 0x20, INS.cMany = 0x28, INS.xTrs = 0x20, INS.xCocked = 0x28; SF.gFcg = 0x78;
      H.mGetLocalScale = MI(+[](Il2CppObject* t, const MethodInfo*) { return FLD((FObj*)t, 0x88, Vec3); }); U.mSetLocalScale = MI(+[](Il2CppObject* t, Vec3 v, const MethodInfo*) { FLD((FObj*)t, 0x88, Vec3) = v; });
      il2cpp_runtime_invoke = [](const MethodInfo* m, void* s, void** a, Il2CppObject** e) -> Il2CppObject* { static struct { void* k; void* mon; union { bool v; float f; }; } box = {}; *e = nullptr; FObj* o = (FObj*)s;
          if (m == INS.mHas) { box.f = 0, box.v = true; return (Il2CppObject*)&box; } if (m == INS.mMin) { const float p = FLD(gB, RB_POS, float); box.f = p > 0.8f ? 1 : p / 0.8f; return (Il2CppObject*)&box; }
          if (m == INS.mSet) { const float p = *(float*)a[0]; if (FLD(o, 0x28, float) == p) return nullptr; FLD(o, 0x28, float) = p; const float r = p * 0.5f; PutLook((Il2CppObject*)FLD(o, 0x20, FObj*), {{0, 0, 0}, {sinf(r), 0, 0, cosf(r)}}); return nullptr; }
          if (m == INS.mLift) { if (FLD(o, 0x50, float) != FLD(o, 0x54, float)) lifted = FLD(o, 0x50, float), FLD(o, 0x54, float) = lifted; return nullptr; } return inv2(m, s, a, e); };
      static FClass kKeys{"Keyframe[]"}; auto keys = [](std::vector<float> v) { FObj* k = New(&kKeys); FLD(k, 0x18, uint64_t) = v.size() / 2; for (size_t i = 0; i < v.size(); i++) FLD(k, 0x20 + 4 * i, float) = v[i]; return k; };
      FObj *bolt, *handle, *slide, *gun3 = MakeSlideGun(&bolt, &handle, &slide), *fcg = New(&kObj), *ham = New(&kObj), *an3 = New(&kObj), *lift = New(&kObj), *spring = New(&kGO, "spring"); gB = bolt, gH = handle; tr = New(&kGO, "hammer"), lt = New(&kGO, "carrier");
      FLD(FLD(handle, RH_GUN, FObj*), 0x78, FObj*) = fcg; FLD(fcg, 0x20, FObj*) = ham; FLD(ham, 0x20, void*) = MkArray({an3}); FLD(ham, 0x28, FObj*) = New(&kObj); FLD(an3, 0x20, FObj*) = tr; FLD(an3, 0x28, float) = 0; PutLook((Il2CppObject*)tr, {{0, 0, 0}, {0, 0, 0, 1}});
      FLD(handle, 0x78, FObj*) = spring; FLD(handle, 0x80, Vec3) = {1, 1, 0.4f}; FLD(spring, 0x88, Vec3) = {1, 1, 1}; FLD(handle, RH_MAX, float) = 50; FLD(lift, 0x20, FObj*) = lt; FLD(lift, 0x28, bool) = true; FLD(lift, 0x2c, float) = 0.8f, FLD(lift, 0x30, float) = 1, FLD(lift, 0x34, float) = 0, FLD(lift, 0x38, float) = 0.2f;
      FLD(lift, 0x40, FObj*) = keys({0, 0, 1, 0.5f}), FLD(lift, 0x48, FObj*) = keys({0, 1, 0.5f, 1, 1, 0.5f}); Inside in0; double n1 = NowSec() + 50; auto turn = [&]() { return 2 * asinf(LookOf((Il2CppObject*)tr).lq.x); };
      { static float barrelSeen; auto inv3 = il2cpp_runtime_invoke; static decltype(inv3) inv4; inv4 = inv3; il2cpp_runtime_invoke = [](const MethodInfo* m, void* s, void** a, Il2CppObject** e) { if (m == RK.mDraw && s == gB) barrelSeen = FLD(gB, 0x60, float); return inv4(m, s, a, e); };
        barrelSeen = -1; ShowRack((Il2CppObject*)handle, (Il2CppObject*)bolt, 0.4f, false); const bool goes = barrelSeen == 0.4f && FLD(bolt, 0x60, float) == 0; FLD(bolt, 0x64, bool) = true, FLD(bolt, 0x68, uint32_t) = 0x10000000u, FLD(bolt, 0x6c, uint32_t) = 0x60000002u; ShowRack((Il2CppObject*)handle, (Il2CppObject*)bolt, 0.5f, false);
        check(goes && barrelSeen == 0, "6000: the barrel tilts with the slide your hand has, but not one that a spring of its own moves (120, INSIDES_OFF)"); il2cpp_runtime_invoke = inv3; for (auto& i : g_insides) InsideEnd(i); g_insides.clear(); PutLook((Il2CppObject*)tr, {{0, 0, 0}, {0, 0, 0, 1}}); }
      auto show = [&](float p) { FLD(bolt, RB_POS, float) = p; InsidesBySlide((Il2CppObject*)handle, (Il2CppObject*)bolt, p, n1); FLD(bolt, RB_POS, float) = 0; InsidesFrame(n1); n1 += 0.011; };
      show(0); show(0.4f); const float half = turn(), sp = FLD(spring, 0x88, Vec3).z; show(1); const float full3 = turn(); show(0.5f); show(0); const float after = turn();
      check(fabsf(half - 0.5f) < 0.02f && fabsf(full3 - 1) < 0.02f && fabsf(after - 1) < 0.02f && FLD(an3, 0x28, float) == 0, "6001: the hammer goes back under the slide at once, and stays cocked; the copy's own numbers stay (120, INSIDES_OFF)");
      check(fabsf(sp - (1 - 0.6f * 0.4f)) < 0.01f, "6002: the recoil spring is pressed together by as much as in the game (120, INSIDES_OFF)");
      n1 += 1; InsidesFrame(n1); const bool ends = g_insides.empty() && fabsf(turn()) < 0.02f && FLD(spring, 0x88, Vec3).z == 1; PutLook((Il2CppObject*)tr, {{0, 0, 0}, {sinf(0.5f), 0, 0, cosf(0.5f)}}); show(0); show(0.3f); const float kept = turn();
      check(ends && fabsf(kept - 1) < 0.02f, "6003: ...let go: as their game has it. A hammer that's cocked there already isn't let down by a slide halfway (120)"); g_insides.clear();
      FLD(bolt, 0x70, FObj*) = nullptr; Inside in1; in1.bolt = il2cpp_gchandle_new((Il2CppObject*)bolt, false), in1.at = n1, in1.lifters = {il2cpp_gchandle_new((Il2CppObject*)lift, false)}, in1.fore = {0}, in1.was = 0; g_insides.push_back(in1); show(0.4f); const float up = lifted; show(1); const float top = lifted; show(0.5f); const float down = lifted; show(0); const float home = lifted;
      check(fabsf(up - 0.2f) < 0.01f && fabsf(top - 0.5f) < 0.01f && fabsf(down - 1) < 0.01f && fabsf(home) < 0.01f && FLD(lift, 0x50, float) == 0, "6004: the shell lifter goes one way with the pump going back and another with it coming forward, by the gun's own curves (120)");
      for (auto& i : g_insides) InsideEnd(i); g_insides.clear(); FObj *ba = New(&kObj), *hc3 = New(&kObj), *hm = New(&kObj); FLD(ba, 0x20, FObj*) = hc3; FLD(hc3, 0x20, FObj*) = hm; FLD(hm, 0x20, void*) = MkArray({an3}); FLD(hm, 0x28, float) = 0.8f; FLD(ba, 0x2c, float) = 0.2f, FLD(ba, 0x30, float) = 1; PutLook((Il2CppObject*)tr, {{0, 0, 0}, {0, 0, 0, 1}});
      InsidesByBolt((Il2CppObject*)ba, 0.1f, n1); InsidesByBolt((Il2CppObject*)ba, 0.6f, n1); const float mid3 = turn(); InsidesByBolt((Il2CppObject*)ba, 1, n1); const float hi = turn(); InsidesByBolt((Il2CppObject*)ba, 0, n1); const float sear = turn();
      check(fabsf(mid3 - 0.5f) < 0.02f && fabsf(hi - 1) < 0.02f && fabsf(sear - 0.8f) < 0.02f, "6005: lifting their bolt handle cocks the striker at once, and it stays on its sear (120, INSIDES_OFF)");
      for (auto& i : g_insides) InsideEnd(i); g_insides.clear(); il2cpp_runtime_invoke = inv2; INS = insW; SF = sfW; H = hW; U.mSetLocalScale = scW; RK = rkW2; Kill(gun3->go); (void)least, (void)lt, (void)gH, (void)in0; }
    BX = bxWas;
    g_rackGrip = false; crun(0.05, 60, 60, 0.4f);
    g_net.clear(); g_actItems.clear(); g_racked.clear(); g_ownSaid.clear(); g_theirRack.clear(); for (auto& o : g_ownHandles) ForgetHandles(o.second); g_ownHandles.clear(); M.out.clear(); E.outbox.clear(); g_partnerReqs.clear(); g_partnerDone.clear(); for (auto& t : g_theirPart) t = TheirPart(); for (auto& p : g_palm) p = Palm();
    il2cpp_runtime_invoke = wasInvoke; orig_SelfUpdate = origWas; PT = ptWas; AC = acWas; RK = rkWas; NA.SelfLoading = selfWas; g_netPlayer = playerWas; IT.offHoldInteractable = holdIn; g_netLevel = levelWas; hand->go = goWas; hand->pos = handWas; g_handT[1]->pos = htWas; g_held[0] = held0; g_held[1] = held1;
    FLD(hand, 0x30, FObj*) = nullptr; FLD(hand, 0x38, FObj*) = nullptr; for (FObj* o : {his, mine, c1, c2}) Kill(o->go);
}
