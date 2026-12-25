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
    PV = std::remove_reference<decltype(PV)>::type(); PV.tried = PV.ok = PV.blows = true; g_hitLayerOk = true;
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
        check(amount > 44 && amount < 52 && !who && col && near(d, {0, 0, 6}, 0.6f) && near(n, {0, 0, -6}, 0.6f) && fabsf(p.x - 100) < 0.3f && fabsf(p.z - 50) < 0.3f, "2514: ...worth the weapon's own number and how fast it was, on their body, the way it went");
    } else check(false, "2514: ...worth the weapon's own number");
    g_pvf.blows.clear(); swing({200.05f, 0.3f, 79.6f}, {0, 0, 0.5f}, 60); check(g_pvf.blows.empty(), "2515: laid against them slowly: no blow");
    swing({205, 0.3f, 79.3f}, {0, 0, 6}, 25); check(g_pvf.blows.empty(), "2516: swung past them: none");
    st->go->pos = {200.05f, 0.3f, 79}; for (int i = 0; i < 30; i++) { for (auto* b : bone) b->pos.z -= 0.011f * 3; frame(); give(); } check(g_pvf.blows.size() == 1, "2517: they run into your blade: that counts as well"); for (auto* b : bone) b->pos.z = 80; g_pvf.blows.clear(); swing({205, 0, 79}, {0, 0, 0}, 40);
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
      check(PvpEdge(10, 1) == 30 && PvpEdge(40, 1) == 40 && PvpEdge(10, kPvHead) == 45, "2750: a knife is worth more than a Sosig's swing with it, most on the head (PVPCUT_OFF)");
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
        const float bx = bone[1]->pos.x; bone[1]->pos.x += 0.1f; frame(); const bool along = fabsf(hand->pos.x - 200.1f) < 0.01f && fabsf(hand->pos.z - 79.82f) < 0.01f; want.x += 0.6f; frame(); net(); check(along && !g_touch[1].on && frozen == 4 && sent.size() == 1 && !sent[0][3], "2758: ...it goes along with them; pulled too far away it's off, and as free as it was"); bone[1]->pos.x = bx;
        hand->pos = {200, 1.5f, 79.82f}; want = hand->pos; grip = false; frame(12); grip = true; frame(); const bool face = g_touch[1].on && g_touch[1].part == kPvHead; grip = false; frame(12); hand->pos = {hands[1]->pos.x, 1, hands[1]->pos.z + 0.05f}; want = hand->pos; frame(); grip = true; frame(); check(face && g_touch[1].on && g_touch[1].part == kPvRight, "2759: ...by the head as well, and hand in hand"); grip = false; frame(); check(!g_touch[1].on && frozen == 4, "2760: opened: it's off");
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
      g_pvf.blows.clear(); swing({200, 0.3f, 79.4f}, {0, 0, 4}, 9); cut((FObj*)(Il2CppObject*)PF.flesh[0]); st->go->pos.z = 79.86f; walk(0, 60); const size_t in1 = g_pvf.blows.size(); float worth = 0; if (in1) memcpy(&worth, g_pvf.blows[0].data(), 4); check(in1 == 1 && worth > 30, "3115: a blade the game lets into them: one blow, for as long as it sticks in there");
      FObj* had = cut((FObj*)(Il2CppObject*)PF.flesh[0]); g_dog.visible = false; { FleshGone(); } check(ended == 1 && endedCut == had, "3116: before their body is hidden or jumps, a blade in it is let go of: nothing is flung"); g_dog.visible = true; frame(2); cut(nullptr);
      FObj* other = New(&kVrb, "a Sosig's"); cut(other); swing({205, 0, 79}, {0, 0, 0}, 40); FleshGone(); check(ended == 1, "3117: ...one in a Sosig stays"); cut(nullptr); check(g_metSaid.n >= 1 && g_metSaid.cut && g_metSaid.speed > 3, "3204: the log says of it: it came fast and went in"); swing({200, 0.3f, 79}, {0, 0, 0}, 40);
      g_pvf.blows.clear(); swing({200, 0.3f, 79.45f}, {0, 0, 4}, 9); st->go->pos.z = 79.83f; walk(0, 40); float flat = 0; const size_t on1 = g_pvf.blows.size(); if (on1) memcpy(&flat, g_pvf.blows[0].data(), 4); printf("  (went in: %.0f, laid flat: %zu of %.0f)\n", worth, on1, flat); check(on1 == 1 && flat > 0 && flat <= worth, "3118: an edge that hits them and doesn't go in: a blow like a club's");
      i3.heldLocal = false; { const int n0 = g_metSaid.n; swing({205, 0, 79}, {0, 0, 0}, 330); check(g_metSaid.n == n0 + 1 && !g_metSaid.cut && g_metSaid.speed > 3, "3205: ...and of the flat one, once: it stayed out"); } check(!(meets[shape] & flesh) && g_fleshMeets.empty(), "3119: let go of: three seconds later it's like anything that lies about");
      st->go->comps.pop_back(); g_net.clear(); g_dog.physics = physWas, g_dog.shapes = shapesWas; PvpUnmake(); PF.makeAt = 0; for (auto& b : g_dog.boneRb) b = nullptr; g_dog.rbHead = nullptr;
      il2cpp_runtime_invoke = inv; FL = flWas; BL = blWas; HB = hbWas; g_mSetParent = parWas; U.mSetLocalScale = scWas; H.transformType = trT; g_pvf.blows.clear(); frame(3); net(); }
    // ==== what you do to them is drawn here at once (pvpgore.inc, 138) ====
    if (GoreOn()) { const auto pw2 = PW; const auto wd2 = WD; auto pgWas = PG; static FObj* skin; skin = New(&kRend); FLD(skin, PWO_ON, bool) = true; FLD(skin, PWO_MAP, void*) = skin; static int resets; resets = 0; auto inv = il2cpp_runtime_invoke; static decltype(inv) before; before = inv;
      PW.offOn = PWO_ON, PW.offMap = PWO_MAP, PW.mReset = MI(2681); WD.mAdd = MI(PwfAdd), WD.mLine = MI(PwfLine); il2cpp_runtime_invoke = [](const MethodInfo* m, void* s, void** a, Il2CppObject** e) -> Il2CppObject* { if (m == PW.mReset) { *e = nullptr; resets++; return nullptr; } return before(m, s, a, e); };
      PG = PwFriend(); PG.skin.rend = il2cpp_gchandle_new((Il2CppObject*)skin, false); PG.peer = E.peerSession; PG.dog = g_dog.handle; g_dog.visible = true; stand(); frame(2); g_pwDrawn.clear(); auto last = [&]() { return g_pwDrawn.empty() ? PwDraw{} : g_pwDrawn.back(); };
      const GoreSize nine = GoreOfShot(0.008f, 350, 490, 1.5f, false), ak = GoreOfShot(0.0079f, 700, 1935, 1.5f, false), buck = GoreOfShot(0.0315f, 400, 2520, 1.5f, false); printf("  (a pistol's mark %.0f mm, %.1f strong; a rifle's %.0f, %.1f; buckshot %.0f, %.1f)\n", nine.r * 1000, nine.strong, ak.r * 1000, ak.strong, buck.r * 1000, buck.strong);
      check(nine.r > 0.045f && nine.strong > 0.8f && ak.r > nine.r && ak.strong > 1.5f && buck.r > 0.12f && buck.r < 0.3f && GoreOfShot(5, 5000, 1e7f, 100, true).r <= 0.3f && GoreOfShot(5, 5000, 1e7f, 100, true).strong <= 4, "3207: a bullet's mark is as big as on a Sosig, and never beyond bounds");
      { PvArr one[2] = {{nullptr, 1, 2}, {nullptr, 0, 0}}; std::vector<PvfEvent> e = {shot(mine, id(1), {200, 0.7f, 79.85f}, {0, 0, 400})}; one[0].p = (char*)e.data(); hk_Distribute({(char*)one, 2, 2}, nullptr); net(); }
      check(g_pwDrawn.size() == 1 && last().on == skin && last().line && last().b.z - last().a.z > 0.2f && last().r > 0.03f && last().dmg == last().deform && last().dmg > 0.5f && PG.guess.size() == 1, "3208: your bullet's hole is on them before their game has answered, and out behind (PVPGORE_OFF)");
      auto word = [&](uint8_t kind, int by) { PlayerWound w; w.kind = kind, w.by = (int8_t)by, w.part = w.partB = 1, w.a = w.b = {0, 0, -0.15f}, w.r = 0.05f, w.dmg = w.deform = 1; Wr m; m.u8(74), m.u8(0), m.u8(1); PwPut(m, w, false); OnPlayerWounds(m.s); PwTheirs(NowSec(), 0.01f); };
      const size_t n0 = g_pwDrawn.size(); word(PWK_SHOT, g_who); check(g_pwDrawn.size() == n0 && PG.guess.empty() && PG.theirs.size() == 1, "3209: their game says it was you: it isn't drawn a second time"); word(PWK_SHOT, 0); check(g_pwDrawn.size() == n0 + 1 && PG.theirs.size() == 2, "3210: ...somebody else's is drawn when it's told, as ever");
      PvpTellBlow(2, false, {200, 1.1f, 79.85f}, {0, 0, 8}, 45); net(); check(g_pwDrawn.size() == n0 + 2 && last().dmg == 0 && last().deform > 1 && last().r == 0.1f, "3211: a club's dent is there as it hits them");
      for (auto& w : PG.guess) w.at -= 4; resets = 0; PwTheirs(NowSec(), 0.01f); check(PG.guess.empty() && resets == 1 && g_pwDrawn.size() == n0 + 4 && PG.theirs.size() == 2, "3212: one their game never counted (armour): taken off again, the others stay");
      GoreBlade c; double n1 = NowSec(); const size_t n2 = g_pwDrawn.size(); auto stab = [&](float z, int k) { for (int i = 0; i < k; i++) GoreCut(c, 1, {200, 0.7f, z}, {200, 0.7f, z + 0.3f}, 0.03f, {200, 0.7f, 79.85f}, n1 += 0.011); };
      stab(79.6f, 1); const size_t first = g_pwDrawn.size() - n2; stab(79.6f, 40); const size_t still = g_pwDrawn.size() - n2; for (int i = 1; i <= 20; i++) stab(79.6f + 0.005f * i, 1); const size_t deep_ = g_pwDrawn.size() - n2; printf("  (a stab: %zu, held %zu, 10 cm on %zu)\n", first, still, deep_);
      check(first == 1 && still == 1 && deep_ >= 4 && deep_ <= 6 && last().line && fabsf(last().dmg - 0.2f) < 0.06f && fabsf(last().r - 0.08f) < 0.001f && fabsf(last().b.z - last().a.z - 0.3f) < 0.01f, "3213: a blade in them draws along itself every 2 cm it moves, held still it doesn't");
      word(PWK_BLADE, g_who); check(PG.guess.empty() && PG.theirs.size() == 2 + deep_, "3214: ...and one word of theirs is good for the whole cut");
      check(PvpStabAmount(30, 1.5f) >= 40 && PvpStabAmount(60, 6) >= 72 && PvpShotTimes(500) > 1.5f && fabsf(PvpShotTimes(1900) - 1.3f) < 0.01f, "3215: a stab counts nearly all of the blade, however slow; a pistol's bullet half as much again (PVPWEAK_OFF)");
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
