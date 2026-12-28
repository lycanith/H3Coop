// The shared grids' rules: two games, one storage, both taking and putting at random, with messages that take their time
#include "../src/h3coop.cpp"
#include <random>
#include <array>
#include <unistd.h>
extern "C" void A64HookFunction(void* const, void* const, void** r) { if (r) *r = nullptr; }

struct Thing { int page, x, y; std::vector<int> ids; };  // a stack of numbered objects; ids are unique
struct Game {
    SharedGrid g;
    std::vector<Thing> grid;
    std::vector<int> hand;                     // everything this player holds (each by its id)
    std::vector<int> elsewhere;                // host: found another place
    std::deque<std::pair<double, std::string>> in;
    int made = 0;
};
static Game A, B, C, *me, *other;  // A hosts; C: a second guest, only in "three"
static double g_clock = 0;
static std::mt19937 rnd;
static int g_sent = 0, g_pins = 0;
static std::vector<std::vector<int>*> g_taken;

static bool named = false;
static std::string Text(const std::vector<int>& ids) {
    std::string s = "{\"contents\":{\"Objects\":[", idx;
    for (size_t i = 0; i < ids.size(); i++) {
        s += std::string(i ? "," : "") + "{\"ItemDef\":\"extref://base/Round" + (named ? std::to_string(ids[i]) : "") + "\",\"InstanceSeed\":" + std::to_string(ids[i]) + "}";
        idx += (i ? "," : "") + std::to_string(i);
    }
    s += "],\"Affixments\":[";
    if (ids.size() > 1) s += "{\"ObjectIndices\":[" + idx + "],\"IsMultiGrab\":true}";
    return s + "]},\"rectMin\":[0,0],\"rectSize\":[1,1]}";
}
static std::vector<int> Ids(const std::string& js) {
    std::vector<int> v;
    J j;
    if (JParse(js, &j)) for (auto& o : j.get("contents")->get("Objects")->a) v.push_back(atoi(o.get("InstanceSeed")->v.c_str()));
    return v;
}
static Thing* At(Game& g, int p, int x, int y) { for (auto& t : g.grid) if (t.page == p && t.x == x && t.y == y) return &t; return nullptr; }
static void Cut(Game& g, Thing* t) { g.grid.erase(g.grid.begin() + (t - g.grid.data())); }

static bool three = false;
static void Play(Game& g) {
    me = &g; other = &g == &A ? &B : &A; g_cfg.mode = &g == &A ? Config::HOST : Config::JOIN;
    if (!three) return;
    g_myNumber = &g == &C ? 2 : 1; g_inLobby = 6; g_who = &g == &C ? 2 : 1; g_to = 0;
}
static void Run(Game& g, double now) {
    Play(g);
    while (!g.in.empty() && g.in.front().first <= now) { FromFriend m(g.in.front().second.substr(1)); if (three) m.who = &g == &A ? g.in.front().second[0] : g_myNumber; g.g.in.push_back(m); g.in.pop_front(); }
    g_gridWork = 0; g.g.scanned = -1;
    RunGrid(g.g, now);
}
// ==== a fake game for the storage's pages: lists, a storage machine, its page count ====
#define FLD(o, off, T) (*(T*)((char*)(o) + (off)))
struct K { const char* name; };
static K kList{"List`1"}, kInv{"InventorySaveData"}, kAny{"Object"};
struct FakeMI { void* fn; const char* name; int argc; };
static FakeMI mAdd{nullptr, "Add", 1}, mRemoveAt{nullptr, "RemoveAt", 1}, mRead{nullptr, "Read", 3}, mCount{nullptr, "UpdatePageCount", 0}, mNone{nullptr, "x", 0}, mIface{nullptr, "UpdateInterface", 0};
static int g_ifaces = 0;
static void* Obj(K* k) { void** o = (void**)calloc(1, 0x200); o[0] = k; o[2] = o; return o; }
static void* List() { void* l = Obj(&kList); char* a = (char*)calloc(1, 0x20 + 8 * 400); FLD(a, 0x18, uint64_t) = 400; FLD(l, 0x10, void*) = a; return l; }
static int& Size(void* l) { return FLD(l, 0x18, int); }
static void*& At(void* l, int i) { return FLD(FLD(l, 0x10, char*), 0x20 + 8 * i, void*); }
static void Add(void* l, void* o) { At(l, Size(l)++) = o; }
static void RemoveAt(void* l, int i) { for (int k = i; k + 1 < Size(l); k++) At(l, k) = At(l, k + 1); Size(l)--; }
static void* Page(int w, int h) { void* p = Obj(&kAny); FLD(p, 0x10, int) = w; FLD(p, 0x14, int) = h; FLD(p, 0x18, void*) = List(); return p; }
static void *g_pages, *g_inv, *g_ventos, *g_scopes;
static int g_validPages = 3;  // the ones that were bought
static void GamePageCount() {  // as the game's InVentO.UpdatePageCount does it
    while (Size(g_pages) < g_validPages) Add(g_pages, Page(12, 8));
    for (int i = Size(g_pages) - 1; i >= g_validPages; i--)
        if (!Size(FLD(At(g_pages, i), 0x18, void*))) RemoveAt(g_pages, i);
}
static void FakeGame() {
    static std::vector<Il2CppObject*> pins(1);
    il2cpp_gchandle_new = [](Il2CppObject* o, bool) { pins.push_back(o); return (GcHandle)(pins.size() - 1); };
    il2cpp_gchandle_get_target = [](GcHandle h) { return pins[(size_t)h]; };
    il2cpp_gchandle_free = [](GcHandle h) { pins[(size_t)h] = nullptr; };
    il2cpp_array_length = [](void* a) { return (uint32_t)FLD(a, 0x18, uint64_t); };
    il2cpp_object_get_class = [](Il2CppObject* o) { return *(Il2CppClass**)o; };
    il2cpp_class_get_name = [](Il2CppClass* k) { return ((K*)k)->name; };
    il2cpp_class_get_methods = [](Il2CppClass* k, void** it) -> const MethodInfo* { FakeMI* l[] = {&mAdd, &mRemoveAt}; size_t i = (size_t)*it; if (k != (Il2CppClass*)&kList || i > 1) return nullptr; *it = (void*)(i + 1); return (const MethodInfo*)l[i]; };
    il2cpp_method_get_name = [](const MethodInfo* m) { return ((FakeMI*)m)->name; };
    il2cpp_method_get_param_count = [](const MethodInfo* m) { return (uint32_t)((FakeMI*)m)->argc; };
    il2cpp_string_new = [](const char* s) { size_t n = strlen(s); auto* st = (Il2CppString*)calloc(1, sizeof(Il2CppString) + n * 2 + 2); st->length = (int)n; for (size_t i = 0; i < n; i++) st->chars[i] = s[i]; return st; };
    il2cpp_field_static_get_value = [](FieldInfo* f, void* out) { if (f == (FieldInfo*)1) *(int*)out = 0; else if (f == (FieldInfo*)2) *(void**)out = g_scopes; else *(void**)out = g_ventos; };
    il2cpp_runtime_invoke = [](const MethodInfo* mi, void* self, void** a, Il2CppObject** exc) -> Il2CppObject* {
        auto* m = (FakeMI*)mi; *exc = nullptr;
        if (m == &mAdd) Add(self, a[0]);
        else if (m == &mRemoveAt) RemoveAt(self, *(int*)a[0]);
        else if (m == &mCount) GamePageCount();
        else if (m == &mIface) g_ifaces++;
        else if (m == &mRead) {
            J j; JParse(ManagedToUtf8((Il2CppString*)a[0]), &j);
            if (a[1] == SG.pageType) return (Il2CppObject*)Page(atoi(j.get("gridSize")->a[0].v.c_str()), atoi(j.get("gridSize")->a[1].v.c_str()));
            void* it = Obj(&kAny); FLD(it, 0x10, void*) = Obj(&kAny); return (Il2CppObject*)it;
        }
        return nullptr;
    };
    EA.fIndex = (FieldInfo*)1; EA.fScopes = (FieldInfo*)2; EA.fInventos = (FieldInfo*)3; EA.offComps = 0x18;
    EA.mSavePage = EA.mChangePage = EA.mInterface = (const MethodInfo*)&mNone; EA.mPageCount = (const MethodInfo*)&mCount;
    EA.offGrid = 0x20; EA.offTarget = 0x118; EA.offShowing = 0x11c; EA.offChanging = 0x128; EA.offStored = 0x120;
    NA.mDeserialize = (const MethodInfo*)&mRead;
    SG.pageType = (Il2CppObject*)1; SG.itemType = (Il2CppObject*)2; SG.offPages = 0x20; SG.offItems = 0x18; SG.offPageSize = 0x10;
    SG.offContents = 0x10; SG.offObjects = 0x20; SG.offMin = 0x20; SG.offSize = 0x28; SG.mDirty = (const MethodInfo*)&mNone;
    g_pages = List(); g_inv = Obj(&kInv); FLD(g_inv, 0x20, void*) = g_pages;
    char* e = (char*)calloc(1, 0x20 + 24); FLD(e, 0x18, uint64_t) = 1; FLD(e, 0x20 + 8, void*) = e; FLD(e, 0x20 + 16, void*) = g_inv;
    void *d = Obj(&kAny), *s = Obj(&kAny); FLD(d, 0x18, void*) = e; FLD(d, 0x20, int) = 1; FLD(s, 0x18, void*) = d;
    g_scopes = List(); Add(g_scopes, s);
    g_ventos = List(); Add(g_ventos, Obj(&kAny));  // one machine, showing the first page; no grid in it
    EC.swapped = true; EC.index = 0; EC.ours = il2cpp_gchandle_new((Il2CppObject*)s, false);
}

static int Total() { return (int)(A.hand.size() + B.hand.size()); }

int main(int argc, char** argv) {
    setvbuf(stdout, nullptr, _IOLBF, 1 << 16);  // whole lines: a log line came down in the middle of a check's text, and ran.py missed it
    int rounds = argc > 1 ? atoi(argv[1]) : 300, bad = 0;
    il2cpp_gchandle_free = [](GcHandle h) { if (h) g_taken[(size_t)h - 1] = nullptr; };
    g_gridOps.ready = [](SharedGrid&) { return true; };
    g_gridOps.read = [](SharedGrid&, std::vector<GEntry>& out) {
        out.clear();
        for (size_t i = 0; i < me->grid.size(); i++) { Thing& t = me->grid[i]; out.push_back({t.page, t.x, t.y, 1, 1, (uint32_t)t.ids.size(), (uint64_t)(t.ids.empty() ? 0 : t.ids[0]), (int)i}); }
    };
    g_gridOps.json = [](SharedGrid&, const GEntry& e, std::string* js, uint32_t* n) { *js = Text(me->grid[e.index].ids); *n = (uint32_t)me->grid[e.index].ids.size(); return true; };
    g_gridOps.put = [](SharedGrid&, const GCell& c) { me->grid.push_back({c.page, c.x, c.y, Ids(c.json)}); me->made++; return true; };
    g_gridOps.drop = [](SharedGrid&, int p, int x, int y) { if (Thing* t = At(*me, p, x, y)) Cut(*me, t); };
    g_gridOps.clear = [](SharedGrid&, const std::vector<std::pair<int, int>>&) { me->grid.clear(); };
    g_gridOps.pages = [](SharedGrid&, std::vector<std::pair<int, int>>& p) { if (me == &A) p = {{12, 8}, {12, 8}}; };
    g_gridOps.elsewhere = [](SharedGrid&, const std::string& js) { for (int i : Ids(js)) me->elsewhere.push_back(i); return true; };
    static double delay = 0.05;
    g_gridOps.send = [](SharedGrid&, const std::string& b) {
        auto to = [&](Game& o) { double t = g_clock + delay; if (!o.in.empty() && o.in.back().first > t) t = o.in.back().first; o.in.push_back({t, std::string(1, me == &C ? 2 : 1) + b}); g_sent++; };
        if (!three || me != &A) return to(*other);
        if (g_to != 2) to(B);
        if (g_to != 1) to(C);
    };
    g_gridOps.inHand = [](const std::string&) -> GcHandle { return 0; };  // below: what was taken is found by its cell
    g_gridOps.destroy = [](GcHandle) {};

    // 1. single cases
    auto check = [&](bool ok, const char* what) { printf("  %-76s %s\n", what, ok ? "OK" : "FAIL"); bad += !ok; };
    {   // 76: the storage machine's tray: the game's own Update, with the friend's head when theirs is nearer
        struct Obj { void* k = (void*)1; char d[0xf8] = {}; };
        static Obj player, myHead, dogHead, vol, tray;
        static auto pos = [](void* o) -> Vec3& { return *(Vec3*)((char*)o + 0x40); };
        static void* fGetPos = (void*)+[](Il2CppObject* t, const MethodInfo*) { return pos(t); };
        static void* fDist = (void*)+[](Il2CppObject* v, Vec3 p, const MethodInfo*) { Vec3 c = pos(v); return fmaxf(0.f, sqrtf((p.x - c.x) * (p.x - c.x) + (p.z - c.z) * (p.z - c.z)) - 0.5f); };
        static Il2CppObject* seen = nullptr;  // whose head the game's Update looked at
        TR.tried = TR.ok = true; TR.offHead = 0x38; TR.offVolume = 0x78; TR.offOpen = 0x80; TR.mDist = (const MethodInfo*)&fDist; U.mGetPosition = (const MethodInfo*)&fGetPos;
        orig_InvUpdate = [](Il2CppObject* self, const MethodInfo*) {  // like the game's: open when the head is in, shut 1 m out
            Il2CppObject* h = *(Il2CppObject**)((char*)&player + 0x38); seen = h;
            float d = fmaxf(0.f, hypotf(pos(h).x - pos(&vol).x, pos(h).z - pos(&vol).z) - 0.5f); bool& open = *((bool*)self + 0x80);
            if (!open && d <= 0) open = true; else if (open && d >= 1) open = false; };
        *(Il2CppObject**)((char*)&player + 0x38) = (Il2CppObject*)&myHead; *(Il2CppObject**)((char*)&tray + 0x78) = (Il2CppObject*)&vol;
        g_trayPlayer.p = (Il2CppObject*)&player; g_dog.visible = true; g_dog.head = (Il2CppObject*)&dogHead; g_haveRemote = true;
        bool& open = *((bool*)&tray + 0x80);
        auto frame = [&]() { g_lastRecv = NowSec(); hk_InvUpdate((Il2CppObject*)&tray, nullptr); };
        pos(&myHead) = {5, 1.6f, 0}; pos(&dogHead) = {0.2f, 1.6f, 0}; frame();
        check(open && *(Il2CppObject**)((char*)&player + 0x38) == (Il2CppObject*)&myHead, "storage tray: the friend walks up to it: it opens here too, and your head stays yours (76)");
        pos(&dogHead) = {1.2f, 1.6f, 0}; frame();
        check(open, "...stays open while they're near it");
        pos(&myHead) = {0.1f, 1.6f, 0}; pos(&dogHead) = {6, 1.6f, 0}; frame();
        check(open && seen == (Il2CppObject*)&myHead, "...stays open when you come and they go");
        pos(&myHead) = {5, 1.6f, 0}; frame();
        check(!open, "...and shuts once neither of you is at it");
        setenv("TRAYOPEN_OFF", "1", 1); pos(&dogHead) = {0.2f, 1.6f, 0}; frame(); unsetenv("TRAYOPEN_OFF");
        check(!open, "(TRAYOPEN_OFF: as before, it opens only for you)");
        g_trayPlayer.p = nullptr; g_dog.visible = false; g_dog.head = nullptr; g_haveRemote = false; TR.ok = false; U.mGetPosition = nullptr;
    }
    auto fresh = [&](int items, int stack) {
        A = Game(); B = Game(); g_clock = 0; g_sent = 0; int id = 1;
        for (int i = 0; i < items; i++) { Thing t = {i / 8, i % 8, 0, {}}; for (int k = 0; k < stack; k++) t.ids.push_back(id++); A.grid.push_back(t); }
        Play(A); StartGrid(A.g);
        for (int i = 0; i < 400 && (!B.g.on || B.g.hold || !B.in.empty()); i++) g_clock += 0.011, Run(A, g_clock), Run(B, g_clock);
        Run(A, g_clock); Run(B, g_clock);
    };
    auto settle = [&]() { for (int i = 0; i < 60; i++) g_clock += 0.011, Run(A, g_clock), Run(B, g_clock); };
    auto same = [&]() {
        auto key = [](Game& g) { std::vector<std::vector<int>> v; for (auto& t : g.grid) { std::vector<int> k = {t.page, t.x, t.y, (int)t.ids.size()}; v.push_back(k); } std::sort(v.begin(), v.end()); return v; };
        return key(A) == key(B) && A.g.cells.size() == A.grid.size() && B.g.cells.size() == B.grid.size();
    };
    fresh(12, 1); check(same() && B.grid.size() == 12, "the joiner has what the host has, page by page");
    g_sent = 0; settle(); check(!g_sent, "nothing is sent while nothing happens");
    Cut(B, At(B, 0, 3, 0)); settle(); check(same() && A.grid.size() == 11 && g_sent == 2, "the joiner takes one: it's gone for the host; two small messages, not the whole storage");
    Cut(A, At(A, 0, 4, 0)); settle(); check(same() && B.grid.size() == 10, "the host takes one: it's gone for the joiner");
    B.grid.push_back({1, 7, 7, {99}}); settle(); check(same() && At(A, 1, 7, 7), "the joiner puts one in: the host has it");
    { int made = A.made + B.made; settle(); check(A.made + B.made == made, "and it isn't made anew again"); }
    static int destroyed = 0; destroyed = 0; g_gridOps.inHand = [](const std::string& n) -> GcHandle { g_taken.push_back(&A.hand); return n == "Round" ? (GcHandle)g_taken.size() : 0; };
    g_gridOps.destroy = [](GcHandle) { destroyed++; };
    Cut(A, At(A, 0, 5, 0)); Cut(B, At(B, 0, 5, 0)); settle(); check(same() && destroyed == 1, "both take the same one at once: one of you keeps it");
    A.grid.push_back({0, 5, 0, {50}}); B.grid.push_back({0, 5, 0, {51}}); settle();
    check(same() && At(A, 0, 5, 0)->ids[0] == 50 && At(B, 0, 5, 0)->ids[0] == 50 && A.elsewhere == std::vector<int>{51}, "both put one in the same place: both are kept, one somewhere else");
    fresh(2, 7); At(A, 0, 0, 0)->ids.pop_back(); At(B, 0, 0, 0)->ids.pop_back(); settle();
    check(same() && At(A, 0, 0, 0)->ids.size() == 5, "a stack of 7, each takes 1 at once: 5 are left");
    At(B, 0, 0, 0)->ids.pop_back(); settle(); At(B, 0, 0, 0)->ids.pop_back(); settle(); At(A, 0, 0, 0)->ids.pop_back(); settle();
    check(same() && At(B, 0, 0, 0)->ids.size() == 2, "then three more, one after the other: 2 are left");
    Cut(A, At(A, 0, 0, 0)); At(B, 0, 0, 0)->ids.pop_back(); settle(); check(same() && !At(A, 0, 0, 0), "the host takes a whole stack the joiner takes one of: it's gone for both");
    { std::string s = Text({1, 2, 3}); check(KeepObjects(&s, 2) && s.find("\"ObjectIndices\":[0,1]") != std::string::npos && KeepObjects(&s, 1) && s.find("IsMultiGrab") == std::string::npos, "a stack made smaller is still a proper stack, one of it isn't a stack"); }
    A = Game(); B = Game(); B.grid.push_back({0, 0, 0, {7}}); B.grid.push_back({0, 2, 0, {8}}); A.grid.push_back({0, 0, 0, {9}});
    g_gridOps.clear = [](SharedGrid&, const std::vector<std::pair<int, int>>&) {}; B.g.pod = A.g.pod = true;
    Play(A); StartGrid(A.g); settle();
    { std::vector<int> all = A.elsewhere; for (auto& t : A.grid) for (int i : t.ids) all.push_back(i); std::sort(all.begin(), all.end());
      check(same() && B.grid.size() >= 2 && A.grid.size() >= 2 && all.size() >= 2, "a pod both had put something in before they met: the same for both"); }
    // the pod leaves (the joiner's game stops listening), the next one comes to the same station, and the host puts something in it
    B.g.on = false; FreeCells(B.g); B.grid.clear(); A.grid.clear(); settle();
    Play(A); if (PodStartsOver(A.g, !getenv("POD_OFF"), false)) StartGrid(A.g);
    A.grid.push_back({0, 1, 1, {77}}); settle();
    check(same() && At(B, 0, 1, 1), "a new pod at the same station: what the host puts in shows for the joiner too (72)");
    g_gridOps.clear = [](SharedGrid&, const std::vector<std::pair<int, int>>&) { me->grid.clear(); };

    // 1b. what the friend holds is a copy here, and the storage takes it in by itself (ids below 0)
    static int swallowed = 0;
    g_gridOps.swallowed = [](SharedGrid&, std::vector<GEntry>& out) { for (size_t i = 0; i < me->grid.size(); i++) { bool c = false; for (int id : me->grid[i].ids) c |= id < 0; if (c) out.push_back({me->grid[i].page, me->grid[i].x, me->grid[i].y, 1, 1, (uint32_t)me->grid[i].ids.size(), 0, (int)i}), swallowed++; } };
    fresh(4, 3); g_sent = 0; A.grid.push_back({0, 6, 0, {-5}}); B.grid.push_back({1, 2, 0, {-6}}); settle();
    check(same() && A.grid.size() == 4 && !g_sent, "the storage takes in what your friend holds: it's out again, and nobody is told of a put");
    At(A, 0, 1, 0)->ids.push_back(-7); At(B, 0, 2, 0)->ids.push_back(-8); settle();
    check(same() && At(A, 0, 1, 0)->ids.size() == 3 && At(B, 0, 2, 0)->ids.size() == 3 && !g_sent, "the same onto a stack: the stack stays as it was");

    Cut(A, At(A, 0, 3, 0)); A.grid.push_back({0, 3, 0, {-9}}); settle();
    check(same() && A.grid.size() == 3 && !At(A, 0, 3, 0), "you take something out and it swallows theirs right there: yours doesn't come back");

    A.grid.push_back({1, 4, 0, {70, -10}}); { auto was = g_gridOps.swallowed; settle(); check(At(A, 1, 4, 0) && At(B, 1, 4, 0), "3317: a backpack just put in, with something of the friend's on it: it isn't thrown away (105)"); g_gridOps.swallowed = was; }
    {   // the game's own lock on the storage, for a guest who may not use it
        char grid[0x200] = {}; const size_t a = SG.offMayAdd, t = SG.offMayTake; SG.offMayAdd = 0x5c, SG.offMayTake = 0x5d; auto G = (Il2CppObject*)grid; grid[0x5c] = grid[0x5d] = 1;
        LockGrid(G, true, false, true); const bool shut = !grid[0x5c] && !grid[0x5d]; LockGrid(G, false, true, true); const bool slides = !grid[0x5c] && !grid[0x5d];
        LockGrid(G, false, false, false); const bool over = !grid[0x5c] && grid[0x5d]; LockGrid(G, false, false, true);
        check(shut && slides && over && grid[0x5c] && grid[0x5d], "2748: locked for a guest who may not; open again, but not while a page slides, and an overflow page takes nothing in (134)"); SG.offMayAdd = a, SG.offMayTake = t;
    }
    // HOSTSET_OFF: they can, as before
    static std::vector<int> gave; static int refused = 0;
    g_gridOps.giveBack = [](SharedGrid&, const std::string& js) { for (int i : Ids(js)) gave.push_back(i); };
    g_gridOps.idOf = [](GcHandle) { return 77u; }; g_gridOps.refuse = [](uint32_t id) { refused += id == 77; };
    auto may = [](bool on) { HG.on = on; HG.offAt = -1e9; g_hostSet.from = M.inSession = 5; g_hostSet.theirs = on; };
    auto whole = [&](size_t things, size_t stack) { bool ok = same() && A.grid.size() == things; for (auto& t : A.grid) ok = ok && t.ids.size() == stack; return ok; };
    may(true); fresh(6, 1); may(false); destroyed = refused = 0; gave.clear();
    Cut(B, At(B, 0, 3, 0)); settle();
    check(whole(6, 1) && destroyed == 1 && refused == 1, "not allowed: the joiner takes one: it's back in both, and what they took is gone (134)");
    B.grid.push_back({1, 7, 7, {99}}); settle();
    check(whole(6, 1) && gave == std::vector<int>{99} && A.elsewhere.empty(), "not allowed: the joiner puts one in: it comes back to them, and is nowhere in the host's (134)");
    { Play(B); Wr w = GridMsg(B.g, GO_DUMP); w.str(Text({98})); g_gridOps.send(B.g, w.s); settle(); }
    check(whole(6, 1) && A.elsewhere.empty(), "not allowed: what they left lying isn't stored either (134)");
    Cut(A, At(A, 0, 1, 0)); A.grid.push_back({1, 1, 1, {60}}); settle();
    check(same() && A.grid.size() == 6 && At(B, 1, 1, 1) && !At(B, 0, 1, 0), "not allowed: the host's own takes and puts still show for both (134)");
    g_gridOps.friends = [](const std::string& js) { for (int i : Ids(js)) if (i == 95) return true; return false; }; gave.clear();
    B.grid.push_back({1, 6, 7, {95}}); settle(); B.grid.push_back({1, 5, 7, {96}}); settle();
    check(whole(6, 1) && gave == std::vector<int>{96}, "3316: not allowed: a copy of the host's thing the joiner's storage took in doesn't come back as theirs; their own does (105)");
    g_gridOps.friends = nullptr;
    may(true); fresh(3, 5); may(false); destroyed = 0; gave.clear();
    At(B, 0, 0, 0)->ids.pop_back(); settle();
    check(whole(3, 5) && destroyed == 1 && gave.empty(), "not allowed: one off a stack: the stack is whole again, the one is gone (134)");
    At(B, 0, 1, 0)->ids.push_back(97); settle();
    check(whole(3, 5) && gave.size() == 1, "not allowed: one more onto a stack: it comes back to them (134)");
    destroyed = 0; Cut(A, At(A, 0, 2, 0)); Cut(B, At(B, 0, 2, 0)); settle();
    check(same() && A.grid.size() == 2 && destroyed == 1, "not allowed, both take the same one: the host has it (134)");
    may(true); fresh(6, 1); HG.on = false; HG.offAt = NowSec(); Cut(B, At(B, 0, 3, 0)); settle();
    check(same() && A.grid.size() == 5, "switched off just now: what was on its way still counts (134)");
    may(true); A.elsewhere.clear(); fresh(3, 1); B.grid.push_back({150, 1, 1, {61}}); B.grid.push_back({1, 200, 1, {62}}); B.grid.push_back({1, 11, 7, {63}}); settle();
    check(!At(A, 150, 1, 1) && !At(A, 1, 200, 1) && At(A, 1, 11, 7) && A.elsewhere.size() == 2, "a page that isn't there, a place outside of it: put somewhere else, no 150 new pages (134)");
    A.elsewhere.clear(); fresh(6, 1); Cut(A, At(A, 0, 3, 0)); settle();
    may(false); A.g.pod = B.g.pod = true; Cut(B, At(B, 0, 4, 0)); settle();
    check(same() && A.grid.size() == 4, "not allowed: a loot tube stays for both (134)");
    {   // at random: whatever they do, the host's things are what the host made of them
        int wrong = 0, lost = 0; named = true;
        for (int r = 0; r < rounds / 3; r++) {
            rnd.seed(9000 + r); delay = 0.01 + (rnd() % 20) * 0.01; may(true); fresh(14, 1); may(false); gave.clear();
            int next = 1000, put = 0, took = 0, mine = 0;
            for (int step = 0; step < 150; step++) {
                g_clock += 0.011 * (1 + rnd() % 4);
                for (Game* g : {&A, &B}) {
                    if (rnd() % 3 == 0) {
                        int p = rnd() % 2, x = rnd() % 8; Thing* t = At(*g, p, x, 0);
                        if (t) Cut(*g, t), took += g == &A; else g->grid.push_back({p, x, 0, {next}}), (g == &A ? put : mine)++, next += 1;
                    }
                    Run(*g, g_clock);
                }
            }
            for (int i = 0; i < 6; i++) settle();
            wrong += !same(); lost += (int)(A.grid.size() + A.elsewhere.size()) + took != 14 + put;
        }
        check(!wrong, "not allowed, at random: both show the same in the end (134)"); check(!lost, "not allowed, at random: the host's storage is what the host made of it (134)");
        named = false;
    }
    may(true); g_gridOps.idOf = nullptr; g_gridOps.refuse = nullptr; delay = 0.05;

    // 2. at random
    named = true;
    int wrong = 0, lostOrDoubled = 0, kept = 0;
    for (int r = 0; r < rounds; r++) {
        rnd.seed(r); delay = 0.01 + (rnd() % 20) * 0.01;
        g_gridOps.inHand = [](const std::string&) -> GcHandle { return 1; }; destroyed = 0;
        fresh(14, 1); int next = 1000, put = 0, took = 0;
        for (int step = 0; step < 150; step++) {
            g_clock += 0.011 * (1 + rnd() % 4);
            for (Game* g : {&A, &B}) {
                if (rnd() % 3 == 0) {
                    int p = rnd() % 2, x = rnd() % 8; Thing* t = At(*g, p, x, 0);
                    if (t) Cut(*g, t), took++; else g->grid.push_back({p, x, 0, {next++}}), put++;
                }
                Run(*g, g_clock);
                if (rnd() % 12 == 0) {  // it swallows what the other one holds
                    int p = rnd() % 2, x = rnd() % 8; Thing* t = At(*g, p, x, 0);
                    bool known = !t;  // not onto something put there so recently that the host hasn't answered
                    for (auto& c : g->g.cells) known |= t && c.page == p && c.x == x && !c.pend;
                    if (t && known) t->ids.push_back(-1); else if (!t) g->grid.push_back({p, x, 0, {-1}});
                }
                Run(*g, g_clock);
                // a look that ran out of its 2 ms goes on in the next frame, long before a hand gets there
                auto copies = [&]() { int n = 0; for (auto& t : g->grid) for (int id : t.ids) n += id < 0; return n; };
                for (int k = 0; k < 20 && copies(); k++) Run(*g, g_clock);
                kept += copies();
            }
        }
        for (int i = 0; i < 4; i++) settle();
        if (!same()) { if (wrong++ < 3) { printf("round %d: pend", r); for (auto& c : B.g.cells) if (c.pend) printf(" %d(%d,%d)%d", c.pend, c.page, c.x, c.away); printf(" A %d/%d B %d/%d\n", (int)A.grid.size(), (int)A.g.cells.size(), (int)B.grid.size(), (int)B.g.cells.size()); for (auto& c : B.g.cells) if (!At(B, c.page, c.x, c.y)) printf("   only known: %d %d serial %u %s\n", c.page, c.x, c.serial, c.name.c_str()); for (size_t i = 0; i < B.g.cells.size(); i++) for (size_t k = 0; k < i; k++) if (B.g.cells[i].page == B.g.cells[k].page && B.g.cells[i].x == B.g.cells[k].x) printf("   twice: %d %d serial %u %u\n", B.g.cells[i].page, B.g.cells[i].x, B.g.cells[i].serial, B.g.cells[k].serial); } }
        // everything that was ever there is in the storage or was taken (once)
        if ((int)(A.grid.size() + A.elsewhere.size()) + took - destroyed != 14 + put) lostOrDoubled++;
    }
    check(!wrong, "at random: both have the same in the end"); check(!lostOrDoubled, "at random: nothing doubled, nothing lost");
    check(swallowed > 100 && !kept, "at random: nothing the other one holds stays in the storage");

    // 2b. three at once: the host and two guests, the second one comes later
    {
        three = true; int wrong3 = 0, lost3 = 0, late = 0; const int n3 = std::max(20, rounds / 3);
        auto key = [](Game& g) { std::vector<std::array<int, 4>> v; for (auto& t : g.grid) v.push_back({t.page, t.x, t.y, t.ids.empty() ? 0 : t.ids[0]}); std::sort(v.begin(), v.end()); return v; };
        auto swallowedWas = g_gridOps.swallowed; g_gridOps.swallowed = nullptr;
        for (int r = 0; r < n3; r++) {
            rnd.seed(5000 + r); delay = 0.01 + (rnd() % 20) * 0.01; destroyed = 0; A = B = C = Game(); g_clock = 0; int next = 1000, put = 0, took = 0;
            for (int i = 0; i < 14; i++) A.grid.push_back({i / 8, i % 8, 0, {i + 1}});
            Play(A); { To to(1); StartGrid(A.g); }
            const int comes = 20 + rnd() % 60;
            for (int step = 0; step < 220; step++) {
                g_clock += 0.011 * (1 + rnd() % 4);
                if (step == comes) { Play(A); TellGridTo(A.g, 2); }
                for (Game* g : {&A, &B, &C}) {
                    if (g->g.on && !g->g.hold && step < 200 && rnd() % 4 == 0) {
                        int p = rnd() % 2, x = rnd() % 8; Thing* t = At(*g, p, x, 0);
                        if (t) Cut(*g, t), took++; else g->grid.push_back({p, x, 0, {next++}}), put++;
                    }
                    Run(*g, g_clock);
                }
            }
            for (int i = 0; i < 200; i++) { g_clock += 0.02; Run(A, g_clock), Run(B, g_clock), Run(C, g_clock); }
            late += !C.g.on;
            const bool eq = key(A) == key(B) && key(A) == key(C) && A.g.cells.size() == A.grid.size();
            if (!eq && wrong3++ < 3) printf("three, round %d: A %d B %d C %d\n", r, (int)A.grid.size(), (int)B.grid.size(), (int)C.grid.size());
            lost3 += (int)(A.grid.size() + A.elsewhere.size()) + took - destroyed != 14 + put;
        }
        check(!wrong3 && !late, "3010: three at the storage, one comes later, at random: all have the same in the end (22)");
        check(!lost3, "3011: ...nothing doubled, nothing lost (22)");
        three = false; g_who = g_myNumber = 1; g_inLobby = 0; g_to = 0; g_gridOps.swallowed = swallowedWas; delay = 0.05;
    }

    // 3. a magazine whose rounds are pressed out one by one
    {
        NetItem n; n.mirror.resize(6); double worst = 0; bool gone = false;
        auto row = [](int i) { Pose p = {0, -0.02f * i, 0, 0, 0, 0, 1}; return p; };  // where the i-th one rests
        std::vector<float> where;  // of each real round, as drawn
        for (int i = 0; i < 6; i++) n.mirror[i].cur = n.mirror[i].rel = row(i), n.mirror[i].curInit = true, where.push_back(n.mirror[i].cur.py);
        for (int out = 1; out <= 5; out++) {
            if (out != 3) ShiftMirror(n, out == 4 ? 2 : 1);  // the third one's packet was lost: the next says two
            else continue;
            for (int i = out; i < 6; i++) { double d = fabs(n.mirror[i - out].cur.py - where[i]); if (d > worst) worst = d; }
            gone = !n.mirror[6 - out].curInit;
        }
        check(worst < 1e-4 && gone, "five rounds pressed out of a magazine: no model jumps, also with a lost packet");
        ShiftMirror(n, -1); check(!n.mirror[0].curInit && fabs(n.mirror[1].cur.py - where[5]) < 1e-4, "one pressed back in: the others stay where they are");
    }
    // 4. a sandbox: what one has and the other hasn't
    {
        std::vector<SandboxThing> ours = {{0, 1, {0, 0, 0}}, {0, 1, {5, 0, 0}}, {0, 2, {1, 0, 0}}};
        SandboxList theirs = {{1, {0.1f, 0, 0}}, {1, {9, 0, 0}}, {1, {5.2f, 0, 0}}, {2, {30, 0, 0}}, {3, {2, 0, 0}}};
        auto l = SandboxLack(theirs, ours); std::sort(l.begin(), l.end());
        check(l == std::vector<uint16_t>({1, 4}), "sandbox: only what's missing is asked for (moved things aren't)");
    }
    // 5. the storage's pages, as the game keeps them: it throws empty ones beyond the bought ones away
    {
        FakeGame(); GridOps real = {}; real.ready = [](SharedGrid&) { return true; }; real.read = RealRead; real.json = [](SharedGrid&, const GEntry&, std::string*, uint32_t*) { return false; };
        real.put = RealPut; real.drop = RealDrop; real.clear = RealClear; real.pages = RealPages; real.send = [](SharedGrid&, const std::string&) {}; real.inHand = [](const std::string&) -> GcHandle { return 0; }; real.destroy = [](GcHandle) {};
        g_gridOps = real; g_cfg.mode = Config::JOIN; SharedGrid g; double now = NowSec();
        auto tell = [&](const std::string& m) { g.in.push_back(m); g_gridWork = 0; RunGrid(g, now += 0.02); };
        SharedGrid h; h.gen = 5;
        auto add = [&](uint32_t serial, int page, int x) { GCell c = {page, x, 0, 1, 1}; c.count = 1; c.json = Text({(int)serial}); Wr w = GridMsg(h, GO_ADD); w.u32(serial); w.u8(page), w.u8(x), w.u8(0), w.u8(1), w.u8(1); w.u32(1); w.str(c.json); tell(w.s); };
        Wr w = GridMsg(h, GO_RESET); w.u8(5); for (int i = 0; i < 5; i++) w.u8(i == 3 ? 10 : 12), w.u8(8);
        tell(w.s); add(1, 0, 0); add(2, 0, 1); add(3, 3, 0); add(4, 3, 1); add(5, 4, 2);
        Wr end = GridMsg(h, GO_END); end.u32(5); tell(end.s);
        std::vector<GEntry> l; RealRead(g, l); int on[5] = {}; for (auto& e : l) if (e.page < 5) on[e.page]++;
        check(l.size() == 5 && on[3] == 2 && on[4] == 1 && g.missing.empty(), "the joiner also gets what lies beyond the pages that were bought");
        check(FLD(At(g_pages, 3), 0x10, int) == 10, "a page is as big as the host's");
        g_scopes = List(); add(6, 1, 1);  // the save can't be written just now
        bool waits = g.missing.size() == 1; FakeGame(); now += 2; g_gridWork = 0; RunGrid(g, now);
        RealRead(g, l); bool there = false; for (auto& e : l) there |= e.page == 1 && e.x == 1;
        check(waits && there && g.missing.empty(), "what couldn't be shown at once is tried again");
        // 77: the friend turned the page: the squares that show which page it's on are redrawn
        EA.mInterface = (const MethodInfo*)&mIface; g_ifaces = 0; PagesFrame();
        Ev pe = {}; pe.a = 2; pe.b = 0 | 1u << 8; OnPageEvent(pe);
        check(g_ifaces == 1, "the friend turned the storage's page: the page squares show the new one (77)");
    }
    // 6. 105: the storage took in a copy of the friend's, and the page was turned before the next look: what lies there is a new object
    {
        g_net.clear(); g_seedsLost.clear(); g_seedsIn.clear(); g_pageShown.clear(); g_objSeedOff = 0x4c;
        SharedGrid g; g.on = g.told = true; g_cfg.mode = Config::JOIN;
        void* list = FLD(At(g_pages, 1), 0x18, void*); while (Size(list)) RemoveAt(list, 0);
        auto item = [&](int x, std::vector<int> seeds) { void *it = Obj(&kAny), *co = Obj(&kAny), *ob = List(); FLD(it, 0x10, void*) = co; FLD(co, 0x20, void*) = ob; FLD(it, 0x20, int) = x; FLD(it, 0x28, int) = FLD(it, 0x2c, int) = 1;
            for (int s : seeds) { void* o = Obj(&kAny); FLD(o, 0x4c, int) = s; Add(ob, o); } Add(list, it); };
        auto look = [&]() { std::vector<GEntry> out; SeedSwallowed(g, out); return out; };
        item(3, {-501, 77}); item(5, {88}); item(7, {601}); NoteSeed(g_seedsLost, -501); NoteSeed(g_seedsLost, 601); NoteSeed(g_seedsIn, 601);
        check(look().empty(), "3310: ...a page nobody had open: left alone (105)");
        g_pageShown[1] = NowSec(); auto o = look();
        check(o.size() == 1 && o[0].page == 1 && o[0].x == 3 && o[0].count == 2, "3311: a copy of the friend's on a page, its object long gone: known by its number, with what of yours it's joined to (105)");
        GCell c = {1, 3, 0, 1, 1}; c.count = 2; c.ident = (uint32_t)-501; g.cells.push_back(c);
        check(look().empty(), "3312: ...what both know of is left alone, and what you put in yourself (105)");
        check(RealFriends(Text({-501})) && !RealFriends(Text({88})) && !RealFriends(Text({601})), "3313: the same by what's written down of it: theirs, yours, yours again (105)");
        NetItem n; n.id = 5; n.mine = true; n.seed = -501; g_net.push_back(n);
        check(!RealFriends(Text({-501})), "3314: ...but not if you have one with that number yourself (105)"); g_net.clear();
        for (auto& s : g_seedsLost) s.at -= 11; check(!RealFriends(Text({-501})), "3315: ...nor later than 10 s (105)");
        g_seedsLost.clear(); g_seedsIn.clear();
    }
    printf("%d rounds, %d differed, %d with a wrong count\n%s\n", rounds, wrong, lostOrDoubled, bad ? "SOME FAILED" : "ALL OK");
    fflush(stdout); _exit(bad != 0);  // the fake game is never tidied up
}
