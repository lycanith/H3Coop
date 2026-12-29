// S1 to S3, called at the end of units.inc
static FClass kSHold{"SosigHoldable"}, kSGun{"SosigGun"};
enum { SH_ST = 0x60, SH_GUN = 0x68, SH_BY = 0x70,                                                    // a SosigHoldable's
       SGN_HOLD = 0x20, SGN_MUZZLE = 0x28, SGN_ROUNDS = 0x30, SGN_STATE = 0x34, SGN_KIND = 0x38,       // a SosigGun's
       HD_HANDS = 0x20, HD_KNOCK = 0x28, HD_HOLDING = 0x58, HS_SOSIG = 0x20, HS_STUN = 0x28, HS_RELOAD = 0x2c, BR_THREAT = 0x20 };
static int g_sgFired = 0, g_sgThrown = 0; static Vec3 g_sgWent; static FObj *g_sgPocket = nullptr, *g_sgWorn = nullptr;
static decltype(il2cpp_runtime_invoke) g_sgWas = nullptr;
static FObj* SgHold(FObj* st) { return CompOf(st->go, &kSHold); }
static void SgDrop(FObj* hand) {  // Hand.Drop
    FObj*& in = FLD(hand, HD_HOLDING, FObj*);
    if (in) FLD(in, SH_BY, FObj*) = nullptr;
    in = nullptr;
}
static void SgGrab(FObj* hand, FObj* hold) {  // Hand.Grab: not while stunned; out of any other hand
    if (FLD(FLD(hand, HD_HANDS, FObj*), HS_STUN, bool)) return;
    SgDrop(hand);
    if (FObj* by = FLD(hold, SH_BY, FObj*)) SgDrop(by);
    FLD(hand, HD_HOLDING, FObj*) = hold, FLD(hold, SH_BY, FObj*) = hand, FLD(hand, HD_KNOCK, float) = 1;
}
static void SgFire(Il2CppObject* self, const MethodInfo*) {  // SosigGun.TryToFire, a pistol's
    FObj* g = (FObj*)self;
    if (FLD(g, SGN_ROUNDS, int) < 1 || FLD(g, SGN_STATE, int)) return;
    if (!FLD(FLD(g, SGN_HOLD, FObj*), SH_BY, FObj*)) { g_sgThrown++; return; }  // the game throws
    hk_Spawn(nullptr, 0, QRot(FLD(g, SGN_MUZZLE, FObj*)->rot, {0, 0, 300}), nullptr);
    FLD(g, SGN_ROUNDS, int)--; FLD(g, SGN_STATE, int) = 1; g_sgFired++;
}
static Il2CppObject* SgInvoke(const MethodInfo* m, void* self, void** a, Il2CppObject** exc) {
    static struct { void* k; void* mon; bool v; } box = {};
    *exc = nullptr;
    FObj* h = (FObj*)self;
    if (m == SQ.mFire) { hk_SosigFire((Il2CppObject*)self, m); return nullptr; }
    if (m == S.mSosigDrop) { if (FObj* by = FLD(h, SH_BY, FObj*)) SgDrop(by); return nullptr; }
    if (m == SQ.mGrab) { SgGrab(h, (FObj*)a[0]); return nullptr; }
    if (m == SQ.mTakeOut) { FObj* st = FLD((FObj*)a[0], SH_ST, FObj*); FLD(st, 0x70, void*) = nullptr; SgGrab(h, (FObj*)a[0]); return nullptr; }
    if (m == SQ.mTryStore) { box.v = g_sgPocket != nullptr; if (box.v) { FObj* in = FLD(h, HD_HOLDING, FObj*); SgDrop(h); FLD(FLD(in, SH_ST, FObj*), 0x70, void*) = g_sgPocket; } return (Il2CppObject*)&box; }
    if (m == SQ.mUndress && g_sgWorn) { FLD(g_sgWorn, 0x18, int) = 0; return nullptr; }
    if (m == SQ.mStun) { FLD(h, HS_STUN, bool) = true; return nullptr; }
    return g_sgWas(m, self, a, exc);
}
struct SgSosig { FObj *sosig, *body, *brain, *hands, *hand[2]; };
static SgSosig SgMake(uint32_t net) {
    SgSosig s; s.sosig = New(&kObj); s.body = New(&kObj); s.brain = New(&kObj); s.hands = New(&kObj);
    FLD(s.sosig, 0x38, FObj*) = s.body; FLD(s.sosig, 0x40, FObj*) = s.hands; FLD(s.sosig, 0x48, FObj*) = s.brain; FLD(s.hands, HS_SOSIG, FObj*) = s.sosig;
    for (int h = 0; h < 2; h++) { s.hand[h] = New(&kObj); FLD(s.hand[h], HD_HANDS, FObj*) = s.hands; FLD(s.hands, h ? 0x50 : 0x48, FObj*) = s.hand[h]; }
    EnemyInfo e = {}; e.sosig = (Il2CppObject*)s.sosig; e.handle = il2cpp_gchandle_new(e.sosig, false); e.netId = net; g_enemies.push_back(e);
    return s;
}
static FObj* SgGun(const char* def, Vec3 at) {
    FObj *st = MakeItem(def, at, 0), *hold = New(&kSHold), *gun = New(&kSGun), *mz = New(&kObj);
    hold->go = gun->go = st->go; st->go->comps.push_back(hold); st->go->comps.push_back(gun);
    FLD(hold, SH_ST, FObj*) = st; FLD(hold, SH_GUN, FObj*) = gun; FLD(gun, SGN_HOLD, FObj*) = hold; FLD(gun, SGN_MUZZLE, FObj*) = mz; FLD(gun, SGN_ROUNDS, int) = 12;
    NoteStorable((Il2CppObject*)st); for (auto& r : g_storables) if (!r.known) LookUpStorable(r);
    return st;
}
static void SosigGunsTest(const std::function<void(bool, const char*)>& check) {
    g_net.clear(); g_enemies.clear(); g_belongings.clear(); g_storables.clear();
    g_enemyLevelKey = g_belongLevel = 555; g_haveRemote = true; g_remote.sceneHash = g_myScene = 7; E.peerSession = 5; g_mySession = 5; g_cfg.syncEnemies = true;
    g_remote.head = {0, 1.6f, 0, 0, 0, 0, 1}; g_myEntity = 101; g_ai.entity = 202; g_ai.alive = true; g_netLevel = 7;
    S.offBrain = 0x48; S.offThreat = BR_THREAT; S.mBodyDead = MI(+[](Il2CppObject* b, const MethodInfo*) { return ((FObj*)b)->held; });
    S.mSosigDrop = MI(900); g_sgWas = il2cpp_runtime_invoke; il2cpp_runtime_invoke = SgInvoke; orig_SosigFire = SgFire;
    orig_Spawn = [](Il2CppObject*, uint64_t, Vec3 v, const MethodInfo*) { g_sgWent = v; return ProjectileBuild{}; };
    static std::map<FObj*, Vec3> speed;
    H.mRbLinVel = MI(+[](Il2CppObject* o, Vec3 v, const MethodInfo*) { speed[(FObj*)o] = v; }); H.mRbAngVel = nullptr;
    H.mRbGetLin = MI(+[](Il2CppObject* o, const MethodInfo*) { return speed[(FObj*)o]; });
    SQ.tried = SQ.shots = SQ.arms = true; SQ.holdType = (Il2CppObject*)&kSHold; SQ.offGun = SH_GUN; SQ.offHeldBy = SH_BY;
    SQ.offGunHold = SGN_HOLD; SQ.offMuzzle = SGN_MUZZLE; SQ.offRounds = SGN_ROUNDS; SQ.offState = SGN_STATE; SQ.offKind = SGN_KIND;
    SQ.offHandsOf = HD_HANDS; SQ.offKnock = HD_KNOCK; SQ.offSosig = HS_SOSIG; SQ.offReload = HS_RELOAD;
    SQ.mFire = MI(901); SQ.mGrab = MI(902); SQ.mTakeOut = MI(903); SQ.mTryStore = MI(904); SQ.mStun = MI(905);
    SgSosig a = SgMake(11), b = SgMake(12);
    FObj *st = SgGun("Item_SosigPistol", {10, 1, 0}), *gun = CompOf(st->go, &kSGun), *hold = SgHold(st), *mz = FLD(gun, SGN_MUZZLE, FObj*);
    SgGrab(a.hand[1], hold);
    auto as = [&](bool host) { g_cfg.mode = host ? Config::HOST : Config::JOIN; g_lastRecv = NowSec(); };
    auto shoot = [&](uint64_t at, Quat way) {  // its brain fires; true: it did
        FLD(a.brain, BR_THREAT, uint64_t) = at; mz->rot = way; FLD(gun, SGN_STATE, int) = 0; int was = g_sgFired;
        hk_SosigFire((Il2CppObject*)gun, nullptr); return g_sgFired > was;
    };
    auto packets = [&]() { std::vector<std::string> v; for (int i = 0; i < 6; i++) { std::string p = SosigShotPacket(NowSec() + i * 0.06); if (!p.empty()) v.push_back(p); } return v; };
    auto hear = [&](const std::vector<std::string>& v) { for (auto& p : v) OnSosigShots(p.data(), p.size()); int was = g_sgFired; g_lastRecv = NowSec(); SosigShotsFrame(NowSec() + 0.06); return g_sgFired - was; };
    auto fresh = [&]() { g_shooters.clear(); g_shotsOut.clear(); g_shotsIn.clear(); g_shotsHad.clear(); FLD(gun, SGN_ROUNDS, int) = 12; };
    const Quat left = {0, -0.7071068f, 0, 0.7071068f}, up = {-0.3826834f, 0, 0, 0.9238795f}, none = {0, 0, 0, 1};
    // ==== S3: shots ====
    as(true);
    bool fired = shoot(g_myEntity, left);
    auto told = packets();
    check(fired && told.size() == 3 && told[0].size() == 13 + 9 + 4, "an enemy shoots in the host's game: your friend is told, three times, in 26 bytes (S3)");
    as(false); fresh();
    mz->rot = none; FLD(gun, SGN_STATE, int) = 1; g_sgWent = {0, 0, 0};
    int shown = hear(told);
    check(shown == 1 && fabsf(g_sgWent.x + 300) < 0.5f && fabsf(g_sgWent.z) < 0.5f, "...the same enemy's own gun fires in your friend's game, once, the same way (S3)");
    check(FLD(gun, SGN_ROUNDS, int) == 11 && !g_fxReplay && !g_sosigReplay && packets().empty(), "...with as many rounds left, and it isn't told back (S3)");
    fresh();
    bool other = shoot(g_ai.entity, up), nobody = shoot(0, up), me = shoot(g_myEntity, up);
    auto mine = packets();
    check(!other && !nobody, "friend: the copy doesn't fire at the host or at nobody by itself as well (S3)");
    check(me && mine.size() == 3, "...at you it does, and the host is told (S3)");
    check(hear(told) == 0, "...and the host's shot isn't shown on top of that (S3)");
    as(true); fresh();
    check(hear(mine) == 1 && g_sgWent.y > 200, "host: your friend's copy shot at them: seen and heard here, upwards as theirs (S3)");
    bool same = shoot(g_ai.entity, left), hostToo = shoot(g_myEntity, left);
    check(!same && hostToo, "...and ours doesn't shoot at them as well meanwhile; at you it still does (S3)");
    g_shooters[0].theirsAt -= 4;
    check(shoot(g_ai.entity, left), "...their copy stopped: ours takes over (S3)");
    fresh(); g_remote.head.px = 500; bool farAway = shoot(g_myEntity, left);
    check(farAway && packets().empty(), "a shot too far from your friend isn't told (S3)");
    g_remote.head.px = 0; as(false); fresh(); g_lastRecv = NowSec() - 60;
    check(shoot(g_ai.entity, left) && shoot(0, left), "alone, an enemy shoots as in the plain game (S3)");
    as(false); fresh(); SgDrop(a.hand[1]);
    check(hear(told) == 0 && !g_sgThrown, "an empty-handed copy shows no shot and nothing breaks (S3)");
    // ==== S1: out of its hand ====
    auto level = [&]() { ForgetArms(); g_armWords.clear(); g_belongings.clear(); M.out.clear(); g_net.clear(); g_armLevel = 0; for (auto& e : g_enemies) e.hitMine = e.hitTheirs = -1e9; g_myShotAt = g_friendShotAt = -1e9; };
    auto frames = [&](double s) { for (double t = NowSec(); NowSec() - t < s;) { g_lastRecv = NowSec(); SosigGunsFrame(); usleep(10000); } };
    auto said = [&](int what) { std::vector<std::string> v; for (auto& f : M.out) if (f.data.size() > 1 && (uint8_t)f.data[0] == 45 && f.data[1] == what) v.push_back(f.data); return v; };
    auto put = [&](FObj* hand, Vec3 at) { FLD(a.hands, HS_STUN, bool) = FLD(b.hands, HS_STUN, bool) = false; if (hand) SgGrab(hand, hold); st->go->pos = at; };
    auto knocked = [&](Vec3 at, Vec3 v) { FLD(a.hand[1], HD_KNOCK, float) = 0; SgDrop(a.hand[1]); st->go->pos = at; speed[VrbOf(st)] = v; };
    level(); put(a.hand[1], {10, 1, 0}); as(true); frames(0.6);
    auto holds = said(AM_HANDS);
    check(holds.size() == 1, "host: what each enemy holds is told, once (S1)");
    g_myShotAt = NowSec(); knocked({10, 1, 0.2f}, {1, 2, 3}); frames(0.1);
    auto drop = said(AM_DROP);
    check(drop.size() == 1, "host: you shoot a gun out of an enemy's hand: your friend is told (S1)");
    st->go->pos = {11, 0, 2}; frames(1.2);
    auto rest = said(AM_REST);
    check(rest.size() == 1, "...and where it came to rest (S1)");
    // the joiner's game: its copy still has it in the hand
    auto joinHolding = [&]() { level(); put(a.hand[1], {10.3f, 1, 0}); as(false); frames(0.05); };
    joinHolding(); for (auto& m : drop) ReadMessage(m); frames(0.05);
    check(!FLD(a.hand[1], HD_HOLDING, FObj*) && Live(st) && fabsf(st->go->pos.z - 0.2f) < 1e-3f && speed[VrbOf(st)].z == 3, "friend: it leaves the copy's hand too, from the same place, as fast (S1)");
    check(FLD(a.hands, HS_STUN, bool), "...and isn't snatched right back (S1)");
    for (auto& m : rest) ReadMessage(m); frames(0.8);
    check(fabsf(st->go->pos.x - 11) < 1e-3f && fabsf(st->go->pos.z - 2) < 1e-3f && said(AM_DROP).empty() && said(AM_REST).empty(), "...it lies where the host's lies, and nothing of it is told back (S1)");
    // the friend does it
    joinHolding(); g_enemies[0].hitMine = NowSec(); g_enemies[0].hitTheirs = NowSec() - 0.3; knocked({10.3f, 1, 0}, {0, 1, 0}); frames(0.1);
    auto theirs = said(AM_DROP);
    check(theirs.size() == 1, "friend: you shoot it out of the copy's hand: the host is told (S1)");
    level(); put(a.hand[1], {10, 1, 0}); as(true); frames(0.05); ReadMessage(theirs.empty() ? drop[0] : theirs[0]); frames(0.8);
    check(!FLD(a.hand[1], HD_HOLDING, FObj*) && said(AM_DROP).empty() && fabsf(st->go->pos.x - 10.3f) < 1e-3f, "...and the host's enemy loses it, from there (S1)");
    // both at once
    level(); put(a.hand[1], {10, 1, 0}); as(true); frames(0.05); g_myShotAt = NowSec(); knocked({9, 1, 0}, {0, 0, 0}); frames(0.1);
    ReadMessage(theirs.empty() ? drop[0] : theirs[0]); frames(0.1);
    check(said(AM_DROP).size() == 1 && fabsf(st->go->pos.x - 9) < 1e-3f, "both shoot it out at once: the host's counts (S1)");
    // only the copy lost it: the host's still has it
    joinHolding(); for (auto& m : holds) ReadMessage(m); knocked({10.3f, 0, 0}, {0, 0, 0}); frames(0.3);
    bool lost = !FLD(a.hand[1], HD_HOLDING, FObj*) && said(AM_DROP).empty(); frames(2.6);
    check(lost && FLD(a.hand[1], HD_HOLDING, FObj*) == hold, "friend: the copy alone lost its gun: it isn't told, and it takes it again, as the host's has it (S1)");
    // the host's put it away; the host's took one of the level's
    level(); put(nullptr, {10, 1, 0}); SgDrop(a.hand[1]); as(true); frames(0.6); auto empty = said(AM_HANDS);
    joinHolding(); g_sgPocket = a.body; for (auto& m : empty) ReadMessage(m); frames(1.2);
    check(!FLD(a.hand[1], HD_HOLDING, FObj*) && FLD(st, 0x70, void*), "friend: the host's put its gun away: the copy does too (S1)");
    for (auto& m : holds) ReadMessage(m); NoteBelonging(g_enemies[0], (Il2CppObject*)st, BL_HAND_R); frames(1.6);
    check(FLD(a.hand[1], HD_HOLDING, FObj*) == hold && !FLD(st, 0x70, void*), "...the host's drew it: the copy does too (S1)");
    g_sgPocket = nullptr; level(); SgDrop(a.hand[1]); put(nullptr, {10.5f, 0, 0}); as(false); frames(0.05); for (auto& m : holds) ReadMessage(m); frames(1.6);
    check(FLD(a.hand[1], HD_HOLDING, FObj*) == hold, "friend: the host's picked up a gun of the level: the copy takes the same one (S1)");
    // a player takes one that another enemy has picked up here meanwhile
    level(); put(a.hand[1], {10, 1, 0}); as(true); frames(0.05); SgGrab(b.hand[0], hold); frames(0.05);
    uint32_t def = 0, ob = 0; ItemIdentity((Il2CppObject*)st, &def, &ob, nullptr, 0); Vec3 at = {10, 1, 0};
    bool twin = EnemysTwin(11, BL_HAND_R, def, &at) == (Il2CppObject*)VrbOf(st);
    check(twin && !FLD(b.hand[0], HD_HOLDING, FObj*), "your friend takes a dropped gun another enemy has here by now: it's that one, out of its hand (S1)");
    // two alike: the nearer one
    FObj* st2 = SgGun("Item_SosigPistol", {14, 0, 0}); level(); NoteBelonging(g_enemies[0], (Il2CppObject*)st, BL_HAND_R); NoteBelonging(g_enemies[0], (Il2CppObject*)st2, BL_HAND_R); at = {14.1f, 0, 0};
    check(EnemysTwin(11, BL_HAND_R, def, &at) == (Il2CppObject*)VrbOf(st2), "...of two alike the one nearer to where your friend took it (S1)");
    // a shared gun (one a player dropped) in an enemy's hand
    auto share = [&](bool yours) { level(); put(a.hand[1], {10, 1, 0}); g_net.emplace_back(); NetItem& n = g_net.back(); n.id = 980; n.key = (Il2CppObject*)VrbOf(st); n.mine = yours; n.kind = NK_WORLD; n.unplaced = 0; };
    share(false); as(false); frames(0.4);
    check(!FLD(a.hand[1], HD_HOLDING, FObj*) && said(AM_DROP).empty(), "friend: a copy doesn't walk off with what one of you dropped by itself (S1)");
    share(true); as(true); frames(0.6); auto shared = said(AM_HANDS);
    check(FLD(a.hand[1], HD_HOLDING, FObj*) == hold && shared.size() == 1, "host: the host's enemy may, and your friend is told what it has (S1)");
    fresh(); shoot(g_myEntity, left); told = packets();
    share(false); SgDrop(a.hand[1]); as(false); fresh(); frames(0.05); for (auto& m : shared) ReadMessage(m); frames(0.05);
    check(hear(told) == 1 && !g_sgThrown && !FLD(hold, SH_BY, FObj*), "...its shots are shown from that gun (S3)");
    // somebody who comes later
    level(); put(a.hand[1], {10, 1, 0}); as(true); frames(0.6); knocked({9, 0, 4}, {0, 0, 0}); frames(1.0); M.out.clear();
    frames(0.6); bool quiet = M.out.empty(); for (auto& e : g_enemies) SosigArmsAgain(e, true); frames(0.6);
    check(quiet && said(AM_HANDS).size() == 1 && said(AM_REST).size() == 1, "somebody comes later: told once more what they hold and where a lost gun lies (S1)");
    auto later = said(AM_REST); joinHolding(); for (auto& m : later) ReadMessage(m); frames(0.05);
    check(!FLD(a.hand[1], HD_HOLDING, FObj*) && fabsf(st->go->pos.z - 4) < 1e-3f, "...in their game it's out of the hand and lies there (S1)");
    // one that isn't paired yet
    joinHolding(); g_enemies[0].netId = 0; for (auto& m : drop) ReadMessage(m); frames(0.2); bool waits = FLD(a.hand[1], HD_HOLDING, FObj*) == hold;
    g_enemies[0].netId = 11; frames(0.7);
    check(waits && !FLD(a.hand[1], HD_HOLDING, FObj*), "news about an enemy that isn't paired yet waits for it (S1)");
    // ==== 110: what it wears falls off (checks 1370 to 1376) ====
    {
        FObj *hat = MakeItem("Item_SosigHat", {20, 2, 0}, 0), *worn = New(&kObj), *wear = New(&kObj);
        NoteStorable((Il2CppObject*)hat); for (auto& r : g_storables) if (!r.known) LookUpStorable(r);
        S.offWearing = 0x60; worn->go = hat->go; FLD(a.body, 0x60, FObj*) = wear; g_sgWorn = wear; SQ.mUndress = MI(906);
        FLD(wear, 0x10, void*) = MkArray({worn});
        auto on = [&](bool y) { FLD(wear, 0x18, int) = y; };
        auto dress = [&](bool host) { level(); g_enemies[0].worn = 0; on(true); hat->go->pos = {20, 2, 0}; NoteBelonging(g_enemies[0], (Il2CppObject*)hat, BL_WORN); as(host); frames(0.05); };
        // one shared thing (0.47): the host's; the friend's own goes, at once or when it turns up (checks 2100 to 2107)
        const bool real = g_hatReal; const bool ok0 = SI.ok; (void)ok0;
        auto spawns = [&]() { std::vector<std::string> v; for (auto& f : M.out) if (f.data.size() > 1 && (uint8_t)f.data[0] == NM_SPAWN) v.push_back(f.data); return v; };
        dress(true); on(false); frames(0.4); auto one = spawns();
        check(one.size() == 1 && NetSharedAlready((Il2CppObject*)hat) && said(AM_DROP).empty(), "2100: host: a hat that falls off is one shared thing (110)");
        check(!g_net.empty() && g_net[0].fromEnemy == 11 && g_net[0].enemySlot == BL_WORN, "2101: ...known as that enemy's, so the friend's game finds its own");
        hat->go->pos = {22, 0, 1}; frames(1.2); check(said(AM_REST).empty() && spawns().size() == one.size(), "2102: ...and nobody is told where 'theirs' has to lie any more");
        dress(false); on(false); frames(0.5); bool early = !said(AM_DROP).empty(); frames(1.4); auto alone = said(AM_DROP);
        check(!early && alone.size() == 1, "2103: friend: it fell off the copy alone: the host is told, once it's clear that theirs didn't");
        dress(true); for (auto& m : alone) ReadMessage(m); frames(0.4);
        check(!FLD(wear, 0x18, int) && spawns().size() == 1, "2104: ...the host's loses it too, and it's one shared thing");
        { // ---- 5951 (HATLATE_OFF), 5952: nobody else here yet as it falls off
          const bool r0 = g_haveRemote; dress(true); g_haveRemote = false; on(false); frames(3); const bool quiet = spawns().empty() && said(AM_DROP).empty(); g_haveRemote = r0; frames(1.2);
          check(quiet && spawns().size() == 1 && NetSharedAlready((Il2CppObject*)hat) && g_net[0].fromEnemy == 11, "5951: host: a hat that fell off while you were alone is one shared thing once a friend is here (110)");
          frames(1.2); check(spawns().size() == 1 && said(AM_REST).empty(), "5952: ...once, and no second one is told of (110)"); }
        level(); g_lateTwins.clear(); g_enemies[0].worn = 0; on(true); as(false);
        { uint32_t d = 0, o = 0; ItemIdentity((Il2CppObject*)hat, &d, &o, nullptr, 0); g_lateTwins.push_back({11, d, {20, 2, 0}, NowSec()}); }
        frames(0.4); bool stays = Live(hat) && g_lateTwins.size() == 1; NoteBelonging(g_enemies[0], (Il2CppObject*)hat, BL_WORN); frames(0.5);
        check(stays && !Live(hat) && g_lateTwins.empty(), "2105: friend: theirs came before ours was known: ours goes as soon as it is");
        g_hatReal = false;
        hat = MakeItem("Item_SosigHat", {20, 2, 0}, 0); worn->go = hat->go; NoteStorable((Il2CppObject*)hat); for (auto& r : g_storables) if (!r.known) LookUpStorable(r);
        dress(true); on(false); speed[VrbOf(hat)] = {1, 0, 0}; frames(0.1);
        auto off = said(AM_DROP);
        check(off.size() == 1, "host: a hat falls off an enemy: your friend is told, once (110, 1370)");
        hat->go->pos = {22, 0, 1}; frames(1.2);
        auto lies = said(AM_REST);
        check(lies.size() == 1, "...and where it came to rest (110, 1371)");
        dress(false); hat->go->pos = {20.4f, 2, 0}; for (auto& m : off) ReadMessage(m); frames(0.05);
        check(!FLD(wear, 0x18, int) && fabsf(hat->go->pos.x - 20) < 1e-3f && speed[VrbOf(hat)].x == 1, "friend: ours still wore it: it falls off here too, from the same place, as fast (110, 1372)");
        hat->go->pos = {22.1f, 0, 1.1f}; for (auto& m : lies) ReadMessage(m); frames(0.8);
        check(fabsf(hat->go->pos.x - 22) < 1e-3f && fabsf(hat->go->pos.z - 1) < 1e-3f && said(AM_DROP).empty() && said(AM_REST).empty(), "...14 cm from where the host's lies: put there, and nothing told back (110, 1373)");
        frames(1.0); hat->go->pos = {23, 0, 1}; frames(1.2); check(said(AM_REST).size() == 1, "...you kick it away: the host is told (110, 1374)");
        dress(false); for (auto& m : off) ReadMessage(m); frames(0.05); M.out.clear();
        for (int k = 0; k < 6; k++) { hat->go->pos = {25, 0, 1}; frames(1.0); for (auto& m : lies) ReadMessage(m); frames(0.05); }
        const size_t kickedOnce = said(AM_REST).size();
        dress(true); for (auto& m : off) ReadMessage(m); frames(0.05); M.out.clear();
        for (int k = 0; k < 6; k++) { hat->go->pos = {25, 0, 1}; frames(1.0); for (auto& m : lies) ReadMessage(m); frames(0.05); }
        check(kickedOnce == 0 && said(AM_REST).size() <= 1, "2106: it rolls off again each time it's put where theirs lies: that isn't told, by neither (weapons too; 0.48)");
        dress(false); on(false); frames(1.0); check(said(AM_DROP).empty() && said(AM_REST).empty(), "friend: it fell off the copy alone: not told, the host says where (110, 1375)");
        level(); on(true); g_enemies[0].worn = 0; as(true); frames(0.05); on(false); frames(0.1); check(said(AM_DROP).empty(), "host: a piece that isn't known as this enemy's is left alone (110, 1376)");
        g_sgWorn = nullptr; S.offWearing = 0; SQ.mUndress = nullptr; g_hatReal = real;
    }
    { // ---- 5962 to 5966 (KEEPERS_OFF): characters that went with their place aren't dead, and nobody is told so
        const double settled = g_levelSettled; const auto box = E.outbox; g_levelSettled = 1; as(true);
        auto told = [&](uint8_t type) { int n = 0; for (auto& e : E.outbox) n += e.type == type; return n; };
        auto put = [&](int n) { g_enemies.clear(); std::vector<FObj*> v; for (int i = 0; i < n; i++) { v.push_back(SgMake(21 + i).sosig); g_enemies.back().npc = g_enemies.back().based = true; } E.outbox.clear(); return v; };
        auto two = put(3); for (int i = 0; i < 2; i++) il2cpp_gchandle_free(g_enemies[i].handle), g_enemies[i].handle = il2cpp_gchandle_new((Il2CppObject*)two[i], false), Kill(two[i]);
        TellEnemies(true); check(!told(EV_SOSIG_DIE) && !told(EV_SOSIG_GONE) && told(EV_SOSIG_SPAWN) == 1, "5962: a friend comes as your Hub has just gone: its characters aren't told as dead (125)");
        E.outbox.clear(); WithTheirScene(); check(g_enemies.size() == 1 && E.outbox.empty(), "5963: two characters gone at once went with their place: nobody hears of it (125)");
        two = put(3); Kill(two[1]); WithTheirScene(); check(g_enemies.size() == 3, "5964: ...one alone was taken away (125)");
        g_enemies[1].deadSent = g_enemies[1].gone = true; E.outbox.clear(); TellEnemies(true); check(told(EV_SOSIG_GONE) == 1 && !told(EV_SOSIG_DIE), "5965: ...and whoever comes later hears that it's gone, not that it died (125)");
        g_enemies[1].gone = false; E.outbox.clear(); TellEnemies(true); check(told(EV_SOSIG_DIE) == 1 && !told(EV_SOSIG_GONE), "5966: ...one that was killed is told as dead (125)");
        put(1); auto gm = S.mDestroySosig; S.mDestroySosig = nullptr; ApplyGone(&g_enemies[0]); const bool one = g_enemies[0].gone; ApplyGone(&g_enemies[0]); check(one && g_enemies[0].gone && g_enemies[0].deadSent, "6028: told twice that it's gone: gone, not dead (125)"); S.mDestroySosig = gm;
        g_levelSettled = settled; E.outbox = box;
    }
    level(); g_enemies.clear(); il2cpp_runtime_invoke = g_sgWas;
}
