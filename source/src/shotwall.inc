// shotwall.inc: a friend's shot behind walls, dulled the way a voice is
// The game's own "occlusion" is a number the sound's maker may use or not: with most guns next to nothing changes
struct ShotWall { VoiceWall w[8]; std::atomic<float> much{0}; int rate = 48000; void* dsp = nullptr; double till = 0; };
static ShotWall g_shotWall[48];
static struct {
    bool tried = false, ok = false;
    int (*group)(void*, void**) = nullptr;      // FMOD_Studio_EventInstance_GetChannelGroup
    int (*add)(void*, int, void*) = nullptr;    // FMOD5_ChannelGroup_AddDSP
    int (*reset)(void*) = nullptr, (*release)(void*) = nullptr;
} SW;
struct ShotWaits { GcHandle h; float much; double till; };
static std::vector<ShotWaits> g_shotWaits;
static int ShotWallFill(void** state, float* in, float* out, unsigned n, int inCh, int* outCh) {  // the sound engine's thread
    void* user = nullptr;
    void** fn = (void**)state[5];
    if (fn) ((int (*)(void**, void**))fn[11])(state, &user);
    ShotWall* s = (ShotWall*)user;
    const int ch = inCh;
    *outCh = ch;
    if (!s || !in) {
        if (in) memcpy(out, in, sizeof(float) * n * ch);
        else memset(out, 0, sizeof(float) * n * ch);
        return 0;
    }
    const float much = s->much.load();
    for (unsigned i = 0; i < n; i++) for (int k = 0; k < ch; k++) out[i * ch + k] = k < 8 ? s->w[k].run(in[i * ch + k], much, s->rate) : in[i * ch + k];
    return 0;
}
static bool ShotWallReady() {
    if (!SW.tried) {
        SW.tried = true;
        void *core = VoiceSounds() ? dlopen("libfmod.so", RTLD_NOW) : nullptr, *studio = core ? dlopen("libfmodstudio.so", RTLD_NOW) : nullptr;
        if (studio) SW.group = (decltype(SW.group))dlsym(studio, "FMOD_Studio_EventInstance_GetChannelGroup");
        if (core) SW.add = (decltype(SW.add))dlsym(core, "FMOD5_ChannelGroup_AddDSP"), SW.reset = (decltype(SW.reset))dlsym(core, "FMOD5_DSP_Reset"), SW.release = (decltype(SW.release))dlsym(core, "FMOD5_DSP_Release");
        SW.ok = SW.group && SW.add && SW.release && VS.createDsp;
        LOG("a friend's shot behind walls is dulled like a voice: %s (28)", !SW.ok ? "missing, only the game's own way" : PieceOn("SHOTDULL_OFF") ? "available" : "switched off");
    }
    return SW.ok && PieceOn("SHOTDULL_OFF");
}
static bool ShotWallPut(void* inst, float much, double now, ShotWall** put = nullptr) {  // false: not yet
    void* group = nullptr;
    if (SW.group(inst, &group) || !group) return false;
    ShotWall* s = nullptr;
    for (auto& x : g_shotWall) if (!s && now > x.till) s = &x;
    if (!s) return true;  // 48 at once: the game's own way for this one
    Il2CppObject* core = SafeInvoke(VS.core, nullptr, nullptr, "a shot behind a wall");
    void* sys = core ? *(void**)((char*)core + 0x10) : nullptr;
    if (s->dsp) SW.release(s->dsp), s->dsp = nullptr;  // its sound is long over
    if (!sys) return true;
    int a = 0, b = 0;
    if (VS.rates(sys, &s->rate, &a, &b) || s->rate < 8000) s->rate = 48000;
    VoiceDspDesc d;
    snprintf(d.name, sizeof(d.name), "H3Coop wall");
    d.ins = 1, d.read = ShotWallFill, d.user = s;
    for (auto& w : s->w) w = VoiceWall(), w.is = much;
    s->much = much;
    if (VS.createDsp(sys, &d, &s->dsp)) return s->dsp = nullptr, true;
    const int r = SW.add(group, -1, s->dsp);  // -1: the head, all of it goes through
    s->till = now + 12;
    if (put && !r) *put = s;
    static int logs = 0;
    if (LogMore(logs, 10)) LOG("...and it goes through the same filter as a voice (%.2f)%s (28)", much, r ? ": NOT, the sound engine says no" : "");
    return true;
}
static void ShotWallAsk(Il2CppObject* playing, float much, double now) {  // fx.inc: the shot is on its way
    if (much <= 0.01f || !ShotWallReady() || g_shotWaits.size() > 32) return;
    g_shotWaits.push_back({il2cpp_gchandle_new(playing, false), much, now + 0.4});
}
static void ShotWallFrame(double now) {
    for (size_t i = g_shotWaits.size(); i-- > 0;) {
        auto& x = g_shotWaits[i];
        Il2CppObject* p = il2cpp_gchandle_get_target(x.h);
        void* inst = p && FX.offPsInstance ? *(void**)((char*)p + FX.offPsInstance) : nullptr;
        if (inst && !ShotWallPut(inst, x.much, now) && now < x.till) continue;
        il2cpp_gchandle_free(x.h);
        g_shotWaits.erase(g_shotWaits.begin() + (long)i);
    }
}

// ==== everything else of a friend's, and what Sosigs shoot and say ====
struct Dulled { GcHandle h, on; Vec3 at; float much; double next, till; ShotWall* s; uint8_t by; };
static std::vector<Dulled> g_dulled;
struct DullSeen { Vec3 me, at; float much; double t; };
static DullSeen g_dullSeen[8];
static float DullNow(Vec3 at, double now) {  // a burst out of one gun: looked at once
    static int next = 0;
    for (auto& s : g_dullSeen) if (now - s.t < 0.15 && now >= s.t && Len2(Minus(s.at, at)) < 0.25f && Len2(Minus(s.me, g_myHeadPos)) < 0.04f) return s.much;
    DullSeen& s = g_dullSeen[next++ % 8];
    s = {g_myHeadPos, at, WallDull(WallsBetween(g_myHeadPos, at)), now};
    return s.much;
}
static void DullSound(Il2CppObject* playing, Il2CppObject* params) {  // hk_PlaySound
    static const bool off = TEST_SWITCH("ALLDULL_OFF"), noSosigs = TEST_SWITCH("SOSIGDULL_OFF");
    if (off || (noSosigs && g_dullBy != DL_FRIEND) || g_dulled.size() >= 64 || !g_bodyMask || !ShotWallReady()) return;
    Il2CppObject* tr = *(Il2CppObject**)((char*)params + FX.spTransform);
    Dulled d = {};
    if (UAlive(tr)) d.at = GetPos(tr), d.on = il2cpp_gchandle_new(tr, false);
    else memcpy(&d.at, (char*)params + FX.spWorld, 12);
    const double now = NowSec();
    d.much = DullNow(d.at, now), d.next = now + 0.2, d.till = now + 25, d.by = (uint8_t)g_dullBy;
    d.h = il2cpp_gchandle_new(playing, false);
    g_dulled.push_back(d);
}
static void DullFrame(double now) {
    int looks = 0;
    for (size_t i = g_dulled.size(); i-- > 0;) {
        Dulled& d = g_dulled[i];
        Il2CppObject* p = il2cpp_gchandle_get_target(d.h);
        const int state = p && FX.offPsState ? *(int*)((char*)p + FX.offPsState) : 3;  // 3: over
        if (state == 3 || now > d.till) {
            if (d.s) d.s->till = now + 0.5;
            FreeHandle(d.h), FreeHandle(d.on);
            g_dulled.erase(g_dulled.begin() + (long)i);
            continue;
        }
        if (now >= d.next && !looks) {  // one a picture: a look costs a headset some 0.2 ms
            looks++, d.next = now + 0.2;
            if (Il2CppObject* tr = d.on ? il2cpp_gchandle_get_target(d.on) : nullptr; UAlive(tr)) d.at = GetPos(tr);
            d.much = DullNow(d.at, now);
        }
        if (d.s) {
            d.s->much = d.much, d.s->till = now + 12;
            continue;
        }
        if (d.much <= 0.01f) continue;
        if (!FX.offPsInstance) FX.offPsInstance = FieldOff(il2cpp_object_get_class(p), "FmodEventInstance");
        void* inst = FX.offPsInstance ? *(void**)((char*)p + FX.offPsInstance) : nullptr;
        if (!inst || !ShotWallPut(inst, d.much, now, &d.s)) continue;  // it starts in a picture or two
        static int logs[4] = {};
        if (d.s && LogMore(logs[d.by & 3], 8)) LOG("%s is dulled by the walls in between: %.2f (28)", d.by == DL_FRIEND ? "a friend's sound" : d.by == DL_SOSIGSHOT ? "a Sosig's shot" : "a Sosig's voice", d.much);
        if (!d.s) d.much = 0, d.next = d.till;  // no filter free, or the sound engine says no: as it is
    }
}
