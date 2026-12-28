// Runs the real mod code (src/h3coop.cpp) on Linux with a fake Unity/il2cpp underneath
#include "../src/h3coop.cpp"
#include <vector>
#include <string>

extern "C" void A64HookFunction(void* const, void* const, void** r) { if (r) *r = nullptr; }

// Fake Unity object: [klass][monitor][m_CachedPtr] ... plus our own payload
struct FakeObj { void* k; void* mon; void* cached; Vec3 pos; Quat rot; bool active; int prim; };
static std::vector<FakeObj*> g_objs;
static FakeObj* NewObj() { auto* o = new FakeObj{}; o->cached = (void*)1; o->rot = {0,0,0,1}; o->active = true; g_objs.push_back(o); return o; }

static FakeObj *pHead, *pLeft, *pRight, *player;
static int g_created = 0, g_setposrot = 0;
static std::string g_sceneName = "Hub";

// fake managed methods: signature (args..., const MethodInfo*)
static Il2CppObject* f_getHead(Il2CppObject*, const MethodInfo*) { return (Il2CppObject*)pHead; }
static Il2CppObject* f_getLeft(Il2CppObject*, const MethodInfo*) { return (Il2CppObject*)pLeft; }
static Il2CppObject* f_getRight(Il2CppObject*, const MethodInfo*) { return (Il2CppObject*)pRight; }
static Vec3 f_getPos(Il2CppObject* t, const MethodInfo*) { return ((FakeObj*)t)->pos; }
static Quat f_getRot(Il2CppObject* t, const MethodInfo*) { return ((FakeObj*)t)->rot; }
static void f_setPosRot(Il2CppObject* t, Vec3 p, Quat q, const MethodInfo*) { ((FakeObj*)t)->pos = p; ((FakeObj*)t)->rot = q; g_setposrot++; }
static void f_setScale(Il2CppObject*, Vec3, const MethodInfo*) {}
static Il2CppObject* f_create(int prim, const MethodInfo*) { g_created++; FakeObj* go = NewObj(); go->prim = prim; return (Il2CppObject*)go; }
static Il2CppObject* f_goTransform(Il2CppObject* go, const MethodInfo*) { return go; } // transform == go for the fake
static Il2CppObject* f_getComponent(Il2CppObject*, Il2CppObject*, const MethodInfo*) { return (Il2CppObject*)NewObj(); }
static void f_setActive(Il2CppObject* go, bool on, const MethodInfo*) { ((FakeObj*)go)->active = on; }
static void f_ddol(Il2CppObject*, const MethodInfo*) {}
static void f_colEnabled(Il2CppObject*, bool, const MethodInfo*) {}
static void f_setShared(Il2CppObject*, Il2CppObject*, const MethodInfo*) {}
static int f_activeScene(const MethodInfo*);
static Il2CppString* MkStr(const char* s) {
    size_t n = strlen(s); auto* st = (Il2CppString*)calloc(1, sizeof(Il2CppString) + n * 2);
    st->length = (int)n; for (size_t i = 0; i < n; i++) st->chars[i] = s[i]; return st; }
static Il2CppString* f_sceneName(int, const MethodInfo*) { return MkStr(g_sceneName.c_str()); }
static int f_activeScene(const MethodInfo*) { return g_sceneName == "Hub" ? 7 : 8; }
static char g_dir[256];
static Il2CppString* f_pdp(const MethodInfo*) { return MkStr(g_dir); }

static GcHandle f_gc_new(Il2CppObject*, bool) { static GcHandle h = 1; return h++; }
static void f_gc_free(GcHandle) {}

struct FakeMI { void* fn; };
#define MI(fn) (const MethodInfo*)new FakeMI{(void*)fn}

int main(int argc, char** argv) {
    // argv: mode(host|join) port headX seconds rundir runseed
    setvbuf(stdout, nullptr, _IONBF, 0);
    const char* mode = argv[1]; int port = atoi(argv[2]); float hx = atof(argv[3]); double secs = atof(argv[4]);
    snprintf(g_dir, sizeof(g_dir), "%s", argv[5]); long long runSeed = atoll(argv[6]);
    char cfg[256]; snprintf(cfg, sizeof(cfg), "test_friend=%s\ntest_port=%d\n", mode, port);
    ParseConfig(cfg, "test");

    il2cpp_gchandle_new = f_gc_new; il2cpp_gchandle_free = f_gc_free;
    il2cpp_string_new = [](const char* s) { return MkStr(s); };
    // no game classes to look up here (the main-menu check finds none: not in the menu)
    il2cpp_domain_get = []() { return (Il2CppDomain*)nullptr; };
    il2cpp_domain_get_assemblies = [](Il2CppDomain*, size_t* n) { *n = 0; return (const Il2CppAssembly**)nullptr; };
    il2cpp_object_new = [](const Il2CppClass*) { return (Il2CppObject*)NewObj(); };
    S.ok = true;  // co-op sync layer is covered by sync_test
    IT.tried = true;  // held items: items_test
    U.cachedPtrOffset = offsetof(FakeObj, cached);
    U.mPlayerHead = MI(f_getHead); U.mPlayerLeft = MI(f_getLeft); U.mPlayerRight = MI(f_getRight);
    U.mGetPosition = MI(f_getPos); U.mGetRotation = MI(f_getRot); U.mSetPosRot = MI(f_setPosRot);
    U.mSetLocalScale = MI(f_setScale); U.mCreatePrimitive = MI(f_create); U.mGoGetTransform = MI(f_goTransform);
    U.mGetComponent = MI(f_getComponent); U.mSetActive = MI(f_setActive); U.mDontDestroyOnLoad = MI(f_ddol);
    U.mColliderEnabled = MI(f_colEnabled); U.mSetSharedMaterial = MI(f_setShared);
    U.mGetActiveScene = MI(f_activeScene); U.mSceneGetName = MI(f_sceneName); U.mPersistentDataPath = MI(f_pdp);
    U.mShaderFind = nullptr; // no shaders in the fake: ghost keeps default material
    U.ready = true;
    G.tried = true;  // no glove API in the fake: controller poses

    player = NewObj(); pHead = NewObj(); pLeft = NewObj(); pRight = NewObj();
    pHead->pos = {hx, 1.7f, 0}; pLeft->pos = {hx - 0.3f, 1.2f, 0.2f}; pRight->pos = {hx + 0.3f, 1.2f, 0.2f};

    R.tried = true;  // runs and levels: sync_test
    int failures = 0;
    auto check = [&](bool ok, const char* what) { printf("  %-66s %s\n", what, ok ? "OK" : "FAIL"); if (!ok) failures++; };
    bool host = !strcmp(mode, "host");
    std::string cfgPath = std::string(g_dir) + "/h3coop.cfg";
    if (host) {  // a settings file from an older version, with blanks at the end of lines
        FILE* f = fopen(cfgPath.c_str(), "wb");
        fprintf(f, "# mine\nmode=join\nhost=192.0.2.1\nport=9\ntest_friend = host  \r\ntest_port=%d\ncolor=0.5,0.5,0.5\nenemy_drift = 4 ", port); fclose(f);
        f = fopen((std::string(g_dir) + "/h3coop.log").c_str(), "wb");  // the last start's log
        fprintf(f, "the last start's log\n"); fclose(f);
        for (const char* n : {"prev", "prev2", "prev3"}) if (FILE* o = fopen((std::string(g_dir) + "/h3coop." + n + ".log").c_str(), "wb")) fprintf(o, "was %s\n", n), fclose(o);  // and three before it
    }

    double start = NowSec(); bool sceneSwitched = false;
    while (NowSec() - start < secs) {
        double t = NowSec() - start;
        if (host) { g_localHasRun = t > 0.5; g_localRunSeed = runSeed; }
        static bool dropped = false; static uint32_t before = 0;
        if (host && t > 3.5 && !dropped) {  // the friend is silent for a long time, then comes back
            dropped = true; before = g_mySession;
            check(g_haveRemote && E.peerSession && PeerLive(), "connected before the friend is lost");
            auto roleWas = M_.role; M_.role = MEET_HOST; const double recvWas = g_lastRecv;
            g_lastRecv = NowSec() - 60; DropLostFriend(); const bool loads = E.peerSession != 0;  // a long level load: the way still answers
            M_.wayGone[g_who] = true; g_lastRecv = NowSec() - 5; DropLostFriend(); const bool early = E.peerSession != 0;
            check(loads && early, "4816: silent for 60 s while the way still answers, or for 5 s: not gone yet (143)");
            g_lastRecv = NowSec() - 11; DropLostFriend(); check(!E.peerSession && !g_haveRemote, "4817: silent, and the way is dead: gone, without waiting for 90 s (143)");
            M_.wayGone[g_who] = false; M_.role = roleWas; (void)recvWas;
            check(!g_havePeer && !E.peerSession && g_mySession && g_mySession != before && E.outbox.empty(), "lost friend: forgotten, new session");
        }
        static bool scenes = false;
        if (!host && t > 2.6 && !scenes) { scenes = true; check(g_ghostVisible && fabsf(((FakeObj*)g_ghost[PART_HEAD].go)->pos.x) < 0.01f, "the friend's ghost stands where they are");
            check((g_remote.flags & 1) && g_remote.runSeed == 12345, "the host's run seed arrives"); }
        // host leaves to a different scene at t=3s: ghost should hide on the joiner
        if (!strcmp(mode, "host") && t > 3.0 && !sceneSwitched) { sceneSwitched = true; g_sceneName = "Facility"; }
        pHead->pos.z = sinf((float)t);  // move around
        OnFrame((Il2CppObject*)player);
        if (!strcmp(mode, "join") && (fabs(t - 1.5) < 0.006 || fabs(t - 2.8) < 0.006)) {
            FakeObj* gh = (FakeObj*)g_ghost[PART_HEAD].go;
            printf("JOIN t=%.2f ghost head=(%.2f,%.2f,%.2f) active=%d visible=%d created=%d\n", t, gh?gh->pos.x:0, gh?gh->pos.y:0, gh?gh->pos.z:0, gh?gh->active:-1, (int)g_ghostVisible, g_created);
        }
        usleep(11000);
    }
    check(g_mySession != 0, "the game session has a number");
    check(g_haveRemote && E.peerSession, host ? "the friend is back after being lost" : "still connected to the host");
    if (!host) check(!g_ghostVisible, "ghost hidden after the host went to another scene");
    if (host) {
        check(g_cfg.mode == Config::HOST && g_cfg.enemyDrift == 4.f && g_cfg.color[0] == 0.5f, "old settings file: its own values count");
        std::string text; if (FILE* f = fopen(cfgPath.c_str(), "rb")) { char b[8192]; size_t n = fread(b, 1, sizeof(b), f); text.assign(b, n); fclose(f); }
        check(text.find("# mine\nmode=join\nhost=192.0.2.1\nport=9\n") == 0 && text.find("\nshare_items=1") != std::string::npos && text.find("enemy_drift=") == std::string::npos,
              "...and the settings it lacked were added at the end");
        auto slurp = [](const std::string& p) { std::string t; if (FILE* f = fopen(p.c_str(), "rb")) { char b[65536]; size_t n = fread(b, 1, sizeof(b), f); t.assign(b, n); fclose(f); } return t; };
        std::string prev = slurp(std::string(g_dir) + "/h3coop.prev.log"), now = slurp(std::string(g_dir) + "/h3coop.log");
        check(prev == "the last start's log\n" && now.find("the last start's log was kept as h3coop.prev.log") != std::string::npos &&
              now.find("item lines up to " + std::to_string(kNlogBudget) + " at once, " + std::to_string(kNlogRefill) + " more every 5 minutes") != std::string::npos,
              "the last start's log is kept as h3coop.prev.log, and the log says so");
        check(slurp(std::string(g_dir) + "/h3coop.prev2.log") == "was prev\n" && slurp(std::string(g_dir) + "/h3coop.prev3.log") == "was prev2\n", "2764: the two starts before it are kept as well, the oldest goes (PREVLOG_OFF)");
        check(now.find(" UTC, ") != std::string::npos && now.find("clock: 20") != std::string::npos, "2765: the log has the time of day, to lay two players' logs side by side");
        sockaddr_in me = {}; socklen_t ml = sizeof(me); getsockname(g_sock, (sockaddr*)&me, &ml);
        check(ntohl(me.sin_addr.s_addr) == INADDR_LOOPBACK && ntohs(me.sin_port) == port, "992: the test friend's port hears this PC only");
        check(now.find("mode, host and port aren't used any more") != std::string::npos && now.find("192.0.2.1") == std::string::npos,
              "993: an old file's mode, host and port don't count, are left alone, and the log says so (not the address)");
        g_cfg = Config(); ParseConfig("mode=host\nhost=192.0.2.1\n", "test");
        check(g_cfg.mode == Config::OFF, "994: without a choice in the menu co-op is off");
    }
    StatePacket bad = g_remote; bad.head.px = NAN; Pose big = {1e9f, 0, 0, 0, 0, 0, 1}, zero = {};
    check(!SanePose(&bad.head) && !SanePose(&big) && SanePose(&zero) && zero.qw == 1, "nonsense positions are refused");
    printf(failures ? "SOME FAILED\n" : "ALL OK\n");
    _exit(failures ? 1 : 0);
}
