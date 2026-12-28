// Part of "units" (ONLY=pwounds): what hurts a player is seen on their body by the friend (src/playerwounds.inc)
struct PwDraw { void* on; Vec3 a, b; float r, dmg, deform; bool line; };
static std::vector<PwDraw> g_pwDrawn; static int g_pwResets = 0, g_pwInits = 0, g_pwNow = 0, g_pwSplashes = 0; static float g_pwHealed[2] = {0, 0}, g_pwArmour = 1; static bool g_pwEcho = false;
static Vec3 g_pwSplashAt; static FObj* g_pwMirror = nullptr; static decltype(il2cpp_runtime_invoke) g_pwWas = nullptr;
enum { PWO_HP = 0x20, PWO_MAX = 0x24, PWO_DEAD = 0x28, PWO_MAP = 0x20, PWO_ON = 0x28 };
static void PwfAdd(Il2CppObject* s, Vec3 p, float r, float d, float f, float, const MethodInfo*) { g_pwDrawn.push_back({s, p, p, r, d, f, false}); g_pwEcho |= !g_woundReplay && s != (Il2CppObject*)g_pwMirror; }
static void PwfLine(Il2CppObject* s, Vec3 a, float r, Vec3 b, float, float d, float f, float, const MethodInfo*) { g_pwDrawn.push_back({s, a, b, r, d, f, true}); }
static Vec3 PwfFwd(Il2CppObject* t, Vec3 p, const MethodInfo*) { FObj* o = (FObj*)t; return VAdd(o->pos, QRot(o->rot, p)); }
static Vec3 PwfInv(Il2CppObject* t, Vec3 p, const MethodInfo*) { FObj* o = (FObj*)t; return QRot(QInv(o->rot), Minus(p, o->pos)); }
static void PwfDamage(Il2CppObject* p, void* sum, bool, bool, bool, bool, const MethodInfo*) {  // the game's: health, then its mirrors
    float& h = FLD((FObj*)p, PWO_HP, float); const float lost = *(float*)sum * g_pwArmour; if (lost <= 0) return; h = fmaxf(0, h - lost);
    if (g_pwMirror) hk_AddDamage((Il2CppObject*)g_pwMirror, {0, 0, 0}, 0.1f, fminf(2, lost / 5), fminf(2, lost / 5), 0, nullptr);
}
static Il2CppObject* PwInvoke(const MethodInfo* m, void* self, void** a, Il2CppObject** exc) {
    *exc = nullptr; const bool ghost = self != g_pwMirror;
    if (m == PW.mInit) { g_pwInits++; FLD((FObj*)self, PWO_MAP, void*) = New(&kObj); return nullptr; }
    if (m == PW.mReset) { g_pwResets += ghost ? 1 : 100; if (!FLD((FObj*)self, PWO_MAP, void*)) g_pwEcho = true; return nullptr; }
    if (m == PW.mHeal) { g_pwHealed[ghost ? 0 : 1] += *(float*)a[0]; return nullptr; }
    if (m == PW.mHealNow) { g_pwNow++; return nullptr; }
    if (S.mHitVfx && m == S.mHitVfx) { g_pwSplashes++; g_pwSplashAt = *(Vec3*)a[0]; return nullptr; }
    return g_pwWas(m, self, a, exc);
}
static void PlayerWoundsTest(const std::function<void(bool, const char*)>& check) {
    for (int i = 0; i < kMaxPlayers; i++) g_burstOf[i].tried = true;  // burst.inc: not looked up here
    auto pwWas = PW; auto wdWas = WD; auto rWas = R; auto dogWas = g_dog; auto cfgWas = g_cfg.mode; auto playerWas = g_netPlayer; auto headWas = U.mPlayerHead; auto floorWas = g_myFloor; auto outWas = M.out; auto addWas = orig_AddDamage; auto dmgWas = orig_PlayerDamage;
    uint32_t peerWas = E.peerSession, levelWas = g_netLevel; const bool haveWas = g_haveRemote; const double recvWas = g_lastRecv; auto deathWas = g_myDeath; auto wornWas = g_wornOn; auto hitWas = S.mHitVfx; g_pwWas = il2cpp_runtime_invoke; il2cpp_runtime_invoke = PwInvoke;
    static FObj *me = New(&kObj, "Player"), *head = New(&kTr), *mirror = New(&kRend), *dog = nullptr, *rend = nullptr; static FObj* bone[4];
    PW = decltype(PW)(); PW.tried = true; PW.ok = true; PW.offHealth = PWO_HP; PW.offMax = PWO_MAX; PW.offMap = PWO_MAP; PW.offOn = PWO_ON; R.tried = true; R.offDead = PWO_DEAD;
    PW.amount = 0; PW.source = 4; PW.collider = 0x110; PW.position = 0x118; PW.normal = 0x124; PW.direction = 0x130;
    PW.mInit = MI(2250); PW.mReset = MI(2251); PW.mHeal = MI(2252); PW.mHealNow = MI(2253);
    WD.tried = WD.ok = true; WD.type = (Il2CppObject*)&kRend; WD.mAdd = MI(PwfAdd); WD.mLine = MI(PwfLine); WD.mFwd = MI(PwfFwd); WD.mInv = MI(PwfInv); orig_AddDamage = PwfAdd; orig_PlayerDamage = PwfDamage;
    U.mPlayerHead = MI(+[](Il2CppObject*, const MethodInfo*) { return (Il2CppObject*)head; }); S.mHitVfx = nullptr;
    g_cfg.mode = Config::HOST; g_netPlayer = (Il2CppObject*)me; g_netLevel = 7; g_haveRemote = true; E.peerSession = 5; g_myDeath = DeathWatch(); g_myFloor = 0;
    head->pos = {100, 1.5f, 50}; head->rot = {0, 0, 0, 1}; FLD(me, PWO_HP, float) = FLD(me, PWO_MAX, float) = 100;
    auto ghost = [&](Vec3 at) {  // another copy of the mirror's body, standing there
        dog = New(&kGO); rend = New(&kRend); rend->go = dog; dog->comps = {rend}; FLD(rend, PWO_ON, bool) = true; g_dog = Hotdog(); g_dog.go = (Il2CppObject*)dog; g_dog.handle = il2cpp_gchandle_new((Il2CppObject*)dog, false); g_dog.visible = true;
        g_dog.halfUp = 0.2f; g_dog.firstY = 0.3f; g_dog.scale = 1;
        for (int i = 0; i < 4; i++) bone[i] = New(&kTr), bone[i]->pos = {at.x, at.y + 0.3f + 0.4f * i, at.z}, g_dog.skelBones[i] = (Il2CppObject*)bone[i];
    };
    double t = NowSec() + 100; size_t bytes = 0;
    auto frame = [&](double sec) {  // my game, the net, theirs
        for (double end = t + sec; t < end;) { t += 0.02; g_lastRecv = NowSec(); PlayerWoundFrame(t); for (auto& f : M.out) if (!f.data.empty() && (uint8_t)f.data[0] == 74) bytes += f.data.size(), OnPlayerWounds(f.data); M.out.clear(); }
    };
    uint8_t sum[0x140];
    auto hurt = [&](float amount, Vec3 at, Vec3 n, Vec3 dir, bool sound = false, bool vfx = true, bool scaled = true) {
        memset(sum, 0, sizeof(sum)); memcpy(sum, &amount, 4); memcpy(sum + 0x118, &at, 12); memcpy(sum + 0x124, &n, 12); memcpy(sum + 0x130, &dir, 12); hk_PlayerDamage((Il2CppObject*)me, sum, sound, vfx, scaled, scaled, nullptr);
    };
    auto near = [](Vec3 a, Vec3 b, float d) { return Len2(Minus(a, b)) < d * d; };
    auto last = [&]() { return g_pwDrawn.empty() ? PwDraw{} : g_pwDrawn.back(); };
    g_pwDrawn.clear(); g_pwResets = g_pwInits = 0; ghost({200, 0, 80}); frame(4);
    check(g_pwInits == 1 && g_pwResets >= 1 && g_pwDrawn.empty(), "a new ghost gets a picture of its own: your wounds aren't copied along with the mirror's body (2250)");
    // ==== where ====
    hurt(20, {100, 1.45f, 50.12f}, {0, 0, 1}, {0, 0, -300}); frame(0.1);
    check(g_pwDrawn.size() == 1 && last().on == rend && near(last().a, {200, 1.45f, 80.15f}, 0.03f), "a bullet in your face: a hole in the ghost's face (2251)");
    check(last().dmg == 2 && last().deform == 2 && last().r > 0.06f && last().r < 0.1f && !g_pwEcho, "...as big as the game's own mirror draws it, and not told back (2252)");
    hurt(10, {99.85f, 0.75f, 50}, {-1, 0, 0}, {300, 0, 0}); frame(0.1);
    check(g_pwDrawn.size() == 2 && near(last().a, {199.85f, 0.75f, 80}, 0.05f), "one in your left side, half way down: there on the ghost (2253)");
    head->pos.y = 0.8f; hurt(10, {100, 0.4f, 49.85f}, {0, 0, -1}, {0, 0, 300}); head->pos.y = 1.5f; frame(0.1);
    check(g_pwDrawn.size() == 3 && near(last().a, {200, 0.75f, 79.85f}, 0.05f), "crouching: half way down is half way down the ghost's body too (2254)");
    {   // PVPARMOR_OFF
        const bool okWas = PV.taking, stWas = PAR.stopped; const size_t n0 = g_pwDrawn.size(); PV.taking = PAR.stopped = true; hurt(6, {100, 1.0f, 50.15f}, {0, 0, 1}, {0, 0, -300}); PV.taking = okWas, PAR.stopped = stWas; frame(0.1);
        check(g_pwDrawn.size() == n0 + 1 && last().dmg <= (PieceOn("CLOTHAGAIN_OFF") ? 0.21f : 0) && last().deform > 0, "3757: a bullet your armour stopped leaves a dent and no hole, only the cloth over it is torn"); g_pwDrawn.resize(n0); }
    bone[1]->pos = {200, 0.7f, 81}; bone[1]->rot = {0.7071068f, 0, 0, 0.7071068f}; hurt(5, {100.15f, 0.7f, 50}, {1, 0, 0}, {-300, 0, 0}); frame(0.1);
    check(g_pwDrawn.size() == 4 && near(last().a, {200.15f, 0.7f, 81}, 0.06f), "the ghost bends: the wound is on the same part of it (2255)");
    bone[1]->pos = {200, 0.7f, 80}; bone[1]->rot = {0, 0, 0, 1};
    // ==== what ====
    size_t n = g_pwDrawn.size(); hurt(9, {100, 1.0f, 50.15f}, {-3, 0, 0.5f}, {3, 0, -0.5f}); frame(0.1);
    check(g_pwDrawn.size() == n + 1 && !last().line && last().dmg == 0 && last().deform > 0.2f, "a Sosig's club: a dent and no wound (2256)");
    {   // the same swing from a Sosig that holds a blade
        static FObj *sosig = New(&kObj), *hands = New(&kObj), *hand = New(&kObj), *hold = New(&kObj), *mw = New(&kObj), *body = New(&kObj); auto sWas = S; const auto enemies = g_enemies; const uint64_t who = 0x1234;
        hold->go = New(&kGO); FLD(sosig, 0x20, FObj*) = hands; FLD(hands, 0x20, FObj*) = hand; FLD(hand, 0x20, FObj*) = hold; FLD(hold, 0x20, FObj*) = mw; FLD(mw, 0x20, char*) = MkList({New(&kObj)}); FLD(sosig, 0x28, uint64_t) = who; FLD(sosig, 0x30, FObj*) = body;
        S.offHands = S.offHandL = S.offHandR = S.offHolding = 0x20; S.offSosigBody = 0x30; S.offBodyLinks = 0x20; S.mHitVfx = MI(2254); g_pwSplashes = 0; static FClass links{"List"}; FLD(body, 0x20, char*) = MkList({New(&kObj)}); *(FClass**)FLD(body, 0x20, char*) = &links; PW.offEntity = 0x28; PW.offMelee = PW.offBlades = 0x20; EnemyInfo e = {}; e.sosig = (Il2CppObject*)sosig; g_enemies = {e};
        n = g_pwDrawn.size(); memset(sum, 0, sizeof(sum)); const float amount = 9; const Vec3 at = {100, 0.9f, 50.15f}, no = {-3, 0, 0.5f}, dir = {3, 0, -0.5f}; memcpy(sum, &amount, 4); memcpy(sum + 4, &who, 8); memcpy(sum + 0x118, &at, 12); memcpy(sum + 0x124, &no, 12); memcpy(sum + 0x130, &dir, 12);
        hk_PlayerDamage((Il2CppObject*)me, sum, false, true, true, true, nullptr); frame(0.1);
        check(g_pwDrawn.size() == n + 1 && last().line && last().b.x - last().a.x > 0.1f && fabsf(last().a.y - last().b.y) < 0.05f && last().dmg > last().deform, "...with a blade in its hand: a cut, the way it was swung (2257)");
        check(g_pwSplashes == 1 && near(g_pwSplashAt, last().a, 0.01f), "...and mustard splashes there (PLAYERWOUNDSPLASH_OFF) (2277)");
        S = sWas; g_enemies = enemies; S.mHitVfx = nullptr;
    }
    n = g_pwDrawn.size(); hurt(6, {0, 0, 0}, {0, 0, 0}, {0, 0, -1}, true); hurt(6, {0, 0, 0}, {0, 0, 0}, {0, 0, -1}, true); frame(0.1);
    check(g_pwDrawn.size() == n + 2 && g_pwDrawn[n].a.y > 1.4f && last().a.y < 1.2f && last().a.z > 80.1f && last().r >= (PieceOn("WOUNDSIZE_OFF") ? 0.08f : 0.12f), "an explosion in front of you: head and body, on the side it came from (2258)");
    { const float hp = FLD(me, PWO_HP, float); FLD(me, PWO_HP, float) = 90; n = g_pwDrawn.size(); hurt(50, {100, 1.0f, 50.15f}, {0, 0, 1}, {0, 0, -300}); frame(0.1); printf("  (a Sosig's shot that took 50: %.0f mm)\n", last().r * 1000);
      check(g_pwDrawn.size() == n + 1 && last().r <= 0.0701f, "5434: a Sosig's bullet that took half your health leaves a hole as on a Sosig, not one of 20 cm (138, WOUNDSIZE_OFF)"); g_pwDrawn.resize(n); FLD(me, PWO_HP, float) = hp; }
    n = g_pwDrawn.size(); hurt(3, {100, 0, 50}, {0, 1, 0}, {0, -1, 0}, true, true, false); frame(0.1);
    check(g_pwDrawn.size() == n + 1 && last().a.y < 0.05f && last().dmg == 0, "a fall: a dent at the bottom (2259)");
    n = g_pwDrawn.size(); hurt(2, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, false, false); g_pwArmour = 0; hurt(20, {100, 1.45f, 50.12f}, {0, 0, 1}, {0, 0, -300}); g_pwArmour = 1; frame(0.1);
    check(g_pwDrawn.size() == n && !PW.mine.empty(), "radiation, and what cost no health (armour, your friend's shots): nothing (2260)");
    n = g_pwDrawn.size(); FLD(me, PWO_HP, float) = 90; frame(0.5); for (int i = 0; i < 30; i++) hurt(0.5f, {100.12f, 1.2f, 50.1f}, {0, 0, 1}, {0, 0, -300}), frame(0.02);
    check(g_pwDrawn.size() > n && g_pwDrawn.size() <= n + 21, "a laser on one spot: one mark that gets stronger, up to the most (2261)");
    {   // ---- clothes: the skinned pieces show it, as in the game
        static FClass skin{"SosigSkinner"}, list{"List"}; static FObj *coat = New(&kGO), *sk = New(&skin), *cr = New(&kRend), *hat = New(&kGO); static int added = 0, cleared = 0, told = 0; coat->comps = {sk, cr}; hat->comps = {New(&kRend)};
        auto avWas = AV; auto uWas = U.rendererType; auto partsWas = g_worn[0]; auto methodsWas = il2cpp_class_get_methods; auto invWas = il2cpp_runtime_invoke; char* l = MkList({}); *(FClass**)l = &list; static FakeMI mC{(void*)2255, "Clear", 0}, mA{(void*)2256, "Add", 1};
        il2cpp_class_get_methods = [](Il2CppClass* k, void** it) -> const MethodInfo* { FakeMI* m[] = {&mC, &mA}; const size_t i = (size_t)*it; if (k != (Il2CppClass*)&list || i > 1) return nullptr; *it = (void*)(i + 1); return (const MethodInfo*)m[i]; };
        static const MethodInfo* extra = MI(2257); PW.mExtra = extra; PW.offExtra = 0x30; AV.skinnerType = (Il2CppObject*)&skin; U.rendererType = (Il2CppObject*)&kRend; FLD(rend, 0x30, char*) = l; g_wornOn = g_dog.go;
        static FObj* cloth = New(&kRend); static bool skinned = true, tears = false; static int on = 0; static std::string (*text)(void*); text = [](void* s) { return ManagedToUtf8((Il2CppString*)s); };
        static const MethodInfo *mat = MI(3465), *key = MI(3466), *is = MI(3467); PW.mMat = mat; PW.mKey = key; PW.mIsKey = is; PW.mNum = nullptr;
        il2cpp_runtime_invoke = [](const MethodInfo* m, void* s, void** a, Il2CppObject** exc) -> Il2CppObject* { *exc = nullptr; if (m == mat) return (Il2CppObject*)cloth; if (m == key) { on++; tears |= text(a[0]) == "_ENABLE_DAMAGE"; return nullptr; }
            if (m == is) { static char box[24]; box[16] = text(a[0]) == "_ENABLE_DAMAGE" ? tears : skinned; return (Il2CppObject*)box; } if (m == (const MethodInfo*)&mC) { cleared++; return nullptr; } if (m == (const MethodInfo*)&mA) { added += a[0] == cr ? 1 : 100; return nullptr; } if (m == extra) { told++; return nullptr; } return PwInvoke(m, s, a, exc); };
        g_worn[0].hash = 77; g_worn[0].parts = {il2cpp_gchandle_new((Il2CppObject*)coat, false), il2cpp_gchandle_new((Il2CppObject*)hat, false)}; frame(0.5);
        check(cleared == 1 && added == 1 && told == 1, "your friend's coat is told to show the wounds under it, once (PLAYERWOUNDCLOTH_OFF) (2278)");
        check(tears && on == 1, "3465: a player's clothes don't take damage in the game: your friend's do, so holes show in them (138, CLOTHHOLES_OFF)");
        skinned = tears = false; on = 0; PG.worn = 0; frame(0.5); check(on == 0, "3466: ...only cloth that bends with the body, the others stay as they are");
        // 5426: the coat isn't bent by the body yet as it's put on; and one made anew, the same as before (CLOTHAGAIN_OFF)
        const bool waits = PG.clothLooks > 0; skinned = true; for (int i = 0; i < 4; i++) usleep(300000), frame(0.3); const bool later = on == 1 && tears; tears = false; on = 0; static FObj* coat2; coat2 = New(&kGO); coat2->comps = coat->comps; g_worn[0].parts[0] = il2cpp_gchandle_new((Il2CppObject*)coat2, false); frame(0.5); const bool anew = on == 1 && tears; tears = true; const int toldWas = told; for (int i = 0; i < 4; i++) frame(0.5);
        printf("  (a coat that isn't ready: looked at again %d, then torn %d; a new one just like it: %d; told again when nothing is new: %d)\n", waits, later, anew, told - toldWas);
        check(waits && later && anew && told <= toldWas + 1, "5426: clothes put on a moment ago, or made anew after a death, tear as well (138, CLOTHAGAIN_OFF)"); PW.mMat = PW.mKey = PW.mIsKey = nullptr;
        AV = avWas; U.rendererType = uWas; g_worn[0] = partsWas; il2cpp_class_get_methods = methodsWas; il2cpp_runtime_invoke = invWas; PW.mExtra = nullptr;
    }
    // ==== again ====
    for (int i = 0; i < 6; i++) hurt(5, {100, 1.1f - 0.12f * i, 50.15f}, {0, 0, 1}, {0, 0, -300}), frame(0.02);
    const size_t had = PG.theirs.size(); ghost({200, 0, 80}); g_pwDrawn.clear(); g_pwInits = 0; frame(0.01);
    const size_t some = g_pwDrawn.size(); frame(1); bool same = true; for (size_t i = 0; i < had && i < g_pwDrawn.size(); i++) same &= g_pwDrawn[i].on == rend;
    printf("  (%zu wounds here, %zu there; %zu in the first frame, %zu in all)\n", PW.mine.size(), had, some, g_pwDrawn.size());
    check(had >= 8 && had == PW.mine.size() && g_pwInits == 1 && some > 0 && some < had && g_pwDrawn.size() == had && same, "a ghost made anew has every wound again, a few a frame (2262)");
    E.peerSession = 6; g_pwDrawn.clear(); frame(1);
    check(PG.theirs.size() == PW.mine.size() && g_pwDrawn.size() == had, "a friend who comes later is told all of them, once (2263)");
    // ==== healing ====
    float d0, f0, d1, f1; PwStrongest(PW.mine, &d0, &f0); const float hp = FLD(me, PWO_HP, float); g_pwHealed[0] = 0; FLD(me, PWO_HP, float) = hp + (100 - hp) / 2; frame(0.1); const float early = g_pwHealed[0]; frame(2); PwStrongest(PG.theirs, &d1, &f1);
    check(d0 > 1.5f && fabsf(d1 - d0 / 2) < 0.02f && fabsf(g_pwHealed[0] - d0 / 2) < 0.02f, "half of what was missing comes back: half of the marks' strength goes (2264)");
    check(early > 0 && early < g_pwHealed[0] * 0.3f, "...bit by bit (PLAYERWOUNDHEAL_OFF: at once) (2265)");
    g_pwResets = 0; FLD(me, PWO_HP, float) = 100; frame(0.5); const int soon = g_pwResets; frame(2);
    check(PW.mine.empty() && PG.theirs.empty() && soon == 0 && g_pwResets == 1, "full health: slowly none left (2266)");
    // ==== all gone ====
    hurt(30, {100, 1.45f, 50.12f}, {0, 0, 1}, {0, 0, -300}); frame(0.1); g_pwResets = 0; hurt(200, {100, 1.45f, 50.12f}, {0, 0, 1}, {0, 0, -300}); FLD(me, PWO_DEAD, bool) = true; frame(0.1);
    check(PG.theirs.empty() && g_pwResets == 1, "you die: they're gone at once (2267)");
    FLD(me, PWO_DEAD, bool) = false; FLD(me, PWO_HP, float) = 100; g_pwDrawn.clear(); frame(1); check(g_pwDrawn.empty() && PW.mine.empty(), "...and you come back without any (2268)");
    hurt(30, {100, 1.45f, 50.12f}, {0, 0, 1}, {0, 0, -300}); frame(0.1); g_netLevel = 8; FLD(me, PWO_HP, float) = 100; frame(1); FLD(me, PWO_HP, float) = 70; frame(4);
    check(PG.theirs.size() == 1, "on to the next level of a run: your health comes along, and the wounds (2269)");
    g_myDeath.kind = DeathWatch::PUTBACK; g_myDeath.told = true; g_myDeath.at = t; frame(0.1); check(PG.theirs.empty(), "you fall out of the level: a new body (2270)"); g_myDeath = DeathWatch();
    hurt(20, {100, 1.45f, 50.12f}, {0, 0, 1}, {0, 0, -300}); frame(0.1); g_netLevel = 9; FLD(me, PWO_HP, float) = 100; frame(6); check(PG.theirs.empty() && PW.mine.empty(), "a new run: none (2271)");
    // ==== the game's own mirror ====
    g_pwMirror = mirror; FLD(mirror, PWO_MAP, void*) = New(&kObj); g_pwHealed[1] = 0; g_pwResets = 0; hurt(20, {100, 1.45f, 50.12f}, {0, 0, 1}, {0, 0, -300}); frame(0.1);
    check(PW.mirrors.size() == 1 && PG.theirs.size() == 1, "your own body in a mirror is the game's own drawing: known, not told twice (2272)");
    FLD(me, PWO_HP, float) = 100; frame(3); check(g_pwHealed[1] > 1.5f && g_pwResets == 101, "...and heals as you do, which the game leaves out (2273)"); g_pwMirror = nullptr;
    // ==== what comes from the net ====
    auto raw = [&](uint8_t part, float x, float r, float dmg, int count, size_t cut) { Wr m; m.u8(74); m.u8(0); m.u8((uint8_t)count); m.u8(part), m.u8(part), m.u8(0); m.f(x), m.f(0), m.f(0); m.f(r), m.f(dmg), m.f(0.5f); m.s.resize(m.s.size() - cut); OnPlayerWounds(m.s); return PG.theirs.size(); };
    check(raw(7, 0.1f, 0.1f, 1, 1, 0) == 0 && raw(2, NAN, 0.1f, 1, 1, 0) == 0 && raw(2, 0.1f, 1e9f, 1, 1, 0) == 0 && raw(2, 0.1f, 0.1f, -INFINITY, 1, 0) == 0 && raw(2, 0.1f, 0.1f, 1, 200, 0) == 0 && raw(2, 0.1f, 0.1f, 1, 1, 3) == 0 && raw(2, 0.1f, 0.1f, 1, 1, 0) == 1, "broken messages do nothing, a whole one does (2274)");
    PG.theirs.clear(); PG.draw.clear(); FLD(rend, PWO_ON, bool) = false; g_pwDrawn.clear(); hurt(20, {100, 1.45f, 50.12f}, {0, 0, 1}, {0, 0, -300}); frame(0.5); const bool none = g_pwDrawn.empty(); FLD(rend, PWO_ON, bool) = true; frame(0.1);
    check(none && g_pwDrawn.size() == 1, "wounds switched off in your settings: not drawn; on again: there (2275)");
    check(bytes > 100 && bytes < 4000, "few bytes for all of it (2276)");
    PG = PwFriend(); PW = pwWas; WD = wdWas; R = rWas; g_dog = dogWas; g_cfg.mode = cfgWas; g_netPlayer = playerWas; U.mPlayerHead = headWas; g_myFloor = floorWas; M.out = outWas; orig_AddDamage = addWas; orig_PlayerDamage = dmgWas; E.peerSession = peerWas; g_netLevel = levelWas; g_haveRemote = haveWas; g_lastRecv = recvWas;
    g_myDeath = deathWas; g_wornOn = wornWas; S.mHitVfx = hitWas; il2cpp_runtime_invoke = g_pwWas;
}
