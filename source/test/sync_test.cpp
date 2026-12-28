// Test of the co-op sync layer with a small fake game
#include <sys/syscall.h>
#include <unistd.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/socket.h>
static int g_dropPct = getenv("DROP") ? atoi(getenv("DROP")) : 30;
static long g_sent = 0, g_dropped = 0;
static bool g_lossless = false;
static ssize_t lossy_sendto(int fd, const void* b, size_t n, int fl, const struct sockaddr* a, socklen_t al) {
    g_sent++;
    if (!g_lossless && rand() % 100 < g_dropPct) { g_dropped++; return (ssize_t)n; }
    return syscall(SYS_sendto, fd, b, n, fl, a, al);
}
#define sendto lossy_sendto
#include <set>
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
extern "C" void A64HookFunction(void* const, void* const, void** r) { if (r) *r = nullptr; }

// ==== fake objects (all share a header with a non-null m_CachedPtr) ====
struct FObj { void* k; void* mon; void* cached; uint8_t pad[0x180]; Vec3 pos; bool dead; int exploded, severed, teleports; const char* name; };
static FObj* New(const char* name = "") { auto* o = (FObj*)calloc(1, sizeof(FObj)); o->cached = (void*)1; o->name = name; return o; }
static void* MkArray(std::vector<void*> v) {
    char* a = (char*)calloc(1, 0x20 + 8 * v.size()); *(uint64_t*)(a + 0x18) = v.size(); *(void**)(a + 0x10) = (void*)1;
    for (size_t i = 0; i < v.size(); i++) ((void**)(a + 0x20))[i] = v[i];
    return a;
}
static uint32_t f_arrlen(void* a) { return (uint32_t) * (uint64_t*)((char*)a + 0x18); }
#define FLD(o, off, T) (*(T*)((char*)(o) + (off)))
static Il2CppString* MkStr(const char* s) { size_t n = strlen(s); auto* st = (Il2CppString*)calloc(1, sizeof(Il2CppString) + n * 2); st->length = (int)n; for (size_t i = 0; i < n; i++) st->chars[i] = s[i]; return st; }
static std::string Str(Il2CppString* s) { char b[512]; Utf16ToUtf8(s, b, sizeof(b)); return b; }

enum { OFF_SOSIG_BODY = 0x20, OFF_SOSIG_PROF = 0x28, OFF_SOSIG_TEAM = 0x30, OFF_BODY_SOSIG = 0x20, OFF_BODY_LINKS = 0x28, OFF_BODY_CORE = 0x30,
       OFF_BODY_MUSTARD = 0x38, OFF_BODY_LASTHIT = 0x40, OFF_LINK_BODY = 0x20, OFF_LINK_INDEX = 0x28, OFF_MGR_LIST = 0x20,
       OFF_REF = 0x20, OFF_FAC_HUB = 0x20, OFF_FAC_STATE = 0x50, OFF_BOARD_FAC = 0x20, OFF_BOARD_HUB = 0x40, OFF_GR_SCENE = 0x20, OFF_GR_STATE = 0x40, OFF_GR_HEALTH = 0x41 };
static char kMgr[8], kMgrP[8], kFac[8], kFacP[8], kBoard[8], kGrinder[8], kCfg[8], kLinkArr[8], kProfT[8], kDoor[8], kProp[8], kExtr[8], kSec[8], kSecP[8], kLas[8];
static FObj* g_las[2] = {};  // wandering lasers: both games run the first; only the friend's runs the second (the host's is out of sight)
static float LasAt(int k, int i) { return ((float*)(FLD(g_las[k], 0x50, char*) + 0x20))[i]; }
static FObj* NewLaser(Vec3 p, float a, float b) {
    FObj* l = New("laser"); l->pos = p; FLD(l, 0x28, float) = 4;
    char* v[3]; for (auto& x : v) { x = (char*)calloc(1, 0x40); *(uint64_t*)(x + 0x18) = 2; }
    ((float*)(v[0] + 0x20))[0] = a; ((float*)(v[0] + 0x20))[1] = b;
    FLD(l, 0x50, char*) = v[0]; FLD(l, 0x58, char*) = v[1]; FLD(l, 0x60, char*) = v[2]; return l;
}
static void RunLaser(int k, float lo, float hi, double now) {  // LaserEmitterRandomLinear.OnUpdate
    static double last[2] = {}; float dt = last[k] ? (float)(now - last[k]) : 0; last[k] = now; FObj* l = g_las[k]; if (!l) return;
    float *p = (float*)(FLD(l, 0x50, char*) + 0x20), *t = (float*)(FLD(l, 0x60, char*) + 0x20); uint8_t* d = (uint8_t*)FLD(l, 0x58, char*) + 0x20;
    for (int i = 0; i < 2; i++) {
        p[i] += (d[i] ? 0.1f : -0.1f) * dt;
        if (t[i] < (float)now) { t[i] = (float)now + 0.3f + (rand() % 100) * 0.01f; d[i] = !d[i]; }
        if (p[i] < lo) p[i] = lo, d[i] = 1;
        if (p[i] > hi) p[i] = hi, d[i] = 0;
    }
}
FObj* g_door; static FObj *g_prop, *g_extr, *g_sec; static int g_breaks = 0, g_alerts = 0, g_pressed = 0;
enum { OFF_DOOR_OPEN = 0x20, OFF_DOOR_COIN = 0x28, OFF_COIN_UNL = 0x20, OFF_PROP_BROKEN = 0x20, OFF_SEC_ACTIVE = 0x20, OFF_SEC_START = 0x24, OFF_SEC_WHERE = 0x28, OFF_SEC_DISP = 0x38, OFF_EXTR_CAN = 0x20 };
static bool g_host; static uint64_t g_ent; static int g_rangeBase;

// ==== enemies ====
struct Enemy { FObj *sosig, *body, *core; FObj* links[4]; FObj *loco, *nav, *brain, *mem, *occ; };
enum { OFF_SOSIG_LOCO = 0x38, OFF_SOSIG_BRAIN = 0x48, OFF_LOCO_NAV = 0x28, OFF_LOCO_LINK = 0x30, OFF_BRAIN_THREAT = 0x60, OFF_BRAIN_MEM = 0x30, OFF_BODY_STATE = 0x100, OFF_NAV_VEL = 0x20, OFF_NAV_YAW = 0x30, OFF_NAV_GOAL = 0x40, OFF_NAV_REAL = 0x44, OFF_MEM_HEARD = 0x20, OFF_LINK_VFX = 0x30, OFF_HITPOS = 0x20, OFF_HITNRM = 0x2c, OFF_LINK_INTEG = 0xa0, OFF_LINK_START = 0xa4, OFF_LINK_CUT = 0xa8 };
static std::vector<Enemy> g_fe;
static bool g_bledHere = false;
static std::vector<FObj*> g_profs;
static FObj *g_mgr, *g_flist;
static FObj* Prof(const char* n) { for (auto* p : g_profs) if (!strcmp(p->name, n)) return p; g_profs.push_back(New(n)); return g_profs.back(); }
static void SetList() { std::vector<void*> v; for (auto& e : g_fe) v.push_back(e.sosig); FLD(g_flist, 0x10, void*) = MkArray(v); FLD(g_flist, 0x18, int) = (int)v.size(); }
static Enemy& AddEnemy(FObj* prof, Vec3 feet, int team) {
    Enemy e; e.sosig = New("sosig"); e.body = New("body"); e.core = New("core");
    e.sosig->pos = feet; e.core->pos = {feet.x, feet.y + 1.f, feet.z};
    FLD(e.sosig, OFF_SOSIG_BODY, FObj*) = e.body; FLD(e.sosig, OFF_SOSIG_PROF, FObj*) = prof; FLD(e.sosig, OFF_SOSIG_TEAM, int) = team;
    FLD(e.body, 0x190, FObj*) = New("OnLinkConnectionsChanged"); FLD(e.body, OFF_BODY_SOSIG, FObj*) = e.sosig; FLD(e.body, OFF_BODY_CORE, FObj*) = e.core; FLD(e.body, OFF_BODY_MUSTARD, float) = 100;
    std::vector<void*> lv;
    for (int i = 0; i < 4; i++) { e.links[i] = New("link"); FLD(e.links[i], OFF_LINK_BODY, FObj*) = e.body; FLD(e.links[i], OFF_LINK_INDEX, int) = i; FLD(e.links[i], 0x58, FObj*) = e.links[i]; FLD(e.links[i], 0x80, FObj*) = New("grip"); FLD(e.links[i], OFF_LINK_INTEG, float) = FLD(e.links[i], OFF_LINK_START, float) = 100; e.links[i]->pos = {feet.x, feet.y + 0.3f * i, feet.z}; lv.push_back(e.links[i]); }
    void* arr = MkArray(lv); *(void**)arr = kLinkArr; FLD(e.body, OFF_BODY_LINKS, void*) = arr;
    e.loco = New("loco"); e.nav = New("nav"); e.brain = New("brain"); e.mem = New("mem"); e.nav->pos = feet;
    FLD(e.sosig, OFF_SOSIG_LOCO, FObj*) = e.loco; FLD(e.sosig, OFF_SOSIG_BRAIN, FObj*) = e.brain; FLD(e.loco, OFF_LOCO_NAV, FObj*) = e.nav; FLD(e.brain, OFF_BRAIN_MEM, FObj*) = e.mem;
    FLD(e.loco, 0x100, FObj*) = e.sosig; e.nav->cached = e.nav;  // the engine's side of an agent is the agent itself: f_resetPath
    // its part in the game's hiding: {has, value} visible at 0x20, dynamic 0x30, superOccluded 0x33, rooms 0x38, enabled 0x60
    e.occ = New("occ"); FLD(e.sosig, 0xe8, FObj*) = e.occ; FLD(e.occ, 0x38, FObj*) = New("rooms"); FLD(e.occ, 0x60, bool) = true;
    FObj* rd = New("rend"); rd->pos = e.core->pos; FLD(e.sosig, 0x150, FObj*) = rd;  // its SosigDamageRenderer
    g_fe.push_back(e); SetList(); return g_fe.back();
}
static int g_killsHere = 0;  // N6: kills that count in this game (EventTracker.Track in SosigBody.Die, hk_Track)
static void f_die(Il2CppObject* body, void*, const MethodInfo*) { if (!((FObj*)body)->dead && !g_ecoMirror && KillIsMine(body)) g_killsHere++; ((FObj*)body)->dead = true; }
// 60: wounds drawn on a renderer (world positions); the renderer's space is its position
static double g_testWoundAt = 0;
static int kRendType; static std::vector<std::pair<Vec3, Vec3>> g_drawn; static int g_drawnLines = 0;
static std::map<std::pair<void*, void*>, std::vector<void*>> g_fakeComps;  // 59: a knife's blades, a part's colliders
static std::map<std::pair<void*, void*>, bool> g_ignored;                   // 59: Physics.IgnoreCollision
static int kBladeType, kColType;
static void* f_compsDeepS(Il2CppObject* go, Il2CppObject* type, bool, bool, bool, bool, void*, const MethodInfo*) {
    { auto it = g_fakeComps.find({go, type}); if (it != g_fakeComps.end() && !it->second.empty()) return MkArray(it->second); }
    if (type == (Il2CppObject*)&kRendType && FLD(go, 0x150, FObj*)) return MkArray({FLD(go, 0x150, FObj*)});
    return MkArray({});
}
// Transform.IsChildOf: a renderer hangs on the enemy that lists it (WoundCarrier)
static int g_climbs = 0;
static bool f_isChildOf(Il2CppObject* t, Il2CppObject* top, const MethodInfo*) {
    void* arr = t == top ? nullptr : f_compsDeepS(top, (Il2CppObject*)&kRendType, 0, 0, 0, 0, nullptr, nullptr);
    for (uint32_t i = 0; arr && i < il2cpp_array_length(arr); i++) if (ArrayAt(arr, i) == t) { g_climbs++; return true; }
    return t == top;
}
static Vec3 f_inv(Il2CppObject* t, Vec3 p, const MethodInfo*) { Vec3 o = ((FObj*)t)->pos; return {p.x - o.x, p.y - o.y, p.z - o.z}; }
static Vec3 f_fwd(Il2CppObject* t, Vec3 p, const MethodInfo*) { Vec3 o = ((FObj*)t)->pos; return {p.x + o.x, p.y + o.y, p.z + o.z}; }
struct DrawnOn { FObj *sosig, *rend; bool line; int pa, pb; Vec3 a, b; };  // 60: the same, by the body part each end is nearest to
static std::vector<DrawnOn> g_drawnOn;
static void NoteDrawn(Il2CppObject* r, bool line, Vec3 a, Vec3 b) {
    DrawnOn d = {nullptr, (FObj*)r, line, -1, -1, {}, {}};
    for (auto& e : g_fe) { bool his = FLD(e.sosig, 0x150, FObj*) == (FObj*)r; for (auto* x : g_fakeComps[{e.sosig, &kRendType}]) his |= x == r; if (his) {
        d.sosig = e.sosig; float da = 1e9f, db = 1e9f;
        for (int i = 0; i < 4; i++) { Vec3 u = Minus(a, e.links[i]->pos), v = Minus(b, e.links[i]->pos); if (Len2(u) < da) da = Len2(u), d.pa = i, d.a = u; if (Len2(v) < db) db = Len2(v), d.pb = i, d.b = v; } } }
    g_drawnOn.push_back(d);
}
static void f_addDmg(Il2CppObject* r, Vec3 p, float, float, float, float, const MethodInfo*) { NoteDrawn(r, false, p, p); Vec3 o = ((FObj*)r)->pos; g_drawn.push_back({{p.x - o.x, p.y - o.y, p.z - o.z}, {0, 0, 0}}); }
static void f_addLine(Il2CppObject* r, Vec3 a, float, Vec3 b, float, float, float, float, const MethodInfo*) {
    NoteDrawn(r, true, a, b); Vec3 o = ((FObj*)r)->pos; g_drawnLines++; g_drawn.push_back({{a.x - o.x, a.y - o.y, a.z - o.z}, {b.x - o.x, b.y - o.y, b.z - o.z}}); }
static void f_deplete(Il2CppObject* body, float amt, void* dmg, const MethodInfo*) {
    FObj* b = (FObj*)body; if (b->dead) return;
    if (dmg && *(char*)dmg) memcpy((char*)b + OFF_BODY_LASTHIT, (char*)dmg + 8, 16);
    float& m = FLD(b, OFF_BODY_MUSTARD, float); m -= amt; if (m <= 0) f_die(body, nullptr, nullptr);
}
static bool f_dead(Il2CppObject* body, const MethodInfo*) { return ((FObj*)body)->dead; }
static Il2CppObject* f_core(Il2CppObject* body, const MethodInfo*) { return (Il2CppObject*)FLD(body, OFF_BODY_CORE, FObj*); }
static Il2CppObject* f_compT(Il2CppObject* c, const MethodInfo*) { return c; }
static Vec3 f_getPos(Il2CppObject* t, const MethodInfo*) { return ((FObj*)t)->pos; }
static void f_teleport(Il2CppObject* body, Vec3 from, Vec3 to, const MethodInfo*) {
    FObj* c = FLD(body, OFF_BODY_CORE, FObj*); c->pos = {c->pos.x + to.x - from.x, c->pos.y + to.y - from.y, c->pos.z + to.z - from.z};
    ((FObj*)body)->teleports++;
}
// the navigation agent carries the enemy; its body is drawn back to it every frame
static void f_velocity(Il2CppObject* n, Vec3 v, const MethodInfo*) { FLD(n, OFF_NAV_VEL, Vec3) = v; }
static bool f_warp(Il2CppObject* n, Vec3 p, const MethodInfo*) { ((FObj*)n)->pos = p; return true; }
static bool f_yes(Il2CppObject*, const MethodInfo*) { return true; }
static void f_face(Il2CppObject* l, Vec3 d, bool, float, const MethodInfo*) { FLD(FLD(l, OFF_LOCO_NAV, FObj*), OFF_NAV_YAW, float) = atan2f(d.x, d.z) * 57.29578f; }
static void f_linVel(Il2CppObject* o, Vec3 v, const MethodInfo*) { FObj* l = (FObj*)o; FLD(o, 0x70, Vec3) = v; l->pos.x += v.x * 0.011f; l->pos.y += v.y * 0.011f; l->pos.z += v.z * 0.011f; }
static void f_ballistic(Il2CppObject* b, float, const MethodInfo*) { FLD(b, OFF_BODY_STATE, int) = 1; }
static Quat f_getRot(Il2CppObject* t, const MethodInfo*) { float h = FLD(t, OFF_NAV_YAW, float) / 57.29578f / 2; return {0, sinf(h), 0, cosf(h)}; }
static double g_lastMove = 0; static bool g_wander = false;
static void MoveEnemies() {
    double now = NowSec(); float dt = g_lastMove ? (float)(now - g_lastMove) : 0; g_lastMove = now;
    for (auto& e : g_fe) {
        if (e.body->dead) continue;
        Vec3& v = FLD(e.nav, OFF_NAV_VEL, Vec3);
        // each game's enemies have their own idea; like a NavMeshAgent they speed up towards it
        Vec3 w = g_wander ? Vec3{1.5f, 0, g_host ? 0.5f : -2.f} : Vec3{0, 0, 0};
        float lim = 8 * dt, dx = w.x - v.x, dz = w.z - v.z, l = hypotf(dx, dz);
        if (l > lim) dx *= lim / l, dz *= lim / l;
        v = {v.x + dx, 0, v.z + dz};
        if (FLD(e.nav, OFF_NAV_GOAL, bool)) v = {0, 0, 0};  // at the end of its path: test/sosigs.inc
        FLD(e.nav, OFF_NAV_REAL, Vec3) = v;
        e.nav->pos = {e.nav->pos.x + v.x * dt, e.nav->pos.y, e.nav->pos.z + v.z * dt};
        float k = 1 - expf(-dt * 12);
        e.core->pos = {e.core->pos.x + (e.nav->pos.x - e.core->pos.x) * k, e.core->pos.y, e.core->pos.z + (e.nav->pos.z - e.core->pos.z) * k};
    }
}
static void f_explode(Il2CppObject* l, float, const MethodInfo*) { ((FObj*)l)->exploded++; }
static void f_sever(Il2CppObject* l, const MethodInfo*) { ((FObj*)l)->severed++; }
static bool f_isExploded(Il2CppObject* l, const MethodInfo*) { return ((FObj*)l)->exploded > 0; }
static bool f_isSevered(Il2CppObject* l, const MethodInfo*) { return ((FObj*)l)->severed > 0; }
static void* MkDmg(uint64_t entity) { char* d = (char*)calloc(1, 0x200); d[0] = 1; memcpy(d + 8 + 4, &entity, 8); return d; }  // Nullable<DamageSummary>
static void Hit(Enemy& e, float amt, uint64_t by) { Vec3 c = e.core->pos; FLD(e.body, OFF_BODY_LASTHIT + OFF_HITPOS, Vec3) = {c.x + 0.1f, c.y + 0.2f, c.z}; FLD(e.body, OFF_BODY_LASTHIT + OFF_HITNRM, Vec3) = {1, 0, 0}; f_deplete((Il2CppObject*)e.body, amt, by ? MkDmg(by) : nullptr, nullptr); }
static Il2CppString* f_name(Il2CppObject* o, const MethodInfo*) { return MkStr(((FObj*)o)->name); }

// ==== Weenies: fly by themselves (unless taken off the update list), take hits, lose parts, blow up ====
enum { OFF_W_RB = 0x100, OFF_W_COMPS = 0x108, OFF_W_MODS = 0x110, OFF_W_HEALTH = 0x118, OFF_W_TAKEN = 0x11c, OFF_W_VISION = 0x120, OFF_W_FLIGHT = 0x121,
       OFF_W_DEAD = 0x122, OFF_W_HIT = 0x128, OFF_W_REF = 0x138, OFF_W_REG = 0x140, OFF_W_KIN = 0x141,
       OFF_C_BEHAV = 0x100, OFF_C_THRESH = 0x104, OFF_M_WEENIE = 0x108, OFF_X_TRIG = 0x110, OFF_X_BOOM = 0x111, OFF_X_AT = 0x114 };
static char kWeenie[8], kWeenieT[8], kExpl[8], kComp[8], kWSec[8], kRoomT[8];
enum { OFF_S_ROOM = 0x118, OFF_S_DOORS = 0x120 };  // a Sec Weenie: _lockedRoom, _lockedDoors (a List: 0x10 array, 0x18 size)
static FObj *g_room, *g_wsec0; static int g_secLocks = 0, g_secUnlocks = 0, g_secBeams = 0;
static void SecLock(FObj* sec, FObj* room) {  // WeenieModuleSec.LockRoom: the room's door shut and locked, a beam to it
    if (FLD(sec, OFF_S_ROOM, FObj*) == room) return; FLD(sec, OFF_S_ROOM, FObj*) = room; extern FObj* g_door; FLD(g_door, 0x20, bool) = false;
    FObj* l = FLD(sec, OFF_S_DOORS, FObj*); FLD(l, 0x10, void*) = MkArray({g_door}); FLD(l, 0x18, int) = 1; g_secLocks++; }
static void SecUnlock(FObj* sec) {  // UnlockRoom: unlocked and opened
    if (!FLD(sec, OFF_S_ROOM, FObj*)) return; FLD(sec, OFF_S_ROOM, FObj*) = nullptr; extern FObj* g_door; FLD(g_door, 0x20, bool) = true;
    FLD(FLD(sec, OFF_S_DOORS, FObj*), 0x18, int) = 0; g_secUnlocks++; }
struct FW { FObj *w, *flight, *eye, *ex; };
static std::vector<FW> g_fw;
static std::vector<FObj*> g_wStartLater;
static int g_wDestructs = 0, g_wTriggers = 0, g_wBooms = 0, g_wFlightsGone = 0;
static bool g_selfFuse = false;  // the Weenies' fuses light by themselves (a threat came near)
static const char* kWeenieRefs[3] = {"footlong.base:Items/Enemies/Weenie_Basic.asset", "footlong.base:Items/Enemies/Weenie_Boom.asset", "footlong.base:Items/Enemies/Weenie_Late.asset"};
static FObj* g_wDefs[3];
static FObj* NewWeenie(int kind, Vec3 at) {
    FW f; f.w = New("Weenie(Clone)"); f.w->k = kWeenie; f.w->pos = at;
    FLD(f.w, OFF_W_RB, FObj*) = f.w; FLD(f.w, OFF_W_HEALTH, float) = 100;
    FLD(f.w, OFF_W_REF, Il2CppString*) = MkStr(kWeenieRefs[kind]);
    f.flight = New("flight"); f.flight->k = kComp; FLD(f.flight, OFF_C_BEHAV, int) = 1; FLD(f.flight, OFF_C_THRESH, float) = 100;
    f.eye = New("eye"); f.eye->k = kComp; FLD(f.eye, OFF_C_BEHAV, int) = 2; FLD(f.eye, OFF_C_THRESH, float) = 50;
    FLD(f.w, OFF_W_COMPS, void*) = MkArray({f.flight, f.eye});
    f.ex = nullptr;
    if (kind == 1) { f.ex = New("exploding"); f.ex->k = kExpl; FLD(f.ex, OFF_M_WEENIE, FObj*) = f.w; FLD(f.w, OFF_W_MODS, void*) = MkArray({f.ex}); }
    else if (kind == 0) { FObj* sec = New("sec"); sec->k = kWSec; FLD(sec, OFF_M_WEENIE, FObj*) = f.w; FLD(sec, OFF_S_DOORS, FObj*) = New("list"); FLD(f.w, OFF_W_MODS, void*) = MkArray({sec}); }
    else FLD(f.w, OFF_W_MODS, void*) = MkArray({});
    g_fw.push_back(f);
    g_wStartLater.push_back(f.w);  // Unity calls Start before its first frame, not at once
    return f.w;
}
static FW* FWOf(FObj* w) { for (auto& f : g_fw) if (f.w == w) return &f; return nullptr; }
static std::vector<FObj*> g_wDying;  // destroyed at the end of the frame, as Unity does
static void WDestruct(FObj* w) { if (FLD(w, OFF_W_DEAD, bool)) return; FLD(w, OFF_W_DEAD, bool) = true; g_wDestructs++; g_wDying.push_back(w); }
static void WDamage(FObj* w, float amt, uint64_t by) {  // Weenie.ProcessDamage
    FLD(w, OFF_W_TAKEN, float) += amt; FLD(w, OFF_W_HIT, uint64_t) = by;
    if (FLD(w, OFF_W_TAKEN, float) > FLD(w, OFF_W_HEALTH, float)) WDestruct(w);
}
static void WPartGone(FObj* w, int how) { if (how == 1 && !FLD(w, OFF_W_FLIGHT, bool)) FLD(w, OFF_W_FLIGHT, bool) = true, g_wFlightsGone++; if (how == 2) FLD(w, OFF_W_VISION, bool) = true; if (how == 3) WDestruct(w); }
static void WHit(FObj* w, FObj* part, float dmg, uint64_t by) {  // WeenieComponent.OnHit
    int how = FLD(part, OFF_C_BEHAV, int);
    if (how) { float& t = FLD(part, OFF_C_THRESH, float); t -= dmg; if (t <= 0) { WPartGone(w, how); FLD(part, OFF_C_BEHAV, int) = 0; } }
    WDamage(w, dmg, by);
}
static void WDetonate(FObj* ex) { if (FLD(ex, OFF_X_BOOM, bool)) return; FLD(ex, OFF_X_BOOM, bool) = true; g_wBooms++; WDestruct(FLD(ex, OFF_M_WEENIE, FObj*)); }
static void WTrigger(FObj* ex) { if (FLD(ex, OFF_X_TRIG, bool)) return; FLD(ex, OFF_X_TRIG, bool) = true; FLD(ex, OFF_X_AT, float) = (float)NowSec(); g_wTriggers++; }
static void f_exUpdate(Il2CppObject* self, const MethodInfo*) {  // WeenieModuleExploding.Update
    FObj* ex = (FObj*)self;
    if (g_selfFuse) WTrigger(ex);
    if (FLD(ex, OFF_X_TRIG, bool) && NowSec() - FLD(ex, OFF_X_AT, float) > 1.0) WDetonate(ex);
}
static double g_lastFly = 0;
static void FlyWeenies() {
    double now = NowSec(); float dt = g_lastFly ? (float)(now - g_lastFly) : 0; g_lastFly = now;
    for (FObj* w : g_wDying) w->cached = nullptr;
    g_wDying.clear();
    std::vector<FObj*> start; start.swap(g_wStartLater);
    for (FObj* w : start) if (w->cached) ((void (*)(Il2CppObject*, const MethodInfo*))MethodPtr(WN.mStart))((Il2CppObject*)w, WN.mStart);
    for (auto& f : g_fw) {
        if (!f.w->cached) continue;
        if (f.ex) ((void (*)(Il2CppObject*, const MethodInfo*))MethodPtr(WN.mExUpdate))((Il2CppObject*)f.ex, WN.mExUpdate);
        if (!FLD(f.w, OFF_W_REG, bool) || FLD(f.w, OFF_W_FLIGHT, bool)) continue;  // OnUpdate: only on the update list
        // each game's would fly its own way
        f.w->pos.z += (g_host ? 0.6f : -0.9f) * dt; f.w->pos.x += (g_host ? 0.3f : 0.7f) * dt;
        FLD(f.w, 0x30, float) += (g_host ? 40.f : -25.f) * dt;  // and turn
    }
}
static FW* WeenieNear(float x, float z) { for (auto& f : g_fw) { if (!f.w->cached) continue; float dx = f.w->pos.x - x, dz = f.w->pos.z - z; if (dx * dx + dz * dz < 4) return &f; } return nullptr; }

// ==== scenes and runs ====
static const char* kSceneIds[3] = {"footlong.base:Scenes/Hub.asset", "footlong.base:Scenes/Facility.asset", "footlong.base:Scenes/Scoreboard.asset"};
static FObj* g_sceneDefs[3];  // SceneDefs
static FObj *g_fac, *g_board, *g_run, *g_loadingDef, *g_currentDef, *g_grinder, *g_decoy, *g_hubMgr;
static char kHubCls[8];
static bool g_noDecoy = getenv("KEEP_OFF") != nullptr;  // KEEP_OFF=1: no second grinder, as before 69
static uint32_t g_scene = 1; static double g_loadEnd = 0, g_facSince = 0;
static int g_loadsWhileBuilt = 0;  // 69: what you brought isn't on you yet
static int g_runsSet = 0, g_xpGot = 0;
static int g_keepState = -1, g_keepHealth = -1, g_startedRuns = 0, g_doubleLoads = 0;
static std::vector<std::string> g_visited;
static int RunSeed() { return g_run ? FLD(g_run, 0x18, int) : 0; }
static FObj* LevelOf(int b, int s) { void* ba = FLD(g_run, 0x28, void*); FObj* bi = (FObj*)ArrayAt(ba, b); return (FObj*)ArrayAt(FLD(bi, 0x30, void*), s); }
static FObj* CurLevel() { return LevelOf(FLD(g_run, 0x30, int), FLD(g_run, 0x34, int)); }
static void Load(FObj* def, int keep, bool health) {
    if (g_loadingDef) { g_doubleLoads++; return; }  // the real game only logs a warning
    if (g_fac && FLD(g_fac, OFF_FAC_STATE, int) == 0) g_loadsWhileBuilt++;
    g_loadingDef = def; g_loadEnd = NowSec() + 0.6; g_keepState = keep; g_keepHealth = health;
}
static Il2CppObject* f_getRun(const MethodInfo*) { return (Il2CppObject*)g_run; }
static bool f_isLoading(const MethodInfo*) { return g_loadingDef != nullptr; }
static void SetRef(void* at, const char* id) { Il2CppString* s = MkStr(id); memcpy(at, &s, 8); }
static void StartRun(void* config) {  // Facility.StartRun: the campaign is baked from the seed
    g_startedRuns++;
    g_run = New("FacilityRun");
    FLD(g_run, 0x10, void*) = config;
    int seed = FLD(config, 0x30, bool) ? g_rangeBase + g_startedRuns : FLD(config, 0x34, int);
    FLD(g_run, 0x18, int) = seed;
    std::vector<void*> lv;
    for (int i = 0; i < 3; i++) { FObj* l = New("Level"); FLD(l, 0x30, int) = seed * 10 + i; FLD(l, 0x60, FObj*) = New("Results"); FLD(l, 0x68, int) = 0; FLD(l, 0x6c, int) = i; lv.push_back(l); }
    FObj* biome = New("Biome"); FLD(biome, 0x30, void*) = MkArray(lv);
    FLD(g_run, 0x28, void*) = MkArray({biome});
}
static void Leave(bool hub, FObj* next) {
    FObj* r = FLD(CurLevel(), 0x60, FObj*); FLD(r, 0x10, int) = 1; FLD(r, 0x11c, bool) = hub;
    if (next) memcpy((char*)r + 0x120, (char*)next + 0x68, 8);
    FLD(g_fac, OFF_FAC_STATE, int) = 2; Load(g_sceneDefs[2], 2, true);
}
static bool g_menu = false, g_frozen = false;  // the pause menu; TimeManager.Paused
static void Menu(bool open) { g_menu = g_frozen = open; }
static FObj* g_me; static double g_fadeEnd = 0;  // the player: dies, the screen fades, the level ends
static void Die() { if (!FLD(g_me, 0x20, bool)) { FLD(g_me, 0x20, bool) = true; g_fadeEnd = NowSec() + 0.5; } }
static void DieHere() { if (!g_fac) return; FObj* r = FLD(CurLevel(), 0x60, FObj*); FLD(r, 0x10, int) = 0; FLD(g_fac, OFF_FAC_STATE, int) = 2; Load(g_sceneDefs[2], 0, false); }
static void ButtonContinue() {
    if (g_loadingDef) return;
    FObj* r = FLD(CurLevel(), 0x60, FObj*);
    if (FLD(r, 0x11c, bool)) { Load(g_sceneDefs[0], 0, false); return; }
    memcpy((char*)g_run + 0x30, (char*)r + 0x120, 8); Load(g_sceneDefs[1], 2, true);
}
static Il2CppObject* MenusAsset(const std::string& id);  // menus_fake.inc (94-96)
static void* MenusFind(Il2CppObject* type, bool inactive);
static Il2CppObject* MenusInvoke(const MethodInfo* m, void* self, void** a, bool* handled);
static bool f_tryCreate(Il2CppString* id, void* out, const MethodInfo*) {
    std::string s = Str(id); if (s.find(':') == std::string::npos) return false;  // "module:path"
    memset(out, 0, 32); memcpy(out, &id, 8); ((uint64_t*)out)[2] = 0x1234; return true;
}
static bool f_tryGet(void* ref, Il2CppObject** out, const MethodInfo*) {
    std::string s = Str(FLD(ref, 0, Il2CppString*));
    if (Il2CppObject* m = MenusAsset(s)) { *out = m; return true; }
    for (int i = 0; i < 3; i++) if (s == kSceneIds[i]) { *out = (Il2CppObject*)g_sceneDefs[i]; return true; }
    for (int i = 0; i < 3; i++) if (s == kWeenieRefs[i]) { *out = (Il2CppObject*)g_wDefs[i]; return true; }
    return false;
}
static void GameTick() {
    double now = NowSec();
    if (g_fadeEnd && now > g_fadeEnd) { g_fadeEnd = 0; if (!g_loadingDef) DieHere(); }  // Player/DeathCoroutine: a scene being loaded by then: nothing more
    if (g_loadingDef && now >= g_loadEnd) {
        g_currentDef = g_loadingDef; g_loadingDef = nullptr; FLD(g_me, 0x20, bool) = false;
        if (g_fac) g_fac->cached = nullptr;
        if (g_board) g_board->cached = nullptr;
        if (g_grinder) g_grinder->cached = nullptr;
        if (g_decoy) g_decoy->cached = nullptr;
        if (g_hubMgr) g_hubMgr->cached = nullptr;
        g_fac = g_board = g_grinder = g_decoy = g_hubMgr = nullptr; g_mgr->cached = nullptr; for (auto& e : g_fe) e.sosig->cached = e.body->cached = nullptr;
        g_fe.clear(); SetList();
        for (auto& f : g_fw) f.w->cached = nullptr;
        g_fw.clear(); g_wDying.clear(); g_wStartLater.clear();
        char what[80] = "hub";
        if (g_currentDef == g_sceneDefs[0]) { g_scene = 1; g_grinder = New("grinder"); SetRef((char*)g_grinder + OFF_GR_SCENE, kSceneIds[1]); FLD(g_grinder, OFF_GR_STATE, bool) = FLD(g_grinder, OFF_GR_HEALTH, bool) = false;
            // a second one to the same scene that keeps nothing (a challenge's), first in the game's list
            g_decoy = New("grinder"); SetRef((char*)g_decoy + OFF_GR_SCENE, kSceneIds[1]); g_hubMgr = New("hub");
            // 69: the game fills in the grinder only for whoever starts the run
            if (!g_host) { SetRef((char*)g_grinder + OFF_GR_SCENE, kSceneIds[0]); FLD(g_grinder, OFF_GR_STATE, bool) = FLD(g_grinder, OFF_GR_HEALTH, bool) = false; } }
        if (g_currentDef == g_sceneDefs[2]) { g_scene = 9; g_board = New("board"); SetRef((char*)g_board + OFF_BOARD_FAC, kSceneIds[1]); SetRef((char*)g_board + OFF_BOARD_HUB, kSceneIds[0]); strcpy(what, "board"); }
        if (g_currentDef == g_sceneDefs[1]) {
            g_scene = 7; g_fac = New("facility"); g_facSince = now; SetRef((char*)g_fac + OFF_FAC_HUB, kSceneIds[0]);
            int seed = FLD(CurLevel(), 0x30, int); snprintf(what, sizeof(what), "level %d", seed);
            // a locked door, a pane of glass, the alarm, a machine for enemies
            g_door = New("door"); g_door->pos = {3, 0, 3}; g_room = New("room"); g_room->pos = {4, 0, 4}; FLD(g_door, OFF_DOOR_COIN, FObj*) = New("coin"); g_prop = New("glass"); g_prop->pos = {3, 1, 3};
            g_las[0] = g_host ? NewLaser({2, 2, 2}, 0.8f, 0.9f) : NewLaser({2, 2, 2}, 0.1f, 0.3f);
            g_las[1] = g_host ? NewLaser({2, 2, 9}, 0.9f, 0.9f) : NewLaser({2, 2, 9}, 0.2f, 0.3f);
            g_extr = New("extruder"); FLD(g_extr, OFF_EXTR_CAN, bool) = true; g_sec = New("security"); FLD(g_sec, OFF_SEC_DISP, bool) = true;
            g_mgr = New("mgr"); FLD(g_mgr, OFF_MGR_LIST, FObj*) = g_flist;
            // the same 5 enemies in both games: another order, up to half a meter apart
            const char* profs[5] = {"SProfile_Grunt", "SProfile_Grunt", "SProfile_Sniper", "SProfile_Grunt", "SProfile_Heavy"};
            Vec3 pos[5] = {{0, 0, 0}, {5, 0, 0}, {10, 0, 3}, {0, 0, 8}, {-6, 0, 2}}; int jorder[5] = {3, 0, 4, 2, 1};
            for (int i = 0; i < 5; i++) { int k = g_host ? i : jorder[i]; Vec3 p = pos[k]; if (!g_host) p.x += 0.3f, p.z -= 0.2f; AddEnemy(Prof(profs[k]), p, 1); }
            // three Weenies, two of one kind: another order, a little apart
            int wk[3] = {0, 0, 1}; Vec3 wp[3] = {{20, 2, 0}, {24, 2, 0}, {22, 3, 6}}; int wo[3] = {2, 1, 0};
            for (int i = 0; i < 3; i++) { int k = g_host ? i : wo[i]; Vec3 p = wp[k]; if (!g_host) p.x -= 0.4f, p.y += 0.2f; NewWeenie(wk[k], p); }
        }
        g_visited.push_back(what);
    }
    if (g_fac && FLD(g_fac, OFF_FAC_STATE, int) == 0 && now - g_facSince > 0.3) FLD(g_fac, OFF_FAC_STATE, int) = 1;
}

static char kAudioT[8]; static FObj* g_audioObj;  // the game's one Audio
static void* f_findByType(Il2CppObject* type, int inactive, int, const MethodInfo*) {
    if (void* r = MenusFind(type, inactive != 0)) return r;
    if (g_fac && type == (Il2CppObject*)kDoor) return MkArray({g_door});
    if (g_fac && type == (Il2CppObject*)kRoomT) return MkArray({g_room});
    if (g_fac && type == (Il2CppObject*)kProp) return MkArray({g_prop});
    if (g_fac && type == (Il2CppObject*)kLas) return MkArray({g_las[0], g_las[1]});
    if (g_fac && type == (Il2CppObject*)kExtr) return MkArray({g_extr});
    if (type == (Il2CppObject*)kAudioT) return MkArray({g_audioObj});
    if (type == (Il2CppObject*)kBoard && g_board) return MkArray({g_board});
    if (type == (Il2CppObject*)kGrinder && g_grinder) return g_noDecoy ? MkArray({g_grinder}) : MkArray({g_decoy, g_grinder});
    if (type == (Il2CppObject*)kHubCls && g_hubMgr) return MkArray({g_hubMgr});
    return MkArray({});
}
static void* f_findAll(Il2CppObject* type, const MethodInfo*) { std::vector<void*> v; if (type == (Il2CppObject*)kProfT) for (auto* p : g_profs) v.push_back(p); return MkArray(v); }
static std::vector<Il2CppObject*> g_pins(1);
static GcHandle f_gc(Il2CppObject* o, bool) { g_pins.push_back(o); return (GcHandle)(g_pins.size() - 1); }
static void f_gcfree(GcHandle h) { g_pins[(size_t)h] = nullptr; }

struct FField { const char* name; size_t off; const char* tname; int ttype; int flags; };
static FField kCfgFields[] = {
    {"mode", 0x10, "Footlong.Content.ExternalReference", 0x11, 0}, {"randomizeSeed", 0x30, "System.Boolean", 0x02, 0},
    {"seed", 0x34, "System.Int32", 0x08, 0}, {"isMultiLevelRun", 0x38, "System.Boolean", 0x02, 0},
    {"campaign", 0x40, "Footlong.Content.ExternalReference", 0x11, 0}, {"vendoAtStart", 0xd0, "System.Boolean", 0x02, 0},
    {"loadout", 0x88, "Footlong.Content.ExternalReference", 0x11, 0},  // 94: each their own class
    {"Instance", 0, "Config", 0x12, 0x10},  // static: skipped
};
static FField kFacInst{"_instance"}, kMgrInst{"_instance"}, kSecInst{"_instance"}, kFLoading{"_loadingScene"}, kFCurrent{"_currentScene"}, kFStopped{"Paused"}, kFBoardTask{"_sceneLoadTask"};
static const size_t OFF_BOARD_TASK = 0xf8;
struct FakeMI { void* fn; };
#define MI(fn) (const MethodInfo*)new FakeMI{(void*)(fn)}

// ==== melee sounds on enemies: what's played, by whom, on which part ====
static char kParamsT[8], kTupleT[8];
enum { SP_T = 0x20, SP_POS = 0x28, SP_SKIP = 0x34, SP_DELAY = 0x38, SP_NOREV = 0x3c, SP_GROUP = 0x40, SP_INT = 0x44, SP_EX = 0x48, OFF_PS_STATE = 0x20,
       OFF_SND_LARGE = 0xa0, OFF_SND_MED = 0xb0, OFF_SND_SEVER = 0xc0 };
enum : uint64_t { G_LARGE = 0xA1, G_MED = 0xA2, G_SEVER = 0xA3, G_STAB = 0xA4, G_SLASH = 0xA5 };
struct Heard { uint64_t g0; void* t; };
static std::vector<Heard> g_heard; static bool g_soundTest = false;
static std::vector<void*> g_inSounds; static int g_faded = 0;
static float OutInOf(void* p) { void* ex = FLD(p, SP_EX, void*); return ex ? *(float*)((char*)ex + 0x28) : -1; }
static FObj* NewPlaying() { FObj* p = New("playing"); FLD(p, OFF_PS_STATE, int) = 1; return p; }
static void PlayOn(FObj* link, uint64_t g0, float outIn = -1) {  // the game: SosigLink.StartCut, BluntHit...
    FObj* p = New("params"); FLD(p, SP_T, FObj*) = link;
    if (outIn >= 0) { char* a = (char*)calloc(1, 0x30); *(uint64_t*)(a + 0x18) = 1; *(void**)(a + 0x20) = MkStr("OutIn"); *(float*)(a + 0x28) = outIn; FLD(p, SP_EX, char*) = a; }
    hk_PlaySound((Il2CppObject*)g_audioObj, g0, ~g0, (Il2CppObject*)p, nullptr);
}

static int g_inRooms = 1, g_roomLooks = 0;
static bool g_stabFits = true;  // 59: MeleeBlade.StartCut finds the part along the blade
static int g_stabTries = 0, g_bledAt = 0; static FObj* g_stabType = nullptr;
static void SetCuts(void* blade, std::vector<void*> v) { FObj* l = New("cuts"); FLD(l, 0x10, void*) = MkArray(v); FLD(l, 0x18, int) = (int)v.size(); FLD(blade, 0x30, FObj*) = l; }
static int CutsIn(void* blade) { FObj* l = FLD(blade, 0x30, FObj*); return l ? FLD(l, 0x18, int) : 0; }
static bool SosigInvoke(const MethodInfo* m, void* self, void** a);  // sosigs.inc
static Il2CppObject* g_sosigRet = nullptr;  // what it returns
static Vec3 g_skinAt;  // 132: SosigSkeleton.ClosestPointOnSosigSurface
static void f_skinPoint() {}
static Il2CppObject* f_invoke(const MethodInfo* m, void* self, void** a, Il2CppObject** exc) {
    *exc = nullptr;
    if (m == WD.mSkin && WD.mSkin) { FObj* o = New("vector"); memcpy((char*)o + 0x10, &g_skinAt, 12); return (Il2CppObject*)o; }
    { bool h = false; Il2CppObject* r = MenusInvoke(m, self, a, &h); if (h) return r; }
    if (m == BL.mStart && BL.mStart) {  // StartCut: a Cut with its type and body, if the blade goes through that part
        g_stabTries++;
        if (!g_stabFits) return nullptr;
        FObj* c = New("cut"); FLD(c, 0x18, int) = *(int*)a[2]; FLD(c, 0x20, void*) = a[1]; g_stabType = c; SetCuts(self, {c}); return nullptr;
    }
    if (m == BL.mEnd && BL.mEnd) {  // EndCut: the wound bleeds
        if (FObj* l = FLD(a[0], 0x20, FObj*)) if (FObj* b = FLD(l, OFF_LINK_BODY, FObj*)) FLD(b, 0x110, float) += 5;
        SetCuts(self, {}); return nullptr; }
    if (m == S.mPartHurt && S.mPartHurt) {  // DamageIntegrity: at 0 the body lets it burst, and dies
        FObj* l = (FObj*)self; float& v = FLD(l, OFF_LINK_INTEG, float); v -= *(float*)a[0]; if (v <= 0) l->exploded++, FLD(l, OFF_LINK_BODY, FObj*)->dead = true; return nullptr; }
    if (m == S.mPartCut && S.mPartCut) {
        FObj* l = (FObj*)self; float& v = FLD(l, OFF_LINK_CUT, float); v += *(float*)a[0]; if (v >= 1) l->severed++, FLD(l, OFF_LINK_BODY, FObj*)->dead = true; return nullptr; }
    if (m == WD.mBleedAt && WD.mBleedAt) { g_bledAt++; if (WD.offSinceBleed) FLD((FObj*)self, WD.offSinceBleed, float) = 0; return nullptr; }
    if (m == BL.mIgnore && BL.mIgnore) g_ignored[{a[0], a[1]}] = *(bool*)a[2];
    else if (m == FX.mPlay && FX.mPlay) { FObj* p = NewPlaying(); g_heard.push_back({*(uint64_t*)a[0], FLD(a[1], SP_T, void*)}); if (OutInOf(a[1]) == 1) g_inSounds.push_back(p); return (Il2CppObject*)p; }
    else if (m == FX.mParamsCtor && FX.mParamsCtor) return nullptr;
    else if (m == FX.mPsSetParam && FX.mPsSetParam) g_faded += Str((Il2CppString*)a[0]) == "Stop_Allow_Fadeout" && *(float*)a[1] == 1 && !g_inSounds.empty() && g_inSounds.back() == self;
    else if (m == R.mStartRun) StartRun(a[0]);
    else if (m == R.mSetRun) g_run = (FObj*)a[0], g_runsSet++;
    else if (m == R.mToLevel) Leave(false, (FObj*)a[0]);
    else if (m == R.mToHub) Leave(true, nullptr);
    else if (m == R.mContinue) ButtonContinue();
    else if (m == R.mExitToHub) Load(g_sceneDefs[0], 2, true);
    else if (m == R.mTransition) { Load((FObj*)a[0], *(int*)a[1], *(bool*)a[2]); static FObj* task = New("awaitable"); return (Il2CppObject*)task; }
    else if (m == R.mSetHealth) { if (*(float*)a[0] <= 0) Die(); }
    else if (m == SI.mRooms) { FLD(FLD(self, 0x38, FObj*), 0x18, int) = g_inRooms; g_roomLooks++; }
    else if (m == SI.mEnable) FLD(self, 0x60, bool) = *(bool*)a[0];
    else if (m == SI.mRestore) FLD(self, 0x20, uint16_t) = 0;
    else if (m == W.mSetOpen) FLD(self, OFF_DOOR_OPEN, bool) = *(bool*)a[0];
    else if (m == W.mCoinUnlock) FLD(self, OFF_COIN_UNL, bool) = true;
    else if (m == W.mBreak) { FLD(self, OFF_PROP_BROKEN, bool) = true; g_breaks++; }
    else if (m == W.mAlert) { g_alerts++; FLD(self, OFF_SEC_ACTIVE, bool) = true; FLD(self, OFF_SEC_START, float) = (float)NowSec(); memcpy((char*)self + OFF_SEC_WHERE, a[0], 16); }
    else if (m == W.mCancel) FLD(self, OFF_SEC_ACTIVE, bool) = false;
    else if (m == S.mHeard) { FObj* o = (FObj*)self; FLD(o, OFF_MEM_HEARD, Vec3) = *(Vec3*)a[1]; FLD(o, OFF_MEM_HEARD + 12, int)++; }
    else if (m == S.mActionInvoke) FLD(self, 0x20, int)++;
    else if (SosigInvoke(m, self, a)) return g_sosigRet;
    else if (m == S.mHitVfx) { FObj* o = (FObj*)self; FLD(o, OFF_LINK_VFX, Vec3) = *(Vec3*)a[0]; FLD(o, OFF_LINK_VFX + 12, int)++; }
    else if (m == S.mDestroySosig) { for (size_t i = 0; i < g_fe.size(); i++) if (g_fe[i].sosig == (FObj*)a[0]) { g_fe[i].sosig->cached = nullptr; g_fe.erase(g_fe.begin() + i); SetList(); break; } }
    else if (W.mPress && m == W.mPress) {  // SosigExtruder.StartExtrudingSosig
        const char* o = (const char*)a[0]; FObj* so = AddEnemy(*(FObj**)o, FLD(self, 0x50, FObj*)->pos, *(int*)(o + 8)).sosig; NoteSpawn((Il2CppObject*)so, o[0x18] ? *(int32_t*)(o + 0x1c) : 0, o[0xc], 0);
        FLD(self, 0xa0, bool) = true; FLD(self, 0xa8, FObj*) = so; FLD(self, 0xb0, float) = 0; g_pressed++; }
    else if (m == S.mSpawnSosig) { Il2CppObject* so = (Il2CppObject*)AddEnemy((FObj*)a[0], *(Vec3*)a[1], *(int*)a[3]).sosig; NoteSpawn(so, *(int32_t*)a[5], *(bool*)a[4], 0); return so; }
    else if (m == SU.mSetMustard) FLD(self, OFF_BODY_MUSTARD, float) = *(float*)a[0];
    else if (m == SU.mRemoveAll) FLD(self, 0x138, FObj*) = nullptr;
    else if (m == H.mBehaviourEnabled) FLD(self, 0x140, bool) = *(bool*)a[0];
    else if (m == WN.mSecLock) SecLock((FObj*)self, (FObj*)a[0]);
    else if (m == WN.mSecUnlock) SecUnlock((FObj*)self);
    else if (m == WN.mSecBeams) g_secBeams++;
    else if (m == WN.mDamage) { float amt; uint64_t by; memcpy(&amt, a[0], 4); memcpy(&by, (char*)a[0] + 4, 8); WDamage((FObj*)self, amt, by); }
    else if (m == WN.mDestruct) WDestruct((FObj*)self);
    else if (m == WN.mFlightGone) WPartGone((FObj*)self, 1);
    else if (m == WN.mVisionGone) WPartGone((FObj*)self, 2);
    else if (m == WN.mUnregister) FLD(a[0], OFF_W_REG, bool) = false;
    else if (m == WN.mRegister) FLD(a[0], OFF_W_REG, bool) = true;
    else if (m == WN.mExTrigger) WTrigger((FObj*)self);
    else if (m == WN.mExDetonate) WDetonate((FObj*)self);
    else if (m == WN.mSpawn) { for (int i = 0; i < 3; i++) if (a[0] == g_wDefs[i]) return (Il2CppObject*)NewWeenie(i, *(Vec3*)a[1]); fprintf(stderr, "FAIL: unknown Weenie def\n"); }
    else fprintf(stderr, "FAIL: unknown method invoked\n");
    return nullptr;
}

static int g_failures = 0;
static void Check(bool ok, const char* what) { printf("  %-74s %s\n", what, ok ? "OK" : "FAIL"); if (!ok) g_failures++; }
#include "sosigs.inc"
static std::string g_ownClassId;  // 94: the class of a run you start yourself
static void* OwnConfigOf();
static void* OwnConfig() {
    bool keeps = g_host || !getenv("BOTH_DELAY") || atof(getenv("BOTH_DELAY")) < 2;
    if (g_grinder) SetRef((char*)g_grinder + OFF_GR_SCENE, kSceneIds[1]), FLD(g_grinder, OFF_GR_STATE, bool) = FLD(g_grinder, OFF_GR_HEALTH, bool) = keeps;
    return OwnConfigOf();
}
static void* OwnConfigOf() {
    char* c = (char*)calloc(1, 0x100); FLD(c, 0x30, bool) = true; FLD(c, 0x38, bool) = true;  // random seed, several levels; vendoAtStart off (default on)
    SetRef(c + 0x10, "footlong.base:Modes/Campaign/FacilityMode_Standard.asset"); SetRef(c + 0x40, "footlong.base:Campaigns/Campaign_Main_v2.asset");
    if (!g_ownClassId.empty()) SetRef(c + 0x88, g_ownClassId.c_str());
    return c;
}

#include "menus_fake.inc"
#include "choice.inc"  // L1: back in, or in, by choice
#include "crowdrun.inc"

int main(int argc, char** argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    const char* mode = argv[1]; int port = atoi(argv[2]); double secs = atof(argv[3]); srand(atoi(argv[4]));
    const std::string part = argc > 5 ? argv[5] : "";  // "late": joins while the host is in a level; "seed": only sync_seed
    bool host = g_host = !strcmp(mode, "host"), first = !host && part.empty();
    char cfg[200]; snprintf(cfg, sizeof(cfg), "test_friend=%s \ntest_port=%d\nfollow_levels=%d\n", mode, port, part != "seed"); ParseConfig(cfg, "test");
    il2cpp_array_length = f_arrlen; il2cpp_gchandle_new = f_gc; il2cpp_gchandle_free = f_gcfree; il2cpp_gchandle_get_target = [](GcHandle h) { return g_pins[(size_t)h]; }; il2cpp_runtime_invoke = f_invoke;
    il2cpp_object_get_class = [](Il2CppObject* o) { return (Il2CppClass*)*(void**)o; };
    il2cpp_class_get_name = [](Il2CppClass* k) { return k == (Il2CppClass*)kLinkArr ? "SosigLink[]" : "Obj"; };
    il2cpp_class_get_parent = [](Il2CppClass* k) { return k == (Il2CppClass*)kFac ? (Il2CppClass*)kFacP : k == (Il2CppClass*)kMgr ? (Il2CppClass*)kMgrP : k == (Il2CppClass*)kSec ? (Il2CppClass*)kSecP : (Il2CppClass*)nullptr; };
    il2cpp_class_get_field_from_name = [](Il2CppClass* k, const char*) { return k == (Il2CppClass*)kFacP ? (FieldInfo*)&kFacInst : k == (Il2CppClass*)kMgrP ? (FieldInfo*)&kMgrInst : k == (Il2CppClass*)kSecP ? (FieldInfo*)&kSecInst : (FieldInfo*)nullptr; };
    il2cpp_field_static_get_value = [](FieldInfo* f, void* out) {
        if (f == &kFStopped) { *(bool*)out = g_frozen; return; }
        *(FObj**)out = f == &kFacInst ? g_fac : f == &kMgrInst ? g_mgr : f == &kSecInst ? (g_fac ? g_sec : nullptr) : f == &kFLoading ? g_loadingDef : f == &kFCurrent ? g_currentDef : nullptr; };
    il2cpp_class_get_type = [](Il2CppClass* k) { return (const Il2CppType*)k; };
    il2cpp_type_get_object = [](const Il2CppType* t) { return (Il2CppObject*)t; };
    il2cpp_class_get_fields = [](Il2CppClass*, void** it) -> FieldInfo* {
        size_t i = (size_t)*it; if (i >= sizeof(kCfgFields) / sizeof(kCfgFields[0])) return nullptr;
        *it = (void*)(i + 1); return (FieldInfo*)&kCfgFields[i]; };
    il2cpp_field_get_name = [](FieldInfo* f) { return ((FField*)f)->name; };
    il2cpp_field_get_flags = [](FieldInfo* f) { return ((FField*)f)->flags; };
    il2cpp_field_get_offset = [](FieldInfo* f) { return ((FField*)f)->off; };
    il2cpp_field_get_type = [](FieldInfo* f) { return (const Il2CppType*)f; };
    il2cpp_type_get_name = [](const Il2CppType* t) { return (char*)((FField*)t)->tname; };
    il2cpp_type_get_type = [](const Il2CppType* t) { return ((FField*)t)->ttype; };
    il2cpp_field_set_value = [](Il2CppObject* o, FieldInfo* f, void* v) { if (f == (FieldInfo*)&kFBoardTask) { FLD(o, OFF_BOARD_TASK, void*) = v; return; } FField* ff = (FField*)f; memcpy((char*)o + ff->off, v, strstr(ff->tname, "ExternalReference") ? 32 : ff->ttype == 0x02 ? 1 : 4); };
    il2cpp_object_new = [](const Il2CppClass*) { return (Il2CppObject*)calloc(1, 0x100); };
    il2cpp_string_new = [](const char* s) { return MkStr(s); };
    U.cachedPtrOffset = offsetof(FObj, cached); U.mGetPosition = MI(f_getPos); H.mCompTransform = MI(f_compT);
    H.mGetName = MI(f_name); H.mFindByType = MI(f_findByType); H.mFindAll = MI(f_findAll);
    S.ok = true; S.enemyOk = true; S.aiOk = false; S.AIManager = (Il2CppClass*)kMgr;
    S.offMgrSosigs = OFF_MGR_LIST; S.offSosigBody = OFF_SOSIG_BODY; S.offSosigProfile = OFF_SOSIG_PROF; S.offSosigTeam = OFF_SOSIG_TEAM;
    S.offBodySosig = OFF_BODY_SOSIG; S.offBodyLinks = OFF_BODY_LINKS; S.offLinkBody = OFF_LINK_BODY; S.offLinkIndex = OFF_LINK_INDEX;
    S.offMustard = OFF_BODY_MUSTARD; S.offLastHit = OFF_BODY_LASTHIT; S.offBleedRate = 0x110; S.profileType = (Il2CppObject*)kProfT;
    S.offLinkLook = 0x190; S.mActionInvoke = MI(15);  // 75: the body's OnLinkConnectionsChanged, a fake skinner counting redraws
    S.mDeplete = MI(f_deplete); S.mDie = MI(f_die); S.mExplode = MI(f_explode); S.mSever = MI(f_sever); S.mSpawnSosig = MI(64);
    // Weenies (weenies.inc), offsets as ResolveWeenies would find them
    WN.tried = WN.ok = true; WN.W = (Il2CppClass*)kWeenie; WN.Ex = (Il2CppClass*)kExpl; WN.type = (Il2CppObject*)kWeenieT;
    WN.offRb = OFF_W_RB; WN.offComps = OFF_W_COMPS; WN.offMods = OFF_W_MODS; WN.offHealth = OFF_W_HEALTH; WN.offTaken = OFF_W_TAKEN;
    WN.offVision = OFF_W_VISION; WN.offFlight = OFF_W_FLIGHT; WN.offDead = OFF_W_DEAD; WN.offLastHit = OFF_W_HIT; WN.offItemDef = OFF_W_REF;
    WN.offCompBehav = OFF_C_BEHAV; WN.offCompThresh = OFF_C_THRESH; WN.offModWeenie = OFF_M_WEENIE; WN.offExTriggered = OFF_X_TRIG; WN.offExExploded = OFF_X_BOOM;
    WN.mStart = MI(+[](Il2CppObject* w, const MethodInfo*) { FLD(w, OFF_W_REG, bool) = true; });  // Weenie.Start: UpdateManager.Register
    WN.mExUpdate = MI(f_exUpdate);
    WN.mDamage = MI(40); WN.mDestruct = MI(41); WN.mFlightGone = MI(42); WN.mVisionGone = MI(43); WN.mUnregister = MI(44); WN.mRegister = MI(45);
    WN.mExTrigger = MI(46); WN.mExDetonate = MI(47); WN.mSpawn = MI(48);
    SwapMethodPtr(WN.mStart, (void*)hk_WeenieStart, (void**)&orig_WeenieStart);
    SwapMethodPtr(WN.mExUpdate, (void*)hk_ExUpdate, (void**)&orig_ExUpdate);
    WN.Sec = (Il2CppClass*)kWSec; WN.roomType = (Il2CppObject*)kRoomT; WN.offSecRoom = OFF_S_ROOM; WN.offSecDoors = OFF_S_DOORS;
    WN.mSecLock = MI(49); WN.mSecUnlock = MI(50); WN.mSecBeams = MI(51); WN.mSecUpdate = MI(+[](Il2CppObject*, const MethodInfo*) {});
    SwapMethodPtr(WN.mSecUpdate, (void*)hk_SecUpdate, (void**)&orig_SecUpdate);
    WN.secOk = orig_SecUpdate && !getenv("SECLOCK_OFF");
    H.mRbKinematic = MI(+[](Il2CppObject* rb, bool on, const MethodInfo*) { FLD(rb, OFF_W_KIN, bool) = on; });
    H.mCompGameObject = MI(f_compT);
    if (!U.mGoGetTransform) U.mGoGetTransform = MI(f_compT);  // 59: a knife copy's pose, CopyPose
    U.mGetComponent = MI(+[](Il2CppObject* go, Il2CppObject* type, const MethodInfo*) -> Il2CppObject* { return type == (Il2CppObject*)kWeenieT && *(void**)go == kWeenie ? go : nullptr; });
    U.mSetPosRot = MI(+[](Il2CppObject* t, Vec3 p, Quat q, const MethodInfo*) { ((FObj*)t)->pos = p; FLD(t, 0x30, float) = 2 * atan2f(q.y, q.w) * 57.29578f; });
    for (int i = 0; i < 3; i++) g_wDefs[i] = New(kWeenieRefs[i]);
    S.offIntegrity = OFF_LINK_INTEG; S.offStartInteg = OFF_LINK_START; S.offSevered = OFF_LINK_CUT; S.mPartHurt = MI(70); S.mPartCut = MI(71); S.partOk = true;
    S.mIsExploded = MI(f_isExploded); S.mIsSevered = MI(f_isSevered); S.mBodyDead = MI(f_dead); S.mCoreLink = MI(f_core); S.mTeleport = MI(f_teleport);
    S.offLocomotor = OFF_SOSIG_LOCO; S.offNav = OFF_LOCO_NAV; S.offOnLink = OFF_LOCO_LINK; S.offBrain = OFF_SOSIG_BRAIN; S.offThreat = OFF_BRAIN_THREAT; S.offMemory = OFF_BRAIN_MEM;
    S.offBodyState = OFF_BODY_STATE; S.offHitPos = OFF_HITPOS; S.offHitNormal = OFF_HITNRM; S.moveOk = true;
    S.mVelocity = MI(f_velocity); S.mWarp = MI(f_warp); S.mOnMesh = S.mEnabled = MI(f_yes); S.mFace = MI(f_face); S.mBallistic = MI(f_ballistic); S.mHeard = MI(11); S.mHitVfx = MI(12); S.mDestroySosig = MI(13);
    U.mGetRotation = MI(f_getRot);
    S.offLinkVrb = 0x58; NA.mVrbGetRb = MI(+[](Il2CppObject* o, const MethodInfo*) { return o; });  // a link is its own rigidbody
    H.mRbLinVel = MI(f_linVel);
    H.mRbGetLin = MI(+[](Il2CppObject* o, const MethodInfo*) { return FLD(o, 0x70, Vec3); });
    H.mRbAngVel = MI(+[](Il2CppObject*, Vec3, const MethodInfo*) {});
    GR.tried = GR.ok = true; GR.offInter = 0x80; GR.mRoot = MI(+[](Il2CppObject* o, const MethodInfo*) { return o; });  // a hand holds a link's interactable: held at 0x20
    GR.mHeld = MI(+[](Il2CppObject* o, const MethodInfo*) { return FLD(o, 0x20, bool); });
    W.tried = W.doorOk = W.propOk = W.alarmOk = W.extrudeOk = true; W.Security = (Il2CppClass*)kSec;
    W.doorType = (Il2CppObject*)kDoor; W.propType = (Il2CppObject*)kProp; W.extruderType = (Il2CppObject*)kExtr;
    WD.tried = true; WD.ok = !getenv("WOUNDS_OFF"); WD.type = (Il2CppObject*)&kRendType; WD.mAdd = MI(f_addDmg); WD.mLine = MI(f_addLine); WD.mInv = MI(f_inv); WD.mFwd = MI(f_fwd);
    if (!H.mGetComponentsInternal) H.mGetComponentsInternal = MI(f_compsDeepS);
    if (!TEST_SWITCH("CLIMB_OFF")) IT.mIsChildOf = MI(f_isChildOf);
    ST.tried = true; ST.ok = !getenv("STATES_OFF"); ST.offTrauma = 0x170; ST.offTraumaAt = 0x174; ST.offStagger = 0x178; ST.offStaggerAt = 0x17c; ST.offStun = ST.offStunEnd = 0x180;
    SU.tried = true;  // 88: its own test sets it up
    S.offRecoverTick = 0x188; S.offRecovering = 0x18c; S.offSeverSound = OFF_SND_SEVER;
    ST.offConcThr = 0x184; ST.mLevelTime = MI(+[](const MethodInfo*) { return (float)NowSec() - 50; });  // 73: the level loaded 50 s after the game started
    S.mGetVel = MI(+[](Il2CppObject* nav, const MethodInfo*) { return FLD(nav, OFF_NAV_REAL, Vec3); });
    SosigFake();
    ST.mTime = MI(+[](const MethodInfo*) { return (float)NowSec(); }); ST.mStunSet = MI(+[](void* t, float s, const MethodInfo*) { *(float*)t = (float)NowSec() + s; });
    BL.ok = !strcmp(mode, "host"); BL.type = (Il2CppObject*)&kBladeType; BL.colType = (Il2CppObject*)&kColType; BL.offCutting = 0x30; BL.offBody = 0x20; BL.offColliders = 0x20; BL.mIgnore = MI(60);
    BL.takeOk = BL.ok; BL.offCutType = 0x18; BL.offLinkCol = 0x90; BL.offLinkSurf = 0x98; BL.mStart = MI(61); BL.mEnd = MI(62); WD.mBleedAt = MI(63); WD.offSinceBleed = 0x160;  // a link's collider and surface
    BL.mDef = MI(+[](Il2CppObject* o, const MethodInfo*) { return o; });
    WKF.tried = LI.tried = SX.tried = PR.tried = DW.tried = true; VD.tried = TB.tried = WE.tried = LV.tried = TP.tried = AT.tried = AB.tried = BL.tried = SQ.tried = true; g_cfg.bodyCollide = false;  // vending machines: net_test; the body and walls: hotdog_test
    W.laserOk = true; W.laserType = (Il2CppObject*)kLas; W.offLasPos = 0x50; W.offLasDir = 0x58; W.offLasTurn = 0x60; W.offLasLen = 0x28;
    W.mLevelTime = MI(+[](const MethodInfo*) { return (float)NowSec(); });
    W.offShould = OFF_DOOR_OPEN; W.offCoin = OFF_DOOR_COIN; W.offUnlocked = OFF_COIN_UNL; W.offBroken = OFF_PROP_BROKEN; W.offActive = OFF_SEC_ACTIVE; W.offStart = OFF_SEC_START; W.offWhere = OFF_SEC_WHERE; W.offDispatch = OFF_SEC_DISP; W.offCanSpawn = OFF_EXTR_CAN;
    W.mSetOpen = MI(31); W.mCoinUnlock = MI(32); W.mBreak = MI(33); W.mAlert = MI(34); W.mCancel = MI(35);
    IT.tried = true;  // held items: covered by items_test
    R.tried = R.ok = R.startOk = R.moveOk = true;
    R.Facility = (Il2CppClass*)kFac; R.Config = (Il2CppClass*)kCfg; R.Scoreboard = (Il2CppClass*)kBoard; R.Grinder = (Il2CppClass*)kGrinder;
    if (!getenv("OVER_OFF")) R.fBoardTask = (FieldInfo*)&kFBoardTask;
    R.mGetRun = MI(f_getRun); R.mLoading = MI(f_isLoading); R.fLoading = &kFLoading; R.fCurrent = &kFCurrent;
    R.mStartRun = MI(2); R.mToLevel = MI(3); R.mToHub = MI(4); R.mTransition = MI(5); R.mContinue = MI(6); R.mExitToHub = MI(7);
    R.mConfigCtor = MI(+[](Il2CppObject* o, const MethodInfo*) { FLD(o, 0xd0, bool) = true; });
    R.mRefCreate = MI(f_tryCreate); R.mRefGet = MI(f_tryGet);
    R.offFacState = OFF_FAC_STATE; R.offFacHub = OFF_FAC_HUB; R.offConfig = 0x10; R.offSeed = 0x18; R.offSingle = 0x20; R.offBaked = 0x28; R.offStage = 0x30;
    R.offMulti = 0x38; R.offRandomSeed = 0x30; R.offCfgSeed = 0x34; R.offLevelSeed = 0x30; R.offResults = 0x60; R.offEndType = 0x10; R.offToHub = 0x11c;
    R.offNext = 0x120; R.offBiomeLevels = 0x30; R.offBoardFacility = OFF_BOARD_FAC; R.offBoardHub = OFF_BOARD_HUB; R.offAssetRef = OFF_REF;
    SI.tried = SI.ok = true; SI.offSosig = 0xe8; SI.offVisible = 0x20; SI.offDynamic = 0x30; SI.offSuper = 0x33; SI.offRooms = 0x38;
    SI.offLastVisible = 0x34; SI.mTime = MI(+[](const MethodInfo*) { return (float)NowSec(); });
    SI.offRenderers = 0x40; SI.mGetOff = MI(+[](Il2CppObject* r, const MethodInfo*) { return FLD(r, 0x20, bool); }); SI.mSetOff = MI(+[](Il2CppObject* r, bool off, const MethodInfo*) { FLD(r, 0x20, bool) = off; });
    SI.mRooms = MI(1); SI.mRestore = MI(2); SI.mEnable = MI(3); SI.mIsEnabled = MI(+[](Il2CppObject* o, const MethodInfo*) { return FLD(o, 0x60, bool); });
    PZ.tried = true; PZ.mIsPaused = MI(+[](const MethodInfo*) { return g_menu; }); PZ.fStopped = (FieldInfo*)&kFStopped;
    il2cpp_field_static_set_value = [](FieldInfo* f, void* v) { if (f == &kFStopped) g_frozen = *(bool*)v; };
    R.offDead = 0x20; R.mSetHealth = MI(8);
    R.mSetRun = MI(9); DA.tried = true; orig_AwardXp = [](int xp, const MethodInfo*) { g_xpGot += xp; };  // L1; dropping and the gear: units
    R.offGrScene = OFF_GR_SCENE; R.offGrState = OFF_GR_STATE; R.offGrHealth = OFF_GR_HEALTH; R.Hub = (Il2CppClass*)kHubCls;

    if (part == "menus") MenusSetup(), RangesSetup(), secs += 28;  // the ranges' panels, after the Hub's menus
    if (part == "mid" && !host) MenusSetup();
    for (int i = 0; i < 3; i++) { g_sceneDefs[i] = New("scene"); SetRef((char*)g_sceneDefs[i] + OFF_REF, kSceneIds[i]); }
    g_rangeBase = host ? 5000 : first ? 7000 : part == "late" ? 8000 : 9000;
    g_ent = g_myEntity = host ? 0x0000000100000005ull : 0x0000000100000009ull;
    if (part.compare(0, 5, "crowd") == 0 && !host) g_ent = g_myEntity = 0x0000000100000005ull + 4 * CrId();
    const uint64_t kEnemyEntity = 0x0000000300000044ull;
    g_flist = New("list"); g_mgr = New("mgr"); SetList(); Prof("SProfile_Boss"); Prof("SProfile_Scout");
    g_me = New("player"); g_loadingDef = g_sceneDefs[0]; GameTick();  // starts in the Hub
    auto enemyAt = [&](float x, float z) -> Enemy* { for (auto& e : g_fe) { float dx = e.sosig->pos.x - x, dz = e.sosig->pos.z - z; if (dx * dx + dz * dz < 1) return &e; } return nullptr; };

    StartSession();
    Check(g_mySession != 0, "the game session has a number (packets with 0 are refused)");
    StatePacket idle = {};
    memcpy(idle.magic, "H3C1", 4); idle.version = kProtocol;
    idle.head = idle.left = idle.right = {0, 1, 0, 0, 0, 0, 1};
    auto VelOf = [](Enemy* e, int i) -> Vec3& { static Vec3 none; return e ? FLD(e->links[i], 0x70, Vec3) : none; };
    double punchAt = 0; bool bulletHit = false;
    double start = part.compare(0, 5, "crowd") == 0 ? CrStart(host) : NowSec(); std::vector<bool> done(3000);  // at(2860): 200 were too few, it wrote past them
    auto at = [&](int i, double t) { if (done[i] || NowSec() - start < t) return false; done[i] = true; return true; };
    while (NowSec() - start < secs) {
        GameTick(); MoveEnemies(); FlyWeenies();
        if (g_host) RunLaser(0, 0.75f, 0.95f, NowSec()); else RunLaser(0, 0, 1, NowSec()), RunLaser(1, 0.15f, 0.35f, NowSec());
        if (g_cfg.mode == Config::JOIN && !g_havePeer) g_havePeer = ResolvePeer();
        NA.ok = g_soundTest; Receive(); NA.ok = false;  // the shared items stay off: only sounds come in
        if (g_havePeer) {  // what SendState sends (there's no player here)
            idle.seq++; idle.sceneHash = CrTold(g_scene); idle.flags = g_localHasRun | (g_localPaused ? 2 : 0); idle.runSeed = g_localRunSeed;
            if (idle.seq % 3 == 0) SendNoLoss(&idle, sizeof(idle));
        }
        SyncFrame(g_scene, (Il2CppObject*)g_me);
        if (part == "both") {  // both start a run from the Hub, the joiner a moment later
            static double d = getenv("BOTH_DELAY") ? atof(getenv("BOTH_DELAY")) : 1.0;
            if (host ? at(0, 2.0) : at(0, 2.0 + d)) { StartRun(OwnConfig()); Load(g_sceneDefs[1], 1, true); }
            // 69: right after the Hub loads, GrinderFrame looks at its grinders every frame
            if (g_grinder && NowSec() - g_sceneSince < 0.6) GrindersKeepNothingOutsideHub((Il2CppObject*)g_grinder);
            static bool in = false;  // both go into the grinder at once; GrinderFrame notes the one you went down
            if (!in && NowSec() - start > 1.9 && g_grinder) { in = true; SetRef((char*)g_grinder + OFF_GR_SCENE, kSceneIds[1]); if (!g_noDecoy) NoteGrinderUsed((Il2CppObject*)g_grinder, true); }
            if (at(1, 13.0)) {
                char what[120];
                snprintf(what, sizeof what, "both started a run from the Hub, %.1f s apart: %s", d, host ? "the host stays in its own" : "the friend is in the host's");
                Check(g_fac && RunSeed() / 1000 == 5, what);
                if (!host) Check(g_keepState == 1 && g_keepHealth == 1, "...and kept what they carried, as the Hub's grinder lets you (53)");
                Check(g_loadsWhileBuilt == 0, "...and nobody went on before the level had given them what they brought (69)");
                if (!host) Check(g_noDecoy || g_usedGrinder.mine, "...the grinder they went down counted, not another one to the same place (69)");
                FObj* other = New("grinder"); FLD(other, OFF_GR_STATE, bool) = true;
                GrindersKeepNothingOutsideHub((Il2CppObject*)other);
                Check(!FLD(other, OFF_GR_STATE, bool), "a grinder outside the Hub lets you keep nothing (69)");
            }
            // then the friend grabs a part of an enemy (the one at 0, 8) and carries it 1.5 m; then lets go
            static Vec3 want = {1.8f, 0.8f, 7.8f}, base, base1; static int bodyWas = 0;
            Enemy* held = enemyAt(host ? 0.f : 0.3f, host ? 8.f : 7.8f);
            if (at(2, 14.0) && held) { base = held->links[2]->pos; base1 = held->links[1]->pos; bodyWas = held->body->teleports; }
            if (!host && done[2] && !done[3] && held) { FLD(FLD(held->links[2], 0x80, FObj*), 0x20, bool) = true; held->links[2]->pos = want; g_myHeadPos = held->core->pos; }
            static const Vec3 stab = {1.8f, 1.1f, 7.8f};  // 59: at the same time a knife of theirs is stuck in another part, which they move
            if (!host && done[2] && !done[3] && held) { held->links[1]->pos = stab; if (!getenv("STAB_OFF")) g_cutBodies = {(Il2CppObject*)FLD(held->links[1], 0x58, FObj*)}; }
            if (at(3, 16.0)) {
                Vec3 p = held ? held->links[2]->pos : Vec3{99, 99, 99}; float dx = p.x - want.x, dy = p.y - want.y, dz = p.z - want.z;
                Vec3 q = held ? held->links[1]->pos : Vec3{99, 99, 99}; float sx = q.x - stab.x, sy = q.y - stab.y, sz = q.z - stab.z;
                if (host) Check(sx * sx + sy * sy + sz * sz < 0.3f * 0.3f, "...and the part their knife is stuck in stays on their knife here too (59)");
                if (!host) g_cutBodies.clear();
                if (host) Check(dx * dx + dy * dy + dz * dz < 0.3f * 0.3f, "the friend carries an enemy by one part: it's in their hand here too");
                else { Check(held && held->body->teleports == bodyWas, "carrying an enemy: the host's place doesn't take it out of your hand"); if (held) FLD(FLD(held->links[2], 0x80, FObj*), 0x20, bool) = false; }
            }
            if (host && at(4, 17.0) && held) held->links[2]->pos = base, held->links[1]->pos = base1;  // let go: nobody pulls it any more
            if (host && at(5, 18.0)) {
                Vec3 p = held ? held->links[2]->pos : Vec3{99, 99, 99}; float dx = p.x - base.x, dz = p.z - base.z;
                Check(dx * dx + dz * dz < 0.05f * 0.05f, "the friend let go of it: it isn't pulled any more");
            }
            {  // 60: the friend wounds an enemy (a hit, then a cut in three pieces): drawn on ours, in the same place on it
                Enemy* w = enemyAt(host ? -6.f : -5.7f, host ? 2.f : 1.8f);
                auto mineNow = [&]() { for (auto& ei : g_enemies) if (ei.sosig == (Il2CppObject*)w->sosig) ei.hitMine = NowSec(); };  // your hit: WatchEnemies
                if (!host && w && at(41, 15.0)) {
                    // placed by the body part they're on, the head: its parts are where the host has them, the mesh isn't in this fake
                    FObj* rd = FLD(w->sosig, 0x150, FObj*); Vec3 o = w->links[3]->pos; mineNow();
                    NoteWound((Il2CppObject*)rd, false, {o.x + 0.1f, o.y + 0.05f, o.z}, 0.05f, {}, 0, 1, 1, 0);
                    for (int k = 0; k < 3; k++) NoteWound((Il2CppObject*)rd, true, {o.x, o.y + 0.03f * k, o.z + 0.05f}, 0.02f, {o.x, o.y + 0.03f * (k + 1), o.z + 0.05f}, 0.02f, 1, 1, 0);
                }
                if (host && w && at(42, 16.0)) {
                    bool hit = false, cut = false;
                    Vec3 h = w->links[3]->pos, r = FLD(w->sosig, 0x150, FObj*)->pos, o = {h.x - r.x, h.y - r.y, h.z - r.z};
                    for (auto& d : g_drawn) {
                        hit |= fabsf(d.first.x - o.x - 0.1f) < 1e-3f && fabsf(d.first.y - o.y - 0.05f) < 1e-3f && fabsf(d.first.z - o.z) < 1e-3f;
                        cut |= fabsf(d.first.y - o.y) < 1e-3f && fabsf(d.second.y - o.y - 0.09f) < 1e-3f && fabsf(d.second.z - o.z - 0.05f) < 1e-3f;
                    }
                    Check(hit, "the friend shot an enemy: the wound shows on ours, in the same place on it (60)");
                    Check(cut && g_drawnLines == 1, "...and their cut, as one line from where it began to where it ended");
                }
                // 60: the part is bent another way in the host's game; wounds not of the friend's own hits; a curved cut
                static size_t drawnBefore = 0; static int linesBefore = 0;
                if (host && w && at(43, 16.2)) { w->links[3]->pos.x += 0.25f; drawnBefore = g_drawn.size(); linesBefore = g_drawnLines; }
                if (!host && w && at(44, 16.6)) {
                    FObj* rd = FLD(w->sosig, 0x150, FObj*); Vec3 o = rd->pos, h = w->links[3]->pos;
                    { Mirroring m; NoteWound((Il2CppObject*)rd, false, {o.x + 0.3f, o.y, o.z}, 0.05f, {}, 0, 1, 1, 0); }  // drawn by the mod's own doing
                    for (auto& ei : g_enemies) if (ei.sosig == (Il2CppObject*)w->sosig) ei.hitMine = NowSec() - 5;
                    NoteWound((Il2CppObject*)rd, false, {o.x + 0.35f, o.y, o.z}, 0.05f, {}, 0, 1, 1, 0);  // another Sosig shot it (each game draws its own)
                    g_testWoundAt = NowSec();
                }
                if (!host && w && at(45, 17.0)) {
                    FObj* rd = FLD(w->sosig, 0x150, FObj*); Vec3 h = w->links[3]->pos; mineNow(); (void)rd;
                    NoteWound((Il2CppObject*)rd, false, {h.x + 0.05f, h.y, h.z}, 0.04f, {}, 0, 1, 1, 0);  // our stab, 5 cm beside the head's joint
                    Vec3 c = {h.x, h.y - 0.1f, h.z};  // a cut that turns a corner
                    NoteWound((Il2CppObject*)rd, true, c, 0.02f, {c.x + 0.05f, c.y, c.z}, 0.02f, 1, 1, 0);
                    NoteWound((Il2CppObject*)rd, true, {c.x + 0.05f, c.y, c.z}, 0.02f, {c.x + 0.05f, c.y, c.z + 0.05f}, 0.02f, 1, 1, 0);
                }
                if (host && w && at(46, 17.8)) {
                    FObj* rd = FLD(w->sosig, 0x150, FObj*); Vec3 want = {w->links[3]->pos.x + 0.05f - rd->pos.x, w->links[3]->pos.y - rd->pos.y, w->links[3]->pos.z - rd->pos.z};
                    bool onPart = false, echo = false;
                    for (size_t i = drawnBefore; i < g_drawn.size(); i++) {
                        auto& d = g_drawn[i];
                        onPart |= fabsf(d.first.x - want.x) < 0.01f && fabsf(d.first.y - want.y) < 0.01f && fabsf(d.first.z - want.z) < 0.01f && d.second.x == 0 && d.second.y == 0;
                        echo |= fabsf(d.first.y) < 0.01f && (fabsf(d.first.x - 0.3f) < 0.06f) && d.second.z == 0 && d.second.x == 0;
                    }
                    printf("  (wound drawn: %zu new, lines %d; wanted at %.3f %.3f %.3f)\n", g_drawn.size() - drawnBefore, g_drawnLines - linesBefore, want.x, want.y, want.z);
                    Check(onPart, "the friend's stab is on the same body part here, though it's bent another way here (60)");
                    Check(!echo && g_drawn.size() - drawnBefore == 3, "...and no wound that wasn't their own hit, nor one the mod drew (60)");
                    Check(g_drawnLines - linesBefore == 2, "...and a cut that turned a corner keeps its corner (60)");
                    w->links[3]->pos.x -= 0.25f;
                }
            }
            {  // 59: the joiner's knife is in an enemy's part: the knife's copy in the host's game goes into it too, and out again
                Enemy* w = enemyAt(host ? -6.f : -5.7f, host ? 2.f : 1.8f);
                static FObj *knife, *blade, *bcol, *lcol, *grip, *lcol3, *bcol2, *grip2;
                if (host && w && at(54, 17.9)) {
                    knife = New("knife"); blade = New("blade"); bcol = New("bladecol"); lcol = New("linkcol");
                    blade->pos = w->links[2]->pos; FLD(blade, 0x20, void*) = MkArray({bcol});
                    g_fakeComps[{knife, &kBladeType}] = {blade}; g_fakeComps[{w->links[2], &kColType}] = {lcol};
                    grip = New("grip"); lcol3 = New("linkcol3"); g_fakeComps[{knife, &kColType}] = {bcol, grip}; g_fakeComps[{w->links[3], &kColType}] = {lcol3};
                    NetItem n; n.id = 0x7777; n.mine = false; n.key = (Il2CppObject*)knife; n.kind = NK_RIGHT;
                    n.init = true; knife->pos = w->links[2]->pos; knife->pos.x -= 0.1f;  // the copy, its blade 0.1 m before part 2
                    g_net.push_back(n);
                }
                if (host && knife && at(108, 18.3)) knife->pos.x += 0.3f;  // their knife moves 0.3 m sideways, the blade still in...
                if (host && knife && at(107, 18.55)) knife->pos.x -= 0.3f;  // ...and back: the same enemy's parts are checked at 19
                if (host && knife && w && done[54] && !done[109]) blade->pos = w->links[2]->pos;
                double t = NowSec() - start;
                if (!host && w && t > 18.0 && t < 19.0) {  // what the joiner's GripFrame sends while its blade is in part 2
                    uint32_t id = 0; for (auto& ei : g_enemies) if (ei.sosig == (Il2CppObject*)w->sosig) id = ei.netId;
                    GripPacket p = {}; memcpy(p.magic, "H3G1", 4); p.levelKey = g_enemyLevelKey; p.count = 1;
                    Vec3 q = w->links[2]->pos; p.e[0] = {id, 2, {1 | 2, 0, 0}, q.x, q.y, q.z, 0, 0, 0, 1, 0x7777, 0.1f, 0, 0, 0, 0, 0, 1};
                    if (id) NetSend(&p, offsetof(GripPacket, e) + sizeof(GripEntry));
                }
                if (host && knife && at(55, 18.5)) {
                    auto it = g_ignored.find({bcol, lcol});
                    Check(it != g_ignored.end() && it->second, "the friend's knife is in an enemy: its copy here goes into that part too, not along its skin (59)");
                    Check(g_ignored[{grip, lcol}] && g_ignored[{bcol, lcol3}] && g_ignored[{grip, lcol3}], "...its handle too, and the parts beside that one (59)");
                    Pose want; bool held = BladeHold(0x7777, {0.1f, 0, 0, 0, 0, 0, 1}, &want); Vec3 lp = w ? w->links[2]->pos : Vec3{};
                    float d = sqrtf((lp.x - want.px) * (lp.x - want.px) + (lp.y - want.py) * (lp.y - want.py) + (lp.z - want.pz) * (lp.z - want.pz));
                    printf("  (part 2 is %.3f m from where their knife holds it here)\n", d);
                    Check(held && d < 0.05f, "...and the part moves with their knife here, not to an older place (59)");
                }
                if (host && knife && at(109, 20.0)) {  // the friend's blade is out there: the cut bit stopped at 19; ours still in
                    auto it = g_ignored.find({bcol, lcol});
                    Check(it != g_ignored.end() && it->second, "...and doesn't touch it while the copy's blade is still inside (59)");
                    // they let go of it in there: the copy is made anew, with colliders of its own
                    bcol2 = New("bladecol2"); grip2 = New("grip2"); FLD(blade, 0x20, void*) = MkArray({bcol2}); g_fakeComps[{knife, &kColType}] = {bcol2, grip2};
                    EnemyInfo* ei = nullptr; for (auto& x : g_enemies) if (w && x.sosig == (Il2CppObject*)w->sosig) ei = &x;
                    NetItem* kn = NetById(0x7777); auto kind = kn ? kn->kind : NK_WORLD; if (kn) kn->kind = NK_WORLD;
                    if (ei) { NoteRide(0x7777, ei->netId, 2, {0.1f, 0, 0, 0, 0, 0, 1}); FriendBladesFrame(NowSec() + 0.06); }
                    Check(g_ignored[{bcol2, lcol}] && g_ignored[{grip2, lcol3}], "a knife left in an enemy, its copy made anew: the new one doesn't push the enemy either (59)");
                    if (kn) kn->kind = kind; g_rides.clear();
                    blade->pos.x += 1.f;
                }
                if (host && knife && at(56, 20.4)) {
                    auto it = g_ignored.find({bcol, lcol});
                    Check(it != g_ignored.end() && !it->second && g_bladeIgnores.empty(), "...and touches it again once it's out (59)");
                    for (size_t i = 0; i < g_net.size(); i++) if (g_net[i].id == 0x7777) { g_net[i].key = nullptr; g_net.erase(g_net.begin() + i); break; }
                }
            }
            if (host && at(110, 20.42)) {  // 59: a knife the friend left in an enemy, and you take it
                Enemy* w = enemyAt(-6.f, 2.f); EnemyInfo* ei = nullptr; for (auto& x : g_enemies) if (w && x.sosig == (Il2CppObject*)w->sosig) ei = &x;
                FObj *k = New("knife2"), *b = New("blade2"), *bc = New("bladecol"), *hc = New("handle"), *l2 = New("c2"), *l3 = New("c3");
                Check(ei != nullptr, "59: an enemy to leave a knife in");
                if (ei) {
                    w->links[2]->pos = w->core->pos; b->pos = k->pos = w->links[2]->pos; k->pos.x -= 0.1f; FLD(b, 0x20, void*) = MkArray({bc});
                    g_fakeComps[{k, &kBladeType}] = {b}; g_fakeComps[{k, &kColType}] = {bc, hc}; g_fakeComps[{w->links[2], &kColType}] = {l2}; g_fakeComps[{w->links[3], &kColType}] = {l3};
                    for (int i = 0; i < 4; i++) FLD(w->links[i], 0x90, FObj*) = New("capsule"), FLD(w->links[i], 0x98, FObj*) = New("surface");
                    { NetItem n; n.id = 0x7778; n.mine = false; n.key = (Il2CppObject*)k; n.kind = NK_WORLD; n.init = true; g_net.push_back(n); }
                    double t0 = NowSec(); Pose rel = {0.1f, 0, 0, 0, 0, 0, 1};
                    NoteRide(0x7778, ei->netId, 2, rel, 2); g_bladeLook = 0; FriendBladesFrame(t0);
                    Check(g_ignored[{bc, l2}] && g_ignored[{bc, l3}], "...the friend's knife in it doesn't touch it");
                    g_stabFits = false; g_stabTries = 0; MakeMine(0x7778); FriendBladesFrame(t0 + 0.01);
                    Check(NetById(0x7778)->mine && g_stabTries == 1 && !CutsIn(b) && g_ignored[{bc, l2}] && g_ignored[{hc, l2}], "you take it, the blade isn't through the part this frame: not pushed out, tried again (59)");
                    g_stabFits = true; FriendBladesFrame(t0 + 0.05);
                    Check(CutsIn(b) == 1 && g_stabType && FLD(g_stabType, 0x20, FObj*) == FLD(w->links[2], 0x58, FObj*) && FLD(g_stabType, 0x18, int) == 1, "...and it's stuck in the same part here, the way it went in there (59)");
                    Check(!g_ignored[{hc, l2}] && !g_ignored[{hc, l3}] && g_ignored[{bc, l2}] && g_ignored[{bc, l3}], "...only its blade goes in, the handle stops at the enemy: no deeper than a stab of your own (59)");
                    int tries = g_stabTries; FriendBladesFrame(t0 + 20);
                    Check(!g_ignored[{hc, l2}], "...and that stays so");
                    Check(g_ignored[{bc, l3}] && g_stabTries == tries, "...however long you leave it in, once");
                    SetCuts(b, {}); FriendBladesFrame(t0 + 20.1);  // pulled out: the game ended the cut; the blade still close by
                    Check(!g_ignored[{bc, l2}] && !g_ignored[{bc, l3}] && g_takenBlades.empty(), "...pulled out: it touches every part again at once, not 0.3 m away (59)");
                    // stabbed again, and the friend takes it
                    FObj* cut = New("cut"); FLD(cut, 0x18, int) = 0; FLD(cut, 0x20, FObj*) = FLD(w->links[2], 0x58, FObj*); SetCuts(b, {cut}); g_rides.clear();
                    NetItem* n = NetById(0x7778); float bled = FLD(w->body, 0x110, float); LoseItem(*n, n->epoch + 1, "your friend took %s"); BladeRide* r = RideOf(0x7778);
                    Check(!CutsIn(b) && r && r->link == 2 && r->type == 1 && fabsf(r->rel.px - 0.1f) < 0.01f, "the friend takes yours out of an enemy: your cut ends, it stays on that part until they say more (59)");
                    Check(g_ignored[{bc, l2}] && g_ignored[{bc, l3}], "...and doesn't push it meanwhile (59)");
                    Check(FLD(w->body, 0x110, float) == bled, "...nor does it bleed as if it had been pulled out: that comes once, when it is (59)");
                    // 29: they hold it, still in there, and you take it out of their hand
                    g_rides.clear(); g_takenBlades.clear(); n->kind = NK_RIGHT; ei->cutLinks = 1 << 2, ei->cutItem[2] = 0x7778, ei->cutRel[2] = rel, ei->cutType[2] = 1, ei->gripAt = NowSec();
                    MakeMine(0x7778); FriendBladesFrame(NowSec() + 0.05);
                    Check(CutsIn(b) == 1 && FLD(g_stabType, 0x18, int) == 0 && !g_ignored[{hc, l2}], "you take a knife out of the friend's hand while it's in an enemy: it's stuck in there for you, its handle outside (29)");
                    SetCuts(b, {}); g_takenBlades.clear(); ei->cutLinks = 0, ei->cutItem[2] = 0, ei->gripAt = 0;
                    {   // 29: a blade sliding through a part, told 30 times a second, drawn 90 times: no jerks
                        Pose is = {0, 0, 0, 0, 0, 0, 1}, to = is; float was = 0, jerk = 0, v0 = 0;
                        for (int f = 0; f < 180; f++) { if (f % 3 == 0) to.px = f / 90.f; is = EaseRel(is, to, 1 / 90.f); float v = (is.px - was) * 90; if (f > 60) jerk = fmaxf(jerk, fabsf(v - v0)); v0 = v, was = is.px; }
                        Pose turn = EaseRel(is, {is.px, 0, 0, 0, 0, 0, -1}, 0.1f);
                        Check(jerk < 0.35f && to.px - is.px < 0.12f && turn.qw > 0.99f, "a blade sliding through an enemy in the friend's hand glides here, it doesn't jerk with each packet (29)");
                    }
                    g_rides.clear(); for (auto& x : g_bladeIgnores) FreeHandle(x.blade), FreeHandle(x.col), FreeHandle(x.comp);
                    g_bladeIgnores.clear();
                    for (size_t i = 0; i < g_net.size(); i++) if (g_net[i].id == 0x7778) { g_net[i].key = nullptr; g_net.erase(g_net.begin() + i); break; }
                }
            }
            {  // 97: the host holds one part of an enemy, the friend another: the friend's still moves it here
                Enemy* w = enemyAt(5.f, 0.f); double t = NowSec() - start;  // the 84 one, done with by then
                static Vec3 from; static bool have = false;
                EnemyInfo* ei = nullptr; for (auto& x : g_enemies) if (w && x.sosig == (Il2CppObject*)w->sosig) ei = &x;
                if (host && ei && t > 19.95 && t < 20.3) {
                    if (!have) have = true, from = w->links[3]->pos;
                    double now = NowSec();
                    ei->gripMineAt = now, ei->mineLinks = 1 << 1;            // our hand on part 1...
                    ei->gripAt = ei->gripHeard[3] = now, ei->gripLinks = 1 << 3, ei->cutLinks = 0;  // ...theirs on the head, 0.4 m aside
                    ei->gripPose[3] = {from.x + 0.4f, from.y, from.z, 0, 0, 0, 1};
                }
                if (host && have && at(106, 20.4)) {
                    float dx = w->links[3]->pos.x - from.x;
                    printf("  (97: the head went %.2f m of their 0.40)\n", dx);
                    Check(dx > 0.3f, "both hold one enemy, each a different part: the friend's part moves here too (97)");
                }
            }
            {  // a fallen one the friend is at: all of it goes where theirs is, though they hold nothing
                static Enemy* w = nullptr; double t = NowSec() - start; static Vec3 from[4]; static bool have = false; static int st = 0;
                if (host && !w && t > 20.45) { float d = 1e9f; for (auto& e : g_fe) for (auto& x : g_enemies) if (x.sosig == (Il2CppObject*)e.sosig && !x.deadSent) { float dx = e.sosig->pos.x - 5, dz = e.sosig->pos.z; if (dx * dx + dz * dz < d) d = dx * dx + dz * dz, w = &e; } printf("  (2860: the nearest one is %.1f m off, %d here)\n", sqrtf(d), (int)g_enemies.size()); } static float lied = 0;
                EnemyInfo* ei = nullptr; for (auto& x : g_enemies) if (w && x.sosig == (Il2CppObject*)w->sosig) ei = &x;
                if (host && ei && t > 20.5 && t < 20.9) {
                    double now = NowSec(); int& state = FLD(w->body, OFF_BODY_STATE, int); ei->gripMineAt = 0, ei->mineLinks = 0;
                    if (!have) { have = true, st = state; for (int i = 0; i < 4; i++) from[i] = w->links[i]->pos; }
                    state = t < 20.6 ? 0 : 1;
                    GripPacket p = {}; memcpy(p.magic, "H3G1", 4); p.levelKey = g_enemyLevelKey; p.count = 4;
                    for (int i = 0; i < 4; i++) p.e[i] = {ei->netId, (uint8_t)i, {16, 0, 0}, from[i].x, from[i].y, from[i].z + 0.5f, 0, 0, 0, 1};
                    ei->gripLinks = 0; OnGripPacket((const char*)&p, offsetof(GripPacket, e) + 4 * sizeof(GripEntry));
                    if (t < 20.6) lied = w->links[0]->pos.z - from[0].z;
                    FollowHandled(*ei, now);
                }
                if (host && have && at(2860, 20.95)) {
                    bool all = !ei->gripLinks; for (int i = 0; i < 4; i++) all &= fabsf(w->links[i]->pos.z - from[i].z - 0.5f) < 0.1f;
                    printf("  (a fallen one the friend is at: %.2f %.2f %.2f %.2f m of 0.50; standing: %.2f)\n", w->links[0]->pos.z - from[0].z, w->links[1]->pos.z - from[1].z, w->links[2]->pos.z - from[2].z, w->links[3]->pos.z - from[3].z, lied);
                    Check(all && fabsf(lied) < 0.1f, "2860: a fallen enemy the friend pushes about lies where theirs does, every part; one that stands isn't pulled");
                    {   // 3767: a bayonet on a long rifle: the blade is 1.3 m from the gun's own middle, where the enemy hangs on it
                        const auto keep = *ei; GripPacket q = {}; memcpy(q.magic, "H3G1", 4); q.levelKey = g_enemyLevelKey; q.count = 1; GripEntry& g = q.e[0]; g.id = ei->netId, g.link = 1, g.pad[0] = 3, g.item = 0x7778;
                        g.px = from[1].x, g.py = from[1].y, g.pz = from[1].z, g.qw = 1, g.rz = 1.3f, g.rqw = 1; ei->handled = 0, ei->gripLinks = 0; OnGripPacket((const char*)&q, offsetof(GripPacket, e) + sizeof(GripEntry)); const bool on = ei->cutItem[1] == 0x7778;
                        g.rz = 2.5f; OnGripPacket((const char*)&q, offsetof(GripPacket, e) + sizeof(GripEntry)); Check(on && !ei->cutItem[1], "3767: an enemy on a friend's bayonet hangs on it, also on a long rifle; a place that can't be isn't taken"); *ei = keep;
                    }
                    FLD(w->body, OFF_BODY_STATE, int) = st;
                }
            }
            SosigStep(host, NowSec() - start, at, enemyAt);
            if (!host && at(105, 19.97)) {  // 73: dizzy by the host's word, on the level's clock, along the host's path, at its speed
                Enemy* w = enemyAt(5.3f, -0.2f); EnemyInfo* ei = nullptr;
                for (auto& x : g_enemies) if (w && x.sosig == (Il2CppObject*)w->sosig) ei = &x;
                if (w && ei) {
                    FObj* b = w->body; double now = NowSec(); uint8_t f0 = ei->hostFlags; double hm = ei->hitMine;
                    FLD(b, 0x184, float) = 20; FLD(b, 0x170, float) = 0; ei->hitMine = 0;
                    ei->hostFlags |= PF_DIZZY; ei->dizzyOnSince = 0; ei->dizzyOffSince = 0;  // heard just now
                    DizzyFollow(*ei, (Il2CppObject*)b, now);
                    float stamp = FLD(b, 0x174, float);
                    Check(FLD(b, 0x170, float) > 20 && fabsf(stamp - LevelTime()) < 0.1f && fabsf(stamp - GameTime()) > 10,
                          "the host's enemy is dizzy: ours becomes dizzy too, timed on the level's clock as the game does (73)");
                    ei->loco = (uintptr_t)w->loco; ei->steerVel = {1, 0, 2}; ei->steerAt = now;
                    orig_LocoUpdate = [](Il2CppObject* l, const MethodInfo*) { FLD(FLD(l, OFF_LOCO_NAV, FObj*), OFF_NAV_VEL, Vec3) = {-3, 0, 0.5f}; };
                    hk_LocoUpdate((Il2CppObject*)w->loco, nullptr); orig_LocoUpdate = nullptr;
                    Vec3 v = FLD(w->nav, OFF_NAV_VEL, Vec3);
                    Check(v.x == 1 && v.z == 2, "...it walks the host's path here, not the game's own stumble (73)");
                    ei->hostFlags = f0 & ~PF_DIZZY; ei->dizzyOnSince = 0; ei->dizzyOffSince = now - 0.6;
                    DizzyFollow(*ei, (Il2CppObject*)b, now);
                    Check(FLD(b, 0x170, float) <= 20, "...and isn't dizzy here once the host's isn't (73)");
                    PosPacket p = {}; memcpy(p.magic, kPosMagic, 4); p.levelKey = g_enemyLevelKey; p.count = 1;
                    p.e[0] = {ei->netId, ei->hostPos.x, ei->hostPos.y, ei->hostPos.z, 0, f0, 0, 150, -50};
                    OnPosPacket((const char*)&p, offsetof(PosPacket, e) + sizeof(PosEntry));
                    Check(fabsf(ei->hostVel.x - 1.5f) < 0.01f && fabsf(ei->hostVel.z + 0.5f) < 0.01f, "the host's own walking speed comes with its place, not a guess (73)");
                    FLD(b, 0x184, float) = 0; FLD(b, 0x170, float) = 0; ei->hitMine = hm;
                    // 98: down in both games, then the host's gets up
                    double ga = ei->gripAt, gm = ei->gripMineAt; ei->gripAt = ei->gripMineAt = 0; ei->hostAt = now; ei->bodyMine = false;
                    FLD(b, OFF_BODY_STATE, int) = 1; FLD(b, 0x188, float) = 0.05f; ei->hostFlags = f0 | PF_DOWN;
                    GettingUp(*ei, (Il2CppObject*)b, now);
                    Check(FLD(b, 0x188, float) >= 0.3f, "a fallen enemy doesn't get up here before the host's does (98)");
                    ei->hostFlags = f0 & ~PF_DOWN; ei->upThereSince = now - 0.2; ei->upAt = 0;
                    bool left = GettingUp(*ei, (Il2CppObject*)b, now);
                    Check(FLD(b, 0x188, float) == 0 && left, "...gets up when the host's did, and isn't pulled up to the host's pose meanwhile (98)");
                    FLD(b, OFF_BODY_STATE, int) = 0; ei->hostFlags = f0; ei->gripAt = ga; ei->gripMineAt = gm;
                    // 75: the friend throws a part: as fast here; the friend tears one off: its sound here
                    GripPacket gp = {}; memcpy(gp.magic, "H3G1", 4); gp.levelKey = g_enemyLevelKey; gp.count = 1;
                    Vec3 lp = w->links[2]->pos; gp.e[0] = {ei->netId, 2, {4, 0, 0}, lp.x, lp.y, lp.z, 0, 0, 0, 1};
                    gp.e[0].vx = 5, gp.e[0].vy = 1, gp.e[0].vz = 0;
                    OnGripPacket((const char*)&gp, offsetof(GripPacket, e) + sizeof(GripEntry));
                    Il2CppObject* rb = VrbBody(RefAt((Il2CppObject*)w->links[2], S.offLinkVrb));
                    Vec3 tv = rb ? FLD(rb, 0x70, Vec3) : Vec3{};
                    Check(tv.x == 5 && tv.y == 1, "the friend throws an enemy by a part: it flies here as fast (75)");
                    auto sev = [&]() { int c = 0; for (auto& h : g_heard) c += h.g0 == G_SEVER && h.t == (void*)w->links[1]; return c; };
                    int before = sev(); ApplyLink(ei, 1, 2);
                    Check(w->links[1]->severed == 1 && sev() == before + 1, "the friend tears a part off: the game's sound for it plays here too (75)");
                    {  // where a fallen or thrown one lies: the same in both games
                        EnemyInfo keep = *ei; Vec3 hp0 = g_myHandPos[0], hp1 = g_myHandPos[1];
                        Vec3 p0 = w->links[2]->pos; Il2CppObject* l2 = (Il2CppObject*)w->links[2];
                        auto vel = [&]() { return rb ? FLD(rb, 0x70, Vec3) : Vec3{}; };
                        auto setup = [&](float dx, float vx) {
                            ei->hostAt = 0; ei->bodyAt = NowSec(); ei->bodyHave = 1 << 2; ei->gripAt = ei->gripMineAt = 0; ei->mineLinks = 0;
                            ei->pushAt = 0; ei->pushSent = ei->pushedAt = 0; ei->snapAt = 0; ei->driveAt = 0; ei->bodyMine = false; ei->bodyMineAt = 0;
                            ei->bodyPose[2] = {p0.x + dx, p0.y, p0.z, 0, 0, 0, 1}; ei->bodyVel[2] = {vx, 0, 0};
                            if (rb) FLD(rb, 0x70, Vec3) = Vec3{0, 0, 0};
                            g_myHandPos[0] = g_myHandPos[1] = {0, -1e6f, 0};
                        };
                        setup(0.3f, 6); DriveBody(*ei, (Il2CppObject*)b, NowSec());
                        Check(vel().x > 6.f, "a thrown enemy here flies as fast as the host's, toward where it is now (bodies)");
                        setup(0.3f, 0); g_myHandPos[0] = p0; DriveBody(*ei, (Il2CppObject*)b, NowSec());
                        bool held = ei->bodyMine && vel().x == 0;
                        g_myHandPos[0] = {0, -1e6f, 0}; ei->bodyMineAt = NowSec() - 0.6; DriveBody(*ei, (Il2CppObject*)b, NowSec());
                        Check(held && !ei->bodyMine && vel().x > 0, "your hand left a fallen enemy: it follows the host's again (bodies)");
                        setup(3.f, 0); DriveBody(*ei, (Il2CppObject*)b, NowSec());
                        Check(fabsf(w->links[2]->pos.x - (p0.x + 3.f)) < 0.01f, "a fallen enemy 3 m from where the host's lies: put there (bodies)");
                        w->links[2]->pos = p0; (void)l2;
                        // 97: a standing one, while you fight it
                        for (double& j : ei->jumpAt) j = 0;
                        ei->handNearAt = 0; setup(0.3f, 0); DriveBody(*ei, (Il2CppObject*)b, NowSec(), true);
                        float free = vel().x;
                        setup(0.3f, 0); g_myHandPos[0] = p0; DriveBody(*ei, (Il2CppObject*)b, NowSec(), true);
                        Check(vel().x > 0.02f * free && vel().x < 0.6f * free, "a standing enemy next to your hand still follows the host's, softly (97)");
                        ei->handNearAt = 0; setup(0.3f, 0); ei->pushSent = NowSec() - 0.05; DriveBody(*ei, (Il2CppObject*)b, NowSec(), true);
                        bool flies = vel().x == 0;
                        setup(0.3f, 0); ei->pushSent = NowSec() - 0.3; DriveBody(*ei, (Il2CppObject*)b, NowSec(), true);
                        flies &= vel().x == 0;
                        setup(0.3f, 0); ei->pushSent = NowSec() - 0.42; DriveBody(*ei, (Il2CppObject*)b, NowSec(), true);
                        Check(flies && vel().x > 0 && vel().x < free, "...flies freely for 0.4 s after your blow, till the host's pose shows it, then blends back (97)");
                        {
                            setup(0.3f, 0); g_myHandPos[0] = p0; double t0 = NowSec(); ei->driveAt = t0; if (rb) FLD(rb, 0x70, Vec3) = Vec3{-3, 0, 0};
                            for (int k = 1; k <= 9; k++) { ei->bodyAt = t0 + k * 0.011; DriveBody(*ei, (Il2CppObject*)b, t0 + k * 0.011, true); }
                            float tenth = vel().x;
                            float past = -9; for (int k = 10; k <= 270; k++) { ei->bodyAt = t0 + k * 0.011; DriveBody(*ei, (Il2CppObject*)b, t0 + k * 0.011, true); past = fmaxf(past, w->links[2]->pos.x - p0.x - 0.3f); }
                            printf("  (hit away at 3 m/s: %.2f m/s after 0.1 s; 3 s later %.3f m from its place, at most %.3f m past it)\n", tenth, w->links[2]->pos.x - p0.x - 0.3f, past);
                            Check(tenth < -1.0f, "an enemy you just moved keeps most of its speed for a tenth of a second beside your hand (97)");
                            Check(fabsf(w->links[2]->pos.x - p0.x - 0.3f) < 0.05f && past < 0.06f, "...and still comes back to where the host has it, without swinging past (97)"); w->links[2]->pos = p0; if (rb) ((FObj*)rb)->pos = p0;
                            g_myHandPos[0] = {0, -1e6f, 0};
                        }
                        {  // 59: the friend let go of a knife that's in it
                            Pose part = ReadPose(CallObj0(H.mCompTransform, (Il2CppObject*)w->links[2])), knife = {part.px + 0.1f, part.py, part.pz, 0, 0.7071f, 0, 0.7071f}, at;
                            NoteRide(777, ei->netId, 2, PoseRel(knife, part));
                            bool in = RidePose(777, &at) && fabsf(at.px - knife.px) < 1e-3f && fabsf(at.qy - 0.7071f) < 1e-3f;
                            Vec3 lp = w->links[2]->pos; w->links[2]->pos = {lp.x + 1, lp.y, lp.z};
                            Check(in && RidePose(777, &at) && fabsf(at.px - knife.px - 1) < 1e-3f, "a knife left in an enemy stays in the same part, wherever that is here (59)");
                            NoteRide(777, ei->netId, 1, PoseRel(knife, part));
                            Check(RideOf(777) && RideOf(777)->link == 2, "...in two parts at once: the first carries it, it doesn't jump (59)");
                            w->links[2]->pos = lp; RideOf(777)->at -= 1;
                            Check(!RidePose(777, &at) && !RidePose(778, &at), "...and once it's out, it's where the friend has it (59)");
                            g_rides.clear();
                        }
                        setup(0, 0); ei->pushAt = NowSec() - 0.025; ei->pushLink = 2; ei->push = {2, 0, 0}; ei->pushSent = 0; ei->pushTail = 0; ei->wasDown = true;
                        PushFrame();
                        Check(ei->pushAt == 0 && NowSec() - ei->pushSent < 0.1 && ei->pushTail > NowSec(), "your blow is told to the friend within 25 ms, and its rest may follow (97)");
                        {  // 73: the host's turn leads a dizzy one; 100: the splash of the friend's shot comes at once
                            Il2CppObject* ft = EnemyFeet(ei->sosig, nullptr); Pose fp = ReadPose(ft);
                            float to = YawOf(fp) + 60; for (int k = 0; k < 20; k++) DizzyTurn(ft, to);
                            float off = fmodf(YawOf(ReadPose(ft)) - to + 720, 360); if (off > 180) off -= 360;
                            Check(fabsf(off) < 2, "a dizzy enemy turns as the host's does (73)");
                            SetPosRot(ft, {fp.px, fp.py, fp.pz}, {fp.qx, fp.qy, fp.qz, fp.qw});
                            size_t q0 = g_hitSplashes.size(); Ev sh = {}; sh.b = 100 | 1u << 16; sh.f[1] = 0.1f; ApplyHit(ei, sh);
                            bool one = g_hitSplashes.size() == q0 + 1;
                            Check(one && g_hitSplashes.back().due - NowSec() < 0.05, "the friend's shot: its splash waits 40 ms at most (100)");
                            if (one) g_hitSplashes.pop_back();
                        }
                        {  // 88: made from the same seed, with the same options; 87: two of a kind paired crosswise
                            static int kSetM, kRem, kEn; bool okWas = SU.ok; const MethodInfo* enWas = H.mBehaviourEnabled;
                            SU.tried = SU.ok = true; SU.offNeutral = 0x130; SU.offBehaviors = 0x138; SU.offThr[0] = 0x184; SU.offThr[1] = 0x120; SU.offThr[2] = 0x124; SU.offStart = 0x128; SU.offInteg = 0x12c;
                            SU.mSetMustard = (const MethodInfo*)&kSetM; SU.mRemoveAll = (const MethodInfo*)&kRem; H.mBehaviourEnabled = (const MethodInfo*)&kEn;
                            auto isOn = [](Il2CppObject* o, const MethodInfo*) { return FLD(o, 0x140, bool); }; static void* isOnMi[8]; isOnMi[0] = (void*)(bool (*)(Il2CppObject*, const MethodInfo*))isOn; SU.mIsOn = (const MethodInfo*)isOnMi;
                            size_t en0 = g_enemies.size(); FObj* pr = FLD(w->sosig, OFF_SOSIG_PROF, FObj*);
                            orig_SpawnSosig = [](Il2CppObject*, Il2CppObject* p, Vec3 at, Quat, int32_t tm, bool, int32_t, const MethodInfo*) { return (Il2CppObject*)AddEnemy((FObj*)p, at, tm).sosig; };
                            Il2CppObject* gun = hk_SpawnSosig(nullptr, (Il2CppObject*)pr, {30, 0, 30}, {0, 0.7071f, 0, 0.7071f}, 1, true, -123456, nullptr);
                            Enemy src = g_fe.back(); w = enemyAt(5.3f, -0.2f);
                            FLD(src.brain, 0x130, bool) = true; FLD(src.loco, 0x140, bool) = false; FLD(src.body, 0x184, float) = INFINITY;
                            EnemyInfo g = TrackEnemy(gun); g_enemies.pop_back(); g.late = true; g.netId = 9001;
                            Check(g.haveSeed && g.seed == -123456 && g.noLoot && fabsf(g.spawnYaw - 90) < 1, "the spawn gun makes one: its seed is caught (88)");
                            SosigSetup u = ReadSetup(g); u.at = NowSec();
                            Check((u.flags & (SF_SEED | SF_NOLOOT | SF_NEUTRAL | SF_NOAI | SF_INFINITE)) == (SF_SEED | SF_NOLOOT | SF_NEUTRAL | SF_NOAI | SF_INFINITE), "...and the options picked for it (88)");
                            Wr m = SetupMsg(1); m.u32(u.netId); m.u8(u.flags); m.u32((uint32_t)u.seed); m.f(u.yaw);
                            Rd rd(m.s); rd.u8(); rd.u32(); rd.u32(); rd.u32(); OnSosigSetupMsg(rd);
                            HostSpawn hs = {}; hs.netId = 9001; hs.profHash = g.profHash; hs.levelKey = g_enemyLevelKey; hs.pos = {33, 1, 33}; hs.team = 1; hs.late = true;
                            auto nf = WKF; WKF.tried = true; WKF.sample = MI(f_floor); g_floorY = -1.2f;
                            bool made = MakeEnemy(hs); Enemy cp = g_fe.back(); EnemyInfo ce = g_enemies.back(); WKF = nf;
                            Check(made && cp.sosig->pos.y == -1.2f, "3336: ...and it's made on the ground below, not in the air where the other game's had its middle (155)");
                            Check(made && ce.netId == 9001 && ce.seed == -123456 && ce.noLoot && FLD(cp.brain, 0x130, bool) && isinf(FLD(cp.body, 0x120, float)) && isinf(FLD(cp.body, OFF_BODY_MUSTARD, float)),
                                  "the friend's game makes it from the same seed and with the same options (88)");
                            {   // 155: the host's dispenser made one (an alert): it comes out of this game's own, in the same place
                                auto wWas = W; auto exWas = g_extruders; auto onWas = g_news.mOn; const size_t feWas = g_fe.size(), fewer = g_enemies.size(); g_extruders.clear();
                                FObj *x = New("dispenser"), *mouth = New("mouth"), *in = New("in"); mouth->pos = {60, 3, 60}; in->pos = {60, 2.6f, 60}; FLD(x, 0x28, FObj*) = mouth; FLD(x, 0x50, FObj*) = in; FLD(x, 0x34, float) = 2;
                                auto busy = [](Il2CppObject* o, const MethodInfo*) { return FLD(o, 0xa0, bool); }; static void *busyMi[8], *onMi[8]; busyMi[0] = (void*)(bool (*)(Il2CppObject*, const MethodInfo*))busy;
                                auto on = [](Il2CppObject*, const MethodInfo*) { return g_pressed < 1000; }; onMi[0] = (void*)(bool (*)(Il2CppObject*, const MethodInfo*))on; g_news.mOn = (const MethodInfo*)onMi;
                                g_extruders.push_back({il2cpp_gchandle_new((Il2CppObject*)x, false), true}); W.mPress = MI(3362); W.mPressing = (const MethodInfo*)busyMi;
                                W.offMouth = 0x28, W.offMade = 0x50, W.offPressLasts = 0x34, W.offPress = 0xa0, W.offPressOn = 0x10, W.offPressSosig = 0x18, W.offPressDone = 0x20, W.ordProf = 0x10, W.ordTeam = 0x18, W.ordNoLoot = 0x1c, W.ordSeed = 0x28;
                                HostSpawn h2 = hs; h2.pos = {60.2f, 3.1f, 60}; const bool ok = MakeEnemy(h2); EnemyInfo c2 = g_enemies.back();
                                Check(ok && g_pressed == 1 && FLD(x, 0xa8, FObj*) == (FObj*)c2.sosig && c2.netId == 9001 && c2.seed == -123456 && c2.noLoot && c2.copy, "3362: a Sosig the host's dispenser made comes out of your own in that place, the same one (155)");
                                Check(c2.outUntil - NowSec() > 1.5 && c2.outUntil - NowSec() < 2.5 && FLD(x, 0xb0, float) > 0, "3363: ...and until it's out nothing pulls it to where the host's parts are (155)");
                                Check(DispenserBusy(h2.pos) && !DispenserBusy({33, 1, 33}), "3364: ...the next one waits until it's out; one made elsewhere doesn't");
                                MakeEnemy(h2); Check(g_pressed == 1 && !(g_enemies.back().outUntil > 0), "3365: ...a dispenser that's still at it isn't given another: that one is just made there, as before");
                                FLD(x, 0xa0, bool) = false; g_pressed = 1000; MakeEnemy(h2); Check(g_pressed == 1000, "3366: ...nor one that's switched off, which would never finish"); g_pressed = 0;
                                while (g_enemies.size() > fewer) g_enemies.pop_back();
                                while (g_fe.size() > feWas) g_fe.pop_back();
                                il2cpp_gchandle_free(g_extruders[0].first); g_extruders = exWas; W = wWas; g_news.mOn = onWas; w = enemyAt(5.3f, -0.2f);
                            }
                            while (g_enemies.size() > en0) g_enemies.pop_back();
                            // two of a kind side by side, each paired with the other's
                            EnemyInfo p1 = {}, p2 = {}; p1.sosig = gun; p2.sosig = (Il2CppObject*)cp.sosig; p1.profHash = p2.profHash = 5; p1.haveSeed = p2.haveSeed = true;
                            p1.seed = 11, p2.seed = 22, p1.netId = 8001, p2.netId = 8002; g_enemies.push_back(p1); g_enemies.push_back(p2);
                            Wr l = SetupMsg(2); l.u32(2); l.u32(8001); l.u32(22); l.u32(8002); l.u32(11);
                            Rd rl(l.s); rl.u8(); rl.u32(); rl.u32(); rl.u32(); OnSosigSetupMsg(rl);
                            Check(g_enemies[en0].netId == 8002 && g_enemies[en0 + 1].netId == 8001, "two of a kind paired crosswise are put right by their seeds (87)");
                            while (g_enemies.size() > en0) g_enemies.pop_back();
                            for (int k = 0; k < 2; k++) g_fe.pop_back(); SetList(); SU.ok = okWas; H.mBehaviourEnabled = enWas; ei = nullptr;
                            for (auto& x : g_enemies) if (x.sosig == (Il2CppObject*)w->sosig) ei = &x;
                            w = enemyAt(5.3f, -0.2f);
                        }
                        {
                            auto r0 = R; auto m0 = MN; R.tried = R.ok = false; MN.tried = false;
                            il2cpp_domain_get = []() { return (Il2CppDomain*)nullptr; }; il2cpp_domain_get_assemblies = [](Il2CppDomain*, size_t* n) { *n = 0; return (const Il2CppAssembly**)nullptr; };  // nothing to find here
                            ResolveMenus();
                            Check(R.tried, "the menus wait for what they need: runs are looked up first (94)");
                            R = r0; MN = m0;
                        }
                        Check(StrayWait(true, false) < 0.2 && StrayWait(true, true) > 0.5, "a Sosig spawned in the sandbox is told within 0.2 s (88)");
                        Vec3 sv = SteerVel({0.08f, 0, 0}, {0, 0, 0}, true), sf = SteerVel({0.08f, 0, 0}, {0, 0, 0}, false), run = SteerVel({2, 0, 0}, {0, 0, 0}, true);
                        Check(sv.x > 0.1f && sf.x == 0 && fabsf(run.x - 2.5f) < 0.01f, "near a player an enemy 8 cm off is brought to the host's place too (97)");
                        {  // 97: your cut and the friend's in the same frame
                            float m0 = *(float*)((char*)b + S.offMustard); bool dead0 = b->dead; b->dead = false;
                            char lh[32]; memcpy(lh, (char*)b + S.offLastHit, 32);
                            ei->based = true; ei->lastMustard = m0; ei->hitSeen = LastHitHash((Il2CppObject*)b); ei->pendingDmg = 0; ei->bleedUntil = 0; ei->bleedOwed = 0; ei->hitMine = 0;
                            *(float*)((char*)b + S.offMustard) = m0 - 3; uint64_t me0 = g_myEntity; if (!g_myEntity) g_myEntity = 77;
                            memcpy((char*)b + S.offLastHit + 4, &g_myEntity, 8); FLD(b, OFF_BODY_LASTHIT, float) = 3.25f;
                            const Fight fw = ei->fight; ei->fight = {};
                            ApplyDamage(ei, 1);
                            Check(fabsf(ei->pendingDmg - 3) < 0.01f && ei->hitMine > 0, "both cut one enemy at once: your cut is still told to the friend (97)");
                            const Fight& ft = ei->fight;
                            Check(getenv("FIGHTLOG_OFF") || (fabsf(ft.took[0] + ft.took[1] + ft.took[2] - 3) < 0.01f && ft.hits[0] + ft.hits[1] + ft.hits[2] == 1 && fabsf(ft.theirs - 1) < 0.01f && ft.heard == 1 && ft.other < 0.01f), "...and the log's sums have each of them once (3096)");
                            ei->fight = fw;
                            g_myEntity = me0; *(float*)((char*)b + S.offMustard) = m0; memcpy((char*)b + S.offLastHit, lh, 32); b->dead = dead0;
                        }
                        ei->diedAt = NowSec() - 20; ei->corpseLookAt = 0; ei->corpseMoveUntil = 0; ei->corpseLook = {w->links[0]->pos.x + 1, w->links[0]->pos.y, w->links[0]->pos.z};
                        bool moving = CorpseMoving(*ei, (Il2CppObject*)b, NowSec());
                        ei->corpseLookAt = 0; ei->corpseMoveUntil = 0; ei->corpseLook = w->links[0]->pos; ei->corpseSentAt = NowSec();  // a still one's place is said once a second: 124, below
                        Check(moving && !CorpseMoving(*ei, (Il2CppObject*)b, NowSec()), "the host: a long-dead enemy that moves is sent again, a still one isn't (bodies)");
                        {   // 124: its head was torn off and is kicked away by itself; a part that can't be pulled to its place
                            double t = NowSec(); uint64_t sv = ei->severed; ei->severed = 1 << 3; ei->corpseLookAt = 0; ei->corpseSentAt = t; for (int i = 0; i < 4; i++) ei->partLook[i] = w->links[i]->pos;
                            bool still = !CorpseMoving(*ei, (Il2CppObject*)b, t); ei->partLook[3].x += 0.5f; ei->corpseLookAt = 0;
                            Check(still && CorpseMoving(*ei, (Il2CppObject*)b, t), "...one torn apart is sent again when only its head moves (124, 1377)");
                            ei->severed = sv; ei->corpseMoveUntil = 0; ei->corpseLookAt = t; ei->corpseSentAt = t - 1.1;
                            Check(CorpseMoving(*ei, (Il2CppObject*)b, t) && !CorpseMoving(*ei, (Il2CppObject*)b, t + 0.1), "...and how one lies is said once a second (124, 1378)");
                            bool dead0 = b->dead; b->dead = true; Vec3 was[4]; g_myHandPos[0] = g_myHandPos[1] = {0, -1e6f, 0};
                            ei->bodyMineAt = ei->gripMineAt = ei->gripAt = 0; ei->bodyMine = false; ei->snapAt = ei->offSince = 0; ei->bodyHave = 15; ei->hostFlags = PF_DOWN;
                            for (int i = 0; i < 4; i++) was[i] = w->links[i]->pos, ei->bodyVel[i] = {0, 0, 0}, ei->bodyPose[i] = {was[i].x, was[i].y, was[i].z + (i == 3 ? 0.4f : 0), 0, 0, 0, 1};
                            for (double s = 0; s < 3.5; s += 0.1) { ei->bodyAt = t + s; DriveBody(*ei, (Il2CppObject*)b, t + s); if (s < 2.4 && w->links[3]->pos.z != was[3].z) ei->offSince = -1e9; }
                            Check(fabsf(w->links[3]->pos.z - was[3].z - 0.4f) < 0.001f && ei->offSince >= 0, "friend: a dead one's part 40 cm off that won't come by pulling is put there after 2.5 s (124, 1379)");
                            for (int i = 0; i < 4; i++) w->links[i]->pos = was[i]; b->dead = dead0;
                        }
                        *ei = keep; g_myHandPos[0] = hp0, g_myHandPos[1] = hp1;
                    }
                }
            }
            {  // 73: the joiner's blow leaves an enemy dizzy, staggered and stunned: the host's is too, and nothing comes back
                Enemy* w = enemyAt(host ? -6.f : -5.7f, host ? 2.f : 1.8f);
                if (!host && w && at(57, 18.5)) { Hit(*w, 1, g_ent); FLD(w->body, 0x170, float) = 50; FLD(w->body, 0x178, float) = 30; FLD(w->body, 0x180, float) = (float)NowSec() + 3; }
                if (host && w && at(58, 19.4)) {
                    float tr = FLD(w->body, 0x170, float), sg = FLD(w->body, 0x178, float), left = FLD(w->body, 0x180, float) - (float)NowSec();
                    printf("  (host's copy: dizzy %.0f, staggered %.0f, stunned %.1f s more)\n", tr, sg, left);
                    Check(fabsf(tr - 50) < 0.5f && fabsf(sg - 30) < 0.5f && left > 1.0f && left < 3.0f, "the friend's blow left an enemy dizzy, staggered and stunned: so is ours (73)");
                }
                if (!host && w && at(59, 19.0)) FLD(w->body, 0x170, float) = 10;  // it wears off here
                if (!host && w && done[59] && NowSec() - start > 19.85 && NowSec() - start < 19.95) {
                    static bool once = false; if (!once) { once = true; Check(fabsf(FLD(w->body, 0x170, float) - 10) < 0.5f, "...and what the host's copy got isn't sent back as a new blow (73)"); }
                }
            }
            {  // 84: the host's blade and club on an enemy sound from the same part here; nobody else's blows do
                Enemy* w = enemyAt(host ? 5.f : 5.3f, host ? 0.f : -0.2f); double t = NowSec() - start;
                static FObj *knife, *part[4], *deadPart;
                if (at(70, 14.3) && w) {
                    g_soundTest = true; g_audioObj = New("audio");
                    FX.tried = FX.soundOk = ME.ok = true; FX.Audio = (Il2CppClass*)kAudioT; FX.SoundParams = (Il2CppClass*)kParamsT; FX.ParamTuple = (Il2CppClass*)kTupleT;
                    FX.mPlay = MI(70); FX.mParamsCtor = MI(71); FX.mPsSetParam = MI(72); FX.offPsState = OFF_PS_STATE;
                    FX.spTransform = SP_T; FX.spWorld = SP_POS; FX.spSkip = SP_SKIP; FX.spDelay = SP_DELAY; FX.spNoReverb = SP_NOREV; FX.spGroup = SP_GROUP; FX.spInterval = SP_INT; FX.spExtra = SP_EX;
                    il2cpp_array_new = [](Il2CppClass*, size_t n) -> void* { char* a = (char*)calloc(1, 0x20 + 16 * n); *(uint64_t*)(a + 0x18) = n; return a; };
                    orig_PlaySound = [](Il2CppObject*, uint64_t, uint64_t, Il2CppObject*, const MethodInfo*) { return (Il2CppObject*)NewPlaying(); };
                    ME.body[2] = OFF_SND_LARGE; ME.body[3] = OFF_SND_MED; ME.offProfile = 0x60; ME.offStab = 0x38; ME.offSlash = 0x48;
                    auto guid = [](FObj* o, size_t off, uint64_t g) { FLD(o, off, uint64_t) = g; FLD(o, off + 8, uint64_t) = ~g; };
                    for (auto& e : g_fe) guid(e.body, OFF_SND_LARGE, G_LARGE), guid(e.body, OFF_SND_MED, G_MED), guid(e.body, OFF_SND_SEVER, G_SEVER);
                    FObj *blade = New("blade"), *prof = New("profile"); knife = New("knife"); guid(prof, 0x38, G_STAB); guid(prof, 0x48, G_SLASH);
                    FLD(blade, 0x60, FObj*) = prof; g_fakeComps[{knife, &kBladeType}] = {blade};
                    for (int i = 0; i < 4; i++) part[i] = w->links[i];
                    if (Enemy* d = enemyAt(host ? 10.f : 10.3f, host ? 3.f : 2.8f)) deadPart = d->links[1];
                }
                if (g_soundTest && w) {
                    NA.ok = true;
                    if (host && t < 14.7) g_held[1].vrb = (Il2CppObject*)knife;  // thrown then: its blade still counts a while
                    if (host) {
                        if (at(71, 14.6)) PlayOn(part[2], G_STAB, 1);                                 // the blade goes in
                        if (at(72, 14.8)) PlayOn(part[2], G_STAB, 0);                                 // and out
                        if (at(73, 14.9)) Hit(*w, 1, g_ent), PlayOn(part[1], G_MED);                  // a club
                        if (at(74, 15.5)) Hit(*w, 1, kEnemyEntity), PlayOn(part[3], G_MED);           // another Sosig's blow: both games play it
                        if (at(75, 16.0)) Hit(*w, 1, g_ent), PlayOn(part[1], G_SEVER), PlayOn(part[1], 0x77);  // torn off; speech
                        if (at(76, 16.6)) Hit(*w, 1, g_ent), PlayOn(part[0], G_LARGE);                // the friend's game played this one itself
                        if (at(77, 17.4)) for (int i = 0; i < 100; i++) PlayOn(part[2], G_SLASH);
                        if (Enemy* d = enemyAt(10, 3)) { if (at(78, 18.0)) Hit(*d, 500, g_ent); if (at(79, 18.7)) PlayOn(d->links[1], G_MED); }  // a club on a dead one
                    } else if (t > 16.1 && t < 16.7) PlayOn(part[0], G_LARGE);
                    MeleeSoundsFrame(NowSec());
                    FxSend();
                    NA.ok = false; g_held[1].vrb = nullptr;
                }
                if (at(80, host ? 19.9 : 19.4)) {
                    auto n = [&](uint64_t g, void* l) { int c = 0; for (auto& h : g_heard) c += h.g0 == g && (!l || h.t == l); return c; };
                    if (host) Check(g_soundTest && g_heard.empty(), "a blow that isn't the friend's own sounds here from this game only (84)");
                    else {
                        Check(g_soundTest && n(G_STAB, part[2]) == 2 && n(G_STAB, nullptr) == 2, "the friend's blade goes into an enemy and out: heard on the same part here, once each (84)");
                        Check(g_faded == 1, "...and the first of the two fades when it's out, as there (84)");
                        Check(n(G_MED, part[1]) == 1, "the friend clubs an enemy: heard on the same part here, once (84)");
                        Check(!n(G_MED, part[3]) && !n(G_SEVER, nullptr) && !n(0x77, nullptr), "...but not another Sosig's blow, a part torn off, or speech: this game plays those (84)");
                        Check(!n(G_LARGE, nullptr), "...and not one this game played itself just before (84)");
                        int many = n(G_SLASH, nullptr); printf("  (100 at once: %d heard)\n", many);
                        Check(many >= 25 && many <= 31, "a hundred melee sounds at once: 30 come through (84)");
                        Check(n(G_MED, deadPart) == 1, "a blow on one that's dead already is heard too (84)");
                    }
                }
            }
            // a standing enemy's head is knocked aside in the host's game: all four parts are the same here
            Enemy* st = enemyAt(host ? -6.f : -5.7f, host ? 2.f : 1.8f);
            if (host && at(6, 18.2) && st) st->links[3]->pos.x += 0.4f, st->links[0]->pos.z -= 0.2f;
            if (!host && at(7, 19.0)) {
                bool ok = st && !st->body->dead;
                for (int i = 0; i < 4 && ok; i++) {
                    Vec3 w = {-6.f + (i == 3 ? 0.4f : 0.f), 0.3f * i, 2.f - (i == 0 ? 0.2f : 0.f)}, q = st->links[i]->pos;
                    ok = fabsf(q.x - w.x) < 0.08f && fabsf(q.y - w.y) < 0.08f && fabsf(q.z - w.z) < 0.08f;
                    if (!ok) fprintf(stderr, "PARTS: link %d at (%.2f %.2f %.2f), host's (%.2f %.2f %.2f)\n", i, q.x, q.y, q.z, w.x, w.y, w.z);
                }
                Check(ok, "friend: a standing enemy's four parts are where the host's are (a punch moved them)");
            }
            // clothes put on and taken off while an enemy is hidden
            static FObj *hat, *boot, *rl;
            auto rendList = [&](std::vector<void*> v) { FLD(rl, 0x10, void*) = MkArray(v); FLD(rl, 0x18, int) = (int)v.size(); };
            if (!host && at(8, 18.6) && st) {
                hat = New("hat"); boot = New("boot"); FLD(boot, 0x20, bool) = true;  // the boot was hidden with it; the hat is new
                rl = New("renderers"); FLD(st->occ, 0x40, FObj*) = rl; rendList({hat, boot});
                FLD(st->occ, 0x20, uint16_t) = 1;  // decided: hidden
            }
            if (!host && at(9, 19.0) && hat) { Check(FLD(hat, 0x20, bool) && FLD(boot, 0x20, bool), "friend: clothes put on while an enemy is hidden are hidden with it"); rendList({hat}); }
            if (!host && at(10, 19.8) && hat) Check(!FLD(boot, 0x20, bool) && FLD(hat, 0x20, bool), "friend: what it took off while hidden doesn't stay invisible");
        } else
        if (part == "wounds") {  // 60, 90: the friend's game starts 5 s after the host's, whose enemies are wounded already
            double t = NowSec() - start + (host ? 0 : 5);  // the host's clock
            auto when = [&](int i, double s) { if (done[i] || t < s) return false; done[i] = true; return true; };
            auto en = [&](float x, float z) { return enemyAt(host ? x : x + 0.3f, host ? z : z - 0.2f); };
            auto infoOf = [&](Enemy* w) -> EnemyInfo* { for (auto& ei : g_enemies) if (w && ei.sosig == (Il2CppObject*)w->sosig) return &ei; return nullptr; };
            auto rendOf = [&](Enemy* w) { return (Il2CppObject*)FLD(w->sosig, 0x150, FObj*); };
            auto on = [&](Enemy* w, int i, float x, float y, float z) { Vec3 p = w->links[i]->pos; return Vec3{p.x + x, p.y + y, p.z + z}; };
            auto same = [](Vec3 p, float x, float y, float z) { return fabsf(p.x - x) < 2e-3f && fabsf(p.y - y) < 2e-3f && fabsf(p.z - z) < 2e-3f; };
            auto spotAt = [&](Enemy* w, int i, float x, float y, float z) { int n = 0; for (auto& d : g_drawnOn) n += w && !d.line && d.sosig == w->sosig && d.pa == i && same(d.a, x, y, z); return n; };
            auto shot = [&](Enemy* w, float amt) { static float k = 0; Hit(*w, amt, g_ent); FLD(w->body, OFF_BODY_LASTHIT, float) = amt + (k += 0.001f); };
            auto splashes = [&]() { int n = 0; for (auto& f : g_fe) for (auto* l : f.links) n += FLD(l, OFF_LINK_VFX + 12, int); return n; };
            static int c0 = 0, c1 = 0, c2 = 0; static GcHandle kept = 0; static uint32_t wasNet = 0; static FObj* rd2 = nullptr;
            if (when(90, 0)) g_cfg.syncLimbs = false, BL.ok = false;  // each game bends them its own way; blades: set by hand here
            if (host && when(91, 1.5)) { StartRun(OwnConfig()); Load(g_sceneDefs[1], 1, true); }
            if (host && when(92, 3.5)) {  // alone: one of its own, one the mod drew, and a cut
                Enemy* w = en(5, 0); Check(w != nullptr, "host: in a level, alone"); if (!w) _exit(1);
                NoteWound(rendOf(w), false, on(w, 1, 0.05f, 0, 0), 0.05f, {}, 0, 1, 1, 0);
                { Mirroring m; NoteWound(rendOf(w), false, on(w, 2, 0, 0, 0.06f), 0.05f, {}, 0, 1, 1, 0); }
                NoteWound(rendOf(w), true, on(w, 0, 0.04f, 0, 0), 0.02f, on(w, 3, 0, 0.02f, 0.04f), 0.02f, 1, 1, 0);
                en(-6, 2)->links[3]->pos.x += 0.25f;  // its head is bent another way than it will be in the friend's game
            }
            if (!host && when(93, 10.0)) {
                Enemy* w = en(5, 0); int cut = 0;
                for (auto& d : g_drawnOn) cut += w && d.line && d.sosig == w->sosig && d.pa == 0 && d.pb == 3 && same(d.a, 0.04f, 0, 0) && same(d.b, 0, 0.02f, 0.04f);
                printf("  (%zu wounds drawn for who came later)\n", g_drawnOn.size());
                Check(w && spotAt(w, 1, 0.05f, 0, 0) == 1 && spotAt(w, 2, 0, 0, 0.06f) == 1 && cut == 1 && g_drawnOn.size() == 3, "a friend who comes later sees every wound an enemy has, on the same body parts, once (60)");
                c0 = (int)g_drawnOn.size();
                EnemyInfo* o = infoOf(en(10, 3)); if (o) { wasNet = o->netId; o->netId = 0;  // a wound for one that isn't paired yet
                    Wr m; m.u32(g_enemyLevelKey); m.u32(wasNet); m.u8(0); m.u8(1 << 2); m.u8(1); m.u8(255); m.f(0.07f); m.f(0); m.f(0); m.f(0.05f); m.f(1); m.f(1); m.f(0); Rd r(m.s); OnWoundMsg(r); }
            }
            if (!host && when(94, 10.3)) { EnemyInfo* o = infoOf(en(10, 3)); Check((int)g_drawnOn.size() == c0, "a wound on an enemy that isn't paired yet isn't drawn on another"); if (o) o->netId = wasNet; }
            if (!host && when(95, 10.8)) { Check(spotAt(en(10, 3), 1, 0.07f, 0, 0) == 1, "...and is drawn once it's paired (60)"); c0 = (int)g_drawnOn.size(); }
            if (host && when(96, 10.9)) RestartStream("a test", false);
            if (host && when(97, 11.3)) TellEnemies(true);
            if (!host && when(98, 10.9)) { shot(en(0, 0), 500); }  // killed by the friend
            if (!host && when(99, 12.0)) Check((int)g_drawnOn.size() == c0, "the stream starting over, or everything told twice: no wound is drawn again (60)");
            // 97: the damage to one part adds up between both
            auto integ = [&](Enemy* w, int i) -> float& { return FLD(w->links[i], OFF_LINK_INTEG, float); };
            auto deep = [&](Enemy* w, int i) -> float& { return FLD(w->links[i], OFF_LINK_CUT, float); };
            auto near = [](float a, float b) { return fabsf(a - b) < 0.02f; };
            auto blow = [](Enemy* w, int i, const MethodInfo* how, float much) { Il2CppObject* x = nullptr; void* a[3] = {&much}; f_invoke(how, w->links[i], a, &x); };  // a hit here, the game's own
            if (host && when(120, 3.6)) { Enemy* w = en(5, 0); integ(w, 2) = 40; deep(w, 3) = 0.5f; shot(w, 1); }
            if (!host && when(121, 10.35)) { Enemy* w = en(5, 0); Check(near(integ(w, 2), 40) && near(deep(w, 3), 0.5f) && near(integ(w, 1), 100), "a friend who comes later: each part of an enemy has as much left as in the host's game (97)"); }
            if (host && when(122, 11.4)) { Enemy* w = en(5, 0); integ(w, 2) -= 10; shot(w, 1); }
            if (host && when(123, 11.47)) { Enemy* w = en(5, 0); integ(w, 0) -= 20; Hit(*w, 1, kEnemyEntity); }  // an enemy's hit
            if (host && when(124, 11.53)) integ(en(5, 0), 3) -= 20;                                             // nobody's: a force grenade, which goes off in both games
            if (!host && when(125, 11.2)) { Enemy* w = en(0, 0); integ(w, 3) -= 25; FLD(w->body, OFF_BODY_LASTHIT, float) += 7; memcpy((char*)w->body + OFF_BODY_LASTHIT + 4, &g_ent, 8); }  // a dead one, shot
            if (!host && when(126, 11.4)) integ(en(0, 0), 2) -= 15;                                            // ...and nobody's
            if (host && when(127, 11.8)) { Enemy *w = en(5, 0), *d = en(0, 0); Check(near(integ(w, 2), 30), "a hit of yours on one part comes off there once, nothing comes back (97)");
                Check(d->body->dead && near(integ(d, 3), 75) && near(integ(d, 2), 100), "the friend's shot at a dead one's part counts here too, what wasn't theirs doesn't (97)"); }
            if (!host && when(128, 11.8)) { Enemy* w = en(5, 0); Check(near(integ(w, 2), 30), "the friend's hit on one part counts on ours too (97)");
                Check(near(integ(w, 0), 100) && near(integ(w, 3), 100), "...but not what an enemy did, nor what both games do by themselves (97)"); }
            if (when(129, 11.85)) { Enemy* w = en(5, 0); blow(w, 1, S.mPartHurt, 60); shot(w, 1); }  // both at the same moment
            if (when(130, 12.38)) { Enemy* w = en(5, 0); printf("  (97: that part has %.2f left, burst %d times)\n", integ(w, 1), w->links[1]->exploded);
                Check(w->links[1]->exploded == 1 && w->body->dead, "each took 60 % of what one part has, at the same moment: it bursts in both games, once (97)"); }
            if (when(131, 16.9)) { Enemy* w = en(-6, 2); infoOf(w)->bladeAt = NowSec(); blow(w, 1, S.mPartCut, 0.6f); }
            if (when(132, 17.6)) { Enemy* w = en(-6, 2); printf("  (97: sawed through %d times, %.2f)\n", w->links[1]->severed, deep(w, 1)); Check(w->links[1]->severed == 1, "both sawed 60 % through the same part: it comes off in both games, once (97)"); }
            if (host && when(133, 16.8)) {  // told how it stands with a hit of the last moment not flushed yet
                EnemyInfo* v = infoOf(en(0, 8)); size_t n0 = E.outbox.size(); v->pendingDmg = 3; v->sharedDmg += 3; uint32_t last = n0 ? E.outbox.back().seq : 0;
                TellState(*v); g_lastEnemyFlush = 0; FlushEnemyEvents(); float sum = 0; for (auto& x : E.outbox) if ((int32_t)(x.seq - last) > 0 && x.type == EV_SOSIG_DMG && x.a == v->netId) sum += x.f[0];
                Check(n0 <= E.outbox.size() && near(sum, v->sharedDmg), "how an enemy stands is told with the last hit in it, and that hit not once more");
            }
            // the friend cuts and clubs the dead one: nothing on it says whose hit that was
            if (host && when(110, 12.4)) c0 = splashes();
            if (host && when(111, 14.45)) {  // 97: their wounds on it splash, though a dead one loses no mustard
                Enemy* w = en(0, 0); int n = splashes() - c0; printf("  (%d splashes on the dead one)\n", n);
                Vec3 v = FLD(w->links[1], OFF_LINK_VFX, Vec3), p = w->links[1]->pos; printf("  (splash %.2f from the part)\n", v.x - p.x);
                Check(FLD(w->links[1], OFF_LINK_VFX + 12, int) >= 1 && fabsf(v.x - p.x - 0.06f) < 0.1f, "the friend cuts a dead enemy: mustard splashes here where the blade is (97)");
                Check(FLD(w->links[2], OFF_LINK_VFX + 12, int) >= 1, "...and at the blow of their club (97)");
                Check(n == 2, "...one splash each, none for what wasn't theirs");
                WoundOut o; EnemyInfo* ei = infoOf(w); o.net = ei->netId; o.link = o.linkB = 1; o.a = {0.05f, 0, 0}; o.b = {0, 0, 0.05f}; c1 = splashes(); int bled = g_bledAt;
                auto one = [&](EnemyInfo* e, int kind, bool line, float dmg, float deform) { e->splashAt = 0; o.net = e->netId; o.kind = (uint8_t)kind; o.line = line; o.dmg = dmg; o.deform = deform; int was = splashes(); WoundSplash(o); return splashes() - was; };
                Check(!one(ei, 2, false, 1, 1) && !one(ei, 1, false, 1, 1) && !one(ei, 3, true, 0.5f, 0.5f), "...a shot's wound, also one near their hand or their blade: the game's own splash, no second (97)");
                Check(!one(ei, 2, false, 0, 0.1f) && one(ei, 2, false, 0, 0.5f) == 1, "...a tap too weak to splash in their game doesn't here either (97)");
                Check(g_bledAt == bled, "...and a dead one doesn't bleed on");
                EnemyInfo* live = infoOf(en(10, 3)); live->hitMine = 0;
                Check(one(live, 3, true, 0.2f, 0.1f) == 1 && g_bledAt == bled + 1, "a living one the friend cuts bleeds here where the cut is (60)");
                WoundSplash(o); Check(splashes() == c1 + 2, "...at most 4 splashes a second on one"); live->splashAt = 0; c1 = 0; c0 = 0;
                {   // 60, 90: mustard that never stopped
                    EnemyInfo k = *live; memset(k.cutHeard, 0, sizeof(k.cutHeard)); memset(k.cutSplash, 0, sizeof(k.cutSplash)); double t = 1e6; int n = 0;
                    auto cut = [&](float x, double dt) { t += dt; bool s = CutSplashes(k, 1, {x, 0, 0.05f}, t); if (s) k.cutSplash[1] = {x, 0, 0.05f}; n += s; };
                    for (int i = 0; i < 1000; i++) cut(0.1f + 0.004f * (i % 5), 0.02); int still = n;
                    n = 0; for (int i = 0; i < 100; i++) cut(0.1f + 0.002f * i, 0.02); int slice = n;
                    n = 0; cut(0.5f, 1); cut(0.503f, 1); cut(0.503f, 1); int rest = n; n = 0; cut(0.53f, 0.5); cut(0.5f, 0.5); int again = n;
                    printf("  (a blade 20 s in one place: %d splashes; cutting 20 cm on: %d; at rest: %d; twice more: %d)\n", still, slice, rest, again);
                    Check(still == 1, "a blade left in an enemy splashes as it goes in, not as long as it's there (60, 90)");
                    Check(slice >= 4 && slice <= 5 && rest == 1 && again == 2, "...cutting on it splashes on, and so does each new stab (97)");
                    FObj* lb = (FObj*)SosigBodyOf(live->sosig); FLD(lb, 0x160, float) = 3; memset(live->cutHeard, 0, sizeof(live->cutHeard));
                    Check(one(live, 3, true, 0.2f, 0.1f) == 1 && FLD(lb, 0x160, float) == 3, "...and doesn't make it bleed longer (60)"); live->splashAt = 0;
                    // both hit one enemy: each game's bleeding, 10 a second, told to the other 0.15 s later
                    EnemyInfo p[2] = {k, k}; float r[2] = {10, 0}; std::vector<float> said[2]; for (auto& x : p) x.bleedTold = x.bleedSent = 0, x.bleedSentAt = x.bleedMostAt = 0, x.bleedUntil = 0; float up = 0; t = 1e6;
                    for (int i = 0; i < 100; i++, t += 0.1) {
                        if (i == 40) r[1] += 6;  // a new wound by the second
                        for (int g = 0; g < 2; g++) { BleedSaid(p[g], r[g], t); said[g].push_back(r[g]); }
                        for (int g = 0; g < 2; g++) if (i >= 2) { float b = said[!g][(size_t)i - 2]; if (b > 0 && BleedCounts(p[g], b, t) && r[g] < b) r[g] = b; if (b > 0) p[g].bleedUntil = t + 1; }
                        if (i == 44) up = r[0];
                        for (float& x : r) x *= 0.95f;
                    }
                    printf("  (both at one enemy: after the new wound %.1f, 6 s later %.2f and %.2f)\n", up, r[0], r[1]);
                    Check(up > 5 && r[0] < 1 && r[1] < 1, "both hit one enemy: its bleeding wears off, a new wound counts for both (60, 90)");
                }
                // a knife thrown into a dead one: nobody holds it
                WoundOut t; t.line = true; t.dmg = 0.2f; t.deform = 0.1f; t.at = NowSec(); ei->bladeAt = ei->hitMine = -1e9; g_rideBodies.clear(); bool before = WoundYours(t, ei, NowSec()) == 1;
                g_rideBodies.push_back({(Il2CppObject*)FLD(w->links[1], 0x58, FObj*), {5, {}}}); Check(!before && WoundYours(t, ei, NowSec()) == 1 && t.kind == 3, "a knife you threw into a dead enemy: its wound is yours (97)"); g_rideBodies.clear();
            }
            if (!host && when(100, 12.4)) { Enemy* w = en(0, 0); Check(w && w->body->dead, "friend: it's dead"); g_cutBodies = {(Il2CppObject*)FLD(w->links[1], 0x58, FObj*)}; }
            if (!host && when(101, 12.55)) { Enemy* w = en(0, 0); NoteWound(rendOf(w), true, on(w, 1, 0.06f, 0, 0), 0.02f, on(w, 1, 0.06f, 0, 0.05f), 0.02f, 0.2f, 0.1f, 0); }
            if (!host && when(102, 12.9)) { g_cutBodies.clear(); g_myHandPos[1] = on(en(0, 0), 2, 0.1f, 0, 0); }  // a fast hand
            if (!host && done[102] && !done[103] && NowSec() - g_handFast[1] < 0.1) { done[103] = true; Enemy* w = en(0, 0); NoteWound(rendOf(w), false, on(w, 2, 0.05f, 0, 0), 0.05f, {}, 0, 0, 1, 0); }
            if (!host && when(104, 13.4)) { g_myHandPos[1] = {0, 50, 0}; Enemy* w = en(0, 0); NoteWound(rendOf(w), false, on(w, 3, 0, 0, 0.05f), 0.05f, {}, 0, 1, 1, 0); }  // nobody's
            if (host && when(103, 14.4)) {
                Enemy* w = en(0, 0); int cut = 0; for (auto& d : g_drawnOn) cut += w && d.line && d.sosig == w->sosig && d.pa == 1 && same(d.a, 0.06f, 0, 0) && same(d.b, 0.06f, 0, 0.05f);
                Check(cut == 1, "the friend cuts into a dead enemy: the cut shows here too (60)");
                Check(spotAt(w, 2, 0.05f, 0, 0) == 1, "...and the dent of their club on it (60)");
                Check(spotAt(w, 3, 0, 0, 0.05f) == 0, "...but not a wound that wasn't their doing");
            }
            // a cut from one body part to another, one of them bent another way there; then a part comes off
            if (!host && when(105, 14.5)) {
                Enemy *w = en(-6, 2), *v = en(0, 8); infoOf(w)->hitMine = infoOf(v)->hitMine = NowSec();
                NoteWound(rendOf(w), true, on(w, 2, 0.02f, 0, 0), 0.02f, on(w, 3, 0, 0, 0.03f), 0.02f, 1, 1, 0);
                NoteWound(rendOf(v), false, on(v, 1, 0.05f, 0, 0), 0.05f, {}, 0, 1, 1, 0);
                NoteWound((Il2CppObject*)New("mirror"), false, {0, 1, 0}, 0.05f, {}, 0, 1, 1, 0);  // our own body's: on no enemy
            }
            if (when(106, 15.1)) { Enemy* v = en(0, 8); rd2 = New("rend"); rd2->pos = v->core->pos; g_fakeComps[{v->sosig, &kRendType}] = {FLD(v->sosig, 0x150, FObj*), rd2}; if (!host) f_sever((Il2CppObject*)v->links[3], nullptr); }
            if (!host && when(107, 15.8)) { Enemy* v = en(0, 8); infoOf(v)->hitMine = NowSec(); NoteWound((Il2CppObject*)rd2, false, on(v, 2, 0.05f, 0, 0), 0.05f, {}, 0, 1, 1, 0); }
            if (host && when(107, 16.6)) {
                Enemy *w = en(-6, 2), *v = en(0, 8); bool ends = false, onNew = false;
                for (auto& d : g_drawnOn) ends |= w && d.line && d.sosig == w->sosig && d.pa == 2 && d.pb == 3 && same(d.a, 0.02f, 0, 0) && same(d.b, 0, 0, 0.03f), onNew |= d.rend == rd2 && d.pa == 2 && same(d.a, 0.05f, 0, 0);
                Check(ends, "a cut across two body parts: each end is on its part here, though they're bent another way (60)");
                Check(v && v->links[3]->severed == 1 && onNew, "a wound on an enemy that lost a part is still drawn, on its new look (60)");
            }
            if (!host && when(108, 16.6)) {  // what a player's own mirror body draws doesn't make the mod look everybody up again
                FObj* me = New("mirror"); EnemyInfo* o = infoOf(en(5, 0)); auto draw = [&]() { NoteWound((Il2CppObject*)me, false, {0, 1, 0}, 0.05f, {}, 0, 1, 1, 0); };
                draw(); WoundRenderers(*o); kept = o->rends; for (double& u : g_handFast) u = -1e9; usleep(520000); draw();
                Check(kept && o->rends == kept, "a wound of your own isn't looked for on every enemy again and again (60)");
                Check(g_climbs > 0 || TEST_SWITCH("CLIMB_OFF"), "a wound's enemy is found by what its renderer hangs on");
                printf("  (sent: %d shots, %d blunt, %d blade, %d other, %d on dead ones; %d not ours, %d of them on dead ones)\n", g_wc.sent[1], g_wc.sent[2], g_wc.sent[3], g_wc.sent[0], g_wc.sentDead, g_wc.notYours, g_wc.notYoursDead);
                Check(g_wc.sent[1] == 2 && g_wc.sent[2] == 1 && g_wc.sent[3] == 1 && g_wc.sent[0] == 1 && g_wc.sentDead == 2 && g_wc.notYours == 1 && g_wc.notYoursDead == 1, "the counts for the log: shots, blunt, blade, and what wasn't sent");
                {   // 132: a cut through a part, the blade's base half a metre off, nearest to another one: told from the part it's in
                    Enemy* v = en(5, 0); EnemyInfo* vi = infoOf(v); const Vec3 p = v->links[1]->pos; auto put = v->links[2]->pos; v->links[2]->pos = {p.x + 0.5f, p.y + 0.3f, p.z};
                    FlushWoundLine(); WoundLevel(); g_woundLineOn = false; NoteWound(rendOf(v), true, {p.x + 0.55f, p.y, p.z}, 0.05f, {p.x - 0.1f, p.y, p.z}, 0.05f, 0.2f, 0.1f, 0);
                    Check(vi && g_woundLineOn && g_woundLine.link == 1 && g_woundLine.linkB == 1 && same(g_woundLine.a, 0.55f, 0, 0) && same(g_woundLine.b, -0.1f, 0, 0), "3330, 132: a cut whose blade comes from half a metre off is told from the part it's in, both ends");
                    v->links[2]->pos = put; g_woundLineOn = false;
                    // ...and a hole of theirs beside the skin is put on it, one on it stays
                    WD.offSkel = 0x188; FLD(rendOf(v), 0x188, FObj*) = New("skeleton"); WD.mSkin = MI(f_skinPoint); g_skinAt = {p.x + 0.15f, p.y, p.z};
                    WoundOut o; o.net = vi ? vi->netId : 0; o.link = 1; o.kind = 1; o.a = {0.2f, 0, 0}; o.ra = 0.06f; o.dmg = o.deform = 1;
                    g_drawnOn.clear(); DrawWound(o, g_enemyLevelKey, false); const bool put_ = g_drawnOn.size() == 1 && same(g_drawnOn[0].a, 0.15f, 0, 0); o.a = {0.16f, 0, 0}; g_drawnOn.clear(); DrawWound(o, g_enemyLevelKey, false);
                    Check(put_ && g_drawnOn.size() == 1 && same(g_drawnOn[0].a, 0.16f, 0, 0), "3331, 132: their hole 5 cm beside the skin is drawn on it, one that's on it stays where it is"); WD.mSkin = nullptr; g_drawnOn.clear();
                }
                g_wc.since = NowSec() - 61; WoundCounts(NowSec()); WoundCounts(NowSec());
                Check(g_wcLines == 1 && !g_wc.sent[1], "...said once a minute, then from zero");
            }
            // 90: the host's shot splashes by itself here (its harmless copy); the mod splashes for hands and blades
            if (!host && when(109, 17.3)) c0 = splashes();
            if (host && when(109, 17.6)) shot(en(10, 3), 2);
            // 124: the dead one takes itself away in the host's game: two parts seen going, the other two never
            if (host && when(113, 17.7)) { Enemy* w = en(0, 0); S.offDespawning = 0x18d; FLD(w->body, 0x18d, bool) = true; }
            if (host && when(114, 18.1)) { Enemy* w = en(0, 0); FObj* s = w->sosig; f_explode((Il2CppObject*)w->links[0], 1, nullptr), f_explode((Il2CppObject*)w->links[3], 1, nullptr);
                for (size_t i = 0; i < g_fe.size(); i++) if (g_fe[i].sosig == s) { s->cached = nullptr; g_fe.erase(g_fe.begin() + (long)i); SetList(); break; } }
            if (!host && when(115, 19.2)) { Enemy* w = en(0, 0); int gone = 0; for (auto* l : w->links) gone += l->exploded == 1; printf("  (%d of 4 parts went here too)\n", gone); Check(gone == 4, "3332, 124: a dead one took itself away in the host's game: all of its parts go here too, once, not some of them seconds later"); }
            static double step = 0; static int cuts = 0;
            if (!host && t > 18.1 && !c1) { c1 = 1 + splashes() - c0; Check(c1 == 2, "the friend's shot whose copy didn't hit ours here: the mod's splash shows, once (100)"); c0 = splashes(); }
            if (host && t > 18.2 && !step) { Vec3 c = en(10, 3)->core->pos; g_myHandPos[1] = {c.x + 0.1f, c.y + 0.2f, c.z}; step = NowSec(); }
            if (host && step && cuts == 0 && NowSec() - g_handFast[1] < 0.1) { cuts = 1; shot(en(10, 3), 2); }
            if (!host && t > 18.9 && !c2) { c2 = 1 + splashes() - c0; Check(c2 == 2, "the friend's fist or club: one splash (90)"); c0 = splashes(); }
            if (host && t > 19.0 && cuts == 1) { cuts = 2; g_cutBodies = {(Il2CppObject*)FLD(en(10, 3)->links[1], 0x58, FObj*)}; step = NowSec() + 0.1; }
            if (host && cuts >= 2 && cuts < 7 && NowSec() > step) { cuts++; step = NowSec() + 0.09; shot(en(10, 3), 1); }  // a blade saws: 5 hits in 0.4 s
            static bool sawn = false, left = false;
            if (!host && t > 20.1 && !sawn) { sawn = true; int n = splashes() - c0; printf("  (sawing: %d splashes)\n", n); Check(n >= 1 && n <= 2, "the friend's blade saws: a splash now and then, not at every stroke (90)"); c0 = splashes();
                Enemy* w = en(10, 3); g_hitSplashes.push_back({g_enemyLevelKey + 1, infoOf(w)->netId, 1, {0, 0, 0}, {0, 1, 0}, 1, NowSec(), NowSec() + 0.1}); }
            if (!host && t > 20.5 && !left) { left = true; Check(splashes() == c0 && g_hitSplashes.empty(), "a splash that was due in the last level doesn't play in this one (90)"); }
        } else
        if (part == "menus") {
            double t = NowSec() - start;
            if (t < 15.3) MenusStep(host, t, done);
            else RangesStep(host, t - 15.3, done);
        } else
        if (part == "choice") ChoiceStep(host, at);
        else if (part == "mid") MidStep(host, at);
        else if (part == "crowd") CrowdStep(host, at);
        else if (part == "crowdquit") CrowdQuitStep(host, at);
        else if (part == "crowdlate") CrowdLateStep(host, at);
        else if (part == "crowdfar") CrowdFarStep(host, at, NowSec() - start);
        else if (part == "return" || part == "return2") ReturnStep(host, part == "return2", at);
        else
        if (part == "wait") {  // L1, RUNCHOICE_OFF: whoever dies waits in the Hub and is fetched at the next level
            auto again = [&]() { StartRun(FLD(g_run, 0x10, void*)); Load(g_sceneDefs[1], 0, false); };
            auto in = [&](int stage) { return g_fac && FLD(g_fac, OFF_FAC_STATE, int) == 1 && !g_loadingDef && g_levelSeedNow == (uint32_t)RunSeed() * 10 + stage && FLD(g_run, 0x34, int) == stage; };
            auto hub = [&]() { return g_scene == 1 && !g_fac && !g_loadingDef; };
            if (host) {
                if (at(0, 1.5)) { StartRun(OwnConfig()); Load(g_sceneDefs[1], 1, true); }
                if (at(1, 9.0)) Check(in(0) && !FLD(g_me, 0x20, bool) && FriendDownHere(), "2410: the friend died: the host plays on");
                if (at(2, 9.1)) Leave(false, LevelOf(0, 1));
                if (at(3, 11.5)) ButtonContinue();
                if (at(4, 16.0)) { Check(in(1) && !FriendDownHere(), "2411: in the next level, and the friend is back"); Die(); }
                if (at(5, 20.0)) { Check(hub() && DeadWaiting() && DeadHoldsLever(), "2412: now the host died: they wait in the Hub, the lever stays in"); Check(g_keepState == 0 && g_keepHealth == 0, "2413: ...with full health and nothing carried"); }
                if (at(6, 20.2)) { StartRun(OwnConfig()); Load(g_sceneDefs[1], 0, false); }  // something of their own meanwhile
                if (at(7, 27.5)) { Check(in(2) && g_runsSet == 1 && !g_dead.me.down && g_dead.gear == false, "2414: ...fetched out of it, into the run they died in, at the next level"); Check(g_xpGot == 120, "2415: the experience of that level came to the host's save, once"); Die(); }
                if (at(8, 31.5)) Check(g_board != nullptr && !DeadWaiting(), "2416: both died at once: the run is over for both (host)");
                if (at(9, 32.0)) again();
                if (at(10, 36.0)) Check(in(0), "2417: started over: a new run");
                if (at(11, 40.0)) Die();
                if (at(12, 44.5)) Check(g_board != nullptr, "2418: the last one alive died: the scoreboard");
            } else {
                if (at(1, 5.0)) { Check(in(0), "2420: in the host's run"); Die(); }
                if (at(2, 8.7)) { Check(hub() && DeadWaiting(), "2421: dead: in the Hub, waiting, while the host plays on"); Check(!JoinFriendInstead(g_here), "2422: ...and no way back into that level"); }
                if (at(3, 15.7)) Check(in(1) && g_runsSet == 1 && g_keepState == 0 && g_keepHealth == 0, "2423: fetched at the next level: full health, nothing carried");
                {   // 37: from the moment the host is down
                    static double down = 0; const bool was = getenv("HOSTOUT_OFF"); int led = 0, there = 0;
                    if (!down && in(1) && g_here.state == 1 && FriendDownHere()) down = NowSec();
                    for (auto& wi : g_weenies) led += !wi.gone && wi.follower, there += !wi.gone;
                    if (down && NowSec() - down > 0.3 && at(168, 0)) {
                        printf("  (%.2f s after the host died: %d of %d Weenies hang on the host's word, reinforcements %s)\n", NowSec() - down, led, there, g_w.held ? "held back" : "free");
                        Check(there == 3 && (was ? led == 3 : !led && !g_w.held), was ? "3352: (HOSTOUT_OFF) the Weenies hang there" : "3352: the host died: the Weenies fly by your game at once, and an alarm brings enemies again (37)");
                    }
                }
                if (at(4, 19.7)) { Check(in(1) && FriendDownHere() && g_here.state == 1, "2424: the host died: the friend plays on"); Check(done[168], "3353: ...that was looked at"); }
                if (at(5, 20.9)) Leave(false, LevelOf(0, 2));
                if (at(6, 22.6)) { EC.swapped = EC.live = true; hk_AwardXp(120, nullptr); EC.swapped = EC.live = false; ButtonContinue(); }
                if (at(7, 27.2)) { Check(in(2), "2425: in the third level, with the host"); Die(); }
                if (at(8, 31.2)) Check(g_board != nullptr, "2426: both died at once: the run is over for both (friend)");
                if (at(9, 35.7)) Check(in(0), "2427: started over: along with the host");
                if (at(10, 36.2)) Die();
                if (at(11, 39.6)) Check(hub() && DeadWaiting(), "2428: waiting again");
                if (at(12, 44.2)) Check(hub() && !DeadWaiting() && !DeadHoldsLever(), "2429: nobody is left in the run: free to start one");
            }
        } else
        if (part == "death") {  // one dies: both do; one starts over or goes to the Hub: both do
            // like the game: only a load the board knows of stops the button, FacilityScoreboard.ButtonRestartRun
            auto again = [&]() { if (g_board && FLD(g_board, OFF_BOARD_TASK, void*)) { fprintf(stderr, "(the button does nothing: following already)\n"); return; } StartRun(FLD(g_run, 0x10, void*)); Load(g_sceneDefs[1], 0, false); };  // the scoreboard's "start over"
            static int first = 0;
            // both pressed at once: whose run it is depends on who heard of whom first; it has to be the same one
            auto together = [&]() { int s = RunSeed(); fprintf(stderr, "(both started over: seed %d here, %d there)\n", s, (int)g_remote.runSeed);
                return g_fac && FLD(g_fac, OFF_FAC_STATE, int) == 1 && s > 5004 && s == (int)g_remote.runSeed && g_levelSeedNow == (uint32_t)s * 10 && FLD(g_run, 0x34, int) == 0; };
            auto fresh = [&](int seed) { return g_fac && FLD(g_fac, OFF_FAC_STATE, int) == 1 && RunSeed() == seed && g_levelSeedNow == (uint32_t)seed * 10 && FLD(g_run, 0x34, int) == 0; };
            if (host) {
                if (at(20, 0.9)) Menu(true);
                if (at(21, 1.2)) { Check(!g_frozen, "host: paused alone, time goes on"); Menu(false); }
                if (at(22, 26.0)) Menu(true);
                if (at(23, 27.0)) Check(g_frozen, "host: both paused, time stands still");
                if (at(24, 27.8)) { Check(!g_frozen, "host: the friend closed the menu, time goes on"); Menu(false); }
                if (at(0, 1.5)) { StartRun(OwnConfig()); Load(g_sceneDefs[1], 1, true); }
                if (at(1, 3.5)) Leave(false, LevelOf(0, 1));
                if (at(2, 6.5)) ButtonContinue();
                if (at(3, 8.5)) { Check(g_levelSeedNow == 50011, "host: in the second level"); FLD(g_door, OFF_DOOR_OPEN, bool) = true; Hit(*enemyAt(0, 0), 500, g_ent); }
                if (at(4, 12.0)) Check(g_board != nullptr, "host: the friend died, so the host is at the scoreboard too");
                if (at(5, 17.0)) { Check(fresh(9001), "host: the friend started over: in their new run, at its first level"); Check(g_visited.size() == 6, "host: went there once"); Die(); }
                if (at(6, 21.0)) again();
                if (at(7, 24.5)) { Check(fresh(5003), "host died and started over: a new run from the first level"); Die(); }
                if (at(8, 28.5)) Load(g_sceneDefs[0], 2, true);  // "return to Hub"
                if (at(9, 32.5)) Check(g_scene == 1 && g_visited.back() == "hub", "host: back in the Hub");
                if (at(10, 33.0)) { StartRun(OwnConfig()); Load(g_sceneDefs[1], 1, true); }
                if (at(11, 37.0)) Die();
                if (at(12, 41.0)) again();  // both press it at the same moment
                if (at(13, 46.5)) Check(together(), "both started over at once: the same new run for both (host)");
            } else {
                if (at(22, 26.0)) Menu(true);
                if (at(23, 27.0)) { Check(g_frozen, "friend: both paused, time stands still"); Menu(false); }
                if (at(0, 9.5)) { Check(g_fac && g_levelSeedNow == 50011 && enemyAt(0, 0)->body->dead, "friend: in the second level"); Die(); }
                if (at(24, 7.6) && !g_fe.empty()) { g_inRooms = 0; g_roomLooks = 0; for (auto& e : g_fe) FLD(e.occ, 0x20, uint16_t) = 1, FLD(e.occ, 0x33, bool) = true; }  // hidden, in no room
                if (at(25, 8.7)) {
                    bool all = !g_fe.empty(); for (auto& e : g_fe) all &= !FLD(e.occ, 0x60, bool) && !FLD(e.occ, 0x33, bool) && FLD(e.occ, 0x30, bool);
                    Check(all && g_roomLooks < 60, "friend: enemies hidden in no room are shown, without looking all the time"); g_inRooms = 2;
                    Check(!AtScoreboard(), "friend: in a level the other is shown");
                }
                if (at(27, 9.0)) {  // the host's head is at the middle of the level: all are near it
                    bool all = !g_fe.empty(); for (auto& e : g_fe) all &= FLD(e.occ, 0x34, float) > NowSec() - 1.0;
                    Check(all, "friend: enemies near the host count as just seen here (they keep moving out of sight)");
                }
                if (at(26, 9.4)) { bool all = !g_fe.empty(); for (auto& e : g_fe) all &= FLD(e.occ, 0x60, bool); Check(all, "friend: back in a room, the game hides and shows them itself"); }
                if (at(1, 13.5)) { Check(g_board != nullptr, "friend: dead, at the scoreboard"); Check(AtScoreboard(), "friend: the other isn't shown at the scoreboard"); first = (int)g_visited.size(); g_startedRuns = 0; again(); }
                if (at(2, 16.6)) {
                    Check(fresh(9001) && (int)g_visited.size() == first + 1, "friend started over: a new run from the first level, once");
                    Check(!FLD(g_door, OFF_DOOR_OPEN, bool) && enemyAt(0, 0) && !enemyAt(0, 0)->body->dead, "friend: nothing of the old run is left (doors, dead enemies)");
                    int m = 0; for (auto& e : g_enemies) m += e.netId != 0; Check(m == 5 && g_fe.size() == 5, "friend: all five enemies are the host's");
                }
                if (at(3, 20.2)) Check(g_board != nullptr, "friend: the host died, so the friend is at the scoreboard too");
                if (at(4, 24.2)) Check(fresh(5003), "friend: in the host's new run, at its first level");
                if (at(5, 28.2)) Check(g_board != nullptr, "friend: at the scoreboard with the host again");
                if (at(6, 32.2)) Check(g_scene == 1, "friend: went back to the Hub with the host");
                if (at(7, 36.5)) Check(fresh(5004), "friend: and into the next run from there");
                if (at(8, 40.7)) again();
                if (at(9, 46.2)) Check(together(), "both started over at once: the same new run for both (friend)");
            }
        } else
        if (host) {
            if (at(0, 1.5)) { StartRun(OwnConfig()); Load(g_sceneDefs[1], 1, true); }
            if (at(108, 3.93)) g_myHandPos[1] = {10.1f, 1.2f, 3.f};  // by hand: a shot of theirs shows the game's own splash, 90
            if (at(109, 4.4)) g_myHandPos[1] = {0, 50, 0};
            if (at(1, 4.0)) {
                Check(g_enemies.size() == 5, "host: five enemies numbered");
                Hit(*enemyAt(10, 3), 30, g_ent); Hit(*enemyAt(10, 3), 15, g_ent);  // mine: shared
                Hit(*enemyAt(0, 8), 20, kEnemyEntity);                              // an enemy's: not shared
            }
            if (at(50, 5.2)) { FLD(enemyAt(5, 0)->body, 0x110, float) = 6; Hit(*enemyAt(5, 0), 10, g_ent); }  // 60: shot, bleeds
            if (at(51, 5.6)) Hit(*enemyAt(5, 0), 4, g_ent);                    // what bleeding took (the game: OnUpdate)
            if (at(52, 5.8)) FLD(enemyAt(5, 0)->body, 0x110, float) = 0;      // stopped
            if (at(53, 7.4)) Check(FLD(enemyAt(5, 0)->body, OFF_BODY_MUSTARD, float) == 86, "host: the enemy that bled lost what it lost here, nothing came back (60)");
            if (at(20, 5.0)) { FLD(FLD(g_door, OFF_DOOR_COIN, FObj*), OFF_COIN_UNL, bool) = true; FLD(g_door, OFF_DOOR_OPEN, bool) = true; }
            if (at(27, 7.6)) Check(FLD(g_door, OFF_DOOR_OPEN, bool), "host: the door it opened stays open, though the friend's game shut it by itself");
            if (at(24, 8.1)) Check(LasAt(0, 0) >= 0.75f && LasAt(0, 0) <= 0.95f && LasAt(1, 0) < 0.4f && LasAt(1, 1) < 0.4f, "host: its wandering lasers count; those only the friend's game runs are the friend's");
            if (at(21, 8.0)) { Check(FLD(g_sec, OFF_SEC_ACTIVE, bool) && FLD(g_sec, OFF_SEC_WHERE + 4, float) == 4.5f && g_alerts == 1, "host: the friend tripped a laser: the alarm goes off here too, once"); Check(g_breaks == 1, "host: what the friend broke is broken here"); Check(FLD(g_extr, OFF_EXTR_CAN, bool) && FLD(g_sec, OFF_SEC_DISP, bool), "host: its own reinforcements stay on"); FLD(g_sec, OFF_SEC_ACTIVE, bool) = false; }
            if (at(120, 5.9)) { Enemy* f = enemyAt(-6, 2); float far = 0; for (int i = 0; i < 4; i++) far = fmaxf(far, sqrtf(Dist2(f->links[i]->pos, {-6 + 0.3f * i, 0.1f, 2.6f}))); printf("  (the one the friend killed lies %.2f m from where it fell in their game)\n", far); Check(f->body->dead && far < 0.1f, "3163: host: one the friend killed falls here as it did there (155)"); }
            if (at(25, 7.0)) { Enemy* f = enemyAt(-6, 2); for (int i = 0; i < 4; i++) f->links[i]->pos = {-6 + 0.3f * i, 0.1f, 3}; }  // ...and is moved here once nobody is at it
            if (at(2, 5.0)) AddEnemy(Prof("SProfile_Boss"), {20, 0, 20}, 1);       // reinforcements, only here
            if (at(8, 10.0)) { AddEnemy(Prof("SProfile_Boss"), {25, 0, -20}, 0); FLD(enemyAt(10, 3)->brain, OFF_BRAIN_THREAT, uint64_t) = g_ent; FLD(enemyAt(10, 3)->brain, OFF_BRAIN_THREAT + 0x18, bool) = true; for (auto& e : g_fe) FLD(e.nav, OFF_NAV_YAW, float) = 90; }
            if (at(9, 12.3)) { Il2CppObject* x = nullptr; void* a[1] = {enemyAt(25, -20)->sosig}; f_invoke(S.mDestroySosig, g_mgr, a, &x); }
            static float punched = 0; if (NowSec() - start < 10.6 && enemyAt(0, 8)) punched = fmaxf(punched, VelOf(enemyAt(0, 8), 1).x);
            if (at(28, 10.6)) { printf("  (punched: %.2f at the most, %.2f now)\n", punched, VelOf(enemyAt(0, 8), 1).x); Check(punched > 2.9f && punched < 5.f, "host: the enemy the friend punched is pushed here too, once"); Check(FLD(enemyAt(0, 8)->body, OFF_BODY_STATE, int) == 1, "host: and falls, as it did there"); FLD(enemyAt(0, 8)->body, OFF_BODY_STATE, int) = 0; }
            if (at(29, 10.8)) { Hit(*enemyAt(5, 0), 1, g_ent); VelOf(enemyAt(5, 0), 1) = {0, 0, 4}; Hit(*enemyAt(10, 3), 1, g_ent); VelOf(enemyAt(10, 3), 1) = {0, 0, 4}; }
            if (at(10, 13.0)) g_wander = true;
            // Weenies
            auto wAt = [&](int i) { Vec3 p[3] = {{20, 2, 0}, {24, 2, 0}, {22, 3, 6}}; FObj* best = nullptr; float bd = 1e9;
                for (auto& f : g_fw) { float dx = f.w->pos.x - p[i].x, dz = f.w->pos.z - p[i].z; if (dx * dx + dz * dz < bd && f.w->cached) bd = dx * dx + dz * dz, best = f.w; } return best; };
            static FObj *w0, *w1, *w2;
            if (at(31, 3.0)) { w0 = wAt(0); w1 = wAt(1); w2 = wAt(2); int n = 0; for (auto& wi : g_weenies) n += wi.netId != 0; Check(n == 3 && w0 && w1 && w2, "host: three Weenies numbered"); if (!w0 || !w1 || !w2) { fprintf(stderr, "FAIL: Weenies missing\n"); _exit(1); } }
            if (at(32, 7.9)) {
                Check(fabsf(FLD(w0, OFF_W_TAKEN, float) - 30) < 0.01f, "host: the friend's hit on a Weenie counted once (30)");
                Check(!FLD(w0, OFF_W_FLIGHT, bool) && fabsf(FLD(FWOf(w0)->flight, OFF_C_THRESH, float) - 60) < 0.01f, "host: its flight part took the friend's 40, not broken yet");
            }
            if (at(33, 10.6)) Check(FLD(w0, OFF_W_FLIGHT, bool) && g_wFlightsGone == 1 && fabsf(FLD(w0, OFF_W_TAKEN, float) - 100) < 0.01f && !FLD(w0, OFF_W_DEAD, bool), "host: the friend shot its flight off: broken here, once");
            if (at(34, 10.0)) WHit(w1, FWOf(w1)->eye, 500, g_ent);  // killed here
            if (at(35, 9.0)) NewWeenie(2, {30, 2, -8});           // a late one, only here
            if (at(36, 11.0)) g_selfFuse = true;                   // something came near the Boom Weenie
            // 18: its Sec Weenie locks the door's room, then lets it go (as the game's Update would)
            auto secOf = [](FObj* w) { void* m = w ? FLD(w, OFF_W_MODS, void*) : nullptr; return m && f_arrlen(m) ? ((FObj**)((char*)m + 0x20))[0] : (FObj*)nullptr; };
            if (at(160, 8.8) && secOf(w0) && secOf(w0)->k == kWSec) SecLock(secOf(w0), g_room);
            if (at(161, 11.8) && secOf(w0) && secOf(w0)->k == kWSec) SecUnlock(secOf(w0));
            if (at(37, 13.5)) { Check(g_wBooms == 1 && g_wTriggers == 1 && g_wDestructs == 2, "host: its Weenie blew up once, the shot one died once"); g_selfFuse = false; }
            if (at(11, 15.0)) { g_wander = false; for (auto& e : g_fe) FLD(e.nav, OFF_NAV_VEL, Vec3) = {0, 0, 0}; }
            if (at(3, 17.8)) {
                Enemy* a = enemyAt(-6, 2); Check(a && a->body->dead, "host: the enemy the friend killed is dead here");
                a = enemyAt(5, 0); Check(a && a->links[2]->exploded == 1, "host: the limb the friend blew off is gone, once");
                Check(enemyAt(30, 30) != nullptr, "host: the friend's own extra enemy is here too");
                Check(enemyAt(20, 20) && g_fe.size() == 7, "host: seven enemies, none twice");
            }
            if (at(63, 16.0)) for (auto& f : g_fe) if (!f.body->dead && FLD(f.body, OFF_BODY_MUSTARD, float) > 30) { Hit(f, 2, g_ent); break; }  // 60: two shots
            if (at(67, 17.7)) { Enemy* d = enemyAt(-6, 2); Check(d && d->body->dead && d->links[1]->severed == 1, "host: a dead enemy the friend tore apart (muscle meat, a blade) comes apart here too (75)");
                Check(d && FLD(d->body, 0x190, FObj*) && FLD(FLD(d->body, 0x190, FObj*), 0x20, int) >= 1, "...and is drawn apart, not stretched (the skin redrawn, 75)"); }
            if (at(64, 16.8)) for (auto& f : g_fe) if (!f.body->dead && FLD(f.body, OFF_BODY_MUSTARD, float) > 30) { Hit(f, 2.5f, g_ent); FLD(f.body, OFF_BODY_LASTHIT, float) = 2.5f; break; }
            if (at(166, 16.6)) Check(g_wDestructs == 3 && g_wBooms == 1, "3354 host: the late Weenie the friend killed at once is dead here too, once (31)");
            if (at(4, 18.0)) Leave(false, LevelOf(0, 1));
            if (at(5, 22.5)) ButtonContinue();
            if (at(6, 33.0)) Check(g_scene == 1, "host: followed the friend to the Hub");
            if (at(7, 37.5)) { Check(g_fac && RunSeed() == 7003, "host: followed the friend into a run they started"); Hit(*enemyAt(0, 0), 500, g_ent); }
        } else if (first) {
            if (at(0, 3.8)) {
                Check(g_fac && RunSeed() == 5001 && g_levelSeedNow == 50010, "friend: in the host's run, same level seed");
                void* c = FLD(g_run, 0x10, void*);
                Check(Str(FLD(c, 0x40, Il2CppString*)).find("Campaign_Main_v2") != std::string::npos && !FLD(c, 0xd0, bool) && FLD(c, 0x30, bool),
                      "friend: the run's settings arrived (campaign, vendo, random seed)");
                Check(g_keepState == 1 && g_keepHealth == 1, "friend: took along what the Hub's grinder lets you");
                Hit(*enemyAt(-6, 2), 150, g_ent); f_explode((Il2CppObject*)enemyAt(5, 0)->links[2], 1, nullptr);
                enemyAt(0, 0)->core->pos.x += 20; enemyAt(0, 0)->nav->pos.x += 20;  // wanders off
            }
            if (at(26, 6.0) && FLD(g_door, OFF_DOOR_OPEN, bool)) FLD(g_door, OFF_DOOR_OPEN, bool) = false;  // this game shuts it by itself (nobody of its own is there)
            if (at(20, 5.7)) { FLD(g_prop, OFF_PROP_BROKEN, bool) = true; FLD(g_sec, OFF_SEC_ACTIVE, bool) = true; FLD(g_sec, OFF_SEC_START, float) = 99; FLD(g_sec, OFF_SEC_WHERE, bool) = true; FLD(g_sec, OFF_SEC_WHERE + 4, float) = 4.5f; }
            if (at(21, 6.8)) { Check(FLD(g_door, OFF_DOOR_OPEN, bool) && FLD(FLD(g_door, OFF_DOOR_COIN, FObj*), OFF_COIN_UNL, bool), "friend: the door the host paid for and opened is open here"); Check(!FLD(g_extr, OFF_EXTR_CAN, bool) && !FLD(g_sec, OFF_SEC_DISP, bool), "friend: no reinforcements of its own in the host's level"); }
            if (at(23, 7.2)) Check(LasAt(0, 0) > 0.73f && LasAt(0, 1) > 0.73f && LasAt(0, 0) < 0.97f && LasAt(0, 1) < 0.97f && LasAt(1, 0) < 0.4f, "friend: the wandering lasers are where the host's are");
            if (at(22, 9.5)) Check(!FLD(g_sec, OFF_SEC_ACTIVE, bool) && g_alerts == 0 && g_breaks == 0, "friend: the alarm ended with the host's; nothing came back as an echo");
            if (at(121, 4.2)) { Enemy* f = enemyAt(-6, 2); for (int i = 0; i < 4; i++) f->links[i]->pos = {-6 + 0.3f * i, 0.1f, 2.6f}; }  // the one you killed falls over
            if (at(25, 8.8)) { Enemy* f = enemyAt(-6, 2); bool ok = f && f->body->dead; for (int i = 0; i < 4 && ok; i++) ok = fabsf(f->links[i]->pos.x - (-6 + 0.3f * i)) < 0.06f && fabsf(f->links[i]->pos.y - 0.1f) < 0.06f && fabsf(f->links[i]->pos.z - 3) < 0.06f; Check(ok, "friend: a dead enemy lies as it does in the host's game"); }
            if (at(1, 5.0)) AddEnemy(Prof("SProfile_Scout"), {30, 0, 30}, 1);      // only here
            if (enemyAt(5, 0) && FLD(enemyAt(5, 0)->body, 0x110, float) > 0 && !g_bledHere) {  // 60: ours bleeds as the game does
                g_bledHere = true;
                f_deplete((Il2CppObject*)enemyAt(5, 0)->body, 3, nullptr, nullptr);
            }
            if (at(50, 7.4)) Check(g_bledHere && FLD(enemyAt(5, 0)->body, OFF_BODY_MUSTARD, float) == 86 && FLD(enemyAt(5, 0)->body, 0x110, float) == 0,
                                   "friend: an enemy that bleeds in the host's game bleeds here, loses the same, and stops (60)");
            if (at(2, 7.0)) {
                Check(FLD(enemyAt(10, 3)->body, OFF_BODY_MUSTARD, float) == 55, "friend: the host's hits (45) took effect once");
                Check(FLD(enemyAt(0, 8)->body, OFF_BODY_MUSTARD, float) == 100, "friend: what enemies do to each other isn't shared");
                Check(enemyAt(0, 0)->body->teleports >= 1 && fabsf(enemyAt(0, 0)->core->pos.x) < 2.6f, "friend: an enemy far off was pulled back");
                int seen = 0; for (auto* l : enemyAt(10, 3)->links) seen += FLD(l, OFF_LINK_VFX + 12, int);
                Check(seen >= 1 && seen <= 2 && FLD(enemyAt(0, 8)->links[0], OFF_LINK_VFX + 12, int) == 0, "friend: the host's hits on an enemy are seen here");
                int m = 0; for (auto& e : g_enemies) m += e.netId != 0; Check(m == 5, "friend: all five enemies matched");
            }
            auto apart = [&]() { float w = 0; for (auto& e : g_enemies) { if (!Alive(e.sosig) || !e.hostAt || EnemyIsDead(e)) continue; for (auto& f : g_fe) if ((Il2CppObject*)f.sosig == e.sosig) { float d = hypotf(f.core->pos.x - e.hostPos.x, f.core->pos.z - e.hostPos.z); if (d > w) w = d; } } return w; };
            if (at(27, 9.4)) g_myHandPos[1] = {0.1f, 0.3f, 7.6f};
            if (at(28, 9.5)) { g_myHandPos[1] = {0.1f, 0.3f, 8.f}; punchAt = NowSec(); }
            if (punchAt && NowSec() - punchAt > 0.035) { punchAt = 0; { Vec3& v = VelOf(enemyAt(0, 8), 1); v.x += 3; /* a punch adds to how it moves */ } FLD(enemyAt(0, 8)->body, OFF_BODY_STATE, int) = 1; }
            if (at(29, 10.9)) FLD(enemyAt(0, 8)->body, OFF_BODY_STATE, int) = 0, FLD(enemyAt(0, 8)->links[1], 0x70, Vec3) = {3, 0, 0};
            if (enemyAt(10, 3) && FLD(enemyAt(10, 3)->body, OFF_BODY_MUSTARD, float) < 54.5f && !bulletHit) { bulletHit = true; VelOf(enemyAt(10, 3), 1).z += 3.8f; }  // the host's bullet, harmless here
            // the fastest each was pushed: afterwards the host's pose pulls it, as it does the rest
            static float fast5 = 0, fast10 = 0;
            double t = NowSec() - start; if (t > 10.7 && t < 12.0) { if (enemyAt(5, 0)) fast5 = fmaxf(fast5, VelOf(enemyAt(5, 0), 1).z); if (enemyAt(10, 3)) fast10 = fmaxf(fast10, VelOf(enemyAt(10, 3), 1).z); }
            if (at(30, 12.0)) {
                Check(fabsf(fast5 - 4) < 0.4f, "friend: an enemy the host shot is pushed here too");
                Check(fabsf(fast10 - 3.8f) < 0.4f, "friend: not twice where the host's bullet pushed it already");
            }
            if (at(9, 11.6)) {
                Check(enemyAt(25, -20) && !enemyAt(25, -20)->body->dead, "friend: an enemy the host had spawned is here within two seconds, friendly or not");
                Check(FLD(enemyAt(10, 3)->mem, OFF_MEM_HEARD + 12, int) >= 1, "friend: an enemy that noticed the host there is alerted here");
                Check(FLD(enemyAt(0, 8)->mem, OFF_MEM_HEARD + 12, int) == 0, "friend: the others aren't");
                Check(fabsf(FLD(enemyAt(0, 8)->nav, OFF_NAV_YAW, float) - 90) < 1, "friend: enemies look where they look in the host's game");
            }
            if (at(10, 13.5)) { Check(!enemyAt(25, -20), "friend: an enemy the host had taken away is gone"); g_wander = true; }
            // Weenies: the host's fly them; ours follow, and what we do to them counts there
            static FObj *w0, *w1, *w2;
            auto wiOf = [&](FObj* w) -> WeenieInfo* { for (auto& wi : g_weenies) if (wi.w == (Il2CppObject*)w) return &wi; return nullptr; };
            if (at(31, 3.0)) { auto near = [&](float x, float z) { FObj* b = nullptr; float bd = 4; for (auto& f : g_fw) { float dx = f.w->pos.x - x, dz = f.w->pos.z - z; if (dx * dx + dz * dz < bd) bd = dx * dx + dz * dz, b = f.w; } return b; };
                w0 = near(19.6f, 0); w1 = near(23.6f, 0); w2 = near(21.6f, 6); }
            if (at(32, 5.5)) {
                bool ok = w0 && w1 && w2; for (FObj* w : {w0, w1, w2}) ok = ok && wiOf(w) && wiOf(w)->netId && !FLD(w, OFF_W_REG, bool) && FLD(w, OFF_W_KIN, bool);
                Check(ok && wiOf(w0)->netId != wiOf(w1)->netId, "friend: the three Weenies are paired with the host's and follow them");
            }
            if (at(33, 6.3)) {
                float worst = 0; for (FObj* w : {w0, w1, w2}) { WeenieInfo* wi = w ? wiOf(w) : nullptr; if (!wi) { worst = 99; continue; } float d = hypotf(w->pos.x - wi->hostPos.x, w->pos.z - wi->hostPos.z); if (d > worst) worst = d; }
                printf("  (Weenies at most %.2f m from the host's last word)\n", worst);
                Check(worst < 0.3f && w0 && w0->pos.z > 1.0f, "friend: the Weenies fly where the host's do, not their own way");
                if (!w0 || !w1 || !w2) { fprintf(stderr, "FAIL: Weenies missing\n"); _exit(1); }
                WHit(w0, FWOf(w0)->flight, 40, g_ent); FLD(w0, OFF_W_TAKEN, float) -= 10;  // its flight: 40, the body 30
            }
            if (at(34, 8.2)) { WHit(w0, FWOf(w0)->flight, 70, g_ent); Check(!FLD(w0, OFF_W_FLIGHT, bool) && !FLD(w0, OFF_W_DEAD, bool), "friend: a hit that breaks a part doesn't break it here first (the host decides)"); }
            if (at(36, 10.8)) Check(FLD(w0, OFF_W_FLIGHT, bool) && g_wFlightsGone == 1 && !FLD(w0, OFF_W_DEAD, bool), "friend: the flight the friend shot off is gone, once, and it isn't dead");
            if (at(37, 11.8)) Check(!w1->cached && g_wDestructs >= 1, "friend: the Weenie the host killed is gone here too");
            if (at(38, 13.0)) { int late = 0; for (auto& f : g_fw) late += f.w->cached && !strcmp(Str(FLD(f.w, OFF_W_REF, Il2CppString*)).c_str(), kWeenieRefs[2]); Check(late == 1 && wiOf(g_fw.back().w) && wiOf(g_fw.back().w)->follower && !FLD(g_fw.back().w, OFF_W_REG, bool), "friend: the host's late Weenie is here, once, following (not flying by itself)"); }
            {  // 18: the host's Sec Weenie locked the room: here too, by this game's own copy, and the friend can't open it
                auto secOf = [](FObj* w) { void* m = w ? FLD(w, OFF_W_MODS, void*) : nullptr; return m && f_arrlen(m) ? ((FObj**)((char*)m + 0x20))[0] : (FObj*)nullptr; };
                FObj* sec = secOf(w0);
                if (at(162, 10.6)) {
                    Check(sec && sec->k == kWSec && FLD(sec, OFF_S_ROOM, FObj*) == g_room && g_secLocks == 1 && !FLD(g_door, OFF_DOOR_OPEN, bool) && g_secBeams > 0, "friend: the host's Sec Weenie locked the room: locked here too, beams and all (18)");
                    WorldThing* t = nullptr; for (auto& x : g_things) if (x.kind == WK_DOOR) t = &x;
                    bool shut = false; if (t) { t->friendOpenAt = NowSec(); ApplyThing(*t, DF_OPEN); shut = !FLD(g_door, OFF_DOOR_OPEN, bool) && DoorChangeIsNews(*t, (Il2CppObject*)g_door, DF_OPEN, 0, NowSec()) && !FLD(g_door, OFF_DOOR_OPEN, bool); }
                    Check(shut, "friend: a door the Sec Weenie holds isn't opened for the other, nor kept open when it shuts (18)");
                    size_t said = E.outbox.size(); if (t) ApplyThing(*t, DF_OPEN);
                    Check(t && E.outbox.size() == said, "friend: ...and the host isn't told to shut it: its lock may be gone already (18)");
                    bool all = true; for (uint32_t i = 1; i <= 600; i++) all &= ActFor(0x70000000u + i) != nullptr; ForgetActions();
                    Check(all, "a gun that opens is followed however many things are shared (68)");
                }
                if (at(163, 13.2)) Check(sec && !FLD(sec, OFF_S_ROOM, FObj*) && g_secUnlocks == 1 && FLD(g_door, OFF_DOOR_OPEN, bool), "friend: the host's let go: unlocked and open here too (18)");
                if (at(165, 13.3) && sec && wiOf(w0)) {  // ours had locked it by itself before they were paired, the host's hasn't
                    FLD(sec, OFF_S_ROOM, FObj*) = g_room; HostWeenie hw = {}; int was = g_secUnlocks; CatchUpWeenie(*wiOf(w0), hw);
                    Check(g_secUnlocks == was + 1 && !FLD(sec, OFF_S_ROOM, FObj*), "friend: a room only their own Sec Weenie had locked is let go when it's paired (18)");
                }
                if (at(164, 13.4)) {  // 25: the friend opened this door 5 s ago and still stands in it: this game shutting it is undone; once they're away, it's news
                    WorldThing* t = nullptr; for (auto& x : g_things) if (x.kind == WK_DOOR) t = &x;
                    bool held = false, freed = false;
                    if (t && FLD(g_door, OFF_DOOR_OPEN, bool)) {
                        Pose keep = g_remote.head; t->friendOpenAt = NowSec() - 5; uint8_t was = t->flags;
                        g_remote.head.px = 3.5f; g_remote.head.py = 1.6f; g_remote.head.pz = 3.f; FLD(g_door, OFF_DOOR_OPEN, bool) = false;
                        held = !DoorChangeIsNews(*t, (Il2CppObject*)g_door, was, 0, NowSec()) && FLD(g_door, OFF_DOOR_OPEN, bool);
                        if (!getenv("DOOR25_OFF")) {  // in another scene their head's place means nothing here
                            bool tog = g_doorsTogether; g_doorsTogether = false; FLD(g_door, OFF_DOOR_OPEN, bool) = false;
                            Check(DoorChangeIsNews(*t, (Il2CppObject*)g_door, was, 0, NowSec()), "friend: a door isn't held for a friend who is in another scene (25)");
                            g_doorsTogether = tog;
                        }
                        g_remote.head.px = 9.f; FLD(g_door, OFF_DOOR_OPEN, bool) = false;
                        freed = DoorChangeIsNews(*t, (Il2CppObject*)g_door, was, 0, NowSec()) && !FLD(g_door, OFF_DOOR_OPEN, bool);
                        FLD(g_door, OFF_DOOR_OPEN, bool) = true; t->flags = was; g_remote.head = keep;
                    }
                    if (getenv("DOOR25_OFF")) Check(t && !held && freed, "friend: (DOOR25_OFF) a door the friend opened 5 s ago is shut here though they stand in it (25, as before)");
                    else Check(held && freed, "friend: a door the friend opened stays open while they stand in it; once away, shutting it counts (25)");
                }
            }
            if (at(39, 11.0)) g_selfFuse = true;  // its fuse would light here too, by itself
            if (at(40, 14.0)) { Check(g_wTriggers == 1 && g_wBooms == 1 && !w2->cached, "friend: the host's Weenie lit its fuse and blew up here, once each"); Check(g_wDestructs == 2, "friend: no Weenie died here by itself"); g_selfFuse = false; }
            if (at(166, 14.2)) {  // 31: enough hits of your own: it dies here in the same frame, not a trip later
                FObj* w = g_fw.back().w; WeenieInfo* wi = wiOf(w);
                WDamage(w, 30, g_ent); WatchWeenies(); const bool half = FLD(w, OFF_W_DEAD, bool);
                WHit(w, FWOf(w)->eye, 30, g_ent); WatchWeenies(); const bool still = !FLD(w, OFF_W_DEAD, bool) && !FLD(w, OFF_W_VISION, bool);
                WHit(w, FWOf(w)->eye, 22, g_ent); WatchWeenies(); const bool blind = FLD(w, OFF_W_VISION, bool) && !FLD(w, OFF_W_DEAD, bool);
                WDamage(w, 25, g_ent); WatchWeenies();
                if (getenv("WEENIENOW_OFF")) Check(wi && !FLD(w, OFF_W_DEAD, bool), "3350 friend: (WEENIENOW_OFF) it waits for the host's word");
                else Check(wi && !half && still && FLD(w, OFF_W_DEAD, bool) && blind && g_wDestructs == 3, "3350 friend: a Weenie dies at once of your own hits, its eye breaks at once, neither before it's enough (31)");
            }
            if (at(167, 16.4)) Check(g_wDestructs == 3 && g_wBooms == 1, "3351 friend: ...and the host's word doesn't kill it again (31)");
            if (at(11, 14.5)) { float w = apart(); printf("  (enemies at most %.2f m apart while walking their own ways)\n", w); Check(w < 1.0f, "friend: walking enemies stay with the host's"); }
            if (at(12, 15.0)) g_wander = false;
            if (at(13, 16.5)) Check(apart() < 0.15f, "friend: standing enemies are where the host's are");
            {  // 60, 90: the host's shots: the game's own splash shows where their harmless copies hit ours; the mod adds none
                auto splashes = [&]() { int n = 0; for (auto& f : g_fe) for (auto* l : f.links) n += FLD(l, OFF_LINK_VFX + 12, int); return n; };
                static int c0, c1;
                if (at(63, 15.6)) c0 = splashes();
                if (at(67, 16.9)) { Enemy* d = enemyAt(-5.7f, 1.8f); if (d && d->body->dead) d->links[1]->severed = 1; }  // 75: torn off a dead one here
                if (at(64, 16.35)) c1 = splashes();
                if (at(65, 16.45)) for (auto& f : g_fe) { FLD(f.body, OFF_BODY_LASTHIT, float) = 0.123f; memset((char*)f.body + OFF_BODY_LASTHIT + 4, 0, 8); }  // nobody's: the friend's harmless shot hit ours
                if (at(66, 17.2)) { int c2 = splashes(); printf("  (splashes: %d for the first shot, %d for the one whose copy hit here)\n", c1 - c0, c2 - c1);
                    Check(c1 - c0 == 1, "friend: the host's shot hit an enemy, its copy here didn't: the mod's splash shows instead (100)");
                    Check(c2 == c1, "...and not a second time where the host's harmless shot already hit ours here (60)"); }
            }
            {  // 80: a standing enemy that got a metre off walks back at a walk, it doesn't skate
                static FObj* off = nullptr;
                if (at(60, 16.6)) { for (auto& e : g_enemies) { if (!Alive(e.sosig) || !e.hostAt || EnemyIsDead(e)) continue; for (auto& f : g_fe) if ((Il2CppObject*)f.sosig == e.sosig) off = f.nav; if (off) break; } if (off) off->pos.x += 1.0f; }
                if (at(61, 16.75) && off) { Vec3 v = FLD(off, OFF_NAV_VEL, Vec3); float sp = hypotf(v.x, v.z); printf("  (a standing copy a metre off comes back at %.2f m/s)\n", sp); Check(sp > 0.3f && sp < 1.8f, "friend: a standing enemy that got a metre off walks back, it doesn't skate (80)"); }
                if (at(62, 17.7) && off) { float w = apart(); printf("  (then at most %.2f m apart)\n", w); Check(w < 0.3f, "...and is soon back where the host's is (80)"); }
            }
            if (at(3, 17.3)) Check(enemyAt(20, 20) && g_fe.size() == 7, "friend: the host's reinforcement is here too, none twice");
            if (at(4, 21.0)) Check(g_board != nullptr, "friend: left the level with the host (scoreboard)");
            if (at(5, 25.5)) { Check(g_fac && g_levelSeedNow == 50011, "friend: went on to the same next level"); Leave(true, nullptr); }
            if (at(6, 28.5)) Load(g_sceneDefs[0], 2, true);                              // ExitToHub
            if (at(7, 33.5)) { g_startedRuns = 2; StartRun(OwnConfig()); Load(g_sceneDefs[1], 1, true); }
            if (at(8, 36.5)) Check(g_fac && RunSeed() == 7003, "friend: still in the run they started (no echo)");
        } else if (part == "late") {
            if (at(0, 6.0)) {
                Check(g_fac && RunSeed() == 7003 && g_levelSeedNow == 70030, "late friend: pulled into the host's run");
                Check(g_keepState == 1, "joined from the Hub while the host was in the level already: kept what they carried (69)");
                Check(enemyAt(0, 0) && enemyAt(0, 0)->body->dead, "late friend: an enemy killed before is dead here");
                Die();
            }
            if (at(1, 8.0)) Check(g_scene == 1 && !g_board && DeadWaiting(), "late friend: died, waits in the Hub (L1)");
        } else {
            if (at(0, 3.0)) { StartRun(OwnConfig()); Load(g_sceneDefs[1], 1, true); }
            if (at(1, 5.0)) Check(RunSeed() == 7003 && g_levelSeedNow == 70030 && g_startedRuns == 2, "sync_seed: the friend's own run uses the host's seed");
        }
        NetFlush();  // the frame's end, as in the game: 102
        usleep(11000);
    }
    if (host && part.empty()) Check(g_board == nullptr && !FLD(g_me, 0x20, bool), "host: the late friend died, the host plays on (L1)");
    Check(g_doubleLoads == 0, "no scene load was asked for while another was under way");
    printf("%s %s went through:", mode, part.c_str()); for (auto& v : g_visited) printf(" [%s]", v.c_str());
    printf("\n%s: sent %ld dropped %ld, outbox %d, restarts %u\n%s\n", mode, g_sent, g_dropped, (int)E.outbox.size(), E.restarts, g_failures ? "SOME FAILED" : "ALL OK");
    _exit(g_failures ? 1 : 0);
}
