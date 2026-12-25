// Two-process test of item sharing
#include <sys/syscall.h>
#include <unistd.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/socket.h>
static int g_dropPct = getenv("DROP") ? atoi(getenv("DROP")) : 30;
static bool g_lossless = false;
static ssize_t lossy_sendto(int fd, const void* b, size_t n, int fl, const struct sockaddr* a, socklen_t al) {
    if (!g_lossless && rand() % 100 < g_dropPct) return (ssize_t)n;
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
#include <vector>
#include <string>
extern "C" void A64HookFunction(void* const, void* const, void** r) { if (r) *r = nullptr; }

struct FClass { const char* name; };
struct FObj {
    FClass* k; void* mon; void* cached;
    uint8_t pad[0x40];          // 0x18..0x58: fields the mod reads by offset
    Vec3 pos; Quat rot;
    bool active;
    FObj* parent;
    std::vector<FObj*> comps;   // for GameObjects
    FObj* tparent = nullptr;    // a GameObject's transform parent (copies are made in a holder)
    const char* name;
};
static FClass kGameObject{"GameObject"}, kTransform{"Transform"}, kMeshRenderer{"MeshRenderer"},
    kMeshFilter{"MeshFilter"}, kRigidbody{"Rigidbody"}, kJoint{"ConfigurableJoint"}, kFirearm{"FirearmBase"},
    kCollider{"BoxCollider"}, kAudioSrc{"AudioSource"}, kObj{"Obj"}, kArr{"Obj[]"}, kHandAnim{"HandAnimator"},
    kSwitcher{"GloveSwitcher"}, kGloveDef{"ItemWearableDef"}, kItem{"ItemDef"}, kGloves{"Gloves"}, kCompound{"CompoundRigidbody"},
    kVrb{"VirtualRigidbody"}, kStorableT{"Storable"}, kPooper{"ResourcePooper"},
    // not Unity objects: a content reference (ItemDef.Prefab) and the handle loading gives
    kSpawner{"ItemSpawner"}, kDict{"Dictionary`2"}, kPlaying{"PlayingSound"}, kUnityObj{"Object"}, kRef{"InternalReference`1"}, kHandle{"ObjectHandle`1"};
static bool NonUnity(Il2CppClass* k) {
    return k == (Il2CppClass*)&kUnityObj || k == (Il2CppClass*)&kRef || k == (Il2CppClass*)&kHandle || k == (Il2CppClass*)&kDict || k == (Il2CppClass*)&kPlaying ||
           !strcmp(((FClass*)k)->name, "Obj[]");
}
static FObj* New(FClass* k, const char* name = "") {
    FObj* o = new FObj(); o->k = k; o->cached = (void*)1; o->rot = {0, 0, 0, 1}; o->active = true; o->name = name;
    return o;
}
static void* MkArray(std::vector<FObj*> v) {
    char* a = (char*)calloc(1, 0x20 + 8 * v.size()); *(FClass**)a = &kArr; *(void**)(a + 0x10) = (void*)1;
    *(uint64_t*)(a + 0x18) = v.size();
    for (size_t i = 0; i < v.size(); i++) ((void**)(a + 0x20))[i] = v[i];
    return a;
}
enum { OFF_HOLD = 0x20, OFF_DEF = 0x28, OFF_SP_T = 0x10 + 0x08 /* SoundParams.Transform */, OFF_GLOVES = 0x38,
       OFF_GLOVEDEF = 0x40, OFF_HAND = 0x24 };
#define FLD(o, off, T) (*(T*)((char*)(o) + (off)))

static FObj *g_player, *g_hand[2], *g_handT[2], *g_anim[2];
static std::vector<FObj*> g_fdefs, g_fprefabs;
static int g_instantiated = 0, g_destroyed = 0, g_prefabToggles = 0, g_gloveSets = 0;

static Il2CppObject* f_ih(Il2CppObject*, int h, const MethodInfo*) { return (Il2CppObject*)g_hand[h & 1]; }
static Il2CppObject* f_left(Il2CppObject*, const MethodInfo*) { return (Il2CppObject*)g_handT[0]; }
static Il2CppObject* f_right(Il2CppObject*, const MethodInfo*) { return (Il2CppObject*)g_handT[1]; }
static Il2CppObject* f_bone(Il2CppObject*, int h, int, const MethodInfo*) { return (Il2CppObject*)g_handT[h & 1]; }
static Il2CppObject* f_wearing(Il2CppObject* ha, const MethodInfo*) { return (Il2CppObject*)FLD(ha, OFF_GLOVES, FObj*); }
static Vec3 f_getPos(Il2CppObject* t, const MethodInfo*) { return ((FObj*)t)->pos; }
static Quat f_getRot(Il2CppObject* t, const MethodInfo*) { return ((FObj*)t)->rot; }
static void f_setPosRot(Il2CppObject* t, Vec3 p, Quat q, const MethodInfo*) { ((FObj*)t)->pos = p; ((FObj*)t)->rot = q; }
static Il2CppObject* f_self(Il2CppObject* o, const MethodInfo*) { return o; }  // transform == object
static Il2CppObject* f_compGo(Il2CppObject* c, const MethodInfo*) { FObj* o = (FObj*)c; return (Il2CppObject*)(o->parent ? o->parent : o); }
static Il2CppString* MkStr(const char* s) { size_t n = strlen(s); auto* st = (Il2CppString*)calloc(1, sizeof(Il2CppString) + n * 2); st->length = (int)n; for (size_t i = 0; i < n; i++) st->chars[i] = s[i]; return st; }
static Il2CppString* f_name(Il2CppObject* o, const MethodInfo*) { return MkStr(((FObj*)o)->name); }
// ItemDef.Prefab: a content reference; GetHandle loads it into a handle whose <Object> is the prefab
static Il2CppObject* f_prefab(Il2CppObject* def, const MethodInfo*) { return (Il2CppObject*)FLD(def, 0x30, FObj*); }
static int g_handlesTaken = 0;
static bool g_notLoaded = false;  // the content system has nothing yet
static Il2CppObject* f_getHandle(void* ref, void** args) {
    if (((FObj*)ref)->k != &kRef || !args[0] || !args[2] || *(int*)args[2] != 1) {
        fprintf(stderr, "FAIL: GetHandle called wrongly\n");
        return nullptr;
    }
    g_handlesTaken++;
    FObj* h = New(&kHandle, "handle");
    FLD(h, 0x38, FObj*) = g_notLoaded ? nullptr : FLD(ref, 0x20, FObj*);
    return (Il2CppObject*)h;
}
static Il2CppObject* f_invoke(const MethodInfo* m, void* self, void** args, Il2CppObject** exc) {
    *exc = nullptr;
    return ((Il2CppObject * (*)(void*, void**)) * (void**)m)(self, args);
}
static Il2CppObject* f_getComp(Il2CppObject* go, Il2CppObject* type, const MethodInfo*) {
    for (FObj* c : ((FObj*)go)->comps) if (c->cached && c->k == (FClass*)type) return (Il2CppObject*)c;
    return nullptr;
}
static bool f_activeSelf(Il2CppObject* go, const MethodInfo*) { return ((FObj*)go)->active; }
static bool f_inStorage(Il2CppObject*, const MethodInfo*) { return false; }
static void f_setActive(Il2CppObject* go, bool on, const MethodInfo*) {
    FObj* o = (FObj*)go;
    for (FObj* p : g_fprefabs) if (p == o) g_prefabToggles++;
    o->active = on;
}
static Il2CppObject* f_instantiate(Il2CppObject* src, const MethodInfo*) {
    FObj* s = (FObj*)src;
    if (s->active) { fprintf(stderr, "FAIL: prefab copied while active (its scripts would start)\n"); }
    FObj* go = New(&kGameObject, s->name);
    go->active = s->active;
    for (FObj* c : s->comps) { FObj* cc = New(c->k); cc->parent = go; go->comps.push_back(cc); }
    g_instantiated++;
    return (Il2CppObject*)go;
}
// Copies are made inside a switched-off holder (Instantiate(original, parent)), then moved out
static FObj* g_holder = nullptr;
static int g_badCopies = 0;
static Il2CppObject* f_instantiateIn(Il2CppObject* src, Il2CppObject* parent, bool worldSpace, const MethodInfo*) {
    if (worldSpace) { fprintf(stderr, "FAIL: copy placed in world space\n"); g_badCopies++; }
    FObj* s = (FObj*)src;
    if ((FObj*)parent != g_holder || g_holder->active) { fprintf(stderr, "FAIL: copy not made in the switched-off holder\n"); g_badCopies++; }
    FObj* go = New(&kGameObject, s->name);
    go->active = s->active;
    go->tparent = g_holder;
    for (FObj* c : s->comps) { FObj* cc = New(c->k); cc->parent = go; go->comps.push_back(cc); }
    g_instantiated++;
    return (Il2CppObject*)go;
}
static Il2CppObject* f_makeHolder(int, const MethodInfo*) { g_holder = New(&kGameObject, "holder"); return (Il2CppObject*)g_holder; }
static void f_setParent(Il2CppObject* t, Il2CppObject* p, bool, const MethodInfo*) { ((FObj*)t)->tparent = (FObj*)p; }
static void f_ddol(Il2CppObject*, const MethodInfo*) {}
struct FMeth { void* fn; const char* name; uint32_t pc; const char* t0; const char* t1; const char* t2; };
static FMeth g_fmeths[] = {  // like the game: Instantiate(original, parent) only exists as a generic
    {(void*)f_instantiate, "Instantiate", 2, "T", "UnityEngine.Transform", nullptr},
    {(void*)f_instantiate, "Instantiate", 3, "T", "UnityEngine.Transform", "System.Boolean"},
    {(void*)f_instantiateIn, "Instantiate", 3, "UnityEngine.Object", "UnityEngine.Transform", "System.Boolean"},
    {(void*)f_setParent, "SetParent", 2, "UnityEngine.Transform", "System.Boolean", nullptr},
};
static void* f_getComps(Il2CppObject* go, Il2CppObject* type, bool, bool, bool, bool, void*, const MethodInfo*) {
    std::vector<FObj*> live;
    for (FObj* c : ((FObj*)go)->comps)
        if (c->cached && (type == (Il2CppObject*)&kObj || c->k == (FClass*)type)) live.push_back(c);
    return MkArray(live);
}
static void f_destroy(Il2CppObject* o, const MethodInfo*) {
    FObj* x = (FObj*)o;
    if (x->k == &kRigidbody && x->parent)  // a joint still needs it
        for (FObj* c : x->parent->comps) if (c->k == &kJoint && c->cached) return;
    if (x->k == &kGameObject) for (FObj* c : x->comps) c->cached = nullptr;
    x->cached = nullptr;
    g_destroyed++;
}
static std::vector<FObj*> g_myStorables;  // FindObjectsByType(Storable): this game's loose items
static FObj *g_spawner, *g_pooper;
static void* f_findByType(Il2CppObject* type, int, int, const MethodInfo*) {
    if (type == (Il2CppObject*)&kPooper) return MkArray({g_pooper});
    return type == (Il2CppObject*)&kSpawner ? MkArray({g_spawner}) : MkArray(g_myStorables);
}
static void* f_findAll(Il2CppObject* type, const MethodInfo*) {
    return MkArray(g_fdefs);
}
static bool f_isChildOf(Il2CppObject* t, Il2CppObject* root, const MethodInfo*) {
    for (FObj* p = ((FObj*)t)->parent; p; p = p->parent) if (p == (FObj*)root) return true;
    return false;
}
// GloveSwitcher.SetGlovePerHand(def, hand): the ghost hand animator now wears new gloves of that def
static std::map<void*, FObj*> g_wearOf;
static std::map<FObj*, FObj*> g_putOn;  // ghost hand animator -> the def put on it
static Il2CppObject* f_getProperty(void* self, void**) { return (Il2CppObject*)g_wearOf[self]; }
static void* f_setGlove(void*, void** a) {
    Il2CppObject* def = (Il2CppObject*)a[0]; int hand = *(int*)a[1];
    g_gloveSets++;
    for (FObj* c : ((FObj*)g_dog.go)->comps)
        if (c->k == &kHandAnim && FLD(c, OFF_HAND, int) == hand) {
            FObj* gl = New(&kGloves, "Gloves(Clone)");
            FLD(c, OFF_GLOVES, FObj*) = gl;
            g_putOn[c] = (FObj*)def;
        }
    return nullptr;
}
static void f_storableStartOrig(Il2CppObject*, const MethodInfo*) {}
static GcHandle f_gc(Il2CppObject* o, bool) { return (GcHandle)o; }
static void f_gcfree(GcHandle) {}

struct FakeMI { void* fn; };
#define MI(fn) (const MethodInfo*)new FakeMI{(void*)(fn)}

static FObj* MakeItem(const char* defName, const char* prefabName) {
    FObj* def = New(&kItem, defName);
    FObj* prefab = New(&kGameObject, prefabName);
    for (FClass* k : {&kTransform, &kMeshFilter, &kMeshRenderer, &kRigidbody, &kJoint, &kFirearm, &kCollider, &kAudioSrc}) {
        FObj* c = New(k); c->parent = prefab; prefab->comps.push_back(c);
    }
    FObj* ref = New(&kRef, "ref"); ref->cached = (void*)0x1234;  // a plain C# object: "0x10" holds a string
    FLD(ref, 0x20, FObj*) = prefab;
    FLD(def, 0x30, FObj*) = ref;
    g_fdefs.push_back(def);
    g_fprefabs.push_back(prefab);
    return def;
}

static FObj* FindProxy(const char* prefabName) {
    for (auto& r : g_ritems) if (Alive(r.go) && !strcmp(((FObj*)r.go)->name, prefabName)) return (FObj*)r.go;
    return nullptr;
}

int main(int argc, char** argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    bool sender = !strcmp(argv[1], "host");
    int port = atoi(argv[2]); double secs = atof(argv[3]); srand(atoi(argv[4]));
    char cfg[200]; snprintf(cfg, sizeof(cfg), "test_friend=%s\ntest_port=%d\n", argv[1], port); ParseConfig(cfg, "test");
    il2cpp_array_length = [](void* a) { return (uint32_t) * (uint64_t*)((char*)a + 0x18); };
    il2cpp_object_get_class = [](Il2CppObject* o) { return (Il2CppClass*)((FObj*)o)->k; };
    il2cpp_class_get_name = [](Il2CppClass* k) { return ((FClass*)k)->name; };
    il2cpp_gchandle_new = f_gc; il2cpp_gchandle_free = f_gcfree;
    il2cpp_class_get_methods = [](Il2CppClass*, void** it) -> const MethodInfo* {
        size_t i = (size_t)*it; if (i >= sizeof(g_fmeths) / sizeof(g_fmeths[0])) return nullptr;
        *it = (void*)(i + 1); return (const MethodInfo*)&g_fmeths[i]; };
    il2cpp_method_get_name = [](const MethodInfo* m) { return ((const FMeth*)m)->name; };
    il2cpp_method_get_param_count = [](const MethodInfo* m) { return ((const FMeth*)m)->pc; };
    il2cpp_method_get_param = [](const MethodInfo* m, uint32_t i) { const FMeth* f = (const FMeth*)m; return (const Il2CppType*)(i == 0 ? f->t0 : i == 1 ? f->t1 : f->t2); };
    il2cpp_type_get_name = [](const Il2CppType* t) { return (char*)t; };
    U.Transform = (Il2CppClass*)&kTransform; U.mCreatePrimitive = MI(f_makeHolder); U.mDontDestroyOnLoad = MI(f_ddol);
    il2cpp_gchandle_get_target = [](GcHandle h) { return (Il2CppObject*)h; };
    il2cpp_class_get_parent = [](Il2CppClass* k) { return NonUnity(k) ? (Il2CppClass*)nullptr : (Il2CppClass*)&kUnityObj; };
    U.Object = (Il2CppClass*)&kUnityObj;
    il2cpp_runtime_invoke = f_invoke;
    il2cpp_string_new = [](const char* s) { return MkStr(s); };
    il2cpp_class_get_field_from_name = [](Il2CppClass* k, const char* n) {
        if (k == (Il2CppClass*)&kDict) return (FieldInfo*)(!strcmp(n, "_entries") ? 0x20 : !strcmp(n, "_count") ? 0x28 : 0);
        if (k == (Il2CppClass*)&kPlaying) return (FieldInfo*)(!strcmp(n, "Params") ? 0x20 : !strcmp(n, "FmodEventReference") ? 0x28 : 0);
        return (k == (Il2CppClass*)&kHandle && !strcmp(n, "<Object>k__BackingField")) ? (FieldInfo*)8 : (FieldInfo*)nullptr;
    };
    il2cpp_field_get_offset = [](FieldInfo* f) { return f == (FieldInfo*)8 ? (size_t)0x38 : (size_t)f; };
    U.mGetComponent = MI(f_getComp);
    U.cachedPtrOffset = offsetof(FObj, cached);
    U.mGetPosition = MI(f_getPos); U.mGetRotation = MI(f_getRot); U.mSetPosRot = MI(f_setPosRot);
    U.mPlayerLeft = MI(f_left); U.mPlayerRight = MI(f_right); U.mSetActive = MI(f_setActive); U.mGoGetTransform = MI(f_self);
    G.ok = true; G.tried = true; G.mGetInteractionHand = MI(f_ih); G.offAnimator = 0x50; G.mWearingGloves = MI(f_wearing);
    G.mGetBone = MI(f_bone);
    H.mCompTransform = MI(f_self); H.mCompGameObject = MI(f_compGo); H.mGetName = MI(f_name);
    H.mActiveSelf = MI(f_activeSelf); H.mInstantiate = MI(f_instantiate); H.mDestroyImmediate = MI(f_destroy);
    H.mGetComponentsInternal = MI(f_getComps); H.mFindAll = MI(f_findAll); H.componentType = (Il2CppObject*)&kObj;
    H.handAnimType = (Il2CppObject*)&kHandAnim; H.gloveSwitcherType = (Il2CppObject*)&kSwitcher; H.offHand = OFF_HAND;
    IT.tried = true; IT.ok = true; IT.gloveOk = true;
    IT.offHoldStorable = OFF_HOLD; IT.offStorableDef = OFF_DEF;
    IT.mGetPrefab = MI(f_prefab); IT.mIsChildOf = MI(f_isChildOf);
    IT.mInStorage = MI(f_inStorage); IT.mSetGlovePerHand = MI(f_setGlove); IT.mRefGetHandle = MI(f_getHandle);
    IT.storableType = (Il2CppObject*)&kStorableT; H.mFindByType = MI(f_findByType);
    IT.compoundType = (Il2CppObject*)&kCompound; IT.offCompRoot = 0x30; IT.offVrbStorable = 0x38;
    IT.itemDefType = (Il2CppObject*)&kItem; IT.gloveDefType = (Il2CppObject*)&kGloveDef;
    orig_StorableStart = f_storableStartOrig; IT.spawnerType = (Il2CppObject*)&kSpawner;
    g_spawner = New(&kSpawner, "Vendo"); g_spawner->pos = {2.f, 1.f, -0.5f};
    // a Recyclr's tray, far from the item spawner: what it pays out appears there while it's "pooping"
    IT.pooperType = (Il2CppObject*)&kPooper; IT.offPooperTable = 0x30; IT.offPooping = 0x50;
    g_pooper = New(&kPooper, "pooper"); FObj* tray = New(&kMeshRenderer, "Table"); tray->pos = {10.f, 1.f, 10.f}; FLD(g_pooper, 0x30, FObj*) = tray;
    AV.tried = true; S.ok = true;  // enemy/level sync: sync_test
    NA.tried = true;  // real shared items and sounds: net_test (here: look-alikes)

    FObj* pistolDef = MakeItem("Item_Pistol_M1911", "Pistol_M1911");
    MakeItem("Item_Knife", "Knife_Bowie");
    FObj* shotgunDef = MakeItem("Item_Shotgun", "Shotgun_Pump");
    // gloves: an item, and its nameless "wearable" part (which is what the worn gloves know)
    FObj* leatherItem = MakeItem("Gloves_Leather", "Gloves_Leather"); FObj* otherItem = MakeItem("Gloves_Other", "Gloves_Other");
    FObj* leather = New(&kGloveDef, ""); FObj* otherGl = New(&kGloveDef, ""); IT.offPropItem = 0x18;
    FLD(leather, 0x18, FObj*) = leatherItem; FLD(otherGl, 0x18, FObj*) = otherItem; g_wearOf[leatherItem] = leather; g_wearOf[otherItem] = otherGl; IT.mGetProperty = MI(f_getProperty);
    g_player = New(&kObj, "player");
    for (int h = 0; h < 2; h++) {
        g_hand[h] = New(&kObj, "hand"); g_handT[h] = New(&kTransform, "handT");
        g_anim[h] = New(&kHandAnim, "anim"); FLD(g_hand[h], 0x50, FObj*) = g_anim[h];
        FObj* gl = New(&kGloves, "Gloves");  // wearableDef: never filled in by the game
        FLD(g_anim[h], OFF_GLOVES, FObj*) = gl;
    }
    // the sender wears leather gloves in the right glove slot only, the left one is empty: the game puts them on both hands
    {
        FObj* slots = New(&kObj, "slots"); FLD(g_player, 0x40, FObj*) = slots;
        AV.readOk = true; AV.offSlots = 0x40; AV.offStorable = 0x20;
        for (int i = 0; i < WEAR_SLOTS; i++) AV.offSlot[i] = 0x18;  // empty
        AV.offSlot[6] = 0x20; AV.offSlot[7] = 0x28;
        if (sender) {
            FObj* slot = New(&kObj, "gloveRight"); FLD(slots, 0x28, FObj*) = slot;
            FObj* st = New(&kStorableT, "Gloves_Leather(Clone)"); FLD(st, OFF_DEF, FObj*) = leatherItem; FLD(slot, 0x20, FObj*) = st;
        }
    }
    g_handT[0]->pos = {-0.3f, 1.2f, 0.4f}; g_handT[1]->pos = {0.3f, 1.2f, 0.4f};
    g_handT[1]->rot = {0, 0.7071068f, 0, 0.7071068f};  // right hand turned 90 degrees
    // receiver's ghost: a hot dog with two hand animators (default gloves) and a glove switcher
    auto makeDog = [&]() {
        FObj* dog = New(&kGameObject, "Sosig(Clone)");
        for (int h = 0; h < 2; h++) {
            FObj* ha = New(&kHandAnim, "hand"); ha->parent = dog; FLD(ha, OFF_HAND, int) = h;
            FObj* gl = New(&kGloves, "Gloves"); FLD(ha, OFF_GLOVES, FObj*) = gl;
            dog->comps.push_back(ha);
        }
        FObj* sw = New(&kSwitcher, "switcher"); sw->parent = dog; dog->comps.push_back(sw);
        g_dog.go = (Il2CppObject*)dog; g_dog.visible = true;
        return dog;
    };
    FObj* firstDog = sender ? nullptr : makeDog();
    int setsBeforeRebuild = -1;
    (void)otherGl;
    // sender's items: storable == its transform, named like instances ("(Clone)")
    FObj* pistol = New(&kObj, "Pistol_M1911(Clone)"); FLD(pistol, OFF_DEF, FObj*) = pistolDef;
    FObj* slide = New(&kTransform, "slide"); slide->parent = pistol;
    // the knife is held through a compound: the hand holds the compound's storable; the knife is its main body
    FObj* knifeDef = g_fdefs[1];
    FObj* knife = New(&kObj, "Knife_Bowie(Clone)"); FLD(knife, OFF_DEF, FObj*) = knifeDef;
    FObj* knifeVrb = New(&kVrb, "vrb"); FLD(knifeVrb, 0x38, FObj*) = knife;
    FObj* affix = New(&kObj, "Affixment Root");
    FObj* comp = New(&kCompound, "compound"); comp->parent = affix; affix->comps.push_back(comp);
    FLD(comp, 0x30, FObj*) = knifeVrb;
    FObj* shotgun = New(&kObj, "Shotgun_Pump(Clone)"); FLD(shotgun, OFF_DEF, FObj*) = shotgunDef;
    FObj* farItem = New(&kObj, "Shotgun_Pump(Clone)"); FLD(farItem, OFF_DEF, FObj*) = shotgunDef;
    FObj* other = New(&kTransform, "door");  // a sound from something not held
    // a shop box: the same one sits on both games' shelves; the sender takes theirs
    FObj* boxDef = MakeItem("Item_StoreBox", "StoreBox");
    FObj* box = New(&kStorableT, "StoreBox(Clone)"); FLD(box, OFF_DEF, FObj*) = boxDef; box->pos = {0.35f, 1.15f, 0.45f};
    if (!sender) g_myStorables.push_back(box);  // the receiver's own box, on its shelf
    FObj* moduleDef = MakeItem("Item_MeatModule", "MeatModule"); FObj* strayDef = MakeItem("Item_Stray", "Stray");
    FObj* module = New(&kObj, "MeatModule(Clone)"); FLD(module, OFF_DEF, FObj*) = moduleDef; module->pos = {10.1f, 1.05f, 10.f};
    FObj* stray = New(&kObj, "Stray(Clone)"); FLD(stray, OFF_DEF, FObj*) = strayDef; stray->pos = {10.2f, 1.05f, 10.f};
    bool pooped = false, strayed = false;
    StartSession();
    double start = NowSec(); int phase = 0;
    Vec3 heldWorld = {}, shotgunAt = {};
    bool pistolProxyWhileHeld = false, shotgunSeen = false, knifeInHand = false, noKnifeWhileHeld = false, boxInHand = false;
    int failures = 0;
    while (NowSec() - start < secs) {
        double t = NowSec() - start;
        if (g_cfg.mode == Config::JOIN && !g_havePeer) g_havePeer = ResolvePeer();
        Receive();
        if (g_havePeer) {  // what the frame loop's SendState does (there's no real player here)
            static uint32_t seq = 0; StatePacket sp = {}; memcpy(sp.magic, "H3C1", 4); sp.version = kProtocol; sp.seq = ++seq; sp.sceneHash = 7;
            SendNoLoss(&sp, sizeof(sp));
        }
        if (!sender && t > 5.5 && setsBeforeRebuild < 0) { setsBeforeRebuild = g_gloveSets; makeDog(); }  // the ghost is built again
        if (!sender) {
            // the ghost's hands are where the sender's hands are
            g_smooth[1] = ReadPose((Il2CppObject*)g_handT[0]); g_smooth[2] = ReadPose((Il2CppObject*)g_handT[1]);
        }
        if (sender) {
            if (phase < 6) { pistol->pos = {0.32f, 1.15f, 0.55f}; pistol->rot = {0.1f, 0.2f, 0.0f, 0.9746794f}; }
            knife->pos = {-0.3f, 1.1f, 0.5f};
            if (phase == 0 && t > 0.8) {  // the Vendo spawns a shotgun
                phase = 1;
                shotgun->pos = {2.f, 0.5f, 1.f};
                g_itemSceneSince = NowSec() - 20;  // the level has been running for a while
                hk_StorableStart((Il2CppObject*)shotgun, nullptr);
                farItem->pos = {30.f, 0.f, 0.f};  // something an enemy dropped: not next to a spawner
                hk_StorableStart((Il2CppObject*)farItem, nullptr);
            }
            if (phase == 1 && t > 1.0) { phase = 2; FLD(g_hand[1], OFF_HOLD, FObj*) = pistol; }
            if (!pooped && t > 1.2) { pooped = true; FLD(g_pooper, 0x50, bool) = true; hk_StorableStart((Il2CppObject*)module, nullptr); }  // a withdrawal
            if (pooped && t > 1.25) FLD(g_pooper, 0x50, bool) = false;  // paid out: before the module is looked at
            if (!strayed && t > 4.0) { strayed = true; hk_StorableStart((Il2CppObject*)stray, nullptr); }  // long after
            if (phase == 2 && t > 2.5) phase = 4;
            if (phase == 4 && t > 3.0) { phase = 5; FLD(g_hand[0], OFF_HOLD, FObj*) = pistol; FLD(g_hand[1], OFF_HOLD, FObj*) = nullptr; }  // hand-over
            if (phase == 5 && t > 4.0) { phase = 6; FLD(g_hand[1], OFF_HOLD, FObj*) = affix; }
            if (phase == 6 && t > 5.0) { phase = 7; FLD(g_hand[0], OFF_HOLD, FObj*) = nullptr; pistol->pos = {1.f, 0.05f, 1.f}; pistol->rot = {0, 0, 0, 1}; }  // dropped
            if (phase == 7 && t > 5.5) { phase = 8; shotgun->cached = nullptr; }  // used up / gone
            if (phase == 8 && t > 6.0) { phase = 9; FLD(g_hand[1], OFF_HOLD, FObj*) = nullptr; }
            if (phase == 9 && t > 6.2) { phase = 10; FLD(g_hand[1], OFF_HOLD, FObj*) = box; }  // takes the shop box
            if (phase == 10 && t > 7.0) { phase = 11; FLD(g_hand[1], OFF_HOLD, FObj*) = nullptr; box->pos = {1.f, 0.05f, 1.f}; }  // puts it down
            if (phase < 10) box->pos = {0.35f, 1.15f, 0.45f};
            if (phase == 10) box->pos = g_handT[1]->pos;
        }
        ItemsFrame((Il2CppObject*)g_player, 7, true, 0.011f);
        MsgPump();
        if (!sender) {
            if (t > 1.9 && t < 2.0 && Alive(g_gitem[1].tr)) heldWorld = ((FObj*)g_gitem[1].tr.p)->pos;
            if (t > 1.5 && t < 4.5) {
                FObj* pp = FindProxy("Pistol_M1911");
                if (pp && pp->active) pistolProxyWhileHeld = true;
                if (FObj* sg = FindProxy("Shotgun_Pump")) { shotgunSeen = sg->active; shotgunAt = sg->pos; }
            }
            if (t > 6.5 && t < 6.7) boxInHand = Alive(g_gitem[1].go) && !strcmp(((FObj*)g_gitem[1].go)->name, "StoreBox(Clone)");
            if (t > 4.8 && t < 5.0) {
                knifeInHand = Alive(g_gitem[1].go) && !strcmp(((FObj*)g_gitem[1].go)->name, "Knife_Bowie");
                noKnifeWhileHeld = !FindProxy("Knife_Bowie");
            }
        }
        NetFlush();  // the frame's end, as in the game: 102
        usleep(11000);
    }
    if (sender) { printf("sender done\n"); _exit(0); }
    // ==== receiver checks ====
    auto check = [&](bool ok, const char* what) { printf("  %-62s %s\n", what, ok ? "OK" : "FAIL"); if (!ok) failures++; };
    printf("receiver: instantiated %d, destroyed %d, prefab on/off toggles %d, glove sets %d\n",
           g_instantiated, g_destroyed, g_prefabToggles, g_gloveSets);
    check(fabsf(heldWorld.x - 0.32f) < 0.01f && fabsf(heldWorld.y - 1.15f) < 0.01f && fabsf(heldWorld.z - 0.55f) < 0.01f,
          "held copy sits where the friend holds the pistol");
    check(knifeInHand, "knife held through a compound shown as the knife, right hand");
    check(!Alive(g_gitem[0].go), "pistol dropped -> left-hand copy gone");
    check(shotgunSeen && fabsf(shotgunAt.x - 2.f) < 0.01f && fabsf(shotgunAt.y - 0.5f) < 0.01f,
          "spawned shotgun shown where it was spawned");
    check(!FindProxy("Shotgun_Pump"), "shotgun gone in the friend's game -> gone here");
    check(!pistolProxyWhileHeld, "no extra world copy of the pistol while it's held");
    FObj* dropped = FindProxy("Pistol_M1911");
    check(dropped && dropped->active && fabsf(dropped->pos.x - 1.f) < 0.02f && fabsf(dropped->pos.y - 0.05f) < 0.02f,
          "dropped pistol shown on the floor where it landed");
    check(noKnifeWhileHeld && FindProxy("Knife_Bowie"), "knife: no world copy while held, one after letting go");
    check(boxInHand,
          "shop box in their hand: copied from our own box (shows the same product)");
    check(!box->active, "our own box is hidden (they took it off the shelf)");
    FObj* boxCopy = FindProxy("StoreBox(Clone)");
    check(boxCopy && boxCopy->active && fabsf(boxCopy->pos.x - 1.f) < 0.02f && fabsf(boxCopy->pos.z - 1.f) < 0.02f,
          "shop box put down: the same-looking copy lies where they put it");
    FObj* mod = FindProxy("MeatModule");
    check(mod && mod->active && fabsf(mod->pos.x - 10.1f) < 0.02f && fabsf(mod->pos.z - 10.f) < 0.02f,
          "a module the Recyclr paid out on its tray is shown there");
    check(!FindProxy("Stray"), "something on the tray long after the payout isn't shared");
    check(g_instantiated == 8, "8 copies: pistol, knife, box in hand; shotgun, dropped pistol, dropped knife, box, module");
    check(!UAlive((Il2CppObject*)FLD(pistolDef, 0x30, FObj*)) && UAlive((Il2CppObject*)pistolDef),
          "a content reference never counts as a live Unity object");
    check(g_handlesTaken == 4, "each item's model loaded once (pistol, knife, shotgun, module)");
    for (FObj* p : g_fprefabs) check(p->active, "prefab left active");
    check(g_holder && !g_holder->active && g_badCopies == 0, "every copy made in the switched-off holder (originals untouched)");
    check(g_prefabToggles == 0, "no original was switched off and on for copying");
    bool stripped = true;
    for (int h = 0; h < 2; h++) if (Alive(g_gitem[h].go))
        for (FObj* c : ((FObj*)g_gitem[h].go)->comps) {
            bool keep = c->k == &kTransform || c->k == &kMeshFilter || c->k == &kMeshRenderer;
            if (c->cached && !keep) stripped = false;
        }
    check(stripped, "copies keep only transform + mesh + renderer");
    auto wearsLeather = [&](FObj* dog) {
        int n = 0;
        for (FObj* c : dog->comps) if (c->k == &kHandAnim) n += g_putOn[c] == leather;
        return n == 2;
    };
    check(g_remoteItems.wear[6] == Fnv("Gloves_Leather") && g_remoteItems.wear[7] == Fnv("Gloves_Leather"),
          "one glove slot filled: that glove is sent for both hands");
    check(firstDog && wearsLeather(firstDog) && setsBeforeRebuild == 2, "ghost wears the friend's gloves on both hands (put on once)");
    check(wearsLeather((FObj*)g_dog.go) && g_gloveSets == 4, "ghost built again: the gloves are put on it again, once");
    bool noDef = true;
    for (FObj* c : ((FObj*)g_dog.go)->comps) if (c->k == &kHandAnim) noDef &= !FLD(FLD(c, OFF_GLOVES, FObj*), OFF_GLOVEDEF, FObj*);
    check(noDef, "...though the game never says which gloves those are (wearableDef empty)");
    {   // the model isn't loaded yet as the friend's item comes: shown once it is, in the hand and on the floor
        FObj* def = MakeItem("Late_Item", "Late_Prefab");
        (void)def;
        ScanItemDefs();
        g_lookAgainS = 0.05;
        g_notLoaded = true;
        for (int h = 0; h < 2; h++) g_remoteItems.slot[h] = ItemSlot();
        g_remoteItems.slot[0].defHash = Fnv("Late_Item"); g_remoteItems.slot[0].objHash = 77;
        g_ritems.clear();
        RemoteItem r; r.id = 9; r.defHash = Fnv("Late_Item"); r.objHash = 77;
        g_ritems.push_back(r);
        g_ritemScene = 7;
        int taken = g_handlesTaken;
        auto frame = [&] { g_lastItemRecv = g_ritems[0].lastSeen = NowSec(); UpdateGhostItems(true, 7, 0.011f); UpdateRemoteItems(7, 0.011f); };
        for (int i = 0; i < 5; i++) frame();
        check(!g_gitem[0].go && !g_ritems[0].go && g_handlesTaken == taken + 1, "a model that isn't loaded yet: nothing shown, asked for once, not every frame");
        g_notLoaded = false;
        for (int i = 0; i < 60; i++) { frame(); usleep(11000); }
        check(Alive(g_gitem[0].go) && g_gitem[0].shown, "...loaded a little later: shown in their hand");
        check(Alive(g_ritems[0].go) && g_ritems[0].shown, "...and the one on the floor too");
    }
    {   // a swapped hook without parameters is timed: the hook and the game's method still run, once each
        static int hookRan = 0, gameRan = 0;
        static void (*origFn)(void*, void*) = nullptr;
        struct L {
            static void game(void*, void*) { gameRan++; usleep(200); }
            static void hook(void* a, void* b) { hookRan++; origFn(a, b); }
        };
        static FMeth m = {(void*)&L::game, "Update", 0, nullptr, nullptr, nullptr};
        auto rt = il2cpp_method_get_return_type;
        auto tt = il2cpp_type_get_type;
        il2cpp_method_get_return_type = [](const MethodInfo*) { return (const Il2CppType*)"System.Void"; };
        il2cpp_type_get_type = [](const Il2CppType*) { return 1; };
        int was = g_hts;
        g_hookTime = true;
        SwapMethodPtr((const MethodInfo*)&m, (void*)&L::hook, (void**)&origFn);
        g_hookTime = false;
        g_htSample = true;
        for (int i = 0; i < 3; i++) ((void (*)(void*, void*))m.fn)(nullptr, (void*)&m);
        HookTime& h = g_ht[was];
        check(g_hts == was + 1 && m.fn != (void*)&L::hook && hookRan == 3 && gameRan == 3, "a swapped Update is timed: hook and game's method run once each");
        check(h.calls == 3 && h.game >= 0.0005 && h.all >= h.game && h.all - h.game < 0.0005, "...its time: the game's part apart from the mod's");
        g_htSample = false;
        ((void (*)(void*, void*))m.fn)(nullptr, (void*)&m);
        check(h.calls == 4 && h.timed == 3 && hookRan == 4 && gameRan == 4, "...on a frame not timed: only counted, still run once");
        FMeth m2 = {(void*)&L::game, "Update", 0, nullptr, nullptr, nullptr};
        void* o2 = nullptr;
        SwapMethodPtr((const MethodInfo*)&m2, (void*)&L::hook, &o2);  // HOOKTIME_OFF, or the bypasses: as before
        check(g_hts == was + 1 && m2.fn == (void*)&L::hook && o2 == (void*)&L::game, "not timed while switched off: swapped in directly");
        il2cpp_method_get_return_type = rt;
        il2cpp_type_get_type = tt;
    }
    {   // the refresh and the frames that really missed it, from 15 s of frames at 90 Hz
        static int bin[kFrameBins];
        static double binSum[kFrameBins];
        double over[64], sum = 0;
        int overN = 0, frames = 0;
        auto put = [&](double d) {
            frames++, sum += d;
            int b = (int)(d * 4000);
            if (b < kFrameBins) bin[b]++, binSum[b] += d; else over[overN++] = d;
        };
        for (int i = 0; i < 1200; i++) put(1 / 90.0);
        for (int i = 0; i < 60; i++) put(0.0145), put(2 / 90.0 - 0.0145);  // a little late, then early: none missed
        for (int i = 0; i < 10; i++) put(2 / 90.0);                         // one refresh missed each
        put(0.155);                                                        // a hitch: 13 missed
        FrameRefresh r = RefreshOf(bin, binSum, over, overN, sum, frames);
        printf("  (refresh %.3f ms, late %d, missed %d, expected %d, seen %d)\n", r.period * 1000, r.late, r.missed, r.expected, frames);
        check(fabs(r.period - 1 / 90.0) < 0.0003 && r.late == 11 && r.missed == 23,
              "frames: the refresh found, a little late and early isn't missed");
        check(abs(r.expected - frames - 23) <= 1, "...and the frames the refresh allows, minus those seen, are the missed ones");
    }
    {   //  the item lines' budget: kNlogBudget at once, kNlogRefill more every 5 minutes, all of it at a new level
        NlogOk();  // started: as in the game, the first line comes before any level
        g_nlog.old = false;
        NlogLevel();
        int ok = 0;
        for (int i = 0; i < kNlogBudget + 100; i++) ok += NlogOk();
        check(ok == kNlogBudget && g_nlog.skipped == 100, "item lines: so many at once, then left out (counted)");
        g_nlog.refilled -= kNlogEvery + 1;  // five minutes later
        bool told = NlogOk();
        ok = 1;
        for (int i = 0; i < kNlogRefill + 100; i++) ok += NlogOk();
        check(told && g_nlog.skipped == 101 && ok == kNlogRefill, "...more five minutes later, and the line saying how many were left out");
        g_nlog.refilled -= 10 * kNlogEvery;  // a long while later: not more than the budget
        ok = 0;
        for (int i = 0; i < kNlogBudget + 100; i++) ok += NlogOk();
        check(ok == kNlogBudget, "...never more than the budget at once");
        NlogLevel();
        check(NlogOk() && g_nlog.left == kNlogBudget - 1, "...and all of it at a new level");
    }
    printf(failures ? "SOME FAILED\n" : "ALL OK\n");
    _exit(failures ? 1 : 0);
}
