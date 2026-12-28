// Checks 1962 to 1966
enum { MM_FITS = 1901, MM_TYPE, MM_COMP, MM_ROOT, MM_POSE, MM_GRAB, MM_PRESSED, MM_BUTTON, MM_HASINT, MM_TICK, MM_UNAFFIX, MM_GRIP };
enum { MMW_INT = 0x40, MMW_OFS = 0x48, MMW_LOCKAT = 0x4c, MMW_HAD = 0x54, MMW_HELD = 0x29 };
struct MagSim { FObj *well[2] = {}; bool push = false, button = false, grip = false; int sides = 3; };
static MagSim g_ms;
static decltype(il2cpp_runtime_invoke) g_msWas = nullptr;
static float& MmDepth(FObj* w) { return FLD(FLD(w, MMW_INT, FObj*), 0x20, float); }
static Il2CppObject* MagMixInvoke(const MethodInfo* m, void* self, void** a, Il2CppObject** exc) {
    static struct { void* k; void* mon; union { bool v; float p[7]; }; } box = {}; FObj* w = (FObj*)self;
    auto yes = [&](bool v) { *exc = nullptr; box.v = v; return (Il2CppObject*)&box; };
    if (m == PT.mGrip) return yes(g_ms.grip && self == g_hand[1]);
    if (m == MG.mPressed) return yes(g_ms.push && w == g_ms.well[1]);
    if (m == MG.mButton) return yes(g_ms.button && *(int*)a[0] == 0 && *(int*)a[1] == 1);
    if (m == MG.mHasInt) { *(int*)a[1] = 0; *(int*)a[2] = g_ms.sides; return yes(true); }
    if (m == MG.mFits) return yes(true);
    if (m == MG.mCompound) return yes(false);
    if (m == MG.mType) { *exc = nullptr; return (Il2CppObject*)self; }
    if (m == MG.mRoot) { *exc = nullptr; return (Il2CppObject*)CompOf(w->go, &kInter); }
    if (m == MG.mPose) { *exc = nullptr; float p[7] = {0, -0.1f - 0.08f * (1 - *(float*)a[0]), 0, 0, 0, 0, 1}; memcpy(box.p, p, sizeof(p)); return (Il2CppObject*)&box; }
    if (m == MG.mGrab) { *exc = nullptr; Grab(self == g_hand[1], CompOf(((FObj*)a[0])->go, &kStorable), true); return nullptr; }
    if (m == NA.mWellInsert) {
        FObj* mg = (FObj*)a[0]; float at = *(float*)a[1]; if (FLD(w, O_WELL_MAG, FObj*) || FLD(mg, O_MAG_RECENT, float) > 1e8f) return yes(false);
        if (at < 0) { at = (mg->go->pos.y - (w->go->pos.y - 0.18f)) / 0.08f; if (at < -0.15f || at > 0.4f || fabsf(mg->go->pos.x - w->go->pos.x) > 0.03f) return yes(false); at = at < 0 ? 0 : at; }
        JoinInto(mg->go, w->go); FObj* in = New(&kObj); FLD(in, 0x20, float) = at; FLD(w, MMW_INT, FObj*) = in; FLD(w, MMW_HAD, bool) = false; return yes(true); }
    if (m == MG.mUnaffix) { *exc = nullptr; FObj *gv = w, *mv = (FObj*)a[0], *c = FLD(mv, O_VRB_PARENT, FObj*); if (c && FLD(gv, O_VRB_PARENT, FObj*) == c) FLD(mv, O_VRB_PARENT, FObj*) = nullptr, FLD(c, O_COMP_CHILDREN, char*) = MkList({gv}); return nullptr; }
    if (m == NA.mWellRemove) { *exc = nullptr; if (FObj* mg = FLD(w, O_WELL_MAG, FObj*)) { if (FLD(CompOf(mg->go, &kVrb), O_VRB_PARENT, FObj*)) Unjoin(w); else FLD(w, O_WELL_MAG, FObj*) = nullptr, FLD(mg, O_MAG_WELL, FObj*) = nullptr, FLD(w, O_WELL_LOCKED, bool) = false; } return nullptr; }
    if (m == MG.mTick) {  // the copy's well, run by the mod: as in partmag.inc's test
        *exc = nullptr; FObj* mg = FLD(w, O_WELL_MAG, FObj*); if (!mg) return nullptr;
        float &pos = MmDepth(w), &ofs = FLD(w, MMW_OFS, float); bool &had = FLD(w, MMW_HAD, bool), &lock = FLD(w, O_WELL_LOCKED, bool); const float was = pos; FObj* st = FLD(g_hand[1], O_HOLD, FObj*); FObj* h = st && st->go == mg->go ? g_hand[1] : nullptr;
        if (h && !had) ofs = pos * 0.08f - h->pos.y; had = h != nullptr;
        if (lock) { pos = 1; return nullptr; }
        const float want = h ? (h->pos.y + ofs) / 0.08f : pos - 0.3f; pos += (want - pos) * (h ? 0.7f : 1); if (was < 0.8f && pos >= 0.8f && want < 1.05f) pos = 0.799f;
        if (pos >= 1 || (was >= 0.8f && pos > was)) pos = 1, lock = true; else if (pos <= -0.1f) { if (h) mg->go->pos = h->pos; FLD(w, O_WELL_MAG, FObj*) = nullptr; FLD(mg, O_MAG_WELL, FObj*) = nullptr; }
        return nullptr; }
    return g_msWas(m, self, a, exc);
}
static void MagMixTest(const std::function<void(bool, const char*)>& check) {
    if (getenv("MAGNATIVE_OFF") || getenv("MAGOUT_OFF") || getenv("MAGIN_OFF")) return;
    auto ptWas = PT; auto mgWas = MG; auto wasInvoke = il2cpp_runtime_invoke; g_msWas = wasInvoke; auto playerWas = g_netPlayer; size_t holdIn = IT.offHoldInteractable;
    FObj *hand = g_hand[1], *hp = New(&kTr), *goWas = hand->go; Vec3 hand0Was = g_hand[0]->pos, handWas = hand->pos, htWas = g_handT[1]->pos; auto rotWas = hand->rot; uint32_t levelWas = g_netLevel; auto held0 = g_held[0], held1 = g_held[1]; const double skewWas = g_skew, sinceWas = g_playerSince;
    PT.tried = PT.ok = true; PT.offHover = 0x30; PT.offAnimator = 0; PT.offNoGrab = 0; PT.mGrip = MI(MM_GRIP); PT.mTrigger = PT.mSetGrab = PT.mTimerSet = nullptr;
    IT.offHoldInteractable = O_HOLD_IN; g_netPlayer = (Il2CppObject*)g_player; hand->go = nullptr; hand->rot = {0, 0, 0, 1}; FLD(hand, 0x30, FObj*) = hp;
    MG = {}; MG.tried = MG.ok = MG.relOk = true; MG.offInternal = 0x68; MG.offGps = 0x70; MG.offGp = 0x20; MG.mPose = MI(MM_POSE); MG.mFits = MI(MM_FITS); MG.mType = MI(MM_TYPE); MG.mCompound = MI(MM_COMP); MG.mRoot = MI(MM_ROOT); MG.mGrab = MI(MM_GRAB);
    FObj* input = New(&kObj); MG.relType = (Il2CppObject*)&kMagRel; MG.trigType = (Il2CppObject*)&kMagRelTrig; MG.inputType = (Il2CppObject*)&kObj; MG.offRelWell = 0x28; MG.offRelGrab = 0x38; MG.offRelSides = 0x3c; MG.offTrigWell = 0x20; MG.offWellHeld = MMW_HELD;
    MG.mPressed = MI(MM_PRESSED); MG.mButton = MI(MM_BUTTON); MG.input = il2cpp_gchandle_new((Il2CppObject*)input, false); MG.mHasInt = MI(MM_HASINT); MG.offInts = 0x78; MG.offIntId = 0x20; MG.offIntSides = 0x28;
    MG.mTick = MI(MM_TICK); MG.mUnaffix = MI(MM_UNAFFIX); MG.offInteg = MMW_INT; MG.offPos = 0x20; MG.offLockAt = MMW_LOCKAT;
    il2cpp_runtime_invoke = MagMixInvoke;
    auto& magEntry = g_partnerParts[kMagPart]; auto heldWas = magEntry.held;
    double frameTook = 0.011, clock = NowSec(); const int reps = getenv("MM_REPS") ? atoi(getenv("MM_REPS")) : 1; const bool trace = getenv("MM_TRACE"); const int only = getenv("MM_SEED") ? atoi(getenv("MM_SEED")) : 0, steps = getenv("MM_STEPS") ? atoi(getenv("MM_STEPS")) : 4000, seeds = getenv("MM_SEEDS") ? atoi(getenv("MM_SEEDS")) : 30;
    enum { F_OWNER, F_ROUNDS, F_TWO, F_STUCK, F_N }; int fails[F_N] = {}; enum { D_PUSH, D_HOLD, D_OUT, D_IN, D_PUP, D_GIFT, D_OWNIN, D_OWNOUT, D_GUN, D_LATE, D_FIRE, D_AGAIN, D_QUIET, D_N }; int did[D_N] = {}; timespec r0, r1; clock_gettime(CLOCK_MONOTONIC, &r0);
    const uint32_t fid[2] = {1302, 1306}, oid[2] = {1304, 1305};
    auto puppetOn = [](FObj* gp) { TestPuppet(1, gp); };  // partmag.inc of the tests
    auto myPuppet = [](bool on) { TestMyPuppet(1, on ? 1301 : 0); };
    auto clean = [&]() {
        Drop(0); Drop(1); g_held[0] = {}; g_held[1] = {}; g_ms.grip = g_ms.push = g_ms.button = false; puppetOn(nullptr); myPuppet(false); magEntry.held = heldWas; EndHold(1, PE_GONE, NowSec()); g_net.clear(); g_net.reserve(16); M.out.clear(); g_partnerReqs.clear(); g_partnerDone.clear(); g_magGifts.clear(); g_magTell.clear();
        for (int h = 0; h < 2; h++) { g_magNat[h] = {}; g_magIn[h] = {}; g_magSlide[h] = {}; g_magSlideTheir[h] = {}; g_magTheir[h] = {}; g_magOut[h] = {}; g_magOff[h] = {}; g_magSlideSaid[h].ends = 0; } for (auto& r : g_magShow) r = MagShow(); g_magSoft.clear(); g_magNatBad = 0; for (auto& t : g_theirPart) t = TheirPart(); };
    for (int n = 0, many = only ? 1 : seeds; n < many * reps; n++) {  // MM_REPS=n: so many times, each with pictures a hair longer
        const int seed = only ? only : 1 + n % many; frameTook = 0.011 + 2e-6 * (n / many);
        uint32_t rs = 6151u * (uint32_t)seed + 29; auto R = [&](int n) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return (int)(rs % (uint32_t)n); };
        int step = 0, firstBad = 0, stillAt[2][2] = {{-1, -1}, {-1, -1}}; auto fail = [&](int k, const char* what) { fails[k]++; if (firstBad++ < 3) printf("  magmix: seed %d step %d: %s (MM_SEED=%d, picture %d)\n", seed, step, what, seed, n / many + 0); };
        if (trace) printf("  magmix begins: %d\n", seed);
        clean(); const int kind = seed % 5;
        g_havePeer = g_haveRemote = true; g_mySession = 6; E.peerSession = 5; g_netLevel = 7; g_ms = MagSim(); g_ms.sides = kind == 4 ? 1 : 3;
        FObj *gun[2], *mag[2][2], *gps[2][2]; for (int k = 0; k < 2; k++) { gun[k] = MakeItem("Item_Pistol", {500.f + 20 * k, 1, 0}, 0); g_ms.well[k] = CompOf(gun[k]->go, &kWell); FLD(g_ms.well[k], MMW_LOCKAT, float) = 0.8f; FLD(g_ms.well[k], MMW_INT, FObj*) = New(&kObj);
            if (kind < 2) { FObj* r = New(&kMagRel); r->go = gun[k]->go; FLD(r, 0x28, FObj*) = g_ms.well[k]; FLD(r, 0x38, int) = kind; FLD(r, 0x3c, int) = 3; gun[k]->go->comps.push_back(r); }
            for (int i = 0; i < 2; i++) { FObj *m = mag[i][k] = MakeItem("Item_Mag", {500.f + 20 * k, -5, (float)i}, 0), *e = New(&kObj), *gp = gps[i][k] = New(&kObj), *s = CompOf(m->go, &kMagazine); gp->go = m->go; FLD(e, 0x20, FObj*) = gp; FLD(s, 0x70, void*) = MkArray({e}); SetMagRounds(m->go, i ? 11 : 17);
                if (kind == 2 || kind == 4) { FObj *l = New(&kObj), *id = New(&kObj); FLD(l, 0x20, FObj*) = id; FLD(l, 0x28, int) = 3; FLD(s, 0x78, void*) = MkArray({l}); } } }
        FObj *w1 = g_ms.well[0], *w2 = g_ms.well[1]; JoinInto(mag[0][1]->go, gun[1]->go); FLD(w2, O_WELL_LOCKED, bool) = true; MmDepth(w2) = 1; int truth[2] = {17, 11}, fired = 0; (void)fired;
        auto add = [&](uint32_t id, FObj* o, bool my, uint8_t k, uint32_t parent) { g_net.emplace_back(); NetItem& n = g_net.back(); n.id = id; n.epoch = 3; n.mine = my; n.kind = k; n.parent = parent; n.key = (Il2CppObject*)VrbOf(o); n.cur = GoPose(KeyGo(n.key)); n.init = true; };
        add(1301, gun[0], false, NK_RIGHT, 0); add(1303, gun[1], true, 0, 0); for (int i = 0; i < 2; i++) add(fid[i], mag[i][0], false, i ? NK_WORLD : NK_ITEM, i ? 0 : 1301), add(oid[i], mag[i][1], true, 0, 0);
        GuardCopy(*NetById(1301)); for (int i = 0; i < 2; i++) GuardCopy(*NetById(fid[i])), MakeFollower(*NetById(fid[i])), VrbOf(mag[i][0])->kin = true;
        // ==== who does what ====
        bool lateToo = true, ownHeld = true, friendHas = false, ownOn = false, pupMode = false; int ownMag = -1, act = 0, busy = 10, pushFor = 0, btnFor = 0, pup = -1, pupLag = 0, gift = -1, giftAge = 0; float y = 0.3f, to = 0.3f, low[2] = {-5, -5}, fall[2] = {};  // low: where a loose one of the owner's is; it stays at the mouth while it's given, or falls
        struct Msg { double at; std::string s; }; std::deque<Msg> wire[2]; double lastAt[2] = {}, slideSaid = -1e9, tellSaid[2] = {-1e9, -1e9};  // [0] what the friend's game says, [1] what the owner's says
        auto inWell = [&](int k, int i) { return FLD(g_ms.well[k], O_WELL_MAG, FObj*) == CompOf(mag[i][k]->go, &kMagazine); };
        auto friendMag = [&]() { FObj* st = FLD(hand, O_HOLD, FObj*); return st == mag[0][0] ? 0 : st == mag[1][0] ? 1 : -1; };
        auto mine = [&](uint32_t id) { return NetById(id)->mine; };
        auto swapV = [](uint32_t v) { return v == 1301 ? 1303u : v == 1303 ? 1301u : v == 1302 ? 1304u : v == 1304 ? 1302u : v == 1305 ? 1306u : v == 1306 ? 1305u : v; };
        auto swapId = [&](std::string& s, size_t o) { uint32_t v; if (s.size() < o + 4) return v = 0u; memcpy(&v, &s[o], 4); const uint32_t was = v; v = swapV(v); memcpy(&s[o], &v, 4); return was; };
        auto post = [&](int dir, const std::string& s, double now) { double due = now + (!lateToo || R(40) ? 0.004 * (1 + R(25)) : (did[D_LATE]++, 1.7)); due = lastAt[dir] = fmax(due, lastAt[dir]); wire[dir].push_back({due, s}); };
        auto quiet = [&]() { return wire[0].empty() && wire[1].empty() && M.out.empty(); };
        auto tell = [&]() {  // where each game shows what's the other one's
            const bool gunO = mine(1303), gunF = mine(1301);
            if (!gunF && gunO) NetById(1301)->kind = ownHeld ? NK_RIGHT : NK_WORLD;
            if (gunF && !gunO) NetById(1303)->kind = friendHas ? NK_RIGHT : NK_WORLD;
            for (int i = 0; i < 2; i++) { NetItem *f = NetById(fid[i]), *o = NetById(oid[i]);
                if (!f->mine && o->mine) { const bool in = inWell(1, i); f->kind = in ? NK_ITEM : ownMag == i ? NK_LEFT : NK_WORLD; f->parent = in ? 1301 : 0; f->flags = in && FLD(w2, O_WELL_LOCKED, bool) ? NF_LOCKED : 0; f->cur = in ? Pose{500, 0.9f, 0, 0, 0, 0, 1} : Pose{500, low[i], low[i] < 0 ? (float)i : 0, 0, 0, 0, 1}; if (KeyVrb(f->key) == f->key) mag[i][0]->go->pos = PosOf(f->cur); if (R(2)) SetMagRounds(mag[i][0]->go, truth[i]); f->unplaced = 0; }
                if (f->mine && !o->mine) { const bool in = inWell(0, i) && gunF; o->kind = in ? NK_ITEM : friendMag() == i ? NK_RIGHT : NK_WORLD; o->parent = in ? 1303 : 0; o->flags = in ? NF_LOCKED : 0; o->cur = in ? Pose{520, 0.9f, 0, 0, 0, 0, 1} : Pose{520, -5, (float)i, 0, 0, 0, 1}; if (KeyVrb(o->key) == o->key) mag[i][1]->go->pos = PosOf(o->cur); if (R(2)) SetMagRounds(mag[i][1]->go, truth[i]); o->unplaced = 0; } } };
        auto ownerWell = [&]() {  // the game's own: MagazineWell.Update of the owner's gun
            FObj* mg = FLD(w2, O_WELL_MAG, FObj*); const int i = mg ? inWell(1, 1) : -1; bool &lock = FLD(w2, O_WELL_LOCKED, bool); FLD(w2, MMW_HELD, bool) = false;
            if (!mg || !mine(1303) || !mine(oid[i])) return;
            const bool pu = pup == i, bt = pu && g_ms.button && (kind == 1 || kind == 2); FLD(w2, MMW_HELD, bool) = ownOn || pu;
            if (lock && (g_ms.push || bt || (kind == 3 && ((pu && y < 0.85f) || ownOn)))) lock = false;
            float& d = MmDepth(w2); if (lock) { d = 1; return; }
            d -= pu ? fmaxf(0.f, fminf(0.3f, d - (y - 0.82f) / 0.08f)) : ownOn ? 0.1f : 0.25f; if (d > 0) return;
            Unjoin(w2); if (ownOn && !pu) ownMag = i, ownOn = false, did[D_OWNOUT]++; if (pu) gift = i, giftAge = 0; };
        auto frame = [&](bool calm) {
            clock += frameTook, g_skew += clock - NowSec(); const double now = clock;  /* its own clock: a PC that's busy changes nothing */ g_lastRecv = now; if (!R(3) || calm) tell();
            const Vec3 at = {500, y, 0}; hand->pos = hp->pos = g_handT[1]->pos = at; const int fm = friendMag();
            for (int i = 0; i < 2; i++) { NetItem *f = NetById(fid[i]), *o = NetById(oid[i]); f->heldLocal = f->mine && (fm == i || (friendHas && inWell(0, i))); f->heldHand = fm == i ? 1 : 9; if (f->mine && fm == i && g_magNat[1].mag != f->id) mag[i][0]->go->pos = at; else if (f->mine && g_magNat[1].mag != f->id && KeyVrb(f->key) == f->key) mag[i][0]->go->pos = {500, -5, (float)i};
                o->heldLocal = o->mine && (ownMag == i || (ownHeld && inWell(1, i))); o->heldHand = 9; if (o->mine) o->lastKind = inWell(1, i) ? NK_ITEM : ownMag == i ? NK_LEFT : NK_WORLD, o->lastParent = inWell(1, i) ? 1303 : 0; if (f->mine) f->lastKind = inWell(0, i) && mine(1301) ? NK_ITEM : fm == i ? NK_RIGHT : NK_WORLD, f->lastParent = f->lastKind == NK_ITEM ? 1301 : 0; }
            NetById(1303)->heldLocal = ownHeld && mine(1303); NetById(1301)->heldLocal = friendHas && mine(1301); for (uint32_t id : {1301u, 1303u}) { NetItem* g = NetById(id); g->lastKind = g->heldLocal ? NK_RIGHT : NK_WORLD; }
            g_held[0] = {}; g_held[1] = {}; if (ownMag >= 0) g_held[0].vrb = (Il2CppObject*)VrbOf(mag[ownMag][1]); if (fm >= 0) g_held[1].vrb = (Il2CppObject*)VrbOf(mag[fm][0]), g_held[1].interactable = (Il2CppObject*)InterOf(mag[fm][0]);
            for (int i = 0; i < 2; i++) { bool given = false; for (auto& o : g_magOut) given |= o.id == oid[i]; if (inWell(1, i) || (given && low[i] > 0)) low[i] = 0.82f, fall[i] = 0; else if (ownMag == i || mine(fid[i])) low[i] = -5; else fall[i] += 9.8f * 0.011f, low[i] = fmaxf(-5.f, low[i] - fall[i] * 0.011f); }
            const bool first = R(2); if (first) ownerWell();
            PartnerFrame(now); MagFrame(now);
            if (!first) ownerWell();
            // the friend's hand as a real one over there
            if (pupMode && PartnerHolding(1) && g_partHold[1].entry == kMagPart) { const int i = g_partHold[1].which == fid[1]; if (pup < 0 && gift < 0 && ++pupLag > 5 && ownHeld && mine(1303) && mine(oid[i]) && inWell(1, i) && ownMag != i) pup = i, did[D_PUP]++; }
            else if (pup >= 0 && gift < 0 && ++pupLag > 10) pup = -1, pupLag = 0;
            if (gift >= 0) { NetItem* o = NetById(oid[gift]); if (++giftAge == 3 && o->mine) { o->heldLocal = false; o->lastKind = 255; Wr w; w.u8(200), w.u32(oid[gift]), w.u32(o->epoch); PutMagRounds(w, *o); w.u8((uint8_t)gift); post(1, w.s, now); } if (!o->mine || giftAge > 180 || (!pupMode && giftAge > 30)) gift = pup = -1, pupLag = 0; else o->lastKind = 255; }
            puppetOn(pup >= 0 ? gps[pup][1] : nullptr);
            // ==== the wire ====
            for (auto& s : g_magTell) for (int i = 0; i < 2; i++) if (s.mag == oid[i] && s.sent != tellSaid[i]) { tellSaid[i] = s.sent; if (R(100) < 30) continue; HandEntry e = s.last; e.id = 1301; e.a[1] = (float)fid[i]; char buf[12 + sizeof(e)]; memcpy(buf, "H3J1", 4); memcpy(buf + 4, &E.peerSession, 4); memcpy(buf + 8, &g_netLevel, 4); memcpy(buf + 12, &e, sizeof(e)); OnPartPacket(buf, sizeof(buf)); }
            if (g_magSlideSaid[1].sentAt != slideSaid && g_magSlideSaid[1].last.kind == PK_MAG) { slideSaid = g_magSlideSaid[1].sentAt; HandEntry e = g_magSlideSaid[1].last; e.id = 1303; e.a[1] = (float)swapV((uint32_t)e.a[1]); char buf[12 + sizeof(e)]; memcpy(buf, "H3J1", 4); memcpy(buf + 4, &E.peerSession, 4); memcpy(buf + 8, &g_netLevel, 4); memcpy(buf + 12, &e, sizeof(e)); if (R(100) >= 30) OnPartPacket(buf, sizeof(buf)); }
            for (int round = 0; round < 2; round++) {
                std::vector<std::string> l; for (auto& f : M.out) l.push_back(f.data); M.out.clear();
                for (auto& s : l) { const uint8_t t = s[0]; if (t != NM_PLEASE && t != NM_ANSWER && t != NM_CLAIM && t != NM_KEEP && t != NM_YES && t != NM_GONE && t != NM_ROUNDS) continue; const uint32_t id = swapId(s, 1); const int dir = id == 1301 || id == 1302 || id == 1306 ? 0 : 1; if (t == NM_PLEASE) swapId(s, 19); if (t == NM_ANSWER) swapId(s, 20);
                    uint32_t gave = 0; if (s.size() >= 24) memcpy(&gave, &s[20], 4); if (t == NM_ANSWER && s[13] == 1 && s[18] && pup >= 0 && gave == fid[pup]) /* that one: their real hand may still have the other one, that nobody took yet */ fail(F_TWO, "taken out for the friend with their real hand on it"); if (trace) printf("  %d: %s says %d for %u, what %d, yes %d\n", step, dir ? "owner" : "friend", t, id, s.size() > 13 ? s[13] : 0, s.size() > 18 ? s[18] : 0);
                    post(dir, s, now); if ((t == NM_PLEASE || t == NM_ANSWER) && !R(8)) post(dir, s, now); }
                for (int dir = 0; dir < 2; dir++) while (!wire[dir].empty() && wire[dir].front().at <= now) {
                    std::string s = wire[dir].front().s; wire[dir].pop_front();
                    if ((uint8_t)s[0] == 200) {  // puppet.inc's PupGifts
                        Rd r(s); r.u8(); const uint32_t id = swapV(r.u32()), ep = r.u32(); std::vector<NetItem::RoundList> l2; const bool known = GetMagRounds(r, &l2); NetItem* c = NetById(id); if (!PartnerHolding(1) || !pupMode || g_partHold[1].which != id || c->mine) continue;
                        if (HostOf(*c)) DetachBody(c->key); if (ep > c->epoch) c->epoch = ep; if (known) c->rounds = l2; PartnerLetGo(1); MakeMine(id); Grab(1, mag[id == fid[1]][0], true); did[D_GIFT]++; continue; }
                    if (s[0] == NM_ANSWER && s[18]) did[s[13] == 1 ? D_OUT : s[13] == 2 ? D_IN : D_LATE]++;
                    if (trace) printf("  %d: arrives %d at the %s; mags mine %d/%d %d/%d, gun %d/%d, theirs has %d%d, copy %d%d, hand %d, rounds %d/%d %d/%d\n", step, s[0], dir ? "friend" : "owner", mine(1302), mine(1304), mine(1306), mine(1305), mine(1301), mine(1303), inWell(1, 0), inWell(1, 1), inWell(0, 0), inWell(0, 1), friendMag(), MagRounds(mag[0][0]->go), MagRounds(mag[0][1]->go), MagRounds(mag[1][0]->go), MagRounds(mag[1][1]->go));
                    ReadMessage(s); if (!mine(1303)) ownHeld = ownOn = false; if (!mine(1301)) friendHas = false; if (ownMag >= 0 && !mine(oid[ownMag])) ownMag = -1; } }
            for (int i = 0; i < 2; i++) for (int k = 0; k < 2; k++) if (!(mine(k ? oid[i] : fid[i]) && VrbOf(mag[i][k])->kin)) stillAt[i][k] = -1; else if (stillAt[i][k] < 0) { stillAt[i][k] = step; if (trace) printf("  %d: %s magazine %d is held still, though it's theirs\n", step, k ? "the owner's" : "the friend's", i); }
            // ==== what always holds ====
            if (FLD(hand, O_HOLD, FObj*) == gun[0] && !friendHas) fail(F_STUCK, "the friend's hand has the gun");
            if (quiet()) { did[D_QUIET]++; for (int i = 0; i < 2; i++) { const bool f = mine(fid[i]), o = mine(oid[i]); if (f + o != 1) { fail(F_OWNER, f ? "a magazine has two owners" : "a magazine has no owner"); break; } const int n = MagRounds(mag[i][f ? 0 : 1]->go); if (n != truth[i]) { char b[100]; snprintf(b, sizeof(b), "magazine %d has %d rounds instead of %d (%s)", i, n, truth[i], f ? "the friend's" : "the owner's"); fail(F_ROUNDS, b); } }
                if (mine(1301) + mine(1303) != 1) fail(F_OWNER, "the gun has two owners, or none"); if (gift < 0 && mine(oid[0]) && mine(oid[1]) && inWell(1, 0) && inWell(1, 1)) fail(F_TWO, "two in the well"); } };
        for (step = 1; step <= steps && firstBad < 3; step++) {
            // the owner
            if (mine(1303) && ownHeld) {
                if (pushFor > 0) pushFor--; else if (!R(120) && kind != 3) pushFor = 3 + R(30), did[D_PUSH]++; g_ms.push = pushFor > 0;
                const int in = inWell(1, 0) ? 0 : inWell(1, 1) ? 1 : -1; const bool shut = FLD(w2, O_WELL_LOCKED, bool);
                if (in >= 0 && shut && truth[in] > 0 && mine(oid[in]) && !mine(1301) && !mine(fid[in]) && !R(150)) truth[in]--, fired++, SetMagRounds(mag[in][1]->go, truth[in]), did[D_FIRE]++;
                if (ownMag < 0 && in >= 0 && gift < 0) { if (ownOn ? !R(40) : !R(200)) ownOn = !ownOn; } else ownOn = false;
                if (ownMag >= 0 && in < 0 && !FLD(w2, O_WELL_MAG, FObj*) && !R(40)) { const int i = ownMag; if (FLD(CompOf(mag[i][1]->go, &kMagazine), O_MAG_RECENT, float) < 1e8f) JoinInto(mag[i][1]->go, gun[1]->go), FLD(w2, O_WELL_LOCKED, bool) = true, MmDepth(w2) = 1, ownMag = -1, did[D_OWNIN]++; }
                if (!R(900)) ownHeld = ownOn = false;
            } else { g_ms.push = false, pushFor = 0; if (!R(60)) { if (mine(1303)) ownHeld = true; else if (!friendHas && quiet()) MakeMine(1303), ownHeld = mine(1303); } }
            if (ownMag >= 0 && !R(150)) ownMag = -1;  // it falls
            if (ownMag < 0 && !R(80) && quiet() && gift < 0) for (int i = 0; i < 2; i++) { bool given = false; for (auto& o : g_magOut) given |= o.id == oid[i]; if (ownMag >= 0 || given || inWell(1, i) || (mine(fid[i]) && (friendMag() == i || inWell(0, i) || g_magNat[1].mag == fid[i]))) continue; if (!mine(oid[i])) MakeMine(oid[i]); if (mine(oid[i])) ownMag = i; }
            // the friend
            const int fm = friendMag(); if (btnFor > 0) btnFor--; else if (!R(60)) btnFor = 2 + R(20); g_ms.button = btnFor > 0; if (R(3)) y += (to - y) * 0.4f;
            if (friendHas) { if (!R(90)) friendHas = false; const int in = inWell(0, 0) ? 0 : inWell(0, 1) ? 1 : -1; if (friendHas && in >= 0 && mine(fid[in]) && !mine(1303) && !mine(oid[in]) && truth[in] > 0 && !R(60))  /* both grabbed it: a shot before the other one's no doesn't count */ truth[in]--, fired++, SetMagRounds(mag[in][0]->go, truth[in]), did[D_FIRE]++; }
            else if (--busy <= 0) {
                if (act) { act = 0; g_ms.grip = false; if (pupMode) pupMode = false, myPuppet(false), magEntry.held = heldWas; to = 0.3f; busy = 5 + R(30); if (fm >= 0 && !R(3)) Drop(1); }
                else if (fm >= 0) act = 3, to = 0.6f, busy = 40 + R(150);
                else if (!R(5) && quiet() && gift < 0) { for (int i = 0; i < 2 && friendMag() < 0; i++) { bool given = false; for (auto& o : g_magOut) given |= o.id == oid[i]; if (inWell(1, i) || inWell(0, i) || ownMag == i || given) continue; if (!mine(fid[i])) MakeMine(fid[i]); if (mine(fid[i])) Grab(1, mag[i][0], true); } busy = 5; }
                else if (!ownHeld && !R(3) && quiet() && gift < 0 && !PartnerHolding(1) && mine(1303) && !mine(1301)) { tell(); MakeMine(1301); friendHas = mine(1301); did[D_GUN]++; }
                else { act = 2; y = to = 0.92f; g_ms.grip = false; busy = 60 + R(250); if (!R(3)) pupMode = true, pupLag = 0, myPuppet(true), magEntry.held = nullptr; }
            } else if (act == 2) {
                if (!g_ms.grip && y > 0.9f) g_ms.grip = true, did[D_HOLD]++; else if (g_ms.grip && !R(25)) to = 0.74f + 0.02f * R(10); if (g_ms.grip && !R(250)) g_ms.grip = false;
                if (pupMode && !R(300) && pup < 0 && PartnerHolding(1)) pupMode = false, myPuppet(false), magEntry.held = heldWas, g_partHold[1].user = 0;  // their game says no to the real hand: the old way goes on
                if (fm >= 0) { act = 0; busy = 3 + R(40); if (pupMode) pupMode = false, myPuppet(false), magEntry.held = heldWas; }
            } else if (act == 3) { if (fm < 0) act = 0; else if (!R(20)) to = R(4) ? (y < 0.79f ? 0.815f : 0.93f) : 0.7f; if (fm >= 0 && !R(400)) Drop(1); }
            frame(false);
        }
        // ==== both let go: nothing stays, and it all works once more ====
        if (firstBad < 3) {
            lateToo = false;  // a hand waits 1 s for a yes, by design: what comes later falls
            act = 0; g_ms.grip = g_ms.push = g_ms.button = false; ownOn = friendHas = false; ownMag = -1; if (pupMode) pupMode = false, myPuppet(false), magEntry.held = heldWas; Drop(1); y = to = 0.3f; for (int i = 0; i < 1500; i++) frame(true);  // 16 s: a question stays open for 15

            if (PartnerHolding(0) || PartnerHolding(1) || g_partnerReqs.size()) fail(F_STUCK, "a hold or a request is left over"); int softs = 0; for (auto& s : g_magSoft) for (int i = 0; i < 2; i++) { FObj* m = (FObj*)il2cpp_gchandle_get_target(s.mag); if (m && m->go == mag[i][0]->go && !(mine(oid[i]) && inWell(1, i))) softs++; if (trace) printf("  let through: %s, magazine %d %d, in their gun %d, at %.2f\n", m && m->go == mag[i][0]->go ? "yes" : "-", i, mine(oid[i]), inWell(1, i), mag[i][0]->go->pos.y); }  // one that sits in their gun and only lies in its copy has to be let through
            if (g_magNat[0].mag || g_magNat[1].mag || g_magOut[0].id || g_magOut[1].id || g_magTheir[0].no || g_magTheir[1].no || g_magSlide[1].mag || g_magSlideTheir[1].mag || g_magOff[1].mag || softs) { static char b[160]; snprintf(b, sizeof(b), "left over: in a copy's well %u, given %u %u, their hand on %u, sliding %u %u, off %u, let through %d", g_magNat[1].mag, g_magOut[0].id, g_magOut[1].id, g_magTheir[1].no ? g_magTheir[1].mag : 0, g_magSlide[1].mag, g_magSlideTheir[1].mag, g_magOff[1].mag, softs); fail(F_STUCK, b); }
            for (auto& r : g_magShow) if (r.mag) fail(F_STUCK, "a magazine is still shown sliding");
            for (int i = 0; i < 2; i++) for (int k = 0; k < 2; k++) if (mine(k ? oid[i] : fid[i]) && VrbOf(mag[i][k])->kin) { static char b[100]; snprintf(b, sizeof(b), "a magazine stays held still with its owner: %s, %d, since step %d", k ? "the owner's" : "the friend's", i, stillAt[i][k]); fail(F_STUCK, b); }
            if (mine(1301) && !mine(1303)) MakeMine(1303); for (int i = 0; i < 100; i++) frame(true); ownHeld = true; int in = inWell(1, 0) ? 0 : inWell(1, 1) ? 1 : -1;
            if (in < 0) { for (int i = 0; i < 2; i++) if (!mine(oid[i])) MakeMine(oid[i]); for (int i = 0; i < 60; i++) frame(true); FLD(CompOf(mag[0][1]->go, &kMagazine), O_MAG_RECENT, float) = -1e9f; JoinInto(mag[0][1]->go, gun[1]->go); in = 0; } FLD(w2, O_WELL_LOCKED, bool) = true; MmDepth(w2) = 1;
            for (int i = 0; i < 200; i++) frame(true); y = to = 0.92f; frame(true); g_ms.grip = true; for (int i = 0; i < 300; i++) frame(true); const bool on = PartnerHolding(1); y = to = 0.8f; for (int i = 0; i < 10; i++) frame(true); g_ms.push = true; for (int i = 0; i < 400 && friendMag() < 0; i++) frame(true); g_ms.push = false; const bool out = friendMag() == in; y = 0.6f; for (int i = 0; i < 300; i++) frame(true);
            y = 0.815f; for (int i = 0; i < 20; i++) frame(true); y = 0.93f; for (int i = 0; i < 500; i++) frame(true); const bool back = friendMag() < 0 && inWell(1, in) && mine(oid[in]) && FLD(w2, O_WELL_LOCKED, bool); if (!on || !out || !back) { char b[120]; snprintf(b, sizeof(b), "after all that: hand on it %d, out %d, in again %d", on, out, back); fail(F_STUCK, b); } else did[D_AGAIN]++;
        }
        clean(); for (int k = 0; k < 2; k++) { Kill(gun[k]->go); for (int i = 0; i < 2; i++) Kill(mag[i][k]->go); }
    }
    clock_gettime(CLOCK_MONOTONIC, &r1); printf("  magmix: %.1f s; release pushed %d, the friend's hand on it %d, given %d, taken in %d; as a real hand %d, out by it %d; the owner's own in %d, out %d; gun taken over %d; late %d; fired %d; %d quiet moments; %d of them out and in again at the end\n", (r1.tv_sec - r0.tv_sec) + (r1.tv_nsec - r0.tv_nsec) * 1e-9, did[D_PUSH], did[D_HOLD], did[D_OUT], did[D_IN], did[D_PUP], did[D_GIFT], did[D_OWNIN], did[D_OWNOUT], did[D_GUN], did[D_LATE], did[D_FIRE], did[D_QUIET], did[D_AGAIN]);
    check(!fails[F_OWNER], "1962: magazines at random: each one and the gun always has one owner (120)");
    check(!fails[F_ROUNDS], "1963: ...and exactly its rounds, whoever has it (120)");
    check(!fails[F_TWO], "1964: ...never two in a well, never taken out twice: by the friend's real hand or for it, not both (120)");
    check(!fails[F_STUCK], "1965: ...both let go: nothing is left over, and out and in works again (120)");
    check(only || (did[D_OUT] > 20 && did[D_IN] > 20 && did[D_GIFT] > 10 && did[D_GUN] > 2 && did[D_LATE] > 20), "1966: ...and all of that did happen (120)");
    clean(); il2cpp_runtime_invoke = wasInvoke; PT = ptWas; MG = mgWas; g_netPlayer = playerWas; IT.offHoldInteractable = holdIn; g_netLevel = levelWas; hand->go = goWas; hand->pos = handWas; hand->rot = rotWas; g_handT[1]->pos = htWas; g_hand[0]->pos = hand0Was; g_held[0] = held0; g_held[1] = held1; FLD(hand, 0x30, FObj*) = nullptr; g_skew = skewWas; g_playerSince = sinceWas; g_lastRecv = NowSec();
}
