// Joining by code: the real mod code twice, a pretend meeting point or the real one, and real libjuice between them
#define MENU_TEST
#include "../src/h3coop.cpp"
#include <algorithm>
#include <functional>
#include <thread>
#include <map>

// As Venture does it
#include <sys/syscall.h>
static int g_venture = getenv("MEET_LINUX") ? 0 : 1, g_noSocket = 0, g_mapped = 0, g_turnPort = 0, g_direct = 0, g_byTurn = 0;  // g_direct: packets that went to anybody but the TURN server
extern "C" int ioctl(int fd, unsigned long what, ...) {
    va_list a; va_start(a, what); void* p = va_arg(a, void*); va_end(a);
    if (g_venture && what == 0x5421) { errno = ENOTTY; return -1; }
    return (int)syscall(SYS_ioctl, fd, what, p);
}
extern "C" int bind(int fd, const struct sockaddr* a, socklen_t n) noexcept {
    if (g_noSocket) { errno = EACCES; return -1; }
    return (int)syscall(SYS_bind, fd, a, n);
}
extern "C" ssize_t sendto(int fd, const void* d, size_t n, int fl, const struct sockaddr* to, socklen_t len) {
    if (g_venture && to && to->sa_family == AF_INET) {
        sockaddr_storage me; socklen_t ml = sizeof(me);
        if (!getsockname(fd, (sockaddr*)&me, &ml) && me.ss_family == AF_INET6) { errno = EFAULT; return -1; }
    }
    if (to && g_turnPort) {
        sockaddr_storage me; socklen_t ml = sizeof(me); auto port = [](const sockaddr_storage* s) { return ntohs(s->ss_family == AF_INET6 ? ((sockaddr_in6*)s)->sin6_port : ((sockaddr_in*)s)->sin_port); };
        int dst = port((const sockaddr_storage*)to), own = getsockname(fd, (sockaddr*)&me, &ml) ? 0 : port(&me);
        if (dst != own) __atomic_add_fetch(dst == g_turnPort ? &g_byTurn : &g_direct, 1, __ATOMIC_RELAXED); }  // to itself: libjuice waking its own thread
    if (to && to->sa_family == AF_INET6) __atomic_add_fetch(&g_mapped, 1, __ATOMIC_RELAXED);
    return syscall(SYS_sendto, fd, d, n, fl, to, len);
}

extern "C" void A64HookFunction(void* const, void* const, void** r) { if (r) *r = nullptr; }

struct FakeObj { void* k; void* mon; void* cached; Vec3 pos; Quat rot; bool active; int state; std::string a, b;
    void* f[12]; float g[11], scale; FakeObj *go, *up; std::vector<FakeObj*> kids, comps; };  // the last two lines: meet_menu.inc
static FakeObj* NewObj(void* k = nullptr) { auto* o = new FakeObj{}; o->k = k; o->cached = (void*)1; o->rot = {0, 0, 0, 1}; o->active = true; return o; }
static Il2CppString* MkStr(const char* s) {
    size_t n = strlen(s); auto* st = (Il2CppString*)calloc(1, sizeof(Il2CppString) + n * 2 + 2);
    st->length = (int)n; for (size_t i = 0; i < n; i++) st->chars[i] = (uint8_t)s[i]; return st; }
static std::string Str(void* s) { return ManagedToUtf8((Il2CppString*)s); }

static int g_fails = 0;
static void Check(bool ok, const char* what) { printf("  %-86s %s\n", what, ok ? "OK" : "FAIL"); if (!ok) g_fails++; }

// ==== the fake game's web requests: curl does them ====
struct FM { void* fn; const char* name; int argc; std::function<void*(FakeObj*, void**)> f; std::vector<const char*> types; };
struct FC { const char* name; std::vector<FM*> m; };
static std::map<std::string, FC*> g_classes;
static std::string g_url;
static int g_requests = 0, g_undisposed = 0;
static bool g_menu = true;
static void* Box(int v) { auto* p = (char*)calloc(1, 0x20); memcpy(p + 0x10, &v, 4); return p; }
static void AddWeb() {
    auto cls = [](const char* n) { return g_classes[n] = new FC{n, {}}; };
    auto add = [](FC* c, const char* n, int argc, std::function<void*(FakeObj*, void**)> f) { c->m.push_back(new FM{(void*)1, n, argc, f}); };
    cls("Byte"); cls("MainMenuController");
    FC *up = cls("UploadHandlerRaw"), *down = cls("DownloadHandlerBuffer"), *dh = cls("DownloadHandler"), *rq = cls("UnityWebRequest");
    add(up, ".ctor", 1, [](FakeObj* o, void** a) { uint32_t n = *(uint32_t*)((char*)a[0] + 0x18); o->a.assign((char*)a[0] + 0x20, n); return nullptr; });
    add(down, ".ctor", 0, [](FakeObj*, void**) { return nullptr; });
    add(dh, "get_text", 0, [](FakeObj* o, void**) { return (void*)MkStr(o->a.c_str()); });
    static std::map<FakeObj*, std::pair<FakeObj*, FakeObj*>> parts;
    static std::map<FakeObj*, std::string> head;
    add(rq, ".ctor", 4, [](FakeObj* o, void** a) {
        std::string u = Str(a[0]); const std::string real = "https://h3coop-meet.lycanitha.workers.dev/v1/";
        Check(u.compare(0, real.size(), real) == 0 && Str(a[1]) == "POST", "900: asked by POST, at the right address"); if (g_requests++) printf("\033[1A\033[2K");
        o->b = g_url + u.substr(real.size()); parts[o] = {(FakeObj*)a[2], (FakeObj*)a[3]}; g_undisposed++; return nullptr; });
    add(rq, "SetRequestHeader", 2, [](FakeObj* o, void** a) { head[o] += " -H '" + Str(a[0]) + ": " + Str(a[1]) + "'"; return nullptr; });
    add(rq, "set_timeout", 1, [](FakeObj*, void**) { return nullptr; });
    add(rq, "SendWebRequest", 0, [](FakeObj* o, void**) {
        FakeObj *dn = parts[o].first, *u = parts[o].second; std::string h = head[o];
        std::thread([=] {
            char f[64] = "/tmp/meetXXXXXX"; int fd = mkstemp(f); (void)!write(fd, u->a.data(), u->a.size()); close(fd);
            FILE* p = popen(("curl -s -m 10" + h + " --data-binary @" + f + " " + o->b).c_str(), "r");
            char b[4096]; size_t n; std::string t; while ((n = fread(b, 1, sizeof(b), p)) > 0) t.append(b, n);
            int rc = pclose(p); unlink(f); dn->a = t; __atomic_store_n(&o->state, rc ? 2 : 1, __ATOMIC_RELEASE); }).detach();
        return nullptr; });
    add(rq, "get_isDone", 0, [](FakeObj* o, void**) { return Box(__atomic_load_n(&o->state, __ATOMIC_ACQUIRE) != 0); });
    add(rq, "get_result", 0, [](FakeObj* o, void**) { return Box(o->state); });
    add(rq, "get_downloadHandler", 0, [](FakeObj* o, void**) { return (void*)parts[o].first; });
    add(rq, "Dispose", 0, [](FakeObj*, void**) { g_undisposed--; return nullptr; });
}

static FakeObj *pHead, *player;
static std::string g_sceneName = "Menu";
static char g_dir[256];
struct FakeMI { void* fn; };
#define MI(fn) (const MethodInfo*)new FakeMI{(void*)fn}
static Il2CppObject* f_self(Il2CppObject* o, const MethodInfo*) { return o; }
static Il2CppObject* f_head(Il2CppObject*, const MethodInfo*) { return (Il2CppObject*)pHead; }
static Vec3 f_getPos(Il2CppObject* t, const MethodInfo*) { return ((FakeObj*)t)->pos; }
static Quat f_getRot(Il2CppObject* t, const MethodInfo*) { return ((FakeObj*)t)->rot; }
static void f_setPosRot(Il2CppObject* t, Vec3 p, Quat q, const MethodInfo*) { ((FakeObj*)t)->pos = p; ((FakeObj*)t)->rot = q; }
static void f_nop3(Il2CppObject*, Vec3, const MethodInfo*) {}
static void f_nop(Il2CppObject*, Il2CppObject*, const MethodInfo*) {}
static void f_nopb(Il2CppObject*, bool, const MethodInfo*) {}
static void f_ddol(Il2CppObject*, const MethodInfo*) {}
static Il2CppObject* f_create(int, const MethodInfo*) { return (Il2CppObject*)NewObj(); }
static Il2CppObject* f_comp(Il2CppObject*, Il2CppObject*, const MethodInfo*) { return (Il2CppObject*)NewObj(); }
static void f_active(Il2CppObject* go, bool on, const MethodInfo*) { ((FakeObj*)go)->active = on; }
static Il2CppString* f_scene(int, const MethodInfo*) { return MkStr(g_sceneName.c_str()); }
static int f_activeScene(const MethodInfo*) { return g_sceneName == "Hub" ? 7 : 8; }
static Il2CppString* f_pdp(const MethodInfo*) { return MkStr(g_dir); }
static void* f_find(Il2CppObject*, int, int, const MethodInfo*) {  // the main menu's controller, while in it
    auto* a = (char*)calloc(1, 0x30); *(uint32_t*)(a + 0x18) = g_menu ? 1 : 0; ((void**)(a + 0x20))[0] = g_menu ? NewObj() : nullptr; return a; }

static void Game() {
    static GcHandle h = 1;
    il2cpp_gchandle_new = [](Il2CppObject*, bool) { return h++; }; il2cpp_gchandle_free = [](GcHandle) {};
    il2cpp_string_new = [](const char* s) { return MkStr(s); };
    il2cpp_domain_get = []() { return (Il2CppDomain*)1; };
    il2cpp_domain_get_assemblies = [](Il2CppDomain*, size_t* n) { static const Il2CppAssembly* a[1] = {(void*)1}; *n = 1; return a; };
    il2cpp_assembly_get_image = [](const Il2CppAssembly*) { return (const Il2CppImage*)1; };
    il2cpp_class_from_name = [](const Il2CppImage*, const char*, const char* n) { auto i = g_classes.find(n); return i == g_classes.end() ? nullptr : (Il2CppClass*)i->second; };
    il2cpp_class_get_methods = [](Il2CppClass* k, void** it) { FC* c = (FC*)k; size_t i = (size_t)*it; *it = (void*)(i + 1); return i < c->m.size() ? (const MethodInfo*)c->m[i] : nullptr; };
    il2cpp_method_get_name = [](const MethodInfo* m) { return ((FM*)m)->name; };
    il2cpp_method_get_param_count = [](const MethodInfo* m) { return (uint32_t)((FM*)m)->argc; };
    il2cpp_class_get_type = [](Il2CppClass* k) { return (const Il2CppType*)k; };
    il2cpp_type_get_object = [](const Il2CppType*) { return (Il2CppObject*)NewObj(); };
    il2cpp_class_get_field_from_name = [](Il2CppClass*, const char*) { return (FieldInfo*)nullptr; };
    il2cpp_class_get_parent = [](Il2CppClass*) { return (Il2CppClass*)nullptr; };
    il2cpp_object_get_class = [](Il2CppObject* o) { return *(Il2CppClass**)o; };
    il2cpp_class_get_name = [](Il2CppClass* k) { return k ? ((FC*)k)->name : "?"; };
    il2cpp_object_new = [](const Il2CppClass* k) { return (Il2CppObject*)NewObj((void*)k); };
    il2cpp_array_new = [](Il2CppClass*, size_t n) { auto* a = (char*)calloc(1, 0x20 + n * 8); *(uint32_t*)(a + 0x18) = (uint32_t)n; return (decltype(il2cpp_array_new(nullptr, 0)))a; };
    il2cpp_array_length = [](void* a) { return *(uint32_t*)((char*)a + 0x18); };
    il2cpp_runtime_invoke = [](const MethodInfo* m, void* o, void** a, Il2CppObject** e) { return (Il2CppObject*)((FM*)m)->f((FakeObj*)o, a); };
    S.ok = true; IT.tried = true; G.tried = true; R.tried = true;
    U.cachedPtrOffset = offsetof(FakeObj, cached);
    U.mPlayerHead = U.mPlayerLeft = U.mPlayerRight = MI(f_head);
    U.mGetPosition = MI(f_getPos); U.mGetRotation = MI(f_getRot); U.mSetPosRot = MI(f_setPosRot); U.mSetLocalScale = MI(f_nop3);
    U.mCreatePrimitive = MI(f_create); U.mGoGetTransform = MI(f_self); U.mGetComponent = MI(f_comp); U.mSetActive = MI(f_active);
    U.mDontDestroyOnLoad = MI(f_ddol); U.mColliderEnabled = MI(f_nopb); U.mSetSharedMaterial = MI(f_nop);
    U.mGetActiveScene = MI(f_activeScene); U.mSceneGetName = MI(f_scene); U.mPersistentDataPath = MI(f_pdp);
    U.ready = true;
    H.mFindByType = MI(f_find);
    AddWeb();
    player = NewObj(); pHead = NewObj(); pHead->pos = {1, 1.7f, 0};
}

// ==== the two sides ====
static double g_t0;
static std::function<void()> g_eachFrame;  // what the game itself does in every frame, after ours
static bool g_host;
static void Frames(double secs, std::function<bool()> until = nullptr) {
    double end = NowSec() + secs;
    while (NowSec() < end && !(until && until())) { OnFrame((Il2CppObject*)player); if (g_eachFrame) g_eachFrame(); usleep(8000); }
}
static void Tell(const char* name, const std::string& s) {  // to the other side
    std::string p = std::string(g_dir) + "/../" + name; FILE* f = fopen((p + ".x").c_str(), "wb"); fwrite(s.data(), 1, s.size(), f); fclose(f); rename((p + ".x").c_str(), p.c_str()); }
static std::string Hear(const char* name, double secs = 30) {
    std::string p = std::string(g_dir) + "/../" + name, s;
    Frames(secs, [&] { FILE* f = fopen(p.c_str(), "rb"); if (!f) return false; char b[256]; s.assign(b, fread(b, 1, sizeof(b), f)); fclose(f); return true; });
    return s; }
static std::string Ctl(const std::string& body) {
    FILE* p = popen(("curl -s -m 5 --data-binary '" + body + "' " + g_url + "ctl").c_str(), "r"); char b[4096]; std::string t; size_t n;
    while ((n = fread(b, 1, sizeof(b), p)) > 0) t.append(b, n); pclose(p); return t; }
static std::string CodeIn(const std::string& t) { J j; return JParse(t, &j) ? MeetStr(j, "code") : ""; }
static bool Said(uint8_t s) { return M_.say == s; }
static void ToHub() { g_menu = false; g_sceneName = "Hub"; }
static bool Room() {  // only keys from the meeting point: an address in h3coop.cfg gets nobody in
    bool ok = g_link.npsk > 0; for (int i = 0; i < g_link.npsk; i++) ok &= g_link.psks[i].kind == PSK_ROOM && g_link.psks[i].seat; return ok; }

#include "meet_special.inc"
static void Play(bool online) {
    if (g_host) {
        MeetGo(MEET_HOST, "", false);
        Frames(20, [] { return Said(MS_WAITING); });
        Check(Said(MS_WAITING) && M_.code.size() == 6 && IsHost() && g_meetNet, "901: the host gets a code of six");
        Tell("code", M_.code);
    } else {
        std::string c = Hear("code");
        MeetGo(MEET_JOIN, c, false);
        Check(g_cfg.mode == Config::JOIN && Said(MS_CONNECTING), "902: the joiner is a joiner, and connecting");
    }
    double t = NowSec();
    Frames(40, [] { return Said(MS_CONNECTED); });
    printf("  (connected after %.1f s)\n", NowSec() - t);
    Check(Said(MS_CONNECTED) && InMainMenu(ActiveSceneHash()), "903: connected, still in the main menu");
    Check(Room() && g_link.rows[0].player == 1, "904: with the seat's own key, never the public one; the joiner is player 1");
    Frames(12);
    Check(Said(MS_CONNECTED), "905: still connected after a while in the menu");
    Check(!g_haveRemote, "906: nothing of the friend's game counts in the menu");
    ToHub();
    Frames(6, [] { return PeerLive() && E.peerSession; });
    Check(PeerLive() && g_remote.role == (g_host ? 2 : 1), "907: in the game: the friend is there");
    if (!online) { g_wh.look = NowSec() + 1e6; g_wh.mine = g_host ? "Hangar" : "Proving Grounds"; }
    Tell(g_host ? "h-in" : "j-in", "x"); Hear(g_host ? "j-in" : "h-in");
    if (online) { Frames(3); return; }
    uint32_t mine = g_mySession, epoch = E.epoch, session = E.peerSession; int asked = g_requests;
    Frames(4);
    { auto rows = WristRows(); Check(rows.size() == 2 && rows[0].place == "Hangar" && rows[1].place == "Proving Grounds" && rows[g_host ? 0 : 1].me, "2465: each of you knows where the other one is, for the list on the wrist (139)"); }
    Check(g_requests == asked, "908: nobody asks the meeting point while they play");
    if (!online) SpecialPlayed("2478: the host's PC has the key: the name is shown; the joiner only says so: Player 2 (140)");
    if (!g_host) MeetDropLink(M_.s[1]);  // the way between them is gone (another Wi-Fi)
    Frames(3); Frames(35, [] { return NetSilent(g_link, NowSec()) < 1 && PeerLive() && MeetLinkUp(M_.s[1].link); });
    Check(PeerLive() && MeetLinkUp(M_.s[1].link), "909: the way is lost in the middle: they find another one");
    if (!online) {
        SpecialPlayed("2479: ...the names stay meanwhile (140)"); uint8_t was[32]; memcpy(was, g_link.rows[0].tx, 32);
        if (!g_host) g_names.theirs[0].clear(), NetWipeRow(g_link.rows[0]), g_link.j = NetJoin();  // the connection itself starts again, with new keys
        Frames(6); SpecialPlayed("2479: new keys: the name is signed and proven anew (140)"); Check(!g_host == (memcmp(was, g_link.rows[0].tx, 32) != 0) || g_host, "2479: (they were new ones)");
    }
    Check(g_mySession == mine && E.epoch == epoch && E.peerSession == session, "910: ...and go on where they were: neither game counts as restarted, so nothing sent for sure is lost");
    if (!g_host) {  // the friend sat in the main menu for a while: forgotten here, but the way to them is still good
        Hear("h-910"); uint32_t way = M_.s[1].link->serial; ForgetFriend(); Frames(8, [] { return PeerLive() && E.peerSession; });
        Check(PeerLive() && M_.s[1].link && M_.s[1].link->serial == way, "966: forgotten after a while in the menu: back by the same way");
    } else Tell("h-910", "x"), Frames(3);
    Tell(g_host ? "h-2" : "j-2", "x"); Hear(g_host ? "j-2" : "h-2");
    Frames(1);
    if (!g_host) {
        g_menu = true; g_sceneName = "Menu"; Frames(1);
        const bool stays = getenv("TITLELEAVE_OFF") != nullptr;
        Check(stays || (g_cfg.mode == Config::OFF && !g_link.npsk && M_.role == MEET_NOBODY && MeetCanReturn() == MEET_JOIN), "1484: they quit to the title: disconnected, and only the button brings them back");
        if (!stays) Tell("title", "x"), Hear("title-seen");
        MeetLeave(); Frames(2);
        Check(g_cfg.mode == Config::OFF && !g_link.npsk && M_.role == MEET_NOBODY && !MeetCanReturn(), "911: Stop: off and forgotten, no key left that gets anybody in");
        Tell("left", "x");
    } else {
        if (!getenv("TITLELEAVE_OFF")) { Hear("title"); Check(!g_haveRemote && !PeerLive() && !Said(MS_CONNECTED), "1485: the friend quit to the title: gone here in the same moment, not after a silence"); Tell("title-seen", "x"); }
        Hear("left"); Frames(14, [] { return Said(MS_LOST) || Said(MS_WAITING); });
        Check(Said(MS_LOST) || Said(MS_WAITING), "912: the host notices that the friend is gone");
        Frames(12, [] { return M_.s[1].secret.empty(); });
        Check(M_.s[1].secret.empty(), "913: ...and that they gave up their seat");
        MeetLeave(); Frames(1.5);
        Check(Ctl("{\"stats\":1}").find("\"rooms\": 0") != std::string::npos, "914: the host leaves: the room is closed");
    }
}
static void Title() {  // the host quits to the title; the friend stays in the Hub; the host presses "Back to your friend"
    if (g_host) { MeetGo(MEET_HOST, "", false); Frames(10, [] { return Said(MS_WAITING); }); Tell("code", M_.code); }
    else MeetGo(MEET_JOIN, Hear("code"), false);
    Frames(30, [] { return Said(MS_CONNECTED); }); ToHub(); Frames(8, [] { return PeerLive() && E.peerSession; });
    Check(PeerLive(), "1490: together in the Hub"); Tell(g_host ? "h1" : "j1", "x"); Hear(g_host ? "j1" : "h1"); Frames(3);
    if (g_host) {
        g_menu = true; g_sceneName = "Menu"; Frames(1); Check(M_.role == MEET_NOBODY && g_cfg.mode == Config::OFF && MeetCanReturn() == MEET_HOST, "1491: the host quits to the title: off");
        Tell("off", "x"); Hear("seen"); Check(M_.role == MEET_NOBODY && !g_link.npsk, "1492: ...and stays off while the friend plays on");
        MeetGo(MEET_HOST, "", true); Frames(60, [] { return Said(MS_CONNECTED); }); Check(Said(MS_CONNECTED), "1493: Back to your friend: together again, no new code"); ToHub(); Hear("done", 40); Frames(1);
    } else {
        Hear("off"); Check(!g_haveRemote && Said(MS_GONE), "1494: the friend is gone here at once, and it's said"); Frames(8); Check(!g_haveRemote && Said(MS_GONE), "1495: ...and stays gone: nothing comes back by itself"); Tell("seen", "x");
        Frames(60, [] { return Said(MS_CONNECTED) && PeerLive(); }); Check(Said(MS_CONNECTED) && PeerLive(), "1496: the host came back with the button: together again"); Tell("done", "x"); Frames(1);
    }
}
static void Quit() {  // a guest by code quits to the title; the code is too old by then; "Back to last lobby"
    if (g_host) { Ctl("{\"life\":12}"); MeetGo(MEET_HOST, "", false); Frames(10, [] { return Said(MS_WAITING); }); Tell("code", M_.code); }
    else MeetGo(MEET_JOIN, Hear("code"), false);
    Frames(30, [] { return Said(MS_CONNECTED); }); ToHub(); Frames(8, [] { return PeerLive() && E.peerSession; }); Tell(g_host ? "h1" : "j1", "x"); Hear(g_host ? "j1" : "h1"); Frames(2);
    if (g_host) { Hear("off", 40); Frames(13); Tell("old", "x"); Frames(50, [] { return NetSilent(g_link, NowSec()) < 1 && PeerLive(); }); Check(PeerLive(), "5416: a guest quit to the title and came back when the code was long too old (129)"); Hear("done", 30); return; }
    g_menu = true; g_sceneName = "Menu"; Frames(1); const bool off = M_.role == MEET_NOBODY && MeetCanReturn() == MEET_JOIN; Tell("off", "x"); Hear("old", 40);
    MeetGo(MeetCanReturn(), "", true); Frames(50, [] { return Said(MS_CONNECTED); }); Check(off && Said(MS_CONNECTED), "5417: ...the button brings them back"); ToHub(); Frames(4, [] { return PeerLive(); }); Tell("done", "x"); Frames(1);
}
static void Crash() {  // started twice in the same folder
    bool again = access((std::string(g_dir) + "/once").c_str(), F_OK) == 0;
    if (!again) {
        if (g_host) { MeetGo(MEET_HOST, "", false); Frames(10, [] { return Said(MS_WAITING); }); Tell("code", M_.code); }
        else MeetGo(MEET_JOIN, Hear("code"), false);
        Frames(30, [] { return Said(MS_CONNECTED); });
        Check(Said(MS_CONNECTED), "920: connected before the crash");
        ToHub(); Frames(2);
        fclose(fopen((std::string(g_dir) + "/once").c_str(), "wb"));
        if (!g_host) { Tell("joiner-dead", "x"); Hear("host-again", 60); Frames(60, [] { return NetSilent(g_link, NowSec()) < 1 && PeerLive(); });
                       Check(PeerLive(), "921: the host's game crashed and came back: together again"); Tell("done", "x"); Frames(2); }
        else { Hear("joiner-dead"); Frames(1); }
        return;
    }
    Frames(0.5);
    Check(MeetCanReturn() == (g_host ? MEET_HOST : MEET_JOIN), "922: after a crash the menu knows the friend from before");
    Tell(g_host ? "host-again" : "joiner-again", "x");
    MeetGo(MeetCanReturn(), "", true);
    Frames(60, [] { return Said(MS_CONNECTED); });
    Check(Said(MS_CONNECTED), "923: back to them, without a code");
    ToHub(); Frames(4, [] { return PeerLive(); });
    if (g_host) Hear("done", 30);
}
static void Crash2() {  // the joiner's game crashes, the host's goes on
    bool again = access((std::string(g_dir) + "/once").c_str(), F_OK) == 0;
    if (g_host) {
        MeetGo(MEET_HOST, "", false); Frames(10, [] { return Said(MS_WAITING); }); Tell("code", M_.code);
        Frames(30, [] { return Said(MS_CONNECTED); }); ToHub();
        Hear("joiner-again", 40); std::string was = M_.s[1].secret; Frames(50, [&] { return M_.s[1].secret != was && NetSilent(g_link, NowSec()) < 1 && PeerLive(); });
        Check(PeerLive() && M_.s[1].secret != was, "924: the joiner's game crashed and came back: with a new key, together again");
        Hear("done", 30); return;
    }
    if (!again) { MeetGo(MEET_JOIN, Hear("code"), false); Frames(30, [] { return Said(MS_CONNECTED); }); fclose(fopen((std::string(g_dir) + "/once").c_str(), "wb")); return; }
    Frames(0.3); Tell("joiner-again", "x"); MeetGo(MeetCanReturn(), "", true);
    Frames(50, [] { return Said(MS_CONNECTED); }); Check(Said(MS_CONNECTED), "925: the joiner gets back into their seat"); ToHub(); Frames(3); Tell("done", "x"); Frames(2);
}
static void Gone(bool crash) {  // the joiner's game crashes for good, or only loads for a long time: the host sees which
    if (g_host) {
        MeetGo(MEET_HOST, "", false); Frames(10, [] { return Said(MS_WAITING); }); Tell("code", M_.code);
        Frames(30, [] { return Said(MS_CONNECTED); }); ToHub(); Frames(4, [] { return PeerLive(); }); const bool met = g_haveRemote && E.peerSession;
        Tell("met", "x"); Frames(4, [] { return NetSilent(g_link, NowSec()) > 1; }); const double t0 = NowSec() - 1;
        Frames(crash ? 60 : 43, [] { return !g_haveRemote; }); const double took = NowSec() - t0; printf("  (%s: %s after %.0f s)\n", crash ? "crashed" : "loading", g_haveRemote ? "still there" : "forgotten", took);
        if (crash) Check(met && !g_haveRemote && took > 12 && took < 50, "926: the friend's game crashed: gone as soon as the way is dead, not after 90 s (143)");
        else Check(met && g_haveRemote && E.peerSession && took > 40, "927: the friend's game loads for 45 s: the way still answers, they stay (143)");
        return;
    }
    MeetGo(MEET_JOIN, Hear("code"), false); Frames(30, [] { return Said(MS_CONNECTED); }); ToHub(); Hear("met");
    if (crash) _exit(0);
    usleep(47 * 1000000);  // no frame, nothing sent: only the connection's own thread goes on
}
static void Wrong() {  // one side alone: everything that can go wrong with a code
    auto join = [](const std::string& c, uint8_t want, double secs = 8) { MeetGo(MEET_JOIN, c, false); Frames(secs, [=] { return Said(want); }); return Said(want); };
    char other[64], same[64], open1[64]; snprintf(open1, sizeof(open1), "{\"make\":{\"proto\":%d}}", kProtocol); snprintf(other, sizeof(other), "{\"make\":{\"proto\":%d}}", kProtocol + 1); snprintf(same, sizeof(same), "{\"make\":{\"proto\":%d},\"fill\":1}", kProtocol);
    Check(join("ZZZZZZ", MS_BADCODE) && M_.stopped, "930: a wrong code: told so");
    int asked = g_requests; Frames(3); Check(g_requests == asked, "931: ...and not asked again by itself");
    std::string c = CodeIn(Ctl(other)); Check(join(c, MS_VERSION) && M_.theirs == "0.1.2", "932: another version: told which one they have");
    c = CodeIn(Ctl(same)); Check(join(c, MS_FULL), "933: somebody else is in: full");
    { std::string o = CodeIn(Ctl(open1)); g_noSocket = 1; Check(join(o, MS_NOTHERE, 14) && M_.stopped, "968: no connection can be opened in this game: said so after four tries, not for ever \"Connecting...\""); g_noSocket = 0; }
    Ctl("{\"tries\":125}"); Check(join(c, MS_TRIES) && M_.waitUntil - NowSec() > 115, "934: too many tries: how long to wait"); Ctl("{\"tries\":0}");
    Ctl("{\"html\":true}"); Check(join(c, MS_NONET, 12), "935: a hotel's login page: no internet"); Ctl("{\"html\":false}");
    Frames(12, [] { return Said(MS_FULL); }); Check(Said(MS_FULL), "936: ...and it goes on when that's over");
    Ctl("{\"down\":true}"); MeetGo(MEET_HOST, "", false); Frames(12, [] { return Said(MS_NONET); }); Check(Said(MS_NONET), "937: nobody answers: no internet");
    Ctl("{\"down\":false}"); Frames(18, [] { return Said(MS_WAITING); }); Check(Said(MS_WAITING), "938: ...and the code comes when it's back");
    std::string was = M_.code; Ctl("{\"kill\":true}"); Frames(8, [&] { return M_.code != was && Said(MS_WAITING); });
    Check(Said(MS_WAITING) && M_.code != was, "939: the room is gone: a new code by itself");
    Ctl("{\"life\":2}"); Ctl("{\"kill\":true}"); Frames(30, [] { return Said(MS_OLDCODE); }); Check(Said(MS_OLDCODE) && M_.stopped, "940: nobody ever comes: it stops asking"); Ctl("{\"life\":600}");
    // quickly one after another: only the last one counts
    MeetGo(MEET_HOST, "", false); Frames(0.02); MeetGo(MEET_JOIN, "ZZZZZZ", false); Frames(0.02); MeetGo(MEET_HOST, "", false);
    Frames(8, [] { return Said(MS_WAITING); }); Check(Said(MS_WAITING) && IsHost(), "941: Host, Join, Host in a moment: hosting, once");
    // a room nobody hosts any more
    c = CodeIn(Ctl("{\"make\":{\"proto\":" + std::to_string(kProtocol) + "}}")); Ctl("{\"hostage\":70}"); MeetGo(MEET_JOIN, c, false);
    Frames(3); M_.asking -= 61; Frames(6, [] { return Said(MS_GONE); }); Check(Said(MS_GONE), "942: the friend's game is gone: told so"); Ctl("{\"hostage\":0}");
    // Stop while the seat is being asked for: it's given back
    Ctl("{\"kill\":true}"); c = CodeIn(Ctl("{\"make\":{\"proto\":" + std::to_string(kProtocol) + "}}")); MeetLeave(); Frames(0.3);
    MeetGo(MEET_JOIN, c, false); Frames(3, [] { return g_meetReq && g_meetAskWhat == MQ_JOIN; }); MeetLeave(); Frames(2);
    Check(Ctl("{\"stats\":1}").find("\"seats\": 0") != std::string::npos, "964: Stop while a seat is being asked for: it's given back");
    Check(g_undisposed <= 1, "943: every question is put away at its end");
}
static int g_sent = 0; static uint8_t g_last[2000]; static size_t g_lastN = 0;
static void Rules() {  // net.inc: who gets in with which key
    // you hosted, the friend left, you earned something; then you join them: none of that may count as spent or earned in their save
    MeetGo(MEET_HOST, "", false); EC.live = EC.seenOk = true; EC.seen[0] = 40000; EC.helloSession = 5; EC.wantEpoch = 3; EC.spends.push_back({1, false, 0, {-500, 0, 0, 0}});
    g_goneIds.insert(1); g_msgQueue.push_back("x"); g_netLevel = g_enemyLevelKey = g_weenieKey = 7; g_mn.haveHost = true;
    g_armLevel = g_lidLevel = g_looseLevel = 7; g_armWords.push_back({"x", 0});
    MeetGo(MEET_JOIN, "ZZZZZZ", false);
    Check(g_goneIds.empty() && g_msgQueue.empty() && !g_netLevel && !g_enemyLevelKey && !g_weenieKey && !g_mn.haveHost, "962: ...and no number of an item or an enemy, no message and no menu of before counts for the new friend");
    Check(!g_armLevel && !g_lidLevel && !g_looseLevel && g_armWords.empty(), "967: ...nor what the enemies held, the lids and the loose loot of a place both were in before");
    Check(!EC.live && !EC.seenOk && EC.spends.empty() && !EC.helloSession && !EC.wantEpoch, "961: host, then joiner: what the host's game counted isn't sent as the joiner's spending");
    MeetGo(MEET_HOST, "", false);
    uint8_t k1[32], k2[32], e[32], who[16] = {7}, legacy[32], in[kInitLen]; memset(k1, 1, 32); memset(k2, 2, 32); memset(e, 9, 32); NetTestPsk(legacy);
    NetSetSeatKey(g_link, 1, k1); NetSetSeatKey(g_link, 2, k2);
    g_link.tx = [](const uint8_t* p, size_t n, const sockaddr_in&) { g_sent++; memcpy(g_last, p, n); g_lastN = n; };
    auto knock = [&](const uint8_t* key, sockaddr_in from) {
        static uint32_t cid = 100; static double t = 1000; t += 1; g_sent = 0; NetBuildInit(in, key, e, ++cid, who); g_link.dhAt = 0; uint8_t out[1200]; size_t n = 0;
        NetOpen(g_link, in, kInitLen, from, t, out, &n, nullptr); return g_sent == 1 && g_last[0] == NT_REPLY ? g_last[3] : -1; };
    sockaddr_in out = {}; out.sin_family = AF_INET; inet_pton(AF_INET, "192.0.2.7", &out.sin_addr); out.sin_port = htons(27777);
    Check(knock(k1, SeatAddr(1)) == 1 && knock(k2, SeatAddr(2)) == 2, "950: each seat's key gets in, and the seat is the player number");
    Check(knock(k1, SeatAddr(2)) == -1 && knock(k2, SeatAddr(1)) == -1, "951: a seat can't pass for another one");
    Check(knock(legacy, SeatAddr(1)) == -1 && knock(legacy, out) == -1 && knock(k1, out) == -1, "952: the public key gets nobody in, and a seat's key not from outside");
    uint8_t k3[32]; memset(k3, 3, 32); NetSetSeatKey(g_link, 1, k3);
    Check(knock(k1, SeatAddr(1)) == -1 && knock(k3, SeatAddr(1)) == 1 && g_link.npsk == 2, "953: a new secret for a seat: the old one is worth nothing");
    Check(!SeatOf(out) && SeatOf(SeatAddr(3)) == 3, "954: a seat's address is never a real one");
    // more than the queue holds: the oldest go
    MeetLink l; l.serial = 77; l.seat = 1; l.ready = 1; M_.s[1].link = &l; uint8_t p[20] = {};
    for (int i = 0; i < 700; i++) p[0] = (uint8_t)i, p[1] = (uint8_t)(i >> 8), MeetOnRecv(nullptr, (char*)p, 20, &l);
    uint8_t b[2048]; size_t n = 0; sockaddr_in from; int got = 0, first = -1; while (MeetRx(b, &n, &from)) { if (!got++) first = b[0] | b[1] << 8; }
    Check(got == 512 && first == 188 && SeatOf(from) == 1, "955: too much at once: the oldest are left out");
    MeetOnRecv(nullptr, (char*)p, 20, &l); l.serial = 78; Check(!MeetRx(b, &n, &from), "956: what comes from an earlier try is left out"); M_.s[1].link = nullptr;
    uint8_t w[1300] = {}; MeetOnRecv(nullptr, (char*)w, 1300, &l); Check(g_meetQHead == g_meetQTail, "957: nothing longer than a packet may be");
    J j; JParse("{\"a\":\"x\\r\\ny\\\"\\\\\\/\\u0041\",\"n\":-3,\"t\":\"5\"}", &j);
    Check(MeetStr(j, "a") == "x\r\ny\"\\/A" && MeetNum(j, "n", 0) == -3 && MeetNum(j, "t", 9) == 9 && MeetStr(j, "n").empty(), "958: reading its answers");
    Check(JParse(MeetQuote("a\"b\\c\r\n"), &j), "959: writing questions");
}

#include "meet_menu.inc"
#include "meet_lobby.inc"
#include "meet_wrist.inc"
#include "meet_wristlobby.inc"
#include "meet_pause.inc"
#include "meet_wristcoop.inc"
#include "menu_pages.inc"
#include "meet_ban.inc"
int main(int argc, char** argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    g_host = !strcmp(argv[1], "host"); snprintf(g_dir, sizeof(g_dir), "%s", argv[2]); g_url = argv[3]; std::string s = argv[4];
    setenv("MEET_NOSTUN", s == "online" ? "" : "1", 1); if (s == "online") unsetenv("MEET_NOSTUN");
    if (s == "wrist" || s == "pause" || s == "pages") setenv("WRISTCOOP_OFF", "1", 1);  // what's there without the wrist menu's page
    Game();
    if (s == "menu") MenuGame(); else if (s == "wrist") WristGame(); else if (s == "wcoop") PauseGame(), LobbyGame(), WristGame(), WcGame(); else if (s == "pause" || s == "pages" || s == "names") PauseGame(), LobbyGame();
    if (s == "play") SpecialSetup();
    Frames(0.7);
    Check(!g_link.npsk && !g_meetNet, "899: nothing chosen yet: as before");
    if (s == "play" || s == "online") Play(s == "online"); else if (s == "title") Title(); else if (s == "quit") Quit(); else if (s == "crash") Crash(); else if (s == "crash2") Crash2(); else if (s == "crash3" || s == "load") Gone(s == "crash3"); else if (s == "wrong") Wrong(); else if (s == "rules") Rules(); else if (s == "menu") MenuTest(); else if (s == "wrist") WristTest(), WristLobbyTest(); else if (s == "wcoop") WcTest(); else if (s == "pause") PauseTest(); else if (s == "public") PublicTest(); else if (s == "lobby") LobbyTest(), SpecialTest(); else if (s == "pages") PagesTest(); else if (s == "names") NamesTest(), NoticeTest(), WhoTest(); else if (s == "ban") BanTest();
    printf(g_fails ? "SOME FAILED\n" : "ALL OK\n");
    _exit(g_fails ? 1 : 0);
}
