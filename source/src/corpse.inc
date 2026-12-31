// ==== whoever dies falls, and only then bursts ====
// Until 0.71 the friend's body burst in the moment they died
// It never lives
static const double kCorpseLies = 8.0;
static const int kCorpsesMost = 6;
struct Corpse {
    GcHandle go = 0, body = 0, link[4] = {}, tr[4] = {};
    std::vector<GcHandle> clothes;
    double at = 0, till = 0;
    int step = 0, next = 0;    // step 0: made, 1: let go of, 2: bursting, 3: gone in a moment
    uint32_t scene = 0;
    int joint = -1;            // cut through there (1 to 3: between that part and the one under it)
    int whose = 0;             // their number
    Vec3 v[4] = {};            // how fast each part was, and what the last hit gave it
};
static std::vector<Corpse> g_corpses;
static struct {
    bool tried = false, ok = false;
    Il2CppObject *sosigType = nullptr, *bodyType = nullptr, *brainType = nullptr, *legsType = nullptr, *handsType = nullptr, *navType = nullptr, *skelType = nullptr;
    const MethodInfo *mStats = nullptr, *mLinkStats = nullptr, *mState = nullptr, *mTransfer = nullptr, *mOwn = nullptr;
    size_t offStats = 0, offLinkStats = 0, offProfile = 0, offHasMustard = 0, offRend = 0, offMesh = 0, offSkel = 0, offLinkRb = 0;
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
static Il2CppObject* CorpseObj(GcHandle h) { return h ? il2cpp_gchandle_get_target(h) : nullptr; }
static Il2CppObject* CorpseBodyOf(Il2CppObject* link) {
    Il2CppObject* v = UAlive(link) ? RefAt(link, S.offLinkVrb) : nullptr;
    return UAlive(v) ? VrbBody(v) : nullptr;
}
static void CorpseEnd(Corpse& c) {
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
// Where g_who's body is (pos, rot: lowest part LAST, as GhostBurst has them: the head first)
static bool CorpseMake(const Vec3 pos[4], const Quat rot[4]) {
    CorpseResolve();
    if (!CO.ok || !CorpsesOn()) return false;
    Il2CppObject* def = FindItemDefQuiet(Fnv("Normal"));
    if (!UAlive(def)) return false;
    Corpse c;
    c.at = NowSec(), c.till = c.at + kCorpseLies, c.scene = g_myScene;
    Vec3 at = VAdd(pos[3], QRot(rot[3], {0, 1, 0}), -(g_dog.firstY > 0.01f ? g_dog.firstY : 0.3f));
    Quat yaw = YawQuat(QYaw(rot[0]));
    void* a[3] = {def, &at, &yaw};
    Il2CppObject* go = SafeInvoke(NA.mSpawnItem, nullptr, a, "a body for who died");
    Il2CppObject *sosig = UAlive(go) ? GetComponent(go, CO.sosigType) : nullptr, *body = UAlive(go) ? GetComponent(go, CO.bodyType) : nullptr;
    if (!UAlive(sosig) || !UAlive(body)) {
        if (UAlive(go)) DestroyObj(go);
        CO.ok = false;
        LOG("the game's own body item isn't a Sosig here: they burst at once, as before (167)");
        return false;
    }
    SetOn(H.mBehaviourEnabled, sosig, false);  // before its Start: nothing of it ever runs
    for (Il2CppObject* t : {CO.brainType, CO.legsType, CO.navType}) CorpseOff(go, t);
    if (Il2CppObject* s = SafeInvoke(CO.mStats, nullptr, nullptr, "a Sosig's usual numbers"); UAlive(s)) StoreRef(sosig, (char*)sosig + CO.offStats, s);
    if (Il2CppObject* s = SafeInvoke(CO.mLinkStats, nullptr, nullptr, "a Sosig's usual numbers"); UAlive(s)) StoreRef(sosig, (char*)sosig + CO.offLinkStats, s);
    if (S.profileType && H.mFindAll) {
        void* arr = ((void* (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mFindAll))(S.profileType, H.mFindAll);
        for (uint32_t i = 0, n = arr ? il2cpp_array_length(arr) : 0; i < n; i++)
            if (Il2CppObject* p = (Il2CppObject*)ArrayAt(arr, i); UAlive(p)) { StoreRef(sosig, (char*)sosig + CO.offProfile, p); break; }
    }
    if (CO.offHasMustard) *(bool*)((char*)body + CO.offHasMustard) = false;
    c.go = il2cpp_gchandle_new(go, false), c.body = il2cpp_gchandle_new(body, false);
    const LastHit& hit = g_lastHitOf[g_who];
    c.whose = TheirNumber();
    if (c.at - hit.cutAt < 1.5) c.joint = hit.joint;
    else if (g_cutTold.whose == c.whose && c.at - g_cutTold.at < 3) c.joint = g_cutTold.joint;  // somebody else's blade
    int parts = 0;
    for (int i = 0; i < 4; i++) {
        Il2CppObject *l = LinkByIndex(body, (uint32_t)i), *rb = CorpseBodyOf(l), *tr = UAlive(l) ? CallObj0(H.mCompTransform, l) : nullptr;
        if (!UAlive(rb) || !UAlive(tr)) continue;
        const Vec3 p = pos[3 - i];
        const Quat q = rot[3 - i];
        SetPosRot(tr, p, q);
        ((void (*)(Il2CppObject*, Quat, const MethodInfo*))MethodPtr(H.mRbSetRot))(rb, q, H.mRbSetRot);
        ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(H.mRbSetPos))(rb, p, H.mRbSetPos);
        c.link[i] = il2cpp_gchandle_new(l, false), c.tr[i] = il2cpp_gchandle_new(tr, false), parts++;
        Il2CppObject* was = g_dog.physics ? FleshBone(i) : nullptr;
        if (UAlive(was) && H.mRbGetLin) c.v[i] = HrMost(RbVec(H.mRbGetLin, was), 6.f);
        if (hit.part == i && c.at - hit.at < 1.5) c.v[i] = VAdd(c.v[i], hit.v);
    }
    if (parts < 4) return CorpseEnd(c), false;
    // Nobody stands perfectly still, but a drawn body may: straight up and at rest it stayed standing on its round end for seconds [R]
    const bool pushed = c.at - hit.at < 1.5;
    const Vec3 fwd = QRot(yaw, {0, 0, 1}), side = QRot(yaw, {1, 0, 0});
    const float lean = ((float)rand() / (float)RAND_MAX - 0.5f) * 1.4f;
    Vec3 to = pushed && hit.v.x * hit.v.x + hit.v.z * hit.v.z > 0.01f ? VNorm({hit.v.x, 0, hit.v.z}) : VNorm(VAdd({-fwd.x, 0, -fwd.z}, side, lean));
    static const float kBuckle[4] = {-0.5f, -0.9f, 0.6f, 1.5f};  // m/s, lowest first: the hips give way, the head goes over
    for (int i = 0; i < 4; i++) c.v[i] = VAdd(c.v[i], to, kBuckle[i]);
    // their look: skin, wounds, clothes
    Il2CppObject *mesh = CO.offMesh ? RefAt(body, CO.offMesh) : nullptr, *wounds = CO.offRend ? RefAt(body, CO.offRend) : nullptr, *theirs = PG.skin.rend ? CorpseObj(PG.skin.rend) : nullptr;
    if (UAlive(theirs) && UAlive(wounds) && CO.mTransfer && PW.offMap && RefAt(theirs, PW.offMap)) {
        bool reuse = false;
        void* ta[2] = {wounds, &reuse};
        SafeCall(CO.mTransfer, theirs, ta, "their wounds go with the body");
    }
    Il2CppObject* skeleton = RefAt(body, CO.offSkel);
    Il2CppObject* bones[4];
    for (int i = 0; i < 4; i++) bones[i] = CorpseObj(c.tr[i]);
    const int layer = H.mGetLayer && UAlive(mesh) ? GetLayer(CallObj0(H.mCompGameObject, mesh)) : -1;
    for (int i = 0; i < WEAR_SLOTS && AV.dressOk && UAlive(skeleton); i++) {
        if (i == 6 || i == 7 || g_worn[i].hash <= 1) continue;
        Worn w;
        w.hash = 0, w.retry = 0;
        PutOnBody(w, i, g_worn[i].hash, skeleton, layer, CallObj0(U.mGoGetTransform, go), bones);
        // they belong to this body now
        for (GcHandle h : w.parts)
            if (Il2CppObject *o = CorpseObj(h), *sk = UAlive(o) ? GetComponent(o, AV.skinnerType) : nullptr; UAlive(sk) && CO.mOwn) {
                void* oa[1] = {body};
                SafeCall(CO.mOwn, sk, oa, "clothes on a dead player");
            }
        c.clothes.insert(c.clothes.end(), w.parts.begin(), w.parts.end());
    }
    if (c.at - hit.cutAt < 1.5 && c.joint > 0) {  // the others in the place see it cut too
        const int whose = c.whose, joint = c.joint;
        ToTheOthers([&] {
            Wr w;
            w.u8(kNmPvp), w.u8(PVK_CUT), w.u8((uint8_t)whose), w.u8((uint8_t)joint);
            MsgSend(w.s);
        });
    }
    while (g_corpses.size() >= (size_t)kCorpsesMost) CorpseEnd(g_corpses.front()), g_corpses.erase(g_corpses.begin());
    g_corpses.push_back(std::move(c));
    static int logs = 0;
    if (LogMore(logs, 30)) LOG("a real Sosig falls where %s died, and bursts in %.0f s: %d piece(s) of clothes, %s (167)", "your friend", kCorpseLies, (int)g_corpses.back().clothes.size(),
        c.at - hit.at < 1.5 ? "pushed by your last hit" : "not pushed");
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
static void CorpsesFrame(double now) {
    for (size_t k = 0; k < g_corpses.size();) {
        Corpse& c = g_corpses[k];
        Il2CppObject *go = CorpseObj(c.go), *body = CorpseObj(c.body);
        if (!UAlive(go) || !UAlive(body) || c.scene != g_myScene) {
            CorpseEnd(c), g_corpses.erase(g_corpses.begin() + (long)k);
            continue;
        }
        k++;
        if (c.step == 0 && now - c.at > 0.001) {  // its parts have started up by now: they know their joints
            c.step = 1;
            float secs = 2;
            int dead = 2;
            void *a[1] = {&secs}, *d[1] = {&dead};
            SafeCall(S.mBallistic, body, a, "a dead player falls"), SafeCall(CO.mState, body, d, "a dead player falls");
            CorpseSever(c);
            for (int i = 0; i < 4; i++) if (Il2CppObject* rb = CorpseBodyOf(CorpseObj(c.link[i])); UAlive(rb)) RbSetVec(H.mRbLinVel, rb, c.v[i]);
        } else if (c.step == 1 && now >= c.till) {
            c.step = 2, c.next = 0;
            LOG("the body of %s bursts (167)", "your friend");
        }
        if (c.step == 2 && now >= c.till + 0.02 * c.next) {
            CorpseBurst(c);
            if (c.next >= 4) {
                c.step = 3, c.till = now + 0.5;
                for (GcHandle h : c.clothes) if (Il2CppObject* o = CorpseObj(h); Alive(o)) SetActive(o, false);
            }
        } else if (c.step == 3 && now >= c.till) c.till = 0, c.scene = ~g_myScene;  // away in the next frame
    }
}
