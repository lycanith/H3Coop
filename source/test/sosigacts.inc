// S2, called by units.inc: one process plays both games in turn, with the same Sosig put as the other game has it
static FClass kSearch{"SosigBehaviorInvestigateSound"}, kFlee{"SosigBehaviorFlee"};
enum { BR_SUPP = 0x30, BR_DEMO = 0x34, BR_DOES = 0x38, BR_MEM = 0x40, SR_WHERE = 0x20, SGN_CAP = 0x3c, SO_IDENT = 0x60 };
static struct { int spoke, calls, reloads, heard; std::string key; uint64_t g0, g1; int channel; bool high, mute; Vec3 at; FObj *ammo, *gun, *with; } g_sa;
static bool SaSpeak(Il2CppObject*, uint64_t g0, uint64_t g1, Il2CppObject* key, int32_t channel, bool high, const MethodInfo*) {
    g_sa.calls++;
    if (g_sa.mute) return false;  // it's saying something else, or nobody hears it
    g_sa.spoke++, g_sa.key = key ? ManagedToUtf8((Il2CppString*)key) : "", g_sa.g0 = g0, g_sa.g1 = g1, g_sa.channel = channel, g_sa.high = high;
    return true;
}
static decltype(il2cpp_runtime_invoke) g_saWas = nullptr;
static Il2CppObject* SaInvoke(const MethodInfo* m, void* self, void** a, Il2CppObject** exc) {
    static struct { void* k; void* mon; bool v; } box = {};
    *exc = nullptr;
    if (m == SX.mSpeak) { uint64_t g[2]; memcpy(g, a[0], 16); box.v = hk_SosigSpeak((Il2CppObject*)self, g[0], g[1], (Il2CppObject*)a[1], *(int32_t*)a[2], *(bool*)a[3], m); return (Il2CppObject*)&box; }
    if (m == SX.mAmmo) { *(FObj**)a[1] = g_sa.ammo; box.v = g_sa.ammo != nullptr; return (Il2CppObject*)&box; }
    if (m == SX.mReload) { g_sa.reloads++, g_sa.gun = (FObj*)a[0], g_sa.with = (FObj*)a[1]; FLD((FObj*)self, HS_RELOAD, bool) = true; return nullptr; }
    if (m == S.mHeard) { g_sa.heard++, g_sa.at = *(Vec3*)a[1]; return nullptr; }
    return g_saWas(m, self, a, exc);
}
static void SosigActsTest(const std::function<void(bool, const char*)>& check) {
    g_net.clear(); g_enemies.clear(); g_belongings.clear(); g_storables.clear(); g_shooters.clear(); ForgetArms();
    g_enemyLevelKey = g_belongLevel = 556; g_haveRemote = true; g_remote.sceneHash = g_myScene = 7; E.peerSession = 5; g_mySession = 5; g_cfg.syncEnemies = true;
    g_myEntity = 101; g_ai.entity = 202; g_ai.alive = true; g_netLevel = 7; g_sa = {};
    const bool okWas = S.ok; S.ok = true;
    S.offBrain = 0x48; S.offThreat = BR_THREAT; S.offMemory = BR_MEM; const MethodInfo* heardWas = S.mHeard; S.mHeard = MI(963);
    S.mBodyDead = MI(+[](Il2CppObject* b, const MethodInfo*) { return ((FObj*)b)->held; });
    SQ.tried = SQ.shots = true; SQ.offGun = SH_GUN; SQ.offHeldBy = SH_BY; SQ.offRounds = SGN_ROUNDS; SQ.offReload = HS_RELOAD; SQ.offHandsOf = HD_HANDS; SQ.offSosig = HS_SOSIG;
    SX.tried = SX.fear = SX.search = SX.reload = SX.talk = true; SX.offSupp = BR_SUPP; SX.offDemo = BR_DEMO; SX.offDoes = BR_DOES; SX.offWhere = SR_WHERE; SX.offCapacity = SGN_CAP; SX.offIdentity = SO_IDENT;
    SX.Search = (Il2CppClass*)&kSearch; SX.mReload = MI(960); SX.mAmmo = MI(961); SX.mSpeak = MI(962);
    orig_SosigSpeak = SaSpeak; g_saWas = il2cpp_runtime_invoke; il2cpp_runtime_invoke = SaInvoke;
    SgSosig a = SgMake(11), alone = SgMake(0);
    FObj *st = SgGun("Item_SosigPistol", {10, 1, 0}), *gun = CompOf(st->go, &kSGun), *hold = SgHold(st), *mem = New(&kObj), *ammo = New(&kSHold), *search = New(&kSearch), *flee = New(&kFlee);
    FLD(gun, SGN_CAP, int) = 12; FLD(a.brain, BR_MEM, FObj*) = mem; SgGrab(a.hand[1], hold);
    a.sosig->go = New(&kGO); a.sosig->go->pos = {10, 0, 0}; alone.sosig->go = New(&kGO); alone.sosig->go->pos = {10, 0, 0};
    float &supp = FLD(a.brain, BR_SUPP, float), &demo = FLD(a.brain, BR_DEMO, float); int& rounds = FLD(gun, SGN_ROUNDS, int); bool& busy = FLD(a.hands, HS_RELOAD, bool);
    EnemyInfo& e = g_enemies[0];
    const Vec3 headWas = g_myHeadPos;
    // `as`: this process is now that player's game: nothing said yet, nobody hurt it lately, both 10 m from it
    auto as = [&](bool host) {
        g_cfg.mode = host ? Config::HOST : Config::JOIN; g_lastRecv = NowSec(); g_acts.clear(); M.out.clear(); g_shooters.clear(); g_sa.mute = false;
        e.hitMine = e.hitTheirs = 0; e.lastNudge = 0; e.hostFlags = 0; g_myHeadPos = {0, 1.6f, 0}; g_remote.head = {0, 1.6f, 3, 0, 0, 0, 1};
        supp = demo = 0; rounds = 5; busy = false; FLD(a.brain, BR_DOES, FObj*) = nullptr; FLD(a.brain, BR_THREAT, uint64_t) = 0; g_sa.spoke = g_sa.calls = g_sa.reloads = g_sa.heard = 0; };
    auto frames = [&](double s) { for (double t = NowSec(); NowSec() - t < s;) { g_lastRecv = NowSec(); SosigActsFrame(); usleep(10000); } };
    auto said = [&](int what) { std::vector<std::string> v; for (auto& f : M.out) if (f.data.size() > 1 && (uint8_t)f.data[0] == 46 && f.data[1] == what) v.push_back(f.data); return v; };
    auto hear = [&](const std::vector<std::string>& v) { for (auto& m : v) ReadMessage(m); };
    Il2CppObject* line = (Il2CppObject*)il2cpp_string_new("combat_affirm_03");
    auto speak = [&](FObj* brain, int channel = 0) { return hk_SosigSpeak((Il2CppObject*)brain, 0x1122334455667788ull, 0x99aabbccddeeff00ull, line, channel, true, nullptr); };
    // ==== talking ====
    as(true); bool did = speak(a.brain); auto lines = said(SA_TALK);
    check(did && g_sa.spoke == 1 && lines.size() == 1, "an enemy says something in the host's game: the friend is told, once (S2)");
    as(false); hear(lines);
    check(g_sa.spoke == 1 && g_sa.key == "combat_affirm_03" && g_sa.g0 == 0x1122334455667788ull && g_sa.g1 == 0x99aabbccddeeff00ull && g_sa.channel == 0 && g_sa.high && said(SA_TALK).empty(),
          "...it says the same line there, and it isn't told back (S2)");
    as(false); did = speak(a.brain);
    check(did && !g_sa.spoke && said(SA_TALK).empty(), "friend: the copy doesn't say a line of its own as well (S2)");
    as(false); e.hitMine = NowSec(); speak(a.brain, 1); lines = said(SA_TALK);
    check(g_sa.spoke == 1 && lines.size() == 1, "...you hurt it: it cries out at once, and the host is told (S2)");
    as(true); e.hitTheirs = NowSec(); speak(a.brain, 1); bool twice = g_sa.spoke; hear(lines);
    check(!twice && g_sa.spoke == 1 && g_sa.channel == 1, "...the host hears that cry and no second one (S2)");
    as(false); g_remote.head.px = 300; speak(a.brain); int here = g_sa.spoke, toldFar = (int)said(SA_TALK).size();
    check(here == 1 && !toldFar, "friend: the host is far away: it talks to you by itself, and nobody is bothered with it (S2)");
    as(true); g_myHeadPos.x = 300; speak(a.brain);
    check(!g_sa.spoke, "host: out of earshot: your friend's game does the talking (S2)");
    as(true); g_sa.mute = true; did = speak(a.brain);
    check(!did && said(SA_TALK).empty(), "a line that wasn't said isn't told (S2)");
    as(false); speak(alone.brain);
    check(g_sa.spoke == 1 && said(SA_TALK).empty(), "one that isn't paired talks as in the plain game (S2)");
    as(false); speak(a.brain, 2); FObj*& ident = FLD(a.sosig, SO_IDENT, FObj*); ident = New(&kObj); speak(a.brain); as(true); g_sa.spoke = 2; speak(a.brain); ident = nullptr;
    check(g_sa.spoke == 3 && said(SA_TALK).empty(), "a conversation with a player, and a shopkeeper's lines, stay each game's own (S2)");
    as(false); g_lastRecv = NowSec() - 60; speak(a.brain);
    check(g_sa.spoke == 1, "alone, too (S2)");
    // ==== reloading ====
    as(true); frames(0.03); rounds = 0; busy = true; frames(0.05); auto re = said(SA_RELOAD);
    check(re.size() == 1, "an enemy reloads in the host's game: the friend is told, once (S2)");
    as(false); g_sa.ammo = ammo; frames(0.03); hear(re); frames(0.05);
    check(g_sa.reloads == 1 && g_sa.gun == hold && g_sa.with == ammo && said(SA_RELOAD).empty(), "...the copy reloads the gun it holds, with its own magazine, and it isn't told back (S2)");
    hear(re); check(g_sa.reloads == 1, "...told twice: it doesn't start over (S2)");
    as(false); g_sa.ammo = nullptr; rounds = 1; hear(re);
    check(!g_sa.reloads && rounds == 12, "...with no magazine left on the copy its gun is full all the same (S2)");
    as(false); rounds = 0; frames(0.05); int kept = rounds;
    check(kept == 1, "friend: the copy's gun doesn't run empty by itself: it would reload when the host's doesn't (S2)");
    as(false); FLD(a.brain, BR_THREAT, uint64_t) = g_myEntity; rounds = 0; frames(0.05); kept = rounds; busy = true; frames(0.05);
    check(kept == 0 && said(SA_RELOAD).size() == 1, "...one that shoots at you does: the host is told (S2)");
    auto theirs = said(SA_RELOAD);
    as(true); g_sa.ammo = ammo; hear(theirs); check(g_sa.reloads == 1, "...and the host's reloads with it (S2)");
    // ==== fear ====
    as(true); supp = 7; demo = 25; frames(0.3); auto mood = said(SA_MOOD);
    check(mood.size() == 1, "an enemy of the host's loses its nerve: the friend is told (S2)");
    as(false); hear(mood);
    check(fabsf(supp - 7) < 0.02f && fabsf(demo - 25) < 0.02f, "...the copy is as frightened: it takes cover and flees by itself (S2)");
    frames(0.6); check(said(SA_FEAR).empty(), "...which isn't told back (S2)");
    as(true); frames(0.3); bool still = said(SA_MOOD).empty(); supp = 3; frames(0.3); supp = demo = 0; frames(0.3); mood = said(SA_MOOD);
    check(still && mood.size() == 2, "a calm one costs nothing; calm again is told, too (S2)");
    as(false); supp = 3; hear(mood); check(supp == 0 && demo == 0, "...and the copy calms down with it (S2)");
    as(false); frames(0.3); supp = 6; frames(0.3); auto fear = said(SA_FEAR);
    check(fear.size() == 1, "friend: your shots frighten the copy: the host is told (S2)");
    as(true); supp = 2; demo = 8; hear(fear); check(fabsf(supp - 6) < 0.02f && demo == 8, "...the host's takes the higher of the two (S2)");
    // ==== searching ====
    as(true); FLD(search, SR_WHERE, Vec3) = {30, 0, 5}; FLD(a.brain, BR_DOES, FObj*) = search; frames(0.3); mood = said(SA_MOOD);
    as(false); FLD(a.brain, BR_DOES, FObj*) = flee; hear(mood); frames(0.3);
    check(mood.size() == 1 && g_sa.heard == 1 && g_sa.at.x == 30 && g_sa.at.z == 5, "the host's looks for a sound: the copy hears one there and goes looking, too (S2)");
    FLD(a.brain, BR_DOES, FObj*) = search; frames(0.5); check(g_sa.heard == 1, "...once it does, nothing more is needed (S2)");
    as(false); e.hostFlags = PF_THREAT_JOINER; hear(mood); frames(0.3); check(!g_sa.heard, "...not one that's after one of you (107, S2)");
    // ==== nonsense, another level, a dead one ====
    if (lines.empty() || mood.empty()) lines = mood = {std::string("\x2e\x01\0\0\0\0\0\0\0\0\0\0", 12)};  // switched off: nothing was told
    as(false); srand(5); for (int i = 0; i < 3000; i++) { std::string m = i % 3 ? lines[0] : mood[0]; m[1] = (char)(1 + rand() % 5); if (i % 4 == 0) m.resize(6 + rand() % (m.size() - 5)); for (int k = 0; k < 3; k++) if (m.size() > 7) m[6 + rand() % (m.size() - 6)] = (char)rand(); ReadMessage(m); }
    check(supp >= 0 && supp <= 656 && demo >= 0 && demo <= 656, "garbage in the place of an enemy's news does no harm (S2)");
    as(false); g_enemyLevelKey = 557; hear(lines); hear(re); check(!g_sa.spoke && !g_sa.reloads, "news of another level is thrown away (S2)"); g_enemyLevelKey = 556;
    as(false); a.body->held = true; hear(re); check(!g_sa.reloads, "a dead one doesn't reload (S2)");
    SX.fear = SX.search = SX.reload = SX.talk = false; orig_SosigSpeak = nullptr; S.mHeard = heardWas; S.ok = okWas; g_myHeadPos = headWas;
    g_acts.clear(); M.out.clear(); ForgetArms(); g_enemies.clear(); g_enemyLevelKey = 0; il2cpp_runtime_invoke = g_saWas;
}
