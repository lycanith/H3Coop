// Two-process test of shared items with a fake item world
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
#include <time.h>
static double g_skew = 0;  // partmix.inc moves the clock on by hand
static int SkewClock(clockid_t c, timespec* t) { int r = clock_gettime(c, t); double s = t->tv_sec + t->tv_nsec * 1e-9 + g_skew; if (g_skew > 0) t->tv_sec = (time_t)s, t->tv_nsec = (long)((s - (double)(time_t)s) * 1e9); return r; }
#define clock_gettime SkewClock
#include "../src/h3coop.cpp"
#undef clock_gettime
// What the frame loop's SendState sends, encrypted like everything, but past the simulated loss (the tests count on it arriving)
static void SendNoLoss(const void* p, size_t n) {
    NetFlush();  // what's waiting goes as before; this one alone, past the loss: 102
    g_lossless = true;
    NetSend(p, n);
    NetFlush();
    g_lossless = false;
}
#undef sendto
#include <functional>
#include <vector>
#include <string>
extern "C" void A64HookFunction(void* const, void* const, void** r) { if (r) *r = nullptr; }

struct FClass { const char* name; };
static FClass kRoundKind{"ItemRoundDef"};  // 66: a round's kind
static FClass kGO{"GameObject"}, kVrb{"VirtualRigidbody"}, kStorable{"Storable"}, kInter{"Interactable"},
    kCompound{"CompoundRigidbody"}, kDef{"ItemDef"}, kArr{"GameObject[]"}, kState{"CompoundObjectState"},
    kStr{"String"}, kObj{"Obj"}, kHand{"InteractionHand"}, kExc{"NullReferenceException"},
    kSerRoot{"SerializableObjectRoot"}, kUnityObj{"Object"}, kCollarPart{"ThreadedComponent"}, kTr{"Transform"}, kBarrel{"Barrel"},
    kChamber{"Chamber"}, kHolder{"RoundHolder"}, kRoundData{"RoundData"}, kRoundDef{"ItemDef"}, kFirearm{"SelfLoadingFirearm"},
    kBarrelArr{"Barrel[]"}, kRoundDisp{"RoundDisplay"}, kMagazine{"Magazine"}, kPair{"CompoundMagazine"}, kWell{"MagazineWell"}, kRend{"MeshRenderer"}, kRoundC{"Round"}, kLaser{"LaserAttachment"}, kLight{"MenuToggleableVisuals"}, kTrig{"RoundLoadTrigger"}, kReachT{"Throwable"};
static bool NonUnity(Il2CppClass* k) {
    return k == (Il2CppClass*)&kUnityObj || k == (Il2CppClass*)&kState || k == (Il2CppClass*)&kStr ||
           k == (Il2CppClass*)&kArr || k == (Il2CppClass*)&kExc || k == (Il2CppClass*)&kChamber ||
           k == (Il2CppClass*)&kHolder || k == (Il2CppClass*)&kRoundData || k == (Il2CppClass*)&kBarrel ||
           k == (Il2CppClass*)&kBarrelArr || k == (Il2CppClass*)&kRoundDisp || k == (Il2CppClass*)&kCollarPart;  // barrels, chambers, rounds: plain objects, not Unity ones
}
struct FObj {
    FClass* k; void* mon; void* cached;
    uint8_t f[0x80];            // fields at the offsets the mod is told
    Vec3 pos; Quat rot;
    bool active = true, kin = false;
    FObj* go = nullptr;         // component -> its GameObject
    std::vector<FObj*> comps;   // GameObject -> components
    std::vector<FObj*> kids;    // GameObject -> child GameObjects (only where a test needs them: vendo.inc's list rows)
    std::string name;
    int ammo = 0, forceDrops = 0;
    bool held = false, inStorage = false, forceOff = false;
    bool bundle = false;        // a compound of rounds held together (rounds.inc): kinematic if any member is
    FObj* slide = nullptr;      // an item's moving part (a child transform; pos/rot are local)
    FObj* barrel = nullptr;     // its barrel (whose chamber may hold a round)
};
enum { O_VRB_PARENT = 0x20, O_COMP_ROOT = 0x28, O_ST_VRB = 0x30, O_ST_INTER = 0x38, O_ST_DEF = 0x40,
       O_IN_VRB = 0x48, O_HOLD = 0x50, O_HOLD_IN = 0x78, O_HOVER = 0x80, O_COMP_CHILDREN = 0x58,
       O_BARREL_CHAMBER = 0x60, O_CHAMBER_HOLDER = 0x20, O_HOLDER_ROUNDS = 0x28, O_RD_DEF = 0x20, O_RD_FIRED = 0x28,
       O_CHAMBER_DISPLAY = 0x30, O_DISPLAY_GOS = 0x28, O_DISPLAY_DATA = 0x20, O_DISPLAY_RENDS = 0x30, O_MAG_DISPLAYS = 0x40, O_MAG_HOLDER = 0x48, O_MAG_WELL = 0x50, O_MAG_RECENT = 0x58, O_WELL_MAG = 0x20, O_WELL_LOCKED = 0x28, O_ROUND_LOADED = 0x30, O_ROUND_DATA = 0x40, O_DEF_REF = 0x60, O_IN_GRAB = 0x58 };
// CompoundRigidbody.childBodies: a List (_items at 0x10, _size at 0x18)
static char* MkList(std::vector<FObj*> v);
static void* MkArray(std::vector<FObj*> v);
static FObj* NewDisplay(FObj* data, const char* name);
static FObj* DisplayGoOf(FObj* rd);
#define FLD(o, off, T) (*(T*)((char*)(o)->f + (off) - 0x18))
static FObj* New(FClass* k, const char* name = "") {
    FObj* o = new FObj(); memset(o->f, 0, sizeof(o->f)); o->k = k; o->cached = (void*)1; o->rot = {0, 0, 0, 1}; o->name = name;
    return o;
}
static bool Live(FObj* o) { return o && o->cached; }
static std::vector<FObj*> g_world;  // storables
static std::vector<FObj*> g_fakeDefs;
static FObj* MkRound(bool fired);
static void AddNade(FObj* go, const char* def);  // nades.inc
static void AddLootBox(FObj* st);  // stores.inc
static void AddAttach(FObj* go, const char* def);  // partattach.inc
static FClass kChipC{"CHIP"};  // chipr.inc
static FObj* Def(const char* n) { for (auto* d : g_fakeDefs) if (d->name == n) return d; FObj* d = New(&kDef, n); g_fakeDefs.push_back(d); return d; }
// an item: GameObject + VirtualRigidbody (also its rigidbody + transform) + Storable + Interactable
static bool g_magTrig = false;
enum { O_TRIG_TARGET = 0x28, O_REF_UNDER = 0x20, O_MAG_SLIDE = 0x60, O_SLIDE_ON = 0x20, O_SLIDE_AT = 0x28 };
static std::vector<FObj*> g_pages;
static FObj* MakeItem(const char* def, Vec3 p, int ammo) {
    FObj* go = New(&kGO, def);
    FObj* vrb = New(&kVrb); vrb->go = go; go->pos = p;
    FObj* st = New(&kStorable); st->go = go;
    FObj* in = New(&kInter); in->go = go;
    FObj* sr = New(&kSerRoot); sr->go = go;
    FObj* fa = New(&kFirearm); fa->go = go;  // the gun's script (lists its barrels)
    FLD(st, O_ST_VRB, FObj*) = vrb; FLD(st, O_ST_INTER, FObj*) = in; FLD(st, O_ST_DEF, FObj*) = Def(def);
    FLD(in, O_IN_VRB, FObj*) = vrb; FLD(in, O_IN_GRAB, bool) = true;
    FObj* th = New(&kReachT); th->go = go; FLD(th, 0x20, bool) = true;  // distantGrabbable; 0x21: canDistantGrabWhileKinematic
    go->comps = {vrb, st, in, sr, fa, th};
    if (strstr(def, "Item_Page")) { go->comps = {vrb, in, sr, th}; g_pages.push_back(th); }  // no pocket takes it: no Storable
    if (!strcmp(def, "Item_Mag")) {  // a magazine: its Magazine script shows its top rounds
        FObj* mg = New(&kMagazine); mg->go = go;
        std::vector<FObj*> ds;
        for (int i = 0; i < 3; i++) { FObj* d = NewDisplay(nullptr, "MagRound"); DisplayGoOf(d)->pos = {p.x, p.y + 0.02f * i, p.z}; ds.push_back(d); }
        FLD(mg, O_MAG_DISPLAYS, void*) = MkArray(ds);
        FObj* mh = New(&kHolder); FLD(mh, O_HOLDER_ROUNDS, char*) = MkList({}); FLD(mg, O_MAG_HOLDER, FObj*) = mh;
        go->comps.push_back(mg);
        if (g_magTrig) {  // (parts.inc) where rounds go in, and the round sliding in
            FObj *t = New(&kTrig), *ref = New(&kObj); t->go = go; go->comps.push_back(t); FLD(t, O_TRIG_TARGET, FObj*) = ref; FLD(ref, O_REF_UNDER, FObj*) = mg; FLD(mg, O_MAG_SLIDE, FObj*) = New(&kObj);
        }
    }
    if (!strcmp(def, "Item_Pistol")) { FObj* w = New(&kWell); w->go = go; go->comps.push_back(w); }
    if (!strcmp(def, "Item_Pistol")) { FObj* l = New(&kLaser); l->go = go; FObj* m = New(&kLight); m->go = go; go->comps.push_back(l); go->comps.push_back(m); }
    if (!strcmp(def, "Item_Round")) { FObj* r = New(&kRoundC); r->go = go; FLD(r, O_ROUND_DATA, FObj*) = MkRound(false); go->comps.push_back(r); }
    if (!strcmp(def, "Item_Pistol")) { FObj* r = New(&kTrig); r->go = go; go->comps.push_back(r); }
    go->slide = New(&kTr, "Slide"); go->slide->go = go;
    AddNade(go, def); AddAttach(go, def);
    if (!strncmp(def, "Item_VChip", 10)) { FObj* c = New(&kChipC); c->go = go; FLD(c, 0x20, FObj*) = vrb; FLD(c, 0x28, FObj*) = st; go->comps.push_back(c); }
    go->barrel = New(&kBarrel); go->barrel->go = go;
    FObj* ch = New(&kChamber); FObj* holder = New(&kHolder);
    FLD(go->barrel, O_BARREL_CHAMBER, FObj*) = ch; FLD(ch, O_CHAMBER_HOLDER, FObj*) = holder;
    FLD(holder, O_HOLDER_ROUNDS, char*) = MkList({});
    vrb->ammo = ammo;
    if (!strcmp(def, "Item_LootBox")) AddLootBox(st);
    g_world.push_back(st);
    return st;
}
static int g_inserts = 0;
static FObj* NewGroup(std::vector<FObj*> bodies) {
    FObj* comp = New(&kCompound); FLD(comp, O_COMP_ROOT, FObj*) = bodies[0]; FLD(comp, O_COMP_CHILDREN, char*) = MkList(bodies);
    FObj* go = New(&kGO, "Affixment Root"); comp->go = go; go->pos = bodies[0]->go->pos;
    FObj* in = New(&kInter); in->go = go; FLD(in, O_IN_GRAB, bool) = true;
    FObj* th = New(&kReachT); th->go = go; FLD(th, 0x20, bool) = true;
    go->comps = {comp, in, th};
    for (FObj* b : bodies) FLD(b, O_VRB_PARENT, FObj*) = comp;
    return comp;
}
static FObj* CompOf(FObj* go, FClass* k) { for (auto* c : go->comps) if (c->k == k) return c; return nullptr; }
static void JoinInto(FObj* mag, FObj* gun) {  // one group now, led by the gun; the well knows its magazine
    FObj *gv = CompOf(gun, &kVrb), *mv = CompOf(CompOf(mag, &kVrb) ? mag : mag->go, &kVrb), *w = CompOf(gun, &kWell), *mg = CompOf(mag, &kMagazine);  // one of a pair, 121: `go` of its own object is the item
    NewGroup({gv, mv});
    FLD(w, O_WELL_MAG, FObj*) = mg; FLD(mg, O_MAG_WELL, FObj*) = w;
}
static void Unjoin(FObj* w) {
    FObj* mg = FLD(w, O_WELL_MAG, FObj*); if (!mg) return;
    FObj *gv = CompOf(w->go, &kVrb), *mv = CompOf(CompOf(mg->go, &kVrb) ? mg->go : mg->go->go, &kVrb), *comp = FLD(mv, O_VRB_PARENT, FObj*);
    FLD(mv, O_VRB_PARENT, FObj*) = nullptr; if (comp) FLD(comp, O_COMP_CHILDREN, char*) = MkList({gv});
    FLD(w, O_WELL_MAG, FObj*) = nullptr; FLD(mg, O_MAG_WELL, FObj*) = nullptr; FLD(w, O_WELL_LOCKED, bool) = false;
}
static FObj* VrbOf(FObj* st) { return FLD(st, O_ST_VRB, FObj*); }
static FObj* InterOf(FObj* st) { return FLD(st, O_ST_INTER, FObj*); }
static void Kill(FObj* go) { go->cached = nullptr; for (auto* c : go->comps) c->cached = nullptr; }
static int Count(const char* def) { int n = 0; for (auto* st : g_world) if (Live(st) && FLD(st, O_ST_DEF, FObj*)->name == def) n++; return n; }
static FObj* Find(const char* def) { for (auto* st : g_world) if (Live(st) && FLD(st, O_ST_DEF, FObj*)->name == def) return st; return nullptr; }

static Il2CppString* MkStr(const std::string& s) { auto* st = (Il2CppString*)calloc(1, sizeof(Il2CppString) + s.size() * 2); st->length = (int)s.size(); for (size_t i = 0; i < s.size(); i++) st->chars[i] = (uint8_t)s[i]; return st; }
static void* MkArray(std::vector<FObj*> v) {
    char* a = (char*)calloc(1, 0x20 + 8 * v.size()); *(FClass**)a = &kArr; *(void**)(a + 0x10) = (void*)1;
    *(uint64_t*)(a + 0x18) = v.size();
    for (size_t i = 0; i < v.size(); i++) ((void**)(a + 0x20))[i] = v[i];
    return a;
}

static char* MkList(std::vector<FObj*> v) {
    char* l = (char*)calloc(1, 0x20);
    *(void**)(l + 0x10) = MkArray(v);
    *(int*)(l + 0x18) = (int)v.size();
    return l;
}
static FObj* g_roundDef;
static char*& RoundsOf(FObj* go) { return FLD(FLD(FLD(go->barrel, O_BARREL_CHAMBER, FObj*), O_CHAMBER_HOLDER, FObj*), O_HOLDER_ROUNDS, char*); }
static int ChamberCount(FObj* go) { return *(int*)(RoundsOf(go) + 0x18); }
static FObj* ChamberRound(FObj* go) { return ChamberCount(go) ? ((FObj**)(*(char**)(RoundsOf(go) + 0x10) + 0x20))[0] : nullptr; }
static void SetChamber(FObj* go, FObj* rd) { RoundsOf(go) = rd ? MkList({rd}) : MkList({}); }
// the chamber's round model (RoundDisplay: made when a round first goes in)
static FObj* ChamberOfGo(FObj* go) { return FLD(go->barrel, O_BARREL_CHAMBER, FObj*); }
static std::vector<FObj*> g_madeDisplays;  // RoundDisplays the mod made (its drawings of the friend's rounds)
static FObj* NewDisplay(FObj* data, const char* name) {
    FObj* rd = New(&kRoundDisp); FObj* g = New(&kGO, name); FObj* r = New(&kRend); r->go = g; g->comps = {r};
    FLD(rd, O_DISPLAY_GOS, char*) = MkList({g}); FLD(rd, O_DISPLAY_RENDS, char*) = MkList({r}); FLD(rd, O_DISPLAY_DATA, FObj*) = data;
    return rd;
}
static FObj* DisplayGoOf(FObj* rd) { return ((FObj**)(*(char**)(FLD(rd, O_DISPLAY_GOS, char*) + 0x10) + 0x20))[0]; }
static FObj* DisplayRendOf(FObj* rd) { return ((FObj**)(*(char**)(FLD(rd, O_DISPLAY_RENDS, char*) + 0x10) + 0x20))[0]; }
static FObj* EnsureDisplay(FObj* ch) {
    if (!FLD(ch, O_CHAMBER_DISPLAY, FObj*)) FLD(ch, O_CHAMBER_DISPLAY, FObj*) = NewDisplay(nullptr, "RoundModel");
    char* l = FLD(FLD(ch, O_CHAMBER_DISPLAY, FObj*), O_DISPLAY_GOS, char*);
    return ((FObj**)(*(char**)(l + 0x10) + 0x20))[0];
}
static FObj* DisplayGo(FObj* go) { FObj* ch = ChamberOfGo(go); return FLD(ch, O_CHAMBER_DISPLAY, FObj*) ? EnsureDisplay(ch) : nullptr; }
static FObj* MagDisplay(FObj* go, int i) {
    for (auto* c : go->comps) if (c->k == &kMagazine) return ((FObj**)(FLD(c, O_MAG_DISPLAYS, char*) + 0x20))[i];
    return nullptr;
}
static FObj* MkRound(bool fired);
static void SetMagRounds(FObj* go, int n) { std::vector<FObj*> v; for (int i = 0; i < n; i++) v.push_back(MkRound(false)); FLD(FLD(CompOf(go, &kMagazine), O_MAG_HOLDER, FObj*), O_HOLDER_ROUNDS, char*) = MkList(v); }
static int MagRounds(FObj* go) { return *(int*)(FLD(FLD(CompOf(go, &kMagazine), O_MAG_HOLDER, FObj*), O_HOLDER_ROUNDS, char*) + 0x18); }
static FObj* MkRound(bool fired) { FObj* r = New(&kRoundData); FLD(r, O_RD_DEF, FObj*) = g_roundDef; FLD(r, O_RD_FIRED, bool) = fired; return r; }
// fake game methods
static FObj *g_hand[2], *g_handT[2], *g_player;
static int g_saves = 0, g_restores = 0, g_destroys = 0, g_forceDrops = 0;
static int g_wrongBody = 0;
static Il2CppObject* f_getRb(Il2CppObject* vrb, const MethodInfo*) {  // its own rigidbody (in a bundle: the bundle's)
    if (((FObj*)vrb)->k == &kStorable) { fprintf(stderr, "FAIL: a Storable taken for a body\n"); g_wrongBody++; return nullptr; }
    FObj* c = FLD((FObj*)vrb, O_VRB_PARENT, FObj*);
    return c && c->bundle ? (Il2CppObject*)c : vrb;
}
static void f_setKin(Il2CppObject* vrb, bool on, const MethodInfo*) { ((FObj*)vrb)->kin = on; }
static bool f_getKin(Il2CppObject* vrb, const MethodInfo*) { return ((FObj*)vrb)->kin; }
static void f_rbKin(Il2CppObject* rb, bool on, const MethodInfo*) { ((FObj*)rb)->kin = on; }
static int g_plainAsked = 0;  // a plain object asked for its GameObject or its place: the real game crashes
static void PlainSeen(Il2CppObject* c) { if (c && NonUnity(*(Il2CppClass**)c)) { if (!g_plainAsked++) printf("  (a plain %s was asked as a component)\n", ((FClass*)*(Il2CppClass**)c)->name); } }
static Il2CppObject* f_compGo(Il2CppObject* c, const MethodInfo*) {  // Component.gameObject
    PlainSeen(c);
    if (((FObj*)c)->k == &kGO) { fprintf(stderr, "FAIL: Component.gameObject called on a GameObject\n"); return nullptr; }
    return (Il2CppObject*)((FObj*)c)->go;
}
static Il2CppObject* f_compT(Il2CppObject* c, const MethodInfo*) {  // Component.get_transform
    PlainSeen(c);
    FObj* o = (FObj*)c;
    if (o->k == &kGO) { fprintf(stderr, "FAIL: Component.transform called on a GameObject (crashes the game)\n"); return nullptr; }
    return (Il2CppObject*)(o->go ? o->go : o);  // one transform per object
}
static Il2CppObject* f_goT(Il2CppObject* go, const MethodInfo*) { return go; }
static Vec3 f_getPos(Il2CppObject* t, const MethodInfo*) { return ((FObj*)t)->pos; }
static Quat f_getRot(Il2CppObject* t, const MethodInfo*) { return ((FObj*)t)->rot; }
static void f_setPosRot(Il2CppObject* t, Vec3 p, Quat q, const MethodInfo*) { ((FObj*)t)->pos = p; ((FObj*)t)->rot = q; }
static Il2CppObject* f_getComp(Il2CppObject* go, Il2CppObject* type, const MethodInfo*) {
    for (auto* c : ((FObj*)go)->comps) if (c->cached && c->k == (FClass*)type) return (Il2CppObject*)c;
    return nullptr;
}
static void* f_compsDeep(Il2CppObject* go, Il2CppObject* type, bool, bool, bool, bool, void*, const MethodInfo*) {
    FObj* g = (FObj*)go;
    if (type == (Il2CppObject*)&kTr && g->k == &kGO) return MkArray({g, g->slide});
    if (type == (Il2CppObject*)&kFirearm && g->k == &kGO) for (auto* c : g->comps) if (c->k == &kFirearm) return MkArray({c});
    std::vector<FObj*> v;
    std::vector<FObj*> gos = {g};
    for (size_t i = 0; i < gos.size(); i++) { std::vector<FObj*> ks = gos[i]->kids; for (auto* k : ks) gos.push_back(k); }
    for (auto* o : gos) if (o->k == &kGO) for (auto* c : o->comps) if (c->cached && c->k == (FClass*)type) v.push_back(c);
    return MkArray(v);  // barrels aren't components
}
static Vec3 f_getLP(Il2CppObject* t, const MethodInfo*) { return ((FObj*)t)->pos; }
static void f_setLP(Il2CppObject* t, Vec3 v, const MethodInfo*) { ((FObj*)t)->pos = v; }
static Quat f_getLR(Il2CppObject* t, const MethodInfo*) { return ((FObj*)t)->rot; }
static void f_setLR(Il2CppObject* t, Quat q, const MethodInfo*) { ((FObj*)t)->rot = q; }
static FObj* OneOf(Il2CppObject* type);  // gear.inc
static FObj* g_vendo;                    // vendo.inc
static void* f_findByType(Il2CppObject* type, int, int, const MethodInfo*) {
    if (FObj* one = OneOf(type)) return MkArray({one});
    if (VD.type && type == VD.type) return MkArray({g_vendo});
    std::vector<FObj*> v; for (auto* st : g_world) if (Live(st)) v.push_back(st); return MkArray(v);
}
static Il2CppString* f_name(Il2CppObject* o, const MethodInfo*) { return MkStr(((FObj*)o)->name); }
static bool f_inStorage(Il2CppObject* st, const MethodInfo*) { return ((FObj*)st)->inStorage; }
static bool f_isHeld(Il2CppObject* in, const MethodInfo*) { return ((FObj*)in)->held; }
static void f_setActive(Il2CppObject* go, bool on, const MethodInfo*) { ((FObj*)go)->active = on; }
static void f_destroy(Il2CppObject* o, const MethodInfo*) { FObj* x = (FObj*)o; if (x->k == &kGO) Kill(x); else x->cached = nullptr; g_destroys++; }
static Il2CppObject* f_ih(Il2CppObject*, int h, const MethodInfo*) { return (Il2CppObject*)g_hand[h & 1]; }
static Il2CppObject* f_left(Il2CppObject*, const MethodInfo*) { return (Il2CppObject*)g_handT[0]; }
static Il2CppObject* f_right(Il2CppObject*, const MethodInfo*) { return (Il2CppObject*)g_handT[1]; }
static Il2CppObject* f_null(Il2CppObject*, const MethodInfo*) { return nullptr; }

// the hand: what InteractionHand.Grab leaves behind (the game calls it directly: no hook sees it)
static FObj* GrabGo(FObj* st) {  // the object whose Interactable a hand finds: the group's, if it's in one
    FObj* c = FLD(VrbOf(st), O_VRB_PARENT, FObj*);
    return c && c->go && *(int*)(FLD(c, O_COMP_CHILDREN, char*) + 0x18) > 1 ? c->go : st->go;
}
static bool GrabAllowed(FObj* st) { return FLD(CompOf(GrabGo(st), &kInter), O_IN_GRAB, bool); }
static bool CanReach(FObj* st) {  // Throwable.CanDistantGrab
    FObj* t = CompOf(GrabGo(st), &kReachT);
    return GrabAllowed(st) && FLD(t, 0x20, bool) && (!VrbOf(st)->kin || FLD(t, 0x21, bool));
}
static bool Grab(int h, FObj* st, bool force = false) {
    if (!force && !GrabAllowed(st)) return false;
    FObj* i = InterOf(st); i->held = true;
    FLD(g_hand[h], O_HOVER, FObj*) = nullptr;
    FLD(g_hand[h], O_HOLD, FObj*) = st; FLD(g_hand[h], O_HOLD_IN, FObj*) = i;
    st->go->pos = {g_handT[h]->pos.x, g_handT[h]->pos.y, g_handT[h]->pos.z + 0.1f};
    return true;
}
static void Hover(int h, FObj* st) { if (st) FLD(g_hand[h], O_HOVER, FObj*) = InterOf(st); }
static void Drop(int h) { FObj* st = FLD(g_hand[h], O_HOLD, FObj*); if (st) InterOf(st)->held = false; FLD(g_hand[h], O_HOLD, FObj*) = FLD(g_hand[h], O_HOLD_IN, FObj*) = nullptr; }

// the save system, called through il2cpp_runtime_invoke
struct FakeMI { void* fn; const char* name = ""; int pc = 0; };
static FakeMI g_getBarrels{(void*)20, "GetBarrels", 0};
#define MI(...) (const MethodInfo*)new FakeMI{(void*)(__VA_ARGS__)}
static const MethodInfo *mSave, *mRestore, *mSer, *mDeser, *mForceDrop;
static bool GearInvoke(const MethodInfo* m, void* self, void** a, Il2CppObject** out);
static bool VendoInvoke(const MethodInfo* m, void* self, void** a, Il2CppObject** out);  // vendo.inc
static const MethodInfo* g_threadSet = nullptr; static bool (*g_bunchLeave)(void** a) = nullptr;  static void (*g_bunchJoin)(FObj* v, FObj* to) = nullptr;  // rounds.inc
static bool LevelInvoke(const MethodInfo* m, void* self, void** a, Il2CppObject** out);  // level.inc
static bool GiftsInvoke(const MethodInfo* m, void* self, void** a, Il2CppObject** out);  // gifts.inc
static bool StoresInvoke(const MethodInfo* m, void* self, void** a, Il2CppObject** out);  // stores.inc
static FObj* BundleOf(FObj* vrb);  // rounds.inc
static void PartnerStub(); static uint32_t PartnerStubAsk(int* done, int* result, uint32_t* bytes, bool send);  // partner.inc
static void Recompute(FObj* comp);
static void FixTo(FObj* part, FObj* gun);  // parts.inc
static bool PartsInvoke(const MethodInfo* m, void* self, void** a, Il2CppObject** out);
static bool HasPart(FObj* vrb);
static bool NadeInvoke(const MethodInfo* m, void* self, void** a, Il2CppObject** out);  // nades.inc
static bool g_orphan = false; static std::vector<FObj*> g_orphans;  // the next scope made from a snapshot isn't handed over, and isn't on the gun yet
static std::string g_bunchLay;  // how the bunches were laid (FollowBunch)
static Il2CppObject* f_invoke(const MethodInfo* m, void* self, void** a, Il2CppObject** exc) {
    *exc = nullptr;
    if (m == mSave) {  // SaveObjectState(GameObject root, rootOnly): needs a SerializableObjectRoot
        FObj* go = (FObj*)a[0]; g_saves++;
        if (go->k != &kGO) { fprintf(stderr, "FAIL: SaveObjectState given a %s\n", go->k->name); return nullptr; }
        FObj* vrb = nullptr; bool sr = false;
        for (auto* c : go->comps) { if (c->k == &kVrb) vrb = c; if (c->k == &kSerRoot) sr = true; }
        if (!sr || !vrb) { fprintf(stderr, "FAIL: SaveObjectState given an object without a SerializableObjectRoot\n"); return nullptr; }
        FObj* st = nullptr; for (auto* c : vrb->go->comps) if (c->k == &kStorable) st = c;
        std::string s = std::string(st ? FLD(st, O_ST_DEF, FObj*)->name : go->name) + ";" + std::to_string(vrb->ammo);
        if (FObj* c = *(bool*)a[1] ? nullptr : FLD(vrb, O_VRB_PARENT, FObj*))  // a magazine is attached: it's in the snapshot too
            if (char* l = FLD(c, O_COMP_CHILDREN, char*))
                for (int i = 0; i < *(int*)(l + 0x18); i++)
                    if (FObj* ch = ((FObj**)(*(char**)(l + 0x10) + 0x20))[i]) if (ch != vrb && ch->go && CompOf(ch->go, &kMagazine)) { s += ";mag"; break; }
        if (!*(bool*)a[1] && HasPart(vrb)) s += ";scope";
        for (int i = 0; i < 40; i++) s += ";padding-to-make-this-several-fragments-long-xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx";
        FObj* state = New(&kState, ""); state->name = s; return (Il2CppObject*)state;
    }
    if (m == mSer) return (Il2CppObject*)MkStr(((FObj*)a[0])->name);
    if (m == mDeser) { char b[16384]; Utf16ToUtf8((Il2CppString*)a[0], b, sizeof(b)); FObj* st = New(&kState, ""); st->name = b; return (Il2CppObject*)st; }
    if (m == mRestore) {
        g_restores++;
        std::string s = ((FObj*)a[0])->name; size_t c = s.find(';');
        static std::vector<std::string> names; names.push_back(s.substr(0, c));
        Vec3 p = *(Vec3*)a[1];
        FObj* st = MakeItem(names.back().c_str(), p, atoi(s.c_str() + c + 1));
        if (s.find(";mag") != std::string::npos) {  // restored next to it, not attached yet
            FObj* m = MakeItem("Item_Mag", {p.x, p.y - 0.1f, p.z}, 0);
            return (Il2CppObject*)MkArray({st->go, m->go});
        }
        if (s.find(";scope") != std::string::npos) {
            FObj* m = MakeItem("Item_Scope", {p.x, p.y + 0.1f, p.z}, 0);
            if (g_orphan) { g_orphan = false; g_orphans.push_back(m); return (Il2CppObject*)MkArray({st->go}); }
            FixTo(m, st); return (Il2CppObject*)MkArray({st->go, m->go});
        }
        return (Il2CppObject*)MkArray({st->go});
    }
    if (m == NA.mVrbSetKin) {  // VirtualRigidbody.set_IsKinematic: nothing if unchanged, else its group is worked out again
        FObj* v = (FObj*)self; bool on = *(bool*)a[0];
        if (v->kin == on) return nullptr;
        v->kin = on;
        if (FObj* c = BundleOf(v)) Recompute(c);
        return nullptr;
    }
    if (m == NA.mCompUpdate) { Recompute((FObj*)self); return nullptr; }  // CompoundRigidbody.UpdateCompoundProperties
    if (m == NA.mSpawnItem) { FObj* it = MakeItem(((FObj*)a[0])->name.c_str(), *(Vec3*)a[1], 0); return (Il2CppObject*)it->go; }  // Items.SpawnItem
    if (m == NA.mRoundCtor) { FLD((FObj*)self, O_RD_DEF, FObj*) = (FObj*)a[0]; FLD((FObj*)self, O_RD_FIRED, bool) = false; return nullptr; }
    if (m == NA.mHolderLoad) {  // RoundHolder.LoadRound(round)
        char*& l = FLD((FObj*)self, O_HOLDER_ROUNDS, char*);
        std::vector<FObj*> v; int n = *(int*)(l + 0x18); for (int i = 0; i < n; i++) v.push_back(((FObj**)(*(char**)(l + 0x10) + 0x20))[i]);
        v.push_back((FObj*)a[0]); l = MkList(v); return nullptr;
    }
    if (m == NA.mSetRounds) {  // RoundHolder.SetRounds(RoundData[], events)
        std::vector<FObj*> v; for (uint32_t i = 0; i < *(uint64_t*)((char*)a[0] + 0x18); i++) v.push_back(((FObj**)((char*)a[0] + 0x20))[i]);
        FLD((FObj*)self, O_HOLDER_ROUNDS, char*) = MkList(v); return nullptr;
    }
    if (m == NA.mWellTriggers) return nullptr;
    if (m == NA.mWellInsert) {  // MagazineWell.TryInsertMagazine(mag, position, skip): joins them for real
        FObj *w = (FObj*)self, *mg = (FObj*)a[0]; static struct { uint8_t h[0x10]; bool v; } yes; yes.v = true;
        JoinInto(mg->go, w->go); g_inserts++; return (Il2CppObject*)&yes;
    }
    if (m == NA.mWellLock) { FLD((FObj*)self, O_WELL_LOCKED, bool) = true; return nullptr; }
    if (m == NA.mWellUnlock) { FLD((FObj*)self, O_WELL_LOCKED, bool) = false; return nullptr; }
    if (m == NA.mWellRemove) { Unjoin((FObj*)self); return nullptr; }
    if (m == NA.mHolderRemove) {  // RoundHolder.RemoveRound(top)
        char*& l = FLD((FObj*)self, O_HOLDER_ROUNDS, char*);
        int n = *(int*)(l + 0x18); if (n) *(int*)(l + 0x18) = n - 1; return (Il2CppObject*)New(&kRoundData);
    }
    if (m == NA.mChamberVisuals) { EnsureDisplay((FObj*)self); return nullptr; }  // Chamber.UpdateVisuals
    if (m == NA.mDisplayCtor) {  // RoundDisplay(data)
        FObj* d = (FObj*)self; FObj* g = New(&kGO, "MirrorRound"); FObj* r = New(&kRend); r->go = g;
        FLD(d, O_DISPLAY_GOS, char*) = MkList({g}); FLD(d, O_DISPLAY_RENDS, char*) = MkList({r}); FLD(d, O_DISPLAY_DATA, FObj*) = (FObj*)a[0];
        g_madeDisplays.push_back(d); return nullptr;
    }
    if (m == NA.mDisplaySetData) { FLD((FObj*)self, O_DISPLAY_DATA, FObj*) = (FObj*)a[0]; return nullptr; }
    if (m == NA.mDisplayUpdate) return nullptr;
    if (m == NA.mDisplayDispose) { Kill(DisplayGoOf((FObj*)self)); return nullptr; }
    if (m == (const MethodInfo*)&g_getBarrels) {  // FirearmBase.GetBarrels: Barrel[]
        void* a = MkArray({((FObj*)self)->go->barrel}); *(FClass**)a = &kBarrelArr; return (Il2CppObject*)a;
    }
    if (m == NA.sw[0].apply) { ((FObj*)self)->ammo++; return nullptr; }  // LaserAttachment.UpdateLaserEnabledState
    if (m == NA.sw[1].apply) { FLD((FObj*)self, 0x44, float) = *(int*)a[0]; return nullptr; }  // MenuToggleableVisuals.SetPosition
    if (m == mForceDrop) { FObj* in = (FObj*)self; in->forceDrops++; g_forceDrops++; std::vector<int> on; for (int h = 0; h < 2; h++) { FObj* st = FLD(g_hand[h], O_HOLD, FObj*); if (st && InterOf(st) == in) on.push_back(h); }
        for (size_t i = 0; i < on.size(); i++) { Drop(on[i]); on.erase(on.begin() + (long)i); } return nullptr; }  // it walks holdingHands while each Drop shortens that list: every second hand is skipped (G1)
    Il2CppObject* gr;
    if (PartsInvoke(m, self, a, &gr)) return gr;
    if (NadeInvoke(m, self, a, &gr)) return gr;
    if (VendoInvoke(m, self, a, &gr)) return gr;
    if (g_threadSet && m == g_threadSet) { FLD((FObj*)self, 0x40, float) = *(float*)a[0]; return nullptr; }
    if (NA.mOutOfBunch && m == NA.mOutOfBunch) { FLD((FObj*)self, 0x20, FObj*) = nullptr; return nullptr; }  // Throwable.RemovedFromMultiGrab
    if (g_bunchJoin && m == NA.mAffix) { g_bunchJoin((FObj*)self, (FObj*)a[0]); return nullptr; }  // VirtualRigidbody.Affix
    if (NA.mAffixUpdate && m == NA.mAffixUpdate) return nullptr;
    if (g_bunchLeave && m == NA.mLeaveGroup) { g_bunchLeave(a); return nullptr; }
    if (NA.mBunchAlign && m == NA.mBunchAlign) { g_bunchLay += FLD((FObj*)self, 0x48, int) ? 'R' : 'L'; return nullptr; }  // MultiGrabInstance.RealignChildren: that hand's fan
    if (NA.mBunchRows && m == NA.mBunchRows) { g_bunchLay += FLD((FObj*)self, 0x48, int) ? '2' : '1'; return nullptr; }    // SwitchToInventoryPose: rows, a left or a right hand's
    if (LevelInvoke(m, self, a, &gr)) return gr;
    if (GiftsInvoke(m, self, a, &gr)) return gr;
    if (StoresInvoke(m, self, a, &gr)) return gr;
    if (GearInvoke(m, self, a, &gr)) return gr;
    fprintf(stderr, "FAIL: unexpected runtime_invoke\n");
    return nullptr;
}
static GcHandle f_gc(Il2CppObject* o, bool) { return (GcHandle)o; }
static Il2CppObject* f_gcTarget(GcHandle h) { return (Il2CppObject*)h; }
static void f_gcfree(GcHandle) {}

#include "gear.inc"
#include "rounds.inc"
#include "vendo.inc"
#include "parts.inc"
#include "level.inc"
#include "stores.inc"
#include "gifts.inc"
#include "grabs.inc"
#include "nades.inc"
#include "loot.inc"
#include "far.inc"
#include "crowd.inc"  // 22: three and four games
#include "sosigguns.inc"
#include "sosigacts.inc"
#include "handson.inc"
#include "clips.inc"
#include "clippush.inc"
#include "partner.inc"
#include "partmag.inc"
#include "puppet.inc"
#include "magmix.inc"
#include "magmeet.inc"
#include "seatgrab.inc"
#include "casings.inc"
#include "partattach.inc"
#include "partrack.inc"
#include "partbolt.inc"
#include "partturn.inc"
#include "partmore.inc"
#include "partmix.inc"
#include "partstate.inc"
#include "look.inc"  // 0.52: hands and parts, seen from far away
#include "capsules.inc"  // a crushed capsule, the menus' texts
#include "sights.inc"  // sights, new gun parts, locks
#include "partlook.inc"  // 0.53: your hand on their stock or sight
#include "lids.inc"
#include "worldfix.inc"
#include "world48.inc"  // 0.48: containers, the starting kit, props
#include "fuzz.inc"
#include "fairplay.inc"  // guests' games that flood yours
#include "playerwounds.inc"  // 0.49: wounds on players
#include "world49.inc"  // 0.49: loose things, bodies, the level
#include "pvp.inc"  // 17: players hurting each other
#include "voice.inc"  // 157: voice chat
#include "handpass.inc"
#include "rackrounds.inc"
#include "speedload.inc"
#include "morelevel.inc"  // 22: more enemies and loot with more players
#include "world50.inc"  // L1: dropping everything, the starting gear
#include "level57.inc"  // 0.57: a vent's bars
#include "units.inc"
#include "bags.inc"

int main(int argc, char** argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    bool host = !strcmp(argv[1], "host");
    int port = atoi(argv[2]); double secs = atof(argv[3]); srand(atoi(argv[4]));
    bool late = argc > 5 && !strcmp(argv[5], "late");  // a friend whose game starts late
    char cfg[200]; snprintf(cfg, sizeof(cfg), "test_friend=%s\ntest_port=%d\n", argv[1], port); ParseConfig(cfg, "test");
    il2cpp_array_length = [](void* a) { return (uint32_t) * (uint64_t*)((char*)a + 0x18); };
    il2cpp_object_get_class = [](Il2CppObject* o) { return (Il2CppClass*)((FObj*)o)->k; };
    il2cpp_class_get_name = [](Il2CppClass* k) { return ((FClass*)k)->name; };
    il2cpp_gchandle_new = f_gc; il2cpp_gchandle_free = f_gcfree; il2cpp_gchandle_get_target = f_gcTarget;
    il2cpp_runtime_invoke = f_invoke;
    il2cpp_class_get_parent = [](Il2CppClass* k) { return NonUnity(k) ? (Il2CppClass*)nullptr : (Il2CppClass*)&kUnityObj; };
    U.Object = (Il2CppClass*)&kUnityObj;
    il2cpp_string_new = [](const char* s) { return MkStr(s); };
    il2cpp_class_get_methods = [](Il2CppClass* k, void** it) -> const MethodInfo* {
        if (k != (Il2CppClass*)&kFirearm || *it) return nullptr;
        *it = (void*)1; return (const MethodInfo*)&g_getBarrels;
    };
    il2cpp_method_get_name = [](const MethodInfo* m) { return ((const FakeMI*)m)->name; };
    il2cpp_method_get_param_count = [](const MethodInfo* m) { return (uint32_t)((const FakeMI*)m)->pc; };
    NA.firearmType = (Il2CppObject*)&kFirearm;
    U.cachedPtrOffset = offsetof(FObj, cached);
    U.mGetPosition = MI(f_getPos); U.mGetRotation = MI(f_getRot); U.mSetPosRot = MI(f_setPosRot);
    U.mSetActive = MI(f_setActive); U.mGoGetTransform = MI(f_goT); U.mGetComponent = MI(f_getComp);
    U.mPlayerLeft = MI(f_left); U.mPlayerRight = MI(f_right);
    G.ok = true; G.tried = true; G.mGetInteractionHand = MI(f_ih); G.offAnimator = 0x70; G.mWearingGloves = MI(f_null);
    H.mCompGameObject = MI(f_compGo); H.mCompTransform = MI(f_compT); H.mGetName = MI(f_name);
    LI.tried = true;  // lids.inc: its own test sets it up
    TU.tried = true;  // partturn.inc: its own test sets it up
    CY.tried = SF.tried = TD.tried = BC.tried = true;  // partmore.inc: the same
    PST.tried = PL.tried = true;  // partstate.inc: the same
    RD.tried = HLD.tried = true;  // rackrounds.inc, loadhand.inc: the same
    H.mFindByType = MI(f_findByType); H.mRbKinematic = MI(f_rbKin);
    H.transformType = (Il2CppObject*)&kTr; H.mGetComponentsInternal = MI(f_compsDeep);
    H.mGetLocalPos = MI(f_getLP); H.mSetLocalPos = MI(f_setLP); H.mGetLocalRot = MI(f_getLR); H.mSetLocalRot = MI(f_setLR);
    g_roundDef = New(&kRoundDef, "Round_9x19mm");
    H.mFindAll = MI(+[](Il2CppObject*, const MethodInfo*) -> void* { std::vector<FObj*> v = {g_roundDef}; for (FObj* d : g_fakeDefs) if (FLD(d, 0x70, char*)) v.push_back(d); return MkArray(v); });
    il2cpp_object_new = [](const Il2CppClass* k) { return (Il2CppObject*)New((FClass*)k); };
    NA.chambersOk = true; NA.barrelType = (Il2CppObject*)&kBarrel; NA.RoundData = (Il2CppClass*)&kRoundData;
    NA.offBarrelChamber = O_BARREL_CHAMBER; NA.offChamberHolder = O_CHAMBER_HOLDER; NA.offHolderRounds = O_HOLDER_ROUNDS;
    NA.offRoundDef = O_RD_DEF; NA.offRoundFired = O_RD_FIRED; NA.roundType = (Il2CppObject*)&kRoundC;
    NA.mSpawnItem = MI(500); NA.mRoundCtor = MI(10); NA.mHolderLoad = MI(11); NA.mHolderRemove = MI(12); NA.mChamberVisuals = MI(13);
    NA.offChamberDisplay = O_CHAMBER_DISPLAY; NA.offDisplayGos = O_DISPLAY_GOS;
    NA.RoundDisplay = (Il2CppClass*)&kRoundDisp; NA.offDisplayData = O_DISPLAY_DATA; NA.offDisplayRenderers = O_DISPLAY_RENDS;
    NA.magazineType = (Il2CppObject*)&kMagazine; NA.offMagDisplays = O_MAG_DISPLAYS;
    NA.mDisplayCtor = MI(14); NA.mDisplaySetData = MI(15); NA.mDisplayUpdate = MI(16); NA.mDisplayDispose = MI(17);
    H.mForceOff = MI(+[](Il2CppObject* r, bool on, const MethodInfo*) { ((FObj*)r)->forceOff = on; });
    H.mActiveSelf = MI(+[](Il2CppObject* g, const MethodInfo*) { return ((FObj*)g)->active; });
    NA.mirrorOk = true;
    IT.tried = true; IT.ok = true; IT.storableType = (Il2CppObject*)&kStorable; IT.offHoldStorable = O_HOLD;
    IT.offStorableDef = O_ST_DEF; IT.mInStorage = MI(f_inStorage);
    AV.tried = true; S.ok = true;
    // the shared-items API
    SG.tried = TH.tried = HL.tried = NU.tried = HF.tried = HB.tried = AA.tried = AO.tried = true; g_sandAfter = 1e9;  // grids: grid_test; a sandbox: level.inc
    NA.tried = true; NA.ok = true; NA.Vrb = (Il2CppClass*)&kVrb; NA.vrbType = (Il2CppObject*)&kVrb;
    NA.saveRootType = (Il2CppObject*)&kGO; NA.saveTakesGo = true; NA.serRootType = (Il2CppObject*)&kSerRoot;
    NA.compoundStateType = (Il2CppObject*)&kState;
    NA.offVrbParent = O_VRB_PARENT; NA.offCompoundRoot = O_COMP_ROOT; NA.offStorableVrb = O_ST_VRB; NA.offCompChildren = O_COMP_CHILDREN;
    NA.offStorableInteractable = O_ST_INTER; NA.offInteractableVrb = O_IN_VRB;
    NA.mVrbGetRb = MI(f_getRb); NA.mVrbSetKin = MI(f_setKin); NA.mVrbGetKin = MI(f_getKin); NA.mRbGetKin = MI(f_getKin); NA.mIsHeld = MI(f_isHeld);
    NA.mDestroy = MI(f_destroy);
    NA.mSave = mSave = MI(1); NA.mRestore = mRestore = MI(2); NA.mSerialize = mSer = MI(3); NA.mDeserialize = mDeser = MI(4);
    NA.mForceDrop = mForceDrop = MI(5);
    NA.offMagHolder = O_MAG_HOLDER; NA.offMagWell = O_MAG_WELL; NA.offMagRecent = O_MAG_RECENT; NA.offWellMag = O_WELL_MAG; NA.offWellLocked = O_WELL_LOCKED;
    NA.wellType = (Il2CppObject*)&kWell; NA.mSetRounds = MI(21); NA.mWellTriggers = MI(22); NA.mWellInsert = MI(23);
    NA.mWellLock = MI(24); NA.mWellUnlock = MI(25); NA.mWellRemove = MI(26);
    il2cpp_array_new = [](Il2CppClass*, uintptr_t n) -> Il2CppObject* { return (Il2CppObject*)MkArray(std::vector<FObj*>(n)); };
    il2cpp_gc_wbarrier_set_field = [](Il2CppObject*, void** at, void* v) { *at = v; };
    IT.offHoldInteractable = O_HOLD_IN; IT.offHover = O_HOVER;
    NA.interactableType = (Il2CppObject*)&kInter; NA.offGrabAllowed = O_IN_GRAB; NA.throwType = (Il2CppObject*)&kReachT; NA.offDistantGrabbable = 0x20; NA.offReachStill = 0x21;
    NA.sw[0] = {(Il2CppObject*)&kLaser, 0x60, SW_BOOL, MI(80), "laser"}; NA.sw[1] = {(Il2CppObject*)&kLight, 0x44, SW_FLOAT, MI(81), "light"}; NA.swCount = 2;
    orig_StorableStart = [](Il2CppObject*, const MethodInfo*) {};

    g_player = New(&kObj, "player");
    for (int h = 0; h < 2; h++) { g_hand[h] = New(&kHand); g_handT[h] = New(&kObj); }
    // the level's loot, the same in both games
    FObj* L1 = MakeItem("Item_Pistol", {1, 0, 1}, 7);
    FObj* L2 = MakeItem("Item_Knife", {3, 0, 0}, 0);
    (void)L2;
    // the peer's hands are where they are in the test (both sides use the same hand poses)
    g_handT[0]->pos = {-0.3f, 1.2f, 0.4f}; g_handT[1]->pos = {0.3f, 1.2f, 0.4f};
    // an enemy with an axe in its right hand: the two games had it stand (and drop it) in different places
    S.offSosigBody = 0x38; S.offHands = 0x40; S.offHandL = 0x48; S.offHandR = 0x50; S.offHolding = 0x58; S.offHoldableStorable = 0x60; S.lootOk = true;
    FObj* axe = MakeItem(host ? "Item_Axe" : "Item_Club", {host ? 8.f : 12.f, 0, 0}, 0);
    FObj* axe2 = MakeItem(host ? "Item_Axe" : "Item_Club", {20, 0, 0}, 0);  // nobody's
    (void)axe2;
    {
        FObj *sosig = New(&kObj), *hands = New(&kObj), *hand = New(&kObj), *hold = New(&kObj);
        FLD(sosig, 0x40, FObj*) = hands; FLD(hands, 0x50, FObj*) = hand; FLD(hand, 0x58, FObj*) = hold; FLD(hold, 0x60, FObj*) = axe;
        EnemyInfo e = {}; e.sosig = (Il2CppObject*)sosig; e.handle = il2cpp_gchandle_new(e.sosig, false); e.netId = 77; e.deadSent = true;
        g_enemies.push_back(e);
    }
    bool axeTaken = false, axeSeen = false, recycledHere = false, blockedInHand = false;

    StartSession();
    if (argc > 5 && (!strcmp(argv[5], "gear") || !strcmp(argv[5], "echo"))) return Gear(host, secs);
    if (argc > 5 && !strcmp(argv[5], "rounds")) return Rounds(host, secs);
    if (argc > 5 && !strcmp(argv[5], "parts")) return Parts(host, secs);
    if (argc > 5 && !strcmp(argv[5], "attach")) return AttachPlay(host, secs);
    if (argc > 5 && !strcmp(argv[5], "level")) return Level(host, secs);
    if (argc > 5 && !strcmp(argv[5], "grabs")) return Grabs(host, secs);
    if (argc > 5 && !strcmp(argv[5], "crowd")) return Crowd(host, secs);
    if (argc > 5 && !strcmp(argv[5], "far")) return Far(host, secs);
    if (argc > 5 && !strcmp(argv[5], "nades")) return Nades(host, secs);
    if (argc > 5 && !strcmp(argv[5], "loot")) return Loot(host, secs, port);
    if (argc > 5 && !strcmp(argv[5], "stores")) return Stores(host, secs);
    if (argc > 5 && !strcmp(argv[5], "bags")) return Bags(host, secs);
    if (argc > 5 && !strcmp(argv[5], "vendo")) return Vendos(host, secs);
    if (argc > 5 && !strcmp(argv[5], "units")) return Units(host);
    double start = NowSec(); int phase = 0;
    FObj* mag = nullptr; FObj* mag3 = nullptr;
    struct Snap { int copies; bool kin; Vec3 pos; int ammo; } at3 = {}, at45 = {}, at55 = {};
    float slideAt2 = 1, slideAt29 = 1, slideLying = 1, slideShut = 1; int shutTold = 0;
    bool laserBefore = true, laserOn = false, laserOff = false, laserOnce = false;
    FObj *ejNear = nullptr, *ejFar = nullptr;
    bool ejected = false, magCarried = false, chamberLoaded = false, chamberEmptied = false;
    int magsAt86 = -1, ammoAt86 = -1;
    FObj* magBefore = nullptr; int restoresBefore = -1;
    bool keptIn = false, pistolByLeft = false, oneMagIn = false, noRebuildAtAttach = false;
    FObj* mag2 = nullptr; bool handedOn = false, mag2Dropped = false; int mags2 = -1;
    bool roundModelIn = false; int mags3 = -1; Vec3 rmRel = {9, 9, 9};
    bool chamberMirrored = false, magRoundMirrored = false, ownMagRoundsOff = false; int mirrorsAt8 = -1;
    while (NowSec() - start < secs) {
        double t = NowSec() - start;
        if (g_cfg.mode == Config::JOIN && !g_havePeer) g_havePeer = ResolvePeer();
        Receive();
        if (g_havePeer) {  // what the frame loop's SendState does (there's no real player here)
            static uint32_t seq = 0; StatePacket sp = {}; memcpy(sp.magic, "H3C1", 4); sp.version = kProtocol; sp.seq = ++seq; sp.sceneHash = 7;
            SendNoLoss(&sp, sizeof(sp));
        }
        // ghost hands = the other side's hands = the same poses here
        g_smooth[1] = {-0.3f, 1.2f, 0.4f, 0, 0, 0, 1}; g_smooth[2] = {0.3f, 1.2f, 0.4f, 0, 0, 0, 1};  // the friend's (unmoving) hands
        SendEvents(false);  // keepalives: the event channel finds the friend's game
        // the holder's item moves with the hand
        for (int h = 0; h < 2; h++) if (FObj* st = FLD(g_hand[h], O_HOLD, FObj*)) { st->go->pos = {g_handT[h]->pos.x, g_handT[h]->pos.y, g_handT[h]->pos.z + 0.1f}; }
        if (!host && !late && t > 13.2 && t < 13.5) {  // ours of the host's axe: thrown into the recycler here
            if (FObj* x = Find("Item_Axe")) { if (NetItem* n = NetByKey((Il2CppObject*)VrbOf(x))) { g_usedHere[n->id] = NowSec(); f_destroy((Il2CppObject*)x->go, nullptr); } }
            axeSeen = true;
        }
        if (!host && axeSeen && t > 15.0) recycledHere = Count("Item_Axe") == 0;
        if (!host && !late && !ejNear && t > 1.45) if (FObj* p = Find("Item_Pistol")) if (NetItem* n = NetByKey((Il2CppObject*)VrbOf(p))) if (!n->mine && HeldByPeer(*n)) {
            // 67: the host racks it: our copy throws a round out too, as the game does; and one of ours lies 2 m away
            if (n->takes.empty()) n->takes.resize(1);
            n->takes[0].full = true; SetChamber(p->go, nullptr);  // it was in the copy's chamber, as the game throws one out: 66
            ejNear = MakeItem("Item_Round", {p->go->pos.x + 0.05f, p->go->pos.y, p->go->pos.z}, 0); hk_StorableStart((Il2CppObject*)ejNear, nullptr);
            ejFar = MakeItem("Item_Round", {p->go->pos.x + 2.f, p->go->pos.y, p->go->pos.z}, 0); hk_StorableStart((Il2CppObject*)ejFar, nullptr);
        }
        g_enemies[0].netId = 77;  // paired again with each new friend
        if (host && !late && !axeTaken && t > 3.0) { axeTaken = true; NetRegister((Il2CppObject*)VrbOf(axe), nullptr, "picked up"); }
        if (host && !late) {
            if (phase == 0 && t > 0.8) Hover(1, Find("Item_Pistol"));
            if (phase == 0 && t > 1.0) { phase = 1; Grab(1, Find("Item_Pistol")); }                 // H picks up the pistol
            if (phase == 1 && t > 1.1 && t < 2.2) Find("Item_Pistol")->go->slide->pos = {0, 0, -0.03f};  // slide locked back
            if (phase == 1 && t > 1.2 && t < 2.15 && !ChamberCount(Find("Item_Pistol")->go)) SetChamber(Find("Item_Pistol")->go, MkRound(false));  // racked: a round in the chamber
            if (phase == 1 && t >= 2.15 && ChamberCount(Find("Item_Pistol")->go)) SetChamber(Find("Item_Pistol")->go, nullptr);  // and out again
            if (phase == 1 && ChamberCount(Find("Item_Pistol")->go)) {  // its round model slides in from the magazine
                FObj* g = Find("Item_Pistol")->go; float f = (float)((t - 1.2) / 0.6); if (f > 1) f = 1;
                EnsureDisplay(ChamberOfGo(g))->pos = {g->pos.x, g->pos.y + 0.02f, g->pos.z + 0.06f - 0.04f * f};
                FLD(FLD(ChamberOfGo(g), O_CHAMBER_DISPLAY, FObj*), O_DISPLAY_DATA, FObj*) = ChamberRound(g);
            }
            if (phase == 1 && t >= 2.15 && FLD(ChamberOfGo(Find("Item_Pistol")->go), O_CHAMBER_DISPLAY, FObj*))
                FLD(FLD(ChamberOfGo(Find("Item_Pistol")->go), O_CHAMBER_DISPLAY, FObj*), O_DISPLAY_DATA, FObj*) = nullptr;
            if (phase == 1 && t > 1.6 && t < 2.2) { FObj* g = Find("Item_Pistol")->go; FLD(CompOf(g, &kLaser), 0x60, bool) = true; FLD(CompOf(g, &kLight), 0x44, float) = 2; }  // laser on, light on
            if (phase == 1 && t >= 2.2) FLD(CompOf(Find("Item_Pistol")->go, &kLaser), 0x60, bool) = false;  // laser off
            if (phase == 1 && t > 1.3 && !ejected) {  // racking throws a round out: it appears right at the gun
                ejected = true;
                Vec3 gp = Find("Item_Pistol")->go->pos;
                FObj* r = MakeItem("Item_Round", {gp.x + 0.05f, gp.y, gp.z}, 0);
                hk_StorableStart((Il2CppObject*)r, nullptr);
            }
            if (phase == 1 && t >= 2.2) Find("Item_Pistol")->go->slide->pos = {0, 0, 0};
            if (t > 2.5 && t < 4.2) if (FObj* p = Find("Item_Pistol")) p->go->slide->pos = {0, 0, t < 3.95 ? -0.03f : 0.f};  // 68: put down open (locked back), shut while it lies
            if (phase == 1 && t > 2.3) { phase = 2; VrbOf(Find("Item_Pistol"))->ammo = 6; NetMarkActive(Find("Item_Pistol")); }  // fires once
            if (phase == 2 && t > 2.6) { phase = 3; FObj* st = FLD(g_hand[1], O_HOLD, FObj*); Drop(1); st->go->pos = {2, 0, 2}; }  // drops it
            if (phase == 3 && t > 4.75 && t < 4.85) blockedInHand = !Grab(0, Find("Item_Pistol"));  // in J's hand: can't be taken
            if (phase == 3 && t > 5.0) if (Grab(0, Find("Item_Pistol"))) phase = 4;  // J let go: takes it
            if (phase == 4 && t > 6.0) {  // a magazine, with rounds in it
                phase = 5; mag = MakeItem("Item_Mag", {0, 1, 0}, 7);
                for (int i = 0; i < 3; i++) FLD(MagDisplay(mag->go, i), O_DISPLAY_DATA, FObj*) = MkRound(false);
                SetMagRounds(mag->go, 7);
                Grab(1, mag);
            }
            if (phase >= 6 && phase <= 7 && mag) {  // in the pistol: the slide pushes the top round forward, out of the magazine
                FObj* g = Find("Item_Pistol")->go; float f = (float)((t - 7.2) / 0.4); f = f < 0 ? 0 : f > 1 ? 1 : f;
                DisplayGoOf(MagDisplay(mag->go, 0))->pos = {g->pos.x, g->pos.y + 0.05f, g->pos.z + 0.04f * f};
            }
            auto attachM = [&](FObj* m) {  // the right hand pushes it into the pistol's well: part of its compound now (still held)
                g_handT[1]->pos = {-0.3f, 1.1f, 0.4f};
                JoinInto(m->go, Find("Item_Pistol")->go);
            };
            auto attach = [&]() { attachM(mag); };
            auto release = [&](float z) {  // the magazine release: it drops out, nobody holds it
                Unjoin(CompOf(Find("Item_Pistol")->go, &kWell));
                mag->go->pos = {-0.3f, 0.02f, z};
            };
            if (phase == 5 && t > 7.0) { phase = 6; attach(); VrbOf(Find("Item_Pistol"))->ammo = 13; NetMarkActive(Find("Item_Pistol")); }
            if (phase == 6 && t > 8.3) { phase = 7; Drop(1); g_handT[1]->pos = {0.3f, 1.2f, 0.4f}; }  // seated: lets go
            if (phase == 7 && t > 10.4) { phase = 8; release(0.5f); }
            // a second reload with the same magazine, ejected again right away (before the friend's game got the pistol's new contents)
            if (phase == 8 && t > 11.0) { phase = 9; Grab(1, mag); }
            if (phase == 9 && t > 11.5) { phase = 10; attach(); }
            if (phase == 10 && t > 12.0) { phase = 11; Drop(1); g_handT[1]->pos = {0.3f, 1.2f, 0.4f}; }
            if (phase == 11 && t > 12.5) { phase = 12; release(0.8f); }
            if (phase == 12 && t > 14.0) {
                phase = 13; mag3 = MakeItem("Item_Mag", {0, 1, 0}, 5);
                FObj* comp = New(&kCompound); FLD(comp, O_COMP_ROOT, FObj*) = VrbOf(mag3);
                FLD(comp, O_COMP_CHILDREN, char*) = MkList({VrbOf(mag3), VrbOf(mag)});
                FLD(VrbOf(mag), O_VRB_PARENT, FObj*) = comp; FLD(VrbOf(mag3), O_VRB_PARENT, FObj*) = comp;
                Grab(1, mag3);
            }
        }
        if (!host && !late) {
            if (t > 3.6 && t < 3.7) { FObj* p = Find("Item_Pistol"); at3 = {Count("Item_Pistol"), p && VrbOf(p)->kin, p ? p->go->pos : Vec3{}, p ? VrbOf(p)->ammo : -1}; }
            if (phase == 0 && t > 3.8) Hover(0, Find("Item_Pistol"));
            if (phase == 0 && t > 4.0) { phase = 1; Grab(0, Find("Item_Pistol")); g_handT[0]->pos = {0, 1, 0}; }  // J takes the pistol off the floor
            if (phase == 1 && t > 4.7) { phase = 2; Drop(0); }  // and puts it down again: the host takes it
            if (t > 4.5 && t < 4.6) { FObj* p = Find("Item_Pistol"); at45 = {Count("Item_Pistol"), p && VrbOf(p)->kin, p ? p->go->pos : Vec3{}, p ? VrbOf(p)->ammo : -1}; }
            if (t > 5.8 && t < 5.9) { FObj* p = Find("Item_Pistol"); at55 = {Count("Item_Pistol"), p && VrbOf(p)->kin, p ? p->go->pos : Vec3{}, p ? VrbOf(p)->ammo : -1}; }
        }
        if (host) g_handT[0]->pos = {-0.3f, 1.2f, 0.4f};
        if (host && mag && !mag3 && FLD(VrbOf(mag), O_VRB_PARENT, FObj*) && FLD(g_hand[1], O_HOLD, FObj*) != mag) {
            Vec3 pp = Find("Item_Pistol")->go->pos; mag->go->pos = {pp.x, pp.y - 0.1f, pp.z};
        }
        // our copy's own gun script keeps putting its slide forward
        if (!host) for (auto* st : g_world) if (Live(st) && VrbOf(st)->kin && st->go->slide) st->go->slide->pos = {0, 0, 0};
        ItemsFrame((Il2CppObject*)g_player, 7, true, 0.011f);
        MsgPump();
        if (!host && !late) {
            if (FObj* p = t > 1.0 && t < 2.3 ? Find("Item_Pistol") : nullptr) {
                FObj *l = CompOf(p->go, &kLaser), *m = CompOf(p->go, &kLight); bool on = FLD(l, 0x60, bool);
                if (t < 1.25) laserBefore = on;
                if (t > 1.75 && t < 1.85) laserOn = on && FLD(m, 0x44, float) == 2;
                if (t > 2.2) laserOff = !on, laserOnce = l->ammo == 2;
            }
            if (t > 1.75 && t < 1.85) { FObj* p = Find("Item_Pistol"); if (p) slideAt2 = p->go->slide->pos.z;
                if (getenv("DBGS") && p) { NetItem* n = nullptr; for (auto& x : g_net) if (!x.mine) n = &x;
                    fprintf(stderr, "DBG t=%.3f slide %.4f parts %u have %d cur %.4f lp %.4f init %d held %d\n", t, p->go->slide->pos.z, n ? n->partCount : 0,
                        n && n->partCount > 1 ? n->parts[1].have : -1, n && n->partCount > 1 ? n->parts[1].curLp.z : 0, n && n->partCount > 1 ? n->parts[1].lp.z : 0,
                        n && n->partCount > 1 ? n->parts[1].curInit : -1, n ? (int)HeldByPeer(*n) : -9); } }
            if (t > 2.05 && t < 2.15) { FObj* p = Find("Item_Pistol"); if (p) slideAt29 = p->go->slide->pos.z; }
            // the host shuts it at 3.95 on its clock, which started 0.3 s earlier: about 3.65 here
            if (t > 3.4 && t < 3.55) { FObj* p = Find("Item_Pistol"); if (p) slideLying = p->go->slide->pos.z; }
            static int gotAtShut = -1;  // counted from when it's seen shut here: what's said after that
            if (t > 3.6 && t < 3.99 && gotAtShut < 0) if (FObj* p = Find("Item_Pistol")) if (p->go->slide->pos.z > -0.005f) gotAtShut = g_partsGot;
            if (t > 3.93 && t < 3.99 && gotAtShut >= 0) { FObj* p = Find("Item_Pistol"); if (p) slideShut = p->go->slide->pos.z; shutTold = g_partsGot - gotAtShut; }
            if (t > 1.55 && t < 1.65) { FObj* p = Find("Item_Pistol"); FObj* r = p ? ChamberRound(p->go) : nullptr;
                chamberLoaded = r && FLD(r, O_RD_DEF, FObj*) == g_roundDef && !FLD(r, O_RD_FIRED, bool); }
            if (t > 2.15 && t < 2.25) { FObj* p = Find("Item_Pistol"); chamberEmptied = p && ChamberCount(p->go) == 0; }
            if (getenv("DBGS")) { static int lr = -1, lm = -1; int nm = Count("Item_Mag");
                if (g_restores != lr || nm != lm) { fprintf(stderr, "DBG t=%.2f restores %d mags %d\n", t, g_restores, nm); lr = g_restores; lm = nm; } }
            if (t > 1.75 && t < 1.85) {  // the round model slid in on the host (host 2.05 s)
                FObj* p = Find("Item_Pistol"); FObj* d = p ? DisplayGo(p->go) : nullptr;
                if (d) rmRel = {d->pos.x - p->go->pos.x, d->pos.y - p->go->pos.y, d->pos.z - p->go->pos.z};
roundModelIn = d && DisplayRendOf(FLD(ChamberOfGo(p->go), O_CHAMBER_DISPLAY, FObj*))->forceOff;
            }
            auto mirrorAt = [&](Vec3 want) {  // one of our drawings of the host's rounds is there
                for (auto* d : g_madeDisplays) { FObj* g = DisplayGoOf(d); if (!Live(g) || !g->active) continue;
                    if (fabsf(g->pos.x - want.x) < 0.006f && fabsf(g->pos.y - want.y) < 0.006f && fabsf(g->pos.z - want.z) < 0.006f) return true; }
                return false;
            };
            if (t > 1.75 && t < 1.85) { FObj* p = Find("Item_Pistol"); if (p) chamberMirrored = mirrorAt({p->go->pos.x, p->go->pos.y + 0.02f, p->go->pos.z + 0.02f}); }
            if (t > 8.0 && t < 8.1) {  // host 8.3 s: the top round pushed 4 cm forward, in the pistol
                FObj* p = Find("Item_Pistol"); FObj* mg = Find("Item_Mag");
                if (p) magRoundMirrored = mirrorAt({p->go->pos.x, p->go->pos.y + 0.05f, p->go->pos.z + 0.04f});
                ownMagRoundsOff = mg && MagDisplay(mg->go, 0) && DisplayRendOf(MagDisplay(mg->go, 0))->forceOff &&
                                  DisplayRendOf(MagDisplay(mg->go, 2))->forceOff;
                mirrorsAt8 = 0; for (auto* d : g_madeDisplays) if (Live(DisplayGoOf(d)) && DisplayGoOf(d)->active) mirrorsAt8++;
            }
            if (t > 14.9 && t < 15.0) mags3 = Count("Item_Mag");  // palmed pair (host 14.0 s)
            if (t > 6.5 && t < 6.6) { magBefore = Find("Item_Mag"); restoresBefore = g_restores; }  // the host's magazine, in its hand
            if (t > 7.8 && t < 7.9) {  // pushed into the pistol (host 7.0 s), still held (host 8.1 s)
                FObj* p = Find("Item_Pistol"); FObj* mg = Find("Item_Mag");
                oneMagIn = Count("Item_Mag") == 1;
                noRebuildAtAttach = g_restores == restoresBefore;
                keptIn = mg && mg == magBefore && p && VrbOf(mg)->kin && fabsf(mg->go->pos.x - p->go->pos.x) < 0.01f &&
                    fabsf(mg->go->pos.y - (p->go->pos.y - 0.1f)) < 0.01f && fabsf(mg->go->pos.z - p->go->pos.z) < 0.01f;
                pistolByLeft = p && fabsf(p->go->pos.x + 0.3f) < 0.02f && fabsf(p->go->pos.y - 1.2f) < 0.02f && fabsf(p->go->pos.z - 0.5f) < 0.02f;
                if (getenv("DBGS")) fprintf(stderr, "DBG 7.2 mags %d mg %p before %p restores %d/%d mag (%.2f %.2f %.2f) pistol (%.2f %.2f %.2f)\n", Count("Item_Mag"),
                    (void*)mg, (void*)magBefore, g_restores, restoresBefore, mg ? mg->go->pos.x : 0, mg ? mg->go->pos.y : 0, mg ? mg->go->pos.z : 0,
                    p ? p->go->pos.x : 0, p ? p->go->pos.y : 0, p ? p->go->pos.z : 0);
            }
            if (t > 12.0 && t < 12.1) { mag2 = Find("Item_Mag"); }  // pushed in again (host 11.5 s)
            if (t > 13.4 && t < 13.5) {  // ejected again (host 12.5 s) before the friend's new snapshot came
                FObj* mg = Find("Item_Mag"); mags2 = Count("Item_Mag");
                handedOn = mg && mg == mag2;
                mag2Dropped = mg && fabsf(mg->go->pos.y - 0.02f) < 0.02f && fabsf(mg->go->pos.z - 0.8f) < 0.02f;
            }
            if (t > 9.8 && t < 9.9) {  // magazine in the pistol (host 10.1 s), after its new contents came
                FObj* p = Find("Item_Pistol"); FObj* mg = Find("Item_Mag");
                magsAt86 = Count("Item_Mag");
                magCarried = mg && p && VrbOf(mg)->kin && fabsf(mg->go->pos.x - p->go->pos.x) < 0.01f &&
                    fabsf(mg->go->pos.y - (p->go->pos.y - 0.1f)) < 0.01f && fabsf(mg->go->pos.z - p->go->pos.z) < 0.01f;
                ammoAt86 = mg ? MagRounds(mg->go) : -1;
                if (getenv("DBGS")) { NetItem* n = nullptr; for (auto& x : g_net) if (!x.mine && x.name[0] == 0 && Live((FObj*)x.key) && (FObj*)x.key == VrbOf(p)) n = &x;
                    fprintf(stderr, "DBG 9.3 ammo %d restores %d pending %d since %.2f now %.2f held %d\n", ammoAt86, g_restores, n ? (int)n->pending.size() : -1,
                        n ? n->lastReplace : 0, NowSec(), n ? (int)HeldByPeer(*n) : -9); }
            }
        }
        NetFlush();  // the frame's end, as in the game: 102
        usleep(11000);
    }
    int failures = 0;
    auto check = [&](bool ok, const char* what) { printf("  %-66s %s\n", what, ok ? "OK" : "FAIL"); if (!ok) failures++; };
    FObj* p = Find("Item_Pistol");
    printf("%s: pistols %d, knives %d, mags %d, saves %d, restores %d, destroys %d, msg bytes queued %llu\n", argv[1], Count("Item_Pistol"),
           Count("Item_Knife"), Count("Item_Mag"), g_saves, g_restores, g_destroys, (unsigned long long)M.bytesQueued);
    if (host && !late) {
        FObj* pin = p ? InterOf(p) : nullptr;
        check(Count("Item_Pistol") == 1, "one pistol (never duplicated)");
        check(p && !VrbOf(p)->kin, "host owns the pistol again (not following)");
        check(g_net.size() >= 1, "pistol is shared");
        check(blockedInHand, "the pistol in the friend's hand can't be grabbed");
        check(pin && FLD(g_hand[0], O_HOLD, FObj*) == p, "host takes it once they let go");
        (void)pin;
    } else if (!host && !late) {
        check(at3.copies == 1 && at3.kin, "after the host picked it up: one pistol here, following (kinematic)");
        check(ejNear && !Live(ejNear) && ejFar && Live(ejFar), "a round our copy threw out while the host racked it goes; one of ours 2 m away stays (67)");
        printf("  (pistol at %.2f %.2f %.2f at 3.6 s)\n", at3.pos.x, at3.pos.y, at3.pos.z);
        check(fabsf(at3.pos.x - 2) < 0.05f && fabsf(at3.pos.z - 2) < 0.05f, "dropped pistol landed where the host dropped it");
        check(at3.ammo == 6, "its contents updated after the host fired (6 rounds)");
        check(at45.copies == 1 && !at45.kin, "after picking it up here: ours (not kinematic)");
        check(at55.kin, "put down, the host took it: following again");
        check(g_forceDrops == 0, "...handed over by letting go (never pulled out of our hand)");
        printf("  (slide at 1.8 s (host 2.1 s, locked back for 1 s): %.3f, at 2.9 s: %.3f)\n", slideAt2, slideAt29);
        check(!laserBefore && laserOn, "the host switches a laser and a light on: on here too, while still held");
        check(laserOff && laserOnce, "...and the laser off again (each applied once)");
        if (!laserOff || !laserOnce) printf("  (at the end: off %d, once %d)\n", (int)laserOff, (int)laserOnce);
        check(fabsf(slideAt2 + 0.03f) < 0.008f, "slide locked back on the host: stays back on our copy (smoothed)");
        check(fabsf(slideAt29) < 0.002f, "slide back forward on our copy");
        check(fabsf(slideLying + 0.03f) < 0.008f, "put down open (locked back), it stays open on our copy while it lies there (68)");
        check(fabsf(slideShut) < 0.005f && shutTold >= 1, "...shut while it lies: shut here too, and said more than once (a lost one leaves it open) (68)");
        check(oneMagIn && keptIn, "magazine pushed in: our copy of it stays, sitting in the well");
        check(noRebuildAtAttach, "...and the pistol isn't rebuilt for it (no pop)");
        check(pistolByLeft, "hand on the magazine in the pistol: the pistol stays with the other hand");
        check(magsAt86 == 1, "in the pistol for a while: still just one magazine");
        check(magCarried, "the magazine is carried along with the pistol until attached");
        check(ammoAt86 == 7, "our copy of the magazine holds its 7 rounds");
        FObj* mg = Find("Item_Mag");
        if (mg) printf("  magazine at (%.2f, %.2f, %.2f) kin=%d\n", mg->go->pos.x, mg->go->pos.y, mg->go->pos.z, (int)VrbOf(mg)->kin);
        check(mags2 == 1 && handedOn, "ejected right after a reload: the same copy drops out (no new one)");
        check(mag2Dropped, "magazine dropped out with the release (nobody held it): it falls out here too");
        check(Count("Item_Knife") == 1, "untouched loot left alone");
        check(recycledHere, "an item of the host's recycled here: gone here for good");
        check(!Live(axe) && Live(axe2) && axeSeen, "enemy loot the host took: our enemy's is gone, though other and elsewhere; nothing else is");
        check(Count("Item_Round") == (ejFar && Live(ejFar) ? 2 : 1), "the round thrown out of the host's gun shows up here too");
        check(chamberLoaded, "round in the host's chamber: in our copy's chamber too");
        check(chamberEmptied, "chamber emptied on the host: empty on our copy too");
        printf("  (round model at (%.3f, %.3f, %.3f) from the pistol)\n", rmRel.x, rmRel.y, rmRel.z);
        check(roundModelIn, "our copy's own (unmoving) chamber round isn't drawn too");
        check(chamberMirrored, "the host's chamber round is drawn where theirs is");
        printf("  (round models drawn at 8.0 s: %d)\n", mirrorsAt8);
        check(magRoundMirrored, "the magazine's top round, pushed out by the host's slide, drawn where theirs is");
        check(ownMagRoundsOff, "...and our copy's own (stale) magazine rounds are switched off meanwhile");
        check(mags3 == 2, "palmed: the magazine already in the other's snapshot isn't doubled (2)");
        if (p) printf("  pistol at (%.2f, %.2f, %.2f)\n", p->go->pos.x, p->go->pos.y, p->go->pos.z);
        for (auto& n : g_net) printf("  net %08x mine=%d key=%p live=%d heldByPeer=%d stored=%d target=(%.2f,%.2f,%.2f) pending=%d\n", n.id, n.mine, (void*)n.key, Live((FObj*)n.key), (int)HeldByPeer(n), n.stored, n.target.px, n.target.py, n.target.pz, (int)n.pending.size());
        printf("  slots: %08x %08x, last item packet %.1fs ago; slot0 lp (%.2f,%.2f,%.2f) lq (%.2f,%.2f,%.2f,%.2f); smooth1 (%.2f,%.2f,%.2f)\n", g_remoteItems.slot[0].netId, g_remoteItems.slot[1].netId, NowSec() - g_lastItemRecv,
               g_remoteItems.slot[0].lp[0], g_remoteItems.slot[0].lp[1], g_remoteItems.slot[0].lp[2], g_remoteItems.slot[0].lq[0], g_remoteItems.slot[0].lq[1], g_remoteItems.slot[0].lq[2], g_remoteItems.slot[0].lq[3], g_smooth[1].px, g_smooth[1].py, g_smooth[1].pz);
        check(p && fabsf(p->go->pos.x - (-0.3f)) < 0.05f && fabsf(p->go->pos.z - 0.5f) < 0.05f, "pistol follows the host's hand");
    } else {
        check(Count("Item_Pistol") == 1, "late friend: one pistol (their own copy replaced)");
        check(p && VrbOf(p)->kin && VrbOf(p)->ammo == 13, "late friend: it's the host's (following, 13 rounds)");
        check(Count("Item_Knife") == 1, "late friend: untouched loot left alone");
    }
    printf(failures ? "SOME FAILED\n" : "ALL OK\n");
    _exit(failures ? 1 : 0);
}
