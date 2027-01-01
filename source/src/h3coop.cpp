// H3Coop: a two-player co-op mod for H3VR2 (Quest build, Unity IL2CPP, arm64)
// Two friends play the campaign together

#include <android/log.h>
#include <arpa/inet.h>
#include <dlfcn.h>
#include <link.h>
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <netdb.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <string>
#include <time.h>
#include <unistd.h>

#include <algorithm>
#include <unordered_map>
#include <atomic>
#include <array>
#include <vector>
#include "../third_party/And64InlineHook.hpp"

// Switches: each puts one change back to how it was
#ifdef H3COOP_PUBLIC
static bool g_settingsLocked = true;
#define TEST_SWITCH(name) (false)
#define H3COOP_KIND "public version: only the game's own menus change settings"
#else
static bool g_settingsLocked = false;
#ifndef TEST_SWITCH  // the lab has its own: changed while the game runs
#define TEST_SWITCH(name) (getenv(name) != nullptr)
#endif
#define H3COOP_KIND "testing version: h3coop.cfg counts"
#endif
#define H3COOP_VERSION "1.0.3"
#define TAG "H3Coop"

// ==== logging ====

static FILE* g_logFile = nullptr;
static char g_earlyLog[8192];
static size_t g_earlyLen = 0;
static pthread_mutex_t g_logLock = PTHREAD_MUTEX_INITIALIZER;

static void LOG(const char* fmt, ...) {
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    __android_log_print(ANDROID_LOG_INFO, TAG, "%s", buf);
    pthread_mutex_lock(&g_logLock);
    if (g_logFile) {
        fprintf(g_logFile, "%s\n", buf);
        fflush(g_logFile);
    } else {
        size_t n = strlen(buf);
        if (g_earlyLen + n + 2 < sizeof(g_earlyLog)) {
            memcpy(g_earlyLog + g_earlyLen, buf, n);
            g_earlyLen += n;
            g_earlyLog[g_earlyLen++] = '\n';
        }
    }
    pthread_mutex_unlock(&g_logLock);
}

static double NowSec() {
    timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec * 1e-9;
}

// A line that is written at most `most` times: so many again every five minutes, or a long session would go silent about it
static bool LogMore(int& count, int most) {
    static const bool off = TEST_SWITCH("LOGMORE_OFF");
    static const double first = NowSec();
    const int era = off ? 0 : (int)((NowSec() - first) / 300.0) & 0x7fff;
    if (count >> 16 != era) count = era << 16;
    if ((count & 0xffff) >= most) return false;
    count++;
    return true;
}

// When lines come again after some were left out, one line says how many
static const int kNlogBudget = 1500, kNlogRefill = 750;
static const double kNlogEvery = 300.0;
static struct { int left = kNlogBudget, skipped = 0; double refilled = 0; bool started = false, old = false; } g_nlog;
static bool NlogOk() {
    double now = NowSec();
    if (!g_nlog.started) g_nlog.started = true, g_nlog.refilled = now, g_nlog.old = TEST_SWITCH("NLOGBUDGET_OFF");
    if (!g_nlog.old)
        while (now - g_nlog.refilled >= kNlogEvery) {
            g_nlog.refilled += kNlogEvery;
            g_nlog.left = g_nlog.left + kNlogRefill > kNlogBudget ? kNlogBudget : g_nlog.left + kNlogRefill;
        }
    if (g_nlog.left <= 0) {
        g_nlog.skipped++;
        return false;
    }
    g_nlog.left--;
    if (g_nlog.skipped) {
        LOG("(%d item line(s) left out before this one: the log's budget for them was used up)", g_nlog.skipped);
        g_nlog.skipped = 0;
    }
    return true;
}
static void NlogLevel() {  // a new level: the whole budget again
    g_nlog.left = kNlogBudget;
    if (!g_nlog.old) g_nlog.refilled = NowSec();
}

// ==== what the mod costs: time spent in each of its parts, logged with the status line ====

enum { T_NET, T_GHOST, T_RUN, T_ITEMS, T_WORLD, T_FX, T_SAVE, T_ENEMIES, T_COUNT };
struct TimeSpent { double sum, worst; };
static TimeSpent g_spent[T_COUNT];
static int g_spentFrames = 0;
static double g_spentWorst = 0;
static struct { double sum, worst; int slow; } g_frames = {};
// a frame in which the mod alone took over 20 ms: which parts met in it
static float g_partNow[16] = {}, g_longMs[24] = {};
static int g_longWhat[24] = {}, g_longN = 0;
struct Timed {
    int part;
    double t0 = NowSec();
    explicit Timed(int p) : part(p) {}
    ~Timed() {
        double d = NowSec() - t0;
        g_spent[part].sum += d;
        g_partNow[part] += (float)d;
        if (d > g_spent[part].worst) g_spent[part].worst = d;
    }
};
// Steps inside a part, to tell which one a part's worst came from
struct DetailSpent { const char* name; double sum, worst; };
static const int kDetails = 64;
static DetailSpent g_detail[kDetails];
static int g_details = 0;
static int DetailSlot(const char* name) {
    if (g_details >= kDetails) return -1;
    g_detail[g_details] = {name, 0, 0};
    return g_details++;
}
struct TimedD {
    int slot;
    double t0 = NowSec();
    explicit TimedD(int s) : slot(s) {}
    ~TimedD() {
        if (slot < 0) return;
        double d = NowSec() - t0;
        g_detail[slot].sum += d;
        if (d > 0.0015 && g_longN < 24) g_longWhat[g_longN] = slot, g_longMs[g_longN++] = (float)d;
        if (d > g_detail[slot].worst) g_detail[slot].worst = d;
    }
};
#define TIMED_D(name)                                \
    static const int td_slot_ = DetailSlot(name);    \
    TimedD td_(td_slot_)
// whole frames, in 0.25 ms steps up to 100 ms (more: kept one by one), to find the headset's refresh and the frames that missed it
static const int kFrameBins = 400;
static struct {
    int bin[kFrameBins];
    double binSum[kFrameBins];  // the frame times in each bin, added: the refresh's exact length
    double over[64];
    int overN;
} g_frameHist = {};

// ==== config ====

extern "C" __attribute__((used, visibility("default"))) volatile char h3coop_baked_cfg[512] =
    "H3COOPCFG1\n"
    "sync_seed=1\n"
    "color=0.2,0.8,1.0\n";

struct Config {
    enum Mode { OFF, HOST, JOIN } mode = OFF;  // chosen in the main menu (CoopRole), or test_friend
    int port = 27777;  // test_port
    bool syncSeed = true;
    float color[3] = {0.2f, 0.8f, 1.0f};
    bool hotdog = true;  // ghost_style=hotdog (game's hot dog body) or cyan (simple shapes)
    int physics = 2;      // ghost_body: 2 = the mirrors' joint physics, kept above the floor; 1 = swinging body (straight at rest), 0 = stiff
    bool syncVendo = true;    // sync_vendo=0: each has their own vending machine screens
    bool syncWeather = true;  // sync_weather=0: each has their own storms and slowed time
    bool bodyCollide = true;  // ghost_walls=0: the friend's body goes through walls and tables
    bool bodyBend = true;     // ghost_bend=0: the friend's body always hangs straight down
    bool collide = false; // ghost_collide=1: the ghost's body bumps into things
    bool mirrorBody = true;  // ghost_mirror=0: the friend's body bends in a way of our own, not as in the mirror
    float headTilt = 0.35f; // ghost_head_tilt: share of head pitch/roll given to the hot dog's head
    float bodyDown = 0.08f; // ghost_down: ...and hangs this much (m) lower than their head
    float bodyBack = 0.28f; // ghost_back: the hot dog stands this far (m) behind the friend's head, so their hands are in sight
    bool syncAI = true;       // sync_ai: enemies see and attack the friend's ghost
    bool syncEnemies = true;  // sync_enemies: shared enemy damage, deaths, limbs, positions
    bool syncLimbs = true;    // sync_parts: a standing enemy's four parts follow the host's, near a player
    bool followLevels = true; // follow_levels: follow the other player into the grinder / extraction
    bool waitInHub = true;    // wait_in_hub: whoever dies in a run waits in the Hub and is back at the next level (L1)
    float enemyDrift = 2.5f;  // enemy_drift: joiner pulls enemies back if they're this far (m) off
    bool damageAll = false;   // damage_from=all: share every enemy damage, not only the player's own
    bool showItems = true;    // show_items: show what the friend holds in the ghost's hands
    bool shareSounds = true;  // item_sounds: play the friend's held-item sounds (gunshots...) at the ghost
    bool puppetHands = true;  // puppet_hands: the friend's hand on your gun is a real hand of the game (puppet.inc; 0 = its game asks ours for each thing)
    bool heldForce = true;    // held_force: what the friend holds is a loose thing pulled by their hand (0 = put from place to place)
    bool handBody = true;     // hand_body: the friend's empty hands are solid (0 = only drawn)
    bool ghostSolid = true;   // ghost_solid: both players' bodies are solid to loose things and what the other holds (0 = only drawn)
    bool shareItems = true;   // share_items: real shared items you can hand over (0 = look-alikes only)
    bool shareEconomy = true; // share_economy: both play on the host's save (the joiner's own is never written)
};
static Config g_cfg;
#include "players.inc"

static void ParseConfig(const char* text, const char* source) {
    const char* p = text;
    bool old = false;
    while (*p) {
        const char* eol = strchr(p, '\n');
        size_t len = eol ? (size_t)(eol - p) : strlen(p);
        char line[256];
        if (len >= sizeof(line)) len = sizeof(line) - 1;
        memcpy(line, p, len);
        line[len] = 0;
        p = eol ? eol + 1 : p + strlen(p);
        char* cr = strchr(line, '\r');
        if (cr) *cr = 0;
        if (line[0] == '#' || line[0] == 0) continue;
        char* eq = strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        const char* k = line;
        const char* v = eq + 1;
        while (*v == ' ' || *v == '\t') v++;
        // blanks around the name or at the end of the line don't count
        for (char* e = line + strlen(line); e > line && (e[-1] == ' ' || e[-1] == '\t');) *--e = 0;
        while (*k == ' ' || *k == '\t') k++;
        for (char* e = line + len; e > v && (e[-1] == ' ' || e[-1] == '\t' || !e[-1]); e--) e[-1] = 0;
        if (!strcmp(k, "mode") || !strcmp(k, "host") || !strcmp(k, "port")) {
            old = true;  // joining by address, which is gone; setup.py takes them out of the file
        } else if (strlen(k) > 4 && !strcmp(k + strlen(k) - 4, "_OFF")) {
            // One change put back as it was, like MAGNATIVE_OFF=1 (TEST_SWITCH)
            if (strcmp(v, "0")) setenv(k, "1", 1), LOG("switched off here (h3coop.cfg): %s", k);
        } else if (!strcmp(k, "test_friend")) {

            if (!strcmp(v, "host")) g_cfg.mode = Config::HOST;
            else if (!strcmp(v, "join")) g_cfg.mode = Config::JOIN;
            else g_cfg.mode = Config::OFF;
        } else if (!strcmp(k, "test_port")) {
            int port = atoi(v);
            if (port > 0 && port < 65536) g_cfg.port = port;
        } else if (!strcmp(k, "sync_seed")) {
            g_cfg.syncSeed = atoi(v) != 0;
        } else if (!strcmp(k, "ghost_body")) {  // was ghost_physics, with 1 written into everyone's file
            int m = atoi(v);
            g_cfg.physics = m < 0 ? 0 : m > 2 ? 2 : m;
        } else if (!strcmp(k, "sync_ai")) {
            g_cfg.syncAI = atoi(v) != 0;
        } else if (!strcmp(k, "sync_enemies")) {
            g_cfg.syncEnemies = atoi(v) != 0;
        } else if (!strcmp(k, "sync_parts")) {
            g_cfg.syncLimbs = atoi(v) != 0;
        } else if (!strcmp(k, "follow_levels")) {
            g_cfg.followLevels = atoi(v) != 0;
        } else if (!strcmp(k, "wait_in_hub")) {
            g_cfg.waitInHub = atoi(v) != 0;
        } else if (!strcmp(k, "show_items")) {
            g_cfg.showItems = atoi(v) != 0;
        } else if (!strcmp(k, "hand_body")) {
            g_cfg.handBody = atoi(v) != 0;
        } else if (!strcmp(k, "ghost_solid")) {
            g_cfg.ghostSolid = atoi(v) != 0;
        } else if (!strcmp(k, "puppet_hands")) {
            g_cfg.puppetHands = atoi(v) != 0;
        } else if (!strcmp(k, "held_force")) {
            g_cfg.heldForce = atoi(v) != 0;
        } else if (!strcmp(k, "share_items")) {
            g_cfg.shareItems = atoi(v) != 0;
        } else if (!strcmp(k, "share_economy")) {
            g_cfg.shareEconomy = atoi(v) != 0;
        } else if (!strcmp(k, "item_sounds")) {
            g_cfg.shareSounds = atoi(v) != 0;
        } else if (!strcmp(k, "damage_from")) {
            g_cfg.damageAll = !strcmp(v, "all");
        } else if (!strcmp(k, "enemy_drift")) {
            float d = (float)atof(v);
            g_cfg.enemyDrift = d < 0.5f ? 0.5f : d;
        } else if (!strcmp(k, "ghost_head_tilt")) {
            float t = (float)atof(v);
            g_cfg.headTilt = t < 0 ? 0 : t > 1 ? 1 : t;
        } else if (!strcmp(k, "ghost_back")) {
            float b = (float)atof(v);
            if (fabsf(b - 0.10f) < 0.001f || fabsf(b - 0.16f) < 0.001f || fabsf(b - 0.22f) < 0.001f) b = 0.28f;  // the defaults of older versions
            g_cfg.bodyBack = b < 0 ? 0 : b > 0.4f ? 0.4f : b;
        } else if (!strcmp(k, "ghost_down")) {
            float b = (float)atof(v);
            g_cfg.bodyDown = b < -0.2f ? -0.2f : b > 0.3f ? 0.3f : b;
        } else if (!strcmp(k, "sync_vendo")) {
            g_cfg.syncVendo = atoi(v) != 0;
        } else if (!strcmp(k, "sync_weather")) {
            g_cfg.syncWeather = atoi(v) != 0;
        } else if (!strcmp(k, "ghost_bend")) {
            g_cfg.bodyBend = atoi(v) != 0;
        } else if (!strcmp(k, "ghost_walls")) {
            g_cfg.bodyCollide = atoi(v) != 0;
        } else if (!strcmp(k, "ghost_mirror")) {
            g_cfg.mirrorBody = atoi(v) != 0;
        } else if (!strcmp(k, "ghost_collide")) {
            g_cfg.collide = false;  // not used any more: it stopped bullets and pushed enemies twice. ghost_solid took its place
        } else if (!strcmp(k, "ghost_style")) {
            g_cfg.hotdog = strcmp(v, "cyan") != 0;
        } else if (!strcmp(k, "color")) {
            sscanf(v, "%f,%f,%f", &g_cfg.color[0], &g_cfg.color[1], &g_cfg.color[2]);
        }
    }
    if (old) LOG("config: mode, host and port aren't used any more. Joining is in the main menu, under Co-op");
    LOG("config from %s: test_friend=%s sync_seed=%d sync_ai=%d sync_enemies=%d follow_levels=%d "
        "damage_from=%s show_items=%d item_sounds=%d share_items=%d share_economy=%d", source,
        g_cfg.mode == Config::HOST ? "host" : g_cfg.mode == Config::JOIN ? "join" : "off",
        (int)g_cfg.syncSeed, (int)g_cfg.syncAI, (int)g_cfg.syncEnemies,
        (int)g_cfg.followLevels, g_cfg.damageAll ? "all" : "player", (int)g_cfg.showItems, (int)g_cfg.shareSounds,
        (int)g_cfg.shareItems, (int)g_cfg.shareEconomy);
}

// ==== il2cpp API ====

typedef void Il2CppDomain;
typedef void Il2CppAssembly;
typedef void Il2CppImage;
typedef void Il2CppClass;
typedef void Il2CppType;
typedef void FieldInfo;
typedef void MethodInfo;
typedef void Il2CppObject;
// GC handles are pointer-sized in this IL2CPP version (Il2CppGCHandle)
typedef uintptr_t GcHandle;
struct Il2CppString {
    void* klass;
    void* monitor;
    int32_t length;
    uint16_t chars[1];
};

#define IL2CPP_API(X)                                                                  \
    X(int, il2cpp_init, (const char*))                                                 \
    X(Il2CppDomain*, il2cpp_domain_get, ())                                            \
    X(const Il2CppAssembly**, il2cpp_domain_get_assemblies, (Il2CppDomain*, size_t*))  \
    X(const Il2CppImage*, il2cpp_assembly_get_image, (const Il2CppAssembly*))          \
    X(Il2CppClass*, il2cpp_class_from_name, (const Il2CppImage*, const char*, const char*)) \
    X(const MethodInfo*, il2cpp_class_get_methods, (Il2CppClass*, void**))             \
    X(const char*, il2cpp_method_get_name, (const MethodInfo*))                        \
    X(uint32_t, il2cpp_method_get_param_count, (const MethodInfo*))                    \
    X(const Il2CppType*, il2cpp_method_get_param, (const MethodInfo*, uint32_t))       \
    X(const Il2CppType*, il2cpp_method_get_return_type, (const MethodInfo*))           \
    X(char*, il2cpp_type_get_name, (const Il2CppType*))                                \
    X(int, il2cpp_type_get_type, (const Il2CppType*))                                  \
    X(FieldInfo*, il2cpp_class_get_field_from_name, (Il2CppClass*, const char*))       \
    X(size_t, il2cpp_field_get_offset, (FieldInfo*))                                   \
    X(const Il2CppType*, il2cpp_field_get_type, (FieldInfo*))                          \
    X(const Il2CppType*, il2cpp_class_get_type, (Il2CppClass*))                        \
    X(Il2CppObject*, il2cpp_type_get_object, (const Il2CppType*))                      \
    X(Il2CppObject*, il2cpp_object_new, (const Il2CppClass*))                          \
    X(Il2CppString*, il2cpp_string_new, (const char*))                                 \
    X(void*, il2cpp_thread_attach, (Il2CppDomain*))                                    \
    X(GcHandle, il2cpp_gchandle_new, (Il2CppObject*, bool))                            \
    X(Il2CppObject*, il2cpp_gchandle_get_target, (GcHandle))                           \
    X(void, il2cpp_gchandle_free, (GcHandle))                                          \
    X(uint32_t, il2cpp_array_length, (void*))                                          \
    X(uint32_t, il2cpp_array_get_byte_length, (void*))                                 \
    X(Il2CppClass*, il2cpp_object_get_class, (Il2CppObject*))                          \
    X(const char*, il2cpp_class_get_name, (Il2CppClass*))                              \
    X(Il2CppClass*, il2cpp_class_get_parent, (Il2CppClass*))                           \
    X(void, il2cpp_field_static_get_value, (FieldInfo*, void*))                        \
    X(Il2CppObject*, il2cpp_method_get_object, (const MethodInfo*, Il2CppClass*))      \
    X(const MethodInfo*, il2cpp_method_get_from_reflection, (Il2CppObject*))           \
    X(Il2CppObject*, il2cpp_runtime_invoke, (const MethodInfo*, void*, void**, Il2CppObject**)) \
    X(void*, il2cpp_array_new, (Il2CppClass*, size_t))                                 \
    X(Il2CppClass*, il2cpp_class_from_type, (const Il2CppType*))                       \
    X(void, il2cpp_field_get_value, (Il2CppObject*, FieldInfo*, void*))                \
    X(void, il2cpp_field_set_value, (Il2CppObject*, FieldInfo*, void*))                \
    X(FieldInfo*, il2cpp_class_get_fields, (Il2CppClass*, void**))                     \
    X(const char*, il2cpp_field_get_name, (FieldInfo*))                                \
    X(int, il2cpp_field_get_flags, (FieldInfo*))                                       \
    X(Il2CppClass*, il2cpp_class_get_element_class, (Il2CppClass*))                    \
    X(Il2CppClass*, il2cpp_class_get_nested_types, (Il2CppClass*, void**))             \
    X(void, il2cpp_runtime_class_init, (Il2CppClass*))                                 \
    X(void, il2cpp_field_static_set_value, (FieldInfo*, void*))                        \
    X(Il2CppObject*, il2cpp_value_box, (Il2CppClass*, void*))                          \
    X(void, il2cpp_gc_wbarrier_set_field, (Il2CppObject*, void**, void*))

#define DECL_FN(ret, name, args) static ret(*name) args = nullptr;
IL2CPP_API(DECL_FN)
static int64_t (*p_gc_used)() = nullptr;  // 7: the managed heap, for the log
static int64_t (*p_gc_heap)() = nullptr;
static void* p_method_get_class_api = nullptr;
static void* (*p_resolve_icall)(const char*) = nullptr;  // 73: an engine method whose managed side is stripped

#include "handles.inc"  // 181: each handle of the game's memory let go of only once
static bool ResolveIl2CppApi(void* lib) {
    bool ok = true;
#define RESOLVE_FN(ret, name, args)                                \
    name = (ret(*) args)dlsym(lib, #name);                         \
    if (!name) { LOG("missing il2cpp export %s", #name); ok = false; }
    IL2CPP_API(RESOLVE_FN)
    // optional, only for the log's measurements, 7
    p_gc_used = (int64_t(*)())dlsym(lib, "il2cpp_gc_get_used_size");
    p_gc_heap = (int64_t(*)())dlsym(lib, "il2cpp_gc_get_heap_size");
    p_method_get_class_api = dlsym(lib, "il2cpp_method_get_class");
    p_resolve_icall = (void* (*)(const char*))dlsym(lib, "il2cpp_resolve_icall");
    if (ok) HandlesGuard();
    return ok;
}

// A class of the game by its namespace and name, or null (and a line in the log)
static Il2CppClass* FindClass(const char* ns, const char* name) {
    static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
    static std::unordered_map<std::string, Il2CppClass*> found;
    static auto askedWith = il2cpp_class_from_name;
    const std::string key = std::string(ns) + "." + name;
    pthread_mutex_lock(&lock);
    if (askedWith != il2cpp_class_from_name) askedWith = il2cpp_class_from_name, found.clear();
    auto known = found.find(key);
    Il2CppClass* was = known == found.end() ? nullptr : known->second;
    pthread_mutex_unlock(&lock);
    if (was) return was;
    size_t n = 0;
    const Il2CppAssembly** asms = il2cpp_domain_get_assemblies(il2cpp_domain_get(), &n);
    for (size_t i = 0; i < n; i++) {
        Il2CppClass* k = il2cpp_class_from_name(il2cpp_assembly_get_image(asms[i]), ns, name);
        if (!k) continue;
        pthread_mutex_lock(&lock);
        found[key] = k;
        pthread_mutex_unlock(&lock);
        return k;
    }
    LOG("class not found: %s.%s", ns, name);
    return nullptr;
}

// Finds a method by name + parameter count; optionally the first parameter's type name
static const MethodInfo* FindMethod(Il2CppClass* k, const char* name, int argc,
                                    const char* firstParamType = nullptr) {
    if (!k) return nullptr;
    void* it = nullptr;
    while (const MethodInfo* m = il2cpp_class_get_methods(k, &it)) {
        if (strcmp(il2cpp_method_get_name(m), name)) continue;
        if ((int)il2cpp_method_get_param_count(m) != argc) continue;
        if (firstParamType) {
            char* tn = il2cpp_type_get_name(il2cpp_method_get_param(m, 0));
            bool match = tn && !strcmp(tn, firstParamType);
            if (!match) continue;
        }
        return m;
    }
    LOG("method not found: %s(%d)", name, argc);
    return nullptr;
}

static inline void* MethodPtr(const MethodInfo* m) { return m ? *(void**)m : nullptr; }

// What the swapped hooks cost
struct HookTime {
    const MethodInfo* mi;
    void *hook, *orig;
    double all, game, inCall, worstOwn;  // seconds: hook with the game's part; the game's part; (this call); the mod's worst
    int calls, timed;  // all calls; those on timed frames
    char name[56];
};
static const int kHookTimes = 32;
static HookTime g_ht[kHookTimes];
static int g_hts = 0;
static bool g_hookTime = false;
// the hook's class name
static bool g_htSample = true;
static int g_htFrames = 0;  // frames timed since the last log line
template <int K> static void HookThunk(void* a, void* b) {
    HookTime& h = g_ht[K];
    h.calls++;
    if (!g_htSample) return ((void (*)(void*, void*))h.hook)(a, b);
    h.timed++;
    double was = h.inCall, t0 = NowSec();
    h.inCall = 0;
    ((void (*)(void*, void*))h.hook)(a, b);
    double d = NowSec() - t0, own = d - h.inCall;
    h.all += d;
    if (own > h.worstOwn) h.worstOwn = own;
    h.inCall = was;
}
template <int K> static void OrigThunk(void* a, void* b) {
    HookTime& h = g_ht[K];
    if (!g_htSample) return ((void (*)(void*, void*))h.orig)(a, b);
    double t0 = NowSec();
    ((void (*)(void*, void*))h.orig)(a, b);
    double d = NowSec() - t0;
    h.game += d, h.inCall += d;
}
template <int... K> struct HookThunks {
    static void* Hook(int k) { static void* const t[] = {(void*)HookThunk<K>...}; return t[k]; }
    static void* Orig(int k) { static void* const t[] = {(void*)OrigThunk<K>...}; return t[k]; }
};
typedef HookThunks<0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26,
                   27, 28, 29, 30, 31> kThunks;
static bool HookTimeable(const MethodInfo* mi) {
    if (!g_hookTime || g_hts >= kHookTimes || !il2cpp_method_get_param_count || !il2cpp_method_get_return_type ||
        !il2cpp_type_get_type)
        return false;
    if (il2cpp_method_get_param_count(mi) != 0) return false;
    const Il2CppType* r = il2cpp_method_get_return_type(mi);
    return r && il2cpp_type_get_type(r) == 0x01;  // IL2CPP_TYPE_VOID
}

static void SwapMethodPtr(const MethodInfo* mi, void* hook, void** origOut) {
    void** slot = (void**)mi;
    if (origOut && HookTimeable(mi)) {
        int k = g_hts++;
        HookTime& h = g_ht[k];
        h = {};
        h.mi = mi, h.hook = hook, h.orig = *slot;
        Il2CppClass* c = p_method_get_class_api ? ((Il2CppClass * (*)(const MethodInfo*)) p_method_get_class_api)(mi) : nullptr;
        const char* cn = c && il2cpp_class_get_name ? il2cpp_class_get_name(c) : nullptr;
        snprintf(h.name, sizeof(h.name), "%s%s%s", cn ? cn : "", cn ? "." : "", il2cpp_method_get_name(mi));
        *origOut = kThunks::Orig(k);
        *slot = kThunks::Hook(k);
        return;
    }
    if (origOut) *origOut = *slot;
    *slot = hook;
}

// ==== unity bridge ====

struct Vec3 { float x, y, z; };
struct Quat { float x, y, z, w; };
static Vec3 g_myHandPos[2] = {{0, -1e6f, 0}, {0, -1e6f, 0}};
static Vec3 g_myHeadPos = {0, 0, 0};  // the local player's head, this frame
struct Color { float r, g, b, a; };
static const int kMaxBones = 26;  // OpenXR hand joints
struct Pose {  // position + rotation, 7 floats (also the wire format)
    float px, py, pz, qx, qy, qz, qw;
};
#pragma pack(push, 1)
struct Fingers {
    uint8_t count;            // glove bones sent (bones 2..count-1 hold rotations)
    int16_t q[kMaxBones][4];  // local rotations, x/y/z/w * 32767
};
#pragma pack(pop)

struct Unity {
    Il2CppClass *Object, *GameObject, *Transform, *Shader, *Material, *Renderer, *Collider,
        *Application, *SceneManager, *Scene;
    size_t cachedPtrOffset = 0;

    const MethodInfo *mCreatePrimitive, *mGetComponent, *mGoGetTransform, *mSetActive,
        *mGetPosition, *mGetRotation, *mSetPosRot, *mSetLocalScale, *mDontDestroyOnLoad,
        *mShaderFind, *mMaterialCtor, *mSetColorByName, *mSetSharedMaterial, *mColliderEnabled,
        *mPersistentDataPath, *mGetActiveScene, *mSceneGetName, *mPlayerHead, *mPlayerLeft,
        *mPlayerRight;

    Il2CppObject *colliderType = nullptr, *rendererType = nullptr;
    bool ready = false;
} U;

static bool ResolveUnity() {
    U.Object = FindClass("UnityEngine", "Object");
    U.GameObject = FindClass("UnityEngine", "GameObject");
    U.Transform = FindClass("UnityEngine", "Transform");
    U.Shader = FindClass("UnityEngine", "Shader");
    U.Material = FindClass("UnityEngine", "Material");
    U.Renderer = FindClass("UnityEngine", "Renderer");
    U.Collider = FindClass("UnityEngine", "Collider");
    U.Application = FindClass("UnityEngine", "Application");
    U.SceneManager = FindClass("UnityEngine.SceneManagement", "SceneManager");
    U.Scene = FindClass("UnityEngine.SceneManagement", "Scene");
    Il2CppClass* Player = FindClass("Footlong", "Player");
    if (!U.Object || !U.GameObject || !U.Transform || !U.Renderer || !U.Collider || !Player)
        return false;

    FieldInfo* cp = il2cpp_class_get_field_from_name(U.Object, "m_CachedPtr");
    U.cachedPtrOffset = cp ? il2cpp_field_get_offset(cp) : 0x10;

    U.mCreatePrimitive = FindMethod(U.GameObject, "CreatePrimitive", 1);
    U.mGetComponent = FindMethod(U.GameObject, "GetComponent", 1, "System.Type");
    U.mGoGetTransform = FindMethod(U.GameObject, "get_transform", 0);
    U.mSetActive = FindMethod(U.GameObject, "SetActive", 1);
    U.mGetPosition = FindMethod(U.Transform, "get_position", 0);
    U.mGetRotation = FindMethod(U.Transform, "get_rotation", 0);
    U.mSetPosRot = FindMethod(U.Transform, "SetPositionAndRotation", 2);
    U.mSetLocalScale = FindMethod(U.Transform, "set_localScale", 1);
    U.mDontDestroyOnLoad = FindMethod(U.Object, "DontDestroyOnLoad", 1);
    U.mShaderFind = FindMethod(U.Shader, "Find", 1);
    U.mMaterialCtor = FindMethod(U.Material, ".ctor", 1, "UnityEngine.Shader");
    U.mSetColorByName = FindMethod(U.Material, "SetColor", 2, "System.String");
    U.mSetSharedMaterial = FindMethod(U.Renderer, "set_sharedMaterial", 1);
    U.mColliderEnabled = FindMethod(U.Collider, "set_enabled", 1);
    U.mPersistentDataPath = FindMethod(U.Application, "get_persistentDataPath", 0);
    U.mGetActiveScene = FindMethod(U.SceneManager, "GetActiveScene", 0);
    U.mSceneGetName = FindMethod(U.Scene, "GetNameInternal", 1);
    U.mPlayerHead = FindMethod(Player, "get_Head", 0);
    U.mPlayerLeft = FindMethod(Player, "get_LeftHand", 0);
    U.mPlayerRight = FindMethod(Player, "get_RightHand", 0);

    const MethodInfo* required[] = {U.mCreatePrimitive, U.mGetComponent, U.mGoGetTransform,
                                    U.mSetActive, U.mGetPosition, U.mGetRotation, U.mSetPosRot,
                                    U.mSetLocalScale, U.mPlayerHead, U.mPlayerLeft, U.mPlayerRight};
    for (const MethodInfo* m : required)
        if (!m) return false;

    U.colliderType = il2cpp_type_get_object(il2cpp_class_get_type(U.Collider));
    U.rendererType = il2cpp_type_get_object(il2cpp_class_get_type(U.Renderer));
    il2cpp_gchandle_new(U.colliderType, false);
    il2cpp_gchandle_new(U.rendererType, false);
    U.ready = true;
    return true;
}

// Whether objects of a class are Unity objects (have m_CachedPtr)
static bool IsUnityClass(Il2CppClass* k) {
    struct Ent { Il2CppClass* k; bool unity; };
    static Ent tab[512];
    if (!k) return false;
    size_t h = ((uintptr_t)k >> 4) & 511;
    for (int i = 0; i < 512; i++) {
        Ent& e = tab[(h + i) & 511];
        if (e.k == k) return e.unity;
        if (!e.k) {
            bool u = false;
            for (Il2CppClass* c = k; c; c = il2cpp_class_get_parent(c))
                if (c == U.Object) { u = true; break; }
            e.k = k;
            e.unity = u;
            return u;
        }
    }
    // table full (never in practice): answer without caching
    for (Il2CppClass* c = k; c; c = il2cpp_class_get_parent(c))
        if (c == U.Object) return true;
    return false;
}

// A game object remembered from one frame to the next
struct Pin {
    Il2CppObject* p = nullptr;
    GcHandle h = 0;
    Il2CppObject* operator=(Il2CppObject* o) {
        if (o == p) return o;
        if (h) il2cpp_gchandle_free(h);
        h = o ? il2cpp_gchandle_new(o, false) : 0;
        return p = o;
    }
    operator Il2CppObject*() const { return p; }
};

// Unity's "fake null": a destroyed object keeps its managed wrapper but loses m_CachedPtr
static bool Alive(Il2CppObject* o) {
    if (!o) return false;
    if (U.Object && !IsUnityClass(*(Il2CppClass**)o)) return true;
    return *(void**)((char*)o + U.cachedPtrOffset) != nullptr;
}

// A live Unity object: safe to hand to Unity's own functions (name, transform...)
static bool UAlive(Il2CppObject* o) {
    return o && (!U.Object || IsUnityClass(*(Il2CppClass**)o)) && *(void**)((char*)o + U.cachedPtrOffset) != nullptr;
}

// A GameObject asked as if it were a component, or a component as if it were a GameObject
static const MethodInfo *g_mCompGo = nullptr, *g_mCompTr = nullptr;  // Component.get_gameObject, get_transform
static const MethodInfo* RightKind(const MethodInfo* m, Il2CppObject* self) {
    if (!self || !U.GameObject || !g_mCompGo || !g_mCompTr || (m != U.mGoGetTransform && m != g_mCompGo && m != g_mCompTr)) return m;
    Il2CppClass* k = *(Il2CppClass**)self;
    if ((k == U.GameObject) == (m == U.mGoGetTransform)) return m;
    static const bool off = TEST_SWITCH("RIGHTKIND_OFF");
    static int logs = 0;
    if (LogMore(logs, 20)) LOG("wrong kind of thing asked for its place: %s%s", il2cpp_class_get_name ? il2cpp_class_get_name(k) : "?", off ? "" : ", asked the right way");
    return off ? m : m == U.mGoGetTransform ? g_mCompTr : m == g_mCompTr ? U.mGoGetTransform : nullptr;
}
// A plain object of the game's asked for its place or its GameObject
static bool PlainAsked(const MethodInfo* m, Il2CppObject* self) {
    if (!self || !U.Object || !m || (m != g_mCompGo && m != g_mCompTr && m != U.mGoGetTransform) || IsUnityClass(*(Il2CppClass**)self)) return false;
    static int logs = 0;
    if (LogMore(logs, 20)) LOG("wrong kind of thing asked for its place: %s is no part of the scene, not asked", il2cpp_class_get_name ? il2cpp_class_get_name(*(Il2CppClass**)self) : "?");
    return true;
}
static Il2CppObject* CallObj0(const MethodInfo* m, Il2CppObject* self) {
    if (PlainAsked(m, self)) return nullptr;
    if (!(m = RightKind(m, self))) return self;  // a GameObject's GameObject
    return ((Il2CppObject * (*)(Il2CppObject*, const MethodInfo*)) MethodPtr(m))(self, m);
}
static bool CallBool0(const MethodInfo* m, Il2CppObject* self) {  // a getter that can't throw (Behaviour.enabled)
    return ((bool (*)(Il2CppObject*, const MethodInfo*))MethodPtr(m))(self, m);
}
static Vec3 GetPos(Il2CppObject* t) {
    return ((Vec3(*)(Il2CppObject*, const MethodInfo*))MethodPtr(U.mGetPosition))(t, U.mGetPosition);
}
static Quat GetRot(Il2CppObject* t) {
    return ((Quat(*)(Il2CppObject*, const MethodInfo*))MethodPtr(U.mGetRotation))(t, U.mGetRotation);
}
static void SetPosRot(Il2CppObject* t, Vec3 p, Quat q) {
    ((void (*)(Il2CppObject*, Vec3, Quat, const MethodInfo*))MethodPtr(U.mSetPosRot))(t, p, q, U.mSetPosRot);
}
static void SetActive(Il2CppObject* go, bool on) {
    ((void (*)(Il2CppObject*, bool, const MethodInfo*))MethodPtr(U.mSetActive))(go, on, U.mSetActive);
}
static Il2CppObject* GetComponent(Il2CppObject* go, Il2CppObject* type) {
    return ((Il2CppObject * (*)(Il2CppObject*, Il2CppObject*, const MethodInfo*))
                MethodPtr(U.mGetComponent))(go, type, U.mGetComponent);
}

static void Utf16ToUtf8(const Il2CppString* s, char* out, size_t cap) {
    size_t o = 0;
    if (s)
        for (int i = 0; i < s->length && o + 1 < cap; i++) {
            uint16_t c = s->chars[i];
            out[o++] = c < 128 ? (char)c : '?';
        }
    out[o] = 0;
}

// While the Hub is loaded a second time (economy.inc, 125): another place, until the new one is there
static uint32_t g_sceneShift = 0;
static uint32_t ActiveSceneHash() {
    if (!U.mGetActiveScene || !U.mSceneGetName) return 0;
    // the handle is passed along untouched; the name is only asked for when it changes
    uint64_t handle = ((uint64_t(*)(const MethodInfo*))MethodPtr(U.mGetActiveScene))(U.mGetActiveScene);
    static uint64_t lastHandle = 0;
    static uint32_t lastHash = 0;
    static bool known = false;
    if (known && handle == lastHandle) return lastHash ^ g_sceneShift;
    g_sceneShift = 0;
    Il2CppString* name =
        ((Il2CppString * (*)(uint64_t, const MethodInfo*)) MethodPtr(U.mSceneGetName))(handle, U.mSceneGetName);
    char buf[128];
    Utf16ToUtf8(name, buf, sizeof(buf));
    uint32_t h = 2166136261u;  // FNV-1a
    for (char* c = buf; *c; c++) h = (h ^ (uint8_t)*c) * 16777619u;
    if (h != lastHash) {
        LOG("scene: %s", buf);
        lastHash = h;
    }
    lastHandle = handle;
    known = buf[0] != 0;
    return h;
}

// ==== ghost ====

static Il2CppObject* g_ghostMat = nullptr;

static Il2CppObject* MakeGhostMaterial() {
    if (!U.mShaderFind || !U.mMaterialCtor || !U.Material) return nullptr;
    const char* shaders[] = {"Universal Render Pipeline/Unlit", "Universal Render Pipeline/Simple Lit",
                             "Universal Render Pipeline/Lit"};
    for (const char* sn : shaders) {
        Il2CppObject* sh = ((Il2CppObject * (*)(Il2CppString*, const MethodInfo*))
                                MethodPtr(U.mShaderFind))(il2cpp_string_new(sn), U.mShaderFind);
        if (!Alive(sh)) continue;
        Il2CppObject* mat = il2cpp_object_new(U.Material);
        ((void (*)(Il2CppObject*, Il2CppObject*, const MethodInfo*))MethodPtr(U.mMaterialCtor))(
            mat, sh, U.mMaterialCtor);
        if (!Alive(mat)) continue;
        Color c = {g_cfg.color[0], g_cfg.color[1], g_cfg.color[2], 1.0f};
        if (U.mSetColorByName) {
            auto setColor = (void (*)(Il2CppObject*, Il2CppString*, Color, const MethodInfo*))MethodPtr(
                U.mSetColorByName);
            setColor(mat, il2cpp_string_new("_BaseColor"), c, U.mSetColorByName);
            setColor(mat, il2cpp_string_new("_Color"), c, U.mSetColorByName);
        }
        il2cpp_gchandle_new(mat, false);
        LOG("ghost material uses shader '%s'", sn);
        return mat;
    }
    LOG("no URP shader found; ghost uses Unity's default material");
    return nullptr;
}

struct GhostPart {
    GcHandle handle = 0;
    Il2CppObject* go = nullptr;
    Pin tr;
};

enum { PART_HEAD, PART_LEFT, PART_RIGHT, PART_BODY, PART_COUNT };
static PerFriend<GhostPart[PART_COUNT]> g_ghostOf;
#define g_ghost g_ghostOf[g_who]
static PerFriend<bool> g_ghostVisibleOf;
#define g_ghostVisible g_ghostVisibleOf[g_who]

static bool GhostAlive() {
    for (auto& p : g_ghost)
        if (!Alive(p.go)) return false;
    return true;
}

static void DestroyGhostHandles() {
    for (auto& p : g_ghost) {
        if (p.handle) il2cpp_gchandle_free(p.handle);
        p.tr = nullptr;
        p = GhostPart();
    }
}

static bool BuildGhost() {
    DestroyGhostHandles();
    if (!g_ghostMat || !Alive(g_ghostMat)) g_ghostMat = MakeGhostMaterial();
    // PrimitiveType: Sphere=0, Capsule=1, Cylinder=2, Cube=3
    const int prim[PART_COUNT] = {0, 3, 3, 1};
    const Vec3 scale[PART_COUNT] = {{0.22f, 0.25f, 0.22f}, {0.08f, 0.05f, 0.12f},
                                    {0.08f, 0.05f, 0.12f}, {0.30f, 0.30f, 0.30f}};
    auto createPrimitive = (Il2CppObject * (*)(int, const MethodInfo*)) MethodPtr(U.mCreatePrimitive);
    for (int i = 0; i < PART_COUNT; i++) {
        Il2CppObject* go = createPrimitive(prim[i], U.mCreatePrimitive);
        if (!Alive(go)) {
            LOG("CreatePrimitive failed");
            return false;
        }
        g_ghost[i].go = go;
        g_ghost[i].handle = il2cpp_gchandle_new(go, false);
        g_ghost[i].tr = CallObj0(U.mGoGetTransform, go);
        // Visual only: no physics collisions with the world, guns or Sosigs
        Il2CppObject* col = GetComponent(go, U.colliderType);
        if (col && U.mColliderEnabled)
            ((void (*)(Il2CppObject*, bool, const MethodInfo*))MethodPtr(U.mColliderEnabled))(
                col, false, U.mColliderEnabled);
        Il2CppObject* rend = GetComponent(go, U.rendererType);
        if (rend && g_ghostMat && U.mSetSharedMaterial)
            ((void (*)(Il2CppObject*, Il2CppObject*, const MethodInfo*))MethodPtr(U.mSetSharedMaterial))(
                rend, g_ghostMat, U.mSetSharedMaterial);
        ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(U.mSetLocalScale))(
            g_ghost[i].tr, scale[i], U.mSetLocalScale);
        if (U.mDontDestroyOnLoad)
            ((void (*)(Il2CppObject*, const MethodInfo*))MethodPtr(U.mDontDestroyOnLoad))(
                go, U.mDontDestroyOnLoad);
    }
    g_ghostVisible = true;
    LOG("ghost built");
    return true;
}

static void ShowGhost(bool on) {
    if (on == g_ghostVisible) return;
    for (auto& p : g_ghost)
        if (Alive(p.go)) SetActive(p.go, on);
    g_ghostVisible = on;
}

// Hand pose as the game draws it
struct GloveApi {
    const MethodInfo *mGetInteractionHand = nullptr, *mWearingGloves = nullptr, *mGetBone = nullptr,
                     *mGetBones = nullptr, *mGetRoot = nullptr, *mLocalRot = nullptr, *mSetLocalRot = nullptr;
    size_t offAnimator = 0;
    bool ok = false, tried = false;
} G;

static void ResolveGloves() {
    G.tried = true;
    Il2CppClass* Player = FindClass("Footlong", "Player");
    Il2CppClass* IH = FindClass("Footlong", "InteractionHand");
    Il2CppClass* HA = FindClass("Footlong", "HandAnimator");
    Il2CppClass* Gl = FindClass("Footlong", "Gloves");
    if (!Player || !IH || !HA || !Gl) return;
    G.mGetInteractionHand = FindMethod(Player, "GetInteractionHand", 1);
    G.mWearingGloves = FindMethod(HA, "get_WearingGloves", 0);
    G.mGetBone = FindMethod(Gl, "GetBone", 2);
    G.mGetBones = FindMethod(Gl, "GetBones", 1);
    G.mGetRoot = FindMethod(Gl, "GetRoot", 1);
    G.mLocalRot = FindMethod(U.Transform, "get_localRotation", 0);
    G.mSetLocalRot = FindMethod(U.Transform, "set_localRotation", 1);
    FieldInfo* f = il2cpp_class_get_field_from_name(IH, "animator");
    G.offAnimator = f ? il2cpp_field_get_offset(f) : 0;
    G.ok = G.mGetInteractionHand && G.mWearingGloves && G.mGetBone && G.offAnimator;
    LOG("glove-bone hand tracking: %s; finger sync: %s", G.ok ? "on" : "off (using controller positions)",
        (G.ok && G.mGetBones && G.mLocalRot && G.mSetLocalRot) ? "on" : "off");
}

static void* GloveBones(Il2CppObject* gloves, int which) {
    if (!gloves || !G.mGetBones) return nullptr;
    return ((void* (*)(Il2CppObject*, int, const MethodInfo*))MethodPtr(G.mGetBones))(gloves, which, G.mGetBones);
}

// ==== hot dog ====

static float QYaw(Quat q) {
    return atan2f(2.f * (q.w * q.y + q.x * q.z), 1.f - 2.f * (q.y * q.y + q.x * q.x));
}
static Quat YawQuat(float yaw) { return {0.f, sinf(yaw * 0.5f), 0.f, cosf(yaw * 0.5f)}; }
static Quat QMul(Quat a, Quat b) {
    return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
            a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}
static Quat QInv(Quat q) { return {-q.x, -q.y, -q.z, q.w}; }
// Blend between two rotations (normalised lerp, shortest way round)
static Quat QNlerp(Quat a, Quat b, float t) {
    float d = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
    float sg = d < 0 ? -1.f : 1.f;
    Quat m = {a.x + (sg * b.x - a.x) * t, a.y + (sg * b.y - a.y) * t, a.z + (sg * b.z - a.z) * t,
              a.w + (sg * b.w - a.w) * t};
    float l = sqrtf(m.x * m.x + m.y * m.y + m.z * m.z + m.w * m.w);
    return l > 1e-6f ? Quat{m.x / l, m.y / l, m.z / l, m.w / l} : a;
}
static Vec3 QRot(Quat q, Vec3 v) {
    Vec3 u = {q.x, q.y, q.z};
    Vec3 t = {2.f * (u.y * v.z - u.z * v.y), 2.f * (u.z * v.x - u.x * v.z), 2.f * (u.x * v.y - u.y * v.x)};
    return {v.x + q.w * t.x + (u.y * t.z - u.z * t.y), v.y + q.w * t.y + (u.z * t.x - u.x * t.z),
            v.z + q.w * t.z + (u.x * t.y - u.y * t.x)};
}

struct HotdogApi {
    Il2CppClass *PMB = nullptr, *Skeleton = nullptr, *Rigidbody = nullptr, *Resources = nullptr;
    Il2CppObject *jointType = nullptr;
    Il2CppObject *pmbType = nullptr, *rbType = nullptr, *componentType = nullptr, *transformType = nullptr,
                 *handAnimType = nullptr, *gloveSwitcherType = nullptr;
    const MethodInfo *mFindByType = nullptr, *mFindAll = nullptr, *mInstantiate = nullptr,
                     *mDestroyImmediate = nullptr, *mCompGameObject = nullptr, *mGetComponentsInternal = nullptr,
                     *mRbKinematic = nullptr, *mRbDetect = nullptr, *mSetPosition = nullptr, *mSetRotation = nullptr,
                     *mGetLocalScale = nullptr, *mGetLossyScale = nullptr, *mBone[4] = {}, *mGetName = nullptr,
                     *mCameraMain = nullptr, *mCullingMask = nullptr, *mGetLayer = nullptr, *mSetLayer = nullptr,
                     *mActiveSelf = nullptr, *mGetParent = nullptr, *mBehaviourEnabled = nullptr,
                     *mForceOff = nullptr, *mGetForceOff = nullptr, *mRendEnabled = nullptr, *mSetRendEnabled = nullptr,
                     *mCompTransform = nullptr, *mChildCount = nullptr, *mGetChild = nullptr;
    Il2CppObject* bone0 = nullptr;
    const MethodInfo *mRbMovePos = nullptr, *mRbMoveRot = nullptr, *mRbLinVel = nullptr, *mRbAngVel = nullptr,
                     *mRbInterp = nullptr, *mRbGetPos = nullptr, *mRbGetRot = nullptr, *mRbGetLin = nullptr, *mRbGetAng = nullptr, *mRbSetPos = nullptr, *mRbSetRot = nullptr, *mGetLocalPos = nullptr, *mSetLocalPos = nullptr,
                     *mGetLocalRot = nullptr, *mSetLocalRot = nullptr;
    const MethodInfo *mJointTo = nullptr, *mJointAnchor = nullptr, *mJointSetAnchor = nullptr, *mJointSetTo = nullptr, *mJointAuto = nullptr;
    size_t offBending = 0;
    size_t offMimicPlayer = 0, offMimicMirrored = 0, offSwitcherMirrored = 0, offSwitcherMatch = 0, offHand = 0;
    size_t offSkeleton = 0, offLeft = 0, offRight = 0, offHeadRef = 0, offFirstBone = 0, offHalfUp = 0;
    bool ok = false;
} H;

static bool ResolveHotdog() {
    H.PMB = FindClass("Footlong", "PlayerMirrorBody");
    H.Skeleton = FindClass("Footlong", "SosigSkeleton");
    H.Rigidbody = FindClass("UnityEngine", "Rigidbody");
    H.Resources = FindClass("UnityEngine", "Resources");
    if (!H.PMB || !H.Skeleton || !H.Rigidbody) return false;
    H.pmbType = il2cpp_type_get_object(il2cpp_class_get_type(H.PMB));
    H.rbType = il2cpp_type_get_object(il2cpp_class_get_type(H.Rigidbody));
    if (Il2CppClass* Joint = FindClass("UnityEngine", "Joint")) {
        H.jointType = il2cpp_type_get_object(il2cpp_class_get_type(Joint));
        il2cpp_gchandle_new(H.jointType, false);
        H.mJointTo = FindMethod(Joint, "get_connectedBody", 0);
        H.mJointAnchor = FindMethod(Joint, "get_anchor", 0);
        H.mJointSetAnchor = FindMethod(Joint, "set_anchor", 1);
        H.mJointSetTo = FindMethod(Joint, "set_connectedAnchor", 1);
        H.mJointAuto = FindMethod(Joint, "set_autoConfigureConnectedAnchor", 1);
    }
    il2cpp_gchandle_new(H.pmbType, false);
    il2cpp_gchandle_new(H.rbType, false);
    H.mFindByType = FindMethod(U.Object, "FindObjectsByType", 3, "System.Type");
    H.mFindAll = H.Resources ? FindMethod(H.Resources, "FindObjectsOfTypeAll", 1, "System.Type") : nullptr;
    H.mInstantiate = FindMethod(U.Object, "Instantiate", 1, "UnityEngine.Object");
    H.mDestroyImmediate = FindMethod(U.Object, "DestroyImmediate", 1, "UnityEngine.Object");
    H.mGetName = FindMethod(U.Object, "get_name", 0);
    Il2CppClass* Component = FindClass("UnityEngine", "Component");
    H.mCompGameObject = FindMethod(Component, "get_gameObject", 0);
    H.mCompTransform = FindMethod(Component, "get_transform", 0);
    g_mCompGo = H.mCompGameObject, g_mCompTr = H.mCompTransform;
    if (Component) {
        H.componentType = il2cpp_type_get_object(il2cpp_class_get_type(Component));
        il2cpp_gchandle_new(H.componentType, false);
    }
    H.mGetComponentsInternal = FindMethod(U.GameObject, "GetComponentsInternal", 6);
    H.mRbKinematic = FindMethod(H.Rigidbody, "set_isKinematic", 1);
    H.mRbDetect = FindMethod(H.Rigidbody, "set_detectCollisions", 1);
    H.mRbMovePos = FindMethod(H.Rigidbody, "MovePosition", 1);
    H.mRbMoveRot = FindMethod(H.Rigidbody, "MoveRotation", 1);
    H.mRbLinVel = FindMethod(H.Rigidbody, "set_linearVelocity", 1);
    H.mRbAngVel = FindMethod(H.Rigidbody, "set_angularVelocity", 1);
    H.mRbInterp = FindMethod(H.Rigidbody, "set_interpolation", 1);
    H.mRbGetPos = FindMethod(H.Rigidbody, "get_position", 0);
    H.mRbGetRot = FindMethod(H.Rigidbody, "get_rotation", 0);
    H.mRbGetLin = FindMethod(H.Rigidbody, "get_linearVelocity", 0);
    H.mRbGetAng = FindMethod(H.Rigidbody, "get_angularVelocity", 0);
    H.mRbSetPos = FindMethod(H.Rigidbody, "set_position", 1);
    H.mRbSetRot = FindMethod(H.Rigidbody, "set_rotation", 1);
    H.mGetLocalPos = FindMethod(U.Transform, "get_localPosition", 0);
    H.mSetLocalPos = FindMethod(U.Transform, "set_localPosition", 1);
    H.mGetLocalRot = FindMethod(U.Transform, "get_localRotation", 0);
    H.mSetLocalRot = FindMethod(U.Transform, "set_localRotation", 1);
    H.mSetPosition = FindMethod(U.Transform, "set_position", 1);
    H.mSetRotation = FindMethod(U.Transform, "set_rotation", 1);
    H.mGetLocalScale = FindMethod(U.Transform, "get_localScale", 0);
    if (Il2CppClass* Camera = FindClass("UnityEngine", "Camera")) {
        H.mCameraMain = FindMethod(Camera, "get_main", 0);
        H.mCullingMask = FindMethod(Camera, "get_cullingMask", 0);
    }
    H.mForceOff = FindMethod(U.Renderer, "set_forceRenderingOff", 1);
    H.mGetForceOff = FindMethod(U.Renderer, "get_forceRenderingOff", 0);
    H.mRendEnabled = FindMethod(U.Renderer, "get_enabled", 0);
    H.mSetRendEnabled = FindMethod(U.Renderer, "set_enabled", 1);
    H.mChildCount = FindMethod(U.Transform, "get_childCount", 0);
    H.mGetChild = FindMethod(U.Transform, "GetChild", 1);
    H.mGetLayer = FindMethod(U.GameObject, "get_layer", 0);
    H.mSetLayer = FindMethod(U.GameObject, "set_layer", 1);
    H.mActiveSelf = FindMethod(U.GameObject, "get_activeSelf", 0);
    H.mGetParent = FindMethod(U.Transform, "get_parent", 0);
    if (Il2CppClass* Behaviour = FindClass("UnityEngine", "Behaviour"))
        H.mBehaviourEnabled = FindMethod(Behaviour, "set_enabled", 1);
    H.transformType = il2cpp_type_get_object(il2cpp_class_get_type(U.Transform));
    il2cpp_gchandle_new(H.transformType, false);
    if (Il2CppClass* HA = FindClass("Footlong", "HandAnimator")) {
        H.handAnimType = il2cpp_type_get_object(il2cpp_class_get_type(HA));
        il2cpp_gchandle_new(H.handAnimType, false);
        if (FieldInfo* f = il2cpp_class_get_field_from_name(HA, "mimicPlayer")) H.offMimicPlayer = il2cpp_field_get_offset(f);
        if (FieldInfo* f = il2cpp_class_get_field_from_name(HA, "mimicMirrored")) H.offMimicMirrored = il2cpp_field_get_offset(f);
        if (FieldInfo* f = il2cpp_class_get_field_from_name(HA, "hand")) H.offHand = il2cpp_field_get_offset(f);
    }
    if (Il2CppClass* GS = FindClass("Footlong", "GloveSwitcher")) {
        H.gloveSwitcherType = il2cpp_type_get_object(il2cpp_class_get_type(GS));
        il2cpp_gchandle_new(H.gloveSwitcherType, false);
        if (FieldInfo* f = il2cpp_class_get_field_from_name(GS, "mirrored")) H.offSwitcherMirrored = il2cpp_field_get_offset(f);
        if (FieldInfo* f = il2cpp_class_get_field_from_name(GS, "matchPlayerGloveSlot")) H.offSwitcherMatch = il2cpp_field_get_offset(f);
    }
    H.mGetLossyScale = FindMethod(U.Transform, "get_lossyScale", 0);
    const char* bones[4] = {"get_Bone0", "get_Bone1", "get_Bone2", "get_Bone3"};
    for (int i = 0; i < 4; i++) H.mBone[i] = FindMethod(H.Skeleton, bones[i], 0);
    FieldInfo* f;
    if ((f = il2cpp_class_get_field_from_name(H.PMB, "skeleton"))) H.offSkeleton = il2cpp_field_get_offset(f);
    if ((f = il2cpp_class_get_field_from_name(H.PMB, "leftHand"))) H.offLeft = il2cpp_field_get_offset(f);
    if ((f = il2cpp_class_get_field_from_name(H.PMB, "rightHand"))) H.offRight = il2cpp_field_get_offset(f);
    if ((f = il2cpp_class_get_field_from_name(H.PMB, "headRefOffset"))) H.offHeadRef = il2cpp_field_get_offset(f);
    if ((f = il2cpp_class_get_field_from_name(H.PMB, "bending"))) H.offBending = il2cpp_field_get_offset(f);
    // the mirror's straight pose: bone0 at firstBoneHeight, each next bone 2 x halfBoneUp higher
    if ((f = il2cpp_class_get_field_from_name(H.PMB, "firstBoneHeight"))) H.offFirstBone = il2cpp_field_get_offset(f);
    if ((f = il2cpp_class_get_field_from_name(H.PMB, "halfBoneUp"))) H.offHalfUp = il2cpp_field_get_offset(f);
    H.ok = (H.mFindByType || H.mFindAll) && H.mInstantiate && H.mDestroyImmediate && H.mCompGameObject &&
           H.mGetComponentsInternal && H.mSetPosition && H.mSetRotation && H.mBone[3] && H.offSkeleton &&
           H.offLeft && H.offRight;
    LOG("hot dog ghost support: %s", H.ok ? "available" : "missing pieces, using cyan ghost");
    return H.ok;
}

static void* ArrayAt(void* arr, uint32_t i) { return ((void**)((char*)arr + 0x20))[i]; }
// Put an object into a field or array slot of another one (telling the garbage collector)
static void StoreRef(void* owner, void* slot, Il2CppObject* v) {
    if (il2cpp_gc_wbarrier_set_field) il2cpp_gc_wbarrier_set_field((Il2CppObject*)owner, (void**)slot, v);
    else *(void**)slot = v;
}

static void ObjName(Il2CppObject* o, char* out, size_t cap) {
    out[0] = 0;
    if (!H.mGetName || !UAlive(o)) return;
    Il2CppString* n =
        ((Il2CppString * (*)(Il2CppObject*, const MethodInfo*)) MethodPtr(H.mGetName))(o, H.mGetName);
    Utf16ToUtf8(n, out, cap);
}

static void* GetComponentsDeep(Il2CppObject* go, Il2CppObject* type) {
    // GameObject.GetComponentsInternal(type, useSearchTypeAsArrayReturnType, recursive, includeInactive, reverse, resultList)
    return ((void* (*)(Il2CppObject*, Il2CppObject*, bool, bool, bool, bool, void*, const MethodInfo*))
                MethodPtr(H.mGetComponentsInternal))(go, type, true, true, true, false, nullptr,
                                                     H.mGetComponentsInternal);
}

static void SetRot(Il2CppObject* t, Quat q) {
    ((void (*)(Il2CppObject*, Quat, const MethodInfo*))MethodPtr(H.mSetRotation))(t, q, H.mSetRotation);
}

struct Hotdog {
    GcHandle handle = 0;
    Il2CppObject *go = nullptr, *root = nullptr, *head = nullptr, *left = nullptr, *right = nullptr;
    Vec3 headInRoot = {0, 1.6f, 0};  // head bone position in the root's space, default pose
    Quat headCorr = {0, 0, 0, 1};    // head bone rotation relative to the root, default pose
    Vec3 headRef = {0, 0, 0};        // PlayerMirrorBody.headRefOffset
    bool visible = false;
    void* bones[2] = {};             // ghost glove bone arrays (left, right)
    GcHandle bonesHandle[2] = {};
    uint32_t boneCount[2] = {};
    Il2CppObject* renderers[24] = {};
    int rendererCount = 0;
    bool physics = false;            // joint mode: head rigidbody steered, body hangs on joints
    bool sway = false;               // swing mode: rigid body hanging from the head like a pendulum
    struct V2 { float x, z; } swayOff, swayVel;  // horizontal offset of the body below the head
    Vec3 lastHead = {}, lastHeadVel = {}, headAcc = {};  // filtered head velocity / acceleration
    bool swayInit = false;
    // The mirror's bone chain
    bool chain = false;
    float halfUp = 0.2f, firstY = 0.3f, scale = 1.f;  // root-local units; scale = the root's
    bool needsPlace = true;          // teleport the whole body to the target next frame
    Il2CppObject* rbHead = nullptr;
    Il2CppObject* skelBones[4] = {}; // skeleton bones and their default local poses
    Vec3 boneLP[4] = {};
    Quat boneLR[4] = {};
    bool still = false;              // joint mode: in the grinder, the physics stopped (g_dogGrinds)
    Il2CppObject* boneRb[3] = {};    // joint mode: the bodies of the bones below the head
    Il2CppObject* rbs[8] = {};
    int rbCount = 0;
    // joint mode, when their head is low (54, FitDog in ghostbody.inc)
    Il2CppObject* joint[3] = {};     // the three joints, and where they hold on to both bones, standing
    Vec3 jointAt[3] = {}, jointTo[3] = {};
    bool shapes = false;             // its bones have the mirror's own shapes on: they lie on the floor by themselves (DogShapes)
    bool fits = false;               // all three were found: the bones can be moved closer together
    float close = 1.f;               // how far apart they are now (1: as they stand)
    float lay = 0.f;                 // how far the lower ones are laid back (0: not)
    float upright[3] = {};           // the bones' own, as they are (1: upright): they get there a moment later
    float layYaw = 0.f, layRoom = 1.f;  // which way "back" is; how much of that there's room for
};
static PerFriend<Hotdog> g_dogOf;
#define g_dog g_dogOf[g_who]
// What g_dog points to besides its GameObject is used every frame
static PerFriend<std::vector<GcHandle>> g_dogKeepsOf;
#define g_dogKeeps g_dogKeepsOf[g_who]
static void KeepDogParts() {
    for (GcHandle h : g_dogKeeps) il2cpp_gchandle_free(h);  // the last ghost's
    g_dogKeeps.clear();
    if (TEST_SWITCH("DOGKEEP_OFF")) return;
    auto keep = [](Il2CppObject* o) { if (o) g_dogKeeps.push_back(il2cpp_gchandle_new(o, false)); };
    for (Il2CppObject* o : {g_dog.root, g_dog.head, g_dog.left, g_dog.right, g_dog.rbHead}) keep(o);
    for (Il2CppObject* o : g_dog.skelBones) keep(o);
    for (Il2CppObject* o : g_dog.boneRb) keep(o);
    for (Il2CppObject* o : g_dog.joint) keep(o);
    for (Il2CppObject* o : g_dog.rbs) keep(o);
}
static void FleshGone();  // pvp.inc: blades in it are let go of first
// Takes the hot dog out of the scene, and lets go of what was held for it
static void DestroyHotdog() {
    FleshGone();
    Il2CppObject* old = g_dog.go;
    if (g_dog.handle) il2cpp_gchandle_free(g_dog.handle);
    for (GcHandle h : g_dog.bonesHandle) if (h) il2cpp_gchandle_free(h);
    g_dog = Hotdog();
    if (Alive(old)) ((void (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mDestroyImmediate))(old, H.mDestroyImmediate);
}
static PerFriend<uint32_t> g_dogTriedSceneOf;
#define g_dogTriedScene g_dogTriedSceneOf[g_who]
static PerFriend<uint32_t> g_dogBuiltSceneOf;
#define g_dogBuiltScene g_dogBuiltSceneOf[g_who]

static float TotalScaleY(Il2CppObject* comp) {
    const MethodInfo* m = H.mGetLossyScale ? H.mGetLossyScale : H.mGetLocalScale;
    if (!m) return 1;
    Il2CppObject* t = CallObj0(U.mGoGetTransform, CallObj0(H.mCompGameObject, comp));
    if (!Alive(t)) return 1;
    return fabsf(((Vec3(*)(Il2CppObject*, const MethodInfo*))MethodPtr(m))(t, m).y);
}

static int g_mirrorScore = -1;  // of the last FindMirrorBody: 2+ = it has hands
static Il2CppObject* FindMirrorBody() {
    void* arr = nullptr;
    if (H.mFindByType)  // FindObjectsInactive.Include = 1, FindObjectsSortMode.None = 0
        arr = ((void* (*)(Il2CppObject*, int, int, const MethodInfo*))MethodPtr(H.mFindByType))(
            H.pmbType, 1, 0, H.mFindByType);
    if ((!arr || !il2cpp_array_length(arr)) && H.mFindAll)
        arr = ((void* (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mFindAll))(H.pmbType, H.mFindAll);
    uint32_t n = arr ? il2cpp_array_length(arr) : 0;
    Il2CppObject* any = nullptr;
    int bestScore = -1;
    for (uint32_t i = 0; i < n; i++) {
        Il2CppObject* pmb = (Il2CppObject*)ArrayAt(arr, i);
        if (!Alive(pmb)) continue;
        char name[96];
        ObjName(pmb, name, sizeof(name));
        float sy = TotalScaleY(pmb);
        LOG("mirror body %u/%u: '%s', total scale %.3f", i + 1, n, name, sy);
        // prefer one with hands (gloves, fingers), then one that's already normal size
        Il2CppObject* go = CallObj0(H.mCompGameObject, pmb);
        void* hands = (Alive(go) && H.handAnimType) ? GetComponentsDeep(go, H.handAnimType) : nullptr;
        int score = (hands && il2cpp_array_length(hands) > 0 ? 2 : 0) + (sy > 0.5f && sy < 2.0f ? 1 : 0);
        if (!any || score > bestScore) {
            any = pmb;
            bestScore = score;
        }
    }
    g_mirrorScore = bestScore;
    return any;
}

static int GetLayer(Il2CppObject* go) {
    return ((int (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mGetLayer))(go, H.mGetLayer);
}

// Mirror bodies live on a layer only the reflection camera draws, and their hand animators copy the local player's fingers mirrored
static void FixupHotdogCopy(Il2CppObject* go) {
    if (H.mCameraMain && H.mCullingMask && H.mGetLayer && H.mSetLayer && H.transformType) {
        Il2CppObject* cam = ((Il2CppObject * (*)(const MethodInfo*))MethodPtr(H.mCameraMain))(H.mCameraMain);
        if (Alive(cam)) {
            int mask = ((int (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mCullingMask))(cam, H.mCullingMask);
            int target = 0;
            if (!(mask & 1))
                for (int b = 0; b < 32; b++)
                    if (mask & (1 << b)) { target = b; break; }
            int moved = 0, total = 0;
            uint32_t hiddenLayers = 0;
            if (void* arr = GetComponentsDeep(go, H.transformType)) {
                uint32_t n = il2cpp_array_length(arr);
                for (uint32_t i = 0; i < n; i++) {
                    Il2CppObject* g = CallObj0(H.mCompGameObject, (Il2CppObject*)ArrayAt(arr, i));
                    if (!Alive(g)) continue;
                    total++;
                    int layer = GetLayer(g);
                    if (layer >= 0 && layer < 32 && !(mask & (1 << layer))) {
                        hiddenLayers |= 1u << layer;
                        ((void (*)(Il2CppObject*, int, const MethodInfo*))MethodPtr(H.mSetLayer))(g, target, H.mSetLayer);
                        moved++;
                    }
                }
            }
            LOG("camera culling mask 0x%08x; moved %d of %d objects from hidden layers 0x%08x to layer %d",
                (unsigned)mask, moved, total, hiddenLayers, target);
        } else {
            LOG("no main camera found; can't check layers");
        }
    }
    if (H.handAnimType) {
        if (void* arr = GetComponentsDeep(go, H.handAnimType)) {
            uint32_t n = il2cpp_array_length(arr);
            for (uint32_t i = 0; i < n; i++) {
                Il2CppObject* ha = (Il2CppObject*)ArrayAt(arr, i);
                if (!ha) continue;
                if (H.offMimicPlayer) *((bool*)ha + H.offMimicPlayer) = false;
                if (H.offMimicMirrored) *((bool*)ha + H.offMimicMirrored) = false;
                if (H.mBehaviourEnabled)
                    ((void (*)(Il2CppObject*, bool, const MethodInfo*))MethodPtr(H.mBehaviourEnabled))(
                        ha, false, H.mBehaviourEnabled);
            }
            LOG("hand animators on the copy: %u (stopped copying your fingers)", n);
        }
    }
    if (H.gloveSwitcherType && H.offSwitcherMirrored) {
        if (void* arr = GetComponentsDeep(go, H.gloveSwitcherType)) {
            uint32_t n = il2cpp_array_length(arr);
            for (uint32_t i = 0; i < n; i++)
                if (Il2CppObject* gs = (Il2CppObject*)ArrayAt(arr, i)) {
                    *((bool*)gs + H.offSwitcherMirrored) = false;
                    if (H.offSwitcherMatch) *((bool*)gs + H.offSwitcherMatch) = false;  // don't wear your gloves
                }
            LOG("glove switchers on the copy: %u (un-mirrored)", n);
        }
    }
}

// One-time log of the copy's object tree: name, active, layer, components
static void DumpTree(Il2CppObject* go) {
    if (!H.transformType || !H.componentType || !H.mGetParent) return;
    void* arr = GetComponentsDeep(go, H.transformType);
    if (!arr) return;
    uint32_t n = il2cpp_array_length(arr);
    Il2CppObject* rootT = CallObj0(U.mGoGetTransform, go);
    LOG("[tree] %u objects in the hot dog copy:", n);
    for (uint32_t i = 0; i < n && i < 160; i++) {
        Il2CppObject* t = (Il2CppObject*)ArrayAt(arr, i);
        Il2CppObject* g = CallObj0(H.mCompGameObject, t);
        if (!Alive(g)) continue;
        int depth = 0;
        for (Il2CppObject* p = t; Alive(p) && p != rootT && depth < 20; depth++) p = CallObj0(H.mGetParent, p);
        char name[80];
        ObjName(g, name, sizeof(name));
        bool active = H.mActiveSelf ? ((bool (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mActiveSelf))(
                                          g, H.mActiveSelf)
                                    : true;
        char comps[300] = "";
        size_t len = 0;
        void* carr = ((void* (*)(Il2CppObject*, Il2CppObject*, bool, bool, bool, bool, void*, const MethodInfo*))
                          MethodPtr(H.mGetComponentsInternal))(g, H.componentType, true, false, true, false,
                                                               nullptr, H.mGetComponentsInternal);
        uint32_t cn = carr ? il2cpp_array_length(carr) : 0;
        for (uint32_t k = 0; k < cn && len + 40 < sizeof(comps); k++) {
            Il2CppObject* c = (Il2CppObject*)ArrayAt(carr, k);
            if (!c) continue;
            const char* cname = il2cpp_class_get_name(il2cpp_object_get_class(c));
            if (!strcmp(cname, "Transform")) continue;
            len += snprintf(comps + len, sizeof(comps) - len, "%s%s", len ? "," : "", cname);
        }
        LOG("[tree] %*s%s%s layer=%d %s", depth * 2, "", name, active ? "" : " (off)", H.mGetLayer ? GetLayer(g) : -1,
            comps);
    }
}

// Gloves: keep the one each hand animator is wearing, switch off extra copies, and remember its finger bones
static void RefreshGhostGloves(Il2CppObject* go) {
    // Gloves: keep the one each hand animator is wearing, switch off extra copies
    if (!G.tried) ResolveGloves();
    if (H.handAnimType && H.mCompTransform && H.mChildCount && H.mGetChild) {
        if (void* arr = GetComponentsDeep(go, H.handAnimType)) {
            uint32_t n = il2cpp_array_length(arr);
            for (uint32_t i = 0; i < n; i++) {
                Il2CppObject* ha = (Il2CppObject*)ArrayAt(arr, i);
                if (!Alive(ha)) continue;
                int which = H.offHand ? *(int*)((char*)ha + H.offHand) : (int)i;
                if (which < 0 || which > 1) which = (int)i & 1;
                Il2CppObject* gloves = G.mWearingGloves ? CallObj0(G.mWearingGloves, ha) : nullptr;
                Il2CppObject* keep = nullptr;
                if (Alive(gloves) && G.mGetRoot)
                    keep = ((Il2CppObject * (*)(Il2CppObject*, int, const MethodInfo*))MethodPtr(G.mGetRoot))(
                        gloves, which, G.mGetRoot);
                if (Alive(keep)) keep = CallObj0(U.mGoGetTransform, keep);  // GetRoot gives its GameObject
                Il2CppObject* handT = CallObj0(H.mCompTransform, ha);
                int cc = ((int (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mChildCount))(handT, H.mChildCount);
                Il2CppObject* lastGlove = nullptr;
                int gloveKids = 0, hidden = 0;
                for (int c = 0; c < cc; c++) {
                    Il2CppObject* ch = ((Il2CppObject * (*)(Il2CppObject*, int, const MethodInfo*))MethodPtr(H.mGetChild))(
                        handT, c, H.mGetChild);
                    char nm[64];
                    ObjName(ch, nm, sizeof(nm));
                    if (strncmp(nm, "OXR", 3)) continue;
                    gloveKids++;
                    lastGlove = ch;
                }
                bool keepIsChild = false;
                for (int c = 0; c < cc && Alive(keep); c++)
                    keepIsChild |= ((Il2CppObject * (*)(Il2CppObject*, int, const MethodInfo*))MethodPtr(H.mGetChild))(
                                       handT, c, H.mGetChild) == keep;
                bool usedBound = keepIsChild;
                if (!keepIsChild) keep = lastGlove;  // bound glove isn't a direct child: keep the newest
                for (int c = 0; c < cc; c++) {
                    Il2CppObject* ch = ((Il2CppObject * (*)(Il2CppObject*, int, const MethodInfo*))MethodPtr(H.mGetChild))(
                        handT, c, H.mGetChild);
                    char nm[64];
                    ObjName(ch, nm, sizeof(nm));
                    if (strncmp(nm, "OXR", 3) || ch == keep) continue;
                    SetActive(CallObj0(H.mCompGameObject, ch), false);
                    hidden++;
                }
                if (Alive(keep)) SetActive(CallObj0(H.mCompGameObject, keep), true);
                LOG("%s hand: %d glove models, switched off %d extra (%s)", which ? "right" : "left", gloveKids, hidden,
                    usedBound ? "kept the bound glove" : "kept the newest");
                if (Alive(gloves)) {
                    void* bones = GloveBones(gloves, which);
                    if (bones) {
                        if (g_dog.bonesHandle[which]) il2cpp_gchandle_free(g_dog.bonesHandle[which]);
                        g_dog.bones[which] = bones;
                        g_dog.bonesHandle[which] = il2cpp_gchandle_new((Il2CppObject*)bones, false);
                        g_dog.boneCount[which] = il2cpp_array_length(bones);
                    }
                }
            }
        }
    }
}

static void PostActivateHotdog(Il2CppObject* go) {
    // Renderers: the occlusion system may have left forceRenderingOff set on the original
    if (H.mForceOff) {
        if (void* arr = GetComponentsDeep(go, U.rendererType)) {
            uint32_t n = il2cpp_array_length(arr);
            int forced = 0, disabled = 0;
            for (uint32_t i = 0; i < n; i++) {
                Il2CppObject* r = (Il2CppObject*)ArrayAt(arr, i);
                if (!Alive(r)) continue;
                bool off = H.mGetForceOff &&
                    ((bool (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mGetForceOff))(r, H.mGetForceOff);
                bool en = !H.mRendEnabled ||
                    ((bool (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mRendEnabled))(r, H.mRendEnabled);
                char nm[64];
                ObjName(r, nm, sizeof(nm));
                LOG("renderer '%s' (%s): enabled=%d forceRenderingOff=%d", nm,
                    il2cpp_class_get_name(il2cpp_object_get_class(r)), (int)en, (int)off);
                forced += off;
                disabled += !en;
                ((void (*)(Il2CppObject*, bool, const MethodInfo*))MethodPtr(H.mForceOff))(r, false, H.mForceOff);
                // The body itself is a plain MeshRenderer; make sure it's on
                if (!en && H.mSetRendEnabled && !strcmp(il2cpp_class_get_name(il2cpp_object_get_class(r)), "MeshRenderer"))
                    ((void (*)(Il2CppObject*, bool, const MethodInfo*))MethodPtr(H.mSetRendEnabled))(r, true, H.mSetRendEnabled);
                if (g_dog.rendererCount < 24) {
                    g_dogKeeps.push_back(il2cpp_gchandle_new(r, false));
                    g_dog.renderers[g_dog.rendererCount++] = r;
                }
            }
            LOG("renderers on the copy: %u (%d had forceRenderingOff, %d disabled); all forced on", n, forced, disabled);
        }
    }
    RefreshGhostGloves(go);
    LOG("finger bones on the ghost: left %u, right %u", g_dog.boneCount[0], g_dog.boneCount[1]);
}

// The hot dog's gloves and clothes are game content loaded on demand
struct ContentApi {
    bool tried = false;
    Il2CppObject* sfrType = nullptr;
    FieldInfo* fHandle = nullptr;           // SpawnedFromReference.<Handle>k__BackingField
    const MethodInfo* getHandle = nullptr;  // InternalReference.GetHandle(member, file, line)
} CH;

static void ResolveContentApi() {
    CH.tried = true;
    Il2CppClass* SFR = FindClass("Footlong", "SpawnedFromReference");
    Il2CppClass* Ref = FindClass("Footlong.Content", "InternalReference");
    if (SFR) {
        CH.sfrType = il2cpp_type_get_object(il2cpp_class_get_type(SFR));
        if (CH.sfrType) il2cpp_gchandle_new(CH.sfrType, false);
        CH.fHandle = il2cpp_class_get_field_from_name(SFR, "<Handle>k__BackingField");
    }
    if (Ref) CH.getHandle = FindMethod(Ref, "GetHandle", 3);
}

// What a handle refers to: its get_Reference, or its _reference field
static Il2CppObject* HandleReference(Il2CppObject* h) {
    Il2CppClass* hk = il2cpp_object_get_class(h);
    for (Il2CppClass* k = hk; k; k = il2cpp_class_get_parent(k)) {
        void* it = nullptr;
        while (const MethodInfo* m = il2cpp_class_get_methods(k, &it))
            if (!strcmp(il2cpp_method_get_name(m), "get_Reference") && il2cpp_method_get_param_count(m) == 0) {
                Il2CppObject* exc = nullptr;
                Il2CppObject* r = il2cpp_runtime_invoke(m, h, nullptr, &exc);
                return exc ? nullptr : r;
            }
    }
    FieldInfo* f = hk ? il2cpp_class_get_field_from_name(hk, "_reference") : nullptr;
    return f ? *(Il2CppObject**)((char*)h + il2cpp_field_get_offset(f)) : nullptr;
}

static int OwnContentHandles(Il2CppObject* copyGo, Il2CppObject* srcGo) {
    if (!CH.tried) ResolveContentApi();
    if (!CH.sfrType || !CH.fHandle || !CH.getHandle) {
        LOG("hot dog: can't keep its gloves and clothes loaded (content system not found)");
        return 0;
    }
    size_t off = il2cpp_field_get_offset(CH.fHandle);
    void* ca = GetComponentsDeep(copyGo, CH.sfrType);
    void* sa = Alive(srcGo) ? GetComponentsDeep(srcGo, CH.sfrType) : nullptr;
    uint32_t n = ca ? il2cpp_array_length(ca) : 0, ns = sa ? il2cpp_array_length(sa) : 0;
    int owned = 0, already = 0, noSource = 0, noRef = 0, failed = 0;
    for (uint32_t i = 0; i < n; i++) {
        Il2CppObject* c = (Il2CppObject*)ArrayAt(ca, i);
        if (!Alive(c)) continue;
        if (*(Il2CppObject**)((char*)c + off)) {
            already++;
            continue;
        }
        // the original's matching part: the same place in the hierarchy (a copy keeps the order)
        char cn[96] = "", sn[96] = "";
        ObjName(CallObj0(H.mCompGameObject, c), cn, sizeof(cn));
        Il2CppObject* s = i < ns ? (Il2CppObject*)ArrayAt(sa, i) : nullptr;
        if (s) ObjName(CallObj0(H.mCompGameObject, s), sn, sizeof(sn));
        if (!s || strcmp(cn, sn)) {  // not in the same order: by name
            s = nullptr;
            for (uint32_t j = 0; j < ns && !s; j++) {
                Il2CppObject* x = (Il2CppObject*)ArrayAt(sa, j);
                ObjName(CallObj0(H.mCompGameObject, x), sn, sizeof(sn));
                if (!strcmp(cn, sn)) s = x;
            }
        }
        Il2CppObject* h = s ? *(Il2CppObject**)((char*)s + off) : nullptr;
        if (!h) {
            noSource++;
            continue;
        }
        Il2CppObject* ref = HandleReference(h);
        if (!ref) {
            noRef++;
            continue;
        }
        int line = 2;
        void* args[3] = {il2cpp_string_new("H3Coop"), il2cpp_string_new("hotdog"), &line};
        Il2CppObject* exc = nullptr;
        Il2CppObject* mine = il2cpp_runtime_invoke(CH.getHandle, ref, args, &exc);
        if (exc || !mine) {
            failed++;
            continue;
        }
        il2cpp_field_set_value(c, CH.fHandle, mine);
        owned++;
    }
    LOG("hot dog: %d of its %u content parts (gloves, clothes) now kept loaded by the copy itself"
        " (%d had their own already, %d without the original's, %d without a reference, %d failed)",
        owned, n, already, noSource, noRef, failed);
    return owned + already;
}

static void UndressCopy(Il2CppObject* copyGo, Il2CppObject* srcGo, Il2CppObject* srcPmb);  // avatar.inc
static void FindDogJoints();  // ghostbody.inc
static void DogShapes();
static bool BuildHotdog() {
    Il2CppObject* src = FindMirrorBody();
    if (!src) {
        LOG("no mirror body in this scene yet; cyan ghost for now (visit a mirror once to unlock the hot dog)");
        return false;
    }
    Il2CppObject* srcGo = CallObj0(H.mCompGameObject, src);
    // Copy it while it's switched off, so the copy's scripts don't start up (and bind to you) before we've changed their settings
    bool srcWasActive = H.mActiveSelf &&
        ((bool (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mActiveSelf))(srcGo, H.mActiveSelf);
    if (srcWasActive) SetActive(srcGo, false);
    Il2CppObject* go = ((Il2CppObject * (*)(Il2CppObject*, const MethodInfo*))
                            MethodPtr(H.mInstantiate))(srcGo, H.mInstantiate);
    if (srcWasActive) SetActive(srcGo, true);
    LOG("copied the mirror body (%s when copied)", srcWasActive ? "it was active" : "it was inactive");
    if (Alive(go)) UndressCopy(go, srcGo, src);
    if (Alive(go)) OwnContentHandles(go, srcGo);
    if (!Alive(go)) {
        LOG("could not copy the mirror body");
        return false;
    }
    // Read what we need from the clone's PlayerMirrorBody, then delete that script
    Il2CppObject* pmb = GetComponent(go, H.pmbType);
    if (!Alive(pmb)) {
        LOG("copied mirror body has no PlayerMirrorBody");
        ((void (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mDestroyImmediate))(go, H.mDestroyImmediate);
        return false;
    }
    Il2CppObject* skel = *(Il2CppObject**)((char*)pmb + H.offSkeleton);
    Il2CppObject* left = *(Il2CppObject**)((char*)pmb + H.offLeft);
    Il2CppObject* right = *(Il2CppObject**)((char*)pmb + H.offRight);
    Vec3 headRef = H.offHeadRef ? *(Vec3*)((char*)pmb + H.offHeadRef) : Vec3{0, 0, 0};
    int bending = H.offBending ? *(int*)((char*)pmb + H.offBending) : -1;
    // The copy keeps whatever pose the mirror last gave it (often lying down, and offset by where you stood)
    bool straightKnown = false;
    Vec3 firstBone = {0, 0, 0}, halfUp = {0, 0, 0};
    if (H.offFirstBone && H.offHalfUp) {
        firstBone = *(Vec3*)((char*)pmb + H.offFirstBone);
        halfUp = *(Vec3*)((char*)pmb + H.offHalfUp);
        float hl = sqrtf(halfUp.x * halfUp.x + halfUp.y * halfUp.y + halfUp.z * halfUp.z);
        straightKnown = hl > 1e-4f && hl < 5.f && fabsf(firstBone.y) < 10.f;
    }
    Il2CppObject* head = Alive(skel) ? CallObj0(H.mBone[3], skel) : nullptr;
    H.bone0 = (Alive(skel) && H.mBone[0]) ? CallObj0(H.mBone[0], skel) : nullptr;
    ((void (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mDestroyImmediate))(pmb, H.mDestroyImmediate);
    if (!Alive(head) || !Alive(left) || !Alive(right)) {
        LOG("mirror body is missing its head or hands");
        ((void (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mDestroyImmediate))(go, H.mDestroyImmediate);
        return false;
    }

    // Visual only: no collisions, and no physics at all
    auto destroyAll = [&](Il2CppObject* type) -> int {
        if (!type) return 0;
        void* arr = GetComponentsDeep(go, type);
        int n = arr ? (int)il2cpp_array_length(arr) : 0;
        for (int i = 0; i < n; i++)
            if (Il2CppObject* c = (Il2CppObject*)ArrayAt(arr, i))
                ((void (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mDestroyImmediate))(c, H.mDestroyImmediate);
        return n;
    };
    // Find the head bone's rigidbody: physics mode steers only that one
    Il2CppObject* headRb = nullptr;
    if (Alive(head)) headRb = GetComponent(CallObj0(H.mCompGameObject, head), H.rbType);
    bool physics = g_cfg.physics == 2 && Alive(headRb) && H.mRbMovePos && H.mRbMoveRot && H.mRbKinematic && H.mRbGetPos &&
                   H.mRbGetRot && H.mRbGetLin && H.mRbGetAng && H.mRbLinVel && H.mRbAngVel;
    int joints = 0, rbs = 0, cols = 0;
    Il2CppObject* rbList[8] = {};
    int rbListN = 0;
    if (physics) {
        if (void* arr = GetComponentsDeep(go, H.rbType)) {
            rbs = (int)il2cpp_array_length(arr);
            for (int i = 0; i < rbs; i++) {
                Il2CppObject* rb = (Il2CppObject*)ArrayAt(arr, i);
                if (!Alive(rb)) continue;
                bool isHead = rb == headRb;
                // Head: moved by us (kinematic)
                ((void (*)(Il2CppObject*, bool, const MethodInfo*))MethodPtr(H.mRbKinematic))(rb, isHead, H.mRbKinematic);
                if (H.mRbInterp)  // RigidbodyInterpolation.Interpolate: smooth at headset frame rate
                    ((void (*)(Il2CppObject*, int, const MethodInfo*))MethodPtr(H.mRbInterp))(rb, 1, H.mRbInterp);
                if (H.mRbDetect)
                    ((void (*)(Il2CppObject*, bool, const MethodInfo*))MethodPtr(H.mRbDetect))(rb, g_cfg.collide, H.mRbDetect);
                if (rbListN < 8) rbList[rbListN++] = rb;
            }
        }
        if (void* arr = GetComponentsDeep(go, H.jointType ? H.jointType : H.rbType)) joints = H.jointType ? (int)il2cpp_array_length(arr) : 0;
        static bool weighed = false;  // once: what the mirror's own body is made of, to tune ours by
        if (!weighed && H.Rigidbody) {
            weighed = true;
            const MethodInfo *m[3] = {FindMethod(H.Rigidbody, "get_mass", 0), FindMethod(H.Rigidbody, "get_linearDamping", 0), FindMethod(H.Rigidbody, "get_angularDamping", 0)};
            for (int i = 0; i < rbListN; i++) {
                float f[3] = {-1, -1, -1};
                for (int k = 0; k < 3; k++)
                    if (m[k] && MethodPtr(m[k])) f[k] = ((float (*)(Il2CppObject*, const MethodInfo*))MethodPtr(m[k]))(rbList[i], m[k]);
                LOG("hot dog bone %d: weighs %.2f, drag %.2f, turning drag %.2f", i, f[0], f[1], f[2]);
            }
        }
        if (!g_cfg.collide)
            if (void* arr = GetComponentsDeep(go, U.colliderType)) {
                cols = (int)il2cpp_array_length(arr);
                for (int i = 0; i < cols; i++)
                    ((void (*)(Il2CppObject*, bool, const MethodInfo*))MethodPtr(U.mColliderEnabled))(
                        (Il2CppObject*)ArrayAt(arr, i), false, U.mColliderEnabled);
            }
        LOG("physics hot dog: %d rigidbodies on %d joints, head steered, collisions %s (mirror body bending mode %d)",
            rbs, joints, g_cfg.collide ? "on" : "off", bending);
    } else {
        if (g_cfg.physics == 2) LOG("joint physics unavailable (no head rigidbody, or a physics call is missing); using the swinging body");
        joints = destroyAll(H.jointType);  // joints first: they depend on the rigidbodies
        rbs = destroyAll(H.rbType);
        if (void* arr = GetComponentsDeep(go, U.colliderType)) {
            cols = (int)il2cpp_array_length(arr);
            for (int i = 0; i < cols; i++)
                ((void (*)(Il2CppObject*, bool, const MethodInfo*))MethodPtr(U.mColliderEnabled))(
                    (Il2CppObject*)ArrayAt(arr, i), false, U.mColliderEnabled);
        }
        LOG("removed %d joints and %d rigidbodies, disabled %d colliders", joints, rbs, cols);
    }

    Il2CppObject* root = CallObj0(U.mGoGetTransform, go);
    auto setScale = [&](Vec3 v) {
        ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(U.mSetLocalScale))(root, v, U.mSetLocalScale);
    };
    // The copy is a root object, so it loses any scale its parents gave the original
    Il2CppObject* srcRoot = CallObj0(U.mGoGetTransform, srcGo);
    const MethodInfo* scaleM = H.mGetLossyScale ? H.mGetLossyScale : H.mGetLocalScale;
    Vec3 sc = {1, 1, 1};
    if (scaleM && Alive(srcRoot))
        sc = ((Vec3(*)(Il2CppObject*, const MethodInfo*))MethodPtr(scaleM))(srcRoot, scaleM);
    Vec3 scale = {fabsf(sc.x), fabsf(sc.y), fabsf(sc.z)};
    if (scale.x < 1e-6f || scale.y < 1e-6f || scale.z < 1e-6f) scale = {1, 1, 1};
    setScale(scale);
    // Measure the default pose with the root at the origin, facing +Z
    SetPosRot(root, {0, 0, 0}, {0, 0, 0, 1});
    bool chainOk = false;
    float chainHalf = 0.2f, chainFirst = 0.3f;
    if (Alive(skel) && H.mSetLocalPos && H.mSetLocalRot) {
        Vec3 p = {0, straightKnown ? firstBone.y : 0.f, 0};
        Vec3 step = straightKnown ? Vec3{2 * halfUp.x, 2 * halfUp.y, 2 * halfUp.z} : Vec3{0, 0, 0};
        if (!straightKnown && H.mGetLocalPos) {
            // fallback: keep the bones' spacing, but line them up straight above each other
            Vec3 b[4] = {};
            int nb = 0;
            for (int i = 0; i < 4; i++) {
                Il2CppObject* t = H.mBone[i] ? CallObj0(H.mBone[i], skel) : nullptr;
                if (!Alive(t)) break;
                b[nb++] = ((Vec3(*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mGetLocalPos))(t, H.mGetLocalPos);
            }
            float len = 0;
            for (int i = 1; i < nb; i++) {
                float dx = b[i].x - b[i - 1].x, dy = b[i].y - b[i - 1].y, dz = b[i].z - b[i - 1].z;
                len += sqrtf(dx * dx + dy * dy + dz * dz);
            }
            step = {0, nb > 1 ? len / (nb - 1) : 0.4f, 0};
            p = {0, step.y * 0.5f, 0};
        }
        for (int i = 0; i < 4; i++) {
            Il2CppObject* t = H.mBone[i] ? CallObj0(H.mBone[i], skel) : nullptr;
            if (!Alive(t)) continue;
            ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(H.mSetLocalPos))(t, p, H.mSetLocalPos);
            ((void (*)(Il2CppObject*, Quat, const MethodInfo*))MethodPtr(H.mSetLocalRot))(t, {0, 0, 0, 1}, H.mSetLocalRot);
            p = {p.x + step.x, p.y + step.y, p.z + step.z};
        }
        float stepLen = sqrtf(step.x * step.x + step.y * step.y + step.z * step.z);
        chainHalf = stepLen * 0.5f;
        chainFirst = straightKnown ? firstBone.y : step.y * 0.5f;
        chainOk = stepLen > 0.01f;
        for (int i = 0; i < 4; i++) chainOk = chainOk && H.mBone[i] && Alive(CallObj0(H.mBone[i], skel));
        LOG("hot dog straightened (%s): first bone at %.2f m, bones %.2f m apart", straightKnown ? "mirror pose" : "estimated",
            straightKnown ? firstBone.y : step.y * 0.5f, sqrtf(step.x * step.x + step.y * step.y + step.z * step.z));
    }
    Vec3 hp = GetPos(head);
    // Safety net: a hot dog's head belongs at human height
    if (hp.y < 0.8f || hp.y > 2.5f) {
        float k = (fabsf(hp.y) > 1e-4f) ? 1.55f / fabsf(hp.y) : 1.0f;
        LOG("hot dog head measured at %.2f m with scale %.3f; rescaling by %.4f", hp.y, scale.y, k);
        scale = {scale.x * k, scale.y * k, scale.z * k};
        setScale(scale);
        hp = GetPos(head);
    }
    Quat hr = GetRot(head);
    Il2CppObject* boneT[4] = {};
    Vec3 boneLP[4] = {};
    Quat boneLR[4] = {};
    if (Alive(skel) && H.mGetLocalPos && H.mGetLocalRot)
        for (int i = 0; i < 4; i++) {
            if (!H.mBone[i]) continue;
            boneT[i] = CallObj0(H.mBone[i], skel);
            if (!Alive(boneT[i])) continue;
            boneLP[i] = ((Vec3(*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mGetLocalPos))(boneT[i], H.mGetLocalPos);
            boneLR[i] = ((Quat(*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mGetLocalRot))(boneT[i], H.mGetLocalRot);
        }
    LOG("hot dog scale %.4f, %.4f, %.4f (original's total scale %.4f, %.4f, %.4f)", scale.x, scale.y, scale.z,
        sc.x, sc.y, sc.z);
    FixupHotdogCopy(go);
    if (U.mDontDestroyOnLoad)
        ((void (*)(Il2CppObject*, const MethodInfo*))MethodPtr(U.mDontDestroyOnLoad))(go, U.mDontDestroyOnLoad);
    SetActive(go, true);
    DumpTree(go);

    DestroyHotdog();  // normally there's none left
    g_dog.go = go;
    g_dog.handle = il2cpp_gchandle_new(go, false);
    g_dog.root = root;
    g_dog.head = head;
    g_dog.left = left;
    g_dog.right = right;
    g_dog.headInRoot = hp;
    g_dog.headCorr = hr;
    g_dog.headRef = headRef;
    g_dog.visible = true;
    g_dog.physics = physics;
    g_dog.sway = !physics && g_cfg.physics == 1;
    g_dog.chain = chainOk;
    g_dog.halfUp = chainHalf;
    g_dog.firstY = chainFirst;
    g_dog.scale = scale.y;
    g_dog.swayOff = {0, 0};
    g_dog.swayVel = {0, 0};
    g_dog.swayInit = false;
    LOG("hot dog body: %s (your mirror's own bending mode: %d; 0 upright, 1 crouch curves, 2 physics); %.2f m behind the head",
        physics ? "joint physics" : g_dog.sway ? "swinging" : "stiff", bending, g_cfg.bodyBack);
    g_dog.needsPlace = true;
    g_dog.rbHead = headRb;
    g_dog.rbCount = rbListN;
    for (int i = 0; i < rbListN; i++) g_dog.rbs[i] = rbList[i];
    for (int i = 0; i < 4; i++) {
        g_dog.skelBones[i] = boneT[i];
        g_dog.boneLP[i] = boneLP[i];
        g_dog.boneLR[i] = boneLR[i];
        if (physics && i < 3 && Alive(boneT[i])) g_dog.boneRb[i] = GetComponent(CallObj0(H.mCompGameObject, boneT[i]), H.rbType);
    }
    FindDogJoints();
    DogShapes();
    KeepDogParts();
    PostActivateHotdog(go);
    LOG("hot dog ghost built: head at %.2f m; %d of its parts are held on to", hp.y, (int)g_dogKeeps.size());
    // Diagnostics: which scripts/components the copy carries
    if (H.componentType) {
        if (void* arr = GetComponentsDeep(go, H.componentType)) {
            char list[700] = "";
            size_t len = 0;
            const char* seen[48];
            int nseen = 0;
            uint32_t n = il2cpp_array_length(arr);
            for (uint32_t i = 0; i < n && len + 40 < sizeof(list); i++) {
                Il2CppObject* c = (Il2CppObject*)ArrayAt(arr, i);
                if (!c) continue;
                const char* cn = il2cpp_class_get_name(il2cpp_object_get_class(c));
                bool dup = false;
                for (int k = 0; k < nseen; k++) dup |= !strcmp(seen[k], cn);
                if (dup || nseen >= 48) continue;
                seen[nseen++] = cn;
                len += snprintf(list + len, sizeof(list) - len, "%s%s", len ? ", " : "", cn);
            }
            LOG("hot dog copy has %u components: %s", n, list);
        }
    }
    return true;
}

// The body's bones straight below each other, as the mirror's stand by default
static void StraightenHotdog() {
    if (!H.mSetLocalPos || !H.mSetLocalRot) return;
    for (int i = 0; i < 4; i++) {
        if (!Alive(g_dog.skelBones[i])) continue;
        ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(H.mSetLocalPos))(g_dog.skelBones[i], g_dog.boneLP[i], H.mSetLocalPos);
        ((void (*)(Il2CppObject*, Quat, const MethodInfo*))MethodPtr(H.mSetLocalRot))(g_dog.skelBones[i], g_dog.boneLR[i], H.mSetLocalRot);
    }
}
// Moving a Transform doesn't move a body the physics smooths at once, if at all
static Pose ReadPose(Il2CppObject* tr);
static void PlaceDogBodies() {
    if (!H.mRbSetPos || !H.mRbSetRot || !H.mCompTransform || TEST_SWITCH("BODYPLACE_OFF")) return;
    Il2CppObject* rbs[4] = {g_dog.rbHead, g_dog.boneRb[2], g_dog.boneRb[1], g_dog.boneRb[0]};
    int placed = 0;
    for (Il2CppObject* rb : rbs) {
        Il2CppObject* tr = Alive(rb) ? CallObj0(H.mCompTransform, rb) : nullptr;
        if (!Alive(tr)) continue;
        Pose p = ReadPose(tr);
        ((void (*)(Il2CppObject*, Quat, const MethodInfo*))MethodPtr(H.mRbSetRot))(rb, {p.qx, p.qy, p.qz, p.qw}, H.mRbSetRot);
        ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(H.mRbSetPos))(rb, {p.px, p.py, p.pz}, H.mRbSetPos);
        placed++;
    }
    static bool told = false;
    if (!told) LOG("your friend's body: the physics of its %d parts is placed along with it (54)", placed);
    told = true;
}

static void ShowHotdog(bool on) {
    if (on == g_dog.visible || !Alive(g_dog.go)) return;
    // the joints take how the bones stand as they're switched on for straight: never the way they hung when it was hidden
    if (on && g_dog.physics && !TEST_SWITCH("BODYPLACE_OFF")) StraightenHotdog();
    if (!on) FleshGone();
    SetActive(g_dog.go, on);
    g_dog.visible = on;
    if (on) g_dog.needsPlace = true;  // reappearing: teleport, don't swing in from afar
}

static float FromQ16(int16_t v) { return v / 32767.f; }

static Pose Lerp(const Pose& a, const Pose& b, float t);
#include "ghosttrack.inc"
#include "ghostbody.inc"

//  headgive.inc
static PerFriend<HeadGive> g_headGive;
static void HeadGiven(Vec3& headPt, Quat& rot) {
    const HeadGive& g = g_headGive[g_who];
    if (VDot(g.off, g.off) < 1e-10f) return;
    headPt = VAdd(headPt, g.off);
    rot = QMul(HeadGiveTurn(g), rot);
}
static void HeadKick(Vec3 way, float speed) {  // their drawn head, in your game: they themselves notice nothing of it
    static const bool off = TEST_SWITCH("HEADGIVE_OFF");
    if (!off) HeadGiveKick(g_headGive[g_who], way, speed);
}
// Where the ghost's head bone belongs for a head of the friend's, and which way it faces
static void DogHead(const Pose& h, Vec3& headPt, Vec3& fwd, Quat& rootRot, Quat& headBoneRot) {
    Quat headRot = {h.qx, h.qy, h.qz, h.qw};
    rootRot = YawQuat(QYaw(headRot));
    headPt = {h.px, h.py, h.pz};
    // as the mirror: all of the head's turning, once there's no room to stand
    float low = 0;
    if (MirrorBody() && g_dogFloor == g_dogFloor) {
        low = (0.92f - (h.py - g_dogFloor) / ((g_dog.firstY + 6.f * g_dog.halfUp) * g_dog.scale)) / 0.1f;
        low = low < 0 ? 0 : low > 1 ? 1 : low;
    }
    Vec3 ref = QRot(headRot, g_dog.headRef);
    headPt = {headPt.x + ref.x, headPt.y + ref.y, headPt.z + ref.z};
    // a little behind the real head (along where they face, level), so what's in their hands isn't hidden in the body
    fwd = QRot(rootRot, {0, 0, 1});
    headPt = {headPt.x - fwd.x * g_cfg.bodyBack, headPt.y - g_cfg.bodyDown, headPt.z - fwd.z * g_cfg.bodyBack};
    // Full turning, partial tilt
    Quat tilted = rootRot;
    {
        float t = g_cfg.headTilt + (1.f - g_cfg.headTilt) * low;
        float d = rootRot.x * headRot.x + rootRot.y * headRot.y + rootRot.z * headRot.z + rootRot.w * headRot.w;
        float sg = d < 0 ? -1.f : 1.f;
        Quat m = {rootRot.x + (sg * headRot.x - rootRot.x) * t, rootRot.y + (sg * headRot.y - rootRot.y) * t,
                  rootRot.z + (sg * headRot.z - rootRot.z) * t, rootRot.w + (sg * headRot.w - rootRot.w) * t};
        float ml = sqrtf(m.x * m.x + m.y * m.y + m.z * m.z + m.w * m.w);
        if (ml > 1e-4f) tilted = {m.x / ml, m.y / ml, m.z / ml, m.w / ml};
    }
    headBoneRot = QMul(tilted, g_dog.headCorr);
    HeadGiven(headPt, headBoneRot);
}

// Physics: the head bone goes there in the next step, the rest hangs from it
static void SteerDog(Vec3 headPt, Vec3 fwd, Quat headBoneRot, float dt) {
    headPt = EvenHead(headPt, dt, false);
    ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(H.mRbMovePos))(g_dog.rbHead, headPt, H.mRbMovePos);
    ((void (*)(Il2CppObject*, Quat, const MethodInfo*))MethodPtr(H.mRbMoveRot))(g_dog.rbHead, headBoneRot, H.mRbMoveRot);
    if (!g_cfg.collide && !HoldBodyUp(headPt, fwd, dt)) g_dog.needsPlace = true;
}

static void PressBones(double now);
static void GnawBones(double now);
static bool DogSteps();        // the head bone is steered step by step (DogStep, further down)
static void DogSeen(float dt);

// Places the hot dog so its head bone sits where the friend's head is, and poses the fingers
static PerFriend<bool> g_fingersEvenOf;
#define g_fingersEven g_fingersEvenOf[g_who]  // the fingers it gets are of the moment shown already
static void DriveHotdog(const Pose& h, const Pose& l, const Pose& r, const Fingers* fingers, float dt = 1.f) {
    Vec3 headPt, fwd;
    Quat rootRot, headBoneRot;
    DogHead(h, headPt, fwd, rootRot, headBoneRot);
    if (g_dog.physics && g_dog.still != g_dogGrinds) {
        // Into the grinder: the body stops flopping and goes down with the head, straight
        g_dog.still = g_dogGrinds;
        for (Il2CppObject* rb : g_dog.boneRb)
            if (Alive(rb)) ((void (*)(Il2CppObject*, bool, const MethodInfo*))MethodPtr(H.mRbKinematic))(rb, g_dog.still, H.mRbKinematic);
        g_dog.needsPlace = true;
    }
    bool teleport = !g_dog.physics || g_dog.needsPlace || g_dog.still;
    if (g_dog.physics && !teleport && H.mRbGetPos) {
        Vec3 cur = ((Vec3(*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mRbGetPos))(g_dog.rbHead, H.mRbGetPos);
        float dx = cur.x - headPt.x, dy = cur.y - headPt.y, dz = cur.z - headPt.z;
        // more than 0.75 m off: the friend teleported (the game's hops are 1 to 3 m; walking moves the head a few cm between two updates)
        teleport = dx * dx + dy * dy + dz * dz > 0.75f * 0.75f;
        static int hops = 0;
        if (teleport && LogMore(hops, 5)) LOG("your friend jumped %.1f m: their hot dog is placed there", sqrtf(dx * dx + dy * dy + dz * dz));
    }
    if (teleport) {
        // Physics lets the bones drift away from the root
        if (g_dog.physics) FleshGone(), StraightenHotdog();
        // Swinging body: a pendulum hanging from the head
        Quat bodyRot = rootRot;
        if (g_dog.sway && dt < 1.f) {
            float L = g_dog.headInRoot.y > 0.3f ? g_dog.headInRoot.y * 0.55f : 0.9f;  // pivot to body centre
            if (!g_dog.swayInit || g_dog.needsPlace) {
                g_dog.swayInit = true;
                g_dog.lastHead = headPt;
                g_dog.lastHeadVel = {0, 0, 0};
                g_dog.headAcc = {0, 0, 0};
                g_dog.swayOff = {0, 0};
                g_dog.swayVel = {0, 0};
            }
            float sdt = dt > 1e-4f ? dt : 1e-4f;
            // Positions arrive ~30 times a second
            Vec3 rawVel = {(headPt.x - g_dog.lastHead.x) / sdt, 0, (headPt.z - g_dog.lastHead.z) / sdt};
            float av = 1.f - expf(-sdt / 0.08f), aa = 1.f - expf(-sdt / 0.06f);
            Vec3 vel = {g_dog.lastHeadVel.x + (rawVel.x - g_dog.lastHeadVel.x) * av, 0,
                        g_dog.lastHeadVel.z + (rawVel.z - g_dog.lastHeadVel.z) * av};
            Vec3 rawAcc = {(vel.x - g_dog.lastHeadVel.x) / sdt, 0, (vel.z - g_dog.lastHeadVel.z) / sdt};
            g_dog.headAcc = {g_dog.headAcc.x + (rawAcc.x - g_dog.headAcc.x) * aa, 0,
                             g_dog.headAcc.z + (rawAcc.z - g_dog.headAcc.z) * aa};
            Vec3 acc = g_dog.headAcc;
            float jump2 = (headPt.x - g_dog.lastHead.x) * (headPt.x - g_dog.lastHead.x) +
                          (headPt.z - g_dog.lastHead.z) * (headPt.z - g_dog.lastHead.z);
            g_dog.lastHead = headPt;
            g_dog.lastHeadVel = vel;
            if (jump2 > 1.0f) {  // teleported: no swing
                acc = {0, 0, 0};
                g_dog.lastHeadVel = {0, 0, 0};
                g_dog.headAcc = {0, 0, 0};
                g_dog.swayOff = {0, 0};
                g_dog.swayVel = {0, 0};
            }
            const float k = 9.81f / L, c = 2.f * 0.45f * sqrtf(k);  // pendulum stiffness, damping
            float amax = 12.f;
            acc.x = acc.x > amax ? amax : acc.x < -amax ? -amax : acc.x;
            acc.z = acc.z > amax ? amax : acc.z < -amax ? -amax : acc.z;
            int steps = (int)(dt / (1.f / 120.f)) + 1;
            if (steps > 8) steps = 8;
            float h = dt / steps;
            for (int i = 0; i < steps; i++) {
                float ax = -k * g_dog.swayOff.x - c * g_dog.swayVel.x - acc.x;
                float az = -k * g_dog.swayOff.z - c * g_dog.swayVel.z - acc.z;
                g_dog.swayVel.x += ax * h;
                g_dog.swayVel.z += az * h;
                g_dog.swayOff.x += g_dog.swayVel.x * h;
                g_dog.swayOff.z += g_dog.swayVel.z * h;
            }
            float lim = L * 0.6f;  // about 30 degrees at most
            float m = sqrtf(g_dog.swayOff.x * g_dog.swayOff.x + g_dog.swayOff.z * g_dog.swayOff.z);
            if (m > lim) {
                g_dog.swayOff.x *= lim / m;
                g_dog.swayOff.z *= lim / m;
            }
            // rotation taking "straight down" to the direction from the head to the body
            Vec3 d = {g_dog.swayOff.x, -L, g_dog.swayOff.z};
            float dl = sqrtf(d.x * d.x + d.y * d.y + d.z * d.z);
            d = {d.x / dl, d.y / dl, d.z / dl};
            // rotation axis = down x d, angle = between them
            Vec3 down = {0, -1, 0};
            Vec3 cr = {down.y * d.z - down.z * d.y, down.z * d.x - down.x * d.z, down.x * d.y - down.y * d.x};
            float sn = sqrtf(cr.x * cr.x + cr.y * cr.y + cr.z * cr.z), cs = -d.y;
            if (sn > 1e-5f) {
                float ang = atan2f(sn, cs);
                float s2 = sinf(ang * 0.5f) / sn;
                Quat tilt = {cr.x * s2, cr.y * s2, cr.z * s2, cosf(ang * 0.5f)};
                bodyRot = QMul(tilt, rootRot);
            }
        }
        if (g_dog.chain && !g_dog.physics) {
            // Build the chain from the head down: head, then each bone hanging from the bottom of the one above
            float hu = g_dog.halfUp * g_dog.scale;
            // Near the floor it bends, and it doesn't go through walls (ghostbody.inc)
            Quat R[4];
            Vec3 c[4];
            float foot = g_dog.firstY * g_dog.scale - hu;
            foot = foot < 0.06f ? 0.06f : foot > 0.3f ? 0.3f : foot;
            PoseBody(headPt, bodyRot, rootRot, headBoneRot, hu, foot, dt, g_dog.needsPlace, c, R);
            Vec3 r0 = QRot(bodyRot, {0, g_dog.firstY * g_dog.scale, 0});
            SetPosRot(g_dog.root, {c[0].x - r0.x, c[0].y - r0.y, c[0].z - r0.z}, bodyRot);
            for (int i = 0; i < 4; i++)
                if (Alive(g_dog.skelBones[i])) SetPosRot(g_dog.skelBones[i], c[i], R[i]);
        } else {
            Vec3 off = QRot(bodyRot, g_dog.headInRoot);
            SetPosRot(g_dog.root, {headPt.x - off.x, headPt.y - off.y, headPt.z - off.z}, bodyRot);
            SetRot(g_dog.head, headBoneRot);
        }
        if (g_dog.physics && !g_cfg.collide) FitPlacedDog(headPt, fwd, headBoneRot);
        PressBones(NowSec());
        GnawBones(NowSec());
        if (g_dog.physics) PlaceDogBodies();
        if (g_dog.physics && !g_dog.still) {
            for (int i = 0; i < g_dog.rbCount; i++) {
                if (!Alive(g_dog.rbs[i])) continue;
                if (H.mRbLinVel)
                    ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(H.mRbLinVel))(g_dog.rbs[i], {0, 0, 0}, H.mRbLinVel);
                if (H.mRbAngVel)
                    ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(H.mRbAngVel))(g_dog.rbs[i], {0, 0, 0}, H.mRbAngVel);
            }
            if (g_dog.needsPlace) LOG("hot dog placed at your friend");
        }
        g_dog.needsPlace = false;
        EvenHead(headPt, dt, true);
    } else {
        // Physics: steer the head; the rest of the body swings along on its joints
        if (!DogSteps()) SteerDog(headPt, fwd, headBoneRot, dt);
        DogSeen(dt);
    }
    SetPosRot(g_dog.left, {l.px, l.py, l.pz}, {l.qx, l.qy, l.qz, l.qw});
    SetPosRot(g_dog.right, {r.px, r.py, r.pz}, {r.qx, r.qy, r.qz, r.qw});
    for (int i = 0; i < g_dog.rendererCount; i++)
        if (Alive(g_dog.renderers[i]))
            ((void (*)(Il2CppObject*, bool, const MethodInfo*))MethodPtr(H.mForceOff))(g_dog.renderers[i], false,
                                                                                    H.mForceOff);
    if (!fingers || !G.mSetLocalRot) return;
    float fingerT = dt >= 1.f || g_fingersEven ? 1.f : 1.f - expf(-dt * 25.f);
    for (int w = 0; w < 2; w++) {
        const Fingers& f = fingers[w];
        if (f.count <= 2 || !g_dog.bones[w]) continue;
        uint32_t n = f.count < g_dog.boneCount[w] ? f.count : g_dog.boneCount[w];
        for (uint32_t i = 2; i < n; i++) {
            Il2CppObject* b = (Il2CppObject*)ArrayAt(g_dog.bones[w], i);
            if (!Alive(b)) continue;
            Quat q = {FromQ16(f.q[i][0]), FromQ16(f.q[i][1]), FromQ16(f.q[i][2]), FromQ16(f.q[i][3])};
            float len = sqrtf(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
            if (len < 0.5f) continue;
            q = {q.x / len, q.y / len, q.z / len, q.w / len};
            // Blend toward the latest pose: updates arrive 30x/s, the headset draws ~90x/s
            if (G.mLocalRot && fingerT < 1.f) {
                Quat c = ((Quat(*)(Il2CppObject*, const MethodInfo*))MethodPtr(G.mLocalRot))(b, G.mLocalRot);
                float d = c.x * q.x + c.y * q.y + c.z * q.z + c.w * q.w;
                float sg = d < 0 ? -1.f : 1.f;
                Quat m = {c.x + (sg * q.x - c.x) * fingerT, c.y + (sg * q.y - c.y) * fingerT,
                          c.z + (sg * q.z - c.z) * fingerT, c.w + (sg * q.w - c.w) * fingerT};
                float ml = sqrtf(m.x * m.x + m.y * m.y + m.z * m.z + m.w * m.w);
                if (ml > 1e-4f) q = {m.x / ml, m.y / ml, m.z / ml, m.w / ml};
            }
            ((void (*)(Il2CppObject*, Quat, const MethodInfo*))MethodPtr(G.mSetLocalRot))(b, q, G.mSetLocalRot);
        }
    }
}

// ==== network ====

#pragma pack(push, 1)
struct StatePacket {
    char magic[4];
    uint8_t version;
    uint8_t role;  // 1 host, 2 join
    uint16_t flags;
    uint32_t seq;
    uint32_t sceneHash;
    Pose head, left, right;
    int64_t runSeed;
    Fingers fingers[2];  // left, right
    float headUp;        // the head's height above the sender's floor (0: not known)
    uint32_t at;         // when this was so, by the sender's clock (0.1 ms; 0: not said)
};
#pragma pack(pop)
static const uint8_t kProtocol = 93;  // StatePacket.version: both sides need the same
// The most one packet may carry: 1200 bytes on the wire, less the encryption's 32 (net.inc)
static const size_t kNetMaxPlain = 1168;
static_assert(sizeof(StatePacket) <= kNetMaxPlain, "too big to send");

static int g_sock = -1;
static sockaddr_in g_peer;
static bool g_havePeer = false;
static double g_lastSend = 0, g_lastStatus = 0;
static PerFriend<double> g_lastRecvOf(-1e9);
#define g_lastRecv g_lastRecvOf[g_who]
static uint32_t g_seq = 0;
static PerFriend<StatePacket> g_remoteOf;
#define g_remote g_remoteOf[g_who]
static PerFriend<bool> g_haveRemoteOf(false);
#define g_haveRemote g_haveRemoteOf[g_who]
static bool g_netReady = false;  // NetInit once the settings are read
static bool g_menuNet = false;   // the lab: two games on one PC, and the menu listens as it does with a code
static bool g_meetNet = false;   // the friend comes by code, through the meeting point (meet.inc); else only from this PC (test_friend)
static bool MeetPeer(sockaddr_in* to);
static bool MeetRx(uint8_t* out, size_t* n, sockaddr_in* from);
static char g_dataDir[512] = "";  // where h3coop.log and h3coop.cfg are
#include "fairplay.inc"  // how much a guest's game may do to yours
#include "net.inc"  // encrypted: NetSend, and what Receive lets in
static PerFriend<Pose[3]> g_smoothOf;
#define g_smooth g_smoothOf[g_who]
static PerFriend<bool> g_smoothInitOf;
#define g_smoothInit g_smoothInitOf[g_who]

// The run you're in (run.inc), told to the friend
static uint32_t g_myScene = 0;  // this frame's, sync.inc
static bool g_localHasRun = false;
static int64_t g_localRunSeed = 0;
static bool g_localPaused = false;
static bool g_localGrinding = false;  // tubes.inc
static bool g_localPressed = false;   // a dispenser is pressing us out (tubes.inc)

// Whether the friend is there right now
static const double kStoodWait = 24.0;
static bool PieceOn(const char* off);
static bool PeerLive() { return g_haveRemote && NowSec() - g_lastRecv < (PieceOn("LOADWAIT_OFF") ? kStoodWait : 10.0); }

// Numbers from the network end up in Unity: nothing but sensible ones
static bool SaneF(float v) { return isfinite(v) && fabsf(v) < 1e5f; }
// 134: a friend may be a stranger: what their game says is looked at before it's used
static bool WireOff() {
    static const bool off = TEST_SWITCH("WIRECHECK_OFF");
    return off;
}
static bool SanePose(Pose* p) {
    if (!SaneF(p->px) || !SaneF(p->py) || !SaneF(p->pz) || !isfinite(p->qx) || !isfinite(p->qy) || !isfinite(p->qz) ||
        !isfinite(p->qw))
        return false;
    float l = p->qx * p->qx + p->qy * p->qy + p->qz * p->qz + p->qw * p->qw;
    if (!(l > 0.25f && l < 4.f)) p->qx = p->qy = p->qz = 0, p->qw = 1;  // not a rotation
    else if (fabsf(l - 1.f) > 0.002f && !WireOff()) l = 1.f / sqrtf(l), p->qx *= l, p->qy *= l, p->qz *= l, p->qw *= l;  // 134: one that's too long grows each time two are put together
    return true;
}

// True once there's a way to the host
static bool ResolvePeer() {
    if (g_meetNet) return MeetPeer(&g_peer);
    if (g_cfg.mode != Config::JOIN) return false;
    g_peer = {};
    g_peer.sin_family = AF_INET;
    g_peer.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    g_peer.sin_port = htons((uint16_t)g_cfg.port);
    LOG("joining the test host on this PC (port %d)", g_cfg.port);
    return true;
}


static void OpenSocket() {
    g_sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (g_sock < 0) {
        LOG("socket() failed: %s", strerror(errno));
        return;
    }
    fcntl(g_sock, F_SETFL, fcntl(g_sock, F_GETFL, 0) | O_NONBLOCK);
    sockaddr_in addr = {};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(g_cfg.mode == Config::HOST && !g_meetNet ? g_cfg.port : 0);
    if (bind(g_sock, (sockaddr*)&addr, sizeof(addr)) < 0) {
        LOG("can't use UDP port %d (%s); trying again every 10 seconds", g_cfg.port, strerror(errno));
        close(g_sock);
        g_sock = -1;
    } else if (g_cfg.mode == Config::HOST && !g_meetNet)
        LOG("waiting for the test friend on this PC, UDP port %d", g_cfg.port);
}

static Pose ReadPose(Il2CppObject* tr) {
    Pose p = {};
    if (!Alive(tr)) return p;
    Vec3 v = GetPos(tr);
    Quat q = GetRot(tr);
    p = {v.x, v.y, v.z, q.x, q.y, q.z, q.w};
    return p;
}

// The local player's glove object for a hand, or null
static Il2CppObject* LocalGloves(Il2CppObject* player, int which) {
    if (!G.tried) ResolveGloves();
    if (!G.ok) return nullptr;
    Il2CppObject* ih = ((Il2CppObject * (*)(Il2CppObject*, int, const MethodInfo*))
                            MethodPtr(G.mGetInteractionHand))(player, which, G.mGetInteractionHand);
    Il2CppObject* anim = ih ? *(Il2CppObject**)((char*)ih + G.offAnimator) : nullptr;
    Il2CppObject* gloves = anim ? CallObj0(G.mWearingGloves, anim) : nullptr;
    return Alive(gloves) ? gloves : nullptr;
}

static Pose ReadHandPose(Il2CppObject* player, int which, const MethodInfo* fallback) {
    if (Il2CppObject* gloves = LocalGloves(player, which)) {
        Il2CppObject* bone = ((Il2CppObject * (*)(Il2CppObject*, int, int, const MethodInfo*))
                                  MethodPtr(G.mGetBone))(gloves, which, 1, G.mGetBone);
        if (Alive(bone)) return ReadPose(bone);
    }
    return ReadPose(CallObj0(fallback, player));
}
static Il2CppObject* HandOf(Il2CppObject* player, int h);
static Il2CppObject* RefAt(Il2CppObject* o, size_t off);
static Pose PoseMul(const Pose& a, const Pose& b);
static Pose PoseRel(const Pose& a, const Pose& b);
static Il2CppObject* g_netPlayer = nullptr;  // this frame's (g_netPlayerPin keeps it alive)
#include "latehand.inc"  // 120: hands exactly on what they hold

static int16_t Q16(float v) {
    if (v > 1) v = 1;
    if (v < -1) v = -1;
    return (int16_t)lrintf(v * 32767.f);
}

// Finger bones' local rotations (bones 2+; 0 is the glove root, 1 the wrist which the hand pose already covers)
static void ReadFingers(Il2CppObject* player, int which, Fingers& out) {
    out.count = 0;
    if (!G.mLocalRot) return;
    void* bones = GloveBones(LocalGloves(player, which), which);
    if (!bones) return;
    uint32_t n = il2cpp_array_length(bones);
    if (n > (uint32_t)kMaxBones) n = kMaxBones;
    for (uint32_t i = 2; i < n; i++) {
        Il2CppObject* b = (Il2CppObject*)ArrayAt(bones, i);
        Quat q = Alive(b) ? ((Quat(*)(Il2CppObject*, const MethodInfo*))MethodPtr(G.mLocalRot))(b, G.mLocalRot)
                          : Quat{0, 0, 0, 1};
        out.q[i][0] = Q16(q.x);
        out.q[i][1] = Q16(q.y);
        out.q[i][2] = Q16(q.z);
        out.q[i][3] = Q16(q.w);
    }
    out.count = (uint8_t)n;
}

static size_t FieldOff(Il2CppClass* k, const char* name);  // sync.inc
static uint8_t MyHealthByte(Il2CppObject* player);  // healthbar.inc
static int MyHandsSolid(Il2CppObject* player);  // handbody.inc
static float g_myFloor = NAN;                    // where you stand (NAN: not known)
static void SendState(Il2CppObject* player, uint32_t scene) {
    if (g_sock < 0 || !g_havePeer) return;
    StatePacket s = {};
    memcpy(s.magic, "H3C1", 4);
    s.version = kProtocol;
    s.role = g_cfg.mode == Config::HOST ? 1 : 2;
    s.seq = ++g_seq;
    s.sceneHash = scene;
    s.head = ReadPose(CallObj0(U.mPlayerHead, player));
    g_myHeadPos = {s.head.px, s.head.py, s.head.pz};
    static size_t offPlayspace = il2cpp_object_get_class && player ? FieldOff(il2cpp_object_get_class(player), "_transPlayspace") : 0;
    Il2CppObject* floor = offPlayspace ? *(Il2CppObject**)((char*)player + offPlayspace) : nullptr;
    if (Alive(floor)) {
        // The play area isn't the floor: seated mode lifts it (by seatedHeight - seatedCalibratedHeight) and crouching by button lowers it
        static size_t offChar = FieldOff(il2cpp_object_get_class(player), "_characterController");
        Il2CppObject* who = offChar ? *(Il2CppObject**)((char*)player + offChar) : nullptr;
        Il2CppObject* feet = UAlive(who) ? CallObj0(H.mCompTransform, who) : nullptr;
        float low = GetPos(Alive(feet) ? feet : floor).y, up = s.head.py - low;
        if (up > 0.02f && up < 3.f) s.headUp = up;
        g_myFloor = s.headUp > 0 ? low : NAN;
        static float said = -9;
        static double at = -1e9;
        if (s.headUp > 0 && fabsf(s.headUp - said) > 0.3f && NowSec() - at > 20.0) {
            said = s.headUp, at = NowSec();
            LOG("your head is %.2f m above the floor (%.2f m above the play area)%s", up, s.head.py - GetPos(floor).y, Alive(feet) ? "" : "; the character wasn't found");
        }
    }
    s.left = ReadHandPose(player, 0, U.mPlayerLeft);
    s.right = ReadHandPose(player, 1, U.mPlayerRight);
    g_myHandPos[0] = {s.left.px, s.left.py, s.left.pz};
    g_myHandPos[1] = {s.right.px, s.right.py, s.right.pz};
    ReadFingers(player, 0, s.fingers[0]);
    ReadFingers(player, 1, s.fingers[1]);
    if (g_localHasRun) {
        s.flags |= 1;
        s.runSeed = g_localRunSeed;
    }
    if (g_localPaused) s.flags |= 2;
    if (g_localGrinding) s.flags |= 4;
    if (g_localPressed) s.flags |= 8;
    s.flags |= MyHandsSolid(player) << 4;
    s.flags |= (uint16_t)(MyHealthByte(player) << 8);
    if (Alive(floor) && g_time.stepAt > 0 && g_time.step > 0 && !TEST_SWITCH("RIGAHEAD_OFF")) {  // 54: see RigAhead
        static RigSeen seen;
        Vec3 by = RigAhead(seen, ReadPose(floor), (g_time.inFrame ? g_time.stepAt : g_time.wasAt) - g_time.step,
                           g_time.frameAt - g_time.step, {s.head.px, s.head.py, s.head.pz});
        for (Pose* p : {&s.head, &s.left, &s.right}) p->px += by.x, p->py += by.y, p->pz += by.z;
    }
    s.at = (uint32_t)(int64_t)(g_time.frames * 1e4) | 1u;
    NetSend(&s, sizeof(s));
}

static const char kEvMagic[4] = {'H', '3', 'E', '1'};
static const char kPosMagic[4] = {'H', '3', 'P', '2'};
static const char kBodyMagic[4] = {'H', '3', 'B', '1'};
static const char kItemMagic[4] = {'H', '3', 'I', '4'};
static const char kWorldMagic[4] = {'H', '3', 'W', '1'};
static const char kMsgMagic[4] = {'H', '3', 'M', '1'};
static const char kPartsMagic[4] = {'H', '3', 'K', '2'};
static const char kLaserMagic[4] = {'H', '3', 'L', '1'};
static const char kFxMagic[4] = {'H', '3', 'F', '1'};
static const char kNetPoseMagic[4] = {'H', '3', 'N', '2'};
static void OnItemPacket(const char* buf, size_t n);
static void OnFxPacket(const char* buf, size_t n);
static void OnWorldPacket(const char* buf, size_t n);
static void OnMsgPacket(const char* buf, size_t n);
static void OnNetPosePacket(const char* buf, size_t n);
static void OnStatePacket(const char* buf, size_t n);  // partstate.inc
static void OnPartsPacket(const char* buf, size_t n);
static void OnLaserPacket(const char* buf, size_t n);
static void OnLeverPacket(const char* buf, size_t n);  // levers.inc
static void LeverHands(Pose* shown, float dt);
static void OnLidPacket(const char* buf, size_t n);  // lids.inc
static void OnPropPacket(const char* buf, size_t n);  // props.inc
static void LidHands(Pose* shown, float dt);
static void PartHands(Pose* shown, float dt);  // actions.inc
static void HeldHands(Pose* shown, float dt);  // heldforce.inc
static void HandBodyShow(Pose* shown, float dt);  // handbody.inc
static void OnHeldPacket(const char* buf, size_t n);
static void OnSharePacket(const char* buf, size_t n);
static void OnPuppetPacket(const char* buf, size_t n);
static void OnPartPacket(const char* buf, size_t n);
static bool OnGoodbye(const char* buf, size_t n);  // meet.inc
static bool GuestMay(const uint8_t* wire, const uint8_t* p, size_t n);  // guests.inc
static void OnEventPacket(const char* buf, size_t n);
static void OnPosPacket(const char* buf, size_t n);
static void OnBodyPacket(const char* buf, size_t n);
static void OnGripPacket(const char* buf, size_t n);
static void OnWeeniePacket(const char* buf, size_t n);  // weenies.inc
static void OnActPacket(const char* buf, size_t n);     // actions.inc
static void OnScanrPacket(const char* buf, size_t n);   // scanr.inc
static void OnVoicePacket(const char* buf, size_t n);   // voice.inc
static void OnSosigShots(const char* buf, size_t len);  // sosigguns.inc
static void MessagesFrame();  // shareditems.inc
static void OnPlayersPacket(const char* buf, size_t n);
static void ActionsFrame(double now);  // actions.inc
// One packet from the friend, by its four letters
static bool OnEarlyPacket(const char* buf, size_t n);  // earlysave.inc
static void EarlyMenuFrame(double now);
static void Dispatch(char* buf, size_t n) {
    if (OnGoodbye(buf, n)) return;  // meet.inc
    if (OnEarlyPacket(buf, n)) return;  // earlysave.inc
    if (!memcmp(buf, "H3U1", 4)) return OnPlayersPacket(buf, n);  // who's here
    if (!memcmp(buf, kEvMagic, 4)) {
        OnEventPacket(buf, (size_t)n);
        return;
    }
    if (!memcmp(buf, kPosMagic, 4)) {
        OnPosPacket(buf, (size_t)n);
        return;
    }
    if (!memcmp(buf, kBodyMagic, 4)) {
        OnBodyPacket(buf, (size_t)n);
        return;
    }
    if (!memcmp(buf, "H3G1", 4)) {  // what the friend's hands hold of an enemy (sync.inc)
        OnGripPacket(buf, (size_t)n);
        return;
    }
    if (!memcmp(buf, "H3V1", 4)) {  // Weenies (weenies.inc)
        OnWeeniePacket(buf, (size_t)n);
        return;
    }
    if (!memcmp(buf, kItemMagic, 4)) {
        OnItemPacket(buf, (size_t)n);
        return;
    }
    if (!memcmp(buf, kWorldMagic, 4)) {
        OnWorldPacket(buf, (size_t)n);
        return;
    }
    if (!memcmp(buf, kMsgMagic, 4)) {
        OnMsgPacket(buf, (size_t)n);
        return;
    }
    if (!memcmp(buf, kNetPoseMagic, 4)) {
        OnNetPosePacket(buf, (size_t)n);
        return;
    }
    if (!memcmp(buf, kFxMagic, 4)) {
        OnFxPacket(buf, (size_t)n);
        return;
    }
    if (!memcmp(buf, kLaserMagic, 4)) {
        OnLaserPacket(buf, (size_t)n);
        return;
    }
    if (!memcmp(buf, "H3A1", 4)) {
        OnLeverPacket(buf, (size_t)n);
        return;
    }
    if (!memcmp(buf, "H3Y1", 4)) {  // container lids (lids.inc)
        OnLidPacket(buf, (size_t)n);
        return;
    }
    if (!memcmp(buf, "H3Z1", 4)) {  // what blows up when it's shot (props.inc)
        OnPropPacket(buf, (size_t)n);
        return;
    }
    if (!memcmp(buf, "H3O1", 4)) {  // break actions and falling blocks (actions.inc)
        OnActPacket(buf, (size_t)n);
        return;
    }
    if (!memcmp(buf, "H3Q1", 4)) {  // enemies' shots (sosigguns.inc)
        OnSosigShots(buf, (size_t)n);
        return;
    }
    if (!memcmp(buf, "H3J1", 4)) {  // a hand on a part of a gun, on a grenade's pin (actions.inc)
        OnPartPacket(buf, (size_t)n);
        return;
    }
    if (!memcmp(buf, "H3T1", 4)) {  // where the friend's hand wants what it holds (heldforce.inc)
        OnHeldPacket(buf, (size_t)n);
        return;
    }
    if (!memcmp(buf, "H3H1", 4)) {  // the friend's hand on YOUR gun, and its buttons (puppet.inc)
        OnPuppetPacket(buf, (size_t)n);
        return;
    }
    if (!memcmp(buf, "H3T2", 4)) {  // where the friend's hand wants what YOU hold (shareforce.inc)
        OnSharePacket(buf, (size_t)n);
        return;
    }
    if (!memcmp(buf, "H3R1", 4)) {  // how the parts of a gun stand, and a hand on one (partstate.inc)
        OnStatePacket(buf, (size_t)n);
        return;
    }
    if (!memcmp(buf, "H3S1", 4)) {  // the friend's Scanr (scanr.inc)
        if (n >= 13) OnScanrPacket(buf, (size_t)n);
        return;
    }
    if (!memcmp(buf, "H3VC", 4)) return OnVoicePacket(buf, (size_t)n);
    if (!memcmp(buf, kPartsMagic, 4)) {
        OnPartsPacket(buf, (size_t)n);
        return;
    }
    StatePacket s;
    if (n != sizeof(s) || memcmp(buf, "H3C1", 4)) return;
    memcpy(&s, buf, sizeof(s));
    if (s.version != kProtocol) return;  // can't be: the envelope carries the protocol
    if (!SanePose(&s.head) || !SanePose(&s.left) || !SanePose(&s.right)) return;
    if (!(s.headUp > 0 && s.headUp < 3.f)) s.headUp = 0;
    for (Fingers& f : s.fingers) if (f.count > kMaxBones) f.count = kMaxBones;
    double now = NowSec();
    // out of order: skip, unless the count started over (their game restarted)
    int32_t ahead = (int32_t)(s.seq - g_remote.seq);
    if (g_haveRemote && ahead <= 0 && ahead > -1000 && now - g_lastRecv < 2.0) return;
    if (now - g_lastRecv > 5.0) LOG("receiving your friend's position");
    if (g_haveRemote && g_remote.sceneHash != s.sceneHash) g_track = FriendTrack();
    if (s.at) {
        g_trackBase += (int32_t)(s.at - g_trackWas) * 1e-4;  // their count starts over after five days
        g_trackWas = s.at;
        const Pose p[3] = {s.head, s.left, s.right};
        TrackHear(g_track, g_trackBase, p, g_time.frames);
        FingersHear(g_trackBase, s.fingers);
    }
    g_remote = s;
    g_haveRemote = true;
    g_lastRecv = now;
}
// The next packet that arrived: from the socket, then through libjuice (meet.inc)
static bool NextPacket(uint8_t* wire, size_t cap, size_t* n, sockaddr_in* from) {
    socklen_t fl = sizeof(*from);
    ssize_t got = recvfrom(g_sock, wire, cap, 0, (sockaddr*)from, &fl);
    if (got >= 0 && !SeatOf(*from)) {  // nobody from outside passes for one of the meeting point's
        *n = (size_t)got;
        return true;
    }
    return g_meetNet && MeetRx(wire, n, from);
}
static void NetReadyNow() {
    if (g_netReady) return;
    g_netReady = true;
    NetInit(g_meetNet);
}
// Who's here, whose the thing in g_who is while nothing else says so, and the host's word to the joiners about it
static void ForgetFriend();
static uint8_t g_heardIn = 0;  // a joiner: the other joiners, a bit per slot
static double g_heardInAt = -1e9;
static uint8_t g_vouch = 0;    // whose name of the mod's own list was proven to the host, a bit per number (140: only the host can check a guest's)
static uint8_t g_heardVouch = 0;
static bool g_heardPlain = false;  // ...and that levels stay as they are however many play (crowdlevel.inc)
static bool g_plainLevels = false;  // the host's own word on that
static uint8_t g_heardMost = 0;     // ...and how many may play (149, lobby.inc); 0: not heard yet
static int MostPlayers();
static void OnPlayersPacket(const char* buf, size_t n) {
    if (n != 8 || !FromHost()) return;
    g_heardIn = 0;
    for (int k = 1; k < kMaxPlayers; k++)
        if (k != g_myNumber && buf[4] >> k & 1) g_heardIn |= 1 << k;
    g_heardInAt = NowSec();
    g_heardVouch = (uint8_t)buf[5];
    g_heardPlain = buf[6] & 1;
    if (buf[7] >= 2 && buf[7] <= kMaxPlayers) g_heardMost = (uint8_t)buf[7];
}
static bool FriendHere() { return PeerLive() && g_remote.sceneHash == g_myScene; }
static bool LeadGone();       // run.inc: the host died in this level, and there is nobody else
static bool FriendLeaving();  // run.inc: died in this level, on their way out
static bool FriendStays() { return FriendHere() && !FriendLeaving(); }
// Of those in the same place, the lowest number looks after what nobody has
static bool LeadsHere() {
    if (FriendsIn() < 2) return IsHost();
    bool lower = false;
    EachFriend([&] { lower |= FriendStays() && !MineCounts(); });
    return !lower;
}
static bool LeadIsHere() {  // is it g_who?
    if (FriendsIn() < 2) return !IsHost();
    const int me = MyNumber(), them = TheirNumber();
    int least = me;
    EachFriend([&] { if (FriendStays() && TheirNumber() < least) least = TheirNumber(); });
    return them == least;
}
// What the host does with one friend: with more, whoever has the lowest number of those in one place
static bool Leads() { return LeadsHere(); }
static bool FromLead() { return LeadIsHere(); }  // whoever's word is just read, g_who
static int LeadSlot() {  // their slot (0: you, or nobody's here)
    int slot = 0;
    EachFriend([&] { if (!slot && (!g_inLobby || FriendIn(g_who)) && (FriendsIn() < 2 ? !IsHost() : FriendStays() && LeadIsHere())) slot = g_who; });
    return slot;
}
static float NearestHead2(Vec3 p) {  // how far, squared, the nearest friend here is from it
    float best = 1e18f;
    EachFriend([&] {
        const float x = g_remote.head.px - p.x, y = g_remote.head.py - p.y, z = g_remote.head.pz - p.z, d = x * x + y * y + z * z;
        if ((FriendsIn() < 2 || FriendHere()) && d < best) best = d;
    });
    return best;
}
// What only those in this place can use (where the enemies are): the host doesn't send it to the others
static void SendHere(const void* p, size_t n) {
    if (FriendsIn() < 2 || !IsHost()) return NetSend(p, n);
    EachFriend([&] {
        if (!FriendHere()) return;
        To to(g_who);
        NetSend(p, n);
    });
}
static bool FriendsHere() { return AnyFriend(FriendHere); }
static bool AnyLive() { return AnyFriend(PeerLive); }
static void PlayersFrame(double now) {
    uint8_t in = 0;
    for (auto& r : g_link.rows)
        if (r.player > 0 && r.player < kMaxPlayers && NetMay(g_link, r) && !r.announce && (g_link.host || r.player == g_myNumber)) in |= 1 << r.player;
    if (!g_link.host && in && now - g_heardInAt < (PieceOn("LOADWAIT_OFF") ? kStoodWait : 10.0)) in |= g_heardIn;
    const uint8_t gone = g_inLobby & ~in;
    if (in != g_inLobby) LOG("players here besides you: %d", __builtin_popcount(in));
    g_inLobby = in;
    g_slotsUsed |= in;
    if (!g_link.host)
        for (int s = 1; s < kMaxPlayers; s++)
            if (gone >> s & 1 && s != g_myNumber) {  // another guest left
                Who who(s);
                ForgetFriend();
            }
    // the main one: who's in the same place, then who's here at all; of those the lowest number
    int best = 0, score = -1;
    for (int s = 1; s < kMaxPlayers; s++) {
        if (!(in >> s & 1)) continue;
        Who who(s);
        const int is = (FriendHere() ? 200 : PeerLive() ? 100 : 0) + kMaxPlayers - TheirNumber();
        if (is > score) best = s, score = is;
    }
    if (!best) best = IsHost() ? (g_slotsUsed ? g_who : 1) : g_myNumber;
    g_who = best;
    static double told = -1e9;
    static double newAt = -1e9;
    static uint8_t toldIn = 0, toldVouch = 0;
    static bool toldPlain = false;
    static int toldMost = 0;
    const int most = MostPlayers();
    if (in != toldIn) newAt = now;
    if (g_link.host && in && (now - told > (now - newAt < 1.0 ? 0.2 : 1.0) || in != toldIn || g_vouch != toldVouch || g_plainLevels != toldPlain || most != toldMost)) {
        told = now, toldIn = in, toldVouch = g_vouch, toldPlain = g_plainLevels, toldMost = most;
        const char p[8] = {'H', '3', 'U', '1', (char)in, (char)g_vouch, (char)g_plainLevels, (char)most};
        NetSend(p, sizeof(p));
    }
}
// Whose a packet is, by its (verified) head; what's for others is passed on
static bool NetWhose(const uint8_t* wire, const char* buf, size_t n, int number, int* slot) {
    if (g_link.host) {
        *slot = number;
        if (number < 1 || number >= kMaxPlayers || !FairOkOf(number, FAIR_PACKET, NowSec())) return false;  // before it's passed on
        if (wire[3] != 1) NetPassOn(g_link, (uint8_t)number, wire[3], buf, n);
        return wire[3] <= 1;
    }
    if (number == g_myNumber || number >= kMaxPlayers) return false;
    *slot = SlotOf(number);
    return !number || FairOkOf(*slot, FAIR_PACKET, NowSec());
}
// In the main menu: only finding each other
static void ReceiveMenu() {
    if (g_sock < 0) return;
    PlayersFrame(NowSec());
    NetReadyNow();
    double now = NowSec();
    NetTick(g_link, now, g_cfg.mode == Config::JOIN && g_havePeer ? &g_peer : nullptr);
    NetPing(g_link, now);
    NetReport(g_link, now);
    for (int i = 0; i < 128 * (kMaxPlayers - 1); i++) {
        uint8_t wire[2048], plain[kNetWire];
        sockaddr_in from;
        size_t got = 0, n = 0;
        if (!NextPacket(wire, sizeof(wire), &got, &from)) break;
        int number = 0, slot = 0;
        if (!NetOpen(g_link, wire, got, from, NowSec(), plain, &n, &number) || !GuestMay(wire, plain, n) || !NetWhose(wire, (const char*)plain, n, number, &slot)) continue;
        Who who(slot);
        if (n >= 8 && !memcmp(plain, "H3U1", 4)) OnPlayersPacket((const char*)plain, n);
        else if (!OnEarlyPacket((const char*)plain, n)) OnGoodbye((const char*)plain, n);
    }
}
static void Receive() {
    NetFlush();  // anything sent since the last frame's end
    { TIMED_D("network: messages left over"); MessagesFrame(); }  // before anything newer
    if (g_sock < 0) return;
    NetReadyNow();
    double tickAt = NowSec();
    NetTick(g_link, tickAt, g_cfg.mode == Config::JOIN && g_havePeer ? &g_peer : nullptr);
    NetReport(g_link, tickAt);
    if (g_havePeer) TrafficReport(tickAt);
    TIMED_D("network: what arrived");
    for (int i = 0; i < 128 * (kMaxPlayers - 1); i++) {
        alignas(8) uint8_t wire[2048];
        alignas(8) char buf[kNetWire];
        sockaddr_in from;
        size_t got = 0;
        if (!NextPacket(wire, sizeof(wire), &got, &from)) break;
        if (got >= 5 && !memcmp(wire, "H3C1", 4) && wire[4] != kProtocol) {  // an older mod, unencrypted
            static double lastWarn = -1e9;
            if (NowSec() - lastWarn > 10) {
                lastWarn = NowSec();
                LOG("ignoring packets from a different H3Coop version (v%d); update both sides", (int)wire[4]);
            }
            continue;
        }
        size_t n = 0;
        int number = 0, slot = 0;
        if (!NetOpen(g_link, wire, got, from, NowSec(), (uint8_t*)buf, &n, &number) || !GuestMay(wire, (uint8_t*)buf, n)) continue;
        if (n < 8 || !NetWhose(wire, buf, n, number, &slot)) continue;
        Who who(slot);
        TrafficWire((size_t)n, false);
        if (n >= 6 && !memcmp(buf, kBundleMagic, 4)) {  // 102: several in one
            for (size_t at = 4; at + 2 <= (size_t)n;) {
                uint16_t l;
                memcpy(&l, buf + at, 2);
                at += 2;
                if (l < 8 || at + l > (size_t)n) break;
                alignas(8) char one[kNetWire];
                memcpy(one, buf + at, l);
                at += l;
                TrafficNote(one, l, false);
                Dispatch(one, l);
            }
            continue;
        }
        TrafficNote(buf, n, false);
        Dispatch(buf, n);
    }
    PlayersFrame(NowSec());
}

static Pose Lerp(const Pose& a, const Pose& b, float t) {
    Pose r;
    r.px = a.px + (b.px - a.px) * t;
    r.py = a.py + (b.py - a.py) * t;
    r.pz = a.pz + (b.pz - a.pz) * t;
    float dot = a.qx * b.qx + a.qy * b.qy + a.qz * b.qz + a.qw * b.qw;
    float s = dot < 0 ? -1.f : 1.f;
    r.qx = a.qx + (s * b.qx - a.qx) * t;
    r.qy = a.qy + (s * b.qy - a.qy) * t;
    r.qz = a.qz + (s * b.qz - a.qz) * t;
    r.qw = a.qw + (s * b.qw - a.qw) * t;
    float len = sqrtf(r.qx * r.qx + r.qy * r.qy + r.qz * r.qz + r.qw * r.qw);
    if (len < 1e-6f) return b;
    r.qx /= len; r.qy /= len; r.qz /= len; r.qw /= len;
    return r;
}

static bool AtScoreboard();  // run.inc
static bool FriendDownHere();
// The friend in the grinder
static PerFriend<Vec3> g_grindHeadOf;
#define g_grindHead g_grindHeadOf[g_who]
static PerFriend<double> g_grindStillOf(-1);
#define g_grindStill g_grindStillOf[g_who]
static PerFriend<double> g_grindSinceOf(-1);
#define g_grindSince g_grindSinceOf[g_who]
static PerFriend<float> g_grindTopOf;
#define g_grindTop g_grindTopOf[g_who]
static PerFriend<bool> g_grindHiddenOf;
#define g_grindHidden g_grindHiddenOf[g_who]
// What's added to their head's height for that, and for coming out of the dispenser (FriendArrives)
static PerFriend<float> g_ghostLiftOf;
#define g_ghostLift g_ghostLiftOf[g_who]
static PerFriend<double> g_grindLastOf(-1);
#define g_grindLast g_grindLastOf[g_who]
static PerFriend<float> g_grindShownOf;
#define g_grindShown g_grindShownOf[g_who]
static PerFriend<double> g_arriveAtOf(-1);
#define g_arriveAt g_arriveAtOf[g_who]  // FriendArrives: the body slides down out of the dispenser
static PerFriend<float> g_arriveFromOf;
#define g_arriveFrom g_arriveFromOf[g_who]
static const double kArriveTime = 0.8;
// The game puts whoever comes out of a dispenser with their FEET at its opening first and lowers them only when it updates next
static PerFriend<bool> g_arriveInOf;
#define g_arriveIn g_arriveInOf[g_who]     // they're still inside the dispenser
static PerFriend<float> g_arriveMouthOf;
#define g_arriveMouth g_arriveMouthOf[g_who]     // how high its opening is
// Whoever comes out sees black meanwhile, and their head is wherever the game puts it
static bool PressLook() {
    static int off = -1;
    if (off < 0 || TEST_SWITCH("GHOST54_TEST")) off = TEST_SWITCH("EXTRUDELOOK_OFF");
    return !off;
}
static PerFriend<double> g_pressLeftOf(-1);
#define g_pressLeft g_pressLeftOf[g_who]  // since when they've been walking away from it (it takes 2 s, and they can walk after 0.8)
static PerFriend<double> g_pressAtOf(-1);
#define g_pressAt g_pressAtOf[g_who]
static PerFriend<double> g_pressForOf(0.8);
#define g_pressFor g_pressForOf[g_who]  // since when, and how long it takes (the dispenser's own playerExtrudeDuration)
static PerFriend<Vec3> g_pressMouthOf;
#define g_pressMouth g_pressMouthOf[g_who]
// 0.65 What isn't out yet waited just BELOW the opening, all four parts on one spot, half out of the ring
static bool PressLinks() {
    static int off = -1;
    if (off < 0 || TEST_SWITCH("GHOST54_TEST")) off = TEST_SWITCH("EXTRUDELINK_OFF");
    return !off;
}
static const float kPressFrom[5] = {0, 1 / 3.f, 5 / 9.f, 7 / 9.f, 1};
static const double kPressOver = 0.3;  // then it goes over to where they really are
static float PressLinkY(int link, float k, float gap) {  // over the opening; link: 0 the feet, 3 the head
    float y = 0;
    for (int i = 3; i >= link; i--) {
        float t = (k - kPressFrom[i]) / (kPressFrom[i + 1] - kPressFrom[i]);
        t = t < 0 ? 0 : t > 1 ? 1.f : t;
        const float own = 0.3f - 0.6f * t;
        y = i < 3 && t >= 1 ? fminf(own, y - gap) : own;
    }
    return y;
}
static bool Pressing(double now) { return g_pressAt > 0 && now >= g_pressAt && now - g_pressAt < g_pressFor + (PressLinks() ? kPressOver : 0) && !(g_pressLeft > g_pressAt && now - g_pressLeft >= 0.4); }
static float PressInside(float y) { return y < g_pressMouth.y - 0.04f ? y : g_pressMouth.y - 0.04f; }
static float PressGoes(double now, float* k) {  // k: how far it is; returns how far it has gone over to where they are
    *k = fminf(1.f, (float)((now - g_pressAt) / g_pressFor));
    float go = (float)((now - g_pressAt - g_pressFor) / kPressOver);
    if (g_pressLeft > g_pressAt) go = fmaxf(go, (float)((now - g_pressLeft) / 0.4));
    return go < 0 ? 0 : go > 1 ? 1.f : go;
}
static bool PressHidesName(double now) { float k; return Pressing(now) && PressLinks() && PressGoes(now, &k) <= 0; }  // their head is still inside, or just out
static bool PressOut(Pose p[3], double now) {  // p: where they are; becomes what's shown
    if (!Pressing(now)) return false;
    if (PressLinks()) {
        const float dx = p[0].px - g_pressMouth.x, dz = p[0].pz - g_pressMouth.z;
        if (g_pressLeft <= g_pressAt && now - g_pressAt > 0.8 && dx * dx + dz * dz > 0.7f * 0.7f) g_pressLeft = now;
        float k;
        const float go = PressGoes(now, &k), head = PressLinkY(3, k, 0);
        float h = (k - kPressFrom[3]) / (1 - kPressFrom[3]);  // the hands wait inside too, and come out by the chest
        h = h < 0 ? 0 : h * h * (3 - 2 * h);
        const Quat yaw = YawQuat(QYaw({p[0].qx, p[0].qy, p[0].qz, p[0].qw}));
        for (int i = 0; i < 3; i++) {
            const Vec3 o = i ? QRot(yaw, {(i == 1 ? -0.24f : 0.24f) * h * h, 0, 0.05f * h * h}) : Vec3{0, 0, 0};
            const Pose s = {g_pressMouth.x + o.x, g_pressMouth.y + (i ? 0.3f + (head - 0.75f - 0.3f) * h : head), g_pressMouth.z + o.z, yaw.x, yaw.y, yaw.z, yaw.w};
            p[i] = go > 0 ? Lerp(s, p[i], go) : s;
        }
        return true;
    }
    float k = (float)((now - g_pressAt) / g_pressFor), go = k < 0.8f ? 0 : (k - 0.8f) / 0.2f, out = k < 0.8f ? k / 0.8f : 1.f;
    const float ax = p[0].px - g_pressMouth.x, az = p[0].pz - g_pressMouth.z;
    if (g_pressLeft <= g_pressAt && now - g_pressAt > 0.8 && ax * ax + az * az > 0.7f * 0.7f) g_pressLeft = now;
    if (g_pressLeft > g_pressAt) go = fmaxf(go, fminf(1.f, (float)((now - g_pressLeft) / 0.4)));
    const float full = g_dog.headInRoot.y > 0.5f ? g_dog.headInRoot.y + 0.1f : 1.5f, end = PressInside(p[0].py);
    const Quat yaw = YawQuat(QYaw({p[0].qx, p[0].qy, p[0].qz, p[0].qw}));
    Pose s[3];
    const Vec3 at[3] = {{0, 0, 0}, {-0.24f, -0.75f, 0.05f}, {0.24f, -0.75f, 0.05f}};
    for (int i = 0; i < 3; i++) {
        Vec3 o = QRot(yaw, at[i]);
        float y = g_pressMouth.y + full + (end - g_pressMouth.y - full) * out + o.y;
        s[i] = {g_pressMouth.x + o.x, PressInside(y), g_pressMouth.z + o.z, yaw.x, yaw.y, yaw.z, yaw.w};
        if (!i) s[i].py = y;  // the head's place carries the whole body: PressBones keeps what isn't out inside
        p[i] = go > 0 ? Lerp(s[i], p[i], go) : s[i];
    }
    return true;
}
// ==== a friend in the grinder, as a Sosig is ====
struct Gnaw { double at = -1; float secs = 2, end = -0.2f, high = 1.5f; Vec3 edge = {}, from = {}; double in[4] = {-1, -1, -1, -1}; };
static PerFriend<Gnaw> g_gnawOf;
#define g_gnaw g_gnawOf[g_who]
static const float kGnawMid[4] = {0.3f, 0.7f, 1.1f, 1.5f};
static bool Gnawing(double now) { return g_gnaw.at >= 0 && now >= g_gnaw.at && now - g_gnaw.at < g_gnaw.secs; }
// a Sosig is pulled in by its joints, about 23 cm deeper than the place the game sets, from the first moment on
static float GnawDown(double now) { return (float)((now - g_gnaw.at) / g_gnaw.secs) * (1.8f - g_gnaw.end) + 0.23f * fminf(1.f, (float)(now - g_gnaw.at) / 0.18f); }
static float GnawY(int link, float down) {  // over the edge; the body may be shorter than a Sosig's (they crouch): then its upper parts come later
    return fmaxf(fminf(kGnawMid[link] - down, g_gnaw.high - (3 - link) * 0.4f), g_gnaw.end - 0.7f);
}
static bool GnawOut(Pose p[3], double now) {  // where head and hands are shown
    if (!Gnawing(now)) return false;
    const float down = GnawDown(now), y = g_gnaw.edge.y + GnawY(3, down), drop = p[0].py - y;
    for (int i = 0; i < 3; i++) {
        const float k = i ? fmaxf(0.f, fminf(1.f, (g_gnaw.edge.y + 0.9f - (p[i].py - drop)) / 0.6f)) : 0;  // the hands go in with the chest
        p[i].py = fmaxf(p[i].py - drop, g_gnaw.edge.y - 0.5f);
        p[i].px += (g_gnaw.edge.x - p[i].px) * k, p[i].pz += (g_gnaw.edge.z - p[i].pz) * k;
    }
    return true;
}
static void GnawChew(Vec3 at);  // playerwounds.inc
static void GnawBones(double now) {
    if (!Gnawing(now)) return;
    Il2CppObject* t[4] = {g_dog.skelBones[0], g_dog.skelBones[1], g_dog.skelBones[2], g_dog.head};
    const float down = GnawDown(now);
    for (int i = 0; i < 4; i++) {
        if (!Alive(t[i])) continue;
        const Vec3 is = GetPos(t[i]);
        const Quat q = GetRot(t[i]);
        const float y = GnawY(i, down);
        double& in = g_gnaw.in[i];
        if (in < 0 && y - 0.3f < 0) in = now;
        const float k = in < 0 ? 0 : fminf(1.f, (float)((now - in) / (0.15 * g_gnaw.secs)));
        // NoisyRotation: two slow noises, 8 a second, up to 30 degrees: 0.26 is half of that in radians
        const float a = k * 0.26f * sinf((float)now * 23.f + 1.7f * i) * cosf((float)now * 13.f), b = k * 0.26f * sinf((float)now * 19.f + 2.9f * i);
        SetPosRot(t[i], {is.x + (g_gnaw.edge.x - is.x) * k, g_gnaw.edge.y + y, is.z + (g_gnaw.edge.z - is.z) * k}, k > 0 ? QMul(q, {a * 0.5f, 0, b * 0.5f, 1}) : q);
    }
    GnawChew(g_gnaw.edge);
}
static bool FriendInDispenser(double now) {
    if (!g_arriveIn) return false;
    float below = g_arriveMouth - g_remote.head.py;
    if (below < 0 && now - g_arriveAt < 3.0) return true;
    g_arriveIn = false;
    g_arriveFrom = below < 0 ? 0 : below > 2.5f ? 2.5f : below;  // their head starts at the opening, never over it
    g_arriveAt = now;
    if (PressLook()) g_pressAt = now, g_arriveFrom = 0;
    static int said = 0;
    if (PressLook() && LogMore(said, 20)) LOG("your friend is pressed out of the dispenser, feet first (%.1f s, their head %.1f m below its opening) (61)", g_pressFor, below);
    else if (LogMore(said, 20)) LOG("your friend slides out of the dispenser, their head from its opening down (%.1f m)", g_arriveFrom);
    return false;
}
static bool g_grindArrives[kMaxPlayers] = {};  // tubes.inc: they've just come into this place
static bool FriendDoneGrinding(double now) {
    if (g_gnaw.at >= 0) {
        if (Gnawing(now)) return g_grindHidden = false;
        if (g_remote.flags & 4) return g_grindHidden = true;  // all of them is in: hidden while their game loads
        g_gnaw = Gnaw();
    }
    // Just out of the dispenser of the next place they still say "grinding" for a moment
    if (!(g_remote.flags & 4) || (g_grindArrives[g_who] && PieceOn("ARRIVESINK_OFF"))) {
        g_grindStill = -1;
        g_grindSince = -1;
        g_grindHidden = false;
        g_ghostLift = 0;
        return false;
    }
    Vec3 h = {g_remote.head.px, g_remote.head.py, g_remote.head.pz};
    if (g_grindSince < 0) g_grindSince = now, g_grindTop = h.y, g_grindShown = h.y, g_grindLast = now;
    if (!TEST_SWITCH("GRINDSINK_OFF")) {
        double dt = now - g_grindLast;
        g_grindLast = now;
        float shown = g_grindShown - (now - g_grindSince > 0.3 ? 1.5f * (float)dt : 0.f);
        g_grindShown = h.y < shown ? h.y : shown;
        g_ghostLift = g_grindShown - h.y;
        bool gone = g_grindTop - g_grindShown > 1.9f || now - g_grindSince > 3.0 || g_grindHidden;
        g_grindHidden = gone;
        PER_FRIEND(bool, told, false);
        if (gone && !told) LOG("your friend sank into the grinder: hidden while their game loads");
        told = gone;
        return gone;
    }
    float dx = h.x - g_grindHead.x, dy = h.y - g_grindHead.y, dz = h.z - g_grindHead.z;
    if (g_grindStill < 0 || dx * dx + dy * dy + dz * dz > 0.02f * 0.02f) g_grindHead = h, g_grindStill = now;
    bool done = now - g_lastRecv > 0.25 || now - g_grindStill > 0.4;
    if (!TEST_SWITCH("GRINDHIDE_OFF")) {
        done |= now - g_grindSince > 0.6 || g_grindTop - h.y > 0.4f || g_grindHidden;
        g_grindHidden = done;
    }
    PER_FRIEND(bool, told, false);
    if (done && !told) LOG("your friend is at the bottom of the grinder: hidden while their game loads");
    told = done;
    return done;
}
// 74: the ghost is a copy of a mirror body, and only a full one has the hand animators the fingers and gloves need
static PerFriend<bool> g_dogFullOf;
#define g_dogFull g_dogFullOf[g_who]  // the ghost we have was copied from a mirror body with hands
static void PrebuildHotdog(uint32_t myScene, double now) {
    if (!g_cfg.hotdog || !H.ok || g_dogFull || TEST_SWITCH("DOGEARLY_OFF")) return;
    PER_FRIEND(uint32_t, scene, 0);
    PER_FRIEND(double, since, 0);
    PER_FRIEND(double, next, 0);
    if (scene != myScene) scene = myScene, since = now, next = now + 2.0;  // the scene settles first
    if (now < next || now - since > 40.0) return;
    next = now + 12.0;  // a few looks per scene: each one lists the mirror bodies in the log
    if (!FindMirrorBody() || g_mirrorScore < 2) return;
    if (Alive(g_dog.go)) DestroyHotdog();  // a bare one: replaced
    if (!BuildHotdog()) return;
    g_dogFull = true;
    g_dogBuiltScene = g_dogTriedScene = myScene;
    SetActive(g_dog.go, false);
    g_dog.visible = false;
    LOG("hot dog built ahead from this scene's full mirror body (hidden): it has hands even where there's no such body");
}
// Where the friend is drawn: their last word, followed smoothly
static void FollowFriend(const Pose* const target[3], float dt) {
    if (TrackOn() && TrackPlay(g_track, g_time.frames)) {  // 54: shown in between their packets, at an even pace
        TrackEven(g_track, g_track.play, g_smooth);
        g_smoothInit = true;
        return;
    }
    PER_FRIEND(Vec3, was, Vec3{});  // their head as last told
    const Pose& h = *target[0];
    float dx = h.px - was.x, dy = h.py - was.y, dz = h.pz - was.z;
    was = {h.px, h.py, h.pz};
    if (g_smoothInit && dx * dx + dy * dy + dz * dz > 0.75f * 0.75f && !TEST_SWITCH("HOPSNAP_OFF")) g_smoothInit = false;
    float t = 1.0f - expf(-dt * 20.0f);
    for (int i = 0; i < 3; i++) g_smooth[i] = g_smoothInit ? Lerp(g_smooth[i], *target[i], t) : *target[i];
    g_smoothInit = true;
}
static float GhostLift() {
    float lift = (g_remote.flags & 4) ? g_ghostLift : 0.f;
    double since = NowSec() - g_arriveAt;
    if (g_arriveAt > 0 && since < kArriveTime) lift += g_arriveFrom * (float)(1.0 - since / kArriveTime);
    return lift;
}

// What isn't out of the dispenser yet waits just inside its opening
static void PressBones(double now) {
    if (!Pressing(now)) return;
    Il2CppObject* t[4] = {g_dog.skelBones[0], g_dog.skelBones[1], g_dog.skelBones[2], g_dog.head};
    Quat rot[4];
    Vec3 at[4];
    for (int i = 0; i < 4; i++) if (Alive(t[i])) at[i] = GetPos(t[i]), rot[i] = GetRot(t[i]);
    if (PressLinks()) {
        float k;
        const float go = PressGoes(now, &k), hu = g_dog.halfUp * g_dog.scale, gap = hu > 0.1f && hu < 0.4f ? 2 * hu : 0.4f;
        for (int i = 0; i < 4; i++) {
            if (!Alive(t[i])) continue;
            const float y = PressLinkY(i, k, gap), low = y < -0.3f ? fminf(1.f, -0.3f - y) : 0;  // what hangs sways a little
            const Vec3 s = {g_pressMouth.x + 0.02f * low * sinf((float)now * 5), g_pressMouth.y + y, g_pressMouth.z + 0.02f * low * sinf((float)now * 3.7f)};
            // 0.70 what's still inside wobbles, NoisyRotation: 10 degrees at most, 4 times a second
            static const bool calm = TEST_SWITCH("PRESSWHOLE_OFF");
            const float in = calm || k >= kPressFrom[i + 1] ? 0.f : (1 - go) * 0.0873f, a = in * sinf((float)now * 12.f + i), b = in * sinf((float)now * 9.1f + 2.f * i);
            const Quat r = in > 0 ? QMul(rot[i], {a * 0.5f, 0, b * 0.5f, 1}) : rot[i];
            SetPosRot(t[i], {s.x + (at[i].x - s.x) * go, s.y + (at[i].y - s.y) * go, s.z + (at[i].z - s.z) * go}, r);
        }
        return;
    }
    for (int i = 0; i < 4; i++) if (Alive(t[i])) SetPosRot(t[i], {at[i].x, PressInside(at[i].y), at[i].z}, rot[i]);
}

// 54: before every step of the game's physics: where the head is at that moment
static bool DogSteps() { return NowSec() - g_time.stepped < 0.1 && !TEST_SWITCH("DOGSTEP_OFF"); }
// 54: a snap turn arrives in one packet and would swing the body round within three steps
static float WrapPi(float a) { return a - 6.2831853f * floorf((a + 3.14159265f) / 6.2831853f); }
static void SoftSnap(Vec3& fwd, Quat& headBoneRot, float step) {
    PER_FRIEND(float, yaw, 0);
    PER_FRIEND(float, left, 0);
    PER_FRIEND(double, at, -1);
    const float to = atan2f(fwd.x, fwd.z), by = WrapPi(to - yaw);
    const bool fresh = at < 0 || g_time.stepAt < at || g_time.stepAt - at > 0.1;
    yaw = to, at = g_time.stepAt;
    if (fresh) left = 0;
    else if (fabsf(by) > 13.f * step) left = WrapPi(left + by);  // 745 degrees a second: no head turns that fast
    left *= expf(-step / 0.07f);
    if (fabsf(left) < 0.002f) return;
    Quat c = YawQuat(-left);
    fwd = QRot(c, fwd), headBoneRot = QMul(c, headBoneRot);
}
static void HeldStep(double at, float step);  // heldforce.inc
static void HandBodyStep(double at, float step);  // handbody.inc
static void PartStep(double at, float step);  // partstate.inc
static void BodyStep(double at, float step);
static void DogStep(double at, float step) {
    g_time.stepAt = at, g_time.step = step, g_time.stepped = NowSec(), g_time.count++;
    HandBodyStep(at, step);
    HeldStep(at, step);  // 120: before the body, which is steered only sometimes
    EachFriend([&] {
        PartStep(at, step);  // 120: your open barrel in their hand
        BodyStep(at, step);
    });
}
static void BodyStep(double at, float step) {
    if (!g_dog.physics || !g_dog.visible || g_dog.needsPlace || g_dog.still || !g_smoothInit || !(step > 0) ||
        TEST_SWITCH("DOGSTEP_OFF") || !Alive(g_dog.go) || !Alive(g_dog.rbHead))
        return;
    Pose p[3] = {g_smooth[0], g_smooth[1], g_smooth[2]};
    float scale = g_time.mScale && MethodPtr(g_time.mScale) ? CallF(g_time.mScale) : 1.f;
    if (TrackOn() && g_track.pace >= 0 && scale > 0.01f) {
        double ahead = (at - g_time.frameAt) / scale;
        TrackEven(g_track, g_track.play + (ahead < -0.05 ? -0.05 : ahead > 0.1 ? 0.1 : ahead), p);
    }
    p[0].py += GhostLift();
    Vec3 headPt, fwd;
    Quat rootRot, headBoneRot;
    DogHead(p[0], headPt, fwd, rootRot, headBoneRot);
    Vec3 cur = ((Vec3(*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mRbGetPos))(g_dog.rbHead, H.mRbGetPos);
    Vec3 far = VAdd(cur, headPt, -1.f);
    if (VDot(far, far) > 0.75f * 0.75f) return;  // a hop: DriveHotdog places the whole body
    if (!TEST_SWITCH("SNAPSOFT_OFF")) SoftSnap(fwd, headBoneRot, step);
    SteerDog(headPt, fwd, headBoneRot, step);
}
static void (*orig_LocoFixed)(void*, const MethodInfo*) = nullptr;
static void hk_LocoFixed(void* self, const MethodInfo* mi) {
    if (orig_LocoFixed) orig_LocoFixed(self, mi);
    if (!U.ready || !g_time.mTime || !g_time.mFixed || !MethodPtr(g_time.mTime) || !MethodPtr(g_time.mFixed)) return;
    double at = ((double (*)(const MethodInfo*))MethodPtr(g_time.mTime))(g_time.mTime);  // in here: the step's own
    if (at == g_time.stepAt) return;
    DogStep(at, CallF(g_time.mFixed));
}
static void InstallDogStep() {
    Il2CppClass* K = FindClass("Footlong", "LocomotionController");
    const MethodInfo* m = K ? FindMethod(K, "FixedUpdate", 0) : nullptr;
    bool ok = m && MethodPtr(m);
    if (ok) SwapMethodPtr(m, (void*)hk_LocoFixed, (void**)&orig_LocoFixed);
    LOG("your friend's body moves with the game's physics steps: %s (54)", ok ? "available" : "not found, once a frame as before");
}

// Now and then, how evenly the body goes along as it's drawn (HoldBodyUp said how the physics had it)
static void DogSeen(float dt) {
    PER_FRIEND_N(Vec3, 4, was);
    PER_FRIEND_N(Vec3, 4, v);
    PER_FRIEND_N(float, 4, sum);
    PER_FRIEND(float, secs, 0);
    PER_FRIEND(int, n, 0);
    PER_FRIEND(bool, have, false);
    static int logs = 0;
    PER_FRIEND_N(int, 3, begun);
    int &none = begun[0], &one = begun[1], &more = begun[2];
    dt = g_time.real;  // 0.68: by the mod's own clock, which is up to 2 ms off from picture to picture, it mostly measured that clock
    if (!(dt > 1e-4f) || !H.ok) return;
    Il2CppObject* t[4] = {g_dog.skelBones[0], g_dog.skelBones[1], g_dog.skelBones[2], g_dog.head};
    float j[4], fast = 0;
    for (int i = 0; i < 4; i++) {
        if (!Alive(t[i])) return;
        Vec3 p = GetPos(t[i]), now = {(p.x - was[i].x) / dt, 0, (p.z - was[i].z) / dt};
        j[i] = sqrtf((now.x - v[i].x) * (now.x - v[i].x) + (now.z - v[i].z) * (now.z - v[i].z));
        was[i] = p, v[i] = now;
        fast = now.x * now.x + now.z * now.z;
    }
    if (!have || fast < 0.36f || fast > 36.f) {
        have = true;
        return;
    }
    if (!secs) none = g_time.none, one = g_time.one, more = g_time.more;
    for (int i = 0; i < 4; i++) sum[i] += j[i] < 5.f ? j[i] : 5.f;
    n++, secs += dt;
    if (secs < 10.f) return;
    if (LogMore(logs, 12)) LOG("your friend's body while they walk, as drawn: from picture to picture its speed changes by %.1f (head), %.1f (upper), "
        "%.1f (middle), %.1f (lowest) cm/s; frames with no physics step %d, one %d, two %d; shown %.0f ms behind their packets (54)",
        sum[3] / n * 100, sum[2] / n * 100, sum[1] / n * 100, sum[0] / n * 100, g_time.none - none, g_time.one - one,
        g_time.more - more, g_track.pace >= 0 ? g_track.delay * 1000 : -1.0);
    sum[0] = sum[1] = sum[2] = sum[3] = secs = 0, n = 0;
}
static bool BurstHides();  // burst.inc
// The friend is in this place and not drawn: what they hold and wear isn't either, or it would hang in the air
static PerFriend<bool> g_friendHiddenOf;
#define g_friendHidden g_friendHiddenOf[g_who]
static void FriendHidden(bool on) {
    static const bool off = TEST_SWITCH("GEARHIDE_OFF");
    if (off || on == g_friendHidden) return;
    g_friendHidden = on;
    static int logs = 0;
    if (LogMore(logs, 40)) LOG("your friend %s, and what they carry with them (W2)", on ? "isn't drawn just now" : "is drawn again");
}
static bool BodyShown() { return (Alive(g_dog.go) && g_dog.visible) || (g_ghostVisible && Alive(g_ghost[PART_HEAD].go)); }
static Il2CppObject* BodyHead() {  // the hot dog's head bone, or the cyan sphere
    if (Alive(g_dog.go) && g_dog.visible) return g_dog.head;
    if (!g_ghostVisible || !Alive(g_ghost[PART_HEAD].go)) return nullptr;
    return g_ghost[PART_HEAD].tr;
}
static void UpdateGhost(uint32_t myScene, float dt) {
    bool fresh = g_haveRemote && NowSec() - g_lastRecv < 3.0;
    bool sameScene = fresh && g_remote.sceneHash == myScene;
    if (!sameScene) g_arriveIn = false, g_pressAt = -1, g_gnaw = Gnaw();
    // their first two frames here: whether they come out of the dispenser is seen after this, in WorldFrame
    PER_FRIEND(int, seen, 0);
    seen = sameScene ? std::min(seen + 1, 9) : 0;
    if (!sameScene || seen < 3 || AtScoreboard() || BurstHides() || FriendDownHere() || FriendDoneGrinding(NowSec()) || FriendInDispenser(NowSec())) {  // nobody stands in front of the scoreboard
        FriendHidden(sameScene && !AtScoreboard());
        if (!sameScene) PrebuildHotdog(myScene, NowSec());
        ShowGhost(false);
        ShowHotdog(false);
        g_smoothInit = false;
        return;
    }
    FriendHidden(false);
    const Pose* target[3] = {&g_remote.head, &g_remote.left, &g_remote.right};
    FollowFriend(target, dt);
    const bool pressed = PressOut(g_smooth, NowSec()) || GnawOut(g_smooth, NowSec());
    PER_FRIEND(bool, wasPressed, false);
    if (wasPressed && !pressed) g_smoothInit = false;  // from here on they're followed again
    wasPressed = pressed;
    float lift = GhostLift();
    Pose shown[3] = {g_smooth[0], g_smooth[1], g_smooth[2]};
    for (Pose& s : shown) s.py += lift;
    GlueBegin(shown);
    LeverHands(shown, dt);  // a hand on a lever sits on it exactly
    HandBodyShow(shown, dt);  // an empty one is where its body is
    GlueAgain(shown);
    HeldHands(shown, dt);   // on what they hold, wherever that was pushed to: 120
    PartHands(shown, dt);   // on a part of a gun, on a pin: too
    LidHands(shown, dt);    // on a container's lid or latch: too

    // Hot dog style: build once (retry once per scene until a mirror body is found)
    if (g_cfg.hotdog && H.ok) {
        // A new scene: build the hot dog again from this scene's mirror body
        if (Alive(g_dog.go) && g_dogBuiltScene != myScene && g_dogTriedScene != myScene) {
            // only from a full one
            if (FindMirrorBody() && g_mirrorScore >= 2) {
                LOG("new scene: rebuilding the hot dog from this scene's mirror body");
                g_dogFull = false;
                DestroyHotdog();
            } else {
                g_dogTriedScene = myScene;  // no full mirror body here: keep the one we have
                g_dogBuiltScene = myScene;
            }
        }
        if (!Alive(g_dog.go) && g_dogTriedScene != myScene) {
            g_dogTriedScene = myScene;
            if (BuildHotdog()) g_dogBuiltScene = myScene, g_dogFull = g_mirrorScore >= 2;
        }
        if (Alive(g_dog.go)) {
            ShowGhost(false);
            ShowHotdog(true);
            if (g_remote.headUp <= 0) {
                g_dogFloor = NAN;
            } else {  // smoothed: stairs
                float y = g_remote.head.py - g_remote.headUp, d = fabsf(y - g_dogFloor);
                g_dogFloor = d < 1.f ? g_dogFloor + (y - g_dogFloor) * (1.f - expf(-dt * 12.f)) : y;
                PER_FRIEND(float, told, -9);
                PER_FRIEND(double, at, -1e9);
                if (fabsf(g_remote.headUp - told) > 0.3f && NowSec() - at > 20.0) {
                    LOG("your friend's head is %.2f m above their floor; the body is %.2f m long", g_remote.headUp, g_dog.headInRoot.y);
                    told = g_remote.headUp, at = NowSec();
                }
            }
            g_dogGrinds = (g_remote.flags & 4) || pressed;  // both: straight, held still, and the floor doesn't matter
            static Fingers now[2];
            g_fingersEven = FingersLook(g_track.play, now);
            DriveHotdog(shown[0], shown[1], shown[2], g_fingersEven ? now : g_remote.fingers, dt);
            return;
        }
    }

    // Cyan style (also the fallback)
    if (!GhostAlive() && !BuildGhost()) return;
    ShowGhost(true);
    for (int i = 0; i < 3; i++) {
        const Pose& p = g_smooth[i];
        SetPosRot(g_ghost[i].tr, {p.px, p.py, p.pz}, {p.qx, p.qy, p.qz, p.qw});
    }
    // Body capsule hangs below the head, upright, yaw only
    const Pose& h = g_smooth[0];
    float yaw = atan2f(2.f * (h.qw * h.qy + h.qx * h.qz), 1.f - 2.f * (h.qy * h.qy + h.qx * h.qx));
    Quat body = {0.f, sinf(yaw * 0.5f), 0.f, cosf(yaw * 0.5f)};
    SetPosRot(g_ghost[PART_BODY].tr, {h.px, h.py - 0.55f, h.pz}, body);
}

static bool HostLetsStorage();  // hostset.inc
static void NoticeSay(const std::string& text, double seconds);  // notice.inc
static void NoticeSound();
static void NoticeAway(int seat, bool banned);
static void NoticeLeft(int number);
#include "sync.inc"
static uint32_t SessionsHere() {
    uint32_t all = 0;
    EachFriend([&] { if (FriendHere()) all += E.peerSession; });
    return all;
}
static bool StillThere(int slot, uint32_t session) {
    Who who(slot);
    return session && FriendHere() && E.peerSession == session;
}
static bool SlotHere(int slot) {
    Who who(slot);
    return FriendHere();
}
#include "menutext.inc"  // the texts of the menus, and how to change them
#include "items.inc"
#include "netitems.inc"
#include "shareditems.inc"
#include "looseloot.inc"  // 106: the level's loot nobody has taken
#include "world.inc"
#include "fx.inc"
#include "burst.inc"  // 127: a player who dies bursts like a Sosig
#include "wounds.inc"
#include "loading.inc"
#include "grenades.inc"
#include "actions.inc"
#include "partner.inc"  // 120: your hand on the friend's gun, asking for something to be done to it
#include "touchrule.inc"  // 120, 121: what touches a part of a gun, and how fast a hand came
#include "partmag.inc"  // 120: its magazine, out and in
#include "magpalm.inc"  // 121: two magazines in one hand
#include "clips.inc"  // 116, 120: a stripper clip into the friend's rifle, and its rounds pushed in
#include "partattach.inc"  // 120: attachments onto the friend's gun, and off
#include "partrack.inc"  // 120: the friend's break action pushed shut, their slide racked
#include "rackkick.inc"  // 120: the shove of a racked slide, seen at once
#include "partbolt.inc"  // 120: the bolt of the friend's bolt action
#include "rackrounds.inc"  // 120: the rounds on their slide or bolt, moved and thrown out at once
#include "loadhand.inc"  // 120: your hand goes along with your last round into their gun
#include "partturn.inc"  // 120: a suppressor on the friend's gun, turned by your hand
#include "partmore.inc"  // 120: the cylinder of the friend's revolver
#include "insides.inc"  // 120: what the slide or bolt under your hand moves inside their gun
#include "partsound.inc"  // 120: ...and how it sounds and feels, at once
#include "slaps.inc"  // 120: a shell release, a cocking handle, an ejector rod, slapped
#include "speedload.inc"  // 120: a speedloader into the friend's revolver
#include "shareforce.inc"  // 120: both players' hands pull at one thing
#include "partgrip.inc"  // 120: your hand on a grip of the friend's gun
#include "puppet.inc"  // 120: the friend's hand on your gun as a real hand of the game
#include "gamegrip.inc"  // 120, 121: the game itself says where your hand goes on a friend's gun; their magazine in the well of your copy
#include "magknock.inc"  // 121: a tapped magazine latch, by the game's own well
#include "partstate.inc"  // 120: how every moving part of a gun stands, the same for both
#include "partroll.inc"  // 120: your hand on the block behind the barrel of their single-shot rifle
#include "partlook.inc"  // 120: your hand on their stock or folding sight, seen at once
#include "lids.inc"  // W1: container lids, their latches and handles
#include "props.inc"  // 135: what blows up when it's shot
#include "avatar.inc"
#include "economy.inc"
#include "clearall.inc"  // 163: the Clear buttons in a sandbox, for everybody
#include "earlysave.inc"  // 164: the host's save before the joiner's Hub is built
#include "grids.inc"
#include "bags.inc"
#include "stores.inc"
#include "boxes.inc"   // 105: the ammo boxes lying in the level
#include "gifts.inc"   // the presents in the Hub
#include "weenies.inc"
#include "sosigs.inc"  // 73, 98, 107: stumbling, getting up, whom they are after
#include "fight.inc"  // what a fight did to each Sosig, for the log
#include "capsules.inc"  // 152: a power-up capsule bursts for both
#include "relays.inc"  // the relay boxes' sockets
#include "chipr.inc"  // the vending machines' chip slots, ChipR
#include "mapr.inc"  // 15: the friend's exploration and icon on your map
#include "scanr.inc"  // 15: the friend's Scanr screen
#include "spawns.inc"
#include "menus.inc"  // 94-96: the Hub's menus
#include "deadwait.inc"  // L1: whoever dies waits in the Hub
#include "leavers.inc"  // 143: whoever leaves bursts, and drops what they carry
#include "crowdlevel.inc"  // 22: more enemies and loot with more players
#include "sosigguns.inc"  // S1-S3: what Sosigs shoot and hold
#include "sosigacts.inc"  // S2: fear, searching, reloading, talking
#include "meet.inc"  // 20: finding each other by code, without Tailscale
#include "lobby.inc"  // 129, 128: public lobbies, who's who
#include "guests.inc"  // who comes in: a lasting id, and the banned ones
#include "hostset.inc"  // 134: what the host lets others do
#include "belts.inc"  // 134: taking things from each other's belts and vests
#include "names.inc"  // 128: names above heads
#include "voice.inc"  // 157: voice chat, and the radio
#include "shotwall.inc"  // 28: a friend's shot behind walls
#include "playerwounds.inc"  // what hurts a player is seen on their body
#include "coopmenu.inc"  // 20: Co-op in the main menu
#include "wristcode.inc"  // 20: the code on your wrist, behind the game's version
#include "wristlobby.inc"  // 139: who's in your lobby and where, on your wrist
#include "pvpgore.inc"  // 138: what you do to a friend is drawn at once, as on a Sosig
#include "realbody.inc"  // 133: the friend's body has weight, weapons meet it as they meet a Sosig
#include "pvp.inc"  // 17: players can hurt each other, if both want it
#include "sosiggrip.inc"  // 133: your hand sits on a friend as on a Sosig
#include "touch.inc"  // your hands on your friend: they stop at them, and hold on
#include "palmpush.inc"  // 133: your open hand presses on what your friend holds
#include "headgive.inc"  // 133: a friend's head gives a little
#include "corpse.inc"  // 167: whoever dies falls as a real Sosig, and then bursts
#include "bubbles.inc"  // 168: what is slung on a back, and the bubbles of rigs and belts
#include "punch.inc"  // 166: fists
#include "pausemenu.inc"  // 130: Co-op in the pause menu, where the wrist menu has none
#include "notice.inc"  // short lines of text in view: who came, left, went elsewhere
#include "friends.inc"  // 170: friends, and joining them
#include "slots.inc"  // 134: things into each other's pockets
#include "home.inc"  // 177: what a guest wears from home goes home with them
#include "mirror.inc"  // 178: friends in the Hub's mirror
#include "leaks.inc"  // 176: machines broken by nanites, the gate at a level's end
#include "update.inc"  // 172: the mod keeps itself up to date
#include "wristcoop.inc"  // 141: Co-op on the wrist menu
#include "headradio.inc"  // 157: the radio at the right side of your head, by the trigger
#include "voicewrist.inc"  // 157: the microphone and the radio on the wrist menu, the sign above names
#include "healthbar.inc"  // 158: a friend's health, beside their head
#include "warm.inc"  // 170: looked up in the main menu, so that a lobby can begin in the middle of a game
#include "hooks.inc"

// A feature that couldn't find its part of the game turns itself off
static std::string FeaturesOff() {
    struct { bool tried, ok; const char* name; } all[] = {
        {R.tried, R.ok, "runs and levels"}, {MN.tried && MenusOn(), MN.ok, "the Hub's menus"},
        {IT.tried, IT.ok, "items in hands"}, {NA.tried, NA.ok, "shared items"},
        {R.tried, S.enemyOk, "enemies"}, {R.tried && S.enemyOk, S.mindOk, "enemies' stumbling, getting up and targets"}, {R.tried && S.enemyOk, S.partOk, "damage to one part of an enemy"}, {FX.tried, FX.soundOk, "sounds"}, {SH.tried, SH.ok, "shops"},
        {AC.tried, AC.hingeOk, "break actions"}, {TB.tried, TB.ok, "loot tubes"}, {BL.tried, BL.ok, "blades stuck in enemies"}, {BL.tried, BL.takeOk, "taking over a blade in an enemy"},
        {WD.tried, WD.ok && S.mHitVfx, "the friend's melee splashes"}, {WD.tried, WD.mBleedAt != nullptr, "where an enemy bleeds"}, {PW.tried, PW.ok, "wounds on players"}, {R.tried, H.ok, "the hot dog body"},
        {MN.tried && MenusOn() && MN.ok, MN.sandboxOk && !g_mn.lacks, "the Hub's sandbox and challenge terminals"}, {MN.tried && MenusOn() && MN.ok, MN.blankOk, "no class at the start"},
        {MN.tried && MenusOn() && MN.ok, MN.offGrPlayer != 0, "a class paid only once"},
        {NA.tried && g_cfg.shareItems, NG.k[ND_HAND].type && IT.offHoldInteractable, "a grenade's pin in the hand"},
        {NA.tried && g_cfg.shareItems, LD.ok && NA.chambersOk, "rounds into each other's guns"}, {NA.tried, NA.bunchType != nullptr, "bunches put away whole"},
        {FX.tried, !SuppressMissing(), "suppressed shots for the enemies"}, {HL.tried && !TEST_SWITCH("HOLDERS_OFF"), !HoldersMissing(), "rounds in clips and speedloaders"},
        {SQ.tried, SQ.shots, "enemies' shots"}, {SQ.tried, SQ.arms, "enemies' weapons"},
        {TP.tried, !TippyDeadMissing(), "tippy machines looking again"}, {SH.tried && SH.ok, IB.ok, "the tags of the boxes lying about"}};
    std::string out;
    for (auto& f : all)
        if (f.tried && !f.ok) out += (out.empty() ? "" : ", ") + std::string(f.name);
    return out;
}
static void WarnOff(double now) {
    static double first = 0, said = -1e9;
    if (!first) first = now;
    if (now - first < 5.0 || now - said < 60.0) return;
    said = now;
    std::string off = FeaturesOff();
    if (!off.empty()) LOG("WARNING: NOT SHARED, turned off because something wasn't found: %s", off.c_str());
}

// ==== frame + seed ====

static bool g_started = false, g_broken = false;

// A number for this game session, so the friend notices a restart
static uint32_t NewSession() {
    uint32_t v = 0;
    if (!NetRandom(&v, sizeof(v))) {  // not secret: only has to differ from the last one
        timespec ts;
        clock_gettime(CLOCK_REALTIME, &ts);
        v = (uint32_t)ts.tv_nsec ^ ((uint32_t)ts.tv_sec << 8);
    }
    return v ? v : 1;
}

static void ForgetFriend();
static bool MeetWayGone(int seat);  // meet.inc
static void StoodStill(double now) {  // a picture that took seconds (a level load): what came meanwhile hasn't been read yet, so nobody was silent
    static double was = 0;
    const double gap = was ? now - was - 0.1 : 0;
    was = now;
    if (gap < 1.0 || gap > 120 || !PieceOn("LOADWAIT_OFF")) return;
    for (auto& r : g_link.rows) if (r.state == ROW_LIVE) r.lastRx = fmin(now, r.lastRx + gap);
    for (int s = 1; s < kMaxPlayers; s++) if (g_lastRecvOf[s] > 0) g_lastRecvOf[s] = fmin(now, g_lastRecvOf[s] + gap);
    if (g_heardInAt > 0) g_heardInAt = fmin(now, g_heardInAt + gap);
    static int logs = 0;
    if (LogMore(logs, 20)) LOG("this game stood still for %.1f s: nobody counts as silent for that (22)", gap);
}
// Nothing from the friend for a long time: forget them, so nothing piles up
static void DropLostFriend() {
    // Their first event can be here before their first position
    PER_FRIEND(double, alone, NowSec());
    double now = NowSec();
    if (!g_haveRemote && !E.peerSession) alone = now;
    const double silent = now - (g_haveRemote ? g_lastRecv : alone);
    const bool wayGone = silent >= 10.0 && IsHost() && MeetWayGone(g_who) && !TEST_SWITCH("WAYGONE_OFF");
    if (silent < 90.0 && !wayGone) return;
    alone = now;
    if (wayGone) LOG("player %d's game doesn't answer any more, %.0f s after their last word: they're gone (143)", TheirNumber() + 1, silent);
    else LOG("your friend has been gone for a while; waiting for them to come back");
    ForgetFriend();
}
static void HomeWorn();  // home.inc
static void ForgetFriend() {  // the one of g_who
    HomeWorn();
    LeaverGoes();
    const uint8_t others = g_inLobby & ~(1 << g_who);
    const bool all = !others || FromHost();  // a joiner without the host has nobody
    g_haveRemote = g_haveRemoteItems = false;
    g_inLobby = others;
    g_heardIn &= others;  // until the host's next word
    if (all) g_havePeer = false;
    if (IsHost() || FromHost()) NetForget(g_link, g_who);  // the joiner knocks again; the host waits for a knock
    const uint32_t epoch = E.epoch;
    const uint8_t salt = E.salt;
    E = EvState();
    E.epoch = epoch + 1;
    E.salt = salt;
    if (all) g_mySession = NewSession();  // when they come back they take this for another game, and all is told anew
    else E.salt++;                        // ...for them alone: the others go on as they are
    if (all) g_hostSpawns.clear(), g_follow = Follow();
    NetFriendGone(all);
    LeaverForget();
}

// Who hosts from now on, chosen in the main menu (meet.inc)
static void CoopRole(int mode) {
    RunNewRole();
    EconomyNewRole();
    // Items and enemies are numbered by whoever hosts or joins: the old numbers would be taken for the new friend's
    g_goneIds.clear();
    g_msgQueue.clear();
    g_netLevel = g_enemyLevelKey = g_weenieKey = 0;
    g_armLevel = g_lidLevel = g_looseLevel = 0;  // back in the same place, these would take it for the visit before
    g_armWords.clear();
    g_mn.haveHost = false, memset(g_mn.haveTheirs, 0, sizeof(g_mn.haveTheirs));
    g_cfg.mode = (Config::Mode)mode;
    g_roleStage = mode == Config::HOST && !g_atTitle && !TEST_SWITCH("STAGED_OFF") ? -1 : 99;
    g_meetNet = true;
    g_netReady = true;
    NetInit(true);
    g_heardIn = g_inLobby = 0;
    EachFriend([] { ForgetFriend(); });
    LOG("co-op: %s from now on ", mode == Config::HOST ? "you host" : mode == Config::JOIN ? "you join" : "off");
    if (mode != Config::OFF && g_sock < 0) OpenSocket();
}

// ==== the settings file ====

struct CfgLine {
    const char* key;
    const char* comment;
    std::string value;
};
static std::string Fmt(const char* f, double a, double b = 0, double c = 0) {
    char t[96];
    snprintf(t, sizeof(t), f, a, b, c);
    return t;
}
static const char kGhostDownSays[] = "# ghost_down: -0.2..0.3, how far (m) your friend's hot dog hangs below their real head (usually 0.08)\n";
static const char kHandBodySays[] = "# hand_body: 1 = your friend's empty hands are solid: they push things and stop at them (usually 1), 0 = only drawn\n";
static void SettingsNow(std::vector<CfgLine>& v) {
    auto flag = [](bool b) { return std::string(b ? "1" : "0"); };
    v = {
        {"sync_seed", "# sync_seed: 1 = a run the joining player starts gets the seed of the run the host is in\n",
         flag(g_cfg.syncSeed)},
        {"color", "# color: your friend's ghost color as r,g,b from 0 to 1 (cyan style)\n",
         Fmt("%.2f,%.2f,%.2f", g_cfg.color[0], g_cfg.color[1], g_cfg.color[2])},
        {"ghost_style", "# ghost_style: hotdog (the game's own hot dog body) or cyan (simple shapes)\n",
         g_cfg.hotdog ? "hotdog" : "cyan"},
        {"ghost_body",
         "# ghost_body: 2 = your friend's body flops like the one in the mirrors, and lands on the floor,\n"
         "# 1 = it hangs straight and swings a little, 0 = stiff\n",
         Fmt("%.0f", g_cfg.physics)},
        {"sync_vendo", "# sync_vendo: 1 = the vending machines show the same for both of you\n",
         flag(g_cfg.syncVendo)},
        {"sync_weather", "# sync_weather: 1 = time storms, gravity storms and slowed time are the same for both of you\n",
         flag(g_cfg.syncWeather)},
        {"ghost_bend", "# ghost_bend: 1 = the body gets shorter and bows when they crouch, 0 = always straight\n",
         flag(g_cfg.bodyBend)},
        {"ghost_walls", "# ghost_walls: 1 = your friend's body doesn't go through walls and tables near you\n",
         flag(g_cfg.bodyCollide)},
        {"ghost_mirror", "# ghost_mirror: 1 = your friend's body moves as yours does in the mirror, 0 = as before 0.45.0\n", flag(g_cfg.mirrorBody)},
        {"ghost_solid",
         "# ghost_solid: 1 = you and your friend are solid: your bodies push loose things and are pushed by what\n"
         "# the other one holds, 0 = only drawn\n",
         flag(g_cfg.ghostSolid)},
        {"ghost_head_tilt",
         "# ghost_head_tilt: 0..1, how much of the head's up/down tilt the hot dog copies\n"
         "# (full tilt bends the hanging body backwards)\n",
         Fmt("%.2f", g_cfg.headTilt)},
        {"ghost_back",
         "# ghost_back: 0..0.4, how far (m) your friend's hot dog stands behind their head,\n"
         "# so what they hold is easier to see (their hands stay where they are)\n",
         Fmt("%.2f", g_cfg.bodyBack)},
        {"ghost_down", kGhostDownSays, Fmt("%.2f", g_cfg.bodyDown)},
        {"sync_ai", "# sync_ai: 1 = enemies see and attack your friend's ghost (in both games)\n", flag(g_cfg.syncAI)},
        {"sync_enemies", "# sync_enemies: 1 = shared enemy damage, deaths, lost limbs and positions\n",
         flag(g_cfg.syncEnemies)},
        {"sync_parts",
         "# sync_parts: 1 = a standing enemy's head, body and legs move like the host's when near one\n"
         "# of you (punches, shots, hands); 0 = only fallen and dead ones (the host decides)\n",
         flag(g_cfg.syncLimbs)},
        {"follow_levels",
         "# follow_levels: 1 = when one of you starts a run, leaves a level or goes on to the next,\n"
         "# the other follows\n",
         flag(g_cfg.followLevels)},
        {"wait_in_hub",
         "# wait_in_hub: 1 = whoever dies in a run, or joins while one is going, waits in the Hub and may go in from the next level on;\n"
         "# 0 (in either game) = when one of you dies, both do\n",
         flag(g_cfg.waitInHub)},
        {"enemy_drift", "# enemy_drift: joiner pulls an enemy back to the host's position if it's this many m off\n",
         Fmt("%.1f", g_cfg.enemyDrift)},
        {"damage_from",
         "# damage_from: player = share only damage you deal (both games already simulate\n"
         "# enemies hurting each other); all = share every hit (try it if hits don't carry over)\n",
         g_cfg.damageAll ? "all" : "player"},
        {"show_items", "# show_items: 1 = show what your friend is holding in the ghost's hands\n", flag(g_cfg.showItems)},
        {"item_sounds", "# item_sounds: 1 = hear your friend's gunshots and other held-item sounds\n",
         flag(g_cfg.shareSounds)},
        {"share_items",
         "# share_items: 1 = items are shared for real: hand them over, take turns (0 = you only see\n"
         "# look-alikes of your friend's items)\n",
         flag(g_cfg.shareItems)},
        {"puppet_hands",
         "# puppet_hands: 1 = your friend's hand on your gun is a real hand of the game: it aims, takes the\n"
         "# magazine out, moves the safety as your own would, 0 = as up to 0.45 (counts after a restart)\n",
         flag(g_cfg.puppetHands)},
        {"held_force",
         "# held_force: 1 = what your friend holds gives way and pushes back like your own things,\n"
         "# 0 = it can't be moved by anything here (as up to 0.44)\n",
         flag(g_cfg.heldForce)},
        {"hand_body", kHandBodySays, flag(g_cfg.handBody)},
        {"share_economy",
         "# share_economy: 1 = you both use the host's money, resources, work orders, storage, stores and\n"
         "# upgrades. The joining player's own save is put aside and never written to; what they earn\n"
         "# belongs to the host's save (0 = everyone keeps their own)\n",
         flag(g_cfg.shareEconomy)},
    };
}

static bool HasSetting(const char* text, const char* key) {
    size_t kl = strlen(key);
    for (const char* p = text; p && *p; p = strchr(p, '\n'), p = p ? p + 1 : nullptr) {
        const char* q = p;
        while (*q == ' ' || *q == '\t') q++;
        if (strncmp(q, key, kl)) continue;
        q += kl;
        while (*q == ' ' || *q == '\t') q++;
        if (*q == '=') return true;
    }
    return false;
}

// The usual ghost_down was 0.04 and 0.06 once
static bool MoveGhostDown(std::string& text, const char* path) {
    if (text.find("(usually 0.08)") != std::string::npos) return false;
    const char* kOld = text.find("(usually 0.06)") != std::string::npos ? "ghost_down=0.06" : "ghost_down=0.04";
    size_t at = text.find(kOld), len = strlen(kOld);
    while (at != std::string::npos && at && text[at - 1] != '\n') at = text.find(kOld, at + 1);
    if (at == std::string::npos || text.size() >= 65536) return false;
    size_t end = at + len;
    if (end < text.size() && text[end] != '\n' && text[end] != '\r') return false;
    size_t from = at;  // the mod's own comment above it goes: the new one says the same and what's usual
    size_t line = at ? text.rfind('\n', at - 1) : std::string::npos;
    if (at) {
        size_t start = 0;
        if (line == at - 1) start = at >= 2 ? text.rfind('\n', at - 2) : std::string::npos, start = start == std::string::npos ? 0 : start + 1;
        if (!text.compare(start, 14, "# ghost_down: ")) from = start;
    }
    std::string moved = text.substr(0, from) + kGhostDownSays + "ghost_down=0.08" + text.substr(end);
    std::string tmp = std::string(path) + ".new";  // written beside it first: a crash can't leave half a file
    FILE* w = fopen(tmp.c_str(), "wb");
    if (!w) return false;
    bool ok = fwrite(moved.data(), 1, moved.size(), w) == moved.size();
    ok = fclose(w) == 0 && ok;
    if (!ok || rename(tmp.c_str(), path)) {
        remove(tmp.c_str());
        return false;
    }
    text = moved;
    return true;
}

// The same for hand_body, which was 0 once and is usually 1 now
static bool MoveHandBody(std::string& text, const char* path) {
    if (text.find("stop at them (usually 1)") != std::string::npos) return false;
    const char kOld[] = "hand_body=0", kSays[] = "# hand_body: ";
    size_t at = text.find(kOld);
    while (at != std::string::npos && at && text[at - 1] != '\n') at = text.find(kOld, at + 1);
    if (at == std::string::npos || text.size() >= 65536) return false;
    const size_t end = at + strlen(kOld);
    if (end < text.size() && text[end] != '\n' && text[end] != '\r') return false;
    size_t from = at;
    if (at >= 2) {
        size_t start = text.rfind('\n', at - 2);
        start = start == std::string::npos ? 0 : start + 1;
        if (!text.compare(start, strlen(kSays), kSays)) from = start;
    }
    std::string moved = text.substr(0, from) + kHandBodySays + "hand_body=1" + text.substr(end), tmp = std::string(path) + ".new";
    FILE* w = fopen(tmp.c_str(), "wb");
    if (!w) return false;
    bool ok = fwrite(moved.data(), 1, moved.size(), w) == moved.size();
    ok = fclose(w) == 0 && ok;
    if (!ok || rename(tmp.c_str(), path)) {
        remove(tmp.c_str());
        return false;
    }
    text = moved;
    return true;
}

// Reads h3coop.cfg
static void LoadSettingsFile(const char* path) {
    if (g_settingsLocked) {  // the file has to be there for SwitchWrite
        FILE* f = fopen(path, "rb");
        if (!f && (f = fopen(path, "wb"))) fputs("# What you switch in the game's menus is kept here. Nothing else in this file counts.\n", f);
        if (f) fclose(f);
        return;
    }
    if (TEST_SWITCH("GHOSTDOWN_OFF") && g_cfg.bodyDown == 0.08f) g_cfg.bodyDown = 0.06f;
    std::string text;
    bool exists = false;
    if (FILE* f = fopen(path, "rb")) {
        exists = true;
        char part[1024];
        size_t n;
        while (text.size() < 65536 && (n = fread(part, 1, sizeof(part), f)) > 0) text.append(part, n);
        fclose(f);
        if (!TEST_SWITCH("GHOSTDOWN_OFF") && MoveGhostDown(text, path)) LOG("ghost_down in %s was still an old usual one: it's 0.08 now, your friend's body hangs lower (42)", path);
        if (!TEST_SWITCH("HANDBODY_OFF") && MoveHandBody(text, path)) LOG("hand_body in %s was still 0.45's 0: it's 1 now, your friend's hands are solid (0.46)", path);
        ParseConfig(text.c_str(), path);
    }
    std::vector<CfgLine> all;
    SettingsNow(all);
    std::string add;
    int added = 0;
    for (auto& c : all)
        if (!exists || !HasSetting(text.c_str(), c.key)) {
            add += std::string(c.comment) + c.key + "=" + c.value + "\n";
            added++;
        }
    if (!added) return;
    if (!exists) add = "# H3Coop settings. Edit, save, then restart the game.\n" + add;
    else if (!text.empty() && text.back() != '\n') add = "\n" + add;
    FILE* w = fopen(path, "ab");
    if (!w) return;
    fwrite(add.data(), 1, add.size(), w);
    fclose(w);
    if (exists) LOG("added %d newer settings to %s", added, path);
    else LOG("wrote a settings file you can edit: %s", path);
}

static void SeedNetIds() {
    if (!TEST_SWITCH("IDSEED_OFF")) g_netNextId = (NewSession() & 0x0fffffff) | 1;
}
static void StartSession() {
    // Log file + optional config override in the game's persistent data folder
    if (U.mPersistentDataPath) {
        Il2CppString* s = ((Il2CppString * (*)(const MethodInfo*)) MethodPtr(U.mPersistentDataPath))(
            U.mPersistentDataPath);
        char dir[512];
        Utf16ToUtf8(s, dir, sizeof(dir));
        LOG("data folder: %s", dir);
        snprintf(g_dataDir, sizeof(g_dataDir), "%s", dir);
        char path[600];
        snprintf(path, sizeof(path), "%s/h3coop.log", dir);
        // keep the last start's log (a restart in the middle of a session lost its first part)
        char prev[620];
        snprintf(prev, sizeof(prev), "%s/h3coop.prev.log", dir);
        for (int i = 3; i > 1 && !TEST_SWITCH("PREVLOG_OFF"); i--) {  // and two more before it: h3coop.prev2.log, prev3
            char older[620], from[620];
            snprintf(older, sizeof(older), "%s/h3coop.prev%d.log", dir, i);
            snprintf(from, sizeof(from), i == 2 ? "%s/h3coop.prev.log" : "%s/h3coop.prev2.log", dir);
            if (access(from, F_OK) == 0) rename(from, older);
        }
        bool kept = !TEST_SWITCH("PREVLOG_OFF") && access(path, F_OK) == 0 && rename(path, prev) == 0;
        pthread_mutex_lock(&g_logLock);
        g_logFile = fopen(path, "w");
        if (g_logFile) {
            fwrite(g_earlyLog, 1, g_earlyLen, g_logFile);
            fflush(g_logFile);
        }
        pthread_mutex_unlock(&g_logLock);
        LOG("log: the last start's log %s; item lines up to %d at once, %d more every %d minutes and all again at a "
            "new level%s",
            kept ? "was kept as h3coop.prev.log" : "wasn't there to keep (or PREVLOG_OFF)", kNlogBudget, kNlogRefill,
            (int)(kNlogEvery / 60), TEST_SWITCH("NLOGBUDGET_OFF") ? " (NLOGBUDGET_OFF: 300 per level, as before)" : "");
        snprintf(path, sizeof(path), "%s/h3coop.cfg", dir);
        LOG("%s", H3COOP_KIND);
        LoadSettingsFile(path);
    }
    // another start of the game must not hand out the numbers of things still in use from the last one
    SeedNetIds();
    if (g_cfg.mode == Config::OFF) {
        LOG("co-op: off until you choose Host or Join in the main menu, under Co-op");
        return;
    }
    g_mySession = NewSession();  // before the first packet: 0 would be ignored by the friend
    OpenSocket();
}

typedef void (*PlayerUpdateFn)(Il2CppObject*, const MethodInfo*);
static PlayerUpdateFn orig_PlayerUpdate = nullptr;

// The main menu: no co-op there (the menu's mirror body has no gloves or clothes, and nothing there is worth syncing)
static bool InMainMenu(uint32_t scene) {
    static Il2CppObject* menuType = nullptr;
    static bool resolved = false;
    static uint32_t lastScene = 0xffffffffu;
    static double sceneStart = 0, lastCheck = 0;
    static bool menu = false;
    // Scenes that were looked at for the whole 8 seconds and aren't the menu
    static std::vector<uint32_t> others;
    static bool other = false;
    if (!resolved) {
        resolved = true;
        if (Il2CppClass* k = FindClass("Footlong", "MainMenuController")) {
            menuType = il2cpp_type_get_object(il2cpp_class_get_type(k));
            if (menuType) il2cpp_gchandle_new(menuType, false);
        }
        LOG("main menu detection: %s", menuType && H.mFindByType ? "on" : "unavailable");
    }
    if (!menuType || !H.mFindByType) return false;
    double now = NowSec();
    if (scene != lastScene) {
        lastScene = scene;
        sceneStart = now;
        lastCheck = -1e9;
        if (menu) LOG("left the main menu: co-op is on");
        menu = false;
        other = std::find(others.begin(), others.end(), scene) != others.end();
    }
    // look while the scene starts up (the menu's script can appear a little later)
    if (other) return false;
    if (now - sceneStart >= 8.0) {
        if (!menu && others.size() < 64) others.push_back(scene), other = true;
    } else if (now - lastCheck > 0.5) {
        lastCheck = now;
        void* arr = ((void* (*)(Il2CppObject*, int, int, const MethodInfo*))MethodPtr(H.mFindByType))(
            menuType, 0, 0, H.mFindByType);
        // once it's the menu, it stays the menu until the scene changes
        bool m = (arr && il2cpp_array_length(arr) > 0) || (menu && now - sceneStart > 0.01);
        if (m != menu) {
            menu = m;
            LOG(menu ? "main menu: co-op is paused here (it starts when you're in the hub or a level)"
                     : "left the main menu: co-op is on");
        }
    }
    return menu;
}

static void DrainSocket() {
    if (g_sock < 0) return;
    for (int i = 0; i < 256; i++) {
        char buf[2048];
        if (recvfrom(g_sock, buf, sizeof(buf), 0, nullptr, nullptr) < 0) break;
    }
}

// Every 15 s, one line beside "frames:"
static const MethodInfo* g_gcCountMi = nullptr;  // System.GC.CollectionCount(int), found at the start
static int g_gcLast = -1;
static int GcCount() {
    if (!g_gcCountMi || !MethodPtr(g_gcCountMi)) return -1;
    return ((int32_t(*)(int32_t, const MethodInfo*))MethodPtr(g_gcCountMi))(0, g_gcCountMi);
}
struct FrameRefresh { double period; int late, missed, expected; };
// The refresh is the most common frame time
static FrameRefresh RefreshOf(const int* bin, const double* binSum, const double* over, int overN, double sum, int frames) {
    FrameRefresh r = {0, 0, 0, frames};
    int best = -1;
    for (int b = 16; b < kFrameBins; b++)
        if (bin[b] && (best < 0 || bin[b] > bin[best])) best = b;
    if (best < 0) return r;
    double w = 0, s = 0;
    for (int b = best - 2; b <= best + 2; b++)
        if (b >= 0 && b < kFrameBins) w += bin[b], s += binSum[b];
    double period = r.period = s / w;
    auto one = [&](double d, int count) {
        if (d <= 1.7 * period) return;
        long m = lround(d / period) - 1;
        r.late += count;
        r.missed += count * (int)(m > 1 ? m : 1);
    };
    for (int b = 0; b < kFrameBins; b++)
        if (bin[b]) one((b + 0.5) / 4000.0, bin[b]);
    for (int i = 0; i < overN; i++) one(over[i], 1);
    r.expected = (int)lround(sum / period);
    return r;
}
static void FrameDetailsLog() {
    char line[1000] = "";
    int n = 0;
    auto add = [&](const char* fmt, auto... a) {
        if (n < (int)sizeof(line) - 1) n += snprintf(line + n, sizeof(line) - n, fmt, a...);
        if (n > (int)sizeof(line) - 1) n = sizeof(line) - 1;
    };
    int frames = g_spentFrames;
    FrameRefresh fr = RefreshOf(g_frameHist.bin, g_frameHist.binSum, g_frameHist.over, g_frameHist.overN, g_frames.sum, frames);
    if (fr.period > 0)
        add("refresh about %.1f ms; %d frame(s) a whole refresh late or more (%d refresh(es) missed); %d frames of %d the "
            "refresh allows",
            fr.period * 1000, fr.late, fr.missed, frames, fr.expected);
    int gc = GcCount();
    if (gc >= 0) {
        if (g_gcLast >= 0) add("; %d garbage collection(s)", gc - g_gcLast);
        g_gcLast = gc;
    }
    if (p_gc_used && p_gc_heap) add("; managed heap %.0f of %.0f MB", p_gc_used() / 1048576.0, p_gc_heap() / 1048576.0);
    int mine = 0;
    for (auto& x : g_net) mine += x.mine;
    add("; enemies %d, Weenies %d, shared items %d (yours %d)", (int)g_enemies.size(), (int)g_weenies.size(), (int)g_net.size(), mine);
    // the swapped hooks: the four that cost the mod most
    int order[kHookTimes], k = 0;
    for (int i = 0; i < g_hts; i++)
        if (g_ht[i].calls) order[k++] = i;
    std::sort(order, order + k, [](int a, int b) { return g_ht[a].all - g_ht[a].game > g_ht[b].all - g_ht[b].game; });
    double f = frames ? frames : 1, ft = g_htFrames ? g_htFrames : 1;
    for (int i = 0; i < k && i < 4; i++) {
        HookTime& h = g_ht[order[i]];
        add("%s %s %.3f (%.0f calls, the game's own %.2f, worst %.1f)", i ? "," : "; hooks, the mod's ms per frame:", h.name,
            (h.all - h.game) * 1000 / ft, h.calls / f, h.game * 1000 / ft, h.worstOwn * 1000);
    }
    for (int i = 0; i < g_hts; i++) g_ht[i].all = g_ht[i].game = g_ht[i].worstOwn = 0, g_ht[i].calls = g_ht[i].timed = 0;
    g_htFrames = 0;
    bool first = true;
    for (int i = 0; i < g_details; i++) {
        DetailSpent& d = g_detail[i];
        if (d.worst >= 0.001) {
            add("%s %s %.2f/%.1f", first ? "; inside the parts (average/worst):" : ",", d.name, d.sum * 1000 / f, d.worst * 1000);
            first = false;
        }
        d.sum = d.worst = 0;
    }
    g_frameHist = {};
    LOG("frames, more: %s", line + (line[0] == ';' ? 2 : 0));
}

static void LongFrame(double all) {
    static int logs = 0;
    if (all > 0.02 && LogMore(logs, 40)) {
        static const char* const kParts[T_COUNT] = {"network", "ghost", "run", "items", "level", "effects", "save", "enemies"};
        char l[900] = "";
        int n = 0;
        for (int i = 0; i < T_COUNT; i++) n += snprintf(l + n, sizeof(l) - n, " %s %.1f", kParts[i], g_partNow[i] * 1000);
        for (int i = 0; i < g_longN && n < (int)sizeof(l) - 80; i++) n += snprintf(l + n, sizeof(l) - n, "%s %s %.1f", i ? "," : "; in them:", g_detail[g_longWhat[i]].name, g_longMs[i] * 1000);
        LOG("a long frame, the mod's %.1f ms:%s", all * 1000, l);
    }
    memset(g_partNow, 0, sizeof(g_partNow)), g_longN = 0;
}
static void OnFrame(Il2CppObject* player) {
    if (g_broken) return;
    if (!U.ready) {
        if (!ResolveUnity()) {
            LOG("could not find the Unity/game functions this mod needs; co-op disabled");
            g_broken = true;
            return;
        }
        LOG("unity bridge ready");
        ResolveHotdog();
        SolidLayers();  // ghostbody.inc: before a level's player wakes up
    }
    if (!g_started) {
        g_started = true;
        StartSession();
    }
    double now = NowSec();
    uint32_t scene = ActiveSceneHash();
    const bool menu = InMainMenu(scene);
    if (menu) EconomyMenu();  // first of all: your own save back
    if (g_roleStage < 99) g_roleStage++;
    StoodStill(now);
    GuestFrame(now);  // before MeetFrame: whoever is sent away is told why, and then only that they're gone
    { TIMED_D("meet"); MeetFrame(now); }
    LobbyFrame(now);
    HostSetFrame(now);
    RefillFrame(now);
    if (Staged(22)) { TIMED_D("head radio"); HeadRadioFrame(player, now); }
    if (Staged(23)) { TIMED_D("voice"); VoiceFrame(now); }
    if (Staged(24)) { TIMED_D("names"); EachFriend([&] { NamesFrame(now); }); }
    if (Staged(25)) { TIMED_D("player wounds"); PlayerWoundFrame(now); }
    if (Staged(26)) { TIMED_D("pvp"); PvpFrame(now); }
    PauseMenuFrame(player, menu, now);  // before the main menu's: a role left in a level ends first
    FriendsFrame(now);
    UpdateFrame(now, menu);
    LobbyCountSays();
    CoopMenuFrame(menu, now);
    WristCodeFrame(menu, scene, now);
    WhereFrame(now);
    WristLobbyFrame(now);
    { TIMED_D("wrist"); WristCoopFrame(scene, now); }
    { TIMED_D("voice on the wrist"); VoiceWristFrame(now); }
    { TIMED_D("lines in view"); NoticeFrame(player, scene, menu, now); }
    if (g_cfg.mode == Config::OFF) {
        if (menu) WarmFrame(now);
        if (menu) EachFriend([] { ShowGhost(false), ShowHotdog(false); });
        return;
    }
    if (g_sock < 0) {
        static double lastOpen = now;
        if (now - lastOpen < 10.0) return;
        lastOpen = now;
        OpenSocket();
        if (g_sock < 0) return;
    }
    static double lastFrame = now;
    float dt = (float)(now - lastFrame);
    lastFrame = now;
    if (dt > 0.25f) dt = 0.25f;
    ClockFrame(dt);
    LateFrame();

    if (g_cfg.mode == Config::JOIN && !g_havePeer) g_havePeer = ResolvePeer();
    if (menu) {
        if (g_meetNet || g_menuNet) ReceiveMenu(), EarlyMenuFrame(now), NetFlush();
        else DrainSocket();  // the friend's packets are ignored here (and not piled up for later)
        EachFriend([] {
            ShowGhost(false);
            ShowHotdog(false);
            g_smoothInit = false;
        });
        return;
    }
    g_spentFrames++;
    g_htSample = g_spentFrames % 8 == 1;  // 7: the swapped hooks are timed until the next frame
    g_htFrames += g_htSample;
    {
        static double was = 0;
        double t = NowSec(), d = was > 0 ? t - was : 0;
        was = t;
        g_frames.sum += d;
        if (d > g_frames.worst) g_frames.worst = d;
        g_frames.slow += d > 0.014;
        if (d > 0) {
            int b = (int)(d * 4000);
            if (b < kFrameBins) g_frameHist.bin[b]++, g_frameHist.binSum[b] += d;
            else if (g_frameHist.overN < 64) g_frameHist.over[g_frameHist.overN++] = d;
        }
    }
    {
        Timed t(T_NET);
        Receive();
        EachFriend([] { DropLostFriend(); });
        {   // 170: the first friend is here: from now on every part gets its first turn in a frame of its own, sync.inc
            static bool was = false;
            const bool live = AnyLive();
            if (live && !was && !TEST_SWITCH("STAGED_OFF")) g_roleStage = 0;
            was = live;
        }
        PlayersFrame(now);
    // nobody answering: knock a few times a second
    if (PeerLive() ? TellDue(now, dt, g_lastSend) : now - g_lastSend >= 0.2) {
        if (!PeerLive()) g_lastSend = now;
        SendState(player, scene);
    }
    }
    {
        Timed t(T_GHOST);
        if (Staged(7)) EachFriend([&] { UpdateGhost(scene, dt); });  // once WorldFrame, 6, has seen them arrive
    }
    { Timed t(T_WORLD); MenusFrame(scene, player); }  // menus.inc: after Receive, before SyncFrame
    SyncFrame(scene, player);
    if (Staged(14)) { Timed t(T_ITEMS); TIMED_D("items: bubbles"); BubblesFrame(now); }  // bubbles.inc: 168
    if (Staged(15)) {
        Timed t(T_ITEMS);
        { TIMED_D("items: actions"); ActionsFrame(now); }  // actions.inc: 68, 101
        if (!Staged(16)) return NetFlush();  // the rest of the frame too: only for these few
        { TIMED_D("items: partner"); PartnerFrame(now); }  // partner.inc: 120
        { TIMED_D("items: magazines"); MagFrame(now); }      // partmag.inc: 120
        ClipPushFrame(now);  // clips.inc: 120
        if (!Staged(17)) return NetFlush();
        { TIMED_D("items: attachments"); AttachFrame(now); }   // partattach.inc: 120
        BoltFrame(now);     // partbolt.inc: 120
        { TIMED_D("items: knobs and insides"); KnobFrame(now), InsidesFrame(now), TheirSprings(now); }  // insides.inc: 120
        TurnFrame(now);     // partturn.inc: 120
        if (!Staged(18)) return NetFlush();
        { TIMED_D("items: more parts"); PartMoreFrame(now); }  // partmore.inc: 120
        PartGripFrame(now);  // partgrip.inc: 120
        { TIMED_D("items: puppet"); PuppetFrame(now); }   // puppet.inc: 120
        { TIMED_D("items: the game's grips"); GameGripFrame(now); }  // gamegrip.inc: 120, 121
    }
    if (Staged(19)) {
        Timed t(T_WORLD);
        RelaysFrame(scene);  // 44: relays.inc
    }
    if (Staged(20)) {
        Timed t(T_WORLD);
        TIMED_D("level: chip slots");
        ChiprFrame(scene);  // 93: chipr.inc
    }
    if (Staged(21)) { Timed t(T_WORLD); MaprFrame(scene); }  // mapr.inc
    { Timed t(T_ITEMS); TIMED_D("items: Scanr"); ScanrFrame(NowSec()); }  // scanr.inc
    NetFlush();  // 102: what this frame sent, together
    double all = NowSec() - now;
    if (all > g_spentWorst) g_spentWorst = all;
    LongFrame(all);
    WarnOff(now);

    if (now - g_lastStatus > 15.0) {
        g_lastStatus = now;
        LOG("status: peer=%s, last packet %.1fs ago, same scene=%d", g_havePeer ? "yes" : "no",
            g_haveRemote ? now - g_lastRecv : -1.0, g_haveRemote && g_remote.sceneHash == scene);
        if (FriendsIn() > 1)
            EachFriend([&] {
                LOG("status: player %d of %d (you're %d): last packet %.1fs ago, same scene=%d, packet %u, %d events and %d messages on their way%s", TheirNumber(), FriendsIn() + 1, MyNumber(),
                    g_haveRemote ? now - g_lastRecv : -1.0, FriendHere(), g_haveRemote ? g_remote.seq : 0, (int)E.outbox.size(), (int)M.out.size(),
                    LeadIsHere() && !LeadsHere() ? "; they lead the enemies" : "");
            });
        {   // two players' logs side by side: the time of day, and which of the 30 a second went out and came in last
            timespec ts;
            clock_gettime(CLOCK_REALTIME, &ts);
            tm d = {};
            gmtime_r(&ts.tv_sec, &d);
            LOG("clock: %04d-%02d-%02d %02d:%02d:%02d.%03d UTC, %.3f s of this PC; packet %u sent, your friend's %u here", d.tm_year + 1900, d.tm_mon + 1, d.tm_mday,
                d.tm_hour, d.tm_min, d.tm_sec, (int)(ts.tv_nsec / 1000000), now, g_seq, g_haveRemote ? g_remote.seq : 0);
        }
        static const char* kParts[T_COUNT] = {"network", "ghost", "run", "items", "level", "effects", "save", "enemies"};
        char line[400] = "";
        double sum = 0;
        for (int i = 0, n = 0; i < T_COUNT; i++) {
            sum += g_spent[i].sum;
            n += snprintf(line + n, sizeof(line) - n, "%s%s %.2f/%.1f", i ? ", " : "", kParts[i],
                          g_spent[i].sum * 1000 / (g_spentFrames ? g_spentFrames : 1), g_spent[i].worst * 1000);
            g_spent[i] = {};
        }
        LOG("this mod's time per frame, ms (average/worst): all %.2f/%.1f; %s", sum * 1000 / (g_spentFrames ? g_spentFrames : 1),
            g_spentWorst * 1000, line);
        // how long whole frames took, the game's part too: if these are long while the mod's are short, the time is spent elsewhere
        LOG("frames: %.1f ms on average, worst %.0f, %d of %d took over 14 ms", g_frames.sum * 1000 / (g_spentFrames ? g_spentFrames : 1),
            g_frames.worst * 1000, g_frames.slow, g_spentFrames);
        FrameDetailsLog();
        g_frames = {};
        g_spentFrames = 0;
        g_spentWorst = 0;
        if (Alive(g_dog.go) && g_dog.visible && Alive(H.bone0)) {
            Vec3 r = GetPos(g_dog.root), b = GetPos(H.bone0), hd = GetPos(g_dog.head);
            LOG("hot dog: root (%.2f, %.2f, %.2f), bone0 (%.2f, %.2f, %.2f), head (%.2f, %.2f, %.2f)", r.x, r.y, r.z,
                b.x, b.y, b.z, hd.x, hd.y, hd.z);
        }
    }
}

static void hk_PlayerUpdate(Il2CppObject* self, const MethodInfo* mi) {
    orig_PlayerUpdate(self, mi);
    if (g_trayPlayer.p != self) g_trayPlayer = self;  // grids.inc, 76
    OnFrame(self);
}

// ==== online services bypass ====

typedef void (*BeginAuthFn)(Il2CppObject*, const MethodInfo*);
static BeginAuthFn orig_BeginAuth = nullptr;

static void hk_BeginAuth(Il2CppObject* self, const MethodInfo* mi) {
    LOG("[H3Coop] OnlineServices.BeginAuth intercepted — faking auth state (Venture)");

    // --- fake the internal state so IsLoggedIn returns true --- OnlineServices inherits Singleton<T> which has a _state field
    Il2CppClass* klass = il2cpp_object_get_class(self);
    if (klass) {
        // Walk up to find _state (may be on a base class — Singleton`1)
        FieldInfo* stateField = nullptr;
        for (Il2CppClass* c = klass; c && !stateField; c = il2cpp_class_get_parent(c))
            stateField = il2cpp_class_get_field_from_name(c, "_state");
        if (stateField) {
            // Try setting to 2 first (likely "LoggedIn" / "Ready")
            int32_t fakeState = 2;
            il2cpp_field_set_value(self, stateField, &fakeState);
            LOG("[H3Coop]   set _state = %d", fakeState);
        } else {
            LOG("[H3Coop]   _state field not found on OnlineServices hierarchy");
        }

        // Set UserId to a fake value
        const MethodInfo* setUserId = FindMethod(klass, "set_UserId", 1);
        if (setUserId && MethodPtr(setUserId)) {
            Il2CppString* fakeId = il2cpp_string_new("venture_offline_user");
            typedef void (*SetUserIdFn)(Il2CppObject*, Il2CppString*, const MethodInfo*);
            ((SetUserIdFn)MethodPtr(setUserId))(self, fakeId, setUserId);
            LOG("[H3Coop]   set UserId = venture_offline_user");
        }

        // Set UserDisplayName
        const MethodInfo* setDisplayName = FindMethod(klass, "set_UserDisplayName", 1);
        if (setDisplayName && MethodPtr(setDisplayName)) {
            Il2CppString* fakeName = il2cpp_string_new("Player");
            typedef void (*SetDisplayNameFn)(Il2CppObject*, Il2CppString*, const MethodInfo*);
            ((SetDisplayNameFn)MethodPtr(setDisplayName))(self, fakeName, setDisplayName);
            LOG("[H3Coop]   set UserDisplayName = Player");
        }

        // Fire _loggedInEvents so anything waiting on login proceeds
        FieldInfo* evtField = il2cpp_class_get_field_from_name(klass, "_loggedInEvents");
        if (evtField) {
            Il2CppObject* evt = nullptr;
            il2cpp_field_get_value(self, evtField, &evt);
            if (evt) {
                // It's likely a UnityEvent or Action — try to invoke it
                Il2CppClass* evtClass = il2cpp_object_get_class(evt);
                const MethodInfo* invoke = evtClass ? FindMethod(evtClass, "Invoke", 0) : nullptr;
                if (invoke && MethodPtr(invoke)) {
                    typedef void (*InvokeFn)(Il2CppObject*, const MethodInfo*);
                    ((InvokeFn)MethodPtr(invoke))(evt, invoke);
                    LOG("[H3Coop]   fired _loggedInEvents");
                } else {
                    LOG("[H3Coop]   _loggedInEvents found but Invoke(0) not available");
                }
            } else {
                LOG("[H3Coop]   _loggedInEvents is null (may not be subscribed yet)");
            }
        }
    }
    // Do NOT call orig_BeginAuth — prevents the BrainCloud 403 → hang chain
}

// No-op ThrowIfNotAuthenticated — save system calls this and it would throw since we never did a real auth
typedef void (*ThrowIfNotAuthFn)(Il2CppObject*, const MethodInfo*);
static ThrowIfNotAuthFn orig_ThrowIfNotAuth = nullptr;
static void hk_ThrowIfNotAuth(Il2CppObject* self, const MethodInfo* mi) {
    // Silently succeed — we faked the auth state above
}

// No-op all BrainCloud-dependent methods that would null-ref on _bcw
typedef void (*SendLeaderboardFn)(Il2CppObject*, Il2CppString*, int32_t, Il2CppObject*, const MethodInfo*);
static SendLeaderboardFn orig_SendLeaderboardScore = nullptr;
static void hk_SendLeaderboardScore(Il2CppObject* self, Il2CppString* id, int32_t score,
                                     Il2CppObject* onComplete, const MethodInfo* mi) {
    LOG("[H3Coop] SendLeaderboardScore suppressed (offline)");
}

typedef void (*SendDynLeaderboardFn)(Il2CppObject*, Il2CppObject*, Il2CppString*, int32_t,
                                      Il2CppObject*, const MethodInfo*);
static SendDynLeaderboardFn orig_SendDynLeaderboard = nullptr;
static void hk_SendDynLeaderboard(Il2CppObject* self, Il2CppObject* config, Il2CppString* id,
                                   int32_t score, Il2CppObject* onComplete, const MethodInfo* mi) {
    LOG("[H3Coop] SendDynamicLeaderboardScore suppressed (offline)");
}

typedef Il2CppObject* (*GetLeaderboardFn)(Il2CppObject*, Il2CppString*, int32_t, int32_t,
                                           const MethodInfo*);
static GetLeaderboardFn orig_GetLeaderboard = nullptr;
static Il2CppObject* hk_GetLeaderboard(Il2CppObject* self, Il2CppString* id, int32_t sortOrder,
                                        int32_t count, const MethodInfo* mi) {
    LOG("[H3Coop] GetLeaderboardScores suppressed (offline)");
    return nullptr;  // caller should handle null
}

typedef Il2CppObject* (*RunCloudScriptFn)(Il2CppObject*, Il2CppString*, Il2CppString*,
                                           const MethodInfo*);
static RunCloudScriptFn orig_RunCloudScript = nullptr;
static Il2CppObject* hk_RunCloudScript(Il2CppObject* self, Il2CppString* name,
                                        Il2CppString* args, const MethodInfo* mi) {
    LOG("[H3Coop] RunCloudScript suppressed (offline)");
    return nullptr;
}

// ==== anti-tamper bypass ====

typedef void (*ThreadWorkerFn)(Il2CppObject*, const MethodInfo*);
static ThreadWorkerFn orig_ThreadWorker = nullptr;
static void hk_ThreadWorker(Il2CppObject* self, const MethodInfo* mi) {
    LOG("[H3Coop] MetaPlatform.ThreadWorker suppressed (anti-tamper bypass)");
}

// ==== boot ====

static volatile bool g_hooksInstalled = false;
static pthread_mutex_t g_hookLock = PTHREAD_MUTEX_INITIALIZER;

static void InstallGameHooks() {
    pthread_mutex_lock(&g_hookLock);
    if (g_hooksInstalled) {
        pthread_mutex_unlock(&g_hookLock);
        return;
    }
    g_hooksInstalled = true;
    pthread_mutex_unlock(&g_hookLock);

    Il2CppClass* player = FindClass("Footlong", "Player");
    const MethodInfo* upd = FindMethod(player, "Update", 0);
    if (upd && MethodPtr(upd)) {
        SwapMethodPtr(upd, (void*)hk_PlayerUpdate, (void**)&orig_PlayerUpdate);
        LOG("hooked Footlong.Player.Update at %p (pointer swap)", MethodPtr(upd));
    } else {
        LOG("Footlong.Player.Update not found; co-op cannot run");
    }
    bool hookTime = !TEST_SWITCH("HOOKTIME_OFF");  // 7: the hooks swapped from here on are timed, see SwapMethodPtr
    g_hookTime = hookTime;

    InstallItemHooks();
    InstallFxHooks();
    InstallCoinHook();
    InstallEconomyHooks();
    InstallInlineHooks();
    g_hookTime = false;  // not the bypasses below
    InstallDogStep();

    // --- Anti-tamper bypass (re-signed APK) ---
    Il2CppClass* metaPlatform = FindClass("Footlong.Platforms.Meta", "MetaPlatform");
    if (metaPlatform) {
        const MethodInfo* tw = FindMethod(metaPlatform, "ThreadWorker", 0);
        if (tw && MethodPtr(tw)) {
            A64HookFunction(MethodPtr(tw), (void*)hk_ThreadWorker, (void**)&orig_ThreadWorker);
            LOG("hooked MetaPlatform.ThreadWorker (inline) — anti-tamper bypass active");
        } else {
            LOG("MetaPlatform.ThreadWorker not found; tamper check bypass skipped");
        }
    } else {
        LOG("MetaPlatform class not found; tamper check bypass skipped");
    }

    // --- BrainCloud auth bypass (Venture emulator only) ---
    Il2CppClass* onlineSvc = FindClass("Footlong", "OnlineServices");
    if (onlineSvc) {
        const MethodInfo* beginAuth = FindMethod(onlineSvc, "BeginAuth", 0);
        if (beginAuth && MethodPtr(beginAuth)) {
            SwapMethodPtr(beginAuth, (void*)hk_BeginAuth, (void**)&orig_BeginAuth);
            LOG("hooked OnlineServices.BeginAuth — BrainCloud auth disabled for Venture");
        } else {
            LOG("OnlineServices.BeginAuth not found; auth bypass skipped");
        }

        const MethodInfo* throwIfNot = FindMethod(onlineSvc, "ThrowIfNotAuthenticated", 0);
        if (throwIfNot && MethodPtr(throwIfNot)) {
            SwapMethodPtr(throwIfNot, (void*)hk_ThrowIfNotAuth, (void**)&orig_ThrowIfNotAuth);
            LOG("hooked OnlineServices.ThrowIfNotAuthenticated (no-op)");
        }

        const MethodInfo* sendLb = FindMethod(onlineSvc, "SendLeaderboardScore", 3);
        if (sendLb && MethodPtr(sendLb)) {
            SwapMethodPtr(sendLb, (void*)hk_SendLeaderboardScore, (void**)&orig_SendLeaderboardScore);
            LOG("hooked OnlineServices.SendLeaderboardScore (no-op)");
        }

        const MethodInfo* sendDynLb = FindMethod(onlineSvc, "SendDynamicLeaderboardScore", 4);
        if (sendDynLb && MethodPtr(sendDynLb)) {
            SwapMethodPtr(sendDynLb, (void*)hk_SendDynLeaderboard, (void**)&orig_SendDynLeaderboard);
            LOG("hooked OnlineServices.SendDynamicLeaderboardScore (no-op)");
        }

        const MethodInfo* getLb = FindMethod(onlineSvc, "GetLeaderboardScores", 3);
        if (getLb && MethodPtr(getLb)) {
            SwapMethodPtr(getLb, (void*)hk_GetLeaderboard, (void**)&orig_GetLeaderboard);
            LOG("hooked OnlineServices.GetLeaderboardScores (no-op)");
        }

        const MethodInfo* runCS = FindMethod(onlineSvc, "RunCloudScript", 2);
        if (runCS && MethodPtr(runCS)) {
            SwapMethodPtr(runCS, (void*)hk_RunCloudScript, (void**)&orig_RunCloudScript);
            LOG("hooked OnlineServices.RunCloudScript (no-op)");
        }
    } else {
        LOG("Footlong.OnlineServices class not found; auth bypass skipped (game may hang on Venture)");
    }

    g_hookTime = hookTime;
    if (Il2CppClass* gcK = FindClass("System", "GC")) {  // 7: garbage collections, for the log
        il2cpp_runtime_class_init(gcK);
        g_gcCountMi = FindMethod(gcK, "CollectionCount", 1);
    }
    LOG("measuring frames (7): garbage collections %s, the managed heap %s, swapped hooks %s",
        g_gcCountMi && MethodPtr(g_gcCountMi) ? "counted" : "not found", p_gc_used && p_gc_heap ? "read" : "not found",
        hookTime ? "timed" : "not timed (HOOKTIME_OFF)");
    LOG("hooks installed");
}

typedef int (*Il2CppInitFn)(const char*);
static Il2CppInitFn orig_il2cpp_init = nullptr;
static volatile bool g_initSeen = false;

static int hk_il2cpp_init(const char* domain) {
    int r = orig_il2cpp_init(domain);
    g_initSeen = true;
    LOG("il2cpp_init done (%s)", domain ? domain : "");
    InstallGameHooks();
    return r;
}

typedef int (*Il2CppInitUtf16Fn)(const uint16_t*);
static Il2CppInitUtf16Fn orig_il2cpp_init_utf16 = nullptr;

static int hk_il2cpp_init_utf16(const uint16_t* domain) {
    int r = orig_il2cpp_init_utf16(domain);
    if (!g_initSeen) {
        g_initSeen = true;
        LOG("il2cpp_init_utf16 done");
        InstallGameHooks();
    }
    return r;
}

// Returns a handle to libil2cpp.so only if it is already loaded
static int FindIl2CppCb(dl_phdr_info* info, size_t, void* out) {
    const char* n = info->dlpi_name;
    size_t len = n ? strlen(n) : 0;
    if (len >= 12 && !strcmp(n + len - 12, "libil2cpp.so")) {
        snprintf((char*)out, 512, "%s", n);
        return 1;
    }
    return 0;
}
static void* LoadedIl2Cpp() {
    if (void* h = dlopen("libil2cpp.so", RTLD_NOLOAD | RTLD_NOW)) return h;
    char path[512] = "";
    if (dl_iterate_phdr(FindIl2CppCb, path) && path[0]) return dlopen(path, RTLD_NOW);
    return nullptr;
}

static void* Watcher(void*) {
    void* lib = nullptr;
    double start = NowSec();
    while (!(lib = LoadedIl2Cpp())) {
        if (NowSec() - start > 180) {
            LOG("libil2cpp.so never loaded; giving up");
            return nullptr;
        }
        usleep(500);
    }
    if (!ResolveIl2CppApi(lib)) {
        LOG("il2cpp API incomplete; co-op disabled");
        return nullptr;
    }
    A64HookFunction((void*)il2cpp_init, (void*)hk_il2cpp_init, (void**)&orig_il2cpp_init);
    if (void* u16 = dlsym(lib, "il2cpp_init_utf16"))
        A64HookFunction(u16, (void*)hk_il2cpp_init_utf16, (void**)&orig_il2cpp_init_utf16);
    LOG("libil2cpp.so loaded, waiting for il2cpp_init");

    // Fallback in case the game initialised before our hook landed
    for (int i = 0; i < 600 && !g_initSeen; i++) usleep(100 * 1000);
    if (!g_initSeen) {
        // never before the game's code is up: on a Quest that hung at the start this crashed it after a minute, 21
        auto corlib = (void* (*)())dlsym(lib, "il2cpp_get_corlib");
        if (!corlib || !corlib()) {
            LOG("the game's code didn't start within a minute: the engine waits for something (21)");
            for (int i = 0; i < 6000 && !g_initSeen; i++) usleep(100 * 1000);
            return nullptr;
        }
        LOG("il2cpp_init hook did not fire; installing hooks late");
        il2cpp_thread_attach(il2cpp_domain_get());
        InstallGameHooks();
    }
    return nullptr;
}

__attribute__((constructor)) static void H3CoopLoad() {
    LOG("H3Coop %s loaded", H3COOP_VERSION);
    char baked[sizeof(h3coop_baked_cfg)];
    for (size_t i = 0; i < sizeof(baked); i++) baked[i] = h3coop_baked_cfg[i];
    baked[sizeof(baked) - 1] = 0;
    ParseConfig(baked, "built-in config");
    pthread_t t;
    pthread_create(&t, nullptr, Watcher, nullptr);
    pthread_detach(t);
}
