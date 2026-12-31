// ==== whoever dies falls, and only then bursts ====
// Until 0.71 the friend's body burst in the moment they died
// It never lives
static const double kCorpseLies = 12.0;
static const int kCorpsesMost = 6;
struct Corpse {
    GcHandle go = 0, body = 0, link[4] = {}, tr[4] = {};
    std::vector<GcHandle> clothes;
    double at = 0, till = 0;
    int step = 0, next = 0;    // step 0: made, 1: let go of, 2: bursting, 3: gone in a moment
    uint32_t scene = 0;
    int joint = -1;            // cut through there (1 to 3: between that part and the one under it)
    int whose = 0;             // their number
    Vec3 v[4] = {}, w[4] = {}; // how fast each part was, and turned
    uint32_t id = 0;           // the number it has in every game, 0: not yet
    int unheard = 0;           // (whoever numbered it) the slots that haven't said that they have it
    double toldAt = 0;
    bool skewered = false;     // a blade of yours is in it
    bool how = false;          // what they said of how they died is in v already
    int hands[2] = {-1, -1};   // your hands were on this part of them
    std::vector<std::pair<uint32_t, int>> blades;  // ...and blades of these things of yours in that one
    std::vector<PlayerWound> wounds;               // still to be drawn on it
    int threw = 0, clothLooks = 0;                 // its own update; the clothes still to be told of the wounds
    double clothAt = 0;
};
static std::vector<Corpse> g_corpses;
// How somebody died, by their own word
struct DiedHow { double at = -1e9; Vec3 v = {}; int part = -1; Vec3 j = {}, l = {}; };  // m/s; the part last hit, its momentum (kg m/s), where on that part
static DiedHow g_diedHow[kMaxPlayers];
static std::vector<uint32_t> g_corpseIds;  // all that were here
static bool CorpseBothOn() { return PieceOn("CORPSEBOTH_OFF"); }
static struct {
    bool tried = false, ok = false;
    Il2CppObject *sosigType = nullptr, *bodyType = nullptr, *brainType = nullptr, *legsType = nullptr, *handsType = nullptr, *navType = nullptr, *skelType = nullptr;
    const MethodInfo *mStats = nullptr, *mLinkStats = nullptr, *mState = nullptr, *mTransfer = nullptr, *mOwn = nullptr, *mPush = nullptr, *mIn = nullptr, *mSetDef = nullptr;
    Il2CppObject* matType = nullptr;
    size_t offCol = 0, offStats = 0, offLinkStats = 0, offProfile = 0, offHasMustard = 0, offRend = 0, offMesh = 0, offSkel = 0, offLinkRb = 0;
} CO;
static struct LastHit { int part = -1; Vec3 v = {}; double at = -1e9; int joint = -1; double cutAt = -1e9; } g_lastHitOf[kMaxPlayers];  // yours on each friend: what it falls by
static void CorpseHit(int part, Vec3 v) { LastHit& h = g_lastHitOf[g_who]; h.part = part > 3 ? 2 : part, h.v = HrMost(v, 5.f), h.at = NowSec(); }  // v: m/s it gives that part
// A blade that takes a Sosig's limbs off and kills a friend cuts the body that falls in two, there where it went through
static void CorpseCut(int part, Vec3 at, bool severs) {
    if (!severs || part < 0 || part > 3 || !Alive(g_dog.skelBones[part])) return;
    const float up = PwInto(g_dog.skelBones[part], at).y;
    const int joint = up > 0 ? part + 1 : part;
    if (joint < 1 || joint > 3) return;
    g_lastHitOf[g_who].joint = joint, g_lastHitOf[g_who].cutAt = NowSec();
}

static struct { int whose = -1, joint = -1; double at = -1e9; } g_cutTold;
static bool CorpsesOn() { return PieceOn("RAGDOLL_OFF"); }
static void CorpseResolve() {
    if (CO.tried) return;
    CO.tried = true;
    Il2CppClass *Sg = FindClass("Footlong", "Sosig"), *B = FindClass("Footlong.AI", "SosigBody"), *Br = FindClass("Footlong.AI", "SosigBrain"), *Lo = FindClass("Footlong.AI", "SosigLocomotor"),
                *Hd = FindClass("Footlong", "SosigHands"), *Nav = FindClass("UnityEngine.AI", "NavMeshAgent"), *St = FindClass("Footlong.Content", "SosigStatsProfile"), *Ls = FindClass("Footlong.Content", "SosigLinkStatsProfile"),
                *Dr = FindClass("Footlong", "SosigDamageRenderer"), *Sk = FindClass("Footlong", "SosigSkinner");
    if (Sg) CO.sosigType = TypeObj(Sg), CO.offStats = FieldOff(Sg, "stats"), CO.offLinkStats = FieldOff(Sg, "linkStats"), CO.offProfile = FieldOff(Sg, "profile");
    if (B) CO.bodyType = TypeObj(B), CO.mState = FindMethod(B, "SetBodyState", 1), CO.offHasMustard = FieldOff(B, "hasMustard"), CO.offRend = FieldOff(B, "damageRenderer"), CO.offMesh = FieldOff(B, "bodyRenderer"), CO.offSkel = FieldOff(B, "skeleton");
    if (Br) CO.brainType = TypeObj(Br);
    if (H.Rigidbody) CO.mPush = FindMethod(H.Rigidbody, "AddForceAtPosition", 3);
    if (S.SosigLink) CO.mIn = FindMethod(S.SosigLink, "get_Interactable", 0), CO.offCol = FieldOff(S.SosigLink, "collider");
    if (Il2CppClass* Sm = FindClass("Footlong", "SurfaceMaterial")) CO.matType = TypeObj(Sm), CO.mSetDef = FindMethod(Sm, "set_Def", 1);
    if (Lo) CO.legsType = TypeObj(Lo);
    if (Hd) CO.handsType = TypeObj(Hd);
    if (Nav) CO.navType = TypeObj(Nav);
    if (St) CO.mStats = FindMethod(St, "get_Default", 0);
    if (Ls) CO.mLinkStats = FindMethod(Ls, "get_Default", 0);
    if (Dr) CO.mTransfer = FindMethod(Dr, "Transfer", 2);
    if (Sk) CO.mOwn = FindMethod(Sk, "set_Body", 1);
    CO.ok = CO.sosigType && CO.bodyType && CO.mState && CO.offStats && CO.offLinkStats && CO.offProfile && CO.mStats && CO.mLinkStats && CO.offSkel && NA.mSpawnItem && S.mBallistic && S.mExplode && S.offBodyLinks && S.offLinkIndex && S.offLinkVrb &&
            FL.offLocal && H.mBehaviourEnabled && H.mRbSetPos && H.mRbSetRot && H.mRbLinVel && H.mRbAngVel;
    LOG("whoever dies falls as a real Sosig before they burst: %s (167)", !CO.ok ? "something missing, they burst at once" : CorpsesOn() ? "available" : "switched off");
}
static std::string CorpseName(Il2CppObject* o) { char n[96]; ObjName(o, n, sizeof(n)); return n; }
static bool CorpseReal() { return PieceOn("CORPSEREAL_OFF"); }
static struct { bool tried = false; Il2CppObject* type = nullptr; const MethodInfo *mBegin = nullptr, *mUpdate = nullptr, *mMaxOut = nullptr, *mMaxAng = nullptr, *mPhys = nullptr, *mMeat = nullptr; size_t offVfx = 0, offMustard = 0, offSymbols = 0; GcHandle vfx = 0; } CV;
static Il2CppObject* CorpseVfx() {  // what a Sosig bursts into: from any that's about, else from what's loaded
    if (!CV.tried) {
        CV.tried = true;
        Il2CppClass *V = FindClass("Footlong", "SosigVFX"), *B = FindClass("Footlong.AI", "SosigBody");
        if (V) CV.type = TypeObj(V), CV.mBegin = FindMethod(V, "BeginLoadingAllPrefabs", 0);
        if (B) CV.mPhys = FindMethod(B, "BodyPhysics", 0), CV.mMeat = FindMethod(B, "get_PlayerHasMuscleMeat", 0);
        if (B) CV.mUpdate = FindMethod(B, "OnUpdate", 0), CV.offVfx = FieldOff(B, "_vfx"), CV.offMustard = FieldOff(B, "mustard"), CV.offSymbols = FieldOff(B, "showStatusSymbols");
        if (H.Rigidbody) CV.mMaxOut = FindMethod(H.Rigidbody, "set_maxDepenetrationVelocity", 1), CV.mMaxAng = FindMethod(H.Rigidbody, "set_maxAngularVelocity", 1);
    }
    if (!CV.mBegin || !CV.offVfx) return nullptr;
    if (Il2CppObject* v = CV.vfx ? il2cpp_gchandle_get_target(CV.vfx) : nullptr; UAlive(v)) return v;
    Il2CppObject* found = nullptr;
    int best = 0;
    std::string all;
    for (auto& e : g_enemies) if (Il2CppObject *b = !found && !e.fallen && Alive(e.sosig) ? SosigBodyOf(e.sosig) : nullptr, *v = UAlive(b) ? RefAt(b, CV.offVfx) : nullptr; UAlive(v)) found = v;
    if (!found && H.mFindAll && MethodPtr(H.mFindAll)) {
        void* arr = ((void* (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mFindAll))(CV.type, H.mFindAll);
        for (uint32_t i = 0, n = arr ? il2cpp_array_length(arr) : 0; i < n; i++) if (Il2CppObject* v = (Il2CppObject*)ArrayAt(arr, i); UAlive(v)) {
            const std::string name = CorpseName(v);  // [R] there's one called NoMustard too, for those that have none
            const int is = name.find("NoMus") != std::string::npos ? 1 : name.find("onfetti") != std::string::npos ? 2 : name.find("ustard") != std::string::npos ? 4 : 3;
            if (is > best) best = is, found = v;
            if (all.size() < 200) all += (all.empty() ? "" : ", ") + name;
        }
    }
    FreeHandle(CV.vfx);
    if (found) CV.vfx = il2cpp_gchandle_new(found, false);
    LOG("what a dead player bursts into: %s (167)%s%s", found ? CorpseName(found).c_str() : "NOT FOUND, only the sound", all.empty() ? "" : "; there are: ", all.c_str());
    return found;
}
static Il2CppObject* CorpseObj(GcHandle h) { return h ? il2cpp_gchandle_get_target(h) : nullptr; }
static Il2CppObject* CorpseBodyOf(Il2CppObject* link) {
    Il2CppObject* v = UAlive(link) ? RefAt(link, S.offLinkVrb) : nullptr;
    return UAlive(v) ? VrbBody(v) : nullptr;
}
static void CorpseForget(Corpse& c) {  // out of the level's Sosigs
    for (size_t i = g_enemies.size(); i-- > 0 && c.id;) if (EnemyInfo& e = g_enemies[i]; e.fallen && e.netId == c.id) {
        if (e.handle) il2cpp_gchandle_free(e.handle);
        if (e.rends) il2cpp_gchandle_free(e.rends);
        g_enemies.erase(g_enemies.begin() + (long)i);
    }
}
static void CorpseEnd(Corpse& c) {
    CorpseForget(c);
    c.blades.clear();
    for (GcHandle h : c.clothes) {
        if (Il2CppObject* o = CorpseObj(h); Alive(o)) DestroyObj(o);
        il2cpp_gchandle_free(h);
    }
    c.clothes.clear();
    if (Il2CppObject* go = CorpseObj(c.go); Alive(go)) DestroyObj(go);
    for (GcHandle* h : {&c.go, &c.body, &c.link[0], &c.link[1], &c.link[2], &c.link[3], &c.tr[0], &c.tr[1], &c.tr[2], &c.tr[3]}) if (*h) il2cpp_gchandle_free(*h), *h = 0;
}
static void CorpseOff(Il2CppObject* go, Il2CppObject* type) {
    if (Il2CppObject* c = type ? GetComponent(go, type) : nullptr; UAlive(c)) SetOn(H.mBehaviourEnabled, c, false);
}
static bool CorpseNumbered(Corpse& c, uint32_t id) {  // from now on it's the same body in every game
    Il2CppObject *go = CorpseObj(c.go), *sosig = UAlive(go) ? GetComponent(go, CO.sosigType) : nullptr;
    if (!id || c.id || !S.enemyOk || !UAlive(sosig)) return false;
    c.id = id;
    if (g_corpseIds.size() > 40) g_corpseIds.erase(g_corpseIds.begin());
    g_corpseIds.push_back(id);
    EnemyInfo e = {};
    e.sosig = sosig, e.handle = il2cpp_gchandle_new(sosig, false), e.netId = id;
    e.seen = e.diedAt = NowSec(), e.late = e.fallen = e.deadSent = e.based = true;  // dead already, and nobody is told that: it's no kill
    e.spawnPos = GetPos(CallObj0(H.mCompTransform, sosig));
    g_enemies.push_back(e);
    return true;
}
struct CorpseSeed { Vec3 pos[4]; Quat rot[4]; Vec3 v[4] = {}, w[4] = {}; int whose = 0, joint = -1; double left = 0; bool me = false; };  // lowest part first
static Corpse* CorpseBuild(const CorpseSeed& d) {
    CorpseResolve();
    if (!CO.ok || !CorpsesOn()) return nullptr;
    Il2CppObject* def = FindItemDefQuiet(Fnv("Normal"));
    if (!UAlive(def)) return nullptr;
    Corpse c;
    c.at = NowSec(), c.till = c.at + (d.left > 0 ? d.left : PieceOn("CORPSEBOTH_OFF") ? kCorpseLies : 8.0), c.scene = g_myScene, c.whose = d.whose, c.joint = d.joint;
    Vec3 at = VAdd(d.pos[0], QRot(d.rot[0], {0, 1, 0}), -(g_dog.firstY > 0.01f ? g_dog.firstY : 0.3f));
    Quat yaw = YawQuat(QYaw(d.rot[3]));
    void* a[3] = {def, &at, &yaw};
    Il2CppObject* go = SafeInvoke(NA.mSpawnItem, nullptr, a, "a body for who died");
    Il2CppObject *sosig = UAlive(go) ? GetComponent(go, CO.sosigType) : nullptr, *body = UAlive(go) ? GetComponent(go, CO.bodyType) : nullptr;
    if (!UAlive(sosig) || !UAlive(body)) {
        if (UAlive(go)) DestroyObj(go);
        CO.ok = false;
        LOG("the game's own body item isn't a Sosig here: they burst at once, as before (167)");
        return nullptr;
    }
    SetOn(H.mBehaviourEnabled, sosig, false);  // before its Start: nothing of it ever runs
    for (Il2CppObject* t : {CO.brainType, CO.legsType, CO.navType}) CorpseOff(go, t);
    if (S.offSosigBody && !UAlive(RefAt(sosig, S.offSosigBody))) StoreRef(sosig, (char*)sosig + S.offSosigBody, body);
    if (Il2CppObject* s = SafeInvoke(CO.mStats, nullptr, nullptr, "a Sosig's usual numbers"); UAlive(s)) StoreRef(sosig, (char*)sosig + CO.offStats, s);
    if (Il2CppObject* s = SafeInvoke(CO.mLinkStats, nullptr, nullptr, "a Sosig's usual numbers"); UAlive(s)) StoreRef(sosig, (char*)sosig + CO.offLinkStats, s);
    if (S.profileType && H.mFindAll) {
        void* arr = ((void* (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mFindAll))(S.profileType, H.mFindAll);
        for (uint32_t i = 0, n = arr ? il2cpp_array_length(arr) : 0; i < n; i++)
            if (Il2CppObject* p = (Il2CppObject*)ArrayAt(arr, i); UAlive(p)) { StoreRef(sosig, (char*)sosig + CO.offProfile, p); break; }
    }
    if (CO.offHasMustard) *(bool*)((char*)body + CO.offHasMustard) = false;
    c.go = il2cpp_gchandle_new(go, false), c.body = il2cpp_gchandle_new(body, false);
    if (Il2CppObject* v = CorpseReal() ? CorpseVfx() : nullptr; UAlive(v)) {
        StoreRef(body, (char*)body + CV.offVfx, v);
        SafeCall(CV.mBegin, v, nullptr, "what a dead player bursts into");
        if (CV.offSymbols) *(bool*)((char*)body + CV.offSymbols) = false;
    }
    int parts = 0;
    for (int i = 0; i < 4; i++) {
        Il2CppObject *l = LinkByIndex(body, (uint32_t)i), *rb = CorpseBodyOf(l), *tr = UAlive(l) ? CallObj0(H.mCompTransform, l) : nullptr;
        if (!UAlive(rb) || !UAlive(tr)) continue;
        SetPosRot(tr, d.pos[i], d.rot[i]);
        ((void (*)(Il2CppObject*, Quat, const MethodInfo*))MethodPtr(H.mRbSetRot))(rb, d.rot[i], H.mRbSetRot);
        ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(H.mRbSetPos))(rb, d.pos[i], H.mRbSetPos);
        c.link[i] = il2cpp_gchandle_new(l, false), c.tr[i] = il2cpp_gchandle_new(tr, false), parts++;
        c.v[i] = d.v[i], c.w[i] = d.w[i];
        if (CorpseReal()) {
            float out = 1.5f, ang = 18.f;
            void *ao[1] = {&out}, *aa[1] = {&ang};
            if (CV.mMaxOut) SafeCall(CV.mMaxOut, rb, ao, "a dead player's part");
            if (CV.mMaxAng) SafeCall(CV.mMaxAng, rb, aa, "a dead player's part");
        }
    }
    if (parts < 4) return CorpseEnd(c), nullptr;
    // their look: skin, wounds, clothes (yourself: what you wear; your wounds come with the word of whoever saw you fall)
    Il2CppObject *mesh = CO.offMesh ? RefAt(body, CO.offMesh) : nullptr, *wounds = CO.offRend ? RefAt(body, CO.offRend) : nullptr, *theirs = !d.me && PG.skin.rend ? CorpseObj(PG.skin.rend) : nullptr;
    if (UAlive(theirs) && UAlive(wounds) && CO.mTransfer && PW.offMap && RefAt(theirs, PW.offMap)) {
        bool reuse = false;
        void* ta[2] = {wounds, &reuse};
        SafeCall(CO.mTransfer, theirs, ta, "their wounds go with the body");
    }
    uint32_t wear[9] = {};
    if (d.me) { if (UAlive(g_netPlayer)) WornHashes(g_netPlayer, wear); }
    else for (int i = 0; i < WEAR_SLOTS && i < 9; i++) wear[i] = g_worn[i].hash;
    Il2CppObject* skeleton = RefAt(body, CO.offSkel);
    Il2CppObject* bones[4];
    for (int i = 0; i < 4; i++) bones[i] = CorpseObj(c.tr[i]);
    const int layer = H.mGetLayer && UAlive(mesh) ? GetLayer(CallObj0(H.mCompGameObject, mesh)) : -1;
    for (int i = 0; i < WEAR_SLOTS && AV.dressOk && UAlive(skeleton); i++) {
        if (i == 6 || i == 7 || wear[i] <= 1) continue;
        Worn w;
        w.hash = 0, w.retry = 0;
        PutOnBody(w, i, wear[i], skeleton, layer, CallObj0(U.mGoGetTransform, go), bones);
        // they belong to this body now
        for (GcHandle h : w.parts)
            if (Il2CppObject *o = CorpseObj(h), *sk = UAlive(o) ? GetComponent(o, AV.skinnerType) : nullptr; UAlive(sk) && CO.mOwn) {
                void* oa[1] = {body};
                SafeCall(CO.mOwn, sk, oa, "clothes on a dead player");
            }
        c.clothes.insert(c.clothes.end(), w.parts.begin(), w.parts.end());
    }
    c.clothLooks = c.clothes.empty() || !CorpseReal() ? 0 : 20;
    while (g_corpses.size() >= (size_t)kCorpsesMost) CorpseEnd(g_corpses.front()), g_corpses.erase(g_corpses.begin());
    g_corpses.push_back(std::move(c));
    return &g_corpses.back();
}
// ==== how they went, and what hit them last ====
static void CorpsePush(Corpse& c, const DiedHow& how) {  // the last hit, as the game gives it to a Sosig: an impulse at its place
    if (how.part < 0 || how.part > 3 || Len2(how.j) < 0.01f) return;
    Il2CppObject *tr = CorpseObj(c.tr[how.part]), *rb = CorpseBodyOf(CorpseObj(c.link[how.part]));
    if (!UAlive(tr) || !UAlive(rb)) return;
    Vec3 j = how.j, at = OutOfPose(ReadPose(tr), how.l);
    if (!CO.mPush) return void(RbSetVec(H.mRbLinVel, rb, VAdd(RbVec(H.mRbGetLin, rb), j, 0.05f)));
    int impulse = 1;
    void* a[3] = {&j, &at, &impulse};
    SafeCall(CO.mPush, rb, a, "the last hit on a dead player");
}
// nobody stands perfectly still, but a drawn body may: straight up and at rest it stayed standing on its round end for seconds [R]
static void CorpseBuckle(Corpse& c, Vec3 push, Quat yaw, float share) {
    const Vec3 fwd = QRot(yaw, {0, 0, 1}), side = QRot(yaw, {1, 0, 0});
    const float lean = ((float)rand() / (float)RAND_MAX - 0.5f) * 1.4f;
    const Vec3 went = {push.x + 10 * c.v[3].x, 0, push.z + 10 * c.v[3].z};
    const Vec3 to = Len2(went) > 1.f ? VNorm(went) : VNorm(VAdd({-fwd.x, 0, -fwd.z}, side, lean));
    static const float kBuckle[4] = {-0.5f, -0.9f, 0.6f, 1.5f};  // m/s, lowest first: the hips give way, the head goes over
    for (int i = 0; i < 4; i++) c.v[i] = VAdd(c.v[i], to, kBuckle[i] * share);
}
static float CorpseStill(const Corpse& c) { return fmaxf(0.25f, 1.f - sqrtf(Len2({c.v[3].x, 0, c.v[3].z})) / 2.f); }
static bool HowOn() { return PieceOn("CORPSEHOW_OFF"); }

// ==== your hand on them, a blade in them ====
static Pin g_cutDef;  // what the living body's hit shapes are made of: the game lets blades into that
static void CorpseHeld(Corpse& c) {  // in the moment they die, before the living body is gone
    if (!PieceOn("CORPSEHOLD_OFF")) return;
    for (int h = 0; h < 2; h++) if (TouchHold& t = g_touch[h]; t.on && t.who == g_who && t.part >= 0 && t.part <= 3) c.hands[h] = t.part, TouchEnd(h, "they died: your hand goes on to their body");
    for (auto& n : g_net) {
        if (!n.mine || !UAlive(n.key) || !PF.real || !BL.type) continue;
        void* arr = MeleeOf(n.key, BL.type);
        for (uint32_t i = 0, k = arr ? il2cpp_array_length(arr) : 0; i < k && i < 8; i++) {
            Il2CppObject *b = (Il2CppObject*)ArrayAt(arr, i), *cuts = UAlive(b) ? RefAt(b, BL.offCutting) : nullptr;
            int many = 0;
            ListAt(cuts, 0, &many);
            for (int j = 0; j < many && j < 8; j++) if (Il2CppObject* cut = ListAt(cuts, j, &many); cut)
                if (const int part = FleshPart(PF.flesh, RefAt(cut, BL.offBody)); part >= 0) {
                    c.blades.push_back({n.id, part});
                    Il2CppObject *m = CO.matType && UAlive(PF.shape[part]) ? GetComponent(PF.shape[part], CO.matType) : nullptr, *def = UAlive(m) && BL.mDef ? CallObj0(BL.mDef, m) : nullptr;
                    if (UAlive(def)) g_cutDef = def;
                    break;
                }
        }
    }
}
static void CorpseHoldOn(Corpse& c) {
    for (int h = 0; h < 2; h++) {
        const int part = c.hands[h];
        c.hands[h] = -1;
        Il2CppObject *l = part >= 0 ? CorpseObj(c.link[part]) : nullptr, *ih = UAlive(g_netPlayer) ? HandOf(g_netPlayer, h) : nullptr;
        if (!UAlive(l) || !UAlive(ih) || !CO.mIn || !MG.mGrab || !TouchClosed(ih) || UAlive(RefAt(ih, IT.offHoldInteractable))) continue;
        Il2CppObject *in = SafeInvoke(CO.mIn, l, nullptr, "a dead player's part"), *go = CallObj0(H.mCompGameObject, l), *gp = nullptr;
        void* arr = GG.type && UAlive(go) ? GetComponentsDeep(go, GG.type) : nullptr;
        for (uint32_t i = 0, k = arr ? il2cpp_array_length(arr) : 0; i < k && i < 8 && !gp; i++) if (Il2CppObject* x = (Il2CppObject*)ArrayAt(arr, i); UAlive(x)) gp = x;
        int input = 0;
        void* a[3] = {in, gp, &input};
        if (UAlive(in) && UAlive(gp)) SafeInvoke(MG.mGrab, ih, a, "your hand stays on who died");
        static int logs = 0;
        if (LogMore(logs, 20)) LOG("you held on to your friend as they died: your hand %s part %d of their body (167)", UAlive(RefAt(ih, IT.offHoldInteractable)) ? "still holds" : "DIDN'T get", part);
    }
    for (auto& x : c.blades) {  // [R] asked with TryStartCut, as BladeHelp does at the skin, the game said no: it's in there already
        NetItem* n = NetById(x.first);
        Il2CppObject* l = CorpseObj(c.link[x.second]);
        Il2CppObject *surf = UAlive(l) && BL.offLinkSurf ? RefAt(l, BL.offLinkSurf) : nullptr, *def = g_cutDef;
        if (UAlive(surf) && UAlive(def) && CO.mSetDef && BL.mDef && !UAlive(CallObj0(BL.mDef, surf))) {  // [R] (this body's parts don't say what they're made of, and StartCut asks)
            void* a[1] = {def};
            SafeCall(CO.mSetDef, surf, a, "what a dead player is made of");
        }
        if (n && UAlive(n->key) && BL.mEnd) {  // out of the living body first: that one is only hidden in a moment, and StickBlade takes any cut it finds for its own
            Who who(SlotOf(c.whose));
            EachCut(MeleeOf(n->key, BL.type), [&](Il2CppObject* blade, Il2CppObject* cut, Il2CppObject* body) {
                void* a[1] = {cut};
                if (FleshPart(PF.flesh, body) >= 0) SafeCall(BL.mEnd, blade, a, "a blade out of the living body");
            });
        }
        const bool in = n && n->mine && UAlive(n->key) && UAlive(l) && BL.takeOk && StickBlade(*n, l, 1);
        static int logs = 0;
        if (n && LogMore(logs, 20)) NLOG("your %s was in your friend as they died: %s part %d of their body (167)", NN(*n), in ? "it's in" : "it ISN'T in", x.second);
    }
    c.blades.clear();
}

// ==== the same one for everybody: message 65 ====
enum : uint8_t { kNmCorpse = 65, CPS_HOW = 0, CPS_LIES = 1, CPS_HAVE = 2 };
static void CorpseTell(Corpse& c) {  // to g_who
    Wr w;
    w.u8(kNmCorpse), w.u8(CPS_LIES), w.u8((uint8_t)c.whose), w.u32(c.id), w.u32(g_netLevel), w.f((float)fmax(0.5, c.till - NowSec())), w.u8((uint8_t)(c.joint + 1));
    for (int i = 0; i < 4; i++) {
        Il2CppObject *tr = CorpseObj(c.tr[i]), *rb = CorpseBodyOf(CorpseObj(c.link[i]));
        const Pose p = UAlive(tr) ? ReadPose(tr) : kNoPose;
        const Vec3 v = c.step == 0 ? c.v[i] : UAlive(rb) ? RbVec(H.mRbGetLin, rb) : Vec3{};
        for (float f : {p.px, p.py, p.pz, p.qx, p.qy, p.qz, p.qw, v.x, v.y, v.z}) w.f(f);
    }
    std::vector<PlayerWound> all;
    { Who who(SlotOf(c.whose)); if (c.whose != MyNumber()) all = PG.theirs; }
    if (all.size() > 24) all.erase(all.begin(), all.end() - 24);
    w.u8((uint8_t)all.size());
    for (auto& x : all) {
        w.u8((uint8_t)(x.part | x.partB << 3 | (x.line ? 64 : 0)));
        for (float f : {x.a.x, x.a.y, x.a.z, x.b.x, x.b.y, x.b.z, x.r, x.rb, x.dmg, x.deform}) w.f(f);
    }
    To to(g_who);
    MsgSend(w.s);
}
static void OnCorpseMsg(const std::string& msg) {  // shareditems.inc: ReadMessage
    Rd r(msg);
    r.u8();
    const uint8_t kind = r.u8();
    const double now = NowSec();
    if (kind == CPS_HOW) {
        DiedHow h;
        h.at = now;
        for (float* f : {&h.v.x, &h.v.y, &h.v.z}) *f = r.f();
        h.part = (int)r.u8() - 1;
        for (float* f : {&h.j.x, &h.j.y, &h.j.z, &h.l.x, &h.l.y, &h.l.z}) *f = r.f();
        if (r.bad || h.part > 3 || !PvSane(h.v, 40.f) || !PvSane(h.j, 200.f) || !PvSane(h.l, 1.f) || !HowOn()) return;
        g_diedHow[g_who] = h;
        for (auto& c : g_corpses) if (c.whose == TheirNumber() && !c.how && now - c.at < 0.5) {  // their word came after the body fell
            c.how = true;
            if (c.step == 0) { for (int i = 0; i < 4; i++) c.v[i] = VAdd(c.v[i], Minus(h.v, c.v[3])); continue; }
            for (int i = 0; i < 4; i++) if (Il2CppObject* rb = CorpseBodyOf(CorpseObj(c.link[i])); UAlive(rb)) RbSetVec(H.mRbLinVel, rb, VAdd(RbVec(H.mRbGetLin, rb), Minus(h.v, c.v[3])));
            if (!c.skewered) CorpsePush(c, h);
        }
        return;
    }
    if (kind == CPS_HAVE) {
        const uint32_t id = r.u32();
        for (auto& c : g_corpses) if (!r.bad && c.id == id) c.unheard &= ~(1 << g_who);
        return;
    }
    if (kind != CPS_LIES || !CorpsesOn() || !CorpseBothOn()) return;
    CorpseSeed d;
    d.whose = r.u8();
    const uint32_t id = r.u32(), level = r.u32();
    d.left = r.f(), d.joint = (int)r.u8() - 1, d.me = d.whose == MyNumber();
    for (int i = 0; i < 4; i++) {
        float f[10];
        for (float& x : f) x = r.f();
        for (float x : f) if (!SaneF(x)) return;
        const float q = sqrtf(f[3] * f[3] + f[4] * f[4] + f[5] * f[5] + f[6] * f[6]);
        d.pos[i] = {f[0], f[1], f[2]}, d.v[i] = HrMost({f[7], f[8], f[9]}, 20.f);
        if (!(q > 0.5f && q < 1.5f)) return;
        d.rot[i] = {f[3] / q, f[4] / q, f[5] / q, f[6] / q};
    }
    std::vector<PlayerWound> wounds;
    for (int n = r.u8(); n > 0 && !r.bad && wounds.size() < 24; n--) {
        PlayerWound x;
        const uint8_t k = r.u8();
        x.part = k & 7, x.partB = k >> 3 & 7, x.line = k & 64;
        for (float* f : {&x.a.x, &x.a.y, &x.a.z, &x.b.x, &x.b.y, &x.b.z, &x.r, &x.rb, &x.dmg, &x.deform}) *f = r.f();
        if (x.part <= 3 && x.partB <= 3 && PvSane(x.a, 1.f) && PvSane(x.b, 1.f) && x.r > 0 && x.r <= 1.f && x.rb >= 0 && x.rb <= 1.f && x.dmg >= 0 && x.dmg <= kPwTop && x.deform >= 0 && x.deform <= kPwTop) wounds.push_back(x);
    }
    if (r.bad || d.whose >= kMaxPlayers || (id >> 24) != 0x0C || !SaneF((float)d.left) || d.left > 30 || d.joint > 3) return;
    bool have = false;
    for (uint32_t x : g_corpseIds) have |= x == id;
    if (!have) for (auto& c : g_corpses) if (!have && !c.id && c.whose == d.whose && now - c.at < 3 && c.scene == g_myScene) have = CorpseNumbered(c, id), c.till = now + d.left;  // this game saw them die too
    if (!have) {
        if (level != g_netLevel || !(g_levelSettled > 0) || g_levelLeaving || !UAlive(g_netPlayer) || d.left < 1.0) return;  // not back yet: it's told again
        Who who(d.me ? g_who : SlotOf(d.whose));
        Corpse* c = CorpseBuild(d);
        if (!c) return;
        have = CorpseNumbered(*c, id), c->wounds = wounds, c->how = true;
        LOG("%s: a real Sosig here too, the same one as in your friend's game, %.0f s from now it bursts, %d wound(s) (167)", d.me ? "your own body lies where you died" : "a friend's body lies where they died", d.left, (int)wounds.size());
    }
    Wr w;
    w.u8(kNmCorpse), w.u8(CPS_HAVE), w.u32(id);
    To to(g_who);
    MsgSend(w.s);
}
// Of those who saw them die, the lowest number names the body
static bool CorpseMineToName() {
    const int who = g_who;
    bool lower = false;
    EachFriend([&] { lower |= g_who != who && FriendHere() && TheirNumber() < MyNumber(); });
    return !lower;
}

// Where g_who's body is (pos, rot: lowest part LAST, as GhostBurst has them: the head first)
static bool CorpseMake(const Vec3 pos[4], const Quat rot[4]) {
    const double now = NowSec();
    CorpseSeed d;
    d.whose = TheirNumber();
    const LastHit& hit = g_lastHitOf[g_who];
    const DiedHow how = HowOn() ? g_diedHow[g_who] : DiedHow();
    const bool told = now - how.at < 1.0, pushed = !told && now - hit.at < 1.5;
    if (now - hit.cutAt < 1.5) d.joint = hit.joint;
    else if (g_cutTold.whose == d.whose && now - g_cutTold.at < 3) d.joint = g_cutTold.joint;  // somebody else's blade
    for (int i = 0; i < 4; i++) {
        d.pos[i] = pos[3 - i], d.rot[i] = rot[3 - i];
        Il2CppObject* was = g_dog.physics ? FleshBone(i) : nullptr;
        if (UAlive(was) && H.mRbGetLin) d.v[i] = HrMost(RbVec(H.mRbGetLin, was), 6.f);
        if (UAlive(was) && H.mRbGetAng && HowOn()) d.w[i] = HrMost(RbVec(H.mRbGetAng, was), 6.f);
    }
    if (told) for (int i = 3; i >= 0; i--) d.v[i] = VAdd(how.v, HrMost(Minus(d.v[i], d.v[3]), 2.f));  // their own word for how fast they went; how its parts swung against each other, as seen here
    if (told) d.v[3] = how.v;
    Corpse* c = CorpseBuild(d);
    if (!c) return false;
    c->how = told;
    if (pushed && hit.part >= 0 && hit.part <= 3) c->v[hit.part] = VAdd(c->v[hit.part], hit.v);
    CorpseHeld(*c);
    // [R] A real Sosig that dies on a blade stays on it and takes it down
    const bool kept = !c->blades.empty();
    if (kept) c->joint = -1, c->skewered = true;  // it went in, not through
    else CorpseBuckle(*c, told ? how.j : pushed ? hit.v : Vec3{}, YawQuat(QYaw(rot[0])), HowOn() ? CorpseStill(*c) : 1.f);
    if (now - hit.cutAt < 1.5 && c->joint > 0) {  // the others in the place see it cut too
        const int whose = c->whose, joint = c->joint;
        ToTheOthers([&] {
            Wr w;
            w.u8(kNmPvp), w.u8(PVK_CUT), w.u8((uint8_t)whose), w.u8((uint8_t)joint);
            MsgSend(w.s);
        });
    }
    if (CorpseBothOn() && CorpseMineToName()) {
        static uint32_t serial = 0;
        serial = (serial + 1) & 0xffff;
        if (CorpseNumbered(*c, 0x0C000000u | (uint32_t)c->whose << 20 | (uint32_t)MyNumber() << 16 | serial)) EachFriend([&] { if (PeerLive()) c->unheard |= 1 << g_who; });
    }
    static int logs = 0;
    if (LogMore(logs, 30)) LOG("a real Sosig falls where %s died, and bursts in %.0f s: %d piece(s) of clothes, at %.1f m/s, hit with %.1f kg m/s, %s (167)", "your friend", c->till - c->at, (int)c->clothes.size(), sqrtf(Len2(c->v[3])),
        told ? sqrtf(Len2(how.j)) : 0.f, told ? "by their own word" : pushed ? "pushed by your last hit" : "not pushed");
    return true;
}
static void CorpseSever(Corpse& c) {
    Il2CppObject *l = c.joint > 0 ? CorpseObj(c.link[c.joint]) : nullptr, *body = CorpseObj(c.body);
    if (!UAlive(l) || !UAlive(body) || !S.mSever || PartFlag(l, S.mIsSevered)) return;
    SafeCall(S.mSever, l, nullptr, "a dead player is cut in two");
    if (S.offSeverSound) PlayEventAt(l, (const uint8_t*)body + S.offSeverSound, "a dead player is cut in two");
    RedrawLinks(body), TornLook(body);
    c.v[c.joint] = VAdd(c.v[c.joint], {0, 0.8f, 0});
    static int logs = 0;
    if (LogMore(logs, 20)) LOG("...cut in two between part %d and %d (167)", c.joint - 1, c.joint);
}
static void OnCorpseCut(int whose, int joint) {  // another player's blade did it: in this game too
    if (joint < 1 || joint > 3) return;
    g_cutTold = {whose, joint, NowSec()};
    for (auto& c : g_corpses) if (c.whose == whose && c.joint < 0 && NowSec() - c.at < 3) {
        c.joint = joint;
        if (c.step == 1) CorpseSever(c);
    }
}
static void CorpseBurst(Corpse& c) {  // one part, as the game takes a dead Sosig away
    const int i = 3 - c.next++;
    Il2CppObject *l = CorpseObj(c.link[i]), *body = CorpseObj(c.body);
    if (!UAlive(l) || !UAlive(body) || PartFlag(l, S.mIsExploded)) return;
    float hard = 1.f;
    void* a[1] = {&hard};
    SafeCall(S.mExplode, l, a, "a dead player bursts");
    RedrawLinks(body);
}
static void CorpseWounds(Corpse& c, Il2CppObject* body) {  // told to us: drawn on it as on any (PwDrawOn)
    Il2CppObject* rend = CO.offRend ? RefAt(body, CO.offRend) : nullptr;
    if (!WD.ok || !UAlive(rend) || !PW.offOn || !*((uint8_t*)rend + PW.offOn)) return;
    g_woundReplay = true;
    for (auto& w : c.wounds) {
        Il2CppObject *a = CorpseObj(c.tr[w.part]), *b = CorpseObj(c.tr[w.partB]);
        if (!UAlive(a) || !UAlive(b)) continue;
        const Vec3 at = PwWorld(a, w.a);
        if (w.line) ((AddLineFn)MethodPtr(WD.mLine))(rend, at, w.r, PwWorld(b, w.b), w.rb > 0 ? w.rb : w.r, w.dmg, w.deform, 0, WD.mLine);
        else ((AddDamageFn)MethodPtr(WD.mAdd))(rend, at, w.r, w.dmg, w.deform, 0, WD.mAdd);
    }
    g_woundReplay = false;
    c.wounds.clear();
}

// Their clothes show the body's marks, those it had and new ones (as PwClothes does it on the living one)
static void CorpseClothes(Corpse& c, Il2CppObject* body, double now) {
    c.clothAt = now + 0.15, c.clothLooks--;
    Il2CppObject *rend = CO.offRend ? RefAt(body, CO.offRend) : nullptr, *list = UAlive(rend) && PW.offExtra ? RefAt(rend, PW.offExtra) : nullptr;
    if (!list || !PW.mExtra) return void(c.clothLooks = 0);
    const MethodInfo *has = FindMethod(il2cpp_object_get_class(list), "Contains", 1), *add = FindMethod(il2cpp_object_get_class(list), "Add", 1);
    int n = 0, tears = 0, wait = 0;
    for (GcHandle h : c.clothes) {
        Il2CppObject *go = CorpseObj(h), *r = UAlive(go) && UAlive(GetComponent(go, AV.skinnerType)) ? GetComponent(go, U.rendererType) : nullptr;
        void* a[1] = {r};
        if (!UAlive(r) || !has || !add) continue;
        if (!BoxedTrue(SafeInvoke(has, list, a, "wounds on a dead player's clothes"))) SafeInvoke(add, list, a, "wounds on a dead player's clothes"), n++;
        bool later = false;
        tears += PwClothTears(r, &later), wait += later;
    }
    if (n || tears) SafeInvoke(PW.mExtra, rend, nullptr, "wounds on a dead player's clothes");
    if (!wait) c.clothLooks = 0;
    static int logs = 0;
    if ((n || tears) && LogMore(logs, 20)) LOG("...its clothes show its wounds: %d piece(s) told, %d made to tear%s (167)", n, tears, wait ? ", once more in a moment" : "");
}
static void CorpseBleeds(Corpse& c, Il2CppObject* body) {  // as SosigBody of any dead Sosig in each picture: bleeding, no more
    if (!CV.mUpdate || c.threw > 2) return;
    if (!SafeCall(CV.mUpdate, body, nullptr, "a dead player bleeds")) c.threw++;
    for (GcHandle h : c.link) if (Il2CppObject* rb = CorpseBodyOf(CorpseObj(h)); UAlive(rb))  // the engine's own limit isn't in this game: set_maxLinearVelocity
        if (const Vec3 v = RbVec(H.mRbGetLin, rb); Len2(v) > 14.f * 14.f) RbSetVec(H.mRbLinVel, rb, HrMost(v, 6.f));
}

// It never ran on this body
static void CorpseRips(Corpse& c, Il2CppObject* body) {
    if (!CV.mPhys || !CV.mMeat || !GR.offInter || !GR.mRoot || !GR.mHeld || c.threw > 2 || !PieceOn("CORPSERIP_OFF")) return;
    int held = 0;
    for (GcHandle h : c.link) if (Il2CppObject* l = CorpseObj(h); UAlive(l)) held += LinkHeld(l);
    Il2CppObject* meat = held == 2 ? SafeInvoke(CV.mMeat, body, nullptr, "have you eaten muscle meat") : nullptr;
    if (!meat || !*(bool*)((char*)meat + 0x10)) return;
    int was = 0, is = 0;
    for (int i = 1; i < 4; i++) if (Il2CppObject* l = CorpseObj(c.link[i]); UAlive(l)) was += PartFlag(l, S.mIsSevered);
    if (!SafeCall(CV.mPhys, body, nullptr, "a dead player is pulled apart")) c.threw++;
    for (int i = 1; i < 4; i++) if (Il2CppObject* l = CorpseObj(c.link[i]); UAlive(l)) is += PartFlag(l, S.mIsSevered);
    if (is <= was) return;
    RedrawLinks(body), TornLook(body);
    static int logs = 0;
    if (LogMore(logs, 20)) LOG("you tore a dead player apart with both hands: %d joint(s) (167)", is - was);
}

// ==== your own end: what your friends need to know of it (burst.inc: before they're told that you died) ====
static struct { double at = -1e9; int part = -1; Vec3 j = {}, l = {}; } g_hitMe;          // the last thing that hit you
static struct { double t[24]; Vec3 p[24]; int n = 0; } g_wentMe;                            // where your head was in the last moments
static void HitMe(int part, Vec3 j, Vec3 l) {  // j: kg m/s
    const double now = NowSec();
    if (now - g_hitMe.at < 0.05 && g_hitMe.part == part) return void(g_hitMe.j = HrMost(VAdd(g_hitMe.j, j), 60.f));  // pellets of one shot
    g_hitMe = {now, part > 3 ? 2 : part, HrMost(j, 60.f), l};
}
static void HeadWent(double now, Vec3 p) {
    auto& w = g_wentMe;
    if (w.n && now - w.t[(w.n - 1) % 24] < 0.008) return;
    w.t[w.n % 24] = now, w.p[w.n % 24] = p, w.n++;
}
static Vec3 HowFastMe(double now) {  // over the last tenth of a second; put somewhere else in it: standing
    auto& w = g_wentMe;
    if (w.n < 3) return {};
    const int last = w.n - 1;
    int k = last;
    while (k > 0 && last - k < 22 && w.t[last % 24] - w.t[k % 24] < 0.1) k--;
    const double dt = w.t[last % 24] - w.t[k % 24];
    if (!(dt > 0.03 && dt < 0.3) || now - w.t[last % 24] > 0.3) return {};
    const Vec3 d = Minus(w.p[last % 24], w.p[k % 24]);
    const Vec3 v = {(float)(d.x / dt), (float)(d.y / dt), (float)(d.z / dt)};
    return Len2(v) < 20.f * 20.f ? v : Vec3{};
}
static void TellHow(double now) {
    if (!HowOn()) return;
    const Vec3 v = HowFastMe(now);
    int part = now - g_hitMe.at < 0.5 ? g_hitMe.part : -1;
    Vec3 j = g_hitMe.j, l = g_hitMe.l;
    if (part < 0 && PW.ok && PW.position && UAlive(g_netPlayer) && U.mPlayerHead) {  // Player.deathDamageSummary: a Sosig's bullet, a blast, a fall
        static size_t off = 0;
        static bool tried = false;
        if (!tried) tried = true, off = FieldOff(FindClass("Footlong", "Player"), "deathDamageSummary");
        if (off) {
            const char* sum = (char*)(Il2CppObject*)g_netPlayer + off;
            float amount;
            Vec3 at, way;
            memcpy(&amount, sum + PW.amount, 4), memcpy(&at, sum + PW.position, 12), memcpy(&way, sum + PW.direction, 12);
            const Vec3 head = GetPos(CallObj0(U.mPlayerHead, g_netPlayer));
            const float low = head.y - at.y;
            if (SaneF(amount) && PvSane(way, 5000.f) && Len2(way) > 1e-6f && Len2(Minus(at, head)) < 9.f) {
                part = low < 0.25f ? 3 : low < 0.65f ? 2 : low < 1.05f ? 1 : 0;
                const Vec3 d = VNorm(way);
                const float strong = fmaxf(2.f, fminf(40.f, amount * 0.25f));  // its momentum isn't in there: a blast that takes 100 throws them, a bullet that takes 12 hardly moves them
                j = {d.x * strong, d.y * strong, d.z * strong}, l = {0, 0, 0};
            }
        }
    }
    Wr w;
    w.u8(kNmCorpse), w.u8(CPS_HOW), w.f(v.x), w.f(v.y), w.f(v.z), w.u8((uint8_t)(part + 1));
    for (float f : {j.x, j.y, j.z, l.x, l.y, l.z}) w.f(part < 0 ? 0 : f);
    EachFriend([&] { if (PeerLive()) { To to(g_who); MsgSend(w.s); } });
    static int logs = 0;
    if (LogMore(logs, 20)) LOG("how you died: at %.1f m/s, hit with %.1f kg m/s, part %d: your friends' games let your body fall like that (167)", sqrtf(Len2(v)), part < 0 ? 0.f : sqrtf(Len2(j)), part);
}
// [R] SosigLink.Start notes how its joint was (originalJointParameters), and LoosenJoints needs that
static bool CorpseLimp(const Corpse& c) {
    static size_t off = 0;
    static bool tried = false;
    if (!tried) tried = true, off = S.SosigLink ? FieldOff(S.SosigLink, "originalJointParameters") : 0;
    for (int i = 1; i < 4 && off; i++) if (Il2CppObject* l = CorpseObj(c.link[i]); UAlive(l) && !RefAt(l, off)) return false;
    return true;
}
static void CorpsesFrame(double now) {
    for (size_t k = 0; k < g_corpses.size();) {
        Corpse& c = g_corpses[k];
        Il2CppObject *go = CorpseObj(c.go), *body = CorpseObj(c.body);
        if (!UAlive(go) || !UAlive(body) || c.scene != g_myScene) {
            CorpseEnd(c), g_corpses.erase(g_corpses.begin() + (long)k);
            continue;
        }
        k++;
        if (c.step == 0 && now - c.at > 0.001 && (CorpseLimp(c) || now - c.at > 0.15)) {  // its parts have started up by now: they know their joints
            c.step = 1;
            // So nobody listens on this body
            static size_t offHear[2] = {};
            static bool tried = false;
            if (!tried) if (tried = true; Il2CppClass* K = il2cpp_object_get_class(body)) offHear[0] = FieldOff(K, "OnGoBallistic"), offHear[1] = FieldOff(K, "onBodyStateChange");
            if (HowOn()) for (size_t o : offHear) if (o) StoreRef(body, (char*)body + o, nullptr);
            for (int i = 0; i < 4; i++) if (Il2CppObject* rb = CorpseBodyOf(CorpseObj(c.link[i])); UAlive(rb)) {
                RbSetVec(H.mRbLinVel, rb, c.v[i]);
                if (Len2(c.w[i]) > 0.01f) RbSetVec(H.mRbAngVel, rb, c.w[i]);
            }
            static int limps = 0;
            if (!CorpseLimp(c) && LogMore(limps, 5)) LOG("...its joints weren't known after %.2f s: it may fall stiffly (167)", now - c.at);
            float secs = 2;
            int dead = 2;
            void *a[1] = {&secs}, *d[1] = {&dead};
            SafeCall(S.mBallistic, body, a, "a dead player falls"), SafeCall(CO.mState, body, d, "a dead player falls");
            if (CorpseReal() && CO.offHasMustard && CV.offMustard) *(float*)((char*)body + CV.offMustard) = 0, *(bool*)((char*)body + CO.offHasMustard) = true;  // at 0 it can't die once more: DepleteMustard goes home
            CorpseSever(c);
            if (c.how && !c.skewered && c.whose != MyNumber()) CorpsePush(c, g_diedHow[SlotOf(c.whose) & (kMaxPlayers - 1)]);
            CorpseHoldOn(c);
        } else if (c.step == 1 && now >= c.till) {
            c.step = 2, c.next = 0;
            if (CorpseReal()) CorpseForget(c), c.id = 0;  // the others burst theirs in the same moment: nobody follows a part that's gone
            LOG("the body of %s bursts (167)", "your friend");
        }
        if (c.unheard && c.step == 1 && now >= c.toldAt + 1.0) c.toldAt = now, EachFriend([&] { if ((c.unheard >> g_who & 1) && PeerLive()) CorpseTell(c); });
        if (c.step == 1 && !c.wounds.empty()) CorpseWounds(c, body);
        if (c.step == 1 && c.clothLooks > 0 && now >= c.clothAt) CorpseClothes(c, body, now);
        if (c.step == 1 && CorpseReal()) CorpseBleeds(c, body), CorpseRips(c, body);
        if (c.step == 2 && now >= c.till + 0.02 * c.next) {
            CorpseBurst(c);
            if (c.next >= 4) {
                c.step = 3, c.till = now + 0.5;
                for (GcHandle h : c.clothes) if (Il2CppObject* o = CorpseObj(h); Alive(o)) SetActive(o, false);
            }
        } else if (c.step == 3 && now >= c.till) c.till = 0, c.scene = ~g_myScene;  // away in the next frame
    }
}
