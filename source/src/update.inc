// update.inc: the mod keeps itself up to date
// Once each time the game starts, in the main menu, it asks the website which version is out (mod/update.json)
#include "update_rules.h"
static const char kUpdateUrl[] = "https://h3linked.pages.dev/mod/";
enum { UP_WAIT, UP_ASKED, UP_FETCHES, UP_CHECKS, UP_OVER };
static struct {
    int step = UP_WAIT, checked = 0;  // checked: from the thread, 1 good, -1 not
    double at = 0, menuAt = 0;
    Pin req;
    std::string is, ready;  // a newer version there; ...and it's here
    size_t size = 0;
    bool said = false, up = false;
} g_up;
static const char* UpdateHome() { const char* h = getenv("H3LINKED_HOME"); return h ? h : ""; }  // from the loader
static bool UpdateMay() {
#if defined(H3COOP_PUBLIC) || defined(UPDATE_TEST)
    return *UpdateHome() != 0;
#else
    return false;
#endif
}
static bool UpdateAsk(const std::string& url, const char* toFile, int secs) {
    if (!MeetApi()) return false;
    static Il2CppClass* File = nullptr;
    static const MethodInfo* fileCtor = nullptr;
    if (toFile && !File) File = FindClass("UnityEngine.Networking", "DownloadHandlerFile"), fileCtor = File ? FindMethod(File, ".ctor", 2) : nullptr;
    if (toFile && !fileCtor) return false;
    Il2CppObject *down = il2cpp_object_new(toFile ? File : MA.Down), *req = il2cpp_object_new(MA.Req);
    bool append = false;
    void* fa[2] = {toFile ? il2cpp_string_new(toFile) : nullptr, &append};
    if (!down || !req || !SafeCall(toFile ? fileCtor : MA.downCtor, down, toFile ? fa : nullptr, "asking for a newer version")) return false;
    void* ca[4] = {il2cpp_string_new(url.c_str()), il2cpp_string_new("GET"), down, nullptr};
    if (!SafeCall(MA.ctor, req, ca, "asking for a newer version")) return false;
    g_up.req = req;
    void *h[2] = {il2cpp_string_new("User-Agent"), il2cpp_string_new("H3Coop/" H3COOP_VERSION)}, *t[1] = {&secs};
    SafeCall(MA.header, req, h, "asking for a newer version");
    if (SafeCall(MA.timeout, req, t, "asking for a newer version") && SafeCall(MA.send, req, nullptr, "asking for a newer version")) return true;
    SafeCall(MA.dispose, req, nullptr, "asking for a newer version");
    return g_up.req = nullptr, false;
}
static int UpdatePoll(std::string* text) {  // 0: not yet, 1: here (*text), -1: nothing came of it
    Il2CppObject *req = g_up.req, *d = req ? SafeInvoke(MA.done, req, nullptr, "asking for a newer version") : nullptr;
    if (d && !BoxedTrue(d)) return 0;
    Il2CppObject* r = d ? SafeInvoke(MA.result, req, nullptr, "asking for a newer version") : nullptr;
    const bool good = r && *(int*)((char*)r + 0x10) == 1;
    Il2CppObject* h = good && text ? SafeInvoke(MA.handler, req, nullptr, "asking for a newer version") : nullptr;
    if (Il2CppObject* s = h ? SafeInvoke(MA.text, h, nullptr, "asking for a newer version") : nullptr) *text = ManagedToUtf8((Il2CppString*)s);
    if (req) SafeCall(MA.dispose, req, nullptr, "asking for a newer version");
    g_up.req = nullptr;
    return good ? 1 : -1;
}
static bool UpdateHeard(const std::string& text) {  // what's out
    J j;
    if (text.size() > 2000 || !JParse(text, &j)) return false;
    const std::string v = MeetStr(j, "version");
    const double size = MeetNum(j, "size", 0);
    LOG("the newest version on the website is %s, this is %s (172)", v.size() < 16 ? v.c_str() : "?", H3COOP_VERSION);
    if (!UpdateNewer(v.c_str(), H3COOP_VERSION)) return false;
    g_up.is = v, g_up.size = size > 0 && size < 1e9 ? (size_t)size : 0;
    return g_up.size > kUpdateLeast && g_up.size <= kUpdateMost;
}
static bool UpdateKeep(const char* home, const std::string& version, size_t size) {  // the fetched file: whole, ours, and the version that was promised?
    char part[1100], to[1100], is[17] = "";
    if (!UpdatePath(part, sizeof(part), home, "part") || !UpdatePath(to, sizeof(to), home, "update.so")) return false;
    size_t n = 0;
    uint8_t* b = UpdateRead(part, &n);
    const bool good = b && n == size && UpdateGood(b, n, is) && version == is;
    free(b);
    if (!good || rename(part, to)) return remove(part), false;
    char tries[1100];
    if (UpdatePath(tries, sizeof(tries), home, "tries")) remove(tries);
    return true;
}
static void* UpdateThread(void*) {  // 4 MB to read and to add up: never on the game's own thread
    const bool good = UpdateKeep(UpdateHome(), g_up.is, g_up.size);
    __atomic_store_n(&g_up.checked, good ? 1 : -1, __ATOMIC_RELEASE);
    return nullptr;
}
static void UpdateFrame(double now, bool menu) {
    static const bool off = TEST_SWITCH("UPDATE_OFF");
    if (off) return;
    if (!g_up.at) g_up.at = now;
    if (!menu) g_up.menuAt = 0;
    else if (!g_up.menuAt) g_up.menuAt = now;
    if (!g_up.up && menu && now - g_up.menuAt > 3) {  // it runs: the loader may count from the beginning
        char p[1100];
        g_up.up = true;
        if (UpdatePath(p, sizeof(p), UpdateHome(), "tries")) remove(p);
        const char* from = getenv("H3LINKED_FROM");
        if (from && *from) LOG("this version came by itself; %s is in the game's own file (172)", from);
    }
    switch (g_up.step) {
        case UP_WAIT:
            if (menu && now - g_up.menuAt > 6) g_up.step = UpdateAsk(std::string(kUpdateUrl) + "update.json", nullptr, 10) ? UP_ASKED : UP_OVER;
            break;
        case UP_ASKED: {
            std::string text;
            const int r = UpdatePoll(&text);
            if (!r) break;
            g_up.step = UP_OVER;
            char part[1100];
            if (r < 0 || !UpdateHeard(text) || !UpdateMay() || !UpdatePath(part, sizeof(part), UpdateHome(), "part")) break;
            if (UpdateIsBad(UpdateHome(), g_up.is.c_str())) { LOG("...it didn't start here before: left alone (172)"), g_up.is.clear(); break; }
            if (UpdateAsk(std::string(kUpdateUrl) + "update.so?v=" + g_up.is, part, 600)) g_up.step = UP_FETCHES, LOG("...fetching it, %.1f MB (172)", g_up.size / 1048576.0);
            break;
        }
        case UP_FETCHES: {
            const int r = UpdatePoll(nullptr);
            if (!r) break;
            pthread_t t;
            g_up.step = r > 0 && !pthread_create(&t, nullptr, UpdateThread, nullptr) ? (pthread_detach(t), UP_CHECKS) : UP_OVER;
            if (g_up.step == UP_OVER) LOG("...it didn't come (172)");
            break;
        }
        case UP_CHECKS:
            if (const int c = __atomic_load_n(&g_up.checked, __ATOMIC_ACQUIRE)) {
                g_up.step = UP_OVER;
                if (c > 0) g_up.ready = g_up.is;
                LOG(c > 0 ? "...it's here, and signed by us: used from the next start on (172)" : "...what came isn't whole, or not signed by us: thrown away (172)");
            }
            break;
    }
    if (g_up.step != UP_OVER || g_up.said || g_up.is.empty() || menu || !UAlive(g_netPlayer)) return;
    g_up.said = true;
    NoticeSay(!g_up.ready.empty() ? TF("H3-Linked {1} is ready. Restart the game to use it", {g_up.ready}) : TF("H3-Linked {1} is out. Run the installer again to get it", {g_up.is}), 12);
}
