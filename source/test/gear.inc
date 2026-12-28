// Second scenario of net_test
static FClass kAudio{"Audio"}, kFlashMgr{"MuzzleFlashManager"}, kParams{"SoundParams"}, kShotParams{"SoundParamsGunshot"},
    kPlaying{"PlayingSound"}, kRoundObj{"Round"}, kPocket{"Pocket"}, kWorld{"Ballistics"}, kProj{"ProjectileDef"}, kVfx{"VFX"},
    kTuple{"ValueTuple"}, kImpactParams{"SoundParamsObjectImpact"};
enum { SP_T = 0x20, SP_POS = 0x28, SP_SKIP = 0x34, SP_DELAY = 0x38, SP_NOREV = 0x3c, SP_GROUP = 0x40, SP_INT = 0x44, SP_EX = 0x48,
       GS_SUB = 0x50, GS_INT = 0x54, OI_INT = 0x58, OI_STR = 0x5c, OI_SURF = 0x60, RO_DATA = 0x20, RO_TIMER = 0x28, PK_PROXY = 0x20, PK_SHOW = 0x28, PK_SRC = 0x30,
       PK_STORABLE = 0x38, ST_IN = 0x50 };
static FObj *g_audio1, *g_flash1, *g_world1, *g_head, *g_muzzle;
static std::vector<FObj*> g_rounds;       // Round components lying about
static FakeMI g_stop{(void*)30, "Stop", 0};
static int g_origFires = 0, g_stops = 0, g_flashes = 0, g_harmlessFirst = 0, g_dangerous = 0, g_projectiles = 0;
static bool g_zeroed = true;              // the last projectile made has had its damage taken
static std::vector<Vec3> g_vels;
struct Heard { uint64_t g0; void* t; bool gun; float intensity; std::string extra; float ev; uint32_t group; bool impact; float hard; int strength, surface; };
static std::vector<Heard> g_heard;
static int g_buzzes = 0, g_buzzHeld = 0, g_buzzEmpty = 0, g_buzzMenu = 0, g_buzzReplay = 0;
static int Buzz(int hands, bool clip) { int was = g_buzzes; clip ? hk_HapticClip(nullptr, nullptr, hands, nullptr) : hk_HapticBuzz(nullptr, 1, 0.1f, hands, nullptr); return g_buzzes - was; }
static std::vector<Vec3> g_casingVel;
static std::vector<int> g_noises;  // how the enemies heard the friend's shots: 1 suppressed
static const MethodInfo *g_mGunshot = nullptr, *g_mProps = nullptr; static FClass kAiMgr{"AIManager"}; static FObj* g_aiMgr;

static FObj* OneOf(Il2CppObject* type) { return type == (Il2CppObject*)&kAudio ? g_audio1 : type == (Il2CppObject*)&kFlashMgr ? g_flash1 : type == (Il2CppObject*)&kAiMgr ? g_aiMgr : nullptr; }
static FObj* NewRoundObj(FObj* data, Vec3 p) {
    FObj* go = New(&kGO, "Round"); go->pos = p;
    FObj* vrb = New(&kVrb); vrb->go = go; FObj* r = New(&kRoundObj); r->go = go; go->comps = {vrb, r};
    FLD(r, RO_DATA, FObj*) = data; g_rounds.push_back(r);
    return r;
}
static Il2CppObject* o_play(Il2CppObject*, uint64_t g0, uint64_t, Il2CppObject* p, const MethodInfo*) {
    if (g_fxReplay) g_buzzReplay += Buzz(3, true) + Buzz(3, false);
    FObj* q = (FObj*)p; Heard h = {g0, FLD(q, SP_T, FObj*), q->k == &kShotParams, FLD(q, GS_INT, float), "", 0, FLD(q, SP_GROUP, uint32_t), q->k == &kImpactParams, FLD(q, OI_INT, float), FLD(q, OI_STR, int), FLD(q, OI_SURF, int)};
    if (void* ex = FLD(q, SP_EX, void*)) { h.extra = ManagedToUtf8(*(Il2CppString**)((char*)ex + 0x20)); h.ev = *(float*)((char*)ex + 0x28); }
    g_heard.push_back(h);
    FObj* pl = New(&kPlaying); FLD(pl, 0x30, void*) = (void*)0x5150;  // its FMOD event, started
    return (Il2CppObject*)pl;
}
static std::vector<float> g_shotVols;  // 28: what the friend's shots were turned down to
static void Play(FObj* t, uint64_t g0, bool gun, bool extra = false) {
    FObj* p = New(gun ? &kShotParams : &kParams); FLD(p, SP_T, FObj*) = t; FLD(p, GS_INT, float) = 0.7f;
    if (extra) { char* a = (char*)calloc(1, 0x30); *(uint64_t*)(a + 0x18) = 1; *(void**)(a + 0x20) = MkStr("Force"); *(float*)(a + 0x28) = 0.4f; FLD(p, SP_EX, char*) = a; }
    hk_PlaySound((Il2CppObject*)g_audio1, g0, ~g0, (Il2CppObject*)p, nullptr);
}
static void Impact(Vec3 at, uint64_t g0) {  // 84: ObjectImpacts.LateUpdate: no transform, only where it was
    FObj* p = New(&kImpactParams); FLD(p, SP_POS, Vec3) = at; FLD(p, OI_INT, float) = 0.6f; FLD(p, OI_STR, int) = 2; FLD(p, OI_SURF, int) = 5;
    hk_PlaySound((Il2CppObject*)g_audio1, g0, ~g0, (Il2CppObject*)p, nullptr);
}
static int g_collides = 0;
static ProjectileBuild o_spawn(Il2CppObject*, uint64_t, Vec3, const MethodInfo*) { return {1, 2}; }
static int g_pellets = 1;
static void o_fire(Il2CppObject* gun, Il2CppObject* ch, Il2CppObject*, const MethodInfo*) {
    g_origFires++;
    FObj* go = ((FObj*)gun)->go;
    for (int i = 0; i < g_pellets; i++) hk_Spawn((Il2CppObject*)g_world1, 5, {(float)i, 0, 350}, nullptr);
    Play(go->slide, 0xF1, true);
    SetChamber(go, nullptr);
    NewRoundObj(MkRound(true), {go->pos.x + 0.05f, go->pos.y, go->pos.z});  // the casing
}
#include "jellygloves.inc"
static FClass kThrow{"Throwable"};
static int g_copyMuted = 0;
static int g_leftBundle = 0;
static bool g_armedGun = false, g_armedClub = false;
static bool GearInvoke(const MethodInfo* m, void* self, void** a, Il2CppObject** out) {
    static struct { uint8_t h[0x10]; uint64_t a, b; } box;
    *out = nullptr;
    if (m == IT.mSetGlovePerHand && m) { PutJelly(*(int*)a[1]); return true; }
    if (m == IT.mGetProperty && m) { *out = (Il2CppObject*)self; return true; }
    if (m == NA.mLeaveGroup) { g_leftBundle += ((FObj*)a[0])->go->cached != nullptr; return true; }
    if (m == FX.mPlay) { *out = o_play((Il2CppObject*)self, *(uint64_t*)a[0], 0, (Il2CppObject*)a[1], nullptr); return true; }
    if (m == FX.mParamsCtor || m == FX.mGunshotCtor || m == FX.mImpactCtor) return true;
    if (m == FX.mMuzzleT) { FObj* g = ((FObj*)self)->go; g_muzzle->pos = {g->pos.x, g->pos.y, g->pos.z + 0.2f}; *out = (Il2CppObject*)g_muzzle; return true; }
    if (m == FX.mRoundDef) { *out = (Il2CppObject*)FLD((FObj*)self, O_RD_DEF, FObj*); return true; }
    if (m == FX.mProjDef) { static FObj* p = New(&kProj); *out = (Il2CppObject*)p; return true; }
    if (m == FX.mBaked) { box.a = 77; *out = (Il2CppObject*)&box; return true; }
    if (m == FX.mSpawn) {
        if (!g_zeroed) g_dangerous++;
        g_zeroed = false; g_projectiles++; g_vels.push_back(*(Vec3*)a[1]);
        box.a = 1000 + g_projectiles; box.b = 4; *out = (Il2CppObject*)&box; return true;
    }
    if (m == FX.mAddDamage) { float* f = (float*)a[1]; if (f[0] == 0 && f[1] == 0 && f[2] == 0) g_zeroed = true, g_harmlessFirst++; return true; }
    if (m == FX.mAt || m == FX.mSource || m == FX.mIgnore) { if (!g_zeroed) g_dangerous++; return true; }
    if (m == FX.mLastMuzzle) return true;
    if (m == g_mGunshot) { g_noises.push_back(*(bool*)a[1]); return true; }
    if (m == MT.has && MT.has) { box.a = 1; *out = (Il2CppObject*)&box; return true; }  // 107: a melee weapon by its type
    if (m == g_mProps) { *out = FLD((FObj*)self, 0x30, Il2CppObject*); return true; }
    if (m == FX.mBarrelVfx) { static FObj* v = New(&kVfx); *out = (Il2CppObject*)v; return true; }
    if (m == FX.mFlash) { g_flashes++; return true; }
    if (m == (const MethodInfo*)&g_stop) { g_stops++; return true; }
    if (m == FX.mInstantiateRound) { *out = (Il2CppObject*)NewRoundObj((FObj*)a[0], *(Vec3*)a[1]); return true; }
    return false;
}

static int Gear(bool host, double secs) {
    g_fxLogs = 80;
    g_audio1 = New(&kAudio); g_flash1 = New(&kFlashMgr); g_world1 = New(&kWorld); g_head = New(&kTr); g_muzzle = New(&kTr);
    il2cpp_class_get_field_from_name = [](Il2CppClass*, const char*) -> FieldInfo* { return nullptr; };
    il2cpp_class_get_type = [](Il2CppClass* k) { return (const Il2CppType*)k; };
    il2cpp_type_get_object = [](const Il2CppType* t) { return (Il2CppObject*)t; };
    il2cpp_field_static_get_value = [](FieldInfo*, void* v) { *(FObj**)v = g_world1; };
    il2cpp_array_new = [](Il2CppClass* k, size_t n) -> void* {
        char* a = (char*)calloc(1, 0x20 + 16 * n); *(FClass**)a = &kArr; *(uint64_t*)(a + 0x18) = n; return a; };
    il2cpp_class_get_methods = [](Il2CppClass* k, void** it) -> const MethodInfo* {
        if (*it) return nullptr; *it = (void*)1;
        return k == (Il2CppClass*)&kFirearm ? (const MethodInfo*)&g_getBarrels : k == (Il2CppClass*)&kPlaying ? (const MethodInfo*)&g_stop : nullptr; };
    FX.tried = FX.shotOk = FX.soundOk = FX.casingOk = FX.flashOk = true;
    FX.offPsInstance = 0x30;
    FX.mEvSetVolume = MI(+[](void*, float v, const MethodInfo*) -> int { g_shotVols.push_back(v); return 0; });
    FX.mEvMinMax = MI(+[](void*, float* mn, float* mx, const MethodInfo*) -> int { *mn = *mx = 0; return 0; });  // heard at the ear: no fall-off of its own
    FX.Audio = (Il2CppClass*)&kAudio; FX.Flash = (Il2CppClass*)&kFlashMgr; FX.SoundParams = (Il2CppClass*)&kParams; FX.Gunshot = (Il2CppClass*)&kShotParams;
    FX.ParamTuple = (Il2CppClass*)&kTuple;
    const MethodInfo** ms[] = {&FX.mPlay, &FX.mParamsCtor, &FX.mGunshotCtor, &FX.mMuzzleT, &FX.mRoundDef, &FX.mProjDef, &FX.mBaked, &FX.mSpawn,
                               &FX.mAddDamage, &FX.mAt, &FX.mSource, &FX.mIgnore, &FX.mLastMuzzle, &FX.mBarrelVfx, &FX.mFlash, &FX.mInstantiateRound, &FX.mDestroyEntity, &FX.mImpactCtor};
    for (auto p : ms) *p = MI(40);
    g_aiMgr = New(&kAiMgr); FLD(g_aiMgr, 0x20, FObj*) = New(&kObj); S.AIManager = (Il2CppClass*)&kAiMgr; FX.aiOk = true; FX.offDefaultSounds = 0x20; FX.mGetGunshot = g_mGunshot = MI(181); FX.mAiSound = MI(182);
    FX.mMuzzleProps = g_mProps = MI(183); FX.offCanSup = 0x28; FX.offIsSup = 0x20; FX.offSupAfter = 0x21;
    FX.spTransform = SP_T; FX.spWorld = SP_POS; FX.spSkip = SP_SKIP; FX.spDelay = SP_DELAY; FX.spNoReverb = SP_NOREV; FX.spGroup = SP_GROUP;
    FX.spInterval = SP_INT; FX.spExtra = SP_EX; FX.gsSubsonic = GS_SUB; FX.gsIntensity = GS_INT;
    FX.ObjImpact = (Il2CppClass*)&kImpactParams; FX.oiIntensity = OI_INT; FX.oiStrength = OI_STR; FX.oiSurface = OI_SURF;
    orig_ThrowableCollide = [](Il2CppObject*, Il2CppObject*, const MethodInfo*) { g_collides++; };
    FX.roundType = (Il2CppObject*)&kRoundObj; FX.offRoundData = RO_DATA; FX.offDespawn = RO_TIMER; FX.offOverrideVfx = 0x20;
    FX.mGetLin = MI(+[](Il2CppObject*, const MethodInfo*) { return Vec3{1, 2, 3}; }); FX.mGetAng = FX.mGetLin;
    H.mRbLinVel = MI(+[](Il2CppObject*, Vec3 v, const MethodInfo*) { g_casingVel.push_back(v); });
    IT.mIsChildOf = MI(+[](Il2CppObject* t, Il2CppObject* root, const MethodInfo*) { return ((FObj*)t)->go == (FObj*)root; });
    orig_HapticClip = [](Il2CppObject*, Il2CppObject*, int, const MethodInfo*) { g_buzzes++; }; orig_HapticBuzz = [](Il2CppObject*, float, float, int, const MethodInfo*) { g_buzzes++; };
    orig_PlaySound = o_play; orig_Fire = o_fire; orig_Spawn = o_spawn;
    orig_RoundUpdate = [](Il2CppObject* r, const MethodInfo*) { FLD((FObj*)r, RO_TIMER, float) += 0.01f; };
    NA.pocketType = (Il2CppObject*)&kPocket; NA.offPocketProxy = PK_PROXY; NA.offPocketShow = PK_SHOW; NA.offPocketSource = PK_SRC;
    NA.offPocketStorable = PK_STORABLE; NA.offInStorage = ST_IN;
    U.mPlayerHead = MI(+[](Il2CppObject*, const MethodInfo*) { return (Il2CppObject*)g_head; });

    // a round in a bundle in the hand, taken away by the mod
    NA.throwableType = (Il2CppObject*)&kThrow; NA.offThrowGroup = 0x20; NA.mLeaveGroup = MI(41); U.GameObject = (Il2CppClass*)&kGO;
    FObj* bundled = New(&kGO, "Round"); FObj* thr = New(&kThrow); thr->go = bundled; bundled->comps = {thr}; FLD(thr, 0x20, FObj*) = New(&kThrow);
    DestroyLater((Il2CppObject*)bundled);

    // each player stands somewhere else, turned; the other one sees them there
    Pose heads[2] = {{0, 1.7f, 0, 0, 0, 0, 1}, {5, 1.7f, 5, 0, 0.7071068f, 0, 0.7071068f}};
    Vec3 hands[2][2] = {{{-0.3f, 1.2f, 0.4f}, {0.3f, 1.2f, 0.4f}}, {{5.4f, 1.2f, 5.3f}, {5.4f, 1.2f, 4.7f}}};
    int me = host ? 0 : 1;
    g_head->pos = {heads[me].px, heads[me].py, heads[me].pz}; g_head->rot = {heads[me].qx, heads[me].qy, heads[me].qz, heads[me].qw};
    // a holster on you, with its picture of what's in it at the hip
    FObj* pgo = New(&kGO, "Player"); g_player->go = pgo;
    FObj* pocket = New(&kPocket); pocket->go = pgo; pgo->comps = {pocket};
    FObj* proxy = New(&kGO, "proxy"); FLD(pocket, PK_PROXY, FObj*) = proxy; FLD(pocket, PK_SHOW, bool) = true;
    Vec3 hip[2] = {{0.2f, 0.9f, 0.05f}, {5.05f, 0.9f, 4.8f}};
    proxy->pos = hip[me];
    auto putAway = [&](FObj* st) { st->inStorage = true; FLD(st, ST_IN, FObj*) = pocket; FLD(pocket, PK_STORABLE, FObj*) = st; st->go->pos = {0, -50, 0}; };
    if (host) putAway(MakeItem("Item_Revolver", {0, -50, 0}, 6));  // never touched: on you since the Hub

    auto near = [](Vec3 a, Vec3 b, float d = 0.03f) { return fabsf(a.x - b.x) < d && fabsf(a.y - b.y) < d && fabsf(a.z - b.z) < d; };
    double start = NowSec(); int phase = 0, shots = 0; FObj* mag = nullptr;
    bool revolverSeen = false, magIn = false, magFollows = false, gunFollows = false, joined = false, wellLocked = false, gunAtHip = false, magLies = false, selfMuted = false;
    int rounds = -1, myMagRounds = -1, fires0 = 0; float worst = 0; bool worstOn = false; Vec3 last = {};
    // what the other holds or wears can't be grabbed; a grab in the same moment is refused
    bool gunBlocked = false, magBlocked = false, revolverBlocked = false, gunFreeAgain = false, keptGun = false, gotBack = false,
         hipBlocked = false, droppedMagFree = false, raced = false;
    int dropsAfterRace = -1, regrabs = 0; bool racedAgain = false;
    // 134, 3760 to 3765: the host lets others take things from belts and vests (belts.inc; BELTTAKE_OFF: fails)
    static FObj* beltPocket; beltPocket = pocket; static decltype(il2cpp_runtime_invoke) beltInv; beltInv = il2cpp_runtime_invoke; static int beltOut = 0; static const size_t PK_LOCK = 0x68;
    DA.mPocketOut = MI(3760), DA.mPocketHarness = MI(3761), g_belt.mLocked = MI(3762), g_belt.looked = true;
    il2cpp_runtime_invoke = [](const MethodInfo* m, void* self, void** a, Il2CppObject** exc) -> Il2CppObject* {
        static struct { void* k; void* mon; bool v; } box = {};
        if (m == g_belt.mLocked) return *exc = nullptr, box.v = FLD((FObj*)self, PK_LOCK, bool), (Il2CppObject*)&box;
        if (m == DA.mPocketHarness) return *exc = nullptr, nullptr;
        if (m == DA.mPocketOut) { *exc = nullptr; FObj* st = (FObj*)a[0]; st->inStorage = false; FLD(st, ST_IN, FObj*) = nullptr; FLD(beltPocket, PK_STORABLE, FObj*) = nullptr; beltOut++; return nullptr; }
        return beltInv(m, self, a, exc); };
    bool beltTook = false, beltTold = false, beltFree = false, beltMine = false, beltGone = false, beltLocked = false, beltKept = false, beltOpen = false; int beltStep = 0;
    int friendsCasings = 0;
    while (NowSec() - start < secs) {
        double t = NowSec() - start;
        BeltFrame();
        if (t < 8.7) { friendsCasings = 0; for (FObj* r : g_rounds) friendsCasings += FLD(FLD(r, RO_DATA, FObj*), O_RD_FIRED, bool); }  // they fade after a while
        if (host && beltStep == 0 && t > 9) beltStep = 1, BeltSet(true);
        if (host && beltStep == 1 && t > 9.7 && t < 9.9) { FObj* g = Find("Item_Pistol"); beltStep = 2; beltLocked = g && !GrabAllowed(g); if (g) Grab(0, g, true); }  // spawnlocked in their pocket: by force it stays theirs too
        if (host && beltStep == 2 && t > 10.6) { FObj *g = Find("Item_Pistol"), *r = Find("Item_Revolver"); beltStep = 3; beltKept = g && near(g->go->pos, hip[1]) && !FLD(g_hand[0], O_HOLD, FObj*); beltGone = r && beltOut == 1 && !r->inStorage && !FLD(pocket, PK_STORABLE, FObj*) && Count("Item_Revolver") == 1 && !KeptHere(*NetByKey((Il2CppObject*)VrbOf(r))) && !NetByKey((Il2CppObject*)VrbOf(r))->mine; }
        if (host && beltStep == 3 && t > 11.3) { FObj* g = Find("Item_Pistol"); beltStep = 4; beltOpen = g && GrabAllowed(g); }
        if (!host && beltStep == 0 && t > 8.9) beltStep = 1, FLD(pocket, PK_LOCK, bool) = true;
        if (!host && beltStep == 1 && t > 9.6) { FObj* r = Find("Item_Revolver"); beltStep = 2; beltTold = BeltMay(); beltFree = r && GrabAllowed(r); beltTook = r && Grab(1, r); }
        if (!host && beltStep == 2 && t > 10.7) { FObj* r = Find("Item_Revolver"); beltStep = 3; NetItem* n = r ? NetByKey((Il2CppObject*)VrbOf(r)) : nullptr; beltMine = n && n->mine && !n->claimed && FLD(g_hand[1], O_HOLD, FObj*) == r; FLD(pocket, PK_LOCK, bool) = false; }
        if (!host && !g_havePeer) g_havePeer = ResolvePeer();
        Receive();
        if (g_havePeer) {
            static uint32_t seq = 0; StatePacket sp = {}; memcpy(sp.magic, "H3C1", 4); sp.version = kProtocol; sp.seq = ++seq; sp.sceneHash = 7;
            SendNoLoss(&sp, sizeof(sp));
        }
        SendEvents(false);
        for (int h = 0; h < 2; h++) { g_handT[h]->pos = hands[me][h]; Vec3 f = hands[1 - me][h]; g_smooth[1 + h] = {f.x, f.y, f.z, 0, 0, 0, 1}; }
        g_smooth[0] = heads[1 - me];
        FObj* gun = Find("Item_Pistol");
        if (!host && t > 4.3) hands[1][0] = {5.4f, 1.2f, 5.3f};
        if (host) {
            if (phase == 0 && t > 0.3) Hover(1, gun);
            if (phase == 0 && t > 0.5) phase = 1, Grab(1, gun);
            if (phase == 1 && t > 1.0) { phase = 2; mag = MakeItem("Item_Mag", {0, 1, 0}, 0); SetMagRounds(mag->go, 7); Grab(0, mag); }
            if (phase == 2 && t > 1.6) { phase = 3; JoinInto(mag->go, gun->go); FLD(CompOf(gun->go, &kWell), O_WELL_LOCKED, bool) = true; Play(gun->go->slide, 0xC1, false, true); }
            if (phase == 3 && t > 2.0) phase = 4, Drop(0);
            if (phase == 4 && shots < 3 && t > 2.5 + shots * 0.3) {
                {
                    FObj *a = New(&kObj), *b = New(&kObj); FLD(a, 0x21, bool) = shots != 1; FLD(b, 0x20, bool) = true; FLD(gun->go->barrel, 0x30, void*) = MkArray({a, b}); FLD(gun->go->barrel, 0x28, bool) = shots != 2;
                }
                SetChamber(gun->go, MkRound(false)); g_pellets = shots == 1 ? 8 : 1; shots++;
                hk_Fire((Il2CppObject*)CompOf(gun->go, &kFirearm), (Il2CppObject*)ChamberOfGo(gun->go), (Il2CppObject*)gun->go->barrel, nullptr);
            }
            if (phase == 4 && t > 4.0) { phase = 5; Drop(1); gun->go->pos = {2, 0, 2}; }
            if (phase == 5 && t > 6.6 && !raced) { raced = true; Grab(0, gun, true); }  // reaches for it in J's hand in the same moment
            else if (raced && !FLD(g_hand[0], O_HOLD, FObj*) && t < 8.2) {
                if (!racedAgain && t > 7.2) racedAgain = true, Grab(0, gun, true);  // once more, less than 2 s later
                else regrabs += Grab(0, gun);  // refused, the grip still closed: the game would take it right back
            }
        } else {
            if (phase == 0 && t > 4.5) Hover(0, gun);
            if (phase == 0 && t > 4.7) { phase = 1; Grab(0, gun); }
            if (phase == 1 && t > 5.6) { phase = 2; Unjoin(CompOf(gun->go, &kWell)); Grab(1, Find("Item_Mag")); }
            if (phase == 2 && t > 6.6) { phase = 3; FObj* m = FLD(g_hand[1], O_HOLD, FObj*); Drop(1); m->go->pos = {3, 0, 3}; }
            if (phase == 3 && t > 6.75 && t < 6.85) keptGun = FLD(g_hand[0], O_HOLD, FObj*) == gun && !VrbOf(gun)->kin;
            if (phase == 3 && t > 6.9) { phase = 4; Drop(0); putAway(gun); }
        }
        // 84: the gun in the host's hand bumps into something; its copy here does by itself
        auto collide = [&]() { FObj* th = New(&kThrow); th->go = gun->go; hk_ThrowableCollide((Il2CppObject*)th, nullptr, nullptr); };
        auto off = [&](float x) { Vec3 p = gun->go->pos; return Vec3{p.x + x, p.y, p.z}; };
        static int bump = 0;
        if (host && gun && bump == 0 && t > 2.1) bump = 1, Impact(off(0.8f), 0xB2), Impact(off(0.2f), 0xB5);  // nothing of ours bumped
        if (host && gun && bump == 1 && t > 2.2) bump = 2, collide(), Impact(off(0.8f), 0xB1), Impact(off(3), 0xB3);
        if (!host && gun && bump == 0 && t > 4.1) { bump = 1; int was = g_stops; collide(); Impact(off(0.8f), 0xB4); g_copyMuted = g_stops - was; }
        for (int h = 0; h < 2; h++)
            if (FObj* st = FLD(g_hand[h], O_HOLD, FObj*)) if (!(st == mag && phase == 3)) st->go->pos = {g_handT[h]->pos.x, g_handT[h]->pos.y, g_handT[h]->pos.z + 0.1f};
        for (auto* st : g_world)  // a joined magazine sits in its gun
            if (Live(st) && CompOf(st->go, &kMagazine)) if (FObj* w = FLD(CompOf(st->go, &kMagazine), O_MAG_WELL, FObj*)) st->go->pos = {w->go->pos.x, w->go->pos.y - 0.1f, w->go->pos.z};
        std::vector<FObj*> rs = g_rounds;
        for (FObj* r : rs) hk_RoundUpdate((Il2CppObject*)r, nullptr);
        ItemsFrame((Il2CppObject*)g_player, 7, true, 0.011f);
        FxFrame();
        MsgPump();
        if (FObj* fm = Find("Item_Mag")) if (!host && gun) {  // how far the magazine moves in one frame while it goes in (host 1.6 s)
            Vec3 p = fm->go->pos; float d = sqrtf((p.x - last.x) * (p.x - last.x) + (p.y - last.y) * (p.y - last.y) + (p.z - last.z) * (p.z - last.z));
            if (t > 1.2 && t < 2.0) { if (worstOn && d > worst) worst = d; worstOn = true; }
            last = p;
            if (t > 2.0 && t < 2.1) magIn = near(p, {gun->go->pos.x, gun->go->pos.y - 0.1f, gun->go->pos.z}) && Count("Item_Mag") == 1;
        }
        if (!host && t > 3.9 && t < 4.0 && gun) {
            fires0 = g_origFires;  // our copy can't go off, or make a sound, by itself
            hk_Fire((Il2CppObject*)CompOf(gun->go, &kFirearm), (Il2CppObject*)ChamberOfGo(gun->go), (Il2CppObject*)gun->go->barrel, nullptr);
            if (!g_stops) Play(gun->go->slide, 0xD9, false);
            selfMuted = g_origFires == fires0 && g_stops == 1;
        }
        // 107: what the enemies here are told of the friend's hands: the gun in the right one, the thing in the left a club (no blade)
        static bool armed = false;
        if (!host && !armed && t > 1.4 && gun) {
            armed = true;
            AR.tried = AR.ok = true; AR.melee = 0; AR.gun = 1; AR.aim[0] = 0x10; AR.aim[1] = 0x30; AR.has = 0; AR.pos = 4; AR.dir = 0x10;
            MT.tried = true; MT.has = MI(184); MT.type = (Il2CppObject*)&kObj;
            for (auto& n : g_net) if (!n.mine && n.kind == NK_LEFT) { FreeHandle(n.gun); FreeHandle(n.barrelsArr); n.barrelsTried = NowSec();  /* every fake item has a gun's script */ DefEntry d = {}; d.defHash = n.defHash; d.def = (Il2CppObject*)New(&kObj); g_defs.push_back(d); }
            uint8_t b[0x60] = {}; bool told = GhostArms(b, sizeof(b)); Vec3 at, dir; memcpy(&at, b + 0x14, 12); memcpy(&dir, b + 0x20, 12); Vec3 g = gun->go->pos;
            g_armedGun = told && b[1] && b[0x10] && !b[0x30] && near(at, {g.x, g.y, g.z + 0.2f}) && fabsf(dir.x * dir.x + dir.y * dir.y + dir.z * dir.z - 1) < 1e-3f;
            g_armedClub = told && b[0];
        }
        if (!host && t > 3.4 && t < 3.5) { FObj* r = Find("Item_Revolver"); revolverSeen = r && near(r->go->pos, hip[0]); revolverBlocked = r && !GrabAllowed(r); }
        if (!host && t > 3.0 && t < 3.1 && gun) { FObj* m = Find("Item_Mag"); gunBlocked = !GrabAllowed(gun) && !CanReach(gun); magBlocked = m && !GrabAllowed(m); }
        if (!host && t > 4.4 && t < 4.5 && gun) gunFreeAgain = GrabAllowed(gun) && VrbOf(gun)->kin && CanReach(gun);
        if (host && t > 8.6 && t < 8.7 && gun) { gotBack = VrbOf(gun)->kin && !FLD(g_hand[0], O_HOLD, FObj*) && Count("Item_Pistol") == 1; dropsAfterRace = g_forceDrops; }
        if (!host && t > 5.2 && t < 5.3 && gun) {
            FObj* w = CompOf(gun->go, &kWell); FObj* m = FLD(w, O_WELL_MAG, FObj*);
            joined = m && g_inserts == 1 && Count("Item_Mag") == 1; wellLocked = FLD(w, O_WELL_LOCKED, bool); myMagRounds = m ? MagRounds(m->go) : -1;
        }
        static bool b1 = false, b2 = false, b3 = false;
        if (!b1 && t > 2.4) b1 = true, g_buzzEmpty = host ? 0 : Buzz(2, true), g_buzzHeld = host ? Buzz(2, true) : 0;
        if (!b2 && t > 5.2) { b2 = true; if (!host) g_buzzHeld = Buzz(1, true); }
        if (!b3 && t > 8.2) b3 = true, g_buzzMenu = Buzz(1, false);
        if (host && t > 6.4 && t < 6.5) {
            FObj* m = Find("Item_Mag"); Vec3 hp = hands[1][1], gp = hands[1][0];
            magFollows = m && !FLD(VrbOf(m), O_VRB_PARENT, FObj*) && near(m->go->pos, {hp.x, hp.y, hp.z + 0.1f});
            gunFollows = gun && near(gun->go->pos, {gp.x, gp.y, gp.z + 0.1f});
        }
        if (host && t > 8.4 && t < 8.95) {
            FObj* m = Find("Item_Mag"); magLies = m && near(m->go->pos, {3, 0, 3}); gunAtHip = gun && near(gun->go->pos, hip[1]) && Count("Item_Pistol") == 1;
            hipBlocked = gun && !GrabAllowed(gun); droppedMagFree = m && GrabAllowed(m);
        }
        usleep(11000);
    }
    int failures = 0;
    auto check = [&](bool ok, const char* what) { printf("  %-66s %s\n", what, ok ? "OK" : "FAIL"); if (!ok) failures++; };
    printf("%s (gear): projectiles %d, flashes %d, sounds %d, casings %d, inserts %d, biggest step %.3f m\n", host ? "host" : "join", g_projectiles, g_flashes,
           (int)g_heard.size(), friendsCasings, g_inserts, worst);
    check(g_buzzHeld == 1 && g_buzzMenu == 1, "vibration: what you hold and what you touch still shake your hand");
    check(g_leftBundle == 1 && !bundled->cached, "a round held in a bundle leaves it before it's taken away");
    check(!g_buzzEmpty && !g_buzzReplay, "vibration: nothing your friend does");
    if (host) {
        check(g_origFires == 3 && friendsCasings == 3 && g_projectiles == 0, "your own shots: fired once each, nothing comes back");
        check(magFollows, "friend pulls the magazine out of the gun they took: it's in their hand");
        check(gunFollows, "...and the gun in their other one");
        check(magLies, "they drop it: it lies where they dropped it");
        check(gunAtHip, "gun put away: seen in the holster on their body (not floating)");
        check(gotBack && racedAgain && dropsAfterRace == 2, "reached for the gun in their hand in the same moment, twice: they keep it, ours lets go");
        check(regrabs == 0, "...and a hand still closed can't take it right back");
        check(hipBlocked, "the gun in their holster can't be grabbed");
        check(droppedMagFree, "the magazine they dropped can be");
        if (secs > 11.5) {
            check(beltGone, "3760: belts allowed: your friend took the revolver out of your holster, and the holster is empty (134)");
            check(beltLocked && beltKept, "3761: ...the gun in their spawnlocked holster can't be taken, not by force either (134)");
            check(beltOpen, "3762: ...once it isn't spawnlocked, it can (134)");
        }
    } else {
        check(revolverSeen, "never touched, on the host's hip since the start: seen there");
        check(revolverBlocked, "...and can't be grabbed from there");
        if (secs > 11.5) check(beltTold && beltFree && beltTook, "3763: the host allows it: what's on their belt can be grabbed (134)"), check(beltMine, "3764: ...and it's yours, in your hand (134)");
        check(gunBlocked && magBlocked, "the gun in the host's hand can't be grabbed, nor the magazine in it");
        check(gunFreeAgain, "...once they put it down, it can");
        check(keptGun && g_forceDrops == 0, "the host reached for it in our hand in the same moment: we keep it");
        check(worst < 0.16f, "magazine glides into the gun (no jump)");
        check(magIn, "...and sits in it");
        check(g_projectiles == 10, "3 shots, one of 8 pellets: each projectile flies here, once");
        check(g_vels.size() == 10 && g_vels[2].x == 1 && g_vels[2].z == 350, "...with the directions they had");
        check(g_harmlessFirst == 10 && !g_dangerous, "...and none can hurt anyone, from the first moment");
        check(g_flashes == 3, "a muzzle flash for each shot");
        check(g_noises == std::vector<int>{1, 0, 0}, "the enemies hear a suppressed shot of theirs as one, and only that");
        check(g_armedGun, "the enemies know of the gun in the friend's hand and where it points (107)");
        check(g_armedClub, "...and of a club, which has no blade (107)");
        int shotsHeard = 0, clicks = 0; bool onGun = true, extra = false, muffled = true;
        for (auto& h : g_heard) { if (h.g0 == 0xF1 && h.gun) { shotsHeard++; onGun &= h.t != nullptr && fabsf(h.intensity - 0.7f) < 1e-6f; muffled &= h.group == 3; } if (h.g0 == 0xC1) { clicks++; extra = h.extra == "Force" && fabsf(h.ev - 0.4f) < 1e-6f; } }
        check(shotsHeard == 3 && onGun, "each shot is heard once, from their gun");
        check(g_fxShotLogs >= 3, "...and each is in the log, though other sounds used up theirs (28)");
        check(muffled, "...muffled by walls and distance like an enemy's shot, not at your ear (28)");
        check(g_shotVols.size() == 3 && fabsf(FriendShotVolume(40, 0, 0) - 0.3f) < 1e-4f && FriendShotVolume(2, 0, 0) == 1 && fabsf(FriendShotVolume(40, 1, 50) - 0.3f) < 1e-4f,
              "...and turned down with distance: 25 % at 40 m, full at 2 m (28)");
        check(fabsf(FriendShotVolume(31, 1, 20) - 12.f / 31) < 1e-3f && FriendShotVolume(100, 1, 20) < 0.2f,
              "...also when the sound says it fades by itself (it doesn't): 26 % at 31 m, less past twice its range (28, 0.33.0)");
        check(fabsf(FriendShotVolume(50, 1, 20) - 0.12f) < 1e-3f && FriendShotVolume(200, 1, 20) > 0.08f && FriendShotVolume(250, 1, 20) < FriendShotVolume(60, 1, 20) && FriendShotVolume(500, 1, 20) > 0.03f && FriendShotVolume(500, 1, 20) < 0.05f && FriendShotVolume(3000, 1, 20) <= 0.03f, "3814: a shot far away is still heard, very quietly, and gone only much further off; near by the falloff is as before (28)");
        { bool falls = true; for (float d = 1; d < 2000; d += 1) falls &= FriendShotVolume(d + 1, 1, 20) <= FriendShotVolume(d, 1, 20) + 1e-6f; check(falls, "3819: ...and never louder further away (28)"); }
        check(clicks == 1 && extra, "the magazine's click too, with its settings");
        check(g_fxNew > 0 && g_fxGot > g_fxNew && g_fxGot <= 3 * g_fxNew, "each effect arrives three times, not four (102)");
        {   // 102: five small packets in a frame go out as one
            NetFlush();
            uint32_t in0 = g_netInner, w0 = g_netWire;
            char junk[20] = "H3Z9 (nothing)";
            for (int i = 0; i < 5; i++) NetSend(junk, sizeof(junk));
            NetFlush();
            check(g_netInner - in0 == 5 && g_netWire - w0 == 1, "a frame's packets go out together, in one packet (102)");
        }
        {   // 102: the traffic counters
            g_trafficN = 0; g_trafSince = 0; g_trafWorstOut = g_trafSecOut = g_trafSecIn = g_trafSecOutB = 0; TrafficReport(1000);
            for (int i = 0; i < 300; i++) TrafficNote("H3F1xxxx", 100, true), TrafficWire(100, true);
            TrafficNote("H3C1xxxx", 60, false); TrafficReport(1001.2);
            bool counted = g_trafficN == 2 && g_trafWorstOut == 300 && g_traffic[0].outP == 300 && g_traffic[0].outB == 30000 && g_traffic[1].inP == 1;
            TrafficReport(1016);
            check(counted && g_traffic[0].outP == 0 && g_trafWorstOut == 0, "the traffic is counted by kind, with the worst second, and logged every 15 s (102)");
        }
        int b1 = 0, b5 = 0, no = 0; bool asIs = true, near5 = true;
        for (auto& h : g_heard) {
            bool right = h.impact && fabsf(h.hard - 0.6f) < 1e-6f && h.strength == 2 && h.surface == 5;
            if (h.g0 == 0xB1) b1++, asIs &= right;
            if (h.g0 == 0xB5) b5++, near5 &= right;
            no += h.g0 == 0xB2 || h.g0 == 0xB3;
        }
        check(b1 == 1, "their gun bumps into something 0.8 m from its middle: heard here, once (84)");
        check(b1 && asIs, "...as hard, and on the same surface, as there (84)");
        check(b5 == 1 && near5, "an impact right at their gun: the same (84)");
        check(!no, "...but no impact that nothing of theirs made, nor one 3 m away (84)");
        check(g_copyMuted == 1 && g_collides == 1, "the copy bumping into something here is muted: the real sound comes from them (84)");
        check(friendsCasings == 3 && g_casingVel.size() == 3 && fabsf(g_casingVel[0].y - 2) < 0.6f, "3 casings thrown out the same way");
        check(selfMuted, "our copy of their gun never fires or sounds by itself");
        check(joined && wellLocked, "taking the loaded gun: the magazine is really in it, seated");
        check(myMagRounds == 7, "...with its rounds");
    }
    JellyGloves(check);
    printf(failures ? "SOME FAILED\n" : "ALL OK\n");
    _exit(failures ? 1 : 0);
}
