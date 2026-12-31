// shotwall.inc: a friend's shot behind walls, dulled the way a voice is
// The game's own "occlusion" is a number the sound's maker may use or not: with most guns next to nothing changes
struct ShotWall { VoiceWall w[8]; std::atomic<float> much{0}; int rate = 48000; void* dsp = nullptr; double till = 0; };
static ShotWall g_shotWall[24];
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
static bool ShotWallPut(void* inst, float much, double now) {  // false: not yet
    void* group = nullptr;
    if (SW.group(inst, &group) || !group) return false;
    ShotWall* s = nullptr;
    for (auto& x : g_shotWall) if (!s && now > x.till) s = &x;
    if (!s) return true;  // 24 at once: the game's own way for this one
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
