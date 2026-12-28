// The shared economy between two games over a lossy connection
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <cstdlib>
static bool g_lossless = false;
static ssize_t lossy_sendto(int fd, const void* b, size_t n, int fl, const struct sockaddr* a, socklen_t al) {
    if (!g_lossless && rand() % 100 < 30) return (ssize_t)n;
    return syscall(SYS_sendto, fd, b, n, fl, a, al);
}
#define sendto lossy_sendto
#include "../src/h3coop.cpp"
// What the frame loop's SendState sends, encrypted like everything, but past the simulated loss (the tests count on it arriving)
static void SendNoLoss(const void* p, size_t n) {
    NetFlush();  // what's waiting goes as before; this one alone, past the loss: 102
    g_lossless = true;
    NetSend(p, n);
    NetFlush();
    g_lossless = false;
}
#undef sendto
extern "C" void A64HookFunction(void* const, void* const, void** r) { if (r) *r = nullptr; }
#define FLD(o, off, T) (*(T*)((char*)(o) + (off)))
struct K { const char* name; };
static K kEco{"EconomySaveData"}, kXp{"ExperienceSaveData"}, kUp{"VendOsSaveData"}, kList{"List`1"}, kScope{"SaveDataScope"}, kAny{"Object"};
static void* Obj(K* k) { void** o = (void**)calloc(1, 0x200); o[0] = k; return o; }
static void* Arr(std::vector<void*> v) { char* a = (char*)calloc(1, 0x20 + 8 * v.size() + 8); FLD(a, 0, void*) = &kAny; FLD(a, 0x18, uint64_t) = v.size(); for (size_t i = 0; i < v.size(); i++) FLD(a, 0x20 + 8 * i, void*) = v[i]; return a; }
static Il2CppString* Mk(const char* s) { size_t n = strlen(s); auto* st = (Il2CppString*)calloc(1, sizeof(Il2CppString) + n * 2 + 2); st->length = (int)n; for (size_t i = 0; i < n; i++) st->chars[i] = s[i]; return st; }
static void* Word(const std::string& s) { static std::map<std::string, void*> all; void*& w = all[s]; if (!w) w = Mk(s.c_str()); return w; }
static void* List(std::vector<std::string> v) { std::vector<void*> p; for (auto& s : v) p.push_back(Word(s)); void* l = Obj(&kList); FLD(l, 0x10, void*) = Arr(p); FLD(l, 0x18, int) = (int)v.size(); return l; }
static std::vector<std::string> Words(void* up) { void* l = FLD(up, 0x20, void*); std::vector<std::string> v; for (int i = 0; i < FLD(l, 0x18, int); i++) v.push_back(ManagedToUtf8((Il2CppString*)FLD(FLD(l, 0x10, char*), 0x20 + 8 * i, void*))); return v; }
static void* Comps(int money, int xp, std::vector<std::string> ups) {
    void *e = Obj(&kEco), *x = Obj(&kXp), *u = Obj(&kUp);
    FLD(e, 0x20, int) = money; FLD(x, 0x20, int) = xp; FLD(u, 0x20, void*) = List(ups);
    std::vector<void*> cs = {e, x, u};
    char* entries = (char*)calloc(1, 0x20 + 24 * 3); FLD(entries, 0x18, uint64_t) = 3;
    for (int i = 0; i < 3; i++) { FLD(entries, 0x20 + i * 24, int) = i; FLD(entries, 0x20 + i * 24 + 8, void*) = Word("k"); FLD(entries, 0x20 + i * 24 + 16, void*) = cs[i]; }
    void* d = Obj(&kAny); FLD(d, 0x18, void*) = entries; FLD(d, 0x20, int) = 3; return d;
}
static void* Scope(const std::string& root, void* comps) { void* s = Obj(&kScope); FLD(s, 0x10, void*) = Mk(root.c_str()); FLD(s, 0x18, void*) = comps; return s; }
static void* g_scopes; static int g_index = 0, g_wallet[4] = {}, g_wrote = 0;
static void* g_ventos = nullptr;
static FieldInfo *fIndex = (FieldInfo*)1, *fScopes = (FieldInfo*)2, *fWallet = (FieldInfo*)3;
static int fails = 0;
static void Check(bool ok, const char* w) { printf("  %-74s %s\n", w, ok ? "OK" : "FAIL"); fails += !ok; }
static int Money() { int v[9]; ReadNumbers(v); return v[0]; }
static J P(const char* s) { J j; JParse(s, &j); return j; }
struct FakeMI { void* fn; };
#define MI(x) (const MethodInfo*)new FakeMI{(void*)(x)}
static bool g_pageTest = false;

#include "ecohub.inc"
#include "ecocrowd.inc"
#include "guard.inc"
static int g_work = 0;  // what the game takes long for, in this frame
int main(int argc, char** argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    bool host = !strcmp(argv[1], "host"); double secs = atof(argv[3]); srand(atoi(argv[4]));
    char cwd[256]; getcwd(cwd, sizeof(cwd));
    char cfg[200]; snprintf(cfg, sizeof(cfg), "test_friend=%s\ntest_port=%s\n", argv[1], argv[2]); ParseConfig(cfg, "test");
    il2cpp_array_length = [](void* a) { return (uint32_t)FLD(a, 0x18, uint64_t); };
    il2cpp_array_new = [](Il2CppClass*, auto n) -> decltype(il2cpp_array_new(nullptr, 0)) { char* z = (char*)calloc(1, 0x21 + n); FLD(z, 0x18, uint64_t) = n; return (decltype(il2cpp_array_new(nullptr, 0)))z; };
    il2cpp_array_get_byte_length = [](void* a) { return (uint32_t)(FLD(a, 0x18, uint64_t) * 8); };
    il2cpp_domain_get = []() { return (decltype(il2cpp_domain_get()))1; };
    il2cpp_domain_get_assemblies = [](auto, size_t* n) { static const Il2CppAssembly* one[1] = {(const Il2CppAssembly*)1}; *n = 1; return one; };
    il2cpp_assembly_get_image = [](const Il2CppAssembly*) { return (decltype(il2cpp_assembly_get_image(nullptr)))1; };
    il2cpp_class_from_name = [](auto, const char*, const char*) { return (Il2CppClass*)&kAny; };
    static std::vector<Il2CppObject*> pins(1);
    il2cpp_gchandle_new = [](Il2CppObject* o, bool) { pins.push_back(o); return (GcHandle)(pins.size() - 1); };
    il2cpp_gchandle_get_target = [](GcHandle h) { return pins[(size_t)h]; };
    il2cpp_gchandle_free = [](GcHandle h) { pins[(size_t)h] = nullptr; };
    il2cpp_object_get_class = [](Il2CppObject* o) { return *(Il2CppClass**)o; };
    il2cpp_class_get_name = [](Il2CppClass* k) { return ((K*)k)->name; };
    il2cpp_class_get_type = [](Il2CppClass* k) { return (const Il2CppType*)k; };
    il2cpp_type_get_object = [](const Il2CppType* t) { return (Il2CppObject*)t; };
    il2cpp_class_get_field_from_name = [](Il2CppClass*, const char* n) -> FieldInfo* { return strstr(n, "Ornaments") ? (FieldInfo*)0x20 : strstr(n, "Meat") ? (FieldInfo*)0x24 : strstr(n, "Metal") ? (FieldInfo*)0x28 : strstr(n, "Mustard") ? (FieldInfo*)0x2c : strstr(n, "Money") || strstr(n, "Experience") || strstr(n, "UploadedItems") ? (FieldInfo*)0x20 : nullptr; };
    il2cpp_field_get_offset = [](FieldInfo* f) { return (size_t)f; };
    il2cpp_field_static_get_value = [](FieldInfo* f, void* out) { if (f == fIndex) *(int*)out = g_index; else if (f == fScopes) *(void**)out = g_scopes; else if (f == (FieldInfo*)4) *(void**)out = g_ventos; else memcpy(out, g_wallet, 16); };
    il2cpp_field_static_set_value = [](FieldInfo* f, void* v) { if (f == fWallet) memcpy(g_wallet, v, 16); };
    il2cpp_gc_wbarrier_set_field = [](Il2CppObject*, void** at, void* v) { *at = v; };
    il2cpp_string_new = [](const char* s) { return Mk(s); };
    il2cpp_object_new = [](const Il2CppClass* k) { return (Il2CppObject*)Obj((K*)k); };
    il2cpp_runtime_invoke = [](const MethodInfo* m, void* self, void** a, Il2CppObject** exc) -> Il2CppObject* {
        *exc = nullptr;
        if (m == NA.mSerialize || m == NA.mDeserialize || m == EA.mPack || m == EA.mUnpack) g_work++, usleep(3000);
        if (m == EA.mScopeCtor) { FLD(self, 0x10, void*) = a[0]; FLD(self, 0x18, void*) = Comps(5, 1, {"mine"}); }
        else if (m == NA.mSerialize) { std::string s = "{\"UploadedItems\":["; bool f = true; for (auto& w : Words(a[0])) s += (f ? "\"" : ",\"") + w + "\"", f = false; return (Il2CppObject*)Mk((s + "]}").c_str()); }
        else if (m == NA.mDeserialize) { J j; JParse(ManagedToUtf8((Il2CppString*)a[0]), &j); std::vector<std::string> v; for (auto& x : j.get("UploadedItems")->a) v.push_back(x.v.substr(1, x.v.size() - 2)); void* u = Obj(&kUp); FLD(u, 0x20, void*) = List(v); return (Il2CppObject*)u; }
        else if (m == EA.mPack) { std::string t = ManagedToUtf8((Il2CppString*)a[0]); void* z = il2cpp_array_new(nullptr, t.size()); memcpy((char*)z + 0x20, t.data(), t.size()); return (Il2CppObject*)z; }
        else if (m == EA.mChangePage && g_pageTest) { if (!FLD(self, 0x128, bool)) FLD(self, 0x118, int) = *(int*)a[0]; }  // as the game's
        else if (m == EA.mUnpack) { std::string t((char*)a[0] + 0x20, FLD(a[0], 0x18, uint64_t)); return (Il2CppObject*)Mk(t.c_str()); }
        return nullptr;
    };
    SG.tried = true;  // the storage item by item: grid_test; here the old way, as a whole
    NA.tried = NA.ok = true; NA.mSerialize = MI(1); NA.mDeserialize = MI(2); NA.mJsonSettings = nullptr;
    EA.tried = EA.ok = true; EA.fIndex = fIndex; EA.fScopes = fScopes; EA.fWallet = fWallet; EA.Scope = (Il2CppClass*)&kScope;
    EA.offRoot = 0x10; EA.offComps = 0x18; EA.offSettings = 0x20; EA.offDisposed = 0x28;
    EA.mScopeCtor = MI(3); EA.mScopeSave = MI(4); EA.mSetActive = MI(5); EA.mDirtySave = MI(6); EA.mPack = MI(7); EA.mUnpack = MI(8);
    orig_WriteFile = [](Il2CppString*, Il2CppString*, const MethodInfo*) { g_wrote++; };
    U.mGetActiveScene = MI(+[](const MethodInfo*) { return (uint64_t)7; }); U.mSceneGetName = MI(+[](uint64_t, const MethodInfo*) { return Mk("Hub"); });
    il2cpp_class_get_methods = [](Il2CppClass*, void**) -> const MethodInfo* { return nullptr; };  // no part of the save can be made here; ecohub.inc: can
    if (argc > 5 && !strcmp(argv[5], "guard")) return GuardTest(host, secs);
    if (argc > 5 && !strcmp(argv[5], "crowd")) return EcoCrowd(host, secs, cwd);
    if (argc > 5) return HubTest(host, secs);
    std::string root = std::string(cwd) + "/SaveData/Profile0"; mkdir("SaveData", 0775); mkdir(root.c_str(), 0775);
    { FILE* f = fopen((root + "/eco.json").c_str(), "w"); fputs("own", f); fclose(f); }
    void* own = Scope(root, Comps(host ? 1000 : 5, host ? 70 : 1, {host ? "host" : "mine"}));
    void* sl = Obj(&kList); FLD(sl, 0x10, void*) = Arr({own}); FLD(sl, 0x18, int) = 1; g_scopes = sl;
    auto ups = []() { return FindComp("VendOsSaveData"); };
    auto add = [&](const char* w) { auto v = Words(ups()); v.push_back(w); FLD(ups(), 0x20, void*) = List(v); };
    auto has = [&](const char* w) { int n = 0; for (auto& x : Words(ups())) n += x == w; return n == 1; };
    if (host) {
        Check(JText(JMerge(P("{\"a\":1,\"l\":[1]}"), P("{\"a\":2,\"l\":[1,2]}"), P("{\"a\":1,\"l\":[1,3]}"), "")) == "{\"a\":2,\"l\":[1,3,2]}", "merge: what either of you changed is in");
        Check(JText(JMerge(P("[1,2]"), P("[2]"), P("[1,2,3]"), "")) == "[2,3]", "merge: what one took out stays out");
        { const J was = P("{\"Flags\":{\"a/FoundMerchant_1_PocketMeat\":2,\"a/FoundMerchant_0_StarterMeat\":1,\"a/x\":3}}"); J to = P("{\"Flags\":{\"a/FoundMerchant_1_PocketMeat\":1,\"a/FoundMerchant_0_StarterMeat\":2,\"a/x\":2}}"); const int n = KeepersStay(&to, was);
          Check(n == 1 && JText(to) == "{\"Flags\":{\"a/FoundMerchant_1_PocketMeat\":2,\"a/FoundMerchant_0_StarterMeat\":2,\"a/x\":2}}", "5961: a shopkeeper who died in your friend's game only stays in your save; one they rescued counts (125)"); }
        Check(JText(JMerge(P("{\"ObjectiveProgress\":{\"k\":3}}"), P("{\"ObjectiveProgress\":{\"k\":5}}"), P("{\"ObjectiveProgress\":{\"k\":4}}"), "")) == "{\"ObjectiveProgress\":{\"k\":6}}", "merge: progress of both adds up");
        // a storage page, as the game writes it: positions come out a little different every time
        auto it = [](int x, const char* def, const char* z) { return std::string("{\"contents\":{\"Objects\":[{\"ItemDef\":\"") + def + "\"}]},\"rectMin\":[" + std::to_string(x) + ",0],\"position\":[0.5," + z + "]}"; };
        auto page = [](std::vector<std::string> v) { std::string s = "{\"InventoryPages\":[{\"items\":["; for (size_t i = 0; i < v.size(); i++) s += (i ? "," : "") + v[i]; return P((s + "],\"Version\":0}]}").c_str()); };
        auto defs = [](const J& j) { std::string s; for (auto& x : j.get("InventoryPages")->a[0].get("items")->a) s += x.get("contents")->get("Objects")->a[0].get("ItemDef")->v.substr(1, 1); std::sort(s.begin(), s.end()); return s; };
        J base = page({it(0, "gun", "0.0"), it(1, "mag", "1e-9"), it(2, "vest", "0.0")});
        Check(defs(JMerge(base, page({it(1, "mag", "-4e-10"), it(2, "vest", "1e-9")}), page({it(0, "gun", "3e-9"), it(1, "mag", "2e-9"), it(2, "vest", "-2e-9")}), "")) == "mv", "storage: what the friend took is gone, the rest is there once");
        Check(defs(JMerge(base, page({it(1, "mag", "2e-10"), it(2, "vest", "0.0")}), page({it(0, "gun", "3e-9"), it(2, "vest", "-2e-9"), it(3, "hat", "0.0")}), "")) == "hv", "storage: both took something, one put something in");
        J deep = JMerge(base, page({it(0, "gun", "0.7"), it(1, "mag", "0.0"), it(2, "vest", "0.0")}), page({it(0, "gun", "3e-9"), it(1, "mag", "2e-9"), it(2, "vest", "0.0")}), "");
        Check(defs(deep) == "gmv" && JText(deep).find("0.7") != std::string::npos, "storage: an item changed by one of you keeps the change");
        Check(JNear(base, page({it(0, "gun", "1e-7"), it(1, "mag", "0"), it(2, "vest", "0.001")})) && !JNear(base, page({it(0, "gun", "0.0"), it(1, "mag", "0.0"), it(4, "vest", "0.0")})), "storage: rounding isn't a change, another cell is");
        // the Meatmas tree: every place is written anew each time, a little different
        auto orn = [](const char* what, const char* x) { return std::string("{\"Item\":\"") + what + "\",\"Position\":[" + x + ",1.5,0.25]}"; };
        auto tree = [](std::vector<std::string> v) { std::string s = "{\"Ornaments\":["; for (size_t i = 0; i < v.size(); i++) s += (i ? "," : "") + v[i]; return P((s + "]}").c_str()); };
        J known = tree({orn("ball", "0.5"), orn("star", "0.9"), orn("ball", "0.1")});
        J mineT = tree({orn("ball", "0.50001"), orn("ball", "0.10002"), orn("cane", "0.3")}), theirsT = tree({orn("ball", "0.49999"), orn("star", "0.90001"), orn("ball", "0.09999"), orn("bell", "0.7")});
        SnapToKnown(&mineT, known); SnapToKnown(&theirsT, known);
        J same = tree({orn("ball", "0.50001"), orn("star", "0.89999"), orn("ball", "0.10001")}); SnapToKnown(&same, known);
        Check(JEq(same, known), "tree: the same decorations are no change");
        Check(JEq(JMerge(known, mineT, theirsT, ""), tree({orn("ball", "0.5"), orn("ball", "0.1"), orn("bell", "0.7"), orn("cane", "0.3")})), "tree: what either hung up is there once, what one took down is gone");
        {   // its data is an array, not a list: changes are noticed all the same
            static K kOrn{"AttachedOrnament[]"}; void* c = Obj(&kUp); void *a1 = Arr({c}), *a2 = Arr({c, c}); FLD(a1, 0, void*) = FLD(a2, 0, void*) = &kOrn;
            FLD(c, 0x20, void*) = a1; uint32_t f1 = Finger((Il2CppObject*)c, g_docs[DOC_TREE]); FLD(c, 0x20, void*) = a2;
            Check(f1 != Finger((Il2CppObject*)c, g_docs[DOC_TREE]), "tree: a new decoration is noticed");
        }
        {   // work orders: what a kill changes is read straight from memory, the same as the game writes it
            static K kSet{"HashSet`1"}, kDict{"Dictionary`2"}, kSlots{"Slot[]"}, kEntries{"Entry[]"}, kStr{"String"}, kWo{"WorkOrderSaveData"};
            auto was = il2cpp_array_get_byte_length;
            il2cpp_array_get_byte_length = [](void* a) { K* k = FLD(a, 0, K*); return (uint32_t)(FLD(a, 0x18, uint64_t) * (k == &kSlots ? 16 : k == &kEntries ? 24 : 8)); };
            auto text = [](const char* t) { void* o = Mk(t); FLD(o, 0, void*) = &kStr; return o; };
            auto coll = [&](K* k, K* ak, size_t each, std::vector<std::pair<void*, int>> v, int free) {
                char* a = (char*)calloc(1, 0x20 + each * v.size()); FLD(a, 0, void*) = ak; FLD(a, 0x18, uint64_t) = v.size();
                for (size_t i = 0; i < v.size(); i++) { FLD(a, 0x20 + i * each + 8, void*) = v[i].first; if (each == 24) FLD(a, 0x20 + i * each + 16, int) = v[i].second; }
                void* c = Obj(k); FLD(c, 0x18, void*) = a; FLD(c, 0x20, int) = (int)v.size() - (each == 16 ? free : 0); FLD(c, 0x28, int) = free; return c;
            };
            Doc& d = g_docs[DOC_ORDERS]; void* wo = Obj(&kWo); uint32_t parts[11];
            d.klass = (Il2CppClass*)&kWo; d.at[0] = 0x20; d.at[7] = 0x28; Finger((Il2CppObject*)wo, d, d.part);
            FLD(wo, 0x20, void*) = coll(&kSet, &kSlots, 16, {{text("a"), 0}, {nullptr, 0}, {text("b"), 0}}, 1);
            FLD(wo, 0x28, void*) = coll(&kDict, &kEntries, 24, {{text("k"), 4}, {nullptr, 0}}, 1);
            d.read = P("{\"SeenWorkOrdersRefs\":[],\"ObjectiveProgress\":{\"k\":3},\"Version\":2}"); d.readOk = true;
            Finger((Il2CppObject*)wo, d, parts);
            Check(ReadChanged((Il2CppObject*)wo, d, parts) && JText(d.read) == "{\"SeenWorkOrdersRefs\":[\"a\",\"b\"],\"ObjectiveProgress\":{\"k\":4},\"Version\":2}", "work orders: read straight from memory, as the game writes them");
            memcpy(d.part, parts, sizeof(parts)); FLD(FLD(FLD(wo, 0x28, void*), 0x18, void*), 0x30, int) = 5; Finger((Il2CppObject*)wo, d, parts);
            Check(parts[0] == d.part[0] && parts[7] != d.part[7], "work orders: only the field that changed is looked at");
            FLD(wo, 0x28, void*) = coll(&kDict, &kEntries, 24, {{text("say \"hi\""), 1}}, 0); Finger((Il2CppObject*)wo, d, parts); bool odd = ReadChanged((Il2CppObject*)wo, d, parts);
            FLD(wo, 0x28, void*) = coll(&kDict, &kEntries, 24, {{text("k"), 1}}, 1); Finger((Il2CppObject*)wo, d, parts); bool wrong = ReadChanged((Il2CppObject*)wo, d, parts);
            Check(!odd && !wrong, "work orders: anything unusual is left to the game to write");
            d.klass = nullptr; d.at[0] = d.at[7] = 0; d.readOk = false; d.read = J(); il2cpp_array_get_byte_length = was;
        }
        // the machine showing it ignores everything while its page changes
        static void* vento = Obj(&kAny); static int saves = 0; static void *grid = Obj(&kAny), *vs = Obj(&kList), *none = Arr({}), *lst = Obj(&kList);
        FLD(grid, 0x10, void*) = (void*)1; FLD(vento, 0x10, void*) = (void*)1; FLD(vs, 0x10, void*) = Arr({vento}); FLD(vs, 0x18, int) = 1; FLD(lst, 0x10, void*) = none; FLD(vento, 0x20, void*) = grid; FLD(grid, 0x120, void*) = lst;
        g_ventos = vs; EA.fInventos = (FieldInfo*)4; EA.offGrid = 0x20; EA.offTarget = 0x118; EA.offShowing = 0x11c; EA.offChanging = 0x128; EA.offStored = 0x120; EA.offPlacing = 0; EA.mChangePage = MI(+[]() {}); EA.mSavePage = MI(+[]() {});
        std::string bogus = {(char)EC_EDIT, (char)DOC_INVENTORY};
        FLD(vento, 0x128, bool) = true; EconomyMessage(bogus); EconomyMessage(bogus);
        Check(g_ecoParked.size() == 2, "storage: a friend's change waits while the page is changing");
        EconomyFrame(nullptr); bool waits = g_ecoParked.size() == 2; FLD(vento, 0x128, bool) = false; EconomyFrame(nullptr);
        Check(waits && g_ecoParked.empty(), "storage: and is done right after");
        g_ventos = nullptr; EA.fInventos = nullptr; (void)saves;
        {   // work orders: only the one taken or given up is started or stopped, not all loaded again
            static void* wom = Obj(&kAny); static int reloads = 0;
            auto setList = [](void* m, size_t off, std::vector<void*> v) { void* l = Obj(&kList); FLD(l, 0x10, void*) = Arr(v); FLD(l, 0x18, int) = (int)v.size(); FLD(m, off, void*) = l; };
            auto mkDef = [](const char* ref) { void *d = Obj(&kAny), *data = Obj(&kAny); FLD(d, 0x18, void*) = Word(ref); FLD(d, 0x38, void*) = data; FLD(data, 0x10b, bool) = true; return d; };
            auto runData = [](const char* ref) { void* o = Obj(&kAny); FLD(o, 0x60, void*) = Word(ref); return o; };
            void *dA = mkDef("wo-a"), *dB = mkDef("wo-b"), *dC = mkDef("wo-c");
            setList(wom, 0x88, {dA, dB, dC});
            EA.WOM = (Il2CppClass*)&kAny; EA.offRunning = 0x78; EA.mReload = MI(30); EA.mOrderUI = MI(31); EA.offInstance = 0xf8; EA.offObjectives = 0x90;
            WOF.looked = true; WOF.offDefs = 0x88; WOF.offDefRef = 0x18; WOF.offDefData = 0x38; WOF.offWoRef = 0x60; WOF.offUnlocked = 0x10b; WOF.offCompleted = 0x10a;
            WOF.mStartDef = MI(32); WOF.mAbandon = MI(33); WOF.mDefLoad = MI(34);
            g_womSingle.h = il2cpp_gchandle_new((Il2CppObject*)wom, false);
            static auto prev = il2cpp_runtime_invoke;
            il2cpp_runtime_invoke = [](const MethodInfo* m, void* self, void** a, Il2CppObject** exc) -> Il2CppObject* {
                *exc = nullptr;
                char* l = FLD(wom, 0x78, char*);
                std::vector<void*> run; for (int i = 0; i < FLD(l, 0x18, int); i++) run.push_back(FLD(FLD(l, 0x10, char*), 0x20 + 8 * i, void*));
                auto put = [](std::vector<void*> v) { void* n = Obj(&kList); FLD(n, 0x10, void*) = Arr(v); FLD(n, 0x18, int) = (int)v.size(); FLD(wom, 0x78, void*) = n; };
                if (m == EA.mReload) reloads++;
                else if (m == WOF.mStartDef) { void* o = Obj(&kAny); FLD(o, 0x60, void*) = FLD(a[0], 0x18, void*); run.push_back(o); put(run); }
                else if (m == WOF.mAbandon) { run.erase(std::remove(run.begin(), run.end(), a[0]), run.end()); put(run); }
                else if (m != EA.mOrderUI && m != WOF.mDefLoad) return prev(m, self, a, exc);
                return nullptr;
            };
            auto refs = [&]() { std::string s; char* l = FLD(wom, 0x78, char*); for (int i = 0; i < FLD(l, 0x18, int); i++) s += ManagedToUtf8((Il2CppString*)FLD(FLD(FLD(l, 0x10, char*), 0x20 + 8 * i, void*), 0x60, void*)) + " "; return s; };
            setList(wom, 0x78, {runData("wo-a")});
            ShowOrders(P("{\"RunningWorkOrdersRefs\":[\"wo-a\"],\"SeenWorkOrdersRefs\":[]}"), P("{\"RunningWorkOrdersRefs\":[\"wo-a\",\"wo-b\"],\"SeenWorkOrdersRefs\":[\"wo-b\"]}"));
            Check(reloads == 0 && refs() == "wo-a wo-b ", "work orders: the friend took one: only that one starts here (38)");
            ShowOrders(P("{\"RunningWorkOrdersRefs\":[\"wo-a\"]}"), P("{\"RunningWorkOrdersRefs\":[\"wo-a\",\"wo-b\"]}"));
            Check(reloads == 0 && refs() == "wo-a wo-b ", "work orders: already running here (the echo): nothing is done");
            ShowOrders(P("{\"RunningWorkOrdersRefs\":[\"wo-a\",\"wo-b\"]}"), P("{\"RunningWorkOrdersRefs\":[\"wo-b\"]}"));
            Check(reloads == 0 && refs() == "wo-b ", "work orders: the friend gave one up: only that one stops here");
            ShowOrders(P("{\"RunningWorkOrdersRefs\":[\"wo-b\"],\"UnlockedWorkOrdersRefs\":[]}"), P("{\"RunningWorkOrdersRefs\":[],\"UnlockedWorkOrdersRefs\":[\"wo-c\"]}"));
            Check(reloads == 1, "work orders: something else changed too (unlocked): loaded again the game's way");
            ShowOrders(P("{\"RunningWorkOrdersRefs\":[\"wo-b\"]}"), P("{\"RunningWorkOrdersRefs\":[\"wo-b\",\"wo-x\"]}"));
            Check(reloads == 2, "work orders: one this game doesn't know: loaded again the game's way");
            FLD(FLD(dC, 0x38, void*), 0x10a, bool) = true;
            ShowOrders(P("{\"RunningWorkOrdersRefs\":[\"wo-b\"]}"), P("{\"RunningWorkOrdersRefs\":[\"wo-b\",\"wo-c\"]}"));
            Check(reloads == 3, "work orders: one that's finished here: loaded again the game's way");
            { const auto wasW = WOF; auto* c = EA.WOM; WOF.looked = false; EA.WOM = nullptr; LookUpFastOrders(); const bool early = WOF.looked; EA.WOM = c; LookUpFastOrders();
              Check(!early && WOF.looked, "work orders: asked for before the economy is there: asked again, not off for good (3733)"); WOF = wasW; }
            setenv("WOFAST_OFF", "1", 1); setList(wom, 0x78, {runData("wo-a")});
            ShowOrders(P("{\"RunningWorkOrdersRefs\":[\"wo-a\"]}"), P("{\"RunningWorkOrdersRefs\":[\"wo-a\",\"wo-b\"]}"));
            Check(reloads == 4 && refs() == "wo-a ", "work orders: WOFAST_OFF: loaded again as before");
            unsetenv("WOFAST_OFF");
            il2cpp_runtime_invoke = prev; EA.WOM = nullptr; EA.mReload = EA.mOrderUI = nullptr; EA.offRunning = 0; FreeHandle(g_womSingle.h);
        }
    }
    StartSession();
    // the storage's page, the same for both: two machines, as in the Hub
    static void *pv[2], *pvs = Obj(&kList), *pgrid = Obj(&kAny), *plst = Obj(&kList);
    for (auto& v : pv) { v = Obj(&kAny); FLD(v, 0x10, void*) = (void*)1; FLD(v, 0x20, void*) = pgrid; }
    FLD(pgrid, 0x10, void*) = (void*)1; FLD(plst, 0x10, void*) = Arr({}); FLD(pgrid, 0x120, void*) = plst;
    FLD(pvs, 0x10, void*) = Arr({pv[0], pv[1]}); FLD(pvs, 0x18, int) = 2;
    g_ventos = pvs; g_pageTest = true; EA.fInventos = (FieldInfo*)4; EA.offGrid = 0x20; EA.offTarget = 0x118; EA.offShowing = 0x11c; EA.offChanging = 0x128; EA.offStored = 0x120; EA.offPlacing = 0;
    EA.mChangePage = MI(5); EA.mSavePage = MI(6);
    auto pageOf = [&](int i) { return FLD(pv[i], 0x118, int); };
    {   // 3743 to 3745: told of a page while the one before still slides (PAGEWAIT_OFF)
        const auto pagesWas = g_pagesSeen; g_pagesSeen.clear(); const auto wait = [] { usleep(110000); PagesFrame(); }; wait();
        auto told = [&](int page) { Ev e = {}; e.a = (uint32_t)page; e.b = 1 | 2u << 8; OnPageEvent(e); };
        const int first = pageOf(1); auto slides = [&](bool on) { FLD(pv[1], 0x128, bool) = on; };
        told(2); wait(); slides(true); told(3); told(4); wait(); const int during = pageOf(1); slides(false); wait(); wait();
        Check(during == 2 && pageOf(1) == 4, "two quick turns of the friend's: the last one is shown when the first has slid in (3743)");
        slides(true); told(5); FLD(pv[1], 0x118, int) = 1; wait(); slides(false); wait(); Check(pageOf(1) == 1, "...but your own turn since then counts (3744)");
        slides(true); told(6); told(1); slides(false); wait(); Check(pageOf(1) == 1, "...and turned back to where you are: nothing more turns (3745)");
        FLD(pv[1], 0x118, int) = first; g_pagesSeen.clear(); (void)pagesWas; }
    double start = NowSec(); std::vector<bool> done(30); int most = 0, inReceive = 0, added = 0; double addAt = 12.0;
    auto at = [&](int i, double t) { if (done[i] || NowSec() - start < t) return false; done[i] = true; return true; };
    while (NowSec() - start < secs) {
        double t = NowSec() - start;
        if (!host && !g_havePeer) g_havePeer = ResolvePeer();
        g_work = 0; Receive(); inReceive += g_work;
        if (g_havePeer) { static uint32_t q = 0; StatePacket sp = {}; memcpy(sp.magic, "H3C1", 4); sp.version = kProtocol; sp.seq = ++q; sp.sceneHash = 7; sp.head = sp.left = sp.right = {0, 1, 0, 0, 0, 0, 1}; SendNoLoss(&sp, sizeof(sp)); }
        if (!host && t < 2) E.peerSession = 0;  // the event stream is late: the greeting comes before it
        SendEvents(false); EconomyFrame(nullptr); MsgPump(); PagesFrame();
        if (host && at(10, 3.0)) FLD(pv[1], 0x118, int) = 2;   // turned by the host
        if (!host && at(10, 4.5)) { Check(pageOf(1) == 2, "friend: the host turned the storage to page 3: here too"); FLD(pv[0], 0x118, int) = 3; }
        if (host && at(11, 6.0)) Check(pageOf(0) == 3 && pageOf(1) == 2, "host: the friend turned the other machine to page 4: here too, only that one");
        if (at(12, 6.5)) FLD(pv[1], 0x118, int) = host ? 4 : 5;  // both at once
        if (at(13, 8.5)) { Check(pageOf(1) == 4 || pageOf(1) == 5, host ? "host: both turned at once: one of the two pages" : "friend: both turned at once: one of the two pages"); printf("final page %d\n", pageOf(1)); }
        if (g_work > most) most = g_work;
        // both add things all the time, also while a change of the other's is being taken over
        if (added < 8 && t > addAt) { add(((host ? "h" : "j") + std::to_string(added++)).c_str()); addAt += 0.04 + 0.2 * (rand() % 100) / 100; }
        auto all = [&]() { bool ok = true; for (int i = 0; i < 8; i++) ok = ok && has(("h" + std::to_string(i)).c_str()) && has(("j" + std::to_string(i)).c_str()); return ok && Words(ups()).size() == 19; };
        if (host) {
            if (at(0, 9.8)) { Check(Money() == 800, "host: the friend's purchase is paid from its money"); FLD(FindComp("EconomySaveData"), 0x20, int) += 50; }
            if (at(1, 11.5)) add("host2");
            if (at(2, 17.5)) { Check(has("host") && has("host2") && has("join2") && !has("mine"), "host: uploads of both, each once; nothing of the friend's own save"); Check(all(), "host: what both added while the other's changes came in: all there once"); Check(!inReceive && most <= 1, "host: never more than one slow step in a frame, none while receiving"); }
            if (at(4, 14.0)) EcoChargeClass(50, "Scout");  // 94: a follower's own paid class
            if (at(3, 17.6)) Check(Money() == 707, "host: money counted once, and each one's class paid once from it (94)");
        } else {
            if (at(0, 8.0)) {
                Check(EC.live && Money() == 1000, "friend: plays on the host's money, though the greeting came early");
                int v[9]; ReadNumbers(v); Check(v[4] == 70, "friend: the host's experience");
                Check(FLD(FLD(FLD(FLD(own, 0x18, void*), 0x18, char*), 0x20 + 16, void*), 0x20, int) == 5, "friend: their own save in memory is untouched");
                hk_WriteFile(Mk((root + "/eco.json").c_str()), Mk("x"), nullptr); Check(g_wrote == 0, "friend: the game can't write into their own save");
                hk_WriteFile(Mk("/data/settings.json"), Mk("x"), nullptr); Check(g_wrote == 1, "friend: other files are written as always");
                struct stat st; Check(!stat("h3coop-session/Profile0/eco.json", &st) && FLD(FLD(g_scopes, 0x10, char*), 0x20, void*) != own, "friend: plays on a copy of their save");
                FLD(FindComp("EconomySaveData"), 0x20, int) -= 200;
            }
            if (at(1, 11.2)) { Check(Money() == 850, "friend: what the host earned is here"); add("join2"); }
            if (at(4, 13.0)) { FLD(FindComp("EconomySaveData"), 0x20, int) += 7; EcoRunStarting(); EcoChargeClass(100, "Soldier"); }  // earned in the same frame: not lost
            if (at(5, 17.1)) Check(Money() == 707, "friend: both classes paid from the host's money, once each, and what was earned meanwhile kept (94)");
            if (at(2, 17.2)) { Check(has("host") && has("host2") && has("join2"), "friend: uploads of both, each once"); Check(all(), "friend: what both added while the other's changes came in: all there once"); Check(!inReceive && most <= 1, "friend: never more than one slow step in a frame, none while receiving"); }
            if (at(3, 17.8)) {
                EconomyMenu();
                Check(FLD(FLD(g_scopes, 0x10, char*), 0x20, void*) == own && Money() == 5 && has("mine") && !g_ecoGuardFiles, "friend: back on their own save, as it was");
            }
        }
        NetFlush();  // the frame's end, as in the game: 102
        usleep(5000);
    }
    puts(fails ? "SOME FAILED" : "ALL OK");
    fflush(stdout); _exit(fails != 0);
}
