// Sosig wounds: the same for both
// Every wound the game draws on a Sosig goes through its SosigDamageRenderer: AddDamage or AddDamageLine

struct WoundApi {
    bool tried = false, ok = false;
    Il2CppObject* type = nullptr;
    size_t offSinceBleed = 0;  // SosigBody.timeSinceLastBleed
    size_t offSkel = 0;        // SosigDamageRenderer.skeleton...
    const MethodInfo* mSkin = nullptr;  // ...and its ClosestPointOnSosigSurface(point)
    const MethodInfo *mAdd = nullptr, *mLine = nullptr, *mInv = nullptr, *mFwd = nullptr, *mBleedAt = nullptr;  // the last: SosigBody.AddBleeding(amount, position, normal, transform)
} WD;
typedef void (*AddDamageFn)(Il2CppObject*, Vec3, float, float, float, float, const MethodInfo*);
typedef void (*AddLineFn)(Il2CppObject*, Vec3, float, Vec3, float, float, float, float, const MethodInfo*);
static AddDamageFn orig_AddDamage = nullptr;
static AddLineFn orig_AddDamageLine = nullptr;
static bool PlayerWoundMirror(Il2CppObject* rend);  // playerwounds.inc
static bool g_woundReplay = false;  // drawing the friend's: not news

static void ResolveWounds() {
    WD.tried = true;
    Il2CppClass *R = FindClass("Footlong", "SosigDamageRenderer"), *T = FindClass("UnityEngine", "Transform");
    if (!R || !T) return;
    WD.mAdd = FindMethod(R, "AddDamage", 5);
    WD.mLine = FindMethod(R, "AddDamageLine", 7);
    WD.mInv = FindMethod(T, "InverseTransformPoint", 1);
    WD.mFwd = FindMethod(T, "TransformPoint", 1);
    WD.mBleedAt = S.SosigBody ? FindMethod(S.SosigBody, "AddBleeding", 4) : nullptr;
    WD.offSinceBleed = S.SosigBody ? FieldOff(S.SosigBody, "timeSinceLastBleed") : 0;
    Il2CppClass* K = FindClass("Footlong", "SosigSkeleton");
    WD.offSkel = FieldOff(R, "skeleton"), WD.mSkin = K ? FindMethod(K, "ClosestPointOnSosigSurface", 1) : nullptr;
    WD.ok = WD.mAdd && WD.mLine && WD.mInv && WD.mFwd && H.mGetComponentsInternal;
    if (WD.ok) WD.type = TypeObj(R);
    LOG("Sosig wounds: %s", WD.ok ? "the same for both" : "each game's own (something wasn't found)");
}

static Vec3 WoundPoint(const MethodInfo* m, Il2CppObject* rend, Vec3 p);  // below
// A point in a body part's space and back (sync.inc: where a hit was, EV_SOSIG_HIT)
static bool LinkSpace(Il2CppObject* link, Vec3* p, bool toWorld) {
    if (!WD.tried) ResolveWounds();
    if (!WD.mInv || !WD.mFwd || !UAlive(link)) return false;
    *p = WoundPoint(toWorld ? WD.mFwd : WD.mInv, link, *p);
    return true;
}

// An enemy's renderers, looked up once, and again when it has lost a part since
static void* WoundRenderers(EnemyInfo& e, bool again = false) {
    static const bool old = TEST_SWITCH("WOUNDREND_OFF");
    uint64_t lost = e.exploded * 31 + e.severed;
    if (again || (e.rendsLost != lost && !old)) FreeHandle(e.rends);
    else if (!e.rends && NowSec() - e.rendsAt < 0.25) return nullptr;
    if (e.rends) return il2cpp_gchandle_get_target(e.rends);
    e.rendsLost = lost, e.rendsAt = NowSec();
    Il2CppObject* go = Alive(e.sosig) ? CallObj0(H.mCompGameObject, e.sosig) : nullptr;
    void* arr = UAlive(go) ? GetComponentsDeep(go, WD.type) : nullptr;
    if (!arr || !il2cpp_array_length(arr)) return nullptr;
    e.rends = il2cpp_gchandle_new((Il2CppObject*)arr, false);
    return arr;
}
static bool RendIndex(void* arr, Il2CppObject* rend, uint8_t* idx) {
    uint32_t n = arr ? il2cpp_array_length(arr) : 0;
    for (uint32_t i = 0; i < n && i < 16; i++)
        if ((Il2CppObject*)ArrayAt(arr, i) == rend) {
            *idx = (uint8_t)i;
            return true;
        }
    return false;
}
static bool CanClimb() { return IT.mIsChildOf && H.mCompTransform; }
// Which enemy this renderer hangs on (an enemy's renderers are those somewhere below it)
static EnemyInfo* WoundCarrier(Il2CppObject* rend) {
    Il2CppObject* tr = CallObj0(H.mCompTransform, rend);
    if (!UAlive(tr)) return nullptr;
    for (auto& e : g_enemies) {
        Il2CppObject* top = Alive(e.sosig) ? CallObj0(H.mCompTransform, e.sosig) : nullptr;
        if (UAlive(top) && ((bool (*)(Il2CppObject*, Il2CppObject*, const MethodInfo*))MethodPtr(IT.mIsChildOf))(tr, top, IT.mIsChildOf)) return &e;
    }
    return nullptr;
}
// Whose renderer it is, and its number in that enemy's list
static EnemyInfo* WoundOwner(Il2CppObject* rend, uint8_t* idx) {
    if (CanClimb()) {
        for (auto& e : g_enemies)  // known already
            if (e.rends && e.rendsLost == e.exploded * 31 + e.severed && Alive(e.sosig) && RendIndex(il2cpp_gchandle_get_target(e.rends), rend, idx)) return &e;
        EnemyInfo* e = WoundCarrier(rend);
        return e && RendIndex(WoundRenderers(*e), rend, idx) ? e : nullptr;
    }
    for (auto& e : g_enemies)
        if (Alive(e.sosig) && RendIndex(WoundRenderers(e), rend, idx)) return &e;
    return nullptr;
}
static Vec3 WoundPoint(const MethodInfo* m, Il2CppObject* rend, Vec3 p) {
    Il2CppObject* tr = CallObj0(H.mCompTransform, rend);
    return Alive(tr) ? ((Vec3(*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(m))(tr, p, m) : p;
}

struct WoundLate { WoundOut w; uint32_t key; bool catchUp; double until; };  // the friend's, for an enemy that isn't here yet
struct NotSosig { GcHandle rend; double until; };
static std::vector<WoundOut> g_woundWait;  // drawn here: sent once it's known that you made them
static std::vector<WoundOut> g_woundTell;  // what a friend with a new copy has to be told (sent slower)
static std::vector<WoundLate> g_woundLate;
static std::vector<NotSosig> g_notSosig;   // renderers that are on no enemy (your own body in the mirror)
static uint32_t g_woundLevel = 0;
static std::string g_woundPack[2];  // to be sent this frame ([1]: told again, slower)
static WoundOut g_woundLine;  // a cut that's still going on
static bool g_woundLineOn = false;
static double g_woundTokens = 120, g_woundTokensAt = 0;
static int g_woundsSent = 0;
static struct {  // since the last line about them
    int sent[4], sentDead, notYours, notYoursDead, dropped, through;  // yours (by kind)
    int got, drawn, waited, lostPart, lostRend, lostLate;         // the friend's
    double since;
} g_wc;
static int g_wcLines = 0;
static bool CatchUpOff() {
    static const bool off = TEST_SWITCH("WOUNDCATCHUP_OFF");
    return off;
}

static void WoundLevel() {  // another level: what's about the last one is of no use
    if (g_woundLevel == g_enemyLevelKey) return;
    g_woundLevel = g_enemyLevelKey;
    g_woundPack[0].clear(), g_woundPack[1].clear();
    for (auto& n : g_notSosig) FreeHandle(n.rend);
    g_notSosig.clear(), g_woundWait.clear(), g_woundTell.clear();
    g_woundLineOn = false;
    for (size_t i = g_woundLate.size(); i-- > 0;)
        if (g_woundLate[i].key != g_enemyLevelKey) g_woundLate.erase(g_woundLate.begin() + (long)i);
}
static EnemyInfo* WoundEnemy(const WoundOut& w) {
    for (auto& e : g_enemies)
        if (w.of && e.handle == w.of && Alive(e.sosig)) return &e;
    return nullptr;
}

// ==== whose is it: your hands and your blades ====

static double g_handFast[2] = {-1e9, -1e9};
static void WatchMyHands(double now) {  // 30 times a second
    static double last = 0;
    static Vec3 was[2] = {};
    if (now - last < 0.03) return;
    for (int h = 0; h < 2; h++) {
        float s = 1.f / (float)(now - last);
        Vec3 v = Minus(g_myHandPos[h], was[h]);
        if (Len2(v) * s * s > 1.f) g_handFast[h] = now;
        g_handSpeed[h] = fmaxf(g_handSpeed[h] * 0.8f, sqrtf(Len2(v)) * s);  // the most lately: a blow stops the hand
        was[h] = g_myHandPos[h];
    }
    last = now;
    if (g_cutBodies.empty()) return;  // what your blades are in: GripFrame; only ever compared
    for (auto& e : g_enemies) {
        Il2CppObject* body = Alive(e.sosig) ? SosigBodyOf(e.sosig) : nullptr;
        for (uint32_t i = 0; i < (uint32_t)kBodyLinks && Alive(body); i++) {
            Il2CppObject* l = BodyLink(body, i);
            if (UAlive(l) && LinkCut(l)) e.bladeAt = now;
        }
    }
}
static bool HandThere(Vec3 p) {  // a fast hand of yours (or what's in it) is at that place
    double now = NowSec();
    for (int h = 0; h < 2; h++)
        if (now - g_handFast[h] < 0.15 && Len2(Minus(p, g_myHandPos[h])) < (HandFull(h) ? 1.3f * 1.3f : 0.4f * 0.4f)) return true;
    return false;
}
// What made a hit of yours: 0 a shot (or something else), 1 your hand, 2 your blade (sync.inc: TellHit)
static uint32_t HitKind(const EnemyInfo& e, Vec3 at) { return NowSec() - e.bladeAt < 0.3 ? 2 : HandThere(at) ? 1 : 0; }

static bool MeleeSplashOn() {
    static const bool off = TEST_SWITCH("MELEESPLASH_OFF");
    return !off;
}
static bool BladeLine(const WoundOut& w) { return w.line && fabsf(w.dmg - w.deform) > 0.01f; }
// 97: a blade of yours that nobody holds, thrown or left in it: a dead one's wounds by it were nobody's
static bool LooseBladeIn(const EnemyInfo& e) {
    Il2CppObject* body = !g_rideBodies.empty() && Alive(e.sosig) ? SosigBodyOf(e.sosig) : nullptr;
    for (uint32_t i = 0; i < (uint32_t)kBodyLinks && Alive(body) && S.offLinkVrb; i++) {
        Il2CppObject* l = BodyLink(body, i);
        for (auto& r : g_rideBodies)
            if (UAlive(l) && RefAt(l, S.offLinkVrb) == r.first) return true;
    }
    return false;
}
static bool WoundPacks() {
    static const bool off = TEST_SWITCH("WOUNDPACK_OFF");
    return !off;
}
// 26: a bullet that comes out again is drawn as a line, as a cut is
static bool ShotThrough(const WoundOut& w, Vec3 a, Vec3 b, double at, bool mine) {
    static const bool off = TEST_SWITCH("WOUNDTHROUGH_OFF");
    return !off && WoundPacks() && w.line && !BladeLine(w) && ShotLineDist(a, mine, at) < 0.3f && ShotLineDist(b, mine, at) < 0.3f;
}
// Was this wound yours?
static int WoundYours(WoundOut& w, const EnemyInfo* e, double now) {  // 1 yes, 0 not yet known, -1 no
    static const bool all = TEST_SWITCH("WOUNDMINE_OFF"), old = TEST_SWITCH("WOUNDBLADE_OFF");
    bool blade = !old && e && w.line && !w.through && (e->bladeAt >= w.at - 0.3 || (MeleeSplashOn() && BladeLine(w) && LooseBladeIn(*e)));
    w.kind = blade ? 3 : w.through ? 1 : w.line ? 0 : w.byHand ? 2 : 1;
    if (all || g_cfg.damageAll) return 1;
    if (!e) return -1;
    if (blade || (!old && !w.line && w.byHand)) return 1;
    // TakeHitDamage writes down who hit only while it lives
    if (WoundPacks() && (!w.line || w.through)) {
        const float d = ShotLineDist(w.world, true, w.at);
        if (d < 0.3f && d <= ShotLineDist(w.world, false, w.at)) return 1;
    }
    if (e->hitMine > 0 && e->hitMine >= w.at - (w.line ? 1.0 : 0.15)) return 1;  // a cut goes on: the stab started it
    return now - w.at > 0.3 ? -1 : 0;
}

// ==== telling the friend ====

// Message 57: every wound of one frame in one message, however many: u8 57, u32 g_enemyLevelKey, then each as in PutWound
static void FlushWoundPack(bool catchUp) {
    std::string& p = g_woundPack[catchUp];
    if (p.empty()) return;
    Wr m;
    m.u8(57);
    m.u32(g_enemyLevelKey);
    m.s += p;
    p.clear();
    if (catchUp) MsgSendBulk(m.s);
    else MsgSend(m.s);
}
static void PutWound(Wr& m, const WoundOut& w, uint32_t net, bool catchUp) {
    m.u32(net);
    m.u8(w.idx);
    m.u8((w.line ? 1 : 0) | (catchUp ? 2 : 0) | (w.kind & 3) << 2);
    m.u8(w.link);
    m.u8(w.line ? w.linkB : 255);
    m.f(w.a.x), m.f(w.a.y), m.f(w.a.z), m.f(w.ra);
    if (w.line) m.f(w.b.x), m.f(w.b.y), m.f(w.b.z), m.f(w.rb);
    m.f(w.dmg), m.f(w.deform), m.f(w.charred);
}
static void SendWound(const WoundOut& w, uint32_t net, bool catchUp) {
    if (WoundPacks()) {
        Wr one;
        PutWound(one, w, net, catchUp);
        if (g_woundPack[catchUp].size() + one.s.size() > 900) FlushWoundPack(catchUp);
        g_woundPack[catchUp] += one.s;
        return;
    }
    Wr m;
    m.u8(NM_WOUND);
    m.u32(0);
    m.u32(0);
    m.u32(g_netLevel);
    m.u32(g_enemyLevelKey);
    PutWound(m, w, net, catchUp);
    if (catchUp) MsgSendBulk(m.s);
    else MsgSend(m.s);
}
static void SendMyWound(const WoundOut& w, const EnemyInfo& e, double now) {
    g_woundTokens = fmin(120.0, g_woundTokens + (now - g_woundTokensAt) * 120.0);
    g_woundTokensAt = now;
    if (g_woundTokens < 1 && !WoundPacks()) {  // a hail of pellets: at most 120 a second
        g_wc.dropped++;
        return;
    }
    g_woundTokens -= 1;
    SendWound(w, e.netId, false);
    g_wc.sent[w.kind & 3]++;
    g_wc.sentDead += EnemyIsDead(e), g_wc.through += w.through;
    if (LogMore(g_woundsSent, 5)) LOG("a wound on an enemy: shown in your friend's game too (%s)", w.through ? "a shot through it" : w.line ? "a cut" : "a hit");
}

// Remembered, for a friend whose copy of that enemy is new
static void RememberWound(EnemyInfo& e, const WoundOut& w) {
    if (CatchUpOff()) return;
    if (!e.wounds.empty()) {
        WoundOut& l = e.wounds.back();
        if (!w.line && !l.line && w.idx == l.idx && w.link == l.link && Len2(Minus(w.a, l.a)) < 0.01f * 0.01f) {
            l.ra = fmaxf(l.ra, w.ra), l.dmg = fmaxf(l.dmg, w.dmg), l.deform = fmaxf(l.deform, w.deform), l.charred = fmaxf(l.charred, w.charred);
            return;
        }
    }
    if (e.wounds.size() >= 128) e.wounds.erase(e.wounds.begin());
    e.wounds.push_back(w);
}
static void NewWound(const WoundOut& w) {
    EnemyInfo* e = WoundEnemy(w);
    if (!e) return;
    RememberWound(*e, w);
    if (w.mirror || !PeerLive() || !GroupSession() || !e->netId) return;
    g_woundWait.push_back(w);
}
static void FlushWoundLine() {
    if (g_woundLineOn) NewWound(g_woundLine);
    g_woundLineOn = false;
}
// The other game's copy of this enemy is new (TellState): it gets every wound this one has
static int g_tellEnemies = 0, g_tellWounds = 0;
static void QueueWoundHistory(const EnemyInfo& e) {
    WoundLevel();
    FlushWoundLine();
    if (CatchUpOff() || !WD.ok || !g_cfg.syncEnemies || !GroupSession() || e.wounds.empty() || !Alive(e.sosig) || g_woundTell.size() > 8000) return;
    for (size_t i = g_woundWait.size(); i-- > 0;)  // about to be sent: it's among them
        if (g_woundWait[i].of == e.handle) g_woundWait.erase(g_woundWait.begin() + (long)i);
    for (const WoundOut& w : e.wounds) {
        g_woundTell.push_back(w);
        g_woundTell.back().of = e.handle, g_woundTell.back().to = (int8_t)g_to;
    }
    g_tellEnemies++, g_tellWounds += (int)e.wounds.size();
}
static void TellFrame(double now) {
    static double tokens = 0, at = 0;
    tokens = fmin(20.0, tokens + (now - at) * 200.0);  // 200 a second; wounds made now have their own
    at = now;
    if (g_tellWounds) LOG("your friend's game is told the wounds on %d enemies (%d)", g_tellEnemies, g_tellWounds);
    g_tellEnemies = g_tellWounds = 0;
    if (g_woundTell.empty() || !PeerLive()) return;
    size_t n = 0;
    while (n < g_woundTell.size() && tokens >= 1) {
        const int to = g_woundTell[n].to;
        To one(to);
        for (; n < g_woundTell.size() && tokens >= 1 && g_woundTell[n].to == to; n++, tokens -= 1) {
            EnemyInfo* e = WoundEnemy(g_woundTell[n]);
            if (e && e->netId) SendWound(g_woundTell[n], e->netId, true);
        }
        if (to) FlushWoundPack(true);
    }
    g_woundTell.erase(g_woundTell.begin(), g_woundTell.begin() + (long)n);
}

// The body part a point is on (nearest joint), and the point in its space
static Il2CppObject* WoundOnLink(EnemyInfo& e, Vec3 p, uint8_t* link, Vec3* local) {
    Il2CppObject* body = SosigBodyOf(e.sosig);
    if (!Alive(body) || !S.offLinkIndex || TEST_SWITCH("WOUNDLINK_OFF")) return nullptr;
    float bd = 1e9f;
    Il2CppObject* best = nullptr;
    for (uint32_t i = 0; i < 64; i++) {
        Il2CppObject* l = BodyLink(body, i);
        if (!l) break;
        Il2CppObject* tr = Alive(l) ? CallObj0(H.mCompTransform, l) : nullptr;
        if (!Alive(tr)) continue;
        float d = Len2(Minus(GetPos(tr), p));
        if (d < bd) bd = d, best = l;
    }
    if (!best || bd > 1.5f * 1.5f) return nullptr;
    *link = (uint8_t)(*(uint32_t*)((char*)best + S.offLinkIndex) & 63);
    *local = WoundPoint(WD.mInv, best, p);
    return best;
}

// So an end that's off the body is told from the part the blade is IN (nearest to the line)
static Il2CppObject* CutLink(EnemyInfo& e, Vec3 a, Vec3 b, uint8_t* link) {
    static const bool off = TEST_SWITCH("WOUNDCUT_OFF");
    Il2CppObject *body = SosigBodyOf(e.sosig), *best = nullptr;
    if (off || !Alive(body) || !S.offLinkIndex) return nullptr;
    const Vec3 d = Minus(b, a);
    const float l2 = Len2(d);
    float bd = 0.3f * 0.3f;  // a part is 15 cm thick each way; further off it's in none
    for (uint32_t i = 0; i < 64; i++) {
        Il2CppObject* l = BodyLink(body, i);
        if (!l) break;
        Il2CppObject* tr = Alive(l) ? CallObj0(H.mCompTransform, l) : nullptr;
        if (!Alive(tr)) continue;
        const Vec3 p = GetPos(tr), ap = Minus(p, a);
        const float t = l2 > 1e-8f ? fmaxf(0.f, fminf(1.f, (ap.x * d.x + ap.y * d.y + ap.z * d.z) / l2)) : 0;
        const float far = Len2({ap.x - d.x * t, ap.y - d.y * t, ap.z - d.z * t});
        if (far < bd) bd = far, best = l;
    }
    if (best) *link = (uint8_t)(*(uint32_t*)((char*)best + S.offLinkIndex) & 63);
    return best;
}
// 132: how far a spot is from the skin the game bends for it (metres; -1: can't be told), and where that skin is
static float OffSkin(Il2CppObject* rend, Vec3 p, Vec3* skin) {
    Il2CppObject* k = WD.mSkin && WD.offSkel ? RefAt(rend, WD.offSkel) : nullptr;
    if (!UAlive(k)) return -1;
    void* a[1] = {&p};
    Il2CppObject* r = SafeInvoke(WD.mSkin, k, a, "looking for an enemy's skin");
    if (!r) return -1;
    memcpy(skin, (char*)r + 0x10, sizeof(*skin));  // a boxed vector
    const float l = sqrtf(Len2(Minus(*skin, p)));
    return SaneF(l) ? l : -1;
}
static const char* const kWoundName[4] = {"wound", "shot", "blow", "cut"};
static void WoundLook(Il2CppObject* rend, const WoundOut& w, Vec3 at, bool theirs) {  // the same line in both logs: laid side by side they say what differs
    static int logs[2][4] = {};
    if (!LogMore(logs[theirs][w.kind & 3], 6)) return;
    Vec3 s;
    const float far = OffSkin(rend, at, &s);
    LOG("132: %s %s (%08x, part %d): %.1f cm wide, wound %.2f, dent %.2f, %.1f cm off the skin", theirs ? "your friend's" : "your", kWoundName[w.kind & 3], theirs ? w.net : 0, w.link, w.ra * 100, w.dmg, w.deform, far * 100);
}

// Whose renderer is it?
static EnemyInfo* FindWoundOwner(Il2CppObject* rend, uint8_t* idx) {
    static const bool old = TEST_SWITCH("WOUNDREND_OFF");
    double now = NowSec();
    for (size_t i = g_notSosig.size(); i-- > 0;) {
        if (now < g_notSosig[i].until && UAlive(il2cpp_gchandle_get_target(g_notSosig[i].rend))) {
            if (il2cpp_gchandle_get_target(g_notSosig[i].rend) == rend) return nullptr;
            continue;
        }
        FreeHandle(g_notSosig[i].rend);
        g_notSosig.erase(g_notSosig.begin() + (long)i);
    }
    if (EnemyInfo* e = WoundOwner(rend, idx)) return e;
    static double again = -1e9;  // a new renderer: a part was severed
    if (now - again < 0.5) return nullptr;
    again = now;
    if (!CanClimb())
        for (auto& e : g_enemies) FreeHandle(e.rends), e.rendsAt = 0;
    else if (EnemyInfo* e = WoundCarrier(rend)) FreeHandle(e->rends), e->rendsAt = 0;
    if (EnemyInfo* e = WoundOwner(rend, idx)) return e;
    if (!old && g_notSosig.size() < 16) g_notSosig.push_back({il2cpp_gchandle_new(rend, false), now + 5.0});
    return nullptr;
}

static void NoteWound(Il2CppObject* rend, bool line, Vec3 a, float ra, Vec3 b, float rb, float dmg, float deform, float charred) {
    if (g_woundReplay || !WD.ok || !g_cfg.syncEnemies || !UAlive(rend)) return;
    if (CatchUpOff() && (!PeerLive() || !GroupSession())) return;
    WoundLevel();
    WoundOut w;
    EnemyInfo* en = FindWoundOwner(rend, &w.idx);
    if (!en) return;
    static const bool all = TEST_SWITCH("WOUNDMINE_OFF"), oneEnd = TEST_SWITCH("WOUNDEND_OFF");
    w.of = en->handle;
    w.line = line;
    w.mirror = g_ecoMirror && !all;  // drawn by what the mod did for the friend: theirs already has it
    w.byHand = !line && HandThere(a);
    w.world = a;
    Il2CppObject *A = WoundOnLink(*en, a, &w.link, &w.a), *B = nullptr;
    if (line) {  // 60: its base and its tip, each on the part it's nearest to
        if (!oneEnd) B = WoundOnLink(*en, b, &w.linkB, &w.b);
        if (A && !B) B = A, w.linkB = w.link, w.b = WoundPoint(WD.mInv, A, b);
        if (B && !A && !oneEnd) A = B, w.link = w.linkB, w.a = WoundPoint(WD.mInv, B, a);
    }
    uint8_t in = 255;
    const bool outA = A && line && !oneEnd && Len2(w.a) > 0.25f * 0.25f, outB = B && line && !oneEnd && Len2(w.b) > 0.25f * 0.25f;
    if (Il2CppObject* cut = outA || outB ? CutLink(*en, a, b, &in) : nullptr) {
        if (outA) A = cut, w.link = in, w.a = WoundPoint(WD.mInv, cut, a);
        if (outB) w.linkB = in, w.b = WoundPoint(WD.mInv, cut, b);
    }
    if (!A) w.a = WoundPoint(WD.mInv, rend, a), w.b = line ? WoundPoint(WD.mInv, rend, b) : w.a;
    w.bInA = line ? WoundPoint(WD.mInv, A ? A : rend, b) : w.a;
    w.ra = ra, w.rb = rb, w.dmg = dmg, w.deform = deform, w.charred = charred;
    w.at = NowSec();
    w.through = ShotThrough(w, a, b, w.at, true) || ShotThrough(w, a, b, w.at, false);
    if (!line || w.through) {
        w.kind = w.byHand ? 2 : 1;
        if (!w.mirror) WoundLook(rend, w, a, false);
        NewWound(w);
        return;
    }
    w.kind = w.at - en->bladeAt < 0.3 ? 3 : 0;
    // a cut goes on: one line as long as it carries on where the last piece ended, the same way (sent every 0.1 s)
    WoundOut& p = g_woundLine;
    Vec3 gap = Minus(w.a, p.bInA), d1 = Minus(p.bInA, p.a), d2 = Minus(w.bInA, w.a);
    float n1 = sqrtf(Len2(d1)), n2 = sqrtf(Len2(d2));
    bool straight = n1 < 1e-4f || n2 < 1e-4f || (d1.x * d2.x + d1.y * d2.y + d1.z * d2.z) / (n1 * n2) > 0.97f || TEST_SWITCH("CUTBEND_OFF");
    if (g_woundLineOn && p.of == w.of && p.idx == w.idx && p.link == w.link && p.mirror == w.mirror && straight && Len2(gap) < 0.03f * 0.03f && w.at - p.at < 0.1) {
        p.b = w.b, p.bInA = w.bInA, p.linkB = w.linkB, p.rb = w.rb;
        p.dmg = fmaxf(p.dmg, w.dmg), p.deform = fmaxf(p.deform, w.deform), p.charred = fmaxf(p.charred, w.charred);
        return;
    }
    FlushWoundLine();
    if (!w.mirror && w.kind == 3) WoundLook(rend, w, b, false);
    p = w;
    g_woundLineOn = true;
}

static void hk_AddDamage(Il2CppObject* self, Vec3 p, float r, float dmg, float deform, float charred, const MethodInfo* mi) {
    orig_AddDamage(self, p, r, dmg, deform, charred, mi);
    if (PlayerWoundMirror(self)) return;  // your own body, in a mirror: playerwounds.inc
    NoteWound(self, false, p, r, p, r, dmg, deform, charred);
}
static void hk_AddDamageLine(Il2CppObject* self, Vec3 a, float ra, Vec3 b, float rb, float dmg, float deform, float charred, const MethodInfo* mi) {
    orig_AddDamageLine(self, a, ra, b, rb, dmg, deform, charred, mi);
    NoteWound(self, true, a, ra, b, rb, dmg, deform, charred);
}

// ==== the friend's: drawn on our copy of that enemy ====

enum { WT_DRAWN, WT_THERE, WT_NO_PART, WT_NO_ENEMY, WT_NO_REND };  // the last two: perhaps in a moment
static int DrawWound(const WoundOut& w, uint32_t key, bool late) {
    static const bool old = TEST_SWITCH("WOUNDREND_OFF");
    if (key != g_enemyLevelKey) return WT_NO_ENEMY;
    EnemyInfo* e = EnemyByNet(w.net);
    if (!e) return WT_NO_ENEMY;
    if (late)  // told twice, or drawn since it was sent
        for (const WoundOut& o : e->wounds)
            if (o.line == w.line && o.idx == w.idx && o.link == w.link && Len2(Minus(o.a, w.a)) < 1e-8f && (!w.line || (o.linkB == w.linkB && Len2(Minus(o.b, w.b)) < 1e-8f))) return WT_THERE;
    void* arr = WoundRenderers(*e);
    auto pick = [&]() { return arr && w.idx < il2cpp_array_length(arr) ? (Il2CppObject*)ArrayAt(arr, w.idx) : nullptr; };
    Il2CppObject* rend = pick();
    if (!UAlive(rend) && !old && NowSec() - e->rendsAt > 0.25) arr = WoundRenderers(*e, true), rend = pick();  // it lost a part: others now
    if (!UAlive(rend)) return WT_NO_REND;
    Il2CppObject *body = SosigBodyOf(e->sosig), *la = w.link != 255 ? LinkByIndex(body, w.link) : nullptr,
                 *lb = w.linkB != 255 ? LinkByIndex(body, w.linkB) : la;
    if ((w.link != 255 && !la) || (w.line && w.linkB != 255 && !lb)) {
        static int logs = 0;
        if (LogMore(logs, 5)) LOG("your friend's wound is on a body part (%d) this enemy doesn't have here", la ? w.linkB : w.link);
        return WT_NO_PART;
    }
    Vec3 a = WoundPoint(WD.mFwd, la ? la : rend, w.a);
    if (w.kind != 3 && !late) {  // 132: a hole beside the skin has its colour at the rim and no crater
        static const bool off = TEST_SWITCH("WOUNDSKIN_OFF");
        static int logs = 0;
        Vec3 skin;
        const float far = off ? -1 : OffSkin(rend, a, &skin);
        if (far > w.ra * 0.35f && far < 0.12f) {
            if (LogMore(logs, 10)) LOG("132: your friend's %s was %.1f cm beside the skin here (%.1f cm wide): put on it", kWoundName[w.kind & 3], far * 100, w.ra * 100);
            a = skin;
        }
    }
    WoundLook(rend, w, w.kind == 3 && lb ? WoundPoint(WD.mFwd, lb, w.b) : a, true);
    g_woundReplay = true;
    if (w.line) {
        Vec3 b = WoundPoint(WD.mFwd, lb ? lb : rend, w.b);
        ((AddLineFn)MethodPtr(WD.mLine))(rend, a, w.ra, b, w.rb, w.dmg, w.deform, w.charred, WD.mLine);
    } else {
        ((AddDamageFn)MethodPtr(WD.mAdd))(rend, a, w.ra, w.dmg, w.deform, w.charred, WD.mAdd);
    }
    g_woundReplay = false;
    WoundOut mine = w;
    mine.of = e->handle;
    RememberWound(*e, mine);
    g_wc.drawn++;
    return WT_DRAWN;
}
// 97, 60: the mustard that splashes from the friend's blows
static bool CutSplashes(EnemyInfo& e, uint8_t part, Vec3 at, double now) {
    static const bool off = TEST_SWITCH("CUTSPLASH_OFF");
    if (off || part >= kBodyLinks) return true;
    double gap = now - e.cutHeard[part];
    float moved = sqrtf(Len2(Minus(at, e.cutSplash[part])));
    e.cutHeard[part] = now;
    return gap > 10.0 || moved >= (gap > 0.35 ? 0.015f : 0.04f);
}
// 0.70: a shot was left out here, as the game's own copy of it splashes by itself
static void BleedFrom(Il2CppObject* body, Il2CppObject* tr, Vec3 at, Vec3 n) {
    float none = 0;
    void* b[4] = {&none, &at, &n, tr};
    // it also starts the time anew after which the bleeding wears off faster: that stays as it was
    static const bool off = TEST_SWITCH("CUTSPLASH_OFF");
    float* since = WD.offSinceBleed && !off ? (float*)((char*)body + WD.offSinceBleed) : nullptr;
    float was = since ? *since : 0;
    SafeInvoke(WD.mBleedAt, body, b, "moving where an enemy bleeds");
    if (since) *since = was;
}
static void ShotBleeds(const WoundOut& w) {
    EnemyInfo* e = w.kind == 1 && w.dmg > 0.05f && w.link != 255 && WD.mBleedAt && PieceOn("BLEEDSPOT_OFF") ? EnemyByNet(w.net) : nullptr;
    Il2CppObject *body = e ? SosigBodyOf(e->sosig) : nullptr, *l = Alive(body) && !BodyDead(body) ? LinkByIndex(body, w.link) : nullptr, *tr = Alive(l) ? CallObj0(H.mCompTransform, l) : nullptr;
    if (!Alive(tr)) return;
    const Vec3 at = WoundPoint(WD.mFwd, l, w.a);
    Vec3 n = Minus(at, GetPos(tr));
    const float len = sqrtf(Len2(n));
    if (!SaneF(len) || len < 1e-3f) return;
    Mirroring m;
    BleedFrom(body, tr, at, {n.x / len, n.y / len, n.z / len});
    static int logs = 0;
    if (LogMore(logs, 20)) LOG("your friend's shot: that enemy bleeds from the hole here too (132): part %u, %.0f cm from its middle", w.link, len * 100);
}
static bool ShotOnDead(const WoundOut& w) {
    EnemyInfo* e = w.kind == 1 && fmaxf(w.dmg, w.deform) > 0.05f && w.link != 255 && S.mHitVfx && PieceOn("DEADSPLASH_OFF") ? EnemyByNet(w.net) : nullptr;
    Il2CppObject *body = e ? SosigBodyOf(e->sosig) : nullptr, *l = Alive(body) && BodyDead(body) ? LinkByIndex(body, w.link) : nullptr, *tr = Alive(l) ? CallObj0(H.mCompTransform, l) : nullptr;
    if (!Alive(tr) || g_hitSplashes.size() > 64) return false;
    const Vec3 at = WoundPoint(WD.mFwd, l, w.a);
    Il2CppObject* out = w.line && w.linkB != 255 ? LinkByIndex(body, w.linkB) : nullptr;  // it splashes back the way the shot came
    Vec3 n = Minus(at, Alive(out) ? WoundPoint(WD.mFwd, out, w.b) : GetPos(tr));
    const float len = sqrtf(Len2(n));
    n = len > 1e-3f ? Vec3{n.x / len, n.y / len, n.z / len} : Vec3{0, 1, 0};
    const double now = NowSec();
    for (auto& h : g_hitSplashes) if (h.net == w.net && now - h.at < 0.03) return true;  // a shotgun's pellets
    g_hitSplashes.push_back({g_enemyLevelKey, w.net, w.link, w.a, n, fminf(1.f, 0.3f + 0.35f * fmaxf(w.dmg, w.deform)), now, now + 0.04});
    static int logs = 0;
    if (LogMore(logs, 20)) LOG("your friend's shot into a dead enemy (part %u): splashes here too (97)", w.link);
    return true;
}
static void WoundSplash(const WoundOut& w) {
    ShotBleeds(w);
    if (ShotOnDead(w)) return;
    bool blade = w.kind == 3 && BladeLine(w), blunt = w.kind == 2 && !w.line && w.dmg == 0 && w.charred == 0 && w.deform >= 5.f / 30;
    EnemyInfo* e = MeleeSplashOn() && (blade || blunt) && S.mHitVfx ? EnemyByNet(w.net) : nullptr;
    double now = NowSec();
    uint8_t part = blade ? w.linkB : w.link;
    if (!e || (blade && !CutSplashes(*e, part, w.b, now)) || now - e->splashAt < 0.25) return;
    Il2CppObject* body = SosigBodyOf(e->sosig);
    Il2CppObject *l = part != 255 ? LinkByIndex(body, part) : nullptr, *la = blade && w.link != 255 ? LinkByIndex(body, w.link) : l;
    Il2CppObject* tr = Alive(l) ? CallObj0(H.mCompTransform, l) : nullptr;
    if (!Alive(tr) || !Alive(la)) return;
    Vec3 from = WoundPoint(WD.mFwd, la, w.a), at = from, back = GetPos(tr);
    if (blade) {  // from the handle's end of the blade to its tip: it splashes where it goes in, back along the blade
        back = WoundPoint(WD.mFwd, l, w.b);
        at = SkinPoint(l, from, back);
    }
    Vec3 n = Minus(from, back);
    float len = sqrtf(Len2(n)), s = blade ? 0.5f : 0.3f + 0.7f * fminf(w.deform, 1.f);
    n = len > 1e-3f ? Vec3{n.x / len, n.y / len, n.z / len} : Vec3{0, 1, 0};
    if (!SaneF(at.x) || !SaneF(at.y) || !SaneF(at.z)) return;
    e->splashAt = now;
    if (blade && part < kBodyLinks) e->cutSplash[part] = w.b;
    Mirroring m;
    void* a[3] = {&at, &n, &s};
    SafeInvoke(S.mHitVfx, l, a, "showing a hit");
    bool dead = BodyDead(body);
    if (blade && !dead && WD.mBleedAt && now - e->hitMine > 1.0) {  // and what it bleeds comes out there, not where the last wound was: 0 more of it
        BleedFrom(body, tr, at, n);
    }
    static int logs = 0;
    if (LogMore(logs, 20)) LOG("your friend's %s splashes here with its wound (97): part %u%s", blade ? "blade" : "blow", part, dead ? ", a dead one" : "");
}
static void ReadWound(Rd& r, uint32_t key);
static void OnWoundMsg(Rd& r) {
    const uint32_t key = r.u32();
    ReadWound(r, key);
}
static void OnWoundPack(const std::string& msg) {
    Rd r(msg);
    r.u8();
    const uint32_t key = r.u32();
    int n = 0;
    while (!r.bad && r.o < msg.size() && n++ < 64) ReadWound(r, key);
}
static void ReadWound(Rd& r, uint32_t key) {
    WoundOut w;
    w.net = r.u32();
    w.idx = r.u8();
    uint8_t flags = r.u8();
    w.link = r.u8(), w.linkB = r.u8();
    w.line = flags & 1, w.kind = flags >> 2 & 3;
    bool catchUp = flags & 2;
    w.a.x = r.f(), w.a.y = r.f(), w.a.z = r.f(), w.ra = r.f();
    if (w.line) w.b.x = r.f(), w.b.y = r.f(), w.b.z = r.f(), w.rb = r.f();
    w.dmg = r.f(), w.deform = r.f(), w.charred = r.f();
    auto near = [](Vec3 p) { return fabsf(p.x) + fabsf(p.y) + fabsf(p.z) <= 50.f; };  // false for what isn't a number
    if (r.bad || !WD.ok || !g_cfg.syncEnemies || !near(w.a) || !near(w.b) || !(w.ra >= 0 && w.ra < 5.f) || !(w.rb >= 0 && w.rb < 5.f) ||
        !SaneF(w.dmg) || !SaneF(w.deform) || !SaneF(w.charred))
        return;
    WoundLevel();
    g_wc.got++;
    if (!catchUp) {
        int d = DrawWound(w, key, false);
        static int logs = 0;
        if (d == WT_DRAWN && LogMore(logs, 5)) LOG("your friend wounded an enemy: the wound shows here too (%s)", w.line ? "a cut" : "a hit");
        if (d == WT_DRAWN) {
            WoundSplash(w);
            return;
        }
        if (d == WT_NO_PART || CatchUpOff() || TEST_SWITCH("WOUNDREND_OFF")) {
            (d == WT_NO_PART ? g_wc.lostPart : d == WT_NO_REND ? g_wc.lostRend : g_wc.lostLate)++;
            return;
        }
    }
    if (CatchUpOff() || g_woundLate.size() >= 2000) {
        g_wc.lostLate++;
        return;
    }
    g_wc.waited++;
    g_woundLate.push_back({w, key, catchUp, NowSec() + (catchUp ? 15.0 : 2.0)});
}
// The ones that wait: drawn when their enemy is here, at most 6 a frame (each is a drawing on a texture)
static void LateWounds(double now) {
    static double last = 0, drawnAt = 0;
    static bool more = false;
    static int caught = 0;
    if (caught && now - drawnAt > 1.0) {
        LOG("the wounds an enemy had before you came: drawn here (%d)", caught);
        caught = 0;
    }
    if (g_woundLate.empty() || (!more && now - last < 0.1)) return;
    last = now, more = false;
    int left = 6;
    size_t keep = 0;
    for (size_t i = 0; i < g_woundLate.size(); i++) {
        WoundLate& p = g_woundLate[i];
        int d = left > 0 ? DrawWound(p.w, p.key, true) : -1;
        if (d == WT_DRAWN) {
            left--, drawnAt = now;
            caught += p.catchUp;
            continue;
        }
        if (d == WT_THERE) continue;
        if (d == WT_NO_PART) {
            g_wc.lostPart++;
            continue;
        }
        if (d >= 0 && now > p.until) {
            (d == WT_NO_REND ? g_wc.lostRend : g_wc.lostLate)++;
            continue;
        }
        more |= d < 0;
        if (keep != i) g_woundLate[keep] = p;
        keep++;
    }
    g_woundLate.resize(keep);
}

static void WoundCounts(double now) {
    int any = g_wc.sent[0] + g_wc.sent[1] + g_wc.sent[2] + g_wc.sent[3] + g_wc.notYours + g_wc.dropped + g_wc.got;
    if (!any || !g_wc.since) {
        g_wc.since = now;
        return;
    }
    if (now - g_wc.since < 60) return;
    char lost[96] = "none";
    int n = g_wc.lostPart + g_wc.lostRend + g_wc.lostLate;
    if (n) snprintf(lost, sizeof(lost), "%d: %d on a part that's gone here, %d with no place to draw it, %d with no such enemy", n, g_wc.lostPart, g_wc.lostRend, g_wc.lostLate);
    if (g_wcLines++ < 120)
        LOG("Sosig wounds in the last minute: sent %d shots (%d went through), %d blunt, %d blade, %d other (%d on dead ones), %d too many at once; not sent %d (not your hit; %d on dead ones); your friend's: %d received, %d drawn, %d waited, lost %s",
            g_wc.sent[1], g_wc.through, g_wc.sent[2], g_wc.sent[3], g_wc.sent[0], g_wc.sentDead, g_wc.dropped, g_wc.notYours, g_wc.notYoursDead, g_wc.got, g_wc.drawn, g_wc.waited, lost);
    g_wc = {};
    g_wc.since = now;
}

static void WoundsFrame(double now) {
    WatchMyHands(now);  // the splashes need it too: HitKind
    if (!WD.ok) return;
    WoundLevel();
    if (g_woundLineOn && now - g_woundLine.at >= 0.1) FlushWoundLine();
    for (size_t i = 0; i < g_woundWait.size();) {
        WoundOut& w = g_woundWait[i];
        EnemyInfo* e = WoundEnemy(w);
        int y = e && !e->netId ? -1 : WoundYours(w, e, now);
        if (!y) {
            i++;
            continue;
        }
        if (y > 0 && e) SendMyWound(w, *e, now);
        else if (e) {
            static int logs = 0;
            g_wc.notYours++, g_wc.notYoursDead += EnemyIsDead(*e);
            if (LogMore(logs, 5)) LOG("a wound on an enemy that wasn't your hit: each game draws its own (not sent)");
        }
        g_woundWait.erase(g_woundWait.begin() + (long)i);
    }
    if (g_woundWait.size() > 400) g_woundWait.erase(g_woundWait.begin(), g_woundWait.begin() + 200);
    TellFrame(now);
    FlushWoundPack(false), FlushWoundPack(true);
    LateWounds(now);
    WoundCounts(now);
}
