// ==== time and weather during a level ====
// Included by world.inc

enum { TF_LOCOMOTION = 1, TF_STORM = 2, GF_UP = 1, GF_INCREASE = 2 };

struct WeatherApi {
    bool tried = false, timeOk = false, stormOk = false, gravOk = false;
    Il2CppClass *Time = nullptr, *Storm = nullptr, *Gravity = nullptr;
    size_t offList = 0, sdScale = 0, sdStart = 0, sdLong = 0, sdIn = 0, sdOut = 0, sdMove = 0, sdMerge = 0, sdSize = 0;
    size_t stSlowest = 0, stFastest = 0, stSlowVfx = 0, stFastVfx = 0, offWeight = 0;
    size_t grIncVfx = 0, grDecVfx = 0, grIncPart = 0, grDecPart = 0, grMul = 0, grInc = 0, grEase = 0;
    const MethodInfo *mNow = nullptr, *mSlow = nullptr, *mVfx = nullptr, *mStormMain = nullptr, *mGravMain = nullptr, *mParticles = nullptr,
                     *mStart = nullptr, *mStopAll = nullptr;
} WE;

static void ResolveWeather() {
    WE.tried = true;
    WE.Time = FindClass("Footlong", "TimeManager");
    Il2CppClass *L = NestedIn("Footlong", "TimeManager", "Slowdown"), *MB = FindClass("UnityEngine", "MonoBehaviour"),
                *V = FindClass("UnityEngine.Rendering", "Volume");
    if (WE.Time && L) {
        auto in = [&](const char* f) {  // a struct's fields count from 0x10
            size_t o = FieldOff(L, f);
            return o >= 0x10 ? o - 0x10 : (size_t)999;
        };
        WE.offList = FieldOff(WE.Time, "slowdowns");
        WE.sdScale = in("timescale"), WE.sdStart = in("startTime"), WE.sdLong = in("duration"), WE.sdIn = in("easeInDuration");
        WE.sdOut = in("easeOutDuration"), WE.sdMove = in("affectLocomotion"), WE.sdMerge = in("mergeID");
        size_t most = std::max({WE.sdScale, WE.sdStart, WE.sdLong, WE.sdIn, WE.sdOut, WE.sdMove, WE.sdMerge});
        WE.sdSize = (most + 4 + 3) & ~(size_t)3;
        WE.mNow = FindMethod(WE.Time, "get_UnscaledTimeWithPausing", 0);
        WE.mSlow = FindMethod(WE.Time, "StartSlowdown", 6);
        WE.timeOk = WE.offList && most < 100 && WE.mNow && WE.mSlow;
    }
    if (MB) {
        WE.mStart = FindMethod(MB, "StartCoroutine", 1, "System.Collections.IEnumerator");
        WE.mStopAll = FindMethod(MB, "StopAllCoroutines", 0);
    }
    if (V) WE.offWeight = FieldOff(V, "weight");
    bool co = WE.mStart && WE.mStopAll && WE.offWeight;
    if (Il2CppClass* T = WE.Storm = FindClass("Footlong", "TimeStormWeather")) {
        WE.stSlowest = FieldOff(T, "maxSlowdown"), WE.stFastest = FieldOff(T, "maxSpeedup");
        WE.stSlowVfx = FieldOff(T, "slowdownVFX"), WE.stFastVfx = FieldOff(T, "speedupVFX");
        WE.mVfx = FindMethod(T, "SlowdownVFX", 3), WE.mStormMain = FindMethod(T, "MainCoroutine", 0);
        WE.stormOk = WE.timeOk && co && WE.stSlowest && WE.stFastest && WE.stSlowVfx && WE.stFastVfx && WE.mVfx && WE.mStormMain;
    }
    if (Il2CppClass* G = WE.Gravity = FindClass("Footlong", "GravityStormWeather")) {
        WE.grIncVfx = FieldOff(G, "increasePFX"), WE.grDecVfx = FieldOff(G, "decreasePFX");
        WE.grIncPart = FieldOff(G, "increaseParticles"), WE.grDecPart = FieldOff(G, "decreaseParticles");
        WE.grMul = FieldOff(G, "currentGravityMul"), WE.grInc = FieldOff(G, "increase"), WE.grEase = FieldOff(G, "ease");
        WE.mParticles = FindMethod(G, "SetParticlesActive", 2), WE.mGravMain = FindMethod(G, "MainCoroutine", 0);
        WE.gravOk = co && WE.grIncVfx && WE.grDecVfx && WE.grIncPart && WE.grDecPart && WE.grMul && WE.grInc && WE.grEase && WE.mParticles && WE.mGravMain;
    }
    LOG("slowed time: %s, time storms: %s, gravity storms: %s", WE.timeOk ? "shared" : "not shared", WE.stormOk ? "the host's" : "each their own",
        WE.gravOk ? "the host's" : "each their own");
}

struct WeatherNow {
    GcHandle storm = 0, gravity = 0;
    int looks = 0;
    bool held = false, together = false;
    std::vector<float> seen;  // when the slowdowns that are running began
    bool haveMerge = false;
    int merge = 0;            // how the game numbers the ones we start: never sent back
    // gravity; host: 0 calm, 1 rising or there, 2 ending; joiner: what the host's does
    int phase = 0;
    float lastEase = 0, ease = 0, mul = 1, strength = 0;
    bool increase = false;
    double lastStep = 0;
};
static WeatherNow g_we;

static Il2CppObject* Target(GcHandle h) {
    Il2CppObject* o = h ? il2cpp_gchandle_get_target(h) : nullptr;
    return UAlive(o) ? o : nullptr;
}
static void SetWeight(Il2CppObject* o, size_t vol, float w) {
    Il2CppObject* v = RefAt(o, vol);
    if (UAlive(v)) *(float*)((char*)v + WE.offWeight) = w;
}
static void GravityParticles(Il2CppObject* g, bool increase, bool on) {
    Il2CppObject* p = RefAt(g, increase ? WE.grIncPart : WE.grDecPart);
    void* a[2] = {p, &on};
    if (UAlive(p)) SafeInvoke(WE.mParticles, g, a, "a gravity storm");
}
static void SetGravity(Il2CppObject* g) {
    *(float*)((char*)g + WE.grMul) = 1.f + (g_we.mul - 1.f) * g_we.ease;
    *(bool*)((char*)g + WE.grInc) = g_we.increase;
    *(float*)((char*)g + WE.grEase) = g_we.ease;
    SetWeight(g, g_we.increase ? WE.grIncVfx : WE.grDecVfx, g_we.ease * g_we.strength);
}

// Joiner: our own storms stop, or may start again
static void HoldStorms(bool hold) {
    if (hold == g_we.held) return;
    g_we.held = hold;
    Il2CppObject *s = Target(g_we.storm), *g = Target(g_we.gravity);
    if (s || g) LOG(hold ? "storms come from the host's game now" : "storms come from your own game again");
    if (g) {
        for (int k = 0; k < 2; k++) GravityParticles(g, k, false), SetWeight(g, k ? WE.grIncVfx : WE.grDecVfx, 0);
        g_we.ease = g_we.strength = 0, g_we.mul = 1, g_we.phase = 0;
        SetGravity(g);
    }
    if (s) SetWeight(s, WE.stSlowVfx, 0), SetWeight(s, WE.stFastVfx, 0);
    for (Il2CppObject* o : {s, g}) {
        if (!o) continue;
        if (hold) {
            SafeInvoke(WE.mStopAll, o, nullptr, "holding back a storm");
        } else if (Il2CppObject* co = SafeInvoke(o == s ? WE.mStormMain : WE.mGravMain, o, nullptr, "letting storms go on")) {
            void* a[1] = {co};
            SafeInvoke(WE.mStart, o, a, "letting storms go on");
        }
    }
}

static char* SlowdownList(int* n) {  // a list of structs
    Il2CppObject* tm = WE.timeOk ? SingletonOf(WE.Time) : nullptr;
    Il2CppObject* list = tm ? RefAt(tm, WE.offList) : nullptr;
    char* arr = list ? (char*)RefAt(list, 0x10) : nullptr;
    *n = arr ? *(int*)((char*)list + 0x18) : 0;
    return arr ? arr + 0x20 : nullptr;
}
static float SlowNow() { return ((float (*)(const MethodInfo*))MethodPtr(WE.mNow))(WE.mNow); }
static bool IsFriendsSlowdown(const char* s) { return g_we.haveMerge && *(int*)(s + WE.sdMerge) == g_we.merge; }

static void OnTimeEvent(const Ev& e) {
    float left = e.f[1], scale = e.f[0];
    if (!WE.timeOk || e.b != g_w.level || !(scale > 0.01f && scale < 20.f) || !(left > 0.05f && left <= 600.f) || !SaneF(e.f[2]) || !SaneF(e.f[3])) return;
    int n;
    char* a0 = SlowdownList(&n);
    float now = SlowNow();
    for (int i = 0; i < n; i++) {  // the same thing happened in both games: once is enough
        char* s = a0 + i * WE.sdSize;
        if (!IsFriendsSlowdown(s) && fabsf(*(float*)(s + WE.sdScale) - scale) < 0.001f && fabsf(now - *(float*)(s + WE.sdStart)) < 1.f) return;
    }
    Il2CppObject* tm = SingletonOf(WE.Time);
    if (!tm) return;
    float in = e.f[2], out = e.f[3];
    bool move = e.a & TF_LOCOMOTION;
    void* a[6] = {&scale, &left, &in, &out, &move, il2cpp_string_new("h3coop")};
    SafeInvoke(WE.mSlow, tm, a, "slowing time");
    int after;
    a0 = SlowdownList(&after);
    if (after > n) {
        g_we.haveMerge = true;
        g_we.merge = *(int*)(a0 + (after - 1) * WE.sdSize + WE.sdMerge);
    }
    LOG("time runs at %.2f for %.1f s: your friend's", scale, left);
    Il2CppObject* storm = (e.a & TF_STORM) && WE.stormOk ? Target(g_we.storm) : nullptr;
    if (!storm) return;
    bool slow = scale < 1;
    float most = *(float*)((char*)storm + (slow ? WE.stSlowest : WE.stFastest));
    float strength = fabsf(most - 1.f) > 0.001f ? (scale - 1.f) / (most - 1.f) : 1.f;
    strength = strength < 0 ? 0 : strength > 1 ? 1 : strength;
    void* b[3] = {&slow, &strength, &left};
    if (Il2CppObject* co = SafeInvoke(WE.mVfx, storm, b, "a time storm")) {
        void* c[1] = {co};
        SafeInvoke(WE.mStart, storm, c, "a time storm");
    }
}

static void OnGravityEvent(const Ev& e) {
    Il2CppObject* g = WE.gravOk && !Leads() && FromLead() && g_we.held && e.b == g_w.level ? Target(g_we.gravity) : nullptr;
    if (!g || !(e.f[0] > -20.f && e.f[0] < 20.f) || !(e.f[1] >= 0 && e.f[1] <= 4.f) || !(e.f[2] >= 0 && e.f[2] <= 1.f)) return;
    bool up = e.a & GF_UP, inc = e.a & GF_INCREASE;
    if (inc != g_we.increase) GravityParticles(g, g_we.increase, false), SetWeight(g, g_we.increase ? WE.grIncVfx : WE.grDecVfx, 0);
    g_we.mul = e.f[0], g_we.strength = e.f[1], g_we.ease = e.f[2], g_we.increase = inc;
    g_we.phase = up ? 1 : 2;
    GravityParticles(g, inc, up);
    if (up) LOG("a gravity storm: %.2f times as heavy", e.f[0]);
    else LOG("the gravity storm ends");
}

static void ForgetWeather() {
    if (g_we.storm) il2cpp_gchandle_free(g_we.storm);
    if (g_we.gravity) il2cpp_gchandle_free(g_we.gravity);
    g_we = WeatherNow();
}
static void ScanWeather(int part = -1) {  // part: one search only, 0 the time storm, 1 the gravity storm; 7
    bool storm = part != 1 && WE.stormOk && !g_we.storm, gravity = part != 0 && WE.gravOk && !g_we.gravity;
    if (!storm && !gravity) return;
    auto find = [](Il2CppClass* k) {
        Il2CppObject* o = FirstObjectOf(k);
        return o ? il2cpp_gchandle_new(o, false) : (GcHandle)0;
    };
    bool held = g_we.held;
    if (held) HoldStorms(false);  // one that only turned up now is held back as well
    if (storm) g_we.storm = find(WE.Storm);
    if (gravity) g_we.gravity = find(WE.Gravity);
    if (held) HoldStorms(true);
}

static void WatchSlowdowns(bool together, bool fresh) {
    int n;
    char* a0 = SlowdownList(&n);
    std::vector<float> seen;
    for (int i = 0; i < n && i < 64; i++) {
        char* s = a0 + i * WE.sdSize;
        float start = *(float*)(s + WE.sdStart);
        seen.push_back(start);
        bool known = false;
        for (float f : g_we.seen) known |= f == start;
        if ((known && !fresh) || !together || IsFriendsSlowdown(s)) continue;
        float left = *(float*)(s + WE.sdLong) - (SlowNow() - start);
        if (!(left < 600.f)) left = 600.f;
        if (left < 0.1f) continue;
        float scale = *(float*)(s + WE.sdScale);
        uint32_t flags = (*(bool*)(s + WE.sdMove) ? TF_LOCOMOTION : 0) | (Leads() && Target(g_we.storm) ? TF_STORM : 0);
        QueueEvent(EV_TIME, flags, g_w.level, scale, left, known ? 0.2f : *(float*)(s + WE.sdIn), *(float*)(s + WE.sdOut));
        LOG("time runs at %.2f for %.1f s: told your friend", scale, left);
    }
    g_we.seen.swap(seen);
}

static void WeatherFrame(double now, bool together) {
    bool fresh = together && !g_we.together;
    g_we.together = together;
    HoldStorms(together && !Leads());
    if (WE.timeOk) WatchSlowdowns(together, fresh);
    Il2CppObject* g = WE.gravOk ? Target(g_we.gravity) : nullptr;
    float dt = (float)(now - g_we.lastStep);
    g_we.lastStep = now;
    if (!g) return;
    if (!Leads()) {
        if (!g_we.held || !g_we.phase) return;
        if (dt > 0.1f) dt = 0.1f;
        g_we.ease += g_we.phase == 1 ? dt : -dt;
        if (g_we.ease > 1) g_we.ease = 1;
        if (g_we.ease <= 0) g_we.ease = 0, g_we.phase = 0;
        SetGravity(g);
        return;
    }
    float ease = *(float*)((char*)g + WE.grEase);
    int was = g_we.phase;
    if (ease <= 0) g_we.phase = 0;
    else if (ease < g_we.lastEase) g_we.phase = 2;
    else if (ease > 0.05f && (g_we.phase != 2 || ease > g_we.lastEase)) g_we.phase = 1;
    g_we.lastEase = g_we.ease = ease;
    if (!g_we.phase || (g_we.phase == was && !fresh)) return;
    g_we.increase = *(bool*)((char*)g + WE.grInc);
    if (ease > 0.02f) {
        g_we.mul = 1.f + (*(float*)((char*)g + WE.grMul) - 1.f) / ease;
        Il2CppObject* v = RefAt(g, g_we.increase ? WE.grIncVfx : WE.grDecVfx);
        g_we.strength = UAlive(v) ? *(float*)((char*)v + WE.offWeight) / ease : 1.f;
    }
    if (together)
        QueueEvent(EV_GRAVITY, (g_we.phase == 1 ? GF_UP : 0) | (g_we.increase ? GF_INCREASE : 0), g_w.level, g_we.mul, g_we.strength, ease, 0);
}
