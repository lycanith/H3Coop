// Part of "units" (ONLY=mix): both play with one gun at random (120: partrack.inc, partmag.inc, partner.inc)
struct MixSim { FObj *bolt = nullptr, *well = nullptr, *held = nullptr; int chamber = 1, breech = 0, thrown = 0, fired = 0, bad = 0; };
static MixSim g_mx; static bool g_mxGrip = false;
static void MixMove(float to) {
    MixSim& s = g_mx; float &p = FLD(s.bolt, RB_POS, float), was = p; to = to < 0 ? 0 : to > 1 ? 1 : to;
    FObj* mg = FLD(s.well, O_WELL_MAG, FObj*); int left = mg ? MagRounds(mg->go) : 0;
    if (to < was && mg && !left && !s.breech && was >= 0.9f && to < 0.9f) to = 0.9f;
    if (to > was) { if (was <= 0 && s.chamber) s.chamber = 0, s.breech = 1; if (s.breech && was < 0.85f && to >= 0.85f) s.breech = 0, s.thrown++; }
    else { if (was > 0.7f && to <= 0.7f && !s.breech && left > 0) s.breech = 1, SetMagRounds(mg->go, left - 1); if (to <= 0 && was > 0) s.chamber = s.breech, s.breech = 0; }
    p = to;
}
static decltype(il2cpp_runtime_invoke) g_mxWas = nullptr;
enum { MX_FITS = 1981, MX_TYPE, MX_COMP, MX_ROOT, MX_POSE, MX_GRAB };
static Il2CppObject* MixInvoke(const MethodInfo* m, void* self, void** a, Il2CppObject** exc) {
    static struct { void* k; void* mon; union { bool v; float f; float p[7]; }; } box = {}; FObj* o = (FObj*)self; *exc = nullptr;
    auto yes = [&](bool v) { box.f = 0; box.v = v; return (Il2CppObject*)&box; };
    if (m == RK.mMove) { if (o != g_mx.bolt) g_mx.bad |= 1; else if (FLD(g_mx.held, RH_HELD, bool)) g_mx.bad |= 2; else MixMove(*(float*)a[0]); return nullptr; }
    if (m == RK.mDraw) { FObj* an = FLD(o, RB_ANIM, FObj*); Vec3 s = FLD(an, RA_START, Vec3); FLD(an, RA_TR, FObj*)->pos = {s.x, s.y, s.z - FLD(o, RB_LEN, float) * FLD(o, RB_POS, float)}; return nullptr; }
    if (m == PT.mGrip) return yes(g_mxGrip && o == g_hand[1]);
    if (m == PT.mSetGrab || m == PT.mTimerSet) return nullptr;
    if (m == MG.mFits) return yes(true);
    if (m == MG.mCompound) return yes(false);
    if (m == MG.mType) return (Il2CppObject*)self;
    if (m == MG.mRoot) return (Il2CppObject*)CompOf(o->go, &kInter);
    if (m == MG.mPose) { float p[7] = {0, -0.1f - 0.08f * (1 - *(float*)a[0]), 0, 0, 0, 0, 1}; memcpy(box.p, p, sizeof(p)); return (Il2CppObject*)&box; }
    if (m == MG.mGrab) { Grab(o == g_hand[1], CompOf(((FObj*)a[0])->go, &kStorable), true); return nullptr; }
    return g_mxWas(m, self, a, exc);
}
static void PartMixTest(const std::function<void(bool, const char*)>& check) {
    auto ptWas = PT; auto rkWas = RK; auto mgWas = MG; auto acWas = AC; auto wasInvoke = il2cpp_runtime_invoke; g_mxWas = wasInvoke; auto selfWas = NA.SelfLoading; auto playerWas = g_netPlayer; size_t holdIn = IT.offHoldInteractable; auto origWas = orig_SelfUpdate;
    FObj *hand = g_hand[1], *hp = New(&kTr), *goWas = hand->go; Vec3 handWas = hand->pos, htWas = g_handT[1]->pos; auto rotWas = hand->rot; uint32_t levelWas = g_netLevel; auto held0 = g_held[0], held1 = g_held[1]; double skewWas = g_skew;
    PT.tried = PT.ok = true; PT.offHover = 0x30; PT.offAnimator = 0; PT.offNoGrab = 0; PT.mGrip = MI(RT_GRIP); PT.mTrigger = PT.mSetGrab = PT.mTimerSet = nullptr;
    IT.offHoldInteractable = O_HOLD_IN; g_netPlayer = (Il2CppObject*)g_player; hand->go = nullptr; hand->rot = {0, 0, 0, 1}; FLD(hand, 0x30, FObj*) = hp; NA.SelfLoading = (Il2CppClass*)&kFirearm; AC = ActApi(); AC.tried = true;
    PC2.tried = true; RK = RackApi(); RK.ok = !getenv("RACK_OFF"); RK.handleType = (Il2CppObject*)&kRackH;
    RK.hGun = RH_GUN; RK.hBolt = RH_BOLT; RK.hRef = RH_REF; RK.hMax = RH_MAX; RK.hDir = RH_DIR; RK.hScale = RH_SCALE; RK.hType = RH_TYPE; RK.hPoints = RH_POINTS; RK.hAnim = RH_ANIM; RK.hPos = RH_POS; RK.hVel = RH_VEL; RK.hHeld = RH_HELD; RK.hAnimDir = RH_ADIR;
    RK.gpGrab = 0x20; RK.gBolts = RG_BOLTS; RK.cOne = 0x20; RK.cMany = 0x28; RK.bLen = RB_LEN; RK.bPos = RB_POS; RK.bVel = RB_VEL; RK.bAcc = RB_ACC; RK.bMain = RB_MAIN; RK.bBuffer = RB_BUF; RK.bAnim = RB_ANIM;
    RK.aTr = RA_TR; RK.aCustom = RA_CUSTOM; RK.aStart = RA_START; RK.mMove = MI(RT_MOVE); RK.mDraw = MI(RT_DRAW); RK.mAnim = MI(RT_ANIM);
    MG = {}; MG.tried = MG.ok = true; MG.offInternal = 0x68; MG.offGps = 0x70; MG.offGp = 0x20; MG.mPose = MI(MX_POSE); MG.mFits = MI(MX_FITS); MG.mType = MI(MX_TYPE); MG.mCompound = MI(MX_COMP); MG.mRoot = MI(MX_ROOT); MG.mGrab = MI(MX_GRAB);
    il2cpp_runtime_invoke = MixInvoke;
    orig_SelfUpdate = [](Il2CppObject* g, const MethodInfo*) { FObj* b = FLD(FLD((FObj*)g, RG_BOLTS, FObj*), 0x20, FObj*); if (b == g_mx.bolt && FLD(b, RB_MAIN, bool) && !FLD(g_mx.held, RH_HELD, bool) && FLD(b, RB_POS, float) > 0) MixMove(FLD(b, RB_POS, float) - 0.3f); };
    const bool noMag = getenv("MIX_NOMAG"), noSwap = getenv("MIX_NOSWAP"); const int only = getenv("MIX_SEED") ? atoi(getenv("MIX_SEED")) : 0, steps = getenv("MIX_STEPS") ? atoi(getenv("MIX_STEPS")) : 5000, seeds = getenv("MIX_SEEDS") ? atoi(getenv("MIX_SEEDS")) : 20;
    enum { F_WORK, F_HAND, F_OWNER, F_LOST, F_COUNT, F_HOLD, F_STUCK, F_N }; int fails[F_N] = {}, did[11] = {}, settled = 0; timespec r0, r1; clock_gettime(CLOCK_MONOTONIC, &r0);
    for (int seed = only ? only : 1; seed <= (only ? only : seeds); seed++) {
        uint32_t rs = 7919u * (uint32_t)seed + 17; auto R = [&](int n) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return (int)(rs % (uint32_t)n); };
        int step = 0, firstBad = 0; const bool trace = getenv("MIX_TRACE"); auto fail = [&](int k, const char* what) { fails[k]++; if (firstBad++ < 3) printf("  mix: seed %d step %d: %s (MIX_SEED=%d)\n", seed, step, what, seed); };
        // ==== a new gun and two magazines, in both games ====
        Drop(0); Drop(1); g_held[0] = {}; g_held[1] = {}; g_mxGrip = false; EndHold(1, PE_GONE, NowSec()); g_net.clear(); g_net.reserve(16); g_actItems.clear(); g_racked.clear(); g_partnerReqs.clear(); g_partnerDone.clear(); g_magGifts.clear(); g_magIn[0] = {}; g_magIn[1] = {}; g_magSlide[0] = {}; g_magSlide[1] = {}; g_magOut[0] = {}; g_magOut[1] = {};
        M.out.clear(); E.outbox.clear(); g_havePeer = g_haveRemote = true; g_mySession = 6; E.peerSession = 5; g_netLevel = g_actLevel = 7; for (auto& r : g_myRack) r = MyRack(); for (auto& t : g_theirPart) t = TheirPart();
        FObj *b1, *h1, *s1, *b2, *h2, *s2, *his = MakeSlideGun(&b1, &h1, &s1), *mine = MakeSlideGun(&b2, &h2, &s2), *mag[2][2];
        for (FObj* g : {his, mine}) { FObj* w = New(&kWell); w->go = g->go; g->go->comps.push_back(w); }
        for (int i = 0; i < 2; i++) for (int k = 0; k < 2; k++) { FObj *m = mag[i][k] = MakeItem("Item_Mag", {0, -5.f, (float)i}, 0), *e = New(&kObj), *gp = New(&kObj); gp->go = m->go; FLD(e, 0x20, FObj*) = gp; FLD(CompOf(m->go, &kMagazine), 0x70, void*) = MkArray({e}); SetMagRounds(m->go, 30); }
        FObj* well = CompOf(mine->go, &kWell); JoinInto(mag[0][1]->go, mine->go); FLD(well, O_WELL_LOCKED, bool) = true; g_mx = {}; g_mx.bolt = b2; g_mx.well = well; g_mx.held = h2; const int total = 61;
        auto add = [&](uint32_t id, FObj* o, bool my, uint8_t kind, uint32_t parent) { g_net.emplace_back(); NetItem& n = g_net.back(); n.id = id; n.epoch = 3; n.mine = my; n.kind = kind; n.parent = parent; n.key = (Il2CppObject*)VrbOf(o); n.cur = GoPose(KeyGo(n.key)); n.init = true; };
        add(5001, his, false, NK_RIGHT, 0); add(5003, mine, true, 0, 0); const uint32_t fid[2] = {5002, 5006}, oid[2] = {5004, 5008}; for (int i = 0; i < 2; i++) add(fid[i], mag[i][0], false, i ? NK_WORLD : NK_ITEM, i ? 0 : 5001), add(oid[i], mag[i][1], true, 0, 0);
        { NetItem& n = g_net[0]; n.partsArr = il2cpp_gchandle_new((Il2CppObject*)MkArray({his->go, s1}), false); n.partCount = 2; n.parts.assign(2, NetItem::PartState{}); n.partHash.assign(2, 0); }
        NetById(5003)->heldLocal = true; bool ownHeld = true, friendHas = false, ownSlide = false; int ownMag = -1, busy = 0, act = 0; float pull = 0, pullTo = 0, magOff = 0, shown = 0; Vec3 rest = {0, 2, 0};
        struct Msg { double at; std::string s; }; std::deque<Msg> wire; std::vector<std::pair<double, Ev>> evs; size_t evAt = 0; double said = -1e9, lastAt = 0;
        auto inWell = [&](int i) { return FLD(well, O_WELL_MAG, FObj*) == CompOf(mag[i][1]->go, &kMagazine); };
        auto swapId = [&](std::string& s, size_t o) { uint32_t v; if (s.size() < o + 4) return; memcpy(&v, &s[o], 4); v = v == 5001 ? 5003 : v == 5003 ? 5001 : v == 5002 ? 5004 : v == 5004 ? 5002 : v == 5006 ? 5008 : v == 5008 ? 5006 : v; memcpy(&s[o], &v, 4); };
        auto friendMag = [&]() { FObj* st = FLD(hand, O_HOLD, FObj*); return st == mag[0][0] ? 0 : st == mag[1][0] ? 1 : -1; };
        auto tell = [&]() {  // what the owner's game shows of its things
            if (NetItem* n = NetById(5001)) if (!n->mine && NetById(5003)->mine) { n->kind = ownHeld ? NK_RIGHT : NK_WORLD; shown = -0.05f * FLD(b2, RB_POS, float); if (n->parts.size() > 1) { auto& p = n->parts[1]; p.have = true; p.changed = NowSec(); p.lp = {0, 1, -0.05f * FLD(b2, RB_POS, float)}; } }
            for (int i = 0; i < 2; i++) { NetItem *f = NetById(fid[i]), *o = NetById(oid[i]);
                if (!f->mine && o->mine) { bool in = inWell(i); f->kind = in ? NK_ITEM : ownMag == i ? NK_LEFT : NK_WORLD; f->parent = in ? 5001 : 0; f->cur = in ? Pose{0, 0.8f, 0, 0, 0, 0, 1} : Pose{0, -5, (float)i, 0, 0, 0, 1}; mag[i][0]->go->pos = {f->cur.px, f->cur.py, f->cur.pz}; SetMagRounds(mag[i][0]->go, MagRounds(mag[i][1]->go)); }
                if (o->mine) o->lastKind = inWell(i) ? NK_ITEM : NK_WORLD, o->lastParent = inWell(i) ? 5003 : 0;  // as it's told, also while a claim is on its way
                if (f->mine && !o->mine) o->kind = inWell(i) ? NK_ITEM : friendMag() == i ? NK_RIGHT : NK_WORLD, o->parent = inWell(i) ? 5003 : 0, SetMagRounds(mag[i][1]->go, MagRounds(mag[i][0]->go)); } };
        auto frame = [&](bool calm) {
            NetById(5001)->heldLocal = friendHas; NetById(5003)->heldLocal = ownHeld; g_skew += 0.008; double now = NowSec(); g_lastRecv = now; if (R(4) == 0 || calm) tell();
            Vec3 at = act == 1 ? Vec3{0, 1.02f, -pull} : act == 2 ? Vec3{0, 0.82f - magOff, 0} : act == 3 ? Vec3{0, 0.8f - magOff, 0} : rest; hand->pos = hp->pos = g_handT[1]->pos = at;
            int fm = friendMag(); for (int i = 0; i < 2; i++) { NetItem* n = NetById(fid[i]); n->heldLocal = n->mine && fm == i; n->heldHand = 1; if (n->mine) mag[i][0]->go->pos = fm == i ? (act == 3 ? Vec3{0, 0.8f - magOff, 0} : Vec3{0, 2, 0}) : Vec3{0, -5, (float)i}; NetById(oid[i])->heldHand = 9; NetById(oid[i])->heldLocal = ownMag == i; }
            g_held[1] = {}; if (fm >= 0) g_held[1].vrb = (Il2CppObject*)VrbOf(mag[fm][0]), g_held[1].interactable = (Il2CppObject*)InterOf(mag[fm][0]);
            if (!NetById(5001)->mine) s1->pos = {0, 1, shown};  // ApplyParts
            RackFrame(now); PartnerFrame(now); MagFrame(now);
            if (g_myRack[1].seq && g_myRack[1].sentAt != said) { said = g_myRack[1].sentAt; HandEntry e = g_myRack[1].last; e.id = 5003; char buf[12 + sizeof(e)]; memcpy(buf, "H3J1", 4); memcpy(buf + 4, &E.peerSession, 4); memcpy(buf + 8, &g_netLevel, 4); memcpy(buf + 12, &e, sizeof(e)); if (R(100) >= 30) { OnPartPacket(buf, sizeof(buf)); if (!R(8)) OnPartPacket(buf, sizeof(buf)); } }
            for (; evAt < E.outbox.size(); evAt++) if (E.outbox[evAt].type == EV_RACK) evs.push_back({now + 0.01 * (1 + R(15)), E.outbox[evAt]});
            for (size_t i = 0; i < evs.size();) if (now >= evs[i].first) { Ev e = evs[i].second; evs.erase(evs.begin() + (long)i); e.a = 5003; ApplyEvent(e); } else i++;
            for (int round = 0; round < 2; round++) {
                std::vector<std::string> l; for (auto& f : M.out) l.push_back(f.data); M.out.clear();
                for (auto& s : l) { uint8_t t = s[0]; if (t != NM_PLEASE && t != NM_ANSWER && t != NM_CLAIM && t != NM_KEEP && t != NM_YES) continue; double due = fmax(lastAt, now + 0.004 * (1 + R(30))); lastAt = due; swapId(s, 1); if (t == NM_PLEASE) swapId(s, 19); if (t == NM_ANSWER) swapId(s, 20); wire.push_back({due, s}); if ((t == NM_PLEASE || t == NM_ANSWER) && !R(8)) wire.push_back({due, s}); }
                while (!wire.empty() && wire.front().at <= now) { std::string s = wire.front().s; wire.pop_front(); if (s[0] == NM_ANSWER && s[18]) did[s[13] == 1 ? 8 : 9]++; uint32_t id; memcpy(&id, &s[1], 4); bool was = NetById(5003)->mine; if (trace) printf("  %d: msg %d for %u what %d | mags mine %d/%d %d/%d well %d %d rounds %d/%d %d/%d\n", step, s[0], id, s.size() > 13 ? s[13] : 0, NetById(5002)->mine, NetById(5004)->mine, NetById(5006)->mine, NetById(5008)->mine, inWell(0), inWell(1), MagRounds(mag[0][0]->go), MagRounds(mag[0][1]->go), MagRounds(mag[1][0]->go), MagRounds(mag[1][1]->go)); ReadMessage(s); if (was && !NetById(5003)->mine) { if (ownHeld && s[0] != NM_KEEP) fail(F_LOST, "the friend took the gun out of the owner's hand"); ownHeld = ownSlide = false; FLD(h2, RH_HELD, bool) = false; } } }
            for (int i = 0; i < 2; i++) if (ownMag == i && !NetById(oid[i])->mine) ownMag = -1;
            if (friendHas && !NetById(5001)->mine) friendHas = false; NetById(5001)->heldLocal = friendHas; NetById(5003)->heldLocal = ownHeld;
            if (NetById(5003)->mine) hk_SelfUpdate((Il2CppObject*)CompOf(mine->go, &kFirearm), nullptr); hk_SelfUpdate((Il2CppObject*)CompOf(his->go, &kFirearm), nullptr);
            // ==== what always holds ====
            if (g_mx.bad & 1) fail(F_WORK, "the friend's copy worked its own bolt"); if (g_mx.bad & 2) fail(F_WORK, "both work the action: the owner's hand is on it and the friend moved it"); g_mx.bad = 0;
            if (FLD(h2, RH_HELD, bool) != ownSlide) fail(F_HAND, "the owner's hand was thrown off the slide");
            if (!NetById(5001)->mine && !NetById(5003)->mine) { if (wire.empty()) fail(F_OWNER, "the gun belongs to nobody"); }
            if (inWell(0) && inWell(1)) fail(F_COUNT, "two magazines in the well");
            if (PartnerHolding(1) && !g_mxGrip) fail(F_HOLD, "a hold without a hand");
            did[10] += ownSlide && PartnerHolding(1) && g_myRack[1].gun; if (wire.empty() && evs.empty()) { settled++; int sum = g_mx.chamber + g_mx.breech + g_mx.thrown + g_mx.fired, owners = 0; for (int i = 0; i < 2; i++) { bool f = NetById(fid[i])->mine, o = NetById(oid[i])->mine; owners += (f + o == 1); sum += MagRounds(mag[i][f ? 0 : 1]->go); }
                if (NetById(5001)->mine + NetById(5003)->mine != 1) fail(F_OWNER, "the gun has two owners"); if (owners != 2) fail(F_OWNER, "a magazine has two owners, or none"); if (sum != total) { char b[120]; snprintf(b, sizeof(b), "%d rounds instead of %d", sum, total); fail(F_COUNT, b); } } };
        for (step = 1; step <= steps && firstBad < 3; step++) {
            // the owner
            if (NetById(5003)->mine && ownHeld) {
                if (ownSlide) { if (!R(3)) MixMove(R(101) * 0.01f); if (!R(25)) ownSlide = false; }
                else if (!R(60)) ownSlide = true, did[0]++;
                else if (!R(40) && g_mx.chamber && FLD(b2, RB_POS, float) <= 0) g_mx.chamber = 0, g_mx.fired++, MixMove(1), did[1]++;
                if (!R(150)) { if (FLD(well, O_WELL_MAG, FObj*)) { int i = inWell(1); Unjoin(well); ownMag = R(2) ? i : -1; } else for (int i = 0; i < 2; i++) if (NetById(oid[i])->mine && g_magOut[0].id != oid[i] && g_magOut[1].id != oid[i] && !FLD(well, O_WELL_MAG, FObj*) && KeyVrb(NetById(oid[i])->key) == NetById(oid[i])->key) { ownMag = -1; JoinInto(mag[i][1]->go, mine->go); FLD(well, O_WELL_LOCKED, bool) = true; did[2]++; } }
                if (!R(400)) ownHeld = ownSlide = false, did[3]++;
            } else if (!R(60)) { if (!NetById(5003)->mine) { if (!friendHas && !noSwap && wire.empty()) MakeMine(5003), ownHeld = NetById(5003)->mine; if (trace) printf("  %d: the owner takes the gun back\n", step); } else ownHeld = true; }
            if (ownMag >= 0 && !R(80)) ownMag = -1;
            FLD(h2, RH_HELD, bool) = ownSlide;
            // the friend
            int fm = friendMag();
            if (friendHas) { if (!R(100)) friendHas = false; }
            else if (busy-- <= 0) {
                if (act) { act = 0; g_mxGrip = false; busy = 3 + R(20); if (fm >= 0 && R(2)) Drop(1); }
                else if (fm >= 0) { act = 3; magOff = 0.3f; busy = 25 + R(50); }
                else if (!noSwap && !ownHeld && !R(3) && NetById(5003)->mine && NetById(5001)->kind == NK_WORLD && FLD(b2, RB_POS, float) <= 0 && wire.empty()) { tell(); MakeMine(5001); friendHas = NetById(5001)->mine; did[4]++; if (trace) printf("  %d: the friend takes the gun\n", step); }
                else { act = noMag || R(2) ? 1 : 2; pull = pullTo = magOff = 0; g_mxGrip = false; busy = 20 + R(80); }
            } else if (act == 1) { if (!g_mxGrip) g_mxGrip = true, did[5]++; if (!R(8)) pullTo = R(3) ? (R(2) ? 0.056f : 0) : R(56) * 0.001f; pull += (pullTo - pull) * 0.5f; if (!R(100)) g_mxGrip = false; }
            else if (act == 2) { if (!g_mxGrip) g_mxGrip = true, did[6]++; if (magOff < 0.06f && !R(3)) magOff += 0.02f; if (fm >= 0) act = 0, busy = R(20); }
            else if (act == 3) { if (magOff > 0) magOff = fmaxf(0.f, magOff - 0.02f); }
            frame(false);
        }
        // ==== both let go: nothing stays ====
        act = 0; g_mxGrip = false; ownSlide = FLD(h2, RH_HELD, bool) = false; friendHas = false; ownMag = -1; Drop(1); for (int i = 0; i < 220; i++) frame(true);
        if (firstBad < 3) { bool racked = false; for (auto& r : g_racked) racked |= r.second.gun || r.second.due; if (trace) { printf("  end: holds %d %d, requests %d", PartnerHolding(0), PartnerHolding(1), (int)g_partnerReqs.size()); for (auto& r : g_racked) printf(", %u: due %d engaged %d gun %d", r.first, r.second.due, r.second.engaged, r.second.gun != 0); printf(" 5003 mine %d\n", NetById(5003)->mine); } if (PartnerHolding(0) || PartnerHolding(1) || g_partnerReqs.size() || racked) fail(F_STUCK, "a hold, a request or a rack is left over after both let go");
            if (!FLD(b2, RB_MAIN, bool)) fail(F_STUCK, "the bolt's spring stays off"); if (NetById(5003)->mine && VrbOf(mine)->kin) fail(F_STUCK, "the owner's gun stays held still"); if (NetById(5001)->mine && VrbOf(his)->kin) fail(F_STUCK, "the friend's gun stays held still");
            for (int i = 0; i < 2; i++) for (int k = 0; k < 2; k++) if (NetById(k ? oid[i] : fid[i])->mine && VrbOf(mag[i][k])->kin) fail(F_STUCK, "a magazine stays held still with its owner");
            if (NetById(5003)->mine && RK.ok) { ownHeld = true; FLD(b2, RB_POS, float) = 0; for (int i = 0; i < 20; i++) frame(true); int k = g_racks; const bool usable = NetById(5003)->mine; if (trace) printf("  end: kind %d, 5003 mine %d, shown at %.3f, theirs %.2f, mag %d\n", NetById(5001)->kind, usable, s1->pos.z, FLD(b2, RB_POS, float), friendMag()); rest = {0, 1.02f, 0}; frame(true); g_mxGrip = true; act = 1; pull = 0; frame(true); for (int i = 0; i < 25; i++) pull = 0.0025f * i, frame(true); for (int i = 0; i < 20; i++) frame(true); g_mxGrip = false; act = 0; for (int i = 0; i < 40; i++) frame(true); if (trace) printf("  end: racks %d, no %d ends %d base %.2f times %d\n", g_racks - k, g_myRack[1].hold, g_myRack[1].ends, g_myRack[1].base, g_myRack[1].times); if (g_racks != k + 1) fail(F_STUCK, "after all that the friend can't rack it any more"); else did[7]++; } }
        for (FObj* o : {his, mine, mag[0][0], mag[0][1], mag[1][0], mag[1][1]}) Kill(o->go);
    }
    clock_gettime(CLOCK_MONOTONIC, &r1); printf("  mix: %.1f s; the owner's hand on the slide %d, fired %d, magazines in %d, dropped %d; the gun taken over %d; the friend's hand on the slide %d, on the magazine %d; racked after %d; yes to magazine out %d, in %d; both hands on the slide for %d steps; %d quiet moments\n", (r1.tv_sec - r0.tv_sec) + (r1.tv_nsec - r0.tv_nsec) * 1e-9, did[0], did[1], did[2], did[3], did[4], did[5], did[6], did[7], did[8], did[9], did[10], settled);
    static const char* const kSay[F_N] = {"mix: only one of the two works the action at a time (120)", "mix: the owner's hand is never thrown off its part (120)", "mix: the gun and each magazine have one owner (120)", "mix: the gun never leaves the owner's hand by the friend's doing (120)", "mix: no round is lost or made, one magazine in the well at most (120)", "mix: no hold without a hand (120)", "mix: both let go: nothing stays held, still or blocked (120)"};
    for (int k = 0; k < F_N; k++) check(!fails[k], kSay[k]);
    g_mxGrip = false; Drop(1); EndHold(1, PE_GONE, NowSec()); g_net.clear(); g_actItems.clear(); g_racked.clear(); M.out.clear(); E.outbox.clear(); g_partnerReqs.clear(); g_partnerDone.clear(); g_magGifts.clear(); g_magIn[0] = {}; g_magIn[1] = {}; g_magSlide[0] = {}; g_magSlide[1] = {}; g_magOut[0] = {}; g_magOut[1] = {}; for (auto& r : g_myRack) r = MyRack(); for (auto& t : g_theirPart) t = TheirPart();
    il2cpp_runtime_invoke = wasInvoke; orig_SelfUpdate = origWas; PT = ptWas; RK = rkWas; MG = mgWas; AC = acWas; NA.SelfLoading = selfWas; g_netPlayer = playerWas; IT.offHoldInteractable = holdIn; g_netLevel = levelWas; hand->go = goWas; hand->pos = handWas; hand->rot = rotWas; g_handT[1]->pos = htWas; g_held[0] = held0; g_held[1] = held1; FLD(hand, 0x30, FObj*) = nullptr; g_skew = skewWas; g_lastRecv = NowSec();
}
