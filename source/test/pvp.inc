// Part of "units" (ONLY=pvp): players hurting each other (src/pvp.inc, 17; checks 2500 to 2545, 2547 to 2549)
#pragma pack(push, 1)
struct PvfEvent { uint64_t who; Vec3 vel, shell, after; float m, mShell, mAfter; Vec3 point, normal; uint32_t face; float dist, uv[2]; int32_t col; uint8_t type; char pad[7]; float depth; };
struct PvfSum { PvArr hits; Vec3 at, normal, vel; float mass, energy, set[3]; };
#pragma pack(pop)
enum { PVO_BOX = 0x30, PVO_WHO = 0x50, PVO_HOW = 0x58, PVO_RESET = 0x78, PVO_MASK = 0x20, PVO_COL = 0x20 };  // behind PWO_...: one player for both
static struct { std::vector<PvfSum> shots; std::vector<PvfEvent> events; std::vector<std::vector<char>> blows; FObj *shotOn = nullptr, *blowOn = nullptr; int passed = 0, sfx = 0, buzz = 0; float bite = 0; FObj *me = nullptr, *mgr = nullptr; Vec3 near = {}; bool noStrip = false; } g_pvf;
static FClass kHitboxC{"PlayerHitbox"}, kMeleeC{"MeleeWeapon"};
static decltype(il2cpp_runtime_invoke) g_pvWas = nullptr;
static Il2CppObject* PvInvoke(const MethodInfo* m, void* self, void** a, Il2CppObject** exc) {
    *exc = nullptr;
    if (m == H.mInstantiate) {  // a copy, with everything on it
        FObj *o = (FObj*)a[0], *n = New(&kGO, "copy"); n->pos = o->pos, n->rot = o->rot, n->active = o->active;
        for (FObj* c : o->comps) { FObj* k = New(c->k); memcpy(k->f, c->f, sizeof(k->f)); k->go = n; n->comps.push_back(k); }
        return (Il2CppObject*)n;
    }
    if (m == PV.mSource) { FObj* b = New(&kObj); memcpy((char*)b + 0x10, &((PvfEvent*)((PvfSum*)self)->hits.p)->who, 8); return (Il2CppObject*)b; }
    if (m == PV.mSum) {  // the game's sums
        PvfSum& s = *(PvfSum*)self; s.hits = *(PvArr*)a[0]; const PvfEvent* e = (PvfEvent*)s.hits.p;
        for (int i = 0; i < s.hits.n; i++) s.at = VAdd(s.at, e[i].point, 1.f / s.hits.n), s.normal = VAdd(s.normal, e[i].normal, 1.f / s.hits.n), s.vel = VAdd(s.vel, e[i].vel, 1.f / s.hits.n), s.mass += e[i].m;
        s.energy = s.mass * Len2(s.vel) / 2; s.set[0] = 1.5f, s.set[1] = 0.25f, s.set[2] = 7; return nullptr;
    }
    auto hurt = [&]() { float& h = FLD(g_pvf.me, PWO_HP, float); h -= g_pvf.bite; if (h <= 0) FLD(g_pvf.me, PWO_DEAD, bool) = true; };
    if (m == PV.mOnHit) { g_pvf.shots.push_back(*(PvfSum*)a[0]); const PvArr h = g_pvf.shots.back().hits; g_pvf.events.assign((PvfEvent*)h.p, (PvfEvent*)h.p + h.n); g_pvf.shotOn = (FObj*)self; hurt(); return nullptr; }
    if (m == PV.mMelee) { g_pvf.blows.push_back(std::vector<char>((char*)a[0], (char*)a[0] + 0x140)); g_pvf.blowOn = (FObj*)self; hurt(); return nullptr; }
    if (m == PV.mSfx) { g_pvf.sfx++; return nullptr; }
    if (m == PV.mBuzz) { g_pvf.buzz++; return nullptr; }
    return g_pvWas(m, self, a, exc);
}
static void PvpTest(const std::function<void(bool, const char*)>& check) {
    struct NoGun { Il2CppObject* was = NA.firearmType; NoGun() { NA.firearmType = nullptr; } ~NoGun() { NA.firearmType = was; } } noGun;  // every made-up item here has a firearm on it
    check(!PvpOff(), "2541: PvP is built in (PVP_OFF: none of it)"); if (PvpOff()) return;
    const bool fxWas = FX.soundOk; FX.soundOk = false; const auto pvWas = PV; auto pwWas = PW; auto wdWas = WD; auto rWas = R; auto dogWas = g_dog; auto cfgWas = g_cfg.mode; auto playerWas = g_netPlayer; auto headWas = U.mPlayerHead; auto outWas = M.out; auto hWas = H; auto netWas = g_net; auto idWas = U.colliderType;
    const uint32_t peerWas = E.peerSession, inWas = M.inSession, levelWas = g_netLevel; const bool haveWas = g_haveRemote, hitWas = g_hitLayerOk; const double recvWas = g_lastRecv; auto hereWas = g_here; auto remoteWas = g_remote; auto deathWas = g_myDeath; auto distWas = orig_Distribute; auto getWas = il2cpp_field_static_get_value;
    g_pvWas = il2cpp_runtime_invoke; il2cpp_runtime_invoke = PvInvoke;
    static FObj *me = New(&kObj, "Player"), *head = New(&kTr), *mgr = New(&kObj, "Ballistics"), *dog = New(&kGO); static FObj *bone[4], *hands[2], *own[4], *cols[4]; static FClass kCap{"CapsuleCollider"};
    g_pvf.me = me, g_pvf.mgr = mgr;
    PW = decltype(PW)(); PW.tried = true, PW.ok = true, PW.offHealth = PWO_HP, PW.offMax = PWO_MAX, PW.amount = 0, PW.source = 4, PW.collider = 0x110, PW.position = 0x118, PW.normal = 0x124, PW.direction = 0x130;
    WD.tried = WD.ok = true, WD.mFwd = MI(PwfFwd), WD.mInv = MI(PwfInv); R.tried = true, R.offDead = PWO_DEAD;
    U.mPlayerHead = MI(+[](Il2CppObject*, const MethodInfo*) { return (Il2CppObject*)head; }); U.colliderType = (Il2CppObject*)&kCap;
    H.mInstantiate = MI(2601); H.mSetLayer = MI(+[](Il2CppObject* o, int l, const MethodInfo*) { ((FObj*)o)->ammo = l; });
    H.mDestroyImmediate = MI(+[](Il2CppObject* o, const MethodInfo*) { FObj* x = (FObj*)o; if (x->k == &kHitboxC && g_pvf.noStrip) return; if (x->k == &kGO) for (FObj* c : x->comps) c->cached = nullptr; x->cached = nullptr; });
    static float height = 1.2f;
    PV = std::remove_reference<decltype(PV)>::type(); PV.tried = PV.ok = PV.blows = true; PAR.tried = true; g_hitLayerOk = true;
    for (int i = 0; i < 4; i++) PV.box[i] = PVO_BOX + 8 * i;
    PV.col = PVO_COL, PV.entity = PVO_WHO, PV.handling = PVO_HOW, PV.resetting = PVO_RESET, PV.mask = PVO_MASK;
    PV.eSize = sizeof(PvfEvent); PV.eInst = offsetof(PvfEvent, who), PV.eVel = offsetof(PvfEvent, vel), PV.eShell = offsetof(PvfEvent, shell), PV.eAfter = offsetof(PvfEvent, after), PV.eMass = offsetof(PvfEvent, m), PV.eMassShell = offsetof(PvfEvent, mShell), PV.eMassAfter = offsetof(PvfEvent, mAfter);
    PV.ePoint = offsetof(PvfEvent, point), PV.eNormal = offsetof(PvfEvent, normal), PV.eDist = offsetof(PvfEvent, dist), PV.eCol = offsetof(PvfEvent, col), PV.eType = offsetof(PvfEvent, type);
    PV.hsAt = offsetof(PvfSum, at), PV.hsNormal = offsetof(PvfSum, normal), PV.hsVel = offsetof(PvfSum, vel), PV.hsMass = offsetof(PvfSum, mass), PV.hsEnergy = offsetof(PvfSum, energy), PV.hsSet = offsetof(PvfSum, set), PV.hsSize = sizeof(PvfSum);
    PV.boxType = (Il2CppObject*)&kHitboxC, PV.meleeType = (Il2CppObject*)&kMeleeC, PV.ballistics = (FieldInfo*)mgr;
    PV.mSource = MI(2602), PV.mSum = MI(2603), PV.mOnHit = MI(2604), PV.mMelee = MI(2605), PV.mSfx = MI(2606), PV.mBuzz = MI(2607);
    PV.mId = MI(+[](Il2CppObject* o, const MethodInfo*) { static std::map<void*, int32_t> ids; int32_t& i = ids[o]; if (!i) i = 7000 + (int32_t)ids.size(); return i; });
    PV.mRadius = MI(+[](Il2CppObject* o, float v, const MethodInfo*) { FLD((FObj*)o, 0x30, float) = v; }); PV.mHeight = MI(+[](Il2CppObject* o, float v, const MethodInfo*) { FLD((FObj*)o, 0x34, float) = v; });
    PV.mCenter = MI(+[](Il2CppObject*, Vec3, const MethodInfo*) {}); PV.mGetHeight = MI(+[](Il2CppObject*, const MethodInfo*) { return height; });
    PV.mClosest = MI(+[](Il2CppObject* c, Vec3 p, const MethodInfo*) {  // a blade: a line 0.8 m long, straight up from what holds it
        FObj* g = ((FObj*)c)->go; const float y = fmaxf(g->pos.y, fminf(g->pos.y + 0.8f, p.y)), a = 0.02f; return Vec3{fmaxf(g->pos.x - a, fminf(g->pos.x + a, p.x)), y, fmaxf(g->pos.z - a, fminf(g->pos.z + a, p.z))}; });  // 4 cm thick
    PV.weaponHold = 0x20, PV.blades = 0x28, PV.blunts = 0x30, PV.bladeCols = PV.bluntCols = 0x20, PV.holdDef = 0x20, PV.defDamage = 0x20;
    il2cpp_field_static_get_value = [](FieldInfo* f, void* v) { if (f == (FieldInfo*)g_pvf.mgr) *(FObj**)v = g_pvf.mgr; };
    orig_Distribute = [](PvArr, const MethodInfo*) { g_pvf.passed++; };
    // me, at 100,0,50, looking along +x (a quarter turn); the friend drawn at 200,0,80, looking along +z
    const uint64_t mine = 0x77, other = 0x88; const Quat right = {0, 0.7071068f, 0, 0.7071068f};
    for (int i = 0; i < 4; i++) {
        own[i] = New(&kGO, "hitbox"), cols[i] = New(&kCap), cols[i]->go = own[i]; FObj* hb = New(&kHitboxC); hb->go = own[i]; FLD(hb, PVO_COL, FObj*) = cols[i]; own[i]->comps = {cols[i], hb}; own[i]->active = true;
        FLD(me, PVO_BOX + 8 * i, FObj*) = hb; own[i]->rot = right;
        bone[i] = New(&kTr), bone[i]->pos = {200, 0.3f + 0.4f * i, 80}; g_dog.skelBones[i] = (Il2CppObject*)bone[i];
    }
    g_dog = Hotdog(); for (int i = 0; i < 4; i++) g_dog.skelBones[i] = (Il2CppObject*)bone[i];
    for (int h = 0; h < 2; h++) hands[h] = New(&kTr), hands[h]->pos = {200.4f - 0.8f * h, 1, 80.3f};
    g_dog.left = (Il2CppObject*)hands[0], g_dog.right = (Il2CppObject*)hands[1], g_dog.go = (Il2CppObject*)dog, g_dog.visible = true, g_dog.halfUp = 0.2f, g_dog.firstY = 0.3f, g_dog.scale = 1;
    own[0]->pos = {100, 0, 50}, own[1]->pos = {100, 1.5f, 50}, own[2]->pos = {100.3f, 1, 50.4f}, own[3]->pos = {100.3f, 1, 49.6f}; head->pos = {100, 1.5f, 50}, head->rot = right; me->pos = {99.8f, 0, 50.1f};
    FLD(me, PVO_WHO, uint64_t) = mine; FLD(me, PWO_HP, float) = FLD(me, PWO_MAX, float) = 100; FLD(mgr, PVO_MASK, uint32_t) = 1u | 1u << 3 | 1u << 11 | 1u << 19;
    g_cfg.mode = Config::HOST; g_netPlayer = (Il2CppObject*)me; g_netLevel = 7; g_haveRemote = true; E.peerSession = 5; M.inSession = 5; g_here = Place(); g_remote.head = {200, 1.5f, 80, 0, 0, 0, 1}; g_burst.at = 0; g_dogGrinds = false; g_net.clear(); g_net.reserve(8); M.out.clear();
    std::vector<std::string> sent;
    auto net = [&]() { sent.clear(); std::string whole; for (auto& f : M.out) { if (f.flags & 1) whole.clear(); whole += f.data; if ((f.flags & 2) && !whole.empty() && (uint8_t)whole[0] == kNmPvp) sent.push_back(whole); } M.out.clear(); };  // long ones go in pieces
    double t = NowSec(); auto frame = [&](int n = 1) { for (int i = 0; i < n; i++) t += 0.011, g_lastRecv = NowSec(), PvpFrame(t); };
    auto give = [&]() { net(); for (auto& s : sent) OnPvpMsg(s); };
    auto say = [&](std::initializer_list<int> b) { Wr w; for (int x : b) w.u8((uint8_t)x); OnPvpMsg(w.s); };
    auto shapes = [&]() { int n = 0; for (auto& s : PF.shape) n += UAlive(s) && ((FObj*)(Il2CppObject*)s)->active; return n; };
    auto near = [](Vec3 a, Vec3 b, float d) { return Len2(Minus(a, b)) < d * d; };
    const uint32_t bit = 1u << kHitLayer | 1u << kFleshLayer;
    { int c = 0, n = 0; for (int i = 0; i < 9; i++) n += LogMore(c, 3); int old = 7000 << 16 | 3; const bool again = LogMore(old, 3), still = LogMore(old, 3) && LogMore(old, 3) && !LogMore(old, 3); check(n == 3 && again && still, "2763: a line that may be written three times is, and three times again later (LOGMORE_OFF)"); }
    // ==== the switch ====
    PV.touch = false;
    frame(3); net();
    check(PvpThere() && !PvpOn() && sent.size() == 1 && sent[0].size() == 3 && !sent[0][2] && !shapes() && !(FLD(mgr, PVO_MASK, uint32_t) & bit), "2500: off at first, told once, and nobody can be hit");
    PvpSet(true); frame(2); net();
    check(!PvpOn() && sent.size() == 1 && sent[0][2] == 1 && !shapes() && PvpWords("Mia") == "PvP: on. Mia hasn't yet", "2501: only you switched it on: still nothing, and the button says who's missing");
    PvpSet(false); say({78, 0, 1}); frame(2); const bool wants = PvpWords("Mia") == "PvP: off. Mia wants to" && !PvpOn(); PvpSet(true); frame(2); net();
    check(wants && PvpOn() && PvpWords("Mia") == "PvP: on for everybody", "2502: both: on");
    bool right_ = shapes() == 6 && FLD(mgr, PVO_MASK, uint32_t) == (1u | 1u << 3 | 1u << 11 | 1u << 19 | bit); int boxes = 0;
    for (auto& s : PF.shape) { FObj* o = (FObj*)(Il2CppObject*)s; if (!o) continue; right_ &= o->ammo == kHitLayer; boxes += UAlive(GetComponent((Il2CppObject*)o, PV.boxType)); }
    check(right_ && !boxes, "2503: the friend's body, head and hands can be hit: copies of your own hit boxes, without what would hurt YOU");
    auto at = [&](int i) { return ((FObj*)(Il2CppObject*)PF.shape[i])->pos; };
    bone[2]->pos.x = 200.5f; hands[1]->pos.y = 1.4f; frame();
    check(at(2).x == 200.5f && at(kPvHead).y == 1.5f && at(kPvRight).y == 1.4f && at(kPvLeft).x == 200.4f, "2504: ...and go along with the drawn body"); bone[2]->pos.x = 200; hands[1]->pos.y = 1; frame();
    // ==== a bullet ====
    auto id = [&](int part) { return PF.ids[part]; };
    auto shot = [&](uint64_t who, int32_t col, Vec3 p, Vec3 v, uint8_t type = 3) { PvfEvent e = {}; e.who = who, e.vel = v, e.shell = VAdd({0, 0, 0}, v, 0.9f), e.after = VAdd({0, 0, 0}, v, 0.4f), e.m = e.mShell = 0.008f, e.mAfter = 0.007f, e.point = p, e.normal = {0, 0, -1}, e.col = col, e.type = type, e.dist = 9; return e; };
    auto fire = [&](std::vector<PvfEvent> e) { PvArr one[2] = {{(char*)e.data(), (int32_t)e.size(), 2}, {nullptr, 0, 0}}; hk_Distribute({(char*)one, 2, 2}, nullptr); give(); };
    g_pvf.bite = 0; fire({shot(mine, id(kPvHead), {200.05f, 1.55f, 79.9f}, {0, 0, 400})});
    check(g_pvf.passed == 1 && g_pvf.shots.size() == 1 && g_pvf.shotOn == FLD(me, PVO_BOX + 8, FObj*), "2505: your bullet in the friend's head: their game gives it to their own head, once; the game's own hits go on as ever");
    // they look along +z here, along +x in their own game: 0.05 to the right of the face and 0.1 before it
    const PvfSum& s = g_pvf.shots.back(); const PvfEvent& e0 = g_pvf.events[0];
    check(near(s.at, {99.9f, 1.55f, 49.95f}, 0.01f) && near(e0.point, s.at, 0.001f) && e0.col == PvId((Il2CppObject*)cols[1]), "2506: ...in the same place on it, turned as they face there");
    check(near(s.vel, {0, 0, 400}, 0.1f) && fabsf(s.mass - 0.008f) < 1e-5f && fabsf(s.energy - 640) < 1 && fabsf(s.set[0] - 1.5f * PvpShotTimes(640)) < 1e-3f && s.set[1] == 0.25f && s.set[2] == 7 && e0.who == 0 && e0.type == 3 && near(e0.after, {0, 0, 160}, 0.1f) && e0.mAfter == 0.007f, "2507: ...with the bullet's own speed, weight, energy and kind");
    g_pvf.shots.clear(); std::vector<PvfEvent> pellets; for (int i = 0; i < 9; i++) pellets.push_back(shot(mine, id(i % 3), {200, 0.3f + 0.4f * (i % 3), 79.85f}, {0, 0, 300}));
    fire(pellets); check(g_pvf.shots.size() == 1 && g_pvf.events.size() == 9 && g_pvf.shotOn == FLD(me, PVO_BOX, FObj*) && fabsf(g_pvf.shots[0].mass - 0.072f) < 1e-4f, "2508: nine pellets over the body: one hit of nine, as the game does it");
    g_pvf.shots.clear(); fire({shot(mine, id(0), {200, 0.3f, 79.85f}, {0, 0, 300})}); const float low = g_pvf.shots.empty() ? -1 : g_pvf.shots[0].at.y; g_pvf.shots.clear(); height = 0.6f; fire({shot(mine, id(2), {200, 1.2f, 79.85f}, {0, 0, 300})}); const float high = g_pvf.shots.empty() ? -1 : g_pvf.shots[0].at.y; height = 1.2f;
    check(low > 0.1f && low < 0.3f && high > 0.5f && high <= 0.6f, "2509: low on the drawn body is low on theirs, high is high, also when they crouch");
    g_pvf.shots.clear(); fire({shot(other, id(1), {200, 0.7f, 79.85f}, {0, 0, 300}), shot(0, id(1), {200, 0.7f, 79.85f}, {0, 0, 300}), shot(mine, 4242, {1, 1, 1}, {0, 0, 300})});
    check(g_pvf.shots.empty() && g_pvf.passed == 5, "2510: a Sosig's bullet, the friend's own as you see it, yours in a wall: nobody is hurt by those");
    fire({shot(mine, id(kPvLeft), {200.4f, 1, 80.2f}, {0, 0, 300}), shot(mine, id(kPvHead), {200, 1.5f, 79.9f}, {0, 0, 300})});
    check(g_pvf.shots.size() == 2, "2511: hand and head in the same moment: each its own hit"); g_pvf.shots.clear();
    pellets.assign(80, shot(mine, id(1), {200, 0.7f, 79.85f}, {0, 0, 300})); fire(pellets); check(g_pvf.shots.size() == 1 && g_pvf.events.size() == 32 && sent.size() == 1 && sent[0].size() < 2100, "2512: eighty fragments at once: as many as fit, and nothing breaks"); g_pvf.shots.clear();
    // ==== a blade ====
    FObj* st = MakeItem("Item_Sword", {200, 0.3f, 79}, 0); { FObj *mw = New(&kMeleeC), *bl = New(&kObj), *bn = New(&kObj), *hold = New(&kObj), *def = New(&kObj), *c1 = New(&kObj), *c2 = New(&kObj); mw->go = c1->go = c2->go = st->go; st->go->comps.push_back(mw); FLD(def, 0x20, float) = 40; FLD(hold, 0x20, FObj*) = def; FLD(mw, 0x20, FObj*) = hold;
        FLD(bl, 0x20, void*) = MkArray({c1}); FLD(bn, 0x20, void*) = MkArray({}); FLD(mw, 0x28, char*) = MkList({bl}); FLD(mw, 0x30, char*) = MkList({bn}); }
    g_net.push_back({}); NetItem& it = g_net.back(); it.id = 0x501, it.key = (Il2CppObject*)VrbOf(st), it.mine = true, it.heldLocal = true, it.heldHand = 1;
    auto swing = [&](Vec3 from, Vec3 v, int n) { st->go->pos = from; for (int i = 0; i < n; i++) frame(), give(), st->go->pos = VAdd(st->go->pos, v, 0.011f); };
    g_pvf.blows.clear(); swing({200.05f, 0.3f, 79.3f}, {0, 0, 6}, 25);  // through the body and out again
    check(g_pvf.blows.size() == 1 && g_pvf.sfx == 1 && g_pvf.buzz == 1 && g_pvf.blowOn && g_pvf.blowOn != FLD(me, PVO_BOX + 16, FObj*), "2513: a sword swung through the friend: one blow, heard and felt by you");
    if (!g_pvf.blows.empty()) {
        const char* b = g_pvf.blows[0].data(); float amount; Vec3 n, d, p; uint64_t who; void* col; memcpy(&amount, b, 4), memcpy(&who, b + 4, 8), memcpy(&col, b + 0x110, 8), memcpy(&p, b + 0x118, 12), memcpy(&n, b + 0x124, 12), memcpy(&d, b + 0x130, 12);
        check(amount > 38 * PvpLess(0.6f) && amount < 52 * PvpLess(0.6f) && !who && col && near(d, {0, 0, 6}, 0.6f) && near(n, {0, 0, -6}, 0.6f) && fabsf(p.x - 100) < 0.3f && fabsf(p.z - 50) < 0.3f, "2514: ...worth the weapon's own number and how fast it was, on their body, the way it went");
    } else check(false, "2514: ...worth the weapon's own number");
    g_pvf.blows.clear(); swing({200.05f, 0.3f, 79.6f}, {0, 0, 0.5f}, 60); check(g_pvf.blows.empty(), "2515: laid against them slowly: no blow");
    swing({205, 0.3f, 79.3f}, {0, 0, 6}, 25); check(g_pvf.blows.empty(), "2516: swung past them: none");
    st->go->pos = {200.05f, 0.3f, 79}; for (int i = 0; i < 30; i++) { for (auto* b : bone) b->pos.z -= 0.011f * 3; frame(); give(); } check(g_pvf.blows.size() == 1, "2517: they run into your blade: that counts as well"); for (auto* b : bone) b->pos.z = 80; g_pvf.blows.clear(); swing({205, 0, 79}, {0, 0, 0}, 40);
    // ==== 3750-3757: what they wear (pvparmor.inc; PVPARMOR_OFF) ====
    {   static decltype(il2cpp_runtime_invoke) inv; inv = il2cpp_runtime_invoke; const auto parWas = PAR; static int byPlace; static Vec3 hitOn; byPlace = 0; static int cuts; static Vec3 push; cuts = 0; auto origWas = orig_TryCut;
        PAR.tried = PAR.hits = PAR.sums = true; PAR.worn = 0x1b0, PAR.need = 0x20, PAR.less = 0x24, PAR.pass = 0x28, PAR.items = 0x20, PAR.count = 0x28; PAR.mSub = MI(3750), PAR.mBlow = MI(3751), PAR.mCalc = MI(3752);
        il2cpp_runtime_invoke = [](const MethodInfo* m, void* self, void** a, Il2CppObject** exc) -> Il2CppObject* {
            static struct { void* k; void* mon; float v; } box = {};
            if (m == PAR.mSub) { *exc = nullptr; hitOn = *(Vec3*)a[0]; return (Il2CppObject*)self; }
            if (m == PAR.mBlow) { byPlace++; return inv(PV.mMelee, a[0], &a[1], exc); }
            if (m == PAR.mCalc) { *exc = nullptr; const PvfSum& s = *(PvfSum*)a[0]; box.v = 40 * s.hits.n * s.set[0]; return (Il2CppObject*)&box; }  // a bullet: 60
            return inv(m, self, a, exc); };
        FObj *dict = New(&kObj), *def = New(&kObj); char* rows = (char*)MkArray(std::vector<FObj*>(24)); FLD(me, 0x1b0, FObj*) = dict; FLD(dict, 0x20, void*) = rows;
        auto wear = [&](std::initializer_list<int> where, float need, float less, float pass) { int n = 0; memset(rows + 0x20, 0, 8 * 24); FLD(def, 0x20, float) = need, FLD(def, 0x24, float) = less, FLD(def, 0x28, float) = pass;
            for (int k : where) { int32_t* e = (int32_t*)(rows + 0x20 + 24 * n++); e[0] = k, e[1] = -1, e[2] = k; memcpy(e + 4, &def, 8); } FLD(dict, 0x28, int32_t) = n; PAR.at = -1e9; frame(); give(); };
        auto shoot = [&]() { g_pvf.shots.clear(); fire({shot(mine, id(1), {200, 0.7f, 79.85f}, {0, 0, 400})}); return g_pvf.shots.size() == 1; };  // from behind: the back
        net(); wear({1, 2}, 40, 10, 0.3f); const bool told = PF.armor[0].need == 40 && PF.armor[1].less == 10 && PF.armor[1].pass == 0.3f && !PF.armor[2].need && !PF.armor[4].need; frame(60); net();
        check(told && sent.empty(), "3750: what you wear is told, by place, once");
        const float times = PvpShotTimes(640); const bool in1 = shoot() && !PAR.stopped; wear({1, 2}, 80, 20, 0.2f); const bool out = shoot() && PAR.stopped; const float pen = g_pvf.shots.empty() ? 0 : g_pvf.shots[0].set[2]; wear({1}, 80, 20, 0.2f); const bool in2 = shoot() && !PAR.stopped;
        check(in1 && out && in2, "3751: a pistol's bullet: through a soft vest, stopped by a rifle plate, and a plate in front doesn't help from behind");
        check(times != 1 && fabsf(pen - (7 + 60 - 60 * times)) < 0.01f, "3752: ...and what we add to a bullet's damage gets nothing through armour that wouldn't get through in the game");
        auto cut = [&]() { int blades = 0; g_pvf.blows.clear(); st->go->pos = {200.05f, 0.3f, 79.3f}; for (int i = 0; i < 25; i++) { frame(); net(); for (auto& s : sent) { blades += s.size() > 3 && s[1] == 2 && s[3]; OnPvpMsg(s); } st->go->pos.z += 0.066f; } for (int i = 0; i < 40; i++) st->go->pos = {205, 0.3f, 79}, frame(), give(); return blades; };
        wear({1, 2}, 80, 20, 0.2f); const bool hard = !cut(); wear({1, 2}, 40, 10, 0.3f); const int soft = cut(); wear({}, 0, 0, 1); const bool bare = cut() == 1; printf("  (a sword at 6 m/s: hard armour stops it %d, soft: cuts %d, nothing worn: cuts %d)\n", hard, soft, bare);
        wear({2}, 80, 20, 0.2f); const bool back = !cut(); check(hard && back && bare, "3753: a sword doesn't cut into a plate; without one it does");
        // the game's own cut: hard never, soft with more of a push
        orig_TryCut = [](Il2CppObject*, Il2CppObject*, Vec3, Vec3, Vec3 f, Vec3, const MethodInfo*) { cuts++, push = f; }; FObj* theirs = nullptr; for (FObj* c : ((FObj*)(Il2CppObject*)PF.shape[1])->comps) if (PvId((Il2CppObject*)c) == PF.ids[1]) theirs = c;
        st->go->rot = {0, 0, 0, 1}; auto game = [&]() { cuts = 0; const bool r = PF.real; PF.real = true; hk_TryCut((Il2CppObject*)st->go->comps.back(), (Il2CppObject*)theirs, {200, 0.7f, 79.85f}, {0, 0, -1}, {3, 0, 3}, {0, 0, 3}, nullptr); PF.real = r; return cuts; };
        const int c0 = game(); wear({2}, 40, 10, 0.3f); const int c1 = game(); const Vec3 p1 = push; wear({}, 0, 0, 1); const int c2 = game(); const Vec3 p2 = push;
        printf("  (the game's own cut: %d, %d with %.2f %.2f %.2f, %d with %.2f %.2f %.2f, on %d, real %d)\n", c0, c1, p1.x, p1.y, p1.z, c2, p2.x, p2.y, p2.z, PF.on, PF.real);
        check(theirs && !c0 && c1 == 1 && near(p1, {1, 0, 2}, 0.01f) && c2 == 1 && near(p2, {3, 0, 3}, 0.01f), "3754: the game's own cut: not into hard armour, into soft with 1.5 times the push for a point and 3 times for an edge");
        // a blow's place: a face shield
        auto face = [&](float z, float amount) { byPlace = 0; g_pvf.blows.clear(); Wr w; w.u8(78), w.u8(2), w.u8(kPvHead), w.u8(0); PvV(w, {0, -0.03f, z}), PvV(w, {0, 0, z > 0 ? -5.f : 5.f}); w.f(amount); OnPvpMsg(w.s); return byPlace == 1 && g_pvf.blows.size() == 1; };
        wear({12}, 40, 15, 0.25f); for (auto& a : g_pvAll) a.at = -1e9; const bool f1 = face(0.1f, 30) && PAR.stopped && hitOn.z > 0 && hitOn.y < 0; for (auto& a : g_pvAll) a.at = -1e9; const bool f2 = face(0.1f, 60) && !PAR.stopped; for (auto& a : g_pvAll) a.at = -1e9; const bool f3 = face(-0.1f, 30) && !PAR.stopped && hitOn.z < 0;
        check(f1 && f2 && f3, "3755: a blow at the face meets the face shield, one from behind doesn't, and a hard one gets through; the game is told the place on the head");
        Wr bad; bad.u8(78), bad.u8(4); for (int i = 0; i < 15; i++) bad.f(i == 4 ? NAN : 1); const auto keep = PF.armor[4].need; OnPvpMsg(bad.s); bad.s.resize(20); OnPvpMsg(bad.s); check(keep == 40 && PF.armor[4].need == 40 && !PF.armor[0].need, "3756: armour that can't be, or a piece of it: not taken");
        wear({}, 0, 0, 1); orig_TryCut = origWas; il2cpp_runtime_invoke = inv; PAR = parWas; FLD(me, 0x1b0, FObj*) = nullptr; for (auto& a : g_pvAll) a.id = 0, a.at = -1e9; for (auto& a : PF.armor) a = PvArmor(); PF.armorFrom = 0; g_pvf.blows.clear(); g_pvf.shots.clear(); g_pvf.sfx = g_pvf.buzz = 0; net(); }
    // ==== 3453-3455: anything solid in your hand, by its weight (PVPBLUNT_OFF) ====
    {   auto mmWas = MM; auto hfWas = HF; const auto netB = g_net; auto pfW = PF.weapons; MM.mTrigger = MI(+[](Il2CppObject*, const MethodInfo*) { return false; }); static float kg; kg = 3; HF.mMass = MI(+[](Il2CppObject*, const MethodInfo*) { return kg; });
        static decltype(il2cpp_runtime_invoke) inv; inv = il2cpp_runtime_invoke; static const MethodInfo* trig; trig = MM.mTrigger;
        il2cpp_runtime_invoke = [](const MethodInfo* m, void* self, void** a, Il2CppObject** exc) -> Il2CppObject* { static struct { void* k; void* mon; bool v; } box = {}; if (m == trig) return *exc = nullptr, box.v = false, (Il2CppObject*)&box; return inv(m, self, a, exc); };
        FObj *gun = MakeItem("Item_Gun", {200, 0.3f, 79}, 0), *stock = New(&kCap); stock->go = gun->go; gun->go->comps.push_back(stock); const uint32_t swordId = g_net[0].id; FObj* sword = (FObj*)g_net[0].key; g_net[0].id = 7703; g_net[0].key = (Il2CppObject*)VrbOf(gun); auto heldB = g_held[0], heldB1 = g_held[1]; for (auto& h : g_held) if (h.vrb == (Il2CppObject*)sword) h.vrb = g_net[0].key;
        auto blow = [&](float speed) { g_pvf.blows.clear(); gun->go->pos = {200.05f, 0.3f, 79.3f}; for (int i = 0; i < 25; i++) frame(), give(), gun->go->pos = VAdd(gun->go->pos, {0, 0, speed}, 0.011f); float a = 0; if (!g_pvf.blows.empty()) memcpy(&a, g_pvf.blows[0].data(), 4); const size_t many = g_pvf.blows.size(); gun->go->pos = {205, 0.3f, 79}; for (int i = 0; i < 40; i++) frame(), give(); g_pvf.blows.clear(); return many == 1 ? a : many ? -1.f : 0.f; };
        const float hard = blow(8), tap = blow(3), slow = blow(1); printf("  (a rifle's stock of 3 kg: %.0f at 8 m/s, %.0f at 3, %.0f at 1; a sledge of 4 kg at 12 m/s %.0f, a pistol of 1 kg at 6 %.0f)\n", hard, tap, slow, PvpBluntAmount(4, 1, 12), PvpBluntAmount(1, 1, 6));
        check(hard > 5 && hard < 14 && !tap && !slow, "3453: the stock of a gun swung at a friend is a blow, once; a light swipe with it is none (PVPFAIR_OFF)");
        check(PvpBluntAmount(4, 2, 12) > 35 && PvpBluntAmount(4, 2, 12) < 55 && PvpBluntAmount(1, 1, 6) < 5 && PvpBluntAmount(3, 1, 15) < 40, "3454: ...by its weight: a sledge fells them in three, a pistol is a knock, a rifle swung as hard as an arm can a third of them");
        {   // 3800-3805: PVPSWING_OFF
            const Vec3 meWas = g_myHeadPos, eyes = head->pos; auto on = [&](Vec3 from, Vec3 v, float spin, float walk, float them, int n) { PF.weapons.clear(); g_pvf.blows.clear(); float yaw = 0; gun->go->rot = {0, 0, 0, 1}; gun->go->pos = {205, 0.3f, 79}; for (int i = 0; i < 40; i++) frame(), give(); gun->go->pos = from;
                for (int i = 0; i < n; i++) { frame(), give(); gun->go->pos = VAdd(gun->go->pos, {v.x, v.y, v.z + walk}, 0.011f), head->pos.z += walk * 0.011f; if (i % 3 == 2) g_myHeadPos.z += walk * 0.033f; yaw += spin * 0.011f; if (spin) gun->go->rot = {0, sinf(yaw / 2), 0, cosf(yaw / 2)}; for (auto* b : bone) b->pos.z -= them * 0.011f; }
                float a = 0; if (!g_pvf.blows.empty()) memcpy(&a, g_pvf.blows[0].data(), 4); for (auto* b : bone) b->pos.z = 80; gun->go->pos = {205, 0.3f, 79}, gun->go->rot = {0, 0, 0, 1}; g_myHeadPos = meWas; head->pos = eyes; for (int i = 0; i < 40; i++) frame(), give(); g_pvf.blows.clear(); return a; };  // what's told of your head changes in every third picture only, as in the game
            const float walked = on({200.05f, 0.3f, 78.9f}, {0, 0, 0.5f}, 0, 4, 0, 40), both = on({200.05f, 0.3f, 78.9f}, {0, 0, 0}, 0, 3.5f, 3.5f, 30), hit = on({200.05f, 0.3f, 79.2f}, {0, 0, 8}, 0, 0, 0, 25), walkhit = on({200.05f, 0.3f, 79.2f}, {0, 0, 8}, 0, 2, 0, 25);
            printf("  (a gun walked into them %.1f, both walking %.1f, swung at 8 m/s %.1f, swung walking %.1f)\n", walked, both, hit, walkhit);
            check(!walked && !both, "3800: walking into a friend with a gun in your hand, or both of you into each other, doesn't hurt");
            check(hit > 3 && hit < 14 && fabsf(walkhit - hit) < 1.5f, "3801: a real swing does, as much while you walk as when you stand");
            PvWeapon w; w.head = g_myHeadPos; w.pasts = 10; for (int i = 0; i < 10; i++) { const float y = -20 * 0.011f * (i + 1); w.past[i].is = {200, 1, 80, 0, sinf(y / 2), 0, cosf(y / 2)}, w.past[i].dt = 0.011f, w.past[i].head = g_myHeadPos; }
            const Pose now_ = {200, 1, 80, 0, 0, 0, 1}; const float front = PvpSwing(w, now_, {200, 1, 81.2f}, {200, 1, 80}, kPvFarEnd), sledge = PvpSwing(w, now_, {200, 1, 81.2f}, {200, 1, 80}, 1);
            check(front > 5 && front < 7 && sledge > 22 && PvpThingAmount(1.5f, front) * 0.7f < 1.5f, "3802: the front of a rifle flicked from the wrist, 24 m/s at its tip: next to nothing; a sledge's head counts whole");
            check(PvpThingAmount(1.5f, 10) * 0.7f > 5 && PvpThingAmount(0.4f, 6) * 0.7f < 1 && PvpThingAmount(1.5f, 40) < 30, "3803: a stock rammed at them hurts, a magazine that knocks against them doesn't, and there's an end to it");
            check(PvpEdgeTimes(1) < 0.15f && PvpEdgeTimes(3.2f) == 1 && PvpEdgeTimes(2) > 0.5f, "3804: a blade that was only walked into them hardly hurts, a stab counts whole");
            auto cut = [&](float arm, float walk) {  // a blade that's in them goes on sideways: by your arm, or because you walk
                PvWeapon c = {}; c.id = 1, c.hand = -1, c.in = c.edge = true, c.own = 18, c.part = 0, c.way = {0, 0, 1}, c.hitAt = -10, c.drawn = 0.2f, c.pasts = 10, c.head = {200, 1.7f, 79}; const Vec3 b[4] = {{200, 0.3f, 80}, {200, 0.6f, 80}, {200, 0.9f, 80}, {200, 1.2f, 80}};
                for (int i = 0; i < 10; i++) c.past[i].is = {200 - (arm + walk) * 0.011f * (i + 1), 0.3f, 80, 0, 0, 0, 1}, c.past[i].dt = 0.011f, c.past[i].head = {200 - walk * 0.011f * (i + 1), 1.7f, 79}, memcpy(c.past[i].bones, b, sizeof(b));
                g_pvf.blows.clear(); PvpDraw(c, {200, 0.3f, 80, 0, 0, 0, 1}, c.past[0].is, b, b, NowSec(), 0.011f); for (int i = 0; i < 3; i++) frame(), give(); float a = 0; if (!g_pvf.blows.empty()) memcpy(&a, g_pvf.blows[0].data(), 4); g_pvf.blows.clear(); return a; };
            const float byArm = cut(8, 0), byWalk = cut(0, 3), both2 = cut(6, 2); printf("  (a blade in them, drawn on by your arm at 8 m/s %.1f, walked on at 3 m/s %.1f, both %.1f)\n", byArm, byWalk, both2);
            check(byArm > 3 && byWalk < 0.7f && both2 > 2, "3820: a blade that's in them cuts on by what your arm does now, not by your walking, and not by how slowly it came in"); }
        // 3700, 3701: PVPFAIR_OFF
        check(PvpBluntAmount(3.3f, 1, 5) < 4 && PvpBluntAmount(3.3f, 1, 9) < 16 && PvpBluntAmount(3.3f, 1, 9) > 6 && PvpBluntAmount(3.3f, 1, 40) < 65, "3700: a rifle that brushes a friend does next to nothing, a good swing a tenth of them, and no number runs away");
        g_pvf.blows.clear(); gun->go->pos = {200.05f, 0.3f, 79.5f}; for (int i = 0; i < 40; i++) frame(), give(), gun->go->pos.z += 0.0085f; for (auto* b : bone) b->pos.z -= 0.09f; frame(), give(); for (int i = 0; i < 20; i++) frame(), give();
        check(g_pvf.blows.empty(), "3701: a gun held against them, and their body jumps 9 cm in one picture: that's no blow"); for (auto* b : bone) b->pos.z = 80; gun->go->pos = {205, 0.3f, 79}; for (int i = 0; i < 40; i++) frame(), give(); g_pvf.blows.clear();
        g_net = netB; g_net[0].id = swordId; g_held[0] = heldB; g_held[1] = heldB1; PF.weapons = pfW; MM = mmWas; HF = hfWas; il2cpp_runtime_invoke = inv; Kill(gun->go); for (auto& a : g_pvAll) a.id = 0, a.at = -1e9; g_pvf.sfx = g_pvf.buzz = 1; }
    // ==== stabbed, held in there, and they walk off it ====
    auto walk = [&](float v, int n) { for (int i = 0; i < n; i++) { for (auto* b : bone) b->pos.z += v * 0.011f; frame(); give(); } }; auto stand = [&]() { for (auto* b : bone) b->pos.z = 80; };
    g_pvf.blows.clear(); swing({200, 0.3f, 79.6f}, {0, 0, 5}, 8); st->go->pos.z = 80; const size_t in_ = g_pvf.blows.size(); walk(0, 90); walk(2.5f, 60);
    check(in_ == 1 && g_pvf.blows.size() == 1, "2542: a stab to the middle, the blade left in for a second, and they walk off it: hurt once"); stand(); swing({205, 0, 79}, {0, 0, 0}, 40);
    g_pvf.blows.clear(); swing({200, 0.3f, 79.6f}, {0, 0, 5}, 8); st->go->pos.z = 80; walk(0, 10); swing({200, 0.3f, 80}, {0, 0, -4}, 30); check(g_pvf.blows.size() == 1, "2543: ...pulled out again: once"); swing({200, 0.3f, 79.4f}, {0, 0, 5}, 12); check(g_pvf.blows.size() == 2, "2544: ...and in once more: that's a second stab"); swing({205, 0, 79}, {0, 0, 0}, 40);
    g_pvf.blows.clear(); swing({200.05f, 0.3f, 79.6f}, {0, 0, 5}, 7); st->go->pos.z = 79.93f; walk(0, 40); t += 0.2; walk(0, 1); walk(2.5f, 30); check(g_pvf.blows.size() == 1, "2545: a stutter while it's in: still once"); stand(); swing({205, 0, 79}, {0, 0, 0}, 40);
    g_pvf.blows.clear(); it.heldLocal = false; swing({200.05f, 0.3f, 79.0f}, {0, 0, 8}, 20); check(g_pvf.blows.size() == 1, "2518: thrown at them: a blow too"); g_pvf.blows.clear();
    swing({205, 0, 79}, {0, 0, 0}, 300); swing({200.05f, 0.3f, 79.0f}, {0, 0, 8}, 20); check(g_pvf.blows.empty() && PF.weapons.empty(), "2519: something that lay about for longer and is kicked against them: none");
    it.heldLocal = true; it.mine = false; swing({200.05f, 0.3f, 79.3f}, {0, 0, 6}, 25); check(g_pvf.blows.empty(), "2520: a thing that isn't yours: none"); g_net.clear();
    check(PvpBlowAmount(40, 0) == 14 && PvpBlowAmount(40, 5) == 40 && PvpBlowAmount(40, 50) == 60, "2521: a tap a third, a good swing all of it, never more than half as much again");
    // ==== their body stops what you swing ====
    { g_net.push_back({}); NetItem& i2 = g_net.back(); i2.id = 0x502, i2.key = (Il2CppObject*)VrbOf(st), i2.mine = true, i2.heldLocal = true, i2.heldHand = 1; auto solid = [&]() { return PF.weapons.empty() ? -9 : PF.weapons[0].solid; };
      stand(); swing({200.05f, 0.3f, 79.4f}, {0, 0, 0.3f}, 10); const int slow = solid(); swing({200.05f, 0.3f, 79.4f}, {0, 0, 5}, 4); const int quick = solid(); check(slow == 1 && quick == 0, "2753: a sword laid against your friend is stopped by their body; swung fast enough, the edge goes in (PVPSOLID_OFF)");
      swing({200.05f, 0.3f, 79.4f}, {0, 0, 5}, 9); st->go->pos.z = 79.93f; walk(0, 30); const int inside = solid(); swing({200.05f, 0.3f, 79.93f}, {0, 0, -4}, 12); swing({200.05f, 0.3f, 79.4f}, {0, 0, 0}, 30); check(inside == 0 && solid() == 1, "2754: ...while it's in them it isn't thrown out; pulled out, it's stopped again");
      swing({200.05f, 0.3f, 79.5f}, {0, 0, 0.8f}, 26); g_pvf.blows.clear(); const float z = 79.835f; swing({200.0f, 0.3f, z}, {0, 0, 0}, 3); swing({200.0f, 0.3f, z}, {0, 0.9f, 0}, 40); const size_t cuts = g_pvf.blows.size(); g_pvf.blows.clear(); swing({200.0f, 0.3f, z}, {0, 0.2f, 0}, 40);
      printf("  (laid on at %.3f: %zu cuts, held %zu)\n", z, cuts, g_pvf.blows.size()); check(cuts >= 1 && cuts <= 4 && g_pvf.blows.empty(), "2755: an edge laid on them and drawn along slices; hardly moved, it doesn't"); g_net.clear(); g_pvf.blows.clear(); frame(); }
    { auto through = [](float v0) { Vec3 v = {0, 0, v0}; float x = 0, t = 0; while (x < 0.34f && t < 3) v = PvpSlowed(v, {0, 0, 0}, {0, 0, 1}, 0.011f), x += v.z * 0.011f, t += 0.011f; return x >= 0.34f ? v.z : 0.f; };
      printf("  (through them: 3 m/s in, %.1f out; 6 in, %.1f out)\n", through(3), through(6)); check(through(3) > 1.2f && through(6) > 4 && through(6) < 5.5f, "2762: an ordinary swing goes all the way through your friend, a little slower"); }
    // ==== being killed, outside a run ====
    t = NowSec();  // all those frames ran ahead of the clock
    FLD(me, PVO_HOW, int32_t) = 0; g_pvf.bite = 60; g_pvf.shots.clear(); auto killed = [&]() { for (int i = 0; i < 2; i++) fire({shot(mine, id(kPvHead), {200, 1.5f, 79.9f}, {0, 0, 400})}); frame(); };
    const bool pressedWas = g_localPressed; g_localPressed = false; killed();
    check(PlayerDead(g_netPlayer) && FLD(me, PVO_HOW, int32_t) == 1, "2522: killed by your friend in the Hub: the scene isn't loaded anew, you go to your start point, the dispenser");
    fire({shot(mine, id(kPvHead), {200, 1.5f, 79.9f}, {0, 0, 400})}); check(g_pvf.shots.size() == 2, "2523: ...dead, you can't be hit again");
    FLD(me, PWO_DEAD, bool) = false, FLD(me, PWO_HP, float) = 100, FLD(me, PVO_RESET, bool) = true; frame(3); const bool still = FLD(me, PVO_HOW, int32_t) == 1; FLD(me, PVO_RESET, bool) = false; frame();
    check(still && FLD(me, PVO_HOW, int32_t) == 0, "2524: back on your feet: the place's own way of dying is as it was");
    PV.safeTill = t + 0.05; g_localPressed = true; frame(60); const bool held_ = PV.safeTill > t + 2.9; g_localPressed = false; frame(60); check(held_ && PV.safeTill < t + 2.9 && PV.safeTill > t, "2539: ...safe for as long as the dispenser has you, and three seconds more"); PV.safeTill = NowSec() + 2;
    fire({shot(mine, id(kPvHead), {200, 1.5f, 79.9f}, {0, 0, 400})}); const bool safe = g_pvf.shots.size() == 2 && PvpSafe(); PV.safeTill = NowSec() - 1; fire({shot(mine, id(kPvHead), {200, 1.5f, 79.9f}, {0, 0, 400})});
    check(safe && g_pvf.shots.size() == 3, "2525: for a moment nobody can hurt you, then they can again");
    FLD(me, PWO_HP, float) = 100; frame(); { const float h = PvpHealth(); FLD(me, PWO_HP, float) = 0; PvpBlast(h); FLD(me, PWO_DEAD, bool) = true; frame(); } check(FLD(me, PVO_HOW, int32_t) == 1 && PV.fell == me, "2526: their grenade's blast kills you: the same");
    FLD(me, PWO_DEAD, bool) = false; frame(); PV.safeTill = -1e9; PV.hurtAt = -1e9; FLD(me, PWO_HP, float) = 0; FLD(me, PWO_DEAD, bool) = true; static FClass kRules{"Challenge_Manager"}; static bool rules; rules = true; const auto findWas = H.mFindByType; const auto wayWas = g_ownWay; g_ownWay = {true, (Il2CppClass*)&kRules, nullptr}; const auto typeWas = il2cpp_class_get_type; const auto objWas = il2cpp_type_get_object; il2cpp_class_get_type = [](Il2CppClass* k) { return (const Il2CppType*)k; }; il2cpp_type_get_object = [](const Il2CppType* t) { return (Il2CppObject*)t; };
    H.mFindByType = MI(+[](Il2CppObject* t, int, int, const MethodInfo*) -> void* { return rules && t == (Il2CppObject*)&kRules ? MkArray({g_pvf.me}) : MkArray({}); }); frame(); check(FLD(me, PVO_HOW, int32_t) == 0 && !PV.fell, "2527: you die of something else in a challenge: as the place has it, it starts over");
    auto dies = [&]() { FLD(me, PWO_DEAD, bool) = false; FLD(me, PWO_HP, float) = 100; frame(); PV.hurtAt = -1e9; FLD(me, PWO_HP, float) = 0; FLD(me, PWO_DEAD, bool) = true; frame(); };
    rules = false; dies(); const bool keeps = FLD(me, PVO_HOW, int32_t) == 1 && PV.fell == me; FLD(me, PWO_DEAD, bool) = false; frame(); check(keeps && FLD(me, PVO_HOW, int32_t) == 0 && !PV.fell, "3298: ...in the Hub or a sandbox: the scene isn't loaded anew, you keep what you carry; then the place's own way is back (DIEKEEP_OFF)");
    g_here.fac = (Il2CppObject*)New(&kObj); dies(); const bool run = FLD(me, PVO_HOW, int32_t) == 0 && !PV.fell; g_here = Place(); const uint32_t withWas = E.peerSession; E.peerSession = 0; dies(); check(run && FLD(me, PVO_HOW, int32_t) == 0 && !PV.fell, "3299: ...in a facility run, or alone: as the game has it"); E.peerSession = withWas; H.mFindByType = findWas; g_ownWay = wayWas; il2cpp_class_get_type = typeWas; il2cpp_type_get_object = objWas; PV.safeTill = -1e9;
    FLD(me, PWO_DEAD, bool) = false; FLD(me, PWO_HP, float) = 100; frame(); g_here.fac = (Il2CppObject*)New(&kObj); killed(); check(PlayerDead(g_netPlayer) && FLD(me, PVO_HOW, int32_t) == 0 && !PV.fell, "2528: in a run it's a death like any other there"); g_here = Place();
    FLD(me, PWO_DEAD, bool) = false; FLD(me, PWO_HP, float) = 100; FLD(me, PVO_HOW, int32_t) = 2; frame(); killed(); check(FLD(me, PVO_HOW, int32_t) == 2 && !PV.fell, "2529: a place with rules of its own for dying keeps them"); FLD(me, PVO_HOW, int32_t) = 0; FLD(me, PWO_DEAD, bool) = false; FLD(me, PWO_HP, float) = 100; g_pvf.bite = 0; frame(); g_pvf.shots.clear(); g_pvf.blows.clear();
    // ==== their explosions follow the switch, an enemy's from their game don't ====
    { static int booms; booms = 0; auto ngWas = NG; const uint64_t meWas = g_myEntity; NG.boomOk = true; NG.srcName = 8; NG.srcSize = 0x30; NG.b[BK_FORCE] = {nullptr, 0x40, {0x20, 1, 1}}; NG.forceMask = 0x30; NG.forceSound = 0x34; NG.mForceExplode = MI(+[](void*, void**) -> Il2CppObject* { booms++; return nullptr; });
      auto invNow = il2cpp_runtime_invoke; il2cpp_runtime_invoke = [](const MethodInfo* m, void* s, void** a, Il2CppObject** exc) -> Il2CppObject* { if (m == NG.mForceExplode) { *exc = nullptr; booms++; return nullptr; } return g_pvWas(m, s, a, exc); };
      auto boom = [&](bool enemys) { FObj* w = New(&kObj); MarkHarmless((Il2CppObject*)w, 0x40, enemys); const int was = booms; if (MakeBlastHarmless((Il2CppObject*)w, BK_FORCE)) BlastHurtsYou((Il2CppObject*)w); return booms - was; };
      PV.safeTill = -1e9; const int on = boom(false); PV.safeTill = NowSec() + 5; const int safeP = boom(false), safeE = boom(true); PV.safeTill = -1e9; PV.mine = false; const int off = boom(false), offE = boom(true); PV.mine = true;
      check(on == 1 && !safeP && safeE == 1, "2547: PvP is on: your friend's explosion hurts you, but not when you're just back; an enemy's does"); check(off == 0 && offE == 1, "2548: ...PvP is off: theirs doesn't, an enemy's still does");
      FObj* src = New(&kObj); auto by = [&](uint64_t who) { memcpy((char*)src + 0x40, &who, 8); return EnemysDoing((Il2CppObject*)src, 0x40); }; g_myEntity = 77; check(!by(77) && !by(0) && by(78), "2549: whose doing it was: yours, nobody's, an enemy's"); g_myEntity = meWas; il2cpp_runtime_invoke = invNow; NG = ngWas; }
    // ==== what comes from the net ====
    auto raw = [&](float mass, float speed, uint8_t part, int n, size_t cut) { Wr w; w.u8(78), w.u8(1), w.u8(part); PvV(w, {0, 0, 0}), PvV(w, {0, 0, 1}), PvV(w, {0, 0, speed}); w.f(mass), w.f(1), w.f(1), w.f(0), w.f(0); w.u8((uint8_t)n); for (int i = 0; i < n && i < 40; i++) { for (int k = 0; k < 3; k++) PvV(w, {0, 0, speed}); for (int k = 0; k < 3; k++) w.f(mass); w.u8(3); } w.s.resize(w.s.size() - cut); OnPvpMsg(w.s); return g_pvf.shots.size(); };
    auto rawBlow = [&](float amount, float speed, uint8_t part, size_t cut) { Wr w; w.u8(78), w.u8(2), w.u8(part), w.u8(1); PvV(w, {0, 0, 0}), PvV(w, {0, 0, speed}); w.f(amount); w.s.resize(w.s.size() - cut); OnPvpMsg(w.s); return g_pvf.blows.size(); };
    check(!raw(NAN, 300, 3, 1, 0) && !raw(0.01f, INFINITY, 3, 1, 0) && !raw(90, 300, 3, 1, 0) && !raw(0.01f, 9e5f, 3, 1, 0) && !raw(0.01f, 300, 9, 1, 0) && !raw(0.01f, 300, 3, 0, 0) && !raw(0.01f, 300, 3, 33, 0) && !raw(0.01f, 300, 3, 2, 5) && raw(0.01f, 300, 3, 2, 0) == 1, "2530: broken or absurd shots do nothing, a whole one does");
    check(!rawBlow(NAN, 5, 0, 0) && !rawBlow(1e9f, 5, 0, 0) && !rawBlow(-5, 5, 0, 0) && !rawBlow(20, 1e6f, 0, 0) && !rawBlow(20, 5, 4, 0) && !rawBlow(20, 5, 0, 1) && rawBlow(20, 5, 0, 0) == 1, "2531: ...and blows"); say({78}); say({78, 9}); say({78, 0});
    // ==== the AK's rounds, knives that cut, the difficulty ====
    { auto ak = [&](float armour) { Wr w; w.u8(78), w.u8(1), w.u8(3); PvV(w, {0, 0, 0}), PvV(w, {0, 0, 1}), PvV(w, {0, 0, 700}); w.f(0.0079f), w.f(1900), w.f(1), w.f(0), w.f(armour); w.u8(1); for (int k = 0; k < 3; k++) PvV(w, {0, 0, 300}); for (int k = 0; k < 3; k++) w.f(0.0079f); w.u8(3); g_pvf.shots.clear(); OnPvpMsg(w.s); return g_pvf.shots.size(); };
      check(ak(5) == 1 && ak(-10) == 1 && !ak(-5000) && !ak(NAN), "2749: an AK's round (bad against armour: a number below 0) hurts like any other (PVPNEG_OFF)");
      check(fabsf(PvpEdge(10, 1) - 30 * PvpLess(0.6f)) < 0.01f && fabsf(PvpEdge(40, 1) - 40 * PvpLess(0.6f)) < 0.01f && fabsf(PvpEdge(10, kPvHead) - 39 * PvpLess(0.6f)) < 0.01f, "2750: a knife is worth more than a Sosig's swing with it, most on the head (PVPCUT_OFF)");
      PvWeapon w; w.in = w.edge = true, w.part = 1, w.own = 30, w.way = {0, 0, 1}; Vec3 same[4] = {}; Pose p0 = {0, 0, 0, 0, 0, 0, 1}, p1 = p0; const int before = PV.blowsSent; double n0 = 1000;
      for (int i = 0; i < 40; i++) p1.pz = p0.pz + 0.03f, PvpDraw(w, p1, p0, same, same, n0 += 0.011, 0.011f), p0 = p1; const int straight = PV.blowsSent - before;
      for (int i = 0; i < 40; i++) p1.px = p0.px + 0.03f, PvpDraw(w, p1, p0, same, same, n0 += 0.011, 0.011f), p0 = p1; const int drawn = PV.blowsSent - before; for (int i = 0; i < 40; i++) p1.px = p0.px + 0.003f, PvpDraw(w, p1, p0, same, same, n0 += 0.011, 0.011f), p0 = p1;
      check(!straight && drawn >= 2 && drawn <= 4 && PV.blowsSent - before == drawn, "2751: a blade in them drawn sideways goes on cutting; straight in and out, or held still, it doesn't"); net();
      static int scaledSeen; scaledSeen = -1; auto origWas = orig_PlayerDamage; const bool okWas = PW.ok, inWas = PW.inside; const size_t hpWas = PW.offHealth, mxWas = PW.offMax; PW.ok = true, PW.inside = false; PW.offHealth = PWO_HP, PW.offMax = PWO_MAX;
      orig_PlayerDamage = [](Il2CppObject*, void*, bool, bool, bool scaled, bool, const MethodInfo*) { scaledSeen = scaled; }; alignas(16) static char sum0[0x200]; PV.taking = false; hk_PlayerDamage((Il2CppObject*)me, sum0, false, true, true, true, nullptr); const int others = scaledSeen;
      PV.taking = true; hk_PlayerDamage((Il2CppObject*)me, sum0, false, true, true, true, nullptr); PV.taking = false; check(others == 1 && scaledSeen == 0, "2752: your friend's hits count in full, whatever the difficulty; everything else as ever (PVPSCALE_OFF)");
      orig_PlayerDamage = origWas; PW.ok = okWas, PW.inside = inWas, PW.offHealth = hpWas, PW.offMax = mxWas; g_pvf.shots.clear(); g_pvf.blows.clear(); }
    // ==== your hands on them, without PvP (touch.inc) ====
    { auto gWas = G; auto nuWas = NU; auto itWas = IT; auto ptWas = PT; auto tchWas = TCH; auto inv = il2cpp_runtime_invoke; static FObj *ih, *hc, *rb, *rbt; static char boxed[2][0x20]; static int frozen; static Vec3 want; static decltype(inv) before; before = inv; frozen = 4;
      ih = New(&kObj), hc = New(&kObj), rb = New(&kObj), rbt = New(&kTr); FLD(ih, 0x20, FObj*) = hc, FLD(hc, 0x20, FObj*) = rb; static const MethodInfo* trWas; trWas = H.mCompTransform; static bool grip; grip = false;
      G.mGetInteractionHand = MI(+[](Il2CppObject*, int h, const MethodInfo*) { return h ? (Il2CppObject*)ih : nullptr; }); NU.offHandCol = NU.offHandBody = 0x20; IT.offHoldInteractable = 0; PT.mGrip = MI(2651); PT.ok = true;
      TCH = decltype(tchWas)(); TCH.tried = TCH.ok = true; TCH.mFreeze = MI(2652), TCH.mGet = MI(2653); TCH.mWant = MI(+[](Il2CppObject*, const MethodInfo*) { return want; });
      il2cpp_runtime_invoke = [](const MethodInfo* m, void* s, void** a, Il2CppObject** e) -> Il2CppObject* {
          if (m == PT.mGrip) { *e = nullptr; *(bool*)(boxed[0] + 0x10) = grip; return (Il2CppObject*)boxed[0]; } if (m == TCH.mGet) { *e = nullptr; *(int*)(boxed[1] + 0x10) = frozen; return (Il2CppObject*)boxed[1]; }
          if (m == TCH.mFreeze) { *e = nullptr; frozen = *(int*)a[0]; return nullptr; } if (m == trWas && s == rb) { *e = nullptr; return (Il2CppObject*)rbt; } return before(m, s, a, e); };
      auto compWas = rb->go; rb->go = rbt; PvpSet(false); PV.touch = true; g_touch[0] = g_touch[1] = TouchHold(); frame(2);
      check(!PvpOn() && shapes() == 6 && !(FLD(mgr, PVO_MASK, uint32_t) & bit), "2756: PvP off: the friend's body is still there for hands, but no bullet sees it (TOUCHBODY_OFF)");
      Il2CppObject* t0 = CallObj0(H.mCompTransform, (Il2CppObject*)rb); FObj* hand = (FObj*)t0; const bool reach = hand != nullptr;
      if (reach) { hand->pos = {200, 0.7f, 79.5f}; want = hand->pos; frame(); grip = true; frame(); const bool air = !g_touch[1].on; grip = false; frame(); hand->pos = {200, 0.7f, 79.82f}; want = hand->pos; frame(); net(); grip = true; frame(); net(); const bool told = sent.size() == 1 && sent[0].size() == 4 && sent[0][1] == 3 && sent[0][3] == 1;
        check(air && g_touch[1].on && g_touch[1].part == 1 && frozen == 126 && told, "2757: a hand closed on them holds on, and they're told; closed in the air it doesn't (BODYGRAB_OFF)");
        const float bx = bone[1]->pos.x; bone[1]->pos.x += 0.1f; frame(); const bool along = fabsf(hand->pos.x - 200.1f) < 0.01f && fabsf(hand->pos.z - 79.82f) < 0.01f; want.x += 1.f; frame(); net(); check(along && !g_touch[1].on && frozen == 4 && sent.size() == 1 && !sent[0][3], "2758: ...it goes along with them; pulled too far away it's off, and as free as it was"); bone[1]->pos.x = bx;
        hand->pos = {200, 1.5f, 79.82f}; want = hand->pos; grip = false; frame(12); grip = true; frame(); const bool face = g_touch[1].on && g_touch[1].part == kPvHead; grip = false; frame(12); hand->pos = {hands[1]->pos.x, 1, hands[1]->pos.z + 0.05f}; want = hand->pos; frame(); grip = true; frame(); check(face && !g_touch[1].on, "2759: ...by the head as well, but never by a hand of theirs, and not by what's behind it (THEIRHAND_OFF)"); grip = false; frame(); check(!g_touch[1].on && frozen == 4, "2760: opened: it's off");
        {   // 5996 to 5999: the hand sits on them as on a Sosig, by a copy of its own grab point (SOSIGPOSE_OFF)
            static FClass kGp{"GrabPoint"}; static FObj *thick, *right_, *an, *pose[2], *setTo; static int aligned; static std::vector<FObj*> copies; auto ggWas = GG; auto sgWas = SGR; auto nurWas = g_nursery; auto cloneWas = g_mInstantiateIn; auto parWas = g_mSetParent; auto allWas = H.mFindAll; auto lvWas = g_netLevel; auto inv2 = il2cpp_runtime_invoke; static decltype(inv2) before2; before2 = inv2; auto goWas = H.mCompGameObject; (void)goWas;
            auto gpOf = [](const char* p) { FObj *g = New(&kGO, "sosigGrabPoint (1)"), *c = New(&kGp), *a = New(&kObj, p); c->go = g; g->comps = {c}; FLD(c, 0x58, FObj*) = a; return c; }; thick = gpOf("Sosig Thick Grab"), right_ = gpOf("Sosig Grab");
            an = New(&kObj, "animator"); FLD(ih, 0x40, FObj*) = an; setTo = nullptr, aligned = 0, copies.clear(); PT.offAnimator = 0x40, PT.offOnGp = 0x50, PT.mSetGrab = MI(5996), PT.mAlign = MI(5997); g_mInstantiateIn = MI(5998); g_mSetParent = MI(+[](Il2CppObject*, Il2CppObject*, bool, const MethodInfo*) {});
            GG.type = (Il2CppObject*)&kGp; SGR = decltype(sgWas)(); SGR.tried = true, SGR.pose = 0x58; g_nursery = (Il2CppObject*)New(&kGO, "nursery"); H.mFindAll = MI(+[](Il2CppObject* t, const MethodInfo*) -> void* { return MkArray(t == (Il2CppObject*)&kGp ? std::vector<FObj*>{thick, right_} : std::vector<FObj*>{}); });
            il2cpp_runtime_invoke = [](const MethodInfo* m, void* s, void** a, Il2CppObject** e) -> Il2CppObject* {
                if (m == PT.mAlign) { *e = nullptr; aligned++; return nullptr; } if (m == PT.mSetGrab) { *e = nullptr; setTo = (FObj*)a[0]; FLD((FObj*)s, 0x50, FObj*) = setTo; return nullptr; }
                if (m == g_mInstantiateIn) { *e = nullptr; FObj *o = (FObj*)a[0], *n = New(&kGO, "sosigGrabPoint (1)(Clone)"), *c = New(&kGp); c->go = n; n->comps = {c}; memcpy(c->f, o->comps[0]->f, sizeof(c->f)); copies.push_back(n); return (Il2CppObject*)n; }
                return before2(m, s, a, e); };
            H.mGetLocalPos = MI(f_getLP); H.mSetLocalPos = MI(f_setLP); H.mGetLocalRot = MI(f_getLR); H.mSetLocalRot = MI(f_setLR); NurseryReady(); if (!UAlive(g_nursery)) g_nursery = (Il2CppObject*)New(&kGO, "nursery"); g_mInstantiateIn = MI(5998); g_mSetParent = MI(+[](Il2CppObject*, Il2CppObject*, bool, const MethodInfo*) {});
            SGR.level = g_netLevel, SGR.since = NowSec() - 4; SosigGripFind(NowSec()); const bool one = copies.size() == 1 && FLD(copies[0]->comps[0], 0x58, FObj*) == FLD(right_, 0x58, FObj*);
            check(one, "5996: a Sosig's own grab point is copied, an ordinary one's, not a thick one's (133, SOSIGPOSE_OFF)");
            grip = false; hand->pos = {200, 0.7f, 79.82f}; want = hand->pos; frame(12); grip = true; frame(); const bool sits = g_touch[1].on && copies.size() == 2 && setTo == copies[1]->comps[0] && aligned == 1 && fabsf(copies[1]->rot.x + 0.7071f) < 0.001f; frame(5); const bool once = aligned == 1 && copies.size() == 2;
            check(sits && once, "5997: a hand that holds on to a friend is on that grab point, turned to it once, its line along the part (SOSIGPOSE_OFF)");
            grip = false; frame(); check(!g_touch[1].on && !setTo && copies.size() == 2 && !Live(copies[1]) && Live(copies[0]), "5998: ...let go: the hand's own shape again, and the copy is gone");
            // 5999: their gun is before them: a hand that closes on it, with no free grip there, takes nothing (GUNFIRST_OFF)
            auto netW = g_net; NetItem gun; FObj* gv = MakeItem("Item_Gun", {200, 0.7f, 79.7f}, 0); gun.id = 5999; gun.key = (Il2CppObject*)FLD(gv, O_ST_VRB, FObj*); gun.mine = false, gun.kind = NK_RIGHT; gun.who = g_who; g_net = {gun}; static bool touches; touches = true;
            hand->pos = {200, 0.7f, 79.72f}; want = hand->pos; frame(12); const auto clWas = BL.mClosest; auto cpW = MM.mTrigger; g_testTouchesGun = [](Vec3) { return touches; }; grip = true; frame(); const bool none = !g_touch[1].on; grip = false; frame(12); touches = false; grip = true; frame(); const bool yes = g_touch[1].on; grip = false; frame(12); g_testTouchesGun = nullptr; (void)clWas, (void)cpW;
            check(none && yes, "5999: a hand that closes on the gun they hold before their chest doesn't take hold of them behind it (120, GUNFIRST_OFF)"); g_net = netW;
            il2cpp_runtime_invoke = inv2; GG = ggWas; SGR = sgWas; g_nursery = nurWas; g_mInstantiateIn = cloneWas; g_mSetParent = parWas; H.mFindAll = allWas; g_netLevel = lvWas; PT.mSetGrab = PT.mAlign = nullptr; frame(12);
        }
        // 3457: TOUCHMORE_OFF
        hand->pos = {200, 0.7f, 79.35f}; want = hand->pos; frame(12); grip = true; frame(); const bool far_ = g_touch[1].on; hand->pos.z = 79.65f; want = hand->pos; frame(7); const bool late = g_touch[1].on && g_touch[1].part == 1; want.x += 0.6f; frame(3); const bool stays = g_touch[1].on; grip = false; frame(12);
        hand->pos.z = 79.35f; want = hand->pos; grip = true; frame(60); hand->pos.z = 79.8f; want = hand->pos; frame(3); check(!far_ && late && stays && !g_touch[1].on, "3457: 20 cm beside them is near enough, a hand that closes on its way there takes hold, and 60 cm don't pull it off; one that has been closed for long doesn't"); grip = false; frame(12);
        // 5430: neither far from the controller nor "not clear yet" makes the game put the hand back there while it holds on (GRABLED_OFF)
        auto hWas = H; auto fixWas = g_time.mFixed; auto origWas2 = orig_HandFixed; static bool hidden, stepped; static FObj* col; col = hc; hidden = stepped = false; const float nan0 = 0; (void)nan0;
        H.mRbGetPos = MI(+[](Il2CppObject*, const MethodInfo*) { return Vec3{0, 0, 0}; }); H.mRbGetRot = MI(+[](Il2CppObject*, const MethodInfo*) { return Quat{0, 0, 0, 1}; }); g_time.mFixed = MI(+[](const MethodInfo*) { return 0.f; });
        TCH.offBack = 0x60, TCH.offWait = 0x70; FLD(hc, 0x60, float) = 0.5f, FLD(hc, 0x70, bool) = true; orig_HandFixed = [](Il2CppObject*, const MethodInfo*) { stepped = true; hidden = FLD(col, 0x60, float) > 100 && !FLD(col, 0x70, bool); };
        g_touch[1] = TouchHold(); g_touch[1].on = g_touch[1].step = true; g_touch[1].rb = (Il2CppObject*)rb; hk_HandFixed((Il2CppObject*)ih, nullptr); const bool led = stepped && hidden && FLD(hc, 0x60, float) == 0.5f && FLD(hc, 0x70, bool);
        g_touch[1].on = false; hk_HandFixed((Il2CppObject*)ih, nullptr); check(led && !hidden, "5430: a hand that holds on to your friend isn't put back at the controller by the game, a free one is as ever (133, GRABLED_OFF)");
        {   // 5943: nothing solid near the hand, so the game put it at the controller, transform and all: both are back before the step
            static Vec3 body; body = {0, 0, 0}; const Vec3 was = hand->pos; g_time.mFixed = MI(+[](const MethodInfo*) { return 0.011f; }); H.mRbGetPos = MI(+[](Il2CppObject*, const MethodInfo*) { return body; });
            H.mRbSetPos = MI(+[](Il2CppObject*, Vec3 v, const MethodInfo*) { body = v; }); H.mRbSetRot = MI(+[](Il2CppObject*, Quat, const MethodInfo*) {}); H.mRbLinVel = H.mRbAngVel = MI(+[](Il2CppObject*, Vec3, const MethodInfo*) {});
            static FObj* seen; seen = hand; const bool realWas = PF.real; PF.real = false; orig_HandFixed = [](Il2CppObject*, const MethodInfo*) { body = {5, 5, 5}; seen->pos = {5, 5, 5}; };
            g_touch[1].on = g_touch[1].step = true; g_touch[1].part = 1; g_touch[1].rel = {0, 0, 0, 0, 0, 0, 1}; g_touch[1].rb = (Il2CppObject*)rb; hand->pos = {0, 0, 0}; hk_HandFixed((Il2CppObject*)ih, nullptr);
            check(fabsf(body.x) < 0.001f && fabsf(hand->pos.x) < 0.001f, "5943: a hand that holds on to your friend stays there when the game puts it at the controller, drawn too (133, GRABPUT_OFF)"); hand->pos = was; PF.real = realWas; }
        {   // 5944: the trigger takes hold as well, as with a Sosig (TOUCHTRIG_OFF)
            static bool pulled; static decltype(il2cpp_runtime_invoke) before; before = il2cpp_runtime_invoke; const MethodInfo* trWas = PT.mTrigger; PT.mTrigger = MI(5944); pulled = true;
            il2cpp_runtime_invoke = [](const MethodInfo* m, void* s, void** a, Il2CppObject** e) -> Il2CppObject* { static struct { void* k; void* mon; bool v; } box = {}; if (m != PT.mTrigger) return before(m, s, a, e); *e = nullptr; box.v = pulled; return (Il2CppObject*)&box; };
            grip = false; const bool yes = TouchClosed((Il2CppObject*)ih); pulled = false; const bool no = TouchClosed((Il2CppObject*)ih); grip = true; const bool old = TouchClosed((Il2CppObject*)ih); grip = false; il2cpp_runtime_invoke = before; PT.mTrigger = trWas;
            check(yes && !no && old, "5944: a friend is taken hold of with the trigger or the grip, as a Sosig is (133, TOUCHTRIG_OFF)"); }
        H = hWas; g_time.mFixed = fixWas; orig_HandFixed = origWas2; g_touch[1] = TouchHold(); frozen = 4;
      } else check(false, "2757: the hand isn't there");
      const int buzzWas = g_pvf.buzz; g_touch[1] = TouchHold(); say({78, 3, 1, 1}); say({78, 3, 9, 1}); say({78, 3}); check(g_pvf.buzz == buzzWas + 1, "2761: they hold on to you: you feel it; nonsense: nothing"); rb->go = compWas;
      net(); il2cpp_runtime_invoke = inv; G = gWas; NU = nuWas; IT = itWas; PT = ptWas; TCH = tchWas; g_touch[0] = g_touch[1] = TouchHold(); PV.touch = false; PvpSet(true); frame(2); net(); }
    // ==== their body has weight (realbody.inc, 133): shapes on the bones, a VirtualRigidbody on each, and the game's own cuts ====
    if (FleshOn()) { auto flWas = FL; auto blWas = BL; auto hbWas = HB; auto parWas = g_mSetParent; auto scWas = U.mSetLocalScale; auto inv = il2cpp_runtime_invoke; const bool physWas = g_dog.physics, shapesWas = g_dog.shapes; auto trT = H.transformType; g_net.clear(); g_pvf.blows.clear();
      static FObj *rb[4], *bgo[4]; static int ended; ended = 0; static decltype(inv) before; before = inv; static FClass kBladeC{"MeleeBlade"};
      for (int i = 0; i < 4; i++) { bgo[i] = New(&kGO, "bone"); rb[i] = New(&kObj, "bonebody"); rb[i]->go = bgo[i]; bone[i]->pos = {200, 0.3f + 0.4f * i, 80}; if (i < 3) g_dog.boneRb[i] = (Il2CppObject*)rb[i]; else g_dog.rbHead = (Il2CppObject*)rb[i]; }
      FL = decltype(flWas)(); FL.tried = FL.ok = true; FL.vrbType = (Il2CppObject*)&kVrb; FL.offLocal = 0x58, FL.offMass = 0x20; BL.tried = BL.ok = true; BL.type = (Il2CppObject*)&kBladeC; BL.offCutting = 0x60, BL.offBody = 0x20; BL.mEnd = MI(2671); HB.mAdd = MI(2672);
      static std::map<void*, uint32_t> meets; meets.clear(); HB.meets = +[](void* native, uint32_t* to) { meets[native] = *to; }; HB.meetsAsk = +[](void* native, uint32_t* is) { *is = meets[native]; };
      g_mSetParent = MI(+[](Il2CppObject*, Il2CppObject*, bool, const MethodInfo*) {}); U.mSetLocalScale = MI(+[](Il2CppObject*, Vec3, const MethodInfo*) {}); H.transformType = (Il2CppObject*)&kGO;
      static FObj* endedCut; endedCut = nullptr; static FObj* blade; blade = nullptr;
      il2cpp_runtime_invoke = [](const MethodInfo* m, void* s, void** a, Il2CppObject** e) -> Il2CppObject* {
          if (m == HB.mAdd) { *e = nullptr; FObj* v = New(&kVrb, "flesh"); v->go = (FObj*)s; ((FObj*)s)->comps.push_back(v); return (Il2CppObject*)v; }
          if (m == BL.mEnd) { *e = nullptr; ended++, endedCut = (FObj*)a[0]; FLD((FObj*)s, 0x60, char*) = MkList({}); return nullptr; } return before(m, s, a, e); };
      static std::map<void*, bool> solid_; solid_.clear(); H.mRbDetect = MI(+[](Il2CppObject* o, bool on, const MethodInfo*) { solid_[o] = on; });
      PvpUnmake(); PF.makeAt = 0; g_dog.physics = g_dog.shapes = true; stand(); frame(2);
      check(solid_[rb[3]] && !solid_.count(rb[0]), "3206: your friend's head is there for blades, clubs and bullets like the rest of them (HEADHIT_OFF)");
      bool vrbs = PF.real; for (int i = 0; i < 4 && vrbs; i++) { FObj* v = (FObj*)(Il2CppObject*)PF.flesh[i]; vrbs = v && v->go == bgo[i] && FLD(v, 0x58, FObj*) == rb[i] && FLD(v, 0x20, float) == 20; }
      check(vrbs, "3113: each part of your friend's body has the weight of its bone, as a Sosig's has: a blade can go in, a club is stopped (REALBODY_OFF)");
      FObj* mw = nullptr; for (FObj* c : st->go->comps) if (c->k == &kMeleeC) mw = c; blade = *(FObj**)(*(char**)(FLD(mw, 0x28, char*) + 0x10) + 0x20); blade->k = &kBladeC; blade->go = st->go; FLD(blade, 0x60, char*) = MkList({}); st->go->comps.push_back(blade);
      FObj* shape = New(&kCap, "edge"); shape->go = st->go; *(void**)((char*)shape + U.cachedPtrOffset) = shape; st->go->comps.push_back(shape);
      g_net.push_back({}); NetItem& i3 = g_net.back(); i3.id = 0x503, i3.key = (Il2CppObject*)VrbOf(st), i3.mine = true, i3.heldLocal = true, i3.heldHand = 1; const uint32_t flesh = 1u << kFleshLayer; auto cut = [&](FObj* in) { FObj* c = New(&kObj, "cut"); FLD(c, 0x20, FObj*) = in; FLD(blade, 0x60, char*) = MkList(in ? std::vector<FObj*>{c} : std::vector<FObj*>{}); return c; };
      swing({200, 0.3f, 80}, {0, 0, 0}, 30); const bool inside = meets[shape] & flesh; swing({200, 0.3f, 79}, {0, 0, 0}, 60); check(!inside && (meets[shape] & flesh), "3114: what you hold is stopped by their body once it's clear of it, never thrown out of it");
      g_pvf.blows.clear(); swing({200, 0.3f, 79.4f}, {0, 0, 4}, 9); cut((FObj*)(Il2CppObject*)PF.flesh[0]); st->go->pos.z = 79.86f; walk(0, 60); const size_t in1 = g_pvf.blows.size(); float worth = 0; if (in1) memcpy(&worth, g_pvf.blows[0].data(), 4); check(in1 == 1 && worth > 30 * PvpLess(0.6f), "3115: a blade the game lets into them: one blow, for as long as it sticks in there");
      // 3458: STUCKLAG_OFF: let go of with the blade in them
      { cut((FObj*)(Il2CppObject*)PF.flesh[0]); const int in = StuckInWho(i3.id); cut(nullptr); const int out = StuckInWho(i3.id); Pose base; bool shown = false; const auto hp = head->pos; const bool ok = BaseOf(NK_BODY, kBodyOf | (uint32_t)MyNumber(), &base, &shown); const Vec3 b1 = {base.px, base.py, base.pz}; head->pos.x += 3; BaseOf(NK_BODY, kBodyOf | (uint32_t)MyNumber(), &base, &shown); head->pos = hp;
        NetItem x; x.mine = false; x.kind = NK_BODY; x.parent = kBodyOf | (uint32_t)MyNumber(); x.unplaced = 0; const bool free_ = !KeptByPeer(x); x.parent = 0;
        check(in == 1 && !out && ok && shown && near(b1, hp, 0.01f) && fabsf(base.px - b1.x - 3) < 0.01f && free_ && KeptByPeer(x), "3458: a blade left in a friend is told as a place on them: it goes with them in their own game, and they can pull it out"); }
      FObj* had = cut((FObj*)(Il2CppObject*)PF.flesh[0]); g_dog.visible = false; { FleshGone(); } check(ended == 1 && endedCut == had, "3116: before their body is hidden or jumps, a blade in it is let go of: nothing is flung"); g_dog.visible = true; frame(2); cut(nullptr);
      FObj* other = New(&kVrb, "a Sosig's"); cut(other); swing({205, 0, 79}, {0, 0, 0}, 40); FleshGone(); check(ended == 1, "3117: ...one in a Sosig stays"); cut(nullptr); check(g_metSaid.n >= 1 && g_metSaid.cut && g_metSaid.speed > 3, "3204: the log says of it: it came fast and went in"); swing({200, 0.3f, 79}, {0, 0, 0}, 40);
      g_pvf.blows.clear(); swing({200, 0.3f, 79.45f}, {0, 0, 4}, 9); st->go->pos.z = 79.83f; walk(0, 40); float flat = 0; const size_t on1 = g_pvf.blows.size(); if (on1) memcpy(&flat, g_pvf.blows[0].data(), 4); printf("  (went in: %.0f, laid flat: %zu of %.0f)\n", worth, on1, flat); check(on1 == 1 && flat > 0 && flat <= worth, "3118: an edge that hits them and doesn't go in: a blow like a club's");
      {   // 3702 to 3704: a bayonet: the game didn't let it in, so it's asked again (BAYONET_OFF)
          static int asked; static bool lets; static FObj* flesh; static Vec3 tipAt; asked = 0; lets = true; flesh = (FObj*)(Il2CppObject*)PF.flesh[0]; static decltype(il2cpp_runtime_invoke) mid; mid = il2cpp_runtime_invoke;
          BL.mTry = MI(2673); BL.offPoint = 0x70; BL.offLength = 0x74; BL.offWidth = 0x78; FLD(blade, 0x70, bool) = true; FLD(blade, 0x74, float) = 0.2f; FLD(blade, 0x78, float) = 0.03f;
          il2cpp_runtime_invoke = [](const MethodInfo* m, void* s, void** a, Il2CppObject** e) -> Il2CppObject* { if (m != BL.mTry) return mid(m, s, a, e); *e = nullptr; asked++; tipAt = *(Vec3*)a[1]; if (lets) { FObj* c = New(&kObj, "cut"); FLD(c, 0x20, FObj*) = flesh; FLD((FObj*)s, 0x60, char*) = MkList({c}); } return nullptr; };
          auto stab = [&](int* n) { cut(nullptr); swing({205, 0, 79}, {0, 0, 0}, 60); g_pvf.blows.clear(); asked = 0; swing({200, 0.3f, 79.45f}, {0, 0, 4}, 9); st->go->pos.z = 79.83f; walk(0, 40); float a = 0; if (!g_pvf.blows.empty()) memcpy(&a, g_pvf.blows[0].data(), 4); *n = (int)g_pvf.blows.size(); return a; };
          int n1, n2, n3; const float in = stab(&n1); const int k1 = asked; lets = false; const float out = stab(&n2); const int k2 = asked; float wide = 0; for (auto& w : PF.weapons) wide = fmaxf(wide, w.waitWide); FLD(blade, 0x70, bool) = false; const float blunt = stab(&n3); const int k3 = asked;
          printf("  (a bayonet: asked %d, %d of %.0f; refused: asked %d, %d of %.0f; one with no point: asked %d, %d of %.0f)\n", k1, n1, in, k2, n2, out, k3, n3, blunt);
          check(k1 == 1 && n1 == 1 && in >= 25 * PvpLess(0.6f) && in <= 50 * PvpLess(0.6f), "3702: a bayonet comes point first and the game had looked elsewhere: asked again, it goes in, one stab"); check(k2 >= 1 && k2 <= 3 && n2 == 1 && out >= 25 * PvpLess(0.6f) && out <= 50 * PvpLess(0.6f) && fabsf(wide - 0.03f) < 1e-4f, "3703: ...it still won't: a stab all the same, with its wound"); check(!k3 && n3 == 1, "3704: ...something without a point isn't asked for");
          {   // 3740: a real one isn't below the gun's own object but beside it, under the one that joins them (BAYONETGROUP_OFF)
              FObj *vrb = (FObj*)(Il2CppObject*)i3.key, *comp = New(&kObj, "joined"), *both = New(&kGO, "both"); const auto compsWas = st->go->comps; const size_t offWas = NA.offVrbParent;
              both->comps = compsWas; comp->go = both; std::vector<FObj*> left; for (FObj* c : compsWas) if (c->k != &kMeleeC && c != blade && c != shape) left.push_back(c);
              NA.offVrbParent = 0x88; FObj* hadParent = FLD(vrb, 0x88, FObj*); FLD(vrb, 0x88, FObj*) = comp; st->go->comps = left; FLD(blade, 0x70, bool) = true; lets = true;
              int n4; const float beside = stab(&n4); printf("  (beside the gun, not on it: asked %d, %d of %.0f)\n", asked, n4, beside);
              check(asked == 1 && n4 == 1 && beside >= 25 * PvpLess(0.6f) && beside <= 50 * PvpLess(0.6f), "3740: a bayonet that's joined to the gun, not a part of it, stabs all the same (BAYONETGROUP_OFF)");
              { const auto h1 = g_held[1]; g_held[1].vrb = (Il2CppObject*)vrb; void* arr = BladesHeld(1, (Il2CppObject*)st->go, NowSec() + 5); g_held[1] = h1; check(arr && il2cpp_array_length(arr) >= 1, "3766: ...and is known as a blade against Sosigs too: what it cuts there is told (BAYONETGROUP_OFF)"); }
              // 3741: left in them for longer than it's remembered, then taken hold of (OLDSTAB_OFF)
              i3.heldLocal = false; walk(0, 400); g_pvf.blows.clear(); const bool forgot = PF.weapons.empty(), stuck = StuckInWho(i3.id) == g_who; i3.heldLocal = true; walk(0, 20); const size_t again = g_pvf.blows.size(); int n5; stab(&n5);
              printf("  (left in them: forgotten %d, still in %d, taking hold %zu, the next stab %d)\n", forgot, stuck, again, n5);
              check(forgot && stuck && !again && n5 == 1, "3741: taking hold of a blade that has been in them for a while is no new stab; the next one is (OLDSTAB_OFF)");
              st->go->comps = compsWas; FLD(vrb, 0x88, FObj*) = hadParent; NA.offVrbParent = offWas; }
          cut(nullptr); il2cpp_runtime_invoke = mid; BL.mTry = nullptr; BL.offPoint = BL.offLength = BL.offWidth = 0; g_pvf.blows.clear(); swing({200, 0.3f, 79}, {0, 0, 0}, 60); swing({200, 0.3f, 79.45f}, {0, 0, 4}, 9); st->go->pos.z = 79.83f; walk(0, 40); }
      i3.heldLocal = false; { const int n0 = g_metSaid.n; swing({205, 0, 79}, {0, 0, 0}, 330); check(g_metSaid.n == n0 + 1 && !g_metSaid.cut && g_metSaid.speed > 3, "3205: ...and of the flat one, once: it stayed out"); } check(!(meets[shape] & flesh) && g_fleshMeets.empty(), "3119: let go of: three seconds later it's like anything that lies about");
      st->go->comps.pop_back(); g_net.clear(); g_dog.physics = physWas, g_dog.shapes = shapesWas; PvpUnmake(); PF.makeAt = 0; for (auto& b : g_dog.boneRb) b = nullptr; g_dog.rbHead = nullptr;
      il2cpp_runtime_invoke = inv; FL = flWas; BL = blWas; HB = hbWas; g_mSetParent = parWas; U.mSetLocalScale = scWas; H.transformType = trT; g_pvf.blows.clear(); frame(3); net(); }
    {   // 3742: another start of the game (IDSEED_OFF)
        const uint32_t was = g_netNextId; g_netNextId = 1; SeedNetIds(); const uint32_t one = g_netNextId; g_netNextId = 1; SeedNetIds(); const uint32_t two = g_netNextId; g_netNextId = was;
        check(one != two && one != 1 && two != 1 && one <= 0x0fffffff && two <= 0x0fffffff && MakerOf(IdBase(2) | one) == 2 && !MakerOf(IdBase(0) | two), "3742: a game started again doesn't give its things the numbers of those from before"); }
    // ==== what you do to them is drawn here at once (pvpgore.inc, 138) ====
    if (GoreOn()) { const auto pw2 = PW; const auto wd2 = WD; auto pgWas = PG; static FObj* skin; skin = New(&kRend); FLD(skin, PWO_ON, bool) = true; FLD(skin, PWO_MAP, void*) = skin; static int resets; resets = 0; auto inv = il2cpp_runtime_invoke; static decltype(inv) before; before = inv;
      PW.offOn = PWO_ON, PW.offMap = PWO_MAP, PW.mReset = MI(2681); WD.mAdd = MI(PwfAdd), WD.mLine = MI(PwfLine); il2cpp_runtime_invoke = [](const MethodInfo* m, void* s, void** a, Il2CppObject** e) -> Il2CppObject* { if (m == PW.mReset) { *e = nullptr; resets++; return nullptr; } return before(m, s, a, e); };
      PG = PwFriend(); PG.skin.rend = il2cpp_gchandle_new((Il2CppObject*)skin, false); PG.peer = E.peerSession; PG.dog = g_dog.handle; g_dog.visible = true; stand(); frame(2); g_pwDrawn.clear(); auto last = [&]() { return g_pwDrawn.empty() ? PwDraw{} : g_pwDrawn.back(); };
      const GoreSize nine = GoreOfShot(0.008f, 350, 490, 1.5f, false), ak = GoreOfShot(0.0079f, 700, 1935, 1.5f, false), buck = GoreOfShot(0.0315f, 400, 2520, 1.5f, false); printf("  (a pistol's mark %.0f mm, %.1f strong; a rifle's %.0f, %.1f; buckshot %.0f, %.1f)\n", nine.r * 1000, nine.strong, ak.r * 1000, ak.strong, buck.r * 1000, buck.strong);
      check(nine.r > 0.045f && nine.strong > 0.8f && ak.r > nine.r && ak.strong > 1.5f && buck.r > 0.12f && buck.r < 0.3f && GoreOfShot(5, 5000, 1e7f, 100, true).r <= 0.3f && GoreOfShot(5, 5000, 1e7f, 100, true).strong <= 4, "3207: a bullet's mark is as big as on a Sosig, and never beyond bounds");
      check(GoreOnPlayer(nine).r < nine.r * 0.75f && GoreOnPlayer(nine).r > 0.02f && GoreOnPlayer(ak).strong == ak.strong && GoreOnPlayer(ak).r > GoreOnPlayer(nine).r, "3817: ...on a player it's drawn a third smaller, as deep as before (HOLESMALL_OFF)");
      { // 5427: a rifle's bullet that flies on leaves little of itself: a small hole, as on a Sosig (PVPHOLESIZE_OFF)
        std::vector<PvfEvent> e = {shot(mine, id(1), {200, 0.7f, 79.85f}, {0, 0, 900})}; char* p = (char*)e.data(); const Vec3 in = {0, 0, 900}, out = {0, 0, 700}, none = {}; const float m = 0.0036f, zero = 0; memcpy(p + PV.eShell, &in, 12), memcpy(p + PV.eMassShell, &m, 4);
        float g = m, v = 900, w = 0.5f * m * 900 * 900; memcpy(p + PV.eAfter, &out, 12), memcpy(p + PV.eMassAfter, &m, 4); const bool a = PvpGiven(p, 1, &g, &v, &w); const GoreSize flies = GoreOfShot(g, v, w, 1.5f, false); memcpy(p + PV.eAfter, &none, 12), memcpy(p + PV.eMassAfter, &zero, 4); const bool b = PvpGiven(p, 1, &g, &v, &w); const GoreSize stays = GoreOfShot(g, v, w, 1.5f, false);
        printf("  (a rifle's bullet that stays in: %.0f mm; one that flies on: %.0f)\n", stays.r * 1000, flies.r * 1000); check(a && b && flies.r < stays.r * 0.75f && fabsf(stays.r - 0.0605f) < 0.002f, "5427: a bullet that flies on makes a smaller hole than one that stays in (138)");
        check(PvpShotTimes(490) < 0.65f && PvpShotTimes(490) > 0.5f && PvpEdge(30, 1) < 19 && PvpEdge(30, 1) > 17 && PvpLess(0.7f) == 0.7f, "5428: about half as much for a bullet, six tenths for a blade, seven for a gun's side (17, PVPLESS_OFF)"); }
      { PvArr one[2] = {{nullptr, 1, 2}, {nullptr, 0, 0}}; std::vector<PvfEvent> e = {shot(mine, id(1), {200, 0.7f, 79.85f}, {0, 0, 400})}; one[0].p = (char*)e.data(); hk_Distribute({(char*)one, 2, 2}, nullptr); net(); }
      check(g_pwDrawn.size() == 1 && last().on == skin && last().line && last().b.z - last().a.z > 0.2f && last().r > 0.0198f && last().dmg == last().deform && last().dmg > 0.5f && PG.guess.size() == 1, "3208: your bullet's hole is on them before their game has answered, and out behind (PVPGORE_OFF)");
      { // 5414, 5415: their sounds, found before PvP is on, and a shot has one (GOREEARLY_OFF, GORESHOT_OFF)
        const auto fxWas = FX; const auto meWas = ME; const auto enWas = g_enemies; const auto offB = S.offSosigBody, offL = S.offBodyLinks; const bool mineWas = PV.mine; const auto outWas = g_fxOut; const auto findWas = il2cpp_class_from_name;
        static FObj *so, *bo, *li, *su, *de; so = New(&kObj), bo = New(&kObj), li = New(&kObj), su = New(&kObj), de = New(&kObj); FX.soundOk = true; for (int i = 0; i < 6; i++) ME.body[i] = 0x80 + 16 * i, FLD(bo, 0x80 + 16 * i, uint32_t) = 101 + i;
        S.offSosigBody = 0x20, S.offBodyLinks = 0x20; FLD(so, 0x20, FObj*) = bo; FLD(bo, 0x20, void*) = MkArray({li}); EnemyInfo e = {}; e.sosig = (Il2CppObject*)so; g_enemies = {e}; PV.mine = false; g_goreHeard = false; g_goreAt = -1e9; const auto gbWas = g_goreBullet; const bool shareWas = g_cfg.shareSounds; g_cfg.shareSounds = false; g_goreBullet = {true, 0x20, 0x20, 0x40}; FLD(li, 0x20, FObj*) = su; FLD(su, 0x20, FObj*) = de; FLD(de, 0x40, uint32_t) = 107; memset(g_goreSound, 0, sizeof(g_goreSound));
        GoreSounds(NowSec() + 100); const bool found = g_goreHeard && g_goreSound[0][0] == 101 && g_goreSound[4][0] == 105; PV.mine = mineWas; g_enemies = enWas;
        check(found, "5414: the sounds of cuts and blows come from a Sosig that's about before PvP is on, and are kept");
        g_fxOut.clear(); GoreSize g; g.r = 0.05f, g.strong = 1.5f; GoreShot(1, {200, 0.7f, 79.85f}, {0, 0, 300}, g); const size_t n = g_fxOut.size(); uint32_t id = 0; if (n) memcpy(&id, g_fxOut.back().data.data() + 5, 4); printf("  (a shot: %zu sound(s), number %u)\n", n, id);
        check(n == 1 && id == 107, "5415: a bullet in a friend is heard, here and by everybody, as in a Sosig"); g_goreBullet = gbWas; g_cfg.shareSounds = shareWas;
        if (!PG.guess.empty()) PG.guess.pop_back(); if (!g_pwDrawn.empty()) g_pwDrawn.pop_back();
        FX = fxWas, ME = meWas, S.offSosigBody = offB, S.offBodyLinks = offL, g_fxOut = outWas; (void)findWas; g_goreHeard = false; }
      auto word = [&](uint8_t kind, int by) { PlayerWound w; w.kind = kind, w.by = (int8_t)by, w.part = w.partB = 1, w.a = w.b = {0, 0, -0.15f}, w.r = 0.05f, w.dmg = w.deform = 1; Wr m; m.u8(74), m.u8(0), m.u8(1); PwPut(m, w, false); OnPlayerWounds(m.s); PwTheirs(NowSec(), 0.01f); };
      const size_t n0 = g_pwDrawn.size(); word(PWK_SHOT, g_who); check(g_pwDrawn.size() == n0 && PG.guess.empty() && PG.theirs.size() == 1, "3209: their game says it was you: it isn't drawn a second time"); word(PWK_SHOT, 0); check(g_pwDrawn.size() == n0 + 1 && PG.theirs.size() == 2, "3210: ...somebody else's is drawn when it's told, as ever");
      PvpTellBlow(2, false, {200, 1.1f, 79.85f}, {0, 0, 8}, 45); net(); check(g_pwDrawn.size() == n0 + 2 && last().dmg == 0 && last().deform > 1 && last().r == 0.1f, "3211: a club's dent is there as it hits them");
      for (auto& w : PG.guess) w.at -= 4; resets = 0; PwTheirs(NowSec(), 0.01f); check(PG.guess.empty() && resets == 1 && g_pwDrawn.size() == n0 + 4 && PG.theirs.size() == 2, "3212: one their game never counted (armour): taken off again, the others stay");
      { PvWeapon w; w.waitRoot = {0, 0, 0}, w.waitTip = {0, 0, 0.3f}; const size_t n = g_pwDrawn.size(); BladeLine(w, {200, 0.7f, 79.7f, 0, 0, 0, 1}, 1, {200, 0.7f, 79.85f}, NowSec()); const bool none = g_pwDrawn.size() == n; w.waitWide = 0.03f; BladeLine(w, {200, 0.7f, 79.7f, 0, 0, 0, 1}, 1, {200, 0.7f, 79.85f}, NowSec()); check(none && g_pwDrawn.size() == n + 1 && last().line && last().dmg > 0.1f, "3706: a stab the game didn't let in leaves its wound on them too (138)"); PG.guess.clear(); }
      GoreBlade c; double n1 = NowSec(); const size_t n2 = g_pwDrawn.size(); auto stab = [&](float z, int k) { for (int i = 0; i < k; i++) GoreCut(c, 1, {200, 0.7f, z}, {200, 0.7f, z + 0.3f}, 0.03f, {200, 0.7f, 79.85f}, n1 += 0.011); };
      stab(79.6f, 1); const size_t first = g_pwDrawn.size() - n2; stab(79.6f, 40); const size_t still = g_pwDrawn.size() - n2; for (int i = 1; i <= 20; i++) stab(79.6f + 0.005f * i, 1); const size_t deep_ = g_pwDrawn.size() - n2; printf("  (a stab: %zu, held %zu, 10 cm on %zu)\n", first, still, deep_);
      check(first == 1 && still == 1 && deep_ >= 4 && deep_ <= 6 && last().line && fabsf(last().dmg - 0.2f) < 0.06f && fabsf(last().r - 0.08f) < 0.001f && fabsf(last().b.z - last().a.z - 0.3f) < 0.01f, "3213: a blade in them draws along itself every 2 cm it moves, held still it doesn't");
      word(PWK_BLADE, g_who); check(PG.guess.empty() && PG.theirs.size() == 2 + deep_, "3214: ...and one word of theirs is good for the whole cut");
      check(PvpStabAmount(30, 1.5f) >= 20 && PvpStabAmount(30, 9) <= 34 && PvpStabAmount(45, 15) <= 50 && PvpShotTimes(500) > 1.05f * PvpLess(0.55f) && fabsf(PvpShotTimes(1900) - 0.9f * PvpLess(0.55f)) < 0.01f, "3215: a stab is worth a quarter to a half of them, by the blade, not by how fast it seemed; a pistol's bullet a little more than its number, a rifle's a little less (PVPWEAK_OFF, PVPMILD_OFF)");
      il2cpp_runtime_invoke = inv; PG = pgWas; PW = pw2; WD = wd2; g_pwDrawn.clear(); g_pvf.shots.clear(); g_pvf.blows.clear(); }
    // ==== off again ====
    g_pvf.shots.clear(), g_pvf.blows.clear(); PvpSet(false); check(!raw(0.01f, 300, 3, 1, 0) && !rawBlow(20, 5, 0, 0), "2532: you switch it off: nothing of theirs hurts you from that moment, whatever their game sends");
    frame(2); check(!shapes() && !(FLD(mgr, PVO_MASK, uint32_t) & bit), "2533: ...and bullets don't see them any more"); PvpSet(true); frame(2); const bool again = shapes() == 6;
    g_dog.visible = false; frame(2); const bool gone = !shapes(); g_dog.visible = true; frame(2); check(again && gone && shapes() == 6, "2534: they aren't here (another place, bursting): nothing to hit; they're back: there");
    M.inSession = 6; frame(2); check(!PvpOn() && !shapes(), "2535: their game started anew: off there, until they say so again"); say({78, 0, 1}); frame(2); check(PvpOn() && shapes() == 6, "2536: ...and on");
    PvpUnmake(); PF.makeAt = 0; g_pvf.noStrip = true; frame(2); check(!shapes() && !PF.made, "2537: what would hurt you can't be taken off the copy: then there's none"); g_pvf.noStrip = false;
    g_cfg.mode = Config::OFF; frame(2); check(!PV.mine && !PF.theirs, "2538: out of the lobby: off for the next one");
    FX.soundOk = fxWas; g_localPressed = pressedWas; PvpUnmake(); PV = pvWas; PW = pwWas; WD = wdWas; R = rWas; g_dog = dogWas; g_cfg.mode = cfgWas; g_netPlayer = playerWas; U.mPlayerHead = headWas; M.out = outWas; H = hWas; g_net = netWas; U.colliderType = idWas; E.peerSession = peerWas; M.inSession = inWas; g_netLevel = levelWas; g_haveRemote = haveWas; g_hitLayerOk = hitWas; g_lastRecv = recvWas;
    g_here = hereWas; g_remote = remoteWas; g_myDeath = deathWas; orig_Distribute = distWas; il2cpp_field_static_get_value = getWas; il2cpp_runtime_invoke = g_pvWas;
}
