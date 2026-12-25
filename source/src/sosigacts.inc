// What Sosigs do besides shooting: fear, searching, reloading, talking (S2) Included by h3coop.cpp after sosigguns.inc
// Fear: a brain has two numbers, Suppression (above 5 it takes cover and crouches) and Demoralization (above 20 it flees)

enum { SA_TALK = 1, SA_RELOAD = 2, SA_MOOD = 3, SA_FEAR = 4 };
enum { SD_OTHER = 0, SD_SEARCH = 1 };
static const float kHearSosig = 38.f;  // the game's limit is 40 m

static struct {
    bool tried = false, fear = false, search = false, reload = false, talk = false;
    size_t offSupp = 0, offDemo = 0, offDoes = 0, offWhere = 0, offCapacity = 0, offIdentity = 0;
    Il2CppClass* Search = nullptr;  // SosigBehaviorInvestigateSound
    const MethodInfo *mReload = nullptr, *mAmmo = nullptr, *mSpeak = nullptr;
} SX;
typedef bool (*SosigSpeakFn)(Il2CppObject*, uint64_t, uint64_t, Il2CppObject*, int32_t, bool, const MethodInfo*);
static SosigSpeakFn orig_SosigSpeak = nullptr;  // null: not hooked, hooks.inc
static bool g_speakReplay = false;

static bool SosigFearOff() { static const bool off = TEST_SWITCH("SOSIGFEAR_OFF"); return off; }
static bool SosigReloadOff() { static const bool off = TEST_SWITCH("SOSIGRELOAD_OFF"); return off; }
static bool SosigTalkOff() { static const bool off = TEST_SWITCH("SOSIGTALK_OFF"); return off; }

static void ResolveSosigActs() {
    if (SX.tried || !S.ok) return;
    SX.tried = true;
    Il2CppClass *B = FindClass("Footlong.AI", "SosigBrain"), *Hands = FindClass("Footlong", "SosigHands"), *Gun = FindClass("Footlong", "SosigGun");
    SX.Search = FindClass("Footlong.AI", "SosigBehaviorInvestigateSound");
    if (!B) return;
    SX.offSupp = FieldOff(B, "<Suppression>k__BackingField"), SX.offDemo = FieldOff(B, "<Demoralization>k__BackingField");
    SX.offDoes = FieldOff(B, "<CurrentBehavior>k__BackingField");
    if (SX.Search) SX.offWhere = FieldOff(SX.Search, "investigatingPosition");
    if (Hands) SX.mReload = FindMethod(Hands, "Reload", 2);
    if (Gun) SX.offCapacity = FieldOff(Gun, "_capacity");
    if (Il2CppClass* Sosig = FindClass("Footlong", "Sosig")) SX.offIdentity = FieldOff(Sosig, "identity");
    SX.mAmmo = FindMethod(B, "HaveAmmoForGun", 2);
    SX.mSpeak = FindMethodP(B, "Speak", 4, 0, "FMODUnity.EventReference");
    SX.fear = SX.offSupp && SX.offDemo;
    SX.search = SX.offDoes && SX.offWhere && SX.Search;
    SX.reload = SX.mReload && SX.mAmmo && SX.offCapacity && SQ.shots && SQ.offReload;
    SX.talk = orig_SosigSpeak && SX.mSpeak && SX.offIdentity;
    LOG("enemies the same for both: fear %s, searching %s, reloading %s, talking %s", SX.fear && !SosigFearOff() ? "yes" : "NO",
        SX.search && !SosigFearOff() ? "yes" : "NO", SX.reload && !SosigReloadOff() ? "yes" : "NO", SX.talk && !SosigTalkOff() ? "yes" : "NO");
}

struct SosigActs {
    uint32_t net = 0;
    Il2CppObject* sosig = nullptr;              // only compared
    float supp = 0, demo = 0;                   // host: as told; joiner: as last seen
    uint8_t does = SD_OTHER;
    Vec3 where = {0, 0, 0};
    double toldAt = -1e9, ownAt = -1e9, soundAt = -1e9;
    bool reloads = false;
    double reloadAt = -1e9, replayAt = -1e9;    // when it last reloaded here; when that was because the friend's did
    double saidAt = -1e9;
};
static std::vector<SosigActs> g_acts;
static uint32_t g_actsLevel = 0, g_actsPeer = 0;
static struct { int said, heard, left; } g_talkCount;

static SosigActs& ActsOf(const EnemyInfo& e) {
    static size_t next = 0;  // asked in about the order they're in: from behind the last one found, as in NextEnemy
    if (next >= g_acts.size()) next = 0;
    for (size_t k = 0, i = next; k < g_acts.size(); k++, i = i + 1 < g_acts.size() ? i + 1 : 0) {
        SosigActs& a = g_acts[i];
        if (a.net != e.netId) continue;
        if (a.sosig != e.sosig) a = SosigActs(), a.net = e.netId, a.sosig = e.sosig;
        next = i + 1;
        return a;
    }
    if (g_acts.size() > 400) g_acts.clear();
    g_acts.emplace_back();
    g_acts.back().net = e.netId, g_acts.back().sosig = e.sosig;
    return g_acts.back();
}
static Wr ActsMsg(uint8_t what) {
    Wr w;
    w.u8(46), w.u8(what), w.u32(g_enemyLevelKey);
    return w;
}

// ==== talking ====
static float FarFrom(const EnemyInfo& e, const Vec3& who) {
    Il2CppObject* t = CallObj0(H.mCompTransform, e.sosig);
    return Alive(t) ? sqrtf(Dist2(GetPos(t), who)) : 1e9f;
}
static float FarFromFriends(const EnemyInfo& e) {
    Il2CppObject* t = CallObj0(H.mCompTransform, e.sosig);
    return Alive(t) ? sqrtf(NearestHead2(GetPos(t))) : 1e9f;
}
// Whose game picks what this one says now?
static bool SosigTalksHere(const EnemyInfo& e, int32_t channel, double now) {
    bool friendNear = false, lower = false;
    EachFriend([&] {
        if (FarFrom(e, {g_remote.head.px, g_remote.head.py, g_remote.head.pz}) >= kHearSosig || (FriendsIn() > 1 && !FriendHere())) return;
        friendNear = true, lower |= !MineCounts();
    });
    if (!friendNear) return true;
    if (FarFrom(e, g_myHeadPos) >= kHearSosig) return false;
    // a cry of pain comes in the middle of the hit, before hitMine is set: the body remembers who did it
    uint64_t src = 0;
    Il2CppObject* body = channel == 1 && S.offLastHit ? SosigBodyOf(e.sosig) : nullptr;
    if (Alive(body)) memcpy(&src, (char*)body + S.offLastHit + 4, 8);
    const bool theirs = e.hitTheirs > e.hitMine && now - e.hitTheirs < 1.5;
    const bool mine = (src && src == g_myEntity && !theirs) || (e.hitMine >= e.hitTheirs && e.hitMine > 0 && now - e.hitMine < 1.5);
    return mine || (!theirs && !lower);
}
static bool hk_SosigSpeak(Il2CppObject* self, uint64_t g0, uint64_t g1, Il2CppObject* key, int32_t channel, bool high, const MethodInfo* mi) {
    if (g_speakReplay || !SX.talk || SosigTalkOff() || !SosigsTogether()) return orig_SosigSpeak(self, g0, g1, key, channel, high, mi);
    EnemyInfo* e = nullptr;
    for (auto& x : g_enemies)
        if (x.netId && Alive(x.sosig) && RefAt(x.sosig, S.offBrain) == self) e = &x;
    if (!e || channel == 2 || UAlive(RefAt(e->sosig, SX.offIdentity))) return orig_SosigSpeak(self, g0, g1, key, channel, high, mi);  // 2: ToPlayer
    double now = NowSec();
    if (!SosigTalksHere(*e, channel, now)) {
        g_talkCount.left++;
        return true;  // said, as far as this brain knows: in the friend's game, and the line comes from there
    }
    const bool said = orig_SosigSpeak(self, g0, g1, key, channel, high, mi);
    if (!said || !key || FarFromFriends(*e) > kHearSosig + 4) return said;
    ActsOf(*e).saidAt = now;
    std::string k = ManagedToUtf8((Il2CppString*)key);
    if (k.size() > 200) return said;
    Wr w = ActsMsg(SA_TALK);
    w.u32(e->netId);
    w.u32((uint32_t)g0), w.u32((uint32_t)(g0 >> 32)), w.u32((uint32_t)g1), w.u32((uint32_t)(g1 >> 32));
    w.u8((uint8_t)channel), w.u8(high), w.str(k);
    MsgSend(w.s);
    g_talkCount.said++;
    static int logs = 0;
    if (LogMore(logs, 30)) LOG("S2: an enemy (%08x) says \"%s\": your friend hears it too", e->netId, k.c_str());
    return said;
}
static void HearTalk(Rd& r) {
    EnemyInfo* e = EnemyByNet(r.u32());
    uint32_t ev[4];
    for (uint32_t& v : ev) v = r.u32();
    int32_t channel = r.u8();
    bool high = r.u8() != 0;
    std::string key = r.str();
    if (r.bad || !e || !SX.talk || SosigTalkOff() || channel > 2 || key.size() > 200) return;
    Il2CppObject* brain = Alive(e->sosig) ? RefAt(e->sosig, S.offBrain) : nullptr;
    Il2CppObject* k = Alive(brain) ? (Il2CppObject*)il2cpp_string_new(key.c_str()) : nullptr;
    if (!k) return;
    void* a[4] = {ev, k, &channel, &high};
    g_speakReplay = true;
    SafeInvoke(SX.mSpeak, brain, a, "an enemy says what your friend's said");
    g_speakReplay = false;
    g_talkCount.heard++;
}

// ==== reloading ====
static bool SosigShotsMine(const EnemyInfo& e, double now) {  // as hk_SosigFire decides
    const uint64_t who = SosigTarget(e.sosig);
    if (!Leads()) return who && who == g_myEntity;
    return !(EntitySlot(who) && now - Shooter(e.netId, e.sosig).theirsAt < 3.0);
}
static Il2CppObject* SosigGunIn(Il2CppObject* sosig, int h, Il2CppObject** hold) {
    *hold = InSosigHand(sosig, h);
    Il2CppObject* g = *hold ? RefAt(*hold, SQ.offGun) : nullptr;
    return Alive(g) ? g : nullptr;
}
static void ReloadWatch(EnemyInfo& e, SosigActs& a, double now) {
    const bool is = SosigReloads(e.sosig), mine = SosigShotsMine(e, now);
    if (is && !a.reloads) {
        a.reloadAt = now;
        if (mine && now - a.replayAt > 0.5) {
            Il2CppObject* hold = nullptr;
            Wr w = ActsMsg(SA_RELOAD);
            w.u32(e.netId), w.u8(SosigGunIn(e.sosig, 1, &hold) ? 1 : 0);
            MsgSend(w.s);
            static int logs = 0;
            if (LogMore(logs, 30)) LOG("S2: an enemy (%08x) reloads: your friend sees it too", e.netId);
        }
    }
    a.reloads = is;
    if (mine || is) return;
    for (int h = 0; h < 2; h++) {  // the other game says when: empty, this one would reload by itself
        Il2CppObject *hold = nullptr, *gun = SosigGunIn(e.sosig, h, &hold);
        if (gun && *(int32_t*)((char*)gun + SQ.offRounds) == 0) *(int32_t*)((char*)gun + SQ.offRounds) = 1;
    }
}
static void HearReload(Rd& r, double now) {
    EnemyInfo* e = EnemyByNet(r.u32());
    int h = r.u8() & 1;
    if (r.bad || !e || !SX.reload || SosigReloadOff() || !Alive(e->sosig) || EnemyIsDead(*e)) return;
    SosigActs& a = ActsOf(*e);
    if (SosigReloads(e->sosig) || now - a.reloadAt < 2.0) return;  // it's at it already
    Il2CppObject *hold = nullptr, *gun = SosigGunIn(e->sosig, h, &hold);
    if (!gun) gun = SosigGunIn(e->sosig, !h, &hold);
    if (!gun) return;
    Il2CppObject *ammo = nullptr, *brain = RefAt(e->sosig, S.offBrain), *hands = RefAt(e->sosig, S.offHands);
    void* q[2] = {hold, &ammo};
    Il2CppObject* has = Alive(brain) ? SafeInvoke(SX.mAmmo, brain, q, "looking for an enemy's ammo") : nullptr;
    a.replayAt = now;
    static int logs = 0;
    if (has && *(bool*)((char*)has + 0x10) && UAlive(ammo) && Alive(hands)) {
        void* p[2] = {hold, ammo};
        SafeInvoke(SX.mReload, hands, p, "an enemy reloads as your friend's does");
        if (LogMore(logs, 30)) LOG("S2: your friend's enemy (%08x) reloads: ours does too", e->netId);
    } else {  // none left here: the gun is full all the same, as theirs is
        *(int32_t*)((char*)gun + SQ.offRounds) = *(int32_t*)((char*)gun + SX.offCapacity);
        if (LogMore(logs, 30)) LOG("S2: your friend's enemy (%08x) reloads; ours has no ammo on it: its gun is just full again", e->netId);
    }
}

// ==== fear and searching ====
static uint16_t Cent(float v) { return (uint16_t)(v > 0 ? fminf(v, 600.f) * 100.f + 0.5f : 0); }
static uint8_t SosigDoes(Il2CppObject* brain, Vec3* where) {
    Il2CppObject* b = SX.search ? RefAt(brain, SX.offDoes) : nullptr;
    if (!Alive(b) || il2cpp_object_get_class(b) != SX.Search) return SD_OTHER;
    memcpy(where, (char*)b + SX.offWhere, 12);
    return SaneF(where->x) && SaneF(where->y) && SaneF(where->z) ? SD_SEARCH : SD_OTHER;
}
static bool Crosses(float a, float b, float at) { return (a > at) != (b > at); }
static void MoodOut(double now) {  // host, 4 times a second
    Wr list;
    int n = 0;
    for (auto& e : g_enemies) {
        if (n >= 60) break;
        if (!e.netId || !Alive(e.sosig) || EnemyIsDead(e)) continue;
        Il2CppObject* brain = RefAt(e.sosig, S.offBrain);
        if (!Alive(brain)) continue;
        SosigActs& a = ActsOf(e);
        const float s = *(float*)((char*)brain + SX.offSupp), d = *(float*)((char*)brain + SX.offDemo);
        Vec3 at = a.where;
        const uint8_t does = SosigDoes(brain, &at);
        const bool calm = s < 0.5f && d < 0.5f && does == SD_OTHER;
        const bool news = Crosses(s, a.supp, 5.f) || Crosses(d, a.demo, 20.f) || fabsf(s - a.supp) > 1.5f || fabsf(d - a.demo) > 3.f || does != a.does ||
                          (does == SD_SEARCH && Dist2(at, a.where) > 1.f);
        if (!news && (calm || now - a.toldAt < 2.0)) continue;
        a.supp = s, a.demo = d, a.does = does, a.where = at, a.toldAt = now;
        list.u32(e.netId), list.u16(Cent(s)), list.u16(Cent(d)), list.u8(does);
        if (does == SD_SEARCH) list.f(at.x), list.f(at.y), list.f(at.z);
        n++;
    }
    if (!n) return;
    Wr w = ActsMsg(SA_MOOD);
    w.u8((uint8_t)n);
    w.s += list.s;
    MsgSend(w.s);
}
static void FearOut(EnemyInfo& e, SosigActs& a, double now) {  // joiner: something here frightened it more
    Il2CppObject* brain = RefAt(e.sosig, S.offBrain);
    if (!Alive(brain)) return;
    const float s = *(float*)((char*)brain + SX.offSupp), d = *(float*)((char*)brain + SX.offDemo);
    if (s > a.supp + 1.f || d > a.demo + 2.f) {
        a.ownAt = now;
        Wr w = ActsMsg(SA_FEAR);
        w.u32(e.netId), w.u16(Cent(s)), w.u16(Cent(d));
        MsgSend(w.s);
    }
    a.supp = s, a.demo = d;
}
static void HearMood(Rd& r, double now) {
    const bool lead = FromLead();
    for (int n = r.u8(); n > 0 && !r.bad; n--) {
        EnemyInfo* e = EnemyByNet(r.u32());
        const float s = r.u16() / 100.f, d = r.u16() / 100.f;
        const uint8_t does = r.u8();
        Vec3 at = {0, 0, 0};
        if (does == SD_SEARCH) at.x = r.f(), at.y = r.f(), at.z = r.f();
        if (r.bad || !e || !lead || !Alive(e->sosig) || EnemyIsDead(*e)) continue;
        Il2CppObject* brain = RefAt(e->sosig, S.offBrain);
        if (!Alive(brain)) continue;
        SosigActs& a = ActsOf(*e);
        float &ms = *(float*)((char*)brain + SX.offSupp), &md = *(float*)((char*)brain + SX.offDemo);
        const bool own = now - a.ownAt < 0.6;  // the host has only just heard of what frightened it here
        const bool fled = md > 20.f, flees = d > 20.f;
        ms = own ? fmaxf(ms, s) : s, md = own ? fmaxf(md, d) : d;
        a.supp = ms, a.demo = md, a.does = does, a.where = at;
        static int logs = 0;
        if (flees && !fled && LogMore(logs, 20)) LOG("S2: the host's enemy (%08x) lost its nerve and flees: ours too", e->netId);
    }
}
static void SearchToo(EnemyInfo& e, SosigActs& a, double now) {  // joiner
    if (!SX.search || a.does != SD_SEARCH || now - a.soundAt < 3.0 || !SaneF(a.where.x) || !SaneF(a.where.y) || !SaneF(a.where.z)) return;
    if ((e.hostFlags & (PF_THREAT_HOST | PF_THREAT_JOINER)) || HasThreat(e.sosig)) return;  // it's after one of you: 107
    Il2CppObject* brain = RefAt(e.sosig, S.offBrain);
    Vec3 at = {0, 0, 0};
    if (!Alive(brain) || (SosigDoes(brain, &at) == SD_SEARCH && Dist2(at, a.where) < 16.f)) return;
    a.soundAt = now;
    AlertEnemy(&e, a.where);
    static int logs = 0;
    if (LogMore(logs, 20)) LOG("S2: the host's enemy (%08x) looks for what it heard at (%.1f, %.1f, %.1f): ours goes looking there too", e.netId, a.where.x, a.where.y, a.where.z);
}
static void HearFear(Rd& r) {
    EnemyInfo* e = EnemyByNet(r.u32());
    const float s = r.u16() / 100.f, d = r.u16() / 100.f;
    Il2CppObject* brain = !r.bad && e && Leads() && Alive(e->sosig) ? RefAt(e->sosig, S.offBrain) : nullptr;
    if (!Alive(brain)) return;
    float &ms = *(float*)((char*)brain + SX.offSupp), &md = *(float*)((char*)brain + SX.offDemo);
    ms = fmaxf(ms, s), md = fmaxf(md, d);
}

static void OnSosigActs(const std::string& msg) {
    Rd r(msg);
    r.u8();
    const uint8_t what = r.u8();
    if (r.u32() != g_enemyLevelKey || !g_enemyLevelKey || r.bad || !S.ok) return;
    ResolveSosigGuns();
    ResolveSosigActs();
    double now = NowSec();
    if (what == SA_TALK) HearTalk(r);
    else if (what == SA_RELOAD) HearReload(r, now);
    else if (what == SA_MOOD && SX.fear && !SosigFearOff()) HearMood(r, now);
    else if (what == SA_FEAR && SX.fear && !SosigFearOff()) HearFear(r);
}
// sync.inc: SyncFrame, after SosigGunsFrame
static void SosigActsFrame() {
    ResolveSosigActs();
    double now = NowSec();
    if (g_actsLevel != g_enemyLevelKey || g_actsPeer != GroupSession()) g_actsLevel = g_enemyLevelKey, g_actsPeer = GroupSession(), g_acts.clear();
    if (!SX.tried || !SosigsTogether()) return;
    static double last = 0;
    const bool look = now - last > 0.25, fear = SX.fear && !SosigFearOff(), reload = SX.reload && !SosigReloadOff();
    if (look) last = now;
    const bool lead = Leads();
    if (look && fear && lead) MoodOut(now);
    for (auto& e : g_enemies) {
        if (!e.netId || !Alive(e.sosig) || EnemyIsDead(e)) continue;
        SosigActs& a = ActsOf(e);
        if (reload) ReloadWatch(e, a, now);
        if (look && fear && !lead) FearOut(e, a, now), SearchToo(e, a, now);
    }
    auto& c = g_talkCount;
    static double since = now;
    if (now - since < 30.0) return;
    static int logs = 0;
    if ((c.said || c.heard) && LogMore(logs, 100)) LOG("S2: what enemies said in %.0f s: %d here and told, %d as your friend's said it, %d left to theirs", now - since, c.said, c.heard, c.left);
    c = {};
    since = now;
}
