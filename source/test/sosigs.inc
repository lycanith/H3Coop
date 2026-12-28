// The Sosigs' own checks for sync_test.cpp's enemies part, run by both games
static int g_pathsLetGo = 0, g_destsSet = 0;
static void f_resetPath(void* nav) { FLD(nav, OFF_NAV_GOAL, bool) = false; g_pathsLetGo++; }
static bool f_setDest(Il2CppObject* nav, Vec3, const MethodInfo*) { g_destsSet++; FLD(nav, OFF_NAV_GOAL, bool) = true; return true; }
static uint64_t g_hitBy = 0, g_distrusts = 0; static int g_disarmed = 0;
static std::vector<std::pair<void*, void*>> g_clothesOff;  // 111: whose part's clothes were taken off
static bool SosigInvoke(const MethodInfo* m, void* self, void** a) {
    g_sosigRet = nullptr;
    if (m == S.mPartClothes) { FObj* co = New("coroutine"); FLD(co, 0x20, void*) = a[0]; g_sosigRet = (Il2CppObject*)co; return true; }
    if (m == S.mStartCo) { g_clothesOff.push_back({self, FLD(a[0], 0x20, void*)}); return true; }
    if (m == S.mBrainHit) { memcpy(&g_hitBy, (char*)a[0] + 4, 8); return true; }
    if (m == S.mNeutralLevel) { memcpy(&g_distrusts, a[0], 8); return true; }
    if (m == S.mDropAll) { g_disarmed++; return true; }
    return false;
}
static void SosigFake() {
    CT.tried = BW.tried = true;  // 75, 112: looked up in the game; TearClothesTest sets its own
    S.mSetDest = MI(f_setDest); S.resetPath = f_resetPath; S.offLocoSosig = 0x100; S.offHasDest = 0x108; S.offDest = 0x10c;
    S.offLying = 0x148; S.offSeenPos = 0x8; S.offSeenAt = 0x14; S.offSees = 0x18; S.mindOk = true;
    S.offNeutralized = 0x19; S.offMemTime = 0xa0; S.offNeutralSec = 0xa4;  // the brain's: OFF_BRAIN_THREAT is 0x60
    S.mBrainHit = MI(70); S.mNeutralLevel = MI(71); S.mDropAll = MI(72); S.mPartClothes = MI(73); S.mStartCo = MI(74);
}
static void TossTest(bool host, EnemyInfo* ei, Il2CppObject* b, double now) {
    EnemyInfo keep = *ei; Vec3 h0[2] = {g_myHandPos[0], g_myHandPos[1]}, head0 = g_myHeadPos;
    Il2CppObject* rb[4]; Vec3 v0[4], p0[4];
    for (int i = 0; i < 4; i++) { rb[i] = RefAt(BodyLink(b, i), S.offLinkVrb); v0[i] = FLD(rb[i], 0x70, Vec3); p0[i] = ((FObj*)rb[i])->pos; }
    auto all = [&](Vec3 v) { for (auto* r : rb) FLD(r, 0x70, Vec3) = v; };
    Il2CppObject* hand = RefAt(BodyLink(b, 1), GR.offInter);
    g_myHandPos[0] = g_myHandPos[1] = {0, -1e6f, 0};
    {   // it stands, your hand takes it and it falls: told with the push, once
        all({0, 0, 0}); ei->wasDown = false; ei->hitMine = 0; ei->pushSent = ei->pushAt = 0; ei->diedAt = 0; g_myHeadPos = p0[0];
        FLD(b, OFF_BODY_STATE, int) = 1; FLD(hand, 0x20, bool) = true;
        auto told = [&]() { int n = 0; for (auto& q : E.outbox) n += q.type == EV_SOSIG_PUSH && q.a == ei->netId && (q.b & 256); return n; };
        int before = told(); PushFrame(); PushFrame(); int n = told() - before;
        Check(n == 1, host ? "host: an enemy goes limp in your hand (muscle meat): your friend is told, once (98)" : "friend: an enemy goes limp in your hand (muscle meat): the host is told, once (98)");
        FLD(hand, 0x20, bool) = false; ei->wasDown = false; ei->pushSent = ei->pushAt = 0; before = told(); PushFrame();
        Check(told() == before, "...one that falls by itself isn't told as yours (98)");
        for (size_t i = E.outbox.size(); i-- > 0;) if (E.outbox[i].type == EV_SOSIG_PUSH && E.outbox[i].a == ei->netId && i + 1 == E.outbox.size()) E.outbox.pop_back(), E.nextSeq--;  // not really sent
        FLD(b, OFF_BODY_STATE, int) = 0; Ev ev = {}; ev.a = ei->netId; ev.b = 256; ApplyPush(ei, ev);
        Check(FLD(b, OFF_BODY_STATE, int) == 1, "...and the other game's falls by that word alone (98)");
    }
    if (host) {  // dizzy, in the friend's hand
        Il2CppObject *lo = RefAt(ei->sosig, S.offLocomotor), *nv = RefAt(lo, S.offNav); FObj nav0 = *(FObj*)nv; float tr = FLD(b, 0x170, float), th = FLD(b, 0x184, float);
        FLD(b, OFF_BODY_STATE, int) = 0; FLD(b, 0x170, float) = 90; FLD(b, 0x184, float) = 20; FLD(nv, OFF_NAV_GOAL, bool) = true; FLD(nv, OFF_NAV_VEL, Vec3) = {0, 0, 0};
        auto lets = [&](double grip) { int n = g_pathsLetGo; ei->stuckSince = NowSec() - 1; ei->pathCutAt = 0; ei->gripAt = grip; HostStumble(lo); return g_pathsLetGo - n; };
        Check(lets(NowSec()) == 0, "host: a dizzy enemy doesn't stumble out of the friend's hand (98)");
        Check(lets(0) == 1, "...and does when they let go (98)");
        *(FObj*)nv = nav0; FLD(b, 0x170, float) = tr; FLD(b, 0x184, float) = th;
    }
    if (!host) {
        ei->gripMineAt = ei->gripAt = 0; ei->mineLinks = 0; ei->bodyMine = false; ei->hostFlags &= ~PF_DOWN; ei->hostAt = now;
        ei->downHere = ei->fellHeard = false; ei->fellAt = 0; ei->upThereSince = now - 60; ei->upAt = 0;
        FLD(b, OFF_BODY_STATE, int) = 1; FLD(b, 0x148, float) = 1.5f; FLD(b, 0x188, float) = 0.2f; FLD(b, 0x18c, bool) = false;
        bool free = GettingUp(*ei, b, now) && GettingUp(*ei, b, now + 0.3);
        Check(free && FLD(b, 0x148, float) == 1.5f, "friend: one that just fell here isn't got up because the host's never lay (98)");
        ei->hostFlags |= PF_DOWN; ei->hostAt = now + 0.4; GettingUp(*ei, b, now + 0.4); ei->hostFlags &= ~PF_DOWN; ei->hostAt = now + 1.2;
        all({4, 3, 0}); GettingUp(*ei, b, now + 1.0); GettingUp(*ei, b, now + 1.3);
        Check(FLD(b, 0x148, float) == 1.5f, "...nor while it still flies here (98)");
        all({0, 0, 0}); GettingUp(*ei, b, now + 1.5);
        Check(FLD(b, 0x148, float) < 0, "...but gets up once it lies still and the host's is up (98)");
        // just thrown: 2 m from the host's, which still has it in the hand
        auto thrown = [&](double ago) {
            all({5, 0, 0}); ei->bodyAt = NowSec(); ei->hostAt = 0; ei->bodyHave = 1 << 2; ei->bodyVel[2] = {0, 0, 0}; ei->snapAt = ei->driveAt = 0; ei->bodyMineAt = 0; ei->mineLinks = 0;
            ei->bodyPose[2] = {p0[2].x - 2, p0[2].y, p0[2].z, 0, 0, 0, 1}; ei->gripMineAt = NowSec() - ago; DriveBody(*ei, b, NowSec());
            return FLD(rb[2], 0x70, Vec3).x == 5 && ((FObj*)rb[2])->pos.x == p0[2].x;
        };
        Check(thrown(0.1), "friend: one you just threw flies on, it isn't pulled back into your hand (98)");
        Check(!thrown(2.0), "...and follows the host's again after that (98)");
    }
    for (int i = 0; i < 4; i++) { FLD(rb[i], 0x70, Vec3) = v0[i]; ((FObj*)rb[i])->pos = p0[i]; }
    FLD(b, OFF_BODY_STATE, int) = 0; FLD(b, 0x148, float) = 0; FLD(b, 0x188, float) = 0;
    g_myHandPos[0] = h0[0]; g_myHandPos[1] = h0[1]; g_myHeadPos = head0; *ei = keep;
}
// 111: a part burst in the friend's game: what it wore goes too, once
static void ClothesTest(bool host, EnemyInfo* ei, Il2CppObject* b) {
    EnemyInfo keep = *ei; FObj* l = (FObj*)BodyLink(b, 3); auto ex = l->exploded; size_t n = g_clothesOff.size();
    l->exploded = 0; ApplyLink(ei, 3, 1); ApplyLink(ei, 3, 1);
    Check(l->exploded && g_clothesOff.size() == n + 1 && g_clothesOff.back() == std::make_pair((void*)b, (void*)l),
          host ? "host: a part your friend blew off takes its clothes with it, once (111)" : "friend: a part the host's lost takes its clothes with it, once (111)");
    l->exploded = ex; *ei = keep;
}
// N6: both hit it within the time the news takes and it dies of both together: one game counts the kill
static void SharedKillTest(bool host, EnemyInfo* ei, Il2CppObject* b, double now) {
    EnemyInfo keep = *ei; auto outbox = E.outbox; uint32_t seq = E.nextSeq; float m0 = FLD(b, OFF_BODY_MUSTARD, float); bool dead0 = ((FObj*)b)->dead;
    char hit0[32]; memcpy(hit0, (char*)b + S.offLastHit, 32);
    // the friend's 60 comes to a Sosig of 100 that ours took 60 from. unsent: ours wasn't told yet; sent: told, no answer
    auto dies = [&](bool unsent, bool sent, bool friendsDied, double ago) {
        E.outbox.clear(); ((FObj*)b)->dead = false; FLD(b, OFF_BODY_MUSTARD, float) = 40; ei->based = true; ei->lastMustard = 40; ei->hitSeen = LastHitHash(b);
        ei->pendingDmg = unsent ? 60 : 0; ei->hitMine = NowSec() - ago; ei->hitTheirs = 0; ei->bleedUntil = ei->bleedOwed = 0; ei->deadSent = false;
        if (sent) QueueEnemyEvent(EV_SOSIG_DMG, ei->netId, 0, 60);
        int n = g_killsHere; g_evDies = friendsDied; ApplyDamage(ei, 60, 0); g_evDies = false;
        return ((FObj*)b)->dead ? g_killsHere - n : -1;
    };
    if (host) {
        Check(dies(true, false, false, 0.05) == 1, "host: both hurt it at once, yours wasn't told yet: the kill is yours (N6)");
        Check(dies(false, true, false, 0.05) == 0, "...told already, so both know: your friend's (N6)");
    } else {
        Check(dies(true, false, false, 0.05) == 1, "friend: both hurt it at once, yours wasn't told yet: the kill is yours (N6)");
        Check(dies(false, true, false, 0.05) == 1, "...told, but the host hadn't heard: yours too (N6)");
    }
    Check(dies(true, true, true, 0.05) == 0, "...it died in the other's game by their own hit: theirs (N6)");
    Check(dies(false, false, false, 0.05) == 0 && dies(true, true, false, 30) == 0, "...they had heard of yours, or yours was long ago: theirs (N6)");
    ((FObj*)b)->dead = dead0; FLD(b, OFF_BODY_MUSTARD, float) = m0; memcpy((char*)b + S.offLastHit, hit0, 32); E.outbox = outbox; E.nextSeq = seq; *ei = keep;
}
// 87: a character's seed: from where it stands, the same in both games; everybody else's is left alone
static int kNpcSpawner;
static std::vector<void*> g_npcSpawners;
static void NpcSeedTest(bool host) {
    auto ns = NS; double set0 = g_levelSettled; const MethodInfo* all0 = H.mFindAll;
    static FObj *a = New("spawner"), *b = New("spawner"), *prof = New("NPC_Scientist"), *other = New("NPC_Guard");
    FObj *ta = New("stand"), *tb = New("stand"); ta->pos = {301.234f, 1, 7}; tb->pos = {303.f, 1, 7};
    FLD(a, 0x80, FObj*) = ta; FLD(b, 0x80, FObj*) = tb; g_npcSpawners = {a, b};
    NS.tried = NS.ok = true; NS.fAll = nullptr; NS.offStand = 0x80; NS.type = (Il2CppObject*)&kNpcSpawner; NS.lookedAt = 0; NS.at.clear();
    H.mFindAll = MI(+[](Il2CppObject*, const MethodInfo*) -> void* { return MkArray(g_npcSpawners); });
    auto seed = [&](FObj* p, Vec3 at, int32_t team, int32_t rnd) { return NpcSeed((Il2CppObject*)p, at, team, false, rnd); };
    g_levelSettled = 0;
    int32_t s1 = seed(prof, ta->pos, 0, 111), s2 = seed(prof, ta->pos, 0, 222), s3 = seed(prof, tb->pos, 0, 111), s4 = seed(other, ta->pos, 0, 111);
    Check(s1 == s2 && s1 != 111 && s3 != s1 && s4 != s1, host ? "host: a character's clothes come from where it stands, not from chance (87)" : "friend: a character's clothes come from where it stands, not from chance (87)");
    Check(s1 == (int32_t)Fnv("NPC_Scientist 1506 5 35"), "...so both games choose the same (87)");
    Check(seed(prof, {302, 1, 7}, 0, 111) == 111 && seed(prof, ta->pos, 1, 111) == 111, "...and any other Sosig keeps its seed (87)");
    g_levelSettled = NowSec() - 60; Check(seed(prof, ta->pos, 0, 111) == 111, "...no search through everything while you play (87)");
    NS = ns; g_levelSettled = set0; H.mFindAll = all0;
}
// Pairing: one that vanished before it was paired isn't paired; and copies count only while they're here
static void PairTest() {
    std::vector<EnemyInfo> en; en.swap(g_enemies); auto hs0 = g_hostSpawns; int made0 = g_copiesMade; g_hostSpawns.clear();
    FObj *gone = New("gone"), *live = New("live"); gone->cached = nullptr;
    EnemyInfo a = {}, c = {}; a.sosig = (Il2CppObject*)gone; c.sosig = (Il2CppObject*)live; a.profHash = c.profHash = 77; a.based = true; a.spawnPos = {400, 1, 400}; c.spawnPos = {402, 1, 400};
    HostSpawn hs = {}; hs.netId = 9100; hs.profHash = 77; hs.levelKey = g_enemyLevelKey; hs.pos = {400, 1, 400}; hs.since = NowSec();
    g_enemies = {a}; g_hostSpawns = {hs}; MatchEnemies();
    Check(g_enemies.size() == 1 && !g_enemies[0].netId && !g_hostSpawns[0].matched, "friend: one that vanished before it was paired doesn't take the host's with it");
    g_enemies = {a, c}; g_hostSpawns = {hs}; MatchEnemies();
    Check(g_enemies.size() == 2 && !g_enemies[0].netId && g_enemies[1].netId == 9100, "...the one standing there is paired");
    g_enemies = {a}; g_enemies[0].diedHere = true; g_hostSpawns = {hs}; MatchEnemies();
    Check(g_enemies[0].netId == 9100, "...one you had killed by then is still told");
    a.copy = c.copy = true; g_enemies.assign(59, a); g_enemies.push_back(c); g_copiesMade = 60;
    Check(CopiesHere() == 1, "60 copies made and gone again: the friend's next Sosig still comes");
    g_enemies.swap(en); g_hostSpawns = hs0; g_copiesMade = made0;
}
// 112: a new one that stands bent is written down, once, and only one that stands; also when one joint bends
static Quat g_bendRot[4]; static Il2CppObject* g_bendLink[4];
static Quat f_bendRot(Il2CppObject* t, const MethodInfo*) { for (int i = 0; i < 4; i++) if (t == g_bendLink[i]) return g_bendRot[i]; return {0, 0, 0, 1}; }
static void BendTest(EnemyInfo* ei, Il2CppObject* b, double now) {
    EnemyInfo keep = *ei; const MethodInfo* rot0 = U.mGetRotation; auto& rot = g_bendRot;
    for (int i = 0; i < 4; i++) g_bendLink[i] = BodyLink(b, i), rot[i] = {0, 0, 0, 1};
    U.mGetRotation = MI(f_bendRot);
    auto look = [&](int state, double from) { ei->bentSince = 0; ei->bentSaid = false; ei->seen = now; FLD(b, OFF_BODY_STATE, int) = state; BendWatch(*ei, b, now + from); BendWatch(*ei, b, now + from + 0.5); bool soon = ei->bentSaid; BendWatch(*ei, b, now + from + 0.8); return soon ? -1 : (int)ei->bentSaid; };
    Check(look(0, 0) == 0, "a straight new enemy isn't written down (112)");
    rot[3] = {0, 0.7071f, 0, 0.7071f}; Check(look(0, 0) == 0, "...nor one that looks to the side (112)");
    rot[3] = {0.342f, 0, 0, 0.9397f};  // the head's joint alone, 40 degrees; the line from feet to head stays upright
    Check(look(1, 0) == 0 && look(0, 20) == 1, "a new enemy that stands bent in one joint is written down, also 20 s after it came (112)");
    for (auto& r : rot) r = {0, 0, 0.342f, 0.9397f};
    Check(look(0, 0) == 1, "...and one that stands tilted as a whole (112)");
    U.mGetRotation = rot0; *ei = keep;
}
// The physics here: the core goes to its target as the game holds it, the others as fast as they are
static FObj* g_standTarget; static Il2CppObject* g_standLink[4]; static Vec3 g_standSpin[4];
static void f_bodyPhysics(Il2CppObject*, const MethodInfo*) {
    FObj* c = (FObj*)g_standLink[2]; Vec3 g = g_standTarget->pos;
    c->pos = {c->pos.x + (g.x - c->pos.x) * 0.5f, c->pos.y + (g.y - c->pos.y) * 0.5f, c->pos.z + (g.z - c->pos.z) * 0.5f};
    for (int i = 0; i < 4; i++) if (i != 2) { FObj* l = (FObj*)g_standLink[i]; Vec3 v = FLD(l, 0x70, Vec3); l->pos = {l->pos.x + v.x * 0.011f, l->pos.y + v.y * 0.011f, l->pos.z + v.z * 0.011f}; }
}
static Vec3 f_noSpin(Il2CppObject*, const MethodInfo*) { return {0, 0, 0}; }
static void StandTest(EnemyInfo* ei, Il2CppObject* b) {
    EnemyInfo keep = *ei; Vec3 h0[2] = {g_myHandPos[0], g_myHandPos[1]}; FObj was[4]; int state0 = FLD(b, OFF_BODY_STATE, int); auto sd = SD; auto ang0 = H.mRbGetAng; auto fix0 = g_time.mFixed; auto orig0 = orig_BodyPhysics;
    for (int i = 0; i < 4; i++) g_standLink[i] = BodyLink(b, i), was[i] = *(FObj*)g_standLink[i];
    FObj* t0 = FLD(b, 0x128, FObj*); g_standTarget = New("coreTarget"); FLD(b, 0x128, FObj*) = g_standTarget;
    SD.tried = SD.ok = true; SD.target = 0x128; orig_BodyPhysics = f_bodyPhysics;
    H.mRbGetAng = MI(f_noSpin); g_time.mFixed = MI(+[](const MethodInfo*) { return 0.011f; });
    g_myHandPos[0] = g_myHandPos[1] = {0, -1e6f, 0};
    const Vec3 own = {60.031f, 1.6f, 60};  // where the game here holds its core: 3.1 cm beside the host's
    auto fresh = [&]() {
        FLD(b, OFF_BODY_STATE, int) = 0; ei->stand.on = false;
        for (int i = 0; i < 4; i++) ((FObj*)g_standLink[i])->pos = {60.031f, 1 + 0.3f * i, 60}, FLD(g_standLink[i], 0x70, Vec3) = Vec3{0, 0, 0}, ei->bodyPose[i] = {60, 1 + 0.3f * i, 60, 0, 0, 0, 1}, ei->bodyVel[i] = {0, 0, 0};
        ei->bodyHave = 15; ei->hostVel = {0, 0, 0}; ei->hostFlags = 0; ei->gripAt = ei->gripMineAt = 0; ei->gripLinks = ei->mineLinks = 0; ei->bodyMine = false; ei->pushAt = ei->pushSent = ei->pushedAt = 0; ei->handNearAt = 0; ei->hitMine = ei->hitTheirs = 0;
        for (double& j : ei->jumpAt) j = 0;
        ei->velHave = 0;
    };
    auto steps = [&](int n) {
        float most = 0;
        for (int k = 0; k < n; k++) {
            ei->bodyAt = ei->hostAt = NowSec(); g_standTarget->pos = own; DriveBody(*ei, b, NowSec(), true);
            if (BodyState(b) == 1) ei->standAt = NowSec();  // it fell since the last frame
            Vec3 v0 = FLD(g_standLink[0], 0x70, Vec3); hk_BodyPhysics(b, nullptr); most = fmaxf(most, sqrtf(Len2(Minus(FLD(g_standLink[0], 0x70, Vec3), v0))));
        }
        return most;
    };
    auto off = [&](int i) { return sqrtf(Len2(Minus(((FObj*)g_standLink[i])->pos, {60, 1 + 0.3f * i, 60}))); };
    fresh(); float jerk = steps(180); printf("  (its core %.1f mm from the host's, its feet %.1f; a step changes their speed by at most %.3f m/s)\n", off(2) * 1000, off(0) * 1000, jerk);
    Check(off(2) < 0.003f, "friend: a standing enemy's core is held where the host's is, not where this game has it (123, 1360)");
    Check(off(0) < 0.01f && off(3) < 0.01f && jerk < 0.1f, "...its feet and head come along, without a jerk (123, 1361)");
    fresh(); steps(30); { float x = ((FObj*)g_standLink[2])->pos.x; ei->pushSent = NowSec(); ei->bodyPose[2].px += 0.3f; FLD(g_standLink[3], 0x70, Vec3) = {2, 0, 0}; steps(9);
        Check(fabsf(((FObj*)g_standLink[2])->pos.x - x) < 0.01f && FLD(g_standLink[3], 0x70, Vec3).x == 2, "...after your blow nothing pulls at it: the part you hit keeps all its speed (123, 1362)"); }
    fresh(); ei->gripMineAt = NowSec(); steps(20); Check(fabsf(off(2) - 0.031f) < 0.001f && !ei->stand.on, "...in a hand the game holds it as ever (123, 1363)");
    fresh(); steps(20); FLD(b, OFF_BODY_STATE, int) = 1; steps(1); Check(!ei->stand.on && g_standTarget->pos.x == own.x, "...it falls: let go in the same step (123, 1364)");
    fresh(); for (int i = 0; i < 4; i++) ei->bodyPose[i].px += 1.5f; steps(5); Check(!ei->stand.on && g_standTarget->pos.x == own.x, "...the host's stands 1.5 m away: its feet go there first (123, 1365)");
    for (int i = 0; i < 4; i++) *(FObj*)g_standLink[i] = was[i];
    FLD(b, 0x128, FObj*) = t0; FLD(b, OFF_BODY_STATE, int) = state0; SD = sd; H.mRbGetAng = ang0; g_time.mFixed = fix0; orig_BodyPhysics = orig0; g_myHandPos[0] = h0[0]; g_myHandPos[1] = h0[1]; *ei = keep;
}
// 98: joined parts of one Sosig are never drawn apart, and a stretched one is put together again
static void StretchTest(bool host, EnemyInfo* ei, Il2CppObject* b, double now) {
    EnemyInfo keep = *ei; Vec3 h0[2] = {g_myHandPos[0], g_myHandPos[1]}; FObj *l[4], was[4]; int state0 = FLD(b, OFF_BODY_STATE, int);
    for (int i = 0; i < 4; i++) l[i] = (FObj*)BodyLink(b, i), was[i] = *l[i];
    g_myHandPos[0] = g_myHandPos[1] = {0, -1e6f, 0};
    const char* who = host ? "host" : "friend"; char say[200]; auto name = [&](const char* s) { snprintf(say, sizeof(say), "%s: %s", who, s); return say; };
    auto lay = [&](int state) {
        FLD(b, OFF_BODY_STATE, int) = state;
        for (int i = 0; i < 4; i++) l[i]->pos = {50, 1 + 0.3f * i, 50}, l[i]->severed = l[i]->exploded = 0, FLD(l[i], 0x70, Vec3) = Vec3{0, 0, 0}, ei->bodyPose[i] = {50, 1 + 0.3f * i, 50, 0, 0, 0, 1}, ei->bodyVel[i] = {0, 0, 0};
        ei->bodyHave = 15; ei->bodyAt = NowSec(); ei->hostAt = 0; ei->gripAt = ei->gripMineAt = 0; ei->gripLinks = ei->mineLinks = 0; ei->apartSince = ei->mendAt = ei->apartLogAt = 0; ei->mends = 0; ei->bodyMine = false; ei->bodyMineAt = 0;
        ei->pushAt = 0; ei->pushSent = ei->pushedAt = 0; ei->snapAt = 0; ei->driveAt = 0; ei->handNearAt = 0; for (double& j : ei->jumpAt) j = 0;
    };
    auto gap = [&]() { float g = 0; for (int i = 1; i < 4; i++) g = fmaxf(g, sqrtf(Len2(Minus(l[i]->pos, l[i - 1]->pos)))); return g; };
    auto moved = [&]() { int n = 0; for (auto* x : l) n += Len2(FLD(x, 0x70, Vec3)) > 0; return n; };
    auto watch = [&](double from) { KeepTogether(*ei, b, now + from); };
    // put together again
    lay(1); l[3]->pos = {80, 5, 50}; watch(0); watch(0.3); float early = gap(); watch(0.6);
    Check(early > 25 && gap() < 0.35f && l[2]->pos.x == 50 && fabsf(l[3]->pos.y - 1.9f) < 0.01f, name("a stretched enemy is put together again after half a second (98)"));
    lay(1); l[2]->pos = {80, 5, 50}; ei->mineLinks = 4; ei->gripMineAt = now; watch(0); ei->gripMineAt = now + 0.6; watch(0.6);
    Check(gap() < 0.35f && l[2]->pos.x == 80, name("...at the part you hold (98)"));
    lay(0); l[2]->pos = {53, 1.6f, 50}; watch(0); watch(0.6);
    Check(gap() < 0.35f && l[0]->pos.x == 53, name("...a standing one at its middle, where the game holds it (98)"));
    {   // 155: torn again and again: its feet are 2 m below, under what it stands on
        Il2CppObject* nav = nullptr; FObj* feet = (FObj*)EnemyFeet(ei->sosig, &nav); const Vec3 f0 = feet ? feet->pos : Vec3{}, hp = ei->hostPos; const double ha = ei->hostAt;
        // the game's own Teleport moves every part by the same way
        const MethodInfo* tp = S.mTeleport;
        auto all = +[](Il2CppObject* body, Vec3 from, Vec3 to, const MethodInfo*) { for (int i = 0; i < 4; i++) { FObj* x = (FObj*)BodyLink(body, i); x->pos = {x->pos.x + to.x - from.x, x->pos.y + to.y - from.y, x->pos.z + to.z - from.z}; } }; void* fake[2] = {(void*)all, nullptr}; S.mTeleport = (const MethodInfo*)fake;
        auto tear = [&](double at) { l[0]->pos.y -= 2; watch(at); watch(at + 0.6); };
        auto whole = [&](Vec3 f) { return gap() < 0.35f && fabsf(l[2]->pos.x - f.x) < 0.01f && fabsf(l[2]->pos.y - f.y - g_coreHeight) < 0.01f && fabsf(l[2]->pos.z - f.z) < 0.01f; };
        lay(0); if (feet) feet->pos = {50, -1, 50.5f}; ei->hostPos = {47, 0, 50}; ei->hostAt = now;
        tear(0); const bool first = gap() < 0.35f && l[2]->pos.x == 50 && l[2]->pos.z == 50;
        ei->hostAt = now + 2; tear(2); const bool again = whole(host ? Vec3{50, -1, 50.5f} : Vec3{47, 0, 50});
        Check(nav && first && again, name("torn twice in a row: the parts first, then all of it where it can stand (155, 3600)"));
        lay(0); ei->hostAt = now + 20; tear(0); tear(20); Check(l[2]->pos.x == 50 && l[2]->pos.z == 50, name("...once in a while: only the parts, as before (155, 3601)"));
        lay(0); ei->hostAt = now + 2; ei->gripLinks = 4; ei->gripAt = now + 0.6; tear(0); ei->gripAt = now + 2.6; tear(2); Check(l[2]->pos.x == 50 && l[2]->pos.z == 50, name("...in a hand it's left there (155, 3602)"));
        S.mTeleport = tp;
        if (feet) feet->pos = f0;
        ei->hostPos = hp; ei->hostAt = ha;
    }
    lay(1); l[3]->pos = {80, 5, 50}; l[3]->severed = 1; watch(0); watch(0.6);
    Check(l[3]->pos.x == 80, name("...but a part that's torn off stays where it is (98)"));
    lay(1); l[3]->pos.y += 0.5f; watch(0); watch(0.6);
    Check(fabsf(l[3]->pos.y - 2.4f) < 0.01f, name("...and one only pulled a little is left to its joints (98)"));
    // the friend's hand
    lay(1); l[1]->pos.x += 2; bool held = HoldStretches(b, 1); l[1]->pos.x -= 2;
    Check(held && !HoldStretches(b, 1), name("the friend's hand doesn't draw a part away from a body that can't follow (98)"));
    if (!host) {
        lay(1); ei->bodyPose[0].px += 0.5f; ei->bodyPose[1].px += 0.5f; ei->bodyPose[3].px += 3; DriveBody(*ei, b, NowSec());
        Check(moved() == 0, "friend: places of joined parts that are far apart aren't followed (98)");
        l[3]->severed = 1; DriveBody(*ei, b, NowSec()); Check(moved() >= 2 || l[3]->pos.x > 52, "...they are once the part is torn off here too (98)");
        lay(1); for (int i = 0; i < 4; i++) ei->bodyPose[i].px += 0.4f; ei->bodyVel[3] = {39, 0, 0}; ei->bodyAt -= 0.2; ei->bodyPose[3].px += 0.5f; DriveBody(*ei, b, NowSec());
        Check(moved() == 0, "friend: when one part can't follow, none is pulled away from it (98)");
        lay(0); for (auto& p : ei->bodyPose) p.px += 2; DriveBody(*ei, b, NowSec(), true);
        Check(moved() == 0, "friend: a standing enemy 2 m from the host's isn't drawn there by its parts: its feet go (98)");
        for (auto& p : ei->bodyPose) p.px -= 1.7f; ei->bodyAt = NowSec(); DriveBody(*ei, b, NowSec(), true);
        Check(moved() == 4, "...near it, its parts follow as before (98)");
    }
    for (int i = 0; i < 4; i++) *l[i] = was[i];
    FLD(b, OFF_BODY_STATE, int) = state0; g_myHandPos[0] = h0[0]; g_myHandPos[1] = h0[1]; *ei = keep;
}
// 75: clothes that only know the joints they cover tear there, whatever else is torn too
static void TearClothesTest(Il2CppObject* b) {
    auto ct = CT; CT.tried = CT.ok = true; CT.offWearing = 0x178; CT.offSkinners = 0x20; CT.offMesh = 0x20; CT.offLut = 0x60; for (int i = 0; i < 8; i++) CT.offLook[i] = 0x20 + 8 * i;
    void* worn0 = FLD(b, 0x178, void*);
    auto garment = [&](const char* has) { FObj* m = New("SosigClothing_Test"); for (int i = 0; i < 8; i++) FLD(m, 0x20 + 8 * i, FObj*) = has[i] == 'X' ? New("mesh") : nullptr; FLD(m, 0x60, void*) = (void*)1; return m; };
    FObj *pants = garment("XXXX----"), *rig = garment("X-X-X-X-"), *shirt = garment("XXXXXXXX"); FObj p0 = *pants, s0 = *shirt;
    auto wear = [&](FObj* m) { FObj *w = New("wearable"), *k = New("skinner"); FLD(k, 0x20, FObj*) = m; FLD(w, 0x20, void*) = MkArray({k}); return (void*)w; };
    FObj* list = New("wearing"); FLD(list, 0x10, void*) = MkArray({wear(pants), wear(rig), wear(shirt)}); FLD(list, 0x18, int) = 3; FLD(b, 0x178, FObj*) = list;
    bool did = WholeClothes(b); auto look = [](FObj* m, int i) { return FLD(m, 0x20 + 8 * i, FObj*); };
    Check(did && look(pants, 6) == look(&p0, 2) && look(pants, 7) == look(&p0, 3) && look(pants, 5) == look(&p0, 1), "work pants torn at the hips still show it once the neck is torn too (75)");
    Check(!look(pants, 4), "...and stay whole when only the neck is torn (75)");
    Check(look(rig, 7) == look(rig, 6) && look(rig, 3) == look(rig, 2) && look(rig, 5) == look(rig, 4) && !look(rig, 1), "...the same for what covers the waist and the neck (75)");
    Check(!FLD(pants, 0x60, void*) && !memcmp(&s0, shirt, sizeof(FObj)) && !WholeClothes(b), "...the game makes its table anew; clothes with every look are left alone; once is enough (75)");
    {   // 114: the host's clothes still whole after a tear are drawn again; one without a look for that tear isn't
        CT.offFilter = 0x28; CT.mDrawn = MI(+[](Il2CppObject* f, const MethodInfo*) { return FLD((FObj*)f, 0x20, Il2CppObject*); });
        FObj *f[3]; void* ws = FLD(list, 0x10, void*);
        for (int i = 0; i < 3; i++) { FObj* w = ((FObj**)((char*)ws + 0x20))[i]; FObj* k = ((FObj**)((char*)FLD(w, 0x20, void*) + 0x20))[0]; f[i] = New("filter"); FLD(k, 0x28, FObj*) = f[i]; }
        auto drawn = [&](int j) { FLD(f[0], 0x20, FObj*) = look(pants, j); FLD(f[1], 0x20, FObj*) = look(rig, j); FLD(f[2], 0x20, FObj*) = look(shirt, j); };
        drawn(0); Check(WholeThoughTorn(b, 1, false) == 2 && WholeThoughTorn(b, 2, false) == 3, "...clothes drawn whole though torn are found: of three, the two that cover the hips, all at the waist (114, 1366)");
        drawn(2); Check(WholeThoughTorn(b, 2, false) == 0, "...and drawn torn they are left alone (114, 1367)");
        FObj *up = (FObj*)BodyLink((Il2CppObject*)b, 2), *act = FLD(b, 0x190, FObj*); auto sv = up->severed; int n0 = FLD(act, 0x20, int);
        up->severed = 0; drawn(0); TornLook((Il2CppObject*)b); int whole = FLD(act, 0x20, int) - n0; up->severed = 1; TornLook((Il2CppObject*)b);
        Check(!whole && FLD(act, 0x20, int) == n0 + 1, "...a Sosig torn at the waist whose clothes are still whole is drawn again; one that isn't torn isn't (114, 1369)");
        up->severed = sv;
    }
    FLD(b, 0x178, void*) = worn0; CT = ct;
    {   // 112: no slouch of its own: four zeros are no turn; a real one stays
        auto t0 = g_leanTried; auto a0 = g_leanAt; g_leanTried = true; g_leanAt = 0x170; FObj* o = New("body"); float* q = (float*)((char*)o + 0x170);
        q[0] = q[1] = q[2] = q[3] = 0; LeanMend((Il2CppObject*)o); bool one = q[3] == 1 && q[0] == 0;
        q[0] = 0.6f, q[3] = 0.8f; LeanMend((Il2CppObject*)o);
        Check(one && q[0] == 0.6f && q[3] == 0.8f, "an enemy without a slouch gets 'no turn' for its four zeros; one that has a slouch keeps it (112, 1368)");
        g_leanTried = t0; g_leanAt = a0;
    }
}
#include "sosigfall.inc"
template <class AT, class EN>
static void SosigStep(bool host, double t, AT at, EN enemyAt) {
    static FObj *nav = nullptr, *loco = nullptr, *body = nullptr; static Vec3 from;
    if (at(170, 18.05)) {  // it stands at its post in both games, then a blow makes it dizzy in the host's
        Enemy* w = enemyAt(0, 8);
        Check(w && !w->body->dead, "(the enemy for 73 is there)");
        if (!w) return;
        nav = w->nav, loco = w->loco, body = w->body, from = nav->pos;
        FLD(loco, 0x108, bool) = true; FLD(loco, 0x10c, Vec3) = nav->pos; FLD(nav, OFF_NAV_GOAL, bool) = true;
        FLD(body, 0x184, float) = 20; if (host) FLD(body, 0x170, float) = 90;
    }
    if (!nav) return;
    if (t < 18.9) {  // the game's own update: a dizzy one gets a speed, then the mod's part runs
        orig_LocoUpdate = [](Il2CppObject* l, const MethodInfo*) { if (g_host) FLD(FLD(l, OFF_LOCO_NAV, FObj*), OFF_NAV_VEL, Vec3) = {1.2f, 0, 0}; };
        if (FLD(body, 0x170, float) > 20) hk_LocoUpdate((Il2CppObject*)loco, nullptr);
        orig_LocoUpdate = nullptr;
    }
    if (at(171, 18.9)) {
        float d = nav->pos.x - from.x;
        printf("  (73: the dizzy enemy went %.2f m, its path let go %d times)\n", d, g_pathsLetGo);
        Check(d > 0.35f, host ? "host: a dizzy enemy that stood at its post stumbles at once (73)" : "friend: and its copy stumbles along, though it stood at its post too (73)");
        if (host) FLD(body, 0x170, float) = 0;
    }
    if (host && at(172, 19.0)) {
        int n = g_destsSet; hk_LocoUpdate((Il2CppObject*)loco, nullptr); hk_LocoUpdate((Il2CppObject*)loco, nullptr);
        Check(g_destsSet == n + 1, "host: once it isn't dizzy any more it's sent back to where it was going, once (73)");
    }
    if (at(173, 19.5)) {
        EnemyInfo* ei = nullptr; for (auto& x : g_enemies) if (x.sosig && RefAt(x.sosig, S.offLocomotor) == (Il2CppObject*)loco) ei = &x;
        Check(ei != nullptr, "(the enemy for 98 and 107 is known)");
        if (!ei) return;
        double now = NowSec(); EnemyInfo keep = *ei; Il2CppObject* b = (Il2CppObject*)body;
        // 73: a stun ends the dizziness in the hitter's game, so here too
        FLD(b, 0x170, float) = 60; Ev ev = {}; ev.f[0] = 0; ev.f[1] = 0; ev.f[2] = 4;
        size_t hands0 = S.offHands; S.offHands = 0xf0; FLD(ei->sosig, 0xf0, FObj*) = New("hands"); g_disarmed = 0;
        ApplyState(ei, ev); ApplyState(ei, ev); FLD(ei->sosig, 0xf0, FObj*) = nullptr; S.offHands = hands0;
        Check(g_disarmed == 1, "...and it lets go of its weapon, once (73)");
        Check(FLD(b, 0x170, float) == 0, "a stun of the friend's ends the dizziness here as it did there (73)");
        FLD(b, 0x180, float) = 0; ReadStates(b, &keep.trauma, &keep.stagger, &keep.stunEnd);
        FLD(b, OFF_BODY_STATE, int) = 1; FLD(b, 0x188, float) = 0.2f; ei->gripMineAt = ei->gripAt = 0; ei->bodyMine = false; ei->hostAt = now;
        if (!host) {
            for (int i = 0; i < 4; i++) FLD(RefAt(BodyLink(b, i), S.offLinkVrb), 0x70, Vec3) = Vec3{0, 0, 0};  // it lies still
            FLD(b, 0x148, float) = 6; ei->hostFlags |= PF_DOWN; GettingUp(*ei, b, now); ei->hostFlags &= ~PF_DOWN; ei->upThereSince = now - 0.2; ei->upAt = 0;
            GettingUp(*ei, b, now);
            FLD(b, 0x18c, bool) = true; ei->upThereSince = now - 3;
            Check(!GettingUp(*ei, b, now), "friend: one that finds no ground to get up on is pulled to the host's again (98)");
            FLD(b, 0x18c, bool) = false;
            Check(FLD(b, 0x148, float) <= 0, "friend: a fallen enemy gets up when the host's did, though its own fall would have kept it down (98)");
        } else {
            FLD(b, 0x148, float) = 0.1f; HeldDown(*ei, b, now);
            Check(FLD(b, 0x148, float) == 0.1f, "host: a lying enemy nobody holds gets up in its own time (98)");
            ei->gripAt = now; ei->gripLinks = 2; ei->cutLinks = 0; HeldDown(*ei, b, now);
            Check(FLD(b, 0x148, float) >= 2, "host: it doesn't get up out of the friend's hand (98)");
        }
        FLD(b, 0x148, float) = 0; FLD(b, 0x188, float) = 0; FLD(b, OFF_BODY_STATE, int) = 0;
        TossTest(host, ei, b, now);
        FallTest(host, ei, b);
        FloorTest(host, ei, b);
        if (host) GuardTest(ei, b);
        ClothesTest(host, ei, b);
        NpcSeedTest(host);
        BendTest(ei, b, now);
        if (!host) StandTest(ei, b);
        StretchTest(host, ei, b, now);
        TearClothesTest(b);
        if (!host) PairTest();
        SharedKillTest(host, ei, b, now);
        // 107: whom it is after
        auto ai = std::make_pair(g_ai.alive, g_ai.entity);
        g_ai.alive = true; g_ai.entity = 0x77; char* th = (char*)RefAt(ei->sosig, S.offBrain) + S.offThreat; char th0[0x1c]; memcpy(th0, th, 0x1c);
        auto who = [&]() { uint64_t v; memcpy(&v, th, 8); return v; };
        FObj* br = (FObj*)RefAt(ei->sosig, S.offBrain); FLD(br, 0xa0, float) = 10;
        g_hitBy = 0; ei->whoHitAt = 0; Ev hit = {}; hit.b = 200; ApplyHit(ei, hit);
        Check(g_hitBy == 0x77, "an enemy the friend hits knows here too who it was");
        auto set = [&](uint64_t v, bool sees) { memcpy(th, &v, 8); *(bool*)(th + 0x18) = sees; };
        if (host) {
            set(g_myEntity, true); Check(EnemyFlags(ei->sosig, b) & PF_SEES, "host: says that it sees the player it's after (107)");
            set(g_myEntity, false); Check(!(EnemyFlags(ei->sosig, b) & PF_SEES), "host: and when it doesn't (107)");
        } else {
            uint8_t f = ei->hostFlags & ~(PF_THREAT_HOST | PF_THREAT_JOINER | PF_SEES); Vec3 dir = {9, 9, 9};
            set(g_myEntity, true); ei->hostFlags = f | PF_THREAT_HOST | PF_SEES; ei->hostSawAt = now; SameTarget(*ei, now);
            Check(who() == 0x77 && *(bool*)(th + 0x18), "friend: the host's enemy is after the host: its copy too, not after you (107)");
            Check(!OwnFacing(*ei, nav->pos, now, &dir), "...and it faces as the host's does (107)");
            ei->hostFlags = f | PF_THREAT_JOINER | PF_SEES; SameTarget(*ei, now); Check(who() == g_myEntity, "...and after you once the host's is (107)");
            set(0, false); SameTarget(*ei, now); Check(who() == 0, "...one that has noticed nobody isn't given a target (107)");
            set(g_myEntity, false); FLD(th, 0x14, float) = LevelTime() - 60;
            Check(!HasThreat(ei->sosig), "friend: one that saw you a minute ago has forgotten you, as the game counts it (107)");
            SameTarget(*ei, now); Check(HasThreat(ei->sosig) && FLD(th, 0x18, bool), "...and remembers you while the host's looks at you (107)");
            set(0x77, true); FLD(th, 0x19, bool) = true; SameTarget(*ei, now); Check(who() == g_myEntity && HasThreat(ei->sosig), "...also when the one it was after before was done with (107)");
            FLD(br, 0xa4, bool) = true; g_distrusts = 0; ei->neutralAt = 0; NeutralToo(*ei, now); FLD(br, 0xa4, bool) = false;
            Check(g_distrusts == g_myEntity, "friend: the host's guard fights you: ours distrusts you too (107)");
            ei->hostFlags = f; ei->hostSawAt = now - 5; set(g_myEntity, true); SameTarget(*ei, now);
            Vec3 h0 = g_myHeadPos; g_myHeadPos = {nav->pos.x + 3, 1.7f, nav->pos.z};
            Check(who() == g_myEntity && OwnFacing(*ei, nav->pos, now, &dir) && dir.x > 0.99f, "friend: one that only sees you here looks at you while it shoots (107)");
            g_myHeadPos = h0;
        }
        memcpy(th, th0, 0x1c); g_ai.alive = ai.first; g_ai.entity = ai.second; *ei = keep;
    }
}
