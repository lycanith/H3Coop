// ==== shots, sounds and casings ====
// What an item does in the instant it happens, told to the friend at once
// Packets carry numbered events, each sent four times within 0.12 s instead of waiting for a confirmation

struct FxApi {
    bool tried = false, shotOk = false, soundOk = false, casingOk = false, flashOk = false, aiOk = false;
    Il2CppClass *Audio = nullptr, *SoundParams = nullptr, *Gunshot = nullptr, *ParamTuple = nullptr, *Flash = nullptr,
                *BallisticsK = nullptr;
    const MethodInfo *mPlay = nullptr, *mParamsCtor = nullptr, *mGunshotCtor = nullptr;
    const MethodInfo *mEvSetVolume = nullptr, *mEvMinMax = nullptr;  // FMOD.Studio.EventInstance
    size_t offPsInstance = 0;                                          // PlayingSound.FmodEventInstance
    size_t spTransform = 0, spWorld = 0, spSkip = 0, spDelay = 0, spNoReverb = 0, spGroup = 0, spInterval = 0,
           spExtra = 0, gsSubsonic = 0, gsIntensity = 0;
    Il2CppClass* ObjImpact = nullptr;  // SoundParamsObjectImpact
    const MethodInfo *mImpactCtor = nullptr, *mPsSetParam = nullptr;
    size_t oiIntensity = 0, oiStrength = 0, oiSurface = 0, offPsState = 0;
    const MethodInfo *mSpawn = nullptr, *mAt = nullptr, *mSource = nullptr, *mIgnore = nullptr, *mBaked = nullptr,
                     *mAddDamage = nullptr, *mDestroyEntity = nullptr, *mRoundDef = nullptr, *mProjDef = nullptr;
    FieldInfo* ballisticsInstance = nullptr;
    const MethodInfo *mMuzzleT = nullptr, *mLastMuzzle = nullptr, *mBarrelVfx = nullptr, *mDeviceVfx = nullptr,
                     *mFlash = nullptr;
    size_t offOverrideVfx = 0;
    const MethodInfo *mInstantiateRound = nullptr, *mGetLin = nullptr, *mGetAng = nullptr;
    size_t offRoundData = 0, offDespawn = 0;
    Il2CppObject* roundType = nullptr;
    const MethodInfo *mAiSound = nullptr, *mGetGunshot = nullptr;
    const MethodInfo* mMuzzleProps = nullptr;              // is a shot suppressed (ShotSuppressed)
    size_t offCanSup = 0, offIsSup = 0, offSupAfter = 0;
    size_t offDefaultSounds = 0;
} FX;
static struct {  // melee sounds on enemies
    bool ok = false;
    size_t body[6] = {};  // SosigBody's: a cut starts, goes on, blunt hits
    size_t offProfile = 0, offStab = 0, offSlash = 0;  // a blade's own (0: not found)
} ME;

enum { FE_SHOT = 1, FE_SOUND = 2, FE_CASING = 3, FE_ENEMY_SOUND = 4, FE_SOUND_GOES = 5, FE_CASING_LIES = 6 };
enum { SF_GUNSHOT = 1, SF_SUBSONIC = 2, SF_NOREVERB = 4, SF_SKIPDELAY = 8, SF_IMPACT = 16, SF_TEAR = 32 };
static const int kMaxPellets = 24;

struct FxOut { uint32_t seq; std::string data; int sent; double next; };
static std::deque<FxOut> g_fxOut;
static uint32_t g_fxSeq = 0;
static bool g_fxReplay = false;  // playing the friend's: not news
// Whose sound is about to be played, if walls dull it (shotwall.inc): 1 a friend's, 2 a Sosig's shot, 3 a Sosig's voice
enum { DL_FRIEND = 1, DL_SOSIGSHOT = 2, DL_SOSIGVOICE = 3 };
static int g_dullBy = 0;
struct DullBy {
    int was = g_dullBy;
    explicit DullBy(int by) { g_dullBy = by; }
    ~DullBy() { g_dullBy = was; }
};
static double g_fxHeardAt = -1e9;  // the last thing the friend did that could be heard or felt
static int g_fxLogs = 0, g_fxShotLogs = 0;
// shots have their own 40 lines: or other sounds use up all 80 before the first shot, 28
#define FXLOG_IF(shot, ...)                                       \
    do {                                                          \
        int& n_ = (shot) ? g_fxShotLogs : g_fxLogs;               \
        if (n_ < ((shot) ? 40 : 80)) {                            \
            n_++;                                                 \
            LOG(__VA_ARGS__);                                     \
        }                                                         \
    } while (0)
#define FXLOG(...) FXLOG_IF(false, __VA_ARGS__)

static bool FxOn() { return NetOn() && PeerLive() && E.peerSession && !g_fxReplay; }
static void FxQueue(const std::string& data) {
    if (g_fxOut.size() >= 256) g_fxOut.pop_front();
    g_fxOut.push_back({++g_fxSeq, data, 0, 0});
}

#pragma pack(push, 1)
struct FxPacketHdr {
    char magic[4];
    uint32_t session, level;
    uint8_t count, pad[3];
};
struct FxEventHdr { uint32_t seq; uint16_t len; };
#pragma pack(pop)

static uint32_t g_fxSends = 0, g_fxGot = 0, g_fxNew = 0;  // each effect written into a packet, received, received new: 102's test
static void FxSend() {
    if (g_fxOut.empty()) return;
    if (g_sock < 0 || !g_havePeer) {
        g_fxOut.clear();
        return;
    }
    // Twice was tried: a shot lost at 30 % loss 9 % of the time, too often
    static const double again4[4] = {0.02, 0.04, 0.06, 0}, again3[4] = {0.03, 0.05, 0, 0};
    static const bool four = TEST_SWITCH("FX4_OFF");
    const double* again = four ? again4 : again3;
    const int copies = four ? 4 : 3;
    double now = NowSec();
    char buf[kNetMaxPlain];
    FxPacketHdr h = {};
    memcpy(h.magic, kFxMagic, 4);
    h.session = g_mySession;
    h.level = g_netLevel;
    size_t len = sizeof(h);
    auto flush = [&]() {
        if (!h.count) return;
        memcpy(buf, &h, sizeof(h));
        NetSend(buf, len);
        h.count = 0;
        len = sizeof(h);
    };
    for (auto& e : g_fxOut) {
        if (e.sent >= copies || now < e.next) continue;
        size_t need = sizeof(FxEventHdr) + e.data.size();
        if (sizeof(h) + need > sizeof(buf)) {
            e.sent = copies;
            continue;
        }
        if (len + need > sizeof(buf) || h.count == 255) flush();
        FxEventHdr eh = {e.seq, (uint16_t)e.data.size()};
        memcpy(buf + len, &eh, sizeof(eh));
        memcpy(buf + len + sizeof(eh), e.data.data(), e.data.size());
        len += need;
        h.count++;
        g_fxSends++;
        e.next = now + again[e.sent++];
    }
    flush();
    while (!g_fxOut.empty() && g_fxOut.front().sent >= copies) g_fxOut.pop_front();
}

static Il2CppObject* CompTransform(Il2CppObject* c) { return UAlive(c) ? CallObj0(H.mCompTransform, c) : nullptr; }
static void PutV(Wr& w, Vec3 v) { w.f(v.x), w.f(v.y), w.f(v.z); }
static bool GetV(Rd& r, Vec3* v) {
    v->x = r.f(), v->y = r.f(), v->z = r.f();
    return !r.bad && SaneF(v->x) && SaneF(v->y) && SaneF(v->z);
}
// The one object of a class there is, looked for again when it's gone (a new scene)
struct CachedSingleton { GcHandle h = 0; double looked = -1e9; };
static Il2CppObject* Single(CachedSingleton& c, Il2CppClass* k) {
    Il2CppObject* o = c.h ? il2cpp_gchandle_get_target(c.h) : nullptr;
    if (UAlive(o)) return o;
    double now = NowSec();
    if (!k || now - c.looked < 1.0) return nullptr;
    c.looked = now;
    FreeHandle(c.h);
    o = SingletonOf(k);
    if (!UAlive(o)) o = FirstObjectOf(k);
    if (!UAlive(o)) return nullptr;
    c.h = il2cpp_gchandle_new(o, false);
    return o;
}

// ==== sounds, as they're played ====

typedef Il2CppObject* (*PlaySoundFn)(Il2CppObject*, uint64_t, uint64_t, Il2CppObject*, const MethodInfo*);
static PlaySoundFn orig_PlaySound = nullptr;

// An item of yours right there that's in use: held, or moving (thrown)
static NetItem* ItemNear(Vec3 p, float dist) {
    double now = NowSec();
    NetItem* best = nullptr;
    float bestD = dist * dist;
    for (auto& n : g_net) {
        if (!n.mine || !UAlive(n.key) || (!n.heldLocal && now - n.lastMoved > 0.5)) continue;
        Vec3 k = GetPos(CallObj0(U.mGoGetTransform, KeyGo(n.key)));
        float dx = p.x - k.x, dy = p.y - k.y, dz = p.z - k.z, d = dx * dx + dy * dy + dz * dz;
        if (d < bestD) bestD = d, best = &n;
    }
    return best;
}

// The friend goes through the grinder: its loop sounds here too, at the grinder, until they're out
static GcHandle g_grindSound = 0;
// g_grindGuid, tubes.inc: the event of the grinder's loop
enum { SND_MINE, SND_FRIEND, SND_LOOP, SND_OWN_GRINDER };
static void KeepSound(Il2CppObject* playing, uint8_t kind, double secs, uint64_t g0, uint32_t item, const char* what);
static void StopSound(Il2CppObject* playing, const char* why) {
    static Il2CppClass* k = nullptr;
    static const MethodInfo* stop = nullptr;
    if (playing && il2cpp_object_get_class(playing) != k) {
        k = il2cpp_object_get_class(playing);
        stop = FindMethod(k, "Stop", 0);
    }
    if (playing && stop) SafeInvoke(stop, playing, nullptr, why);
}
// Plays a sound of the game's (an FMOD event's GUID, 16 bytes) at a component's place
static Il2CppObject* StartSoundAt(Il2CppObject* comp, const void* guid, const char* what, bool* asked = nullptr) {
    static CachedSingleton audio;
    Il2CppObject* a = UAlive(comp) && FX.soundOk ? Single(audio, FX.Audio) : nullptr;
    Il2CppObject* p = a ? il2cpp_object_new(FX.SoundParams) : nullptr;
    if (!p || !SafeCall(FX.mParamsCtor, p, nullptr, "preparing a sound")) return nullptr;
    Il2CppObject* tr = CallObj0(H.mCompTransform, comp);
    if (!Alive(tr)) return nullptr;
    Vec3 at = GetPos(tr);
    StoreRef(p, (char*)p + FX.spTransform, tr);
    memcpy((char*)p + FX.spWorld, &at, 12);
    uint8_t g[16];
    memcpy(g, guid, 16);
    void* args[2] = {g, p};
    if (asked) *asked = true;
    g_fxReplay = true;
    Il2CppObject* playing = SafeInvoke(FX.mPlay, a, args, what);
    g_fxReplay = false;
    return playing;
}
static uint64_t GuidStart(const void* guid) {
    uint64_t g;
    memcpy(&g, guid, 8);
    return g;
}
static void GrinderSound(Il2CppObject* grinder, bool on) {
    if (g_grindSound) {
        StopSound(il2cpp_gchandle_get_target(g_grindSound), "stopping the grinder's sound");
        il2cpp_gchandle_free(g_grindSound);
        g_grindSound = 0;
    }
    if (!on || !UAlive(grinder) || !TB.offGrindSound) return;
    const void* guid = (char*)grinder + TB.offGrindSound;
    bool asked = false;
    Il2CppObject* playing = StartSoundAt(grinder, guid, "playing the grinder's sound", &asked);
    if (!asked) return;
    if (playing) g_grindSound = il2cpp_gchandle_new(playing, false), KeepSound(playing, SND_LOOP, 8.0, GuidStart(guid), 0, "the grinder your friend went through");
    static int logs = 0;
    if (LogMore(logs, 5)) LOG("the grinder's sound: %s", playing ? "playing here too" : "the game gave nothing to play");
}
static bool PlayEventAt(Il2CppObject* comp, const uint8_t* guid, const char* what) {  // a one-shot sound
    Il2CppObject* playing = StartSoundAt(comp, guid, what);
    KeepSound(playing, SND_LOOP, 20.0, GuidStart(guid), 0, what);
    return playing != nullptr;
}

// LOOPS
struct KeptSound { GcHandle snd; const char* what; uint64_t guid; uint32_t item, place; double at, end, toldAt; uint8_t kind, told; };
static std::vector<KeptSound> g_keptSounds;
static const size_t kKeptMax = 200;
static int g_keptEnded = 0;
static bool LoopEndOff() { static const bool off = TEST_SWITCH("LOOPEND_OFF"); return off; }
static uint32_t SoundPlace() { return g_here.loading ? 0 : ActiveSceneHash(); }
static int SoundState(Il2CppObject* snd) { return !snd ? 3 : FX.offPsState ? *(int*)((char*)snd + FX.offPsState) : 1; }  // 0 waits, 1 plays, 2 paused, 3 over
static void KeepSound(Il2CppObject* playing, uint8_t kind, double secs, uint64_t g0, uint32_t item, const char* what) {
    if (!playing || LoopEndOff()) return;
    const double now = NowSec();
    if (g_keptSounds.size() >= kKeptMax) {  // the oldest that's only watched to tell the friend, or else the oldest
        size_t k = 0;
        for (size_t i = 0; i < g_keptSounds.size(); i++)
            if (SoundState(il2cpp_gchandle_get_target(g_keptSounds[i].snd)) == 3 || g_keptSounds[i].kind == SND_MINE) { k = i; break; }
        if (g_keptSounds[k].kind != SND_MINE) StopSound(il2cpp_gchandle_get_target(g_keptSounds[k].snd), "too many sounds");
        il2cpp_gchandle_free(g_keptSounds[k].snd);
        g_keptSounds.erase(g_keptSounds.begin() + (long)k);
    }
    g_keptSounds.push_back({il2cpp_gchandle_new(playing, false), what, g0, item, SoundPlace(), now, now + secs, now, kind, 0});
}
static bool PressSound(Il2CppObject* near, const uint8_t* guid, double secs) {  // tubes.inc: a loop with an end
    Il2CppObject* playing = StartSoundAt(near, guid, "the dispenser's sound");
    if (playing) KeepSound(playing, SND_LOOP, secs, GuidStart(guid), 0, "your friend is pressed out");
    return playing != nullptr;
}
static void KeptSoundsFrame(double now) {
    static double at = -1e9;
    static uint32_t was = 0;
    const uint32_t place = SoundPlace();
    if (g_keptSounds.empty() || (now >= at && now - at < 0.25 && place == was)) return;
    at = now, was = place;
    for (size_t i = 0; i < g_keptSounds.size();) {
        KeptSound& k = g_keptSounds[i];
        Il2CppObject* snd = il2cpp_gchandle_get_target(k.snd);
        const bool over = SoundState(snd) == 3;
        const char* why = nullptr;
        bool done = over;
        if (k.kind == SND_MINE) {  // the friend hears it too: when it's over here, or that it goes on
            const bool ends = over || k.place != place;
            if ((ends && now - k.at > 1.5) || (!ends && now - k.toldAt > 8.0)) {
                if (FxOn()) {
                    Wr w;
                    w.u8(FE_SOUND_GOES), w.u32(k.item), w.u32((uint32_t)k.guid), w.u32((uint32_t)(k.guid >> 32)), w.u8(!ends);
                    FxQueue(w.s);
                }
                k.toldAt = now, k.told++;
            }
            done = ends || k.told >= 40;
        } else if (!over && k.kind == SND_OWN_GRINDER) {
            bool has = false;  // its grinder still has it: the game's to end
            for (GcHandle h : g_grinders) {
                Il2CppObject* g = il2cpp_gchandle_get_target(h);
                has |= TB.offGrindPlaying && UAlive(g) && RefAt(g, TB.offGrindPlaying) == snd;
            }
            if (has) k.end = now + 1.5;
            else if (now > k.end) why = "the grinder let go of it";
        } else if (!over) {
            if (k.place != place) why = "the place it was in is left";
            else if (now > k.end) why = "its time is over";
        }
        if (why) {
            StopSound(snd, "ending a sound");
            g_keptEnded++;
            static int logs = 0;
            if (LogMore(logs, 40)) LOG("loops: a sound still went on (%s, event %08x) after %.1f s, and %s: stopped", k.what, (uint32_t)k.guid, now - k.at, why);
            done = true;
        }
        if (!done) { i++; continue; }
        il2cpp_gchandle_free(k.snd);
        g_keptSounds.erase(g_keptSounds.begin() + (long)i);
    }
}
static void FriendSoundGoes(Rd& r) {  // the friend's sound is over there, or goes on
    const uint32_t item = r.u32();
    const uint64_t lo = r.u32(), hi = r.u32();
    const bool on = r.u8() != 0;
    if (r.bad) return;
    for (size_t i = 0; i < g_keptSounds.size(); i++) {  // the oldest: they're over in the order they began, as a rule
        KeptSound& k = g_keptSounds[i];
        if (k.kind != SND_FRIEND || k.item != item || k.guid != (lo | hi << 32)) continue;
        Il2CppObject* snd = il2cpp_gchandle_get_target(k.snd);
        if (SoundState(snd) == 3) continue;
        if (on) { k.end = NowSec() + 20.0; return; }
        static int logs = 0;
        if (LogMore(logs, 20)) LOG("loops: your friend's sound (event %08x) is over there after %.1f s: here too", (uint32_t)k.guid, NowSec() - k.at);
        StopSound(snd, "a sound of your friend's is over");
        il2cpp_gchandle_free(k.snd);
        g_keptSounds.erase(g_keptSounds.begin() + (long)i);
        return;
    }
}

// A sound and the settings it was played with (what FE_SOUND and FE_ENEMY_SOUND have in common)
static void WriteSoundBody(Wr& w, uint64_t g0, uint64_t g1, Il2CppObject* params, Vec3 pos, uint8_t fl) {
    float intensity = 1;
    if (fl & SF_GUNSHOT) {
        if (*(bool*)((char*)params + FX.gsSubsonic)) fl |= SF_SUBSONIC;
        intensity = *(float*)((char*)params + FX.gsIntensity);
    } else if (fl & SF_IMPACT)
        intensity = *(float*)((char*)params + FX.oiIntensity);
    if (*(bool*)((char*)params + FX.spNoReverb)) fl |= SF_NOREVERB;
    if (*(bool*)((char*)params + FX.spSkip)) fl |= SF_SKIPDELAY;
    w.s.append((const char*)&g0, 8);
    w.s.append((const char*)&g1, 8);
    w.u8(fl);
    PutV(w, pos);
    w.f(intensity);
    w.f(*(float*)((char*)params + FX.spDelay));
    w.u32(*(uint32_t*)((char*)params + FX.spGroup));
    w.f(*(float*)((char*)params + FX.spInterval));
    // extra settings (how hard something was handled): (name, value) pairs
    void* ex = FX.spExtra && FX.ParamTuple ? *(void**)((char*)params + FX.spExtra) : nullptr;
    uint32_t cnt = ex ? il2cpp_array_length(ex) : 0;
    if (cnt > 4) cnt = 4;
    size_t at = w.s.size();
    uint8_t put = 0;
    w.u8(0);
    for (uint32_t i = 0; i < cnt; i++) {
        char* e = (char*)ex + 0x20 + i * 16;
        std::string nm = ManagedToUtf8(*(Il2CppString**)e);
        if (nm.empty() || nm.size() > 60) continue;
        w.str(nm);
        w.f(*(float*)(e + 8));
        put++;
    }
    w.s[at] = (char)put;
    if (fl & SF_IMPACT) {
        w.u32(*(uint32_t*)((char*)params + FX.oiStrength));
        w.u32(*(uint32_t*)((char*)params + FX.oiSurface));
    }
}

// ==== melee and impact sounds ====

// A blade or a club on an enemy sounds from the enemy's part, in the game of the one who swings it only
struct MeleeGuid { uint64_t g0, g1; bool blade; double until; };
static std::vector<MeleeGuid> g_meleeGuids;
struct LocalEnemySound { uint32_t net; uint8_t link; uint64_t g0, g1; double at; };
static LocalEnemySound g_localEnemySounds[16];  // what this game played by itself just now
static uint32_t g_localEnemyNo = 0;
struct EnemySoundWait { std::string data; uint32_t net; uint8_t link; double at; };
static std::vector<EnemySoundWait> g_enemySoundWait;
struct CutStart { uint32_t net; GcHandle h; double at; };
static std::vector<CutStart> g_cutStarts;  // the friend's blade going in, as played here
struct Collided { uint32_t id; bool mine; double at; };
static std::vector<Collided> g_collided;  // shared things that bumped into something just now
static int g_collideLooks = 0;
typedef void (*CollideFn)(Il2CppObject*, Il2CppObject*, const MethodInfo*);
static CollideFn orig_ThrowableCollide = nullptr;
// lines of their own, 30 of each: shots and handling sounds use up theirs before the first blow
enum { ML_SENT, ML_NOT, ML_HEARD, ML_IMPACT, ML_MUTED, ML_COUNT };
static int g_meleeLogs[ML_COUNT];
#define MELEELOG(kind, ...) \
    do { if (LogMore(g_meleeLogs[kind], 30)) LOG(__VA_ARGS__); } while (0)

// At most 15 a second, 30 at once
static bool MeleeToken() {
    static double tokens = 30, last = NowSec();
    double now = NowSec();
    tokens = std::min(30.0, tokens + (now - last) * 15);
    last = now;
    if (tokens < 1 || g_fxOut.size() > 120) return false;
    tokens -= 1;
    return true;
}

static void AddMeleeGuid(Il2CppObject* o, size_t off, bool blade, double until) {
    MeleeGuid m = {0, 0, blade, until};
    if (!o || !off) return;
    memcpy(&m.g0, (char*)o + off, 16);
    if (!m.g0 && !m.g1) return;
    for (auto& k : g_meleeGuids)
        if (k.g0 == m.g0 && k.g1 == m.g1 && k.blade == blade) {
            k.until = until;
            return;
        }
    if (g_meleeGuids.size() < 32) g_meleeGuids.push_back(m);
}
static void MeleeGuidsFrame(double now) {
    static double at = -1e9;
    static uintptr_t held[2] = {};  // only compared
    uintptr_t h0 = (uintptr_t)g_held[0].vrb, h1 = (uintptr_t)g_held[1].vrb;
    if (now - at < 1.0 && h0 == held[0] && h1 == held[1]) return;
    at = now, held[0] = h0, held[1] = h1;
    for (size_t i = 0; i < g_meleeGuids.size();)
        if (now > g_meleeGuids[i].until) g_meleeGuids.erase(g_meleeGuids.begin() + i);
        else i++;
    for (auto& e : g_enemies) {
        Il2CppObject* body = Alive(e.sosig) ? SosigBodyOf(e.sosig) : nullptr;
        if (!Alive(body)) continue;
        for (size_t off : ME.body) AddMeleeGuid(body, off, false, now + 30);
    }
    if (!ME.offProfile || !BL.type) return;
    for (int h = 0; h < 2; h++) {
        Il2CppObject* go = UAlive(g_held[h].vrb) ? KeyGo(KeyVrb(g_held[h].vrb)) : nullptr;
        void* arr = UAlive(go) ? MeleeOf(KeyVrb(g_held[h].vrb), BL.type) : nullptr;
        for (uint32_t i = 0; arr && i < il2cpp_array_length(arr) && i < 8; i++) {
            Il2CppObject* b = (Il2CppObject*)ArrayAt(arr, i);
            Il2CppObject* prof = UAlive(b) ? RefAt(b, ME.offProfile) : nullptr;
            if (!UAlive(prof)) continue;
            AddMeleeGuid(prof, ME.offStab, true, now + 10);  // a while longer: a thrown knife lands after it left the hand
            AddMeleeGuid(prof, ME.offSlash, true, now + 10);
        }
    }
}

static void EnemySoundOut(Il2CppObject* t, uint64_t g0, uint64_t g1, Il2CppObject* params) {
    if (!ME.ok || !g_cfg.shareSounds || TEST_SWITCH("MELEESOUND_OFF")) return;
    bool known = false, blade = false;
    for (auto& m : g_meleeGuids)
        if (m.g0 == g0 && m.g1 == g1) known = true, blade |= m.blade;
    if (!known) return;
    for (auto& e : g_enemies) {
        Il2CppObject* body = e.netId && Alive(e.sosig) ? SosigBodyOf(e.sosig) : nullptr;
        for (uint32_t i = 0; i < 64 && Alive(body); i++) {
            Il2CppObject* l = BodyLink(body, i);
            if (!l) break;
            if (CompTransform(l) != t) continue;
            uint8_t link = (uint8_t)(*(uint32_t*)((char*)l + S.offLinkIndex) & 63);
            g_localEnemySounds[g_localEnemyNo++ & 15] = {e.netId, link, g0, g1, NowSec()};
            if (!FxOn()) return;
            Wr w;
            w.u8(FE_ENEMY_SOUND);
            w.u32(e.netId);
            w.u8(link);
            WriteSoundBody(w, g0, g1, params, GetPos(t), 0);
            // one dead for a while: enemies leave those alone, and nobody's hits on it are noted any more
            if (blade || e.deadSent) {
                if (!MeleeToken()) return;
                FxQueue(w.s);
                MELEELOG(ML_SENT, "a melee sound on an enemy (part %d): sent to your friend%s", link, blade ? " (your blade)" : " (a dead one)");
            } else if (g_enemySoundWait.size() < 64)
                g_enemySoundWait.push_back({w.s, e.netId, link, NowSec()});
            return;
        }
    }
}
// Was the hit yours?
static void EnemySoundWaitFrame(double now) {
    for (size_t i = 0; i < g_enemySoundWait.size();) {
        EnemySoundWait& s = g_enemySoundWait[i];
        EnemyInfo* e = EnemyByNet(s.net);
        bool mine = g_cfg.damageAll || (e && e->hitMine > 0 && e->hitMine >= s.at - 0.15);
        if (!mine && e && now - s.at <= 0.3) {
            i++;
            continue;
        }
        if (!mine) MELEELOG(ML_NOT, "a melee sound on an enemy (part %d): not yours (not sent)", s.link);
        else if (FxOn() && MeleeToken()) {
            FxQueue(s.data);
            MELEELOG(ML_SENT, "a melee sound on an enemy (part %d): sent to your friend (your hit)", s.link);
        }
        g_enemySoundWait.erase(g_enemySoundWait.begin() + i);
    }
}

// Unity calls Throwable.OnCollisionEnter, so a swap sees it
static void hk_ThrowableCollide(Il2CppObject* self, Il2CppObject* collision, const MethodInfo* mi) {
    orig_ThrowableCollide(self, collision, mi);
    if (!NetOn() || !PeerLive() || g_collided.size() >= 32 || g_collideLooks >= 32) return;
    g_collideLooks++;
    NetItem* n = NetItemAt(CompTransform(self));
    if (!n) return LootBumped(self, collision);  // W5: looseloot.inc
    NudgeBump(*n, collision);
    if (FX.ObjImpact) g_collided.push_back({n->id, n->mine || n->nudge.free, NowSec()});  // one that's loose here: you hit it, so the sound is yours
}
// Whose thing made this impact: 1 yours, -1 a copy of the friend's, 0 can't tell
static int ImpactOf(Vec3 p, NetItem** which, float* dist) {
    double now = NowSec();
    int who = 0;
    *dist = 1.5f;
    for (auto& c : g_collided) {
        NetItem* n = now - c.at < 0.1 ? NetById(c.id) : nullptr;
        if (!n || !UAlive(n->key) || (who == 1 && !c.mine)) continue;
        Vec3 k = GetPos(CallObj0(U.mGoGetTransform, KeyGo(n->key)));
        float d = sqrtf((p.x - k.x) * (p.x - k.x) + (p.y - k.y) * (p.y - k.y) + (p.z - k.z) * (p.z - k.z));
        if (!(d < 1.5f) || (d >= *dist && who == (c.mine ? 1 : -1))) continue;
        who = c.mine ? 1 : -1, *which = n, *dist = d;
    }
    return who;
}

static void TearsFrame(double now);
static void MeleeSoundsFrame(double now) {
    g_collideLooks = 0;
    for (size_t i = 0; i < g_collided.size();)
        if (now - g_collided[i].at > 0.2) g_collided.erase(g_collided.begin() + i);
        else i++;
    for (size_t i = 0; i < g_cutStarts.size();)
        if (now - g_cutStarts[i].at > 30) il2cpp_gchandle_free(g_cutStarts[i].h), g_cutStarts.erase(g_cutStarts.begin() + i);
        else i++;
    TearsFrame(now);
    if (!ME.ok || TEST_SWITCH("MELEESOUND_OFF")) return;
    MeleeGuidsFrame(now);
    EnemySoundWaitFrame(now);
}

// A box's tag plays a sound that goes on until the box itself stops it (StoreBox.UpdatePullTag)
static bool IsTearSound(NetItem* n, uint64_t g0, uint64_t g1);  // stores.inc
static bool ItemBoxes();                                         // boxes.inc
static const double kTearFor = 0.9;
static std::vector<std::pair<GcHandle, double>> g_tears;  // the friend's, and until when each plays
static void TearsFrame(double now) {
    for (size_t i = 0; i < g_tears.size();) {
        if (now < g_tears[i].second) { i++; continue; }
        StopSound(il2cpp_gchandle_get_target(g_tears[i].first), "ending a box's tearing sound");
        il2cpp_gchandle_free(g_tears[i].first);
        g_tears.erase(g_tears.begin() + i);
    }
}

static NetItem* ItemOfOpenBarrel(Il2CppObject* t);  // actions.inc
static NetItem* MagNatSounds();                     // partmag.inc
// What your own hand does to the friend's gun and is seen at once is heard at once too
struct OwnClick { uint32_t id; uint64_t g[2]; double until; std::vector<std::array<uint64_t, 2>> kin = {}; };  // kin: the same thing with a round in it, and so on: theirs may be that one
static std::vector<OwnClick> g_ownClicks;
// For the log, once a minute (HandSumSay, partner.inc): how it went with your hands on your friends' things
static struct HandSum { int held[8] = {}, ended[10] = {}, moved = 0, there = 0, opened = 0, lost = 0, not_ = 0, anew = 0, clicks = 0, left = 0, late = 0, inside = 0; } g_handSum;
static uint32_t g_ownClickNow = 0;  // the copy that may be heard just now
static bool OwnClickTheirs(uint32_t id, const uint8_t* guid) {  // theirs of one you've heard already?
    const double now = NowSec();
    for (size_t i = 0; i < g_ownClicks.size();) {
        OwnClick& c = g_ownClicks[i];
        bool same = c.id == id && !memcmp(c.g, guid, 16);
        for (auto& k : c.kin) same |= c.id == id && !memcmp(k.data(), guid, 16);
        const bool over = now > c.until;
        if (same || over) (same && !over ? g_handSum.left : g_handSum.late)++, g_ownClicks.erase(g_ownClicks.begin() + (long)i);
        else i++;
        if (same && !over) return true;
    }
    return false;
}
// The dispenser plays its sound where it presses you out
static bool DispenserSound(uint64_t g0, uint64_t g1) {
    if (!TB.offExSound || !PieceOn("PRESSONCE_OFF")) return false;
    const uint64_t g[2] = {g0, g1};
    for (GcHandle h : g_dispensers) {
        Il2CppObject* x = il2cpp_gchandle_get_target(h);
        if (UAlive(x) && !memcmp((char*)x + TB.offExSound, g, 16)) return true;
    }
    return false;
}
static void OnSoundPlayed(uint64_t g0, uint64_t g1, Il2CppObject* params, Il2CppObject* playing) {
    Il2CppObject* t = *(Il2CppObject**)((char*)params + FX.spTransform);
    uint32_t id = 0;
    Vec3 pos;
    bool impact = IsKind(params, FX.ObjImpact) && !TEST_SWITCH("IMPACTSOUND_OFF");
    NetItem* bumped = nullptr;
    float far = 0;
    if (UAlive(t)) {
        NetItem* n = NetItemAt(t);
        if (NetItem* mag = MagNatSounds()) n = mag;  // your magazine in the well of their gun's copy: heard here, and told
        if (!n && (n = ItemOfOpenBarrel(t)) && n->mine) {
            static int logs = 0;
            if (LogMore(logs, 40)) LOG("your %s: a sound of its open barrel goes to your friend (68)", NN(*n));
        }
        if (n && !n->mine && n->id == g_ownClickNow && g_ownClicks.size() < 16) return g_ownClicks.push_back({n->id, {g0, g1}, NowSec() + 0.6 + fmin(1.0, g_trip)});
        if (n && !n->mine) {  // a copy of the friend's item by itself: their real sounds come from them
            StopSound(playing, "muting a copy's sound");
            return;
        }
        pos = GetPos(t);
        if (n) {
            id = n->id;
            n->dirty = true;  // fired, racked...: its contents changed
        } else {  // letting go of an item sounds from the hand
            bool hand = false;
            for (int h = 0; h < 2 && !hand && UAlive(g_netPlayer); h++) {
                Il2CppObject* ht = CompTransform(HandOf(g_netPlayer, h));
                hand = ht && (t == ht || (IT.mIsChildOf && ((bool (*)(Il2CppObject*, Il2CppObject*, const MethodInfo*))
                                                                MethodPtr(IT.mIsChildOf))(t, ht, IT.mIsChildOf)));
            }
            if (!hand && !TippyTransform(t, g0, g1)) {  // 70: the tippy machine's sounds too
                EnemySoundOut(t, g0, g1, params);
                return;
            }
        }
    } else {
        memcpy(&pos, (char*)params + FX.spWorld, 12);
        int who = impact ? ImpactOf(pos, &bumped, &far) : 0;
        if (who < 0) {
            StopSound(playing, "muting a copy's sound");
            MELEELOG(ML_MUTED, "an impact of the copy of your friend's %s: muted here (theirs comes from them)", NN(*bumped));
            return;
        }
        if (!who && !ItemNear(pos, 0.35f)) return;
    }
    if (!g_cfg.shareSounds || !FxOn() || g_fxOut.size() > 120 || (!g0 && !g1)) return;
    if (DispenserSound(g0, g1)) {
        static int logs = 0;
        if (LogMore(logs, 10)) LOG("the dispenser's sound isn't sent: your friend's game plays it for you by itself (127)");
        return;
    }
    if (impact && !MeleeToken()) return;
    bool gun = FX.Gunshot && IsKind(params, FX.Gunshot);
    if (ItemBoxes() && IsTearSound(NetById(id), g0, g1)) return;  // a box's tag: it sounds there as long as it tears, boxes.inc
    Wr w;
    w.u8(FE_SOUND);
    w.u32(id);
    WriteSoundBody(w, g0, g1, params, pos, gun ? SF_GUNSHOT : impact ? SF_IMPACT : IsTearSound(NetById(id), g0, g1) ? SF_TEAR : 0);
    FxQueue(w.s);
    if (!impact && !gun) KeepSound(playing, SND_MINE, 0, g0, id, "yours");
    if (impact) {
        MELEELOG(ML_IMPACT, "an impact of your %s sent (%.1f m from it, intensity %.2f)", bumped ? NN(*bumped) : "things", far,
                 *(float*)((char*)params + FX.oiIntensity));
        return;
    }
    NetItem* n = NetById(id);
    FXLOG_IF(gun, "sound of %s sent%s", n ? NN(*n) : "something at your hand", gun ? " (a shot)" : "");
}

// Two of the game's sounds on a Sosig go on until something ends them
struct SoundWatch {
    GcHandle snd, on, body;  // on: the transform it sounds from; body: the SosigBody, for its bleeding
    double at, badSince, rateAt;
    float rate;
    uint32_t guid;
    uint8_t kind;  // SW_...
    bool theirs, faded;
};
enum { SW_BLEED, SW_BLADE, SW_OTHER };
static std::vector<SoundWatch> g_soundWatch;
static struct {
    bool tried = false;
    size_t offSound = 0, offHas = 0, offFx = 0;
    const MethodInfo* mEnabled = nullptr;  // Behaviour.get_isActiveAndEnabled
} BS;
static const double kBladeSound = 3.0, kLongSound = 10.0;
static bool LingerOff() { static const bool off = TEST_SWITCH("LINGER_OFF"); return off; }
static void WatchSound(Il2CppObject* snd, Il2CppObject* on, Il2CppObject* body, uint8_t kind, uint32_t guid) {
    SoundWatch w = {};
    w.snd = il2cpp_gchandle_new(snd, false);
    if (UAlive(on)) w.on = il2cpp_gchandle_new(on, false);
    if (body) w.body = il2cpp_gchandle_new(body, false);
    w.at = w.rateAt = NowSec();
    w.kind = kind, w.guid = guid, w.theirs = g_fxReplay;
    g_soundWatch.push_back(w);
}
static void NoteSoundPlayed(uint64_t g0, Il2CppObject* params, Il2CppObject* playing) {
    if (LingerOff() || !playing || !FX.offPsState || g_soundWatch.size() >= 96) return;
    void* ex = FX.spExtra && FX.ParamTuple ? *(void**)((char*)params + FX.spExtra) : nullptr;
    bool in = false;
    for (uint32_t i = 0, n = ex ? il2cpp_array_length(ex) : 0; i < n && i < 4; i++) {
        char* e = (char*)ex + 0x20 + i * 16;
        if (*(float*)(e + 8) >= 0.5f && ManagedToUtf8(*(Il2CppString**)e) == "OutIn") in = true;
    }
    WatchSound(playing, *(Il2CppObject**)((char*)params + FX.spTransform), nullptr, in ? SW_BLADE : SW_OTHER, (uint32_t)g0);
}
static float FromYou(Il2CppObject* tr) {
    if (!UAlive(tr)) return -1;
    Vec3 p = GetPos(tr), m = g_myHeadPos;
    return sqrtf((p.x - m.x) * (p.x - m.x) + (p.y - m.y) * (p.y - m.y) + (p.z - m.z) * (p.z - m.z));
}
// Why a bleeding sound shouldn't be there (null: all is well)
static const char* BleedWrong(SoundWatch& w, Il2CppObject* body, double now) {
    if (!UAlive(body)) return "its enemy is gone";
    if (BS.mEnabled) {
        Il2CppObject* on = SafeInvoke(BS.mEnabled, body, nullptr, "looking whether an enemy is switched on");
        if (on && !*(bool*)((char*)on + 0x10)) return "its enemy is switched off";
    }
    if (BS.offFx && !UAlive(RefAt(body, BS.offFx))) return "what it came from is gone";
    float r = *(float*)((char*)body + S.offBleedRate);
    if (r != w.rate) w.rate = r, w.rateAt = now;
    if (!(r > 0.001f)) return "its enemy doesn't bleed";
    if (BS.offHas && !*(bool*)((char*)body + BS.offHas)) return "its enemy has no mustard";
    return now - w.rateAt > 3.0 ? "its enemy stands still in time" : nullptr;  // it wears off every frame
}
static void SoundWatchFrame(double now) {
    static double at = -1e9;
    if (LingerOff() || !FX.offPsState || (now >= at && now - at < 0.2)) return;
    at = now;
    if (!BS.tried) {
        BS.tried = true;
        BS.offSound = S.SosigBody ? FieldOff(S.SosigBody, "bleedPlayingSound") : 0;
        BS.offHas = S.SosigBody ? FieldOff(S.SosigBody, "hasMustard") : 0;
        BS.offFx = S.SosigBody ? FieldOff(S.SosigBody, "bleedFX") : 0;
        Il2CppClass* B = FindClass("UnityEngine", "Behaviour");
        BS.mEnabled = B ? FindMethod(B, "get_isActiveAndEnabled", 0) : nullptr;
        LOG("60: sounds that go on for nothing: bleeding %s, blades %s", BS.offSound && S.offBleedRate ? "watched" : "not watched (something wasn't found)", FX.mPsSetParam ? "watched" : "not watched");
    }
    for (auto& e : g_enemies) {
        Il2CppObject* body = BS.offSound && S.offBleedRate && Alive(e.sosig) ? SosigBodyOf(e.sosig) : nullptr;
        Il2CppObject* snd = UAlive(body) ? RefAt(body, BS.offSound) : nullptr;
        if (!snd) continue;
        SoundWatch* had = nullptr;
        for (auto& w : g_soundWatch)
            if (il2cpp_gchandle_get_target(w.snd) == snd) had = &w;
        if (had && had->kind == SW_BLEED) continue;
        if (had) had->kind = SW_BLEED, had->rateAt = now, had->body = il2cpp_gchandle_new(body, false);
        else if (g_soundWatch.size() < 160) WatchSound(snd, nullptr, body, SW_BLEED, 0);
    }
    for (size_t i = 0; i < g_soundWatch.size();) {
        SoundWatch& w = g_soundWatch[i];
        Il2CppObject* snd = il2cpp_gchandle_get_target(w.snd);
        Il2CppObject* on = w.on ? il2cpp_gchandle_get_target(w.on) : nullptr;
        const int state = snd ? *(int*)((char*)snd + FX.offPsState) : 3;  // 0 waits, 1 plays, 2 paused, 3 over
        bool done = state == 3;
        const double age = now - w.at;
        if (!done && state == 2) {
            w.badSince = 0, w.rateAt = now;
        } else if (!done && w.kind == SW_BLEED) {
            Il2CppObject* body = il2cpp_gchandle_get_target(w.body);
            const char* why = BleedWrong(w, body, now);
            if (!why) w.badSince = 0;
            else if (!w.badSince) w.badSince = now;
            else if (now - w.badSince > 0.5) {  // the game had its chance: it looks every frame
                static int logs = 0;
                if (LogMore(logs, 40)) LOG("60: a bleeding sound went on for nothing, %s: stopped", why);
                StopSound(snd, "ending a bleeding sound");
                if (UAlive(body) && RefAt(body, BS.offSound) == snd) {
                    *(void**)((char*)body + BS.offSound) = nullptr;
                    // with nothing to spray from, the game's own look at the bleeding breaks off there every frame
                    if (BS.offFx && !UAlive(RefAt(body, BS.offFx))) *(float*)((char*)body + S.offBleedRate) = 0;
                }
                done = true;
            }
        } else if (!done && w.kind == SW_BLADE && age > kBladeSound) {
            if (!w.faded && FX.mPsSetParam && state == 1) {
                float one = 1;
                void* a[2] = {il2cpp_string_new("Stop_Allow_Fadeout"), &one};
                SafeInvoke(FX.mPsSetParam, snd, a, "letting a sound fade");
                w.faded = true;
            } else if (age > kBladeSound + 1.5) {
                static int logs = 0;
                if (LogMore(logs, 40)) LOG("60: the sound of %s blade going into an enemy still played after %.1f s, %.0f m from you: stopped", w.theirs ? "your friend's" : "your", age, FromYou(on));
                StopSound(snd, "ending a blade's sound");
                done = true;
            }
        } else if (!done && w.kind == SW_OTHER && age > kLongSound) {
            static std::vector<uint32_t> told;
            if (std::find(told.begin(), told.end(), w.guid) == told.end() && told.size() < 40) {
                told.push_back(w.guid);
                char nm[48] = "nothing there any more";
                if (UAlive(on)) ObjName(on, nm, sizeof(nm));
                LOG("60: a sound that goes on: event %08x at \"%s\", %.0f m from you%s, %.0f s so far (only written down)", w.guid, nm, FromYou(on), w.theirs ? ", your friend's" : "", age);
            }
            done = true;
        }
        if (!done) { i++; continue; }
        FreeHandle(w.snd), FreeHandle(w.on), FreeHandle(w.body);
        g_soundWatch.erase(g_soundWatch.begin() + i);
    }
}

static void DullSound(Il2CppObject* playing, Il2CppObject* params);  // shotwall.inc
static Il2CppObject* hk_PlaySound(Il2CppObject* self, uint64_t g0, uint64_t g1, Il2CppObject* params, const MethodInfo* mi) {
    Il2CppObject* r = orig_PlaySound(self, g0, g1, params, mi);
    if (g_dullBy && r && params && FX.soundOk) DullSound(r, params);
    if (r && params && FX.soundOk) NoteSoundPlayed(g0, params, r);
    if (!g_fxReplay && g_grindGuid[0] && g0 == g_grindGuid[0] && g1 == g_grindGuid[1] && !LoopEndOff()) {  // LOOPS: not the friend's business: they see you go
        KeepSound(r, SND_OWN_GRINDER, 1.5, g0, 0, "the grinder's own");
        return r;
    }
    if (!g_fxReplay && params && FX.soundOk && NetOn()) OnSoundPlayed(g0, g1, params, r);
    return r;
}

// The shooter's game plays its own gun as heard at the ear
static float FriendShotVolume(float d, float fmodMin, float fmodMax) {
    if (TEST_SWITCH("FALLOFF_OFF")) return 1;
    // FARLOUD_OFF: full within 8 m
    float full = TEST_SWITCH("FARLOUD_OFF") || TEST_SWITCH("FARSHOT_OFF") ? 8.f : TEST_SWITCH("FAR12_OFF") ? 10.f : 12.f;
    float want = d <= full ? 1 : full / d;
    if (TEST_SWITCH("FARSHOT_OFF")) {  // counts what the sound says of its own fall-off
        float own = fmodMax > fmodMin && fmodMin > 0 && d > fmodMin ? fmodMin / d : 1;
        want /= own > 0.01f ? own : 0.01f;
    } else if (fmodMax > 0 && d > 2 * fmodMax)
        want *= 0.5f;
    static const bool hear = !TEST_SWITCH("FARHEAR_OFF");
    if (hear) want = fmaxf(want, d <= 60 ? 0.10f : d <= 250 ? 0.10f - 0.02f * (d - 60) / 190 : 0.08f * 250 / d);
    return want > 1 ? 1 : want < 0.03f ? 0.03f : want;
}
struct ShotFade { GcHandle h; float d; double until; uint32_t kind; float wall; };
static void ShotWallAsk(Il2CppObject* playing, float much, double now);  // shotwall.inc
static void ShotWallFrame(double now);
static void DullFrame(double now);
static std::vector<ShotFade> g_shotFades;
static void FadesFrame(double now) {  // the sound starts after the delay sound takes to travel: then it's turned down
    for (size_t i = 0; i < g_shotFades.size();) {
        ShotFade& f = g_shotFades[i];
        Il2CppObject* p = il2cpp_gchandle_get_target(f.h);
        if (p && !FX.offPsInstance) FX.offPsInstance = FieldOff(il2cpp_object_get_class(p), "FmodEventInstance");
        void* inst = p && FX.offPsInstance ? *(void**)((char*)p + FX.offPsInstance) : nullptr;
        if (inst || !p || now > f.until) {
            if (inst) {
                float mn = 0, mx = 0;
                if (FX.mEvMinMax) ((int (*)(void*, float*, float*, const MethodInfo*))MethodPtr(FX.mEvMinMax))((char*)p + FX.offPsInstance, &mn, &mx, FX.mEvMinMax);
                float v = FriendShotVolume(f.d, mn, mx);
                ShotWallAsk(p, f.wall, now);
                ((int (*)(void*, float, const MethodInfo*))MethodPtr(FX.mEvSetVolume))((char*)p + FX.offPsInstance, v, FX.mEvSetVolume);
                static std::vector<uint32_t> told;
                bool seen = false;
                for (uint32_t k : told) seen |= k == f.kind;
                if (!seen && told.size() < 30) {
                    told.push_back(f.kind);
                    LOG("your friend's shot %.0f m away: the sound itself fades from %.1f to %.1f m; played at %.0f %% volume", f.d, mn, mx, v * 100);
                }
            }
            il2cpp_gchandle_free(f.h);
            g_shotFades.erase(g_shotFades.begin() + i);
            continue;
        }
        i++;
    }
    ShotWallFrame(now);
    DullFrame(now);
}

struct SoundIn {
    uint32_t guid[4];
    uint8_t fl;
    Vec3 pos;
    float intensity, delay, interval;
    uint32_t group, strength, surface;
    std::vector<std::pair<std::string, float>> extra;
    bool Gun() const { return (fl & SF_GUNSHOT) && FX.Gunshot && FX.mGunshotCtor; }
    float Extra(const char* name, float none) const {
        for (auto& e : extra)
            if (e.first == name) return e.second;
        return none;
    }
};
static bool ReadSoundBody(Rd& r, SoundIn* in) {
    for (uint32_t& g : in->guid) g = r.u32();
    in->fl = r.u8();
    if (!GetV(r, &in->pos)) return false;
    in->intensity = r.f(), in->delay = r.f();
    in->group = r.u32();
    in->interval = r.f();
    in->extra.resize(r.u8() & 7);
    for (auto& e : in->extra) e.first = r.str(), e.second = r.f();
    in->strength = in->surface = 0;
    if (in->fl & SF_IMPACT) in->strength = r.u32(), in->surface = r.u32();
    return !r.bad && isfinite(in->intensity) && isfinite(in->delay) && isfinite(in->interval);
}
// Plays it here, on a transform or (none) where it was
static bool PlaySoundIn(const SoundIn& in, Il2CppObject* tr, Il2CppObject** playing) {
    static CachedSingleton audio;
    Il2CppObject* a = FX.soundOk && g_cfg.shareSounds ? Single(audio, FX.Audio) : nullptr;
    if (!a) return false;
    bool gun = in.Gun(), impact = (in.fl & SF_IMPACT) && FX.ObjImpact && !TEST_SWITCH("IMPACTSOUND_OFF");
    Il2CppObject* p = il2cpp_object_new(gun ? FX.Gunshot : impact ? FX.ObjImpact : FX.SoundParams);
    if (!p || !SafeCall(gun ? FX.mGunshotCtor : impact ? FX.mImpactCtor : FX.mParamsCtor, p, nullptr, "preparing a sound")) return false;
    if (UAlive(tr)) StoreRef(p, (char*)p + FX.spTransform, tr);
    memcpy((char*)p + FX.spWorld, &in.pos, 12);
    *(float*)((char*)p + FX.spDelay) = in.delay < 0 ? 0 : in.delay > 5 ? 5 : in.delay;
    *(bool*)((char*)p + FX.spNoReverb) = (in.fl & SF_NOREVERB) != 0;
    // the shooter's game plays its own gun without the delay sound takes to travel, as if at your ear
    *(bool*)((char*)p + FX.spSkip) = (in.fl & SF_SKIPDELAY) != 0 && !gun;
    // Played for the friend like that, every shot sounded right next to you
    *(uint32_t*)((char*)p + FX.spGroup) = gun && in.group == 0 ? 3 : in.group;
    *(float*)((char*)p + FX.spInterval) = in.interval;
    if (gun) {
        *(bool*)((char*)p + FX.gsSubsonic) = (in.fl & SF_SUBSONIC) != 0;
        *(float*)((char*)p + FX.gsIntensity) = in.intensity;
    }
    if (impact) {  // how hard, and on what: without them the game plays it as next to nothing
        *(float*)((char*)p + FX.oiIntensity) = in.intensity;
        *(uint32_t*)((char*)p + FX.oiStrength) = in.strength;
        *(uint32_t*)((char*)p + FX.oiSurface) = in.surface;
    }
    if (!in.extra.empty() && FX.ParamTuple && FX.spExtra) {
        void* arr = il2cpp_array_new(FX.ParamTuple, in.extra.size());
        for (size_t i = 0; arr && i < in.extra.size(); i++) {
            char* e = (char*)arr + 0x20 + i * 16;
            StoreRef(arr, e, (Il2CppObject*)il2cpp_string_new(in.extra[i].first.c_str()));
            *(float*)(e + 8) = in.extra[i].second;
        }
        if (arr) StoreRef(p, (char*)p + FX.spExtra, (Il2CppObject*)arr);
    }
    void* args[2] = {(void*)in.guid, p};
    DullBy walls(gun ? 0 : DL_FRIEND);  // a shot: ShotBehindWalls
    g_fxReplay = true;
    *playing = SafeInvoke(FX.mPlay, a, args, "playing your friend's sound");
    g_fxReplay = false;
    return true;
}

// 0.70 SoundParams.Apply sets the event's own "occlusion" from one line and a curve that says next to nothing at a few metres
static float ShotBehindWalls(const SoundIn& in, Il2CppObject* playing, Vec3 me) {
    if (!in.Gun() || !playing || !FX.mPsSetParam || !PieceOn("SHOTWALL_OFF")) return 0;
    const SoundWalls w = WallsBetween(me, in.pos);
    float v = WallDull(w);
    if (v <= 0) return 0;
    void* a[2] = {il2cpp_string_new("occlusion"), &v};
    SafeInvoke(FX.mPsSetParam, playing, a, "a shot behind a wall");
    static int logs = 0;
    if (LogMore(logs, 20)) LOG("your friend's shot comes through %d wall(s)%s: dulled by %.2f (28)", w.walls, w.corner ? ", round a corner" : "", v);
    return v;
}
static void PlayFriendSound(Rd& r) {
    uint32_t id = r.u32();
    SoundIn in;
    if (!ReadSoundBody(r, &in) || (id && OwnClickTheirs(id, (const uint8_t*)in.guid))) return;
    NetItem* n = NetById(id);
    Il2CppObject* go = n && !n->mine && !n->stored && CopyAlive(*n) ? (n->lookalike ? n->lookGo : KeyGo(n->key)) : nullptr;
    Il2CppObject* playing = nullptr;
    if (!PlaySoundIn(in, UAlive(go) ? CallObj0(U.mGoGetTransform, go) : nullptr, &playing)) return;
    if ((in.fl & SF_TEAR) && playing) {
        g_tears.push_back({il2cpp_gchandle_new(playing, false), NowSec() + kTearFor});
        static int logs = 0;
        if (LogMore(logs, 10)) LOG("your friend tears a box open: the sound plays here for a moment (105)");
    }
    bool gun = in.Gun();
    uint64_t g0;
    memcpy(&g0, in.guid, 8);
    KeepSound(playing, SND_FRIEND, 20.0, g0, id, "your friend's");
    Vec3 me = g_myHeadPos, pos = in.pos;
    const float wall = ShotBehindWalls(in, playing, me);
    float far = sqrtf((pos.x - me.x) * (pos.x - me.x) + (pos.y - me.y) * (pos.y - me.y) + (pos.z - me.z) * (pos.z - me.z));
    if (gun && playing && FX.mEvSetVolume && g_shotFades.size() < 64)
        g_shotFades.push_back({il2cpp_gchandle_new(playing, false), far, NowSec() + 6.0, in.guid[0] ^ in.guid[1], wall});
    FXLOG_IF(gun, "your friend's sound%s %s (%s, %.1f m from you%s)", gun ? " (a shot)" : "", playing ? "played" : "gave nothing to play",
          go ? NN(*n) : "by position", far, (in.fl & SF_SKIPDELAY) ? ", sent without delay" : "");
}

// The friend's blade or club on an enemy: from the same part of ours
static void PlayFriendEnemySound(Rd& r) {
    uint32_t net = r.u32();
    uint8_t link = r.u8();
    SoundIn in;
    if (!ReadSoundBody(r, &in) || TEST_SWITCH("MELEESOUND_OFF")) return;
    double now = NowSec();
    for (auto& s : g_localEnemySounds)
        if (s.net == net && s.link == link && now - s.at < 0.25 && !memcmp(&s.g0, in.guid, 16)) {
            MELEELOG(ML_HEARD, "your friend's melee sound on an enemy (part %d): skipped, played here already", link);
            return;
        }
    EnemyInfo* e = EnemyByNet(net);
    Il2CppObject* l = e && Alive(e->sosig) ? LinkByIndex(SosigBodyOf(e->sosig), link) : nullptr;
    Il2CppObject *tr = CompTransform(l), *playing = nullptr;
    if (!PlaySoundIn(in, tr, &playing)) return;
    KeepSound(playing, SND_FRIEND, 20.0, 0, 0, "your friend's, on an enemy");
    MELEELOG(ML_HEARD, "your friend's melee sound on an enemy (part %d): %s %s", link, playing ? "played" : "gave nothing to play", UAlive(tr) ? "at its part" : "by position");
    // The blade goes in and comes out again: the game then lets the first sound fade
    float in01 = in.Extra("OutIn", -1);
    if (in01 < 0 || !FX.mPsSetParam || !FX.offPsState) return;
    for (size_t i = 0; i < g_cutStarts.size();) {
        if (g_cutStarts[i].net != net) { i++; continue; }
        Il2CppObject* was = il2cpp_gchandle_get_target(g_cutStarts[i].h);
        float one = 1;
        void* a[2] = {il2cpp_string_new("Stop_Allow_Fadeout"), &one};
        if (in01 < 0.5f && was && *(int*)((char*)was + FX.offPsState) == 1) SafeInvoke(FX.mPsSetParam, was, a, "letting a sound fade");
        il2cpp_gchandle_free(g_cutStarts[i].h);
        g_cutStarts.erase(g_cutStarts.begin() + i);
        if (LingerOff()) break;  // 60: only the oldest, before: a second blade's went on
    }
    if (in01 >= 0.5f && playing && g_cutStarts.size() < 32) g_cutStarts.push_back({net, il2cpp_gchandle_new(playing, false), now});
}

// ==== shots ====

struct ProjectileBuild { uint64_t entity, manager; };
// Where the shots of the last moments went, yours and the friend's (wounds.inc: whose hole is it?)
struct ShotLine { Vec3 at, way; double t; bool mine; };
static ShotLine g_shotLines[96] = {};
static uint32_t g_shotLineNo = 0;
static void NoteShotLine(Vec3 at, Vec3 v, bool mine) {
    const float n = sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
    if (n > 1) g_shotLines[g_shotLineNo++ % 96] = {at, {v.x / n, v.y / n, v.z / n}, NowSec(), mine};
}
// How far a place is from the nearest line of a shot, less what a bullet drops and strays on its way
static float ShotLineDist(Vec3 p, bool mine, double now) {
    float best = 1e9f;
    for (auto& s : g_shotLines) {
        if (s.mine != mine || !(s.t > 0) || now - s.t > 1.5) continue;
        const Vec3 d = {p.x - s.at.x, p.y - s.at.y, p.z - s.at.z};
        const float along = d.x * s.way.x + d.y * s.way.y + d.z * s.way.z;
        if (along < -0.3f) continue;
        const float off = sqrtf(fmaxf(0, d.x * d.x + d.y * d.y + d.z * d.z - along * along)) - 0.01f * along;
        best = fminf(best, fmaxf(0, off));
    }
    return best;
}
typedef void (*FireFn)(Il2CppObject*, Il2CppObject*, Il2CppObject*, const MethodInfo*);
typedef ProjectileBuild (*SpawnFn)(Il2CppObject*, uint64_t, Vec3, const MethodInfo*);
static FireFn orig_Fire = nullptr;
static SpawnFn orig_Spawn = nullptr;
static struct { bool on; int n; Vec3 v[kMaxPellets]; } g_shot;  // the shot being fired right now

static void SosigPellet(Vec3* vel);  // sosigguns.inc: S3
static double g_myShotAt = -1e9, g_friendShotAt = -1e9;  // your last shot; the friend's last one shown here (S1)
static ProjectileBuild hk_Spawn(Il2CppObject* self, uint64_t prefab, Vec3 vel, const MethodInfo* mi) {
    if (g_shot.on && g_shot.n < kMaxPellets) g_shot.v[g_shot.n++] = vel;
    SosigPellet(&vel);
    return orig_Spawn(self, prefab, vel, mi);
}

static void* GunBarrels(Il2CppObject* gun) {
    const MethodInfo* m = UAlive(gun) ? MethodOfObject(gun, "GetBarrels", 0) : nullptr;
    return m ? SafeInvoke(m, gun, nullptr, "listing a gun's barrels") : nullptr;
}

// Whether a barrel's shot is suppressed, as FirearmBase.Fire works it out for its own noise
static bool SuppressMissing() { return FX.aiOk && !(FX.mMuzzleProps && FX.offCanSup && FX.offIsSup && FX.offSupAfter); }  // FeaturesOff
static bool ShotSuppressed(Il2CppObject* barrel) {
    static const bool off = TEST_SWITCH("SUPPRESS_OFF");
    if (off || !FX.mMuzzleProps || !FX.offCanSup || !FX.offIsSup || !FX.offSupAfter || !barrel) return false;
    if (!*(bool*)((char*)barrel + FX.offCanSup)) return false;
    void* arr = SafeInvoke(FX.mMuzzleProps, barrel, nullptr, "looking at what's on a muzzle");
    for (uint32_t i = 0, n = arr ? il2cpp_array_length(arr) : 0; i < n; i++) {
        char* p = (char*)ArrayAt(arr, i);
        if (!p) return false;
        if (*(bool*)(p + FX.offIsSup)) return true;
        if (!*(bool*)(p + FX.offSupAfter)) return false;
    }
    return false;
}

static void hk_Fire(Il2CppObject* self, Il2CppObject* chamber, Il2CppObject* barrel, const MethodInfo* mi) {
    NetItem* n = NetOn() && !g_fxReplay ? NetItemAt(CompTransform(self)) : nullptr;
    if (n && !n->mine) return;  // a copy of the friend's gun never fires by itself
    if (!g_fxReplay) g_myShotAt = NowSec();
    uint32_t def = 0, id = n ? n->id : 0;
    if (n && FX.shotOk && chamber && barrel && FxOn()) {
        NetItem::RoundList l = ReadHolder(*(Il2CppObject**)((char*)chamber + NA.offChamberHolder));
        if (!l.empty() && !l[0].second) def = l[0].first;  // an empty or spent one: just a click
    }
    if (!def) {
        orig_Fire(self, chamber, barrel, mi);
        return;
    }
    Il2CppObject* mt = SafeInvoke(FX.mMuzzleT, barrel, nullptr, "finding a muzzle");
    Pose muzzle = ReadPose(UAlive(mt) ? mt : CompTransform(self));
    uint8_t idx = 0;
    if (void* bs = GunBarrels(self))
        for (uint32_t i = 0; i < il2cpp_array_length(bs) && i < 255; i++)
            if (ArrayAt(bs, i) == barrel) idx = (uint8_t)i;
    g_shot.on = true;
    g_shot.n = 0;
    orig_Fire(self, chamber, barrel, mi);
    g_shot.on = false;
    Wr w;
    w.u8(FE_SHOT);
    w.u32(id);
    w.u32(def);
    w.u8(idx);
    w.pose(muzzle);
    w.u8((uint8_t)g_shot.n);
    for (int i = 0; i < g_shot.n; i++) PutV(w, g_shot.v[i]), NoteShotLine({muzzle.px, muzzle.py, muzzle.pz}, g_shot.v[i], true);
    const bool quiet = ShotSuppressed(barrel);
    w.u8(quiet);
    FxQueue(w.s);
    if ((n = NetById(id))) {
        n->dirty = true;
        FXLOG("shot with %s sent (%d projectiles%s)", NN(*n), g_shot.n, quiet ? ", suppressed" : "");
    }
}

// The friend's projectiles, harmless: they fly, trace and hit, but take nothing from anyone
static int SpawnHarmless(uint32_t defHash, Il2CppObject* muzzleT, Vec3 at, const Vec3* v, int count) {
    static bool broken = false;
    if (broken || !FX.shotOk || !count) return 0;
    Il2CppObject* rd = MakeRound(defHash, true);
    Il2CppObject* roundDef = rd ? SafeInvoke(FX.mRoundDef, rd, nullptr, "reading a round") : nullptr;
    Il2CppObject* proj = UAlive(roundDef) ? SafeInvoke(FX.mProjDef, roundDef, nullptr, "reading a projectile") : nullptr;
    Il2CppObject* world = nullptr;
    il2cpp_field_static_get_value(FX.ballisticsInstance, &world);
    if (!UAlive(proj) || !world) return 0;
    void* a0[1] = {proj};
    Il2CppObject* baked = SafeInvoke(FX.mBaked, nullptr, a0, "preparing a projectile");
    if (!baked) return 0;
    uint64_t prefab;
    memcpy(&prefab, (char*)baked + 0x10, 8);
    int made = 0;
    for (int i = 0; i < count; i++) {
        Vec3 vel = v[i];
        void* a1[2] = {&prefab, &vel};
        Il2CppObject* boxed = SafeInvoke(FX.mSpawn, world, a1, "showing your friend's shot");
        if (!boxed) break;
        ProjectileBuild b;
        memcpy(&b, (char*)boxed + 0x10, sizeof(b));
        // first of all: no damage
        float harmless[3] = {0, 0, 0};
        void* a2[2] = {&b.entity, harmless};
        if (!SafeCall(FX.mAddDamage, &b.manager, a2, "making your friend's shot harmless")) {
            void* a3[1] = {&b.entity};
            SafeCall(FX.mDestroyEntity, &b.manager, a3, "taking a projectile back");
            broken = true;
            LOG("your friend's shots are shown without projectiles");
            break;
        }
        alignas(16) static char nobody[0x400];  // a DamageSource of nobody: never counted as yours
        memset(nobody, 0, sizeof(nobody));
        void *a4[1] = {&at}, *a5[1] = {nobody}, *a6[3] = {&b, muzzleT, &vel};
        SafeCall(FX.mAt, &b, a4, "placing a projectile");
        SafeCall(FX.mSource, &b, a5, "marking a projectile");
        if (UAlive(muzzleT)) SafeCall(FX.mIgnore, nullptr, a6, "freeing a projectile from its gun");
        made++;
    }
    return made;
}

static void MakeNoise(Vec3 at, Vec3 vel, bool suppressed) {  // enemies here hear the friend's shot as well
    static CachedSingleton ai;
    Il2CppObject* mgr = FX.aiOk ? Single(ai, S.AIManager) : nullptr;
    Il2CppObject* sounds = mgr ? *(Il2CppObject**)((char*)mgr + FX.offDefaultSounds) : nullptr;
    if (!sounds) return;
    bool subsonic = vel.x * vel.x + vel.y * vel.y + vel.z * vel.z <= 340.f * 340.f;
    void* a[2] = {&subsonic, &suppressed};
    Il2CppObject* ref = SafeInvoke(FX.mGetGunshot, sounds, a, "a shot's noise");  // a boxed content reference
    const MethodInfo* get = ref ? FindMethod(il2cpp_object_get_class(ref), "GetAsset", 0) : nullptr;
    Il2CppObject* prof = get ? SafeInvoke(get, (char*)ref + 0x10, nullptr, "a shot's noise") : nullptr;
    int team = 0;  // the player's
    void* a2[3] = {prof, &at, &team};
    if (UAlive(prof)) SafeCall(FX.mAiSound, mgr, a2, "a shot's noise");
}

static void PlayFriendShot(Rd& r) {
    uint32_t id = r.u32(), def = r.u32();
    uint8_t idx = r.u8();
    Pose muzzle = r.pose();
    int count = r.u8();
    Vec3 v[kMaxPellets];
    if (r.bad || count > kMaxPellets) return;
    for (int i = 0; i < count; i++)
        if (!GetV(r, &v[i])) return;
    const bool quiet = r.u8() == 1;
    if (r.bad) return;
    NetItem* n = NetById(id);
    Il2CppObject *mt = nullptr, *barrel = nullptr;
    if (n && !n->mine && !n->lookalike && UAlive(n->key)) {
        void* bs = GunBarrels(GunOf(*n));
        if (bs && idx < il2cpp_array_length(bs)) barrel = (Il2CppObject*)ArrayAt(bs, idx);
        if (barrel && FX.mMuzzleT) mt = SafeInvoke(FX.mMuzzleT, barrel, nullptr, "finding a muzzle");
    }
    Vec3 at = {muzzle.px, muzzle.py, muzzle.pz};
    g_fxReplay = true;
    g_friendShotAt = NowSec();
    for (int i = 0; i < count; i++) NoteShotLine(at, v[i], false);
    int made = SpawnHarmless(def, mt, at, v, count);
    bool flash = false;
    if (barrel && UAlive(mt) && FX.flashOk) {
        static CachedSingleton flashes;
        Il2CppObject* dev = SafeInvoke(FX.mLastMuzzle, barrel, nullptr, "finding a muzzle");
        bool own = UAlive(dev) && *(bool*)((char*)dev + FX.offOverrideVfx);
        Il2CppObject* vfx = own ? SafeInvoke(FX.mDeviceVfx, dev, nullptr, "finding a muzzle flash")
                                : SafeInvoke(FX.mBarrelVfx, barrel, nullptr, "finding a muzzle flash");
        Il2CppObject* mgr = Single(flashes, FX.Flash);
        float full = 1;
        void* a[4] = {vfx, mt, &full, &full};
        flash = UAlive(vfx) && mgr && SafeCall(FX.mFlash, mgr, a, "a muzzle flash");
    }
    if (count) MakeNoise(at, v[0], quiet);
    static int told = -1;
    static int logs = 0;
    if (count && FX.aiOk && told != quiet && LogMore(logs, 20)) {
        told = quiet;
        LOG("your friend's shots are %s now: the enemies here hear them so", quiet ? "suppressed" : "not suppressed");
    }
    g_fxReplay = false;
    FXLOG("your friend's shot (%s): %d of %d projectiles, muzzle flash %s", n ? NN(*n) : "gun not here", made, count,
          flash ? "yes" : "no");
}

// ==== casings ====

typedef void (*RoundUpdateFn)(Il2CppObject*, const MethodInfo*);
static RoundUpdateFn orig_RoundUpdate = nullptr;
// But their copy of the gun is shown a moment later than the real one
struct Casing {
    GcHandle h; uint32_t gun; int frames; double at; bool done; bool theirs = false, waits = false;
    uint16_t no = 0;         // the owner's number for it
    uint8_t who = 0;         // theirs: whose
    bool has = false, lies = false, free = false;  // measured; told where it lies; theirs: touches nothing yet
    Pose rel = {}, from = {}, to = {};
    Vec3 lin = {}, ang = {};
    float born = 0;          // by the game's clock: slow motion counts
    double look = 0, slides = 0;
    int still = 0;
    Vec3 last = {}; bool seen = false; int saved = 0;  // theirs: where it was a frame ago; how often a floor held it here
};
static std::vector<Casing> g_casings;  // spent rounds lying about; not done: still to be told to the friend

static uint16_t g_casingNo = 0;
static bool CasingSync() { return PieceOn("CASINGSYNC_OFF"); }
static float CasingClock() { return ST.mTime && MethodPtr(ST.mTime) ? GameTime() : (float)NowSec(); }
static Il2CppObject* RoundBody(Il2CppObject* round);
static Vec3 CasingVec(Il2CppObject* rb, const MethodInfo* m) { return rb && m && MethodPtr(m) ? ((Vec3(*)(Il2CppObject*, const MethodInfo*))MethodPtr(m))(rb, m) : Vec3{0, 0, 0}; }
static void CasingMeasure(Casing& c, Il2CppObject* o) {  // from the gun it came out of, or from the world
    NetItem* g = c.gun ? NetById(c.gun) : nullptr;
    if (NetItem* on = g ? HostOf(*g) : nullptr) c.gun = on->id, g = on;  // nearest was the magazine or the scope
    if (!g || !UAlive(g->key)) c.gun = 0, g = nullptr;
    const Pose base = g ? GoPose(KeyGo(g->key)) : Pose{0, 0, 0, 0, 0, 0, 1};
    const Quat back = QInv({base.qx, base.qy, base.qz, base.qw});
    Il2CppObject* rb = RoundBody(o);
    c.rel = PoseRel(base, ReadPose(CompTransform(o))), c.lin = QRot(back, CasingVec(rb, FX.mGetLin)), c.ang = QRot(back, CasingVec(rb, FX.mGetAng));
    c.born = CasingClock(), c.has = true;
}
static void PutShort(Wr& w, float v, float unit) { v = roundf(v / unit), w.u16((uint16_t)(int16_t)(std::isfinite(v) ? fmaxf(-32767, fminf(32767, v)) : 0)); }
static float GetShort(Rd& r, float unit) { return (float)(int16_t)r.u16() * unit; }
static void PutShorts(Wr& w, Vec3 v, float unit) { PutShort(w, v.x, unit), PutShort(w, v.y, unit), PutShort(w, v.z, unit); }
static Vec3 GetShorts(Rd& r, float unit) { Vec3 v; v.x = GetShort(r, unit), v.y = GetShort(r, unit), v.z = GetShort(r, unit); return v; }
static void PutTurn(Wr& w, const Pose& p) { PutShort(w, p.qx, 1 / 32767.f), PutShort(w, p.qy, 1 / 32767.f), PutShort(w, p.qz, 1 / 32767.f), PutShort(w, p.qw, 1 / 32767.f); }
static bool GetTurn(Rd& r, Pose* p) {
    Quat q; q.x = GetShort(r, 1 / 32767.f), q.y = GetShort(r, 1 / 32767.f), q.z = GetShort(r, 1 / 32767.f), q.w = GetShort(r, 1 / 32767.f);
    const float l = sqrtf(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    if (!(l > 0.5f)) return false;
    p->qx = q.x / l, p->qy = q.y / l, p->qz = q.z / l, p->qw = q.w / l;
    return true;
}
static void CasingTouches(Il2CppObject* o, bool on) {
    Il2CppObject* rb = H.mRbDetect ? RoundBody(o) : nullptr;
    if (rb) ((void (*)(Il2CppObject*, bool, const MethodInfo*))MethodPtr(H.mRbDetect))(rb, on, H.mRbDetect);
}
static void CasingSpeed(Il2CppObject* o, Vec3 lin, Vec3 ang) {
    Il2CppObject* rb = RoundBody(o);
    if (rb && H.mRbLinVel) ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(H.mRbLinVel))(rb, lin, H.mRbLinVel);
    if (rb && H.mRbAngVel) ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(H.mRbAngVel))(rb, ang, H.mRbAngVel);
}
static bool CasingTaken(Il2CppObject* o) {  // somebody's thing by now
    Il2CppObject *go = CallObj0(H.mCompGameObject, o), *v = UAlive(go) ? GetComponent(go, NA.vrbType) : nullptr;
    return !UAlive(v) || KeyVrb(v) != v || NetByKey(v) || InAHand(v);
}
// It's small, thrown from a gun that isn't in the same place, and touches nothing at first
static bool CasingThrough(Vec3 a, Vec3 b, Vec3* at, Vec3* out);  // rackrounds.inc
static void CasingFloor(Casing& c, Il2CppObject* o, double now) {
    if (now - c.at > 4 || !PieceOn("CASINGFLOOR_OFF")) return;
    const Vec3 is = GetPos(CompTransform(o)), from = c.last;
    const bool had = c.seen;
    c.last = is, c.seen = true;
    Vec3 at, out;
    if (!had || c.saved >= 8 || CasingTaken(o) || !CasingThrough(from, is, &at, &out)) return;
    Vec3 v = CasingVec(RoundBody(o), FX.mGetLin);
    const float in = VDot(v, out);
    if (in < 0) v = VAdd(v, out, -1.25f * in);
    const Pose p = ReadPose(CompTransform(o));
    SetPosRot(CompTransform(o), at, {p.qx, p.qy, p.qz, p.qw});
    if (H.mRbSetPos && RoundBody(o)) ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(H.mRbSetPos))(RoundBody(o), at, H.mRbSetPos);
    CasingSpeed(o, VAdd({0, 0, 0}, v, 0.4f), {0, 0, 0});
    if (c.free) c.free = false, CasingTouches(o, true);
    c.last = at, c.saved++;
    static int logs = 0;
    if (LogMore(logs, 20)) NLOG("your friend's casing had gone through a floor or wall here %.2f s after it was thrown: held there (68)", now - c.at);
}
// One that was thrown, in every frame
static void CasingLives(Casing& c, Il2CppObject* o, double now) {
    if (c.theirs) {
        if (c.free && (CasingClock() - c.born > 0.04f || CasingClock() < c.born)) c.free = false, CasingTouches(o, true);
        if (!c.slides) return CasingFloor(c, o, now);
        if (CasingTaken(o)) return void(c.slides = 0);
        float k = (float)((now - c.slides) / 0.2);
        k = k > 1 ? 1.f : k * k * (3 - 2 * k);
        const Quat q = QNlerp({c.from.qx, c.from.qy, c.from.qz, c.from.qw}, {c.to.qx, c.to.qy, c.to.qz, c.to.qw}, k);
        SetPosRot(CompTransform(o), {c.from.px + (c.to.px - c.from.px) * k, c.from.py + (c.to.py - c.from.py) * k, c.from.pz + (c.to.pz - c.from.pz) * k}, q);
        CasingSpeed(o, {0, 0, 0}, {0, 0, 0});
        if (k >= 1) c.slides = 0;
        return;
    }
    if (!c.no || c.lies || now - c.look < 0.1 || !CasingSync()) return;
    c.look = now;
    const float v = VLen(CasingVec(RoundBody(o), FX.mGetLin));
    c.still = v < 0.05f ? c.still + 1 : 0;
    if (now - c.at > 20 || CasingTaken(o)) return void(c.lies = true);
    if (c.still < 3 || CasingClock() - c.born < 0.3f) return;  // at the top of its way it's slow for a moment too
    c.lies = true;
    if (!FxOn()) return;
    const Pose p = ReadPose(CompTransform(o));
    Wr w;
    w.u8(FE_CASING_LIES), w.u16(c.no), PutV(w, {p.px, p.py, p.pz}), PutTurn(w, p);
    FxQueue(w.s);
}
static void NoteFreshHull(Il2CppObject* round);  // loading.inc (68/99)
static bool IsSpentRound(Il2CppObject* storable) {
    if (!FX.casingOk || !UAlive(storable)) return false;
    Il2CppObject* go = CallObj0(H.mCompGameObject, storable);
    Il2CppObject* rd = UAlive(go) ? GetComponent(go, FX.roundType) : nullptr;
    rd = UAlive(rd) ? *(Il2CppObject**)((char*)rd + FX.offRoundData) : nullptr;
    return rd && *(bool*)((char*)rd + NA.offRoundFired);
}

// Unity calls Round.Update, so a swap sees it
static void hk_RoundUpdate(Il2CppObject* self, const MethodInfo* mi) {
    if (FX.casingOk && self && *(float*)((char*)self + FX.offDespawn) == 0 && NetOn()) {
        Il2CppObject* rd = *(Il2CppObject**)((char*)self + FX.offRoundData);
        if (rd && *(bool*)((char*)rd + NA.offRoundFired) && g_casings.size() < 400) {
            bool known = false;
            for (auto& c : g_casings) known |= il2cpp_gchandle_get_target(c.h) == self;
            if (!known) {
                NetItem* gun = FxOn() ? ItemNear(GetPos(CompTransform(self)), 0.8f) : nullptr;
                g_casings.push_back({il2cpp_gchandle_new(self, false), gun ? gun->id : 0, 0, NowSec(), !gun});
                if (gun && CasingSync()) CasingMeasure(g_casings.back(), self);
                NoteFreshHull(self);
            }
        }
    }
    orig_RoundUpdate(self, mi);
}

static Il2CppObject* RoundBody(Il2CppObject* round) {
    Il2CppObject* go = CallObj0(H.mCompGameObject, round);
    Il2CppObject* v = UAlive(go) ? GetComponent(go, NA.vrbType) : nullptr;
    Il2CppObject* rb = UAlive(v) ? VrbBody(v) : nullptr;
    return UAlive(rb) ? rb : nullptr;
}

static void SendCasings() {
    for (size_t i = 0; i < g_casings.size();) {
        Casing& c = g_casings[i];
        Il2CppObject* o = il2cpp_gchandle_get_target(c.h);
        if (!UAlive(o)) {
            il2cpp_gchandle_free(c.h);
            g_casings.erase(g_casings.begin() + i);
            continue;
        }
        i++;
        if (c.done) CasingLives(c, o, NowSec());
        if (c.done || ++c.frames < 3) continue;  // the gun throws it a moment after it appears
        c.done = true;
        Il2CppObject* rd = *(Il2CppObject**)((char*)o + FX.offRoundData);
        if (!rd || !FxOn()) continue;
        // 68/99: a hull you took out by hand is an item of yours, shared as such: dropped there as a casing too, the friend had it twice
        static const bool handOff = TEST_SWITCH("HULLHAND_OFF");
        Il2CppObject* hgo = handOff ? nullptr : CallObj0(H.mCompGameObject, o);
        Il2CppObject* hv = UAlive(hgo) ? GetComponent(hgo, NA.vrbType) : nullptr;
        // After 3 frames it's neither in a hand nor shared, and would be told as thrown out: one hull too many
        static const bool slideOff = TEST_SWITCH("HULLSLIDE_OFF");
        if (!slideOff && UAlive(hv) && !NetByKey(hv) && (InAHand(hv) || InAHand(KeyVrb(hv)) || InBundle(hv) || GetVrbKinematic(hv))) {
            static int logs = 0;
            if (!c.waits && LogMore(logs, 20)) LOG("a spent hull slides to your hand or is in it: not told as thrown out (68/99)");
            c.waits = true, c.done = false, c.frames = -6;  // off a bunch it's shared within 4 frames
            continue;
        }
        if (UAlive(hv) && (NetByKey(hv) || InAHand(hv) || InAHand(KeyVrb(hv)))) {
            static int logs = 0;
            if (LogMore(logs, 20)) LOG("a spent hull is in your hand: shared as an item, not as a casing too (68/99)");
            continue;
        }
        // one that was held back, or had no speed yet when it was first seen: as it is now
        if (!c.has || c.waits || VLen(c.lin) < 0.05f) CasingMeasure(c, o);
        if (!++g_casingNo) ++g_casingNo;
        c.no = g_casingNo;
        const float age = CasingClock() - c.born;
        Wr w;
        w.u8(FE_CASING), w.u16(c.no), w.u32(c.gun);
        w.u32(DefHashCached(*(Il2CppObject**)((char*)rd + NA.offRoundDef)));
        w.u8((uint8_t)(age > 0 && age < 0.1f ? age * 1000 : 0));
        PutV(w, {c.rel.px, c.rel.py, c.rel.pz}), PutTurn(w, c.rel), PutShorts(w, c.lin, 0.001f), PutShorts(w, c.ang, 0.01f);
        FxQueue(w.s);
        FXLOG("casing sent");
    }
}

static void FlyBecomes(uint32_t gun, uint32_t def, Pose* at, Vec3* v, Vec3* turn);  // rackrounds.inc
static void DropFriendCasing(Rd& r) {
    const uint16_t no = r.u16();
    const uint32_t gun = r.u32(), def = r.u32();
    const float age = r.u8() * 0.001f;
    Pose p = {};
    Vec3 at;
    if (!GetV(r, &at) || !GetTurn(r, &p)) return;
    p.px = at.x, p.py = at.y, p.pz = at.z;
    Vec3 lin = GetShorts(r, 0.001f), ang = GetShorts(r, 0.01f);
    if (r.bad || !FX.casingOk) return;
    if (gun) {  // out of their gun, as it's shown here now
        NetItem* g = NetById(gun);
        if (!g || !UAlive(g->key)) return;
        const Pose base = GoPose(KeyGo(g->key));
        const Quat q = {base.qx, base.qy, base.qz, base.qw};
        p = PoseMul(base, p), lin = QRot(q, lin), ang = QRot(q, ang);
    }
    p.px += lin.x * age, p.py += lin.y * age - 4.9f * age * age, p.pz += lin.z * age, lin.y -= 9.8f * age;
    FlyBecomes(gun, def, &p, &lin, &ang);  // your own hand racked it out: it flies here already
    Il2CppObject* rd = MakeRound(def, true);
    if (!rd) return;
    at = {p.px, p.py, p.pz};
    Quat q = {p.qx, p.qy, p.qz, p.qw};
    void* a[3] = {rd, &at, &q};
    g_fxReplay = true;
    Il2CppObject* o = SafeInvoke(FX.mInstantiateRound, nullptr, a, "dropping your friend's casing");
    g_fxReplay = false;
    if (!UAlive(o)) return;
    g_casings.push_back({il2cpp_gchandle_new(o, false), 0, 0, NowSec(), true, true});
    Casing& c = g_casings.back();
    c.no = no, c.who = (uint8_t)g_who, c.born = CasingClock();
    CasingSpeed(o, lin, ang);
    if (CasingSync() && H.mRbDetect) c.free = true, CasingTouches(o, false);
    FXLOG("your friend's casing dropped here");
}
static void FriendCasingLies(Rd& r) {
    const uint16_t no = r.u16();
    Vec3 at;
    Pose p = {};
    if (!GetV(r, &at) || !GetTurn(r, &p) || r.bad || !CasingSync()) return;
    p.px = at.x, p.py = at.y, p.pz = at.z;
    for (size_t i = g_casings.size(); i-- > 0;) {  // the newest: numbers come again
        Casing& c = g_casings[i];
        if (!c.theirs || c.no != no || c.who != (uint8_t)g_who) continue;
        Il2CppObject* o = il2cpp_gchandle_get_target(c.h);
        if (!UAlive(o) || CasingTaken(o)) return;
        const Pose is = ReadPose(CompTransform(o));
        const float off = VLen({is.px - p.px, is.py - p.py, is.pz - p.pz});
        static int logs = 0;
        if (LogMore(logs, 20)) NLOG("your friend's casing lies still: %.0f cm from where it lies here%s (68)", off * 100, off < 0.02f ? "" : ", it goes there");
        if (off < 0.02f) return;
        if (c.free) c.free = false, CasingTouches(o, true);
        if (off > 1.0f) return SetPosRot(CompTransform(o), at, {p.qx, p.qy, p.qz, p.qw}), CasingSpeed(o, {0, 0, 0}, {0, 0, 0});
        c.from = is, c.to = p, c.slides = NowSec();
        return;
    }
}

// 68: the friend picked up a spent hull
static uint16_t CasingNoOf(Il2CppObject* storable, int* thrower) {
    Il2CppObject* go = PieceOn("CASINGPICK_OFF") && UAlive(storable) ? CallObj0(H.mCompGameObject, storable) : nullptr;
    for (auto& c : g_casings) {
        Il2CppObject* o = go && c.no ? il2cpp_gchandle_get_target(c.h) : nullptr;
        if (!UAlive(o) || CallObj0(H.mCompGameObject, o) != go) continue;
        *thrower = c.theirs ? NumberOf(c.who) : MyNumber();
        return c.no;
    }
    return 0;
}
static void TakeCasing(uint32_t def, Vec3 at, int thrower, uint16_t no) {
    if (no && thrower >= 0 && PieceOn("CASINGPICK_OFF")) {
        for (size_t i = 0; i < g_casings.size(); i++) {
            Casing& c = g_casings[i];
            if (c.no != no || (c.theirs ? NumberOf(c.who) : MyNumber()) != thrower) continue;
            Il2CppObject* o = il2cpp_gchandle_get_target(c.h);
            if (UAlive(o) && CasingTaken(o)) return;  // yours by now
            if (UAlive(o)) DestroyLater(CallObj0(H.mCompGameObject, o));
            il2cpp_gchandle_free(c.h);
            g_casings.erase(g_casings.begin() + i);
            static int logs = 0;
            if (LogMore(logs, 20)) LOG("your friend picked up a casing: the very same one went here (68)");
            return;
        }
        return;
    }
    static const bool heightOff = TEST_SWITCH("HULLHEIGHT_OFF");
    size_t best = g_casings.size();
    float bestD = 2.0f * 2.0f;
    int other = 0;
    for (size_t i = 0; i < g_casings.size(); i++) {
        Il2CppObject* o = il2cpp_gchandle_get_target(g_casings[i].h);
        if (!UAlive(o) || !g_casings[i].done) continue;
        Il2CppObject* rd = *(Il2CppObject**)((char*)o + FX.offRoundData);
        if (!rd || DefHashCached(*(Il2CppObject**)((char*)rd + NA.offRoundDef)) != def) continue;
        Il2CppObject* go = CallObj0(H.mCompGameObject, o);
        Il2CppObject* v = UAlive(go) ? GetComponent(go, NA.vrbType) : nullptr;
        if (!UAlive(v) || KeyVrb(v) != v || NetByKey(v) || InAHand(v)) continue;
        Vec3 p = GetPos(CompTransform(o));
        float d = (p.x - at.x) * (p.x - at.x) + (p.y - at.y) * (p.y - at.y) + (p.z - at.z) * (p.z - at.z);
        if (!heightOff && d < 4.0f && fabsf(p.y - at.y) > 0.5f) {
            other++;
            continue;
        }
        if (d < bestD) bestD = d, best = i;
    }
    static int logs = 0;
    if (best == g_casings.size() && other && LogMore(logs, 20)) LOG("your friend has a spent hull that wasn't on the ground: the %d like it lying here stay (N3)", other);
    if (best == g_casings.size()) return;
    DestroyLater(CallObj0(H.mCompGameObject, il2cpp_gchandle_get_target(g_casings[best].h)));
    il2cpp_gchandle_free(g_casings[best].h);
    g_casings.erase(g_casings.begin() + best);
    FXLOG("your friend picked up a spent round: the one lying here went");
}

// ==== receiving ====

static void OnFxPacket(const char* buf, size_t len) {
    PER_FRIEND_N(uint32_t, 1024, seen);  // each one numbers their own
    PER_FRIEND(uint32_t, seenSession, 0);
    FxPacketHdr h;
    if (!NetOn() || !FX.tried || len < sizeof(h)) return;
    memcpy(&h, buf, sizeof(h));
    if (h.level != g_netLevel || !E.peerSession || h.session != E.peerSession) return;
    if (h.session != seenSession) {
        seenSession = h.session;
        memset(seen, 0, sizeof(seen));
    }
    size_t off = sizeof(h);
    for (int i = 0; i < h.count; i++) {
        FxEventHdr eh;
        if (off + sizeof(eh) > len) return;
        memcpy(&eh, buf + off, sizeof(eh));
        off += sizeof(eh);
        if (off + eh.len > len) return;
        std::string data(buf + off, eh.len);
        off += eh.len;
        g_fxGot++;
        if ((int32_t)(eh.seq - seen[eh.seq & 1023]) <= 0) continue;  // had it already (they come twice)
        g_fxNew++;
        seen[eh.seq & 1023] = eh.seq;
        g_fxHeardAt = NowSec();
        Rd r(data);
        switch (r.u8()) {
            case FE_SHOT: PlayFriendShot(r); break;
            case FE_SOUND_GOES: FriendSoundGoes(r); break;
            case FE_SOUND: PlayFriendSound(r); break;
            case FE_CASING: DropFriendCasing(r); break;
            case FE_CASING_LIES: FriendCasingLies(r); break;
            case FE_ENEMY_SOUND: PlayFriendEnemySound(r); break;
        }
    }
}

// ==== finding everything ====

static void ResolveWounds();  // wounds.inc
static void ResolveFx() {
    FX.tried = true;
    BurstFind();
    ResolveWounds();
    FX.Audio = FindClass("", "Audio");
    FX.SoundParams = FindClass("Footlong", "SoundParams");
    FX.Gunshot = FindClass("Footlong", "SoundParamsGunshot");
    if (FX.Audio && FX.SoundParams) {
        FX.mPlay = FindMethodP(FX.Audio, "PlaySound", 2, 1, "Footlong.SoundParams");
        FX.mParamsCtor = FindMethod(FX.SoundParams, ".ctor", 0);
        FX.spTransform = FieldOff(FX.SoundParams, "Transform");
        FX.spWorld = FieldOff(FX.SoundParams, "WorldPos");
        FX.spSkip = FieldOff(FX.SoundParams, "SkipDistanceDelay");
        FX.spDelay = FieldOff(FX.SoundParams, "AdditionalDelay");
        FX.spNoReverb = FieldOff(FX.SoundParams, "NoReverb");
        FX.spGroup = FieldOff(FX.SoundParams, "OcclusionGroup");
        FX.spInterval = FieldOff(FX.SoundParams, "OcclusionInterval");
        FX.spExtra = FieldOff(FX.SoundParams, "ExtraParameters");
        FX.ParamTuple = ElementClass(FieldClass(FX.SoundParams, "ExtraParameters"));
    }
    if (Il2CppClass* Ev = FindClass("FMOD.Studio", "EventInstance")) {
        FX.mEvSetVolume = FindMethod(Ev, "setVolume", 1);
        FX.mEvMinMax = FindMethod(Ev, "getMinMaxDistance", 2);
    }
    if (FX.Gunshot) {
        FX.mGunshotCtor = FindMethod(FX.Gunshot, ".ctor", 0);
        FX.gsSubsonic = FieldOff(FX.Gunshot, "Subsonic");
        FX.gsIntensity = FieldOff(FX.Gunshot, "Intensity");
        if (!FX.gsSubsonic || !FX.gsIntensity) FX.Gunshot = nullptr;
    }
    FX.ObjImpact = FindClass("Footlong", "SoundParamsObjectImpact");
    if (FX.ObjImpact) {
        FX.mImpactCtor = FindMethod(FX.ObjImpact, ".ctor", 0);
        FX.oiIntensity = FieldOff(FX.ObjImpact, "Intensity");
        FX.oiStrength = FieldOff(FX.ObjImpact, "Strength");
        FX.oiSurface = FieldOff(FX.ObjImpact, "SurfaceType");
        if (!FX.mImpactCtor || !FX.oiIntensity || !FX.oiStrength || !FX.oiSurface) FX.ObjImpact = nullptr;
    }
    if (Il2CppClass* Ps = NestedIn("", "Audio", "PlayingSound")) {
        FX.mPsSetParam = FindMethod(Ps, "SetParameterByName", 2);
        FX.offPsState = FieldOff(Ps, "<State>k__BackingField");
    }
    if (Il2CppClass* Body = FindClass("Footlong.AI", "SosigBody")) {
        static const char* names[6] = {"cutStartSound", "cutSound", "bluntHitSoundLarge", "bluntHitSoundMed", "bluntHitSoundSmall", "bluntHitSoundPunch"};
        for (int i = 0; i < 6; i++) ME.body[i] = FieldOff(Body, names[i]);
    }
    Il2CppClass *Blade = FindClass("Footlong", "MeleeBlade"), *Prof = FindClass("Footlong.Content", "AudioProfileMeleeBlade");
    if (Blade && Prof) {
        ME.offProfile = FieldOff(Blade, "<AudioProfile>k__BackingField");
        ME.offStab = FieldOff(Prof, "_stab");
        ME.offSlash = FieldOff(Prof, "_slash");
    }
    FX.soundOk = FX.mPlay && FX.mParamsCtor && FX.spTransform && FX.spWorld && FX.spSkip && FX.spDelay && FX.spNoReverb &&
                 FX.spGroup && FX.spInterval;
    ME.ok = FX.soundOk && S.offLinkIndex && S.offBodyLinks && (ME.body[3] || (ME.offProfile && ME.offStab));
    // shots
    FX.BallisticsK = FindClass("Footlong.Ballistics", "Ballistics");
    Il2CppClass* Firearm = FindClass("Footlong", "FirearmBase");
    Il2CppClass* Barrel = FindClass("Footlong.FirearmModules", "Barrel");
    Il2CppClass* EM = FindClass("Unity.Entities", "EntityManager");
    Il2CppClass* Dmg = FindClass("Footlong.Ballistics.Content", "DamageSettings");
    if (Barrel) {
        FX.mMuzzleT = FindMethod(Barrel, "get_MuzzleTransform", 0);
        FX.mLastMuzzle = FindMethod(Barrel, "get_LastMuzzle", 0);
        FX.mBarrelVfx = FindMethod(Barrel, "get_MuzzleVFX", 0);
        FX.mMuzzleProps = FindMethod(Barrel, "get_MuzzleProperties", 0);
        FX.offCanSup = FieldOff(Barrel, "canBeSuppressed");
        if (Il2CppClass* MP = FindClass("Footlong", "MuzzleDeviceProperties")) FX.offIsSup = FieldOff(MP, "isSuppressed"), FX.offSupAfter = FieldOff(MP, "canSuppressAfter");
    }
    if (FX.BallisticsK && Firearm && EM && Dmg) {
        FX.ballisticsInstance = il2cpp_class_get_field_from_name(FX.BallisticsK, "Instance");
        FX.mSpawn = FindMethod(FX.BallisticsK, "Spawn", 2);
        if (FX.mSpawn) {
            Il2CppClass* Build = il2cpp_class_from_type(il2cpp_method_get_return_type(FX.mSpawn));
            FX.mAt = FindMethodP(Build, "WithPosition", 1, 0, "UnityEngine.Vector3");
            FX.mSource = FindMethod(Build, "WithSource", 1);
        }
        FX.mIgnore = FindMethod(Firearm, "IgnoreOwnColliders", 3);
        if (Il2CppClass* Bake = FindClass("Footlong.Ballistics", "BakeEcsExt")) FX.mBaked = FindMethod(Bake, "Baked", 1);
        if (Il2CppClass* RD = FindClass("Footlong", "RoundData")) FX.mRoundDef = FindMethod(RD, "get_roundDef", 0);
        if (Il2CppClass* Def = FindClass("Footlong.Content", "ItemRoundDef")) FX.mProjDef = FindMethod(Def, "get_ProjectileDef", 0);
        FX.mDestroyEntity = FindMethodP(EM, "DestroyEntity", 1, 0, "Unity.Entities.Entity");
        FX.mAddDamage = InflateMethod(EM, FindMethodP(EM, "AddComponentData", 2, 0, "Unity.Entities.Entity"), Dmg);
    }
    FX.shotOk = NA.chambersOk && FX.ballisticsInstance && FX.mSpawn && FX.mAt && FX.mSource && FX.mIgnore && FX.mBaked &&
                FX.mRoundDef && FX.mProjDef && FX.mDestroyEntity && FX.mAddDamage && FX.mMuzzleT;
    FX.Flash = FindClass("Footlong", "MuzzleFlashManager");
    if (FX.Flash) FX.mFlash = FindMethod(FX.Flash, "CreateMuzzleFlash", 4);
    if (Il2CppClass* Dev = FindClass("Footlong", "MuzzleDevice")) {
        FX.offOverrideVfx = FieldOff(Dev, "overrideMuzzleVFX");
        FX.mDeviceVfx = FindMethod(Dev, "get_MuzzleVFX", 0);
    }
    FX.flashOk = FX.mFlash && FX.mLastMuzzle && FX.mBarrelVfx && FX.mDeviceVfx && FX.offOverrideVfx;
    if (S.AIManager) {
        FX.offDefaultSounds = FieldOff(S.AIManager, "defaultSounds");
        FX.mAiSound = FindMethodP(S.AIManager, "SoundEvent", 3, 0, "Footlong.Content.PerceivableSoundProfile");
        if (Il2CppClass* DS = FieldClass(S.AIManager, "defaultSounds")) FX.mGetGunshot = FindMethod(DS, "GetGunshot", 2);
        FX.aiOk = FX.offDefaultSounds && FX.mAiSound && FX.mGetGunshot;
    }
    // casings
    Il2CppClass* Round = FindClass("Footlong", "Round");
    Il2CppClass* Holder = FindClass("Footlong", "RoundHolder");
    if (Round && Holder) {
        FX.roundType = TypeObj(Round);
        FX.offRoundData = FieldOff(Round, "roundData");
        FX.offDespawn = FieldOff(Round, "despawnTimer");
        FX.mInstantiateRound = FindMethod(Holder, "InstantiateRound", 3);
        FX.casingOk = NA.chambersOk && FX.roundType && FX.offRoundData && FX.offDespawn && FX.mInstantiateRound;
    }
    if (H.Rigidbody) {
        FX.mGetLin = FindMethod(H.Rigidbody, "get_linearVelocity", 0);
        FX.mGetAng = FindMethod(H.Rigidbody, "get_angularVelocity", 0);
    }
    LOG("sounds: %s (yours seen: %s); shots: %s (yours seen: %s); muzzle flashes: %s; casings: %s; enemies hear your friend: %s; melee sounds on enemies: %s; impacts: %s",
        FX.soundOk ? "available" : "unavailable", orig_PlaySound ? "yes" : "no", FX.shotOk ? "available" : "unavailable",
        orig_Fire && orig_Spawn ? "yes" : "no", FX.flashOk ? "available" : "unavailable",
        FX.casingOk ? "available" : "unavailable", FX.aiOk ? "yes" : "no",
        !ME.ok ? "unavailable" : TEST_SWITCH("MELEESOUND_OFF") ? "off" : "shared",
        !FX.ObjImpact || !orig_ThrowableCollide ? "unavailable" : TEST_SWITCH("IMPACTSOUND_OFF") ? "off" : "shared, how hard and on what too");
}

static void WatchHands(double now);
static void BuzzFrame(double now);
static void WoundsFrame(double now);  // wounds.inc
static void FxFrame() {
    WoundsFrame(NowSec());
    if (!NA.ok) return;
    if (!FX.tried) ResolveFx();
    WatchHands(NowSec());
    BuzzFrame(NowSec());
    FadesFrame(NowSec());
    SoundWatchFrame(NowSec());
    KeptSoundsFrame(NowSec());
    if (FX.casingOk) SendCasings();
    MeleeSoundsFrame(NowSec());
    if (!PeerLive()) g_fxOut.clear();
    FxSend();
}

// ==== vibration: yours is yours alone ====

// What your friend does plays on their copies in your game too, and some of that would shake your controllers
typedef void (*HapticClipFn)(Il2CppObject*, Il2CppObject*, int, const MethodInfo*);
typedef void (*HapticBuzzFn)(Il2CppObject*, float, float, int, const MethodInfo*);
static HapticClipFn orig_HapticClip = nullptr;
static HapticBuzzFn orig_HapticBuzz = nullptr;
static double g_handBusy[2] = {-1e9, -1e9};  // when each hand last had something
static bool g_buzzMine = false;  // the mod shakes your own hand for you: nothing keeps that off (headradio.inc)
static struct { double at = 0; int asked[2] = {}, kept = 0; } g_buzzSum;  // what was asked for since the last line

static bool HandFull(int h) {
    Il2CppObject* ih = UAlive(g_netPlayer) ? HandOf(g_netPlayer, h) : nullptr;
    if (!Alive(ih) || !IT.offHoldInteractable) return false;
    return Alive(*(Il2CppObject**)((char*)ih + IT.offHoldInteractable)) || Alive(RefAt(ih, IT.offHoldStorable));
}
static void WatchHands(double now) {
    for (int h = 0; h < 2; h++)
        if (HandFull(h)) g_handBusy[h] = now;
}
static bool ForeignBuzz(int hands, bool clip) {  // hands: 1 left, 2 right, 3 both
    if (!NetOn() || !PeerLive()) return false;
    const char* why = nullptr;
    double now = NowSec();
    if (g_fxReplay || g_ecoMirror) {
        why = "your friend's doing, repeated here";
    } else {
        for (int h = 0; h < 2; h++)
            if ((hands & (1 << h)) && (now - g_handBusy[h] < 2.0 || HandFull(h))) return false;
        bool theirs = false;
        for (auto& n : g_net) theirs |= !n.mine && !n.stored && !n.lookalike && (n.kind == NK_LEFT || n.kind == NK_RIGHT || n.kind == NK_ITEM);
        if (now - g_fxHeardAt < 0.08) why = "your hand is empty and your friend just did something";
        else if (clip && theirs) why = "a weapon's, but your hand is empty";
    }
    // 29: 15 lines of each reason: one of them had used up all 40 by the time it mattered
    static std::unordered_map<const char*, int> logs;
    if (why && logs[why]++ < 15) LOG("vibration kept off your controllers (%s)", why);
    if (why) g_buzzSum.kept++;
    return why != nullptr;
}
// What buzzes, and how often the game asks for it: once and it goes on for long, or again and again?
struct BuzzNote { char name[48]; int hands, times; double first, last; float secs; uint32_t from; std::string held; };
static std::vector<BuzzNote> g_buzz;
static uint32_t InGameCode(void* p) {  // where in libil2cpp.so (0: not known)
    Dl_info i = {};
    return p && dladdr(p, &i) && i.dli_fbase ? (uint32_t)((uintptr_t)p - (uintptr_t)i.dli_fbase) : 0;
}
static std::string InHands(int hands) {
    std::string s;
    for (int h = 0; h < 2; h++) {
        if (!(hands & (1 << h))) continue;
        Il2CppObject* v = UAlive(g_held[h].vrb) ? g_held[h].vrb : nullptr;
        NetItem* n = v ? NetByKey(KeyVrb(v)) : nullptr;
        if (!s.empty()) s += " and ";
        s += !v ? (HandFull(h) ? "something held" : "an empty hand") : !n ? "a thing of the game's own" : std::string(NN(*n)) + (n->mine ? "" : " (your friend's)");
    }
    return s.empty() ? "no hand" : s;
}
static void NoteBuzz(Il2CppObject* clip, float strength, float secs, int hands, void* from) {
    for (int h = 0; h < 2; h++) g_buzzSum.asked[h] += hands >> h & 1;
    char nm[48] = "";
    if (clip) ObjName(clip, nm, sizeof(nm));
    else snprintf(nm, sizeof(nm), "(strength %.1f)", strength);
    double now = NowSec();
    for (auto& b : g_buzz)
        if (b.hands == hands && !strcmp(b.name, nm)) {
            b.times++;
            b.last = now;
            b.secs = fmaxf(b.secs, secs);
            return;
        }
    if (g_buzz.size() >= 16) return;
    BuzzNote b = {};
    memcpy(b.name, nm, sizeof(nm));
    b.hands = hands, b.times = 1, b.first = b.last = now, b.secs = secs;
    b.from = InGameCode(from), b.held = InHands(hands);
    g_buzz.push_back(b);
}
static void BuzzFrame(double now) {
    static std::unordered_map<uint32_t, int> seen;
    static int lines = 0, sums = 0;
    if (now - g_buzzSum.at > 15.0) {  // 29: how much in all: a shake with nothing asked for isn't the game's or the mod's
        if (g_buzzSum.asked[0] + g_buzzSum.asked[1] && sums++ < 300)
            LOG("vibration, the last 15 s: asked for %d time(s) left, %d right, %d of those kept off (29)", g_buzzSum.asked[0], g_buzzSum.asked[1], g_buzzSum.kept);
        g_buzzSum = {};
        g_buzzSum.at = now;
    }
    for (size_t i = 0; i < g_buzz.size();) {
        const BuzzNote& b = g_buzz[i];
        if (now - b.last < 0.7) {
            i++;
            continue;
        }
        bool isNew = seen[Fnv((std::string(b.name) + b.held).c_str())]++ < 2;  // the first two of each clip with each thing in the hand
        if (lines < 250 && (isNew || b.times > 5 || b.secs > 0.5f)) {
            lines++;
            const char* where = b.hands == 1 ? "left" : b.hands == 2 ? "right" : b.hands == 3 ? "both hands" : "no hand";
            LOG("vibration: %s, %s, asked for %d time(s) in %.2f s%s; in hand: %s; by libil2cpp+0x%x (29)", b.name, where, b.times, b.last - b.first,
                b.secs > 0.5f ? ", a long one" : "", b.held.c_str(), b.from);
        }
        g_buzz.erase(g_buzz.begin() + i);
    }
}
// An empty hand can go onto something and off it again up to 15 times in 1.8 s
static bool PieceOn(const char* off);  // partner.inc
static struct HoverBuzz { double at = -1e9, first = 0, said = -1e9; int n = 0; } g_hoverBuzz[2];
static bool HoverFlaps(float strength, int hands, double now) {
    static const bool on = PieceOn("HOVERBUZZ_OFF");
    if (!on || strength > 0.25f || (hands != 1 && hands != 2) || !IT.offHover || !IT.offHoverWas || !NetOn() || !PeerLive() || HandFull(hands - 1)) return false;
    Il2CppObject* ih = UAlive(g_netPlayer) ? HandOf(g_netPlayer, hands - 1) : nullptr;
    if (!Alive(ih)) return false;
    Il2CppObject *is = RefAt(ih, IT.offHover), *was = RefAt(ih, IT.offHoverWas);
    if (is == was) return false;  // another reason to shake
    HoverBuzz& b = g_hoverBuzz[hands - 1];
    const double gap = now - b.at;
    if (gap < 0.004) return false;  // off one thing and onto the next, in one frame
    b.at = now;
    if (gap > 0.15) return b.first = now, b.n = 0, false;
    if (++b.n >= 6 && now - b.said > 10) {
        b.said = now;
        Il2CppObject *in = UAlive(is) ? is : UAlive(was) ? was : nullptr, *v = in && NA.offInteractableVrb ? RefAt(in, NA.offInteractableVrb) : nullptr;
        NetItem* n = UAlive(v) ? NetByKey(KeyVrb(v)) : nullptr;
        char nm[64] = "nothing";
        if (in) ObjName(CallObj0(H.mCompGameObject, in), nm, sizeof(nm));
        NLOG("vibration: your %s hand goes on and off %s%s, %d times in %.1f s: only the first one shakes (29)", hands == 2 ? "right" : "left", n ? NN(*n) : nm, n && !n->mine ? " (your friend's)" : "", b.n + 1, now - b.first);
    }
    return true;
}
static bool PuppetBuzz(int& hands, float strength, float secs, void* from = nullptr);  // puppet.inc: what's for the friend's hand on your gun
static void hk_HapticClip(Il2CppObject* self, Il2CppObject* clip, int hands, const MethodInfo* mi) {
    if (PuppetBuzz(hands, 0.4f, 0.05f, __builtin_return_address(0))) return;
    NoteBuzz(UAlive(clip) ? clip : nullptr, 0, 0, hands, __builtin_return_address(0));
    if (!ForeignBuzz(hands, true)) orig_HapticClip(self, clip, hands, mi);
}
static void hk_HapticBuzz(Il2CppObject* self, float strength, float secs, int hands, const MethodInfo* mi) {
    if (g_buzzMine) return orig_HapticBuzz(self, strength, secs, hands, mi);
    if (PuppetBuzz(hands, strength, secs, __builtin_return_address(0))) return;
    NoteBuzz(nullptr, strength, secs, hands, __builtin_return_address(0));
    if (HoverFlaps(strength, hands, NowSec())) return void(g_buzzSum.kept++);
    if (!ForeignBuzz(hands, false)) orig_HapticBuzz(self, strength, secs, hands, mi);
}

// ==== the game methods patched in place ====

// Patching overwrites a method's first 20 bytes
struct InlineHook {
    const char *ns, *cls, *name;
    int argc, argIdx;
    const char* argType;
    uint32_t minSize;
    void* hook;
    void** orig;
    const char* lastType;  // for methods that differ only in their last parameter
};
static Il2CppClass* NestedIn(const char* ns, const char* outer, const char* name);  // vendo.inc
static bool HookChecked(const InlineHook& ih) {
    const char* in = strchr(ih.cls, '/');  // a class inside another one
    Il2CppClass* k = in ? NestedIn(ih.ns, std::string(ih.cls, in).c_str(), in + 1) : FindClass(ih.ns, ih.cls);
    const MethodInfo* m = k ? FindMethodP(k, ih.name, ih.argc, (uint32_t)ih.argIdx, ih.argType) : nullptr;
    for (void* i = nullptr; m && ih.lastType;) {
        m = il2cpp_class_get_methods(k, &i);
        if (!m || strcmp(il2cpp_method_get_name(m), ih.name) || (int)il2cpp_method_get_param_count(m) != ih.argc) continue;
        if (ParamIs(m, ih.argIdx, ih.argType) && ParamIs(m, ih.argc - 1, ih.lastType)) break;
    }
    uintptr_t p = (uintptr_t)MethodPtr(m);
    if (!p) {
        LOG("%s.%s not found; not hooked", ih.cls, ih.name);
        return false;
    }
    uintptr_t next = 0;  // where the class's next method starts (they're laid out one after the other)
    void* it = nullptr;
    while (const MethodInfo* o = il2cpp_class_get_methods(k, &it)) {
        uintptr_t q = (uintptr_t)MethodPtr(o);
        if (q > p && (!next || q < next)) next = q;
    }
    if (!next || next - p < ih.minSize) {
        LOG("%s.%s isn't as big as expected (%d bytes, at least %u wanted); not hooked", ih.cls, ih.name,
            next ? (int)(next - p) : -1, ih.minSize);
        return false;
    }
#if defined(__aarch64__)
    for (int i = 0; i < 5; i++) {  // nothing that leaves the function in the part that's moved
        uint32_t w = ((const uint32_t*)p)[i];
        if ((w & 0xFC000000u) == 0x14000000u || (w & 0xFE000000u) == 0xD6000000u) {
            LOG("%s.%s starts differently than expected; not hooked", ih.cls, ih.name);
            return false;
        }
    }
#endif
    A64HookFunction((void*)p, ih.hook, ih.orig);
    LOG("hooked %s.%s (inline, %u bytes)%s", ih.cls, ih.name, (unsigned)(next - p), *ih.orig ? "" : " FAILED");
    return *ih.orig != nullptr;
}

static void InstallFxHooks() {
    Il2CppClass* R = FindClass("Footlong", "Round");
    const MethodInfo* u = R ? FindMethod(R, "Update", 0) : nullptr;
    if (u && MethodPtr(u)) SwapMethodPtr(u, (void*)hk_RoundUpdate, (void**)&orig_RoundUpdate);
    Il2CppClass* T = FindClass("Footlong", "Throwable");
    const MethodInfo* c = T ? FindMethod(T, "OnCollisionEnter", 1) : nullptr;
    if (c && MethodPtr(c)) SwapMethodPtr(c, (void*)hk_ThrowableCollide, (void**)&orig_ThrowableCollide);
}
