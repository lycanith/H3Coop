// A player who dies bursts as a Sosig does, seen by the friend
struct Burst {
    bool tried = false, ok = false;
    size_t offSound = 0;
    Il2CppObject *bodyType = nullptr, *vfxType = nullptr;
    const MethodInfo *mVfx = nullptr, *mGib = nullptr, *mDamage = nullptr, *mDirect = nullptr, *mLoad = nullptr;
    bool loaded = false;    // its splashes are kept loaded for the whole game
    GcHandle vfx = 0;       // the last one seen
    uint8_t sound[16] = {};
    bool heard = false;     // the sound is known
    double lookAt = 0, at = -1, hide = 4.0;  // hide: so long after `at` their body isn't drawn
    int next = 4;           // which part bursts next (4: nothing to do)
    Vec3 pos[4];
    Quat rot[4];
};
static PerFriend<Burst> g_burstOf;
#define g_burst g_burstOf[g_who]

static void BurstFind() {
    if (g_burst.tried) return;
    g_burst.tried = true;
    Il2CppClass *B = FindClass("Footlong.AI", "SosigBody"), *V = FindClass("Footlong", "SosigVFX");
    if (B && V) {
        g_burst.offSound = FieldOff(B, "explodeSound");
        g_burst.mVfx = FindMethod(B, "get_VFX", 0), g_burst.mGib = FindMethod(V, "get_Gib", 0);
        Il2CppClass* D = FindClass("Footlong.Content", "ProjectileImpactEffectDef");
        g_burst.mDamage = FindMethod(V, "get_Damage", 0), g_burst.mLoad = FindMethod(V, "BeginLoadingAllPrefabs", 0);
        if (D) g_burst.mDirect = FindMethod(D, "GetPrefabDirect", 1, "System.Single");
    }
    g_burst.ok = g_burst.mVfx && g_burst.mGib && H.mInstantiate;
    if (g_burst.ok) g_burst.bodyType = TypeObj(B), g_burst.vfxType = TypeObj(V);
    LOG("your friend bursts like a Sosig when they die: %s (127)", g_burst.ok ? "available" : "missing");
    for (int s = 0; s < kMaxPlayers; s++) if (s != g_who) g_burstOf[s] = g_burst;  // the same names for everybody
}

// Every few seconds: what a Sosig that's here bursts into
static void BurstLook(double now) {
    if (now < g_burst.lookAt) return;
    g_burst.lookAt = now + 5.0;
    for (auto& e : g_enemies) {
        Il2CppObject* sosig = e.handle ? il2cpp_gchandle_get_target(e.handle) : nullptr;
        Il2CppObject* body = UAlive(sosig) ? RefAt(sosig, S.offSosigBody) : nullptr;
        if (!UAlive(body)) continue;
        Il2CppObject* vfx = SafeInvoke(g_burst.mVfx, body, nullptr, "looking at what a Sosig bursts into");
        if (!UAlive(vfx)) continue;
        if (g_burst.vfx) il2cpp_gchandle_free(g_burst.vfx);
        g_burst.vfx = il2cpp_gchandle_new(vfx, false);
        if (g_burst.offSound) memcpy(g_burst.sound, (char*)body + g_burst.offSound, 16), g_burst.heard = true;
        return;
    }
}

static bool BurstHides() { return g_burst.at > 0 && NowSec() - g_burst.at < g_burst.hide; }  // their body is gone: not drawn
static void BurstOver() { g_burst.hide = 0; }  // they come out of a dispenser again
static bool BurstSeen() { return g_burst.at > 0 && NowSec() - g_burst.at < 1.2; }  // it's to be seen just now

// No Sosig has been about yet (a sandbox before the first one): any that's loaded, or its particles
static void BurstAny() {
    if (UAlive(g_burst.vfx ? il2cpp_gchandle_get_target(g_burst.vfx) : nullptr) || !H.mFindAll) return;
    auto all = [](Il2CppObject* type) { return type ? ((void* (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mFindAll))(type, H.mFindAll) : nullptr; };
    Il2CppObject* vfx = nullptr;
    void* arr = all(g_burst.bodyType);
    for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c && i < 40 && !vfx; i++) {
        Il2CppObject* body = (Il2CppObject*)ArrayAt(arr, i);
        if (!UAlive(body)) continue;
        if (g_burst.offSound && !g_burst.heard) memcpy(g_burst.sound, (char*)body + g_burst.offSound, 16), g_burst.heard = true;
        Il2CppObject* v = SafeInvoke(g_burst.mVfx, body, nullptr, "looking at what a Sosig bursts into");
        if (UAlive(v)) vfx = v;
    }
    if (!vfx) {
        arr = all(g_burst.vfxType);
        for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c && !vfx; i++)
            if (Il2CppObject* v = (Il2CppObject*)ArrayAt(arr, i); UAlive(v)) vfx = v;
    }
    if (!vfx) return;
    if (g_burst.vfx) il2cpp_gchandle_free(g_burst.vfx);
    g_burst.vfx = il2cpp_gchandle_new(vfx, false);
}

// Mustard at a place, as from a Sosig that's hit there: SosigLink.StabVFX, without needing a Sosig. strong: 0 to 1, which size
static bool MustardAt(Vec3 at, Vec3 n, float strong) {
    if (!g_burst.ok || !g_burst.mDamage || !g_burst.mDirect) return false;
    static double looked = -1e9;
    if (!UAlive(g_burst.vfx ? il2cpp_gchandle_get_target(g_burst.vfx) : nullptr)) {
        if (NowSec() - looked < 10) return false;
        looked = NowSec(), g_burst.loaded = false;
        BurstAny();
    }
    Il2CppObject* vfx = g_burst.vfx ? il2cpp_gchandle_get_target(g_burst.vfx) : nullptr;
    if (!UAlive(vfx)) return false;
    if (!g_burst.loaded && g_burst.mLoad) SafeInvoke(g_burst.mLoad, vfx, nullptr, "loading the splashes");
    g_burst.loaded = true;
    Il2CppObject* def = SafeInvoke(g_burst.mDamage, vfx, nullptr, "which splashes");
    void* s[1] = {&strong};
    Il2CppObject* prefab = UAlive(def) ? SafeInvoke(g_burst.mDirect, def, s, "which splash") : nullptr;
    void* a[1] = {prefab};
    Il2CppObject* go = UAlive(prefab) ? SafeInvoke(H.mInstantiate, nullptr, a, "a splash of mustard") : nullptr;
    Il2CppObject* tr = UAlive(go) ? CallObj0(U.mGoGetTransform, go) : nullptr;
    if (!Alive(tr)) return false;
    SetPosRot(tr, at, QFromTo({0, 0, 1}, Len2(n) > 0.5f ? n : Vec3{0, 1, 0}));
    return true;
}

static bool CorpseMake(const Vec3 pos[4], const Quat rot[4]);  // corpse.inc
static void CorpsesFrame(double now);
static void TellHow(double now);
static void HeadWent(double now, Vec3 p);
// The friend died in this level. head: where theirs was then, when it's told (their body may stand elsewhere by now)
static void GhostBurst(const Vec3* head) {
    if (TEST_SWITCH("DEATHBURST_OFF") || !g_burst.ok || (g_burst.at > 0 && NowSec() - g_burst.at < 4.0) || (!g_dog.visible && !head) || !Alive(g_dog.go)) return;
    Il2CppObject* t[4] = {g_dog.head, g_dog.skelBones[2], g_dog.skelBones[1], g_dog.skelBones[0]};
    for (int i = 0; i < 4; i++) {
        if (!Alive(t[i])) return;
        g_burst.pos[i] = GetPos(t[i]), g_burst.rot[i] = GetRot(t[i]);
    }
    if (head) {
        const Vec3 off = {head->x - g_burst.pos[0].x, head->y - g_burst.pos[0].y, head->z - g_burst.pos[0].z};
        if (off.x * off.x + off.y * off.y + off.z * off.z > 0.3f * 0.3f)
            for (Vec3& p : g_burst.pos) p.x += off.x, p.y += off.y, p.z += off.z;
    }
    if (CorpseMake(g_burst.pos, g_burst.rot)) {  // 167: they fall first, and burst later
        g_burst.hide = Pressing(NowSec()) || g_arriveIn ? 0 : 4.0;
        g_burst.next = 4, g_burst.at = NowSec();
        return;
    }
    BurstAny();
    g_burst.hide = Pressing(NowSec()) || g_arriveIn ? 0 : 4.0;  // they're coming out of the dispenser already
    g_burst.next = 0, g_burst.at = NowSec();
}

// ==== your own death, told wherever it happens ====
struct DeathWatch {
    enum { NOTHING, DIED, PUTBACK };
    int kind = NOTHING;
    bool dead = false, reset = false, told = false;  // the first two: as last seen
    double at = -1e9;
    Vec3 head = {0, 0, 0};
    const void* who = nullptr;  // the player (only compared)
    uint32_t level = 0;
};
static DeathWatch g_myDeath;
static struct { bool tried = false; size_t offReset = 0; const MethodInfo* mSound = nullptr; } DW;

static void TellBurst(DeathWatch& d) {
    static const bool off = TEST_SWITCH("DEATHTELL_OFF");
    d.told = true;
    if (off || !QueueEvent(EV_BURST, (uint32_t)MyNumber(), d.level, d.head.x, d.head.y, d.head.z, (float)d.kind)) return;
    LOG("you %s at (%.1f, %.1f, %.1f): your friend sees you burst (20)", d.kind == DeathWatch::DIED ? "died" : "fell out of the level", d.head.x, d.head.y, d.head.z);
}
static void OnBurstEvent(const Ev& e) {
    if (e.b != g_netLevel || !SaneF(e.f[0]) || !SaneF(e.f[1]) || !SaneF(e.f[2])) return;
    const Vec3 head = {e.f[0], e.f[1], e.f[2]};
    GhostBurst(&head);
}
static void PressMeOut(Il2CppObject* player) {
    static const bool off = TEST_SWITCH("RESPAWNLOOK_OFF");
    if (off || !TB.mExtrude) return;
    const Vec3 me = GetPos(CallObj0(U.mPlayerHead, player));
    Il2CppObject* near = nullptr;
    float best = 4.f * 4.f;
    for (GcHandle h : g_dispensers) {
        Il2CppObject* x = il2cpp_gchandle_get_target(h);
        Il2CppObject* tr = UAlive(x) ? CallObj0(H.mCompTransform, x) : nullptr;
        if (!Alive(tr)) continue;
        const Vec3 p = GetPos(tr);
        const float d = (p.x - me.x) * (p.x - me.x) + (p.z - me.z) * (p.z - me.z);
        if (d < best) best = d, near = x;
    }
    LOG(near ? "you're back: the dispenser presses you out, as when you came here (20)" : "you're back, and there's no dispenser here (20)");
    if (near) SafeInvoke(TB.mExtrude, near, nullptr, "coming out of the dispenser again");
}
static void DeathWatchFrame(double now) {
    Il2CppObject* p = g_netPlayer;
    if (!UAlive(p) || !R.offDead || !U.mPlayerHead) return;
    if (!DW.tried) {
        DW.tried = true;
        if (Il2CppClass* P = FindClass("Footlong", "Player")) DW.offReset = FieldOff(P, "<IsResetting>k__BackingField"), DW.mSound = FindMethod(P, "PlayDieSFX", 0);
    }
    DeathWatch& d = g_myDeath;
    if (!d.dead) HeadWent(now, GetPos(CallObj0(U.mPlayerHead, p)));
    const bool dead = PlayerDead(p), reset = DW.offReset && *(uint8_t*)((char*)p + DW.offReset);
    if (d.who != p || d.level != g_netLevel) {  // somewhere new: what came before is over
        d = DeathWatch();
        d.who = p, d.level = g_netLevel, d.dead = dead, d.reset = reset;
        return;
    }
    if (dead && !d.dead) {
        d.kind = DeathWatch::DIED, d.at = now, d.head = GetPos(CallObj0(U.mPlayerHead, p));
        TellHow(now);
        TellBurst(d);
    } else if (reset && !d.reset && !dead && !d.dead && g_here.fac) {
        d.kind = DeathWatch::PUTBACK, d.told = false, d.at = now, d.head = GetPos(CallObj0(U.mPlayerHead, p));
    }
    d.dead = dead, d.reset = reset;
    if (d.kind == DeathWatch::PUTBACK && !d.told && g_localPressed) {  // out of the dispenser: it was a fall, not "Unstuck" in the menu
        TellBurst(d);
        if (DW.mSound && GroupSession() && !TEST_SWITCH("RESPAWNLOOK_OFF")) SafeInvoke(DW.mSound, p, nullptr, "the sound of falling out of the level");
    }
    if (d.kind == DeathWatch::DIED && !dead && !reset) {
        d.kind = DeathWatch::NOTHING;
        if (!g_here.fac && !g_localPressed && GroupSession()) PressMeOut(p);
    }
    if (now - d.at > 15.0) d.kind = DeathWatch::NOTHING;
}

static void GhostBurstFrame() {
    if (!g_burst.ok) return;
    const double now = NowSec();
    BurstLook(now);
    if (g_burst.next >= 4 || now < g_burst.at + 0.02 * g_burst.next) return;
    const int i = g_burst.next++;
    Il2CppObject* vfx = g_burst.vfx ? il2cpp_gchandle_get_target(g_burst.vfx) : nullptr;
    Il2CppObject* gib = UAlive(vfx) ? SafeInvoke(g_burst.mGib, vfx, nullptr, "what your friend bursts into") : nullptr;
    void* a[1] = {gib};
    Il2CppObject* go = UAlive(gib) ? SafeInvoke(H.mInstantiate, nullptr, a, "your friend bursts") : nullptr;
    Il2CppObject* tr = UAlive(go) ? CallObj0(U.mGoGetTransform, go) : nullptr;
    if (Alive(tr)) SetPosRot(tr, g_burst.pos[i], g_burst.rot[i]);
    bool sound = Alive(tr) && g_burst.heard && PlayEventAt(tr, g_burst.sound, "the sound of your friend's burst");
    if (!i) LOG("your friend bursts where they died: %s%s (127)", Alive(tr) ? "seen here" : "nothing to show it with", sound ? ", heard" : "");
}
static void BurstFrame() {
    DeathWatchFrame(NowSec());
    EachFriend([] { GhostBurstFrame(); });
    CorpsesFrame(NowSec());
}
