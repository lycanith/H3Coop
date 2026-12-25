// The hot dog copy keeps its gloves and clothes loaded on its own
#include "../src/h3coop.cpp"
#include <vector>
#include <string>
extern "C" void A64HookFunction(void* const, void* const, void** r) { if (r) *r = nullptr; }

struct FClass { const char* name; FClass* parent; };
static FClass kUnity{"Object", nullptr}, kGO{"GameObject", &kUnity}, kSFR{"SpawnedFromReference", &kUnity},
    kHandle{"ObjectHandle`1", nullptr}, kRef{"InternalReference", nullptr}, kStr{"String", nullptr};
struct FObj {
    FClass* k; void* mon; void* cached;
    void* handle;      // SpawnedFromReference.<Handle> (0x18); ObjectHandle._reference (0x18)
    FObj* go = nullptr;
    std::string name;
    std::vector<FObj*> sfrs;
};
static FObj* New(FClass* k, const char* name = "") { FObj* o = new FObj(); o->k = k; o->cached = (void*)1; o->name = name; return o; }
static void* MkArray(std::vector<FObj*> v) {
    char* a = (char*)calloc(1, 0x20 + 8 * v.size()); *(uint64_t*)(a + 0x18) = v.size();
    for (size_t i = 0; i < v.size(); i++) ((void**)(a + 0x20))[i] = v[i];
    return a;
}
static Il2CppString* MkStr(const char* s) {
    size_t n = strlen(s); auto* st = (Il2CppString*)calloc(1, sizeof(Il2CppString) + n * 2);
    st->length = (int)n; for (size_t i = 0; i < n; i++) st->chars[i] = s[i]; return st;
}
struct FakeMI { void* fn; };
static FakeMI g_getHandle{nullptr};
static int g_newHandles = 0;
static std::vector<FObj*> g_handlesMade;
static char g_fieldHandle[8], g_fieldRef[8];

// a body: the hot dog with two content parts (shirt, gloves)
static FObj* MakeBody(bool loaded, FObj* shirtRef, FObj* glovesRef) {
    FObj* go = New(&kGO, "Sosig");
    for (auto [nm, ref] : {std::pair<const char*, FObj*>{"Shirt(Clone)", shirtRef}, {"WearingGloves_Default", glovesRef}}) {
        FObj* part = New(&kGO, nm);
        FObj* s = New(&kSFR); s->go = part;
        if (loaded) { FObj* h = New(&kHandle); h->handle = ref; s->handle = h; }  // the original holds the content
        go->sfrs.push_back(s);
    }
    return go;
}

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    U.Object = (Il2CppClass*)&kUnity; U.cachedPtrOffset = offsetof(FObj, cached);
    il2cpp_object_get_class = [](Il2CppObject* o) { return (Il2CppClass*)((FObj*)o)->k; };
    il2cpp_class_get_parent = [](Il2CppClass* k) { return (Il2CppClass*)((FClass*)k)->parent; };
    il2cpp_class_get_name = [](Il2CppClass* k) { return ((FClass*)k)->name; };
    il2cpp_array_length = [](void* a) { return (uint32_t) * (uint64_t*)((char*)a + 0x18); };
    il2cpp_class_get_methods = [](Il2CppClass*, void**) -> const MethodInfo* { return nullptr; };  // get_Reference: by field
    il2cpp_class_get_field_from_name = [](Il2CppClass* k, const char* n) -> FieldInfo* {
        if (k == (Il2CppClass*)&kHandle && !strcmp(n, "_reference")) return (FieldInfo*)g_fieldRef;
        return nullptr;
    };
    il2cpp_field_get_offset = [](FieldInfo*) { return (size_t)offsetof(FObj, handle); };
    il2cpp_field_set_value = [](Il2CppObject* o, FieldInfo* f, void* v) {
        if (f == (FieldInfo*)g_fieldHandle) ((FObj*)o)->handle = v;
    };
    il2cpp_string_new = [](const char* s) { return (Il2CppString*)MkStr(s); };
    il2cpp_runtime_invoke = [](const MethodInfo* m, void* self, void** a, Il2CppObject** exc) -> Il2CppObject* {
        *exc = nullptr;
        if (m == (const MethodInfo*)&g_getHandle) {  // InternalReference.GetHandle: a new hold on that content
            if (((FObj*)self)->k != &kRef) { fprintf(stderr, "FAIL: GetHandle on a %s\n", ((FObj*)self)->k->name); return nullptr; }
            g_newHandles++; FObj* h = New(&kHandle); h->handle = self; g_handlesMade.push_back(h); return (Il2CppObject*)h;
        }
        fprintf(stderr, "FAIL: unexpected call\n"); return nullptr;
    };
    struct FakeM { void* fn; };
    H.mCompGameObject = (const MethodInfo*)new FakeM{(void*)+[](Il2CppObject* c, const MethodInfo*) { return (Il2CppObject*)((FObj*)c)->go; }};
    H.mGetName = (const MethodInfo*)new FakeM{(void*)+[](Il2CppObject* o, const MethodInfo*) { return MkStr(((FObj*)o)->name.c_str()); }};
    H.mGetComponentsInternal = (const MethodInfo*)new FakeM{(void*)+[](Il2CppObject* go, Il2CppObject*, bool, bool, bool, bool, void*, const MethodInfo*) {
        return MkArray(((FObj*)go)->sfrs);
    }};
    CH.tried = true; CH.sfrType = (Il2CppObject*)&kSFR; CH.fHandle = (FieldInfo*)g_fieldHandle;
    CH.getHandle = (const MethodInfo*)&g_getHandle;

    int fails = 0;
    auto check = [&](bool ok, const char* what) { printf("  %-70s %s\n", what, ok ? "OK" : "FAIL"); fails += !ok; };
    FObj* shirt = New(&kRef); FObj* gloves = New(&kRef);
    FObj* src = MakeBody(true, shirt, gloves);
    FObj* copy = MakeBody(false, nullptr, nullptr);  // a copy: no handles of its own
    int kept = OwnContentHandles((Il2CppObject*)copy, (Il2CppObject*)src);
    check(kept == 2 && g_newHandles == 2, "both content parts get their own hold on the content");
    FObj* h0 = (FObj*)copy->sfrs[0]->handle; FObj* h1 = (FObj*)copy->sfrs[1]->handle;
    check(h0 && h0 != src->sfrs[0]->handle && h1 && h1 != src->sfrs[1]->handle, "...new handles, not the original's (they're let go separately)");
    check(h0 && h0->handle == shirt && h1 && h1->handle == gloves, "...on the same content as the original's matching part");
    // parts in another order in the copy: matched by name
    FObj* copy2 = MakeBody(false, nullptr, nullptr); std::swap(copy2->sfrs[0], copy2->sfrs[1]);
    OwnContentHandles((Il2CppObject*)copy2, (Il2CppObject*)src);
    check(copy2->sfrs[0]->handle && ((FObj*)copy2->sfrs[0]->handle)->handle == gloves, "parts in another order: matched by name");
    // the original isn't loaded yet: nothing to take (and nothing crashes)
    FObj* bare = MakeBody(false, nullptr, nullptr); FObj* copy3 = MakeBody(false, nullptr, nullptr);
    int before = g_newHandles;
    check(OwnContentHandles((Il2CppObject*)copy3, (Il2CppObject*)bare) == 0 && g_newHandles == before, "original without loaded content: none taken");
    printf(fails ? "SOME FAILED\n" : "ALL OK\n");
    _exit(fails ? 1 : 0);  // the fake objects are never freed: no leak report
}
