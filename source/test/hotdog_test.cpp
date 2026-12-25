#include "../src/h3coop.cpp"
#include <vector>
extern "C" void A64HookFunction(void* const, void* const, void** r) { if (r) *r = nullptr; }

// Fake Unity object / transform
struct T3 {
    void* k; void* mon; void* cached; T3* parent; Vec3 lp; Quat lr; Vec3 scale; bool active;
    const char* name; int hand; std::vector<T3*> kids;
    Vec3 v, w;  // a rigidbody's
    bool kin;   // held still (moved by hand only)
    Vec3 bp; Quat bq;  // where the physics has it, while g_apart
};
static T3* NewT(T3* parent = nullptr) {
    auto* t = new T3{}; t->cached = (void*)1; t->parent = parent; t->lr = {0, 0, 0, 1};
    t->scale = {1, 1, 1}; t->active = true; return t;
}
static Quat WRot(T3* t) { return t->parent ? QMul(WRot(t->parent), t->lr) : t->lr; }
static Vec3 WScale(T3* t) {
    Vec3 s = t->scale; if (!t->parent) return s; Vec3 p = WScale(t->parent);
    return {s.x * p.x, s.y * p.y, s.z * p.z};
}
static Vec3 WPos(T3* t) {
    if (!t->parent) return t->lp;
    Vec3 ps = WScale(t->parent);
    Vec3 p = WPos(t->parent); Vec3 o = QRot(WRot(t->parent), {t->lp.x * ps.x, t->lp.y * ps.y, t->lp.z * ps.z});
    return {p.x + o.x, p.y + o.y, p.z + o.z};
}
static void SetW(T3* t, Vec3 p, Quat q) {
    if (!t->parent) { t->lp = p; t->lr = q; return; }
    Quat pr = WRot(t->parent); Vec3 pp = WPos(t->parent);
    Vec3 d = {p.x - pp.x, p.y - pp.y, p.z - pp.z};
    Vec3 ps = WScale(t->parent); Vec3 l = QRot(QInv(pr), d);
    t->lp = {l.x / ps.x, l.y / ps.y, l.z / ps.z}; t->lr = QMul(QInv(pr), q);
}

// Source mirror body: root with a mirrored scale, head bone 1.55 m up, rotated 90 degrees about X in its default pose, hands
struct Body { T3 *root, *head, *left, *right; char* pmb; T3* skel; T3* bone[3]; };
static bool g_bodyAsInGame = false;  // ghost54.inc
static Body MakeBody() {
    Body b; b.root = NewT(); b.root->scale = {-50, 50, 50};
    b.skel = NewT(b.root);
    for (int i = 0; i < 3; i++) {
        b.bone[i] = NewT(b.root); b.bone[i]->lp = {24.f + 0.4f * i, 0.3f, -48.f};
        b.bone[i]->lr = {0, 0, sinf(0.785398f), cosf(0.785398f)};  // 90 degrees about Z: lying down
    }
    b.head = NewT(b.root); b.head->lp = {25.2f, 0.35f, -48.f};
    b.head->lr = {sinf(0.785398f), 0, 0, cosf(0.785398f)};
    b.left = NewT(b.root); b.right = NewT(b.root);
    b.pmb = (char*)calloc(1, 0x100); *(void**)(b.pmb + 0x10) = (void*)1;
    *(T3**)(b.pmb + 0x28) = b.skel; *(T3**)(b.pmb + 0x48) = b.left; *(T3**)(b.pmb + 0x50) = b.right;
    *(Vec3*)(b.pmb + 0x38) = {0, 0.05f, 0.08f};  // headRefOffset
    *(Vec3*)(b.pmb + 0x70) = {0, 0.5f, 0};       // firstBoneHeight
    if (g_bodyAsInGame) *(Vec3*)(b.pmb + 0x38) = {0, 0.1f, 0.1f}, *(Vec3*)(b.pmb + 0x70) = {0, 0.3f, 0};
    *(Vec3*)(b.pmb + 0x7c) = {0, 0.2f, 0};       // halfBoneUp: bones 0.4 m apart, head at 1.7 m
    return b;
}
static Body g_src, g_clone;
static int g_instantiated = 0, g_destroyed = 0;

struct FakeMI { void* fn; };
#define MI(fn) (const MethodInfo*)new FakeMI{(void*)(fn)}
static char g_pmbTypeObj[64], g_rbTypeObj[64], g_colTypeObj[64], g_rendTypeObj[64];

static void* MkArray(std::vector<void*> v) {
    char* a = (char*)calloc(1, 0x20 + 8 * v.size());
    *(uint64_t*)(a + 0x18) = v.size();
    for (size_t i = 0; i < v.size(); i++) ((void**)(a + 0x20))[i] = v[i];
    return a;
}
static uint32_t f_arrlen(void* a) { return (uint32_t) * (uint64_t*)((char*)a + 0x18); }

static void* f_findByType(Il2CppObject*, int, int, const MethodInfo*) { return MkArray({g_src.pmb}); }
// The three joints: each sits on a bone and holds the one above it
struct FakeJoint { void* k; void* mon; void* cached; int low; Vec3 at, to; bool own; };
static FakeJoint g_joint[3]; static bool g_noJoints = false; static int g_anchorsSet = 0;
static void* MkJoints() { std::vector<void*> v; for (int i = 0; i < 3; i++) g_joint[i] = {0, 0, (void*)1, i, {0, 0.2f, 0}, {0, -0.2f, 0}, false}, v.push_back(&g_joint[i]); return MkArray(v); }
static bool IsJoint(void* c) { return c >= (void*)&g_joint[0] && c < (void*)(&g_joint[0] + 3); }
static Il2CppObject* f_jointTo(Il2CppObject* j, const MethodInfo*) { int i = ((FakeJoint*)j)->low; return (Il2CppObject*)(i == 2 ? g_clone.head : g_clone.bone[i + 1]); }
static Vec3 f_jointAt(Il2CppObject* j, const MethodInfo*) { return ((FakeJoint*)j)->at; }
static void f_jointSetAt(Il2CppObject* j, Vec3 v, const MethodInfo*) { ((FakeJoint*)j)->at = v; g_anchorsSet++; }
static void f_jointSetTo(Il2CppObject* j, Vec3 v, const MethodInfo*) { ((FakeJoint*)j)->to = v; }
static void f_jointAuto(Il2CppObject* j, bool on, const MethodInfo*) { ((FakeJoint*)j)->own = !on; }
static Il2CppObject* f_compGo(Il2CppObject* c, const MethodInfo*) {
    if (IsJoint(c)) return (Il2CppObject*)g_clone.bone[((FakeJoint*)c)->low];
    return c == (Il2CppObject*)g_src.pmb ? (Il2CppObject*)g_src.root : c;  // components are their own GameObject in the fake
}
static Il2CppObject* f_instantiate(Il2CppObject* o, const MethodInfo*) {
    g_instantiated++;
    g_clone = MakeBody();
    g_clone.root->scale = ((T3*)o)->scale;  // copy keeps the source's LOCAL scale (50x!)
    return (Il2CppObject*)g_clone.root;
}
static Il2CppObject* f_getComponent(Il2CppObject* go, Il2CppObject* type, const MethodInfo*) {
    if (type == (Il2CppObject*)g_pmbTypeObj) return (Il2CppObject*)g_clone.pmb;
    if (type == H.rbType && (go == (Il2CppObject*)g_clone.head || go == (Il2CppObject*)g_clone.bone[0] || go == (Il2CppObject*)g_clone.bone[1] || go == (Il2CppObject*)g_clone.bone[2])) return go;
    return (Il2CppObject*)NewT();
}
static void f_destroyImm(Il2CppObject*, const MethodInfo*) { g_destroyed++; }
static void* g_handAnimArr;
static void* f_getCompsInternal(Il2CppObject*, Il2CppObject* t, bool, bool, bool, bool, void*, const MethodInfo*) {
    if (t == H.handAnimType && g_handAnimArr) return g_handAnimArr;
    if (t == H.jointType && H.mJointTo && !g_noJoints) return MkJoints();
    return MkArray({NewT(), NewT()});
}
static void f_boolSet(Il2CppObject*, bool, const MethodInfo*) {}
static void f_kin(Il2CppObject* rb, bool on, const MethodInfo*) { ((T3*)rb)->kin = on; }
static Il2CppObject* f_bone3(Il2CppObject*, const MethodInfo*) { return (Il2CppObject*)g_clone.head; }
static Il2CppObject* f_bone0(Il2CppObject*, const MethodInfo*) { return (Il2CppObject*)g_clone.bone[0]; }
static Il2CppObject* f_bone1(Il2CppObject*, const MethodInfo*) { return (Il2CppObject*)g_clone.bone[1]; }
static Il2CppObject* f_bone2(Il2CppObject*, const MethodInfo*) { return (Il2CppObject*)g_clone.bone[2]; }
static Vec3 f_getLocalScale(Il2CppObject* t, const MethodInfo*) { return ((T3*)t)->scale; }
static Vec3 f_getLossyScale(Il2CppObject* t, const MethodInfo*) { return WScale((T3*)t); }
static void f_setLocalScale(Il2CppObject* t, Vec3 v, const MethodInfo*) { ((T3*)t)->scale = v; }
static Vec3 f_getPos(Il2CppObject* t, const MethodInfo*) { return WPos((T3*)t); }
static Quat f_getRot(Il2CppObject* t, const MethodInfo*) { return WRot((T3*)t); }
static void f_setPosRot(Il2CppObject* t, Vec3 p, Quat q, const MethodInfo*) { SetW((T3*)t, p, q); }
static void f_setPos(Il2CppObject* t, Vec3 p, const MethodInfo*) { SetW((T3*)t, p, WRot((T3*)t)); }
static void f_setRot(Il2CppObject* t, Quat q, const MethodInfo*) { SetW((T3*)t, WPos((T3*)t), q); }
static float g_leanShown = -1; static void (*g_onShow)(void*) = nullptr;
static void f_setActive(Il2CppObject* go, bool on, const MethodInfo*) { if (on && g_onShow) g_onShow(go); ((T3*)go)->active = on; }
static void f_ddol(Il2CppObject*, const MethodInfo*) {}
static Il2CppObject* f_goTransform(Il2CppObject* go, const MethodInfo*) { return go; }
static Il2CppString* MkStr(const char* s) {
    size_t n = strlen(s); auto* st = (Il2CppString*)calloc(1, sizeof(Il2CppString) + n * 2);
    st->length = (int)n; for (size_t i = 0; i < n; i++) st->chars[i] = s[i]; return st;
}
static Il2CppString* f_name(Il2CppObject* o, const MethodInfo*) {
    T3* t = (T3*)o; return MkStr(t && t->name ? t->name : "PlayerMirrorBody_Hub");
}
// Gloves: each ghost hand has two OXR glove models; the bound one is the second
static T3 *g_handL, *g_handR, *g_bones[2][6];
static char g_gloveL[64], g_gloveR[64];
static int g_childCount(Il2CppObject* t, const MethodInfo*) { return (int)((T3*)t)->kids.size(); }
static Il2CppObject* g_child(Il2CppObject* t, int i, const MethodInfo*) { return (Il2CppObject*)((T3*)t)->kids[i]; }
static Il2CppObject* f_wearing(Il2CppObject* ha, const MethodInfo*) {
    char* g = ha == (Il2CppObject*)g_handL ? g_gloveL : g_gloveR; *(void**)(g + 0x10) = (void*)1; return (Il2CppObject*)g;
}
static bool g_rootNotChild = false;
static bool g_apart = false;
static bool IsBody(T3* t) { return t == g_clone.head || t == g_clone.bone[0] || t == g_clone.bone[1] || t == g_clone.bone[2]; }
static void Part(bool on) { g_apart = on; for (T3* t : {g_clone.head, g_clone.bone[0], g_clone.bone[1], g_clone.bone[2]}) t->bp = WPos(t), t->bq = WRot(t); }
static Vec3 BPos(T3* t) { return g_apart && IsBody(t) ? t->bp : WPos(t); }
static Quat BRot(T3* t) { return g_apart && IsBody(t) ? t->bq : WRot(t); }
static void SetB(T3* t, Vec3 p, Quat q) { t->bp = p; t->bq = q; if (!g_apart) SetW(t, p, q); }
static int g_moves = 0, g_velResets = 0; static Vec3 g_moveTarget; static Quat g_rotTarget;
static void f_movePos(Il2CppObject* rb, Vec3 p, const MethodInfo*) { g_moves++; g_moveTarget = p; SetB((T3*)rb, p, BRot((T3*)rb)); }
static void f_rbSetPos(Il2CppObject* rb, Vec3 p, const MethodInfo*) { SetB((T3*)rb, p, BRot((T3*)rb)); }
static void f_rbSetRot(Il2CppObject* rb, Quat q, const MethodInfo*) { SetB((T3*)rb, BPos((T3*)rb), q); }
static Quat f_rbGetRot(Il2CppObject* rb, const MethodInfo*) { return BRot((T3*)rb); }
static void f_moveRot(Il2CppObject* rb, Quat q, const MethodInfo*) { g_rotTarget = q; SetB((T3*)rb, BPos((T3*)rb), q); }
static Vec3 f_rbGetPos(Il2CppObject* rb, const MethodInfo*) { return BPos((T3*)rb); }
static void f_vel(Il2CppObject* rb, Vec3 v, const MethodInfo*) { g_velResets++; ((T3*)rb)->v = v; }
static void f_ang(Il2CppObject* rb, Vec3 v, const MethodInfo*) { g_velResets++; ((T3*)rb)->w = v; }
static Vec3 f_getVel(Il2CppObject* rb, const MethodInfo*) { return ((T3*)rb)->v; }
static Vec3 f_getAng(Il2CppObject* rb, const MethodInfo*) { return ((T3*)rb)->w; }
// One step of the game's physics: three bones, joined end to end, hanging from the head (which is moved by hand)
static void PhysicsStep(float dt) {
    T3* b[4] = {g_clone.bone[0], g_clone.bone[1], g_clone.bone[2], g_clone.head};
    if (b[0]->kin && b[1]->kin && b[2]->kin) return;
    const float hu = 0.2f, inertia = hu * hu / 3 + 0.007f;
    Vec3 p[4], p0[4]; Quat q[4], q0[4];
    auto cross = [](Vec3 a, Vec3 c) { return Vec3{a.y * c.z - a.z * c.y, a.z * c.x - a.x * c.z, a.x * c.y - a.y * c.x}; };
    auto turn = [](Quat q, Vec3 a) { Quat d = QMul({a.x * .5f, a.y * .5f, a.z * .5f, 0}, q); q = {q.x + d.x, q.y + d.y, q.z + d.z, q.w + d.w};
        float l = sqrtf(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w); return Quat{q.x / l, q.y / l, q.z / l, q.w / l}; };
    for (int i = 0; i < 4; i++) {
        p[i] = p0[i] = BPos(b[i]); q[i] = q0[i] = BRot(b[i]);
        if (i == 3) continue;
        b[i]->v.y -= 9.81f * dt; p[i] = VAdd(p[i], b[i]->v, dt); q[i] = turn(q[i], {b[i]->w.x * dt, b[i]->w.y * dt, b[i]->w.z * dt});
    }
    for (int k = 0; k < 40; k++) for (int i = 2; i >= 0; i--) {
        Vec3 ra = QRot(q[i], g_joint[i].at), rb = QRot(q[i + 1], g_joint[i].to);
        Vec3 gap = VAdd(VAdd(p[i + 1], rb), VAdd(p[i], ra), -1.f); float l = sqrtf(VDot(gap, gap)); if (l < 1e-6f) continue;
        Vec3 n = {gap.x / l, gap.y / l, gap.z / l}, ta = cross(ra, n), tb = cross(rb, n);
        float wa = 1 + VDot(ta, ta) / inertia, wb = i == 2 ? 0 : 1 + VDot(tb, tb) / inertia, j = l / (wa + wb);
        p[i] = VAdd(p[i], n, j); q[i] = turn(q[i], {ta.x * j / inertia, ta.y * j / inertia, ta.z * j / inertia});
        if (i < 2) { p[i + 1] = VAdd(p[i + 1], n, -j); q[i + 1] = turn(q[i + 1], {-tb.x * j / inertia, -tb.y * j / inertia, -tb.z * j / inertia}); }
    }
    for (int i = 0; i < 3; i++) {
        b[i]->v = {(p[i].x - p0[i].x) / dt, (p[i].y - p0[i].y) / dt, (p[i].z - p0[i].z) / dt};
        Quat d = QMul(q[i], QInv(q0[i])); float s = d.w < 0 ? -2 / dt : 2 / dt, k = 1 - 0.5f * dt; b[i]->w = {d.x * s * k, d.y * s * k, d.z * s * k};
        SetB(b[i], p[i], q[i]);
    }
    if (g_apart) for (T3* t : b) SetW(t, t->bp, t->bq);  // drawn where the physics has them
}
static void f_interp(Il2CppObject*, int, const MethodInfo*) {}
static Vec3 f_getLP(Il2CppObject* t, const MethodInfo*) { return ((T3*)t)->lp; }
static void f_setLP(Il2CppObject* t, Vec3 v, const MethodInfo*) { ((T3*)t)->lp = v; }
static Quat f_getLR(Il2CppObject* t, const MethodInfo*) { return ((T3*)t)->lr; }
static void f_setLR(Il2CppObject* t, Quat q, const MethodInfo*) { ((T3*)t)->lr = q; }
static Il2CppObject* f_boneN(Il2CppObject*, const MethodInfo*) { return (Il2CppObject*)g_clone.head; }
static Il2CppObject* f_root(Il2CppObject* gl, int which, const MethodInfo*) {
    if (g_rootNotChild) return (Il2CppObject*)NewT();  // bound glove lives elsewhere
    return (Il2CppObject*)(which ? g_handR : g_handL)->kids[1];
}
static void* f_bones(Il2CppObject*, int which, const MethodInfo*) {
    std::vector<void*> v; for (int i = 0; i < 6; i++) v.push_back(g_bones[which][i]); return MkArray(v);
}
static void f_setLocalRot(Il2CppObject* t, Quat q, const MethodInfo*) { ((T3*)t)->lr = q; }
static Il2CppObject* f_compTransform(Il2CppObject* c, const MethodInfo*) { return c; }

static int g_layerSets = 0, g_layerTarget = -1, g_disabled = 0;
static char g_cam[64];
static Il2CppObject* f_camMain(const MethodInfo*) { *(void**)(g_cam + 0x10) = (void*)1; return (Il2CppObject*)g_cam; }
static int f_cullingMask(Il2CppObject*, const MethodInfo*) { return 0x7fff & ~(1 << 3); }  // layer 3 hidden, 0 visible
static int f_getLayer(Il2CppObject* g, const MethodInfo*) { return 3; }
static void f_setLayer(Il2CppObject*, int l, const MethodInfo*) { g_layerSets++; g_layerTarget = l; }
static bool f_activeSelf(Il2CppObject* g, const MethodInfo*) { return ((T3*)g)->active; }
static Il2CppObject* f_parent(Il2CppObject* t, const MethodInfo*) { return (Il2CppObject*)((T3*)t)->parent; }
static void f_behEnabled(Il2CppObject*, bool on, const MethodInfo*) { if (!on) g_disabled++; }
static std::vector<void*> g_kept;  // what has a handle
static GcHandle f_gc_new(Il2CppObject* o, bool) { static GcHandle h = 1; g_kept.push_back(o); return h++; }
static void f_gc_free(GcHandle) {}

static int g_fail = 0;
// a wall at z = g_wallZ (the friend's side is below it)
static float g_wallZ = 1e9f;
static bool f_sphereCast(Vec3 o, float r, Vec3 d, void* hit, float len, int, int, const MethodInfo*) {
    if (d.z < 1e-4f || o.z + r > g_wallZ) return false;
    float t = (g_wallZ - r - o.z) / d.z; if (t > len) return false;
    Vec3 n = {0, 0, -1}; memcpy((char*)hit + 12, &n, 12); memcpy((char*)hit + 28, &t, 4); return true;
}
static void Check(const char* what, Vec3 got, Vec3 want) {
    float d = sqrtf((got.x - want.x) * (got.x - want.x) + (got.y - want.y) * (got.y - want.y) + (got.z - want.z) * (got.z - want.z));
    printf("  %-34s got (%.3f, %.3f, %.3f) want (%.3f, %.3f, %.3f) %s\n", what, got.x, got.y, got.z, want.x, want.y, want.z, d < 1e-3 ? "OK" : "WRONG");
    if (d >= 1e-3) g_fail++;
}
static void CheckQ(const char* what, Quat got, Quat want) {
    float dot = fabsf(got.x * want.x + got.y * want.y + got.z * want.z + got.w * want.w);
    printf("  %-34s |dot| = %.5f %s\n", what, dot, dot > 0.9999f ? "OK" : "WRONG");
    if (dot <= 0.9999f) g_fail++;
}

#include <array>
#include <functional>
#include "ghost54.inc"

int main(int argc, char** argv) {
    g_rootNotChild = argc > 1 && !strcmp(argv[1], "x");
    bool phys = argc > 1 && !strcmp(argv[1], "phys");
    bool byDefault = g_cfg.physics == 2;
    ParseConfig("ghost_physics=1\n", "an older version's file");
    byDefault &= g_cfg.physics == 2;
    g_cfg.physics = phys ? 2 : 1;  // 2 = the mirrors' joint physics (what "phys" tests)
    g_cfg.bodyBack = 0;  // exact places first; ghost_back is checked on its own below
    setvbuf(stdout, nullptr, _IONBF, 0);
    il2cpp_gchandle_new = f_gc_new; il2cpp_gchandle_free = f_gc_free;
    il2cpp_array_length = f_arrlen;
    // no game classes to look up (content-handle fix-up finds none here)
    il2cpp_domain_get = []() { return (Il2CppDomain*)nullptr; };
    il2cpp_domain_get_assemblies = [](Il2CppDomain*, size_t* n) { *n = 0; return (const Il2CppAssembly**)nullptr; };
    il2cpp_object_get_class = [](Il2CppObject*) { return (Il2CppClass*)nullptr; };
    il2cpp_class_get_name = [](Il2CppClass*) { return "FakeComponent"; };
    static char compType[64]; H.componentType = (Il2CppObject*)compType;
    S.ok = true;  // co-op sync layer is covered by sync_test
    IT.tried = true;  // held items: items_test
    g_cfg.bodyDown = 0;  // its own check below
    U.cachedPtrOffset = offsetof(T3, cached);
    U.colliderType = (Il2CppObject*)g_colTypeObj; U.rendererType = (Il2CppObject*)g_rendTypeObj;
    U.mGetComponent = MI(f_getComponent); U.mGoGetTransform = MI(f_goTransform); U.mSetActive = MI(f_setActive);
    U.mGetPosition = MI(f_getPos); U.mGetRotation = MI(f_getRot); U.mSetPosRot = MI(f_setPosRot);
    U.mSetLocalScale = MI(f_setLocalScale); U.mDontDestroyOnLoad = MI(f_ddol); U.mColliderEnabled = MI(f_boolSet);
    H.pmbType = (Il2CppObject*)g_pmbTypeObj; H.rbType = (Il2CppObject*)g_rbTypeObj;
    H.mFindByType = MI(f_findByType); H.mInstantiate = MI(f_instantiate); H.mDestroyImmediate = MI(f_destroyImm);
    H.mCompGameObject = MI(f_compGo); H.mGetComponentsInternal = MI(f_getCompsInternal);
    H.mRbKinematic = MI(f_kin); H.mRbDetect = MI(f_boolSet); H.mSetPosition = MI(f_setPos);
    H.mSetRotation = MI(f_setRot); H.mGetLocalScale = MI(f_getLocalScale); H.mGetLossyScale = MI(f_getLossyScale); H.mBone[3] = MI(f_bone3);
    H.mBone[0] = MI(f_bone0); H.mBone[1] = MI(f_bone1); H.mBone[2] = MI(f_bone2);
    H.mGetLocalPos = MI(f_getLP); H.mSetLocalPos = MI(f_setLP); H.mGetLocalRot = MI(f_getLR); H.mSetLocalRot = MI(f_setLR);
    H.offFirstBone = 0x70; H.offHalfUp = 0x7c;
    H.mGetName = MI(f_name);
    H.mCameraMain = MI(f_camMain); H.mCullingMask = MI(f_cullingMask); H.mGetLayer = MI(f_getLayer);
    H.mSetLayer = MI(f_setLayer); H.mActiveSelf = MI(f_activeSelf); H.mGetParent = MI(f_parent);
    H.mBehaviourEnabled = MI(f_behEnabled);
    static char tt[64], ht[64], gt[64]; H.transformType = (Il2CppObject*)tt; H.handAnimType = (Il2CppObject*)ht;
    H.gloveSwitcherType = (Il2CppObject*)gt; H.offMimicPlayer = 0x20; H.offMimicMirrored = 0x21; H.offSwitcherMirrored = 0x20;
    static char jt[64]; H.jointType = (Il2CppObject*)jt;
    H.mForceOff = MI(f_boolSet); H.mCompTransform = MI(f_compTransform); H.mChildCount = MI(g_childCount);
    H.mGetChild = MI(g_child); H.offHand = offsetof(T3, hand);
    G.tried = true; G.mWearingGloves = MI(f_wearing); G.mGetRoot = MI(f_root); G.mGetBones = MI(f_bones);
    G.mSetLocalRot = MI(f_setLocalRot);
    g_handL = NewT(); g_handL->hand = 0; g_handR = NewT(); g_handR->hand = 1;
    for (T3* h : {g_handL, g_handR})
        for (int k = 0; k < 2; k++) { T3* c = NewT(h); c->name = h == g_handL ? "OXRLeftHand" : "OXRRightHand"; h->kids.push_back(c); }
    for (int w = 0; w < 2; w++) for (int i = 0; i < 6; i++) g_bones[w][i] = NewT();
    g_handAnimArr = MkArray({g_handL, g_handR});
    if (phys) {
        H.mJointTo = MI(f_jointTo); H.mJointAnchor = MI(f_jointAt); H.mJointSetAnchor = MI(f_jointSetAt); H.mJointSetTo = MI(f_jointSetTo); H.mJointAuto = MI(f_jointAuto);
        H.mRbMovePos = MI(f_movePos); H.mRbMoveRot = MI(f_moveRot); H.mRbGetPos = MI(f_rbGetPos);
        H.mRbLinVel = MI(f_vel); H.mRbAngVel = MI(f_ang); H.mRbGetRot = MI(f_rbGetRot); H.mRbSetPos = MI(f_rbSetPos); H.mRbSetRot = MI(f_rbSetRot); H.mRbGetLin = MI(f_getVel); H.mRbGetAng = MI(f_getAng); H.mRbInterp = MI(f_interp);
        H.mGetLocalPos = MI(f_getLP); H.mSetLocalPos = MI(f_setLP); H.mGetLocalRot = MI(f_getLR); H.mSetLocalRot = MI(f_setLR);
    }
    H.offSkeleton = 0x28; H.offLeft = 0x48; H.offRight = 0x50; H.offHeadRef = 0x38; H.ok = true;

    g_src = MakeBody();
    T3* shrinker = NewT(); shrinker->scale = {0.02f, 0.02f, 0.02f};  // in-scene parent
#ifndef NO_SHRINK
    g_src.root->parent = shrinker;
#endif
    printf("source body: local scale %.0f, total scale %.2f, head at %.2f m\n", g_src.root->scale.y,
           WScale(g_src.root).y, WPos(g_src.head).y);
    printf("build:\n");
    if (!BuildHotdog()) { printf("BuildHotdog failed\n"); return 1; }
    {   // every part of the ghost that's used frame after frame is held on to (the garbage collector)
        auto has = [](void* o) { if (!o) return true; for (void* k : g_kept) if (k == o) return true; return false; };
        bool all = has(g_dog.root) && has(g_dog.head) && has(g_dog.left) && has(g_dog.right) && has(g_dog.rbHead);
        for (void* o : g_dog.skelBones) all &= has(o);
        for (void* o : g_dog.boneRb) all &= has(o);
        printf("  every part of the ghost has a handle: %s\n", all ? "OK" : "WRONG"); if (!all) g_fail++;
    }
    printf("  layers changed=%d (to layer %d), hand animators disabled=%d, source active again=%d\n", g_layerSets,
           g_layerTarget, g_disabled, (int)g_src.root->active);
    if (g_layerSets == 0 || g_layerTarget != 0 || g_disabled == 0 || !g_src.root->active) g_fail++;
    printf("  instantiated=%d destroyed(script + joints + rigidbodies)=%d copy scale=(%.2f, %.2f, %.2f) active=%d\n",
           g_instantiated, g_destroyed, g_clone.root->scale.x, g_clone.root->scale.y, g_clone.root->scale.z, (int)g_clone.root->active);
    if (g_instantiated != 1 || g_destroyed != (phys ? 1 : 5) || fabsf(g_clone.root->scale.x - 1) > 1e-4f || fabsf(g_clone.root->scale.y - 1) > 1e-4f || !g_clone.root->active) g_fail++;

    // Friend: head at (3, 1.7, -2) turned 120 degrees and tilted down 20 degrees
    Quat yaw = YawQuat(2.0944f);
    Quat pitch = {sinf(0.1745f), 0, 0, cosf(0.1745f)};
    Quat headRot = QMul(yaw, pitch);
    Pose head = {3, 1.7f, -2, headRot.x, headRot.y, headRot.z, headRot.w};
    Quat lq = YawQuat(1.0f), rq = YawQuat(-0.5f);
    Pose left = {2.6f, 1.2f, -1.7f, lq.x, lq.y, lq.z, lq.w};
    Pose right = {3.4f, 1.1f, -1.8f, rq.x, rq.y, rq.z, rq.w};
    Fingers fingers[2] = {};
    for (int w = 0; w < 2; w++) {
        fingers[w].count = 6;
        for (int i = 2; i < 6; i++) {
            Quat q = {sinf(0.1f * i * (w + 1)), 0, 0, cosf(0.1f * i * (w + 1))};  // curled a bit per bone
            fingers[w].q[i][0] = Q16(q.x); fingers[w].q[i][1] = Q16(q.y); fingers[w].q[i][2] = Q16(q.z); fingers[w].q[i][3] = Q16(q.w);
        }
    }
    for (int frame = 0; frame < 3; frame++) DriveHotdog(head, left, right, fingers);  // repeated frames stay stable

    if (getenv("ONLY54")) { Ghost54(); _exit(0); }
    if (phys) {
        printf("physics:\n");
        printf("  frame 1 teleported, frames 2-3 steered: moves=%d %s\n", g_moves, g_moves == 2 ? "OK" : "WRONG");
        if (g_moves != 2) g_fail++;
        // Friend steps 20 cm: head steered by MovePosition, no teleport
        Pose h2 = head; h2.px += 0.2f;
        int resetsBefore = g_velResets; g_clone.bone[0]->v = {1, 0, 0};
        DriveHotdog(h2, left, right, fingers, 0.011f);
        Vec3 ref2 = QRot(headRot, {0, 0.05f, 0.08f});
        Check("steered head target", g_moveTarget, {3.2f + ref2.x, 1.7f + ref2.y, -2 + ref2.z});
        printf("  steering didn't teleport: velocity resets %s\n", g_clone.bone[0]->v.x > 0.9f ? "OK" : "WRONG");
        if (g_clone.bone[0]->v.x <= 0.9f) g_fail++;
        // Friend teleports 10 m away: whole body placed again, velocities reset
        Pose h3 = head; h3.px += 10;
        int movesBefore = g_moves;
        DriveHotdog(h3, left, right, fingers, 0.011f);
        printf("  10 m jump teleported: %s\n", (g_moves == movesBefore && g_velResets > resetsBefore) ? "OK" : "WRONG");
        if (!(g_moves == movesBefore && g_velResets > resetsBefore)) g_fail++;
        Check("head after teleport", WPos(g_clone.head), {13 + ref2.x, 1.7f + ref2.y, -2 + ref2.z});
        // Friend hops 1.5 m (the game's teleport): placed again too, not dragged on its joints
        DriveHotdog(h3, left, right, fingers, 0.011f);
        Pose h4 = h3; h4.pz += 1.5f;
        movesBefore = g_moves; resetsBefore = g_velResets;
        DriveHotdog(h4, left, right, fingers, 0.011f);
        printf("  1.5 m hop placed again: %s\n", (g_moves == movesBefore && g_velResets > resetsBefore) ? "OK" : "WRONG");
        if (!(g_moves == movesBefore && g_velResets > resetsBefore)) g_fail++;
        printf("flopping:\n");
        auto say = [&](bool ok, const char* what, float a, float b) { printf("  %s (%.3f, %.3f) %s\n", what, a, b, ok ? "OK" : "WRONG"); if (!ok) g_fail++; };
        say(byDefault, "it's the usual body, also with a settings file from before", g_cfg.physics, 0);
        T3* chain[3] = {g_clone.bone[0], g_clone.bone[1], g_clone.bone[2]};
        auto low = [&]() { float m = 9; for (int i = 0; i < 3; i++) m = fminf(m, WPos(chain[i]).y + QRot(WRot(chain[i]), {0, i ? -0.2f : -0.35f, 0}).y); return m - 0.15f; };
        auto speed = [&]() { float m = 0; for (T3* b : chain) m = fmaxf(m, sqrtf(VDot(b->v, b->v))); return m; };
        auto lean = [&]() { float m = 0; for (T3* b : chain) m = fmaxf(m, acosf(fminf(1, QRot(WRot(b), {0, 1, 0}).y)) * 57.3f); return m; };
        auto fit = [&]() { float m = 0; for (int i = 0; i < 3; i++) { T3* u = i == 2 ? g_clone.head : chain[i + 1]; Vec3 e = VAdd(VAdd(WPos(chain[i]), QRot(WRot(chain[i]), g_joint[i].at)), VAdd(WPos(u), QRot(WRot(u), g_joint[i].to)), -1.f); m = fmaxf(m, sqrtf(VDot(e, e))); } return m; };
        FILE* pic = getenv("POSES") ? fopen(getenv("POSES"), "w") : nullptr;
        auto draw = [&](const char* what) { if (!pic) return; fprintf(pic, "%s", what); for (int i = 3; i >= 0; i--) { T3* b = i == 3 ? g_clone.head : chain[i]; Vec3 a = WPos(b), u = QRot(WRot(b), {0, 0.2f, 0}), h = WPos(g_clone.head); fprintf(pic, " %f %f %f %f", a.z - h.z, a.y, u.z, u.y); } fprintf(pic, "\n"); };
        g_dogFloor = 0; g_dog.needsPlace = true;
        Pose p = {3, 1.65f, 0, 0, 0, 0, 1}; float dt = 1.f / 90, deepest = 9, apart = 0;
        auto run = [&](float y, float over, float secs) {  // the head goes to that height, then stays
            float y0 = p.py, t = 0; float last = 0;
            for (; t < secs; t += dt) { p.py = t < over ? y0 + (y - y0) * t / over : y; p.pz += 0.1f * dt * sinf(t * 3); DriveHotdog(p, left, right, fingers, dt); PhysicsStep(dt);
                deepest = fminf(deepest, low()); apart = fmaxf(apart, fit()); if (t > secs - 1) last = fmaxf(last, speed()); }
            return last;
        };
        float rest = run(1.65f, 1, 3); draw("standing");
        say(lean() < 12 && rest < 0.5f, "standing: it hangs straight and calm", lean(), rest);
        rest = run(1.0f, 0.4f, 5); draw("crouching");
        say(MirrorBody() ? lean() > 15 && g_dog.close == 1 : lean() < 15, "crouching: it folds at full length (ghost_mirror=0: gets shorter, straight under the head) (54)", lean(), low());
        say(rest < 0.5f, "...and comes to rest", rest, 0);
        rest = run(0.35f, 0.4f, 5); draw("lying");
        say(lean() > 60 && rest < 0.5f, "lying down: the body lies on the floor", lean(), rest);
        rest = run(1.65f, 0.4f, 5); draw("up-again");
        say(lean() < 15 && rest < 0.6f, "up again: straight again", lean(), rest);
        say(deepest > -0.1f, "a quick drop: never more than a moment's dent into the floor", deepest, 0);
        say(apart < 0.05f, "the bones stay together", apart, 0);
        g_dog.needsPlace = true; g_wallZ = p.pz + 0.15f; g_bodyMask = 1; g_mSphereCast = MI(f_sphereCast); g_myHeadPos = {3, 1, 2};
        float into = -9; rest = 0;
        for (int i = 0; i < 400; i++) { if (i == 40) p.py = 0.9f; DriveHotdog(p, left, right, fingers, dt); PhysicsStep(dt); for (int k = 0; k < 3; k++) into = fmaxf(into, WPos(chain[k]).z + QRot(WRot(chain[k]), {0, -0.2f, 0}).z - g_wallZ); }
        say(into < 0.06f, "crouching at a wall: it doesn't go through", into, 0);
        for (float h : {0.8f, 0.55f}) {   // 54: the wall right behind them: there's no room to lie back
            Pose keep = p; p.qy = 1; p.qw = 0; p.py = 1.65f; g_dog.needsPlace = true; into = -9; float deep = 9;
            for (int i = 0; i < 500; i++) { if (i >= 40 && p.py > h) p.py -= 0.025f; DriveHotdog(p, left, right, fingers, dt); PhysicsStep(dt); for (int k = 0; k < 3; k++) into = fmaxf(into, WPos(chain[k]).z + QRot(WRot(chain[k]), {0, -0.2f, 0}).z - g_wallZ); if (i > 400) deep = fminf(deep, low()); }
            say(into < 0.08f /* this world has no solid walls; the game stops it at them */ && deep > -0.08f, h > 0.7f ? "54: their back to a wall, head at 0.8 m: not through it, not in the floor" : "54: ...at 0.55 m", into, deep); p = keep;
        }
        p.py = 0.9f; g_dog.needsPlace = true;
        g_bodyMask = 0; SetW(chain[0], {40, 1, 0}, {0, 0, 0, 1}); DriveHotdog(p, left, right, fingers, dt); DriveHotdog(p, left, right, fingers, dt);
        say(VDot(VAdd(WPos(chain[0]), WPos(g_clone.head), -1.f), VAdd(WPos(chain[0]), WPos(g_clone.head), -1.f)) < 4, "a bone that got away is put back", WPos(chain[0]).x, 0);
        auto walk = [&](float calm) {
            g_wallZ = 1e9f; g_dogFloor = 0; g_dogCalm = calm; g_dog.needsPlace = true; run(1.65f, 0.1f, 2);
            Pose real = p, told = p; float worst = 0, sum = 0, told_at = 0, vz = 0; int n = 0;
            for (float t = 0; t < 12; t += dt) {
                float go = t < 8 ? (fmodf(t, 4) < 2 ? 1.4f : -1.4f) : 0;
                vz += fmaxf(-6 * dt, fminf(6 * dt, go - vz)); real.pz += vz * dt; if (go != 0) real.py = 1.65f + 0.02f * sinf(t * 12), real.px = 3 + 0.02f * sinf(t * 6);
                if (t >= told_at) told = real, told_at += 1.f / 30;
                p = Lerp(p, told, 1.f - expf(-dt * 20)); DriveHotdog(p, left, right, fingers, dt); PhysicsStep(dt);
                if (t > 0.5f && t < 8) { worst = fmaxf(worst, lean()); if (fmodf(t, 2) > 1.2f) sum += lean(), n++; } }
            g_dogCalm = 1; return std::make_pair(worst, sum / n); };
        auto loose = walk(0), calm = walk(1);
        say(loose.first > 20, "walking to and fro, without the pull: it leans a lot, as before", loose.first, loose.second);
        say(calm.first < 14 && calm.second < 6, "walking to and fro: it stays under the head (most; at a steady walk)", calm.first, calm.second);
        say(lean() < 4 && speed() < 0.1f, "...and hangs still when they stop", lean(), speed());
        // 54: how evenly it goes along with them: walking straight on at 1.4 m/s, their head told 30 times a second, drawn 90 times
        struct Even { float bone[4], most[4], off, over; };
        auto evenly = [&](bool nod) {
            g_wallZ = 1e9f; g_dogFloor = 0; g_dog.needsPlace = true; g_smoothInit = false; p = {3, 1.65f, 0, 0, 0, 0, 1};
            Pose real = p, told = p; const Pose* tg[3] = {&told, &left, &right}; float told_at = 0, vz = 0; Even e = {}; int n = 0;
            Vec3 was[4], v[4]; bool have = false; float stands = 0;
            for (float t = 0; t < 8; t += dt) {
                float go = t > 1 && t < 6 ? 1.4f : 0; vz += fmaxf(-6 * dt, fminf(6 * dt, go - vz)); real.pz += vz * dt;
                if (nod && go) { float a = 0.05f * sinf(t * 12); real.qx = sinf(a / 2); real.qw = cosf(a / 2); real.py = 1.65f + 0.02f * sinf(t * 12); }
                if (t >= told_at) told = real, told_at += 1.f / 30;
                FollowFriend(tg, dt); DriveHotdog(g_smooth[0], left, right, fingers, dt); PhysicsStep(dt);
                T3* b[4] = {chain[0], chain[1], chain[2], g_clone.head};
                float ahead = WPos(b[3]).z - g_smooth[0].pz; if (t < 1) stands = ahead; ahead -= stands; if (t > 1) e.over = fmaxf(e.over, fabsf(ahead) * 100);
                for (int i = 0; i < 4; i++) {
                    Vec3 c = WPos(b[i]), now = have ? Vec3{(c.x - was[i].x) / dt, 0, (c.z - was[i].z) / dt} : Vec3{0, 0, 0};
                    if (t > 3 && t < 6) { float j = sqrtf((now.x - v[i].x) * (now.x - v[i].x) + (now.z - v[i].z) * (now.z - v[i].z)) * 100; e.bone[i] += j; e.most[i] = fmaxf(e.most[i], j); if (!i) n++, e.off += fabsf(ahead) * 100; }
                    was[i] = c; v[i] = now;
                }
                have = true;
            }
            for (float& x : e.bone) x /= n; e.off /= n;
            return e; };
        auto table = [&](const char* what, const Even& e) { printf("  %s: lowest %.1f (%.1f), middle %.1f (%.1f), upper %.1f (%.1f), head %.1f (%.1f) cm/s a frame; the head %.1f cm off, at most %.1f\n", what, e.bone[0], e.most[0], e.bone[1], e.most[1], e.bone[2], e.most[2], e.bone[3], e.most[3], e.off, e.over); };
        for (int nod = 0; nod < 2; nod++) {
            bool off = getenv("WALKEVEN_OFF"); Even now = evenly(nod); setenv("WALKEVEN_OFF", "1", 1); Even was = evenly(nod); if (!off) unsetenv("WALKEVEN_OFF");
            table(nod ? "54, walking and nodding, before" : "54, walking, before", was); table(nod ? "54, walking and nodding, now" : "54, walking, now", now);
            say(now.bone[2] < 4 && now.bone[1] < 1 && now.bone[3] < 10 && now.bone[2] < was.bone[2] * 0.3f, nod ? "54: ...nodding as they go: the same" : "54: walking, the bones go along evenly (upper bone now, before)", now.bone[2], was.bone[2]);
            say(now.off < 0.5f && now.over < 4, "54: ...and the head is where theirs is (cm off on average, at most as they start or stop)", now.off, now.over);
        }
        // 54: upside down
        say(g_dogFlips <= (MirrorBody() ? 1 : 0), "54: standing, crouching, lying, at walls and walking never count as upside down (folded, then 75 cm up in 0.1 s: may be put straight once)", g_dogFlips, 0);
        auto settle = [&]() { g_wallZ = 1e9f; g_bodyMask = 0; g_dogFloor = 0; g_dog.needsPlace = true; p = {3, 1.65f, 0, 0, 0, 0, 1}; run(1.65f, 0.1f, 2); };
        auto upright = [&]() { if (lean() > 20) return false; for (T3* b : chain) if (WPos(b).y > WPos(g_clone.head).y) return false; return true; };
        auto flipOver = [&]() {  // every bone turned over the head, about the head's lower end, standing still
            Vec3 j = VAdd(WPos(g_clone.head), QRot(WRot(g_clone.head), {0, -0.2f, 0}));
            Quat x180 = {1, 0, 0, 0};
            for (T3* b : chain) { Vec3 o = VAdd(WPos(b), j, -1.f); SetW(b, VAdd(j, QRot(x180, o)), QMul(x180, WRot(b))); b->v = {0, 0, 0}; b->w = {0, 0, 0}; }
        };
        auto until = [&](float secs, auto&& head) {  // how long until it's upright and stays so (secs + 1: never)
            float okSince = -1;
            for (float t = 0; t < secs; t += dt) { head(t); DriveHotdog(p, left, right, fingers, dt); PhysicsStep(dt);
                if (upright()) { if (okSince < 0) okSince = t; } else okSince = -1; }
            return okSince < 0 ? secs + 1 : okSince; };
        auto still = [&](float) {};
        settle(); flipOver(); float flipped = lean(); int n0 = g_dogFlips;
        float back = until(2.f, still);
        say(flipped > 150 && back < 0.6f && g_dogFlips == n0 + 1, "54: turned over the head: straight under it again within 0.6 s, once", flipped, back);
        setenv("FLIP54_OFF", "1", 1);
        settle(); flipOver(); float before = until(2.f, still);
        printf("  54: ...before (FLIP54_OFF): %s (%.2f s)\n", before > 2 ? "still upside down after 2 s" : "came back by itself", before);
        unsetenv("FLIP54_OFF");
        settle(); n0 = g_dogFlips;
        for (T3* b : chain) { b->w = {40, 0, 25}; b->v = {0, 12, 0}; }
        float spun = until(2.5f, still);
        say(spun < 1.5f, "54: spun and thrown hard: straight again within 1.5 s", spun, g_dogFlips - n0);
        settle();
        float headDown = until(2.f, [&](float t) { p.qx = 0; p.qy = 0; p.qz = t < 0.3f ? 1.f : 0.f; p.qw = t < 0.3f ? 0.f : 1.f; });
        say(headDown < 0.8f, "54: their head upside down for a moment: the body straight again soon after", headDown, 0);
        settle();
        float hop = until(2.f, [&](float t) { if (fabsf(t - 0.5f) < dt * 0.5f) p.py += 2.5f, p.px += 1.f; });
        say(hop < 0.7f && upright(), "54: a jump up by 2.5 m (a ledge, a lift): straight there too", hop, 0);
        {   // 54, the cause: the physics has its own place for the bones, a moved Transform doesn't move them
            settle(); Part(true); p.pz += 10; DriveHotdog(p, left, right, fingers, dt);
            float far = 0; for (T3* b : chain) { Vec3 d = VAdd(b->bp, WPos(g_clone.head), -1.f); far = fmaxf(far, sqrtf(VDot(d, d))); }
            int again = 0; for (int i = 0; i < 3; i++) { int m = g_moves; DriveHotdog(p, left, right, fingers, dt); again += g_moves == m; }
            say(far < 1.4f && !again, "54: a hop: the physics' bones come along at once, placed once, not again and again", far, again);
            for (float t = 0; t < 1; t += dt) DriveHotdog(p, left, right, fingers, dt), PhysicsStep(dt);
            n0 = g_dogFlips; Vec3 j = VAdd(g_clone.head->bp, {0, -0.2f, 0});
            for (T3* b : chain) { Vec3 o = VAdd(b->bp, j, -1.f); b->bp = VAdd(j, QRot({1, 0, 0, 0}, o)); b->bq = QMul({1, 0, 0, 0}, b->bq); b->v = {0, 0, 0}; b->w = {0, 0, 0}; SetW(b, b->bp, b->bq); }
            float once = -1; for (float t = 0; t < 1; t += dt) { int f = g_dogFlips; DriveHotdog(p, left, right, fingers, dt); if (once < 0 && g_dogFlips > f) { DriveHotdog(p, left, right, fingers, dt); PhysicsStep(dt); once = lean(); } else PhysicsStep(dt); }
            say(once >= 0 && once < 20 && g_dogFlips == n0 + 1, "54: ...and put straight means straight at once, not only drawn so", once, g_dogFlips - n0);
            Part(false);
        }
        {   // 54, the other half: a hop of 2 m, told in one step, followed as UpdateGhost does
            settle(); Pose told = p; const Pose* tg[3] = {&told, &left, &right}; g_smoothInit = false; float worst = 0, fast = 0;
            for (float t = 0; t < 2; t += dt) { if (fabsf(t - 0.5f) < dt * 0.5f) told.pz += 2; FollowFriend(tg, dt); DriveHotdog(g_smooth[0], left, right, fingers, dt); PhysicsStep(dt); worst = fmaxf(worst, lean()); fast = fmaxf(fast, speed()); }
            say(worst < 14, "54: a hop of 2 m: the body stands there, it isn't dragged after the head (most lean, speed)", worst, fast);
        }
        {   // 54: hidden while it hung folded, shown again: the joints are switched on with the bones straight
            settle(); run(0.6f, 0.3f, 2); float bent = lean(); ShowHotdog(false); g_leanShown = -1; g_onShow = [](void*) { float m = 0; for (T3* b : g_clone.bone) m = fmaxf(m, acosf(fminf(1, QRot(b->lr, {0, 1, 0}).y)) * 57.3f); g_leanShown = m; };
            ShowHotdog(true); g_onShow = nullptr;
            say(bent > 25 && g_leanShown >= 0 && g_leanShown < 1, "54: shown again after it hung folded: straight as its joints are switched on", bent, g_leanShown);
        }
        g_dog.needsPlace = true; p = {3, 1.65f, 0, 0, 0, 0, 1};
        // the grinder: their head goes down by their own height in 2 s, through the floor
        auto sink = [&](bool told) {
            g_wallZ = 1e9f; g_dogGrinds = false; g_dogFloor = 0; g_dog.needsPlace = true; run(1.65f, 0.1f, 2);
            g_dogGrinds = told; float worst = 0, off = 0, y0 = p.py;
            for (float t = 0; t < 2; t += dt) { p.py = y0 - 1.65f * t / 2; DriveHotdog(p, left, right, fingers, dt); PhysicsStep(dt); worst = fmaxf(worst, lean()); off = fmaxf(off, fit()); }
            return std::make_pair(worst, off); };
        auto folds = sink(false), falls = sink(true);
        say(folds.first > 25, "into the grinder, not told: it folds up on the floor, as before", folds.first, 0);
        say(falls.first < 2 && falls.second < 0.01f, "...told: it goes down straight, in one piece", falls.first, falls.second);
        say(chain[0]->kin && chain[1]->kin && chain[2]->kin && WPos(chain[0]).y < 0, "...without physics, through the floor", WPos(chain[0]).y, 0);
        g_dogGrinds = false; p.py = 1.65f; rest = run(1.65f, 0.1f, 3);
        say(!chain[0]->kin && !chain[1]->kin && !chain[2]->kin && lean() < 12 && rest < 0.5f, "...and out again: it hangs and flops like before", lean(), rest);
        {  // 61: sucked further down: the body sinks on below their head until it's out of sight
            g_haveRemote = true; g_remote.flags = 4; g_remote.head.py = 1.6f; double t0 = 200;
            bool early = false, byNow = false, deep = true; float lowest = 9, prev = 9, upward = 0;
            for (int i = 0; i < 90; i++) { double now = t0 + i / 30.0; if (i < 30) g_remote.head.py -= 1.0f / 30; g_lastRecv = i < 40 ? now : t0 + 40 / 30.0;
                bool d = FriendDoneGrinding(now); float y = g_remote.head.py + g_ghostLift;
                if (now - t0 < 1.2) early |= d; if (now - t0 > 1.8) byNow |= d; if (d && !(1.6f - lowest > 1.85f)) deep = false;
                if (!d) { upward = fmaxf(upward, y - prev); prev = y; lowest = fminf(lowest, y); } }
            say(!early && byNow && deep && upward < 0.001f, "the grinder: they keep sinking, and vanish only once they're down by their whole length (61)", 1.6f - lowest, upward);
            g_remote.flags = 0; FriendDoneGrinding(t0 + 4);
            say(g_ghostLift == 0 && !g_grindHidden, "...and out again: nothing left over", g_ghostLift, 0);
        }
        setenv("GRINDSINK_OFF", "1", 1);
        {  // 61: at the bottom of the grinder, their game loads: their head stops, and the body is hidden (before: GRINDSINK_OFF)
            g_haveRemote = true; g_remote.flags = 4; g_remote.head.py = 1.6f; double t0 = 100;
            bool early = false, soon = false, peek = true;
            for (int i = 0; i < 40; i++) { g_remote.head.py -= i < 20 ? 0.01f : 0.03f; if (i >= 30 && i < 34) g_remote.head.py += 0.05f; g_lastRecv = t0 + i * 0.033; bool d = FriendDoneGrinding(t0 + i * 0.033);
                                           if (i < 9) early |= d; if (i == 21) soon = d; if (i >= 21) peek &= d; }
            bool still = false; for (int i = 40; i < 60; i++) { g_lastRecv = t0 + i * 0.033; still = FriendDoneGrinding(t0 + i * 0.033); }
            g_remote.flags = 0; bool after = FriendDoneGrinding(t0 + 3);
            g_remote.flags = 4; g_remote.head.py = 5; FriendDoneGrinding(t0 + 4); g_lastRecv = t0 + 4; bool quiet = FriendDoneGrinding(t0 + 4.4);
            say(!early && still && !after && quiet, "the grinder: shown going down, hidden once they stop at the bottom or their game goes quiet (61)", early, still);
            say(soon && peek, "...hidden 0.6 s after being pulled in, and the head doesn't peek out again while they move (61)", soon, peek);
            g_remote.flags = 0;
        }
        unsetenv("GRINDSINK_OFF");
        if (pic) fclose(pic);
        Ghost54();
        printf(g_fail ? "FAILED (%d)\n" : "ALL OK\n", g_fail);
        _exit(g_fail ? 1 : 0);
    }
    printf("drive:\n");
    Vec3 ref = QRot(headRot, {0, 0.05f, 0.08f});
    Check("head bone position", WPos(g_clone.head), {3 + ref.x, 1.7f + ref.y, -2 + ref.z});
    Quat defaultHead = {0, 0, 0, 1};  // straightened: the mirror's unrotated head
    { Quat full = headRot; float t = g_cfg.headTilt; Quat y = yaw; float d = y.x*full.x+y.y*full.y+y.z*full.z+y.w*full.w; float sg = d<0?-1.f:1.f; Quat m = {y.x+(sg*full.x-y.x)*t, y.y+(sg*full.y-y.y)*t, y.z+(sg*full.z-y.z)*t, y.w+(sg*full.w-y.w)*t}; float ml = sqrtf(m.x*m.x+m.y*m.y+m.z*m.z+m.w*m.w); m = {m.x/ml,m.y/ml,m.z/ml,m.w/ml}; CheckQ("head bone rotation (35% tilt)", WRot(g_clone.head), QMul(m, defaultHead)); }
    CheckQ("body faces friend's yaw only", WRot(g_clone.root), yaw);
    Check("left hand position", WPos(g_clone.left), {2.6f, 1.2f, -1.7f});
    CheckQ("left hand rotation", WRot(g_clone.left), lq);
    Check("right hand position", WPos(g_clone.right), {3.4f, 1.1f, -1.8f});
    {   // ghost_back: the whole body a little behind the head, level, the hands where they are
        Vec3 was = WPos(g_clone.head);
        g_cfg.bodyBack = 0.1f; g_dog.needsPlace = true; DriveHotdog(head, left, right, fingers);
        Vec3 f = QRot(yaw, {0, 0, 1});
        Check("ghost_back: the head 10 cm behind, along where they face", WPos(g_clone.head), {was.x - 0.1f * f.x, was.y, was.z - 0.1f * f.z});
        {   // 42: 8 cm; the old usual 0.04 in a file moves along once, a number of one's own stays
            Config keep = g_cfg;
            auto load = [&](const std::string& was, std::string* now) {
                char dir[] = "/tmp/h3cfgXXXXXX"; if (!mkdtemp(dir)) return -1.f; std::string path = std::string(dir) + "/h3coop.cfg";
                FILE* w = fopen(path.c_str(), "wb"); fwrite(was.data(), 1, was.size(), w); fclose(w);
                g_cfg = Config(); LoadSettingsFile(path.c_str()); now->clear();
                char b[4096]; size_t n; FILE* r = fopen(path.c_str(), "rb"); while ((n = fread(b, 1, sizeof(b), r)) > 0) now->append(b, n); fclose(r);
                remove(path.c_str()); rmdir(dir); return g_cfg.bodyDown; };
            auto yes = [&](bool ok, const char* what) { printf("  %s %s\n", what, ok ? "OK" : "WRONG"); if (!ok) g_fail++; };
            const std::string old = "mode=join\nhost=1.2.3.4\n# ghost_back: x\nghost_back=0.10\n# ghost_down: -0.2..0.3, how far (m) your friend's hot dog hangs below their real head\nghost_down=0.04\n", tail = "# mine\nshow_items=0\n";
            std::string a, b, c;
            float first = load(old + tail, &a);
            size_t one = a.find("ghost_down="), two = a.find("ghost_down=", one + 1);
            yes(fabsf(first - 0.08f) < 1e-5f && a.find("ghost_down=0.08\n# mine\nshow_items=0\n") != std::string::npos && two == std::string::npos && !a.compare(0, 57, old, 0, 57), "42: an old file's 0.04 is 0.08 now, the rest stays as it was");
            std::string back = a; if (one != std::string::npos) back.replace(one, 15, "ghost_down=0.04");
            yes(fabsf(load(back, &b) - 0.04f) < 1e-5f && b == back, "42: ...set back to 0.04 afterwards: it stays, once is once");
            std::string mid = old; mid.replace(mid.find("real head"), 9, "real head (usually 0.06)"); mid.replace(mid.find("=0.04"), 5, "=0.06");
            yes(fabsf(load(mid + tail, &c) - 0.08f) < 1e-5f && c == a, "42: 0.38.7's 0.06 moves along too");
            mid.replace(mid.find("=0.06"), 5, "=0.04");
            yes(fabsf(load(mid, &c) - 0.04f) < 1e-5f && c.find("ghost_down=0.04\n") != std::string::npos, "42: ...a 0.04 chosen after that stays");
            std::string own = old; own.replace(own.find("=0.04"), 5, "=0.02");
            yes(fabsf(load(own, &c) - 0.02f) < 1e-5f && c.find("ghost_down=0.02\n") != std::string::npos, "42: a number of one's own stays");
            own = old; own.replace(own.find("=0.04"), 5, "=0.045");
            yes(fabsf(load(own, &c) - 0.045f) < 1e-5f, "42: ...also one that only begins like it");
            yes(fabsf(load("mode=host\n", &c) - 0.08f) < 1e-5f && fabsf(load(c, &b) - 0.08f) < 1e-5f && b == c, "42: a file without it gets 0.08");
            yes(fabsf(load(old.substr(0, old.size() - 1), &c) - 0.08f) < 1e-5f, "42: ...the last line without an end too");
            {   // 0.46: hand_body and the bodies
                const std::string h45 = "# hand_body: 1 = your friend's empty hands are solid: they push things and stop at them, 0 = only drawn\nhand_body=0\n", mine = "# mine\nshow_items=0\n"; std::string d;
                load(h45 + mine, &a); const bool on = g_cfg.handBody && g_cfg.ghostSolid; const size_t n1 = a.find("hand_body=1\n# mine\nshow_items=0\n");
                yes(on && n1 != std::string::npos && a.find("hand_body=0") == std::string::npos && a.find("# hand_body: ", a.find("# hand_body: ") + 1) == std::string::npos, "2040: an old file's hand_body=0 is 1 now, the rest stays");
                b = a; if (const size_t w = b.find("hand_body=1"); w != std::string::npos) b.replace(w, 11, "hand_body=0"); load(b, &d); yes(!g_cfg.handBody && d == b, "2041: ...set to 0 after that it stays 0");
                load("mode=host\nghost_collide=1\n", &c); yes(g_cfg.handBody && g_cfg.ghostSolid && !g_cfg.collide && c.find("ghost_solid=1\n") != std::string::npos && c.find("hand_body=1\n") != std::string::npos, "2042: a file without them gets both; ghost_collide does nothing any more");
            }
            {   // the public version: nothing in the files counts but what the game's menus write
                char dir[] = "/tmp/h3pubXXXXXX", dirWas[sizeof(g_dataDir)]; strcpy(dirWas, g_dataDir); auto textsWas = g_texts; g_texts.clear();
                const bool made = mkdtemp(dir) != nullptr; snprintf(g_dataDir, sizeof(g_dataDir), "%s", dir);
                const std::string path = std::string(dir) + "/h3coop.cfg", texts = std::string(dir) + "/h3coop-texts.txt";
                auto put = [](const std::string& p, const char* s) { FILE* w = fopen(p.c_str(), "wb"); fputs(s, w); fclose(w); };
                g_settingsLocked = true; g_cfg = Config(); LoadSettingsFile(path.c_str());
                SwitchWrite("names", "# names\n", "test", 0); SwitchWrite("max_players", "# max\n", "test", 3);
                yes(made && SwitchNumber("names", 1) == 0 && SwitchNumber("max_players", 4) == 3, "3106: the public version keeps what the menus switch, from the first start on");
                put(path, "share_economy=0\nsync_enemies=0\ntest_friend=host\nenemy_drift=9\nPUBLICTEST_OFF=1\nnames=0\n"); g_cfg = Config(); LoadSettingsFile(path.c_str());
                yes(g_cfg.shareEconomy && g_cfg.syncEnemies && g_cfg.mode == Config::OFF && g_cfg.enemyDrift == 2.5f && !getenv("PUBLICTEST_OFF") && SwitchNumber("names", 1) == 0, "3107: ...what the menus don't have can't be changed in the file, nor switched off");
                put(texts, "[Host]\nMake a lobby\n"); yes(!strcmp(TX("Host"), "Host"), "3108: ...nor the menus' texts");
                g_settingsLocked = false; const bool ours = !strcmp(TX("Host"), "Make a lobby"); LoadSettingsFile(path.c_str());
                yes(ours && !g_cfg.shareEconomy && getenv("PUBLICTEST_OFF"), "3109: our own version still reads all of it");
                unsetenv("PUBLICTEST_OFF"); remove(path.c_str()); remove(texts.c_str()); rmdir(dir); strcpy(g_dataDir, dirWas); g_texts = textsWas;
            }
            {   // the fingers, at the moment shown
                Fingers f[2] = {}, o[2] = {}; f[0].count = f[1].count = 5; g_fingersN = 0; const double p0 = g_track.pace; g_track.pace = 1;
                for (int k = 0; k < 10; k++) { const float an = 0.05f * k; for (auto& w : f) for (int q = 2; q < 5; q++) w.q[q][0] = Q16(sinf(an)), w.q[q][3] = Q16(cosf(an)); FingersHear(5 + k / 30.0, f); }
                float worst = 0; bool all = true; for (int k = 1; k < 40; k++) { const double t = 5 + 3 / 30.0 + k * 0.005; if (t > 5.3) break; all &= FingersLook(t, o); worst = fmaxf(worst, fabsf(asinf(FromQ16(o[1].q[3][0])) - 0.05f * (float)((t - 5) * 30))); }
                yes(all && worst < 0.002f, "2043: their fingers move evenly in between two packets, with the hand they're on"); g_fingersN = 0; g_track.pace = p0;
            }
            g_cfg = keep;
        }
        g_cfg.bodyDown = 0.04f; g_dog.needsPlace = true; DriveHotdog(head, left, right, fingers);
        Check("ghost_down: and 4 cm lower", WPos(g_clone.head), {was.x - 0.1f * f.x, was.y - 0.04f, was.z - 0.1f * f.z});
        g_cfg.bodyDown = 0;
        Check("ghost_back: the left hand stays", WPos(g_clone.left), {2.6f, 1.2f, -1.7f});
        Check("ghost_back: the right hand stays", WPos(g_clone.right), {3.4f, 1.1f, -1.8f});
        g_cfg.bodyBack = 0; g_dog.needsPlace = true; DriveHotdog(head, left, right, fingers);
    }
    {   // joined body: each bone's top meets the bottom of the bone above (head included)
        // the lowest bone stands straight (facing the friend's way), the upper ones bend part of the way toward the tilted head
        T3* chain[4] = {g_clone.bone[0], g_clone.bone[1], g_clone.bone[2], g_clone.head};
        float hu = 0.2f * WScale(g_clone.root).y; bool ok = true; float worst = 0;
        for (int i = 0; i < 3; i++) {
            Vec3 t = QRot(WRot(chain[i]), {0, hu, 0}), d = QRot(WRot(chain[i + 1]), {0, hu, 0});
            Vec3 p0 = WPos(chain[i]), p1 = WPos(chain[i + 1]);
            Vec3 top = {p0.x + t.x, p0.y + t.y, p0.z + t.z}, bot = {p1.x - d.x, p1.y - d.y, p1.z - d.z};
            float e = sqrtf((top.x-bot.x)*(top.x-bot.x)+(top.y-bot.y)*(top.y-bot.y)+(top.z-bot.z)*(top.z-bot.z));
            if (e > worst) worst = e;
        }
        if (worst > 0.002f) ok = false;
        printf("  body joined bone to bone up to the head (gap %.4f m) %s\n", worst, ok ? "OK" : "WRONG");
        if (!ok) g_fail++;
        CheckQ("lowest bone upright, facing the friend's way", WRot(g_clone.bone[0]), yaw);
        Vec3 b0 = WPos(g_clone.bone[0]), hd = WPos(g_clone.head);
        float horiz = sqrtf((b0.x-hd.x)*(b0.x-hd.x)+(b0.z-hd.z)*(b0.z-hd.z));
        printf("  body hangs under the head (%.2f m to the side) %s\n", horiz, horiz < 0.25f ? "OK" : "WRONG");
        if (horiz >= 0.25f) g_fail++;
    }
    Vec3 rootP = WPos(g_clone.root);
    printf("  body root at (%.2f, %.2f, %.2f), i.e. head bone %.2f m above it\n", rootP.x, rootP.y, rootP.z,
           WPos(g_clone.head).y - rootP.y);
    if (g_dog.sway) {
        printf("swinging body:\n");
        // Friend speeds up along x (3 m/s^2 for 0.4 s), stops, then stands still for 4 s
        float dt = 1.f / 72.f, v = 0, maxErr = 0, maxLean = 0, leanDuringAccel = 0;
        Pose hp = head;
        auto upX = [&]() { Quat r = WRot(g_clone.root); return QRot(QMul(r, QInv(yaw)), {0, 1, 0}).x; };
        for (int i = 0; i < 72 * 5; i++) {
            float t = i * dt;
            float a = t < 0.4f ? 3.f : (t < 0.8f && v > 0 ? -3.f : 0.f);
            v += a * dt; if (v < 0) v = 0;
            hp.px += v * dt;
            DriveHotdog(hp, left, right, fingers, dt);
            Vec3 want = {hp.px + ref.x, hp.py + ref.y, hp.pz + ref.z}, got = WPos(g_clone.head);
            float e = sqrtf((want.x-got.x)*(want.x-got.x)+(want.y-got.y)*(want.y-got.y)+(want.z-got.z)*(want.z-got.z));
            if (e > maxErr) maxErr = e;
            float u = upX();
            if (fabsf(u) > maxLean) maxLean = fabsf(u);
            if (t > 0.2f && t < 0.4f && u > leanDuringAccel) leanDuringAccel = u;
        }
        printf("  head stays on target while swinging: max error %.4f m %s\n", maxErr, maxErr < 0.002f ? "OK" : "WRONG");
        if (maxErr >= 0.002f) g_fail++;
        printf("  body lags behind when speeding up (lean %.2f) %s\n", leanDuringAccel, leanDuringAccel > 0.05f ? "OK" : "WRONG");
        if (leanDuringAccel <= 0.05f) g_fail++;
        printf("  swing stays small (max lean %.2f) %s\n", maxLean, maxLean < 0.55f ? "OK" : "WRONG");
        if (maxLean >= 0.55f) g_fail++;
        CheckQ("hangs straight again at rest", WRot(g_clone.root), yaw);
        {   // walking at a steady 1.4 m/s, but positions arriving 30x/s (held for 2-3 frames)
            // the jumpy steps must not shake the body around
            Pose wp = hp; float maxL = 0; double tNext = 0;
            Pose shown = wp;
            for (int i = 0; i < 72 * 4; i++) {
                float t = i * dt;
                wp.pz += 1.4f * dt;
                if (t >= tNext) { shown = wp; tNext += 1.0 / 30.0; }
                DriveHotdog(shown, left, right, fingers, dt);
                if (t > 1.0f) { float u = fabsf(upX()); Quat r = WRot(g_clone.root);
                    float uz = QRot(QMul(r, QInv(yaw)), {0, 1, 0}).z; float m = sqrtf(u*u+uz*uz); if (m > maxL) maxL = m; }
            }
            printf("  steady walk with 30 Hz updates: body stays calm (max lean %.2f) %s\n", maxL, maxL < 0.12f ? "OK" : "WRONG");
            if (maxL >= 0.12f) g_fail++;
            hp = wp;
            for (int i = 0; i < 72 * 4; i++) DriveHotdog(hp, left, right, fingers, dt);
        }
        // a 10 m jump (teleport) doesn't make it swing
        hp.px += 10;
        DriveHotdog(hp, left, right, fingers, dt);
        DriveHotdog(hp, left, right, fingers, dt);
        CheckQ("no swing after a teleport", WRot(g_clone.root), yaw);
    }
    {
        printf("bending:\n");
        T3* chain[4] = {g_clone.bone[0], g_clone.bone[1], g_clone.bone[2], g_clone.head};
        float hu = 0.2f * WScale(g_clone.root).y;
        auto say = [&](bool ok, const char* what, float a, float b) { printf("  %s (%.3f, %.3f) %s\n", what, a, b, ok ? "OK" : "WRONG"); if (!ok) g_fail++; };
        // half the distance between two bones: what makes them touch, measured at the head
        auto half = [&]() { Vec3 a = WPos(chain[3]), b = WPos(chain[2]), u = QRot(WRot(chain[3]), {0, 1, 0}), v = QRot(WRot(chain[2]), {0, 1, 0});
            Vec3 s = {u.x + v.x, u.y + v.y, u.z + v.z}, d = {a.x - b.x, a.y - b.y, a.z - b.z}; return sqrtf(VDot(d, d) / VDot(s, s)); };
        auto gap = [&]() { float worst = 0, h = half(); for (int i = 0; i < 3; i++) {
            Vec3 t = QRot(WRot(chain[i]), {0, h, 0}), d = QRot(WRot(chain[i + 1]), {0, h, 0}), p0 = WPos(chain[i]), p1 = WPos(chain[i + 1]);
            Vec3 e = {p0.x + t.x - p1.x + d.x, p0.y + t.y - p1.y + d.y, p0.z + t.z - p1.z + d.z};
            worst = fmaxf(worst, sqrtf(e.x * e.x + e.y * e.y + e.z * e.z)); } return worst; };
        auto kink = [&]() { float worst = 0; for (int i = 0; i < 3; i++) { float c = VDot(QRot(WRot(chain[i]), {0, 1, 0}), QRot(WRot(chain[i + 1]), {0, 1, 0}));
            worst = fmaxf(worst, acosf(c > 1 ? 1 : c) * 57.3f); } return worst; };
        auto low = [&]() { return WPos(chain[0]).y - QRot(WRot(chain[0]), {0, half(), 0}).y; };
        auto side = [&]() { Vec3 a = WPos(chain[0]), b = WPos(chain[3]); return sqrtf((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z)); };
        g_dogFloor = 0;
        Pose p = head; Quat level = yaw; p.qx = level.x; p.qy = level.y; p.qz = level.z; p.qw = level.w;
        float foot = g_dog.firstY * g_dog.scale - hu; foot = foot < 0.06f ? 0.06f : foot > 0.3f ? 0.3f : foot;
        FILE* pic = getenv("POSES") ? fopen(getenv("POSES"), "w") : nullptr;
        auto draw = [&](const char* what) { if (!pic) return; fprintf(pic, "%s", what); Quat un = QInv({p.qx, p.qy, p.qz, p.qw}); Vec3 o = {p.px, 0, p.pz};
            for (int i = 3; i >= 0; i--) { Vec3 a = WPos(chain[i]), u = QRot(un, QRot(WRot(chain[i]), {0, half(), 0})); a = QRot(un, {a.x - o.x, a.y, a.z - o.z}); fprintf(pic, " %f %f %f %f", a.z, a.y, u.z, u.y); } fprintf(pic, "\n"); };
        Vec3 before = {}; bool first = true; float jump = 0, worstGap = 0, worstKink = 0, off = 0, under = 9, feet = 0;
        for (float y = 1.95f; y > 0.25f; y -= 0.01f) {  // from standing to lying down
            p.py = y; g_dog.needsPlace = true; DriveHotdog(p, left, right, fingers, 0.011f);
            worstGap = fmaxf(worstGap, gap()), worstKink = fmaxf(worstKink, kink()), feet = fmaxf(feet, side());
            if (y < 1.8f && y > 1.1f) off = fmaxf(off, fabsf(low() - foot)), under = fminf(under, low());
            Vec3 b = WPos(chain[0]); if (!first) jump = fmaxf(jump, fabsf(b.x - before.x) + fabsf(b.y - before.y) + fabsf(b.z - before.z)); before = b; first = false;
            char nm[16]; int cm = (int)(y * 100 + 0.5f); if (cm % 20 == 5) snprintf(nm, sizeof nm, "%.2f", y), draw(nm);
        }
        say(worstGap < 0.002f, "from standing to the floor: the body stays joined", worstGap, 0);
        say(worstKink < 26.f, "...no joint bows more than 25 degrees: it can't fold", worstKink, 0);
        say(off < 0.02f, "...it stands on the floor while there's room", off, under);
        p.py = 1.80f; g_dog.needsPlace = true; DriveHotdog(p, left, right, fingers, 0.011f);
        say(fabsf(low() - foot) < 0.02f && kink() < 2.f, "...a tall friend's body reaches the floor too", low(), foot);
        say(feet < 0.3f, "...the feet stay under the head", feet, 0);
        say(jump < 0.06f, "...without jumping", jump, 0);
        // seated mode: the head as high as the game puts it (1.6 m)
        p.py = 1.6f; g_dog.needsPlace = true; DriveHotdog(p, left, right, fingers, 0.011f);
        say(kink() < 2.f && side() < 0.12f, "standing, or sitting in seated mode: straight", kink(), side());
        p.py = 1.0f; g_dog.needsPlace = true; DriveHotdog(p, left, right, fingers, 0.011f);
        say(fabsf(WPos(g_clone.head).y - 1.05f) < 0.002f, "crouching: the head stays exactly where it is", WPos(g_clone.head).y, 1.05f);
        g_cfg.bodyBend = false; g_dog.needsPlace = true; DriveHotdog(p, left, right, fingers, 0.011f);
        say(kink() < 2.f && fabsf(half() - hu) < 0.002f, "ghost_bend=0: always straight", kink(), half());
        g_cfg.bodyBend = true;
        for (int i = 0; i < 90; i++) { p.py = 1.65f; DriveHotdog(p, left, right, fingers, 0.011f); }
        CheckQ("up again: straight", WRot(g_clone.bone[0]), yaw);
        // next to a wall, at every height, looking every way: it never folds either
        worstGap = worstKink = 0;
        g_wallZ = 0.12f; g_bodyMask = 1; g_mSphereCast = MI(f_sphereCast); g_myHeadPos = {3, 1, 2};
        float into = 0;
        for (int k = 0; k < 48; k++) {
            Quat q = QMul(YawQuat(k * 0.5f), QPitch(0.8f * sinf(k * 1.7f)));
            Pose w = {3, 0.5f + (k % 12) * 0.12f, 0, q.x, q.y, q.z, q.w};
            for (int i = 0; i < 30; i++) DriveHotdog(w, left, right, fingers, 0.011f);
            worstGap = fmaxf(worstGap, gap()), worstKink = fmaxf(worstKink, kink());
        }
        {   // crouching with the back to it
            Pose w = {3, 1.0f, 0, 0, 1, 0, 0};
            auto reach = [&]() { float m = -9; for (int i = 0; i < 3; i++) m = fmaxf(m, WPos(chain[i]).z); return m; };
            g_bodyMask = 0; g_dog.needsPlace = true; DriveHotdog(w, left, right, fingers, 0.011f); float was = reach();
            g_bodyMask = 1; for (int i = 0; i < 60; i++) DriveHotdog(w, left, right, fingers, 0.011f); into = reach();
            say(into <= was + 0.001f, "crouching with the back to a wall: not further into it", was, into);
            p = w; draw("wall");
        }
        say(worstGap < 0.002f && worstKink < 36.f, "near a wall, any height and direction: joined, never folded", worstGap, worstKink);
        if (pic) fclose(pic);
        g_bodyMask = 0; g_dogFloor = NAN;
    }
    printf("gloves:\n");
    for (T3* h : {g_handL, g_handR}) {
        int on = 0; for (T3* k : h->kids) on += k->active;
        bool rightOne = h->kids[1]->active && !h->kids[0]->active;
        printf("  %s hand: %d of 2 glove models on, bound one kept=%s\n", h == g_handL ? "left" : "right", on, rightOne ? "yes" : "NO");
        if (on != 1 || !rightOne) g_fail++;
    }
    printf("fingers:\n");
    for (int w = 0; w < 2; w++) for (int i = 2; i < 6; i++) {
        Quat want = {sinf(0.1f * i * (w + 1)), 0, 0, cosf(0.1f * i * (w + 1))};
        char lbl[48]; snprintf(lbl, sizeof(lbl), "%s bone %d", w ? "right" : "left", i);
        CheckQ(lbl, g_bones[w][i]->lr, want);
    }
    CheckQ("wrist bone untouched", g_bones[0][1]->lr, {0, 0, 0, 1});
    {   // 74: built ahead, hidden, where a full mirror body is, before the friend is there
        printf("built ahead (74):\n");
        g_dog = Hotdog(); g_dogFull = false; g_cfg.hotdog = true;
        int before = g_instantiated;
        setenv("DOGEARLY_OFF", "1", 1); PrebuildHotdog(7, 100); PrebuildHotdog(7, 103); unsetenv("DOGEARLY_OFF");
        bool off = g_instantiated == before && !g_dog.go;
        PrebuildHotdog(8, 200); PrebuildHotdog(8, 201);
        bool waits = g_instantiated == before;
        PrebuildHotdog(8, 202.5);
        bool built = g_instantiated == before + 1 && g_dogFull && g_dog.go && !g_clone.root->active && !g_dog.visible;
        PrebuildHotdog(9, 300); PrebuildHotdog(9, 303);
        bool once = g_instantiated == before + 1;
        printf("  DOGEARLY_OFF: none=%s; waits for the scene to settle=%s; built hidden=%s; only once=%s\n", off ? "yes" : "NO",
               waits ? "yes" : "NO", built ? "yes" : "NO", once ? "yes" : "NO");
        if (!off || !waits || !built || !once) g_fail++;
    }
    printf(g_fail ? "FAILED (%d)\n" : "ALL OK\n", g_fail);
    _exit(g_fail ? 1 : 0);
}
